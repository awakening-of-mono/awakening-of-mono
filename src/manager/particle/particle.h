#pragma once

#include <cstdint>
#include "../../kernel/isys/sheet_header_struct.h"
#include <cstring>
#include <cstdio>  // std::fprintf -- the PS2 `break` at 0x40109F08 in getParticleEffectLodScale
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_matrix.h"
#include "particle_effect_struct.h"
#include "particle_step_struct.h"
#include "../camera/camera_context.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "particle_effect_struct.h"
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

#ifndef PARTICLE_MANAGER_STATE_DEFINED
#define PARTICLE_MANAGER_STATE_DEFINED
struct ParticleManagerState {
    int32_t packetPtr;   // +0x00  path-1 DMA packet base (ptclmanBegin 0x4021DB88)
    int32_t entryIndex;  // +0x04  entry index; +5 per MatPacket, +13 per EnvPacket
    // +0x08  the microcode-7 mode: ptclmanBuildEnvPacket stores its a1 here (4006dc70
    // `sw s1,8(s5)`), and ptclmanBuildVtxPacket (4006D950) indexes the 9-entry jump table at
    // 0x40316080 with it.
    int32_t primMode;
};
#endif  // PARTICLE_MANAGER_STATE_DEFINED
inline ParticleManagerState g_ptclmanState = {0, 0, 0};

void* malloc_from_root_partition(size_t size);  // manager/util/malloc_from_root_partition.h

// Exact port of initParticleMatrices (PREVIEW MANAGER 0x402BA198)
// Name invented: not in the binary
// UPGRADED: mods -- initParticleMatrices is hookable
inline void initParticleMatrices() {
    AOM_MOD_HOOK(initParticleMatrices);
    uint8_t* const base = reinterpret_cast<uint8_t*>(globalXformMatrix());
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(base));  // 402BA1AC
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(
        reinterpret_cast<::manager::GlobalXformBlock*>(base)->matrix40));  // 402BA1B4
    ::manager::GlobalXformBlock* const blk = reinterpret_cast<::manager::GlobalXformBlock*>(base);
    blk->waterFound = 0;          // 402BA1BC
    blk->fogUnderWater = 0;       // 402BA1C0
    blk->waterSurfaceY = 0;       // 402BA1C4
    blk->prevWaterSurfaceY = 0;   // 402BA1C8
    blk->waterSurfaceYDelta = 0;  // 402BA1CC
}

// get_particle_geodispobj_group (0x402b9e48): canonical in particle_effect.h

// Exact port of get_particle_effect_id_from_sheet (PREVIEW MANAGER 0x402b9320):
// UPGRADED: mods -- get_particle_effect_id_from_sheet is hookable
//   Identity function — returns parameter unchanged.
// Used as a type adapter or API placeholder in the particle system.
inline uint64_t get_particle_effect_id_from_sheet(uint64_t sheetId) {
    AOM_MOD_HOOK(get_particle_effect_id_from_sheet, sheetId);
    return sheetId;
}

// get_sub_particle_effect_lod_from_sheet (0x402b9390): canonical in particle_effect.h

// get_top_particle_effect_from_lod (0x402b9398): canonical in particle_effect.h

CameraContext* iosgluGetCameraContext();           // 0x40213570
uint32_t clipBySphere(const ::vu0::vec4f* input);  // 0x4020BA40, collision/clip_by_sphere.h:18
uint32_t clipByMinMaxCube(const float* minCorner, const float* maxCorner,
                          const float* clipMatrix);  // 0x4020BAE0

// Exact port of isEmitterClipped (RETAIL MANAGER 0x402C2388)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B4BC8 -- the world->clip matrix is at camera context +0x5A0
// UPGRADED: mods -- isEmitterClipped is hookable
inline int32_t isEmitterClipped(uint8_t* emitterRaw, const uint8_t* shapeRaw) {
    AOM_MOD_HOOK(isEmitterClipped, emitterRaw, shapeRaw);
    const ::manager::ParticleEffectLod* const shape = reinterpret_cast<const ::manager::ParticleEffectLod*>(shapeRaw);
    ::manager::ParticleEmitter* const emitter = reinterpret_cast<::manager::ParticleEmitter*>(emitterRaw);
    using namespace ::vu0;

    bool clipped = false;  // 40104bd4 daddu s0,zero

    // 40104be4/be8/bec/bf0/bf4/bf8: vf6.x = shape->+0x20, vf5 = *(emitter+0x30),
    //   vmulbc.xyz.x -> only xyz scaled, .w untouched.
    const float scale = reinterpret_cast<const float&>(shape->clipCenterScale);
    const vec4f off = load(emitter->direction);
    const vec4f scaled = {off.x * scale, off.y * scale, off.z * scale, off.w};

    // 40104c00/c04/c08/c0c: vf5 = *(emitter+0x10); vadd.xyz -> centre.w keeps *(emitter+0x1c).
    const vec4f base = load(emitter->position);
    alignas(16) float centre[4];
    store(centre, vec4f{base.x + scaled.x, base.y + scaled.y, base.z + scaled.z, base.w});

    const int32_t mode = shape->clipShape;  // 40104c10 lw v1,0(a1)

    if (mode == 1) {  // 40104c1c bne v1,1
        // 40104c2c `swc1 f0,12(sp)` is the jal's delay slot, so the radius lands in centre.w
        // BEFORE clipBySphere reads the quad.
        centre[3] = reinterpret_cast<const float&>(shape->clipRadiusOrSizeX);  // 40104c24
        if (clipBySphere(reinterpret_cast<const vec4f*>(centre)) != 0) {       // 40104c28
            clipped = true;                                                    // 40104c34 (bnel delay)
        }
        return clipped;  // 40104de0 daddu v0,s0
    }
    if (mode != 2) {     // 40104c40 bne v1,a3(=2)
        return clipped;  // 40104c44 v0 = s0 = 0
    }

    const float ex = reinterpret_cast<const float&>(shape->clipRadiusOrSizeX);  // f5
    const float ey = reinterpret_cast<const float&>(shape->clipSizeY);          // f4
    const float ez = reinterpret_cast<const float&>(shape->clipSizeZ);          // f6
    alignas(16) float boxMin[4] = {-ex * 0.5f, -ey * 0.5f, -ez * 0.5f, 0.0f};
    alignas(16) float boxMax[4] = {ex * 0.5f, ey * 0.5f, ez * 0.5f, 0.0f};

    const float* q = &emitter->quaternion[0];  // 40104cd0 lqc2 vf11
    const float i = q[0], j = q[1], k = q[2], s = q[3];
    const float ii = i * i, jj = j * j, kk = k * k;
    const float ij = i * j, ik = i * k, jk = j * k, si = s * i, sj = s * j, sk = s * k;
    alignas(16) float mtx[16];
    mtx[0] = 1 - 2 * (jj + kk);
    mtx[1] = 2 * (ij - sk);
    mtx[2] = 2 * (ik + sj);
    mtx[3] = 0;
    mtx[4] = 2 * (ij + sk);
    mtx[5] = 1 - 2 * (ii + kk);
    mtx[6] = 2 * (jk - si);
    mtx[7] = 0;
    mtx[8] = 2 * (ik - sj);
    mtx[9] = 2 * (jk + si);
    mtx[10] = 1 - 2 * (ii + jj);
    mtx[11] = 0;
    // Row 3 is the centre with w = 1.0.
    mtx[12] = centre[0];
    mtx[13] = centre[1];
    mtx[14] = centre[2];
    mtx[15] = 1.0f;

    // 0x402C2514 `addiu v0,v0,1440`: the world->clip matrix clipBySphere also reads.
    const float* cam = iosgluGetCameraContext()->matrix5A0;
    const vec4f m0 = load(cam), m1 = load(cam + 4), m2 = load(cam + 8), m3 = load(cam + 12);

    // 40104d60..40104dcc: four unrolled rows of
    //   vmulabc.xyzw.x / vmaddabc.xyzw.y / vmaddabc.xyzw.z / vmaddbc.xyzw.w
    // i.e. row-vector x matrix, which is exactly vu0::mat4_mul_vec4.
    alignas(16) float clipMtx[16];
    for (int row = 0; row < 4; ++row) {
        store(clipMtx + row * 4, mat4_mul_vec4(m0, m1, m2, m3, load(mtx + row * 4)));
    }

    clipped = clipByMinMaxCube(boxMin, boxMax, clipMtx) != 0;
    return clipped;  // 40104de0 daddu v0,s0
}

// Exact port of is_emitter_need_disp (PREVIEW MANAGER 0x402b96c8):
// UPGRADED: mods -- is_emitter_need_disp is hookable
inline int32_t is_emitter_need_disp(uint8_t* emitter, const uint8_t* shape) {
    AOM_MOD_HOOK(is_emitter_need_disp, emitter, shape);
    ::manager::ParticleEmitter* const emitterObj = reinterpret_cast<::manager::ParticleEmitter*>(emitter);
    if (!emitter)
        return 0;  // 401096d4 beq s0,zero

    // Check count at +0x124
    if (emitterObj->particles.count < 1)
        return 0;  // 401096e0 blezl

    if (isEmitterClipped(emitter, shape) != 0)
        return 0;  // 401096f0 bne v0,zero

    // Check distance at +0x140
    if (emitterObj->alphaScale > 0.0f)
        return 1;  // 40109700 c.olt.s

    return 0;
}

int32_t strcmp(const char* a, const char* b);  // boot ELF strcmp; host body link/bridges/manager_to_kernel.h

// Global marker value (PS2 RAM 0x40032f94)
extern int32_t DldSysUndefSymbol;

// get_particle_effect_id_by_name (0x402b91f8): the one body is the extern "C" definition in
// src/manager/effects/search_def_by_name.cpp.

// Particle collision debug display flag (PS2 global at 0x40310bc4)
static int32_t g_particleCollisionDebugFlag = 0;

inline int32_t get_particle_emitter_from_emitter_id(int32_t emitterId);

// Exact port of stop_particle_emitter_geometry_pointer_reference (PREVIEW MANAGER 0x402B90D8):
// UPGRADED: mods -- stop_particle_emitter_geometry_pointer_reference is hookable
//   Stops/clears geometry pointer reference in particle emitter.
//   Sets field at offset 0xc4 to 0 in the particle effect structure.
//   returns: true if emitter was valid, false if null
inline bool stop_particle_emitter_geometry_pointer_reference(uint64_t param1, uint64_t emitterId) {
    AOM_MOD_HOOK(stop_particle_emitter_geometry_pointer_reference, param1, emitterId);
    int64_t effect = get_particle_emitter_from_emitter_id(static_cast<int32_t>(emitterId));
    if (effect != 0) {
        reinterpret_cast<ParticleEmitter*>(effect)->geometryPointerReference = 0;
    }
    return effect != 0;
}

// Exact port of splitFloatFractionalPart (PREVIEW MANAGER 0x402BF548)
// Name invented: not in the binary
// UPGRADED: mods -- splitFloatFractionalPart is hookable
//   Computes blend weights from factor. Factor in [-1, 1] range.
//   ratio: factor, outWeight1: output weight1, outWeight2: output weight2
inline void splitFloatFractionalPart(float ratio, float* outWeight1, float* outWeight2) {
    AOM_MOD_HOOK(splitFloatFractionalPart, ratio, outWeight1, outWeight2);
    if (ratio < 0.0f) {
        *outWeight1 = ratio + 1.0f;
        *outWeight2 = 0.0f;
        return;
    }
    if (1.0f <= ratio) {
        *outWeight1 = 0.0f;
        *outWeight2 = ratio;
        return;
    }
    *outWeight1 = 1.0f - ratio;
    *outWeight2 = ratio;
}

// ptclCounterInit (0x4021DE68):
//   Canonical definition in ptclman.h.
//   Redefinition here would cause C2084. Empty stub (just returns) is the binary-correct behaviour.

// External dependencies (declared elsewhere)

CameraContext* iosgluGetCameraContext();  // 0x40213570

int32_t get_particle_camera_follow_attr_from_effect_id(int32_t effectId);
// iosgluGetCameraContext already declared above as CameraContext*.
// ClipPoint: 2 args — point and 4x4 clipMatrix (0x400FD2C0).
uint32_t ClipPoint(const float* point, const float* clipMatrix);
// GetMotionNodeQuaternionPosToolCoord: 5-arg. 0x40237548 reads a2/a3/t0 and forwards a0/a1 to
// the 0x4022df78 worker; a1 is a live 16-byte stack buffer at every MANAGER call site
// (0x400D1B4C, 0x400D83F4, 0x400D86B0, 0x400D89C4) and a3 is an integer register.
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel, int flags);
#ifndef SETGEOMETRYPOINTERNODE_DECL
#define SETGEOMETRYPOINTERNODE_DECL
void SetGeometryPointerNodePosState(::manager::GeometryPointer* outMatrix, int32_t obj, int32_t zero, void* quat1,
                                    void* quat2);
#endif

inline void cleanupParticleSegment(int32_t segmentID);  // 0x402B3A88

// Exact port of set_particle_texture_by_id (PREVIEW MANAGER 0x402b9450):
// UPGRADED: mods -- set_particle_texture_by_id is hookable
inline void set_particle_texture_by_id(int32_t textureIndex) {
    AOM_MOD_HOOK(set_particle_texture_by_id, textureIndex);
    int32_t textureId = static_cast<int32_t>(::g_ainParticleTextureStore()[static_cast<uint32_t>(textureIndex)].texId);
    texTransRequest(textureId, 0, 0);
}

// Exact port of setupParticleRenderState (PREVIEW MANAGER 0x402BBAA8)
// Name invented: not in the binary
// UPGRADED: mods -- setupParticleRenderState is hookable
inline void setupParticleRenderState(uint8_t* renderObjRaw) {
    AOM_MOD_HOOK(setupParticleRenderState, renderObjRaw);
    ::manager::ParticleEffect* const renderObj = reinterpret_cast<::manager::ParticleEffect*>(renderObjRaw);
    glBegin(8);    // 4010BAB8
    glDisable(9);  // 4010BAC0
    glEnable(3);   // 4010BAC8
    glEnable(0);   // 4010BAD0
    glEnable(7);   // 4010BAD8
    glDisable(8);  // 4010BAE0
    glDisable(4);  // 4010BAE8
    glEnable(1);   // 4010BAF0

    const int32_t dc = ::kernel::iosGetCurrentDC();  // 4010BAF8
    const uint64_t gsAlpha =
        static_cast<uint64_t>(static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::IosDC>(static_cast<std::uint32_t>(dc))->zbufWord))  // 4010BB00
        | 0x131000000ull;                                                                          // 4010BB04/0C/14/1C
    glSetReg(::kernel::gsp1::R_ZBUF_1, gsAlpha);                                                   // 4010BB18

    glBlendFuncParticle(renderObj->blendFunc);  // 4010BB20/24
    glDisable(19);                              // 4010BB28
    glEnd();                                    // 4010BB30
    gluSetWrapMode(1, 1);                       // 4010BB48 tail call
}

// Exact port of free_particle_segment (PREVIEW MANAGER 0x402b9f78):
// UPGRADED: mods -- free_particle_segment is hookable
//   Frees a particle segment by tail-calling the internal cleanup function.
//   Thin wrapper for cleanupParticleSegment which handles complex emitter/effect cleanup.
//   cleanupParticleSegment takes int32_t (PS2 pointer-as-int); cast void* through uintptr_t.
inline void free_particle_segment(void* segmentPtr) {
    AOM_MOD_HOOK(free_particle_segment, segmentPtr);
    cleanupParticleSegment(static_cast<int32_t>(reinterpret_cast<uintptr_t>(segmentPtr)));
}

// Exact port of ptclCounterGet (PREVIEW MANAGER 0x4021de70):
// UPGRADED: mods -- ptclCounterGet is hookable
//   Returns zero. Likely a stub or disabled feature check.
inline int32_t ptclCounterGet() {
    AOM_MOD_HOOK(ptclCounterGet);
    return 0;
}

// Exact port of stop_particle_emitter_callback (PREVIEW MANAGER 0x402b9108):
// UPGRADED: mods -- stop_particle_emitter_callback is hookable
inline bool stop_particle_emitter_callback(uint8_t* param1, uint8_t* param2) {
    AOM_MOD_HOOK(stop_particle_emitter_callback, param1, param2);
    int32_t result_raw =
        get_particle_emitter_from_emitter_id(static_cast<int32_t>(reinterpret_cast<uintptr_t>(param2)));
    if (result_raw != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitter>(static_cast<uint32_t>(result_raw))->deleteFuncEnable = 0;
        return true;
    }
    return false;
}

// ptclmanFrameInit (0x4021ddb0): canonical in src/manager/model/mesh_includes.h

// check_free_camera_region (0x402DC048): canonical in camera/camera_region.h

// Exact port of get_main_particle_effect_lod_from_sheet (PREVIEW MANAGER 0x402B9388):
// UPGRADED: mods -- get_main_particle_effect_lod_from_sheet is hookable
//   Returns LOD level from particle effect sheet at +0x48 (72).
inline int32_t get_main_particle_effect_lod_from_sheet(const SParticleSheetData* effectSheet) {
    AOM_MOD_HOOK(get_main_particle_effect_lod_from_sheet, effectSheet);
    return static_cast<int32_t>(effectSheet->mainLod.addr);
}

// Forward declarations for render functions
// ptclDisplayListGet: canonical inline void* in src/manager/particle/ptclman_build_mat_packet.h
// extern void* ptclDisplayListGet(int32_t index);  — forward decl suppressed; canonical included below
extern void transMicroCode(int32_t mode);
// Exact port of ptclmanEnd (PREVIEW MANAGER 0x4021DBB8)
// UPGRADED: mods -- ptclmanEnd is hookable
inline void ptclmanEnd() {
    AOM_MOD_HOOK(ptclmanEnd);
    uint8_t* packet = ::manager::ptclmanGet();  // 4006dbc0 jal ptclmanGet -> v0

    // Build GIF tag packet header (16 bytes)
    *reinterpret_cast<uint32_t*>(packet + 0) = 0x60000000;
    *reinterpret_cast<uint32_t*>(packet + 4) = 0;
    *reinterpret_cast<uint32_t*>(packet + 8) = 0;
    *reinterpret_cast<uint32_t*>(packet + 12) = 0x13000000;

    ::manager::ptclmanPut(1);          // 4006dbe0 jal ptclmanPut, a0=1
    packet = ::manager::ptclmanGet();  // 4006dbe8 jal ptclmanGet -> v0
    // static_cast, not reinterpret_cast: the source is already an integer (uintptr_t), and
    // reinterpret_cast cannot convert between two non-pointer types.
    ::kernel::iosSetPacketPtrPath1(static_cast<int32_t>(reinterpret_cast<uintptr_t>(packet)));  // 4006dbf0 jal, a0=v0

    ::kernel::iosDlChainTailCurrent(g_ptclmanState.packetPtr);  // 4006dc04 j iosDlChainTailCurrent
}

// computeFadeScaleFactor: canonical inline float in src/manager/effects/effect_fade_render_state.h

GeoDispClass* GetGeoDispClass(int objPtr);  // lighting/fog_col_man.h

namespace lightlayout {
inline int32_t SetGeoDispClassLightColMan(int32_t param_1_addr);
}  // namespace lightlayout

// Exact port of checkParticleLightFlags (PREVIEW MANAGER 0x402BA760)
// Name invented: not in the binary
// UPGRADED: mods -- checkParticleLightFlags is hookable
// UNRECOVERABLE: whether param2/param3 are `int32_t` addresses or pointers is not decidable
//   from the binary -- both compile to the same `lw`.  Kept as the existing int32_t spelling
//   because findLightParticleInList's call site already passes them that way; changing it would have to
//   change that caller too, for no derived reason.
inline int32_t checkParticleLightFlags(int32_t* param1Raw, int32_t param2Raw, int32_t param3Raw) {
    AOM_MOD_HOOK(checkParticleLightFlags, param1Raw, param2Raw, param3Raw);
    ::manager::ParticleEmitter* const param1 = reinterpret_cast<::manager::ParticleEmitter*>(param1Raw);
    ::manager::ParticleEffectLod* const param2 =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(param2Raw));
    ::manager::ParticleEffect* const param3 =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(static_cast<std::uint32_t>(param3Raw));
    if (param1->dispPosDone != 0) {
        return 0;  // bne @0x402ba764
    }
    if (param2->colorSourceMode != 0) {
        return 1;  // bne @0x402ba770
    }
    if (param2->lightMode == 1) {
        return 1;  // beq @0x402ba780
    }
    if (param3->angleMode != 2) {
        return 0;  // bne @0x402ba790
    }
    return 1;
}

// Exact port of findLightParticleInList (PREVIEW MANAGER 0x402BA580)
// Name invented: not in the binary
// UPGRADED: mods -- findLightParticleInList is hookable
//   Searches particle effect linked list for matching light particle.
//   Returns 1 if found, 0 otherwise. Walks list at +0x6c offset.
inline int32_t findLightParticleInList(uint32_t effectPtr) {
    AOM_MOD_HOOK(findLightParticleInList, effectPtr);
    if (effectPtr == 0) {
        return 0;
    }

    uint32_t current = effectPtr;
    while (current != 0) {
        ParticleEmitterList* const node = ::kernel::ps2mem::ps2ptr<ParticleEmitterList>(current);
        int32_t dataPtr = static_cast<int32_t>(node->effectSheet->mainLod.addr);
        ::manager::ParticleEffectLod* const dataPtrObj =
            ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(dataPtr));
        int32_t param3 = static_cast<int32_t>(dataPtrObj->effects.addr);

        int32_t result = checkParticleLightFlags(reinterpret_cast<int32_t*>(&node->emitter), dataPtr, param3);
        if (result == 1) {
            return 1;
        }

        current = node->next.addr;
    }

    return 0;
}

// Exact port of auto_end_check_and_check_free_particle_geodisp (PREVIEW MANAGER 0x402b8da0):
// UPGRADED: mods -- auto_end_check_and_check_free_particle_geodisp is hookable
//   Checks if particle geodisp object has ended (counter at +0xe8 == 0),
//   and if so, frees it and clears the reference pointer.
//   Returns 1 if freed, 0 if still active or already null.
inline int32_t auto_end_check_and_check_free_particle_geodisp(int32_t* objPtrRef) {
    AOM_MOD_HOOK(auto_end_check_and_check_free_particle_geodisp, objPtrRef);
    if (*objPtrRef == 0) {
        return 0;
    }

    ::manager::GeoDispClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetGeoDispClass(*objPtrRef))));
    if (cls->emitterList == 0) {
        // Counter reached 0, free the object
        ::kernel::isysRequestDeleteObj(*objPtrRef);  // Free function (KERNEL)
        *objPtrRef = 0;
        return 1;
    }

    return 0;
}

// Exact port of calc_light_particle_geodisp (PREVIEW MANAGER 0x402B8F00)
// UPGRADED: mods -- calc_light_particle_geodisp is hookable
inline void calc_light_particle_geodisp(int32_t objPtr) {
    AOM_MOD_HOOK(calc_light_particle_geodisp, objPtr);
    const int32_t classPtr = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(GetGeoDispClass(objPtr)));
    ::manager::GeoDispClass* const classObj =
        ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(static_cast<std::uint32_t>(classPtr));

    std::uint32_t counterAddr = 0;
    if (objPtr != 0) {
        counterAddr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetGeoDispClass(objPtr))) +
                      static_cast<std::uint32_t>(offsetof(::manager::GeoDispClass, emitterList));
    }

    int32_t effectDataPtr = *::kernel::ps2mem::ps2ptr<int32_t>(counterAddr);
    int32_t searchResult = findLightParticleInList(static_cast<uint32_t>(effectDataPtr));

    if (searchResult == 1) {
        float* srcVec =
            ::kernel::ps2mem::ps2ptr<ParticleEmitterList>(static_cast<std::uint32_t>(effectDataPtr))->emitter.position;
        float* dstVec = classObj->boundSphere;

        dstVec[0] = srcVec[0];
        dstVec[1] = srcVec[1];
        dstVec[2] = srcVec[2];
        dstVec[3] = srcVec[3];

        classObj->lightFlags &= ~1ULL;

        dstVec[3] = 1.0f;

        lightlayout::SetGeoDispClassLightColMan(classPtr);
    }
}

// Exact port of getParticleEffectBaseSize (PREVIEW MANAGER 0x402B9F30)
// Name invented: not in the binary
// UPGRADED: mods -- getParticleEffectBaseSize is hookable
inline uint32_t* getParticleEffectBaseSize() {
    AOM_MOD_HOOK(getParticleEffectBaseSize);
    for (uint32_t i = 0; i < 0x32u; ++i) {                        // 40109f48/5c, i < 50
        AinParticleSegment* slot = ::g_ainParticleSegment() + i;  // 40109f50
        if (slot->descriptor == 0)
            return reinterpret_cast<uint32_t*>(slot);  // 40109f54/58
    }
    return nullptr;  // 40109f6c
}

inline uint8_t* create_and_init_particle_effect_lod(uint64_t param1, uint64_t param2, uint32_t npeFileData,
                                                    uint64_t unused,
                                                    uint32_t extraData);  // 0x402B9B38

// Name invented: not in the binary
inline uint32_t getParticleEffectLodScale(uint32_t* slot, int32_t texId, int32_t segment, int32_t emitter) {
    uint32_t result = 0;            // 40109EC4 s0 = 0
    const uint32_t handle = *slot;  // 40109EE0 lw t1,0(s1)
    if (handle != 0) {              // 40109EEC
        // 40109ED8/DC/E4/E8: a1 = 0 and this function's a1/a2/a3 are forwarded verbatim into
        // a2/a3/t0, with a0 = *slot.
        result = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(create_and_init_particle_effect_lod(
            handle, 0, static_cast<uint32_t>(texId), static_cast<uint64_t>(static_cast<uint32_t>(segment)),
            static_cast<uint32_t>(emitter))));  // 40109EF4 jal
        if (result == 0) {                      // 40109F00 bne s0,zero
            std::fprintf(stderr, "FUN_402b9eb8: create_and_init_particle_effect_lod returned 0 "
                                 "(PS2 `break` @0x40109F08)\n");
        }
        ::kernel::iosFree(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(*slot)));  // 40109F0C jal / 10 delay slot
        *slot = 0;                                                               // 40109F14
    }
    return result;  // 40109F18 daddu v0,s0,zero
}

// Exact port of add_particle_segment (RETAIL MANAGER 0x402C0F78)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B3950 -- the VU0 registers are saved to a 1 KB stack work area around the body
// UPGRADED: mods -- add_particle_segment is hookable
// UNRECOVERABLE: the RETURN TYPE.  v0 is never deliberately set — the epilogue restores the
// saved registers and returns whatever the last call left — and the symbol has ZERO callers in
// either module, so
// nothing can disambiguate.  CHOICE: void, because no path computes a value.
inline void add_particle_segment(int32_t descriptor) {
    AOM_MOD_HOOK(add_particle_segment, descriptor);
    extern int32_t DldSysUndefSymbol;  // KERNEL DldSysUndefSymbol; host storage link_globals.cpp:1201

    if (descriptor == 0)
        return;  // 402c0f9c

    alignas(16) uint8_t vu0Work[1024];             // sp+0
    ::kernel::iosPushVu0RegistersToWork(vu0Work);  // 402c0fa8

    int32_t* desc = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(descriptor));

    uint32_t* rec = getParticleEffectBaseSize();   // 4010397C
    rec[1] = static_cast<uint32_t>(descriptor);
    rec[0] = static_cast<uint32_t>(desc[0]);
    const int32_t emitterCount = desc[3];
    rec[2] = static_cast<uint32_t>(emitterCount);
    rec[3] = static_cast<uint32_t>(desc[4]);
    if (emitterCount <= 0) {
        ::kernel::iosPopVu0RegistersFromWork(vu0Work);  // 402c0fd4 blez -> 402c108c
        return;
    }

    int32_t count = 0;    // s4
    int32_t byteOfs = 0;  // s3
    do {
        // 401039B8 / 40103A58: the array base is re-read from rec[3] every iteration.
        const int32_t emitter = static_cast<int32_t>(rec[3]) + byteOfs;  // 401039C4
        byteOfs += 0x54;                                                 // 401039C8

        // 401039CC-40103A0C: the ISys packed reference at emitter+0x20.
        const int32_t refAddr = emitter + 0x20;
        const uint32_t hdr = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(refAddr));
        const uint32_t off = hdr & ::kernel::ps2mem::kBackRefOffsetMask;
        int32_t parent =
            off ? *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(refAddr - static_cast<int32_t>(off))) : 0;
        int32_t elem = 0;
        if (parent != 0 && parent != DldSysUndefSymbol) {  // 401039E4 / 401039EC
            const int32_t cls = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(parent))->type.addr);  // 401039F4
            const int32_t base = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(parent))->dataAdrs);  // 401039FC
            const int32_t stride = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<uint32_t>(cls))->recordSize);  // 40103A00
            elem = base + static_cast<int32_t>((hdr >> ::kernel::ps2mem::kBackRefIndexShift) &
                                               ::kernel::ps2mem::kBackRefIndexMask) *
                              stride;
        }

        ++count;  // 40103A18 (delay, always)

        const int32_t texId = create_particle_texture_and_get_id(static_cast<uint32_t>(elem));  // 40103A14

        uint32_t* e = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(emitter));
        e[72 / 4] = getParticleEffectLodScale(e + 12 / 4, texId, descriptor, emitter);  // 40103A28/34
        e[76 / 4] = getParticleEffectLodScale(e + 28 / 4, -1, descriptor, emitter);     // 40103A40/48
    } while (count < static_cast<int32_t>(rec[2]));  // 40103A4C-54
    ::kernel::iosPopVu0RegistersFromWork(vu0Work);  // 402c108c
}

// Callee seams for cleanupParticleSegment below, declared here so the order is independent:
// get_top_emitter_list_from_particle_geodisp and removeFromListById.
int32_t get_top_emitter_list_from_particle_geodisp(int64_t geodispPtr);   // 0x402B8C78
inline void removeFromListById(std::uint32_t listHead, std::int32_t id);  // 0x402B4328

// Exact port of cleanupParticleSegment (PREVIEW MANAGER 0x402B3A88)
// Name invented: not in the binary
// UPGRADED: mods -- cleanupParticleSegment is hookable
inline void cleanupParticleSegment(int32_t segmentID) {
    AOM_MOD_HOOK(cleanupParticleSegment, segmentID);
    if (segmentID == 0)
        return;  // 40103AB4

    const uint32_t sentinel = cell::manager::g_sPtclNullName;  // 40103B84/D04

    for (int32_t i = 0; i < 0x32; ++i) {                         // 40103AC8/ADC/D28
        AinParticleSegment* seg = ::g_ainParticleSegment() + i;  // 40103AD0
        if (static_cast<int32_t>(seg->descriptor) != segmentID)
            continue;  // 40103AD4/AD8

        if (static_cast<int32_t>(seg->emitterCount) > 0) {  // 40103AE0/AE4 blez
            int32_t n = 0;                                  // s5  (40103AE8)
            int32_t byteOfs = 0;                            // s4  (40103AF0)
            do {
                // 40103B00/B14: emitter = seg->emitters + n*0x54 (the jal delay slot reads the v0
                // the `lw v0,12(s3)` above left, not isysGroupForFirst's result).
                const int32_t em = static_cast<int32_t>(seg->emitters) + byteOfs;

                // 40103B10..B5C: unlink this emitter from every particle geodisp's list.
                int32_t node = ::kernel::isysGroupForFirst(
                    static_cast<std::int32_t>(cell::manager::particleGeodispGroup));  // 40103B10
                int32_t last = 0;                                                     // 40103B20
                while (node != 0) {                                                   // 40103B1C/B4C
                    last = node;  // 40103B24 `lw s1,0(s0)` — host identity
                    removeFromListById(
                        static_cast<std::uint32_t>(get_top_emitter_list_from_particle_geodisp(last)),  // 40103B28
                        em);                                                                           // 40103B34
                    node = ::kernel::isysGroupForNext(node);                                           // 40103B40
                }
                if (last != 0)
                    ::kernel::isysGroupForExit(last);  // 40103B54/B5C

                uint32_t* emp = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(em));

                // ---- 40103B64..40103C24 : the texture user at emitter+0x48 ----
                int32_t tu = static_cast<int32_t>(emp[0x48 / 4]);  // 40103B64
                if (tu != 0) {                                     // 40103B68 beql
                    int32_t* tup = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(tu));
                    int32_t count = tup[0xD0 / 4];  // 40103B70
                    if (count > 0) {                // 40103B74 blez
                        int32_t j = 0;              // a3
                        int32_t off = 0;            // a2
                        do {
                            const int32_t entry = tup[0xD4 / 4] + off;  // 40103B8C/B90
                            off += 0x1BC;                               // 40103B94
                            const uint32_t texId = static_cast<uint32_t>(
                                *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(entry + 8)));  // 40103B98
                            bool live = false;
                            uint32_t* slot = nullptr;
                            if (texId < 40u) {  // 40103BA4/BB0
                                slot = reinterpret_cast<uint32_t*>(
                                    &::g_ainParticleTextureStore()[texId]);  // 40103B9C..BAC
                                live = (slot[2] != 0);                       // 40103BB8/BBC
                            }
                            if (live) {                                                // 40103BC8 bnel
                                const int32_t rc = static_cast<int32_t>(slot[1]) - 1;  // 40103BD0/BD4
                                slot[1] = static_cast<uint32_t>(rc);                   // 40103BDC (delay,
                                                                                       //   PLAIN: always)
                                if (rc <= 0) {                                         // 40103BD8 bgtz
                                    slot[2] = 0;                                       // 40103BE0
                                    slot[0] = sentinel;                                // 40103BE4
                                    slot[1] = 0;                                       // 40103BE8
                                }
                                count = tup[0xD0 / 4];  // 40103BEC
                            }
                            ++j;  // 40103BCC/BF0
                        } while (j < count);  // 40103BF4/BF8
                    }
                    if (tup[0xD4 / 4] != 0) {  // 40103C04/C08
                        ::kernel::iosFree(
                            ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(tup[0xD4 / 4])));  // 40103C10
                        tup[0xD4 / 4] = 0;                                                          // 40103C18
                    }
                    ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(tu)));  // 40103C1C/C20
                }

                // ---- 40103C28..40103CE0 : the texture user at emitter+0x4C ----
                tu = static_cast<int32_t>(emp[0x4C / 4]);  // 40103C24
                if (tu != 0) {                             // 40103C28 beql
                    int32_t* tup = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(tu));
                    int32_t count = tup[0xD0 / 4];  // 40103C30
                    if (count > 0) {                // 40103C34 blez
                        int32_t j = 0;              // a3
                        int32_t off = 0;            // a2
                        do {
                            const int32_t entry = tup[0xD4 / 4] + off;  // 40103C4C/C50
                            off += 0x1BC;                               // 40103C54
                            const uint32_t texId = static_cast<uint32_t>(
                                *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(entry + 8)));  // 40103C58
                            bool live = false;
                            uint32_t* slot = nullptr;
                            if (texId < 40u) {  // 40103C64/C70
                                slot = reinterpret_cast<uint32_t*>(
                                    &::g_ainParticleTextureStore()[texId]);  // 40103C5C..C6C
                                live = (slot[2] != 0);                       // 40103C78/C7C
                            }
                            if (live) {                                                // 40103C88 bnel
                                const int32_t rc = static_cast<int32_t>(slot[1]) - 1;  // 40103C90/C94
                                slot[1] = static_cast<uint32_t>(rc);                   // 40103C9C (delay)
                                if (rc <= 0) {                                         // 40103C98 bgtz
                                    slot[2] = 0;                                       // 40103CA0
                                    slot[0] = sentinel;                                // 40103CA4
                                    slot[1] = 0;                                       // 40103CA8
                                }
                                count = tup[0xD0 / 4];  // 40103CAC
                            }
                            ++j;  // 40103C8C/CB0
                        } while (j < count);  // 40103CB4/CB8
                    }
                    if (tup[0xD4 / 4] != 0) {  // 40103CC4/CC8
                        ::kernel::iosFree(
                            ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(tup[0xD4 / 4])));  // 40103CD0
                        tup[0xD4 / 4] = 0;                                                          // 40103CD8
                    }
                    ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(tu)));  // 40103CDC/CE0
                }

                emp[0x48 / 4] = 0;  // 40103C2C/CE4
                emp[0x4C / 4] = 0;  // 40103CEC
                ++n;                // 40103CE8
                byteOfs += 0x54;    // 40103CFC (delay)
            } while (n < static_cast<int32_t>(seg->emitterCount));  // 40103CF0/CF8
        }

        seg->emitters = 0;      // 40103D10
        seg->name = sentinel;   // 40103D14 (D04/D0C)
        seg->descriptor = 0;    // 40103D18
        seg->emitterCount = 0;  // 40103D20 (delay)
        return;                 // 40103D30 epilogue
    }
}

// Exact port of init_particle_manager (RETAIL MANAGER 0x402C1398)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402B3D60 -- clears the three particle time steps {dt, dt*dt/2, accum, frames}
// UPGRADED: mods -- init_particle_manager is hookable
inline void init_particle_manager() {
    AOM_MOD_HOOK(init_particle_manager);
    constexpr std::uint32_t kPoolBase = cell::manager::particlePoolBase;  // sect6+0x70CC (LO16 0x402B3D8C)
    constexpr std::uint32_t kFreePool = cell::manager::particleFreePool;  // sect13+0x2620 {count, head, tail}
    *::kernel::ps2mem::ps2ptr<std::uint32_t>(kPoolBase) =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(malloc_from_root_partition(0x22600)));
    ParticleList* const freePool = ::kernel::ps2mem::ps2ptr<ParticleList>(kFreePool);
    freePool->count = 0;
    freePool->head.addr = 0;
    freePool->tail.addr = 0;

    for (std::uint32_t off = 0, n = 0; n < 800; ++n, off += static_cast<std::uint32_t>(sizeof(ParticleRecord))) {
        const std::uint32_t particle =
            off + *::kernel::ps2mem::ps2ptr<std::uint32_t>(kPoolBase);  // 40103DAC/DB0, base re-read
        if (particle == 0)
            continue;
        if (freePool->tail.addr != 0)
            freePool->tail->next.addr = particle;
        else
            freePool->head.addr = particle;
        ::kernel::ps2mem::ps2ptr<ParticleRecord>(particle)->next.addr = 0;
        freePool->tail.addr = particle;
        freePool->count = freePool->count + 1;
    }

    ::kernel::isysInitGroup(
        static_cast<std::int32_t>(cell::manager::particleGeodispGroup));  // sect13+0x2630 (LO16 0x402B3DF4)

    // g_ainParticleTextureStore 0x40310BC8 (40 x 12) and g_ainParticleSegment 0x40310DA8
    // (50 x 16); word 0 gets the ADDRESS of g_sPtclNullName 0x40310B40.
    AinParticleTexture* tex = ::g_ainParticleTextureStore();
    for (std::uint32_t n = 0; n < 40; ++n, ++tex) {  // 40103E08..E28
        tex->unused_name = cell::manager::g_sPtclNullName;
        tex->refCount = 0;
        tex->texId = 0;
    }
    AinParticleSegment* seg = ::g_ainParticleSegment();
    for (std::uint32_t n = 0; n < 50; ++n, ++seg) {  // 40103E3C..E58
        seg->name = cell::manager::g_sPtclNullName;
        seg->descriptor = 0;
        seg->emitterCount = 0;
        seg->emitters = 0;
    }
    for (std::uint32_t step = cell::manager::particleStepGame; step <= cell::manager::particleStepSecond;
         step += 0x10) {
        ParticleStep* const rec = ::kernel::ps2mem::ps2ptr<ParticleStep>(step);
        rec->float00 = 0.0f;
        rec->float04 = 0.0f;
        rec->float08 = 0.0f;
        rec->int0C = 0;
    }

    initParticleMatrices();
}

}  // namespace manager

#include <cstdint>
#include "../render/particle_sprite_includes.h"
#include <cstdint>
#include "../render/particle_sprite_includes.h"
#include "../effects/wind_manager.h"
#include "../effects/fs_effect_manager.h"
#include "particle_effect.h"
#include "npe_file_load.h"
#include "../model/mesh_includes.h"
#include "ptclman_build_mat_packet.h"
#include "../animation/update_object_geo.h"
#include "../camera/update_geo_cam_vib_light_trigger.h"

#include "../asset/sheet_fs_init.h"
#include "../render/particle_sprite_includes.h"
// === end transitional wrapper ===
