#pragma once

// Exact port of getFogMode (PREVIEW MANAGER 0x4020DD28):
// UPGRADED: mods -- getFogMode is hookable
inline int32_t getFogMode() {
    AOM_MOD_HOOK(getFogMode);
    return cell::manager::fogTargetParams;
}  // sect13 base 0x4031B200 + 0xC8
// Exact port of getFogRate (PREVIEW MANAGER 0x4020DD78):
// UPGRADED: mods -- getFogRate is hookable
inline int32_t getFogRate() {
    AOM_MOD_HOOK(getFogRate);
    return cell::manager::fogRate;
}  // sect13 base 0x4031B200 + 0xDC
// Exact port of getFogOffset (PREVIEW MANAGER 0x4020DD88):
// UPGRADED: mods -- getFogOffset is hookable
inline int32_t getFogOffset() {
    AOM_MOD_HOOK(getFogOffset);
    return cell::manager::fogOffset;
}  // sect13 base 0x4031B200 + 0xE0
// Exact port of getFogColorR (PREVIEW MANAGER 0x4020DDA8):
// UPGRADED: mods -- getFogColorR is hookable
inline uint32_t getFogColorR() {
    AOM_MOD_HOOK(getFogColorR);
    return cell::manager::fogColorR;
}  // sect13 base 0x4031B200 + 0xE4
// Exact port of getFogColorG (PREVIEW MANAGER 0x4020DDB8): the retracted `UNRECOVERABLE:`
// UPGRADED: mods -- getFogColorG is hookable
inline uint32_t getFogColorG() {
    AOM_MOD_HOOK(getFogColorG);
    return cell::manager::fogColorG;
}  // sect13 base 0x4031B200 + 0xE8
// Exact port of getFogColorB (PREVIEW MANAGER 0x4020DDC8):
// UPGRADED: mods -- getFogColorB is hookable
inline uint32_t getFogColorB() {
    AOM_MOD_HOOK(getFogColorB);
    return cell::manager::fogColorB;
}  // sect13 base 0x4031B200 + 0xEC

int32_t GetNowFogColorG();  // real in effects/fs_effect_default.h (0x4020DD08); stub removed (latent ODR)
