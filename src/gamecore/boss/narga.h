#pragma once

#include <cmath>
#include <cstdint>
#include "../script/character_work_retail_layout.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../../manager/collision/collision_point_struct.h"
#include "../motion/move_ctrl_work_struct.h"
#include "../script/scr_mode_status_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
inline int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);
std::uint8_t* GetCollisionDBPlane(std::uint8_t* collResult);
inline float GetPlaneSlopeDegree(const float* plane);
}  // namespace manager

inline uint32_t getRealColJudgeFunc(uint8_t* obj);
inline void setRealColJudgeFunc(::gamecore::UserPathWork* obj,
                                uint32_t funcPtr);                   // game_util/col_judge_func_accessors.h
inline void setColOffsetJudgeFunc(uint8_t* work, uint32_t funcPtr);  // collision/col_offset_judge_func.h
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h

namespace gamecore {

extern int32_t getPassageNum(void* s3);
extern uint32_t getColiGroupByUserPathWork(uint8_t* obj);
extern uint64_t nico_GetGeometryPointerAttr(void* geo);
inline void get_snipe_position_decide_parameter_game_camera(float* lookAtOut, float* pitchYawOut, int32_t gameCam);
extern int DldSysUndefSymbol;

extern "C" void doit_double_spring_interp_cntrl(uint8_t* ctx, float in, float springK, int32_t mode);
extern "C" void doit_double_spring_interp_cntrl3D(std::uint8_t* ctx, std::uint8_t* valVec, int mode, float springK);

inline void setRotColCheckWormCtrlWork(intptr_t work, int32_t flag);
inline void setObstacleWormCtrlWork(uint8_t* wormWork, int value);
inline void setTypeWormCtrlWork(uint8_t* wormWork, int value);
inline uint32_t getWormIKWork(void* obj);

// Exact port of nargaRealColJudgeFunc (RETAIL GAMECORE 0x4016C518), unnamed FUN_4016c518
// Name invented: not in the binary
// UPGRADED: mods -- nargaRealColJudgeFunc is hookable
inline bool nargaRealColJudgeFunc(int32_t collResult) {
    AOM_MOD_HOOK(nargaRealColJudgeFunc, collResult);
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    const uint64_t flags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<uint32_t>(attrAdr));
    return (flags & ::manager::kCollisionAttrActionMask) != ::manager::kCollisionActJumpWall;
}

// Exact port of nargaColOffsetJudgeFunc (RETAIL GAMECORE 0x4016C550), unnamed FUN_4016c550
// Name invented: not in the binary
// UPGRADED: mods -- nargaColOffsetJudgeFunc is hookable
// 1 on a plane of attribute 0x34000000 that is no steeper than 70 degrees.
inline bool nargaColOffsetJudgeFunc(int32_t collResult) {
    AOM_MOD_HOOK(nargaColOffsetJudgeFunc, collResult);
    uint8_t* const rec = ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult));
    const uint64_t flags =
        *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<uint32_t>(::manager::GetCollisionDBAttributeAdr(rec))) &
        ::manager::kCollisionAttrActionMask;
    const float slope = ::manager::GetPlaneSlopeDegree(
        reinterpret_cast<const float*>(::manager::GetCollisionDBPlane(rec)));  // 4016c57c
    if (70.0f < std::fabs(slope)) {                                            // 0x428C0000
        return false;
    }
    return flags == ::manager::kCollisionActJumpWall;
}

// Exact port of nico_nargaBossStart (RETAIL GAMECORE 0x4016BDE0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40163170 -- worm ctrl flags, real and offset col-judge functions; jumps to nargaHeadTaskLoop
// UPGRADED: mods -- nico_nargaBossStart is hookable
inline void nico_nargaBossStart() {
    AOM_MOD_HOOK(nico_nargaBossStart);
    namespace NR = ::kernel::name_registry;
    void* const obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    const int bossWorkSize = SCRGetSizeOfBossWork(obj);
    void* const memory =
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(
            ::kernel::rootPtn, static_cast<size_t>(bossWorkSize + sizeof(::gamecore::NargaWork) + 0x33)))));

    ::manager::ScriptCharacterClass* cls = ::manager::GetScriptCharacterClass(static_cast<uint8_t*>(obj));
    cls->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(memory));
    ::manager::CharaCtrlResetCtrlStatus(obj);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(obj);

    cls = ::manager::GetScriptCharacterClass(static_cast<uint8_t*>(obj));
    ::gamecore::NargaWork* const work =
        static_cast<::gamecore::NargaWork*>(_SCRMallocAlign(memory, sizeof(::gamecore::NargaWork), 0x10));
    cls->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(work));
    uint8_t* const wormCtrl = work->scrDataCtrlWork10.moveCtrlWork;  // 4016be6c

    void* const bossWork = SCRCharaInitBossWork(memory, obj);
    work->hdr.charaDef.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossWork));
    SetScriptCharacterObjReleaseCallBackFunc(
        obj, reinterpret_cast<void*>(static_cast<std::uintptr_t>(NR::handleOf(NR::fn::gamecore::SCRReleaseBossWork))),
        bossWork);
    ::manager::CharaCtrlResetCtrlStatus(obj);
    work->wallNear = 0;  // 4016be90 sd
    initScriptDataSystem(obj, reinterpret_cast<const ::manager::ScriptClassHeader*>(
                                  ::manager::GetScriptClass(static_cast<uint8_t*>(obj)))
                                  ->scriptDataRef);

    ::setRealColJudgeFunc(reinterpret_cast<::gamecore::UserPathWork*>(&work->scrDataCtrlWork10),
                          NR::handleOf(NR::fn::gamecore::nargaRealColJudgeFunc));  // 4016beb0
    setRotColCheckWormCtrlWork(reinterpret_cast<intptr_t>(wormCtrl), 1);
    setObstacleWormCtrlWork(wormCtrl, 1);
    setTypeWormCtrlWork(wormCtrl, ::gamecore::kWormTypeNarga);
    ::setColOffsetJudgeFunc(wormCtrl, NR::handleOf(NR::fn::gamecore::nargaColOffsetJudgeFunc));  // 4016bee4
    getWormIKWork(obj);

    ::kernel::isysJumpSubThread(
        reinterpret_cast<void*>(static_cast<uintptr_t>(NR::handleOf(NR::fn::gamecore::nargaHeadTaskLoop))),
        work);  // 4016bf14
}

// Exact port of SCRFuncNargaPlayerTimerInit (PREVIEW GAMECORE 0x401632C0):
// UPGRADED: mods -- SCRFuncNargaPlayerTimerInit is hookable
// PREVIEW body, kept on purpose: retail never reaches it. The PlayerTimer pair is absent from the retail
// symbol table and registry; +0x5820 is a preview NargaWork offset. No caller here.
inline void SCRFuncNargaPlayerTimerInit(void* scriptObj) {
    AOM_MOD_HOOK(SCRFuncNargaPlayerTimerInit, scriptObj);
    *reinterpret_cast<int32_t*>(reinterpret_cast<char*>(::gamecore::GetSCRCharaAIWorkPtr(scriptObj)) + 0x5820) = 0;
}

int CAM_get_camera_space_axisXY(void* outAxisX, void* outAxisY, const void* basisIn, float angle);

int32_t GAMEUTIL_get_riding_horse_object(uint32_t id);

// Exact port of SCRFuncNargaWallCheckMain (RETAIL GAMECORE 0x4016C680)
// UPGRADED: mods -- SCRFuncNargaWallCheckMain is hookable
// UNRECOVERABLE: the position of `obj` among the float parameters.  The PS2 EABI
// draws GPR and FP argument registers from independent pools, so `obj` arriving in
// a0 while the four angles arrive in f12..f15 compiles to byte-identical code for
// any interleaving of the two lists.  CHOICE (a choice, not a derivation): the
// object pointer first, then f12,f13,f14,f15 in register order -- the tie-breaker is
// that this is the signature the function already carried and the shape every other
// SCRFunc* in the tree uses.  The order WITHIN the float list is not a choice: the
// prologue's `mov.s` instructions pin f12->f23, f13->f22, f14->f20, f15->f21.
//
// What it does: parks the four angle/distance parameters, resolves the boss AI work,
// the script data-control work and the layout class, and clears the wall-check result
// word.  Bails if the path already has two or more passages.  Builds the boss's
// forward axis from its orientation quaternion, flattens it to XZ and normalises it;
// does the same for the vector from the boss to its target.  If the target is outside
// a cone of half-angle coneHalfAngleDeg degrees about the forward axis, bails.  Otherwise casts a
// ray rayLength long from the boss along that direction, and classifies the result:
//   no hit                     -> 3, ray end + direction stored
//   hit, dist >= maxWallDist   -> nothing (already 0)
//   hit, dist <  20.0f         -> 2, no vectors
//   hit, surface attr matches  -> nothing
//   hit, minWallDist <= dist   -> 1, hit point + direction stored
inline void SCRFuncNargaWallCheckMain(void* obj, float minWallDist, float maxWallDist, float rayLength,
                                      float coneHalfAngleDeg) {
    AOM_MOD_HOOK(SCRFuncNargaWallCheckMain, obj, minWallDist, maxWallDist, rayLength, coneHalfAngleDeg);
    using namespace ::vu0;

    uint8_t* const objPtr = reinterpret_cast<uint8_t*>(obj);

    // 0x4016C69C/6A4/6AC mov.s + 0x4016C6C0 (delay slot) -- the four incoming FPRs are
    // parked in callee-saved registers.  f20 is later REUSED for the hit distance.
    float minDist = minWallDist;
    float maxDist = maxWallDist;
    float coneDeg = coneHalfAngleDeg;
    float f20 = rayLength;

    void* aiWorkPtr = ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(
        static_cast<std::uint32_t>(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)))));
    ::gamecore::NargaWork* const aiWork = static_cast<::gamecore::NargaWork*>(aiWorkPtr);
    void* scrWork = ::gamecore::getSCRDataCtrlWork(objPtr);
    ::gamecore::SCRDataCtrlWork* const s3Obj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(scrWork);
    ::manager::LayoutClass* const selfLayout = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));

    aiWork->wallCheck = 0;

    if (!(getPassageNum(scrWork) < 2)) {
        return;
    }

    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(224, 0x10);
    uint8_t* const frame = reinterpret_cast<uint8_t*>(s_frame);
    std::uint8_t* const sp10 = frame + 0x10;
    std::uint8_t* const sp20 = frame + 0x20;
    std::uint8_t* const sp30 = frame + 0x30;
    std::uint8_t* const sp40 = frame + 0x40;
    uint8_t* const fwd = sp20;  // s0 (first)
    uint8_t* const dir = sp10;  // s1
    uint8_t* const ray = sp30;  // s0 (second)
    uint8_t* const rec = sp40;  // s3 (second)

    vec4f vf4, vf5, vf6, vf7, vf8;
    vec4f ACC;
    float Q;

    // ---- 0x4016C6FC lw v0,316(s4) / 0x4016C700 lqc2 vf4,0(v0) -------------------
    // +0x13c is a 4-byte PS2 pointer field (`lw`); a host 8-byte read would carry the
    // neighbouring word in its upper half.
    vf4 = load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(selfLayout->quatPtr.addr)));

    vf5 = vmul(vf4, vf4);     // (x^2, y^2, z^2, w^2)
    vf6 = vmr32(vf4);         // (y, z, w, x)
    vf7 = vmul(vf6, vf4);     // (yx, zy, wz, xw)
    vf6 = vmr32(vf6);         // (z, w, x, y)
    vf8 = vmul(vf6, vf4);     // (zx, wy, xz, yw)
    vf6.z = VF00.z - vf5.x;   // -x^2
    vf6.z = vf6.z - vf5.y;    // -(x^2 + y^2)
    vf6.y = vf7.y + vf7.w;    // zy + xw
    vf6.x = vf8.x - vf8.y;    // zx - wy
    vf6.w = VF00.w - VF00.w;  // 1 - 1 = 0
    vf5.w = VF00.w + VF00.w;  // 1 + 1 = 2.0f
    vf6.x = vf6.x * vf5.w;
    vf6.y = vf6.y * vf5.w;
    vf6.z = vf6.z * vf5.w;
    vf6.z = vf6.z + VF00.w;
    store(fwd, vf6);
    *reinterpret_cast<int32_t*>(sp20 + 0x4) = 0;

    vf5 = load(fwd);
    vf7.x = vf5.x * vf5.x;
    vf7.y = vf5.y * vf5.y;
    vf7.z = vf5.z * vf5.z;
    ACC.w = VF00.w * vf7.x;
    ACC.w = ACC.w + VF00.w * vf7.y;
    vf7.w = ACC.w + VF00.w * vf7.z;
    Q = vrsqrt(VF00.w, vf7.w);
    vf5.x = vf5.x * Q;
    vf5.y = vf5.y * Q;
    vf5.z = vf5.z * Q;
    store(fwd, vf5);

    ::manager::LayoutClass* const targetObj = s3Obj->playerLayout.get();
    const void* const bossPos1 =
        ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(selfLayout->posPtr.addr));
    const void* const targetPos =
        ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(targetObj->posPtr.addr));
    vf5 = load(targetPos);
    vf6 = load(bossPos1);
    vf7 = vsub(vf5, vf6);
    store(dir, vf7);
    *reinterpret_cast<int32_t*>(sp10 + 0x4) = 0;

    // ---- normalise it (0x4016C788 .. 0x4016C7A8), instruction-for-instruction the
    //      same sequence as above -------------------------------------------------
    //   da250000  lqc2 vf5,0(s1)
    vf5 = load(dir);
    vf7.x = vf5.x * vf5.x;
    vf7.y = vf5.y * vf5.y;
    vf7.z = vf5.z * vf5.z;
    //   4a2701bc / 4a2700bd / 4a2701ca  -- ACC.w chain, then vf7.w = the XZ length^2
    ACC.w = VF00.w * vf7.x;
    ACC.w = ACC.w + VF00.w * vf7.y;
    vf7.w = ACC.w + VF00.w * vf7.z;
    Q = vrsqrt(VF00.w, vf7.w);
    vf5.x = vf5.x * Q;
    vf5.y = vf5.y * Q;
    vf5.z = vf5.z * Q;
    store(dir, vf5);

    const float coneCos = ::kernel::iosGetCosf(coneDeg * 0.0174532924f);

    vf5 = load(fwd);
    vf6 = load(dir);
    vf7.x = VF00.x + VF00.w;
    vf6.x = vf5.x * vf6.x;
    vf6.y = vf5.y * vf6.y;
    vf6.z = vf5.z * vf6.z;
    ACC.x = VF00.x + vf6.x;
    ACC.x = ACC.x + vf7.x * vf6.y;
    vf6.x = ACC.x + vf7.x * vf6.z;
    const float facing = vf6.x;
    if (!(coneCos < facing)) {
        return;
    }

    vf5 = load(dir);
    vf6 = qmtc2(f20);
    vf5.x = vf5.x * vf6.x;
    vf5.y = vf5.y * vf6.x;
    vf5.z = vf5.z * vf6.x;
    store(ray, vf5);
    const void* const bossPos2 =
        ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(selfLayout->posPtr.addr));
    vf5 = load(ray);
    vf6 = load(bossPos2);
    vf5.x = vf5.x + vf6.x;
    vf5.y = vf5.y + vf6.y;
    vf5.z = vf5.z + vf6.z;
    store(ray, vf5);
    *reinterpret_cast<float*>(sp30 + 0xc) = 1.0f;

    // ---- the raycast (0x4016C824 .. 0x4016C864) ---------------------------------
    //   0c07eb1c  jal getColiGroupByUserPathWork (a0 = s3, still the data-ctrl work --
    //             s3 is not reassigned to sp+64 until 0x4016C840)
    const uint32_t coliGroup = getColiGroupByUserPathWork(reinterpret_cast<uint8_t*>(scrWork));
    const uint32_t judgeFunc = ::getRealColJudgeFunc(reinterpret_cast<uint8_t*>(scrWork));
    const void* const bossPos3 = reinterpret_cast<const void*>(static_cast<std::uintptr_t>(selfLayout->posPtr.addr));
    const int64_t hit = ::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(rec), reinterpret_cast<float*>(const_cast<void*>(bossPos3)),
        reinterpret_cast<float*>(ray), static_cast<int32_t>(coliGroup), nullptr, nullptr, nullptr,
        aomcc_clip_ccdRecFn(judgeFunc), nullptr);

    if (hit == 0) {
        // 0x4016C908..0x4016C91C, in the binary's own order.
        vec4f rayEnd = load(ray);
        store(aiWork->wallPos, rayEnd);
        vec4f dirOut = load(dir);
        aiWork->wallCheck = 3;
        store(aiWork->wallDir, dirOut);
        return;
    }

    const void* const bossPos4 =
        ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(selfLayout->posPtr.addr));
    vf5 = load(sp40 + 0x40);
    vf6 = load(bossPos4);
    vf7 = vsub(vf5, vf6);
    vf7.x = vf7.x * vf7.x;
    vf7.z = vf7.z * vf7.z;
    vf7.x = vf7.x + vf7.z;
    Q = vsqrt(vf7.x);
    f20 = Q;

    if (!(f20 < maxDist)) {
        return;
    }

    if (f20 < 20.0f) {
        aiWork->wallCheck = 2;
        return;
    }

    const uint64_t attr = nico_GetGeometryPointerAttr(rec);
    if ((attr & ::manager::kCollisionAttrEventMask) == 0x00a00000ull) {
        return;
    }

    if (!(minDist <= f20)) {
        return;
    }

    // 0x4016C8E8..0x4016C900, in the binary's own order.
    aiWork->wallCheck = 1;
    vec4f hitPoint = load(sp40 + 0x40);
    store(aiWork->wallPos, hitPoint);
    vec4f dirOut = load(dir);
    store(aiWork->wallDir, dirOut);
}

// Exact port of SCRConditionNargaWallCheck2 (RETAIL GAMECORE 0x4016C950)
// UPGRADED: mods -- SCRConditionNargaWallCheck2 is hookable
// UNRECOVERABLE: obj (a0) and the distance (f12) come from independent EABI register pools, so
// their order is not in the binary. CHOICE: obj first, as SCRFuncNargaWallCheckMain above.
inline int64_t SCRConditionNargaWallCheck2(void* obj, float rayLength) {
    AOM_MOD_HOOK(SCRConditionNargaWallCheck2, obj, rayLength);
    using namespace ::vu0;

    void* const scrWork = ::gamecore::getSCRDataCtrlWork(obj);
    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));
    if (!(getPassageNum(scrWork) < 2)) {
        return 0;
    }

    // 160-byte frame: sp+16 the ray end (s1), sp+32 the collision record.
    alignas(16) uint8_t frame[160];
    uint8_t* const ray = frame + 16;
    uint8_t* const rec = frame + 32;
    vec4f vf5, vf6, vf7, ACC;
    float Q;

    vf5 = load(reinterpret_cast<uint8_t*>(scrWork) + 0x70);
    vf6 = load(::kernel::ps2mem::ps2ptr<uint8_t>(layout->posPtr.addr));
    vf7 = vsub(vf5, vf6);
    store(ray, vf7);
    *reinterpret_cast<int32_t*>(frame + 20) = 0;

    vf5 = load(ray);
    vf7.x = vf5.x * vf5.x;
    vf7.y = vf5.y * vf5.y;
    vf7.z = vf5.z * vf5.z;
    ACC.w = VF00.w * vf7.x;
    ACC.w = ACC.w + VF00.w * vf7.y;
    vf7.w = ACC.w + VF00.w * vf7.z;
    Q = vrsqrt(VF00.w, vf7.w);
    vf5.x = vf5.x * Q;
    vf5.y = vf5.y * Q;
    vf5.z = vf5.z * Q;
    store(ray, vf5);

    vf5 = load(ray);
    vf6 = qmtc2(rayLength);
    vf5.x = vf5.x * vf6.x;
    vf5.y = vf5.y * vf6.x;
    vf5.z = vf5.z * vf6.x;
    store(ray, vf5);

    vf5 = load(ray);
    vf6 = load(::kernel::ps2mem::ps2ptr<uint8_t>(layout->posPtr.addr));
    vf5.x = vf5.x + vf6.x;
    vf5.y = vf5.y + vf6.y;
    vf5.z = vf5.z + vf6.z;
    store(ray, vf5);
    *reinterpret_cast<float*>(frame + 28) = 1.0f;

    const uint32_t coliGroup = getColiGroupByUserPathWork(reinterpret_cast<uint8_t*>(scrWork));
    const uint32_t judgeFunc = ::getRealColJudgeFunc(reinterpret_cast<uint8_t*>(scrWork));
    return ::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(rec),
        reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(layout->posPtr.addr)), reinterpret_cast<float*>(ray),
        static_cast<int32_t>(coliGroup), nullptr, nullptr, nullptr, aomcc_clip_ccdRecFn(judgeFunc), nullptr);
}

inline void setAttainmentPosAndLock(intptr_t pathInfo, const void* pos);

// Exact port of SCRFuncNargaSetWallAttainPos (RETAIL GAMECORE 0x4016CA70):
// UPGRADED: mods -- SCRFuncNargaSetWallAttainPos is hookable
inline void SCRFuncNargaSetWallAttainPos(void* scriptCtx, float distance) {
    AOM_MOD_HOOK(SCRFuncNargaSetWallAttainPos, scriptCtx, distance);
    using namespace ::vu0;

    extern SCRDataCtrlWork* getSCRDataCtrlWork(void* ctx);  // Get path work

    // retail 4016CA8C jal; delay slot 4016CA90 is `mov.s f20,f12` -- a0 is unwritten from
    // the entry (saved to s1 at 4016CA78) to the call, and 4016CA94 re-feeds s1 to
    // getSCRDataCtrlWork, which this body already spells as scriptCtx.
    void* bossWork = ::gamecore::GetSCRCharaAIWorkPtr(scriptCtx);
    void* pathWork = ::gamecore::getSCRDataCtrlWork(scriptCtx);
    ::manager::LayoutClass* state = ::manager::GetLayoutClass(static_cast<uint8_t*>(scriptCtx));

    const float* dirPtr = static_cast<::gamecore::NargaWork*>(bossWork)->wallDir;
    vec4f vf5 = load(dirPtr);

    // Multiply by distance: vf5 *= distance
    vf5.x *= distance;
    vf5.y *= distance;
    vf5.z *= distance;

    // Get boss position
    uint8_t* bossPos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(state->posPtr.addr));
    vec4f vf6 = load(bossPos);

    // Add to boss position: vf5 += vf6
    vf5 = vadd(vf5, vf6);

    // Set W component to 1.0
    vf5.w = 1.0f;

    // Store result on stack (4016cad4 sqc2 vf5,0(sp)) and call setAttainmentPosAndLock with
    // a0 = the getSCRDataCtrlWork result (4016cae0 daddu a0,s2,zero) and a1 = sp.
    alignas(16) float resultPos[4];
    store(resultPos, vf5);

    setAttainmentPosAndLock(reinterpret_cast<intptr_t>(pathWork), resultPos);  // 4016cae8
}

// Exact port of SCRFuncNargaSetWallAttainDir (RETAIL GAMECORE 0x4016CB10)
// UPGRADED: mods -- SCRFuncNargaSetWallAttainDir is hookable
inline void SCRFuncNargaSetWallAttainDir(void* scriptCtx) {
    AOM_MOD_HOOK(SCRFuncNargaSetWallAttainDir, scriptCtx);
    using namespace ::vu0;

    ::gamecore::NargaWork* const aiWork =
        static_cast<::gamecore::NargaWork*>(::gamecore::GetSCRCharaAIWorkPtr(scriptCtx));
    ::gamecore::SCRDataCtrlWork* const dataWork = ::gamecore::getSCRDataCtrlWork(scriptCtx);
    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(scriptCtx));

    // 4016cb44 `lw a1,16508(s0)`: s0 is the getSCRDataCtrlWork result (the GetLayoutClass delay slot).
    ::manager::LayoutClass* const target = dataWork->playerLayout.get();
    const vec4f targetPos = load(::kernel::ps2mem::ps2ptr<uint8_t>(target->posPtr.addr));
    const vec4f bossPos = load(::kernel::ps2mem::ps2ptr<uint8_t>(layout->posPtr.addr));

    float* const dir = aiWork->wallDir;
    store(dir, vsub(targetPos, bossPos));
    aiWork->wallDir[1] = 0.0f;
    store(dir, normalize3(load(dir)));
}

// Exact port of SCRFuncNargaFloatMain (RETAIL GAMECORE 0x4016CBA8)
// UPGRADED: mods -- SCRFuncNargaFloatMain is hookable
inline void SCRFuncNargaFloatMain(void* obj, float minHeight, float maxHeight, float duration) {
    AOM_MOD_HOOK(SCRFuncNargaFloatMain, obj, minHeight, maxHeight, duration);
    extern SCRDataCtrlWork* getSCRDataCtrlWork(void* ctx);  // 0x4021CDD0 (reloc-named)

    ::gamecore::SCRDataCtrlWork* nargaWork = ::gamecore::getSCRDataCtrlWork(obj);  // 4016cbcc (a0 = obj)

    // Get timer and work pointer
    float timer = nargaWork->modeTime;        // 4016cbd4
    void* workPtr = nargaWork->moveCtrlWork;  // 4016cbd8

    // Interpolate height based on timer
    float height = minHeight;                                  // 4016cbe0 mov.s f12,f20
    if (timer < duration) {                                    // 4016cbe4/4016cbe8
        float ratio = ::vu0::ps2_div(timer, duration);         // 4016cbf8
        height = (minHeight - maxHeight) * ratio + maxHeight;  // 4016cbfc/cc00/cc04
    }

    // Get params from work structure
    int param3 = static_cast<int>(static_cast<::gamecore::WormCtrlWork*>(workPtr)->offsetMode);  // 4016cc08 -> a2
    float param4 = static_cast<::gamecore::WormCtrlWork*>(workPtr)->offsetParamC4;               // 4016cc0c -> f13

    retail::setOffsetParamWormCtrlWork(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),  // 4016cbdc
                                       height, param4,                                          // 4016cc24
                                       reinterpret_cast<uint8_t*>(workPtr), static_cast<uint32_t>(param3));
}

// Exact port of SCRFuncNargaSetPlayerDamage (RETAIL GAMECORE 0x4016CC30)
// UPGRADED: mods -- SCRFuncNargaSetPlayerDamage is hookable
// GAMECORE **RETAIL** 0x4016CC30.
inline void SCRFuncNargaSetPlayerDamage(void* scriptCtx, int32_t damageValue) {
    AOM_MOD_HOOK(SCRFuncNargaSetPlayerDamage, scriptCtx, damageValue);
    void* work = ::gamecore::GetSCRCharaAIWorkPtr(scriptCtx);               // 4016cc3c, a0 forwarded
    static_cast<::gamecore::NargaWork*>(work)->playerDamage = damageValue;  // 4016cc44 sw s0,0x5aa4(v0)
}

inline void setAttainmentPos(intptr_t pathInfo, const void* pos);

// Exact port of SCRFuncNargaSetPlayerAttainmentPos (RETAIL GAMECORE 0x4016CC58)
// UPGRADED: mods -- SCRFuncNargaSetPlayerAttainmentPos is hookable
// UNRECOVERABLE: the position of `obj` relative to the float parameter.  PS2 EABI draws GPR and
// FP argument registers from independent pools, so a0 carrying the object while f12 carries the
// threshold compiles to byte-identical code for either ordering.  CHOICE: the object pointer
// first, then the float.  TIE-BREAKER: it is the shape SCRFuncNargaWallCheckMain in this very
// file already uses for the same register split, and every other SCRFunc* in the tree.
inline void SCRFuncNargaSetPlayerAttainmentPos(void* obj, float distThreshold) {
    AOM_MOD_HOOK(SCRFuncNargaSetPlayerAttainmentPos, obj, distThreshold);
    uint8_t* const objPtr = reinterpret_cast<uint8_t*>(obj);
    const float f20 = distThreshold;

    void* const scrCtrl = ::gamecore::getSCRDataCtrlWork(objPtr);
    uint8_t* const scrWork = reinterpret_cast<uint8_t*>(scrCtrl);
    ::gamecore::SCRDataCtrlWork* const scrWorkObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(scrWork);
    // 4016cc80/84 jal GetLayoutClass(a0 = s0 = obj); v0 captured into s2 by the delay slot of
    // the NEXT jal (0x4016CC90), which is why it reads as "the previous v0".
    ::manager::LayoutClass* const selfLayout = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));

    // sp+16: the callee's hit record, 0x50 bytes, with the hit position at record+0x40 (= the
    // binary's sp+80).
    alignas(16) uint8_t rec[0x50];
    const float* const hitPos = reinterpret_cast<const ::manager::CollisionPoint*>(rec)->hitPoint;  // 4016cce4

    if (getPassageNum(scrCtrl) == 1) {  // 4016cc8c/94/98
        const uint32_t coliGroup = getColiGroupByUserPathWork(scrWork);
        const uint32_t judgeFunc = ::getRealColJudgeFunc(reinterpret_cast<uint8_t*>(scrCtrl));

        ::manager::LayoutClass* const playerLayout = scrWorkObj->playerLayout.get();

        const int64_t hit = ::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<int32_t*>(rec),                       // a0 = sp+16
            reinterpret_cast<float*>(static_cast<std::uintptr_t>(  // a1  4016ccbc
                selfLayout->posPtr.addr)),
            reinterpret_cast<float*>(static_cast<std::uintptr_t>(  // a2  4016ccc4
                playerLayout->posPtr.addr)),
            static_cast<int32_t>(coliGroup),  // a3  4016ccc0
            nullptr,                          // t0  4016cccc
            nullptr,                          // t1  4016ccd0
            nullptr,                          // t2  4016ccd4
            aomcc_clip_ccdRecFn(judgeFunc),
            nullptr);  // 0(sp) 4016ccdc

        if (hit != 0) {  // 4016cce0
            // 4016cce8/ec: the object's own world position quad.
            ::manager::LayoutClass* const playerLayout = scrWorkObj->playerLayout.get();
            const float* const selfPos =
                ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(playerLayout->posPtr.addr));

            // vsub.xyzw computes all four lanes; vmul.xz then squares only x and z (y and w
            // keep the subtraction result, untouched) and vaddz.x folds z into x.  Only vf7.x
            // is read afterwards, so the y and w lanes are dead.
            const float dx = selfPos[0] - hitPos[0];                   // 4016ccf8 (x lane)
            const float dz = selfPos[2] - hitPos[2];                   // 4016ccf8 (z lane)
            const float distanceXZ = ::vu0::vsqrt(dx * dx + dz * dz);  // 4016ccfc..4016cd10

            if (distanceXZ < f20) {                                             // 4016cd14/18
                setAttainmentPos(reinterpret_cast<intptr_t>(scrWork), hitPos);  // 4016cd20
                return;
            }
            // bc1f falls into the shared tail at 0x4016CD34 with a2 already loaded.
            setAttainmentPos(reinterpret_cast<intptr_t>(scrWork), selfPos);  // 4016cd34/38
            return;
        }
    }

    // 4016cd30/34/38 -- the plain fallback: aim at the object's own current position.
    ::manager::LayoutClass* const playerLayout = scrWorkObj->playerLayout.get();
    setAttainmentPos(reinterpret_cast<intptr_t>(scrWork),
                     ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(playerLayout->posPtr.addr)));
}

// Exact port of SCRConditionNargaPlayerDamage (RETAIL GAMECORE 0x4016CD90)
// UPGRADED: mods -- SCRConditionNargaPlayerDamage is hookable
inline int32_t SCRConditionNargaPlayerDamage(uint32_t scriptCtx) {
    AOM_MOD_HOOK(SCRConditionNargaPlayerDamage, scriptCtx);
    // Call helper to get work base pointer
    void* work = ::gamecore::GetSCRCharaAIWorkPtr(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(scriptCtx))));

    int32_t damageFlag = static_cast<::gamecore::NargaWork*>(work)->playerDamage;

    // Return 1 if damaged, 0 otherwise (sltu v0, zero, v0 -> v0 = (v0 != 0))
    return (damageFlag != 0) ? 1 : 0;
}

// Exact port of SCRFuncNargaWayVolumeMain (RETAIL GAMECORE 0x4016CDB8)
// UPGRADED: mods -- SCRFuncNargaWayVolumeMain is hookable
inline void SCRFuncNargaWayVolumeMain(uint32_t scriptCtx, uint32_t objHandle) {
    AOM_MOD_HOOK(SCRFuncNargaWayVolumeMain, scriptCtx, objHandle);
    // Call helper to get work base pointer
    void* aiWork = ::gamecore::GetSCRCharaAIWorkPtr(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(scriptCtx))));

    const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(objHandle);
    const uint32_t sheet =
        tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(objHandle - tag.back()) : 0u;  // 0x4016CDF8 lw t1,0(v0)

    uint32_t dataPtr = 0;
    if (sheet != 0 && static_cast<int32_t>(sheet) != DldSysUndefSymbol)
        dataPtr = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(sheet)->dataAdrs;
    if (dataPtr == 0)
        return;

    const uint32_t attrSurface = ::kernel::ps2mem::ps2ptr<::gamecore::SCRTargetAttrVolume>(dataPtr)->targetAttrSurface;
    if (attrSurface == 0)
        return;

    ::manager::LayoutClass* workResult =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scriptCtx)));
    void* finalDest = &static_cast<::gamecore::NargaWork*>(aiWork)->wallNear;

    // Get additional param from dataPtr
    void* param = ::kernel::ps2mem::ps2ptr<void>(workResult->posPtr.addr);

    (void)::manager::CheckCollisionInsideOfSurfaceXZ(reinterpret_cast<uint64_t*>(finalDest),
                                                     static_cast<int32_t>(attrSurface),
                                                     reinterpret_cast<const float*>(param));
}

// Exact port of SCRConditionNargaStruggleStart (RETAIL GAMECORE 0x4016CEC8)
// UPGRADED: mods -- SCRConditionNargaStruggleStart is hookable
// UNRECOVERABLE: the position of `obj` relative to the float parameter.  The PS2 EABI draws GPR
// and FP argument registers from independent pools, so `obj` in a0 with the distance in f12
// compiles to byte-identical code for either ordering.  CHOICE (a choice, not a derivation):
// object first, then the float -- the tie-breaker is that this is the shape every sibling in
// this file already carries (SCRFuncNargaWallCheckMain, SCRConditionNargaWallCheck2).
//
// What it does: builds the boss's local Z axis from its orientation quaternion at
// layoutClass+0x13C, flattens it to the XZ plane and normalises it -- the SAME VU0 block,
// instruction word for instruction word, as SCRFuncNargaWallCheckMain's block A above -- scales
// it by the incoming distance, adds the boss position at layoutClass+0x134 to get a ray end
// point, and casts against the path's collision group.  On a hit it asks the surface attribute
// three times and returns 1 if (attr & 0x01E00000) is 0x00200000, 0x00800000 or 0x00A00000;
// otherwise 0.  Nothing is stored back -- it is a pure predicate.
inline int SCRConditionNargaStruggleStart(void* obj, float rayLength) {
    AOM_MOD_HOOK(SCRConditionNargaStruggleStart, obj, rayLength);
    using namespace ::vu0;

    uint8_t* const objPtr = reinterpret_cast<uint8_t*>(obj);
    const float rayLen = rayLength;

    void* const scrWork = ::gamecore::getSCRDataCtrlWork(objPtr);
    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));

    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(176, 0x10);
    uint8_t* const frame = reinterpret_cast<uint8_t*>(s_frame);
    std::uint8_t* const sp10 = frame + 0x10;
    std::uint8_t* const sp20 = frame + 0x20;
    uint8_t* const ray = sp10;  // s0
    uint8_t* const rec = sp20;  // s1 (second use)

    // VU0 register file.  ONE declaration each, at function scope: the block below carries lanes
    // across masked writes.  vf0 is the hardware constant (0,0,0,1), spelled VF00 -- never zero.
    vec4f vf4, vf5, vf6, vf7, vf8;
    vec4f ACC;
    float Q;

    // ---- 0x4016CF08 lw v0,316(s1) / 0x4016CF0C lqc2 vf4,0(v0) ------------------------------
    // +0x13C is a 4-byte PS2 pointer field (`lw`); a host 8-byte read would carry the
    // neighbouring word in its upper half.
    vf4 = load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(layout->quatPtr.addr)));

    vf5 = vmul(vf4, vf4);     // (x^2, y^2, z^2, w^2)
    vf6 = vmr32(vf4);         // (y, z, w, x)
    vf7 = vmul(vf6, vf4);     // (yx, zy, wz, xw)
    vf6 = vmr32(vf6);         // (z, w, x, y)
    vf8 = vmul(vf6, vf4);     // (zx, wy, xz, yw)
    vf6.z = VF00.z - vf5.x;   // -x^2
    vf6.z = vf6.z - vf5.y;    // -(x^2 + y^2)
    vf6.y = vf7.y + vf7.w;    // zy + xw
    vf6.x = vf8.x - vf8.y;    // zx - wy
    vf6.w = VF00.w - VF00.w;  // 1 - 1 = 0
    vf5.w = VF00.w + VF00.w;  // 1 + 1 = 2.0f
    vf6.x = vf6.x * vf5.w;
    vf6.y = vf6.y * vf5.w;
    vf6.z = vf6.z * vf5.w;
    vf6.z = vf6.z + VF00.w;
    store(ray, vf6);
    *reinterpret_cast<int32_t*>(sp10 + 0x4) = 0;

    vf5 = load(ray);
    vf7.x = vf5.x * vf5.x;
    vf7.y = vf5.y * vf5.y;
    vf7.z = vf5.z * vf5.z;
    ACC.w = VF00.w * vf7.x;
    ACC.w = ACC.w + VF00.w * vf7.y;
    vf7.w = ACC.w + VF00.w * vf7.z;
    Q = vrsqrt(VF00.w, vf7.w);
    vf5.x = vf5.x * Q;
    vf5.y = vf5.y * Q;
    vf5.z = vf5.z * Q;
    store(ray, vf5);

    vf5 = load(ray);
    vf6 = qmtc2(rayLen);
    vf5.x = vf5.x * vf6.x;
    vf5.y = vf5.y * vf6.x;
    vf5.z = vf5.z * vf6.x;
    store(ray, vf5);

    const void* const bossPos = ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(layout->posPtr.addr));
    vf5 = load(ray);
    vf6 = load(bossPos);
    vf5.x = vf5.x + vf6.x;
    vf5.y = vf5.y + vf6.y;
    vf5.z = vf5.z + vf6.z;
    store(ray, vf5);
    *reinterpret_cast<float*>(sp10 + 0xc) = 1.0f;

    const uint32_t coliGroup = getColiGroupByUserPathWork(reinterpret_cast<uint8_t*>(scrWork));
    const uint32_t judgeFunc = ::getRealColJudgeFunc(reinterpret_cast<uint8_t*>(scrWork));
    const void* const bossPos2 = reinterpret_cast<const void*>(static_cast<std::uintptr_t>(layout->posPtr.addr));
    const int64_t hit = ::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(rec), reinterpret_cast<float*>(const_cast<void*>(bossPos2)),
        reinterpret_cast<float*>(ray), static_cast<int32_t>(coliGroup), nullptr, nullptr, nullptr,
        aomcc_clip_ccdRecFn(judgeFunc), nullptr);

    if (hit == 0) {
        return 0;
    }

    if ((nico_GetGeometryPointerAttr(rec) & ::manager::kCollisionAttrEventMask) == 0x00200000ull) {
        return 1;
    }
    if ((nico_GetGeometryPointerAttr(rec) & ::manager::kCollisionAttrEventMask) == 0x00800000ull) {
        return 1;
    }
    if ((nico_GetGeometryPointerAttr(rec) & ::manager::kCollisionAttrEventMask) == 0x00a00000ull) {
        return 1;
    }
    return 0;
}

// Exact port of SCRFuncNargaPlayerStop (RETAIL GAMECORE 0x4016D068)
// UPGRADED: mods -- SCRFuncNargaPlayerStop is hookable
inline void SCRFuncNargaPlayerStop() {
    AOM_MOD_HOOK(SCRFuncNargaPlayerStop);
    // Empty - function does nothing
}

}  // namespace gamecore
