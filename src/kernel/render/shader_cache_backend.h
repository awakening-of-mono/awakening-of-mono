#pragma once
#include <cstdint>

// bgfx's program binaries (OpenGL / OpenGL ES) and pipeline caches (Vulkan) on disk, so a shader is compiled once per
// driver instead of once per run. One file per renderer beside the settings
// file; none in headless and hidden-window runs, or with AOM_SHADER_CACHE=0.

namespace aom {

// After bgfx::init (or at bgfx's first callback, which can come inside it): reads the renderer's file; its GPU must
// match bgfx's caps, every entry its checksum.
void shaderCacheOpen();
// After bgfx::shutdown: writes what changed and stops the writer thread.
void shaderCacheClose();

// bgfx::CallbackI's cacheReadSize / cacheRead / cacheWrite (render thread).
uint32_t shaderCacheReadSize(uint64_t id);
bool shaderCacheRead(uint64_t id, void* data, uint32_t size);
void shaderCacheWrite(uint64_t id, const void* data, uint32_t size);

}  // namespace aom
