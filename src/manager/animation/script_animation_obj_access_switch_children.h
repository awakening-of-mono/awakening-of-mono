#pragma once

#include <cstdint>
#include "../geometry/layout_class_struct.h"
#include "../motion/anim_obj_def_struct.h"
#include "../../kernel/isys/isys_obj_struct.h"

namespace manager {

// Forward declarations
extern "C" {
void InitScriptAnimationObjChildren(uint64_t param1, int64_t obj, uint64_t param3);
void InitScriptAnimationObjAccessSwitchAllChild(int64_t obj, int param);
}
extern int32_t DldSysUndefSymbol;

// C++-linkage manager helpers used by the access-switch propagation below (declared
// here so this header is self-sufficient).
void SetFogColAvailableFlag(uint8_t* fogCol, uint32_t flag);           // 0x4026B618
uint8_t* SetLayoutObjAccessSwitchThisObjOnly(uint8_t* obj, int flag);  // 0x402702b8

inline int32_t GetGeometryPointerObject(::manager::GeometryPointer* geo);  // 0x402AC8C8

// InitScriptAnimationObjAccessSwitchAllChildOff (0x40280c40): ported in src/gamecore/player/scr_start_lws.h

// Exact port of InitScriptAnimationObjAccessSwitchAllChild (PREVIEW MANAGER 0x40281060)
// Name invented: not in the binary
// UPGRADED: mods -- InitScriptAnimationObjAccessSwitchAllChild is hookable
// InitScriptAnimationObjAccessSwitchAllChild.
extern "C" inline void InitScriptAnimationObjAccessSwitchAllChild(int64_t obj, int param) {
    AOM_MOD_HOOK(InitScriptAnimationObjAccessSwitchAllChild, obj, param);
    const int32_t objI = static_cast<int32_t>(obj);
    const int32_t s3 = param;  // param2 (a1)

    ::manager::LayoutClass* lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objI)));
    int64_t parent = 0;
    if (lc->hasGeometryPointer != 0) {
        parent = GetGeometryPointerObject(&lc->geometryPointer);
    }

    // Resolve the flag value applied to obj + every child (s3 if no parent, else parent's +0x1b8).
    int32_t targetFlag;
    if (parent == 0) {
        targetFlag = s3;
    } else {
        ::manager::LayoutClass* lc2 =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parent)));
        targetFlag = lc2->collisionEnable;  // signed lb
    }

    // thisSwitched = SetLayoutObjAccessSwitchThisObjOnly(obj, targetFlag); gate the child walk on it.
    uint8_t* const thisSwitched =
        SetLayoutObjAccessSwitchThisObjOnly(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objI)), targetFlag);
    if (thisSwitched == 0) {
        return;
    }
    // geo = (*(obj+8)=='\r') ? obj+0x20 : 0;  (the binary uses 0 -> walks an empty group when not '\r')
    int32_t geo = 0;
    if (static_cast<int8_t>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(objI))->type) ==
        '\r') {
        geo = objI + 0x20;
    }
    int32_t* childGrp = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationClass>(static_cast<std::uint32_t>(geo))->animDefClass)));
    if (childGrp == nullptr || *childGrp <= 0) {
        return;
    }
    int32_t i = 0;
    int32_t off = 0;
    int32_t count = *childGrp;
    do {
        int32_t* entry = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(
            i * 8 +
            ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationClass>(static_cast<std::uint32_t>(geo))->entryObjs));
        ++i;
        int32_t child = entry[0];
        if (child == 0) {
            int32_t kindTbl =
                static_cast<int32_t>(reinterpret_cast<const ::manager::AnimationDefClass*>(childGrp)->elements);
            if (*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(kindTbl + off)) == 0x11) {
                int32_t leaf = entry[1];
                if (leaf != 0) {
                    SetFogColAvailableFlag(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(leaf)),
                                           static_cast<uint32_t>(targetFlag));
                }
            }
            childGrp = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationClass>(static_cast<std::uint32_t>(geo))
                    ->animDefClass)));
        } else {
            SetLayoutObjAccessSwitchThisObjOnly(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(child)),
                                                targetFlag);
            childGrp = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationClass>(static_cast<std::uint32_t>(geo))
                    ->animDefClass)));
        }
        count = *childGrp;
        off += 0xc;
    } while (i < count);
}
// The one caller (create_script_animation_obj.h CreateScriptAnimationObj) precedes this definition in main.cpp,
// so MSVC binds it as an external reference; the address-take emits the COMDAT.
namespace {
void (*volatile s_force_emit_un_InitScriptAnimationObjAccessSwitchAllChild)(int64_t, int) =
    &InitScriptAnimationObjAccessSwitchAllChild;
}

}  // namespace manager
