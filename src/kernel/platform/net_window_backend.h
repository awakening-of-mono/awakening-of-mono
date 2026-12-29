#pragma once
// The Online co-op window (setting online = 1): hosts or joins a game with invite codes. It opens at the start, closes
// once the players are connected, and opens again when the connection ends. Ctrl+O opens and closes it.
#include <SDL.h>

namespace kernel {
namespace net {

bool onlineHandleEvent(const SDL_Event& e);
// After the window's events, before hostMenuMouseSample: a pointer on the window reaches no menu behind it.
void onlineHoldMouse();
// After modsUiBeginFrame, and before modsUiDraw (which closes the ImGui frame when the Mods window opened it).
void onlineUiBeginFrame(SDL_Window* window);
void onlineUiDraw();
bool onlineWindowOpen();

}  // namespace net
}  // namespace kernel
