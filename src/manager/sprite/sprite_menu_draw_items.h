#pragma once
#include <cstdint>
#include <cstring>

namespace manager {

// Exact port of spriteMenuDrawLinkedItems (RETAIL MANAGER 0x40295E30)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028C9F8 -- one temporary sprite, the 0x44-byte layer's draw call
// UPGRADED: mods -- spriteMenuDrawLinkedItems is hookable
// Draws every item of the part's +0x60 list whose key (+8) equals the part's value (+0xC).
inline void spriteMenuDrawLinkedItems(uint8_t* sprite, uint8_t* layerP, uint8_t* recP, float fade) {
    AOM_MOD_HOOK(spriteMenuDrawLinkedItems, sprite, layerP, recP, fade);
    namespace pm = ::kernel::ps2mem;
    extern int32_t DldSysUndefSymbol;
    auto W = [](uint32_t a) -> uint32_t& { return *pm::ps2ptr<uint32_t>(a); };
    auto F = [](uint32_t a) -> float& { return *pm::ps2ptr<float>(a); };
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    auto ref = [&](uint32_t at, uint32_t off) -> uint32_t {
        const uint32_t b = W(at) & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t o = b ? W(at - b) : 0u;
        return (o != 0 && o != undef) ? W(o + off) : 0u;
    };
    const uint32_t spr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sprite));
    const uint32_t layer = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(layerP));
    const uint32_t rec = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(recP));
    // The layer's draw call, as every RETAIL sprite-menu draw spells it.
    auto draw = [&]() {
        const int32_t yoff = ::kernel::getDrawScreenHeight() < 448 ? static_cast<int32_t>(W(W(layer) + 8)) : 0;
        const uint32_t lf = W(layer + 8);
        float f = fade;
        if (((lf >> ::manager::kSpriteLayerSelectLayerShift) & 1u) == 0 &&
            (W(layer + 0x38) & ::manager::kSpriteSelectCountMask) != 0)
            f = ::vu0::ps2_fmul(fade, 0.85f);
        spriteDrawSprite(sprite, F(layer + 28), ::vu0::ps2_fadd(F(layer + 32), static_cast<float>(yoff)), f,
                         W(layer + 36), F(layer + 40), F(layer + 44), F(layer + 48),
                         (lf >> ::manager::kSpriteLayerPriorityShift) & ::manager::kSpriteLayerPriorityMask,
                         W(rec + 112));
    };
    // One glyph item: its texture, position (relative to the part record) and source rectangle.
    auto glyph = [&](uint32_t g, float x, float y) {
        W(spr) = W(ref(g, 16) + 12);
        spriteSetPosition(sprite, x, y);
        spriteSetScale(sprite, F(g + 36), F(g + 40));
        spriteSetTextureCoordinateUV(sprite, F(g + 44), F(g + 48), F(g + 52), F(g + 56));
        draw();
    };
    const int32_t count = static_cast<int32_t>(ref(rec + 96, 12));
    const uint32_t items = ref(rec + 96, 16);
    if (items == 0 || count <= 0)
        return;
    uint32_t it = items;
    for (int32_t n = count; n != 0; --n, it += 128) {
        if (W(it + 8) != W(rec + 12))
            continue;
        glyph(it, ::vu0::ps2_fadd(F(rec + 28), F(it + 28)), ::vu0::ps2_fadd(F(rec + 32), F(it + 32)));
    }
}

// Exact port of spriteMenuDrawNumber (RETAIL MANAGER 0x40296070)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028CC00 -- one temporary sprite, the 0x44-byte layer's draw call
// UPGRADED: mods -- spriteMenuDrawNumber is hookable
// Draws the part's +0xC in decimal, space-padded to `width` columns, one glyph item per digit.
inline void spriteMenuDrawNumber(uint8_t* sprite, uint8_t* layerP, uint8_t* recP, int32_t width, float fade) {
    AOM_MOD_HOOK(spriteMenuDrawNumber, sprite, layerP, recP, width, fade);
    namespace pm = ::kernel::ps2mem;
    extern int32_t DldSysUndefSymbol;
    auto W = [](uint32_t a) -> uint32_t& { return *pm::ps2ptr<uint32_t>(a); };
    auto F = [](uint32_t a) -> float& { return *pm::ps2ptr<float>(a); };
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    auto ref = [&](uint32_t at, uint32_t off) -> uint32_t {
        const uint32_t b = W(at) & ::kernel::ps2mem::kBackRefOffsetMask;
        const uint32_t o = b ? W(at - b) : 0u;
        return (o != 0 && o != undef) ? W(o + off) : 0u;
    };
    const uint32_t spr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sprite));
    const uint32_t layer = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(layerP));
    const uint32_t rec = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(recP));
    // The layer's draw call, as every RETAIL sprite-menu draw spells it.
    auto draw = [&]() {
        const int32_t yoff = ::kernel::getDrawScreenHeight() < 448 ? static_cast<int32_t>(W(W(layer) + 8)) : 0;
        const uint32_t lf = W(layer + 8);
        float f = fade;
        if (((lf >> ::manager::kSpriteLayerSelectLayerShift) & 1u) == 0 &&
            (W(layer + 0x38) & ::manager::kSpriteSelectCountMask) != 0)
            f = ::vu0::ps2_fmul(fade, 0.85f);
        spriteDrawSprite(sprite, F(layer + 28), ::vu0::ps2_fadd(F(layer + 32), static_cast<float>(yoff)), f,
                         W(layer + 36), F(layer + 40), F(layer + 44), F(layer + 48),
                         (lf >> ::manager::kSpriteLayerPriorityShift) & ::manager::kSpriteLayerPriorityMask,
                         W(rec + 112));
    };
    // One glyph item: its texture, position (relative to the part record) and source rectangle.
    auto glyph = [&](uint32_t g, float x, float y) {
        W(spr) = W(ref(g, 16) + 12);
        spriteSetPosition(sprite, x, y);
        spriteSetScale(sprite, F(g + 36), F(g + 40));
        spriteSetTextureCoordinateUV(sprite, F(g + 44), F(g + 48), F(g + 52), F(g + 56));
        draw();
    };
    const uint32_t glyphs = ref(rec + 96, 16);
    if (width <= 0 || glyphs == 0)
        return;
    char digits[11];
    std::memcpy(digits, pm::ps2ptr<const char>(cell::manager::spriteMenuDigitChars), sizeof(digits));  // "0123456789"
    char buf[16];
    ::kernel::iosSPrintf(buf, pm::ps2ptr<const char>(cell::manager::spriteMenuFmtInt), static_cast<int32_t>(W(rec + 12)));  // "%d"
    float x = 0.0f;
    const float y = 0.0f;
    if (std::strlen(buf) < static_cast<uint32_t>(width)) {
        char tmp[16];
        const int32_t len = static_cast<int8_t>(std::strlen(buf));
        std::strcpy(tmp, buf);
        buf[0] = 0;
        const int32_t pad = width - len;
        while (std::strlen(buf) < static_cast<uint32_t>(pad))
            std::strcat(buf, pm::ps2ptr<const char>(cell::manager::spriteMenuSpaceStr));  // " "
        std::strcat(buf, tmp);
    }
    for (uint32_t i = 0; i < std::strlen(buf); ++i) {
        int32_t idx = -1;
        for (uint32_t k = 0; k < std::strlen(digits); ++k)
            if (digits[k] == buf[i])
                idx = static_cast<int32_t>(k);
        if (idx < 0) {
            x = ::vu0::ps2_fadd(x, i == 0 ? ::vu0::ps2_fmul(F(glyphs + 52), 0.5f) : F(glyphs + 52));
            continue;
        }
        const uint32_t g = glyphs + static_cast<uint32_t>(idx) * 128u;
        if (i > 0)
            x = ::vu0::ps2_fadd(x, ::vu0::ps2_fmul(F(g + 52), 0.5f));
        glyph(g, ::vu0::ps2_fadd(F(rec + 28), x), ::vu0::ps2_fadd(F(rec + 32), y));
        x = ::vu0::ps2_fadd(x, ::vu0::ps2_fmul(F(g + 52), 0.5f));
    }
}

}  // namespace manager
