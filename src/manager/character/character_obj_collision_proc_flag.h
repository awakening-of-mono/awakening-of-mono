#include "character_class_struct.h"
inline void FlushCollisionFinder(int32_t* finder);  // MANAGER 0x402A48B0

// Exact port of SetCharacterObjCollisionProcFlag (RETAIL MANAGER 0x40247340)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242ef0 -- character class offsets
// UPGRADED: mods -- setCharacterObjCollisionProcFlag is hookable
inline void setCharacterObjCollisionProcFlag(uint8_t* obj, int flag) {
    AOM_MOD_HOOK(setCharacterObjCollisionProcFlag, obj, flag);
    // 40092f08..24: object kinds 9 and 0x16 carry the character class at +0x90; any other kind
    // leaves s0 = 0 and the flag cell is read and written through page 0.
    ::manager::CharacterClass* const charClassAddr =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(
            (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptCharObj ||
             reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptLwsOrientObj)
                ? static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(obj) +
                                        offsetof(::manager::ScriptCharObj, scriptCharacter20.character70))
                : 0u));
    ::manager::CharacterClass* const charClass = charClassAddr;
    if (charClass->collisionProcFlag != 0 && flag == 0) {
        FlushCollisionFinder(&charClass->collisionFinderCount);  // 40092f3c
    }
    charClass->collisionProcFlag = static_cast<uint8_t>(flag);
}

// Exact port of SetCollisionEdgeLinkDBFinderCollectStatus (PREVIEW MANAGER 0x402A47C0)
// UPGRADED: mods -- SetCollisionEdgeLinkDBFinderCollectStatus is hookable
// UNRECOVERABLE: the C ORDER of the five integer slots (a0,a1,a2,a3,t0) relative to the one
// float slot (f12).  PS2 EABI draws GPR and FP arguments from independent pools, so every
// interleaving of the five integers and the float compiles to byte-identical PS2 code -- the
// binary cannot decide it.  CHOICE, labelled as a choice: the five integer slots in register
// order, then the float LAST.  Tie-breakers, in order: this MANAGER symbol has ZERO call sites
// in src/ (grep: this definition is its only occurrence), so nothing constrains it from below;
// and the only body of this address that DOES have live callers -- ps_SetCollision...
// (player/player_start.h) -- already uses exactly this order, so the tree stays consistent.
inline void SetCollisionEdgeLinkDBFinderCollectStatus(uint32_t* finder, uint32_t a1, uint8_t a2,
                                                      const uint32_t* srcQuad, uint32_t filterCB, float f12) {
    AOM_MOD_HOOK(SetCollisionEdgeLinkDBFinderCollectStatus, finder, a1, a2, srcQuad, filterCB, f12);
    finder[5] = a1;
    std::memcpy(&finder[6], &f12, 4);
    reinterpret_cast<uint8_t*>(finder)[0x12] = a2;
    finder[7] = filterCB;
    // 400F47D0/D8: one 128-bit lq/sq pair, not four words -- but the two ranges do not
    // overlap (+0x00..+0x0F vs +0x12..+0x1F), so the binary's ordering is preserved as written.
    std::memcpy(finder, srcQuad, 16);
}

// Exact port of InitModifiedManager (PREVIEW MANAGER 0x402c1228):
// UPGRADED: mods -- InitModifiedManager is hookable
//   Initializes a modified/dirty tracking manager with size-based byte width.
inline void InitModifiedManager(uint32_t* mgr, int count) {
    AOM_MOD_HOOK(InitModifiedManager, mgr, count);
    mgr[0] = 0;
    mgr[1] = 0;
    if (count != 0) {
        uint32_t byteWidth;
        if (count >= 0x10000) {
            byteWidth = 4;
        } else if (count >= 0x100) {
            byteWidth = 2;
        } else {
            byteWidth = 1;
        }
        mgr[3] = byteWidth;
        // Zero out the buffer at mgr[2]
        uint8_t* buf = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(mgr[2]));
        for (int i = 0; i < count; i++) {
            buf[i] = 0;
        }
    } else {
        mgr[4] = 0;
        mgr[2] = 0;
    }
}

// Exact port of FlushModifiedManager (PREVIEW MANAGER 0x402c1010):
// UPGRADED: mods -- FlushModifiedManager is hookable
//   Flushes modified/dirty tracking by clearing flags in buffer based on byte width.
//   Iterates over mgr[4] array (byte/short/int depending on mgr[3]) and clears
//   corresponding flags in buffer at mgr[2].
inline void FlushModifiedManager(int32_t* mgr) {
    AOM_MOD_HOOK(FlushModifiedManager, mgr);
    int count = mgr[0];
    if (count == 0)
        return;

    int byteWidth = mgr[3];
    uint8_t* buffer = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(mgr[2]));

    if (byteWidth == 2) {
        uint16_t* indices = ::kernel::ps2mem::ps2ptr<uint16_t>(static_cast<std::uint32_t>(mgr[4]));
        for (int i = 0; i < count; i++) {
            buffer[indices[i]] = 0;
        }
    } else if (byteWidth == 1) {
        uint8_t* indices = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(mgr[4]));
        for (int i = 0; i < count; i++) {
            buffer[indices[i]] = 0;
        }
    } else if (byteWidth == 4) {
        int32_t* indices = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(mgr[4]));
        for (int i = 0; i < count; i++) {
            buffer[indices[i]] = 0;
        }
    } else {
        // Error case: invalid byte width.  NOT 0x40309680 (VU microcode blob):
        // `addiu a0,a0,0x9680` @0x402C1114 relocates against sect10 symBase
        // 0x40314740 + addend 0x4F40 = 0x40319680 = "modman:\tclear error:%d\n".
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errModmanClear)));
    }
    mgr[0] = 0;
}

// Exact port of MovieSkipCheck (PREVIEW MANAGER 0x402E4998):
// UPGRADED: mods -- MovieSkipCheck is hookable
inline uint32_t MovieSkipCheck() {
    AOM_MOD_HOOK(MovieSkipCheck);
    return reinterpret_cast<uint32_t&>(movieSkip());
}
