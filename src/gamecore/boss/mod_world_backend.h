#pragma once
// Mods: the sword's light and the map screen, the game side of the Lua `world`
// and `map` tables. Included at the end of mod_colossus_backend.h, whose helpers it uses; the
// Lua side is in kernel/platform/mod_colossus_lua_backend.cpp. No ported body changes.
//
// The field light (sword_start's armA, computeDirectionDotProducts) aims at the active story row's cloud position
// (bossStatGetActiveBoss -> bossStatGetBossCloudPos) and answers the aim itself: the beam closes and the pad shakes
// when the angle term falls below 0.01, which it leaves in swordLastAimDist. A mod's target is served inside that one
// call: the active-boss question answers a row (the real one, or a stand-in when the story has none) and the cloud
// position answers the target; every other reader of either sees the game's own.
//
// The map's markers are drawn after updateMinimapCollectionUI's own, with its textures (boss_icon_set,
// save_tower_icon, gex_icon, map_cursor) and its projection (renderSavePointMarkers': getPosOnMap and the work's
// scale and zoom), on its layer and fade; a label is the host menus' font text under the icon.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "../../manager/sprite/menu_widgets_backend.h"

namespace gamecore {
namespace mod_colossus {

struct WorldMarker {
    std::string owner, id, label;
    int kind = 0;  // kMarkerKinds
    int icon = 1;  // boss_icon_set cell, 1..16
    float pos[3] = {0, 0, 0};
    int handle = 0;  // a colossus it follows, 0 for none
    std::uint32_t rgb = 0xFFFFFF;
    float scale = 1.0f;
    bool pulse = false;
    std::int32_t drawn = 0;  // frames the map drew it
};
inline constexpr const char* kMarkerKinds[] = {"colossus", "shrine", "lizard", "cursor"};

struct World {
    // The sword's target: owner "" none.
    std::string targetOwner;
    int targetHandle = 0;
    float target[3] = {0, 0, 0};
    float targetUp = 0.0f;  // above a colossus's root
    bool inLight = false;   // inside a computeDirectionDotProducts the target serves
    std::int32_t lightCalls = 0, lightAimed = 0, standIns = 0;
    float lastAim = 1.0f;
    float lastFrom[3] = {0, 0, 0};  // the sword point the light last started from
    std::vector<WorldMarker> markers;
    std::int32_t mapFrames = 0;   // map frames drawn with mod markers
    std::int32_t mapLogged = -1;  // the frame count the last list was logged at
    bool hooks = false;
};
inline World& world() {
    static World w;
    return w;
}

inline bool worldTargetPos(float out[3]) {
    World& w = world();
    if (w.targetOwner.empty())
        return false;
    if (w.targetHandle == 0) {
        out[0] = w.target[0];
        out[1] = w.target[1];
        out[2] = w.target[2];
        return true;
    }
    const Slot* const s = slotOf(w.targetHandle);
    if (s == nullptr || s->obj == 0 || !posOf(s->obj, out))
        return false;
    out[1] += w.targetUp;
    return true;
}

inline bool worldMarkerPos(const WorldMarker& m, float out[3]) {
    if (m.handle == 0) {
        out[0] = m.pos[0];
        out[1] = m.pos[1];
        out[2] = m.pos[2];
        return true;
    }
    const Slot* const s = slotOf(m.handle);
    return s != nullptr && s->obj != 0 && posOf(s->obj, out);
}

// computeDirectionDotProducts with the target served: the body runs once, inside the window.
inline bool hookSwordField(Frame& f) {
    using ::kernel::platform::modhook::load;
    World& w = world();
    float at[3];
    if (!worldTargetPos(at))
        return false;
    w.inLight = true;
    ::kernel::platform::modhook::g_consume[::aom_mod_id::computeDirectionDotProducts] = 1;
    ::computeDirectionDotProducts(load<std::uint8_t*>(f.args[0]), load<std::uint8_t*>(f.args[1]));
    w.inLight = false;
    const float aim = swordLastAimDist();
    ++w.lightCalls;
    if (aim < 0.01f)
        ++w.lightAimed;
    if ((aim < 0.01f) != (w.lastAim < 0.01f) || w.lightCalls == 1)
        std::fprintf(stderr, "[mod-world] sword light on the mod target (%.1f, %.1f, %.1f): %s (angle term %.4f)\n",
                     at[0], at[1], at[2], aim < 0.01f ? "pointing, beam closed" : "not pointing", aim);
    w.lastAim = aim;
    std::memcpy(w.lastFrom, reinterpret_cast<const float*>(load<std::uint8_t*>(f.args[1])), sizeof w.lastFrom);
    return true;
}
// The cloud position the light reads, inside the window.
inline bool hookCloudPos(Frame& f) {
    using ::kernel::platform::modhook::load;
    float at[3];
    if (!world().inLight || !worldTargetPos(at))
        return false;
    float* const out = reinterpret_cast<float*>(load<std::uint8_t*>(f.args[0]));
    out[0] = at[0];
    out[1] = at[1];
    out[2] = at[2];
    out[3] = 1.0f;
    return true;
}
// bossStatGetActiveBoss: inside the light's window a row (its cloud position is the target's, above); outside it the
// colossus module's answer while its hooks are on.
inline bool hookActiveBossAny(Frame& f) {
    World& w = world();
    if (w.inLight) {
        if (fightSlot() != nullptr) {
            f.ret.i = static_cast<long long>(block().row);
            return true;
        }
        ::kernel::platform::modhook::g_consume[::aom_mod_id::bossStatGetActiveBoss] = 1;
        const int row = ::gamecore::bossStatGetActiveBoss();
        if (row == 0)
            ++w.standIns;
        f.ret.i = static_cast<long long>(row != 0 ? static_cast<std::uint32_t>(row) : block().row);
        return true;
    }
    return host().hooksOn && hookActiveBoss(f);
}

inline void worldDrawMarkers(MapWork* work) {
    World& w = world();
    if (w.markers.empty() || work == nullptr || work->drawLayer == -1)
        return;
    const float size = work->zoom;
    const int32_t layer = work->drawLayer - 24;
    const float ox = work->originScreenX + work->panX, oy = work->originScreenY + work->panY;
    const float t = gcGlobal()->systemTime;
    ::manager::menuui::DrawCtx ctx;
    ctx.dl = static_cast<std::uint32_t>(layer);
    int drawn = 0;
    std::string list;
    for (WorldMarker& m : w.markers) {
        float p[3];
        if (!worldMarkerPos(m, p))
            continue;
        float at[4] = {p[0], p[1], p[2], 1.0f};
        float mapX = 0.0f, mapY = 0.0f;
        ::getPosOnMap(at, &mapX, &mapY);
        const float x = mapX * work->scaleX * 0x1.999998p-4f * size;
        const float y = (-mapY * work->scaleZ * 0x1.999998p-4f + p[1] * -0x1.126e96p-4f) * size;
        static constexpr std::uint32_t kTex[] = {4, 1, 5, 2};
        const std::uint32_t tex = work->mops[kTex[m.kind]];
        if (tex == 0)
            continue;
        const float alpha = m.pulse ? 0.55f + 0.45f * std::sin(t * 6.0f) : 1.0f;
        auto c = [](std::uint32_t v) { return static_cast<std::uint8_t>(((v & 0xFFu) * 0x80u + 0x7Fu) / 0xFFu); };
        void* const spr =
            ::manager::spriteCreateObject(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::rootPtn)),
                                          reinterpret_cast<void*>(static_cast<uintptr_t>(tex)));
        ::manager::spriteSetColor(spr, c(m.rgb >> 16), c(m.rgb >> 8), c(m.rgb), 0x80);
        float iconH = 16.0f * m.scale;
        if (m.kind == 0) {
            // renderCollectionItems' cell of the 4 x 4 atlas
            const int icon = m.icon - 1;
            ::manager::spriteSetScale(spr, size * 0.25f * m.scale, size * 0.25f * m.scale);
            ::manager::spriteSetTextureCoordinateST(spr, static_cast<float>(icon % 4) * 0.25f + 0x1.47ae14p-7f,
                                                    static_cast<float>(icon / 4) * 0.25f + 0x1.47ae14p-7f,
                                                    0x1.d70a3cp-3f, 0x1.d70a3cp-3f);
        } else {
            ::manager::spriteSetScale(spr, size * m.scale, size * m.scale);
        }
        ::manager::spriteSetBlendMode(spr, 1, 0, 1);
        ::manager::spriteSetPosition(spr, x, y);
        ::manager::spriteSetRotation(spr, 0.0f);
        ::manager::spriteDrawSprite(spr, ox, oy, work->fade * alpha, 0xFFFFFFu, 1.0f, 1.0f, 0.0f,
                                    static_cast<uint32_t>(layer), 0xFFFFFFFFu);
        ::manager::spriteDeleteObject(spr);
        if (!m.label.empty())
            ::manager::menuui::drawText(m.label, ox + x, oy + y + iconH * size, 14.0f, m.rgb,
                                        ::manager::menuui::Align::Centre, work->fade, ctx);
        ++m.drawn;
        ++drawn;
        if (list.size() < 600) {
            char buf[160];
            std::snprintf(buf, sizeof buf, "%s%s:%s %s (%.1f, %.1f) on the map", list.empty() ? "" : "; ",
                          m.owner.c_str(), m.id.c_str(), kMarkerKinds[m.kind], ox + x, oy + y);
            list += buf;
        }
    }
    if (drawn == 0)
        return;
    if (w.mapFrames++ % 300 == 0)
        std::fprintf(stderr, "[mod-map] map frame %d: %d mod marker(s) drawn: %s\n", w.mapFrames, drawn, list.c_str());
}
// updateMinimapCollectionUI runs, then the mods' markers over its own.
inline bool hookMapMarkers(Frame& f) {
    using ::kernel::platform::modhook::load;
    ::kernel::platform::modhook::g_consume[::aom_mod_id::updateMinimapCollectionUI] = 1;
    MapWork* const work = load<MapWork*>(f.args[2]);
    ::gamecore::updateMinimapCollectionUI(load<void*>(f.args[0]), load<const std::uint8_t*>(f.args[1]), work);
    const ::manager::SpriteBackend::MapMarks marks(::manager::getSpriteBackend());
    worldDrawMarkers(work);
    return true;
}

inline bool worldWantsActiveBoss() {
    return !world().targetOwner.empty();
}
inline void worldSetHooks() {
    using ::kernel::platform::modHooksSetHost;
    World& w = world();
    const bool sword = !w.targetOwner.empty(), map = !w.markers.empty();
    modHooksSetHost("computeDirectionDotProducts", sword ? &hookSwordField : nullptr);
    modHooksSetHost("bossStatGetBossCloudPos", sword ? &hookCloudPos : nullptr);
    modHooksSetHost("bossStatGetActiveBoss", sword || host().hooksOn ? &hookActiveBossAny : nullptr);
    modHooksSetHost("updateMinimapCollectionUI", map ? &hookMapMarkers : nullptr);
}

inline int markerKind(const std::string& s) {
    for (int k = 0; k < static_cast<int>(sizeof kMarkerKinds / sizeof kMarkerKinds[0]); ++k)
        if (s == kMarkerKinds[k])
            return k;
    return -1;
}
inline std::vector<std::string> splitUnit(const std::string& s) {
    std::vector<std::string> parts;
    std::size_t at = 0;
    for (;;) {
        const std::size_t bar = s.find('\x1f', at);
        parts.push_back(s.substr(at, bar == std::string::npos ? std::string::npos : bar - at));
        if (bar == std::string::npos)
            return parts;
        at = bar + 1;
    }
}

// wd_* operations. str holds the owner (the mod's id), then fields after \x1f.
inline bool worldOp(ColossusCall& c) {
    World& w = world();
    const std::vector<std::string> parts = splitUnit(c.str);
    const std::string& owner = parts[0];
    if (c.op == "wd_sword_target") {
        const int mode = static_cast<int>(num(c, 0));
        if (mode == 0) {
            if (w.targetOwner == owner || w.targetOwner.empty()) {
                if (!w.targetOwner.empty())
                    std::fprintf(stderr, "[mod-world] %s: sword target cleared; the light follows the story again\n",
                                 owner.c_str());
                w.targetOwner.clear();
            }
        } else {
            if (mode == 2) {
                const Slot* const s = slotOf(static_cast<int>(num(c, 1)));
                if (s == nullptr) {
                    c.err = "no colossus " + std::to_string(static_cast<int>(num(c, 1)));
                    return false;
                }
                w.targetHandle = s->handle;
                w.targetUp = num(c, 2);
            } else {
                w.targetHandle = 0;
                for (int k = 0; k < 3; ++k)
                    w.target[k] = num(c, static_cast<std::size_t>(1 + k));
            }
            if (w.targetOwner != owner) {
                std::fprintf(stderr, "[mod-world] %s: sword target set (%s)\n", owner.c_str(),
                             mode == 2 ? "a colossus" : "a place");
                w.lightCalls = w.lightAimed = w.standIns = 0;
                w.lastAim = 1.0f;
            }
            w.targetOwner = owner;
        }
        worldSetHooks();
        return true;
    }
    if (c.op == "wd_sword_state") {
        float at[3] = {0, 0, 0};
        const bool on = worldTargetPos(at);
        for (double v : {on ? 1.0 : 0.0, static_cast<double>(at[0]), static_cast<double>(at[1]),
                         static_cast<double>(at[2]), static_cast<double>(w.lightCalls),
                         static_cast<double>(w.lightAimed), static_cast<double>(swordLastAimDist()),
                         static_cast<double>(*ps2ptr<std::uint32_t>(cell::gamecore::swordHoisting)),
                         static_cast<double>(w.standIns), static_cast<double>(w.lastFrom[0]),
                         static_cast<double>(w.lastFrom[1]), static_cast<double>(w.lastFrom[2])})
            c.out.push_back(v);
        c.outStr = w.targetOwner;
        return true;
    }
    if (c.op == "wd_marker") {
        // owner, id, kind, label; numbers x, y, z, icon, rgb, scale, pulse, handle
        if (parts.size() < 4) {
            c.err = "bad marker";
            return false;
        }
        const int kind = markerKind(parts[2]);
        if (kind < 0) {
            c.err = "kind must be colossus, shrine, lizard or cursor";
            return false;
        }
        WorldMarker* m = nullptr;
        for (WorldMarker& x : w.markers)
            if (x.owner == owner && x.id == parts[1])
                m = &x;
        if (m == nullptr) {
            if (w.markers.size() >= 256) {
                c.err = "256 markers are up already";
                return false;
            }
            m = &w.markers.emplace_back();
            m->owner = owner;
            m->id = parts[1];
            std::fprintf(stderr, "[mod-map] %s: marker %s added (%s)\n", owner.c_str(), parts[1].c_str(),
                         parts[2].c_str());
        }
        m->kind = kind;
        m->label = parts[3];
        for (int k = 0; k < 3; ++k)
            m->pos[k] = num(c, static_cast<std::size_t>(k));
        m->icon = std::max(1, std::min(16, static_cast<int>(num(c, 3, 1))));
        m->rgb = static_cast<std::uint32_t>(num(c, 4, 16777215.0f)) & 0xFFFFFFu;
        m->scale = num(c, 5, 1.0f);
        m->pulse = num(c, 6) != 0.0f;
        m->handle = static_cast<int>(num(c, 7));
        if (m->handle != 0 && slotOf(m->handle) == nullptr) {
            c.err = "no colossus " + std::to_string(m->handle);
            return false;
        }
        worldSetHooks();
        return true;
    }
    if (c.op == "wd_marker_remove") {
        const std::size_t before = w.markers.size();
        for (std::size_t i = 0; i < w.markers.size();)
            if (w.markers[i].owner == owner && (parts.size() < 2 || w.markers[i].id == parts[1]))
                w.markers.erase(w.markers.begin() + static_cast<std::ptrdiff_t>(i));
            else
                ++i;
        c.out.push_back(static_cast<double>(before - w.markers.size()));
        worldSetHooks();
        return true;
    }
    if (c.op == "wd_markers") {
        // per marker of this owner: drawn frames; outStr the ids joined by \x1f
        for (const WorldMarker& m : w.markers)
            if (m.owner == owner) {
                c.out.push_back(static_cast<double>(m.drawn));
                c.outStr += (c.outStr.empty() ? "" : "\x1f") + m.id;
            }
        return true;
    }
    if (c.op == "wd_forget") {
        if (w.targetOwner == owner)
            w.targetOwner.clear();
        for (std::size_t i = 0; i < w.markers.size();)
            if (w.markers[i].owner == owner)
                w.markers.erase(w.markers.begin() + static_cast<std::ptrdiff_t>(i));
            else
                ++i;
        worldSetHooks();
        return true;
    }
    c.err = "no operation named " + c.op;
    return false;
}

}  // namespace mod_colossus
}  // namespace gamecore
