#pragma once
#include "boss_common_decls.h"
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "coop_sigils_backend.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "boss_param_struct.h"
#include "boss_chara_work_struct.h"
#include "../../manager/sprite/tex_list_def_struct.h"

namespace gamecore {
struct BossWork;
}
extern void calculateEntryWeights(::gamecore::BossWork* bossWork, int64_t hasEntry);

namespace gamecore {

inline void BossSprStatusBegin();  // boss_status_records.h
inline void BossSprStatusEnd();

// Exact port of SCRGetSizeOfBossWork (RETAIL GAMECORE 0x4013C390)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40137288 -- character class offsets
// UPGRADED: mods -- SCRGetSizeOfBossWork is hookable
inline int SCRGetSizeOfBossWork(void* obj) {
    AOM_MOD_HOOK(SCRGetSizeOfBossWork, obj);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    ::manager::CharacterClass* const cc = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj))));

    const uint32_t ref = static_cast<uint32_t>(cc->charaDefRef);
    uint32_t tag = *ps2ptr<uint32_t>(ref);
    uint32_t base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                        ? *ps2ptr<uint32_t>(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                        : 0u;
    const uint32_t entry =
        (base != 0 && base != undef)
            ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
            : 0u;

    // +0xC: the damage effect table
    const uint32_t ref2 = entry + 0xCu;
    tag = *ps2ptr<uint32_t>(ref2);
    base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
               ? *ps2ptr<uint32_t>(ref2 - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
               : 0u;
    const uint32_t effect =
        (base != 0 && base != undef)
            ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
            : 0u;

    // +0x8: the weakness table count
    const uint32_t ref3 = entry + 8u;
    tag = *ps2ptr<uint32_t>(ref3);
    base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
               ? *ps2ptr<uint32_t>(ref3 - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
               : 0u;
    const int weakCount = (base != 0 && base != undef)
                              ? static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count)
                              : 0;

    const int bloodWorkSize = getEffectBloodWorkSize(ps2ptr<::gamecore::BossParam>(effect)->bloodCount);
    return weakCount * 4 + bloodWorkSize + 0x156;
}

// Exact port of SCRCharaInitBossWork (RETAIL GAMECORE 0x4013C4D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401373C8 -- 0x58-byte weak-point records (fade their four CLUTs to 0 when the flag word is clear), save area at +0xE8, BossSprStatusBegin
// UPGRADED: coop -- in Co-op Hard coop_sigil_table.h's extra sigils join the part table and the base life
// UPGRADED: mods -- SCRCharaInitBossWork is hookable
inline void* SCRCharaInitBossWork(void* partition, void* charaObj) {
    AOM_MOD_HOOK(SCRCharaInitBossWork, partition, charaObj);
    std::int32_t hardMode = getGameHardMode();

    // Allocate boss work struct (0xf0 bytes, 16-byte aligned)
    int* bossWorkWords = reinterpret_cast<int*>(
        kernel::iosMallocAlign(static_cast<int32_t>(reinterpret_cast<uintptr_t>(partition)), 0xf0, 0x10));

    const uint8_t* tmpl =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::gamecore::bossWorkTemplate));
    uint8_t* dst = reinterpret_cast<uint8_t*>(bossWorkWords);

    for (const uint8_t* end = tmpl + 224; tmpl != end; tmpl += 32, dst += 32) {
        const uint64_t w0 = *reinterpret_cast<const uint64_t*>(tmpl + 0);
        const uint64_t w1 = *reinterpret_cast<const uint64_t*>(tmpl + 8);
        const uint64_t w2 = *reinterpret_cast<const uint64_t*>(tmpl + 16);
        const uint64_t w3 = *reinterpret_cast<const uint64_t*>(tmpl + 24);
        *reinterpret_cast<uint64_t*>(dst + 0) = w0;
        *reinterpret_cast<uint64_t*>(dst + 8) = w1;
        *reinterpret_cast<uint64_t*>(dst + 16) = w2;
        *reinterpret_cast<uint64_t*>(dst + 24) = w3;
    }

    *reinterpret_cast<uint64_t*>(dst + 0) = *reinterpret_cast<const uint64_t*>(tmpl + 0);
    *reinterpret_cast<uint64_t*>(dst + 8) = *reinterpret_cast<const uint64_t*>(tmpl + 8);

    // 0x4013C574/0x4013C580 HI16/LO16 against sect 11 (.bss 0x40233F80), addend 0x6B40.
    MotSpdCtrl_Init(::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(cell::gamecore::bossMotSpdCtrl)), 0);

    int saveArea = backStageGetBossSaveArea();
    bossWorkWords[0x3a] = saveArea;

    // Get parent object and check stage entry
    ::manager::LayoutClass* layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj));
    uint32_t parentID = layout->ownerObj.addr;
    bool hasEntry = backStageGobjCheckEntry(parentID, 1);

    const std::uint32_t defCell = static_cast<const std::uint32_t>(
        ::kernel::ps2mem::ps2ptr<const ::manager::CharacterClass>(
            reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(charaObj))))
            ->charaDefRef);
    std::uint32_t d = 0;
    {
        const std::uint32_t ref = defCell;  // 401374a8
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
            d = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    bossWorkWords[0] = static_cast<int>(d);  // 401374fc
    std::uint32_t e3 = 0;
    {
        const std::uint32_t ref = d + 8u;  // 40137508
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
            e3 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                 tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    bossWorkWords[3] = static_cast<int>(e3);  // 40137564
    std::uint32_t c2 = 0;
    {
        const std::uint32_t ref = d + 8u;  // 40137574
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
            c2 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count;
    }
    bossWorkWords[2] = static_cast<int>(c2);  // 401375b4
    std::uint32_t e1 = 0;
    {
        const std::uint32_t ref = d + 0xcu;  // 401375c4
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
            e1 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                 tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    bossWorkWords[1] = static_cast<int>(e1);                       // 4013761c
    const std::uint32_t hpCell = d + ((hardMode != 0) ? 4u : 0u);  // 4013762c s3*4 + a2
    std::uint32_t e4 = 0;
    {
        const std::uint32_t ref = hpCell;  // 40137630
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
            e4 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                 tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    bossWorkWords[4] = static_cast<int>(e4);  // 40137684
    std::uint32_t c15 = 0;
    {
        const std::uint32_t ref = hpCell;  // 40137694
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
            c15 = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count;
    }
    bossWorkWords[0x15] = static_cast<int>(c15);  // 401376dc

    // Allocate weakness damage tracking array
    int iVar7_weakTable = static_cast<int>(reinterpret_cast<intptr_t>(kernel::iosMallocAlign(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(partition)), static_cast<size_t>(bossWorkWords[2]) << 2, 4)));
    float* const pfWork = reinterpret_cast<float*>(bossWorkWords);
    pfWork[0x19] = 0.0f;  // Max damage value
    int weakCount = bossWorkWords[0x15];
    bossWorkWords[0x17] = iVar7_weakTable;  // Weakness table ptr
    pfWork[0x1a] = 0.0f;                    // Total damage sum

    // Scan the weak points for the max damage and the sum; a point whose +0x28 flag word is clear
    // fades the CLUTs behind its four +0x44..+0x50 links to alpha 0.
    for (int i = 0; i < weakCount; ++i) {
        const uint32_t part = static_cast<uint32_t>(bossWorkWords[4]) + static_cast<uint32_t>(i) * 0x58u;
        const float partMaxLife = ::kernel::ps2mem::ps2ptr<BossPartsDamage>(part)->maxLife;
        if (pfWork[0x19] < partMaxLife) {
            pfWork[0x19] = partMaxLife;
        }
        pfWork[0x1a] = pfWork[0x1a] + ::kernel::ps2mem::ps2ptr<BossPartsDamage>(part)->maxLife;
        if (::kernel::ps2mem::ps2ptr<BossPartsDamage>(part)->weakAttr != 0) {
            continue;
        }
        for (int k = 0; k < 4; ++k) {
            const uint32_t ref = part + offsetof(BossPartsDamage, clutRefs) + static_cast<uint32_t>(k) * 4u;
            const uint32_t back = *::kernel::ps2mem::ps2ptr<uint32_t>(ref) & ::kernel::ps2mem::kBackRefOffsetMask;
            const uint32_t owner = back != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - back) : 0u;
            uint32_t tex = 0;
            if (owner != 0 && owner != static_cast<uint32_t>(DldSysUndefSymbol)) {
                tex = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(owner)->dataAdrs;
            }
            if (tex != 0) {
                ::manager::texScaleClutAlpha(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(::kernel::ps2mem::ps2ptr<::manager::TexListDef>(tex)->texture),
                    0.0f);
            }
        }
        weakCount = bossWorkWords[0x15];
    }

    // Set base HP
    int hpOffset = hardMode ? 4 : 0;
    float hp = *::kernel::ps2mem::ps2ptr<float>(static_cast<uint32_t>(bossWorkWords[1] + hpOffset));
    pfWork[0x10] = hp;  // Base HP
    hp = pfWork[0x10] = coopSigilsExtend(bossWorkWords, charaObj, hp, hardMode != 0);

    // If continuing from save, subtract already-inflicted damage
    if (hasEntry) {
        float damageSum = 0.0f;
        if (weakCount < 1) {
            hp = pfWork[0x10];
        } else {
            const ::gamecore::BossPartSaveRow* row =
                ::kernel::ps2mem::ps2ptr<::gamecore::BossSaveArea>(static_cast<uint32_t>(bossWorkWords[0x3a]))->parts;
            do {
                const float rowDamage = row->damage;
                ++row;
                weakCount = weakCount - 1;
                damageSum = damageSum + rowDamage;
            } while (weakCount != 0);
            hp = pfWork[0x10];
        }
        hp = hp - damageSum;
    }
    pfWork[0x11] = hp;  // Current HP

    // Initialize visual effects
    initFadeParam(reinterpret_cast<::gamecore::BossWork*>(bossWorkWords)->fade, 1.0f);  // f12 = 0x3F800000

    // Real ABI (disasm 0x4013C968-0x4013C98C): a0=partition(partition),
    // dmgData=bossWorkWords[1], a1=count=*(dmgData+0x20), f12..f17=*(dmgData+8..+0x1c).
    int iVar5_dmg = bossWorkWords[1];
    int iVar5_blood = effect_blood_init(
        static_cast<int>(reinterpret_cast<intptr_t>(partition)),  // a0 = partition (s7)
        ::kernel::ps2mem::ps2ptr<::gamecore::BossParam>(static_cast<uint32_t>(iVar5_dmg))->bloodCount,  // a1 = count
        ::kernel::ps2mem::ps2ptr<::gamecore::BossParam>(static_cast<uint32_t>(iVar5_dmg))->bloodParams[0],  // f12
        ::kernel::ps2mem::ps2ptr<::gamecore::BossParam>(static_cast<uint32_t>(iVar5_dmg))->bloodParams[1],  // f13
        ::kernel::ps2mem::ps2ptr<::gamecore::BossParam>(static_cast<uint32_t>(iVar5_dmg))->bloodParams[2],  // f14
        ::kernel::ps2mem::ps2ptr<::gamecore::BossParam>(static_cast<uint32_t>(iVar5_dmg))->bloodParams[3],  // f15
        ::kernel::ps2mem::ps2ptr<::gamecore::BossParam>(static_cast<uint32_t>(iVar5_dmg))->bloodParams[4],  // f16
        ::kernel::ps2mem::ps2ptr<::gamecore::BossParam>(static_cast<uint32_t>(iVar5_dmg))->bloodParams[5]   // f17
    );
    bossWorkWords[0x14] = iVar5_blood;  // sw v0,80(s1) — boss-work blood handle slot

    effectClearDamageWork();
    init_weakpoint_effect();
    BossSprStatusBegin();

    // Clear weakness tracking array
    int iVar5_idx = 0;
    if (0 < bossWorkWords[2]) {
        int iVar7_table = bossWorkWords[0x17];
        while (true) {
            int iVar9_off = iVar5_idx * 4;
            iVar5_idx = iVar5_idx + 1;
            *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(iVar9_off + iVar7_table)) = 0;
            if (bossWorkWords[2] <= iVar5_idx)
                break;
            iVar7_table = bossWorkWords[0x17];
        }
    }

    ::calculateEntryWeights(reinterpret_cast<::gamecore::BossWork*>(bossWorkWords), hasEntry);
    bosslifebar_resethp(*reinterpret_cast<float*>(&bossWorkWords[0x10]),   // 40137824 lwc1 f12,64(s0)
                        *reinterpret_cast<float*>(&bossWorkWords[0x11]));  // 4013782c lwc1 f13,68(s0)

    bossWorkWords[0x12] = 0;
    bossWorkWords[0x3b] = 0;

    return bossWorkWords;
}
// Exact port of getBossPartsLifeRatio (RETAIL GAMECORE 0x4013E158)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40138B88 -- weak-point records are 0x58 bytes (life +0x1C); the save area is at +0xE8
// UPGRADED: mods -- getBossPartsLifeRatio is hookable
inline float getBossPartsLifeRatio(uint64_t param1, uint32_t colAttr) {
    AOM_MOD_HOOK(getBossPartsLifeRatio, param1, colAttr);
    void* const obj =
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(static_cast<int32_t>(param1))));
    const uint32_t* aiWork = static_cast<const uint32_t*>(GetSCRCharaAIWorkPtr(obj));

    colAttr &= ::manager::kCollisionAttrPartsMask;

    // Find matching boss part
    int32_t* bossDef = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(aiWork[0]));  // 40138bac lw
    int32_t partsCount = bossDef[0x54 / 4];
    uint32_t* partsArray = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(bossDef[0x10 / 4]));  // 40138bc0 lw
    uint32_t* matchingPart = nullptr;

    if (partsCount > 0) {
        if (colAttr == partsArray[0]) {
            matchingPart = partsArray;
        } else {
            for (int32_t i = 1; i < partsCount; i++) {
                if (colAttr == partsArray[i * 0x16]) {
                    matchingPart = &partsArray[i * 0x16];
                    break;
                }
            }
        }
    }

    aiWork = static_cast<const uint32_t*>(GetSCRCharaAIWorkPtr(obj));
    bossDef = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(aiWork[0]));
    partsCount = bossDef[0x54 / 4];
    partsArray = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(bossDef[0x10 / 4]));  // 40138c24 lw
    int32_t damageBase = bossDef[0xe8 / 4];

    float* damagePtr = nullptr;

    if (partsCount > 0) {
        if (colAttr == partsArray[0]) {
            damagePtr =
                &::kernel::ps2mem::ps2ptr<::gamecore::BossSaveArea>(static_cast<uint32_t>(damageBase))->parts[0].damage;
        } else {
            for (int32_t i = 1; i < partsCount; i++) {
                if (colAttr == partsArray[i * 0x16]) {
                    damagePtr = &::kernel::ps2mem::ps2ptr<::gamecore::BossSaveArea>(static_cast<uint32_t>(damageBase))
                                     ->parts[i]
                                     .damage;
                    break;
                }
            }
        }
    }

    // Calculate life ratio
    if (matchingPart == nullptr) {
        return 0.0f;
    }

    float maxHP = reinterpret_cast<float*>(matchingPart)[0x7];
    if (maxHP == 0.0f) {
        return 0.0f;
    }

    float remainingHP = maxHP - *damagePtr;
    return ::vu0::ps2_div(remainingHP, maxHP);
}

// Exact port of SCRReleaseBossWork (RETAIL GAMECORE 0x4013E418)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40138CF8 -- every exit tail-calls BossSprStatusEnd
// UPGRADED: mods -- SCRReleaseBossWork is hookable
inline void SCRReleaseBossWork(void* bossWork) {
    AOM_MOD_HOOK(SCRReleaseBossWork, bossWork);
    bosslifebar_sethp(0);
    char* const w = reinterpret_cast<char*>(bossWork);
    BossWork* const bw = reinterpret_cast<BossWork*>(w);
    if (static_cast<int>(bw->bloodPool) != 0) {
        // The pool handle SCRCharaInitBossWork stores from effect_blood_init, a 32-bit PS2 pointer.
        effect_blood_free(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(static_cast<int>(bw->bloodPool))));
        bw->bloodPool = 0;
    }
    end_weakpoint_effect();

    // Both loops reload +0x5c every pass; the count is reloaded only after a delete and on every
    // pass of the clear.
    int count = bw->handleCount;
    if (count > 0) {
        for (int i = 0; i < count; i++) {
            const int32_t handle =
                *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int>(bw->handles) + i * 4));
            if (handle != 0) {
                ::kernel::isysRequestDeleteObj(handle);
                count = bw->handleCount;
            }
        }
        if (count > 0) {
            int i = 0;
            do {
                *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int>(bw->handles) + i * 4)) = 0;
                i++;
            } while (i < bw->handleCount);
        }
    }
    BossSprStatusEnd();
}
}  // namespace gamecore
