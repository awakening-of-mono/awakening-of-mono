#pragma once

#include "../ios/isys_accessors.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../manager/motion/motion_kind_struct.h"

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include <cmath>
#include <malloc.h>                                // alloca: the host form of `subu sp,sp,v0`
#include "../../kernel/math/ios_math.h"            // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../../kernel/math/ios_math_constants.h"  // ::YUnitVector (KERNEL 0x40033050)
#include "../../manager/geometry/layout_class_struct.h"
#include "../motion/move_ctrl_work_struct.h"

namespace kernel {
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, std::int16_t angle, const float* axis);  // KERNEL 0x4000F9D8
}

namespace manager {
inline void CharaCtrlResetCtrlStatus(void* objOrLayoutPtr);                              // 0x4024CBB8
inline float GetMotionStretchRatio(int32_t motionPtr);                                   // 0x40235020
inline void GetMotionRootIntFrame(uintptr_t out, uint32_t motionRes, int32_t frameIdx);  // 0x402353C0
inline void GetCharacterClassBaseQ(float* outQ, const float* motionNodes,
                                   const ::manager::CharacterClass* charClass);  // 0x40241C08
// The one body of 0x40242EF0 is spelled with a lower-case initial.
inline void setCharacterObjCollisionProcFlag(uint8_t* obj, int flag);  // 0x40242EF0
inline void GetMotionIntFrame(uint32_t out, uint32_t motionRes, int32_t animState, uint32_t count);
}

inline std::uint32_t resolveSetupRecordScale(std::uintptr_t kite);  // 0x40198338
namespace gamecore {
struct AnimalLayout;
struct KitePathWork;
}  // namespace gamecore
inline void computeRandomGridOffset(void* outOffset, const ::gamecore::AnimalLayout* layout,
                                    ::gamecore::KitePathWork* kitePathWork);  // gamecore/math/random_grid_offset.h
inline void initKiteAnimalWorkStructure(std::uintptr_t kiteAddr);             // 0x401986E8
inline void setupAnimalLayout(std::uintptr_t kite);                           // 0x40198520 same file

namespace gamecore {
inline void smallKiteFrameBody(std::uint8_t* work);  // 0x401980C0

inline void setAttainRadPathWork(uint32_t radius, int pathWork);
void* _SCRMallocAlign(void* part, int size, int align);  // script/scr_malloc_align.h:9
inline void Kite_InitKitePathWork(float radius, float height, std::int32_t* work, std::int32_t obj);
inline void Kite_SetAnimalID_KitePathWork(std::int32_t* work,
                                          std::int32_t id);  // ai/kite_ai.h:68
inline int AI_GetGeometryPointerOfLayout(uint8_t* outGeometry, uint8_t* layoutPtr, uint8_t* nodePtr, float angleStart,
                                         float angleEnd, float radiusScale);
inline void characterAIMainLoop(uint8_t* a0);          // 0x4018EAC8
inline void initKiteAnimalLayout(std::uintptr_t bat);  // 0x4018F0C8
inline void createUserPathWork(float f12, float f13, std::uintptr_t obj, std::uintptr_t pathWork, std::int32_t index);
std::uintptr_t getEditWorkInitData(uint32_t param);

inline void analyzeMotionPropertyXZ(uint8_t* src1, uint8_t* src2, float scale1, float scale2, float* out_magnitude,
                                    float* out_ratio, float* out_angle);
inline void analyzeMotionProperty2(uint8_t* stack_in, uint8_t* motionData, float param1, float param2, float scale,
                                   float* outVelocity, float* outRatio, float* outAngle);
inline void getTurnAndPitchFromQuaternion(const float* quat, float* outTurn, float* outPitch);
inline void _setStopCtrlModeBaseMoveWork(char* moveWork, int32_t value);
inline void initStopKeyMoveWork(void* obj, void* workParam);  // 0x40204300 motion/base_move_work.h
inline void Kite_InitKiteAdvertisePathWork(float radius, float height, std::int32_t* work, std::int32_t obj);
inline void AI_InitAnimalWork(std::uintptr_t work, uint32_t animalType);
// setForceRouteAttrPathWork/setRouteColCheckPathWork/setSearchRouteMaxAngle/setRouteMinAngle
// -- spelled exactly like their single definitions, path/path_work_accessors.h. C++ linkage.
inline void setForceRouteAttrPathWork(uint8_t* pathWork, int value);
inline void setRouteColCheckPathWork(int pathWork, uint32_t routeColCheck);
inline void setSearchRouteMaxAngle(uint8_t* pathWork, float angle);
inline void setRouteMinAngle(int pathWork, float angle);
inline void setStabilizeYPathWork(int pathWork, int enable);
inline void setUserPathMode(int pathWork, uint32_t mode);

// External iRam constant (type descriptor address for nullptr comparison)
extern int DldSysUndefSymbol;

// Exact port of createBirdCtrlWork (RETAIL GAMECORE 0x401FF180)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DFE30 -- degrees scaled by 0x3C8EFA35 instead of pi/180 divides; +0x1F8 = pi/4 0x3F490FDA
// UPGRADED: mods -- createBirdCtrlWork is hookable
inline void createBirdCtrlWork(void* charaObj, uint8_t* birdWorkBytes, uint32_t* defRef, uint8_t* pathWorkBytes) {
    AOM_MOD_HOOK(createBirdCtrlWork, charaObj, birdWorkBytes, defRef, pathWorkBytes);
    // 401dfe70..401dfeb0: the def ref's container +0x10 (no index term, no null test after).
    uint32_t initData = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(defRef));  // 401dfe70
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            initData = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
    }
    uint32_t* const initWords = ::kernel::ps2mem::ps2ptr<uint32_t>(initData);
    BirdCtrlWork* const w = reinterpret_cast<BirdCtrlWork*>(birdWorkBytes);

    setAttainRadPathWork(0x40490FDAu, static_cast<int>(reinterpret_cast<std::uintptr_t>(pathWorkBytes)));

    // groundCheckDist is the largest of the three clearance distances
    float rollClearance = *reinterpret_cast<const float*>(&initWords[2]);
    float pitchClearance = *reinterpret_cast<const float*>(&initWords[3]);
    w->rollClearanceDist = rollClearance;
    w->pitchClearanceDist = pitchClearance;
    w->thirdClearanceDist = *reinterpret_cast<const float*>(&initWords[4]);
    w->groundCheckDist = rollClearance;

    if (rollClearance < pitchClearance) {
        w->groundCheckDist = pitchClearance;
    }
    if (w->groundCheckDist < w->thirdClearanceDist) {
        w->groundCheckDist = w->thirdClearanceDist;
    }
    w->flapClearanceDist = *reinterpret_cast<const float*>(&initWords[5]);

    // Resolve base motion reference and set stop mode
    uint32_t ref00 = 0;
    {
        const uint32_t ref = initData + 0x0u;
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref00 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int motionRef = static_cast<int>(ref00);
    _setStopCtrlModeBaseMoveWork(reinterpret_cast<char*>(birdWorkBytes), motionRef);

    // Resolve and store motion reference at +0x64
    uint32_t ref10 = 0;
    {
        const uint32_t ref = initData + 0x40u;
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref10 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int motionRef2 = static_cast<int>(ref10);
    w->landingCtrlMode = static_cast<std::uint32_t>(motionRef2);

    // Initialize flags and counters at +0x7c through +0xa8
    w->pathReachRadius = *reinterpret_cast<const float*>(&initWords[6]);
    w->thrustAccel = 0.0f;
    w->gravityAccel = 0.0f;
    w->dragCoff = 0.0f;
    w->levelMinSpeed = 0.0f;
    w->minSpeed = 0.0f;
    w->brakeDragCoff = 0.0f;
    w->maxPitchRate = 0.0f;
    w->maxTurnRate = 0.0f;
    w->turnRollRatio = 0.0f;
    w->rotInterpTime = 0.0f;

    // Copy parameter values at +0xb0, +0xb4, +0xb8
    w->rootVelScale = *reinterpret_cast<const float*>(&initWords[8]);
    w->flapThrustAccel = *reinterpret_cast<const float*>(&initWords[9]);
    w->flapDragCoff = *reinterpret_cast<const float*>(&initWords[10]);

    // Resolve and store motion reference at +0xbc
    uint32_t ref0B = 0;
    {
        const uint32_t ref = initData + 0x2Cu;
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref0B = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int motionRef3 = static_cast<int>(ref0B);
    w->flapMotion = static_cast<std::uint32_t>(motionRef3);

    // Convert angles from degrees to radians and store at +0xa4 and +0x1f0
    w->rollLimit = *reinterpret_cast<const float*>(&initWords[7]) * 0x1.1df46ap-6f;
    w->landingPitchLimit = *reinterpret_cast<const float*>(&initWords[0x13]) * 0x1.1df46ap-6f;

    // Copy parameter values at +0x1f4 through +0x1a4
    w->landingGravityAccel = *reinterpret_cast<const float*>(&initWords[0x14]);
    w->routeAttackRadius = *reinterpret_cast<const float*>(&initWords[0x15]);
    w->routeAttackHeight = *reinterpret_cast<const float*>(&initWords[0x16]);
    w->routeAttackRadiusMargin = *reinterpret_cast<const float*>(&initWords[0x17]);
    w->attackDelay = *reinterpret_cast<const float*>(&initWords[0x18]);
    w->routeAttackMinSpeed = *reinterpret_cast<const float*>(&initWords[0x19]);

    // Analyze motion for speed calculation at +0xac
    uint32_t ref01 = 0;
    {
        const uint32_t ref = initData + 0x4u;
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref01 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int motionRef4 = static_cast<int>(ref01);
    int frameCount = ::manager::GetMotionResourceFrames(motionRef4 + 0x50);
    float duration = ::manager::GetMotionStretchRatio(motionRef4 + 0x50);
    int loopCount = ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(motionRef4))->frameRate;
    w->unused_AC =
        ::vu0::ps2_div((::vu0::ps2_div(static_cast<float>(frameCount), duration)), static_cast<float>(loopCount));

    // Resolve motion reference at +0xc0 and analyze properties
    uint32_t ref0D = 0;
    {
        const uint32_t ref = initData + 0x34u;
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref0D = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int motionRef5 = static_cast<int>(ref0D);
    w->stopMotion.addr = static_cast<std::uint32_t>(motionRef5);

    float* outXZ = &w->stopMotionDist;
    float* outSpeed = &w->unused_C4;
    // 401e022c: f12 = f20, f13 = 0 (401e0210 mtc1 zero,f21), a2 = s3+200, a3 = s3+196, t0 = 0.
    analyzeMotionPropertyXZ(reinterpret_cast<uint8_t*>(charaObj),
                            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(motionRef5)), 1.0f, 0.0f, outXZ,
                            outSpeed, nullptr);

    float* outSpeed2 = &w->stopMotionSpeed;
    float duration2;
    // 401e0254: f12 = f20, f13 = 0, f14 = f12 (401e024c mov.s f14,f12), t0 = 0.
    analyzeMotionProperty2(reinterpret_cast<uint8_t*>(charaObj),
                           ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(motionRef5)), 1.0f, 0.0f, 1.0f,
                           outSpeed2, &duration2, nullptr);
    *outSpeed2 = ::vu0::ps2_div(*outSpeed2, duration2);

    // Resolve and store motion references at +0x200 and +0xd0
    uint32_t ref1A = 0;
    {
        const uint32_t ref = initData + 0x68u;
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref1A = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int motionRef6 = static_cast<int>(ref1A);
    w->lookBackMotion = static_cast<std::uint32_t>(motionRef6);

    uint32_t ref0C = 0;
    {
        const uint32_t ref = initData + 0x30u;
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref0C = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int motionRef7 = static_cast<int>(ref0C);
    w->hoverAttackMotion.addr = static_cast<std::uint32_t>(motionRef7);

    // If motion at +0xd0 exists, analyze it
    if (motionRef7 == 0) {
        w->unused_D4 = 0.0f;
        w->hoverAttackDist = 0.0f;
        w->hoverAttackSpeed = 0.0f;
        w->hoverApproachDist = 0.0f;
    } else {
        analyzeMotionPropertyXZ(reinterpret_cast<uint8_t*>(charaObj),
                                reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(motionRef7))),
                                1.0f, 0.0f, &w->hoverAttackDist, &w->unused_D4, nullptr);

        float* outSpeed3 = &w->hoverAttackSpeed;
        float duration3;
        analyzeMotionProperty2(reinterpret_cast<uint8_t*>(charaObj),
                               ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(motionRef7)), 1.0f, 0.0f, 1.0f,
                               outSpeed3, &duration3, nullptr);
        *outSpeed3 = ::vu0::ps2_div(*outSpeed3, duration3);

        w->hoverApproachDist = *reinterpret_cast<const float*>(&initWords[0xe]) + w->hoverAttackDist;
    }

    // Initialize quaternion at +0xf0 and related fields
    w->stopTurnTime = *reinterpret_cast<const float*>(&initWords[0xf]);
    w->stopApproachDist = *reinterpret_cast<const float*>(&initWords[0xe]) + w->stopMotionDist;

    float* quat = w->stopMotionRoot;
    ::manager::GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(quat), static_cast<uint32_t>(motionRef5 + 0x50),
                                     ::manager::GetMotionResourceFrames(motionRef5 + 0x50));

    // 401ff758 vmul.xyz: w is kept.
    ::manager::LayoutClass* objMatrixPtr = ::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj));
    float* objMatrix = &objMatrixPtr->scale[0];
    for (int i = 0; i < 3; i++) {
        quat[i] = quat[i] * objMatrix[i];
    }

    initStopKeyMoveWork(charaObj, birdWorkBytes);  // 401ff764 jal 0x40204300

    // sqc2 vf0 stores (0,0,0,1).
    ::vu0::store(w->stopStartPos, ::vu0::VF00);
    ::vu0::store(w->stopGoalPos, ::vu0::VF00);
    ::vu0::store(w->routeAttackPos, ::vu0::VF00);
    ::vu0::store(w->attackStartPos, ::vu0::VF00);
    ::vu0::store(w->attackStartQuat, ::vu0::VF00);
    w->stopTime = 0.0f;
    w->stopStartFrame = 0.0f;
    w->routeAttackMode = 0;
    w->attackModeTime = 0.0f;
    w->landingActive = 0;
    w->unused_1AC = 0;

    // Resolve landing motion reference at +0x1c0
    uint32_t ref11 = 0;
    {
        const uint32_t ref = initData + 0x44u;
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ref11 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int landingMotion = static_cast<int>(ref11);
    w->landingMotion.addr = static_cast<std::uint32_t>(landingMotion);

    ::vu0::store(w->unused_1B0, ::vu0::VF00);

    // Configure landing motion parameters
    if (landingMotion == 0) {
        w->landingPitch = 0x1.921fb4p-1f;
        w->landingSpeed = 20.0f;
    } else {
        ::manager::LayoutClass* objData = ::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj));
        int16_t boneIndex = objData->nbNodes;

        static thread_local const std::uintptr_t s_nodePtn = ::kernel::ps2mem::createPartition(0x80000, 0x10);
        ::kernel::ps2mem::resetPartition(s_nodePtn);
        uint8_t* const nodeQuats = static_cast<uint8_t*>(::kernel::ps2mem::mallocAlign(
            s_nodePtn, static_cast<std::size_t>(boneIndex > 0 ? boneIndex : 0) * 16u, 0x10));

        // Extract bone quaternions at +0x1d0 and +0x1e0
        float* quat1 = w->landingRootFirst;
        ::manager::GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(quat1),
                                         static_cast<uint32_t>(landingMotion + 0x50), 0);

        ::manager::LayoutClass* objData2 = ::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj));
        float* objMatrix2 = &objData2->scale[0];
        for (int i = 0; i < 3; i++) {
            quat1[i] = quat1[i] * objMatrix2[i];
        }

        float* quat2 = w->landingRootLast;
        int lastFrame = ::manager::GetMotionResourceFrames(landingMotion + 0x50);
        ::manager::GetMotionRootIntFrame(reinterpret_cast<std::uintptr_t>(quat2),
                                         static_cast<uint32_t>(landingMotion + 0x50), lastFrame);

        ::manager::LayoutClass* objData3 = ::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj));
        float* objMatrix3 = &objData3->scale[0];
        for (int i = 0; i < 3; i++) {
            quat2[i] = quat2[i] * objMatrix3[i];
        }

        // 401e0580..94: GetMotionIntFrame(a0 = the node buffer, a1 = landingMotion + 0x50,
        // a2 = 0, a3 = `lh a3,436(s1)` = boneIndex).  This call was MISSING, so the buffer the
        // next call reads was never filled.
        ::manager::GetMotionIntFrame(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(nodeQuats)),
                                     static_cast<uint32_t>(landingMotion + 0x50), 0, static_cast<uint32_t>(boneIndex));

        // Compute turn and pitch from bone quaternion
        alignas(16) float quatBone[4];
        ::manager::CharacterClass* playerWork =
            ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj));  // 401e059c
        // 401e05a8 `daddu a1,sp,zero` -- a1 is the node buffer, NOT birdWorkBytes+0x1d0 (that is s0,
        // and s0 has been reassigned twice by here: 401e0544 to +0x1e0, 401e0598 to +0x1fc).
        ::manager::GetCharacterClassBaseQ(quatBone, reinterpret_cast<const float*>(nodeQuats),
                                          playerWork);  // 401e05ac

        float turn;
        getTurnAndPitchFromQuaternion(quatBone, &turn, &w->landingPitch);

        // Analyze landing motion speed
        float* outSpeed4 = &w->landingSpeed;
        float duration4;
        analyzeMotionProperty2(reinterpret_cast<uint8_t*>(charaObj),
                               ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(landingMotion)), 1.0f, 0.0f,
                               1.0f, outSpeed4, &duration4, nullptr);
        *outSpeed4 = ::vu0::ps2_div(*outSpeed4, duration4);
    }
}

}  // namespace gamecore
