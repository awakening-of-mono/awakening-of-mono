#pragma once

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../ui/scr_sprite_param_struct.h"

namespace kernel {
int32_t isysGetThisSubThread();  // kernel/thread/thread_backend.h:948
}

namespace manager {
inline void* texSearchMopByName(const char* name);
}  // 0x4022CD88
namespace manager {
uint32_t SpriteMenuIsFadeCheckAllLayer(uint8_t*);                      // manager/sprite/sprite_menu_setters.h:101
float texAnimationOne(int32_t, float, float);                          // manager/tex/tex_animation_one.h
void SpriteMenuSetDispFlagAll(int32_t menu, int32_t param);            // manager/sprite/script_sprite_obj.h:663
inline void SpriteMenuSetSelectMenuId(uint8_t* obj, uint32_t menuId);  // manager/sprite/sprite_menu_setters.h
inline int32_t initScriptSpriteMenuObj(uint32_t pool, uint32_t scriptDef, uint32_t work, uint32_t a3, uint32_t t0,
                                       uint32_t t1);
}

namespace gamecore {
extern void _SCRStartSpriteMenuAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);

void scrRun();
int gcCreateScriptObj(void* entry, void* parent, int stackSize, int workSize, int unused, int priority, void* ctx);

extern void sheetMgrLoadSegmentIndex(int param1, int segment, int* outStatus);
extern uint32_t* g_stageDataBase;  // &SH_StageDataDEFAULT (runtime-linked)
// Name invented: not in the binary
inline int32_t& mcScriptBusy() {
    return mcLoadScriptBusy();
}
extern "C" int32_t sheetFsLanguageCode;

extern "C" ::manager::SpriteMenuClass* GetSpriteMenuClass(uintptr_t ctx);  // MANAGER 0x4028E148
void ScrSpriteParamSetup(void* frame, void* work);                         // GAMECORE 0x401A7148 (VOID, 16-byte copy)
inline void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* params, void* callbackArg);  // GAMECORE 0x401BB448

extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work, float deltaTime);
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);

inline bool optionsUiEnabled();                                            // ui/options_ui_backend.h
inline void bootFirstStartScreen(std::uint32_t self, std::uintptr_t cls);  // ui/boot_screens_backend.h

// Exact port of chooseLangScript (RETAIL GAMECORE 0x40140D40)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013BA80 -- the real PAL menu: EU layer, cursor from systemConfLang
// UPGRADED: options_ui -- the first-start screen (ui/boot_screens_backend.h) runs with every layer hidden instead
// UPGRADED: mods -- chooseLangScript is hookable
// The CHOOSE_LANGUAGE sprite-menu script; its callback (0x40141660) writes the chosen code and stops the loop.
inline void chooseLangScript(uint64_t work) {
    AOM_MOD_HOOK(chooseLangScript, work);
    namespace pm = ::kernel::ps2mem;
    const uint32_t self = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
    const uintptr_t cls = reinterpret_cast<uintptr_t>(GetSpriteMenuClass(self));
    ::manager::SpriteMenuClass* const clsObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(static_cast<std::uint32_t>(cls));
    // sp+0..15 the ScrSpriteParam frame, sp+16 the running flag the callback clears (a PS2 word).
    const uintptr_t sp = ::kernel::ps2mem::createPartition(32, 0x10);
    ::gamecore::ScrSpriteParam* const frame = reinterpret_cast<::gamecore::ScrSpriteParam*>(sp);
    uint32_t* const running = reinterpret_cast<uint32_t*>(sp + 16);
    *running = 1;
    ScrSpriteParamSetup(frame, reinterpret_cast<void*>(static_cast<uintptr_t>(work)));
    ::manager::SpriteMenuSetDispFlagAll(static_cast<int32_t>(self), 0);
    if (optionsUiEnabled()) {
        bootFirstStartScreen(self, cls);
    } else {
        SpriteMenuSetDispFlag(self, 0, 1);
        const uintptr_t layer = SpriteMenuGetLayerNoByHash(
            self, ::kernel::MakeStrHashValue(pm::ps2ptr<const char>(cell::gamecore::strEu)));  // "EU"
        SpriteMenuSetDispFlag(self, layer, 1);
        SpriteMenuSetLayer(self, layer);
        uint32_t cursor;
        switch (::kernel::platform::systemConfLang()) {  // the menu order is EN FR DE IT ES
        case ::kSysLangFrench:
            cursor = 1;
            break;
        case ::kSysLangGerman:
            cursor = 2;
            break;
        case ::kSysLangItalian:
            cursor = 3;
            break;
        case ::kSysLangSpanish:
            cursor = 4;
            break;
        default:
            cursor = 0;
            break;
        }
        ::manager::SpriteMenuSetDefaultSelectMenu(pm::ps2ptr<uint8_t>(self), static_cast<int>(layer), cursor);
        while (*running != 0) {
            aomcc_spriteMenu_execPost(
                clsObj->postFunc, self, 1,
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::chooseLangMenuCallback),
                static_cast<uint32_t>(reinterpret_cast<uintptr_t>(running)), gcGlobal()->systemDelta);
            aomcc_spriteMenu_execDraw(clsObj->drawFunc, self);
            if (*running == 0)
                ::manager::SpriteMenuSetDispFlagAll(static_cast<int32_t>(self), 0);
            scrRun();
        }
    }
    while (::manager::SpriteMenuIsFadeCheckAllLayer(pm::ps2ptr<uint8_t>(self)) != 0) {
        aomcc_spriteMenu_execPost(clsObj->postFunc, self, 0, 0, 0, gcGlobal()->systemDelta);
        aomcc_spriteMenu_execDraw(clsObj->drawFunc, self);
        scrRun();
    }
    bootLanguageChosen() = 1;
    ScrSpriteParamEnd(frame, reinterpret_cast<void*>(static_cast<uintptr_t>(1)));
}

// Exact port of chooseLangMenuCallback (RETAIL GAMECORE 0x40141660)
// Name invented: not in the binary
// UPGRADED: mods -- chooseLangMenuCallback is hookable
// chooseLangScript's pad-event callback: a decide on item idx stores its 1-based language code.
inline void chooseLangMenuCallback(uintptr_t obj, uint32_t* running, uint64_t flags, intptr_t idx) {
    AOM_MOD_HOOK(chooseLangMenuCallback, obj, running, flags, idx);
    static constexpr int32_t kCode[5] = {1, 2, 4, 5, 3};  // the jump table at 0x4022F780
    if ((flags & 1u) == 0 || static_cast<uint64_t>(idx) >= 5u)
        return;
    *running = 0;
    selectLanguage() = kCode[idx];
}

// Exact port of bootMemoryCardSaveScript (PREVIEW GAMECORE 0x40160980):
// UPGRADED: mods -- bootMemoryCardSaveScript is hookable
inline void bootMemoryCardSaveScript(void* savePoint) {
    AOM_MOD_HOOK(bootMemoryCardSaveScript, savePoint);
    if (mcScriptBusy() == 0) {
        mcScriptBusy() = 1;  // 0x401609b0 sw 1,0(t2)

        // The sp+0 completion cell, in the low-4GB arena: the busy guard keeps one waiter at a
        // time, so one block serves across the scrRun yields.
        static thread_local const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(16, 0x10);
        int* const completionCell = reinterpret_cast<int*>(s_status);
        *completionCell = 0;  // 0x401609c8 delay slot: sw zero,0(sp)
        _SCRStartSpriteMenuAnim(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_SAVE")), 0,
            nullptr, completionCell, 0, savePoint);

        // Wait for completion
        while (*completionCell == 0) {  // 0x401609cc/0x401609e0 lw v0,0(sp)
            ::gamecore::scrRun();       // 0x401609d8
        }

        mcScriptBusy() = 0;  // 0x401609ec sw zero,-24464(s0)
    }
}

// Exact port of bootMemoryCardSaveScriptNoBlock (PREVIEW GAMECORE 0x40160A00):
// UPGRADED: mods -- bootMemoryCardSaveScriptNoBlock is hookable
inline void bootMemoryCardSaveScriptNoBlock(void* savePoint) {
    AOM_MOD_HOOK(bootMemoryCardSaveScriptNoBlock, savePoint);
    if (mcScriptBusy() == 0) {  // same 0x4020A070 gate (0x40160a0c)
        mcScriptBusy() = 1;
        // 0x40160a20/28: the WORD at the sect=0 DATA import ScriptSpriteMenuObjDef_SPRITE_SAVE.
        _SCRStartSpriteMenuAnim(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_SAVE")), 0,
            nullptr, nullptr, 0, savePoint);
        mcScriptBusy() = 0;
    }
}

// Exact port of bootprogressivecheck (RETAIL GAMECORE 0x40193E28)
// UPGRADED: mods -- bootprogressivecheck is hookable
inline void bootprogressivecheck(void* doneFlag) {
    AOM_MOD_HOOK(bootprogressivecheck, doneFlag);
    // 40193e34 a3 = a0 -> p4 ; 40193e38 a0 = *(the def import) -> p1 ; a1/a2/t0/t1 = 0.
    _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                "ScriptSpriteMenuObjDef_SPRITE_BOOT_PROGRESSIVE_ALERT")),
                            0, nullptr, doneFlag, 0,
                            nullptr);  // 40193e50 tail j
}

inline void _optionWorkSet(int32_t index, int32_t value);  // ui/option.h

// Exact port of progressiveAlertMenuCallback (RETAIL GAMECORE 0x40193A18)
// Name invented: not in the binary
// UPGRADED: mods -- progressiveAlertMenuCallback is hookable
// progressive_check_script's pad-event callback. work: +0 running, +4 confirm stage, +8/+0xC timers.
inline void progressiveAlertMenuCallback(uintptr_t obj, uint32_t* work, uint64_t flags, intptr_t idx) {
    AOM_MOD_HOOK(progressiveAlertMenuCallback, obj, work, flags, idx);
    namespace pm = ::kernel::ps2mem;
    const int setAspect =
        static_cast<int>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setAspect));
    if ((flags & 1u) == 0)
        return;
    if (work[1] == 0) {
        if (idx == 0) {
            if (::kernel::getProgressiveMode() != 1) {
                ::kernel::getGSState().progressive = true;
                _optionWorkSet(6, 1);
                ::graphFrameBufferReInitializeRequest(setAspect);
                scrRun();
            }
            ::SpriteMenuSetDispFlag(obj, 0, 0);
            ::SpriteMenuSetDispFlag(obj, 1, 1);
            ::SpriteMenuSetLayer(obj, 1);
            work[1] = 1;
            *reinterpret_cast<float*>(&work[2]) = gcGlobal()->systemTime;
            *reinterpret_cast<float*>(&work[3]) = gcGlobal()->systemTime;
        } else if (idx == 1) {
            _optionWorkSet(6, 0);
            ::graphFrameBufferReInitializeRequest(setAspect);
            work[0] = 0;
        }
    } else if (work[1] == 1) {
        if (idx == 0) {
            if (::kernel::getProgressiveMode() != 0) {
                ::kernel::getGSState().progressive = false;
                _optionWorkSet(6, 0);
                ::graphFrameBufferReInitializeRequest(setAspect);
                scrRun();
            }
            ::SpriteMenuSetDispFlag(obj, 1, 0);
            ::SpriteMenuSetDispFlag(obj, 0, 1);
            ::SpriteMenuSetLayer(obj, 0);
            ::manager::SpriteMenuSetSelectMenuId(reinterpret_cast<uint8_t*>(obj), 1u);
            work[1] = 0;
            *reinterpret_cast<float*>(&work[3]) = (gcGlobal()->systemTime - 3.0f) + 1.0f;
        } else if (idx == 1) {
            work[0] = 0;
            work[1] = 0;
        }
    }
}

// Exact port of progressive_check_script (RETAIL GAMECORE 0x40193BF8)
// UPGRADED: mods -- progressive_check_script is hookable
// The SPRITE_BOOT_PROGRESSIVE_ALERT coroutine: layer 0 asks, layer 1 confirms; an unconfirmed switch
// reverts after 10 seconds.
inline void progressive_check_script(void* work) {
    AOM_MOD_HOOK(progressive_check_script, work);
    namespace pm = ::kernel::ps2mem;
    const uint32_t self = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));

    // sp+0..15 the callback's work block (from the template 0x40231E58), sp+16 the ScrSpriteParam
    // frame: PS2 words, since the class POST stores the block's address.
    const uintptr_t sp = pm::createPartition(32, 0x10);
    uint32_t* const block = reinterpret_cast<uint32_t*>(sp);
    ::gamecore::ScrSpriteParam* const frame = reinterpret_cast<::gamecore::ScrSpriteParam*>(sp + 16);
    const uint32_t* const tmpl = pm::ps2ptr<const uint32_t>(cell::gamecore::progressiveCheckBlock);
    for (int i = 0; i < 4; ++i)
        block[i] = tmpl[i];
    *frame = {};

    ScrSpriteParamSetup(frame, work);
    _optionWorkSet(6, 0);
    ::SpriteMenuSetDispFlag(self, 0, 1);
    ::SpriteMenuSetLayer(self, 0);
    ::manager::SpriteMenuSetSelectMenuId(pm::ps2ptr<uint8_t>(self), 1u);

    // The store is the `beq`'s delay slot (40193cc4), so it lands even when the loop is skipped.
    *reinterpret_cast<float*>(&block[3]) = gcGlobal()->systemTime - 3.0f;

    if (block[0] != 0) {
        const float kThree = 3.0f;
        float now = gcGlobal()->systemTime;
        for (;;) {
            const uint32_t expired = (kThree <= now - *reinterpret_cast<float*>(&block[3])) ? 1u : 0u;

            if (static_cast<int32_t>(block[1]) == 1 && 10.0f < now - *reinterpret_cast<float*>(&block[2])) {
                if (::kernel::getProgressiveMode() != 0) {
                    ::kernel::getGSState().progressive = false;
                    _optionWorkSet(6, 0);
                    ::graphFrameBufferReInitializeRequest(static_cast<int>(
                        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setAspect)));
                    scrRun();
                }
                ::SpriteMenuSetDispFlag(self, 1, 0);
                ::SpriteMenuSetDispFlag(self, 0, 1);
                ::SpriteMenuSetLayer(self, 0);
                ::manager::SpriteMenuSetSelectMenuId(pm::ps2ptr<uint8_t>(self), 1u);
                block[1] = 0;
                *reinterpret_cast<float*>(&block[3]) = (gcGlobal()->systemTime - kThree) + 1.0f;
            }

            aomcc_spriteMenu_execPost(
                cls->postFunc, self, expired | 4u,
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::progressiveAlertMenuCallback),
                static_cast<uint32_t>(sp), gcGlobal()->systemDelta);
            aomcc_spriteMenu_execDraw(cls->drawFunc, self);
            scrRun();

            if (block[0] == 0)
                break;
            now = gcGlobal()->systemTime;
        }
    }

    ScrSpriteParamEnd(frame, reinterpret_cast<void*>(static_cast<uintptr_t>(1)));
}

// Exact port of languageMenuLoad (RETAIL GAMECORE 0x4011CD30)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401199E0 -- the language menu is segment 0x763
// UPGRADED: mods -- languageMenuLoad is hookable
inline void languageMenuLoad() {
    AOM_MOD_HOOK(languageMenuLoad);
    const std::uintptr_t statusCell = ::kernel::ps2mem::createPartition(
        0x10, 0x10);  // the 0(sp) slot, one per call; low-4GB arena: a PS2 word in the sheet request
    int* const status = reinterpret_cast<int*>(statusCell);

    sheetMgrLoadSegmentIndex(static_cast<int>(reinterpret_cast<uintptr_t>(g_stageDataBase)), 0x763, status);
    while (1 < static_cast<uint32_t>(status[0] - 0xdeaf)) {
        ::gamecore::scrRun();
    }
}

// Sprite-menu class POST (cls+0x28) / DRAW (cls+0x2C) word dispatch -- link/link_bridges.h.
extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work, float deltaTime);
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);

// Exact port of nowLoadingScript (RETAIL GAMECORE 0x40162A80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015BA30 -- the class POST/DRAW words are +0x24/+0x28
// UPGRADED: mods -- nowLoadingScript is hookable
inline void nowLoadingScript() {
    AOM_MOD_HOOK(nowLoadingScript);
    uint64_t ctx = static_cast<uint64_t>(::kernel::isysGetThisSubThread());
    ::manager::SpriteMenuClass* spriteMenu = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(static_cast<uintptr_t>(ctx)))));

    const uint32_t loadingTexNameAddr = cell::gamecore::strLoading;
    uintptr_t texHandle = reinterpret_cast<uintptr_t>(::manager::texSearchMopByName(
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(loadingTexNameAddr))));

    uint32_t* layerStateCell = &nowLoadingLayerState();
    *layerStateCell = 0;
    int32_t prevLayerIndex = -1;

    ::SpriteMenuSetLayer(static_cast<std::uintptr_t>(ctx), 0);
    float animSpeed = gcGlobal()->systemTime;

    while (true) {
        int32_t currentLayer = static_cast<int32_t>(*layerStateCell);

        if (prevLayerIndex != currentLayer) {
            ::manager::SpriteMenuSetDispFlagAll(static_cast<int32_t>(ctx), currentLayer);
            currentLayer = static_cast<int32_t>(*layerStateCell);
        }

        // 0x4028EF88 -> ::manager::SpriteMenuIsFadeCheckAllLayer (returns uint32_t), asked on layer 0 only.
        if (currentLayer != 0 || static_cast<int32_t>(::manager::SpriteMenuIsFadeCheckAllLayer(
                                     reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(ctx)))) != 0) {
            const float fadeSpeed = gcGlobal()->systemDelta;
            animSpeed = ::manager::texAnimationOne(static_cast<int32_t>(texHandle), animSpeed, fadeSpeed);
        }

        // 0x40162b2c / 0x40162b40: f12 = gcGlobalVar+0x170 on both paths into the POST call.
        aomcc_spriteMenu_execPost(spriteMenu->postFunc, static_cast<std::uint32_t>(ctx), 0, 0, 0,
                                  gcGlobal()->systemDelta);
        aomcc_spriteMenu_execDraw(spriteMenu->drawFunc, static_cast<std::uint32_t>(ctx));

        // 0x40162B6C, the delay slot of `jal scrRun`: read before the yield, so a raise made
        // during it is seen as a change on the next pass.
        prevLayerIndex = static_cast<int32_t>(*layerStateCell);
        scrRun();
    }
}

// Host bookkeeping after the create (rule 4(b)): link/bridges/host_entry_frontend_scene_flow.h.
void aom_spriteMenuAnimHostBind(std::uint8_t* menuObj, std::uint32_t* work);

// Exact port of _SCRStartSpriteMenuAnim (PREVIEW GAMECORE 0x401A70A0):
// UPGRADED: mods -- _SCRStartSpriteMenuAnim is hookable
inline void _SCRStartSpriteMenuAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6) {
    AOM_MOD_HOOK(_SCRStartSpriteMenuAnim, p1, p2, p3, p4, p5, p6);
    const uint32_t kRootPtn = ::kernel::rootPtn;

    uint32_t* work =
        static_cast<uint32_t*>(::kernel::iosMallocAlign(static_cast<::kernel::Partition>(kRootPtn), 16u, 16u));
    if (work != nullptr) {
        ::gamecore::ScrSpriteParam* const rec = reinterpret_cast<::gamecore::ScrSpriteParam*>(work);
        rec->endCallback = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p3));  // 0x401a70f4
        rec->doneCell = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p4));     // 0x401a70fc
        rec->runCell = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p5));      // 0x401a7104
        rec->argCell = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p6));      // 0x401a710c
    }

    // 0x401a713c: j 0x0007ec00 (initScriptSpriteMenuObj) with a0=rootPtn, a1=p1(def),
    // a2=work, a3=p2, t0=9(prio), t1=0.  Its CreateScriptSpriteMenuObj sizes the object's own
    // partition for menuUISetup's allocations, which are freed with the object.
    uint8_t* menuObj = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(
        ::manager::initScriptSpriteMenuObj(kRootPtn, p1, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(work)),
                                           static_cast<uint32_t>(p2), 9u, 0u))));
    aom_spriteMenuAnimHostBind(menuObj, work);
}

// Exact port of ntscPalMenuCallback (RETAIL GAMECORE 0x40140F70)
// Name invented: not in the binary
// UPGRADED: mods -- ntscPalMenuCallback is hookable
// chooseNTSCorPALScript's pad-event callback. work: +0 running, +4/+8/+0xC the three layers, +0x10 stage,
// +0x14 the confirm timer. Stage 0 switches the display mode as the cursor moves, before any decide.
inline void ntscPalMenuCallback(uintptr_t obj, uint32_t* work, uint64_t flags, intptr_t idx) {
    AOM_MOD_HOOK(ntscPalMenuCallback, obj, work, flags, idx);
    const int setAspect =
        static_cast<int>(::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setAspect));
    int& displayMode = ::kernel::platform::getKernelPlatform().vintr.displayMode;
    uint8_t* const menu = reinterpret_cast<uint8_t*>(obj);
    const int32_t stage = static_cast<int32_t>(work[4]);
    if (stage == 0) {
        if (idx == 0) {
            if (displayMode != 1) {
                displayMode = 1;
                ::graphFrameBufferReInitializeRequest(setAspect);
            }
        } else if (idx == 1) {
            if (displayMode != 0) {
                displayMode = 0;
                work[4] = 1;
                ::SpriteMenuSetDispFlag(obj, work[1], 0);
                ::SpriteMenuSetDispFlag(obj, work[2], 1);
                ::SpriteMenuSetLayer(obj, work[2]);
                ::manager::SpriteMenuSetDefaultSelectMenu(menu, static_cast<int>(work[2]), 1u);
            }
        }
        if ((flags & 1u) != 0)
            work[0] = 0;
    } else if (stage == 1) {
        if ((flags & 1u) == 0)
            return;
        if (idx == 0) {
            work[4] = 2;
            work[5] = 0;
            ::SpriteMenuSetDispFlag(obj, work[2], 0);
            ::SpriteMenuSetDispFlag(obj, work[3], 1);
            ::SpriteMenuSetLayer(obj, work[3]);
            ::manager::SpriteMenuSetDefaultSelectMenu(menu, static_cast<int>(work[3]), 0u);
            displayMode = 0;
            ::graphFrameBufferReInitializeRequest(setAspect);
        } else if (idx == 1) {
            displayMode = 1;
            ::SpriteMenuSetDispFlag(obj, work[2], 0);
            ::SpriteMenuSetDispFlag(obj, work[1], 1);
            ::manager::SpriteMenuSetDefaultSelectMenu(menu, static_cast<int>(work[1]), 0u);
            work[4] = 0;
            ::SpriteMenuSetLayer(obj, work[1]);
        }
    } else if (stage == 2) {
        if ((flags & 1u) != 0) {
            if (idx == 0) {
                ::manager::SpriteMenuSetDefaultSelectMenu(menu, static_cast<int>(work[1]), 1u);
                work[0] = 0;
            } else if (idx == 1) {
                ::manager::SpriteMenuSetDefaultSelectMenu(menu, static_cast<int>(work[1]), 0u);
                displayMode = 1;
                ::graphFrameBufferReInitializeRequest(setAspect);
                ::SpriteMenuSetDispFlag(obj, work[3], 0);
                work[4] = 0;
                ::SpriteMenuSetDispFlag(obj, work[1], 1);
                ::SpriteMenuSetLayer(obj, work[1]);
            }
        } else if ((flags & 2u) != 0) {
            displayMode = 1;
            ::graphFrameBufferReInitializeRequest(setAspect);
            ::SpriteMenuSetDispFlag(obj, work[3], 0);
            work[4] = 0;
            ::manager::SpriteMenuSetDefaultSelectMenu(menu, static_cast<int>(work[1]), 0u);
            ::SpriteMenuSetDispFlag(obj, work[1], 1);
            ::SpriteMenuSetLayer(obj, work[1]);
        }
    }
}

// Exact port of chooseNTSCorPALScript (RETAIL GAMECORE 0x40141268)
// UPGRADED: mods -- chooseNTSCorPALScript is hookable
inline void chooseNTSCorPALScript(void* work) {
    AOM_MOD_HOOK(chooseNTSCorPALScript, work);
    const std::uintptr_t self = static_cast<std::uintptr_t>(  // 40141298/a0
        static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSpriteMenuClass(self))));  // 401412a4/b4

    // sp+0..sp+23 the six-word block, sp+32 the ScrSpriteParam frame: PS2 words, since the class
    // POST stores the block's address for the callback.
    const std::uintptr_t sp = ::kernel::ps2mem::createPartition(48, 0x10);
    std::uint32_t* const block = reinterpret_cast<std::uint32_t*>(sp);
    ::gamecore::ScrSpriteParam* const frame = reinterpret_cast<::gamecore::ScrSpriteParam*>(sp + 32);
    for (int i = 0; i < 6; ++i)
        block[i] = 0;
    *frame = {};

    ::gamecore::ScrSpriteParamSetup(frame, work);  // 401412b8

    block[0] = 1;                                                             // 401412cc
    block[4] = 0;                                                             // 401412d4 (delay)
    ::manager::SpriteMenuSetDispFlagAll(static_cast<std::int32_t>(self), 0);  // 401412d0

    const char* layerName = "ENGLISH";  // 40141420 arm
    const char* itemName2 = "ENGLISH_2";
    const char* itemName3 = "ENGLISH_3";
    switch (selectLanguage()) {
    case ::kSysLangFrench:  // 401412f8
        layerName = "FRENCH";
        itemName2 = "FRENCH_2";
        itemName3 = "FRENCH_3";
        break;
    case ::kSysLangSpanish:  // 401412e4
        layerName = "SPANISH";
        itemName2 = "SPANISH_2";
        itemName3 = "SPANISH_3";
        break;
    case ::kSysLangGerman:  // 40141308
        layerName = "GERMANY";
        itemName2 = "GERMANY_2";
        itemName3 = "GERMANY_3";
        break;
    case ::kSysLangItalian:  // 40141310
        layerName = "ITALIAN";
        itemName2 = "ITALIAN_2";
        itemName3 = "ITALIAN_3";
        break;
    default:  // 40141420
        break;
    }

    block[1] = static_cast<std::uint32_t>(  // 40141320..40141340
        ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(layerName)));
    block[2] = static_cast<std::uint32_t>(  // 4014133c..4014145c
        ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(itemName2)));
    block[3] = static_cast<std::uint32_t>(  // 40141458..4014146c
        ::SpriteMenuGetLayerNoByHash(self, ::kernel::MakeStrHashValue(itemName3)));

    ::SpriteMenuSetDispFlag(self, static_cast<std::uintptr_t>(block[1]), 1);  // 4014147c
    ::SpriteMenuSetLayer(self, static_cast<std::uintptr_t>(block[1]));        // 40141488
    ::manager::SpriteMenuSetDefaultSelectMenu(                                // 401414a0
        reinterpret_cast<std::uint8_t*>(self), static_cast<int>(block[1]),
        static_cast<std::uint32_t>((::kernel::platform::displaymode() ^ 1) != 0 ? 1 : 0));  // 4014149c/a4

    // cls+0x24 UPDATE / cls+0x28 DRAW are re-read from the class on every call, as the binary
    // re-loads them (`lw v1,36(s2)` / `lw v0,40(s2)` inside both loops).

    if (block[0] != 0) {           // 401414a8/ac
        const float kTen = 10.0f;  // 401414b4/b8 f20
        for (;;) {
            if (static_cast<std::int32_t>(block[4]) == 2) {          // 401414d0/d8
                float accum = *reinterpret_cast<float*>(&block[5]);  // 401414e0
                accum += gcGlobal()->systemDelta;                    // 401414e4/e8
                *reinterpret_cast<float*>(&block[5]) = accum;        // 401414f4
                if (kTen <= accum) {                                 // 401414ec/f0
                    // 40141500 is the jal's DELAY SLOT, so the store lands first.
                    ::kernel::platform::getKernelPlatform().vintr.displayMode = 1;
                    ::graphFrameBufferReInitializeRequest(  // 401414fc
                        static_cast<int>(::kernel::name_registry::handleOf(
                            ::kernel::name_registry::fn::gamecore::setAspect)));  // 401414f8 setAspect
                    ::SpriteMenuSetDispFlag(self,                                 // 4014150c
                                            static_cast<std::uintptr_t>(block[3]), 0);
                    block[4] = 0;                               // 40141524 (delay)
                    ::manager::SpriteMenuSetDefaultSelectMenu(  // 40141520
                        reinterpret_cast<std::uint8_t*>(self), static_cast<int>(block[1]), 0u);
                    ::SpriteMenuSetDispFlag(self,  // 40141530
                                            static_cast<std::uintptr_t>(block[1]), 1);
                    ::SpriteMenuSetLayer(self,  // 4014153c
                                         static_cast<std::uintptr_t>(block[1]));
                }
            }

            const float delta = gcGlobal()->systemDelta;  // 401414dc/40141544
            aomcc_spriteMenu_execPost(                    // 4014154c
                cls->postFunc, static_cast<std::uint32_t>(self), 5,
                ::kernel::name_registry::handleOf(
                    ::kernel::name_registry::fn::gamecore::ntscPalMenuCallback),  // 40141548/54/58
                static_cast<std::uint32_t>(sp), delta);                           // 4014155c (delay)
            aomcc_spriteMenu_execDraw(cls->drawFunc,
                                      static_cast<std::uint32_t>(self));  // 40141560/64

            if (block[0] == 0) {                      // 40141570/74
                ::manager::SpriteMenuSetDispFlagAll(  // 4014157c
                    static_cast<std::int32_t>(self), 0);
            }
            ::gamecore::scrRun();  // 40141584
            if (block[0] == 0) {   // 4014158c/90
                break;
            }
        }
    }

    while (::manager::SpriteMenuIsFadeCheckAllLayer(  // 401415c8/dc
               reinterpret_cast<std::uint8_t*>(self)) != 0) {
        const float delta = gcGlobal()->systemDelta;  // 401415b0
        aomcc_spriteMenu_execPost(cls->postFunc,      // 401415a8
                                  static_cast<std::uint32_t>(self), 0, 0u, 0u, delta);
        aomcc_spriteMenu_execDraw(cls->drawFunc,  // 401415b4/b8
                                  static_cast<std::uint32_t>(self));
        ::gamecore::scrRun();  // 401415c0
    }

    // 401415f8 is the jal's DELAY SLOT: the cell is written BEFORE ScrSpriteParamEnd runs.
    bootLanguageChosen() = 1;
    ::gamecore::ScrSpriteParamEnd(frame,                                                     // 401415f4
                                  reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));  // 401415f0 a1 = 1
    bootDisplayModeFlag() = 0;                                                               // 4014162c
}

}  // namespace gamecore

#include "boot_choose_lang_script.h"
#include "../effects/blood_effect.h"

#include "../save/gstat_save.h"
// === end transitional wrapper ===
