#pragma once

#include <cstdint>
#include "../../kernel/isys/sheet_header_struct.h"
#include <cstring>

#include "player_start.h"  // re::rd32 / re::resolveImport / re::importedRecordField
#include "../../manager/character/character_class_struct.h"
#include "../nico/move_angle_work_struct.h"
#include "sprite_bar_work_struct.h"

#ifndef AOM_PLAYER_POWER_RE_DECLS
#define AOM_PLAYER_POWER_RE_DECLS 1
extern "C" {
std::int32_t updatePowerWork(float heapupRate, float heapup2Rate, float jumpupRate, std::uint32_t obj);
void GAMEUTIL_set_parameter_move_angle(float p0, float p1, float p2, float p3, float p4, float p5,
                                       ::gamecore::MoveAngleWork* outStruct);  // 0x40109318
}
#endif  // AOM_PLAYER_POWER_RE_DECLS

namespace gamecore {

extern int DldSysUndefSymbol;
extern float gPlayerAttackPowerAccum;  // GAMECORE .bss+0x4A00 (link_globals.cpp)
inline void resetAttackPower();

namespace player_power_re {

namespace re = ::gamecore::player_start_re;

// Exact port of startAttackEffect (PREVIEW GAMECORE 0x401AA540)
// UPGRADED: mods -- startAttackEffect is hookable
static inline void startAttackEffect(float ratio) {
    AOM_MOD_HOOK(startAttackEffect, ratio);
    const float half = 0.5f;
    const float tscl = gcGlobal()->gameTime;                       // gcGlobalVar+0x178
    const std::uint32_t st = cell::gamecore::attackEffectRecordB;  // .bss+0x1B578, attack-effect record B
    SpriteBarWork* const bar = ::kernel::ps2mem::ps2ptr<SpriteBarWork>(st);
    bar->ratio = ratio;
    bar->active = 1;
    bar->amplitude = half;
    bar->startTime = tscl;
    bar->duration = half;
}

// Exact port of getAttackPowerRatio (PREVIEW GAMECORE 0x4011B948)
// mul.s by 0.01f (0x3C23D70A), not getNowPower's div.s by 100.0f: the two differ numerically.
// UPGRADED: mods -- getAttackPowerRatio is hookable
static inline float getAttackPowerRatio() {
    AOM_MOD_HOOK(getAttackPowerRatio);
    return gPlayerAttackPowerAccum * 0.01f;
}

}  // namespace player_power_re
}  // namespace gamecore

// Exact port of updatePowerWork (RETAIL GAMECORE 0x4011DE60)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011AA60 -- a jump-up list, one rate argument per list, no frame-count fallback; returns the jump-up hit
// UPGRADED: mods -- updatePowerWork is hookable
// Every list scan is inlined in the binary: the list's +0xC count and +0x10 array of 4-byte packed
// refs, stopping on the first one equal to the key.
extern "C" inline std::int32_t updatePowerWork(float heapupRate, float heapup2Rate, float jumpupRate,
                                               std::uint32_t obj) {
    AOM_MOD_HOOK(updatePowerWork, heapupRate, heapup2Rate, jumpupRate, obj);
    using namespace ::gamecore;
    using namespace ::gamecore::player_power_re;
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);
    const auto inList = [undef](std::uint32_t list, std::uint32_t key) -> bool {
        const std::int32_t n = static_cast<std::int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(list)->count);
        std::uint32_t e = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(list)->dataAdrs;
        for (std::int32_t i = 0; i < n; ++i, e += 4u) {
            const std::uint32_t tag = re::rd32(e);
            const std::uint32_t rec = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                                          ? re::rd32(e - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                                          : 0u;
            const std::uint32_t r =
                (rec != 0 && rec != undef)
                    ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(rec)->dataAdrs +
                          ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                              ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(rec)->type->recordSize
                    : 0u;
            if (r == key)
                return true;
        }
        return false;
    };
    const auto rate = [obj](float listRate) -> float {
        const std::uintptr_t anim2 =
            reinterpret_cast<std::uintptr_t>(::manager::GetAnimationClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj)));
        const float k = ::vu0::ps2_div(100.0f, listRate);
        const float scale = gcGlobal()->gameDelta;  // gcGlobalVar+0x180
        return (::kernel::ps2mem::ps2ptr<::manager::AnimationClass>(anim2)->motionSpeed * scale) * k;
    };
    const auto powerGate = [obj]() -> bool {
        return ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
                   reinterpret_cast<std::uintptr_t>(
                       ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(obj))))
                   ->motionShifted != 0;
    };

    const std::uintptr_t anim =
        reinterpret_cast<std::uintptr_t>(::manager::GetAnimationClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj)));
    const std::uint32_t JL = re::resolveImport("SH_JumpupMotListDEFAULT");
    const std::uint32_t HL = re::resolveImport("SH_HeapupMotListDEFAULT");
    const std::uint32_t HL2 = re::resolveImport("SH_HeapupMotList2DEFAULT");
    const std::uint32_t key0 =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimationClass>(static_cast<std::uint32_t>(anim))->curAnimation.addr;
    const std::uint32_t key1 = static_cast<std::uint32_t>(
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimationClass>(static_cast<std::uint32_t>(anim))->lastMotion);

    float powerRate = 0.0f;
    std::int32_t listKind = 0;
    bool lastInList = false, curInList = false;
    const bool curInJumpup = inList(JL, key0);
    const bool lastInJumpup = inList(JL, key1);
    if (curInJumpup) {
        curInList = curInJumpup;
        lastInList = lastInJumpup;
        listKind = 1;
        powerRate = rate(jumpupRate);
    } else if (inList(HL, key0) || inList(HL, key1)) {
        curInList = inList(HL, key0);
        lastInList = inList(HL, key1);
        listKind = 2;
        powerRate = rate(heapupRate);
    } else if (inList(HL2, key0) || inList(HL2, key1)) {
        curInList = inList(HL2, key0);
        lastInList = inList(HL2, key1);
        listKind = 3;
        powerRate = rate(heapup2Rate);
    }

    if (powerGate() && curInJumpup != lastInJumpup)
        ::gamecore::resetAttackPower();

    if (curInList) {
        gPlayerAttackPowerAccum = gPlayerAttackPowerAccum + powerRate;
    } else if (lastInList && powerGate()) {
        gPlayerAttackPowerAccum = gPlayerAttackPowerAccum + powerRate;
        if (100.0f < gPlayerAttackPowerAccum)
            gPlayerAttackPowerAccum = 100.0f;
        if (listKind == 2) {
            if (inList(re::resolveImport("SH_HeapSuccessMotListDEFAULT"), key0))
                startAttackEffect(getAttackPowerRatio());
            else
                ::gamecore::resetAttackPower();
        }
    }

    if (100.0f < gPlayerAttackPowerAccum)
        gPlayerAttackPowerAccum = 100.0f;
    return curInJumpup;
}

// Exact port of GAMEUTIL_set_parameter_move_angle (RETAIL GAMECORE 0x40109E18)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40109318 -- degrees to radians is one multiply by 0x3C8EFA35 (pi/180)
// in place of * pi / 180
// UPGRADED: mods -- GAMEUTIL_set_parameter_move_angle is hookable
extern "C" inline void GAMEUTIL_set_parameter_move_angle(float p0, float p1, float p2, float p3, float p4, float p5,
                                                         ::gamecore::MoveAngleWork* outStruct) {
    AOM_MOD_HOOK(GAMEUTIL_set_parameter_move_angle, p0, p1, p2, p3, p4, p5, outStruct);
    const float degToRad = __builtin_bit_cast(float, 0x3C8EFA35u);
    outStruct->slowDownPower = p3;  // stored raw
    outStruct->slowMaxVelocity = p5 * degToRad;
    outStruct->initVelocity = p0 * degToRad;
    outStruct->accel = p1 * degToRad;
    outStruct->slowDownAngle = p2 * degToRad;
    outStruct->maxVelocity = p4 * degToRad;
}
