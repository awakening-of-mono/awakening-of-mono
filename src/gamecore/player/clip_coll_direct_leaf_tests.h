#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>

#include "../../kernel/memory/ps2_memory.h"    // kernel::ps2mem::ps2lowp (low-RAM shadow)
#include "../../kernel/math/vu0_intrinsics.h"  // vu0::vec4f, load, vadd, vsub, vmul
#include "../../manager/collision/collision_db_header_struct.h"

namespace manager {
// 0x402AD450: out = mat4 sink (16 floats); mtx_out = scratch vec4 (segment-dir sink);
// pos_s2 = posPtr; pos_s3 = rayPtr. Returns ray length (<0 => degenerate -> miss).
int GetArbitraryDirectionInverseMatrix(uint8_t* out, uint8_t* mtx_out, uint8_t* pos_s2, uint8_t* pos_s3);  // 0x402AD450
inline uint8_t* getLayoutClassCollisionIndepSurfBoundary(::manager::LayoutClass* layoutObj, uint32_t layoutIdx,
                                                         uint32_t surfIdx);  // 0x402944A0
inline void _CalcCollisionMultiDepSurfBoundary(float* outBoundary, int32_t skeletonBase, int32_t boneArray,
                                               int32_t matrixArray, int32_t localPosArray, int32_t parentInfoArray,
                                               int32_t vertList);  // 0x4029F1E8
inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value);  // 0x402C1130
}

// KERNEL doubly-linked-list walk helpers (low .text; bound via extern "C").

namespace manager {
std::int32_t ClipCollisionDB(std::uint8_t* outResult, const float* pointA, const float* pointB,
                             std::int32_t* surfaceRef);  // 0x40296C58
}

extern "C" int32_t clipCollDirectTestLeafI32(int32_t* out, float* segA, float* segB, uint8_t* desc, int32_t nodeIdx,
                                             uint8_t* params);  // leaf A
extern "C" int32_t clipCollDirectTraverseBspI32(int32_t* out, float* segA, float* segB, uint8_t* desc, uint8_t* node,
                                                uint8_t* params);  // BSP A
extern "C" int32_t clipCollDirectTestLeafU16(int32_t* out, float* segA, float* segB, uint8_t* desc, int32_t nodeIdx,
                                             uint8_t* params);  // leaf B
extern "C" int32_t clipCollDirectTraverseBspU16(int32_t* out, float* segA, float* segB, uint8_t* desc, uint8_t* node,
                                                uint8_t* params);  // BSP B
extern "C" int32_t clipCollDirectTestLeafU8U24(int32_t* out, float* segA, float* segB, uint8_t* desc, int32_t nodeIdx,
                                               uint8_t* params);  // leaf C
extern "C" int32_t clipCollDirectTraverseBspU8U24(int32_t* out, float* segA, float* segB, uint8_t* desc, uint8_t* node,
                                                  uint8_t* params);  // BSP C

namespace gamecore {
namespace player_clipcolldirect_re {

typedef int32_t (*ccd_LeafPreFn)(void*, void*, void*);
typedef int32_t (*ccd_LeafRecFn)(void*, void*);

// UNRECOVERABLE: the POSITION of the float in a host parameter list.  Because the two pools
// are independent on PS2, `f(void*,void*,void*,void*,float)` and every interleaving of it
// compile to byte-identical PS2 code; the pools are NOT independent on x64, so the host must
// pick one and every call site must agree.  CHOICE, labelled as a choice: float LAST — the
// tie-breaker is that it leaves the four pointer slots in the order they already had, and it
// matches the already-derived `freshre_a_detail::fra_ObjPreFn`
// (manager/collision/clip_collision_direct_callback_one_obj.h) which is the same PS2 slot.
typedef int32_t (*ccd_FilterFn)(void*, void*);
typedef int32_t (*ccd_ObjPreFn)(void*, void*, void*, void*, float);

struct ccd_paramBlk {
    int32_t recHdrWord;        // PS2 +0x00  record header word (the object handle)
    const uint8_t* layoutCol;  // PS2 +0x04  layout-class collision tree
    float depth;               // PS2 +0x08  segment length (f20)
    const uint8_t* M1;         // PS2 +0x0C  segment-space matrix (triRow)
    const uint8_t* M2;         // PS2 +0x10  inverse-direction matrix
    float scale;               // PS2 +0x14  object scale (f22) / 1.0f margin
    int32_t config;            // PS2 +0x18  1 = forward then reverse, 2 = reverse only, else forward
    ccd_LeafPreFn preCb;       // PS2 +0x1C  leaf pre-filter callback
    ccd_LeafRecFn recCb;       // PS2 +0x20  leaf record callback
    void* cbArg;               // PS2 +0x24  user callback argument
};

// Exact port of clipCollDirectTestLeafI32 (RETAIL MANAGER 0x402B1838)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A4E38 -- CopyCollisionDBData inlined
// UPGRADED: mods -- clipCollDirectTestLeafI32 is hookable
extern "C" int32_t clipCollDirectTestLeafI32(int32_t* out, float* segA, float* segB, uint8_t* desc, int32_t nodeIdx,
                                             uint8_t* params) {
    AOM_MOD_HOOK(clipCollDirectTestLeafI32, out, segA, segB, desc, nodeIdx, params);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    const ccd_paramBlk* const pb = reinterpret_cast<const ccd_paramBlk*>(params);
    const uint8_t* const descTab =
        ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<const ::manager::CollisionDbTree*>(desc)->leaves));
    const uint8_t* const t1 = descTab + static_cast<size_t>(nodeIdx) * 8;                                // sll t0,t0,3
    const int32_t count = reinterpret_cast<const ::manager::CollisionDbWideLeaf*>(t1)->surfaceCount;     // lw v1,0(t1)
    const int32_t entryOff = reinterpret_cast<const ::manager::CollisionDbWideLeaf*>(t1)->firstSurface;  // lw v0,4(t1)
    const uint8_t* const surfArr =
        ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<const ::manager::CollisionDbTree*>(desc)->leafData)) +
        static_cast<size_t>(entryOff) * 4;  // <<2
    const int32_t cfg = pb->config;         // *(s0+0x18)
    if (count == 0)
        return 0;  // beq v1,zero (early return s6=0)
    vec4f clipA, clipB;
    {
        const uint8_t* const m = pb->M1;
        vec4f acc = vmulabc_x(load(m + 0), load(segA));    // ACC  = col0 * v.x
        acc = vmaddabc_y(acc, load(m + 16), load(segA));   // ACC += col1 * v.y
        acc = vmaddabc_z(acc, load(m + 32), load(segA));   // ACC += col2 * v.z
        clipA = vmaddbc_w(acc, load(m + 48), load(segA));  // out  = ACC + col3 * v.w
    }
    {
        const uint8_t* const m = pb->M1;
        vec4f acc = vmulabc_x(load(m + 0), load(segB));    // ACC  = col0 * v.x
        acc = vmaddabc_y(acc, load(m + 16), load(segB));   // ACC += col1 * v.y
        acc = vmaddabc_z(acc, load(m + 32), load(segB));   // ACC += col2 * v.z
        clipB = vmaddbc_w(acc, load(m + 48), load(segB));  // out  = ACC + col3 * v.w
    }
    if (count <= 0)
        return 0;  // blez v1 guard (post-transform)
    bool hitFlag = false;
    for (int32_t i = 0; i < count; ++i) {
        const int32_t surfIdx = *reinterpret_cast<const int32_t*>(surfArr + i * 4) /* lw, stride 4 */;
        uint8_t* bnd = reinterpret_cast<uint8_t*>(::manager::getLayoutClassCollisionIndepSurfBoundary(
            reinterpret_cast<::manager::LayoutClass*>(const_cast<uint8_t*>(pb->layoutCol)), 0u,
            static_cast<uint32_t>(surfIdx)));
        vec4f bq = load(bnd);
        bq.w = 1.0f;                                                      // s7: lq + swc1 1.0,+0xC
        const float radius = *reinterpret_cast<const float*>(bnd + 0xC);  // f3 = *(bnd+0xC)
        const float depth = pb->depth;                                    // f4 = *(s0+8)
        vec4f loc;                                                        // s8 = M2 * boundary
        {
            const uint8_t* const m = pb->M2;
            vec4f acc = vmulabc_x(load(m + 0), bq);   // ACC  = col0 * v.x
            acc = vmaddabc_y(acc, load(m + 16), bq);  // ACC += col1 * v.y
            acc = vmaddabc_z(acc, load(m + 32), bq);  // ACC += col2 * v.z
            loc = vmaddbc_w(acc, load(m + 48), bq);   // out  = ACC + col3 * v.w
        }
        // capped-cylinder broad-phase: (lx^2+ly^2 < r^2) && (-r < lz) && (lz < depth+r)
        if (!(loc.x * loc.x + loc.y * loc.y < radius * radius))
            continue;
        if (!(-radius < loc.z && loc.z < depth + radius))
            continue;
        // pre-filter *(s0+0x1C)(a0 = the boundary quad with w = 1.0, not loc; a1 = *(s0+0x10); a2 = *(s0+0x24))
        if (pb->preCb != nullptr && pb->preCb(&bq, const_cast<uint8_t*>(pb->M2), pb->cbArg) == 0)
            continue;
        // The record (leaf sp+0x40) lives in the ps2mem arena: recCb's consumers take it as a 32-bit address.
        static thread_local std::uintptr_t s_rec = ::kernel::ps2mem::createPartition(0x10, 0x40);
        int32_t* const rec = reinterpret_cast<int32_t*>(s_rec);
        std::memset(rec, 0, 0x10);
        rec[0] = pb->recHdrWord;
        rec[1] = surfIdx | static_cast<int32_t>(0x80000000u);
        if (pb->recCb != nullptr && pb->recCb(rec, pb->cbArg) == 0)
            continue;
        const float* cA = reinterpret_cast<const float*>(&clipA);
        const float* cB = reinterpret_cast<const float*>(&clipB);
        int64_t db;
        if (cfg == 2) {
            db = ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(out), cB, cA, rec);  // reverse only
        } else {
            db = ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(out), cA, cB, rec);
            if (cfg == 1 && db == 0)
                db = ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(out), cB, cA, rec);  // reverse retry
        }
        if (db == 0)
            continue;
        out[0] = rec[0];  // the two-word CopyCollisionDBData, inlined
        out[1] = rec[1];
        clipB = load(reinterpret_cast<const uint8_t*>(out) + 0x40);  // sq *(out+0x40) -> clipB
        hitFlag = true;
    }
    return hitFlag;
}

// Exact port of clipCollDirectTestLeafU16 (RETAIL MANAGER 0x402B23F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A5980 -- CopyCollisionDBData inlined
// UPGRADED: mods -- clipCollDirectTestLeafU16 is hookable
extern "C" int32_t clipCollDirectTestLeafU16(int32_t* out, float* segA, float* segB, uint8_t* desc, int32_t nodeIdx,
                                             uint8_t* params) {
    AOM_MOD_HOOK(clipCollDirectTestLeafU16, out, segA, segB, desc, nodeIdx, params);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    const ccd_paramBlk* const pb = reinterpret_cast<const ccd_paramBlk*>(params);
    const uint8_t* const descTab =
        ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<const ::manager::CollisionDbTree*>(desc)->leaves));
    const uint8_t* const t1 = descTab + static_cast<size_t>(nodeIdx) * 4;  // sll t0,t0,2
    const int32_t count =
        reinterpret_cast<const ::manager::CollisionDbPackedLeaf*>(t1)->surfaceCount16;  // lhu v1,0(t1)
    const int32_t entryOff =
        reinterpret_cast<const ::manager::CollisionDbPackedLeaf*>(t1)->firstSurface16;  // lhu v0,2(t1)
    const uint8_t* const surfArr =
        ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<const ::manager::CollisionDbTree*>(desc)->leafData)) +
        static_cast<size_t>(entryOff) * 2;  // <<1
    const int32_t cfg = pb->config;         // *(s0+0x18)
    if (count == 0)
        return 0;  // beq v1,zero (early return s6=0)
    vec4f clipA, clipB;
    {
        const uint8_t* const m = pb->M1;
        vec4f acc = vmulabc_x(load(m + 0), load(segA));    // ACC  = col0 * v.x
        acc = vmaddabc_y(acc, load(m + 16), load(segA));   // ACC += col1 * v.y
        acc = vmaddabc_z(acc, load(m + 32), load(segA));   // ACC += col2 * v.z
        clipA = vmaddbc_w(acc, load(m + 48), load(segA));  // out  = ACC + col3 * v.w
    }
    {
        const uint8_t* const m = pb->M1;
        vec4f acc = vmulabc_x(load(m + 0), load(segB));    // ACC  = col0 * v.x
        acc = vmaddabc_y(acc, load(m + 16), load(segB));   // ACC += col1 * v.y
        acc = vmaddabc_z(acc, load(m + 32), load(segB));   // ACC += col2 * v.z
        clipB = vmaddbc_w(acc, load(m + 48), load(segB));  // out  = ACC + col3 * v.w
    }
    if (count <= 0)
        return 0;  // blez v1 guard (post-transform)
    bool hitFlag = false;
    for (int32_t i = 0; i < count; ++i) {
        const int32_t surfIdx = *reinterpret_cast<const uint16_t*>(surfArr + i * 2) /* lhu, stride 2 */;
        uint8_t* bnd = reinterpret_cast<uint8_t*>(::manager::getLayoutClassCollisionIndepSurfBoundary(
            reinterpret_cast<::manager::LayoutClass*>(const_cast<uint8_t*>(pb->layoutCol)), 0u,
            static_cast<uint32_t>(surfIdx)));
        vec4f bq = load(bnd);
        bq.w = 1.0f;                                                      // s7: lq + swc1 1.0,+0xC
        const float radius = *reinterpret_cast<const float*>(bnd + 0xC);  // f3 = *(bnd+0xC)
        const float depth = pb->depth;                                    // f4 = *(s0+8)
        vec4f loc;                                                        // s8 = M2 * boundary
        {
            const uint8_t* const m = pb->M2;
            vec4f acc = vmulabc_x(load(m + 0), bq);   // ACC  = col0 * v.x
            acc = vmaddabc_y(acc, load(m + 16), bq);  // ACC += col1 * v.y
            acc = vmaddabc_z(acc, load(m + 32), bq);  // ACC += col2 * v.z
            loc = vmaddbc_w(acc, load(m + 48), bq);   // out  = ACC + col3 * v.w
        }
        // capped-cylinder broad-phase: (lx^2+ly^2 < r^2) && (-r < lz) && (lz < depth+r)
        if (!(loc.x * loc.x + loc.y * loc.y < radius * radius))
            continue;
        if (!(-radius < loc.z && loc.z < depth + radius))
            continue;
        // pre-filter *(s0+0x1C)(a0 = the boundary quad with w = 1.0, not loc; a1 = *(s0+0x10); a2 = *(s0+0x24))
        if (pb->preCb != nullptr && pb->preCb(&bq, const_cast<uint8_t*>(pb->M2), pb->cbArg) == 0)
            continue;
        // The record (leaf sp+0x40) lives in the ps2mem arena: recCb's consumers take it as a 32-bit address.
        static thread_local std::uintptr_t s_rec = ::kernel::ps2mem::createPartition(0x10, 0x40);
        int32_t* const rec = reinterpret_cast<int32_t*>(s_rec);
        std::memset(rec, 0, 0x10);
        rec[0] = pb->recHdrWord;
        rec[1] = surfIdx | static_cast<int32_t>(0x80000000u);
        if (pb->recCb != nullptr && pb->recCb(rec, pb->cbArg) == 0)
            continue;
        const float* cA = reinterpret_cast<const float*>(&clipA);
        const float* cB = reinterpret_cast<const float*>(&clipB);
        int64_t db;
        if (cfg == 2) {
            db = ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(out), cB, cA, rec);  // reverse only
        } else {
            db = ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(out), cA, cB, rec);
            if (cfg == 1 && db == 0)
                db = ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(out), cB, cA, rec);  // reverse retry
        }
        if (db == 0)
            continue;
        out[0] = rec[0];  // the two-word CopyCollisionDBData, inlined
        out[1] = rec[1];
        clipB = load(reinterpret_cast<const uint8_t*>(out) + 0x40);  // sq *(out+0x40) -> clipB
        hitFlag = true;
    }
    return hitFlag;
}

// Exact port of clipCollDirectTestLeafU8U24 (RETAIL MANAGER 0x402B3000)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A6500 -- CopyCollisionDBData inlined
// UPGRADED: mods -- clipCollDirectTestLeafU8U24 is hookable
extern "C" int32_t clipCollDirectTestLeafU8U24(int32_t* out, float* segA, float* segB, uint8_t* desc, int32_t nodeIdx,
                                               uint8_t* params) {
    AOM_MOD_HOOK(clipCollDirectTestLeafU8U24, out, segA, segB, desc, nodeIdx, params);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    const ccd_paramBlk* const pb = reinterpret_cast<const ccd_paramBlk*>(params);
    const uint8_t* const descTab =
        ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<const ::manager::CollisionDbTree*>(desc)->leaves));
    const uint8_t* const t1 = descTab + static_cast<size_t>(nodeIdx) * 4;  // sll t0,t0,2
    const int32_t word = static_cast<int32_t>(
        reinterpret_cast<const ::manager::CollisionDbPackedLeaf*>(t1)->packedSurfaces);  // lw v0,0(t1)
    const int32_t entryOff = static_cast<int32_t>(static_cast<uint32_t>(word) >> 8);     // srl v0,8
    const int32_t count = word & 0xff;                                                   // lbu v1,0(t1)
    const uint8_t* const surfArr =
        ps2ptr<uint8_t>(static_cast<uint32_t>(reinterpret_cast<const ::manager::CollisionDbTree*>(desc)->leafData)) +
        static_cast<size_t>(entryOff) * 2;  // <<1
    const int32_t cfg = pb->config;         // *(s0+0x18)
    if (count == 0)
        return 0;  // beq v1,zero (early return s6=0)
    vec4f clipA, clipB;
    {
        const uint8_t* const m = pb->M1;
        vec4f acc = vmulabc_x(load(m + 0), load(segA));    // ACC  = col0 * v.x
        acc = vmaddabc_y(acc, load(m + 16), load(segA));   // ACC += col1 * v.y
        acc = vmaddabc_z(acc, load(m + 32), load(segA));   // ACC += col2 * v.z
        clipA = vmaddbc_w(acc, load(m + 48), load(segA));  // out  = ACC + col3 * v.w
    }
    {
        const uint8_t* const m = pb->M1;
        vec4f acc = vmulabc_x(load(m + 0), load(segB));    // ACC  = col0 * v.x
        acc = vmaddabc_y(acc, load(m + 16), load(segB));   // ACC += col1 * v.y
        acc = vmaddabc_z(acc, load(m + 32), load(segB));   // ACC += col2 * v.z
        clipB = vmaddbc_w(acc, load(m + 48), load(segB));  // out  = ACC + col3 * v.w
    }
    if (count <= 0)
        return 0;  // blez v1 guard (post-transform)
    bool hitFlag = false;
    for (int32_t i = 0; i < count; ++i) {
        const int32_t surfIdx = *reinterpret_cast<const uint16_t*>(surfArr + i * 2) /* lhu, stride 2 */;
        uint8_t* bnd = reinterpret_cast<uint8_t*>(::manager::getLayoutClassCollisionIndepSurfBoundary(
            reinterpret_cast<::manager::LayoutClass*>(const_cast<uint8_t*>(pb->layoutCol)), 0u,
            static_cast<uint32_t>(surfIdx)));
        vec4f bq = load(bnd);
        bq.w = 1.0f;                                                      // s7: lq + swc1 1.0,+0xC
        const float radius = *reinterpret_cast<const float*>(bnd + 0xC);  // f3 = *(bnd+0xC)
        const float depth = pb->depth;                                    // f4 = *(s0+8)
        vec4f loc;                                                        // s8 = M2 * boundary
        {
            const uint8_t* const m = pb->M2;
            vec4f acc = vmulabc_x(load(m + 0), bq);   // ACC  = col0 * v.x
            acc = vmaddabc_y(acc, load(m + 16), bq);  // ACC += col1 * v.y
            acc = vmaddabc_z(acc, load(m + 32), bq);  // ACC += col2 * v.z
            loc = vmaddbc_w(acc, load(m + 48), bq);   // out  = ACC + col3 * v.w
        }
        // capped-cylinder broad-phase: (lx^2+ly^2 < r^2) && (-r < lz) && (lz < depth+r)
        if (!(loc.x * loc.x + loc.y * loc.y < radius * radius))
            continue;
        if (!(-radius < loc.z && loc.z < depth + radius))
            continue;
        // pre-filter *(s0+0x1C)(a0 = the boundary quad with w = 1.0, not loc; a1 = *(s0+0x10); a2 = *(s0+0x24))
        if (pb->preCb != nullptr && pb->preCb(&bq, const_cast<uint8_t*>(pb->M2), pb->cbArg) == 0)
            continue;
        // The record (leaf sp+0x40) lives in the ps2mem arena: recCb's consumers take it as a 32-bit address.
        static thread_local std::uintptr_t s_rec = ::kernel::ps2mem::createPartition(0x10, 0x40);
        int32_t* const rec = reinterpret_cast<int32_t*>(s_rec);
        std::memset(rec, 0, 0x10);
        rec[0] = pb->recHdrWord;
        rec[1] = surfIdx | static_cast<int32_t>(0x80000000u);
        if (pb->recCb != nullptr && pb->recCb(rec, pb->cbArg) == 0)
            continue;
        const float* cA = reinterpret_cast<const float*>(&clipA);
        const float* cB = reinterpret_cast<const float*>(&clipB);
        int64_t db;
        if (cfg == 2) {
            db = ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(out), cB, cA, rec);  // reverse only
        } else {
            db = ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(out), cA, cB, rec);
            if (cfg == 1 && db == 0)
                db = ::manager::ClipCollisionDB(reinterpret_cast<std::uint8_t*>(out), cB, cA, rec);  // reverse retry
        }
        if (db == 0)
            continue;
        out[0] = rec[0];  // the two-word CopyCollisionDBData, inlined
        out[1] = rec[1];
        clipB = load(reinterpret_cast<const uint8_t*>(out) + 0x40);  // sq *(out+0x40) -> clipB
        hitFlag = true;
    }
    return hitFlag;
}

}  // namespace player_clipcolldirect_re
}  // namespace gamecore
