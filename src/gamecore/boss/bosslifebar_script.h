#pragma once
#include "boss_decls.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../ui/scr_sprite_param_struct.h"

namespace gamecore {

// Forward declarations for boss AI tasks
extern void scrRunM(int count);
extern void SCRExecBossPreProcess(uint32_t bossId);
extern void SCRExecBossPostProcess(uint32_t obj);
extern void updateScriptDataSystem(uint64_t work);

// Boss extension control data (at GAMECORE base 0x40100000)
extern void* g_bossExtControl;

// Exact port of getBossExtControl (PREVIEW GAMECORE 0x4012A508)
// UPGRADED: mods -- getBossExtControl is hookable
inline void* getBossExtControl() {
    AOM_MOD_HOOK(getBossExtControl);
    return reinterpret_cast<void*>(&bossExtControl());
}

// Boss lifebar globals (addresses unknown)

extern void bootTexAlphaAnim(float goalAlpha, float step, uint64_t ownerThread, uint64_t animWork);

extern "C" {
::manager::SpriteMenuClass* GetSpriteMenuClass(std::uintptr_t mgr);              // 0x4028E148
void SpriteMenuSetDispFlag(std::uintptr_t mgr, std::uintptr_t sprite, int vis);  // 0x4028E1E8
// Sprite-menu class POST word dispatch -- link/bridges/aomcc_dispatch.h.
void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                               std::uint32_t eventCb, std::uint32_t work, float deltaTime);
}

inline void updateNodeChainSprings(::manager::SpriteMenuLayer* layer, float deltaTime);
inline void ScrSpriteParamSetup(void* frame, void* work);  // ui/scr_sprite_param.h
inline float getDemoBarFade();                             // demo/demo_bar.h
inline float getFadeValue();                               // player/set_default_player_control_button.h

inline void scrRun();
inline std::int32_t bossStatBootChk();
// Exact port of bosslifebar_script (RETAIL GAMECORE 0x401BF0A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AAAC0 -- runs while the work block's +4 cell is set; class POST at +0x24
// UPGRADED: mods -- bosslifebar_script is hookable
// a0 is _SCRStartSpriteMenuAnim's work block (BossSprStatusBegin passes the status flag as its +4).
inline void bosslifebar_script(void* work) {
    AOM_MOD_HOOK(bosslifebar_script, work);
    const std::uintptr_t obj = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(obj))));
    ::gamecore::ScrSpriteParam frame = {};  // sp+0
    ::gamecore::ScrSpriteParamSetup(&frame, work);
    const std::uint32_t layer = cls->layers.addr;  // 401bf0f8 s4

    const std::int32_t* const running = ::kernel::ps2mem::ps2ptr<const std::int32_t>(frame.runCell);
    if (*running == 0)
        return;  // 401bf104
    const float* const spring = &bossLifebarRatio();
    const std::int32_t* const dispFlag = &playerStatusSwitch();
    const float* const dt = &gcGlobal()->gameDelta;
    do {
        bool update = getDemoBarFade() == 1.0f && getFadeValue() == 0.0f;
        if (!update)
            update = playerStatusDisableFadeCompare() != 0;
        if (!update) {
            GaugeHighlightRec* const g = ::gaugeHighlightWork();  // 401bf168
            for (int i = 0; i < 4; ++i) {
                g[i].alpha = 0.0f;
                g[i].fadeState = ::gamecore::kGaugeHighlightIdle;
                g[i].alphaStep = 0.0f;
                g[i].fadeTimer = 0.0f;
            }
        }
        bool visible = false;
        if (*dispFlag != 0 && 0.0f < spring[2])  // 401bf190 / 401bf19c
            visible = bossStatBootChk() == 1;
        SpriteMenuSetDispFlag(obj, 0, visible);                                                   // 401bf1c0
        aomcc_spriteMenu_execPost(cls->postFunc, static_cast<std::uint32_t>(obj), 0, 0, 0, *dt);  // 401bf1dc
        reinterpret_cast<std::uint32_t&>(bossLifeAnimPending()) = 0;  // 401bf1e8, the jal's delay slot
        if (bossStatBootChk() == 1 && *dispFlag != 0)
            ::gamecore::updateNodeChainSprings(
                ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(static_cast<std::uint32_t>(layer)),
                *dt);  // 401bf204
        ::gamecore::scrRun();
    } while (*running != 0);
}

}  // namespace gamecore
