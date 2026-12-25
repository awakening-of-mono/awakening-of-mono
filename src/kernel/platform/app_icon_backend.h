#pragma once
// The window icon off Windows, where ELF has no resource section (Windows takes it from app_icon_backend.rc):
// the .ico's 256 px PNG (tools/data/app_icon/awakening_of_mono.png), embedded by CMake at configure.

#ifndef _WIN32
#include <SDL.h>
#include <bimg/decode.h>
#include <bx/allocator.h>
#include <bx/error.h>

#include <cstdint>

#include "aom_app_icon_png.h"

namespace kernel::platform {

inline void setAppWindowIcon(SDL_Window* window) {
    static bx::DefaultAllocator s_alloc;
    bx::Error err;
    bimg::ImageContainer* const ic = bimg::imageParse(
        &s_alloc, kAomAppIconPng, static_cast<uint32_t>(sizeof kAomAppIconPng), bimg::TextureFormat::RGBA8, &err);
    if (ic == nullptr)
        return;
    bimg::ImageMip mip;
    const int w = static_cast<int>(ic->m_width), h = static_cast<int>(ic->m_height);
    if (w != 0 && h != 0 && bimg::imageGetRawData(*ic, 0, 0, ic->m_data, ic->m_size, mip) &&
        mip.m_size >= static_cast<uint32_t>(w * h * 4)) {
        SDL_Surface* const s = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<uint8_t*>(mip.m_data), w, h, 32, w * 4,
                                                                  SDL_PIXELFORMAT_RGBA32);
        if (s != nullptr) {
            SDL_SetWindowIcon(window, s);
            SDL_FreeSurface(s);
        }
    }
    bimg::imageFree(ic);
}

}  // namespace kernel::platform
#endif
