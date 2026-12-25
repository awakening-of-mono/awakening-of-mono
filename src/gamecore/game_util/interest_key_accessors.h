#pragma once
#include "game_util_decls.h"

#define AOM_OPFLOW_EVENT_BITS_PREVIEW (static_cast<std::uintptr_t>(cell::gamecore::opFlag))

// Exact port of opflowOp2Start (PREVIEW GAMECORE 0x4011A8F8)
// UPGRADED: mods -- opflowOp2Start is hookable
inline void opflowOp2Start() {
    AOM_MOD_HOOK(opflowOp2Start);
    uint32_t* flags = reinterpret_cast<uint32_t*>(AOM_OPFLOW_EVENT_BITS_PREVIEW);
    *flags |= 0x0002;  // bit1 OP2-load
}

// Exact port of opflowOp2End (PREVIEW GAMECORE 0x4011A910)
// UPGRADED: mods -- opflowOp2End is hookable
// Sets bit 2, and sets bit 3 from param bit 0.
inline void opflowOp2End(uint32_t param) {
    AOM_MOD_HOOK(opflowOp2End, param);
    uint32_t* flags = reinterpret_cast<uint32_t*>(AOM_OPFLOW_EVENT_BITS_PREVIEW);
    uint32_t val = *flags;
    val |= 0x0004;              // bit2 OP2-end
    val &= 0xfffffff7;          // clear bit3
    val |= ((param & 1) << 3);  // set bit3 from param bit0 (OP2-skip flag)
    *flags = val;
}

// === Simple Global Access Functions (retail) ===

// Exact port of CheckCamFinalizerReady (PREVIEW GAMECORE 0x40110030)
// UPGRADED: mods -- CheckCamFinalizerReady is hookable
inline int32_t CheckCamFinalizerReady() {
    AOM_MOD_HOOK(CheckCamFinalizerReady);
    return camFinalizerReady();
}

// Exact port of setBossInterestKey (PREVIEW GAMECORE 0x401CE2C0)
// frameless leaf
// UPGRADED: mods -- setBossInterestKey is hookable
inline void setBossInterestKey(int32_t key) {
    AOM_MOD_HOOK(setBossInterestKey, key);
    reinterpret_cast<int32_t&>(bossInterestKey()) = key;  // 401ce2c8
}

// Exact port of setInterestKey (PREVIEW GAMECORE 0x401CE2D0)
// UPGRADED: mods -- setInterestKey is hookable
inline void setInterestKey(int32_t key) {
    AOM_MOD_HOOK(setInterestKey, key);
    reinterpret_cast<int32_t&>(interestKey()) = key;
}

// Exact port of getWeakGlowSpeed (PREVIEW GAMECORE 0x401480A8)
// UPGRADED: mods -- getWeakGlowSpeed is hookable
inline void* getWeakGlowSpeed() {
    AOM_MOD_HOOK(getWeakGlowSpeed);
    return reinterpret_cast<void*>(&weakGlowSpeed());
}
