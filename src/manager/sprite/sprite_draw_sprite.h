#pragma once

#include <cstdint>
#include "../../kernel/render/gs_hw_fields.h"

namespace gamecore {
inline int32_t spriteIsOffScreen(float* ptr);  // gamecore/ui/sprite_screen_bounds.h
}  // namespace gamecore

namespace manager {

// sprite_texture_backend.h (host seam; defined later in the TU where that header lands).
inline bgfx::TextureHandle spriteResolvePartTexture(uint32_t partAddr);
inline void spriteCalcQuadCorners(float* output, const float* input, int32_t selector);

// Exact port of spriteDrawSprite (RETAIL MANAGER 0x40228260)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40225538 -- retail object layout, constants at the retail cells
// UPGRADED: autofit -- the map's icons are drawn past the 4:3 frame on a wide window (SpriteBackend::inSides)
// UPGRADED: mods -- spriteDrawSprite is hookable
// UNRECOVERABLE: the textual interleaving of the GPR and FPR parameter pools (PS2 EABI, independent
// pools). Choice: the order every call site already uses (a0, f12, f13, f17, a1, f14, f15, f16, a2, a3).
inline void spriteDrawSprite(void* spriteObj, float x, float y, float fade, uint32_t z, float scaleX, float scaleY,
                             float angle, uint32_t layerIndex, uint32_t cornerSelector) {
    AOM_MOD_HOOK(spriteDrawSprite, spriteObj, x, y, fade, z, scaleX, scaleY, angle, layerIndex, cornerSelector);
    ::manager::Sprite* const spriteObjObj = reinterpret_cast<::manager::Sprite*>(spriteObj);
    // Host guard: the body opens with an unconditional `lbu v0,7(a0)`; host page 0 is not readable.
    if (spriteObj == nullptr)
        return;
    const ::manager::Sprite& obj = *spriteObjObj;

    // sp+0xA0..0xDB: the four (x,y,w) corners, then the offset copied from 0x40325B50.
    // spriteIsOffScreen reads ptr[12], the first word of that offset.
    float frame[15];
    float* const corner = frame;
    float* const vofs = frame + 12;
    const float* const ofsCell =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::manager::spriteDrawGsOffset));
    vofs[0] = ofsCell[0];
    vofs[1] = ofsCell[1];
    vofs[2] = ofsCell[2];

    const float alpha = ::vu0::ps2_fmul(::vu0::ps2_fmul(static_cast<float>(obj.alpha), obj.fade), fade);
    if (alpha == 0.0f)
        return;

    spriteCalcQuadCorners(corner, reinterpret_cast<const float*>(&obj), static_cast<int32_t>(cornerSelector));

    int32_t layer = static_cast<int32_t>(layerIndex);
    if (!(layer + 25 < 31))
        layer = 30;
    ::kernel::iosDlPushLayer(layer + 25);
    ::manager::texTransRequest(obj.texture, 0, 0);

    float m1[9];
    if (obj.rotation == 0.0f) {
        m1[0] = 1.0f;
        m1[1] = 0.0f;
        m1[2] = 0.0f;
        m1[3] = 0.0f;
        m1[4] = 1.0f;
    } else {
        float sc[4];
        ::kernel::iosGetSinCosf(sc, obj.rotation);
        m1[0] = sc[0];
        m1[1] = -sc[1];
        m1[2] = 0.0f;
        m1[3] = sc[1];
        m1[4] = sc[0];
    }
    m1[5] = 0.0f;
    m1[6] = obj.posX;
    m1[7] = obj.posY;
    m1[8] = 1.0f;

    float m2[9];
    if (angle == 0.0f) {
        m2[0] = 1.0f;
        m2[1] = 0.0f;
        m2[2] = 0.0f;
        m2[3] = 0.0f;
        m2[4] = 1.0f;
    } else {
        float sc[4];
        ::kernel::iosGetSinCosf(sc, angle);
        m2[0] = sc[0];
        m2[1] = -sc[1];
        m2[2] = 0.0f;
        m2[3] = sc[1];
        m2[4] = sc[0];
    }
    m2[5] = 0.0f;
    m2[6] = x;
    m2[7] = y;
    m2[8] = 1.0f;

    const float* const scaleOfs =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::manager::spriteDrawScaleOffset));
    float m3[9];
    m3[0] = scaleX;
    m3[1] = 0.0f;
    m3[2] = 0.0f;
    m3[3] = 0.0f;
    m3[4] = scaleY;
    m3[5] = 0.0f;
    m3[6] = ::vu0::ps2_fmul(scaleOfs[0], scaleX);
    m3[7] = ::vu0::ps2_fmul(scaleOfs[1], scaleY);
    m3[8] = 1.0f;

    // Each corner is a ROW vector through M1, M2, M3, then + the offset.
    const float* const chain[3] = {m1, m2, m3};
    for (int32_t i = 0; i < 4; ++i) {
        float* const v = corner + 3 * i;
        for (int32_t s = 0; s < 3; ++s) {
            const float* const M = chain[s];
            const float outX = ::vu0::ps2_fadd(
                ::vu0::ps2_fadd(::vu0::ps2_fmul(M[0], v[0]), ::vu0::ps2_fmul(M[3], v[1])), ::vu0::ps2_fmul(M[6], v[2]));
            const float outY = ::vu0::ps2_fadd(
                ::vu0::ps2_fadd(::vu0::ps2_fmul(M[1], v[0]), ::vu0::ps2_fmul(M[4], v[1])), ::vu0::ps2_fmul(M[7], v[2]));
            const float outZ = ::vu0::ps2_fadd(
                ::vu0::ps2_fadd(::vu0::ps2_fmul(M[2], v[0]), ::vu0::ps2_fmul(M[5], v[1])), ::vu0::ps2_fmul(M[8], v[2]));
            v[0] = outX;
            v[1] = outY;
            v[2] = outZ;
        }
        v[0] = ::vu0::ps2_fadd(v[0], vofs[0]);
        v[1] = ::vu0::ps2_fadd(v[1], vofs[1]);
        v[2] = ::vu0::ps2_fadd(v[2], vofs[2]);
    }

    if (::gamecore::spriteIsOffScreen(corner) != 0 && !::manager::getSpriteBackend().inSides(corner)) {
        ::kernel::iosDlPopLayer();
        return;
    }

    ::kernel::gsRegBegin();
    int32_t abe = 1;

    const uint64_t word = obj.renderWord;
    const int64_t clamp = static_cast<int64_t>((word >> 49) & 3) | (static_cast<int64_t>((word >> 51) & 3) << 2) |
                          (static_cast<int64_t>(obj.u0) << 4) | (static_cast<int64_t>(obj.u1) << 14) |
                          (static_cast<int64_t>(obj.v0) << 24) | (static_cast<int64_t>(obj.v1) << 34);
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, clamp);

    const int64_t zHi = static_cast<int64_t>(static_cast<uint64_t>(z) << 32);
    const int64_t fogHi = static_cast<int64_t>(0xFF00000000000000ULL);
    // Screen position to GS 12.4: cvt.w.s truncates; the 32-bit sums sign-extend into the 64-bit OR.
    const auto xyzf2 = [&](const float* v) -> int64_t {
        const int32_t iy = static_cast<int32_t>(v[1]);
        const int32_t ix = static_cast<int32_t>(v[0]);
        const int32_t fy =
            (iy << 4) + static_cast<int32_t>(::vu0::ps2_fmul(::vu0::ps2_fsub(v[1], static_cast<float>(iy)), 16.0f));
        const int32_t fx =
            (ix << 4) + static_cast<int32_t>(::vu0::ps2_fmul(::vu0::ps2_fsub(v[0], static_cast<float>(ix)), 16.0f));
        return static_cast<int64_t>(fx) | (static_cast<int64_t>(fy) << 16) | zHi | fogHi;
    };

    switch (static_cast<int32_t>(obj.srcFactor())) {
    case ::manager::kSpriteMaskInside:
        ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0003F001);
        break;
    case ::manager::kSpriteMaskWrite:
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00039001);
        ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_PRIM, 84);
        ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                        static_cast<int64_t>((0x3F800000ULL << ::kernel::gsp1::RGBAQ_Q_SHIFT)));
        for (int32_t i = 0; i < 4; ++i)
            ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyzf2(corner + 3 * i));
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0003B00D);
        ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 1);
        break;
    default:
        ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005900D);
        break;
    }

    // `sltiu v1,v0,7` then the seven-entry table at 0x40325B70: entry 0 and the out-of-range arm
    // are the only two that clear ABE.
    switch (obj.blendMode()) {
    case ::manager::kSpriteBlendAlpha:
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        break;
    case ::manager::kSpriteBlendAdd:
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        break;
    case ::manager::kSpriteBlendSubtract:
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        break;
    case ::manager::kSpriteBlendDestAlpha:
    case ::manager::kSpriteBlendDestAlpha5:
    case ::manager::kSpriteBlendDestAlpha6:
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AD << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        break;
    default:
        abe = 0;
        break;
    }

    const int64_t rgbaq = static_cast<int64_t>(obj.red) | (static_cast<int64_t>(obj.green) << 8) |
                          (static_cast<int64_t>(obj.blue) << 16) |
                          (static_cast<int64_t>(static_cast<int32_t>(alpha)) << 24) |
                          static_cast<int64_t>((0x3F800000ULL << ::kernel::gsp1::RGBAQ_Q_SHIFT));

    if (obj.isSTMode()) {
        ::kernel::gsReg(::kernel::gsp1::R_PRIM, static_cast<int64_t>(0x1C | (abe << 6)));
        ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, rgbaq);
        const float* const sv[4] = {&obj.s0, &obj.s1, &obj.s0, &obj.s1};
        const float* const tv[4] = {&obj.t0, &obj.t0, &obj.t1, &obj.t1};
        for (int32_t i = 0; i < 4; ++i) {
            ::kernel::gsReg(
                ::kernel::gsp1::R_ST,
                static_cast<int64_t>(static_cast<uint64_t>(*reinterpret_cast<const uint32_t*>(sv[i])) |
                                     (static_cast<uint64_t>(*reinterpret_cast<const uint32_t*>(tv[i])) << 32)));
            ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyzf2(corner + 3 * i));
        }
    } else {
        ::kernel::gsReg(::kernel::gsp1::R_PRIM, static_cast<int64_t>(0x11C | (abe << 6)));
        ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, rgbaq);
        const int32_t uv[4] = {obj.u0, obj.u1, obj.u0, obj.u1};
        const int32_t vv[4] = {obj.v0, obj.v0, obj.v1, obj.v1};
        for (int32_t i = 0; i < 4; ++i) {
            // Corner 2 has no V half-texel bias (0x40228CA8..0x40228CC4), as in the preview body.
            const int32_t vb = (i == 2) ? (vv[i] << 4) : ((vv[i] << 4) + 8);
            ::kernel::gsReg(::kernel::gsp1::R_UV, static_cast<int64_t>((uv[i] << 4) + 8) |
                                                      (static_cast<int64_t>(vb) << ::kernel::gsp1::UV_V_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_XYZF2, xyzf2(corner + 3 * i));
        }
    }

    // Rule 4(a): the GS rasterisation of the packet above, on the host backend.
    ::manager::Sprite spr = obj;
    spr.fade = obj.fade * fade;
    const int32_t quadOrder[4] = {0, 1, 3, 2};  // GS corners TL,TR,BL,BR -> backend TL,TR,BR,BL
    float quad[8];
    for (int32_t i = 0; i < 4; ++i) {
        quad[2 * i] = corner[3 * quadOrder[i]] - vofs[0];
        quad[2 * i + 1] = corner[3 * quadOrder[i] + 1] - vofs[1];
    }
    ::manager::getSpriteBackend().draw(
        spr, spriteResolvePartTexture(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spriteObj))), quad,
        static_cast<uint64_t>(clamp));

    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
}

}  // namespace manager
