#pragma once
// Host settings file (no PS2 equivalent): aom_settings.ini in the data location, one "key = value" per
// line. Each key's environment variable (AOM_ + the key in upper case) wins over the file until the
// key is saved during the run; an empty file value means the default. AOM_SETTINGS_FILE names
// another file. Automated runs (AOM_HEADLESS, AOM_HIDDEN_WINDOW) without AOM_SETTINGS_FILE use no
// file, so a gate never reads or writes one.
#include <SDL.h>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <unordered_map>
#include <string>
#include <string_view>
#include <vector>
#include "../../link/data_cells.h"
#include "../memory/heap_link.h"
#include "../memory/ios_malloc_cells.h"
#include "data_location_backend.h"
#include "host_env_backend.h"
namespace kernel {
namespace platform {

struct SettingsBackend {
    struct Key {
        const char* key;
        const char* env;
        const char* comment;  // written above the key in a new file
    };
    static constexpr Key kKeys[] = {
        {"disc_dir", "AOM_DISC_DIR",
         "The folder holding the disc's NICO.DAT and SYSTEM.CNF (a split retail disc's XAB..XAE\n"
         "# parts sit beside NICO.DAT). Empty: the folder the game starts in."},
        {"window_size", "AOM_WINDOW_SIZE",
         "Window size, WxH; the game saves it when the window is resized. Empty: 1280x960."},
        {"render_res", "AOM_RENDER_RES",
         "Render resolution, WxH, scaled to the window (render_scale applies on top). Empty: the window's size."},
        {"supersample", "AOM_SUPERSAMPLE", "2: as render_scale = 200 when render_scale is empty. 1: off. Empty: 1."},
        {"antialiasing", "AOM_ANTIALIASING",
         "fxaa or smaa: polygon edges are smoothed in the finished picture, text and menus included\n"
         "# (FXAA is cheaper and softer; SMAA keeps more detail). Empty: off, as on the PS2."},
        {"autofit", "AOM_AUTOFIT",
         "1: a window wider than 4:3 is filled (the 3D view sees further to the sides). 0: 4:3. Empty: 1."},
        {"hud_position", "AOM_HUD_POSITION",
         "With autofit: how far the corner gauges move toward the window's sides, 0..100 percent.\n"
         "# 0: where the 4:3 picture has them. Empty: 100."},
        {"hud_size", "AOM_HUD_SIZE",
         "The size of the gauges, 50..150 percent, each about its own corner or edge. Empty: 100."},
        {"hide_hud", "AOM_HIDE_HUD", "1: the player's and the colossus's gauges are not drawn during play. Empty: 0."},
        {"smooth_shadows", "AOM_SMOOTH_SHADOWS",
         "1: cast shadows blurred at the host resolution. 0: on the PS2's coarse grids. Empty: 1."},
        {"shadow_follow_sun", "AOM_SHADOW_FOLLOW_SUN",
         "1: a colossus's shadow falls away from the sun, as everyone else's does. 0: straight down, as on\n"
         "# the PS2. Empty: 0."},
        {"shadow_distance_fade", "AOM_SHADOW_DISTANCE_FADE",
         "1: a shadow (a colossus's on itself, Wander's, Agro's) is at full strength where it starts and\n"
         "# grows lighter the further it falls. 0: equally dark wherever it falls, as on the PS2. Empty: 1."},
        {"shadow_fade_distance", "AOM_SHADOW_FADE_DISTANCE",
         "With shadow_distance_fade: how far a colossus's shadow falls before it is at its lightest, as a\n"
         "# fraction of the colossus's height. Empty: 3.54."},
        {"shadow_fade_distance_characters", "AOM_SHADOW_FADE_DISTANCE_CHARACTERS",
         "With shadow_distance_fade: the same for every other shadow (Wander's, Agro's, a cutscene's\n"
         "# characters), as a fraction of its caster's height. Empty: 4.0."},
        {"shadow_fade_floor", "AOM_SHADOW_FADE_FLOOR",
         "With shadow_distance_fade: the strength left past that distance, 0..1. Empty: 0."},
        {"shadow_soft", "AOM_SHADOW_SOFT",
         "1: a shadow keeps its darkness and its edge softens the further it falls from what casts it.\n"
         "# 0: an equally sharp edge everywhere, as on the PS2. Empty: 1."},
        {"shadow_softness", "AOM_SHADOW_SOFTNESS",
         "With shadow_soft: the light's apparent size in degrees, 0.1..10 (the real sun is about 0.5);\n"
         "# larger widens the soft edge faster. Empty: 4.5."},
        {"soft_particles", "AOM_SOFT_PARTICLES",
         "1: fog, cloud and other particle cards fade out where they meet the scene behind them.\n"
         "# 0: cut off in a hard line, as on the PS2. Empty: 1."},
        {"particle_resolution", "AOM_PARTICLE_RESOLUTION",
         "Empty or half: fog, cloud and other particle cards are drawn at half the picture's width and height and\n"
         "# laid over it, for a much smaller cost on the graphics card; their edges against the scenery stay\n"
         "# sharp. full: at the picture's own resolution."},
        {"cape_collision", "AOM_CAPE_COLLISION",
         "1: Wander's cape is kept out of his arms, legs, shoulders and back. 0: it can pass through them,\n"
         "# as on the PS2. Empty: 1."},
        {"hang_sway", "AOM_HANG_SWAY",
         "1: Wander hanging from a ledge, a chain or a colossus sways in the wind and settles as on the PS2,\n"
         "# which ran half as many steps a second. 0: the game's per-step damping and wind at this frame rate,\n"
         "# so he hangs lower in the wind. Empty: 1."},
        {"lying_still", "AOM_LYING_STILL",
         "1: Wander knocked out or dead lies still where he fell. 0: he creeps slowly across the ground,\n"
         "# as on the PS2, twice as fast at this frame rate. Empty: 1."},
        {"shot_flash", "AOM_SHOT_FLASH",
         "1: the glow before the last colossus's shot and the flash after it sit in front of the palm the\n"
         "# shot leaves from, on the shot's line. 0: off the hand, along the forearm, as on the PS2. Empty: 1."},
        {"shadow_man_over_circle", "AOM_SHADOW_MAN_OVER_CIRCLE",
         "1: in the ending, a shadow man rising from the dark circle at his feet is drawn whole over it.\n"
         "# 0: the circle's square cuts him off along its far edge, as on the PS2. Empty: 1."},
        {"roof_wind", "AOM_ROOF_WIND",
         "1: the wind that blows around the last colossus fades out while a roof or an overhang is over\n"
         "# Wander and back in when he leaves it. 0: it blows under them too, as on the PS2. Empty: 1."},
        {"eye_glow", "AOM_EYE_GLOW",
         "1: a colossus's eyes shine whatever the light, with a soft glow around them. 0: lit like its\n"
         "# body, as on the PS2. Empty: 1."},
        {"possessed_eye_glow", "AOM_POSSESSED_EYE_GLOW",
         "1: in the ending, the possessed hero's eyes glow as a colossus's do (eye_glow). 0: lit like the\n"
         "# face, as on the PS2. Empty: 1."},
        {"colossus_fur", "AOM_COLOSSUS_FUR",
         "1: a colossus's fur is drawn in more layers of finer strands. 0: in three, as on the PS2.\n"
         "# Empty: 0."},
        {"smooth_dissolve", "AOM_SMOOTH_DISSOLVE",
         "1: a model fading in or out stays in front of the clouds behind it the whole time. 0: they\n"
         "# cover it until it is half visible, as on the PS2. Empty: 1."},
        {"smooth_depth_haze", "AOM_SMOOTH_DEPTH_HAZE",
         "1: distant scenery fades into the haze evenly with distance. 0: in a few hard steps, as on\n"
         "# the PS2. Empty: 1."},
        {"fog_order_crossfade", "AOM_FOG_ORDER_CROSSFADE",
         "1: when overlapping fog and cloud emitters swap their drawing order, the picture blends\n"
         "# from one order to the other over 24 frames; 2 or more: over that many frames (up to 120).\n"
         "# 0: it changes at once, as on the PS2. Empty: 1."},
        {"particle_lag_smooth", "AOM_PARTICLE_LAG_SMOOTH",
         "1: fog and dust that follow the camera or a character keep their distance from it when a\n"
         "# frame takes longer. 0: they fall behind for that frame and jump back, as on the PS2. Empty: 1."},
        {"fog_order_crossfade_quality", "AOM_FOG_ORDER_CROSSFADE_QUALITY",
         "fast: the crossfade redraws less of the fog and stops sooner, for a much smaller cost on\n"
         "# the graphics card; the blend is nearly the same. Empty or full: the whole blend."},
        {"terrain_detail", "AOM_TERRAIN_DETAIL",
         "How many more rings of ground around Wander use the detailed terrain, 0..4, taken from\n"
         "# the plain rings beyond them (at most 2 + terrain_far; the haze stays where it is).\n"
         "# 0: as on the PS2. Empty: 2."},
        {"terrain_far", "AOM_TERRAIN_FAR",
         "How many more rings of plain ground stream around Wander, 0..4 (about 100 each). They\n"
         "# and the haze move out together. 0: as on the PS2. Empty: 2."},
        {"far_tint", "AOM_FAR_TINT",
         "1: the sun's glare falls on what terrain_far draws past the PS2's reach as it fell on the\n"
         "# PS2's low-detail stand-ins there. 0: it stops at that ground. No effect at terrain_far 0. Empty: 1."},
        {"terrain_fade", "AOM_TERRAIN_FADE",
         "1: ground that terrain_far streams past the PS2's reach fades in as it arrives; 2 or more:\n"
         "# over that many frames (up to 120). 0: it appears at once. Empty: 1."},
        {"scenery_fade", "AOM_SCENERY_FADE",
         "1: scenery that streams in around Wander during play (the arches of the bridge behind the\n"
         "# shrine, ruins, trees) fades in over half a second. 0: it appears at once, as on the PS2. Empty: 1."},
        {"lod_crossfade", "AOM_LOD_CROSSFADE",
         "1: ground and scenery that switch between a detailed and a simple version, or come and go as\n"
         "# Wander travels, blend over half a second. 0: they switch at once, as on the PS2. Empty: 1."},
        {"blur_ps2_res", "AOM_BLUR_PS2_RES",
         "1: the camera blur copies the picture at the PS2's resolution, soft as on the console.\n"
         "# 0: at the window's resolution, where the copies show as sharp outlines. Empty: 1."},
        {"reminiscence_43", "AOM_REMINISCENCE_43",
         "1: Reminiscence Mode shows the original 4:3 picture with bars, whatever autofit says.\n"
         "# 0: it follows autofit like the rest of the game. Empty: 1."},
        {"reminiscence_smooth", "AOM_REMINISCENCE_SMOOTH",
         "1: Reminiscence Mode's film grain is smoothed instead of drawn as blocks. Empty: as on the PS2."},
        {"gameover_images", "AOM_GAMEOVER_IMAGES",
         "1: the game-over screen shows the sharp re-rendered pictures, as wide as the window, when\n"
         "# the disc opens them. 0: the original pictures. Empty: 1."},
        {"motion_blur", "AOM_MOTION_BLUR",
         "1: the picture smears when the camera moves fast, as on the PS2. 0: no motion blur (the\n"
         "# pause map still blurs the paused picture). Empty: 1."},
        {"effects_scale", "AOM_EFFECTS_SCALE",
         "At most this many pixels per PS2 pixel for the picture's offscreen effect buffers (blur,\n"
         "# depth of field, glare, shadows), 1..8: lower is faster at high resolutions and softer.\n"
         "# Empty: the window's own scale."},
        {"texture_filter", "AOM_TEXTURE_FILTER",
         "1: textures keep their detail at the render resolution (the PS2 picks each surface's\n"
         "# texture detail for its own 416 or 448 lines, so at a higher resolution distant ground and\n"
         "# walls blur). 0: as on the PS2. Empty: 0."},
        {"texture_lod_bias", "AOM_TEXTURE_LOD_BIAS",
         "Added to the texture detail level, -4..4: -1 is twice as sharp (and shimmers more), 1 twice\n"
         "# as soft. Empty: 0."},
        {"texture_anisotropy", "AOM_TEXTURE_ANISOTROPY",
         "2, 4, 8 or 16: with texture_filter = 1, ground and walls seen at a slant take up to that many\n"
         "# texture samples a pixel, which calms their shimmer. 0: off. Empty: 0."},
        {"scaled_flicker", "AOM_SCALED_FLICKER",
         "1: the PS2 flicker filter shifts one host pixel. 0: one PS2 line. Empty: 1."},
        {"cam_no_recenter", "AOM_CAM_NO_RECENTER",
         "1: the camera stays where the right stick left it. 0: the game recentres it. Empty: 0."},
        {"cam_turn_with_colossus", "AOM_CAM_TURN_WITH_COLOSSUS",
         "1: while the hero is on a colossus, the camera turns with the colossus's body. 0: as on the PS2.\n"
         "# Empty: 1."},
        {"cam_aim_turns_player", "AOM_CAM_AIM_TURNS_PLAYER",
         "1: drawing the bow or raising the sword aims where the camera looks, up or down too; Wander\n"
         "# turns (on Agro he twists in the saddle and Agro keeps going its way) and the camera stays.\n"
         "# 0: the camera turns round behind Wander, as on the PS2. Empty: 0."},
        {"aim_right_stick", "AOM_AIM_RIGHT_STICK",
         "1: the right stick moves the aim of the bow and the raised sword, and the camera ignores it\n"
         "# meanwhile. 0: the left stick aims, as on the PS2. Empty: 0."},
        {"cam_swap_invert", "AOM_CAM_SWAP_INVERT",
         "1: the camera options' Normal moves the view like a modern game and Reverse like the PS2's\n"
         "# Normal. 0: as on the PS2. Empty: 1."},
        {"mouse_sensitivity", "AOM_MOUSE_SENSITIVITY",
         "How fast the mouse turns the camera; 2 doubles it, 0.5 halves it. Empty: 1."},
        {"mouse_look", "AOM_MOUSE_LOOK",
         "1: the mouse turns the camera by angle, as in PC games (0.06 degrees a count times\n"
         "# mouse_sensitivity). 0: the mouse pushes the right stick and the camera turns as the stick turns it.\n"
         "# Empty: 1."},
        {"keyboard_bindings", "AOM_KEYBOARD_BINDINGS",
         "Keys and mouse buttons for the game's actions, \"action=Key\" separated by \";\" (the Options\n"
         "# menu's Bindings screen writes it). Keys by SDL scancode name, Mouse1..Mouse5, WheelUp,\n"
         "# WheelDown, none. A missing action keeps its default. Empty: the default keys."},
        {"control_style", "AOM_CONTROL_STYLE",
         "The Options menu's Control Style: original, modern or custom. Empty: original."},
        {"control_custom", "AOM_CONTROL_CUSTOM",
         "The Custom Control Style's ten pad buttons, the game's own button numbers in the Bindings\n"
         "# screen's order; the menu writes it. Empty: no Custom set yet."},
        {"touch_controls", "AOM_TOUCH_CONTROLS",
         "Phones and tablets: 1 on-screen controls while no controller is connected, 0 off. Empty: 1."},
        {"touch_vibration", "AOM_TOUCH_VIBRATION",
         "Phones and tablets: 1 a light tick on each press of the on-screen controls, 0 none. Empty: 1."},
        {"touch_size", "AOM_TOUCH_SIZE", "The on-screen controls' size, 70..130 percent. Empty: 100."},
        {"touch_opacity", "AOM_TOUCH_OPACITY", "The on-screen controls' opacity, 10..100 percent. Empty: 50."},
        {"touch_layout", "AOM_TOUCH_LAYOUT",
         "The on-screen controls moved or resized in the Options menu's Edit Layout, which writes it: name,\n"
         "# distance from the left or right edge (L, R), from the top, centre or bottom (T, C, B), size in\n"
         "# percent. Empty: the default layout."},
        {"p2_control_style", "AOM_P2_CONTROL_STYLE",
         "Co-op, player 2 (the Options menu's Controls P2 tab writes the p2_ keys; each empty one takes\n"
         "# player 1's value): Control Style, original, modern or custom."},
        {"p2_control_custom", "AOM_P2_CONTROL_CUSTOM", "Co-op, player 2: the Custom Control Style, as control_custom."},
        {"p2_vibration", "AOM_P2_VIBRATION", "Co-op, player 2: 1 vibration on, 0 off."},
        {"controller_light", "AOM_CONTROLLER_LIGHT",
         "A controller with a light bar shows its player's stamina in the stamina circle's colour, pulsing\n"
         "# faster as it runs low (steady outside play): brightness in percent, 0..100. 0: the controller's\n"
         "# own colour for its player number. The player-number lights always show the player. Empty: 100."},
        {"p2_controller_light", "AOM_P2_CONTROLLER_LIGHT",
         "Co-op, player 2: as controller_light, for player 2's controller. Empty: 100, not player 1's value."},
        {"p2_mouse_sensitivity", "AOM_P2_MOUSE_SENSITIVITY",
         "Co-op, player 2 (when the keyboard and mouse are player 2's): as mouse_sensitivity."},
        {"p2_mouse_look", "AOM_P2_MOUSE_LOOK",
         "Co-op, player 2 (when the keyboard and mouse are player 2's): as mouse_look."},
        {"p2_camera_speed", "AOM_P2_CAMERA_SPEED", "Co-op, player 2: camera speed, 0..16."},
        {"p2_cam_vertical", "AOM_P2_CAM_VERTICAL", "Co-op, player 2: Vertical Camera Control, 0 Normal, 1 Inverted."},
        {"p2_cam_horizontal", "AOM_P2_CAM_HORIZONTAL",
         "Co-op, player 2: Horizontal Camera Control, 0 Normal, 1 Inverted."},
        {"p2_aim_vertical", "AOM_P2_AIM_VERTICAL", "Co-op, player 2: Vertical Aim Control, 0 Normal, 1 Inverted."},
        {"p2_aim_horizontal", "AOM_P2_AIM_HORIZONTAL",
         "Co-op, player 2: Horizontal Aim Control, 0 Normal, 1 Inverted."},
        {"p2_cam_no_recenter", "AOM_P2_CAM_NO_RECENTER", "Co-op, player 2: as cam_no_recenter."},
        {"p2_cam_turn_with_colossus", "AOM_P2_CAM_TURN_WITH_COLOSSUS", "Co-op, player 2: as cam_turn_with_colossus."},
        {"p2_cam_aim_turns_player", "AOM_P2_CAM_AIM_TURNS_PLAYER", "Co-op, player 2: as cam_aim_turns_player."},
        {"p2_aim_right_stick", "AOM_P2_AIM_RIGHT_STICK", "Co-op, player 2: as aim_right_stick."},
        {"mute", "AOM_MUTE", "1: no sound. Empty: 0."},
        {"stage_select_ground", "AOM_STAGE_SELECT_GROUND",
         "1: picking an area in the debug menu's stage select puts Wander on the ground there. 0: at the\n"
         "# area origin's height, as the original debug menu does. Empty: 0."},
        {"debug_tools_warning_accepted", "AOM_DEBUG_TOOLS_WARNING_ACCEPTED",
         "1: the debug tools' first-use warning was accepted and does not show again. Empty: 0."},
        {"debug_hide_unused_ps2", "AOM_DEBUG_HIDE_UNUSED_PS2",
         "1: the debug menu leaves out the PS2 debug rows the port cannot use (no retail cell, or not\n"
         "# mapped). 0: they show greyed. Empty: 1."},
        {"frame_rate", "AOM_FRAME_RATE",
         "The most pictures a second; the game runs at the same speed whatever it says. 30: at most 30,\n"
         "# steady when the graphics card cannot keep 60. 60: one per game frame. match: one per screen\n"
         "# refresh, with in-between pictures (frame_interpolation). unlimited: as match; with vsync = 0,\n"
         "# as many as the graphics card draws.\n"
         "# Empty: match."},
        {"vsync", "AOM_VSYNC",
         "1: each picture waits for the screen's refresh (frame_rate = unlimited then acts as match).\n"
         "# 0: a picture shows as soon as it is ready and may tear; a timer keeps frame_rate. Empty: 1."},
        {"renderer", "AOM_RENDERER",
         "The graphics interface: auto, vulkan, d3d11 (where available) or opengl; applies after a restart.\n"
         "# One that does not start gives way to auto's. auto: d3d11 where available, else vulkan, then\n"
         "# opengl. Empty: auto."},
        {"frame_interpolation", "AOM_FRAME_INTERPOLATION",
         "Debug: 1 with frame_rate 60 or empty acts as frame_rate = match. Empty: 0."},
        {"perf_overlay", "AOM_PERF_OVERLAY",
         "1: a performance overlay in the top-left corner: pictures a second and frame time, the\n"
         "# renderer, the graphics card's frame time and memory, and CPU and RAM use. Empty: 0."},
        {"perf_overlay_scale", "AOM_PERF_OVERLAY_SCALE",
         "The performance overlay's size, 0.5..4 (2: twice as large). Empty: 1."},
        {"display_options", "AOM_DISPLAY_OPTIONS",
         "1: the PS2 option menu's screen-ratio and progressive entries. Empty: 0."},
        {"sprite_remaster", "AOM_SPRITE_REMASTER",
         "1: buttons, windows, gauges and other interface pictures drawn sharp at the host resolution.\n"
         "# 0: the original pictures. Empty: 1."},
        {"text_language", "AOM_TEXT_LANGUAGE",
         "Language of font-drawn text: en, fr, de, it, es or ja. Empty: the game's own\n"
         "# language."},
        {"system_language", "AOM_SYSTEM_LANGUAGE",
         "The PS2 system language the game reads (the PAL menu's first choice): en, fr, de, it, es,\n"
         "# or a PS2 language number 0-7. Empty: en."},
        {"subtitle_size", "AOM_SUBTITLE_SIZE",
         "Size of font-drawn subtitles and Dormin's lines, percent of the original\n"
         "# captions, 40..150; a line too long wraps onto more lines above it. Empty: 90."},
        {"hint_size", "AOM_HINT_SIZE",
         "Size of font-drawn hints and item captions, percent of the original\n"
         "# captions, 40..150. Empty: 100."},
        {"subtitle_font", "AOM_SUBTITLE_FONT",
         "Font of the font-drawn subtitles, captions and the END: macondo, almendra, lato, or the name of a\n"
         "# .ttf, .otf or .ttc file in the fonts folder beside this file (own: the first by name that\n"
         "# loads); Macondo when that file is missing or does not load. Empty: macondo."},
        {"menu_fade", "AOM_MENU_FADE",
         "1: the title menu's lists and the Options screen fade out and in as you enter and leave them.\n"
         "# 0: they change at once, as in the original game. Empty: 1."},
        {"title_exit", "AOM_TITLE_EXIT",
         "1: Back on the title's main list asks whether to exit the game. 0: it does nothing, as in the original\n"
         "# game. Empty: 1."},
        {"menu_mouse_cursor", "AOM_MENU_MOUSE_CURSOR",
         "1: moving the mouse over a menu shows a white pointer in the menus' style, until the controller\n"
         "# or keyboard is used or the mouse rests 5 seconds. 0: the system pointer. Empty: 1."},
        {"button_legends", "AOM_BUTTON_LEGENDS",
         "1: menus and popups show the line of buttons and what they do at the bottom of the screen.\n"
         "# 0: no button legend is drawn anywhere; the buttons work the same. Empty: 1."},
        {"crash_reports", "AOM_CRASH_REPORTS",
         "1: when the game closed unexpectedly or stopped responding, the next start offers to report it. No\n"
         "# report is ever sent by itself. 0: it does not ask. Empty: 1."},
        {"check_updates", "AOM_CHECK_UPDATES",
         "1: at each start the game asks GitHub for the newest version and the title menu says when there is one.\n"
         "# 0: it asks only when Check Now in Options is chosen. Empty: 1."},
        {"prerelease_updates", "AOM_PRERELEASE_UPDATES",
         "1: versions still being tested are offered too. 0: finished versions only. Empty: 0."},
        {"skipped_update", "AOM_SKIPPED_UPDATE",
         "The version Skip This Version was chosen for; the title menu does not mention it. Empty: none."},
        {"texture_pack", "AOM_TEXTURE_PACK",
         "The replacement texture pack: the name of its folder in texture_packs beside the game (a\n"
         "# PCSX2 pack for SCES-53326 works as is), or a full path. Empty: none, the original textures."},
        {"texture_pack_vram", "AOM_TEXTURE_PACK_VRAM",
         "Video memory the texture pack may use, MB; textures past it draw as the originals. Empty: 2048."},
        {"texture_upscale", "AOM_TEXTURE_UPSCALE",
         "Smooths each texture the texture pack does not replace, as it loads: lanczos2 or lanczos4\n"
         "# (soft, the closest to the PS3 remaster's textures) or xbrz2 .. xbrz6 (clean edges, for flat art\n"
         "# and leaves); the number is the scale. Distant surfaces keep their original detail. Empty: off."},
        {"texture_upscale_sprites", "AOM_TEXTURE_UPSCALE_SPRITES",
         "1: texture_upscale also smooths the menus, the HUD and other flat pictures (pictures packed side by\n"
         "# side can bleed into each other at their edges). 0: they stay as they are. Empty: 0."},
        {"gen_mips", "AOM_GEN_MIPS",
         "1: models' textures the game gives no smaller versions get them, and distant surfaces use\n"
         "# them, which calms the speckled shimmer far away (a colossus's skin, Phalanx's air sacs).\n"
         "# Cut-out leaves and grass stay as they are. 0: as on the PS2. Empty: 0."},
        {"player_character", "AOM_PLAYER_CHARACTER",
         "The character you play: wander, or the name of an installed character (mono). The title's\n"
         "# Character menu sets it; edited here, it applies after a restart. Empty: wander."},
        {"character_cache", "AOM_CHARACTER_CACHE",
         "1: the first start builds the installable characters (mono) from the disc in the background,\n"
         "# into characters beside the game; later starts find them there. 0: off. Empty: 1."},
        {"rider_look", "AOM_RIDER_LOOK",
         "skins = 1 only: corrupted: the rider (Wander or Mono) has the look after the last colossus (pale skin,\n"
         "# horns, blue eyes) for the whole game. clean: the look the rider starts with. story: darkens with the hunt.\n"
         "# Applies at the next New Game or Load. Empty: story."},
        {"rider_look_p2", "AOM_RIDER_LOOK_P2",
         "skins = 1, co-op only: player 2's look (story, clean or corrupted, as rider_look) when the two players\n"
         "# play different characters. Player 2's Skins window sets it. Empty: story."},
        {"coop", "AOM_COOP",
         "1: two-player split-screen co-op in every game, from the start (in development). 0: only in a game\n"
         "# started from the title's Co-op. Empty: 0."},
        {"online", "AOM_ONLINE",
         "1: online co-op for up to four players (in development), in every game, from the start, each on a\n"
         "# device of their own. A window at the start hosts or joins a game with codes the players send each other\n"
         "# (Ctrl+O opens it again). The players play in the host's game, which only the host\n"
         "# saves, apart from the one-player saves.\n"
         "# 0: off, and nothing is sent. Empty: 0."},
        {"online_nickname", "AOM_ONLINE_NICKNAME",
         "Online co-op only: the name the other players see, up to 24 letters. Empty: Host or Guest."},
        {"online_item_powers", "AOM_ONLINE_ITEM_POWERS",
         "Online co-op only, and only the host's counts: 1: masks and cloaks have their powers. 0: they only change\n"
         "# how a player looks. The Online co-op window sets it too. Empty: 0."},
        {"online_look", "AOM_ONLINE_LOOK",
         "Online co-op only: your last mask, cloak, horse colour and character (0 Wander, 1 Mono), as four numbers. The\n"
         "# Online co-op window and the pause menu set it. Empty: 0,0,0, and player_character's character."},
        {"online_keep_save", "AOM_ONLINE_KEEP_SAVE",
         "Online co-op only. All play in the host's game, and only the host saves it. 1: when the host saves, this\n"
         "# device keeps a copy, which its player can load later to go on alone or to host. The Online co-op window\n"
         "# sets it too. 0: no copy. Empty: 0."},
        {"online_server", "AOM_ONLINE_SERVER",
         "Online co-op only: the server that tells this device its address on the internet, asked when a code is\n"
         "# made: stun:host:port, or turn:user:password@host:port, a relay for networks that allow no direct\n"
         "# connection. More than one with commas. none: no server, for one network only.\n"
         "# Empty: stun:stun.cloudflare.com:3478."},
        {"online_test", "AOM_ONLINE_TEST",
         "Online co-op on one device: which copy of the game this is, and of how many: 1/4 to 4/4. The copies share the\n"
         "# screen, only the one in front is heard, and those that nobody plays follow the host. Empty: off."},
        {"coop_p1_character", "AOM_COOP_P1_CHARACTER",
         "Co-op only: the character player 1 last chose on the co-op join screen: wander, or the name of an\n"
         "# installed character (mono). Empty: wander."},
        {"coop_p2_character", "AOM_COOP_P2_CHARACTER",
         "Co-op only: the character player 2 last chose on the co-op join screen. Empty: wander."},
        {"coop_colossus_hp", "AOM_COOP_COLOSSUS_HP",
         "Co-op only: how tough the colossi are, in percent of a one-player game, 100..400. Each strike takes\n"
         "# that much longer to wear a weak point down; the weak points stay the same. Empty: 175."},
        {"coop_fruit_regrow_minutes", "AOM_COOP_FRUIT_REGROW_MINUTES",
         "Co-op only: minutes of play after the last fruit of a tree was eaten until the tree bears it again, so\n"
         "# both players can eat from it; it shows the next time the tree comes into view after a trip away or a\n"
         "# load (0: never grows back, as in a one-player game). Empty: 10."},
        {"coop_bleedout_seconds", "AOM_COOP_BLEEDOUT_SECONDS",
         "Co-op only: seconds a downed player can wait for the partner's revive before the game is over,\n"
         "# 0..600 (0: no time limit; the game is over only when both players are down). Empty: 30."},
        {"coop_friendly_fire", "AOM_COOP_FRIENDLY_FIRE",
         "Co-op only: 1: a player's sword and arrows hurt and knock down the other player, as a colossus's blow\n"
         "# does; a hit that empties the life downs that player. 0: they pass through each other. Empty: 1."},
        {"coop_split_render", "AOM_COOP_SPLIT_RENDER",
         "Co-op split screen: full draws both halves every frame; alternate draws one half per frame, each\n"
         "# half showing every other picture (lighter on the graphics card). Empty: full."},
        {"player_markers", "AOM_PLAYER_MARKERS",
         "Co-op only: 1: an arrow in the other player's colour shows where that player is, above the head or at\n"
         "# the edge of the screen pointing that way. 0: no markers. Empty: 1."},
        {"pc_save_ui", "AOM_PC_SAVE_UI",
         "1: the save and load screens speak of save data instead of a memory card (wording,\n"
         "# real free space, save pages). 0: the original screens. Empty: 1."},
        {"save_pages", "AOM_SAVE_PAGES",
         "Save pages (pc_save_ui = 1): left/right on the save and load lists switch between this many\n"
         "# folders of 10 saves, saves/page01 and on, 1..99. Empty: 10."},
        {"save_page", "AOM_SAVE_PAGE", "The save page the save and load screens open on; the game sets it. Empty: 1."},
        {"volume_master", "AOM_VOLUME_MASTER", "Volume of all sound, 0..100 (0: silent). Empty: 100."},
        {"volume_music", "AOM_VOLUME_MUSIC", "Volume of the music, cutscene sound and movies, 0..100. Empty: 100."},
        {"volume_ambience", "AOM_VOLUME_AMBIENCE",
         "Volume of the streamed ambient sound of each area, 0..100. Empty: 100."},
        {"volume_effects", "AOM_VOLUME_EFFECTS", "Volume of the sound effects, 0..100. Empty: 100."},
        {"volume_reverb", "AOM_VOLUME_REVERB", "Volume of the echo added to the sound, 0..100. Empty: 100."},
        {"back_button", "AOM_BACK_BUTTON",
         "The button that goes back in the menus. circle: circle goes back and triangle does what\n"
         "# circle did; gameplay is unchanged. triangle: as on the PAL PS2. Empty: triangle."},
        {"render_scale", "AOM_RENDER_SCALE",
         "The 3D picture's size in percent of the window, 50..200. Below 100 it is drawn smaller and\n"
         "# scaled up (faster, softer); above it is drawn larger and filtered down, which smooths\n"
         "# polygon edges (200: 4x the GPU work). Empty: 100, or 200 when supersample = 2."},
        {"display_mode", "AOM_DISPLAY_MODE",
         "window or fullscreen (the desktop's resolution); F11 and a double-click switch and save it.\n"
         "# Empty: window."},
        {"window_pos", "AOM_WINDOW_POS",
         "Window position, X,Y on the desktop; the game saves it when the window moves. Empty: centred."},
        {"window_pixels", "AOM_WINDOW_PIXELS",
         "Windows: 1 when window_size and window_pos are in the screen's own pixels; the game sets it. Empty:\n"
         "# version 1.0.0 saved them, in units of the desktop's display scaling."},
        {"options_ui", "AOM_OPTIONS_UI",
         "1: the tabbed Options menu with the PC settings. 0: the original Options menu. Empty: 1."},
        {"graphics_preset", "AOM_GRAPHICS_PRESET",
         "The Options menu's graphics preset: 0 Original, 1 Enhanced, 2 Ultra, 3 Custom (the menu sets it).\n"
         "# Empty: 1."},
        {"skip_intro_logo", "AOM_SKIP_INTRO_LOGO",
         "1: the game starts without the publisher screen (options_ui = 1). Empty: 0."},
        {"gallery_classic", "AOM_GALLERY_CLASSIC",
         "1: the title gallery as on the PS2: its own music, and a button that starts a slideshow.\n"
         "# 0: the menu music keeps playing and pictures change only when you press a direction. Empty: 0."},
        {"colossus_records", "AOM_COLOSSUS_RECORDS",
         "1: a Records page, under Extras and in the pause menu, lists each colossus's Time Attack bests\n"
         "# and fight times (kept in aom_records.ini beside this file, AOM_RECORDS_FILE another). 0: off. Empty: 1."},
        {"pause_load", "AOM_PAUSE_LOAD",
         "1: the pause menu has Load, which lists the saves in a window over the paused game (options_ui = 1).\n"
         "# 0: no Load in the pause menu, as on the PS2. Empty: 1."},
        {"boss_rush", "AOM_BOSS_RUSH",
         "1: once the game has been cleared, Extras offers a Boss Rush: the sixteen colossi in a row, in\n"
         "# Normal, Hard or Co-op, its times kept on the Records page. 0: off. Empty: 1."},
        {"ta_any_difficulty", "AOM_TA_ANY_DIFFICULTY",
         "1: praying at an idol in the Shrine of Worship offers its Time Attack in any game, on the difficulty\n"
         "# being played, with no clear needed. 0: only in a game cleared at least once, as on the PS2. Empty: 0."},
        {"achievements", "AOM_ACHIEVEMENTS",
         "1: Achievements: earned in play, shown once by a popup and listed on a page under Extras and in the\n"
         "# pause menu (kept in aom_achievements.ini beside this file). 0: off. Empty: 1."},
        {"item_menu", "AOM_ITEM_MENU",
         "1: the pause Item list is grouped, with one-at-a-time masks and cloaks and a description of each item.\n"
         "# 0: the original list. Empty: 1."},
        {"skins", "AOM_SKINS",
         "1: Agro's coat and the rider's look can be chosen once earned (kept in aom_skins.dat beside\n"
         "# this file); in co-op both horses wear the save's coat. 0: coats only through the held button at New Game and Load, horse 2 white. Empty: 1."},
        {"restored_items", "AOM_RESTORED_ITEMS",
         "1: finishing Boss Rush unlocks the Mask of the Titans (Normal) and the Eye of the Colossus (Hard, both Co-op),\n"
         "# kept in aom_unlocks.ini beside this file, and the strength masks climb 1.2 / 1.3 / 1.5. 0: off. Empty: 1."},
        {"photo_mode", "AOM_PHOTO_MODE",
         "1: Select during play stops the game on its frame and frees the camera to take a picture;\n"
         "# Select again carries on. 0: Select does nothing in play, as on the PS2. Empty: 1."},
        {"photo_mode_coop", "AOM_PHOTO_MODE_COOP",
         "1: photo mode may open in local co-op too (not available yet). 0: not in co-op. Empty: 0."},
        {"photo_album", "AOM_PHOTO_ALBUM",
         "1: Bonus Material's Gallery opens the photo album (the game's pictures and the photos taken),\n"
         "# and the pause menu has Photos. 0: the original Gallery, no Photos in the pause menu. Empty: 1."},
        {"mods_enabled", "AOM_MODS_ENABLED",
         "The mods that load, by id, separated by \",\" (the Mods window writes it). A mod in mods\n"
         "# beside this file stays off until its id is here. Mods can change or break the game. Empty: none."},
        {"developer_mode", "AOM_DEVELOPER_MODE",
         "1: tools for making mods: F12 opens the Mods window, and a mod reloads when one of its scripts\n"
         "# is saved. 0: off. Empty: 0."},
    };

    // Key families: a key starting with one of these is kept (no environment variable, no line in a new file).
    // photo_preset_<n>: photo mode's saved presets (gamecore/ui/photo_panel_backend.h, photoPanel::presets()).
    static constexpr const char* kKeyFamilies[] = {"photo_preset_"};
    static bool inFamily(const std::string& k) {
        for (const char* f : kKeyFamilies)
            if (k.size() > std::strlen(f) && k.compare(0, std::strlen(f), f) == 0)
                return true;
        return false;
    }

    std::string path;  // UTF-8; empty: no file in use
    std::map<std::string, std::string> values;
    std::set<std::string> savedThisRun;  // keys save() set: their value wins over the environment
    // Bumped by every save(). A reader that caches a setting re-reads it when this has moved.
    uint32_t generation = 0;

    static SettingsBackend& get() {
        static SettingsBackend s = [] {
            SettingsBackend b;
            b.load();
            return b;
        }();
        return s;
    }

    static std::string trim(const std::string& s) {
        size_t a = 0, b = s.size();
        while (a < b && std::isspace(static_cast<unsigned char>(s[a])))
            ++a;
        while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1])))
            --b;
        if (b - a >= 2 && s[a] == '"' && s[b - 1] == '"') {
            ++a;
            --b;
        }
        return s.substr(a, b - a);
    }

    // The key of a "key = value" line, or empty for a comment / blank line.
    static std::string lineKey(const std::string& line, std::string* value) {
        const std::string t = trim(line);
        if (t.empty() || t[0] == '#' || t[0] == ';')
            return {};
        const size_t eq = t.find('=');
        if (eq == std::string::npos)
            return {};
        if (value)
            *value = trim(t.substr(eq + 1));
        return trim(t.substr(0, eq));
    }

    void load() {
        if (const char* f = std::getenv("AOM_SETTINGS_FILE"); f && *f) {
            path = dataPathToUtf8(std::filesystem::path(f));
        } else if (std::getenv("AOM_HEADLESS") || std::getenv("AOM_HIDDEN_WINDOW")) {
            return;
        } else {
            path = dataPathToUtf8(dataRoot() / "aom_settings.ini");
        }
        std::ifstream in(dataPathFromUtf8(path.c_str()), std::ios::binary);
        if (!in) {
            writeDefault();
            return;
        }
        std::string line;
        while (std::getline(in, line)) {
            std::string v;
            const std::string k = lineKey(line, &v);
            if (k.empty())
                continue;
            bool known = false;
            for (const Key& key : kKeys)
                known = known || k == key.key;
            known = known || inFamily(k);
            if (!known)
                std::fprintf(stderr, "[settings] %s: unknown key '%s' ignored\n", path.c_str(), k.c_str());
            else if (!v.empty())
                values[k] = v;
        }
        std::fprintf(stderr, "[settings] read %s (%zu value(s))\n", path.c_str(), values.size());
    }

    void writeDefault() const {
        std::ofstream out(dataPathFromUtf8(path.c_str()), std::ios::binary);
        if (!out) {
            std::fprintf(stderr, "[settings] cannot write %s\n", path.c_str());
            return;
        }
        out << "# Awakening of Mono settings: one \"key = value\" per line; \"#\" starts a comment.\n"
               "# AOM_ + the key in upper case (disc_dir -> AOM_DISC_DIR) in the environment wins over\n"
               "# the value here. An empty value means the default. The debug menu saves its changes here.\n";
        for (const Key& k : kKeys)
            out << "\n# " << k.comment << "\n" << k.key << " =\n";
        std::fprintf(stderr, "[settings] wrote the default %s\n", path.c_str());
    }

    // The kKeys index whose env is `env`, or -1.
    static int keyIndex(const char* env) {
        static const std::unordered_map<std::string_view, int> s_index = [] {
            std::unordered_map<std::string_view, int> m;
            for (int i = 0; i < static_cast<int>(std::size(kKeys)); ++i)
                m[kKeys[i].env] = i;
            return m;
        }();
        const auto it = s_index.find(std::string_view(env));
        return it == s_index.end() ? -1 : it->second;
    }

    // The environment variable when set and the key not saved this run, else the file's (or the
    // last save()'s) non-empty value, else nullptr. Kept per thread and key until `generation` or the
    // environment changes, so a writer of `values` bumps `generation`.
    const char* value(const char* env) const {
        const int idx = keyIndex(env);
        if (idx < 0)
            return hostGetEnv(env);
        struct Cached {
            const SettingsBackend* owner = nullptr;
            uint32_t generation = 0, envGeneration = 0;
            const char* v = nullptr;
        };
        thread_local Cached t_cached[std::size(kKeys)];
        Cached& c = t_cached[idx];
        const uint32_t envGeneration = hostEnvGeneration().load(std::memory_order_acquire);
        if (c.owner != this || c.generation != generation || c.envGeneration != envGeneration) {
            const Key& key = kKeys[idx];
            const char* v = hostGetEnv(env);
            if (!v || savedThisRun.count(key.key)) {
                const auto it = values.find(key.key);
                v = it == values.end() ? nullptr : it->second.c_str();
            }
            c = {this, generation, envGeneration, v};
        }
        return c.v;
    }

    // A family key's value (kKeyFamilies), or nullptr.
    const char* familyValue(const std::string& key) const {
        const auto it = values.find(key);
        return it == values.end() ? nullptr : it->second.c_str();
    }

    // Drops the value and every line of `key` from the file.
    void erase(const char* key) { save(key, std::string(), true); }

    // Sets the value for this run, and rewrites the key's line in place (or appends it) when a file
    // is in use, keeping every other line; `drop` removes the key's lines instead.
    void save(const char* key, const std::string& v, bool drop = false) {
        if (v.empty())
            values.erase(key);
        else
            values[key] = v;
        savedThisRun.insert(key);
        ++generation;
        if (path.empty())
            return;
        std::vector<std::string> lines;
        {
            std::ifstream in(dataPathFromUtf8(path.c_str()), std::ios::binary);
            std::string line;
            while (std::getline(in, line))
                lines.push_back(line);
        }
        bool found = false;
        if (drop)
            lines.erase(std::remove_if(lines.begin(), lines.end(),
                                       [key](const std::string& line) { return lineKey(line, nullptr) == key; }),
                        lines.end());
        for (std::string& line : lines) {
            if (lineKey(line, nullptr) == key) {
                line = std::string(key) + " = " + v;
                found = true;
            }
        }
        if (!found && !drop)
            lines.push_back(std::string(key) + " = " + v);
        const std::string tmp = path + ".tmp";
        {
            std::ofstream out(dataPathFromUtf8(tmp.c_str()), std::ios::binary | std::ios::trunc);
            for (const std::string& line : lines)
                out << line << "\n";
            if (!out) {
                std::fprintf(stderr, "[settings] cannot write %s\n", tmp.c_str());
                return;
            }
        }
        std::error_code ec;
        std::filesystem::rename(dataPathFromUtf8(tmp.c_str()), dataPathFromUtf8(path.c_str()), ec);
        if (ec)
            std::fprintf(stderr, "[settings] cannot replace %s: %s\n", path.c_str(), ec.message().c_str());
    }
    void saveFlag(const char* key, bool on) { save(key, on ? "1" : "0"); }
};

inline const char* setting(const char* env) {
    return SettingsBackend::get().value(env);
}

// SettingsBackend::generation: changes whenever save() runs.
inline uint32_t settingsGeneration() {
    return SettingsBackend::get().generation;
}

// motion_blur: 0 turns off graphFrameFinish's camera blur and frame feedback.
// The debug menu changes it in place.
inline bool& motionBlurOn() {
    static bool s = [] {
        const char* v = setting("AOM_MOTION_BLUR");
        return !(v && std::strcmp(v, "0") == 0);
    }();
    return s;
}

// shadow_follow_sun (buildLayoutSortPacket) and shadow_distance_fade (GsPath1Backend::ShadowFade), re-read
// after a save so the Options menu changes them in place.
inline bool& shadowFollowSunOn() {
    static bool s = false;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_SHADOW_FOLLOW_SUN");
        s = v && std::atoi(v) != 0;
    }
    return s;
}
inline bool& shadowDistanceFadeOn() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_SHADOW_DISTANCE_FADE");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}

// cape_collision (gamecore/player/cape_collision_backend.h), re-read after a save so the menus change it in place.
inline bool& capeCollisionOn() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_CAPE_COLLISION");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}

// button_legends (manager/sprite/menu_widgets_backend.h drawLegend), re-read after a save so the menus change it in
// place.
inline bool buttonLegendsOn() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_BUTTON_LEGENDS");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}

// hang_sway (manager/root_dynamics/hang_sway_backend.h), re-read after a save so the menus change it in place.
inline bool& hangSwayOn() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_HANG_SWAY");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}

// lying_still (manager/root_dynamics/lying_still_backend.h), re-read after a save so the menus change it in place.
inline bool& lyingStillOn() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_LYING_STILL");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}

// shot_flash (manager/particle/shot_flash_backend.h), re-read after a save so the menus change it in place.
inline bool& shotFlashOn() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_SHOT_FLASH");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}

// shadow_man_over_circle (manager/render/shadow_man_order_backend.h), re-read after a save so the menus change it in
// place.
inline bool& shadowManOverCircleOn() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_SHADOW_MAN_OVER_CIRCLE");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}

// roof_wind (manager/particle/roof_wind_backend.h), re-read after a save so the menus change it in place.
inline bool& roofWindOn() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_ROOF_WIND");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}

// eye_glow (manager/geometry/eye_glow_backend.h), re-read after a save so the menus change it in place.
inline bool& eyeGlowOn() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_EYE_GLOW");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}

// possessed_eye_glow (manager/geometry/eye_glow_backend.h), re-read after a save so the menus change it in place.
inline bool& possessedEyeGlowOn() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_POSSESSED_EYE_GLOW");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}

// smooth_dissolve (manager/geometry/gs_mesh_backend.h), re-read after a save so the menus change it in place.
inline bool& smoothDissolveOn() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_SMOOTH_DISSOLVE");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}
// particle_lag_smooth (manager/particle/particle_lag_backend.h), re-read when the settings change.
inline bool& particleLagSmoothOn() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_PARTICLE_LAG_SMOOTH");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}

// The co-op session: the title's Co-op game type, from its New Game / Load Game until the title menu starts
// again.
inline bool& coopSession() {
    static bool s = false;
    return s;
}

// online: co-op with the second player on another device (link/bridges/net_puppet.h). Read once at start.
inline bool onlineOn() {
    static const bool s = [] {
        const char* v = setting("AOM_ONLINE");
        return v != nullptr && std::strcmp(v, "1") == 0;
    }();
    return s;
}

// online_test: which of `copies` copies on this device this one is, from 1; 0: the setting is off.
inline int onlineTestCopy(int* copies = nullptr) {
    static int of = 0;
    static const int copy = [] {
        const char* v = setting("AOM_ONLINE_TEST");
        int n = 0;
        return v != nullptr && std::sscanf(v, "%d/%d", &n, &of) == 2 && n >= 1 && n <= of && of <= 4 ? n : 0;
    }();
    if (copies != nullptr)
        *copies = of;
    return copy;
}

// online_item_powers: online, the host lets masks and cloaks keep their powers.
inline bool onlineItemPowers() {
    const char* v = setting("AOM_ONLINE_ITEM_POWERS");
    return v != nullptr && std::strcmp(v, "1") == 0;
}

// online_keep_save: a guest keeps a copy of each save the host makes.
inline bool onlineKeepSave() {
    const char* v = setting("AOM_ONLINE_KEEP_SAVE");
    return v != nullptr && std::strcmp(v, "1") == 0;
}

// coop: two-player split-screen co-op: the co-op session, or the
// setting (read once at start), which forces it on from boot, as online does.
inline bool coopOn() {
    static const bool s = [] {
        const char* v = setting("AOM_COOP");
        return (v != nullptr && std::strcmp(v, "1") == 0) || onlineOn();
    }();
    return s || coopSession();
}

// coop_colossus_hp: the colossi's toughness in co-op, percent of one player's.
inline constexpr int kCoopColossusHpMin = 100, kCoopColossusHpMax = 400, kCoopColossusHpDefault = 175;
inline int coopColossusHpPercent() {
    static const int s = [] {
        const char* v = setting("AOM_COOP_COLOSSUS_HP");
        const int n = (v && *v) ? std::atoi(v) : kCoopColossusHpDefault;
        return n < kCoopColossusHpMin ? kCoopColossusHpMin : (n > kCoopColossusHpMax ? kCoopColossusHpMax : n);
    }();
    return s;
}

// The co-op difficulty: Co-op Hard (true) adds coop_colossus_hp and the
// extra sigils to the game's Hard Mode; Co-op Normal (false) is Hard Mode alone. Set by the Co-op New Game popup or
// Boss Rush's mode, read from the co-op save record on a load; true when nothing chose it (the coop setting's games,
// a save with no record), as co-op played before the choice existed.
// Name invented: not in the binary
inline bool& coopHardDifficulty() {
    static bool s = true;
    return s;
}
// Name invented: not in the binary
inline bool coopHardOn() {
    return coopOn() && coopHardDifficulty();
}

// coop_friendly_fire: a player's weapons hurt the other player.
inline bool coopFriendlyFire() {
    static const bool s = [] {
        const char* v = setting("AOM_COOP_FRIENDLY_FIRE");
        return !(v && *v) || std::atoi(v) != 0;
    }();
    return s;
}

// coop_split_render: both split-screen halves drawn every frame.
inline bool coopSplitFull() {
    static std::uint32_t s_gen = ~0u;
    static bool s_full = true;
    if (s_gen != settingsGeneration()) {
        s_gen = settingsGeneration();
        const char* v = setting("AOM_COOP_SPLIT_RENDER");
        s_full = !(v && std::strcmp(v, "alternate") == 0);
    }
    return s_full;
}

// coop_bleedout_seconds: how long a downed co-op player waits for a revive.
inline constexpr int kCoopBleedoutMax = 600, kCoopBleedoutDefault = 30;
inline int coopBleedoutSeconds() {
    static const int s = [] {
        const char* v = setting("AOM_COOP_BLEEDOUT_SECONDS");
        const int n = (v && *v) ? std::atoi(v) : kCoopBleedoutDefault;
        return n < 0 ? 0 : (n > kCoopBleedoutMax ? kCoopBleedoutMax : n);
    }();
    return s;
}

// terrain_detail: grid cells moved from the mid-detail terrain ring to the high-detail one, 0..4 (0: as on
// the PS2; the middle ring holds 2 + terrain_far). At 4 the ring follows the garbage partition's free memory
// (terrainDetailRing), out to the middle ring's edge. The debug menu changes it in place.
inline constexpr int kTerrainDetailMax = 4, kTerrainDetailDefault = 2;
inline int& terrainDetailShift() {
    static int s = [] {
        const char* v = setting("AOM_TERRAIN_DETAIL");
        const int n = (v && *v) ? std::atoi(v) : kTerrainDetailDefault;
        return n < 0 ? 0 : (n > kTerrainDetailMax ? kTerrainDetailMax : n);
    }();
    return s;
}

// terrain_far: grid cells added to the stream's middle radius, 0..4 (0: as on the PS2); more does not
// fit the garbage partition. The debug menu changes it in place.
inline constexpr int kTerrainFarMax = 4, kTerrainFarDefault = 2;
inline int& terrainFarCells() {
    static int s = [] {
        const char* v = setting("AOM_TERRAIN_FAR");
        const int n = (v && *v) ? std::atoi(v) : kTerrainFarDefault;
        return n < 0 ? 0 : (n > kTerrainFarMax ? kTerrainFarMax : n);
    }();
    return s;
}

// terrain_far: the cells the stream's target radii (0x4022CD04 / 0x4022CD08) were widened by (0 where the
// stage area streams a fixed list of cells, cameraGridTrackingLoop). The radii in force follow the
// target only when updateTimerCountdown's ramp ends, or at once on a shrink or a reload.
inline int& terrainFarApplied() {
    static int s = 0;
    return s;
}
// terrain_far: r1 + r2 of the PS2's own pair for the target (the target less terrainFarApplied).
inline int& terrainFarPs2Reach() {
    static int s = 0;
    return s;
}
// terrain_far / terrain_detail above 0: the cells the target radii reach past the haze, so a chip is in before it can
// be seen (cameraGridTrackingLoop, terrain_radius_backend.h); 0 while the stream runs at the game's own radii.
inline int& terrainHiddenApplied() {
    static int s = 0;
    return s;
}
// Under the constant radius the stream is a disc: a cell whose nearest point lies this many cells or more from the
// stream corner is left out of the square (0: none is).
inline float& terrainDiscCells() {
    static float s = 0.0f;
    return s;
}
inline bool terrainPastDisc(int x, int z, int cx, int cz) {
    const float r = terrainDiscCells();
    const float dx = std::fabs(static_cast<float>(x - cx) + 0.5f) - 0.5f;
    const float dz = std::fabs(static_cast<float>(z - cz) + 0.5f) - 0.5f;
    return r > 0.0f && dx * dx + dz * dz >= r * r;
}
inline void terrainRadiusLeave() {
    terrainHiddenApplied() = 0;
    terrainDiscCells() = 0.0f;
}
// Whether the constant radius is in force: the last stream tick took the hidden cells.
inline bool terrainRadiusOn() {
    return terrainHiddenApplied() > 0;
}
// terrain_far: the widen of the target the zFog ramp (0x4022CD9C counting down) started from.
inline int& terrainFarRampFrom() {
    static int s = 0;
    return s;
}
// terrain_far: the stream corner (the stage chip cameraGridTrackingLoop streams around).
inline int* terrainFarStreamCentre() {
    static int s[2] = {0, 0};
    return s;
}
// far_tint: the stream eye in grid cells (the position the corner is rounded from), so the far mark's
// ring glides with the eye instead of stepping a cell when the corner moves.
inline float* terrainFarStreamPos() {
    static float s[2] = {0.0f, 0.0f};
    return s;
}
// terrain_far: cameraGridTrackingLoop's last pass widened the stream around terrainFarStreamCentre
// (cleared where it streams nothing, and when it ends); the ring and the reach hold only while set.
inline bool& terrainFarRingLive() {
    static bool s = false;
    return s;
}
// terrain_far: the square (|d + 0.5| per axis, in cells, around the stream corner) the widened stream last
// loaded where it takes the square around Wander; a type-5 cell keeps it, any other cell clears it.
inline int& terrainFarHeldReach() {
    static int s = 0;
    return s;
}
// terrain_far: the chips past the PS2 pair's square (every chip under the constant radius but after a jump,
// terrainFarStaggerAll) enter a few a tick (playtest #7: a whole row in one tick stalled the frame).
// cameraGridTrackingLoop's own tile pass holds them (Hold), listing those it would have asked for; an Admit pass after
// it asks for the few terrainFarAdmit picks. A reload pass asks for every cell but those still held (Keep). Off: every
// pass asks as on the PS2.
enum class TerrainFarPass { Off, Hold, Keep, Admit };
inline TerrainFarPass& terrainFarPass() {
    static TerrainFarPass s = TerrainFarPass::Off;
    return s;
}
inline bool& terrainFarStaggerAll() {
    static bool s = false;
    return s;
}
// Held cells asked for and not yet in: at most this many load at once, so at most this
// many enter in one tick.
inline constexpr std::size_t kTerrainFarLoading = 3;
struct TerrainFarCell {
    int x, z, layer;
    bool wanted;  // tile state 0: the pass would have asked for it
};
inline std::vector<TerrainFarCell>& terrainFarHeld() {
    static std::vector<TerrainFarCell> s;
    return s;
}
inline std::vector<TerrainFarCell>& terrainFarKept() {
    static std::vector<TerrainFarCell> s;
    return s;
}
inline std::vector<TerrainFarCell>& terrainFarAdmitted() {
    static std::vector<TerrainFarCell> s;
    return s;
}
inline std::vector<TerrainFarCell>& terrainFarLoading() {
    static std::vector<TerrainFarCell> s;
    return s;
}
// The next tile pass holds the cells past the PS2 pair's square (hold; all: every cell) or asks for every cell; either
// way the cells an earlier pass held are let go.
inline void terrainFarHoldPass(bool hold, bool all = false) {
    terrainFarPass() = hold ? TerrainFarPass::Hold : TerrainFarPass::Off;
    terrainFarStaggerAll() = all;
    terrainFarHeld().clear();
}
// A reload pass: the cells an earlier pass held stay held while it still finds them where they were held.
inline void terrainFarKeepPass() {
    terrainFarKept().swap(terrainFarHeld());
    terrainFarHeld().clear();
    terrainFarPass() = terrainFarKept().empty() ? TerrainFarPass::Off : TerrainFarPass::Keep;
}
inline void terrainFarPassEnd() {
    terrainFarPass() = TerrainFarPass::Off;
}
// Whether cell (x, z) on `layer` is held, still in tile state 0.
inline bool terrainFarHolds(int x, int z, int layer) {
    for (const TerrainFarCell& c : terrainFarHeld())
        if (c.wanted && c.x == x && c.z == z && c.layer == layer)
            return true;
    return false;
}
// multiTilePlacementWithCollision: whether the pass in force asks for cell (x, z) on `layer`, which matched in tile
// state `state` around the stream corner (cx, cz). A Hold pass lists a cell it holds instead of asking for it, a Keep
// pass only one held before; an Admit pass asks only for the cells terrainFarAdmit picked.
inline bool terrainFarPassAsks(int x, int z, int layer, int cx, int cz, std::uint32_t state) {
    const TerrainFarPass pass = terrainFarPass();
    if (pass == TerrainFarPass::Off)
        return true;
    const float reach = static_cast<float>(terrainFarPs2Reach());
    const bool past = terrainFarStaggerAll() || std::fabs(static_cast<float>(x - cx) + 0.5f) > reach ||
                      std::fabs(static_cast<float>(z - cz) + 0.5f) > reach;
    if (pass == TerrainFarPass::Keep) {
        if (past && state == 0)
            for (const TerrainFarCell& c : terrainFarKept())
                if (c.wanted && c.x == x && c.z == z && c.layer == layer) {
                    terrainFarHeld().push_back(c);
                    return false;
                }
        return true;
    }
    if (pass == TerrainFarPass::Admit) {
        for (const TerrainFarCell& c : terrainFarAdmitted())
            if (past && c.x == x && c.z == z && c.layer == layer)
                return true;
        return false;
    }
    if (past)
        terrainFarHeld().push_back({x, z, layer, state == 0});
    return !past;
}
// terrain_detail at kTerrainDetailMax (user 2026-12-19): the detailed ring reaches as far as the garbage partition's
// largest free block allows, out to the middle ring's edge (gridCellMatchesTilePattern caps it there). It narrows a
// cell when the block falls under kTerrainDetailKeep, and widens only once the stream has settled at the radii in
// force, their tile pass included, and the block would stay kTerrainDetailBand above it, counting
// kTerrainDetailCellBytes for each cell the wider ring adds. A width it had to give up comes back only once the block
// is as much larger than when it last widened there as it then fell short, so it does not pump. Each move waits
// kTerrainDetailSettle ticks after the last. A chip a narrower ring leaves out goes back to its plain copy out of view
// (terrain_radius_backend.h).
inline constexpr std::uint32_t kTerrainDetailKeep = 6800000u;  // 4.4 MB accepted + 2.4 MB fastest fall outside a load
inline constexpr std::uint32_t kTerrainDetailBand = 1000000u;
inline constexpr std::uint32_t kTerrainDetailCellBytes =
    60000u;  // a detailed chip less its middle one: 35-43 KB on route A
inline constexpr int kTerrainDetailSettle = 60;
inline constexpr int kTerrainDetailWidths = 16;
struct TerrainDetailAdapt {
    int ring = kTerrainDetailWidths;      // the shift in force at the max
    int quiet = 0;                        // ticks since it moved
    int settled = 0;                      // ticks with no cell held, asked for or loading, at the same radii
    int reach = 0;                        // r1 + r2 in force the tick before
    std::uint32_t free = 0, largest = 0;  // the garbage partition's free bytes and largest free block
    std::uint32_t grewAt[kTerrainDetailWidths] = {};  // the largest block when it last widened past each width
    std::uint32_t need[kTerrainDetailWidths] = {};    // the largest block widening past each width needs again
};
inline TerrainDetailAdapt& terrainDetailAdapt() {
    static TerrainDetailAdapt s;
    return s;
}
// The cells terrain_detail moves into the detailed ring now around a high radius `r1`: the setting, or at its max the
// adaptive ring. Under the constant radius the ring is the same in every zone, with one cell past the band's edge
// (terrainBandEdge) so a detailed chip is in before the band shows it.
inline int terrainDetailRing(int r1) {
    const int shift = terrainDetailShift();
    if (shift >= kTerrainDetailMax)
        return terrainDetailAdapt().ring;
    if (shift <= 0 || !terrainRadiusOn())
        return shift;
    const int r1Default =
        *reinterpret_cast<const int*>(static_cast<std::uintptr_t>(::cell::gamecore::seamlessHighModelDispDistDefault));
    return std::max(r1Default + shift + 1 - r1, 0);
}
// The garbage partition's free bytes and largest free block, from its block list.
inline void terrainGarbageFree(std::uint32_t& freeBytes, std::uint32_t& largest) {
    freeBytes = largest = 0;
    const std::uint32_t ptn = *::kernel::ps2mem::ps2ptr<const std::uint32_t>(::kernel::gbPtn);
    if (ptn == 0)
        return;
    std::uint32_t block =
        ::kernel::heaplink::lnkAddr(::kernel::ps2mem::ps2ptr<const ::kernel::MallocPtn>(ptn)->firstBlock);
    for (std::uint32_t prev = 0, guard = 0; block != 0 && block > prev && guard < 400000; ++guard) {
        const ::kernel::MallocAlloc* const a = ::kernel::ps2mem::ps2ptr<const ::kernel::MallocAlloc>(block);
        if ((a->prevAllocAndFlags & ::kernel::kMallocInUse) == 0) {
            const std::uint32_t size = ::kernel::heaplink::lnkAddr(a->size);
            freeBytes += size;
            largest = std::max(largest, size);
        }
        prev = block;
        block = ::kernel::heaplink::lnkAddr(a->nextAlloc);
    }
}
// One stream tick at terrain_detail's max: `r1` / `r2` are the radii in force around the stream corner (cx, cz),
// `passReach` the r1 + r2 of the last square tile pass. Returns whether the ring moved, so that a tile pass follows.
inline bool terrainDetailStep(int r1, int r2, int passReach, int cx, int cz,
                              std::uint32_t (*state)(int x, int z, int layer)) {
    TerrainDetailAdapt& a = terrainDetailAdapt();
    if (terrainDetailShift() < kTerrainDetailMax)
        return false;
    terrainGarbageFree(a.free, a.largest);
    bool busy = false;
    for (const TerrainFarCell& k : terrainFarHeld())
        busy = busy || k.wanted;
    const int reach = r1 + r2;
    for (int z = cz - reach - 1; z <= cz + reach && !busy; ++z)
        for (int x = cx - reach - 1; x <= cx + reach && !busy; ++x) {
            const std::uint32_t s0 = state(x, z, 0), s1 = state(x, z, 1);
            busy = s0 == 1 || s0 == 2 || s1 == 1 || s1 == 2;
        }
    if (r1 + r2 != a.reach) {
        std::fill(std::begin(a.grewAt), std::end(a.grewAt), 0u);
        std::fill(std::begin(a.need), std::end(a.need), 0u);
    }
    a.settled = busy || r1 + r2 != a.reach ? 0 : std::min(a.settled + 1, kTerrainDetailSettle);
    a.reach = r1 + r2;
    a.quiet = std::min(a.quiet + 1, kTerrainDetailSettle);
    const int cap = std::max(r2, 0);
    const int now = std::min(a.ring, cap);
    if (a.quiet < kTerrainDetailSettle)
        return false;
    if (a.largest < kTerrainDetailKeep) {
        if (now <= 0)
            return false;
        if (now - 1 < kTerrainDetailWidths && a.grewAt[now - 1] != 0)
            a.need[now - 1] = std::max(a.need[now - 1], a.grewAt[now - 1] + (kTerrainDetailKeep - a.largest));
        a.ring = now - 1;
        a.quiet = 0;
        return true;
    }
    if (a.settled < kTerrainDetailSettle || passReach != r1 + r2)
        return false;
    std::uint64_t cost = 0;
    int ring = now;
    for (; ring < cap; ++ring) {
        // Widening from `ring` adds the square ring of 8k + 4 cells around the detailed square of half-width k.
        const std::uint64_t k = static_cast<std::uint64_t>(std::max(r1 + ring, 0));
        const std::uint64_t next = cost + (8 * k + 4) * kTerrainDetailCellBytes;
        if (a.largest < kTerrainDetailKeep + kTerrainDetailBand + next ||
            (ring < kTerrainDetailWidths && a.largest < a.need[ring]))
            break;
        cost = next;
    }
    if (ring <= now)
        return false;
    for (int k = now; k < ring && k < kTerrainDetailWidths; ++k)
        a.grewAt[k] = a.largest;
    a.ring = ring;
    a.quiet = 0;
    a.settled = 0;
    return true;
}

// Picks the held cells the next pass asks for, up to kTerrainFarLoading picked cells still loading (tile state 1 or 2
// by `state`), or with `all` every one: those within 60 degrees of the view direction `fwd` from the eye `eye` (both
// in grid cells) first, then the nearest. Returns whether it picked any; the pass in force is then Admit.
inline bool terrainFarAdmit(const float* eye, const float* fwd, bool all,
                            std::uint32_t (*state)(int x, int z, int layer)) {
    std::vector<TerrainFarCell>& held = terrainFarHeld();
    std::vector<TerrainFarCell>& picked = terrainFarAdmitted();
    std::vector<TerrainFarCell>& loading = terrainFarLoading();
    picked.clear();
    loading.erase(std::remove_if(loading.begin(), loading.end(),
                                 [state](const TerrainFarCell& c) {
                                     const std::uint32_t s = state(c.x, c.z, c.layer);
                                     return s != 1 && s != 2;
                                 }),
                  loading.end());
    held.erase(std::remove_if(held.begin(), held.end(), [](const TerrainFarCell& c) { return !c.wanted; }), held.end());
    if (held.empty() || (!all && loading.size() >= kTerrainFarLoading))
        return false;
    const float fl = std::sqrt(fwd[0] * fwd[0] + fwd[1] * fwd[1]);
    auto key = [&](const TerrainFarCell& c) {
        const float dx = static_cast<float>(c.x) + 0.5f - eye[0], dz = static_cast<float>(c.z) + 0.5f - eye[1];
        const float d = std::sqrt(dx * dx + dz * dz);
        return std::make_pair(dx * fwd[0] + dz * fwd[1] >= 0.5f * d * fl ? 0 : 1, d);
    };
    std::stable_sort(held.begin(), held.end(),
                     [&](const TerrainFarCell& a, const TerrainFarCell& b) { return key(a) < key(b); });
    const std::size_t n = all ? held.size() : std::min(held.size(), kTerrainFarLoading - loading.size());
    picked.assign(held.begin(), held.begin() + static_cast<std::ptrdiff_t>(n));
    held.erase(held.begin(), held.begin() + static_cast<std::ptrdiff_t>(n));
    loading.insert(loading.end(), picked.begin(), picked.end());
    terrainFarPass() = TerrainFarPass::Admit;
    return true;
}

// fog_far: cells of terrain_far's widen that also move the zFog (the haze) out, 0..4 (0: where the PS2
// puts it), capped at the widen in force; kFogFarAuto: all of them. Always Auto: a haze short of the
// streamed ground showed the low/high model swaps (user 2026-12-01). Only the debug menu changes it, in
// place and unsaved.
inline constexpr int kFogFarAuto = -1;
inline int& fogFarCells() {
    static int s = kFogFarAuto;
    return s;
}
// fog_far: the cells the haze takes before the cap at the widen, terrain_far's under Auto.
inline int fogFarEffective() {
    return fogFarCells() == kFogFarAuto ? terrainFarCells() : fogFarCells();
}
// fog_far: the zFog's share of the target's widen, min(fog_far, terrainFarApplied), and the target
// pair (0x4022CD04 / 0x4022CD08) it was set with.
inline int& fogFarApplied() {
    static int s = 0;
    return s;
}
inline int* fogFarTarget() {
    static int s[2] = {0, 0};
    return s;
}

// haze_terrain: past the haze the blurred copy shows the streamed chips and the world's other rigid
// models, drawn a second time in the background layer, where they and the SLOW tiles meet by depth.
// Off: the PS2's low-detail stand-ins, the original ambience (user playtest #5). Only the debug menu turns
// it on, in place and for that run.
inline bool& hazeTerrainOn() {
    static bool s = false;
    return s;
}
inline bool hazeTerrainActive() {
    return hazeTerrainOn() && terrainFarCells() > 0;
}

// far_tint: the solar flare's glare covers the stage past the PS2's streamed reach, as it covered the
// background there on the PS2 (GsVramBackend::FarMark). Only with
// terrain_far above 0, and only while the stream's ring is live (none at the title or in a cutscene's
// own stage). The debug menu changes it in place.
inline bool& farTintOn() {
    static bool s = [] {
        const char* v = setting("AOM_FAR_TINT");
        return !(v && *v && std::atoi(v) == 0);
    }();
    return s;
}
inline bool farTintActive() {
    return farTintOn() && terrainFarCells() > 0 && terrainFarRingLive() &&
           *reinterpret_cast<const int*>(static_cast<std::uintptr_t>(::cell::gamecore::stageChipTable)) != 0;
}
// terrain_fade: frames over which a chip streamed past the PS2's reach fades in (0: off). Its opacity
// takes the path of the game's own model fade (material block +0x244, GsMeshBackend::queueModelSurfaces).
inline constexpr int kTerrainFadeDefault = 30, kTerrainFadeMax = 120;
inline int& terrainFadeFrames() {
    static int s = [] {
        const char* v = setting("AOM_TERRAIN_FADE");
        const int n = (v && *v) ? std::atoi(v) : 1;
        return n <= 0 ? 0 : (n == 1 ? kTerrainFadeDefault : std::min(n, kTerrainFadeMax));
    }();
    return s;
}
inline std::uint32_t& terrainFadeFrame() {
    static std::uint32_t s = 0;
    return s;
}
// Material block -> the frame its fade started.
inline std::unordered_map<std::uint32_t, std::uint32_t>& terrainFadeStarts() {
    static std::unordered_map<std::uint32_t, std::uint32_t> s;
    return s;
}
// Material block -> the frame GsMeshBackend::modelDisp first held back its fading chip (build not done); at most
// kTerrainFadeDeferMax frames, then the chip is built at its draw as without the hold.
inline constexpr std::uint32_t kTerrainFadeDeferMax = 30;
inline std::unordered_map<std::uint32_t, std::uint32_t>& terrainFadeDeferredSince() {
    static std::unordered_map<std::uint32_t, std::uint32_t> s;
    return s;
}
inline void terrainFadeIn(std::uint32_t matBlock) {
    terrainFadeDeferredSince().erase(matBlock);
    if (terrainFadeFrames() > 0)
        terrainFadeStarts()[matBlock] = terrainFadeFrame();
}
inline float terrainFadeOpacity(std::uint32_t matBlock) {
    auto& m = terrainFadeStarts();
    if (m.empty())
        return 1.0f;
    const auto it = m.find(matBlock);
    if (it == m.end())
        return 1.0f;
    const int frames = terrainFadeFrames();
    const std::uint32_t age = terrainFadeFrame() - it->second + 1u;
    if (frames <= 0 || age >= static_cast<std::uint32_t>(frames)) {
        m.erase(it);
        return 1.0f;
    }
    return static_cast<float>(age) / static_cast<float>(frames);
}
// scenery_fade: a model that joins the display walk while a stage streamed in during play is building (a
// segment's sub-stage and the objects its scripts create)
// fades in over kSceneryFadeFrames drawn frames, on terrain_fade's path. Re-read when the settings change.
inline constexpr int kSceneryFadeFrames = 30;
inline bool& sceneryFadeOn() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_SCENERY_FADE");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}
// Material block -> the frame its fade started.
inline std::unordered_map<std::uint32_t, std::uint32_t>& sceneryFadeStarts() {
    static std::unordered_map<std::uint32_t, std::uint32_t> s;
    return s;
}
// loadStageObjectVisible arms the fade for kSceneryFadeArmFrames when it creates an element in play; a script
// object it creates builds its own models over the next ticks (the bridge's arches).
inline constexpr std::uint32_t kSceneryFadeArmFrames = 120, kSceneryFadeClipGap = 8;
inline std::uint32_t& sceneryFadeArmedUntil() {
    static std::uint32_t s = 0;
    return s;
}
inline void sceneryFadeArm() {
    if (sceneryFadeOn())
        sceneryFadeArmedUntil() = terrainFadeFrame() + kSceneryFadeArmFrames;
}
// Material block -> the frame the display walk last clipped or drew it. One it has not seen for
// kSceneryFadeClipGap frames is new, and fades when it is away from the eye (`distant`) and the fade is armed.
inline std::unordered_map<std::uint32_t, std::uint32_t>& sceneryFadeClipped() {
    static std::unordered_map<std::uint32_t, std::uint32_t> s;
    return s;
}
inline void sceneryFadeClip(std::uint32_t matBlock, bool distant) {
    if (matBlock == 0 || !sceneryFadeOn())
        return;
    auto& m = sceneryFadeClipped();
    const std::uint32_t now = terrainFadeFrame();
    const auto it = m.find(matBlock);
    if ((it == m.end() || now - it->second > kSceneryFadeClipGap) && distant &&
        static_cast<std::int32_t>(sceneryFadeArmedUntil() - now) > 0)
        sceneryFadeStarts()[matBlock] = now;
    m[matBlock] = now;
}
inline float sceneryFadeOpacity(std::uint32_t matBlock) {
    auto& m = sceneryFadeStarts();
    if (m.empty())
        return 1.0f;
    const auto it = m.find(matBlock);
    if (it == m.end())
        return 1.0f;
    const std::uint32_t age = terrainFadeFrame() - it->second + 1u;
    if (!sceneryFadeOn() || age >= static_cast<std::uint32_t>(kSceneryFadeFrames)) {
        m.erase(it);
        return 1.0f;
    }
    return static_cast<float>(age) / static_cast<float>(kSceneryFadeFrames);
}
// scenery_fade: where each model was last drawn, (name, object position) -> (drawn frame, material block),
// kept kSceneryFadeSeenFrames frames. A sub-stage that re-creates an object in place of the one it replaces
// (the shrine's exterior when the segments change) draws the same model at the same place: that one keeps no
// fade.
inline constexpr std::uint32_t kSceneryFadeSeenFrames = 8;
struct SceneryFadeSeen {
    std::uint32_t frame;
    std::uint32_t matBlock;
};
inline std::unordered_map<std::uint64_t, SceneryFadeSeen>& sceneryFadeSeen() {
    static std::unordered_map<std::uint64_t, SceneryFadeSeen> s;
    return s;
}
inline void sceneryFadeNoteDraw(std::uint32_t matBlock, const char* name, const float* at, const float* eye) {
    if (!sceneryFadeOn())
        return;
    // A model the display walk did not clip (a script object's own) is new at its first draw.
    const float dx = eye ? at[0] - eye[0] : 0.0f, dy = eye ? at[1] - eye[1] : 0.0f, dz = eye ? at[2] - eye[2] : 0.0f;
    sceneryFadeClip(matBlock, !eye || dx * dx + dy * dy + dz * dz > 40.0f * 40.0f);
    std::uint64_t key = 1469598103934665603ull;
    for (int i = 0; name && i < 48 && name[i] >= 0x20 && name[i] < 0x7f; ++i)
        key = (key ^ static_cast<unsigned char>(name[i])) * 1099511628211ull;
    for (int k = 0; k < 3; ++k)
        key = (key ^ static_cast<std::uint64_t>(std::lround(at[k] * 10.0f))) * 1099511628211ull;
    auto& seen = sceneryFadeSeen();
    const auto fade = sceneryFadeStarts().find(matBlock);
    if (fade != sceneryFadeStarts().end()) {
        const auto s = seen.find(key);
        if (s != seen.end() && (s->second.matBlock != matBlock || s->second.frame < fade->second))
            sceneryFadeStarts().erase(fade);
    }
    seen[key] = {terrainFadeFrame(), matBlock};
}
// lod_crossfade: a model that changes its LOD tier, a chip that streams in where terrain_fade does not fade it, a
// far stand-in that arrives, and a chip that streaming hides while it is drawn are dithered from one picture to
// the other over kLodXfadeTicks ticks of terrainFadeFrame (GsMeshBackend::queueModelSurfaces, lodGhosts).
inline constexpr std::uint32_t kLodXfadeTicks = 30;
// A dropped chip unregisters some ticks after the drop; one not unregistered by then is forgotten.
inline constexpr std::uint32_t kLodXfadeDropTicks = 240;
// colossus_fur (fur_layers_backend.h): the layers a group of three fur shells is drawn in, 0: the shells alone.
// Re-read after a save so the menus change it in place. AOM_FUR_LAYERS, a number of layers, wins over the setting.
inline constexpr int kFurLayers = 8;
inline int& furLayers() {
    static int s = 0;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        if (const char* n = std::getenv("AOM_FUR_LAYERS"); n && *n) {
            s = std::atoi(n) > 3 ? std::min(std::atoi(n), 32) : 0;
        } else {
            const char* v = setting("AOM_COLOSSUS_FUR");
            s = v && *v && std::atoi(v) != 0 ? kFurLayers : 0;
        }
    }
    return s;
}
inline bool& lodCrossfadeOn() {
    static bool s = true;
    static uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_LOD_CROSSFADE");
        s = !(v && *v && std::atoi(v) == 0);
    }
    return s;
}
// A camera cut changes the whole picture; for kLodXfadeCutTicks ticks after it the chips the new view streams in, the
// siblings they hide and the tiers that switch change at once, as on the PS2. Dithered, a new shot's scenery would
// show the fog through it while it fades in. A cut is a demo's camera-orient task moving to its next cut or, from one
// tick to the next, the render camera (ClipLayoutObjModel's) or the stream eye (cameraGridTrackingLoop's target, which
// a demo's camera leaves behind) moving more than kLodXfadeCutMove units, or the render camera turning more than 30
// degrees or changing its focal length by more than kLodXfadeCutFocal of itself: CameraInterp's cut thresholds, a
// choice.
inline constexpr float kLodXfadeCutMove = 8.0f;
inline constexpr float kLodXfadeCutTurnCos = 0.8660254f;
inline constexpr float kLodXfadeCutFocal = 0.15f;
inline constexpr std::uint32_t kLodXfadeCutTicks = 30;
struct LodXfadeEye {
    float p[3] = {0.0f, 0.0f, 0.0f};
    float dir[3] = {0.0f, 0.0f, 0.0f};
    float focal = 0.0f;
    std::uint32_t tick = 0;
    bool seen = false;
};
struct LodXfadeCut {
    LodXfadeEye view, stream;
    std::uint32_t tick = 0;
    bool cut = false;
};
inline LodXfadeCut& lodXfadeCut() {
    static LodXfadeCut s;
    return s;
}
// The first sample of a tick is the one compared. The stream eye has no direction and no focal length.
inline void lodXfadeEye(LodXfadeEye& e, float x, float y, float z, const float* dir = nullptr, float focal = 0.0f) {
    const std::uint32_t now = terrainFadeFrame();
    if (e.seen && e.tick == now)
        return;
    const float dx = x - e.p[0], dy = y - e.p[1], dz = z - e.p[2];
    float d[3] = {0.0f, 0.0f, 0.0f};
    if (dir != nullptr) {
        const float n = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        for (int i = 0; i < 3 && n > 0.0f; ++i)
            d[i] = dir[i] / n;
    }
    const bool turned = dir != nullptr && !(d[0] * e.dir[0] + d[1] * e.dir[1] + d[2] * e.dir[2] >= kLodXfadeCutTurnCos);
    const bool zoomed = focal > 0.0f && !(std::fabs(focal / e.focal - 1.0f) <= kLodXfadeCutFocal);
    if (e.seen && (!(dx * dx + dy * dy + dz * dz <= kLodXfadeCutMove * kLodXfadeCutMove) || turned || zoomed)) {
        lodXfadeCut().cut = true;
        lodXfadeCut().tick = now;
    }
    e.p[0] = x;
    e.p[1] = y;
    e.p[2] = z;
    for (int i = 0; i < 3; ++i)
        e.dir[i] = d[i];
    e.focal = focal;
    e.tick = now;
    e.seen = true;
}
inline void lodXfadeStreamEye(float x, float z) {
    lodXfadeEye(lodXfadeCut().stream, x, 0.0f, z);
}
inline void lodXfadeViewEye(const float* p, const float* dir, float focal) {
    lodXfadeEye(lodXfadeCut().view, p[0], p[1], p[2], dir, focal);
}
inline void lodXfadeCutNow() {
    lodXfadeCut().cut = true;
    lodXfadeCut().tick = terrainFadeFrame();
}
inline bool lodXfadeAfterCut() {
    const LodXfadeCut& c = lodXfadeCut();
    return c.cut && terrainFadeFrame() - c.tick < kLodXfadeCutTicks;
}
struct LodXfadeTier {
    std::int32_t from, to;
    std::uint32_t start;
};
struct LodXfadeState {
    std::unordered_map<std::uint32_t, LodXfadeTier> tiers;      // material block -> its tier switch
    std::unordered_map<std::uint32_t, std::uint32_t> arrivals;  // material block -> the tick it arrived
    std::vector<std::uint32_t> leaving;  // material blocks hidden this tick (a ghost takes their last tick's draws)
    std::unordered_map<std::uint32_t, std::uint32_t> dropped;  // chips the stream dropped -> the tick it did
    std::size_t active = 0;                                    // tiers + arrivals: 0 lets a draw skip every lookup
};
inline LodXfadeState& lodXfade() {
    static LodXfadeState s;
    return s;
}
inline void lodXfadeCount() {
    LodXfadeState& x = lodXfade();
    x.active = x.tiers.size() + x.arrivals.size();
}
// A chip terrain_fade fades in is left to it (the two never stack, whatever terrain_fade's length).
inline void lodXfadeArrive(std::uint32_t matBlock) {
    if (matBlock == 0 || terrainFadeStarts().count(matBlock) != 0)
        return;
    if (lodXfadeAfterCut())
        lodXfade().arrivals.erase(matBlock);
    else
        lodXfade().arrivals[matBlock] = terrainFadeFrame();
    lodXfade().tiers.erase(matBlock);
    lodXfadeCount();
}
inline void lodXfadeLeave(std::uint32_t matBlock) {
    if (matBlock == 0)
        return;
    if (!lodXfadeAfterCut())
        lodXfade().leaving.push_back(matBlock);
    lodXfade().arrivals.erase(matBlock);
    lodXfade().tiers.erase(matBlock);
    lodXfadeCount();
}
// deactivateStaleSeamlessStageEntries: the stream drops a chip it will hide when unregisterDisplayObject runs.
inline void lodXfadeDrop(std::uint32_t matBlock) {
    if (matBlock != 0)
        lodXfade().dropped[matBlock] = terrainFadeFrame();
}
// unregisterDisplayObject: a chip the stream dropped leaves with a ghost; one a whole-stage unload takes does not.
inline void lodXfadeUnregister(std::uint32_t matBlock) {
    LodXfadeState& x = lodXfade();
    const auto it = x.dropped.find(matBlock);
    if (it == x.dropped.end())
        return;
    x.dropped.erase(it);
    lodXfadeLeave(matBlock);
}
// A switch back while the first fade has not reached half way fades back from the tier still mostly showing.
inline void lodXfadeTier(std::uint32_t matBlock, std::int32_t from, std::int32_t to) {
    LodXfadeState& x = lodXfade();
    if (x.arrivals.count(matBlock))
        return;
    const auto it = x.tiers.find(matBlock);
    if (it != x.tiers.end()) {
        const std::uint32_t age = terrainFadeFrame() - it->second.start;
        if (age * 2u < kLodXfadeTicks)
            from = it->second.from;
    }
    if (from == to || lodXfadeAfterCut()) {
        if (it != x.tiers.end())
            x.tiers.erase(it);
    } else {
        x.tiers[matBlock] = {from, to, terrainFadeFrame()};
    }
    lodXfadeCount();
}
// A solid model class modelInitDispModelClass set up starts at tier 2 having drawn nothing: its first clip is no tier
// change, and it draws whole at once, as on the PS2.
inline std::unordered_map<std::uint32_t, std::uint32_t>& lodXfadeNewModels() {
    static std::unordered_map<std::uint32_t, std::uint32_t> s;
    return s;
}
inline void lodXfadeNewModel(std::uint32_t modelClass) {
    lodXfadeNewModels()[modelClass] = terrainFadeFrame();
}
inline bool lodXfadeFirstClip(std::uint32_t modelClass) {
    std::unordered_map<std::uint32_t, std::uint32_t>& m = lodXfadeNewModels();
    return !m.empty() && m.erase(modelClass) != 0;
}
// The dither threshold of a fade that began at tick `start`: (0, 1], or 0 once it is over.
inline float lodXfadeT(std::uint32_t start) {
    const std::uint32_t age = terrainFadeFrame() - start + 1u;
    return age >= kLodXfadeTicks ? 0.0f : static_cast<float>(age) / static_cast<float>(kLodXfadeTicks);
}
inline void lodXfadeEndFrame() {
    LodXfadeState& x = lodXfade();
    if (x.active == 0 && x.dropped.empty())
        return;
    const std::uint32_t now = terrainFadeFrame();
    for (auto it = x.arrivals.begin(); it != x.arrivals.end();)
        it = now - it->second >= kLodXfadeTicks ? x.arrivals.erase(it) : std::next(it);
    for (auto it = x.tiers.begin(); it != x.tiers.end();)
        it = now - it->second.start >= kLodXfadeTicks ? x.tiers.erase(it) : std::next(it);
    for (auto it = x.dropped.begin(); it != x.dropped.end();)
        it = now - it->second >= kLodXfadeDropTicks ? x.dropped.erase(it) : std::next(it);
    lodXfadeCount();
}

// Once per drawn frame; a fade whose model was not drawn ends on time.
inline void terrainFadeEndFrame() {
    ++terrainFadeFrame();
    auto& m = terrainFadeStarts();
    const int frames = terrainFadeFrames();
    for (auto it = m.begin(); it != m.end();) {
        if (frames <= 0 || terrainFadeFrame() - it->second >= static_cast<std::uint32_t>(frames))
            it = m.erase(it);
        else
            ++it;
    }
    auto& held = terrainFadeDeferredSince();
    for (auto it = held.begin(); it != held.end();)
        it = m.count(it->first) == 0 ? held.erase(it) : std::next(it);
    auto& s = sceneryFadeStarts();
    for (auto it = s.begin(); it != s.end();) {
        if (terrainFadeFrame() - it->second >= static_cast<std::uint32_t>(kSceneryFadeFrames))
            it = s.erase(it);
        else
            ++it;
    }
    auto& seen = sceneryFadeSeen();
    for (auto it = seen.begin(); it != seen.end();) {
        if (terrainFadeFrame() - it->second.frame > kSceneryFadeSeenFrames)
            it = seen.erase(it);
        else
            ++it;
    }
    auto& clipped = sceneryFadeClipped();
    for (auto it = clipped.begin(); it != clipped.end();) {
        if (terrainFadeFrame() - it->second > kSceneryFadeClipGap)
            it = clipped.erase(it);
        else
            ++it;
    }
}

// terrain_far: grid cell (x, z) lies past the distance at which the PS2's own pair hands the view to
// the background layer (its zFogNear less the scissor margin, sendCameraFogPacket), measured from
// the stream corner (cx, cz). The PS2 showed the background there, so with the widened reach such a
// cell streams even where a stage area's identity gate would drop it.
inline bool terrainFarPastPs2Background(int x, int z, int cx, int cz) {
    if (terrainFarApplied() <= 0)
        return false;
    auto f32 = [](std::uintptr_t a) { return *reinterpret_cast<const float*>(a); };
    const float cell = f32(::cell::gamecore::stageChipSizeX);
    const int ps2Reach = terrainFarPs2Reach();
    const float bg = static_cast<float>(ps2Reach) - 0.5f -
                     (f32(::cell::manager::zFogFarMargin) + f32(::cell::manager::zFogWidth) +
                      f32(::cell::manager::zFogScissorMargin)) /
                         cell;
    const int nx = std::max(std::max(0, x - cx), cx - (x + 1));
    const int nz = std::max(std::max(0, z - cz), cz - (z + 1));
    return static_cast<float>(nx * nx + nz * nz) > bg * bg;
}

// terrain_far: the background layer's near clip (sendCameraFogPacket) for this frame. The widened
// reach moves it out by the added cells, and while the zFog ramps in from a widened target the stream
// has already shrunk; where a cell inside that distance in front of the camera has no chip drawn (none
// streamed yet, none for the layer it is due, or outside the grid) the PS2's background was what
// showed there, so the clip comes back to that cell's view depth, never nearer than the PS2's own.
// `V` is the camera's world-to-view matrix (camera context +0x1A0), `tanHalfX` the tangent of half
// the horizontal view angle.
inline float& terrainFarBackgroundNearUsed() {
    static float s = 0.0f;
    return s;
}
inline float& terrainFarBackgroundNearNominal() {
    static float s = 0.0f;
    return s;
}
// The PS2's own near clip while the one in force lies past it, else 0. Only the slow grid tiles stand in
// for the widened stream; every other background-layer model (slow_f4_parts: the shrine's upper tower,
// which no streamed chip carries) keeps this clip (GsMeshBackend::queueModelSurfaces).
inline float& terrainFarBackgroundNearPs2() {
    static float s = 0.0f;
    return s;
}
// The cell that last pulled the clip in, and its two layer states (-1: outside the grid), for AOM_DIAG_HEAP.
inline int* terrainFarBackgroundGap() {
    static int s[3] = {0, 0, 0};
    return s;
}
inline float terrainFarBackgroundNear(const float* V, float nearZ, float tanHalfX) {
    terrainFarBackgroundNearUsed() = terrainFarBackgroundNearNominal() = nearZ;
    terrainFarBackgroundNearPs2() = 0.0f;
    auto i32 = [](std::uintptr_t a) { return *reinterpret_cast<const int*>(a); };
    auto u32 = [](std::uintptr_t a) { return *reinterpret_cast<const std::uint32_t*>(a); };
    auto f32 = [](std::uintptr_t a) { return *reinterpret_cast<const float*>(a); };
    if (terrainFarApplied() <= 0 && (terrainFarRampFrom() <= 0 || i32(::cell::gamecore::zfogRampFrames) == 0))
        return nearZ;
    const std::uint32_t grid = u32(::cell::gamecore::stageChipTable);
    const float cell = f32(::cell::gamecore::stageChipSizeX);
    if (grid < 0x10000u || !(cell > 0.0f))
        return nearZ;
    if (!(tanHalfX > 0.0f && tanHalfX < 10.0f))
        tanHalfX = 1.0f;
    const float ps2Near = cell * 0.5f + cell * static_cast<float>(terrainFarPs2Reach() - 1) -
                          (f32(::cell::manager::zFogFarMargin) + f32(::cell::manager::zFogWidth) +
                           f32(::cell::manager::zFogScissorMargin));
    if (!(nearZ > ps2Near))
        return nearZ;
    const int W = i32(::cell::gamecore::stageChipCountX), H = i32(::cell::gamecore::stageChipCountZ);
    const float orgX = f32(::cell::gamecore::stageOriginWorldX), orgZ = f32(::cell::gamecore::stageOriginWorldZ);
    // Eye and view depth: v' = v * V with the translation in row 3; the view looks down +z.
    float eye[3];
    for (int i = 0; i < 3; ++i)
        eye[i] = -(V[12] * V[i * 4 + 0] + V[13] * V[i * 4 + 1] + V[14] * V[i * 4 + 2]);
    auto depth = [&](float x, float y, float z) { return x * V[2] + y * V[6] + z * V[10] + V[14]; };
    auto side = [&](float x, float y, float z) { return x * V[0] + y * V[4] + z * V[8] + V[12]; };
    const int ex = static_cast<int>(std::floor((-eye[0] - orgX) / cell));
    const int ez = static_cast<int>(std::floor((-eye[2] - orgZ) / cell));
    const int span = static_cast<int>(nearZ / cell) + 2;
    float best = nearZ;
    for (int z = ez - span; z <= ez + span; ++z)
        for (int x = ex - span; x <= ex + span; ++x) {
            if (x >= 0 && x < W && z >= 0 && z < H) {
                const std::uint32_t c = grid + static_cast<std::uint32_t>((z * W + x) * 0x18);
                if ((u32(c + 8u) & 0xfu) == 3u || (u32(c + 12u) & 0xfu) == 3u)
                    continue;
            }
            // Nearer than the PS2's own background distance it was a gap on the PS2 too.
            const float ncx = std::max(std::max(0.0f, static_cast<float>(x) - (-eye[0] - orgX) / cell),
                                       (-eye[0] - orgX) / cell - static_cast<float>(x + 1));
            const float ncz = std::max(std::max(0.0f, static_cast<float>(z) - (-eye[2] - orgZ) / cell),
                                       (-eye[2] - orgZ) / cell - static_cast<float>(z + 1));
            if (std::sqrt(ncx * ncx + ncz * ncz) * cell < ps2Near)
                continue;
            // World corners of the cell (world = -(cell index * size + origin)), at the eye's height
            // and 100 below it; the nearest one in front of the camera is where the gap would show.
            float lo = 1e30f, hi = -1e30f;
            bool left = true, right = true;  // every corner outside one side of the view
            for (int k = 0; k < 8; ++k) {
                const float wx = -((static_cast<float>(x + (k & 1))) * cell + orgX);
                const float wz = -((static_cast<float>(z + ((k >> 1) & 1))) * cell + orgZ);
                const float wy = eye[1] - ((k & 4) ? 100.0f : 0.0f);
                const float d = depth(wx, wy, wz);
                const float s = side(wx, wy, wz);
                lo = std::min(lo, d);
                hi = std::max(hi, d);
                left = left && s < -d * tanHalfX;
                right = right && s > d * tanHalfX;
            }
            if (hi <= 0.0f || left || right)
                continue;
            if (std::max(lo, 0.0f) < best) {
                best = std::max(lo, 0.0f);
                terrainFarBackgroundGap()[0] = x;
                terrainFarBackgroundGap()[1] = z;
                terrainFarBackgroundGap()[2] =
                    (x >= 0 && x < W && z >= 0 && z < H)
                        ? static_cast<int>(
                              (u32(grid + static_cast<std::uint32_t>((z * W + x) * 0x18) + 8u) & 0xfu) |
                              ((u32(grid + static_cast<std::uint32_t>((z * W + x) * 0x18) + 12u) & 0xfu) << 4))
                        : -1;
            }
        }
    const float used = std::max(ps2Near, std::min(nearZ, best));
    terrainFarBackgroundNearUsed() = used;
    if (used > ps2Near)
        terrainFarBackgroundNearPs2() = ps2Near;
    return used;
}

// pc_save_ui: on unless set to 0.
inline bool pcSaveUiEnabled() {
    const char* v = setting("AOM_PC_SAVE_UI");
    return !(v && std::strcmp(v, "0") == 0);
}

// The language code (1 en, 2 fr, 3 es, 4 de, 5 it) the Bonus Material movie takes its audio track from:
// text_language's when it names a PAL language, else gameCode (the booted language; ja boots English). The Options language sets text_language, never the booted language.
inline int32_t movieLanguageCode(int32_t gameCode) {
    const char* v = setting("AOM_TEXT_LANGUAGE");
    if (!v)
        return gameCode;
    static const char* const kCodes[5] = {"en", "fr", "es", "de", "it"};
    for (int32_t i = 0; i < 5; ++i)
        if (SDL_strcasecmp(v, kCodes[i]) == 0)
            return i + 1;
    return gameCode;
}

// gallery_classic: off unless set to 1. Read on every use, so the debug menu changes it in place.
inline bool galleryClassic() {
    const char* v = setting("AOM_GALLERY_CLASSIC");
    return v && std::strcmp(v, "1") == 0;
}

// colossus_records: on unless set to 0. Read on every use.
inline bool colossusRecords() {
    const char* v = setting("AOM_COLOSSUS_RECORDS");
    return !(v && std::strcmp(v, "0") == 0);
}

// pause_load: on unless set to 0. Read on every use.
inline bool pauseLoadEnabled() {
    const char* v = setting("AOM_PAUSE_LOAD");
    return !(v && std::strcmp(v, "0") == 0);
}

// menu_fade: on unless set to 0. Read on every use.
inline bool menuFade() {
    const char* v = setting("AOM_MENU_FADE");
    return !(v && std::strcmp(v, "0") == 0);
}

// title_exit: on unless set to 0. Read on every use.
inline bool titleExitEnabled() {
    const char* v = setting("AOM_TITLE_EXIT");
    return !(v && std::strcmp(v, "0") == 0);
}

// boss_rush: on unless set to 0. Read on every use.
inline bool bossRush() {
    const char* v = setting("AOM_BOSS_RUSH");
    return !(v && std::strcmp(v, "0") == 0);
}

// ta_any_difficulty (manager/character/check_control_def.h, the clear-count control condition): off unless set to 1.
// Read on every use.
inline bool taAnyDifficulty() {
    const char* v = setting("AOM_TA_ANY_DIFFICULTY");
    return v && std::strcmp(v, "1") == 0;
}

// achievements: on unless set to 0. Read on every use.
inline bool achievements() {
    const char* v = setting("AOM_ACHIEVEMENTS");
    return !(v && std::strcmp(v, "0") == 0);
}

// item_menu: on unless set to 0. Read on every use.
inline bool itemMenu() {
    const char* v = setting("AOM_ITEM_MENU");
    return !(v && std::strcmp(v, "0") == 0);
}

// skins: on unless set to 0. Read on every use.
inline bool skins() {
    const char* v = setting("AOM_SKINS");
    return !(v && std::strcmp(v, "0") == 0);
}

// restored_items: on unless set to 0. Read on every use.
inline bool restoredItems() {
    const char* v = setting("AOM_RESTORED_ITEMS");
    return !(v && std::strcmp(v, "0") == 0);
}

// photo_mode: on unless set to 0. Read on every use.
inline bool photoMode() {
    const char* v = setting("AOM_PHOTO_MODE");
    return !(v && std::strcmp(v, "0") == 0);
}

// photo_mode_coop: off unless set to 1. Read on every use.
inline bool photoModeCoop() {
    const char* v = setting("AOM_PHOTO_MODE_COOP");
    return v && std::strcmp(v, "1") == 0;
}

// photo_album: on unless set to 0. Read on every use.
inline bool photoAlbum() {
    const char* v = setting("AOM_PHOTO_ALBUM");
    return !(v && std::strcmp(v, "0") == 0);
}

// Host equivalent of the BIOS GetOsdConfigParam word (rule 4a: no PS2 NVRAM): bit 0 spdif, bits 1-2
// screen type, bit 4 the version-0 language (0 ja, 1 en), bits 13-15 version, bits 16-20 language.
// CHOICE: version 1, spdif 0, the language from system_language (PS2 numbers: 0 ja, 1 en, 2 fr,
// 3 es, 4 de, 5 it), and the screen type the host monitor's: 2 (16:9) wider than 4:3, else 0 (4:3),
// also when SDL cannot report the display.
// Name invented: not in the binary
inline uint32_t hostOsdConfigParam() {
    uint32_t screenType = 0;
    if (SDL_DisplayMode dm; SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.h > 0 &&
                            static_cast<int64_t>(dm.w) * 3 > static_cast<int64_t>(dm.h) * 4)
        screenType = 2;
    uint32_t lang = 1;
    if (const char* v = setting("AOM_SYSTEM_LANGUAGE"); v && *v) {
        static const struct {
            const char* name;
            uint32_t code;
        } kNames[] = {{"ja", 0}, {"en", 1}, {"fr", 2}, {"es", 3}, {"de", 4}, {"it", 5}, {"nl", 6}, {"pt", 7}};
        bool found = false;
        for (const auto& n : kNames) {
            if (std::strcmp(v, n.name) == 0) {
                lang = n.code;
                found = true;
            }
        }
        if (!found && v[0] >= '0' && v[0] <= '7' && v[1] == 0)
            lang = static_cast<uint32_t>(v[0] - '0');
    }
    return (lang << 16) | (1u << 13) | (lang == 0 ? 0u : 1u << 4) | (screenType << 1);
}

// Host equivalent of the BIOS GetOsdConfigParam2 first byte: bit 4 summer time, bit 5 time
// notation, bits 6-7 date notation. CHOICE: 0 (no summer time, 24-hour, YYYY/MM/DD).
// Name invented: not in the binary
inline uint8_t hostOsdConfigParam2() {
    return 0;
}

}  // namespace platform
}  // namespace kernel
