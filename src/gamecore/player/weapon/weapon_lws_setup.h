#pragma once
#include "weapon_combat_decls.h"
#include <cstdint>
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../script/character_work_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../../manager/animation/skel_focus_def_struct.h"
#include "../weapon_list_struct.h"
#include "../../stage/stage_layout_struct.h"

namespace gamecore {

extern int DldSysUndefSymbol;

namespace player_start_re {
void configureSightControlParams(std::uint32_t obj, std::uint32_t aiwork);
}
extern void updateOmakeDisplayVisibility(uintptr_t aiWork);

// Exact port of setupWeaponLWSMode3Simple (PREVIEW GAMECORE 0x4016FA98)
// Name invented: not in the binary
// UPGRADED: mods -- setupWeaponLWSMode3Simple is hookable
//   LWS management for weapon. Sets weapon ID to 5, clears existing LWS state, sets up single LWS slot at +0x60 with mode 3.
inline void setupWeaponLWSMode3Simple(std::int32_t param1) {
    AOM_MOD_HOOK(setupWeaponLWSMode3Simple, param1);
    uint64_t aiWorkPtr = static_cast<uint64_t>(reinterpret_cast<intptr_t>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1)))));
    int aiWork = static_cast<int>(aiWorkPtr);
    ::gamecore::PlayerWork* const aiWorkObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(static_cast<std::uint32_t>(aiWork));
    int* lwsSlot1 = reinterpret_cast<int*>(&aiWorkObj->lwsHandle);
    int lwsSlot2Val;

    // Check flag at +0x78
    if (static_cast<int>(aiWorkObj->weaponObj.addr) == 0) {
        lwsSlot2Val = static_cast<int>(aiWorkObj->lwsHandle2);
    } else {
        ::kernel::isysRequestDeleteObj(static_cast<int>(aiWorkObj->weaponObj.addr));
        aiWorkObj->weaponObj.addr = 0;
        lwsSlot2Val = static_cast<int>(aiWorkObj->lwsHandle2);
    }

    // Process lwsSlot2Val state
    if (lwsSlot2Val == 0) {
        lwsSlot2Val = *lwsSlot1;
    } else {
        if (static_cast<char>(aiWorkObj->lwsHold2) == 0) {
            if (static_cast<int>(aiWorkObj->lwsEnd2) == 0) {
                ::kernel::isysRequestDeleteObj(lwsSlot2Val);
            }
        } else {
            ::kernel::isysRequestDeleteObj(lwsSlot2Val);
        }
        aiWorkObj->lwsHandle2 = 0;
        aiWorkObj->lwsEnd2 = 1;
        aiWorkObj->lwsHold2 = 0;
        lwsSlot2Val = *lwsSlot1;
    }

    // Process lwsSlot1 state
    if (lwsSlot2Val != 0) {
        if (static_cast<char>(aiWorkObj->lwsHold) == 0) {
            if (static_cast<int>(aiWorkObj->lwsEnd) == 0) {
                ::kernel::isysRequestDeleteObj(lwsSlot2Val);
            }
        } else {
            ::kernel::isysRequestDeleteObj(lwsSlot2Val);
        }
        aiWorkObj->lwsHold = 0;
        aiWorkObj->lwsEnd = 1;
        *lwsSlot1 = 0;
    }

    aiWorkObj->weaponType = 5;

    namespace X = ::kernel::xff_import;
    uint64_t newHandle = static_cast<uint64_t>(_SCRSetupLWSWithTargetNodeParent(  // 4016fb88
        X::rd32(X::resolveImport("ScriptAnimationObjDef_HARPOON_START")),
        static_cast<std::uint64_t>(static_cast<std::uint32_t>(param1)),
        X::rd32(X::resolveImport("SkelFocusDef_PLAYER_HAND_A_R"))));
    aiWorkObj->lwsHandle = static_cast<int>(newHandle);

    _SCRStartLWS(newHandle, -1, 3, aiWork + offsetof(::gamecore::PlayerWork, lwsEnd));

    updateOmakeDisplayVisibility(aiWorkPtr);
}

// Exact port of setupArrowLWSSimple (RETAIL GAMECORE 0x4017BD78), unnamed FUN_4017bd78
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016FCF8 -- both LWS slots are only released, no LWS is created; character work offsets (SCRHarpoonLoopEnd forms the retail address)
// UPGRADED: mods -- setupArrowLWSSimple is hookable
inline void setupArrowLWSSimple(std::int32_t param1) {
    AOM_MOD_HOOK(setupArrowLWSSimple, param1);
    using namespace vu0;
    uint8_t* const s1 = reinterpret_cast<uint8_t*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1))));
    ::gamecore::PlayerWork* const s1Obj = reinterpret_cast<::gamecore::PlayerWork*>(s1);
    uint8_t* const s2 = reinterpret_cast<uint8_t*>(&s1Obj->attentionPos[0]);

    alignas(16) float dirBuf[4];  // sp+0
    {
        const vec4f diff = vsub(load(s1Obj->weaponMarkerPos), load(s2));
        store(dirBuf, diff);
        const vec4f v = load(dirBuf);
        const float q = vrsqrt(1.0f, dot3(v, v));
        dirBuf[0] = v.x * q;
        dirBuf[1] = v.y * q;
        dirBuf[2] = v.z * q;
        dirBuf[3] = v.w;
    }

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

    updateOmakeDisplayVisibility(reinterpret_cast<uintptr_t>(s1));

    SCRSetupArrow1ByPlayer2(param1, static_cast<uint32_t>(s1Obj->weaponType), reinterpret_cast<uint8_t*>(dirBuf), s2);
}

// Exact port of loadWeaponObjectWithRayTrace (RETAIL GAMECORE 0x40178C28)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401700F0 -- the previous torch object is deleted first, nothing is
// loaded while SH_GameObjectLEO is unlinked, and the load record is StageLayout_TORCH_FALL_ANIM's
// UPGRADED: mods -- loadWeaponObjectWithRayTrace is hookable
// UNRECOVERABLE: the host import table returns 0 for an unlinked import where the PS2 linker leaves the address of
// DldSysUndefSymbol.  CHOICE: 0 counts as unlinked too -- tie-breaker: both mean the module is absent.
inline void loadWeaponObjectWithRayTrace(std::int32_t param1) {
    AOM_MOD_HOOK(loadWeaponObjectWithRayTrace, param1);
    namespace X = ::kernel::xff_import;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t obj = static_cast<uint32_t>(param1);
    ::gamecore::PlayerWork* const aiWork = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj)))));
    uint32_t* const torchSlot = &aiWork->torchObj.addr;
    if (*torchSlot != 0) {
        ::kernel::isysRequestDeleteObj(static_cast<int>(*torchSlot));
        *torchSlot = 0;
    }
    const uint32_t leo = X::resolveImport("SH_GameObjectLEO");
    if (leo == 0 || leo == static_cast<uint32_t>(DldSysUndefSymbol))
        return;

    const uint32_t recCell = X::resolveImport("StageLayout_TORCH_FALL_ANIM");
    const uint32_t rec = X::rd32(recCell);
    const float* const f = ps2ptr<float>(rec);
    const StageLayout* const layout = ps2ptr<const StageLayout>(rec);
    // pos/scale/rot and nodePos/nodeQuat reach loadObj as 32-bit words in the record: PS2-addressable.
    static thread_local const std::uintptr_t s_vecs = ::kernel::ps2mem::createPartition(80, 0x10);
    float* const pos = reinterpret_cast<float*>(s_vecs);  // sp+128 (built at sp+144)
    float* const scale = pos + 4;                         // sp+96
    float* const rot = pos + 8;                           // sp+112
    pos[0] = f[12];
    pos[1] = f[13];
    pos[2] = f[14];
    pos[3] = 1.0f;
    scale[0] = -f[6];
    scale[1] = f[7];
    scale[2] = -f[8];
    scale[3] = 1.0f;
    ::kernel::GetQuaternionByDegEulerYXZ(rot, f[9], -f[10], f[11]);

    // The loadObj record at sp+0 (fields 0x00..0x38).
    alignas(16) uint32_t params[16] = {};
    params[1] = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(scale));
    params[2] = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(rot));
    params[3] = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(pos));
    params[4] = layout->useCameraTarget;
    {
        const uint32_t ref = rec + static_cast<uint32_t>(offsetof(StageLayout, focusSkeletonRef));
        const uint32_t packed = X::rd32(ref);
        const uint32_t back = packed & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t owner = back ? X::rd32(ref - back) : 0u;
        uint32_t res = 0;
        if (owner != 0 && owner != static_cast<uint32_t>(DldSysUndefSymbol))
            res = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(owner)->dataAdrs +
                  ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(owner)->type->recordSize;
        params[5] = res;
    }
    params[6] = __builtin_bit_cast(uint32_t, layout->cameraEyeDistance);
    params[7] = layout->unused_44;
    params[11] = 1;
    params[12] = layout->initialMotionStartTime;

    float* const nodeQuat = pos + 12;  // sp+80
    float* const nodePos = pos + 16;   // sp+64
    ::manager::GetMotionNodeQuaternionPos(
        nodeQuat, nodePos, ps2ptr<uint8_t>(obj),
        static_cast<int32_t>(
            X::importedRecordField("SkelFocusDef_PLAYER_SWORD", offsetof(::manager::SkelFocusDef, focusNode))),
        1);

    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(ps2ptr<uint8_t>(obj));
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<uint8_t>(obj));
    alignas(16) uint8_t rayBuffer[80];  // sp+160
    if (::manager::ClipCollisionFinder(rayBuffer, ps2ptr<const float>(lc->posPtr.addr), nodePos,
                                       &cc->collisionFinderCount) != nullptr) {
        ::manager::LayoutClass* const lc2 = ::manager::GetLayoutClass(ps2ptr<uint8_t>(obj));
        std::memcpy(nodePos, ps2ptr<uint8_t>(lc2->posPtr.addr), 16);
    }

    params[0] = cell::kernel::ZeroPoint;  // ZeroPoint (KERNEL .data, a DATA import)
    params[1] = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(nodePos));
    params[2] = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(nodeQuat));
    params[4] = 1;
    params[6] = __builtin_bit_cast(uint32_t, 5.0f);

    extern int32_t loadObj_linkimpl(uint32_t objRefPtr, uint32_t* charDefPtr, uint32_t pool, uint32_t linkGroup,
                                    uint32_t geo, uint32_t mode);
    *torchSlot = static_cast<uint32_t>(loadObj_linkimpl(X::rd32(recCell) + 4, params, ::kernel::rootPtn,
                                                        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                                                            &gcGlobal()->rootScriptGroup)) /* gcGlobalVar+0x280 */,
                                                        0u, 4u));
}

// Exact port of clearLWSForPickupWeapon (RETAIL GAMECORE 0x40179000)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401704C0 -- character class offsets
// UPGRADED: mods -- clearLWSForPickupWeapon is hookable
//   For weapon ID 9 (pickup), clears LWS at +0x78, resolves two packed object references from globals
//   at +0x14 and +0x18, and stores the resolved pointers in the two class weapon-script slots.
inline void clearLWSForPickupWeapon(std::int32_t param1) {
    AOM_MOD_HOOK(clearLWSForPickupWeapon, param1);
    ::gamecore::PlayerWork* aiWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(static_cast<std::uint32_t>(reinterpret_cast<intptr_t>(
            GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(param1))))));

    // Only process if current weapon is 9 (pickup)
    if (aiWork->weaponType != ::gamecore::kWeaponTorch) {
        return;
    }

    loadWeaponObjectWithRayTrace(param1);

    if (static_cast<int>(aiWork->weaponObj.addr) == 0) {
        return;
    }

    // Clear LWS at +0x78
    if (static_cast<int>(aiWork->weaponObj.addr) != 0) {
        ::kernel::isysRequestDeleteObj(static_cast<int>(aiWork->weaponObj.addr));
        aiWork->weaponObj.addr = 0;
    }

    const uint8_t* weaponListBase = ::kernel::ps2mem::ps2ptr<const uint8_t>(
        static_cast<std::uint32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("WeaponList_HAND"))));
    // 0x4017055c and 0x401705cc  `lw v1,12180(v0)` with lui v0,0x4003 -- reloc
    // name='DldSysUndefSymbol', a VALUE load at both sites (see the note in
    // loadWeaponObjectWithRayTrace above).
    const int NULL_MARKER = DldSysUndefSymbol;
    ::manager::CharacterClass* entityData =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(param1)))));

    // Resolve first packed object reference at WeaponList_HAND value +0x14
    uint32_t* ref1Ptr = &reinterpret_cast<WeaponList*>(const_cast<uint8_t*>(weaponListBase))->scriptSwitch0Ref.word;
    uint32_t packed1 = *ref1Ptr;
    uint32_t offset1 = packed1 & ::kernel::ps2mem::kBackRefOffsetMask;
    int resolved1 = 0;

    if (offset1 != 0) {
        int base1 = *reinterpret_cast<int*>(reinterpret_cast<intptr_t>(ref1Ptr) - offset1);
        if (base1 != 0 && base1 != NULL_MARKER) {
            resolved1 =
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base1))->dataAdrs) +
                ((packed1 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base1))
                                         ->type->recordSize);
        }
    }
    entityData->scriptSwitches[0] = resolved1;

    // Resolve second packed object reference at global +0x18
    entityData = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(param1)))));
    uint32_t* ref2Ptr = &reinterpret_cast<WeaponList*>(const_cast<uint8_t*>(weaponListBase))->scriptSwitch1Ref.word;
    uint32_t packed2 = *ref2Ptr;
    uint32_t offset2 = packed2 & ::kernel::ps2mem::kBackRefOffsetMask;
    int resolved2 = 0;

    if (offset2 != 0) {
        int base2 = *reinterpret_cast<int*>(reinterpret_cast<intptr_t>(ref2Ptr) - offset2);
        if (base2 != 0 && base2 != NULL_MARKER) {
            resolved2 =
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base2))->dataAdrs) +
                ((packed2 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base2))
                                         ->type->recordSize);
        }
    }
    entityData->scriptSwitches[1] = resolved2;
}
}  // namespace gamecore
