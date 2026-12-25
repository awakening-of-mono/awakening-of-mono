#pragma once
// Host first-start import (PC upgrade; no PS2 equivalent): the
// shared core, with no UI. Reads a game image only through a read-bytes function, as character::convert
// reads the disc, because Android's picker returns a handle and no path. The ISO9660 root of the image is
// checked, every root file copied into a temporary folder with a CRC-32 of each part, and the folder renamed
// when complete, so an interrupted import never looks finished.
#include <SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

#include "../memory/module_data_backend.h"
#include "character_voice_backend.h"
#include "nico_overlay_backend.h"

namespace kernel {
namespace disc_import {

namespace fs = std::filesystem;

// Bytes [off, off+n) of the image; returns the count read (short only at its end or on a read error).
using ReadFn = std::function<size_t(uint64_t, void*, size_t)>;

constexpr uint64_t kSector = 2048;
constexpr const char* kGameDataFolder = "game_data";
constexpr const char* kGameDataTemp = "game_data.tmp";
constexpr size_t kPartCount = 5;

struct AcceptedPart {
    const char* name;
    uint64_t size;
    uint32_t crc;
};
struct AcceptedSet {
    const char* boot;  // SYSTEM.CNF BOOT2
    AcceptedPart parts[kPartCount];
};

// Another genuine pressing is one more row. Measured from the European image.
inline constexpr AcceptedSet kAcceptedSets[] = {
    {"SCES_533.26",
     {{"NICO.DAT", 1073741824ull, 0xa8a6f655u},
      {"XAB", 1073741824ull, 0x7eaa77c5u},
      {"XAC", 1073741824ull, 0x0986591du},
      {"XAD", 1073741824ull, 0x08c6ec77u},
      {"XAE", 314316264ull, 0x03cf6667u}}},
};

// An open disc of an accepted release that holds fewer bytes than it: a part is missing or cut short. The parts may be
// joined in one NICO.DAT, and a modified disc may be larger. Reads past the end give nothing, so the game would start
// and stop on an unrelated error.
inline bool cutShort(const NicoDisc& disc) {
    bool known = false;
    for (const AcceptedSet& set : kAcceptedSets) {
        if (disc.bootElf != set.boot)
            continue;
        uint64_t bytes = 0;
        for (const AcceptedPart& p : set.parts)
            bytes += p.size;
        if (disc.size() >= bytes)
            return false;
        known = true;
    }
    return known;
}

enum class Status { Ok, NotImage, WrongRelease, Partial, Damaged, NoSpace, Cancelled };

inline const char* statusName(Status s) {
    switch (s) {
    case Status::Ok:
        return "ok";
    case Status::NotImage:
        return "check 1 failed: not an image";
    case Status::WrongRelease:
        return "check 2 failed: different release";
    case Status::Partial:
        return "check 3 failed: incomplete";
    case Status::Damaged:
        return "check 4 failed: damaged or modified";
    case Status::NoSpace:
        return "not enough space, or the copy could not be written";
    case Status::Cancelled:
        return "cancelled";
    }
    return "?";
}

struct RootFile {
    std::string name;
    uint64_t lba = 0, size = 0;
};

struct Inspection {
    Status status = Status::NotImage;
    std::vector<RootFile> files;  // ascending lba; the root's regular files only
    std::vector<size_t> sets;     // indices into kAcceptedSets still possible
    uint64_t totalBytes = 0;
};

inline uint32_t le32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
           static_cast<uint32_t>(p[3]) << 24;
}

// An ISO name without its version and the trailing dot of a name with no extension ("XAB.;1"); empty when it
// is not a plain file name, so a crafted image cannot name a path outside the folder.
inline std::string cleanName(std::string n) {
    const size_t semi = n.find(';');
    if (semi != std::string::npos)
        n.resize(semi);
    while (!n.empty() && n.back() == '.')
        n.pop_back();
    if (n.empty())
        return {};
    for (char c : n) {
        const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' ||
                        c == '.' || c == '-';
        if (!ok)
            return {};
    }
    return n;
}

// SYSTEM.CNF's BOOT2 value without device and version ("cdrom0:\SCES_533.26;1" -> "SCES_533.26").
inline std::string bootName(const std::string& cnf) {
    size_t at = 0;
    while (at < cnf.size()) {
        size_t end = cnf.find('\n', at);
        if (end == std::string::npos)
            end = cnf.size();
        const std::string line = cnf.substr(at, end - at);
        at = end + 1;
        if (line.compare(0, 5, "BOOT2") != 0)
            continue;
        const size_t a = line.find_last_of("\\:");
        if (a == std::string::npos)
            return {};
        const size_t b = line.find(';', a);
        std::string name = line.substr(a + 1, b == std::string::npos ? std::string::npos : b - a - 1);
        while (!name.empty() && (name.back() == '\r' || name.back() == ' '))
            name.pop_back();
        return name;
    }
    return {};
}

// Checks 1 to 3. On Ok, files holds the root's regular files and sets the releases they can still be.
inline Inspection inspect(const ReadFn& read) {
    Inspection out;
    uint8_t pvd[kSector];
    // Check 1: a primary volume descriptor at sector 16.
    if (read(16 * kSector, pvd, kSector) != kSector || pvd[0] != 1 || std::memcmp(pvd + 1, "CD001", 5) != 0 ||
        pvd[6] != 1)
        return out;

    const uint8_t* const rootRec = pvd + 156;
    const uint64_t rootLba = le32(rootRec + 2), rootSize = le32(rootRec + 10);
    if (rootLba == 0 || rootSize == 0 || rootSize > 16 * 1024 * 1024)
        return out;
    std::vector<uint8_t> dir(static_cast<size_t>(rootSize));
    if (read(rootLba * kSector, dir.data(), dir.size()) != dir.size()) {
        out.status = Status::Partial;
        return out;
    }
    for (size_t at = 0; at + 34 <= dir.size();) {
        const size_t len = dir[at];
        if (len == 0) {
            at = (at / kSector + 1) * kSector;
            continue;
        }
        if (at + len > dir.size())
            break;
        const uint8_t flags = dir[at + 25];
        const size_t nameLen = dir[at + 32];
        if (!(flags & 2) && nameLen > 0 && 33 + nameLen <= len) {
            std::string n = cleanName(std::string(reinterpret_cast<const char*>(&dir[at + 33]), nameLen));
            if (!n.empty())
                out.files.push_back({std::move(n), le32(&dir[at + 2]), le32(&dir[at + 10])});
        }
        at += len;
    }
    std::sort(out.files.begin(), out.files.end(), [](const RootFile& a, const RootFile& b) { return a.lba < b.lba; });
    auto find = [&](const char* name) -> const RootFile* {
        for (const RootFile& f : out.files)
            if (f.name == name)
                return &f;
        return nullptr;
    };

    // Check 2: the release.
    out.status = Status::WrongRelease;
    const RootFile* const cnfFile = find("SYSTEM.CNF");
    if (!cnfFile)
        return out;
    std::string cnf(static_cast<size_t>(std::min<uint64_t>(cnfFile->size, 4096)), '\0');
    if (read(cnfFile->lba * kSector, cnf.data(), cnf.size()) != cnf.size()) {
        out.status = Status::Partial;
        return out;
    }
    const std::string boot = bootName(cnf);
    std::vector<size_t> releases;
    for (size_t k = 0; k < sizeof(kAcceptedSets) / sizeof(kAcceptedSets[0]); ++k)
        if (boot == kAcceptedSets[k].boot)
            releases.push_back(k);
    if (releases.empty())
        return out;

    // Check 3: the parts present, the sizes listed, on consecutive sectors, and all of it readable.
    out.status = Status::Partial;
    for (const size_t k : releases) {
        const AcceptedSet& set = kAcceptedSets[k];
        bool ok = true;
        uint64_t next = 0;
        for (size_t i = 0; ok && i < kPartCount; ++i) {
            const RootFile* const f = find(set.parts[i].name);
            ok = f != nullptr && f->size == set.parts[i].size && (i == 0 || f->lba == next);
            if (ok)
                next = f->lba + (f->size + kSector - 1) / kSector;
        }
        if (ok)
            out.sets.push_back(k);
    }
    if (out.sets.empty())
        return out;
    for (const RootFile& f : out.files) {
        uint8_t last = 0;
        if (f.size != 0 && read(f.lba * kSector + f.size - 1, &last, 1) != 1) {
            out.sets.clear();
            return out;
        }
        out.totalBytes += f.size;
    }
    out.status = Status::Ok;
    return out;
}

// An image file as a ReadFn's source: a UTF-8 path, or a file the picker handed over open.
struct ImageFile {
    std::shared_ptr<std::FILE> picked;
    std::FILE* fp = nullptr;
    explicit ImageFile(const std::string& path) { fp = NicoOverlay::openPath(NicoOverlay::u8p(path)); }
    explicit ImageFile(std::shared_ptr<std::FILE> file) : picked(std::move(file)), fp(picked.get()) {}
    ~ImageFile() {
        if (fp && !picked)
            std::fclose(fp);
    }
    // False for a pipe, which some document providers give: the checks read out of order.
    bool readable() const { return fp && std::fseek(fp, 0, SEEK_SET) == 0; }
    ImageFile(const ImageFile&) = delete;
    ImageFile& operator=(const ImageFile&) = delete;
    size_t read(uint64_t off, void* dst, size_t n) {
        nicoSeek(fp, off);
        const size_t got = std::fread(dst, 1, n, fp);
#ifdef __ANDROID__
        // The image is read once: its pages leave the cache behind the copy (see copyFiles).
        posix_fadvise(fileno(fp), static_cast<off_t>(off), static_cast<off_t>(got), POSIX_FADV_DONTNEED);
#endif
        return got;
    }
};

struct Progress {
    std::atomic<uint64_t> done{0};
    std::atomic<uint64_t> total{0};
    std::atomic<bool> cancel{false};
};

inline std::FILE* openForWrite(const fs::path& p) {
#ifdef _WIN32
    return _wfopen(p.c_str(), L"wb");
#else
    return std::fopen(p.c_str(), "wb");
#endif
}

// On the device before the rename, so a power cut cannot leave a finished-looking folder of unwritten pages.
inline bool closeDurably(std::FILE* f) {
    bool ok = std::fflush(f) == 0;
#ifdef _WIN32
    ok = _commit(_fileno(f)) == 0 && ok;
#else
    ok = fsync(fileno(f)) == 0 && ok;
#endif
    return std::fclose(f) == 0 && ok;
}

// Check 4 and the copy: every root file into tmp, each part's CRC-32 against the releases still possible.
inline Status copyFiles(const ReadFn& read, Inspection& in, const fs::path& tmp, Progress& prog) {
    const size_t kChunk = 4 * 1024 * 1024;
    std::vector<uint8_t> buf(kChunk);
    for (const RootFile& f : in.files) {
        std::FILE* out = openForWrite(tmp / NicoOverlay::u8p(f.name));
        if (!out) {
            std::fprintf(stderr, "[import] cannot create %s\n", f.name.c_str());
            return Status::NoSpace;
        }
        uint32_t crc = 0;
#ifdef __ANDROID__
        constexpr uint64_t kWindow = 32ull * 1024 * 1024;
        uint64_t lastWindow = 0, window = 0;
#endif
        for (uint64_t at = 0; at < f.size;) {
            if (prog.cancel.load()) {
                std::fclose(out);
                return Status::Cancelled;
            }
            const size_t n = static_cast<size_t>(std::min<uint64_t>(kChunk, f.size - at));
            if (read(f.lba * kSector + at, buf.data(), n) != n) {
                std::fclose(out);
                std::fprintf(stderr, "[import] %s: read failed at %llu\n", f.name.c_str(),
                             static_cast<unsigned long long>(at));
                return Status::Damaged;
            }
            if (std::fwrite(buf.data(), 1, n, out) != n) {
                std::fclose(out);
                std::fprintf(stderr, "[import] %s: write failed at %llu\n", f.name.c_str(),
                             static_cast<unsigned long long>(at));
                return Status::NoSpace;
            }
            crc = character::voiceCrc32Update(crc, buf.data(), n);
            at += n;
            prog.done.fetch_add(n);
#ifdef __ANDROID__
            if (at - window >= kWindow || at == f.size) {
                // Unbounded dirty pages of the 4.6 GB copy got the app killed by lmkd at ~83% (RP6, image read
                // through the picker's descriptor). Each window is started to the device as written; the one before
                // it is waited for and dropped from the cache, so at most two windows are ever dirty.
                std::fflush(out);
                const int fd = fileno(out);
                sync_file_range(fd, static_cast<off64_t>(window), static_cast<off64_t>(at - window),
                                SYNC_FILE_RANGE_WRITE);
                if (window > lastWindow) {
                    sync_file_range(fd, static_cast<off64_t>(lastWindow), static_cast<off64_t>(window - lastWindow),
                                    SYNC_FILE_RANGE_WAIT_BEFORE | SYNC_FILE_RANGE_WRITE | SYNC_FILE_RANGE_WAIT_AFTER);
                    posix_fadvise(fd, static_cast<off_t>(lastWindow), static_cast<off_t>(window - lastWindow),
                                  POSIX_FADV_DONTNEED);
                }
                lastWindow = window;
                window = at;
            }
#endif
        }
        if (!closeDurably(out)) {
            std::fprintf(stderr, "[import] %s: could not be finished\n", f.name.c_str());
            return Status::NoSpace;
        }
        std::vector<size_t> still;
        bool isPart = false;
        for (const size_t k : in.sets) {
            bool keep = true;
            for (const AcceptedPart& p : kAcceptedSets[k].parts) {
                if (f.name == p.name) {
                    isPart = true;
                    keep = crc == p.crc;
                }
            }
            if (keep)
                still.push_back(k);
        }
        in.sets = std::move(still);
        if (isPart && in.sets.empty()) {
            std::fprintf(stderr, "[import] %s: CRC-32 %08x matches no accepted set\n", f.name.c_str(), crc);
            return Status::Damaged;
        }
    }
    return Status::Ok;
}

// The free space on root's volume against the image's root files. AOM_IMPORT_FAKE_FREE (the environment, for the
// self-test) stands in for the volume's bytes.
inline Status checkSpace(const Inspection& in, const fs::path& root) {
    std::error_code ec;
    fs::create_directories(root, ec);
    uint64_t freeBytes = fs::space(root, ec).available;
    if (ec)
        freeBytes = 0;
    if (const char* fake = std::getenv("AOM_IMPORT_FAKE_FREE"); fake && *fake)
        freeBytes = std::strtoull(fake, nullptr, 0);
    if (freeBytes >= in.totalBytes)
        return Status::Ok;
    std::fprintf(stderr, "[import] %llu bytes free, %llu needed\n", static_cast<unsigned long long>(freeBytes),
                 static_cast<unsigned long long>(in.totalBytes));
    return Status::NoSpace;
}

// The whole import into root/game_data, through root/game_data.tmp. Cancel and failure delete the temporary folder.
inline Status importImage(const ReadFn& read, Inspection& in, const fs::path& root, Progress& prog) {
    if (in.status != Status::Ok)
        return in.status;
    std::error_code ec;
    fs::create_directories(root, ec);
    const fs::path tmp = root / kGameDataTemp, dest = root / kGameDataFolder;
    prog.total.store(in.totalBytes);
    prog.done.store(0);
    fs::remove_all(tmp, ec);
    ec.clear();
    fs::create_directories(tmp, ec);
    if (ec) {
        std::fprintf(stderr, "[import] cannot create the temporary folder: %s\n", ec.message().c_str());
        return Status::NoSpace;
    }
    Status st = copyFiles(read, in, tmp, prog);
    // The rest of check 4: the modules, which the parts' CRC-32s do not cover.
    if (st == Status::Ok) {
        const std::vector<uint8_t> modules = module_data::buildFrom(tmp, [](const fs::path& p) { return p; });
        if (modules.empty())
            st = Status::Damaged;
        else if (!module_data::writeAll(root / module_data::kFileName, modules))
            std::fprintf(stderr, "[import] %s could not be written; the next start builds it\n",
                         module_data::kFileName);
    }
    if (st == Status::Ok) {
        // root/game_data holds no NICO.DAT, or data whose modules are damaged, or the import would not run. A scanner
        // can hold a just-written file for a moment on Windows and fail the rename.
        fs::remove_all(dest, ec);
        for (int attempt = 0; attempt < 20; ++attempt) {
            ec.clear();
            fs::rename(tmp, dest, ec);
            if (!ec)
                break;
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
        }
        if (ec) {
            std::fprintf(stderr, "[import] cannot rename the temporary folder: %s\n", ec.message().c_str());
            st = Status::NoSpace;
        }
#ifndef _WIN32
        // The rename and the entries of dest's files are directory data, durable only once the directories are.
        if (!ec)
            for (const fs::path& d : {dest, root}) {
                const int fd = ::open(d.c_str(), O_RDONLY | O_DIRECTORY);
                if (fd >= 0) {
                    ::fsync(fd);
                    ::close(fd);
                }
            }
#endif
    }
    if (st != Status::Ok)
        fs::remove_all(tmp, ec);
    return st;
}

}  // namespace disc_import
}  // namespace kernel
