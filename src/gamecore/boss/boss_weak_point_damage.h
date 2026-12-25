#pragma once
#include "boss_common_decls.h"

namespace gamecore {

// Exact port of getBossWeakLifeRatio (RETAIL GAMECORE 0x4013E2A8):
// UPGRADED: mods -- getBossWeakLifeRatio is hookable
inline float getBossWeakLifeRatio(int32_t bossObj, uint64_t weakObjId) {
    AOM_MOD_HOOK(getBossWeakLifeRatio, bossObj, weakObjId);
    // First search: find weak point entry for max HP
    ScrCharaWorkHeader* bossWork1 = static_cast<ScrCharaWorkHeader*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(bossObj))));
    // 4013e2cc `lw v0,0(v0)` -- PS2 4-byte pointer field; both this and the +0x10 read
    // below were 8-byte T** reads, each absorbing the next 4 bytes as pointer high words.
    BossWork* bossBase1 = ::kernel::ps2mem::ps2ptr<BossWork>(bossWork1->charaDef.addr);

    int32_t weakCount1 = bossBase1->partCount;
    BossPartsDamage* maxHPEntry = nullptr;

    if (weakCount1 > 0) {
        BossPartsDamage* weakArray1 =
            ::kernel::ps2mem::ps2ptr<BossPartsDamage>(bossBase1->partDefs.addr);  // 4013e2dc lw

        for (int32_t i = 0; i < weakCount1; ++i) {
            BossPartsDamage* entry = weakArray1 + i;
            uint64_t entryObjId = entry->weakAttr;

            if (entryObjId == weakObjId) {
                maxHPEntry = entry;
                break;
            }
        }
    }

    // Second search: find damage entry for current damage
    ScrCharaWorkHeader* bossWork2 = static_cast<ScrCharaWorkHeader*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(bossObj))));
    BossWork* bossBase2 = ::kernel::ps2mem::ps2ptr<BossWork>(bossWork2->charaDef.addr);

    int32_t weakCount2 = bossBase2->partCount;
    const BossPartSaveRow* curDamageEntry = nullptr;

    if (weakCount2 > 0) {
        BossPartsDamage* weakArray2 =
            ::kernel::ps2mem::ps2ptr<BossPartsDamage>(bossBase2->partDefs.addr);  // 4013e344 lw

        for (int32_t i = 0; i < weakCount2; ++i) {
            BossPartsDamage* entry = weakArray2 + i;
            uint64_t entryObjId = entry->weakAttr;

            if (entryObjId == weakObjId) {
                curDamageEntry = &::kernel::ps2mem::ps2ptr<BossSaveArea>(bossBase2->saveArea)->parts[i];  // 4013e358 lw
                break;
            }
        }
    }

    if (maxHPEntry == nullptr) {
        return 0.0f;
    }

    float maxHP = maxHPEntry->maxLife;
    if (maxHP == 0.0f) {
        return 0.0f;
    }

    float curDamage = curDamageEntry->damage;
    return ::vu0::ps2_div((maxHP - curDamage), maxHP);
}

// Exact port of setBossAbsoluteDeath (RETAIL GAMECORE 0x4013E758):
// UPGRADED: mods -- setBossAbsoluteDeath is hookable
inline void setBossAbsoluteDeath(int32_t bossId) {
    AOM_MOD_HOOK(setBossAbsoluteDeath, bossId);
    ScrCharaWorkHeader* bossWork = static_cast<ScrCharaWorkHeader*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(bossId))));
    BossWork* bossBase = ::kernel::ps2mem::ps2ptr<BossWork>(bossWork->charaDef.addr);
    bossBase->absoluteDeath = 1;
}

// Exact port of getBossWeakCurDamage (RETAIL GAMECORE 0x4013EA68):
// UPGRADED: mods -- getBossWeakCurDamage is hookable
inline float getBossWeakCurDamage(int32_t bossObj, uint64_t weakObjId) {
    AOM_MOD_HOOK(getBossWeakCurDamage, bossObj, weakObjId);
    ScrCharaWorkHeader* bossWork = static_cast<ScrCharaWorkHeader*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(bossObj))));
    BossWork* bossBase = ::kernel::ps2mem::ps2ptr<BossWork>(bossWork->charaDef.addr);

    int32_t weakCount = bossBase->partCount;
    if (weakCount <= 0) {
        return 0.0f;
    }

    BossPartsDamage* weakArray = ::kernel::ps2mem::ps2ptr<BossPartsDamage>(bossBase->partDefs.addr);  // 4013ea90 lw

    // Search for matching weak point object ID
    for (int32_t i = 0; i < weakCount; ++i) {
        // Each weak point entry is 0x58 bytes: the index is formed as ((i*3)*4 - i)*8 = i*88.
        BossPartsDamage* entry = weakArray + i;
        uint64_t entryObjId = entry->weakAttr;

        if (entryObjId == weakObjId) {
            return ::kernel::ps2mem::ps2ptr<BossSaveArea>(bossBase->saveArea)->parts[i].hitDamage;  // 4013eaa4 lw
        }
    }

    return 0.0f;
}

}  // namespace gamecore
