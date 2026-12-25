#pragma once

#include <cstdint>

#include "../gameflow/checkpoint_alert.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "stage_layout_struct.h"
#include "stage_data_struct.h"
#include "../demo/active_demo_info_struct.h"

namespace gamecore {

#ifndef GAMECORE_ACTIVEDEMOINFO_DEFINED
#define GAMECORE_ACTIVEDEMOINFO_DEFINED
inline uint32_t& g_activeDemoFlags =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->flags;
inline uint32_t& g_activeDemoId =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->demoId;
inline uint32_t& g_activeDemoStage =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->demoId;
inline int32_t& g_activeDemoHandle =
    ::kernel::ps2mem::ps2ptr<::gamecore::ActiveDemoInfo>(static_cast<std::uint32_t>(cell::gamecore::activedemoInfo))
        ->handle;
#endif  // GAMECORE_ACTIVEDEMOINFO_DEFINED
extern int bossStatGetActiveBoss();
extern int32_t DldSysUndefSymbol;

// Exact port of getActivedemoStage (PREVIEW GAMECORE 0x4010E148)
// UPGRADED: mods -- getActivedemoStage is hookable
inline uint32_t getActivedemoStage() {
    AOM_MOD_HOOK(getActivedemoStage);
    return g_activeDemoStage;  // preview 0x4020946C / retail 0x4022C968
}

// Exact port of backStageGobjSave (RETAIL GAMECORE 0x4010EC88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010E4B8 -- one multiply by 180/pi (0x42652EE0) where preview multiplied by 180, then divided by pi
// UPGRADED: mods -- backStageGobjSave is hookable
inline void backStageGobjSave(int32_t objPtr) {
    AOM_MOD_HOOK(backStageGobjSave, objPtr);
    if (objPtr == 0) {
        return;
    }

    uint32_t objData = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(objPtr) + offsetof(GameObject, gobjStatRef);
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            objData = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }

    uint32_t objType = 0;
    if (objData != 0) {
        uint32_t* typeData = ::kernel::ps2mem::ps2ptr<uint32_t>(objData);
        objType = typeData[1];

        // For boss arenas, verify this is the active boss
        if (objType == CHECKPOINT_TYPE_BOSS) {
            uint32_t bossPtrU = 0;
            {
                const uint32_t ref = objData;
                const ::kernel::ps2mem::BackRef<void> tag =
                    *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                    bossPtrU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                               tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            const int32_t bossPtr = static_cast<int32_t>(bossPtrU);

            int32_t activeBoss = ::gamecore::bossStatGetActiveBoss();
            if (bossPtr != activeBoss) {
                objType = 0;
            }
        }
    }

    // Records .bss+0x38 / +0x5C / +0x80.
    uintptr_t rec;
    if (objType == CHECKPOINT_TYPE_VARIANT) {
        rec = cell::gamecore::backStageGobjRecordAlt;
    } else if (objType == CHECKPOINT_TYPE_STANDARD) {
        rec = cell::gamecore::checkpointSaveData;
    } else if (objType == CHECKPOINT_TYPE_BOSS) {
        rec = cell::gamecore::backStageBossSaveArea;
    } else {
        return;
    }
    *reinterpret_cast<uint32_t*>(rec) = reinterpret_cast<GameObject*>(static_cast<intptr_t>(objPtr))->checkpointKey;
    float* const f = &reinterpret_cast<CheckpointSaveData*>(rec)->positionX;

    ::manager::LayoutClass* objTransform = ::manager::GetLayoutClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<GameObject*>(static_cast<intptr_t>(objPtr))->loadedObj));

    // sp+0..0xF: GetEulerYXZFromQuaternion also clears euler[3].
    float euler[4];
    GetEulerYXZFromQuaternion(euler,
                              reinterpret_cast<const float*>(static_cast<uintptr_t>(objTransform->quatPtr.addr)));

    constexpr float kRadToDeg = __builtin_bit_cast(float, 0x42652EE0u);
    const int32_t posPtr = static_cast<int32_t>(objTransform->posPtr.addr);
    f[0] = -(*::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(posPtr)));
    f[1] = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(posPtr + 4));
    f[2] = -(*::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(posPtr + 8)));
    f[3] = euler[0] * kRadToDeg;
    f[4] = -(euler[1] * kRadToDeg);
    f[5] = euler[2] * kRadToDeg;
}

// Exact port of backStageGobjSaveWithPos (PREVIEW GAMECORE 0x4010E6F0)
// UPGRADED: mods -- backStageGobjSaveWithPos is hookable
// The record is .bss+0x28 for 0x103 and .bss+0x4C for 0x203 (4010e834 / 4010e840); a 0x303 or
// any other type returns without a store.  Rotation words are moved with lwc1/swc1.
inline void backStageGobjSaveWithPos(int32_t objPtr, const float* position, const float* rotation) {
    AOM_MOD_HOOK(backStageGobjSaveWithPos, objPtr, position, rotation);
    if (objPtr == 0) {
        return;
    }

    uint32_t objData = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(objPtr) + offsetof(GameObject, gobjStatRef);  // 4010e724
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            objData = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }

    uint32_t objType = 0;
    if (objData != 0) {
        uint32_t* typeData = ::kernel::ps2mem::ps2ptr<uint32_t>(objData);
        objType = typeData[1];

        if (objType == CHECKPOINT_TYPE_BOSS) {
            uint32_t bossPtrU = 0;
            {
                const uint32_t ref = objData;  // 4010e794
                const ::kernel::ps2mem::BackRef<void> tag =
                    *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                    bossPtrU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                               tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            const int32_t bossPtr = static_cast<int32_t>(bossPtrU);

            int32_t activeBoss = ::gamecore::bossStatGetActiveBoss();
            if (bossPtr != activeBoss) {
                objType = 0;
            }
        }
    }

    uintptr_t rec;
    if (objType == CHECKPOINT_TYPE_VARIANT) {
        rec = cell::gamecore::backStageGobjRecordAlt;
    } else if (objType == CHECKPOINT_TYPE_STANDARD) {
        rec = cell::gamecore::checkpointSaveData;
    } else {
        return;
    }

    float* const f = &reinterpret_cast<CheckpointSaveData*>(rec)->positionX;
    *reinterpret_cast<uint32_t*>(rec) =
        reinterpret_cast<GameObject*>(static_cast<intptr_t>(objPtr))->checkpointKey;  // 4010e844
    f[0] = -position[0];
    f[1] = position[1];
    f[2] = -position[2];
    f[3] = rotation[0];
    f[4] = rotation[1];
    f[5] = rotation[2];
}

// Exact port of backStageGobjCheckEntry (RETAIL GAMECORE 0x4010F050)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010E8A8 -- a second argument gates the boss arm (stage load passes 0, boss work init 1)
// UPGRADED: mods -- backStageGobjCheckEntry is hookable
inline bool backStageGobjCheckEntry(int32_t objPtr, int32_t checkBoss) {
    AOM_MOD_HOOK(backStageGobjCheckEntry, objPtr, checkBoss);
    uint32_t objData = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(objPtr) + offsetof(GameObject, gobjStatRef);  // 4010e8cc
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            objData = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }

    uint32_t objType = 0;
    if (objData != 0) {
        uint32_t* typeData = ::kernel::ps2mem::ps2ptr<uint32_t>(objData);
        objType = typeData[1];

        // For boss arenas, verify this is the active boss
        if (objType == CHECKPOINT_TYPE_BOSS) {
            uint32_t bossPtrU = 0;
            {
                const uint32_t ref = objData;  // 4010e93c
                const ::kernel::ps2mem::BackRef<void> tag =
                    *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                    bossPtrU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                               tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            const int32_t bossPtr = static_cast<int32_t>(bossPtrU);

            int32_t activeBoss = ::gamecore::bossStatGetActiveBoss();
            if (bossPtr != activeBoss) {
                objType = 0;
            }
        }
    }

    // Records .bss+0x28 / +0x4C / +0x70 (4010e9e8 / 4010ea00 / 4010ea20).
    if (objType == CHECKPOINT_TYPE_VARIANT) {
        return reinterpret_cast<const uint32_t&>(backStageGobjRecordAlt()) != 0xffffffffu;
    } else if (objType == CHECKPOINT_TYPE_STANDARD) {
        return checkpointSaveData()->objectId != 0xffffffffu;
    } else if (objType == CHECKPOINT_TYPE_BOSS) {
        if (checkBoss == 0)
            return false;
        return *::kernel::ps2mem::ps2ptr<const uint32_t>(
                   static_cast<std::uint32_t>(cell::gamecore::backStageBossSaveArea)) ==
               ::kernel::ps2mem::ps2ptr<GameObject>(static_cast<uint32_t>(objPtr))->checkpointKey;
    }

    return false;
}

// Exact port of backStageGobjLoad (PREVIEW GAMECORE 0x4010EA68)
// UPGRADED: mods -- backStageGobjLoad is hookable
// The record is chosen by the GObj type word; the three backStage records are .bss+0x28 / +0x4C /
// +0x70 (sect-11 LO16 addends at 0x4010EC80 / 0x4010EC9C / 0x4010ECC0).  Returns 1 when a record
// supplied the six floats, 0 otherwise; the 0x4C-byte element copy happens either way.
inline uint32_t backStageGobjLoad(void* dest, int32_t objPtr, const void* source) {
    AOM_MOD_HOOK(backStageGobjLoad, dest, objPtr, source);
    uint32_t objData = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(objPtr) + offsetof(GameObject, gobjStatRef);  // 4010ea98
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            objData = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    uint32_t objType = 0;
    if (objData != 0) {
        const uint32_t* typeData = ::kernel::ps2mem::ps2ptr<const uint32_t>(objData);
        objType = typeData[1];  // 4010eafc
        if (objType == CHECKPOINT_TYPE_BOSS) {
            uint32_t bossPtrU = 0;
            {
                const uint32_t ref = objData;  // 4010eb0c
                const ::kernel::ps2mem::BackRef<void> tag =
                    *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                    bossPtrU = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                               tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            const int32_t bossPtr = static_cast<int32_t>(bossPtrU);
            objType = (bossPtr == ::gamecore::bossStatGetActiveBoss()) ? typeData[1] : 0u;  // 4010eb74
        }
    }

    std::memcpy(dest, source, 0x4C);  // 4010eb84..ec4c

    uint8_t* rec = nullptr;
    if (objType == CHECKPOINT_TYPE_STANDARD || objType == CHECKPOINT_TYPE_VARIANT) {
        rec = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(objType == CHECKPOINT_TYPE_STANDARD
                                                                    ? cell::gamecore::checkpointSaveData
                                                                    : cell::gamecore::backStageGobjRecordAlt));
        if (*reinterpret_cast<const int32_t*>(rec) == -1)
            rec = nullptr;  // nor + movz
    } else if (objType == CHECKPOINT_TYPE_BOSS) {
        rec = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::gamecore::backStageBossSaveArea));
        if (*reinterpret_cast<const uint32_t*>(rec) !=
            ::kernel::ps2mem::ps2ptr<const GameObject>(static_cast<std::uint32_t>(objPtr))
                ->checkpointKey)  // xor + movn
            rec = nullptr;
    } else {
        return 0;
    }
    if (rec == nullptr)
        return 0;  // 4010ecd0

    std::memcpy(static_cast<uint8_t*>(dest) + 0x18, &reinterpret_cast<const CheckpointSaveData*>(rec)->positionX,
                0x18);  // 4010ecd8..ed0c
    return 1;
}

// Exact port of backStageCheckLoadSeg (PREVIEW GAMECORE 0x4010ED38)
// UPGRADED: mods -- backStageCheckLoadSeg is hookable
inline bool backStageCheckLoadSeg(const uint32_t* segmentData) {
    AOM_MOD_HOOK(backStageCheckLoadSeg, segmentData);
    uint32_t segmentPtr = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(segmentData));  // 4010ed48
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            segmentPtr = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                         tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }

    bool canLoad = true;
    int32_t flagId = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<const StageData>(segmentPtr)->loadBlockFlag);
    if (flagId != 0) {
        canLoad = (_gameFlagChk(flagId) == 0);
    }

    return canLoad;
}

// Exact port of backStageCheckPointSave (PREVIEW GAMECORE 0x4010EDC8)
// UPGRADED: mods -- backStageCheckPointSave is hookable
inline void backStageCheckPointSave(void* dest) {
    AOM_MOD_HOOK(backStageCheckPointSave, dest);
    std::memcpy(dest,
                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::gamecore::checkpointSaveData)),
                CHECKPOINT_DATA_SIZE);
}

// Exact port of backStageCheckPointLoad (PREVIEW GAMECORE 0x4010EE90)
// UPGRADED: mods -- backStageCheckPointLoad is hookable
inline void backStageCheckPointLoad(const void* source) {
    AOM_MOD_HOOK(backStageCheckPointLoad, source);
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::checkpointSaveData)), source,
                CHECKPOINT_DATA_SIZE);
}

// Exact port of backStageInit (PREVIEW GAMECORE 0x4010EF68)
// UPGRADED: mods -- backStageInit is hookable
// The three backStage record ids, .bss+0x70 / +0x28 / +0x4C in the binary's store order.
// Not `inline`: every TU that includes back_stage.h emits it.
void backStageInit() {
    AOM_MOD_HOOK(backStageInit);
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::gamecore::backStageBossSaveArea)) =
        -1;                                                                                           // 4010ef74
    checkpointSaveData()->objectId = 0xFFFFFFFFu;                                                     // 4010ef78
    backStageGobjRecordAlt() = -1;                                                                    // 4010ef80
}

}  // namespace gamecore

#include "../boss/boss_common.h"
#include "../demo/demo_common.h"
// === end transitional wrapper ===
