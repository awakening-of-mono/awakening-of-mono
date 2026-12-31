#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

#include <SDL.h>

#include "../kernel_decls.h"
#include "../platform/settings_backend.h"

namespace kernel {

// The EE-loader console import the diagnostic calls by relocation NAME; body link_globals.cpp.
extern "C" int32_t LoaderSysPrintf(const char* fmt, ...);

// The KERNEL table's status codes for the sceMc2 results the host card can produce.
constexpr int32_t kMcHostOk = 0;        // SCE_OK
constexpr int32_t kMcHostNoDevice = 1;  // SCE_ENODEV 0x13
constexpr int32_t kMcHostBroken = 4;    // SCE_EFILE_BROKEN 0x9002
constexpr int32_t kMcHostNoEntry = 6;   // SCE_ENOENT 0x02
constexpr int32_t kMcHostExists = 7;    // SCE_EEXIST 0x11
constexpr int32_t kMcHostOther = 8;     // every unlisted code, and "no match"

inline void mcHostVerbose(int32_t verbose) {
    if (verbose != 0) {
        LoaderSysPrintf("getIosMc:\x1b[31m slot num error \x1b[m\n");  // 0x40034180
    }
}

// The mcManager workers `jalr` each handler word of the lists initMcManager stores, with a0 =
// the work block; link/link_bridges.h maps those GAMECORE words to their host bodies.
inline int32_t mcHostCallHandler(std::uint32_t handler, int32_t work);

// Every MANAGER mc* wrapper `jalr`s the wait cell 0x403219F4 (mcReqSetWaitFunc) while its command
// is outstanding; link/link_bridges.h maps that word to its host body.
inline void mcHostCallWaitFunc(std::uint32_t waitFunc);
// Save pages (pc_save_ui): the card is the folder of the
// current page, saves/pageNN, NN 01..save_pages. The page is kept in save_page.
inline int32_t mcHostPageCount() {
    const char* v = platform::setting("AOM_SAVE_PAGES");
    char* end = nullptr;
    const std::int32_t n = (v && *v) ? std::strtol(v, &end, 10) : 10;
    return (end && *end != 0) ? 10 : static_cast<int32_t>(std::clamp(n, 1, 99));
}

inline int32_t& mcHostPageCell() {
    static int32_t page = [] {
        const char* v = platform::setting("AOM_SAVE_PAGE");
        const std::int32_t n = (v && *v) ? std::strtol(v, nullptr, 10) : 1;
        return static_cast<int32_t>(std::clamp(n, 1, 99));
    }();
    return page;
}

// The current page, 1..mcHostPageCount().
inline int32_t mcHostPage() {
    return std::min(mcHostPageCell(), mcHostPageCount());
}

inline void mcHostSetPage(int32_t page) {
    mcHostPageCell() = page;
    platform::SettingsBackend::get().save("save_page", std::to_string(page));
    SDL_Log("[mc-host] page %d/%d", static_cast<int>(page), static_cast<int>(mcHostPageCount()));
}

// A save of either card, on any page or on none, lies under `base` (a saves/ folder).
inline bool mcHostHasSaves(const std::filesystem::path& base) {
    namespace fs = std::filesystem;
    static constexpr const char* name = "BESCES-53326nico";  // mcSaveDirName, asked for before the modules are loaded
    std::error_code ec;
    for (const fs::path& card : {base, base / "coop"}) {
        if (fs::exists(card / name / name, ec))
            return true;
        for (fs::directory_iterator it(card, ec), end; !ec && it != end; it.increment(ec))
            if (std::error_code none; fs::exists(it->path() / name / name, none))
                return true;
    }
    return false;
}

// saves/ in the data location. A working folder elsewhere that holds saves keeps them in use: versions up to 1.1.0
// kept them there. Automated runs stay in their working folder. Decided once a run.
inline const std::filesystem::path& mcHostBase() {
    static const std::filesystem::path base = [] {
        namespace fs = std::filesystem;
        const fs::path working = getMcSystem().basePath;
        fs::path at = platform::dataRoot() / "saves";
        bool automated = std::getenv("AOM_HEADLESS") != nullptr || std::getenv("AOM_HIDDEN_WINDOW") != nullptr;
#if AOM_DEBUG_TOOLS
        // AOM_SAVES_AS_PLAYER=1: an automated run finds its saves as a player's does.
        if (const char* v = std::getenv("AOM_SAVES_AS_PLAYER"); v != nullptr && *v == '1')
            automated = false;
#endif
        if (!platform::dataRootMoved() && (automated || mcHostHasSaves(working)))
            at = working;
        std::error_code ec;
        fs::create_directories(at, ec);
        if (!automated)
            SDL_Log("[mc-host] saves in %s", platform::dataPathToUtf8(fs::absolute(at, ec)).c_str());
        return at;
    }();
    return base;
}

// The folder holding the card: saves/, or saves/coop/ in the co-op session (its own card).
inline std::filesystem::path mcHostCardBase() {
    const std::filesystem::path base = mcHostBase();
    return platform::coopSession() ? base / "coop" : base;
}

// The folder of save page `page`: saves/pageNN.
inline std::filesystem::path mcHostPageRoot(int32_t page) {
    char name[16];
    std::snprintf(name, sizeof(name), "page%02d", static_cast<int>(page));
    return mcHostCardBase() / name;
}

// The host folder that is the card's root: saves/, or with pc_save_ui the current page's folder.
inline std::filesystem::path mcHostRoot() {
    return platform::pcSaveUiEnabled() ? mcHostPageRoot(mcHostPage()) : mcHostCardBase();
}

// Resolves a card path on `device` to a host path; false when the device has no card.
inline bool mcHostPath(int32_t device, const char* name, std::filesystem::path& out) {
    if (device != 0 || name == nullptr)
        return false;
    const McSystem& mc = getMcSystem();
    std::string cardPath = (name[0] == '/') ? std::string(name) : mc.currentDir + name;
    const std::filesystem::path root = mcHostRoot();
    out = root;
    std::size_t at = 0;
    while (at < cardPath.size()) {
        std::size_t slash = cardPath.find('/', at);
        if (slash == std::string::npos)
            slash = cardPath.size();
        const std::string part = cardPath.substr(at, slash - at);
        if (!part.empty() && part != ".") {
            if (part == "..") {
                if (out != root)
                    out = out.parent_path();
            } else {
                out /= part;
            }
        }
        at = slash + 1;
    }
    return true;
}

// sceMc2's wildcard match: '*' matches any run, '?' any one character.
inline bool mcHostNameMatches(const char* pat, const char* name) {
    const char* star = nullptr;
    const char* mark = nullptr;
    while (*name != '\0') {
        if (*pat == '?' || *pat == *name) {
            ++pat;
            ++name;
        } else if (*pat == '*') {
            star = pat++;
            mark = name;
        } else if (star != nullptr) {
            pat = star + 1;
            name = ++mark;
        } else {
            return false;
        }
    }
    while (*pat == '*')
        ++pat;
    return *pat == '\0';
}

// Another program (a virus scanner, a backup, a file sync) can hold a file for a moment: `attempt` again for up to a
// second until it is true. One list or save makes many card requests: for three seconds after the second ran out for one,
// the next ones are tried once.
template <class Attempt> inline bool mcHostRetry(Attempt attempt) {
    static std::uint64_t waitAgain = 0;
    const std::uint64_t start = SDL_GetTicks64();
    while (!attempt()) {
        const std::uint64_t now = SDL_GetTicks64();
        if (start < waitAgain || now - start >= 1000) {
            waitAgain = now + 3000;
            return false;
        }
        SDL_Delay(50);
    }
    return true;
}

// The start of a file of the host's own records, one for each save slot. False when it is there and cannot be read: to
// write it then would empty the other slots' records.
inline bool mcHostReadRecords(const std::filesystem::path& p, void* out, std::size_t size) {
    std::error_code ec;
    if (!std::filesystem::exists(p, ec) && !ec)
        return true;
    return mcHostRetry([&] {
        std::FILE* f = platform::dataOpen(p, "rb");
        if (!f)
            return false;
        std::fread(out, 1, size, f);
        const bool ok = std::ferror(f) == 0;
        std::fclose(f);
        return ok;
    });
}

// AOM_SAVE_STOP_AT=<save>:<step>: the process ends at that step of that save, to test what is left on the card.
inline void mcHostSaveStep([[maybe_unused]] const char* what, [[maybe_unused]] bool begins = false) {
#if AOM_DEBUG_TOOLS
    static const char* const at = std::getenv("AOM_SAVE_STOP_AT");
    static int save = 0, step = 0;
    if (at == nullptr)
        return;
    if (begins) {
        ++save;
        step = 0;
    }
    ++step;
    SDL_Log("[mc-host] save %d step %d: %s", save, step, what);
    int atSave = 0, atStep = 0;
    if (std::sscanf(at, "%d:%d", &atSave, &atStep) == 2 && save == atSave && step == atStep)
        std::_Exit(77);
#endif
}

// A save being made (pc_save_ui): mcManager's save worker writes the main file in pieces, the slot marked empty first,
// so the pieces go to a copy beside the save folder, which replaces the main file once every one of them is written.
struct McHostStage {
    bool on = false;
    std::filesystem::path main, copy;
    std::int32_t savedSlot = -1;  // the slot whose image gStatMcSave wrote
};
inline McHostStage& mcHostStage() {
    static McHostStage s;
    return s;
}

// The file a card path's reads and writes reach.
inline const std::filesystem::path& mcHostStaged(const std::filesystem::path& p) {
    const McHostStage& s = mcHostStage();
    return s.on && p == s.main ? s.copy : p;
}

// What follows a save of `slot` that is on the card: the host's own records of it (link/bridges/frontend_mc_save.h).
inline void mcHostSlotSaved(std::int32_t slot);

inline bool mcHostRestore();

// Before the save worker. False: the main file cannot be copied, *result is the error and the worker must not run.
inline bool mcHostSaveBegin(int32_t* result) {
    McHostStage& s = mcHostStage();
    s = McHostStage{};
    if (!platform::pcSaveUiEnabled())
        return true;
    const char* const name = ps2mem::ps2ptr<const char>(cell::manager::mcSaveDirName);
    std::error_code ec;
    std::filesystem::create_directories(mcHostRoot(), ec);
    s.main = mcHostRoot() / name / name;
    s.copy = mcHostRoot() / "save.tmp";
    mcHostSaveStep("begins", true);
    const bool ready = mcHostRetry([&] {
        if (!mcHostRestore())
            return false;
        std::filesystem::remove(s.copy, ec);
        if (!std::filesystem::exists(s.main, ec))
            return !ec;
        return std::filesystem::copy_file(s.main, s.copy, ec);
    });
    if (!ready) {
        SDL_Log("[mc-host] save: the card file cannot be copied (%s)", ec.message().c_str());
        std::filesystem::remove(s.copy, ec);
        *result = kMcHostOther;
        return false;
    }
    s.on = true;
    mcHostSaveStep("copy made");
    return true;
}

inline bool mcHostFlush(const std::filesystem::path& p) {
    std::FILE* f = platform::dataOpen(p, "r+b");
    if (!f)
        return false;
#ifdef _WIN32
    const bool ok = _commit(_fileno(f)) == 0;
#else
    const bool ok = fsync(fileno(f)) == 0;
#endif
    return std::fclose(f) == 0 && ok;
}

inline bool mcHostReadAll(const std::filesystem::path& p, std::vector<std::uint8_t>& out) {
    std::error_code ec;
    const std::uintmax_t size = std::filesystem::file_size(p, ec);
    std::FILE* f = ec ? nullptr : platform::dataOpen(p, "rb");
    if (!f)
        return false;
    out.resize(static_cast<std::size_t>(size));
    const bool ok = std::fread(out.data(), 1, out.size(), f) == out.size();
    std::fclose(f);
    return ok;
}

// `bytes` over the start of the file `p`, and on the disk.
inline bool mcHostPut(const std::filesystem::path& p, const char* mode, const std::uint8_t* bytes, std::size_t size) {
    constexpr std::size_t kPiece = 0x5800;
    std::FILE* f = platform::dataOpen(p, mode);
    if (!f)
        return false;
    std::setvbuf(f, nullptr, _IONBF, 0);
    bool ok = true;
    for (std::size_t at = 0; ok && at < size; at += kPiece) {
        const std::size_t n = std::min(kPiece, size - at);
        ok = std::fwrite(bytes + at, 1, n, f) == n;
        mcHostSaveStep("a piece written over");
    }
    ok = std::fclose(f) == 0 && ok;
    return ok && mcHostFlush(p);
}

// Windows does not replace a file another program has open, even only to read it, but lets it be written. Such a card
// file is written over in place, and until that is done this file beside the save folder holds the bytes before, the
// bytes after, and a hash of both.
inline std::filesystem::path mcHostJournal() {
    return mcHostRoot() / "save_restore.bak";
}

inline std::uint64_t mcHostJournalHash(const std::uint8_t* p, std::size_t n) {
    std::uint64_t h = 14695981039346656037ull;
    for (std::size_t i = 0; i < n; ++i)
        h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

// Ends a write over that was cut short: the card file gets its bytes from before. False while that cannot be done: the
// card file is part one save and part another. A card file that is not such a mix was finished, or saved to since.
inline bool mcHostRestore() {
    const char* const name = ps2mem::ps2ptr<const char>(cell::manager::mcSaveDirName);
    const std::filesystem::path main = mcHostRoot() / name / name, journal = mcHostJournal();
    std::error_code ec;
    if (!std::filesystem::exists(journal, ec))
        return true;
    std::vector<std::uint8_t> j, now;
    if (!mcHostReadAll(journal, j))
        return false;
    const std::size_t half = j.size() >= 8 ? (j.size() - 8) / 2 : 0;
    std::uint64_t hash = 0;
    if (half != 0)
        std::memcpy(&hash, j.data() + 2 * half, 8);
    // Not whole: it was cut short itself, before the card file was touched.
    bool mixed = half != 0 && j.size() == 2 * half + 8 && hash == mcHostJournalHash(j.data(), 2 * half);
    if (mixed) {
        if (!mcHostReadAll(main, now))
            return !std::filesystem::exists(main, ec) && !ec;
        const std::uint8_t *const before = j.data(), *const after = before + half;
        mixed = now.size() == half && std::memcmp(now.data(), before, half) != 0 &&
                std::memcmp(now.data(), after, half) != 0;
        for (std::size_t i = 0; mixed && i < half; ++i)
            mixed = now[i] == before[i] || now[i] == after[i];
        if (mixed) {
            if (!mcHostPut(main, "r+b", before, half))
                return false;
            SDL_Log("[mc-host] the card file is back as it was before a save that was cut short");
        }
    }
    std::filesystem::remove(journal, ec);
    return true;
}

inline bool mcHostWriteOver(const std::filesystem::path& from, const std::filesystem::path& to) {
    std::vector<std::uint8_t> next, j;
    if (!mcHostReadAll(from, next) || !mcHostReadAll(to, j) || next.empty() || next.size() != j.size())
        return false;
    j.insert(j.end(), next.begin(), next.end());
    const std::uint64_t hash = mcHostJournalHash(j.data(), j.size());
    j.insert(j.end(), reinterpret_cast<const std::uint8_t*>(&hash), reinterpret_cast<const std::uint8_t*>(&hash) + 8);
    const std::filesystem::path journal = mcHostJournal();
    std::error_code ec;
    if (!mcHostPut(journal, "wb", j.data(), j.size())) {
        std::filesystem::remove(journal, ec);
        return false;
    }
    if (!mcHostPut(to, "r+b", next.data(), next.size())) {
        mcHostRestore();
        return false;
    }
    std::filesystem::remove(journal, ec);
    return true;
}

// After the save worker: the copy replaces the main file when *result is 0; else the card stays as it was.
inline void mcHostSaveEnd(int32_t* result) {
    McHostStage s = mcHostStage();
    mcHostStage() = McHostStage{};
    if (!s.on)
        return;
    std::error_code ec;
    if (*result == kMcHostOk) {
        // A main file of another size, which the worker began anew, is kept beside the save folder.
        const std::uintmax_t old = std::filesystem::file_size(s.main, ec);
        if (!ec && old != 0 && old != std::filesystem::file_size(s.copy, ec))
            std::filesystem::copy_file(s.main, mcHostRoot() / "save_damaged.bak",
                                       std::filesystem::copy_options::overwrite_existing, ec);
        const bool placed = mcHostFlush(s.copy) && (mcHostRetry([&] {
                                                        mcHostSaveStep("the copy replaces the card file");
                                                        std::filesystem::rename(s.copy, s.main, ec);
                                                        return !ec;
                                                    }) ||
                                                    mcHostWriteOver(s.copy, s.main));
        if (!placed) {
            SDL_Log("[mc-host] save: the card file cannot be replaced (%s)", ec.message().c_str());
            *result = kMcHostOther;
        }
    }
    mcHostSaveStep("the card file is in place");
    std::filesystem::remove(s.copy, ec);
    if (*result == kMcHostOk && s.savedSlot >= 0)
        mcHostSlotSaved(s.savedSlot);
    mcHostSaveStep("ended");
}

// UNRECOVERABLE: card latency. The iosMc* host equivalents below do their IO synchronously, so
//   every mcManager command is served before the requester's first wait-cell spin; on the PS2
//   sceMc2ReadFile and its siblings block for IOP card time the image does not contain. CHOICE:
//   zero latency (one spin per command), the PS2's minimum; tie-breaker: gate runs stay
//   deterministic.

// Host equivalent of iosMcCreateFile (PREVIEW KERNEL 0x40004280): sceMc2CreateFile.
inline int32_t iosMcCreateFile(int32_t device, int32_t verbose, const char* name) {
    mcHostVerbose(verbose);
    std::filesystem::path p;
    if (!mcHostPath(device, name, p))
        return kMcHostNoDevice;
    p = std::filesystem::path(mcHostStaged(p));
    std::error_code ec;
    if (std::filesystem::exists(p, ec))
        return kMcHostExists;
    if (!std::filesystem::is_directory(p.parent_path(), ec))
        return kMcHostNoEntry;
    std::FILE* f = platform::dataOpen(p, "wb");
    if (!f)
        return kMcHostOther;
    std::fclose(f);
    mcHostSaveStep("file made");
    return kMcHostOk;
}

// Host equivalent of iosMcGetDir (PREVIEW KERNEL 0x40004650): sceMc2GetDir(name, offset,
// maxEntries, table, countOut). The entry is the one the MANAGER workers read (0x40111E40,
// 0x4011197C): stride 56, int32 size at +16, a 32-byte name at +24.
// UNRECOVERABLE: the entry's +0..+15 (two sceMc2 date stamps) and +20, and the listing order,
//   are card runtime data no code in the image reads. CHOICE: zero, and entries sorted by name
//   so paging by `offset` is stable; "." and ".." are not listed, since no caller matches them.
inline int32_t iosMcGetDir(int32_t device, int32_t verbose, int32_t name, int32_t offset, int32_t maxEntries,
                           int32_t table, int32_t countOut) {
    mcHostVerbose(verbose);
    int32_t* const count =
        reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(countOut)));
    const char* const cardName =
        reinterpret_cast<const char*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(name)));
    std::filesystem::path p;
    if (!mcHostPath(device, cardName, p))
        return kMcHostNoDevice;
    const std::string pattern = platform::dataPathToUtf8(p.filename());
    const std::filesystem::path dir = p.parent_path();
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec))
        return kMcHostNoEntry;

    std::vector<std::filesystem::directory_entry> matched;
    std::filesystem::directory_iterator it(dir, ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        if (mcHostNameMatches(pattern.c_str(), platform::dataPathToUtf8(it->path().filename()).c_str())) {
            matched.push_back(*it);
        }
    }
    if (ec)
        return kMcHostOther;
    std::sort(matched.begin(), matched.end(),
              [](const auto& a, const auto& b) { return a.path().filename() < b.path().filename(); });

    std::uint8_t* const out =
        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(table)));
    int32_t written = 0;
    for (std::size_t i = (offset > 0 ? static_cast<std::size_t>(offset) : 0u);
         i < matched.size() && written < maxEntries; ++i, ++written) {
        std::uint8_t* const e = out + static_cast<std::size_t>(written) * 56;
        std::memset(e, 0, 56);
        const std::string nm = platform::dataPathToUtf8(matched[i].path().filename());
        const int32_t size = matched[i].is_regular_file(ec) ? static_cast<int32_t>(matched[i].file_size(ec)) : 0;
        if (ec)  // a main file of another size is made anew
            return kMcHostOther;
        std::memcpy(e + 16, &size, 4);
        std::memcpy(e + 24, nm.data(), std::min<std::size_t>(nm.size(), 31));
    }
    if (count)
        *count = written;
    return kMcHostOk;
}

// Host equivalent of iosMcChDir (PREVIEW KERNEL 0x40004130): sceMc2ChDir.
inline int32_t iosMcChDir(int32_t device, int32_t verbose, const char* dir) {
    mcHostVerbose(verbose);
    std::filesystem::path p;
    if (!mcHostPath(device, dir, p))
        return kMcHostNoDevice;
    std::error_code ec;
    if (!std::filesystem::is_directory(p, ec))
        return kMcHostNoEntry;
    McSystem& mc = getMcSystem();
    std::string cur = (dir[0] == '/') ? std::string(dir) : mc.currentDir + dir;
    if (cur.empty() || cur.back() != '/')
        cur += '/';
    mc.currentDir = cur;
    return kMcHostOk;
}

// Host equivalent of iosMcDeleteFile (PREVIEW KERNEL 0x40004328): sceMc2Delete.
inline int32_t iosMcDeleteFile(int32_t device, int32_t verbose, const char* name) {
    mcHostVerbose(verbose);
    std::filesystem::path p;
    if (!mcHostPath(device, name, p))
        return kMcHostNoDevice;
    p = std::filesystem::path(mcHostStaged(p));
    std::error_code ec;
    if (!std::filesystem::exists(p, ec))
        return kMcHostNoEntry;
    return std::filesystem::remove(p, ec) ? kMcHostOk : kMcHostOther;
}

// Host equivalent of iosMcReadFile (PREVIEW KERNEL 0x400043D0): sceMc2ReadFile(name, buffer,
// offset, size). A short read is still a non-negative sceMc2 result, so it returns 0 and leaves
// the rest of the buffer as it was. A file that is there and cannot be read is a broken one, not an empty card:
// st_mcBootChk goes on to the title with it, and would ask again for ever on any code it does not know.
inline int32_t iosMcReadFile(int32_t device, int32_t verbose, const char* name, void* buffer, int32_t offset,
                             int32_t size) {
    mcHostVerbose(verbose);
    std::filesystem::path p;
    if (!mcHostPath(device, name, p))
        return kMcHostNoDevice;
    p = std::filesystem::path(mcHostStaged(p));
    std::error_code ec;
    if (!std::filesystem::exists(p, ec) && !ec)
        return kMcHostNoEntry;
    const bool ok = mcHostRetry([&] {
        if (platform::pcSaveUiEnabled() && !mcHostStage().on && !mcHostRestore())
            return false;
        std::FILE* f = platform::dataOpen(p, "rb");
        if (!f)
            return false;
        if (std::fseek(f, offset, SEEK_SET) == 0 && size > 0)
            std::fread(buffer, 1, static_cast<std::size_t>(size), f);
        const bool read = std::ferror(f) == 0;
        std::fclose(f);
        return read;
    });
    return ok ? kMcHostOk : kMcHostBroken;
}

// Host equivalent of iosMcWriteFile (PREVIEW KERNEL 0x400044C8): sceMc2WriteFile(name, buffer,
// offset, size) into an existing file, extending it.
inline int32_t iosMcWriteFile(int32_t device, int32_t verbose, const char* name, const void* buffer, int32_t offset,
                              int32_t size) {
    mcHostVerbose(verbose);
    std::filesystem::path p;
    if (!mcHostPath(device, name, p))
        return kMcHostNoDevice;
    p = std::filesystem::path(mcHostStaged(p));
    std::FILE* f = platform::dataOpen(p, "r+b");
    if (!f)
        return kMcHostNoEntry;
    bool ok = std::fseek(f, offset, SEEK_SET) == 0;
    if (ok && size > 0) {
        ok = std::fwrite(buffer, 1, static_cast<std::size_t>(size), f) == static_cast<std::size_t>(size);
    }
    ok = (std::fclose(f) == 0) && ok;
    mcHostSaveStep("part written");
    return ok ? kMcHostOk : kMcHostOther;
}

// Host equivalent of iosMcFormat (PREVIEW KERNEL 0x400045C0), to the sceMc2Format tail call.
// 0x400045E0..0x40004604 `j sceMc2Format` with the device handle is the IOP boundary; the host
// card is always formatted, so the host answers SCE_OK without erasing it.
inline int32_t iosMcFormat(int32_t /*device*/, int32_t verbose) {
    if (verbose != 0) {                                    // 400045cc beq a1,zero,400045e0
        LoaderSysPrintf(                                   // 400045d8 jal [reloc NAME]
            "getIosMc:\x1b[31m slot num error \x1b[m\n");  // a0 = 0x40034180 (sect-8 + 0x6C0)
    }
    return 0;
}

// Host equivalent of iosMcGetInfo (RETAIL KERNEL 0x40004058): sceMc2GetInfo, then ONE word,
// +8 of its info struct, through a2 (0x400040D4 `sw v1,0(s3)`). The MANAGER type-2 worker
// compares that word, signed, against cluster counts (0x402CF464, 0x402CF4CC): it is the free
// space in 1 KB clusters.
// UPGRADED: pc_save_ui -- the free space of the drive holding the save folder, capped at 8000.
// UNRECOVERABLE (pc_save_ui off, or the drive cannot be measured): a host directory has no
//   capacity. CHOICE: McInfo::freeSpace (8000, an empty 8 MB card), above every cluster count the
//   save needs, so the worker never takes its "not enough space" arm (info[0] = 2).
inline int32_t iosMcGetInfo(int32_t device, int32_t verbose, int32_t* outInfo) {
    mcHostVerbose(verbose);
    if (device != 0)
        return kMcHostNoDevice;
#if AOM_DEBUG_TOOLS
    // AOM_MC_NO_CARD=1: no card; =loaded: the card is pulled once the boot check has read its option data. The boot
    // check holds its alert only while it finds no card (capture routes).
    static const char* const noCard = std::getenv("AOM_MC_NO_CARD");
    if (noCard != nullptr && (std::strcmp(noCard, "loaded") != 0 ||
                              *ps2mem::ps2ptr<std::int32_t>(cell::gamecore::opflowMcBootLoadedOptionData) != 0))
        return kMcHostNoDevice;
#endif
    if (outInfo) {
        int32_t freeKb = McInfo{}.freeSpace;
        if (platform::pcSaveUiEnabled()) {
            std::error_code ec;
            const std::filesystem::space_info si = std::filesystem::space(mcHostBase(), ec);
            if (!ec)
                freeKb = static_cast<int32_t>(std::min<std::uintmax_t>(si.available >> 10, 8000));
        }
        *outInfo = freeKb;
    }
    return kMcHostOk;
}

// Host equivalent of iosMcInit (PREVIEW KERNEL 0x40003F10).
// The host card is inserted and formatted from boot: its root directory is created here, so a
// first boot reads as an empty card (the type-2 worker's "no save directory" arm) and the save
// worker's iosMcMkDir has a parent.
inline int32_t iosMcInit() {
    McSystem& mc = getMcSystem();
    std::error_code ec;
    std::filesystem::create_directories(mcHostBase(), ec);
    mc.initialized = true;
    return 0;
}

// Host equivalent of iosMcMkDir (PREVIEW KERNEL 0x400041D8): sceMc2MkDir.
inline int32_t iosMcMkDir(int32_t device, int32_t verbose, const char* dir) {
    mcHostVerbose(verbose);
    std::filesystem::path p;
    if (!mcHostPath(device, dir, p))
        return kMcHostNoDevice;
    std::error_code ec;
    if (std::filesystem::exists(p, ec))
        return kMcHostExists;
    if ((platform::pcSaveUiEnabled() || platform::coopSession()) && p.parent_path() == mcHostRoot())
        std::filesystem::create_directories(p.parent_path(), ec);
    if (!std::filesystem::is_directory(p.parent_path(), ec))
        return kMcHostNoEntry;
    return std::filesystem::create_directory(p, ec) ? kMcHostOk : kMcHostOther;
}

// Host equivalent of iosMcUnformat (PREVIEW KERNEL 0x40004608)
// The iosMcFormat shape ending in `j sceMc2Unformat`; the host card is never unformatted, so the
// host answers SCE_OK.
inline int32_t iosMcUnformat(int32_t /*device*/, int32_t verbose) {
    mcHostVerbose(verbose);  // 40004614 beq a1,zero / 40004620 jal LoaderSysPrintf
    return 0;
}

}  // namespace kernel
