#pragma once
// Mods: a replace_groups / replace_tex_groups replacement larger than the
// disc's group, checked against the game's memory each time it loads. A stage segment's group has no buffer of its
// own: sheetFileLoadStream takes each module image from the partition the load names (the servicer passes rootPtn)
// with iosMallocAlign, and the entry callbacks place each payload record, so what bounds a group is the root
// partition's free space when it loads; a group that does not fit stops the game in iosMallocAlign's "memory over"
// recover point. Before such a load, a host hook on sheetFsLoadSegmentIndex places the replacement's module images
// and payload records first-fit in the root partition's free blocks; when one has no room the load reads the disc's
// own group instead (NicoOverlay::Slot::fallback), and the mod's Assets section says so. A
// replacement no larger than the disc's group is never checked.
#if AOM_MOD_HOOKS
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../memory/heap_link.h"
#include "../memory/malloc_alloc_struct.h"
#include "../memory/ps2_memory.h"
#include "../platform/mod_hook_lua_backend.h"
#include "../platform/mod_lua_backend.h"
#include "mod_groups_backend.h"
#include "nico_overlay_backend.h"

extern "C" int32_t sheetFsLanguageCode;

namespace kernel {
namespace modgroupfit {

struct Need {
    std::vector<std::uint32_t> blocks;  // bytes each allocation takes, its descriptor and alignment included
    std::uint64_t total = 0;
    bool decoded = false;
};
struct Fit {
    std::map<const void*, Need> needs;   // by the slot's blob
    std::map<const void*, int> refused;  // loads that read the disc's group, by the slot's blob
    std::map<const void*, bool> told;    // the last verdict logged, by the slot's blob
    bool hooked = false;
};
inline Fit& fit() {
    static Fit f;
    return f;
}

inline std::uint32_t blockBytes(std::size_t n) {
    return static_cast<std::uint32_t>(((n + 15u) & ~std::size_t{15u}) + sizeof(MallocAlloc) + 16u);
}

// Every module image and payload record of a packed group, as sheetFileLoadStream reads them.
inline const Need& needOf(const std::vector<std::uint8_t>& blob) {
    Need& n = fit().needs[&blob];
    if (n.decoded)
        return n;
    n.decoded = true;
    std::vector<modgroups::Entry> ents;
    if (!modgroups::decodeGroup(blob, ents)) {
        n.blocks.push_back(blockBytes(blob.size()));
    } else {
        for (const modgroups::Entry& e : ents) {
            n.blocks.push_back(blockBytes(e.xff.size()));
            for (const modgroups::Sub& s : e.subs)
                n.blocks.push_back(blockBytes(s.data.size()));
        }
    }
    for (std::uint32_t b : n.blocks)
        n.total += b;
    return n;
}

// The root partition's free blocks, in address order (the walk the heap's own debug dump makes).
inline std::vector<std::uint32_t> freeBlocks(std::uint32_t ptn) {
    using ::kernel::ps2mem::ps2ptr;
    std::vector<std::uint32_t> out;
    std::uint32_t block = ::kernel::heaplink::lnkAddr(ps2ptr<const MallocPtn>(ptn)->firstBlock), prev = 0;
    for (int guard = 0; block != 0 && block > prev && guard < 400000; ++guard) {
        const MallocAlloc* const a = ps2ptr<const MallocAlloc>(block);
        if (((a->prevAllocAndFlags >> 24) & 1u) == 0)
            out.push_back(::kernel::heaplink::lnkAddr(a->size));
        prev = block;
        block = ::kernel::heaplink::lnkAddr(a->nextAlloc);
    }
    return out;
}

// Places each block first-fit; the first one with no room, or -1 when all fit.
inline int place(const Need& n, std::vector<std::uint32_t> room) {
    for (std::size_t i = 0; i < n.blocks.size(); ++i) {
        bool put = false;
        for (std::uint32_t& r : room)
            if (r >= n.blocks[i]) {
                r -= n.blocks[i];
                put = true;
                break;
            }
        if (!put)
            return static_cast<int>(i);
    }
    return -1;
}

inline bool hookLoad(platform::modhook::Frame& f) {
    const char* name =
        reinterpret_cast<const char*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(f.args[0].i)));
    if (name == nullptr || std::strcmp(name, "stage") != 0)
        return false;
    NicoOverlay& o = nicoOverlay();
    std::lock_guard<std::recursive_mutex> lock(o.mu);
    NicoOverlay::Slot* s = o.modReplacementForSegment(static_cast<int>(f.args[2].i), ::sheetFsLanguageCode);
    if (s == nullptr || !s->mem)
        return false;
    s->fallback = false;
    if (s->blobSize <= s->discPair[1])
        return false;
    const Need& n = needOf(*s->mem);
    const std::vector<std::uint32_t> room = freeBlocks(static_cast<std::uint32_t>(::kernel::rootPtn));
    std::uint64_t freeTotal = 0;
    std::uint32_t largest = 0;
    for (std::uint32_t r : room) {
        freeTotal += r;
        largest = r > largest ? r : largest;
    }
    const int miss = place(n, room);
    const bool fits = miss < 0;
    s->fallback = !fits;
    Fit& ft = fit();
    const auto told = ft.told.find(s->mem.get());
    const bool changed = told == ft.told.end() || told->second != fits;
    ft.told[s->mem.get()] = fits;
    char line[320];
    if (fits) {
        std::snprintf(line, sizeof line,
                      "%s: the replacement (%llu bytes, the disc's %u) fits the game's memory at segment %lld: needs "
                      "%llu bytes in %zu blocks, %llu free, largest %u",
                      s->label().c_str(), static_cast<unsigned long long>(s->blobSize), s->discPair[1],
                      static_cast<long long>(f.args[2].i), static_cast<unsigned long long>(n.total), n.blocks.size(),
                      static_cast<unsigned long long>(freeTotal), largest);
    } else {
        ++ft.refused[s->mem.get()];
        std::snprintf(line, sizeof line,
                      "%s: the replacement (%llu bytes, the disc's %u) does not fit the game's memory when it loads "
                      "(block %d of %zu needs %u bytes; %llu free, largest %u): the disc's group is used",
                      s->label().c_str(), static_cast<unsigned long long>(s->blobSize), s->discPair[1], miss + 1,
                      n.blocks.size(), n.blocks[static_cast<std::size_t>(miss)],
                      static_cast<unsigned long long>(freeTotal), largest);
    }
    std::fprintf(stderr, "[mod-groups] %s %s\n", s->mod.c_str(), line);
    std::fflush(stderr);
    if (changed && !fits)
        platform::modsNoteAssetProblem(s->mod, line);
    return false;
}

// After NicoOverlay::configure: hooks the segment loads when a replacement in force is larger than the disc's group.
inline void start() {
    NicoOverlay& o = nicoOverlay();
    bool larger = false;
    {
        std::lock_guard<std::recursive_mutex> lock(o.mu);
        for (const NicoOverlay::Slot& s : o.slots)
            if (s.modReplacement && s.blobSize > s.discPair[1]) {
                larger = true;
                std::fprintf(stderr,
                             "[mod-groups] %s %s: %llu bytes, larger than the disc's %u: checked against the game's "
                             "memory each time it loads\n",
                             s.mod.c_str(), s.label().c_str(), static_cast<unsigned long long>(s.blobSize),
                             s.discPair[1]);
            }
    }
    if (larger && !fit().hooked) {
        fit().hooked = platform::modHooksSetHost("sheetFsLoadSegmentIndex", &hookLoad);
        if (!fit().hooked)
            std::fprintf(stderr, "[mod-groups] FAILED: sheetFsLoadSegmentIndex is not hookable in this exe\n");
    }
    std::fflush(stderr);
}

}  // namespace modgroupfit
}  // namespace kernel
#endif
