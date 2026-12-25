// Exact port of UpdateLayoutClassParentSimpleGeometry (PREVIEW MANAGER 0x4026fc40):
// UPGRADED: mods -- UpdateLayoutClassParentSimpleGeometry is hookable
inline int32_t UpdateLayoutClassParentSimpleGeometry(::manager::LayoutClass* obj) {
    AOM_MOD_HOOK(UpdateLayoutClassParentSimpleGeometry, obj);
    using namespace vu0;

    // Early check: if obj+0x19c exists, clear its +0x8c flag
    if (obj->geoDynamics.addr != 0) {
        obj->geoDynamics->warped = 0;
    }

    // Check if obj+0x124 is zero → early exit
    uint32_t checkVal = static_cast<uint32_t>(obj->hasGeometryPointer);
    if (checkVal == 0) {
        return 0;
    }

    // Stack buffer for transformed data
    float stackBuf[8];  // 32 bytes (2 vec4s)

    // Call 0x002ac178 to fill stack buffer from obj+0xc0
    GetGeometryPointerQuatPos(stackBuf, &obj->geometryPointer);

    // Get output pointers
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint8_t* outPos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(obj->posPtr.addr));
    uint8_t* outQuat = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj->quatPtr.addr));

    // Copy transformed data to outputs
    vec4f stackVec1 = load(stackBuf + 4);  // stack+16
    store(outPos, stackVec1);

    vec4f stackVec0 = load(stackBuf);  // stack+0
    store(outQuat, stackVec0);

    // === VU0 Quaternion-to-Matrix + Transform ===

    // Load inputs
    vec4f vf8 = load(obj->parentLocalPos);
    vec4f vf18 = load(outPos);   // position (will be transformed)
    vec4f vf11 = load(outQuat);  // quaternion for matrix conversion

    // vf18.w = vf0.w = 1
    vf18 = vmove_w(vf18, VF00);

    vec4f vf14, vf15, vf16;
    quat_matrix_rows(vf11, vf14, vf15, vf16);  // 0x4026fca0..fcfc

    // Matrix-vector multiply: vf10 = [vf14 vf15 vf16 vf18] * vf8
    vec4f acc = vmulabc_x(vf14, vf8);
    acc = vmaddabc_y(acc, vf15, vf8);
    acc = vmaddabc_z(acc, vf16, vf8);
    const vec4f vf10 = vmaddbc_w(acc, vf18, vf8);

    // Store transformed position
    store(outPos, vf10);

    store(outQuat, quat_mul(load(obj->parentLocalQuat),
                            load(stackBuf)));  // 0x4026fd1c..fd48

    // === Post-processing ===
    // Call 0x002ac8c8(obj+0xc0)
    int32_t checkObjI = ::manager::GetGeometryPointerObject(&obj->geometryPointer);
    if (checkObjI == 0) {
        return 0;
    }

    // Get object info
    ::manager::LayoutClass* objInfoI =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(checkObjI)));
    if (objInfoI == 0) {
        return 0;
    }

    // Check flag at objInfo+0x19c
    if (objInfoI->geoDynamics.addr == 0) {  // 400bfc50 lw v0,412(s0)
        return 0;
    }

    // Check byte at flagStruct+0x8c
    bool shouldCopy = false;
    if (objInfoI->geoDynamics->warped != 0) {
        // Copy position from +0x134 to +0x138
        uint8_t* srcPos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(obj->posPtr.addr));
        uint8_t* dstPos = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(obj->prevPosPtr.addr));
        vec4f copyVec = load(srcPos);
        store(dstPos, copyVec);
        shouldCopy = true;
    }

    // Set flag if copy happened
    if (shouldCopy) {
        if (obj->geoDynamics.addr != 0) {
            obj->geoDynamics->warped = 1;
        }
        return 1;
    }

    return 0;
}

void collGetVertexPoints3Comp(void* out_a, void* out_b, const ::manager::LayoutClass* obj, uint32_t seg, uint32_t idx);
void collGetVertexPoints3Full(void* out_a, void* out_b, int32_t p1, int32_t p2, int32_t p3, int32_t p4, int32_t p5,
                              int32_t p6);

inline int32_t EntryModifiedManager(int32_t* mgr, int32_t value);
inline void GetCollisionDBSurfBoundary(float* out, const int32_t* collResult);
inline void collGetVertexPoints3Comp(void* out_a, void* out_b, const ::manager::LayoutClass* obj, uint32_t seg,
                                     uint32_t idx);
inline void collGetVertexPoints3Full(void* out_a, void* out_b, int32_t p1, int32_t p2, int32_t p3, int32_t p4,
                                     int32_t p5, int32_t p6);
// Exact port of testSegmentGeometryIntersection (RETAIL MANAGER 0x402A1A58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402972E0 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- testSegmentGeometryIntersection is hookable
inline uint64_t testSegmentGeometryIntersection(float margin, int32_t* outHit, int32_t* outPlane, const float* segStart,
                                                const float* segEnd, uint64_t surface) {
    AOM_MOD_HOOK(testSegmentGeometryIntersection, margin, outHit, outPlane, segStart, segEnd, surface);
    using namespace vu0;

    using ::kernel::ps2mem::ps2ptr;
    // dot3 is the x-lane vmul.xyz + vaddbc.x.y + vaddbc.x.z chain (vu0::dot3 rounds it the same way).
    const float EPS_D0_NEG = __builtin_bit_cast(float, 0xba03126du);    // -0.0004999999
    const float EPS_D0_POS = __builtin_bit_cast(float, 0x3a03126du);    // +0.0004999999
    const float EPS_BARY_NEG = __builtin_bit_cast(float, 0xb7a7c5acu);  // -2e-05
    const float EPS_BARY_POS = __builtin_bit_cast(float, 0x37a7c5acu);  // +2e-05

    // MANAGER 0x402C1130 returns v0 = the pre-increment count (0x40111148 daddu v0,t0,zero,
    // before the 0x40111154 store of count+1); the value is unused here.

    uint32_t* geoHandle = reinterpret_cast<uint32_t*>(&surface);
    uint32_t planeSlot = geoHandle[1] & ::manager::kCollisionSurfIndexMask;  // surf index    (v1 & 0x00ffffff)
    uint32_t groupIndex = (geoHandle[1] >> ::manager::kCollisionSurfGroupShift) &
                          ::manager::kCollisionSurfGroupMask;  // group index   ((v1>>24)&0x7f)
    ::manager::LayoutClass* hitLayout =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoHandle[0])));
    ::manager::LayoutClass* hitLayoutClass = reinterpret_cast<::manager::LayoutClass*>(hitLayout);

    int32_t modifiedMgr = 0;  // registrar handle passed to EntryModifiedManager
    int32_t planeAddr = 0;    // arena address of the cached surface plane {n.xyz, d}

    // out-pointer buffers the accessors fill with 3 resolved arena vertex pointers.
    // vtxPtr / vtxAlt / vtxPtr2 live in the low-4GB arena: collGetVertexPoints3Full takes its
    // outputs as 4-byte words.  vtxAlt is scratch (comp writes 3 ints, full 3 id-pairs).
    static thread_local const std::uintptr_t s_vtx = ::kernel::ps2mem::createPartition(0x40, 0x10);
    std::memset(reinterpret_cast<void*>(s_vtx), 0, 0x40);
    int32_t* const vtxPtr = reinterpret_cast<int32_t*>(s_vtx);
    int32_t* const vtxAlt = reinterpret_cast<int32_t*>(s_vtx + 0x10);

    bool planeCached;
    if (static_cast<int32_t>(geoHandle[1]) < 0) {
        // ---- compressed-geometry collision surface (0x400e7358) ----
        int32_t workGroup =
            ps2ptr<::manager::LayoutCollisionWork>(
                static_cast<uint32_t>(static_cast<int32_t>(hitLayout->collisionWork)))
                ->groups +
            static_cast<int32_t>(groupIndex) * static_cast<int32_t>(sizeof(::manager::CollisionWorkGroup));
        modifiedMgr = workGroup + static_cast<int32_t>(offsetof(::manager::CollisionWorkGroup, surfacePlanes));
        planeAddr = ps2ptr<::manager::ModifiedManager>(static_cast<uint32_t>(modifiedMgr))->elements +
                    static_cast<int32_t>(planeSlot) * 0x10;
        planeCached = ps2ptr<uint8_t>(static_cast<uint32_t>(
                          ps2ptr<::manager::ModifiedManager>(static_cast<uint32_t>(modifiedMgr))->modifiedFlags +
                          static_cast<int32_t>(planeSlot)))[0] != 0;
        if (!planeCached)
            collGetVertexPoints3Comp(vtxPtr, vtxAlt, hitLayout, groupIndex, planeSlot);
    } else {
        // ---- full (skeleton) collision geometry (0x400e7438) ----
        int32_t X = static_cast<int32_t>(hitLayout->collisionWork);
        ::manager::CollisionDbHeader* collDb =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
                static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                         static_cast<uint32_t>(static_cast<int32_t>(hitLayout->collisionData.addr)))
                                         ->header20.addr)));
        int32_t slotTable = static_cast<int32_t>(collDb->groups.get()[groupIndex].multiDepSurfaceSlots.addr);
        uint32_t vsi = static_cast<uint32_t>(
            *ps2ptr<std::int32_t>(static_cast<uint32_t>(static_cast<int32_t>(planeSlot) * 4 + slotTable)));
        modifiedMgr = X + static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepSurfacePlanes));
        planeAddr = ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(X))->multiDepSurfacePlanes.elements +
                    static_cast<int32_t>(vsi) * 0x10;
        planeCached =
            ps2ptr<uint8_t>(static_cast<uint32_t>(
                ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(X))->multiDepSurfacePlanes.modifiedFlags +
                static_cast<int32_t>(vsi)))[0] != 0;
        if (!planeCached)
            collGetVertexPoints3Full(
                vtxPtr, vtxAlt,
                X + static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
                ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(X))->groups,
                static_cast<int32_t>(hitLayout->nodeMatrices4.addr), static_cast<int32_t>(collDb->groups.addr),
                static_cast<int32_t>(collDb->vertexGroupLists.addr),
                static_cast<int32_t>(collDb->cornerSurfaces.addr) + static_cast<int32_t>(vsi) * 0x40);
        planeSlot = vsi;
    }

    // ---- face normal + plane (identical VU0 math for both surface kinds) ----
    if (!planeCached) {
        vec4f V0 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(vtxPtr[0])));
        vec4f V1 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(vtxPtr[1])));
        vec4f V2 = load(ps2ptr<uint8_t>(static_cast<uint32_t>(vtxPtr[2])));
        using ::vu0::ps2_fadd;
        using ::vu0::ps2_fsub;
        using ::vu0::ps2_fmul;
        // VU0-rounded lane by lane, as every other writer of this plane cache.
        const vec4f edgeA = {ps2_fsub(V0.x, V1.x), ps2_fsub(V0.y, V1.y), ps2_fsub(V0.z, V1.z), 0.0f};
        const vec4f edgeB = {ps2_fsub(V1.x, V2.x), ps2_fsub(V1.y, V2.y), ps2_fsub(V1.z, V2.z), 0.0f};
        // cross(edgeA, edgeB) via vopmula/vopmsub; w 0 (vsub.w self-zero).
        vec4f normal = {ps2_fsub(ps2_fmul(edgeA.y, edgeB.z), ps2_fmul(edgeB.y, edgeA.z)),
                        ps2_fsub(ps2_fmul(edgeA.z, edgeB.x), ps2_fmul(edgeB.z, edgeA.x)),
                        ps2_fsub(ps2_fmul(edgeA.x, edgeB.y), ps2_fmul(edgeB.x, edgeA.y)), 0.0f};
        float lenSq = ps2_fadd(ps2_fadd(ps2_fmul(normal.x, normal.x), ps2_fmul(normal.y, normal.y)),
                               ps2_fmul(normal.z, normal.z));
        float Q = vrsqrt(1.0f, lenSq);  // 1/sqrt(lenSq)
        normal.x = ps2_fmul(normal.x, Q);
        normal.y = ps2_fmul(normal.y, Q);
        normal.z = ps2_fmul(normal.z, Q);  // vmulq.xyz (w preserved = 0)
        // VU0-rounded (0x400e7414.. / 0x400e7528..), the same sum as the distance tests below.
        normal.w = ::vu0::ps2_fsub(
            0.0f, ::vu0::ps2_fadd(::vu0::ps2_fadd(::vu0::ps2_fmul(normal.x, V0.x), ::vu0::ps2_fmul(normal.y, V0.y)),
                                  ::vu0::ps2_fmul(normal.z, V0.z)));
        store(ps2ptr<uint8_t>(static_cast<uint32_t>(planeAddr)), normal);
        // EntryModifiedManager is int32_t(int32_t*, int32_t) at 0x402C1130. modifiedMgr holds a PS2
        // handle as a 32-bit value, so widening it to the pointer parameter is value-preserving
        // (the narrowing direction, host pointer -> int32_t, is the one that truncates).
        EntryModifiedManager(reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(modifiedMgr))),
                             planeSlot);
    }

    // ==== segment / plane intersection (LAB_40297550) ==========================
    vec4f plane = load(ps2ptr<uint8_t>(static_cast<uint32_t>(planeAddr)));  // {n.xyz, d}
    // Inline GetPointDistanceFromPlane (0x400e755c..0x400e7570), then sub.s; both units round.
    float distEnd = ps2_fadd(dot3(plane, load(segEnd)), plane.w);  // raw dist of segEnd
    float endSide = ::vu0::ps2_fsub(distEnd, margin);
    if (!(endSide < 0.0f)) {
        return 2;
    }
    float distStart = ps2_fadd(dot3(plane, load(segStart)), plane.w);  // raw dist of segStart
    float startSide = ::vu0::ps2_fsub(distStart, margin);

    vec4f intersection;
    if (startSide > 0.0f) {
        float d0 = ::vu0::ps2_fsub(endSide, startSide);  // 0x400e75cc sub.s
        bool nearParallel = (d0 < 0.0f) ? (d0 > EPS_D0_NEG) : (d0 < EPS_D0_POS);
        if (nearParallel) {
            return 2;
        }
        float t = ::vu0::ps2_div(endSide, d0);
        vec4f segS = load(segStart);
        vec4f segE = load(segEnd);
        intersection.x = segS.x * t + segE.x * (1.0f - t);
        intersection.y = segS.y * t + segE.y * (1.0f - t);
        intersection.z = segS.z * t + segE.z * (1.0f - t);
        intersection.w = segS.w;     // vmaddbc.xyz.w preserves segStart.w
    } else if (distStart >= 0.0f) {  // RAW distStart (not startSide)
        float m = -startSide;
        vec4f segS = load(segStart);
        intersection.x = segS.x + plane.x * m;
        intersection.y = segS.y + plane.y * m;
        intersection.z = segS.z + plane.z * m;
        intersection.w = segS.w;  // vadd.xyz preserves segStart.w
    } else if (distEnd > 0.0f) {  // RAW distEnd
        float m = -endSide;
        vec4f segE = load(segEnd);
        intersection.x = segE.x + plane.x * m;
        intersection.y = segE.y + plane.y * m;
        intersection.z = segE.z + plane.z * m;
        intersection.w = segE.w;
    } else {
        if (distEnd >= -margin) {
            return 0;
        }
        return 2;
    }

    // ==== surface bounding-sphere containment (0x400e76d0) =====================
    {
        alignas(16) float sp_bound[4] = {0, 0, 0, 0};
        // surfRef is a pointer to the 2-int {obj, packed} descriptor -> &surface.
        GetCollisionDBSurfBoundary(sp_bound, reinterpret_cast<const int32_t*>(geoHandle));
        float radius = sp_bound[3];  // fStack_b4
        vec4f bnd = load(sp_bound);
        const vec4f d = vsub(bnd, intersection);
        const float distSq = dot3(d, d);
        using ::vu0::ps2_fadd;
        using ::vu0::ps2_fmul;
        if (ps2_fadd(radius, margin) < distSq) {  // 0x400e7700 add.s
            float extra = ps2_fadd(margin, margin);
            if (radius >= 1.0f) {
                extra = ps2_fmul(extra, radius);
            }
            uint64_t r = 2;
            if (distSq <= ps2_fadd(ps2_fadd(radius, ps2_fmul(margin, margin)), extra)) {
                r = 0;
            }
            return r;
        }
    }

    // ==== barycentric containment inside the triangle (0x400e7760) =============
    groupIndex = (geoHandle[1] >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    const uint32_t surfIndex = geoHandle[1] & ::manager::kCollisionSurfIndexMask;
    hitLayoutClass = reinterpret_cast<::manager::LayoutClass*>(
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoHandle[0]))));
    hitLayout = hitLayoutClass;

    int32_t* const vtxPtr2 = reinterpret_cast<int32_t*>(s_vtx + 0x30);
    if (static_cast<int32_t>(geoHandle[1]) < 0) {
        collGetVertexPoints3Comp(vtxPtr2, nullptr, hitLayout, groupIndex, surfIndex);
    } else {
        ::manager::CollisionDbHeader* collDb =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(
                static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                                         static_cast<uint32_t>(static_cast<int32_t>(hitLayout->collisionData.addr)))
                                         ->header20.addr)));
        int32_t X = static_cast<int32_t>(hitLayout->collisionWork);
        int32_t slotTable = static_cast<int32_t>(collDb->groups.get()[groupIndex].multiDepSurfaceSlots.addr);
        uint32_t vsi = static_cast<uint32_t>(
            *ps2ptr<std::int32_t>(static_cast<uint32_t>(static_cast<int32_t>(surfIndex) * 4 + slotTable)));
        collGetVertexPoints3Full(
            vtxPtr2, nullptr, X + static_cast<int32_t>(offsetof(::manager::LayoutCollisionWork, multiDepVertexPoints)),
            ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(X))->groups,
            static_cast<int32_t>(hitLayout->nodeMatrices4.addr), static_cast<int32_t>(collDb->groups.addr),
            static_cast<int32_t>(collDb->vertexGroupLists.addr),
            static_cast<int32_t>(collDb->cornerSurfaces.addr) + static_cast<int32_t>(vsi) * 0x40);
    }

    vec4f V0b = load(ps2ptr<uint8_t>(static_cast<uint32_t>(vtxPtr2[0])));
    vec4f V1b = load(ps2ptr<uint8_t>(static_cast<uint32_t>(vtxPtr2[1])));
    vec4f V2b = load(ps2ptr<uint8_t>(static_cast<uint32_t>(vtxPtr2[2])));
    vec4f edge0 = vsub(V1b, V0b);  // V1 - V0
    vec4f edge1 = vsub(V2b, V0b);  // V2 - V0

    // toPoint = intersection - (V0 + plane.xyz * margin)
    vec4f pl = load(ps2ptr<uint8_t>(static_cast<uint32_t>(planeAddr)));
    vec4f toPoint;
    toPoint.x = intersection.x - (V0b.x + pl.x * margin);
    toPoint.y = intersection.y - (V0b.y + pl.y * margin);
    toPoint.z = intersection.z - (V0b.z + pl.z * margin);
    toPoint.w = intersection.w - V0b.w;  // vadd.xyz kept V0.w; final vsub.xyzw

    // faceN = cross(edge0, edge1); c1 = cross(faceN, edge1); c2 = cross(faceN, edge0).
    vec4f faceN = vopmsub(vopmula(edge0, edge1), edge1, edge0);
    vec4f c1 = vopmsub(vopmula(faceN, edge1), edge1, faceN);
    float baryU = ::vu0::ps2_div(dot3(c1, toPoint), dot3(c1, edge0));
    vec4f c2 = vopmsub(vopmula(faceN, edge0), edge0, faceN);
    float baryV = ::vu0::ps2_div(dot3(c2, toPoint), dot3(c2, edge1));

    bool hitResult = false;
    if ((EPS_BARY_NEG <= baryU) && (EPS_BARY_NEG <= baryV) &&
        (::vu0::ps2_fsub(::vu0::ps2_fadd(baryU, baryV), 1.0f) <= EPS_BARY_POS)) {
        int32_t* os = outHit;
        float* osf = reinterpret_cast<float*>(outHit);

        osf[2] = baryU;              // struct+0x08
        osf[3] = baryV;              // struct+0x0c
        osf[0x10] = intersection.x;  // struct+0x40 (intersection point)
        osf[0x11] = intersection.y;
        osf[0x12] = intersection.z;
        osf[0x13] = intersection.w;
        os[0] = static_cast<int32_t>(geoHandle[0]);  // raw handle word 0
        os[1] = static_cast<int32_t>(geoHandle[1]);  // raw handle word 1

        if (static_cast<int32_t>(geoHandle[1]) < 0) {
            hitLayoutClass = reinterpret_cast<::manager::LayoutClass*>(
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoHandle[0]))));
            hitLayout = hitLayoutClass;
            os[0xc] = 2;  // surface type (int, struct+0x30)

            float* resultVec = osf + 4;  // struct+0x10
            const ::kernel::Mat4* matBase = &hitLayout->nodeMatrices10.get()[static_cast<int32_t>(groupIndex)];

            vec4f pt = intersection;  // the point just stored at struct+0x40
            vec4f m0 = load(matBase->m[0]);
            vec4f m1 = load(matBase->m[1]);
            vec4f m2 = load(matBase->m[2]);
            vec4f m3 = load(matBase->m[3]);
            vec4f acc = vmulabc_x(m0, pt);      // m0*pt.x
            acc = vmaddabc_y(acc, m1, pt);      // + m1*pt.y
            acc = vmaddabc_z(acc, m2, pt);      // + m2*pt.z
            vec4f tr = vmaddbc_w(acc, m3, pt);  // + m3*pt.w  (mat4 * point, broadcast)
            store(resultVec, tr);

            vec4f scale = load(hitLayout->invScale);
            vec4f trS = load(resultVec);
            trS.x *= scale.x;
            trS.y *= scale.y;
            trS.z *= scale.z;  // vmul.xyz
            store(resultVec, trS);
        } else {
            os[0xc] = 3;  // surface type (int, struct+0x30)
        }

        // out point = plane {n, d}; then w -= threshold.
        store(outPlane, load(ps2ptr<uint8_t>(static_cast<uint32_t>(planeAddr))));
        float* opf = reinterpret_cast<float*>(outPlane);
        opf[3] = ::vu0::ps2_fsub(opf[3], margin);  // 0x400e7a38 sub.s

        hitResult = true;
    }

    return hitResult;
}

}  // namespace manager

#include "../character/character_obj.h"
#include "layout_class_struct.h"
#include "../collision/collision_db_header_struct.h"
// === end transitional wrapper ===
