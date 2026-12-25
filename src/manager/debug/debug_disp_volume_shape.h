#include "../geometry/layout_class_struct.h"
#include "../collision/judge_volume_info_struct.h"
inline void debugDrawConeSectionWire(uint8_t* colorRgba_a0, float endAngle, float f13, float f14);

inline void debugDrawEllipticalCylinderSectorWire(float* vec4FromT0, float* vec2FromA3);
inline void debugDrawEllipticalCylinderSectorWire(float* vec4_arg3, float* vec2_arg4);
}  // namespace manager
namespace gamecore {
inline void DebugDispBox(const void* matrix, std::int32_t kind);  // debug/debug_disp_object_status.h
}  // namespace gamecore
namespace manager {

// Exact port of DebugDispVolumeShapeColor (RETAIL MANAGER 0x4028DD98)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40285B10 -- no GetGlDebugSw gate
// UPGRADED: mods -- DebugDispVolumeShapeColor is hookable
inline void DebugDispVolumeShapeColor(uint8_t* obj, float* colorQuad) {
    AOM_MOD_HOOK(DebugDispVolumeShapeColor, obj, colorQuad);
    using namespace vu0;
    const ::manager::JudgeVolumeInfo* const vol = reinterpret_cast<const ::manager::JudgeVolumeInfo*>(obj);

    // Stack frame (128 bytes)
    alignas(16) uint8_t stackFrame[128];
    float* stack0 = reinterpret_cast<float*>(stackFrame);
    float* stack48 = reinterpret_cast<float*>(stackFrame + 48);
    float* stack64 = reinterpret_cast<float*>(stackFrame + 64);

    vec4f vf12 = vaddbc_xyz_w(VF00, VF00);
    vec4f vf11 = load(vol->quat);  // 400d5b48 lqc2 vf11,0(s1) — quaternion at obj+16

    // 400d5b4c/50/54: vmr32.w vf14/vf15/vf16,vf0 — ONLY lane .w is written (= vf0.x = 0).
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

    vec4f acc = vopmula(vf11, vf12);  // 400d5b58 4bcc5afe vopmula.xyz ACC,vf11,vf12
    vf11 = {acc.x, acc.y, acc.z, vf11.w};
    vec4f vf10 = vmadd_xyz(acc, vf11, vf12);
    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};

    acc = vopmula(vf11, vf10);  // 400d5b68 4bca5afe vopmula.xyz ACC,vf11,vf10
    vf15 = {acc.x + vf10.x * vf11.w, acc.y + vf10.y * vf11.w, acc.z + vf10.z * vf11.w, vf15.w};
    vf16 = {acc.x - vf10.x * vf11.w, acc.y - vf10.y * vf11.w, acc.z - vf10.z * vf11.w, vf16.w};

    acc = vopmula(vf13, vf12);  // 400d5b74 4bcc6afe vopmula.xyz ACC,vf13,vf12
    vec4f vf17 = vmadd_xyz(acc, vf13, vf12);

    acc = vopmula(vf15, vf12);  // 400d5b7c 4bcc7afe vopmula.xyz ACC,vf15,vf12
    vf15 = {acc.x, acc.y, acc.z, vf15.w};

    vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};

    // 400d5b88-400d5ba0: component shuffle (each vmove writes ONLY the named lanes)
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // Store 3x3 matrix rows
    store(stack0 + 0, vf14);
    store(stack0 + 4, vf15);
    store(stack0 + 8, vf16);

    // Load position from obj+0, clear W, store as 4th row
    vec4f vf4 = load(vol->pos);
    vf4.w = VF00.w;
    store(stack48, vf4);

    ::kernel::iosScaleMatrixV(*reinterpret_cast<::kernel::Mat4*>(stackFrame),
                              *reinterpret_cast<const ::kernel::Mat4*>(stackFrame), vol->scale);

    ::glLoadMatrixf(reinterpret_cast<const float*>(stackFrame));

    // Call glEnable(3) and glEnable(7)
    glEnable(3);
    glEnable(7);

    // Call glDisable(8)
    glDisable(8);

    // Load floats from obj+88 and obj+84 to stack+64
    float shapeParam1 = vol->shapeParams[1];
    float shapeParam0 = vol->shapeParams[0];
    *stack64 = shapeParam1;
    *(stack64 + 1) = shapeParam0;

    // Branch based on obj+80 (dispatch type)
    int32_t dispatchType = vol->type;

    switch (dispatchType) {
    case ::manager::kJudgeVolumeEllipticalCylinder:
        debugDrawEllipticalCylinderSectorWire(colorQuad, stack64);
        break;

    case ::manager::kJudgeVolumeEllipticalSphere: {
        float halfShapeParam0 = shapeParam0 * 0.5f;
        debugDrawConeSectionWire(reinterpret_cast<uint8_t*>(colorQuad), halfShapeParam0, 1.0f, shapeParam1);
        break;
    }

    case ::manager::kJudgeVolumeCube:
        ::gamecore::DebugDispBox(stackFrame, 0);  // 4028df04, the sect=0 import
        break;

    default:
        break;
    }
}

// Exact port of DebugDispVolumeShape (PREVIEW MANAGER 0x40289160)
// UPGRADED: mods -- DebugDispVolumeShape is hookable
inline void DebugDispVolumeShape(uint8_t* obj) {
    AOM_MOD_HOOK(DebugDispVolumeShape, obj);
    alignas(16) float colorQuad[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    DebugDispVolumeShapeColor(obj, colorQuad);
}

// Exact port of allocInitTransformMatrices (PREVIEW MANAGER 0x4026D5A0)
// Name invented: not in the binary
// UPGRADED: mods -- allocInitTransformMatrices is hookable
inline int32_t allocInitTransformMatrices(::kernel::Partition partition, uint8_t* layoutClass, const uint8_t* srcMatrix,
                                          uint8_t* scratchMat, int32_t count, uint32_t flags) {
    AOM_MOD_HOOK(allocInitTransformMatrices, partition, layoutClass, srcMatrix, scratchMat, count, flags);
    ::manager::LayoutClass* const layoutClassObj = reinterpret_cast<::manager::LayoutClass*>(layoutClass);
    using namespace vu0;

    const int32_t blockSize = count << 6;  // 0x400bd5bc `sll s2,s3,6`

    // --- size accumulation (movn chain 0x400bd5c8..0x400bd668). Seven mat4 blocks plus, for
    //     bit 0, a count*16 quaternion array (`sll v0,s3,4` at 0x400bd664).
    int32_t totalSize = 0;
    if ((flags & kLayoutNodeWorld) != 0)
        totalSize += blockSize;
    if ((flags & kLayoutNodeScaled) != 0)
        totalSize += blockSize;
    if ((flags & kLayoutNodeInverse) != 0)
        totalSize += blockSize;
    if ((flags & kLayoutNodePastInverse) != 0)
        totalSize += blockSize;
    if ((flags & kLayoutNodeSkin) != 0)
        totalSize += blockSize;
    if ((flags & kLayoutNodePastToCurrent) != 0)
        totalSize += blockSize;
    if ((flags & kLayoutNodeCurrentToPast) != 0)
        totalSize += blockSize;
    if ((flags & kLayoutNodeQuats) != 0)
        totalSize += (count << 4);

    // 0x400bd670 `jal iosMallocAlign` with a0 UNTOUCHED since entry, a1 = totalSize, a2 = 16.
    uint8_t* base = static_cast<uint8_t*>(::kernel::iosMallocAlign(partition, static_cast<size_t>(totalSize), 16));
    if (base == nullptr) {
        return 0;  // 0x400bd67c `beq v1,zero,0x400bd83c`
    }

    layoutClassObj->matrixFlags =  // 0x400bd680 `sb s0,444(s1)` -- BYTE
        static_cast<uint8_t>(flags);

    // --- slot assignment. ORDER MATTERS: each taken slot bumps the running pointer, so the
    //     sequence below is the binary's, not ascending by offset (0x160 comes after 0x168).
    uint8_t* ptr = base;
    const struct {
        uint32_t bit;
        uint32_t off;
    } kSlots[] = {
        {kLayoutNodeWorld, 0x158},          // 0x400bd68c
        {kLayoutNodeScaled, 0x15c},         // 0x400bd69c
        {kLayoutNodeInverse, 0x164},        // 0x400bd6b4
        {kLayoutNodePastInverse, 0x168},    // 0x400bd6d0
        {kLayoutNodeSkin, 0x160},           // 0x400bd6f0
        {kLayoutNodePastToCurrent, 0x16c},  // 0x400bd710
        {kLayoutNodeCurrentToPast, 0x170},  // 0x400bd730
    };
    // These fields are 4-BYTE PS2 pointers (`sw`).  An 8-byte host store spans the NEXT
    // slot, and the order above makes that fatal: 0x160 would zero 0x164, and the 0x154
    // store below would zero 0x158 -- the node-matrix array the copy loop then reads.
    for (const auto& slot : kSlots) {
        if ((flags & slot.bit) != 0) {
            *reinterpret_cast<uint32_t*>(layoutClass + slot.off) =
                static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ptr));
            ptr += blockSize;
        } else {
            *reinterpret_cast<uint32_t*>(layoutClass + slot.off) = 0u;
        }
    }
    // 0x400bd744 `xori v0,s4,0` + `movz v1,zero,v0`: the quaternion array takes whatever the
    // pointer has reached, or 0 when bit 0 is clear.
    layoutClassObj->nodeQuats.addr =
        ((flags & kLayoutNodeQuats) != 0) ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ptr)) : 0u;

    // 0x40274D38..0x40274DA8: the binary also writes srcMatrix's inverse to sp+0x00..0x3F; nothing reads it.

    if ((flags & kLayoutNodeQuats) != 0 && count > 0) {
        const vec4f identityQuaternion = {0.0f, 0.0f, 0.0f, 1.0f};
        for (int32_t i = 0; i < count; ++i) {
            // the binary re-loads lw a1,340(s1) every iteration
            uint8_t* quatArray =
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(layoutClassObj->nodeQuats.addr));
            store(quatArray + (i << 4), identityQuaternion);
        }
    }

    // --- copy srcMatrix into every node-matrix slot (0x400bd800..0x400bd834)
    if ((flags & kLayoutNodeWorld) != 0 && count > 0) {
        for (int32_t i = 0; i < count; ++i) {
            // the binary re-loads lw v0,344(s1) every iteration (bnel delay slot)
            uint8_t* nodeMatrices =
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(layoutClassObj->nodeMatrices2.addr));
            ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(nodeMatrices + (i << 6)),
                                    *reinterpret_cast<const ::kernel::Mat4*>(srcMatrix));
        }
    }
    return 1;  // 0x400bd838 `addiu v0,zero,1`
}

void iosRotMatrixAxis(float* outMat, const float* axis, std::int32_t selector, float angleRad);

// Exact port of matrixTransformAndRender4x4 (PREVIEW MANAGER 0x402BBBC8)
// Name invented: not in the binary
// UPGRADED: mods -- matrixTransformAndRender4x4 is hookable
inline void matrixTransformAndRender4x4(void* a0, const float* a1, const void* a2) {
    AOM_MOD_HOOK(matrixTransformAndRender4x4, a0, a1, a2);
    using namespace vu0;
    uint8_t* obj = (uint8_t*)a0;
    const ParticleShapeDraw* const shape = reinterpret_cast<const ParticleShapeDraw*>(a0);
    const uint8_t* matB = (const uint8_t*)a2;

    // ---- Phase 0: Build ROM matrix (sp+0..sp+63) from constant table 0x40319620 ----
    // Original uses MMI pextlw/pextuw pairs to load 64 bytes from ROM
    float stack_matrix[16];  // sp+0 = ROM matrix (matD)
    std::memcpy(stack_matrix,
                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::manager::volumeShapeClipMatrix)),
                64);

    // ---- Phase 0b: s4 buffer (sp+128..sp+191), initialized by memset(s4,0,64) ----
    // Original: memset fills sp+128 with zeros, then f0/f1 from a1 injected
    float s4_buf[16];  // sp+128
    std::memset(s4_buf, 0, 64);

    s4_buf[4] = a1[0];   // sp+0x90
    s4_buf[9] = a1[1];   // sp+0xa4
    s4_buf[12] = a1[0];  // sp+0xb0
    s4_buf[13] = a1[1];  // sp+0xb4

    // Copy s4 buffer to sp+64..sp+127 (original: 8×sd from sp+0x80..sp+0xb8 to sp+0x40)
    // This becomes the "pre-compute" rows rendered in the post-loop
    float matD_rows[16];  // sp+64
    std::memcpy(matD_rows, s4_buf, 64);

    float matA_rows[16];  // sp+192
    iosRotMatrixAxis(matA_rows, shape->orientDir, 1, shape->angle);

    vec4f matA_r0 = load(matA_rows + 0);
    vec4f matA_r1 = load(matA_rows + 4);
    vec4f matA_r2 = load(matA_rows + 8);
    vec4f matA_r3 = load(matA_rows + 12);

    // ---- Phase 2: Scale factor from a0[3] (offset 12) ----
    float scale_f = shape->size;  // s0[3]

    // Create scaled basis vectors via vmr32 chains
    // vf24 = e_x * f, vf25 = e_y * f, vf26 = e_z (unscaled)
    vec4f vf24 = {scale_f, 0.0f, 0.0f, 0.0f};
    vec4f vf25 = {0.0f, scale_f, 0.0f, 0.0f};
    vec4f vf26 = {0.0f, 0.0f, 1.0f, 0.0f};

    // ---- Phase 3: Extract rows of matA with scaling ----
    // Blocks 1-3: mat4_mul_vec4 with basis vectors = column extraction + scaling
    vf26 = mat4_mul_vec4(matA_r0, matA_r1, matA_r2, matA_r3, vf26);  // row2 (col z)
    vf25 = mat4_mul_vec4(matA_r0, matA_r1, matA_r2, matA_r3, vf25);  // row1 (col y) * f
    vf24 = mat4_mul_vec4(matA_r0, matA_r1, matA_r2, matA_r3, vf24);  // row0 (col x) * f

    // ---- Phase 4: Transform by matB (from a2 parameter) ----
    vec4f matB_r0 = load(matB + 0);
    vec4f matB_r1 = load(matB + 16);
    vec4f matB_r2 = load(matB + 32);
    vec4f matB_r3 = load(matB + 48);

    vf24 = mat4_mul_vec4(matB_r0, matB_r1, matB_r2, matB_r3, vf24);
    vf25 = mat4_mul_vec4(matB_r0, matB_r1, matB_r2, matB_r3, vf25);
    vf26 = mat4_mul_vec4(matB_r0, matB_r1, matB_r2, matB_r3, vf26);

    // ---- Phase 5: Load a0 row0 as translation basis, load ROM matrix (matD), combine ----
    // Only matC_r0 is used (as vf27), with w forced to 1 via vmove.w
    vec4f matC_r0 = load(obj + 0);
    matC_r0.w = 1.0f;

    vec4f matD_r0 = load(stack_matrix + 0);
    vec4f matD_r1 = load(stack_matrix + 4);
    vec4f matD_r2 = load(stack_matrix + 8);
    vec4f matD_r3 = load(stack_matrix + 12);

    // Blocks 7-10: For each row i of matD: output[i] = vf24*matD[i].x + vf25*matD[i].y + vf26*matD[i].z + matC_r0
    vec4f out_r0 = mat4_mul_vec4(vf24, vf25, vf26, matC_r0, {matD_r0.x, matD_r0.y, matD_r0.z, 1.0f});
    vec4f out_r1 = mat4_mul_vec4(vf24, vf25, vf26, matC_r0, {matD_r1.x, matD_r1.y, matD_r1.z, 1.0f});
    vec4f out_r2 = mat4_mul_vec4(vf24, vf25, vf26, matC_r0, {matD_r2.x, matD_r2.y, matD_r2.z, 1.0f});
    vec4f out_r3 = mat4_mul_vec4(vf24, vf25, vf26, matC_r0, {matD_r3.x, matD_r3.y, matD_r3.z, 1.0f});

    // ---- Phase 6: Store output 4x4 matrix ----
    float output_matrix[16];
    store(output_matrix + 0, out_r0);
    store(output_matrix + 4, out_r1);
    store(output_matrix + 8, out_r2);
    store(output_matrix + 12, out_r3);

    glBegin(5);
    ::glColor4fv(shape->color);

    for (int i = 0; i < 4; i++) {
        ::glTexCoord2fv(matD_rows + i * 4);
        ::glVertex4fv(output_matrix + i * 4);
    }

    ::glEnd();
}

}  // namespace manager
