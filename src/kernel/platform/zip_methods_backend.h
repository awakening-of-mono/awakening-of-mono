#pragma once
// The ways of packing a .zip entry beside stored and deflated (no PS2 equivalent): Deflate64, BZip2, LZMA, Zstandard,
// XZ and PPMd, each a buffer at a time and within kZipMaxDecoderMemory. The decoders are in third_party/.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "zip_unpack_backend.h"

namespace kernel {
namespace platform {

// An entry's packed bytes. The first pieces are small, for a caller that wants only a file's header.
class ZipPacked {
public:
    ZipPacked(const ZipSource& zip, std::uint64_t at, std::uint64_t size,
              const std::function<bool(const void* data, std::size_t n)>& write)
        : zip_(zip), at_(at), left_(size), write_(write), buf_(kFirst) {}

    // The bytes at hand; none only at the end or after a failure.
    const unsigned char* data() const { return buf_.data() + pos_; }
    std::size_t fill();
    void skip(std::size_t n) { pos_ += n; }
    bool read(void* to, std::size_t n);
    // Nothing after the bytes at hand.
    bool last() const { return left_ == 0; }
    // Why the bytes ended before the decoder did.
    ZipStatus ended() const { return status_; }

private:
    static constexpr std::size_t kFirst = 16 * 1024, kMost = 256 * 1024;
    const ZipSource& zip_;
    std::uint64_t at_, left_;
    const std::function<bool(const void* data, std::size_t n)>& write_;
    std::vector<unsigned char> buf_;
    std::size_t pos_ = 0, have_ = 0;
    ZipStatus status_ = ZipStatus::Damaged;
};

// What an entry unpacks to, counted against the size it may have.
struct ZipUnpacked {
    const std::function<bool(const void* data, std::size_t n)>& write;
    std::uint64_t limit = 0, made = 0;
    std::uint32_t crc = 0;
    bool give(const unsigned char* d, std::size_t n);
};

bool zipMethodKnown(std::uint16_t method);  // of those here
ZipStatus zipUnpackMethod(std::uint16_t method, ZipPacked& in, ZipUnpacked& out);

}  // namespace platform
}  // namespace kernel
