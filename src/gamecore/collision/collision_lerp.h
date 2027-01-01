#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../player/coop_player_backend.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/particle/particle_effect_struct.h"
#include "boss_search_collision_effect_work_struct.h"
#include "../boss/weak_point_hit_record_struct.h"
#include "../player/weapon_list_struct.h"
#include "../../kernel/platform/coop_horse_backend.h"  // riddenHorse (UPGRADED)

extern "C" std::int32_t (*aomcc_clip_ccdFilterFn(std::uint32_t ps2CodeWord))(void*, void*);
extern "C" std::int32_t (*aomcc_clip_ccdObjPreFn(std::uint32_t ps2CodeWord))(void*, void*, void*, void*, float);
extern "C" std::int32_t (*aomcc_clip_ccdLeafPreFn(std::uint32_t ps2CodeWord))(void*, void*, void*);
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);
extern "C" std::int32_t boot_particle_emitter(std::int32_t node, std::int32_t geoPtr, std::int32_t delFn,
                                              std::int32_t subLink);  // boot_particle_emitter

namespace render {
inline void updateAudioVisualEffectChannels(float param1_f12, float param2_f13);  // 0x401AACE8
}
namespace kernel {
inline void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);  // 0x4000DC80
}
namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);                                                 // 0x402A7D28
inline float GetAmbientBrightnessOfLayoutObject(int32_t objId);                                     // 0x40273148
inline int32_t get_main_particle_effect_lod_from_sheet(const SParticleSheetData* effectSheet);      // 0x402B9388
inline int32_t get_sub_particle_effect_lod_from_sheet(SParticleSheetData* particleEffect);          // 0x402B9390
inline void* get_top_particle_effect_from_lod(uint8_t* particleLod);                                // 0x402B9398
inline int32_t shockRequest(const void* node);                                                      // 0x402C4B08
inline void GetCollisionDBGroupCallBack(int32_t groupHead, std::uint32_t cbWord, int32_t cbParam);  // 0x402A2F48
inline void GetCollisionDBSurfBoundary(float* out, const int32_t* collResult);                      // 0x40294620
inline void ConvertGeometryPointerZNormalMode(::manager::GeometryPointer* dst,
                                              const ::manager::GeometryPointer* src);  // 0x402AC928
inline uint64_t charrootdyn_getCollisionAttribute(const uint8_t* geomPtr);             // 0x4025DFC0
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);   // 0x402AC758
inline void SetGeometryPointerGlobalState(::manager::GeometryPointer* geoPtr, const uint32_t* quat,
                                          const uint32_t* pos);          // 0x402AC800
inline uint64_t get_particle_effect_id_from_sheet(uint64_t sheetId);     // 0x402B9320
inline int32_t get_particle_emitter_from_emitter_id(int32_t emitterId);  // 0x402B9370
}
namespace gamecore {
int bossStatGetActiveBoss();                        // 0x4010FC18
inline int getSelectWeapon();                       // 0x401B47B8
inline void sprWeaponGetMarkerPos(void* out);       // 0x401B4A00
inline uint64_t SCRGetFirstObj(uint32_t listAddr);  // 0x4013C3A0
inline int gcCreateScriptObj(void* entry, void* parent, int pool, int stackSize, int extraSize, int priority,
                             void* ctx);  // 0x4010B770
inline void boot_weakpoint_effect(float strength, float lightRangeScale, float lightIntensityScale,
                                  uint32_t* weakPointRec);  // 0x40147B58
inline void boot_weakpoint_hit_effect(int* weakPointRec);   // 0x40147C58
namespace swordfx_teardown_re {
inline void swordFxBegin(const std::uint32_t* quatPtr, const std::uint32_t* posPtr, std::int32_t bossFlag,
                         float spreadAngleDeg, float blendGlowAuraFlare, float blendLine);  // 0x401AB278
}
}

// Exact port of projectScreenCoordinateDirection (PREVIEW GAMECORE 0x401AB9E0), unnamed FUN_401ab9e0
// Name invented: not in the binary
// UPGRADED: mods -- projectScreenCoordinateDirection is hookable
// a0 = computeCollisionLerp's frame, whose first quad is the sword point.
inline void projectScreenCoordinateDirection(void* ctx, float argX, float argY) {
    AOM_MOD_HOOK(projectScreenCoordinateDirection, ctx, argX, argY);
    using namespace vu0;
    alignas(16) float zDir[4];
    alignas(16) float dirZYQuat[4];
    alignas(16) float originPos[4];
    alignas(16) float identityQuat[4];

    if (::gamecore::bossStatGetActiveBoss() == 0) {  // 0x401ABA04
        std::memset(originPos, 0, 16);               // 0x401ABB50
        originPos[3] = 1.0f;                         // 0x401ABB74
        std::memset(identityQuat, 0, 16);            // 0x401ABB70
        identityQuat[3] = 1.0f;                      // 0x401ABB94
        ::gamecore::swordfx_teardown_re::swordFxBegin(reinterpret_cast<const std::uint32_t*>(identityQuat),
                                                      reinterpret_cast<const std::uint32_t*>(originPos), 1, 0.0f, 0.0f,
                                                      0.0f);  // 0x401ABB90
        return;
    }

    {
        const vec4f v = load(static_cast<const std::uint8_t*>(ctx) + 0xB0);
        const float q = vrsqrt(1.0f, v.x * v.x + v.y * v.y + v.z * v.z);
        store(zDir, vec4f{v.x * q, v.y * q, v.z * q, v.w});  // 0x401ABA44
    }
    ::kernel::GetQuaternionByAxisDirZY(dirZYQuat, zDir,
                                       ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(
                                           cell::gamecore::swordLightUpAxis)));  // 0x401ABA58
    float ambientWeight = ::vu0::ps2_div((argY - swordMinAmbientWeak()),
                                         (swordMaxAmbientWeak() - swordMinAmbientWeak()));  // 0x401ABA8C
    ambientWeight =
        (ambientWeight < 0.0f)
            ? 0.0f
            : ((1.0f < ambientWeight)
                   ? 1.0f
                   : ambientWeight);  // min(max(x, 0), 1): a plain bc1t for the low end, bc1fl for the high.
    float lineWeight = ::vu0::ps2_div((argY - swordMinAmbientLineWeak()),
                                      (swordMaxAmbientLineWeak() - swordMinAmbientLineWeak()));  // 0x401ABAD0
    lineWeight = (lineWeight < 0.0f) ? 0.0f : ((1.0f < lineWeight) ? 1.0f : lineWeight);
    const float lo = swordAvRangeMinWeak();
    ::render::updateAudioVisualEffectChannels(::vu0::ps2_div((argX - lo), (swordAvRangeMaxWeak() - lo)),
                                              argY);  // 0x401ABB18
    ::gamecore::swordfx_teardown_re::swordFxBegin(reinterpret_cast<const std::uint32_t*>(dirZYQuat),
                                                  static_cast<const std::uint32_t*>(ctx), 1,
                                                  argX * swordMaxLineAngleWeak(), ambientWeight,
                                                  lineWeight);  // 0x401ABB3C
}

// Exact port of computeCollisionLerp (RETAIL GAMECORE 0x401C0E78), unnamed FUN_401ac158
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401AC158 -- the default brightness is 100.0f (preview 1.0f)
// UPGRADED: mods -- computeCollisionLerp is hookable
inline void computeCollisionLerp(uint8_t* obj, uint8_t* swordPos) {
    AOM_MOD_HOOK(computeCollisionLerp, obj, swordPos);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x100, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    ::gamecore::WeakPointHitRecord* const rec = reinterpret_cast<::gamecore::WeakPointHitRecord*>(sp);
    float& reach = rec->hitDist;
    std::int32_t& hitFlag = rec->hitFlag;
    std::uint8_t* const sp30 = reinterpret_cast<std::uint8_t*>(&rec->isTrigger);
    ::manager::GeometryPointer* const hitGeom = &rec->hitGeom;
    float* const surfBoundary = rec->surfBoundary;
    std::uint8_t* const sp90 = reinterpret_cast<std::uint8_t*>(rec->collisionWords);
    float* const markerDir = rec->refDir;
    float& spC0 = rec->bestDot;
    std::uint8_t* const markerPos = sp + 0xd0;
    float* const spE0 = reinterpret_cast<float*>(sp + 0xe0);
    float* const spF0 = reinterpret_cast<float*>(sp + 0xf0);

    std::memcpy(sp, reinterpret_cast<const void*>(&collisionLerpFrameInit()),
                0xD0);  // 0x401AC18C..D8
    float brightness = 100.0f;
    ::gamecore::sprWeaponGetMarkerPos(markerPos);                        // 0x401AC1DC
    store(sp, load(swordPos));                                           // 0x401AC1EC, jal delay slot
    if (::gamecore::getSelectWeapon() != ::gamecore::kWeaponSunSword) {  // 0x401AC1E8
        brightness = ::manager::GetAmbientBrightnessOfLayoutObject(
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(obj)));  // 0x401AC1FC
    }
    if (brightness < 0.0f)
        brightness = 0.0f;  // 0x401AC210 bc1tl
    {
        const vec4f m = load(markerPos), p = load(swordPos);
        store(markerDir, vec4f{m.x - p.x, m.y - p.y, m.z - p.z, m.w});  // 0x401AC224 vsub.xyz
    }
    const float lo = swordMinAmbientLineWeak();
    float t = ::vu0::ps2_div((brightness - lo), (swordMaxAmbientLineWeak() - lo));  // 0x401AC258
    t = (t < 0.0f) ? 0.0f
                   : ((1.0f < t) ? 1.0f : t);  // min(max(x, 0), 1): a plain bc1t for the low end, bc1fl for the high.
    markerDir[3] = 1.0f;                       // 0x401AC264

    {
        using namespace ::kernel::xff_import;
        ::manager::SParticleSheetData* const sheet =
            ps2ptr<::manager::SParticleSheetData>(rd32(resolveImport("SParticleSheetData_S_LINE_BOSS")));  // 0x401AC280
        const std::int32_t mainLod = ::manager::get_main_particle_effect_lod_from_sheet(sheet);
        const std::int32_t subLod = ::manager::get_sub_particle_effect_lod_from_sheet(sheet);
        const std::uint32_t topMain = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::get_top_particle_effect_from_lod(ps2ptr<uint8_t>(static_cast<std::uint32_t>(mainLod)))));
        const std::uint32_t topSub = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::get_top_particle_effect_from_lod(ps2ptr<uint8_t>(static_cast<std::uint32_t>(subLod)))));
        const ::manager::ParticleEffect* const effectMain = ps2ptr<::manager::ParticleEffect>(topMain);
        const ::manager::ParticleEffect* const effectSub = ps2ptr<::manager::ParticleEffect>(topSub);
        const float mainv = effectMain->life * effectMain->speed;
        const float subv = effectSub->life * effectSub->speed;
        reach = subv + (mainv - subv) * t;  // 0x401AC2D4
    }
    {
        const vec4f d = load(markerDir);
        const float q = vrsqrt(1.0f, d.x * d.x + d.y * d.y + d.z * d.z);
        store(markerDir, vec4f{d.x * q, d.y * q, d.z * q, d.w});  // 0x401AC2F8
    }

    ::manager::GetCollisionDBGroupCallBack(
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->weakPointColiGroup)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::bossWeakPointHitDetection),
        static_cast<int32_t>(static_cast<std::uint32_t>(s_frame)));  // 0x401AC310
    if (hitFlag != 0) {                                              // 0x401AC318
        ::manager::GetCollisionDBSurfBoundary(surfBoundary,
                                              reinterpret_cast<const int32_t*>(sp90));  // 0x401AC324
        ::manager::ConvertGeometryPointerZNormalMode(hitGeom,
                                                     hitGeom);  // 0x401AC33C
        ::gamecore::boot_weakpoint_effect(1.0f, rec->lightRangeScale, rec->lightIntensityScale,
                                          reinterpret_cast<uint32_t*>(sp30));  // 0x401AC354
        ::gamecore::boot_weakpoint_hit_effect(reinterpret_cast<int*>(sp30));   // 0x401AC360

        const float now = gcGlobal()->gameTime;  // gcGlobalVar+0x178
        const float last = static_cast<float>(reinterpret_cast<std::int32_t&>(swordShockLastTimeWeak()));  // cvt.s.w
        const float interval = static_cast<float>(reinterpret_cast<std::int32_t&>(swordShockIntervalWeak()));
        // 0x401AC388..A4: the ShockList_digi2 word is stored at sp+0xF0/0xF4 and copied to sp+0xE0.
        const std::uint32_t shock = ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ShockList_digi2"));
        *reinterpret_cast<std::uint32_t*>(&spF0[1]) = shock;
        *reinterpret_cast<std::uint32_t*>(spF0) = shock;
        std::memcpy(spE0, spF0, 8);
        if (interval < now - last) {  // 0x401AC3A8
            ::manager::shockRequest(
                ps2ptr<const uint8_t>(*reinterpret_cast<const std::uint32_t*>(spE0)));  // 0x401AC3B4
            reinterpret_cast<std::int32_t&>(swordShockLastTimeWeak()) =
                static_cast<std::int32_t>(gcGlobal()->gameTime);  // cvt.w.s
        }
    }

    // 0x3C8EFA34 is degrees to radians; 0x4020A49C / 0x4020A4A0 hold degrees.
    const float degToRad = 0x1.1df468p-6f;
    const float minAngle = swordMinAngleWeak() * degToRad;
    const float screenAngle = (1.0f - (spC0 + 1.0f) * 0.5f) * 0x1.921fb4p+1f;
    const float angleRange = swordMaxAngleWeak() * degToRad - minAngle;
    projectScreenCoordinateDirection(sp, ::vu0::ps2_div((screenAngle - minAngle), angleRange),
                                     brightness);  // 0x401AC434
}

// Exact port of updateWeakpointEffectDisplay (PREVIEW GAMECORE 0x401AC7D8), unnamed FUN_401ac7d8
// Name invented: not in the binary
// UPGRADED: mods -- updateWeakpointEffectDisplay is hookable
// a0 = the sword's world point. sp+0x00 is the 0xD0-byte record checkBossWeakPointHit fills,
// built from a zeroed copy at sp+0xD0 whose +0x10 holds the high threshold.
inline void updateWeakpointEffectDisplay(uint64_t* swordPoint) {
    AOM_MOD_HOOK(updateWeakpointEffectDisplay, swordPoint);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x1A0, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    ::gamecore::WeakPointHitRecord* const rec = reinterpret_cast<::gamecore::WeakPointHitRecord*>(sp);
    ::gamecore::WeakPointHitRecord* const initRecord = rec + 1;
    float& hitDist = rec->hitDist;
    std::int32_t& hitFlag = rec->hitFlag;
    float& sp1C = rec->scale;
    std::uint8_t* const sp30 = reinterpret_cast<std::uint8_t*>(&rec->isTrigger);
    ::manager::GeometryPointer* const hitGeom = &rec->hitGeom;
    float& initHitDist = initRecord->hitDist;

    std::memset(initRecord, 0, 0xD0);   // 0x401AC808 memset
    initHitDist = swordGlowDistMax();   // 0x401AC81C
    std::memcpy(sp, initRecord, 0xD0);  // 0x401AC820..78
    store(sp, load(swordPoint));        // 0x401AC880, jal delay slot
    ::manager::GetCollisionDBGroupCallBack(
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->weakPointColiGroup)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::checkBossWeakPointHit),
        static_cast<int32_t>(static_cast<std::uint32_t>(s_frame)));  // 0x401AC87C

    const float lo = swordGlowDistMin();
    const float hi = swordGlowDistMax();
    const bool enabled = reinterpret_cast<const std::int32_t&>(swordGlowParticle()) != 0;
    if (hitFlag != 0) {  // 0x401AC888
        float r = ::vu0::ps2_div((hitDist - lo), (hi - lo));
        r = (r < 0.0f)
                ? 0.0f
                : ((1.0f < r) ? 1.0f : r);  // min(max(x, 0), 1): a plain bc1t for the low end, bc1fl for the high.
        const float glowLevel = (1.0f - r) * sp1C;  // 0x401AC8F0
        if (enabled) {                              // 0x401AC8F4
            const std::uint32_t handle = swordGlowGeometry();
            ::manager::SetGeometryPointerGlobalState(
                ps2ptr<::manager::GeometryPointer>(handle + offsetof(::manager::ParticleEmitter, geometryPointer)),
                ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(cell::gamecore::fxQuatCellDefault)),
                reinterpret_cast<const uint32_t*>(fxPosCellDefault()));
            ::manager::set_npe_blend_ratio_particle_emitter(
                1.0f - glowLevel,
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SParticleSheetData_S_GLOW_CLEAR")),
                swordGlowParticle());
        }
        ::manager::ConvertGeometryPointerZNormalMode(hitGeom,
                                                     hitGeom);  // 0x401AC928
        ::gamecore::boot_weakpoint_effect(glowLevel, rec->lightRangeScale, rec->lightIntensityScale,
                                          reinterpret_cast<uint32_t*>(sp30));  // 0x401AC93C
    } else {
        float r = ::vu0::ps2_div((0.0f - lo), (hi - lo));
        r = (r < 0.0f) ? 0.0f : ((1.0f < r) ? 1.0f : r);
        const float glowLevel = (1.0f - r) * 0.0f;  // 0x401AC9B0
        if (enabled) {                              // 0x401AC9B4
            const std::uint32_t handle = swordGlowGeometry();
            ::manager::SetGeometryPointerGlobalState(
                ps2ptr<::manager::GeometryPointer>(handle + offsetof(::manager::ParticleEmitter, geometryPointer)),
                ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(cell::gamecore::fxQuatCellDefault)),
                reinterpret_cast<const uint32_t*>(fxPosCellDefault()));
            ::manager::set_npe_blend_ratio_particle_emitter(
                1.0f - glowLevel,
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SParticleSheetData_S_GLOW_CLEAR")),
                swordGlowParticle());
        }
    }
}

namespace gamecore {
namespace boss_search_collision_effect_re {

// Exact port of computeScalarLerpNormalizeChain (RETAIL GAMECORE 0x401C1A10)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401ACCD8 -- character class offsets
// UPGRADED: coop -- the fade fiber runs in the context of the player whose beam started it
// UPGRADED: coop -- the ray leaves out the horse the player rides, whoever owns it
// UPGRADED: mods -- computeScalarLerpNormalizeChain is hookable
// a0 = the sword point, a1 = the marker direction, f12 = the lerp t. The work block is .bss
// 0x4022B110 (sect 11 + 0x1B710); its fade fiber is weaponFrameUpdateLoop.
inline void computeScalarLerpNormalizeChain(void* swordPos, void* swordDir, float reachRatio) {
    AOM_MOD_HOOK(computeScalarLerpNormalizeChain, swordPos, swordDir, reachRatio);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x70, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    float* const rayEnd = reinterpret_cast<float*>(sp + 0x10);
    float* const planeNormal = reinterpret_cast<float*>(sp + 0x20);
    float* const planeOffset = reinterpret_cast<float*>(sp + 0x30);
    std::uint8_t* const planeQuat = sp + 0x40;
    std::uint8_t* const sheetIds = sp + 0x50;
    float* const sheetWords = reinterpret_cast<float*>(sp + 0x60);
    constexpr std::uint32_t kWork = cell::gamecore::scalarLerpChainWork;
    ::gamecore::BossSearchCollisionEffectWork* const wk = ps2ptr<::gamecore::BossSearchCollisionEffectWork>(kWork);
    ::manager::GeometryPointer* const geom = &wk->hitGeometry;

    const std::uint64_t firstObj = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // 0x401ACD10
    if (firstObj == 0)
        return;
    ::manager::CharacterClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(
            static_cast<uint32_t>(static_cast<std::uint32_t>(firstObj))))));  // 0x401ACD20

    float reach;
    {
        using namespace ::kernel::xff_import;
        ::manager::SParticleSheetData* const sheet =
            ps2ptr<::manager::SParticleSheetData>(rd32(resolveImport("SParticleSheetData_S_LINE")));  // 0x401ACD30
        const std::int32_t mainLod = ::manager::get_main_particle_effect_lod_from_sheet(sheet);
        const std::int32_t subLod = ::manager::get_sub_particle_effect_lod_from_sheet(sheet);
        const std::uint32_t topMain = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::get_top_particle_effect_from_lod(ps2ptr<uint8_t>(static_cast<std::uint32_t>(mainLod)))));
        const std::uint32_t topSub = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::get_top_particle_effect_from_lod(ps2ptr<uint8_t>(static_cast<std::uint32_t>(subLod)))));
        const ::manager::ParticleEffect* const effectMain = ps2ptr<::manager::ParticleEffect>(topMain);
        const ::manager::ParticleEffect* const effectSub = ps2ptr<::manager::ParticleEffect>(topSub);
        const float subv = effectSub->life * effectSub->speed;
        const float mainv = effectMain->life * effectMain->speed;
        reach = subv + (mainv - subv) * reachRatio;  // 0x401ACD8C
    }

    float* const end = rayEnd;
    {
        vec4f v = load(swordDir);  // 0x401ACD78 lq / sq
        const float q = vrsqrt(1.0f, v.x * v.x + v.y * v.y + v.z * v.z);
        v = {v.x * q, v.y * q, v.z * q, v.w};
        v = {v.x * reach, v.y * reach, v.z * reach, v.w};  // vmulbc.xyz.x
        const vec4f o = load(swordPos);
        store(end, vec4f{v.x + o.x, v.y + o.y, v.z + o.z, v.w});  // vadd.xyz
    }
    rayEnd[3] = 1.0f;  // 0x401ACDE8, jal delay slot
    const std::uint64_t secondObj =
        ::kernel::platform::coop::riddenHorse(static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)))));  // 0x401ACDE4
    *reinterpret_cast<std::uint32_t*>(sp) = static_cast<std::uint32_t>(secondObj);  // 0x401ACE2C, the 9th argument

    const std::int16_t idx = cls->characterType;  // 0x401ACDEC lh
    const std::uint32_t list = static_cast<std::uint32_t>(cls->characterTypeGroups) +
                               static_cast<std::uint32_t>(static_cast<std::int32_t>(idx) * 4);
    if (::manager::ClipCollisionDirectCallBack(
            reinterpret_cast<std::int32_t*>(geom), static_cast<float*>(swordPos), end, static_cast<std::int32_t>(list),
            aomcc_clip_ccdFilterFn(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::collisionObjectJudgeExceptOneObj)),
            nullptr, nullptr,
            aomcc_clip_ccdRecFn(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::checkCharacterAttackAttr)),  // 401c1b50
            ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(secondObj))) == 0) {    // 0x401ACE28
        return;
    }

    swordFlareHitPlaneAttribute() =
        ::manager::charrootdyn_getCollisionAttribute(reinterpret_cast<const uint8_t*>(geom));  // 0x401ACE38 / 4C sd
    const float* const plane = ::manager::GetGeometryPointerSurfacePlane(geom);                // 0x401ACE48
    store(planeNormal, load(plane));
    {
        const vec4f p = load(planeNormal);
        const float s = collisionPosOffset();  // 0x3DCCCCCC
        store(planeOffset, vec4f{p.x * s, p.y * s, p.z * s, p.w});
        float* const gpos = wk->effectPos;
        const vec4f g = load(gpos);
        store(gpos, vec4f{g.x + p.x * s, g.y + p.y * s, g.z + p.z * s, g.w});  // 0x401ACE88 vadd.xyz
    }
    ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(planeQuat), planeNormal,
                                       ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(
                                           cell::gamecore::swordLightUpAxis)));  // 0x401ACE9C
    ::manager::SetGeometryPointerGlobalState(geom, reinterpret_cast<const uint32_t*>(planeQuat),
                                             reinterpret_cast<const uint32_t*>(wk->effectPos));  // 0x401ACEB0

    float& fade = wk->fade;
    if (wk->active != 0) {  // 0x401ACEBC bnel
        if (fade <= 1.0f)
            fade = 1.0f;  // 0x401ACF88 bc1tl
        return;
    }

    *reinterpret_cast<std::uint32_t*>(sheetWords) =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SParticleSheetData_S_REACTION_SUB"));
    *reinterpret_cast<std::uint32_t*>(&sheetWords[1]) =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SParticleSheetData_S_REACTION"));
    wk->active = 1;                        // 0x401ACEEC
    std::memcpy(sheetIds, sheetWords, 8);  // ldl/ldr + sdl/sdr
    fade = 1.0f;                           // 0x401ACF04
    ::gamecore::BossSearchCollisionEffectEmitter* slot = wk->emitters;
    for (int i = 0; i < 2; ++i, ++slot) {  // 0x401ACF08..4C
        if (slot->emitterId != 0)
            continue;
        const std::uint64_t effectId = ::manager::get_particle_effect_id_from_sheet(
            *reinterpret_cast<const std::uint32_t*>(sheetIds + 4 * i));  // 0x401ACF14
        const std::int32_t emitter = boot_particle_emitter(
            static_cast<std::int32_t>(effectId), static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(geom)),
            static_cast<std::int32_t>(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::clearBossSearchCollisionEffectWork)),
            static_cast<std::int32_t>(kWork));  // 0x401ACF28
        slot->emitterId = static_cast<std::uint32_t>(emitter);
        slot->emitter =
            static_cast<std::uint32_t>(::manager::get_particle_emitter_from_emitter_id(emitter));  // 0x401ACF34
    }
    const int fadeObj = ::gamecore::gcCreateScriptObj(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::weaponFrameUpdateLoop)),
        ::kernel::ps2mem::ps2ptr<void>(kWork), static_cast<int>(::kernel::rootPtn), 8192, 0, 8,
        ::kernel::ps2mem::ps2ptr<void>(
            static_cast<std::uint32_t>(cell::gamecore::strBossSearchCollisionEffect)));  // 0x401ACF74
    coopTagToActive(static_cast<std::uint32_t>(fadeObj));
}

}  // namespace boss_search_collision_effect_re
}  // namespace gamecore
