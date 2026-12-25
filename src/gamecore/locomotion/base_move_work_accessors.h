#pragma once
#include "../motion/move_ctrl_work_struct.h"

#include "../game_util/game_util_decls.h"
#include "../math/time_float_speed.h"

namespace gamecore {

// --- BaseMoveWork accessors ---
// These operate on a per-character movement work struct.

// Exact port of _getExecBaseMoveWork (PREVIEW GAMECORE 0x401DF500)
// UPGRADED: mods -- _getExecBaseMoveWork is hookable
inline int32_t _getExecBaseMoveWork(const char* moveWork) {
    AOM_MOD_HOOK(_getExecBaseMoveWork, moveWork);
    return reinterpret_cast<const ::gamecore::BaseMoveWork*>(moveWork)->exec;
}

// Exact port of _setExecBaseMoveWork (PREVIEW GAMECORE 0x401DF3E0)
// *(moveWork+4) = value;
inline void setExecBaseMoveWork(char* moveWork, int32_t value) {
    reinterpret_cast<::gamecore::BaseMoveWork*>(moveWork)->exec = value;
}

// Exact port of _getStopCtrlModeBaseMoveWork (PREVIEW GAMECORE 0x401DF3F0).
// UPGRADED: mods -- _getStopCtrlModeBaseMoveWork is hookable
inline int32_t _getStopCtrlModeBaseMoveWork(const char* moveWork) {
    AOM_MOD_HOOK(_getStopCtrlModeBaseMoveWork, moveWork);
    return static_cast<int32_t>(reinterpret_cast<const ::gamecore::BaseMoveWork*>(moveWork)->stopCtrlMode);
}

// Exact port of _setStopCtrlModeBaseMoveWork (PREVIEW GAMECORE 0x401DF3E8).
// UPGRADED: mods -- _setStopCtrlModeBaseMoveWork is hookable
inline void _setStopCtrlModeBaseMoveWork(char* moveWork, int32_t value) {
    AOM_MOD_HOOK(_setStopCtrlModeBaseMoveWork, moveWork, value);
    reinterpret_cast<::gamecore::BaseMoveWork*>(moveWork)->stopCtrlMode = static_cast<std::uint32_t>(value);
}

// Exact port of _setAttainFlagBaseMoveWork (PREVIEW GAMECORE 0x401DF508)
// UPGRADED: mods -- _setAttainFlagBaseMoveWork is hookable
inline void _setAttainFlagBaseMoveWork(int32_t* moveWork, int32_t flag) {
    AOM_MOD_HOOK(_setAttainFlagBaseMoveWork, moveWork, flag);
    reinterpret_cast<::gamecore::BaseMoveWork*>(moveWork)->attainFlag = flag;
}

// Exact port of _setBackVolumeBaseMoveWork (PREVIEW GAMECORE 0x401DF3F8).
// UPGRADED: mods -- _setBackVolumeBaseMoveWork is hookable
inline void _setBackVolumeBaseMoveWork(char* moveWork, int32_t value) {
    AOM_MOD_HOOK(_setBackVolumeBaseMoveWork, moveWork, value);
    reinterpret_cast<::gamecore::BaseMoveWork*>(moveWork)->backVolume = value;
}

// Exact port of _setSlideVolumeBaseMoveWork (PREVIEW GAMECORE 0x401DF400)
// UPGRADED: mods -- _setSlideVolumeBaseMoveWork is hookable
inline void _setSlideVolumeBaseMoveWork(char* moveWork, int32_t value) {
    AOM_MOD_HOOK(_setSlideVolumeBaseMoveWork, moveWork, value);
    reinterpret_cast<::gamecore::BaseMoveWork*>(moveWork)->slideVolume = value;
}

}  // namespace gamecore
