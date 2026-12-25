#pragma once
#include "bgm_channel_struct.h"

#include <cstdint>
#include "bgm.h"  // bgmGetSeq (0x4012CC98) -- called by scriptNormalHook below
#include "bgm_slot_struct.h"

namespace gamecore {

// Exact port of bgmPlay (PREVIEW GAMECORE 0x4012CF98)
// UPGRADED: mods -- bgmPlay is hookable
// UNRECOVERABLE: the position of the float relative to a0.  PS2 EABI draws GPRs and FPRs from
// independent pools, so (vol, work) and (work, vol) compile to identical PS2 code.  CHOICE:
// vol first -- the order this definition already had, and the order every declaration in
// the tree uses.
inline void bgmPlay(float vol, char* bgmWork) {
    AOM_MOD_HOOK(bgmPlay, vol, bgmWork);
    // a0 is 0 when bgmStandby found no free slot; the stores then land in page 0.
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t work = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bgmWork));
    ps2ptr<BgmSlot>(work)->playVol = vol;  // 4012cf9c swc1 f12,12(a0)
    ps2ptr<BgmSlot>(work)->flags |= 1;     // 4012cf98/cfa0/cfa8
}

// Exact port of bgmStop (PREVIEW GAMECORE 0x4012CFB0)
// UPGRADED: mods -- bgmStop is hookable
// UNRECOVERABLE: the position of the float relative to the two integer args. PS2 EABI draws
// GPRs (a0,a1) and FPRs (f12) from independent pools, so (work,callback,fade) and
// (fade,work,callback) compile to identical PS2 code. CHOICE: integers first, matching this
// definition and bgm.h:101 — the tie-breaker is that it is the arg order the canonical body
// and its declaration already carry, so no call site of THIS spelling had to move.
inline void bgmStop(void* bgmStreamPtr, int32_t* callback, float fadeTime) {
    AOM_MOD_HOOK(bgmStop, bgmStreamPtr, callback, fadeTime);
    // a0 is 0 when bgmStandby/bgmAutoStart found no free slot; the stores then land in page 0.
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t stream = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bgmStreamPtr));
    ps2ptr<BgmSlot>(stream)->fadeTime = fadeTime;  // 4012cfb4 (delay slot — unconditional)
    if (callback != nullptr) {
        *callback = 0;  // 4012cfb8 sw zero,0(a1)
    }
    ps2ptr<BgmSlot>(stream)->stopCallback = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(callback));
    ps2ptr<BgmSlot>(stream)->flags |= 4;  // 4012cfc4 ori v0,v0,4
}

// Exact port of bgmChangeVol (PREVIEW GAMECORE 0x4012D038):
// UPGRADED: mods -- bgmChangeVol is hookable
inline void bgmChangeVol(float target, float rate, char* bgmWork) {
    AOM_MOD_HOOK(bgmChangeVol, target, rate, bgmWork);
    BgmSlot* const slot = reinterpret_cast<BgmSlot*>(bgmWork);
    slot->volTarget = target;
    slot->volRate = rate;
    slot->flags |= 2;
}

// Exact port of clearScriptBgmSlots (PREVIEW GAMECORE 0x4012C880), unnamed FUN_4012c880
// Name invented: not in the binary
inline void clearScriptBgmSlots(std::int32_t obj) {
    std::int32_t* slot = &soundScriptCurrent();
    for (std::int32_t n = 1; n >= 0; --n, ++slot) {  // 0x4012C890..0x4012C8B0
        if (*slot == obj)
            *slot = 0;  // 0x4012C894 beql / 0x4012C898 sw zero
    }
    std::int32_t* const cur = &bgmCurrentObj();
    if (*cur == obj)
        *cur = 0;  // 0x4012C8C0 beql / 0x4012C8C4 sw zero
}

// Exact port of clearBossBgmSlots (PREVIEW GAMECORE 0x4012C7A8), unnamed FUN_4012c7a8
// Name invented: not in the binary
// clearScriptBgmSlots's shape on the other pair: sect-11 addend 0x4CA0 -> 0x402146A0/A4, then 0x40209DAC.
inline void clearBossBgmSlots(std::int32_t obj) {
    std::int32_t* slot = &bgmPackageCurrent();
    for (std::int32_t n = 1; n >= 0; --n, ++slot) {  // 0x4012C7B8..0x4012C7D8
        if (*slot == obj)
            *slot = 0;  // 0x4012C7BC beql / 0x4012C7C0 sw zero
    }
    std::int32_t* const cur = &bgmCurrentObj();
    if (*cur == obj)
        *cur = 0;  // 0x4012C7E8 beql / 0x4012C7EC sw zero
}

// Exact port of clearEnvBgmSlot (PREVIEW GAMECORE 0x4012C840), unnamed FUN_4012c840
// Name invented: not in the binary
// The env BGM work cell envBgmAttributeDispatch fills (sect-5 0x4021/-0x6228 -> 0x40209DD8).
inline void clearEnvBgmSlot(std::int32_t obj) {
    std::int32_t* const cur = reinterpret_cast<std::int32_t*>(&envBgmChannel());
    if (obj == *cur)
        *cur = 0;  // 0x4012C84C beql / 0x4012C850 sw zero
}

// Exact port of nopBgmCallback (PREVIEW GAMECORE 0x4012C918), unnamed FUN_4012c918: `jr ra; nop`.
// Name invented: not in the binary
inline void nopBgmCallback(std::int32_t) {}

// Exact port of scriptNormalHook (RETAIL GAMECORE 0x40130950)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012C8D0 -- the next-voice hook only counts the loop
// UPGRADED: mods -- scriptNormalHook is hookable
inline void scriptNormalHook(std::int32_t hookArg) {
    AOM_MOD_HOOK(scriptNormalHook, hookArg);
    ++::kernel::ps2mem::ps2ptr<BgmChannel>(static_cast<std::uint32_t>(hookArg))->loopCount;
}

}  // namespace gamecore

#include "../stage/seamless_stage.h"
// === end transitional wrapper ===
