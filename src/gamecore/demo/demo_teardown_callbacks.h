#pragma once
#include "../../debug/debug_hooks_backend.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "demo_common_decls.h"
#include "../stage/stage_layout_struct.h"
#include "../../manager/character/script_class_struct.h"

namespace gamecore {

// Exact port of cleanupDemoAndPauseGame (RETAIL GAMECORE 0x4016F380)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401651A8 -- demo_op1's own call now: no pause, motion shift or control change; the two lists only after a skip
// UPGRADED: mods -- cleanupDemoAndPauseGame is hookable
inline void cleanupDemoAndPauseGame(uint64_t unusedCtx, uint32_t* demoWords) {
    AOM_MOD_HOOK(cleanupDemoAndPauseGame, unusedCtx, demoWords);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t* const kActorCells[3] = {&GameObject_BIRD_B_DEMO, &GameObject_GIRL_B, &GameObject_OP1_LEAF};
    for (const uint32_t* const cell : kActorCells) {
        SetCharacterObjDemoMotionMode(0, ps2ptr<::gamecore::GameObject>(*cell)->loadedObj, 0, 0);
        ::manager::ScriptCharacterClass* aw = ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(
            static_cast<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(
                ps2ptr<uint8_t>(static_cast<uint32_t>(ps2ptr<::gamecore::GameObject>(*cell)->loadedObj))))));
        aw->externalControl = 0;
    }
    if (op1DemoSkipped() != 0) {
        const uint32_t scale = 0x41200000;  // 10.0f
        for (const uint32_t list :
             {static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)),
              static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))}) {
            SetCharacterObjDemoMotionMode(scale, static_cast<uint32_t>(::gamecore::SCRGetFirstObj(list)), 0, 0);
            ::manager::ScriptCharacterClass* aw = ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(
                static_cast<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(
                    ps2ptr<uint8_t>(static_cast<uint32_t>(::gamecore::SCRGetFirstObj(list)))))));
            aw->externalControl = 0;
        }
    }
    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(
        reinterpret_cast<std::uintptr_t>(reinterpret_cast<void*>(static_cast<uintptr_t>(demoWords[1])))));
    FinishDemoCameraOrient(reinterpret_cast<void*>(static_cast<uintptr_t>(demoWords[0])));
    demoManEnd(reinterpret_cast<GameObject*>(static_cast<uintptr_t>(g_demoStarterOp1))->loadedObj);
    ReleaseGame(1);
}

// Exact port of cleanupDemo2AndReleaseGame (RETAIL GAMECORE 0x4016FAD8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401659E8 -- ends the ADPCM sequence, no motion shift or control change, the five demo birds join, the second list is gone
// UPGRADED: mods -- cleanupDemo2AndReleaseGame is hookable
inline void cleanupDemo2AndReleaseGame(uint64_t unusedCtx, uint32_t* demoWords) {
    AOM_MOD_HOOK(cleanupDemo2AndReleaseGame, unusedCtx, demoWords);
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;

    endingflowEndAdpcmSeq(static_cast<uint32_t>(gDemoOp2Skipped));
    PauseGame(1);
    if (gDemoOp2Skipped != 0) {
        fadeOut(0.39999998f, 1, 0);  // f12 = 0x3ECCCCCC
        setNowLoadingMessageDisplayFlag(1);
    }

    static const char* const kActors[] = {
        "GameObject_GIRL",         "GameObject_GIRL_B",       "GameObject_GIRL_CLOTH",   "GameObject_SMOKE_MAN",
        "GameObject_SMOKE_MAN_B",  "GameObject_SMOKE_MAN_C",  "GameObject_SMOKE_MAN_D",  "GameObject_SMOKE_MAN_E",
        "GameObject_BIRD_B_DEMO",  "GameObject_BIRD_B2_DEMO", "GameObject_BIRD_B3_DEMO", "GameObject_BIRD_B4_DEMO",
        "GameObject_BIRD_B5_DEMO",
    };
    for (const char* const name : kActors) {
        const uint32_t cell = resolveImport(name);
        SetCharacterObjDemoMotionMode(0, ps2ptr<GameObject>(rd32(cell))->loadedObj, 0, 0);
        ps2ptr<::manager::ScriptCharacterClass>(reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(
                                                    ps2ptr<uint8_t>(ps2ptr<GameObject>(rd32(cell))->loadedObj))))
            ->externalControl = 0;
    }

    const uint32_t scale = 0x41200000;  // 10.0f
    SetCharacterObjDemoMotionMode(scale,
                                  static_cast<uint32_t>(::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
                                      reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))),
                                  0, 0);
    ps2ptr<::manager::ScriptCharacterClass>(
        reinterpret_cast<std::uintptr_t>(
            ::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(::gamecore::SCRGetFirstObj(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))))))))
        ->externalControl = 0;
    SetCharacterObjDemoMotionMode(scale, demoWords[2], 0, 0);
    ps2ptr<::manager::ScriptCharacterClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(demoWords[2]))))
        ->externalControl = 0;

    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(demoWords[1]));
    FinishDemoCameraOrient(reinterpret_cast<void*>(static_cast<uintptr_t>(demoWords[0])));
    SCRSetDispFlag(ps2ptr<StageLayout>(StageLayout_HOME_STOP_LWS)->loadedObj, 1);  // lw v1,0(&sym) ; lw a0,72(v1)
    SCRSetDispFlag(ps2ptr<StageLayout>(StageLayout_HOME_EFF_LWS)->loadedObj, 1);
    demoManEnd(reinterpret_cast<GameObject*>(static_cast<uintptr_t>(g_demoStarterOp2))->loadedObj);
    ::opflowOp2End(static_cast<uint32_t>(gDemoOp2Skipped));
    ReleaseGame(1);
}

// Exact port of endDemoSequence (RETAIL GAMECORE 0x401C7C30)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B12C8 -- the fade and the loading message follow opflowChkLoadStart, titleDemoFinishFlag is raised, no motion shift or control change
// UPGRADED: mods -- endDemoSequence is hookable
inline void endDemoSequence(uintptr_t unusedCtx, uint32_t* demoWords) {
    AOM_MOD_HOOK(endDemoSequence, unusedCtx, demoWords);
    using ::kernel::ps2mem::ps2ptr;
    const int loadStart = opflowChkLoadStart();
    titleDemoFinishFlag() = 1;  // titleDemoFinishFlag, the bne delay slot
    if (loadStart == 1) {
        fadeOut(0.39999998f, 1, 0);  // f12 = 0x3ECCCCCC
        setNowLoadingMessageDisplayFlag(1);
    } else if (loadStart != 2) {
        fadeOut(0.39999998f, 1, 0);
    }
    for (const uint32_t list :
         {static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)),
          static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))}) {
        SetCharacterObjDemoMotionMode(0x41200000, ::gamecore::SCRGetFirstObj(list), 0, 0);
        ps2ptr<::manager::ScriptCharacterClass>(
            reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(
                ps2ptr<uint8_t>(static_cast<uint32_t>(::gamecore::SCRGetFirstObj(list))))))
            ->externalControl = 0;
    }
    if (AOM_DBG_ON(DiagDemoscene))
        AOM_DBG_ERR("[demo-title-trace] endDemoSequence: char-reset done -> "
                    "isysRequestDeleteObj/FinishDemoCameraOrient/demoManEnd -> opflowTitleDmoeEnd(bit5)\n");
    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(demoWords[1]));
    FinishDemoCameraOrient(reinterpret_cast<void*>(static_cast<uintptr_t>(demoWords[0])));
    demoManEnd(reinterpret_cast<GameObject*>(static_cast<uintptr_t>(g_demoStarterTitle))->loadedObj);
    opflowTitleDmoeEnd();
    if (AOM_DBG_ON(DiagDemoscene))
        AOM_DBG_ERR("[demo-title-trace] opflowTitleDmoeEnd CALLED -> *(0x402097A8) bit5 set "
                    "(opEventBits now=0x%08x)\n",
                    opFlag());
}
}  // namespace gamecore
