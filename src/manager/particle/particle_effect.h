#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../../kernel/math/ios_math_constants.h"  // ::ZUnitVector — the KERNEL .rodata cell named by
#include "particle_effect_struct.h"
// the reloc at 0x40109954/68 (see 0x402b9950 below)

namespace kernel {
void iosScaleMatrix(float* out, float sx, float sy, float sz);
}

namespace manager {
void iosRotMatrixFromDirection(float* outMat, const float* fromDir, const float* toDir, int useAcos);
}

namespace manager {
void particleWorldMatrixTransform(float* outMatrix, int32_t srcMatrix, const float* direction, int32_t a3, int32_t t0);
// init_particle_effect_lod — body in particle_system.h
void init_particle_effect_lod(int32_t lw);
int32_t set_npe_file_data_to_particle_effect_lod(uint8_t* lod, const uint8_t* npe, int32_t forceThree);
uint32_t set_except_npe_file_data_to_particle_effect_lod(uint8_t* effectLod, uint32_t npeFileData, uint64_t unused,
                                                         uint32_t extraData);
void* create_particle_effect_lod();
// set_particle_texture_internal — declared in particle.h
void set_particle_texture_internal(int32_t textureId, int32_t param1, int32_t param2);
}  // forward decls end (re-opened below)

namespace manager {

// Exact port of get_particle_name_from_effect_id (PREVIEW MANAGER 0x402b9328):
// UPGRADED: mods -- get_particle_name_from_effect_id is hookable
inline int32_t get_particle_name_from_effect_id(int32_t effectId) {
    AOM_MOD_HOOK(get_particle_name_from_effect_id, effectId);
    return (effectId == 0) ? 0
                           : static_cast<int32_t>(::kernel::ps2mem::ps2ptr<const SParticleSheetData>(
                                                      static_cast<std::uint32_t>(effectId))
                                                      ->name.addr);
}

// Exact port of get_particle_camera_follow_attr_from_effect_id (PREVIEW MANAGER 0x402B9340)
int32_t get_main_particle_effect_lod_from_sheet(const SParticleSheetData* effectSheet);  // 0x402B9388
inline int32_t get_particle_camera_follow_attr_from_effect_id(int32_t effectId) {
    if (effectId == 0)
        return -1;  // 40109344 / 40109360
    ::manager::ParticleEffectLod* lod = ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(
        static_cast<std::uint32_t>(get_main_particle_effect_lod_from_sheet(  // 4010934c
            ::kernel::ps2mem::ps2ptr<const SParticleSheetData>(static_cast<std::uint32_t>(effectId)))));
    return lod->cameraFollowAttr;
}

// Exact port of get_particle_emitter_from_emitter_id (PREVIEW MANAGER 0x402B9370):
// UPGRADED: mods -- get_particle_emitter_from_emitter_id is hookable
inline int32_t get_particle_emitter_from_emitter_id(int32_t emitterId) {
    AOM_MOD_HOOK(get_particle_emitter_from_emitter_id, emitterId);
    return (emitterId == 0) ? 0 : emitterId + 0x10;
}

// Exact port of get_sub_particle_effect_lod_from_sheet (PREVIEW MANAGER 0x402B9390):
// UPGRADED: mods -- get_sub_particle_effect_lod_from_sheet is hookable
inline int32_t get_sub_particle_effect_lod_from_sheet(SParticleSheetData* particleEffect) {
    AOM_MOD_HOOK(get_sub_particle_effect_lod_from_sheet, particleEffect);
    return static_cast<int32_t>(particleEffect->subLod.addr);
}

// Exact port of get_top_particle_effect_from_lod (PREVIEW MANAGER 0x402B9398):
// UPGRADED: mods -- get_top_particle_effect_from_lod is hookable
inline void* get_top_particle_effect_from_lod(uint8_t* particleLodRaw) {
    AOM_MOD_HOOK(get_top_particle_effect_from_lod, particleLodRaw);
    ::manager::ParticleEffectLod* const particleLod = reinterpret_cast<::manager::ParticleEffectLod*>(particleLodRaw);
    return reinterpret_cast<void*>(static_cast<uintptr_t>(particleLod->effects.addr));
}

// Exact port of add_particle_texture_user (PREVIEW MANAGER 0x402B9B28)
// UPGRADED: mods -- add_particle_texture_user is hookable
inline void add_particle_texture_user(int32_t particleTex) {
    AOM_MOD_HOOK(add_particle_texture_user, particleTex);
    ::kernel::ps2mem::ps2ptr<::manager::AinParticleTexture>(static_cast<std::uint32_t>(particleTex))->refCount += 1;
}

// Exact port of get_particle_geodispobj_group (PREVIEW MANAGER 0x402B9E48)
// UPGRADED: mods -- get_particle_geodispobj_group is hookable
inline void* get_particle_geodispobj_group() {
    AOM_MOD_HOOK(get_particle_geodispobj_group);
    return ::kernel::ps2mem::ps2ptr<void>(cell::manager::particleGeodispGroup);
}

// Exact port of get_set_limit_gl_draw_particle_flag (PREVIEW MANAGER 0x402B9E58).
// UPGRADED: mods -- get_set_limit_gl_draw_particle_flag is hookable
inline int32_t get_set_limit_gl_draw_particle_flag() {
    AOM_MOD_HOOK(get_set_limit_gl_draw_particle_flag);
    // sect6 (.data) base 0x40309A80 + addend 0x70F4.
    return cell::manager::limitGlDrawParticleFlag;
}

// Exact port of getPtclDisp (PREVIEW MANAGER 0x402B9488).
// UPGRADED: mods -- getPtclDisp is hookable
inline int* getPtclDisp() {
    AOM_MOD_HOOK(getPtclDisp);
    // sect6 (.data) base 0x40309A80 + addend 0x70EC.
    return &ptclDisp();
}

// Exact port of constructor_particle_effect_lod_except_npe (PREVIEW MANAGER 0x402B9AF8)
// UPGRADED: mods -- constructor_particle_effect_lod_except_npe is hookable
inline void constructor_particle_effect_lod_except_npe(char* obj) {
    AOM_MOD_HOOK(constructor_particle_effect_lod_except_npe, obj);
    if (!obj)
        return;
    ParticleEffectLod* const lod = reinterpret_cast<ParticleEffectLod*>(obj);
    std::memset(&lod->effectCount, 0, 16);
    ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(lod->polygonScaleRotation));  // j 0x4000c970
}

// Exact port of get_particle_effect_from_lod (PREVIEW MANAGER 0x402b93a0):
// UPGRADED: mods -- get_particle_effect_from_lod is hookable
inline uint8_t* get_particle_effect_from_lod(uint8_t* particleObjRaw, int lodIndex) {
    AOM_MOD_HOOK(get_particle_effect_from_lod, particleObjRaw, lodIndex);
    ::manager::ParticleEffectLod* const particleObj = reinterpret_cast<::manager::ParticleEffectLod*>(particleObjRaw);
    uint8_t* effectBase = ::kernel::ps2mem::ps2ptr<uint8_t>(particleObj->effects.addr);  // 401093a4 lw v1,212(a0)
    return effectBase + (lodIndex * 444);
}

// Exact port of get_radiate_range_coefficient (PREVIEW MANAGER 0x402b9ad8):
// UPGRADED: mods -- get_radiate_range_coefficient is hookable
inline float get_radiate_range_coefficient(float input) {
    AOM_MOD_HOOK(get_radiate_range_coefficient, input);
    return (2.0f - input) * 0.5f;
}

// Exact port of is_proper_particle_texture_id (PREVIEW MANAGER 0x402B94B8):
// UPGRADED: mods -- is_proper_particle_texture_id is hookable
inline int is_proper_particle_texture_id(int texId) {
    AOM_MOD_HOOK(is_proper_particle_texture_id, texId);
    if (static_cast<uint32_t>(texId) >= 40u)
        return 0;
    // PS2 .bss layout — table populated at runtime by particle loader.
    uint32_t entry =
        *reinterpret_cast<const volatile uint32_t*>(&::g_ainParticleTextureStore()[static_cast<uint32_t>(texId)].texId);
    return (entry != 0) ? 1 : 0;
}

// Exact port of get_polygon_scale_rotation_matrix (PREVIEW MANAGER 0x402B9950)
// UPGRADED: mods -- get_polygon_scale_rotation_matrix is hookable
inline void get_polygon_scale_rotation_matrix(uint8_t* objRaw) {
    AOM_MOD_HOOK(get_polygon_scale_rotation_matrix, objRaw);
    ::manager::ParticleEffectLod* const obj = reinterpret_cast<::manager::ParticleEffectLod*>(objRaw);
    using namespace vu0;

    float* const mat = &obj->polygonScaleRotation[0];

    iosRotMatrixFromDirection(mat, ::ZUnitVector, &obj->polygonDir[0], 0);

    const float sx = obj->polygonScaleX;
    const float sy = obj->polygonScaleY;

    // 401099a0-401099c8 (x) and 401099ec-40109a20 (y).  Each axis is tested as
    //   d = s - 1.0 ; if (d < 0.0) cond = (d < -T) ; else cond = (T < d)
    // with T = 0x3dcccccc.  Either axis out of band selects the scale path.
    const float kThreshold = 0.099999994f;  // 0x3dcccccc — NOT 0.1f, which is 0x3dcccccd
    const float dx = sx - 1.0f;
    const float dy = sy - 1.0f;
    const bool outX = (dx < 0.0f) ? (dx < -kThreshold) : (kThreshold < dx);
    const bool outY = (dy < 0.0f) ? (dy < -kThreshold) : (kThreshold < dy);

    if (!outX && !outY) {
        // 40109a08 `sw zero,220(s0)` / 40109a24 (the bc1fl delay slot, taken arm), then the
        // epilogue at 40109ac0.  The orientation above has already been written.
        obj->polygonScaled = 0;
        return;
    }

    // 40109a30 / 40109a2c: v0 = 1.  40109a3c: sw v0,220(s0).
    obj->polygonScaled = 1;

    // 40109a34/38: f14 = 1.0.  40109a40: jal iosScaleMatrix(a0=sp, f12=sx, f13=sy, f14=1.0).
    alignas(16) float scaleMat[16];
    ::kernel::iosScaleMatrix(scaleMat, sx, sy, 1.0f);

    // 40109a48-a54: vf14..vf17 = lq s1+0/16/32/48 — the four rows of mat.
    const vec4f m0 = load(mat), m1 = load(mat + 4), m2 = load(mat + 8), m3 = load(mat + 12);
    // 40109a58-a64: vf24..vf27 = lq sp+0/16/32/48 — the four rows of scaleMat.
    vec4f vf24 = load(scaleMat), vf25 = load(scaleMat + 4), vf26 = load(scaleMat + 8), vf27 = load(scaleMat + 12);
    vec4f o24, o25, o26, o27;

    // 40109a68-74: vmulabc.xyzw.x ACC,vf14,vf24 / vmaddabc.xyzw.y ACC,vf15,vf24
    //              vmaddabc.xyzw.z ACC,vf16,vf24 / vmaddbc.xyzw.w vf24,vf17,vf24
    o24.x = m0.x * vf24.x + m1.x * vf24.y + m2.x * vf24.z + m3.x * vf24.w;
    o24.y = m0.y * vf24.x + m1.y * vf24.y + m2.y * vf24.z + m3.y * vf24.w;
    o24.z = m0.z * vf24.x + m1.z * vf24.y + m2.z * vf24.z + m3.z * vf24.w;
    o24.w = m0.w * vf24.x + m1.w * vf24.y + m2.w * vf24.z + m3.w * vf24.w;

    // 40109a78-84: the same group on vf25.
    o25.x = m0.x * vf25.x + m1.x * vf25.y + m2.x * vf25.z + m3.x * vf25.w;
    o25.y = m0.y * vf25.x + m1.y * vf25.y + m2.y * vf25.z + m3.y * vf25.w;
    o25.z = m0.z * vf25.x + m1.z * vf25.y + m2.z * vf25.z + m3.z * vf25.w;
    o25.w = m0.w * vf25.x + m1.w * vf25.y + m2.w * vf25.z + m3.w * vf25.w;

    // 40109a88-94: the same group on vf26.
    o26.x = m0.x * vf26.x + m1.x * vf26.y + m2.x * vf26.z + m3.x * vf26.w;
    o26.y = m0.y * vf26.x + m1.y * vf26.y + m2.y * vf26.z + m3.y * vf26.w;
    o26.z = m0.z * vf26.x + m1.z * vf26.y + m2.z * vf26.z + m3.z * vf26.w;
    o26.w = m0.w * vf26.x + m1.w * vf26.y + m2.w * vf26.z + m3.w * vf26.w;

    // 40109a98-aa4: the same group on vf27.
    o27.x = m0.x * vf27.x + m1.x * vf27.y + m2.x * vf27.z + m3.x * vf27.w;
    o27.y = m0.y * vf27.x + m1.y * vf27.y + m2.y * vf27.z + m3.y * vf27.w;
    o27.z = m0.z * vf27.x + m1.z * vf27.y + m2.z * vf27.z + m3.z * vf27.w;
    o27.w = m0.w * vf27.x + m1.w * vf27.y + m2.w * vf27.z + m3.w * vf27.w;

    // 40109aa8-ab4: sqc2 vf24..vf27 -> s1+0/16/32/48, i.e. back into mat at obj+0xe0.
    store(mat, o24);
    store(mat + 4, o25);
    store(mat + 8, o26);
    store(mat + 12, o27);
}

// Exact port of get_main_particle_effect_lod_from_sheet (PREVIEW MANAGER 0x402b9388):

// Exact port of reinit_particle_effect_lod (PREVIEW MANAGER 0x402B93C0), 5 instructions -- a pure
// UPGRADED: mods -- reinit_particle_effect_lod is hookable
inline void reinit_particle_effect_lod(int32_t lw) {
    AOM_MOD_HOOK(reinit_particle_effect_lod, lw);
    init_particle_effect_lod(lw);
}

// Exact port of quit_particle_texture_user_by_id (PREVIEW MANAGER 0x402b93d8):
// UPGRADED: mods -- quit_particle_texture_user_by_id is hookable
inline void quit_particle_texture_user_by_id(uint32_t userId) {
    AOM_MOD_HOOK(quit_particle_texture_user_by_id, userId);
    // Check if userId < 40 (0x28) — constant from binary (sltiu a0,a0,40)
    if (userId >= 40u) {
        return;  // Out of bounds, do nothing
    }

    ::manager::AinParticleTexture* const slot = &::g_ainParticleTextureStore()[userId];
    if (slot->texId == 0) {
        return;
    }

    int32_t refCount = static_cast<int32_t>(slot->refCount) - 1;
    slot->refCount = static_cast<uint32_t>(refCount);
    if (refCount > 0) {
        return;
    }

    slot->texId = 0;
    slot->refCount = 0;
    slot->unused_name = cell::manager::g_sPtclNullName;
}

// Exact port of set_particle_texture_by_id (PREVIEW MANAGER 0x402b9450):

// Exact port of get_particle_printf_disp_level (PREVIEW MANAGER 0x402B9498)
// UPGRADED: mods -- get_particle_printf_disp_level is hookable
inline int32_t* get_particle_printf_disp_level() {
    AOM_MOD_HOOK(get_particle_printf_disp_level);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::particlePrintfDispLevel));
}

// Exact port of get_particle_camera_data (PREVIEW MANAGER 0x402b94a8):

// Exact port of create_and_init_particle_effect_lod (PREVIEW MANAGER 0x402b9b38):
// UPGRADED: mods -- create_and_init_particle_effect_lod is hookable
inline uint8_t* create_and_init_particle_effect_lod(uint64_t param1, uint64_t param2, uint32_t npeFileData,
                                                    uint64_t unused, uint32_t extraData) {
    AOM_MOD_HOOK(create_and_init_particle_effect_lod, param1, param2, npeFileData, unused, extraData);
    bool success = false;
    uint8_t* effectLod = static_cast<uint8_t*>(create_particle_effect_lod());

    if (effectLod != nullptr) {
        int32_t initResult = set_npe_file_data_to_particle_effect_lod(
            effectLod, reinterpret_cast<const uint8_t*>(param1), static_cast<int32_t>(param2));
        if (initResult == 1) {
            // Set except NPE file data — 4-arg canonical version
            uint32_t setResult =
                set_except_npe_file_data_to_particle_effect_lod(effectLod, npeFileData, unused, extraData);
            if (setResult == 1) {
                success = true;
                init_particle_effect_lod(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(effectLod)));
            }
        }
    }

    // 0x40109BD0..0x40109C80: an inlined copy of check_free_particle_effect_lod's release,
    // against g_ainParticleTextureStore 0x40310BC8 (stride 12).
    if (!success && effectLod != nullptr) {
        ParticleEffectLod* const mgr = reinterpret_cast<ParticleEffectLod*>(effectLod);
        int32_t count = mgr->effectCount;  // 40109BD0
        if (count > 0) {                   // 40109BD4 blez
            int32_t i = 0;                 // a3
            int32_t off = 0;               // a2
            do {
                ::manager::ParticleEffect* const entry = ::kernel::ps2mem::ps2ptr<::manager::ParticleEffect>(
                    static_cast<std::uint32_t>(static_cast<int32_t>(mgr->effects.addr) + off));  // 40109BF4/F8
                off += 0x1BC;                                                                    // 40109BFC
                const uint32_t texId = static_cast<uint32_t>(entry->textureId);                  // 40109C00
                bool live = false;
                uint32_t* slot = nullptr;
                if (texId < 40u) {  // 40109C0C sltiu / C18
                    slot = reinterpret_cast<uint32_t*>(&::g_ainParticleTextureStore()[texId]);
                    live = (slot[2] != 0);  // 40109C20/24
                }
                if (live) {                                                // 40109C30 bnel
                    const int32_t rc = static_cast<int32_t>(slot[1]) - 1;  // 40109C38/3C
                    slot[1] = static_cast<uint32_t>(rc);                   // 40109C44 (delay, always)
                    if (rc <= 0) {                                         // 40109C40 bgtz
                        slot[2] = 0;                                       // 40109C48
                        slot[0] = cell::manager::g_sPtclNullName;          // 40109C4C
                        slot[1] = 0;                                       // 40109C50
                    }
                    count = mgr->effectCount;  // 40109C54
                }
                ++i;  // 40109C34 / C58
            } while (i < count);  // 40109C5C/60
        }

        if (mgr->effects.addr != 0) {  // 40109C6C/70
            ::kernel::iosFree(
                ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(mgr->effects.addr)));  // 40109C78
            mgr->effects.addr = 0;                                                               // 40109C80
        }

        // Free LOD structure
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(
            static_cast<std::uint32_t>(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(effectLod)))));
        effectLod = nullptr;
    }

    return effectLod;
}

// Exact port of set_act_particle_lod_select_flag (PREVIEW MANAGER 0x402B9CF8)
// UPGRADED: mods -- set_act_particle_lod_select_flag is hookable
inline void set_act_particle_lod_select_flag(int32_t flag) {
    AOM_MOD_HOOK(set_act_particle_lod_select_flag, flag);
    actParticleLodSelectFlag() = flag;  // 402b9d00
}

}  // namespace manager

#include "../animation/animation.h"
#include "../collision/collision_db.h"
// === end transitional wrapper ===
