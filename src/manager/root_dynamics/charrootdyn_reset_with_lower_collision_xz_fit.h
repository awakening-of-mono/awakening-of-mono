#pragma once

#include "../character/character_class_struct.h"
// Pure body fragment - namespace / includes provided by collision_and_character/character_collision.h.

int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                     int32_t* collDB, void* filterCB, int32_t filterParam);
inline int32_t ParentLayoutObj(int32_t childObj, ::manager::GeometryPointer* parentGeoPtr);
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
inline void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
inline void GetGeometryPointerQuaternion(float* out, ::manager::GeometryPointer* geo);
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);

// Exact port of charrootdyn_resetRootForXZFit (RETAIL MANAGER 0x4025E288)
// Name invented: not in the binary
// UPGRADED: mods -- charrootdyn_resetRootForXZFit is hookable
inline void charrootdyn_resetRootForXZFit(uint8_t* obj) {
    AOM_MOD_HOOK(charrootdyn_resetRootForXZFit, obj);
    using namespace vu0;

    ::manager::CharacterClass* const ccObj = ::manager::GetCharacterClass(obj);
    uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    ::manager::CharacterClass* const ccClass = reinterpret_cast<::manager::CharacterClass*>(cc);
    if (ccObj->layout.hasGeometryPointer != 0) {
        alignas(16) float newQuat[4];
        alignas(16) float axisY[4];
        alignas(16) float axisZ[4];
        alignas(16) float diffQuat[4];
        alignas(16) float pos[4];
        alignas(16) float geoPos[4];

        const float* const plane = GetGeometryPointerSurfacePlane(&ccObj->layout.geometryPointer);
        const float* const quatPtr = ::kernel::ps2mem::ps2ptr<float>(ccObj->layout.quatPtr.addr);
        store(axisY, quat_axis_y(load(quatPtr)));
        store(axisZ, quat_axis_z(load(quatPtr)));
        ::kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat, plane, axisY, axisZ);

        const vec4f vf14 = quat_mul(load(quatPtr), load(diffQuat));
        vec4f vf15 = vmul(vf14, vf14);
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        store(newQuat, vmulq(vf14, vrsqrt(VF00.w, vf15.x)));

        std::memcpy(pos, ::kernel::ps2mem::ps2ptr<uint8_t>(ccObj->layout.posPtr.addr), 16);
        GetGeometryPointerPosition(geoPos, &ccObj->layout.geometryPointer);

        vec4f r0, r1, r2;
        quat_matrix_rows(load(newQuat), r0, r1, r2);
        vec4f r3 = load(geoPos);
        r3.w = VF00.w;
        vec4f vf25 = VF00;
        vf25.x = vsubbc_w(VF00, VF00).x;
        vec4f vf28 = vmulbc_xyz_x(r3, vf25);
        vf28.w = 0.0f;
        vec4i t3;
        std::memcpy(&t3, &VF00, 16);
        vec4i t0, t1, t2;
        std::memcpy(&t0, &r0, 16);
        std::memcpy(&t1, &r1, 16);
        std::memcpy(&t2, &r2, 16);
        const vec4i t4 = pextlw(t1, t0);
        const vec4i t5 = pextuw(t1, t0);
        const vec4i t6 = pextlw(t3, t2);
        const vec4i t7 = pextuw(t3, t2);
        const vec4i i0 = pcpyld(t6, t4);
        const vec4i i1 = pcpyud(t4, t6);
        const vec4i i2 = pcpyld(t7, t5);
        vec4f inv0, inv1, inv2;
        std::memcpy(&inv0, &i0, 16);
        std::memcpy(&inv1, &i1, 16);
        std::memcpy(&inv2, &i2, 16);
        vec4f acc = vmulabc_x(inv0, vf28);
        acc = vmaddabc_y(acc, inv1, vf28);
        acc = vmaddabc_z(acc, inv2, vf28);
        vec4f inv3 = vmaddbc_w(acc, VF00, vf28);
        inv3.w = VF00.w;

        uint8_t* const localPos = reinterpret_cast<uint8_t*>(&ccObj->motionInterpRootOfs[0]);
        uint8_t* const localOffset = reinterpret_cast<uint8_t*>(&ccObj->rootGlobalXZOffset[0]);
        store(localPos, mat4_mul_vec4(inv0, inv1, inv2, inv3, load(pos)));
        std::memcpy(pos, localPos, 16);
        *reinterpret_cast<int32_t*>(localPos + 0x0) = 0;
        *reinterpret_cast<int32_t*>(localPos + 0xC) = 0;
        *reinterpret_cast<int32_t*>(localPos + 0x8) = 0;
        reinterpret_cast<int32_t*>(pos)[3] = 0;
        reinterpret_cast<int32_t*>(pos)[1] = 0;
        store(localOffset, mat4_mul_vec4(r0, r1, r2, r3, load(pos)));
        *reinterpret_cast<int32_t*>(localOffset + 0x4) = 0;
        SetLayoutClassRootQuaternion(cc, newQuat);
    }
    const int32_t parented = ccObj->layout.hasGeometryPointer;
    ccClass->rootDynKindReset = 1;
    if (parented != 0) {
        GetGeometryPointerPosition(ccObj->layout.geoDynamics->geometryPointPos, &ccObj->layout.geometryPointer);
        GetGeometryPointerQuaternion(&ccObj->parentGeometryQuat[0], &ccObj->layout.geometryPointer);
    }
}

// Exact port of charrootdyn_resetRootDynamicsWithLowerCollisionForXZFit (RETAIL MANAGER 0x40265470)
// UPGRADED: mods -- charrootdyn_resetRootDynamicsWithLowerCollisionForXZFit is hookable
inline void charrootdyn_resetRootDynamicsWithLowerCollisionForXZFit(uint8_t* obj) {
    AOM_MOD_HOOK(charrootdyn_resetRootDynamicsWithLowerCollisionForXZFit, obj);
    // 4026547c jal 0x40245e38 GetCharacterClass, with `daddu s0,a0,zero` in the delay slot, so
    // s0 = obj survives the call.  The binary does not test v0 -- there is no branch between the
    // call and the `lw a1,308(v0)` below, so no null guard belongs here.
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(obj);

    const std::uint32_t posPtr = cc->layout.posPtr.addr;

    std::uint8_t* const collDB = cc->collisionFinder;

    alignas(16) int32_t testPos[4];
    std::memcpy(testPos, ::kernel::ps2mem::ps2ptr<const std::uint8_t>(posPtr), 16);
    *reinterpret_cast<float*>(&testPos[1]) += -1.0f;

    // a0 = sp: the 80 bytes below the test-position quad are the callee's output block.
    static thread_local const std::uintptr_t s_outResult =
        ::kernel::ps2mem::createPartition(sizeof(int32_t) * 20, 0x10);
    int32_t* const outResult = reinterpret_cast<int32_t*>(s_outResult);
    std::memset(outResult, 0, sizeof(int32_t) * 20);

    int32_t* hit = ClipCollisionFinderCallBack(
        reinterpret_cast<uint8_t*>(outResult), ::kernel::ps2mem::ps2ptr<const float>(posPtr), testPos,
        reinterpret_cast<int32_t*>(collDB),
        reinterpret_cast<void*>(reinterpret_cast<std::uintptr_t>(&::charrootdyn_slideExceptionJudgeCB)), 0);

    // 402654c0 daddu a1,sp,zero and 402654c8 daddu a0,s0,zero both run unconditionally (the
    // second is the delay slot of a non-likely branch), then 402654c4 beq v0,zero,402654d4 skips
    // the parenting when the finder returned null.
    if (hit != nullptr) {
        ParentLayoutObj(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(obj)),
                        reinterpret_cast<::manager::GeometryPointer*>(outResult));
    }
    charrootdyn_resetRootForXZFit(obj);
}
