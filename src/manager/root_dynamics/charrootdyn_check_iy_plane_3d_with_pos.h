#include "../character/character_class_struct.h"
int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                     int32_t* collDB, void* filterCB, int32_t filterParam);

// Exact port of charrootdyn_checkIYPlane3DWithPos (RETAIL MANAGER 0x40262AF0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025D338 -- character class offsets
// UPGRADED: mods -- charrootdyn_checkIYPlane3DWithPos is hookable
// UNRECOVERABLE: where f12/f13 sit among the three pointers. PS2 EABI draws GPR and FP argument
// registers from independent pools, and no call site survives in either build to fix the order.
// CHOICE: after the pointers. Tie-breaker: charrootdyn_checkIYplane4D, the sibling with the same
// two floats, spells them there.
inline int charrootdyn_checkIYPlane3DWithPos(uint8_t* out, ::manager::CharacterClass* param_a1, uint8_t* pos_in,
                                             float offsetZ, float offsetX) {
    AOM_MOD_HOOK(charrootdyn_checkIYPlane3DWithPos, out, param_a1, pos_in, offsetZ, offsetX);
    using namespace vu0;

    alignas(16) float rayParams[4] = {};
    alignas(16) float rayEnd[4] = {};
    alignas(16) float probeOfs[4] = {};
    alignas(16) float rotMat[16] = {};

    const vec4f q = load(::kernel::ps2mem::ps2ptr<uint8_t>(param_a1->layout.quatPtr.addr));
    const float x = q.x, y = q.y, z = q.z, w = q.w;
    const float x2 = x * x, y2 = y * y, z2 = z * z;
    const float xy = x * y, xz = x * z, yz = y * z;
    const float wx = w * x, wy = w * y, wz = w * z;
    const vec4f row0 = {1.0f - 2.0f * (y2 + z2), 2.0f * (xy - wz), 2.0f * (xz + wy), 0.0f};
    const vec4f row1 = {2.0f * (xy + wz), 1.0f - 2.0f * (x2 + z2), 2.0f * (yz - wx), 0.0f};
    const vec4f row2 = {2.0f * (xz - wy), 2.0f * (yz + wx), 1.0f - 2.0f * (x2 + y2), 0.0f};
    vec4f row3 = load(pos_in);
    row3.w = VF00.w;
    store(rotMat, row0);
    store(&rotMat[4], row1);
    store(&rotMat[8], row2);
    store(&rotMat[12], row3);

    float* const glob = iyPlaneScratch();
    glob[0] = offsetX;
    glob[2] = offsetZ;

    vec4f vf10 = mat4_mul_vec4(load(rotMat), load(&rotMat[4]), load(&rotMat[8]), load(&rotMat[12]), load(glob));
    store(probeOfs, vf10);

    vec4f vf5 = load(pos_in);
    vec4f vf6 = load(probeOfs);
    vf5.x += vf6.x;
    vf5.y += vf6.y;
    vf5.z += vf6.z;
    store(rayParams, vf5);

    vec4f down = load(::ZeroPoint);
    down.y = -param_a1->collisionRadius;
    vf10 = mat4_mul_vec4(load(rotMat), load(&rotMat[4]), load(&rotMat[8]), load(&rotMat[12]), down);
    store(rayEnd, vf10);

    vf5 = load(rayEnd);
    vf6 = load(probeOfs);
    vf5.x += vf6.x;
    vf5.y += vf6.y;
    vf5.z += vf6.z;
    store(rayEnd, vf5);

    int32_t* result = ClipCollisionFinderCallBack(out, rayParams, reinterpret_cast<const int32_t*>(rayEnd),
                                                  &param_a1->collisionFinderCount,
                                                  reinterpret_cast<void*>(&::collisionSurfTypeExclude30CB), 0);
    return static_cast<int>(reinterpret_cast<uintptr_t>(result));
}
