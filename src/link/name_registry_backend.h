#pragma once
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include <SDL.h>

#include "../kernel/io/file_backend.h"
#include "../kernel/isys/strhash_resolve.h"
#include "../kernel/memory/ps2_memory.h"  // ps2mem::forEachUnresolvedImportCell

namespace kernel {
namespace name_registry {

enum class Module : uint8_t { Boot, Kernel, Gamecore, Manager };

enum : uint8_t { kExport = 1, kFormedInCode = 2, kFormedInData = 4 };

struct Function {
    uint32_t previewOrigin;
    uint32_t size;
    Module module;
    uint8_t flags;
};

// function < 0: a data export, resolved to previewAddr (data cells keep their emulated address).
struct Name {
    const char* name;
    uint32_t hash;
    int32_t function;
    Module module;
    Module exportedBy;  // the XFF whose symbol table carries it (Boot names: KERNEL)
    uint32_t previewAddr;
    uint32_t size;
};

struct DataCodeWord {
    uint32_t cell;  // in a placed module .data/.rodata image
    int32_t function;
};

struct RetailSide {
    uint32_t origin;  // 0: the entry has no RETAIL function
    uint32_t size;
    uint8_t flags;
};

// hostAddr: a data export's host cell (the PREVIEW export of that name); 0 = none, not registered.
struct RetailName {
    const char* name;
    uint32_t hash;
    int32_t function;
    Module module;
    Module exportedBy;
    uint32_t retailAddr;
    uint32_t size;
    uint32_t hostAddr;
};

#include "name_registry_preview.inc"
#include "name_registry_retail.inc"

// Entry i: kFunctions[i], then kAddedFunctions (RETAIL functions with no PREVIEW entry).
constexpr uint32_t kAllFunctionCount = kFunctionCount + kAddedFunctionCount;
static_assert(sizeof(kRetailSides) / sizeof(kRetailSides[0]) == kAllFunctionCount, "one RETAIL side per entry");

inline const Function& functionAt(uint32_t i) {
    return i < kFunctionCount ? kFunctions[i] : kAddedFunctions[i - kFunctionCount];
}

constexpr uint32_t kHandleBase = 0x403C0000u;
constexpr uint32_t kHandleEnd = 0x40400000u;

constexpr uint32_t handleOf(uint32_t function) {
    return kHandleBase + 4u * function;
}

inline const char* moduleName(Module m) {
    switch (m) {
    case Module::Boot:
        return "BOOT";
    case Module::Kernel:
        return "KERNEL";
    case Module::Gamecore:
        return "GAMECORE";
    case Module::Manager:
        return "MANAGER";
    }
    return "?";
}

constexpr int32_t kFunctionUnknown = -1;
// A legacy preview origin two modules' functions share (GAMECORE's .text runs past 0x40200000).
constexpr int32_t kFunctionAmbiguous = -2;

// Preview origin -> function index, or kFunctionAmbiguous where two functions share the origin. RETAIL
// origins are not keys: 238 of them are the number of another entry's preview origin.
inline const std::unordered_map<uint32_t, int32_t>& originMap() {
    static const std::unordered_map<uint32_t, int32_t> map = [] {
        std::unordered_map<uint32_t, int32_t> m;
        for (uint32_t i = 0; i < kAllFunctionCount; ++i) {
            if (functionAt(i).previewOrigin == 0)
                continue;
            auto ins = m.emplace(functionAt(i).previewOrigin, static_cast<int32_t>(i));
            if (!ins.second)
                ins.first->second = kFunctionAmbiguous;
        }
        return m;
    }();
    return map;
}

// A code word as a function index: a registry handle, or a legacy preview origin (no producer stores
// one since roadmap step 2; still accepted).
inline int32_t functionOf(uint32_t word) {
    if (word >= kHandleBase && word < handleOf(kAllFunctionCount) && (word & 3u) == 0)
        return static_cast<int32_t>((word - kHandleBase) / 4u);
    auto it = originMap().find(word);
    return it == originMap().end() ? kFunctionUnknown : it->second;
}

inline std::string functionLabel(uint32_t function) {
    std::string s = moduleName(functionAt(function).module);
    char buf[80];
    int n = std::snprintf(buf, sizeof buf, " #%u", function);
    if (functionAt(function).previewOrigin != 0)
        n += std::snprintf(buf + n, sizeof buf - n, " origin 0x%08X", functionAt(function).previewOrigin);
    if (kRetailSides[function].origin != 0)
        std::snprintf(buf + n, sizeof buf - n, " retail 0x%08X", kRetailSides[function].origin);
    const char* sep = " ";
    std::vector<const char*> seen;
    auto add = [&](const char* name) {
        for (const char* x : seen)
            if (std::strcmp(x, name) == 0)
                return;
        seen.push_back(name);
        s += sep;
        s += name;
        sep = "/";
    };
    for (uint32_t i = 0; i < kNameCount; ++i)
        if (kNames[i].function == static_cast<int32_t>(function))
            add(kNames[i].name);
    for (uint32_t i = 0; i < kRetailNameCount; ++i)
        if (kRetailNames[i].function == static_cast<int32_t>(function))
            add(kRetailNames[i].name);
    if (*sep == ' ')
        s += " (no export name)";
    return s + buf;
}

// The one place a dispatch site reports a word it has no case for. Stops the game unless
// AOM_REGISTRY_MISS=skip, which logs once per (site, word) and lets the site return its failure value.
inline void missingFunction(const char* site, uint32_t word, const char* argFmt = "", ...) {
    const char* policy = std::getenv("AOM_REGISTRY_MISS");
    const bool skip = policy && std::strcmp(policy, "skip") == 0;
    if (skip) {
        static std::vector<std::pair<std::string, uint32_t>> seen;
        for (const auto& s : seen)
            if (s.second == word && s.first == site)
                return;
        seen.emplace_back(site, word);
    }

    char args[160] = " ";
    va_list ap;
    va_start(ap, argFmt);
    std::vsnprintf(args + 1, sizeof args - 1, argFmt, ap);
    va_end(ap);
    if (args[1] == '\0')
        args[0] = '\0';

    std::string what;
    const int32_t f = functionOf(word);
    if (f >= 0) {
        what = "registry function " + functionLabel(static_cast<uint32_t>(f)) + " has no body here";
    } else if (f == kFunctionAmbiguous) {
        what = "ambiguous legacy address, candidates";
        for (uint32_t i = 0; i < kAllFunctionCount; ++i)
            if (functionAt(i).previewOrigin == word)
                what += " [" + functionLabel(i) + "]";
    } else {
        for (uint32_t i = 0; i < kNameCount; ++i) {
            if (kNames[i].hash != word)
                continue;
            what += what.empty() ? "unresolved name " : ", ";
            what += kNames[i].name;
        }
        for (uint32_t i = 0; i < kRetailNameCount && what.empty(); ++i)
            if (kRetailNames[i].hash == word)
                what = std::string("unresolved name ") + kRetailNames[i].name;
        if (what.empty())
            what = "not a function word";
    }

    SDL_Log("[name-registry] MISS %s word 0x%08X%s: %s%s", site, word, args, what.c_str(),
            skip ? " -- skipped (AOM_REGISTRY_MISS=skip)" : " -- STOP");
    std::fprintf(stderr, "[name-registry] MISS %s word 0x%08X%s: %s%s\n", site, word, args, what.c_str(),
                 skip ? " -- skipped (AOM_REGISTRY_MISS=skip)" : " -- STOP");
    std::fflush(stderr);
    if (!skip)
        std::abort();
}

enum class Build : uint8_t { Preview, Retail };

inline const char* buildName(Build b) {
    return b == Build::Retail ? "RETAIL" : "PREVIEW";
}

// One export of one build's XFFs. value: what isysSearchSymbol hands out (a function's handle, a data
// export's host cell); 0 = a data export with no host cell, not registered.
struct ExportRow {
    const char* name;
    uint32_t hash;
    int32_t function;
    Module module;
    Module exportedBy;
    uint32_t xffAddr;
    uint32_t value;
};

inline const std::vector<ExportRow>& exportRows(Build b) {
    static const std::vector<ExportRow> rows[2] = {
        [] {
            std::vector<ExportRow> v;
            for (uint32_t i = 0; i < kNameCount; ++i) {
                const Name& n = kNames[i];
                v.push_back({n.name, n.hash, n.function, n.module, n.exportedBy, n.previewAddr,
                             n.function >= 0 ? handleOf(static_cast<uint32_t>(n.function)) : n.previewAddr});
            }
            return v;
        }(),
        [] {
            std::vector<ExportRow> v;
            for (uint32_t i = 0; i < kRetailNameCount; ++i) {
                const RetailName& n = kRetailNames[i];
                v.push_back({n.name, n.hash, n.function, n.module, n.exportedBy, n.retailAddr,
                             n.function >= 0 ? handleOf(static_cast<uint32_t>(n.function)) : n.hostAddr});
            }
            return v;
        }()};
    return rows[b == Build::Retail ? 1 : 0];
}

// The build whose XFFs the disc carries, which decides the export set the boot registers.
inline Build& exportBuild() {
    static Build b = Build::Preview;
    return b;
}

// SYSTEM.CNF's BOOT2 line names the disc's boot ELF: SCES_533.26 is the RETAIL PAL build. Anything
// else, or no SYSTEM.CNF, is PREVIEW (choice: the build every host table was generated for).
inline Build discBuild(const std::string& discRoot, std::string& boot2) {
    boot2 = "no SYSTEM.CNF";
    std::FILE* f = ::kernel::nicoOpenRead(::kernel::discHostPath(discRoot + "/SYSTEM.CNF"));
    if (f == nullptr)
        return Build::Preview;
    char buf[1024] = {};
    const size_t n = std::fread(buf, 1, sizeof buf - 1, f);
    std::fclose(f);
    const std::string text(buf, n);
    const size_t at = text.find("BOOT2");
    if (at == std::string::npos) {
        boot2 = "no BOOT2 line";
        return Build::Preview;
    }
    boot2 = text.substr(at, text.find_first_of("\r\n", at) - at);
    return boot2.find("SCES_533.26") != std::string::npos ? Build::Retail : Build::Preview;
}

// Rule 4(b) host glue: the export pass (KERNEL 0x40007AE0) of the MANAGER.XFF / GAMECORE.XFF load
// (IosCdvdManagerSimulation 0x40009270/98, 0x4000935C), served from the registry instead of the
// disc. Each build's table holds its XFFs' exports in symbol-table order, so the gSymbolHash nodes are
// allocated from rootPtn in the order the XFF pass allocated them.
inline int registerModuleExports(Module xff, int* unbound = nullptr) {
    int n = 0;
    for (const ExportRow& r : exportRows(exportBuild())) {
        if (r.exportedBy != xff)
            continue;
        if (r.value == 0) {
            if (unbound)
                ++*unbound;
            continue;
        }
        ::kernel::xff2sym::registerResolvedSymbolByName(r.name, r.value);
        ++n;
    }
    return n;
}

// What the disc XFF export pass produced (AOM_REGISTRY_SHADOW=1 only), per module XFF, in order.
inline std::vector<std::pair<std::string, uint32_t>>& shadowLoaded(Module m) {
    static std::vector<std::pair<std::string, uint32_t>> tables[4];
    return tables[static_cast<int>(m)];
}

inline void shadowNote(Module xff, const char* name, uint32_t addr) {
    shadowLoaded(xff).emplace_back(name, addr);
}

// Every name the disc XFFs and the export build's table disagree on is logged: present on one side
// only, a different address, a different position in the XFF's order, or a precomputed hash that
// MakeStrHashValue does not reproduce. Only XFFs passed to shadowNote are compared.
inline int shadowCompare() {
    const Build build = exportBuild();
    const std::vector<ExportRow>& rows = exportRows(build);
    int disagree = 0, agree = 0, notLoaded = 0;
    for (int m = 0; m < 4; ++m) {
        const auto& loaded = shadowLoaded(static_cast<Module>(m));
        size_t k = 0;
        for (size_t i = 0; i < rows.size() && !loaded.empty(); ++i) {
            if (static_cast<int>(rows[i].exportedBy) != m)
                continue;
            if (k >= loaded.size() || loaded[k].first != rows[i].name) {
                SDL_Log("[name-registry] DISAGREE %s %s: registry position %zu, XFF has %s there",
                        moduleName(static_cast<Module>(m)), rows[i].name, k,
                        k < loaded.size() ? loaded[k].first.c_str() : "nothing");
                ++disagree;
            }
            ++k;
        }
        if (!loaded.empty() && k != loaded.size()) {
            SDL_Log("[name-registry] DISAGREE %s: registry %zu exports, XFF %zu", moduleName(static_cast<Module>(m)), k,
                    loaded.size());
            ++disagree;
        }
    }
    std::unordered_map<std::string, bool> seen[4];
    std::unordered_map<std::string, uint32_t> byName[4];
    for (int m = 0; m < 4; ++m)
        for (const auto& kv : shadowLoaded(static_cast<Module>(m)))
            byName[m].emplace(kv.first, kv.second);
    for (const ExportRow& n : rows) {
        if (::kernel::MakeStrHashValue(n.name) != n.hash) {
            SDL_Log("[name-registry] DISAGREE %s %s: generated hash 0x%08X, MakeStrHashValue 0x%08X",
                    moduleName(n.module), n.name, n.hash, ::kernel::MakeStrHashValue(n.name));
            ++disagree;
        }
        auto& loaded = byName[static_cast<int>(n.exportedBy)];
        if (loaded.empty()) {
            ++notLoaded;
            continue;
        }
        seen[static_cast<int>(n.exportedBy)][n.name] = true;
        auto it = loaded.find(n.name);
        if (it == loaded.end()) {
            SDL_Log("[name-registry] DISAGREE %s %s: in the registry, not in the loaded XFF", moduleName(n.module),
                    n.name);
            ++disagree;
        } else if (it->second != n.xffAddr) {
            SDL_Log("[name-registry] DISAGREE %s %s: XFF 0x%08X, registry %s address 0x%08X", moduleName(n.module),
                    n.name, it->second, buildName(build), n.xffAddr);
            ++disagree;
        } else {
            ++agree;
        }
    }
    for (int m = 0; m < 4; ++m) {
        for (const auto& kv : shadowLoaded(static_cast<Module>(m))) {
            if (seen[m].count(kv.first))
                continue;
            SDL_Log("[name-registry] DISAGREE %s %s: in the loaded XFF (0x%08X), not in the registry",
                    moduleName(static_cast<Module>(m)), kv.first.c_str(), kv.second);
            ++disagree;
        }
    }
    SDL_Log("[name-registry] shadow: %u functions (handles 0x%08X..0x%08X), %s %zu names: %d agree, "
            "%d disagree, %d in XFFs not compared",
            kAllFunctionCount, kHandleBase, handleOf(kAllFunctionCount) - 4u, buildName(build), rows.size(), agree,
            disagree, notLoaded);
    return disagree;
}

// Rule 4(b) host glue: the R_MIPS_32 pass of the module loads, for the cells whose relocation names a
// function start. The module data (ps2mem::placeModuleData) holds the origin there; this writes the handle. A cell that does not hold the origin is logged and left alone.
// Returns the number of those (expected 0).
inline int relocateDataCodeWords() {
    int bad = 0;
    auto relocate = [&bad](const DataCodeWord& w, uint32_t origin) {
        uint32_t* const cell = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(w.cell));
        if (*cell != origin) {
            SDL_Log("[name-registry] DISAGREE data cell 0x%08X holds 0x%08X, its relocation names %s", w.cell, *cell,
                    functionLabel(static_cast<uint32_t>(w.function)).c_str());
            ++bad;
            return;
        }
        *cell = handleOf(static_cast<uint32_t>(w.function));
    };
    for (uint32_t i = 0; i < kDataCodeWordCount; ++i) {
        const DataCodeWord& w = kDataCodeWords[i];
        if (!kRetailLayout[static_cast<int>(kFunctions[w.function].module)])
            relocate(w, kFunctions[w.function].previewOrigin);
    }
    for (uint32_t i = 0; i < kRetailDataCodeWordCount; ++i)
        relocate(kRetailDataCodeWords[i], kRetailSides[kRetailDataCodeWords[i].function].origin);
    // A cell whose relocation names another module's export is filled by NAME at load; the placed
    // images are the RETAIL ones (kRetailLayout), so the RETAIL export set names the function.
    ::kernel::ps2mem::forEachUnresolvedImportCell([](uint32_t cell, const char* importName) {
        for (const ExportRow& r : exportRows(Build::Retail)) {
            if (r.function >= 0 && std::strcmp(r.name, importName) == 0) {
                *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(cell)) = r.value;
                return;
            }
        }
        SDL_Log("[name-registry] import cell 0x%08X names %s, which no RETAIL export carries", cell, importName);
    });
    return bad;
}

// The boot registration, at the point the two XFF loads ran: MANAGER, then GAMECORE, from the export
// table of the disc's build. KERNEL's exports are not registered (the host never registered them).
inline void registerBootExports() {
    std::string boot2;
    exportBuild() = discBuild(::kernel::getCdStream().hostDiscRoot, boot2);
    int unbound = 0;
    const int manager = registerModuleExports(Module::Manager, &unbound);
    SDL_Log("[manager-exports] name registry: %d exports registered", manager);
    const int gamecore = registerModuleExports(Module::Gamecore, &unbound);
    SDL_Log("[gamecore-exports] name registry: %d exports registered", gamecore);
    int badHash = 0;
    for (Build b : {Build::Preview, Build::Retail}) {
        for (const ExportRow& r : exportRows(b)) {
            if (::kernel::MakeStrHashValue(r.name) == r.hash)
                continue;
            SDL_Log("[name-registry] DISAGREE %s %s %s: generated hash 0x%08X, MakeStrHashValue 0x%08X", buildName(b),
                    moduleName(r.module), r.name, r.hash, ::kernel::MakeStrHashValue(r.name));
            ++badHash;
        }
    }
    SDL_Log("[name-registry] %u functions (handles 0x%08X..0x%08X), %s export set (%s): %zu names, %d registered, "
            "%d without a host cell, %d hash disagree; no disc XFF read (AOM_REGISTRY_SHADOW=1 compares them)",
            kAllFunctionCount, kHandleBase, handleOf(kAllFunctionCount) - 4u, buildName(exportBuild()), boot2.c_str(),
            exportRows(exportBuild()).size(), manager + gamecore, unbound, badHash);
}

}  // namespace name_registry
}  // namespace kernel
