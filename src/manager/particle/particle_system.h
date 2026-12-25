int32_t get_main_particle_effect_lod_from_sheet(const SParticleSheetData* effectSheet);
GeoDispClass* GetGeoDispClass(int objPtr);
// ---------------------------------------------------------------------------

// Exact port of create_original_view_matrix (PREVIEW MANAGER 0x402DBA68)
// UPGRADED: mods -- create_original_view_matrix is hookable
inline void create_original_view_matrix(uint8_t* out, const float* eye, const float* dir, const float* up) {
    AOM_MOD_HOOK(create_original_view_matrix, out, eye, dir, up);
    ::kernel::iosSetCameraMatrix(reinterpret_cast<float*>(out), eye, dir, up);
}
inline int32_t CheckCollisionFinderAlive(int32_t* finder);
inline int ReleaseCollisionFinder(int* finder);
inline float* GetWindVector(float* outLength, int32_t windGeoPtr);
inline void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
inline void GetGeometryPointerQuaternion(float* out, ::manager::GeometryPointer* geo);
// INLINE-matching fwd decls (later in this file):
inline int32_t emitterStepCore(int32_t emitter, int32_t lodTable, int32_t entry, int32_t params, int32_t shouldStep);
inline void get_particle_parameter_blend_doit(float blendRatio, ParticleParameter* out, int64_t emitterClass,
                                              int64_t lodPtr, int32_t emitterIndex);
inline int testTriangleCollisionWithCallback(float* outPoint, const float* p0, const float* p1, uintptr_t collisionObj,
                                             int32_t mode, uint32_t triCallbackWord, uint32_t hitCallbackWord,
                                             uintptr_t callbackArg);
inline int32_t GetWaterSurfacePositionYExtend(float* out, const uint8_t* posQuad, int32_t groupId, int32_t mode,
                                              float rayStartY, float rayEndY, float minDepth);
inline int32_t ClipCollisionVariableXZSurfaceNoBottomCheck(int32_t workCtx, int32_t segment, int32_t collList,
                                                           int32_t params);
// Exact port of IsWaterSurfaceExistAround (RETAIL MANAGER 0x402AEA88)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A2270 -- passes a minimum depth (f13) to the triangle callback and
// requires the surface under the triangle
// UPGRADED: mods -- IsWaterSurfaceExistAround is hookable
inline int32_t IsWaterSurfaceExistAround(float* out, const uint8_t* posQuad, int32_t groupId, float radius,
                                         float minDepth) {
    AOM_MOD_HOOK(IsWaterSurfaceExistAround, out, posQuad, groupId, radius, minDepth);
    using namespace vu0;
    constexpr uint32_t kWaterYSentinelBits = 0x7f7fffffu;  // FLT_MAX, RETAIL .rodata 0x40328EC4
    constexpr uintptr_t kCallback = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::checkCollisionBoundsProximity);  // sect1 reloc target

    alignas(16)::manager::CollisionPoint sp0;
    alignas(16) std::uint8_t callbackRecord[0x28];
    alignas(16) float sp80[4];
    alignas(16) float sp90[16];
    int32_t& hitFlag = *reinterpret_cast<int32_t*>(callbackRecord);
    float& hitY = *reinterpret_cast<float*>(callbackRecord + 0x4);
    vec4f& posLocal = *reinterpret_cast<vec4f*>(callbackRecord + 0x10);
    vec4f& hitOut = *reinterpret_cast<vec4f*>(sp80);
    float* invM = sp90;
    vec4f& xformOut = *reinterpret_cast<vec4f*>(sp0.geometryPointer00.position);

    int32_t curObj = 0;
    bool triHit = false;  // v1
    std::memcpy(&posLocal, posQuad, 16);
    std::memcpy(&hitY, &kWaterYSentinelBits, 4);  // lwc1 f0 @0x400f22b8
    *reinterpret_cast<float*>(callbackRecord + 0x20) = radius;
    *reinterpret_cast<float*>(callbackRecord + 0x24) = minDepth;
    hitFlag = 0;

    int32_t groupObj = ::kernel::isysGroupForFirst(groupId);
    if (groupObj == 0) {
        if (hitFlag == 1)
            *out = hitY;
        return hitFlag;
    }

    while (groupObj != 0) {
        curObj = groupObj;
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(curObj)));
        if (lc->collisionEnable == 0) {
            groupObj = ::kernel::isysGroupForNext(groupObj);
            if (groupObj != 0)
                continue;
            break;
        }

        ::manager::LayoutClass* const lc2 =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(curObj)));
        const int32_t meshList = static_cast<int32_t>(lc2->collisionData.addr);
        // During a stage teardown the mesh is already gone and these resolve through page 0,
        // which the console reads as 0 (skip arm).
        ::manager::CollisionDbHeader* const meshData =
            ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(static_cast<uint32_t>(meshList))
                    ->header20.addr)));
        if (meshData->version < 2) {
            groupObj = ::kernel::isysGroupForNext(groupObj);
            if (groupObj != 0)
                continue;
            break;
        }
        if (static_cast<int32_t>(meshData->polygonCount) == 0) {
            groupObj = ::kernel::isysGroupForNext(groupObj);
            if (groupObj != 0)
                continue;
            break;
        }

        const int32_t hit = testTriangleCollisionWithCallback(
            reinterpret_cast<float*>(&hitOut), reinterpret_cast<const float*>(&posLocal),
            reinterpret_cast<const float*>(&posLocal), static_cast<uintptr_t>(static_cast<uint32_t>(curObj)), 1,
            static_cast<uint32_t>(kCallback), 0, reinterpret_cast<uintptr_t>(callbackRecord));
        // Only the callback writes sp+0x50; a non-zero return goes to the transform and ends the
        // walk (400f2354 / 400f2360 / 400f2428).
        if (hit != 0) {
            triHit = true;
            break;
        }

        groupObj = ::kernel::isysGroupForNext(groupObj);
    }

    if (triHit) {
        ::manager::LayoutClass* const lc3 =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(curObj)));
        const uintptr_t mtx = lc3->nodeMatrices2.addr;
        const ::kernel::Mat4* mp = reinterpret_cast<const ::kernel::Mat4*>(mtx);
        vec4f row0 = load(mp->m[0]);
        vec4f row1 = load(mp->m[1]);
        vec4f row2 = load(mp->m[2]);
        vec4f t = load(mp->m[3]);
        vec4f negT = {-t.x, -t.y, -t.z, 0.0f};        // vf28
        vec4f col0 = {row0.x, row1.x, row2.x, 0.0f};  // transposed
        vec4f col1 = {row0.y, row1.y, row2.y, 0.0f};
        vec4f col2 = {row0.z, row1.z, row2.z, 0.0f};
        vec4f acc = vmulabc_x(col0, negT);  // ACC = col0*(-t.x)
        acc = vmaddabc_y(acc, col1, negT);
        acc = vmaddabc_z(acc, col2, negT);
        vec4f row3 = acc;  // vmaddbc.w vf0*0
        row3.w = 1.0f;     // vsub.w + vadd.w vf0
        store(reinterpret_cast<uint8_t*>(invM), col0);
        store(reinterpret_cast<uint8_t*>(invM + 4), col1);
        store(reinterpret_cast<uint8_t*>(invM + 8), col2);
        store(reinterpret_cast<uint8_t*>(invM + 12), row3);

        // vf8 = lqc2 0(s0) with s0 = s3 = sp+0x80 (400f2374), the hit quad.
        vec4f vf8 = load(reinterpret_cast<const uint8_t*>(&hitOut));
        acc = vmulabc_x(col0, vf8);
        acc = vmaddabc_y(acc, col1, vf8);
        acc = vmaddabc_z(acc, col2, vf8);
        store(reinterpret_cast<uint8_t*>(&xformOut), vmaddbc_w(acc, row3, vf8));
        sp0.geometryPointer00.state = 10;
    }

    if (curObj != 0)
        ::kernel::isysGroupForExit(curObj);
    if (hitFlag == 1)
        *out = hitY;
    return hitFlag;
}

// Inline-latent fwd decls for symtab-absent helpers called below:
// int32-returning: the emitterStepCore caller gates anyValid on v0 after the jal.
inline int32_t stepParticle(int32_t particle, int32_t emitter, int32_t p3, int32_t p4, int32_t p5,
                            int32_t p6);  // 0x402B63D0
// Signature from the sole call site 0x40105924..0x4010593C in emitterStepCore: a0=freeNode (branch-in
// at 0x401058F0; fall-through zeroes a0 to skip), a1=caller sp vec, a2=s1=emitter, a3=s6=lodTable,
// t0=s5=entry, t1=s4=params.
inline void initSpawnedParticle(int32_t particle, const float* posOffset, int32_t emitter, int32_t lodTable,
                                int32_t entry,
                                int32_t params);  // 0x402B5B20
inline void particleWorldMatrixTransform(float* outMatrix, int32_t srcMatrix, const float* direction, int32_t a3,
                                         int32_t t0);  // 0x402BB720
inline void iosRotMatrixFromDirection(float* outMat, const float* fromDir, const float* toDir,
                                      int useAcos);  // 0x402AD6F0
// particleEmitterCollisionFull — symtab-absent callee invoked by particleEmitterCollisionRefresh mode==1 path (body below).
inline void particleEmitterCollisionFull(int32_t emitter, int32_t effect);                    // 0x402BADC8
inline int32_t ensureCollisionFinderAlive(int32_t finder);                                    // 0x402BAF40
inline int32_t CheckCollisionFinderAlive(int32_t* finder);                                    // 0x402A4BF8
inline uint32_t InitCollisionFinder(uint32_t* finder, uint32_t partition, int32_t capacity);  // 0x402A4940
inline void GetCollisionDB(int32_t* finder, uint32_t groupHandle, uint32_t unusedA2, float radius1, uint32_t vec1,
                           uint32_t vec2);  // 0x4029FC58
inline void AddCollisionDB(int32_t* finder, uint32_t groupHandle, uint32_t exceptObj, float radius1, uint32_t vec1,
                           uint32_t vec2);  // 0x4029FD80
inline int32_t radiate_particle_collision_check_ray(float* scratch, float* out, int32_t emitter,
                                                    float rayLength);                          // 0x402B9D40
inline float GetScreenRadiusParticle(const CameraContext* ctx, float distance, float radius);  // 0x402D9C60
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);           // 0x402AC758

// Exact port of get_particle_lod_base_size (PREVIEW MANAGER 0x402B9CC0)
// UPGRADED: mods -- get_particle_lod_base_size is hookable
inline float get_particle_lod_base_size(int32_t emitterRaw) {
    AOM_MOD_HOOK(get_particle_lod_base_size, emitterRaw);
    ::manager::ParticleEmitter* const emitter =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitterRaw));
    const CameraContext* ctx = iosgluGetCameraContext();
    const float dist = emitter->cameraDistance;
    return GetScreenRadiusParticle(ctx, dist, 1.0f);
}

// Exact port of get_world_matrixSR (PREVIEW MANAGER 0x402B9D18)
// UPGRADED: mods -- get_world_matrixSR is hookable
inline void get_world_matrixSR(float* out, const float* in, int32_t p3, int32_t p4) {
    AOM_MOD_HOOK(get_world_matrixSR, out, in, p3, p4);
    particleWorldMatrixTransform(out, p3 + 224, in, p3, p4);
}

// Exact port of particleWorldMatrixTransform (PREVIEW MANAGER 0x402BB720)
// Name invented: not in the binary
// UPGRADED: mods -- particleWorldMatrixTransform is hookable
// symtab-absent
inline void particleWorldMatrixTransform(float* outMatrix, int32_t srcMatrix, const float* direction, int32_t a3Raw,
                                         int32_t t0) {
    AOM_MOD_HOOK(particleWorldMatrixTransform, outMatrix, srcMatrix, direction, a3Raw, t0);
    ::manager::ParticleEffectLod* const lod =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(a3Raw));
    using namespace vu0;
    ::kernel::iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(outMatrix),  // 0x4010b744
                            *::kernel::ps2mem::ps2ptr<const ::kernel::Mat4>(static_cast<uint32_t>(srcMatrix)));

    uint8_t* const out = reinterpret_cast<uint8_t*>(outMatrix);
    if (lod->alignToDirection == 1) {                               // 0x4010b74c/764
        alignas(16) float m[16];                                    // sp+0..0x30
        iosRotMatrixFromDirection(m, ::ZUnitVector, direction, 1);  // 0x4010b76c
        const vec4f m0 = load(reinterpret_cast<const uint8_t*>(m));
        const vec4f m1 = load(reinterpret_cast<const uint8_t*>(m) + 0x10);
        const vec4f m2 = load(reinterpret_cast<const uint8_t*>(m) + 0x20);
        const vec4f m3 = load(reinterpret_cast<const uint8_t*>(m) + 0x30);
        for (int i = 0; i < 4; ++i) {  // vf24..vf27
            const vec4f r = load(out + i * 0x10);
            store(out + i * 0x10, mat4_mul_vec4(m0, m1, m2, m3, r));
        }
    }
    if (t0 != 1)
        return;                             // 0x4010b7e4
    const int32_t sel = lod->matrixSelect;  // 0x4010b7ec
    uint32_t tblMat;
    if (sel == 1) {                                     // bnel @0x4010b7f0
        tblMat = cell::manager::globalXformMatrix;      // sect13+0x2640
    } else if (sel == 2) {                              // 0x4010b808
        tblMat = cell::manager::particleCameraMatrixB;  // sect13+0x2680
    } else {
        return;
    }
    const uint8_t* const tm = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(tblMat));
    const vec4f m0 = load(tm);
    const vec4f m1 = load(tm + 0x10);
    const vec4f m2 = load(tm + 0x20);
    const vec4f m3 = load(tm + 0x30);
    for (int i = 0; i < 4; ++i) {  // vf24..vf27
        const vec4f r = load(out + i * 0x10);
        store(out + i * 0x10, mat4_mul_vec4(m0, m1, m2, m3, r));
    }
}

// Exact port of powParticleTicks (RETAIL MANAGER 0x402C8AC8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402BB198 -- N is the selected time step's frame count, through 0x40320588
// UPGRADED: mods -- powParticleTicks is hookable
// f12^N; the `mul.s f0,f0,f12` sits in the bne's delay slot, so it executes on every pass including the exit one.
inline float powParticleTicks(float base) {
    AOM_MOD_HOOK(powParticleTicks, base);
    float result = 1.0f;
    if (base == 1.0f)
        return result;
    const ::manager::ParticleStep* const step = ::kernel::ps2mem::ps2ptr<::manager::ParticleStep>(particleStepPtr());
    int32_t n = step->int0C;
    if (n <= 0)
        return result;  // blez @0x4010b1b4
    do {
        result *= base;  // delay @0x4010b1d8
    } while (--n != 0);
    return result;
}

// Inline-matching fwd decls of canonical inline bodies (for particleEmitterSetup below):
inline int64_t ClipCollisionDirect(int32_t* out, float* pos, float* ray,
                                   int32_t params);  // 0x402A9270
inline void SendDamageLetter(int32_t ownerObj, int32_t targetObj, int32_t damageDef,
                             const float* posData);  // 0x402DECA8
inline int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                           int32_t (*filterCb)(void*, void*),
                                           int32_t (*preCb)(void*, void*, void*, void*, float),
                                           int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                           void* userArg);                                      // 0x402A7D28
extern "C" int32_t aom_ccdrec_CollisionPlaneJudgeCallbackParticle(void* recDB, void* userArg);  // link_bridges.h
// Exact port of ensureCollisionFinderAlive (PREVIEW MANAGER 0x402BAF40)
// Name invented: not in the binary
// UPGRADED: mods -- ensureCollisionFinderAlive is hookable
// symtab-absent; Finder ensure-alive: returns 1 if CheckCollisionFinderAlive(finder)
// [jal reloc-NAMED 0x402A4BF8] or InitCollisionFinder(finder, rootPtn, 64) [reloc-NAMED
// 0x402A4940; a1 = &rootPtn, reloc-NAMED sym 2358, true cell 0x40032D38] succeeds, else 0.
inline int32_t ensureCollisionFinderAlive(int32_t finder) {
    AOM_MOD_HOOK(ensureCollisionFinderAlive, finder);
    if (CheckCollisionFinderAlive(::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(finder))) != 0) {
        return 1;  // 0x4010af60/78
    }
    const uint32_t r = InitCollisionFinder(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(finder)),
                                           static_cast<uint32_t>(::kernel::rootPtn), 64);  // 0x4010af68
    return (r != 0) ? 1 : 0;                                                               // 0x4010af70/78
}

// Exact port of particleEmitterCollisionFull (PREVIEW MANAGER 0x402BADC8)
// Name invented: not in the binary
// UPGRADED: mods -- particleEmitterCollisionFull is hookable
inline void particleEmitterCollisionFull(int32_t emitter, int32_t effectRaw) {
    AOM_MOD_HOOK(particleEmitterCollisionFull, emitter, effectRaw);
    ::manager::ParticleEmitter* const emitterObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitter));
    ::manager::ParticleEffect* const effect =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(effectRaw));
    using namespace vu0;
    const int32_t finder = emitter + offsetof(::manager::ParticleEmitter, collisionFinder);  // s5
    if (ensureCollisionFinderAlive(finder) != 1)
        return;                                        // 0x4010ae04/14
    const float scale = effect->hitRadius;             // f0
    const float invRate = effect->surfaceRayInterval;  // f21
    const float radius = effect->surfaceRayLength;     // f20
    const int32_t count = effect->surfaceRayCount;     // s4
    const vec4f vel = load(emitterObj->direction);     // s1 quad
    alignas(16) float step[4];                         // sp+16 (s3)
    vec4f v = vel;                                     // vmulbc.xyz.x @0x4010ae40
    v.x = vel.x * scale;
    v.y = vel.y * scale;
    v.z = vel.z * scale;
    store(reinterpret_cast<uint8_t*>(step), v);
    const vec4f pos = load(emitterObj->position);  // 0x4010ae4c
    // Low-4GB arena: end0 goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_end0 = ::kernel::ps2mem::createPartition(sizeof(float) * 4, 0x10);
    float* const end0 = reinterpret_cast<float*>(s_end0);
    vec4f e = pos;  // vadd.xyz @0x4010ae54
    e.x += v.x;
    e.y += v.y;
    e.z += v.z;
    store(reinterpret_cast<uint8_t*>(end0), e);
    const uint32_t end0Addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(end0));
    GetCollisionDB(reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(finder))),
                   reinterpret_cast<const uint32_t&>(particleCollisionGroup()), 0, radius, end0Addr,
                   end0Addr);  // 0x4010ae74
    if (count == 1)
        return;      // beq s4,s6 @0x4010ae7c
    vec4f sv = vel;  // vmulbc.xyz.x @0x4010ae90
    sv.x = vel.x * invRate;
    sv.y = vel.y * invRate;
    sv.z = vel.z * invRate;
    store(reinterpret_cast<uint8_t*>(step), sv);
    for (int32_t i = 1; i < count; ++i) {        // slt/beq @0x4010ae9c
        const float fi = static_cast<float>(i);  // mtc1/cvt @0x4010aeb0
        alignas(16) float scaled[4];             // sp+48 (s1)
        vec4f t = sv;                            // vmulbc.xyz.x @0x4010aec4
        t.x = sv.x * fi;
        t.y = sv.y * fi;
        t.z = sv.z * fi;
        store(reinterpret_cast<uint8_t*>(scaled), t);
        // Low-4GB arena: endI goes out as a 4-byte word.
        static thread_local const std::uintptr_t s_endI = ::kernel::ps2mem::createPartition(sizeof(float) * 4, 0x10);
        float* const endI = reinterpret_cast<float*>(s_endI);
        vec4f u = e;  // vadd.xyz @0x4010aed4
        u.x = e.x + t.x;
        u.y = e.y + t.y;
        u.z = e.z + t.z;
        store(reinterpret_cast<uint8_t*>(endI), u);
        const uint32_t endIAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(endI));
        AddCollisionDB(reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(finder))),
                       reinterpret_cast<const uint32_t&>(particleCollisionGroup()),  // reloaded per pass
                       0, radius, endIAddr, endIAddr);                               // 0x4010aef4
    }
}

// Exact port of radiate_particle_collision_check_ray (PREVIEW MANAGER 0x402B9D40)
// UPGRADED: mods -- radiate_particle_collision_check_ray is hookable
inline int32_t radiate_particle_collision_check_ray(float* scratch, float* out, int32_t emitterRaw, float rayLength) {
    AOM_MOD_HOOK(radiate_particle_collision_check_ray, scratch, out, emitterRaw, rayLength);
    ::manager::ParticleEmitter* const emitter =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitterRaw));
    using namespace vu0;
    const uint8_t* const pos = reinterpret_cast<const uint8_t*>(&emitter->position[0]);
    vec4f vel = load(emitter->direction);  // lqc2 vf5 @0x40109d58
    vec4f scaled = vel;                    // vmulbc.xyz.x vf5,vf5,vf6
    scaled.x = vel.x * rayLength;
    scaled.y = vel.y * rayLength;
    scaled.z = vel.z * rayLength;  // (w preserved)
    vec4f p = load(pos);           // lqc2 vf5 @0x40109d6c
    p.x += scaled.x;
    p.y += scaled.y;
    p.z += scaled.z;                            // vadd.xyz @0x40109d74
    store(reinterpret_cast<uint8_t*>(out), p);  // sqc2 @0x40109d78
    out[3] = 1.0f;                              // swc1 f0,12(a3) @0x40109d90
    return static_cast<int32_t>(
        ClipCollisionDirectCallBack(reinterpret_cast<int32_t*>(scratch),                  // a0 forwarded
                                    reinterpret_cast<float*>(const_cast<uint8_t*>(pos)),  // a1 = emitter+0x10
                                    out,                                                  // a2 = out
                                    particleCollisionGroup(),                             // a3
                                    nullptr, nullptr, nullptr,                            // t0/t1/t2 = 0
                                    &aom_ccdrec_CollisionPlaneJudgeCallbackParticle,      // t3
                                    nullptr));                                            // sw zero,0(sp)
}

// Exact port of particleEmitterSetup (PREVIEW MANAGER 0x402B6240)
// Name invented: not in the binary
// UPGRADED: mods -- particleEmitterSetup is hookable
inline void particleEmitterSetup(int32_t particle, int32_t lodTableRaw) {
    AOM_MOD_HOOK(particleEmitterSetup, particle, lodTableRaw);
    ::manager::ParticleEffectLod* const lodTable =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(lodTableRaw));
    const ParticleRecord* const rec = ::kernel::ps2mem::ps2ptr<ParticleRecord>(static_cast<std::uint32_t>(particle));
    extern int32_t DldSysUndefSymbol;
    if (particlePlayerObj() == 0)
        return;  // 0x40106248/5c
    const int32_t desc = static_cast<const int32_t>(lodTable->sheet.addr);
    if (desc == 0)
        return;                                                                                    // 0x40106268
    const int32_t slot = desc + static_cast<int32_t>(offsetof(SParticleSheetData, damageDefRef));  // 0x4010626c
    {
        const uint32_t flags = lodTable->sheet->damageDefRef;                   // 0x40106274
        const uint32_t backRef = flags & ::kernel::ps2mem::kBackRefOffsetMask;  // 0x4010627c
        int32_t imp = 0;
        if (backRef != 0) {  // 0x40106280
            imp = *::kernel::ps2mem::ps2ptr<const int32_t>(
                static_cast<uint32_t>(slot - static_cast<int32_t>(backRef)));  // 0x4010628c
        }
        int32_t elem = 0;
        if (imp != 0 && imp != static_cast<int32_t>(DldSysUndefSymbol)) {  // DldSysUndefSymbol
            const ::kernel::SheetHeader* const sheetHdr =
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(imp));  // 0x401062a8
            const int32_t idx = static_cast<int32_t>((flags >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                     ::kernel::ps2mem::kBackRefIndexMask);  // 0x401062a4/ac
            elem = static_cast<int32_t>(sheetHdr->dataAdrs) +
                   idx * static_cast<int32_t>(sheetHdr->type->recordSize);  // 0x401062b8/c0
        }
        if (elem == 0)
            return;  // beql 0x401062cc
    }
    alignas(16) float posA[4] = {                                                              // sp+0x60
                                 rec->spawnPos[0], rec->spawnPos[1], rec->spawnPos[2], 1.0f};  // 0x401062e0
    alignas(16) float posB[4];                                                                 // sp+0x50 (sd pair)
    std::memcpy(posB, posA, 16);
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(particlePlayerObj())));  // 0x40106308
    alignas(16) uint8_t hitOut[0x50];                                                    // sp+0
    const int64_t hit = ClipCollisionDirect(reinterpret_cast<int32_t*>(hitOut),
                                            reinterpret_cast<float*>(static_cast<uintptr_t>(static_cast<uint32_t>(
                                                static_cast<const int32_t>(lc->posPtr.addr)))),  // 0x40106314
                                            posB,
                                            particleCollisionGroup());  // sect6+0x70D4
    if (hit != 0)
        return;                             // bnel 0x40106328
    alignas(16) float letterQuad[4];        // sp+0x60 (re-staged)
    std::memcpy(letterQuad, rec->pos, 16);  // lq/sq 0x40106330/44
    letterQuad[3] = rec->size;              // 0x40106338/48
    const int32_t slot2 = static_cast<const int32_t>(lodTable->sheet.addr) +
                          static_cast<int32_t>(offsetof(SParticleSheetData, damageDefRef));  // 0x40106340/4c
    const uint32_t flags2 = lodTable->sheet->damageDefRef;                                   // 0x40106350
    const uint32_t backRef2 = flags2 & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t imp2 = 0;
    if (backRef2 != 0) {  // 0x40106358
        imp2 = *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(slot2 - static_cast<int32_t>(backRef2)));
    }
    int32_t elem2 = 0;                                                   // a2
    if (imp2 != 0 && imp2 != static_cast<int32_t>(DldSysUndefSymbol)) {  // 0x40106374
        const ::kernel::SheetHeader* const sheetHdr2 =
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(imp2));
        const int32_t idx2 = static_cast<int32_t>((flags2 >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                  ::kernel::ps2mem::kBackRefIndexMask);
        elem2 = static_cast<int32_t>(sheetHdr2->dataAdrs) +
                idx2 * static_cast<int32_t>(sheetHdr2->type->recordSize);  // 0x40106390/98
    }
    SendDamageLetter(0,                          // 0x401063a8 a0=0
                     ::info()->damageRecvGroup,  // 'info'+8
                     elem2, letterQuad);         // 0x401063b0
}

// Exact port of particleEmitterCollisionRefresh (RETAIL MANAGER 0x402C85B0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402BACB0 -- dt from the selected time step; emitter offsets moved
// UPGRADED: mods -- particleEmitterCollisionRefresh is hookable
inline void particleEmitterCollisionRefresh(int32_t emitter, int32_t effect) {
    AOM_MOD_HOOK(particleEmitterCollisionRefresh, emitter, effect);
    ::manager::ParticleEmitter* const emitterObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitter));
    ::manager::ParticleEffect* const effectObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(effect));
    const int32_t mode = effectObj->collisionMode;
    if (mode == 1) {
        particleEmitterCollisionFull(emitter, effect);
        return;
    }
    if (mode != 2)
        return;

    // Low-4GB arena: sp goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_sp = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 144, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_sp);
    std::uint8_t* const rayRecord = sp + 0x10;
    float* const hitPos = reinterpret_cast<float*>(sp + 0x50);
    const float curTime = emitterObj->surfaceRayTimer;
    if (curTime <= 0.0f) {
        const float rayLength = effectObj->surfaceRayLength;  // 0x4010ad24 (bc1f delay)
        const float invRate = effectObj->surfaceRayInterval;
        const float nextTimer = invRate / 30.0f;
        const int32_t hit = radiate_particle_collision_check_ray(reinterpret_cast<float*>(rayRecord),
                                                                 reinterpret_cast<float*>(sp), emitter, rayLength);
        emitterObj->surfaceHit = hit;
        if (hit == 1) {
            // Copy sp+80 → emitter+0xa0 (lq 80(sp) / sq 160(s1) @0x4010ad48/50)
            std::memcpy(emitterObj->surfaceHitPos, hitPos, 16);
            const float* plane =
                GetGeometryPointerSurfacePlane(reinterpret_cast<::manager::GeometryPointer*>(rayRecord));
            // Copy plane+0 → emitter+0xb0
            std::memcpy(emitterObj->surfacePlane, plane, 16);
        }
        emitterObj->surfaceRayTimer = nextTimer;
    } else {
        const float dt = ::kernel::ps2mem::ps2ptr<::manager::ParticleStep>(particleStepPtr())->float00;
        emitterObj->surfaceRayTimer = curTime - dt;
    }
}

// Per-particle step callees (inline-latent, symtab-absent):
inline float powParticleTicks(float param);  // 0x402BB198
inline int32_t moveParticleWithCollision(int32_t particle, int32_t emitter, int32_t p3, int32_t p4, int32_t p5,
                                         int32_t p6,
                                         const float* p7);                                   // 0x402B6B90
inline void particleEmitterSetup(int32_t particle, int32_t p2);                              // 0x402B6240
inline void reflectParticleAtYBounds(int32_t particle, int32_t p2, int32_t p3, int32_t p4);  // 0x402BB3E8
// moveParticleWithCollision callees (symtab-absent, UNPORTED — decl shape from the 0x40106BF0/0x40106C14
// and 0x40106C40 call sites; returns: integrateParticlePosition's v0 unread at both sites → void;
// testParticleCollision's v0 compared ==1 @0x40106C4C → int32_t):
inline void integrateParticlePosition(int32_t particle, const float* scratch, int32_t emitter, int32_t p6, int32_t p3,
                                      int32_t p4, int32_t p5);  // 0x402BB1E8
inline int32_t testParticleCollision(float* outPoint, float* outNormal, int32_t emitter, const float* prevPos,
                                     int32_t particle, int32_t p4);  // 0x402B6EF8
// testParticleCollision callees (symtab-absent, UNPORTED; shapes from its call sites — getCollisionHitPointNormal
// (out, normal, resultBlock) @0x40106f64/0x40107070; bootParticleHitEffects (out, normal,
// *(emitter+0x188)) @0x40107018/0x40107080, v0 unread → void):
inline void getCollisionHitPointNormal(float* outPoint, float* outNormal, const float* resultBlock);  // 0x402BB558
inline void bootParticleHitEffects(float* outPoint, float* outNormal, int32_t p3);                    // 0x402B70B8
// Inline-matching fwd decls of canonical bodies used by testParticleCollision:
inline int32_t* ClipCollisionFinder(void* outHit, const void* startPos, const void* endPos,
                                    int32_t* finder);  // 0x402A0AF8
inline int GetCrossPositionPlaneLine(vu0::vec4f* out, const vu0::vec4f& plane, const vu0::vec4f& lineStart,
                                     const vu0::vec4f& lineEnd);  // 0x402AE808

// Spawn callees (symtab-absent; R_MIPS_26 truetargets from MANAGER.XFF; bodies below):
inline void particleEmitterVelocitySetup(int32_t particle, float* outDir, float* outSpeed, int32_t emitter,
                                         int32_t entry, int32_t params);  // 0x402BAF90
inline void randomizeParticleXY(int32_t particle, int32_t params, int32_t force);
inline void snapParticleToWaterSurface(int32_t particle, int32_t emitter, int32_t lodTable);  // 0x402BB158

// Exact port of particleEmitterVelocitySetup (PREVIEW MANAGER 0x402BAF90)
// Name invented: not in the binary
// UPGRADED: mods -- particleEmitterVelocitySetup is hookable
// t0 (the caller's entry) is set by the caller and never read; the parameters arrive in t1.
inline void particleEmitterVelocitySetup(int32_t particle, float* outDir, float* outSpeed, int32_t emitterRaw,
                                         int32_t entry, int32_t params) {
    AOM_MOD_HOOK(particleEmitterVelocitySetup, particle, outDir, outSpeed, emitterRaw, entry, params);
    ::manager::ParticleEmitter* const emitter =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitterRaw));
    ParticleRecord* const rec = ::kernel::ps2mem::ps2ptr<ParticleRecord>(static_cast<std::uint32_t>(particle));
    const ParticleParameter* const prm =
        ::kernel::ps2mem::ps2ptr<const ParticleParameter>(static_cast<std::uint32_t>(params));
    using namespace vu0;
    alignas(16) float rnd[4];                             // sp+0
    ::kernel::iosGetRandomVector(rnd);                    // 0x4010afc0
    const float spread = prm->dirSpread;                  // f0
    const float half = spread * 0.5f;                     // 0x3f000000 @0x4010afe4
    rnd[0] = rnd[0] * spread - half;                      // f3
    rnd[1] = rnd[1] * spread - half;                      // f2
    rnd[2] = rnd[2] * spread - half;                      // f1
    const float dirScale = prm->radiateRangeCoefficient;  // f5
    const vec4f base = load(emitter->direction);          // lqc2 @0x4010b018
    vec4f d = base;                                       // vmulbc.xyz.x
    d.x = base.x * dirScale;
    d.y = base.y * dirScale;
    d.z = base.z * dirScale;
    d.x += rnd[0];
    d.y += rnd[1];
    d.z += rnd[2];  // vadd.xyz @0x4010b030
    // normalize xyz (vmul.xyz square / ACC.w sum / vrsqrt / vmulq @0x4010b03c..54)
    const float len2 = d.x * d.x + d.y * d.y + d.z * d.z;
    const float invLen = ::vu0::vrsqrt(1.0f, len2);  // vrsqrt Q,vf0w/vf7w
    d.x *= invLen;
    d.y *= invLen;
    d.z *= invLen;
    store(reinterpret_cast<uint8_t*>(outDir), d);  // sqc2 @0x4010b058
    const float r = ::kernel::iosGetRandom();      // 0x4010b05c
    const float speed = prm->speed + prm->speedRandom * r;
    *outSpeed = speed;  // swc1 @0x4010b078
    vec4f v = d;        // vmulbc.xyz.x @0x4010b088
    v.x = d.x * speed;
    v.y = d.y * speed;
    v.z = d.z * speed;
    store(rec->velocity, v);
    const float gate = prm->accelSwitchTime;  // f2
    if (gate <= 0.0f) {                       // c.ole.s / bc1f
        const float s = prm->accel;           // 0x4010b0a4
        vec4f w = d;                          // vmulbc.xyz.x
        w.x = d.x * s;
        w.y = d.y * s;
        w.z = d.z * s;
        store(rec->accel, w);
    } else {
        std::memcpy(rec->accel, outDir, 16);  // lq/sq @0x4010b0c8
    }
}

// Exact port of randomizeParticleXY (RETAIL MANAGER 0x402C89F0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402BB0F0 -- re-rolls only while dt is positive, or when forced
// UPGRADED: mods -- randomizeParticleXY is hookable
inline void randomizeParticleXY(int32_t particle, int32_t params, int32_t force) {
    AOM_MOD_HOOK(randomizeParticleXY, particle, params, force);
    if (!(0.0f < ::kernel::ps2mem::ps2ptr<::manager::ParticleStep>(particleStepPtr())->float00) && force != 1)
        return;
    const ParticleParameter* const prm =
        ::kernel::ps2mem::ps2ptr<const ParticleParameter>(static_cast<std::uint32_t>(params));
    ParticleRecord* const rec = ::kernel::ps2mem::ps2ptr<ParticleRecord>(static_cast<std::uint32_t>(particle));
    const float r1 = ::kernel::iosGetRandom();
    rec->orientDir[0] = prm->axisXY + prm->axisXYRandom * r1;
    const float r2 = ::kernel::iosGetRandom();
    rec->orientDir[2] = 0.0f;
    rec->orientDir[3] = 0.0f;
    rec->orientDir[1] = prm->axisXY + prm->axisXYRandom * r2;
}

// Exact port of snapParticleToWaterSurface (PREVIEW MANAGER 0x402BB158)
// Name invented: not in the binary
// UPGRADED: mods -- snapParticleToWaterSurface is hookable
inline void snapParticleToWaterSurface(int32_t particle, int32_t emitterRaw, int32_t lodTableRaw) {
    AOM_MOD_HOOK(snapParticleToWaterSurface, particle, emitterRaw, lodTableRaw);
    ::manager::ParticleEmitter* const emitter =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitterRaw));
    ::manager::ParticleEffectLod* const lodTable =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(lodTableRaw));
    const int32_t mode = lodTable->heightSnapMode;
    float* const dst = &::kernel::ps2mem::ps2ptr<ParticleRecord>(static_cast<std::uint32_t>(particle))->pos[1];
    if (mode == ::manager::kParticleHeightSnapWater) {
        *dst = emitter->waterSurfaceY;
    } else if (mode == ::manager::kParticleHeightSnapCamera) {
        *dst = particleCameraDepth();
    }
}

// Exact port of initSpawnedParticle (RETAIL MANAGER 0x402C3358)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B5B20 -- forces randomizeParticleXY; emitter offsets moved
// UPGRADED: mods -- initSpawnedParticle is hookable
inline void initSpawnedParticle(int32_t particle, const float* posOffset, int32_t emitter, int32_t lodTable,
                                int32_t entry, int32_t params) {
    AOM_MOD_HOOK(initSpawnedParticle, particle, posOffset, emitter, lodTable, entry, params);
    ::manager::ParticleEmitter* const emitterObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitter));
    ::manager::ParticleEffectLod* const lodTableObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(lodTable));
    ::manager::ParticleEffect* const entryObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(entry));
    using namespace vu0;
    ParticleRecord* const rec = ::kernel::ps2mem::ps2ptr<ParticleRecord>(static_cast<uint32_t>(particle));
    const ParticleParameter* const ft =
        ::kernel::ps2mem::ps2ptr<const ParticleParameter>(static_cast<std::uint32_t>(params));
    const ParticleEffect* const ent = entryObj;
    const ParticleEffectLod* const lt = lodTableObj;
    const ParticleEmitter* const em = emitterObj;

    alignas(16) float dirVec[4];  // sp+0x00: filled by particleEmitterVelocitySetup, read by dirType==2 path
    alignas(16) float offVec[4];  // sp+0x10: random spawn offset
    alignas(16) float speed[4];   // sp+0x20: [0] init 0.0 (swc1 f20,32(sp) in prologue delay slot)
    speed[0] = 0.0f;

    // 0x40105B60: life = ft->life + ft->lifeRandom*rand; +0x44 = 0
    {
        const float r = ::kernel::iosGetRandom();
        rec->age = 0.0f;                            // +0x44
        rec->life = ft->life + ft->lifeRandom * r;  // +0x40 (life)
    }

    // 0x40105B84: entry mode 1/3 -> pos quad = emitter+0x10; +0x48 = lt+0xA4 + rand*lt+0xA8
    if (ent->attachMode == ::manager::kParticleAttachSpawnAtEmitter ||
        ent->attachMode == ::manager::kParticleAttachSpawnAndFollow) {
        std::memcpy(rec->pos, emitterObj->position,
                    16);  // lq/sq @0x40105B98
        const float r = ::kernel::iosGetRandom();
        rec->followRate = lt->followRate + r * lt->followRateRandom;  // +0x48
    } else {
        // 0x40105BC0: pos.xyz = lerp(emitter+0x10, emitter+0x40, rand); w = (emitter+0x10).w; +0x48 = 0
        // vsubbc.w.x vf8,vf0,vf7 (1-t) + vmulabc.xyz.x + vmaddbc.xyz.w
        const float t = ::kernel::iosGetRandom();
        vec4f a = load(emitterObj->position);
        vec4f b = load(emitterObj->prevPosition);
        const float omt = 1.0f - t;
        vec4f out = {a.x * t + b.x * omt, a.y * t + b.y * omt, a.z * t + b.z * omt, a.w};
        store(rec->pos, out);
        rec->followRate = 0.0f;  // +0x48
    }

    // 0x40105BF4: pos.y += ft->spawnHeight; pos.xyz += sp.xyz (vadd.xyz)
    rec->pos[1] += ft->spawnHeight;
    store(rec->pos, vadd_xyz(load(rec->pos), load(posOffset)));

    // 0x40105C14: entry+0xB8 != 0 -> random spawn offset, sign-flipped per-axis at rand <= 0.5
    if (ent->spawnOffsetOn != 0) {
        float r = ::kernel::iosGetRandom();
        offVec[0] = ft->spawnOffsetX + r * ft->spawnOffsetRandomX;  // ft+0x124 + rand*ft+0xC0
        r = ::kernel::iosGetRandom();
        offVec[1] = ft->spawnOffsetY + r * ft->spawnOffsetRandomY;  // ft+0x128 + rand*ft+0xC4
        r = ::kernel::iosGetRandom();
        offVec[3] = 0.0f;                                           // sw zero,28(sp) @0x40105C6C
        offVec[2] = ft->spawnOffsetZ + r * ft->spawnOffsetRandomZ;  // ft+0x12C + rand*ft+0xC8
        r = ::kernel::iosGetRandom();
        if (r <= 0.5f)
            offVec[0] = -offVec[0];  // c.ole.s @0x40105C7C
        r = ::kernel::iosGetRandom();
        if (r <= 0.5f)
            offVec[1] = -offVec[1];
        r = ::kernel::iosGetRandom();
        if (r <= 0.5f)
            offVec[2] = -offVec[2];
        store(rec->pos, vadd_xyz(load(rec->pos), load(offVec)));  // vadd.xyz @0x40105CD4
    }

    // 0x40105CF0
    particleEmitterVelocitySetup(particle, dirVec, speed, emitter, entry, params);

    // 0x40105CF8..0x40105E68: ramp parameters, one iosGetRandom per pair
    float r = ::kernel::iosGetRandom();
    rec->emitterVelocityInherit =
        ft->emitterVelocityInherit + r * ft->emitterVelocityInheritRandom;  // +0x88 = ft+0x4C + rand*ft+0x154
    r = ::kernel::iosGetRandom();
    rec->gravity = ft->gravity + r * ft->gravityRandom;  // +0x8C = ft+0x50 + rand*ft+0x158
    r = ::kernel::iosGetRandom();
    rec->alpha = ft->alpha + ft->alphaRandom * r;  // +0x54 = ft+0x110 + ft+0x114*rand
    r = ::kernel::iosGetRandom();
    rec->fadeInTime = ft->fadeInTime + ft->fadeInTimeRandom * r;  // +0x58 = ft+0x20 + ft+0x24*rand
    r = ::kernel::iosGetRandom();
    {
        const float life = rec->life;                                            // lwc1 f4,64(s0)
        const float x = ft->fadeOutTime + ft->fadeOutTimeRandom * r;             // ft+0x28 + ft+0x2C*rand
        rec->fadeOutStart = life - x;                                            // +0x5C
        rec->invFadeInTime = ::vu0::ps2_div(1.0f, rec->fadeInTime);              // +0x60 = 1/(+0x58)
        rec->invFadeOutTime = ::vu0::ps2_div(1.0f, (life - rec->fadeOutStart));  // +0x64 (kept unfused: life-(life-x))
    }
    r = ::kernel::iosGetRandom();
    rec->size = ft->size + ft->sizeRandom * r;  // +0x4C = ft+0x54 + ft+0x58*rand
    r = ::kernel::iosGetRandom();
    rec->sizeVelocity = ft->sizeVelocity + ft->sizeVelocityRandom * r;  // +0x50 = ft+0x5C + ft+0x60*rand
    r = ::kernel::iosGetRandom();
    rec->colorR = ft->colorR + ft->colorRRandom * r;  // +0x68 = ft+0x78 + ft+0x7C*rand
    r = ::kernel::iosGetRandom();
    rec->colorRVelocity = ft->colorRVelocity + ft->colorRVelocityRandom * r;  // +0x6C = ft+0x80 + ft+0x84*rand
    r = ::kernel::iosGetRandom();
    rec->colorG = ft->colorG + ft->colorGRandom * r;  // +0x70 = ft+0x90 + ft+0x94*rand
    r = ::kernel::iosGetRandom();
    rec->colorGVelocity = ft->colorGVelocity + ft->colorGVelocityRandom * r;  // +0x74 = ft+0x98 + ft+0x9C*rand
    r = ::kernel::iosGetRandom();
    rec->colorB = ft->colorB + ft->colorBRandom * r;  // +0x78 = ft+0xA8 + ft+0xAC*rand
    r = ::kernel::iosGetRandom();
    rec->colorBVelocity = ft->colorBVelocity + ft->colorBVelocityRandom * r;  // +0x7C = ft+0xB0 + ft+0xB4*rand

    // 0x40105E6C: entry+0xC8 rotation flag
    if (ent->orbitMode == ::manager::kParticleOrbitNone) {
        rec->orbitSpeed = 0.0f;  // +0x80
        rec->unused_84 = 0.0f;   // +0x84 @0x40105ED4
    } else {
        r = ::kernel::iosGetRandom();
        rec->orbitSpeed = ft->orbitSpeed + ft->orbitSpeedRandom * r;  // +0x80 = ft+0xCC + ft+0xD0*rand
        if (ent->orbitMode == ::manager::kParticleOrbitRandomDir) {
            r = ::kernel::iosGetRandom();
            if (0.5f <= r)
                rec->orbitSpeed = -rec->orbitSpeed;  // c.ole.s @0x40105EBC
        }
        rec->unused_84 = 0.0f;  // +0x84 (all paths)
    }

    // 0x40105ED8: lodTable+0x120 >= 2 -> angular velocity (slti 2 / sltiu 1 pair)
    if (lt->cellTotal >= 2) {
        r = ::kernel::iosGetRandom();
        rec->atlasCellVelocity = lt->cellRate + r * lt->cellRateRandom;  // +0x94 = lt+0x90 + rand*lt+0x94
        if (lt->cellRandomDir == 1) {                                    // lt+0x88
            r = ::kernel::iosGetRandom();
            if (0.5f <= r)
                rec->atlasCellVelocity = -rec->atlasCellVelocity;  // c.ole.s @0x40105F28
        }
        if (lt->cellRandomStart == 1) {  // lt+0x84
            r = ::kernel::iosGetRandom();
            rec->atlasCell = r * lt->cellTotalF;      // +0x90 = rand * lt+0x124
        } else if (0.0f <= rec->atlasCellVelocity) {  // c.ole.s @0x40105F6C
            rec->atlasCell = 0.0f;
        } else {
            constexpr uint32_t kSmallBits = 0x3c23d70au;  // 0.01f bit-exact
            float small;
            std::memcpy(&small, &kSmallBits, 4);
            rec->atlasCell = lt->cellTotalF - small;  // +0x90 = lt+0x124 - 0.01
        }
    } else {
        rec->atlasCell = 0.0f;          // +0x90 (bnel delay @0x40105EEC)
        rec->atlasCellVelocity = 0.0f;  // +0x94 @0x40105F98
    }

    // 0x40105F9C: direction type = entry+0xC
    const int32_t dirType = ent->orientType;
    if (dirType == ::manager::kParticleOrientNone) {
        rec->rotate.angle = 0.0f;
        rec->rotate.angularVelocity = 0.0f;
        rec->rotate.spinSign = 0.0f;  // +0x98..+0xA0
        __debugbreak();               // break @0x40105FB4
        rec->collided = 0;            // +0xA4
    } else if (dirType == ::manager::kParticleOrientRotate || dirType == ::manager::kParticleOrientRotateXY) {
        // 0x40105FD0: emission angle by entry+0x164
        float ang;
        const int32_t angMode = ent->angleMode;
        if (angMode == 1) {
            constexpr uint32_t kTwoPiBits = 0x40c90fdau;  // 2*pi, 1 ULP BELOW (float)(2*M_PI)
            float twoPi;
            std::memcpy(&twoPi, &kTwoPiBits, 4);
            ang = ::kernel::iosGetRandom() * twoPi;
        } else if (angMode == 0) {
            ang = ft->startAngle;  // params+0x148
        } else {
            ang = em->cameraAngle;  // bnel delay
        }
        rec->rotate.angle = ang;  // +0x98
        r = ::kernel::iosGetRandom();
        rec->rotate.spinSign = 1.0f;                                                          // +0xA0
        rec->rotate.angularVelocity = ft->rotationVelocity + ft->rotationVelocityRandom * r;  // ft+0xDC + ft+0xE0*rand
        r = ::kernel::iosGetRandom();
        if (r <= 0.5f) {  // c.ole.s @0x40106038
            rec->rotate.angularVelocity = -rec->rotate.angularVelocity;
            rec->rotate.spinSign = -rec->rotate.spinSign;
        }
        const int32_t dt2 = ent->orientType;  // reload @0x4010605C
        if (dt2 == ::manager::kParticleOrientRotate) {
            if (ent->randomAxis == 1) {  // entry+0x18C
                // 0x40106078: random unit direction into +0x30
                rec->orientDir[0] = ::kernel::iosGetRandom() - 0.5f;
                rec->orientDir[1] = ::kernel::iosGetRandom() - 0.5f;
                r = ::kernel::iosGetRandom();
                rec->orientDir[3] = 0.0f;  // +0x3C
                rec->orientDir[2] = r - 0.5f;
                // VU0 normalize .xyz: vmul.xyz + vf0.w-broadcast madd chain + vrsqrt + vmulq.xyz
                vec4f v = load(rec->orientDir);
                const float len2 = v.x * v.x + v.y * v.y + v.z * v.z;
                const float inv = (len2 > 0.0f) ? (::vu0::vrsqrt(1.0f, len2)) : 0.0f;
                v.x *= inv;
                v.y *= inv;
                v.z *= inv;
                store(rec->orientDir, v);
                rec->collided = 0;  // +0xA4 @0x401060D0
            } else {
                std::memcpy(rec->orientDir, ::ZUnitVector, 16);  // lq/sq
                rec->collided = 0;                               // +0xA4 @0x401061F8
            }
        } else if (dt2 == ::manager::kParticleOrientRotateXY) {
            randomizeParticleXY(particle, params, 1);
            rec->collided = 0;
        } else {
            __debugbreak();  // break @0x40106108 (guarded-unreachable)
            rec->collided = 0;
        }
    } else if (dirType == ::manager::kParticleOrientTrail) {
        r = ::kernel::iosGetRandom();
        rec->trail.length = ft->trailLength + ft->trailLengthRandom * r;  // ft+0xF8 + ft+0xFC*rand
        r = ::kernel::iosGetRandom();
        rec->trail.restartAge = 0.0f;                                                 // +0xA0 @0x4010614C
        rec->trail.lengthVelocity = ft->trailVelocity + ft->trailVelocityRandom * r;  // ft+0x100 + ft+0x104*rand
        constexpr uint32_t kNegSmallBits = 0xbba3d70au;                               // -0.005f bit-exact
        constexpr uint32_t kPosSmallBits = 0x3ba3d70au;                               //  0.005f bit-exact
        float negSmall;
        std::memcpy(&negSmall, &kNegSmallBits, 4);
        float posSmall;
        std::memcpy(&posSmall, &kPosSmallBits, 4);
        bool copyVel;
        if (speed[0] < 0.0f)
            copyVel = (speed[0] < negSmall);  // c.olt.s @0x4010615C/0x40106174
        else
            copyVel = (posSmall < speed[0]);  // c.olt.s @0x40106194
        if (copyVel) {
            std::memcpy(rec->orientDir, rec->velocity, 16);  // +0x30 = quad at +0x10 (lq/sq)
        } else {
            // 0x401061BC: +0x30 = dirVec * 0.005 (vmulbc.xyz.x; w lane preserved)
            vec4f v = load(dirVec);
            vec4f out = {v.x * posSmall, v.y * posSmall, v.z * posSmall, v.w};
            store(rec->orientDir, out);
        }
        rec->collided = 0;  // +0xA4
    } else if (dirType == ::manager::kParticleOrientPoint) {
        rec->spawnPos[0] = rec->pos[0];  // +0x98 = pos.x @0x401061E0
        rec->spawnPos[1] = rec->pos[1];
        rec->spawnPos[2] = rec->pos[2];
        rec->collided = 0;  // +0xA4 @0x401061F8
    } else {
        rec->collided = 0;  // +0xA4 (bnel delay @0x401061DC)
    }

    // 0x401061FC tail
    particleEmitterSetup(particle, lodTable);
    snapParticleToWaterSurface(particle, emitter, lodTable);
}

// Exact port of stepParticle (RETAIL MANAGER 0x402C3C08)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B63D0 -- dt from the selected time step; no spin re-roll while it is not positive
// UPGRADED: mods -- stepParticle is hookable
// p6 (t1) is the emitter step's frame+16, whose +16 is the relative motion matrix. Returns 1
// when the particle expired or moveParticleWithCollision retired it.
inline int32_t stepParticle(int32_t particle, int32_t emitter, int32_t p3, int32_t p4, int32_t p5, int32_t p6) {
    AOM_MOD_HOOK(stepParticle, particle, emitter, p3, p4, p5, p6);
    ::manager::ParticleEmitter* const emitterObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitter));
    using namespace vu0;
    namespace pm = ::kernel::ps2mem;
    const uint32_t p = static_cast<uint32_t>(particle);
    ParticleRecord* const rec = pm::ps2ptr<ParticleRecord>(p);
    ::manager::ParticleEffectLod* const lt =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(p3));
    ::manager::ParticleEffect* const entry =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(p4));
    const ParticleParameter* const prm = pm::ps2ptr<const ParticleParameter>(static_cast<uint32_t>(p5));
    const float* const dtp = &pm::ps2ptr<::manager::ParticleStep>(particleStepPtr())->float00;

    const float age = rec->age + *dtp;
    rec->age = age;
    if (rec->life < age) {  // expired
        rec->life = 0.0f;
        if (p == 0)
            return 1;
        // Unlink from the emitter list {count +0x124, head +0x128, tail +0x12C}.
        ParticleList* const list = &emitterObj->particles;
        uint32_t prev = 0, node = list->head.addr;
        bool found = false;
        while (node != 0) {
            if (node == p) {
                found = true;
                break;
            }
            prev = node;
            node = pm::ps2ptr<ParticleRecord>(node)->next.addr;
        }
        if (!found)
            return 1;
        if (prev != 0)
            pm::ps2ptr<ParticleRecord>(prev)->next = rec->next;
        if (list->head.addr == p)
            list->head = rec->next;
        if (list->tail.addr == p)
            list->tail.addr = prev;
        list->count = list->count - 1;
        // Push on the free pool tail (sect13+0x2620).
        ParticleList* const pool = particleFreePool();
        if (pool->tail.addr != 0)
            pool->tail->next.addr = p;
        else
            pool->head.addr = p;
        rec->next.addr = 0;
        pool->tail.addr = p;
        pool->count = pool->count + 1;
        return 1;
    }

    const int32_t mode = entry->attachMode;
    if (static_cast<uint32_t>(mode - 2) < 2u) {  // follow the emitter
        const float* const m = pm::ps2ptr<float>(static_cast<uint32_t>(p6) + 0x10u);
        {
            float* const v = rec->pos;
            const vec4f in = load(v);
            vec4f acc = vmulabc_x(load(m + 0), in);
            acc = vmaddabc_y(acc, load(m + 4), in);
            acc = vmaddabc_z(acc, load(m + 8), in);
            store(v, vmaddbc_w(acc, load(m + 12), in));
        }
        {
            float* const v = rec->velocity;
            const vec4f in = load(v);
            vec4f acc = vmulabc_x(load(m + 0), in);
            acc = vmaddabc_y(acc, load(m + 4), in);
            acc = vmaddabc_z(acc, load(m + 8), in);
            store(v, vmaddbc_w(acc, load(m + 12), in));
        }
        {
            float* const v = rec->accel;
            const vec4f in = load(v);
            vec4f acc = vmulabc_x(load(m + 0), in);
            acc = vmaddabc_y(acc, load(m + 4), in);
            acc = vmaddabc_z(acc, load(m + 8), in);
            store(v, vmaddbc_w(acc, load(m + 12), in));
        }
        if (entry->orientType == ::manager::kParticleOrientTrail) {
            float* const v = rec->orientDir;
            const vec4f in = load(v);
            vec4f acc = vmulabc_x(load(m + 0), in);
            acc = vmaddabc_y(acc, load(m + 4), in);
            acc = vmaddabc_z(acc, load(m + 8), in);
            store(v, vmaddbc_w(acc, load(m + 12), in));
        }
    }

    alignas(16) float stepParams[9] = {};
    const float t40 = prm->accelSwitchTime;
    if (t40 <= 0.0f) {
        std::memcpy(stepParams, rec->accel, 16);
        stepParams[4] = prm->velocityDamp;
    } else {
        const float k = (age < t40) ? prm->accel : prm->accelLate;
        stepParams[0] = rec->accel[0] * k;
        stepParams[1] = rec->accel[1] * k;
        stepParams[2] = rec->accel[2] * k;
        stepParams[3] = rec->accel[3];
        stepParams[4] = (age < t40) ? prm->velocityDamp : prm->velocityDampLate;
    }
    const float sizeSwitchTime = prm->sizeSwitchTime;
    const bool early6c = (sizeSwitchTime <= 0.0f) || (age < sizeSwitchTime);
    stepParams[5] = early6c ? prm->sizeAccel : prm->sizeAccelLate;
    stepParams[6] = early6c ? prm->sizeDamp : prm->sizeDampLate;
    const float rotationSwitchTime = prm->rotationSwitchTime;
    const bool earlyEc = (rotationSwitchTime <= 0.0f) || (age < rotationSwitchTime);
    stepParams[7] = rec->rotate.spinSign * (earlyEc ? prm->rotationAccel : prm->rotationAccelLate);
    stepParams[8] = earlyEc ? prm->rotationDamp : prm->rotationDampLate;

    {  // size += size velocity * dt (>= 0); size velocity += sp[5]*dt, then damped
        const float v = rec->sizeVelocity;
        float s = rec->size + v * *dtp;
        rec->size = s;
        if (s < 0.0f)
            rec->size = 0.0f;
        rec->sizeVelocity = v + stepParams[5] * *dtp;
        const float d = powParticleTicks(stepParams[6]);
        rec->sizeVelocity = rec->sizeVelocity * d;
    }
    if (moveParticleWithCollision(particle, emitter, p3, p4, p5, p6, stepParams) == 1)
        return 1;

    {  // velocity += (accel.x, accel.y - gravity(+0x8C), accel.z) * dt, then damped
        const float ax = stepParams[0] * *dtp;
        const float vx = rec->velocity[0] + ax;
        const float ay = stepParams[1] - rec->gravity;
        rec->velocity[0] = vx;
        rec->velocity[1] = rec->velocity[1] + ay * *dtp;
        rec->velocity[2] = rec->velocity[2] + stepParams[2] * *dtp;
        const float d = powParticleTicks(stepParams[4]);
        if (!(d == 1.0f)) {
            rec->velocity[0] *= d;
            rec->velocity[1] *= d;
            rec->velocity[2] *= d;
        }
    }
    // Three colour channels: value += rate*dt clamped to [0, 1]; rate += params accel*dt, damped.
    struct Channel {
        float ParticleRecord::* value;
        float ParticleRecord::* rate;
        float ParticleParameter::* accel;
        float ParticleParameter::* damp;
    };
    const Channel chan[3] = {{&ParticleRecord::colorR, &ParticleRecord::colorRVelocity, &ParticleParameter::colorRAccel,
                              &ParticleParameter::colorRDamp},
                             {&ParticleRecord::colorG, &ParticleRecord::colorGVelocity, &ParticleParameter::colorGAccel,
                              &ParticleParameter::colorGDamp},
                             {&ParticleRecord::colorB, &ParticleRecord::colorBVelocity, &ParticleParameter::colorBAccel,
                              &ParticleParameter::colorBDamp}};
    for (const auto& c : chan) {
        const float rate = rec->*c.rate;
        float v = rec->*c.value + rate * *dtp;
        rec->*c.value = v;
        if (v < 0.0f)
            rec->*c.value = 0.0f;
        if (1.0f < rec->*c.value)
            rec->*c.value = 1.0f;
        rec->*c.rate = rate + prm->*c.accel * *dtp;
        const float d = powParticleTicks(prm->*c.damp);
        rec->*c.rate = rec->*c.rate * d;
    }

    if (lt->cellTotal >= 2 && lt->cellAnimStartAge <= age) {  // atlas cell animation
        const float rate = rec->atlasCellVelocity;
        float cell = rec->atlasCell + rate * *dtp;
        rec->atlasCell = cell;
        const float cells = lt->cellTotalF;
        if (cells <= cell) {
            rec->atlasCell = (lt->cellLoop == 1) ? cell - cells : cells - 0x1.47ae14p-7f;  // 0x3C23D70A
        } else if (cell < 0.0f) {
            rec->atlasCell = (lt->cellLoop == 1) ? cell + cells : 0.0f;
        }
        if (lt->cellRandomDir == 0 || 0.0f <= rate)
            rec->atlasCellVelocity = rate + lt->cellAccel * *dtp;
        else
            rec->atlasCellVelocity = rate - lt->cellAccel * *dtp;
        const float d = powParticleTicks(lt->cellDamp);
        rec->atlasCellVelocity = rec->atlasCellVelocity * d;
    }

    const int32_t kind = entry->orientType;
    if (kind == ::manager::kParticleOrientNone) {
        __debugbreak();  // break @0x401069E8
    } else if (kind == ::manager::kParticleOrientRotate || kind == ::manager::kParticleOrientRotateXY) {
        const float w = rec->rotate.angularVelocity;
        rec->rotate.angle = rec->rotate.angle + w * *dtp;
        rec->rotate.angularVelocity = w + stepParams[7] * *dtp;
        const float d = powParticleTicks(stepParams[8]);
        rec->rotate.angularVelocity = rec->rotate.angularVelocity * d;
        if (kind == ::manager::kParticleOrientRotateXY && entry->rerollXYEachStep != 0 && 0.0f < *dtp) {
            const float r0 = ::kernel::iosGetRandom();
            rec->orientDir[0] = prm->axisXY + prm->axisXYRandom * r0;
            const float r1 = ::kernel::iosGetRandom();
            rec->orientDir[2] = 0.0f;
            rec->orientDir[3] = 0.0f;
            rec->orientDir[1] = prm->axisXY + prm->axisXYRandom * r1;
        }
    } else if (kind == ::manager::kParticleOrientTrail) {
        const float w = rec->trail.lengthVelocity;
        const float v = rec->trail.length + w * *dtp;
        rec->trail.length = v;
        if (v < 0x1.0624dcp-10f)
            rec->trail.length = 0x1.0624dcp-10f;  // 0x3A83126E
        rec->trail.lengthVelocity = w + prm->trailAccel * *dtp;
        const float d = powParticleTicks(prm->trailDamp);
        rec->trail.lengthVelocity = rec->trail.lengthVelocity * d;
    }
    particleEmitterSetup(particle, p3);  // @0x40106B10
    if (lt->heightSnapMode == ::manager::kParticleHeightSnapCamera)
        rec->pos[1] = rec->pos[1] + particleGameTimeDelta();  // sect13+0x26CC
    return 0;
}

// Exact port of moveParticleWithCollision (RETAIL MANAGER 0x402C4430)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B6B90 -- dt from the selected time step
// UPGRADED: mods -- moveParticleWithCollision is hookable
inline int32_t moveParticleWithCollision(int32_t particle, int32_t emitter, int32_t p3, int32_t p4, int32_t p5,
                                         int32_t p6, const float* p7) {
    AOM_MOD_HOOK(moveParticleWithCollision, particle, emitter, p3, p4, p5, p6, p7);
    ::manager::ParticleEmitter* const emitterObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitter));
    ::manager::ParticleEffect* const p4Obj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(p4));
    ParticleRecord* const rec = ::kernel::ps2mem::ps2ptr<ParticleRecord>(static_cast<std::uint32_t>(particle));
    const ParticleParameter* const prm =
        ::kernel::ps2mem::ps2ptr<const ParticleParameter>(static_cast<std::uint32_t>(p5));
    using namespace vu0;
    constexpr uint32_t kFreePool = cell::manager::particleFreePool;  // sect13+0x2620

    // Low-4GB arena: oldPos goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_oldPos = ::kernel::ps2mem::createPartition(sizeof(float) * 4, 0x10);
    float* const oldPos = reinterpret_cast<float*>(s_oldPos);
    alignas(16) float hitPoint[4];   // sp+16
    alignas(16) float hitNormal[4];  // sp+32 (s6)

    if (p4Obj->collisionMode == 0) {
        integrateParticlePosition(particle, p7, emitter, p6, p3, p4, p5);  // jal @0x40106BF0
    } else {
        std::memcpy(oldPos, rec->pos, 16);                                 // lq/sq @0x40106C00/18
        integrateParticlePosition(particle, p7, emitter, p6, p3, p4, p5);  // jal @0x40106C14
        if (rec->collided == 0 &&                                          // bnel @0x40106C20
            testParticleCollision(hitPoint, hitNormal, emitter, oldPos, particle, p4) ==
                1) {            // jal @0x40106C40, ==1 @0x40106C4C
            rec->collided = 1;  // @0x40106C58
            if (p4Obj->killOnHit == 1) {
                // KILL path @0x40106C68: zero lifetime, unlink, free-pool, return 1.
                rec->life = 0.0f;
                ParticleList* listHead = &emitterObj->particles;  // a1 @0x40106C6C
                int32_t node = static_cast<int32_t>(listHead->head.addr);
                int32_t prev = 0;
                while (node != 0) {
                    if (node == particle)
                        break;  // bnel @0x40106C80
                    prev = node;
                    node = static_cast<int32_t>(
                        ::kernel::ps2mem::ps2ptr<ParticleRecord>(static_cast<std::uint32_t>(node))->next.addr);
                }
                if (node == particle) {  // found (v1=1 @0x40106CBC)
                    const int32_t next = static_cast<int32_t>(rec->next.addr);
                    if (prev != 0) {
                        ::kernel::ps2mem::ps2ptr<ParticleRecord>(static_cast<std::uint32_t>(prev))->next.addr =
                            static_cast<std::uint32_t>(next);
                    }
                    if (static_cast<int32_t>(listHead->head.addr) == particle)
                        listHead->head.addr = static_cast<std::uint32_t>(next);  // bnel @0x40106C9C
                    if (static_cast<int32_t>(listHead->tail.addr) == particle)
                        listHead->tail.addr = static_cast<std::uint32_t>(prev);  // beql @0x40106CB0
                    listHead->count--;                                           // @0x40106CC8
                    // Free-pool insert (bare lui 0 + addiu 0x2620 — sect13 NOBITS reloc)
                    ParticleList* pool = ::kernel::ps2mem::ps2ptr<ParticleList>(kFreePool);
                    const ::kernel::ps2mem::Ptr32<ParticleRecord> freeTail = pool->tail;
                    if (freeTail.addr == 0) {
                        pool->head.addr = static_cast<std::uint32_t>(particle);  // beql delay @0x40106CF8
                    } else {
                        freeTail->next.addr = static_cast<std::uint32_t>(particle);
                    }
                    rec->next.addr = 0;
                    pool->tail.addr = static_cast<std::uint32_t>(particle);
                    pool->count++;
                }
                return 1;  // both found (@0x40106D14) and not-found (@0x40106CE0, delay v0=1)
            }
            // BOUNCE path @0x40106D20
            float dampVel = prm->bounceVelocityDamp;                     // f20 @0x40106D24
            const float dampDir = prm->bounceAccelDamp;                  // f21 @0x40106D28
            std::memcpy(rec->pos, hitPoint, 16);                         // lq 16(sp) @0x40106C64 / sq @0x40106D2C
            if (p4Obj->orientType == ::manager::kParticleOrientTrail) {  // @0x40106D30
                constexpr uint32_t kPos1e4Bits = 0x38d1b717u;            // +1e-4 bit-exact
                constexpr uint32_t kNeg1e4Bits = 0xb8d1b717u;            // -1e-4 bit-exact
                float pos1e4;
                std::memcpy(&pos1e4, &kPos1e4Bits, 4);
                float neg1e4;
                std::memcpy(&neg1e4, &kNeg1e4Bits, 4);
                bool snap;
                if (dampVel < 0.0f)
                    snap = (neg1e4 < dampVel);  // c.olt.s @0x40106D40/0x40106D58
                else
                    snap = (dampVel < pos1e4);  // c.olt.s @0x40106D7C
                if (snap)
                    dampVel = (0.0f <= dampVel) ? pos1e4 : neg1e4;  // c.ole.s @0x40106D8C
            }
            float* vel = rec->velocity;                                                   // s1
            ::kernel::iosGetReflectVector(vel, vel, hitNormal);                           // jal @0x40106DC4
            store(vel, vmulbc_xyz_x(load(vel), {dampVel, dampVel, dampVel, dampVel}));    // vmulbc.xyz.x @0x40106DD8
            float* dirq = rec->accel;                                                     // s0
            ::kernel::iosGetReflectVector(dirq, dirq, hitNormal);                         // jal @0x40106DEC
            store(dirq, vmulbc_xyz_x(load(dirq), {dampDir, dampDir, dampDir, dampDir}));  // vmulbc.xyz.x @0x40106E00
            if (p4Obj->orientType == ::manager::kParticleOrientTrail) {                   // re-read @0x40106E0C
                rec->trail.restartAge = rec->age;                                         // @0x40106E18/1C
                std::memcpy(rec->orientDir, vel, 16);  // lq 0(s1)/sq 48(s2) @0x40106E20/24
            }
        }
    }

    // Join @0x40106E2C — position jitter gate, then the real "final step" call.
    if (p4Obj->posJitterOn != 0) {
        const float dt = ::kernel::ps2mem::ps2ptr<::manager::ParticleStep>(particleStepPtr())->float00;
        if (0.0f < dt) {  // c.olt.s @0x40106E3C
            const float* amp = &prm->posJitter;
            const float half = *amp * 0.5f;  // f20 (jal delay @0x40106E58)
            float* pos = rec->pos;
            pos[0] += ::kernel::iosGetRandom() * *amp - half;  // @0x40106E54..74 (amp reloaded per axis)
            pos[1] += ::kernel::iosGetRandom() * *amp - half;  // @0x40106E70..90
            pos[2] += ::kernel::iosGetRandom() * *amp - half;  // @0x40106E8C..A8
        }
    }
    reflectParticleAtYBounds(particle, emitter, p3, p5);  // jal @0x40106EB8
    return 0;                                             // @0x40106EC0
}

// Exact port of testParticleCollision (RETAIL MANAGER 0x402C47A0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B6EF8 -- particle emitter: +0x184 -> +0x188, +0x188 -> +0x18C (after the 0x14-byte collision finder)
// UPGRADED: mods -- testParticleCollision is hookable
inline int32_t testParticleCollision(float* outPoint, float* outNormal, int32_t emitter, const float* prevPos,
                                     int32_t particle, int32_t p4Raw) {
    AOM_MOD_HOOK(testParticleCollision, outPoint, outNormal, emitter, prevPos, particle, p4Raw);
    ::manager::ParticleEmitter* const emitterObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitter));
    ::manager::ParticleEffect* const p4 =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(p4Raw));
    ParticleRecord* const rec = ::kernel::ps2mem::ps2ptr<ParticleRecord>(static_cast<std::uint32_t>(particle));
    using namespace vu0;
    const int32_t mode = p4->collisionMode;  // @0x40106f34
    // sp+16 (both branches), in the low-4GB arena: ClipCollisionFinder and getCollisionHitPointNormal take it
    // as a 4-byte word.
    static thread_local const std::uintptr_t s_work = ::kernel::ps2mem::createPartition(0x50, 0x10);
    uint8_t* const work = reinterpret_cast<uint8_t*>(s_work);
    if (mode == 1) {
        int32_t* entry =
            ClipCollisionFinder(work, prevPos, reinterpret_cast<const int32_t*>(rec->pos),
                                reinterpret_cast<int32_t*>(&emitterObj->collisionFinder[0]));  // @0x40106f48
        const int32_t r = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(entry)));
        if (r == 1) {  // bnel @0x40106f54 (dead)
            getCollisionHitPointNormal(outPoint, outNormal, reinterpret_cast<const float*>(work));
        }
        return r;  // @0x40106f70
    }
    if (mode == 2) {  // @0x40106f7c
        if (emitterObj->surfaceHit != 1)
            return 0;                             // @0x40106f88
        const float radiusLimit = p4->hitRadius;  // delay @0x40106f8c
        alignas(16) vec4f cross;                  // sp+96 (s1)
        const int hit =
            GetCrossPositionPlaneLine(&cross,
                                      *reinterpret_cast<const vec4f*>(emitterObj->surfacePlane),  // plane (s4)
                                      *reinterpret_cast<const vec4f*>(prevPos),
                                      *reinterpret_cast<const vec4f*>(rec->pos));  // @0x40106fa4
        if (hit != 1)
            return 0;                                         // @0x40106fac
        if (!(radiusLimit <= 0.0f)) {                         // c.ole.s/bc1t @0x40106fbc
            const vec4f q = load(emitterObj->surfaceHitPos);  // @0x40106fcc
            const float dx = cross.x - q.x, dy = cross.y - q.y, dz = cross.z - q.z;
            const float d2 = dx * dx + dy * dy + dz * dz;  // vmul/vaddbc chain
            if (!(d2 <= radiusLimit * radiusLimit))
                return 0;  // c.ole.s/bc1f @0x40106ff0
        }
        std::memcpy(outPoint, &cross, 16);                     // lq/sq @0x40106ff8/ffc
        std::memcpy(outNormal, emitterObj->surfacePlane, 16);  // @0x40107000/04
        outNormal[3] = 0.0f;                                   // swc1 f2 @0x40107008
        const int32_t flag = emitterObj->hitEffect;            // @0x4010700c
        if (flag != 0) {
            bootParticleHitEffects(outPoint, outNormal, flag);  // @0x40107018
            emitterObj->hitEffect = 0;                          // @0x40107020
        }
        return 1;  // @0x40107028
    }
    const int32_t r = static_cast<int32_t>(
        ClipCollisionDirectCallBack(reinterpret_cast<int32_t*>(work),
                                    const_cast<float*>(prevPos),  // a1 (delay @0x40106f3c)
                                    rec->pos, particleCollisionGroup(), nullptr, nullptr, nullptr,
                                    &aom_ccdrec_CollisionPlaneJudgeCallbackParticle,            // t3 @0x40107038/44
                                    nullptr));                                                  // sw zero,0(sp)
    if (r == 1) {                                                                               // bnel @0x40107060
        getCollisionHitPointNormal(outPoint, outNormal, reinterpret_cast<const float*>(work));  // @0x40107070
        bootParticleHitEffects(outPoint, outNormal,
                               emitterObj->hitEffect);  // @0x40107080 (no clear)
    }
    return r;  // @0x40107088
}

// Inline-matching fwd decls for getCollisionHitPointNormal / bootParticleHitEffects below:
inline void SetGeometryPointerGlobalState(::manager::GeometryPointer* geoPtr, const uint32_t* quat,
                                          const uint32_t* pos);  // 0x402AC800, geometry_pointer_init_cloth_flag.h:56
inline void GetQuaternionFromDir(float* outQuat, const float* fromDir, const float* toDir,
                                 int useAcos);                        // 0x402AF7E8
inline uint64_t get_particle_effect_id_from_sheet(uint64_t sheetId);  // 0x402B9320 identity, particle/particle.h:152
inline int32_t boot_particle_emitter_extend(int32_t node, int32_t geoPtr, int32_t delFn, int32_t subLink,
                                            int32_t t0in);  // 0x402B9060

// Exact port of getCollisionHitPointNormal (PREVIEW MANAGER 0x402BB558)
// Name invented: not in the binary
// UPGRADED: mods -- getCollisionHitPointNormal is hookable
// symtab-absent; CCD hit-record unpack: outPoint = *(record+0x40) quad (the hit point);
// outNormal = *(GetGeometryPointerSurfacePlane(record)) quad with w = 0.
inline void getCollisionHitPointNormal(float* outPoint, float* outNormal, const float* resultBlock) {
    AOM_MOD_HOOK(getCollisionHitPointNormal, outPoint, outNormal, resultBlock);
    std::memcpy(outPoint, reinterpret_cast<const uint8_t*>(resultBlock) + 0x40, 16);  // lq/sq
    const float* const plane = GetGeometryPointerSurfacePlane(
        reinterpret_cast<::manager::GeometryPointer*>(const_cast<float*>(resultBlock)));  // jal 0x402ac758
    std::memcpy(outNormal, plane, 16);                                                    // @0x4010b578/80
    outNormal[3] = 0.0f;                                                                  // sw zero @0x4010b584
}

// Exact port of bootParticleHitEffects (PREVIEW MANAGER 0x402B70B8)
// Name invented: not in the binary
// UPGRADED: mods -- bootParticleHitEffects is hookable
inline void bootParticleHitEffects(float* outPoint, float* outNormal, int32_t p3) {
    AOM_MOD_HOOK(bootParticleHitEffects, outPoint, outNormal, p3);
    extern int32_t DldSysUndefSymbol;
    if (p3 == 0)
        return;                 // @0x401070d0
    alignas(16) float quat[4];  // sp+0
    // Low-4GB arena: state goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_state = ::kernel::ps2mem::createPartition(0x40, 0x10);  // sp+0x10..0x4F
    uint32_t* const state = reinterpret_cast<uint32_t*>(s_state);
    GetQuaternionFromDir(quat, ::ZUnitVector, outNormal, 1);  // @0x401070e4
    SetGeometryPointerGlobalState(reinterpret_cast<::manager::GeometryPointer*>(state),
                                  reinterpret_cast<uint32_t*>(quat),
                                  reinterpret_cast<uint32_t*>(outPoint));  // @0x401070f4
    for (int32_t off = 0x38; off <= 0x40; off += 4) {                      // slots +0x38/+0x3C/+0x40
        const int32_t slot = p3 + off;
        const uint32_t flags = *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(slot));
        const uint32_t backRef = flags & ::kernel::ps2mem::kBackRefOffsetMask;
        int32_t imp = 0;
        if (backRef != 0) {
            imp = *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(slot - static_cast<int32_t>(backRef)));
        }
        int32_t elem = 0;
        if (imp != 0 && imp != static_cast<int32_t>(DldSysUndefSymbol)) {
            const ::kernel::SheetHeader* const sheetHdr =
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(imp));
            const int32_t idx = static_cast<int32_t>((flags >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                     ::kernel::ps2mem::kBackRefIndexMask);
            elem = static_cast<int32_t>(sheetHdr->dataAdrs) + idx * static_cast<int32_t>(sheetHdr->type->recordSize);
        }
        const int32_t effectId = static_cast<int32_t>(get_particle_effect_id_from_sheet(
            static_cast<uint64_t>(static_cast<uint32_t>(elem))));  // jal 0x402b9320 (identity)
        boot_particle_emitter_extend(effectId,
                                     static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(state))), 0,
                                     0, 0);  // jal 0x402b9060
    }
}

// Exact port of integrateParticlePosition (RETAIL MANAGER 0x402C8B18)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402BB1E8 -- dt, dt*dt/2 and the frame count come from the time step at 0x40320588
// UPGRADED: mods -- integrateParticlePosition is hookable
// t0 (the caller's p3) is set at both call sites and overwritten here before any read.
inline void integrateParticlePosition(int32_t particle, const float* scratch, int32_t emitter, int32_t p6, int32_t p3,
                                      int32_t p4Raw, int32_t p5) {
    AOM_MOD_HOOK(integrateParticlePosition, particle, scratch, emitter, p6, p3, p4Raw, p5);
    ::manager::ParticleEmitter* const emitterObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitter));
    ::manager::ParticleEffect* const p4 =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(p4Raw));
    using namespace vu0;
    const ::manager::ParticleStep* const step =
        ::kernel::ps2mem::ps2ptr<const ::manager::ParticleStep>(particleStepPtr());
    const float dt = step->float00;
    ParticleRecord* const rec = ::kernel::ps2mem::ps2ptr<ParticleRecord>(static_cast<std::uint32_t>(particle));
    const ParticleParameter* const prm =
        ::kernel::ps2mem::ps2ptr<const ParticleParameter>(static_cast<std::uint32_t>(p5));
    const float inheritStep = rec->emitterVelocityInherit * dt;  // @0x4010b204 (saved)

    vec4f pos = load(rec->pos);  // +0 quad
    {
        const vec4f vel = load(rec->velocity);  // @0x4010b208
        pos.x += vel.x * dt;
        pos.y += vel.y * dt;
        pos.z += vel.z * dt;   // vmulbc/vadd.xyz
        store(rec->pos, pos);  // @0x4010b224
    }
    {
        const float dt2 = step->float04;
        const vec4f s = load(reinterpret_cast<const uint8_t*>(scratch));  // @0x4010b234
        pos = load(rec->pos);
        pos.x += s.x * dt2;
        pos.y += s.y * dt2;
        pos.z += s.z * dt2;
        store(rec->pos, pos);  // @0x4010b250
    }
    {
        const vec4f e = load(emitterObj->velocity);  // @0x4010b258
        pos = load(rec->pos);
        pos.x += e.x * inheritStep;
        pos.y += e.y * inheritStep;
        pos.z += e.z * inheritStep;
        store(rec->pos, pos);  // @0x4010b274
    }
    const int32_t mode = p4->attachMode;  // @0x4010b27c
    if (mode == ::manager::kParticleAttachSpawnAtEmitter ||
        mode == ::manager::kParticleAttachSpawnAndFollow) {                                        // @0x4010b280/88
        const float k = rec->followRate;                                                           // @0x4010b290
        const vec4f q = load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(p6)));  // @0x4010b298
        pos = load(rec->pos);
        pos.x += q.x * k;
        pos.y += q.y * k;
        pos.z += q.z * k;
        store(rec->pos, pos);  // @0x4010b2b4
    }
    const int32_t spin = p4->orbitMode;  // @0x4010b28c/b8
    if (spin == ::manager::kParticleOrbitNone)
        return;  // @0x4010b2bc
    {
        const ::manager::ParticleEmitter* const em = emitterObj;
        const float w = rec->orbitSpeed * dt;  // @0x4010b2d4
        vec4f a = load(em->direction);         // @0x4010b2dc
        a.x *= w;
        a.y *= w;
        a.z *= w;  // sp+16
        pos = load(rec->pos);
        const vec4f ep = load(em->position);  // @0x4010b2f8
        vec4f r = pos;                        // sp+32 = pos − emitterPos
        r.x -= ep.x;
        r.y -= ep.y;
        r.z -= ep.z;                  // vsub.xyz
        vec4f c;                      // sp+48 = a × r
        c.x = a.y * r.z - a.z * r.y;  // vopmula/vopmsub.xyz
        c.y = a.z * r.x - a.x * r.z;
        c.z = a.x * r.y - a.y * r.x;
        c.w = 0.0f;  // vsub.w vf7,vf7,vf7
        pos.x += c.x;
        pos.y += c.y;
        pos.z += c.z;
        store(rec->pos, pos);  // @0x4010b32c
    }
    float& p80 = rec->orbitSpeed;
    const float rate = prm->orbitAccel;  // @0x4010b364/7c
    if (spin == 1 || p80 >= 0.0f) {      // beql @0x4010b338 / c.ole.s
        p80 = p80 + rate * dt;           // @0x4010b370/88
    } else {
        p80 = p80 - rate * dt;  // @0x4010b384/88
    }
    const float base = prm->orbitDamp;  // @0x4010b38c
    if (base != 1.0f) {                 // c.eq.s / bc1tl
        int32_t n = step->int0C;
        if (n > 0) {  // blezl
            float f = 1.0f;
            do {
                f *= base;
            } while (--n != 0);  // delay mul ×N
            p80 *= f;  // @0x4010b3d8/dc
            return;
        }
    }
    p80 *= 1.0f;  // join @0x4010b3d8 (f1=1.0)
}

// Exact port of reflectParticleAtYBounds (PREVIEW MANAGER 0x402BB3E8)
// Name invented: not in the binary
// UPGRADED: mods -- reflectParticleAtYBounds is hookable
inline void reflectParticleAtYBounds(int32_t particle, int32_t p2Raw, int32_t p3Raw, int32_t p4) {
    AOM_MOD_HOOK(reflectParticleAtYBounds, particle, p2Raw, p3Raw, p4);
    ::manager::ParticleEmitter* const p2 =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(p2Raw));
    ::manager::ParticleEffectLod* const p3 =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(p3Raw));
    using namespace vu0;

    ParticleRecord* const rec = ::kernel::ps2mem::ps2ptr<ParticleRecord>(static_cast<std::uint32_t>(particle));
    const ParticleParameter* const prm =
        ::kernel::ps2mem::ps2ptr<const ParticleParameter>(static_cast<std::uint32_t>(p4));
    float* vel = rec->velocity;  // s2/s0
    float* dir = rec->accel;     // s1
    float& posY = rec->pos[1];
    float& speed54 = rec->alpha;

    const float margin = p3->boundMarginScale * rec->size;  // f1 @0x4010B430
    const float hiBound = p2->ceilingY - margin;            // f2 @0x4010B43C
    const float loBound = p2->floorY + margin;              // f20 @0x4010B448

    if (hiBound <= posY) {                                          // c.ole.s f2,f3 / bc1f @0x4010B440
        posY = hiBound;                                             // swc1 @0x4010B450
        ::kernel::iosGetReflectVector(vel, vel, ::YUnitVectorInv);  // jal @0x4010B458
        ::kernel::iosGetReflectVector(dir, dir, ::YUnitVectorInv);  // jal @0x4010B468
        const float dv = prm->ceilingVelocityDamp;
        store(vel, vmulbc_xyz_x(load(vel), {dv, dv, dv, dv}));  // vmulbc.xyz.x @0x4010B480
        const float dd = prm->ceilingAccelDamp;
        store(dir, vmulbc_xyz_x(load(dir), {dd, dd, dd, dd}));  // vmulbc.xyz.x @0x4010B498
        speed54 *= prm->ceilingAlphaScale;                      // @0x4010B4AC
    }
    // Block 1 reloads f3 from particle+4 @0x4010B4A8, so the second test always sees CURRENT posY.
    if (posY <= loBound) {                                       // c.ole.s f3,f20 / bc1f @0x4010B4B4
        posY = loBound;                                          // swc1 @0x4010B4CC
        ::kernel::iosGetReflectVector(vel, vel, ::YUnitVector);  // jal @0x4010B4DC
        ::kernel::iosGetReflectVector(dir, dir, ::YUnitVector);  // jal @0x4010B4EC
        const float dv = prm->floorVelocityDamp;
        store(vel, vmulbc_xyz_x(load(vel), {dv, dv, dv, dv}));  // vmulbc.xyz.x @0x4010B504
        const float dd = prm->floorAccelDamp;
        store(dir, vmulbc_xyz_x(load(dir), {dd, dd, dd, dd}));  // vmulbc.xyz.x @0x4010B51C
        speed54 *= prm->floorAlphaScale;                        // @0x4010B52C
    }
}

// Exact port of emitterLodFade (PREVIEW MANAGER 0x402BA980)
// Name invented: not in the binary
// UPGRADED: mods -- emitterLodFade is hookable
// symtab-absent
// Distance-based LOD fade factor calculation. Computes *(emitter+0x140) = *(emitter+0x138) * fadeFactor
// where fadeFactor is derived from *(emitter+0x130) vs lodTable+0x28/0x2C/0x30 thresholds.
inline void emitterLodFade(int32_t emitterRaw, int32_t lodTableRaw) {
    AOM_MOD_HOOK(emitterLodFade, emitterRaw, lodTableRaw);
    ::manager::ParticleEmitter* const emitter =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitterRaw));
    ::manager::ParticleEffectLod* const lodTable =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(lodTableRaw));
    const float dist = emitter->cameraDistance;
    const float near = lodTable->fadeInDist;
    if (dist < near) {
        emitter->distanceFade = ::vu0::ps2_div(dist, near);
    } else {
        const float mid = lodTable->fadeOutStartDist;
        if (dist < mid) {
            reinterpret_cast<uint32_t&>(emitter->distanceFade) = 0x3f800000u;  // 1.0f
        } else {
            const float far = lodTable->fadeOutEndDist;
            if (dist < far) {
                emitter->distanceFade = ::vu0::ps2_div((far - dist), (far - mid));
            } else {
                reinterpret_cast<int32_t&>(emitter->distanceFade) = 0;
            }
        }
    }
    const float base = emitter->alphaBase;
    const float factor = emitter->distanceFade;
    emitter->alphaScale = base * factor;
}

// Exact port of emitterLodSelect (PREVIEW MANAGER 0x402BAA00)
// Name invented: not in the binary
// UPGRADED: mods -- emitterLodSelect is hookable
// symtab-absent
// LOD level selection based on camera distance. Calls get_particle_lod_base_size to get current distance, then
// compares against lodTable+0x8 mode and threshold pairs at +0xC/+0x10/+0x14/+0x18. Updates *(emitter+0x118).
inline void emitterLodSelect(int32_t emitter, int32_t lodTableRaw) {
    AOM_MOD_HOOK(emitterLodSelect, emitter, lodTableRaw);
    ::manager::ParticleEmitter* const emitterObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitter));
    ::manager::ParticleEffectLod* const lodTable =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(lodTableRaw));
    if (lodTable->lodLevelCount == 0) {
        emitterObj->effectIndex = 0;
        return;
    }
    const float dist = get_particle_lod_base_size(emitter);
    const int32_t prevLod = emitterObj->effectIndex;
    const int32_t mode = lodTable->lodLevelCount;
    if (mode == 1) {
        const float lod1Enter = lodTable->lod1EnterDist;
        if (dist < lod1Enter) {
            emitterObj->effectIndex = 1;
            return;
        }
        const float lod1Leave = lodTable->lod1LeaveDist;
        if (dist < lod1Leave) {
            emitterObj->effectIndex = prevLod;
            return;
        }
        emitterObj->effectIndex = 0;
    } else {
        const float lod2Enter = lodTable->lod2EnterDist;
        if (dist < lod2Enter) {
            emitterObj->effectIndex = 2;
            return;
        }
        const float lod2Leave = lodTable->lod2LeaveDist;
        if (dist < lod2Leave) {
            emitterObj->effectIndex = prevLod;
            return;
        }
        const float lod1Enter = lodTable->lod1EnterDist;
        if (dist < lod1Enter) {
            emitterObj->effectIndex = 1;
            return;
        }
        const float lod1Leave = lodTable->lod1LeaveDist;
        if (dist < lod1Leave) {
            emitterObj->effectIndex = prevLod;
            return;
        }
        emitterObj->effectIndex = 0;
    }
}

// Exact port of emitterCameraAngle (RETAIL MANAGER 0x402C83E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402BAAE0 -- particle emitter: camera angle +0x190 -> +0x194; 2*pi 0x40C90FD9 -> 0x40C90FDA
// symtab-absent
// UPGRADED: mods -- emitterCameraAngle is hookable
inline void emitterCameraAngle(int32_t emitterRaw, int32_t lodTable, int32_t entryRaw) {
    AOM_MOD_HOOK(emitterCameraAngle, emitterRaw, lodTable, entryRaw);
    ::manager::ParticleEmitter* const emitter =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitterRaw));
    ::manager::ParticleEffect* const entry =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(entryRaw));
    if (entry->angleMode != 2)
        return;
    using namespace vu0;
    alignas(16) float sp0[4];
    alignas(16) float sp10[4];
    alignas(16) float sp20[4];
    alignas(16) float sp30[16];
    alignas(16) float* mat = sp30;
    alignas(16) float* dir = sp10;
    alignas(16) float* out = sp0;

    constexpr uint32_t kViewMatrixAddr = cell::manager::particleViewDirRow;  // sect10+0x4EC0
    std::memcpy(sp0, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(kViewMatrixAddr)), 16);
    get_world_matrixSR(mat, &emitter->direction[0], lodTable, 1);

    // VU0 transpose (pextl/pextu MMI ops) of mat (48x48) → in-place 4x4 transpose
    vec4f* m = reinterpret_cast<vec4f*>(mat);
    vec4f r0 = m[0], r1 = m[1], r2 = m[2], r3 = {0, 0, 0, 1};  // vf0 w=1
    // pextlw/pextuw transpose: build columns
    vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
    vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
    vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
    vec4f c3 = {-r0.w, -r1.w, -r2.w, 0.0f};  // vsubbc.x.w vf25
    // ACC-based inverse row3: -(c0*c3.x + c1*c3.y + c2*c3.z)
    vec4f acc = vmulabc_x(c0, c3);
    acc = vmaddabc_y(acc, c1, c3);
    acc = vmaddabc_z(acc, c2, c3);
    vec4f row3 = acc;  // vmaddbc.w vf0*0
    row3.w = 1.0f;     // vsub + vadd vf0
    m[0] = c0;
    m[1] = c1;
    m[2] = c2;
    m[3] = row3;

    // Transform emitter+0x90 into view space: vf8 = mat * emitter+0x90
    vec4f v = load(emitter->facingDir);
    acc = vmulabc_x(c0, v);
    acc = vmaddabc_y(acc, c1, v);
    acc = vmaddabc_z(acc, c2, v);
    store(reinterpret_cast<uint8_t*>(dir), vmaddbc_w(acc, row3, v));
    sp10[2] = 0.0f;  // dir[1] w-lane

    // Normalize dir (3D): dot(dir,dir) → vrsqrt → vmulq
    vec4f d = load(reinterpret_cast<const uint8_t*>(dir));
    float len2 = d.x * d.x + d.y * d.y + d.z * d.z;
    float invLen = (len2 > 0.0f) ? (::vu0::vrsqrt(1.0f, len2)) : 0.0f;
    d.x *= invLen;
    d.y *= invLen;
    d.z *= invLen;
    store(reinterpret_cast<uint8_t*>(dir), d);

    // Negate dir: vmulbc.x vf5,-1
    constexpr uint32_t kNegOne = 0xbf800000u;
    std::memcpy(&d.x, &kNegOne, 4);
    std::memcpy(&d.y, &kNegOne, 4);
    std::memcpy(&d.z, &kNegOne, 4);
    d.x = -d.x;
    d.y = -d.y;
    d.z = -d.z;
    store(reinterpret_cast<uint8_t*>(dir), d);

    // Dot product: dir · out (sp+0)
    vec4f outVec = load(reinterpret_cast<const uint8_t*>(sp0));
    vec4f dirVec = load(reinterpret_cast<const uint8_t*>(dir));
    vec4f prod = {outVec.x * dirVec.x, outVec.y * dirVec.y, outVec.z * dirVec.z, 0.0f};
    float dot = prod.x + prod.y + prod.z;
    float angle = ::kernel::iosGetACosf(dot);
    emitter->cameraAngle = angle;

    // Cross product check at sp+32: if cross.y < 0, angle = 2π - angle
    vec4f cross = cross3(outVec, dirVec);
    sp20[2] = cross.y;
    if (cross.y < 0.0f) {
        constexpr uint32_t kTwoPiBits = 0x40c90fdau;
        float twoPi;
        std::memcpy(&twoPi, &kTwoPiBits, 4);
        emitter->cameraAngle = twoPi - angle;
    }
}

// Exact port of particleLodIsWorldAligned (RETAIL MANAGER 0x402C8230), unnamed FUN_402c8230 -- retail-only
// Name invented: not in the binary
inline int32_t particleLodIsWorldAligned(int32_t lodTableRaw) {
    ::manager::ParticleEffectLod* const lodTable =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(lodTableRaw));
    return lodTable->heightSnapMode == ::manager::kParticleHeightSnapCamera ? 1 : 0;
}

// Exact port of particleLodUsesFixedStep (RETAIL MANAGER 0x402C8240), unnamed FUN_402c8240 -- retail-only
// Name invented: not in the binary
inline bool particleLodUsesFixedStep(int32_t lodTable) {
    ::manager::ParticleEffectLod* const lodTableObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(lodTable));
    if (particleLodIsWorldAligned(lodTable) != 1)
        return false;
    return lodTableObj->dispGateMode == 2;
}

// Exact port of emitterQuatToAxis (RETAIL MANAGER 0x402C20A8), unnamed FUN_402b4928
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B4928 -- takes the LOD table; a world-aligned LOD builds the quaternion from Y/Z
// UPGRADED: mods -- emitterQuatToAxis is hookable
inline int32_t emitterQuatToAxis(int32_t emitter, int32_t lodTable, int32_t p2) {
    AOM_MOD_HOOK(emitterQuatToAxis, emitter, lodTable, p2);
    ::manager::ParticleEmitter* const emitterObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitter));
    using namespace vu0;
    ::manager::ParticleEmitter* const r =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<uint32_t>(emitter));
    std::memcpy(r->prevPosition, r->position, 16);
    std::memcpy(r->prevQuaternion, r->quaternion, 16);
    std::memcpy(r->prevDirection, r->direction, 16);
    int32_t enabled;
    std::memcpy(&enabled, &r->geometryPointerReference, 4);
    if (enabled == 1) {
        GetGeometryPointerPosition(&r->position[0], &emitterObj->geometryPointer);
        if (particleLodIsWorldAligned(lodTable) == enabled)
            ::kernel::GetQuaternionByAxisDirZY(&r->quaternion[0], ::YUnitVector, ::ZUnitVector);
        else
            GetGeometryPointerQuaternion(&r->quaternion[0], &emitterObj->geometryPointer);

        uint32_t mode;
        std::memcpy(&mode, &r->axisMode, 4);
        // sltiu v0,v1,6 at 0x402B4990: any other value, negative included, runs case 5.
        if (mode >= 6u)
            mode = ::manager::kParticleAxisNegX;

        const vec4f vf4 = load(r->quaternion);
        vec4f vf5 = vmul(vf4, vf4);
        vec4f vf6 = vmr32(vf4);
        const vec4f vf7 = vmul(vf6, vf4);
        vf6 = vmr32(vf6);
        const vec4f vf8 = vmul(vf6, vf4);
        switch (mode) {
        case ::manager::kParticleAxisZ:
        case ::manager::kParticleAxisNegZ:
            vf6.z = 0.0f - vf5.x;
            vf6.z = vf6.z - vf5.y;
            vf6.y = vf7.y + vf7.w;
            vf6.x = vf8.x - vf8.y;
            break;
        case ::manager::kParticleAxisY:
        case ::manager::kParticleAxisNegY:
            vf6.z = 0.0f + vf7.y;
            vf6.z = vf6.z - vf7.w;
            vf6.y = 0.0f - vf5.x;
            vf6.y = vf6.y - vf5.z;
            vf6.x = vf7.x + vf7.z;
            break;
        default:
            vf6.x = vf7.x - vf7.z;
            vf6.y = 0.0f + vf6.x;
            vf6.x = 0.0f - vf5.y;
            vf6.x = vf6.x - vf5.z;
            vf6.z = vf8.z + vf8.w;
            break;
        }
        vf6.w = 1.0f - 1.0f;
        vf5.w = 1.0f + 1.0f;
        vf6.x = vf6.x * vf5.w;
        vf6.y = vf6.y * vf5.w;
        vf6.z = vf6.z * vf5.w;
        switch (mode) {
        case ::manager::kParticleAxisZ:
        case ::manager::kParticleAxisNegZ:
            vf6.z = vf6.z + 1.0f;
            break;
        case ::manager::kParticleAxisY:
        case ::manager::kParticleAxisNegY:
            vf6.y = vf6.y + 1.0f;
            break;
        default:
            vf6.x = vf6.x + 1.0f;
            break;
        }
        store(r->direction, vf6);

        if (mode >= static_cast<uint32_t>(::manager::kParticleAxisNegZ)) {
            vec4f axis = load(r->direction);
            axis.x = axis.x * -1.0f;
            axis.y = axis.y * -1.0f;
            axis.z = axis.z * -1.0f;
            store(r->direction, axis);
        }
    }
    if (p2 == 1) {
        std::memcpy(r->prevPosition, r->position, 16);
        std::memcpy(r->prevDirection, r->direction, 16);
        std::memcpy(r->prevQuaternion, r->quaternion, 16);
    }
    return 1;
}

// Exact port of emitterExpiryUpdate (RETAIL MANAGER 0x402C27C0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B5000 -- selects the emitter's time step into 0x40320588 before the update
// UPGRADED: mods -- emitterExpiryUpdate is hookable
inline int32_t emitterExpiryUpdate(int32_t emitter, int32_t lodTable, int32_t p3) {
    AOM_MOD_HOOK(emitterExpiryUpdate, emitter, lodTable, p3);
    ::manager::ParticleEmitter* const emitterObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitter));
    ::manager::ParticleEffectLod* const lodTableObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(lodTable));
    if (emitter == 0)
        return 0;
    using namespace vu0;
    {
        namespace pm = ::kernel::ps2mem;
        const char* const effectName = lodTableObj->sheet->name.get();
        uint32_t step;
        if (std::strcmp(effectName, pm::ps2ptr<const char>(cell::manager::strPauseStart)) == 0 ||  // "PAUSE_START"
            std::strcmp(effectName, pm::ps2ptr<const char>(cell::manager::strPauseEnd)) == 0) {    // "PAUSE_END"
            step = cell::manager::particleStepSecond;
        } else if (particleLodUsesFixedStep(lodTable) != 1) {
            step = cell::manager::particleStepGame;
        } else {
            step = cell::manager::particleStepFixed;
        }
        particleStepPtr() = step;
    }
    emitterObj->dispEnabled = 0;
    emitterQuatToAxis(emitter, lodTable, 0);

    // Camera distance (3× iosgluGetCameraContext + VU0 distance)
    const CameraContext* ctx1 = iosgluGetCameraContext();
    vec4f emitterPos = load(emitterObj->position);
    vec4f camPos = load(ctx1->position);
    vec4f diff = vsub(emitterPos, camPos);
    float dist = vsqrt(dot3(diff, diff));  // 0x402b5064 vsqrt Q,vf7w
    emitterObj->cameraDistance = dist;

    // Signed projection onto camera view direction (ctx+0x150)
    const CameraContext* ctx2 = iosgluGetCameraContext();
    // Low-4GB arena: sp goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_sp = ::kernel::ps2mem::createPartition(sizeof(float) * 96, 0x10);
    float* const sp = reinterpret_cast<float*>(s_sp);
    vec4f dir = load(ctx2->direction);
    const vec4f diffXyzEmitterW = {diff.x, diff.y, diff.z, emitterPos.w};
    std::memcpy(sp + 0x160 / 4, &diffXyzEmitterW, 16);
    vec4f proj = {diff.x * dir.x, diff.y * dir.y, diff.z * dir.z, 0.0f};
    float projDist = proj.x + proj.y + proj.z;
    if (projDist < 0.0f) {
        const CameraContext* ctx3 = iosgluGetCameraContext();
        vec4f dir2 = load(ctx3->direction);
        proj = {diff.x * dir2.x, diff.y * dir2.y, diff.z * dir2.z, 0.0f};
        projDist = -(proj.x + proj.y + proj.z);
    }
    emitterObj->cameraDepth = projDist;

    emitterLodFade(emitter, lodTable);
    emitterLodSelect(emitter, lodTable);

    // Y bounds: ceiling and floor height per mode
    const int32_t emIdx = emitterObj->effectIndex;
    const int32_t entry = static_cast<int32_t>(lodTableObj->effects.addr) + emIdx * 0x1bc;
    ::manager::ParticleEffect* const entryObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(entry));
    const int32_t ceilingMode = entryObj->ceilingMode;
    const int32_t floorMode = entryObj->floorMode;
    float ceilingY, floorY;

    if (lodTableObj->yBoundsOn == 1) {
        if (ceilingMode == ::manager::kParticleYBoundAbsolute)
            ceilingY = entryObj->ceilingHeight;
        else if (ceilingMode == ::manager::kParticleYBoundNone)
            ceilingY = 0x1.312d00p+23f;  // 0x4B189680 = 10000000.0f
        else if (ceilingMode == ::manager::kParticleYBoundEmitterRelative)
            ceilingY = ps2_fadd(entryObj->ceilingHeight, emitterObj->position[1]);
        else
            ceilingY = ps2_fadd(entryObj->ceilingHeight, emitterObj->waterSurfaceY);
        emitterObj->ceilingY = ceilingY;

        if (floorMode == ::manager::kParticleYBoundAbsolute)
            floorY = entryObj->floorHeight;
        else if (floorMode == ::manager::kParticleYBoundNone)
            floorY = -0x1.312d00p+23f;  // 0xCB189680 = -10000000.0f
        else if (floorMode == ::manager::kParticleYBoundEmitterRelative)
            floorY = ps2_fadd(entryObj->floorHeight, emitterObj->position[1]);
        else
            floorY = ps2_fadd(entryObj->floorHeight, emitterObj->waterSurfaceY);
        emitterObj->floorY = floorY;
    }

    emitterCameraAngle(emitter, lodTable, entry);
    const int32_t generate = emitterObj->generateFlag;
    get_particle_parameter_blend_doit(emitterObj->npeBlendRatio, reinterpret_cast<ParticleParameter*>(sp), lodTable, p3,
                                      emIdx);
    const bool shouldStep = generate != 0;
    return emitterStepCore(emitter, lodTable, entry,
                           static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sp))), shouldStep);
}

// Exact port of emitterStepCore (RETAIL MANAGER 0x402C2AD8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B52A0 -- dt from the selected time step; world-aligned LODs drop the delta's y
// UPGRADED: mods -- emitterStepCore is hookable
inline int32_t emitterStepCore(int32_t emitter, int32_t lodTable, int32_t entry, int32_t params, int32_t shouldStep) {
    AOM_MOD_HOOK(emitterStepCore, emitter, lodTable, entry, params, shouldStep);
    ::manager::ParticleEffectLod* const lodTableObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(lodTable));
    ::manager::ParticleEffect* const entryObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(entry));
    using namespace vu0;
    namespace pm = ::kernel::ps2mem;
    // Frame -368: sp+0 spawn offset, sp+16 emitter delta (both handed out as 4-byte words),
    // sp+32 the relative motion matrix, sp+96 / sp+160 / sp+224 its three factors.
    static thread_local const std::uintptr_t s_frame = pm::createPartition(288, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_frame);
    std::uint8_t* const emitterDelta = sp + 0x10;
    float* const sp20 = reinterpret_cast<float*>(sp + 0x20);
    float* const sp60 = reinterpret_cast<float*>(sp + 0x60);
    float* const spA0 = reinterpret_cast<float*>(sp + 0xa0);
    float* const spE0 = reinterpret_cast<float*>(sp + 0xe0);
    const uint32_t e = static_cast<uint32_t>(emitter);
    ::manager::ParticleEmitter* const eObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(e);
    const ParticleParameter* const prm = pm::ps2ptr<const ParticleParameter>(static_cast<uint32_t>(params));

    {  // 0x401052E4: sp+0 = emitter+0x30 with xyz scaled by params+4 (vmulbc.xyz.x keeps w)
        vec4f v = load(eObj->direction);
        const float k = prm->spawnOffsetScale;
        v.x *= k;
        v.y *= k;
        v.z *= k;
        store(sp, v);
    }
    const int32_t mode = entryObj->attachMode;
    if (mode == ::manager::kParticleAttachSpawnAtEmitter ||
        mode == ::manager::kParticleAttachSpawnAndFollow) {  // 0x40105314
        vec4f a = load(eObj->position);
        const vec4f b = load(eObj->prevPosition);
        a.x -= b.x;
        a.y -= b.y;
        a.z -= b.z;  // vsub.xyz keeps w
        store(emitterDelta, a);
        if (particleLodIsWorldAligned(lodTable) == 1)
            *reinterpret_cast<float*>(emitterDelta + 0x4) = 0.0f;
    }
    if (static_cast<uint32_t>(mode - 2) < 2u) {  // modes 2, 3
        float* const m32 = sp20;
        if (eObj->prevQuaternion[0] == eObj->quaternion[0] && eObj->prevQuaternion[1] == eObj->quaternion[1] &&
            eObj->prevQuaternion[2] == eObj->quaternion[2] && eObj->prevQuaternion[3] == eObj->quaternion[3]) {
            ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(m32));  // 0x40105678
        } else {
            float* const m96 = sp60;
            float* const m160 = spA0;
            float* const m224 = spE0;
            const float* const origin = &eObj->prevPosition[0];
            {
                ::vu0::vec4f r0, r1, r2;
                ::vu0::quat_matrix_rows(::vu0::load(eObj->prevQuaternion), r0, r1, r2);
                ::vu0::store(m96, r0);
                ::vu0::store(m96 + 4, r1);
                ::vu0::store(m96 + 8, r2);
            }
            m96[12] = origin[0];
            m96[13] = origin[1];
            m96[14] = origin[2];
            m96[15] = 1.0f;
            {
                ::vu0::vec4f r0, r1, r2;
                ::vu0::quat_matrix_rows(::vu0::load(eObj->quaternion), r0, r1, r2);
                ::vu0::store(m160, r0);
                ::vu0::store(m160 + 4, r1);
                ::vu0::store(m160 + 8, r2);
            }
            m160[12] = origin[0];
            m160[13] = origin[1];
            m160[14] = origin[2];
            m160[15] = 1.0f;
            // 0x40105498..0x40105510: m224 = rigid inverse of m96 (3x3 transposed through
            // pextlw/pcpyld, row 3 = -origin run through it, w forced to 1).
            const float t[3] = {-m96[12], -m96[13], -m96[14]};
            for (int c = 0; c < 3; ++c) {
                m224[c * 4 + 0] = m96[0 + c];
                m224[c * 4 + 1] = m96[4 + c];
                m224[c * 4 + 2] = m96[8 + c];
                m224[c * 4 + 3] = 0.0f;
            }
            for (int k = 0; k < 3; ++k)
                m224[12 + k] = m224[0 + k] * t[0] + m224[4 + k] * t[1] + m224[8 + k] * t[2];
            m224[15] = 1.0f;
            {  // 0x4010551C: m32 rows = m224 rows times m160
                const vec4f a0 = load(m160 + 0), a1 = load(m160 + 4), a2 = load(m160 + 8), a3 = load(m160 + 12);
                vec4f r[4];
                for (int i = 0; i < 4; ++i) {
                    const vec4f b = load(m224 + i * 4);
                    vec4f acc = vmulabc_x(a0, b);
                    acc = vmaddabc_y(acc, a1, b);
                    acc = vmaddabc_z(acc, a2, b);
                    r[i] = vmaddbc_w(acc, a3, b);
                }
                for (int i = 0; i < 4; ++i)
                    store(m32 + i * 4, r[i]);
            }
            {  // 0x4010558C: m32 rows = m32 rows times m224
                const vec4f a0 = load(m224 + 0), a1 = load(m224 + 4), a2 = load(m224 + 8), a3 = load(m224 + 12);
                vec4f r[4];
                for (int i = 0; i < 4; ++i) {
                    const vec4f b = load(m32 + i * 4);
                    vec4f acc = vmulabc_x(a0, b);
                    acc = vmaddabc_y(acc, a1, b);
                    acc = vmaddabc_z(acc, a2, b);
                    r[i] = vmaddbc_w(acc, a3, b);
                }
                for (int i = 0; i < 4; ++i)
                    store(m32 + i * 4, r[i]);
            }
            {  // 0x401055FC: m32 rows = m32 rows times m96
                const vec4f a0 = load(m96 + 0), a1 = load(m96 + 4), a2 = load(m96 + 8), a3 = load(m96 + 12);
                vec4f r[4];
                for (int i = 0; i < 4; ++i) {
                    const vec4f b = load(m32 + i * 4);
                    vec4f acc = vmulabc_x(a0, b);
                    acc = vmaddabc_y(acc, a1, b);
                    acc = vmaddabc_z(acc, a2, b);
                    r[i] = vmaddbc_w(acc, a3, b);
                }
                for (int i = 0; i < 4; ++i)
                    store(m32 + i * 4, r[i]);
            }
        }
    }

    // 0x40105684: emitter+0 = the wind at the emitter, or ZeroVector when params+0x4C and
    // params+0x154 are both 0 (KERNEL DATA import; true cell 0x40033030).
    if (prm->emitterVelocityInherit == 0.0f && prm->emitterVelocityInheritRandom == 0.0f) {
        std::memcpy(eObj->velocity, ::ZeroVector, 16);
    } else {
        const float* w =
            GetWindVector(nullptr, static_cast<int32_t>(e + offsetof(::manager::ParticleEmitter, position)));
        std::memcpy(eObj->velocity, w, 16);
    }
    particleEmitterCollisionRefresh(emitter, entry);  // a1 = s5 = entry

    const int32_t spHandle =
        static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(emitterDelta)));
    if (eObj->spawnFinished == 1) {  // dying
        int32_t survivors = 0;
        uint32_t p = static_cast<uint32_t>(static_cast<int32_t>(eObj->particles.head.addr));
        for (int32_t n = eObj->particles.count; n > 0; --n) {  // blez, then n iterations
            const ParticleRecord* const rec = pm::ps2ptr<ParticleRecord>(p);
            const uint32_t next = rec->next.addr;  // before the step frees p
            if (!(rec->life == 0.0f)) {
                if (stepParticle(static_cast<int32_t>(p), emitter, lodTable, entry, params, spHandle) == 0)
                    ++survivors;  // movz s3,v1,v0
            }
            p = next;
        }
        return (survivors != 0) ? 0 : 1;
    }

    // 0x40105748: this frame's spawn budget.
    float budget = 0.0f;  // f20
    if (shouldStep != 1) {
        eObj->spawnCarry = 0.0f;
    } else {
        const float r = ::kernel::iosGetRandom();
        const float dt = pm::ps2ptr<::manager::ParticleStep>(particleStepPtr())->float00;
        budget = (prm->spawnRate + prm->spawnRateRandom * r) * dt;
        const float carry = eObj->spawnCarry + (budget - static_cast<float>(static_cast<int32_t>(budget)));
        eObj->spawnCarry = carry;
        if (1.0f <= carry) {
            eObj->spawnCarry = carry - 1.0f;
            budget += 1.0f;
        }
        if (eObj->forceSpawn == shouldStep && budget < 1.0f) {
            reinterpret_cast<int32_t&>(eObj->spawnCarry) = 0;
            budget = 1.0f;
        }
        eObj->forceSpawn = 0;
    }

    const bool tailA = entryObj->unlimited == 0;
    {  // 0x401057E4 (entry+0x10 == 0) / 0x40105980 (!= 0): the same step loop, uncounted
        uint32_t p = static_cast<uint32_t>(static_cast<int32_t>(eObj->particles.head.addr));
        for (int32_t n = eObj->particles.count; n > 0; --n) {
            const ParticleRecord* const rec = pm::ps2ptr<ParticleRecord>(p);
            const uint32_t next = rec->next.addr;
            if (!(rec->life == 0.0f))
                stepParticle(static_cast<int32_t>(p), emitter, lodTable, entry, params, spHandle);
            p = next;
        }
    }
    if (shouldStep == 1) {
        int32_t room = lodTableObj->maxParticles - eObj->particles.count;
        constexpr uint32_t kFreePool = cell::manager::particleFreePool;  // sect13+0x2620
        for (; room > 0; --room) {
            if (!(1.0f <= budget))
                continue;
            // Pop the free pool's head (the generic unlink at 0x40105874 with node == head).
            ParticleList* const pool = pm::ps2ptr<ParticleList>(kFreePool);
            const uint32_t node = pool->head.addr;
            if (node != 0) {  // an empty pool still spends the budget (0x402c3160 -> 0x402c3180)
                ParticleRecord* const rec = pm::ps2ptr<ParticleRecord>(node);
                pool->head = rec->next;
                if (pool->tail.addr == node)
                    pool->tail.addr = 0;
                pool->count = pool->count - 1;
                // Append to the emitter's list {count +0x124, head +0x128, tail +0x12C}.
                const uint32_t tail = static_cast<uint32_t>(static_cast<int32_t>(eObj->particles.tail.addr));
                if (tail != 0)
                    pm::ps2ptr<ParticleRecord>(tail)->next.addr = node;
                else
                    eObj->particles.head.addr = node;
                rec->next.addr = 0;
                eObj->particles.tail.addr = static_cast<int32_t>(node);
                eObj->particles.count = eObj->particles.count + 1;
                initSpawnedParticle(static_cast<int32_t>(node), reinterpret_cast<const float*>(sp), emitter, lodTable,
                                    entry, params);
            }
            budget -= 1.0f;
            if (tailA)
                eObj->spawnedCount = eObj->spawnedCount + 1;
        }
    }
    if (tailA) {  // 0x40105960
        if (eObj->spawnedCount < prm->spawnLimit)
            return 0;  // slt @0x40105964
        eObj->geometryPointerReference = 0;
        eObj->spawnFinished = 1;
    }
    return 0;
}

// INLINE-matching fwd decl (body below) — a non-inline extern here forced COMDAT
// emission with no live caller (msvc trap).
inline void particleEmitterListUpdate(int32_t emitterRef);

extern "C" void aomcc_particle_execEmitterCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1);

// Exact port of particleEmitterListUpdate (PREVIEW MANAGER 0x402B44F0), unnamed FUN_402b44f0
// Name invented: not in the binary
// UPGRADED: mods -- particleEmitterListUpdate is hookable
// removeFromListById (0x402B4328) with the id test replaced by emitterExpiryUpdate(emitter, *(rec+0x48),
// *(rec+0x4C)) == 1; the release half is the same instructions.
inline void particleEmitterListUpdate(int32_t emitterRef) {
    AOM_MOD_HOOK(particleEmitterListUpdate, emitterRef);
    namespace pm = ::kernel::ps2mem;
    constexpr std::uint32_t kFreePool = cell::manager::particleFreePool;  // sect13+0x2620 {count, head, tail}
    const std::uint32_t listHead = static_cast<std::uint32_t>(emitterRef);

    std::uint32_t prev = 0;
    ::manager::ParticleEmitterList* prevObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(prev);
    std::uint32_t node = *pm::ps2ptr<std::uint32_t>(listHead);
    ::manager::ParticleEmitterList* nodeObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(node);
    while (node != 0) {
        std::uint32_t cursor = node;
        ::manager::ParticleEmitterList* cursorObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(cursor);
        const SParticleSheetData* const rec = nodeObj->effectSheet.get();
        if (emitterExpiryUpdate(
                static_cast<int32_t>(node + static_cast<std::uint32_t>(offsetof(ParticleEmitterList, emitter))),
                static_cast<int32_t>(rec->mainLod.addr), static_cast<int32_t>(rec->subLod.addr)) == 1) {
            if (prev != 0)
                prevObj->next.addr = nodeObj->next.addr;
            else
                *pm::ps2ptr<std::uint32_t>(listHead) = nodeObj->next.addr;

            const std::uint32_t e = node + static_cast<std::uint32_t>(offsetof(ParticleEmitterList, emitter));
            ::manager::ParticleEmitter* const eObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(e);
            if (e != 0) {
                eObj->spawnFinished = 1;  // 0x40104580, delay slot: stored whatever +0x158 holds
                if (static_cast<std::uint32_t>(eObj->deleteFuncEnable) == 1 &&
                    static_cast<std::uint32_t>(eObj->deleteFunc) != 0)
                    aomcc_particle_execEmitterCallback(
                        static_cast<std::uint32_t>(eObj->deleteFunc),
                        static_cast<std::int32_t>(static_cast<std::uint32_t>(eObj->subLink)),
                        static_cast<std::int32_t>(e + offsetof(::manager::ParticleEmitter, particles.count)));

                ParticleList* const freePool = pm::ps2ptr<ParticleList>(kFreePool);
                std::uint32_t item = eObj->particles.head.addr;
                while (item != 0) {
                    ParticleRecord* const itemRec = pm::ps2ptr<ParticleRecord>(item);
                    std::uint32_t scan = item;
                    std::uint32_t before = 0;
                    for (;;) {
                        if (scan == item) {
                            std::uint32_t head = item;
                            if (before != 0) {
                                pm::ps2ptr<ParticleRecord>(before)->next = itemRec->next;
                                head = eObj->particles.head.addr;
                            }
                            if (head == item)
                                eObj->particles.head = itemRec->next;
                            if (eObj->particles.tail.addr == item)
                                eObj->particles.tail.addr = before;
                            eObj->particles.count = eObj->particles.count - 1;
                            break;
                        }
                        before = scan;
                        scan = pm::ps2ptr<ParticleRecord>(scan)->next.addr;
                        if (scan == 0)
                            break;
                    }

                    if (freePool->tail.addr != 0)
                        freePool->tail->next.addr = item;
                    else
                        freePool->head.addr = item;
                    itemRec->next.addr = 0;
                    freePool->tail.addr = item;
                    freePool->count = freePool->count + 1;

                    item = eObj->particles.head.addr;
                }

                int32_t* const finder = reinterpret_cast<int32_t*>(&eObj->collisionFinder[0]);
                if (CheckCollisionFinderAlive(finder) != 0)
                    ReleaseCollisionFinder(reinterpret_cast<int*>(finder));
            }

            ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(node)));
            cursor = prev;
            cursorObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(cursor);
        }

        if (cursor != 0) {
            prev = cursor;
            prevObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(prev);
            node = cursorObj->next.addr;
            nodeObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(node);
        } else {
            prev = 0;
            prevObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(prev);
            node = *pm::ps2ptr<std::uint32_t>(listHead);
            nodeObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(node);
        }
    }
}
inline std::int32_t GetWaterSurfacePositionY(float* out, const std::uint8_t* posQuad, std::int32_t groupId,
                                             float rayStartY, float rayEndY);
// More inline-matching fwd decls (definitions later in this file / the TU):
inline int* getFogUnderWater();
inline void doit_particle_geodisp(int32_t particleObj);                             // below (0x402B8E00)
inline int32_t auto_end_check_and_check_free_particle_geodisp(int32_t* objPtrRef);  // particle/particle.h:509
inline int32_t get_top_emitter_list_from_particle_geodisp(int64_t geodispPtr);      // below

// Exact port of particleCameraWaterSetup (RETAIL MANAGER 0x402C1758)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B4048 -- mode 1 probes the water with a minimum depth of 1.0, any
// other mode with ClipCollisionVariableXZSurfaceNoBottomCheck; the fallback search also asks a depth of 1.0
// UPGRADED: mods -- particleCameraWaterSetup is hookable
inline void particleCameraWaterSetup(int32_t mode) {
    AOM_MOD_HOOK(particleCameraWaterSetup, mode);
    ::manager::GlobalXformBlock* const blk = reinterpret_cast<::manager::GlobalXformBlock*>(globalXformMatrix());
    const CameraContext* const ctx = iosgluGetCameraContext();
    std::memcpy(blk->matrix00, ctx->viewMatrix, 64);  // iosCopyMatrix
    blk->matrix00[14] = 0.0f;
    blk->matrix00[13] = 0.0f;
    blk->matrix00[12] = 0.0f;

    {  // iosTransposeMatrix(blk, blk) -- in-place 4x4 transpose
        float* m = blk->matrix00;
        for (int r = 0; r < 4; ++r)
            for (int col = r + 1; col < 4; ++col) {
                float t = m[r * 4 + col];
                m[r * 4 + col] = m[col * 4 + r];
                m[col * 4 + r] = t;
            }
    }
    alignas(16) float dir[4];              // sp+0
    std::memcpy(dir, ctx->direction, 16);  // sq (whole quad)
    dir[1] = 0.0f;                         // swc1 f20,4(sp): Y zeroed
    {                                      // VU0 normalize .xyz (vmul + vmulabc.w chain + vrsqrt over the 3-lane dot)
        const float d = dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2];
        const float inv = (d > 0.0f) ? (::vu0::vrsqrt(1.0f, d)) : 0.0f;
        dir[0] *= inv;
        dir[1] *= inv;
        dir[2] *= inv;
    }
    create_original_view_matrix(reinterpret_cast<uint8_t*>(blk->matrix40), ::ZeroPoint, dir, ::YUnitVector);
    {  // iosTransposeMatrix(blk+0x40) in place
        float* m = blk->matrix40;
        for (int r = 0; r < 4; ++r)
            for (int col = r + 1; col < 4; ++col) {
                float t = m[r * 4 + col];
                m[r * 4 + col] = m[col * 4 + r];
                m[col * 4 + r] = t;
            }
    }
    blk->prevWaterSurfaceY = blk->waterSurfaceY;
    if (mode == 1) {
        blk->waterFound =
            GetWaterSurfacePositionYExtend(&blk->waterSurfaceY, reinterpret_cast<const uint8_t*>(ctx->position),
                                           particleWaterGroup(), 1, 100.0f, -500.0f, 1.0f);
    } else {
        // sp+0x10 record, sp+0x60 / sp+0x70 the probe ends: handed out as 4-byte words.
        static thread_local const std::uintptr_t s_probe = ::kernel::ps2mem::createPartition(0x80, 0x10);
        uint8_t* const record = reinterpret_cast<uint8_t*>(s_probe);
        float* const top = reinterpret_cast<float*>(s_probe + 0x60);
        float* const bottom = reinterpret_cast<float*>(s_probe + 0x70);
        std::memcpy(top, ctx->position, 16);
        top[1] = 100.0f;
        std::memcpy(bottom, ctx->position, 16);
        bottom[1] = -500.0f;
        if (ClipCollisionVariableXZSurfaceNoBottomCheck(
                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(record))),
                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(top))),
                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bottom))),
                particleWaterGroup()) != 0) {
            blk->waterFound = 1;
            std::memcpy(&blk->waterSurfaceY, record + 0x44, 4);
        } else {
            blk->waterFound = 0;
        }
    }
    if (blk->waterFound == 0) {
        const int32_t found = IsWaterSurfaceExistAround(
            &blk->waterSurfaceY, reinterpret_cast<const uint8_t*>(ctx->position), particleWaterGroup(), 50.0f, 1.0f);
        blk->waterFound = found;
        if (found == 0)
            reinterpret_cast<uint32_t&>(blk->waterSurfaceY) = 0xc61c4000u;  // -10000.0f
    }
    blk->waterSurfaceYDelta = blk->waterSurfaceY - blk->prevWaterSurfaceY;
    blk->fogUnderWater = (*getFogUnderWater() != 0) ? 1 : 0;
}

// Exact port of particleEmitterBudgetGate (PREVIEW MANAGER 0x402BA1E0)
// Name invented: not in the binary
// UPGRADED: mods -- particleEmitterBudgetGate is hookable
// symtab-absent
inline int32_t particleEmitterBudgetGate(int32_t emitterRaw, int32_t lodTableRaw) {
    AOM_MOD_HOOK(particleEmitterBudgetGate, emitterRaw, lodTableRaw);
    ::manager::ParticleEmitter* const emitter =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitterRaw));
    ::manager::ParticleEffectLod* const lodTable =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(lodTableRaw));
    if (ptclDisp() == 0)
        return 0;
    ::manager::ParticleEffect* const entry = &lodTable->effects.get()[emitter->effectIndex];
    const int32_t mode = entry->orientType;
    bool budgeted = true;  // a3
    if (mode == ::manager::kParticleOrientTrail || mode == ::manager::kParticleOrientPoint) {
        budgeted = false;
    } else if (mode == ::manager::kParticleOrientRotate && entry->randomAxis == 0) {
        budgeted = false;
    }
    if (!budgeted)
        return 1;  // bnel a3,v0 delay t0=1
    int32_t& accum = particleBudgetAccum();
    accum += emitter->particles.count;
    if (limitGlDrawParticleFlag() != 1)
        return 1;
    return (accum < 128) ? 1 : 0;  // slti v0,a0,128
}

// Exact port of doit_particle_manager (RETAIL MANAGER 0x402C14F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B3E70 -- three time steps {dt, dt*dt/2, accum, frames}: game dt (f12), a fixed
// 1/30 and the second dt (f13); a3 selects the water probe
// UPGRADED: particle_lag_smooth -- notes the tick's dt for disp_particle_emitter's lag correction
// UPGRADED: roof_wind -- tests for a roof over Wander each tick, to fade the wind sheets under it
// UPGRADED: mods -- doit_particle_manager is hookable
inline void doit_particle_manager(int32_t p1, int32_t p2, int32_t playerObj, int32_t waterProbeMode, float dt,
                                  float dt2) {
    AOM_MOD_HOOK(doit_particle_manager, p1, p2, playerObj, waterProbeMode, dt, dt2);
    ::manager::particleLagSmooth().noteTick(dt);
    ::manager::roof_wind::tick(p1, playerObj, dt);
    namespace pm = ::kernel::ps2mem;
    ::manager::ParticleStep* const game = pm::ps2ptr<::manager::ParticleStep>(cell::manager::particleStepGame);
    ::manager::ParticleStep* const fixed = pm::ps2ptr<::manager::ParticleStep>(cell::manager::particleStepFixed);
    ::manager::ParticleStep* const second = pm::ps2ptr<::manager::ParticleStep>(cell::manager::particleStepSecond);
    constexpr float kFixedStep = 0x1.111110p-5f;  // 0x3D088888
    constexpr float kFrame = 0x1.11110ep-5f;      // 0x3D088887
    float accumGame = game->float08 + dt;
    float accumFixed = fixed->float08 + kFixedStep;
    float accumSecond = second->float08 + dt2;
    particleWaterGroup() = p1;
    particleCollisionGroup() = p2;
    const int32_t framesGame = static_cast<int32_t>(accumGame * 30.0f);
    const int32_t framesSecond = static_cast<int32_t>(accumSecond * 30.0f);
    const int32_t framesFixed = static_cast<int32_t>(accumFixed * 30.0f);
    particlePlayerObj() = playerObj;
    fixed->float04 = 0x1.234564p-11f;  // 0x3A11A2B2
    game->float00 = dt;
    game->int0C = framesGame;
    fixed->float00 = kFixedStep;
    fixed->int0C = framesFixed;
    second->float00 = dt2;
    second->int0C = framesSecond;
    game->float04 = dt * 0.5f * dt;
    accumGame -= static_cast<float>(framesGame) * kFrame;
    accumSecond -= static_cast<float>(framesSecond) * kFrame;
    accumFixed -= static_cast<float>(framesFixed) * kFrame;
    second->float04 = dt2 * 0.5f * dt2;
    game->float08 = accumGame;
    second->float08 = accumSecond;
    fixed->float08 = accumFixed;
    particleCameraWaterSetup(waterProbeMode);

    const int32_t groupList = cell::manager::particleGeodispGroup;  // sect13+0x2630
    int32_t node = ::kernel::isysGroupForFirst(groupList);
    int32_t last = 0;  // s1
    while (node != 0) {
        last = node;
        doit_particle_geodisp(last);                             // jal 0x402b8e00
        int32_t spill = last;                                    // sw s1,0(sp) (jal delay)
        auto_end_check_and_check_free_particle_geodisp(&spill);  // a0 = the sp slot
        node = ::kernel::isysGroupForNext(node);
    }
    if (last != 0) {
        ::kernel::isysGroupForExit(last);  // register s1, NOT the spill
    }

    particleBudgetAccum() = 0;
    for (int32_t pri = 4; pri >= 0; --pri) {                  // s4
        int32_t it = ::kernel::isysGroupForFirst(groupList);  // s2
        int32_t lastObj = 0;                                  // s3
        while (it != 0) {
            lastObj = it;
            const int32_t listHead = get_top_emitter_list_from_particle_geodisp(lastObj);
            int32_t em = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(listHead));
            ::manager::ParticleEmitterList* emObj =
                ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(static_cast<std::uint32_t>(em));
            while (em != 0) {
                const SParticleSheetData* const sheet = emObj->effectSheet.get();
                if (sheet->budgetPriority == pri) {
                    const int32_t work = em + static_cast<int32_t>(offsetof(ParticleEmitterList, emitter));  // s0
                    ::manager::ParticleEmitter* const workObj =
                        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(work));
                    const int32_t lod = static_cast<int32_t>(sheet->mainLod.addr);
                    workObj->dispEnabled = particleEmitterBudgetGate(work, lod);
                }
                em = static_cast<int32_t>(emObj->next.addr);
                emObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(static_cast<std::uint32_t>(em));
            }
            it = ::kernel::isysGroupForNext(it);
        }
        if (lastObj != 0) {
            ::kernel::isysGroupForExit(lastObj);
        }
    }
}

// Exact port of disp_particle_emitter (RETAIL MANAGER 0x402C4B38)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B7290 -- particle emitter: display flag +0x194 -> +0x198
// UPGRADED: particle_lag_smooth -- a node-following emitter is drawn without the extra lag of a two-VBlank tick
// UPGRADED: mods -- disp_particle_emitter is hookable
inline void disp_particle_emitter(int64_t emitterAddr, int64_t lodAddr, int64_t subLod) {
    AOM_MOD_HOOK(disp_particle_emitter, emitterAddr, lodAddr, subLod);
    ::manager::ParticleEmitter* effectPtr =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(emitterAddr));
    if (effectPtr->dispEnabled != 1)
        return;

    int32_t emitterClassPtr = static_cast<int32_t>(lodAddr);
    ::manager::ParticleEffectLod* const emitterClassPtrObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(emitterClassPtr));
    // Get emitter data: base = emitterClass->effectList + effect->emitterIndex * 0x1bc
    int32_t emitterData = static_cast<int32_t>(emitterClassPtrObj->effects.addr) + effectPtr->effectIndex * 0x1bc;
    ::manager::ParticleEffect* const emitterDataObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(emitterData));
    int32_t mode = emitterDataObj->orientType;
    const ::manager::ParticleLagShift lagShift(static_cast<int32_t>(emitterAddr), emitterClassPtr, emitterDataObj,
                                               ::manager::ParticleLagSmooth::on() ? iosgluGetCameraContext()->position
                                                                                  : nullptr);

    // Set texture data if not already mode 4
    if (mode != ::manager::kParticleOrientRotateXY) {
        int32_t texId = emitterClassPtrObj->effects.get()->textureId;
        // 0x40107314: word 2 of g_ainParticleTextureStore, 0x40310BD0 + texId*12.
        texTransRequest(static_cast<int32_t>(::g_ainParticleTextureStore()[static_cast<uint32_t>(texId)].texId), 0, 0);
        mode = emitterDataObj->orientType;
    }

    uint8_t matrixStack[64];  // Stack buffer for world matrix
    uint8_t blendStack[16];   // Stack buffer for blend data

    // a1 of every 0x402B9D18 call in this function: `addiu a1,s1,48`.
    const float* const worldSrc = &effectPtr->direction[0];
    uint8_t* const effectP1 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(emitterAddr)));
    uint8_t* const emitterP2 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(lodAddr)));
    uint8_t* const emitterDataP = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(emitterData));

    switch (mode) {
    case ::manager::kParticleOrientNone:
        // Error case - should not happen
        __debugbreak();  // MSVC replacement for __builtin_trap() (GCC/Clang intrinsic)
        break;
    case ::manager::kParticleOrientRotate:
        // Standard particle rendering path
        if (emitterDataObj->randomAxis == 0) {
            // Normal (non-special) path
            if (emitterClassPtrObj->lightMode == 1) {
                // Simplified rendering
                particleBatchTransform(effectPtr, emitterDataObj, emitterClassPtrObj);
            } else if (emitterClassPtrObj->cellTotal < 2) {
                // 0x401073b0 `jal get_particle_state` / `daddu a0,s2,zero` -- the argument is
                // lodAddr, not effectPtr+0x30.
                int64_t distCheck = get_particle_state(emitterClassPtr);
                if (distCheck == 1) {
                    get_world_matrixSR(reinterpret_cast<float*>(matrixStack), worldSrc, static_cast<int32_t>(lodAddr),
                                       0);
                } else {
                    get_world_matrixSR(reinterpret_cast<float*>(matrixStack), worldSrc, static_cast<int32_t>(lodAddr),
                                       1);
                }
                // 0x40107404 `daddu t0,sp,zero` -- the fifth argument is matrixStack. It was 0.
                particleRenderWithClamp(effectPtr, emitterData, emitterClassPtrObj, static_cast<int32_t>(distCheck),
                                        matrixStack);
            } else {
                // Full complexity path
                get_world_matrixSR(reinterpret_cast<float*>(matrixStack), worldSrc, static_cast<int32_t>(lodAddr), 1);
                particleProcessLoop(effectPtr, emitterDataObj, emitterClassPtrObj, matrixStack);
            }
        } else {
            // Special effect path
            get_world_matrixSR(reinterpret_cast<float*>(matrixStack), worldSrc, static_cast<int32_t>(lodAddr), 0);
            renderParticleList(effectP1, static_cast<uint64_t>(static_cast<uint32_t>(emitterData)), emitterP2,
                               static_cast<uint64_t>(reinterpret_cast<uintptr_t>(matrixStack)));
        }
        break;
    case ::manager::kParticleOrientTrail:
        // Type 2 particles (different rendering)
        if (emitterClassPtrObj->lightMode == 1) {
            particleRenderMotionBlur(effectPtr, emitterDataObj, emitterClassPtrObj);
        } else {
            particleRenderSetup(effectPtr, emitterDataObj, emitterClassPtrObj);
        }
        break;
    case ::manager::kParticleOrientPoint:
        // Mode 3 has no handler in original code
        break;
    case ::manager::kParticleOrientRotateXY:
        get_particle_parameter_blend_disp(effectPtr->npeBlendRatio, reinterpret_cast<float*>(blendStack),
                                          static_cast<int32_t>(lodAddr), subLod, effectPtr->effectIndex);
        get_world_matrixSR(reinterpret_cast<float*>(matrixStack), worldSrc, static_cast<int32_t>(lodAddr), 1);
        particleRenderBillboard(effectPtr, emitterDataP, reinterpret_cast<float*>(blendStack), matrixStack);
        break;
    }
}

// Exact port of disp_particle_manager (RETAIL MANAGER 0x402C63D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B8B28 -- view x clip x screen is at camera context +0x660
// UPGRADED: mods -- disp_particle_manager is hookable
inline void disp_particle_manager() {
    AOM_MOD_HOOK(disp_particle_manager);
    using namespace vu0;

    ::kernel::Mat4* matrix =
        ::kernel::ps2mem::ps2ptr<::kernel::Mat4>(cell::manager::particleDispMatrix);  // sect6+0x7100 (LO16 0x402B8B34)

    ::kernel::iosUnitMatrix(*matrix);

    int width1 = ::kernel::getDrawScreenWidth();
    float widthF1 = (float)width1;
    float aspect1 = ::vu0::ps2_div(1.0f, widthF1);
    matrix->m[0][0] = aspect1;

    int width2 = ::kernel::getDrawScreenWidth();
    float widthF2 = (float)width2;
    float aspect2 = ::vu0::ps2_div(1.0f, widthF2);
    matrix->m[1][1] = aspect2;

    int height1 = ::kernel::getDrawScreenHeight();
    float heightF1 = (float)height1;
    float scale1 = (::vu0::ps2_div(-2048.0f, heightF1)) + 0.5f;
    matrix->m[3][0] = scale1;

    int height2 = ::kernel::getDrawScreenHeight();
    float heightF2 = (float)height2;
    float scale2 = (::vu0::ps2_div(-2048.0f, heightF2)) + 0.5f;
    matrix->m[3][1] = scale2;

    CameraContext* cameraCtx = iosgluGetCameraContext();
    const ::kernel::Mat4* cameraMatrix = reinterpret_cast<const ::kernel::Mat4*>(cameraCtx->matrix660);

    // Load local matrix (4 rows)
    vec4f vf14 = load(matrix->m[0]);
    vec4f vf15 = load(matrix->m[1]);
    vec4f vf16 = load(matrix->m[2]);
    vec4f vf17 = load(matrix->m[3]);

    // Load camera matrix (4 columns)
    vec4f vf24 = load(cameraMatrix->m[0]);
    vec4f vf25 = load(cameraMatrix->m[1]);
    vec4f vf26 = load(cameraMatrix->m[2]);
    vec4f vf27 = load(cameraMatrix->m[3]);

    // 4x4 matrix multiply: result[col] = M * vec[col]
    // For each column vector in the camera matrix:

    // Column 0: vf24 = vf14*vf24.x + vf15*vf24.y + vf16*vf24.z + vf17*vf24.w
    vec4f acc0 = vmulbc_x(vf14, vf24);
    acc0 = vadd(acc0, vmulbc_y(vf15, vf24));
    acc0 = vadd(acc0, vmulbc_z(vf16, vf24));
    vf24 = vadd(acc0, vmulbc_w(vf17, vf24));

    // Column 1: vf25 = vf14*vf25.x + vf15*vf25.y + vf16*vf25.z + vf17*vf25.w
    vec4f acc1 = vmulbc_x(vf14, vf25);
    acc1 = vadd(acc1, vmulbc_y(vf15, vf25));
    acc1 = vadd(acc1, vmulbc_z(vf16, vf25));
    vf25 = vadd(acc1, vmulbc_w(vf17, vf25));

    // Column 2: vf26 = vf14*vf26.x + vf15*vf26.y + vf16*vf26.z + vf17*vf26.w
    vec4f acc2 = vmulbc_x(vf14, vf26);
    acc2 = vadd(acc2, vmulbc_y(vf15, vf26));
    acc2 = vadd(acc2, vmulbc_z(vf16, vf26));
    vf26 = vadd(acc2, vmulbc_w(vf17, vf26));

    // Column 3: vf27 = vf14*vf27.x + vf15*vf27.y + vf16*vf27.z + vf17*vf27.w
    vec4f acc3 = vmulbc_x(vf14, vf27);
    acc3 = vadd(acc3, vmulbc_y(vf15, vf27));
    acc3 = vadd(acc3, vmulbc_z(vf16, vf27));
    vf27 = vadd(acc3, vmulbc_w(vf17, vf27));

    // Store result back to matrix
    store(matrix->m[0], vf24);
    store(matrix->m[1], vf25);
    store(matrix->m[2], vf26);
    store(matrix->m[3], vf27);
}

// Exact port of get_top_emitter_list_from_particle_geodisp (PREVIEW MANAGER 0x402B8C78):
// UPGRADED: mods -- get_top_emitter_list_from_particle_geodisp is hookable
inline int32_t get_top_emitter_list_from_particle_geodisp(int64_t geodispPtr) {
    AOM_MOD_HOOK(get_top_emitter_list_from_particle_geodisp, geodispPtr);
    int32_t result;
    if (geodispPtr == 0) {
        result = 0;
    } else {
        result = static_cast<int32_t>(reinterpret_cast<uintptr_t>(GetGeoDispClass(static_cast<int32_t>(geodispPtr))));
        result = result + static_cast<int32_t>(offsetof(GeoDispClass, emitterList));
    }
    return result;
}

inline void releaseParticleCollisionFinders(uint8_t* emitterListRef);
// Exact port of check_free_particle_geodisp (PREVIEW MANAGER 0x402B8D58)
// UPGRADED: mods -- check_free_particle_geodisp is hookable
inline void check_free_particle_geodisp(int32_t* objPtr) {
    AOM_MOD_HOOK(check_free_particle_geodisp, objPtr);
    if (*objPtr != 0) {
        GeoDispClass* const geoDisp = ::kernel::ps2mem::ps2ptr<GeoDispClass>(
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetGeoDispClass(*objPtr))));
        releaseParticleCollisionFinders(reinterpret_cast<uint8_t*>(&geoDisp->emitterList));
        ::kernel::isysRequestDeleteObj(*objPtr);
        *objPtr = 0;
    }
}

// Exact port of doit_particle_geodisp (PREVIEW MANAGER 0x402B8E00)
// UPGRADED: mods -- doit_particle_geodisp is hookable
inline void doit_particle_geodisp(int32_t particleObj) {
    AOM_MOD_HOOK(doit_particle_geodisp, particleObj);
    int32_t emitterRef = 0;
    if (particleObj != 0) {
        emitterRef = static_cast<int32_t>(reinterpret_cast<uintptr_t>(GetGeoDispClass(particleObj))) +
                     static_cast<int32_t>(offsetof(GeoDispClass, emitterList));  // jal 0x4026b780
    }
    particleEmitterListUpdate(emitterRef);  // tail j 0x402b44f0
}

struct CameraContext;
CameraContext* iosgluGetCameraContext();
void getZ(float* out, const void* vec, int32_t matrixAddr);
int32_t is_emitter_need_disp(uint8_t* emitter, const uint8_t* shape);  // canonical: particle/particle.h

// Exact port of particleEffectStateSetup (PREVIEW MANAGER 0x402BA510)
// Name invented: not in the binary
// UPGRADED: mods -- particleEffectStateSetup is hookable
// symtab-absent
inline int32_t particleEffectStateSetup(int32_t node) {
    AOM_MOD_HOOK(particleEffectStateSetup, node);
    bool any = false;  // s3
    while (node != 0) {
        ParticleEmitterList* const nodeObj = ::kernel::ps2mem::ps2ptr<ParticleEmitterList>(static_cast<uint32_t>(node));
        const int32_t shape = static_cast<int32_t>(nodeObj->effectSheet->mainLod.addr);  // 4010a548 lw a1,72(v0)
        const int32_t em = node + static_cast<int32_t>(offsetof(ParticleEmitterList, emitter));  // s0
        ::manager::ParticleEmitter* const emObj =
            ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(em));
        const int32_t r =
            is_emitter_need_disp(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(em))),
                                 ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(shape)));
        emObj->needDisp = r;
        if (r == 1) {
            any = true;
        }  // movz s3,s2,(v0^1)
        node = static_cast<int32_t>(nodeObj->next.addr);
    }
    return any;
}

// Exact port of clip_particle_geodisp (PREVIEW MANAGER 0x402B8E30)
// UPGRADED: mods -- clip_particle_geodisp is hookable
inline void clip_particle_geodisp(int32_t particleObj) {
    AOM_MOD_HOOK(clip_particle_geodisp, particleObj);
    int32_t src;
    if (particleObj != 0) {
        src = ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(
                  static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetGeoDispClass(particleObj))))
                  ->emitterList;
    } else {
        // v0 = 0 arm: the binary executes `lw s1,0(0)` — a PS2 low-RAM read of
        // address 0 (boot-zero data).  Host: the null page faults, so route through
        // the low-RAM shadow (the link_bridges.h ps2lowp model).
        src = *::kernel::ps2mem::ps2lowp<int32_t>(0);
    }
    ::manager::GeoDispClass* const dstObj = ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetGeoDispClass(particleObj))));  // 2nd call

    if (particleEffectStateSetup(src) != 1) {
        reinterpret_cast<uint32_t&>(dstObj->clipResult) = 0xbf800000u;  // -1.0f
        return;
    }
    float vec[4];
    std::memcpy(
        vec,
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(static_cast<std::uint32_t>(src))->emitter.position,
        16);                                             // lq/sq
    vec[3] = 0.0f;                                       // sw zero,12(sp)
    reinterpret_cast<int32_t&>(dstObj->clipResult) = 0;  // jal delay, always
    CameraContext* cam = iosgluGetCameraContext();
    float out[4];
    getZ(out, vec, static_cast<int32_t>(reinterpret_cast<uintptr_t>(cam->viewMatrix)));
    dstObj->unused_viewZ28 = out[2];  // swc1 f1,40(s0)
    dstObj->unused_viewZ24 = out[1];  // swc1 f0,36(s0)
    const float z = out[0];
    dstObj->viewZ = z;                                             // bc1f delay, always
    if (z <= 0.0f) {                                               // c.ole.s
        reinterpret_cast<uint32_t&>(dstObj->viewZ) = 0x3c23d70au;  // 0.01f
    }
}

inline int particleQsortCompare(const void* a, const void* b);
inline void qsort(void* base, size_t num, size_t size, int (*compare)(const void*, const void*));
// a1/a2 are forwarded through 0x402BA7D0 into arguments 4 and 5 of 0x402B4DF8 -- not unused.
inline void dispParticleEmitterIfReady(int32_t obj, int32_t fwd_a3, int32_t fwd_t0);

inline void modelResetSurface(int32_t index);  // model/model_reset_surface_layer.h

// Exact port of particleEffectDispatch (RETAIL MANAGER 0x402C1E68)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B46C8 -- one layer push on every path (default 11, 21 for the third
// blend); layer 18 first resets its surface
// UPGRADED: mods -- particleEffectDispatch is hookable
inline void particleEffectDispatch(int32_t emitterRef, int32_t p1, int32_t p2) {
    AOM_MOD_HOOK(particleEffectDispatch, emitterRef, p1, p2);
    if (emitterRef == 0)
        return;

    const uint32_t head = static_cast<uint32_t>(emitterRef);
    ::manager::ParticleEmitterList* const headObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(head);
    const uint32_t idx = static_cast<uint32_t>(headObj->emitter.effectIndex);
    ::manager::ParticleEffectLod* const cls = headObj->effectSheet->mainLod.get();
    ::manager::ParticleEffect* const entry = &cls->effects.get()[idx];
    const uint32_t mode = static_cast<const uint32_t>(cls->dispGateMode);
    const int32_t gate = particleDispGate();

    if (mode == 1u && gate == 0)
        return;
    if (mode == 2u && gate == 1)
        return;

    int32_t layer = 11;
    const int32_t kind = entry->orientType;
    if (kind == ::manager::kParticleOrientRotateXY) {
        layer = 19;
    } else {
        const uint32_t sel = static_cast<const uint32_t>(cls->layerSelect);
        if (gate == 0) {
            if (sel == 0u)
                layer = 18;
        } else if (sel == 1u) {
            layer = 18;
        } else if (sel == 2u) {
            layer = 21;
        }
    }
    if (layer == 18)
        modelResetSurface(18);
    ::kernel::iosDlPushLayer(layer);

    uint32_t group = head;
    ::manager::ParticleEmitterList* groupObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(group);
    for (;;) {
        int32_t count = 0;
        uint32_t next = groupObj->next.addr;
        ::manager::ParticleEmitterList* nextObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(next);
        for (;;) {
            ++count;
            if (next == 0u)
                break;
            if (nextObj->effectSheet->sortKey != groupObj->effectSheet->sortKey)
                break;
            next = nextObj->next.addr;
            nextObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(next);
        }

        if (count < 2) {
            dispParticleEmitterIfReady(static_cast<int32_t>(group), p1, p2);
        } else {
            std::vector<int32_t> list(static_cast<size_t>(count));
            uint32_t cur = group;
            ::manager::ParticleEmitterList* curObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(cur);
            for (int32_t i = 0; i < count; ++i) {
                list[static_cast<size_t>(i)] = static_cast<int32_t>(cur);
                cur = curObj->next.addr;
                curObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(cur);
            }
            ::manager::qsort(list.data(), static_cast<size_t>(count), 4u, &particleQsortCompare);
            for (int32_t i = 0; i < count; ++i) {
                dispParticleEmitterIfReady(list[static_cast<size_t>(i)], p1, p2);
            }
        }

        if (next == 0u)
            break;
        group = next;
        groupObj = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(group);
    }
    ::kernel::iosDlPopLayer();
}

// Exact port of disp_particle_geodisp (PREVIEW MANAGER 0x402B8FA8)
// UPGRADED: mods -- disp_particle_geodisp is hookable
inline void disp_particle_geodisp(int32_t param1, int32_t particleObj) {
    AOM_MOD_HOOK(disp_particle_geodisp, param1, particleObj);
    const int32_t geoDisp = static_cast<int32_t>(reinterpret_cast<uintptr_t>(GetGeoDispClass(particleObj)));
    int32_t emitterRefAddr = 0;
    if (particleObj != 0) {
        emitterRefAddr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(GetGeoDispClass(particleObj))) +
                         static_cast<int32_t>(offsetof(GeoDispClass, emitterList));
    }
    // 40108fe8 `lw a0,0(v0)` is UNGUARDED: on the particleObj == 0 arm v0 is still zero and
    // the load reads PS2 low RAM 0.  Not a missing null check — routed through the shadow.
    const uint32_t addr = static_cast<uint32_t>(emitterRefAddr);
    const int32_t emitterRef = *::kernel::ps2mem::ps2ptr<int32_t>(addr);
    particleEffectDispatch(emitterRef, geoDisp + static_cast<int32_t>(offsetof(GeoDispClass, lightColorMatrix)),
                           geoDisp + static_cast<int32_t>(offsetof(GeoDispClass, normalLightMatrix)));
}

extern "C" int32_t is_loop_particle(uint32_t* sheet);

// Exact port of set_npe_blend_ratio_particle_emitter (PREVIEW MANAGER 0x402B9178):
// UPGRADED: mods -- set_npe_blend_ratio_particle_emitter is hookable
//   UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from independent pools, so the
//   POSITION of the float in the C parameter list is not decidable from the code — (float,a0,a1),
//   (a0,float,a1) and (a0,a1,float) all compile to these same bytes.  CHOICE: float first, to
//   agree with the already-derived namespace-local decl in
//   src/gamecore/collision/collision_lerp.h:283 ("(f12, a0, a1)") and its call site.
//
inline bool set_npe_blend_ratio_particle_emitter(float blendRatio, uint64_t param2, uint64_t emitterId) {
    AOM_MOD_HOOK(set_npe_blend_ratio_particle_emitter, blendRatio, param2, emitterId);
    // param2 is the a0 slot: overwritten at 0x4010917c before any read, so the binary
    // really does ignore it.  Kept as a named slot so the register map stays honest.
    int64_t effect = get_particle_emitter_from_emitter_id(static_cast<int32_t>(emitterId));
    ::manager::ParticleEmitter* const effectObj = reinterpret_cast<::manager::ParticleEmitter*>(effect);
    if (effect != 0) {
        effectObj->npeBlendRatio = blendRatio;
    }
    return effect != 0;
}

// Exact port of end_particle_emitter (PREVIEW MANAGER 0x402B91B0)
// UPGRADED: mods -- end_particle_emitter is hookable
inline int32_t end_particle_emitter(int32_t p1, int32_t handle, int32_t immediate) {
    AOM_MOD_HOOK(end_particle_emitter, p1, handle, immediate);
    int32_t em = get_particle_emitter_from_emitter_id(handle);
    ::manager::ParticleEmitter* const emObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<std::uint32_t>(em));
    if (!em)
        return 0;
    emObj->spawnFinished = 1;
    if (immediate == 1)
        emObj->geometryPointerReference = 0;
    return 1;
}

// Exact port of set_except_npe_file_data_to_particle_effect_lod (PREVIEW MANAGER 0x402b9540):
// UPGRADED: mods -- set_except_npe_file_data_to_particle_effect_lod is hookable
inline uint32_t set_except_npe_file_data_to_particle_effect_lod(uint8_t* effectLodRaw, uint32_t npeFileData,
                                                                uint64_t unused, uint32_t extraData) {
    AOM_MOD_HOOK(set_except_npe_file_data_to_particle_effect_lod, effectLodRaw, npeFileData, unused, extraData);
    ::manager::ParticleEffectLod* const effectLod = reinterpret_cast<::manager::ParticleEffectLod*>(effectLodRaw);
    // Get emitter count and array pointer
    int32_t emitterCount = effectLod->effectCount;
    ::manager::ParticleEffect* const emitterArray = effectLod->effects.get();

    // Clear all emitter slot references (each emitter is 0x1bc bytes)
    for (int32_t i = 0; i < emitterCount; ++i) {
        ::manager::ParticleEffect* emitter = &emitterArray[i];
        emitter->textureId = 0xffffffff;  // Mark as unused
    }

    // If emitter count > 0, set first emitter's data
    if (emitterCount >= 1) {
        emitterArray[0].textureId = static_cast<std::int32_t>(npeFileData);
    }

    // Store extra data at effect LOD +0xd8
    effectLod->sheet.addr = extraData;

    return 1;  // Always returns 1
}

inline void get_polygon_scale_rotation_matrix(uint8_t* obj);
inline float get_radiate_range_coefficient(float input);
// Exact port of init_particle_effect_lod (PREVIEW MANAGER 0x402B9598)
// UPGRADED: mods -- init_particle_effect_lod is hookable
inline void init_particle_effect_lod(int32_t lw) {
    AOM_MOD_HOOK(init_particle_effect_lod, lw);
    ::manager::ParticleEffectLod* const lwObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(lw));
    if (!lw)
        return;
    // 401095b8's delay slot is a `nop` and nothing has touched a0 since entry, so `lw` is
    // FORWARDED into this call — it is not argument-less.
    get_polygon_scale_rotation_matrix(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(lw)));
    int32_t t = lwObj->cellColumns * lwObj->cellRows;
    lwObj->cellTotal = t;
    if (t < 2) {
        reinterpret_cast<int32_t&>(lwObj->cellHeightUV) = 0x3f800000;
        reinterpret_cast<int32_t&>(lwObj->cellTotalF) = 0x3f800000;
        reinterpret_cast<int32_t&>(lwObj->cellColumnsF) = 0x3f800000;
        reinterpret_cast<int32_t&>(lwObj->cellWidthUV) = 0x3f800000;
    } else {
        float c = static_cast<float>(lwObj->cellColumns);
        lwObj->cellColumnsF = c;
        lwObj->cellTotalF = static_cast<float>(t);
        lwObj->cellWidthUV = ::vu0::ps2_div(1.0f, c);
        lwObj->cellHeightUV = ::vu0::ps2_div(1.0f, static_cast<float>(lwObj->cellRows));
    }
    float w = lwObj->polygonScaleX, h = lwObj->polygonScaleY;
    lwObj->boundMarginScale = (h > w ? h : w) * 0.5f;
    int32_t ec = lwObj->effectCount;
    ParticleEffect* const eb = lwObj->effects.get();
    for (int32_t i = 0; i < ec; i++) {
        eb[i].radiateRangeCoefficient = get_radiate_range_coefficient(eb[i].dirSpread);
    }
}

// Exact port of check_free_particle_effect_lod (PREVIEW MANAGER 0x402B9720)
// UPGRADED: mods -- check_free_particle_effect_lod is hookable
inline void check_free_particle_effect_lod(int32_t particleMgr) {
    AOM_MOD_HOOK(check_free_particle_effect_lod, particleMgr);
    if (particleMgr == 0)
        return;  // beq s0,zero @0x40109730
    ParticleEffectLod* const mgr = ::kernel::ps2mem::ps2ptr<ParticleEffectLod>(static_cast<uint32_t>(particleMgr));

    int32_t count = mgr->effectCount;  // lw a1,208(s0)
    if (count > 0) {                   // blez a1 @0x4010973C
        int32_t i = 0;                 // a3
        int32_t off = 0;               // a2
        do {
            ::manager::ParticleEffect* const entry = ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(
                static_cast<std::uint32_t>(static_cast<int32_t>(mgr->effects.addr) + off));  // @0x4010975C/60
            off += 0x1BC;                                                                    // @0x40109764
            const uint32_t texId = static_cast<uint32_t>(entry->textureId);                  // lw v1,8(v0)
            // sltiu @0x40109774 is UNSIGNED, and the beq @0x40109780 jumps past the slot read,
            // so the slot is only dereferenced inside the range test.
            bool live = false;
            uint32_t* slot = nullptr;
            if (texId < 40u) {
                slot = reinterpret_cast<uint32_t*>(&::g_ainParticleTextureStore()[texId]);  // @0x4010976C..7C
                live = (slot[2] != 0);                                                      // lw v0,8(a0) @0x40109788
            }
            if (live) {                                                // bnel v1,t1 @0x40109798
                const int32_t rc = static_cast<int32_t>(slot[1]) - 1;  // @0x401097A0/A4
                slot[1] = static_cast<uint32_t>(rc);                   // sw @0x401097AC — a PLAIN
                                                                       //   delay slot, so always
                if (rc <= 0) {                                         // bgtz @0x401097A8
                    slot[2] = 0;                                       // @0x401097B0
                    slot[0] = cell::manager::g_sPtclNullName;          // @0x401097B4: t2 is the
                                                                       //   cell's ADDRESS, not a load
                    slot[1] = 0;                                       // @0x401097B8
                }
                count = mgr->effectCount;  // reloaded only here @0x401097BC
            }
            ++i;  // @0x4010979C / @0x401097C0
        } while (i < count);  // slt/bnel @0x401097C4/C8
    }

    if (mgr->effects.addr != 0) {  // beql @0x401097D8
        ::kernel::iosFree(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(mgr->effects.addr)));  // jal @0x401097E0, sym 518
        mgr->effects.addr = 0;                                                               // @0x401097E8
    }
    ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(  // j @0x401097FC, tail call
        static_cast<uint32_t>(particleMgr)));
}

// Exact port of recreate_particle_effects (PREVIEW MANAGER 0x402B9820):
// UPGRADED: mods -- recreate_particle_effects is hookable
inline bool recreate_particle_effects(uint8_t* objRaw, uint32_t count) {
    AOM_MOD_HOOK(recreate_particle_effects, objRaw, count);
    ::manager::ParticleEffectLod* const obj = reinterpret_cast<::manager::ParticleEffectLod*>(objRaw);
    // Free old buffer if it exists
    void* oldBuffer = reinterpret_cast<void*>(static_cast<uintptr_t>(obj->effects.addr));
    if (oldBuffer != nullptr) {
        kernel::iosFree(oldBuffer);
    }

    // Store new count
    obj->effectCount = count;

    // Buffer size = count * 444, built by the binary as a shift/subtract chain:
    uint32_t size = count * 8;  // count * 8
    size = size - count;        // count * 7
    size = size << 4;           // count * 112
    size = size - count;        // count * 111
    size = size << 2;           // count * 444

    // 40109868 jal malloc_from_root_partition — ONE argument.  The a1 the caller loads at
    // 0x40109858/0x40109860 (the "particle" debug name) is dead: the callee's first instruction
    // 0x40057ac8 `daddu a1,a0,zero` overwrites it.  See the banner above.
    void* newBuffer = malloc_from_root_partition(size);

    // Store new buffer
    obj->effects.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(newBuffer));

    // Return success (buffer != nullptr)
    return (newBuffer != nullptr);
}

// Exact port of particleGWorkPut (PREVIEW MANAGER 0x402B9890)
// UPGRADED: mods -- particleGWorkPut is hookable
inline int32_t particleGWorkPut(std::uint32_t activeList, std::int32_t particle) {
    AOM_MOD_HOOK(particleGWorkPut, activeList, particle);
    namespace pm = ::kernel::ps2mem;
    constexpr std::uint32_t kFreePool = cell::manager::particleFreePool;  // sect13+0x2620 {count, head, tail}
    const std::uint32_t p = static_cast<std::uint32_t>(particle);
    if (p == 0)
        return 0;
    ParticleList* const list = pm::ps2ptr<ParticleList>(activeList);
    ParticleList* const freePool = pm::ps2ptr<ParticleList>(kFreePool);
    ParticleRecord* const rec = pm::ps2ptr<ParticleRecord>(p);
    std::uint32_t head = list->head.addr;
    std::uint32_t before = 0;
    std::uint32_t scan = head;
    for (;;) {
        if (scan == 0)
            return 0;
        if (scan == p)
            break;
        before = scan;
        scan = pm::ps2ptr<ParticleRecord>(scan)->next.addr;
    }
    if (before != 0) {
        pm::ps2ptr<ParticleRecord>(before)->next = rec->next;
        head = list->head.addr;
    }
    if (head == p)
        list->head = rec->next;
    if (list->tail.addr == p)
        list->tail.addr = before;
    list->count = list->count - 1;

    if (freePool->tail.addr != 0)
        freePool->tail->next.addr = p;
    else
        freePool->head.addr = p;
    rec->next.addr = 0;
    freePool->tail.addr = p;
    freePool->count = freePool->count + 1;
    return 1;
}

// Exact port of create_particle_texture (PREVIEW MANAGER 0x402B9E68)
// UPGRADED: mods -- create_particle_texture is hookable
inline int32_t create_particle_texture(int32_t texResource, int32_t nullContainer) {
    AOM_MOD_HOOK(create_particle_texture, texResource, nullContainer);
    uint32_t val = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(texResource + 4));
    uint32_t br = val & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t container = br ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(
                                 static_cast<uintptr_t>(static_cast<uint32_t>(texResource + 4)) - br))
                           : 0;
    int32_t base =
        (container && container != nullContainer)
            ? static_cast<int32_t>(
                  ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->dataAdrs)
            : 0;
    return static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::NtoSheetData>(static_cast<std::uint32_t>(base))->texObj);
}

// Exact port of npeDefaultDirectionRanges (PREVIEW MANAGER 0x402BE678)
// Name invented: not in the binary
// UPGRADED: mods -- npeDefaultDirectionRanges is hookable
inline void npeDefaultDirectionRanges(ParticleEffect* em) {
    AOM_MOD_HOOK(npeDefaultDirectionRanges, em);
    reinterpret_cast<uint32_t&>(em->rotationSwitchTime) = 0xbf800000u;
    reinterpret_cast<uint32_t&>(em->rotationDampLate) = 0x3f800000u;
    reinterpret_cast<uint32_t&>(em->accelSwitchTime) = 0xbf800000u;
    reinterpret_cast<uint32_t&>(em->accelLate) = 0u;
    reinterpret_cast<uint32_t&>(em->velocityDampLate) = 0x3f800000u;
    reinterpret_cast<uint32_t&>(em->sizeSwitchTime) = 0xbf800000u;
    reinterpret_cast<uint32_t&>(em->sizeAccelLate) = 0u;
    reinterpret_cast<uint32_t&>(em->sizeDampLate) = 0x3f800000u;
    reinterpret_cast<uint32_t&>(em->rotationAccelLate) = 0u;
}
// Exact port of setNpeLodDefaultsBefore7bbe39 (PREVIEW MANAGER 0x402BE6B0)
// Name invented: not in the binary
// UPGRADED: mods -- setNpeLodDefaultsBefore7bbe39 is hookable
// lod +0xa8=0, +0xa4=1.0f, +0xa0=0.
inline void setNpeLodDefaultsBefore7bbe39(ParticleEffectLod* lod) {
    AOM_MOD_HOOK(setNpeLodDefaultsBefore7bbe39, lod);
    reinterpret_cast<uint32_t&>(lod->followRateRandom) = 0u;
    reinterpret_cast<uint32_t&>(lod->followRate) = 0x3f800000u;
    reinterpret_cast<uint32_t&>(lod->cellAnimStartAge) = 0u;
}
// Exact port of setNpeEmitterDefaultsBefore7bbe3b (PREVIEW MANAGER 0x402BE6C8)
// Name invented: not in the binary
// UPGRADED: mods -- setNpeEmitterDefaultsBefore7bbe3b is hookable
// em +0x1b4 = 0.
inline void setNpeEmitterDefaultsBefore7bbe3b(ParticleEffect* em) {
    AOM_MOD_HOOK(setNpeEmitterDefaultsBefore7bbe3b, em);
    em->streakFromEmitter = 0u;
}
// Exact port of setNpeLodDefaultsBefore7bbe3c (PREVIEW MANAGER 0x402BE6D0)
// Name invented: not in the binary
// UPGRADED: mods -- setNpeLodDefaultsBefore7bbe3c is hookable
// lod +0xb8=0, +0xb4=1.0f, +0xb0=0.
inline void setNpeLodDefaultsBefore7bbe3c(ParticleEffectLod* lod) {
    AOM_MOD_HOOK(setNpeLodDefaultsBefore7bbe3c, lod);
    lod->brightnessScale = 0.0f;
    reinterpret_cast<uint32_t&>(lod->envFadeW) = 0x3f800000u;
    lod->lightMode = 0u;
}
// Exact port of setNpeLodDefaultsBefore7bbe3d (PREVIEW MANAGER 0x402BE6E8)
// Name invented: not in the binary
// UPGRADED: mods -- setNpeLodDefaultsBefore7bbe3d is hookable
// lod +0xc8=0, +0xbc=3, +0xc0=0, +0xc4=0.
inline void setNpeLodDefaultsBefore7bbe3d(ParticleEffectLod* lod) {
    AOM_MOD_HOOK(setNpeLodDefaultsBefore7bbe3d, lod);
    lod->heightSnapMode = 0u;
    lod->cameraFollowAttr = 3u;
    lod->dispGateMode = 0u;
    lod->layerSelect = 0u;
}
// Exact port of npeLodClearCc (PREVIEW MANAGER 0x402BE700)
// Name invented: not in the binary
// UPGRADED: mods -- npeLodClearCc is hookable
// lod +0xcc = 0.
inline void npeLodClearCc(ParticleEffectLod* lod) {
    AOM_MOD_HOOK(npeLodClearCc, lod);
    lod->yBoundsOn = 0u;
}

inline void constructor_particle_effect_lod_except_npe(char* obj);

// Exact port of npeGenericLoader (PREVIEW MANAGER 0x402BE708)
// Name invented: not in the binary
inline int32_t npeGenericLoader(ParticleEffectLod* lod, const uint8_t* data, int32_t hdrSize, int32_t recSize,
                                int32_t forceThree) {
    const int32_t hdrCopy = (hdrSize < 321) ? hdrSize : 320;
    std::memcpy(lod, data, static_cast<size_t>(hdrCopy));
    data += hdrSize;
    constructor_particle_effect_lod_except_npe(reinterpret_cast<char*>(lod));
    int32_t count = 3;
    if (forceThree == 0) {
        count = lod->lodLevelCount + 1;
    }
    if (!recreate_particle_effects(reinterpret_cast<uint8_t*>(lod), static_cast<uint32_t>(count))) {
        return 0;
    }
    const int32_t recCopy = (recSize < 445) ? recSize : 444;
    for (int32_t i = 0; i < count; ++i) {
        std::memcpy(&lod->effects.get()[i], data, static_cast<size_t>(recCopy));
        data += recSize;
    }
    return 1;
}

// Exact port of set_npe_file_data_to_particle_effect_lod (PREVIEW MANAGER 0x402BBF20)
// UPGRADED: mods -- set_npe_file_data_to_particle_effect_lod is hookable
inline int32_t set_npe_file_data_to_particle_effect_lod(uint8_t* lodRaw, const uint8_t* npe, int32_t forceThree) {
    AOM_MOD_HOOK(set_npe_file_data_to_particle_effect_lod, lodRaw, npe, forceThree);
    ParticleEffectLod* const lod = reinterpret_cast<ParticleEffectLod*>(lodRaw);
    namespace pm = ::kernel::ps2mem;

    uint32_t ver;
    std::memcpy(&ver, npe, 4);  // lwl/lwr pair: unaligned-tolerant read

    if (ver - 0x7bbe20u < 2u) {  // NPE versions 0x7BBE20 / 0x7BBE21
        lod->clipShape = 0;
        lod->clipRadiusOrSizeX = 0;
        lod->lodLevelCount = 0;
        lod->lod2LeaveDist = 0.0f;
        reinterpret_cast<uint32_t&>(lod->lod1LeaveDist) = 0u;
        reinterpret_cast<uint32_t&>(lod->lod1EnterDist) = 0u;
        reinterpret_cast<uint32_t&>(lod->lod2EnterDist) = 0u;
        // jal reloc-NAMED recreate_particle_effects (0x402B9820), count=1
        if (!recreate_particle_effects(lodRaw, 1)) {
            return 0;
        }
        // 0x4010bf9c-0x4010c07c: inlined 0x1bc-byte copy of the single emitter record from
        // npe+4 (aligned ld/sd vs unaligned ldl/ldr forks + 28-byte tail = compiler memcpy).
        ParticleEffect* const em = lod->effects.get();
        std::memcpy(em, npe + 4, sizeof(ParticleEffect));
        em->posJitterOn = 0;
        reinterpret_cast<uint32_t&>(em->posJitter) = 0u;
        reinterpret_cast<uint32_t&>(em->hitRadius) = 0u;
        reinterpret_cast<uint32_t&>(em->bounceVelocityDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(em->bounceAccelDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(em->spawnOffsetX) = 0u;
        reinterpret_cast<uint32_t&>(em->spawnOffsetY) = 0u;
        reinterpret_cast<uint32_t&>(em->spawnOffsetZ) = 0u;
        em->unused_13C = 0;
        reinterpret_cast<uint32_t&>(em->floorHeight) = 0xcb189680u;
        reinterpret_cast<uint32_t&>(em->ceilingVelocityDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(em->ceilingAccelDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(em->ceilingAlphaScale) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(em->floorVelocityDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(em->floorAccelDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(em->floorAlphaScale) = 0x3f800000u;
        em->ceilingMode = 0;
        em->floorMode = 0;
        em->angleMode = 1;
        reinterpret_cast<uint32_t&>(em->startAngle) = 0u;
        em->killOnHit = 0;
        em->rotateBillboard = 0;
        em->rerollXYEachStep = 0;
        reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
        reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
        reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
        reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
        em->randomAxis = 0;
        npeDefaultDirectionRanges(em);
        setNpeEmitterDefaultsBefore7bbe3b(em);
        const uint32_t em4 = static_cast<uint32_t>(em->spawnLimit);
        reinterpret_cast<uint32_t&>(lod->fadeOutEndDist) = 0x47c35000u;
        lod->maxParticles = static_cast<int32_t>(em4);
        reinterpret_cast<uint32_t&>(lod->fadeOutStartDist) = 0x47c35000u;
        lod->clipCenterScale = 0;
        reinterpret_cast<uint32_t&>(lod->fogRatio) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->fadeInDist) = 0u;
        lod->matrixSelect = 1;
        lod->cellRows = 1;
        // vec4 default = ZUnitVectorInv import @0x400330c0 (reloc sym-NAMED, 8 sites) = (0,0,-1,0)
        reinterpret_cast<uint32_t&>(lod->polygonDir[0]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[1]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[2]) = 0xbf800000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[3]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleX) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleY) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha1) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha2) = 0x3f800000u;
        lod->alignToDirection = 0;
        lod->colorSourceMode = 0;
        reinterpret_cast<uint32_t&>(lod->colorSourceBlend) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellColumns = 1;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe22) {
        if (npeGenericLoader(lod, npe + 4, 0x34, 0x128, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            reinterpret_cast<uint32_t&>(em->hitRadius) = 0u;
            reinterpret_cast<uint32_t&>(em->bounceVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->bounceAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->spawnOffsetX) = 0u;
            reinterpret_cast<uint32_t&>(em->spawnOffsetY) = 0u;
            reinterpret_cast<uint32_t&>(em->spawnOffsetZ) = 0u;
            em->unused_13C = 0u;
            reinterpret_cast<uint32_t&>(em->floorHeight) = 0xcb189680u;
            reinterpret_cast<uint32_t&>(em->ceilingVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAlphaScale) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAlphaScale) = 0x3f800000u;
            em->ceilingMode = 0u;
            em->floorMode = 0u;
            em->angleMode = 1u;
            reinterpret_cast<uint32_t&>(em->startAngle) = 0u;
            em->killOnHit = 0u;
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        reinterpret_cast<uint32_t&>(lod->fogRatio) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->fadeOutEndDist) = 0x47c35000u;
        reinterpret_cast<uint32_t&>(lod->fadeOutStartDist) = 0x47c35000u;
        lod->matrixSelect = 1;
        lod->clipCenterScale = 0;
        reinterpret_cast<uint32_t&>(lod->fadeInDist) = 0u;
        lod->cellRows = 1;
        // vec4 default = ZUnitVectorInv import @0x400330c0 (reloc sym-NAMED, 8 sites) = (0,0,-1,0)
        reinterpret_cast<uint32_t&>(lod->polygonDir[0]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[1]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[2]) = 0xbf800000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[3]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleX) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleY) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha1) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha2) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceBlend) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->alignToDirection = 0;
        lod->colorSourceMode = 0;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe23) {
        if (npeGenericLoader(lod, npe + 4, 0x3c, 300, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            reinterpret_cast<uint32_t&>(em->bounceVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->bounceAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->spawnOffsetX) = 0u;
            reinterpret_cast<uint32_t&>(em->spawnOffsetY) = 0u;
            reinterpret_cast<uint32_t&>(em->spawnOffsetZ) = 0u;
            em->unused_13C = 0u;
            reinterpret_cast<uint32_t&>(em->floorHeight) = 0xcb189680u;
            reinterpret_cast<uint32_t&>(em->ceilingVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAlphaScale) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAlphaScale) = 0x3f800000u;
            em->ceilingMode = 0u;
            em->floorMode = 0u;
            em->angleMode = 1u;
            reinterpret_cast<uint32_t&>(em->startAngle) = 0u;
            em->killOnHit = 0u;
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->matrixSelect = 1;
        reinterpret_cast<uint32_t&>(lod->fadeOutEndDist) = 0x47c35000u;
        reinterpret_cast<uint32_t&>(lod->fadeOutStartDist) = 0x47c35000u;
        reinterpret_cast<uint32_t&>(lod->fadeInDist) = 0u;
        lod->cellRows = 1;
        // vec4 default = ZUnitVectorInv import @0x400330c0 (reloc sym-NAMED, 8 sites) = (0,0,-1,0)
        reinterpret_cast<uint32_t&>(lod->polygonDir[0]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[1]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[2]) = 0xbf800000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[3]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleX) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleY) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha1) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha2) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceBlend) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->alignToDirection = 0;
        lod->colorSourceMode = 0;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe24) {
        if (npeGenericLoader(lod, npe + 4, 0x44, 0x134, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            reinterpret_cast<uint32_t&>(em->spawnOffsetX) = 0u;
            reinterpret_cast<uint32_t&>(em->spawnOffsetY) = 0u;
            reinterpret_cast<uint32_t&>(em->spawnOffsetZ) = 0u;
            em->unused_13C = 0u;
            reinterpret_cast<uint32_t&>(em->floorHeight) = 0xcb189680u;
            reinterpret_cast<uint32_t&>(em->ceilingVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAlphaScale) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAlphaScale) = 0x3f800000u;
            em->ceilingMode = 0u;
            em->floorMode = 0u;
            em->angleMode = 1u;
            reinterpret_cast<uint32_t&>(em->startAngle) = 0u;
            em->killOnHit = 0u;
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->matrixSelect = 1;
        reinterpret_cast<uint32_t&>(lod->fadeOutEndDist) = 0x47c35000u;
        reinterpret_cast<uint32_t&>(lod->fadeOutStartDist) = 0x47c35000u;
        reinterpret_cast<uint32_t&>(lod->fadeInDist) = 0u;
        lod->cellRows = 1;
        // vec4 default = ZUnitVectorInv import @0x400330c0 (reloc sym-NAMED, 8 sites) = (0,0,-1,0)
        reinterpret_cast<uint32_t&>(lod->polygonDir[0]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[1]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[2]) = 0xbf800000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[3]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleX) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleY) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha1) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha2) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceBlend) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->alignToDirection = 0;
        lod->colorSourceMode = 0;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe25) {
        if (npeGenericLoader(lod, npe + 4, 0x50, 0x134, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            reinterpret_cast<uint32_t&>(em->spawnOffsetX) = 0u;
            reinterpret_cast<uint32_t&>(em->spawnOffsetY) = 0u;
            reinterpret_cast<uint32_t&>(em->spawnOffsetZ) = 0u;
            em->unused_13C = 0u;
            reinterpret_cast<uint32_t&>(em->floorHeight) = 0xcb189680u;
            reinterpret_cast<uint32_t&>(em->ceilingVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAlphaScale) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAlphaScale) = 0x3f800000u;
            em->ceilingMode = 0u;
            em->floorMode = 0u;
            em->angleMode = 1u;
            reinterpret_cast<uint32_t&>(em->startAngle) = 0u;
            em->killOnHit = 0u;
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->matrixSelect = 1;
        lod->cellRows = 1;
        // vec4 default = ZUnitVectorInv import @0x400330c0 (reloc sym-NAMED, 8 sites) = (0,0,-1,0)
        reinterpret_cast<uint32_t&>(lod->polygonDir[0]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[1]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[2]) = 0xbf800000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[3]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleX) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleY) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha1) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha2) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceBlend) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->alignToDirection = 0;
        lod->colorSourceMode = 0;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe26) {
        if (npeGenericLoader(lod, npe + 4, 0x58, 0x134, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            reinterpret_cast<uint32_t&>(em->spawnOffsetX) = 0u;
            reinterpret_cast<uint32_t&>(em->spawnOffsetY) = 0u;
            reinterpret_cast<uint32_t&>(em->spawnOffsetZ) = 0u;
            em->unused_13C = 0u;
            reinterpret_cast<uint32_t&>(em->floorHeight) = 0xcb189680u;
            reinterpret_cast<uint32_t&>(em->ceilingVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAlphaScale) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAlphaScale) = 0x3f800000u;
            em->ceilingMode = 0u;
            em->floorMode = 0u;
            em->angleMode = 1u;
            reinterpret_cast<uint32_t&>(em->startAngle) = 0u;
            em->killOnHit = 0u;
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->matrixSelect = 1;
        lod->cellRows = 1;
        // vec4 default = ZUnitVectorInv import @0x400330c0 (reloc sym-NAMED, 8 sites) = (0,0,-1,0)
        reinterpret_cast<uint32_t&>(lod->polygonDir[0]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[1]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[2]) = 0xbf800000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[3]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleX) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleY) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha1) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha2) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceBlend) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->alignToDirection = 0;
        lod->colorSourceMode = 0;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe27) {
        if (npeGenericLoader(lod, npe + 4, 0x58, 0x140, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            em->unused_13C = 0u;
            reinterpret_cast<uint32_t&>(em->floorHeight) = 0xcb189680u;
            reinterpret_cast<uint32_t&>(em->ceilingVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAlphaScale) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAlphaScale) = 0x3f800000u;
            em->ceilingMode = 0u;
            em->floorMode = 0u;
            em->angleMode = 1u;
            reinterpret_cast<uint32_t&>(em->startAngle) = 0u;
            em->killOnHit = 0u;
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->matrixSelect = 1;
        lod->cellRows = 1;
        // vec4 default = ZUnitVectorInv import @0x400330c0 (reloc sym-NAMED, 8 sites) = (0,0,-1,0)
        reinterpret_cast<uint32_t&>(lod->polygonDir[0]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[1]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[2]) = 0xbf800000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[3]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleX) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleY) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha1) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha2) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceBlend) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->alignToDirection = 0;
        lod->colorSourceMode = 0;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe28) {
        if (npeGenericLoader(lod, npe + 4, 0x58, 0x144, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            reinterpret_cast<uint32_t&>(em->floorHeight) = 0xcb189680u;
            reinterpret_cast<uint32_t&>(em->ceilingVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAlphaScale) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAlphaScale) = 0x3f800000u;
            em->ceilingMode = 0u;
            em->floorMode = 0u;
            em->angleMode = 1u;
            reinterpret_cast<uint32_t&>(em->startAngle) = 0u;
            em->killOnHit = 0u;
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->matrixSelect = 1;
        lod->cellRows = 1;
        // vec4 default = ZUnitVectorInv import @0x400330c0 (reloc sym-NAMED, 8 sites) = (0,0,-1,0)
        reinterpret_cast<uint32_t&>(lod->polygonDir[0]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[1]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[2]) = 0xbf800000u;
        reinterpret_cast<uint32_t&>(lod->polygonDir[3]) = 0x00000000u;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleX) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->polygonScaleY) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha1) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha2) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceBlend) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->alignToDirection = 0;
        lod->colorSourceMode = 0;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe29) {
        if (npeGenericLoader(lod, npe + 4, 0x100, 0x148, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            reinterpret_cast<uint32_t&>(em->ceilingVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->ceilingAlphaScale) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorVelocityDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAccelDamp) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->floorAlphaScale) = 0x3f800000u;
            em->ceilingMode = 0u;
            em->floorMode = 0u;
            em->angleMode = 1u;
            reinterpret_cast<uint32_t&>(em->startAngle) = 0u;
            em->killOnHit = 0u;
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha1) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha2) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceBlend) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->alignToDirection = 0;
        lod->colorSourceMode = 0;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe2a) {
        if (npeGenericLoader(lod, npe + 4, 0x100, 0x160, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            em->ceilingMode = 0u;
            em->floorMode = 0u;
            em->angleMode = 1u;
            reinterpret_cast<uint32_t&>(em->startAngle) = 0u;
            em->killOnHit = 0u;
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha1) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->alpha2) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceBlend) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->alignToDirection = 0;
        lod->colorSourceMode = 0;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe2b) {
        if (npeGenericLoader(lod, npe + 4, 0x100, 0x168, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            em->angleMode = 1u;
            reinterpret_cast<uint32_t&>(em->startAngle) = 0u;
            em->killOnHit = 0u;
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceBlend) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->alignToDirection = 0;
        lod->colorSourceMode = 0;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe2c) {
        if (npeGenericLoader(lod, npe + 4, 0x110, 0x168, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            em->angleMode = 1u;
            reinterpret_cast<uint32_t&>(em->startAngle) = 0u;
            em->killOnHit = 0u;
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceBlend) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->colorSourceMode = 0;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe2d) {
        if (npeGenericLoader(lod, npe + 4, 0x110, 0x168, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            em->angleMode = 1u;
            reinterpret_cast<uint32_t&>(em->startAngle) = 0u;
            em->killOnHit = 0u;
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe2e) {
        if (npeGenericLoader(lod, npe + 4, 0x110, 0x170, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            em->killOnHit = 0u;
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe2f) {
        if (npeGenericLoader(lod, npe + 4, 0x110, 0x170, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            em->killOnHit = 0u;
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe30) {
        if (npeGenericLoader(lod, npe + 4, 0x110, 0x174, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        reinterpret_cast<uint32_t&>(lod->colorSourceScale) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->clipSizeY = 0;
        lod->clipSizeZ = 0;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe31) {
        if (npeGenericLoader(lod, npe + 4, 0x110, 0x180, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            em->rotateBillboard = 0u;
            em->rerollXYEachStep = 0u;
            reinterpret_cast<uint32_t&>(em->axisXY) = 0u;
            reinterpret_cast<uint32_t&>(em->axisXYRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        lod->cellColumns = 1;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe32) {
        if (npeGenericLoader(lod, npe + 4, 0x110, 0x184, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            reinterpret_cast<uint32_t&>(em->innerSizeRatio) = 0x3f800000u;
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        lod->cellColumns = 1;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe33) {
        if (npeGenericLoader(lod, npe + 4, 0x110, 0x188, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        lod->cellColumns = 1;
        reinterpret_cast<uint32_t&>(lod->spawnHeight) = 0u;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe34) {
        if (npeGenericLoader(lod, npe + 4, 0x120, 0x188, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            reinterpret_cast<uint32_t&>(em->emitterVelocityInheritRandom) = 0u;
            reinterpret_cast<uint32_t&>(em->gravityRandom) = 0u;
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe35) {
        if (npeGenericLoader(lod, npe + 4, 0x120, 400, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            em->randomAxis = 0u;
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe36) {
        if (npeGenericLoader(lod, npe + 4, 0x120, 0x194, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe37) {
        if (npeGenericLoader(lod, npe + 4, 0xd0, 0x194, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        lod->cellRows = 1;
        reinterpret_cast<uint32_t&>(lod->cellDamp) = 0x3f800000u;
        lod->cellColumns = 1;
        lod->cellRandomStart = 0;
        lod->cellRandomDir = 0;
        lod->cellLoop = 0;
        reinterpret_cast<uint32_t&>(lod->cellRate) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellRateRandom) = 0u;
        reinterpret_cast<uint32_t&>(lod->cellAccel) = 0u;
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe38) {
        if (npeGenericLoader(lod, npe + 4, 0x110, 0x194, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            npeDefaultDirectionRanges(em);
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        setNpeLodDefaultsBefore7bbe39(lod);
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe39) {
        if (npeGenericLoader(lod, npe + 4, 0x120, 0x1b8, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        reinterpret_cast<uint32_t&>(lod->spawnOffsetScale) = 0u;
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe3a) {
        if (npeGenericLoader(lod, npe + 4, 0x120, 0x1b8, forceThree) == 0) {
            return 0;
        }
        for (int32_t i2 = 0; i2 < lod->effectCount; ++i2) {
            ParticleEffect* const em = &lod->effects.get()[i2];
            setNpeEmitterDefaultsBefore7bbe3b(em);
        }
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe3b) {
        if (npeGenericLoader(lod, npe + 4, 0x120, 0x1bc, forceThree) == 0) {
            return 0;
        }
        setNpeLodDefaultsBefore7bbe3c(lod);
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe3c) {
        if (npeGenericLoader(lod, npe + 4, 0x130, 0x1bc, forceThree) == 0) {
            return 0;
        }
        setNpeLodDefaultsBefore7bbe3d(lod);
    } else if (ver == 0x7bbe3d) {
        if (npeGenericLoader(lod, npe + 4, 0x140, 0x1bc, forceThree) == 0) {
            return 0;
        }
    } else if (ver == 0x7bbe3e) {
        if (npeGenericLoader(lod, npe + 4, 0x140, 0x1bc, forceThree) == 0) {
            return 0;
        }
        return 1;  // newest arm returns DIRECTLY -- skips the npeLodClearCc common tail
    } else {
        return 1;  // unknown version magic: success WITHOUT loading (binary behavior)
    }
    npeLodClearCc(lod);  // common tail for every arm that falls through
    return 1;
}

// Exact port of get_particle_parameter_blend_doit (PREVIEW MANAGER 0x402BE7E0):
// UPGRADED: mods -- get_particle_parameter_blend_doit is hookable
inline void get_particle_parameter_blend_doit(float blendRatio, ParticleParameter* out, int64_t emitterClass,
                                              int64_t lodPtr, int32_t emitterIndex) {
    AOM_MOD_HOOK(get_particle_parameter_blend_doit, blendRatio, out, emitterClass, lodPtr, emitterIndex);
    int32_t emClassPtr = static_cast<int32_t>(emitterClass);
    ::manager::ParticleEffectLod* const emClassPtrObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(emClassPtr));
    int32_t emitterData = static_cast<int32_t>(emClassPtrObj->effects.addr) + emitterIndex * 0x1bc;
    ::manager::ParticleEffect* const emitterDataObj =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(emitterData));

    if (lodPtr == 0) {
        // No blend - direct copy from primary emitter
        out->spawnHeight = emClassPtrObj->spawnHeight;
        out->spawnOffsetScale = emClassPtrObj->spawnOffsetScale;
        out->spawnLimit = emitterDataObj->spawnLimit;
        out->dirSpread = emitterDataObj->dirSpread;
        out->spawnRate = emitterDataObj->spawnRate;
        out->spawnRateRandom = emitterDataObj->spawnRateRandom;
        out->life = emitterDataObj->life;
        out->lifeRandom = emitterDataObj->lifeRandom;
        out->fadeInTime = emitterDataObj->fadeInTime;
        out->fadeInTimeRandom = emitterDataObj->fadeInTimeRandom;
        out->fadeOutTime = emitterDataObj->fadeOutTime;
        out->fadeOutTimeRandom = emitterDataObj->fadeOutTimeRandom;
        out->speed = emitterDataObj->speed;
        out->speedRandom = emitterDataObj->speedRandom;
        out->accel = emitterDataObj->accel;
        out->velocityDamp = emitterDataObj->velocityDamp;
        out->accelSwitchTime = emitterDataObj->accelSwitchTime;
        out->accelLate = emitterDataObj->accelLate;
        out->velocityDampLate = emitterDataObj->velocityDampLate;
        out->emitterVelocityInherit = emitterDataObj->emitterVelocityInherit;
        out->gravity = emitterDataObj->gravity;
        out->size = emitterDataObj->size;
        out->sizeRandom = emitterDataObj->sizeRandom;
        out->sizeVelocity = emitterDataObj->sizeVelocity;
        out->sizeVelocityRandom = emitterDataObj->sizeVelocityRandom;
        out->sizeAccel = emitterDataObj->sizeAccel;
        out->sizeDamp = emitterDataObj->sizeDamp;
        out->sizeSwitchTime = emitterDataObj->sizeSwitchTime;
        out->sizeAccelLate = emitterDataObj->sizeAccelLate;
        out->sizeDampLate = emitterDataObj->sizeDampLate;
        out->colorR = emitterDataObj->colorR;
        out->colorRRandom = emitterDataObj->colorRRandom;
        out->colorRVelocity = emitterDataObj->colorRVelocity;
        out->colorRVelocityRandom = emitterDataObj->colorRVelocityRandom;
        out->colorRAccel = emitterDataObj->colorRAccel;
        out->colorRDamp = emitterDataObj->colorRDamp;
        out->colorG = emitterDataObj->colorG;
        out->colorGRandom = emitterDataObj->colorGRandom;
        out->colorGVelocity = emitterDataObj->colorGVelocity;
        out->colorGVelocityRandom = emitterDataObj->colorGVelocityRandom;
        out->colorGAccel = emitterDataObj->colorGAccel;
        out->colorGDamp = emitterDataObj->colorGDamp;
        out->colorB = emitterDataObj->colorB;
        out->colorBRandom = emitterDataObj->colorBRandom;
        out->colorBVelocity = emitterDataObj->colorBVelocity;
        out->colorBVelocityRandom = emitterDataObj->colorBVelocityRandom;
        out->colorBAccel = emitterDataObj->colorBAccel;
        out->colorBDamp = emitterDataObj->colorBDamp;
        out->spawnOffsetRandomX = emitterDataObj->spawnOffsetRandomX;
        out->spawnOffsetRandomY = emitterDataObj->spawnOffsetRandomY;
        out->spawnOffsetRandomZ = emitterDataObj->spawnOffsetRandomZ;
        out->orbitSpeed = emitterDataObj->orbitSpeed;
        out->orbitSpeedRandom = emitterDataObj->orbitSpeedRandom;
        out->orbitAccel = emitterDataObj->orbitAccel;
        out->orbitDamp = emitterDataObj->orbitDamp;
        out->rotationVelocity = emitterDataObj->rotationVelocity;
        out->rotationVelocityRandom = emitterDataObj->rotationVelocityRandom;
        out->rotationAccel = emitterDataObj->rotationAccel;
        out->rotationDamp = emitterDataObj->rotationDamp;
        out->rotationSwitchTime = emitterDataObj->rotationSwitchTime;
        out->rotationAccelLate = emitterDataObj->rotationAccelLate;
        out->rotationDampLate = emitterDataObj->rotationDampLate;
        out->trailLength = emitterDataObj->trailLength;
        out->trailLengthRandom = emitterDataObj->trailLengthRandom;
        out->trailVelocity = emitterDataObj->trailVelocity;
        out->trailVelocityRandom = emitterDataObj->trailVelocityRandom;
        out->trailAccel = emitterDataObj->trailAccel;
        out->trailDamp = emitterDataObj->trailDamp;
        out->alpha = emitterDataObj->alpha;
        out->alphaRandom = emitterDataObj->alphaRandom;
        out->posJitter = emitterDataObj->posJitter;
        out->bounceVelocityDamp = emitterDataObj->bounceVelocityDamp;
        out->bounceAccelDamp = emitterDataObj->bounceAccelDamp;
        out->spawnOffsetX = emitterDataObj->spawnOffsetX;
        out->spawnOffsetY = emitterDataObj->spawnOffsetY;
        out->spawnOffsetZ = emitterDataObj->spawnOffsetZ;
        out->ceilingVelocityDamp = emitterDataObj->ceilingVelocityDamp;
        out->ceilingAccelDamp = emitterDataObj->ceilingAccelDamp;
        out->ceilingAlphaScale = emitterDataObj->ceilingAlphaScale;
        out->floorVelocityDamp = emitterDataObj->floorVelocityDamp;
        out->floorAccelDamp = emitterDataObj->floorAccelDamp;
        out->floorAlphaScale = emitterDataObj->floorAlphaScale;
        out->startAngle = emitterDataObj->startAngle;
        out->axisXY = emitterDataObj->axisXY;
        out->axisXYRandom = emitterDataObj->axisXYRandom;
        out->emitterVelocityInheritRandom = emitterDataObj->emitterVelocityInheritRandom;
        out->gravityRandom = emitterDataObj->gravityRandom;
        out->radiateRangeCoefficient = emitterDataObj->radiateRangeCoefficient;
    } else {
        // Blend between two parameter sets
        int32_t lodData = static_cast<int32_t>(lodPtr);
        ::manager::ParticleEffectLod* const lodDataObj =
            ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(lodData));
        ::manager::ParticleEffect* blendData = ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(
            static_cast<std::uint32_t>(getArrayElementWithClampToLast(emClassPtr, lodData, emitterData,
                                                                      emitterIndex)));  // 0x4010E83C, a1 = lodPtr
        float weight1, weight2_arr[3];
        splitFloatFractionalPart(blendRatio, &weight1, weight2_arr);
        float w1 = weight1, w2 = weight2_arr[0];

        // Blend all 88 parameters
        out->spawnHeight = w1 * emClassPtrObj->spawnHeight + w2 * lodDataObj->spawnHeight;
        out->spawnOffsetScale = w1 * emClassPtrObj->spawnOffsetScale + w2 * lodDataObj->spawnOffsetScale;
        // 0x4010E89C..B8: an integer field, cvt.s.w in and cvt.w.s out, stored as integer bits.
        out->spawnLimit = static_cast<int32_t>(w1 * static_cast<float>(emitterDataObj->spawnLimit) +
                                               w2 * static_cast<float>(blendData->spawnLimit));
        out->dirSpread = w1 * emitterDataObj->dirSpread + w2 * blendData->dirSpread;
        out->spawnRate = w1 * emitterDataObj->spawnRate + w2 * blendData->spawnRate;
        out->spawnRateRandom = w1 * emitterDataObj->spawnRateRandom + w2 * blendData->spawnRateRandom;
        out->life = w1 * emitterDataObj->life + w2 * blendData->life;
        out->lifeRandom = w1 * emitterDataObj->lifeRandom + w2 * blendData->lifeRandom;
        out->fadeInTime = w1 * emitterDataObj->fadeInTime + w2 * blendData->fadeInTime;
        out->fadeInTimeRandom = w1 * emitterDataObj->fadeInTimeRandom + w2 * blendData->fadeInTimeRandom;
        out->fadeOutTime = w1 * emitterDataObj->fadeOutTime + w2 * blendData->fadeOutTime;
        out->fadeOutTimeRandom = w1 * emitterDataObj->fadeOutTimeRandom + w2 * blendData->fadeOutTimeRandom;
        out->speed = w1 * emitterDataObj->speed + w2 * blendData->speed;
        out->speedRandom = w1 * emitterDataObj->speedRandom + w2 * blendData->speedRandom;
        out->accel = w1 * emitterDataObj->accel + w2 * blendData->accel;
        out->velocityDamp = w1 * emitterDataObj->velocityDamp + w2 * blendData->velocityDamp;
        // Special handling for param 16 (only blend if both positive)
        float v16a = emitterDataObj->accelSwitchTime;
        float v16b = blendData->accelSwitchTime;
        out->accelSwitchTime = (v16a > 0.0f && v16b > 0.0f) ? (w1 * v16a + w2 * v16b) : v16a;
        out->accelLate = w1 * emitterDataObj->accelLate + w2 * blendData->accelLate;
        out->velocityDampLate = w1 * emitterDataObj->velocityDampLate + w2 * blendData->velocityDampLate;
        out->emitterVelocityInherit =
            w1 * emitterDataObj->emitterVelocityInherit + w2 * blendData->emitterVelocityInherit;
        out->gravity = w1 * emitterDataObj->gravity + w2 * blendData->gravity;
        out->size = w1 * emitterDataObj->size + w2 * blendData->size;
        out->sizeRandom = w1 * emitterDataObj->sizeRandom + w2 * blendData->sizeRandom;
        out->sizeVelocity = w1 * emitterDataObj->sizeVelocity + w2 * blendData->sizeVelocity;
        out->sizeVelocityRandom = w1 * emitterDataObj->sizeVelocityRandom + w2 * blendData->sizeVelocityRandom;
        out->sizeAccel = w1 * emitterDataObj->sizeAccel + w2 * blendData->sizeAccel;
        out->sizeDamp = w1 * emitterDataObj->sizeDamp + w2 * blendData->sizeDamp;
        // Special handling for param 27
        float v27a = emitterDataObj->sizeSwitchTime;
        float v27b = blendData->sizeSwitchTime;
        out->sizeSwitchTime = (v27a > 0.0f && v27b > 0.0f) ? (w1 * v27a + w2 * v27b) : v27a;
        out->sizeAccelLate = w1 * emitterDataObj->sizeAccelLate + w2 * blendData->sizeAccelLate;
        out->sizeDampLate = w1 * emitterDataObj->sizeDampLate + w2 * blendData->sizeDampLate;
        out->colorR = w1 * emitterDataObj->colorR + w2 * blendData->colorR;
        out->colorRRandom = w1 * emitterDataObj->colorRRandom + w2 * blendData->colorRRandom;
        out->colorRVelocity = w1 * emitterDataObj->colorRVelocity + w2 * blendData->colorRVelocity;
        out->colorRVelocityRandom = w1 * emitterDataObj->colorRVelocityRandom + w2 * blendData->colorRVelocityRandom;
        out->colorRAccel = w1 * emitterDataObj->colorRAccel + w2 * blendData->colorRAccel;
        out->colorRDamp = w1 * emitterDataObj->colorRDamp + w2 * blendData->colorRDamp;
        out->colorG = w1 * emitterDataObj->colorG + w2 * blendData->colorG;
        out->colorGRandom = w1 * emitterDataObj->colorGRandom + w2 * blendData->colorGRandom;
        out->colorGVelocity = w1 * emitterDataObj->colorGVelocity + w2 * blendData->colorGVelocity;
        out->colorGVelocityRandom = w1 * emitterDataObj->colorGVelocityRandom + w2 * blendData->colorGVelocityRandom;
        out->colorGAccel = w1 * emitterDataObj->colorGAccel + w2 * blendData->colorGAccel;
        out->colorGDamp = w1 * emitterDataObj->colorGDamp + w2 * blendData->colorGDamp;
        out->colorB = w1 * emitterDataObj->colorB + w2 * blendData->colorB;
        out->colorBRandom = w1 * emitterDataObj->colorBRandom + w2 * blendData->colorBRandom;
        out->colorBVelocity = w1 * emitterDataObj->colorBVelocity + w2 * blendData->colorBVelocity;
        out->colorBVelocityRandom = w1 * emitterDataObj->colorBVelocityRandom + w2 * blendData->colorBVelocityRandom;
        out->colorBAccel = w1 * emitterDataObj->colorBAccel + w2 * blendData->colorBAccel;
        out->colorBDamp = w1 * emitterDataObj->colorBDamp + w2 * blendData->colorBDamp;
        out->spawnOffsetRandomX = w1 * emitterDataObj->spawnOffsetRandomX + w2 * blendData->spawnOffsetRandomX;
        out->spawnOffsetRandomY = w1 * emitterDataObj->spawnOffsetRandomY + w2 * blendData->spawnOffsetRandomY;
        out->spawnOffsetRandomZ = w1 * emitterDataObj->spawnOffsetRandomZ + w2 * blendData->spawnOffsetRandomZ;
        out->orbitSpeed = w1 * emitterDataObj->orbitSpeed + w2 * blendData->orbitSpeed;
        out->orbitSpeedRandom = w1 * emitterDataObj->orbitSpeedRandom + w2 * blendData->orbitSpeedRandom;
        out->orbitAccel = w1 * emitterDataObj->orbitAccel + w2 * blendData->orbitAccel;
        out->orbitDamp = w1 * emitterDataObj->orbitDamp + w2 * blendData->orbitDamp;
        out->rotationVelocity = w1 * emitterDataObj->rotationVelocity + w2 * blendData->rotationVelocity;
        out->rotationVelocityRandom =
            w1 * emitterDataObj->rotationVelocityRandom + w2 * blendData->rotationVelocityRandom;
        out->rotationAccel = w1 * emitterDataObj->rotationAccel + w2 * blendData->rotationAccel;
        out->rotationDamp = w1 * emitterDataObj->rotationDamp + w2 * blendData->rotationDamp;
        // Special handling for param 59
        float v59a = emitterDataObj->rotationSwitchTime;
        float v59b = blendData->rotationSwitchTime;
        out->rotationSwitchTime = (v59a > 0.0f && v59b > 0.0f) ? (w1 * v59a + w2 * v59b) : v59a;
        out->rotationAccelLate = w1 * emitterDataObj->rotationAccelLate + w2 * blendData->rotationAccelLate;
        out->rotationDampLate = w1 * emitterDataObj->rotationDampLate + w2 * blendData->rotationDampLate;
        out->trailLength = w1 * emitterDataObj->trailLength + w2 * blendData->trailLength;
        out->trailLengthRandom = w1 * emitterDataObj->trailLengthRandom + w2 * blendData->trailLengthRandom;
        out->trailVelocity = w1 * emitterDataObj->trailVelocity + w2 * blendData->trailVelocity;
        out->trailVelocityRandom = w1 * emitterDataObj->trailVelocityRandom + w2 * blendData->trailVelocityRandom;
        out->trailAccel = w1 * emitterDataObj->trailAccel + w2 * blendData->trailAccel;
        out->trailDamp = w1 * emitterDataObj->trailDamp + w2 * blendData->trailDamp;
        out->alpha = w1 * emitterDataObj->alpha + w2 * blendData->alpha;
        out->alphaRandom = w1 * emitterDataObj->alphaRandom + w2 * blendData->alphaRandom;
        out->posJitter = w1 * emitterDataObj->posJitter + w2 * blendData->posJitter;
        out->bounceVelocityDamp = w1 * emitterDataObj->bounceVelocityDamp + w2 * blendData->bounceVelocityDamp;
        out->bounceAccelDamp = w1 * emitterDataObj->bounceAccelDamp + w2 * blendData->bounceAccelDamp;
        out->spawnOffsetX = w1 * emitterDataObj->spawnOffsetX + w2 * blendData->spawnOffsetX;
        out->spawnOffsetY = w1 * emitterDataObj->spawnOffsetY + w2 * blendData->spawnOffsetY;
        out->spawnOffsetZ = w1 * emitterDataObj->spawnOffsetZ + w2 * blendData->spawnOffsetZ;
        out->ceilingVelocityDamp = w1 * emitterDataObj->ceilingVelocityDamp + w2 * blendData->ceilingVelocityDamp;
        out->ceilingAccelDamp = w1 * emitterDataObj->ceilingAccelDamp + w2 * blendData->ceilingAccelDamp;
        out->ceilingAlphaScale = w1 * emitterDataObj->ceilingAlphaScale + w2 * blendData->ceilingAlphaScale;
        out->floorVelocityDamp = w1 * emitterDataObj->floorVelocityDamp + w2 * blendData->floorVelocityDamp;
        out->floorAccelDamp = w1 * emitterDataObj->floorAccelDamp + w2 * blendData->floorAccelDamp;
        out->floorAlphaScale = w1 * emitterDataObj->floorAlphaScale + w2 * blendData->floorAlphaScale;
        out->startAngle = w1 * emitterDataObj->startAngle + w2 * blendData->startAngle;
        out->axisXY = w1 * emitterDataObj->axisXY + w2 * blendData->axisXY;
        out->axisXYRandom = w1 * emitterDataObj->axisXYRandom + w2 * blendData->axisXYRandom;
        out->emitterVelocityInheritRandom =
            w1 * emitterDataObj->emitterVelocityInheritRandom + w2 * blendData->emitterVelocityInheritRandom;
        out->gravityRandom = w1 * emitterDataObj->gravityRandom + w2 * blendData->gravityRandom;
        out->radiateRangeCoefficient =
            w1 * emitterDataObj->radiateRangeCoefficient + w2 * blendData->radiateRangeCoefficient;
    }
}

// Exact port of get_particle_parameter_blend_disp (PREVIEW MANAGER 0x402BF420):
// UPGRADED: mods -- get_particle_parameter_blend_disp is hookable
inline void get_particle_parameter_blend_disp(float blendWeight, float* out, int32_t emitterClassRaw, int64_t lodPtr,
                                              int32_t emitterIndex) {
    AOM_MOD_HOOK(get_particle_parameter_blend_disp, blendWeight, out, emitterClassRaw, lodPtr, emitterIndex);
    ::manager::ParticleEffectLod* const emitterClass =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(emitterClassRaw));
    ::manager::ParticleEffect* primaryData = &emitterClass->effects.get()[emitterIndex];

    if (lodPtr == 0) {
        *out = primaryData->innerSizeRatio;
        return;
    }

    ::manager::ParticleEffectLod* lodPtrInt =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(lodPtr));
    ::manager::ParticleEffect* secondaryData;

    if (lodPtrInt->effectCount - 1 < emitterIndex) {
        secondaryData = &lodPtrInt->effects.get()[lodPtrInt->effectCount - 1];
    } else {
        secondaryData = &lodPtrInt->effects.get()[emitterIndex];
    }

    float weight1, weight2;
    if (blendWeight < 0.0f) {
        weight2 = blendWeight + 1.0f;
        weight1 = 0.0f;
    } else if (blendWeight < 1.0f) {
        weight2 = 1.0f - blendWeight;
        weight1 = blendWeight;
    } else {
        weight2 = 0.0f;
        weight1 = blendWeight;
    }

    *out = weight2 * primaryData->innerSizeRatio + weight1 * secondaryData->innerSizeRatio;
}

inline void spriteDrawNoTex(int x, int y, int w, int h, int z, int r, int g, int b, int a);

inline void spriteDrawUVSensitive(int x, int y, int w, int h, int z, int u0, int v0, int u1, int v1, int r, int g,
                                  int b, int a);
inline void texGetSize(int texPtr, int* outWidth, int* outHeight);

// Exact port of windowSpriteNoTex (RETAIL MANAGER 0x402DCDA8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402CEB00 -- display layer 30 (retail renumbered the layers)
// UPGRADED: mods -- windowSpriteNoTex is hookable
inline int32_t windowSpriteNoTex(int32_t window, const float* rect, const uint32_t* blink, float z) {
    AOM_MOD_HOOK(windowSpriteNoTex, window, rect, blink, z);
    ::kernel::iosDlPushLayer(30);  // 402dcdf4
    ::kernel::gsRegBegin();
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x30000);

    int zInt = static_cast<int>(z);

    float winX0 = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(window))->scrollX;
    float winY0 = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(window))->scrollY;
    float winW = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(window))->clientRect[2];
    float winH = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(window))->clientRect[3];

    int x = static_cast<int>((rect[0] + winX0) - winW * 0.5f);
    int y = static_cast<int>((rect[1] + winY0) - winH * 0.5f);

    int w = (rect[2] != 0.0f) ? static_cast<int>(rect[2]) : static_cast<int>(winW + 1.0f);
    int h = (rect[3] != 0.0f) ? static_cast<int>(rect[3]) : static_cast<int>(winH + 1.0f);

    spriteDrawNoTex(x, y, w, h, zInt, static_cast<int>(blink[0]), static_cast<int>(blink[1]),
                    static_cast<int>(blink[2]), static_cast<int>(blink[3]));

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x5140b);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
    return 0;  // v0 at return is undefined (iosDlPopLayer is void); never consumed by any caller.
}

// Exact port of windowSprite (RETAIL MANAGER 0x402DCF10)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402CEC68 -- display layer 30 (retail renumbered the layers)
// UPGRADED: mods -- windowSprite is hookable
// UNRECOVERABLE: the PS2 EABI draws GPR and FP argument registers from INDEPENDENT pools, so the
// source position of the float among the four integer parameters is not decidable from this
// binary -- (a0,a1,a2,a3,f12) and any interleaving compile identically. CHOICE, with its
// tie-breaker: the float is placed LAST, matching the sibling windowSpriteNoTex above
// (int32_t, const float*, const uint32_t*, float z), which shares this function's first three
// argument shapes. Every future call site must agree with this order.
//
// UNBLOCKED 2026-09-01: spriteDrawUVSensitive is now respelled at its true 13-argument signature
// and renderSubWindowElements' UV-sensitive call site (window.h)
// re-derived to match. windowSprite's own call site (image 0x4011EDF4) reads t0=Z (this
// function's own z, int-cast), t1=U0/t2=V0 = texInfoPtr[0]/[2] off the handle chase above,
// t3=U1/stack+0=V1 = ((texWidth-1)<<4)+U0 / ((texHeight-1)<<4)+V0 (texWidth/texHeight from
// texGetSize), and stack+8/16/24/32 = R/G/B/A = blink[0..2]>>1, blink[3] unshifted -- the same
// asymmetric halving as renderSubWindowElements' UV-sensitive call site. The w/h zero-fallback
// here is `(int)winW` / `(int)winH` with NO +1 (unlike windowSpriteNoTex's `winW+1.0f` --
// different function, different binary behavior, verified independently at 4011ed78/98: a plain
// cvt.w.s with no preceding add.s). texHandle==0 (checked 4011ecc0) skips the whole body and
// returns straight to the epilogue (v0 undefined at return, same as windowSpriteNoTex -- no
// caller in this tree consumes it).
// >> 2026-09-01, SECOND correction. The body that briefly stood here is REMOVED again and the
//    declaration restored, because one callee is not satisfiable: texTransRequest (0x4022C7A8)
//    is `skip` under rule 4(a) -- a GIF/DMA texture upload that allocates a 32-byte DL packet and
//    fills GIF tag fields, whose host equivalent is bgfx::createTexture2D behind asset_backend.h,
//    NOT a callable symbol. Wiring it produced a hard LNK2019 on main:
//        main.obj : error LNK2019: unresolved external symbol texTransRequest
//                   referenced in manager::windowSprite
//    The report that landed the body listed texTransRequest among callees that "already existed";
//    a declaration existed, a definition did not. Pre-flight must check for a DEFINITION IN A LIVE
//    TU, not merely a visible name.
//
//    What DID close: its arity blocker. spriteDrawUVSensitive is now respelled at its true 13
//    arguments (x,y,w,h,z,u0,v0,u1,v1,r,g,b,a -- verified per-register, no COP1 anywhere, so the
//    EABI pool ambiguity is absent), and the elemType==3 call site in window.h was re-derived,
//    which exposed a second real bug there: R/G/B/A at currentElement+0x70/74/78/7c were never
//    read, and V1 was defaulted to 0 instead of ((texHeight-1)<<4)+V0.
//
//    REMAINING BLOCKER, the only one: texTransRequest needs a host-equivalent body behind a
//    *_backend.h before this function can be completed. That is port-ps2-integrator work.
//
// >> 2026-09-01, THIRD pass -- UNBLOCKED and PORTED. texTransRequest now has an `extern "C"
//    inline` definition at true global scope in src/manager/asset/asset_backend.h (a rule-4(a)
//    host no-op: bgfx already uploaded the texture at load time, matching the STATIC-CELL CENSUS
//    finding above that the queue this call used to build has zero host consumers), included by
//    manager_active.h, well before the include that reaches this file, so it is
//    visible and DEFINED by the time this TU compiles. Full trace of 0x4011EC68..0x4011EE38:
//    texHandle==0 short-circuits to the epilogue (v0 undefined, matches windowSpriteNoTex).
//    Otherwise: iosDlPushLayer(0x1d); texTransRequest(texHandle,3,0); texGetSize(texHandle,&w,&h);
//    gsRegBegin(); texInfoPtr = *(uint16_t**)(*(int*)(texHandle+0x20)+0xc) [4011ecf8/ed08, the
//    IDENTICAL chase renderSubWindowElements uses in window.h]; gsReg(0x47,0x30000); zInt=(int)z
//    (t0 @4011ed14, never clobbered before the call); x/y = (rect[0..1]+winX0/Y0)-winW/H*0.5f,
//    same formula as windowSpriteNoTex; w/h default to rect[2]/[3] when nonzero, else plain
//    (int)winW/(int)winH with NO +1 (verified @4011ed78/98: cvt.w.s with no preceding add.s --
//    different from windowSpriteNoTex's +1.0f); u0/v0 = texInfoPtr[0]/[2]; u1/v1 =
//    ((texWidth/texHeight-1)<<4)+u0/v0; r/g/b = blink[0..2]>>1, a = blink[3] unshifted (asymmetric,
//    matches window.h's UV-sensitive call site); spriteDrawUVSensitive(x,y,w,h,zInt,u0,v0,u1,v1,
//    r,g,b,a); gsReg(0x47,0x5140b); gsRegEnd(); iosDlPopLayer(). Returns 0 -- v0 undefined at the
//    real `jr ra` (iosDlPopLayer is void); no caller in this tree reads it.
inline int32_t windowSprite(int32_t window, const float* rect, const uint32_t* blink, int32_t texHandle, float z) {
    AOM_MOD_HOOK(windowSprite, window, rect, blink, texHandle, z);
    if (texHandle == 0) {
        return 0;  // v0 undefined at the epilogue in the binary (4011ecc0 skips straight there).
    }

    ::kernel::iosDlPushLayer(30);  // 402dcf40
    texTransRequest(texHandle, 3, 0);

    int texWidth = 0, texHeight = 0;
    texGetSize(texHandle, &texWidth, &texHeight);

    ::kernel::gsRegBegin();

    // Same texture-handle chase as renderSubWindowElements (window.h): resource ptr at
    // texHandle+0x20, then the UV-info sub-struct at resource+0xc.
    // 4011ecf8 `lw v1,32(s0)` then 4011ed08 `lw s0,12(v1)` -- both 4-byte.
    uint16_t* texInfoPtr = ::kernel::ps2mem::ps2ptr<uint16_t>(
        ::kernel::ps2mem::ps2ptr<::manager::NtoHeader>(
            ::kernel::ps2mem::ps2ptr<::manager::TexObject>(static_cast<std::uint32_t>(texHandle))->ntoHeader)
            ->clutRecord);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x30000);

    int zInt = static_cast<int>(z);

    float winX0 = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(window))->scrollX;
    float winY0 = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(window))->scrollY;
    float winW = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(window))->clientRect[2];
    float winH = ::kernel::ps2mem::ps2ptr<::manager::WindowClass>(static_cast<std::uint32_t>(window))->clientRect[3];

    int x = static_cast<int>((rect[0] + winX0) - winW * 0.5f);
    int y = static_cast<int>((rect[1] + winY0) - winH * 0.5f);

    // Zero-fallback here is (int)winW / (int)winH with NO +1 -- unlike windowSpriteNoTex's
    // winW+1.0f/winH+1.0f (verified independently at 4011ed78/98: a plain cvt.w.s with no
    // preceding add.s -- different function, different binary behavior).
    int w = (rect[2] != 0.0f) ? static_cast<int>(rect[2]) : static_cast<int>(winW);
    int h = (rect[3] != 0.0f) ? static_cast<int>(rect[3]) : static_cast<int>(winH);

    uint16_t u0 = texInfoPtr[0];
    uint16_t v0 = texInfoPtr[2];
    int u1 = ((texWidth - 1) << 4) + u0;
    int v1 = ((texHeight - 1) << 4) + v0;

    int r = static_cast<int>(blink[0] >> 1);
    int g = static_cast<int>(blink[1] >> 1);
    int b = static_cast<int>(blink[2] >> 1);
    int a = static_cast<int>(blink[3]);

    spriteDrawUVSensitive(x, y, w, h, zInt, u0, v0, u1, v1, r, g, b, a);

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x5140b);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
    return 0;  // v0 undefined at the real epilogue; no caller in this tree consumes it.
}

// Exact port of GetScreenRadiusParticle (PREVIEW MANAGER 0x402D9C60)
// UPGRADED: mods -- GetScreenRadiusParticle is hookable
//   f12 in z, and w = 1.0.  UNRECOVERABLE: cross-pool arg order (GPR pool {a0=ctx} vs FP
//   pool {f12, f13} are independent on PS2); chosen (ctx, f12, f13) to match the sole
//   caller get_particle_lod_base_size (a0 = camera ctx, f12 = emitter+0x130 dist, f13 = 1.0f).
inline float GetScreenRadiusParticle(const CameraContext* ctx, float distance, float radius) {
    AOM_MOD_HOOK(GetScreenRadiusParticle, ctx, distance, radius);
    using namespace vu0;

    vec4f point = {radius, 0.0f, distance, 1.0f};  // sp+16 quad -> vf8

    const ::kernel::Mat4* matrix = reinterpret_cast<const ::kernel::Mat4*>(ctx->matrixC0);
    vec4f vf14 = load(matrix->m[0]);
    vec4f vf15 = load(matrix->m[1]);
    vec4f vf16 = load(matrix->m[2]);
    vec4f vf17 = load(matrix->m[3]);

    // vmulabc.xyzw.x ACC,vf14,vf8 / vmaddabc.y / vmaddabc.z / vmaddbc.w -> vf10
    vec4f result = mat4_mul_vec4(vf14, vf15, vf16, vf17, point);

    return (::vu0::ps2_div(result.x, result.w)) - 2048.0f;  // div.s / sub.s 0x45000000
}

extern "C" int32_t boot_particle_emitter(int32_t node, int32_t geoPtr, int32_t delFn, int32_t subLink);  // 0x402B9048
int64_t CreateSubLinkObjByGeometryPointer(int64_t geoPtr, int32_t geoSize);                              // 0x4028FD20
void SetSubLinkObjDeleteFuncInfo(uint8_t* obj, int32_t deleteFunc, const void* infoSrc,
                                 int64_t infoSize);  // 0x4028FCA8
// Exact port of SequenceKickParticle (PREVIEW MANAGER 0x402E1E00)
// UPGRADED: mods -- SequenceKickParticle is hookable
inline int32_t SequenceKickParticle(int32_t particleId, int32_t geoPtr) {
    AOM_MOD_HOOK(SequenceKickParticle, particleId, geoPtr);
    int32_t subLink = static_cast<int32_t>(CreateSubLinkObjByGeometryPointer(geoPtr, 8));  // 40131e20
    if (subLink == 0)
        return 0;
    int32_t handle = boot_particle_emitter(
        particleId, geoPtr,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::SequenceKickParticleRelease),
        subLink);  // 40131e44
    if (handle == -1)
        return 0;
    if (handle == 0) {
        ::kernel::isysRequestDeleteObj(subLink);  // 40131e80
        return 0;
    }
    // sp+0, in the low-4GB arena.
    static thread_local const std::uintptr_t s_buf = ::kernel::ps2mem::createPartition(8, 0x10);
    int32_t* const buf = reinterpret_cast<int32_t*>(s_buf);
    buf[0] = handle;
    buf[1] = particleId;
    SetSubLinkObjDeleteFuncInfo(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subLink)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::subLinkDeleteParticle), buf,
        8);  // 40131e9c
    return subLink;
}

// Exact port of SequenceKickParticleRelease (PREVIEW MANAGER 0x402E1F40), unnamed FUN_402e1f40
// Name invented: not in the binary
// UPGRADED: mods -- SequenceKickParticleRelease is hookable
// The emitter release word SequenceKickParticle passes (a0 = its sub-link object): a tail `j` to
// the reloc-named KERNEL isysRequestDeleteObj, a0 untouched.
inline void SequenceKickParticleRelease(int32_t subLink) {
    AOM_MOD_HOOK(SequenceKickParticleRelease, subLink);
    ::kernel::isysRequestDeleteObj(subLink);  // 40131f4c
}

inline bool stop_particle_emitter_callback(uint8_t* param1, uint8_t* param2);                       // 0x402B9108
inline bool stop_particle_emitter_geometry_pointer_reference(uint64_t param1, uint64_t emitterId);  // 0x402B90D8
// Exact port of subLinkDeleteParticle (PREVIEW MANAGER 0x402E1EF8)
// Name invented: not in the binary
// UPGRADED: mods -- subLinkDeleteParticle is hookable
// SequenceKickParticle's sub-link delete function; info = {emitter handle, particle id}.
inline void subLinkDeleteParticle(int32_t a0 /*a0: not read*/, int32_t info) {
    AOM_MOD_HOOK(subLinkDeleteParticle, a0, info);
    namespace pm = ::kernel::ps2mem;
    const ::manager::ParticleSubLinkInfo* const i =
        pm::ps2ptr<const ::manager::ParticleSubLinkInfo>(static_cast<uint32_t>(info));
    stop_particle_emitter_callback(pm::ps2ptr<uint8_t>(i->particleId), pm::ps2ptr<uint8_t>(i->emitterHandle));
    end_particle_emitter(static_cast<int32_t>(i->particleId), static_cast<int32_t>(i->emitterHandle), 1);
    stop_particle_emitter_geometry_pointer_reference(
        static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(i->particleId))),
        static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(i->emitterHandle))));
}

// Exact port of mpegFree (PREVIEW MANAGER 0x402E49D0)
// UPGRADED: mods -- mpegFree is hookable
inline void mpegFree(int32_t handle) {
    AOM_MOD_HOOK(mpegFree, handle);
    ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(handle)));
}

#include "../../kernel/math/ios_math_constants.h"
#include "../video/mpeg_chk_playing.h"
#include "../geometry/layout_class_struct.h"
#include "particle_effect_struct.h"
#include "../collision/collision_db_header_struct.h"
#include "../collision/collision_point_struct.h"
