#include "../../debug/debug_hooks_backend.h"
#include "ps2_memory.h"
#include "module_data_backend.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <algorithm>
#include <cerrno>
#include <sys/mman.h>
#include <unistd.h>
#endif
#include "host_map_backend.h"
#include "../platform/android_java_heap_backend.h"

namespace kernel {
namespace ps2mem {
namespace {

struct Region {
    const char* name;
    std::uintptr_t base;
    std::size_t size;
    bool optional = false;  // a failure caps the heap window instead of failing reserve()
};
#if defined(__ANDROID__) || defined(AOM_PS2MEM_MOVABLE_TEST)
Region kRegions[] = {
#else
const Region kRegions[] = {
#endif
    {"globals", 0x40000000ULL, 0x00400000},  // module .data/globals (4 MB)
// EE main RAM up to MAIN_RAM_CAPPED_END: rootPtn, then the heap info area from INFO_AREA_BASE.
#if defined(__ANDROID__) || defined(AOM_PS2MEM_MOVABLE_TEST)
    {"lowram", 0x00010000ULL, LOW_RAM_END - 0x00010000u},
    {"mainram", INFO_AREA_BASE, MAIN_RAM_CAPPED_END - INFO_AREA_BASE},
#else
    {"mainram", 0x00010000ULL, 0x03FF0000},  // [0x10000,0x4000000)
#endif
    {"mainram_hi", MAIN_RAM_CAPPED_END, MAIN_RAM_LIMIT - MAIN_RAM_CAPPED_END, true},
    {"modelres", MODEL_RES_BASE, MODEL_RES_SIZE},           // host model-resource placements
    {"scratchpad", SPR_HOST_BASE, SPR_SIZE},                // SPR (16 KB)
    {"lowshadow", LOWRAM_SHADOW_BASE, LOWRAM_SHADOW_SIZE},  // shadow for PS2 [0,0x10000)
    {"hostheap", ARENA_BASE, ARENA_SIZE},                   // host root-heap arena (disjoint from segid<<16)
};

constexpr std::size_t kRegionCount = sizeof(kRegions) / sizeof(kRegions[0]);
constexpr std::size_t kMainRamHi = kMovable ? 3 : 2;
constexpr std::size_t kHeapShadowSize = 0x08000000u >> 2;

void useHostLayout([[maybe_unused]] const HostLayout& l) {
#if defined(__ANDROID__) || defined(AOM_PS2MEM_MOVABLE_TEST)
    setHostLayout(l);
    const std::uintptr_t bases[] = {0x40000000ULL,  0x00010000ULL, INFO_AREA_BASE,     MAIN_RAM_CAPPED_END,
                                    MODEL_RES_BASE, SPR_HOST_BASE, LOWRAM_SHADOW_BASE, ARENA_BASE};
    static_assert(sizeof(bases) / sizeof(bases[0]) == kRegionCount);
    for (std::size_t i = 0; i < kRegionCount; ++i)
        kRegions[i].base = bases[i];
#endif
}

bool inMainRamSpan(std::uintptr_t a, std::size_t n) {
    if (HOST_REBASE != 0)
        return (a >= 0x00010000ULL && a + n <= LOW_RAM_END) || (a >= INFO_AREA_BASE && a + n <= mainRamEnd);
    else
        return a >= 0x00010000ULL && a + n <= mainRamEnd;
}

struct Partition {
    std::uintptr_t base, end, cursor;
};

struct State {
    bool reserved = false;
    bool mapped[kRegionCount] = {};
    bool globalsBorrowed = false;  // they lie in memory of the system's Java runtime, never to be unmapped here
    HostRefusal refusal;
    std::uintptr_t arenaCursor = ARENA_BASE;
    std::vector<Partition> partitions;
};
State& st() {
    static State s;
    return s;
}

std::uintptr_t alignUp(std::uintptr_t v, std::size_t a) {
    return a ? ((v + (a - 1)) & ~(std::uintptr_t)(a - 1)) : v;
}
// What placeModuleData() placed; the segments' bytes are released once they are in place.
module_data::Image& placedModules() {
    static module_data::Image image;
    return image;
}
Partition* find(std::uintptr_t handle) {
    for (auto& p : st().partitions)
        if (p.base == handle)
            return &p;
    return nullptr;
}

// The DATA pointers that share the mc descriptor block -- the negative control for the guard.
struct ModuleDataDescriptorString {
    std::uint32_t addr;    // the cell
    std::uint32_t target;  // the R_MIPS_32 truetarget (GAMECORE sect 8)
    const char* text;      // the bytes that must still be there
};
const ModuleDataDescriptorString kModuleDataDescriptorStrings[] = {
    {cell::gamecore::mcFileTableIconSysName, cell::gamecore::strIconSys, "icon.sys"},    // mc file list [0].mcFileName
    {cell::gamecore::mcFileTableIconName, cell::gamecore::strBoyBlkIco, "boy_blk.ico"},  // mc file list [1].mcFileName
};

std::uint32_t readCell32(std::uint32_t a) {
    std::uint32_t v;
    std::memcpy(&v, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(a)), 4);
    return v;
}

struct ExecProbe {
    std::uintptr_t lo = 0;
    std::uintptr_t hi = 0;  // hi == lo -> memo empty
    bool exec = false;
    std::size_t queries = 0;
};

// True when a call through `a` could execute host code.  MEM_COMMIT is required: a reserved or
// free page faults on execute anyway, which is the outcome we want.
#ifndef _WIN32
struct HostMapping {
    std::uintptr_t lo, hi;
    bool exec;
};
// /proc/self/maps, read on the first query (the guard runs inside reserve()).
const std::vector<HostMapping>& hostMappings() {
    static const std::vector<HostMapping> maps = [] {
        std::vector<HostMapping> v;
        if (std::FILE* f = std::fopen("/proc/self/maps", "r")) {
            char line[512];
            while (std::fgets(line, sizeof(line), f)) {
                unsigned long long lo = 0, hi = 0;
                char perms[5] = {};
                if (std::sscanf(line, "%llx-%llx %4s", &lo, &hi, perms) == 3)
                    v.push_back({static_cast<std::uintptr_t>(lo), static_cast<std::uintptr_t>(hi), perms[2] == 'x'});
            }
            std::fclose(f);
        }
        std::sort(v.begin(), v.end(), [](const HostMapping& x, const HostMapping& y) { return x.lo < y.lo; });
        return v;
    }();
    return maps;
}
#endif

bool hostExecutableAt(std::uint32_t a, ExecProbe& memo) {
    const std::uintptr_t p = static_cast<std::uintptr_t>(a);
    if (memo.hi > memo.lo && p >= memo.lo && p < memo.hi)
        return memo.exec;
#ifndef _WIN32
    ++memo.queries;
    const std::vector<HostMapping>& maps = hostMappings();
    auto it =
        std::upper_bound(maps.begin(), maps.end(), p, [](std::uintptr_t q, const HostMapping& m) { return q < m.lo; });
    if (it != maps.begin() && p < std::prev(it)->hi) {
        memo.lo = std::prev(it)->lo;
        memo.hi = std::prev(it)->hi;
        memo.exec = std::prev(it)->exec;
        return memo.exec;
    }
    // An unmapped gap: memo it as the free range between its neighbours.
    memo.lo = it != maps.begin() ? std::prev(it)->hi : 0;
    memo.hi = it != maps.end() ? it->lo : ~std::uintptr_t(0);
    memo.exec = false;
    return false;
#else
    MEMORY_BASIC_INFORMATION mbi;
    ++memo.queries;
    if (VirtualQuery(reinterpret_cast<LPCVOID>(p), &mbi, sizeof(mbi)) != sizeof(mbi)) {
        memo.lo = memo.hi = 0;  // unqueryable -> not executable, and memo nothing
        return false;
    }
    const DWORD exec = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    memo.lo = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress);
    memo.hi = memo.lo + mbi.RegionSize;
    // Protect is only meaningful for a committed region; the short-circuit keeps a reserved or
    // free region's stale Protect bits out of the answer.
    memo.exec = (mbi.State == MEM_COMMIT) && (mbi.Protect & exec) != 0;
    return memo.exec;
#endif
}

// The wild-call guard.  Returns the violation count; prints one `ps2mem: !!` line per violation
// and nothing at all when the invariant holds, so the boot log is unchanged on the happy path.
// `verbose` additionally lists the whole inventory (AOM_DIAG_MODDATA).
std::size_t checkFnPtrCellInvariants(bool verbose) {
    std::size_t bad = 0;
    ExecProbe memo;  // shared by every executability question below

    // (1) Cross-module sect-0 imports: MUST still be zero.  Was diagnostic-only until now; a
    // wild call cannot be conditional on an env var.
    for (const module_data::Cell& c : placedModules().imports) {
        const std::uint32_t v = readCell32(c.addr);
        if (v != 0) {
            ++bad;
            std::fprintf(stderr,
                         "ps2mem: !! unresolved-import cell 0x%08X (%s) = %08X,"
                         " expected 0 -- an unresolvable fnptr slot is ARMED\n",
                         c.addr, c.symbol.c_str(), v);
        }
    }

    // (2) Every cell holding a PS2 .text address (switch tables, function-pointer slots): it still holds its
    // relocation's target, and that address MUST NOT be host-executable, so a dispatch through it cannot run code.
    std::size_t textExecutable = 0, named = 0;
    for (const module_data::Cell& c : placedModules().textCells) {
        const std::uint32_t v = readCell32(c.addr);
        const bool okValue = v == c.value;
        const bool executable = hostExecutableAt(v, memo);
        const char* const symbol = c.symbol.empty() ? "unnamed" : c.symbol.c_str();
        named += c.symbol.empty() ? 0 : 1;
        if (!okValue) {
            ++bad;
            std::fprintf(stderr,
                         "ps2mem: !! .text-armed cell 0x%08X (%s) = %08X, expected"
                         " %08X (its R_MIPS_32 truetarget)\n",
                         c.addr, symbol, v, c.value);
        }
        if (executable) {
            ++bad;
            ++textExecutable;
            std::fprintf(stderr,
                         "ps2mem: !! .text-armed cell 0x%08X (%s) holds %08X which"
                         " is HOST-EXECUTABLE -- a wild call is no longer bounded\n",
                         c.addr, symbol, v);
        }
        if (verbose && !c.symbol.empty())
            std::fprintf(stderr,
                         "AOM_DIAG_MODDATA armed fnptr 0x%08X = %08X (%s) -- value %s,"
                         " target %s\n",
                         c.addr, v, symbol, okValue ? "matches the relocation" : "DISAGREES with the relocation",
                         executable ? "HOST-EXECUTABLE" : "non-executable (no host dispatch)");
    }

    // (3) The legitimate data pointers sharing that table: follow each one and compare bytes.
    for (const ModuleDataDescriptorString& c : kModuleDataDescriptorStrings) {
        const std::uint32_t v = readCell32(c.addr);
        const char* payload = reinterpret_cast<const char*>(static_cast<std::uintptr_t>(v));
        const bool okPtr = (v == c.target);
        const bool okStr = okPtr && std::strncmp(payload, c.text, std::strlen(c.text) + 1) == 0;
        if (!okPtr || !okStr) {
            ++bad;
            std::fprintf(stderr,
                         "ps2mem: !! descriptor string cell 0x%08X = %08X (expected"
                         " %08X -> \"%s\") -- a legitimate data pointer was disturbed\n",
                         c.addr, v, c.target, c.text);
        } else if (verbose) {
            std::fprintf(stderr,
                         "AOM_DIAG_MODDATA descriptor string 0x%08X = %08X -> \"%s\""
                         " (intact)\n",
                         c.addr, v, payload);
        }
    }

    if (verbose) {
        std::fprintf(stderr,
                     "AOM_DIAG_MODDATA .text-armed cell census: %zu cells checked (%zu named),"
                     " %zu host-executable (expect 0); %zu VirtualQuery call%s issued"
                     " for the whole guard (the memo answers the rest from the last"
                     " reported region)\n",
                     placedModules().textCells.size(), named, textExecutable, memo.queries,
                     memo.queries == 1 ? "" : "s");
    }
    return bad;
}

#if defined(__ANDROID__) && AOM_ANDROID_APK
// After release(): what is in the way of each layout, and whether it will be there after a restart of the device.
HostRefusal explainRefusal(bool globalsBorrowed) {
    const std::vector<hostmap::Span> spans = hostmap::read();
    std::vector<std::vector<hostmap::Need>> layouts;
    std::vector<const hostmap::Span*> inTheWay;
    for (const HostLayout& l : kHostLayouts) {
        useHostLayout(l);
        std::vector<hostmap::Need> needs;
        for (std::size_t i = globalsBorrowed ? 1 : 0; i < kRegionCount; ++i) {
            if (kRegions[i].optional)
                continue;
            needs.push_back({kRegions[i].base, kRegions[i].base + kRegions[i].size});
            for (const hostmap::Span& s : spans)
                if (s.lo < needs.back().hi && s.hi > needs.back().lo &&
                    std::find(inTheWay.begin(), inTheWay.end(), &s) == inTheWay.end())
                    inTheWay.push_back(&s);
        }
        layouts.push_back(std::move(needs));
    }
    HostRefusal r;
    r.sameAtEveryStart = hostmap::sameAtEveryStart(
        spans, layouts, hostmap::heapBytes(::kernel::platform::javaheap::property("dalvik.vm.heapsize").c_str()));
    r.facts =
        ::kernel::platform::javaheap::factsText(spans) + "; " +
        (hostmap::find(spans, 0x40000000u, 0x40400000u) != nullptr && !globalsBorrowed ? "fixed part" : "every place") +
        " taken:";
    std::sort(inTheWay.begin(), inTheWay.end(),
              [](const hostmap::Span* a, const hostmap::Span* b) { return a->lo < b->lo; });
    // Neighbours of one kind joined, the first large ones named: it must fit a message box. The log has them all.
    struct Part {
        const char* kind;
        std::uintptr_t lo, hi;
    };
    std::vector<Part> parts;
    for (const hostmap::Span* s : inTheWay) {
        const char* const kind = hostmap::isMainSpace(*s)          ? "main"
                                 : hostmap::isLargeObjectSpace(*s) ? "large"
                                 : hostmap::isJitCache(*s)         ? "jit"
                                                                   : "other";
        if (!parts.empty() && parts.back().kind == std::string(kind) && s->lo - parts.back().hi <= 0x02000000u)
            parts.back().hi = s->hi;
        else
            parts.push_back({kind, s->lo, s->hi});
    }
    std::size_t named = 0;
    for (const Part& p : parts) {
        if (named == 3 || p.hi - p.lo < 0x00100000u)
            continue;
        ++named;
        char part[64];
        std::snprintf(part, sizeof part, " %s %08zX-%08zX", p.kind, static_cast<std::size_t>(p.lo),
                      static_cast<std::size_t>(p.hi));
        r.facts += part;
    }
    if (parts.size() > named)
        r.facts += " +" + std::to_string(parts.size() - named);
    std::fprintf(stderr, "ps2mem: refused: %s; %s\n", r.facts.c_str(),
                 r.sameAtEveryStart ? "the same at every start of the device"
                                    : "another start of the device may differ");
    for (const hostmap::Span& s : spans)
        std::fprintf(stderr, "ps2mem: held %08zx-%08zx %s\n", static_cast<std::size_t>(s.lo),
                     static_cast<std::size_t>(s.hi), s.name.substr(s.name.rfind('/') + 1).c_str());
    return r;
}
#endif

}  // anonymous

const HostRefusal& reserveRefusal() {
    return st().refusal;
}

bool reserve() {
    State& s = st();
    if (s.reserved)
        return true;
    bool ok = false;
    // A failed call releases what it mapped, so a retry in the same process starts clean.
    bool mapped[kRegionCount] = {};
    auto release = [&mapped, &s] {
        for (std::size_t i = s.globalsBorrowed ? 1 : 0; i < kRegionCount; ++i)
            if (mapped[i]) {
#ifdef _WIN32
                VirtualFree(reinterpret_cast<void*>(kRegions[i].base), 0, MEM_RELEASE);
#else
                munmap(reinterpret_cast<void*>(kRegions[i].base), kRegions[i].size);
#endif
                mapped[i] = false;
            }
    };
#ifndef _WIN32
    // Host function pointers are told from PS2 addresses by being >= 4 GB (a PIE image loads high).
    if (reinterpret_cast<std::uintptr_t>(&reserve) < 0x100000000ULL) {
        std::fprintf(stderr, "ps2mem::reserve: host code at %p lies below 4 GB; build as PIE\n",
                     reinterpret_cast<void*>(&reserve));
        std::abort();
    }
    // The forced-collision test: hold the PS2 scratchpad range as ART's boot image can, PROT_NONE, so a path that
    // reaches it without ps2ptr faults instead of reading ART's memory. Where the scratchpad is not rebased the
    // reserve below fails, the control.
    if (AOM_DBG_ON(DiagSprOccupied)) {
        void* const want = reinterpret_cast<void*>(static_cast<std::uintptr_t>(SPR_BASE));
        void* const held = mmap(want, SPR_SIZE, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
        if (held != want && held != MAP_FAILED)
            munmap(held, SPR_SIZE);
        std::fprintf(stderr, "ps2mem: AOM_DIAG_SPR_OCCUPIED -- 0x%08X..0x%08zX %s\n", SPR_BASE,
                     static_cast<std::size_t>(SPR_BASE + SPR_SIZE),
                     held == want ? "held PROT_NONE" : "already mapped by someone else");
    }
    // Kernels before 4.17 take MAP_FIXED_NOREPLACE as a hint, so the returned address is the test.
    const long page = sysconf(_SC_PAGESIZE);
#endif
#if defined(__ANDROID__) && AOM_ANDROID_APK
    // No layout moves the globals. Where a space of ART covers them, they are taken from it.
    if (!s.globalsBorrowed) {
        const std::vector<hostmap::Span> spans = hostmap::read();
        const Region& g = kRegions[0];
        if (hostmap::find(spans, g.base, g.base + g.size) != nullptr) {
            s.globalsBorrowed = ::kernel::platform::javaheap::borrow(g.base, g.size);
            std::fprintf(stderr, "ps2mem: the system's Java runtime covers the globals; %s\n",
                         s.globalsBorrowed ? "taken from it" : "it did not give them up");
        }
    }
#endif
    // Movable builds, a test on any device: AOM_DIAG_PS2MEM_LAYOUT=<index> tries that layout only.
    const char* const only = kMovable ? std::getenv("AOM_DIAG_PS2MEM_LAYOUT") : nullptr;
    for (const HostLayout& layout : kHostLayouts) {
        if (only != nullptr && std::atoi(only) != static_cast<int>(&layout - kHostLayouts))
            continue;
        release();
        useHostLayout(layout);
        ok = true;
#ifndef _WIN32
        for (std::size_t i = 0; i < kRegionCount; ++i) {
            const Region& r = kRegions[i];
            if (i == 0 && s.globalsBorrowed) {
                mapped[i] = true;
                continue;
            }
            if (page <= 0 || r.base % static_cast<std::uintptr_t>(page) != 0 ||
                r.size % static_cast<std::size_t>(page) != 0) {
                std::fprintf(stderr,
                             "ps2mem::reserve FAILED %s @ 0x%08zx size 0x%zx: not a multiple of the %ld-byte page\n",
                             r.name, (size_t)r.base, r.size, page);
                ok = false;
                continue;
            }
            void* p = mmap(reinterpret_cast<void*>(r.base), r.size, PROT_READ | PROT_WRITE,
                           MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
            if (p != reinterpret_cast<void*>(r.base)) {
                std::fprintf(stderr, "ps2mem::reserve FAILED %s @ 0x%08zx (got %p errno=%d)\n", r.name, (size_t)r.base,
                             p, errno);
                if (p != MAP_FAILED)
                    munmap(p, r.size);
                ok = ok && r.optional;
                continue;
            }
            mapped[i] = true;
        }
#else
        for (std::size_t i = 0; i < kRegionCount; ++i) {
            const Region& r = kRegions[i];
            void* p = VirtualAlloc((LPVOID)r.base, r.size, MEM_RESERVE | MEM_COMMIT | MEM_WRITE_WATCH, PAGE_READWRITE);
            if (p != (void*)r.base) {
                std::fprintf(stderr, "ps2mem::reserve FAILED %s @ 0x%08zx (got %p err=%lu)\n", r.name, (size_t)r.base,
                             p, GetLastError());
                if (p)
                    VirtualFree(p, 0, MEM_RELEASE);
                ok = ok && r.optional;
                continue;
            }
            mapped[i] = true;
        }
#endif
        if (ok)
            break;
        if (kMovable)
            std::fprintf(stderr, "ps2mem: host layout %d is not free\n", static_cast<int>(&layout - kHostLayouts));
    }
    if (!ok) {
        release();
#if defined(__ANDROID__) && AOM_ANDROID_APK
        s.refusal = explainRefusal(s.globalsBorrowed);
#endif
    }
    s.reserved = ok;
    s.arenaCursor = ARENA_BASE;
    if (ok) {
        std::copy(mapped, mapped + kRegionCount, s.mapped);
#ifdef _WIN32
        heapShadow = static_cast<std::uint8_t*>(
            VirtualAlloc(nullptr, kHeapShadowSize, MEM_RESERVE | MEM_COMMIT | MEM_WRITE_WATCH, PAGE_READWRITE));
#else
        void* const shadow = mmap(nullptr, kHeapShadowSize, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        heapShadow = shadow != MAP_FAILED ? static_cast<std::uint8_t*>(shadow) : nullptr;
#endif
        if (HOST_REBASE != 0 && heapShadow == nullptr) {
            std::fprintf(stderr, "ps2mem::reserve FAILED: no heap link shadow, which the rebased heap window needs\n");
            release();
            s.reserved = false;
            return false;
        }
        if (mapped[kMainRamHi] && heapShadow != nullptr)
            mainRamEnd = MAIN_RAM_LIMIT;
        else
            std::fprintf(stderr, "ps2mem: heap window capped at 0x%08X (%s)\n", MAIN_RAM_CAPPED_END,
                         mapped[kMainRamHi] ? "no heap link shadow" : "the EE RAM above it is not mapped");
        if (AOM_DBG_ON(DiagLowramPoison)) {
            std::memset(reinterpret_cast<void*>(LOWRAM_SHADOW_BASE), 0xCD, LOWRAM_SHADOW_SIZE);
            std::fprintf(stderr, "ps2mem: AOM_DIAG_LOWRAM_POISON -- low-RAM shadow filled with 0xCD\n");
        }

        // -----------------------------------------------------------------------------------
        // LOW-RAM SHADOW: the one word the binary proves cannot be zero.
        //
        // UNRECOVERABLE: the CONTENT of PS2 page 0 is not decidable from the disassembly.  EE
        // [0,0x10000) is Sony's EE kernel.  It appears in none of the three XFF images, and the
        // boot ELF SCPS_150.97 has no PT_LOAD below 0x100000 (its two loads are vaddr 0x100000
        // filesz 0x31BCC and vaddr 0x131C00 filesz 0x8580), so no image we hold carries these
        // bytes.  The shadow is therefore zero-filled: "unknown" modelled as 0.
        //
        // That is right everywhere except one address, where the GAME ITSELF excludes zero.
        // GAMECORE SetStageManagerAreaPreload (0x40128C40) is called from st_opflow's prologue
        // (0x40119D88, a0=0) while the stage-manager cell 0x40209CD4 is still 0 -- proven from
        // the call order, not assumed: CreateStageManager zeroes the cell (0x401288C8) and calls
        // stageLoadCoroutine(-1,-1), and the only value-writing arm (`sw v0,0(a3)` @0x401283B4) is
        // reached only via SetupStageManager, whose every call site st_gameflow runs AFTER
        // st_opflow returns (jal st_opflow @0x40114BC4; jal 0x40113CC8 @0x40114BD8).  So the
        // console's `lw v0,52(v1)` at 0x40128C70 reads EE 0x34 with v1 = 0 -- harmless mapped
        // RAM there, an access violation on a host where page 0 is permanently reserved.
        // 0x40128C80/8C is `div s0,v0` + `beql v0,zero ; break` (code 7): a console that boots
        // never takes that trap, so the word at EE 0x34 is NOT zero.
        //
        // CHOICE, labelled as a choice: seed *(0x34) = 1.  Tie-breaker -- seed ONLY where the
        // binary excludes zero, so 0x14/0x18/0x38 (cellW/cellH/totalRows, which have no trap)
        // stay 0.  The choice is unobservable in the result: areaIdx is 0 at that call site, so
        // quotient and remainder are 0 for any non-zero divisor, and cellW = cellH = 0 collapses
        // both world terms, giving pos = (0,0,0,1) whatever value is chosen.  Nothing else in
        // the tree reads low RAM 0x34 (measured: 313 ps2low/ps2lowp sites, none at 0x34).
        // Replace this whole block the day a real EE-kernel page-0 image exists.
        *reinterpret_cast<std::int32_t*>(LOWRAM_SHADOW_BASE + 0x34) = 1;
    }
    return ok;
}

bool placeModuleData(module_data::Image&& image) {
    if (!st().reserved)
        return false;
    placedModules() = std::move(image);
    std::size_t placed = 0;
    for (module_data::Segment& seg : placedModules().segments) {
        if (!isMapped(seg.base, seg.bytes.size())) {
            std::fprintf(stderr, "ps2mem: %s lies outside the reserved windows\n", seg.name.c_str());
            return false;
        }
        std::memcpy(reinterpret_cast<void*>(static_cast<std::uintptr_t>(seg.base)), seg.bytes.data(), seg.bytes.size());
        placed += seg.bytes.size();
        std::vector<std::uint8_t>().swap(seg.bytes);
    }
    // The line every platform prints, so a device log still matches the PC gate baselines.
    std::fprintf(stderr,
                 "ps2mem: reserved globals/mainram/scratchpad at native bases"
                 " (+%zu B module .data/.rodata over %zu segments)\n",
                 placed, placedModules().segments.size());
    if constexpr (kMovable)
        std::fprintf(stderr, "ps2mem: the scratchpad 0x%08X is mapped at host 0x%08zx, clear of ART's boot image\n",
                     SPR_BASE, static_cast<std::size_t>(SPR_HOST_BASE));

    const bool moddataVerbose = AOM_DBG_ON(DiagModdata);
    const std::size_t fnptrViolations = checkFnPtrCellInvariants(moddataVerbose);

    if (moddataVerbose) {
        auto rd = [](std::uint32_t a) {
            std::uint32_t v;
            std::memcpy(&v, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(a)), 4);
            return v;
        };
        std::fprintf(stderr,
                     "AOM_DIAG_MODDATA 0x400350D0 = %08X %08X %08X %08X"
                     " (expect IdentityQuaternion 0,0,0,3F800000)\n",
                     rd(cell::kernel::IdentityQuaternion), rd(cell::kernel::IdentityQuaternion + 0x4u),
                     rd(cell::kernel::IdentityQuaternion + 0x8u), rd(cell::kernel::IdentityQuaternion + 0xCu));
        std::fprintf(stderr,
                     "AOM_DIAG_MODDATA 0x40035170 = %08X %08X %08X %08X"
                     " (expect All1Vector 3F800000 x4)\n",
                     rd(cell::kernel::All1Vector), rd(cell::kernel::All1Vector + 0x4u),
                     rd(cell::kernel::All1Vector + 0x8u), rd(cell::kernel::All1Vector + 0xCu));
        std::fprintf(stderr,
                     "AOM_DIAG_MODDATA jump table 0x40232270 ="
                     " %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X\n",
                     rd(cell::gamecore::kiteStateJumpTable), rd(cell::gamecore::kiteStateJumpTable + 0x4u),
                     rd(cell::gamecore::kiteStateJumpTable + 0x8u), rd(cell::gamecore::kiteStateJumpTable + 0xCu),
                     rd(cell::gamecore::kiteStateJumpTable + 0x10u), rd(cell::gamecore::kiteStateJumpTable + 0x14u),
                     rd(cell::gamecore::kiteStateJumpTable + 0x18u), rd(cell::gamecore::kiteStateJumpTable + 0x1Cu),
                     rd(cell::gamecore::kiteStateJumpTable + 0x20u), rd(cell::gamecore::kiteStateJumpTable + 0x24u));
        std::fprintf(stderr,
                     "AOM_DIAG_MODDATA 0x4022CA18 = %08X (expect 402343A0, GAMECORE"
                     " .bss table ptr) ; 0x403200B0 = %08X (expect 4032C4C0)\n",
                     rd(cell::gamecore::gameFWorkTable), rd(cell::manager::lightColMan));
        std::fprintf(stderr,
                     "AOM_DIAG_MODDATA fnptr-cell guard: %zu unresolved-import cells"
                     " (expect 0 armed) + %zu .text-armed cells + %zu descriptor strings;"
                     " %zu violations (expect 0)\n",
                     placedModules().imports.size(), placedModules().textCells.size(),
                     sizeof(kModuleDataDescriptorStrings) / sizeof(kModuleDataDescriptorStrings[0]), fnptrViolations);
    }
    return true;
}

std::uintptr_t createPartition(std::size_t size, std::size_t align) {
    State& s = st();
    std::uintptr_t base = alignUp(s.arenaCursor, align);
    std::uintptr_t end = base + size;
    if (end > ARENA_BASE + ARENA_SIZE) {
        std::fprintf(stderr, "ps2mem: arena OOM creating partition size 0x%zx\n", size);
        return 0;
    }
    s.arenaCursor = end;
    s.partitions.push_back({base, end, base});
    return base;
}

void* mallocAlign(std::uintptr_t partition, std::size_t size, std::size_t align) {
    if (!align)
        align = 0x10;
    State& s = st();
    Partition* p = find(partition);
    if (!p) {  // raw arena alloc (no descriptor)
        std::uintptr_t a = alignUp(s.arenaCursor, align);
        if (a + size > ARENA_BASE + ARENA_SIZE)
            return nullptr;
        s.arenaCursor = a + size;
        return reinterpret_cast<void*>(a);
    }
    std::uintptr_t a = alignUp(p->cursor, align);
    if (a + size > p->end) {
        std::fprintf(stderr, "ps2mem: partition 0x%zx OOM (need 0x%zx)\n", (size_t)partition, size);
        return nullptr;
    }
    p->cursor = a + size;
    return reinterpret_cast<void*>(a);
}

void resetPartition(std::uintptr_t partition) {
    if (Partition* p = find(partition))
        p->cursor = p->base;
}

std::size_t rootRemaining() {
    return (ARENA_BASE + ARENA_SIZE) - st().arenaCursor;
}

void* writeRegion(std::uint32_t ps2addr, const void* bytes, std::size_t n) {
    std::uintptr_t a = static_cast<std::uintptr_t>(ps2addr);
    const bool inMainRam = inMainRamSpan(a, n);
    const bool inArena = a >= ARENA_BASE && a + n <= ARENA_BASE + ARENA_SIZE;
    const bool inModel = a >= MODEL_RES_BASE && a + n <= MODEL_RES_BASE + MODEL_RES_SIZE;
    if (!inMainRam && !inArena && !inModel) {
        std::fprintf(stderr, "ps2mem::writeRegion OOR addr=0x%08x n=0x%zx\n", ps2addr, n);
        return nullptr;
    }
    void* dst = reinterpret_cast<void*>(a);
    if (bytes && n)
        std::memcpy(dst, bytes, n);
    return dst;
}

std::uint32_t readRegion32(std::uint32_t ps2addr) {
    std::uintptr_t a = static_cast<std::uintptr_t>(ps2addr);
    const bool inMainRam = inMainRamSpan(a, 4);
    const bool inArena = a >= ARENA_BASE && a + 4 <= ARENA_BASE + ARENA_SIZE;
    const bool inModel = a >= MODEL_RES_BASE && a + 4 <= MODEL_RES_BASE + MODEL_RES_SIZE;
    if (!inMainRam && !inArena && !inModel)
        return 0;
    std::uint32_t v;
    std::memcpy(&v, reinterpret_cast<const void*>(a), 4);
    return v;
}

bool isMappedRegion(std::uintptr_t addr, std::size_t n) {
    if (n == 0)
        n = 1;
    const std::uintptr_t lo = addr;
    const std::uintptr_t hi = addr + n;  // half-open end
    if (hi < lo)
        return false;  // wrap/overflow guard
    for (std::size_t i = 0; i < kRegionCount; ++i) {
        const Region& r = kRegions[i];
        if ((!r.optional || st().mapped[i]) && lo >= r.base && hi <= r.base + r.size)
            return true;
    }
    return false;
}

void forEachUnresolvedImportCell(void (*bind)(std::uint32_t cell, const char* importName)) {
    for (const module_data::Cell& c : placedModules().imports)
        bind(c.addr, c.symbol.c_str() + c.symbol.find(' ') + 1);  // "<MODULE> <import>"
}

namespace {

constexpr std::size_t kHoldPage = 0x1000;

// Per region: for each page, its offset in `store`, or kZero for a page that was all zero.
struct HoldRegion {
    std::vector<std::uint32_t> at;
};
struct Hold {
    bool on = false;
    std::vector<Region> spans;  // the mapped regions and the heap link shadow
    std::vector<HoldRegion> regions;
    std::vector<std::uint8_t> store;
};
constexpr std::uint32_t kZero = 0xFFFFFFFFu;
Hold& hold() {
    static Hold h;
    return h;
}
const std::uint8_t* zeroPage() {
    static const std::vector<std::uint8_t> z(kHoldPage, 0);
    return z.data();
}

void reportRuns(const std::uint8_t* live, const std::uint8_t* kept, std::uintptr_t addr,
                void (*changed)(std::uintptr_t, std::size_t, void*), void* user) {
    std::size_t i = 0;
    while (i < kHoldPage) {
        if (live[i] == kept[i]) {
            ++i;
            continue;
        }
        std::size_t end = i + 1, same = 0;
        for (std::size_t j = end; j < kHoldPage && same < 16; ++j) {
            if (live[j] != kept[j]) {
                end = j + 1;
                same = 0;
            } else {
                ++same;
            }
        }
        changed(addr + i, end - i, user);
        i = end;
    }
}

}  // namespace

bool holdBegin() {
    Hold& h = hold();
    if (h.on || !st().reserved)
        return h.on;
    h.spans.clear();
    for (std::size_t i = 0; i < kRegionCount; ++i)
        if (st().mapped[i])
            h.spans.push_back(kRegions[i]);
    if (heapShadow != nullptr)
        h.spans.push_back({"heapshadow", reinterpret_cast<std::uintptr_t>(heapShadow), kHeapShadowSize});
    h.regions.assign(h.spans.size(), {});
    h.store.clear();
    std::size_t kept = 0;
    for (std::size_t r = 0; r < h.regions.size(); ++r) {
        const Region& reg = h.spans[r];
        HoldRegion& hr = h.regions[r];
        hr.at.assign(reg.size / kHoldPage, kZero);
        for (std::size_t pg = 0; pg < hr.at.size(); ++pg) {
            const std::uint8_t* const src = reinterpret_cast<const std::uint8_t*>(reg.base + pg * kHoldPage);
            if (std::memcmp(src, zeroPage(), kHoldPage) == 0)
                continue;
            hr.at[pg] = static_cast<std::uint32_t>(kept);
            ++kept;
        }
    }
    h.store.resize(kept * kHoldPage);
    for (std::size_t r = 0; r < h.regions.size(); ++r) {
        const Region& reg = h.spans[r];
        const HoldRegion& hr = h.regions[r];
        for (std::size_t pg = 0; pg < hr.at.size(); ++pg)
            if (hr.at[pg] != kZero)
                std::memcpy(&h.store[static_cast<std::size_t>(hr.at[pg]) * kHoldPage],
                            reinterpret_cast<const void*>(reg.base + pg * kHoldPage), kHoldPage);
#ifdef _WIN32
        ResetWriteWatch(reinterpret_cast<LPVOID>(reg.base), reg.size);
#endif
    }
    h.on = true;
    std::fprintf(
        stderr, "[mem-hold] on: %zu of %zu pages kept (%.1f MB)\n", kept,
        [&] {
            std::size_t n = 0;
            for (const HoldRegion& hr : h.regions)
                n += hr.at.size();
            return n;
        }(),
        static_cast<double>(h.store.size()) / (1024.0 * 1024.0));
    return true;
}

std::size_t holdRestore(void (*changed)(std::uintptr_t, std::size_t, void*), void* user) {
    Hold& h = hold();
    if (!h.on)
        return 0;
    std::size_t restored = 0;
    auto put = [&](const Region& reg, const HoldRegion& hr, std::size_t pg) {
        std::uint8_t* const live = reinterpret_cast<std::uint8_t*>(reg.base + pg * kHoldPage);
        const std::uint8_t* const kept =
            hr.at[pg] == kZero ? zeroPage() : &h.store[static_cast<std::size_t>(hr.at[pg]) * kHoldPage];
        if (std::memcmp(live, kept, kHoldPage) == 0)
            return;
        if (changed != nullptr)
            reportRuns(live, kept, reg.base + pg * kHoldPage, changed, user);
        std::memcpy(live, kept, kHoldPage);
        ++restored;
    };
    for (std::size_t r = 0; r < h.regions.size(); ++r) {
        const Region& reg = h.spans[r];
        const HoldRegion& hr = h.regions[r];
#ifdef _WIN32
        static std::vector<PVOID> s_dirty(65536);
        for (;;) {
            ULONG_PTR count = s_dirty.size();
            ULONG gran = 0;
            if (GetWriteWatch(WRITE_WATCH_FLAG_RESET, reinterpret_cast<PVOID>(reg.base), reg.size, s_dirty.data(),
                              &count, &gran) != 0) {
                for (std::size_t pg = 0; pg < hr.at.size(); ++pg)
                    put(reg, hr, pg);
                break;
            }
            for (ULONG_PTR i = 0; i < count; ++i)
                put(reg, hr, (reinterpret_cast<std::uintptr_t>(s_dirty[i]) - reg.base) / kHoldPage);
            if (count < s_dirty.size())
                break;
        }
        ResetWriteWatch(reinterpret_cast<LPVOID>(reg.base), reg.size);
#else
        for (std::size_t pg = 0; pg < hr.at.size(); ++pg)
            put(reg, hr, pg);
#endif
    }
    return restored;
}

void holdEnd() {
    Hold& h = hold();
    h.on = false;
    std::vector<Region>().swap(h.spans);
    std::vector<HoldRegion>().swap(h.regions);
    std::vector<std::uint8_t>().swap(h.store);
}

bool holding() {
    return hold().on;
}

}
}  // namespace kernel::ps2mem
