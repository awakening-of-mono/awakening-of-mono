#pragma once

#include <cstdint>

// Exact port of getOptionBrightness (PREVIEW GAMECORE 0x4016BAF8), unnamed FUN_4016baf8.
// Name invented: not in the binary
// UPGRADED: mods -- getOptionBrightness is hookable
inline int32_t getOptionBrightness() {
    AOM_MOD_HOOK(getOptionBrightness);
    return ::gamecore::_optionWorkChk(1);
}

// Exact port of getOptionScreenOffsetX (PREVIEW GAMECORE 0x4016BB10), unnamed FUN_4016bb10.
// Name invented: not in the binary
// UPGRADED: mods -- getOptionScreenOffsetX is hookable
inline int32_t getOptionScreenOffsetX() {
    AOM_MOD_HOOK(getOptionScreenOffsetX);
    return ::gamecore::_optionWorkChk(4);
}

// Exact port of getOptionScreenOffsetY (PREVIEW GAMECORE 0x4016BB28), unnamed FUN_4016bb28.
// Name invented: not in the binary
// UPGRADED: mods -- getOptionScreenOffsetY is hookable
inline int32_t getOptionScreenOffsetY() {
    AOM_MOD_HOOK(getOptionScreenOffsetY);
    return ::gamecore::_optionWorkChk(5);
}

// Exact port of getOptionProgressive (PREVIEW GAMECORE 0x4016BB40), unnamed FUN_4016bb40.
// Name invented: not in the binary
// UPGRADED: mods -- getOptionProgressive is hookable
inline int32_t getOptionProgressive() {
    AOM_MOD_HOOK(getOptionProgressive);
    return ::gamecore::_optionWorkChk(6);
}

// Exact port of getOptionScreenWide (PREVIEW GAMECORE 0x4016BB58), unnamed FUN_4016bb58.
// Name invented: not in the binary
// UPGRADED: mods -- getOptionScreenWide is hookable
inline int32_t getOptionScreenWide() {
    AOM_MOD_HOOK(getOptionScreenWide);
    return ::gamecore::_optionWorkChk(2);
}

// Exact port of getOptionVibration (RETAIL GAMECORE 0x40172D00)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BB70 -- vibration is index 17
// UPGRADED: mods -- getOptionVibration is hookable
inline int32_t getOptionVibration() {
    AOM_MOD_HOOK(getOptionVibration);
    return ::gamecore::_optionWorkChk(17);
}

// Exact port of getOptionSightOnRevLR (RETAIL GAMECORE 0x40172D18)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BB88 -- sight-on LR is index 22
// UPGRADED: mods -- getOptionSightOnRevLR is hookable
inline int32_t getOptionSightOnRevLR() {
    AOM_MOD_HOOK(getOptionSightOnRevLR);
    return ::gamecore::_optionWorkChk(22);
}

// Exact port of getOptionSightOnRevUD (RETAIL GAMECORE 0x40172D30)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BBA0 -- sight-on UD is index 21
// UPGRADED: mods -- getOptionSightOnRevUD is hookable
inline int32_t getOptionSightOnRevUD() {
    AOM_MOD_HOOK(getOptionSightOnRevUD);
    return ::gamecore::_optionWorkChk(21);
}

// Exact port of getOptionFreeModeRevLR (RETAIL GAMECORE 0x40172D48)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BBB8 -- free-mode LR is index 19
// UPGRADED: mods -- getOptionFreeModeRevLR is hookable
inline int32_t getOptionFreeModeRevLR() {
    AOM_MOD_HOOK(getOptionFreeModeRevLR);
    return ::gamecore::_optionWorkChk(19);
}

// Exact port of getOptionFreeModeRevUD (RETAIL GAMECORE 0x40172D60)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BBD0 -- free-mode UD is index 18
// UPGRADED: mods -- getOptionFreeModeRevUD is hookable
inline int32_t getOptionFreeModeRevUD() {
    AOM_MOD_HOOK(getOptionFreeModeRevUD);
    return ::gamecore::_optionWorkChk(18);
}

// Exact port of getOptionFreeModeVelRatio (RETAIL GAMECORE 0x40172D78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BBE8 -- the velocity ratio is index 20
// UPGRADED: mods -- getOptionFreeModeVelRatio is hookable
inline int32_t getOptionFreeModeVelRatio() {
    AOM_MOD_HOOK(getOptionFreeModeVelRatio);
    return ::gamecore::_optionWorkChk(20);
}

// Exact port of setOptionBrightness (PREVIEW GAMECORE 0x4016BC00), unnamed FUN_4016bc00.
// Name invented: not in the binary
// UPGRADED: mods -- setOptionBrightness is hookable
inline void setOptionBrightness(int32_t param) {
    AOM_MOD_HOOK(setOptionBrightness, param);
    ::gamecore::_optionWorkSet(1, param);
    *reinterpret_cast<int32_t*>(::manager::getBrightness()) = param;  // sw s0,0(v0)
}

// Exact port of setOptionScreenOffsetX (PREVIEW GAMECORE 0x4016BC38), unnamed FUN_4016bc38.
// Name invented: not in the binary
// UPGRADED: mods -- setOptionScreenOffsetX is hookable
inline void setOptionScreenOffsetX(int32_t param) {
    AOM_MOD_HOOK(setOptionScreenOffsetX, param);
    ::gamecore::_optionWorkSet(4, param);
    ::kernel::getScreenOffsetX() = param;  // sw s0,0(v0)
}

// Exact port of setOptionScreenOffsetY (PREVIEW GAMECORE 0x4016BC70), unnamed FUN_4016bc70.
// Name invented: not in the binary
// UPGRADED: mods -- setOptionScreenOffsetY is hookable
inline void setOptionScreenOffsetY(int32_t param) {
    AOM_MOD_HOOK(setOptionScreenOffsetY, param);
    ::gamecore::_optionWorkSet(5, param);
    ::kernel::getScreenOffsetY() = param;  // sw s0,0(v0)
}

void setAspect();

// Exact port of setOptionScreenWide (RETAIL GAMECORE 0x40172E38)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BD20 -- setAspect instead of set_screen_wide_and_progressive
// UPGRADED: mods -- setOptionScreenWide is hookable
inline void setOptionScreenWide(int32_t param) {
    AOM_MOD_HOOK(setOptionScreenWide, param);
    ::gamecore::_optionWorkSet(2, param);
    ::setAspect();
}

// Exact port of setOptionProgressive (RETAIL GAMECORE 0x40172E58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BCA8 -- setAspect instead of set_screen_wide_and_progressive
// UPGRADED: mods -- setOptionProgressive is hookable
inline void setOptionProgressive(int32_t param) {
    AOM_MOD_HOOK(setOptionProgressive, param);
    ::gamecore::_optionWorkSet(6, param);
    ::setAspect();
}

// Exact port of setOptionVibration (RETAIL GAMECORE 0x40172E78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BD98 -- vibration is index 17
// UPGRADED: mods -- setOptionVibration is hookable
inline void setOptionVibration(int32_t param) {
    AOM_MOD_HOOK(setOptionVibration, param);
    ::gamecore::_optionWorkSet(17, param);
}

// Exact port of setOptionSightOnRevLR (RETAIL GAMECORE 0x40172E98)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BDB8 -- sight-on LR is index 22
// UPGRADED: mods -- setOptionSightOnRevLR is hookable
inline void setOptionSightOnRevLR(int32_t param) {
    AOM_MOD_HOOK(setOptionSightOnRevLR, param);
    ::gamecore::_optionWorkSet(22, param);
    *reinterpret_cast<int32_t*>(::gamecore::getSightOnRevCntrlLR()) = param;
}

// Exact port of setOptionSightOnRevUD (RETAIL GAMECORE 0x40172ED0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BDF0 -- sight-on UD is index 21
// UPGRADED: mods -- setOptionSightOnRevUD is hookable
inline void setOptionSightOnRevUD(int32_t param) {
    AOM_MOD_HOOK(setOptionSightOnRevUD, param);
    ::gamecore::_optionWorkSet(21, param);
    *reinterpret_cast<int32_t*>(::gamecore::getSightOnRevCntrlUD()) = param;
}

// Exact port of setOptionFreeModeRevLR (RETAIL GAMECORE 0x40172F08)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BE28 -- free-mode LR is index 19
// UPGRADED: mods -- setOptionFreeModeRevLR is hookable
inline void setOptionFreeModeRevLR(int32_t param) {
    AOM_MOD_HOOK(setOptionFreeModeRevLR, param);
    ::gamecore::_optionWorkSet(19, param);
    *reinterpret_cast<int32_t*>(::gamecore::getFreeModeRevControlLR()) = param;
}

// Exact port of setOptionFreeModeRevUD (RETAIL GAMECORE 0x40172F40)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BE60 -- free-mode UD is index 18
// UPGRADED: mods -- setOptionFreeModeRevUD is hookable
inline void setOptionFreeModeRevUD(int32_t param) {
    AOM_MOD_HOOK(setOptionFreeModeRevUD, param);
    ::gamecore::_optionWorkSet(18, param);
    *reinterpret_cast<int32_t*>(::gamecore::getFreeModeRevControlUD()) = param;
}

// Exact port of setOptionFreeModeVelRatio (RETAIL GAMECORE 0x40172F78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016BE98 -- the velocity ratio is index 20
// UPGRADED: mods -- setOptionFreeModeVelRatio is hookable
inline void setOptionFreeModeVelRatio(int32_t param) {
    AOM_MOD_HOOK(setOptionFreeModeVelRatio, param);
    ::gamecore::_optionWorkSet(20, param);
    *reinterpret_cast<int32_t*>(::gamecore::getFreeModeRevAngleVelRatio()) = param;
}

// Exact port of getOptionSoundMode (PREVIEW GAMECORE 0x4016BED0), unnamed FUN_4016bed0.
// Name invented: not in the binary
// UPGRADED: mods -- getOptionSoundMode is hookable
inline int32_t getOptionSoundMode() {
    AOM_MOD_HOOK(getOptionSoundMode);
    return ::gamecore::_optionWorkChk(3);
}
