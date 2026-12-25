#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../sprite/sprite_backend.h"  // getSpriteBackend
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

// sprite_texture_backend.h (host seam; defined later in the TU where that header lands) --
// same forward declaration its siblings carry, for the same include-order reason.
inline bgfx::TextureHandle spriteResolvePartTexture(uint32_t partAddr);

// Defined later in this same file (0x4022C7A8).
inline void texTransRequest(int32_t, int32_t, int32_t);
// 0x40226390 -- the shared CLAMP_1 + blend-state emitter the sprite draw family
// calls at 0x40226390.  Namespace scope, exact signature: a block-scope `extern` here would
// mangle as a different entity and strand the call.
inline int32_t spriteSetGsBlendRegs(uint8_t* params);

// Exact port of getSpriteDispFlag (PREVIEW MANAGER 0x40227500):
// UPGRADED: mods -- getSpriteDispFlag is hookable
inline int* getSpriteDispFlag() {
    AOM_MOD_HOOK(getSpriteDispFlag);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::spriteDispFlag));
}

// Exact port of spriteDrawSpriteUV (RETAIL MANAGER 0x40229598)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40226758 -- retail object; CLAMP reset to 5 before gsRegEnd
// UPGRADED: mods -- spriteDrawSpriteUV is hookable
// UNRECOVERABLE: the textual interleaving of the GPR and FPR parameter pools (PS2 EABI,
// independent pools).  The order WITHIN each pool is decidable and is what is spelled here:
// a0=object, a1=alignMode; f12,f13 forwarded untouched to setVertexPos's scaleX,scaleY;
// f14 the fade (40076784 `mov.s f20,f14`).  Tie-breaker: a J-type scan of every j/jal in
// preview MANAGER and preview GAMECORE finds ZERO calls to 0x40226758 (positive controls in
// the same scan: 5 MANAGER + 8 GAMECORE calls to spriteDrawSprite), so no call site constrains
// the choice and the two pools are concatenated in register order.
inline void spriteDrawSpriteUV(uint8_t* spriteObj, int32_t alignMode, float scaleX, float scaleY, float fade) {
    AOM_MOD_HOOK(spriteDrawSpriteUV, spriteObj, alignMode, scaleX, scaleY, fade);
    ::manager::Sprite* const spriteObjObj = reinterpret_cast<::manager::Sprite*>(spriteObj);
    // Host guard: 0x40226758 dereferences the object unconditionally.  PS2 page 0 is readable;
    // the host's is not.
    if (spriteObj == nullptr)
        return;
    const Sprite& obj = *spriteObjObj;

    float vertices[4];
    if (setVertexPos(scaleX, scaleY, vertices, reinterpret_cast<const float*>(spriteObj), alignMode) != 0) {
        return;  // 40076788
    }

    // 400767a4..400767ac: the fade parameter enters the product TWICE -- the identical
    // `mul.s f0,f0,f20` + `mul.s f20,f20,f0` pair spriteDrawSpriteST carries at 40076a6c.
    const float alpha = fade * ((obj.fade * static_cast<float>(obj.alpha)) * fade);
    if (!(0.0f < alpha))
        return;  // 400767b4

    ::kernel::iosDlPushLayer(26);        // 400767bc
    texTransRequest(obj.texture, 0, 0);  // 400767cc
    ::kernel::gsRegBegin();              // 400767d4

    const int32_t abe = spriteSetGsBlendRegs(spriteObj);  // 400767e0
    // PRIM: type 6 (SPRITE) | TME | FST -- 0x116.  FST set is the whole ST/UV difference; the
    // binary never writes the object's selector word here.
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, (static_cast<int64_t>(abe) << 6) | 0x116);  // 400767f4

    // 4007681c..4007684c: float -> uint32 with the 2^31 bias fixup.  cvt.w.s runs on both arms;
    // only the biased arm is conditional.
    uint32_t alphaU = static_cast<uint32_t>(static_cast<int32_t>(alpha));
    if (2147483648.0f <= alpha) {
        alphaU = static_cast<uint32_t>(static_cast<int32_t>(alpha - 2147483648.0f)) | 0x80000000u;
    }
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                    static_cast<int64_t>(obj.red)  // 40076864
                        | (static_cast<int64_t>(obj.green) << ::kernel::gsp1::RGBAQ_G_SHIFT) |
                        (static_cast<int64_t>(obj.blue) << ::kernel::gsp1::RGBAQ_B_SHIFT) |
                        static_cast<int64_t>(static_cast<uint64_t>(alphaU) << ::kernel::gsp1::RGBAQ_A_SHIFT) |
                        static_cast<int64_t>((0x3F800000ULL << ::kernel::gsp1::RGBAQ_Q_SHIFT)));

    // UV (GS reg 3): `sll t,4` + `addiu 8` is the 12.4 texel coordinate with the half-texel
    // centre offset; both halves sign-extend through 32 bits before the 64-bit dsll/or.
    // 400768a4..40076910 and its repeat at 40076940..400769ac.  The +0x8000 is the GS 12.4
    // screen origin (2048 << 4); Z and F come from the all-ones s1, not from a parameter.

    ::kernel::gsReg(
        ::kernel::gsp1::R_UV,
        static_cast<int64_t>(static_cast<int32_t>((obj.u0 << 4) + 8)) |
            (static_cast<int64_t>(static_cast<int32_t>((obj.v0 << 4) + 8)) << ::kernel::gsp1::UV_V_SHIFT));  // 40076898
    {
        const int32_t iy = static_cast<int32_t>(vertices[1]);
        const int32_t ix = static_cast<int32_t>(vertices[0]);
        const int32_t fy = (iy << 4) + static_cast<int32_t>((vertices[1] - static_cast<float>(iy)) * 16.0f) + 0x8000;
        const int32_t fx = (ix << 4) + static_cast<int32_t>((vertices[0] - static_cast<float>(ix)) * 16.0f) + 0x8000;
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(fx) |
                                                     (static_cast<int64_t>(fy) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                     static_cast<int64_t>(0xFFFFFFFF00000000ULL));  // 4007690c
    }
    ::kernel::gsReg(
        ::kernel::gsp1::R_UV,
        static_cast<int64_t>(static_cast<int32_t>((obj.u1 << 4) + 8)) |
            (static_cast<int64_t>(static_cast<int32_t>((obj.v1 << 4) + 8)) << ::kernel::gsp1::UV_V_SHIFT));  // 40076934
    {
        const int32_t iy = static_cast<int32_t>(vertices[3]);
        const int32_t ix = static_cast<int32_t>(vertices[2]);
        const int32_t fy = (iy << 4) + static_cast<int32_t>((vertices[3] - static_cast<float>(iy)) * 16.0f) + 0x8000;
        const int32_t fx = (ix << 4) + static_cast<int32_t>((vertices[2] - static_cast<float>(ix)) * 16.0f) + 0x8000;
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(fx) |
                                                     (static_cast<int64_t>(fy) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                     static_cast<int64_t>(0xFFFFFFFF00000000ULL));  // 400769a8
    }

    // Rule 4(a) host equivalent of the GS RASTERISATION, not of the packet -- the same split
    // spriteDrawSpriteST makes.  The backend's alpha is colorA * fade.
    Sprite spr = obj;
    spr.setSTMode(false);
    spr.scaleX = obj.scaleX * scaleX;
    spr.scaleY = obj.scaleY * scaleY;
    spr.fade = obj.fade * fade * fade;
    getSpriteBackend().draw(spr,
                            spriteResolvePartTexture(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spriteObj))));

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005900D);
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);  // 40229800
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();  // 400769c8
}

// Exact port of spriteDrawSpriteST (RETAIL MANAGER 0x40229838)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402269F0 -- retail object; CLAMP reset to 5 before gsRegEnd
// single `jr ra` at 0x40226C84; one `nop` pad; then spriteDrawSpriteUV2 at 0x40226C90
// UPGRADED: mods -- spriteDrawSpriteST is hookable
//
// UNRECOVERABLE: the textual interleaving of the GPR and FPR parameter pools (PS2 EABI,
// independent pools -- f(void*,int,float,float,float) and f(void*,float,float,int,float)
// compile identically).  The order WITHIN each pool is decidable and is what is spelled here:
// a0=object, a1=alignMode; f12,f13 forwarded untouched to setVertexPos's scaleX,scaleY;
// f14 the fade.  Tie-breaker: nothing in the binary or the tree calls this -- the only PS2
// references are GAMECORE function-pointer cells (kModuleDataUnresolvedCells) -- so no call
// site constrains the choice and the two pools are simply concatenated in register order.
inline void spriteDrawSpriteST(uint8_t* spriteObj, int32_t alignMode, float scaleX, float scaleY, float fade) {
    AOM_MOD_HOOK(spriteDrawSpriteST, spriteObj, alignMode, scaleX, scaleY, fade);
    ::manager::Sprite* const spriteObjObj = reinterpret_cast<::manager::Sprite*>(spriteObj);
    // Host guard: 0x402269F0 dereferences the object unconditionally.  PS2 page 0 is readable;
    // the host's is not.
    if (spriteObj == nullptr)
        return;
    const Sprite& obj = *spriteObjObj;

    // sp+16..sp+31: obj+0x20..0x2F copied through sp+32 with ld/sd (0x400769F0+0x28..0x58).
    // `lw`, not `lwc1` -- these move as bit patterns and the low word sign-extends into the
    // 64-bit ST register below.
    const int32_t stw[4] = {
        *reinterpret_cast<const int32_t*>(&obj.s0),
        *reinterpret_cast<const int32_t*>(&obj.t0),
        *reinterpret_cast<const int32_t*>(&obj.s1),
        *reinterpret_cast<const int32_t*>(&obj.t1),
    };

    float vertices[4];
    if (setVertexPos(scaleX, scaleY, vertices, reinterpret_cast<const float*>(spriteObj), alignMode) != 0) {
        return;  // 40076a4c
    }

    // 40076a68..40076a70: the fade parameter enters the product TWICE.  Both this body and its
    // UV sibling (0x400767a4..0x400767ac) carry the identical `mul.s f0,f0,f20` +
    // `mul.s f20,f20,f0` pair, so it is the function, not a transcription slip.
    const float alpha = fade * ((obj.fade * static_cast<float>(obj.alpha)) * fade);
    if (!(0.0f < alpha))
        return;  // 40076a74

    ::kernel::iosDlPushLayer(26);        // 40076a80
    texTransRequest(obj.texture, 0, 0);  // 40076a90
    ::kernel::gsRegBegin();              // 40076a98

    const int32_t abe = spriteSetGsBlendRegs(spriteObj);  // 40076aa4
    // PRIM: type 6 (SPRITE) | TME.  FST is clear, i.e. ST coordinates -- the one constant that
    // separates this function from spriteDrawSpriteUV, which passes 0x116.
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, (static_cast<int64_t>(abe) << 6) | 22);  // 40076ab8

    // 40076ae0..40076b10: float -> uint32 with the 2^31 bias fixup.  cvt.w.s runs on both arms;
    // only the biased arm is conditional.
    uint32_t alphaU = static_cast<uint32_t>(static_cast<int32_t>(alpha));
    if (2147483648.0f <= alpha) {
        alphaU = static_cast<uint32_t>(static_cast<int32_t>(alpha - 2147483648.0f)) | 0x80000000u;
    }
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                    static_cast<int64_t>(obj.red)  // 40076b28
                        | (static_cast<int64_t>(obj.green) << ::kernel::gsp1::RGBAQ_G_SHIFT) |
                        (static_cast<int64_t>(obj.blue) << ::kernel::gsp1::RGBAQ_B_SHIFT) |
                        static_cast<int64_t>(static_cast<uint64_t>(alphaU) << ::kernel::gsp1::RGBAQ_A_SHIFT) |
                        static_cast<int64_t>((0x3F800000ULL << ::kernel::gsp1::RGBAQ_Q_SHIFT)));

    // 40076b58..40076bc4 and its repeat at 40076be4..40076c50.  The +0x8000 is the GS 12.4
    // screen origin (2048 << 4); Z and F come from the all-ones s1, not from a parameter.

    ::kernel::gsReg(::kernel::gsp1::R_ST,
                    static_cast<int64_t>(stw[0]) |
                        static_cast<int64_t>(static_cast<uint64_t>(static_cast<uint32_t>(stw[1])) << 32));  // 40076b4c
    {
        const int32_t iy = static_cast<int32_t>(vertices[1]);
        const int32_t ix = static_cast<int32_t>(vertices[0]);
        const int32_t fy = (iy << 4) + static_cast<int32_t>((vertices[1] - static_cast<float>(iy)) * 16.0f) + 0x8000;
        const int32_t fx = (ix << 4) + static_cast<int32_t>((vertices[0] - static_cast<float>(ix)) * 16.0f) + 0x8000;
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(fx) |
                                                     (static_cast<int64_t>(fy) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                     static_cast<int64_t>(0xFFFFFFFF00000000ULL));  // 40076bc0
    }
    ::kernel::gsReg(::kernel::gsp1::R_ST,
                    static_cast<int64_t>(stw[2]) |
                        static_cast<int64_t>(static_cast<uint64_t>(static_cast<uint32_t>(stw[3])) << 32));  // 40076bd8
    {
        const int32_t iy = static_cast<int32_t>(vertices[3]);
        const int32_t ix = static_cast<int32_t>(vertices[2]);
        const int32_t fy = (iy << 4) + static_cast<int32_t>((vertices[3] - static_cast<float>(iy)) * 16.0f) + 0x8000;
        const int32_t fx = (ix << 4) + static_cast<int32_t>((vertices[2] - static_cast<float>(ix)) * 16.0f) + 0x8000;
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(fx) |
                                                     (static_cast<int64_t>(fy) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                     static_cast<int64_t>(0xFFFFFFFF00000000ULL));  // 40076c4c
    }

    Sprite spr = obj;
    spr.setSTMode(true);
    spr.scaleX = obj.scaleX * scaleX;
    spr.scaleY = obj.scaleY * scaleY;
    spr.fade = obj.fade * fade * fade;
    getSpriteBackend().draw(spr,
                            spriteResolvePartTexture(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spriteObj))));

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005900D);
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();  // 40076c6c
}

// Exact port of spriteDrawSpriteUV2 (RETAIL MANAGER 0x40229AE0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40226C90 -- f12 scales R/G/B, f13 is the fade; draw-screen cull; CLAMP reset to 5
// UPGRADED: mods -- spriteDrawSpriteUV2 is hookable
// UNRECOVERABLE: the GPR/FPR pool interleaving (PS2 EABI, independent pools) -- (a0=object,
// a1=rect) against (f12=colour scale, f13=fade) is not decidable from the image.  Spelled in
// register order.  Its callers are function-pointer words (the GAMECORE HUD chain tables), which
// constrain nothing.
inline void spriteDrawSpriteUV2(uint8_t* spriteObj, const float* rect, float colorScale, float fade) {
    AOM_MOD_HOOK(spriteDrawSpriteUV2, spriteObj, rect, colorScale, fade);
    ::manager::Sprite* const spriteObjObj = reinterpret_cast<::manager::Sprite*>(spriteObj);
    // Host guard: the binary dereferences both pointers unconditionally.
    if (spriteObj == nullptr || rect == nullptr)
        return;
    const Sprite& obj = *spriteObjObj;

    const int32_t halfWi = ::kernel::getDrawScreenWidth() >> 1;   // 40229b18 sra s0,v0,1
    const int32_t halfHi = ::kernel::getDrawScreenHeight() >> 1;  // 40229b34 sra v1,v0,1
    const float negHalfW = static_cast<float>(-halfWi);
    const float halfW = static_cast<float>(halfWi);
    const float negHalfH = static_cast<float>(-halfHi);
    const float halfH = static_cast<float>(halfHi);
    if (rect[0] < negHalfW && rect[2] < negHalfW)
        return;
    if (halfW < rect[0] && halfW < rect[2])
        return;
    if (rect[1] < negHalfH && rect[3] < negHalfH)
        return;
    if (halfH < rect[1] && halfH < rect[3])
        return;

    const float alpha = fade * ((obj.fade * static_cast<float>(obj.alpha)) * fade);
    if (!(0.0f < alpha))
        return;  // 40229bec

    ::kernel::iosDlPushLayer(26);
    texTransRequest(obj.texture, 0, 0);
    ::kernel::gsRegBegin();

    const int32_t abe = spriteSetGsBlendRegs(spriteObj);                                // 40229c18
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, (static_cast<int64_t>(abe) << 6) | 0x116);  // 40229c2c

    uint32_t alphaU = static_cast<uint32_t>(static_cast<int32_t>(alpha));
    if (2147483648.0f <= alpha) {
        alphaU = static_cast<uint32_t>(static_cast<int32_t>(alpha - 2147483648.0f)) | 0x80000000u;
    }
    const int64_t r = static_cast<int32_t>(static_cast<float>(obj.red) * colorScale);
    const int64_t g = static_cast<int32_t>(static_cast<float>(obj.green) * colorScale);
    const int64_t b = static_cast<int32_t>(static_cast<float>(obj.blue) * colorScale);
    const uint64_t rgbaq =
        static_cast<uint64_t>(r | static_cast<int64_t>((0x3F800000ULL << ::kernel::gsp1::RGBAQ_Q_SHIFT)) | (b << 16) |
                              (g << 8)) |
        (static_cast<uint64_t>(alphaU) << 24);
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, static_cast<int64_t>(rgbaq));  // 40229cd8

    ::kernel::gsReg(
        ::kernel::gsp1::R_UV,
        static_cast<int64_t>(static_cast<int32_t>((obj.u0 << 4) + 8)) |
            (static_cast<int64_t>(static_cast<int32_t>((obj.v0 << 4) + 8)) << ::kernel::gsp1::UV_V_SHIFT));  // 40229d0c
    {
        const int32_t ix = static_cast<int32_t>(rect[0]);
        const int32_t iy = static_cast<int32_t>(rect[1]);
        const int32_t fx = (ix << 4) + static_cast<int32_t>((rect[0] - static_cast<float>(ix)) * 16.0f) + 0x8000;
        const int32_t fy = (iy << 4) + static_cast<int32_t>((rect[1] - static_cast<float>(iy)) * 16.0f) + 0x8000;
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(fx) |
                                                     (static_cast<int64_t>(fy) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                     static_cast<int64_t>(0xFFFFFFFF00000000ULL));  // 40229d80
    }
    ::kernel::gsReg(
        ::kernel::gsp1::R_UV,
        static_cast<int64_t>(static_cast<int32_t>((obj.u1 << 4) + 8)) |
            (static_cast<int64_t>(static_cast<int32_t>((obj.v1 << 4) + 8)) << ::kernel::gsp1::UV_V_SHIFT));  // 40229da8
    {
        const int32_t ix = static_cast<int32_t>(rect[2]);
        const int32_t iy = static_cast<int32_t>(rect[3]);
        const int32_t fx = (ix << 4) + static_cast<int32_t>((rect[2] - static_cast<float>(ix)) * 16.0f) + 0x8000;
        const int32_t fy = (iy << 4) + static_cast<int32_t>((rect[3] - static_cast<float>(iy)) * 16.0f) + 0x8000;
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(fx) |
                                                     (static_cast<int64_t>(fy) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                     static_cast<int64_t>(0xFFFFFFFF00000000ULL));  // 40229e1c
    }

    // Rule 4(a) host equivalent of the GS rasterisation: the RGBAQ bytes the packet carries (a scaled
    // channel past 255 spills into the next byte there too), the rect as the quad.
    Sprite spr = obj;
    spr.setSTMode(false);
    spr.red = static_cast<uint8_t>(rgbaq);
    spr.green = static_cast<uint8_t>(rgbaq >> 8);
    spr.blue = static_cast<uint8_t>(rgbaq >> 16);
    spr.rotation = 0.0f;
    spr.posX = (rect[0] + rect[2]) * 0.5f;
    spr.posY = (rect[1] + rect[3]) * 0.5f;
    spr.texWidth = rect[2] - rect[0];
    spr.texHeight = rect[3] - rect[1];
    spr.scaleX = 1.0f;
    spr.scaleY = 1.0f;
    spr.fade = obj.fade * fade * fade;
    getSpriteBackend().draw(spr,
                            spriteResolvePartTexture(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spriteObj))),
                            nullptr, SpriteBackend::packetClamp());

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005900D);  // 40229e2c
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);          // 40229e38
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
}

// Exact port of spriteDrawSpriteST2 (RETAIL MANAGER 0x40229E78)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40226FD0 -- f12 scales R/G/B, f13 is the fade; draw-screen cull; CLAMP reset to 5
// UPGRADED: mods -- spriteDrawSpriteST2 is hookable
// UNRECOVERABLE: the GPR/FPR pool interleaving, (a0=object, a1=rect) against (f12=colour scale,
// f13=fade).  Spelled in register order; its callers are function-pointer words, which constrain
// nothing.
inline void spriteDrawSpriteST2(uint8_t* spriteObj, const float* rect, float colorScale, float fade) {
    AOM_MOD_HOOK(spriteDrawSpriteST2, spriteObj, rect, colorScale, fade);
    ::manager::Sprite* const spriteObjObj = reinterpret_cast<::manager::Sprite*>(spriteObj);
    if (spriteObj == nullptr || rect == nullptr)
        return;
    const Sprite& obj = *spriteObjObj;

    // 40229ea4..40229ed4: obj+0x20..0x2F copied through the frame as bit patterns (`lw`).
    const int32_t stw[4] = {
        *reinterpret_cast<const int32_t*>(&obj.s0),
        *reinterpret_cast<const int32_t*>(&obj.t0),
        *reinterpret_cast<const int32_t*>(&obj.s1),
        *reinterpret_cast<const int32_t*>(&obj.t1),
    };

    const int32_t halfWi = ::kernel::getDrawScreenWidth() >> 1;   // 40229edc sra s1,v0,1
    const int32_t halfHi = ::kernel::getDrawScreenHeight() >> 1;  // 40229ef8 sra v1,v0,1
    const float negHalfW = static_cast<float>(-halfWi);
    const float halfW = static_cast<float>(halfWi);
    const float negHalfH = static_cast<float>(-halfHi);
    const float halfH = static_cast<float>(halfHi);
    if (rect[0] < negHalfW && rect[2] < negHalfW)
        return;
    if (halfW < rect[0] && halfW < rect[2])
        return;
    if (rect[1] < negHalfH && rect[3] < negHalfH)
        return;
    if (halfH < rect[1] && halfH < rect[3])
        return;

    const float alpha = fade * ((obj.fade * static_cast<float>(obj.alpha)) * fade);
    if (!(0.0f < alpha))
        return;  // 40229fb0

    ::kernel::iosDlPushLayer(26);
    texTransRequest(obj.texture, 0, 0);
    ::kernel::gsRegBegin();

    const int32_t abe = spriteSetGsBlendRegs(spriteObj);                             // 40229fdc
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, (static_cast<int64_t>(abe) << 6) | 22);  // 40229ff0

    uint32_t alphaU = static_cast<uint32_t>(static_cast<int32_t>(alpha));
    if (2147483648.0f <= alpha) {
        alphaU = static_cast<uint32_t>(static_cast<int32_t>(alpha - 2147483648.0f)) | 0x80000000u;
    }
    const int64_t r = static_cast<int32_t>(static_cast<float>(obj.red) * colorScale);
    const int64_t g = static_cast<int32_t>(static_cast<float>(obj.green) * colorScale);
    const int64_t b = static_cast<int32_t>(static_cast<float>(obj.blue) * colorScale);
    const uint64_t rgbaq =
        static_cast<uint64_t>(r | static_cast<int64_t>((0x3F800000ULL << ::kernel::gsp1::RGBAQ_Q_SHIFT)) | (b << 16) |
                              (g << 8)) |
        (static_cast<uint64_t>(alphaU) << 24);
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, static_cast<int64_t>(rgbaq));  // 4022a09c

    ::kernel::gsReg(::kernel::gsp1::R_ST,
                    static_cast<int64_t>(stw[0]) |
                        static_cast<int64_t>(static_cast<uint64_t>(static_cast<uint32_t>(stw[1])) << 32));  // 4022a0c0
    {
        const int32_t ix = static_cast<int32_t>(rect[0]);
        const int32_t iy = static_cast<int32_t>(rect[1]);
        const int32_t fx = (ix << 4) + static_cast<int32_t>((rect[0] - static_cast<float>(ix)) * 16.0f) + 0x8000;
        const int32_t fy = (iy << 4) + static_cast<int32_t>((rect[1] - static_cast<float>(iy)) * 16.0f) + 0x8000;
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(fx) |
                                                     (static_cast<int64_t>(fy) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                     static_cast<int64_t>(0xFFFFFFFF00000000ULL));  // 4022a134
    }
    ::kernel::gsReg(::kernel::gsp1::R_ST,
                    static_cast<int64_t>(stw[2]) |
                        static_cast<int64_t>(static_cast<uint64_t>(static_cast<uint32_t>(stw[3])) << 32));  // 4022a14c
    {
        const int32_t ix = static_cast<int32_t>(rect[2]);
        const int32_t iy = static_cast<int32_t>(rect[3]);
        const int32_t fx = (ix << 4) + static_cast<int32_t>((rect[2] - static_cast<float>(ix)) * 16.0f) + 0x8000;
        const int32_t fy = (iy << 4) + static_cast<int32_t>((rect[3] - static_cast<float>(iy)) * 16.0f) + 0x8000;
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(fx) |
                                                     (static_cast<int64_t>(fy) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                     static_cast<int64_t>(0xFFFFFFFF00000000ULL));  // 4022a1c0
    }

    // Rule 4(a) host equivalent of the GS rasterisation -- the mapping spriteDrawSpriteUV2 states.
    Sprite spr = obj;
    spr.setSTMode(true);
    spr.red = static_cast<uint8_t>(rgbaq);
    spr.green = static_cast<uint8_t>(rgbaq >> 8);
    spr.blue = static_cast<uint8_t>(rgbaq >> 16);
    spr.rotation = 0.0f;
    spr.posX = (rect[0] + rect[2]) * 0.5f;
    spr.posY = (rect[1] + rect[3]) * 0.5f;
    spr.texWidth = rect[2] - rect[0];
    spr.texHeight = rect[3] - rect[1];
    spr.scaleX = 1.0f;
    spr.scaleY = 1.0f;
    spr.fade = obj.fade * fade * fade;
    getSpriteBackend().draw(spr,
                            spriteResolvePartTexture(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(spriteObj))),
                            nullptr, SpriteBackend::packetClamp());

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005900D);  // 4022a1d0
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);          // 4022a1dc
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
}

}  // namespace manager
