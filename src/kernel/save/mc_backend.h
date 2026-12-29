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

#include "../kernel_decls.h"
#include "../platform/settings_backend.h"

namespace kernel {

// The EE-loader console import the diagnostic calls by relocation NAME; body link_globals.cpp.
extern "C" int32_t LoaderSysPrintf(const char* fmt, ...);

// The KERNEL table's status codes for the sceMc2 results the host card can produce.
constexpr int32_t kMcHostOk = 0;        // SCE_OK
constexpr int32_t kMcHostNoDevice = 1;  // SCE_ENODEV 0x13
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

// saves/ under the working folder, or in the data location when that is not the exe's folder.
inline std::filesystem::path mcHostBase() {
    return platform::dataRootMoved() ? platform::dataRoot() / "saves" : std::filesystem::path(getMcSystem().basePath);
}

// The folder holding the card: saves/, or saves/coop/ in the co-op session and saves/online/ with online on (cards of
// their own).
inline std::filesystem::path mcHostCardBase() {
    const std::filesystem::path base = mcHostBase();
    return platform::coopSession() ? base / "coop" : platform::onlineOn() ? base / "online" : base;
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
    std::error_code ec;
    if (std::filesystem::exists(p, ec))
        return kMcHostExists;
    if (!std::filesystem::is_directory(p.parent_path(), ec))
        return kMcHostNoEntry;
    std::FILE* f = platform::dataOpen(p, "wb");
    if (!f)
        return kMcHostOther;
    std::fclose(f);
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
    const std::string pattern = p.filename().string();
    const std::filesystem::path dir = p.parent_path();
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec))
        return kMcHostNoEntry;

    std::vector<std::filesystem::directory_entry> matched;
    std::filesystem::directory_iterator it(dir, ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        if (mcHostNameMatches(pattern.c_str(), it->path().filename().string().c_str())) {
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
        const std::string nm = matched[i].path().filename().string();
        const int32_t size = matched[i].is_regular_file(ec) ? static_cast<int32_t>(matched[i].file_size(ec)) : 0;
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
    std::error_code ec;
    if (!std::filesystem::exists(p, ec))
        return kMcHostNoEntry;
    return std::filesystem::remove(p, ec) ? kMcHostOk : kMcHostOther;
}

// Host equivalent of iosMcReadFile (PREVIEW KERNEL 0x400043D0): sceMc2ReadFile(name, buffer,
// offset, size). A short read is still a non-negative sceMc2 result, so it returns 0 and leaves
// the rest of the buffer as it was.
inline int32_t iosMcReadFile(int32_t device, int32_t verbose, const char* name, void* buffer, int32_t offset,
                             int32_t size) {
    mcHostVerbose(verbose);
    std::filesystem::path p;
    if (!mcHostPath(device, name, p))
        return kMcHostNoDevice;
    std::FILE* f = platform::dataOpen(p, "rb");
    if (!f)
        return kMcHostNoEntry;
    if (std::fseek(f, offset, SEEK_SET) == 0 && size > 0) {
        std::fread(buffer, 1, static_cast<std::size_t>(size), f);
    }
    std::fclose(f);
    return kMcHostOk;
}

// Host equivalent of iosMcWriteFile (PREVIEW KERNEL 0x400044C8): sceMc2WriteFile(name, buffer,
// offset, size) into an existing file, extending it.
inline int32_t iosMcWriteFile(int32_t device, int32_t verbose, const char* name, const void* buffer, int32_t offset,
                              int32_t size) {
    mcHostVerbose(verbose);
    std::filesystem::path p;
    if (!mcHostPath(device, name, p))
        return kMcHostNoDevice;
    std::FILE* f = platform::dataOpen(p, "r+b");
    if (!f)
        return kMcHostNoEntry;
    bool ok = std::fseek(f, offset, SEEK_SET) == 0;
    if (ok && size > 0) {
        ok = std::fwrite(buffer, 1, static_cast<std::size_t>(size), f) == static_cast<std::size_t>(size);
    }
    ok = (std::fclose(f) == 0) && ok;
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
    if ((platform::pcSaveUiEnabled() || platform::coopSession() || platform::onlineOn()) &&
        p.parent_path() == mcHostRoot())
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
