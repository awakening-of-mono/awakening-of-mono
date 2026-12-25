#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../script/character_work_retail_layout.h"
#include "poseidon_tooth_tex_anim.h"  // extern "C" decls: GetSCRCharaAIWorkPtr, bootTexAlphaAnim, AI_CheckDamage_Impact
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/ai_util/animal_work_struct.h"
#include "../path/user_path_work_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../stage/stage_layout_struct.h"

inline void computePlayerMovementDirection(void* obj,
                                           const std::uint8_t* ranges);  // player/player_movement.h, global
namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

extern void* getGoalPointDataByAreaIdx(void* obj, uint32_t idx, int32_t areaIdx);
extern void* getRootPointDataByAreaIdx(void* obj, uint32_t idx, int32_t areaIdx);

namespace manager {
int64_t ClipCollisionDirect(int32_t* out, float* pos, float* ray, int32_t params);  // 0x402A9270
}

extern "C" inline int AI_CheckDamage_Bow(int a0, void* a1);

namespace gamecore {

// Forward declarations needed by SCRFuncPoseidonParallelTrans / kiteSelectMoveRequest
// getGoalPointDataByAreaIdx: declared at GLOBAL scope above -- its body is global scope.
extern int32_t DldSysUndefSymbol;

int32_t slideJudgeFuncCallBack(int32_t collResult);
extern void setAttainmentPosAndDirPos(intptr_t pathInfo, const void* pos, const void* dirPos);
extern float adjustAnglePI(float angle);

// Exact port of nico_poseidonStart (RETAIL GAMECORE 0x40192568)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40185DD8 -- no route-data read, ten tail words zeroed, class +0x538 set; character work size and tail; container tail offsets
// UPGRADED: mods -- nico_poseidonStart is hookable
inline void nico_poseidonStart() {
    AOM_MOD_HOOK(nico_poseidonStart);
    void* scriptContext = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    int bossWorkSize = SCRGetSizeOfBossWork(scriptContext);
    void* bossMemory =
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(
            ::kernel::rootPtn, static_cast<size_t>(bossWorkSize + sizeof(::gamecore::PoseidonWork) + 0x33)))));

    ::manager::ScriptCharacterClass* workPtr1 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    workPtr1->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossMemory));

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(scriptContext);

    ::manager::ScriptCharacterClass* workPtr2 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    void* characterWork = _SCRMallocAlign(bossMemory, sizeof(::gamecore::PoseidonWork), 0x10);
    workPtr2->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(characterWork));

    void* bossWork = SCRCharaInitBossWork(bossMemory, scriptContext);
    static_cast<::gamecore::PoseidonWork*>(characterWork)->hdr.charaDef.addr =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossWork));

    SetScriptCharacterObjReleaseCallBackFunc(
        scriptContext,
        reinterpret_cast<void*>(static_cast<uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::SCRReleaseBossWork))),
        bossWork);

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);

    void* dataPtr = reinterpret_cast<void*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptContext)));
    uint32_t scriptData = reinterpret_cast<const ::manager::ScriptClassHeader*>(dataPtr)->scriptDataRef;
    initScriptDataSystem(scriptContext, scriptData);

    ::gamecore::PoseidonWork* const work = static_cast<::gamecore::PoseidonWork*>(characterWork);
    work->revolutionDirection = ::gamecore::kPoseidonRevolutionUnset;
    work->revolutionRay = 0;
    work->playerTerrLog = 0;
    work->gp2AttainPending = 0;
    work->damageFlag = 0;
    work->unused_41C0 = 0;
    work->angryCount = 0;
    work->toothTexFlags = 0;
    work->damageCoreTime = 0;
    work->angryTimer = 0;

    *(reinterpret_cast<uint8_t*>(
        &reinterpret_cast<::manager::CharacterClass*>(
             reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(scriptContext))))
             ->motionChangeFadeByFrames)) = 1;

    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::bossScriptTaskLoop))),
                                characterWork);
}

// Exact port of SCRFuncPoseidonParallelTrans (RETAIL GAMECORE 0x40192688)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40185EE8 -- a blocked line of sight sets +0x41B0 before returning; degrees scale by one multiply by pi/180
// UPGRADED: mods -- SCRFuncPoseidonParallelTrans is hookable
inline void SCRFuncPoseidonParallelTrans(float angleDeg, float orbitRadius, float probeLength, uint64_t selfObj,
                                         uintptr_t checkPlayerRay, uintptr_t lowRay) {
    AOM_MOD_HOOK(SCRFuncPoseidonParallelTrans, angleDeg, orbitRadius, probeLength, selfObj, checkPlayerRay, lowRay);
    using namespace vu0;

    vec4f ACC;

    int64_t rayHit = 0;

    // 401926CC jal; delay slot 401926D0 is `swc1 f20,376(sp)` -- a0 is unwritten from the
    // entry (saved to s2 at 40192690) to the call, and 401926D4 re-feeds the same s2 to
    // getSCRDataCtrlWork, which this body already spells as selfObj.
    ::gamecore::PoseidonWork* const aiWork = static_cast<::gamecore::PoseidonWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj))));

    uintptr_t dataCtrl = static_cast<uintptr_t>(reinterpret_cast<std::uintptr_t>(::gamecore::getSCRDataCtrlWork(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<uintptr_t>(selfObj))))));
    uintptr_t dataCtrlAddr = dataCtrl;
    ::gamecore::UserPathWorkEx* const pathEx = reinterpret_cast<::gamecore::UserPathWorkEx*>(dataCtrlAddr);
    ::gamecore::SCRDataCtrlWork* const dataCtrlObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(dataCtrlAddr);

    uintptr_t goalPoint = reinterpret_cast<uintptr_t>(getGoalPointDataByAreaIdx(
        reinterpret_cast<void*>(dataCtrl), static_cast<uint32_t>(pathEx->gpIdx), pathEx->gpAreaType));

    ::manager::LayoutClass* selfLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)));
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint64_t* selfPosCell = reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(selfLayout->posPtr.addr));

    alignas(16) uint32_t rayStart[4];

    rayStart[2] = *reinterpret_cast<uint32_t*>(selfPosCell + 1);
    rayStart[3] = *reinterpret_cast<uint32_t*>(reinterpret_cast<uintptr_t>(selfPosCell) + 0xc);
    rayStart[0] = static_cast<uint32_t>(*selfPosCell);
    rayStart[1] = static_cast<uint32_t>(*selfPosCell >> 32);

    static thread_local const std::uintptr_t s_hitRecord = ::kernel::ps2mem::createPartition(0x50, 0x10);
    float* const hitRecord = reinterpret_cast<float*>(s_hitRecord);

    alignas(16) float attainPos[4];
    alignas(16) float selfFromGoalXZ[4];
    alignas(16) float playerFromGoalXZ[4];
    // sp+0xA0..0xDF, the one matrix iosRotMatrixY fills (a0 = sp+160 at 0x40192874 / 0x401928A4).
    alignas(16) float rotMat[16];
    alignas(16) float orbitOffset[4];
    alignas(16) float rayEnd[4];
    alignas(16) float wallPush[4];
    alignas(16) float wallPoint[4];

    // sp+0x70, the second contiguous quad (0x40192728 `sq v1,112(sp)`, lane 1 rewritten at
    // 0x40192730 / 0x4019273C).  Same reasoning; lanes 0x120->[0], 0x11c->[1], 0x118->[2],
    // 0x114->[3].
    alignas(16) uint32_t playerRayEnd[4];

    if (checkPlayerRay != 0) {
        uint64_t* playerPosCell =
            reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(dataCtrlObj->playerLayout->posPtr.addr));
        playerRayEnd[2] = *reinterpret_cast<uint32_t*>(playerPosCell + 1);
        playerRayEnd[3] = *reinterpret_cast<uint32_t*>(reinterpret_cast<uintptr_t>(playerPosCell) + 0xc);
        rayStart[1] = 0x41980000;  // 0x40192724 swc1 f0,100(sp) -- 19.0f
        playerRayEnd[0] = static_cast<uint32_t>(*playerPosCell);
        playerRayEnd[1] = 0x41980000;  // 0x40192730 swc1 f0,116(sp) -- 19.0f (delay slot)
        if (lowRay != 0) {
            playerRayEnd[1] = 0x41300000;  // 0x4019273C -- 11.0f
            rayStart[1] = 0x41300000;      // 0x40192740 -- 11.0f
        }

        rayHit = ::manager::ClipCollisionDirect(
            reinterpret_cast<int32_t*>(hitRecord), reinterpret_cast<float*>(rayStart),
            reinterpret_cast<float*>(playerRayEnd),
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossPathColiGroup)));
        if (rayHit == 0) {  // 4019275c bnel
            aiWork->revolutionRay = 1;
            return;
        }
        aiWork->revolutionRay = 0;
    }

    if (goalPoint != 0) {
        selfLayout = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)));
        vec4f vf12 = load(::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(selfLayout->posPtr.addr)));
        float* goalPos = reinterpret_cast<float*>(goalPoint);

        vec4f vf13 = load(goalPos);
        vf12 = vsub(vf12, vf13);
        store(selfFromGoalXZ, vf12);

        vec4f vf13_b =
            load(::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(dataCtrlObj->playerLayout->posPtr.addr)));
        vec4f vf14 = load(goalPos);
        vf13_b = vsub(vf13_b, vf14);
        store(playerFromGoalXZ, vf13_b);

        selfFromGoalXZ[1] = 0.0f;
        playerFromGoalXZ[1] = 0.0f;

        vf12 = load(selfFromGoalXZ);
        vf13 = vmul(vf12, vf12);
        ACC = vmulabc_x(VF00, vf13);
        ACC = vmaddabc_y(ACC, VF00, vf13);
        vf13 = vmaddbc_z(ACC, VF00, vf13);
        float Q = vrsqrt(VF00.w, vf13.w);
        vf12 = vmove_xyz(vf12, vmulq(vf12, Q));
        store(selfFromGoalXZ, vf12);

        vf12 = load(playerFromGoalXZ);
        vf13 = vmul(vf12, vf12);
        ACC = vmulabc_x(VF00, vf13);
        ACC = vmaddabc_y(ACC, VF00, vf13);
        vf13 = vmaddbc_z(ACC, VF00, vf13);
        Q = vrsqrt(VF00.w, vf13.w);
        vf12 = vmove_xyz(vf12, vmulq(vf12, Q));
        store(playerFromGoalXZ, vf12);

        float selfAngle = ::kernel::iosGetATan2fExact(selfFromGoalXZ[0], selfFromGoalXZ[2]);
        float playerAngle = ::kernel::iosGetATan2fExact(playerFromGoalXZ[0], playerFromGoalXZ[2]);

        float angleDelta = adjustAnglePI(playerAngle - selfAngle);

        int32_t rotDir = aiWork->revolutionDirection;
        if (rotDir == ::gamecore::kPoseidonRevolutionUnset) {
            aiWork->revolutionDirection = ::gamecore::kPoseidonRevolutionNegY;
            if (angleDelta < 0.0f) {
                rotDir = ::gamecore::kPoseidonRevolutionNegY;
            } else {
                rotDir = ::gamecore::kPoseidonRevolutionPosY;
                aiWork->revolutionDirection = ::gamecore::kPoseidonRevolutionPosY;
            }
        }

        if (rotDir == ::gamecore::kPoseidonRevolutionPosY) {
            float angle = angleDeg * 0x1.1df46ap-6f;  // 0x3C8EFA35, 40192880
            ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(rotMat), angle);
        } else {
            if (rotDir != ::gamecore::kPoseidonRevolutionNegY) {
                return;
            }
            float angle = -(angleDeg * 0x1.1df46ap-6f);  // 401928ac / 401928b4
            ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(rotMat), angle);
        }

        selfFromGoalXZ[3] = 0.0f;
        vf12 = load(selfFromGoalXZ);
        vf13 = load(rotMat + 0);
        vf14 = load(rotMat + 4);
        vec4f vf15 = load(rotMat + 8);
        vec4f vf16 = load(rotMat + 12);

        ACC = vmulabc_x(vf13, vf12);
        ACC = vmaddabc_y(ACC, vf14, vf12);
        ACC = vmaddabc_z(ACC, vf15, vf12);
        vf12 = vmaddbc_w(ACC, vf16, vf12);
        store(orbitOffset, vf12);

        vf12 = load(orbitOffset);
        vec4f vf13_c = qmtc2(orbitRadius);
        vf12 = vmulbc_xyz_x(vf12, vf13_c);
        store(orbitOffset, vf12);

        vf12 = load(orbitOffset);
        vf13 = load(goalPos);
        vf12 = vadd_xyz(vf12, vf13);
        store(attainPos, vf12);
        attainPos[3] = 1.0f;

        vec4f vf13_d = load(attainPos);
        vf12.x = *reinterpret_cast<float*>(&rayStart[0]);
        vf12.y = *reinterpret_cast<float*>(&rayStart[1]);
        vf12.z = *reinterpret_cast<float*>(&rayStart[2]);
        vf12.w = *reinterpret_cast<float*>(&rayStart[3]);
        vf12 = vsub(vf13_d, vf12);
        alignas(16) float probeVec[4];
        store(probeVec, vf12);
        probeVec[1] = 0.0f;

        vf12 = load(probeVec);
        vf13 = vmul(vf12, vf12);
        ACC = vmulabc_x(VF00, vf13);
        ACC = vmaddabc_y(ACC, VF00, vf13);
        vf13 = vmaddbc_z(ACC, VF00, vf13);
        Q = vrsqrt(VF00.w, vf13.w);
        vf12 = vmove_xyz(vf12, vmulq(vf12, Q));
        store(probeVec, vf12);

        vf12 = load(probeVec);
        vf13_c = qmtc2(probeLength);
        vf12 = vmulbc_xyz_x(vf12, vf13_c);
        store(probeVec, vf12);

        vf12 = load(attainPos);
        vf13 = load(probeVec);
        vf12 = vadd_xyz(vf12, vf13);
        store(rayEnd, vf12);
        *reinterpret_cast<float*>(rayEnd + 3) = 1.0f;

        rayHit = ::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<int32_t*>(hitRecord), reinterpret_cast<float*>(rayStart), rayEnd,
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup)),  // a3
            nullptr,                                                                             // t0 = 0
            nullptr,                                                                             // t1 = 0
            nullptr,                                                                             // t2 = 0
            reinterpret_cast<int32_t (*)(void*, void*)>(&slideJudgeFuncCallBack),                // t3
            nullptr);                                                                            // 0(sp) = 0
        if (rayHit != 0) {
            const float* resultVec =
                ::manager::GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(hitRecord));

            // 0x401929B4 lq / sq 272(sp), then sw zero,276(sp): the plane quad with lane 1 cleared.
            wallPush[0] = resultVec[0];
            wallPush[1] = 0.0f;
            wallPush[2] = resultVec[2];
            wallPush[3] = resultVec[3];

            vf12 = load(wallPush);
            vf13 = vmul(vf12, vf12);
            ACC = vmulabc_x(VF00, vf13);
            ACC = vmaddabc_y(ACC, VF00, vf13);
            vf13 = vmaddbc_z(ACC, VF00, vf13);
            Q = vrsqrt(VF00.w, vf13.w);
            vf12 = vmove_xyz(vf12, vmulq(vf12, Q));
            store(wallPush, vf12);

            vf12 = load(wallPush);
            vf13_c = qmtc2(probeLength);
            vf12 = vmulbc_xyz_x(vf12, vf13_c);
            store(wallPush, vf12);

            // 0x40192A00 lqc2 vf5,0(sp+0x50): the collision result's hit position (out = sp+0x10, +0x40).
            vf13 = load(hitRecord + 16);
            vf12 = load(wallPush);
            vf12 = vadd_xyz(vf13, vf12);
            store(wallPoint, vf12);
            wallPoint[3] = 1.0f;

            vf12 = load(wallPoint);
            vf13 = load(goalPos);
            vf12 = vsub(vf12, vf13);
            alignas(16) float orbitOffsetFromWall[4];
            store(orbitOffsetFromWall, vf12);
            orbitOffsetFromWall[1] = 0.0f;

            vf12 = load(orbitOffsetFromWall);
            vf13 = vmul(vf12, vf12);
            ACC = vmulabc_x(VF00, vf13);
            ACC = vmaddabc_y(ACC, VF00, vf13);
            vf13 = vmaddbc_z(ACC, VF00, vf13);
            Q = vrsqrt(VF00.w, vf13.w);
            vf12 = vmove_xyz(vf12, vmulq(vf12, Q));
            store(orbitOffsetFromWall, vf12);

            vf12 = load(orbitOffsetFromWall);
            vf13_c = qmtc2(orbitRadius);
            vf12 = vmulbc_xyz_x(vf12, vf13_c);
            store(orbitOffsetFromWall, vf12);

            vf12 = load(goalPos);
            vf13 = load(orbitOffsetFromWall);
            vf12 = vadd_xyz(vf12, vf13);
            store(attainPos, vf12);

            if (aiWork->revolutionDirection == ::gamecore::kPoseidonRevolutionNegY) {
                aiWork->revolutionDirection = ::gamecore::kPoseidonRevolutionPosY;
            } else if (aiWork->revolutionDirection == ::gamecore::kPoseidonRevolutionPosY) {
                aiWork->revolutionDirection = ::gamecore::kPoseidonRevolutionNegY;
            }
        }

        setAttainmentPosAndDirPos(static_cast<intptr_t>(dataCtrl), attainPos, reinterpret_cast<const void*>(goalPoint));
    }
}

// Exact port of SCRFuncPoseidonModifyGP2AttainPos (RETAIL GAMECORE 0x401931B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401866E0 -- path work, script control work and character work offsets
// UPGRADED: mods -- SCRFuncPoseidonModifyGP2AttainPos is hookable
inline void SCRFuncPoseidonModifyGP2AttainPos(uint64_t selfObj) {
    AOM_MOD_HOOK(SCRFuncPoseidonModifyGP2AttainPos, selfObj);
    ::gamecore::PoseidonWork* const aiWork =
        static_cast<::gamecore::PoseidonWork*>(GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(selfObj)));  // 401866fc
    uint8_t* dataCtrlWork =
        reinterpret_cast<uint8_t*>(getSCRDataCtrlWork(reinterpret_cast<void*>(selfObj)));  // 40186708
    ::gamecore::UserPathWorkEx* const dataCtrlWorkPathEx = reinterpret_cast<::gamecore::UserPathWorkEx*>(dataCtrlWork);
    ::gamecore::SCRDataCtrlWork* const dataCtrlWorkObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(dataCtrlWork);

    uint32_t idx1 = static_cast<uint32_t>(dataCtrlWorkPathEx->rootPointIdx);  // 40186714
    uint32_t idx2 = static_cast<uint32_t>(dataCtrlWorkPathEx->gpAreaType);    // 40186720

    uint8_t* rootPointData = static_cast<uint8_t*>(getRootPointDataByAreaIdx(dataCtrlWork, idx1, idx2));  // 4018671c

    uint32_t flag4064 = static_cast<uint32_t>(dataCtrlWorkObj->modeChanged);  // 40186728

    if (flag4064 != 0) {               // 4018672c
        aiWork->gp2AttainPending = 1;  // 40186738
    } else {
        if (rootPointData != nullptr) {                    // 40186740
            uint32_t flag4184 = aiWork->gp2AttainPending;  // 40186748
            if (flag4184 != 0) {                           // 4018674c
                // Reloc 0x40186750/758: sect8 base 0x4020aba0 + 0x33e8 = 0x4020df88
                uint32_t* dataArray = &poseidonGp2AttainPosTable();  // 40186750/758
                int32_t counter = 4;                                 // 40186754
                do {
                    uint32_t rootVal = static_cast<uint32_t>(
                        reinterpret_cast<::gamecore::UserPathRootPointData*>(rootPointData)->groupId);  // 40186760
                    uint32_t arrayVal0 = dataArray[0];                                                  // 40186764
                    uint32_t arrayVal1 = dataArray[1];                                                  // 40186770

                    if (rootVal == arrayVal0 || rootVal == arrayVal1) {  // 40186768/74
                        ::computePlayerMovementDirection(reinterpret_cast<void*>(selfObj),
                                                         reinterpret_cast<const std::uint8_t*>(dataArray));  // 40193250
                    }
                    counter--;       // 40186788
                    dataArray += 8;  // 32 bytes = 8 uint32_t                      // 40186790
                } while (counter >= 0);  // 4018678c
            }
            aiWork->gp2AttainPending = 0;  // 40186794
        }
    }
}

// Exact port of SCRFuncPoseidonResetRevolutionDirection (RETAIL GAMECORE 0x40193288)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401867B8 -- character work offsets
// UPGRADED: mods -- SCRFuncPoseidonResetRevolutionDirection is hookable
inline void SCRFuncPoseidonResetRevolutionDirection(void* obj) {
    AOM_MOD_HOOK(SCRFuncPoseidonResetRevolutionDirection, obj);
    ::gamecore::PoseidonWork* const aiWork =
        static_cast<::gamecore::PoseidonWork*>(GetSCRCharaAIWorkPtr(obj));  // 40193290: a0 forwarded
    aiWork->revolutionDirection = ::gamecore::kPoseidonRevolutionUnset;
}

// Exact port of SCRConditionPoseidonGetRevolutionRayChack (RETAIL GAMECORE 0x401932A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401867D8 -- character work offsets
// UPGRADED: mods -- SCRConditionPoseidonGetRevolutionRayChack is hookable
inline int SCRConditionPoseidonGetRevolutionRayChack(const char* aiWork) {
    AOM_MOD_HOOK(SCRConditionPoseidonGetRevolutionRayChack, aiWork);
    return reinterpret_cast<const ::gamecore::PoseidonWork*>(aiWork)->revolutionRay;
}

// Exact port of SCRFuncPoseidonMissAttackInit (RETAIL GAMECORE 0x401932C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401867F8 -- character work offsets
// UPGRADED: mods -- SCRFuncPoseidonMissAttackInit is hookable
inline void SCRFuncPoseidonMissAttackInit(char* aiWork, int32_t count) {
    AOM_MOD_HOOK(SCRFuncPoseidonMissAttackInit, aiWork, count);
    reinterpret_cast<::gamecore::PoseidonWork*>(aiWork)->missAttack = count;
}

// Exact port of SCRFuncPoseidonMissAttackAdd (RETAIL GAMECORE 0x401932F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40186820 -- character work offsets
// UPGRADED: mods -- SCRFuncPoseidonMissAttackAdd is hookable
inline void SCRFuncPoseidonMissAttackAdd(char* aiWork) {
    AOM_MOD_HOOK(SCRFuncPoseidonMissAttackAdd, aiWork);
    reinterpret_cast<::gamecore::PoseidonWork*>(aiWork)->missAttack -= 1;
}

// Exact port of SCRConditionPoseidonMissAttackCheck (RETAIL GAMECORE 0x40193318)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40186848 -- character work offsets
// UPGRADED: mods -- SCRConditionPoseidonMissAttackCheck is hookable
inline bool SCRConditionPoseidonMissAttackCheck(const char* aiWork) {
    AOM_MOD_HOOK(SCRConditionPoseidonMissAttackCheck, aiWork);
    return reinterpret_cast<const ::gamecore::PoseidonWork*>(aiWork)->missAttack < 1;
}

// Exact port of SCRFuncPoseidonSetPlayerTerrLog (RETAIL GAMECORE 0x40193340)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40186870 -- character work offsets
// UPGRADED: mods -- SCRFuncPoseidonSetPlayerTerrLog is hookable
inline void SCRFuncPoseidonSetPlayerTerrLog(void* selfObj, int terrLog) {
    AOM_MOD_HOOK(SCRFuncPoseidonSetPlayerTerrLog, selfObj, terrLog);
    ::gamecore::PoseidonWork* const aiWork = static_cast<::gamecore::PoseidonWork*>(GetSCRCharaAIWorkPtr(selfObj));
    if (static_cast<uint32_t>(terrLog - 1) < 2) {
        aiWork->playerTerrLog = terrLog;
    }
}

// Exact port of SCRFuncPoseidonResetPlayerTerrLog (RETAIL GAMECORE 0x40193378)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401868A8 -- character work offsets
// UPGRADED: mods -- SCRFuncPoseidonResetPlayerTerrLog is hookable
inline void SCRFuncPoseidonResetPlayerTerrLog(void* obj) {
    AOM_MOD_HOOK(SCRFuncPoseidonResetPlayerTerrLog, obj);
    ::gamecore::PoseidonWork* const aiWork =
        static_cast<::gamecore::PoseidonWork*>(GetSCRCharaAIWorkPtr(obj));  // 40193380: a0 forwarded
    aiWork->playerTerrLog = 0;
}

// Exact port of SCRConditionPoseidonGetPlayerTerrLog (RETAIL GAMECORE 0x40193398)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401868C8 -- character work offsets
// UPGRADED: mods -- SCRConditionPoseidonGetPlayerTerrLog is hookable
inline bool SCRConditionPoseidonGetPlayerTerrLog(void* selfObj, std::int32_t terrLog) {
    AOM_MOD_HOOK(SCRConditionPoseidonGetPlayerTerrLog, selfObj, terrLog);
    ::gamecore::PoseidonWork* const aiWork = static_cast<::gamecore::PoseidonWork*>(GetSCRCharaAIWorkPtr(selfObj));
    bool matches;
    if (terrLog == 1) {
        matches = (aiWork->playerTerrLog == 1);
    } else if (terrLog == 2) {
        matches = (aiWork->playerTerrLog == 2);
    } else {
        matches = false;
    }
    return matches;
}

}  // namespace gamecore
inline int32_t AI_CheckDamage_SoundBow(uintptr_t unused, uintptr_t target);  // ai/small_manager_update.h, global scope
namespace gamecore {
inline int32_t AI_CheckDamage_Sword(void* obj);  // ai/ai_util/damage_checks.h

// Exact port of kiteSelectMoveRequest (RETAIL GAMECORE 0x401A1A90)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40192608 -- kite work offsets, retail request tables, sword and sound-bow damage also latch +0x7C0
// UPGRADED: mods -- kiteSelectMoveRequest is hookable
inline void kiteSelectMoveRequest(::gamecore::KiteWork* kiteWork) {
    AOM_MOD_HOOK(kiteSelectMoveRequest, kiteWork);
    const std::int32_t self = ::kernel::isysGetThisSubThread();
    void* const selfObj = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(self));
    ::gamecore::KiteWork* const w = kiteWork;

    // Jump table 0x40232170 on +0x278 - 2: requests 2/4/5/6/20 move +0x26C when +0x260 is 29/30/31/31/30.
    w->unused_moveRequestAccepted = 0;
    {
        int need = -1;
        switch (w->prevRequest) {
        case kKiteMoveTakeoff:
            need = kKiteCtrlTakeoff;
            break;
        case kKiteMoveFly:
            need = kKiteCtrlFly;
            break;
        case kKiteMoveSurf:
            need = kKiteCtrlSurfing;
            break;
        case kKiteMoveDive:
            need = kKiteCtrlSurfing;
            break;
        case kKiteMoveHold:
            need = kKiteCtrlFly;
            break;
        default:
            break;
        }
        if (need >= 0 && w->controlMode == need) {
            w->moveRequest = w->prevRequest;
            w->unused_moveRequestAccepted = 1;
        }
    }

    // Jump table 0x402321C0 on +0x27C: 0/7/9/13/14/15/16/19 move +0x26C to the same value.
    switch (w->request) {
    case kKiteMoveStand:
    case kKiteMoveFlyToPoint:
    case kKiteMoveLandApproach:
    case kKiteMoveLandAbort:
    case kKiteMoveLand:
    case kKiteMovePerch:
    case kKiteMoveLeave:
    case kKiteMoveDeathLandHit:
        w->moveRequest = w->request;
        w->unused_moveRequestAccepted = 1;
        break;
    default:
        break;
    }

    if (w->moveRequest >= kKiteMoveDeath)
        return;
    if (w->controlMode == kKiteCtrlDeath) {
        w->moveRequest = kKiteMoveDeath;
        w->unused_moveRequestAccepted = 1;
        w->damageFrames = 0;
        return;
    }
    if (w->damageFrames != 0)
        return;
    if (AI_CheckDamage_Bow(0, selfObj) != 0 || AI_CheckDamage_Sword(selfObj) != 0 ||
        ::AI_CheckDamage_SoundBow(0, static_cast<std::uintptr_t>(static_cast<std::uint32_t>(self))) != 0 ||
        (w->checkImpact != 0 && AI_CheckDamage_Impact(0, selfObj) != 0))
        w->damageFrames = 1;
}

// Exact port of namazuSelectMoveRequest (RETAIL GAMECORE 0x401B7028)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A2F10 -- a sound-arrow hit (AI_CheckDamage_SoundBow) counts like a bow hit
// UPGRADED: mods -- namazuSelectMoveRequest is hookable
inline void namazuSelectMoveRequest(::gamecore::NamazuWork* namazu) {
    AOM_MOD_HOOK(namazuSelectMoveRequest, namazu);
    void* selfObj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    int prevMode = namazu->prevMode;
    const int ctrlMode = namazu->controlMode;
    namazu->moveRequestAccepted = 0;

    // Jump table 0x40232780 on +0x160 - 1 (not in handler address order): each request 1..13 moves +0x15C to
    // the request when +0x150 holds the value below; request 5 has no handler.
    static constexpr int kNeed150[13] = {
        kNamazuCtrlMove, kNamazuCtrlTurn, kNamazuCtrlDefault, kNamazuCtrlMove, 0,
        kNamazuCtrlTurn, kNamazuCtrlMove, kNamazuCtrlTurn,    kNamazuCtrlTurn, kNamazuCtrlTurn,
        kNamazuCtrlTurn, kNamazuCtrlMove, kNamazuCtrlTurn};
    if (static_cast<unsigned int>(prevMode - 1) < 13 && prevMode != 5 && ctrlMode == kNeed150[prevMode - 1]) {
        namazu->moveRequest = prevMode;
        namazu->moveRequestAccepted = 1;
    }

    // Convergence point: check a0 == 37
    if (ctrlMode == kNamazuCtrlDeath) {
        // handle37: set final state
        if (prevMode == ::gamecore::kNamazuMoveDead) {
            namazu->moveRequest = ::gamecore::kNamazuMoveDead;
            namazu->moveRequestAccepted = 1;
        } else {
            namazu->moveRequestAccepted = 1;
            namazu->moveRequest = ::gamecore::kNamazuMoveDamage;
        }
    } else {
        // a0 != 37: call helper chain, then dispatch handle37
        // 401b71bc / 401b71d0: the bow check, then the sound-arrow check, each a likely branch to handle37.
        int result = AI_CheckDamage_Bow(0, selfObj);
        if (result == 0)
            result = ::AI_CheckDamage_SoundBow(0, static_cast<uintptr_t>(reinterpret_cast<std::uintptr_t>(selfObj)));
        if (result != 0) {
            // Fall through to handle37
            if (prevMode == ::gamecore::kNamazuMoveDead) {
                namazu->moveRequest = ::gamecore::kNamazuMoveDead;
                namazu->moveRequestAccepted = 1;
            } else {
                namazu->moveRequestAccepted = 1;
                namazu->moveRequest = ::gamecore::kNamazuMoveDamage;
            }
        } else {
            int v304 = namazu->impactDamageOn;
            if (v304 == 0) {
                return;
            }
            int result2 = AI_CheckDamage_Impact(0, selfObj);
            if (result2 == 0) {
                return;
            }
            if (prevMode == ::gamecore::kNamazuMoveDead) {
                namazu->moveRequest = ::gamecore::kNamazuMoveDead;
                namazu->moveRequestAccepted = 1;
            } else {
                namazu->moveRequestAccepted = 1;
                namazu->moveRequest = ::gamecore::kNamazuMoveDamage;
            }
        }
    }
}

// Exact port of nico_poseidonToothFTexAnimStrat (RETAIL GAMECORE 0x40192EA0)
// UPGRADED: mods -- nico_poseidonToothFTexAnimStrat is hookable
inline void nico_poseidonToothFTexAnimStrat() {
    AOM_MOD_HOOK(nico_poseidonToothFTexAnimStrat);
    const std::uintptr_t poseidonWork =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    bootTexAlphaAnim(1.0f, 0x1.999998p-5f, poseidonWork,
                     cell::gamecore::poseidonToothFTexAnim);  // tail j @0x40192ED4
}

// Exact port of nico_poseidonToothFTexAnimEnd (RETAIL GAMECORE 0x40192EE0)
// UPGRADED: mods -- nico_poseidonToothFTexAnimEnd is hookable
inline void nico_poseidonToothFTexAnimEnd() {
    AOM_MOD_HOOK(nico_poseidonToothFTexAnimEnd);
    const std::uintptr_t poseidonWork =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    bootTexAlphaAnim(0.0f, -0x1.999998p-5f, poseidonWork,
                     cell::gamecore::poseidonToothFTexAnim);  // tail j @0x40192F10
}

// Exact port of nico_poseidonToothRTexAnimStrat (RETAIL GAMECORE 0x40192F18)
// UPGRADED: mods -- nico_poseidonToothRTexAnimStrat is hookable
inline void nico_poseidonToothRTexAnimStrat() {
    AOM_MOD_HOOK(nico_poseidonToothRTexAnimStrat);
    const std::uintptr_t poseidonWork =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    const std::uintptr_t work = poseidonWork;

    bootTexAlphaAnim(1.0f, 0x1.999998p-5f, work, cell::gamecore::poseidonToothRTexAnim);   // jal @0x40192F4C
    bootTexAlphaAnim(0.0f, -0x1.999998p-5f, work, cell::gamecore::poseidonToothFTexAnim);  // tail j @0x40192F78
}

// Exact port of nico_poseidonToothRTexAnimEnd (RETAIL GAMECORE 0x40192F80)
// UPGRADED: mods -- nico_poseidonToothRTexAnimEnd is hookable
inline void nico_poseidonToothRTexAnimEnd() {
    AOM_MOD_HOOK(nico_poseidonToothRTexAnimEnd);
    const std::uintptr_t poseidonWork =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    bootTexAlphaAnim(0.0f, -0x1.999998p-5f, poseidonWork,
                     cell::gamecore::poseidonToothRTexAnim);  // tail j @0x40192FB0
}

// Exact port of nico_poseidonToothLTexAnimStrat (RETAIL GAMECORE 0x40192FB8)
// UPGRADED: mods -- nico_poseidonToothLTexAnimStrat is hookable
inline void nico_poseidonToothLTexAnimStrat() {
    AOM_MOD_HOOK(nico_poseidonToothLTexAnimStrat);
    const std::uintptr_t poseidonWork =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    const std::uintptr_t work = poseidonWork;

    bootTexAlphaAnim(1.0f, 0x1.999998p-5f, work, cell::gamecore::poseidonToothLTexAnim);   // jal @0x40192FEC
    bootTexAlphaAnim(0.0f, -0x1.999998p-5f, work, cell::gamecore::poseidonToothFTexAnim);  // tail j @0x40193018
}

// Exact port of nico_poseidonToothLTexAnimEnd (RETAIL GAMECORE 0x40193020)
// UPGRADED: mods -- nico_poseidonToothLTexAnimEnd is hookable
inline void nico_poseidonToothLTexAnimEnd() {
    AOM_MOD_HOOK(nico_poseidonToothLTexAnimEnd);
    const std::uintptr_t texObj =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    bootTexAlphaAnim(0.0f, -0x1.999998p-5f, texObj, cell::gamecore::poseidonToothLTexAnim);  // tail j @0x40193050
}

// Exact port of SCRFuncPoseidonAngryCountAdd (RETAIL GAMECORE 0x401933F8)
// UPGRADED: mods -- SCRFuncPoseidonAngryCountAdd is hookable
inline void SCRFuncPoseidonAngryCountAdd(int32_t obj) {
    AOM_MOD_HOOK(SCRFuncPoseidonAngryCountAdd, obj);
    void* work = GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)));
    static_cast<::gamecore::PoseidonWork*>(work)->angryCount += 1;
}

// Exact port of SCRFuncPoseidonAngryCountInit (RETAIL GAMECORE 0x40193420)
// UPGRADED: mods -- SCRFuncPoseidonAngryCountInit is hookable
inline void SCRFuncPoseidonAngryCountInit(int32_t obj) {
    AOM_MOD_HOOK(SCRFuncPoseidonAngryCountInit, obj);
    void* poseidonWork = GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)));
    static_cast<::gamecore::PoseidonWork*>(poseidonWork)->angryCount = 0;
}

// Exact port of SCRConditionPoseidonDamageCoreTime (RETAIL GAMECORE 0x40193470)
// UPGRADED: mods -- SCRConditionPoseidonDamageCoreTime is hookable
//   UNRECOVERABLE: PS2 EABI draws GPR ($4) and FP ($f12) argument registers from independent
//   pools, so (float,int) and (int,float) compile to byte-identical PS2 code — the C parameter
//   ORDER is undecidable here.  CHOICE: threshold first.  Tie-breaker: keeps the one parameter
//   this port already had in position 1 (it has no call sites to disagree with).
inline int SCRConditionPoseidonDamageCoreTime(float threshold, int32_t obj) {
    AOM_MOD_HOOK(SCRConditionPoseidonDamageCoreTime, threshold, obj);
    void* poseidonWork = GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)));
    float currentTime = static_cast<::gamecore::PoseidonWork*>(poseidonWork)->damageCoreTime;

    return (threshold <= currentTime) ? 1 : 0;
}

// Exact port of SCRConditionPoseidonDamageFlagSet (RETAIL GAMECORE 0x401934A8)
// UPGRADED: mods -- SCRConditionPoseidonDamageFlagSet is hookable
inline void SCRConditionPoseidonDamageFlagSet(void* obj) {
    AOM_MOD_HOOK(SCRConditionPoseidonDamageFlagSet, obj);
    ::gamecore::PoseidonWork* const work =
        static_cast<::gamecore::PoseidonWork*>(GetSCRCharaAIWorkPtr(obj));  // 401934b0: a0 forwarded
    work->damageFlag = 1;
}

// Exact port of SCRConditionPoseidonDamageFlagReset (RETAIL GAMECORE 0x401934D0)
// UPGRADED: mods -- SCRConditionPoseidonDamageFlagReset is hookable
inline void SCRConditionPoseidonDamageFlagReset(void* obj) {
    AOM_MOD_HOOK(SCRConditionPoseidonDamageFlagReset, obj);
    ::gamecore::PoseidonWork* const work =
        static_cast<::gamecore::PoseidonWork*>(GetSCRCharaAIWorkPtr(obj));  // 401934d8: a0 forwarded
    work->damageCoreTime = 0.0f;
    work->damageFlag = 0;
}

// Exact port of SCRConditionPoseidonDamageCoreTimeMain (RETAIL GAMECORE 0x401934F8)
// UPGRADED: mods -- SCRConditionPoseidonDamageCoreTimeMain is hookable
inline void SCRConditionPoseidonDamageCoreTimeMain(int32_t obj) {
    AOM_MOD_HOOK(SCRConditionPoseidonDamageCoreTimeMain, obj);
    void* poseidonWork = GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)));
    ::gamecore::PoseidonWork* const work = static_cast<::gamecore::PoseidonWork*>(poseidonWork);

    int damageMode = work->damageFlag;
    if (damageMode != 0) {
        float* timerPtr = &work->damageCoreTime;
        *timerPtr += gcGlobal()->gameDelta;
    }
}

// Exact port of SCRConditionPoseidonLessDistanceToGameobjWolrdXZ (RETAIL GAMECORE 0x40193538)
// UPGRADED: mods -- SCRConditionPoseidonLessDistanceToGameobjWolrdXZ is hookable
// "Wolrd" is the binary's own spelling of the symbol.
// UNRECOVERABLE: the C parameter ORDER of the float and the object reference.  PS2 EABI draws
// GPR and FP argument registers from independent pools, so f12 (the threshold) and t3 (the
// packed reference) carry no relative order in the encoding -- every permutation compiles to
// byte-identical PS2 code.  Also undecidable: how many unused GPR slots precede t3 (a0..a3 and
// t0..t2 are never read).  CHOICE: `(float distThreshold, uint32_t* gameObjRef)`.  TIE-BREAKER:
// the float first matches the FP pool's own order, and the other NICO-script commands declare
// only the registers they read.  Nothing in src/ calls this symbol: it is a script-VM entry
// point whose data lives in NICO.DAT.
inline int32_t SCRConditionPoseidonLessDistanceToGameobjWolrdXZ(float distThreshold, uint32_t* gameObjRef) {
    AOM_MOD_HOOK(SCRConditionPoseidonLessDistanceToGameobjWolrdXZ, distThreshold, gameObjRef);
    // Packed script-data reference decode from $t3 (no array index/stride term).
    int32_t gameObj;
    uint32_t off = *gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask;  // 40193548/58
    if (off == 0) {                                                     // 4019355c
        gameObj = 0;                                                    // 40193570
    } else {
        gameObj = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(gameObjRef) - off);  // 40193564/6c
    }
    if (gameObj == 0 || gameObj == DldSysUndefSymbol) {  // 40193574 / 80 (beql)
        gameObj = 0;                                     // 40193584 / 90
    } else {
        gameObj =
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(gameObj))
                                     ->dataAdrs);  // 4019358c
    }

    // 40193594/9c: gcGlobalVar (0x4022C4F0) + 0x2B0, the player group.
    const int64_t selfObj = SCRGetFirstObj(  // 40193598
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));
    ::manager::LayoutClass* const selfLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)));  // 401935a0

    if (gameObj == 0) {  // 401935a8
        return 0;        // 401935cc/d0
    }
    const int32_t objHandle = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(gameObj))->loadedObj);  // 401935b0
    if (objHandle == 0) {  // 401935b4 (beql)
        return 0;          // 401935b8
    }
    if (::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle))) ==
        0) {       // 401935bc / c4
        return 0;  // 401935cc/d0
    }

    ::manager::LayoutClass* const targetLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)));  // 401935d8/dc
    const float* selfPos = ::kernel::ps2mem::ps2ptr<const float>(                                        // 401935e0
        static_cast<uint32_t>(static_cast<int32_t>(selfLayout->posPtr.addr)));
    const float* targetPos = ::kernel::ps2mem::ps2ptr<const float>(  // 401935e4
        static_cast<uint32_t>(static_cast<int32_t>(targetLayout->posPtr.addr)));

    // vsub.xyzw computes all four lanes; vmul.xz then squares only x and z (y and w keep the
    // subtraction result, untouched), and vaddz.x folds z into x.  Only vf7.x is ever read
    // afterwards, so the y and w lanes are dead.
    const float dx = targetPos[0] - selfPos[0];                // 401935f0 (x lane)
    const float dz = targetPos[2] - selfPos[2];                // 401935f0 (z lane)
    const float distanceXZ = ::vu0::vsqrt(dx * dx + dz * dz);  // 401935f4/f8/fc..40193608

    return (distanceXZ <= distThreshold) ? 1 : 0;  // 4019360c/10/14/18
}

// Exact port of SCRFuncPoseidonAngryMain (RETAIL GAMECORE 0x40193638)
// UPGRADED: mods -- SCRFuncPoseidonAngryMain is hookable
// UNRECOVERABLE: parameter ORDER.  a0/a1 (GPR pool) carry the script object and the count
// threshold while f12 (FP pool) carries the time threshold, and the PS2 EABI draws the two
// pools independently — so (obj, count, time), (obj, time, count) and (time, obj, count) all
// compile to byte-identical PS2 code.  CHOICE: the GPRs in a0,a1 order followed by the float.
// Tie-breaker: it keeps `obj` first, matching SCRFuncPoseidonAngryCountAdd/Init above, which
// are the two functions that write the very cells this one reads.  Nothing in src/ calls this
// symbol, so no call site constrains it.
//
// v0 is never written after the callee returns, so this is void.
inline void SCRFuncPoseidonAngryMain(int32_t obj, int32_t angryCountThreshold, float timeThreshold) {
    AOM_MOD_HOOK(SCRFuncPoseidonAngryMain, obj, angryCountThreshold, timeThreshold);
    void* poseidonWork = GetSCRCharaAIWorkPtr(  // 4019364c
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)));
    ::gamecore::PoseidonWork* const work = static_cast<::gamecore::PoseidonWork*>(poseidonWork);

    int32_t* angryCount = &work->angryCount;
    float* angryTimer = &work->angryTimer;

    if (*angryCount < angryCountThreshold) {  // 4019365c/60
        return;
    }

    // 40193668/40193670: gcGlobalVar+0x180, the per-frame delta.
    const float dt = gcGlobal()->gameDelta;

    const float advanced = *angryTimer + dt;  // 4019366c/74
    *angryTimer = advanced;                   // 40193680 -- PLAIN bc1f delay slot: always

    if (timeThreshold <= advanced) {  // 40193678/7c
        *angryCount = 0;              // 40193684
        *angryTimer = 0.0f;           // 40193688
    }
}

// Exact port of SCRFuncPoseidonToothMiLTexAnimStrat (RETAIL GAMECORE 0x401936A0)
// UPGRADED: mods -- SCRFuncPoseidonToothMiLTexAnimStrat is hookable
inline void SCRFuncPoseidonToothMiLTexAnimStrat(void* obj) {
    AOM_MOD_HOOK(SCRFuncPoseidonToothMiLTexAnimStrat, obj);
    // retail 401936AC jal; delay slot 401936B0 is `daddu s0,a0,zero`, which SAVES a0.
    void* aiWorkPtr = reinterpret_cast<void*>(GetSCRCharaAIWorkPtr(obj));
    uint32_t* flagsPtr = &static_cast<::gamecore::PoseidonWork*>(aiWorkPtr)->toothTexFlags;
    uint32_t flags = *flagsPtr;

    bool shouldInitAnim = false;

    if ((flags & kPoseidonToothLTexIn) == 0) {
        if ((flags & kPoseidonToothLTexOut) == kPoseidonToothLTexOut) {
            flags ^= kPoseidonToothLTexOut;
            *flagsPtr = flags;
        }
        flags |= kPoseidonToothLTexIn;
        shouldInitAnim = true;
        *flagsPtr = flags;
    }

    if (shouldInitAnim) {
        // Tail call bootTexAlphaAnim with params:
        // f12=1.0f (0x3f800000), f13=0.05f (0x3d4ccccc), a0=obj, a1=0x4023d8f0
        bootTexAlphaAnim(
            1.0f,            // 0x3F800000
            0x1.999998p-5f,  // 0x3D4CCCCC (0.05f would be 0x3D4CCCCD)
            reinterpret_cast<uint64_t>(obj),
            static_cast<uint64_t>(cell::gamecore::poseidonToothMiLTexAnim)  // reloc 0x401936cc / 0x40193760
        );
    }
}

// Exact port of SCRFuncPoseidonToothMiLTexAnimEnd (RETAIL GAMECORE 0x40193738)
// UPGRADED: mods -- SCRFuncPoseidonToothMiLTexAnimEnd is hookable
inline void SCRFuncPoseidonToothMiLTexAnimEnd(void* obj) {
    AOM_MOD_HOOK(SCRFuncPoseidonToothMiLTexAnimEnd, obj);
    // retail 40193744 jal; delay slot 40193748 is `daddu s0,a0,zero`, which SAVES a0.
    void* aiWorkPtr = reinterpret_cast<void*>(GetSCRCharaAIWorkPtr(obj));
    uint32_t* flagsPtr = &static_cast<::gamecore::PoseidonWork*>(aiWorkPtr)->toothTexFlags;
    uint32_t flags = *flagsPtr;

    bool shouldInitAnim = false;

    if ((flags & kPoseidonToothLTexOut) == 0) {
        if ((flags & kPoseidonToothLTexIn) == kPoseidonToothLTexIn) {
            flags ^= kPoseidonToothLTexIn;
            *flagsPtr = flags;
        }
        flags |= kPoseidonToothLTexOut;
        shouldInitAnim = true;
        *flagsPtr = flags;
    }

    if (shouldInitAnim) {
        // Tail call bootTexAlphaAnim with params:
        // f12=0.0f (0x00000000), f13=-0.05f (0xbd4ccccc), a0=obj, a1=0x4023d8f0
        bootTexAlphaAnim(
            0.0f,
            -0x1.999998p-5f,  // 0xBD4CCCCC
            reinterpret_cast<uint64_t>(obj),
            static_cast<uint64_t>(cell::gamecore::poseidonToothMiLTexAnim)  // reloc 0x401936cc / 0x40193760
        );
    }
}

// Exact port of SCRFuncPoseidonToothMiFTexAnimStrat (RETAIL GAMECORE 0x401937C8)
// UPGRADED: mods -- SCRFuncPoseidonToothMiFTexAnimStrat is hookable
inline void SCRFuncPoseidonToothMiFTexAnimStrat(void* obj) {
    AOM_MOD_HOOK(SCRFuncPoseidonToothMiFTexAnimStrat, obj);
    void* aiWorkPtr = reinterpret_cast<void*>(GetSCRCharaAIWorkPtr(obj));
    uint32_t* flagsPtr = &static_cast<::gamecore::PoseidonWork*>(aiWorkPtr)->toothTexFlags;
    uint32_t flags = *flagsPtr;

    bool shouldInitAnim = false;

    if ((flags & kPoseidonToothFTexIn) == 0) {
        if ((flags & kPoseidonToothFTexOut) == kPoseidonToothFTexOut) {
            flags ^= kPoseidonToothFTexOut;
            *flagsPtr = flags;
        }
        flags |= kPoseidonToothFTexIn;
        shouldInitAnim = true;
        *flagsPtr = flags;
    }

    if (shouldInitAnim) {
        // Tail call bootTexAlphaAnim with params:
        // f12=1.0f (0x3f800000), f13=0.05f (0x3d4ccccc), a0=obj, a1=0x4023d908
        bootTexAlphaAnim(1.0f,            // 0x3F800000
                         0x1.999998p-5f,  // 0x3D4CCCCC (0.05f would be 0x3D4CCCCD)
                         reinterpret_cast<uint64_t>(obj),
                         static_cast<uint64_t>(cell::gamecore::poseidonToothMiFTexAnim)  // reloc 0x401937fc
        );
    }
}

// Exact port of SCRFuncPoseidonToothMiFTexAnimEnd (RETAIL GAMECORE 0x40193860)
// UPGRADED: mods -- SCRFuncPoseidonToothMiFTexAnimEnd is hookable
inline void SCRFuncPoseidonToothMiFTexAnimEnd(void* obj) {
    AOM_MOD_HOOK(SCRFuncPoseidonToothMiFTexAnimEnd, obj);
    void* poseidonWork = GetSCRCharaAIWorkPtr(obj);
    uint32_t* flagsPtr = &static_cast<::gamecore::PoseidonWork*>(poseidonWork)->toothTexFlags;
    uint32_t flags = *flagsPtr;

    bool shouldInitAnim = false;

    if ((flags & kPoseidonToothFTexOut) == 0) {
        if ((flags & kPoseidonToothFTexIn) == kPoseidonToothFTexIn) {
            flags ^= kPoseidonToothFTexIn;
            *flagsPtr = flags;
        }
        flags |= kPoseidonToothFTexOut;
        shouldInitAnim = true;
        *flagsPtr = flags;
    }

    if (shouldInitAnim) {
        bootTexAlphaAnim(0.0f, -0x1.999998p-5f, reinterpret_cast<std::uintptr_t>(obj),
                         cell::gamecore::poseidonToothMiFTexAnim);
    }
}

// Exact port of SCRFuncPoseidonToothMiRTexAnimStrat (RETAIL GAMECORE 0x401938F0)
// UPGRADED: mods -- SCRFuncPoseidonToothMiRTexAnimStrat is hookable
inline void SCRFuncPoseidonToothMiRTexAnimStrat(void* obj) {
    AOM_MOD_HOOK(SCRFuncPoseidonToothMiRTexAnimStrat, obj);
    void* poseidonWork = GetSCRCharaAIWorkPtr(obj);
    uint32_t* flagsPtr = &static_cast<::gamecore::PoseidonWork*>(poseidonWork)->toothTexFlags;
    uint32_t flags = *flagsPtr;

    bool shouldInitAnim = false;

    if ((flags & kPoseidonToothRTexIn) == 0) {
        if ((flags & kPoseidonToothRTexOut) == kPoseidonToothRTexOut) {
            flags ^= kPoseidonToothRTexOut;
            *flagsPtr = flags;
        }
        flags |= kPoseidonToothRTexIn;
        shouldInitAnim = true;
        *flagsPtr = flags;
    }

    if (shouldInitAnim) {
        bootTexAlphaAnim(1.0f, 0x1.999998p-5f, reinterpret_cast<std::uintptr_t>(obj),
                         cell::gamecore::poseidonToothMiRTexAnim);
    }
}

// Exact port of SCRFuncPoseidonToothMiRTexAnimEnd (RETAIL GAMECORE 0x40193988)
// UPGRADED: mods -- SCRFuncPoseidonToothMiRTexAnimEnd is hookable
inline void SCRFuncPoseidonToothMiRTexAnimEnd(void* obj) {
    AOM_MOD_HOOK(SCRFuncPoseidonToothMiRTexAnimEnd, obj);
    void* poseidonWork = GetSCRCharaAIWorkPtr(obj);                                             // 40193994
    uint32_t* flagsPtr = &static_cast<::gamecore::PoseidonWork*>(poseidonWork)->toothTexFlags;  // 4019399c
    uint32_t flags = *flagsPtr;                                                                 // 401939a4

    bool shouldInitAnim = false;  // 401939c8 t1 = 0

    if ((flags & kPoseidonToothRTexOut) == 0) {                        // 401939b4/cc
        if ((flags & kPoseidonToothRTexIn) == kPoseidonToothRTexIn) {  // 401939c4/d4
            flags ^= kPoseidonToothRTexIn;                             // 401939dc
            *flagsPtr = flags;                                         // 401939e0
        }
        flags |= kPoseidonToothRTexOut;  // 401939d8 / e8
        shouldInitAnim = true;           // 401939ec
        *flagsPtr = flags;               // 401939f0
    }

    if (shouldInitAnim) {  // 401939f4
        // 0x40193A00 `j bootTexAlphaAnim`.  a0 = s0 = this function's own obj; f12 = 0.0f
        // (`mtc1 zero,f12` 0x401939AC); f13 = 0xBD4CCCCC (0x401939B8/BC); a1 = 0x4022D920
        // (reloc sect=5 symBase=0x4022C290 addend 0x1690).
        bootTexAlphaAnim(0.0f, -0x1.999998p-5f,  // 40193a00
                         reinterpret_cast<std::uintptr_t>(obj), cell::gamecore::poseidonToothMiRTexAnim);
    }
}

}  // namespace gamecore
