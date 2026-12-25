#pragma once
// Mods: a mod asset group's stage segment is released at its last unload, as a disc stage's is. The servicer's unload
// (sheetCollectCategoryModules) takes the modules to release from the segment's row of the stage table, reached by
// the row's reference fields; the rows the host appends for mod groups (modgroups::growStageData) are zero, so the
// unload released nothing and a mod group's modules stayed in the root partition for good (the Fox's group: 0.28 MB
// after its fight, and none of it back when the segment loaded again). A host hook on sheetFileLoadSegmentIndex
// keeps, for a mod group's segment, the load list the load built (the stage texture load keeps its own the same way,
// sheetFsSetStageTexSegTexSegDef), and a host hook on sheetCollectCategoryModules lists those for that segment's
// unload, as the collect lists a disc row's modules.
#if AOM_MOD_HOOKS
#include <cstdint>
#include <cstdio>
#include <map>
#include <mutex>
#include <vector>

#include "../memory/ps2_memory.h"
#include "../platform/mod_hook_lua_backend.h"
#include "nico_overlay_backend.h"

namespace kernel {
namespace modgroupunload {

struct State {
    std::map<int, std::vector<std::uint32_t>> loaded;  // by segment: the load list its load built, head first
    bool hooked = false;
};
inline State& state() {
    static State s;
    return s;
}

inline bool modSegment(int segment) {
    NicoOverlay& o = nicoOverlay();
    std::lock_guard<std::recursive_mutex> lock(o.mu);
    for (const NicoOverlay::ModGroup& g : o.modGroups)
        if (g.segment == segment && !g.tex)
            return true;
    return false;
}

inline std::uint32_t& word(std::uint32_t a) {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(a);
}

// After the resolve of a mod group's load: sheetMgrResolve skips an entry with no name hash, and sheetFileLoadStream's
// last pass still takes its target word for a sheet and bumps the count of the module at its +0x14. The disc's modules
// hold 0 there; tools/pack_nico_group.py's rename_def wrote a new name over it in Dormin-derived defs ("FOX" read as
// 0x00584F46). Such a word is cleared unless it is a sheet whose owner module points back at it.
inline bool clearNamelessTargets(platform::modhook::Frame&) {
    for (std::uint32_t o = static_cast<std::uint32_t>(::segInitListHead()), n = 0; o != 0 && n < 4096;
         o = word(o + 0x50u), ++n) {
        const std::uint32_t desc = word(o + 0x38u);
        if (!::kernel::ps2mem::isMapped(desc, 0x28))
            continue;
        const std::uint32_t count = word(desc + 0x18u), entries = word(desc + 0x1Cu);
        for (std::uint32_t k = 0; k < count && k < 4096; ++k) {
            const std::uint32_t e = entries + 12u * k;
            if (!::kernel::ps2mem::isMapped(e, 12))
                break;
            const std::uint32_t t = word(e);
            if (t == 0 || word(e + 4u) != 0)
                continue;
            const std::uint32_t owner = (t & 3u) == 0 && ::kernel::ps2mem::isMapped(t, 0x28) ? word(t + 0x14u) : 0u;
            if (owner != 0 && ::kernel::ps2mem::isMapped(owner, 0x48) && word(owner + 0x38u) == t)
                continue;
            const std::uint32_t nameA = word(desc);
            std::fprintf(
                stderr, "[mod-groups] module %s: entry %u has no name but a target word 0x%08X, not a sheet: cleared\n",
                ::kernel::ps2mem::isMapped(nameA, 1) ? ::kernel::ps2mem::ps2ptr<const char>(nameA) : "?", k, t);
            word(e) = 0;
        }
    }
    return false;
}

inline bool hookLoad(platform::modhook::Frame& f) {
    using platform::modhook::load;
    const int segment = static_cast<int>(f.args[1].i);
    if (!modSegment(segment))
        return false;
    platform::modHooksSetHostAfter("sheetMgrResolve", &clearNamelessTargets);
    platform::modhook::g_consume[::aom_mod_id::sheetFileLoadSegmentIndex] = 1;
    ::manager::sheetFileLoadSegmentIndex(load<std::uint8_t*>(f.args[0]), segment,
                                         static_cast<std::int32_t>(f.args[2].i),
                                         static_cast<std::int32_t>(f.args[3].i));
    std::vector<std::uint32_t>& list = state().loaded[segment];
    list.clear();
    for (std::uint32_t o = ::segLoadListHead(); o != 0 && list.size() < 4096; o = word(o + 0x4Cu))
        list.push_back(o);
    std::fprintf(stderr, "[mod-groups] segment %d loaded: %zu objects to release at its unload\n", segment,
                 list.size());
    platform::modHooksSetHostAfter("sheetMgrResolve", nullptr);
    return true;
}

// The collect's own lists for a row, from the kept load list: each object not marked resident (+0x44 bit 19) goes on
// the load list (+0x4C) and the init list (+0x50), as sheetCollectCategoryModules and its import walk put them.
inline bool hookCollect(platform::modhook::Frame& f) {
    const int segment = static_cast<int>(f.args[1].i);
    auto it = state().loaded.find(segment);
    if (it == state().loaded.end())
        return false;
    ::segLoadListHead() = 0;
    ::segLoadListTail() = 0;
    ::segInitListHead() = 0;
    ::segInitListTail() = 0;
    int n = 0;
    for (auto o = it->second.rbegin(); o != it->second.rend(); ++o) {
        if (((word(*o + 0x44u) >> 19) & 1u) != 0)
            continue;
        word(*o + 0x4Cu) = ::segLoadListHead();
        ::segLoadListHead() = *o;
        ++n;
    }
    for (std::uint32_t o = ::segLoadListHead(); o != 0; o = word(o + 0x4Cu)) {
        word(o + 0x50u) = 0;
        if (::segInitListHead() == 0)
            ::segInitListHead() = o;
        else
            word(static_cast<std::uint32_t>(::segInitListTail()) + 0x50u) = o;
        ::segInitListTail() = static_cast<std::int32_t>(o);
    }
    std::fprintf(stderr, "[mod-groups] segment %d unloaded: %d objects released\n", segment, n);
    state().loaded.erase(it);
    return true;
}

// After NicoOverlay::configure: hooks the segment loads and unloads when a mod adds a group.
inline void start() {
    if (state().hooked)
        return;
    bool any = false;
    {
        NicoOverlay& o = nicoOverlay();
        std::lock_guard<std::recursive_mutex> lock(o.mu);
        for (const NicoOverlay::ModGroup& g : o.modGroups)
            any = any || (g.segment >= 0 && !g.tex);
    }
    if (!any)
        return;
    state().hooked = platform::modHooksSetHost("sheetFileLoadSegmentIndex", &hookLoad) &&
                     platform::modHooksSetHost("sheetCollectCategoryModules", &hookCollect);
    if (!state().hooked)
        std::fprintf(stderr, "[mod-groups] FAILED: the segment load or unload is not hookable in this exe\n");
    std::fflush(stderr);
}

}  // namespace modgroupunload
}  // namespace kernel
#endif
