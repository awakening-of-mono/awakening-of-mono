#pragma once
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../scr_functions_decls.h"
#include "../../audio/bgm_slot_struct.h"

namespace gamecore {

// gRam40100210 ("0x40100000 + 0x210") and iRam00000000 ("global at address 0") went with that
// body -- both are bare-module-base spellings, and nothing here referenced them any more.

// Exact port of SCRFuncSoundSetDepth (PREVIEW GAMECORE 0x402087C0):
// UPGRADED: mods -- SCRFuncSoundSetDepth is hookable
//   The BODY IS EMPTY IN THE BINARY -- `jr ra` + `nop`, with the next function's
//   `addiu sp,sp,-16` at 0x402087C8.  A faithful port of a no-op, not an unfinished one.
inline void SCRFuncSoundSetDepth(void) {
    AOM_MOD_HOOK(SCRFuncSoundSetDepth);
    return;
}

// Exact port of SCRFuncSoundPlay (RETAIL GAMECORE 0x4022BCA8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40208918 -- the handle goes to the slot's hook argument +0x30 (preview +0x34)
// UPGRADED: mods -- SCRFuncSoundPlay is hookable
inline void SCRFuncSoundPlay(uint32_t* bgmRef) {
    AOM_MOD_HOOK(SCRFuncSoundPlay, bgmRef);
    uint32_t encoded = *bgmRef;
    uint32_t offset = encoded & ::kernel::ps2mem::kBackRefOffsetMask;
    uint32_t resolved = 0;

    if (offset != 0) {
        resolved = *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(bgmRef) - offset);
    }

    if (resolved == 0 || resolved == DldSysUndefSymbol) {
        resolved = 0;
    } else {
        uint32_t index = (encoded >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        uint32_t base = static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(resolved))->dataAdrs);
        uint32_t stride = static_cast<std::uint32_t>(
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(resolved))
                ->type->recordSize);
        resolved = base + index * stride;
    }

    uint32_t handle = bgmAutoStart(
        resolved, 0, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::stopBgmAndReturn), 0);
    ::kernel::ps2mem::ps2ptr<::gamecore::BgmSlot>(handle)->hookArg = handle;  // 4022bd24
}

void ColCont2_EventAttrReset(int32_t colCont2Ptr);

inline int getSScriptWork();
inline int getPlayerColCont2(uint32_t param);
// Exact port of SCRFuncSoundResetPlayerAttrInfo (RETAIL GAMECORE 0x4022BB28):
// UPGRADED: mods -- SCRFuncSoundResetPlayerAttrInfo is hookable
//   Chains three calls: getSScriptWork() -> deref result -> getPlayerColCont2(*result)
//   -> tail-call ColCont2_EventAttrReset(result2).
inline void SCRFuncSoundResetPlayerAttrInfo() {
    AOM_MOD_HOOK(SCRFuncSoundResetPlayerAttrInfo);

    void* result1 = reinterpret_cast<void*>(static_cast<intptr_t>(getSScriptWork()));
    void* result2 = reinterpret_cast<void*>(static_cast<intptr_t>(
        getPlayerColCont2(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(*(void**)result1)))));
    ColCont2_EventAttrReset(static_cast<int32_t>(reinterpret_cast<intptr_t>(result2)));
}

inline int getSScriptWork();
// Exact port of SCREventFuncSetGripDamage (RETAIL GAMECORE 0x4022BAF0)
// UPGRADED: mods -- SCREventFuncSetGripDamage is hookable
inline void SCREventFuncSetGripDamage(float damage) {
    AOM_MOD_HOOK(SCREventFuncSetGripDamage, damage);
    // sibling above uses, whose one body is
    // script/scr_chara_cmds.h `inline int getSScriptWork()`.
    // ⚠ was `void*` until 2026-09-05: see the sibling's note.

    void* scriptWork = reinterpret_cast<void*>(  // 4022bafc
        static_cast<intptr_t>(getSScriptWork()));
    const float dt = gcGlobal()->gameDelta;
    const uint32_t objId = *reinterpret_cast<uint32_t*>(scriptWork);  // 4022bb0c
    player_SetGripDamage(damage * dt, objId);                         // 4022bb10 / 4022bb1c
}
}  // namespace gamecore
