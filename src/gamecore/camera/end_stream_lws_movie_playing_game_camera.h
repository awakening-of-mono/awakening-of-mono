#pragma once

#include "game_camera_struct.h"
#include <cstdint>

// Exact port of end_stream_lws_movie_playing_game_camera (RETAIL GAMECORE 0x401EBF58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDF00 -- game-camera word +0x3584 -> +0x3574
// UPGRADED: mods -- end_stream_lws_movie_playing_game_camera is hookable
inline void end_stream_lws_movie_playing_game_camera(char* gameCam) {
    AOM_MOD_HOOK(end_stream_lws_movie_playing_game_camera, gameCam);
    reinterpret_cast<::gamecore::GameCamera*>(gameCam)->lwsMovie.streamMoviePlaying = 0;
}
