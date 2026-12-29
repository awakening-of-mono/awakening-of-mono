#pragma once
#include "../../manager/character/script_class_header_struct.h"
#include "../../manager/collision/damage_class_struct.h"
#include "../script/scr_param_struct.h"
#include "boss_common_decls.h"
#include "../script/play_lws_from_work_records.h"  // GAMECORE 0x4013CB98, the 0x4013D4A0 callee
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32: the DATA imports
#include "coop_sigils_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "boss_chara_work_struct.h"
#include "../../manager/sprite/tex_list_def_struct.h"

namespace gamecore {

int bossStatGetActiveBoss();  // boss/boss_state.h

// Exact port of playActiveBossWeakPointSe (RETAIL GAMECORE 0x4013BE78), unnamed FUN_4013be78
// Name invented: not in the binary
// UPGRADED: mods -- playActiveBossWeakPointSe is hookable
// Plays the active boss's SE_WEAKPOINT animation at the object's position; any other boss plays nothing.
inline void playActiveBossWeakPointSe(uint32_t obj) {
    AOM_MOD_HOOK(playActiveBossWeakPointSe, obj);
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    static const char* const kBosses[16][2] = {
        {"BossStatus_MINOTOUR", "ScriptAnimationObjDef_SE_WEAKPOINT_MINO_A"},
        {"BossStatus_MAMMOTH", "ScriptAnimationObjDef_SE_WEAKPOINT_MAMMOTH"},
        {"BossStatus_KNIGHT", "ScriptAnimationObjDef_SE_WEAKPOINT_KNIGHT"},
        {"BossStatus_BIRD", "ScriptAnimationObjDef_SE_WEAKPOINT_BIRD"},
        {"BossStatus_KIRIN", "ScriptAnimationObjDef_SE_WEAKPOINT_KIRIN"},
        {"BossStatus_MINOTOUR_B", "ScriptAnimationObjDef_SE_WEAKPOINT_MINO_B"},
        {"BossStatus_EEL", "ScriptAnimationObjDef_SE_WEAKPOINT_EEL"},
        {"BossStatus_YAMORI_B", "ScriptAnimationObjDef_SE_WEAKPOINT_YAMORI_B"},
        {"BossStatus_TORTOISE", "ScriptAnimationObjDef_SE_WEAKPOINT_TORTOISE"},
        {"BossStatus_NARGA", "ScriptAnimationObjDef_SE_WEAKPOINT_NARGA"},
        {"BossStatus_LEO", "ScriptAnimationObjDef_SE_WEAKPOINT_LEO"},
        {"BossStatus_POSEIDON", "ScriptAnimationObjDef_SE_WEAKPOINT_POSEIDON"},
        {"BossStatus_SNAKE_C", "ScriptAnimationObjDef_SE_WEAKPOINT_SNAKE"},
        {"BossStatus_CERBERUS", "ScriptAnimationObjDef_SE_WEAKPOINT_CERBERUS"},
        {"BossStatus_MINOTOUR_C", "ScriptAnimationObjDef_SE_WEAKPOINT_MINO_C"},
        {"BossStatus_EVIS", "ScriptAnimationObjDef_SE_WEAKPOINT_EVIS"},
    };
    const uint32_t active = static_cast<uint32_t>(bossStatGetActiveBoss());
    ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
    for (const auto& boss : kBosses) {
        if (rd32(resolveImport(boss[0])) == active) {
            _SCRPlayLWS(rd32(resolveImport(boss[1])), layout->posPtr.addr,
                        cell::kernel::IdentityQuaternion,  // IdentityQuaternion
                        obj);
            return;
        }
    }
}

// Exact port of taskEelBloodOutAboveWater (RETAIL GAMECORE 0x4013ED38), unnamed FUN_4013ed38
// Name invented: not in the binary
// UPGRADED: mods -- taskEelBloodOutAboveWater is hookable
// Runs the OUT half of an EEL blood effect while its IN object is above the water surface.
inline void taskEelBloodOutAboveWater(uint32_t outDef) {
    AOM_MOD_HOOK(taskEelBloodOutAboveWater, outDef);
    const uint32_t self = static_cast<uint32_t>(::kernel::isysGetThisSubThread());
    scrRun();
    uint64_t lws = 0;
    // sp+0x00 node state, sp+0x40 water surface result: the 160-byte frame, in the low-4GB arena.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x80, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_frame);
    for (;;) {
        const uint32_t parent =
            static_cast<uint32_t>(reinterpret_cast<const ::manager::ScriptClassHeader*>(
                                      ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(self)))
                                      ->parentObj);
        ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(parent));
        const uint8_t* const pos = ::kernel::ps2mem::ps2ptr<const uint8_t>(layout->posPtr.addr);
        const float y = *reinterpret_cast<const float*>(pos + 4);
        if (::manager::GetWaterSurfacePositionY(reinterpret_cast<float*>(sp + 0x40), pos,
                                                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
                                                    &gcGlobal()->worldColiGroup)),  // gcGlobalVar+0x230
                                                y + 100.0f, y) != 0) {
            if (lws != 0) {
                ::kernel::isysRequestDeleteObj(static_cast<int32_t>(static_cast<uint32_t>(lws)));
                lws = 0;
            }
        } else if (lws == 0) {
            ::manager::SetGeometryPointerNodePosState(
                reinterpret_cast<::manager::GeometryPointer*>(sp), static_cast<int32_t>(parent), 0,
                ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::kernel::IdentityQuaternion)),
                ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::kernel::ZeroPoint)));
            lws = _SCRSetupLWS(outDef, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sp)),
                               cell::kernel::ZeroPoint,           // ZeroPoint
                               cell::kernel::IdentityQuaternion,  // IdentityQuaternion
                               self);
            if (lws != 0) {
                _SCRStartLWS(lws, -1, 5, 0);
            }
        }
        scrRun();
    }
}

// Exact port of bootEelBloodOut (RETAIL GAMECORE 0x4013ECA0), unnamed FUN_4013eca0
// Name invented: not in the binary
// UPGRADED: mods -- bootEelBloodOut is hookable
// Spawns taskEelBloodOutAboveWater for the IN effect object; nothing when it was not created.
inline int32_t bootEelBloodOut(uint32_t inObj, uint32_t outDef) {
    AOM_MOD_HOOK(bootEelBloodOut, inObj, outDef);
    if (inObj == 0)
        return 0;
    return ::manager::createScriptObj(static_cast<int32_t>(::kernel::name_registry::handleOf(
                                          ::kernel::name_registry::fn::gamecore::taskEelBloodOutAboveWater)),
                                      static_cast<int32_t>(outDef), static_cast<int32_t>(::kernel::rootPtn), 0x1800, 0,
                                      4, static_cast<int32_t>(inObj), 0);
}

// Exact port of SCRExecBossPreProcess (RETAIL GAMECORE 0x4013D390)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40138098 -- 0x58-byte weak points, save area +0xE8; damage kind 3 skips the blood, the EEL plays IN/OUT blood pairs, critical vibration on kinds 0/5 only; a hold < 0 plays the boss's weak-point SE; death no longer waits for the life bar
// UPGRADED: coop -- in Co-op Hard the extra sigils are retagged onto the colossus's triangles and hold their weak-point glow
// UPGRADED: coop -- a strike is worked out as its striker's, whoever the colossus is after
// UPGRADED: mods -- SCRExecBossPreProcess is hookable
inline void SCRExecBossPreProcess(uint32_t bossId) {
    AOM_MOD_HOOK(SCRExecBossPreProcess, bossId);
    BossWork* const bw = ::kernel::ps2mem::ps2ptr<BossWork>(static_cast<std::uint32_t>(bossId));  // s5
    alignas(16) float objRoot[4] = {};
    alignas(16) float firstObjRoot[4] = {};
    alignas(16) float sp20[4] = {};
    alignas(16) float geoPos[4] = {};
    alignas(16) uint8_t surfaceAttr[0x10] = {};
    alignas(16) uint8_t partAttr[0x10] = {};
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    const auto partAt = [bw](int32_t i) { return bw->partDefs.addr + static_cast<uint32_t>(i) * 88u; };
    const auto saveAt = [bw](int32_t i) { return &::kernel::ps2mem::ps2ptr<BossSaveArea>(bw->saveArea)->parts[i]; };
    const auto resolveIndexed = [](uint32_t cell) -> uint32_t {
        const uint32_t packed = *::kernel::ps2mem::ps2ptr<uint32_t>(cell);
        const uint32_t ofs = packed & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t owner = ofs == 0 ? 0u : *::kernel::ps2mem::ps2ptr<uint32_t>(cell - ofs);
        if (owner == 0 || owner == static_cast<uint32_t>(DldSysUndefSymbol))
            return 0;
        return ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(owner)->dataAdrs +
               ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                   ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(owner)->type->recordSize;
    };
    // The four CLUT links at part+0x44..+0x50 resolve to their array base (+0x10), whose +0xC is the texture.
    const auto clutTex = [](uint32_t cell) -> uint32_t {
        const uint32_t ofs = *::kernel::ps2mem::ps2ptr<uint32_t>(cell) & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t owner = ofs == 0 ? 0u : *::kernel::ps2mem::ps2ptr<uint32_t>(cell - ofs);
        if (owner == 0 || owner == static_cast<uint32_t>(DldSysUndefSymbol))
            return 0;
        return ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(owner)->dataAdrs;
    };

    const uint32_t obj = static_cast<uint32_t>(::kernel::isysGetThisSubThread());  // s4
    const int32_t firstObj = static_cast<int32_t>(static_cast<uint32_t>(
        SCRGetFirstObj(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));

    int32_t motParam = 0;
    ::manager::AnimationClass* animClass = ::kernel::ps2mem::ps2ptr<::manager::AnimationClass>(
        reinterpret_cast<uintptr_t>(::manager::GetAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj))));
    if (animClass->curAnimation.addr != 0) {
        animClass = ::kernel::ps2mem::ps2ptr<::manager::AnimationClass>(
            reinterpret_cast<uintptr_t>(::manager::GetAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj))));
        motParam = static_cast<int32_t>(animClass->curAnimation.addr) + 188;
    }

    char* const motWork = ::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(cell::gamecore::bossMotSpdCtrl));
    MotSpdCtrl_SetParam(motWork, motParam);
    MotSpdCtrl_Update(motWork, reinterpret_cast<char*>(static_cast<uintptr_t>(obj)), gcGlobal()->gameDelta);

    // Clear every save row's hit amount; the table base is re-read every iteration.
    for (int32_t n = bw->partCount, k = 0; n > 0; --n, ++k) {
        saveAt(k)->hitDamage = 0.0f;
    }

    {
        const ::manager::AnimationClass& anim =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj))->animation;
        bw->curMotion = static_cast<int32_t>(anim.curAnimation.addr);
        bw->motionFrame = anim.animationFrame;
        bw->pastMotionFrame = anim.pastAnimationFrame;
    }
    if (firstObj == 0)
        return;

    SCRGetRoot(objRoot, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)));
    SCRGetRoot(firstObjRoot, ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(firstObj)));
    // The callee reads only a1; a0 = sp+32 and a2 = sp+16 are dead EABI slots.
    ::gamecore::playLwsFromWorkRecords(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(sp20)),
                                       static_cast<std::int32_t>(bossId),
                                       static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(firstObjRoot)));

    bw->elapsedTime += gcGlobal()->gameDelta;

    if (gcGlobal()->pauseGame == 0) {
        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
        const int32_t pool = reinterpret_cast<int32_t&>(bw->bloodPool);
        const int32_t dispBlock = static_cast<int32_t>(lc->dispBlock.addr);
        const int32_t model = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(dispBlock))->model.addr);
        effect_blood_frame(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(pool)),
                           *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(
                               static_cast<uintptr_t>(static_cast<uint32_t>(model)) + 0x1C)));
    }

    // The damage reaction; every `break` lands on the life-bar update.
    float partDamage = 0.0f;  // f21
    do {
        ::manager::DamageClass* dmg = ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
        if (static_cast<int32_t>(dmg->damageType) != ::manager::kDamageTypeLetter)
            break;
        const ::kernel::platform::coop::Scope striker(::kernel::platform::coop::colossusStriker(obj));
        dmg = ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
        ::manager::GetGeometryPointerSurfaceAttribute(reinterpret_cast<uint64_t*>(surfaceAttr),
                                                      &dmg->hitGeometryPointer);
        if ((*reinterpret_cast<int64_t*>(surfaceAttr) & ::manager::kCollisionAttrDamage) == 0)
            break;

        dmg = ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
        ::manager::GetGeometryPointerSurfaceAttribute(reinterpret_cast<uint64_t*>(partAttr), &dmg->hitGeometryPointer);
        const int32_t partCount = bw->partCount;
        dmg = ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj));
        const int32_t wantAttr =
            static_cast<int32_t>(*reinterpret_cast<int64_t*>(partAttr)) & ::manager::kCollisionAttrPartsMask;
        const int32_t dmgKind = dmg->weaponType;

        int32_t partIdx = -1;
        for (int32_t i = 0; i < partCount; ++i) {
            BossPartSaveRow* const save = saveAt(i);
            save->hitDamage = 0.0f;
            const uint32_t part = partAt(i);
            if (wantAttr == *::kernel::ps2mem::ps2ptr<int32_t>(part)) {
                const float lifeBefore = bw->life;
                updateAttackPowerDecay(obj, static_cast<int>(bossId), part, &save->damage);
                if (bw->life < lifeBefore && dmgKind != ::manager::kDamageWeaponBow) {
                    MotSpdCtrl_Start(motWork, ::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(obj)));
                }
                partIdx = i;
                break;
            }
        }
        if (partIdx < 0)
            break;

        partDamage = saveAt(partIdx)->hitDamage;
        if (::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj))->weaponType !=
            ::manager::kDamageWeaponWhistleBow) {
            if (0.0f < partDamage) {
                const uint32_t part = partAt(partIdx);
                const float pointLife = ::kernel::ps2mem::ps2ptr<BossPartsDamage>(part)->maxLife;
                effectSetDamageWork(reinterpret_cast<void*>(static_cast<uintptr_t>(obj)), partDamage);
                effect_blood_set(static_cast<int32_t>(obj),
                                 reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
                                     static_cast<uint32_t>(reinterpret_cast<int32_t&>(bw->bloodPool)))),
                                 partDamage / pointLife);
                ::manager::GetGeometryPointerPosition(
                    geoPos, &::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj))->hitGeometryPointer);

                const auto play = [obj](const char* def) {
                    return _SCRPlayLWSWithTargetAttackedPoint(rd32(resolveImport(def)),
                                                              reinterpret_cast<void*>(static_cast<uintptr_t>(obj)));
                };
                const auto damageParam = [](const char* param) {
                    return ::kernel::ps2mem::ps2ptr<ScrParam>(rd32(resolveImport(param)))->value;
                };
                if (rd32(resolveImport("BossStatus_EEL")) == static_cast<uint32_t>(bossStatGetActiveBoss())) {
                    uint32_t in;
                    uint32_t out;
                    if (partDamage <= damageParam("ScrParam_bloodSDamage")) {
                        in = play("ScriptAnimationObjDef_EEL_BLOOD_S_IN");
                        out = rd32(resolveImport("ScriptAnimationObjDef_EEL_BLOOD_S_OUT"));
                    } else if (partDamage <= damageParam("ScrParam_bloodMDamage")) {
                        in = play("ScriptAnimationObjDef_EEL_BLOOD_M_IN");
                        out = rd32(resolveImport("ScriptAnimationObjDef_EEL_BLOOD_M_OUT"));
                    } else {
                        in = play("ScriptAnimationObjDef_EEL_BLOOD_IN");
                        out = rd32(resolveImport("ScriptAnimationObjDef_EEL_BLOOD_OUT"));
                    }
                    bootEelBloodOut(in, out);
                } else if (resolveIndexed(partAt(partIdx) + offsetof(BossPartsDamage, bloodLwsRef)) != 0) {
                    // The cell is resolved a second time, and that result is the LWS definition.
                    _SCRPlayLWSWithTargetAttackedPoint(
                        resolveIndexed(partAt(partIdx) + offsetof(BossPartsDamage, bloodLwsRef)),
                        reinterpret_cast<void*>(static_cast<uintptr_t>(obj)));
                } else if (::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj))->weaponType ==
                           ::manager::kDamageWeaponBow) {
                    play("ScriptAnimationObjDef_BOSS_BLOOD_BOW");
                } else if (partDamage <= damageParam("ScrParam_bloodSDamage")) {
                    play("ScriptAnimationObjDef_BOSS_BLOOD_S");
                } else if (partDamage <= damageParam("ScrParam_bloodMDamage")) {
                    play("ScriptAnimationObjDef_BOSS_BLOOD_M");
                } else {
                    play("ScriptAnimationObjDef_BOSS_BLOOD");
                }
                // a0 = the word at SeList_boss_blow_off, a1 = sp+48, a2 = 60: the callee reads none of them.
                ::manager::seDelayPlay3DTest();
            } else {
                _SCRPlayLWSWithTargetAttackedPoint(rd32(resolveImport("ScriptAnimationObjDef_BOSS_BLOOD_N")),
                                                   reinterpret_cast<void*>(static_cast<uintptr_t>(obj)));
            }
        }

        const int32_t kind = ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj))->weaponType;
        if (kind != ::manager::kDamageWeaponSword &&
            ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj))->weaponType !=
                ::manager::kDamageWeaponDive)
            break;
        if ((::kernel::ps2mem::ps2ptr<BossPartsDamage>(partAt(partIdx))->weakAttr &
             ::manager::kCollisionAttrWeakMask) != 0 &&
            0.0f < partDamage) {
            _SCRPlayLWSWithTargetAttackedPoint(rd32(resolveImport("ScriptAnimationObjDef_P_CRITICAL_CAM_VIB_TRIGGER")),
                                               reinterpret_cast<void*>(static_cast<uintptr_t>(obj)));
        }
    } while (false);

    bosslifebar_sethp(bw->life / bw->maxLife);

    // Per-part effect alpha.
    const int32_t parts = bw->partCount;  // s8
    for (int32_t j = 0; j < parts; ++j) {
        BossPartsDamage* const entry = ::kernel::ps2mem::ps2ptr<BossPartsDamage>(partAt(j));  // s1
        const int64_t flags = static_cast<int64_t>(entry->weakAttr);
        float* const hitCell = &saveAt(j)->damage;  // s0

        if ((static_cast<uint64_t>(flags) & ::manager::kCollisionAttrWeakMask) != 0) {
            // Weak point: (flags >> 54) - 1, sign-extended back to 32 bits.
            const int32_t wpIndex = static_cast<int32_t>((flags >> 54) - 1);
            const float intensity = getWeakPointEffectIntensity(wpIndex);
            const float remaining = entry->maxLife - *hitCell;
            if (0.0f < remaining) {
                entry->glowAlpha = intensity;
            } else {
                float hold = entry->glowHoldTime;  // f4
                if (hold < 0.0f) {
                    entry->glowHoldTime = 0.0f;
                    playActiveBossWeakPointSe(obj);
                    hold = entry->glowHoldTime;
                }
                const float delta = gcGlobal()->gameDelta;
                if (hold < 1.0f) {
                    const float cur = entry->glowAlpha;
                    const float next = cur + ((2.0f - cur) / (1.0f - hold)) * delta;
                    // The store of `next` is the plain bc1t's delay slot: it runs on both arms.
                    entry->glowAlpha = next;
                    entry->glowAlpha = (2.0f <= next) ? 2.0f : next;
                } else if (hold < 2.0f) {
                    entry->glowAlpha = 2.0f;
                } else if (hold < 3.0f) {
                    const float cur = entry->glowAlpha;
                    const float next = cur + ((0.0f - cur) / (3.0f - hold)) * delta;
                    entry->glowAlpha = next;
                    entry->glowAlpha = (next <= 0.0f) ? 0.0f : next;
                } else {
                    entry->glowAlpha = 0.0f;
                }
                entry->glowHoldTime = hold + gcGlobal()->gameDelta;
            }

            for (int32_t k = 0; k < 4; ++k) {
                const uint32_t tex = clutTex(partAt(j) + 68u + static_cast<uint32_t>(k) * 4u);
                if (tex != 0) {
                    ::manager::texScaleClutAlpha(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                     ::kernel::ps2mem::ps2ptr<::manager::TexListDef>(tex)->texture),
                                                 entry->glowAlpha);
                }
            }
        } else {
            // Trigger point: the attribute is one of five constants built as `ori rX,zero,0xNNNN ; dsll rX,rX,20`.
            const uint64_t u = static_cast<uint64_t>(flags);
            if (u == ::manager::kCollisionEtcTrig1 || u == ::manager::kCollisionEtcTrig2 ||
                u == ::manager::kCollisionEtcTrig3 || u == ::manager::kCollisionEtcTrig4 ||
                u == ::manager::kCollisionEtcTrig5) {
                int32_t kind;
                if (u == ::manager::kCollisionEtcTrig3)
                    kind = 2;
                else if (u == ::manager::kCollisionEtcTrig1)
                    kind = 0;
                else if (u == ::manager::kCollisionEtcTrig2)
                    kind = 1;
                else if (u == ::manager::kCollisionEtcTrig4)
                    kind = 3;
                else
                    kind = 4;
                const float intensity = getTriggerPointEffectIntensity(kind);
                for (int32_t k = 3; k >= 0; --k) {
                    const uint32_t tex = clutTex(partAt(j) + 68u + static_cast<uint32_t>(3 - k) * 4u);
                    if (tex != 0) {
                        ::manager::texScaleClutAlpha(::kernel::ps2mem::ps2ptr<uint8_t>(
                                                         ::kernel::ps2mem::ps2ptr<::manager::TexListDef>(tex)->texture),
                                                     intensity);
                    }
                }
            }
        }
    }

    coopSigilsGlow(obj, bossId);

    if (!(bw->life <= 0.0f) && bosslifebar_display() != 0)
        return;
    if (reinterpret_cast<int32_t&>(bw->deadMotionFlag) == 0) {
        checkDeadMotionLoadByScriptDataSystem(obj);
        reinterpret_cast<int32_t&>(bw->deadMotionFlag) = 1;
    }
    SCRCharaDead(reinterpret_cast<char*>(static_cast<uintptr_t>(obj)));
    end_weakpoint_effect();
}

}  // namespace gamecore
