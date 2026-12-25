#pragma once
#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/particle/particle_effect_struct.h"
#include "weapon_list_struct.h"

// The local callees of computeDirectionDotProducts, recovered from its R_MIPS_26 relocations.
namespace render {
inline void updateAudioVisualEffectChannels(float param1_f12, float param2_f13);  // debug/debug_mesh.h
}
namespace kernel {
inline void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);  // 0x4000DC80
}
namespace manager {
inline float GetAmbientBrightnessOfLayoutObject(int32_t objId);                                 // 0x40273148
inline int32_t get_main_particle_effect_lod_from_sheet(const SParticleSheetData* effectSheet);  // 0x402B9388
inline int32_t get_sub_particle_effect_lod_from_sheet(SParticleSheetData* particleEffect);      // 0x402B9390
inline void* get_top_particle_effect_from_lod(uint8_t* particleLod);                            // 0x402B9398
inline int32_t shockRequest(const void* node);                                                  // 0x402C4B08
}
namespace gamecore {
int bossStatGetActiveBoss();                                            // 0x4010FC18
inline int getSelectWeapon();                                           // 0x401B47B8
inline void bossStatGetBossCloudPos(uint8_t* out, int32_t bossStatus);  // 0x4010FFE8
inline void sprWeaponGetMarkerPos(void* out);                           // 0x401B4A00
namespace swordfx_teardown_re {
inline void swordFxBegin(const std::uint32_t* quatPtr, const std::uint32_t* posPtr, std::int32_t bossFlag,
                         float spreadAngleDeg, float blendGlowAuraFlare, float blendLine);
}
namespace boss_search_collision_effect_re {
inline void computeScalarLerpNormalizeChain(void* a0, void* a1, float f12);  // 0x401ACCD8
}
}

// Exact port of computeDirectionDotProducts (RETAIL GAMECORE 0x401C1CF8), unnamed FUN_401c1cf8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401ACFC0 -- the default brightness is 100.0f (preview 1.0f), and the
// shock request also needs .data+0x1844 below f20
// a0 = the sword object, a1 = the sword's world point. Frame: sp+0x00 the marker direction,
// sp+0x10 the boss-cloud direction, sp+0x20 the quaternion, sp+0x30 the marker position.
// UPGRADED: mods -- computeDirectionDotProducts is hookable
// Cells are sect-5 .data (retail base 0x4022C290) unless named.
inline void computeDirectionDotProducts(uint8_t* objPtr, uint8_t* swordPosIn) {
    AOM_MOD_HOOK(computeDirectionDotProducts, objPtr, swordPosIn);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    // Each [0,1] clamp is spelled as the binary does: a plain bc1t for the low end, bc1fl for the high.

    const std::uint32_t obj = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(objPtr));  // s0
    uint8_t* const swordPos = swordPosIn;                                                            // s3

    const int boss = ::gamecore::bossStatGetActiveBoss();  // 0x401ACFF0 -> s2
    if (boss == 0)
        return;

    float ambient = 100.0f;                                                                       // 0x42C80000
    if (::gamecore::getSelectWeapon() != ::gamecore::kWeaponSunSword) {                           // 0x401AD004
        ambient = ::manager::GetAmbientBrightnessOfLayoutObject(static_cast<std::int32_t>(obj));  // 0x401AD020
    }
    float f20 = 0.0f;
    if (ambient < f20)
        ambient = f20;  // 0x401AD034 bc1tl

    alignas(16) uint8_t zDir[16], sp10[16], sp20[16], sp30[16];
    ::gamecore::bossStatGetBossCloudPos(sp10, boss);  // 0x401AD044
    {
        vec4f a = load(sp10);
        const vec4f p = load(swordPos);
        a = {a.x - p.x, a.y - p.y, a.z - p.z, a.w};
        const float q = vrsqrt(1.0f, a.x * a.x + a.y * a.y + a.z * a.z);  // 0x401AD070
        store(sp10, vec4f{a.x * q, a.y * q, a.z * q, a.w});
    }
    ::gamecore::sprWeaponGetMarkerPos(sp30);  // 0x401AD084
    {
        vec4f a = load(sp30);
        const vec4f p = load(swordPos);
        a = {a.x - p.x, a.y - p.y, a.z - p.z, a.w};
        const float q = vrsqrt(1.0f, a.x * a.x + a.y * a.y + a.z * a.z);  // 0x401AD0B0
        store(zDir, vec4f{a.x * q, a.y * q, a.z * q, a.w});
    }
    ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(sp20), reinterpret_cast<const float*>(zDir),
                                       ps2ptr<float>(cell::gamecore::swordLightUpAxis));  // 0x401AD0D0, (0,1,0,1)

    float f21, f3;
    {
        const vec4f a = load(zDir), b = load(sp10);  // 0x401AD0D8
        f21 = a.x * b.x + a.y * b.y + a.z * b.z;
    }
    {
        const vec4f a = load(zDir), b = load(sp10);  // 0x401AD0FC
        f3 = a.x * b.x + a.y * b.y + a.z * b.z;
    }

    const float degToRad = 0x1.1df468p-6f;  // 0x3C8EFA34
    f3 = (f3 + 1.0f) * 0.5f;
    const float lo = swordMinAngle() * degToRad;
    const float hi = swordMaxAngle() * degToRad;
    f3 = ::vu0::ps2_div(((1.0f - f3) * 0x1.921fb4p+1f - lo), (hi - lo));  // 0x40490FDA
    float angleRatio = 0.0f;                                              // 0x401AD188
    if (!(f3 < 0.0f)) {
        angleRatio = 1.0f;
        if (!(1.0f < f3))
            angleRatio = f3;
    }

    const float t24 = ::vu0::ps2_div((ambient - swordMinAmbient()), (swordMaxAmbient() - swordMinAmbient()));
    float ambientRatio = 0.0f;  // 0x401AD1CC
    if (!(t24 < 0.0f)) {
        ambientRatio = 1.0f;
        if (!(1.0f < t24))
            ambientRatio = t24;
    }
    const float t20 =
        ::vu0::ps2_div((ambient - swordMinAmbientLine()), (swordMaxAmbientLine() - swordMinAmbientLine()));
    f20 = 0.0f;  // 0x401AD21C
    if (!(t20 < 0.0f)) {
        f20 = 1.0f;
        if (!(1.0f < t20))
            f20 = t20;
    }

    {
        using namespace ::kernel::xff_import;
        ::manager::SParticleSheetData* const sheet =
            ps2ptr<::manager::SParticleSheetData>(rd32(resolveImport("SParticleSheetData_S_LINE")));  // 0x401AD248
        const std::int32_t mainLod = ::manager::get_main_particle_effect_lod_from_sheet(sheet);
        const std::int32_t subLod = ::manager::get_sub_particle_effect_lod_from_sheet(sheet);
        ::manager::get_top_particle_effect_from_lod(ps2ptr<uint8_t>(static_cast<std::uint32_t>(mainLod)));
        ::manager::get_top_particle_effect_from_lod(ps2ptr<uint8_t>(static_cast<std::uint32_t>(subLod)));
    }

    const float threshold = swordLineChangeThreshold();
    float c21 = 0.0f;
    if (!(f21 < 0.0f)) {
        c21 = 1.0f;
        if (!(1.0f < f21))
            c21 = f21;
    }
    const float tOffset = c21 - threshold;
    float offset = 0.0f;  // 0x401AD2B4
    if (!(tOffset < 0.0f)) {
        offset = 1.0f;
        if (!(1.0f < tOffset))
            offset = tOffset;
    }
    const float tRatio = ::vu0::ps2_div(offset, (1.0f - threshold));
    float ratio = 0.0f;  // 0x401AD2F8
    if (!(tRatio < 0.0f)) {
        ratio = 1.0f;
        if (!(1.0f < tRatio))
            ratio = tRatio;
    }

    const float base = swordAvRangeMin();
    const float avRatio = ::vu0::ps2_div((angleRatio - base), (swordAvRangeMax() - base));  // 0x401AD358
    swordLineWidthTarget() = swordLineWidthMax() * ratio;     // 0x401AD360, jal delay slot
    ::render::updateAudioVisualEffectChannels(avRatio, f20);  // 0x401AD35C

    ::gamecore::swordfx_teardown_re::swordFxBegin(reinterpret_cast<const std::uint32_t*>(sp20),
                                                  reinterpret_cast<const std::uint32_t*>(swordPos), 0,
                                                  angleRatio * swordMaxLineAngle(), ambientRatio, f20);  // 0x401AD380

    f21 = 0x1.47ae14p-7f;           // 0x3C23D70A = 0.01f
    if (!(angleRatio < f21)) {      // 0x401AD38C bc1f
        swordLastAimDist() = 1.0f;  // 0x401AD438
        return;
    }
    ::gamecore::boss_search_collision_effect_re::computeScalarLerpNormalizeChain(swordPos, zDir, f20);  // 0x401AD3A0
    if (f21 <= swordLastAimDist() && swordShockLightThreshold() < f20) {                                // 0x401AD3AC
        using namespace ::kernel::xff_import;
        const float now = gcGlobal()->gameTime;  // gcGlobalVar+0x178
        const float last = static_cast<float>(*ps2ptr<std::int32_t>(cell::gamecore::swordShockLastTime));  // cvt.s.w
        const float interval = static_cast<float>(reinterpret_cast<std::int32_t&>(swordShockInterval()));
        // 0x401AD3E4..0x401AD400 copy the ShockList_digi2 word through sp+0x50 to sp+0x40, and
        // the call reads it back from sp+0x44 -- the same word.
        const std::uint32_t shock = rd32(resolveImport("ShockList_digi2"));
        if (interval < now - last) {                                // 0x401AD404
            ::manager::shockRequest(ps2ptr<const uint8_t>(shock));  // 0x401AD410
            *ps2ptr<std::int32_t>(cell::gamecore::swordShockLastTime) =
                static_cast<std::int32_t>(gcGlobal()->gameTime);  // cvt.w.s
        }
    }
    swordLastAimDist() = angleRatio;  // 0x401AD3B4 / 40C / 428
}
