#pragma once

#include "../../kernel/memory/ps2_memory.h"
#include "../stage/stage_layout_struct.h"
#include "gcmaingp_task_decl.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../script/scr_mode_status_struct.h"

namespace gamecore {
extern int32_t gLeoTorchScriptCtrlState;

inline void torchObjRelease(void*);

// Exact port of extinguishTorchAndRelease (RETAIL GAMECORE 0x40162390), unnamed FUN_40162390
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B780 -- the same 39 instructions at the retail address
// UPGRADED: mods -- extinguishTorchAndRelease is hookable
// Each import is read twice per use (`lw v0,0(&sym)` then `lw a0,0x48(v0)`) and the ScriptCtrlDef
// record is reloaded per call, so nothing is hoisted.
inline void extinguishTorchAndRelease() {
    AOM_MOD_HOOK(extinguishTorchAndRelease);
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    ::manager::SetLayoutObjAccessSwitch(
        ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH0")))->loadedObj,
        static_cast<char>(1));                                  // 401623b0
    gLeoTorchScriptCtrlState = 1;                               // 401623cc, .bss+0x7460
    void* obj = reinterpret_cast<void*>(static_cast<uintptr_t>(::gamecore::SCRGetFirstObj(
        static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));  // gcGlobalVar+0x2B0
    torchObjRelease(obj);
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH1_ANIM")))
                ->loadedObj),
        ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
            ->statusBit);
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH2_ANIM")))
                ->loadedObj),
        ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
            ->statusBit);
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH3_ANIM")))
                ->loadedObj),
        ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
            ->statusBit);  // 40162424 j
}

// Exact port of extinguishTorch1AndRelease (RETAIL GAMECORE 0x40162430), unnamed FUN_40162430
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B820 -- the same 39 instructions at the retail address
// UPGRADED: mods -- extinguishTorch1AndRelease is hookable
inline void extinguishTorch1AndRelease() {
    AOM_MOD_HOOK(extinguishTorch1AndRelease);
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    ::manager::SetLayoutObjAccessSwitch(
        ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH1")))->loadedObj,
        static_cast<char>(1));
    gLeoTorchScriptCtrlState = 1;
    void* obj = reinterpret_cast<void*>(static_cast<uintptr_t>(
        ::gamecore::SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));
    torchObjRelease(obj);
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH0_ANIM")))
                ->loadedObj),
        ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
            ->statusBit);
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH2_ANIM")))
                ->loadedObj),
        ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
            ->statusBit);
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH3_ANIM")))
                ->loadedObj),
        ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
            ->statusBit);
}

// Exact port of extinguishTorch2AndRelease (RETAIL GAMECORE 0x401624D0), unnamed FUN_401624d0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B8C0 -- the same 39 instructions at the retail address
// UPGRADED: mods -- extinguishTorch2AndRelease is hookable
inline void extinguishTorch2AndRelease() {
    AOM_MOD_HOOK(extinguishTorch2AndRelease);
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    ::manager::SetLayoutObjAccessSwitch(
        ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH2")))->loadedObj,
        static_cast<char>(1));
    gLeoTorchScriptCtrlState = 1;
    void* obj = reinterpret_cast<void*>(static_cast<uintptr_t>(
        ::gamecore::SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));
    torchObjRelease(obj);
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH0_ANIM")))
                ->loadedObj),
        ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
            ->statusBit);
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH1_ANIM")))
                ->loadedObj),
        ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
            ->statusBit);
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH3_ANIM")))
                ->loadedObj),
        ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
            ->statusBit);
}

// Exact port of extinguishTorch3AndRelease (RETAIL GAMECORE 0x40162570), unnamed FUN_40162570
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B960 -- the same 39 instructions at the retail address
// UPGRADED: mods -- extinguishTorch3AndRelease is hookable
inline void extinguishTorch3AndRelease() {
    AOM_MOD_HOOK(extinguishTorch3AndRelease);
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    ::manager::SetLayoutObjAccessSwitch(
        ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH3")))->loadedObj,
        static_cast<char>(1));
    gLeoTorchScriptCtrlState = 1;
    void* obj = reinterpret_cast<void*>(static_cast<uintptr_t>(
        ::gamecore::SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));
    torchObjRelease(obj);
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH0_ANIM")))
                ->loadedObj),
        ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
            ->statusBit);
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH1_ANIM")))
                ->loadedObj),
        ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
            ->statusBit);
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(rd32(resolveImport("StageLayout_LEO_TORCH2_ANIM")))
                ->loadedObj),
        ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport("ScriptCtrlDef_SCRLeoTorchFinish")))
            ->statusBit);
}

}  // namespace gamecore
