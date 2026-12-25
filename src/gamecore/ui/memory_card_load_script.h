#pragma once

#include <cstdint>

#include "memory_card_work.h"
#include "pause_save_ui_backend.h"
#include "save_pages_backend.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "scr_sprite_param_struct.h"

namespace gamecore {
void scrRun();
}

extern "C" {
::manager::SpriteMenuClass* GetSpriteMenuClass(uintptr_t ctx);
}
// ScrSpriteParamSetup / ScrSpriteParamEnd: gamecore:: inlines in scr_sprite_param.h, earlier in the TU.

namespace manager {
uint32_t SpriteMenuIsFadeCheckAllLayer(uint8_t*);                                // sprite/sprite_menu_setters.h
inline void SpriteMenuSetLayerPriorityAllLayer(int32_t menu, int32_t priority);  // sprite/sprite_menu_class_accessors.h
}

namespace gamecore {

extern void PauseGame(int pause);      // 0x4010b4d0
extern void ReleaseGame(int release);  // 0x4010b598
inline void mcLoadMapStep();           // ui/memory_card_menu_state_machine.h
inline bool mcLoadMenuStateMachine(std::uint32_t obj, std::uint32_t cls, std::uint32_t workAddr);
inline void LoadWaitCancel(int32_t cancelValue);                 // gameflow/gameflow_menu_scripts.h
inline std::uintptr_t gStatGetOmakeStatAdrs();                   // gameflow/st_opflow_lws_and_omake.h
inline void fadeOut(float duration, int wait, int releaseGame);  // fade/fade_in_out.h
void setNowLoadingMessageDisplayFlag(int flag);                  // demo/demo_wire.cpp

// Sprite-menu class POST (cls+0x24) / DRAW (cls+0x28) word dispatch -- link/link_bridges.h.
extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work, float deltaTime);
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);

// Exact port of memoryCardLoadScript (RETAIL GAMECORE 0x40168348)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401607A0 -- the retail state machine and load map, class +0x24/+0x28,
// a fade-out wait, and the result routed to the now-loading screen and LoadWaitCancel
// UPGRADED: pc_save_ui -- opens on a page with saves; no slot selector, the list window in its place with the page bar
// UPGRADED: options_ui -- the legend line for the button hints, the Yes / No popup; opened from the pause, no
// load-wait cancel and no game release at its end
// UPGRADED: pause_load -- opened from the pause: drawn centred over the pause list at the Items page's top, Back fades it out first
// UPGRADED: pause_load -- loading the file the pause chose: not drawn over the black screen unless it asks something
// UPGRADED: mods -- memoryCardLoadScript is hookable
inline void memoryCardLoadScript(void* work) {
    AOM_MOD_HOOK(memoryCardLoadScript, work);
    using ::kernel::ps2mem::ps2ptr;
    constexpr std::uint32_t kWork = cell::gamecore::mcWork;
    const std::uint32_t self = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
    const std::uint32_t cls = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::GetSpriteMenuClass(self)));
    ::manager::SpriteMenuClass* const clsObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(static_cast<std::uint32_t>(cls));
    ::gamecore::ScrSpriteParam frame = {};
    ScrSpriteParamSetup(&frame, work);
    MemoryCardWork* const w = ps2ptr<MemoryCardWork>(kWork);
    mcState() = 1;
    w->selectedFile = -1;
    w->portStatus[1] = -1;
    w->portStatus[0] = -1;
    w->polledPort = -1;
    w->port = -1;
    w->slotSelectShown = 0;
    w->ioRunning = 0;
    w->ioCommand = 0;
    w->cardChanged = 0;
    w->cardMask = 0;
    w->commandDone = 0;
    w->ioSucceeded = 0;
    savePageLoadOpen();
    saveScreenOpen();
    const bool fromPause = pauseLoadMode();
    PauseGame(1);
    ::manager::SpriteMenuSetLayerPriorityAllLayer(static_cast<std::int32_t>(self), 4);
    std::int32_t done;
    do {
        const bool hostBusy = saveScreenFrame();
        mcLoadMapStep();
        done = mcLoadMenuStateMachine(self, cls, kWork);
        aomcc_spriteMenu_execPost(clsObj->postFunc, self, hostBusy ? 0u : 1u, 0, 0, gcGlobal()->systemDelta);
        if (!pauseLoadMenuHidden(mcState() == kMcLoadFormatAlert || mcState() >= kMcLoadNoCard)) {
            const SavePageLayout layout =
                savePageLayoutBegin(self, cls, cell::gamecore::strLoadfileSelect);  // "LOADFILE_SELECT"
            const PauseLoadPlace place = pauseLoadPlaceBegin(self, cls);
            const SaveLegendLayout legend = saveLegendBegin(self, cls, cell::gamecore::strLoadfileSelect);
            aomcc_spriteMenu_execDraw(clsObj->drawFunc, self);
            savePageBarDraw(layout);
            saveLegendDraw(legend);
            saveLegendEnd(legend);
            pauseLoadPlaceEnd(place);
            savePageLayoutEnd(layout);
        }
        ::gamecore::scrRun();
    } while (done == 0);
    if (w->ioSucceeded == 0) {
        if (fromPause)
            pauseLoadFadeOut(self, cls);
        ScrSpriteParamEnd(&frame, nullptr);
        if (fromPause) {
            loadScreenEnded();
            return;
        }
        LoadWaitCancel(0);
    } else {
        while (::manager::SpriteMenuIsFadeCheckAllLayer(ps2ptr<std::uint8_t>(self)) != 0) {
            aomcc_spriteMenu_execPost(clsObj->postFunc, self, 0, 0, 0, gcGlobal()->systemDelta);
            if (!pauseLoadMenuHidden(false))
                aomcc_spriteMenu_execDraw(clsObj->drawFunc, self);
            ::gamecore::scrRun();
        }
        ScrSpriteParamEnd(
            &frame, reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(w->ioSucceeded))));
        // `ld; dsll 24; dsra32; andi 1`: bit 8 of the omake status doubleword.
        if (((*ps2ptr<std::uint64_t>(static_cast<std::uint32_t>(::gamecore::gStatGetOmakeStatAdrs())) >> 8) & 1u) !=
            0) {
            setNowLoadingMessageDisplayFlag(1);
            fadeOut(1.0f, 1, 0);
            LoadWaitCancel(0);
        } else {
            LoadWaitCancel(1);
        }
    }
    ReleaseGame(1);
    loadScreenEnded();
}

}  // namespace gamecore
