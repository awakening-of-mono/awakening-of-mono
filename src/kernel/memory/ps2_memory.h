#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#ifndef NDEBUG
#include <cstdio>
#include <cstdlib>
#include <type_traits>
#endif
#include "ios_malloc_cells.h"
#include "../../link/data_cells.h"

namespace kernel {
namespace module_data {
struct Image;
}
namespace ps2mem {

// Where the regions the binary does not fix sit. Desktop: PS2 memory at its own addresses, compile-time constants.
// Android: ART's spaces already hold parts of the first 2 GB, at places that depend on its collector and heap size, so
// reserve() takes the first of these layouts that is free. The third is for ART since December 2024 with the older
// collector: its heap starts at 32 MB, over the first, and at a heap size of 512 MB its JIT cache covers the second.
// The last three are for the userfaultfd collector, whose large-object space and JIT cache move with each device start.
// `rebase` moves the heap window, `arenaRebase` the arena and the model resources; both keep the low 28 bits, which lie
// below 0x08000000 for the window alone, so a masked address tells which of the two it needs.
// AOM_PS2MEM_MOVABLE_TEST: the Android layouts on a desktop, for tests.
struct HostLayout {
    std::uint32_t rebase;
    std::uint32_t arenaRebase;
    std::uint32_t sprHost;
    std::uint32_t lowShadow;
};
#if defined(__ANDROID__) || defined(AOM_PS2MEM_MOVABLE_TEST)
#define AOM_PS2MEM_BASE inline
inline constexpr bool kMovable = true;
inline constexpr HostLayout kHostLayouts[] = {{0u, 0u, 0x40400000u, 0x33FF0000u},
                                              {0x60000000u, 0x60000000u, 0x6E400000u, 0x6E800000u},
                                              {0x30000000u, 0x30000000u, 0x3E400000u, 0x3E800000u},
                                              {0x30000000u, 0x60000000u, 0x6E400000u, 0x6E800000u},
                                              {0x50000000u, 0x50000000u, 0x5E400000u, 0x5E800000u},
                                              {0x50000000u, 0x60000000u, 0x6E400000u, 0x6E800000u}};
#else
#define AOM_PS2MEM_BASE inline constexpr
inline constexpr bool kMovable = false;
inline constexpr HostLayout kHostLayouts[] = {{0u, 0u, 0x70000000u, 0x30000000u}};
#endif
AOM_PS2MEM_BASE std::uint32_t HOST_REBASE = kHostLayouts[0].rebase;
AOM_PS2MEM_BASE std::uint32_t ARENA_REBASE = kHostLayouts[0].arenaRebase;

inline constexpr std::uint32_t ARENA_DESKTOP_BASE = 0x38000000u;
inline constexpr std::uint32_t MODEL_RES_DESKTOP_BASE = 0x3C000000u;
inline constexpr std::uintptr_t rebasedHostRegion(std::uint32_t desktop, std::uint32_t rebase) {
    return rebase != 0 ? rebase + (desktop & 0x0FFFFFFFu) : desktop;
}
AOM_PS2MEM_BASE std::uintptr_t ARENA_BASE = rebasedHostRegion(ARENA_DESKTOP_BASE, kHostLayouts[0].arenaRebase);
inline constexpr std::size_t ARENA_SIZE = 0x04000000ULL;  // 64 MB (PS2 EE RAM is 32 MB; ample)

AOM_PS2MEM_BASE std::uintptr_t MODEL_RES_BASE = rebasedHostRegion(MODEL_RES_DESKTOP_BASE, kHostLayouts[0].arenaRebase);
inline constexpr std::size_t MODEL_RES_SIZE = 0x02400000ULL;  // 36 MB

// Host layout: the PS2's info area is 0x01D46F94 bytes; the host gives it everything from 4 MB up to infoAreaEnd().
// Every EE RAM address the binary fixes lies below LOW_RAM_END.
inline constexpr std::uint32_t LOW_RAM_END = 0x00400000u;
AOM_PS2MEM_BASE std::uint32_t INFO_AREA_BASE = kHostLayouts[0].rebase + LOW_RAM_END;
AOM_PS2MEM_BASE std::uint32_t HEAP_WINDOW_BASE = kHostLayouts[0].rebase + LOW_RAM_END;
// Host layout: reserve() maps EE RAM up to MAIN_RAM_LIMIT and
// the heap link shadow (heap_link.h, a byte per PS2 word below the limit) when it can; mainRamEnd says how far EE RAM
// reached, MAIN_RAM_CAPPED_END when either could not be mapped (rebased, the shadow is required). The game's
// `& 0x0FFFFFFF` forms and the UCAB alias `| 0x30000000` stay unambiguous only below HOST_REBASE + 0x08000000.
AOM_PS2MEM_BASE std::uint32_t MAIN_RAM_LIMIT = kHostLayouts[0].rebase + 0x08000000u;
AOM_PS2MEM_BASE std::uint32_t HEAP_WINDOW_END = kHostLayouts[0].rebase + 0x08000000u;
AOM_PS2MEM_BASE std::uint32_t MAIN_RAM_CAPPED_END = kHostLayouts[0].rebase + 0x04000000u;
inline std::uint32_t mainRamEnd = kHostLayouts[0].rebase + 0x04000000u;
// The info area's end: MAIN_RAM_LIMIT, or where it ended before the window grew when reserve() capped it.
inline std::uint32_t infoAreaEnd() {
    return mainRamEnd == MAIN_RAM_LIMIT ? MAIN_RAM_LIMIT : MAIN_RAM_CAPPED_END - 16u;
}
inline std::uint8_t* heapShadow = nullptr;
static_assert(::kernel::rootPtn >= 0x00010000u && ::kernel::mallocStartAdrs + 4u <= LOW_RAM_END,
              "rootPtn and mallocStartAdrs sit in EE RAM under the info area");
inline bool inHeapWindow(std::uint32_t a) {
    return a >= HEAP_WINDOW_BASE && a < mainRamEnd;
}

inline bool inRootArena(std::uint32_t a) {
    return a >= ARENA_BASE && a < ARENA_BASE + ARENA_SIZE;
}
inline bool inModelRes(std::uint32_t a) {
    return a >= MODEL_RES_BASE && a < MODEL_RES_BASE + MODEL_RES_SIZE;
}
inline bool isEeResident(std::uint32_t a) {
    return (a >= 0x00010000u && a < (HOST_REBASE != 0 ? LOW_RAM_END : 0x02000000u)) || inHeapWindow(a) ||
           inRootArena(a);
}
inline bool isRegionReachable(std::uint32_t a) {
    if (HOST_REBASE != 0)
        return (a >= 0x00010000u && a < LOW_RAM_END) || inHeapWindow(a) || inRootArena(a) || inModelRes(a);
    else
        return (a >= 0x00010000u && a < mainRamEnd) || inRootArena(a) || inModelRes(a);
}
// No region ends above it.
inline constexpr std::uint32_t HOST_REGIONS_END = kMovable ? 0x70000000u : 0x50000000u;

// The `& 0x0FFFFFFF` form of a region address, as the game stores it in a DMA tag or beside flag bits, and back.
// Identity when not rebased; an address outside the moved regions passes through.
inline std::uint32_t toMasked(std::uint32_t a) {
    if (HOST_REBASE != 0) {
        if (a >= HOST_REBASE && a < HOST_REBASE + 0x08000000u)
            return a - HOST_REBASE;
        return a >= ARENA_REBASE + 0x08000000u && a < ARENA_REBASE + 0x10000000u ? a - ARENA_REBASE : a;
    } else {
        return a;
    }
}
inline std::uint32_t fromMasked(std::uint32_t a) {
    if (HOST_REBASE != 0) {
        if (a < LOW_RAM_END || a >= 0x10000000u)
            return a;
        return a + (a < 0x08000000u ? HOST_REBASE : ARENA_REBASE);
    } else {
        return a;
    }
}

// A host choice.
AOM_PS2MEM_BASE std::uintptr_t LOWRAM_SHADOW_BASE = kHostLayouts[0].lowShadow;
inline constexpr std::size_t LOWRAM_SHADOW_SIZE = 0x00010000ULL;  // 64 KB

// The EE scratchpad [0x70000000, 0x70004000). A host choice on Android: an app process inherits ART's boot image from
// zygote at 0x70000000 + a delta drawn per boot in [-16 MB, +16 MB], which covers the scratchpad on about half the boots.
// There ps2ptr maps the PS2 range onto the layout's own.
inline constexpr std::uint32_t SPR_BASE = 0x70000000u;
inline constexpr std::size_t SPR_SIZE = 0x00004000u;
AOM_PS2MEM_BASE std::uintptr_t SPR_HOST_BASE = kHostLayouts[0].sprHost;

inline constexpr bool hostLayoutIsSound(const HostLayout& l) {
    const std::uintptr_t window = l.rebase + 0x08000000u;
    const std::uintptr_t arena = rebasedHostRegion(ARENA_DESKTOP_BASE, l.arenaRebase);
    const std::uintptr_t models = rebasedHostRegion(MODEL_RES_DESKTOP_BASE, l.arenaRebase);
    const std::uintptr_t modelsEnd = models + MODEL_RES_SIZE;
    const std::uintptr_t shadowEnd = l.lowShadow + LOWRAM_SHADOW_SIZE;
    return (l.rebase & 0x0FFFFFFFu) == 0 && (l.arenaRebase & 0x0FFFFFFFu) == 0 &&
           (l.rebase == 0) == (l.arenaRebase == 0) && window <= arena && arena + ARENA_SIZE <= models &&
           l.lowShadow % LOWRAM_SHADOW_SIZE == 0 && l.sprHost % SPR_SIZE == 0 &&
           (shadowEnd <= arena || l.lowShadow >= modelsEnd) && l.sprHost >= modelsEnd && shadowEnd <= 0x80000000u &&
           l.sprHost + SPR_SIZE <= 0x80000000u;
}
inline constexpr bool hostLayoutsAreSound() {
    for (const HostLayout& l : kHostLayouts)
        if (!hostLayoutIsSound(l))
            return false;
    return true;
}
static_assert(hostLayoutsAreSound(), "host regions overlap, or end above 2 GB where an int32 cell cannot hold them");

#if defined(__ANDROID__) || defined(AOM_PS2MEM_MOVABLE_TEST)
inline void setHostLayout(const HostLayout& l) {
    HOST_REBASE = l.rebase;
    ARENA_REBASE = l.arenaRebase;
    ARENA_BASE = rebasedHostRegion(ARENA_DESKTOP_BASE, l.arenaRebase);
    MODEL_RES_BASE = rebasedHostRegion(MODEL_RES_DESKTOP_BASE, l.arenaRebase);
    INFO_AREA_BASE = HEAP_WINDOW_BASE = l.rebase + LOW_RAM_END;
    MAIN_RAM_LIMIT = HEAP_WINDOW_END = l.rebase + 0x08000000u;
    MAIN_RAM_CAPPED_END = mainRamEnd = l.rebase + 0x04000000u;
    LOWRAM_SHADOW_BASE = l.lowShadow;
    SPR_HOST_BASE = l.sprHost;
}
#endif

inline int32_t ps2low(std::uint32_t ps2addr) {
    return static_cast<int32_t>(LOWRAM_SHADOW_BASE + ps2addr);
}
template <class T> inline T* ps2lowp(std::uint32_t ps2addr) {
    return reinterpret_cast<T*>(LOWRAM_SHADOW_BASE + ps2addr);
}

#ifndef NDEBUG
// A struct mapped whole: base in the shadow, end past it. Only here does ps2ptr<S>(base)->f read a
// different byte than the per-field ps2ptr<F>(base + off) it replaced (the shadow is not contiguous
// with RAM at 0x10000). Debug builds only; Release compiles none of this.
template <class T> inline void ps2ptrCheckStraddle(std::uintptr_t base) {
    if constexpr (std::is_class_v<T>) {
        if (base < LOWRAM_SHADOW_SIZE && base + sizeof(T) > LOWRAM_SHADOW_SIZE) {
            std::fprintf(stderr, "[ps2ptr] struct of 0x%zx bytes at 0x%08zx straddles the low-RAM shadow end\n",
                         sizeof(T), static_cast<std::size_t>(base));
            std::abort();
        }
    }
}
#endif

// PS2 address -> host pointer: [0,0x10000) through the shadow, the scratchpad to SPR_HOST_BASE, everything else 1:1.
template <class T> inline T* ps2ptr(std::uint32_t ps2addr) {
#ifndef NDEBUG
    ps2ptrCheckStraddle<T>(ps2addr);
#endif
    if constexpr (kMovable) {
        if (ps2addr - SPR_BASE < SPR_SIZE)
            return reinterpret_cast<T*>(SPR_HOST_BASE + (ps2addr - SPR_BASE));
    }
    return ps2addr < LOWRAM_SHADOW_SIZE ? ps2lowp<T>(ps2addr)
                                        : reinterpret_cast<T*>(static_cast<std::uintptr_t>(ps2addr));
}
template <class T> inline T* ps2ptr(std::uintptr_t addr) {
#ifndef NDEBUG
    ps2ptrCheckStraddle<T>(addr);
#endif
    if constexpr (kMovable) {
        if (addr - SPR_BASE < SPR_SIZE)
            return reinterpret_cast<T*>(SPR_HOST_BASE + (addr - SPR_BASE));
    }
    return addr < LOWRAM_SHADOW_SIZE ? ps2lowp<T>(static_cast<std::uint32_t>(addr)) : reinterpret_cast<T*>(addr);
}
template <class T> T* ps2ptr(std::int32_t) = delete;  // cast to uint32_t first
template <class T> T* ps2ptr(std::int64_t) = delete;

bool reserve();

// Android, after a reserve() that failed: whether a restart of the device leads to the same, and what a report needs
// (heap settings, collector, versions, the ranges in the way; nothing about the player).
struct HostRefusal {
    bool sameAtEveryStart = false;
    std::string facts;
};
const HostRefusal& reserveRefusal();

// The modules' .data/.rodata (module_data_backend.h) into the globals window, once, after reserve() and before anything
// reads or writes a module cell. False: not reserved, or an image that does not fit.
bool placeModuleData(module_data::Image&& image);

// EE iosCreatePartition(parent,size): carve from the root arena; returns the
// partition base as a low-4GB handle (fits a 32-bit slot, usable as a pointer).
std::uintptr_t createPartition(std::size_t size, std::size_t align = 0x40);

// EE _SCRMallocAlign(partition,size,align): aligned bump within a partition.
void* mallocAlign(std::uintptr_t partition, std::size_t size, std::size_t align);

// Reset a partition's bump cursor (EE stage-unload reuse).
void resetPartition(std::uintptr_t partition);

// Remaining bytes in the root arena (for iosGetMallocRootPtnRemainSize).
std::size_t rootRemaining();

void* writeRegion(std::uint32_t ps2addr, const void* bytes, std::size_t n);

// readRegion32(ps2addr): read a 32-bit word back from the arena at a literal PS2
// address (returns 0 outside the main-RAM window, the root-heap arena and MODEL_RES).
std::uint32_t readRegion32(std::uint32_t ps2addr);

bool isMappedRegion(std::uintptr_t addr, std::size_t n);
inline bool isMapped(std::uintptr_t addr, std::size_t n = 4) {
    // Main RAM, mapped on every platform; n == 0 wraps and takes the search.
    if (addr >= INFO_AREA_BASE && addr < MAIN_RAM_CAPPED_END && n - 1 < MAIN_RAM_CAPPED_END - addr)
        return true;
    return isMappedRegion(addr, n);
}

// The placed module-image cells left zero for a cross-module import (module_data_backend.h's
// Image::imports): calls bind(cell, importName) for each.
void forEachUnresolvedImportCell(void (*bind)(std::uint32_t cell, const char* importName));

// The memory hold (photo mode's draw-only pass): every
// region as it stood at holdBegin(); holdRestore() puts back each page written since and returns how many it put
// back. With `changed`, each run of bytes that differs is reported first (a gap of under 16 bytes joins two runs).
bool holdBegin();
std::size_t holdRestore(void (*changed)(std::uintptr_t addr, std::size_t n, void* user) = nullptr,
                        void* user = nullptr);
void holdEnd();
bool holding();

}
}  // namespace kernel::ps2mem

#include "ps2_field_backend.h"
