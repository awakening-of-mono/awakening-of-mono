#pragma once
#include "../player_common_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"
#include "../../../manager/geometry/layout_class_struct.h"

namespace gamecore {

// Forward declaration: clearLWSAndSetupWeapon (0x40170370)
// Defined in player_clear_lws.h
void clearLWSAndSetupWeapon(std::int32_t lwsObj, std::int32_t weaponId);

// Exact port of nico_weaponUpdateGeometry (PREVIEW GAMECORE 0x4013E0C0)
// UPGRADED: mods -- nico_weaponUpdateGeometry is hookable
inline void nico_weaponUpdateGeometry(intptr_t objData) {
    AOM_MOD_HOOK(nico_weaponUpdateGeometry, objData);
    ::manager::LayoutClass* const objDataObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<uint32_t>(objData));
    using namespace vu0;

    ::manager::UpdateLayoutClassPastSimpleGeometry(objDataObj);
    ::manager::UpdateLayoutClassParentGeometry(objDataObj, 0, 0);

    // lw (32-bit PS2 slot pointer — a float** deref reads 8 bytes on x64)
    float* quatPtr = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(objDataObj->quatPtr.addr));
    vec4f quat = load(quatPtr);

    float lenSq = quat.x * quat.x + quat.y * quat.y + quat.z * quat.z + quat.w * quat.w;
    float invLen = ::vu0::vrsqrt(1.0f, lenSq);
    quat.x *= invLen;
    quat.y *= invLen;
    quat.z *= invLen;
    quat.w *= invLen;
    store(quatPtr, quat);

    if (objDataObj->hasGeometryPointer == 0) {
        // beq -> 0x4013e138: lq All1Vector quad; sq -> lc+0x90 (16 bytes)
        float* posAddr = &objDataObj->scale[0];
        std::memcpy(posAddr, ::All1Vector, 16);
    } else {
        ::manager::GetGeometryPointerScale(&objDataObj->scale[0], &objDataObj->geometryPointer);
    }

    // j 0x4026CC98 — tail call: compose the world matrices from the slots just written.
    ::manager::UpdateLayoutClassSimpleGeometry(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objData)),
                                               gcGlobal()->gameDeltaInv);
}

// Exact port of nico_weaponstart (RETAIL GAMECORE 0x401CDCA0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B4708 -- the weapon is also hidden while its parent geometry's
// layout has bits 4..5 set in the 64-bit word at *(+0x144)+0x260
// UPGRADED: mods -- nico_weaponstart is hookable
inline void nico_weaponstart() {
    AOM_MOD_HOOK(nico_weaponstart);
    using ::kernel::ps2mem::ps2ptr;
    const std::int32_t obj = ::kernel::isysGetThisSubThread();
    ::manager::LayoutClass* const lcObj = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* const lc = reinterpret_cast<uint8_t*>(lcObj);

    while (true) {
        ::manager::LayoutClass* parent = nullptr;
        if (lcObj->hasGeometryPointer != 0) {
            const std::int32_t parentObj = ::manager::GetGeometryPointerObject(&lcObj->geometryPointer);
            parent = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj)));
        }
        bool hide = false;
        if (parent != nullptr) {
            const ::manager::DispModelClass* const rec = parent->dispBlock.get();
            hide = (rec->dispFlags & ::manager::kDispModelAnyHide) != 0;
        }
        if (hide || _omakeSelectFlagChk(7) != 0) {
            ::manager::SetLayoutObjAccessSwitch(obj, static_cast<char>(0));
        } else {
            ::manager::SetLayoutObjAccessSwitch(obj, static_cast<char>(1));
        }

        // gcGlobalVar+0x1AC.
        if (gcGlobal()->pauseGame == 0) {
            nico_weaponUpdateGeometry(reinterpret_cast<intptr_t>(lc));
            ::manager::FlushCollisionWork(obj);
        }

        ::gamecore::scrRun();
    }
}

}  // namespace gamecore
