#pragma once
#include "../../kernel/isys/sheet_header_struct.h"

#include "../../kernel/math/vec.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../ios/isys_accessors.h"

#include <cstdint>
#include <cstdlib>
#include <cmath>
#include "../../kernel/math/ios_math.h"  // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../../kernel/isys/xff_import_backend.h"
#include "../../manager/character/character_class_struct.h"
#include "../../kernel/platform/coop_horse_backend.h"  // riddenHorse (UPGRADED)
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../path/path_info_struct.h"
#include "../script/character_work_struct.h"
#include "../script/scr_mode_status_struct.h"

// getPathInfo (GAMECORE 0x401DA258) -- GLOBAL scope, the only scope with a body.
extern intptr_t getPathInfo(void* work);

namespace gamecore {

extern void DebugDispRadiusIndicator(const void* pos, float f12, float f13, float f14, float f15);

// Horse control work — base at CharaAIWork+0x3cf0
// Known offsets within this sub-struct (confirmed from decompilation):
constexpr int HORSE_CTRL_FINAL_ATTAIN_WALK = 0x30;  // from setFinalAttainWalkHorseCtrlWork
constexpr int HORSE_CTRL_DASH = 0x34;               // from setDashHorseCtrlWork
constexpr int HORSE_CTRL_WALL_STOP = 0x38;          // from setWallStopHorseCtrlWork
constexpr int HORSE_CTRL_ALLOW_MAX = 0x3c;          // from setAllowMaxSpeedHorseCtrlWork
constexpr int HORSE_CTRL_LIMIT_MODE = 0x40;         // from setLimitModeHorseCtrlWork
constexpr int HORSE_CTRL_MAX_SPEED_PTR = 0x78;      // from setAllowMaxSpeedHorseCtrlWork (pointer)
// deleteHorseCtrlWork = nop (confirmed)

// Horse bridle types (from nico_setHorseBridle* decompilation)
namespace HorseBridleType {
constexpr int DOUBLE_SHORT = 0;  // nico_setHorseBridleDoubleShort
constexpr int LEFT_LONG = 1;     // nico_setHorseBridleLeftLong
constexpr int RIGHT_LONG = 2;    // nico_setHorseBridleRightLong
constexpr int DOUBLE_LONG = 3;   // nico_setHorseBridleDoubleLong
}
constexpr int AIWORK_PATH_WORK_BASE = 0x3c28;   // from createUserPathWork
constexpr int AIWORK_PATH_WORK_INDEX = 0x3c2c;  // path work index

// Forward declare from player.h

// Global: horse stand-by flag at 0x4022d5a8 (retail-only)
extern int32_t g_horseStandByFlag;

inline void setAttainmentPos(intptr_t pathInfo, const void* pos);
// Exact port of SCRFuncHorseEscapeFromBoss (RETAIL GAMECORE 0x4015BBE0)
// UPGRADED: mods -- SCRFuncHorseEscapeFromBoss is hookable
inline void SCRFuncHorseEscapeFromBoss(void* scriptObj, float escapeDistance) {
    AOM_MOD_HOOK(SCRFuncHorseEscapeFromBoss, scriptObj, escapeDistance);
    extern SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);  // get entity from script obj (MANAGER)

    // Stack layout:
    // sp+0: temp vec4 (16 bytes)
    float tempVec[4];

    void* bossObj =
        reinterpret_cast<void*>(static_cast<uintptr_t>(::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)))));  // retail gcGlobalVar+0x2B8 group cell
    if (bossObj == nullptr) {
        return;
    }

    // Get entity info for script target and boss
    void* scriptEntity = ::gamecore::getSCRDataCtrlWork(scriptObj);
    ::manager::LayoutClass* targetInfo = ::manager::GetLayoutClass(static_cast<uint8_t*>(scriptObj));    // 4015bc28
    ::manager::LayoutClass* bossEntityInfo = ::manager::GetLayoutClass(static_cast<uint8_t*>(bossObj));  // 4015bc34

    // Load position vectors (offset +0x134 = entity transform position)
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    float* targetPos = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(targetInfo->posPtr.addr));
    float* bossPos = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(bossEntityInfo->posPtr.addr));

    // VU0: vsub.xyzw vf7, vf5, vf6 (direction = target - boss)
    tempVec[0] = targetPos[0] - bossPos[0];
    tempVec[1] = targetPos[1] - bossPos[1];
    tempVec[2] = targetPos[2] - bossPos[2];
    tempVec[3] = targetPos[3] - bossPos[3];

    // Normalize direction -- 4015bc58 jal, reloc R_MIPS_26 sym.sect=0 name='iosGetStabXZVector'
    ::kernel::iosGetStabXZVector(tempVec, tempVec);

    // VU0: vmulbc.xyz.x vf5, vf5, vf6 (scale by distance)
    tempVec[0] *= escapeDistance;
    tempVec[1] *= escapeDistance;
    tempVec[2] *= escapeDistance;

    // VU0: vadd.xyz vf5, vf5, vf6 (add to the script object's own position)
    ::manager::LayoutClass* finalInfo = ::manager::GetLayoutClass(static_cast<uint8_t*>(scriptObj));  // 4015bc74
    float* finalPos = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(finalInfo->posPtr.addr));
    tempVec[0] += finalPos[0];
    tempVec[1] += finalPos[1];
    tempVec[2] += finalPos[2];
    tempVec[3] = 1.0f;  // Set w component

    // Set target position for entity
    setAttainmentPos(reinterpret_cast<intptr_t>(scriptEntity), tempVec);
}

inline void setAttainmentPos(intptr_t pathInfo, const void* pos);
// Exact port of SCRFuncHorseBossDetectStop (RETAIL GAMECORE 0x4015BCC8)
// UPGRADED: mods -- SCRFuncHorseBossDetectStop is hookable
inline void SCRFuncHorseBossDetectStop(void* obj) {
    AOM_MOD_HOOK(SCRFuncHorseBossDetectStop, obj);
    extern SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);

    ::manager::CharacterClass* work = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));
    if (work->keepColHit == 0)
        return;
    if (work->keepColHitFromRecord == 0)
        return;

    void* entity = ::gamecore::getSCRDataCtrlWork(obj);  // 4015bcfc jal getSCRDataCtrlWork -> s0
    ::manager::LayoutClass* subWork = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));  // 4015bd08
    // `lw a1,0x134(v0)` -- 4 bytes; an 8-byte host read would carry +0x138.
    float* target = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(subWork->posPtr.addr));
    setAttainmentPos(reinterpret_cast<intptr_t>(entity), target);  // 4015bd24 tail-call j setAttainmentPos
}

inline int GetDebugDispType();  // debug/debug_disp_type_accessors.h
inline void setAttainmentPosAndDirPos(intptr_t pathInfo, const void* pos,
                                      const void* dirPos);  // path/path_work_accessors.h

// Exact port of SCRFuncHorseEscapeFromBossMain (RETAIL GAMECORE 0x40156510)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401506B0 -- script control work offsets; degrees to radians by one multiply (0x3C8EFA35)
// UPGRADED: mods -- SCRFuncHorseEscapeFromBossMain is hookable
inline void SCRFuncHorseEscapeFromBossMain(uint8_t* obj, float minDistance, float maxDistance, float escapeScale) {
    AOM_MOD_HOOK(SCRFuncHorseEscapeFromBossMain, obj, minDistance, maxDistance, escapeScale);
    using namespace vu0;

    vec4f directionNorm;   // sp+0x00
    vec4f bestTarget;      // sp+0x10
    vec4f tempDir;         // sp+0x20
    int outerCounter = 0;  // sp+0x30

    const uint64_t globalObj = ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));  // 40150708, a0 = gcGlobalVar+0x2B8
    void* entity1 = ::gamecore::getSCRDataCtrlWork(obj);             // 40150714, a0 = obj alone
    ::gamecore::SCRDataCtrlWork* const entity1Obj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(entity1);
    // 4015071c `beq s1,zero` tests s1, and 40150718 (the jal's delay slot) loaded s1 from the
    // PREVIOUS v0 -- SCRGetFirstObj's result, not getSCRDataCtrlWork's.
    if (globalObj == 0) {
        return;
    }

    ::manager::LayoutClass* const entity2 = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(globalObj)));  // 40150724, a0 = s1
    ::manager::LayoutClass* const entity2Base = entity2;
    ::manager::LayoutClass* entityInfo1 = entity1Obj->playerLayout.get();
    void* entityInfo2 =
        reinterpret_cast<void*>(static_cast<uintptr_t>(entity2Base->posPtr.addr));  // 40150734 lw v1,308(s8)

    vec4f pos1 =
        load(reinterpret_cast<uint8_t*>(reinterpret_cast<void*>(static_cast<uintptr_t>(entityInfo1->posPtr.addr))));
    vec4f pos2 = load(reinterpret_cast<uint8_t*>(entityInfo2));
    directionNorm = vsub(pos1, pos2);
    store(reinterpret_cast<uint8_t*>(&directionNorm), directionNorm);

    reinterpret_cast<float*>(&directionNorm)[1] = 0.0f;  // 4015074c sw zero,4(sp) -- Y, not W

    // VU0: normalize direction
    directionNorm = load(reinterpret_cast<uint8_t*>(&directionNorm));
    vec4f dirSq = vmove_xyz(directionNorm, vmul(directionNorm, directionNorm));

    const float lenSq = vmaddbc_z(vmaddabc_y(vmulabc_x(VF00, dirSq), VF00, dirSq), VF00, dirSq)
                            .w;  // vmulabc.w.x ; vmaddabc.w.y ; vmaddbc.w.z

    const float invLen = vrsqrt(1.0f, lenSq);                                // 40150764 vrsqrt Q,vf0w,vf7w
    directionNorm = vmove_xyz(directionNorm, vmulq(directionNorm, invLen));  // 4015076c vmulq.xyz vf5,vf5,Q
    store(reinterpret_cast<uint8_t*>(&directionNorm), directionNorm);

    // .rodata 0x4022FAF4 holds 0x7FFFFFFF, the PS2 FPU's largest value (a NaN as a host float).
    float bestDistance = ::vu0::detail_vu0::flushIn(horseEscapeBestDistInit());

    // 40150788 `swc1 f0,12(sp)` -- the getPathInfo call's DELAY SLOT, and sp+0 is
    // directionNorm, so this is that quad's own .w, not an argument.
    directionNorm.w = 1.0f;
    void* result1 = reinterpret_cast<void*>(::getPathInfo(entity1));

    float angleConst = escapeScale * __builtin_bit_cast(float, 0x3C8EFA35u);
    float cosThreshold = ::kernel::iosGetCosf(angleConst);  // 401507b8 jal 0x40011048

    int arrayCount = reinterpret_cast<::gamecore::PathInfo*>(result1)->entryCount;  // 401507c0 lw a1,144(s7)
    if (!(arrayCount <= 0)) {
        for (outerCounter = 0; outerCounter < arrayCount; ++outerCounter) {
            const uintptr_t elem = reinterpret_cast<uintptr_t>(result1) + static_cast<uintptr_t>(outerCounter) * 36;
            uint8_t* areaRecord =
                ::kernel::ps2mem::ps2ptr<uint8_t>(*reinterpret_cast<uint32_t*>(elem));  // 401507e4 lw a0,0(v1)
            uint8_t* pointList = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
                reinterpret_cast<::gamecore::PathAreaInfo*>(elem)->pointDataHeader.addr));  // 401507e8

            if (pointList == nullptr) {  // 401507ec beq s2,zero
                continue;
            }

            int32_t areaType =
                reinterpret_cast<::gamecore::PathDataHead*>(areaRecord)->areaType;  // 401507f0 lw s6,28(a0)

            if (*reinterpret_cast<uint32_t*>(pointList) == 0) {  // 401507f4/f8 lw v0,0(s2)
                continue;
            }

            // 40150928 reloads *(s2) and 40150930 `sltu v0,s3,v0` compares it UNSIGNED, every
            // iteration -- the count is re-read, not cached.
            for (int innerIdx = 0; static_cast<uint32_t>(innerIdx) < *reinterpret_cast<uint32_t*>(pointList);
                 ++innerIdx) {
                void* subEntity =
                    ::gamecore::getPointDataByAreaIdx(&entity1Obj->pathEx.path, static_cast<uint32_t>(innerIdx),
                                                      areaType);  // 40150814 jal 0x401DB090
                void* subEntityInfo = reinterpret_cast<void*>(static_cast<uintptr_t>(entity2Base->posPtr.addr));

                // VU0: compute direction from sub-entity to boss
                vec4f subPos = load(reinterpret_cast<uint8_t*>(subEntity));
                vec4f bossPos = load(reinterpret_cast<uint8_t*>(subEntityInfo));
                tempDir = vsub(subPos, bossPos);
                store(reinterpret_cast<uint8_t*>(&tempDir), tempDir);

                // VU0: compute distance (vsqrt)
                tempDir = load(reinterpret_cast<uint8_t*>(&tempDir));
                vec4f distSq = vmove_xyz(tempDir, vmul(tempDir, tempDir));
                float distSquared = vmaddbc_z(vmaddabc_y(vmulabc_x(VF00, distSq), VF00, distSq), VF00, distSq).w;
                float distance = vsqrt(distSquared);  // 40150848 vsqrt Q,vf7w

                reinterpret_cast<float*>(&tempDir)[1] = 0.0f;  // 40150858 sw zero,36(sp) -- Y, not W

                // VU0: normalize temp direction
                tempDir = load(reinterpret_cast<uint8_t*>(&tempDir));
                vec4f tempDirSq = vmul(tempDir, tempDir);  // vmul.xyz vf7,vf5,vf5: .w not read
                float tempLenSq = vmaddbc_z(vmaddabc_y(vmulabc_x(VF00, tempDirSq), VF00, tempDirSq), VF00, tempDirSq).w;
                const float tempInvLen = vrsqrt(1.0f, tempLenSq);          // 40150870 vrsqrt Q,vf0w,vf7w
                tempDir = vmove_xyz(tempDir, vmulq(tempDir, tempInvLen));  // 40150878 vmulq.xyz vf5,vf5,Q
                store(reinterpret_cast<uint8_t*>(&tempDir), tempDir);

                // Check distance range
                if (distance >= minDistance && distance <= maxDistance) {  // 40150880/4015088c c.ole.s
                    // VU0: dot product between direction vectors
                    vec4f dir1 = load(reinterpret_cast<uint8_t*>(&directionNorm));
                    vec4f dir2 = load(reinterpret_cast<uint8_t*>(&tempDir));
                    vec4f dotVec = vmove_xyz(dir2, vmul(dir1, dir2));
                    const vec4f one = vaddbc_w(VF00, VF00);  // vaddbc.x.w: .x = 1
                    float dot = vmaddbc_z(vmaddabc_y(vaddabc_x(VF00, dotVec), one, dotVec), one, dotVec)
                                    .x;  // vaddabc.x.x ; vmaddabc.x.y ; vmaddbc.x.z

                    if (dot >= cosThreshold) {  // 401508bc c.ole.s f22,f0
                        // Check game state
                        int gameState = GetDebugDispType();
                        if (gameState == 3) {
                            glLoadIdentity();
                            glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
                            ::gamecore::DebugDispRadiusIndicator(subEntity, 1.0f, 0.0f, 0.0f, 0.0f);
                        }

                        // Update best target if closer
                        if (distance < bestDistance) {
                            bestDistance = distance;
                            // Copy position to bestTarget (lq/sq)
                            bestTarget = load(reinterpret_cast<uint8_t*>(subEntity));
                            store(reinterpret_cast<uint8_t*>(&bestTarget), bestTarget);
                        }
                    }
                }
            }

            // 4015093c `lw a1,144(s7)` re-reads the outer bound, and ONLY on the path that ran the
            // inner loop -- the two `continue`s above branch straight to 0x40150940 and skip it.
            arrayCount = reinterpret_cast<::gamecore::PathInfo*>(result1)->entryCount;
        }
    }
    float maxConst = ::vu0::detail_vu0::flushIn(horseEscapeBestDistInit());  // 0x7FFFFFFF
    if (bestDistance == maxConst) {
        // No target found: compute default escape position
        directionNorm = load(reinterpret_cast<uint8_t*>(&directionNorm));

        // VU0: vmulbc.xyz.x vf5, vf5, vf6 (scale by minDistance)
        vec4f scaled;
        scaled.x = directionNorm.x * minDistance;
        scaled.y = directionNorm.y * minDistance;
        scaled.z = directionNorm.z * minDistance;
        scaled.w = directionNorm.w;
        store(reinterpret_cast<uint8_t*>(&directionNorm), scaled);

        // VU0: vadd.xyz vf5, vf5, vf6 (add to boss position)
        vec4f bossPos2 = load(reinterpret_cast<uint8_t*>(entityInfo2));
        vec4f finalPos = vadd_xyz(scaled, bossPos2);
        store(reinterpret_cast<uint8_t*>(&bestTarget), finalPos);

        // Set w component to 1.0
        reinterpret_cast<float*>(&bestTarget)[3] = 1.0f;
    }

    // Set target position -- 401509a4 lw v0,16460(s4) / 401509a8 daddu a0,s4,zero
    ::manager::LayoutClass* finalEntityInfo = entity1Obj->playerLayout.get();
    void* finalPosPtr = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(finalEntityInfo->posPtr.addr));
    setAttainmentPosAndDirPos(reinterpret_cast<intptr_t>(entity1), &bestTarget, finalPosPtr);
}

// Exact port of nico_initHorseBriddle (PREVIEW GAMECORE 0x401567E0):
// UPGRADED: mods -- nico_initHorseBriddle is hookable
//   5-instruction thunk: saves/restores ra, then `j 0x401559a0`
//   (nico_resetHorseBridleTerminalParentPoint). Forwards a0 unchanged.
inline void nico_initHorseBriddle(int param) {
    AOM_MOD_HOOK(nico_initHorseBriddle, param);
    nico_resetHorseBridleTerminalParentPoint(param);
}

// Exact port of nico_execHorseBriddle (RETAIL GAMECORE 0x4015C7F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40156600 -- a second frame (bone +0x580, y 0xBCA3D710, rot 3840) with its inverse at sp+0x80/+0xC0; element params at sp+0x100; the retail callback 0x4015C0E8
// UPGRADED: mods -- nico_execHorseBriddle is hookable
inline void nico_execHorseBriddle(int32_t obj, int32_t targetParam, float dt, float param2) {
    AOM_MOD_HOOK(nico_execHorseBriddle, obj, targetParam, dt, param2);
    using namespace vu0;

    alignas(16) float frame[68];  // sp+0x00..0x10F
    void* entityInfo = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    ::manager::LayoutClass* const entityInfoObj = reinterpret_cast<::manager::LayoutClass*>(entityInfo);
    const uintptr_t bones = static_cast<uintptr_t>(entityInfoObj->nodeMatrices2.addr);

    // Each matrix at frame+off gets its rigid inverse at frame+off+0x40: rotation transposed (w lanes from
    // vf0) and -R^T t (vsubbc.x.w makes vf25.x = -1).
    const auto buildPair = [&](int off, uintptr_t bone, float y, int16_t rotX) {
        float* const m = frame + off / 4;
        ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(m), *reinterpret_cast<const ::kernel::Mat4*>(bone),
                                  0.0f, y, 0.0f);
        ::kernel::iosMulRotMatrixXInt16(*reinterpret_cast<::kernel::Mat4*>(m),
                                        *reinterpret_cast<const ::kernel::Mat4*>(m), rotX);
        const vec4f r0 = load(&m[0]);
        const vec4f r1 = load(&m[4]);
        const vec4f r2 = load(&m[8]);
        const vec4f t = load(&m[12]);
        const vec4f vf28 = {-t.x, -t.y, -t.z, 0.0f};
        const vec4f vf24 = {r0.x, r1.x, r2.x, VF00.x};
        const vec4f vf25 = {r0.y, r1.y, r2.y, VF00.y};
        const vec4f vf26 = {r0.z, r1.z, r2.z, VF00.z};
        vec4f vf29 = mat4_mul_vec4(vf24, vf25, vf26, VF00, vf28);
        vf29.w = 1.0f;
        store(&m[16], vf24);
        store(&m[20], vf25);
        store(&m[24], vf26);
        store(&m[28], vf29);
    };
    // 0x3E6B851E and 0xBCA3D710: NOT the literals 0.23f / -0.02f, which round 1 ULP away.
    buildPair(0x00, bones + 0x40, 0x1.d70a3cp-3f, -2048);
    buildPair(0x80, bones + 0x580, __builtin_bit_cast(float, 0xBCA3D710u), 3840);

    ::manager::ClothWork* const chainInfo = entityInfoObj->clothWork.get();
    const int16_t elementCount = chainInfo->chainCount;
    if (elementCount <= 0)
        return;
    uint8_t* elementPtr = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(chainInfo->chains.addr));

    int32_t* const elemFlag = reinterpret_cast<int32_t*>(&frame[66]);  // sp+0x108
    for (int i = 0; i < elementCount; ++i) {
        if ((i & 1) == 0) {
            frame[64] = -0x1.47ae14p-7f;  // 0xBC23D70A
            *elemFlag = -1;
        } else {
            frame[64] = 0x1.47ae14p-7f;  // 0x3C23D70A
            *elemFlag = 1;
        }
        frame[65] = __builtin_bit_cast(float, 0xBEE66666u);
        ::manager::getClothDynamics(
            dt, param2, elementPtr, static_cast<uint8_t*>(entityInfo), targetParam,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::transformArrayPointsZClip), frame);
        elementPtr += 144;
    }
}

// Exact port of SCRFuncHorseStandRundmSendkey (RETAIL GAMECORE 0x4015A4E8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40155108 -- character work offsets; a key send for each of the five stand selections
// UPGRADED: mods -- SCRFuncHorseStandRundmSendkey is hookable
inline void SCRFuncHorseStandRundmSendkey(void* obj, std::uint64_t condRef, float w1, float w2, float w3, float w4) {
    AOM_MOD_HOOK(SCRFuncHorseStandRundmSendkey, obj, condRef, w1, w2, w3, w4);
    HorseWork* const horse = static_cast<HorseWork*>(::gamecore::GetSCRCharaAIWorkPtr(obj));
    if (::gamecore::execCondition(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(obj)), condRef) == 0) {
        horse->standSelect = 0;
        return;
    }

    ::manager::CharacterClass* const charClass = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));

    // While the current selection's stand motion is not playing, send its key instead of picking.
    // Every case first requires a non-zero SCRHorseStand1 key, as the binary tests it in all five.
    static const char* const kStandMotions[5] = {"PHMotionKind_HORSE_STAND1", "PHMotionKind_HORSE_STAND2",
                                                 "PHMotionKind_HORSE_STAND3", "PHMotionKind_HORSE_STAND4",
                                                 "PHMotionKind_HORSE_STAND5"};
    static const char* const kStandKeys[5] = {"ScriptCtrlDef_SCRHorseStand1", "ScriptCtrlDef_SCRHorseStand2",
                                              "ScriptCtrlDef_SCRHorseStand3", "ScriptCtrlDef_SCRHorseStand4",
                                              "ScriptCtrlDef_SCRHorseStand5"};
    const std::uint32_t sel = static_cast<std::uint32_t>(horse->standSelect);
    if (sel < 5) {
        const std::uint32_t motion = charClass->animation.curAnimation.addr;
        const std::uint32_t standMotion =
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(kStandMotions[sel]));
        if (standMotion != motion) {
            if (::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRHorseStand1",
                                                          offsetof(::gamecore::ScriptCtrlDef, statusBit)) == 0)
                return;
            const std::uint32_t keyIdx = ::kernel::xff_import::importedRecordField(
                kStandKeys[sel], offsetof(::gamecore::ScriptCtrlDef, statusBit));
            horse->forceScriptKey |= (1ULL << (keyIdx & 0x3f));
            return;
        }
    }

    // weighted pick; the fifth weight is |w3 - w4|.
    const float w3Excess = w3 - w4;
    const float rnd = ::kernel::iosGetRandom();
    float weights[5];
    float total;
    if (w3Excess < 0.0f) {  // 401551c4
        const float fifth = w4 - w3;
        total = w1 + w2 + w3 + w4 + fifth;
        weights[4] = ::vu0::ps2_div(fifth, total);
    } else if (0.0f < w3Excess) {  // 40155284
        total = w1 + w2 + w3 + w4 + w3Excess;
        weights[4] = ::vu0::ps2_div(w3Excess, total);
    } else {
        total = w1 + w2 + w3 + w4 + 0.0f;
        weights[4] = ::vu0::ps2_div(0.0f, total);
    }
    weights[0] = ::vu0::ps2_div(w1, total);
    weights[1] = ::vu0::ps2_div(w2, total);
    weights[2] = ::vu0::ps2_div(w3, total);
    weights[3] = ::vu0::ps2_div(w4, total);

    std::int32_t selected = 0;
    float accum = 0.0f;
    for (std::int32_t i = 0; i < 5; ++i) {
        accum += weights[i];
        if (rnd <= accum) {
            selected = i;
            break;
        }  // c.ole.s f5,f4
    }
    horse->standSelect = selected;
}

// Exact port of deleteHorseCtrlWork (PREVIEW GAMECORE 0x401EBBA0):
// UPGRADED: mods -- deleteHorseCtrlWork is hookable
// Empty function that does nothing (jr ra; nop).
inline void deleteHorseCtrlWork(void* unused) {
    AOM_MOD_HOOK(deleteHorseCtrlWork, unused);
    // Exact match to binary: empty body
}

// Exact port of setHorseAIStopFlag (RETAIL GAMECORE 0x4015AED0)
// UPGRADED: mods -- setHorseAIStopFlag is hookable
inline void setHorseAIStopFlag(std::int32_t flag) {
    AOM_MOD_HOOK(setHorseAIStopFlag, flag);
    horseAIStopFlag() = flag;
}

// Exact port of getHorseStandByMode (RETAIL GAMECORE 0x4015AEE0)
// UPGRADED: mods -- getHorseStandByMode is hookable
inline int32_t getHorseStandByMode() {
    AOM_MOD_HOOK(getHorseStandByMode);
    return g_horseStandByFlag;  // 4015aee8
}

// Exact port of SCRFuncHorseStandByFlag (RETAIL GAMECORE 0x4015B3D8):
// UPGRADED: mods -- SCRFuncHorseStandByFlag is hookable
// Sets the global horse stand-by flag.
// RETAIL-ONLY: not present in preview build
inline void SCRFuncHorseStandByFlag(void* unused, int32_t flag) {
    AOM_MOD_HOOK(SCRFuncHorseStandByFlag, unused, flag);
    g_horseStandByFlag = flag;
}

// Exact port of getHorseInterpSpeed (RETAIL GAMECORE 0x4015B2A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401545E8 -- script control work offsets
// UPGRADED: mods -- getHorseInterpSpeed is hookable
inline float getHorseInterpSpeed(void* obj) {
    AOM_MOD_HOOK(getHorseInterpSpeed, obj);
    extern void* GetSCRCharaAIWorkPtr(void* obj);  // canonical, link/bridges/gamecore_to_manager.h
    HorseWork* const horse = static_cast<HorseWork*>(GetSCRCharaAIWorkPtr(obj));
    return reinterpret_cast<::gamecore::HorseCtrlWork*>(horse->scrDataCtrlWork10.moveCtrlWork)->interpSpeed;
}

// Exact port of SCRConditionHorseControlModeCheck (RETAIL GAMECORE 0x4021F7A0)
// UPGRADED: coop -- asks for the horse the player rides, whoever owns it
// UPGRADED: mods -- SCRConditionHorseControlModeCheck is hookable
inline int32_t SCRConditionHorseControlModeCheck(int32_t scriptVM, int32_t p1, int32_t p2, int32_t p3,
                                                 int32_t* modePtr) {
    AOM_MOD_HOOK(SCRConditionHorseControlModeCheck, scriptVM, p1, p2, p3, modePtr);
    // gcGlobalVar+0x26C = the HORSE object group (preview).  Retail spelling 0x4022C7A4; see the
    // record above for the retail->preview proof.
    void* horseObj = reinterpret_cast<void*>(static_cast<uintptr_t>(
        ::kernel::platform::coop::riddenHorse(static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)))))));

    if (horseObj == nullptr) {
        return 0;
    }

    // 0x4021f818: an unresolved ref gives s0 = 0, which is still compared with cc+0x750.
    // DldSysUndefSymbol: retail reloc name; 0x40035094 was its retail-stale decode.
    const uint32_t ptrValue = static_cast<uint32_t>(*modePtr);
    const uint32_t base = (ptrValue & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                              ? *reinterpret_cast<uint32_t*>(reinterpret_cast<uintptr_t>(modePtr) -
                                                             (ptrValue & ::kernel::ps2mem::kBackRefOffsetMask))
                              : 0u;
    uint32_t expectedMode = 0;
    if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol)) {
        const uint32_t modeInstance =
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(base))->type.addr;
        expectedMode =
            static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(base))->dataAdrs) +
            ((ptrValue >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(static_cast<std::uint32_t>(modeInstance))
                    ->recordSize;
    }

    // Get horse route
    ::manager::CharacterClass* route = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(horseObj));

    // Get current control mode from route offset 0x750
    uint32_t currentMode = route->controlMode;

    return (currentMode == expectedMode) ? 1 : 0;
}

// Exact port of SCRConditionHorseMotionCheck (RETAIL GAMECORE 0x4021F240)
// UPGRADED: coop -- asks for the horse the player rides, whoever owns it
// UPGRADED: mods -- SCRConditionHorseMotionCheck is hookable
inline int32_t SCRConditionHorseMotionCheck(int32_t scriptVM, int32_t p1, int32_t p2, int32_t p3, int32_t* motionPtr) {
    AOM_MOD_HOOK(SCRConditionHorseMotionCheck, scriptVM, p1, p2, p3, motionPtr);
    // gcGlobalVar+0x26C = the HORSE object group (preview).  Retail spelling 0x4022C7A4; see the
    // record above for the retail->preview proof.
    const uint32_t horseObj = ::kernel::platform::coop::riddenHorse(static_cast<uint32_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)))));

    if (horseObj == 0) {
        return 0;
    }

    // 0x4021f2c4 reads +0 of the result with no null test: page 0 on a null.
    const uint32_t motionInfo = static_cast<uint32_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(horseObj))));

    const ::kernel::ps2mem::BackRef<void> tag = *reinterpret_cast<const ::kernel::ps2mem::BackRef<void>*>(motionPtr);
    uint32_t motionDataObj = 0;
    if (tag.back() != 0)
        motionDataObj = *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(motionPtr) - tag.back());

    uint32_t expectedMotion = 0;
    // DldSysUndefSymbol sentinel (retail reloc name; 0x40035094 was its retail-stale decode)
    if (motionDataObj != 0 && static_cast<int32_t>(motionDataObj) != ::gamecore::DldSysUndefSymbol) {
        const ::kernel::SheetHeader* const sheet = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(motionDataObj);
        expectedMotion = sheet->dataAdrs + tag.index() * sheet->type->recordSize;
    }

    return (::kernel::ps2mem::ps2ptr<const ::manager::AnimationClass>(motionInfo)->curAnimation.addr == expectedMotion)
               ? 1
               : 0;
}

// Global horse standby flag (retail-only)
inline int32_t g_horseStandByFlag = 0;  // retail cell 0x4022D5A8 (was written 0x4023d5a8 here:
                                        // the naive HI16||LO16 read of 4015aee0/4015aee8, 0x10000
                                        // high; horse.h:71 already carried the right address)

// UNRECOVERABLE: the TYPE of the first parameter.  a0 is never read -- only a1 is stored -- and
// there is no frame, so nothing in the body constrains it.  Nor do call sites: 0x4015b3d8 has
// NO direct `jal` anywhere in retail GAMECORE (scanned for the jal word) and no raw data-word
// table entry, because SCR* entries reach the script dispatch table through relocations. The
// arity itself is NOT in doubt -- both copies agree on two parameters, and a1 being the value
// stored means a0 is the customary SCR script-object slot ahead of it.
// CHOICE (labelled as a choice): keep the `void*` spelling, tie-breaker being that horse.h:803-805
// already documents that copy as this cell's writer ("SCRFuncHorseStandByFlag ... ported below")
// and sits with the 0x4022D5A8 derivation.  The address in this removed copy's own comment was
// right; note that the naive HI16||LO16 read of 4015aee0/4015aee8 gives 0x4023d5a8, 0x10000 high.

// Exact port of setConditionHorse (PREVIEW GAMECORE 0x401F8028):
// UPGRADED: mods -- setConditionHorse is hookable
//   Wrapper that executes condition check and stores result for horse.
//   Calls execCondition(charaObj, condRef) then setConditionResultHorse(result).
inline void setConditionHorse(int64_t charaObj, int64_t condRef) {
    AOM_MOD_HOOK(setConditionHorse, charaObj, condRef);
    int32_t result = static_cast<int32_t>(
        ::gamecore::execCondition(static_cast<std::uint64_t>(charaObj), static_cast<std::uint64_t>(condRef)));
    ::gamecore::setConditionResultHorse(static_cast<uint32_t>(result));  // 401f8040 j 0x401FB190
}

inline void setAttainmentPosAndDirPosAndLock(intptr_t pathInfo, const void* pos,
                                             const void* dirPos);  // script_tasks/attainment_setters.h
inline void DebugDispBox(const void* matrix, std::int32_t kind);   // debug/debug_disp_object_status.h

inline int GetDebugDispType();
// Exact port of SCRFuncHorseBossCircumferenceMain (RETAIL GAMECORE 0x401561B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154318 -- a fourth float raises the target; setAttainmentPosAndDirPosAndLock; debug box at disp type 6
// UPGRADED: mods -- SCRFuncHorseBossCircumferenceMain is hookable
// UNRECOVERABLE: the source-level PARAMETER ORDER.  The object arrives in a0 and the four values in
// f12..f15; PS2 EABI draws GPR and FP argument registers from independent pools.  CHOICE: object
// first.  Tie-breaker: the order scr_record_seams.h uses for the other a0 + f12..f15 horse SCR calls.
inline void SCRFuncHorseBossCircumferenceMain(uint8_t* scriptObj, float baseRadius, float lowerBound, float upperBound,
                                              float heightOffset) {
    AOM_MOD_HOOK(SCRFuncHorseBossCircumferenceMain, scriptObj, baseRadius, lowerBound, upperBound, heightOffset);
    using namespace vu0;

    // Forward declarations

    // --- Stack allocations (matching original layout) ---
    uint8_t origMatrix[64];      // sp+0x40 (4×vec4): original quaternion→matrix output
    uint8_t transposed[64];      // sp+0x00 (4×vec4): transposed matrix rows + result
    uint8_t sectionCResult[16];  // sp+0x80: Section C transform result
    float inputVec[4];           // sp+0x90: (±baseRadius, 0, adjusted, 1.0)
    uint8_t finalPos[16];        // sp+0xa0: final world-space position

    // --- Step 0: Get objects ---
    std::int32_t horseObj = ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));  // reloc 0x40154328 -> gcGlobalVar
    uint8_t* dataCtrl = reinterpret_cast<uint8_t*>(::gamecore::getSCRDataCtrlWork(scriptObj));
    ::gamecore::SCRDataCtrlWork* const dataCtrlObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(dataCtrl);

    if (horseObj == 0)
        return;

    // --- Step 1: Scale params by work scale ---
    ::manager::LayoutClass* aiWorkPtr =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horseObj)));
    ::manager::LayoutClass* aiWork = aiWorkPtr;
    float scale = aiWork->scale[2];
    const float radius = baseRadius * scale;

    // --- Step 2: Quaternion-to-Matrix (standard 20-op VU0 pattern) ---
    ::manager::CharacterClass* isysData =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horseObj)));
    vec4f vf11 = load(isysData->rootQuaternion);  // quaternion
    vec4f vf12 = vaddbc_w(VF00, VF00);            // xyz = (1,1,1); .w = 2.0f here, dead

    // 401543a4/a8/ac vmr32.w vf14/vf15/vf16,vf0 — ONLY lane .w written (= vf0.x = 0)
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

    vec4f acc = vopmula(vf11, vf12);   // 401543b0
    vf11.x = acc.x + VF00.x * VF00.x;  // 401543b4
    vf11.y = acc.y + VF00.y * VF00.y;
    vf11.z = acc.z + VF00.z * VF00.z;

    vec4f vf10;
    vf10.x = acc.x + vf11.x * vf12.x;  // 401543b8
    vf10.y = acc.y + vf11.y * vf12.y;
    vf10.z = acc.z + vf11.z * vf12.z;

    vec4f vf13;
    vf13.x = vf11.x * vf10.x;  // 401543bc
    vf13.y = vf11.y * vf10.y;
    vf13.z = vf11.z * vf10.z;

    acc = vopmula(vf11, vf10);         // 401543c0
    vf15.x = acc.x + vf10.x * vf11.w;  // 401543c4 vmaddbc.w
    vf15.y = acc.y + vf10.y * vf11.w;
    vf15.z = acc.z + vf10.z * vf11.w;

    vf16.x = acc.x - vf10.x * vf11.w;  // 401543c8 vmsubbc.w
    vf16.y = acc.y - vf10.y * vf11.w;
    vf16.z = acc.z - vf10.z * vf11.w;

    acc = vopmula(vf13, vf12);  // 401543cc
    vec4f vf17;
    vf17.x = acc.x + vf13.x * vf12.x;  // 401543d0
    vf17.y = acc.y + vf13.y * vf12.y;
    vf17.z = acc.z + vf13.z * vf12.z;

    acc = vopmula(vf15, vf12);         // 401543d4
    vf15.x = acc.x + VF00.x * VF00.x;  // 401543d8
    vf15.y = acc.y + VF00.y * VF00.y;
    vf15.z = acc.z + VF00.z * VF00.z;

    vf14.x = vf12.x - vf17.x;  // 401543dc
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;

    vf17.y = vf14.y;
    vf17.z = vf14.z;  // 401543e0
    vf14.y = vf16.y;  // 401543e4
    vf16.y = vf15.y;  // 401543e8
    vf15.y = vf17.y;  // 401543ec
    vf14.z = vf15.z;  // 401543f0
    vf15.z = vf16.z;  // 401543f4
    vf16.z = vf17.z;  // 401543f8

    // Store original 4×4 matrix (column-major: rotation cols 0-2 + position col 3)
    store(origMatrix + 0, vf14);   // 401543fc
    store(origMatrix + 16, vf15);  // 40154400
    store(origMatrix + 32, vf16);  // 40154404

    vec4f vf4 = load(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(aiWork->posPtr.addr)));  // 40154408 - position ptr
    vf4.w = VF00.w;                                                                        // 4015440c vmove.w
    store(origMatrix + 48, vf4);                                                           // 40154410

    vec4f vf24 = vf4;  // position column
    vec4f vf25;
    vf25.x = VF00.x - VF00.w;  // 4015441c = -1.0

    vec4f vf28;
    vf28.x = vf24.x * vf25.x;  // 40154420 vmulbc.xyz.x → negate position
    vf28.y = vf24.y * vf25.x;
    vf28.z = vf24.z * vf25.x;
    // vsub.w vf28,vf28,vf28: w was never written here, but VU0 has no NaN/Inf, so x - x is +0 for any
    // value the register held; a host float could hold NaN.
    vf28.w = 0.0f;

    // PS2 pextlw/pextuw/pcpyld/pcpyud shuffle → transpose 3×3 rotation
    // Equivalent to direct transpose:
    vec4f row0 = vf14;
    vec4f row1 = vf15;
    vec4f row2 = vf16;

    vec4f transposed_row0 = {row0.x, row1.x, row2.x, 0.0f};
    vec4f transposed_row1 = {row0.y, row1.y, row2.y, 0.0f};
    vec4f transposed_row2 = {row0.z, row1.z, row2.z, 0.0f};

    acc = vmulabc_x(transposed_row0, vf28);        // 40154464
    acc = vmaddabc_y(acc, transposed_row1, vf28);  // 40154468
    acc = vmaddabc_z(acc, transposed_row2, vf28);  // 4015446c
    vec4f vf29 = vmaddbc_w(acc, VF00, vf28);       // 40154470
    vf29.w = vf29.w - vf29.w;                      // 40154474 vsub.w → 0
    vf29.w = vf29.w + VF00.w;                      // 40154478 vadd.w → 1.0

    store(transposed + 0, transposed_row0);   // 4015447c
    store(transposed + 16, transposed_row1);  // 40154480
    store(transposed + 32, transposed_row2);  // 40154484
    store(transposed + 48, vf29);             // 40154488

    // --- Step 4: Transform data controller's position into local space ---
    ::manager::LayoutClass* refData = dataCtrlObj->playerLayout.get();                                   // 4015448c
    vec4f vf8 = load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(refData->posPtr.addr)));  // 40154494-98

    vec4f tr14 = load(transposed + 0);   // 4015449c
    vec4f tr15 = load(transposed + 16);  // 401544a0
    vec4f tr16 = load(transposed + 32);  // 401544a4
    vec4f tr17 = load(transposed + 48);  // 401544a8

    acc = vmulabc_x(tr14, vf8);                   // 401544ac
    acc = vmaddabc_y(acc, tr15, vf8);             // 401544b0
    acc = vmaddabc_z(acc, tr16, vf8);             // 401544b4
    vec4f vf10_secC = vmaddbc_w(acc, tr17, vf8);  // 401544b8
    store(sectionCResult, vf10_secC);             // 401544bc

    // --- Step 5: Circumference comparison logic ---
    lowerBound = lowerBound * scale;  // 401544c8
    upperBound = upperBound * scale;  // 401544d4

    float resultY = *reinterpret_cast<float*>(sectionCResult + 8);  // vf10.y
    float resultX = *reinterpret_cast<float*>(sectionCResult + 0);  // vf10.x

    inputVec[0] = VF00.x;
    inputVec[1] = VF00.y;  // initialize from vf0
    inputVec[2] = VF00.z;
    inputVec[3] = VF00.w;

    float targetZ;
    if (resultY <= lowerBound) {
        targetZ = lowerBound - radius;
    } else if (upperBound <= resultY) {
        targetZ = upperBound + radius;
    } else if (0.0f <= resultX) {
        inputVec[0] = radius;
        targetZ = (lowerBound + upperBound) * 0.5f;
    } else {
        targetZ = (lowerBound + upperBound) * 0.5f;
        inputVec[0] = -radius;
    }

    inputVec[2] = targetZ;

    // --- Step 6: Final transform (original matrix × input vector) → world pos ---
    vf8 = load(reinterpret_cast<uint8_t*>(inputVec));  // 4015453c
    vec4f om14 = load(origMatrix + 0);                 // 40154540
    vec4f om15 = load(origMatrix + 16);                // 40154544
    vec4f om16 = load(origMatrix + 32);                // 40154548
    vec4f om17 = load(origMatrix + 48);                // 4015454c

    acc = vmulabc_x(om14, vf8);                  // 40154550
    acc = vmaddabc_y(acc, om15, vf8);            // 40154554
    acc = vmaddabc_z(acc, om16, vf8);            // 40154558
    vec4f worldPos = vmaddbc_w(acc, om17, vf8);  // 4015455c
    store(finalPos, worldPos);
    reinterpret_cast<float*>(finalPos)[1] = reinterpret_cast<float*>(finalPos)[1] + heightOffset;

    // --- Step 7: Set attainment position ---
    refData = dataCtrlObj->playerLayout.get();
    void* refMatrixPtr = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(refData->posPtr.addr));
    setAttainmentPosAndDirPosAndLock(reinterpret_cast<intptr_t>(dataCtrl), finalPos, refMatrixPtr);

    // --- Step 8: Debug draw ---
    if (GetDebugDispType() == 6) {
        const float halfDepth = (upperBound - lowerBound) * 0.5f;
        const float boxScale[4] = {baseRadius, 1.0f, halfDepth, 1.0f};  // sp+0xb0, the unscaled baseRadius
        glLoadIdentity();
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        // a1 = 5 has no slot in the shared signature; f13..f15 are not reloaded after glColor4f, so
        // the 1.0 they held before it is passed (the callee is a debug-module import with no body).
        ::gamecore::DebugDispRadiusIndicator(finalPos, 1.0f, 1.0f, 1.0f, 1.0f);
        glColor4f(1.0f, 0.0f, 0.0f, 1.0f);
        ::kernel::iosTransMatrixF(*reinterpret_cast<::kernel::Mat4*>(origMatrix),
                                  *reinterpret_cast<const ::kernel::Mat4*>(origMatrix), 0.0f, 0.0f,
                                  lowerBound + halfDepth);
        ::kernel::iosScaleMatrixV(*reinterpret_cast<::kernel::Mat4*>(origMatrix),
                                  *reinterpret_cast<const ::kernel::Mat4*>(origMatrix), boxScale);
        DebugDispBox(origMatrix, 4);
    }
}

}  // namespace gamecore

// The two #include blocks below MUST stay outside the namespace: brace state flows across an
// include, so pulling them in here would re-scope every entity in those headers.

#include "../script/scr_chara_cmds.h"
#include <cstdint>
#include "horse_common.h"

#include "horse_common.h"
// === end transitional wrapper ===
