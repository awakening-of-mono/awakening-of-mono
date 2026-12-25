#pragma once
#include "boss_common_decls.h"
#include "coop_colossus_target_backend.h"
#include "boss_chara_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

// Exact port of chkBossTrigTexExist (RETAIL GAMECORE 0x4013E5A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40138F10 -- weak-point records are 0x58 bytes (id +0x28, texture link +0x44)
// UPGRADED: mods -- chkBossTrigTexExist is hookable
inline bool chkBossTrigTexExist(int32_t trigPointIndex) {
    AOM_MOD_HOOK(chkBossTrigTexExist, trigPointIndex);
    // DldSysUndefSymbol's VALUE (link_globals.cpp), not its address -- see defect 4 above.
    extern int DldSysUndefSymbol;

    std::uint64_t obj = ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));  // 40138f24, a0 = boss group
    if (obj == 0) {                                                  // 40138f34
        return false;
    }

    // 40138f2c `daddiu v1,s0,27` / 40138f38 `dsll s0,v1,31` -- a 64-bit shift, not a multiply.
    const int64_t targetId = static_cast<int64_t>(trigPointIndex + 0x1b) << 31;

    int* aiWork = ::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(obj))))));  // 40138f3c
    int aiWork0 = *aiWork;                                                                    // 40138f44
    int32_t entryCount = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(aiWork0))->partCount);  // 40138f48
    if (entryCount <= 0) {                                                                           // 40138f4c blez
        return false;
    }

    int32_t entry = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(aiWork0))->partDefs.addr);  // 40138f54

    for (int32_t i = 0; i < entryCount; i++, entry += 0x58) {
        int64_t entryId = static_cast<int64_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::BossPartsDamage>(static_cast<uint32_t>(entry))->weakAttr);
        if (entryId != targetId) {  // 40138f6c bnel
            continue;
        }

        // `addiu v1,v1,68`: v1 becomes the ADDRESS of the packed ref, and
        // the back-reference below is relative to that address, not to the entry base.
        int32_t fieldAddr = entry + static_cast<int32_t>(offsetof(::gamecore::BossPartsDamage, clutRefs));
        uint32_t packed = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(fieldAddr));  // 40138f78
        uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;                          // 40138f7c (a2)

        int32_t dataPtr = 0;  // 40138f90
        if (offset != 0) {    // 40138f80 beq
            dataPtr = *::kernel::ps2mem::ps2ptr<int32_t>(
                static_cast<uint32_t>(fieldAddr - static_cast<int32_t>(offset)));  // 40138f84/8c
        }

        int32_t result = 0;                                  // 40138f98
        if (dataPtr != 0 && dataPtr != DldSysUndefSymbol) {  // 40138f94 / 40138fa0
            result = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(dataPtr))->dataAdrs);  // 40138fa8
        }
        return result != 0;  // 40138fb0 sltu
    }

    return false;  // 40138fc4
}

// Exact port of SCRGetBossWork (RETAIL GAMECORE 0x4013E708)
// UPGRADED: mods -- SCRGetBossWork is hookable
inline intptr_t SCRGetBossWork(const char* obj) {
    AOM_MOD_HOOK(SCRGetBossWork, obj);
    return static_cast<intptr_t>(*reinterpret_cast<const uint32_t*>(GetSCRCharaAIWorkPtr(const_cast<char*>(obj))));
}

// Exact port of SCRGetBossPartsDamageNum (PREVIEW GAMECORE 0x401390C0):
// UPGRADED: mods -- SCRGetBossPartsDamageNum is hookable
inline uint32_t SCRGetBossPartsDamageNum() {
    AOM_MOD_HOOK(SCRGetBossPartsDamageNum);
    int* aiWorkWords = reinterpret_cast<int*>(GetSCRCharaAIWorkPtr(0));
    return static_cast<uint32_t>(
        ::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(*aiWorkWords))->partCount);
}

// Exact port of SCRGetBossPartsDamageFromIndex (RETAIL GAMECORE 0x4013E780)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401390E8 -- weak-point records are 0x58 bytes
// UPGRADED: mods -- SCRGetBossPartsDamageFromIndex is hookable
inline void* SCRGetBossPartsDamageFromIndex(void* bossObj, int partIndex) {
    AOM_MOD_HOOK(SCRGetBossPartsDamageFromIndex, bossObj, partIndex);
    int* aiWorkWords = reinterpret_cast<int*>(GetSCRCharaAIWorkPtr(bossObj));
    int aiWork0 = *aiWorkWords;
    int tableBase =
        static_cast<int>(::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(aiWork0))->partDefs.addr);
    return reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(tableBase + partIndex * 0x58)));
}

// Exact port of SCRGetBossPartsDamageFromColAttr (RETAIL GAMECORE 0x4013E7C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40139130 -- weak-point records are 0x58 bytes
// UPGRADED: mods -- SCRGetBossPartsDamageFromColAttr is hookable
inline void* SCRGetBossPartsDamageFromColAttr(uint32_t colAttr, void* bossObj) {
    AOM_MOD_HOOK(SCRGetBossPartsDamageFromColAttr, colAttr, bossObj);
    int* aiWorkWords = reinterpret_cast<int*>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(
        static_cast<std::uint32_t>(static_cast<int32_t>(reinterpret_cast<uintptr_t>(bossObj))))));
    int aiWork0 = *aiWorkWords;
    int numParts =
        static_cast<int>(::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(aiWork0))->partCount);
    void* part = nullptr;
    if (numParts > 0) {
        uint32_t* partTable = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(  // 0x40139160 lw a1,16(v0)
            static_cast<uint32_t>(
                ::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(aiWork0))->partDefs.addr)));
        part = partTable;
        if ((colAttr & ::manager::kCollisionAttrPartsMask) != *partTable) {
            for (int partIdx = 1; partIdx < numParts; partIdx++) {
                part = partTable + partIdx * 0x16;
                if ((colAttr & ::manager::kCollisionAttrPartsMask) == *reinterpret_cast<uint32_t*>(part)) {
                    return part;
                }
            }
            part = nullptr;
        }
    }
    return part;
}

// Exact port of SCRGetBackStageBossPartsDamageFromColAttr (RETAIL GAMECORE 0x4013E858)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401391C0 -- weak-point records are 0x58 bytes; the save area is at +0xE8
// UPGRADED: mods -- SCRGetBackStageBossPartsDamageFromColAttr is hookable
inline void* SCRGetBackStageBossPartsDamageFromColAttr(uint32_t colAttr, void* bossObj) {
    AOM_MOD_HOOK(SCRGetBackStageBossPartsDamageFromColAttr, colAttr, bossObj);
    int* aiWorkWords = reinterpret_cast<int*>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(
        static_cast<std::uint32_t>(static_cast<int32_t>(reinterpret_cast<uintptr_t>(bossObj))))));
    int bossWork = *aiWorkWords;
    void* partSave = nullptr;
    if (static_cast<int>(::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(bossWork))->partCount) >
        0) {
        if ((colAttr & ::manager::kCollisionAttrPartsMask) ==
            *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(static_cast<int>(
                ::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(bossWork))->partDefs.addr)))) {
            partSave = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(
                static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(bossWork))->saveArea) +
                static_cast<int>(offsetof(BossSaveArea, parts)))));
        } else {
            for (int partIdx = 1;
                 partIdx <
                 static_cast<int>(
                     ::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(bossWork))->partCount);
                 partIdx++) {
                uint32_t* partBase = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(static_cast<int>(
                    ::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(bossWork))->partDefs.addr)));
                if ((colAttr & ::manager::kCollisionAttrPartsMask) == partBase[partIdx * 0x16]) {
                    partSave = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(
                        static_cast<int>(
                            ::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(bossWork))->saveArea) +
                        partIdx * static_cast<int>(sizeof(BossPartSaveRow)) +
                        static_cast<int>(offsetof(BossSaveArea, parts)))));
                    break;
                }
            }
        }
    }
    return partSave;
}

// Exact port of SCRGetBossWeakPointIndexFromColAttr (RETAIL GAMECORE 0x4013E8F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40139258 -- weak-point records are 0x58 bytes (id +0x28)
// UPGRADED: mods -- SCRGetBossWeakPointIndexFromColAttr is hookable
inline int SCRGetBossWeakPointIndexFromColAttr(int64_t weakAttr, void* bossObj) {
    AOM_MOD_HOOK(SCRGetBossWeakPointIndexFromColAttr, weakAttr, bossObj);
    int* aiWorkWords = reinterpret_cast<int*>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(
        static_cast<std::uint32_t>(static_cast<int32_t>(reinterpret_cast<uintptr_t>(bossObj))))));
    int aiWork0 = *aiWorkWords;
    int numParts =
        static_cast<int>(::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(aiWork0))->partCount);
    int weakIdx = -1;
    if (numParts > 0) {
        int partTable = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(aiWork0))->partDefs.addr);
        if (weakAttr ==
            static_cast<int64_t>(
                ::kernel::ps2mem::ps2ptr<::gamecore::BossPartsDamage>(static_cast<uint32_t>(partTable))->weakAttr)) {
            weakIdx = 0;
        } else {
            for (int partIdx = 1; partIdx < numParts; partIdx++) {
                if (weakAttr == static_cast<int64_t>(::kernel::ps2mem::ps2ptr<::gamecore::BossPartsDamage>(
                                                         static_cast<uint32_t>(partIdx * 0x58 + partTable))
                                                         ->weakAttr)) {
                    weakIdx = partIdx;
                    break;
                }
            }
        }
    }
    return weakIdx;
}

// Exact port of SCRGetBossWeakPointAngleFromIndex (RETAIL GAMECORE 0x4013E980)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401392E8 -- weak-point records are 0x58 bytes (angle +0x30)
// UPGRADED: mods -- SCRGetBossWeakPointAngleFromIndex is hookable
inline float SCRGetBossWeakPointAngleFromIndex(void* bossObj, int weakPointIndex) {
    AOM_MOD_HOOK(SCRGetBossWeakPointAngleFromIndex, bossObj, weakPointIndex);
    int* aiWorkWords = reinterpret_cast<int*>(GetSCRCharaAIWorkPtr(bossObj));
    int aiWork0 = *aiWorkWords;
    int tableBase =
        static_cast<int>(::kernel::ps2mem::ps2ptr<::gamecore::BossWork>(static_cast<uint32_t>(aiWork0))->partDefs.addr);
    return ::kernel::ps2mem::ps2ptr<::gamecore::BossPartsDamage>(
               static_cast<uint32_t>(weakPointIndex * 0x58 + tableBase))
        ->angle;
}

// Exact port of getBossPartsCurDamage (RETAIL GAMECORE 0x4013E9C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40139330 -- weak-point records are 0x58 bytes; the save area is at +0xE8
// UPGRADED: mods -- getBossPartsCurDamage is hookable
inline float getBossPartsCurDamage(uint64_t obj, uint32_t colAttr) {
    AOM_MOD_HOOK(getBossPartsCurDamage, obj, colAttr);
    const uint32_t* aiWork = reinterpret_cast<const uint32_t*>(GetSCRCharaAIWorkPtr(  // 4013e9d4, a0 = obj
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj)))));

    int32_t* bossDef =
        ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(aiWork[0]));  // 4013e9dc lw a3,0(v0)
    const uint32_t attr = colAttr & ::manager::kCollisionAttrPartsMask;            // 40139348
    int32_t partsCount = bossDef[0x54 / 4];                                        // 40139350
    const uint8_t* partsArray =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(bossDef[0x10 / 4]));  // 4013935c
    int32_t damageBase = bossDef[0xe8 / 4];                                                 // 40139370 / 401393a4

    const BossPartSaveRow* damagePtr = nullptr;  // t0, 40139358

    if (partsCount > 0) {  // 40139354 blez
        // First part (offset 0), tested before the loop.
        if (attr == *reinterpret_cast<const uint32_t*>(partsArray)) {  // 40139360/64
            damagePtr =
                &::kernel::ps2mem::ps2ptr<BossSaveArea>(static_cast<uint32_t>(damageBase))->parts[0];  // 401393b0
        } else {
            for (int32_t i = 1; i < partsCount; i++) {                                    // 40139378/7c/80
                if (attr == *reinterpret_cast<const uint32_t*>(partsArray + i * 0x58)) {  // 40139384..98/9c
                    damagePtr = &::kernel::ps2mem::ps2ptr<BossSaveArea>(static_cast<uint32_t>(damageBase))
                                     ->parts[i];  // 401393a4..b0
                    break;
                }
            }
        }
    }

    if (damagePtr == nullptr)
        return 0.0f;              // 401393b4/b8
    return damagePtr->hitDamage;  // 401393bc
}

inline float calcDamageClassWeightOutput(int32_t charaObj, int32_t weightTable, int32_t damageMode, float* outWeight);

// Exact port of IsBossDeathNextAttack (RETAIL GAMECORE 0x4013EB00)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401393D0 -- weak points only; the life-floor cap of updateAttackPowerDecay; true when the life left is <= 0x3A83126E; no +0x48 store
// UPGRADED: coop -- the predicted strike takes updateAttackPowerDecay's coop_colossus_hp divisor
// UPGRADED: mods -- IsBossDeathNextAttack is hookable
inline int32_t IsBossDeathNextAttack(int32_t obj, int32_t bossWork, int32_t attackInfo, int32_t hpVec,
                                     int32_t damageMode) {
    AOM_MOD_HOOK(IsBossDeathNextAttack, obj, bossWork, attackInfo, hpVec, damageMode);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t work = static_cast<uint32_t>(bossWork);
    const uint32_t part = static_cast<uint32_t>(attackInfo);
    const float life = ps2ptr<::gamecore::BossWork>(work)->life;
    if (life <= 0.0f)
        return 0;
    if ((ps2ptr<::gamecore::BossPartsDamage>(part)->weakAttr & ::manager::kCollisionAttrWeakMask) == 0)
        return 0;

    const float room =
        ps2ptr<::gamecore::BossPartsDamage>(part)->maxLife - *ps2ptr<const float>(static_cast<uint32_t>(hpVec));
    const float maxLife = ps2ptr<::gamecore::BossWork>(work)->maxLife;
    float out[4];
    const float scale = calcDamageClassWeightOutput(obj, attackInfo, damageMode, out);
    const float ratio = life / maxLife;
    const float pointLife = ps2ptr<::gamecore::BossPartsDamage>(part)->maxLife;
    const float floor = pointLife * (1.0f - out[0]);
    float hit = coopColossusHit(pointLife * scale, false);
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

    if (damageMode == 2 || damageMode == 4 || damageMode == 1) {
        const float keep = 1.0f - out[0];
        if (ratio <= keep) {
            hit = 0.0f;
        } else if ((life - hit) / maxLife <= keep) {
            hit = life - maxLife * keep;
        }
    }
    return (life - hit) <= 0x1.0624DCp-10f ? 1 : 0;  // 0x3A83126E
}
}  // namespace gamecore
