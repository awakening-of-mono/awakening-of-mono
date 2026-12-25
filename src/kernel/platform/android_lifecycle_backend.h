#pragma once
// Android app lifecycle. With SDL_HINT_ANDROID_BLOCK_ON_PAUSE
// SDL blocks inside its event pump while the app is in the background, after the game has read
// SDL_APP_DIDENTERBACKGROUND: every fiber is parked at a frame boundary and the game simply stops. SDL pauses and
// resumes the audio device itself. The window's surface is destroyed meanwhile and SDL fetches a new ANativeWindow on
// the way back, which the renderer must be given (bgfx::setPlatformData, then a bgfx::reset).
#include <type_traits>
#if defined(__ANDROID__) && AOM_ANDROID_APK
#include <SDL.h>
#include <SDL_syswm.h>
#include <bgfx/bgfx.h>
#include <bgfx/platform.h>
#include "host_fiber_backend.h"
#endif

namespace kernel {
namespace platform {

// SDL work that can reach Java: the event pump (SDL's controller poll), opening or closing a controller (SDL's HIDAPI
// writes through Java). From a game fiber CheckJNI rejects a JNI frame outside the thread's stack range,
// so on Android it runs on the game thread's own stack. Elsewhere,
// and on the thread itself, it runs where it is.
template <class F> inline void androidOnThreadStack(F&& fn) {
#if defined(__ANDROID__) && AOM_ANDROID_APK
    hostFiberRunOnThreadStack([](void* p) { (*static_cast<std::remove_reference_t<F>*>(p))(); }, &fn);
#else
    fn();
#endif
}

}  // namespace platform
}  // namespace kernel

#if defined(__ANDROID__) && AOM_ANDROID_APK
namespace kernel {
namespace platform {

// Before SDL_Init. The back button arrives as SDL_SCANCODE_AC_BACK instead of closing the app (pad.h: Start).
inline void androidLifecycleHints() {
    SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "1");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    // Without it SDL allows every orientation for a resizable window, over the manifest's sensorLandscape.
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
}

// The last back press (SDL_GetTicks, 0 before the first).
inline Uint32& androidBackPressTicks() {
    static Uint32 t = 0;
    return t;
}

inline void androidNoteBackPress(const SDL_Event& e) {
    if (e.type == SDL_KEYDOWN && e.key.keysym.scancode == SDL_SCANCODE_AC_BACK && !e.key.repeat)
        androidBackPressTicks() = SDL_GetTicks() | 1u;
}

// The back button is down, or was pressed in the last 100 ms: gesture navigation sends its key down and up together,
// between two pad reads, so the keyboard state alone would miss the press.
inline bool androidBackHeld(const Uint8* ks) {
    if (ks[SDL_SCANCODE_AC_BACK])
        return true;
    const Uint32 t = androidBackPressTicks();
    return t != 0 && SDL_GetTicks() - t < 100u;
}

inline int& androidBackgroundCount() {
    static int n = 0;
    return n;
}

// The window's current ANativeWindow to bgfx, as getPlatformData (main.cpp) gives it at init. The next bgfx::reset
// recreates the swapchain (Vulkan) or the EGL surface (OpenGL ES) on it.
inline bool androidRenewSurface(SDL_Window* window) {
    SDL_SysWMinfo wmi;
    SDL_VERSION(&wmi.version);
    if (window == nullptr || !SDL_GetWindowWMInfo(window, &wmi) || wmi.info.android.window == nullptr) {
        SDL_Log("[android-life] no window to resume on: %s", SDL_GetError());
        return false;
    }
    bgfx::PlatformData pd{};
    pd.nwh = wmi.info.android.window;
    bgfx::setPlatformData(pd);
    return true;
}

}  // namespace platform
}  // namespace kernel
#endif
