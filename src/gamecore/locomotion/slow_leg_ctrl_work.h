#pragma once
#include "../script/scr_functions_unresolved_decls.h"
#include <cstdint>
#include <cmath>
#include <cstring>

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../path/user_path_work_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../motion/move_ctrl_work_struct.h"
#include "../ai/perception_work_struct.h"
#include "../../manager/motion/motion_kind_struct.h"

// Callees at GLOBAL scope at their definitions.
inline float getValueInterp(float fromValue, float toValue, float total, float current);
inline void analyzeCameraDirectionVU0(uint8_t* tmpRaw);                                              // 0x401EF448
inline int32_t computeMotionRatioAndAction(uint8_t* work, int32_t finalAttain, int32_t attainExec);  // 0x401EFA60
inline void clearBaseMoveTargetRef(uint8_t* moveWork);                                               // 0x401F0F40
inline void transformAndComputeAngle(uint8_t* obj, const uint8_t* input_vec);                        // 0x401F0F48
inline void processTurnControlInput(uint8_t* obj, float input_angle, uint32_t mode);                 // 0x401F05C8
inline void setMoveModeScriptCtrlStatusSlowLeg(uint8_t* tmpWorkBytes, uint32_t moveMode);            // 0x401F0BC8
inline int32_t chkAttainExecLayout(const uint8_t* dataStruct, const uint8_t* targetPoint,
                                   const ::manager::LayoutClass* layout,
                                   const ::manager::CharacterClass* quatSource);  // 0x401DA980
inline bool getSoundBowPos(uint32_t* outPos, float (*refPos)[4]);                 // 0x4012FC30
namespace gamecore {

void updateSlowLegRootScaleRatio(uint8_t* tmpWorkBytes);
inline std::int32_t perceptionExec(std::uint64_t objectId, void* paramStruct, void* outResult, void* posTransform);
inline std::int32_t equipmentInvisibilityCloak();
inline void _initBaseMoveTmpWork(void* charaObj, uint32_t* tmpWorkWords, uint32_t* baseMoveWork, void* pathWork);
inline uint32_t _compPassagePos(uint8_t* baseMoveWork);
inline bool setLockPassageWork(int pathWorkAddr, uint16_t lock);
inline void _setAttainFlagBaseMoveWork(int32_t* moveWork, int32_t flag);  // 0x401DF508
inline void SCRCharaTurnDirectInput(uint8_t* obj, float value);
inline void analyzeMotionProperty(uint8_t* obj, uint8_t* motionKind, float* out_magnitude, float* out_ratio,
                                  float* out_angle, float playbackRate, float startFrame);
inline void analyzeMotionProperty2(uint8_t* stack_in, uint8_t* motionData, float param1, float param2, float scale,
                                   float* outVelocity, float* outRatio, float* outAngle);
inline bool SCRSetRootScaleRatio(void* obj, float scale);
inline bool SCRSetCharaRootTurnScaleRatio(float scale, void* obj);
}

namespace gamecore {

// Exact port of updatePerceptionWork (RETAIL GAMECORE 0x40222F90)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40200190 -- script control work offsets
// UPGRADED: mods -- updatePerceptionWork is hookable
inline void updatePerceptionWork(uintptr_t charaObj) {
    AOM_MOD_HOOK(updatePerceptionWork, charaObj);
    using u32 = std::uint32_t;
    using ::kernel::ps2mem::ps2ptr;

    ::gamecore::SCRDataCtrlWork* const scrWork = ::gamecore::getSCRDataCtrlWork(reinterpret_cast<void*>(charaObj));
    std::uint8_t* const perceptionBytes = scrWork->perceptionWork;
    PerceptionWork* const pw = reinterpret_cast<PerceptionWork*>(perceptionBytes);
    const SCRPerceptionParam* const perceptParam = ps2ptr<SCRPerceptionParam>(pw->param);
    ::manager::LayoutClass* const selfLayout =
        ps2ptr<::manager::LayoutClass>(static_cast<u32>(reinterpret_cast<uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charaObj))))));
    ::manager::LayoutClass* const ref = ps2ptr<::manager::LayoutClass>(pw->target);

    {
        const float* const a = ::kernel::ps2mem::ps2ptr<float>(ref->posPtr.addr);
        const float* const b = ::kernel::ps2mem::ps2ptr<float>(selfLayout->posPtr.addr);
        const ::vu0::vec4f d = ::vu0::vsub(::vu0::load(a), ::vu0::load(b));
        const ::vu0::vec4f sq = ::vu0::vmul(d, d);  // vmul.xz, then vaddbc.x.z
        pw->targetDistXZ = ::vu0::vsqrt(::vu0::vaddbc_z(sq, sq).x);
    }
    {
        const float* const a = ::kernel::ps2mem::ps2ptr<float>(ref->posPtr.addr);
        const float* const b = ::kernel::ps2mem::ps2ptr<float>(selfLayout->posPtr.addr);
        const ::vu0::vec4f d = ::vu0::vsub(::vu0::load(a), ::vu0::load(b));
        pw->targetDist = ::vu0::vsqrt(::vu0::dot3(d, d));
    }
    if (pw->param == 0u) {
        pw->lost = 0u;
        return;
    }

    alignas(16) u32 out[4] = {};  // sp+0: perceptionExec's 16-byte result
    ::gamecore::perceptionExec(static_cast<std::uint64_t>(charaObj), perceptionBytes, out,
                               ::kernel::ps2mem::ps2ptr<void>(ref->posPtr.addr));
    std::memcpy(scrWork->perceptResult, out, 16);

    if (::gamecore::equipmentInvisibilityCloak() != 0) {
        if (pw->lostTimer <= 0.0f)
            pw->lostTimer = 0.0f;
    } else {
        if (pw->seenTimer < -perceptParam->seenDelay)
            pw->seenTimer = -perceptParam->seenDelay;
        if (pw->nearTimer < -perceptParam->nearDelay)
            pw->nearTimer = -perceptParam->nearDelay;
        if (pw->lostTimer < -perceptParam->lostTime)
            pw->lostTimer = -perceptParam->lostTime;
    }

    if (out[0] == 0u && out[1] == 0u) {
        if (::getSoundBowPos(
                reinterpret_cast<u32*>(perceptionBytes),
                reinterpret_cast<float (*)[4]>(::kernel::ps2mem::ps2ptr<float>(selfLayout->posPtr.addr))) != 0) {
            const float lostTimer = pw->lostTimer;
            pw->soundTimer = perceptParam->soundHoldTime;
            pw->lostTimer = (0.0f <= lostTimer) ? 0.0f : lostTimer;
        } else {
            float t = pw->soundTimer - gcGlobal()->animeDelta;
            pw->soundTimer = t;
            if (t <= 0.0f)
                t = 0.0f;
            pw->soundTimer = t;
            if (t <= 0.0f)
                std::memcpy(pw->alertPos, pw->lastSeenPos, 16);
        }
        const float v = pw->lostTimer + gcGlobal()->animeDelta;
        pw->lostTimer = v;
        if (0.0f < v) {
            pw->seenTimer = -perceptParam->seenDelay;
            pw->nearTimer = -perceptParam->nearDelay;
        }
    } else {
        if (out[0] != 0u)
            pw->seenTimer = pw->seenTimer + gcGlobal()->animeDelta;
        if (out[1] != 0u)
            pw->nearTimer = pw->nearTimer + gcGlobal()->animeDelta;
        const float seenTimer = pw->seenTimer;
        const float nearTimer = pw->nearTimer;
        if (0.0f < seenTimer || 0.0f < nearTimer) {
            pw->lostTimer = -perceptParam->lostTime;
            std::memcpy(pw->alertPos, ps2ptr<std::uint8_t>(ref->posPtr.addr), 16);
            std::memcpy(pw->lastSeenPos, ps2ptr<std::uint8_t>(ref->posPtr.addr), 16);
            if (nearTimer <= 0.0f) {
                reinterpret_cast<u32&>(pw->nearTimer) = 0u;
            } else if (seenTimer <= 0.0f) {
                reinterpret_cast<u32&>(pw->seenTimer) = 0u;
            }
        }
    }

    if (pw->lostTimer <= 0.0f) {
        pw->soundTimer = 0.0f;
        pw->lost = 1u;
    } else {
        pw->lost = 0u;
    }
}

// Exact port of updateSlowLegCtrlWork (RETAIL GAMECORE 0x4020E6F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401EF040 -- user path work and character class offsets
// UPGRADED: mods -- updateSlowLegCtrlWork is hookable
inline void updateSlowLegCtrlWork(uintptr_t charaObj, uintptr_t slowLegWorkAddr, uintptr_t pathWorkAddr,
                                  uint32_t playerObj) {
    AOM_MOD_HOOK(updateSlowLegCtrlWork, charaObj, slowLegWorkAddr, pathWorkAddr, playerObj);
    using namespace vu0;
    using u32 = std::uint32_t;

    // HOST EQUIVALENT (32-bit-handle boundary): the 592-byte frame, the BaseMoveTmpWork at sp+0,
    // backed by the ps2mem low-4GB arena as updateFastLegCtrlWork's is.
    static thread_local std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(592, 0x40);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    float* const savedAttainRange = reinterpret_cast<float*>(sp + 0x1f0);
    ::gamecore::SlowLegTmpWork* const tmp = reinterpret_cast<::gamecore::SlowLegTmpWork*>(sp);

    using ::kernel::ps2mem::ps2ptr;

    void* const obj = reinterpret_cast<void*>(charaObj);
    std::uint8_t* const slowLegBytes = ps2ptr<std::uint8_t>(static_cast<u32>(slowLegWorkAddr));
    ::gamecore::SlowLegCtrlWork* const s2Slow = reinterpret_cast<::gamecore::SlowLegCtrlWork*>(slowLegBytes);
    std::uint8_t* const pathWork = ps2ptr<std::uint8_t>(static_cast<u32>(pathWorkAddr));
    ::gamecore::UserPathWork* const s3Obj = reinterpret_cast<::gamecore::UserPathWork*>(pathWork);

    ::gamecore::_initBaseMoveTmpWork(obj, reinterpret_cast<u32*>(sp), reinterpret_cast<u32*>(slowLegBytes), pathWork);
    tmp->playerObj = playerObj;
    tmp->slowLegCtrlWork.addr = static_cast<u32>(slowLegWorkAddr);

    // 0x401EF0A0: rotation matrix of the quaternion at *(sp+0x14)+0x460 into sp+0x20..0x5F; the
    // same VU0 sequence, word for word, as updateFastLegCtrlWork's 0x401E5C28.
    {
        const vec4f vf12 = {1.0f, 1.0f, 1.0f, 0.0f};
        const vec4f q = load(ps2ptr<::manager::CharacterClass>(tmp->base.characterClass.addr)->rootQuaternion);
        const vec4f vf11 = {q.y, q.z, q.x, q.w};
        const vec4f vf10 = {q.y + vf11.x * vf12.x, q.z + vf11.y * vf12.y, q.x + vf11.z * vf12.z, 0.0f};
        const vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
        const vec4f acc = {vf11.y * vf10.z, vf11.z * vf10.x, vf11.x * vf10.y, 0.0f};
        vec4f vf15 = {acc.x + vf10.x * vf11.w, acc.y + vf10.y * vf11.w, acc.z + vf10.z * vf11.w, 0.0f};
        vec4f vf16 = {acc.x - vf10.x * vf11.w, acc.y - vf10.y * vf11.w, acc.z - vf10.z * vf11.w, 0.0f};
        vec4f vf17 = {vf13.y + vf13.x, vf13.z + vf13.y, vf13.x + vf13.z, 0.0f};
        vf15 = {vf15.y, vf15.z, vf15.x, 0.0f};
        vec4f vf14 = {1.0f - vf17.x, 1.0f - vf17.y, 1.0f - vf17.z, 0.0f};
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);
        store(tmp->base.invRotMatrix[0], vf14);
        store(tmp->base.invRotMatrix[1], vf15);
        store(tmp->base.invRotMatrix[2], vf16);
        store(tmp->base.invRotMatrix[3], VF00);
    }

    // 0x401EF114: 3x3 transpose (MMI; t3 = qmfc2 vf0) and translation -R^T * row3.
    {
        std::uint8_t* const invRot = reinterpret_cast<std::uint8_t*>(tmp->base.invRotMatrix);
        const vec4f vf24 = load(invRot + 48);
        const float neg = VF00.x - VF00.w;
        vec4f vf28 = {vf24.x * neg, vf24.y * neg, vf24.z * neg, 0.0f};
        vec4i t3;
        std::memcpy(&t3, &VF00, 16);
        const vec4i t0 = load_i(invRot), t1 = load_i(invRot + 16), t2 = load_i(invRot + 32);
        const vec4i t4 = pextlw(t1, t0), t5 = pextuw(t1, t0);
        const vec4i t6 = pextlw(t3, t2), t7 = pextuw(t3, t2);
        const vec4i c0 = pcpyld(t6, t4), c1 = pcpyud(t4, t6), c2 = pcpyld(t7, t5);
        vec4f r0, r1, r2;
        std::memcpy(&r0, &c0, 16);
        std::memcpy(&r1, &c1, 16);
        std::memcpy(&r2, &c2, 16);
        vec4f vf29 = mat4_mul_vec4(r0, r1, r2, VF00, vf28);
        vf29.w = 0.0f + VF00.w;
        store(invRot, r0);
        store(invRot + 16, r1);
        store(invRot + 32, r2);
        store(invRot + 48, vf29);
    }

    ::iosInverseMatrix(reinterpret_cast<std::uint8_t*>(tmp->base.rotMatrix),
                       reinterpret_cast<std::uint8_t*>(tmp->base.invRotMatrix));
    ::analyzeCameraDirectionVU0(sp);
    ::gamecore::SCRCharaTurnDirectInput(static_cast<std::uint8_t*>(obj), 0.0f);

    if (::gamecore::_compPassagePos(sp) != 0u) {
        std::memcpy(s2Slow->base.passagePos, ps2ptr<std::uint8_t>(tmp->base.passageWork[0].addr), 16);
        ::clearBaseMoveTargetRef(slowLegBytes);
    }

    if (reinterpret_cast<std::uint32_t&>(s2Slow->base.exec) == 0u) {
        std::memcpy(s2Slow->base.passagePos, ps2ptr<std::uint8_t>(cell::gamecore::fltMaxVector), 16);  // fltMaxVector
        ::clearBaseMoveTargetRef(slowLegBytes);
        tmp->motScale = s2Slow->attainMotScale;
        s2Slow->attainMotScale = 1.0f;
    } else if (tmp->base.passageWork[0].addr == 0u) {
        tmp->motScale = 1.0f;
    } else if (tmp->base.passageWork[1].addr != 0u) {
        ::transformAndComputeAngle(sp, reinterpret_cast<std::uint8_t*>(tmp->attainPos));
        const std::int32_t r = ::computeMotionRatioAndAction(sp, 0, 0);
        if (0.0f < tmp->base.motionRotationLimit)
            ::processTurnControlInput(sp, tmp->goalAngle, static_cast<u32>(r));
        ::setMoveModeScriptCtrlStatusSlowLeg(sp, static_cast<u32>(r));
    } else {
        ::transformAndComputeAngle(sp, reinterpret_cast<std::uint8_t*>(tmp->attainPos));
        ::gamecore::setLockPassageWork(static_cast<int>(pathWorkAddr), 1);
        std::uint8_t* const pathAttainRange = reinterpret_cast<std::uint8_t*>(&s3Obj->attainRange[0]);
        std::int32_t layout =
            ::chkAttainExecLayout(pathWork, ps2ptr<std::uint8_t>(tmp->base.passageWork[0].addr),
                                  ps2ptr<const ::manager::LayoutClass>(tmp->base.layoutClass.addr),
                                  ps2ptr<const ::manager::CharacterClass>(tmp->base.characterClass.addr));
        if (ps2ptr<::manager::CharacterClass>(tmp->base.characterClass.addr)->controlMode ==
                s2Slow->base.stopCtrlMode &&
            tmp->base.motionRotationLimit == 0.0f && layout == ::gamecore::kAttainExecInside &&
            (static_cast<u32>(s3Obj->attainDirOn) == 0u || static_cast<u32>(s3Obj->attainMode) != 0u ||
             std::fabs(tmp->attainDirAngle) < s3Obj->attainRad)) {
            ::gamecore::setLockPassageWork(static_cast<int>(pathWorkAddr), 0);
            ::gamecore::_setAttainFlagBaseMoveWork(reinterpret_cast<std::int32_t*>(slowLegBytes), 1);
        } else {
            if (tmp->attainRangeHit != 0u) {
                std::memcpy(savedAttainRange, pathAttainRange, 32);
                std::memcpy(pathAttainRange, tmp->attainRange, 32);
                layout = ::chkAttainExecLayout(pathWork, reinterpret_cast<std::uint8_t*>(tmp->attainPos),
                                               ps2ptr<const ::manager::LayoutClass>(tmp->base.layoutClass.addr),
                                               ps2ptr<const ::manager::CharacterClass>(tmp->base.characterClass.addr));
                tmp->attainMaxDist = s3Obj->attainRange[5];
                std::memcpy(pathAttainRange, savedAttainRange, 32);
            } else {
                tmp->attainMaxDist = s3Obj->attainRange[5];
            }
            const std::int32_t r = ::computeMotionRatioAndAction(sp, 1, layout);
            ::setMoveModeScriptCtrlStatusSlowLeg(sp, static_cast<u32>(r));
            if (0.0f < tmp->base.motionRotationLimit)
                ::processTurnControlInput(sp, tmp->goalAngle, static_cast<u32>(r));
        }
    }

    ::gamecore::updateSlowLegRootScaleRatio(sp);
}

// Exact port of SCRFuncResetSearchRadius (PREVIEW GAMECORE 0x401F7850)
// UPGRADED: mods -- SCRFuncResetSearchRadius is hookable
inline void SCRFuncResetSearchRadius(void* obj) {
    AOM_MOD_HOOK(SCRFuncResetSearchRadius, obj);
    const float radiusSq = 3.4028235e38f;       // [0x4020F894] = 0x7FFFFFFF
    setSearchRadius(::vu0::ps2_sqrt(radiusSq),  // 0x401F7874 j 0x401DA3C0
                    static_cast<int>(reinterpret_cast<std::uintptr_t>(
                        ::gamecore::getSCRDataCtrlWork(obj))));  // 0x401F7858, a0 forwarded
}

// Exact port of updateSlowLegRootScaleRatio (RETAIL GAMECORE 0x4020FEA8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F07F0 -- character class offsets, 0x3D56774F
// UPGRADED: mods -- updateSlowLegRootScaleRatio is hookable
inline void updateSlowLegRootScaleRatio(uint8_t* tmpWorkBytes) {
    AOM_MOD_HOOK(updateSlowLegRootScaleRatio, tmpWorkBytes);
    uint8_t* const s0 = tmpWorkBytes;
    ::gamecore::SlowLegTmpWork* const tmp = reinterpret_cast<::gamecore::SlowLegTmpWork*>(s0);

    // sp+0x00, sp+0x04, sp+0x08 -- pure out-parameters, written by the analyzeMotionProperty*
    // calls before every read, exactly as the uninitialised PS2 frame slots are.
    float spAngle;
    float angleA;
    float angleB;

    // 0x401f0840 -- the delay slot of the first jal, so it always runs.
    uint8_t* const ctrl = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(tmp->slowLegCtrlWork.addr));
    ::gamecore::SlowLegCtrlWork* const slow = reinterpret_cast<::gamecore::SlowLegCtrlWork*>(ctrl);

    // 0x401f083c / 0x401f0848 -- also a delay slot.
    const float baseRatio =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(tmp->base.characterClass.addr))
            ->rootScaleRatio;

    // 0x401f0824/0830/0834/07f4/0804/080c/082c/0838:
    //   a0 = *(uint32*)(s0+8), a1 = *(uint32*)( *(uint32*)(s0+0x1C) ), a2 = a3 = 0,
    //   t0 = &spAngle, f12 = 1.0f, f13 = 0.0f.
    {
        const uint32_t blk = tmp->base.animationClass.addr;
        analyzeMotionProperty(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(tmp->base.object.addr)),
                              reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
                                  *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(blk)))),
                              nullptr, nullptr, &spAngle, 1.0f, 0.0f);
    }

    // ---- 0x401f084c .. 0x401f08DC : seed the ratio and mirror it into ctrl+0x78 ----
    float cur;
    {
        const uint32_t blk = tmp->base.animationClass.addr;  // 0x401f084c
        const uint32_t motionData =                          // 0x401f0850
            *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(blk));

        // 0x401f0854..0860: bit 4 of *(uint32*)(motionData+0x68).  `bnel` -- its delay slot
        // (0x401f0864, the s0+0x14 reload) runs only on the bit-set arm, which is the only arm
        // that uses it.
        if ((((static_cast<uint32_t>(
                  ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(motionData))
                      ->motionFlags)) >>
              4) &
             1u) == 0u) {
            tmp->motScale = 1.0f;  // 0x401f0868
            cur = 1.0f;            // 0x401f0870
        } else {
            ::manager::CharacterClass* const st = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
                static_cast<std::uint32_t>(tmp->base.characterClass.addr));  // 0x401f0864
            cur = tmp->motScale;                                             // 0x401f0880 / 0898 / 08d8

            // 0x401f0878/087c (`bnel`), 0x401f0884/0888, 0x401f0890/0894 -- each failing test
            // lands on the same "keep cur" merge, so they collapse to one conjunction.
            if (st->motionShifted == 0 && static_cast<int8_t>(st->hasMotionRootDir) != 0 && spAngle != 0.0f) {
                const float prev = slow->prevMotScale;  // 0x401f089c
                // 0x401f08a0/08a4 (`bc1tl`) then 0x401f08ac..08c4 (`bc1fl`): only a step of at
                // most 0.02 is absorbed back into the live ratio.
                if (prev != cur && std::fabsf(prev - cur) <= 0x1.47ae14p-6f) {
                    tmp->motScale = prev;  // 0x401f08cc
                    cur = prev;            // 0x401f08d4
                }
            }
        }
        slow->prevMotScale = cur;  // 0x401f08dc / 08a8 / 08c8
    }

    // ---- 0x401f08E0 .. 0x401f09C4 : rate-limit `cur` toward baseRatio ----
    cur = tmp->motScale;          // 0x401f08e0
    if (cur != baseRatio) {       // 0x401f08e4/08e8
        const float start = cur;  // 0x401f08ec (f4)

        // gcGlobalVar+0x190 -- the per-frame delta.  PS2 globals are mapped 1:1 on the host, so
        // the literal address IS the faithful spelling (reloc name settles it, see the banner).
        const float frameDelta = gcGlobal()->animeDelta;  // 0x401f0900 (f3)

        float step = slow->motScaleRate * frameDelta;  // 0x401f08fc/0908

        if (baseRatio < cur) {  // 0x401f08f4/0904
            // Rising.  0x401f090c..0918 (`bnel`): only when the work's current motion id
            if (::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
                    static_cast<std::uint32_t>(tmp->base.characterClass.addr))
                    ->controlMode == slow->turnCtrlMode) {
                // 0x401f0920..0938 (`bc1fl`) and 0x401f0940..0954 (`bc1fl`).
                if (0x1.acee9ep-5f < std::fabsf(tmp->curMotionAngle)) {
                    const float span = tmp->curMotionRatio;  // 0x401f0940
                    if (0x1.47ae14p-7f < span) {
                        // 0x401f095c..0970: |cur - baseRatio| / span * frameDelta.
                        const float t = ::vu0::ps2_div(std::fabsf(cur - baseRatio), span) * frameDelta;
                        if (t < step) {  // 0x401f0974/0978 (`bc1tl`)
                            step = t;    // 0x401f097c
                        }
                    }
                }
            }
            // 0x401f0980/0984/0988 (`bc1fl`, delay = the ctrl+0x38 reload the merge needs).
            if (step < start - baseRatio) {
                cur = baseRatio + step;  // 0x401f0994
                tmp->motScale = cur;     // 0x401f09bc/09c4
            }
        } else if (cur < baseRatio) {  // 0x401f0998/099c
            // Falling.  0x401f09a4..09b0 (two `bc1fl`).
            if (cur - baseRatio < -step) {
                cur = baseRatio - step;  // 0x401f09b8
                tmp->motScale = cur;     // 0x401f09bc/09c4
            }
        }
    }

    // ---- 0x401f09CC .. 0x401f09F4 : clamp into [ctrl+0x58, ctrl+0x38] ----
    {
        const float upper = slow->motScaleMax;  // 0x401f09cc
        if (upper < cur) {                      // 0x401f09d0/09d4 (`bc1tl`)
            tmp->motScale = upper;              // 0x401f09d8
            cur = upper;                        // 0x401f09f0
        } else {
            const float lower = slow->motScaleMin;  // 0x401f09dc
            if (cur < lower) {                      // 0x401f09e0/09e4 (`bc1fl`)
                tmp->motScale = lower;              // 0x401f09ec
                cur = lower;                        // 0x401f09f0
            }
        }
    }
    const float delta = cur - baseRatio;  // 0x401f09f4 / 09e8 (f13)

    // ---- 0x401f09F8 .. 0x401f0A38 : spring-interpolate, then clamp again ----
    {
        const float v =                               // 0x401f0a04/0a0c
            ::getValueInterp(slow->motScaleDelta,     // 0x401f09f8 (f12)
                             delta,                   //             (f13)
                             slow->motScaleInterp,    // 0x401f0a00 (f14)
                             gcGlobal()->animeDelta)  // 0x401f0a08 (f15)
            + baseRatio;
        tmp->motScale = v;  // 0x401f0a10

        const float upper = slow->motScaleMax;  // 0x401f0a14
        if (upper < v) {                        // 0x401f0a18/0a1c (`bc1tl`)
            tmp->motScale = upper;              // 0x401f0a20
        } else {
            const float lower = slow->motScaleMin;  // 0x401f0a24
            if (v < lower) {                        // 0x401f0a28/0a2c (`bc1fl`)
                tmp->motScale = lower;              // 0x401f0a34
            }
        }
        cur = tmp->motScale;  // 0x401f0a30 / 0a38
    }

    // ---- 0x401f0A40 .. 0x401f0B7C ----
    [&]() {
        const float outDelta = cur - baseRatio;  // 0x401f0a40
        // 0x401f0a44/0a48 `bc1fl`: when the delta is NOT negative the delay slot stores it and
        // the whole motion-probe block below is skipped.
        if (!(outDelta < 0.0f)) {
            slow->motScaleDelta = outDelta;  // 0x401f0a4c
            return;
        }

        uint32_t blk;
        if (reinterpret_cast<std::uint32_t&>(slow->prevHasMotionRootDir) != 0) {  // 0x401f0a50/0a54 (`bnel`)
            blk = tmp->base.animationClass.addr;                                  // 0x401f0a58
        } else {
            ::manager::CharacterClass* const st = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
                static_cast<std::uint32_t>(tmp->base.characterClass.addr));  // 0x401f0a5c
            // 0x401f0a60/0a64 `beql`: delay slot stores outDelta and jumps to the tail.
            if (static_cast<int8_t>(st->hasMotionRootDir) == 0) {
                slow->motScaleDelta = outDelta;  // 0x401f0a68
                return;
            }
            blk = tmp->base.animationClass.addr;  // 0x401f0a6c
        }

        const float scale = *::kernel::ps2mem::ps2ptr<float>(
            static_cast<std::uint32_t>(static_cast<uintptr_t>(blk) + 0xC));  // 0x401f0a70 (f14)
        if (scale == 0.0f) {                                                 // 0x401f0a74/0a78
            tmp->motScale = baseRatio;                                       // 0x401f0b70
            cur = baseRatio;                                                 // 0x401f0b74
            slow->motScaleDelta = cur - baseRatio;                           // 0x401f0b78/0b7c
            return;
        }
        if (spAngle == 0.0f) {                      // 0x401f0a7c/0a80/0a84
            slow->motScaleDelta = cur - baseRatio;  // 0x401f0b78/0b7c
            return;
        }

        // 0x401f0a8c..0aac: a0 = *(uint32*)(s0+8), a1 = *(uint32*)(blk), a2 = a3 = 0,
        //                   t0 = &angleA, f12 = 1.0f, f13 = 0.0f, f14 = scale.
        analyzeMotionProperty2(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(tmp->base.object.addr)),
                               reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
                                   *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(blk)))),
                               1.0f, 0.0f, scale, nullptr, nullptr, &angleA);

        {
            const uint32_t blk2 = tmp->base.animationClass.addr;  // 0x401f0ab0
            angleA = angleA * baseRatio;                          // 0x401f0ab4/0ac4/0ad4
            // 0x401f0ab8..0ae0: same shape, but f14 = *(float*)(blk2+8) and t0 = &angleB.
            analyzeMotionProperty2(
                reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(tmp->base.object.addr)),
                reinterpret_cast<uint8_t*>(
                    static_cast<uintptr_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(blk2)))),
                1.0f, 0.0f,
                ::kernel::ps2mem::ps2ptr<::manager::AnimationClass>(static_cast<std::uint32_t>(blk2))->animationFrame,
                nullptr, nullptr, &angleB);
        }

        cur = tmp->motScale;         // 0x401f0ae4
        const float a = angleA;      // 0x401f0ae8
        const float b = angleB;      // 0x401f0aec
        const float prod = b * cur;  // 0x401f0af8 (delay, always)

        // 0x401f0af0..0b00 then 0x401f0b08..0b18.  When the first pair's outer test holds but
        // the inner one fails, control reaches 0x401f0b08 with a > 0, where `a < 0.0f` is
        // false -- so the two pairs really are an if/else-if chain.
        bool useRatio = false;
        if (0.0f < a) {
            if (prod < a)
                useRatio = true;
        } else if (a < 0.0f) {
            if (a < prod)
                useRatio = true;
        }

        if (useRatio) {
            if (b == 0.0f) {                // 0x401f0b20..0b28 (`bc1tl`)
                tmp->motScale = baseRatio;  // 0x401f0b2c
                cur = baseRatio;            // 0x401f0b50
            } else {
                cur = std::fabsf(::vu0::ps2_div(a, b));  // 0x401f0b38/0b3c
                tmp->motScale = cur;                     // 0x401f0b40/0b48
            }
        }

        // 0x401f0b54 (and the two `bc1fl` delay slots at 0x401f0b10/0b1c, which load the same
        // cell on the paths that skip the block above).
        const float upper = slow->motScaleMax;
        if (upper < cur) {          // 0x401f0b58/0b5c (`bc1fl`)
            tmp->motScale = upper;  // 0x401f0b64
            cur = upper;            // 0x401f0b6c
        }
        slow->motScaleDelta = cur - baseRatio;  // 0x401f0b78/0b7c
    }();

    // 0x401f0b80..0b88: `lb` is a SIGNED byte load and `sw` stores the sign-extended word.
    reinterpret_cast<std::uint32_t&>(slow->prevHasMotionRootDir) = static_cast<uint32_t>(
        static_cast<int32_t>(static_cast<int8_t>(::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
                                                     static_cast<std::uint32_t>(tmp->base.characterClass.addr))
                                                     ->hasMotionRootDir)));

    // 0x401f0b8c/0b90/0b94 and 0x401f0b98/0b9c/0ba0 -- both take the live ratio in f12 and the
    // work's object in a0.  The two host spellings disagree on argument ORDER because each was
    // pinned by its OWN call sites (see the UNRECOVERABLE notes on both definitions).
    SCRSetRootScaleRatio(reinterpret_cast<void*>(static_cast<uintptr_t>(tmp->base.object.addr)), tmp->motScale);
    SCRSetCharaRootTurnScaleRatio(tmp->motScale,
                                  reinterpret_cast<void*>(static_cast<uintptr_t>(tmp->base.object.addr)));
}

}  // namespace gamecore
