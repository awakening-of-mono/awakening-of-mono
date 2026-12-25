#pragma once
#if AOM_DEBUG_TOOLS

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <SDL.h>
#include "../harness/chara_hide_notes.h"
#include "../../manager/input/pad_manager_data.h"
#include "debug_ui.h"
#include "player_cheats.h"
#include "boss_panel.h"
#include "../harness/horse_mount_place.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {
inline float getDemoBarFade();
inline float getFadeValue();
inline void* get_main_cameraman();  // camera/cameraman_manager.h
}  // namespace gamecore
inline int32_t get_cur_camera_target(const char* cameraman);  // camera/cameraman_manager.h

namespace manager {
namespace char_status_detail {

inline bool plausible(std::uint32_t a) {
    return a >= 0x10000u && a < ::kernel::ps2mem::HOST_REGIONS_END;
}

struct CharStatus {
    std::uint32_t obj = 0, lc = 0, cc = 0, motion = 0;
    bool havePos = false;
    float pos[3] = {0, 0, 0};
    float quat[4] = {0, 0, 0, 1};
    float yawDeg = 0;
    std::int32_t charType = 0;
    float animFrame = 0;
    const char* motionName = nullptr;
};

inline CharStatus read(std::int32_t obj) {
    CharStatus s;
    s.obj = static_cast<std::uint32_t>(obj);
    if (!plausible(s.obj)) {
        s.obj = 0;
        return s;
    }
    s.lc = static_cast<std::uint32_t>(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj))))));
    if (!plausible(s.lc)) {
        s.lc = 0;
        return s;
    }
    s.cc = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    const std::uint32_t pp = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(s.lc)->posPtr.addr;  // world translation
    if (plausible(pp) && dbg::ptrReadable(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(pp)))) {
        const float* p = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(pp));
        s.pos[0] = p[0];
        s.pos[1] = p[1];
        s.pos[2] = p[2];
        s.havePos = true;
    }
    if (s.cc || plausible(::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(s.lc)->quatPtr.addr)) {
        ::manager::GAMEUTIL_get_local_quaternion(s.quat, obj);
        float dir[4];
        ::manager::GAMEUTIL_get_local_directionZ(dir, obj);
        s.yawDeg = ::manager::GAMEUTIL_get_yaw_by_direction(dir) * (180.0f / 3.14159265f);
    }
    s.charType = ::gamecore::GAMEUTIL_get_character_type(obj);
    if (s.cc) {
        s.motion = static_cast<std::uint32_t>(::manager::GAMEUTIL_get_motion_kind(obj));
        s.animFrame = ::manager::getCurAnimationCurFrame(
            ::kernel::ps2mem::ps2ptr<const ::manager::CharacterClass>(static_cast<std::uint32_t>(s.cc)));
        if (plausible(s.motion)) {
            const std::uint32_t name = static_cast<std::uint32_t>(::manager::DEBUG_get_latest_motion_name(obj, 0));
            if (plausible(name) && dbg::ptrReadable(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(name))))
                s.motionName = reinterpret_cast<const char*>(static_cast<std::uintptr_t>(name));
        }
    }
    return s;
}

// Motion names are EUC-JP, like the stage names orig::eucJpToUtf8 serves.
inline const char* motionName(const CharStatus& s, char* out, int n) {
    return s.motionName ? orig::eucJpToUtf8(s.motionName, out, n) : "";
}

inline void logOne(const char* who, const CharStatus& s, long frame) {
    char name[96];
    if (!s.obj) {
        SDL_Log("[char-status] frame %ld %s none", frame, who);
        return;
    }
    SDL_Log("[char-status] frame %ld %s obj=0x%08x pos=(%.2f, %.2f, %.2f) yaw=%.1f "
            "quat=(%.3f, %.3f, %.3f, %.3f) type=%d motion=0x%08x '%s' frame=%.1f",
            frame, who, s.obj, s.pos[0], s.pos[1], s.pos[2], s.yawDeg, s.quat[0], s.quat[1], s.quat[2], s.quat[3],
            s.charType, s.motion, motionName(s, name, sizeof name), s.animFrame);
}

#if HAS_IMGUI
inline void drawOne(const char* who, const CharStatus& s) {
    ImGui::SeparatorText(who);
    if (!s.obj) {
        ImGui::TextDisabled("none");
        return;
    }
    ImGui::Text("obj 0x%08x  layout 0x%08x  chara 0x%08x", s.obj, s.lc, s.cc);
    if (s.havePos)
        ImGui::Text("pos   (%.2f, %.2f, %.2f)", s.pos[0], s.pos[1], s.pos[2]);
    else
        ImGui::TextDisabled("pos   (no world matrix)");
    ImGui::Text("yaw   %.1f deg   quat (%.3f, %.3f, %.3f, %.3f)", s.yawDeg, s.quat[0], s.quat[1], s.quat[2], s.quat[3]);
    ImGui::Text("type  %d", s.charType);
    char name[96];
    if (s.cc)
        ImGui::Text("motion 0x%08x '%s'  frame %.1f", s.motion, motionName(s, name, sizeof name), s.animFrame);
}
#endif

}  // namespace char_status_detail

inline void DebugUI::drawCharStatusOverlay() {
    namespace D = char_status_detail;
    auto plausibleFlags = [](std::uint32_t a) { return D::plausible(a); };
    origMenuScriptTick();
    settingsScriptTick();
    orig::fsLockTick();

    static const long logEvery = [] {
        const char* e = std::getenv("AOM_CHAR_STATUS");
        return e ? std::strtol(e, nullptr, 10) : 0L;
    }();
    static long frame = 0;
    if (frame++ == 0 && logEvery > 0)
        showCharStatus = true;
    const bool logNow = logEvery > 0 && frame % logEvery == 0;
    // AOM_CHAR_STATUS_WATCH=<hex address>: one line whenever that word changes (every frame).
    static const char* const w = std::getenv("AOM_CHAR_STATUS_WATCH");
    if (w != nullptr) {
        static std::uint32_t last = 0xDEADBEEFu;
        const std::uint32_t a = static_cast<std::uint32_t>(std::strtoul(w, nullptr, 16));
        const std::uint32_t v = ::kernel::xff_import::rd32(a);
        if (v != last) {
            SDL_Log("[char-status] watch frame %ld 0x%08x: 0x%08x -> 0x%08x", frame, a, last, v);
            last = v;
        }
    }
    horse_mount_place_detail::tick(frame);
#if HAS_IMGUI
    const bool drawNow = ImGuiDrv::shown(showCharStatus) && initialized;
#else
    const bool drawNow = false;
#endif
    if (!logNow && !drawNow)
        return;

    const D::CharStatus player = D::read(::gamecore::GAMEUTIL_get_player_obj());
    const D::CharStatus horse = D::read(::gamecore::GAMEUTIL_get_horse_obj());
    const D::CharStatus boss = D::read(::gamecore::GAMEUTIL_get_boss_obj());
    const bool havePlayerState = player_cheats_detail::playerPresent();
    const boss_panel_detail::State bs = boss.obj ? boss_panel_detail::read() : boss_panel_detail::State{};

    if (logNow) {
        D::logOne("player", player, frame);
        if (havePlayerState)
            SDL_Log("[char-status] frame %ld player hp=%.1f/%.1f grip=%.1f/%.1f", frame, ::gamecore::getPlayerHp(),
                    ::gamecore::getPlayerMaxHp(), ::gamecore::getPlayerGrip(), ::gamecore::getPlayerMaxGrip());
        // The DispDispObjGroupModel draw gate: lc+0x1B8 enables the gd+0xD8/+0xDC slots, gd+0x20/+0x30
        // are the priority floats, and hide (the callback's argument) must be 0 for AddSortObj.
        auto logDraw = [&](const char* who, const D::CharStatus& c) {
            if (!c.obj || !c.lc)
                return;
            namespace X = ::kernel::xff_import;
            const ::aom::dbg::CharaHideNote h = ::aom::dbg::takeCharaHide(static_cast<std::int32_t>(c.obj));
            const std::uint32_t hideFn = c.cc ? X::rd32(c.cc + 0xCC0u) : 0u;
            const ::kernel::ps2mem::Ptr32<::manager::DispModelClass> lc144 =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(c.lc)->dispBlock;
            const std::uint32_t flags260 =
                plausibleFlags(lc144.addr) ? reinterpret_cast<const std::uint32_t*>(&lc144->dispFlags)[0] : 0u;
            const std::uint32_t gd = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(c.lc)->sortObj;
            const std::uint32_t b1b8 = X::rd32(c.lc + 0x1B8u) & 0xFFu;
            float p20 = 0, p30 = 0;
            std::uint32_t d8 = 0, dc = 0;
            if (plausibleFlags(gd)) {
                const std::uint32_t w20 = X::rd32(gd + 0x20u), w30 = X::rd32(gd + 0x30u);
                std::memcpy(&p20, &w20, 4);
                std::memcpy(&p30, &w30, 4);
                d8 = X::rd32(gd + 0xD8u);
                dc = X::rd32(gd + 0xDCu);
            }
            SDL_Log("[char-status] frame %ld %s draw hideFn=0x%08x hideCalls=%u hidden=%u last=%d "
                    "lc144+0x260=0x%08x lc+0x1b8=%u gd=0x%08x gd+0x20=%.3f gd+0x30=%.3f gd+0xd8=0x%08x gd+0xdc=0x%08x",
                    frame, who, hideFn, h.calls, h.hidden, h.last, flags260, b1b8, gd, p20, p30, d8, dc);
        };
        logDraw("player", player);
        if (player.cc) {
            // st_controltarget's arm: camera target (DebugControl), cc+0x370 == 4 with getBossExtControl()
            // set (PlayableControlExt), else AIControl.
            void* const cm = ::gamecore::get_main_cameraman();
            const std::int32_t camTarget = cm ? ::get_cur_camera_target(static_cast<const char*>(cm)) : 0;
            const std::uint32_t w370 = ::kernel::xff_import::rd32(player.cc + 0x370u);
            SDL_Log("[char-status] frame %ld player ctrl camTarget=0x%08x cc+0x370=%d cc+0x94c=%u bossExtControl=%u "
                    "aiMode=%u",
                    frame, static_cast<unsigned>(camTarget),
                    static_cast<int>(static_cast<std::int16_t>(w370 & 0xFFFFu)),
                    ::kernel::xff_import::rd32(player.cc + 0x94Cu),
                    ::kernel::xff_import::rd32(cell::gamecore::bossExtControl),
                    ::kernel::xff_import::rd32(cell::gamecore::targetAIControlMode));
            auto f32 = [](std::uint32_t a) {
                const std::uint32_t w = ::kernel::xff_import::rd32(a);
                float f;
                std::memcpy(&f, &w, 4);
                return f;
            };
            const std::uint32_t cw = player.cc + 0x760u;
            SDL_Log(
                "[char-status] frame %ld player anim cc+0x1e4=%u animMode=%u dt170=%.4f dt188=%.4f dt190=%.4f "
                "collWork speed2=%.4f z=%.4f x=%.4f w78=0x%08x mot=0x%08x/0x%08x motFrame=%.3f d90=0x%08x req=0x%08x/0x%08x rate=%d*%.3f*%.3f*%.3f*%.3f",
                frame, ::kernel::xff_import::rd32(player.cc + 0x1E4u), ::kernel::xff_import::rd32(player.cc + 0x1070u),
                f32(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->systemDelta))),
                f32(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animeTime))),
                f32(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animeDelta))), f32(cw),
                f32(cw + 4u), f32(cw + 8u), ::kernel::xff_import::rd32(cw + 0x78u),
                ::kernel::xff_import::rd32(player.cc + 0x1C0u), ::kernel::xff_import::rd32(player.cc + 0x1C4u),
                f32(player.cc + 0x1C8u), ::kernel::xff_import::rd32(player.cc + 0xD90u),
                ::kernel::xff_import::rd32(player.cc + 0xC40u), ::kernel::xff_import::rd32(player.cc + 0xC44u),
                D::plausible(::kernel::xff_import::rd32(player.cc + 0x1C0u))
                    ? static_cast<int>(
                          ::kernel::xff_import::rd32(::kernel::xff_import::rd32(player.cc + 0x1C0u) + 0x5Cu))
                    : -1,
                f32(player.cc + 0x374u), f32(player.cc + 0x1DCu), f32(player.cc + 0x524u), f32(player.cc + 0x1E8u));
            {
                // The motion resource's definition (the GetMotionStretchRatio test) and its stretch word.
                namespace X = ::kernel::xff_import;
                const std::uint32_t mot = X::rd32(player.cc + 0x1C0u);
                std::uint32_t def = 0, defKind = 0, tag = 0, cell = 0;
                if (D::plausible(mot)) {
                    const std::uint32_t node = mot + 0x50u;
                    tag = X::rd32(node);
                    cell = node - (tag & ::kernel::ps2mem::kBackRefOffsetMask);
                    def = (tag & ::kernel::ps2mem::kBackRefOffsetMask) ? X::rd32(cell) : 0u;
                    defKind = D::plausible(def) ? X::rd32(def + 8u) : 0u;
                }
                SDL_Log(
                    "[char-status] frame %ld player motdef tag=0x%08x cell=0x%08x def=0x%08x kind=0x%08x anim=0x%08x blend=0x%08x",
                    frame, tag, cell, def, defKind, X::resolveImport("_AnimObjDef"),
                    X::resolveImport("_BlendMotionDef"));
            }
        }
        logDraw("horse", horse);
        {
            const ::kernel::IosPadData* pad = &::manager::padManagerData()->state;
            std::uint32_t w[8];
            std::memcpy(w, pad, sizeof w);
            SDL_Log("[char-status] frame %ld pad %08x %08x %08x %08x %08x %08x %08x %08x sticks %02x %02x %02x %02x",
                    frame, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], pad->leftStickX, pad->leftStickY,
                    pad->rightStickX, pad->rightStickY);
            SDL_Log("[char-status] frame %ld flow inhibit=%d gameMode=0x%x enableDeath=%d ca40=%d demoBar=%.3f "
                    "fade=%.3f",
                    frame, static_cast<int>(::kernel::xff_import::rd32(cell::gamecore::pauseDisableCount)),
                    ::kernel::xff_import::rd32(cell::gamecore::__gameMode),
                    static_cast<int>(::kernel::xff_import::rd32(cell::gamecore::playerEnableDeath)),
                    static_cast<int>(::kernel::xff_import::rd32(cell::gamecore::gameflowAlertDisable)),
                    ::gamecore::getDemoBarFade(), ::gamecore::getFadeValue());
        }
        D::logOne("horse", horse, frame);
        D::logOne("boss", boss, frame);
        if (bs.work)
            SDL_Log("[char-status] frame %ld boss life=%.1f/%.1f", frame, bs.life, bs.maxLife);
    }
#if HAS_IMGUI
    if (!drawNow)
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(470, 420), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Character Status", &showCharStatus)) {
        ImGuiDrv::End();
        return;
    }
    D::drawOne("Player", player);
    if (havePlayerState)
        ImGui::Text("HP    %.1f / %.1f   grip %.1f / %.1f", ::gamecore::getPlayerHp(), ::gamecore::getPlayerMaxHp(),
                    ::gamecore::getPlayerGrip(), ::gamecore::getPlayerMaxGrip());
    else if (player.obj)
        ImGui::TextDisabled("HP / grip: player state not initialised (max HP is 0)");
    D::drawOne("Horse", horse);
    D::drawOne("Boss", boss);
    if (bs.work)
        ImGui::Text("life  %.1f / %.1f  (%s)", bs.life, bs.maxLife, boss_panel_detail::bossName(bs));
    ImGuiDrv::End();
#endif
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
