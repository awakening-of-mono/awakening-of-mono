#pragma once

#include <cstdint>
#include "../effects/glow_slot_struct.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../../manager/lighting/light_col_man_struct.h"

// Unknown GAMECORE functions in 0x40146xxx range

namespace gamecore {
inline std::uint64_t _SCRSetupLWS(std::uint32_t animDef, std::uint32_t geoPointer, std::uint32_t offsetPosPtr,
                                  std::uint32_t quatPtr, std::uint32_t parentObj);
inline bool chkBossWeakTexExist(int weakPointIndex);
inline bool chkBossTrigTexExist(std::int32_t trigPointIndex);
}

extern "C" {
std::int32_t boot_particle_emitter(std::int32_t node, std::int32_t geoPtr, std::int32_t delFn, std::int32_t subLink);
}

namespace gamecore {
// Exact port of scaleFloatFields (PREVIEW GAMECORE 0x401480C8), unnamed FUN_401480c8:
// Name invented: not in the binary
inline void scaleFloatFields(std::int32_t lightClass) {
    auto* lc = ::kernel::ps2mem::ps2ptr<::manager::GameLightClass>(static_cast<std::uint32_t>(lightClass));
    const auto* prm = ::kernel::ps2mem::ps2ptr<const GlowSlot>(lc->userParam);  // 401480c8 lw v0,80(a0)
    const float intensity = lc->intensity;                                      // 401480d4 lwc1 f1,36(a0)
    lc->range = lc->range * prm->lightRangeScale;                               // 401480d8/dc
    lc->intensity = intensity * (prm->lightIntensityScale * prm->curStrength);  // 401480e8/ec, 401480f4 ds
}
}  // namespace gamecore

// Exact port of setupLwsAndTextures (PREVIEW GAMECORE 0x40146910)
// Name invented: not in the binary
// UPGRADED: mods -- setupLwsAndTextures is hookable
//   Lazily sets up and starts an LWS, binds selected LWS entries back to
//   effectWorkAddr, then lazily creates up to four boss weak/trigger texture handles.
inline void setupLwsAndTextures(std::uintptr_t effectWorkAddr, std::uintptr_t geoPtr) {
    AOM_MOD_HOOK(setupLwsAndTextures, effectWorkAddr, geoPtr);
    // The 2x4 sheet table at sp+0x20..sp+0x3C.  Eight distinct imports, loaded at 0x40146938..0x40146958
    // and stored in index order; only [0..7] is ever read (index = *obj * 4 + record), and the
    // upper eight stay zero -- which is also what the fused placeholder supplied.
    uint32_t stack_values[16] = {
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_WEAKNESS_BASE")),  // sp+0x20
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_WEAKNESS_PARTICLE")),  // sp+0x24
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_WEAKNESS_FLARE")),                   // sp+0x28
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SParticleSheetData_S_WEAKNESS")),  // sp+0x2C
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_TRIGGER_BASE")),  // sp+0x30
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_TRIGGER_PARTICLE")),  // sp+0x34
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_TRIGGER_FLARE")),                   // sp+0x38
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SParticleSheetData_S_TRIGGER")),  // sp+0x3C
    };

    auto* work = reinterpret_cast<int32_t*>(effectWorkAddr);
    if (work[0x1b] == 0) {
        uint64_t lws = ::gamecore::_SCRSetupLWS(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                                    "ScriptAnimationObjDef_BOSS_WEAKNESS_LIGHT")),
                                                static_cast<std::uint32_t>(geoPtr), cell::kernel::ZeroPoint,
                                                cell::kernel::IdentityQuaternion, 0);
        work[0x1b] = static_cast<int32_t>(lws);

        ::manager::ScriptAnimationClass* const lws_work =
            ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lws)));
        auto* table =
            reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(lws_work->animDefClass)));
        int32_t entry_count = *table;
        if (0 < entry_count) {
            int32_t type_offset = 0;
            for (int32_t i = 0; i < entry_count;) {
                auto* entry = reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(i * 8 + lws_work->entryObjs));
                int32_t bind_obj = 0;
                bool should_bind = false;
                if (*entry == 0) {
                    int32_t type =
                        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(table[6] + type_offset));
                    if (type < 0x1b) {
                        should_bind = false;
                    } else if (type < 0x1d) {
                        bind_obj = entry[1];
                        should_bind = true;
                    } else if (type < 0x24) {
                        if (0x20 < type) {
                            bind_obj = entry[1];
                            should_bind = true;
                        }
                    } else {
                        should_bind = false;
                    }
                    if (should_bind && bind_obj != 0) {
                        ::manager::SetGameLightUserParam(bind_obj, static_cast<uint32_t>(effectWorkAddr));
                        ::manager::SetGameLightUserFunc(
                            bind_obj,
                            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::scaleFloatFields));
                        table = reinterpret_cast<int32_t*>(
                            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(lws_work->animDefClass)));
                    }
                }
                ++i;
                type_offset += 0x0c;
                entry_count = *table;
            }
        }
        ::_SCRStartLWS(work[0x1b], -1, 5, 0);
    }

    auto* tex_slot = work + 7;
    for (int32_t i = 0; i < 4; ++i, tex_slot += 4) {
        if (*tex_slot != 0) {
            continue;
        }

        bool exists =
            (work[0] == 0) ? ::gamecore::chkBossWeakTexExist(work[2]) : ::gamecore::chkBossTrigTexExist(work[2]);
        if (i == 0 && exists) {
            continue;
        }

        uint32_t setup_value = stack_values[work[0] * 4 + i];
        uint64_t setup = ::manager::get_particle_effect_id_from_sheet(setup_value);
        const int32_t handle = ::boot_particle_emitter(
            static_cast<int32_t>(setup), static_cast<int32_t>(geoPtr),
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::clearSlotResetOwner),
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(tex_slot)));
        tex_slot[0] = handle;
        tex_slot[1] = ::manager::get_particle_emitter_from_emitter_id(static_cast<int32_t>(handle));
        tex_slot[2] = 1;
    }
}

// Exact port of interpolateTextureBlend (PREVIEW GAMECORE 0x40146D40)
// Name invented: not in the binary
// UPGRADED: mods -- interpolateTextureBlend is hookable
inline uint32_t interpolateTextureBlend(int32_t* glowSlotWords) {
    AOM_MOD_HOOK(interpolateTextureBlend, glowSlotWords);
    // The 2x4 sheet table at sp+0x20..sp+0x3C.  Eight distinct imports, loaded at 0x40146DB8..0x40146DE0
    // and stored in index order; only [0..7] is ever read (index = *obj * 4 + record), and the
    // upper eight stay zero -- which is also what the fused placeholder supplied.
    uint32_t stack_values[16] = {
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_WEAKNESS_BASE")),  // sp+0x20
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_WEAKNESS_PARTICLE")),  // sp+0x24
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_WEAKNESS_FLARE")),                   // sp+0x28
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SParticleSheetData_S_WEAKNESS")),  // sp+0x2C
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_TRIGGER_BASE")),  // sp+0x30
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_TRIGGER_PARTICLE")),  // sp+0x34
        ::kernel::xff_import::rd32(
            ::kernel::xff_import::resolveImport("SParticleSheetData_S_TRIGGER_FLARE")),                   // sp+0x38
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("SParticleSheetData_S_TRIGGER")),  // sp+0x3C
    };

    ::gamecore::GlowSlot* const blend = reinterpret_cast<::gamecore::GlowSlot*>(glowSlotWords);
    blend->curStrength = blend->curStrength +
                         (blend->strength - blend->curStrength) * (weakGlowSpeed()) * ((gcGlobal()->gameDelta) * 30.0f);

    ::gamecore::GlowEmitter* slot = blend->emitter1C;
    for (int32_t i = 0; i < 4; ++i, ++slot) {
        if (slot->emitterId != 0) {
            ::manager::set_npe_blend_ratio_particle_emitter(1.0f - blend->curStrength,
                                                            stack_values[blend->effectType * 4 + i],
                                                            static_cast<uint64_t>(slot->emitterId));
            slot->state = 2;
        }
    }

    float target = blend->strength;
    float diff = blend->curStrength - target;
    if (diff < 0.0f) {
        if (diff <= -0.01f) {
            return 0;
        }
    } else if (0.01f <= diff) {
        return 0;
    }
    blend->curStrength = target;
    return 1;
}

namespace gamecore {
void initNicoEntity(int* obj, std::int32_t flag);  // link/bridges/gamecore_to_manager.h

// Exact port of runScriptStateMachine (RETAIL GAMECORE 0x4014DF00), the "boot_weakpoint_effect"
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401481A0 -- the hold time is read once, 0x4022D588 or 0x4022D58C by param+0
// UPGRADED: mods -- runScriptStateMachine is hookable
inline void runScriptStateMachine(std::uintptr_t glowSlotAddr) {
    AOM_MOD_HOOK(runScriptStateMachine, glowSlotAddr);
    const float& clock = gcGlobal()->gameTime;
    const float holdTime = *reinterpret_cast<const float*>(static_cast<std::uintptr_t>(
        reinterpret_cast<::gamecore::GlowSlot*>(glowSlotAddr)->effectType == 0 ? cell::gamecore::weakGlowTime
                                                                               : cell::gamecore::weakGlowTimeAlt));
    reinterpret_cast<::gamecore::GlowSlot*>(glowSlotAddr)->state = 0;
    reinterpret_cast<::gamecore::GlowSlot*>(glowSlotAddr)->updateTime = clock;
    while (reinterpret_cast<::gamecore::GlowSlot*>(glowSlotAddr)->active != 0) {
        const int32_t state = static_cast<int32_t>(reinterpret_cast<::gamecore::GlowSlot*>(glowSlotAddr)->state);
        if (state == 1) {
            ::interpolateTextureBlend(reinterpret_cast<int32_t*>(glowSlotAddr));
            if (holdTime < ::vu0::ps2_fsub(clock, reinterpret_cast<::gamecore::GlowSlot*>(glowSlotAddr)->updateTime)) {
                reinterpret_cast<uint32_t&>(reinterpret_cast<::gamecore::GlowSlot*>(glowSlotAddr)->strength) = 0;
                reinterpret_cast<::gamecore::GlowSlot*>(glowSlotAddr)->state = 2;
            }
        } else if (state < 2) {
            if (state == 0 && ::interpolateTextureBlend(reinterpret_cast<int32_t*>(glowSlotAddr)) != 0) {
                reinterpret_cast<::gamecore::GlowSlot*>(glowSlotAddr)->state = 1;
                reinterpret_cast<::gamecore::GlowSlot*>(glowSlotAddr)->updateTime = clock;
            }
        } else if (state == 2 && ::interpolateTextureBlend(reinterpret_cast<int32_t*>(glowSlotAddr)) != 0) {
            ::gamecore::initNicoEntity(reinterpret_cast<int*>(glowSlotAddr), 0);
            reinterpret_cast<::gamecore::GlowSlot*>(glowSlotAddr)->state = 3;
        }
        ::gamecore::scrRun();
    }
}
}  // namespace gamecore
