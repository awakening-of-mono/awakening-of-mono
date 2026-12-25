#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// SH_BossStatusDEFAULT row, the RETAIL 0xEC-byte layout (preview rows were 0xB8).
struct BossStatus {
    using Ref = ::kernel::ps2mem::BackRef<void>;

    std::uint8_t pad00[0x04];
    float cloudPos[3];
    Ref cloudParent;         // guess
    std::int32_t iconSetNumber;  // boss_icon_set index + 1 (host readers only)  // guess
    std::uint32_t deadFlag;  // guess
    std::uint32_t bootFlag;  // guess
    std::uint32_t clearOnActivateFlag;  // guess
    Ref stageRef;  // a _StageData row (retail import type 91); its loadBlockFlag follows the alive state  // guess
    Ref sekibanIconGObj[2];  // the order of the sekiban / icon pair is not settled  // guess
    Ref deathMotion;    // guess
    Ref deadStageMotion;  // guess
    std::uint32_t deadStage;  // guess
    Ref deathEffectDef;  // guess
    Ref deathEffectSheet;  // the sheet ref fsEffectCreateSetScriptSheetSeg resolves  // guess
    float mapPos[3];       // x, y, z of the boss icon renderCollectionItems draws  // guess
    union {
        std::uint32_t flags;  // bit 0 jump sekiban, bit 1 R1 on, bit 2 cloud; read as a word
        struct {
            std::uint8_t flagsLowByte;  // the low byte of flags; read only through the word
            std::uint8_t area;
            std::uint8_t secondArea;  // guess
            std::uint8_t pad53;
        };
    };
    float restartPoint[4];       // x, y, z, yaw  // guess
    float horseRestartPoint[4];  // x, y, z, yaw  // guess
    float hokoraPlayerPoint[4];  // x, y, z, yaw where st_jumphokoraflow places the player  // guess
    float hokoraHorsePoint[4];   // x, y, z, yaw where st_jumphokoraflow places the horse  // guess
    std::uint32_t hokoraStage;  // guess
    Ref hokoraMusic;            // guess
    Ref hokoraStageBgm;         // guess
    std::int16_t hokoraProgressLimit;   // the second stage loads while jumphokoraFlag+4 is below it  // guess
    std::int16_t hokoraSecondStage;     // guess
    Ref hokoraSecondStageBgm;           // guess
    std::uint32_t accessorySets[3];     // guess
    float playerMaxHpBonus;             // added to the player's max HP by st_boss_dead  // guess
    float playerMaxGripBonus;           // added to the player's max grip by st_boss_dead  // guess
    float fightMaxHp;                   // guess
    float fightMaxGrip;                 // guess
    float timeAttackLimit[2];           // Normal, Hard  // guess
    std::uint32_t timeAttackClearFlag;  // guess
    std::uint8_t padD0[0x04];
    Ref restartBgm;                // the sequence bgmStandby readies after a restart  // guess
    std::uint32_t restartBgmFlag;  // set before restartBgmLink is readied; 0 = no restart BGM  // guess
    float playerNearDist;          // player-to-boss XZ distance for ScriptCtrlDef_SCRPlayerBossNear  // guess
    Ref battleAreas[2];            // guess
    std::uint32_t gameObjRef;      // written by processEntityFlagsFromModule  // guess
};
static_assert(offsetof(BossStatus, cloudPos) == 0x04);
static_assert(offsetof(BossStatus, cloudParent) == 0x10);
static_assert(offsetof(BossStatus, iconSetNumber) == 0x14);
static_assert(offsetof(BossStatus, deadFlag) == 0x18);
static_assert(offsetof(BossStatus, bootFlag) == 0x1C);
static_assert(offsetof(BossStatus, clearOnActivateFlag) == 0x20);
static_assert(offsetof(BossStatus, stageRef) == 0x24);
static_assert(offsetof(BossStatus, sekibanIconGObj) == 0x28);
static_assert(offsetof(BossStatus, deathMotion) == 0x30);
static_assert(offsetof(BossStatus, deadStageMotion) == 0x34);
static_assert(offsetof(BossStatus, deadStage) == 0x38);
static_assert(offsetof(BossStatus, deathEffectDef) == 0x3C);
static_assert(offsetof(BossStatus, deathEffectSheet) == 0x40);
static_assert(offsetof(BossStatus, mapPos) == 0x44);
static_assert(offsetof(BossStatus, flags) == 0x50);
static_assert(offsetof(BossStatus, flagsLowByte) == 0x50);
static_assert(offsetof(BossStatus, area) == 0x51);
static_assert(offsetof(BossStatus, secondArea) == 0x52);
static_assert(offsetof(BossStatus, restartPoint) == 0x54);
static_assert(offsetof(BossStatus, horseRestartPoint) == 0x64);
static_assert(offsetof(BossStatus, hokoraPlayerPoint) == 0x74);
static_assert(offsetof(BossStatus, hokoraHorsePoint) == 0x84);
static_assert(offsetof(BossStatus, hokoraStage) == 0x94);
static_assert(offsetof(BossStatus, hokoraMusic) == 0x98);
static_assert(offsetof(BossStatus, hokoraStageBgm) == 0x9C);
static_assert(offsetof(BossStatus, hokoraProgressLimit) == 0xA0);
static_assert(offsetof(BossStatus, hokoraSecondStage) == 0xA2);
static_assert(offsetof(BossStatus, hokoraSecondStageBgm) == 0xA4);
static_assert(offsetof(BossStatus, accessorySets) == 0xA8);
static_assert(offsetof(BossStatus, playerMaxHpBonus) == 0xB4);
static_assert(offsetof(BossStatus, playerMaxGripBonus) == 0xB8);
static_assert(offsetof(BossStatus, fightMaxHp) == 0xBC);
static_assert(offsetof(BossStatus, fightMaxGrip) == 0xC0);
static_assert(offsetof(BossStatus, timeAttackLimit) == 0xC4);
static_assert(offsetof(BossStatus, timeAttackClearFlag) == 0xCC);
static_assert(offsetof(BossStatus, restartBgm) == 0xD4);
static_assert(offsetof(BossStatus, restartBgmFlag) == 0xD8);
static_assert(offsetof(BossStatus, playerNearDist) == 0xDC);
static_assert(offsetof(BossStatus, battleAreas) == 0xE0);
static_assert(offsetof(BossStatus, gameObjRef) == 0xE8);
static_assert(sizeof(BossStatus) == 0xEC);

}  // namespace gamecore
