#pragma once

#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>
#include "xff.h"
#include "gs_swizzle_backend.h"

namespace manager {

struct NtoTexture {
    uint32_t width = 0;
    uint32_t height = 0;
    uint8_t psm = 0;            // PS2 GS pixel-storage mode (0x13=PSMT8, 0x14=PSMT4, ...)
    std::vector<uint8_t> rgba;  // width * height * 4 bytes
    // texTransResolve's TEX1 (0x40078348..0x400783A4): MXL = levels - 1, MMAG = +0x74,
    // MMIN = +0x78, K = +0x90 (1/16 LOD units), L = +0x94; levels = (+0x1C >> 12) & 0xF.
    uint32_t levels = 1, mmag = 1, mmin = 1, l = 0;
    int32_t k = 0;
    std::vector<uint8_t> mips;  // levels 1.. back to back, RGBA8
    std::vector<uint8_t> clut;  // the CLUT bytes the decode used, as stored (CSM1 order)
    // The GS alpha of every texel of rgba then mips, kept only when one is above 0x80 (above 1.0),
    // which rgba's min(2 A, 255) cannot hold.
    std::vector<uint8_t> alphaHi;
    uint64_t tex1() const {
        return (static_cast<uint64_t>(levels - 1) & 7) << 2 | (static_cast<uint64_t>(mmag) & 1) << 5 |
               (static_cast<uint64_t>(mmin) & 7) << 6 | (static_cast<uint64_t>(l) & 3) << 19 |
               (static_cast<uint64_t>(static_cast<uint32_t>(k)) & 0xFFF) << 32;
    }
    // texTransResolve's TEST (0x40078460..0x400784EC): ATE, ATST = +0x80, AREF = +0x84,
    // AFAIL = +0x88, ZTE, ZTST GEQUAL. The texture's bind packet sets it on every bind.
    uint32_t atst = 1, aref = 0, afail = 0;
    uint64_t test() const {
        return 1ull | (static_cast<uint64_t>(atst) & 7) << 1 | (static_cast<uint64_t>(aref) & 0xFF) << 4 |
               (static_cast<uint64_t>(afail) & 3) << 12 | 0x10000ull | 0x40000ull;
    }
};

// The CLUT indices of each level of a palettized NTO2 and the source bytes they were read from. A level
// whose source bytes, size, swizzle and PSM are unchanged reuses its indices.
struct NtoIndexCache {
    struct Level {
        uint32_t w = 0, h = 0;
        bool swizzled = false;
        uint8_t psm = 0;
        std::vector<uint8_t> src, idx;
        const uint8_t* at = nullptr;  // where src was read
    };
    std::vector<Level> levels;
    // The file up to and with the NTO2 magic, and the header's +0x14..+0x1F (pixel range, size, PSM, levels): the
    // rest of the header (the GS packets the game writes) does not change a decode's texels.
    std::vector<uint8_t> head;
    uint8_t fields[12] = {};
    static constexpr size_t kHeadMax = 64u << 10;
};

// True when `file` still holds the header fields and every level's source bytes `c` was last filled from, so a
// decode of it with a given CLUT would read the same bytes.
inline bool ntoIndicesCurrent(const NtoIndexCache& c, const uint8_t* file) {
    if (c.levels.empty() || c.head.size() < 4 || std::memcmp(file, c.head.data(), c.head.size()) != 0 ||
        std::memcmp(file + c.head.size() - 4 + 0x14, c.fields, sizeof c.fields) != 0)
        return false;
    for (const NtoIndexCache::Level& l : c.levels)
        if (!l.at || (!l.src.empty() && std::memcmp(l.at, l.src.data(), l.src.size()) != 0))
            return false;
    return true;
}

// The CLUT index of each texel of one PSMT4 (0x14) / PSMT8 (0x13) level, row-major.
inline void ntoLevelIndices(uint8_t psm, const uint8_t* src, size_t len, uint32_t w, uint32_t h, bool swizzled,
                            std::vector<uint8_t>& indices) {
    const size_t n = static_cast<size_t>(w) * h;
    if (swizzled && psm == 0x14) {
        gs_swizzle::deswizzleT4Level(src, len, w, h, indices);
    } else if (swizzled) {
        gs_swizzle::deswizzleT8Level(src, len, w, h, indices);
    } else {
        indices.assign(n, 0);
        for (size_t pi = 0; pi < n; pi++) {
            if (psm == 0x13) {
                if (pi < len)
                    indices[pi] = src[pi];
            } else if (pi / 2 < len) {
                indices[pi] = (pi % 2 == 0) ? (src[pi / 2] & 0x0F) : ((src[pi / 2] >> 4) & 0x0F);
            }
        }
    }
}

// The CLUT bytes loadNto reads from a file whose pixels end at `absPixEnd`: from there to the null before the
// file's ".nto" name (the last one in the file), or to the name itself when that leaves less than one CLUT.
inline size_t ntoClutLength(const uint8_t* fileData, size_t fileSize, size_t absPixEnd, uint8_t psm) {
    const uint8_t* remaining = fileData + absPixEnd;
    size_t remLen = (absPixEnd < fileSize) ? fileSize - absPixEnd : 0;

    // Find ".nto" filename string near end
    int ntoStrPos = -1;
    for (int i = (int)remLen - 4; i >= 0; i--) {
        if (remaining[i] == '.' && remaining[i + 1] == 'n' && remaining[i + 2] == 't' && remaining[i + 3] == 'o') {
            ntoStrPos = i;
            break;
        }
    }

    size_t clutEnd = remLen;
    if (ntoStrPos >= 0) {
        // Find null byte before filename
        clutEnd = (size_t)ntoStrPos;
        for (int j = ntoStrPos - 1; j >= 0; j--) {
            if (remaining[j] == 0) {
                clutEnd = (size_t)j;
                break;
            }
        }
        size_t expected = (psm == 0x14) ? 64 : (psm == 0x13 ? 1024 : 0);
        if (clutEnd < expected)
            clutEnd = (size_t)ntoStrPos;
    }
    return clutEnd;
}

// `clutOverride`: the CLUT texTransResolve uploads instead of the file's (rec+0x0C, see
// nto_live_backend.h), in the same stored layout.
inline bool loadNto(const uint8_t* fileData, size_t fileSize, NtoTexture& tex, const uint8_t* clutOverride = nullptr,
                    NtoIndexCache* idxCache = nullptr) {
    // Find NTO2 magic (may be inside XFF container)
    size_t nto2Pos = 0;
    bool found = false;
    for (size_t i = 0; i + 4 <= fileSize; i++) {
        if (fileData[i] == 'N' && fileData[i + 1] == 'T' && fileData[i + 2] == 'O' && fileData[i + 3] == '2') {
            nto2Pos = i;
            found = true;
            break;
        }
    }
    if (!found)
        return false;

    const uint8_t* hdr = fileData + nto2Pos;
    if (nto2Pos + 32 > fileSize)
        return false;

    uint32_t clutOffset = readU32(hdr + 0x14);
    uint32_t pixelOffset = readU32(hdr + 0x18);
    uint32_t gsField = readU32(hdr + 0x1C);
    uint16_t field1e = readU16(hdr + 0x1E);

    uint32_t tw = field1e & 0xF;
    uint32_t th = (gsField >> 20) & 0xF;
    tex.width = 1u << tw;
    tex.height = 1u << th;
    uint8_t psm = gsField & 0xFF;
    tex.psm = psm;
    tex.levels = std::max(1u, (gsField >> 12) & 0xF);
    if (nto2Pos + 0x98 <= fileSize) {
        tex.mmag = readU32(hdr + 0x74);
        tex.mmin = readU32(hdr + 0x78);
        tex.k = static_cast<int32_t>(readU32(hdr + 0x90));
        tex.l = readU32(hdr + 0x94);
        tex.atst = readU32(hdr + 0x80);
        tex.aref = readU32(hdr + 0x84);
        tex.afail = readU32(hdr + 0x88);
    }
    // Per-mip-level swizzle bitmask (header +0x1f). Bit 0 = base level.
    uint8_t levelFlags = static_cast<uint8_t>((gsField >> 24) & 0xFF);
    bool baseSwizzled = (levelFlags & 1) != 0;

    // Pixel data range
    size_t pixStart = nto2Pos + clutOffset;
    size_t pixEnd = nto2Pos + pixelOffset;
    if (pixEnd > fileSize)
        pixEnd = fileSize;
    const uint8_t* pixData = fileData + pixStart;
    size_t pixLen = pixEnd - pixStart;
    if (idxCache) {
        if (nto2Pos + 4 <= NtoIndexCache::kHeadMax) {
            idxCache->head.assign(fileData, fileData + nto2Pos + 4);
            std::memcpy(idxCache->fields, hdr + 0x14, sizeof idxCache->fields);
        } else {
            idxCache->head.clear();
        }
    }

    // Find CLUT at end of file (after pixel data, before filename string)
    size_t absPixEnd = nto2Pos + pixelOffset;
    const uint8_t* remaining = fileData + absPixEnd;
    const size_t clutEnd = ntoClutLength(fileData, fileSize, absPixEnd, psm);

    const uint8_t* clutData = remaining;
    size_t clutLen = clutEnd;
    const size_t clutFull = (psm == 0x14) ? 64 : (psm == 0x13 ? 1024 : 0);
    if (clutOverride && clutFull) {
        clutData = clutOverride;
        clutLen = clutFull;
    }
    tex.clut.assign(clutData, clutData + std::min(clutLen, clutFull));

    // Decode CLUT colors (RGBA, PS2 alpha 0-128 scaled to 0-255); `raw` keeps each GS alpha.
    auto decodeCLUT = [](const uint8_t* data, size_t len, int numColors, std::vector<uint32_t>& raw) {
        std::vector<uint32_t> colors(numColors, 0xFF000000u);
        raw.assign(numColors, 0x80u);
        for (int i = 0; i < numColors && (i * 4 + 3) < (int)len; i++) {
            uint8_t r = data[i * 4 + 0];
            uint8_t g = data[i * 4 + 1];
            uint8_t b = data[i * 4 + 2];
            uint8_t a = data[i * 4 + 3];
            raw[i] = a;
            a = static_cast<uint8_t>(std::min(255, a * 2));
            colors[i] = (r) | (g << 8) | (b << 16) | (a << 24);
        }
        return colors;
    };

    // PSMT8 CLUT unswizzle (CSM1 mode)
    auto unswizzlePSMT8 = [](std::vector<uint32_t>& colors) {
        if (colors.size() < 256)
            return;
        std::vector<uint32_t> tmp(256);
        for (int i = 0; i < 256; i++) {
            int block = i & ~0x1F;
            int sub = i & 0x1F;
            int newSub;
            if (sub >= 8 && sub < 16)
                newSub = (sub - 8) | 0x10;
            else if (sub >= 16 && sub < 24)
                newSub = (sub - 16) | 0x08;
            else
                newSub = sub;
            tmp[block | newSub] = colors[i];
        }
        colors = std::move(tmp);
    };

    // Each level is stored after the one before it at its own byte size, W and H halving
    // (texTransResolve's level loop, 0x4007A458..0x4007A89C); level n is swizzled when
    // (header +0x1F >> n) & 1.
    const uint32_t bpp = psm == 0x14 ? 4u : (psm == 0x13 ? 8u : (psm == 0x00 ? 32u : 0u));
    if (bpp == 0)
        return false;  // unsupported format
    std::vector<uint32_t> colors, rawAlpha;
    if (psm == 0x14)
        colors = decodeCLUT(clutData, clutLen, 16, rawAlpha);
    if (psm == 0x13) {
        colors = decodeCLUT(clutData, clutLen, 256, rawAlpha);
        unswizzlePSMT8(colors);
        unswizzlePSMT8(rawAlpha);
    }
    std::vector<uint8_t> alphaRaw;
    bool alphaOver = false;

    auto levelIndices = [&](const uint8_t* src, size_t len, uint32_t w, uint32_t h, bool swizzled,
                            std::vector<uint8_t>& indices) { ntoLevelIndices(psm, src, len, w, h, swizzled, indices); };

    auto decodeLevel = [&](uint32_t lv, const uint8_t* src, size_t len, uint32_t w, uint32_t h, bool swizzled,
                           uint8_t* out, uint8_t* raw) {
        const size_t n = static_cast<size_t>(w) * h;
        if (psm == 0x00) {
            // Always a full-dims linear raster: texTransResolve's 32bpp branch keeps true W,H even
            // when the per-level swizzle bit is set. PS2 alpha 0-128 scaled to 0-255.
            for (size_t pi = 0; pi < n; pi++) {
                const size_t in = pi * 4;
                if (in + 3 < len) {
                    out[in + 0] = src[in + 0];
                    out[in + 1] = src[in + 1];
                    out[in + 2] = src[in + 2];
                    out[in + 3] = static_cast<uint8_t>(std::min(255, src[in + 3] * 2));
                    raw[pi] = src[in + 3];
                    alphaOver = alphaOver || src[in + 3] > 0x80;
                } else {
                    out[in + 0] = out[in + 1] = out[in + 2] = 0;
                    out[in + 3] = 255;
                    raw[pi] = 0x80;
                }
            }
            return;
        }
        std::vector<uint8_t> own;
        const std::vector<uint8_t>* idx = &own;
        if (idxCache) {
            if (idxCache->levels.size() <= lv)
                idxCache->levels.resize(lv + 1);
            NtoIndexCache::Level& c = idxCache->levels[lv];
            if (!(c.w == w && c.h == h && c.swizzled == swizzled && c.psm == psm && c.src.size() == len &&
                  (len == 0 || std::memcmp(c.src.data(), src, len) == 0))) {
                levelIndices(src, len, w, h, swizzled, c.idx);
                c.w = w;
                c.h = h;
                c.swizzled = swizzled;
                c.psm = psm;
                c.src.assign(src, src + len);
            }
            c.at = src;
            idx = &c.idx;
        } else {
            levelIndices(src, len, w, h, swizzled, own);
        }
        const std::vector<uint8_t>& indices = *idx;
        for (size_t pi = 0; pi < n; pi++) {
            const size_t ci = std::min<size_t>(indices[pi], colors.size() - 1);
            const uint32_t color = colors[ci];
            out[pi * 4 + 0] = color & 0xFF;
            out[pi * 4 + 1] = (color >> 8) & 0xFF;
            out[pi * 4 + 2] = (color >> 16) & 0xFF;
            out[pi * 4 + 3] = (color >> 24) & 0xFF;
            raw[pi] = static_cast<uint8_t>(rawAlpha[ci]);
            alphaOver = alphaOver || rawAlpha[ci] > 0x80;
        }
    };

    size_t offset = 0;
    for (uint32_t lv = 0; lv < tex.levels; lv++) {
        const uint32_t w = std::max(1u, tex.width >> lv), h = std::max(1u, tex.height >> lv);
        const size_t bytes = static_cast<size_t>(w) * h * bpp / 8;
        if (lv > 0 && offset + bytes > pixLen) {
            tex.levels = lv;
            break;
        }
        std::vector<uint8_t>& dst = lv == 0 ? tex.rgba : tex.mips;
        const size_t at = dst.size();
        dst.resize(at + static_cast<size_t>(w) * h * 4);
        const size_t rawAt = alphaRaw.size();
        alphaRaw.resize(rawAt + static_cast<size_t>(w) * h);
        const size_t avail = offset < pixLen ? std::min(bytes, pixLen - offset) : 0;
        decodeLevel(lv, pixData + offset, avail, w, h, ((levelFlags >> lv) & 1) != 0, dst.data() + at,
                    alphaRaw.data() + rawAt);
        offset += bytes;
    }
    if (idxCache && idxCache->levels.size() > tex.levels)
        idxCache->levels.resize(tex.levels);
    tex.alphaHi.clear();
    if (alphaOver)
        tex.alphaHi = std::move(alphaRaw);
    return true;
}

}  // namespace manager
