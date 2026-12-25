#pragma once
#include "../gameflow/gameflow_scr_decls.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/character_class_struct.h"
#include "../boot/game_object_status_struct.h"

extern "C" inline float GetWeaponRange();  // GAMECORE 0x401B4A18

namespace gamecore {

// Exact port of gStatGobjDispGflagCls (PREVIEW GAMECORE 0x40116CC8)
// UPGRADED: mods -- gStatGobjDispGflagCls is hookable
// Mirror of gStatGobjDispGflagSet with set/clear roles swapped.
// Stat is dereferenced at 0x40119C14, no null test; early exit only on flagId == 0.
inline void gStatGobjDispGflagCls(intptr_t stat) {
    AOM_MOD_HOOK(gStatGobjDispGflagCls, stat);
    uint32_t flagId = reinterpret_cast<GameObjectStatus*>(stat)->dispFlagId;
    if (flagId == 0)
        return;
    uint32_t objFlags = reinterpret_cast<GameObjectStatus*>(stat)->dispFlagMode;
    if ((objFlags >> 1) & 1) {
        _gameFlagSet(static_cast<int>(flagId));  // inverted: clearing display = setting game flag
    } else {
        _gameFlagCls(flagId);  // normal: clear game flag
    }
}

// Exact port of getSeamlessStageEnv (PREVIEW GAMECORE 0x40121068)

// Exact port of isWeaponTargetReady (RETAIL GAMECORE 0x4017A388)
// also in PREVIEW 0x401713E0
// 0x4022C7A8 is the BOSS object group (gcGlobalVar+0x2B8).
// UPGRADED: mods -- isWeaponTargetReady is hookable
inline int isWeaponTargetReady(void* self) {
    AOM_MOD_HOOK(isWeaponTargetReady, self);
    // 0x4022C7A8 is an ADDRESS (the BOSS object group), not a string key, so it takes
    // SCRGetFirstObj's uint32_t overload like every other call site in the tree.
    const uint64_t target =
        ::gamecore::SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
    if (target == 0)
        return 0;

    // 0x4017a3b4 (a0 = v0 = target, latched in the preceding beq's delay slot; the jal's own
    // slot is a nop) and 0x4017a3c0 (a0 = s1 = self).
    ::manager::LayoutClass* target_work =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(target)));
    ::manager::LayoutClass* self_work = ::manager::GetLayoutClass(static_cast<uint8_t*>(self));

    // lqc2 vf5,0(target_work+0x134) and vf6,0(self_work+0x134); vsub/vmul/vmuladd → dot3 → vsqrt Q
    const float* tp = ::kernel::ps2mem::ps2ptr<const float>(
        static_cast<std::uint32_t>(static_cast<int32_t>(target_work->posPtr.addr)));
    const float* sp_ =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(static_cast<int32_t>(self_work->posPtr.addr)));

    const ::vu0::vec4f d = ::vu0::vsub(::vu0::load(tp), ::vu0::load(sp_));
    float dist = ::vu0::vsqrt(::vu0::dot3(d, d));  // 0x4017a3ec vsqrt Q,vf7w

    if (dist < ::GetWeaponRange())
        return 1;

    uint8_t* state = ::kernel::ps2mem::ps2ptr<uint8_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(self))));
    uint64_t flags = reinterpret_cast<const ::manager::CharacterClass*>(state)->parentColAttr;
    return (flags & 1ULL) ? 1 : 0;
}
}  // namespace gamecore
