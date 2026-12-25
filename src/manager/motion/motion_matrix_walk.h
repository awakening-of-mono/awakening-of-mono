#include "../../kernel/math/ios_math_constants.h"
#include "../../debug/debug_hooks_backend.h"
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
// Body fragment included by collision_and_character_includes.h inside its namespace+prelude; not standalone.

// Exact port of GetCollisionDBPositionWithNodeLocalPos (PREVIEW MANAGER 0x402A0190):
// UPGRADED: mods -- GetCollisionDBPositionWithNodeLocalPos is hookable
//   Transforms local position to world position using node matrix from collision result.
//   VU0: matrix×vector transform (mat4 at layoutClass+0x15c[nodeIdx*64] × localPos).
inline void GetCollisionDBPositionWithNodeLocalPos(float* outPos, const int32_t* collResult, const float* localPos) {
    AOM_MOD_HOOK(GetCollisionDBPositionWithNodeLocalPos, outPos, collResult, localPos);
    using namespace vu0;
    // Get layout class from collision result
    ::manager::LayoutClass* layoutClass =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(collResult[0])));
    // Extract node index from collision result byte 7 (lower 7 bits)
    const uint8_t* resultBytes = reinterpret_cast<const uint8_t*>(collResult);
    uint8_t nodeIndex = resultBytes[7] & ::manager::kCollisionSurfGroupMask;
    // Get node matrix array base at layoutClass+0x15c (348)
    int32_t matrixArrayPtr = static_cast<int32_t>(layoutClass->nodeMatrices4.addr);
    // Matrix stride = 64 bytes per node
    const float* nodeMatrix =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(matrixArrayPtr + nodeIndex * 64));

    // VU0 matrix×vector: outPos = nodeMatrix × localPos
    vec4f vf8 = load(localPos);
    vec4f vf14 = load(nodeMatrix);
    vec4f vf15 = load(nodeMatrix + 4);
    vec4f vf16 = load(nodeMatrix + 8);
    vec4f vf17 = load(nodeMatrix + 12);

    vec4f result;
    result.x = vf14.x * vf8.x + vf15.x * vf8.y + vf16.x * vf8.z + vf17.x * vf8.w;
    result.y = vf14.y * vf8.x + vf15.y * vf8.y + vf16.y * vf8.z + vf17.y * vf8.w;
    result.z = vf14.z * vf8.x + vf15.z * vf8.y + vf16.z * vf8.z + vf17.z * vf8.w;
    result.w = vf14.w * vf8.x + vf15.w * vf8.y + vf16.w * vf8.z + vf17.w * vf8.w;
    store(outPos, result);
}

// ==========================================
// Batch 4: Geometry, Layout, Motion, Collision accessors
// ==========================================

// Exact port of CopyGeometryPointer (RETAIL MANAGER 0x402B9958)
// UPGRADED: mods -- CopyGeometryPointer is hookable
inline void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src) {
    AOM_MOD_HOOK(CopyGeometryPointer, dst, src);
    std::memcpy(dst, src, 64);
}

// GetGeometryPointerSurfaceAttribute (0x402AC9F8).
void GetGeometryPointerSurfaceAttribute(uint64_t* out, const ::manager::GeometryPointer* geo);

// Exact port of GetMotionVersion (PREVIEW MANAGER 0x40234D90)
// UPGRADED: mods -- GetMotionVersion is hookable
inline int32_t GetMotionVersion(uint32_t* refAddr) {
    AOM_MOD_HOOK(GetMotionVersion, refAddr);
    // *(0x40032f94) — reloc sym2356 'DldSysUndefSymbol'; 40084dcc/e14/e94 are `lw`, so the
    // comparand is the VALUE at that cell, not its address (codebase-canonical sentinel).
    extern int32_t DldSysUndefSymbol;

    const int32_t animObjDef = static_cast<int32_t>(::kernel::xff_import::resolveImport("_AnimObjDef"));
    const int32_t blendMotionDef = static_cast<int32_t>(::kernel::xff_import::resolveImport("_BlendMotionDef"));

    while (true) {
        const uint32_t refA = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(refAddr));
        const uint32_t packedRef = static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(refA));  // 40084da0
        const uint32_t offset = packedRef & ::kernel::ps2mem::kBackRefOffsetMask;                    // 40084da4-ac

        // 40084db0-dd8 (and again at 40084df0-e18 / 40084e74-ea0): the packed-ref resolve
        // DEREFERENCES *(refAddr - offset), then clamps null / the DldSysUndefSymbol value.
        auto resolveContainer = [&]() -> int32_t {
            const int32_t p = (offset != 0) ? *::kernel::ps2mem::ps2ptr<int32_t>(refA - offset) : 0;
            return (p == 0 || p == DldSysUndefSymbol) ? 0 : p;
        };

        const int32_t cont = resolveContainer();  // a2
        const int32_t sectKind = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(cont))->type.addr);  // 40084ddc
        if (sectKind == animObjDef) {
            // ---- 40084de8-e38: re-resolve, then index the resource table ----
            int32_t objDefAddr = 0;
            const int32_t o = resolveContainer();
            if (o != 0) {
                const uint32_t index = (packedRef >> ::kernel::ps2mem::kBackRefIndexShift) &
                                       ::kernel::ps2mem::kBackRefIndexMask;  // 40084e1c/24
                const ::kernel::SheetHeader* const sheet =
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(o));
                const int32_t objInfo = static_cast<int32_t>(sheet->type.addr);  // 40084e20
                const int32_t basePtr = static_cast<int32_t>(sheet->dataAdrs);   // 40084e28
                const int32_t stride =
                    static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<uint32_t>(objInfo))
                                             ->recordSize);                   // 40084e2c
                objDefAddr = basePtr + static_cast<int32_t>(index) * stride;  // 40084e30/38
            }
            // ---- 40084e44-64: entry = *(s0+0xC); on the zero edge the BNEL's delay slot
            // is nullified, the recovery point runs with a1 = *(s0), and *(s0+0xC) is
            // RE-READ before the two further derefs. ----
            AnimObjDef* const objDef = ::kernel::ps2mem::ps2ptr<AnimObjDef>(static_cast<uint32_t>(objDefAddr));
            int32_t entry = static_cast<int32_t>(objDef->moduleObj);
            if (entry == 0) {
                ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                                  static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                                              objDef->name);
                entry = static_cast<int32_t>(objDef->moduleObj);  // 40084e60
            }
            const int32_t verPtr = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<AnimObjModule>(static_cast<uint32_t>(entry))->resource);  // 40084e4c/64
            return *::kernel::ps2mem::ps2ptr<int16_t>(static_cast<uint32_t>(verPtr));              // 40084e6c lh
        }

        // ---- 40084e70-eb4: not the leaf class -> re-resolve and test _BlendMotionDef ----
        const int32_t cont2 = resolveContainer();
        const int32_t sectKind2 = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(cont2))->type.addr);  // 40084ea8
        if (sectKind2 != blendMotionDef)
            return -1;  // 40084eb4 addiu v0,zero,-1

        // 40084eb8/ec4: advance (1-arg ABI — a0 still holds the current chain ptr).
        refAddr =
            reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(getBlendLastMotion(refAddr))));
    }
}

inline void GetMotionMatrixWalk(int32_t nodeIdx, int32_t outMatrices, int32_t skeleton, int32_t localQuats,
                                uint8_t* scale);
inline void GetMotionMatrixWalkWithQuat(int32_t nodeIdx, int32_t outMatrices, int32_t outQuats, int32_t skeleton,
                                        int32_t localQuats, uint8_t* scale);

// Exact port of GetMotionMatrixWalk (RETAIL MANAGER 0x4023DA68)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40239A60 -- normalizes the local quat in place
// UPGRADED: mods -- GetMotionMatrixWalk is hookable
inline void GetMotionMatrixWalk(int32_t nodeIdx, int32_t outMatrices, int32_t skeleton, int32_t localQuats,
                                uint8_t* scale) {
    AOM_MOD_HOOK(GetMotionMatrixWalk, nodeIdx, outMatrices, skeleton, localQuats, scale);
    const float* localQuat =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(localQuats + nodeIdx * 16));
    const ::manager::SkeletonNode* const node = &::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(skeleton))->nodes)[nodeIdx];
    const int32_t rightChild = node->nextSibling;
    kernel::iosPushCurrentMatrix();
    const int32_t leftChild = node->firstChild;
    kernel::MultiCurrentQuaternion(localQuat);

    namespace lane = ::vu0::detail_vu0;
    const ::vu0::vec4f vf0 = ::vu0::VF00;
    {
        const ::vu0::vec4f raw = ::vu0::load(localQuat);
        ::vu0::vec4f sq = ::vu0::vmul(raw, raw);
        sq.x = lane::vuAdd(sq.x, sq.y);
        sq.x = lane::vuAdd(sq.x, sq.z);
        sq.x = lane::vuAdd(sq.x, sq.w);
        ::vu0::store(const_cast<float*>(localQuat), ::vu0::vmulq(raw, ::vu0::vrsqrt(vf0.w, sq.x)));
    }
    const ::vu0::vec4f vf12 = ::vu0::vaddbc_xyz_w(vf0, vf0);
    ::vu0::vec4f vf11 = ::vu0::load(localQuat);
    ::vu0::vec4f acc = ::vu0::vopmula(vf11, vf12);
    vf11 = ::vu0::vmove_xyz(vf11, ::vu0::vmadd_xyz(acc, vf0, vf0));
    const ::vu0::vec4f vf10 = ::vu0::vmadd_xyz(acc, vf11, vf12);
    const ::vu0::vec4f vf13 = {lane::vuMul(vf11.x, vf10.x), lane::vuMul(vf11.y, vf10.y), lane::vuMul(vf11.z, vf10.z),
                               0.0f};
    acc = ::vu0::vopmula(vf11, vf10);
    ::vu0::vec4f vf15 = ::vu0::vmaddbc_xyz_w(acc, vf10, vf11);
    ::vu0::vec4f vf16 = ::vu0::vmsubbc_xyz_w(acc, vf10, vf11);
    acc = ::vu0::vopmula(vf13, vf12);
    ::vu0::vec4f vf17 = ::vu0::vmadd_xyz(acc, vf13, vf12);
    acc = ::vu0::vopmula(vf15, vf12);
    vf15 = ::vu0::vmove_xyz(vf15, ::vu0::vmadd_xyz(acc, vf0, vf0));
    ::vu0::vec4f vf14 = {lane::vuSub(vf12.x, vf17.x), lane::vuSub(vf12.y, vf17.y), lane::vuSub(vf12.z, vf17.z), 0.0f};
    vf17 = ::vu0::vmove_yz(vf17, vf14);
    vf14 = ::vu0::vmove_y(vf14, vf16);
    vf16 = ::vu0::vmove_y(vf16, vf15);
    vf15 = ::vu0::vmove_y(vf15, vf17);
    vf14 = ::vu0::vmove_z(vf14, vf15);
    vf15 = ::vu0::vmove_z(vf15, vf16);
    vf16 = ::vu0::vmove_z(vf16, vf17);
    kernel::Mat4 rot;
    ::vu0::store(&rot.m[0][0], vf14);
    ::vu0::store(&rot.m[1][0], vf15);
    ::vu0::store(&rot.m[2][0], vf16);
    ::vu0::store(&rot.m[3][0], vf0);

    kernel::Mat4 trans{};
    {
        const ::vu0::vec4f vf5 = ::vu0::load(node->localOffset);
        const ::vu0::vec4f vf6 = ::vu0::load(scale);
        trans.m[0][0] = lane::vuMul(vf5.x, vf6.x);
        trans.m[0][1] = lane::vuMul(vf5.y, vf6.y);
        trans.m[0][2] = lane::vuMul(vf5.z, vf6.z);
        trans.m[0][3] = 1.0f;
    }
    kernel::iosTransCurrentMatrix(trans);
    kernel::iosMulCurrentMatrixR(rot);
    kernel::iosGetCurrentMatrix(
        *::kernel::ps2mem::ps2ptr<kernel::Mat4>(static_cast<std::uint32_t>(outMatrices + nodeIdx * 64)));

    if (leftChild != -1) {
        GetMotionMatrixWalk(leftChild, outMatrices, skeleton, localQuats, scale);
    }
    kernel::iosPopCurrentMatrix();
    if (rightChild != -1) {
        GetMotionMatrixWalk(rightChild, outMatrices, skeleton, localQuats, scale);
    }
}

// Exact port of GetMotionMatrixWalkWithQuat (RETAIL MANAGER 0x4023D860)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40239878 -- normalizes the local quat in place
// UPGRADED: mods -- GetMotionMatrixWalkWithQuat is hookable
inline void GetMotionMatrixWalkWithQuat(int32_t nodeIdx, int32_t outMatrices, int32_t outQuats, int32_t skeleton,
                                        int32_t localQuats, uint8_t* scale) {
    AOM_MOD_HOOK(GetMotionMatrixWalkWithQuat, nodeIdx, outMatrices, outQuats, skeleton, localQuats, scale);
    const float* localQuat =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(localQuats + nodeIdx * 16));
    const ::manager::SkeletonNode* const node = &::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(skeleton))->nodes)[nodeIdx];
    const int32_t rightChild = node->nextSibling;
    kernel::PushQuaternion();
    kernel::iosPushCurrentMatrix();
    const int32_t leftChild = node->firstChild;
    kernel::MultiCurrentQuaternion(localQuat);

    namespace lane = ::vu0::detail_vu0;
    const ::vu0::vec4f vf0 = ::vu0::VF00;
    {
        const ::vu0::vec4f raw = ::vu0::load(localQuat);
        ::vu0::vec4f sq = ::vu0::vmul(raw, raw);
        sq.x = lane::vuAdd(sq.x, sq.y);
        sq.x = lane::vuAdd(sq.x, sq.z);
        sq.x = lane::vuAdd(sq.x, sq.w);
        ::vu0::store(const_cast<float*>(localQuat), ::vu0::vmulq(raw, ::vu0::vrsqrt(vf0.w, sq.x)));
    }
    const ::vu0::vec4f vf12 = ::vu0::vaddbc_xyz_w(vf0, vf0);
    ::vu0::vec4f vf11 = ::vu0::load(localQuat);
    ::vu0::vec4f acc = ::vu0::vopmula(vf11, vf12);
    vf11 = ::vu0::vmove_xyz(vf11, ::vu0::vmadd_xyz(acc, vf0, vf0));
    const ::vu0::vec4f vf10 = ::vu0::vmadd_xyz(acc, vf11, vf12);
    const ::vu0::vec4f vf13 = {lane::vuMul(vf11.x, vf10.x), lane::vuMul(vf11.y, vf10.y), lane::vuMul(vf11.z, vf10.z),
                               0.0f};
    acc = ::vu0::vopmula(vf11, vf10);
    ::vu0::vec4f vf15 = ::vu0::vmaddbc_xyz_w(acc, vf10, vf11);
    ::vu0::vec4f vf16 = ::vu0::vmsubbc_xyz_w(acc, vf10, vf11);
    acc = ::vu0::vopmula(vf13, vf12);
    ::vu0::vec4f vf17 = ::vu0::vmadd_xyz(acc, vf13, vf12);
    acc = ::vu0::vopmula(vf15, vf12);
    vf15 = ::vu0::vmove_xyz(vf15, ::vu0::vmadd_xyz(acc, vf0, vf0));
    ::vu0::vec4f vf14 = {lane::vuSub(vf12.x, vf17.x), lane::vuSub(vf12.y, vf17.y), lane::vuSub(vf12.z, vf17.z), 0.0f};
    vf17 = ::vu0::vmove_yz(vf17, vf14);
    vf14 = ::vu0::vmove_y(vf14, vf16);
    vf16 = ::vu0::vmove_y(vf16, vf15);
    vf15 = ::vu0::vmove_y(vf15, vf17);
    vf14 = ::vu0::vmove_z(vf14, vf15);
    vf15 = ::vu0::vmove_z(vf15, vf16);
    vf16 = ::vu0::vmove_z(vf16, vf17);
    kernel::Mat4 rot;
    ::vu0::store(&rot.m[0][0], vf14);
    ::vu0::store(&rot.m[1][0], vf15);
    ::vu0::store(&rot.m[2][0], vf16);
    ::vu0::store(&rot.m[3][0], vf0);

    kernel::Mat4 trans{};
    {
        const ::vu0::vec4f vf5 = ::vu0::load(node->localOffset);
        const ::vu0::vec4f vf6 = ::vu0::load(scale);
        trans.m[0][0] = lane::vuMul(vf5.x, vf6.x);
        trans.m[0][1] = lane::vuMul(vf5.y, vf6.y);
        trans.m[0][2] = lane::vuMul(vf5.z, vf6.z);
        trans.m[0][3] = 1.0f;
    }
    kernel::iosTransCurrentMatrix(trans);
    kernel::iosMulCurrentMatrixR(rot);
    kernel::iosGetCurrentMatrix(
        *::kernel::ps2mem::ps2ptr<kernel::Mat4>(static_cast<std::uint32_t>(outMatrices + nodeIdx * 64)));
    {
        const ::vu0::vec4f cur = ::vu0::load(kernel::GetCurrentQuaternion());
        ::vu0::vec4f sq = ::vu0::vmul(cur, cur);
        sq.x = lane::vuAdd(sq.x, sq.y);
        sq.x = lane::vuAdd(sq.x, sq.z);
        sq.x = lane::vuAdd(sq.x, sq.w);
        const float q = ::vu0::vrsqrt(vf0.w, sq.x);
        ::vu0::store(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(outQuats + nodeIdx * 16)),
                     ::vu0::vmulq(cur, q));
    }

    if (leftChild != -1) {
        GetMotionMatrixWalkWithQuat(leftChild, outMatrices, outQuats, skeleton, localQuats, scale);
    }
    kernel::iosPopCurrentMatrix();
    kernel::PopQuaternion();
    if (rightChild != -1) {
        GetMotionMatrixWalkWithQuat(rightChild, outMatrices, outQuats, skeleton, localQuats, scale);
    }
}

// Exact port of GetParentCharColAttr (RETAIL MANAGER 0x402473D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242F88 -- character class offsets
// UPGRADED: mods -- GetParentCharColAttr is hookable
inline int32_t GetParentCharColAttr(uint64_t* out, int32_t obj) {
    AOM_MOD_HOOK(GetParentCharColAttr, out, obj);
    ::manager::LayoutClass* layoutClass = GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (layoutClass == 0 || layoutClass->hasGeometryPointer == 0) {
        *out = 0;
        return 0;
    }
    char type = static_cast<char>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type);
    ::manager::CharacterClass* const charClassObj =
        (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(obj))
                   ->scriptCharacter20.character70
            : nullptr;
    if (charClassObj == nullptr) {
        *out = 0;
        return 0;
    }
    *out = charClassObj->parentColAttr;
    return 1;
}
// Exact port of GetVirtualVerticalPlane (PREVIEW MANAGER 0x402ADD00)
// UPGRADED: mods -- GetVirtualVerticalPlane is hookable
inline int32_t GetVirtualVerticalPlane(float* out, const float* dir1, const float* dir2, const float* planePt,
                                       int32_t useAlt) {
    AOM_MOD_HOOK(GetVirtualVerticalPlane, out, dir1, dir2, planePt, useAlt);
    using namespace vu0;
    const float EPS = 0.00099999993f;  // 0x3A83126E

    float spN[4], spT[4], spS[4];

    // ---- 400fdd04-18: normal = cross(dir1, dir2); vsub.w -> w = w-w = 0 ----
    vec4f vf5 = load(dir1);         // 400fdd04 lqc2 vf5,0(a1)
    vec4f vf6 = load(dir2);         // 400fdd08 lqc2 vf6,0(a2)
    vec4f vf7 = vopmula(vf5, vf6);  // 400fdd0c vopmula.xyz ACC,vf5,vf6
    vf7 = vopmsub(vf7, vf6, vf5);   // 400fdd10 vopmsub.xyz vf7,vf6,vf5
    vf7.w = 0.0f;                   // 400fdd14 vsub.w vf7,vf7,vf7
    store(spN, vf7);                // 400fdd18 sqc2 vf7,0(sp)

    vf7 = load(spN);
    {
        vec4f sq = vmul(vf7, vf7);
        float dotN = (sq.x + sq.y) + sq.z;
        if (dotN < EPS)
            return 1;
    }

    vf5 = load(spN);  // 400fdd4c
    {
        vec4f sq = vmul(vf5, vf5);                       // 400fdd50 vmul.xyz vf7,vf5,vf5
        float wDot = (sq.x + sq.y) + sq.z;               // 400fdd54-5c (W lane)
        float q = vrsqrt(1.0f, wDot);                    // 400fdd60 vrsqrt Q,vf0w,vf7w
        vf5 = {vf5.x * q, vf5.y * q, vf5.z * q, vf5.w};  // 400fdd68 vmulq.xyz
    }
    store(spN, vf5);  // 400fdd6c sqc2 vf5,0(sp)

    const ::vu0::vec4f yUnitVector = ::vu0::load(::YUnitVector);
    vf5 = load(spN);                       // 400fdd7c
    vf7 = vopmula(vf5, yUnitVector);       // 400fdd84
    vf7 = vopmsub(vf7, yUnitVector, vf5);  // 400fdd88
    vf7.w = 0.0f;                          // 400fdd8c vsub.w
    store(spT, vf7);                       // 400fdd90 sqc2 vf7,0(v1)

    // ---- 400fdd94-bc: t0==0 -> fallback branch; else |tangent|^2 < 1e-3 -> fallback ----
    bool useFallback = (useAlt == 0);  // 400fdd94 beq t0,zero,0x400fddc0
    if (!useFallback) {
        vf7 = load(spT);                       // 400fdd9c
        vec4f tsq = vmul(vf7, vf7);            // 400fdda0 vmul.xyz
        float tdot = (tsq.x + tsq.y) + tsq.z;  // 400fdda4/a8 vaddbc.x.y / .x.z
        // 400fddb4/b8 c.olt.s f0,f1 ; bc1f 0x400fdde0 (plain BC1F, delay = nop)
        if (tdot < EPS)
            useFallback = true;
    }
    if (useFallback) {
        vf5 = load(spN);   // 400fddc0 lqc2 vf5,0(sp)   normal
        vf6 = load(dir1);  // 400fddc4 lqc2 vf6,0(a1)   dir1
    } else {
        vf5 = load(spT);  // 400fdde0 lqc2 vf5,0(v1)   tangent
        vf6 = load(spN);  // 400fdde4 lqc2 vf6,0(sp)   normal
    }
    vf7 = vopmula(vf5, vf6);       // 400fddc8 / 400fdde8
    vf7 = vopmsub(vf7, vf6, vf5);  // 400fddcc / 400fddec
    vf7.w = 0.0f;                  // 400fddd0 / 400fddf0 vsub.w
    store(out, vf7);               // 400fddd4 / 400fddf4 sqc2 vf7,0(a0)

    // ---- 400fddf8-e18: normalize out (same W-lane dot + vrsqrt + vmulq.xyz shape) ----
    vf5 = load(out);
    {
        vec4f sq = vmul(vf5, vf5);
        float oDot = (sq.x + sq.y) + sq.z;
        float q = vrsqrt(1.0f, oDot);
        vf5 = {vf5.x * q, vf5.y * q, vf5.z * q, vf5.w};
    }
    store(out, vf5);  // 400fde18

    {
        vec4f vf4 = load(spN);  // 400fde1c
        vf5 = load(planePt);    // 400fde20 lqc2 vf5,0(a3)
        // VU0-rounded, the sum GetPointDistanceFromPlane (0x402AE0A0) forms.
        float planeDot = ps2_fadd(ps2_fadd(ps2_fmul(vf4.x, vf5.x), ps2_fmul(vf4.y, vf5.y)), ps2_fmul(vf4.z, vf5.z));
        vf4.w = ps2_fsub(0.0f, planeDot);
        store(spN, vf4);  // 400fde38 sqc2 vf4,0(sp)
    }

    const float sx = spN[0], sy = spN[1], sz = spN[2], sw = spN[3];
    const float v2x = dir2[0], v2y = dir2[1], v2z = dir2[2], v2w = dir2[3];
    const float v1x = dir1[0], v1y = dir1[1], v1z = dir1[2], v1w = dir1[3];
    const float A1 = v2y * sz - sy * v2z;  // 400fde5c/54 mul, 400fde78 sub  -> f13
    const float A2 = v2x * sz - sx * v2z;  // 400fde60/68 mul, 400fde88 sub  -> f2
    const float A3 = v2x * sy - sx * v2y;  // 400fde70/80 mul, 400fdea4 sub  -> f14
    const float A4 = v2x * sw - sx * v2w;  // 400fdea8/94 mul, 400fdec0 sub  -> f4
    const float A5 = v2w * sz - sw * v2z;  // 400fdeb4/9c mul, 400fdec4 sub  -> f1
    const float A6 = v2w * sy - sw * v2y;  // 400fdeb8/b0 mul, 400fdec8 sub  -> f3
    // 400fdeac/bc mul, 400fdecc sub, 400fded0 mul, 400fdee8 add -> f5
    const float denom = (v1x * A1 - v1y * A2) + v1z * A3;
    const float inv = ::vu0::ps2_div(1.0f, denom);  // 400fdf00 div.s f9,f9,f5 with f9 = 1.0f
    // 400fdeec/d4 mul, 400fdf0c sub, 400fdf10 mul, 400fdf1c sub, 400fdf28 mul, 400fdf34 swc1
    spS[0] = ((v1y * A5 - v1w * A1) - v1z * A6) * inv;
    // 400fdee4/e0 mul, 400fdf04 sub, 400fdef0 mul, 400fdf14 sub, 400fdf20 mul, 400fdf2c swc1
    spS[1] = ((v1w * A2 - v1x * A5) - v1z * A4) * inv;
    // 400fdedc/d8 mul, 400fdf08 add, 400fdef4 mul, 400fdf18 sub, 400fdf24 mul, 400fdf30 swc1
    spS[2] = ((v1y * A4 + v1x * A6) - v1w * A3) * inv;
    spS[3] = 1.0f;  // 400fde90 mtc1 / 400fdea0 swc1 f9,44(sp)

    // ---- 400fdf38-54: out.w = -dot(out.xyz, spS.xyz).  Same vsubbc.xyzw.w/vsubbc.w.x
    //   pair as 400fde30/34 -> vf6.w = 0, so the constant is 0, NOT -1. ----
    {
        vec4f vf4 = load(out);  // 400fdf38
        vf5 = load(spS);        // 400fdf3c lqc2 vf5,0(v0)
        float finalDot = ps2_fadd(ps2_fadd(ps2_fmul(vf4.x, vf5.x), ps2_fmul(vf4.y, vf5.y)),
                                  ps2_fmul(vf4.z, vf5.z));  // 400fdf40..48 vmul.xyz / vaddbc.x.y / .x.z
        vf4.w = ps2_fsub(0.0f, finalDot);                   // 400fdf4c/50
        store(out, vf4);                                    // 400fdf54 sqc2 vf4,0(a0)
    }

    const float planeNy = spN[1];  // 400fdf58 lwc1 f1,4(sp)
    if (planeNy < 0.0f) {          // 400fdf60 c.olt.s f1,f0(0.0f)
        if (!(-0.01f < planeNy))
            return 0;  // 400fdf78 c.olt.s f0(-0.01f),f1 ; bc1t
    } else {
        if (!(planeNy < 0.01f))
            return 0;  // 400fdf9c c.olt.s f1,f0(+0.01f) ; bc1f
    }

    // ---- 400fdfa8-c0: both source directions must point up-or-level.  f1 is REUSED
    //   as 0.0f at 400fdfa8; f15/f16 still hold dir1[1]/dir2[1] loaded at 400fde64/3c. ----
    if (!(0.0f <= dir1[1]))
        return 0;  // 400fdfac c.ole.s f1,f15 ; bc1f
    if (!(0.0f <= dir2[1]))
        return 0;  // 400fdfb8 c.ole.s f1,f16 ; bc1f (delay = nop,
                   //   v0 already 0 from 400fdfa4)
    {
        vf5 = load(dir1);                  // 400fdfc4
        vf6 = load(dir2);                  // 400fdfc8
        vec4f m = vmul(vf5, vf6);          // 400fdfd0 vmul.xyz vf6,vf5,vf6
        float dirDot = (m.x + m.y) + m.z;  // 400fdfd4-dc, read from lane X
        return (dirDot <= 0.0f) ? 1 : 0;   // 400fdfe8 c.ole.s f0,f1(0.0f)
    }
}

extern "C" int32_t decodeAnimKeyframeQuat(float* out, int32_t param2, void* param3, int32_t frame);

// Exact port of GetMotionRootDirInfoIntFrame (PREVIEW MANAGER 0x40239630):
// UPGRADED: mods -- GetMotionRootDirInfoIntFrame is hookable
//   Checks motion version >= 4 and rootDirInfo pointer at +0x24.
//   If valid: calls decodeAnimKeyframeQuat(out, motionHeader[0x20], dirPtr, frame).
inline int32_t GetMotionRootDirInfoIntFrame(float* out, const int16_t* motionHeader, int32_t frame) {
    AOM_MOD_HOOK(GetMotionRootDirInfoIntFrame, out, motionHeader, frame);
    if (*motionHeader < 4)
        return 0;
    const AnimObjResource* const res = reinterpret_cast<const AnimObjResource*>(motionHeader);
    int32_t dirPtr = static_cast<int32_t>(res->rootDirData);
    if (dirPtr == 0)
        return 0;
    int32_t param2 = res->rootDirFormat;
    decodeAnimKeyframeQuat(out, param2, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(dirPtr)), frame);
    return 1;
}

// Exact port of GetPlaneSlopeDegree (RETAIL MANAGER 0x402BB668)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402AE3C8 -- one multiply by 0x42652EE0 (180/pi) instead of *180 then /pi
// UPGRADED: mods -- GetPlaneSlopeDegree is hookable
inline float GetPlaneSlopeDegree(const float* plane) {
    AOM_MOD_HOOK(GetPlaneSlopeDegree, plane);
    if (1.0f <= plane[1])
        return 0.0f;
    if (plane[1] <= -1.0f)
        return 180.0f;
    return ::kernel::iosGetACosfExact(plane[1]) * __builtin_bit_cast(float, 0x42652EE0u);  // 402bb6bc
}
// Forward declarations for the "WithInverseMatrix" variants
inline float GetRateInOutEllipticalSphereVolumeWithInverseMatrix(const float* invMatrix, const float* point,
                                                                 const float* innerRadii, const float* outerRadii);
inline float GetRateInOutCubeVolumeWithInverseMatrix(const float* invMatrix, const float* point,
                                                     const float* innerRadii, const float* outerRadii);

// collWorkSizeCalc (0x4029B1E0): the body lives in collision/collision_work_size.h.

// Exact port of InitCollisionWork (RETAIL MANAGER 0x402A77C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4029B540 -- (partition, class, owner, garbage): root partition unless garbage
// UPGRADED: mods -- InitCollisionWork is hookable
inline int32_t InitCollisionWork(int32_t partition, int32_t params, int32_t owner, int32_t garbage) {
    AOM_MOD_HOOK(InitCollisionWork, partition, params, owner, garbage);
    int32_t totalSize = collWorkSizeCalc(params);

    void* mem = garbage != 0 ? ::kernel::iosMallocInGarbagePtn(static_cast<size_t>(totalSize), 16)
                             : ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition),
                                                        static_cast<size_t>(totalSize), 16);
    if (!mem) {
        ::kernel::vschedSetNextFrameForceGarbage();
        return 0;
    }
    int32_t workBuf = static_cast<int32_t>(reinterpret_cast<uintptr_t>(mem));
    ::manager::LayoutCollisionWork* const work =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(workBuf));
    const ::manager::CollisionDbHeader* const hdr =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<uint32_t>(params));

    work->owner = owner;

    InitTwoWayLink(work->twoWayLinkHeader10, nullptr);

    // RelocateCollisionWork: lay out internal arrays within buffer
    RelocateCollisionWork(workBuf, params);

    // Initialize per-group arrays (setup flag arrays)
    int32_t groupCount = hdr->groupCount;
    const ::manager::CollisionDbGroup* const paramArrayBase = hdr->groups.get();
    for (int32_t i = 0; i < groupCount; i++) {
        const ::manager::CollisionDbGroup* const entry = &paramArrayBase[i];
        int32_t vertCount = entry->vertexCount;
        int32_t surfCount = entry->surfaceCount;
        ::manager::CollisionWorkGroup* const group =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionWorkGroup>(static_cast<uint32_t>(work->groups)) + i;
        InitModifiedManager(reinterpret_cast<uint32_t*>(&group->vertexPoints), vertCount);
        InitModifiedManager(reinterpret_cast<uint32_t*>(&group->vertexNormals), vertCount);
        InitModifiedManager(reinterpret_cast<uint32_t*>(&group->surfacePlanes), surfCount);
        InitModifiedManager(reinterpret_cast<uint32_t*>(&group->surfaceBoundaries), surfCount);
    }

    // Initialize shared arrays
    int32_t sharedA = hdr->multiDepVertexCount;
    int32_t sharedB = hdr->multiDepSurfaceCount;
    InitModifiedManager(reinterpret_cast<uint32_t*>(&work->multiDepVertexPoints), sharedA);
    InitModifiedManager(reinterpret_cast<uint32_t*>(&work->multiDepVertexNormals), sharedA);
    InitModifiedManager(reinterpret_cast<uint32_t*>(&work->multiDepSurfacePlanes), sharedB);
    InitModifiedManager(reinterpret_cast<uint32_t*>(&work->multiDepSurfaceBoundaries), sharedB);
    work->collisionDepth = static_cast<int32_t>(0x80000000u);
    // 4029B6C8..DC: lq/sq of the KERNEL import named ZeroVector into workBuf+0x00.
    std::memcpy(work->moveBoundSphere, ::ZeroVector, 16);

    int32_t sizeSpecCount = hdr->groupCount;
    for (int32_t i = 0; i < sizeSpecCount; i++) {
        ::manager::CollisionWorkGroup* const group =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionWorkGroup>(static_cast<uint32_t>(work->groups)) + i;
        FlushModifiedManager(reinterpret_cast<int32_t*>(&group->vertexPoints));
        FlushModifiedManager(reinterpret_cast<int32_t*>(&group->surfacePlanes));
        FlushModifiedManager(reinterpret_cast<int32_t*>(&group->surfaceBoundaries));
        FlushModifiedManager(reinterpret_cast<int32_t*>(&group->vertexNormals));
    }

    if (sharedA != 0) {
        FlushModifiedManager(reinterpret_cast<int32_t*>(&work->multiDepVertexPoints));
        FlushModifiedManager(reinterpret_cast<int32_t*>(&work->multiDepVertexNormals));
    }
    if (sharedB != 0) {
        FlushModifiedManager(reinterpret_cast<int32_t*>(&work->multiDepSurfacePlanes));
        FlushModifiedManager(reinterpret_cast<int32_t*>(&work->multiDepSurfaceBoundaries));
    }

    work->moveBoundSphereValid = 0;

    if (garbage != 0) {
        ::kernel::iosMallocSetExecGarbageCallback(
            static_cast<uint32_t>(workBuf),
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::collisionWorkGarbageMove),
            static_cast<uint32_t>(owner));
    }

    return workBuf;
}

inline int modelGetDlLayer(int modelPtr, int surfacePtr, int isTransparent);

// Exact port of modelSetMatrixTransTag (RETAIL MANAGER 0x4021E3A8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021CE60 -- identical stores; retail only swaps the order of the two zero words
// UPGRADED: mods -- modelSetMatrixTransTag is hookable
inline void modelSetMatrixTransTag(int32_t matBlockId, uint64_t* packet, intptr_t nodeCount, intptr_t hasCharClass) {
    AOM_MOD_HOOK(modelSetMatrixTransTag, matBlockId, packet, nodeCount, hasCharClass);
    intptr_t firstQwords = nodeCount;
    if (firstQwords > 0x3f)
        firstQwords = 0x3f;
    int chunksLeft = static_cast<int>(nodeCount) >> 6;
    int chunkQwords = static_cast<int>(firstQwords);
    int qwordsLeft = static_cast<int>(nodeCount) - chunkQwords;
    uint32_t unpackCode = (hasCharClass == 0) ? 0x6c008000u : 0x6c000000u;
    *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(packet) + 0xc) = (chunkQwords << 0x12) | unpackCode;
    packet[0] = (static_cast<uint64_t>(chunksLeft + 1) + static_cast<uint64_t>(nodeCount) * 4) | 0x60000000u;
    *reinterpret_cast<uint32_t*>(packet + 1) = 0x1000101u;
    packet = packet + (static_cast<size_t>(chunkQwords) * 8 + 2);
    if (static_cast<int64_t>(chunksLeft + 1) > 1) {
        uint32_t vuAddr = 0xfc;
        do {
            chunkQwords = qwordsLeft;
            if (qwordsLeft > 0x3f)
                chunkQwords = 0x3f;
            uint32_t unpackWord = vuAddr | (chunkQwords << 0x12);
            vuAddr = vuAddr + 0xfc;
            qwordsLeft = qwordsLeft - chunkQwords;
            if (hasCharClass == 0) {
                *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(packet) + 0xc) =
                    (chunkQwords << 0x12) | 0x6c008000u;
            } else {
                *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(packet) + 0xc) = unpackWord | 0x6c000000u;
            }
            *reinterpret_cast<uint32_t*>(packet + 1) = 0;
            *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(packet) + 4) = 0;
            *reinterpret_cast<uint32_t*>(packet) = 0;
            chunksLeft = chunksLeft - 1;
            packet = packet + (static_cast<size_t>(chunkQwords) * 8 + 2);
        } while (chunksLeft != 0);
    }
    *reinterpret_cast<uint32_t*>(packet + 1) = 0;
    *reinterpret_cast<uint32_t*>(packet) = 0;
    *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(packet) + 4) = 0x14000006u;
    *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(packet) + 0xc) = 0;
}
