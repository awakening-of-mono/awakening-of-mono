#pragma once
// Reads a .zip of any size in place, a buffer at a time (no PS2 equivalent), zip64 included: stored and deflated files,
// and the methods of zip_methods_backend.h. Each file is checked against its size and CRC-32. The archive's names are
// untrusted: one that leaves its own folder or a link refuses the whole archive.
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace kernel {
namespace platform {

enum class ZipStatus {
    Ok,
    NotZip,
    Damaged,
    Unreadable,  // the source stopped giving bytes
    NotAllowed,  // a path outside the archive's own place, a link, more than the limits
    Cancelled,
    Stopped,       // the caller's write said no
    Unsupported,   // another method, an encrypted file, one part of a split archive
    NeedsMemory,   // a file takes more than kZipMaxDecoderMemory to unpack, or than there is
    OtherArchive,  // a .7z or .rar
};

struct ZipSource {
    std::uint64_t size = 0;
    std::function<std::size_t(std::uint64_t at, void* to, std::size_t n)> read;
};
// `f` must be seekable (zipSeekable); it is kept open as long as the source.
ZipSource zipFileSource(std::shared_ptr<std::FILE> f);
bool zipSeekable(std::FILE* f);

struct ZipEntry {
    std::string name;  // '/'-separated, relative, no ".." part
    std::uint64_t packed = 0, unpacked = 0, local = 0;
    std::uint32_t crc = 0;
    std::uint16_t method = 0;
};

constexpr std::uint64_t kZipMaxEntries = 200000;
constexpr std::uint64_t kZipMaxUnpacked = 64ull << 30;  // of the files kept
// PPMd's largest model and the usual packers' largest dictionary are 256 MB; the rest is for the tables.
constexpr std::uint64_t kZipMaxDecoderMemory = (256ull + 8) << 20;

// `head`: a file's first bytes, 6 or more.
bool otherArchive(const unsigned char* head);

// The files `keep` wants, from the archive's directory. Every entry's name is checked, kept or not.
ZipStatus zipList(const ZipSource& zip, const std::function<bool(const std::string& name)>& keep,
                  std::vector<ZipEntry>& out, const std::atomic<bool>* cancel = nullptr);

// One file's bytes in order to `write`, which returns false to stop. It is also asked with no bytes (n 0), and gets the
// first ones in small pieces.
ZipStatus zipUnpackEntry(const ZipSource& zip, const ZipEntry& e,
                         const std::function<bool(const void* data, std::size_t n)>& write);

// The entry's first bytes come only with a whole block of up to 900 KB: BZip2 packs so.
bool zipSlowStart(const ZipEntry& e);

// A .gz file of one member, checked against its own size and CRC-32.
ZipStatus gzipUnpack(const ZipSource& gz, std::uint64_t maxUnpacked,
                     const std::function<bool(const void* data, std::size_t n)>& write);

}  // namespace platform
}  // namespace kernel
