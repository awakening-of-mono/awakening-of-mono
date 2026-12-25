#pragma once

#include <cstdint>
#include "../../kernel/platform/coop_view_backend.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "sprite_bar_work_struct.h"
#include "../ui/scr_sprite_param_struct.h"

namespace manager {
void seSetVol(std::int32_t* sfx, float volume);
}
namespace render {
inline void debugDrawVisualizationGS(float deltaTime);
}  // RETAIL GAMECORE 0x401BD378, debug/debug_mesh.h

namespace gamecore {

inline void gauge_effect_update(int sel);  // RETAIL 0x401BB4C8, player/player_gauge.h
inline float getDemoBarFade();             // demo/demo_bar.h
inline float getFadeValue();               // player/set_default_player_control_button.h

inline void updateWeaponSpriteFadeTimers(float deltaTime);  // RETAIL 0x401BB5C0, weapon/weapon_sprites.h
inline void smallManagerLayoutUpdate(::manager::SpriteMenuLayer* layer,
                                     float deltaTime);  // RETAIL 0x401BD868, player_status_sprites.h

// Exact port of startGaugeMaxAddEffect (RETAIL GAMECORE 0x401BF2F8)
// UPGRADED: mods -- startGaugeMaxAddEffect is hookable
inline void startGaugeMaxAddEffect() {
    AOM_MOD_HOOK(startGaugeMaxAddEffect);
    gauge_effect_update(4);  // 401bf318

    // 401bf320/28: HI16/LO16 against sect 11 (NOBITS, base 0x40233F80) + 0x191F0 = attack-effect record A.
    SpriteBarWork* const rec =
        ::kernel::ps2mem::ps2ptr<SpriteBarWork>(static_cast<std::uint32_t>(cell::gamecore::attackEffectWork));
    rec->duration = 8.0f;
    rec->amplitude = 0.5f;
    rec->active = 1;
    rec->startTime = gcGlobal()->gameTime;  // 401bf330
}
// Exact port of playerlifebar_sethp (RETAIL GAMECORE 0x401BD7B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AA7C8 -- life block sect 5 + 0x1788; a drop selects gauge slot 4 and ORs bit 0
// UPGRADED: mods -- playerlifebar_sethp is hookable
inline void playerlifebar_sethp(float hp) {
    AOM_MOD_HOOK(playerlifebar_sethp, hp);
    float* const life = &playerLifebarTarget();
    const float target = life[0];
    if (hp == target) {
        return;
    }
    life[1] = life[2];  // 401bd7ec, a plain bc1f delay slot: runs on both paths
    if (hp < target) {
        gauge_effect_update(4);  // 401bd7f0
        life[0] = hp;
        playerLifebarFlags() |= 1u;
    } else {
        life[2] = hp;
        life[0] = hp;
    }
    life[3] = 0x1.999998p-4f;  // 0x3DCCCCCC, not 0.1f
    gauge_effect_update(1);    // 401bd848 tail call
}

// Sprite-menu class POST word dispatch -- link/bridges/aomcc_dispatch.h.
extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work, float deltaTime);

inline void ScrSpriteParamSetup(void* frame, void* work);  // ui/scr_sprite_param.h
inline void spritestrbar(float deltaTime);                 // RETAIL 0x401BD668, player/player_status_sprites.h
inline void aom_coopDownHud();                             // link/bridges/coop_down.h

// Exact port of playerlifebar_script (RETAIL GAMECORE 0x401BE0E8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A96A8 -- runs while the work block's +4 cell is set; class POST at +0x24
// UPGRADED: mods -- playerlifebar_script is hookable
// a0 is _SCRStartSpriteMenuAnim's work block (PlayerSprStatusBegin passes the status flag as its +4).
// UPGRADED: coop -- each frame updates and draws the view player's HUD and its own copy of the menu's anim state, two frames' time per step while split; a downed player's countdown or the partner's revive hint
// UPGRADED: coop_split_render -- full split runs the body for the other player first, into that half, drawing only
inline void playerlifebar_script(void* work) {
    AOM_MOD_HOOK(playerlifebar_script, work);
    const std::uint32_t obj = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
    ::manager::SpriteMenuClass* const cls =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(::gamecore::GetSpriteMenuClass(static_cast<std::uintptr_t>(obj)))));
    ::gamecore::ScrSpriteParam frame = {};  // sp+0
    ::gamecore::ScrSpriteParamSetup(&frame, work);
    const std::uint32_t layer = cls->layers.addr;  // 401be13c s4

    *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(cell::gamecore::attackEffectRecordB)) =
        0;  // sect 11 + 0x19208
    *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(cell::gamecore::attackEffectWork)) =
        0;                                                          // + 0x191F0
    reinterpret_cast<std::uint32_t&>(attackGaugePulsePhase()) = 0;  // + 0x19220
    reinterpret_cast<std::uint32_t&>(lifeGaugePulsePhase()) = 0;    // + 0x19224
    float* const life = &playerLifebarTarget();
    life[2] = 1.0f;
    life[1] = 1.0f;
    life[0] = 1.0f;
    *reinterpret_cast<std::uint32_t*>(&life[3]) = 0;
    ::kernel::platform::coop::resetMenuStates(::kernel::platform::coop::lifeMenuStates());

    const std::int32_t* const running = ::kernel::ps2mem::ps2ptr<const std::int32_t>(frame.runCell);
    if (*running == 0)
        return;                      // 401be188
    const float fadeZero = life[3];  // 401be190, read once
    const std::int32_t* const dispFlag = &playerStatusSwitch();
    const float* const dt = &gcGlobal()->gameDelta;
    do {
        ::kernel::platform::coop::forEachView([&] {
            const ::kernel::platform::coop::Scope coopScope(::kernel::platform::coop::viewPlayer());
            ::kernel::platform::coop::useMenuStateOf(::kernel::platform::coop::lifeMenuStates(), obj,
                                                     ::kernel::platform::coop::viewPlayer());
            // Full split: the other half's pass only draws; that player's HUD steps on its own frames.
            const bool drawOnly = ::kernel::platform::coop::view().otherView;
            const float stepDt = drawOnly ? 0.0f : *dt * ::kernel::platform::coop::hudDtScale();
            const std::uint32_t flags = playerLifebarFlags();
            if (drawOnly)
                playerLifebarFlags() = 0;
            bool update = getDemoBarFade() == 1.0f && getFadeValue() == fadeZero;
            if (!update)
                update = playerStatusDisableFadeCompare() != 0;
            if (!update) {
                GaugeHighlightRec* const g = ::gaugeHighlightWork();  // 401be1e8
                for (int i = 0; i < 4; ++i) {
                    g[i].alpha = 0.0f;
                    g[i].fadeState = ::gamecore::kGaugeHighlightIdle;
                    g[i].alphaStep = 0.0f;
                    g[i].fadeTimer = 0.0f;
                }
            }
            ::gamecore::SpriteMenuSetDispFlag(static_cast<std::uintptr_t>(obj), 0, *dispFlag);  // 401be210
            updateWeaponSpriteFadeTimers(stepDt);                                               // 401be218
            aomcc_spriteMenu_execPost(cls->postFunc, obj, 1, 0, 0, stepDt);
            playerLifebarFlags() = drawOnly ? flags : 0;  // 401be23c
            if (*dispFlag != 0) {
                ::gamecore::smallManagerLayoutUpdate(
                    ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(static_cast<std::uint32_t>(layer)),
                    stepDt);                       // 401be250
                ::gamecore::spritestrbar(stepDt);  // 401be258
            }
            aom_coopDownHud();
        });
        ::gamecore::scrRun();  // 401be260
    } while (*running != 0);
}

// Exact port of playerlifebar_effect (RETAIL GAMECORE 0x401BF430) -- retail-only; the preview
// UPGRADED: mods -- playerlifebar_effect is hookable
inline void playerlifebar_effect(int mode) {
    AOM_MOD_HOOK(playerlifebar_effect, mode);
    gauge_effect_update(4);  // 401bf440

    uint32_t* flag = &playerLifebarFlags();
    if (mode == 0) {
        *flag |= 1;
    } else if (mode == 1) {
        *flag |= 2;
    }
}

}  // namespace gamecore

#include "player_status_sprites.h"
// === end transitional wrapper ===
