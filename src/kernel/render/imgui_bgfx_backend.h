#pragma once
// ImGui + bgfx integration. Compiled into every build (mod tools need it); the F1 debug panels that drive it today
// stay under AOM_DEBUG_TOOLS in src/debug/ui/.

#include <bgfx/bgfx.h>
#include <SDL.h>

struct ImFont;

namespace manager {

void imguiBgfxCreate(float fontSize = 18.0f);
void imguiBgfxDestroy();
// A program of its shaders, made on first use, ImGui running or not (texel times vertex colour; position, texture coordinate and colour as ImDrawVert), for host pictures.
bgfx::ProgramHandle imguiBgfxProgram();
void imguiBgfxBeginFrame(SDL_Window* window, bgfx::ViewId viewId = 255);
void imguiBgfxEndFrame();
// The last frame's windows again, for a display frame with no GP pass (frame_interpolation).
void imguiBgfxSubmitAgain();
// A GP pass that is not its display frame's last renders its windows but submits nothing (frame_interpolation).
void imguiBgfxSetQuiet(bool quiet);
bool imguiBgfxProcessEvent(const SDL_Event& event);
// Window pixels per ImGui unit: the desktop's display scaling (windowDisplayScale), so the tools' windows and the
// overlay keep their size on a scaled display. ImGui's own coordinates, the mouse's included, are in units.
float imguiBgfxPixelsPerUnit();
// A press at this window position (in pixels) is ImGui's: a window is there, or an open popup closes on it.
bool imguiBgfxWindowAt(float x, float y);
// The performance overlay's font (kernel/platform/perf_overlay_backend.h); nullptr: use the default font.
ImFont* imguiBgfxOverlayFont();
// The display's pixels per dp (1/160 inch) on Android, 1 elsewhere.
float imguiBgfxDisplayDensity();
// The default font scaled to 13 * scale px, for a scale above 1 and up to the density; nullptr: use the default font.
ImFont* imguiBgfxDebugFont(float scale);

}  // namespace manager
