#pragma once
#include <cstdint>
#include <cstring>

namespace manager {

// Forward declarations for sprite functions (canonical signatures from existing code)
void spriteSetPosition(void* spriteObj, float x, float y);  // 0x40227338 -- 3 args, see sprite.h
void spriteSetScale(void* spriteObj, float scaleX, float scaleY);
void spriteSetTextureCoordinateUV(void* spriteObj, float u0, float v0, float width, float height);

// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from INDEPENDENT
// pools, so the TEXTUAL interleaving of the 4 GPR-typed and 6 FPR-typed parameters
// below carries no PS2-side ordering information -- any interleaving that preserves
// each pool's internal order (spriteObj,color,layerIndex,p9 / x,y,scaleX,scaleY,
// angle,fade) compiles to byte-identical PS2 code. Choice: keep the shape already in
// THIS file's two real call sites (0x400DD28C-ish and 0x400DD534-ish, both below) --
// void*,F,F,F,uint32,F,F,F,uint32,uint32 -- since both calls already place their
// disasm-derived local values into exactly these slots; only the PARAMETER NAMES
// were wrong before this pass (this line previously read
// `float fade, uint32_t p1, float p2, float p3, float p4, uint32_t p5, uint32_t p6`
// -- same types/positions, wrong labels). Tie-breaker: this is the majority
// 10-argument call family; other families (gamecore::spriteDrawSprite,
// extern "C" spriteDrawSprite) get their own matching declarations converged
// separately, since they are different LINKED SYMBOLS (different namespace/linkage),
// not redeclarations of this one.
void spriteDrawSprite(void* spriteObj, float x, float y, float fade, uint32_t z, float scaleX, float scaleY,
                      float angle, uint32_t layerIndex, uint32_t cornerSelector);

// Forward declarations for helper functions called by Unit 2
void spriteMenuDrawLinkedItems(uint8_t*, uint8_t*, uint8_t*, float);
// UNRECOVERABLE: the SOURCE ORDER of the GPR argument and the FP argument. PS2 EABI draws them
//   from independent pools, so `(ptr,ptr,ptr,int,float)` and `(ptr,ptr,ptr,float,int)` compile
//   to byte-identical code at 0x4028CC00 and at the 0x4028D358 call site. CHOICE: GPR-then-FP,
//   tie-breaker = the body, which is the side whose TYPES the binary does decide -- a3 is signed
//   (`bltz s1` @0x400DCDA0) and f12 is the float.
void spriteMenuDrawNumber(uint8_t*, uint8_t*, uint8_t*, int32_t, float);

// System functions
// iosSPrintf and strlen are already declared canonically elsewhere; re-declaring
// them here contradicts those (C2733/C2371). Using <cstring> / the existing decls.

// Exact port of spriteMenuDrawTime (RETAIL MANAGER 0x402963C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028CF18 -- one temporary sprite, the 0x44-byte layer's draw call
// UPGRADED: mods -- spriteMenuDrawTime is hookable
// Draws the part's +0xC as /h:mm:ss (mode 0, frames) or /m:ss:cc (mode 1, centiseconds); 0 draws /--:--:--.
inline void spriteMenuDrawTime(uint8_t* sprite, uint8_t* layerP, uint8_t* recP, float fade, uint32_t mode) {
    AOM_MOD_HOOK(spriteMenuDrawTime, sprite, layerP, recP, fade, mode);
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
    if (glyphs == 0)
        return;
    const int32_t value = static_cast<int32_t>(W(rec + 12));
    char chars[14];
    std::memcpy(chars, pm::ps2ptr<const char>(cell::manager::spriteMenuTimeChars), sizeof(chars));  // "0123456789:/-"
    const uint32_t sign[2] = {W(cell::manager::spriteMenuSignStrA), W(cell::manager::spriteMenuSignStrB)};               // " ", "-"
    char buf[64];
    const char* const fmt = pm::ps2ptr<const char>(cell::manager::spriteMenuTimeFmt);  // "/%s%d:%02d:%02d"
    auto signOf = [](int32_t t) -> int32_t {
        const float f = static_cast<float>(t);
        return f < 0.0f ? -1 : (0.0f < f ? 1 : 0);
    };
    if (value == 0) {
        ::kernel::iosSPrintf(buf, pm::ps2ptr<const char>(cell::manager::spriteMenuTimeBlank));  // "/--:--:--"
    } else if (mode != 0) {
        int32_t t = value;
        const int32_t sg = signOf(t);
        t *= sg;
        if (5999999 < t)
            t = 5999999;
        const int32_t q = t / 100;
        ::kernel::iosSPrintf(buf, fmt, pm::ps2ptr<const char>(sign[sg < 0 ? 1 : 0]), (q / 60) % 100, q % 60, t % 100);
    } else {
        int32_t t = value / 60;
        const int32_t sg = signOf(t);
        t *= sg;
        if (3599999 < t)
            t = 3599999;
        const int32_t q = t / 60;
        ::kernel::iosSPrintf(buf, fmt, pm::ps2ptr<const char>(sign[sg < 0 ? 1 : 0]), q / 60, q % 60, t % 60);
    }
    float x = 0.0f;
    const float y = 0.0f;
    for (uint32_t i = 0; i < std::strlen(buf); ++i) {
        int32_t idx = -1;
        for (uint32_t k = 0; k < std::strlen(chars); ++k)
            if (chars[k] == buf[i])
                idx = static_cast<int32_t>(k);
        if (idx < 0) {
            x = ::vu0::ps2_fadd(x, F(glyphs + 52));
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
