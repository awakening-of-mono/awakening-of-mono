#pragma once

#include "player_decls.h"
#include <cstdint>
#include <cstddef>
#include <cstring>
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion (0x40032FF0) / ::ZeroPoint
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
#include "../script/scr_mode_status_struct.h"
#include "avoid_danger_cliff_work_struct.h"

namespace gamecore {
// Exact port of player_setDangerEdgeOtherSidePlanePoint (RETAIL GAMECORE 0x4017D490)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401740D0 -- the exchange's result is no longer checked (no recover
// jump), and the copy into cc+0xEF0 is gone (retail charrootdyn_setVColFindFlag makes it)
// UPGRADED: coop -- a player whom another one pushed off a ledge has no ledge on record: nothing is done with it
// UPGRADED: mods -- player_setDangerEdgeOtherSidePlanePoint is hookable
inline void player_setDangerEdgeOtherSidePlanePoint(void* obj, void* workOffset) {
    AOM_MOD_HOOK(player_setDangerEdgeOtherSidePlanePoint, obj, workOffset);
    if (::kernel::platform::coopOn() &&
        ::manager::GetGeometryPointerObject(&static_cast<::gamecore::AvoidDangerCliffWork*>(workOffset)->edgePoint) ==
            0)
        return;
    // a0 and a1 are both work+0x10.
    (void)::manager::ExchangeGeometryPointerCollisionEdgeOtherSideInfo(
        &static_cast<::gamecore::AvoidDangerCliffWork*>(workOffset)->edgePoint,
        &static_cast<const ::gamecore::AvoidDangerCliffWork*>(workOffset)->edgePoint);

    void* playerWork = reinterpret_cast<void*>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj)));
    ::manager::CharacterClass* const playerWorkObj = reinterpret_cast<::manager::CharacterClass*>(playerWork);
    ::manager::charrootdyn_setVColFindFlag(static_cast<std::uint8_t*>(playerWork),
                                           &static_cast<::gamecore::AvoidDangerCliffWork*>(workOffset)->edgePoint,
                                           0.0f);
    ::manager::charrootdyn_resetVColEdgeFindFlag(playerWorkObj);

    uint64_t hit =
        ::manager::GetGeometryPointerObject(&static_cast<::gamecore::AvoidDangerCliffWork*>(workOffset)->edgePoint);
    uint8_t* objData = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(hit))));
    int playerWorkInt = static_cast<int>(reinterpret_cast<std::uintptr_t>(playerWork));
    ::manager::CharacterClass* const playerWorkIntObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(playerWorkInt));
    ::manager::AddTwoWayLinkNext(static_cast<int32_t>(reinterpret_cast<uintptr_t>(objData + offsetof(::manager::LayoutClass, vColLinks))),
                                 playerWorkInt +
                                     static_cast<int>(offsetof(::manager::CharacterClass, vColEdgeFindLink)));

    playerWorkIntObj->vColEdgeSearch.found = 1;
    ::manager::CopyGeometryPointer(&playerWorkObj->vColEdgeSearch.geometryPointer,
                                   &static_cast<::gamecore::AvoidDangerCliffWork*>(workOffset)->edgePoint);
}

// Exact port of SetPlayerDangerEdgeOtherSidePlanePoint (RETAIL GAMECORE 0x4017B990)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172818 -- character work offsets
// UPGRADED: mods -- SetPlayerDangerEdgeOtherSidePlanePoint is hookable
inline void SetPlayerDangerEdgeOtherSidePlanePoint(void* obj) {
    AOM_MOD_HOOK(SetPlayerDangerEdgeOtherSidePlanePoint, obj);
    ::gamecore::PlayerWork* work = reinterpret_cast<::gamecore::PlayerWork*>(::gamecore::GetSCRCharaAIWorkPtr(obj));
    player_setDangerEdgeOtherSidePlanePoint(obj, reinterpret_cast<char*>(&work->avoidDangerCliffWork));
}

// Exact port of SetPlayerDangerEdgeOtherSidePlanePointWithInertiaRot (RETAIL GAMECORE 0x4017B9C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172848 -- character work offsets
// UPGRADED: mods -- SetPlayerDangerEdgeOtherSidePlanePointWithInertiaRot is hookable
inline void SetPlayerDangerEdgeOtherSidePlanePointWithInertiaRot(void* obj) {
    AOM_MOD_HOOK(SetPlayerDangerEdgeOtherSidePlanePointWithInertiaRot, obj);
    ::gamecore::PlayerWork* work = reinterpret_cast<::gamecore::PlayerWork*>(::gamecore::GetSCRCharaAIWorkPtr(obj));
    player_setDangerEdgeOtherSidePlanePoint(obj, reinterpret_cast<char*>(&work->avoidDangerCliffWork));
    ::manager::SetInertiaRotInterpMode(static_cast<uint8_t*>(obj));
}

// Exact port of SetPlayerHellDangerPoint (RETAIL GAMECORE 0x4017B9F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172880 -- character work offsets
// UPGRADED: mods -- SetPlayerHellDangerPoint is hookable
inline void SetPlayerHellDangerPoint(void* obj) {
    AOM_MOD_HOOK(SetPlayerHellDangerPoint, obj);
    ::gamecore::PlayerWork* work = reinterpret_cast<::gamecore::PlayerWork*>(::gamecore::GetSCRCharaAIWorkPtr(obj));
    player_setHellDangerPoint(
        static_cast<std::int32_t>(reinterpret_cast<intptr_t>(obj)),
        static_cast<int>(reinterpret_cast<uintptr_t>(reinterpret_cast<char*>(&work->avoidDangerCliffWork))));
}

}  // namespace gamecore

namespace kernel {
inline void SetQuaternionByAxisRotateVWithNoRegularize(float* q, int16_t angle, const float* axis);
}
namespace manager {
inline float GetTurnYAngleFromGlobalDir(const float* quat, const float* refDir);
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);
inline void GetPlaneFittingPoint(::vu0::vec4f* out, const ::vu0::vec4f& plane, const ::vu0::vec4f& point);
}  // namespace manager

namespace gamecore {

// Exact port of player_HellDangerDetect (RETAIL GAMECORE 0x4017C738)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40173628 -- a second ray pass toward the root, which turns the root to the edge
// UPGRADED: mods -- player_HellDangerDetect is hookable
inline void player_HellDangerDetect(uint32_t playerHandle, uint8_t* param2) {
    AOM_MOD_HOOK(player_HellDangerDetect, playerHandle, param2);
    ::gamecore::AvoidDangerCliffWork* const cliffWork = reinterpret_cast<::gamecore::AvoidDangerCliffWork*>(param2);
    using namespace vu0;
    using detail_vu0::vuAdd;
    using detail_vu0::vuMadd;
    using detail_vu0::vuMul;
    using ::kernel::xff_import::importedRecordField;
    using ::kernel::xff_import::resolveImport;
    using ::kernel::xff_import::rd32;

    float* const hellDangerProbe = ::hellDangerProbe();

    // Low-4GB arena: these go out as 4-byte words.
    static thread_local const std::uintptr_t s_stackTransformed = ::kernel::ps2mem::createPartition(16, 0x10);
    uint8_t* const stackTransformed = reinterpret_cast<uint8_t*>(s_stackTransformed);  // sp+32
    static thread_local const std::uintptr_t s_stackBuffer = ::kernel::ps2mem::createPartition(96, 0x10);
    uint8_t* const stackBuffer = reinterpret_cast<uint8_t*>(s_stackBuffer);  // sp+128
    alignas(16) uint8_t stackIntersection[16];                               // sp+0
    alignas(16) uint8_t stackNormal[16];                                     // sp+16
    alignas(16) uint8_t stackNegNormal[16];                                  // sp+48
    alignas(16) uint8_t stackTmp[16];                                        // sp+96

    ::manager::CharacterClass* const charClassObj =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerHandle)));
    uint8_t* const charClass = reinterpret_cast<uint8_t*>(charClassObj);

    ::manager::CharaCtrlResetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(playerHandle)),
        importedRecordField("ScriptCtrlDef_SCRPlayerHellDanger", offsetof(::gamecore::ScriptCtrlDef, statusBit)));

    // 0x3F5AE147 is one ulp below 0.855f.
    const int motionKind = static_cast<const int>(charClassObj->animation.curAnimation.addr);
    float reach = 0.25f;
    if (motionKind != 0 && (motionKind == static_cast<int>(rd32(resolveImport("PHMotionKind_PLAYER_RUN"))) ||
                            motionKind == static_cast<int>(rd32(resolveImport("PHMotionKind_PLAYER_RUN_WITH_SWORD")))))
        reach = 0.8549999594688416f;
    hellDangerProbe[2] = reach;  // 0x4017C7D8

    const uint32_t posAdr = charClassObj->layout.posPtr.addr;
    const float* const quat =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(charClassObj->layout.quatPtr.addr));
    {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(quat), r0, r1, r2);
        const vec4f p = load(hellDangerProbe);
        const vec4f r3 = vmove_w(load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(posAdr))), VF00);
        store(stackTransformed, vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(r0, p), r1, p), r2, p), r3, p));
    }

    int* const collDBBase = &charClassObj->collisionFinderCount;
    ::manager::CollisionFinder* const collDBBaseObj = reinterpret_cast<::manager::CollisionFinder*>(collDBBase);
    const uint64_t rayOrigin = reinterpret_cast<uint64_t>(cliffWork->lastPos);

    // Two passes over the collision-object list: toward the probe point, then toward the root.
    // 0x4017C8D0 / 0x4017C970 `mtc1 zero,f12` is dead: the callee zeroes its own f20.
    auto rayPass = [&](uint32_t target) -> bool {
        int count =
            (collDBBaseObj->capacity < collDBBaseObj->entryCount) ? collDBBaseObj->capacity : collDBBaseObj->entryCount;
        if (count == 0)
            return false;
        uint8_t* entry =
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(collDBBaseObj->entryArray.addr)));
        for (--count; count != -1; --count, entry += 8) {
            if (*reinterpret_cast<const uint32_t*>(entry) == 0)
                continue;
            const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(entry);
            const uint64_t flags = *::kernel::ps2mem::ps2ptr<const uint64_t>(static_cast<uint32_t>(attrAdr));
            if ((flags & ::manager::kCollisionAttrEtcMask) != ::manager::kCollisionEtcHellDangerWall)
                continue;
            if (rayTriangleIntersection(reinterpret_cast<uint32_t*>(stackIntersection),
                                        reinterpret_cast<std::uintptr_t>(stackNormal), rayOrigin, target,
                                        reinterpret_cast<uint64_t>(entry)) != 0)
                return true;
        }
        return false;
    };
    int hitKind = 0;
    if (rayPass(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stackTransformed))))
        hitKind = 1;
    else if (rayPass(posAdr))
        hitKind = 2;  // 0x4017C9A8 sll v1,v0,1
    if (hitKind == 0)
        return;

    {
        const vec4f n = load(stackNormal);
        store(stackNegNormal, vmulbc_xyz_x(n, {-1.0f, 0.0f, 0.0f, 0.0f}));  // 0x4017C9CC
    }

    if (hitKind == 2) {
        const float turn = ::manager::GetTurnYAngleFromGlobalDir(quat, reinterpret_cast<const float*>(stackNegNormal));
        const int32_t a = ps2_cvt_w_s(ps2_div(ps2_fmul(turn, 32768.0f), 180.0f));
        alignas(16) float rot[4];     // sp+80
        alignas(16) float turned[4];  // sp+64
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(rot, static_cast<int16_t>(0u - static_cast<uint32_t>(a)),
                                                             ::YUnitVector);
        store(turned, quat_mul(load(rot), load(quat)));
        ::manager::SetLayoutClassRootQuaternion(charClass, turned);  // 0x4017CA70
        ::manager::GetPlaneFittingPoint(
            reinterpret_cast<vec4f*>(stackIntersection), *reinterpret_cast<const vec4f*>(stackNormal),
            *::kernel::ps2mem::ps2ptr<const vec4f>(static_cast<std::uint32_t>(posAdr)));  // 0x4017CA80
        const vec4f n = load(stackNormal);
        const vec4f push = vmulbc_xyz_x(n, {hellDangerProbe[2], 0.0f, 0.0f, 0.0f});
        store(stackIntersection, vadd_xyz(load(stackIntersection), push));
    } else {
        const vec4f fwd = quat_axis_z(load(quat));  // sp+80
        const vec4f u = load(stackNegNormal);
        const float one = vuAdd(VF00.x, VF00.w);
        float d = vuAdd(VF00.x, vuMul(u.x, fwd.x));
        d = vuMadd(d, one, vuMul(u.y, fwd.y));
        d = vuMadd(d, one, vuMul(u.z, fwd.z));
        // 0xBECCCCCC / 0x3ECCCCCC: one ulp below -+0.4f.
        const bool glancing = (d < 0.0f) ? (-0x1.999998p-2f < d) : (d < 0x1.999998p-2f);
        if (glancing) {
            const vec4f n = load(stackNormal);
            const vec4f push = vmulbc_xyz_x(n, {0x1.999998p-4f, 0.0f, 0.0f, 0.0f});  // 0x3DCCCCCC
            store(stackIntersection, vadd_xyz(load(stackIntersection), push));
        }
        const vec4f delta = vsub(load(stackTransformed),
                                 load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(posAdr))));
        store(stackTmp, delta);  // 0x4017CBCC
        const vec4f hit = load(stackIntersection);
        store(stackIntersection, vec4f{hit.x - delta.x, hit.y - delta.y, hit.z - delta.z, hit.w});
    }

    alignas(16) uint8_t stack112[16];
    std::memcpy(stack112, stackIntersection, 16);
    std::memcpy(stackTmp, stackIntersection, 16);
    reinterpret_cast<float*>(stack112)[1] -= 1.0f;  // 0x4017CC08

    if (::manager::ClipCollisionFinder(stackBuffer, stackTmp, stack112, collDBBase) == nullptr)
        return;

    std::memcpy(cliffWork->hellDangerNormal, stackNegNormal, 16);  // 0x4017CC2C
    ::manager::CopyGeometryPointer(&cliffWork->hellDangerPoint,
                                   reinterpret_cast<::manager::GeometryPointer*>(stackBuffer));
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(playerHandle),
        importedRecordField("ScriptCtrlDef_SCRPlayerHellDanger", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
}

}  // namespace gamecore
