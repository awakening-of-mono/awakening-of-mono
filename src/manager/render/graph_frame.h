#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include <bgfx/bgfx.h>
#include "../../kernel/render/dl_backend.h"
#include "../../kernel/render/gs_backend.h"  // ::kernel::gsReg / gsRegBegin / gsRegEnd
#include "../../kernel/platform/platform_backend.h"
#include "../../kernel/platform/settings_backend.h"  // motion_blur
#include "../../kernel/platform/coop_postfx_backend.h"
#include "../lighting/fog_backend.h"
#include "gl.h"
#include "../sprite/sprite_backend.h"
#include "platform_backend.h"
#include "../model/mesh_backend.h"
#include "../geometry/gs_mesh_backend.h"           // manager::getGsMeshBackend (GS->bgfx model-draw seam)
#include "../../kernel/render/gs_path1_backend.h"  // ::kernel::getGsPath1Backend (DL packets -> GS)
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../manager_decls.h"                      // shared MANAGER fwd-decl surface (texInit/texReset/modelInit)
#include "manager_data.h"
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

// --- MANAGER globals (replaces PS2 iRam/DAT addresses) ---
namespace frameState {
// effectReset globals (0x40309EF0, 0x40309EF4)
inline int32_t effectActive = 0;
inline int32_t effectCount = 0;

// MANAGER .bss sect 13 + 0x2638: resetMicroCodeManager fills it, transMicroCode caches per layer in it.
inline int32_t (&vuSlots)[0x20] = *reinterpret_cast<int32_t (*)[0x20]>(static_cast<uintptr_t>(cell::manager::vuSlots));

// bossDeathEffect globals
inline int32_t bossDeathActive = 0;  // PS2 cell bossEffectFlags

inline int32_t& blurSkipCount =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::blurSkipCount));  // retail 0x403198D0
}

void windowInit();
void shadowInit();
void bossDeathEffectEnd();
void shadowDraw();
void bgEnd();
void zFog();
void refractionEnd();
struct CameraContext;                                     // full definition in camera/camera_context.h
CameraContext* iosgluGetCameraContext();                  // 0x40213570
void gluGetLookAtPosition(float* out, float distance);    // 0x40213670
float GetBlurRadius(uint8_t* obj, float f12, float f13);  // 0x4020E910
void effectReset();
void glReset();
void windowSetMouseStatus();
void solarFlare();
void resetMicroCodeManager();
void lineObjectInit();

// --- graphInit calls ---

inline void vramInit();                                                                   // vramInit
inline int32_t vramCreateBlock(int32_t idArg, int32_t type, int32_t base, int32_t size);  // render/zfog.h
inline void inWaterEffectInit(int32_t reallocBuffer);  // root_dynamics/fittingwithrot.h

// Exact port of graphInit (RETAIL MANAGER 0x40214BC8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40213D80 -- the three VRAM blocks are created inline and inWaterEffectInit(1) replaces refractionInit
// The bgfx/GL/sprite/mesh/fog backend set-up between the calls is rule-4(a) host glue for the
// GS/DMA state the PS2 programs in hardware; the binary's calls and the flag store run in the
// binary's order.
inline void graphInit(bgfx::ProgramHandle colorProg, bgfx::ProgramHandle texProg, bgfx::UniformHandle s_texColor,
                      uint32_t screenWidth, uint32_t screenHeight) {
    // The GS packet interpreter takes the chains from here on: kInit's font upload is one.
    ::kernel::getGsPath1Backend().init();

    vramInit();  // 40214bd4

    // 40214be4's delay slot keeps the FIRST getFrameBufferSizeTBP result in s0 (the base); the
    // second call's v0 is what 40214bfc subtracts.
    const int32_t fbSizeTBP0 = ::kernel::getFrameBufferSizeTBP();  // 40214bdc
    const int32_t fbSizeTBP1 = ::kernel::getFrameBufferSizeTBP();  // 40214be4
    int32_t* const blocks = &::manager::genv()->imageBlock;        // 40214c0c
    blocks[0] =
        vramCreateBlock(static_cast<int32_t>(cell::manager::vramBlockNameImage), ::manager::kVramBlockImage, fbSizeTBP0,
                        16187 - fbSizeTBP1);  // 40214c08
    blocks[1] = vramCreateBlock(static_cast<int32_t>(cell::manager::vramBlockNameClut), ::manager::kVramBlockClut,
                                16187, 125);  // 40214c24
    blocks[2] =
        vramCreateBlock(static_cast<int32_t>(cell::manager::vramBlockNameEffect), ::manager::kVramBlockImage, 16320,
                        64);  // 40214c40

    texInit(::kernel::iosDlGetLayerNum());

    modelInit(::kernel::iosDlGetLayerNum());

    kInit();  // 0x40213DB8

    // --- 6. windowInit ---
    windowInit();

    // --- 7. lineObjectInit + MeshBackend ---
    // PC: replaces PS2 VIF/DMA debug line rendering
    getMeshBackend().init(colorProg);
    lineObjectInit();

    // --- 8. shadowInit ---
    shadowInit();

    inWaterEffectInit(1);  // 40214c88

    // --- 10. zFogInit ---
    zFogInit();  // 0x40213DE0, an empty leaf
    // PC: replaces PS2 GS depth fog register setup
    getFogBackend().init();

    // PC: Sprite backend — replaces PS2 GS SPRITE primitive submission
    getSpriteBackend().init(colorProg, texProg, s_texColor);
    getSpriteBackend().setScreenSize(screenWidth, screenHeight);
    getSpriteBackend().applyDrawFog = [] { getFogBackend().applyUniforms(false); };
    getSpriteBackend().setDrawAmp = [](bool on) { getFogBackend().setDrawAmp(on); };

    // PC: provide shader programs to KERNEL sprite functions (spriteTexFast, spriteNoTexFast)
    ::kernel::kernel_setSpritePrograms(colorProg, texProg);

    // PC: GS->bgfx per-mesh model-draw seam (host body of the modelDisp the
    // display-object renderer's DispLayoutObjModel reaches). Without this its `initialized`
    // flag stays false and every modelDisp early-returns -> no geometry submitted.
    getGsMeshBackend().init(texProg, s_texColor);
    getGsMeshBackend().applyDrawFog = [](bool fge) { getFogBackend().applyUniforms(fge); };
    getGsMeshBackend().setDrawLod = [](const float* lod) { getFogBackend().setDrawLod(lod); };
    getGsMeshBackend().setDrawAtest = [](const float* t) { getFogBackend().setDrawAtest(t); };
    getGsMeshBackend().applyDrawFogPair = [](float f0, float f1, bool fge) {
        getFogBackend().applyUniforms(f0, f1, fge);
    };
    getGsMeshBackend().setDrawClip = [](float nearDepth) { getFogBackend().setDrawClip(nearDepth); };

    ::graphReady() = 1;
}

// graphExit:
//   Teardown for graphics subsystem (reverse of graphInit).
//   PS2: module unload frees GS allocations and DMA chains.
//   PC: destroy bgfx resources allocated during graphInit.
inline void graphExit() {
    // PC: replaces PS2 GS resource teardown
    getFogBackend().destroy();
}

// --- graphFrameInit sub-functions ---

// Exact port of transMicroCodeWithFlush (RETAIL MANAGER 0x4029A5A0)
// UPGRADED: mods -- transMicroCodeWithFlush is hookable
inline void transMicroCodeWithFlush(int32_t microcodeId) {
    AOM_MOD_HOOK(transMicroCodeWithFlush, microcodeId);
    static const uint32_t* const tableBase = &MicroCode();

    int32_t* const cacheSlot = &frameState::vuSlots[::kernel::iosDlGetLayer()];
    ::kernel::iosDlChainTailCurrent(static_cast<std::int32_t>(cell::manager::microCodeFlushTag));

    if (*cacheSlot != microcodeId) {
        ::kernel::iosDlChainTailCurrent(static_cast<int32_t>(tableBase[microcodeId]));
        *cacheSlot = microcodeId;
    }
}

// --- graphFrameFinish sub-functions ---

// Exact port of bgInit (PREVIEW MANAGER 0x4020A0E0)
// UPGRADED: mods -- bgInit is hookable
inline void bgInit() {
    AOM_MOD_HOOK(bgInit);
}

// Exact port of feedbackBlur (RETAIL MANAGER 0x4020EA40)
// UPGRADED: mods -- feedbackBlur is hookable
inline void feedbackBlur(int32_t fixAlpha) {
    AOM_MOD_HOOK(feedbackBlur, fixAlpha);
    // 0x4020EA64..0x4020EA98 -- four screen queries, each captured in the NEXT jal's delay slot.
    const int32_t dispW = ::kernel::getDispScreenWidth();
    const int32_t dispH = ::kernel::getDispScreenHeight();
    const int32_t drawW = ::kernel::getDrawScreenWidth();
    const int32_t drawH = ::kernel::getDrawScreenHeight();
    const int32_t halfW = drawW >> 1;  // sra s6,s0,1
    const int32_t halfH = drawH >> 1;  // sra s5,v0,1

    // 0x4020EA84..0x4020EAA4 -- if the skip counter is positive, consume one frame and return.
    const int32_t skip = frameState::blurSkipCount;
    if (skip > 0) {
        frameState::blurSkipCount = skip - 1;
        return;
    }

    // 0x4020EAA8 -- `beq s1,zero,0x4020EC74`: a zero FIX alpha draws nothing.
    if (fixAlpha == 0) {
        return;
    }

    // 0x4020EAB0..0x4020EAB4 -- `addiu s2,zero,-1` + `dsll32 s2,s2,0`.  OR'd into both XYZF2
    // writes below, setting Z (bits 32..55) and F (bits 56..63) to all-ones.
    const int64_t zfMax = static_cast<int64_t>(-1) << 32;

    ::kernel::iosDlPushLayer(29);  // 0x4020EAB8, a0 = 29 in the delay slot
    ::kernel::gsRegBegin();        // 0x4020EAC0

    // 0x4020EAD4 -- ALPHA_1 = (fixAlpha << 32) | 100.  100 = 0x64: A=0 B=1 C=2 D=1, FIX=fixAlpha.
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(fixAlpha) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_FIX << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    // 0x4020EAE4 -- TEST_1 = 0x00031001 (lui 0x0003 + ori 0x1001).
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);
    // 0x4020EAF0 -- PABE = 0 (a1 = daddu zero,zero in the delay slot).
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 0);
    // 0x4020EB04 -- TEXA = (128 << 32) | 0x0080  (addiu 128 ; dsll32 ; ori 0x0080).
    ::kernel::gsReg(::kernel::gsp1::R_TEXA, (static_cast<int64_t>(128) << ::kernel::gsp1::TEXA_TA1_SHIFT) | 0x0080);
    // 0x4020EB10 -- TEX1_1 = 32.
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 32);

    // 0x4020EB18..0x4020EB34.  Same delay-slot offset as the prologue: `daddu s1,v0,zero` in
    // the FIRST getTWH's delay slot captures getDispBufferAddressTBP's return, and
    // `daddu s0,v0,zero` in the second's captures the first getTWH's.
    const int32_t tbp0 = ::kernel::getDispBufferAddressTBP();
    const int32_t texH = ::kernel::getTWH(dispH);  // jal @0x4020EB24, a0 = s4
    const int32_t texW = ::kernel::getTWH(dispW);  // jal @0x4020EB30, a0 = s3

    // 0x4020EB38..0x4020EB4C -- TBW = dispW/64 rounded toward zero, built as
    // `slti a0,s3,0` + `movn v1,a1,a0` (a1 = s3+63) + `sra v1,v1,6`, i.e. the bias is applied
    // only when dispW is negative.
    const int32_t tbw = ((dispW < 0) ? (dispW + 63) : dispW) >> 6;

    // 0x4020EB64 -- TEX0_1: TBP0 bits 0..13, TBW bits 14..19, TW bits 26..29, TH bits 30..33.
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1, static_cast<int64_t>(tbp0) |
                                                  (static_cast<int64_t>(tbw) << ::kernel::gsp1::TEX0_TBW_SHIFT) |
                                                  (static_cast<int64_t>(texW) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                                                  (static_cast<int64_t>(texH) << ::kernel::gsp1::TEX0_TH_SHIFT));

    // 0x4020EB70 -- PRIM = 342 (0x156): sprite, TME, ABE, FST.
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 342);
    // 0x4020EB8C -- RGBAQ, built by lui 0x3F80 / dsll 16 / ori 0x8080 / dsll 16 / ori 0x8080.
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, ((0x3F800000LL << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x80808080LL));
    // 0x4020EB9C -- UV = 0x00080008 (lui 0x0008 + ori 0x0008): the half-texel origin.
    ::kernel::gsReg(::kernel::gsp1::R_UV, 0x00080008);
    // 0x4020EBC4 -- XYZF2 top-left: X = (2048-halfW)<<4, Y = (2048-halfH)<<4, Z/F all-ones.
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                    static_cast<int64_t>((2048 - halfW) << 4) |
                        (static_cast<int64_t>((2048 - halfH) << 4) << ::kernel::gsp1::XYZ_Y_SHIFT) | zfMax);
    // 0x4020EBE4 -- UV bottom-right: U = (dispW<<4)+8, V = (dispH<<4)+8.
    ::kernel::gsReg(::kernel::gsp1::R_UV, static_cast<int64_t>((dispW << 4) + 8) |
                                              (static_cast<int64_t>((dispH << 4) + 8) << ::kernel::gsp1::UV_V_SHIFT));
    // 0x4020EC08 -- XYZF2 bottom-right: X = (halfW+2048)<<4, Y = (halfH+2048)<<4, Z/F all-ones.
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                    static_cast<int64_t>((halfW + 2048) << 4) |
                        (static_cast<int64_t>((halfH + 2048) << 4) << ::kernel::gsp1::XYZ_Y_SHIFT) | zfMax);

    // 0x4020EC1C -- ALPHA_1 restored to (128 << 32) | 0x44  (A=0 B=1 C=0 D=1, FIX=128).
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    // 0x4020EC2C -- TEST_1 restored to 0x0005178D (lui 0x0005 + ori 0x178D).
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005178D);
    // 0x4020EC38 -- PABE restored to 1.
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 1);

    ::kernel::gsRegEnd();       // 0x4020EC40
    ::kernel::iosDlPopLayer();  // 0x4020EC68 -- tail call `j 0x40013128`
}

// Exact port of feedbackBlur2 (RETAIL MANAGER 0x4020EC98)
// UPGRADED: mods -- feedbackBlur2 is hookable
inline void feedbackBlur2(int32_t vertexAlpha) {
    AOM_MOD_HOOK(feedbackBlur2, vertexAlpha);
    // 0x4020ECC0..0x4020ECE0 -- four screen queries, each captured in the NEXT jal's delay slot.
    const int32_t dispW = ::kernel::getDispScreenWidth();
    const int32_t dispH = ::kernel::getDispScreenHeight();
    const int32_t drawW = ::kernel::getDrawScreenWidth();
    const int32_t drawH = ::kernel::getDrawScreenHeight();
    const int32_t halfW = drawW >> 1;  // sra s7,s0,1
    const int32_t halfH = drawH >> 1;  // sra s6,s1,1

    // 0x4020ECF0..0x4020ED04 -- if the skip counter is positive, consume one frame and return.
    const int32_t skip = frameState::blurSkipCount;
    if (skip > 0) {
        frameState::blurSkipCount = skip - 1;
        return;
    }

    // 0x4020ED08 -- `beql s5,zero,0x4020EEFC`: a zero vertex alpha draws nothing.
    if (vertexAlpha == 0) {
        return;
    }

    // 0x4020ED10..0x4020ED14 -- `addiu s2,zero,-1` + `dsll32 s2,s2,0`.  OR'd into both XYZF2
    // writes below, setting Z (bits 32..55) and F (bits 56..63) to all-ones.
    const int64_t zfMax = static_cast<int64_t>(-1) << 32;

    ::kernel::iosDlPushLayer(29);  // 0x4020ED18, a0 = 29 in the delay slot

    // 0x4020ED20..0x4020ED60 -- the stack Sprite described above: written, then discarded.
    manager::Sprite frameSprite{};
    frameSprite.texWidth = static_cast<float>(drawW);   // swc1 f0,56(sp)  -> +0x38
    frameSprite.texHeight = static_cast<float>(drawH);  // swc1 f2,60(sp)  -> +0x3C
    spriteSetTextureCoordinateST(&frameSprite, 0.0f, 0.0f, 1.0f, static_cast<float>(dispH) * 0x1p-9f);

    ::kernel::gsRegBegin();  // 0x4020ED64

    // 0x4020ED70 -- PABE = 0 (a1 = daddu zero,zero in the delay slot).
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 0);
    // 0x4020ED84 -- TEXA = (128 << 32) | 0x0080  (addiu 128 ; dsll32 ; ori 0x0080).
    ::kernel::gsReg(::kernel::gsp1::R_TEXA, (static_cast<int64_t>(128) << ::kernel::gsp1::TEXA_TA1_SHIFT) | 0x0080);
    // 0x4020ED90 -- TEX1_1 = 96.
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);

    // 0x4020ED98..0x4020EDB4.  Same delay-slot offset as the prologue: `daddu s1,v0,zero` in
    // the FIRST getTWH's delay slot captures getDispBufferAddressTBP's return, and
    // `daddu s0,v0,zero` in the second's captures the first getTWH's.
    const int32_t tbp0 = ::kernel::getDispBufferAddressTBP();
    const int32_t texH = ::kernel::getTWH(dispH);  // jal @0x4020EDA4, a0 = s4
    const int32_t texW = ::kernel::getTWH(dispW);  // jal @0x4020EDB0, a0 = s3

    // 0x4020EDB8..0x4020EDCC -- TBW = dispW/64 rounded toward zero, built as
    // `slti a0,s3,0` + `movn v1,a1,a0` (a1 = s3+63) + `sra v1,v1,6`, i.e. the bias is applied
    // only when dispW is negative.
    const int32_t tbw = ((dispW < 0) ? (dispW + 63) : dispW) >> 6;

    // 0x4020EDE4 -- TEX0_1: TBP0 bits 0..13, TBW bits 14..19, TW bits 26..29, TH bits 30..33.
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1, static_cast<int64_t>(tbp0) |
                                                  (static_cast<int64_t>(tbw) << ::kernel::gsp1::TEX0_TBW_SHIFT) |
                                                  (static_cast<int64_t>(texW) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                                                  (static_cast<int64_t>(texH) << ::kernel::gsp1::TEX0_TH_SHIFT));

    ::kernel::gsRegEnd();    // 0x4020EDEC
    ::kernel::gsRegBegin();  // 0x4020EDF4

    // 0x4020EE00 -- PRIM = 342 (0x156): sprite, TME, ABE, FST.
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 342);
    // 0x4020EE28 -- RGBAQ.  The constant half is built by lui 0x3F80 / dsll 16 / ori 0x0080 /
    // dsll 16 / ori 0x8080 = 0x3F80000000808080 (Q = 1.0f, R = G = B = 0x80, A = 0); the
    // argument is `dsll a1,a1,24`, which is the A byte.
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, (static_cast<int64_t>(vertexAlpha) << ::kernel::gsp1::RGBAQ_A_SHIFT) |
                                                 ((0x3F800000LL << ::kernel::gsp1::RGBAQ_Q_SHIFT) | 0x00808080LL));
    // 0x4020EE34 -- UV = 0 (a1 = daddu zero,zero in the delay slot).  feedbackBlur writes the
    // half-texel origin 0x00080008 here; this one writes zero.
    ::kernel::gsReg(::kernel::gsp1::R_UV, 0);
    // 0x4020EE64 -- XYZF2 top-left: X = ((2048-halfW)<<4)-8, Y = ((2048-halfH)<<4)-24,
    // Z/F all-ones.  The two biases are `addiu a1,a1,-8` / `addiu v0,v0,-24` at 0x4020EE50/54.
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                    static_cast<int64_t>(((2048 - halfW) << 4) - 8) |
                        (static_cast<int64_t>(((2048 - halfH) << 4) - 24) << ::kernel::gsp1::XYZ_Y_SHIFT) | zfMax);
    // 0x4020EE7C -- UV bottom-right: U = dispW<<4, V = dispH<<4 (no +8 here either).
    ::kernel::gsReg(::kernel::gsp1::R_UV, static_cast<int64_t>(dispW << 4) |
                                              (static_cast<int64_t>(dispH << 4) << ::kernel::gsp1::UV_V_SHIFT));
    // 0x4020EEA0 -- XYZF2 bottom-right: X = (halfW<<4)+32760, Y = (halfH<<4)+32744, Z/F
    // all-ones.  32760 = (2048<<4)-8 and 32744 = (2048<<4)-24, i.e. the same two biases.
    ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                    static_cast<int64_t>((halfW << 4) + 32760) |
                        (static_cast<int64_t>((halfH << 4) + 32744) << ::kernel::gsp1::XYZ_Y_SHIFT) | zfMax);

    ::kernel::gsRegEnd();    // 0x4020EEA8
    ::kernel::gsRegBegin();  // 0x4020EEB0

    // 0x4020EEC4 -- ALPHA_1 restored to (128 << 32) | 0x44  (A=0 B=1 C=0 D=1, FIX=128).
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    // 0x4020EED4 -- TEST_1 restored to 0x0005178D (lui 0x0005 + ori 0x178D).
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005178D);
    // 0x4020EEE0 -- PABE restored to 1.
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 1);

    ::kernel::gsRegEnd();       // 0x4020EEE8
    ::kernel::iosDlPopLayer();  // 0x4020EEF0 -- plain `jal`, then the epilogue
}

// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from INDEPENDENT pools, so the
// position of the two float parameters relative to the seven integer parameters is not decidable
// from this code, and the single call site cannot decide it either.  What the binary DOES fix:
// a0/a1/a2/a3/t0/t1/t2 are all read before written (0x4020F5D0..0x4020F608), SEVEN integer
// parameters, and so are f12/f13.  CHOICE: the seven integers in
// a0..t2 order first, then f12, f13.  TIE-BREAKER: the register order; cameraBlur, the only
// caller, matches it.
// Exact port of screenBlur (RETAIL MANAGER 0x4020F5C8)
// UPGRADED: mods -- screenBlur is hookable
inline void screenBlur(int32_t dlLayer, int32_t width, int32_t height, int32_t nPlanes, int32_t dx, int32_t dy,
                       int32_t intensity, float angle, float zoom) {
    AOM_MOD_HOOK(screenBlur, dlLayer, width, height, nPlanes, dx, dy, intensity, angle, zoom);
    const int32_t screenW = ::kernel::getDrawScreenWidth();   // 4020f63c/48 jal, s7
    const int32_t screenH = ::kernel::getDrawScreenHeight();  // 4020f644/5c jal, sp+240

    ::kernel::iosDlPushLayer(dlLayer);  // 4020f64c/58
    ::kernel::gsRegBegin();             // 4020f660

    // --- pass 1: render the draw buffer into the width x height work buffer ---
    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                    static_cast<int64_t>(::kernel::getFrameBufferSizeFBP())  // 4020f668/84
                        | (static_cast<int64_t>((width >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                           << ::kernel::gsp1::FRAME_FBW_SHIFT)                            // 4020f670/78/80
                        | (::kernel::gslm::PSMCT24 << ::kernel::gsp1::FRAME_PSM_SHIFT));  // 4020f674/88 FRAME_1
    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                    static_cast<int64_t>((2048 - width / 2) << 4)  // 4020f690..b8/c0
                        | (static_cast<int64_t>((2048 - height / 2) << 4)
                           << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));  // 4020f6b4/bc/c4/cc XYOFFSET_1
    ::kernel::gsReg(
        ::kernel::gsp1::R_SCISSOR_1,
        (static_cast<int64_t>(width - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT)           // 4020f6d0/d8
            | (static_cast<int64_t>(height - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));  // 4020f6e0/e4/ec SCISSOR_1
    ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);                                           // 4020f6f0..f8 FBA_1
    ::kernel::gsReg(::kernel::gsp1::R_TEXA, 0x0000008000000080LL);                         // 4020f6fc..70c TEXA
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);                                 // 4020f710..1c TEST_1
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                    (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                        (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // 4020f720..28 ALPHA_1
    ::kernel::gsReg(::kernel::gsp1::R_TEXFLUSH, 0);                                    // 4020f72c..34 TEXFLUSH
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);                                     // 4020f738..40 CLAMP_1
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);                                     // 4020f744..4c TEX1_1

    // 4020f750..7c8 — twelve int32 stack slots, the spriteTexFast argument block.
    // sp+0..12 x/y/w/h, sp+16..28 RGBA, sp+32..44 UV.
    int32_t sprXY[4];
    sprXY[0] = ((-width) / 2) << 4;   // 4020f750/58/60/80/a0 sp+0
    sprXY[1] = ((-height) / 2) << 4;  // 4020f754/64/6c/78/8c/9c sp+4
    sprXY[2] = width << 4;            // 4020f788 sp+8
    sprXY[3] = height << 4;           // 4020f798 sp+12
    int32_t sprRgba[4];
    std::memcpy(sprRgba,  // 4020f77c/84 ld, 4020f7b4/b8 sd
                reinterpret_cast<const void*>(&screenBlurRgba()), 16);
    int32_t sprUV[4];
    sprUV[0] = 4;             // 4020f794/c8 sp+32
    sprUV[1] = 4;             // 4020f7bc sp+36
    sprUV[2] = screenW << 4;  // 4020f7a4/c0 sp+40
    sprUV[3] = screenH << 4;  // 4020f770/90/c4 sp+44

    // 0xCC82 << 19 = PSM 1 | TW 9 (512) | TH 9 (512) | TCC 1 (s0, 4020f650/54).
    ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                    static_cast<int64_t>(::kernel::getDrawBufferAddressTBP())                     // 4020f7cc/f0
                        | (static_cast<int64_t>(screenW / 64) << ::kernel::gsp1::TEX0_TBW_SHIFT)  // 4020f7d4..ec
                        | (static_cast<int64_t>(0xCC82) << 19));                                  // 4020f7f8 TEX0_1
    ::kernel::spriteTexFast(sprXY[0], sprXY[1], sprXY[2], sprXY[3],                               // 4020f800..1c
                            0x00FFFFFF, sprUV, sprRgba, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);  // 4020f824..30 TEST_1
    ::kernel::gsReg(::kernel::gsp1::R_TEXFLUSH, 0);         // 4020f834..3c TEXFLUSH

    // 4020f840..8a4 — point TEX0_1 at the work buffer just rendered.  The width == 256 branch
    // hardcodes TBW = 4 and 0xC402 << 19 = PSM 1 | TW 8 (256) | TH 8 (256) | TCC 1.
    if (width == 256) {  // 4020f840/44
        ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                        static_cast<int64_t>(::kernel::getFrameBufferSizeTBP())  // 4020f84c/58
                            | (4 << ::kernel::gsp1::TEX0_TBW_SHIFT)              // 4020f854
                            | (static_cast<int64_t>(0xC402) << 19));             // 4020f85c..6c
    } else {
        ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                        static_cast<int64_t>(::kernel::getFrameBufferSizeTBP())                     // 4020f878/9c
                            | (static_cast<int64_t>(width / 64) << ::kernel::gsp1::TEX0_TBW_SHIFT)  // 4020f880..98
                            | (static_cast<int64_t>(0xCC82) << 19));                                // 4020f8a0/a4
    }

    // --- pass 2: composite N copies of the work buffer back over the draw buffer ---
    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                    static_cast<int64_t>(::kernel::getDrawBufferAddressFBP())  // 4020f8a8/c4
                        | (static_cast<int64_t>((screenW >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                           << ::kernel::gsp1::FRAME_FBW_SHIFT));  // 4020f8b0..cc FRAME_1
    int32_t alphaDiv = 1;                                         // 4020f8b8/c8 sp+244
    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                    static_cast<int64_t>((2048 - screenW / 2) << 4)  // 4020f8d8..904
                        | (static_cast<int64_t>((2048 - screenH / 2) << 4)
                           << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));  // 4020f908/10 XYOFFSET_1
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                    (static_cast<int64_t>(screenW - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT)  // 4020f914/1c
                        | (static_cast<int64_t>(screenH - 1)
                           << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));  // 4020f918/24/28/30 SCISSOR_1
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                    (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                        (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                        (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // 4020f934..3c ALPHA_1

    int32_t rgba[4];
    rgba[2] = 128;                                  // 4020f940/4c sp+8
    rgba[3] = intensity;                            // 4020f950 sp+12
    rgba[0] = 128;                                  // 4020f954 sp+0
    rgba[1] = 128;                                  // 4020f95c sp+4 (delay slot)
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);  // 4020f944/48/58 CLAMP_1

    if (nPlanes > 0) {                                      // 4020f960 blez s3 -> 4020fecc
        const float fPlanes = static_cast<float>(nPlanes);  // 4020f968/6c f28
        const float kOne = 1.0f;                            // 4020f970/74 f25  0x3F800000
        const float kHalf = 0.5f;                           // 4020f978/7c f24  0x3F000000
        const float k16 = 16.0f;                            // 4020f980/84 f27  0x41800000
        const float kAngleEpsPos = 0.01570796f;             // 4020fa60/64      0x3C80ADFB
        const float kAngleEpsNeg = -0.01570796f;            // 4020fa3c/40      0xBC80ADFB
        // 4020fbfc/00, 4020fc4c/50, 4020fe9c/a0: `addiu -1` + `dsll32 0` -- the constant
        // OR-ed into every XYZ2 write (GS Z = 0xFFFFFFFF).  Same idiom as feedbackBlur2 above.
        const int64_t xyzConst = static_cast<int64_t>(0xFFFFFFFF00000000ULL);

        for (int32_t i = 0; i < nPlanes; ++i) {               // 4020f988 .. 4020febc..c8
            alphaDiv = alphaDiv + 1;                          // 4020f988/98/b0 sp+244
            const int32_t alpha = 128 / alphaDiv;             // 4020f98c/a0/cc..e4 (div + break guard)
            const int32_t remain = nPlanes - i;               // 4020f990/a4 s0
            const float scale = ::vu0::ps2_div((zoom - kOne)  // 4020f994
                                                   * static_cast<float>(remain),  // 4020f9a8/ac/c0
                                               fPlanes)                           // 4020f9dc
                                + kOne;                                           // 4020f9e0 f21

            int32_t uvRect[4];
            uvRect[0] = 0;       // 4020f99c sp+48
            uvRect[1] = 0;       // 4020f9bc sp+52
            uvRect[2] = width;   // 4020f9c4 sp+56
            uvRect[3] = height;  // 4020f9b4/c8 sp+60

            // 4020f9e8 `blez v0` is a plain (non-likely) branch, so its delay slot at
            // 4020f9ec lands even when the branch is TAKEN: rgba[3] takes the new value first.
            rgba[3] = alpha;   // 4020f9ec sp+12 (delay slot)
            if (alpha <= 0) {  // 4020f9e8 blez -> 4020feb8
                continue;
            }
            // 0xFE00 << 46 = 0x3F80000000000000, i.e. RGBAQ.Q = 1.0f.
            ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                            static_cast<int64_t>(rgba[0])                                           // 4020fa04/14
                                | (static_cast<int64_t>(rgba[1]) << ::kernel::gsp1::RGBAQ_G_SHIFT)  // 4020f9fc/0c/18
                                | (static_cast<int64_t>(rgba[2]) << ::kernel::gsp1::RGBAQ_B_SHIFT)  // 4020f9f0/08/18
                                | (static_cast<int64_t>(rgba[3]) << ::kernel::gsp1::RGBAQ_A_SHIFT)  // 4020fa10/20/28
                                | (0x3F800000LL << ::kernel::gsp1::RGBAQ_Q_SHIFT));                 // 4020f9f4/f8 RGBAQ

            // 4020fa2c..74 — |angle| < pi/200 selects the unrotated SPRITE path.
            bool axisAligned;
            if (angle < 0.0f) {                        // 4020fa2c/30/34
                axisAligned = (kAngleEpsNeg < angle);  // 4020fa44/48/4c
            } else {
                axisAligned = (angle < kAngleEpsPos);  // 4020fa68/6c/70
            }

            // Shared by both shapes: the per-plane displacement, in integer pixels.
            const int32_t offX = (dx * remain) / nPlanes;  // 4020fa98/b4/c4  (mult1/div/mflo)
            const int32_t offY = (dy * remain) / nPlanes;  // 4020fa90/b0/c0  (mult/div1/mflo1)

            if (axisAligned) {
                const float fw = static_cast<float>(screenW) * scale;    // 4020fa88/8c/aac
                const float fh = static_cast<float>(screenH) * scale;    // 4020fa7c/80/aa0
                const float x0 = static_cast<float>(offX) - fw * kHalf;  // 4020fabc/d0/d4/dc
                const float y0 = static_cast<float>(offY) - fh * kHalf;  // 4020fab8/c8/cc/d8
                const float x1 = x0 + fw;                                // 4020fae4
                const float y1 = y0 + fh;                                // 4020fae0

                // 4020fb0c..be0 — GS 12.4 fixed point: (int)v << 4, plus the fraction scaled by
                // 16 and truncated, plus the 2048-pixel XYOFFSET bias 0x8000.
                const int32_t X0 = (static_cast<int32_t>(x0) << 4) +
                                   static_cast<int32_t>((x0 - static_cast<float>(static_cast<int32_t>(x0))) * k16) +
                                   0x8000;
                const int32_t Y0 = (static_cast<int32_t>(y0) << 4) +
                                   static_cast<int32_t>((y0 - static_cast<float>(static_cast<int32_t>(y0))) * k16) +
                                   0x8000;
                const int32_t X1 = (static_cast<int32_t>(x1) << 4) +
                                   static_cast<int32_t>((x1 - static_cast<float>(static_cast<int32_t>(x1))) * k16) +
                                   0x8000;
                const int32_t Y1 = (static_cast<int32_t>(y1) << 4) +
                                   static_cast<int32_t>((y1 - static_cast<float>(static_cast<int32_t>(y1))) * k16) +
                                   0x8000;

                ::kernel::gsReg(::kernel::gsp1::R_PRIM, 342);  // 4020fa94/9c/af4 PRIM
                ::kernel::gsReg(::kernel::gsp1::R_UV,
                                static_cast<int64_t>((uvRect[0] << 4) + 8)  // 4020fb34..84
                                    | (static_cast<int64_t>((uvRect[1] << 4) + 8)
                                       << ::kernel::gsp1::UV_V_SHIFT));  // 4020fb28..94/bf0 UV
                ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                                static_cast<int64_t>(X0)                                         // 4020fc04/10
                                    | (static_cast<int64_t>(Y0) << ::kernel::gsp1::XYZ_Y_SHIFT)  // 4020fbf8/0c
                                    | xyzConst);                                                 // 4020fbfc/00/18 XYZ2
                ::kernel::gsReg(::kernel::gsp1::R_UV,
                                static_cast<int64_t>((uvRect[2] << 4) + 8)  // 4020fc24/2c/34
                                    | (static_cast<int64_t>((uvRect[3] << 4) + 8)
                                       << ::kernel::gsp1::UV_V_SHIFT));  // 4020fc20/28/30/38/40 UV
                ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                                static_cast<int64_t>(X1)                                         // 4020fc54/5c
                                    | (static_cast<int64_t>(Y1) << ::kernel::gsp1::XYZ_Y_SHIFT)  // 4020fc48/58
                                    | xyzConst);                                                 // 4020fc4c/50/64 XYZ2
                continue;                                                                        // 4020fc68 -> 4020febc
            }

            // 4020fc70..feb4 — the rotated shape.
            const float negHalfW = static_cast<float>(-screenW) * scale * kHalf;  // 4020fc8c/94/98/c8/cf8
            const float posHalfW = static_cast<float>(screenW) * scale * kHalf;   // 4020fcb8/bc/e0/d08
            const float negHalfH = static_cast<float>(-screenH) * scale * kHalf;  // 4020fc90/9c/a0/d0/d00
            const float posHalfH = static_cast<float>(screenH) * scale * kHalf;   // 4020fcac/b0/d8/d10
            const float rot = ::vu0::ps2_div(-angle                               // 4020fc7c
                                                 * static_cast<float>(remain),    // 4020fc70/74/cc0
                                             fPlanes);                            // 4020fcf0 f20
            const float fOffX = static_cast<float>(offX);                         // 4020fd50/5c/60 f22
            const float fOffY = static_cast<float>(offY);                         // 4020fd4c/54/58 f21

            // 4020fccc..d40 — four corners at sp+160/176/192/208, each {x, y, 0, 1}.
            float corner[4][4] = {
                {negHalfW, negHalfH, 0.0f, kOne},  // 4020fd1c/24, cc/d4
                {posHalfW, negHalfH, 0.0f, kOne},  // 4020fd30/2c, dc/e4
                {negHalfW, posHalfH, 0.0f, kOne},  // 4020fd34/38, f4/fc
                {posHalfW, posHalfH, 0.0f, kOne},  // 4020fd3c/40, d04/0c
            };

            ::kernel::gsReg(::kernel::gsp1::R_PRIM, 340);  // 4020fca4/c4/d64 PRIM
            ::kernel::Mat4 rotM;
            ::kernel::iosRotMatrixZ(rotM, rot);  // 4020fd6c..78, matrix at sp+96

            for (int32_t k = 0; k < 4; ++k) {  // 4020fd88 .. 4020feac/b0
                // 4020fd88..dac — VU0 mat4 x vec4, all four lanes.
                const float cx = corner[k][0];
                const float cy = corner[k][1];
                const float cz = corner[k][2];
                const float cw = corner[k][3];
                const float ox = rotM.m[0][0] * cx + rotM.m[1][0] * cy + rotM.m[2][0] * cz + rotM.m[3][0] * cw;
                const float oy = rotM.m[0][1] * cx + rotM.m[1][1] * cy + rotM.m[2][1] * cz + rotM.m[3][1] * cw;
                const float oz = rotM.m[0][2] * cx + rotM.m[1][2] * cy + rotM.m[2][2] * cz + rotM.m[3][2] * cw;
                const float ow = rotM.m[0][3] * cx + rotM.m[1][3] * cy + rotM.m[2][3] * cz + rotM.m[3][3] * cw;
                corner[k][0] = ox;  // 4020fdac sqc2
                corner[k][1] = oy;
                corner[k][2] = oz;
                corner[k][3] = ow;

                corner[k][0] = corner[k][0] + fOffX;  // 4020fdb4/c4/e4
                corner[k][1] = corner[k][1] + fOffY;  // 4020fdbc/cc/ec

                const int32_t u = uvRect[(k % 2) * 2 + 0];  // 4020fdd0/d4/e0/f0/fc
                const int32_t v = uvRect[(k / 2) * 2 + 1];  // 4020fdb8/c0/c8/dc/e8/f8
                ::kernel::gsReg(
                    ::kernel::gsp1::R_UV,
                    static_cast<int64_t>((u << 4) + 8)                                          // 4020fe04/0c
                        | (static_cast<int64_t>((v << 4) + 8) << ::kernel::gsp1::UV_V_SHIFT));  // 4020fe00/08/10/18 UV

                const float px = corner[k][0];                     // 4020fe1c
                const int32_t X = (static_cast<int32_t>(px) << 4)  // 4020fe24..34
                                  + static_cast<int32_t>((px - static_cast<float>(static_cast<int32_t>(px))) * k16) +
                                  0x8000;                          // 4020fd28/fe4c
                const float py = corner[k][1];                     // 4020fe58
                const int32_t Y = (static_cast<int32_t>(py) << 4)  // 4020fe60..70
                                  + static_cast<int32_t>((py - static_cast<float>(static_cast<int32_t>(py))) * k16) +
                                  0x8000;  // 4020fe88
                ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                                static_cast<int64_t>(X)                                         // 4020fe50/54
                                    | (static_cast<int64_t>(Y) << ::kernel::gsp1::XYZ_Y_SHIFT)  // 4020fe8c/94/98
                                    | xyzConst);                                                // 4020fe9c/a0/a8 XYZ2
            }
        }
    }

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005000D);  // 4020fecc..d8 TEST_1
    ::kernel::gsRegEnd();                                   // 4020fedc
    ::kernel::iosSetRootDC();                               // 4020fee4
    ::kernel::iosDlPopLayer();                              // 4020feec
}

// Exact port of cameraBlur (RETAIL MANAGER 0x4020FFD0)
// 86 COP2.
// UPGRADED: mods -- cameraBlur is hookable
// BUILD: RETAIL, read from isos/retail/MANAGER_relocated.bin at base 0x40200000.  EXTENT from the
// UNRECOVERABLE: PS2 EABI draws GPR and FP arguments from independent pools, so the position of
// the int parameter relative to the float parameter is not decidable — `f(int,float)` and
// `f(float,int)` compile to byte-identical PS2 code, and the single call site cannot decide it
// either.  What IS fixed: a0 is read at 0x4020FFE0 (`daddu s7,a0,zero`) and f12 at 0x4020FFEC
// (`mov.s f24,f12`), and there is no a1/f13.  CHOICE: int first.  TIE-BREAKER: the register order;
// graphFrameFinish, the one caller, matches it.
inline void cameraBlur(int32_t forceUpdate, float blurRequest) {
    AOM_MOD_HOOK(cameraBlur, forceUpdate, blurRequest);
    using namespace vu0;

    // sect13 objects — see HOST STORAGE above for why (b) is preview and (c) is retail.
    uint8_t* const snapshot =
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::manager::cameraBlurSnapshot));
    float* const savedLookAt = cameraBlurSavedLookAt();
    float* const intensity = &cameraBlurIntensity();
    // sect6+0x688 / preview RENDER_STATE_BASE+0x4e4 — the one cell in the block with no accessor.
    float* const blurDist = &blurDistArray();

    const int32_t screenW = ::kernel::getDrawScreenWidth();   // 40210014 jal, s5
    const int32_t screenH = ::kernel::getDrawScreenHeight();  // 4021001c jal, s6
    const int32_t workDim = (*getBlurWorkSize() << 8) + 256;  // 4021002c/34/3c  s8

    if (forceUpdate != 0 || blurRequest != 0.0f) {
        const uint8_t* ctx = reinterpret_cast<const uint8_t*>(iosgluGetCameraContext());  // 4021004c jal
        for (int32_t off = 0; off != 1696; off += 32) {                                   // 4021005c..8c ld/sd x4
            std::memcpy(snapshot + off, ctx + off, 32);
        }
    }

    if (*getCameraBlurSw() == 0) {  // 40210094/98  sect6+0x674
        for (int32_t i = 7; i >= 0; --i)
            intensity[i] = 0.0f;  // 402100a0..c8
        float reset[4];
        gluGetLookAtPosition(reset, *blurDist);  // 402100d0/d8 -> 4021024c jal
        std::memcpy(savedLookAt, reset, 16);     // 40210258/64  lq/sq
        return;                                  // 40210260 -> epilogue
    }

    if (*blurDist != *getBlurZBase()) {  // 402100e8/ec/f0/f4  sect6+0x68c
        *blurDist = *getBlurZBase();     // 402100fc
        for (int32_t i = 7; i >= 0; --i)
            intensity[i] = 0.0f;  // 40210100..28
        float reset[4];
        gluGetLookAtPosition(reset, *blurDist);  // 40210130 -> 4021024c jal
        std::memcpy(savedLookAt, reset, 16);
        return;
    }

    float lookAt[4];                          // sp+0
    gluGetLookAtPosition(lookAt, *blurDist);  // 40210138 jal, a0 = sp

    // 4021014c..210 — |snapshot+0x140 - snapshot+0x170| against the camera-move threshold.
    const float ctxMove = std::fabs(length3(vsub(load(snapshot + 0x140), load(snapshot + 0x170))));
    if (*getBlurCamMoveThreshold() < ctxMove) {  // 402101bc/c0/c4, 40210208/0c/10
        for (int32_t i = 7; i >= 0; --i)
            intensity[i] = 0.0f;  // 4021021c..40
        float reset[4];
        gluGetLookAtPosition(reset, *blurDist);  // 40210244 -> 4021024c jal
        std::memcpy(savedLookAt, reset, 16);
        return;
    }

    // 40210268..308 — |camera position - previous look-at|.
    const float prevDist = std::fabs(length3(vsub(load(snapshot + 0x140), load(savedLookAt))));
    const float radiusPrev = GetBlurRadius(snapshot, prevDist, 1.0f);  // 40210320 jal, f13 = 1.0

    // 40210330..7c — project the previous look-at through the Mat4 at snapshot+0x660 and
    // perspective-divide it IN PLACE.  The vmulbc is xyz-masked, so w survives the divide.
    {
        vec4f v = load(savedLookAt);  // 40210334
        vec4f r = mat4_mul_vec4(load(snapshot + 0x660), load(snapshot + 0x670), load(snapshot + 0x680),
                                load(snapshot + 0x690), v);
        store(savedLookAt, r);                               // 40210358
        const float invW = ::vu0::ps2_div(1.0f, r.w);        // 4021035c/68 f20/f0
        vec4f s = load(savedLookAt);                         // 40210370
        s = vmulbc_xyz_x(s, vec4f{invW, 0.0f, 0.0f, 0.0f});  // 40210374/78 qmtc2+vmulbc
        store(savedLookAt, s);                               // 4021037c
    }
    const int32_t dy = -static_cast<int32_t>(savedLookAt[1] - 2048.0f);  // 40210380/94/9c/a0/ac s3
    const int32_t dx = -static_cast<int32_t>(savedLookAt[0] - 2048.0f);  // 40210390/98/a4/a8/b0 s2

    // 402103b4..450 — |camera position - the look-at just computed|.
    const float curDist = std::fabs(length3(vsub(load(snapshot + 0x140), load(lookAt))));
    const float radiusCur = GetBlurRadius(snapshot, curDist, 1.0f);  // 40210464 jal

    float zoom = ::vu0::ps2_div(radiusCur, radiusPrev);  // 40210478 div.s f22
    zoom = 1.0f + (zoom - 1.0f) * (*getBlurXYZRatio());  // 4021047c/8c/90/94
    if (zoom < 0.79999995f)
        zoom = 0.79999995f;  // 40210498..a0  3f4ccccc
    if (1.1999999f < zoom)
        zoom = 1.1999999f;  // 402104b0..b8  3f999999

    std::memcpy(savedLookAt, lookAt, 16);  // 402104bc/cc lq/sq

    // 402104d4..510 — snapshot+0x160 through the Mat4 at snapshot+0x1A0, then atan2(y,x) - pi/2.
    float scr0[4];  // sp+16
    store(scr0, mat4_mul_vec4(load(snapshot + 0x1A0), load(snapshot + 0x1B0), load(snapshot + 0x1C0),
                              load(snapshot + 0x1D0), load(snapshot + 0x160)));
    const float ang0 = ::kernel::iosGetATan2fExact(scr0[1], scr0[0]) - 1.5707963f;  // f21

    // 40210520..50 — snapshot+0x190 through the SAME Mat4.
    float scr1[4];  // sp+32
    store(scr1, mat4_mul_vec4(load(snapshot + 0x1A0), load(snapshot + 0x1B0), load(snapshot + 0x1C0),
                              load(snapshot + 0x1D0), load(snapshot + 0x190)));
    const float ang1 = ::kernel::iosGetATan2fExact(scr1[1], scr1[0]) - 1.5707963f;

    const float angle = ang0 - ang1;  // 4021059c sub.s f12

    // 40210554..5b0 — the screen-space displacement metric and its two thresholds.
    const int32_t sq = dx * dx + dy * dy;  // 4021055c/68/8c mult+addu
    float minT = *getBlurMinThreshold();
    minT = minT * minT * 3.0f;  // 40210570/7c/84/a8  f3
    float maxT = *getBlurMaxThreshold();
    maxT = maxT * maxT * 3.0f;                                  // 40210574/90/a4      f1
    float widen = static_cast<float>(screenW) * (zoom - 1.0f);  // 40210558/60/64/88
    widen = widen * widen;                                      // 402105a0
    const float metric = static_cast<float>(sq) + widen;        // 40210594/98/b0

    float frac;                                // f1
    if (dx == 0 && dy == 0 && zoom == 0.0f) {  // 402105ac/b4/bc/c0/c4
        frac = 0.0f;
    } else if (screenW / 2 < (dx < 0 ? -dx : dx)) {  // 402105cc..e8
        frac = 0.0f;
    } else if (screenH / 2 < (dy < 0 ? -dy : dy)) {  // 402105ec..608
        frac = 0.0f;
    } else if (metric < minT) {                                 // 40210610/14
        frac = 0.0f;                                            // 4021061c
    } else if (metric < maxT) {                                 // 40210628/2c
        frac = ::vu0::ps2_div((metric - minT), (maxT - minT));  // 40210634/38/44
    } else {
        frac = 1.0f;  // 40210650/54
    }

    // 40210658..74 — push a new sample when either gate is live.
    const bool push = (blurRequest > 0.0f) || (forceUpdate != 0);

    // 40210678..b8 — shift the 8-entry history down one slot and sum it.  When `push` is false
    // the beql's delay slot nullifies the shift and only the sum runs.
    float sum = 0.0f;                   // f2
    for (int32_t i = 0; i <= 6; ++i) {  // a0 = 6 .. 0
        if (push)
            intensity[i] = intensity[i + 1];  // 40210690/94
        sum += intensity[i];                  // 402106a8
    }
    if (push) {
        sum += frac;          // 402106b4
        intensity[7] = frac;  // 402106b8
    }

    const float shutter = *getBlurShutterSpeed();  // 402106c8 sect6+0x698
    const float weight = sum * 0.125f;             // 402106c0/c4/d8 3e000000
    if (weight <= shutter * 0.005f)
        return;  // 402106cc..e4 3ba3d70a

    const float scale = weight * shutter;  // 402106f4  f0
    // 40210724/2c/34 movz: blurAlsoChara == 0 selects layer 4, otherwise 23.
    const int32_t dlLayer = (*getBlurAlsoChara() == 0) ? 4 : 23;      // 4021070c sect6+0x678
    screenBlur(dlLayer,                                               // a0
               workDim,                                               // a1 = s8
               workDim,                                               // a2 = a1 (40210754)
               *getNBlurPlanes(),                                     // a3, 4021071c sect6+0x680
               static_cast<int32_t>(static_cast<float>(dx) * scale),  // t0, 40210704/08/28/4c/50
               static_cast<int32_t>(static_cast<float>(dy) * scale),  // t1, 402106f8/fc/20/40/44
               // sect6+0x684 is an INT cell — the binary uses `lw`, and fs_effect_apply.cpp writes
               // it with SI(); only the accessor's return TYPE says float.
               *reinterpret_cast<const int32_t*>(getBlurIntensity()),  // t2, 4021073c
               angle * scale,                                          // f12, 40210738
               (zoom - 1.0f) * scale + 1.0f);                          // f13, 40210710/30/5c
}

// --- Composite frame functions (called from cooperative tasks) ---

// Exact port of graphFrameFinish (RETAIL MANAGER 0x40214720)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40213930 -- waterRefractionEnd, feedbackBlur2 and cameraBlur(1, frame delta)
// UPGRADED: motion_blur -- 0 skips feedbackBlur2 and runs cameraBlurClearIntensityArray in place of cameraBlur
// UPGRADED: coop -- on P2's split frame, runs in P2's camera context with P2's glare easing and camera blur state
// UPGRADED: mods -- graphFrameFinish is hookable
inline void graphFrameFinish() {
    AOM_MOD_HOOK(graphFrameFinish);
    const ::kernel::platform::coop::PostFxScope coopPostFx;
    int32_t* const graphReady = &::graphReady();
    int32_t* const fsEffect = &fullScreenEffect();
    int32_t* const fsEffectLock = &fullScreenEffectLock();
    int32_t* const mblur = &mBlur();
    int32_t* const brightness = &::brightness();
    // The cell getFogMode returns.
    int32_t* const fogMode = reinterpret_cast<int32_t*>(fogTargetParams());
    // The frame delta graphFrameInit stores.
    const float* const frameDelta = &graphFrameDelta();

    if (*graphReady == 0)
        return;

    if (*fsEffect != 0 && *fsEffectLock == 0) {
        bossDeathEffectEnd();
        solarFlare();
        reflectionEnd();
        refractionEnd();
        waterRefractionEnd();
        shadowDraw();
        bgEnd();

        if (*fogMode != 0) {
            zFog();
        }

        const bool motionBlur = ::kernel::platform::motionBlurOn();
        const int32_t b = *mblur;
        if (b > 0) {
            // f12 = 1.0 and f13 = 0.5 are staged too; feedbackBlur2 writes both before reading them.
            if (motionBlur)
                feedbackBlur2(b);
        } else if (b < 0) {
            *mblur = -b;
        }

        if (motionBlur)
            cameraBlur(1, *frameDelta);
        else
            cameraBlurClearIntensityArray();

        screenBrightness(*brightness);

        drawFrontFog();
    }

    ::kernel::iosDlPushLayer(23);
    ::kernel::iosSetRootDC();
    ::kernel::iosDlPopLayer();
    ::kernel::iosDlPushLayer(20);
    ::kernel::iosSetRootDC();
    ::kernel::iosDlPopLayer();
}

// --- Called from cooperative tasks ---

void windowSetZLayer(int32_t windowObjPtr, int32_t zIndex);

// Forward declaration: canonical in particle/ptclman_build_mat_packet.h (returns void*)
void* ptclDisplayListGet(int32_t index);

// Exact port of solarFlareBloomLadder (RETAIL MANAGER 0x40223248), unnamed FUN_40221268 — solarFlare arm A.
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40221268 -- records from the draw buffer and getFrameBufferSize, not 3*w*h
// UPGRADED: mods -- solarFlareBloomLadder is hookable
inline void solarFlareBloomLadder() {
    AOM_MOD_HOOK(solarFlareBloomLadder);
    // Built at sp+176, then copied to sp+0 (5 x 32-byte ld/sd plus one 8-byte unaligned
    // tail = 168 bytes).  Each size is re-read per use, as the binary does.
    auto fbs11 = [] {  // (frame-buffer size >> 11) + (w * h >> 11)
        const int32_t f = ::kernel::getFrameBufferSize();
        const int32_t w = ::kernel::getDrawScreenWidth();
        const int32_t h = ::kernel::getDrawScreenHeight();
        return (f >> 11) + ((w * h) >> 11);
    };
    auto fbs6 = [] {  // (frame-buffer size >> 6) + (w * h >> 6)
        const int32_t f = ::kernel::getFrameBufferSize();
        const int32_t w = ::kernel::getDrawScreenWidth();
        const int32_t h = ::kernel::getDrawScreenHeight();
        return (f >> 6) + ((w * h) >> 6);
    };
    int32_t src[42];
    src[0] = 0;
    src[1] = ::kernel::getDrawBufferAddressFBP();
    src[2] = ::kernel::getDrawBufferAddressTBP();
    src[3] = 9;
    src[4] = 9;
    src[5] = ::kernel::getDrawScreenWidth();
    src[6] = ::kernel::getDrawScreenHeight();
    src[7] = 0;
    src[8] = ::kernel::getFrameBufferSize() >> 11;
    src[9] = ::kernel::getFrameBufferSize() >> 6;
    src[10] = 9;
    src[11] = 9;
    src[12] = ::kernel::getDrawScreenWidth();
    src[13] = ::kernel::getDrawScreenHeight();
    src[14] = 0;
    src[15] = fbs11();
    src[16] = fbs6();
    src[17] = 8;
    src[18] = 8;
    src[19] = 256;
    src[20] = 256;
    src[21] = 0;
    src[22] = fbs11() + 32;
    src[23] = fbs6() + 1024;
    src[24] = 7;
    src[25] = 7;
    src[26] = 128;
    src[27] = 128;
    src[28] = 0;
    src[29] = fbs11() + 40;
    src[30] = fbs6() + 1280;
    src[31] = 6;
    src[32] = 6;
    src[33] = 64;
    src[34] = 64;
    src[35] = 0;
    src[36] = 510;
    src[37] = 16320;
    src[38] = 6;
    src[39] = 6;
    src[40] = 64;
    src[41] = 64;

    int32_t desc[42];
    for (int32_t i = 0; i < 42; ++i) {
        desc[i] = src[i];
    }

    {
        const int32_t t = solarFlareColorR();
        int32_t* const s = &solarFlareFinalRGBA();
        int32_t v = *s;
        if (t != v) {
            const int32_t d = t - v;
            const int32_t q = d / 12;
            v += (q != 0) ? q : ((d < 0) ? -1 : (d > 0 ? 1 : 0));
        }
        *s = v;
    }
    {
        const int32_t t = solarFlareColorG();
        int32_t* const s = &solarFlareFinalG();
        int32_t v = *s;
        if (t != v) {
            const int32_t d = t - v;
            const int32_t q = d / 12;
            v += (q != 0) ? q : ((d < 0) ? -1 : (d > 0 ? 1 : 0));
        }
        *s = v;
    }
    {
        const int32_t t = solarFlareColorB();
        int32_t* const s = &solarFlareFinalB();
        int32_t v = *s;
        if (t != v) {
            const int32_t d = t - v;
            const int32_t q = d / 12;
            v += (q != 0) ? q : ((d < 0) ? -1 : (d > 0 ? 1 : 0));
        }
        *s = v;
    }
    {
        const int32_t t = solarGlowLevel();
        int32_t* const s = &solarFlareFinalAlpha();
        int32_t v = *s;
        if (t != v) {
            const int32_t d = t - v;
            const int32_t q = d / 12;
            v += (q != 0) ? q : ((d < 0) ? -1 : (d > 0 ? 1 : 0));
        }
        *s = v;
    }
    {
        const int32_t t = solarFlareSolarLevel();
        int32_t* const s = &solarFlareGhostAlpha();
        int32_t v = *s;
        if (t != v) {
            const int32_t d = t - v;
            const int32_t q = d / 12;
            v += (q != 0) ? q : ((d < 0) ? -1 : (d > 0 ? 1 : 0));
        }
        *s = v;
    }
    {
        const int32_t t = solarFlareBlur();
        int32_t* const s = &solarFlareFeedbackAlpha();
        int32_t v = *s;
        if (t != v) {
            const int32_t d = t - v;
            const int32_t q = d / 12;
            v += (q != 0) ? q : ((d < 0) ? -1 : (d > 0 ? 1 : 0));
        }
        *s = v;
    }

    const int32_t* const fbOfs = FBOfs();  // FBOfs
    const int32_t* const clearRGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::solarFlareClearRGBA));
    const int32_t* const clearRGBA2 =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::solarFlareClearRGBA2));
    const int32_t* const blitRGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::solarFlareBlitRGBA));
    const int32_t* const tap16RGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::solarFlareTap16RGBA));
    const int32_t* const tap32RGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::solarFlareTap32RGBA));
    const int32_t* const tap48RGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::solarFlareTap48RGBA));
    const int32_t* const feedbackRGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::solarFlareFeedbackRGBA));
    const int32_t* const finalRGBA = &solarFlareFinalRGBA();
    const int64_t kTexTCC = static_cast<int64_t>(0x8000) << 19;

    ::kernel::iosDlPushLayer(20);
    ::kernel::gsRegBegin();

    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_FBA_1, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEXA, (static_cast<int64_t>(128) << ::kernel::gsp1::TEXA_TA1_SHIFT) | 0x0080);
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);
    ::kernel::gsReg(::kernel::gsp1::R_PABE, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);

    // ---- clear rec1 twice, with different TEST_1 and different z ---------------------------
    ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                    static_cast<int64_t>(desc[8]) |
                        (static_cast<int64_t>((desc[12] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                         << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                        (static_cast<int64_t>(desc[7] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                    static_cast<int64_t>((2048 - desc[12] / 2) << 4) |
                        (static_cast<int64_t>((2048 - desc[13] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                    (static_cast<int64_t>(desc[12] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                        (static_cast<int64_t>(desc[13] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
    if (clearRGBA != nullptr) {
        ::kernel::spriteNoTexFast((-desc[12]) << 3, (-desc[13]) << 3, desc[12] << 4, desc[13] << 4, 0x00FFFFFF,
                                  clearRGBA, 0);
    }

    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00051001);
    {
        const int32_t z = solarFlarePanelZ() + 1;
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(desc[8]) |
                            (static_cast<int64_t>((desc[12] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                            (static_cast<int64_t>(desc[7] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                        static_cast<int64_t>((2048 - desc[12] / 2) << 4) |
                            (static_cast<int64_t>((2048 - desc[13] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(desc[12] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(desc[13] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
        if (clearRGBA2 != nullptr) {
            ::kernel::spriteNoTexFast((-desc[12]) << 3, (-desc[13]) << 3, desc[12] << 4, desc[13] << 4, z, clearRGBA2,
                                      0);
        }
    }
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);

    // ---- down-ladder: rec1 -> rec2 -> rec3 -> rec4, each step clearing its destination -----
    // Three unrolled copies in the binary; they differ
    // only in the record base, so the loop is the same code with the same operand order.
    for (int32_t step = 0; step < 3; ++step) {
        const int32_t s = 7 * (step + 1);  // source record base
        const int32_t d = s + 7;           // destination record base
        const int32_t uv[4] = {fbOfs[0], fbOfs[1], desc[s + 5] << 4, desc[s + 6] << 4};
        const int32_t dst[4] = {fbOfs[0] - (desc[d + 5] << 3), fbOfs[1] - (desc[d + 6] << 3), desc[d + 5] << 4,
                                desc[d + 6] << 4};
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(desc[d + 1]) |
                            (static_cast<int64_t>((desc[d + 5] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                            (static_cast<int64_t>(desc[d + 0] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, static_cast<int64_t>((2048 - desc[d + 5] / 2) << 4) |
                                                          (static_cast<int64_t>((2048 - desc[d + 6] / 2) << 4)
                                                           << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(desc[d + 5] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(desc[d + 6] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
        if (clearRGBA != nullptr) {
            ::kernel::spriteNoTexFast((-desc[d + 5]) << 3, (-desc[d + 6]) << 3, desc[d + 5] << 4, desc[d + 6] << 4,
                                      0x00FFFFFF, clearRGBA, 0);
        }
        ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                        static_cast<int64_t>(desc[s + 2]) | kTexTCC |
                            (static_cast<int64_t>(desc[s + 0]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                            (static_cast<int64_t>(desc[s + 3]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                            (static_cast<int64_t>(desc[s + 4]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                            (static_cast<int64_t>(desc[s + 5] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
        ::kernel::spriteTexFast(dst[0], dst[1], dst[2], dst[3], 0x00FFFFFF, uv, blitRGBA, 0);
    }

    // ---- temporal feedback + 64x64 cross blur, gated on the smoothed blur alpha ------------
    if (solarFlareFeedbackAlpha() != 0) {
        const int32_t uv4[4] = {0, 0, desc[40] << 4, desc[41] << 4};  // rec5 texels
        const int32_t dst4[4] = {-(desc[33] << 3), -(desc[34] << 3),  // rec4 rect
                                 desc[33] << 4, desc[34] << 4};
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(desc[29]) |
                            (static_cast<int64_t>((desc[33] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                        static_cast<int64_t>((2048 - desc[33] / 2) << 4) |
                            (static_cast<int64_t>((2048 - desc[34] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(desc[33] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(desc[34] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                        static_cast<int64_t>(desc[37]) | kTexTCC |
                            (::kernel::gslm::PSMCT24 << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                            (static_cast<int64_t>(desc[38]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                            (static_cast<int64_t>(desc[39]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                            (static_cast<int64_t>(desc[40] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
        ::kernel::spriteTexFast(dst4[0], dst4[1], dst4[2], dst4[3], 0x00FFFFFF, uv4, feedbackRGBA, 1);

        const int32_t uv5[4] = {fbOfs[0], fbOfs[1], desc[33] << 4, desc[34] << 4};
        const int32_t dst5[4] = {fbOfs[0] - (desc[40] << 3), fbOfs[1] - (desc[41] << 3), desc[40] << 4, desc[41] << 4};
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(desc[36]) |
                            (static_cast<int64_t>((desc[40] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                            (static_cast<int64_t>(desc[35] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                        static_cast<int64_t>((2048 - desc[40] / 2) << 4) |
                            (static_cast<int64_t>((2048 - desc[41] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(desc[40] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(desc[41] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
        if (clearRGBA != nullptr) {
            ::kernel::spriteNoTexFast((-desc[40]) << 3, (-desc[41]) << 3, desc[40] << 4, desc[41] << 4, 0x00FFFFFF,
                                      clearRGBA, 0);
        }
        ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                        static_cast<int64_t>(desc[30]) | kTexTCC |
                            (static_cast<int64_t>(desc[28]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                            (static_cast<int64_t>(desc[31]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                            (static_cast<int64_t>(desc[32]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                            (static_cast<int64_t>(desc[33] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
        ::kernel::spriteTexFast(dst5[0], dst5[1], dst5[2], dst5[3], 0x00FFFFFF, uv5, blitRGBA, 0);

        // twelve cross taps: +-16 / +-32 / +-48 texels, x then y, each with its own colour
        ::kernel::spriteTexFast(dst4[0] - 16, dst4[1], dst4[2], dst4[3], 0x00FFFFFF, uv4, tap16RGBA, 1);
        ::kernel::spriteTexFast(dst4[0] + 16, dst4[1], dst4[2], dst4[3], 0x00FFFFFF, uv4, tap16RGBA, 1);
        ::kernel::spriteTexFast(dst4[0], dst4[1] - 16, dst4[2], dst4[3], 0x00FFFFFF, uv4, tap16RGBA, 1);
        ::kernel::spriteTexFast(dst4[0], dst4[1] + 16, dst4[2], dst4[3], 0x00FFFFFF, uv4, tap16RGBA, 1);
        ::kernel::spriteTexFast(dst4[0] - 32, dst4[1], dst4[2], dst4[3], 0x00FFFFFF, uv4, tap32RGBA, 1);
        ::kernel::spriteTexFast(dst4[0] + 32, dst4[1], dst4[2], dst4[3], 0x00FFFFFF, uv4, tap32RGBA, 1);
        ::kernel::spriteTexFast(dst4[0], dst4[1] - 32, dst4[2], dst4[3], 0x00FFFFFF, uv4, tap32RGBA, 1);
        ::kernel::spriteTexFast(dst4[0], dst4[1] + 32, dst4[2], dst4[3], 0x00FFFFFF, uv4, tap32RGBA, 1);
        ::kernel::spriteTexFast(dst4[0] - 48, dst4[1], dst4[2], dst4[3], 0x00FFFFFF, uv4, tap48RGBA, 1);
        ::kernel::spriteTexFast(dst4[0] + 48, dst4[1], dst4[2], dst4[3], 0x00FFFFFF, uv4, tap48RGBA, 1);
        ::kernel::spriteTexFast(dst4[0], dst4[1] - 48, dst4[2], dst4[3], 0x00FFFFFF, uv4, tap48RGBA, 1);
        ::kernel::spriteTexFast(dst4[0], dst4[1] + 48, dst4[2], dst4[3], 0x00FFFFFF, uv4, tap48RGBA, 1);
    }

    // ---- up-ladder: rec4 -> rec3 (12 more cross taps), then rec3 -> rec2 -------------------
    // These two steps jitter by FBOfs[2]/FBOfs[3], where the down-ladder used FBOfs[0]/[1].
    {
        const int32_t uv6[4] = {0, 0, desc[33] << 4, desc[34] << 4};
        const int32_t dst6[4] = {-(desc[26] << 3), -(desc[27] << 3), desc[26] << 4, desc[27] << 4};
        const int32_t uv7[4] = {fbOfs[2], fbOfs[3], desc[33] << 4, desc[34] << 4};
        const int32_t dst7[4] = {fbOfs[2] - (desc[26] << 3), fbOfs[3] - (desc[27] << 3), desc[26] << 4, desc[27] << 4};
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(desc[22]) |
                            (static_cast<int64_t>((desc[26] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                            (static_cast<int64_t>(desc[21] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                        static_cast<int64_t>((2048 - desc[26] / 2) << 4) |
                            (static_cast<int64_t>((2048 - desc[27] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(desc[26] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(desc[27] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
        if (clearRGBA != nullptr) {
            ::kernel::spriteNoTexFast((-desc[26]) << 3, (-desc[27]) << 3, desc[26] << 4, desc[27] << 4, 0x00FFFFFF,
                                      clearRGBA, 0);
        }
        ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                        static_cast<int64_t>(desc[30]) | kTexTCC |
                            (static_cast<int64_t>(desc[28]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                            (static_cast<int64_t>(desc[31]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                            (static_cast<int64_t>(desc[32]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                            (static_cast<int64_t>(desc[33] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
        ::kernel::spriteTexFast(dst7[0], dst7[1], dst7[2], dst7[3], 0x00FFFFFF, uv7, blitRGBA, 0);

        ::kernel::spriteTexFast(dst6[0] - 16, dst6[1], dst6[2], dst6[3], 0x00FFFFFF, uv6, tap16RGBA, 1);
        ::kernel::spriteTexFast(dst6[0] + 16, dst6[1], dst6[2], dst6[3], 0x00FFFFFF, uv6, tap16RGBA, 1);
        ::kernel::spriteTexFast(dst6[0], dst6[1] - 16, dst6[2], dst6[3], 0x00FFFFFF, uv6, tap16RGBA, 1);
        ::kernel::spriteTexFast(dst6[0], dst6[1] + 16, dst6[2], dst6[3], 0x00FFFFFF, uv6, tap16RGBA, 1);
        ::kernel::spriteTexFast(dst6[0] - 32, dst6[1], dst6[2], dst6[3], 0x00FFFFFF, uv6, tap32RGBA, 1);
        ::kernel::spriteTexFast(dst6[0] + 32, dst6[1], dst6[2], dst6[3], 0x00FFFFFF, uv6, tap32RGBA, 1);
        ::kernel::spriteTexFast(dst6[0], dst6[1] - 32, dst6[2], dst6[3], 0x00FFFFFF, uv6, tap32RGBA, 1);
        ::kernel::spriteTexFast(dst6[0], dst6[1] + 32, dst6[2], dst6[3], 0x00FFFFFF, uv6, tap32RGBA, 1);
        ::kernel::spriteTexFast(dst6[0] - 48, dst6[1], dst6[2], dst6[3], 0x00FFFFFF, uv6, tap48RGBA, 1);
        ::kernel::spriteTexFast(dst6[0] + 48, dst6[1], dst6[2], dst6[3], 0x00FFFFFF, uv6, tap48RGBA, 1);
        ::kernel::spriteTexFast(dst6[0], dst6[1] - 48, dst6[2], dst6[3], 0x00FFFFFF, uv6, tap48RGBA, 1);
        ::kernel::spriteTexFast(dst6[0], dst6[1] + 48, dst6[2], dst6[3], 0x00FFFFFF, uv6, tap48RGBA, 1);
    }

    {
        const int32_t uv8[4] = {fbOfs[2], fbOfs[3], desc[26] << 4, desc[27] << 4};
        const int32_t dst8[4] = {fbOfs[2] - (desc[19] << 3), fbOfs[3] - (desc[20] << 3), desc[19] << 4, desc[20] << 4};
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(desc[15]) |
                            (static_cast<int64_t>((desc[19] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                            (static_cast<int64_t>(desc[14] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                        static_cast<int64_t>((2048 - desc[19] / 2) << 4) |
                            (static_cast<int64_t>((2048 - desc[20] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(desc[19] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(desc[20] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
        if (clearRGBA != nullptr) {
            ::kernel::spriteNoTexFast((-desc[19]) << 3, (-desc[20]) << 3, desc[19] << 4, desc[20] << 4, 0x00FFFFFF,
                                      clearRGBA, 0);
        }
        ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                        static_cast<int64_t>(desc[23]) | kTexTCC |
                            (static_cast<int64_t>(desc[21]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                            (static_cast<int64_t>(desc[24]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                            (static_cast<int64_t>(desc[25]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                            (static_cast<int64_t>(desc[26] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
        ::kernel::spriteTexFast(dst8[0], dst8[1], dst8[2], dst8[3], 0x00FFFFFF, uv8, blitRGBA, 0);
    }

    // ---- composite rec2 over the root DC ---------------------------------------------------
    ::kernel::gsRegEnd();
    ::kernel::iosSetRootDC();
    ::kernel::gsRegBegin();
    {
        const int32_t uv9[4] = {0, 0, desc[19] << 4, desc[20] << 4};
        const int32_t dst9[4] = {-(desc[5] << 3), -(desc[6] << 3), desc[5] << 4, desc[6] << 4};
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        // PSM is again the literal 1 (`lui a3,0x0010`), not desc[14].
        ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                        static_cast<int64_t>(desc[16]) | kTexTCC |
                            (::kernel::gslm::PSMCT24 << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                            (static_cast<int64_t>(desc[17]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                            (static_cast<int64_t>(desc[18]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                            (static_cast<int64_t>(desc[19] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
        ::kernel::spriteTexFast(dst9[0], dst9[1], dst9[2], dst9[3], 0x00FFFFFF, uv9, finalRGBA, 1);
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005100D);
    }
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
}

// Exact port of solarFlareSunFlare (RETAIL MANAGER 0x40224AB0), unnamed FUN_40222b68 — solarFlare arm B.
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40222B68 -- records as solarFlareBloomLadder, draw-size getters, final FRAME_1 on the draw buffer
// UPGRADED: mods -- solarFlareSunFlare is hookable
inline void solarFlareSunFlare() {
    AOM_MOD_HOOK(solarFlareSunFlare);
    // The 42-word record table of solarFlareBloomLadder, built at sp+176 and copied to sp+0.
    auto fbs11 = [] {  // (frame-buffer size >> 11) + (w * h >> 11)
        const int32_t f = ::kernel::getFrameBufferSize();
        const int32_t w = ::kernel::getDrawScreenWidth();
        const int32_t h = ::kernel::getDrawScreenHeight();
        return (f >> 11) + ((w * h) >> 11);
    };
    auto fbs6 = [] {  // (frame-buffer size >> 6) + (w * h >> 6)
        const int32_t f = ::kernel::getFrameBufferSize();
        const int32_t w = ::kernel::getDrawScreenWidth();
        const int32_t h = ::kernel::getDrawScreenHeight();
        return (f >> 6) + ((w * h) >> 6);
    };
    int32_t src[42];
    src[0] = 0;
    src[1] = ::kernel::getDrawBufferAddressFBP();
    src[2] = ::kernel::getDrawBufferAddressTBP();
    src[3] = 9;
    src[4] = 9;
    src[5] = ::kernel::getDrawScreenWidth();
    src[6] = ::kernel::getDrawScreenHeight();
    src[7] = 0;
    src[8] = ::kernel::getFrameBufferSize() >> 11;
    src[9] = ::kernel::getFrameBufferSize() >> 6;
    src[10] = 9;
    src[11] = 9;
    src[12] = ::kernel::getDrawScreenWidth();
    src[13] = ::kernel::getDrawScreenHeight();
    src[14] = 0;
    src[15] = fbs11();
    src[16] = fbs6();
    src[17] = 8;
    src[18] = 8;
    src[19] = 256;
    src[20] = 256;
    src[21] = 0;
    src[22] = fbs11() + 32;
    src[23] = fbs6() + 1024;
    src[24] = 7;
    src[25] = 7;
    src[26] = 128;
    src[27] = 128;
    src[28] = 0;
    src[29] = fbs11() + 40;
    src[30] = fbs6() + 1280;
    src[31] = 6;
    src[32] = 6;
    src[33] = 64;
    src[34] = 64;
    src[35] = 0;
    src[36] = 510;
    src[37] = 16320;
    src[38] = 6;
    src[39] = 6;
    src[40] = 64;
    src[41] = 64;

    int32_t desc[42];
    for (int32_t i = 0; i < 42; ++i) {
        desc[i] = src[i];
    }

    // A 16-byte light direction read as two `ld`, whose z lane is then recomputed so xyz is unit length.
    float dir[4];
    {
        const float* const q =
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::manager::shadowLightDir));
        dir[0] = q[0];
        dir[1] = q[1];
        dir[2] = q[2];
        dir[3] = q[3];
    }
    const float screenW = static_cast<float>(::kernel::getDrawScreenWidth());
    const float screenH = static_cast<float>(::kernel::getDrawScreenHeight());
    dir[2] = ::vu0::ps2_sqrt(1.0f - dir[0] * dir[0] - dir[1] * dir[1]);

    float ray[4] = {dir[0] * 40000.0f, dir[1] * 40000.0f, dir[2] * 40000.0f, dir[3]};

    float clip[4];
    {
        const float* const m = iosgluGetCameraContext()->matrix5A0;
        for (int32_t k = 0; k < 4; ++k) {
            clip[k] = m[k] * ray[0] + m[4 + k] * ray[1] + m[8 + k] * ray[2] + m[12 + k] * ray[3];
        }
    }
    clip[0] = ::vu0::ps2_div(clip[0], clip[3]);
    clip[1] = ::vu0::ps2_div(clip[1], clip[3]);

    // .  1.07 is spelled as the exact word 0x3F88F5C2 — the literal `1.07f`
    // rounds to 0x3F88F5C3 and would not be the same constant.
    const float kEdge = 0x1.11eb84p+0f;  // 0x3F88F5C2
    bool inView;
    if (clip[0] < 0.0f) {
        inView = (-kEdge < clip[0]);
    } else {
        inView = (clip[0] < kEdge);
    }
    if (inView) {
        if (clip[1] < 0.0f) {
            inView = (-kEdge < clip[1]);
        } else {
            inView = (clip[1] < kEdge);
        }
    }
    if (inView) {
        inView = (0.0f < clip[2]);
    }

    const int32_t* const fbOfs = FBOfs();  // FBOfs
    const int32_t* const clearRGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::solarFlareClearRGBA));
    const int32_t* const blitRGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::solarFlareBlitRGBA));
    const int32_t* const tapRGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::solarFlareTap16RGBA));
    const int32_t* const ghostRGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::solarFlareGhostRGBA));
    const int32_t* const feedbackRGBA =
        ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(cell::manager::solarFlareFeedbackRGBA));
    const int32_t* const flareRGBA = &solarFlareFinalRGBA();
    const int64_t kTexTCC = static_cast<int64_t>(0x8000) << 19;

    if (inView) {
        ::kernel::iosDlPushLayer(20);
        ::kernel::gsRegBegin();

        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(desc[8]) |
                            (static_cast<int64_t>((desc[12] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                            (static_cast<int64_t>(desc[7] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                        static_cast<int64_t>((2048 - desc[12] / 2) << 4) |
                            (static_cast<int64_t>((2048 - desc[13] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(desc[12] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(desc[13] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
        if (clearRGBA != nullptr) {
            ::kernel::spriteNoTexFast((-desc[12]) << 3, (-desc[13]) << 3, desc[12] << 4, desc[13] << 4, 0x00FFFFFF,
                                      clearRGBA, 0);
        }
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00051001);
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));

        // ---- five gouraud haloes around the projected sun ----------------------------------
        {
            const float* const m = iosgluGetCameraContext()->matrix660;
            float r[4];
            for (int32_t k = 0; k < 4; ++k) {
                r[k] = m[k] * ray[0] + m[4 + k] * ray[1] + m[8 + k] * ray[2] + m[12 + k] * ray[3];
            }
            ray[0] = r[0];
            ray[1] = r[1];
            ray[2] = r[2];
            ray[3] = r[3];
        }
        ray[0] = ::vu0::ps2_div(ray[0], ray[3]);
        ray[1] = ::vu0::ps2_div(ray[1], ray[3]);

        const int64_t kQOne = static_cast<int64_t>(static_cast<uint64_t>(0xFE00) << 46);
        const int64_t kZHigh = static_cast<int64_t>(static_cast<uint64_t>(0xFF00) << 48);
        // sincos leaves lanes z/w zero and the broadcast scale does not touch w, so the vector
        // handed to iosFTOI4Vector has 0 there; only lanes x/y are ever read back.
        float sc[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        for (int32_t ring = 0; ring < 5; ++ring) {
            int32_t fix[4];
            ::kernel::iosFTOI4Vector(fix, ray);
            const int32_t depth = solarFlarePanelZ();
            ::kernel::gsReg(::kernel::gsp1::R_PRIM, 77);
            // RGBAQ: the smoothed flare colour at alpha 0x80 for the innermost ring, 0x08 after.
            ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                            static_cast<int64_t>(flareRGBA[0]) |
                                (static_cast<int64_t>(flareRGBA[1]) << ::kernel::gsp1::RGBAQ_G_SHIFT) |
                                (static_cast<int64_t>(flareRGBA[2]) << ::kernel::gsp1::RGBAQ_B_SHIFT) |
                                (ring == 0 ? (0x80LL << ::kernel::gsp1::RGBAQ_A_SHIFT)
                                           : (0x08LL << ::kernel::gsp1::RGBAQ_A_SHIFT)) |
                                kQOne);
            ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                            static_cast<int64_t>(fix[0])  // XYZ2
                                | (static_cast<int64_t>(fix[1]) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                (static_cast<int64_t>(depth) << ::kernel::gsp1::XYZ_Z_SHIFT) | kZHigh);
            ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, kQOne);
            const float radius = (static_cast<float>(ring) + 0.25f) * 96.0f;
            for (int32_t step = 0; step < 33; ++step) {
                // 0x40490FDA is one ULP below the nearest float to pi, so it is spelled exactly.
                ::kernel::iosGetSinCosf(sc, (static_cast<float>(step) * 0x1.921fb4p+1f) * 0.0625f);
                sc[0] *= radius;
                sc[1] *= radius;
                sc[2] *= radius;
                float p[4];
                p[0] = ray[0] + (sc[0] * screenW) / 640.0f;
                p[1] = ray[1] + (sc[1] * screenH) / 480.0f;
                p[2] = sc[2];
                p[3] = sc[3];
                ::kernel::iosFTOI4Vector(fix, p);
                ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                                static_cast<int64_t>(fix[0])  // XYZ2
                                    | (static_cast<int64_t>(fix[1]) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                    (static_cast<int64_t>(depth) << ::kernel::gsp1::XYZ_Z_SHIFT) | kZHigh);
            }
        }

        // ---- down-ladder rec1 -> rec2 -> rec3 -> rec4 --------------------------------------
        // Three unrolled copies in the binary.
        for (int32_t step = 0; step < 3; ++step) {
            const int32_t s = 7 * (step + 1);
            const int32_t d = s + 7;
            const int32_t uv[4] = {fbOfs[0], fbOfs[1], desc[s + 5] << 4, desc[s + 6] << 4};
            const int32_t dst[4] = {fbOfs[0] - (desc[d + 5] << 3), fbOfs[1] - (desc[d + 6] << 3), desc[d + 5] << 4,
                                    desc[d + 6] << 4};
            ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                            static_cast<int64_t>(desc[d + 1]) |
                                (static_cast<int64_t>((desc[d + 5] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                                 << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                                (static_cast<int64_t>(desc[d + 0] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, static_cast<int64_t>((2048 - desc[d + 5] / 2) << 4) |
                                                              (static_cast<int64_t>((2048 - desc[d + 6] / 2) << 4)
                                                               << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                            (static_cast<int64_t>(desc[d + 5] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                                (static_cast<int64_t>(desc[d + 6] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
            if (clearRGBA != nullptr) {
                ::kernel::spriteNoTexFast((-desc[d + 5]) << 3, (-desc[d + 6]) << 3, desc[d + 5] << 4, desc[d + 6] << 4,
                                          0x00FFFFFF, clearRGBA, 0);
            }
            ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                            static_cast<int64_t>(desc[s + 2]) | kTexTCC |
                                (static_cast<int64_t>(desc[s + 0]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                                (static_cast<int64_t>(desc[s + 3]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                                (static_cast<int64_t>(desc[s + 4]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                                (static_cast<int64_t>(desc[s + 5] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
            ::kernel::spriteTexFast(dst[0], dst[1], dst[2], dst[3], 0x00FFFFFF, uv, blitRGBA, 0);
        }

        // ---- temporal feedback + four diagonal taps, gated on the smoothed blur alpha -------
        if (solarFlareFeedbackAlpha() != 0) {
            const int32_t uv4[4] = {0, 0, desc[40] << 4, desc[41] << 4};
            const int32_t dst4[4] = {-(desc[33] << 3), -(desc[34] << 3), desc[33] << 4, desc[34] << 4};
            ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                            static_cast<int64_t>(desc[29]) |
                                (static_cast<int64_t>((desc[33] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                                 << ::kernel::gsp1::FRAME_FBW_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, static_cast<int64_t>((2048 - desc[33] / 2) << 4) |
                                                              (static_cast<int64_t>((2048 - desc[34] / 2) << 4)
                                                               << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                            (static_cast<int64_t>(desc[33] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                                (static_cast<int64_t>(desc[34] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                            static_cast<int64_t>(desc[37]) | kTexTCC |
                                (::kernel::gslm::PSMCT24 << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                                (static_cast<int64_t>(desc[38]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                                (static_cast<int64_t>(desc[39]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                                (static_cast<int64_t>(desc[40] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
            ::kernel::spriteTexFast(dst4[0], dst4[1], dst4[2], dst4[3], 0x00FFFFFF, uv4, feedbackRGBA, 1);

            const int32_t uv5[4] = {fbOfs[0], fbOfs[1], desc[33] << 4, desc[34] << 4};
            const int32_t dst5[4] = {fbOfs[0] - (desc[40] << 3), fbOfs[1] - (desc[41] << 3), desc[40] << 4,
                                     desc[41] << 4};
            ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                            static_cast<int64_t>(desc[36]) |
                                (static_cast<int64_t>((desc[40] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                                 << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                                (static_cast<int64_t>(desc[35] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, static_cast<int64_t>((2048 - desc[40] / 2) << 4) |
                                                              (static_cast<int64_t>((2048 - desc[41] / 2) << 4)
                                                               << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                            (static_cast<int64_t>(desc[40] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                                (static_cast<int64_t>(desc[41] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
            if (clearRGBA != nullptr) {
                ::kernel::spriteNoTexFast((-desc[40]) << 3, (-desc[41]) << 3, desc[40] << 4, desc[41] << 4, 0x00FFFFFF,
                                          clearRGBA, 0);
            }
            ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                            static_cast<int64_t>(desc[30]) | kTexTCC |
                                (static_cast<int64_t>(desc[28]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                                (static_cast<int64_t>(desc[31]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                                (static_cast<int64_t>(desc[32]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                                (static_cast<int64_t>(desc[33] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
            ::kernel::spriteTexFast(dst5[0], dst5[1], dst5[2], dst5[3], 0x00FFFFFF, uv5, blitRGBA, 0);

            // four DIAGONAL taps (solarFlareBloomLadder's sibling blur uses twelve axis-aligned ones)
            ::kernel::spriteTexFast(dst4[0] - 16, dst4[1] - 16, dst4[2], dst4[3], 0x00FFFFFF, uv4, tapRGBA, 1);
            ::kernel::spriteTexFast(dst4[0] + 16, dst4[1] - 16, dst4[2], dst4[3], 0x00FFFFFF, uv4, tapRGBA, 1);
            ::kernel::spriteTexFast(dst4[0] - 16, dst4[1] + 16, dst4[2], dst4[3], 0x00FFFFFF, uv4, tapRGBA, 1);
            ::kernel::spriteTexFast(dst4[0] + 16, dst4[1] + 16, dst4[2], dst4[3], 0x00FFFFFF, uv4, tapRGBA, 1);
        }

        // ---- four ghost sprites, sampling rec4 region-clamped into rec5 ---------------------
        ray[0] = ::vu0::ps2_div((ray[0] - 2048.0f + screenW * 0.5f), screenW);
        ray[1] = ::vu0::ps2_div((ray[1] - 2048.0f + screenH * 0.5f), screenH);
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(desc[36]) |
                            (static_cast<int64_t>((desc[40] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                        static_cast<int64_t>((2048 - desc[40] / 2) << 4) |
                            (static_cast<int64_t>((2048 - desc[41] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(desc[40] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(desc[41] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                        static_cast<int64_t>(desc[30]) | kTexTCC |
                            (::kernel::gslm::PSMCT24 << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                            (static_cast<int64_t>(desc[31]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                            (static_cast<int64_t>(desc[32]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                            (static_cast<int64_t>(desc[33] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1,
                        static_cast<int64_t>(::kernel::gsp1::CLAMP_REGION_CLAMP |
                                             (::kernel::gsp1::CLAMP_REGION_CLAMP << ::kernel::gsp1::CLAMP_WMT_SHIFT) |
                                             (2 << ::kernel::gsp1::CLAMP_MINU_SHIFT) |
                                             (2 << ::kernel::gsp1::CLAMP_MINV_SHIFT)) |
                            (static_cast<int64_t>(desc[33] - 3) << ::kernel::gsp1::CLAMP_MAXU_SHIFT) |
                            (static_cast<int64_t>(desc[34] - 3) << ::kernel::gsp1::CLAMP_MAXV_SHIFT));
        for (int32_t ghost = 0; ghost < 4; ++ghost) {
            int32_t fix[4];
            {
                float p[4] = {ray[0] * static_cast<float>(desc[33]), ray[1] * static_cast<float>(desc[34]), sc[2],
                              sc[3]};
                ::kernel::iosFTOI4Vector(fix, p);
            }
            const int32_t span = solarFlareSamplePix();
            const int32_t half = (span << 4) >> ghost;
            const int32_t full = (span << 5) >> ghost;
            const int32_t uv[4] = {fix[0] - half, fix[1] - half, full, full};
            {
                float p[4] = {ray[0] * static_cast<float>(desc[40]), ray[1] * static_cast<float>(desc[41]), sc[2],
                              sc[3]};
                ::kernel::iosFTOI4Vector(fix, p);
            }
            ::kernel::spriteTexFast(fix[0] - (desc[40] << 4) - (desc[40] << 3) - 512,
                                    fix[1] - (desc[41] << 4) - (desc[41] << 3) - 512, (desc[40] << 5) + 1024,
                                    (desc[41] << 5) + 1024, 0x00FFFFFF, uv, ghostRGBA, 1);
        }
        ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 5);

        // ---- up-ladder rec4 -> rec3 -> rec2, jittered by FBOfs[2]/FBOfs[3] ------------------
        // Two unrolled copies in the binary.
        for (int32_t step = 0; step < 2; ++step) {
            const int32_t s = 28 - 7 * step;
            const int32_t d = s - 7;
            const int32_t uv[4] = {fbOfs[2], fbOfs[3], desc[s + 5] << 4, desc[s + 6] << 4};
            const int32_t dst[4] = {fbOfs[2] - (desc[d + 5] << 3), fbOfs[3] - (desc[d + 6] << 3), desc[d + 5] << 4,
                                    desc[d + 6] << 4};
            ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                            static_cast<int64_t>(desc[d + 1]) |
                                (static_cast<int64_t>((desc[d + 5] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                                 << ::kernel::gsp1::FRAME_FBW_SHIFT) |
                                (static_cast<int64_t>(desc[d + 0] & 0xF) << ::kernel::gsp1::FRAME_PSM_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1, static_cast<int64_t>((2048 - desc[d + 5] / 2) << 4) |
                                                              (static_cast<int64_t>((2048 - desc[d + 6] / 2) << 4)
                                                               << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
            ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                            (static_cast<int64_t>(desc[d + 5] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                                (static_cast<int64_t>(desc[d + 6] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
            if (clearRGBA != nullptr) {
                ::kernel::spriteNoTexFast((-desc[d + 5]) << 3, (-desc[d + 6]) << 3, desc[d + 5] << 4, desc[d + 6] << 4,
                                          0x00FFFFFF, clearRGBA, 0);
            }
            ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                            static_cast<int64_t>(desc[s + 2]) | kTexTCC |
                                (static_cast<int64_t>(desc[s + 0]) << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                                (static_cast<int64_t>(desc[s + 3]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                                (static_cast<int64_t>(desc[s + 4]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                                (static_cast<int64_t>(desc[s + 5] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
            ::kernel::spriteTexFast(dst[0], dst[1], dst[2], dst[3], 0x00FFFFFF, uv, blitRGBA, 0);
        }

        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(::kernel::getDrawBufferAddressFBP()) |
                            (static_cast<int64_t>((desc[5] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT));  // FRAME_1
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                        static_cast<int64_t>((2048 - desc[5] / 2) << 4) |
                            (static_cast<int64_t>((2048 - desc[6] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(desc[5] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(desc[6] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
        {
            const int32_t uvF[4] = {0, 0, desc[19] << 4, desc[20] << 4};
            const int32_t dstF[4] = {-(desc[5] << 3), -(desc[6] << 3), desc[5] << 4, desc[6] << 4};
            ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);
            ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1,
                            (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
            // PSM is again the literal 1 (`lui a3,0x0010`), not desc[14].
            ::kernel::gsReg(::kernel::gsp1::R_TEX0_1,
                            static_cast<int64_t>(desc[16]) | kTexTCC |
                                (::kernel::gslm::PSMCT24 << ::kernel::gsp1::TEX0_PSM_SHIFT) |
                                (static_cast<int64_t>(desc[17]) << ::kernel::gsp1::TEX0_TW_SHIFT) |
                                (static_cast<int64_t>(desc[18]) << ::kernel::gsp1::TEX0_TH_SHIFT) |
                                (static_cast<int64_t>(desc[19] >> 6) << ::kernel::gsp1::TEX0_TBW_SHIFT));
            ::kernel::spriteTexFast(dstF[0], dstF[1], dstF[2], dstF[3], 0x00FFFFFF, uvF, flareRGBA, 1);
        }
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005100D);
        ::kernel::gsRegEnd();
        ::kernel::iosDlPopLayer();
    } else {
        // ---- sun off screen or behind the camera: fade the history buffer instead -----------
        ::kernel::iosDlPushLayer(20);
        ::kernel::gsRegBegin();
        const int32_t rect[4] = {-(desc[40] << 3), -(desc[41] << 3), desc[40] << 4, desc[41] << 4};
        int32_t rgba[4];
        std::memset(rgba, 0, 16);
        rgba[3] = 8;
        ::kernel::gsReg(::kernel::gsp1::R_FRAME_1,
                        static_cast<int64_t>(desc[36]) |
                            (static_cast<int64_t>((desc[40] >> 6) & ::kernel::gsp1::FRAME_FBW_MASK)
                             << ::kernel::gsp1::FRAME_FBW_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_XYOFFSET_1,
                        static_cast<int64_t>((2048 - desc[40] / 2) << 4) |
                            (static_cast<int64_t>((2048 - desc[41] / 2) << 4) << ::kernel::gsp1::XYOFFSET_OFY_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_SCISSOR_1,
                        (static_cast<int64_t>(desc[40] - 1) << ::kernel::gsp1::SCISSOR_SCAX1_SHIFT) |
                            (static_cast<int64_t>(desc[41] - 1) << ::kernel::gsp1::SCISSOR_SCAY1_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x00031001);
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        ::kernel::spriteNoTexFast(rect[0], rect[1], rect[2], rect[3], 0x00FFFFFF, rgba, 1);
        ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x0005100D);
        ::kernel::gsRegEnd();
        ::kernel::iosDlPopLayer();
    }

    ::kernel::iosDlPushLayer(20);
    ::kernel::iosSetRootDC();
    ::kernel::iosDlPopLayer();
}

}  // namespace manager

#include "gl_state.h"
#include "bg_draw.h"
#include "../effects/fs_effect_manager.h"
#include "../effects/boss_effect.h"
#include "kprintf_context.h"
#include "screen_effects_includes.h"
#include "zfog.h"
#include "layout_sort.h"
#include "micro_code_manager.h"
#include "../sprite/sprite_draw_uv_st.h"
#include "../tex/tex_object.h"
#include "../tex/tex_trans.h"
#include "../tex/tex_scale_clut.h"
#include <cstdint>
#include "particle_sprite_includes.h"
#include "../window/window.h"

#include "../window/window.h"

#include "../tex/tex_init.h"
