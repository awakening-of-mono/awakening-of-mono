#pragma once
#include "../../../manager/collision/collision_point_struct.h"
#include "worm_decls.h"
#include "../../../kernel/math/ios_math_constants.h"  // YUnitVector (KERNEL constant symbol)
#include "../../boot/gamecore_data.h"                 // fltMaxVector
#include "../../../kernel/isys/xff_import_backend.h"  // importedRecordField
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../path/user_path_work_struct.h"
#include "../../script/scr_mode_status_struct.h"

extern void iosInverseMatrix(uint8_t* dst, const uint8_t* src);
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h

namespace gamecore {

// Exact port of updateWormCtrlWork (RETAIL GAMECORE 0x40210A60)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F1380 -- the layout's +48 length into the work, the retail tmp and
// worm work offsets, every stored foot position re-checked against 0x7FFFFFFF
// UPGRADED: mods -- updateWormCtrlWork is hookable
inline void updateWormCtrlWork(void* selfObj, void* wormWorkBytes, void* pathWorkBytes) {
    AOM_MOD_HOOK(updateWormCtrlWork, selfObj, wormWorkBytes, pathWorkBytes);
    using namespace vu0;

    uint8_t* const work = reinterpret_cast<uint8_t*>(wormWorkBytes);  // s2
    ::gamecore::WormCtrlWork* const workObj = reinterpret_cast<::gamecore::WormCtrlWork*>(wormWorkBytes);
    uint8_t* const upw = reinterpret_cast<uint8_t*>(pathWorkBytes);  // s8
    ::gamecore::UserPathWork* const upwObj = reinterpret_cast<::gamecore::UserPathWork*>(upw);
    alignas(16) uint8_t frame[0x1F0];    // sp+0 .. sp+0x1F0
    uint8_t* const tmpRaw = frame + 16;  // s3 = sp+16
    ::gamecore::WormTmpWork* const tmp = reinterpret_cast<::gamecore::WormTmpWork*>(tmpRaw);
    float* const pos = reinterpret_cast<float*>(frame + 384);    // s0 = sp+384
    float* const local = reinterpret_cast<float*>(frame + 400);  // s1 = sp+400
    float* const dir = reinterpret_cast<float*>(frame + 416);    // s7 = sp+416
    uint8_t* const m32 = reinterpret_cast<uint8_t*>(tmp->base.invRotMatrix);
    uint8_t* const m96 = reinterpret_cast<uint8_t*>(tmp->base.rotMatrix);

    auto word = [](const uint8_t* p, int off) { return *reinterpret_cast<const uint32_t*>(p + off); };
    auto mulMV = [](const uint8_t* m, vec4f v) {
        vec4f acc = vmulabc_x(load(m + 0), v);
        acc = vmaddabc_y(acc, load(m + 16), v);
        acc = vmaddabc_z(acc, load(m + 32), v);
        return vmaddbc_w(acc, load(m + 48), v);
    };

    {
        const ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(reinterpret_cast<uint8_t*>(selfObj));
        const vec4f v = load(layout->velocity);
        const float len = vsqrt(dot3(v, v));
        workObj->moveSpeed = len;  // 40210ad0
    }

    _initBaseMoveTmpWork(selfObj, reinterpret_cast<uint32_t*>(tmpRaw), reinterpret_cast<uint32_t*>(wormWorkBytes),
                         pathWorkBytes);
    tmp->wormCtrlWork.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(work));  // 40210ae8

    uint8_t* const layout = reinterpret_cast<uint8_t*>(tmp->base.layoutClass.get());
    const ::manager::LayoutClass* const layoutObj = reinterpret_cast<const ::manager::LayoutClass*>(layout);
    uint8_t* const chara = reinterpret_cast<uint8_t*>(tmp->base.characterClass.get());
    ::manager::CharacterClass* const charaObj = reinterpret_cast<::manager::CharacterClass*>(chara);

    {
        vec4f vf14, vf15, vf16;
        quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<uint8_t>(word(layout, 316))), vf14, vf15, vf16);
        store(m32 + 0, vf14);
        store(m32 + 16, vf15);
        store(m32 + 32, vf16);
        store(m32 + 48, VF00);
    }

    {
        vec4f vf24 = load(m32 + 48);
        vec4f vf25;
        vf25.x = VF00.x - VF00.w;
        vec4f vf28 = vmulbc_xyz_x(vf24, vf25);
        vf28.w = vf28.w - vf28.w;

        vec4i t0 = load_i(m32 + 0);
        vec4i t1 = load_i(m32 + 16);
        vec4i t2 = load_i(m32 + 32);
        vec4i t3;
        t3.x = 0;
        t3.y = 0;
        t3.z = 0;
        t3.w = 0x3f800000;
        vec4i t4 = pextlw(t1, t0);
        vec4i t5 = pextuw(t1, t0);
        vec4i t6 = pextlw(t3, t2);
        vec4i t7 = pextuw(t3, t2);
        t0 = pcpyld(t6, t4);
        t1 = pcpyud(t4, t6);
        t2 = pcpyld(t7, t5);

        vec4f vf26;
        std::memcpy(&vf24, &t0, 16);
        std::memcpy(&vf25, &t1, 16);
        std::memcpy(&vf26, &t2, 16);

        vec4f acc = vmulabc_x(vf24, vf28);
        acc = vmaddabc_y(acc, vf25, vf28);
        acc = vmaddabc_z(acc, vf26, vf28);
        vec4f vf29 = vmaddbc_w(acc, VF00, vf28);
        vf29.w = vf29.w - vf29.w;
        vf29.w = vf29.w + VF00.w;

        store(m32 + 0, vf24);
        store(m32 + 16, vf25);
        store(m32 + 32, vf26);
        store(m32 + 48, vf29);
    }
    ::iosInverseMatrix(m96, m32);

    // f13 = *(gcGlobalVar+0x190), the anim-dt cell
    const float ratio = ::manager::getRatioFromInterp(workObj->rotParam6C, gcGlobal()->animeDelta);
    tmp->rotInterpRatio = ratio;  // 40210c08, the jal's delay slot
    analyzeTargetRelativeDirection(tmpRaw);
    _initMovePathWork(tmpRaw, &tmp->base.movePathWork, workObj->pathReachRadius);
    workObj->burying = 0;

    if (_compPassagePos(tmpRaw) != 0) {
        std::memcpy(workObj->base.passagePos, tmp->base.passageWork[0].get(), 16);
        wormResetAttainLimitSeeds(work);
    }

    tmp->grounded = 0;
    workObj->onFlatGround = 0;

    const uint32_t state = charaObj->controlMode;
    if (state == workObj->groundCheckMode0 || state == workObj->groundCheckMode1) {
        float* const rayEnd = ::kernel::ps2mem::ps2ptr<float>(word(layout, 308));
        alignas(16) float checkPoint[4];  // sp+464
        store(checkPoint, vadd(vmulbc_x(load(&YUnitVector), qmtc2(100.0f)), load(rayEnd)));
        checkPoint[3] = 1.0f;

        // sp+384: the hit record goes out as a 4-byte word.
        static thread_local const std::uintptr_t s_hitBuf = ::kernel::ps2mem::createPartition(80, 0x10);
        uint8_t* const hitBuf = reinterpret_cast<uint8_t*>(s_hitBuf);
        const int64_t hit = ::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<std::int32_t*>(hitBuf), checkPoint, rayEnd,
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup)), nullptr, nullptr,
            nullptr,
            aomcc_clip_ccdRecFn(
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::coliJudgeNotWater)),
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(0u));
        bool flat = false;
        if (hit != 0) {
            const float* const plane =
                ::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(hitBuf));
            const float cosLimit = ::kernel::iosGetCosf(charaObj->slopeLimitAngle);
            if (cosLimit <= dot3(load(plane), load(&YUnitVector)))
                flat = true;
        }
        workObj->onFlatGround = static_cast<int32_t>(flat);

        if (flat || charaObj->hitGround != 0)
            tmp->grounded = 1;
    }

    if (workObj->base.exec == 0) {
        std::memcpy(workObj->base.passagePos, ::fltMaxVector, 16);  // 40210d70
    } else if (tmp->grounded == 0 && tmp->base.passageWork[0].addr != 0) {
        if (tmp->base.passageWork[1].addr != 0) {
            if (charaObj->controlMode == workObj->base.stopCtrlMode) {
                ::manager::CharaCtrlSetScriptCtrlStatus(
                    ::kernel::ps2mem::ps2ptr<void>(tmp->base.object.addr),
                    ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRAccel",
                                                              offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            } else {
                const int32_t built = buildRotationMatrixAccumulator(reinterpret_cast<uint8_t*>(pos), tmpRaw);
                store(local, mulMV(m96, load(pos)));
                bool aimAtStored = false;
                float dist = 0.0f;
                if (workObj->approachLocked != 0) {
                    std::memcpy(local, workObj->bestAttainPos, 16);
                    store(pos, mulMV(m32, load(local)));
                } else {
                    dist = CalcDistancePointAndLine(pos, tmp->localAttainPos, tmp->localTargetDir);
                    const float limit = tmp->base.movePathWork.reachRadius;
                    if (dist <= limit && workObj->bestAttainDist < dist && built != 0) {
                        workObj->bestAttainDist = dist;
                        std::memcpy(workObj->bestAttainPos, local, 16);
                    } else {
                        aimAtStored = true;
                    }
                }
                if (aimAtStored) {
                    // 40210e80 c.eq.s against the .rodata 0x7FFFFFFF, a finite value on the R5900
                    if (reinterpret_cast<const uint32_t&>(workObj->bestAttainPos[0]) == 0x7FFFFFFFu) {
                        if (built != 0) {
                            CalcFootVec(dir, pos, tmp->localAttainPos, tmp->localTargetDir);
                            const float limit = tmp->base.movePathWork.reachRadius;
                            store(dir,
                                  vmulbc_xyz_x(load(dir), qmtc2(::vu0::ps2_div(::vu0::ps2_fsub(dist, limit), dist))));
                            store(pos, vadd(load(pos), load(dir)));
                            pos[3] = 1.0f;
                        }
                        store(local, mulMV(m96, load(pos)));
                        std::memcpy(workObj->bestAttainPos, local, 16);
                    } else {
                        std::memcpy(local, workObj->bestAttainPos, 16);
                        store(pos, mulMV(m32, load(local)));
                    }
                }

                const vec4f delta = vsub(load(pos), load(tmp->localSelfPos));
                const float len = vsqrt(dot3(delta, delta));
                store(dir, vmulbc_xyz_x(delta, qmtc2(::vu0::ps2_div(1.0f, len))));
                const float facing = dot3(load(dir), load(tmp->localTargetDir));
                if (workObj->approachLocked != 0 || len < upwObj->passageRange || facing <= 0.0f) {
                    workObj->approachLocked = 1;
                    iterativeCollisionStep(reinterpret_cast<uint8_t*>(tmp->localAttainPos),
                                           tmp->base.movePathWork.passage1HasRadius == 0
                                               ? reinterpret_cast<uint8_t*>(tmp->localBisectDir)
                                               : reinterpret_cast<uint8_t*>(tmp->localPathDir),
                                           0, tmpRaw);
                } else {
                    attackTargetingCalc(tmpRaw, reinterpret_cast<uint8_t*>(pos));
                }
            }
        } else {
            setLockPassageWork(static_cast<int>(tmp->base.pathWork.addr), word(upw, 224) == 0 ? 1 : 0);
            if (chkAttainExecLayout(upw, reinterpret_cast<uint8_t*>(tmp->base.passageWork[0].get()), layoutObj,
                                    charaObj) == ::gamecore::kAttainExecInside)
                workObj->attainReached = 1;
            if (charaObj->controlMode == workObj->base.stopCtrlMode) {
                if (workObj->attainReached == 0)
                    ::manager::CharaCtrlSetScriptCtrlStatus(
                        ::kernel::ps2mem::ps2ptr<void>(tmp->base.object.addr),
                        ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRAccel",
                                                                  offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            } else if (tmp->nearTarget != 0) {
                iterativeCollisionStep(reinterpret_cast<uint8_t*>(tmp->localAttainPos),
                                       reinterpret_cast<uint8_t*>(tmp->localTargetDir), 1, tmpRaw);
            } else if (static_cast<std::uint32_t>(upwObj->attainDirOn) == 0) {
                attackTargetingCalc(tmpRaw, reinterpret_cast<uint8_t*>(tmp->localAttainPos));
            } else {
                store(pos, mulMV(m32, load(upwObj->attainDir)));
                iterativeCollisionStep(reinterpret_cast<uint8_t*>(tmp->localAttainPos), reinterpret_cast<uint8_t*>(pos),
                                       1, tmpRaw);
            }
            if (word(upw, 224) == 0 && charaObj->controlMode == workObj->base.stopCtrlMode) {
                setLockPassageWork(static_cast<int>(tmp->base.pathWork.addr), 0);
                if (workObj->attainReached != 0 ||
                    chkAttainExecColumn(static_cast<int32_t>(reinterpret_cast<uintptr_t>(upw)),
                                        ::kernel::ps2mem::ps2ptr<float>(tmp->base.passageWork[0].addr),
                                        static_cast<int32_t>(tmp->base.layoutClass.addr),
                                        static_cast<int32_t>(tmp->base.characterClass.addr)) !=
                        ::gamecore::kAttainExecOutside)
                    forceSetWayFinish(static_cast<int>(reinterpret_cast<intptr_t>(upw)));
            }
        }
    }

    wormCtrlWorkIntegrate(tmpRaw);
}

// Exact port of setAttainSpeedWormCtrlWork (PREVIEW GAMECORE 0x401F3010):
// UPGRADED: mods -- setAttainSpeedWormCtrlWork is hookable
inline uint32_t setAttainSpeedWormCtrlWork(float attainSpeed, intptr_t wormWorkAddr) {
    AOM_MOD_HOOK(setAttainSpeedWormCtrlWork, attainSpeed, wormWorkAddr);
    ::gamecore::WormCtrlWork* const workObj = reinterpret_cast<::gamecore::WormCtrlWork*>(wormWorkAddr);
    if ((0.0f <= attainSpeed) && (attainSpeed <= workObj->maxAttainSpeed)) {
        workObj->attainSpeed = attainSpeed;
        return 1;
    }
    return 0;
}

// Exact port of setAttackParamWormCtrlWork (PREVIEW GAMECORE 0x401F3048):
// UPGRADED: mods -- setAttackParamWormCtrlWork is hookable
inline void setAttackParamWormCtrlWork(float attackParam, uint8_t* work) {
    AOM_MOD_HOOK(setAttackParamWormCtrlWork, attackParam, work);
    reinterpret_cast<::gamecore::WormCtrlWork*>(work)->attackParam = attackParam;
}

namespace retail {
// Exact port of setOffsetParamWormCtrlWork (RETAIL GAMECORE 0x40213A40)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F3050 -- takes the object; outside mode 4 it stores the layout's Y at +0xCC, and clears +0xC8
// UPGRADED: mods -- setOffsetParamWormCtrlWork is hookable
// UNRECOVERABLE: how the two floats INTERLEAVE with those three GPRs in the C prototype — PS2
// EABI draws the pools independently, so any interleaving compiles identically.  CHOICE: obj
// first, then the two floats, then work and mode — it keeps the existing (float, float,
// uint8_t*, uint32_t) suffix intact so both call sites change by exactly one prepended argument.
inline void setOffsetParamWormCtrlWork(int32_t obj, float offsetParam0, float offsetParam1, uint8_t* wormCtrlWork,
                                       uint32_t mode) {
    AOM_MOD_HOOK(setOffsetParamWormCtrlWork, obj, offsetParam0, offsetParam1, wormCtrlWork, mode);
    ::gamecore::WormCtrlWork* const workObj = reinterpret_cast<::gamecore::WormCtrlWork*>(wormCtrlWork);
    uint32_t currentMode = workObj->offsetMode;

    // If current mode is not 4, fetch the layout class's Y position
    if (currentMode != ::gamecore::kWormOffsetHeightLock) {
        ::manager::LayoutClass* layoutClass = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 40213a74, a0 forwarded
        void* pos =
            reinterpret_cast<void*>(static_cast<uintptr_t>(layoutClass->posPtr.addr));  // 40213a7c lw v1,308(v0)
        float posY = *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(pos) + 4);    // 40213a80
        workObj->offsetBaseY = posY;                                                    // 40213a84
    }

    workObj->offsetParamC4 = offsetParam1;
    workObj->offsetMode = mode;
    workObj->offsetParamC0 = offsetParam0;
    workObj->offsetHeightLock = 0;
}
}  // namespace retail

// Exact port of setFallGravCoffWormCtrlWork (RETAIL GAMECORE 0x40213B08)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F3068 -- script control work offsets
// UPGRADED: mods -- setFallGravCoffWormCtrlWork is hookable
// UNRECOVERABLE: the C parameter ORDER between the int (a0) and the float (f12) is undecidable
// -- PS2 EABI draws GPR and FP arguments from independent pools, so (float,int) and (int,float)
// emit byte-identical code.  CHOICE: value first, work second, to match the rest of this
// setXxxWormCtrlWork family in this file; there are no in-tree call sites to constrain it.
inline void setFallGravCoffWormCtrlWork(float value, int wormCtrlWork) {
    AOM_MOD_HOOK(setFallGravCoffWormCtrlWork, value, wormCtrlWork);
    ::kernel::ps2mem::ps2ptr<::gamecore::WormCtrlWork>(static_cast<std::uint32_t>(wormCtrlWork))->fallGravCoff = value;
}

// Exact port of setMaxFallSpeedWormCtrlWork (RETAIL GAMECORE 0x40213B10)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F3070 -- script control work offsets
// UPGRADED: mods -- setMaxFallSpeedWormCtrlWork is hookable
inline void setMaxFallSpeedWormCtrlWork(float value, int wormCtrlWork) {
    AOM_MOD_HOOK(setMaxFallSpeedWormCtrlWork, value, wormCtrlWork);
    ::kernel::ps2mem::ps2ptr<::gamecore::WormCtrlWork>(static_cast<std::uint32_t>(wormCtrlWork))->maxFallSpeed = value;
}

// Exact port of setGroundFrictionCoffWormCtrlWork (RETAIL GAMECORE 0x40213B18)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F3078 -- script control work offsets
// UPGRADED: mods -- setGroundFrictionCoffWormCtrlWork is hookable
inline void setGroundFrictionCoffWormCtrlWork(uint32_t frictionCoffBits, int wormWorkAddr) {
    AOM_MOD_HOOK(setGroundFrictionCoffWormCtrlWork, frictionCoffBits, wormWorkAddr);
    reinterpret_cast<uint32_t&>(
        ::kernel::ps2mem::ps2ptr<::gamecore::WormCtrlWork>(static_cast<std::uint32_t>(wormWorkAddr))
            ->groundFrictionCoff) = frictionCoffBits;
}

// Exact port of setUnderFrictionCoffWormCtrlWork (RETAIL GAMECORE 0x40213B20)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F3080 -- script control work offsets
// UPGRADED: mods -- setUnderFrictionCoffWormCtrlWork is hookable
inline void setUnderFrictionCoffWormCtrlWork(uint32_t frictionCoffBits, int wormWorkAddr) {
    AOM_MOD_HOOK(setUnderFrictionCoffWormCtrlWork, frictionCoffBits, wormWorkAddr);
    reinterpret_cast<uint32_t&>(
        ::kernel::ps2mem::ps2ptr<::gamecore::WormCtrlWork>(static_cast<std::uint32_t>(wormWorkAddr))
            ->underFrictionCoff) = frictionCoffBits;
}

// RETAIL takes a second limit (f13) for the new +0x78; its one caller, updateScriptDataSystem, is
// rewritten in retail, so the preview body above stays for the preview-shaped call site.
namespace retail {
// Exact port of setWorldPitchLimitWormCtrlWork (RETAIL GAMECORE 0x40213B28)
// UPGRADED: mods -- setWorldPitchLimitWormCtrlWork is hookable
// UNRECOVERABLE: the order of a0 (work) against f12/f13 -- the PS2 EABI GPR and FP pools are
// independent. CHOICE: floats first, work last, as the preview body above.
inline void setWorldPitchLimitWormCtrlWork(float lowerDeg, float upperDeg, intptr_t work) {
    AOM_MOD_HOOK(setWorldPitchLimitWormCtrlWork, lowerDeg, upperDeg, work);
    const float lower = lowerDeg * 0x1.1df46ap-6f;  // 0x3C8EFA35
    const float upper = upperDeg * 0x1.1df46ap-6f;
    ::gamecore::WormCtrlWork* const workObj = reinterpret_cast<::gamecore::WormCtrlWork*>(work);
    workObj->worldPitchLimitUpper = std::fabs(upper);
    workObj->worldPitchLimitLower = -std::fabs(lower);
}
}  // namespace retail

// Exact port of wormGroundCollisionTest (RETAIL GAMECORE 0x40213CE8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F31F0 -- ClipCollisionDirectCallBack with the work's +0xF0 judge as the record callback, group gcGlobalVar+0x238
// UPGRADED: mods -- wormGroundCollisionTest is hookable
inline void wormGroundCollisionTest(uint8_t* tmpWorkBytes, uint8_t* pos) {
    AOM_MOD_HOOK(wormGroundCollisionTest, tmpWorkBytes, pos);
    using namespace vu0;

    ::gamecore::WormTmpWork* const tmp = reinterpret_cast<::gamecore::WormTmpWork*>(tmpWorkBytes);
    ::gamecore::WormCtrlWork* wormWork = tmp->wormCtrlWork.get();
    const float offsetScalar = wormWork->offsetParamC4;
    const vec4f unitY = load(::YUnitVector);
    const vec4f posVec = load(pos);

    // a2 (sp+112) = Y*-off + pos, a1 (sp+96) = Y*off + pos; w = 1 (0x40213D78/80).
    alignas(16) float below[4];
    alignas(16) float above[4];
    store(below, vadd_xyz(vmulbc_xyz_x(unitY, vec4f{-offsetScalar, 0.0f, 0.0f, 0.0f}), posVec));
    store(above, vadd_xyz(vmulbc_xyz_x(unitY, vec4f{offsetScalar, 0.0f, 0.0f, 0.0f}), posVec));
    below[3] = 1.0f;
    above[3] = 1.0f;

    alignas(16) uint8_t resultBuf[80];  // sp+16
    const int64_t hitGround = ::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(resultBuf), above, below,
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup)), nullptr, nullptr, nullptr,
        aomcc_clip_ccdRecFn(wormWork->colOffsetJudgeFunc), nullptr);

    if (hitGround != 0)
        *reinterpret_cast<float*>(pos + 0x04) =
            ps2_fadd(reinterpret_cast<::manager::CollisionPoint*>(resultBuf)->hitPoint[1], wormWork->offsetParamC0);
}
}  // namespace gamecore
