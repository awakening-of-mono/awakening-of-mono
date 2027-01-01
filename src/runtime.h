#pragma once
#include "kernel/memory/heap_diag_backend.h"
#include "kernel/memory/heap_link.h"
#include "manager/camera/camera_context_struct.h"
#include "manager/camera/camera_obj_struct.h"
#include "gamecore/stage/seamless_stage_env_struct.h"
#include "kernel/memory/malloc_alloc_struct.h"
#include "debug/debug_hooks_backend.h"

#include <SDL.h>
#include "kernel/platform/sdl_syswm_backend.h"
#include <SDL_gamecontroller.h>
#include <bgfx/bgfx.h>
#include <bgfx/platform.h>
#include <bx/math.h>  // bx::mtxProj (host camera view+proj for bgfx view 0)

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>
#include <algorithm>

#include "kernel/render/render_backend.h"
#include "kernel/platform/platform_backend.h"
#include "kernel/platform/settings_backend.h"
#include "kernel/platform/mod_lua_backend.h"
#include "manager/tex/texture_enhance_backend.h"
#include "kernel/platform/frame_rate_backend.h"
#include "kernel/platform/android_perf_backend.h"
#include "kernel/platform/display_pacing_backend.h"
#include "kernel/platform/game_freeze_backend.h"
#include "kernel/platform/photo_camera_backend.h"
#include "kernel/sound/spu2_backend.h"
#include "kernel/render/bgfx_debug_backend.h"
#include "kernel/render/imgui_bgfx_backend.h"
#include "kernel/platform/perf_overlay_backend.h"
#include "kernel/platform/display_adapt_backend.h"
#include "kernel/math/ios_math.h"
#include "kernel/math/ios_matrix.h"
#include "kernel/math/quaternion.h"
#include "kernel/math/ios_vector.h"
#include "kernel/ui/ios_letter.h"
#include "kernel/memory/ios_malloc.h"
#include "kernel/isys/isys_backend.h"
#include "kernel/pad/pad.h"
#include "kernel/pad/pad_devices_backend.h"
#if defined(__ANDROID__) && AOM_ANDROID_APK
#include "kernel/platform/android_lifecycle_backend.h"
#include "kernel/platform/android_shell_backend.h"
#include "kernel/sound/spu2_output_backend.h"
#endif
#include "manager/input/menu_back_button_backend.h"
#include "manager/input/coop_pad_merge_backend.h"
#include "kernel/platform/coop_view_backend.h"
#include "kernel/platform/coop_area_backend.h"
#include "kernel/platform/coop_devices_backend.h"
#include "kernel/thread/thread_backend.h"
#include "kernel/io/file_backend.h"
#include "kernel/io/character_cache_backend.h"
#include "kernel/io/skins_backend.h"
#include "kernel/memory/module_data_backend.h"
#include "kernel/io/disc_import_selftest_backend.h"
#include "kernel/io/disc_import_screen_backend.h"
#include "kernel/platform/window_backend.h"
#include "kernel/render/dc_backend.h"
#include "kernel/render/dl_backend.h"
#include "kernel/render/gs_backend.h"
#include "kernel/render/gs_path1_backend.h"
#include "kernel/render/photo_image_draw_backend.h"
#include "kernel/render/photo_save_backend.h"
#include "kernel/render/camera_interp_backend.h"
#include "kernel/render/blend_pace_backend.h"
#include "kernel/platform/catch_up_backend.h"
#include "kernel/platform/host_menu_cursor_backend.h"
#include "kernel/ui/font_backend.h"
#include "kernel/sound/sg2_voice.h"
#include "kernel/sound/sg2_dsp.h"
#include "kernel/sound/sg2_vab.h"
#include "kernel/sound/sg2_seq.h"
#include "kernel/sound/sg2_stream.h"
#include "shaders/embedded_shaders.h"
#include "manager/render/gl.h"
#include "manager/sprite/sprite_backend.h"
#include "manager/lighting/fog_backend.h"
#include "manager/model/mesh_backend.h"
#include "manager/asset/sheet_backend.h"
#include "manager/render/platform_backend.h"
#include "manager/debug/debug_draw_backend.h"
#include "manager/debug/debug_line_object.h"
#include "debug/debug_hooks_backend.h"
#include "manager/debug/edit_work_pool.h"
#include "manager/boot/manager_init.h"
#include "manager/save/time_attack_save.h"
#include "manager/camera/camera_update.h"  // update_camera_obj chain (0x402db978) — faithful per-frame camera
#include "manager/render/bloom_backend.h"  // SotC pseudo-HDR bloom (solarFlareBloomLadder mirror; RE §12i)

#include "manager/render/graph_frame.h"
#include "manager/render/layout_sort_packet.h"  // render-chain: buildLayoutSortPacket (per-model specular/clip, dormant)
#include "gamecore/boot/gamecore_boot.h"
#include "manager/character/character_class_struct.h"
#include "manager/geometry/layout_class_struct.h"

// Object-manager resource base (storage in link_globals.cpp). Set by graphInit's host init
// below; the canonical extern isn't in this TU.
namespace manager {
extern int32_t objectManagerResourceInfo;
}
namespace manager {
extern std::uint32_t MotRootDyn_DIRECTPLAY;
}  // [op1-reseed] diag
// Script-object priority groups 0x40310800 + prio*4 (nico/exec_script.h, 0x40280240). The
// faithful loadObj type-100/102 sprite/menu create adds nodes there; the render-diag counts them.
namespace manager {
inline int GetScriptPriorityGroup(int index);
}
namespace manager {
inline void touchPadDraw();  // sprite/touch_pad_draw_backend.h
}
// Per-frame script-sprite DISP pass (host-driven; body in link_bridges.h, included last).
// Walks &execScriptGroup[*] and invokes each script_sprite's faithful disp callback (dispSpriteObj
// 0x4028FA90) -> spriteDrawSprite -> bgfx. Returns the count of sprite disp callbacks invoked.
namespace gamecore {
// link/bridges/photo_view.h
inline void aom_photoDrawPass();
inline void aom_photoImageFromPanel();
inline void aom_photoComposeCameraAtRest(std::uint8_t* ctx, std::uint8_t* camObj);
inline void aom_photoDiffIndex();
inline void aom_photoDiffNamePrint(std::uintptr_t a);
inline void aom_photoLodTiers(std::vector<std::pair<std::uint64_t*, std::uint64_t>>& out);
// link/bridges/photo_mode.h
inline bool aom_photoModeOpen();
inline void aom_photoPanelDraw();
inline void aom_photoModeFrame(const std::uint16_t* heldPorts, const float (*sticks)[4], float frameScale);
inline void aom_photoModeViewBegin();
inline void aom_photoModeViewEnd();
inline void aom_photoAlbumFrame();  // link/bridges/photo_album.h
inline void aom_photoAlbumDrawAgain();

int dispScriptSpriteGroupHost();
inline void aom_coopViewFrameBegin();    // link/bridges/coop_view.h
inline void aom_coopRegroupTick();       // link/bridges/coop_second_pair.h
inline void aom_netFrame();              // link/bridges/net_puppet.h
inline void aom_recordsTick();           // ui/colossus_records_backend.h
inline void aom_bossRushTick();          // ui/boss_rush_backend.h
inline void aom_achievementsTick();      // ui/achievements_ui_backend.h
inline void aom_achievementsHardTick();  // ui/achievements_hard_backend.h
inline void aom_statsTick();             // ui/stats_triggers_backend.h
namespace stats {
inline void flush();  // ui/stats_backend.h
}
inline void aom_skinsTick();             // ui/skins_record_backend.h
inline void restoredItemsTick();         // omake/restored_items_backend.h
inline void aom_coopDemoHideTick();      // link/bridges/coop_second_pair.h
inline void aom_controllerLightTick();   // link/bridges/controller_light.h
inline void aom_agroCoatTick();          // link/bridges/agro_coat.h
inline void aom_bigHeadPadTick();        // link/bridges/big_head.h
inline void aom_skinsLiveLookTick();     // link/bridges/skins_live_look.h
#if AOM_DEBUG_TOOLS
inline void aom_coopStreamDiag(unsigned frame);         // link/bridges/coop_stream.h
inline void aom_coopP2WarpTick(unsigned frame);         // link/bridges/coop_stream.h
inline void aom_coopPickupSessionTest(unsigned frame);  // link/bridges/coop_pickups.h
#endif
}
// AOM_MC_SAVE_AT save-menu harness (src/debug/harness/mc_save_harness.h, included from
// link_bridges.h after bootMemoryCardSaveScriptNoBlock is declared).
namespace aom::dbg {
inline void mcSaveHarnessTick(std::uint32_t padTick);
}
namespace gamecore {
extern int32_t g_lwsDemoOrientMgr;
}  // LWS demo-orient mgr handle (link_globals.cpp)
// The NICO-root DEFAULT-module DATA imports the opening/title path DEREFERENCES: each host
// cell holds the WORD at &sym (the binary's `lw a0,0(&sym)`), not the address.  Storage in
// link_globals.cpp (namespace gamecore); filled by initmanager() below.
namespace gamecore {
extern std::uint32_t g_scrIntrDefGameNewStart;         // *(&ScrIntrDef_GAME_NEWSTART)
extern std::uint32_t g_scrIntrDefGameLoadStart;        // *(&ScrIntrDef_GAME_LOADSTART)
extern std::uint32_t g_scrIntrDefTimeAttackMenuStart;  // *(&ScrIntrDef_TIMEATTACK_MENU_START)
extern std::uint32_t g_adpcmSeqOpening;                // *(&AdpcmSeq_opening)
extern std::uint32_t g_adpcmSeqSavePoint;              // *(&AdpcmSeq_save_point)
extern std::uint32_t g_adpcmSeqMountLakeAmb13;         // *(&AdpcmSeq_Mount_lake_amb13)
}
// &SH_StageDataDEFAULT — an ADDRESS-taken import, not a dereferenced one, so this cell is a
// pointer and its unresolved value is the DldSysUndefSymbol marker, never 0 (link_globals.cpp).
namespace gamecore {
extern std::uint32_t* g_stageDataBase;
}
namespace gamecore {
extern std::uint32_t* g_bossStatusBase;
}
// OP1 participant list (link_globals.cpp) — read by the [op1-orient] headless probe below.
namespace gamecore {
extern int32_t g_op1Participants[8];
extern int32_t g_op1ParticipantCount;
}
namespace gamecore {
void updateSkyboxFollow(float ex, float ey, float ez);
}
// iScheduler task-table dispatch (gamecoreTick); body in link_bridges.h.
extern "C" void aomcc_ischedulerTask(std::uint32_t ps2CodeWord, std::int32_t a0);
extern "C" void aomcc_schedAdpcmFunc(std::uint32_t ps2CodeWord);  // link/bridges/kernel_seams.h
// The LWS sampler (MANAGER 0x402DA9A8), for the Cutscene Director's future-path trail in frameEnd.
namespace manager {
inline int32_t get_camera_lws_animation_data(int32_t* out, int32_t animSlot, int32_t probeA, int32_t probeB,
                                             int32_t posIdx, int32_t refArg, int32_t rotIdx);
}
// Per-frame transient weapon-HUD visibility gate (host equivalent of the scheduler-skipped
// spriteweaponsight/spriteselweapon tasks; body in link_bridges.h). Drives each script_sprite
// part's preview fade (+0x64) from the game's own weapon-HUD flags: idle => hidden.
namespace gamecore {
extern "C" uint32_t SH_WeaponListDEFAULT[8];
}  // link_globals.cpp
namespace gamecore {
int updateHudSpriteVisibilityHost();
extern uint32_t g_weaponSightActive_host;
extern uint32_t g_weaponSelectionActive_host;
}

// Host debug per-frame hooks (reads the declarations above; stubs with AOM_DEBUG_TOOLS off).
#include "debug/frame_hooks.h"
#include "kernel/debug/crash_report_writer.h"
#include "kernel/debug/freeze_watch.h"

namespace runtime {

// Shared state (mirrors PS2 globals)
struct State {
    SDL_Window* window = nullptr;
    bgfx::ProgramHandle colorProg = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle texProg = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle s_texColor = BGFX_INVALID_HANDLE;

    uint32_t width = 1280;
    uint32_t height = 720;
    uint32_t lastTicks = 0;
    float deltaTime = 0.0f;
    uint32_t frameCount = 0;
    bool initialized = false;
    bool graphReady = false;  // PS2 cell graphReady; set by graphInit, guards frame loop
    bool photoFrame = false;  // a photo camera frame: the draw pass only (presentPhotoFrame)

    uint32_t defaultCamObj = 0;  // ps2mem-arena addr of the create_camera_obj result

    // Gamepad (replaces PS2 pad via IOP RPC)
    SDL_GameController* controller = nullptr;
    SDL_GameController* controller2 = nullptr;  // coop: the second controller, pad port 1
    std::vector<SDL_GameController*> pads;      // every attached game controller, so any can take port 0
};

inline State& state() {
    static State s;
    return s;
}

// Hot-plug (SDL_CONTROLLERDEVICEADDED / REMOVED): State::pads holds one reference to each attached game
// controller; a removed one is closed. The port slots (controller, controller2) hold their own references.
inline void hostPadsSync() {
    auto& s = state();
    for (auto it = s.pads.begin(); it != s.pads.end();) {
        if (SDL_GameControllerGetAttached(*it)) {
            ++it;
            continue;
        }
        SDL_Log("Gamepad removed: %s", SDL_GameControllerName(*it) ? SDL_GameControllerName(*it) : "?");
        SDL_GameControllerClose(*it);
        it = s.pads.erase(it);
    }
    if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER))
        return;
    kernel::pad_devices::logNew();
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (!kernel::pad_devices::isPad(i))
            continue;
        const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
        const bool have = std::any_of(s.pads.begin(), s.pads.end(), [id](SDL_GameController* c) {
            return SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c)) == id;
        });
        if (have)
            continue;
        if (SDL_GameController* c = SDL_GameControllerOpen(i)) {
            s.pads.push_back(c);
            SDL_Log("Gamepad attached: %s (index %d, VID %04X PID %04X, SDL type %d)", SDL_GameControllerName(c), i,
                    SDL_GameControllerGetVendor(c), SDL_GameControllerGetProduct(c),
                    static_cast<int>(SDL_GameControllerGetType(c)));
        }
    }
}

// A game controller is attached: the on-screen touch pad (kernel/pad/touch_pad_backend.h) shows only without one.
// AOM_TOUCH_FORCE=1 (tests): as if none were, for a device with a built-in one.
inline bool hostControllerPresent() {
    static const bool forced = std::getenv("AOM_TOUCH_FORCE") != nullptr;
    return !forced && !state().pads.empty();
}

// ===================================================================
// Boot Sequence — matches PS2 KERNEL → MANAGER → graph init order
// ===================================================================

inline void resize(uint32_t w, uint32_t h);

#if defined(__ANDROID__) && AOM_ANDROID_APK
inline void hostAndroidAppEvent(const SDL_Event& e);
#endif

inline void hostPadsOpen() {
    auto& s = state();
    // Open every game controller; port 0 starts on the first and follows the one in use
    // (hostPadFollowActive). Automated runs (headless or hidden window) leave the physical pads
    // closed, so a controller in use on the desktop cannot press buttons in a gate.
    const bool automatedRun = std::getenv("AOM_HEADLESS") || std::getenv("AOM_HIDDEN_WINDOW");
    if (!automatedRun && SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0) {
        hostPadsSync();
        for (int i = 0; i < SDL_NumJoysticks(); i++) {
            if (kernel::pad_devices::isPad(i)) {
                s.controller = SDL_GameControllerOpen(i);
                if (s.controller) {
                    SDL_Log("Gamepad: %s", SDL_GameControllerName(s.controller));
                    break;
                }
            }
        }
    }
}

// Ends the run before the game has started, with the window and bgfx still up. Not std::exit: on Linux the GL driver's
// own exit handlers then abort the process on a corrupted heap (Mesa, SIGABRT in libgallium or libEGL).
[[noreturn]] inline void hostEndEarly(int rc) {
    kernel::debug::noteRunEnded();
    std::fflush(nullptr);
    std::_Exit(rc);
}

// The first-start import, in a normal visible window only: headless and
// hidden runs keep exit code 2 unless a test hook (AOM_IMPORT_TEST_IMAGE, AOM_IMPORT_TEST_SHOTS) asks for it in a
// hidden window. `damaged`: there is game data, but it is incomplete or its modules are wrong: the screen opens on that
// message.
// The game data's folder, or empty when the import did not run; the window closed ends the run.
inline std::string hostFirstStartImport(bool damaged) {
    const bool headless = std::getenv("AOM_HEADLESS") != nullptr;
    const bool hidden = std::getenv("AOM_HIDDEN_WINDOW") != nullptr;
    const bool hook =
        std::getenv("AOM_IMPORT_TEST_IMAGE") != nullptr || std::getenv("AOM_IMPORT_TEST_SHOTS") != nullptr;
    if (headless || (hidden && !hook))
        return {};
    auto& s = state();
    const std::string found =
        kernel::disc_import::ensureGameData(s.window, s.texProg, s.s_texColor, damaged, [](const SDL_Event& e) {
#if defined(__ANDROID__) && AOM_ANDROID_APK
            hostAndroidAppEvent(e);
#endif
            if (e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_CONTROLLERDEVICEREMOVED ||
                e.type == SDL_JOYDEVICEADDED)
                hostPadsSync();
            if (e.type == SDL_WINDOWEVENT) {
                kernel::platform::HostWindowBackend::get().onWindowEvent(e.window);
                if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
                    resize(static_cast<uint32_t>(e.window.data1), static_cast<uint32_t>(e.window.data2));
            }
            if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F11 && !e.key.repeat)
                kernel::platform::HostWindowBackend::get().toggleFullscreen();
        });
    if (found.empty())
        hostEndEarly(0);
    bgfx::setViewClear(0, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, kernel::getGsVramBackend().bgColorRgba(), 1.0f, 0);
    return found;
}

// The disc, opened before iosInit's first use of a module cell: the directory disc_dir / AOM_DISC_DIR names (the cwd
// without it), whose NICO.DAT is read as cdrom0:\NICO.DAT;1 is, else the first-start import. The exe holds no path of
// any build's disc. Then the modules' .data/.rodata out of it, into the globals window.
inline void hostOpenDisc() {
    namespace md = kernel::module_data;
    const char* const discDir = kernel::platform::setting("AOM_DISC_DIR");
    std::string root = (discDir && *discDir) ? std::string(discDir) : std::string(".");
    bool open = kernel::nicoDisc().open(kernel::discHostPath(root + "/NICO.DAT"));
    md::Image image;
    const auto loadModules = [&] {
        const auto u8p = [](const std::string& p) { return kernel::NicoOverlay::u8p(p); };
        return md::load(
            kernel::platform::dataRoot(), u8p(root),
            [&](const std::filesystem::path& p) { return u8p(kernel::discHostPath(kernel::NicoOverlay::u8s(p))); },
            image);
    };
    const auto complete = [] { return !kernel::disc_import::cutShort(kernel::nicoDisc()); };
    bool whole = !open || complete();
    bool modules = open && whole && loadModules();
    // Twice: the first turn can come back with an earlier import's folder, whose modules may be the damaged ones.
    for (int turn = 0; !modules && turn < 2; ++turn) {
        kernel::nicoDisc().close();  // the import replaces the folder it may be reading
        const std::string imported = hostFirstStartImport(open);
        if (imported.empty())
            break;
        root = imported;
        open = kernel::nicoDisc().open(root + "/NICO.DAT");
        whole = !open || complete();
        modules = open && whole && loadModules();
    }
    if (!modules) {
        const std::string& file = kernel::platform::SettingsBackend::get().path;
        const std::string how =
            file.empty() ? std::string("set AOM_DISC_DIR") : "set disc_dir in " + file + " (or AOM_DISC_DIR)";
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                     "[disc] no %s in '%s' -- %s to the directory holding the disc's files",
                     !open    ? "NICO.DAT"
                     : !whole ? "complete NICO.DAT, XAB, XAC, XAD and XAE (a file is missing or cut short)"
                              : "usable KERNEL.XFF, GAMECORE.XFF and MANAGER.XFF",
                     root.c_str(), how.c_str());
        // FAILURE VALUE -- A CHOICE: without a disc the boot-data load reads nothing and the first
        // module placement faults, so the run stops here with a distinct code instead.
        hostEndEarly(2);
    }
    kernel::getCdStream().hostDiscRoot = root;
    if (!kernel::ps2mem::placeModuleData(std::move(image)))
        hostEndEarly(1);
}

inline bool iosInit(SDL_Window* window, uint32_t w, uint32_t h) {
    auto& s = state();
    s.window = window;
    s.width = w;
    s.height = h;

    // PC platform init (replaces PS2 hardware setup)
    s.colorProg = render::createColorProgram();
    s.texProg = render::createTexturedProgram();
    s.s_texColor = bgfx::createUniform("s_texColor", bgfx::UniformType::Sampler);
    render::Vertex::initLayout();

    hostPadsOpen();
    hostOpenDisc();

    // The loader opens the pad ports (0x103820) before it loads KERNEL.
    kernel::padsysInit();

    // RETAIL ioskernel 0x40006BC8 `lui a2,0x00da` (PREVIEW 0x40006B78 passed 0xDE0000). The host's info area runs to
    // 0x08000000 for every setting (heap_link.h's shadow carries the links past 64 MB): the garbage partition takes
    // 0x5400000 of it, root the rest. A capped window keeps the
    // 64 MB layout, 0xDA0000 + 0x1A00000 of 60 MB.
    const bool bigWindow = kernel::ps2mem::mainRamEnd == kernel::ps2mem::MAIN_RAM_LIMIT;
    std::uint32_t garbageSize = bigWindow ? 0x5400000u : 0xDA0000u + 0x1A00000u;
    if (const char* g = std::getenv("AOM_GARBAGE_HEAP_SIZE"))
        garbageSize = static_cast<std::uint32_t>(std::strtoul(g, nullptr, 0));
    kernel::iosInitMallocSystem(kernel::ps2mem::INFO_AREA_BASE, kernel::ps2mem::infoAreaEnd(), garbageSize);

    // --- 1. iosInitThreadSystem (0x40006620) ---
    auto& kp = kernel::platform::getKernelPlatform();
    kp.init();
    // The displaymode cell (0x400354A4), 59.94 Hz, before the GP thread's iosSetScreenEnv reads it.
    kp.vintr.displayMode = kernel::platform::DisplayAdaptBackend::kDisplayMode;
    // Rule 4(b): the host main context becomes the EE thread that runs ioskernel, so the thread
    // manager iosInitThreadSystem starts can pre-empt and run its prologue. Priority 45 is a
    // choice.
    kernel::getThreadSystem().InitMainThread(45);
    kernel::iosInitThreadSystem();
    kernel::InitSubThread();

    // --- 2. iosInitMessageSystem (0x40004AC8) ---
    kernel::iosInitMessageSystem();

    // --- 3. iosCreateIdleThread (0x40000800) ---
    kernel::iosCreateIdleThread();

    // --- 4. iosCreatePrintMgr (0x40006200) ---
    kernel::iosCreatePrintMgr();

    // --- 5. iosCreateIopMgr (0x40000FB8) ---
    kernel::iosCreateIopMgr();

    // --- 6. InitMath ---
    kernel::InitMath();
    kernel::iosInitCurrentMatrix();

    // --- 8. isysInitObjSystem (0x40019E10) ---
    kernel::isysInitObjSystem();

    // --- 9. init_letter_manager (0x4001AB40) ---
    kernel::init_letter_manager();

    // --- 10. InitDld (0x400095F8; ioskernel 0x40006BB4) + IosLoadIrxSimulation ---
    kernel::InitDld();
    kernel::IosLoadIrxSimulation();

    // bootSchedulerThread (0x4001A330), the boot thread's 0x40006CD8 call. It must precede
    // InitDL below, bootGPThread's first call: InitDL signals the IV
    // semaphore (0x40055710) this creates at count 0, and iosDlSwap waits on it every frame.
    kernel::bootSchedulerThread();

    if (AOM_DBG_ON(DiagDlbuf)) {
        auto dls = [](std::uint32_t off) {
            return *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(cell::kernel::dlState + off));
        };
        const std::size_t before = kernel::ps2mem::rootRemaining();
        kernel::InitDL(0x7C80, 32);
        const std::size_t after = kernel::ps2mem::rootRemaining();
        SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION,
                    "AOM_DIAG_DLBUF dlBuf=%08X,%08X dlBuf2=%08X,%08X packetPtr=%08X getPP=%08X "
                    "getTA=%08X "
                    "workBuf=%u layerCeil=%u curLayer=%u size16=%08X arenaDelta=%08X",
                    dls(0x00), dls(0x04), dls(0x08), dls(0x0C), dls(0x10),
                    static_cast<std::uint32_t>(kernel::iosGetPacketPtrPath1()),
                    static_cast<std::uint32_t>(kernel::iosDlGetTransAdrs()), dls(0x18), dls(0x14), dls(0x1C),
                    reinterpret_cast<const std::uint32_t&>(::dlPacketQwords()),
                    static_cast<std::uint32_t>(before - after));

        const std::uint32_t idx0 = dls(0x18);
        const std::uint32_t wb0 = static_cast<std::uint32_t>(kernel::iosDlGetWorkBufId());
        const std::uint32_t tb0 = static_cast<std::uint32_t>(kernel::iosDlGetTransBufId());
        const std::uint32_t ta0 = static_cast<std::uint32_t>(kernel::iosDlGetTransAdrs());
        kernel::iosDlSwap();
        const std::uint32_t idx1 = dls(0x18);
        const std::uint32_t wb1 = static_cast<std::uint32_t>(kernel::iosDlGetWorkBufId());
        const std::uint32_t tb1 = static_cast<std::uint32_t>(kernel::iosDlGetTransBufId());
        const std::uint32_t ta1 = static_cast<std::uint32_t>(kernel::iosDlGetTransAdrs());
        kernel::iosDlSwap();  // restore the bank index InitDL left
        const std::uint32_t idx2 = dls(0x18);
        const std::uint32_t ta2 = static_cast<std::uint32_t>(kernel::iosDlGetTransAdrs());
        SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION,
                    "AOM_DIAG_DLSWAP idx=%u,%u,%u wbid=%u,%u tbid=%u,%u getTA=%08X,%08X,%08X", idx0, idx1, idx2, wb0,
                    wb1, tb0, tb1, ta0, ta1, ta2);
    } else {
        // RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x40015B30 -- retail bootGPThread passes 0x7C80 qwords, 32 layers
        kernel::InitDL(0x7C80, 32);
    }

    if (AOM_DBG_ON(DiagDlscell)) {
        const std::uintptr_t kDlsCell = cell::kernel::gsRegListState;
        const std::uint32_t cell32 = *reinterpret_cast<const std::uint32_t*>(kDlsCell);
        const std::uint32_t cellHigh = *reinterpret_cast<const std::uint32_t*>(kDlsCell + 4);
        const std::uint32_t pp = static_cast<std::uint32_t>(kernel::iosGetPacketPtrPath1());
        kernel::gsRegBegin();
        const kernel::GsReglist* const ctx = kernel::ps2mem::ps2ptr<const kernel::GsReglist>(cell32);
        SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION,
                    "AOM_DIAG_DLSCELL cell32=%08X cellHigh=%08X getPP=%08X "
                    "ctx=%08X,%08X,%08X,%08X suppress=%08X advance=%u",
                    cell32, cellHigh, pp, ctx->dmaTagAddr, ctx->listStart, ctx->gifTagAddr, ctx->packetPtr,
                    ctx->dropWrites, static_cast<unsigned>(ctx->packetPtr - pp));
    }

    if (AOM_DBG_ON(DiagReglist)) {
        kernel::gsRegBegin();
        const std::uint32_t dls = gsRegListState();
        kernel::GsReglist* const rec = kernel::ps2mem::ps2ptr<kernel::GsReglist>(dls);
        const std::uint32_t base = rec->dmaTagAddr;
        const std::uint32_t tagAddr = rec->gifTagAddr;
        rec->packetPtr += 0x40;  // SIMULATED four data qwords -- see the note above
        const std::uint32_t curBefore = rec->packetPtr;
        kernel::gsReglistEnd(4);
        const std::uint64_t tag0 = *reinterpret_cast<const std::uint64_t*>(static_cast<std::uintptr_t>(tagAddr));
        const std::uint64_t tag1 = *reinterpret_cast<const std::uint64_t*>(static_cast<std::uintptr_t>(tagAddr + 8));
        const std::uint64_t dmatag = *reinterpret_cast<const std::uint64_t*>(static_cast<std::uintptr_t>(base));
        SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION,
                    "AOM_DIAG_REGLIST dls=%08X base=%08X tag=%08X cur=%08X "
                    "tag0=%016llX tag1=%016llX f14=%u f18=%u f10=%u f0C=%08X "
                    "dmatag=%016llX setPP=%08X",
                    dls, base, tagAddr, curBefore, static_cast<unsigned long long>(tag0),
                    static_cast<unsigned long long>(tag1), static_cast<unsigned>(rec->directQwc),
                    static_cast<unsigned>(rec->nloop), static_cast<unsigned>(rec->dmaQwc), rec->packetPtr,
                    static_cast<unsigned long long>(dmatag), static_cast<unsigned>(kernel::iosGetPacketPtrPath1()));
    }

    if (AOM_DBG_ON(DiagGsfam)) {
        kernel::gsRegBegin();
        const std::uint32_t dls = gsRegListState();
        const kernel::GsReglist* const rec = kernel::ps2mem::ps2ptr<const kernel::GsReglist>(dls);
        const std::uint32_t base = rec->dmaTagAddr;
        const std::uint32_t tagAddr = rec->gifTagAddr;
        const std::uint32_t curBefore = rec->packetPtr;
        kernel::gsReg(1, 0xDEADBEEF);
        kernel::gsReg(2, 0x1234);
        kernel::gsReg(4, 0x5678);
        const std::uint32_t curAfter = rec->packetPtr;
        const std::int32_t ret = kernel::gsRegEndWithPtr();
        auto q64 = [](std::uint32_t a) -> std::uint64_t {
            return a ? *reinterpret_cast<const std::uint64_t*>(static_cast<std::uintptr_t>(a)) : 0ull;
        };
        SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION,
                    "AOM_DIAG_GSFAM dls=%08X base=%08X tag=%08X cur=%08X,%08X "
                    "tag0=%016llX tag1=%016llX d0=%016llX r0=%016llX "
                    "f14=%u f18=%u ret=%08X",
                    dls, base, tagAddr, curBefore, curAfter, static_cast<unsigned long long>(q64(tagAddr)),
                    static_cast<unsigned long long>(q64(tagAddr + 8)), static_cast<unsigned long long>(q64(curBefore)),
                    static_cast<unsigned long long>(q64(curBefore + 8)), static_cast<unsigned>(rec->directQwc),
                    static_cast<unsigned>(rec->nloop), static_cast<unsigned>(ret));
    }

    kernel::Sg2ChipInit();
    kernel::Sg2DmaInit();
    kernel::Sg2DspInit();
    kernel::Sg2DspSetMasterVolumeMax();
    kernel::Sg2SlotInit();
    kernel::Sg2VabInit();
    kernel::Sg2RemoteInit();
    kernel::Sg2CtrlInit();
    kernel::Sg2SepInit();
    kernel::Sg2SmfpInit();
    kernel::Sg2ModInit();
    kernel::Sg2ExPcmInit();
    kernel::Sg2ExStAdpcmInit();
    kernel::Sg2StAdpcmInit();
    kernel::Sg2StPcmInit();
    kernel::sndVabInit();
    kernel::sndSepInit();
    kernel::initSound();
    kernel::iosMcInit();  // the boot thread's next call (0x40006CD0)
    // The rest of bootGPThread after its InitDL: retail reaches it from the thread bootSchedulerThread
    // starts (0x4001B3DC), which the boot thread creates after iosMcInit, so sound is initialised.
    kernel::bootGPThread(0);  // the host ignores a0

    // --- 13. DC / GS init ---
    // iosGsInitDC + iosGsResetCRTC are in gs_backend.h (bgfx-dependent).
    // They're called later in graphInit() where bgfx is available.

    // Timer init (PC platform — replaces PS2 bus clock)
    kp.timer.init(SDL_GetTicks(), SDL_GetPerformanceCounter(), SDL_GetPerformanceFrequency());

    s.lastTicks = SDL_GetTicks();
    s.initialized = true;

    SDL_Log("iosInit: KERNEL platform ready");
    return true;
}

// Mirrors: MANAGER initmanager() (0x402079D8)
//   Exact PS2 call order preserved — see manager::initmanager() in manager_init.h.
inline void initmanager() {
    const std::string nicoPath = kernel::nicoDisc().path;  // hostOpenDisc
    const char* const nicoFound = nicoPath.empty() ? nullptr : nicoPath.c_str();
    // --stage-file: the virtual-disc overlay must exist before the servicer opens the stream.
    if (nicoFound) {
        kernel::characterCacheStart();
        kernel::skinsCacheStart();
#if AOM_MOD_HOOKS
        // Mods' asset groups become new groups, and their replacements slots, before the header is read
        // (mod_groups_backend.h); their textures join the texture lookup.
        kernel::platform::ModAssets assets = kernel::platform::modsAssets();
        std::vector<kernel::NicoOverlay::ModGroup> modGroups, modReplacements;
        for (kernel::platform::ModAssetGroup& g : assets.groups)
            if (!g.blob.empty())
                modGroups.push_back({g.mod, g.name, g.source, -1, -1,
                                     std::make_shared<const std::vector<std::uint8_t>>(std::move(g.blob))});
        for (std::size_t i = 0; i < assets.replacements.size(); ++i) {
            kernel::platform::ModAssetGroup& g = assets.replacements[i];
            modReplacements.push_back({g.mod, g.name, g.source, -1, assets.replacedGroups[i],
                                       std::make_shared<const std::vector<std::uint8_t>>(std::move(g.blob))});
        }
        for (std::size_t i = 0; i < assets.texReplacements.size(); ++i) {
            kernel::platform::ModAssetGroup& g = assets.texReplacements[i];
            modReplacements.push_back({g.mod, g.name, g.source, -1, assets.texGroups[i],
                                       std::make_shared<const std::vector<std::uint8_t>>(std::move(g.blob)), true,
                                       assets.texLanguages[i]});
        }
        kernel::nicoOverlay().setModGroups(std::move(modGroups));
        kernel::nicoOverlay().setModReplacements(std::move(modReplacements));
        std::vector<std::pair<std::string, std::filesystem::path>> texFolders;
        for (const kernel::platform::ModTextureFolder& t : assets.textures)
            texFolders.emplace_back(t.mod, t.folder);
        if (!texFolders.empty()) {
            const manager::texenh::ModTextureResult tex = manager::texenh::setModTextures(texFolders);
            std::vector<kernel::platform::ModTextureConflict> conflicts;
            for (const auto& c : tex.conflicts)
                conflicts.push_back({c.key, c.winner, c.loser});
            kernel::platform::modsSetTextureReport(assets.textures, tex.files, conflicts);
        }
#endif
        kernel::nicoOverlay().configure();
#if AOM_MOD_HOOKS
        for (const auto& [mod, why] : kernel::nicoOverlay().modProblems)
            kernel::platform::modsNoteAssetProblem(mod, why);
#endif
    }

    // IosCdvdManagerSimulation (0x400091D0), the KERNEL boot thread's last call (0x40006CF0), loads
    // MANAGER.XFF (0x40009270/98) and then GAMECORE.XFF (0x4000935C), each with the export pass
    // inside the load, before GAMECORE's entry gamecore() -> initgc calls initmanager (0x4010B3F8).
    // The host serves that export pass from the name registry, not from the disc XFFs, and the
    // relocation pass's code words in the placed .data images become registry handles.
    // While those loads wait on the disc the scheduler thread runs frames, each ending in
    // iosGPFrameInit -> iosGsInitDC, so the current DC (0x40035220) that initmanager's
    // constructor_camera_context reads is set; the host runs no frame before initmanager.
    // UNRECOVERABLE: how many frames elapse (so which of the two root DCs is current). CHOICE:
    // DC 0, the first frame's; both carry the same draw size at +0x168/+0x16A.
    kernel::iosGsInitDC();
    kernel::name_registry::relocateDataCodeWords();
    kernel::name_registry::registerBootExports();
    manager::getSheetBackend().shadowModuleExports(kernel::getCdStream().hostDiscRoot);

    manager::initmanager();

    // Wire PC-specific sheet paths — no PS2 equivalent (PS2 used fixed cdrom0:\NICO.DAT;1).
    auto& sheet = manager::getSheetBackend();
    if (nicoFound)
        SDL_Log("NICO.DAT found: %s", nicoFound);

    sheet.loadScriptIntrDefRootModule();
    // Same family, same argument, same NICO root run (record 20, module 0x8B8F8): st_opflow Block C
    // reads *(&AdpcmSeq_opening) at 0x40119DF8 for bgmStandby/bgmAutoStart.
    sheet.loadAdpcmSeqRootModule();

    if (sheet.loadHorseTypeRootModule() && sheet.horseTypeDefaultAddr != 0) {
        for (unsigned w = 0; w < 10u; ++w)
            gamecore::SH_HorseTypeDEFAULT[w] = kernel::ps2mem::readRegion32(sheet.horseTypeDefaultAddr + 4u * w);
        SDL_Log("[horsetype] SH_HorseTypeDEFAULT resident @0x%08x count=%u entries@0x%08x "
                "entry0.charaId=%d",
                sheet.horseTypeDefaultAddr, gamecore::SH_HorseTypeDEFAULT[3], gamecore::SH_HorseTypeDEFAULT[4],
                static_cast<int>(kernel::ps2mem::readRegion32(gamecore::SH_HorseTypeDEFAULT[4])));
    } else {
        SDL_Log("[horsetype] SH_HorseTypeDEFAULT NOT resident -- table left at "
                "count 0 / base 0; every horse scan takes its un-linked fall-through");
    }

    if (const uint32_t weaponList = sheet.rootSegmentExport("SH_WeaponListDEFAULT")) {
        for (unsigned w = 0; w < 8u; ++w)
            gamecore::SH_WeaponListDEFAULT[w] = kernel::ps2mem::readRegion32(weaponList + 4u * w);
        SDL_Log("[weaponlist] SH_WeaponListDEFAULT resident @0x%08x entries@0x%08x", weaponList,
                gamecore::SH_WeaponListDEFAULT[4]);
    } else {
        SDL_Log("[weaponlist] SH_WeaponListDEFAULT NOT resident -- table left at base 0");
    }

    gamecore::g_scrIntrDefGameNewStart = kernel::ps2mem::readRegion32(sheet.scrIntrDefGameNewStartAddr);
    gamecore::g_scrIntrDefGameLoadStart = kernel::ps2mem::readRegion32(sheet.scrIntrDefGameLoadStartAddr);
    gamecore::g_scrIntrDefTimeAttackMenuStart = kernel::ps2mem::readRegion32(sheet.scrIntrDefTimeAttackMenuStartAddr);
    gamecore::g_adpcmSeqOpening = kernel::ps2mem::readRegion32(sheet.adpcmSeqOpeningAddr);
    gamecore::g_adpcmSeqSavePoint = kernel::ps2mem::readRegion32(sheet.adpcmSeqSavePointAddr);
    gamecore::g_adpcmSeqMountLakeAmb13 = kernel::ps2mem::readRegion32(sheet.adpcmSeqMountLakeAmb13Addr);

    if (sheet.loadStageDataRootModule() && sheet.stageDataDefaultAddr != 0) {
        gamecore::g_stageDataBase =
            reinterpret_cast<std::uint32_t*>(static_cast<uintptr_t>(sheet.stageDataDefaultAddr));
        SDL_Log(
            "[stagedata] SH_StageDataDEFAULT resident @0x%08x *(+0x10)=0x%08x "
            "(commonDataLoad's back-deref ROOT only -- residency is necessary but NOT sufficient: measured attempt 19, st_gameflow still jumps 024 -> 062 with this marker present)",
            sheet.stageDataDefaultAddr, kernel::ps2mem::readRegion32(sheet.stageDataDefaultAddr + 0x10));
    } else {
        SDL_Log("[stagedata] SH_StageDataDEFAULT NOT resident (addr=0x%08x) — g_stageDataBase left "
                "at the unresolved marker; commonDataLoad will return 0",
                sheet.stageDataDefaultAddr);
    }

    // --- SH_BossStatusDEFAULT: GAMECORE import sym 736 (sect=0), exported by a root module ---
    // Same failure value as SH_StageDataDEFAULT above: left at the undef marker, never 0, so the
    // bossStat* `*(0x40032f94) ^ &sym` guards read exactly what the un-linked binary reads.
    if (sheet.loadBossStatusRootModule() && sheet.bossStatusDefaultAddr != 0) {
        gamecore::g_bossStatusBase =
            reinterpret_cast<std::uint32_t*>(static_cast<uintptr_t>(sheet.bossStatusDefaultAddr));
        SDL_Log("[boss-status] SH_BossStatusDEFAULT resolved @0x%08x "
                "(count *(+0xc)=%u  records *(+0x10)=0x%08x)",
                sheet.bossStatusDefaultAddr, kernel::ps2mem::readRegion32(sheet.bossStatusDefaultAddr + 0xc),
                kernel::ps2mem::readRegion32(sheet.bossStatusDefaultAddr + 0x10));
    } else {
        SDL_Log("[boss-status] SH_BossStatusDEFAULT NOT resolved -- g_bossStatusBase stays the "
                "undef marker (faithful un-linked state)");
    }
    // --- SH_GameObjectStatusDEFAULT: root module 26, the import bossStatInit (0x4010F4AC/B4)
    // hands to 0x4010F350, which sets each boss's flag (its row +0x14) from the type-0x303 rows.
    if (const uint32_t gos = sheet.rootSegmentExport("SH_GameObjectStatusDEFAULT")) {
        gamecore::g_gameObjectStatusBase = reinterpret_cast<std::uint32_t*>(static_cast<uintptr_t>(gos));
        SDL_Log("[boss-status] SH_GameObjectStatusDEFAULT resolved @0x%08x (count *(+0xc)=%u)", gos,
                kernel::ps2mem::readRegion32(gos + 0xc));
    }

    const int32_t sheetPoolHead = reinterpret_cast<const int32_t&>(sheetReqFreeHead());
    const int32_t sheetPoolTail = reinterpret_cast<const int32_t&>(sheetReqFreeTail());
    SDL_Log("initmanager: MANAGER subsystems ready (sheetPool: head=0x%08x tail=0x%08x)",
            static_cast<uint32_t>(sheetPoolHead), static_cast<uint32_t>(sheetPoolTail));
}

// Mirrors: MANAGER graphInit() (0x40213D80)
// Host boot-order coordinator, not a port: it calls manager::graphInit (render/graph_frame.h),
// the port of 0x40213D80, then does the host object-manager and camera bring-up below.
inline void graphInit() {
    auto& s = state();

    // Ported manager::graphInit handles the full PS2 call sequence plus
    // backend wiring (PC replacements for GS/DMA hardware writes).
    manager::graphInit(s.colorProg, s.texProg, s.s_texColor, s.width, s.height);

    {
        uint32_t omBlock =
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::kernel::ps2mem::mallocAlign(0, 0x40, 0x10)));
        manager::objectManagerResourceInfo = static_cast<int32_t>(omBlock);
        for (int i = 0; i < 7; ++i)
            ::kernel::isysInitGroup(static_cast<int32_t>(omBlock + i * 4));
    }

    {
        int32_t camAddr = manager::create_camera_obj(::kernel::rootPtn, 0, 0, 0.0f);  // 0x402db5d0
        if (camAddr != 0) {
            uint8_t* c = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(camAddr)));
            ::manager::CameraObj* const camObj = reinterpret_cast<::manager::CameraObj*>(c);
            const float eye[4] = {0.0f, 1.5f, 6.0f, 1.0f};
            const float fwd[4] = {0.0f, -0.20f, -1.0f, 0.0f};
            const float up[4] = {0.0f, 1.0f, 0.0f, 0.0f};
            std::memcpy(camObj->position, eye, 16);   // set_camera_position (0x402db9c8)
            manager::set_camera_direction(c, fwd);    // 0x402db9d8 (normalizes -> cam+0x1f0)
            manager::set_camera_up_direction(c, up);  // 0x402dba08 (normalizes -> cam+0x200)
            uint8_t* clip = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(camObj->clipScreen));
            if (clip) {
                manager::set_screen_size(clip, static_cast<int32_t>(s.width),
                                         static_cast<int32_t>(s.height));  // 0x402dccf8
                manager::set_view_angle(clip, 45.0f);                      // 0x402dcda0 (FOV degrees; the game
                                                                           // default — create_cameraman(45.0f);
                                                                           // 60 was a host invention)
                manager::update_clip_screen(clip);                         // 0x402dcfc8 (PS2 proj/scale matrices)
            }
            // View matrix (lookAt) -> cam+0x210, bgfx column-major (iosSetCameraMatrix normalizes).
            ::kernel::iosSetCameraMatrix(camObj->viewMatrix, eye, fwd, up);  // 0x4000cb18
            s.defaultCamObj = static_cast<uint32_t>(camAddr);
        }
    }

    manager::SetLayoutDisplayFlag(1);

    manager::set_screen_wide_and_progressive(0, 0);
    screenSizeScale() = 1.0f;

    if (AOM_DBG_ON(Bloom)) {
        auto& bloom = manager::getBloomBackend();
        bloom.active = true;
        bloom.init(static_cast<uint16_t>(s.width), static_cast<uint16_t>(s.height), render::createBlitProgram());
        manager::getSpriteBackend().viewId = 200;
        // The bloom scene target is window-sized and composited 1:1: no fixed render size.
        kernel::GsVramBackend::renderSize() = {};
    }

    // Host GS VRAM: the display as a framebuffer, render targets, textured path-1 primitives and
    // the screen-space model pass (kernel/render/gs_vram_backend.h).
    kernel::getGsVramBackend().init(render::createBlitProgram());
    kernel::getGsPath1Backend().setClipPrograms(render::createGsClipColorProgram(), render::createGsClipTexProgram(),
                                                render::createGsClipTexturedProgram());
    kernel::getGsPath1Backend().clipTexFetchProgram = render::createGsClipTexFetchProgram();
    kernel::getGsPath1Backend().clipTexPlainProgram = render::createGsClipTexPlainProgram();
    for (int tex = 0; tex < 2; ++tex)
        kernel::getGsPath1Backend().plainLeanProgram[tex] = render::createGsPlainLeanProgram(tex == 0);
    for (int blend = 0; blend < 2; ++blend) {
        kernel::getGsPath1Backend().readProgram[blend] = render::createGsReadProgram(blend != 0, false);
        if (bgfx::isValid(kernel::getGsPath1Backend().clipTexFetchProgram))
            kernel::getGsPath1Backend().readFetchProgram[blend] = render::createGsReadProgram(blend != 0, true);
    }
    if (AOM_DBG_ON(DiagGsPath1))
        SDL_Log("[gs-path1] reader variants: copy %d/%d, fetch %d/%d",
                bgfx::isValid(kernel::getGsPath1Backend().readProgram[0]),
                bgfx::isValid(kernel::getGsPath1Backend().readProgram[1]),
                bgfx::isValid(kernel::getGsPath1Backend().readFetchProgram[0]),
                bgfx::isValid(kernel::getGsPath1Backend().readFetchProgram[1]));
    kernel::getGsVramBackend().inputAttach = bgfx::getRendererType() == bgfx::RendererType::Vulkan &&
                                             bgfx::isValid(kernel::getGsPath1Backend().clipTexFetchProgram);
    kernel::getGsPath1Backend().depthProgram = render::createGsDepthProgram();
    kernel::getGsPath1Backend().setShadowProgram(render::createGsShadowProgram());
    kernel::getGsPath1Backend().setHazeProgram(render::createGsHazeProgram());
    kernel::getGsPath1Backend().setFadeProgram(render::createGsFadeProgram(), render::createGsFadePrismProgram());
    kernel::getGsPath1Backend().setSoftPrograms(render::createGsSoftDownProgram, render::createGsSoftBlurProgram,
                                                render::createGsSoftUpProgram);
    manager::getGsMeshBackend().screenProgram = render::createGsScreenProgram();
    manager::getGsMeshBackend().litProgram = render::createModelLitProgram();
    manager::getGsMeshBackend().makeFurProgram = &render::createModelFurProgram;
    manager::getGsMeshBackend().modelProgram = render::createModelTexProgram();
    for (int lit = 0; lit < 2; ++lit) {
        manager::getGsMeshBackend().geqProgram[lit] = render::createModelVariantProgram(lit != 0, true);
        manager::getGsMeshBackend().refProgram[lit] = render::createModelVariantProgram(lit != 0, false);
    }
    for (int m = 0; m < 2; ++m)
        for (int lit = 0; lit < 2; ++lit) {
            manager::getGsMeshBackend().geqFoldProgram[m][lit] = render::createModelFoldProgram(lit != 0, true, m != 0);
            manager::getGsMeshBackend().refFoldProgram[m][lit] =
                render::createModelFoldProgram(lit != 0, false, m != 0);
        }
    for (int form = 1; form < 4; ++form)
        for (int m = 0; m < 2; ++m)
            for (int lit = 0; lit < 2; ++lit) {
                manager::getGsMeshBackend().geqDrawProgram[form - 1][m][lit] =
                    render::createModelFoldProgram(lit != 0, true, m != 0, form);
                if (form == 1)
                    manager::getGsMeshBackend().refDrawProgram[m][lit] =
                        render::createModelFoldProgram(lit != 0, false, m != 0, form);
            }
    for (int lit = 0; lit < 2 && manager::GsMeshBackend::anisoOn(); ++lit) {
        manager::GsMeshBackend::AnisoForms& a = manager::getGsMeshBackend().aniso;
        a.geq[lit] = render::createModelAnisoProgram(lit != 0, true, false);
        a.ref[lit] = render::createModelAnisoProgram(lit != 0, false, false);
        a.geqFold[lit] = render::createModelAnisoProgram(lit != 0, true, true);
        a.refFold[lit] = render::createModelAnisoProgram(lit != 0, false, true);
        for (int form = 1; form < 4; ++form)
            a.geqDraw[form - 1][lit] = render::createModelAnisoProgram(lit != 0, true, true, form);
        a.refDraw[lit] = render::createModelAnisoProgram(lit != 0, false, true, 1);
    }
    // Made after the forms above and only while AOM_MODELTEX_ANISO2 is on, so with it off every program keeps its
    // handle.
    for (int lit = 0; lit < 2 && manager::GsMeshBackend::aniso2On(); ++lit) {
        manager::GsMeshBackend::AnisoForms& a = manager::getGsMeshBackend().aniso2;
        a.geq[lit] = render::createModelAnisoProgram(lit != 0, true, false, 0, true);
        a.ref[lit] = render::createModelAnisoProgram(lit != 0, false, false, 0, true);
        a.geqFold[lit] = render::createModelAnisoProgram(lit != 0, true, true, 0, true);
        a.refFold[lit] = render::createModelAnisoProgram(lit != 0, false, true, 0, true);
        for (int form = 1; form < 4; ++form)
            a.geqDraw[form - 1][lit] = render::createModelAnisoProgram(lit != 0, true, true, form, true);
        a.refDraw[lit] = render::createModelAnisoProgram(lit != 0, false, true, 1, true);
    }
    // lod_crossfade: made after every other model program, and only while it is on, so with it off every program
    // keeps its handle (bgfx sorts a view that is not sequential by program).
    manager::getGsMeshBackend().makeXfadeProgram = &render::createModelXfadeProgram;
    if (kernel::platform::lodCrossfadeOn())
        manager::getGsMeshBackend().makeXfadePrograms();

    s.graphReady = true;

    // PC debug UI — no PS2 equivalent, stays in runtime.h
    aom::dbg::uiInit();

    SDL_Log("graphInit: rendering backends wired (sprite=%d, fog=%d, imgui=%d)",
            manager::getSpriteBackend().initialized, manager::getFogBackend().initialized,
            aom::dbg::uiInitialized() ? 1 : 0);
}

inline void gamecoreInit() {
    // Initialize KERNEL fiber mode (must happen before any thread creation)
    kernel::platform::getKernelPlatform().threading.convertToFiber();

    gamecore::gamecore();

    auto& t = kernel::platform::getKernelPlatform().threading;
    int count = 0;
    for (int i = 1; i < kernel::platform::MAX_THREADS; i++)
        if (t.threads[i].active)
            count++;
    SDL_Log("gamecoreInit: %d KERNEL threads created", count);
}

inline void gamecoreTick() {
    kernel::isysDeleteObjManager();
    ::manager::coopPadMergeRestore();  // coop: block 0 back to port 0 before FlushPadHistory
    // 0x4001A130: initgc's hook, reinitNicoEntityWithTimer -- the frame clock and FlushPadHistory.
    kernel::iStart();
    ::manager::coopPadMergeApply();  // coop: any pad drives the menus and the pause
    kernel::sndSepTickProc();        // 0x4001A138
    aom::dbg::mcSaveHarnessTick(kernel::pad_backend_detail::tickCount());  // inert unless AOM_MC_SAVE_AT
    // 0x4001A140..58: the sub-thread task, execScript.
    kernel::platform::getKernelPlatform().threading.runSubThreadTask();
    // RETAIL-UPGRADE: replaces PREVIEW KERNEL GP loop -- RETAIL 0x4001B464..78 calls schedAdpcmFunc (0x400354C4),
    // a0 = 0, after sndSepTickProc; adpcmMgrInit stores the ADPCM task there.
    if (const std::uint32_t adpcmFunc = ::schedAdpcmFunc())
        aomcc_schedAdpcmFunc(adpcmFunc);

    // GP loop 0x4001A15C..84: the iScheduler task table, then its execution count.
    {
        std::uint32_t slot = cell::kernel::ischedulerTaskTable;       // 4001a15c/64
        for (std::int32_t left = 2; left >= 0; --left, slot += 8u) {  // 4001a160/7c/80/84
            const std::uint32_t func =
                *reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(slot));  // 4001a168
            if (func != 0u)                                                            // 4001a16c beql
                aomcc_ischedulerTask(func, *reinterpret_cast<std::int32_t*>(
                                               static_cast<std::uintptr_t>(slot + 4u)));  // 4001a174 jalr, a0 in ds
        }
        ++ischedulerExecCount();  // 4001a188..98
        // 4001a1a0..b4: wait while the ischedStop nesting count (0x400BA120) is non-zero.
        while (reinterpret_cast<volatile std::int32_t&>(ischedStopDepth()) != 0) {
        }
    }

    kernel::doit_letter_manager();

    // GP-loop garbage block, RETAIL KERNEL 0x4001B4E4..0x4001B5D4 (a block of the GP loop, not a
    // function, so it carries no exact-port banner the banner census would misattribute).
    // RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4001A1C4..0x4001A2A8 -- a pending force-garbage request runs the collector past the VBlank and time tests, and the collector clears it.
    // The heap garbage collector, in the idle time left once the game threads have yielded for the
    // frame (the GP thread is priority 45), hence after the tick. PREVIEW cells: one-shot 0x40033314,
    // schedGarbageDisableFlag 0x4003330C, vintr 0x400332FC, stamp 0x400BA110, time 0x400BA118.
    {
        auto cell = [](std::uint32_t addr) {
            return reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(addr));
        };
        std::uint64_t* const garbageTime = &::garbageTime();
        *garbageTime = 0;  // 4001b4e4 sd zero
        if (*cell(cell::kernel::schedGarbageSkipOnce) != 0 ||
            *cell(cell::kernel::schedGarbageDisableFlag) != 0) {  // 4001b4e8 / 4001b4f4
            kernel::iFinish();                                    // 4001b5c8
            *cell(cell::kernel::schedGarbageSkipOnce) = 0;        // 4001b5d0
        } else {
            const std::int32_t vintr = *cell(cell::kernel::vIntrCount);  // 4001b500
            while (kernel::iosChkGpDlTransExec() != 0) {
            }  // 4001b508..10
            bool run = true;                                     // 4001b51c (delay slot)
            if (kernel::schedForceGarbageRequest == 0) {         // 4001b514 / 4001b518
                run = false;                                     // 4001b528 (delay slot)
                if (vintr == *cell(cell::kernel::vIntrCount)) {  // 4001b520 / 4001b524
                    const std::uint64_t elapsed =
                        kernel::platform::iosGetTCountExtension() - vschedLastTCount();  // 4001b52c..3c
                    run = static_cast<float>(elapsed) < 2124999.75f;                     // 4001b540..7c
                }
            }
            if (run) {                                                                // 4001b580
                const std::uint64_t t0 = kernel::platform::iosGetTCountExtension();   // 4001b588
                kernel::iosMallocGarbageTickProc(&kernel::gcTimeBudgetCheck, vintr);  // 4001b59c
                kernel::schedForceGarbageRequest = 0;                                 // 4001b5a8 (delay slot)
                *garbageTime = kernel::platform::iosGetTCountExtension() - t0;        // 4001b5a4..b0
            }
            // initgc's hook, updateFrameTimersAndCounters: the frame counter and the finish stamps.
            kernel::iFinish();  // 4001b5b4
        }
    }
}

// ===================================================================
// Frame Loop — matches PS2 VSync-driven iStart/iFinish cycle
// ===================================================================

// PC enhancement (auto fit, GsVramBackend::autoFit): Hor+ off the game's 4:3 framing. A clip
// screen's width cs+0 becomes k times the game's, so update_clip_screen builds the projection, the
// screen matrix and with them the camera context's cull matrices for a display k times wider, at
// the focal length its height gives. cs+8 keeps the game's ratio, so the follow camera frames as in
// 4:3. The aspect cell 0x403139BC is held at its 4:3 value (the 16:9 option's vertical crop). Off
// gives both back.
inline void autoFitCamera(float k) {
    auto& s = state();
    struct Fit {
        int32_t gameW, hostW;
    };
    static std::unordered_map<uint32_t, Fit> s_fit;
    const bool on = kernel::GsVramBackend::autoFit();
    // Returns the clip screen's width over the game's, 0 without one.
    auto fitClip = [&](uint32_t camObj) -> float {
        if (camObj < 0x10000u)
            return 0.0f;
        const uint32_t cs = *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(camObj + 0x250u));
        if (cs < 0x10000u)
            return 0.0f;
        int32_t& w = *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(cs));
        auto it = s_fit.find(cs);
        if (it == s_fit.end() || w != it->second.hostW)
            it = s_fit.insert_or_assign(cs, Fit{w, w}).first;
        const int32_t want = on ? static_cast<int32_t>(std::lround(it->second.gameW * k)) : it->second.gameW;
        if (want != w && want > 0) {
            w = want;
            it->second.hostW = want;
            manager::update_clip_screen(reinterpret_cast<void*>(static_cast<uintptr_t>(cs)));
        }
        return it->second.gameW > 0 ? static_cast<float>(w) / static_cast<float>(it->second.gameW) : 0.0f;
    };
    // get_main_cameraman_camera_obj (0x401C58B8), with each handle checked before it is read.
    const int32_t* const mgr = &cameramanManagerAddr();
    const uint32_t cm = mgr[0] >= 0 ? static_cast<uint32_t>(mgr[2 + mgr[0]]) : 0u;
    const float mainScale =
        cm >= 0x10000u ? fitClip(*reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(cm))) : 0.0f;
    const float defaultScale = fitClip(s.defaultCamObj);
    if (const uint32_t p2 = kernel::platform::coop::view().cameraObj)  // coop: player 2's cameraman
        fitClip(p2);
    kernel::GsVramBackend::autoFitScale() = mainScale > 0.0f ? mainScale : (defaultScale > 0.0f ? defaultScale : 1.0f);

    struct Aspect {
        bool held = false;
        int32_t wide = 0, prog = 0;
        float game = 0.0f, host = 0.0f;
    };
    static Aspect s_aspect;
    float& cell = ::wideRatio();
    const int32_t wide = gamecore::_optionWorkChk(2), prog = gamecore::_optionWorkChk(6);
    Aspect& a = s_aspect;
    if (!(a.held && cell == a.host && wide == a.wide && prog == a.prog))
        a.game = cell;
    float want = a.game;
    // set_screen_wide_and_progressive's wide values (1.3333333 / 1.0) to its non-wide ones (1.0 / 0.75).
    if (on && wide != 0)
        want = a.game == 1.3333333f ? 1.0f : (a.game == 1.0f ? 0.75f : a.game);
    cell = want;
    a.held = want != a.game;
    a.host = want;
    a.wide = wide;
    a.prog = prog;
}

// AOM_HOLD_TWIN (kernel::GsVramBackend::holdTwinWanted): a held tick's blended pictures may draw into twin targets
// when at most one of its pictures draws at its own camera: not frozen, not the split's halves, not the measurement
// controls that redraw every replay, and in a frame-locked run one replay a tick at most.
inline bool holdTwinAllowed() {
    static const bool s_redraw =
        std::getenv("AOM_INTERP_REDRAW") != nullptr || std::getenv("AOM_DIAG_TICK_REPLAY") != nullptr;
    return kernel::GsVramBackend::holdTwinWanted() && !s_redraw && !::kernel::platform::gameFreeze().frozen &&
           !kernel::platform::coop::view().full &&
           (::kernel::platform::displayPacing().field > 0 || aom::dbg::tickReplays() <= 1);
}

inline void frameBegin() {
    auto& s = state();
    // frame_interpolation: the last tick's queue, held for replays, gives way to this tick's.
    manager::getGsMeshBackend().dropHeldTick();
    if (!s.photoFrame)
        kernel::getGsPath1Backend().hudDraws.clear();
    manager::getGsMeshBackend().holdTicks =
        kernel::platform::frameInterpolation() && !kernel::platform::catchUp().on && !s.photoFrame;
    kernel::getGsVramBackend().twinAllowed = holdTwinAllowed();
    if (!s.graphReady)
        return;

    // Delta time (PC platform — replaces PS2 VSync tick counting)
    uint32_t now = SDL_GetTicks();
    s.deltaTime = static_cast<float>(now - s.lastTicks) / 1000.0f;
    s.deltaTime = std::min(s.deltaTime, 0.1f);
    s.lastTicks = now;

    // PC platform: bgfx view setup and ImGui begin.
    // getSpriteBackend().beginFrame() is inside the ported manager::graphFrameInit(), called from
    // the cooperative scheduler.
    // coop: this frame's view player, and the display fitted to its half while split.
    if (!s.photoFrame) {
        kernel::platform::coop::areaLeave();
        gamecore::aom_coopViewFrameBegin();
        gamecore::aom_coopRegroupTick();
        gamecore::aom_netFrame();
        gamecore::aom_recordsTick();
        gamecore::aom_bossRushTick();
        gamecore::aom_achievementsTick();
        gamecore::aom_achievementsHardTick();
        gamecore::aom_statsTick();
        gamecore::aom_skinsTick();
        gamecore::restoredItemsTick();
        gamecore::aom_coopDemoHideTick();
        gamecore::aom_agroCoatTick();
        gamecore::aom_skinsLiveLookTick();
        manager::gameoverart::tick();
        manager::mapart::tick(gcGlobal()->pauseGame != 0);
    }
    {
        kernel::platform::coop::ViewState& view = kernel::platform::coop::view();
        if (manager::getBloomBackend().active) {  // the bloom composite fills the window
            view.split = false;
            view.full = false;
            view.player = 0;
            view.picture = view.pictureShow = false;
        }
        kernel::getGsPath1Backend().twoHalves = view.full;
        if (!view.full)
            manager::getGsMeshBackend().useSlot(0);
        manager::getGsMeshBackend().clearParkedTexLists();
        kernel::GsVramBackend::split() = {view.split, view.player};
        kernel::GsVramBackend::picture() = {view.picture, view.pictureShow, view.pictureFade};
        kernel::getGsVramBackend().pictureFrame();
    }
    kernel::GsVramBackend::reminiscenceOn() = ::gstatKaisouMode() != 0;  // reminiscence_43
    uint32_t dispW = 0, dispH = 0, visW = 0;
    kernel::GsVramBackend::fitDisplay(s.width, s.height, dispW, dispH, &visW);
    kernel::getGsVramBackend().visibleW = visW;  // coop: a split half shows these columns of the display
    if (!s.photoFrame)
        kernel::getGsPath1Backend().captionsAhead();
    autoFitCamera(static_cast<uint64_t>(dispW) * 3 > static_cast<uint64_t>(dispH) * 4 + 3
                      ? static_cast<float>(dispW) * 3.0f / (static_cast<float>(dispH) * 4.0f)
                      : 1.0f);
    bgfx::setViewRect(0, 0, 0, static_cast<uint16_t>(dispW), static_cast<uint16_t>(dispH));
    // The whole display buffer, bars included, to the PCRTC BGCOLOR; the game's DC clear sprite
    // then paints the image.
    bgfx::setViewClear(0, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, kernel::getGsVramBackend().bgColorRgba(), 1.0f, 0);
    kernel::getGsVramBackend().noteView0Clear(static_cast<uint16_t>(dispW), static_cast<uint16_t>(dispH));
    // touch() so view 0 and its clear run even on a frame where nothing submits to it.
    bgfx::touch(0);

    // Bloom: scene renders into the offscreen target when active.
    manager::getBloomBackend().beginFrame();
    {
        auto& bloom = manager::getBloomBackend();
        const bool bloomScene = bloom.initialized && bloom.active;
        kernel::getGsVramBackend().blurWorkFbp = static_cast<uint32_t>(kernel::getFrameBufferSizeFBP());
        kernel::getGsVramBackend().beginFrame(static_cast<uint16_t>(dispW), static_cast<uint16_t>(dispH),
                                              static_cast<uint16_t>(s.width), static_cast<uint16_t>(s.height),
                                              bloomScene ? bloom.m_sceneFB
                                                         : bgfx::FrameBufferHandle(BGFX_INVALID_HANDLE),
                                              bloomScene ? bloom.m_sceneTex : bgfx::TextureHandle(BGFX_INVALID_HANDLE));
    }

    // Host camera view+proj for bgfx view 0, so the GS->bgfx mesh seam (gs_mesh_backend)
    // frames registered models correctly. view = the lookAt at cam+0x210 (column-major);
    // proj = bgfx-NDC perspective from the camera FOV. Dormant until content draws.
    if (s.defaultCamObj) {
        const float* view = reinterpret_cast<const float*>(static_cast<uintptr_t>(s.defaultCamObj) + 0x210);
        float proj[16];
        bx::mtxProj(proj, 45.0f /*game default; was host 60*/, static_cast<float>(dispW) / static_cast<float>(dispH),
                    0.1f, 10000.0f, bgfx::getCaps()->homogeneousDepth);
        bgfx::setViewTransform(0, view, proj);
        kernel::getGsPath1Backend().setView0(view, proj);
        bgfx::setViewTransform(254, view, proj);
    }

    manager::debugDraw().begin();
    aom::dbg::uiBeginFrame(s.window);
}

// The emulated VBlank (INTC 2) on the wall clock, one per field (1001/60000 s, 1/50 s in the PAL
// displaymode): padRead raises the ones
// that are due, frameEnd holds a frame that would run more than half a field ahead of them. On the
// PS2 the GP frame waits for the VBlank, so the game can never outrun it, and the sound tick and
// Timer 0 (iosGetTCount) stay on one clock. Unused when frame-locked (headless, AOM_NO_FPS_CAP).
struct HostVBlankClock {
    std::int64_t last = 0;  // perf tick of the last VBlank raised, 0 before the first
    std::int64_t field = 0;
};
inline HostVBlankClock& hostVBlankClock() {
    static HostVBlankClock c;
    return c;
}

#if defined(__ANDROID__) && AOM_ANDROID_APK
// The app's background and foreground (android_lifecycle_backend.h), from the game loop and the import screen. Back in
// the foreground: the new surface, the VBlank clock restarted (padRead would count the fields of the whole pause, up to
// its bound of 4), the audio device checked. Settings need no write: SettingsBackend::save writes every change at once.
inline void hostAndroidAppEvent(const SDL_Event& e) {
    kernel::platform::androidNoteBackPress(e);
    kernel::platform::androidLogLifecycle(e);
    if (e.type == SDL_APP_WILLENTERBACKGROUND) {
        SDL_Log("[android-life] background %d at frame %u", ++kernel::platform::androidBackgroundCount(),
                static_cast<unsigned>(state().frameCount));
        std::fflush(stderr);
        kernel::spu2::pauseOutput();
    } else if (e.type == SDL_APP_DIDENTERFOREGROUND) {
        auto& s = state();
        int w = 0, h = 0;
        SDL_GetWindowSize(s.window, &w, &h);
        if (w > 0 && h > 0)
            resize(static_cast<uint32_t>(w), static_cast<uint32_t>(h));
        hostVBlankClock().last = 0;
        kernel::spu2::restartOutputIfStopped();
        SDL_Log("[android-life] foreground %d at frame %u, surface %dx%d, controller %s",
                kernel::platform::androidBackgroundCount(), static_cast<unsigned>(s.frameCount), w, h,
                hostControllerPresent() ? "yes" : "no");
    }
}
#endif

// kernel::g_waitForNextField: a VBlank raised while every EE thread is blocked mid-frame comes at the
// next field on the wall clock, not at once. A stall of 4 fields or more resyncs instead of waiting.
inline void hostWaitForNextField() {
    HostVBlankClock& vb = hostVBlankClock();
    if (vb.last == 0 || vb.field == 0)
        return;
    const std::int64_t target = vb.last + vb.field;
    const std::int64_t freq = static_cast<std::int64_t>(SDL_GetPerformanceFrequency());
    std::int64_t now = static_cast<std::int64_t>(SDL_GetPerformanceCounter());
    if (now - vb.last >= 4 * vb.field) {
        vb.last = now;
        return;
    }
    if (target - now > freq / 500)
        SDL_Delay(static_cast<std::uint32_t>((target - now - freq / 1000) * 1000 / freq));
    ::kernel::platform::hostSleepNear(static_cast<std::int64_t>(target));
    while (static_cast<std::int64_t>(SDL_GetPerformanceCounter()) < target) { /* busy-wait <2 ms */
    }
    vb.last = target;
}

// The window's display refresh, polled by dlSwap; 0 while unknown.
inline int& hostDisplayRefreshHz() {
    static int hz = 0;
    return hz;
}

// frame_interpolation (frame_rate Match Screen, Unlimited): the vsync'd swap (vsync off: the timer
// below, or nothing for Unlimited) paces the loop, one pass per display frame, and the VBlank
// clock decides how many GP passes are due. Each pass covers exactly one field (padRead, iosGetTCount),
// so the game does not see the display. Returns the passes due (1..4), 0 for a display frame that only
// replays the last tick, or -1 while the pacing is off: frame-locked runs (one field per pass
// already), AOM_NO_VSYNC without AOM_SIM_REFRESH_HZ, a Noop renderer and frame_rate 30. Of several
// passes only the last presents (setQuietPass), so a display at or below the field rate drains a backlog.
inline int blendSteps();
inline bool blendRoomOnePicture();
inline std::int64_t blendPacePeriod();
inline std::int64_t& blendPaceSlot();
inline kernel::BlendPace& blendRoomPace();
inline bool catchUpUpdate(std::int64_t now, std::int64_t field);
// AOM_INTERP_CADENCE=0 (measurement control): a field is due at its bare edge, as before the cadence.
inline bool paceCadence() {
    static const bool s_on = [] {
        const char* v = std::getenv("AOM_INTERP_CADENCE");
        return !(v != nullptr && std::strcmp(v, "0") == 0);
    }();
    return s_on;
}
inline std::int64_t displayPacedFieldsDue() {
    auto& paced = ::kernel::platform::displayPacing();
    const int simHz = aom::dbg::simulatedRefreshHz();
    static const bool s_noPacing = std::getenv("AOM_NO_FPS_CAP") != nullptr || std::getenv("AOM_HEADLESS") != nullptr ||
                                   (std::getenv("AOM_NO_VSYNC") != nullptr && simHz == 0);
    const bool hz50 =
        ::kernel::platform::displaymode() == 1 || ::kernel::platform::getKernelPlatform().vintr.movieClock50;
    const int refreshHz = simHz != 0 ? simHz : hostDisplayRefreshHz();
    if (s_noPacing || !::kernel::platform::frameInterpolation() || state().window == nullptr ||
        bgfx::getRendererType() == bgfx::RendererType::Noop || ::kernel::platform::frameRateCap() == 30) {
        paced = {};
        return -1;
    }
    HostVBlankClock& vb = hostVBlankClock();
    const std::int64_t freq = static_cast<std::int64_t>(::kernel::platform::getKernelPlatform().timer.perfFreq);
    vb.field = hz50 ? freq / 50 : freq * 1001 / 60000;
    if (catchUpUpdate(static_cast<std::int64_t>(SDL_GetPerformanceCounter()), vb.field)) {
        paced = {};
        return -1;
    }
    paced.field = vb.field;
    paced.refreshHz = refreshHz;
    // A late display frame (user, 2026-11-10): every due field is its own GP pass, back to back, at
    // most kMaxPasses; the fields past that are dropped, so the game slows down instead of spiralling.
    constexpr std::int64_t kMaxPasses = 4;
    // vsync off: the present does not wait, so Match Screen waits here for the display's refresh (the
    // field when the system does not report it); Unlimited does not wait at all.
    const bool vsync = simHz != 0 ? !aom::dbg::simulatedVsyncOff() : ::kernel::platform::hostVsync();
    // The middle step (kernel/render/blend_pace_backend.h): each picture starts at its own time.
    const std::int64_t slotPeriod = blendPacePeriod();
    if (slotPeriod == 0 && !vsync &&
        ::kernel::platform::frameRateLimit() == ::kernel::platform::FrameRateLimit::MatchScreen) {
        static std::int64_t s_nextFrame = 0;
        const std::int64_t period = refreshHz > 0 ? freq / refreshHz : vb.field;
        const std::int64_t t = static_cast<std::int64_t>(SDL_GetPerformanceCounter());
        if (s_nextFrame == 0 || t > s_nextFrame + period) {
            s_nextFrame = t;
        } else {
            if (s_nextFrame - t > freq / 500)
                SDL_Delay(static_cast<std::uint32_t>((s_nextFrame - t - freq / 1000) * 1000 / freq));
            ::kernel::platform::hostSleepNear(static_cast<std::int64_t>(s_nextFrame));
            while (static_cast<std::int64_t>(SDL_GetPerformanceCounter()) < s_nextFrame) { /* busy-wait <2 ms */
            }
        }
        s_nextFrame += period;
    }
    std::int64_t now = static_cast<std::int64_t>(SDL_GetPerformanceCounter());
    std::int64_t& slot = blendPaceSlot();
    if (slotPeriod == 0) {
        slot = 0;
    } else {
        const bool first = slot == 0;
        const float lagMs =
            static_cast<float>(static_cast<double>(now - slot - slotPeriod) * 1000.0 / static_cast<double>(freq));
        slot = first || now > slot + 2 * slotPeriod ? now : slot + slotPeriod;
        if (!first)
            blendRoomPace().noteStart(lagMs);
        if (slot - now > freq / 500)
            SDL_Delay(static_cast<std::uint32_t>((slot - now - freq / 1000) * 1000 / freq));
        ::kernel::platform::hostSleepNear(slot);
        while (static_cast<std::int64_t>(SDL_GetPerformanceCounter()) < slot) { /* busy-wait <2 ms */
        }
        now = slot;  // the picture is blended for the time it was due, not for when the loop came round
    }
    // Display frames that have shown the held tick, its GP pass's included.
    static std::int64_t s_shown = 0;
    if (vb.last == 0) {
        vb.last = now;
        s_shown = 1;
        return 1;
    }
    // On a display refreshing n times a field (blendSteps) the loop's start wanders by milliseconds against the
    // vblank, so at the bare field edge a tick got one display frame or three. The held tick's n-th display frame
    // takes the next field up to half a display period early, its earlier ones only half a period late.
    const bool displayRate =
        vsync || ::kernel::platform::frameRateLimit() == ::kernel::platform::FrameRateLimit::MatchScreen;
    std::int64_t due = now > vb.last ? (now - vb.last) / vb.field : 0;
    if (const int steps = slotPeriod == 0 && paceCadence() && displayRate && refreshHz > 0 ? blendSteps() : 0;
        steps >= 2) {
        const std::int64_t half = freq / refreshHz / 2;
        if (s_shown >= steps && due == 0 && now + half >= vb.last + vb.field)
            due = 1;
        else if (s_shown < steps)
            due = now - half > vb.last ? (now - half - vb.last) / vb.field : 0;
    }
    aom::dbg::frameTimingNotePace(
        static_cast<float>(static_cast<double>(now - vb.last - vb.field) * 1000.0 / static_cast<double>(freq)),
        static_cast<std::uint32_t>(s_shown));
    if (due > kMaxPasses) {
        due = kMaxPasses;
        vb.last = now;
    } else {
        vb.last += due * vb.field;
    }
    const auto& vram = kernel::getGsVramBackend();
    const auto& bloom = manager::getBloomBackend();
    static std::int64_t s_lastReplay = 0;
    if (due == 0 && refreshHz > 0 && vsync && slotPeriod == 0) {
        // A present that does not wait (AOM_NO_VSYNC with AOM_SIM_REFRESH_HZ) would replay the tick as
        // fast as the GPU runs: at most one replay per display refresh.
        const std::int64_t floor = s_lastReplay + freq / refreshHz - freq / 1000;
        if (floor - now > freq / 500)
            SDL_Delay(static_cast<std::uint32_t>((floor - now - freq / 1000) * 1000 / freq));
        ::kernel::platform::hostSleepNear(static_cast<std::int64_t>(floor));
        while (static_cast<std::int64_t>(SDL_GetPerformanceCounter()) < floor) { /* busy-wait <2 ms */
        }
    }
    if (due == 0)
        s_lastReplay = static_cast<std::int64_t>(SDL_GetPerformanceCounter());
    if (due == 0 && (blendRoomOnePicture() || !(manager::getGsMeshBackend().tickHeld || vram.canPresentAgain() ||
                                                (!vram.presentOwn && bloom.initialized && bloom.active)))) {
        // No picture to show again yet, or a held tick shown once: wait for the field.
        const std::int64_t target = vb.last + vb.field;
        if (target - now > freq / 500)
            SDL_Delay(static_cast<std::uint32_t>((target - now - freq / 1000) * 1000 / freq));
        ::kernel::platform::hostSleepNear(static_cast<std::int64_t>(target));
        while (static_cast<std::int64_t>(SDL_GetPerformanceCounter()) < target) { /* busy-wait <2 ms */
        }
        vb.last = target;
        due = 1;
    }
    s_shown = due > 0 ? 1 : s_shown + 1;
    aom::dbg::frameTimingNoteDue(static_cast<std::uint32_t>(due));
    paced.frameTime = slotPeriod != 0 ? slot : static_cast<std::int64_t>(SDL_GetPerformanceCounter());
    paced.lastField = vb.last;
    paced.due = due;
    paced.refreshHz = refreshHz;
    return due;
}

// frame_interpolation: a GP pass that is not its display frame's last submits nothing to the
// backbuffer (no present, bloom composite, ImGui or host cursor), so its bgfx::frame() does not present
// and does not wait for a vblank (bgfx D3D11 presents only when a view drew into the backbuffer).
inline bool& quietPass() {
    static bool q = false;
    return q;
}
inline void setQuietPass(bool quiet) {
    quietPass() = quiet;
    kernel::getGsVramBackend().quiet = quiet;
    manager::imguiBgfxSetQuiet(quiet);
}
// A quiet pass's bgfx frame drops its draws and blits (BGFX_DEBUG_IFH, tools/patches/bgfx_ifh_no_present.patch):
// the game, the queue and the uploads run, the GPU draws only the display frame's last pass, so a late display
// frame costs one GPU frame instead of one per pass. The GS targets keep the last drawn tick's picture, which the
// next tick's reads (frame copy, glow history) take for one tick. Not with split screen, whose halves alternate
// by tick. AOM_QUIET_PASS_DRAWS=1 (measurement) draws them as before.
inline bool quietPassDropsDraws() {
    static const bool s_draw = std::getenv("AOM_QUIET_PASS_DRAWS") != nullptr;
    const bgfx::RendererType::Enum r = bgfx::getRendererType();
    return !s_draw &&
           (r == bgfx::RendererType::Direct3D11 || r == bgfx::RendererType::Direct3D12 ||
            r == bgfx::RendererType::OpenGL || r == bgfx::RendererType::OpenGLES || r == bgfx::RendererType::Vulkan) &&
           !kernel::GsVramBackend::split().on && !kernel::platform::coop::view().full;
}

// The main thread's time in the GP pass being run, from notePass to its bgfx::frame(), without the pacing wait.
struct PassTime {
    std::int64_t begin = 0, waitBegin = 0;
};
inline PassTime& passTime() {
    static PassTime t;
    return t;
}
// frame_interpolation: the camera blend (kernel/render/camera_interp_backend.h). The field of the
// display frame's GP pass `pass` of `due`.
inline std::int64_t& passTickField() {
    static std::int64_t t = 0;
    return t;
}
inline void notePass(std::int64_t pass, std::int64_t due) {
    const auto& paced = ::kernel::platform::displayPacing();
    passTime().begin = static_cast<std::int64_t>(SDL_GetPerformanceCounter());
    kernel::getGsVramBackend().frameDropped = quietPass() && quietPassDropsDraws();
    passTickField() = paced.field != 0 ? paced.lastField - (due - 1 - pass) * paced.field : 0;
    kernel::cameraInterp().keyed = false;
    manager::getGsMeshBackend().rigid.alpha = 1.0f;
}
// Only on a display faster than the sim, where display frames fall between ticks.
inline bool cameraBlendOn() {
    if (!::kernel::platform::frameInterpolation() || !kernel::cameraInterpEnabled())
        return false;
    static const bool s_steps = std::getenv("AOM_INTERP_STEPS") != nullptr;
    if (kernel::cameraInterpForcedAlpha() >= 0.0f || s_steps)
        return true;
    const auto& paced = ::kernel::platform::displayPacing();
    if (paced.field <= 0 || paced.refreshHz <= 0)
        return false;
    const double fieldHz =
        static_cast<double>(::kernel::platform::getKernelPlatform().timer.perfFreq) / static_cast<double>(paced.field);
    return paced.refreshHz > fieldHz * 1.05;
}
// A display refreshing a whole number n >= 2 of times per field (120 Hz on the 59.94 Hz sim): the held tick's k-th
// display frame blends at (k + 1) / n, so its last one before the next tick shows the tick itself and leaves the GS
// targets and the display holding the tick's picture, and restoreHeldTickPicture has nothing to draw. 0 otherwise
// (the blend follows the clock). AOM_INTERP_PHASE=0 (measurement control): always the clock. AOM_INTERP_STEPS=<n>
// (debug captures, frame-locked with AOM_TICK_REPLAYS=<n - 1>): n.
inline int blendSteps() {
    static const bool s_off = [] {
        const char* v = std::getenv("AOM_INTERP_PHASE");
        return v != nullptr && std::strcmp(v, "0") == 0;
    }();
    static const int s_forced = [] {
        const char* v = std::getenv("AOM_INTERP_STEPS");
        return v != nullptr ? std::max(0, std::atoi(v)) : 0;
    }();
    if (s_forced >= 2)
        return s_forced;
    const auto& paced = ::kernel::platform::displayPacing();
    if (s_off || paced.field <= 0 || paced.refreshHz <= 0)
        return 0;
    const double ratio = static_cast<double>(paced.refreshHz) * static_cast<double>(paced.field) /
                         static_cast<double>(::kernel::platform::getKernelPlatform().timer.perfFreq);
    const long n = std::lround(ratio);
    return n >= 2 && std::fabs(ratio - static_cast<double>(n)) <= 0.02 ? static_cast<int>(n) : 0;
}
// AOM_INTERP_FRACTIONAL: 1 (default) the room and the blend ahead at a fractional ratio (blendRatio); 0 the clock's
// alpha, its restore before each pass and no room there, as before; clock / ahead (measurement): the room never / always
// runs the blend ahead.
enum class Fractional { Off, On, Clock, Ahead };
inline Fractional interpFractional() {
    static const Fractional s_mode = [] {
        const char* v = std::getenv("AOM_INTERP_FRACTIONAL");
        if (v == nullptr)
            return Fractional::On;
        if (std::strcmp(v, "0") == 0)
            return Fractional::Off;
        if (std::strcmp(v, "clock") == 0)
            return Fractional::Clock;
        if (std::strcmp(v, "ahead") == 0)
            return Fractional::Ahead;
        return Fractional::On;
    }();
    return s_mode;
}
// A display refreshing a fractional number r > 1.05 of times a field (144 Hz: 2.40, 165 Hz: 2.75), where blendSteps is
// 0: r, else 0. A tick is shown there in floor(r) or ceil(r) display frames.
inline double blendRatio() {
    static const bool s_phaseOff = [] {
        const char* v = std::getenv("AOM_INTERP_PHASE");
        return v != nullptr && std::strcmp(v, "0") == 0;
    }();
    const auto& paced = ::kernel::platform::displayPacing();
    if (interpFractional() == Fractional::Off || s_phaseOff || paced.field <= 0 || paced.refreshHz <= 0 ||
        blendSteps() > 0)
        return 0.0;
    const double ratio = static_cast<double>(paced.refreshHz) * static_cast<double>(paced.field) /
                         static_cast<double>(::kernel::platform::getKernelPlatform().timer.perfFreq);
    return ratio > 1.05 && std::fabs(ratio - std::round(ratio)) > 0.02 ? ratio : 0.0;
}
// Match Screen's room for the in-between pictures: what one picture that
// draws the scene costs the GPU, from bgfx's frame timer over the last kSamples such pictures (a frame that presents
// the display again, or a quiet pass that drops its draws, is not one). While one picture a tick already fills the GPU
// (n pictures a field would take kFull fields or more) no blend is tried, and a try ends at the tick its pictures stop
// fitting, so no try costs a missed picture and its restore; the tries resume once n pictures would take kFree fields
// or less. Between the two (the GPU clock drops with the load, so a held tick reads dearer than it would be at the
// clock a try raises) one try is let through every kProbeTicks ticks, and a miss within its first kProbeLen blended
// ticks holds the tries off again. While held, a tick is shown once, as frame_rate 60 shows it: the display frames
// between two fields present nothing (blendRoomOnePicture), so a GPU-bound tick does not also wait for a second present.
// While held, pictures may still be drawn at a longer interval that fits (kernel/render/blend_pace_backend.h).
// At a fractional ratio r (blendRatio) n is r, and a tick shown in fewer than floor(r) display frames, or drawn by a
// quiet pass, is a miss. AOM_INTERP_ROOM=0: tried every kSnapTicks ticks and every display frame presents, as before.
// AOM_INTERP_ROOM_FULL / _FREE, AOM_INTERP_ROOM_PRESENT=1 (a held tick presented again; measurement).
struct BlendRoom {
    static constexpr int kRing = 16;
    static constexpr int kSamples = 9;
    std::uint32_t ringFrame[kRing] = {};
    bool ringScene[kRing] = {};
    std::uint32_t lastGpuFrame = 0;
    float gpuMs[kSamples] = {};
    int head = 0, count = 0;
    bool held = false;
    float costMs = -1.0f;    // the median of gpuMs, -1 while there are fewer than kSamples
    float fields = -1.0f;    // n pictures at costMs, in fields
    int tryTicks = 0;        // blended ticks of the try in progress
    int bandTicks = 0;       // held ticks between kFree and kFull since the hold or the last probe
    bool probe = false;      // the try in progress is a probe
    bool ahead = false;      // blendRoomAhead: the held tick blends a display period ahead of the clock
    bool quietTick = false;  // the held tick was drawn by a quiet pass
    kernel::BlendPace pace;
    std::int64_t slot = 0;  // when the picture being drawn was due to start, 0 while `pace` is off
    float passMs = 0.0f;    // from a tick's slot to its hand-over: follows a rise at once, a fall slowly
};
inline BlendRoom& blendRoom() {
    static BlendRoom r;
    return r;
}
inline bool blendRoomOn() {
    static const bool s_on = [] {
        const char* v = std::getenv("AOM_INTERP_ROOM");
        return !(v != nullptr && std::strcmp(v, "0") == 0);
    }();
    return s_on;
}
// After each bgfx::frame() of a display frame: `frameNo` its number, `scene` whether it drew the scene.
inline void noteFrameSubmitted(std::uint32_t frameNo, bool scene) {
    BlendRoom& r = blendRoom();
    r.ringFrame[frameNo % BlendRoom::kRing] = frameNo;
    r.ringScene[frameNo % BlendRoom::kRing] = scene;
    aom::dbg::frameTimingNoteRoom(frameNo, r.costMs,
                                  kernel::platform::catchUp().on ? 4u
                                  : r.pace.on                    ? 3u
                                  : r.held                       ? 1u
                                  : r.ahead                      ? 2u
                                                                 : 0u);
    const bgfx::Stats* st = bgfx::getStats();
    if (st == nullptr || st->gpuTimerFreq <= 0 || st->gpuFrameNum == r.lastGpuFrame ||
        st->gpuTimeEnd <= st->gpuTimeBegin)
        return;
    r.lastGpuFrame = st->gpuFrameNum;
    const std::uint32_t slot = st->gpuFrameNum % BlendRoom::kRing;
    if (r.ringFrame[slot] != st->gpuFrameNum || !r.ringScene[slot])
        return;
    r.gpuMs[r.head] = static_cast<float>(static_cast<double>(st->gpuTimeEnd - st->gpuTimeBegin) * 1000.0 /
                                         static_cast<double>(st->gpuTimerFreq));
    r.head = (r.head + 1) % BlendRoom::kSamples;
    r.count = std::min(r.count + 1, BlendRoom::kSamples);
    if (r.count == BlendRoom::kSamples) {
        float s[BlendRoom::kSamples];
        std::copy(std::begin(r.gpuMs), std::end(r.gpuMs), s);
        std::nth_element(s, s + BlendRoom::kSamples / 2, s + BlendRoom::kSamples);
        r.costMs = s[BlendRoom::kSamples / 2];
    }
}
// kernel/platform/catch_up_backend.h. AOM_CATCH_UP=0 (measurement control): never.
inline bool catchUpUpdate(std::int64_t now, std::int64_t field) {
    static const bool s_on = [] {
        const char* v = std::getenv("AOM_CATCH_UP");
        return !(v != nullptr && std::strcmp(v, "0") == 0);
    }();
    static std::int64_t s_last = 0;
    const double toMs = 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
    const float since = s_last != 0 ? static_cast<float>(static_cast<double>(now - s_last) * toMs) : 0.0f;
    s_last = now;
    return s_on &&
           kernel::platform::catchUp().update(since, static_cast<float>(static_cast<double>(field) * toMs),
                                              blendRoom().costMs * (kernel::platform::coop::view().full ? 2.0f : 1.0f));
}
inline float blendRoomFree() {
    static const float s_free = [] {
        const char* v = std::getenv("AOM_INTERP_ROOM_FREE");
        return v != nullptr ? std::strtof(v, nullptr) : 1.1f;
    }();
    return s_free;
}
// Once a tick, under blendSteps or blendRatio: whether the blend tries are held off. `steps`: the display frames a
// field (n, or the fractional r); `missed`: the last tick missed a picture.
inline bool blendRoomHeld(float steps, bool missed) {
    constexpr int kProbeTicks = 600, kProbeLen = 30;
    BlendRoom& r = blendRoom();
    const auto& paced = ::kernel::platform::displayPacing();
    if (!blendRoomOn() || paced.field <= 0 || r.costMs < 0.0f) {
        r.held = false;
        r.fields = -1.0f;
        return false;
    }
    static const float s_full = [] {
        const char* v = std::getenv("AOM_INTERP_ROOM_FULL");
        return v != nullptr ? std::strtof(v, nullptr) : 1.3f;
    }();
    const float s_free = blendRoomFree();
    const float fieldMs =
        static_cast<float>(static_cast<double>(paced.field) * 1000.0 /
                           static_cast<double>(::kernel::platform::getKernelPlatform().timer.perfFreq));
    r.fields = r.costMs * steps / fieldMs;
    if (r.held) {
        r.held = r.fields > s_free && !(r.fields < s_full && ++r.bandTicks >= kProbeTicks);
        r.probe = !r.held && r.fields > s_free;
    } else {
        r.held = r.fields >= s_full || (r.probe && missed);
        if (r.held || r.tryTicks > kProbeLen)
            r.probe = false;
    }
    if (!r.held)
        r.bandTicks = 0;
    return r.held;
}
// Once a tick, after blendRoomHeld said `held`: whether pictures are drawn at BlendPace's interval. Not with split
// screen, whose halves each key a tick, and not on Android, where it is not measured.
// AOM_INTERP_PACE=0 (measurement control): a held tick is always shown once.
inline bool blendPaceUpdate([[maybe_unused]] bool held) {
#ifdef __ANDROID__
    return false;
#else
    static const bool s_on = [] {
        const char* v = std::getenv("AOM_INTERP_PACE");
        return !(v != nullptr && std::strcmp(v, "0") == 0);
    }();
    BlendRoom& r = blendRoom();
    const auto& view = kernel::platform::coop::view();
    const auto& paced = ::kernel::platform::displayPacing();
    const float perMs = static_cast<float>(::kernel::platform::getKernelPlatform().timer.perfFreq) / 1000.0f;
    const bool vsync =
        aom::dbg::simulatedRefreshHz() != 0 ? !aom::dbg::simulatedVsyncOff() : ::kernel::platform::hostVsync();
    return r.pace.update(held && s_on && !view.full && !view.split, vsync, static_cast<float>(paced.refreshHz),
                         r.costMs, static_cast<float>(paced.field) / perMs, r.passMs);
#endif
}
// The interval on the performance counter, 0 while each refresh or each tick has its picture.
inline std::int64_t blendPacePeriod() {
    const kernel::BlendPace& p = blendRoom().pace;
    return p.on ? static_cast<std::int64_t>(static_cast<double>(p.periodMs) / 1000.0 *
                                            static_cast<double>(SDL_GetPerformanceFrequency()))
                : 0;
}
inline kernel::BlendPace& blendRoomPace() {
    return blendRoom().pace;
}
inline std::int64_t& blendPaceSlot() {
    return blendRoom().slot;
}
// Before the bgfx::frame() that presents. A tick's picture takes milliseconds longer to get here than a replay's, so
// every picture is handed over the longer time after its slot (BlendPace::handOverMs).
inline void blendPaceHandOver(bool pass) {
    BlendRoom& r = blendRoom();
    const std::int64_t now = static_cast<std::int64_t>(SDL_GetPerformanceCounter());
    const std::int64_t freq = static_cast<std::int64_t>(SDL_GetPerformanceFrequency());
    const auto& paced = ::kernel::platform::displayPacing();
    if (pass && paced.field > 0 && paced.due == 1) {
        const float ms =
            static_cast<float>(static_cast<double>(now - paced.frameTime) * 1000.0 / static_cast<double>(freq));
        r.passMs += (ms - r.passMs) * (ms > r.passMs ? 0.25f : 0.02f);
    }
    if (r.slot == 0)
        return;
    const std::int64_t target = r.slot + static_cast<std::int64_t>(static_cast<double>(r.pace.handOverMs(r.passMs)) /
                                                                   1000.0 * static_cast<double>(freq));
    if (target - now > freq / 500)
        SDL_Delay(static_cast<std::uint32_t>((target - now - freq / 1000) * 1000 / freq));
    ::kernel::platform::hostSleepNear(target);
    while (static_cast<std::int64_t>(SDL_GetPerformanceCounter()) < target) { /* busy-wait <2 ms */
    }
}
// Once a tick at a fractional ratio r, after blendRoomHeld: the clock's blend leaves the tick's last display frame
// between two ticks, so the tick's own picture is drawn again before the next pass (restoreHeldTickPicture), r + 1
// pictures a field. While those would take more than kFree fields (the room measuring), the tick blends one display
// period ahead of the clock instead: its last display frame before the next field shows the tick itself, as
// blendSteps' (k + 1) / n does, r pictures a field; the motion is then uneven by up to a display period.
inline bool blendRoomAhead(double ratio) {
    BlendRoom& r = blendRoom();
    const Fractional mode = interpFractional();
    r.ahead = !r.held &&
              (mode == Fractional::Ahead || (mode == Fractional::On && r.fields >= 0.0f &&
                                             r.fields * static_cast<float>((ratio + 1.0) / ratio) > blendRoomFree()));
    return r.ahead;
}
inline bool blendRoomOnePicture() {
    static const bool s_present = std::getenv("AOM_INTERP_ROOM_PRESENT") != nullptr;
    return !s_present && blendRoom().held && kernel::cameraInterp().snapTick;
}
inline void applyCamera(const float* view, const float* proj) {
    bgfx::setViewTransform(0, view, proj);
    kernel::getGsPath1Backend().setView0(view, proj);
    bgfx::setViewTransform(254, view, proj);
}
// The held tick drawn at the display frame's alpha (a replay) or at the pass's (the tick's own draw).
inline void applyBlendedCamera(bool replay) {
    auto& ci = kernel::cameraInterp();
    const float forced = kernel::cameraInterpForcedAlpha();
    const int steps = forced >= 0.0f ? 0 : blendRoom().pace.on ? 0 : blendSteps();
    const auto& paced = ::kernel::platform::displayPacing();
    const bool fractional = forced < 0.0f && steps == 0 && !blendRoom().pace.on && blendRatio() > 0.0;
    const std::int64_t at =
        paced.frameTime +
        (fractional && blendRoom().ahead
             ? static_cast<std::int64_t>(::kernel::platform::getKernelPlatform().timer.perfFreq) / paced.refreshHz
             : 0);
    const float alpha = forced >= 0.0f ? (replay ? forced : 1.0f)
                        : steps > 0
                            ? (ci.snapTick || ci.alphaAt(paced.frameTime) >= 1.0f
                                   ? 1.0f
                                   : std::min(1.0f, static_cast<float>(ci.framesShown + 1) / static_cast<float>(steps)))
                        : fractional && ci.snapTick ? 1.0f
                                                    : ci.alphaAt(at);
    float view[16], proj[16];
    const bool off = ci.blend(alpha, view, proj);
    applyCamera(view, proj);
    if (off)
        kernel::getGsPath1Backend().blendFlareFrom(ci.cur[ci.heldView].view, ci.cur[ci.heldView].proj);
    // The rigid objects take the camera's alpha and cut.
    manager::getGsMeshBackend().rigid.alpha = off ? std::max(alpha, 0.0f) : 1.0f;
    ci.offTick |= off;
    ci.blendedDraws += off ? 1u : 0u;
    if (off)
        aom::dbg::frameTimingNoteKind(8);
}
// After the GP pass: key the camera the tick drew with, from the view player's context.
inline void noteCameraTick(const std::uint8_t* ctx, const float* proj) {
    kernel::CameraTickSignals sig;
    auto cellI32 = [](std::uint32_t a) {
        return *reinterpret_cast<const std::int32_t*>(static_cast<std::uintptr_t>(a));
    };
    sig.resetSw = cellI32(cell::manager::cameraResetSw);
    sig.nowLoading = ::kernel::platform::getKernelPlatform().nowLoadingFlag;
    sig.reinitRequest = cellI32(cell::manager::frameBufferReInitRequest);
    sig.displaymode = ::kernel::platform::displaymode();
    for (int i = 0; i < 10; ++i)
        sig.lwsParam[i] =
            cellI32(static_cast<std::uint32_t>(cell::manager::cameraLwsSlots) + static_cast<std::uint32_t>(i) * 0xC0u);
    const auto& paced = ::kernel::platform::displayPacing();
    auto& ci = kernel::cameraInterp();
    std::int64_t field = paced.field, t = passTickField();
    if (field <= 0) {  // frame-locked: one field per pass
        const std::int64_t freq = static_cast<std::int64_t>(::kernel::platform::getKernelPlatform().timer.perfFreq);
        field = ::kernel::platform::displaymode() == 1 ? freq / 50 : freq * 1001 / 60000;
        t = static_cast<std::int64_t>(ci.tickNo + 1) * field;
    }
    const auto& view = kernel::platform::coop::view();
    ci.noteTick(kernel::platform::coop::viewPlayer(), view.split,
                reinterpret_cast<const ::manager::CameraContext*>(ctx)->viewMatrix, proj, t, field, sig);
    // Under blendSteps a tick shown in fewer than its n display frames (the GPU missed one) starts kSnapTicks ticks
    // drawn at their own camera only, each shown again by presentAgain without a draw: the sim keeps its speed and the
    // picture its pace, instead of every tick costing a blended draw and a restore. Then the blend is tried again.
    // At a fractional ratio only the room reads a miss: a held tick draws at its own camera and is shown once.
    constexpr int kSnapTicks = 30;
    const int steps = blendSteps();
    const double ratio = steps > 0 ? 0.0 : blendRatio();
    BlendRoom& room = blendRoom();
    const bool wasPaced = room.pace.on;
    const bool missed =
        steps > 0 && !wasPaced && !ci.snapTick && ci.framesShown + 1 < static_cast<std::uint32_t>(steps);
    const bool missedRatio = ratio > 0.0 && !wasPaced && !ci.snapTick &&
                             (ci.framesShown + 1 < static_cast<std::uint32_t>(ratio) || room.quietTick);
    if (missed)
        ci.snapLeft = kSnapTicks;
    else if (ci.snapLeft > 0)
        --ci.snapLeft;
    const bool held = steps > 0     ? blendRoomHeld(static_cast<float>(steps), missed)
                      : ratio > 0.0 ? blendRoomHeld(static_cast<float>(ratio), missedRatio)
                                    : false;
    if (steps > 0 && held)
        ci.snapLeft = std::max(ci.snapLeft, 1);
    ci.snapTick = steps > 0 ? ci.snapLeft > 0 : held;
    room.ahead = false;
    if (ratio > 0.0)
        blendRoomAhead(ratio);
    if (blendPaceUpdate(held)) {
        ci.snapLeft = 0;
        ci.snapTick = false;
    }
    room.quietTick = quietPass();
    room.tryTicks = ci.snapTick || room.pace.on ? 0 : room.tryTicks + 1;
    ci.offTick = false;
    ci.framesShown = 0;
    auto& rigid = manager::getGsMeshBackend().rigid;
    rigid.alpha = 1.0f;
    rigid.requested = false;
    // AOM_INTERP_NO_RIGID (debug control): the camera blends, the rigid and skinned objects stay at the
    // tick. AOM_INTERP_NO_SKIN: the skinned objects stay at the tick.
    static const bool s_noRigid = std::getenv("AOM_INTERP_NO_RIGID") != nullptr;
    static const bool s_noSkin = std::getenv("AOM_INTERP_NO_SKIN") != nullptr;
    const bool objects = cameraBlendOn() && !s_noRigid;
    if (objects) {
        const kernel::CameraKey& p = ci.prev[ci.heldView];
        rigid.request(ci.heldView, ci.cur[ci.heldView].tick, p.valid ? p.tick : 0u);
    }
    // The next tick's skinning keeps its vertices for the pairing (ModelRenderer::applyWorldPalette).
    manager::ModelRenderer::keepSkinTick = objects && !s_noSkin;
    static const bool s_diag = std::getenv("AOM_DIAG_CAMINTERP") != nullptr;
    if (s_diag) {
        const kernel::CameraKey& k = ci.cur[ci.heldView];
        std::fprintf(
            stderr,
            "[cam-interp] tick=%u frame=%u view=%d eye=(%.3f,%.3f,%.3f) moved=%.4f turned=%.3f f=%.4f resetSw=%d cut=%s\n",
            k.tick, state().frameCount, ci.heldView, k.eye[0], k.eye[1], k.eye[2], k.moved, k.turned, k.proj[0],
            sig.resetSw, k.cut ? k.cut : "-");
        if (k.tick % 600 == 0)
            std::fprintf(stderr, "[cam-interp] tick=%u blended draws=%u restores=%u flare haloes=%u moved=%u\n", k.tick,
                         ci.blendedDraws, ci.restores, kernel::getGsPath1Backend().flareBlend.halos,
                         kernel::getGsPath1Backend().flareBlend.moved);
    }
}
// coop_split_render = full: the frame's two halves, P1's then
// P2's, each a layered replay of its own queue from its own camera context into its half texture, in its own
// bgfx frame (the first one presents nothing), so each half takes the views, view 0 and the fixed views as one
// frame does. Debug lines and ImGui go into the second.
struct Halves {
    bool copyPending = false;
    uint64_t copyFrame = 0, copyScissor = 0;
    kernel::CameraTickSignals last{};
    bool haveLast = false, lwsChangedLast = false;
};
inline Halves& halves() {
    static Halves h;
    return h;
}
// The live camera context holds `player`'s for a half's replay.
struct HalfCameraScope {
    alignas(16) std::uint8_t keep[kernel::platform::coop::kCameraContextSize];
    bool swapped = false;
    explicit HalfCameraScope(int player) {
        kernel::platform::coop::ViewState& v = kernel::platform::coop::view();
        if (player == 0 || !v.viewCtxValid || v.ctx == nullptr)
            return;
        std::memcpy(keep, v.ctx, sizeof(keep));
        std::memcpy(v.ctx, v.viewCtx, sizeof(keep));
        swapped = true;
    }
    ~HalfCameraScope() {
        if (swapped)
            std::memcpy(kernel::platform::coop::view().ctx, keep, sizeof(keep));
    }
    HalfCameraScope(const HalfCameraScope&) = delete;
    HalfCameraScope& operator=(const HalfCameraScope&) = delete;
};
inline void selectHalf(int half) {
    manager::getGsMeshBackend().useSlot(half);
    kernel::platform::coop::view().player = half;
    kernel::GsVramBackend::split().player = half;
}
// The GP pass's replay of half `half`; `last` presents.
inline void submitHalf(int half, bool last) {
    auto& h = halves();
    auto& ci = kernel::cameraInterp();
    selectHalf(half);
    const HalfCameraScope cam(half);
    const kernel::platform::coop::OtherAreaScope area(half);
    if (uint8_t* ctx = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(manager::g_cameraContextArray[0]))) {
        float proj[16];
        kernel::GsPath1Backend::hostProjOfClip(reinterpret_cast<const ::manager::CameraContext*>(ctx)->clipMatrix,
                                               proj);
        applyCamera(reinterpret_cast<const ::manager::CameraContext*>(ctx)->viewMatrix, proj);
        if (::kernel::platform::frameInterpolation()) {
            // Both halves key against the cut signals of the tick before.
            if (last) {
                ci.last = h.last;
                ci.haveLast = h.haveLast;
                ci.lwsChangedLast = h.lwsChangedLast;
            } else {
                h.last = ci.last;
                h.haveLast = ci.haveLast;
                h.lwsChangedLast = ci.lwsChangedLast;
            }
            noteCameraTick(ctx, proj);
            if (!quietPass() && cameraBlendOn())
                applyBlendedCamera(false);
        }
    }
    auto& vram = kernel::getGsVramBackend();
    vram.frameCopyPending = h.copyPending;
    vram.frameCopyFrame = h.copyFrame;
    vram.frameCopyScissor = h.copyScissor;
    vram.quiet = quietPass() || !last;
    manager::getGsMeshBackend().submitLayered();
    vram.quiet = quietPass();
}
inline void submitFirstHalf() {
    auto& h = halves();
    auto& vram = kernel::getGsVramBackend();
    kernel::platform::coop::closeReplayWindow();
    h.copyPending = vram.frameCopyPending;
    h.copyFrame = vram.frameCopyFrame;
    h.copyScissor = vram.frameCopyScissor;
    submitHalf(0, false);
    // Here and before every bgfx::frame below: bgfx takes the skinned vertices by reference.
    manager::ModelRenderer::finishAllSkins();
    bgfx::frame();
    bgfx::touch(0);
    manager::debugDraw().submit(254, state().colorProg);
    if (!quietPass())
        manager::imguiBgfxSubmitAgain();
}
inline void submitSecondHalf() {
    const int tickPlayer = kernel::platform::coop::view().frame & 1u;
    submitHalf(1, true);
    manager::getGsMeshBackend().finishFrame();
    selectHalf(tickPlayer);
}
// A display frame with no GP pass (or the restore before one): each held half again, the first in its own frame.
template <typename Replay> inline void replayHalves(Replay&& replayOne) {
    for (int half = 0; half < 2; ++half) {
        selectHalf(half);
        kernel::cameraInterp().heldView = half;
        const HalfCameraScope cam(half);
        const kernel::platform::coop::OtherAreaScope area(half);
        kernel::getGsVramBackend().quiet = quietPass() || half == 0;
        replayOne(half);
        if (half == 0) {
            manager::ModelRenderer::finishAllSkins();
            bgfx::frame();
            bgfx::touch(0);
            aom::dbg::takeDeferredShot();  // a replay capture of the presented frame, not of this one
        }
    }
    kernel::getGsVramBackend().quiet = quietPass();
    selectHalf(static_cast<int>(kernel::platform::coop::view().frame & 1u));
}

// Before the next GP pass: a held tick last drawn through a blended camera is drawn once more through
// its own, quietly, so the GS targets and the display (the next tick's frame copy reads it) hold the
// tick's picture again. AOM_INTERP_NO_RESTORE (debug control) skips it.
inline void restoreHeldTickPicture() {
    auto& ci = kernel::cameraInterp();
    if (!ci.offTick)
        return;
    ci.offTick = false;
    // At BlendPace's interval most ticks end on an in-between picture, and drawing their own too would cost what the
    // interval saves. The next tick then reads the in-between picture (commitTwins), less than a tick away.
    if (blendRoom().pace.on)
        return;
    if (!manager::getGsMeshBackend().tickHeld || !ci.keyed || kernel::platform::hostGetEnv("AOM_INTERP_NO_RESTORE"))
        return;
    ++ci.restores;
    aom::dbg::frameTimingNoteKind(2);
    if (kernel::platform::coop::view().full) {
        setQuietPass(true);
        replayHalves([&](int half) {
            const kernel::CameraKey& k = ci.cur[half];
            applyCamera(k.view, k.proj);
            manager::getGsMeshBackend().rigid.alpha = 1.0f;
            manager::getGsMeshBackend().replayHeldTick();
        });
        manager::ModelRenderer::finishAllSkins();
        bgfx::frame();
        setQuietPass(false);
        return;
    }
    const kernel::CameraKey& k = ci.cur[ci.heldView];
    applyCamera(k.view, k.proj);
    manager::getGsMeshBackend().rigid.alpha = 1.0f;
    setQuietPass(true);
    bgfx::touch(0);
    kernel::platform::coop::openReplayWindow();  // a P2 tick draws from P2's camera context, as in dlSwap
    manager::getGsMeshBackend().replayHeldTick();
    kernel::platform::coop::closeReplayWindow();
    manager::ModelRenderer::finishAllSkins();
    noteFrameSubmitted(bgfx::frame(), true);
    setQuietPass(false);
}

// A display frame with no GP pass: the last tick replayed (or, before there is one, the last picture),
// the ImGui windows and the host cursor again.
inline void presentAgain() {
    aom::dbg::frameTimingMark(aom::dbg::FramePhase::PrePace);
    bool scene = false;
    if (manager::getGsMeshBackend().tickHeld) {
        // AOM_DIAG_TICK_REPLAY: the CPU time of the replay's submission, averaged over 120 replays.
        static const bool s_diag = std::getenv("AOM_DIAG_TICK_REPLAY") != nullptr;
        const std::uint64_t t0 = SDL_GetPerformanceCounter();
        manager::getGsMeshBackend().rigid.alpha = 1.0f;
        // Each replay draws from the tick's starting GS state, so only this one decides what the targets hold.
        auto& interp = kernel::cameraInterp();
        aom::dbg::frameTimingNoteKind(1);
        ++interp.framesShown;
        const bool heldPicture = !interp.offTick;
        interp.offTick = false;
        if (::kernel::platform::gameFreeze().frozen) {
            const kernel::CameraInterp& ci = kernel::cameraInterp();
            if (ci.keyed)
                applyCamera(ci.cur[ci.heldView].view, ci.cur[ci.heldView].proj);
        } else if (cameraBlendOn()) {
            applyBlendedCamera(true);
        }
        manager::getBloomBackend().submitPasses();
        // A replay through the tick's own camera and objects, of a tick whose display already holds that picture,
        // would draw it again: the display is presented once more instead. Paced display frames only, so the
        // frame-locked replay captures (AOM_TICK_REPLAYS) still replay. AOM_INTERP_REDRAW=1 (measurement control):
        // every replay draws.
        static const bool s_redraw = std::getenv("AOM_INTERP_REDRAW") != nullptr;
        const auto& bloom = manager::getBloomBackend();
        const bool samePicture = heldPicture && !interp.offTick && !s_redraw && !s_diag &&
                                 ::kernel::platform::displayPacing().field > 0 &&
                                 !::kernel::platform::gameFreeze().frozen && !kernel::platform::coop::view().full &&
                                 !(bloom.initialized && bloom.active);
        // AOM_HOLD_TWIN: once the tick's own picture has drawn into the live targets, they no longer hold the tick's
        // start, and a picture at its own camera is the one the display holds (a freeze that began after it).
        const auto& vramNow = kernel::getGsVramBackend();
        const bool twinOwn = vramNow.twinTick && !vramNow.tickStartLive && vramNow.tickOwnShown && !interp.offTick;
        // View 0 is touched only by a frame that replays: its clear (the PCRTC BGCOLOR) would empty the display the
        // frame presents again.
        scene = !((samePicture || twinOwn) && kernel::getGsVramBackend().presentAgain());
        if (!scene) {
            aom::dbg::frameTimingNoteKind(4);
        } else if (kernel::platform::coop::view().full) {
            bgfx::touch(0);
            replayHalves([](int half) {
                manager::getGsMeshBackend().rigid.alpha = 1.0f;
                const kernel::CameraKey& k = kernel::cameraInterp().cur[half];
                if (cameraBlendOn() && !::kernel::platform::gameFreeze().frozen)
                    applyBlendedCamera(true);
                else if (k.valid)
                    applyCamera(k.view, k.proj);
                manager::getGsMeshBackend().replayHeldTick();
            });
        } else {
            bgfx::touch(0);
            kernel::platform::coop::openReplayWindow();
            manager::getGsMeshBackend().replayHeldTick();
            kernel::platform::coop::closeReplayWindow();
        }
        if (s_diag) {
            static double s_sum = 0.0, s_max = 0.0;
            static int s_n = 0;
            const double ms = static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1000.0 /
                              static_cast<double>(SDL_GetPerformanceFrequency());
            s_sum += ms;
            s_max = std::max(s_max, ms);
            if (++s_n == 120) {
                auto& mesh = manager::getGsMeshBackend();
                auto& p1 = kernel::getGsPath1Backend();
                const bgfx::Stats* st = bgfx::getStats();
                const double gpu = st->gpuTimerFreq > 0 ? static_cast<double>(st->gpuTimeEnd - st->gpuTimeBegin) *
                                                              1000.0 / static_cast<double>(st->gpuTimerFreq)
                                                        : -1.0;
                const double render = st->cpuTimerFreq > 0 ? static_cast<double>(st->cpuTimeEnd - st->cpuTimeBegin) *
                                                                 1000.0 / static_cast<double>(st->cpuTimerFreq)
                                                           : -1.0;
                SDL_Log("[tick-replay] frame=%u replays=%d avg=%.3f ms max=%.3f ms draws=%zu restore=%.3f chain=%.3f "
                        "p1submit=%.3f host=%.3f (path1=%.3f cloth=%.3f shadow=%.3f particle=%.3f) surface=%.3f "
                        "screen=%.3f (bind=%.3f passes=%.3f env=%.3f) kickMisses=%u render(last frame)=%.3f "
                        "gpu(last frame)=%.3f ms",
                        state().frameCount, s_n, s_sum / s_n, s_max, mesh.layeredDraws.size(), mesh.profRestore / s_n,
                        p1.profChain / s_n, p1.profSubmit / s_n, mesh.profKind[0] / s_n, mesh.profSrc[0] / s_n,
                        mesh.profSrc[1] / s_n, mesh.profSrc[2] / s_n, mesh.profSrc[3] / s_n, mesh.profKind[1] / s_n,
                        mesh.profKind[2] / s_n, mesh.profSurf[0] / s_n, mesh.profSurf[1] / s_n, mesh.profSurf[2] / s_n,
                        p1.profKickMisses, render, gpu);
                s_sum = s_max = 0.0;
                s_n = 0;
                mesh.profRestore = p1.profChain = p1.profSubmit = 0.0;
                p1.profKickMisses = 0;
                mesh.profKind[0] = mesh.profKind[1] = mesh.profKind[2] = 0.0;
                mesh.profSurf[0] = mesh.profSurf[1] = mesh.profSurf[2] = 0.0;
                for (double& v : mesh.profSrc)
                    v = 0.0;
            }
        }
    } else if (!kernel::getGsVramBackend().presentAgain()) {
        manager::getBloomBackend().submitComposite();
    }
    manager::imguiBgfxSubmitAgain();
    gamecore::aom_photoAlbumDrawAgain();
    aom::dbg::frameTimingMark(aom::dbg::FramePhase::Paced);
    manager::touchPadDraw();
    kernel::platform::hostMenuCursor().submit(state().window);
    kernel::platform::perfOverlay::notePresent();
    aom::dbg::frameTimingNotePresent();
#if defined(__ANDROID__) && AOM_ANDROID_APK
    ::kernel::platform::androidPerfWorkEnd();
#endif
    blendPaceHandOver(false);
    manager::ModelRenderer::finishAllSkins();
    noteFrameSubmitted(bgfx::frame(), scene);
#if defined(__ANDROID__) && AOM_ANDROID_APK
    ::kernel::platform::androidPerfFrameDone(true,
                                             hostDisplayRefreshHz() > 0 ? 1000000000LL / hostDisplayRefreshHz() : 0);
#endif
    aom::dbg::simulatedVblankWait();
}

// The photo camera's hold (kernel/platform/photo_camera_backend.h): what a draw pass changes outside the GPU, put
// back after every photo frame, so each pass starts from the frozen tick and the game resumes from it. Game memory
// (ps2mem::holdBegin), GS local memory (texture uploads; a page put back takes a new generation, so no decode made
// from the photo frame's contents is reused) and the object manager's walk and group tables.
struct PhotoHold {
    std::vector<uint32_t> gsWords;
    uint32_t clut[512] = {};
    uint32_t cbp0 = 0, cbp1 = 0;
    // IsysObjManager's tables (its mutex is not copied).
    struct Isys {
        std::vector<kernel::IsysLinkNode> nodes;
        std::vector<kernel::IsysGroupHeader> groups;
        int32_t freeHead = 1, nextHandle = 1, pendingDeleteHead = 0, requestDeleteHead = 0;
        uint32_t nextAddSeq = 0;
        kernel::IsysObjManager::IsysWalk walks[kernel::ISYS_MAX_WALKS] = {};
        int walkCount = 0, lastNode = 0, nextGroupIdx = 0;
        std::unordered_map<int32_t, int> groupKeyMap;
        std::vector<int> freeGroupSlots;
        void keep(const kernel::IsysObjManager& m) {
            nodes.assign(std::begin(m.nodes), std::end(m.nodes));
            groups.assign(std::begin(m.groups), std::end(m.groups));
            freeHead = m.freeHead;
            nextHandle = m.nextHandle;
            pendingDeleteHead = m.pendingDeleteHead;
            requestDeleteHead = m.requestDeleteHead;
            nextAddSeq = m.nextAddSeq;
            std::copy(std::begin(m.walks), std::end(m.walks), walks);
            walkCount = m.walkCount;
            lastNode = m.lastNode;
            nextGroupIdx = m.nextGroupIdx;
            groupKeyMap = m.groupKeyMap;
            freeGroupSlots = m.freeGroupSlots;
        }
        void putBack(kernel::IsysObjManager& m) const {
            std::copy(nodes.begin(), nodes.end(), m.nodes);
            std::copy(groups.begin(), groups.end(), m.groups);
            m.freeHead = freeHead;
            m.nextHandle = nextHandle;
            m.pendingDeleteHead = pendingDeleteHead;
            m.requestDeleteHead = requestDeleteHead;
            m.nextAddSeq = nextAddSeq;
            std::copy(std::begin(walks), std::end(walks), m.walks);
            m.walkCount = walkCount;
            m.lastNode = lastNode;
            m.nextGroupIdx = nextGroupIdx;
            m.groupKeyMap = groupKeyMap;
            m.freeGroupSlots = freeGroupSlots;
        }
    } isys;
};
inline PhotoHold& photoHold() {
    static PhotoHold h;
    return h;
}

inline void photoHoldBegin() {
    auto& pc = ::kernel::platform::photoCamera();
    if (pc.held)
        return;
    auto& lm = kernel::getGsPath1Backend().localMemory;
    PhotoHold& h = photoHold();
    h.gsWords = lm.w;
    std::memcpy(h.clut, lm.clut, sizeof(h.clut));
    h.cbp0 = lm.cbp0;
    h.cbp1 = lm.cbp1;
    h.isys.keep(kernel::getIsysManager());
    pc.held = kernel::ps2mem::holdBegin();
    pc.passes = 0;
}

// AOM_PHOTO_DIFF=<n>: the first n passes log every run of game-memory bytes they changed.
inline void photoHoldRestore(bool keepTiers = true) {
    auto& pc = ::kernel::platform::photoCamera();
    if (!pc.held)
        return;
    static const int s_diff = std::getenv("AOM_PHOTO_DIFF") ? std::atoi(std::getenv("AOM_PHOTO_DIFF")) : 0;
    struct Diff {
        std::size_t runs = 0, bytes = 0;
    } diff;
    const bool log = pc.passes <= static_cast<std::uint64_t>(s_diff);
    void (*report)(std::uintptr_t, std::size_t, void*) = nullptr;
    if (log)
        report = [](std::uintptr_t a, std::size_t n, void* u) {
            Diff& d = *static_cast<Diff*>(u);
            ++d.runs;
            d.bytes += n;
            if (d.runs > 4000)
                return;
            const std::uint8_t* const p = reinterpret_cast<const std::uint8_t*>(a);
            char hex[3 * 16 + 1] = {};
            for (std::size_t i = 0; i < n && i < 16; ++i)
                std::snprintf(hex + 3 * i, 4, "%02x ", p[i]);
            std::fprintf(stderr, "[photo-diff] 0x%08llx +%zu now %s", static_cast<unsigned long long>(a), n, hex);
            gamecore::aom_photoDiffNamePrint(a);
        };
    static std::vector<std::pair<std::uint64_t*, std::uint64_t>> s_tiers;
    gamecore::aom_photoLodTiers(s_tiers);
    if (log)
        gamecore::aom_photoDiffIndex();
    const std::size_t pages = kernel::ps2mem::holdRestore(report, &diff);
    if (keepTiers)
        for (const auto& t : s_tiers)
            *t.first = (*t.first & ~(0x7ull << 40)) | t.second;
    auto& lm = kernel::getGsPath1Backend().localMemory;
    PhotoHold& h = photoHold();
    std::size_t gsPages = 0;
    for (uint32_t pg = 0; pg < lm.kPages; ++pg) {
        uint32_t* const live = &lm.w[pg * 2048u];
        const uint32_t* const kept = &h.gsWords[pg * 2048u];
        if (std::memcmp(live, kept, 2048 * sizeof(uint32_t)) == 0)
            continue;
        std::memcpy(live, kept, 2048 * sizeof(uint32_t));
        ++lm.pageGen[pg];
        ++lm.mut;
        if (lm.clock)
            lm.pageClock[pg] = ++*lm.clock;
        ++gsPages;
    }
    if (std::memcmp(lm.clut, h.clut, sizeof(h.clut)) != 0) {
        std::memcpy(lm.clut, h.clut, sizeof(h.clut));
        ++lm.mut;
    }
    lm.cbp0 = h.cbp0;
    lm.cbp1 = h.cbp1;
    h.isys.putBack(kernel::getIsysManager());
    if (log || pc.passes % 600 == 1)
        SDL_Log("[photo-hold] pass %llu: %zu game pages put back (%zu runs, %zu bytes), %zu GS pages",
                static_cast<unsigned long long>(pc.passes), pages, diff.runs, diff.bytes, gsPages);
}

inline void photoHoldEnd() {
    auto& pc = ::kernel::platform::photoCamera();
    if (!pc.held)
        return;
    photoHoldRestore(false);
    kernel::ps2mem::holdEnd();
    PhotoHold& h = photoHold();
    std::vector<uint32_t>().swap(h.gsWords);
    h.isys = {};
    pc.held = false;
    SDL_Log("[photo-hold] off after %llu passes", static_cast<unsigned long long>(pc.passes));
}

inline void frameEnd();
inline void dlSwapBegin();
inline void dlSwap();
inline void presentFrozen();
inline void paceFrozenFrame();

// A frozen display frame from the photo camera: the frame's host setup, the draw pass (link/bridges/photo_view.h),
// the frame's render and present, then the hold puts back what the pass changed.
inline void presentPhotoFrame() {
    auto& s = state();
    photoHoldBegin();
    if (!::kernel::platform::photoCamera().held) {
        presentFrozen();
        return;
    }
    s.photoFrame = true;
    gamecore::aom_photoModeViewBegin();
    kernel::photo_save::beginFrame(static_cast<std::uint32_t>(s.width), static_cast<std::uint32_t>(s.height));
    frameBegin();
    kernel::platform::modsUiBeginFrame(s.window);
    gamecore::aom_photoImageFromPanel();
    aom::dbg::photoImageTestOverride();
    kernel::photoImageBeginFrame();
    gamecore::aom_photoDrawPass();
    // The image pass goes in before the panel's first draw, so the panel and legend are drawn over it untouched.
    kernel::GsVramBackend& vram = kernel::getGsVramBackend();
    vram.photoPanelFrom = manager::getGsMeshBackend().layeredDraws.size();
    gamecore::aom_photoPanelDraw();
    vram.photoPanelTo = manager::getGsMeshBackend().layeredDraws.size();
    kernel::platform::perfOverlay::frame(s.window);
    kernel::platform::modsUiDraw();
    frameEnd();
    dlSwapBegin();
    dlSwap();
    kernel::photoImageEndFrame();
    kernel::photo_save::endFrame();
    gamecore::aom_photoModeViewEnd();
    s.photoFrame = false;
    photoHoldRestore();
    paceFrozenFrame();
}

// The game freeze (kernel/platform/game_freeze_backend.h), once per display frame before its GP passes. Returns -1
// to run the frame as usual, 0 for a frozen frame (presentFrozen, no pass) and 1 for a frozen frame's single step.
// The clocks the passes read hold from the freeze to the release, and the VBlank clock starts again at one field.
inline int freezeFrame() {
    auto& f = ::kernel::platform::gameFreeze();
    auto& timer = ::kernel::platform::getKernelPlatform().timer;
    const std::uint64_t now = SDL_GetPerformanceCounter();
    if (::kernel::platform::photoCamera().held && (!f.want || f.steps > 0 || !::kernel::platform::photoCamera().on))
        photoHoldEnd();
    if (f.stepping) {
        f.stepping = false;
        timer.holdHost(now);
    }
    if (f.want != f.frozen) {
        f.frozen = f.want;
        if (f.frozen) {
            timer.holdHost(now);
            f.frozenFrames = 0;
        } else {
            timer.releaseHost(now);
            hostVBlankClock().last = 0;
        }
        SDL_Log("[freeze] %s: sched=%u vintr=%d game=%.4f anim=%.4f gdt=%.5f frozenFrames=%llu",
                f.frozen ? "on" : "off", static_cast<unsigned>(ischedulerExecCount()), static_cast<int>(vIntrCount()),
                static_cast<double>(gcGlobal()->gameTime), static_cast<double>(gcGlobal()->animeTime),
                static_cast<double>(gcGlobal()->gameDelta), static_cast<unsigned long long>(f.frozenFrames));
    }
    int passes = -1;
    if (f.frozen) {
        if (f.steps > 0) {
            --f.steps;
            f.stepping = true;
            timer.releaseHost(now);
            hostVBlankClock().last = 0;
            passes = 1;
        } else {
            ++f.frozenFrames;
            passes = 0;
        }
    }
    ::kernel::spu2::state().hold = (f.frozen && !f.stepping) || f.soundHold;
    return passes;
}

// A frozen display frame: the last frame again without the camera blend, under a live ImGui frame so the debug and
// mod windows keep working. At most one per display refresh.
inline void presentFrozen() {
    auto& s = state();
    manager::imguiBgfxSetQuiet(true);
    aom::dbg::uiBeginFrame(s.window);
    kernel::platform::modsUiBeginFrame(s.window);
    kernel::platform::perfOverlay::frame(s.window);
    kernel::platform::modsUiDraw();
    aom::dbg::uiDraw();
    manager::imguiBgfxSetQuiet(false);
    presentAgain();
    paceFrozenFrame();
}

// At most one frozen display frame per display refresh, as the vsync'd present would give.
inline void paceFrozenFrame() {
    static std::uint64_t s_next = 0;
    const std::uint64_t freq = SDL_GetPerformanceFrequency();
    const std::uint64_t period =
        freq / static_cast<std::uint64_t>(hostDisplayRefreshHz() > 0 ? hostDisplayRefreshHz() : 60);
    std::uint64_t t = SDL_GetPerformanceCounter();
    if (s_next == 0 || t > s_next + period)
        s_next = t;
    if (s_next > t + freq / 500)
        SDL_Delay(static_cast<std::uint32_t>((s_next - t - freq / 1000) * 1000 / freq));
    ::kernel::platform::hostSleepNear(static_cast<std::int64_t>(s_next));
    while (SDL_GetPerformanceCounter() < s_next) { /* busy-wait <2 ms */
    }
    s_next += period;
}

// Whether port 0's controller went away.
// UNRECOVERABLE: what "the pad in port 1 is connected" means when a keyboard also feeds the port; the
//   console has one pad per port. CHOICE: port 0 reads disconnected only from the frame its controller
//   detaches with none to replace it while the last button pressed was a pad's, until a controller is
//   attached or a key or mouse button is pressed. Tie-breaker: a keyboard player never sees the
//   controller alert, and the faithful alert still shows for a player who was using the pad.
inline bool& hostPadPort0Lost() {
    static bool lost = false;
    return lost;
}

// Single player: port 0 follows the controller in use. A button, a trigger past 25% or a stick past the
// pad deadzone on another attached controller moves port 0 (and with it rumble, light and glyphs) there.
// Only a change counts: a pad that reads in use from the frame it is first seen (a stale Bluetooth entry, a
// stick resting off centre) never takes the port until it is released and pressed again.
inline void hostPadFollowActive() {
    auto& s = state();
    static std::unordered_map<SDL_JoystickID, bool> s_busy;
    const SDL_JoystickID cur = s.controller ? SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(s.controller)) : -1;
    auto inUse = [](SDL_GameController* c) {
        for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; ++b)
            if (SDL_GameControllerGetButton(c, static_cast<SDL_GameControllerButton>(b)))
                return true;
        if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 8192 ||
            SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 8192)
            return true;
        for (SDL_GameControllerAxis a : {SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY,
                                         SDL_CONTROLLER_AXIS_RIGHTX, SDL_CONTROLLER_AXIS_RIGHTY})
            if (std::fabs(static_cast<float>(SDL_GameControllerGetAxis(c, a)) / 32767.0f) >= kernel::PAD_DEADZONE)
                return true;
        return false;
    };
    for (SDL_GameController* c : s.pads) {
        const SDL_JoystickID id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c));
        const bool busy = SDL_GameControllerGetAttached(c) && inUse(c);
        const auto seen = s_busy.find(id);
        const bool fresh = busy && seen != s_busy.end() && !seen->second;
        s_busy[id] = busy;
        if (id == cur || !fresh)
            continue;
        int index = -1;
        for (int i = 0; i < SDL_NumJoysticks() && index < 0; ++i)
            if (SDL_JoystickGetDeviceInstanceID(i) == id)
                index = i;
        SDL_GameController* const next = index >= 0 ? SDL_GameControllerOpen(index) : nullptr;
        if (!next)
            continue;
        SDL_Log("Gamepad: port 0 -> %s (was %s)", SDL_GameControllerName(next),
                s.controller ? SDL_GameControllerName(s.controller) : "none");
        if (s.controller) {
            SDL_GameControllerRumble(s.controller, 0, 0, 0);
            SDL_GameControllerClose(s.controller);
        }
        s.controller = next;
        kernel::bindings::lastDeviceCell() = kernel::bindings::kDevicePad;
        kernel::bindings::lastPadInstanceCell() = id;
        return;
    }
}

// The port feed of padRead: hot-plug, then each port's input and connection into PadSystem.
inline void padFeedPorts() {
    auto& s = state();
    const bool coop = ::kernel::platform::coopOn();
    auto instanceOf = [](SDL_GameController* c) -> SDL_JoystickID {
        return c ? SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(c)) : -1;
    };
    // Hot-plug: the first attached game controller feeds port 0 and, with coop, the next one port 1;
    // each slot is re-checked every frame and never takes the other slot's controller.
    auto rescan = [&](SDL_GameController*& slot, SDL_GameController* other, const char* label) {
        if (slot && !SDL_GameControllerGetAttached(slot)) {
            SDL_Log("%s: %s detached", label, SDL_GameControllerName(slot));
            SDL_GameControllerClose(slot);
            slot = nullptr;
        }
        if (slot || !SDL_WasInit(SDL_INIT_GAMECONTROLLER))
            return;
        const SDL_JoystickID taken = instanceOf(other);
        for (int i = 0; i < SDL_NumJoysticks(); i++) {
            if (!kernel::pad_devices::isPad(i) || (taken != -1 && SDL_JoystickGetDeviceInstanceID(i) == taken))
                continue;
            slot = SDL_GameControllerOpen(i);
            if (slot) {
                SDL_Log("%s: %s", label, SDL_GameControllerName(slot));
                break;
            }
        }
    };
    const std::uint32_t tick = kernel::pad_backend_detail::tickCount();
    static bool s_linked[2] = {true, true};
    auto noteLink = [&](int port, bool linked) {
        if (linked != s_linked[port])
            SDL_Log("[pad-link] tick=%u port %d %s", static_cast<unsigned>(tick), port + 1,
                    linked ? "connected" : "disconnected");
        s_linked[port] = linked;
    };
    bool& lost = hostPadPort0Lost();
    const bool hadPad = s.controller != nullptr;
    rescan(s.controller, s.controller2, "Gamepad");
    namespace cj = ::kernel::platform::coop_join;
    const bool claimed = coop && cj::state().ready;
    const bool joining = !cj::state().open.empty() || cj::state().slot[0].kind != cj::Kind::None ||
                         cj::state().slot[1].kind != cj::Kind::None;
    if (!coop && !joining)
        hostPadFollowActive();
    if (s.controller)
        lost = false;
    else if (hadPad)
        lost = kernel::bindings::lastDevice() == kernel::bindings::kDevicePad;
    if (claimed) {
        // The players' claimed devices (join screen): P1's feeds port 0, P2's port 1; the keyboard feeds the
        // port of the player who claimed it, else port 0. A claimed controller that is away reads disconnected
        // on its own port; a port fed by the keys or a scripted pad stays connected.
        const bool kbClaimed =
            cj::state().slot[0].kind == cj::Kind::Keyboard || cj::state().slot[1].kind == cj::Kind::Keyboard;
        for (int port = 0; port < 2; ++port) {
            const cj::Device& d = cj::state().slot[port];
            SDL_GameController* const c = cj::slotController(port);
            kernel::pad_backend_detail::rumbleInstance(port) = instanceOf(c);
            const bool keys = d.kind == cj::Kind::Keyboard || (port == 0 && !kbClaimed);
            bool linked = d.kind != cj::Kind::Controller || c != nullptr;
            if (const int sc = ::aom::dbg::padScriptConnection(port, tick); sc >= 0)
                linked = sc == 1;
            noteLink(port, linked);
            if (linked)
                kernel::getPadSystem().pollSDL2(port, c, keys);
            else
                kernel::getPadSystem().unfeed(port);
        }
    } else if (coop) {
        rescan(s.controller2, s.controller, "Gamepad 2");
        kernel::pad_backend_detail::rumbleInstance(1) = instanceOf(s.controller2);
        // A run that opens no controllers (headless, hidden window) feeds port 1 as a virtual pad, as the
        // keyboard feeds port 0; a scripted pad 2 likewise.
        bool linked =
            s.controller2 != nullptr || !SDL_WasInit(SDL_INIT_GAMECONTROLLER) || ::aom::dbg::padScriptUsesPort(1);
        if (const int c = ::aom::dbg::padScriptConnection(1, tick); c >= 0)
            linked = c == 1;
        noteLink(1, linked);
        if (linked)
            kernel::getPadSystem().pollSDL2(1, s.controller2, false);
        else
            kernel::getPadSystem().unfeed(1);
    } else if (s.controller2 || kernel::getPadSystem().fed(1)) {  // the co-op session ended
        if (s.controller2)
            SDL_GameControllerClose(s.controller2);
        s.controller2 = nullptr;
        kernel::pad_backend_detail::rumbleInstance(1) = -1;
        kernel::getPadSystem().unfeed(1);
    }
    if (claimed) {
        lost = false;
        return;
    }
    kernel::pad_backend_detail::rumbleInstance(0) = instanceOf(s.controller);
    // Feed PadSystem (pad 0 = player controller)
    kernel::getPadSystem().pollSDL2(0, s.controller);
    if (lost && kernel::bindings::lastDevice() == kernel::bindings::kDeviceKeyboardMouse)
        lost = false;
    bool linked = !lost;
    if (const int c = ::aom::dbg::padScriptConnection(0, tick); c >= 0)
        linked = c == 1;
    noteLink(0, linked);
    if (!linked)
        kernel::getPadSystem().unfeed(0);
}

// kernel::padSpinVBlank: the VBlank interrupt arriving while the GP thread spins on a port's state
// (controllerAlertScript's state 1). The window keeps the last presented frame; a quit leaves at once,
// as the spin cannot be unwound. The spin is the GP fiber's: on Android the pump and the port feed run on the thread's
// own stack (androidOnThreadStack).
inline void hostPadSpinVBlank() {
    kernel::debug::freezeProgress();
    kernel::platform::androidOnThreadStack([] {
        {
            const kernel::debug::FreezePause pause;
            SDL_PumpEvents();
        }
        if (SDL_PeepEvents(nullptr, 0, SDL_PEEKEVENT, SDL_QUIT, SDL_QUIT) > 0) {
            SDL_Log("[pad-link] quit while the controller alert holds the game");
            kernel::platform::HostWindowBackend::get().saveGeometry();
            kernel::debug::noteRunEnded();
            std::_Exit(0);
        }
        padFeedPorts();
    });
    if (::kernel::g_waitForNextField != nullptr)
        ::kernel::g_waitForNextField();
    ::kernel::getThreadSystem().raiseIntc(2);
}

// Photo mode (link/bridges/photo_mode.h), once a display frame before freezeFrame: port 0 as PadSystem holds it.
// While open the game is frozen and padRead does not run, so the ports are fed here; the game's own pad record is
// written only by its VBlank, so it sees none of this.
inline void photoModeFrame() {
    if (gamecore::aom_photoModeOpen())
        padFeedPorts();
    std::uint16_t held[2] = {};
    float stick[2][4] = {};
    for (int p = 0; p < 2; ++p) {
        if (p == 1 && !kernel::platform::coopOn())
            break;
        const auto& w = kernel::getPadSystem().getWork(p);
        held[p] = static_cast<std::uint16_t>(w.buttons);
        const float s[4] = {w.stickLXt, w.stickLYt, w.stickRXt, w.stickRYt};
        std::memcpy(stick[p], s, sizeof s);
    }
    aom::dbg::photoModeTestInput(held, stick);
    const int hz = hostDisplayRefreshHz() > 0 ? hostDisplayRefreshHz() : 60;
    gamecore::aom_photoModeFrame(held, stick, 60.0f / static_cast<float>(hz));
    aom::dbg::photoModeTestEnd();
}

// Mirrors: iosPadRead() — read controller input
//   PS2: reads DualShock via IOP RPC, stores in pad work area (t_padSysData)
//   PC: polls SDL2 gamepad, feeds kernel::PadSystem with PS2-format button/axis data
inline void padRead() {
    kernel::pad_backend_detail::hostSpinVBlankCell() = &hostPadSpinVBlank;
    padFeedPorts();
    gamecore::aom_controllerLightTick();
    gamecore::aom_bigHeadPadTick();
    ::manager::menuBackButtonApply();
    // Mirror into PadState for legacy callers that still use getKernelPlatform().pad
    auto& pad = kernel::platform::getKernelPlatform().pad;
    const auto& work = kernel::getPadSystem().getWork(0);
    pad.connected = true;  // the keyboard always feeds port 1
    pad.leftX = work.stickLXt;
    pad.leftY = work.stickLYt;
    pad.rightX = work.stickRXt;
    pad.rightY = work.stickRYt;
    pad.buttons = work.buttons;

    ::kernel::platform::getKernelPlatform().timer.updateFrame(SDL_GetTicks(), SDL_GetPerformanceCounter());
    // UNRECOVERABLE: a host frame can stall in ways the console never does. Choice: one frame
    // counts at most 4 fields, the bound iosGetTCount's host equivalent uses.
    std::int64_t fields = 1;
    {
        static const bool s_frameLocked =
            std::getenv("AOM_NO_FPS_CAP") != nullptr || std::getenv("AOM_HEADLESS") != nullptr;
        const auto& t = ::kernel::platform::getKernelPlatform().timer;
        if (!s_frameLocked) {
            ::kernel::g_waitForNextField = &hostWaitForNextField;
            HostVBlankClock& vb = hostVBlankClock();
            vb.field =
                (::kernel::platform::displaymode() == 1 || ::kernel::platform::getKernelPlatform().vintr.movieClock50)
                    ? static_cast<std::int64_t>(t.perfFreq / 50u)              // 50 Hz
                    : static_cast<std::int64_t>(t.perfFreq * 1001u / 60000u);  // 59.94 Hz
            const std::int64_t now = static_cast<std::int64_t>(t.cachedPerf);
            const std::int64_t behind = now - vb.last;
            if (::kernel::platform::displayPacing().field != 0) {
                // frame_interpolation: displayPacedFieldsDue counted this pass's one field.
            } else if (vb.last == 0) {
                vb.last = now;
            } else if (behind >= 4 * vb.field + vb.field / 2) {
                fields = 4;
                vb.last = now;
            } else {
                // The frame boundary needs its VBlank even when it comes early; frameEnd repays that.
                fields = behind > 0 ? std::max<std::int64_t>(1, (behind + vb.field / 2) / vb.field) : 1;
                vb.last += fields * vb.field;
            }
        }
        for (std::int64_t i = 1; i < fields; ++i)
            ::kernel::getThreadSystem().raiseIntc(2);
    }
    // The GP thread's end-of-frame wait on the vscheduler queue (0x4001A2C8) is this frame
    // boundary; with it blocked, the ready threads below it run, then the idle thread its receive.
    ::kernel::getThreadSystem().runFrameWait();
    if (::kernel::getThreadSystem().pickReady() == 0)
        ::kernel::getThreadSystem().idleReceive();
    ::kernel::getThreadSystem().raiseIntc(2);
    // The debug transport (--cutscene-fast) scales the VBlank count as it scales the tick clock,
    // counted only while the vscheduler counts (ischedStop depth 0x400B25E0 == 0).
    if (const long long extra = ::aom::dbg::hostVBlankTransportFields(fields); extra != 0 && ischedStopDepth() == 0)
        vIntrCount() += static_cast<std::int32_t>(extra);
}

inline void frameEnd() {
    auto& s = state();
    if (!s.graphReady)
        return;

    aom::dbg::frameStart();
    aom::dbg::startStageTick();

    if (AOM_DBG_ON(DiagPlayerpose)) {
        static int s_pf = 0;
        int32_t coll[2] = {0, 0};
        int n = ::kernel::isysGroupCollect(
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)), coll, 2);
        int32_t pobj = (n > 0) ? coll[0] : 0;
        if (pobj != 0 && (s_pf++ % 200) == 0) {
            ::manager::CharacterClass* cc =
                &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(pobj))
                     ->scriptCharacter20.character70;
            int32_t motion = static_cast<int32_t>(cc->animation.curAnimation.addr);
            int32_t active = cc->hColFindInfo.geometryPointer.state;
            float frame = cc->animation.animationFrame;
            int32_t matBase = static_cast<int32_t>(cc->layout.nodeMatrices2.addr);
            float bx = 0, by = 0, bz = 0;
            if (matBase != 0) {
                const float* m = reinterpret_cast<const float*>(static_cast<uintptr_t>(static_cast<uint32_t>(matBase)) +
                                                                1 * 0x40 + 0x30);
                bx = m[0];
                by = m[1];
                bz = m[2];
            }
            SDL_Log("[player-pose] obj=0x%08x cc+0x1c0(motion)=0x%08x cc+0xfa0(demoActive)=%d "
                    "frame=%.2f bone1.pos=(%.3f,%.3f,%.3f)",
                    static_cast<uint32_t>(pobj), static_cast<uint32_t>(motion), active, static_cast<double>(frame),
                    static_cast<double>(bx), static_cast<double>(by), static_cast<double>(bz));
        }
    }

    // PC platform: submit DebugDraw + ImGui (no PS2 equivalent — stays here)
    {
        // The lines share the scene's view and projection, so they take the display's rectangle.
        uint16_t rx = 0, ry = 0, rw = 0, rh = 0;
        kernel::getGsVramBackend().presentRect(rx, ry, rw, rh);
        if (rw == 0 || rh == 0) {
            rw = static_cast<uint16_t>(s.width);
            rh = static_cast<uint16_t>(s.height);
        }
        bgfx::setViewRect(254, rx, ry, rw, rh);
        bgfx::setViewScissor(254, rx, ry, rw, rh);
    }
    // 254 draws on the backbuffer, whose depth nothing else writes or clears (the scene renders
    // into the GS display framebuffer and is presented colour-only), so the lines' LESS test
    // needs its own clear.
    bgfx::setViewClear(254, BGFX_CLEAR_DEPTH, 0, 1.0f, 0);
    aom::dbg::frameOverlays();  // grid, collision wireframe, skeleton, shot gizmo and path (src/debug)
    // coop_split_render = full: they go into the second half's bgfx frame (submitFirstHalf).
    const bool halves = kernel::platform::coop::view().full;
    if (!halves)
        manager::debugDraw().submit(254, s.colorProg);
    if (halves)
        manager::imguiBgfxSetQuiet(true);
    aom::dbg::uiDraw();
    if (halves)
        manager::imguiBgfxSetQuiet(quietPass());

    {
        // [hud-gate] FIRST drive the transient weapon-HUD visibility from the game's own flags.
        // Both flags are 0 => idle => the HUD update fades every weapon-HUD part to 0 => hidden.
        // coop_split_render = full: the other half's HUD first, into that half.
        if (!s.photoFrame)
            kernel::platform::coop::forEachView([] {
                const kernel::platform::coop::Scope coopScope(kernel::platform::coop::viewPlayer());
                gamecore::g_weaponSightActive_host = 0u;
                gamecore::g_weaponSelectionActive_host = 0u;
                int visible = gamecore::updateHudSpriteVisibilityHost();

                int n = gamecore::dispScriptSpriteGroupHost();
                if (kernel::platform::coop::view().otherView)
                    return;
                static int sdiag = 0;
                if (++sdiag <= 3 || (sdiag % 120) == 0)
                    SDL_Log("[script-sprite-draw] sightActive=%u selActive=%u -> %d HUD parts visible; "
                            "dispScriptSpriteGroupHost submitted %d sprite disp callbacks to bgfx",
                            gamecore::g_weaponSightActive_host, gamecore::g_weaponSelectionActive_host, visible, n);
            });
    }

    // The camera LWS-animation tick (0x402DB168) runs in doit_cameraman_manager at 0x401C57D8
    // (gamecore/camera/cameraman_doit.h); this block only holds the host debug probes.
    {
        // The LWS demo-orient manager (type 0x1D) itself is NOT ticked here: its own fiber
        // (0x40119B00) runs ExecLwsDemoOrientManagerObj from scrRun's st29 arm
        // (forwardGlobalParams, 0x401877C8), so a host call would advance its clock twice.
        {
            if (gamecore::g_lwsDemoOrientMgr != 0) {
                // The type-0x0D LWS-orient children of mgr+0xB8 are driven by their own st_playObjAnim
                // fibers (scrRun st13 arm -> checkCameraRelation -> ExecObjectAnimation); a host walk
                // here would advance each animation twice per frame.

                if (AOM_DBG_ON(DiagDemoop1)) {
                    static int s_diagFrame = 0;
                    const int frameNo = s_diagFrame++;
                    if ((frameNo % 30) == 0) {  // ~once/sec at 30fps to keep the log readable
                        auto mp = [](int32_t a) {
                            return a && kernel::ps2mem::isMapped(static_cast<uintptr_t>(static_cast<uint32_t>(a)), 4);
                        };
                        auto RDi = [&](int32_t a) {
                            return mp(a) ? *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(a)))
                                         : 0;
                        };
                        const int32_t grp = gamecore::g_lwsDemoOrientMgr + 0xb8;  // group id (address key)
                        // Walks the node pool directly: isysGroupForFirst would supersede a walk of
                        // this group that a fiber holds open across a yield, and raise refcounts.
                        auto& im = kernel::getIsysManager();
                        const auto gk = im.groupKeyMap.find(grp);
                        uint16_t link = (gk != im.groupKeyMap.end()) ? im.groups[gk->second].firstLink : 0;
                        auto nextLive = [&]() -> int32_t {
                            while (link != 0 && link < kernel::ISYS_MAX_NODES) {
                                const auto& nd = im.nodes[link];
                                link = nd.nextLink;
                                if (nd.deleteFlag == 0 && (kernel::isysObjFlags(nd.objDataPtr) & 1) == 0)
                                    return nd.objDataPtr;
                            }
                            return 0;
                        };
                        int32_t obj = nextLive();
                        int childCount = 0, guard = 0;
                        std::fprintf(
                            stderr, "[step0-sway] frame=%d mgr=0x%08x grp=0x%08x timer(+0xb4)=0x%08x flag(+0xb0)=%d\n",
                            frameNo, static_cast<uint32_t>(gamecore::g_lwsDemoOrientMgr), static_cast<uint32_t>(grp),
                            static_cast<uint32_t>(RDi(gamecore::g_lwsDemoOrientMgr + 0xb4)),
                            static_cast<int>(RDi(gamecore::g_lwsDemoOrientMgr + 0xb0)));
                        while (obj != 0 && guard++ < 64) {
                            ++childCount;
                            const int32_t cc =
                                static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(manager::GetLayoutClass(
                                    ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))));
                            ::manager::LayoutClass* const ccObj =
                                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(cc));
                            int16_t n =
                                (cc && mp(cc + offsetof(::manager::LayoutClass, nbNodes))) ? ccObj->nbNodes : -1;
                            const int32_t matBase = (cc && mp(cc + offsetof(::manager::LayoutClass, nodeMatrices2)))
                                                        ? RDi(cc + offsetof(::manager::LayoutClass, nodeMatrices2))
                                                        : 0;
                            float r0 = 0, r1 = 0, r2 = 0;
                            const int32_t ma = matBase ? (matBase + 0 * 0x40 + 0x30) : 0;  // node[0] row3
                            if (ma && mp(ma) && mp(ma + 8)) {
                                const float* M =
                                    reinterpret_cast<const float*>(static_cast<uintptr_t>(static_cast<uint32_t>(ma)));
                                r0 = M[0];
                                r1 = M[1];
                                r2 = M[2];
                            }
                            std::fprintf(stderr,
                                         "[step0-sway]   child[%d] obj=0x%08x cc=0x%08x nodes=%d "
                                         "matBase=0x%08x node0.row3=(%.4f, %.4f, %.4f)\n",
                                         childCount - 1, static_cast<uint32_t>(obj), static_cast<uint32_t>(cc), (int)n,
                                         static_cast<uint32_t>(matBase), r0, r1, r2);
                            obj = nextLive();
                        }
                        if (childCount == 0)
                            std::fprintf(stderr, "[step0-sway]   (group EMPTY — no orient objs created; "
                                                 "STEP 1 keyTable residency not landed)\n");
                        {
                            for (int pi = 0; pi < gamecore::g_op1ParticipantCount && pi < 8; ++pi) {
                                const int32_t po = gamecore::g_op1Participants[pi];
                                if (!po || !mp(po + 0x90))
                                    continue;
                                const int32_t plc = po + 0x90;        // char-family layout class
                                const int32_t qp = RDi(plc + 0x13c);  // root-quat ptr
                                auto RF = [&](int32_t a) {
                                    return mp(a) ? *reinterpret_cast<float*>(
                                                       static_cast<uintptr_t>(static_cast<uint32_t>(a)))
                                                 : 0.0f;
                                };
                                const int32_t wpp = RDi(plc + 0x134);
                                std::fprintf(
                                    stderr,
                                    "[op1-orient] f=%d p%d obj=0x%08x worldP(*(lc+0x134))=(%.3f,%.3f,%.3f) "
                                    "rootQ(*(lc+0x13c))=(%.4f,%.4f,%.4f,%.4f) "
                                    "fb0=(%.3f,%.3f,%.3f,%.3f) fa0=%d motion=0x%08x cutCur(0xfc4)=0x%08x\n",
                                    frameNo, pi, static_cast<uint32_t>(po), RF(wpp), RF(wpp + 4), RF(wpp + 8), RF(qp),
                                    RF(qp + 4), RF(qp + 8), RF(qp + 0xc), RF(plc + 0xfb0), RF(plc + 0xfb4),
                                    RF(plc + 0xfb8), RF(plc + 0xfbc), static_cast<int>(RDi(plc + 0xfa0)),
                                    static_cast<uint32_t>(RDi(plc + 0x1c0)), static_cast<uint32_t>(RDi(plc + 0xfc4)));
                                // [op1-kf] resolve the CURRENT motion node's +0x50 keyframe
                                // resource (per-cut, so b7ec/b8d8/b9c4 for the hawk) + dump the
                                // sampled root track cc+0x4d0 that the DIRECTPLAY arm integrates.
                                {
                                    const int32_t np = RDi(plc + 0x1c0);
                                    const uint32_t kfref =
                                        (np && mp(np + 0x50)) ? static_cast<uint32_t>(RDi(np + 0x50)) : 0u;
                                    if (kfref) {
                                        const uint32_t back = kfref & ::kernel::ps2mem::kBackRefOffsetMask;
                                        const uint32_t kidx = kfref >> 18;
                                        const uint32_t refA = static_cast<uint32_t>(np) + 0x50u;
                                        const uint32_t ca = back ? (refA - back) : 0u;
                                        const uint32_t cont = (ca && mp(ca)) ? static_cast<uint32_t>(RDi(ca)) : 0u;
                                        const uint32_t ctbl =
                                            (cont && mp(cont + 0x10)) ? static_cast<uint32_t>(RDi(cont + 0x10)) : 0u;
                                        const uint32_t cmod =
                                            (cont && mp(cont + 8)) ? static_cast<uint32_t>(RDi(cont + 8)) : 0u;
                                        const uint32_t cstr =
                                            (cmod && mp(cmod + 0xc)) ? static_cast<uint32_t>(RDi(cmod + 0xc)) : 0u;
                                        const uint32_t node = (ctbl && cstr) ? (ctbl + kidx * cstr) : 0u;
                                        const uint32_t res =
                                            (node && mp(node + 0xc)) ? static_cast<uint32_t>(RDi(node + 0xc)) : 0u;
                                        const uint32_t hdr =
                                            (res && mp(res + 0x20)) ? static_cast<uint32_t>(RDi(res + 0x20)) : 0u;
                                        const uint32_t frames =
                                            (hdr && mp(hdr + 4)) ? (static_cast<uint32_t>(RDi(hdr + 4)) & 0xffffu) : 0u;
                                        std::fprintf(
                                            stderr,
                                            "[op1-kf] f=%d p%d np=0x%08x kfref=0x%08x idx=%u cont=0x%08x res=0x%08x frames=%u "
                                            "rootTrk(cc+0x4d0)=(%.3f,%.3f,%.3f) velScale(cc+0xa0)=(%.4f,%.4f,%.4f) cc+0x70=(%.3f,%.3f,%.3f)\n",
                                            frameNo, pi, static_cast<uint32_t>(np), kfref, kidx, cont, res, frames,
                                            RF(plc + 0x4d0), RF(plc + 0x4d4), RF(plc + 0x4d8), RF(plc + 0xa0),
                                            RF(plc + 0xa4), RF(plc + 0xa8), RF(plc + 0x70), RF(plc + 0x74),
                                            RF(plc + 0x78));
                                    }
                                }
                                {
                                    const int32_t np = RDi(plc + 0x1c0);
                                    if (np) {
                                        const uint32_t packed = static_cast<uint32_t>(RDi(np + 8));
                                        const uint32_t backoff = packed & ::kernel::ps2mem::kBackRefOffsetMask;
                                        const uint32_t idx = (packed >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                             ::kernel::ps2mem::kBackRefIndexMask;
                                        const int32_t slot =
                                            (backoff != 0)
                                                ? static_cast<int32_t>(static_cast<uint32_t>(np + 8) - backoff)
                                                : 0;
                                        const int32_t cur = slot ? RDi(slot) : 0;
                                        const int32_t hash = slot ? RDi(slot + 4) : 0;
                                        const int32_t v5 = cur ? RDi(cur + 8) : 0;
                                        const int32_t v4base = cur ? RDi(cur + 0x10) : 0;
                                        const int32_t stride = v5 ? RDi(v5 + 0xc) : 0;
                                        const int32_t tagcell = v4base + static_cast<int32_t>(idx) * stride;
                                        const int32_t DP = static_cast<int32_t>(manager::MotRootDyn_DIRECTPLAY);
                                        std::fprintf(stderr,
                                                     "[op1-reseed] f=%d p%d obj=0x%08x motion=0x%08x np+8=0x%08x "
                                                     "backoff=0x%05x idx=%u slot=0x%08x cur=0x%08x hash=0x%08x "
                                                     "stride=0x%x tagcell=0x%08x DIRECTPLAY=0x%08x %s\n",
                                                     frameNo, pi, static_cast<uint32_t>(po), static_cast<uint32_t>(np),
                                                     packed, backoff, idx, static_cast<uint32_t>(slot),
                                                     static_cast<uint32_t>(cur), static_cast<uint32_t>(hash), stride,
                                                     static_cast<uint32_t>(tagcell), static_cast<uint32_t>(DP),
                                                     (DP != 0 && tagcell == DP) ? "== DIRECTPLAY" : "!= DIRECTPLAY");
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        aom::dbg::cutsceneSnapshotTick();  // [cutscene-director] cut fast-forward / --cutscene-snap hold
        // [P3] After the per-slot updater advances the slots, SAMPLE a populated slot's
        // pose (eye/target/up) via the real get_camera_lws_animation_data and log it.
        // Read-only; writes no camera state (that is P4).  Gated AOM_DIAG_DEMOSCENE.
        aom::dbg::lwsP3Selftest();
        kernel::platform::coop::openReplayWindow();  // coop: a P2 frame renders from P2's camera context
        {
            // The tick composed the camera context (doit_cameraman_manager -> update_camera_context,
            // the mode-8 cut camera during a demo), and the frame's draws were clipped against it.
            // bgfx view 0 renders from the same context.
            uint8_t* ctx = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(manager::g_cameraContextArray[0]));
            const uint32_t camObj32 =
                static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gamecore::get_main_cameraman_camera_obj()));
            if (ctx && camObj32) {
                // [cutscene-director] record the shot camera; an armed free-fly camera renders from
                // its own pose instead.  Inert with AOM_DEBUG_TOOLS off.
                const float* e = reinterpret_cast<const float*>(static_cast<uintptr_t>(camObj32) + 0x1e0);
                const float* dr = reinterpret_cast<const float*>(static_cast<uintptr_t>(camObj32) + 0x1f0);
                const float* u = reinterpret_cast<const float*>(static_cast<uintptr_t>(camObj32) + 0x200);
                for (int32_t sa = static_cast<std::int32_t>(cell::manager::cameraLwsSlots), i = 0; i < 10;
                     ++i, sa += 0xc0) {
                    if (*reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(sa))) != 0) {
                        if (aom::dbg::lwsKeyframesResident(sa)) {
                            aom::dbg::sampleShotFuture(sa, [&](int32_t* fb) {
                                manager::get_camera_lws_animation_data(
                                    fb, sa, static_cast<std::int32_t>(cell::kernel::ZeroPoint),
                                    static_cast<std::int32_t>(cell::kernel::ZeroPoint), 0,
                                    static_cast<std::int32_t>(cell::kernel::ZeroPoint), 0);
                            });
                        }
                        break;
                    }
                }
                aom::dbg::cinematicCameraCapture(e, dr, u);
                aom::dbg::stashShotMatrices(ctx);
                if (AOM_DBG_ON(DiagCutcam)) {
                    static int s_cutcamFrame = 0;
                    std::fprintf(
                        stderr,
                        "[cutcam] frame=%d res=0x%08x eye=(%.5f,%.5f,%.5f) dir=(%.5f,%.5f,%.5f) "
                        "up=(%.5f,%.5f,%.5f) proj=(%.5f,%.5f)\n",
                        s_cutcamFrame++,
                        *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(cell::manager::cameraLwsSlots)), e[0],
                        e[1], e[2], dr[0], dr[1], dr[2], u[0], u[1], u[2],
                        reinterpret_cast<const ::manager::CameraContext*>(ctx)->clipMatrix[0],
                        reinterpret_cast<const ::manager::CameraContext*>(ctx)->clipMatrix[5]);
                }
            }
            if (ctx) {
                float proj[16];
                kernel::GsPath1Backend::hostProjOfClip(
                    reinterpret_cast<const ::manager::CameraContext*>(ctx)->clipMatrix, proj);
                bgfx::setViewTransform(0, reinterpret_cast<const ::manager::CameraContext*>(ctx)->viewMatrix, proj);
                kernel::getGsPath1Backend().setView0(reinterpret_cast<const ::manager::CameraContext*>(ctx)->viewMatrix,
                                                     proj);
                bgfx::setViewTransform(254, reinterpret_cast<const ::manager::CameraContext*>(ctx)->viewMatrix, proj);
                if (::kernel::platform::frameInterpolation() && !kernel::platform::coop::view().full && !s.photoFrame) {
                    noteCameraTick(ctx, proj);
                    if (!quietPass() && cameraBlendOn())
                        applyBlendedCamera(false);
                }
            }
            if (AOM_DBG_ON(DiagDemoscene)) {
                if (camObj32 && ctx) {
                    static int s_op1CamFrame = 0;
                    const float* e = reinterpret_cast<const float*>(static_cast<uintptr_t>(camObj32) + 0x1e0);
                    const float* ce = reinterpret_cast<const ::manager::CameraContext*>(ctx)->position;
                    std::fprintf(stderr,
                                 "[op1-cam] frame=%d camObj=0x%08x camObjEye=(% .4f,% .4f,% .4f) "
                                 "render-ctx eye=(% .4f,% .4f,% .4f)\n",
                                 s_op1CamFrame++, camObj32, (double)e[0], (double)e[1], (double)e[2], (double)ce[0],
                                 (double)ce[1], (double)ce[2]);
                }
            }
        }
        aom::dbg::nonfiniteTripwire(
            s.frameCount, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gamecore::get_main_cameraman_camera_obj())),
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(manager::g_cameraContextArray[0])));
        static int s_lwsFrame = 0;
        if (AOM_DBG_ON(Headless) && ((s_lwsFrame++ % 256) == 0)) {
            int32_t active = manager::count_active_camera_lws_animations();  // 0x402DB598
            SDL_Log("[lws-tick] doit_camera_lws_animation_manager ticked (10 slots, "
                    "active=%d) frame=%d",
                    active, s_lwsFrame);
        }
    }

    {
        static int diagFrame = 0;
        if (++diagFrame == 50) {
            SDL_Log("[render-diag] DAT_403106b0=0x%08x  dispObjGroup(+0x10) nodes=%d  layoutGroup(+0xc) nodes=%d",
                    static_cast<unsigned>(manager::objectManagerResourceInfo),
                    ::kernel::isysGroupGetObjNumForce(manager::objectManagerResourceInfo + 0x10),
                    ::kernel::isysGroupGetObjNumForce(manager::objectManagerResourceInfo + 0xc));
            {
                int spriteTotal = 0;
                int firstPrio = -1;
                // The groups hold every script object (initScriptObj adds all of them); count
                // the sprite (0x0e) and sprite-menu (0x21) nodes the line reports.
                for (int p = 0; p < 16; ++p) {
                    int32_t key = ::manager::GetScriptPriorityGroup(p);
                    if (::kernel::isysGroupGetObjNumForce(key) <= 0)
                        continue;
                    int n = 0;
                    int32_t lastObj = 0;
                    for (int32_t node = ::kernel::isysGroupForFirst(key); node != 0;
                         node = ::kernel::isysGroupForNext(node)) {
                        lastObj = node;
                        const std::uint8_t t = *reinterpret_cast<const std::uint8_t*>(
                            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(node)) + 8);
                        if (t == 0x0e || t == 0x21)
                            ++n;
                    }
                    if (lastObj != 0)
                        ::kernel::isysGroupForExit(lastObj);
                    if (n > 0) {
                        spriteTotal += n;
                        if (firstPrio < 0)
                            firstPrio = p;
                    }
                }
                SDL_Log("[script-sprite-diag] DAT_40310800 script-group nodes total=%d (firstPrio=%d) "
                        "<- script_sprite(100)+script_spritemenu(102) native create",
                        spriteTotal, firstPrio);
            }
            // [draw-slot probe — TEMP] Walk the disp group's first node; dump the disp
            // class draw vtable slots (+0xd0 DispLayoutObjModel / +0xd8 ClipLayoutObjModel /
            // +0xe0 CalcLightLayoutObj) and the matBlock (lc+0x144) + meshResource the seam reads.
            int32_t pn = ::kernel::isysGroupForFirst(manager::objectManagerResourceInfo + 0x10);
            if (pn != 0) {
                // host isysGroupForFirst returns objDataPtr directly (= the obj).
                int32_t objId = pn;
                int32_t lc = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(objId)))));
                ::manager::LayoutClass* const lcObj =
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(lc));
                auto RD = [](int32_t a) -> int32_t {
                    return *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(a)));
                };
                int32_t sub = lc ? RD(lc + 0x140) : 0;
                int32_t matBlk = lc ? RD(lc + 0x144) : 0;
                int32_t worldPtr = lc ? RD(lc + 0x134) : 0;
                int32_t resW = matBlk ? RD(matBlk) : 0;
                int32_t mesh = resW ? RD(resW + 0x20) : 0;
                SDL_Log("[draw-slot] objId=0x%08x lc=0x%08x sub(+0x140)=0x%08x vis(+0x1b8)=%d", objId, lc, sub,
                        lc ? static_cast<uint8_t>(lcObj->collisionEnable) : -1);
                if (sub)
                    SDL_Log("[draw-slot] disp +0xd0=0x%08x +0xd8=0x%08x +0xdc=0x%08x +0xe0=0x%08x prio(+0x20)=%f",
                            RD(sub + 0xd0), RD(sub + 0xd8), RD(sub + 0xdc), RD(sub + 0xe0),
                            *reinterpret_cast<float*>(static_cast<uintptr_t>(static_cast<uint32_t>(sub)) + 0x20));
                SDL_Log(
                    "[draw-slot] matBlk(lc+0x144)=0x%08x resW=0x%08x meshRes=0x%08x world(lc+0x134)=0x%08x f260=0x%llx",
                    matBlk, resW, mesh, worldPtr,
                    matBlk ? static_cast<unsigned long long>(*reinterpret_cast<uint64_t*>(
                                 static_cast<uintptr_t>(static_cast<uint32_t>(matBlk)) + 0x260))
                           : 0ull);
                ::kernel::isysGroupForExit(pn);
            }
        }
    }
}

// Mirrors: iosDlSwap() — swap display lists, submit to GS
//   PS2: swaps front/back display list buffers, DMA submits to GS
//   PC: bgfx::frame() submits all queued draw calls to GPU
// The first part, before the frame's screenshot requests (with full split it submits the first half).
inline void dlSwapBegin() {
    // Bloom chain (grab/ladder/blur/composite) — after all scene submissions.
    if (!quietPass())
        manager::getBloomBackend().submitPasses();

    auto& s = state();
    const bool halves = kernel::platform::coop::view().full;

    // Flush queued KERNEL GS primitives (gsBox/gsBoxLine) before frame end
    if (!halves)
        kernel::gsFlushRects(s.colorProg, 2);  // View 2: the debug rects, with photo mode's panel and album

    {
        const bool diagCursor = AOM_DBG_ON(DiagDlcursor);
        auto dlsCell = [](std::uint32_t addr) -> std::uint32_t {
            return *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(addr));
        };
        std::uint32_t preCursor = 0;
        if (diagCursor)
            preCursor = static_cast<std::uint32_t>(dlState()->packetPtrPath1);

        kernel::iosGPFrameInit();  // 0x4001A2E0 — the GP loop's last call

        if (diagCursor) {
            static std::uint32_t s_frames = 0;    // frames observed under the gate
            static std::uint32_t s_missed = 0;    // frames where the reset did NOT land
            static std::uint32_t s_maxUsed = 0;   // largest single-frame advance seen
            static std::uint32_t s_prevPost = 0;  // last frame's post-reset cursor
            static bool s_decreased = false;      // did the cursor EVER go backwards?

            const std::uint32_t idx = static_cast<std::uint32_t>(dlState()->workBufId);
            const std::uint32_t bank = static_cast<std::uint32_t>(dlState()->bufferBase[idx]);
            const std::uint32_t post = static_cast<std::uint32_t>(dlState()->packetPtrPath1);
            const bool reset = (post == bank);
            if (!reset)
                ++s_missed;
            if (post < preCursor)
                s_decreased = true;

            std::uint32_t used = 0;
            if (s_prevPost != 0 && preCursor >= s_prevPost)
                used = preCursor - s_prevPost;
            if (used > s_maxUsed)
                s_maxUsed = used;
            s_prevPost = post;
            ++s_frames;

            if (s_frames <= 60) {
                SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION,
                            "AOM_DIAG_DLCURSOR f=%u idx=%u pre=%08X post=%08X bank=%08X "
                            "used=%u reset=%d",
                            s_frames, idx, preCursor, post, bank, used, reset ? 1 : 0);
            }
            if (s_frames == 60) {
                SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION,
                            "AOM_DIAG_DLCURSOR SUMMARY frames=%u missed=%u maxUsed=%u "
                            "monotonic=%d",
                            s_frames, s_missed, s_maxUsed, s_decreased ? 0 : 1);
            }
        }

        if (AOM_DBG_ON(DiagDllayer)) {
            static std::uint32_t s_lframes = 0;
            static std::int32_t s_depthMin = 0;
            static std::int32_t s_depthMax = 0;
            static std::uint32_t s_slotOr = 0;  // OR-latch over the first four stack slots

            const std::int32_t ceil = kernel::iosDlGetLayerNum();
            const std::int32_t depth = reinterpret_cast<const std::int32_t&>(dlLayerDepth());
            std::uint32_t slots = 0;
            for (std::uint32_t i = 0; i < 4; ++i) {
                slots |= static_cast<std::uint32_t>(dlState()->layerStack[i]);
            }
            s_slotOr |= slots;
            if (s_lframes == 0) {
                s_depthMin = depth;
                s_depthMax = depth;
            }
            if (depth < s_depthMin)
                s_depthMin = depth;
            if (depth > s_depthMax)
                s_depthMax = depth;
            ++s_lframes;

            const std::int32_t curStruct = kernel::iosDlGetLayer();
            const std::uint32_t curCell = static_cast<std::uint32_t>(dlState()->layer);

            if (s_lframes <= 60) {
                SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION,
                            "AOM_DIAG_DLLAYER f=%u ceil=%d depth=%d slots=%08X curStruct=%d "
                            "curCell=%u",
                            s_lframes, ceil, depth, slots, curStruct, curCell);
            }
            if (s_lframes == 60) {
                SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION,
                            "AOM_DIAG_DLLAYER SUMMARY frames=%u ceil=%d depthMin=%d depthMax=%d "
                            "slots=%08X curStruct=%d curCell=%u",
                            s_lframes, ceil, s_depthMin, s_depthMax, s_slotOr, curStruct, curCell);
            }
        }
    }

    // Real-time stats in the WINDOW TITLE BAR, from the performance overlay's frame counter (presented
    // pictures, averaged over its ~250 ms windows).
    if (!quietPass()) {
        kernel::platform::perfOverlay::notePresent();
        aom::dbg::frameTimingNotePresent();
    }
#if !defined(__ANDROID__)
    // Not on Android: no title bar, and each change lays the window out again, which keeps about 2 KB in libgui.
    if (s.window) {
        static uint32_t s_titleClosed = 0;
        const kernel::platform::perfOverlay::FrameCounter& fc = kernel::platform::perfOverlay::frameCounter();
        if (fc.closed != s_titleClosed) {
            s_titleClosed = fc.closed;
            char title[192];
            SDL_snprintf(title, sizeof(title), "Awakening of Mono  |  %s  |  %.1f FPS  |  %.2f ms  |  frame %u",
                         bgfx::getRendererName(bgfx::getRendererType()), fc.fps, fc.avgMs, s.frameCount);
            SDL_SetWindowTitle(s.window, title);
        }
    }
#endif

    if (halves) {
        submitFirstHalf();
        kernel::gsFlushRects(s.colorProg, 2);
    }
}

inline void dlSwap() {
    auto& s = state();
    auto coarseSleepMs = [](uint32_t ms) {
#ifdef _WIN32
        static HANDLE s_timer =
            ::CreateWaitableTimerExW(nullptr, nullptr, 0x00000002u /*HIGH_RESOLUTION*/, TIMER_ALL_ACCESS);
        LARGE_INTEGER due;
        due.QuadPart = -static_cast<LONGLONG>(ms) * 10000;
        if (s_timer && ::SetWaitableTimer(s_timer, &due, 0, nullptr, nullptr, FALSE) &&
            ::WaitForSingleObject(s_timer, INFINITE) == WAIT_OBJECT_0)
            return;
#endif
        SDL_Delay(ms);
    };
    int& s_refreshHz = hostDisplayRefreshHz();
    static uint32_t s_refreshPoll = 0;
    static uint64_t s_lastSwapPc = 0;
    if (s.window && (s_refreshPoll++ % 60u) == 0u) {
        SDL_DisplayMode dm{};
        const int di = SDL_GetWindowDisplayIndex(s.window);
        s_refreshHz = (di >= 0 && SDL_GetCurrentDisplayMode(di, &dm) == 0) ? dm.refresh_rate : 0;
#if defined(__ANDROID__) && AOM_ANDROID_APK
        if (const int hz = ::kernel::platform::androidDisplayRefreshPoll(); hz > 0)
            s_refreshHz = hz;
        kernel::spu2::outputPoll();
#endif
        const int simHz = aom::dbg::simulatedRefreshHz();
        ::kernel::platform::pacingRefreshHz() = simHz != 0 ? simHz : s_refreshHz;
    }
    const bool hz50 =
        ::kernel::platform::displaymode() == 1 || ::kernel::platform::getKernelPlatform().vintr.movieClock50;
    const bool vsyncPaces = bgfx::getRendererType() != bgfx::RendererType::Noop && ::kernel::platform::hostVsync() &&
                            (hz50 ? s_refreshHz >= 49 && s_refreshHz <= 51 : s_refreshHz >= 59 && s_refreshHz <= 61);
    // frame_rate = 30: at most one present per two fields. Frame-locked runs (no VBlank clock) give
    // each frame one field of game time, so they ignore it; a movie keeps its own rate.
    const bool halfRate = ::kernel::platform::frameRateCap() == 30 && hostVBlankClock().last != 0 &&
                          !::kernel::platform::getKernelPlatform().vintr.movieClock50;
    const int halfRateHz = hz50 ? 25 : 30;
    const int halfVblanks = (s_refreshHz + halfRateHz / 2) / halfRateHz;
    const bool halfVsync = halfRate && bgfx::getRendererType() != bgfx::RendererType::Noop &&
                           ::kernel::platform::hostVsync() && halfVblanks >= 2 &&
                           std::abs(s_refreshHz - halfVblanks * halfRateHz) <= 1;
    if (static int s_halfLogged = 0; halfRate && s_halfLogged != 1 + halfVsync) {
        s_halfLogged = 1 + halfVsync;
        SDL_Log("[frame_rate] 30: %d Hz display, %s", s_refreshHz,
                halfVsync ? "vsync'd present every second field" : "timed deadline every second field");
    }
    // The frame's layered replay is submitted before the wait, so its cost is inside the floor
    // rather than added after it.
    if (kernel::platform::coop::view().full)
        submitSecondHalf();
    else
        manager::getGsMeshBackend().endFrame();
    kernel::getGsPath1Backend().endFrame();
    kernel::platform::coop::closeReplayWindow();
    aom::dbg::frameTimingMark(aom::dbg::FramePhase::PrePace);
#if defined(__ANDROID__) && AOM_ANDROID_APK
    ::kernel::platform::androidPerfWorkEnd();
#endif
    passTime().waitBegin = static_cast<std::int64_t>(SDL_GetPerformanceCounter());
    // Display pacing: the vsync'd swap is the only wait, and padRead never raised a VBlank early.
    const bool displayPaced = kernel::platform::displayPacing().field != 0;
    if (const HostVBlankClock& vb = hostVBlankClock(); vb.last != 0 && !displayPaced) {
        const uint64_t holdTick = static_cast<uint64_t>(vb.last - vb.field / 2);
        const uint64_t freq = SDL_GetPerformanceFrequency();
        const uint64_t nowPc = SDL_GetPerformanceCounter();
        if (nowPc + freq / 1000 < holdTick)
            coarseSleepMs(static_cast<uint32_t>((holdTick - nowPc - freq / 1000) * 1000 / freq));
        ::kernel::platform::hostSleepNear(static_cast<std::int64_t>(holdTick));
        while (SDL_GetPerformanceCounter() < holdTick) { /* busy-wait <1 ms */
        }
    }
    if (halfVsync) {
        // The hand-off goes 1 ms after a compositor vblank at least halfVblanks vblanks after the last
        // one, so the vsync'd present lands on every halfVblanks-th vblank while the GPU fits in that
        // span. A floor from the last hand-off alone drifts against the vblanks and every few frames
        // presents one vblank early. Without the compositor's timing, that floor is the fallback.
        static int64_t s_halfGrid = 0;  // the vblank the last hand-off followed
        const int64_t freq = static_cast<int64_t>(SDL_GetPerformanceFrequency());
        int64_t lastVb = 0, period = 0;
        const bool grid = ::kernel::platform::hostVBlankGrid(lastVb, period) && s_refreshHz > 0 &&
                          std::abs(period * s_refreshHz - freq) < freq / 20;
        const auto vblankAtOrBefore = [&](int64_t t) {
            const int64_t d = t - lastVb;
            return lastVb + (d >= 0 ? d / period : -((period - 1 - d) / period)) * period;
        };
        int64_t target = 0;
        if (grid && s_halfGrid != 0) {
            const int64_t minG = s_halfGrid + halfVblanks * period - period / 2;
            target = vblankAtOrBefore(minG - 1) + period + freq / 1000;
        } else if (!grid && s_lastSwapPc != 0) {
            target = static_cast<int64_t>(s_lastSwapPc) + 2 * freq / (hz50 ? 50 : 60) - freq / 1000;
        }
        int64_t nowPc = static_cast<int64_t>(SDL_GetPerformanceCounter());
        if (target != 0 && target - nowPc < freq / 4) {
            if (nowPc + freq / 1000 < target)
                coarseSleepMs(static_cast<uint32_t>((target - nowPc - freq / 1000) * 1000 / freq));
            ::kernel::platform::hostSleepNear(static_cast<std::int64_t>(target));
            while (static_cast<int64_t>(SDL_GetPerformanceCounter()) < target) { /* busy-wait <1 ms */
            }
            nowPc = static_cast<int64_t>(SDL_GetPerformanceCounter());
        }
        s_halfGrid = grid ? vblankAtOrBefore(nowPc) : 0;
    } else if (vsyncPaces && !displayPaced && kernel::platform::hostGetEnv("AOM_NO_FPS_CAP") == nullptr &&
               s_lastSwapPc != 0) {
        const uint64_t freq = SDL_GetPerformanceFrequency();
        const uint64_t floorTick = s_lastSwapPc + freq / (hz50 ? 50 : 60) - freq / 2000;  // a field - 0.5 ms
        const uint64_t nowPc = SDL_GetPerformanceCounter();
        if (nowPc + freq / 1000 < floorTick)
            coarseSleepMs(static_cast<uint32_t>((floorTick - nowPc - freq / 1000) * 1000 / freq));
        ::kernel::platform::hostSleepNear(static_cast<std::int64_t>(floorTick));
        while (SDL_GetPerformanceCounter() < floorTick) { /* busy-wait <1 ms */
        }
    } else if (!vsyncPaces && !displayPaced && kernel::platform::hostGetEnv("AOM_NO_FPS_CAP") == nullptr) {
        static uint64_t s_nextSwapTick = 0;  // perf-counter deadline for this frame
        const uint64_t freq = SDL_GetPerformanceFrequency();
        // A field once the VBlank clock runs, so the deadline and the VBlank keep one rate.
        const uint64_t framePeriod =
            (hz50 ? freq / 50 : (hostVBlankClock().last != 0 ? freq * 1001u / 60000u : freq / 60)) * (halfRate ? 2 : 1);
        uint64_t nowPc = SDL_GetPerformanceCounter();
        if (s_nextSwapTick == 0 || nowPc > s_nextSwapTick + framePeriod * 4) {
            // First frame, or we fell >4 frames behind (stall / breakpoint) — resync the
            // deadline to now instead of trying to "catch up" by running uncapped.
            s_nextSwapTick = nowPc + framePeriod;
        } else {
            // Coarse sleep to ~1 ms before the deadline.
            const uint64_t oneMs = freq / 1000;
            while (true) {
                nowPc = SDL_GetPerformanceCounter();
                if (nowPc + oneMs >= s_nextSwapTick)
                    break;
                uint64_t remainMs = (s_nextSwapTick - nowPc - oneMs) * 1000 / freq;
                if (remainMs == 0)
                    break;
                coarseSleepMs(static_cast<uint32_t>(remainMs));
            }
            // Fine spin to the exact deadline.
            ::kernel::platform::hostSleepNear(static_cast<std::int64_t>(s_nextSwapTick));
            while (SDL_GetPerformanceCounter() < s_nextSwapTick) { /* busy-wait <1 ms */
            }
            s_nextSwapTick += framePeriod;  // schedule next frame's deadline
        }
    }
    aom::dbg::frameTimingMark(aom::dbg::FramePhase::Paced);
    // After the pacing wait, so the pointer is read as late as it can be.
    if (!quietPass()) {
        manager::touchPadDraw();
        kernel::platform::hostMenuCursor().submit(s.window);
    }

    // The floor runs from one frame hand-off to the next, so bgfx::frame's own time overlaps it.
    s_lastSwapPc = SDL_GetPerformanceCounter();
    const bool dropDraws = quietPass() && kernel::getGsVramBackend().frameDropped;
    if (dropDraws)
        bgfx::setDebug(kernel::bgfxDebugFlags() | BGFX_DEBUG_IFH);
    if (!quietPass())
        blendPaceHandOver(true);
    manager::ModelRenderer::finishAllSkins();
    const uint32_t bgfxFrameNo = bgfx::frame();
    if (dropDraws)
        bgfx::setDebug(kernel::bgfxDebugFlags());
    noteFrameSubmitted(bgfxFrameNo, !dropDraws);
    {
        // With the pacing off, bgfx::frame() may wait for the vblank too; the GPU's part is read from its timer.
        const auto ms = [](std::int64_t from, std::int64_t to) {
            return static_cast<float>(static_cast<double>(to - from) * 1000.0 /
                                      static_cast<double>(SDL_GetPerformanceFrequency()));
        };
        const PassTime& pt = passTime();
        kernel::platform::catchUp().notePass(
            ms(pt.begin, pt.waitBegin),
            displayPaced ? ms(pt.waitBegin, static_cast<std::int64_t>(SDL_GetPerformanceCounter())) : 0.0f,
            !quietPass(), !dropDraws);
    }
#if defined(__ANDROID__) && AOM_ANDROID_APK
    ::kernel::platform::androidPerfFrameDone(!quietPass(), displayPaced && s_refreshHz > 0
                                                               ? 1000000000LL / s_refreshHz
                                                               : (hz50 ? 20000000LL : 16683333LL) * (halfRate ? 2 : 1));
#endif
    if (!quietPass())
        aom::dbg::simulatedVblankWait();
#if AOM_DEBUG_TOOLS
    ::aom::dbg::viewKindCommit(bgfxFrameNo, ::aom::dbg::drawCounter().cur.draws);
#endif

    ++kernel::getIntrGpCount();                                   // 0x40015DF4
    if (const auto gpHook = kernel::getDLState().gpFinishFunc) {  // 0x40015DF8/E04
        gpHook();                                                 // 0x40015E0C jalr
    }

    s.frameCount++;
#if AOM_DEBUG_TOOLS
    ::aom::dbg::clipProbeFrame() = s.frameCount;
    if (AOM_DBG_ON(DiagHeap)) {
        static std::size_t s_minAll = ~std::size_t{0}, s_minWin = ~std::size_t{0};
        const std::size_t remain = kernel::iosGetMallocRootPtnRemainSize();
        s_minAll = std::min(s_minAll, remain);
        s_minWin = std::min(s_minWin, remain);
        // The garbage partition (the terrain chips' files): free bytes and the largest free block.
        std::uint32_t gbFree = 0, gbLargest = 0;
        if (const std::uint32_t gb = *kernel::ps2mem::ps2ptr<std::uint32_t>(kernel::gbPtn)) {
            std::uint32_t block =
                ::kernel::heaplink::lnkAddr(kernel::ps2mem::ps2ptr<const kernel::MallocPtn>(gb)->firstBlock);
            for (int guard = 0; block != 0 && guard < 100000; ++guard) {
                if (((kernel::ps2mem::ps2ptr<const kernel::MallocAlloc>(block)->prevAllocAndFlags >> 24) & 1u) == 0) {
                    const std::uint32_t sz =
                        ::kernel::heaplink::lnkAddr(kernel::ps2mem::ps2ptr<const kernel::MallocAlloc>(block)->size);
                    gbFree += sz;
                    gbLargest = std::max(gbLargest, sz);
                }
                const std::uint32_t next =
                    ::kernel::heaplink::lnkAddr(kernel::ps2mem::ps2ptr<const kernel::MallocAlloc>(block)->nextAlloc);
                if (next <= block)
                    break;
                block = next;
            }
        }
        // Terrain chip slots by state (grid 0x4022CD30, SeamlessStageChip::objState).
        int chipState[8] = {};
        if (const std::uint32_t grid = reinterpret_cast<std::uint32_t&>(::stageChipTable())) {
            const int cells = ::stageChipCountX() * ::stageChipCountZ();
            for (int c = 0; c < cells && c < 65536; ++c) {
                const ::gamecore::SeamlessStageChip* const chip =
                    kernel::ps2mem::ps2ptr<const ::gamecore::SeamlessStageChip>(grid + c * 0x18u);
                for (int l = 0; l < 2; ++l)
                    ++chipState[static_cast<std::uint32_t>(chip->objState[l]) & 7u];
            }
        }
        // terrain_far: frames whose background clip had to come back in front of a cell with no chip.
        static int s_bgRetreat = 0;
        static float s_bgMinUsed = 1e9f;
        if (kernel::platform::terrainFarApplied() > 0 &&
            kernel::platform::terrainFarBackgroundNearUsed() < kernel::platform::terrainFarBackgroundNearNominal()) {
            ++s_bgRetreat;
            s_bgMinUsed = std::min(s_bgMinUsed, kernel::platform::terrainFarBackgroundNearUsed());
        }
        static std::uint32_t s_gbMinFree = ~0u, s_gbMinLargest = ~0u;
        s_gbMinFree = std::min(s_gbMinFree, gbFree);
        s_gbMinLargest = std::min(s_gbMinLargest, gbLargest);
        if (s.frameCount % 300 == 0) {
            AOM_DBG_LOG("[heap] f=%u remain=%zu min300=%zu minAll=%zu r1=%d r2=%d td=%d tf=%d zfar=%.0f camFar=%.0f "
                        "gbFree=%u gbLargest=%u gbMinFree=%u gbMinLargest=%u",
                        static_cast<unsigned>(s.frameCount), remain, s_minWin, s_minAll, seamlessHighModelDispDist(),
                        seamlessMiddleModelDispDist(), kernel::platform::terrainDetailShift(),
                        kernel::platform::terrainFarCells(), ::zFogFar(), ::manager::iosgluGetCameraContext()->farClipZ,
                        gbFree, gbLargest, s_gbMinFree, s_gbMinLargest);
            AOM_DBG_LOG("[heap] f=%u chip slots by state 1=%d 2=%d 3=%d 4=%d 5=%d 6=%d",
                        static_cast<unsigned>(s.frameCount), chipState[1], chipState[2], chipState[3], chipState[4],
                        chipState[5], chipState[6]);
            AOM_DBG_LOG("[heap] f=%u bgNear used=%.0f of %.0f, retreated %d frames (min %.0f), last gap cell (%d,%d) "
                        "states %x",
                        static_cast<unsigned>(s.frameCount), kernel::platform::terrainFarBackgroundNearUsed(),
                        kernel::platform::terrainFarBackgroundNearNominal(), s_bgRetreat, s_bgMinUsed,
                        kernel::platform::terrainFarBackgroundGap()[0], kernel::platform::terrainFarBackgroundGap()[1],
                        kernel::platform::terrainFarBackgroundGap()[2]);
            AOM_DBG_LOG("[heap] f=%u hostArenaRemain=%zu", static_cast<unsigned>(s.frameCount),
                        kernel::ps2mem::rootRemaining());
            s_minWin = ~std::size_t{0};
        }
        // Which 64 KB granules of the EE main-RAM window below the info area hold anything.
        if (s.frameCount % 3000 == 0) {
            std::uint32_t used = 0, lo = 0, hi = 0;
            for (std::uint32_t g = 0x00010000u; g < kernel::ps2mem::LOW_RAM_END; g += 0x10000u) {
                const std::uint64_t* w = reinterpret_cast<const std::uint64_t*>(static_cast<std::uintptr_t>(g));
                bool nz = false;
                for (int i = 0; i < 0x10000 / 8 && !nz; ++i)
                    nz = w[i] != 0 && (g + i * 8u < kernel::rootPtn || g + i * 8u >= kernel::mallocStartAdrs + 4u);
                if (nz) {
                    ++used;
                    if (!lo)
                        lo = g;
                    hi = g + 0x10000u;
                }
            }
            AOM_DBG_LOG("[heap] f=%u lowWindow nonzero64K=%u lo=0x%08x hi=0x%08x", static_cast<unsigned>(s.frameCount),
                        used, lo, hi);
            kernel::heapdiag::Walk hw;
            kernel::heapdiag::walkPartition(hw, kernel::rootPtn, kernel::ps2mem::infoAreaEnd(), true, 0);
            AOM_DBG_LOG("[heap] f=%u invariants partitions=%ld blocks=%ld faults=%ld%s%s",
                        static_cast<unsigned>(s.frameCount), hw.partitions, hw.blocks, hw.faults,
                        hw.faults ? " first: " : "", hw.first);
        }
    }
    gamecore::aom_coopP2WarpTick(static_cast<unsigned>(s.frameCount));
    gamecore::aom_coopPickupSessionTest(static_cast<unsigned>(s.frameCount));
    if (AOM_DBG_ON(DiagCoopstream))
        gamecore::aom_coopStreamDiag(static_cast<unsigned>(s.frameCount));
    if (AOM_DBG_ON(DiagCooparea))
        kernel::platform::coop::areaDiag(static_cast<unsigned>(s.frameCount));
#endif
}

// ===================================================================
// Resize — handle window resize event
// ===================================================================

// The back buffer at state()'s size. On Android every reset names the window again: bgfx forgets a changed window at a
// second reset in the same frame, and SDL repeats the size right after a return to the foreground.
inline void resetBackBuffer(bool vsync) {
#if defined(__ANDROID__) && AOM_ANDROID_APK
    if (!kernel::platform::androidRenewSurface(state().window))
        return;  // in the background; the return resets
#endif
    bgfx::reset(state().width, state().height, vsync ? BGFX_RESET_VSYNC : BGFX_RESET_NONE);
}

inline void resize(uint32_t w, uint32_t h) {
    auto& s = state();
    s.width = w;
    s.height = h;
    resetBackBuffer(::kernel::platform::hostVsync());
    bgfx::setViewRect(0, 0, 0, bgfx::BackbufferRatio::Equal);
    kernel::getGsVramBackend().noteView0Clear(0, 0);
    manager::getSpriteBackend().setScreenSize(w, h);
}

// vsync: the Options menu changes it in place; the back buffer is reset with the new present mode.
inline void applyVsyncSetting() {
    static bool s_applied = ::kernel::platform::hostVsync();
    const bool on = ::kernel::platform::hostVsync();
    if (on == s_applied || bgfx::getRendererType() == bgfx::RendererType::Noop)
        return;
    s_applied = on;
    resetBackBuffer(on);
}

// ===================================================================
// Shutdown — matches PS2 module unload order (reverse of init)
// ===================================================================

inline void shutdown() {
    auto& s = state();
    gamecore::stats::flush();

    // PC debug UI — no PS2 equivalent, stays here
    aom::dbg::uiShutdown();

    // Ported manager::graphExit() handles backend teardown (fog, platform, audio).
    manager::graphExit();

    // Release the GS->bgfx mesh cache while bgfx is still alive (its static
    // instance would otherwise destroy bgfx handles at atexit, after shutdown).
    manager::getGsMeshBackend().shutdown();

    kernel::controller_light::releaseAll("exit");
    if (s.controller) {
        SDL_GameControllerClose(s.controller);
        s.controller = nullptr;
    }
    if (s.controller2) {
        SDL_GameControllerClose(s.controller2);
        s.controller2 = nullptr;
    }
    for (SDL_GameController* c : s.pads)
        SDL_GameControllerClose(c);
    s.pads.clear();

    if (bgfx::isValid(s.s_texColor))
        bgfx::destroy(s.s_texColor);
    if (bgfx::isValid(s.texProg))
        bgfx::destroy(s.texProg);
    if (bgfx::isValid(s.colorProg))
        bgfx::destroy(s.colorProg);

    s.initialized = false;
}

}  // namespace runtime
