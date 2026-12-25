#pragma once
#include "../../../kernel/math/ios_math_constants.h"
#include <cstdint>
#include "weapon_combat_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"
#include <cstring>  // std::memcpy
#include <cmath>    // std::sqrt -- 0x40173D08 sqrt.s
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../script/character_work_struct.h"
#include "../../camera/game_camera_struct.h"
#include "../../../manager/motion/motion_kind_struct.h"
#include "../../script/scr_mode_status_struct.h"

// Both bodies are global-scope `inline`.
inline int32_t get_boss_interest_position_game_camera(float* posOut, const char* gameCam);
inline int32_t get_game_camera_cur_mode(const char* gameCam);
namespace gamecore {
inline int32_t get_object_interest_mode_target_game_camera(const char* gameCam);
}
namespace manager {
inline void CharaCtrlSetOutsideScriptCtrlStatus(uint8_t* obj, int bitIndex);
}

namespace gamecore {

// Exact port of getObjectType3Flags (RETAIL GAMECORE 0x4017C2F0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401730E8 -- the 3-bit field is bits 15..17 of the word at +0x6C
// (preview: bits 0..2 of the halfword at +0x6E)
// UPGRADED: mods -- getObjectType3Flags is hookable
inline uint16_t getObjectType3Flags(int32_t objHandle) {
    AOM_MOD_HOOK(getObjectType3Flags, objHandle);
    std::int32_t obj = static_cast<std::int32_t>(::manager::GAMEUTIL_get_motion_kind(objHandle));
    if (obj != 0) {
        return static_cast<uint16_t>(
            (static_cast<uint32_t>(
                 ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(obj))->cameraFlags) >>
             15) &
            7);
    }
    return 0;
}

// Exact port of getWeaponAimTargetPos (RETAIL GAMECORE 0x40179158)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40173118 -- a camera boss-interest hit also sets the player's whistle
// status; the boss-interest fallback and the horse fallback also apply when the motion kind is 2 and the camera's
// object-interest target is 1 / 0
// UPGRADED: mods -- getWeaponAimTargetPos is hookable
inline uint32_t getWeaponAimTargetPos(std::uintptr_t outPos, int param2Raw, uint64_t param3) {
    AOM_MOD_HOOK(getWeaponAimTargetPos, outPos, param2Raw, param3);
    ::gamecore::PlayerWork* const param2 =
        ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(static_cast<std::uint32_t>(param2Raw));
    const int32_t obj = static_cast<int32_t>(param3);
    void* cameraman = get_main_cameraman();
    const char* const camera = static_cast<const char*>(get_game_camera(cameraman));
    auto motionKind = [&]() -> uint32_t {
        const std::int32_t k = static_cast<std::int32_t>(::manager::GAMEUTIL_get_motion_kind(obj));
        return k != 0 ? (static_cast<uint32_t>(
                             ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(k))
                                 ->cameraFlags) >>
                         15) &
                            7
                      : 0;
    };

    if (::get_boss_interest_position_game_camera(reinterpret_cast<float*>(outPos), camera) == 1) {
        ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)),
            static_cast<int>(::kernel::xff_import::importedRecordField(
                "ScriptCtrlDef_SCRPlayerWhistle", offsetof(::gamecore::ScriptCtrlDef, statusBit))));
        return 1;
    }
    bool tryBoss = static_cast<int>(param2->attentionHeadActFlag) == 1;
    if (!tryBoss && motionKind() == 2 && ::gamecore::get_object_interest_mode_target_game_camera(camera) == 1)
        tryBoss = true;
    if (tryBoss && GAMEUTIL_get_boss_interest_position(reinterpret_cast<uint8_t*>(outPos), 1) == 1)
        return 1;

    if (::get_game_camera_cur_mode(camera) != kGameCameraModeObjectInterest) {
        if (motionKind() != 2)
            return 0;
        if (::gamecore::get_object_interest_mode_target_game_camera(camera) != 0)
            return 0;
    }

    const std::int32_t horseObj = ::gamecore::GAMEUTIL_get_horse_obj();
    if (horseObj == 0)
        return 0;
    ::manager::LayoutClass* const playerData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horseObj)));
    const uint8_t* const horsePos = ::kernel::ps2mem::ps2ptr<uint8_t>(playerData->posPtr.addr);
    std::memcpy(reinterpret_cast<void*>(outPos), horsePos, 16);
    return 1;
}

// Exact port of rayTriangleIntersection (RETAIL GAMECORE 0x4017C328)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40173218 -- only the .rodata vector moves (0x402308D0)
// UPGRADED: mods -- rayTriangleIntersection is hookable
inline uint32_t rayTriangleIntersection(uint32_t* outIntersection, std::uintptr_t outNormal, uint64_t param3,
                                        uint32_t param4, uint64_t itemHandle) {
    AOM_MOD_HOOK(rayTriangleIntersection, outIntersection, outNormal, param3, param4, itemHandle);
    // Low-4GB arena: subItems goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_subItems = ::kernel::ps2mem::createPartition(sizeof(int32_t) * 6, 0x10);
    int32_t* const subItems = reinterpret_cast<int32_t*>(s_subItems);
    if (::manager::GetCollisionDBNext3Direct(
            subItems, reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(itemHandle))) == 0) {
        return 0;  // 0x40173274
    }

    constexpr float kOne = 1.0f;        // f22 <- 0x3F800000
    constexpr float kEps = 2e-05f;      // f21 <- 0x37A7C5AC
    constexpr float kNegEps = -2e-05f;  //        0xB7A7C5AC

    const vu0::vec4f gcVec = vu0::load(rayTriangleGcVec());

    for (int32_t subIdx = 0; subIdx < 3; ++subIdx) {  // 0x401735D8, s4 += 8
        int32_t* subItem = &subItems[subIdx * 2];
        if (subItem[0] == 0)
            continue;  // 0x40173298

        const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(subItem));
        const uint64_t flags = *::kernel::ps2mem::ps2ptr<const uint64_t>(static_cast<uint32_t>(attrAdr));
        if ((flags & ::manager::kCollisionAttrEtcMask) == ::manager::kCollisionEtcHellDangerWall)
            continue;  // 0x401732C4

        const uint8_t* plane = ::manager::GetCollisionDBPlane(reinterpret_cast<uint8_t*>(subItem));
        // 0x401732DC `c.ole.s f20,f0` with f20 = 0.0: skip unless 0.0 <= plane[1].
        if (*reinterpret_cast<const float*>(plane + 4) < 0.0f)
            continue;

        // 0x401732EC-F4: THREE arguments -- a0 = ONE 8-byte out buffer, a1 = itemHandle,
        // a2 = the sub-index.  That buffer receives BOTH vertex pointers, at +0 and +4.
        uint32_t vertPair[2];  // sp+32, sp+36
        ::manager::GetCollisionDBEdgeVertexPoint(
            vertPair, reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(itemHandle)), static_cast<int>(subIdx));

        const void* pV1 = ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(vertPair[0]));
        const void* pV2 = ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(vertPair[1]));

        // 0x40173308/0C copy the FIRST vertex into sp+48 whole (lq/sq); every later use in
        // this function reads that copy, not the pointer.
        vu0::vec4f vertA = vu0::load(pV1);  // sp+48
        vu0::vec4f q = vu0::load(pV2);
        // 0x40173318 `vsub.xyz vf5,vf5,vf6` -- xyz only, so edge.w stays the SECOND vertex's.
        vu0::vec4f edge = {q.x - vertA.x, q.y - vertA.y, q.z - vertA.z, q.w};  // sp+64

        vu0::vec4f yUnit = vu0::load(::YUnitVector);
        // 0x40173334/38 cross, then 0x4017333C `vsub.w vf7,vf7,vf7` -- the w lane ONLY.
        vu0::vec4f normal = vu0::vopmsub(vu0::vopmula(edge, yUnit), yUnit, edge);  // sp+96
        normal.w = 0.0f;

        vu0::vec4f edgePlusY = vu0::vadd_xyz(edge, gcVec);  // sp+80, 0x40173350 vadd.xyz

        ::manager::CompletePlaneD(reinterpret_cast<float*>(&normal), reinterpret_cast<const float*>(&vertA));
        // 0x40173370 `c.olt.s f20,f0` with f20 = 0.0: require 0.0 < distance.
        if (!(0.0f <
              ::manager::GetPointDistanceFromPlane(reinterpret_cast<const float*>(&normal),
                                                   reinterpret_cast<const float*>(static_cast<uintptr_t>(param3))))) {
            continue;
        }

        alignas(16) float hit[4];  // sp+112
        if (::manager::GetPlaneCrossPos(hit, reinterpret_cast<const float*>(&normal),
                                        reinterpret_cast<const float*>(static_cast<uintptr_t>(param3)),
                                        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(param4))) ==
            0) {
            continue;  // 0x40173390
        }

        vu0::vec4f hitPos = vu0::load(hit);
        vu0::vec4f toHit = {hitPos.x - vertA.x, hitPos.y - vertA.y, hitPos.z - vertA.z, hitPos.w};  // sp+128

        bool valid = false;
        for (int pass = 0; pass < 2 && !valid; ++pass) {
            const vu0::vec4f A = (pass == 0) ? edge : edgePlusY;
            const vu0::vec4f B = (pass == 0) ? edgePlusY : gcVec;

            vu0::vec4f n = vu0::vopmsub(vu0::vopmula(A, B), B, A);
            n.w = 0.0f;

            vu0::vec4f nu = vu0::vopmsub(vu0::vopmula(n, B), B, n);
            nu.w = 0.0f;
            const float u = ::vu0::ps2_div((nu.x * toHit.x + nu.y * toHit.y + nu.z * toHit.z),
                                           (nu.x * A.x + nu.y * A.y + nu.z * A.z));

            vu0::vec4f nv = vu0::vopmsub(vu0::vopmula(n, A), A, n);
            nv.w = 0.0f;
            const float v = ::vu0::ps2_div((nv.x * toHit.x + nv.y * toHit.y + nv.z * toHit.z),
                                           (nv.x * B.x + nv.y * B.y + nv.z * B.z));

            // 0x40173474/84/98 are all `c.olt.s`, i.e. STRICT: -eps < u, -eps < v, and
            // (u + v - 1.0) < eps.
            valid = (kNegEps < u) && (kNegEps < v) && ((u + v - kOne) < kEps);
        }
        if (!valid)
            continue;

        vu0::store(outIntersection, hitPos);  // 0x401735A8, full quadword
        if (outNormal != 0) {                 // 0x401735A8 `beq s8,zero`
            ::manager::GetNormalPlane(reinterpret_cast<float*>(outNormal), reinterpret_cast<const float*>(&normal));
        }
        return 1;  // 0x401735D0
    }

    return 0;  // 0x401735E4
}

// Exact port of rayTriangleIntersectionWithEdgeCheck (RETAIL GAMECORE 0x4017CC78), unnamed FUN_401738c8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401738C8 -- collision finder offsets; a surface whose attribute bits 47..53 are 0x46 also qualifies
// UPGRADED: mods -- rayTriangleIntersectionWithEdgeCheck is hookable
inline uint64_t rayTriangleIntersectionWithEdgeCheck(uint32_t param1, int* param2, int param3, uint32_t param4) {
    AOM_MOD_HOOK(rayTriangleIntersectionWithEdgeCheck, param1, param2, param3, param4);
    ::manager::CollisionFinder* const param2Obj = reinterpret_cast<::manager::CollisionFinder*>(param2);
    int32_t count = param2Obj->entryCount;  // 0x40173908
    if (param2Obj->capacity < count)
        count = param2Obj->capacity;  // 0x40173918 movn
    if (count == 0)
        return 0;  // 0x4017391C

    constexpr float kOne = 1.0f;    // f21 <- 0x3F800000
    constexpr float kEps = 2e-05f;  // f22 <- 0x37A7C5AC
    constexpr float kNegEps = -2e-05f;
    // 0x40173D90/94 `lui at,0x3dcc` / `ori at,at,0xcccc` = 0x3DCCCCCC, which is ONE ULP BELOW
    // 0.1f (0x3DCCCCCD).  Spelling it `0.1f` would be a different number.
    constexpr float kEdgeRadius = 0x1.999998p-4f;  // 0x3DCCCCCC

    const vu0::vec4f gcVec = vu0::load(rayTriangleGcVec());

    int32_t* item = reinterpret_cast<int32_t*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(param2Obj->entryArray.addr)));  // 0x40173930

    for (int32_t remaining = count - 1; remaining != -1; --remaining, item += 2) {
        if (item[0] == 0)
            continue;  // 0x40173938

        const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(item));
        const uint64_t flags = *::kernel::ps2mem::ps2ptr<const uint64_t>(static_cast<uint32_t>(attrAdr));
        if ((flags & ::manager::kCollisionAttrEtcMask) !=
                ::manager::kCollisionEtcDangerFloor &&  // 0xF800 << 20 / 0xA000 << 20
            (flags & ::manager::kCollisionAttrDpMask) !=
                ::manager::kCollisionDpSplDangerFloor)  // 0xFE00 << 38 / 0x8C00 << 38
            continue;

        // sp+48, in the low-4GB arena: GetCollisionDBLastPointOnCurrentPlane takes it as a word.
        static thread_local const std::uintptr_t s_lastPoint = ::kernel::ps2mem::createPartition(16, 0x10);
        float* const lastPoint = reinterpret_cast<float*>(s_lastPoint);  // sp+48
        ::manager::GetCollisionDBLastPointOnCurrentPlane(
            lastPoint, reinterpret_cast<uint8_t*>(item),
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(param3)));

        int32_t edgeInfo[12];  // sp+0, three 16-byte entries
        ::manager::GetCollisionDBEdgeInfo(edgeInfo, static_cast<int32_t>(reinterpret_cast<uintptr_t>(item)));

        for (int32_t s = 0; s < 3; ++s) {  // 0x40173E34, s8 += 16
            int32_t* subItem = &edgeInfo[s * 4];
            if (subItem[3] == 0)
                continue;  // 0x401739A8 `lw v0,12(s8)`

            uint32_t vertPair[2];  // sp+80, sp+84
            ::manager::GetCollisionDBEdgeVertexPoint(vertPair, reinterpret_cast<uint32_t*>(item), static_cast<int>(s));

            const void* pV1 = ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(vertPair[0]));
            const void* pV2 = ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(vertPair[1]));

            vu0::vec4f vertA = vu0::load(pV1);  // sp+96
            vu0::vec4f q = vu0::load(pV2);
            vu0::vec4f edge = {q.x - vertA.x, q.y - vertA.y, q.z - vertA.z, q.w};  // sp+112

            vu0::vec4f yUnit = vu0::load(::YUnitVector);
            vu0::vec4f normal = vu0::vopmsub(vu0::vopmula(edge, yUnit), yUnit, edge);  // sp+144
            normal.w = 0.0f;                                                           // 0x40173A04 vsub.w
            vu0::vec4f edgePlusY = vu0::vadd_xyz(edge, gcVec);                         // sp+128

            ::manager::CompletePlaneD(reinterpret_cast<float*>(&normal), reinterpret_cast<const float*>(&vertA));
            if (!(0.0f < ::manager::GetPointDistanceFromPlane(
                             reinterpret_cast<const float*>(&normal),
                             ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(param4))))) {
                continue;  // 0x40173A48
            }

            // 0x40173A5C: pA = param4, pB = the last point on the current plane.  On a miss,
            // and only when param3 != 0, 0x40173A80 retries with pB = param3.
            alignas(16) float hit[4];  // sp+160
            int crossed = ::manager::GetPlaneCrossPos(
                hit, reinterpret_cast<const float*>(&normal),
                ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(param4)), lastPoint);
            if (crossed == 0) {
                if (param3 == 0)
                    continue;  // 0x40173A70
                crossed = ::manager::GetPlaneCrossPos(
                    hit, reinterpret_cast<const float*>(&normal),
                    ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(param4)),
                    ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(param3)));
                if (crossed == 0)
                    continue;  // 0x40173A88
            }

            vu0::vec4f hitPos = vu0::load(hit);
            vu0::vec4f toHit = {hitPos.x - vertA.x, hitPos.y - vertA.y, hitPos.z - vertA.z, hitPos.w};  // sp+176

            bool valid = false;  // 0x40173AAC / 0x40173BAC
            for (int pass = 0; pass < 2 && !valid; ++pass) {
                const vu0::vec4f A = (pass == 0) ? edge : edgePlusY;
                const vu0::vec4f B = (pass == 0) ? edgePlusY : gcVec;

                vu0::vec4f n = vu0::vopmsub(vu0::vopmula(A, B), B, A);
                n.w = 0.0f;

                vu0::vec4f nu = vu0::vopmsub(vu0::vopmula(n, B), B, n);
                nu.w = 0.0f;
                const float u = ::vu0::ps2_div((nu.x * toHit.x + nu.y * toHit.y + nu.z * toHit.z),
                                               (nu.x * A.x + nu.y * A.y + nu.z * A.z));

                vu0::vec4f nv = vu0::vopmsub(vu0::vopmula(n, A), A, n);
                nv.w = 0.0f;
                const float v = ::vu0::ps2_div((nv.x * toHit.x + nv.y * toHit.y + nv.z * toHit.z),
                                               (nv.x * B.x + nv.y * B.y + nv.z * B.z));

                valid = (kNegEps < u) && (kNegEps < v) && ((u + v - kOne) < kEps);
            }
            if (!valid)
                continue;  // 0x40173CB4

            // 0x40173CAC `sq v0,64(sp)` -- the hit quad is copied to sp+64 on BOTH accepting
            // paths, and sp+64 is what the lerp below overwrites and then hands on.
            alignas(16) float work[4];  // sp+64
            vu0::store(work, hitPos);

            // 0x40173CB8/C0 REASSIGN s1/s2 to the two vertex POINTERS, and everything from
            // here reads through them rather than through the sp+96 copy.
            const vu0::vec4f vA = vu0::load(pV1);
            const vu0::vec4f vB = vu0::load(pV2);

            // 0x40173CD0 / 0x40173CEC `vmul.xz` -- x and z lanes ONLY, then `vaddbc.x.z`
            // folds z into x.  Both lengths are HORIZONTAL; y never enters the ratio.
            const vu0::vec4f dHit = vu0::vsub(vu0::load(work), vA);
            const vu0::vec4f sqHit = vu0::vmul(dHit, dHit);
            const float hitXZ = vu0::vaddbc_z(sqHit, sqHit).x;
            const vu0::vec4f dEdge = vu0::vsub(vB, vA);
            const vu0::vec4f sqEdge = vu0::vmul(dEdge, dEdge);
            const float edgeXZ = vu0::vaddbc_z(sqEdge, sqEdge).x;
            const float distRatio = kOne - ::vu0::ps2_sqrt(::vu0::ps2_div(hitXZ, edgeXZ));  // f20, 0x40173D1C

            int32_t otherEdge[4];  // sp+192
            if (::manager::GetCollisionEdgePointerOtherSideCollisionEdge(otherEdge, subItem) != 0) {
                const uint8_t* plane1 = ::manager::GetCollisionDBPlane(reinterpret_cast<uint8_t*>(item));  // 0x40173D28
                const uint8_t* plane2 =
                    ::manager::GetCollisionDBPlane(reinterpret_cast<uint8_t*>(otherEdge));  // 0x40173D34

                // 0x40173D3C-6C: the edge direction, normalised through vrsqrt.
                // sp+208: vsub.xyz keeps vB.w; 0x40173d60 vrsqrt Q,vf0w,vf7w + vmulq.xyz.
                vu0::vec4f dir = vu0::normalize3(vu0::vmove_xyz(vB, vu0::vsub(vB, vA)));

                // 0x40173D80-8C: lerp vertexA -> vertexB by distRatio, xyz only.
                //   vf8.w = 1 - distRatio ; vf5.xyz = vA.xyz*distRatio + vB.xyz*(1-distRatio)
                const vu0::vec4f vf7 = vu0::qmtc2(distRatio);
                const vu0::vec4f vf8 = vu0::vsubbc_x(vu0::VF00, vf7);  // vsubbc.w.x: w = 1 - distRatio
                const vu0::vec4f lerped = vu0::vmove_xyz(vA, vu0::vmaddbc_xyz_w(vu0::vmulabc_x(vA, vf7), vB, vf8));
                vu0::store(work, lerped);  // sp+64

                // sp+224..sp+0x16F in the low-4GB arena: ClipCollisionFinder takes the ray starts
                // and its 0x50-byte result block (sp+272) as 4-byte words.
                static thread_local const std::uintptr_t s_rays = ::kernel::ps2mem::createPartition(0x80, 0x10);
                float* const rayA = reinterpret_cast<float*>(s_rays);         // sp+224
                float* const rayB = reinterpret_cast<float*>(s_rays + 0x10);  // sp+240
                float* const rayC = reinterpret_cast<float*>(s_rays + 0x20);  // sp+256
                ::manager::charrootdyn_getEdgeEffectivityCheckRayPosition(rayA, rayB, rayC, plane1, plane2, work, &dir,
                                                                          kEdgeRadius);

                int32_t* const clipWork = reinterpret_cast<int32_t*>(s_rays + 0x30);  // sp+272
                if (::manager::ClipCollisionFinder(clipWork, rayB, reinterpret_cast<const int32_t*>(rayA),
                                                   reinterpret_cast<int32_t*>(param2)) != nullptr) {
                    continue;  // 0x40173DE4
                }
                if (::manager::ClipCollisionFinder(clipWork, rayA, reinterpret_cast<const int32_t*>(rayC),
                                                   reinterpret_cast<int32_t*>(param2)) != nullptr) {
                    continue;  // 0x40173E00
                }
            }

            ::manager::MakeGeometryPointerCollisionEdgeInfo(
                distRatio, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(param1)),
                reinterpret_cast<uint32_t*>(subItem), 0);
            return 1;  // 0x40173E20
        }
    }

    return 0;  // 0x40173E50
}

}  // namespace gamecore
