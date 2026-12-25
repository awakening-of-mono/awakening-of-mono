#pragma once
// Reads a .zip of any size in place, a buffer at a time (no PS2 equivalent): stored and deflated files, zip64
// included, each checked against its size and CRC-32. The archive's names are untrusted: one that leaves its own folder
// or a link refuses the whole archive. The mod installer keeps its own whole-file reader (mod_lua_backend.cpp).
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
    Damaged,     // or packed in a way this does not read
    Unreadable,  // the source stopped giving bytes
    NotAllowed,  // a path outside the archive's own place, a link, an encrypted file, more than the limits
    Cancelled,
    Stopped,  // the caller's write said no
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

// The files `keep` wants, from the archive's directory. Every entry's name is checked, kept or not.
ZipStatus zipList(const ZipSource& zip, const std::function<bool(const std::string& name)>& keep,
                  std::vector<ZipEntry>& out, const std::atomic<bool>* cancel = nullptr);

// One file's bytes in order to `write`, which returns false to stop.
ZipStatus zipUnpackEntry(const ZipSource& zip, const ZipEntry& e,
                         const std::function<bool(const void* data, std::size_t n)>& write);

// A .gz file of one member, checked against its own size and CRC-32.
ZipStatus gzipUnpack(const ZipSource& gz, std::uint64_t maxUnpacked,
                     const std::function<bool(const void* data, std::size_t n)>& write);

}  // namespace platform
}  // namespace kernel
