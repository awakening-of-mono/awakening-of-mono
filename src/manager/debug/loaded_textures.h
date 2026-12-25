#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <bgfx/bgfx.h>

namespace manager {

struct LoadedTextureInfo {
    std::string name;                                  // texture name (NTO stem / sprite name / asset name)
    bgfx::TextureHandle handle = BGFX_INVALID_HANDLE;  // live bgfx handle
    uint32_t w = 0, h = 0;                             // pixel dimensions
    const char* source = "";                           // "model" / "model-ram" / "sprite" / "vram" / "asset"
    bool isRenderTarget = false;                       // true => sample with originBottomLeft UV flip
};

// One shared registry (function-local static -> single definition across TUs). Never destroyed:
// static backends constructed before it unregister their textures at exit.
inline std::vector<LoadedTextureInfo>& loadedTextures() {
    static auto* v = new std::vector<LoadedTextureInfo>;
    return *v;
}

// Registrar used at each content createTexture2D site. Skips invalid handles and
// de-dups by handle index so a re-created/cached texture isn't listed twice.
inline void registerLoadedTexture(const std::string& name, bgfx::TextureHandle h, uint32_t w, uint32_t hgt,
                                  const char* source, bool isRenderTarget = false) {
    if (!bgfx::isValid(h))
        return;
    auto& v = loadedTextures();
    for (const auto& e : v)
        if (e.handle.idx == h.idx)
            return;  // already listed (same live handle)
    v.push_back(LoadedTextureInfo{name, h, w, hgt, source, isRenderTarget});
}

inline void unregisterLoadedTexture(bgfx::TextureHandle h) {
    if (!bgfx::isValid(h))
        return;
    auto& v = loadedTextures();
    for (size_t i = 0; i < v.size(); ++i)
        if (v[i].handle.idx == h.idx) {
            v.erase(v.begin() + i);
            return;
        }
}

}  // namespace manager
