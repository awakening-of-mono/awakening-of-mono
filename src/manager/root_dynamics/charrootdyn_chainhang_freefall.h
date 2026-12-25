#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"  // kernel::iosGetStabXZVector (KERNEL 0x400117A0)
#include "../character/character_class_struct.h"

extern "C" std::int64_t charrootdyn_slideExceptionJudgeCB(std::int32_t* entry, std::int32_t param);

namespace manager {

// Forward declarations for functions defined in headers included at the bottom.
// Declared here so function bodies above the bottom-include can call them.
uint32_t ClipCollisionFinderWithKeepSlopeLimit(float slope, uint32_t* outResult, const float* endPos,
                                               const uint32_t* startPos, const int32_t* finder,
                                               const uint8_t* slopeLimit);
float GetPlaneSlopeDegree(const float* plane);
const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
void GetPlaneZTopYPlaneCoordQuaternion(float* out, const float* plane);
float GetGeometryPointerSurfaceSlopeDegree(::manager::GeometryPointer* geo);
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
int32_t ParentLayoutObj(int32_t childObj, ::manager::GeometryPointer* parentGeoPtr);
// charrootdyn_updateCharacterClassParentGeometry: defined in root_dynamics_motion.h.
// Faithful 3-arg signature (disasm 0x400aef98:
// a0/a1/a2 are forwarded UNCHANGED to UpdateLayoutClassParentGeometry 0x4026f9c8).
int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass* charClass, const float* posOffset,
                                                       const float* localOffset);
void charrootdyn_getRegularColFinderPosition(float* output, uint8_t* obj, const float* quat, const float* pos);
int32_t charrootdyn_slidecollisionCB(uint8_t* outBuf, const uint8_t* startPos, const uint8_t* endPos,
                                     const float* offset, uint8_t* collParams, uint8_t* collFinder, void* callback,
                                     int32_t callbackParam, float radius, float slideThreshold);

// charrootdyn_slideExceptionJudgeCB is declared at global scope above (before `namespace manager`).

// Exact port of charrootdyn_getNipPlaneStatus (RETAIL MANAGER 0x4025B068)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40255F50 -- character class offsets
// UPGRADED: mods -- charrootdyn_getNipPlaneStatus is hookable
inline int32_t charrootdyn_getNipPlaneStatus(float* out, ::manager::CharacterClass* charClass,
                                             ::manager::GeometryPointer* geoPtr) {
    AOM_MOD_HOOK(charrootdyn_getNipPlaneStatus, out, charClass, geoPtr);
    const float* plane = GetGeometryPointerSurfacePlane(geoPtr);
    int32_t result = 0;

    // 400a5fa0/400a5fb8 lui 0x(b|3)f7f + ori 0xbe76 = 0x3F7FBE76 = 0.99899995f, NOT 0.999f
    // (0.999f is 0x3F7FBE77 — one ULP higher).
    if (plane[1] < 0.0f) {
        if (plane[1] < -0.99899995f)
            return result;
    } else {
        if (0.99899995f < plane[1])
            return result;
    }

    float stabVec[4];
    ::kernel::iosGetStabXZVector(stabVec, plane);

    const float planeScale = charClass->collisionRadius;
    stabVec[0] *= planeScale;
    stabVec[1] *= planeScale;
    stabVec[2] *= planeScale;

    float normalStep[4] = {plane[0] * 0.01f, plane[1] * 0.01f, plane[2] * 0.01f, plane[3]};

    float surfacePos[4];
    GetGeometryPointerPosition(surfacePos, geoPtr);

    static thread_local const std::uintptr_t s_clipStart = ::kernel::ps2mem::createPartition(16, 0x10);
    float* const clipStart = reinterpret_cast<float*>(s_clipStart);
    clipStart[0] = surfacePos[0] + normalStep[0];
    clipStart[1] = surfacePos[1] + normalStep[1];
    clipStart[2] = surfacePos[2] + normalStep[2];
    clipStart[3] = surfacePos[3];
    float clipEnd[4] = {clipStart[0] + stabVec[0], clipStart[1] + stabVec[1], clipStart[2] + stabVec[2], clipStart[3]};

    uint32_t hitResult[10] = {};
    if (ClipCollisionFinderWithKeepSlopeLimit(0.0f, hitResult, reinterpret_cast<const float*>(clipStart),
                                              reinterpret_cast<const uint32_t*>(clipEnd),
                                              &charClass->collisionFinderCount, nullptr) == 0) {
        return result;
    }

    // hit[0..3] = position, hit[4..7] = normal (from outResult)
    const float* hit = reinterpret_cast<const float*>(hitResult);
    *reinterpret_cast<int32_t*>(out) = 1;
    const float dx = surfacePos[0] - hit[0];
    const float dy = surfacePos[1] - hit[1];
    const float dz = surfacePos[2] - hit[2];
    out[1] = dx * dx + dy * dy + dz * dz;
    out[2] = GetPlaneSlopeDegree(hit + 4);
    std::memcpy(out + 4, hit, 16);
    return 1;
}

inline int32_t UnlinkSecureParentInfo(int32_t info);
inline int32_t LinkSecureParentInfoByGP(int32_t info, ::manager::GeometryPointer* gp);

// Exact port of charrootdyn_setLandingStatus (RETAIL MANAGER 0x4025D5D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40257F38 -- class offsets; the landing parent record is relinked through
// the secure parent info calls, four landing fields are cleared, and the slope comes from the surface plane
// UPGRADED: mods -- charrootdyn_setLandingStatus is hookable
inline void charrootdyn_setLandingStatus(uint8_t* obj, ::manager::GeometryPointer* geom_point, float time_scale) {
    AOM_MOD_HOOK(charrootdyn_setLandingStatus, obj, geom_point, time_scale);
    using namespace vu0;

    // Low-4GB arena: stack_buf goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stack_buf =
        ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 160, 0x10);
    uint8_t* const stack_buf = reinterpret_cast<uint8_t*>(s_stack_buf);
    float* const landVel = reinterpret_cast<float*>(stack_buf + 0x10);
    std::uint8_t* const gpPosSlot = stack_buf + 0x20;
    float* const planeQuat = reinterpret_cast<float*>(stack_buf + 0x30);
    float* const refDir = reinterpret_cast<float*>(stack_buf + 0x40);
    std::uint8_t* const localOffset = stack_buf + 0x50;
    std::uint8_t* const surfaceAttr = stack_buf + 0x60;

    ::manager::CharacterClass* const characterObj = ::manager::GetCharacterClass(obj);
    uint8_t* const character = reinterpret_cast<uint8_t*>(characterObj);
    ::manager::CharacterClass* const characterClass = reinterpret_cast<::manager::CharacterClass*>(character);

    characterClass->slipApplied = 0;
    store(characterObj->motionInterpRootOfs, load(::ZeroVector));
    characterClass->slipRequest = 0;
    std::memset(characterObj->slideVector, 0, 16);
    characterClass->windForceMoveRequest = 0;
    std::memset(characterObj->windVelocity, 0, 16);

    const int32_t record = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&characterObj->hColFindInfo));
    UnlinkSecureParentInfo(record);
    LinkSecureParentInfoByGP(record, geom_point);
    characterObj->hColDistance = 0.0f;
    (void)charrootdyn_getNipPlaneStatus(reinterpret_cast<float*>(&characterObj->nipPlaneFindFlag), characterObj,
                                        geom_point);

    uint8_t* const gpPoint = gpPosSlot;
    GetGeometryPointerPosition(reinterpret_cast<float*>(gpPoint), geom_point);
    GetCollisionDBCurrentPointOnLastPlane(reinterpret_cast<float*>(stack_buf),
                                          reinterpret_cast<const int32_t*>(geom_point),
                                          reinterpret_cast<const float*>(gpPoint));

    // Every op here is .xyz: w carries the geometry position's w through to +0x540.
    vec4f delta = load(gpPoint);
    delta = vmove_xyz(delta, vsub(delta, load(stack_buf)));
    store(landVel, delta);
    delta = vmulbc_xyz_x(load(landVel), qmtc2(time_scale));
    store(landVel, delta);
    delta = load(landVel);
    store(characterObj->landingVelocity, vmove_xyz(delta, vsub(delta, load(characterObj->layout.velocity))));

    characterClass->hitGround = 1;
    ParentLayoutObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)), geom_point);

    const float* const plane_data = GetGeometryPointerSurfacePlane(geom_point);
    GetGeometryPointerSurfaceAttribute(reinterpret_cast<uint64_t*>(surfaceAttr), geom_point);
    const uint64_t collision_data = *reinterpret_cast<uint64_t*>(surfaceAttr);
    characterObj->lastParentColAttr = collision_data;
    characterObj->parentColAttr = collision_data;
    characterObj->parentPlaneSlopeDegree = GetPlaneSlopeDegree(plane_data);

    uint8_t* const quaternion_ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(characterObj->layout.quatPtr.addr);
    store(characterObj->parentPlane, load(plane_data));
    GetPlaneZTopYPlaneCoordQuaternion(planeQuat, plane_data);

    // The quaternion's Z axis; every op from vsubbc.z.x on writes one lane.
    vec4f quat = load(quaternion_ptr);
    vec4f vf5 = vmul(quat, quat);
    vec4f vf6 = vmr32(quat);
    vec4f vf7 = vmul(vf6, quat);
    vf6 = vmr32(vf6);
    vec4f vf8 = vmul(vf6, quat);
    vf6.z = -vf5.x;
    vf6.z = vf6.z - vf5.y;
    vf6.y = vf7.y + vf7.w;
    vf6.x = vf8.x - vf8.y;
    vf6.w = 0.0f;
    vf5.w = 2.0f;
    vf6.x *= vf5.w;
    vf6.y *= vf5.w;
    vf6.z *= vf5.w;
    vf6.z += 1.0f;
    store(refDir, vf6);

    characterObj->parentPlaneTurnYAngle = GetTurnYAngleFromGlobalDir(planeQuat, refDir);

    SetLayoutClassRootQuaternion(character, reinterpret_cast<const float*>(
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(characterObj->layout.quatPtr.addr)));

    charrootdyn_getLocalOffsetFromParentGPwithGPCoordinate(
        localOffset, geom_point,
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(characterObj->layout.posPtr.addr)));

    const float* const result = reinterpret_cast<const float*>(localOffset);
    float* const dest = characterObj->fallDownLandingOffset;
    dest[0] = result[0];
    dest[1] = result[1];
    dest[2] = result[2];
}

inline void motrootdyn_setupPendulumWork(int32_t obj, uint8_t* charClass, const float* params);

// Exact port of motrootdyn_startchainhang (RETAIL MANAGER 0x4026BF20)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025F948 -- the chain parent record's link flag, a cleared root offset,
// and the pendulum work setup
// UPGRADED: mods -- motrootdyn_startchainhang is hookable
inline void motrootdyn_startchainhang(int32_t obj, uint8_t* charClass, const float* params) {
    AOM_MOD_HOOK(motrootdyn_startchainhang, obj, charClass, params);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    if (charClassObj->chainFindInfo.linked != 0) {
        ParentLayoutObj(obj, &charClassObj->chainFindInfo.geometryPointer);
        std::memset(charClassObj->motionInterpRootOfs, 0, 16);
    }
    motrootdyn_setupPendulumWork(obj, charClass, params);
}

// Exact port of motrootdyn_freefallSlideCollision (RETAIL MANAGER 0x4025D420)
// Name invented: not in the binary
// UPGRADED: mods -- motrootdyn_freefallSlideCollision is hookable
inline void motrootdyn_freefallSlideCollision(int32_t obj, uint8_t* charClass) {
    AOM_MOD_HOOK(motrootdyn_freefallSlideCollision, obj, charClass);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    using namespace vu0;

    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0xF0, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_frame);
    uint8_t* const slideOut = sp;
    uint8_t* const slideFrom = sp + 0x90;
    uint8_t* const slideTo = sp + 0xA0;
    uint8_t* const rotatedBuf = sp + 0xB0;
    int32_t* const judgeArg = reinterpret_cast<int32_t*>(sp + 0xC0);

    uint8_t* const curPos = ::kernel::ps2mem::ps2ptr<uint8_t>(charClassObj->layout.posPtr.addr);
    uint8_t* const prevPos = ::kernel::ps2mem::ps2ptr<uint8_t>(charClassObj->layout.prevPosPtr.addr);
    const uint8_t* const quatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(charClassObj->layout.quatPtr.addr);
    const float radius = charClassObj->collisionSphere[3];

    vec4f vf8 = load(charClassObj->collisionSphere);
    vec4f vf12{};
    vf12.x = VF00.x + VF00.w;
    vf12.y = VF00.y + VF00.w;
    vf12.z = VF00.z + VF00.w;
    vec4f vf11 = load(quatPtr);
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f ACC = vopmula(vf11, vf12);
    vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};
    vec4f vf10 = vmadd_xyz(ACC, vf11, vf12);
    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
    ACC = vopmula(vf11, vf10);
    vf15 = {ACC.x + vf10.x * vf11.w, ACC.y + vf10.y * vf11.w, ACC.z + vf10.z * vf11.w, vf15.w};
    vf16 = {ACC.x - vf10.x * vf11.w, ACC.y - vf10.y * vf11.w, ACC.z - vf10.z * vf11.w, vf16.w};
    ACC = vopmula(vf13, vf12);
    vec4f vf17 = vmadd_xyz(ACC, vf13, vf12);
    ACC = vopmula(vf15, vf12);
    vf15 = {ACC.x, ACC.y, ACC.z, vf15.w};
    vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);
    const vec4f rotated = mat4_mul_vec4(vf14, vf15, vf16, VF00, vf8);
    store(rotatedBuf, rotated);

    store(slideFrom, vadd_xyz(load(prevPos), load(rotatedBuf)));
    store(slideTo, vadd_xyz(load(curPos), load(rotatedBuf)));

    uintptr_t slideCallback = 0;
    int32_t slideCallbackParam = 0;
    const uint32_t parentLayout = charClassObj->animation.curAnimation.addr;
    if (parentLayout != 0) {
        judgeArg[0] = static_cast<int32_t>(
            (::kernel::ps2mem::ps2ptr<::manager::MotionKind>(parentLayout)->motionFlags >> 11) & 1U);
        judgeArg[1] = static_cast<int32_t>(
            (::kernel::ps2mem::ps2ptr<::manager::MotionKind>(parentLayout)->motionFlags >> 15) & 1U);
        slideCallback =
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::charrootdyn_slideExceptionJudgeCB);
        slideCallbackParam = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(judgeArg));
    }
    const int32_t slid = charrootdyn_slidecollisionCB(
        slideOut, slideFrom, slideTo, ::ZeroVector, charClassObj->collisionFinder, nullptr,
        reinterpret_cast<void*>(slideCallback), slideCallbackParam, radius, __builtin_bit_cast(float, 0x3C23D70Au));

    if (slid != 0) {
        vec4f adjusted = load(slideOut);
        const vec4f r = load(rotatedBuf);
        adjusted.x -= r.x;
        adjusted.y -= r.y;
        adjusted.z -= r.z;
        store(curPos, adjusted);
    }

    charrootdyn_getRegularColFinderPosition(&charClassObj->prevCollisionFinderPos[0], charClass,
                                            ::kernel::ps2mem::ps2ptr<float>(charClassObj->layout.quatPtr.addr),
                                            ::kernel::ps2mem::ps2ptr<float>(charClassObj->layout.prevPosPtr.addr));

    store(charClassObj->fallDownTopPos, load(::kernel::ps2mem::ps2ptr<uint8_t>(charClassObj->layout.posPtr.addr)));
}

// Exact port of motrootdyn_startfreefall (RETAIL MANAGER 0x40265020)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025FB20 -- class offsets; slide split out
// UPGRADED: mods -- motrootdyn_startfreefall is hookable
inline void motrootdyn_startfreefall(int32_t obj_id, uint8_t* charClass) {
    AOM_MOD_HOOK(motrootdyn_startfreefall, obj_id, charClass);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    charrootdyn_updateCharacterClassParentGeometry(charClassObj, ::ZeroPoint, &charClassObj->motionInterpRootOfs[0]);
    motrootdyn_freefallSlideCollision(obj_id, charClass);
}

// Exact port of motrootdyn_startfreefall_from_pendulum (RETAIL MANAGER 0x40265068)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025FCB0 -- class offsets; slide split out
// UPGRADED: mods -- motrootdyn_startfreefall_from_pendulum is hookable
inline void motrootdyn_startfreefall_from_pendulum(int32_t obj_id, uint8_t* charClass) {
    AOM_MOD_HOOK(motrootdyn_startfreefall_from_pendulum, obj_id, charClass);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    using namespace vu0;

    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(0x30, 0x10);
    float* const stack = reinterpret_cast<float*>(s_stack);

    vec4f vf8 = load(charClassObj->parentLocalOffset);
    vec4f vf12{};
    vf12.x = VF00.x + VF00.w;
    vf12.y = VF00.y + VF00.w;
    vf12.z = VF00.z + VF00.w;
    vec4f vf11 = load(charClassObj->rootShiftBlendQuat);
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f ACC = vopmula(vf11, vf12);
    vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};
    vec4f vf10 = vmadd_xyz(ACC, vf11, vf12);
    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
    ACC = vopmula(vf11, vf10);
    vf15 = {ACC.x + vf10.x * vf11.w, ACC.y + vf10.y * vf11.w, ACC.z + vf10.z * vf11.w, vf15.w};
    vf16 = {ACC.x - vf10.x * vf11.w, ACC.y - vf10.y * vf11.w, ACC.z - vf10.z * vf11.w, vf16.w};
    ACC = vopmula(vf13, vf12);
    vec4f vf17 = vmadd_xyz(ACC, vf13, vf12);
    ACC = vopmula(vf15, vf12);
    vf15 = {ACC.x, ACC.y, ACC.z, vf15.w};
    vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);
    store(stack, mat4_mul_vec4(vf14, vf15, vf16, VF00, vf8));

    charrootdyn_updateCharacterClassParentGeometry(charClassObj, ::ZeroPoint, stack);
    motrootdyn_freefallSlideCollision(obj_id, charClass);
}

inline int32_t UnlinkSecureParentInfo(int32_t info);
inline int32_t LinkSecureParentInfoByGP(int32_t info, ::manager::GeometryPointer* gp);

// Exact port of charrootdyn_setChainFindStatus (RETAIL MANAGER 0x40264FE0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025F8B0 -- the chain parent record, relinked through the secure parent info calls
// UPGRADED: mods -- charrootdyn_setChainFindStatus is hookable
inline void charrootdyn_setChainFindStatus(int32_t charClass, uint8_t* geoPtr) {
    AOM_MOD_HOOK(charrootdyn_setChainFindStatus, charClass, geoPtr);
    const int32_t record = charClass + static_cast<int>(offsetof(::manager::CharacterClass, chainFindInfo));
    UnlinkSecureParentInfo(record);
    LinkSecureParentInfoByGP(record, reinterpret_cast<::manager::GeometryPointer*>(geoPtr));
}

}  // namespace manager

#include "../collision/collision_db.h"
// === end transitional wrapper ===
