#pragma once
#include "../math/geom_vu0_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cmath>
#include <cstring>
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "character_work_struct.h"
#include "../ai/ai_util/edit_work_init_data_struct.h"
#include "../../manager/character/control_def_rec_struct.h"
#include "scr_mode_status_struct.h"

namespace gamecore {

extern void* GetSCRCharaAIWorkPtr(void* obj);

inline void computeDistAndLocalAngle(int32_t obj, float* outDist, float* outAngle, const float* point,
                                     const float* plane);

inline uint32_t calculateSteeringRotation(float turnInput, std::uintptr_t charaObj, std::uintptr_t stateRec,
                                          std::uintptr_t controlInputAddr);

// Exact port of checkDamageThresholdAngle (RETAIL GAMECORE 0x40159A80), unnamed FUN_40159a80
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401533F8 -- held GoR/GoL picks the wall-stop side; slow turn-walk near the wall steers
// UPGRADED: mods -- checkDamageThresholdAngle is hookable
// UNRECOVERABLE: the SOURCE ORDER of the integer and float parameters.  The two
// argument pools are independent on the PS2, so f(int...,float...) and any
// interleaving of the same per-pool sequences compile to byte-identical code and
// the disassembly cannot distinguish them.  The pools are NOT independent on
// the x64 host, so the choice does change generated code.  CHOSEN AS A CHOICE:
// all ten integer/pointer parameters first, in a0,a1,a2,a3,t0,t1,t2,t3,stack,
// stack order, then the five floats in f12..f16 order.  Tie-breaker: this is the
// grouping the previous declaration of this symbol used, and its one host caller agrees.
inline int32_t checkDamageThresholdAngle(int32_t obj, const float* plane, const float* point, int32_t mode,
                                         int32_t t0_flag, int32_t* outHit, uint8_t* stateRec, uint8_t* ctrlObj,
                                         float* stk9_outDist, float* stk10_outAngle, float steerDist,
                                         float touchWallDist, float angleStopDist, float angleStopDeg,
                                         float forceStopLength) {
    AOM_MOD_HOOK(checkDamageThresholdAngle, obj, plane, point, mode, t0_flag, outHit, stateRec, ctrlObj, stk9_outDist,
                 stk10_outAngle, steerDist, touchWallDist, angleStopDist, angleStopDeg, forceStopLength);
    using namespace vu0;
    namespace xi = ::kernel::xff_import;

    const float kPi = 0x1.921fb4p+1f;          // 0x40490FDA
    const float kHalfPi = 0x1.921fb4p+0f;      // 0x3FC90FDA
    const float kDegToRad = 0x1.1df46ap-6f;    // 0x3C8EFA35
    const float kRadToDeg = 0x1.ca5dcp+5f;     // 0x42652EE0
    const float kPointThree = 0x1.333332p-2f;  // 0x3E999999

    ::gamecore::HorseWork* const horse = reinterpret_cast<::gamecore::HorseWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    ::manager::CharacterClass* const charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    *outHit = 0;
    int32_t s5_mode = mode;
    if (t0_flag == 0)
        s5_mode = 1;
    float f20 = charClass->slopeLimitAngle * kRadToDeg;
    const ::manager::AnimationClass* const ccMove = &charClass->animation;  // sp+0x20

    if (!(f20 <= std::fabs(::manager::GetPlaneSlopeDegree(plane))))
        return 0;

    const ::gamecore::HorseEditWorkInitData* const wallParams =
        ::kernel::ps2mem::ps2ptr<const ::gamecore::HorseEditWorkInitData>(horse->editData.addr);
    bool s0_fired = false;
    f20 = wallParams->addAttainAngle;
    if (s5_mode != 0)
        f20 = 0.0f;

    float sp10_dist = 0.0f;
    float sp14_angle = 0.0f;
    computeDistAndLocalAngle(obj, &sp10_dist, &sp14_angle, point, plane);
    {
        const float half = kHalfPi - f20 * kDegToRad;
        f20 = (0.0f <= sp14_angle) ? (sp14_angle - half) : (sp14_angle + half);
    }
    const float f5_dist = sp10_dist;
    *stk9_outDist = f5_dist;
    *stk10_outAngle = f20;

    uint64_t& ctrlMask =
        reinterpret_cast<uint64_t&>(reinterpret_cast<::manager::CharaControlInput*>(ctrlObj)->scriptCtrlStatus);
    auto bitOf =
        [](const char* name) {
            return static_cast<uint64_t>(1)
                   << (xi::importedRecordField(name, offsetof(::gamecore::ScriptCtrlDef, statusBit)) & 63u);
        };
    auto keyHeld = [&](const char* name) {
        return ((ctrlMask >> (xi::importedRecordField(name, offsetof(::gamecore::ScriptCtrlDef, statusBit)) & 63u)) &
                1u) != 0;
    };
    const float limit = wallParams->sidePlay;

    if (s5_mode == 0) {
        if (f5_dist < forceStopLength || kPointThree <= horse->riderlessRunTime) {
            int32_t rightSide;
            if (keyHeld("ScriptCtrlDef_SCRGoR")) {
                rightSide = 1;
            } else if (keyHeld("ScriptCtrlDef_SCRGoL")) {
                rightSide = 0;
            } else {
                const float lateral = reinterpret_cast<const ::manager::CharaControlInput*>(
                                          stateRec - offsetof(::manager::CharaControlInput, stickLengthSq))
                                          ->stickX;
                if (std::fabs(lateral) <= limit)
                    rightSide = (0.0f < sp14_angle) ? 1 : 0;
                else
                    rightSide = (0.0f <= lateral) ? 1 : 0;
            }
            s0_fired = true;
            ctrlMask |= bitOf(rightSide != 0 ? "ScriptCtrlDef_SCRHorseWallStopR" : "ScriptCtrlDef_SCRHorseWallStopL");
            *outHit = s0_fired;
        } else if (f5_dist <= angleStopDist) {
            const float angleNow = sp14_angle;
            const float scaled = angleStopDeg * kDegToRad;
            const float window = scaled + -kPi;
            if (angleNow <= window || kPi - scaled <= angleNow) {
                int32_t rightSide = 0;
                if (keyHeld("ScriptCtrlDef_SCRGoR")) {
                    rightSide = 1;
                } else if (!keyHeld("ScriptCtrlDef_SCRGoL")) {
                    const float lateral = reinterpret_cast<const ::manager::CharaControlInput*>(
                                              stateRec - offsetof(::manager::CharaControlInput, stickLengthSq))
                                              ->stickX;
                    const bool cond = (std::fabs(lateral) <= limit) ? (window <= angleNow) : (0.0f <= lateral);
                    if (cond)
                        rightSide = 1;
                }
                s0_fired = true;
                ctrlMask |=
                    bitOf(rightSide != 0 ? "ScriptCtrlDef_SCRHorseWallStopR" : "ScriptCtrlDef_SCRHorseWallStopL");
                *outHit = s0_fired;
            }
        }
    }

    bool checkTurnWalk = true;
    if (f5_dist <= steerDist && !s0_fired) {
        checkTurnWalk = false;
        s0_fired = true;
        if (s5_mode == 0 && f5_dist <= touchWallDist) {
            const float thr = wallParams->wallTurnDeg * kDegToRad;
            const char* touch = nullptr;
            if (thr < f20)
                touch = "ScriptCtrlDef_SCRHorseTouchWallR";
            else if (f20 < -thr)
                touch = "ScriptCtrlDef_SCRHorseTouchWallL";
            if (touch != nullptr) {
                ctrlMask |= bitOf(touch);
                *outHit = s0_fired;
            }
        }
    }
    if (checkTurnWalk && charClass->controlMode == xi::rd32(xi::resolveImport("ControlMode_HORSE_TURN_WALK")) &&
        ccMove->animationFrame * ccMove->invMotionStretchRatio < 10.0f && f5_dist <= steerDist + 1.0f && !s0_fired) {
        s0_fired = true;
    }

    if (s0_fired) {
        alignas(16) float forwardXZ[4];
        {
            const vec4f vf4 = load(charClass->rootQuaternion);
            const vec4f vf5sq = vmul(vf4, vf4);
            vec4f vf6r = vmr32(vf4);
            const vec4f vf7 = vmul(vf6r, vf4);
            vf6r = vmr32(vf6r);
            const vec4f vf8 = vmul(vf6r, vf4);

            vec4f vf6 = VF00;
            vf6.z = VF00.z - vf5sq.x;  // vsubbc.z.x
            vf6.z = vf6.z - vf5sq.y;   // vsubbc.z.y
            vf6.y = vf7.y + vf7.w;     // vaddbc.y.w
            vf6.x = vf8.x - vf8.y;     // vsubbc.x.y
            vf6.w = VF00.w - VF00.w;
            vec4f vf5 = vf5sq;
            vf5.w = VF00.w + VF00.w;
            vf6.x = vf6.x * vf5.w;  // vmulbc.xyz.w
            vf6.y = vf6.y * vf5.w;
            vf6.z = vf6.z * vf5.w;
            vf6.z = vf6.z + VF00.w;  // vaddbc.z.w
            store(forwardXZ, vf6);
            forwardXZ[1] = 0.0f;

            vec4f vf5n = load(forwardXZ);
            vec4f vf7n = vf5n;
            vf7n.x = vf5n.x * vf5n.x;
            vf7n.y = vf5n.y * vf5n.y;
            vf7n.z = vf5n.z * vf5n.z;
            float acc_w = VF00.w * vf7n.x;
            acc_w = acc_w + VF00.w * vf7n.y;
            vf7n.w = acc_w + VF00.w * vf7n.z;
            const float q = vrsqrt(VF00.w, vf7n.w);
            vf5n.x = vf5n.x * q;
            vf5n.y = vf5n.y * q;
            vf5n.z = vf5n.z * q;
            store(forwardXZ, vf5n);
        }
        const float atanXZ = ::kernel::iosGetATan2fExact(forwardXZ[0], forwardXZ[2]);
        horse->targetHeading = ::gamecore::adjustAnglePI(atanXZ + f20);
        (void)calculateSteeringRotation(f20, static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj)),
                                        reinterpret_cast<std::uintptr_t>(stateRec),
                                        reinterpret_cast<std::uintptr_t>(ctrlObj));
    }

    if (t0_flag == 0) {
        std::memcpy(&horse->targetHeading, reinterpret_cast<const void*>(&damageAngleNoHeading()), 4);
    }
    return s0_fired;
}

inline uint64_t nico_GetGeometryPointerAttr(void*);
// Exact port of checkDamageThresholdAngleWithRecheck (PREVIEW GAMECORE 0x40153B28)
// Name invented: not in the binary
// UPGRADED: mods -- checkDamageThresholdAngleWithRecheck is hookable
inline int32_t checkDamageThresholdAngleWithRecheck(
    int32_t objHandle,  // a0 -> passed through to every checkDamageThresholdAngle call
    void* p1,           // a1 -> used only when rawFlag1==0 && rawFlag0!=0
    uint8_t* p2,        // a2 -> used only when rawFlag1!=0: point at +0 (16B), dirVec at +16
    void* geo,          // a3 -> nico_GetGeometryPointerAttr target; also +0x40 quad, GetGeometryPointerSurfacePlane arg
    int32_t rawFlag0,   // t0 -> dual-purpose selector (see the two branches below)
    int32_t rawFlag1,   // t1 -> selects the p2-struct path (!=0) or the p1/rawFlag0 path (==0)
    int32_t deepVerifyFlag,  // t2 -> if 0 and no hit yet, skip the nico_GetGeometryPointerAttr recheck
    uint8_t* stateRec,       // t3 -> checkDamageThresholdAngle's stateRec (+8 saved/restored here)
    uint8_t* ctrlObj,        // stack arg 9  -> checkDamageThresholdAngle's ctrlObj (+0x1C0 saved/restored)
    float* outDist,          // stack arg 10 -> checkDamageThresholdAngle's stk9_outDist
    float* outAngle,         // stack arg 11 -> checkDamageThresholdAngle's stk10_outAngle
    float steerDist, float touchWallDist, float angleStopDist, float angleStopDeg, float forceStopLength) {
    AOM_MOD_HOOK(checkDamageThresholdAngleWithRecheck, objHandle, p1, p2, geo, rawFlag0, rawFlag1, deepVerifyFlag,
                 stateRec, ctrlObj, outDist, outAngle, steerDist, touchWallDist, angleStopDist, angleStopDeg,
                 forceStopLength);
    // same local-extern precedent as

    // 0x40153ba0/ba4 (function entry): save the ORIGINAL stateRec+8 / ctrlObj+0x1C0, before any
    // checkDamageThresholdAngle call can modify them.
    const float entryStateField = reinterpret_cast<const ::manager::CharaControlInput*>(
                                      stateRec - offsetof(::manager::CharaControlInput, stickLengthSq))
                                      ->stickX;
    const uint64_t entryCtrlMask =
        reinterpret_cast<uint64_t&>(reinterpret_cast<::manager::CharaControlInput*>(ctrlObj)->scriptCtrlStatus);

    int32_t hitFlag = 0;
    int32_t firstResult = 0;
    float scratch[4];

    if (rawFlag1 != 0) {
        // 0x40153bb8..0x40153be4: mode=0, point=p2[0..15] (copied), dirVec=p2+16 (in place).
        std::memcpy(scratch, p2, 16);
        const bool t0Flag = rawFlag1 == 1;
        firstResult = checkDamageThresholdAngle(objHandle, reinterpret_cast<const float*>(p2 + 16), scratch, 0, t0Flag,
                                                &hitFlag, stateRec, ctrlObj, outDist, outAngle, steerDist,
                                                touchWallDist, angleStopDist, angleStopDeg, forceStopLength);
    } else if (rawFlag0 != 0) {
        // 0x40153bfc..0x40153c4c: mode=0, point=*(p1+64) (copied), dirVec=GetGeometryPointerSurfacePlane(p1).
        std::memcpy(scratch, static_cast<uint8_t*>(p1) + 64, 16);
        const float* dirVec =
            ::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(p1));
        const bool t0Flag = rawFlag0 == 1;
        firstResult =
            checkDamageThresholdAngle(objHandle, dirVec, scratch, 0, t0Flag, &hitFlag, stateRec, ctrlObj, outDist,
                                      outAngle, steerDist, touchWallDist, angleStopDist, angleStopDeg, forceStopLength);
    }
    // else: neither path taken (matches the binary -- s5/firstResult and hitFlag simply stay 0).

    // 0x40153c5c/60: a hit on the first call short-circuits everything below.
    if (hitFlag != 0)
        return 1;
    // 0x40153c64/68: skip the deep verify entirely when the caller didn't ask for it.
    if (deepVerifyFlag == 0)
        return (firstResult != 0) ? 1 : 0;

    // 0x40153c6c..0x40153ca8: attribute-class re-check. kAttrMask = 0xf800<<20; the two compared
    // constants are 0xc000<<18 and 0xa000<<19 (hand-verified == 0x300000000 / 0x500000000).
    constexpr uint64_t kAttrMask = ::manager::kCollisionAttrEtcMask;
    uint64_t attr = nico_GetGeometryPointerAttr(geo);
    if ((attr & kAttrMask) != ::manager::kCollisionEtcHorseAt) {
        attr = nico_GetGeometryPointerAttr(geo);
        if ((attr & kAttrMask) != ::manager::kCollisionEtcHorseAt2) {
            return (firstResult != 0) ? 1 : 0;
        }
    }

    // 0x40153cb0/b8: save the POST-first-call state (whatever the first call left behind).
    const uint64_t postFirstCtrlMask =
        reinterpret_cast<uint64_t&>(reinterpret_cast<::manager::CharaControlInput*>(ctrlObj)->scriptCtrlStatus);
    const float postFirstStateField = reinterpret_cast<const ::manager::CharaControlInput*>(
                                          stateRec - offsetof(::manager::CharaControlInput, stickLengthSq))
                                          ->stickX;

    // 0x40153cb4..0x40153cdc: a THIRD, fresh nico_GetGeometryPointerAttr call feeds the mode-1
    // call's t0_flag; then revert stateRec+8 / ctrlObj+0x1C0 to their function-ENTRY values.
    const uint64_t attr3 = nico_GetGeometryPointerAttr(geo);
    const bool classMatches = (attr3 & kAttrMask) == ::manager::kCollisionEtcHorseAt;
    reinterpret_cast<uint64_t&>(reinterpret_cast<::manager::CharaControlInput*>(ctrlObj)->scriptCtrlStatus) =
        entryCtrlMask;
    reinterpret_cast<::manager::CharaControlInput*>(stateRec - offsetof(::manager::CharaControlInput, stickLengthSq))
        ->stickX = entryStateField;

    // 0x40153ce0..0x40153d24: mode=1, point=*(geo+64) (copied), dirVec=GetGeometryPointerSurfacePlane(geo).
    std::memcpy(scratch, static_cast<uint8_t*>(geo) + 64, 16);
    const float* dirVec2 =
        ::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(geo));
    const bool t0Flag2 = classMatches;
    const int32_t secondResult =
        checkDamageThresholdAngle(objHandle, dirVec2, scratch, 1, t0Flag2, &hitFlag, stateRec, ctrlObj, outDist,
                                  outAngle, steerDist, touchWallDist, angleStopDist, angleStopDeg, forceStopLength);

    if (secondResult == 0) {
        // 0x40153d34/38: discard the second call's effects, restore the POST-first-call state.
        reinterpret_cast<uint64_t&>(reinterpret_cast<::manager::CharaControlInput*>(ctrlObj)->scriptCtrlStatus) =
            postFirstCtrlMask;
        reinterpret_cast<::manager::CharaControlInput*>(stateRec -
                                                        offsetof(::manager::CharaControlInput, stickLengthSq))
            ->stickX = postFirstStateField;
        return (firstResult != 0) ? 1 : 0;
    }
    return 2;
}

// Exact port of computeDistAndLocalAngle (RETAIL GAMECORE 0x4015AC98), unnamed FUN_40153d90
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40153D90 -- character class offsets
// UPGRADED: mods -- computeDistAndLocalAngle is hookable
inline void computeDistAndLocalAngle(int32_t obj, float* outDist, float* outAngle, const float* point,
                                     const float* plane) {
    AOM_MOD_HOOK(computeDistAndLocalAngle, obj, outDist, outAngle, point, plane);
    using namespace vu0;
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    {
        const vec4f d = vsub(load(::kernel::ps2mem::ps2ptr<uint8_t>(lc->posPtr.addr)), load(point));
        *outDist = vsqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    }
    alignas(16) float dir[4];  // sp+0x00
    std::memcpy(dir, plane, 16);
    dir[1] = 0.0f;  // 0x40153e10 sw zero,4(sp)
    {
        vec4f v = load(dir);
        const float q = vrsqrt(1.0f, v.x * v.x + v.y * v.y + v.z * v.z);
        v.x *= q;
        v.y *= q;
        v.z *= q;
        store(dir, v);
    }
    // Rotation matrix of the class quaternion, then its rigid inverse: MMI transpose with vf0 as
    // the fourth row.
    vec4f r0, r1, r2;
    {
        const vec4f q = load(cc->rootQuaternion);
        const vec4f qr = {q.y, q.z, q.x, q.w};                           // vf11
        const vec4f q2 = {qr.x + qr.x, qr.y + qr.y, qr.z + qr.z, 0.0f};  // vf10
        const vec4f sq = {qr.x * q2.x, qr.y * q2.y, qr.z * q2.z, 0.0f};  // vf13
        const vec4f acc = {qr.y * q2.z, qr.z * q2.x, qr.x * q2.y, 0.0f};
        vec4f v15 = {acc.x + q2.x * qr.w, acc.y + q2.y * qr.w, acc.z + q2.z * qr.w, 0.0f};
        vec4f v16 = {acc.x - q2.x * qr.w, acc.y - q2.y * qr.w, acc.z - q2.z * qr.w, 0.0f};
        vec4f v17 = {sq.y + sq.x, sq.z + sq.y, sq.x + sq.z, 0.0f};
        v15 = {v15.y, v15.z, v15.x, 0.0f};
        vec4f v14 = {1.0f - v17.x, 1.0f - v17.y, 1.0f - v17.z, 0.0f};
        v17 = vmove_yz(v17, v14);
        v14 = vmove_y(v14, v16);
        v16 = vmove_y(v16, v15);
        v15 = vmove_y(v15, v17);
        v14 = vmove_z(v14, v15);
        v15 = vmove_z(v15, v16);
        v16 = vmove_z(v16, v17);
        r0 = v14;
        r1 = v15;
        r2 = v16;
    }
    const vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
    const vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
    const vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
    const float nt = 0.0f * -1.0f;
    const vec4f c3 = {c0.x * nt + c1.x * nt + c2.x * nt, c0.y * nt + c1.y * nt + c2.y * nt,
                      c0.z * nt + c1.z * nt + c2.z * nt, 1.0f};
    const vec4f d = load(dir);
    const float lx = c0.x * d.x + c1.x * d.y + c2.x * d.z + c3.x * d.w;
    const float lz = c0.z * d.x + c1.z * d.y + c2.z * d.z + c3.z * d.w;
    *outAngle = ::kernel::iosGetATan2fExact(lx, lz);
}

}  // namespace gamecore
