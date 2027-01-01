#pragma once
#include "horse_common_decls.h"
#include <cstdint>
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../kernel/platform/coop_horse_backend.h"  // riddenHorse (UPGRADED)

namespace gamecore {

inline void gameFlagCheckPointSave(void* p1, void* p2, void* p3, void* p4, void* p5, void* p6);
// Exact port of gStatOmakeSave (RETAIL GAMECORE 0x40119998)
// UPGRADED: mods -- gStatOmakeSave is hookable
inline void gStatOmakeSave() {
    AOM_MOD_HOOK(gStatOmakeSave);
    // Canonical signature: src/gamecore/gameflow/gameflow_debug_snapshot.h — all six args are pointers.
    gameFlagCheckPointSave(nullptr, nullptr, nullptr, nullptr, nullptr,
                           &::checkpointSaveImage()->omakeStat);  // 401199a8 t1
}

void omakeGetAndSelectCls(int32_t itemId);

void omakeGetAndSelectSet(int32_t itemId);

inline void omakeGetAndSelectSet(int32_t itemId);
inline void omakeGetAndSelectCls(int32_t itemId);
// Exact port of gameflowChangeHorse (RETAIL GAMECORE 0x40118778)
// UPGRADED: mods -- gameflowChangeHorse is hookable
inline void gameflowChangeHorse() {
    AOM_MOD_HOOK(gameflowChangeHorse);
    int32_t* const checkPointChangeHorse = &::checkPointChangeHorse();

    extern std::int32_t _omakeSelectFlagChk(int32_t itemId);  // preview 0x40113A08 / retail 0x40115E18

    const int32_t mode = *checkPointChangeHorse;
    if (mode == 1) {
        // Switch to white horse (omake item 8)
        if (_omakeSelectFlagChk(8) == 0) {
            omakeGetAndSelectSet(8);
        } else {
            omakeGetAndSelectCls(8);
        }
        gStatOmakeSave();
    } else if (mode == 2) {
        // Switch to brown horse (omake item 9)
        if (_omakeSelectFlagChk(9) == 0) {
            omakeGetAndSelectSet(9);
        } else {
            omakeGetAndSelectCls(9);
        }
        gStatOmakeSave();
    }
    // Every path clears it, any other value too: the bnel at 0x401187D4 stores zero when mode != 2.
    *checkPointChangeHorse = 0;
}

// Exact port of getDebugHorseInsurance (RETAIL GAMECORE 0x40142040):
// UPGRADED: mods -- getDebugHorseInsurance is hookable
inline int32_t getDebugHorseInsurance() {
    AOM_MOD_HOOK(getDebugHorseInsurance);
    return 0;
}

// Exact port of getDebugHorsePathVirtual (RETAIL GAMECORE 0x40142048):
// UPGRADED: mods -- getDebugHorsePathVirtual is hookable
inline int32_t getDebugHorsePathVirtual() {
    AOM_MOD_HOOK(getDebugHorsePathVirtual);
    return 0;
}

// Exact port of nico_horseClothOverSurfDetectFunc (RETAIL GAMECORE 0x4015C090)
// UPGRADED: mods -- nico_horseClothOverSurfDetectFunc is hookable
// RETAIL-ONLY.
inline uint32_t nico_horseClothOverSurfDetectFunc(int32_t charObj) {
    AOM_MOD_HOOK(nico_horseClothOverSurfDetectFunc, charObj);
    const ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)));  // 4015c098

    bool shallow = true;                     // 4015c0ac delay slot
    if (charClass->waterIn != 0) {           // 4015c0a4 lb / a8 beq
        const float threshold = 1.1999999f;  // 0x3F999999 (4015c0b4 lui 0x3f99 / b8 ori 0x9999)
        if (threshold < charClass->waterDepth) {
            shallow = false;  // 4015c0c8
        }
    }
    return shallow;  // 4015c0dc daddu v0,a0
}

// Exact port of AI_CheckHorseParent (RETAIL GAMECORE 0x4019A580)
// UPGRADED: mods -- AI_CheckHorseParent is hookable
// RETAIL-ONLY at 0x4019A580.  Absent from the preview
inline int32_t AI_CheckHorseParent(int32_t objHandle) {
    AOM_MOD_HOOK(AI_CheckHorseParent, objHandle);
    ::manager::LayoutClass* layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))));  // 4019a590
    uint64_t group = ::gamecore::SCRGetFirstObj(
        static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)));  // 4019a5a0 (retail)
    if (group == 0)
        return 0;  // 4019a5ac
    uint64_t parent = static_cast<uint64_t>(
        static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(&layoutClass->geometryPointer)));  // 4019a5b0/b4
    return (parent == group) ? 1 : 0;                                                                     // 4019a5bc
}

// Exact port of SCRConditionHorseParentColAttr (RETAIL GAMECORE 0x4021DF20)
// UPGRADED: coop -- asks for the horse the player rides, whoever owns it
// UPGRADED: mods -- SCRConditionHorseParentColAttr is hookable
// RETAIL-ONLY at 0x4021DF20.  This SETTLES the
//   UNRECOVERABLE: on the R5900 the integer argument registers are $4..$11, so t0/t1 are GPR
//   argument slots 5 and 6 — exactly four integer slots precede the mask. Which parameters
//   occupy those four slots is NOT decidable here (they are never read, and any FP arguments
//   draw from an independent pool, so they leave no GPR trace). CHOICE: four unnamed leading
//   int32_t parameters, so the two real arguments stay in slots 5/6 where the binary reads
//   them; tie-breaker = the sibling SCRConditionSendDamageToCollisionObject2 (preview
//   0x4013a310), which likewise reads a0 AND t0 while taking an FP argument in f13.
inline int SCRConditionHorseParentColAttr(int32_t unreadA0, int32_t unreadA1, int32_t unreadA2, int32_t unreadA3,
                                          uint64_t attrMask, int64_t expectedAttr) {
    AOM_MOD_HOOK(SCRConditionHorseParentColAttr, unreadA0, unreadA1, unreadA2, unreadA3, attrMask, expectedAttr);
    uintptr_t horseObj = ::kernel::platform::coop::riddenHorse(
        static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(static_cast<uint32_t>(
            reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)))));  // 4021df40 gcGlobalVar+0x2b4
    if (horseObj == 0)
        return 0;  // 4021df4c

    ::manager::LayoutClass* layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(horseObj)));  // 4021df54
    if (static_cast<uint32_t>(layoutClass->hasGeometryPointer) == 0) {
        return 0;  // 4021df5c/60
    }

    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(reinterpret_cast<void*>(horseObj)));  // 4021df68
    uint64_t attributes = charClass->parentColAttr;  // 4021df7c ld v0,1680(v1)
    uint64_t masked = attributes & attrMask;         // 4021df80 / 4021df90 and

    if (expectedAttr == -1) {
        return (masked != 0) ? 1 : 0;  // 4021df98 sltu v0,zero,v0
    }
    return (masked == static_cast<uint64_t>(expectedAttr)) ? 1 : 0;  // 4021df8c sltiu
}

}  // namespace gamecore
