#pragma once
// Texture packs added from a .zip and removed from inside the game (PC upgrade, no PS2 equivalent): the work behind
// the Texture Pack option (gamecore/ui/texture_pack_ui_backend.h), on threads of its own. A pack is unpacked into
// kWorkFolder inside texture_packs, so on the same volume, prepared there (texture_pack_levels_backend.h), and renamed
// into place at the end: a cancel, a failure or a killed run never leaves half a pack, and a pack being replaced stays
// whole until then. Only the files the pack loader
// reads are unpacked (texpack::replacementFile), so the readmes and texture dumps of an archive are left out.
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <system_error>
#include <thread>
#include <unordered_set>
#include <utility>
#include <vector>
#ifndef _WIN32
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#endif

#include "../../kernel/platform/added_file_backend.h"
#include "../../kernel/platform/data_location_backend.h"
#include "../../kernel/platform/zip_unpack_backend.h"
#include "texture_pack_key_backend.h"

namespace manager {
namespace texinstall {

namespace fs = std::filesystem;
namespace kp = ::kernel::platform;
using kp::addedfile::lower;
using kp::addedfile::moveInto;
using kp::addedfile::safePart;

// In it: new (being unpacked), old/<name> (the pack being replaced), gone/<name> (a removed pack), copy.zip.
inline constexpr const char* kWorkFolder = ".adding";
// In a pack: what the game made for it (texture_pack_levels_backend.h).
inline constexpr const char* kPreparedFolder = ".prepared";
constexpr std::uint64_t kSpareBytes = 64ull << 20;  // left free on the volume beside the pack itself

enum class Why {
    None,
    Cancelled,
    NotZip,
    Damaged,
    Unreadable,
    NotAllowed,
    NoTextures,
    NoSpace,
    Store,
    Unsupported,
    NeedsMemory,
    OtherArchive
};

// One Add: inspect(), then unpack() on the same job. The atomics are for the menu while a thread works; the rest is the
// thread's until `finished`.
struct Job {
    std::atomic<int> permille{0};
    std::atomic<bool> cancel{false}, finished{false};  // cancel is false again before unpack()
    Why why = Why::None;
    std::uint64_t need = 0;  // NoSpace: the free bytes it takes
    std::string name;        // the pack's, from inspect()
    std::string installed;   // the pack in the game that name would replace; empty: none

    std::shared_ptr<std::FILE> file;  // the archive, which may be a pipe
    std::string fileName;
    std::uint64_t fileSize = 0;  // 0: not known
    bool copied = false;
    kp::ZipSource zip;
    std::vector<kp::ZipEntry> files;
    std::vector<std::string> targets;  // each file's path in the pack
    std::uint64_t bytes = 0;
    std::uint64_t stored = 0;           // the room they take
    std::atomic<bool> unpacked{false};  // unpack() is at its `then`
};

// One piece of work on texture_packs at a time.
inline std::mutex& workMutex() {
    static std::mutex m;
    return m;
}

// Held shared while a preparation has a file of a pack open, and alone while a pack is moved: Windows refuses to move
// a folder while a file in it is open (moveFolder).
inline std::shared_mutex& packFiles() {
    static auto* const m = new std::shared_mutex;  // never freed: a thread may hold it at exit
    return *m;
}

// ---- names -------------------------------------------------------------------------------------

// A name that says nothing about the pack: empty, a number, a disc's serial, or what the format calls its folders.
inline bool plainName(const std::string& name) {
    const std::string s = lower(name);
    static const char* const kPlain[] = {"textures",     "texture",     "texture pack", "texturepack", "texture_packs",
                                         "replacements", "replacement", "download",     "document",    "archive"};
    if (std::any_of(std::begin(kPlain), std::end(kPlain), [&](const char* p) { return s == p; }))
        return true;
    std::size_t letters = 0, digits = 0;
    for (const char c : s) {
        letters += c >= 'a' && c <= 'z' ? 1 : 0;
        digits += c >= '0' && c <= '9' ? 1 : 0;
        if (static_cast<unsigned char>(c) >= 0x80)
            return false;
    }
    const bool serial = letters == 4 && digits == 5 && s.size() <= 11 && s[0] >= 'a' && s[3] >= 'a';
    return letters == 0 || serial;
}

// The pack's name: the archive's own, without the " (1)" a browser gives a second download, or its single top folder's
// where the archive's says nothing.
inline std::string packName(const std::string& fileName, const std::string& topFolder) {
    constexpr std::size_t kMaxChars = 48;
    auto clean = [](std::string s) {
        s.erase(0, s.find_first_not_of(". "));
        return safePart(s, kMaxChars);
    };
    std::string stem = fileName.substr(fileName.find_last_of("/\\") + 1);
    if (stem.size() >= 4 && lower(stem.substr(stem.size() - 4)) == ".zip")
        stem.erase(stem.size() - 4);
    const std::string own = clean(kp::addedfile::withoutCopyNumber(stem)), top = clean(topFolder);
    if (plainName(own) && !plainName(top))
        return top;
    return own.empty() ? "Texture Pack" : own;
}

inline std::vector<std::string> pathParts(const std::string& path) {
    std::vector<std::string> parts;
    for (std::size_t at = 0; at <= path.size();) {
        const std::size_t slash = std::min(path.find('/', at), path.size());
        parts.push_back(path.substr(at, slash - at));
        at = slash + 1;
    }
    return parts;
}

// Where each file of an archive goes in the pack, whatever folders it is nested in. A PCSX2 pack keeps its files in
// <serial>/replacements, beside a dumps folder of the same names: once any file is in a replacements folder, only those
// count. The folders all files share go, and so do the replacements folders, or the loader would read only the first.
// Drops the files left out, and the second of two that end up at one path; returns the single top folder, if any.
inline std::string layOut(std::vector<kp::ZipEntry>& files, std::vector<std::string>& targets) {
    auto isRoot = [](const std::string& part) { return lower(part) == "replacements"; };
    std::vector<std::vector<std::string>> paths;
    bool anyRoot = false;
    for (const kp::ZipEntry& e : files) {
        paths.push_back(pathParts(e.name));
        anyRoot = anyRoot || std::any_of(paths.back().begin(), paths.back().end() - 1, isRoot);
    }
    std::vector<kp::ZipEntry> kept;
    std::vector<std::vector<std::string>> keptPaths;
    for (std::size_t i = 0; i < files.size(); ++i)
        if (!anyRoot || std::any_of(paths[i].begin(), paths[i].end() - 1, isRoot)) {
            kept.push_back(std::move(files[i]));
            keptPaths.push_back(std::move(paths[i]));
        }
    files.clear();
    targets.clear();
    if (kept.empty())
        return {};
    std::size_t shared = keptPaths[0].size() - 1;
    for (const std::vector<std::string>& p : keptPaths) {
        std::size_t n = 0;
        while (n < shared && n + 1 < p.size() && p[n] == keptPaths[0][n])
            ++n;
        shared = n;
    }
    const std::string top = shared != 0 ? keptPaths[0][0] : std::string();
    std::unordered_set<std::string> taken;
    for (std::size_t i = 0; i < kept.size(); ++i) {
        std::string to;
        for (std::size_t k = shared; k < keptPaths[i].size(); ++k) {
            const bool leaf = k + 1 == keptPaths[i].size();
            if (!leaf && isRoot(keptPaths[i][k]))
                continue;
            const std::string part = safePart(keptPaths[i][k], 200);
            to += (to.empty() ? "" : "/") + (part.empty() ? std::string("_") : part);
        }
        if (!taken.insert(lower(to)).second)
            continue;
        files.push_back(std::move(kept[i]));
        targets.push_back(std::move(to));
    }
    return top;
}

// ---- the packs folder --------------------------------------------------------------------------

// A pack the game may remove: a folder of its own directly in texture_packs. Not a link to one elsewhere, nor a path.
inline bool removable(const fs::path& packs, const std::string& name) {
    if (name.empty() || name == "." || name == ".." || name == kWorkFolder ||
        name.find_first_of("/\\:") != std::string::npos)
        return false;
    std::error_code ec;
    return fs::symlink_status(packs / kp::dataPathFromUtf8(name.c_str()), ec).type() == fs::file_type::directory;
}

// The pack in texture_packs that `name` would replace: the same name, whatever its case.
inline std::string installedAs(const fs::path& packs, const std::string& name) {
    std::error_code ec;
    std::string found;
    for (fs::directory_iterator it(packs, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string n = kp::dataPathToUtf8(it->path().filename());
        if (n == name)
            return n;
        if (lower(n) == lower(name))
            found = n;
    }
    return found;
}

// The bytes of a pack's files; links are not followed.
inline std::uint64_t packBytes(const fs::path& pack) {
    std::uint64_t n = 0;
    std::error_code ec;
    for (fs::recursive_directory_iterator it(pack, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e;
        if (it->symlink_status(e).type() == fs::file_type::regular)
            if (const std::uint64_t size = it->file_size(e); !e)
                n += size;
    }
    return n;
}

// moveInto, once no preparation has a file of a pack open.
inline bool moveFolder(const fs::path& from, const fs::path& to) {
    const std::unique_lock<std::shared_mutex> lock(packFiles());
    return moveInto(from, to);
}

// A run that ended between a replace's two renames: the old pack goes back.
inline void restoreReplaced(const fs::path& packs) {
    std::error_code ec;
    for (fs::directory_iterator it(packs / kWorkFolder / "old", ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path to = packs / it->path().filename();
        std::error_code e;
        if (fs::exists(fs::symlink_status(to, e)))
            continue;
        fs::rename(it->path(), to, e);
        std::fprintf(stderr, "[texpack] %s put back after an unfinished replace\n", kp::dataPathToUtf8(to).c_str());
    }
}

inline void clearWork(const fs::path& packs) {
    restoreReplaced(packs);
    std::error_code ec;
    fs::remove_all(packs / kWorkFolder, ec);
}

// Before the first pack is read: what a killed run left behind. The delete can take a while, so a thread does it.
inline void cleanAtStart(const fs::path& packs) {
    std::error_code ec;
    if (!fs::exists(packs / kWorkFolder, ec))
        return;
    restoreReplaced(packs);
    std::fprintf(stderr, "[texpack] clearing what an unfinished add or remove left\n");
    std::thread([packs] {
        const std::lock_guard<std::mutex> lock(workMutex());
        clearWork(packs);
    }).detach();
}

// AOM_TEXPACK_FAKE_FREE (the environment, for tests) stands in for the volume's free bytes.
inline std::uint64_t freeBytes(const fs::path& dir) {
    if (const char* fake = std::getenv("AOM_TEXPACK_FAKE_FREE"); fake && *fake)
        return std::strtoull(fake, nullptr, 0);
    std::error_code ec;
    const fs::space_info s = fs::space(dir, ec);
    return ec ? 0 : s.available;
}

// ---- writing -----------------------------------------------------------------------------------

// Files written one after the other. On Android at most two windows of them wait in memory to reach the storage: an
// unbounded copy made the system kill other apps (disc_import_backend.h).
class Writer {
public:
    ~Writer() {
        close();
        settle(0, 0);
    }
    bool open(const fs::path& to) {
        m_file = kp::dataOpen(to, "wb");
        if (m_file != nullptr)
            std::setvbuf(m_file, nullptr, _IONBF, 0);
        m_at = m_from = 0;
        return m_file != nullptr;
    }
    bool write(const void* d, std::size_t n) {
        if (std::fwrite(d, 1, n, m_file) != n)
            return false;
        m_at += n;
        if (m_at - m_from >= kWindow / 4)
            queue();
        return true;
    }
    bool close() {
        if (m_file == nullptr)
            return true;
        queue();
        const bool ok = std::fclose(m_file) == 0;
        m_file = nullptr;
        return ok;
    }

private:
    static constexpr std::uint64_t kWindow = 32ull << 20;
    struct Part {
        int fd;
        std::uint64_t at, size;
    };
    void queue() {
#ifdef __ANDROID__
        const int fd = m_at > m_from ? dup(fileno(m_file)) : -1;
        if (fd >= 0) {
            sync_file_range(fd, static_cast<off64_t>(m_from), static_cast<off64_t>(m_at - m_from),
                            SYNC_FILE_RANGE_WRITE);
            m_parts.push_back({fd, m_from, m_at - m_from});
            m_waiting += m_at - m_from;
        }
        settle(kWindow, 64);
#endif
        m_from = m_at;
    }
    void settle([[maybe_unused]] std::uint64_t bytes, [[maybe_unused]] std::size_t parts) {
#ifdef __ANDROID__
        while (!m_parts.empty() && (m_waiting > bytes || m_parts.size() > parts)) {
            const Part p = m_parts.front();
            m_parts.pop_front();
            sync_file_range(p.fd, static_cast<off64_t>(p.at), static_cast<off64_t>(p.size),
                            SYNC_FILE_RANGE_WAIT_BEFORE | SYNC_FILE_RANGE_WRITE | SYNC_FILE_RANGE_WAIT_AFTER);
            posix_fadvise(p.fd, static_cast<off_t>(p.at), static_cast<off_t>(p.size), POSIX_FADV_DONTNEED);
            ::close(p.fd);
            m_waiting -= p.size;
        }
#endif
    }
    std::FILE* m_file = nullptr;
    std::uint64_t m_at = 0, m_from = 0, m_waiting = 0;
    std::deque<Part> m_parts;
};

// A name like pack.zip.001: one part of an archive that 7-Zip has split.
inline bool splitPart(const std::string& fileName) {
    const std::size_t n = fileName.size();
    return n > 8 && lower(fileName.substr(n - 8, 5)) == ".zip." &&
           fileName.find_first_not_of("0123456789", n - 3) == std::string::npos;
}

inline Why whyOf(kp::ZipStatus s) {
    switch (s) {
    case kp::ZipStatus::Ok:
        return Why::None;
    case kp::ZipStatus::NotZip:
        return Why::NotZip;
    case kp::ZipStatus::Damaged:
        return Why::Damaged;
    case kp::ZipStatus::Unreadable:
        return Why::Unreadable;
    case kp::ZipStatus::NotAllowed:
        return Why::NotAllowed;
    case kp::ZipStatus::Cancelled:
        return Why::Cancelled;
    case kp::ZipStatus::Unsupported:
        return Why::Unsupported;
    case kp::ZipStatus::NeedsMemory:
        return Why::NeedsMemory;
    case kp::ZipStatus::OtherArchive:
        return Why::OtherArchive;
    default:
        return Why::Store;
    }
}
inline const char* whyText(Why w) {
    static const char* const kText[] = {"done",
                                        "cancelled",
                                        "not a zip archive",
                                        "damaged",
                                        "unreadable",
                                        "holds a link or a path outside its own place, or too much",
                                        "no texture replacements in it",
                                        "not enough free space",
                                        "could not be stored",
                                        "packed in a way the game cannot read, encrypted, or a part of a split archive",
                                        "takes too much memory to unpack",
                                        "a .7z or .rar archive"};
    return kText[static_cast<int>(w)];
}

// Room for `bytes` more in texture_packs, else NoSpace with the amount it takes.
inline bool roomFor(Job& j, const fs::path& packs, std::uint64_t bytes) {
    j.need = bytes + kSpareBytes;
    if (freeBytes(packs) >= j.need)
        return true;
    j.why = Why::NoSpace;
    return false;
}

// An archive that comes as a pipe (an Android document from another app's store) is copied first: a zip's directory is
// at its end.
inline Why copyArchive([[maybe_unused]] Job& j, [[maybe_unused]] const fs::path& to) {
#ifdef _WIN32
    return Why::Unreadable;
#else
    constexpr int kStallMs = 60000;  // a provider that sends nothing for this long
    const int fd = fileno(j.file.get());
    Writer w;
    if (!w.open(to))
        return Why::Store;
    std::vector<char> buf(1 << 18);
    std::uint64_t total = 0;
    for (int waited = 0;;) {
        if (j.cancel.load())
            return Why::Cancelled;
        pollfd p = {fd, POLLIN, 0};
        const int ready = poll(&p, 1, 200);
        if (ready == 0) {
            if ((waited += 200) >= kStallMs)
                return Why::Unreadable;
            continue;
        }
        const ssize_t n = ready > 0 ? read(fd, buf.data(), buf.size()) : ready;
        if (n < 0 && (errno == EINTR || errno == EAGAIN))
            continue;
        if (n < 0)
            return Why::Unreadable;
        if (n == 0)
            break;
        waited = 0;
        if (total == 0 && (n < 2 || buf[0] != 'P' || buf[1] != 'K'))
            return n >= 6 && kp::otherArchive(reinterpret_cast<const unsigned char*>(buf.data())) ? Why::OtherArchive
                                                                                                  : Why::NotZip;
        if (!w.write(buf.data(), static_cast<std::size_t>(n)))
            return errno == ENOSPC ? Why::NoSpace : Why::Store;
        total += static_cast<std::uint64_t>(n);
        if (j.fileSize != 0)
            j.permille = static_cast<int>(std::min<std::uint64_t>(500, total * 500 / j.fileSize));
    }
    return w.close() ? Why::None : Why::Store;
#endif
}

// ---- add ---------------------------------------------------------------------------------------

inline void letGo(Job& j) {
    j.zip = {};
    j.file.reset();
}

// Reads the archive's directory: the files to unpack, the pack's name, whether it is installed already and whether it
// fits, with the `more` bytes unpack()'s `then` will write. j.why says why not; then nothing is left behind.
inline void inspect(Job& j, const fs::path& packs, const std::function<std::uint64_t(const Job&)>& more = {}) {
    const std::lock_guard<std::mutex> lock(workMutex());
    const auto t0 = std::chrono::steady_clock::now();
    std::error_code ec;
    clearWork(packs);
    const fs::path work = packs / kWorkFolder;
    fs::create_directories(work, ec);
    j.why = [&] {
        if (!j.file)
            return Why::Unreadable;
        if (ec)
            return Why::Store;
        if (!kp::zipSeekable(j.file.get())) {
            if (!roomFor(j, packs, j.fileSize))
                return Why::NoSpace;
            if (const Why w = copyArchive(j, work / "copy.zip"); w != Why::None)
                return w;
            j.copied = true;
            j.file.reset(kp::dataOpen(work / "copy.zip", "rb"), [](std::FILE* f) {
                if (f)
                    std::fclose(f);
            });
        }
        j.zip = kp::zipFileSource(j.file);
        texpack::Key k;
        const kp::ZipStatus st = kp::zipList(
            j.zip,
            [&](const std::string& name) {
                return name.rfind("__MACOSX/", 0) != 0 && texpack::replacementFile(name.substr(name.rfind('/') + 1), k);
            },
            j.files, &j.cancel);
        if ((st == kp::ZipStatus::Damaged || st == kp::ZipStatus::NotZip) && splitPart(j.fileName))
            return Why::Unsupported;
        if (st != kp::ZipStatus::Ok)
            return whyOf(st);
        const std::string top = layOut(j.files, j.targets);
        if (j.files.empty())
            return Why::NoTextures;
        j.name = packName(j.fileName, top);
        j.installed = installedAs(packs, j.name);
        for (const kp::ZipEntry& e : j.files) {
            j.bytes += e.unpacked;
            j.stored += (e.unpacked + 4095) & ~4095ull;
        }
        const std::uint64_t made = more ? more(j) : 0;
        if (j.cancel.load())
            return Why::Cancelled;
        if (!roomFor(j, packs, j.stored + made))
            return Why::NoSpace;
        return j.cancel.exchange(true) ? Why::Cancelled : Why::None;  // as unpack()'s: a later cancel finds it taken
    }();
    if (j.why != Why::None) {
        letGo(j);
        clearWork(packs);
        std::fprintf(stderr, "[texpack] %s not added: %s\n", j.fileName.c_str(), whyText(j.why));
    } else {
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0);
        std::fprintf(stderr, "[texpack] %s: pack \"%s\", %zu files, %llu bytes, takes %llu, after %lld ms%s%s\n",
                     j.fileName.c_str(), j.name.c_str(), j.files.size(), static_cast<unsigned long long>(j.bytes),
                     static_cast<unsigned long long>(j.need - kSpareBytes), static_cast<long long>(ms.count()),
                     j.copied ? ", copied first" : "", j.installed.empty() ? "" : ", installed already");
    }
}

// The answer to "Replace it?" was no.
inline void discard(Job& j, const fs::path& packs) {
    const std::lock_guard<std::mutex> lock(workMutex());
    letGo(j);
    clearWork(packs);
}

// Unpacks what inspect() found, lets `then` finish the pack in the folder it is given, and puts it in texture_packs as
// j.name, over j.installed when there is one. Unless all of it goes well, nothing is left and nothing has changed.
inline void unpack(Job& j, const fs::path& packs, const std::function<Why(const fs::path& pack)>& then = {}) {
    const std::lock_guard<std::mutex> lock(workMutex());
    const auto t0 = std::chrono::steady_clock::now();
    const fs::path work = packs / kWorkFolder, fresh = work / "new";
    std::error_code ec;
    j.why = [&] {
        fs::create_directories(fresh, ec);
        if (ec)
            return Why::Store;
        const int from = j.permille.load();
        std::uint64_t done = 0;
        Writer w;
        fs::path madeDir;
        for (std::size_t i = 0; i < j.files.size(); ++i) {
            const fs::path to = fresh / kp::dataPathFromUtf8(j.targets[i].c_str());
            if (to.parent_path() != madeDir) {
                madeDir = to.parent_path();
                fs::create_directories(madeDir, ec);
            }
            if (!w.open(to))
                return errno == ENOSPC ? Why::NoSpace : Why::Store;
            int error = 0;
            const kp::ZipStatus st = kp::zipUnpackEntry(j.zip, j.files[i], [&](const void* d, std::size_t n) {
                if (j.cancel.load())
                    return false;
                if (!w.write(d, n)) {
                    error = errno;
                    return false;
                }
                done += n;
                j.permille = from + static_cast<int>(done * static_cast<std::uint64_t>(1000 - from) /
                                                     std::max<std::uint64_t>(1, j.bytes));
                return true;
            });
            if (j.cancel.load())
                return Why::Cancelled;
            if (st == kp::ZipStatus::Ok && !w.close())
                return errno == ENOSPC ? Why::NoSpace : Why::Store;
            if (st != kp::ZipStatus::Ok) {
                std::fprintf(stderr, "[texpack] stopped at %s\n", j.files[i].name.c_str());
                return st == kp::ZipStatus::Stopped && error == ENOSPC ? Why::NoSpace : whyOf(st);
            }
        }
        if (then) {
            j.unpacked = true;
            if (const Why w = then(fresh); w != Why::None)
                return j.cancel.load() ? Why::Cancelled : w;
        }
#ifndef _WIN32
        // The files' own data before the folder's new name, so a power cut cannot leave a pack of empty files.
        if (const int fd = ::open(fresh.c_str(), O_RDONLY | O_DIRECTORY); fd >= 0) {
            syncfs(fd);
            ::close(fd);
        }
#endif
        // From here the pack goes in: a cancel that comes later finds the flag taken.
        if (j.cancel.exchange(true))
            return Why::Cancelled;
        const fs::path to = packs / kp::dataPathFromUtf8(j.name.c_str());
        if (!j.installed.empty()) {
            const fs::path old = packs / kp::dataPathFromUtf8(j.installed.c_str());
            fs::create_directories(work / "old", ec);
            if (!moveFolder(old, work / "old" / old.filename()))
                return Why::Store;
        }
        return moveFolder(fresh, to) ? Why::None : Why::Store;
    }();
    letGo(j);
    if (j.why == Why::None) {
        std::error_code e;
        fs::remove_all(work, e);
    } else {
        clearWork(packs);
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0);
    std::fprintf(stderr, "[texpack] adding \"%s\": %s after %lld ms\n", j.name.c_str(), whyText(j.why),
                 static_cast<long long>(ms.count()));
}

// ---- remove ------------------------------------------------------------------------------------

// Takes the pack out of texture_packs, then `answered`, then deletes it.
inline void removePack(const fs::path& packs, const std::string& name, const std::function<void(bool ok)>& answered) {
    const std::lock_guard<std::mutex> lock(workMutex());
    clearWork(packs);
    const fs::path work = packs / kWorkFolder, gone = work / "gone";
    std::error_code ec;
    bool ok = removable(packs, name);
    if (ok) {
        fs::create_directories(gone, ec);
        ok = !ec && moveFolder(packs / kp::dataPathFromUtf8(name.c_str()), gone / "pack");
    }
    std::fprintf(stderr, "[texpack] pack \"%s\" %s\n", name.c_str(), ok ? "removed" : "could not be removed");
    answered(ok);
    fs::remove_all(work, ec);
}

}  // namespace texinstall
}  // namespace manager
