#include "zip_unpack_backend.h"

#include <algorithm>
#include <array>
#include <cstring>

#include "zip_methods_backend.h"

// bimg's miniz, its inflater only, under names of this file's own: bimg links two copies that clash once anything else
// calls one.
#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_DEFLATE_APIS
#define MINIZ_NO_ARCHIVE_APIS
#define MINIZ_NO_ZLIB_APIS
#define MINIZ_NO_MALLOC
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#define miniz_def_alloc_func aomzip_miniz_alloc
#define miniz_def_free_func aomzip_miniz_free
#define miniz_def_realloc_func aomzip_miniz_realloc
#define mz_adler32 aomzip_mz_adler32
#define mz_crc32 aomzip_mz_crc32
#define mz_free aomzip_mz_free
#define mz_version aomzip_mz_version
#define tinfl_decompress aomzip_tinfl_decompress
#define tinfl_decompress_mem_to_heap aomzip_tinfl_mem_to_heap
#define tinfl_decompress_mem_to_mem aomzip_tinfl_mem_to_mem
#define tinfl_decompress_mem_to_callback aomzip_tinfl_mem_to_callback
#define tinfl_decompressor_alloc aomzip_tinfl_alloc
#define tinfl_decompressor_free aomzip_tinfl_free
#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include <tinyexr/deps/miniz/miniz.c>
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace kernel {
namespace platform {

namespace {

constexpr std::size_t kInBuffer = 256 * 1024;
constexpr std::size_t kWindow = 256 * 1024;  // inflate's output ring: a power of two, 32 KB or more
constexpr std::uint32_t kLocalSig = 0x04034B50u, kEntrySig = 0x02014B50u, kEndSig = 0x06054B50u,
                        kEnd64Sig = 0x06064B50u, kLocator64Sig = 0x07064B50u, kSplitSig = 0x08074B50u;

std::uint32_t u16(const unsigned char* p) {
    return static_cast<std::uint32_t>(p[0] | (p[1] << 8));
}
std::uint32_t u32(const unsigned char* p) {
    return u16(p) | (u16(p + 2) << 16);
}
std::uint64_t u64(const unsigned char* p) {
    return u32(p) | (static_cast<std::uint64_t>(u32(p + 4)) << 32);
}

std::uint32_t crcUpdate(std::uint32_t c, const unsigned char* d, std::size_t n) {
    static const auto table = [] {
        std::array<std::uint32_t, 256> t{};
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t v = i;
            for (int k = 0; k < 8; ++k)
                v = (v & 1u) ? 0xEDB88320u ^ (v >> 1) : v >> 1;
            t[i] = v;
        }
        return t;
    }();
    c = ~c;
    for (std::size_t i = 0; i < n; ++i)
        c = table[(c ^ d[i]) & 0xFFu] ^ (c >> 8);
    return ~c;
}

bool readAt(const ZipSource& zip, std::uint64_t at, void* to, std::size_t n) {
    return at <= zip.size && n <= zip.size - at && zip.read(at, to, n) == n;
}

// name as a relative '/'-separated path; false for one that is absolute, names a drive or leaves its folder. Windows
// drops a part's trailing dots and spaces, so ".. " counts as "..".
bool relativePath(std::string& name) {
    std::replace(name.begin(), name.end(), '\\', '/');
    while (name.rfind("./", 0) == 0)
        name.erase(0, 2);
    if (name.empty() || name.size() > 1024 || name.front() == '/' || name.find('\0') != std::string::npos ||
        (name.size() > 1 && name[1] == ':'))
        return false;
    for (std::size_t start = 0; start < name.size();) {
        const std::size_t slash = std::min(name.find('/', start), name.size());
        if (name.substr(start, slash - start).find_last_not_of(". ") == std::string::npos)
            return false;
        start = slash + 1;
    }
    return true;
}

// The entry is a link, a device or a pipe: the type bits a Unix archiver keeps, or Windows' reparse attribute.
bool linkEntry(std::uint32_t madeBy, std::uint32_t attributes) {
    const std::uint32_t host = madeBy >> 8;
    if (host == 3 || host == 19) {
        const std::uint32_t type = (attributes >> 16) & 0170000u;
        return type != 0 && type != 0100000u && type != 0040000u;
    }
    return (attributes & 0x400u) != 0;
}

struct Directory {
    std::uint64_t at = 0, size = 0, count = 0;
};

ZipStatus findDirectory(const ZipSource& zip, Directory& d) {
    unsigned char head[6] = {};
    if (zip.size < 22)
        return ZipStatus::NotZip;
    if (!readAt(zip, 0, head, sizeof head))
        return ZipStatus::Unreadable;
    if (otherArchive(head))
        return ZipStatus::OtherArchive;
    const std::size_t n = static_cast<std::size_t>(std::min<std::uint64_t>(zip.size, 22 + 0xFFFF));
    std::vector<unsigned char> tail(n);
    if (!readAt(zip, zip.size - n, tail.data(), n))
        return ZipStatus::Unreadable;
    std::size_t end = n;
    for (std::size_t back = 22; back <= n && end == n; ++back)
        if (u32(&tail[n - back]) == kEndSig && 22 + u16(&tail[n - back + 20]) <= back)
            end = n - back;
    if (end == n)
        return u32(head) == kLocalSig   ? ZipStatus::Damaged
               : u32(head) == kSplitSig ? ZipStatus::Unsupported
                                        : ZipStatus::NotZip;
    const unsigned char* const e = &tail[end];
    const std::uint64_t endAt = zip.size - n + end;
    std::uint64_t limit = endAt;
    d = {u32(e + 16), u32(e + 12), u16(e + 10)};
    bool split = u16(e + 4) != 0 && u16(e + 4) != 0xFFFFu;
    unsigned char loc[20], e64[56];
    if (endAt >= 20 && readAt(zip, endAt - 20, loc, 20) && u32(loc) == kLocator64Sig) {
        const std::uint64_t at = u64(loc + 8);
        if (!readAt(zip, at, e64, 56) || u32(e64) != kEnd64Sig)
            return ZipStatus::Damaged;
        d = {u64(e64 + 48), u64(e64 + 40), u64(e64 + 32)};
        split = u32(e64 + 16) != 0;
        limit = at;
    }
    if (split)
        return ZipStatus::Unsupported;
    if (d.at > limit || d.size > limit - d.at)
        return ZipStatus::Damaged;
    return d.count > kZipMaxEntries ? ZipStatus::NotAllowed : ZipStatus::Ok;
}

// The archive's directory in order, through one buffer.
struct Reader {
    const ZipSource& zip;
    std::uint64_t at, end;
    std::vector<unsigned char> buf;
    std::size_t pos = 0, have = 0;
    ZipStatus status = ZipStatus::Ok;

    // The next n bytes (n <= kInBuffer), valid until the next call; null with `status` set when there are none.
    const unsigned char* take(std::size_t n) {
        if (have - pos < n) {
            std::memmove(buf.data(), buf.data() + pos, have - pos);
            have -= pos;
            pos = 0;
            const std::size_t more = static_cast<std::size_t>(std::min<std::uint64_t>(buf.size() - have, end - at));
            if (more != 0 && !readAt(zip, at, buf.data() + have, more)) {
                status = ZipStatus::Unreadable;
                return nullptr;
            }
            at += more;
            have += more;
            if (have < n) {
                status = ZipStatus::Damaged;
                return nullptr;
            }
        }
        const unsigned char* const p = buf.data() + pos;
        pos += n;
        return p;
    }
    bool done() const { return pos == have && at == end; }
};

// The 64-bit values of an entry whose 32-bit fields are all ones, in the order the format gives them.
bool zip64Fields(const unsigned char* extra, std::size_t n, ZipEntry& e) {
    std::uint64_t* const fields[3] = {&e.unpacked, &e.packed, &e.local};
    bool need = false;
    for (const std::uint64_t* f : fields)
        need = need || *f == 0xFFFFFFFFu;
    if (!need)
        return true;
    for (std::size_t i = 0; i + 4 <= n;) {
        const std::size_t len = u16(extra + i + 2);
        if (i + 4 + len > n)
            return false;
        if (u16(extra + i) == 0x0001) {
            std::size_t k = i + 4;
            for (std::uint64_t* f : fields) {
                if (*f != 0xFFFFFFFFu)
                    continue;
                if (k + 8 > i + 4 + len)
                    return false;
                *f = u64(extra + k);
                k += 8;
            }
            return true;
        }
        i += 4 + len;
    }
    return false;
}

// One deflate stream inside the `left` bytes at `at`; `left` ends as the bytes after the stream.
ZipStatus inflate(const ZipSource& zip, std::uint64_t at, std::uint64_t& left, ZipUnpacked& o) {
    std::vector<unsigned char> in(kInBuffer), ring(kWindow);
    const auto inflater = std::make_unique<tinfl_decompressor>();
    tinfl_init(inflater.get());
    for (std::size_t outAt = 0, pos = 0, have = 0;;) {
        if (pos == have) {
            have = static_cast<std::size_t>(std::min<std::uint64_t>(in.size(), left));
            pos = 0;
            if (have != 0 && !readAt(zip, at, in.data(), have))
                return ZipStatus::Unreadable;
            at += have;
            left -= have;
        }
        std::size_t used = have - pos, got = kWindow - outAt;
        const tinfl_status st =
            tinfl_decompress(inflater.get(), in.data() + pos, &used, ring.data(), ring.data() + outAt, &got,
                             left != 0 ? static_cast<mz_uint32>(TINFL_FLAG_HAS_MORE_INPUT) : 0u);
        pos += used;
        if (got > o.limit - o.made)
            return ZipStatus::Damaged;
        if (!o.give(ring.data() + outAt, got))
            return ZipStatus::Stopped;
        outAt = (outAt + got) & (kWindow - 1);
        if (st == TINFL_STATUS_DONE) {
            left += have - pos;
            return ZipStatus::Ok;
        }
        if (st < TINFL_STATUS_DONE || (st == TINFL_STATUS_NEEDS_MORE_INPUT && left == 0))
            return ZipStatus::Damaged;
    }
}

}  // namespace

bool ZipUnpacked::give(const unsigned char* d, std::size_t n) {
    made += n;
    crc = crcUpdate(crc, d, n);
    return n == 0 || write(d, n);
}

bool otherArchive(const unsigned char* head) {
    return std::memcmp(head, "7z\xBC\xAF\x27\x1C", 6) == 0 || std::memcmp(head, "Rar!\x1A\x07", 6) == 0;
}

bool zipSeekable(std::FILE* f) {
#ifdef _WIN32
    return _fseeki64(f, 0, SEEK_END) == 0 && _ftelli64(f) >= 0;
#else
    return fseeko(f, 0, SEEK_END) == 0 && ftello(f) >= 0;
#endif
}

ZipSource zipFileSource(std::shared_ptr<std::FILE> f) {
    ZipSource s;
    if (!f || !zipSeekable(f.get()))
        return s;
#ifdef _WIN32
    s.size = static_cast<std::uint64_t>(_ftelli64(f.get()));
#else
    s.size = static_cast<std::uint64_t>(ftello(f.get()));
#endif
    // Every read here is a large one of its own.
    std::setvbuf(f.get(), nullptr, _IONBF, 0);
    s.read = [f](std::uint64_t at, void* to, std::size_t n) -> std::size_t {
#ifdef _WIN32
        if (_fseeki64(f.get(), static_cast<long long>(at), SEEK_SET) != 0)
            return 0;
#else
        if (fseeko(f.get(), static_cast<off_t>(at), SEEK_SET) != 0)
            return 0;
#endif
        return std::fread(to, 1, n, f.get());
    };
    return s;
}

ZipStatus zipList(const ZipSource& zip, const std::function<bool(const std::string& name)>& keep,
                  std::vector<ZipEntry>& out, const std::atomic<bool>* cancel) {
    out.clear();
    if (!zip.read)
        return ZipStatus::Unreadable;
    Directory d;
    if (const ZipStatus s = findDirectory(zip, d); s != ZipStatus::Ok)
        return s;
    Reader r{zip, d.at, d.at + d.size, std::vector<unsigned char>(kInBuffer)};
    std::uint64_t seen = 0, total = 0;
    while (!r.done()) {
        if (cancel != nullptr && cancel->load())
            return ZipStatus::Cancelled;
        const unsigned char* p = r.take(46);
        if (p == nullptr)
            return r.status;
        if (u32(p) != kEntrySig)
            return ZipStatus::Damaged;
        if (++seen > kZipMaxEntries)
            return ZipStatus::NotAllowed;
        const std::uint32_t madeBy = u16(p + 4), flags = u16(p + 8), attributes = u32(p + 38);
        const std::size_t nameLen = u16(p + 28), extraLen = u16(p + 30), commentLen = u16(p + 32);
        ZipEntry e;
        e.method = static_cast<std::uint16_t>(u16(p + 10));
        e.crc = u32(p + 16);
        e.packed = u32(p + 20);
        e.unpacked = u32(p + 24);
        e.local = u32(p + 42);
        p = r.take(nameLen + extraLen + commentLen);
        if (p == nullptr)
            return r.status;
        e.name.assign(reinterpret_cast<const char*>(p), nameLen);
        if (!relativePath(e.name) || linkEntry(madeBy, attributes))
            return ZipStatus::NotAllowed;
        if (e.name.back() == '/' || !keep(e.name))
            continue;
        if (!zip64Fields(p + nameLen, extraLen, e) || e.packed > zip.size || e.local > zip.size)
            return ZipStatus::Damaged;
        if ((flags & 1u) != 0 || (e.method != 0 && e.method != 8 && !zipMethodKnown(e.method)))
            return ZipStatus::Unsupported;
        if (e.unpacked > kZipMaxUnpacked || (total += e.unpacked) > kZipMaxUnpacked)
            return ZipStatus::NotAllowed;
        out.push_back(std::move(e));
    }
    // Without zip64 the count wraps at 65536.
    return (seen & 0xFFFFu) == (d.count & 0xFFFFu) ? ZipStatus::Ok : ZipStatus::Damaged;
}

ZipStatus zipUnpackEntry(const ZipSource& zip, const ZipEntry& e,
                         const std::function<bool(const void* data, std::size_t n)>& write) {
    unsigned char h[30];
    if (e.local > zip.size || zip.size - e.local < 30)
        return ZipStatus::Damaged;
    if (!readAt(zip, e.local, h, 30))
        return ZipStatus::Unreadable;
    if (u32(h) != kLocalSig)
        return ZipStatus::Damaged;
    std::uint64_t at = e.local + 30 + u16(h + 26) + u16(h + 28), left = e.packed;
    if (at > zip.size || left > zip.size - at || (e.method == 0 && e.packed != e.unpacked))
        return ZipStatus::Damaged;
    ZipUnpacked o{write, e.unpacked};
    if (e.method == 0) {
        std::vector<unsigned char> in(kInBuffer);
        while (left != 0) {
            const std::size_t have = static_cast<std::size_t>(std::min<std::uint64_t>(in.size(), left));
            if (!readAt(zip, at, in.data(), have))
                return ZipStatus::Unreadable;
            at += have;
            left -= have;
            if (!o.give(in.data(), have))
                return ZipStatus::Stopped;
        }
    } else if (e.method == 8) {
        if (const ZipStatus s = inflate(zip, at, left, o); s != ZipStatus::Ok)
            return s;
    } else {
        ZipPacked in(zip, at, left, write);
        if (const ZipStatus s = zipUnpackMethod(e.method, in, o); s != ZipStatus::Ok)
            return s;
    }
    return o.made == e.unpacked && o.crc == e.crc ? ZipStatus::Ok : ZipStatus::Damaged;
}

bool zipSlowStart(const ZipEntry& e) {
    return e.method == 12;
}

ZipStatus gzipUnpack(const ZipSource& gz, std::uint64_t maxUnpacked,
                     const std::function<bool(const void* data, std::size_t n)>& write) {
    unsigned char h[10], end[8];
    if (!gz.read || !readAt(gz, 0, h, 10))
        return ZipStatus::Unreadable;
    if (h[0] != 0x1F || h[1] != 0x8B)
        return ZipStatus::NotZip;
    if (h[2] != 8 || (h[3] & 0xE0u) != 0)
        return ZipStatus::Damaged;
    std::uint64_t at = 10;
    if ((h[3] & 4u) != 0) {  // extra field
        if (!readAt(gz, at, h, 2))
            return ZipStatus::Damaged;
        at += 2 + u16(h);
    }
    for (const unsigned flag : {8u, 16u})  // file name, comment
        if ((h[3] & flag) != 0)
            for (unsigned char c = 1; c != 0; ++at)
                if (!readAt(gz, at, &c, 1))
                    return ZipStatus::Damaged;
    if ((h[3] & 2u) != 0)  // header checksum
        at += 2;
    if (at + 8 > gz.size)
        return ZipStatus::Damaged;
    std::uint64_t left = gz.size - 8 - at;
    ZipUnpacked o{write, maxUnpacked};
    if (const ZipStatus s = inflate(gz, at, left, o); s != ZipStatus::Ok)
        return s;
    if (!readAt(gz, gz.size - 8, end, 8))
        return ZipStatus::Unreadable;
    return left == 0 && u32(end) == o.crc && u32(end + 4) == static_cast<std::uint32_t>(o.made) ? ZipStatus::Ok
                                                                                                : ZipStatus::Damaged;
}

}  // namespace platform
}  // namespace kernel
