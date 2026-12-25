#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstring>
#include "../character/character_class_struct.h"

namespace manager {
void GetGeometryPointerQuatPos(float* out, ::manager::GeometryPointer* geo);
}

// Exact port of motrootdyn_startcharnodeparent (RETAIL MANAGER 0x40265518)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40260008 -- character class offsets
// UPGRADED: mods -- motrootdyn_startcharnodeparent is hookable
inline void motrootdyn_startcharnodeparent(int32_t obj, uint8_t* a1Raw) {
    AOM_MOD_HOOK(motrootdyn_startcharnodeparent, obj, a1Raw);
    ::manager::CharacterClass* const a1 =
        reinterpret_cast<::manager::CharacterClass*>(a1Raw);  // a0 overwritten at 0x4026001C
    using namespace vu0;

    alignas(16) float sp0[16];
    alignas(16) float quatPos[8];

    // 40260024: call GetGeometryPointerQuatPos to get quat+pos from a1+192
    ::manager::GetGeometryPointerQuatPos(quatPos, &a1->layout.geometryPointer);

    // Load quaternion from sp+64 (result of GetGeometryPointerQuatPos)
    vec4f q = load(quatPos);

    // Convert quaternion to 3x3 rotation matrix (standard formula)
    // q = {x, y, z, w} in SotC convention (scalar last)
    float x = q.x, y = q.y, z = q.z, w = q.w;
    float x2 = x * x, y2 = y * y, z2 = z * z;
    float xy = x * y, xz = x * z, yz = y * z;
    float wx = w * x, wy = w * y, wz = w * z;

    vec4f row0 = {1.0f - 2.0f * (y2 + z2), 2.0f * (xy - wz), 2.0f * (xz + wy), 0.0f};
    vec4f row1 = {2.0f * (xy + wz), 1.0f - 2.0f * (x2 + z2), 2.0f * (yz - wx), 0.0f};
    vec4f row2 = {2.0f * (xz - wy), 2.0f * (yz + wx), 1.0f - 2.0f * (x2 + y2), 0.0f};

    vec4f pos = load(&quatPos[4]);             // sp+80 bytes = the position quad
    vec4f row3 = {pos.x, pos.y, pos.z, 1.0f};  // 400b00a0-a8

    // 40260094-402600A8: store matrix to sp
    store(sp0, row0);
    store(&sp0[4], row1);
    store(&sp0[8], row2);
    store(&sp0[12], row3);

    float m[16];
    memcpy(m, sp0, 64);
    vec4f col0 = {m[0], m[4], m[8], 0.0f};
    vec4f col1 = {m[1], m[5], m[9], 0.0f};
    vec4f col2 = {m[2], m[6], m[10], 0.0f};

    vec4f negPos = {-row3.x, -row3.y, -row3.z, 0.0f};            // 400b00b0-b8
    vec4f col3 = mat4_mul_vec4(col0, col1, col2, VF00, negPos);  // 400b00f8-0104
    col3.w = 1.0f;                                               // 400b0108 / 400b010c

    // Store transposed matrix back
    store(sp0, col0);
    store(&sp0[4], col1);
    store(&sp0[8], col2);
    store(&sp0[12], col3);

    // 40260120: load pointer at a1+308
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint8_t* ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(a1->layout.posPtr.addr));

    // 40260128: load point from ptr
    vec4f vf8 = load(ptr);

    // 4026012C-40260138: load transposed matrix
    vec4f r0 = load(sp0);
    vec4f r1 = load(&sp0[4]);
    vec4f r2 = load(&sp0[8]);
    vec4f r3 = load(&sp0[12]);

    // 4026013C-40260148: matrix * vector
    vec4f result = mat4_mul_vec4(r0, r1, r2, r3, vf8);

    store(a1->motionInterpRootOfs, result);
}
