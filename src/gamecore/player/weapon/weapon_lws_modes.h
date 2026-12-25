#pragma once
#include "../../../kernel/memory/ps2_memory.h"
#include <cstdint>
#include "../../script/scr_functions_unresolved_decls.h"
#include "../../script/character_work_struct.h"

extern "C" std::int64_t _SCRSetupLWSWithTargetNodeParent(std::uint32_t animDef,  // 0x4013CC60
                                                         std::uint64_t ctx, std::uint32_t skelFocus);

namespace gamecore {

// =============================================================================
// Actual ports
// =============================================================================

// Exact port of manageWeaponLWSMode3 (PREVIEW GAMECORE 0x4016F598)
// Name invented: not in the binary
// UPGRADED: mods -- manageWeaponLWSMode3 is hookable
inline void manageWeaponLWSMode3(uint32_t targetObj) {
    AOM_MOD_HOOK(manageWeaponLWSMode3, targetObj);
    namespace X = ::kernel::xff_import;

    ::gamecore::PlayerWork* const s1Obj = reinterpret_cast<::gamecore::PlayerWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(targetObj))));  // 0x4016f5ac

    // 0x4016f5bc-0x4016f5d4: drop the owned ray/link object at +0x18.
    const uint32_t link18 = s1Obj->weaponObj.addr;
    if (link18 != 0) {  // beql -> skip when zero
        ::kernel::isysRequestDeleteObj(link18);
        s1Obj->weaponObj.addr = 0;
    }

    // 0x4016f5d8-0x4016f61c: release the +0x04 direction of the two-way link.
    const uint32_t link04 = s1Obj->lwsHandle2;
    if (link04 != 0) {
        if (s1Obj->lwsHold2 != 0) {  // bne v0,zero -> 0x4016f608
            ::kernel::isysRequestDeleteObj(link04);
        } else if (s1Obj->lwsEnd2 == 0) {  // bnel -> skip
            ::kernel::isysRequestDeleteObj(link04);
        }
        s1Obj->lwsHandle2 = 0;
        s1Obj->lwsEnd2 = 1;  // v0 = 1 on every path
        s1Obj->lwsHold2 = 0;
    }

    // 0x4016f624-0x4016f66c: release the +0x00 direction.
    const uint32_t link00 = s1Obj->lwsHandle;
    if (link00 != 0) {
        if (s1Obj->lwsHold != 0) {
            ::kernel::isysRequestDeleteObj(link00);
        } else if (s1Obj->lwsEnd == 0) {
            ::kernel::isysRequestDeleteObj(link00);
        }
        s1Obj->lwsHold = 0;
        s1Obj->lwsEnd = 1;
        s1Obj->lwsHandle = 0;
    }

    // 0x4016f670-0x4016f6bc: pick the ARROW def by aiWork+0x70, rebuild slot 0.
    const int32_t state = s1Obj->weaponType;
    uint32_t animDef;
    if (state == 4)
        animDef = X::rd32(X::resolveImport("ScriptAnimationObjDef_ARROW_START"));
    else if (state == 6)
        animDef = X::rd32(X::resolveImport("ScriptAnimationObjDef_ARROW_SOUND_START"));
    else
        animDef = X::rd32(X::resolveImport("ScriptAnimationObjDef_ARROW_EXP_START"));
    uint32_t focusDef = X::rd32(X::resolveImport("SkelFocusDef_PLAYER_HAND_A_R"));
    s1Obj->lwsHandle = static_cast<uint32_t>(::_SCRSetupLWSWithTargetNodeParent(animDef, targetObj, focusDef));

    // 0x4016f6c0-0x4016f6dc: slot 1 = the BOW def on PLAYER_HAND_A_L.
    animDef = X::rd32(X::resolveImport("ScriptAnimationObjDef_BOW_START"));
    focusDef = X::rd32(X::resolveImport("SkelFocusDef_PLAYER_HAND_A_L"));
    s1Obj->lwsHandle2 = static_cast<uint32_t>(::_SCRSetupLWSWithTargetNodeParent(animDef, targetObj, focusDef));

    // 0x4016f6e0-0x4016f700: _SCRStartLWS(handle, -1, 3, &aiWork[0x68 / 0x6c])
    _SCRStartLWS(static_cast<std::int32_t>(
                     reinterpret_cast<uintptr_t>(reinterpret_cast<void*>(static_cast<uintptr_t>(s1Obj->lwsHandle)))),
                 static_cast<uint64_t>(-1), 3,
                 static_cast<std::int32_t>(reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&s1Obj->lwsEnd))));
    _SCRStartLWS(static_cast<std::int32_t>(
                     reinterpret_cast<uintptr_t>(reinterpret_cast<void*>(static_cast<uintptr_t>(s1Obj->lwsHandle2)))),
                 static_cast<uint64_t>(-1), 3,
                 static_cast<std::int32_t>(reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&s1Obj->lwsEnd2))));

    // 0x4016f718 `0805b3dc j 0x4016cf70` with a0 = s1 — TAIL call.
    updateOmakeDisplayVisibility(reinterpret_cast<uintptr_t>(s1Obj));
}

// Exact port of manageWeaponLWSMode5 (PREVIEW GAMECORE 0x4016F720)
// Name invented: not in the binary
// UPGRADED: mods -- manageWeaponLWSMode5 is hookable
inline void manageWeaponLWSMode5(uint32_t targetObj) {
    AOM_MOD_HOOK(manageWeaponLWSMode5, targetObj);
    namespace X = ::kernel::xff_import;

    ::gamecore::PlayerWork* const s1Obj = reinterpret_cast<::gamecore::PlayerWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(targetObj))));  // 0x4016f734

    // 0x4016f744-0x4016f75c
    const uint32_t link18 = s1Obj->weaponObj.addr;
    if (link18 != 0) {
        ::kernel::isysRequestDeleteObj(link18);
        s1Obj->weaponObj.addr = 0;
    }

    // 0x4016f760-0x4016f7a4
    const uint32_t link04 = s1Obj->lwsHandle2;
    if (link04 != 0) {
        if (s1Obj->lwsHold2 != 0) {
            ::kernel::isysRequestDeleteObj(link04);
        } else if (s1Obj->lwsEnd2 == 0) {
            ::kernel::isysRequestDeleteObj(link04);
        }
        s1Obj->lwsHandle2 = 0;
        s1Obj->lwsEnd2 = 1;
        s1Obj->lwsHold2 = 0;
    }

    // 0x4016f7ac-0x4016f7f4
    const uint32_t link00 = s1Obj->lwsHandle;
    if (link00 != 0) {
        if (s1Obj->lwsHold != 0) {
            ::kernel::isysRequestDeleteObj(link00);
        } else if (s1Obj->lwsEnd == 0) {
            ::kernel::isysRequestDeleteObj(link00);
        }
        s1Obj->lwsHold = 0;
        s1Obj->lwsEnd = 1;
        s1Obj->lwsHandle = 0;
    }

    // 0x4016f7fc-0x4016f844
    const int32_t state = s1Obj->weaponType;
    uint32_t animDef;
    if (state == 4)
        animDef = X::rd32(X::resolveImport("ScriptAnimationObjDef_ARROW_LOOP"));
    else if (state == 6)
        animDef = X::rd32(X::resolveImport("ScriptAnimationObjDef_ARROW_SOUND_LOOP"));
    else
        animDef = X::rd32(X::resolveImport("ScriptAnimationObjDef_ARROW_EXP_LOOP"));
    uint32_t focusDef = X::rd32(X::resolveImport("SkelFocusDef_PLAYER_HAND_A_R"));
    s1Obj->lwsHandle = static_cast<uint32_t>(::_SCRSetupLWSWithTargetNodeParent(animDef, targetObj, focusDef));

    // 0x4016f848-0x4016f864
    animDef = X::rd32(X::resolveImport("ScriptAnimationObjDef_BOW_LOOP"));
    focusDef = X::rd32(X::resolveImport("SkelFocusDef_PLAYER_HAND_A_L"));
    s1Obj->lwsHandle2 = static_cast<uint32_t>(::_SCRSetupLWSWithTargetNodeParent(animDef, targetObj, focusDef));

    // 0x4016f868-0x4016f888: mode 5 for both slots.
    _SCRStartLWS(static_cast<std::int32_t>(
                     reinterpret_cast<uintptr_t>(reinterpret_cast<void*>(static_cast<uintptr_t>(s1Obj->lwsHandle)))),
                 static_cast<uint64_t>(-1), 5,
                 static_cast<std::int32_t>(reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&s1Obj->lwsEnd))));
    _SCRStartLWS(static_cast<std::int32_t>(
                     reinterpret_cast<uintptr_t>(reinterpret_cast<void*>(static_cast<uintptr_t>(s1Obj->lwsHandle2)))),
                 static_cast<uint64_t>(-1), 5,
                 static_cast<std::int32_t>(reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&s1Obj->lwsEnd2))));

    // 0x4016f88c-0x4016f898: v0 = 1 -> aiWork[0x75] then aiWork[0x74].
    s1Obj->lwsHold2 = 1;
    s1Obj->lwsHold = 1;

    // 0x4016f8ac `0805b3dc j 0x4016cf70` with a0 = s1 — TAIL call.
    updateOmakeDisplayVisibility(reinterpret_cast<uintptr_t>(s1Obj));
}

// Exact port of setupArrowLWSWithDirection (RETAIL GAMECORE 0x40177DB8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016F8B8 -- the right-hand ARROW_*_END LWS is no longer created, only BOW_END; character work offsets
// UPGRADED: mods -- setupArrowLWSWithDirection is hookable
inline void setupArrowLWSWithDirection(uint32_t targetObj) {
    AOM_MOD_HOOK(setupArrowLWSWithDirection, targetObj);
    using namespace vu0;
    namespace X = ::kernel::xff_import;

    ::gamecore::PlayerWork* const s1Obj = reinterpret_cast<::gamecore::PlayerWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(targetObj))));
    uint8_t* const s3 = reinterpret_cast<uint8_t*>(&s1Obj->attentionPos[0]);

    // sp+0 = normalize3(aiWork+0x30 - the IK interest point).
    alignas(16) float dirBuf[4];  // sp+0
    {
        const vec4f diff = vsub(load(s1Obj->weaponMarkerPos), load(s3));  // vsub.xyzw
        store(dirBuf, diff);                                              // sqc2 vf7,0(sp)
        const vec4f v = load(dirBuf);                                     // lqc2 vf5,0(sp)
        const float q = vrsqrt(1.0f, dot3(v, v));                         // vrsqrt Q,vf0w,vf7w
        dirBuf[0] = v.x * q;                                              // vmulq.xyz — lanes x,y,z
        dirBuf[1] = v.y * q;
        dirBuf[2] = v.z * q;
        dirBuf[3] = v.w;  // W untouched by the mask
    }

    // Release the +0x04 direction (no +0x18 block here).
    const uint32_t link04 = s1Obj->lwsHandle2;
    if (link04 != 0) {
        if (s1Obj->lwsHold2 != 0) {
            ::kernel::isysRequestDeleteObj(link04);
        } else if (s1Obj->lwsEnd2 == 0) {
            ::kernel::isysRequestDeleteObj(link04);
        }
        s1Obj->lwsHandle2 = 0;
        s1Obj->lwsEnd2 = 1;
        s1Obj->lwsHold2 = 0;
    }

    const uint32_t link00 = s1Obj->lwsHandle;
    if (link00 != 0) {
        if (s1Obj->lwsHold != 0) {
            ::kernel::isysRequestDeleteObj(link00);
        } else if (s1Obj->lwsEnd == 0) {
            ::kernel::isysRequestDeleteObj(link00);
        }
        s1Obj->lwsHold = 0;
        s1Obj->lwsEnd = 1;
        s1Obj->lwsHandle = 0;
    }

    const uint32_t animDef = X::rd32(X::resolveImport("ScriptAnimationObjDef_BOW_END"));
    const uint32_t focusDef = X::rd32(X::resolveImport("SkelFocusDef_PLAYER_HAND_A_L"));
    s1Obj->lwsHandle2 = static_cast<uint32_t>(::_SCRSetupLWSWithTargetNodeParent(animDef, targetObj, focusDef));

    _SCRStartLWS(static_cast<std::int32_t>(
                     reinterpret_cast<uintptr_t>(reinterpret_cast<void*>(static_cast<uintptr_t>(s1Obj->lwsHandle2)))),
                 static_cast<uint64_t>(-1), 4,
                 static_cast<std::int32_t>(reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&s1Obj->lwsEnd2))));

    s1Obj->lwsHold2 = 1;

    updateOmakeDisplayVisibility(reinterpret_cast<uintptr_t>(s1Obj));

    // a1 = aiWork[0x70] re-read AFTER the call, a2 = sp+0 (the normalized direction).
    SCRSetupArrow1ByPlayer2(static_cast<std::int32_t>(targetObj), static_cast<uint32_t>(s1Obj->weaponType),
                            reinterpret_cast<uint8_t*>(dirBuf), s3);
}
}  // namespace gamecore
