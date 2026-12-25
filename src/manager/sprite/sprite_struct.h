#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

constexpr int SPRITE_OBJECT_SIZE = 0x50;  // RETAIL spriteCreateObject
constexpr uint32_t SPRITE_DEFAULT_COLOR = 0xFFFFFF;

// Sprite::srcFactor() (renderWord bits 44-45), named from the TEST_1 / FBA_1 each draw programs. 0 and 3 draw
// alike. A mask writer leaves the frame alpha set under its opaque texels, which kSpriteMaskInside sprites and
// the destination-alpha blend modes read.
enum SpriteMaskMode : std::uint32_t {
    kSpriteMaskNone = 0,    // TEST_1 0x5900D: alpha GREATER 0, else FB_ONLY; Z GEQUAL
    kSpriteMaskInside = 1,  // TEST_1 0x3F001: RGB only, where the destination alpha bit is set (DATE, DATM 1)
    kSpriteMaskWrite = 2,   // spriteDrawSprite clears the frame alpha under the quad, then draws with FBA_1 1
};

// Sprite::blendMode(), named from the ALPHA_1 each value programs; 0 clears PRIM.ABE. Every retail reader
// (spriteDrawSprite, spriteDrawSpriteTexNoSet, spriteSetGsBlendRegs) sends 4, 5 and 6 to one arm; only the
// setters keep 5 and 6 apart.
enum SpriteBlendMode : std::uint32_t {
    kSpriteBlendOpaque = 0,
    kSpriteBlendAlpha = 1,       // (Cs-Cd)*As+Cd
    kSpriteBlendAdd = 2,         // Cs*As+Cd
    kSpriteBlendSubtract = 3,    // Cd-Cs*As
    kSpriteBlendDestAlpha = 4,   // (Cs-Cd)*Ad+Cd
    kSpriteBlendDestAlpha5 = 5,  // guess
    kSpriteBlendDestAlpha6 = 6,  // guess
};
// Sprite::renderWord bits 40..43, as spriteSetBlendMode stores them.
inline constexpr int kSpriteBlendModeShift = 40;
inline constexpr std::uint64_t kSpriteBlendModeMask = 0xFull;

// setVertexPos's alignMode (spriteDrawSpriteUV / ST): where the sprite's +0x30 point sits on the
// rectangle, vertically centred in all three. Any other value leaves the vertices unwritten.
enum SpriteAlignMode : std::int32_t {
    kSpriteAlignLeft = 3,
    kSpriteAlignCenter = 4,
    kSpriteAlignRight = 5,
};

// The RETAIL sprite object.
struct Sprite {
    int32_t texture;    // +0x00  // guess
    uint8_t red;        // +0x04  // guess
    uint8_t green;      // +0x05  // guess
    uint8_t blue;       // +0x06  // guess
    uint8_t alpha;      // +0x07  // guess
    float fade;         // +0x08
    int32_t unused_0C;  // +0x0c; spriteInitObject stores 0xFFFFFF, never read
    int32_t u0;         // +0x10  // guess
    int32_t v0;         // +0x14  // guess
    int32_t u1;         // +0x18  // guess
    int32_t v1;         // +0x1c  // guess
    float s0;           // +0x20  // guess
    float t0;           // +0x24  // guess
    float s1;           // +0x28  // guess
    float t1;           // +0x2c  // guess
    float posX;         // +0x30  // guess
    float posY;         // +0x34  // guess
    float texWidth;     // +0x38  // guess
    float texHeight;    // +0x3c  // guess
    float scaleX;       // +0x40  // guess
    float scaleY;       // +0x44  // guess
    // +0x48: one 64-bit word. Bits 0-31 rotation, 32-39 priority, 40-43 blend mode, 44-45 source
    // factor, 46-47 destination factor, 48 ST mode, 49-50 CLAMP wms, 51-52 CLAMP wmt.
    union {
        uint64_t renderWord;  // guess
        struct {
            float rotation;    // +0x48
            uint8_t priority;  // +0x4c
            uint8_t pad4D[3];
        };
    };
    uint32_t blendMode() const {
        return static_cast<uint32_t>((renderWord >> kSpriteBlendModeShift) & kSpriteBlendModeMask);
    }
    uint32_t srcFactor() const { return static_cast<uint32_t>((renderWord >> 44) & 3); }
    uint32_t dstFactor() const { return static_cast<uint32_t>((renderWord >> 46) & 3); }
    uint32_t clampU() const { return static_cast<uint32_t>((renderWord >> 49) & 3); }
    uint32_t clampV() const { return static_cast<uint32_t>((renderWord >> 51) & 3); }
    bool isSTMode() const { return ((renderWord >> 48) & 1) != 0; }
    void setSTMode(bool on) { renderWord = on ? (renderWord | (1ULL << 48)) : (renderWord & ~(1ULL << 48)); }

    // The body of spriteInitObject (RETAIL MANAGER 0x40226CF8).
    void init(int32_t texRef, int texWidthBits, int texHeightBits) {
        const int wsize = 1 << (texWidthBits & 0xf);
        const int hsize = 1 << (texHeightBits & 0xf);
        texture = texRef;
        posY = 0.0f;
        posX = 0.0f;
        s0 = 0.0f;
        t0 = 0.0f;
        unused_0C = SPRITE_DEFAULT_COLOR;
        s1 = 1.0f;
        t1 = 1.0f;
        u0 = 0;
        v0 = 0;
        u1 = wsize - 1;
        rotation = 0.0f;
        red = 0x80;
        fade = 1.0f;
        v1 = hsize - 1;
        scaleY = 1.0f;
        scaleX = 1.0f;
        alpha = 0x80;
        blue = 0x80;
        green = 0x80;
        // 40226e28..40226e74: the priority byte and bits 53-63 keep what the word held.
        uint64_t w = renderWord;
        w = (w & ~(kSpriteBlendModeMask << kSpriteBlendModeShift)) |
            (static_cast<std::uint64_t>(kSpriteBlendAlpha) << kSpriteBlendModeShift);
        w = (w & ~(3ULL << 44) & ~(3ULL << 46)) | (1ULL << 46);
        w &= ~(1ULL << 48);
        w = (w & ~(3ULL << 49)) | (1ULL << 49);
        w = (w & ~(3ULL << 51)) | (1ULL << 51);
        renderWord = w;
        texWidth = static_cast<float>(wsize);
        texHeight = static_cast<float>(hsize);
    }
};
static_assert(sizeof(Sprite) == SPRITE_OBJECT_SIZE, "retail sprite object size");
static_assert(offsetof(Sprite, texture) == 0x00);
static_assert(offsetof(Sprite, red) == 0x04);
static_assert(offsetof(Sprite, green) == 0x05);
static_assert(offsetof(Sprite, blue) == 0x06);
static_assert(offsetof(Sprite, alpha) == 0x07);
static_assert(offsetof(Sprite, unused_0C) == 0x0C);
static_assert(offsetof(Sprite, u0) == 0x10);
static_assert(offsetof(Sprite, v0) == 0x14);
static_assert(offsetof(Sprite, u1) == 0x18);
static_assert(offsetof(Sprite, v1) == 0x1C);
static_assert(offsetof(Sprite, s0) == 0x20);
static_assert(offsetof(Sprite, t0) == 0x24);
static_assert(offsetof(Sprite, s1) == 0x28);
static_assert(offsetof(Sprite, t1) == 0x2C);
static_assert(offsetof(Sprite, posX) == 0x30);
static_assert(offsetof(Sprite, posY) == 0x34);
static_assert(offsetof(Sprite, texHeight) == 0x3C);
static_assert(offsetof(Sprite, scaleY) == 0x44);
static_assert(offsetof(Sprite, pad4D) == 0x4D);
static_assert(offsetof(Sprite, fade) == 0x08 && offsetof(Sprite, texWidth) == 0x38 && offsetof(Sprite, scaleX) == 0x40,
              "retail sprite layout");
static_assert(offsetof(Sprite, renderWord) == 0x48 && offsetof(Sprite, rotation) == 0x48 &&
                  offsetof(Sprite, priority) == 0x4c,
              "retail sprite layout");

}  // namespace manager
