#include "../character/character_class_struct.h"
inline std::int32_t ParentLayoutObj(std::int32_t childObj, ::manager::GeometryPointer* parentGeoPtr);
inline std::int32_t UnlinkSecureParentInfo(std::int32_t info);

inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
inline void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);
// Exact port of charrootdyn_parentHColGp (RETAIL MANAGER 0x4025E848)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40259218 -- class offsets; the landing record is unlinked through
// UPGRADED: mods -- charrootdyn_parentHColGp is hookable
// UnlinkSecureParentInfo
// The address comments in this body are the PREVIEW image's; the retail body is the same instruction for instruction
// up to the final unlink.
inline void charrootdyn_parentHColGp(std::int32_t obj) {
    AOM_MOD_HOOK(charrootdyn_parentHColGp, obj);
    using namespace vu0;

    // 400a9230/34: GetCharacterClass(a0); the delay slot saves the ARGUMENT into s0.
    std::uint8_t* const cc = reinterpret_cast<std::uint8_t*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);

    if (ccObj->hColFindInfo.linked == 0)
        return;

    (void)::manager::ParentLayoutObj(obj, &ccObj->hColFindInfo.geometryPointer);

    // 400a9258/5c jal GetGeometryPointerSurfacePlane(cc+0xC0); v0 stays live until 400a92dc.
    const float* const plane = GetGeometryPointerSurfacePlane(&ccObj->layout.geometryPointer);

    float* const quatCell = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(ccObj->layout.quatPtr.addr));

    alignas(16) float yBasis[4];    // sp+0x00
    alignas(16) float zBasis[4];    // sp+0x10
    alignas(16) float diffQuat[4];  // sp+0x20
    alignas(16) float posQuad[4];   // sp+0x30
    alignas(16) float gpPos[4];     // sp+0x40
    alignas(16) float fwd[16];      // sp+0x50 (rows 0..2, then the GP position as row 3)
    alignas(16) float inv[16];      // sp+0x90

    // ---- 400a9264-400a9298: Y basis row of R(quatCell) -> sp+0x00 ----------------------
    {
        vec4f vf4 = load(quatCell);  // 400a9264 lqc2 vf4,0(s0)
        vec4f vf5 = vmul(vf4, vf4);  // 400a9268 4be4216a vmul.xyzw
        vec4f vf6 = vmr32(vf4);      // 400a926c 4be6233d vmr32.xyzw
        vec4f vf7 = vmul(vf6, vf4);  // 400a9270 4be431ea vmul.xyzw
        vf6.z = VF00.z + vf7.y;      // 400a9274 4a470181 vaddbc.z.y
        vf6.z = vf6.z - vf7.w;       // 400a9278 4a473187 vsubbc.z.w
        vf6.y = VF00.y - vf5.x;      // 400a927c 4a850184 vsubbc.y.x
        vf6.y = vf6.y - vf5.z;       // 400a9280 4a853186 vsubbc.y.z
        vf6.x = vf7.x + vf7.z;       // 400a9284 4b073982 vaddbc.x.z
        vf6.w = VF00.w - VF00.w;     // 400a9288 4a2001ac vsub.w
        vf5.w = VF00.w + VF00.w;     // 400a928c 4a200168 vadd.w -> 2.0f
        vf6.x = vf6.x * vf5.w;       // 400a9290 4bc5319b vmulbc.xyz.w
        vf6.y = vf6.y * vf5.w;
        vf6.z = vf6.z * vf5.w;
        vf6.y = vf6.y + VF00.w;  // 400a9294 4a803183 vaddbc.y.w
        store(yBasis, vf6);      // 400a9298 sqc2 vf6,0(sp)
    }

    // ---- 400a92a0-400a92d8: Z basis row of R(quatCell) -> sp+0x10 ----------------------
    {
        vec4f vf4 = load(quatCell);  // 400a92a0 lqc2 vf4,0(s0)
        vec4f vf5 = vmul(vf4, vf4);  // 400a92a4 4be4216a
        vec4f vf6 = vmr32(vf4);      // 400a92a8 4be6233d
        vec4f vf7 = vmul(vf6, vf4);  // 400a92ac 4be431ea
        vf6 = vmr32(vf6);            // 400a92b0 4be6333d
        vec4f vf8 = vmul(vf6, vf4);  // 400a92b4 4be4322a
        vf6.z = VF00.z - vf5.x;      // 400a92b8 4a450184 vsubbc.z.x
        vf6.z = vf6.z - vf5.y;       // 400a92bc 4a453185 vsubbc.z.y
        vf6.y = vf7.y + vf7.w;       // 400a92c0 4a873983 vaddbc.y.w
        vf6.x = vf8.x - vf8.y;       // 400a92c4 4b084185 vsubbc.x.y
        vf6.w = VF00.w - VF00.w;     // 400a92c8 4a2001ac vsub.w
        vf5.w = VF00.w + VF00.w;     // 400a92cc 4a200168 vadd.w -> 2.0f
        vf6.x = vf6.x * vf5.w;       // 400a92d0 4bc5319b vmulbc.xyz.w
        vf6.y = vf6.y * vf5.w;
        vf6.z = vf6.z * vf5.w;
        vf6.z = vf6.z + VF00.w;  // 400a92d4 4a403183 vaddbc.z.w
        store(zBasis, vf6);      // 400a92d8 sqc2 vf6,0(a3)
    }

    // 400a92e4 jal GetDifferencialQuaternionWithNoRegularize(sp+0x20, plane, sp+0x00, sp+0x10)
    //   a3 = sp+0x10 was set at 400a929c and is still live at the jal, so this is the
    //   4-argument KERNEL form (out, a, b, antiparallel fallback axis).
    ::kernel::GetDifferencialQuaternionWithNoRegularize(diffQuat, plane, yBasis, zBasis);

    // ---- 400a92f0-400a9320: quatCell = diffQuat * quatCell (Hamilton product) ----------
    {
        vec4f vf11 = load(diffQuat);        // 400a92f0 lqc2 vf11,0(v0)
        vec4f vf12 = load(quatCell);        // 400a92f4 lqc2 vf12,0(s0)
        vec4f vf13 = quat_mul(vf12, vf11);  // 400a92f8..931c
        store(quatCell, vf13);              // 400a9320 sqc2 vf13,0(s0)
    }

    // ---- 400a9324-400a9344: renormalize quatCell over all four lanes -------------------
    {
        vec4f vf14 = load(quatCell);    // 400a9324 lqc2 vf14,0(s0)
        vec4f vf15 = vmul(vf14, vf14);  // 400a9328 4bee73ea vmul.xyzw
        vf15.x = vaddbc_y(vf15, vf15).x;
        vf15.x = vaddbc_z(vf15, vf15).x;
        vf15.x = vaddbc_w(vf15, vf15).x;
        const float q = vrsqrt(VF00.w, vf15.x);  // 400a9338 vrsqrt Q,vf0w,vf15x / 933c vwaitq
        vf15 = vmulq(vf14, q);                   // 400a9340 4be073dc vmulq.xyzw
        store(quatCell, vf15);                   // 400a9344 sqc2 vf15,0(s0)
    }

    const std::uint32_t posPtr = ccObj->layout.posPtr.addr;
    store(posQuad, load(::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(posPtr))));

    float* const quatCell2 = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(ccObj->layout.quatPtr.addr));
    std::uint8_t* const outLocalY = reinterpret_cast<std::uint8_t*>(&ccObj->motionInterpRootOfs[0]);
    std::uint8_t* const outGlobalXZ = reinterpret_cast<std::uint8_t*>(&ccObj->rootGlobalXZOffset[0]);

    GetGeometryPointerPosition(gpPos, &ccObj->layout.geometryPointer);

    vec4f vf14, vf15, vf16;
    quat_matrix_rows(load(quatCell2), vf14, vf15, vf16);  // 400a9374..93d0
    store(fwd + 0, vf14);                                 // 400a93d4 sqc2 vf14,0(v0)
    store(fwd + 4, vf15);                                 // 400a93d8
    store(fwd + 8, vf16);                                 // 400a93dc
    vec4f vf4 = load(gpPos);
    vf4.w = VF00.w;
    store(fwd + 12, vf4);

    vec4f vf24 = load(fwd + 12);
    vec4f vf28 = vmulbc_xyz_x(vf24, vsubbc_w(VF00, VF00));
    vf28.w = vsub(vf28, vf28).w;
    const vec4f r0 = load(fwd + 0), r1 = load(fwd + 4), r2 = load(fwd + 8), r3 = VF00;
    const vec4f col0 = {r0.x, r1.x, r2.x, r3.x};
    const vec4f col1 = {r0.y, r1.y, r2.y, r3.y};
    const vec4f col2 = {r0.z, r1.z, r2.z, r3.z};
    // 400a9440-400a9454: vf29 = transpose * vf28, then lane .w forced to 1.0
    vec4f accT = vmulabc_x(col0, vf28);
    accT = vmaddabc_y(accT, col1, vf28);
    accT = vmaddabc_z(accT, col2, vf28);
    vec4f vf29 = vmaddbc_w(accT, VF00, vf28);  // vf28.w == 0, so this adds nothing
    vf29.w = vsub(vf29, vf29).w;               // 400a9450
    vf29.w = vadd(vf29, VF00).w;               // 400a9454
    store(inv + 0, col0);                      // 400a9458 sqc2 vf24,0(v1)
    store(inv + 4, col1);                      // 400a945c
    store(inv + 8, col2);                      // 400a9460
    store(inv + 12, vf29);                     // 400a9464

    // ---- 400a9468-400a94a4: cc+0x6C0 = inverse * posQuad, then keep lane Y only --------
    {
        vec4f vf8 = load(posQuad);                            // 400a946c lqc2 vf8,0(a0)
        const vec4f i0 = load(inv + 0), i1 = load(inv + 4);   // 400a9470/74
        const vec4f i2 = load(inv + 8), i3 = load(inv + 12);  // 400a9478/7c
        vec4f a = vmulabc_x(i0, vf8);                         // 400a9480
        a = vmaddabc_y(a, i1, vf8);                           // 400a9484
        a = vmaddabc_z(a, i2, vf8);                           // 400a9488
        store(outLocalY, vmaddbc_w(a, i3, vf8));              // 400a948c/90
    }
    store(posQuad, load(outLocalY));
    // 400a949c/a0/a4 sw zero,0/12/8(s0) -- cc+0x6C0 keeps lane Y only
    reinterpret_cast<std::int32_t*>(outLocalY)[0] = 0;
    reinterpret_cast<std::int32_t*>(outLocalY)[3] = 0;
    reinterpret_cast<std::int32_t*>(outLocalY)[2] = 0;
    reinterpret_cast<std::int32_t*>(posQuad)[3] = 0;
    reinterpret_cast<std::int32_t*>(posQuad)[1] = 0;

    // ---- 400a94b0-400a94d8: cc+0x6D0 = forward * (localX,0,localZ,0), lane Y cleared ---
    {
        vec4f vf8 = load(posQuad);                            // 400a94b0 lqc2 vf8,0(a0)
        const vec4f f0 = load(fwd + 0), f1 = load(fwd + 4);   // 400a94b4/b8
        const vec4f f2 = load(fwd + 8), f3 = load(fwd + 12);  // 400a94bc/c0
        vec4f a = vmulabc_x(f0, vf8);                         // 400a94c4
        a = vmaddabc_y(a, f1, vf8);                           // 400a94c8
        a = vmaddabc_z(a, f2, vf8);                           // 400a94cc
        store(outGlobalXZ, vmaddbc_w(a, f3, vf8));            // 400a94d0/d4
    }
    reinterpret_cast<std::int32_t*>(outGlobalXZ)[1] = 0;  // 400a94d8 sw zero,4(s1)

    // 400a94e0/e4 jal SetLayoutClassRootQuaternion(cc, *(cc+0x13C))
    SetLayoutClassRootQuaternion(
        cc, reinterpret_cast<const float*>(static_cast<std::uintptr_t>(ccObj->layout.quatPtr.addr)));

    UnlinkSecureParentInfo(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&ccObj->hColFindInfo)));
}

int32_t charrootdyn_slidecollisionCB(uint8_t* outBuf, const uint8_t* startPos, const uint8_t* endPos,
                                     const float* offset, uint8_t* collParams, uint8_t* collFinder, void* callback,
                                     int32_t callbackParam, float radius, float slideThreshold);

inline int32_t GetCharaVCollisionStatus(uint8_t* charClass);

// CheckUnderVariableXZSurface 0x402A1E58
extern "C" std::int64_t CheckUnderVariableXZSurface(std::uint8_t* out, const std::uint8_t* p1, const std::uint8_t* p2,
                                                    const std::uint8_t* worldP);

int32_t charrootdyn_HslidecollisionCB(uint8_t* outResult, uint8_t* arg1, uint8_t* arg2, uint8_t* arg3, float slopeLimit,
                                      float moveScale, uint8_t* arg4, uint8_t* arg5, uint8_t* arg6, uint8_t* arg7,
                                      std::uint32_t arg8);

inline void charrootdyn_getCollisionDB(std::uint32_t* finder, std::int32_t tableEntry, std::int32_t obj,
                                       const float* finderPos, const float* prevFinderPos, const std::uint8_t* curAnim,
                                       float collRadius);

// ClipCollisionFinderCallBack (0x402A09F0)
inline int32_t* ClipCollisionFinderCallBack(uint8_t* rayCtx, const float* rayParams, const int32_t* raySegment,
                                            int32_t* collDB, void* filterCB, int32_t filterParam);

inline void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);    // 0x402ABC88
inline void GetGeometryPointerQuaternion(float* out, ::manager::GeometryPointer* geo);  // 0x402ABFA0
extern std::uint32_t MotRootDyn_FREEFALL, MotRootDyn_FREEFALL_FORCESTOP, MotRootDyn_PENDULUM;
extern int32_t DldSysUndefSymbol;

// Exact port of GetCharaRootDynamicsAfter (RETAIL MANAGER 0x40260310)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025AE68 -- class offsets; cc+0x10C0 latches the parent word's low byte,
// cleared on the free-fall tags
// UPGRADED: mods -- GetCharaRootDynamicsAfter is hookable
inline void GetCharaRootDynamicsAfter(uint8_t* cc, int32_t parentTypeTag, float dt, float blendFactor) {
    AOM_MOD_HOOK(GetCharaRootDynamicsAfter, cc, parentTypeTag, dt, blendFactor);
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    using ::kernel::ps2mem::ps2ptr;
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    using ::vu0::ps2_fsub;
    // The arithmetic is the R5900's (no inf/NaN, operands with exponent 255 read as finite):
    // cc+0xA00 is read here before 0x40254208 first writes it, so its lanes can hold any bits.
    float* const root = &ccObj->rootRotDynamicsQuat[0];                            // s1
    const uint32_t bones = static_cast<const uint32_t>(ccObj->fkNodeQuaternions);  // s4
    const float keep = ccObj->motInterpRatio;                                      // f21
    const uint32_t tag = static_cast<uint32_t>(parentTypeTag);

    alignas(16) float quat[4];
    alignas(16) float sp10[4];
    alignas(16) float sp20[4];
    alignas(16) float sp30[4];
    alignas(16) float sp40[4];
    ccObj->hasParentGeometry = cc[0x124];  // lbu: the low byte of the parent word
    if (tag == MotRootDyn_FREEFALL || tag == MotRootDyn_FREEFALL_FORCESTOP) {
        ccObj->hasParentGeometry = 0;
        do {
            if (static_cast<int8_t>(ccObj->rootRotDynamicsEnable) == 0)
                break;
            ::manager::GeoDynamics* rd = ccObj->layout.geoDynamics.get();
            const float raw = ((rd->groundRotSpeed[0] * dt) * 32768.0f) / 3.1415925f;
            const int16_t angle = static_cast<int16_t>(static_cast<int32_t>(raw));
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quat, angle, rd->groundRotAxis);

            // 0x400AAF14..0x400AAF94: the class resource's scale, via its packed reference.
            const uint32_t refAddr = ccObj->animation.curAnimation.addr + 36;
            const uint32_t packed = *ps2ptr<const uint32_t>(refAddr);
            const uint32_t back = packed & ::kernel::ps2mem::kBackRefOffsetMask;
            const uint32_t owner = back ? *ps2ptr<const uint32_t>(refAddr - back) : 0u;
            uint32_t res = 0;
            if (owner != 0 && owner != static_cast<uint32_t>(DldSysUndefSymbol)) {
                const uint32_t idx =
                    (packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                const uint32_t stride = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(owner)->type->recordSize;
                res = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(owner)->dataAdrs + idx * stride;
            }
            if (res != 0) {
                rd = ccObj->layout.geoDynamics.get();
                rd->groundRotSpeed[0] =
                    rd->groundRotSpeed[0] * ps2ptr<::manager::MotRootRotDef>(res)->groundRotSpeedScale;
            }

            {  // root = (root) (x) (sp): the VU0 Hamilton block (a = the second quad loaded, e.g. 0x400AAF98)
                const float* const qa = root;
                const float* const qb = quat;
                const float t0 = ps2_fmul(qa[0], qb[0]), t1 = ps2_fmul(qa[1], qb[1]), t2 = ps2_fmul(qa[2], qb[2]),
                            t3 = ps2_fmul(qa[3], qb[3]);
                const float dot = ps2_fadd(ps2_fadd(t0, t1), t2);
                float r[4];
                r[0] = ps2_fadd(ps2_fadd(ps2_fmul(qb[0], qa[3]), ps2_fmul(qa[0], qb[3])),
                                ps2_fsub(ps2_fmul(qa[1], qb[2]), ps2_fmul(qb[1], qa[2])));
                r[1] = ps2_fadd(ps2_fadd(ps2_fmul(qb[1], qa[3]), ps2_fmul(qa[1], qb[3])),
                                ps2_fsub(ps2_fmul(qa[2], qb[0]), ps2_fmul(qb[2], qa[0])));
                r[2] = ps2_fadd(ps2_fadd(ps2_fmul(qb[2], qa[3]), ps2_fmul(qa[2], qb[3])),
                                ps2_fsub(ps2_fmul(qa[0], qb[1]), ps2_fmul(qb[0], qa[1])));
                r[3] = ps2_fsub(t3, dot);
                std::memcpy(root, r, sizeof(r));
            }
            {  // vrsqrt over all four lanes
                float* const q = root;
                const float r = ::vu0::vrsqrt(
                    1.0f,
                    (ps2_fadd(ps2_fadd(ps2_fadd(ps2_fmul(q[0], q[0]), ps2_fmul(q[1], q[1])), ps2_fmul(q[2], q[2])),
                              ps2_fmul(q[3], q[3]))));
                q[0] = ps2_fmul(q[0], r);
                q[1] = ps2_fmul(q[1], r);
                q[2] = ps2_fmul(q[2], r);
                q[3] = ps2_fmul(q[3], r);
            }
            const uint32_t mot = static_cast<const uint32_t>(ccObj->skeleton);
            if (mot != 0) {
                const uint32_t nodes = ps2ptr<const ::manager::SkeletonRec>(mot)->nodes;
                if (bones == 0)
                    break;
                int32_t idx = 0;
                float* q = ps2ptr<float>(bones);
                do {
                    {  // q = (q) (x) (root): the VU0 Hamilton block
                        const float* const qa = q;
                        const float* const qb = root;
                        const float t0 = ps2_fmul(qa[0], qb[0]), t1 = ps2_fmul(qa[1], qb[1]),
                                    t2 = ps2_fmul(qa[2], qb[2]), t3 = ps2_fmul(qa[3], qb[3]);
                        const float dot = ps2_fadd(ps2_fadd(t0, t1), t2);
                        float r[4];
                        r[0] = ps2_fadd(ps2_fadd(ps2_fmul(qb[0], qa[3]), ps2_fmul(qa[0], qb[3])),
                                        ps2_fsub(ps2_fmul(qa[1], qb[2]), ps2_fmul(qb[1], qa[2])));
                        r[1] = ps2_fadd(ps2_fadd(ps2_fmul(qb[1], qa[3]), ps2_fmul(qa[1], qb[3])),
                                        ps2_fsub(ps2_fmul(qa[2], qb[0]), ps2_fmul(qb[2], qa[0])));
                        r[2] = ps2_fadd(ps2_fadd(ps2_fmul(qb[2], qa[3]), ps2_fmul(qa[2], qb[3])),
                                        ps2_fsub(ps2_fmul(qa[0], qb[1]), ps2_fmul(qb[0], qa[1])));
                        r[3] = ps2_fsub(t3, dot);
                        std::memcpy(q, r, sizeof(r));
                    }
                    const int32_t next =
                        ps2ptr<const ::manager::SkeletonNode>(nodes + (static_cast<uint32_t>(idx) << 6))->nextSibling;
                    q = nullptr;
                    if (next >= 0)
                        q = ps2ptr<float>(bones + (static_cast<uint32_t>(next) << 4));
                    idx = next;
                } while (q != nullptr);
            } else {
                float* const q = ps2ptr<float>(bones);
                {  // q = (q) (x) (root): the VU0 Hamilton block
                    const float* const qa = q;
                    const float* const qb = root;
                    const float t0 = ps2_fmul(qa[0], qb[0]), t1 = ps2_fmul(qa[1], qb[1]), t2 = ps2_fmul(qa[2], qb[2]),
                                t3 = ps2_fmul(qa[3], qb[3]);
                    const float dot = ps2_fadd(ps2_fadd(t0, t1), t2);
                    float r[4];
                    r[0] = ps2_fadd(ps2_fadd(ps2_fmul(qb[0], qa[3]), ps2_fmul(qa[0], qb[3])),
                                    ps2_fsub(ps2_fmul(qa[1], qb[2]), ps2_fmul(qb[1], qa[2])));
                    r[1] = ps2_fadd(ps2_fadd(ps2_fmul(qb[1], qa[3]), ps2_fmul(qa[1], qb[3])),
                                    ps2_fsub(ps2_fmul(qa[2], qb[0]), ps2_fmul(qb[2], qa[0])));
                    r[2] = ps2_fadd(ps2_fadd(ps2_fmul(qb[2], qa[3]), ps2_fmul(qa[2], qb[3])),
                                    ps2_fsub(ps2_fmul(qa[0], qb[1]), ps2_fmul(qb[0], qa[1])));
                    r[3] = ps2_fsub(t3, dot);
                    std::memcpy(q, r, sizeof(r));
                }
            }
        } while (false);
    } else if (tag == MotRootDyn_PENDULUM) {
        float* const pos = quat;       // sp+0x00
        float* const toParent = sp10;  // sp+0x10
        float* const toAnchor = sp20;  // sp+0x20
        float* const diff = sp30;      // sp+0x30
        GetGeometryPointerPosition(pos, &ccObj->layout.geometryPointer);
        const float* const a90 = &ccObj->pendulumWork.base[0];
        const float* const r20 = ccObj->layout.geoDynamics->geometryPointPos;
        const float ta[4] = {ps2_fsub(a90[0], r20[0]), ps2_fsub(a90[1], r20[1]), ps2_fsub(a90[2], r20[2]), a90[3]};
        {  // xyz normalized, w carried
            const float* const vs = ta;
            float* const d = toAnchor;
            const float r = ::vu0::vrsqrt(
                1.0f, ps2_fadd(ps2_fadd(ps2_fmul(vs[0], vs[0]), ps2_fmul(vs[1], vs[1])), ps2_fmul(vs[2], vs[2])));
            const float w = vs[3];
            d[0] = ps2_fmul(vs[0], r);
            d[1] = ps2_fmul(vs[1], r);
            d[2] = ps2_fmul(vs[2], r);
            d[3] = w;
        }
        const float* const aa0 = &ccObj->pendulumWork.tip[0];
        const float tp[4] = {ps2_fsub(aa0[0], pos[0]), ps2_fsub(aa0[1], pos[1]), ps2_fsub(aa0[2], pos[2]), aa0[3]};
        {  // xyz normalized, w carried
            const float* const vs = tp;
            float* const d = toParent;
            const float r = ::vu0::vrsqrt(
                1.0f, ps2_fadd(ps2_fadd(ps2_fmul(vs[0], vs[0]), ps2_fmul(vs[1], vs[1])), ps2_fmul(vs[2], vs[2])));
            const float w = vs[3];
            d[0] = ps2_fmul(vs[0], r);
            d[1] = ps2_fmul(vs[1], r);
            d[2] = ps2_fmul(vs[2], r);
            d[3] = w;
        }
        ::kernel::GetDifferencialQuaternionWithNoRegularize(diff, toParent, toAnchor, ::YUnitVector);
        {  // angle = 2*acos(q.w)*blend at out+16; axis = normalized q.xyz at out, w cleared; flag byte
            ::manager::GeoDynamics* const out = ccObj->layout.geoDynamics.get();
            const float* const qq = diff;
            const float ac = ::kernel::iosGetACosfExact(qq[3]);
            const float ang = ps2_fmul(ps2_fadd(ac, ac), blendFactor);
            out->groundRotSpeed[0] = ang;
            bool enable = false;
            if (ps2_fadd(ps2_fadd(ps2_fmul(qq[0], qq[0]), ps2_fmul(qq[1], qq[1])), ps2_fmul(qq[2], qq[2])) != 0.0f &&
                ang != 0.0f) {
                {  // xyz normalized, w carried
                    const float* const vs = qq;
                    float* const d = out->groundRotAxis;
                    const float r = ::vu0::vrsqrt(
                        1.0f,
                        (ps2_fadd(ps2_fadd(ps2_fmul(vs[0], vs[0]), ps2_fmul(vs[1], vs[1])), ps2_fmul(vs[2], vs[2]))));
                    const float w = vs[3];
                    d[0] = ps2_fmul(vs[0], r);
                    d[1] = ps2_fmul(vs[1], r);
                    d[2] = ps2_fmul(vs[2], r);
                    d[3] = w;
                }
                out->groundRotAxis[3] = 0.0f;
                enable = true;
            }
            *(reinterpret_cast<uint8_t*>(&ccObj->rootRotDynamicsEnable)) = static_cast<uint8_t>(enable);
        }
        // sp+0x40
        {  // root = normalize(Identity*keep + (+/-root)*(1-keep)), sign chosen by dot with Identity
            float* const tmp = sp40;
            std::memcpy(tmp, root, 16);
            const float* id = ::IdentityQuaternion;
            const float d =
                ps2_fadd(ps2_fadd(ps2_fadd(ps2_fmul(id[0], tmp[0]), ps2_fmul(id[1], tmp[1])), ps2_fmul(id[2], tmp[2])),
                         ps2_fmul(id[3], tmp[3]));
            if (__builtin_bit_cast(int32_t, d) < 0) {
                tmp[0] = -tmp[0];
                tmp[1] = -tmp[1];
                tmp[2] = -tmp[2];
                tmp[3] = -tmp[3];
            }
            const float other = ps2_fsub(1.0f, keep);
            for (int k = 0; k < 4; ++k)
                root[k] = ps2_fadd(ps2_fmul(id[k], keep), ps2_fmul(tmp[k], other));
            {  // vrsqrt over all four lanes
                float* const q = root;
                const float r = ::vu0::vrsqrt(
                    1.0f,
                    (ps2_fadd(ps2_fadd(ps2_fadd(ps2_fmul(q[0], q[0]), ps2_fmul(q[1], q[1])), ps2_fmul(q[2], q[2])),
                              ps2_fmul(q[3], q[3]))));
                q[0] = ps2_fmul(q[0], r);
                q[1] = ps2_fmul(q[1], r);
                q[2] = ps2_fmul(q[2], r);
                q[3] = ps2_fmul(q[3], r);
            }
        }
    } else {
        float* const t = quat;     // sp+0x00
        float* const conj = sp10;  // sp+0x10
        float* const a60 = &ccObj->prevRootNodeQuat[0];
        float* const a00 = &ccObj->parentGeometryRotDelta[0];
        conj[0] = -a60[0];
        conj[1] = -a60[1];
        conj[2] = -a60[2];
        conj[3] = a60[3];
        {  // t = (conj) (x) (ps2ptr<float>(bones)): the VU0 Hamilton block
            const float* const qa = conj;
            const float* const qb = ps2ptr<float>(bones);
            const float t0 = ps2_fmul(qa[0], qb[0]), t1 = ps2_fmul(qa[1], qb[1]), t2 = ps2_fmul(qa[2], qb[2]),
                        t3 = ps2_fmul(qa[3], qb[3]);
            const float dot = ps2_fadd(ps2_fadd(t0, t1), t2);
            float r[4];
            r[0] = ps2_fadd(ps2_fadd(ps2_fmul(qb[0], qa[3]), ps2_fmul(qa[0], qb[3])),
                            ps2_fsub(ps2_fmul(qa[1], qb[2]), ps2_fmul(qb[1], qa[2])));
            r[1] = ps2_fadd(ps2_fadd(ps2_fmul(qb[1], qa[3]), ps2_fmul(qa[1], qb[3])),
                            ps2_fsub(ps2_fmul(qa[2], qb[0]), ps2_fmul(qb[2], qa[0])));
            r[2] = ps2_fadd(ps2_fadd(ps2_fmul(qb[2], qa[3]), ps2_fmul(qa[2], qb[3])),
                            ps2_fsub(ps2_fmul(qa[0], qb[1]), ps2_fmul(qb[0], qa[1])));
            r[3] = ps2_fsub(t3, dot);
            std::memcpy(t, r, sizeof(r));
        }
        {  // t = (t) (x) (a00): the VU0 Hamilton block
            const float* const qa = t;
            const float* const qb = a00;
            const float t0 = ps2_fmul(qa[0], qb[0]), t1 = ps2_fmul(qa[1], qb[1]), t2 = ps2_fmul(qa[2], qb[2]),
                        t3 = ps2_fmul(qa[3], qb[3]);
            const float dot = ps2_fadd(ps2_fadd(t0, t1), t2);
            float r[4];
            r[0] = ps2_fadd(ps2_fadd(ps2_fmul(qb[0], qa[3]), ps2_fmul(qa[0], qb[3])),
                            ps2_fsub(ps2_fmul(qa[1], qb[2]), ps2_fmul(qb[1], qa[2])));
            r[1] = ps2_fadd(ps2_fadd(ps2_fmul(qb[1], qa[3]), ps2_fmul(qa[1], qb[3])),
                            ps2_fsub(ps2_fmul(qa[2], qb[0]), ps2_fmul(qb[2], qa[0])));
            r[2] = ps2_fadd(ps2_fadd(ps2_fmul(qb[2], qa[3]), ps2_fmul(qa[2], qb[3])),
                            ps2_fsub(ps2_fmul(qa[0], qb[1]), ps2_fmul(qb[0], qa[1])));
            r[3] = ps2_fsub(t3, dot);
            std::memcpy(t, r, sizeof(r));
        }
        {  // angle = 2*acos(q.w)*blend at out+16; axis = normalized q.xyz at out, w cleared; flag byte
            uint8_t* const out = reinterpret_cast<uint8_t*>(&ccObj->rootRotStatus.axis[0]);
            const float* const qq = t;
            const float ac = ::kernel::iosGetACosfExact(qq[3]);
            const float ang = ps2_fmul(ps2_fadd(ac, ac), blendFactor);
            ccObj->rootRotStatus.angle = ang;
            bool valid = false;
            if (ps2_fadd(ps2_fadd(ps2_fmul(qq[0], qq[0]), ps2_fmul(qq[1], qq[1])), ps2_fmul(qq[2], qq[2])) != 0.0f &&
                ang != 0.0f) {
                {  // xyz normalized, w carried
                    const float* const vs = qq;
                    float* const d = reinterpret_cast<float*>(out);
                    const float r = ::vu0::vrsqrt(
                        1.0f,
                        (ps2_fadd(ps2_fadd(ps2_fmul(vs[0], vs[0]), ps2_fmul(vs[1], vs[1])), ps2_fmul(vs[2], vs[2]))));
                    const float w = vs[3];
                    d[0] = ps2_fmul(vs[0], r);
                    d[1] = ps2_fmul(vs[1], r);
                    d[2] = ps2_fmul(vs[2], r);
                    d[3] = w;
                }
                *reinterpret_cast<float*>(out + 12) = 0.0f;
                valid = true;
            }
            *(reinterpret_cast<uint8_t*>(&ccObj->rootRotStatusValid)) = static_cast<uint8_t>(valid);
        }
        std::memcpy(a60, ps2ptr<float>(bones), 16);  // 0x400AB3A0 sq v0,2656(s2)
        {  // angle = 2*acos(q.w)*blend at out+16; axis = normalized q.xyz at out, w cleared; flag byte
            ::manager::GeoDynamics* const out = ccObj->layout.geoDynamics.get();
            const float* const qq = t;
            const float ac = ::kernel::iosGetACosfExact(qq[3]);
            const float ang = ps2_fmul(ps2_fadd(ac, ac), blendFactor);
            out->groundRotSpeed[0] = ang;
            bool enable = false;
            if (ps2_fadd(ps2_fadd(ps2_fmul(qq[0], qq[0]), ps2_fmul(qq[1], qq[1])), ps2_fmul(qq[2], qq[2])) != 0.0f &&
                ang != 0.0f) {
                {  // xyz normalized, w carried
                    const float* const vs = qq;
                    float* const d = out->groundRotAxis;
                    const float r = ::vu0::vrsqrt(
                        1.0f,
                        (ps2_fadd(ps2_fadd(ps2_fmul(vs[0], vs[0]), ps2_fmul(vs[1], vs[1])), ps2_fmul(vs[2], vs[2]))));
                    const float w = vs[3];
                    d[0] = ps2_fmul(vs[0], r);
                    d[1] = ps2_fmul(vs[1], r);
                    d[2] = ps2_fmul(vs[2], r);
                    d[3] = w;
                }
                out->groundRotAxis[3] = 0.0f;
                enable = true;
            }
            *(reinterpret_cast<uint8_t*>(&ccObj->rootRotDynamicsEnable)) = static_cast<uint8_t>(enable);
        }
        {  // angle = 2*acos(q.w)*blend at out+16; axis = normalized q.xyz at out, w cleared; flag byte
            ::manager::GeoDynamics* const out = ccObj->layout.geoDynamics.get();
            const float* const qq = a00;
            const float ac = ::kernel::iosGetACosfExact(qq[3]);
            const float ang = ps2_fmul(ps2_fadd(ac, ac), blendFactor);
            out->groundRotSpeed[0] = ang;
            bool enable = false;
            if (ps2_fadd(ps2_fadd(ps2_fmul(qq[0], qq[0]), ps2_fmul(qq[1], qq[1])), ps2_fmul(qq[2], qq[2])) != 0.0f &&
                ang != 0.0f) {
                {  // xyz normalized, w carried
                    const float* const vs = qq;
                    float* const d = out->groundRotAxis;
                    const float r = ::vu0::vrsqrt(
                        1.0f,
                        (ps2_fadd(ps2_fadd(ps2_fmul(vs[0], vs[0]), ps2_fmul(vs[1], vs[1])), ps2_fmul(vs[2], vs[2]))));
                    const float w = vs[3];
                    d[0] = ps2_fmul(vs[0], r);
                    d[1] = ps2_fmul(vs[1], r);
                    d[2] = ps2_fmul(vs[2], r);
                    d[3] = w;
                }
                out->groundRotAxis[3] = 0.0f;
                enable = true;
            }
            *(reinterpret_cast<uint8_t*>(&ccObj->rootRotDynamicsEnable)) = static_cast<uint8_t>(enable);
        }
        // sp+0x20
        {  // root = normalize(Identity*keep + (+/-root)*(1-keep)), sign chosen by dot with Identity
            float* const tmp = sp20;
            std::memcpy(tmp, root, 16);
            const float* id = ::IdentityQuaternion;
            const float d =
                ps2_fadd(ps2_fadd(ps2_fadd(ps2_fmul(id[0], tmp[0]), ps2_fmul(id[1], tmp[1])), ps2_fmul(id[2], tmp[2])),
                         ps2_fmul(id[3], tmp[3]));
            if (__builtin_bit_cast(int32_t, d) < 0) {
                tmp[0] = -tmp[0];
                tmp[1] = -tmp[1];
                tmp[2] = -tmp[2];
                tmp[3] = -tmp[3];
            }
            const float other = ps2_fsub(1.0f, keep);
            for (int k = 0; k < 4; ++k)
                root[k] = ps2_fadd(ps2_fmul(id[k], keep), ps2_fmul(tmp[k], other));
            {  // vrsqrt over all four lanes
                float* const q = root;
                const float r = ::vu0::vrsqrt(
                    1.0f,
                    (ps2_fadd(ps2_fadd(ps2_fadd(ps2_fmul(q[0], q[0]), ps2_fmul(q[1], q[1])), ps2_fmul(q[2], q[2])),
                              ps2_fmul(q[3], q[3]))));
                q[0] = ps2_fmul(q[0], r);
                q[1] = ps2_fmul(q[1], r);
                q[2] = ps2_fmul(q[2], r);
                q[3] = ps2_fmul(q[3], r);
            }
        }
        int32_t idx = 0;
        do {
            float* const q = ps2ptr<float>(bones + (static_cast<uint32_t>(idx) << 4));
            {  // q = (q) (x) (root): the VU0 Hamilton block
                const float* const qa = q;
                const float* const qb = root;
                const float t0 = ps2_fmul(qa[0], qb[0]), t1 = ps2_fmul(qa[1], qb[1]), t2 = ps2_fmul(qa[2], qb[2]),
                            t3 = ps2_fmul(qa[3], qb[3]);
                const float dot = ps2_fadd(ps2_fadd(t0, t1), t2);
                float r[4];
                r[0] = ps2_fadd(ps2_fadd(ps2_fmul(qb[0], qa[3]), ps2_fmul(qa[0], qb[3])),
                                ps2_fsub(ps2_fmul(qa[1], qb[2]), ps2_fmul(qb[1], qa[2])));
                r[1] = ps2_fadd(ps2_fadd(ps2_fmul(qb[1], qa[3]), ps2_fmul(qa[1], qb[3])),
                                ps2_fsub(ps2_fmul(qa[2], qb[0]), ps2_fmul(qb[2], qa[0])));
                r[2] = ps2_fadd(ps2_fadd(ps2_fmul(qb[2], qa[3]), ps2_fmul(qa[2], qb[3])),
                                ps2_fsub(ps2_fmul(qa[0], qb[1]), ps2_fmul(qb[0], qa[1])));
                r[3] = ps2_fsub(t3, dot);
                std::memcpy(q, r, sizeof(r));
            }
            const uint32_t mot = static_cast<const uint32_t>(ccObj->skeleton);
            idx = mot ? ps2ptr<const ::manager::SkeletonNode>(ps2ptr<const ::manager::SkeletonRec>(mot)->nodes)[idx]
                            .nextSibling
                      : -1;
        } while (idx >= 0);
    }

    // 0x400AB5AC: tail shared by every path.
    if (static_cast<const uint32_t>(ccObj->layout.hasGeometryPointer) != 0) {
        GetGeometryPointerPosition(ccObj->layout.geoDynamics->geometryPointPos, &ccObj->layout.geometryPointer);
        GetGeometryPointerQuaternion(&ccObj->parentGeometryQuat[0], &ccObj->layout.geometryPointer);
    }
    const uint8_t cur = static_cast<std::uint8_t>(ccObj->slipApplied);
    const int8_t prev = static_cast<int8_t>(ccObj->prevSlipApplied);
    if (static_cast<int8_t>(cur) != 0) {
        if (prev == 0)
            ccObj->slipStarted = 1;
    } else if (prev != 0) {
        ccObj->slipEnded = 1;
    }
    ccObj->prevSlipApplied = cur;
}

// Exact port of charrootdyn_getGPPlaneInfo (RETAIL MANAGER 0x40261750)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025C150 -- the plane is fetched first and the slope is
// UPGRADED: mods -- charrootdyn_getGPPlaneInfo is hookable
// GetPlaneSlopeDegree of it, no longer GetGeometryPointerSurfaceSlopeDegree of the geometry pointer
inline void charrootdyn_getGPPlaneInfo(::manager::CharacterClass* charClass, ::manager::GeometryPointer* planeOut) {
    AOM_MOD_HOOK(charrootdyn_getGPPlaneInfo, charClass, planeOut);
    using namespace vu0;
    alignas(16) float sp0[4];      // the plane quaternion
    alignas(16) float sp10[4];     // the quaternion's Z axis
    alignas(16) uint64_t sp20[2];  // the attribute; the zero path writes the whole quad

    const float* const planeP = GetGeometryPointerSurfacePlane(planeOut);
    GetGeometryPointerSurfaceAttribute(sp20, planeOut);
    const uint64_t attr = sp20[0];
    charClass->lastParentColAttr = attr;
    charClass->parentColAttr = attr;

    charClass->parentPlaneSlopeDegree = GetPlaneSlopeDegree(planeP);
    uint8_t* const quatPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(charClass->layout.quatPtr.addr);
    store(charClass->parentPlane, load(planeP));
    GetPlaneZTopYPlaneCoordQuaternion(sp0, planeP);

    vec4f vf4 = load(quatPtr);
    vec4f vf5 = vmul(vf4, vf4);
    vec4f vf6 = vmr32(vf4);
    vec4f vf7 = vmul(vf6, vf4);
    vf6 = vmr32(vf6);
    vec4f vf8 = vmul(vf6, vf4);
    vf6.z = VF00.z - vf5.x;
    vf6.z = vf6.z - vf5.y;
    vf6.y = vf7.y + vf7.w;
    vf6.x = vf8.x - vf8.y;
    vf6.w = 0.0f;
    vf5.w = VF00.w + VF00.w;
    vf6.x *= vf5.w;
    vf6.y *= vf5.w;
    vf6.z *= vf5.w;
    vf6.z = vf6.z + VF00.w;
    store(sp10, vf6);

    charClass->parentPlaneTurnYAngle = GetTurnYAngleFromGlobalDir(sp0, sp10);
}

// Exact port of charrootdyn_checkZplane (RETAIL MANAGER 0x40261AE8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025C3D0 -- character class offsets
// UPGRADED: mods -- charrootdyn_checkZplane is hookable
inline std::int32_t* charrootdyn_checkZplane(uint8_t* arg0, ::manager::CharacterClass* charClass, float liftHeight) {
    AOM_MOD_HOOK(charrootdyn_checkZplane, arg0, charClass, liftHeight);
    using namespace vu0;

    // KERNEL .rodata constants, by reloc SYMBOL NAME (TRUE slot = decoded operand - 0x10).
    const ::vu0::vec4f kZeroPoint = ::vu0::load(::ZeroPoint);
    const ::vu0::vec4f kZeroVector = ::vu0::load(::ZeroVector);

    alignas(16) float radiusOfs[4] = {};
    alignas(16) float rayStart[4] = {};
    alignas(16) float rayEnd[4] = {};
    alignas(16) float sp30[16] = {};
    alignas(16) float liftOfs[4] = {};
    uint8_t* const mat = reinterpret_cast<uint8_t*>(sp30);

    uint8_t* const quatPtr =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(charClass->layout.quatPtr.addr));  // 400ac3e0
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    uint8_t* const posPtr =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(charClass->layout.posPtr.addr));  // 400ac3e4

    vec4f vf12 = {};
    vf12.x = VF00.x + VF00.w;
    vf12.y = VF00.y + VF00.w;
    vf12.z = VF00.z + VF00.w;
    vec4f vf11 = load(quatPtr);  // 400ac3ec
    // 400ac3f0-400ac3f8 vmr32.w vf14/vf15/vf16,vf0 -> lane w ONLY (= vf0.x = 0).
    vec4f vf14 = {}, vf15 = {}, vf16 = {}, vf17 = {};
    vf14.w = VF00.x;
    vf15.w = VF00.x;
    vf16.w = VF00.x;
    vec4f ACC = vopmula(vf11, vf12);
    vf11.x = ACC.x;
    vf11.y = ACC.y;
    vf11.z = ACC.z;
    vec4f vf10 = {};
    vf10.x = ACC.x + vf11.x * vf12.x;
    vf10.y = ACC.y + vf11.y * vf12.y;
    vf10.z = ACC.z + vf11.z * vf12.z;
    vec4f vf13 = {};
    vf13.x = vf11.x * vf10.x;
    vf13.y = vf11.y * vf10.y;
    vf13.z = vf11.z * vf10.z;
    ACC = vopmula(vf11, vf10);
    vf15.x = ACC.x + vf10.x * vf11.w;
    vf15.y = ACC.y + vf10.y * vf11.w;
    vf15.z = ACC.z + vf10.z * vf11.w;
    vf16.x = ACC.x - vf10.x * vf11.w;
    vf16.y = ACC.y - vf10.y * vf11.w;
    vf16.z = ACC.z - vf10.z * vf11.w;
    ACC = vopmula(vf13, vf12);
    vf17.x = ACC.x + vf13.x * vf12.x;
    vf17.y = ACC.y + vf13.y * vf12.y;
    vf17.z = ACC.z + vf13.z * vf12.z;
    ACC = vopmula(vf15, vf12);
    vf15.x = ACC.x;
    vf15.y = ACC.y;
    vf15.z = ACC.z;
    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;
    // 400ac42c-400ac444: field-masked permutes -> vf14/vf15/vf16 = the ROWS of R(q).
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);
    store(mat + 0, vf14);   // 400ac448
    store(mat + 16, vf15);  // 400ac44c
    store(mat + 32, vf16);  // 400ac450
    vec4f vf4 = load(posPtr);
    vf4 = vmove_w(vf4, VF00);
    store(mat + 48, vf4);

    store(radiusOfs, kZeroPoint);
    radiusOfs[2] = charClass->collisionRadius;
    vec4f vf8 = load(radiusOfs);
    // 400ac484-400ac4a4: vf10 = M * vf8 ; sqc2 vf10,0(a2) with a2 = sp+32.
    vf14 = load(mat + 0);
    vf15 = load(mat + 16);
    vf16 = load(mat + 32);
    vf17 = load(mat + 48);
    vf10 = mat4_mul_vec4(vf14, vf15, vf16, vf17, vf8);
    store(rayEnd, vf10);

    // 400ac4a8-400ac4c0: sp[112..127] = ZeroVector; sp+116 (lane Y) = f12.
    store(liftOfs, kZeroVector);
    liftOfs[1] = liftHeight;
    vf8 = load(liftOfs);
    // 400ac4c4-400ac4e4: vf10 = M * vf8 stored back over sp+112.
    vf14 = load(mat + 0);
    vf15 = load(mat + 16);
    vf16 = load(mat + 32);
    vf17 = load(mat + 48);
    vf10 = mat4_mul_vec4(vf14, vf15, vf16, vf17, vf8);
    store(liftOfs, vf10);

    // 400ac4e8-400ac4f4: sp+32 += sp+112 (vadd.xyz -- lane w survives from sp+32).
    vec4f vf5 = load(rayEnd);
    vec4f vf6 = load(liftOfs);
    vf5.x += vf6.x;
    vf5.y += vf6.y;
    vf5.z += vf6.z;
    store(rayEnd, vf5);

    // 400ac4f8-400ac50c: sp+16 = *(charClass+0x138) + sp+112 (vadd.xyz).
    uint8_t* const prevPosPtr =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(charClass->layout.prevPosPtr.addr));
    vf5 = load(prevPosPtr);
    vf6 = load(liftOfs);
    vf5.x += vf6.x;
    vf5.y += vf6.y;
    vf5.z += vf6.z;
    store(rayStart, vf5);

    return ClipCollisionFinder(arg0, rayStart, rayEnd,
                               &charClass->collisionFinderCount);  // jal 0x402A0AF8
}

// Exact port of charrootdyn_getvelocity (PREVIEW MANAGER 0x4025CAE8)
// UPGRADED: mods -- charrootdyn_getvelocity is hookable
inline void charrootdyn_getvelocity(float* out, const float* cur, const float* prev, float scale) {
    AOM_MOD_HOOK(charrootdyn_getvelocity, out, cur, prev, scale);
    out[0] = (cur[0] - prev[0]) * scale;
    out[1] = (cur[1] - prev[1]) * scale;
    out[2] = (cur[2] - prev[2]) * scale;
    out[3] = 0.0f;
}

// Exact port of charrootdyn_findLocalYGeometryPoint (PREVIEW MANAGER 0x4025CF80):
// UPGRADED: mods -- charrootdyn_findLocalYGeometryPoint is hookable
inline int32_t* charrootdyn_findLocalYGeometryPoint(uint8_t* arg0, uint8_t* quatData, uint8_t* posData,
                                                    uint8_t* collisionDB, float rayDepth) {
    AOM_MOD_HOOK(charrootdyn_findLocalYGeometryPoint, arg0, quatData, posData, collisionDB, rayDepth);
    using namespace vu0;

    rayDepth = -rayDepth;
    alignas(16) float rayEnd[4] = {};
    rayEnd[0] = 0.0f;
    rayEnd[3] = 1.0f;
    rayEnd[1] = rayDepth;
    rayEnd[2] = 0.0f;
    vec4f vf8 = load(rayEnd);  // 400acfa8

    vec4f vf18 = load(posData);
    vf18 = vmove_w(vf18, VF00);

    vec4f vf12 = {};
    vf12.x = VF00.x + VF00.w;
    vf12.y = VF00.y + VF00.w;
    vf12.z = VF00.z + VF00.w;
    vec4f vf11 = load(quatData);  // 400acfb8
    // 400acfbc-400acfc4 vmr32.w vf14/vf15/vf16,vf0 -> lane w ONLY (= vf0.x = 0).
    vec4f vf14 = {}, vf15 = {}, vf16 = {}, vf17 = {};
    vf14.w = VF00.x;
    vf15.w = VF00.x;
    vf16.w = VF00.x;
    vec4f ACC = vopmula(vf11, vf12);  // 400acfc8
    vf11.x = ACC.x;
    vf11.y = ACC.y;
    vf11.z = ACC.z;
    vec4f vf10 = {};
    vf10.x = ACC.x + vf11.x * vf12.x;
    vf10.y = ACC.y + vf11.y * vf12.y;
    vf10.z = ACC.z + vf11.z * vf12.z;
    vec4f vf13 = {};
    vf13.x = vf11.x * vf10.x;
    vf13.y = vf11.y * vf10.y;
    vf13.z = vf11.z * vf10.z;
    ACC = vopmula(vf11, vf10);  // 400acfd8
    vf15.x = ACC.x + vf10.x * vf11.w;
    vf15.y = ACC.y + vf10.y * vf11.w;
    vf15.z = ACC.z + vf10.z * vf11.w;
    vf16.x = ACC.x - vf10.x * vf11.w;
    vf16.y = ACC.y - vf10.y * vf11.w;
    vf16.z = ACC.z - vf10.z * vf11.w;
    ACC = vopmula(vf13, vf12);
    vf17.x = ACC.x + vf13.x * vf12.x;
    vf17.y = ACC.y + vf13.y * vf12.y;
    vf17.z = ACC.z + vf13.z * vf12.z;
    ACC = vopmula(vf15, vf12);
    vf15.x = ACC.x;
    vf15.y = ACC.y;
    vf15.z = ACC.z;
    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;
    // 400acff8-400ad010: field-masked permutes -> vf14/vf15/vf16 = the ROWS of R(q).
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    // 400ad014-400ad020: vf10 = vf14*vf8.x + vf15*vf8.y + vf16*vf8.z + vf18*vf8.w (row 3 = vf18).
    vf10 = mat4_mul_vec4(vf14, vf15, vf16, vf18, vf8);
    store(rayEnd, vf10);  // 400ad024

    return ClipCollisionFinder(arg0, posData, rayEnd, reinterpret_cast<int32_t*>(collisionDB));
}

extern "C" std::int64_t collisionSurfTypeExclude30CB(std::int32_t* entry, std::int32_t param);

// Exact port of charrootdyn_checkIYplane3D (RETAIL MANAGER 0x40262990)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025D1D8 -- character class offsets
// UPGRADED: mods -- charrootdyn_checkIYplane3D is hookable
inline int32_t* charrootdyn_checkIYplane3D(float* out, int32_t charObjRaw, float offsetZ, float offsetX) {
    AOM_MOD_HOOK(charrootdyn_checkIYplane3D, out, charObjRaw, offsetZ, offsetX);
    ::manager::CharacterClass* const charObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charObjRaw));
    using namespace vu0;

    // KERNEL .rodata `ZeroPoint` (TRUE slot 0x40033070 = decoded 0x40033080 - 0x10).
    const ::vu0::vec4f kZeroPoint = ::vu0::load(::ZeroPoint);
    // MANAGER .bss scratch quadword at 0x403105e0 (reloc-verified, see note above).
    float* const glob = iyPlaneScratch();

    alignas(16) float footOfs[4] = {};
    alignas(16) float rayParams[4] = {};
    alignas(16) float rayEnd[4] = {};
    alignas(16) float probeOfs[4] = {};
    alignas(16) float sp40[16] = {};
    uint8_t* const mat = reinterpret_cast<uint8_t*>(sp40);

    ::manager::CharacterClass* const charClass = charObj;
    uint8_t* const posPtr =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(charClass->layout.posPtr.addr));  // 400ad1e8
    uint8_t* const quatPtr =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(charClass->layout.quatPtr.addr));  // 400ad1ec

    vec4f vf12 = {};
    vf12.x = VF00.x + VF00.w;
    vf12.y = VF00.y + VF00.w;
    vf12.z = VF00.z + VF00.w;
    vec4f vf11 = load(quatPtr);  // 400ad1f4
    // 400ad1f8-400ad200 vmr32.w vf14/vf15/vf16,vf0 -> lane w ONLY (= vf0.x = 0).
    vec4f vf14 = {}, vf15 = {}, vf16 = {}, vf17 = {};
    vf14.w = VF00.x;
    vf15.w = VF00.x;
    vf16.w = VF00.x;
    vec4f ACC = vopmula(vf11, vf12);  // 400ad204
    vf11.x = ACC.x;
    vf11.y = ACC.y;
    vf11.z = ACC.z;
    vec4f vf10 = {};
    vf10.x = ACC.x + vf11.x * vf12.x;
    vf10.y = ACC.y + vf11.y * vf12.y;
    vf10.z = ACC.z + vf11.z * vf12.z;
    vec4f vf13 = {};
    vf13.x = vf11.x * vf10.x;
    vf13.y = vf11.y * vf10.y;
    vf13.z = vf11.z * vf10.z;
    ACC = vopmula(vf11, vf10);  // 400ad214
    vf15.x = ACC.x + vf10.x * vf11.w;
    vf15.y = ACC.y + vf10.y * vf11.w;
    vf15.z = ACC.z + vf10.z * vf11.w;
    vf16.x = ACC.x - vf10.x * vf11.w;
    vf16.y = ACC.y - vf10.y * vf11.w;
    vf16.z = ACC.z - vf10.z * vf11.w;
    ACC = vopmula(vf13, vf12);
    vf17.x = ACC.x + vf13.x * vf12.x;
    vf17.y = ACC.y + vf13.y * vf12.y;
    vf17.z = ACC.z + vf13.z * vf12.z;
    ACC = vopmula(vf15, vf12);
    vf15.x = ACC.x;
    vf15.y = ACC.y;
    vf15.z = ACC.z;
    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;
    // 400ad234-400ad24c: field-masked permutes -> vf14/vf15/vf16 = the ROWS of R(q).
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);
    store(mat + 0, vf14);   // 400ad250
    store(mat + 16, vf15);  // 400ad254
    store(mat + 32, vf16);  // 400ad258
    vec4f vf4 = load(posPtr);
    vf4 = vmove_w(vf4, VF00);
    store(mat + 48, vf4);

    // 400ad278-400ad280: glob[0] = f13, glob[2] = f12, then the FULL quadword is reloaded
    // (lanes Y/W come from 0x403105e4 / 0x403105ec).
    glob[0] = offsetX;
    glob[2] = offsetZ;
    vec4f vf8 = load(glob);
    // 400ad284-400ad2a4: sp+48 = M * vf8.
    vf14 = load(mat + 0);
    vf15 = load(mat + 16);
    vf16 = load(mat + 32);
    vf17 = load(mat + 48);
    vf10 = mat4_mul_vec4(vf14, vf15, vf16, vf17, vf8);
    store(probeOfs, vf10);

    // 400ad2ac-400ad2b8: sp+16 = *(cc+0x134) + sp+48 (vadd.xyz; lane w from the position).
    vec4f vf5 = load(posPtr);
    vec4f vf6 = load(probeOfs);
    vf5.x += vf6.x;
    vf5.y += vf6.y;
    vf5.z += vf6.z;
    store(rayParams, vf5);

    store(footOfs, kZeroPoint);
    footOfs[1] = -charClass->collisionRadius;
    vf8 = load(footOfs);
    // 400ad2e0-400ad300: sp+32 = M * vf8.
    vf14 = load(mat + 0);
    vf15 = load(mat + 16);
    vf16 = load(mat + 32);
    vf17 = load(mat + 48);
    vf10 = mat4_mul_vec4(vf14, vf15, vf16, vf17, vf8);
    store(rayEnd, vf10);

    // 400ad304-400ad310: sp+32 += sp+48 (vadd.xyz).
    vf5 = load(rayEnd);
    vf6 = load(probeOfs);
    vf5.x += vf6.x;
    vf5.y += vf6.y;
    vf5.z += vf6.z;
    store(rayEnd, vf5);

    return ClipCollisionFinderCallBack(reinterpret_cast<uint8_t*>(out), rayParams,
                                       reinterpret_cast<const int32_t*>(rayEnd), &charClass->collisionFinderCount,
                                       reinterpret_cast<void*>(&collisionSurfTypeExclude30CB), 0);
}

// Exact port of charrootdyn_getLocalYGlobalXZOffsetFromParentGP (PREVIEW MANAGER 0x4025D888):
// UPGRADED: mods -- charrootdyn_getLocalYGlobalXZOffsetFromParentGP is hookable
inline void charrootdyn_getLocalYGlobalXZOffsetFromParentGP(uint8_t* out1, uint8_t* out2, uint8_t* quatData,
                                                            uint8_t* posData, ::manager::GeometryPointer* arg4) {
    AOM_MOD_HOOK(charrootdyn_getLocalYGlobalXZOffsetFromParentGP, out1, out2, quatData, posData, arg4);
    using namespace vu0;

    alignas(16) float inputPos[4] = {};
    alignas(16) float localXZ[4] = {};
    alignas(16) float geometryPointerPos[4] = {};
    alignas(16) float sp20[16] = {};
    alignas(16) float sp60[16] = {};
    uint8_t* const fwd = reinterpret_cast<uint8_t*>(sp20);
    uint8_t* const inv = reinterpret_cast<uint8_t*>(sp60);

    store(inputPos, load(posData));                        // 400ad88c lq v0,0(a3) / 400ad8b4 sq v0,0(sp)
    GetGeometryPointerPosition(geometryPointerPos, arg4);  // 400ad8bc

    vec4f vf12 = {};
    vf12.x = VF00.x + VF00.w;
    vf12.y = VF00.y + VF00.w;
    vf12.z = VF00.z + VF00.w;
    vec4f vf11 = load(quatData);  // 400ad8cc
    // 400ad8d0-400ad8d8 vmr32.w vf14/vf15/vf16,vf0 -> lane w ONLY (= vf0.x = 0).
    vec4f vf14 = {}, vf15 = {}, vf16 = {}, vf17 = {};
    vf14.w = VF00.x;
    vf15.w = VF00.x;
    vf16.w = VF00.x;
    vec4f ACC = vopmula(vf11, vf12);  // 400ad8dc
    vf11.x = ACC.x;
    vf11.y = ACC.y;
    vf11.z = ACC.z;
    vec4f vf10 = {};
    vf10.x = ACC.x + vf11.x * vf12.x;
    vf10.y = ACC.y + vf11.y * vf12.y;
    vf10.z = ACC.z + vf11.z * vf12.z;
    vec4f vf13 = {};
    vf13.x = vf11.x * vf10.x;
    vf13.y = vf11.y * vf10.y;
    vf13.z = vf11.z * vf10.z;
    ACC = vopmula(vf11, vf10);  // 400ad8ec
    vf15.x = ACC.x + vf10.x * vf11.w;
    vf15.y = ACC.y + vf10.y * vf11.w;
    vf15.z = ACC.z + vf10.z * vf11.w;
    vf16.x = ACC.x - vf10.x * vf11.w;
    vf16.y = ACC.y - vf10.y * vf11.w;
    vf16.z = ACC.z - vf10.z * vf11.w;
    ACC = vopmula(vf13, vf12);
    vf17.x = ACC.x + vf13.x * vf12.x;
    vf17.y = ACC.y + vf13.y * vf12.y;
    vf17.z = ACC.z + vf13.z * vf12.z;
    ACC = vopmula(vf15, vf12);
    vf15.x = ACC.x;
    vf15.y = ACC.y;
    vf15.z = ACC.z;
    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;
    // 400ad90c-400ad924: field-masked permutes -> vf14/vf15/vf16 = the ROWS of R(q).
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);
    store(fwd + 0, vf14);   // 400ad928
    store(fwd + 16, vf15);  // 400ad92c
    store(fwd + 32, vf16);  // 400ad930
    vec4f vf4 = load(geometryPointerPos);
    vf4 = vmove_w(vf4, VF00);
    store(fwd + 48, vf4);

    // ---- 400ad940-400ad9b8: inverse of the forward matrix -------------------------------------
    vec4f vf24 = load(fwd + 48);  // 400ad948 lqc2 vf24,48(a0)  (= (p,1))
    vec4f vf25 = {};
    vf25.x = VF00.x - VF00.w;
    vec4f vf28 = {};
    vf28.x = vf24.x * vf25.x;
    vf28.y = vf24.y * vf25.x;
    vf28.z = vf24.z * vf25.x;
    vf28.w = 0.0f;
    // 400ad958-400ad964: t0/t1/t2 = the three R rows as word quads; t3 = qmfc2 vf0 = (0,0,0,1.0f)
    vec4i t0 = load_i(fwd + 0);
    vec4i t1 = load_i(fwd + 16);
    vec4i t2 = load_i(fwd + 32);
    alignas(16) uint8_t vf0img[16];
    store(vf0img, VF00);
    vec4i t3 = load_i(vf0img);
    // 400ad968-400ad984: the R5900 4x4 word transpose.
    vec4i t4 = pextlw(t1, t0);
    vec4i t5 = pextuw(t1, t0);
    vec4i t6 = pextlw(t3, t2);
    vec4i t7 = pextuw(t3, t2);
    vec4i col0 = pcpyld(t6, t4);  // 400ad978 pcpyld t0,t6,t4
    vec4i col1 = pcpyud(t4, t6);  // 400ad97c pcpyud t1,t4,t6
    vec4i col2 = pcpyld(t7, t5);  // 400ad980 pcpyld t2,t7,t5
    alignas(16) uint8_t colimg[16];
    store_i(colimg, col0);
    vf24 = load(colimg);
    store_i(colimg, col1);
    vf25 = load(colimg);
    store_i(colimg, col2);
    vec4f vf26 = load(colimg);
    // 400ad994-400ad9a0: vf29 = R^T * (-p) with lane w from vf0*vf28.w.
    vec4f accT = vmulabc_x(vf24, vf28);
    accT = vmaddabc_y(accT, vf25, vf28);
    accT = vmaddabc_z(accT, vf26, vf28);
    vec4f vf29 = vmaddbc_w(accT, VF00, vf28);
    vf29.w = 0.0f;
    vf29.w = vf29.w + VF00.w;
    store(inv + 0, vf24);   // 400ad9ac
    store(inv + 16, vf25);  // 400ad9b0
    store(inv + 32, vf26);  // 400ad9b4
    store(inv + 48, vf29);  // 400ad9b8

    // 400ad9bc-400ad9e0: out1 = inverse(M) * input.
    vec4f vf8 = load(inputPos);
    vf14 = load(inv + 0);
    vf15 = load(inv + 16);
    vf16 = load(inv + 32);
    vf17 = load(inv + 48);
    vf10 = mat4_mul_vec4(vf14, vf15, vf16, vf17, vf8);
    store(out1, vf10);
    // 400ad9e4-400ad9ec: copy the full out1 quadword back into sp BEFORE any lane is cleared.
    store(localXZ, load(out1));
    // 400ad9f0-400ad9f8: out1 keeps lane Y only.
    *reinterpret_cast<float*>(out1 + 0) = 0.0f;
    *reinterpret_cast<float*>(out1 + 12) = 0.0f;
    *reinterpret_cast<float*>(out1 + 8) = 0.0f;
    // 400ad9fc-400ada00: sp keeps lanes X and Z (the local XZ) -- lanes W and Y cleared.
    localXZ[3] = 0.0f;
    localXZ[1] = 0.0f;

    // 400ada04-400ada28: out2 = M * (localX, 0, localZ, 0), then lane Y cleared.
    vf8 = load(localXZ);
    vf14 = load(fwd + 0);
    vf15 = load(fwd + 16);
    vf16 = load(fwd + 32);
    vf17 = load(fwd + 48);
    vf10 = mat4_mul_vec4(vf14, vf15, vf16, vf17, vf8);
    store(out2, vf10);
    *reinterpret_cast<float*>(out2 + 4) = 0.0f;  // 400ada2c
}

// Exact port of charrootdyn_getOffsetGlobalPos (PREVIEW MANAGER 0x4025DFE8):
// UPGRADED: mods -- charrootdyn_getOffsetGlobalPos is hookable
inline void charrootdyn_getOffsetGlobalPos(float* out, int32_t charClass_addrRaw, float offsetZ, float offsetX) {
    AOM_MOD_HOOK(charrootdyn_getOffsetGlobalPos, out, charClass_addrRaw, offsetZ, offsetX);
    ::manager::CharacterClass* const charClass_addr =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charClass_addrRaw));
    using namespace vu0;

    const ::manager::CharacterClass* charClass = charClass_addr;
    // MANAGER .bss scratch quadword at 0x403105d0 (reloc-verified, see note above).
    float* const glob = offsetGlobalPosScratch();

    alignas(16) float rotMat[16] = {};

    const int32_t quat_ptr = static_cast<const int32_t>(charClass->layout.quatPtr.addr);
    vec4f vf11 = load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(quat_ptr)));

    vec4f vf12 = {};
    vf12.x = VF00.x + VF00.w;
    vf12.y = VF00.y + VF00.w;
    vf12.z = VF00.z + VF00.w;
    // 400adffc-400ae004 vmr32.w vf14/vf15/vf16,vf0 -> lane w ONLY (= vf0.x = 0).
    vec4f vf14 = {}, vf15 = {}, vf16 = {}, vf17 = {};
    vf14.w = VF00.x;
    vf15.w = VF00.x;
    vf16.w = VF00.x;
    vec4f ACC = vopmula(vf11, vf12);  // 400ae008
    vf11.x = ACC.x;
    vf11.y = ACC.y;
    vf11.z = ACC.z;
    vec4f vf10 = {};
    vf10.x = ACC.x + vf11.x * vf12.x;
    vf10.y = ACC.y + vf11.y * vf12.y;
    vf10.z = ACC.z + vf11.z * vf12.z;
    vec4f vf13 = {};
    vf13.x = vf11.x * vf10.x;
    vf13.y = vf11.y * vf10.y;
    vf13.z = vf11.z * vf10.z;
    ACC = vopmula(vf11, vf10);  // 400ae018
    vf15.x = ACC.x + vf10.x * vf11.w;
    vf15.y = ACC.y + vf10.y * vf11.w;
    vf15.z = ACC.z + vf10.z * vf11.w;
    vf16.x = ACC.x - vf10.x * vf11.w;
    vf16.y = ACC.y - vf10.y * vf11.w;
    vf16.z = ACC.z - vf10.z * vf11.w;
    ACC = vopmula(vf13, vf12);
    vf17.x = ACC.x + vf13.x * vf12.x;
    vf17.y = ACC.y + vf13.y * vf12.y;
    vf17.z = ACC.z + vf13.z * vf12.z;
    ACC = vopmula(vf15, vf12);
    vf15.x = ACC.x;
    vf15.y = ACC.y;
    vf15.z = ACC.z;
    vf14.x = vf12.x - vf17.x;
    vf14.y = vf12.y - vf17.y;
    vf14.z = vf12.z - vf17.z;
    // 400ae038-400ae050: field-masked permutes -> vf14/vf15/vf16 = the ROWS of R(q).
    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);
    store(rotMat, vf14);       // 400ae054
    store(&rotMat[4], vf15);   // 400ae058
    store(&rotMat[8], vf16);   // 400ae05c
    store(&rotMat[12], VF00);  // 400ae064 sqc2 vf0

    // 400ae070-400ae078: stage the offset vector in the global scratch, reload the FULL quadword.
    glob[0] = offsetX;
    glob[2] = offsetZ;
    vec4f vf8 = load(glob);

    // 400ae07c-400ae098: vf10 = row0*vf8.x + row1*vf8.y + row2*vf8.z + row3*vf8.w
    vf14 = load(rotMat);
    vf15 = load(&rotMat[4]);
    vf16 = load(&rotMat[8]);
    vf17 = load(&rotMat[12]);
    vf10 = mat4_mul_vec4(vf14, vf15, vf16, vf17, vf8);

    store(reinterpret_cast<uint8_t*>(out), vf10);  // 400ae09c
}

// Exact port of charrootdyn_getForceNoLimitMode (RETAIL MANAGER 0x40263860)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025E0D0 -- mode 3 with no judge word; the preview record is retail's
// charrootdyn_getNoLimitMode
// UPGRADED: mods -- charrootdyn_getForceNoLimitMode is hookable
inline void charrootdyn_getForceNoLimitMode(uint32_t* result, uint8_t* charClass) {
    AOM_MOD_HOOK(charrootdyn_getForceNoLimitMode, result, charClass);
    result[2] = 0;
    result[0] = 3;
    result[1] = 0;
}

int32_t getAverageNormal(float* outNormal, uint8_t* outAvgQuads, uint8_t* srcQuat, float radiusX, float radiusY,
                         float radiusZ, uint8_t* centerPos, uint8_t* collisionDB, uint8_t* dirParams, uint8_t* plane);

extern "C" std::int64_t collisionSurfTypeExclude30CB(std::int32_t* entry, std::int32_t param);
