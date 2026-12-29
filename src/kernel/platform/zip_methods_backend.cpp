#include "zip_methods_backend.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#ifndef NOMINMAX
#define NOMINMAX  // zlib and 7-Zip include windows.h
#endif
// As third_party's own files are built (CMakeLists.txt, zip_codecs): no threads, no stdio.
#define Z7_ST
#define BZ_NO_STDIO
#include "../../../third_party/7zip/7zCrc.h"
#include "../../../third_party/7zip/LzmaDec.h"
#include "../../../third_party/7zip/Ppmd8.h"
#include "../../../third_party/7zip/Xz.h"
#include "../../../third_party/7zip/XzCrc64.h"
#include "../../../third_party/bzip2/bzlib.h"
#include "../../../third_party/infback9/zlib.h"
// After zlib.h.
#include "../../../third_party/infback9/infback9.h"
#define ZSTD_STATIC_LINKING_ONLY
#include "../../../third_party/zstd/zstd.h"
#include "../../../third_party/zstd/zstd_errors.h"

// What bzip2 calls on a fault of its own in a build without stdio, and what zlib takes memory with when it is given no
// other way; every caller here gives one.
extern "C" void bz_internal_error(int) {
    std::abort();
}
extern "C" voidpf zcalloc(voidpf, unsigned, unsigned) {
    return nullptr;
}
extern "C" void zcfree(voidpf, voidpf) {}

namespace kernel {
namespace platform {

namespace {

enum Method : std::uint16_t { kDeflate64 = 9, kBzip2 = 12, kLzma = 14, kZstd = 93, kXz = 95, kPpmd = 98 };

constexpr std::size_t kPiece = 256 * 1024;  // the most given at once
constexpr std::size_t kFirstPiece = 4096;

// The memory of one decoder. A size in the archive can ask for gigabytes.
class Memory {
public:
    void* take(std::size_t n) {
        if (n > left_ || n > kZipMaxDecoderMemory) {
            refused_ = true;
            return nullptr;
        }
        unsigned char* const p = static_cast<unsigned char*>(std::malloc(n + kHead));
        if (p == nullptr) {
            refused_ = true;
            return nullptr;
        }
        std::memcpy(p, &n, sizeof n);
        left_ -= n;
        return p + kHead;
    }
    void give(void* at) {
        if (at == nullptr)
            return;
        unsigned char* const p = static_cast<unsigned char*>(at) - kHead;
        std::size_t n = 0;
        std::memcpy(&n, p, sizeof n);
        left_ += n;
        std::free(p);
    }
    bool refused() const { return refused_; }

private:
    static constexpr std::size_t kHead = 64;  // keeps malloc's alignment
    std::size_t left_ = static_cast<std::size_t>(kZipMaxDecoderMemory);
    bool refused_ = false;
};

struct SevenZipMemory {
    ISzAlloc calls;  // first: the library hands back its address
    Memory memory;
    SevenZipMemory() {
        calls.Alloc = [](ISzAllocPtr p, std::size_t n) { return of(p)->memory.take(n); };
        calls.Free = [](ISzAllocPtr p, void* at) { of(p)->memory.give(at); };
    }
    static SevenZipMemory* of(ISzAllocPtr p) { return reinterpret_cast<SevenZipMemory*>(const_cast<ISzAlloc*>(p)); }
};

template <class F> struct AtEnd {
    F f;
    ~AtEnd() { f(); }
};
template <class F> AtEnd(F) -> AtEnd<F>;

// The room for the next piece: small ones first, and never more than one byte over what the entry may have.
std::size_t nextPiece(std::size_t& piece, const ZipUnpacked& out) {
    const std::size_t n = piece;
    piece = std::min(piece * 2, kPiece);
    return static_cast<std::size_t>(std::min<std::uint64_t>(n, out.limit - out.made + 1));
}

ZipStatus unpackDeflate64(ZipPacked& in, ZipUnpacked& out) {
    struct Io {
        ZipPacked& in;
        ZipUnpacked& out;
        ZipStatus status;
    } io{in, out, ZipStatus::Damaged};
    Memory memory;
    std::vector<unsigned char> window(64 * 1024);
    z_stream z = {};
    z.opaque = &memory;
    z.zalloc = [](voidpf m, uInt items, uInt size) -> voidpf {
        return static_cast<Memory*>(m)->take(static_cast<std::size_t>(items) * size);
    };
    z.zfree = [](voidpf m, voidpf at) { static_cast<Memory*>(m)->give(at); };
    if (inflateBack9Init(&z, window.data()) != Z_OK)
        return ZipStatus::NeedsMemory;
    const int r = inflateBack9(
        &z,
        [](void* p, z_const unsigned char** at) -> unsigned {
            Io& io = *static_cast<Io*>(p);
            const std::size_t n = io.in.fill();
            *at = const_cast<unsigned char*>(io.in.data());
            io.in.skip(n);
            if (n == 0)
                io.status = io.in.ended();
            return static_cast<unsigned>(n);
        },
        &io,
        [](void* p, unsigned char* d, unsigned n) -> int {
            Io& io = *static_cast<Io*>(p);
            if (n > io.out.limit - io.out.made)
                return 1;
            if (io.out.give(d, n))
                return 0;
            io.status = ZipStatus::Stopped;
            return 1;
        },
        &io);
    inflateBack9End(&z);
    return r == Z_STREAM_END ? ZipStatus::Ok : io.status;
}

ZipStatus unpackBzip2(ZipPacked& in, ZipUnpacked& out) {
    Memory memory;
    std::vector<unsigned char> buf(kPiece);
    bz_stream z = {};
    z.opaque = &memory;
    z.bzalloc = [](void* m, int items, int size) -> void* {
        return static_cast<Memory*>(m)->take(static_cast<std::size_t>(items) * static_cast<std::size_t>(size));
    };
    z.bzfree = [](void* m, void* at) { static_cast<Memory*>(m)->give(at); };
    if (BZ2_bzDecompressInit(&z, 0, 0) != BZ_OK)
        return ZipStatus::NeedsMemory;
    const AtEnd end{[&] { BZ2_bzDecompressEnd(&z); }};
    for (std::size_t piece = kFirstPiece;;) {
        const std::size_t have = in.fill(), room = nextPiece(piece, out);
        z.next_in = reinterpret_cast<char*>(const_cast<unsigned char*>(in.data()));
        z.avail_in = static_cast<unsigned>(have);
        z.next_out = reinterpret_cast<char*>(buf.data());
        z.avail_out = static_cast<unsigned>(room);
        const int r = BZ2_bzDecompress(&z);
        const std::size_t used = have - z.avail_in, got = room - z.avail_out;
        in.skip(used);
        if (r == BZ_MEM_ERROR)
            return ZipStatus::NeedsMemory;
        if ((r != BZ_OK && r != BZ_STREAM_END) || got > out.limit - out.made)
            return ZipStatus::Damaged;
        if (!out.give(buf.data(), got))
            return ZipStatus::Stopped;
        if (r == BZ_STREAM_END) {
            if (out.made == out.limit || in.fill() == 0)
                return out.made == out.limit || in.last() ? ZipStatus::Ok : in.ended();
            // A packer that works on several threads can write one stream after another.
            BZ2_bzDecompressEnd(&z);
            if (BZ2_bzDecompressInit(&z, 0, 0) != BZ_OK)
                return ZipStatus::NeedsMemory;
        } else if (used == 0 && got == 0) {
            return in.ended();
        }
    }
}

ZipStatus unpackLzma(ZipPacked& in, ZipUnpacked& out) {
    unsigned char h[4 + LZMA_PROPS_SIZE];  // the packer's version, the size of what follows, the properties
    if (!in.read(h, sizeof h))
        return in.ended();
    if (h[2] != LZMA_PROPS_SIZE || h[3] != 0)
        return ZipStatus::Damaged;
    SevenZipMemory m;
    CLzmaDec d;
    LzmaDec_CONSTRUCT(&d) const AtEnd end{[&] {
        m.memory.give(d.dic);
        LzmaDec_FreeProbs(&d, &m.calls);
    }};
    if (LzmaDec_AllocateProbs(&d, h + 4, LZMA_PROPS_SIZE, &m.calls) != SZ_OK)
        return m.memory.refused() ? ZipStatus::NeedsMemory : ZipStatus::Damaged;
    // A match reaches no further back than the file's start, so a dictionary larger than the file is never used.
    d.dicBufSize =
        static_cast<SizeT>(std::min<std::uint64_t>(d.prop.dicSize, std::max<std::uint64_t>(out.limit, kFirstPiece)));
    d.dic = static_cast<Byte*>(m.memory.take(d.dicBufSize));
    if (d.dic == nullptr)
        return ZipStatus::NeedsMemory;
    LzmaDec_Init(&d);
    for (std::size_t piece = kFirstPiece; out.made < out.limit;) {
        if (d.dicPos == d.dicBufSize)
            d.dicPos = 0;
        const SizeT from = d.dicPos;
        const std::uint64_t room = std::min<std::uint64_t>(d.dicBufSize - from, out.limit - out.made);
        SizeT used = in.fill();
        ELzmaStatus status;
        const SRes r = LzmaDec_DecodeToDic(&d, from + static_cast<SizeT>(std::min<std::uint64_t>(piece, room)),
                                           in.data(), &used, LZMA_FINISH_ANY, &status);
        in.skip(used);
        if (!out.give(d.dic + from, d.dicPos - from))
            return ZipStatus::Stopped;
        if (r != SZ_OK)
            return ZipStatus::Damaged;
        if (status == LZMA_STATUS_FINISHED_WITH_MARK)
            break;
        if (used == 0 && d.dicPos == from)
            return in.ended();
        piece = std::min(piece * 2, kPiece);
    }
    return ZipStatus::Ok;
}

ZipStatus unpackXz(ZipPacked& in, ZipUnpacked& out) {
    [[maybe_unused]] static const bool tables = [] {
        CrcGenerateTable();
        Crc64GenerateTable();
        Sha256Prepare();
        return true;
    }();
    SevenZipMemory m;
    std::vector<unsigned char> buf(kPiece);
    CXzUnpacker u;
    XzUnpacker_Construct(&u, &m.calls);
    const AtEnd end{[&] { XzUnpacker_Free(&u); }};
    XzUnpacker_Init(&u);
    for (std::size_t piece = kFirstPiece;;) {
        SizeT used = in.fill(), got = nextPiece(piece, out);
        ECoderStatus status;
        const SRes r =
            XzUnpacker_Code(&u, buf.data(), &got, in.data(), &used, in.last() ? 1 : 0, CODER_FINISH_ANY, &status);
        in.skip(used);
        if (r == SZ_ERROR_MEM)
            return ZipStatus::NeedsMemory;
        if (r == SZ_ERROR_UNSUPPORTED)
            return ZipStatus::Unsupported;
        if (r != SZ_OK || got > out.limit - out.made)
            return ZipStatus::Damaged;
        if (!out.give(buf.data(), got))
            return ZipStatus::Stopped;
        if (used == 0 && got == 0)
            return in.fill() == 0 && in.last() && XzUnpacker_IsStreamWasFinished(&u) ? ZipStatus::Ok : in.ended();
    }
}

ZipStatus unpackPpmd(ZipPacked& in, ZipUnpacked& out) {
    unsigned char h[2];
    if (!in.read(h, sizeof h))
        return in.ended();
    const unsigned v = h[0] | (h[1] << 8), order = (v & 15u) + 1, megabytes = ((v >> 4) & 255u) + 1, restore = v >> 12;
    if (order < PPMD8_MIN_ORDER)
        return ZipStatus::Damaged;
    if (restore >= PPMD8_RESTORE_METHOD_UNSUPPPORTED)
        return ZipStatus::Unsupported;
    struct Bytes {
        IByteIn calls;  // first: the library hands back its address
        ZipPacked& in;
        bool ended;
    } bytes{{}, in, false};
    bytes.calls.Read = [](IByteInPtr p) -> Byte {
        Bytes& b = *reinterpret_cast<Bytes*>(const_cast<IByteIn*>(p));
        if (b.in.fill() == 0) {
            b.ended = true;
            return 0;
        }
        const Byte c = *b.in.data();
        b.in.skip(1);
        return c;
    };
    SevenZipMemory m;
    std::vector<unsigned char> buf(kPiece);
    CPpmd8 d;
    Ppmd8_Construct(&d);
    const AtEnd end{[&] { Ppmd8_Free(&d, &m.calls); }};
    if (!Ppmd8_Alloc(&d, megabytes << 20, &m.calls))
        return ZipStatus::NeedsMemory;
    d.Stream.In = &bytes.calls;
    if (!Ppmd8_Init_RangeDec(&d))
        return bytes.ended ? in.ended() : ZipStatus::Damaged;
    Ppmd8_Init(&d, order, restore);
    for (std::size_t piece = kFirstPiece; out.made < out.limit;) {
        const std::size_t room = static_cast<std::size_t>(std::min<std::uint64_t>(piece, out.limit - out.made));
        std::size_t got = 0;
        int c = 0;
        while (got < room && !bytes.ended && (c = Ppmd8_DecodeSymbol(&d)) >= 0)
            buf[got++] = static_cast<unsigned char>(c);
        if (bytes.ended)
            return in.ended();
        if (!out.give(buf.data(), got))
            return ZipStatus::Stopped;
        if (c < 0)
            return c == PPMD8_SYM_END ? ZipStatus::Ok : ZipStatus::Damaged;
        piece = std::min(piece * 2, kPiece);
    }
    return ZipStatus::Ok;
}

ZipStatus unpackZstd(ZipPacked& in, ZipUnpacked& out) {
    Memory memory;
    std::vector<unsigned char> buf(kPiece);
    ZSTD_DCtx* const d =
        ZSTD_createDCtx_advanced({[](void* m, std::size_t n) { return static_cast<Memory*>(m)->take(n); },
                                  [](void* m, void* at) { static_cast<Memory*>(m)->give(at); }, &memory});
    if (d == nullptr)
        return ZipStatus::NeedsMemory;
    const AtEnd end{[&] { ZSTD_freeDCtx(d); }};
    ZSTD_DCtx_setParameter(d, ZSTD_d_windowLogMax, 28);  // 256 MB
    bool whole = false;                                  // at the end of a frame
    for (std::size_t piece = kFirstPiece;;) {
        const std::size_t have = in.fill();
        if (have == 0 && whole)
            return in.last() ? ZipStatus::Ok : in.ended();
        ZSTD_inBuffer from = {in.data(), have, 0};
        ZSTD_outBuffer to = {buf.data(), nextPiece(piece, out), 0};
        const std::size_t r = ZSTD_decompressStream(d, &to, &from);
        in.skip(from.pos);
        if (ZSTD_isError(r)) {
            const ZSTD_ErrorCode e = ZSTD_getErrorCode(r);
            return e == ZSTD_error_frameParameter_windowTooLarge || e == ZSTD_error_memory_allocation
                       ? ZipStatus::NeedsMemory
                   : e == ZSTD_error_dictionary_wrong ? ZipStatus::Unsupported
                                                      : ZipStatus::Damaged;
        }
        if (to.pos > out.limit - out.made)
            return ZipStatus::Damaged;
        if (!out.give(buf.data(), to.pos))
            return ZipStatus::Stopped;
        whole = r == 0;
        if (!whole && from.pos == 0 && to.pos == 0)
            return in.ended();
    }
}

}  // namespace

std::size_t ZipPacked::fill() {
    if (pos_ != have_ || left_ == 0 || status_ != ZipStatus::Damaged)
        return have_ - pos_;
    if (have_ != 0)
        buf_.resize(std::min(buf_.size() * 4, kMost));
    pos_ = have_ = 0;
    // A stream that unpacks to nothing would otherwise never ask whether to go on.
    if (!write_(buf_.data(), 0)) {
        status_ = ZipStatus::Stopped;
        return 0;
    }
    const std::size_t n = static_cast<std::size_t>(std::min<std::uint64_t>(buf_.size(), left_));
    if (zip_.read(at_, buf_.data(), n) != n) {
        status_ = ZipStatus::Unreadable;
        return 0;
    }
    at_ += n;
    left_ -= n;
    have_ = n;
    return n;
}

bool ZipPacked::read(void* to, std::size_t n) {
    for (unsigned char* p = static_cast<unsigned char*>(to); n != 0;) {
        const std::size_t part = std::min(n, fill());
        if (part == 0)
            return false;
        std::memcpy(p, data(), part);
        skip(part);
        p += part;
        n -= part;
    }
    return true;
}

bool zipMethodKnown(std::uint16_t method) {
    return method == kDeflate64 || method == kBzip2 || method == kLzma || method == kZstd || method == kXz ||
           method == kPpmd;
}

ZipStatus zipUnpackMethod(std::uint16_t method, ZipPacked& in, ZipUnpacked& out) {
    switch (method) {
    case kDeflate64:
        return unpackDeflate64(in, out);
    case kBzip2:
        return unpackBzip2(in, out);
    case kLzma:
        return unpackLzma(in, out);
    case kZstd:
        return unpackZstd(in, out);
    case kXz:
        return unpackXz(in, out);
    case kPpmd:
        return unpackPpmd(in, out);
    default:
        return ZipStatus::Unsupported;
    }
}

}  // namespace platform
}  // namespace kernel
