#pragma once

#include <bgfx/bgfx.h>
#include <SDL.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

#include "../asset/nto_loader.h"
#include "../asset/nto_live_backend.h"
#include "../asset/nto_half_backend.h"
#include "../debug/loaded_textures.h"  // manager::registerLoadedTexture (texture inspector)
#include "../tex/texture_enhance_backend.h"
#include "../tex/nto_header_struct.h"
#include "../../kernel/isys/isys_module_obj_struct.h"
#include "../../kernel/isys/elf_info_header_struct.h"
#include "sprite_part_tex_backend.h"  // manager::spritePartTexHash
#include "text_menu_backend.h"        // textmenu::namedByTextPack

namespace manager {

// A sprite part's +0 word is its resident texture object, placed by the game's own category load;
// texObj+0x20 is the NTO2 header and texObj+0x1C the xff whose +0x14 is the blob size.
inline bgfx::TextureHandle spriteResolveResidentTexture(uint32_t texObj) {
    struct Entry {
        uint8_t sig[64];
        bgfx::TextureHandle handle;
        uint32_t size = 0, w = 0, h = 0;
        std::vector<uint8_t> clut;
        bgfx::TextureHandle shown;  // handle, or its texture-pack replacement or upscale
        uint32_t packGen = 0;       // texenh::generation() it was made under
        texenh::Pending wait;       // an upscale still being made
        bool textArt = false;       // textmenu::namedByTextPack: not upscaled
    };
    constexpr uint32_t kFlags = BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT;
    // `ch` for the texture as it is now; while its upscale is made, the original is drawn.
    auto show = [](Entry& c, const texenh::Choice& ch) {
        if (ch.wait)
            return;
        c.wait = texenh::Pending{};
        if (ch.valid()) {
            if (c.shown.idx != c.handle.idx)
                texenh::release(c.shown);
            c.shown = ch.h;
        }
    };
    // A replacement for the CLUT the texture is drawn with now; the old one is let go.
    auto repick = [&show](Entry& c, const uint8_t* p, uint32_t size, const NtoTexture& t) {
        const texenh::UpSrc up{
            t.rgba.data(), t.rgba.size(), t.width, t.height, texture_upscale::Edge::Clamp, texture_upscale::Edge::Clamp,
            false,         true};
        const bool upscale = t.alphaHi.empty() && !c.textArt;
        c.wait = texenh::prepare(p, size, t.clut.data(), t.clut.size(), t.rgba.data(), kFlags, "sprite",
                                 upscale ? &up : nullptr);
        if (c.shown.idx != c.handle.idx)
            texenh::release(c.shown);
        c.shown = c.handle;
        show(c, texenh::choose(c.wait, kFlags));
    };
    auto drop = [](Entry& old) {
        if (old.shown.idx != old.handle.idx)
            texenh::release(old.shown);
        if (bgfx::isValid(old.handle)) {
            unregisterLoadedTexture(old.handle);
            ntohalf::forget(old.handle);
            bgfx::destroy(old.handle);
        }
    };
    static std::unordered_map<uint32_t, Entry> s_byHeader;
    if (texObj < 0x100000u)
        return BGFX_INVALID_HANDLE;
    const uint32_t nto = ::kernel::ps2mem::ps2ptr<const ::manager::TexObject>(texObj)->ntoHeader;
    const uint32_t xff = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysModuleObj>(texObj)->elfInfo;
    if (nto < 0x100000u || xff < 0x100000u)
        return BGFX_INVALID_HANDLE;
    const uint8_t* const p = ::kernel::ps2mem::ps2ptr<uint8_t>(nto);
    if (p[0] != 'N' || p[1] != 'T' || p[2] != 'O' || p[3] != '2')
        return BGFX_INVALID_HANDLE;
    const uint32_t size = ::kernel::ps2mem::ps2ptr<const ::kernel::ElfInfoHeader>(xff)->moduleSize;
    auto it = s_byHeader.find(nto);
    if (it != s_byHeader.end() && it->second.packGen != texenh::generation()) {
        drop(it->second);
        s_byHeader.erase(it);
        it = s_byHeader.end();
    }
    if (it != s_byHeader.end() && std::memcmp(it->second.sig, p, 64) == 0) {
        Entry& c = it->second;
        // A palettized texture follows the CLUT the game animates (texTransResolve uploads rec+0x0C).
        const uint8_t* live = c.clut.empty() ? nullptr : ::manager::ntolive::clut(nto, c.clut.size());
        if (live && std::memcmp(live, c.clut.data(), c.clut.size()) != 0) {
            NtoTexture re;
            if (loadNto(p, c.size, re, live) && re.width == c.w && re.height == c.h) {
                c.clut = re.clut;
                const bgfx::TextureHandle before = c.handle;
                c.handle = ntohalf::uploadBase(re, c.handle, BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT);
                if (c.shown.idx == before.idx)
                    c.shown = c.handle;
                if (texenh::active())
                    repick(c, p, c.size, re);
            }
        }
        if (c.wait.upKeyed)
            show(c, texenh::choose(c.wait, kFlags));
        return c.shown;
    }
    Entry e{};
    std::memcpy(e.sig, p, 64);
    e.handle = BGFX_INVALID_HANDLE;
    e.shown = BGFX_INVALID_HANDLE;
    e.packGen = texenh::generation();
    e.textArt = texenh::active() && textmenu::namedByTextPack(texObj);
    NtoTexture tex;
    if (loadNto(p, size, tex) && tex.width > 0 && tex.height > 0 && !tex.rgba.empty()) {
        const bool palettized = ::manager::ntolive::clutBytes(tex.psm) != 0;
        e.handle = ntohalf::uploadBase(tex, BGFX_INVALID_HANDLE, BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT);
        if (palettized && bgfx::isValid(e.handle)) {
            e.size = size;
            e.w = tex.width;
            e.h = tex.height;
            e.clut = tex.clut;
        }
        char name[32];
        std::snprintf(name, sizeof(name), "resident_%08x", nto);
        registerLoadedTexture(name, e.handle, tex.width, tex.height, "sprite");
        e.shown = e.handle;
        if (texenh::active() && bgfx::isValid(e.handle))
            repick(e, p, size, tex);
    }
    SDL_Log("[sprite-tex] resident texObj=0x%08x nto=0x%08x %ux%u handle=%s", texObj, nto, tex.width, tex.height,
            bgfx::isValid(e.handle) ? "ok" : "INVALID");
    if (it != s_byHeader.end())
        drop(it->second);
    s_byHeader[nto] = e;
    return e.shown;
}

inline bgfx::TextureHandle spriteResolvePartTexture(uint32_t partAddr) {
    return spriteResolveResidentTexture(*::kernel::ps2mem::ps2ptr<uint32_t>(partAddr));
}

}  // namespace manager
