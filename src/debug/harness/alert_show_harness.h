#pragma once
// AOM_SHOW_LAYER=<tick>:<LAYER>[,...]: from that pad tick, the menu holding a layer of that name shows it and selects
// it, as the game's own state machines do with SpriteMenuSetDispFlag and SpriteMenuSetLayer, and every earlier layer
// named here is hidden. For the capture routes of alerts no host path reaches (card failures: the host card always
// answers). The game's state machine does not know, so a frame from this shows the layer's drawing only, with the
// save's size in its size part.
#include <SDL.h>

#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace manager {
extern "C" void SpriteMenuSetDispFlag(uintptr_t mgr, uintptr_t layer, int enable);  // sprite_menu.h, extern "C"
extern "C" void SpriteMenuSetLayer(uintptr_t mgr, uintptr_t newLayer);              // sprite_menu.h, extern "C"
extern int32_t& mcMainNeedCluster;                                                  // link/link_globals.cpp
}  // namespace manager

namespace aom::dbg {

inline void alertShowTick(std::uint32_t obj) {
#if AOM_DEBUG_TOOLS
    struct Step {
        long tick;
        std::string layer;
        bool done;
    };
    static std::vector<Step> steps = [] {
        std::vector<Step> v;
        const char* e = std::getenv("AOM_SHOW_LAYER");
        for (std::string s = e != nullptr ? e : ""; !s.empty();) {
            const std::size_t comma = s.find(',');
            const std::string one = s.substr(0, comma);
            s = comma == std::string::npos ? std::string() : s.substr(comma + 1);
            const std::size_t colon = one.find(':');
            if (colon != std::string::npos)
                v.push_back({std::atol(one.c_str()), one.substr(colon + 1), false});
        }
        return v;
    }();
    if (steps.empty())
        return;
    namespace pm = ::kernel::ps2mem;
    const std::uint32_t cls = obj + 0x90u;
    const auto layerNo = [&](const std::string& name) {
        const std::uint32_t hash = ::kernel::MakeStrHashValue(name.c_str());
        for (std::uint32_t i = 0;
             i < static_cast<std::uint32_t>(pm::ps2ptr<::manager::SpriteMenuClass>(cls)->layerCount); ++i) {
            const std::uint32_t layer = *pm::ps2ptr<std::uint32_t>(cls) + i * 68u;
            if (pm::ps2ptr<::manager::SpriteMenuLayerDef>(*pm::ps2ptr<std::uint32_t>(layer))->hash == hash)
                return static_cast<std::int32_t>(i);
        }
        return -1;
    };
    const long tick = static_cast<long>(::kernel::pad_backend_detail::tickCount());
    // bootmccheck shows a layer from its state word each frame and undoes any display flag, so its alert takes the state
    // that shows the layer. Needs AOM_MC_NO_CARD (mc_backend.h): with a card the menu ends before the first tick.
    if (obj == mcBootCheckSelf() && mcBootChkActive() != 0) {
        for (Step& s : steps) {
            const int state = s.layer == "MEMOCA_NOTHING"           ? 2
                              : s.layer == "MEMOCA_NOT_ENOUGH"      ? 3
                              : s.layer == "MEMOCA_NOT_ENOUGH1AND2" ? 3
                              : s.layer == "MEMOCA_LOAD_ALERT"      ? 4
                              : s.layer == "MEMOCA_ERROR"           ? 5
                                                                    : 0;
            if (state == 0 || tick < s.tick)
                continue;
            reinterpret_cast<std::int32_t&>(mcBootCheckState()) = state;
            mcBootFullMask() = s.layer == "MEMOCA_NOT_ENOUGH1AND2" ? 3 : state == 3 ? 1 : 0;
            if (!s.done)
                SDL_Log("[alert-show] tick %ld: boot state %d, layer %s", tick, state, s.layer.c_str());
            s.done = true;
        }
        return;
    }
    for (std::size_t k = 0; k < steps.size(); ++k) {
        if (steps[k].done || tick < steps[k].tick)
            continue;
        const std::int32_t n = layerNo(steps[k].layer);
        if (n < 0)
            continue;
        steps[k].done = true;
        for (std::size_t j = 0; j < k; ++j) {
            const std::int32_t before = layerNo(steps[j].layer);
            if (before >= 0)
                ::manager::SpriteMenuSetDispFlag(obj, static_cast<uintptr_t>(before), 0);
        }
        // The size a save needs, which the game's state machines give such a layer before showing it
        // (SpriteMenuSetPartsDefValueByHashStr with mcMainNeedCluster).
        const std::uint32_t layer = *pm::ps2ptr<std::uint32_t>(cls) + static_cast<std::uint32_t>(n) * 68u;
        const std::uint32_t sizeHash[2] = {::kernel::MakeStrHashValue("SAVE_BOOT_FILESIZE"),
                                           ::kernel::MakeStrHashValue("BOOT_FILESIZE")};
        for (std::uint32_t j = 0;
             j < ((pm::ps2ptr<::manager::SpriteMenuLayer>(layer)->state >> ::manager::kSpriteLayerPartCountShift) &
                  ::manager::kSpriteLayerPartCountMask);
             ++j) {
            const std::uint32_t rec =
                *pm::ps2ptr<std::uint32_t>(pm::ps2ptr<::manager::SpriteMenuLayer>(layer)->parts.addr + j * 28u);
            const std::uint32_t h = pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec)->hash;
            if (h == sizeHash[0] || h == sizeHash[1])
                pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec)->value =
                    static_cast<std::uint32_t>(::manager::mcMainNeedCluster);
        }
        ::manager::SpriteMenuSetDispFlag(obj, static_cast<uintptr_t>(n), 1);
        ::manager::SpriteMenuSetLayer(obj, static_cast<uintptr_t>(n));
        SDL_Log("[alert-show] tick %ld: layer %s (%d) of obj 0x%08x", tick, steps[k].layer.c_str(), n,
                static_cast<unsigned>(obj));
    }
#else
    (void)obj;
#endif
}

}  // namespace aom::dbg
