#pragma once

#include <cstdint>

#include "controller_alert_backend.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"

namespace kernel {
int32_t isysGetThisSubThread();
void ischedStop();
void ischedRestart();
int32_t iosPadChkConnect(int32_t padId);
void padSpinVBlank();
}

namespace manager {
void SpriteMenuSetDispFlagAll(int32_t menu, int32_t param);
}

extern "C" ::manager::SpriteMenuClass* GetSpriteMenuClass(uintptr_t ctx);
extern "C" void SpriteMenuSetLayer(uintptr_t mgr, uintptr_t newLayer);

namespace gamecore {

void scrRun();

// Sprite-menu class POST (cls+0x28) / DRAW (cls+0x2C) word dispatch -- link/link_bridges.h.
extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work, float deltaTime);
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);

// Exact port of controllerAlertScript (RETAIL GAMECORE 0x40143F10)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013E4A8 -- the alert waits for 5 disconnected frames; class
// UPGRADED: mods -- controllerAlertScript is hookable
// POST/DRAW at +0x24/+0x28
// UPGRADED: coop -- the test and the spin cover player 2's port; the message names the missing players
// UPGRADED: font text -- the message is platform-neutral font text in the game's window, sized to it
// Endless script task: shows the controller alert while pad 0 is unplugged.
inline void controllerAlertScript() {
    AOM_MOD_HOOK(controllerAlertScript);
    constexpr std::uintptr_t ALERT_PAUSE_ADDR =
        cell::gamecore::controllerAlertDisableCount;  // controller_alert_script_pause
    constexpr std::uintptr_t ALERT_TIMER_ADDR = cell::gamecore::controllerAlertTimer;

    int32_t misses = 0;
    int32_t state = 0;
    const float f20 = 1.0f;
    const int32_t obj = ::kernel::isysGetThisSubThread();
    const uintptr_t menuCls =
        reinterpret_cast<uintptr_t>(::GetSpriteMenuClass(static_cast<uintptr_t>(static_cast<uint32_t>(obj))));
    ::manager::SpriteMenuClass* const menuClsObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(static_cast<std::uint32_t>(menuCls));
    ::SpriteMenuSetLayer(static_cast<uintptr_t>(static_cast<uint32_t>(obj)), 0);

    for (;;) {
        if (state == 0) {
            if (controllerAlertConnected() != 0 || *reinterpret_cast<int32_t*>(ALERT_PAUSE_ADDR) != 0) {
                misses = 0;
            } else if (!(++misses < 5)) {
                *reinterpret_cast<float*>(ALERT_TIMER_ADDR) = gcGlobal()->systemTime;
                state = 1;
                ::manager::SpriteMenuSetDispFlagAll(obj, 1);
            }
        } else if (state == 1) {
            if (f20 < gcGlobal()->systemTime - *reinterpret_cast<float*>(ALERT_TIMER_ADDR)) {
                ::kernel::ischedStop();
                while (controllerAlertConnected() == 0) {
                    ::kernel::padSpinVBlank();  // host: the VBlank that preempts the spin on the console
                }
                state = 0;
                ::kernel::ischedRestart();
                ::manager::SpriteMenuSetDispFlagAll(obj, 0);
                misses = 0;
            }
        }
        aomcc_spriteMenu_execPost(menuClsObj->postFunc, static_cast<uint32_t>(obj), 0, 0, 0, gcGlobal()->systemDelta);
        controllerAlertHide(static_cast<std::uint32_t>(menuCls));
        aomcc_spriteMenu_execDraw(menuClsObj->drawFunc, static_cast<uint32_t>(obj));
        controllerAlertLabel(static_cast<std::uint32_t>(menuCls));
        ::gamecore::scrRun();
    }
}

}  // namespace gamecore
