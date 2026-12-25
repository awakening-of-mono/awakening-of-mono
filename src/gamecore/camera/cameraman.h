#pragma once
#include "camera_decls.h"
#include "../../kernel/memory/ps2_memory.h"
#include "cameraman_struct.h"

inline void constructor_game_camera(int32_t* gameCam, void* scriptCtx);

// This fragment opens no namespace; all bodies are at GLOBAL scope.
// Cross-file callees live in `namespace gamecore`, qualified as `::gamecore::...`.

// Exact port of set_camera_mode (PREVIEW GAMECORE 0x401C52A0):
// UPGRADED: mods -- set_camera_mode is hookable
//   Sets the camera mode at offset +4.
inline void set_camera_mode(char* camWork, int32_t mode) {
    AOM_MOD_HOOK(set_camera_mode, camWork, mode);
    reinterpret_cast<::gamecore::Cameraman*>(camWork)->cameraMode = mode;
}

// Exact port of get_cur_camera_mode (PREVIEW GAMECORE 0x401C52A8):
// UPGRADED: mods -- get_cur_camera_mode is hookable
//   Returns the current camera mode from offset +4.
inline int32_t get_cur_camera_mode(const char* camWork) {
    AOM_MOD_HOOK(get_cur_camera_mode, camWork);
    return reinterpret_cast<const ::gamecore::Cameraman*>(camWork)->cameraMode;
}

// Exact port of get_camera_mode_name (RETAIL GAMECORE 0x401E3990)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C52B0 -- retail names mode 7 ("horizontal rotation")
// UPGRADED: mods -- get_camera_mode_name is hookable
// Nine names with EUC-JP debug strings (GAMECORE .rodata 0x40233858..0x40233968); the range test
// reproduces the bnel-chained compare.
inline const char* get_camera_mode_name(int32_t mode) {
    AOM_MOD_HOOK(get_camera_mode_name, mode);
    static const char* modeNames[] = {
        // 26 bytes -- "teppe- camera (1-con R control)"
        "\xa4\xc6\xa4\xc3\xa4\xda\xa1\xbc\xa5\xab\xa5\xe1\xa5\xe9"
        "(1\xa5\xb3\xa5\xf3"
        "R\xc0\xa9\xb8\xe6"
        ")",
        // 26 bytes -- "fixed teppe camera (1-con R control)"
        "\xb8\xc7\xc4\xea\xa4\xc6\xa4\xda\xa5\xab\xa5\xe1\xa5\xe9"
        "(1\xa5\xb3\xa5\xf3"
        "R\xc0\xa9\xb8\xe6"
        ")",
        // 27 bytes -- "global move (2-con LR control)"
        "\xa5\xb0\xa5\xed\xa1\xbc\xa5\xd0\xa5\xeb\xb0\xdc\xc6\xb0"
        "(2\xa5\xb3\xa5\xf3"
        "LR\xc0\xa9\xb8\xe6"
        ")",
        // 32 bytes -- "debug follow (1-con R / 2-con LR control)"
        "\xa5\xc7\xa5\xd0\xa5\xc3\xa5\xb0\xc4\xc9\xc8\xf8"
        "(1\xa5\xb3\xa5\xf3"
        "R/2\xa5\xb3\xa5\xf3"
        "LR\xc0\xa9\xb8\xe6"
        ")",
        // 33 bytes -- "debug follow 2 (1-con R / 2-con LR control)"
        "\xa5\xc7\xa5\xd0\xa5\xc3\xa5\xb0\xc4\xc9\xc8\xf8"
        "2(1\xa5\xb3\xa5\xf3"
        "R/2\xa5\xb3\xa5\xf3"
        "LR\xc0\xa9\xb8\xe6"
        ")",
        // 42 bytes -- "fixed-point target follow (1-con R / 2-con LR control)"
        "\xc4\xea\xc5\xc0\xa5\xbf\xa1\xbc\xa5\xb2\xa5\xc3\xa5\xc8\xa5\xd5\xa5\xa9\xa5\xed\xa1\xbc"
        "(1\xa5\xb3\xa5\xf3"
        "R/2\xa5\xb3\xa5\xf3"
        "LR\xc0\xa9\xb8\xe6"
        ")",
        // 31 bytes -- "vertical/horizontal inverted global (2-con LR control)"
        "\xbd\xc4\xb2\xa3\xc8\xbf\xc5\xbe\xa5\xb0\xa5\xed\xa1\xbc\xa5\xd0\xa5\xeb"
        "(2\xa5\xb3\xa5\xf3"
        "LR\xc0\xa9\xb8\xe6"
        ")",
        // 8 bytes -- "horizontal rotation"
        "\xbf\xe5\xca\xbf\xb2\xf3\xc5\xbe",
        // 14 bytes -- "unnamed camera"  (the default arm)
        "\xcc\xbe\xc1\xb0\xc9\xd4\xcc\xc0\xa5\xab\xa5\xe1\xa5\xe9"};
    if (mode >= 0 && mode <= 7) {
        return modeNames[mode];
    }
    return modeNames[8];
}

// Exact port of get_camera_target_group (PREVIEW GAMECORE 0x401C5360):
// UPGRADED: mods -- get_camera_target_group is hookable
//   Returns the camera target collision group.
//   *(cameraman + 8)
inline int32_t get_camera_target_group(const char* cameraman) {
    AOM_MOD_HOOK(get_camera_target_group, cameraman);
    return reinterpret_cast<const ::gamecore::Cameraman*>(cameraman)->targetGroup;
}

// Exact port of get_camera_move_collision_group (PREVIEW GAMECORE 0x401C5368):
// UPGRADED: mods -- get_camera_move_collision_group is hookable
//   Returns the camera movement collision group from the cameraman struct.
//   cameraman + 0xc = move collision group ID
inline int32_t get_camera_move_collision_group(const char* cameraman) {
    AOM_MOD_HOOK(get_camera_move_collision_group, cameraman);
    return reinterpret_cast<const ::gamecore::Cameraman*>(cameraman)->moveCollisionGroup;
}

// Exact port of get_camera_visible_collision_group (PREVIEW GAMECORE 0x401C5370):
// UPGRADED: mods -- get_camera_visible_collision_group is hookable
//   Returns the camera visibility collision group from the cameraman struct.
//   cameraman + 0x10 = visible collision group ID
inline int32_t get_camera_visible_collision_group(const char* cameraman) {
    AOM_MOD_HOOK(get_camera_visible_collision_group, cameraman);
    return reinterpret_cast<const ::gamecore::Cameraman*>(cameraman)->visibleCollisionGroup;
}

// Exact port of get_player_collision_group_cameraman (PREVIEW GAMECORE 0x401C5378):
// UPGRADED: mods -- get_player_collision_group_cameraman is hookable
//   Returns the player collision group from cameraman.
//   *(cameramanRaw + 0x14)
inline int32_t get_player_collision_group_cameraman(const char* cameramanRaw) {
    AOM_MOD_HOOK(get_player_collision_group_cameraman, cameramanRaw);
    const ::gamecore::Cameraman* const cameraman = reinterpret_cast<const ::gamecore::Cameraman*>(cameramanRaw);
    return cameraman->playerCollisionGroup;
}

// Exact port of get_lws_animation_collision_group_cameraman (PREVIEW GAMECORE 0x401C5380):
// UPGRADED: mods -- get_lws_animation_collision_group_cameraman is hookable
//   Returns the LWS animation collision group from cameraman.
//   *(cameraman + 0x14) - same offset as player collision group
inline int32_t get_lws_animation_collision_group_cameraman(const char* cameraman) {
    AOM_MOD_HOOK(get_lws_animation_collision_group_cameraman, cameraman);
    return reinterpret_cast<const ::gamecore::Cameraman*>(cameraman)->playerCollisionGroup;
}

// Exact port of get_game_camera_WV_matrix (RETAIL GAMECORE 0x401E3A90)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C5398 -- cameraman WV matrix +0x37E0 -> +0x37D0
// UPGRADED: mods -- get_game_camera_WV_matrix is hookable
// The argument is the CAMERAMAN (+0x37D0 is past the 0x37A0-byte game camera).
inline char* get_game_camera_WV_matrix(char* gameCamRaw) {
    AOM_MOD_HOOK(get_game_camera_WV_matrix, gameCamRaw);
    ::gamecore::Cameraman* const gameCam = reinterpret_cast<::gamecore::Cameraman*>(gameCamRaw);
    return reinterpret_cast<char*>(gameCam->wvMatrix);
}

// Exact port of is_game_camera_mode_now (PREVIEW GAMECORE 0x401C53A0):
// UPGRADED: mods -- is_game_camera_mode_now is hookable
//   Returns true if camera mode is 0 or 1 (mode < 2).
inline bool is_game_camera_mode_now(const char* camWork) {
    AOM_MOD_HOOK(is_game_camera_mode_now, camWork);
    uint32_t mode = static_cast<uint32_t>(reinterpret_cast<const ::gamecore::Cameraman*>(camWork)->cameraMode);
    return mode < 2;
}

// Exact port of is_camera_target_debug_move (PREVIEW GAMECORE 0x401C53C8):
// UPGRADED: mods -- is_camera_target_debug_move is hookable
inline int32_t is_camera_target_debug_move() {
    AOM_MOD_HOOK(is_camera_target_debug_move);
    return 0;
}

// Exact port of change_camera_target (PREVIEW GAMECORE 0x401C53D0):
// UPGRADED: mods -- change_camera_target is hookable
//   Changes the camera target object.
//   Returns 1 if target was set, 0 if newTarget was null.
inline int32_t change_camera_target(char* cameraman, int32_t newTarget) {
    AOM_MOD_HOOK(change_camera_target, cameraman, newTarget);
    if (newTarget != 0) {
        reinterpret_cast<::gamecore::Cameraman*>(cameraman)->curCameraTarget = newTarget;
        return 1;
    }
    return 0;
}

// Exact port of change_to_player_camera_target (PREVIEW GAMECORE 0x401C53F0)
// UPGRADED: mods -- change_to_player_camera_target is hookable
// The not-found path returns the callee's v0 (0): `beql v1,zero` skips the `addiu v0,zero,1`.
inline bool change_to_player_camera_target(char* cameraman) {
    AOM_MOD_HOOK(change_to_player_camera_target, cameraman);
    int32_t player = ::DebugFindPlayer(reinterpret_cast<::gamecore::Cameraman*>(cameraman)->targetGroup);  // 0x401C5400
    if (player != 0) {
        reinterpret_cast<::gamecore::Cameraman*>(cameraman)->curCameraTarget = player;  // 0x401C5414
        return true;
    }
    return false;
}

namespace manager {
std::uint8_t* get_camera_position(std::uint8_t* cameraObj);      // 0x402DBA38, camObj+0x1E0
std::uint8_t* get_camera_direction(std::uint8_t* cameraObj);     // 0x402DBA40, camObj+0x1F0
std::uint8_t* get_camera_up_direction(std::uint8_t* cameraObj);  // 0x402DBA48, camObj+0x200
std::int32_t get_clip_screen(std::uint8_t* base);                // 0x402DBA58, *(int32*)(b+592)
float get_view_angle(const std::uint8_t* obj);                   // 0x402DCDF0, *(float*)(o+0xC)
}

// Exact port of get_camera_parameter_cameraman (PREVIEW GAMECORE 0x401C5528)
// UPGRADED: mods -- get_camera_parameter_cameraman is hookable
// THIRTY-SEVEN instructions
inline void get_camera_parameter_cameraman(float* posOut, float* lookAtOut, float* upOut, float* viewAngleOut,
                                           void* cameraman) {
    AOM_MOD_HOOK(get_camera_parameter_cameraman, posOut, lookAtOut, upOut, viewAngleOut, cameraman);
    const std::uint32_t* camSlot = static_cast<const std::uint32_t*>(cameraman);

    std::uint8_t* camObj = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(camSlot[0]));  // 401c553c
    std::memcpy(posOut, ::manager::get_camera_position(camObj), 16);                                  // 401c5558/60/64

    camObj = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(camSlot[0]));  // 401c556c
    std::memcpy(lookAtOut, ::manager::get_camera_direction(camObj), 16);                // 401c5568/70/74

    camObj = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(camSlot[0]));  // 401c557c
    std::memcpy(upOut, ::manager::get_camera_up_direction(camObj), 16);                 // 401c5578/80/84

    camObj = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(camSlot[0]));  // 401c558c
    const std::int32_t clip = ::manager::get_clip_screen(camObj);                       // 401c5588
    *viewAngleOut = ::manager::get_view_angle(                                          // 401c5590 / 401c5598
        ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(clip)));
}

inline void flush_game_camera(char* gameCam);

// Exact port of check_free_cameraman (RETAIL GAMECORE 0x401E3CB8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C55C0 -- the camera object word goes to isysRequestDeleteObj
// UPGRADED: mods -- check_free_cameraman is hookable
inline void check_free_cameraman(int32_t* cameraman) {
    AOM_MOD_HOOK(check_free_cameraman, cameraman);
    using ::kernel::ps2mem::ps2ptr;
    if (*reinterpret_cast<const std::uint32_t*>(cameraman) == 0)
        return;
    ::kernel::isysRequestDeleteObj(*ps2ptr<std::int32_t>(static_cast<std::uint32_t>(*cameraman)));  // lw a0,0(a0)
    flush_game_camera(ps2ptr<char>(static_cast<std::uint32_t>(*cameraman)) + 0x20);
    ::kernel::iosFree(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(*cameraman)));
    *cameraman = 0;
}

// Exact port of get_cameraman (PREVIEW GAMECORE 0x401C58E8)
// UPGRADED: mods -- get_cameraman is hookable
inline void* get_cameraman(int32_t index) {
    AOM_MOD_HOOK(get_cameraman, index);
    const std::uint32_t* const cameramen = &cameramanTable();
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(cameramen[index]));  // 401c590c
}

// Exact port of get_cameraman_camera_obj (PREVIEW GAMECORE 0x401C5920)
// UPGRADED: mods -- get_cameraman_camera_obj is hookable
inline void* get_cameraman_camera_obj(int32_t index) {
    AOM_MOD_HOOK(get_cameraman_camera_obj, index);
    const std::uint32_t* const cameramen =
        &cameramanTable();
    const std::uint32_t cm = cameramen[index];  // 401c5944
    return reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(*::kernel::ps2mem::ps2ptr<std::uint32_t>(cm)));  // 401c5298
}

// Exact port of get_main_cameraman_id (PREVIEW GAMECORE 0x401C59D8):
// UPGRADED: mods -- get_main_cameraman_id is hookable
//   Returns the index/ID of the main cameraman.
inline int32_t get_main_cameraman_id() {
    AOM_MOD_HOOK(get_main_cameraman_id);
    return cameramanManagerAddr();  // 401c59e0
}

// Exact port of is_main_cameraman_exist (PREVIEW GAMECORE 0x401C59E8):
// UPGRADED: mods -- is_main_cameraman_exist is hookable
//   Returns true if a main cameraman exists (index != -1).
inline bool is_main_cameraman_exist() {
    AOM_MOD_HOOK(is_main_cameraman_exist);
    return cameramanManagerAddr() !=
           -1;  // 401c59ec
}

// Exact port of get_total_cameraman (PREVIEW GAMECORE 0x401C5A00):
// UPGRADED: mods -- get_total_cameraman is hookable
//   Returns the total number of active cameramen.
inline uint32_t get_total_cameraman() {
    AOM_MOD_HOOK(get_total_cameraman);
    return totalCameraman();  // 401c5a08
}

// Exact port of get_max_cameraman (PREVIEW GAMECORE 0x401C5A10):
// UPGRADED: mods -- get_max_cameraman is hookable
//   Returns the maximum number of cameramen (hardcoded 5).
inline int32_t get_max_cameraman() {
    AOM_MOD_HOOK(get_max_cameraman);
    return 5;
}
