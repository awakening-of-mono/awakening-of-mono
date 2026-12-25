#pragma once

#include <cstdint>
#include <cstring>

namespace manager {

// Exact port of drawTextCharacterSprite (RETAIL MANAGER 0x40215020)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40214168 -- glyph TBP base is getDispBufferAddressTBP() (preview W*H >> 6)
// UPGRADED: mods -- drawTextCharacterSprite is hookable
// Emits one textured SPRITE for a glyph: GIFtag, TEX0, then ST/XYZ2 pairs, and advances spr+0x00.
inline int32_t drawTextCharacterSprite(uint8_t** packetCtx, uint8_t* spriteData, int32_t (*getCharCode)(int32_t),
                                       int32_t charArg, uint32_t renderMode) {
    AOM_MOD_HOOK(drawTextCharacterSprite, packetCtx, spriteData, getCharCode, charArg, renderMode);
    auto f = [&](uint32_t off) -> float& { return *reinterpret_cast<float*>(spriteData + off); };
    auto bits = [](float v) {
        uint32_t u;
        std::memcpy(&u, &v, 4);
        return u;
    };
    // The glyph pen must lie inside the clip rect [+0x10,+0x18] x [+0x14,+0x1C].
    if (f(0x00) < f(0x10) || f(0x04) < f(0x14) || f(0x18) < f(0x00) || f(0x1C) < f(0x04))
        return 0;

    ::kernel::FontInfo fontInfo;  // sp+0
    ::kernel::iosGetFontInfo(&fontInfo, printfFontSlot());
    uint32_t code = static_cast<uint32_t>(getCharCode(charArg));
    if (code >= 512)
        code -= 896;  // movz: only codes at or above 512 are rebased
    const int32_t dispTbp = ::kernel::getDispBufferAddressTBP();
    const int32_t page = static_cast<int32_t>(code >> 8) / 7;  // sp+0x40
    const uint32_t tbp =
        static_cast<uint32_t>(dispTbp) + (static_cast<uint32_t>(static_cast<int32_t>(code >> 8) % 7) << 10);

    constexpr float kTexelBias = 0x1.89374ap-9f;  // 0x3B449BA5
    const float s0 = static_cast<float>(code & 0xF) * 0.0625f + kTexelBias;
    const float t0 = static_cast<float>((code & 0xFF) >> 4) * 0.0625f + kTexelBias;
    const int32_t gw = fontInfo.glyphWidth, gh = fontInfo.glyphHeight;
    const int32_t half = static_cast<int32_t>(renderMode) * gw;
    const float x0 = f(0x00) -
                     static_cast<float>((half + static_cast<int32_t>(static_cast<uint32_t>(half) >> 31)) >> 1) +
                     static_cast<float>(static_cast<int32_t>(renderMode) * 3);
    const float s1 = s0 + static_cast<float>(gw) * 2.0f * 0.00390625f - kTexelBias;
    const float t1 = t0 + static_cast<float>(gh) * 0.00390625f - kTexelBias;
    const float scale = f(0x3C);

    float xy[4];  // sp+0x20: x0, y0, x1, y1
    xy[0] = x0;
    xy[1] = f(0x04);
    const float wf = static_cast<float>(gw);
    xy[2] = x0 + (renderMode != 0 ? wf * 0x1.599998p+0f : wf + wf) * scale;  // 0x3FACCCCC
    xy[3] = xy[1] + static_cast<float>(gh) * scale;
    int32_t ixy[4];  // sp+0x30
    ::kernel::iosFTOI4Vector(ixy, xy);

    uint8_t* const pkt = *packetCtx;
    *reinterpret_cast<uint64_t*>(pkt + 0) = 0x56;
    uint64_t tex0 =
        static_cast<uint64_t>(tbp | 0x10000u) | (static_cast<uint64_t>(page != 0 ? 0xC458u : 0xC448u) << 19);
    tex0 |=
        static_cast<uint64_t>(*reinterpret_cast<const uint32_t*>(spriteData + 0x30) != 0 ? 0x2007F700u : 0x2007F720u)
        << 32;
    *reinterpret_cast<uint64_t*>(pkt + 8) = tex0;
    const auto xyz = [](int32_t x, int32_t y) {
        return static_cast<uint64_t>(static_cast<uint32_t>(x + 0x8000) | (static_cast<uint32_t>(y + 0x8000) << 16)) |
               0xFFFFFFFF00000000ull;
    };
    *reinterpret_cast<uint64_t*>(pkt + 16) = static_cast<uint64_t>(bits(s0)) | (static_cast<uint64_t>(bits(t0)) << 32);
    *reinterpret_cast<uint64_t*>(pkt + 24) = xyz(ixy[0], ixy[1]);
    *reinterpret_cast<uint64_t*>(pkt + 32) = static_cast<uint64_t>(bits(s1)) | (static_cast<uint64_t>(bits(t1)) << 32);
    *reinterpret_cast<uint64_t*>(pkt + 40) = xyz(ixy[2], ixy[3]);
    *packetCtx = pkt + 48;

    // Pen advance: (2 * glyphWidth - field_18) >> renderMode (arithmetic), times the scale.
    f(0x00) += static_cast<float>((gw * 2 - fontInfo.advanceTrim) >> renderMode) * f(0x3C);
    return 1;
}

}  // namespace manager
