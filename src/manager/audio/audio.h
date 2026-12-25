#pragma once

#include <cstdint>

namespace manager {

// --- Text/Font System Ports ---

// --- Sound Effect Ports ---

constexpr int ADPCM_FLAGS_OFFSET = 0x74e0;
constexpr int ADPCM_PLAY_PARAM = 0x74f0;
constexpr int ADPCM_VOL_LEFT = 0x74f4;
constexpr int ADPCM_VOL_RIGHT = 0x74fc;
constexpr int ADPCM_GAME_PAUSE = 0x9be4;  // global pause flag

// adpcmGamePause: global_0x9be4 = val
// adpcmPlay: sets play param and flag bit 1

namespace SoundEffect {
constexpr int SE_TYPE_NORMAL = 0;  // sePlay: normal sound
constexpr int SE_TYPE_SYSTEM = 1;  // sePlaySystemSound: UI/system
constexpr int SE_TYPE_STAGE = 2;   // sePlayStageEnv: environment

// Sound handle offsets
constexpr int SE_VOLUME = 0x18;        // seSetVol stores volume here
constexpr int SE_ENV_PARAM = 0x3c;     // sePlayStageEnv stores param here
constexpr int SE_KILL_FLAG = 0x40;     // 0 = stop playback
constexpr int SE_RESOURCE_PTR = 0x44;  // pointer to sound resource data

// 3D sound position globals (from sePlay3D)
constexpr int SE_3D_POS_X = 0x8e90;  // global: 3D sound position X
constexpr int SE_3D_POS_Y = 0x8e94;  // global: 3D sound position Y
constexpr int SE_3D_POS_Z = 0x8e98;  // global: 3D sound position Z

// 3D sound callback (from sePlay3D)
constexpr int SE_3D_CALLBACK = 0x9e5c;  // global: function pointer for 3D sound post-play
}

}  // namespace manager

#include "adpcm_channel_control.h"
#include "../render/kprintf_context.h"
#include "se_bd_file.h"
// === end transitional wrapper ===
