#pragma once
// PCSX2 texture-replacement key of an NTO2 texture (no PS2 equivalent): the file name a PCSX2 pack
// gives the replacement of this texture. tools/hash_pcsx2_texture.py is the
// reference implementation and the test oracle (tests/test_texpack_key.cpp).
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "../../kernel/render/gs_psm.h"

#define XXH_INLINE_ALL
#include <xxhash.h>

#include "../asset/nto_loader.h"

namespace manager {
namespace texpack {

// TextureName without miplevel: the texel and CLUT hashes, TEX0 PSM/TW/TH (+TEXA) as `bits`, and the
// CLAMP region size (0 x 0: the whole 1<<TW x 1<<TH).
struct Key {
    uint64_t tex = 0, clut = 0;
    uint32_t bits = 0, rw = 0, rh = 0;
    bool operator==(const Key& o) const {
        return tex == o.tex && clut == o.clut && bits == o.bits && rw == o.rw && rh == o.rh;
    }
    bool operator!=(const Key& o) const { return !(*this == o); }
};
struct KeyHash {
    size_t operator()(const Key& k) const {
        uint64_t h = k.tex * 0x9E3779B97F4A7C15ull ^ k.clut;
        h = (h ^ (h >> 31)) * 0xBF58476D1CE4E5B9ull ^ (static_cast<uint64_t>(k.bits) << 32 | k.rw << 16 | k.rh);
        return static_cast<size_t>(h ^ (h >> 29));
    }
};

inline bool palettized(uint8_t psm) {
    return psm == ::kernel::gslm::PSMT8 || psm == ::kernel::gslm::PSMT4;
}

// The file-name stem PCSX2 writes for a key (GetDumpFilename, level 0), new region form.
inline std::string keyName(const Key& k) {
    char b[96];
    const bool pal = palettized(static_cast<uint8_t>(k.bits & 0x3F));
    if (k.rw || k.rh) {
        if (pal)
            std::snprintf(b, sizeof(b), "%llx-%llx-r%ux%u-%08x", static_cast<unsigned long long>(k.tex),
                          static_cast<unsigned long long>(k.clut), k.rw, k.rh, k.bits);
        else
            std::snprintf(b, sizeof(b), "%llx-r%ux%u-%08x", static_cast<unsigned long long>(k.tex), k.rw, k.rh, k.bits);
    } else if (pal) {
        std::snprintf(b, sizeof(b), "%llx-%llx-%08x", static_cast<unsigned long long>(k.tex),
                      static_cast<unsigned long long>(k.clut), k.bits);
    } else {
        std::snprintf(b, sizeof(b), "%llx-%08x", static_cast<unsigned long long>(k.tex), k.bits);
    }
    return b;
}

// ParseReplacementName (GSTextureReplacements.cpp:200-267): the six sscanf forms in PCSX2's order, each
// followed by '.', bit 14 (the old TCC) cleared. The old 64-bit region becomes its width and height.
inline bool parseName(const char* name, Key& k) {
    unsigned long long a = 0, b = 0, r = 0;
    unsigned w = 0, h = 0, bits = 0;
    char dot = 0;
    k = Key{};
    auto done = [&](uint64_t tex, uint64_t clut, uint32_t rw, uint32_t rh) {
        k.tex = tex;
        k.clut = clut;
        k.bits = bits & ~(1u << 14);
        k.rw = rw;
        k.rh = rh;
        return true;
    };
    auto oldW = [](unsigned long long rb) {
        return static_cast<uint32_t>(static_cast<int16_t>((rb >> 16) & 0xFFFF) - static_cast<int16_t>(rb & 0xFFFF));
    };
    auto oldH = [](unsigned long long rb) {
        return static_cast<uint32_t>(static_cast<int16_t>(rb >> 48) - static_cast<int16_t>((rb >> 32) & 0xFFFF));
    };
    if (std::sscanf(name, "%llx-%llx-r%ux%u-%08x%c", &a, &b, &w, &h, &bits, &dot) == 6 && dot == '.')
        return done(a, b, w, h);
    if (std::sscanf(name, "%llx-r%ux%u-%08x%c", &a, &w, &h, &bits, &dot) == 5 && dot == '.')
        return done(a, 0, w, h);
    if (std::sscanf(name, "%llx-%llx-r%llx-%08x%c", &a, &b, &r, &bits, &dot) == 5 && dot == '.')
        return done(a, b, oldW(r), oldH(r));
    if (std::sscanf(name, "%llx-r%llx-%08x%c", &a, &r, &bits, &dot) == 4 && dot == '.')
        return done(a, 0, oldW(r), oldH(r));
    if (std::sscanf(name, "%llx-%llx-%08x%c", &a, &b, &bits, &dot) == 4 && dot == '.')
        return done(a, b, 0, 0);
    if (std::sscanf(name, "%llx-%08x%c", &a, &bits, &dot) == 3 && dot == '.')
        return done(a, 0, 0, 0);
    return false;
}

// A file a pack replaces a texture with: a .png or .dds with a key for its name.
inline bool replacementFile(const std::string& name, Key& k) {
    const size_t dot = name.rfind('.');
    std::string ext = dot == std::string::npos ? std::string() : name.substr(dot);
    for (char& c : ext)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return (ext == ".png" || ext == ".dds") && parseName(name.c_str(), k);
}

// Level 0 of an NTO2 as loadNto reads it: the pixel bytes, PSM, TW/TH and the swizzle bit.
struct NtoBase {
    const uint8_t* pix = nullptr;
    size_t len = 0;
    uint8_t psm = 0;
    uint32_t tw = 0, th = 0;
    bool swizzled = false;
};
inline bool ntoBase(const uint8_t* file, size_t size, NtoBase& o) {
    size_t at = 0;
    for (; at + 4 <= size; ++at)
        if (std::memcmp(file + at, "NTO2", 4) == 0)
            break;
    if (at + 32 > size)
        return false;
    const uint8_t* hdr = file + at;
    const uint32_t pixStart = readU32(hdr + 0x14), pixEnd = readU32(hdr + 0x18), gs = readU32(hdr + 0x1C);
    o.psm = static_cast<uint8_t>(gs & 0xFF);
    o.tw = readU16(hdr + 0x1E) & 0xF;
    o.th = (gs >> 20) & 0xF;
    o.swizzled = ((gs >> 24) & 1) != 0;
    if (o.psm != 0x00 && !palettized(o.psm))
        return false;
    const size_t s = at + pixStart, e = std::min<size_t>(size, at + static_cast<size_t>(pixEnd));
    if (s > e)
        return false;
    const size_t bytes = (static_cast<size_t>(1) << o.tw) * (static_cast<size_t>(1) << o.th) *
                         (o.psm == ::kernel::gslm::PSMT4 ? 4 : (o.psm == ::kernel::gslm::PSMT8 ? 8 : 32)) / 8;
    o.pix = file + s;
    o.len = std::min(bytes, e - s);
    return true;
}

// TEX0Hash of level 0 alone (HashTextureLevel, GSTextureCache.cpp:9154-9214), from its row-major
// texels: CLUT indices (T4/T8) or raw CT32 words. A texture at least one GS block in size hashes its
// blocks as they sit in GS memory, rows of blocks in order; a smaller one hashes its texels row by row
// (paletted: one index byte each).
inline uint64_t texelHashIndices(uint8_t psm, uint32_t w, uint32_t h, const uint8_t* idx) {
    const size_t texels = static_cast<size_t>(w) * h;
    if (psm == 0x00) {
        if (w < 8 || h < 8)
            return XXH3_64bits(idx, texels * 4);
        std::vector<uint32_t> out(texels);
        for (uint32_t y = 0; y < h; ++y)
            for (uint32_t x = 0; x < w; ++x)
                std::memcpy(
                    &out[(static_cast<size_t>(y / 8) * (w / 8) + x / 8) * 64 + gs_swizzle::columnTable32[y & 7][x & 7]],
                    idx + (static_cast<size_t>(y) * w + x) * 4, 4);
        return XXH3_64bits(out.data(), texels * 4);
    }
    if (psm == ::kernel::gslm::PSMT8) {
        if (w < 16 || h < 16)
            return XXH3_64bits(idx, texels);
        std::vector<uint8_t> out(texels);
        for (uint32_t y = 0; y < h; ++y)
            for (uint32_t x = 0; x < w; ++x)
                out[(static_cast<size_t>(y / 16) * (w / 16) + x / 16) * 256 +
                    gs_swizzle::columnTable8[y & 15][x & 15]] = idx[static_cast<size_t>(y) * w + x];
        return XXH3_64bits(out.data(), texels);
    }
    if (w < 32 || h < 16)
        return XXH3_64bits(idx, texels);
    std::vector<uint8_t> out(texels / 2, 0);
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            const size_t nib =
                (static_cast<size_t>(y / 16) * (w / 32) + x / 32) * 512 + gs_swizzle::columnTable4[y & 15][x & 31];
            out[nib >> 1] |= static_cast<uint8_t>((idx[static_cast<size_t>(y) * w + x] & 0xF) << ((nib & 1) * 4));
        }
    return XXH3_64bits(out.data(), out.size());
}

inline uint64_t texelHash(const NtoBase& n) {
    const uint32_t w = 1u << n.tw, h = 1u << n.th;
    const size_t texels = static_cast<size_t>(w) * h;
    if (n.psm == 0x00) {
        std::vector<uint8_t> words(texels * 4, 0);
        std::memcpy(words.data(), n.pix, std::min(n.len, texels * 4));
        return texelHashIndices(n.psm, w, h, words.data());
    }
    std::vector<uint8_t> idx;
    ntoLevelIndices(n.psm, n.pix, n.len, w, h, n.swizzled, idx);
    return texelHashIndices(n.psm, w, h, idx.data());
}

// TEX0Hash of a CLAMP region x0..x0+rw, y0..y0+rh of level 0: the expanded path, texels row by row.
inline uint64_t texelHashRegion(const NtoBase& n, uint32_t x0, uint32_t y0, uint32_t rw, uint32_t rh) {
    const uint32_t w = 1u << n.tw, h = 1u << n.th;
    if (!palettized(n.psm) || x0 + rw > w || y0 + rh > h)
        return 0;
    std::vector<uint8_t> idx, out;
    ntoLevelIndices(n.psm, n.pix, n.len, w, h, n.swizzled, idx);
    out.reserve(static_cast<size_t>(rw) * rh);
    for (uint32_t y = y0; y < y0 + rh; ++y)
        out.insert(out.end(), idx.begin() + static_cast<size_t>(y) * w + x0,
                   idx.begin() + static_cast<size_t>(y) * w + x0 + rw);
    return XXH3_64bits(out.data(), out.size());
}

// CLUTHash (PaletteKeyHash, GSTextureCache.cpp:8873-8879): the 16 / 256 raw CT32 entries in index
// order. `stored` is the CLUT as an NTO2 stores it (CSM1); a T8's entries 8-15 and 16-23 of each 32
// trade places. Missing bytes read as zero.
inline uint64_t clutHash(uint8_t psm, const uint8_t* stored, size_t len) {
    if (psm == ::kernel::gslm::PSMT4) {
        uint8_t c[64] = {};
        std::memcpy(c, stored, std::min<size_t>(len, 64));
        return XXH3_64bits(c, 64);
    }
    if (psm != ::kernel::gslm::PSMT8)
        return 0;
    uint8_t raw[1024] = {}, c[1024];
    std::memcpy(raw, stored, std::min<size_t>(len, 1024));
    for (int i = 0; i < 256; ++i) {
        const int sub = i & 0x1F;
        const int s = (sub >= 8 && sub < 16) ? (i + 8) : ((sub >= 16 && sub < 24) ? (i - 8) : i);
        std::memcpy(c + i * 4, raw + s * 4, 4);
    }
    return XXH3_64bits(c, 1024);
}

inline uint32_t keyBits(const NtoBase& n) {
    return n.psm | n.tw << 6 | n.th << 10;
}

// The key of level 0 of the NTO2 at `file` drawn with `clut` (stored layout, the CLUT the draw uses).
inline bool ntoKey(const uint8_t* file, size_t size, const uint8_t* clut, size_t clutLen, Key& k) {
    NtoBase n;
    if (!ntoBase(file, size, n))
        return false;
    k = Key{};
    k.tex = texelHash(n);
    k.clut = palettized(n.psm) ? clutHash(n.psm, clut, clutLen) : 0;
    k.bits = keyBits(n);
    return true;
}

}  // namespace texpack
}  // namespace manager
