#pragma once

#include "../gamestat/game_flags.h"
#include "../ios/isys_accessors.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../boss/coop_colossus_target_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../boss/boss_chara_work_struct.h"

namespace gamecore {

inline void resetAttackPower();
inline void aom_statsStrike(int kind, float hit, float after, float pointLife, bool sigil,
                            float bossLife);  // ui/stats_triggers_backend.h
// Exact port of updateAttackPowerDecay (RETAIL GAMECORE 0x4013D110)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40137ED8 -- 0x58-byte weak points; kinds 1/2/4 cap the hit at the life floor, kinds 0/5 reset the attack power and a pending kill (+0x48) takes the whole point
// UPGRADED: coop -- in Co-op Hard each strike is divided by coop_colossus_hp
// UPGRADED: stats -- counts the player's strike, its damage settled
// UPGRADED: mods -- updateAttackPowerDecay is hookable
inline float updateAttackPowerDecay(uint64_t damageObj, int bossWorkAddr, uint64_t partAddr, float* savedDamage) {
    AOM_MOD_HOOK(updateAttackPowerDecay, damageObj, bossWorkAddr, partAddr, savedDamage);
    if (AOM_DBG_ON(DiagBoss))
        AOM_DBG_LOG(
            "[boss-trace] un_updateAttackPowerDecay bossWork=0x%08x life=%.2f", static_cast<unsigned>(bossWorkAddr),
            ::kernel::ps2mem::ps2ptr<const ::gamecore::BossWork>(static_cast<std::uint32_t>(bossWorkAddr))->life);
    using ::kernel::ps2mem::ps2ptr;

    const uint32_t work = static_cast<uint32_t>(bossWorkAddr);
    const uint32_t part = static_cast<uint32_t>(partAddr);
    ::manager::DamageClass* const dmg = ::manager::GetDamageClass(ps2ptr<uint8_t>(static_cast<uint32_t>(damageObj)));
    float life = ps2ptr<::gamecore::BossWork>(work)->life;
    const int32_t kind = dmg->weaponType;

    if (0.0f < life) {
        const float room = ps2ptr<::gamecore::BossPartsDamage>(part)->maxLife - savedDamage[0];
        const float maxLife = ps2ptr<::gamecore::BossWork>(work)->maxLife;
        float out[4];
        const float scale = calcDamageClassWeightOutput(static_cast<std::int32_t>(damageObj),
                                                        static_cast<std::int32_t>(partAddr), kind, out);
        const float pointLife = ps2ptr<::gamecore::BossPartsDamage>(part)->maxLife;
        const float ratio = life / maxLife;
        const float floor = pointLife * (1.0f - out[0]);
        float hit = coopColossusHit(pointLife * scale, true);
        if (floor < room) {
            if ((ps2ptr<::gamecore::BossPartsDamage>(part)->weakAttr & ::manager::kCollisionAttrWeakMask) != 0 ||
                0.39999998f < ratio) {
                const float over = room - floor;
                if (!(hit < over)) {
                    hit = over;
                }
            } else {
                hit = 0.0f;
            }
        } else {
            hit = 0.0f;
        }

        if (kind == 2 || kind == 4 || kind == 1) {
            const float keep = 1.0f - out[0];
            if (ratio <= keep) {
                hit = 0.0f;
            } else if ((life - hit) / maxLife <= keep) {
                hit = life - maxLife * keep;
            }
        }
        if (kind == 5 || kind == 0) {
            resetAttackPower();
        }
        savedDamage[1] = hit;
        const float taken = savedDamage[0] + hit;
        savedDamage[0] = taken;

        if (static_cast<int32_t>(ps2ptr<::gamecore::BossWork>(work)->absoluteDeath) != 0 && (kind == 5 || kind == 0)) {
            const float rest = ps2ptr<::gamecore::BossPartsDamage>(part)->maxLife - taken;
            if (0.0f < rest) {
                savedDamage[1] = hit + rest;
                savedDamage[0] = ps2ptr<::gamecore::BossPartsDamage>(part)->maxLife;
            }
        }

        aom_statsStrike(kind, savedDamage[1], savedDamage[0], pointLife,
                        (ps2ptr<::gamecore::BossPartsDamage>(part)->weakAttr & ::manager::kCollisionAttrWeakMask) != 0,
                        maxLife);

        float sum = 0.0f;
        const int32_t count = ps2ptr<::gamecore::BossWork>(work)->partCount;
        if (count > 0) {
            const ::gamecore::BossPartSaveRow* row =
                ps2ptr<::gamecore::BossSaveArea>(ps2ptr<::gamecore::BossWork>(work)->saveArea)->parts;
            for (int32_t i = count; i != 0; --i) {
                sum += row->damage;
                ++row;
            }
        }
        life = ps2ptr<::gamecore::BossWork>(work)->maxLife - sum;
    }

    ps2ptr<::gamecore::BossWork>(work)->life = life;
    if (life <= 0.0f) {
        ps2ptr<::gamecore::BossWork>(work)->life = 0.0f;
        ::manager::LayoutClass* const layout =
            ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(damageObj)));
        layout->cameraCondMode = 1;
        const uint32_t deadBossImp = ::kernel::xff_import::resolveImport("ScrIntrDef_DEAD_BOSS");
        *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cell::gamecore::playerEnableDeath)) =
            0;  // playerEnableDeath
        ::manager::scriptIntrSignal(deadBossImp != 0 ? ::kernel::xff_import::rd32(deadBossImp) : 0u);
    }
    return ps2ptr<::gamecore::BossWork>(work)->life;
}

inline void playerlifebar_effect(int32_t param);
// Exact port of addPlayerMaxHp (RETAIL GAMECORE 0x4011EA10):
// UPGRADED: mods -- addPlayerMaxHp is hookable
inline void addPlayerMaxHp(float delta) {
    AOM_MOD_HOOK(addPlayerMaxHp, delta);
    float current = _gameFWorkChk(0x0b);
    int32_t prevInt = static_cast<int32_t>(current);
    current = _gameFWorkChk(0x0b);
    float newVal = current + delta;
    if (570.0f < newVal) {
        newVal = 570.0f;
    }
    _gameFWorkSet(0x0b, newVal);
    current = _gameFWorkChk(0x0b);
    if (static_cast<float>(prevInt) < current) {
        playerlifebar_effect(1);
    }
}

}  // namespace gamecore

#include <cstdint>
#include "player_common.h"
#include "../stage/seamless_stage.h"

#include "player_common.h"
// === end transitional wrapper ===
