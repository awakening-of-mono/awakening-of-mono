#pragma once

#include <cstdint>

#include "horse_common_decls.h"
#include "../../kernel/math/ios_math.h"            // ::kernel::iosGetRandom  (KERNEL 0x400117F8)
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion -- bound by NAME, per the
#include "../../kernel/memory/ps2_memory.h"        // ::kernel::ps2mem::createPartition
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
// reloc (sym_idx=841, name IdentityQuaternion)
#include <cstring>  // std::memcpy for the lq/sq quad copies

namespace gamecore {

extern void initInterestWork(const void* param1, void* work);

// Exact port of SCRFuncHorseInterestInit (RETAIL GAMECORE 0x4015B218)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154268 -- character work offsets
// UPGRADED: mods -- SCRFuncHorseInterestInit is hookable
inline void SCRFuncHorseInterestInit(void* scriptObj) {
    AOM_MOD_HOOK(SCRFuncHorseInterestInit, scriptObj);
    void* aiWork = GetSCRCharaAIWorkPtr(scriptObj);
    initInterestWork(scriptObj, &static_cast<HorseWork*>(aiWork)->interest);
}

// Exact port of setHorseSemiAutomaticCtrl (RETAIL GAMECORE 0x4015B2C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154608 -- script control work offsets, character work offsets
// UPGRADED: mods -- setHorseSemiAutomaticCtrl is hookable
inline void setHorseSemiAutomaticCtrl(void* scriptObj, std::int32_t enable) {
    AOM_MOD_HOOK(setHorseSemiAutomaticCtrl, scriptObj, enable);
    HorseWork* const horse = static_cast<HorseWork*>(GetSCRCharaAIWorkPtr(scriptObj));
    void* ctrlWork = horse->scrDataCtrlWork10.moveCtrlWork;
    horse->semiAutomaticCtrl = enable;
    if (enable != 0) {
        setWallStopHorseCtrlWork(ctrlWork, 0);
    } else {
        setWallStopHorseCtrlWork(ctrlWork, 1);
    }
}

// Exact port of SRCConditionHorseAngleFromPlayerToHorse (RETAIL GAMECORE 0x4015B698)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40154A68 -- character work offsets; one multiply by 0x3C8EFA35 instead of *pi/180
// UPGRADED: mods -- SRCConditionHorseAngleFromPlayerToHorse is hookable
inline std::int32_t SRCConditionHorseAngleFromPlayerToHorse(void* scriptObj, float minDeg, float maxDeg) {
    AOM_MOD_HOOK(SRCConditionHorseAngleFromPlayerToHorse, scriptObj, minDeg, maxDeg);
    const HorseWork* const horse = static_cast<const HorseWork*>(GetSCRCharaAIWorkPtr(scriptObj));
    const float angle = horse->angleFromPlayerToHorse;
    const float degToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35
    if (angle == -1.0f) {                   // 0xBF800000
        return 0;
    }
    if (!((minDeg * degToRad) <= angle)) {
        return 0;
    }
    return ((angle <= (maxDeg * degToRad)) ? 1 : 0);
}

// GAMECORE .data, read in place (the index runs to the cloth chain count, so a long chain reads on):
// 0x4022FB40, 4 rows of 4 leaf node offsets (DoubleShort, LeftLong, RightLong, DoubleLong);
// 0x4022FB50, the chain display flags.
static const std::uint8_t* const kBridleTypeNodeOffset =
    ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(cell::gamecore::bridleTypeNodeOffset));
static const std::int8_t* const kBridleChainDisp =
    ::kernel::ps2mem::ps2ptr<const std::int8_t>(static_cast<std::uint32_t>(cell::gamecore::bridleChainDisp));

// Exact port of nico_setHorseBridleType (RETAIL GAMECORE 0x4015E0F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40156380 -- the type row sets each chain's leaf node offset; the display flags come from one fixed row
// UPGRADED: mods -- nico_setHorseBridleType is hookable
inline void nico_setHorseBridleType(int param, int type) {
    AOM_MOD_HOOK(nico_setHorseBridleType, param, type);
    const std::uint8_t* row = &kBridleTypeNodeOffset[type * 4];

    ::manager::LayoutClass* const layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(param)));
    ::manager::ClothWork* const clothWork = layoutClass->clothWork.get();
    const std::int32_t n = clothWork->chainCount;
    std::int32_t chain = static_cast<std::int32_t>(clothWork->chains.addr);
    for (std::int32_t i = 0; i < n; ++i) {
        SetClothSingleFixedChainLeafFixNodeOffset(chain, row[i]);
        chain += 0x90;
        SetClothWorkDispFlag(static_cast<std::int32_t>(layoutClass->clothWork.addr), i, kBridleChainDisp[i]);
    }
}

// Exact port of nico_setHorseBridleTerminalParentPoint (PREVIEW GAMECORE 0x40156408).
// UPGRADED: mods -- nico_setHorseBridleTerminalParentPoint is hookable
inline void nico_setHorseBridleTerminalParentPoint(float xOffset, int p2, void* p3, void* p4, void* p5) {
    AOM_MOD_HOOK(nico_setHorseBridleTerminalParentPoint, xOffset, p2, p3, p4, p5);
    // sp+0 / sp+64 travel to ParentLayoutObj as a 32-bit geometry-pointer address, so the
    // frame lives in the low-4GB ps2mem arena (a host stack address truncates there).
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x80, 0x10);
    std::uint8_t* const out1 = reinterpret_cast<std::uint8_t*>(s_frame);  // sp+0
    std::uint8_t* const out2 = out1 + 64;                                 // sp+64
    std::memset(out1, 0, 128);
    alignas(16) std::uint8_t quad[16];  // sp+128

    const float* src = reinterpret_cast<const float*>(p5);
    std::memcpy(quad, p5, 16);  // lq/sq
    *reinterpret_cast<float*>(quad) = src[0] - xOffset;
    ::manager::SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(out1),
                                              static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(p3)),
                                              static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(p4)),
                                              const_cast<float*>(::IdentityQuaternion), quad);

    *reinterpret_cast<float*>(quad) = src[0] + xOffset;
    ::manager::SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(out2),
                                              static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(p3)),
                                              static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(p4)),
                                              const_cast<float*>(::IdentityQuaternion), quad);

    ::manager::LayoutClass* const layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(p2)));
    ::manager::ClothWork* const clothWork = layoutClass->clothWork.get();
    const std::int32_t n = clothWork->chainCount;
    std::int32_t node = static_cast<std::int32_t>(clothWork->chains.addr);
    for (std::int32_t i = 0; i < n; ++i) {
        void* geo = ((i & 1) == 0) ? static_cast<void*>(out2) : static_cast<void*>(out1);
        SetClothSingleFixedChainLeafFixGeometryPointer(node, geo);
        node += 144;
    }
    ::manager::ParentLayoutObj(static_cast<std::int32_t>(p2), reinterpret_cast<::manager::GeometryPointer*>(out1));
}

// Exact port of nico_setHorseBridleTerminalParentPointIndep (PREVIEW GAMECORE 0x40156520).
// UPGRADED: mods -- nico_setHorseBridleTerminalParentPointIndep is hookable
inline void nico_setHorseBridleTerminalParentPointIndep(std::uint32_t p1, std::uint64_t p2, std::uint32_t p3,
                                                        std::uint32_t p4, std::uint32_t p5, std::uint32_t p6) {
    AOM_MOD_HOOK(nico_setHorseBridleTerminalParentPointIndep, p1, p2, p3, p4, p5, p6);
    // sp+0 / sp+64 travel to ParentLayoutObj as a 32-bit geometry-pointer address, so the
    // frame lives in the low-4GB ps2mem arena (a host stack address truncates there).
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x80, 0x10);
    std::uint8_t* const out1 = reinterpret_cast<std::uint8_t*>(s_frame);  // sp+0
    std::uint8_t* const out2 = out1 + 64;                                 // sp+64
    std::memset(out1, 0, 128);

    ::manager::SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(out1),
                                              static_cast<std::int32_t>(p2), static_cast<std::int32_t>(p3),
                                              const_cast<float*>(::IdentityQuaternion),
                                              ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(p4)));
    ::manager::SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(out2),
                                              static_cast<std::int32_t>(p2), static_cast<std::int32_t>(p5),
                                              const_cast<float*>(::IdentityQuaternion),
                                              ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(p6)));

    ::manager::LayoutClass* const layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(p1)));
    ::manager::ClothWork* const clothWork = layoutClass->clothWork.get();
    const std::int32_t n = clothWork->chainCount;
    std::int32_t node = static_cast<std::int32_t>(clothWork->chains.addr);
    for (std::int32_t i = 0; i < n; ++i) {
        void* geo = ((i & 1) == 0) ? static_cast<void*>(out2) : static_cast<void*>(out1);
        SetClothSingleFixedChainLeafFixGeometryPointer(node, geo);
        node += 144;
    }
    ::manager::ParentLayoutObj(static_cast<std::int32_t>(p1), reinterpret_cast<::manager::GeometryPointer*>(out1));
}

// Exact port of nico_setHorseBridleDoubleShort (RETAIL GAMECORE 0x4015BF90)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401555A0 -- character work offsets
// UPGRADED: mods -- nico_setHorseBridleDoubleShort is hookable
inline void nico_setHorseBridleDoubleShort(std::int32_t obj) {
    AOM_MOD_HOOK(nico_setHorseBridleDoubleShort, obj);
    const HorseWork* const horse = static_cast<const HorseWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    const std::int32_t bridleWork = static_cast<std::int32_t>(horse->bridleObj.addr);
    if (bridleWork != 0) {
        nico_setHorseBridleType(static_cast<int>(bridleWork), 0);
    }
}

// Exact port of nico_setHorseBridleLeftLong (RETAIL GAMECORE 0x4015BFD0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401555E0 -- character work offsets
// UPGRADED: mods -- nico_setHorseBridleLeftLong is hookable
inline void nico_setHorseBridleLeftLong(std::int32_t obj) {
    AOM_MOD_HOOK(nico_setHorseBridleLeftLong, obj);
    const HorseWork* const horse = static_cast<const HorseWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    const std::int32_t bridleWork = static_cast<std::int32_t>(horse->bridleObj.addr);
    if (bridleWork != 0) {
        nico_setHorseBridleType(static_cast<int>(bridleWork), 1);
    }
}

// Exact port of nico_setHorseBridleRightLong (RETAIL GAMECORE 0x4015C010)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40155620 -- character work offsets
// UPGRADED: mods -- nico_setHorseBridleRightLong is hookable
inline void nico_setHorseBridleRightLong(std::int32_t obj) {
    AOM_MOD_HOOK(nico_setHorseBridleRightLong, obj);
    const HorseWork* const horse = static_cast<const HorseWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    const std::int32_t bridleWork = static_cast<std::int32_t>(horse->bridleObj.addr);
    if (bridleWork != 0) {
        nico_setHorseBridleType(static_cast<int>(bridleWork), 2);
    }
}

// Exact port of nico_setHorseBridleDoubleLong (RETAIL GAMECORE 0x4015C050)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40155660 -- character work offsets
// UPGRADED: mods -- nico_setHorseBridleDoubleLong is hookable
inline void nico_setHorseBridleDoubleLong(std::int32_t obj) {
    AOM_MOD_HOOK(nico_setHorseBridleDoubleLong, obj);
    const HorseWork* const horse = static_cast<const HorseWork*>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj))));
    const std::int32_t bridleWork = static_cast<std::int32_t>(horse->bridleObj.addr);
    if (bridleWork != 0) {
        nico_setHorseBridleType(static_cast<int>(bridleWork), 3);
    }
}

// Exact port of nico_setHorseRidingStatusForHorse (RETAIL GAMECORE 0x4015BE38)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40155448 -- character work offsets
// UPGRADED: coop -- the reins stay in the driver's hands when a second player mounts
// UPGRADED: mods -- nico_setHorseRidingStatusForHorse is hookable
inline void nico_setHorseRidingStatusForHorse(float p1, std::uint64_t horseObj, std::uint64_t bridle, std::uint32_t p4,
                                              std::uint32_t p5) {
    AOM_MOD_HOOK(nico_setHorseRidingStatusForHorse, p1, horseObj, bridle, p4, p5);
    if (::aom_coopPillion(static_cast<std::int32_t>(bridle), static_cast<std::int32_t>(horseObj)))
        return;
    const HorseWork* const horse = static_cast<const HorseWork*>(
        GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(static_cast<std::uintptr_t>(horseObj))));
    const std::int32_t bridleWork = static_cast<std::int32_t>(horse->bridleObj.addr);
    if (bridleWork == 0) {
        return;
    }
    nico_setHorseBridleTerminalParentPoint(p1,                                                               // f12
                                           static_cast<int>(bridleWork),                                     // a0
                                           reinterpret_cast<void*>(static_cast<std::uintptr_t>(bridle)),     // a1
                                           reinterpret_cast<void*>(static_cast<std::uintptr_t>(p4)),         // a2
                                           ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(p5)));  // a3
}

// Exact port of nico_setHorseRidingStatusForHorseIndep (RETAIL GAMECORE 0x4015BEC0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401554D0 -- character work offsets; points forwarded as (p5, p6, p3, p4)
// UPGRADED: mods -- nico_setHorseRidingStatusForHorseIndep is hookable
inline void nico_setHorseRidingStatusForHorseIndep(std::uint32_t p1, std::uint64_t p2, std::uint32_t p3,
                                                   std::uint32_t p4, std::uint32_t p5, std::uint32_t p6) {
    AOM_MOD_HOOK(nico_setHorseRidingStatusForHorseIndep, p1, p2, p3, p4, p5, p6);
    const HorseWork* const horse =
        static_cast<const HorseWork*>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(p1)));
    const std::int32_t bridleWork = static_cast<std::int32_t>(horse->bridleObj.addr);
    if (bridleWork == 0) {
        return;
    }
    nico_setHorseBridleTerminalParentPointIndep(static_cast<std::uint32_t>(bridleWork), p2, p5, p6, p3, p4);
}

// Exact port of nico_resetPlayerHorseBridle (RETAIL GAMECORE 0x4017A648)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171640 -- character class offsets
// UPGRADED: coop -- a passenger does not move the reins
// UPGRADED: mods -- nico_resetPlayerHorseBridle is hookable
inline void nico_resetPlayerHorseBridle(std::int32_t obj) {
    AOM_MOD_HOOK(nico_resetPlayerHorseBridle, obj);
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const std::int32_t parent = cc->controlTarget;

    std::int32_t horse = 0;
    if (parent != obj) {
        ::manager::CharacterClass* const cc2 =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parent)));
        horse = parent;
        if (cc2->characterType != ::manager::kCharacterTypeHorse) {
            horse = 0;
        }
    }
    if (horse != 0 && !::aom_coopPillion(obj, horse)) {
        nico_resetHorseRidingStatusForHorse(reinterpret_cast<void*>(static_cast<std::uintptr_t>(horse)));
    }
}

}  // namespace gamecore
namespace manager {
inline void SetClothSingleFixedChainLeafFixNodeOffset(uint8_t* clothChain, int32_t offsetValue);  // collision/
}
namespace gamecore {

// Exact port of nico_resetHorseBridleTerminalParentPoint (RETAIL GAMECORE 0x4015CA80)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401559A0 -- also sets each chain's fix-node offset from .data 0x4022FB4C; display row and terminal point are the retail cells
// UPGRADED: mods -- nico_resetHorseBridleTerminalParentPoint is hookable
inline void nico_resetHorseBridleTerminalParentPoint(int param) {
    AOM_MOD_HOOK(nico_resetHorseBridleTerminalParentPoint, param);
    // .data (sect 8): fix-node offsets 0x4022FB4C (u8), display flags 0x4022FB50 (s8), terminal point 0x4022FB60.
    const std::uint8_t* const nodeOffset =
        ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(cell::gamecore::bridleFixNodeOffset));
    const std::int8_t* const dispRow =
        ::kernel::ps2mem::ps2ptr<const std::int8_t>(static_cast<std::uint32_t>(cell::gamecore::bridleChainDisp));
    const float* const terminalPoint = bridleTerminalPoint();
    {
        ::manager::LayoutClass* const layoutClass =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(param)));
        ::manager::ClothWork* const clothWork = layoutClass->clothWork.get();
        const std::int32_t n = clothWork->chainCount;
        std::uint32_t chain = clothWork->chains.addr;
        for (std::int32_t i = 0; i < n; ++i, chain += 144) {
            ::manager::SetClothSingleFixedChainLeafFixNodeOffset(::kernel::ps2mem::ps2ptr<uint8_t>(chain),
                                                                 nodeOffset[i]);
            SetClothWorkDispFlag(static_cast<std::int32_t>(layoutClass->clothWork.addr), i, dispRow[i]);
        }
    }

    // sp+0 / sp+64 travel to ParentLayoutObj as a 32-bit geometry-pointer address, so the
    // frame lives in the low-4GB ps2mem arena (a host stack address truncates there).
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x80, 0x10);
    std::uint8_t* const out1 = reinterpret_cast<std::uint8_t*>(s_frame);  // sp+0
    std::uint8_t* const out2 = out1 + 64;                                 // sp+64
    std::memset(out1, 0, 128);
    alignas(16) std::uint8_t quad[16];  // sp+128
    {
        const float f20 = 0.0f;  // mtc1 zero,f20
        ::manager::LayoutClass* const layoutClass2 =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(param)));
        const std::int32_t node = static_cast<std::int32_t>(layoutClass2->aliasTarget.addr);

        std::memcpy(quad, terminalPoint, 16);  // lq/sq
        *reinterpret_cast<float*>(quad) = terminalPoint[0] - f20;
        ::manager::SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(out1), node, 0,
                                                  const_cast<float*>(::IdentityQuaternion), quad);
        *reinterpret_cast<float*>(quad) = terminalPoint[0] + f20;
        ::manager::SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(out2), node, 0,
                                                  const_cast<float*>(::IdentityQuaternion), quad);
    }

    {
        ::manager::LayoutClass* const layoutClass3 =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(param)));
        ::manager::ClothWork* const clothWork = layoutClass3->clothWork.get();
        const std::int32_t n = clothWork->chainCount;
        std::int32_t node = static_cast<std::int32_t>(clothWork->chains.addr);
        for (std::int32_t i = 0; i < n; ++i) {
            void* geo = ((i & 1) == 0) ? static_cast<void*>(out2) : static_cast<void*>(out1);
            SetClothSingleFixedChainLeafFixGeometryPointer(node, geo);
            node += 144;
        }
    }
    ::manager::ParentLayoutObj(static_cast<std::int32_t>(param), reinterpret_cast<::manager::GeometryPointer*>(out1));
}

// Exact port of nico_resetHorseRidingStatusForHorse (RETAIL GAMECORE 0x4015BF58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40155568 -- character work offsets
// UPGRADED: mods -- nico_resetHorseRidingStatusForHorse is hookable
inline void nico_resetHorseRidingStatusForHorse(void* horseObj) {
    AOM_MOD_HOOK(nico_resetHorseRidingStatusForHorse, horseObj);
    const HorseWork* const horse = static_cast<const HorseWork*>(GetSCRCharaAIWorkPtr(horseObj));
    const std::int32_t bridleWork = static_cast<std::int32_t>(horse->bridleObj.addr);
    if (bridleWork != 0) {
        nico_resetHorseBridleTerminalParentPoint(static_cast<int>(bridleWork));
    }
}

// Exact port of nico_setPlayerHorseBridleDoubleShort (RETAIL GAMECORE 0x4017B380)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401721D8 -- character class offsets
// UPGRADED: coop -- a passenger does not move the reins
// UPGRADED: mods -- nico_setPlayerHorseBridleDoubleShort is hookable
inline void nico_setPlayerHorseBridleDoubleShort(std::int32_t obj) {
    AOM_MOD_HOOK(nico_setPlayerHorseBridleDoubleShort, obj);
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const std::int32_t parent = cc->controlTarget;
    std::int32_t horse = 0;
    if (parent != obj) {
        ::manager::CharacterClass* const cc2 =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parent)));
        horse = parent;
        if (cc2->characterType != ::manager::kCharacterTypeHorse) {
            horse = 0;
        }
    }
    if (horse != 0 && !::aom_coopPillion(obj, horse)) {
        nico_setHorseBridleDoubleShort(horse);
    }
}

// Exact port of nico_setPlayerHorseBridleLeftLong (RETAIL GAMECORE 0x4017B3F0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172248 -- character class offsets
// UPGRADED: coop -- a passenger does not move the reins
// UPGRADED: mods -- nico_setPlayerHorseBridleLeftLong is hookable
inline void nico_setPlayerHorseBridleLeftLong(std::int32_t obj) {
    AOM_MOD_HOOK(nico_setPlayerHorseBridleLeftLong, obj);
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const std::int32_t parent = cc->controlTarget;
    std::int32_t horse = 0;
    if (parent != obj) {
        ::manager::CharacterClass* const cc2 =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parent)));
        horse = parent;
        if (cc2->characterType != ::manager::kCharacterTypeHorse) {
            horse = 0;
        }
    }
    if (horse != 0 && !::aom_coopPillion(obj, horse)) {
        nico_setHorseBridleLeftLong(horse);
    }
}

// Exact port of nico_setPlayerHorseBridleRightLong (RETAIL GAMECORE 0x4017B460)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401722B8 -- character class offsets
// UPGRADED: coop -- a passenger does not move the reins
// UPGRADED: mods -- nico_setPlayerHorseBridleRightLong is hookable
inline void nico_setPlayerHorseBridleRightLong(std::int32_t obj) {
    AOM_MOD_HOOK(nico_setPlayerHorseBridleRightLong, obj);
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const std::int32_t parent = cc->controlTarget;
    std::int32_t horse = 0;
    if (parent != obj) {
        ::manager::CharacterClass* const cc2 =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parent)));
        horse = parent;
        if (cc2->characterType != ::manager::kCharacterTypeHorse) {
            horse = 0;
        }
    }
    if (horse != 0 && !::aom_coopPillion(obj, horse)) {
        nico_setHorseBridleRightLong(horse);
    }
}

// Exact port of nico_setPlayerHorseBridleDoubleLong (RETAIL GAMECORE 0x4017B4D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40172328 -- character class offsets
// UPGRADED: coop -- a passenger does not move the reins
// UPGRADED: mods -- nico_setPlayerHorseBridleDoubleLong is hookable
inline void nico_setPlayerHorseBridleDoubleLong(std::int32_t obj) {
    AOM_MOD_HOOK(nico_setPlayerHorseBridleDoubleLong, obj);
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const std::int32_t parent = cc->controlTarget;
    std::int32_t horse = 0;
    if (parent != obj) {
        ::manager::CharacterClass* const cc2 =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parent)));
        horse = parent;
        if (cc2->characterType != ::manager::kCharacterTypeHorse) {
            horse = 0;
        }
    }
    if (horse != 0 && !::aom_coopPillion(obj, horse)) {
        nico_setHorseBridleDoubleLong(horse);
    }
}

// Exact port of nico_ResetPlayerHorseRidingControl (RETAIL GAMECORE 0x40179840)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170D10 -- character class and character work offsets
// UPGRADED: mods -- nico_ResetPlayerHorseRidingControl is hookable
inline void nico_ResetPlayerHorseRidingControl(std::uint64_t obj) {
    AOM_MOD_HOOK(nico_ResetPlayerHorseRidingControl, obj);
    const std::int32_t objId = static_cast<std::int32_t>(static_cast<std::uint32_t>(obj));
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));
    const std::int32_t controlled = cc->controlledTarget;
    uint8_t* const controlledClass = reinterpret_cast<uint8_t*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(controlled))));

    ::manager::ChangeCharacterObjControlTarget(controlled, controlled);

    ::manager::ChangeCharacterObjControlledTarget(
        objId,  // a0
        objId,  // a1
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(
            cell::manager::InitialGeometryPointer),  // a2 InitialGeometryPointer, by reloc NAME
        0);                                          // a3

    ::manager::ResetCharacterClassSyncMode(
        reinterpret_cast<std::uint8_t*>(reinterpret_cast<std::uintptr_t>(controlledClass)));

    ::gamecore::PlayerWork* const aiWork = reinterpret_cast<::gamecore::PlayerWork*>(reinterpret_cast<std::uintptr_t>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(controlled)))));
    aiWork->ridingFlag = 0;

    nico_resetHorseRidingStatusForHorse(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(objId))));  // tail
}

// Exact port of nico_ResetPlayerHorseRidingControlAndContinueMotionCurrentSpeed (RETAIL GAMECORE 0x4017AE10)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171CA8 -- character class and character work offsets
// UPGRADED: mods -- nico_ResetPlayerHorseRidingControlAndContinueMotionCurrentSpeed is hookable
inline void nico_ResetPlayerHorseRidingControlAndContinueMotionCurrentSpeed(std::int32_t obj) {
    AOM_MOD_HOOK(nico_ResetPlayerHorseRidingControlAndContinueMotionCurrentSpeed, obj);
    ::manager::CharacterClass* const cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const std::int32_t controlled = cc->controlledTarget;
    uint8_t* const controlledClass = reinterpret_cast<uint8_t*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(controlled))));

    ::manager::ChangeCharacterObjControlTarget(controlled, controlled);

    ::manager::ChangeCharacterObjControlledTarget(
        static_cast<std::int32_t>(obj), static_cast<std::int32_t>(obj),
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(
            cell::manager::InitialGeometryPointer),  // InitialGeometryPointer, by reloc NAME
        0);

    ::manager::ResetCharacterClassSyncMode(
        reinterpret_cast<std::uint8_t*>(reinterpret_cast<std::uintptr_t>(controlledClass)));

    ::gamecore::PlayerWork* const aiWork = reinterpret_cast<::gamecore::PlayerWork*>(reinterpret_cast<std::uintptr_t>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(controlled)))));
    aiWork->ridingFlag = 0;  // jal delay slot: BEFORE the call

    nico_resetHorseRidingStatusForHorse(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))));

    ::manager::ContinueMotionCurrentSpeed(obj);
}

}  // namespace gamecore
