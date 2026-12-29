#include "manager/geometry/geometry_pointer_struct.h"
#include "debug/debug_hooks_backend.h"
#include <SDL.h>
#include "kernel/platform/version_backend.h"
#include "kernel/platform/sdl_syswm_backend.h"
#include "kernel/platform/android_shell_backend.h"
#include <bgfx/bgfx.h>
#include <bgfx/platform.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>

// File scope, ahead of runtime.h: the manager fragments that read it include no headers.
#include "manager/character/character_class_struct.h"
#include "gamecore/script/character_work_retail_layout.h"
#include "gamecore/script/character_work_struct.h"
#include "gamecore/motion/move_ctrl_work_struct.h"
#include "manager/sprite/sprite_class_struct.h"
#include "gamecore/script/scr_data_ctrl_work_struct.h"
#include "manager/collision/collision_finder_struct.h"
#include "manager/geometry/geometry_pointer/cloth_work_struct.h"
#include "kernel/isys/isys_obj_struct.h"

#include "kernel/memory/ps2_memory.h"          // PS2 address-space reservation (must init first)
#include "kernel/debug/crash_handler.h"        // symbolized fault reporting (run-phase)
#include "kernel/render/screenshot_backend.h"  // bgfx screenshot callback (headless verify)
#include "kernel/render/shader_cache_backend.h"
#include "kernel/platform/settings_backend.h"
#include "kernel/platform/host_menu_mouse_backend.h"
#include "kernel/platform/window_backend.h"
#include "kernel/platform/detached_worker_backend.h"
#include "kernel/platform/app_icon_backend.h"
#include "kernel/platform/renderer_backend.h"
#include "kernel/platform/net_selftest_backend.h"
#include "kernel/platform/net_session_backend.h"
#include "kernel/platform/net_online_backend.h"
#include "kernel/platform/net_window_backend.h"
#include "runtime.h"  // PS2 boot sequence + frame loop (KERNEL→MANAGER→GAMECORE)
#if AOM_DEBUG_TOOLS
#include "debug/ui/debug_menu_impl.h"  // PC debug menu Phase 1: out-of-line DebugUI accessor wiring
#include "debug/cutscene/lws_probe.h"  // the LWS cut probes (aom::dbg)
#include "debug/text_samples.h"        // AOM_TEXT_SAMPLES: font-text sample PNGs
#endif
#include "link/link_bridges.h"  // LINK-PHASE: forwarding bridges + force-emit for unresolved helpers

#include "kernel/kernel.h"             // KERNEL: 41/41 files — the whole module compiles
#include "manager/manager_active.h"    // MANAGER: 317/601 proven-compiling files
#include "gamecore/gamecore_active.h"  // GAMECORE: 132/497 proven-compiling files
#include "kernel/sound/spu2_output_backend.h"
#include "kernel/platform/mod_objects_backend.h"
#include "kernel/platform/open_url_backend.h"
#if AOM_MOD_HOOKS
#include "kernel/platform/mod_bindings_backend.h"
#include "kernel/platform/mod_hook_lua_backend.h"
#include "gamecore/boss/mod_colossus_backend.h"
#include "gamecore/stage/mod_arena_backend.h"
#include "gamecore/stage/mod_ambient_backend.h"
#include "gamecore/stage/mod_terrain_backend.h"
#include "gamecore/stage/mod_water_backend.h"
#include "gamecore/stage/mod_placed_backend.h"
#include "gamecore/stage/mod_ball_backend.h"
#include "gamecore/stage/mod_sky_backend.h"
#include "gamecore/stage/mod_sound_backend.h"
#include "gamecore/player/mod_player_backend.h"
#include "gamecore/ui/mod_photo_backend.h"
#include "kernel/io/mod_group_fit_backend.h"
#include "kernel/io/mod_group_unload_backend.h"
#include "kernel/platform/mod_interface_backend.h"
#endif
#include "kernel/platform/mod_launch_backend.h"
#include "kernel/platform/update_restart_backend.h"
#include "kernel/debug/crash_report_info_backend.h"
#if AOM_DEBUG_TOOLS
#include "debug/ui/player_cheats.h"    // F1 Player cheats: needs the gamecore accessors above
#include "debug/ui/equipment_panel.h"  // F1 Equipment: same
#include "debug/ui/boss_panel.h"       // F1 Boss panel: same
#include "debug/ui/warp_boss_ui.h"     // F1 Warp / Boss window: same (Kill reads the Boss panel)
#include "debug/ui/scene_selector.h"   // F1 Scene selector: same
#include "debug/ui/char_status.h"      // F1 Character Status: same
#include "debug/ui/light_source_ui.h"
#include "debug/ui/global_light_ui.h"
#include "debug/ui/sword_glow_ui.h"
#include "debug/ui/eye_glow_ui.h"
#include "debug/ui/camera_mode_ui.h"
#include "debug/ui/memory_monitor_ui.h"
#include "debug/ui/se_test_ui.h"
#include "debug/ui/checkpoint_load_ui.h"
#include "debug/ui/surface_viz.h"  // developer mode's colossus surfaces: after mod_colossus_backend.h
#endif
#if AOM_MOD_HOOKS
#include "gamecore/boss/mod_workbench_backend.h"  // developer mode's workbench: after the F1 tools it reuses
#endif

namespace {
constexpr int kInitialWidth = 1280;
constexpr int kInitialHeight = 960;

bgfx::PlatformData getPlatformData(SDL_Window* window) {
    SDL_SysWMinfo wmi;
    SDL_VERSION(&wmi.version);
    SDL_GetWindowWMInfo(window, &wmi);

    bgfx::PlatformData pd{};
#if defined(_WIN32)
    pd.nwh = wmi.info.win.window;
#elif defined(__ANDROID__)
    pd.nwh = wmi.info.android.window;
#elif defined(__linux__)
#if defined(SDL_VIDEO_DRIVER_WAYLAND)
    // SDL_VIDEODRIVER=wayland: bgfx wraps the wl_surface in a wl_egl_window (GL) or a VkSurface itself.
    if (wmi.subsystem == SDL_SYSWM_WAYLAND) {
        pd.type = bgfx::NativeWindowHandleType::Wayland;
        pd.ndt = wmi.info.wl.display;
        pd.nwh = wmi.info.wl.surface;
        return pd;
    }
#endif
    pd.ndt = wmi.info.x11.display;
    pd.nwh = reinterpret_cast<void*>(static_cast<uintptr_t>(wmi.info.x11.window));
#elif defined(__APPLE__)
    pd.nwh = wmi.info.cocoa.window;
#endif
    return pd;
}

}

int main(int argc, char* argv[]) {
#if AOM_ANDROID_APK
    if (!kernel::platform::androidOnGameThread)
        kernel::platform::androidRunOnGameThread(main, argc, argv);
#endif
#ifdef __ANDROID__
    kernel::platform::androidShellInit();
#endif
#if defined(__ANDROID__) && AOM_ANDROID_APK
    kernel::platform::androidLifecycleHints();
    kernel::platform::androidSharedFolder();
#endif
    const char* screenshotPath = nullptr;
    const char* startStage = nullptr;
    const char* startStageAfter = nullptr;
    const char* startArea = nullptr;
    bool skipBoot = false;              // --skip-boot: st_gameflow's no-boot arm (no logo/OP1/title)
    const char* garbageHeap = nullptr;  // --garbage-heap <bytes>: garbage partition size (0xDE0000)
    const char* stageFile = nullptr;
    const char* stageSlot = nullptr;
    const char* bossArg = nullptr;
    const char* warpArg = nullptr;
    const char* warpAfter = nullptr;
    bool listOnly = false;
    int exitFrames = 0;
    bool cutsceneFast = false, cutsceneSnap = false;
    const char* fastMult = "30";
    const char* snapShot = nullptr;
    const char* snapFrame = nullptr;
    const char* snapPct = nullptr;
    const char* snapTime = nullptr;
    const char* snapId = nullptr;
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc)
            screenshotPath = argv[++i];
        else if (std::strcmp(argv[i], "--exit-frames") == 0 && i + 1 < argc)
            exitFrames = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--cutscene-fast") == 0) {
            cutsceneFast = true;
            if (i + 1 < argc && argv[i + 1][0] != '-')
                fastMult = argv[++i];  // optional multiplier
        } else if (std::strcmp(argv[i], "--cutscene-snap") == 0 && i + 1 < argc) {
            cutsceneSnap = true;
            snapShot = argv[++i];
        } else if (std::strcmp(argv[i], "--snap-frame") == 0 && i + 1 < argc)
            snapFrame = argv[++i];
        else if (std::strcmp(argv[i], "--snap-pct") == 0 && i + 1 < argc)
            snapPct = argv[++i];
        else if (std::strcmp(argv[i], "--snap-time") == 0 && i + 1 < argc)
            snapTime = argv[++i];
        else if (std::strcmp(argv[i], "--snap-id") == 0 && i + 1 < argc)
            snapId = argv[++i];
        else if (std::strcmp(argv[i], "--start-stage") == 0 && i + 1 < argc)
            startStage = argv[++i];
        else if (std::strcmp(argv[i], "--start-stage-after") == 0 && i + 1 < argc)
            startStageAfter = argv[++i];
        else if (std::strcmp(argv[i], "--start-area") == 0 && i + 1 < argc)
            startArea = argv[++i];
        else if (std::strcmp(argv[i], "--skip-boot") == 0)
            skipBoot = true;
        else if (std::strcmp(argv[i], "--garbage-heap") == 0 && i + 1 < argc)
            garbageHeap = argv[++i];
        else if (std::strcmp(argv[i], "--stage-file") == 0 && i + 1 < argc)
            stageFile = argv[++i];
        else if (std::strcmp(argv[i], "--stage-slot") == 0 && i + 1 < argc)
            stageSlot = argv[++i];
        else if (std::strcmp(argv[i], "--boss") == 0 && i + 1 < argc)
            bossArg = argv[++i];
        else if (std::strcmp(argv[i], "--warp") == 0 && i + 1 < argc)
            warpArg = argv[++i];
        else if (std::strcmp(argv[i], "--warp-after") == 0 && i + 1 < argc)
            warpAfter = argv[++i];
        else if (std::strcmp(argv[i], "--list") == 0)
            listOnly = true;
        else if (std::strcmp(argv[i], "--convert-character") == 0 && i + 1 < argc)
            return kernel::characterConvertSelfTest(argv[++i]);
        else if (std::strcmp(argv[i], "--import-image") == 0 && i + 2 < argc)
            return kernel::disc_import::selfTest(argv[i + 1], argv[i + 2]);
    }
    if (listOnly) {
        // The updater of an older version runs this one with --list before it installs it (tryProgram): it must go on
        // ending here with 0, without a window, a file or the game's data.
        aom::dbg::printWarpBossLists();
        return 0;
    }
    kernel::platform::update::boot();
    manager::textMakePlayerFontFolders();
    gamecore::crashUi::scriptedRun() = exitFrames != 0 || screenshotPath || startStage || skipBoot || bossArg ||
                                       warpArg || cutsceneFast || cutsceneSnap;
    kernel::debug::crashReportsPeekLastRun();
    gamecore::crashReportAtStart();
    gamecore::updateCheckAtStart();
    kernel::platform::modsRecoverAfterCrash();
    // AOM_NET_SELFTEST=1: the online network layer's self-test (net_selftest_backend.h), then the usual start.
    if (const char* v = kernel::platform::setting("AOM_NET_SELFTEST"); v && std::strcmp(v, "1") == 0) {
        std::string line;
        kernel::net::runSelfTest(kernel::net::buildHashOf(AOM_VERSION_STRING), line);
        SDL_Log("%s", line.c_str());
    }
    // --boss plays the retail New Game (first-start screen, title cross, OP2 skip) at cutscene speed,
    // jumps once the player is in the world, and presses Start 300 frames later to skip the colossus intro. With --skip-boot it keeps the no-boot arm instead, whose
    // restart reloads the opening stages and can fill the garbage partition before the boss area loads.
    const bool bossNewGame = bossArg != nullptr && !skipBoot;
    if (bossNewGame)
        cutsceneFast = true;
    // Cutscene CLI flags -> set the env gates + AOM_CUTSCENE_* the cinematic path already reads,
    // so a single command works with no exported env vars.  _putenv_s updates the CRT env that
    // std::getenv reads (same CRT), so every getenv gate below sees these.
    auto envset = [](const char* n, const char* v) { kernel::platform::hostSetEnv(n, v); };
    if (cutsceneFast || cutsceneSnap) {
        envset("AOM_NO_FPS_CAP", "1");
        if (cutsceneFast) {
            envset("AOM_CUTSCENE_SPEED", fastMult);
            if (exitFrames == 0)
                exitFrames = 4000;  // reach bit0 at 30x (~424 iters) + margin
        }
        if (cutsceneSnap) {
            envset("AOM_CUTSCENE_SNAP_SHOT", snapShot);
            if (snapFrame)
                envset("AOM_CUTSCENE_SNAP_FRAME", snapFrame);
            if (snapPct)
                envset("AOM_CUTSCENE_SNAP_PCT", snapPct);
            if (snapTime)
                envset("AOM_CUTSCENE_SNAP_TIME", snapTime);
            if (snapId)
                envset("AOM_CUTSCENE_SNAP_ID", snapId);
            if (exitFrames == 0)
                exitFrames = 4000;  // safety bound if the shot never resolves
        }
        SDL_Log("[cutscene-cli] fast=%d snap-shot=%s pos(frame/pct/time)=%s/%s/%s speed=%s -> gates set",
                (int)cutsceneFast, snapShot ? snapShot : "-", snapFrame ? snapFrame : "-", snapPct ? snapPct : "-",
                snapTime ? snapTime : "-", cutsceneFast ? fastMult : "1");
    }
    if (startStage)
        envset("AOM_START_STAGE", startStage);
    if (startStageAfter)
        envset("AOM_START_STAGE_AFTER", startStageAfter);
    if (startArea)
        envset("AOM_START_AREA", startArea);
    if (skipBoot)
        envset("AOM_SKIP_BOOT", "1");
    if (garbageHeap)
        envset("AOM_GARBAGE_HEAP_SIZE", garbageHeap);
    if (stageFile)
        envset("AOM_STAGE_FILE", stageFile);
    if (stageSlot)
        envset("AOM_STAGE_SLOT", stageSlot);
    if (bossArg) {
        envset("AOM_BOSS", bossArg);
        if (bossNewGame) {
            if (!std::getenv("AOM_PAD_SCRIPT")) {
                envset("AOM_PAD_SCRIPT", "650:cross,700:cross,1920:cross,2250:start");
                if (!std::getenv("AOM_BOSS_SKIP_INTRO"))
                    envset("AOM_BOSS_SKIP_INTRO", "300");
            }
            if (!warpAfter)
                envset("AOM_WARP_AFTER", "3400");
        }
    }
    if (warpArg)
        envset("AOM_WARP", warpArg);
    if (warpAfter)
        envset("AOM_WARP_AFTER", warpAfter);
    // Screenshot default frame count — AFTER the cutscene block so a cutscene snapshot keeps its
    // larger bound (the seek needs time) instead of quitting at the 90-frame screenshot default.
    if (screenshotPath && exitFrames == 0)
        exitFrames = 90;

    kernel::debug::installCrashHandler();
    kernel::debug::crashReportsStart();

    if (!kernel::ps2mem::reserve()) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "FATAL: PS2 memory-map reservation failed (low-4GB base occupied).");
#if defined(__ANDROID__) && AOM_ANDROID_APK
        gamecore::memoryRefusedAtStart();
#endif
        return 1;
    }

    // ===================================================================
    // KERNEL: iosInit() — SDL2 + bgfx initialization
    // ===================================================================

    const bool headless = std::getenv("AOM_HEADLESS") != nullptr;
    if (headless) {
        SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
        kernel::platform::hostEnvChanged();
        SDL_Log("[headless] SDL dummy video + bgfx Noop renderer");
    }
    kernel::pad_devices::setHints();

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }
    kernel::spu2::openOutput();

    // AOM_HIDDEN_WINDOW=1: the real GPU renderer into a window that is never shown, so screenshot
    // runs (agents, scripts) neither appear on screen nor take the keyboard focus.
    const bool hiddenWindow = !headless && std::getenv("AOM_HIDDEN_WINDOW") != nullptr;
    // AOM_WINDOW_SIZE=<w>x<h>: the initial window size (default 1280x960), saved on a resize.
    int winW = kInitialWidth, winH = kInitialHeight;
    bool savedSize = false;
    if (const char* ws = kernel::platform::setting("AOM_WINDOW_SIZE")) {
        int w = 0, h = 0;
        if (std::sscanf(ws, "%dx%d", &w, &h) == 2 && w >= 64 && h >= 64 && w <= 8192 && h <= 8192) {
            winW = w;
            winH = h;
            savedSize = true;
        }
    }
    int winX = 0, winY = 0;
    kernel::platform::HostWindowBackend::initialPlace(savedSize, winW, winH, winX, winY);
    kernel::platform::HostWindowBackend::shareScreen(winW, winH, winX, winY);
#ifdef __ANDROID__
    // Without SDL_WINDOW_VULKAN, SDL on Android adds SDL_WINDOW_OPENGL and connects its own EGL surface to the
    // window, and then neither bgfx's Vulkan swapchain nor its EGL surface can connect. Headless (the shell exe) has
    // SDL's dummy video, which refuses a Vulkan window. Not SDL_WINDOW_FULLSCREEN: SDL leaves fullscreen when the app
    // goes to the background, and the system bars could then stay on screen after the return.
    SDL_Window* window = SDL_CreateWindow(AOM_VERSION_STRING, winX, winY, winW, winH,
                                          headless ? 0u : (SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE));
#else
    SDL_Window* window =
        SDL_CreateWindow(AOM_VERSION_STRING, winX, winY, winW, winH,
                         hiddenWindow ? (SDL_WINDOW_HIDDEN | SDL_WINDOW_SKIP_TASKBAR) : SDL_WINDOW_RESIZABLE);
#endif
    if (!window) {
        SDL_Quit();
        return 1;
    }
#ifndef _WIN32
    kernel::platform::setAppWindowIcon(window);
#endif
    // display_mode = fullscreen goes fullscreen before bgfx takes the window's size.
    kernel::platform::HostWindowBackend::get().attach(window, winW, winH);
#ifdef __ANDROID__
    // The surface is the whole screen, whatever size was asked for.
    SDL_GetWindowSize(window, &winW, &winH);
#endif

    bgfx::Init binit{};
    binit.type = headless ? bgfx::RendererType::Noop : bgfx::RendererType::Count;
    binit.resolution.width = static_cast<uint32_t>(winW);
    binit.resolution.height = static_cast<uint32_t>(winH);
    // vsync = 0 (or AOM_NO_VSYNC, measurement): the present does not wait for the vblank.
    binit.resolution.reset = kernel::platform::hostVsync() ? BGFX_RESET_VSYNC : BGFX_RESET_NONE;
    // The vsync'd swap paces the frame (runtime.h dlSwap); one queued frame keeps that pacing
    // from buying input latency with the driver's default queue of three.
    binit.resolution.maxFrameLatency = 1;
#ifdef __ANDROID__
    // Vulkan only (bgfx's GL renderer ignores it): with one frame in flight the Adreno GPU idles while the
    // next frame is recorded, its clock governor settles at 235-487 MHz and OP1 runs at 17-24 fps; two
    // frames keep it fed.
    binit.resolution.maxFrameLatency = 2;
#endif
    if (!headless)
        binit.platformData = getPlatformData(window);
    binit.callback = aom::bgfxCallback();  // PNG screenshots + bgfx fatal/trace routing

#if defined(__ANDROID__) && AOM_ANDROID_APK
    kernel::platform::androidPerfBeforeRenderer();
#endif
    if (headless ? !bgfx::init(binit) : !kernel::platform::renderer::init(binit)) {
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
#if defined(__ANDROID__) && AOM_ANDROID_APK
    kernel::platform::androidPerfAfterRenderer();
#endif
#ifdef __ANDROID__
    if (!headless)
        kernel::platform::androidLogRenderCaps();
#endif
    aom::shaderCacheOpen();
#if defined(_WIN32)
    // The frame is paced by a timed wait and a vsync'd swap. On a loaded machine a Normal-class
    // process wakes late and loses slices mid-frame (17-200 ms frames in any phase); above
    // Normal it runs ahead of background work.
    if (!headless && !hiddenWindow)
        SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
#endif

    bgfx::setViewClear(0, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, kernel::getGsVramBackend().bgColorRgba(), 1.0f, 0);
    bgfx::setViewRect(0, 0, 0, bgfx::BackbufferRatio::Equal);

    // Wire all KERNEL platform backends (mirrors PS2 iosInit boot sequence)
    runtime::iosInit(window, static_cast<uint32_t>(winW), static_cast<uint32_t>(winH));

#if AOM_DEBUG_TOOLS
    if (const char* d = std::getenv("AOM_TEXT_SAMPLES"); d && *d)
        aom::dbg::writeTextSamples(d);
#endif

    if (AOM_DBG_ON(DiagRodata)) {
        auto rd = [](std::uint32_t a) {
            std::uint32_t w[4];
            std::memcpy(w, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(a)), 16);
            // bit patterns, not %g: SDL's log formatter does not implement %g, and a float in a
            // varargs call printed as empty text -- which reads exactly like "the cell is zero".
            // 0x3F800000 is 1.0f, 0xBF800000 is -1.0f, 0x00000000 is 0.
            SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "AOM_DIAG_RODATA 0x%08X = %08X %08X %08X %08X", a, w[0], w[1],
                        w[2], w[3]);
        };
        rd(cell::kernel::IdentityQuaternion);  // IdentityQuaternion (0,0,0,1)
        rd(cell::kernel::XUnitVector);         // XUnitVector        (1,0,0,0)
        rd(cell::kernel::ZUnitVector);         // ZUnitVector        (0,0,1,0)
        rd(cell::kernel::All1Vector);          // All1Vector         (1,1,1,1)
        rd(cell::kernel::ZUnitVectorInv);      // ZUnitVectorInv     (0,0,-1,0)
    }

    // ===================================================================
    // MANAGER: initmanager() — subsystem initialization
    // ===================================================================

    runtime::initmanager();

    // ===================================================================
    // MANAGER: graphInit() — rendering backend initialization
    // ===================================================================

    runtime::graphInit();

    // ===================================================================
    // GAMECORE: gamecore() — create NICO script tasks
    // ===================================================================

    runtime::gamecoreInit();

    {
        auto& threading = kernel::platform::getKernelPlatform().threading;
        for (int i = 0; i < 5; i++) {
            threading.runSubThreadTask();  // the GP loop's 0x4001A140 block
        }
    }

    // Host debug tools: AOM_FREE_CAM arms the free-fly camera, AOM_SHOW_* open ImGui panels.
    aom::dbg::startupFromEnv();
    kernel::platform::modsSetObjectSource(&kernel::platform::modObjectGroups);
#if AOM_MOD_HOOKS
    kernel::platform::modhook::registerGeneratedBindings();
    kernel::platform::modColossusSetDispatch(&gamecore::mod_colossus::dispatch);
    kernel::platform::modArenaSetDispatch(&gamecore::mod_arena::dispatch);
    kernel::platform::modAmbientSetDispatch(&gamecore::mod_ambient::dispatch);
    kernel::platform::modWaterSetDispatch(&gamecore::mod_water::dispatch);
    kernel::platform::modPlayerSetDispatch(&gamecore::mod_player::dispatch);
    kernel::platform::modPhotoSetDispatch(&gamecore::mod_photo::dispatch);
    kernel::modgroupfit::start();
    kernel::modgroupunload::start();
    gamecore::mod_interface::start();
    gamecore::mod_colossus::workbenchStart();
#endif
    kernel::platform::modsBoot();
    if (skipBoot)  // no first screen in this run
        kernel::debug::markFirstScreenReached();
    kernel::debug::crashReportsRefresh(window);
    kernel::debug::freezeWatchStart();

    bool running = true;
    bool mouseCaptured = false;
    bool mouseWanted = false;  // a click in the window takes the mouse; Backspace or leaving the window frees it
    Uint32 captureAt = 0;      // a single click captures once the double-click window has passed
    uint64_t frameNo = 0;
    // Capture ~10 frames before exit so the async screenshot callback delivers.
    const uint64_t captureFrame = screenshotPath ? static_cast<uint64_t>(std::max(1, exitFrames - 10)) : 0;

    while (running) {
        kernel::debug::crashReportsFrame(window);
        aom::dbg::frameTimingMark(aom::dbg::FramePhase::Start);
        // SDL event processing (replaces PS2 pad/system interrupt handling)
        SDL_Event e;
        const auto nextEvent = [&e] {
            const kernel::debug::FreezePause pause;
            return SDL_PollEvent(&e) != 0;
        };
        while (nextEvent()) {
#if defined(__ANDROID__) && AOM_ANDROID_APK
            runtime::hostAndroidAppEvent(e);
#endif
            kernel::touchpad::onEvent(e);
            if (e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_CONTROLLERDEVICEREMOVED ||
                e.type == SDL_JOYDEVICEADDED)
                runtime::hostPadsSync();
            // Host debug tools first (free-cam TAB, ImGui); a consumed event skips game input.
            if (aom::dbg::debugPadEvent(e) || aom::dbg::debugKeyWarningGate(e) ||
                kernel::platform::modsHandleEvent(e) || kernel::net::onlineHandleEvent(e) || aom::dbg::handleEvent(e))
                continue;

            switch (e.type) {
            case SDL_QUIT:
                running = false;
                break;
            case SDL_KEYDOWN:
                if (e.key.keysym.sym == SDLK_F11 && !e.key.repeat && !headless && !hiddenWindow)
                    kernel::platform::HostWindowBackend::get().toggleFullscreen();
                if (e.key.keysym.sym == SDLK_BACKSPACE)
                    mouseWanted = false;
                break;
            // A touch is not a mouse: SDL's clicks made from a finger (SDL_TOUCH_MOUSEID) neither take the mouse
            // nor switch the window.
            case SDL_MOUSEBUTTONDOWN:
                if (e.button.which != SDL_TOUCH_MOUSEID && e.button.button == SDL_BUTTON_LEFT && e.button.clicks == 2 &&
                    !headless && !hiddenWindow && !mouseCaptured && !kernel::platform::hostMenuWantsMouse()) {
                    captureAt = 0;
                    kernel::platform::HostWindowBackend::get().toggleFullscreen();
                }
                break;
            case SDL_MOUSEBUTTONUP:
                if (e.button.which != SDL_TOUCH_MOUSEID && !mouseCaptured && e.button.clicks == 1 &&
                    !aom::dbg::debugOwnsMouse() && !kernel::platform::modsWindowOpen() &&
                    !kernel::net::onlineWindowOpen())
                    captureAt = SDL_GetTicks() + 350;
                break;
            case SDL_MOUSEWHEEL:
                if (mouseCaptured || kernel::bindings::capturing())
                    kernel::getPadSystem().noteWheel(e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y
                                                                                                 : e.wheel.y);
                else if (kernel::platform::hostMenuWantsMouse())
                    kernel::platform::hostMenuMouse().wheelQueue +=
                        e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
                break;
            case SDL_WINDOWEVENT:
                kernel::platform::HostWindowBackend::get().onWindowEvent(e.window);
                if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    runtime::resize(static_cast<uint32_t>(e.window.data1), static_cast<uint32_t>(e.window.data2));
                }
                if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                    mouseWanted = false;
                    captureAt = 0;
                }
                break;
            }
        }

        gamecore::aom_touchPadFrame(window, runtime::hostControllerPresent());
        kernel::net::onlineHoldMouse();
        kernel::platform::hostMenuMouseSample(window);

        // The game window holds the mouse (camera, buttons, wheel) once clicked, unless a debug tool wants it.
        {
            if (captureAt != 0 && static_cast<Sint32>(SDL_GetTicks() - captureAt) >= 0) {
                captureAt = 0;
                mouseWanted = true;
            }
#if AOM_DEBUG_TOOLS
            const bool freeCam = aom::freeCam().enabled;
#else
            const bool freeCam = false;
#endif
            const bool modsUi = kernel::platform::modsWindowOpen() || kernel::net::onlineWindowOpen();
            const bool want = mouseWanted && !headless && !hiddenWindow && !aom::dbg::debugOwnsMouse() && !modsUi &&
                              (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
            if (want != mouseCaptured && !freeCam)
                SDL_SetRelativeMouseMode(want ? SDL_TRUE : SDL_FALSE);
            mouseCaptured = want;
            kernel::getPadSystem().setMouseCaptured(want);
            kernel::platform::hostMenuCursor().allowed = !mouseCaptured && !headless && !freeCam &&
                                                         !aom::dbg::debugToolOwnsMouse() && !modsUi &&
                                                         !SDL_GetRelativeMouseMode();
        }

        kernel::platform::HostWindowBackend::get().tick();
        runtime::applyVsyncSetting();

        // frame_interpolation: a display frame runs the GP passes the VBlank clock says are due, none
        // (it replays the last tick) or several back to back, of which only the last presents; with the
        // setting off, always one.
        // The game freeze: a frozen display frame runs no GP pass; a single step runs one.
        aom::dbg::displayFrame();
        runtime::photoModeFrame();
        const int frozenPasses = runtime::freezeFrame();
        if (frozenPasses == 0) {
            kernel::platform::hostMenuMouse().unread = false;
            aom::dbg::frozenFrameShot();
            if (kernel::platform::photoCamera().on)
                runtime::presentPhotoFrame();
            else
                runtime::presentFrozen();
            aom::dbg::frameTimingEndFrame(static_cast<uint32_t>(frameNo));
            continue;
        }
        const std::int64_t passesDue = frozenPasses > 0 ? 1 : runtime::displayPacedFieldsDue();
        if (passesDue == 0) {
            runtime::presentAgain();
            aom::dbg::frameTimingEndFrame(static_cast<uint32_t>(frameNo));
            continue;
        }
        kernel::platform::hostMenuMouse().unread = false;
        // A first pass that draws nothing reads nothing either.
        if (passesDue <= 1 || !runtime::quietPassDropsDraws())
            runtime::restoreHeldTickPicture();
        for (std::int64_t pass = 0; pass < std::max<std::int64_t>(passesDue, 1) && (pass == 0 || running); ++pass) {
            runtime::setQuietPass(pass + 1 < passesDue);
            runtime::notePass(pass, passesDue);
            if (pass > 0)
                aom::dbg::frameTimingMark(aom::dbg::FramePhase::Start);
            // Advance the free-fly debug camera from WASD/mouse. No-op unless armed.
            aom::dbg::frameUpdate();
            aom::dbg::frameTimingMark(aom::dbg::FramePhase::Events);

            // iosPadRead — read controller (PS2: from VSync handler, before scheduler)
            runtime::padRead();
            aom::dbg::frameTimingMark(aom::dbg::FramePhase::Pad);

            // PC platform: bgfx/SDL/ImGui setup before scheduler tick.
            // On PS2: graphFrameInit is called from the 0x4010BCD0 task (pri 1) INSIDE
            // the scheduler — not from here. frameBegin does PC-only setup.
            runtime::frameBegin();
            kernel::platform::modsUiBeginFrame(window);
            kernel::net::onlineUiBeginFrame(window);
            aom::dbg::frameTimingMark(aom::dbg::FramePhase::Begin);

            runtime::gamecoreTick();
            kernel::platform::open_url::tick();
            // Mods: on_tick on this thread's fiber once the scheduler has run the tick, then the Mods window
            // inside the ImGui frame frameBegin opened (frameEnd closes it).
            {
                AOM_HOST_PROF(ModTick);
                kernel::platform::modsTick();
            }
#if AOM_MOD_HOOKS
            kernel::platform::modHooksFrame();
#endif
#if AOM_DEBUG_TOOLS
            aom::dbg::photoAlbumTestFrame();
#endif
            gamecore::aom_photoAlbumFrame();
            kernel::platform::perfOverlay::frame(window);
            kernel::net::onlineUiDraw();
            kernel::platform::modsUiDraw();
            aom::dbg::frameTimingMark(aom::dbg::FramePhase::Tick);

            // PC platform: cleanup after scheduler tick.
            // On PS2: graphFrameFinish is called from the 0x4010BD20 task (pri 11)
            // INSIDE the scheduler. frameEnd does PC-only cleanup.
            runtime::frameEnd();
            runtime::dlSwapBegin();
            aom::dbg::frameTimingMark(aom::dbg::FramePhase::End);

            // Headless capture: request before the swap so this frame's bgfx::frame()
            // (in dlSwap) queues it; the callback fires within the next frames.
            if (screenshotPath) {
                // --cutscene-snap captures when the held shot settles; otherwise at captureFrame.
                if (aom::dbg::screenshotDue(frameNo, captureFrame, running)) {
                    bgfx::FrameBufferHandle backbuffer = BGFX_INVALID_HANDLE;
                    bgfx::requestScreenShot(backbuffer, screenshotPath);
                }
            }
            aom::dbg::seriesShotTick(frameNo, running);

            // iosDlSwap — submit to GPU
            runtime::dlSwap();
            aom::dbg::frameTimingEndFrame(static_cast<uint32_t>(frameNo));
            aom::dbg::stateHashFrame(frameNo);

            ++frameNo;
            if (exitFrames && frameNo >= static_cast<uint64_t>(exitFrames))
                running = false;
            if (kernel::platform::modsRestartRequested() || kernel::platform::update::restartRequested())
                running = false;
        }
        runtime::setQuietPass(false);
        for (int r = 0, n = aom::dbg::tickReplayFrame(frameNo - 1) ? aom::dbg::tickReplays() : 0;
             r < n && kernel::platform::frameInterpolation(); ++r) {
            if (r + 1 == n && !kernel::platform::coop::view().full)  // full split: replayHalves takes it
                aom::dbg::takeDeferredShot();
            aom::dbg::armReplayDump(r + 1, r + 1 == n);
            runtime::presentAgain();
        }
    }

    // ===================================================================
    // Shutdown — reverse of init order
    // ===================================================================
    kernel::debug::freezePause(true);

#if defined(__ANDROID__) && AOM_DEBUG_TOOLS
    // The APK process ends in _exit, so the atexit write would never run.
    aom::dbg::frameTimingWrite();
#endif
#ifdef __ANDROID__
    kernel::platform::androidShellWriteProfile();
#endif
    kernel::net::onlineLeave();
    kernel::platform::update::shutdown();
    kernel::platform::modsShutdown();
    kernel::platform::HostWindowBackend::get().saveGeometry();
    kernel::photo_save::finish();
    runtime::shutdown();
    kernel::spu2::closeOutput();
    bgfx::shutdown();
    aom::shaderCacheClose();
    SDL_DestroyWindow(window);
    SDL_Quit();
#if defined(__ANDROID__) && AOM_ANDROID_APK
    kernel::platform::androidMarkCleanExit();
#endif
    const int rc = kernel::platform::update::restartRequested() ? kernel::platform::updateRestart(argv)
                   : kernel::platform::modsRestartRequested()   ? kernel::platform::modsRestart(argv)
                                                                : 0;
#ifndef __ANDROID__  // there the process ends in _exit anyway
    if (kernel::platform::detachedWorkers() > 0) {
        kernel::debug::noteRunEnded();
        std::fflush(nullptr);
        std::_Exit(rc);
    }
#endif
    return rc;
}
