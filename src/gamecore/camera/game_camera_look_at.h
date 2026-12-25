#ifndef AOM_PLAYER_REROUTE_SHIMS_WAVE6_RE_H
#define AOM_PLAYER_REROUTE_SHIMS_WAVE6_RE_H

#include <cstdint>
#include <cstring>  // std::memcpy (get_base_pitch float bit-reinterpret)

#include "../motion/chk_motion_list.h"  // gamecore::chkMotionList(int,int) inline (0x4011B218)
#include "../ui/scr_sprite_param.h"     // gamecore::ScrSpriteParamSetup/End inlines (0x401A7148/80)

namespace kernel {
int isysGetThisSubThread();                       // (0x40012xxx; returns EE-addr int)
std::uint32_t MakeStrHashValue(const char* str);  // (0x4001E1C8; name hash)
}
namespace gamecore {
// get_main_cameraman inline body is in cameraman_manager.h (in this TU via
// gamecore.h); re-declared so the extern-C forwarder below sees it.
void* get_main_cameraman();  // cameraman_manager.h:149 (0x401C5898)
}

extern "C" {

// Exact port of get_look_at_position_game_camera (RETAIL GAMECORE 0x401EBBD8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CDB98 -- the look-at quad is gameCam+0x13E0 (control block +0x70)
// UPGRADED: mods -- get_look_at_position_game_camera is hookable
std::int64_t get_look_at_position_game_camera(std::uint8_t* outQuad, std::uint32_t cam) {
    AOM_MOD_HOOK(get_look_at_position_game_camera, outQuad, cam);
    const std::uint8_t* src = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(cam)) + 0x13E0;
    std::memcpy(outQuad, src, 16);
    std::int32_t low;
    std::memcpy(&low, src, 4);  // v0 = quad low word
    return static_cast<std::int64_t>(low);
}

}  // extern "C"

// Exact port of get_game_camera (PREVIEW GAMECORE 0x401C5388) -- `jr ra` / `addiu v0,a0,32` in the delay slot.
// UPGRADED: mods -- get_game_camera is hookable
void* get_game_camera(void* cameraman) {
    AOM_MOD_HOOK(get_game_camera, cameraman);
    return static_cast<char*>(cameraman) + 0x20;
}

#endif  // AOM_PLAYER_REROUTE_SHIMS_WAVE6_RE_H
