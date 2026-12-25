#pragma once
#include "demo_decls.h"
#include "../audio/bgm_channel_struct.h"

void* get_game_camera(void* cameraman);                               // 0x401C5388
inline void end_stream_lws_movie_playing_game_camera(char* gameCam);  // 0x401CDF00

namespace gamecore {

// --- Active Demo Flow Functions ---

void gameModeSet(int mode);         // Set game mode
void gameModeCls(int mode);         // Clear game mode
void PauseCamFinalizer(int pause);  // Pause/unpause camera finalizer
void setDefaultFsEffect();          // 0x40111B58
void* get_main_cameraman();         // Get main cameraman object
inline void activeDemoCancel(int demoId);

// Exact port of st_activedemoflow (RETAIL GAMECORE 0x4010EA50)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010E168 -- activedemoInfo is 0x10 bytes: id at +8 (preview +4)
// UPGRADED: mods -- st_activedemoflow is hookable
inline void st_activedemoflow() {
    AOM_MOD_HOOK(st_activedemoflow);
    ::gamecore::scrInit(::kernel::ps2mem::ps2ptr<void>(
        static_cast<uint32_t>(::kernel::isysGetThisSubThread())));                          // 0x4010ea5c / 0x4010ea64
    gameModeSet(1);                                                                         // 0x4010ea6c
    PauseCamFinalizer(1);                                                                   // 0x4010ea74

    // Wait for bit 3 (demo end reported)
    while ((g_activeDemoFlags >> 3 & 1) == 0) {
        ::gamecore::scrRun();  // 0x4010ea88
    }

    // Acknowledge: set bit 0.  The store at 0x4010eab8 is in a branch delay slot, so it runs
    // on both arms; only the wait below is skipped when bit 1 is already set.
    g_activeDemoFlags |= 1;

    // Wait for bit 1 (demo teardown reported)
    while ((g_activeDemoFlags >> 1 & 1) == 0) {
        ::gamecore::scrRun();  // 0x4010eac0
    }

    activeDemoCancel(static_cast<int>(g_activeDemoId));  // 0x4010eae0

    // Cleanup: reset full-screen effect, end camera movie stream
    setDefaultFsEffect();                                                    // 0x4010eae8
    void* cameraman = get_main_cameraman();                                  // 0x4010eaf0
    void* camera = get_game_camera(cameraman);                               // 0x4010eaf8
    ::end_stream_lws_movie_playing_game_camera(static_cast<char*>(camera));  // 0x4010eb00

    // Restore camera finalizer and clear game mode
    PauseCamFinalizer(0);  // 0x4010eb08
    gameModeCls(1);        // 0x4010eb1c (tail j)
}

// Exact port of demoNormalHook (RETAIL GAMECORE 0x40130968)
// UPGRADED: mods -- demoNormalHook is hookable
inline void demoNormalHook(std::int32_t hookArg) {
    AOM_MOD_HOOK(demoNormalHook, hookArg);
    ++::kernel::ps2mem::ps2ptr<BgmChannel>(static_cast<std::uint32_t>(hookArg))->loopCount;
}
}  // namespace gamecore
