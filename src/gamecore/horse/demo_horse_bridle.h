#pragma once
#include "horse_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../stage/stage_layout_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"

namespace gamecore {

// Exact port of demo_brige_resetHorseParent (PREVIEW GAMECORE 0x4012D990)
// UPGRADED: mods -- demo_brige_resetHorseParent is hookable
inline void demo_brige_resetHorseParent() {
    AOM_MOD_HOOK(demo_brige_resetHorseParent);
    // 0x4020926C = gcGlobalVar+0x26C (HORSE group) — reloc-named, see above.
    uint64_t horseObj = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)));
    nico_ResetPlayerHorseRidingControl(horseObj);
}

// Exact port of demo_brige_resetHorseBridle (PREVIEW GAMECORE 0x4012D9B8).
// UPGRADED: mods -- demo_brige_resetHorseBridle is hookable
inline void demo_brige_resetHorseBridle() {
    AOM_MOD_HOOK(demo_brige_resetHorseBridle);
    uint64_t horseObj = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)));  // 4012d9c4
    nico_resetHorseRidingStatusForHorse(                         // 4012d9d4 (tail)
        reinterpret_cast<void*>(static_cast<uintptr_t>(horseObj)));
}

// Exact port of demo_bridge_setHorseBridle (PREVIEW GAMECORE 0x4012D9E0)
// UPGRADED: mods -- demo_bridge_setHorseBridle is hookable
inline void demo_bridge_setHorseBridle() {
    AOM_MOD_HOOK(demo_bridge_setHorseBridle);
    uint64_t horseObj = ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)));  // gcGlobalVar+0x2B4, the HORSE group
    uint64_t playerObj = ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // gcGlobalVar+0x2B0, the PLAYER group

    // two sect=0 DATA imports, the left and right hand focus definitions; each argument is the +8
    // word of the record the import points at.
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    const uint32_t handL = static_cast<uint32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rd32(resolveImport("SkelFocusDef_PLAYER_HAND_A_L")))
            ->focusNode);
    const uint32_t handR = static_cast<uint32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rd32(resolveImport("SkelFocusDef_PLAYER_HAND_A_R")))
            ->focusNode);

    nico_setHorseRidingStatusForHorseIndep(static_cast<uint32_t>(horseObj), playerObj, handL, cell::gamecore::demoBridleHandOfsL, handR,
                                           cell::gamecore::demoBridleHandOfsR);
}

// Exact port of getDebugHorseRoute (PREVIEW GAMECORE 0x4013C340)
// UPGRADED: mods -- getDebugHorseRoute is hookable
static int getDebugHorseRoute() {
    AOM_MOD_HOOK(getDebugHorseRoute);
    return 0;
}

// Exact port of getDebugHorseBikko (PREVIEW GAMECORE 0x4013C348)
// UPGRADED: mods -- getDebugHorseBikko is hookable
static int getDebugHorseBikko() {
    AOM_MOD_HOOK(getDebugHorseBikko);
    return 0;
}

// Exact port of demo_end_setHorseBridle (RETAIL GAMECORE 0x4014EF60)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40149760 -- each rider has its own focus pair, left hand third and right hand fifth; points at .data 0x4022F960 + 0x20*i
// UPGRADED: mods -- demo_end_setHorseBridle is hookable
inline void demo_end_setHorseBridle() {
    AOM_MOD_HOOK(demo_end_setHorseBridle);
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;

    nico_setHorseRidingStatusForHorseIndep(
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_HORSE_B")))->loadedObj,
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_SHARMAN")))->loadedObj,
        static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rd32(resolveImport("SkelFocusDef_Sharman_A_LeftHand")))
                ->focusNode),
        cell::gamecore::endBridleSharmanOfsL,
        static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rd32(resolveImport("SkelFocusDef_Sharman_A_RightHand")))
                ->focusNode),
        cell::gamecore::endBridleSharmanOfsR);
    nico_setHorseRidingStatusForHorseIndep(
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_HORSE_C")))->loadedObj,
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_GUARD_A")))->loadedObj,
        static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rd32(resolveImport("SkelFocusDef_Guard_A_LeftHand")))
                ->focusNode),
        cell::gamecore::endBridleGuardAOfsL,
        static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rd32(resolveImport("SkelFocusDef_Guard_A_RightHand")))
                ->focusNode),
        cell::gamecore::endBridleGuardAOfsR);
    nico_setHorseRidingStatusForHorseIndep(
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_HORSE_D")))->loadedObj,
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_GUARD_B")))->loadedObj,
        static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rd32(resolveImport("SkelFocusDef_Guard_B_LeftHand")))
                ->focusNode),
        cell::gamecore::endBridleGuardBOfsL,
        static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rd32(resolveImport("SkelFocusDef_Guard_B_RightHand")))
                ->focusNode),
        cell::gamecore::endBridleGuardBOfsR);
    nico_setHorseRidingStatusForHorseIndep(
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_HORSE_E")))->loadedObj,
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_GUARD_C")))->loadedObj,
        static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rd32(resolveImport("SkelFocusDef_Guard_C_LeftHand")))
                ->focusNode),
        cell::gamecore::endBridleGuardCOfsL,
        static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rd32(resolveImport("SkelFocusDef_Guard_C_RightHand")))
                ->focusNode),
        cell::gamecore::endBridleGuardCOfsR);
    nico_setHorseRidingStatusForHorseIndep(
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_HORSE_F")))->loadedObj,
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_GUARD_D")))->loadedObj,
        static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rd32(resolveImport("SkelFocusDef_Guard_D_LeftHand")))
                ->focusNode),
        cell::gamecore::endBridleGuardDOfsL,
        static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rd32(resolveImport("SkelFocusDef_Guard_D_RightHand")))
                ->focusNode),
        cell::gamecore::endBridleGuardDOfsR);
    nico_setHorseRidingStatusForHorseIndep(
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_HORSE_G")))->loadedObj,
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_GUARD_E")))->loadedObj,
        static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rd32(resolveImport("SkelFocusDef_Guard_E_LeftHand")))
                ->focusNode),
        cell::gamecore::endBridleGuardEOfsL,
        static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(rd32(resolveImport("SkelFocusDef_Guard_E_RightHand")))
                ->focusNode),
        cell::gamecore::endBridleGuardEOfsR);
}

// Exact port of demo_end_resetHorseBridle (PREVIEW GAMECORE 0x401499F8):
// UPGRADED: mods -- demo_end_resetHorseBridle is hookable
inline void demo_end_resetHorseBridle() {
    AOM_MOD_HOOK(demo_end_resetHorseBridle);
    using ::kernel::xff_import::rd32;

    nico_resetHorseRidingStatusForHorse(reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(
                                        rd32(::kernel::xff_import::resolveImport("GameObject_HORSE_B")))
                                        ->loadedObj)));  // 0x40149A08 jal
    nico_resetHorseRidingStatusForHorse(reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(
                                        rd32(::kernel::xff_import::resolveImport("GameObject_HORSE_C")))
                                        ->loadedObj)));  // 0x40149A18 jal
    nico_resetHorseRidingStatusForHorse(reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(
                                        rd32(::kernel::xff_import::resolveImport("GameObject_HORSE_D")))
                                        ->loadedObj)));  // 0x40149A28 jal
    nico_resetHorseRidingStatusForHorse(reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(
                                        rd32(::kernel::xff_import::resolveImport("GameObject_HORSE_E")))
                                        ->loadedObj)));  // 0x40149A38 jal
    nico_resetHorseRidingStatusForHorse(reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(
                                        rd32(::kernel::xff_import::resolveImport("GameObject_HORSE_F")))
                                        ->loadedObj)));  // 0x40149A48 jal
    nico_resetHorseRidingStatusForHorse(reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(
                                        rd32(::kernel::xff_import::resolveImport("GameObject_HORSE_G")))
                                        ->loadedObj)));  // 0x40149A60 tail j
}

}  // namespace gamecore
