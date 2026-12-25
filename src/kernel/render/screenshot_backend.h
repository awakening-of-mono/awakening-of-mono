#pragma once
#include <bgfx/bgfx.h>

namespace aom {

// Singleton bgfx callback (writes requestScreenShot output as PNG). Pass to
// bgfx::Init::callback before bgfx::init().
bgfx::CallbackI* bgfxCallback();

}  // namespace aom
