#pragma once
#include "boss_demo_decls.h"
#include "../stage/stage_layout_struct.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/scr_mode_status_struct.h"

// .bss+0x7460 = gLeoTorchScriptCtrlState (sect=11 reloc, addend=0x00007460).
namespace gamecore {
extern int32_t gLeoTorchScriptCtrlState;
}

// KERNEL/MANAGER imports needed by this function.
namespace kernel {
int32_t isysGetThisSubThread();
}

namespace manager {}

namespace gamecore {
uint32_t getTorchObj(uint32_t obj);
}
// _omakeGetFlagChk (retail GAMECORE 0x40115d08, preview 0x401138F8): its one body is
// gamecore::_omakeGetFlagChk, which boss_decls.h already reaches.
namespace gamecore {
void updateScriptDataSystem(uint64_t work);
}
namespace gamecore {
uint64_t nico_GetGeometryPointerAttr(void* geo);
}

// Exact port of bossControlThread (RETAIL GAMECORE 0x40161C90)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015AF98 -- the finish keys raise the request state; a 0x00400000 geometry also blocks the rebirth
// UPGRADED: mods -- bossControlThread is hookable
inline void bossControlThread(uint32_t* param1) {
    AOM_MOD_HOOK(bossControlThread, param1);
    // s8 = param1 (the boss work pointer, offset 0 has the boss ID)

    // Initial isysGetThisSubThread() call before loop @0x4015afc4
    ::kernel::isysGetThisSubThread();

    // s7 = 2 (constant loaded at 0x4015b0dc)
    const int32_t STATE_REBIRTH = 2;
    const int32_t STATE_FINISH = 1;

    // Infinite loop starting at 0x4015afe0
    while (true) {
        // Get current time
        int32_t currentTime = ::kernel::isysGetThisSubThread();  // jal @0x4015afe0

        // SCRExecBossPreProcess(*param1) -- jal @0x4015afec
        gamecore::SCRExecBossPreProcess(*param1);

        // CharaCtrlResetAllScriptCtrlStatus(currentTime) -- jal @0x4015aff4
        // Binary passes s0 (time from isysGetThisSubThread) as a0.
        // The function expects an object pointer but early-exits on invalid values.
        ::manager::CharaCtrlResetAllScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(currentTime)));

        // updateScriptDataSystem(currentTime) -- jal @0x4015affc
        gamecore::updateScriptDataSystem(static_cast<uintptr_t>(static_cast<uint32_t>(currentTime)));

        // Each check: v0 = *(&StageLayout_LEO_TORCHn), v1 = *(v0+0x48), beq v1,zero -> 0x4015b2a8
        // (0x4015b00c..0x4015b050); no test on the record word itself.
        const bool allTorchesValid =
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH0")))
                    ->loadedObj != 0 &&
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH1")))
                    ->loadedObj != 0 &&
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH2")))
                    ->loadedObj != 0 &&
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH3")))
                    ->loadedObj != 0;

        if (allTorchesValid) {
            uint32_t playerObj = static_cast<uint32_t>(::gamecore::SCRGetFirstObj(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))));

            // getTorchObj(playerObj) -- jal @0x4015b060
            uint32_t torchObj = gamecore::getTorchObj(playerObj);

            // s0 = torchObj (stored at 0x4015b070)

            // _omakeGetFlagChk(0x10) -- jal @0x4015b06c
            int64_t omakeFlag = ::gamecore::_omakeGetFlagChk(0x10);

            if (omakeFlag != 0) {
                // CharaCtrlSetScriptCtrlStatus for all 4 torch anims with finishKey
                // Each: load StageLayout_LEO_TORCHn_ANIM, get +0x48, call with finishKey +4
                // jal @0x4015b088, 0x4015b0a0, 0x4015b0b8, 0x4015b0d0
                ::manager::CharaCtrlSetScriptCtrlStatus(
                    ::kernel::ps2mem::ps2ptr<void>(::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                                                       ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                                           "StageLayout_LEO_TORCH0_ANIM")))
                                                       ->loadedObj),
                    ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                        ::kernel::xff_import::rd32(
                            ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
                        ->statusBit);
                ::manager::CharaCtrlSetScriptCtrlStatus(
                    ::kernel::ps2mem::ps2ptr<void>(::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                                                       ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                                           "StageLayout_LEO_TORCH1_ANIM")))
                                                       ->loadedObj),
                    ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                        ::kernel::xff_import::rd32(
                            ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
                        ->statusBit);
                ::manager::CharaCtrlSetScriptCtrlStatus(
                    ::kernel::ps2mem::ps2ptr<void>(::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                                                       ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                                           "StageLayout_LEO_TORCH2_ANIM")))
                                                       ->loadedObj),
                    ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                        ::kernel::xff_import::rd32(
                            ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
                        ->statusBit);
                ::manager::CharaCtrlSetScriptCtrlStatus(
                    ::kernel::ps2mem::ps2ptr<void>(::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                                                       ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                                           "StageLayout_LEO_TORCH3_ANIM")))
                                                       ->loadedObj),
                    ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                        ::kernel::xff_import::rd32(
                            ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
                        ->statusBit);
                gamecore::gLeoTorchScriptCtrlState = STATE_FINISH;  // 40161dd8
            }

            // Check if gLeoTorchScriptCtrlState == 2
            // lw v0,0(s1); bne v0,s7 @0x4015b0e4/e8
            if (gamecore::gLeoTorchScriptCtrlState == STATE_REBIRTH) {
                // CharaCtrlResetAllScriptCtrlStatus for all 4 torch anims
                // jal @0x4015b0f8, 0x4015b108, 0x4015b118, 0x4015b128
                // These pass *(layout+0x48) = animation OBJECT
                ::manager::CharaCtrlResetAllScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
                    ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH0_ANIM")))
                        ->loadedObj)));
                ::manager::CharaCtrlResetAllScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
                    ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH1_ANIM")))
                        ->loadedObj)));
                ::manager::CharaCtrlResetAllScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
                    ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH2_ANIM")))
                        ->loadedObj)));
                ::manager::CharaCtrlResetAllScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
                    ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH3_ANIM")))
                        ->loadedObj)));

                // sw zero,0(s1) @0x4015b130
                gamecore::gLeoTorchScriptCtrlState = 0;
            }

            // Check all 4 torch GetLayoutClass(...)+0x1b8 == 0
            // Each: load StageLayout_LEO_TORCHn, get +0x48, GetLayoutClass, lb +0x1b8
            // jal @0x4015b140, bne @0x4015b14c
            ::manager::LayoutClass* work0 =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                    ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH0")))
                        ->loadedObj)));
            bool allClear = (work0->collisionEnable == 0);

            if (allClear) {
                ::manager::LayoutClass* work1 =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                        ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH1")))
                            ->loadedObj)));
                allClear = (work1->collisionEnable == 0);
            }
            if (allClear) {
                ::manager::LayoutClass* work2 =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                        ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH2")))
                            ->loadedObj)));
                allClear = (work2->collisionEnable == 0);
            }
            if (allClear) {
                ::manager::LayoutClass* work3 =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
                        ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH3")))
                            ->loadedObj)));
                allClear = (work3->collisionEnable == 0);
            }

            // lw v1,0(s1); bne v1,v0(=1) @0x4015b19c/a0
            // beq s0,zero @0x4015b1a8
            if (allClear && (gamecore::gLeoTorchScriptCtrlState == STATE_FINISH) && (torchObj != 0)) {
                // GetLayoutClass(torchObj) -- jal @0x4015b1b0
                ::manager::LayoutClass* workPtr =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(torchObj)));

                // lw v1,0x124(v0); beq v1,zero @0x4015b1b8/bc
                if (workPtr->hasGeometryPointer != 0) {
                    // GetLayoutClass(torchObj) again -- jal @0x4015b1c4
                    workPtr =
                        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(torchObj)));

                    // nico_GetGeometryPointerAttr(workPtr+0xc0) -- jal @0x4015b1cc
                    uint64_t geomAttr =
                        ::gamecore::nico_GetGeometryPointerAttr(reinterpret_cast<void*>(&workPtr->geometryPointer));

                    // and v0,v0,v1; lui a0,0x0020; beq v0,a0 @0x4015b1d4-e0
                    // Mask 0x01e00000, check != 0x00200000
                    const bool blocked = (geomAttr & ::manager::kCollisionAttrEventMask) == 0x00200000 ||
                                         (::gamecore::nico_GetGeometryPointerAttr(reinterpret_cast<void*>(
                                              &::manager::GetLayoutClass(
                                                   ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(torchObj)))
                                                   ->geometryPointer)) &
                                          ::manager::kCollisionAttrEventMask) == 0x00400000;  // 40161ee8..61f00
                    if (!blocked) {
                        // CharaCtrlResetAllScriptCtrlStatus for all 4 torch anims
                        // jal @0x4015b1f0, 0x4015b204, 0x4015b218, 0x4015b22c
                        ::manager::CharaCtrlResetAllScriptCtrlStatus(
                            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
                                ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                                    ::kernel::xff_import::rd32(
                                        ::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH0_ANIM")))
                                    ->loadedObj)));
                        ::manager::CharaCtrlResetAllScriptCtrlStatus(
                            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
                                ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                                    ::kernel::xff_import::rd32(
                                        ::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH1_ANIM")))
                                    ->loadedObj)));
                        ::manager::CharaCtrlResetAllScriptCtrlStatus(
                            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
                                ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                                    ::kernel::xff_import::rd32(
                                        ::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH2_ANIM")))
                                    ->loadedObj)));
                        ::manager::CharaCtrlResetAllScriptCtrlStatus(
                            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
                                ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                                    ::kernel::xff_import::rd32(
                                        ::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH3_ANIM")))
                                    ->loadedObj)));

                        // CharaCtrlSetScriptCtrlStatus for all 4 with rebirthKey
                        // jal @0x4015b248, 0x4015b264, 0x4015b280, 0x4015b29c
                        ::manager::CharaCtrlSetScriptCtrlStatus(
                            ::kernel::ps2mem::ps2ptr<void>(
                                ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                                    ::kernel::xff_import::rd32(
                                        ::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH0_ANIM")))
                                    ->loadedObj),
                            ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                                ::kernel::xff_import::rd32(
                                    ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRTorchRebirth")))
                                ->statusBit);
                        ::manager::CharaCtrlSetScriptCtrlStatus(
                            ::kernel::ps2mem::ps2ptr<void>(
                                ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                                    ::kernel::xff_import::rd32(
                                        ::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH1_ANIM")))
                                    ->loadedObj),
                            ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                                ::kernel::xff_import::rd32(
                                    ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRTorchRebirth")))
                                ->statusBit);
                        ::manager::CharaCtrlSetScriptCtrlStatus(
                            ::kernel::ps2mem::ps2ptr<void>(
                                ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                                    ::kernel::xff_import::rd32(
                                        ::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH2_ANIM")))
                                    ->loadedObj),
                            ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                                ::kernel::xff_import::rd32(
                                    ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRTorchRebirth")))
                                ->statusBit);
                        ::manager::CharaCtrlSetScriptCtrlStatus(
                            ::kernel::ps2mem::ps2ptr<void>(
                                ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
                                    ::kernel::xff_import::rd32(
                                        ::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH3_ANIM")))
                                    ->loadedObj),
                            ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                                ::kernel::xff_import::rd32(
                                    ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRTorchRebirth")))
                                ->statusBit);

                        // sw s7,0(s1) @0x4015b2a4
                        gamecore::gLeoTorchScriptCtrlState = STATE_REBIRTH;
                    }
                }
            }
        }

        // Post-process section at 0x4015b2a8
        // isysGetThisSubThread() -- jal @0x4015b2a8
        ::kernel::isysGetThisSubThread();

        // SCRExecBossPostProcess(*param1) -- jal @0x4015b2b0
        gamecore::SCRExecBossPostProcess(*param1);

        // scrRunM(1) -- jal @0x4015b2b8
        ::gamecore::scrRunM(1);

        // beq zero,zero,0x4015afe0 @0x4015b2c0 -- loop back
    }
}

// Exact port of SCRLeoArmorBroken (RETAIL GAMECORE 0x401622F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B6E0 -- a1 is the retail startPairedLWSResources
// UPGRADED: mods -- SCRLeoArmorBroken is hookable
inline void SCRLeoArmorBroken(void* selfObj) {
    AOM_MOD_HOOK(SCRLeoArmorBroken, selfObj);
    ::manager::RequestCharacterMotionShiftFunc(
        selfObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::startPairedLWSResources));
}
