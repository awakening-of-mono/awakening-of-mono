#pragma once
// Embedded compiled bgfx shaders.
// Color-only (vs_color/fs_color) and textured (vs_textured/fs_textured).
// Supports DX11 (Windows), SPIRV (Vulkan), GLSL (OpenGL) and ESSL (OpenGL ES, Android).

#include <bgfx/bgfx.h>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>
#ifdef __ANDROID__
#include <EGL/egl.h>
#endif

// Color shaders
#include "compiled/vs_color.dx11.h"
#include "compiled/fs_color.dx11.h"
#include "compiled/vs_color.spirv.h"
#include "compiled/fs_color.spirv.h"
#include "compiled/vs_color.glsl.h"
#include "compiled/fs_color.glsl.h"

// Textured shaders
#include "compiled/vs_textured.dx11.h"
#include "compiled/fs_textured.dx11.h"
#include "compiled/vs_textured.spirv.h"
#include "compiled/fs_textured.spirv.h"
#include "compiled/vs_textured.glsl.h"
#include "compiled/vs_blit.dx11.h"
#include "compiled/fs_blit.dx11.h"
#include "compiled/vs_blit.spirv.h"
#include "compiled/fs_blit.spirv.h"
#include "compiled/vs_blit.glsl.h"
#include "compiled/fs_blit.glsl.h"
#include "compiled/fs_textured.glsl.h"

// Host GS: textured path-1 primitives, and the screen-space model pass
#include "compiled/fs_gstex.dx11.h"
#include "compiled/fs_gstex.spirv.h"
#include "compiled/fs_gstex.glsl.h"
// fs_gstex without the destination read, DATE and shader blend: the primitives that read no destination
#include "compiled/fs_gstex_plain.dx11.h"
#include "compiled/fs_gstex_plain.spirv.h"
#include "compiled/fs_gstex_plain.glsl.h"
#include "compiled/fs_gstex_plain_tex.dx11.h"
#include "compiled/fs_gstex_plain_tex.spirv.h"
#include "compiled/fs_gstex_plain_tex.glsl.h"
#include "compiled/fs_gstex_plain_col.dx11.h"
#include "compiled/fs_gstex_plain_col.spirv.h"
#include "compiled/fs_gstex_plain_col.glsl.h"
#include "compiled/fs_gstex_rdate.dx11.h"
#include "compiled/fs_gstex_rdate.spirv.h"
#include "compiled/fs_gstex_rdate.glsl.h"
#include "compiled/fs_gstex_rblend.dx11.h"
#include "compiled/fs_gstex_rblend.spirv.h"
#include "compiled/fs_gstex_rblend.glsl.h"
#include "compiled/vs_gsscreen.dx11.h"
#include "compiled/vs_gsscreen.spirv.h"
#include "compiled/vs_gsscreen.glsl.h"
#include "compiled/fs_gsscreen.dx11.h"
#include "compiled/fs_gsscreen.spirv.h"
#include "compiled/fs_gsscreen.glsl.h"

// A sheet between two fur shells (fur_layers)
#include "compiled/vs_modelfur.dx11.h"
#include "compiled/vs_modelfur.spirv.h"
#include "compiled/vs_modelfur.glsl.h"
#include "compiled/fs_modelfur.dx11.h"
#include "compiled/fs_modelfur.spirv.h"
#include "compiled/fs_modelfur.glsl.h"
#include "compiled/fs_modelfur_pack.dx11.h"
#include "compiled/fs_modelfur_pack.spirv.h"
#include "compiled/fs_modelfur_pack.glsl.h"

// VU1 lit-loop vertex shader for rigid model surfaces (with fs_modeltex)
#include "compiled/vs_modellit.dx11.h"
#include "compiled/vs_modellit.spirv.h"
#include "compiled/vs_modellit.glsl.h"
// vs_textured plus the VIF row: the unlit model surfaces and their context-2 pass (with fs_modeltex)
#include "compiled/vs_modeltex.dx11.h"
#include "compiled/vs_modeltex.spirv.h"
#include "compiled/vs_modeltex.glsl.h"
// fs_textured plus the GS integer Z test of the model surfaces
#include "compiled/fs_modeltex.dx11.h"
#include "compiled/fs_modeltex.spirv.h"
#include "compiled/fs_modeltex.glsl.h"
// fs_modeltex without the eye tone, the GS amp and the level choice: GS alpha test GEQUAL / u_alphaRef only
#include "compiled/fs_modeltex_geq.dx11.h"
#include "compiled/fs_modeltex_geq.spirv.h"
#include "compiled/fs_modeltex_geq.glsl.h"
#include "compiled/fs_modeltex_ref.dx11.h"
#include "compiled/fs_modeltex_ref.spirv.h"
#include "compiled/fs_modeltex_ref.glsl.h"
// lod_crossfade's dithered fs_modeltex (MODELTEX_XFADE)
#include "compiled/fs_modeltex_xfade.dx11.h"
#include "compiled/fs_modeltex_xfade.spirv.h"
#include "compiled/fs_modeltex_xfade.glsl.h"
#include "compiled/fs_modeltex_xfadeg.dx11.h"
#include "compiled/fs_modeltex_xfadeg.spirv.h"
#include "compiled/fs_modeltex_xfadeg.glsl.h"
#include "compiled/fs_modeltex_xfadeg2.dx11.h"
#include "compiled/fs_modeltex_xfadeg2.spirv.h"
#include "compiled/fs_modeltex_xfadeg2.glsl.h"
#include "compiled/fs_modeltex_xfader.dx11.h"
#include "compiled/fs_modeltex_xfader.spirv.h"
#include "compiled/fs_modeltex_xfader.glsl.h"
#include "compiled/fs_modeltex_xfader2.dx11.h"
#include "compiled/fs_modeltex_xfader2.spirv.h"
#include "compiled/fs_modeltex_xfader2.glsl.h"
#include "compiled/fs_modeltex_bandg.dx11.h"
#include "compiled/fs_modeltex_bandg.spirv.h"
#include "compiled/fs_modeltex_bandg.glsl.h"
#include "compiled/fs_modeltex_bandg2.dx11.h"
#include "compiled/fs_modeltex_bandg2.spirv.h"
#include "compiled/fs_modeltex_bandg2.glsl.h"
#include "compiled/fs_modeltex_bandn.dx11.h"
#include "compiled/fs_modeltex_bandn.spirv.h"
#include "compiled/fs_modeltex_bandn.glsl.h"
// Their folded forms: the near clip and the GS Z on, an affine Z map (MODELTEX_FOLD 2); *0 with MXL 0
#include "compiled/fs_modeltex_geqf.dx11.h"
#include "compiled/fs_modeltex_geqf.spirv.h"
#include "compiled/fs_modeltex_geqf.glsl.h"
#include "compiled/fs_modeltex_geqf0.dx11.h"
#include "compiled/fs_modeltex_geqf0.spirv.h"
#include "compiled/fs_modeltex_geqf0.glsl.h"
#include "compiled/fs_modeltex_reff.dx11.h"
#include "compiled/fs_modeltex_reff.spirv.h"
#include "compiled/fs_modeltex_reff.glsl.h"
#include "compiled/fs_modeltex_reff0.dx11.h"
#include "compiled/fs_modeltex_reff0.spirv.h"
#include "compiled/fs_modeltex_reff0.glsl.h"
// Their per-draw forms: e every vertex in front of the eye (MODELTEX_FRONT), u a texture that is not RGBA16F
#include "compiled/fs_modeltex_geqfe.dx11.h"
#include "compiled/fs_modeltex_geqfe.spirv.h"
#include "compiled/fs_modeltex_geqfe.glsl.h"
#include "compiled/fs_modeltex_geqfe0.dx11.h"
#include "compiled/fs_modeltex_geqfe0.spirv.h"
#include "compiled/fs_modeltex_geqfe0.glsl.h"
#include "compiled/fs_modeltex_geqfu.dx11.h"
#include "compiled/fs_modeltex_geqfu.spirv.h"
#include "compiled/fs_modeltex_geqfu.glsl.h"
#include "compiled/fs_modeltex_geqfu0.dx11.h"
#include "compiled/fs_modeltex_geqfu0.spirv.h"
#include "compiled/fs_modeltex_geqfu0.glsl.h"
#include "compiled/fs_modeltex_geqfeu.dx11.h"
#include "compiled/fs_modeltex_geqfeu.spirv.h"
#include "compiled/fs_modeltex_geqfeu.glsl.h"
#include "compiled/fs_modeltex_geqfeu0.dx11.h"
#include "compiled/fs_modeltex_geqfeu0.spirv.h"
#include "compiled/fs_modeltex_geqfeu0.glsl.h"
#include "compiled/fs_modeltex_reffe.dx11.h"
#include "compiled/fs_modeltex_reffe.spirv.h"
#include "compiled/fs_modeltex_reffe.glsl.h"
#include "compiled/fs_modeltex_reffe0.dx11.h"
#include "compiled/fs_modeltex_reffe0.spirv.h"
#include "compiled/fs_modeltex_reffe0.glsl.h"
// Their anisotropy forms (MODELTEX_ANISO): fs_modeltex's taps in place of the one
#include "compiled/fs_modeltex_geqa.dx11.h"
#include "compiled/fs_modeltex_geqa.spirv.h"
#include "compiled/fs_modeltex_geqa.glsl.h"
#include "compiled/fs_modeltex_refa.dx11.h"
#include "compiled/fs_modeltex_refa.spirv.h"
#include "compiled/fs_modeltex_refa.glsl.h"
#include "compiled/fs_modeltex_geqfa.dx11.h"
#include "compiled/fs_modeltex_geqfa.spirv.h"
#include "compiled/fs_modeltex_geqfa.glsl.h"
#include "compiled/fs_modeltex_reffa.dx11.h"
#include "compiled/fs_modeltex_reffa.spirv.h"
#include "compiled/fs_modeltex_reffa.glsl.h"
#include "compiled/fs_modeltex_geqfea.dx11.h"
#include "compiled/fs_modeltex_geqfea.spirv.h"
#include "compiled/fs_modeltex_geqfea.glsl.h"
#include "compiled/fs_modeltex_geqfua.dx11.h"
#include "compiled/fs_modeltex_geqfua.spirv.h"
#include "compiled/fs_modeltex_geqfua.glsl.h"
#include "compiled/fs_modeltex_geqfeua.dx11.h"
#include "compiled/fs_modeltex_geqfeua.spirv.h"
#include "compiled/fs_modeltex_geqfeua.glsl.h"
#include "compiled/fs_modeltex_reffea.dx11.h"
#include "compiled/fs_modeltex_reffea.spirv.h"
#include "compiled/fs_modeltex_reffea.glsl.h"
// With MODELTEX_ANISO 2: the same for u_gsLod.x below 3 (one or two taps)
#include "compiled/fs_modeltex_geqa2.dx11.h"
#include "compiled/fs_modeltex_geqa2.spirv.h"
#include "compiled/fs_modeltex_geqa2.glsl.h"
#include "compiled/fs_modeltex_refa2.dx11.h"
#include "compiled/fs_modeltex_refa2.spirv.h"
#include "compiled/fs_modeltex_refa2.glsl.h"
#include "compiled/fs_modeltex_geqfa2.dx11.h"
#include "compiled/fs_modeltex_geqfa2.spirv.h"
#include "compiled/fs_modeltex_geqfa2.glsl.h"
#include "compiled/fs_modeltex_reffa2.dx11.h"
#include "compiled/fs_modeltex_reffa2.spirv.h"
#include "compiled/fs_modeltex_reffa2.glsl.h"
#include "compiled/fs_modeltex_geqfea2.dx11.h"
#include "compiled/fs_modeltex_geqfea2.spirv.h"
#include "compiled/fs_modeltex_geqfea2.glsl.h"
#include "compiled/fs_modeltex_geqfua2.dx11.h"
#include "compiled/fs_modeltex_geqfua2.spirv.h"
#include "compiled/fs_modeltex_geqfua2.glsl.h"
#include "compiled/fs_modeltex_geqfeua2.dx11.h"
#include "compiled/fs_modeltex_geqfeua2.spirv.h"
#include "compiled/fs_modeltex_geqfeua2.glsl.h"
#include "compiled/fs_modeltex_reffea2.dx11.h"
#include "compiled/fs_modeltex_reffea2.spirv.h"
#include "compiled/fs_modeltex_reffea2.glsl.h"

// Host GS path 1 and view-0 sprites: vertices already in clip space (no camera round trip)
#include "compiled/vs_gsclip.dx11.h"
#include "compiled/vs_gsclip.spirv.h"
#include "compiled/vs_gsclip.glsl.h"
#include "compiled/vs_gsclip_tex.dx11.h"
#include "compiled/vs_gsclip_tex.spirv.h"
#include "compiled/vs_gsclip_tex.glsl.h"

// Host GS: a target sharing the display's Z buffer takes its depth (with vs_gsclip_tex)
#include "compiled/fs_gsdepth.dx11.h"
#include "compiled/fs_gsdepth.spirv.h"
#include "compiled/fs_gsdepth.glsl.h"

// Host GS: the smooth-shadow passes (with vs_gsclip_tex), a PC enhancement of shadowDraw's blur
#include "compiled/fs_gsshadow.dx11.h"
#include "compiled/fs_gsshadow.spirv.h"
#include "compiled/fs_gsshadow.glsl.h"
#include "compiled/fs_gshaze.dx11.h"
#include "compiled/fs_gshaze.spirv.h"
#include "compiled/fs_gshaze.glsl.h"
#include "compiled/fs_gsfade.dx11.h"
#include "compiled/fs_gsfade.spirv.h"
#include "compiled/fs_gsfade.glsl.h"
#include "compiled/vs_gsfadeprism.dx11.h"
#include "compiled/vs_gsfadeprism.spirv.h"
#include "compiled/vs_gsfadeprism.glsl.h"
#include "compiled/fs_gsfadeprism.dx11.h"
#include "compiled/fs_gsfadeprism.spirv.h"
#include "compiled/fs_gsfadeprism.glsl.h"
#include "compiled/fs_gssoftdown.dx11.h"
#include "compiled/fs_gssoftdown.spirv.h"
#include "compiled/fs_gssoftdown.glsl.h"
#include "compiled/fs_gssoftblur.dx11.h"
#include "compiled/fs_gssoftblur.spirv.h"
#include "compiled/fs_gssoftblur.glsl.h"
#include "compiled/fs_gssoftup.dx11.h"
#include "compiled/fs_gssoftup.spirv.h"
#include "compiled/fs_gssoftup.glsl.h"

// Host present: the area filter for a display drawn larger than the window (with vs_blit)
#include "compiled/fs_downscale.dx11.h"
#include "compiled/fs_downscale.spirv.h"
#include "compiled/fs_downscale.glsl.h"
// PC enhancement (effects_scale): the same filter keeping the alpha, for GS targets copied smaller
#include "compiled/fs_downscale_rgba.dx11.h"
#include "compiled/fs_downscale_rgba.spirv.h"
#include "compiled/fs_downscale_rgba.glsl.h"
// PC enhancement (antialiasing): FXAA (with vs_blit) and the three SMAA 1x passes, post_aa_backend.cpp
#include "compiled/fs_fxaa.dx11.h"
#include "compiled/fs_fxaa.spirv.h"
#include "compiled/fs_fxaa.glsl.h"
#include "compiled/vs_smaa_edge.dx11.h"
#include "compiled/vs_smaa_edge.spirv.h"
#include "compiled/vs_smaa_edge.glsl.h"
#include "compiled/fs_smaa_edge.dx11.h"
#include "compiled/fs_smaa_edge.spirv.h"
#include "compiled/fs_smaa_edge.glsl.h"
#include "compiled/vs_smaa_weight.dx11.h"
#include "compiled/vs_smaa_weight.spirv.h"
#include "compiled/vs_smaa_weight.glsl.h"
#include "compiled/fs_smaa_weight.dx11.h"
#include "compiled/fs_smaa_weight.spirv.h"
#include "compiled/fs_smaa_weight.glsl.h"
#include "compiled/vs_smaa_blend.dx11.h"
#include "compiled/vs_smaa_blend.spirv.h"
#include "compiled/vs_smaa_blend.glsl.h"
#include "compiled/fs_smaa_blend.dx11.h"
#include "compiled/fs_smaa_blend.spirv.h"
#include "compiled/fs_smaa_blend.glsl.h"

// Eye glow (manager/geometry/eye_glow_backend.h)
#include "compiled/vs_eyehalo.dx11.h"
#include "compiled/vs_eyehalo.spirv.h"
#include "compiled/vs_eyehalo.glsl.h"
#include "compiled/fs_eyehalo.dx11.h"
#include "compiled/fs_eyehalo.spirv.h"
#include "compiled/fs_eyehalo.glsl.h"
#include "compiled/fs_eyeblur.dx11.h"
#include "compiled/fs_eyeblur.spirv.h"
#include "compiled/fs_eyeblur.glsl.h"
// Photo mode's image pass (with vs_blit), photo_image_backend.cpp
#include "compiled/fs_photoimage.dx11.h"
#include "compiled/fs_photoimage.spirv.h"
#include "compiled/fs_photoimage.glsl.h"
// PC enhancement (particle_resolution): the reduced particle buffer, its depth and its composite
#include "compiled/fs_ptclhalf.dx11.h"
#include "compiled/fs_ptclhalf.spirv.h"
#include "compiled/fs_ptclhalf.glsl.h"
#include "compiled/fs_ptclhalf_lean.dx11.h"
#include "compiled/fs_ptclhalf_lean.spirv.h"
#include "compiled/fs_ptclhalf_lean.glsl.h"
#include "compiled/fs_ptcldepth.dx11.h"
#include "compiled/fs_ptcldepth.spirv.h"
#include "compiled/fs_ptcldepth.glsl.h"
#include "compiled/fs_ptcldepth_z.dx11.h"
#include "compiled/fs_ptcldepth_z.spirv.h"
#include "compiled/fs_ptcldepth_z.glsl.h"
#include "compiled/fs_ptclcomp.dx11.h"
#include "compiled/fs_ptclcomp.spirv.h"
#include "compiled/fs_ptclcomp.glsl.h"
#include "compiled/fs_ptclcomp_t.dx11.h"
#include "compiled/fs_ptclcomp_t.spirv.h"
#include "compiled/fs_ptclcomp_t.glsl.h"
#include "compiled/fs_ptclcomp_k.dx11.h"
#include "compiled/fs_ptclcomp_k.spirv.h"
#include "compiled/fs_ptclcomp_k.glsl.h"
#include "compiled/fs_ptclmix.dx11.h"
#include "compiled/fs_ptclmix.spirv.h"
#include "compiled/fs_ptclmix.glsl.h"
#include "compiled/fs_ptclblock.dx11.h"
#include "compiled/fs_ptclblock.spirv.h"
#include "compiled/fs_ptclblock.glsl.h"

// OpenGL ES (Android): the essl variant of every glsl shader, picked by the glsl binary it replaces.
#ifdef __ANDROID__
#include "compiled/vs_color.essl.h"
#include "compiled/fs_color.essl.h"
#include "compiled/vs_textured.essl.h"
#include "compiled/vs_blit.essl.h"
#include "compiled/fs_blit.essl.h"
#include "compiled/fs_textured.essl.h"
#include "compiled/fs_gstex.essl.h"
#include "compiled/fs_gstex_plain.essl.h"
#include "compiled/fs_gstex_plain_tex.essl.h"
#include "compiled/fs_gstex_plain_col.essl.h"
#include "compiled/fs_gstex_rdate.essl.h"
#include "compiled/fs_gstex_rblend.essl.h"
#include "compiled/vs_gsscreen.essl.h"
#include "compiled/fs_gsscreen.essl.h"
#include "compiled/vs_modellit.essl.h"
#include "compiled/vs_modelfur.essl.h"
#include "compiled/fs_modelfur.essl.h"
#include "compiled/fs_modelfur_pack.essl.h"
#include "compiled/vs_modeltex.essl.h"
#include "compiled/fs_modeltex.essl.h"
#include "compiled/fs_modeltex_geq.essl.h"
#include "compiled/fs_modeltex_ref.essl.h"
#include "compiled/fs_modeltex_xfade.essl.h"
#include "compiled/fs_modeltex_xfadeg.essl.h"
#include "compiled/fs_modeltex_xfadeg2.essl.h"
#include "compiled/fs_modeltex_xfader.essl.h"
#include "compiled/fs_modeltex_xfader2.essl.h"
#include "compiled/fs_modeltex_bandg.essl.h"
#include "compiled/fs_modeltex_bandg2.essl.h"
#include "compiled/fs_modeltex_bandn.essl.h"
#include "compiled/fs_modeltex_geqf.essl.h"
#include "compiled/fs_modeltex_geqf0.essl.h"
#include "compiled/fs_modeltex_reff.essl.h"
#include "compiled/fs_modeltex_reff0.essl.h"
#include "compiled/fs_modeltex_geqfe.essl.h"
#include "compiled/fs_modeltex_geqfe0.essl.h"
#include "compiled/fs_modeltex_geqfu.essl.h"
#include "compiled/fs_modeltex_geqfu0.essl.h"
#include "compiled/fs_modeltex_geqfeu.essl.h"
#include "compiled/fs_modeltex_geqfeu0.essl.h"
#include "compiled/fs_modeltex_reffe.essl.h"
#include "compiled/fs_modeltex_reffe0.essl.h"
#include "compiled/fs_modeltex_geqa.essl.h"
#include "compiled/fs_modeltex_refa.essl.h"
#include "compiled/fs_modeltex_geqfa.essl.h"
#include "compiled/fs_modeltex_reffa.essl.h"
#include "compiled/fs_modeltex_geqfea.essl.h"
#include "compiled/fs_modeltex_geqfua.essl.h"
#include "compiled/fs_modeltex_geqfeua.essl.h"
#include "compiled/fs_modeltex_reffea.essl.h"
#include "compiled/fs_modeltex_geqa2.essl.h"
#include "compiled/fs_modeltex_refa2.essl.h"
#include "compiled/fs_modeltex_geqfa2.essl.h"
#include "compiled/fs_modeltex_reffa2.essl.h"
#include "compiled/fs_modeltex_geqfea2.essl.h"
#include "compiled/fs_modeltex_geqfua2.essl.h"
#include "compiled/fs_modeltex_geqfeua2.essl.h"
#include "compiled/fs_modeltex_reffea2.essl.h"
#include "compiled/vs_gsclip.essl.h"
#include "compiled/vs_gsclip_tex.essl.h"
#include "compiled/fs_gsdepth.essl.h"
#include "compiled/fs_gsshadow.essl.h"
#include "compiled/fs_gshaze.essl.h"
#include "compiled/fs_gsfade.essl.h"
#include "compiled/vs_gsfadeprism.essl.h"
#include "compiled/fs_gsfadeprism.essl.h"
#include "compiled/fs_gssoftdown.essl.h"
#include "compiled/fs_gssoftblur.essl.h"
#include "compiled/fs_gssoftup.essl.h"
#include "compiled/fs_downscale.essl.h"
#include "compiled/fs_downscale_rgba.essl.h"
#include "compiled/fs_fxaa.essl.h"
#include "compiled/vs_smaa_edge.essl.h"
#include "compiled/fs_smaa_edge.essl.h"
#include "compiled/vs_smaa_weight.essl.h"
#include "compiled/fs_smaa_weight.essl.h"
#include "compiled/vs_smaa_blend.essl.h"
#include "compiled/fs_smaa_blend.essl.h"
#include "compiled/vs_eyehalo.essl.h"
#include "compiled/fs_eyehalo.essl.h"
#include "compiled/fs_eyeblur.essl.h"
#include "compiled/fs_photoimage.essl.h"
#include "compiled/fs_ptclhalf.essl.h"
#include "compiled/fs_ptclhalf_lean.essl.h"
#include "compiled/fs_ptcldepth.essl.h"
#include "compiled/fs_ptclcomp.essl.h"
#include "compiled/fs_ptclcomp_fetch.essl.h"
#include "compiled/fs_ptclcomp_t.essl.h"
#include "compiled/fs_ptclcomp_k.essl.h"
#include "compiled/fs_ptclmix.essl.h"
#include "compiled/fs_ptclblock.essl.h"
#endif

namespace render {

namespace detail {
// End of a shader binary's uniform table (bgfx shader binary layout), or 0 when it overruns.
inline uint32_t uniformTableEnd(const uint8_t* p, uint32_t size, uint32_t at, uint8_t ver) {
    if (at + 2 > size)
        return 0;
    const uint32_t count = p[at] | (p[at + 1] << 8);
    at += 2;
    const uint32_t fixed = 1 + 1 + 2 + 2 + (ver >= 8 ? 2 : 0) + (ver >= 10 ? 2 : 0);
    for (uint32_t i = 0; i < count; ++i) {
        if (at + 1 > size)
            return 0;
        at += 1 + p[at] + fixed;
    }
    return at <= size ? at : 0;
}

// shaderc writes a GLSL profile > 400 binary with an empty uniform table, and bgfx's OpenGL renderer
// finds a user uniform only if it exists when the program links, and ours are created after their
// programs. The SPIR-V binary of the same shader carries the table: spliced in, createShader creates
// the uniforms first.
inline const bgfx::Memory* glslWithUniforms(const uint8_t* gl, uint32_t glSz, const uint8_t* sp, uint32_t spSz) {
    const uint8_t ver = glSz >= 4 ? gl[3] : 0;
    const uint32_t head = ver >= 6 ? 12 : 8;
    const uint32_t glEnd = uniformTableEnd(gl, glSz, head, ver);
    const uint32_t spEnd = spSz >= 4 && sp[3] == ver ? uniformTableEnd(sp, spSz, head, ver) : 0;
    if (glEnd != head + 2 || spEnd <= head + 2 || std::memcmp(gl, sp, 3) != 0)
        return bgfx::copy(gl, glSz);
    const bgfx::Memory* m = bgfx::alloc(head + (spEnd - head) + (glSz - glEnd));
    std::memcpy(m->data, gl, head);
    std::memcpy(m->data + head, sp + head, spEnd - head);
    std::memcpy(m->data + head + (spEnd - head), gl + glEnd, glSz - glEnd);
    return m;
}

#ifdef __ANDROID__
// The essl binary of a glsl binary above, matched by content: the arrays are static, so every translation unit has
// its own copies, and the linker keeps one unit's copy of this table (an address match failed in any other unit).
inline void esslOf(const uint8_t*& data, uint32_t& size) {
    struct Entry {
        const uint8_t* glsl;
        uint32_t glslSize;
        const uint8_t* essl;
        uint32_t esslSize;
    };
    static const Entry kTable[] = {
        {vs_color_glsl, sizeof(vs_color_glsl), vs_color_essl, sizeof(vs_color_essl)},
        {fs_color_glsl, sizeof(fs_color_glsl), fs_color_essl, sizeof(fs_color_essl)},
        {vs_textured_glsl, sizeof(vs_textured_glsl), vs_textured_essl, sizeof(vs_textured_essl)},
        {vs_blit_glsl, sizeof(vs_blit_glsl), vs_blit_essl, sizeof(vs_blit_essl)},
        {fs_blit_glsl, sizeof(fs_blit_glsl), fs_blit_essl, sizeof(fs_blit_essl)},
        {fs_textured_glsl, sizeof(fs_textured_glsl), fs_textured_essl, sizeof(fs_textured_essl)},
        {fs_gstex_glsl, sizeof(fs_gstex_glsl), fs_gstex_essl, sizeof(fs_gstex_essl)},
        {fs_gstex_plain_glsl, sizeof(fs_gstex_plain_glsl), fs_gstex_plain_essl, sizeof(fs_gstex_plain_essl)},
        {fs_gstex_plain_tex_glsl, sizeof(fs_gstex_plain_tex_glsl), fs_gstex_plain_tex_essl,
         sizeof(fs_gstex_plain_tex_essl)},
        {fs_gstex_plain_col_glsl, sizeof(fs_gstex_plain_col_glsl), fs_gstex_plain_col_essl,
         sizeof(fs_gstex_plain_col_essl)},
        {fs_gstex_rdate_glsl, sizeof(fs_gstex_rdate_glsl), fs_gstex_rdate_essl, sizeof(fs_gstex_rdate_essl)},
        {fs_gstex_rblend_glsl, sizeof(fs_gstex_rblend_glsl), fs_gstex_rblend_essl, sizeof(fs_gstex_rblend_essl)},
        {vs_gsscreen_glsl, sizeof(vs_gsscreen_glsl), vs_gsscreen_essl, sizeof(vs_gsscreen_essl)},
        {fs_gsscreen_glsl, sizeof(fs_gsscreen_glsl), fs_gsscreen_essl, sizeof(fs_gsscreen_essl)},
        {vs_modellit_glsl, sizeof(vs_modellit_glsl), vs_modellit_essl, sizeof(vs_modellit_essl)},
        {vs_modeltex_glsl, sizeof(vs_modeltex_glsl), vs_modeltex_essl, sizeof(vs_modeltex_essl)},
        {vs_modelfur_glsl, sizeof(vs_modelfur_glsl), vs_modelfur_essl, sizeof(vs_modelfur_essl)},
        {fs_modelfur_glsl, sizeof(fs_modelfur_glsl), fs_modelfur_essl, sizeof(fs_modelfur_essl)},
        {fs_modelfur_pack_glsl, sizeof(fs_modelfur_pack_glsl), fs_modelfur_pack_essl, sizeof(fs_modelfur_pack_essl)},
        {fs_modeltex_glsl, sizeof(fs_modeltex_glsl), fs_modeltex_essl, sizeof(fs_modeltex_essl)},
        {fs_modeltex_geq_glsl, sizeof(fs_modeltex_geq_glsl), fs_modeltex_geq_essl, sizeof(fs_modeltex_geq_essl)},
        {fs_modeltex_ref_glsl, sizeof(fs_modeltex_ref_glsl), fs_modeltex_ref_essl, sizeof(fs_modeltex_ref_essl)},
        {fs_modeltex_xfade_glsl, sizeof(fs_modeltex_xfade_glsl), fs_modeltex_xfade_essl,
         sizeof(fs_modeltex_xfade_essl)},
        {fs_modeltex_xfadeg_glsl, sizeof(fs_modeltex_xfadeg_glsl), fs_modeltex_xfadeg_essl,
         sizeof(fs_modeltex_xfadeg_essl)},
        {fs_modeltex_xfadeg2_glsl, sizeof(fs_modeltex_xfadeg2_glsl), fs_modeltex_xfadeg2_essl,
         sizeof(fs_modeltex_xfadeg2_essl)},
        {fs_modeltex_xfader_glsl, sizeof(fs_modeltex_xfader_glsl), fs_modeltex_xfader_essl,
         sizeof(fs_modeltex_xfader_essl)},
        {fs_modeltex_xfader2_glsl, sizeof(fs_modeltex_xfader2_glsl), fs_modeltex_xfader2_essl,
         sizeof(fs_modeltex_xfader2_essl)},
        {fs_modeltex_bandg_glsl, sizeof(fs_modeltex_bandg_glsl), fs_modeltex_bandg_essl,
         sizeof(fs_modeltex_bandg_essl)},
        {fs_modeltex_bandg2_glsl, sizeof(fs_modeltex_bandg2_glsl), fs_modeltex_bandg2_essl,
         sizeof(fs_modeltex_bandg2_essl)},
        {fs_modeltex_bandn_glsl, sizeof(fs_modeltex_bandn_glsl), fs_modeltex_bandn_essl,
         sizeof(fs_modeltex_bandn_essl)},
        {fs_modeltex_geqf_glsl, sizeof(fs_modeltex_geqf_glsl), fs_modeltex_geqf_essl, sizeof(fs_modeltex_geqf_essl)},
        {fs_modeltex_geqf0_glsl, sizeof(fs_modeltex_geqf0_glsl), fs_modeltex_geqf0_essl,
         sizeof(fs_modeltex_geqf0_essl)},
        {fs_modeltex_reff_glsl, sizeof(fs_modeltex_reff_glsl), fs_modeltex_reff_essl, sizeof(fs_modeltex_reff_essl)},
        {fs_modeltex_reff0_glsl, sizeof(fs_modeltex_reff0_glsl), fs_modeltex_reff0_essl,
         sizeof(fs_modeltex_reff0_essl)},
        {fs_modeltex_geqfe_glsl, sizeof(fs_modeltex_geqfe_glsl), fs_modeltex_geqfe_essl,
         sizeof(fs_modeltex_geqfe_essl)},
        {fs_modeltex_geqfe0_glsl, sizeof(fs_modeltex_geqfe0_glsl), fs_modeltex_geqfe0_essl,
         sizeof(fs_modeltex_geqfe0_essl)},
        {fs_modeltex_geqfu_glsl, sizeof(fs_modeltex_geqfu_glsl), fs_modeltex_geqfu_essl,
         sizeof(fs_modeltex_geqfu_essl)},
        {fs_modeltex_geqfu0_glsl, sizeof(fs_modeltex_geqfu0_glsl), fs_modeltex_geqfu0_essl,
         sizeof(fs_modeltex_geqfu0_essl)},
        {fs_modeltex_geqfeu_glsl, sizeof(fs_modeltex_geqfeu_glsl), fs_modeltex_geqfeu_essl,
         sizeof(fs_modeltex_geqfeu_essl)},
        {fs_modeltex_geqfeu0_glsl, sizeof(fs_modeltex_geqfeu0_glsl), fs_modeltex_geqfeu0_essl,
         sizeof(fs_modeltex_geqfeu0_essl)},
        {fs_modeltex_reffe_glsl, sizeof(fs_modeltex_reffe_glsl), fs_modeltex_reffe_essl,
         sizeof(fs_modeltex_reffe_essl)},
        {fs_modeltex_reffe0_glsl, sizeof(fs_modeltex_reffe0_glsl), fs_modeltex_reffe0_essl,
         sizeof(fs_modeltex_reffe0_essl)},
        {fs_modeltex_geqa_glsl, sizeof(fs_modeltex_geqa_glsl), fs_modeltex_geqa_essl, sizeof(fs_modeltex_geqa_essl)},
        {fs_modeltex_refa_glsl, sizeof(fs_modeltex_refa_glsl), fs_modeltex_refa_essl, sizeof(fs_modeltex_refa_essl)},
        {fs_modeltex_geqfa_glsl, sizeof(fs_modeltex_geqfa_glsl), fs_modeltex_geqfa_essl,
         sizeof(fs_modeltex_geqfa_essl)},
        {fs_modeltex_reffa_glsl, sizeof(fs_modeltex_reffa_glsl), fs_modeltex_reffa_essl,
         sizeof(fs_modeltex_reffa_essl)},
        {fs_modeltex_geqfea_glsl, sizeof(fs_modeltex_geqfea_glsl), fs_modeltex_geqfea_essl,
         sizeof(fs_modeltex_geqfea_essl)},
        {fs_modeltex_geqfua_glsl, sizeof(fs_modeltex_geqfua_glsl), fs_modeltex_geqfua_essl,
         sizeof(fs_modeltex_geqfua_essl)},
        {fs_modeltex_geqfeua_glsl, sizeof(fs_modeltex_geqfeua_glsl), fs_modeltex_geqfeua_essl,
         sizeof(fs_modeltex_geqfeua_essl)},
        {fs_modeltex_reffea_glsl, sizeof(fs_modeltex_reffea_glsl), fs_modeltex_reffea_essl,
         sizeof(fs_modeltex_reffea_essl)},
        {fs_modeltex_geqa2_glsl, sizeof(fs_modeltex_geqa2_glsl), fs_modeltex_geqa2_essl,
         sizeof(fs_modeltex_geqa2_essl)},
        {fs_modeltex_refa2_glsl, sizeof(fs_modeltex_refa2_glsl), fs_modeltex_refa2_essl,
         sizeof(fs_modeltex_refa2_essl)},
        {fs_modeltex_geqfa2_glsl, sizeof(fs_modeltex_geqfa2_glsl), fs_modeltex_geqfa2_essl,
         sizeof(fs_modeltex_geqfa2_essl)},
        {fs_modeltex_reffa2_glsl, sizeof(fs_modeltex_reffa2_glsl), fs_modeltex_reffa2_essl,
         sizeof(fs_modeltex_reffa2_essl)},
        {fs_modeltex_geqfea2_glsl, sizeof(fs_modeltex_geqfea2_glsl), fs_modeltex_geqfea2_essl,
         sizeof(fs_modeltex_geqfea2_essl)},
        {fs_modeltex_geqfua2_glsl, sizeof(fs_modeltex_geqfua2_glsl), fs_modeltex_geqfua2_essl,
         sizeof(fs_modeltex_geqfua2_essl)},
        {fs_modeltex_geqfeua2_glsl, sizeof(fs_modeltex_geqfeua2_glsl), fs_modeltex_geqfeua2_essl,
         sizeof(fs_modeltex_geqfeua2_essl)},
        {fs_modeltex_reffea2_glsl, sizeof(fs_modeltex_reffea2_glsl), fs_modeltex_reffea2_essl,
         sizeof(fs_modeltex_reffea2_essl)},
        {vs_gsclip_glsl, sizeof(vs_gsclip_glsl), vs_gsclip_essl, sizeof(vs_gsclip_essl)},
        {vs_gsclip_tex_glsl, sizeof(vs_gsclip_tex_glsl), vs_gsclip_tex_essl, sizeof(vs_gsclip_tex_essl)},
        {fs_gsdepth_glsl, sizeof(fs_gsdepth_glsl), fs_gsdepth_essl, sizeof(fs_gsdepth_essl)},
        {fs_gsshadow_glsl, sizeof(fs_gsshadow_glsl), fs_gsshadow_essl, sizeof(fs_gsshadow_essl)},
        {fs_gshaze_glsl, sizeof(fs_gshaze_glsl), fs_gshaze_essl, sizeof(fs_gshaze_essl)},
        {fs_gsfade_glsl, sizeof(fs_gsfade_glsl), fs_gsfade_essl, sizeof(fs_gsfade_essl)},
        {vs_gsfadeprism_glsl, sizeof(vs_gsfadeprism_glsl), vs_gsfadeprism_essl, sizeof(vs_gsfadeprism_essl)},
        {fs_gsfadeprism_glsl, sizeof(fs_gsfadeprism_glsl), fs_gsfadeprism_essl, sizeof(fs_gsfadeprism_essl)},
        {fs_gssoftdown_glsl, sizeof(fs_gssoftdown_glsl), fs_gssoftdown_essl, sizeof(fs_gssoftdown_essl)},
        {fs_gssoftblur_glsl, sizeof(fs_gssoftblur_glsl), fs_gssoftblur_essl, sizeof(fs_gssoftblur_essl)},
        {fs_gssoftup_glsl, sizeof(fs_gssoftup_glsl), fs_gssoftup_essl, sizeof(fs_gssoftup_essl)},
        {fs_downscale_glsl, sizeof(fs_downscale_glsl), fs_downscale_essl, sizeof(fs_downscale_essl)},
        {fs_downscale_rgba_glsl, sizeof(fs_downscale_rgba_glsl), fs_downscale_rgba_essl,
         sizeof(fs_downscale_rgba_essl)},
        {fs_fxaa_glsl, sizeof(fs_fxaa_glsl), fs_fxaa_essl, sizeof(fs_fxaa_essl)},
        {vs_smaa_edge_glsl, sizeof(vs_smaa_edge_glsl), vs_smaa_edge_essl, sizeof(vs_smaa_edge_essl)},
        {fs_smaa_edge_glsl, sizeof(fs_smaa_edge_glsl), fs_smaa_edge_essl, sizeof(fs_smaa_edge_essl)},
        {vs_smaa_weight_glsl, sizeof(vs_smaa_weight_glsl), vs_smaa_weight_essl, sizeof(vs_smaa_weight_essl)},
        {fs_smaa_weight_glsl, sizeof(fs_smaa_weight_glsl), fs_smaa_weight_essl, sizeof(fs_smaa_weight_essl)},
        {vs_smaa_blend_glsl, sizeof(vs_smaa_blend_glsl), vs_smaa_blend_essl, sizeof(vs_smaa_blend_essl)},
        {fs_smaa_blend_glsl, sizeof(fs_smaa_blend_glsl), fs_smaa_blend_essl, sizeof(fs_smaa_blend_essl)},
        {vs_eyehalo_glsl, sizeof(vs_eyehalo_glsl), vs_eyehalo_essl, sizeof(vs_eyehalo_essl)},
        {fs_eyehalo_glsl, sizeof(fs_eyehalo_glsl), fs_eyehalo_essl, sizeof(fs_eyehalo_essl)},
        {fs_eyeblur_glsl, sizeof(fs_eyeblur_glsl), fs_eyeblur_essl, sizeof(fs_eyeblur_essl)},
        {fs_photoimage_glsl, sizeof(fs_photoimage_glsl), fs_photoimage_essl, sizeof(fs_photoimage_essl)},
        {fs_ptclhalf_glsl, sizeof(fs_ptclhalf_glsl), fs_ptclhalf_essl, sizeof(fs_ptclhalf_essl)},
        {fs_ptclhalf_lean_glsl, sizeof(fs_ptclhalf_lean_glsl), fs_ptclhalf_lean_essl, sizeof(fs_ptclhalf_lean_essl)},
        {fs_ptcldepth_glsl, sizeof(fs_ptcldepth_glsl), fs_ptcldepth_essl, sizeof(fs_ptcldepth_essl)},
        {fs_ptclcomp_glsl, sizeof(fs_ptclcomp_glsl), fs_ptclcomp_essl, sizeof(fs_ptclcomp_essl)},
        {fs_ptclcomp_t_glsl, sizeof(fs_ptclcomp_t_glsl), fs_ptclcomp_t_essl, sizeof(fs_ptclcomp_t_essl)},
        {fs_ptclcomp_k_glsl, sizeof(fs_ptclcomp_k_glsl), fs_ptclcomp_k_essl, sizeof(fs_ptclcomp_k_essl)},
        {fs_ptclmix_glsl, sizeof(fs_ptclmix_glsl), fs_ptclmix_essl, sizeof(fs_ptclmix_essl)},
        {fs_ptclblock_glsl, sizeof(fs_ptclblock_glsl), fs_ptclblock_essl, sizeof(fs_ptclblock_essl)},
    };
    for (const Entry& e : kTable)
        if (e.glslSize == size && std::memcmp(e.glsl, data, size) == 0) {
            data = e.essl;
            size = e.esslSize;
            return;
        }
}
#endif

inline bgfx::ProgramHandle createProgram(const uint8_t* vsDx, uint32_t vsDxSz, const uint8_t* fsDx, uint32_t fsDxSz,
                                         const uint8_t* vsSp, uint32_t vsSpSz, const uint8_t* fsSp, uint32_t fsSpSz,
                                         const uint8_t* vsGl, uint32_t vsGlSz, const uint8_t* fsGl, uint32_t fsGlSz) {
    bgfx::RendererType::Enum type = bgfx::getRendererType();
    const uint8_t* vsData;
    uint32_t vsSize;
    const uint8_t* fsData;
    uint32_t fsSize;
    switch (type) {
    case bgfx::RendererType::Direct3D11:
    case bgfx::RendererType::Direct3D12:
        vsData = vsDx;
        vsSize = vsDxSz;
        fsData = fsDx;
        fsSize = fsDxSz;
        break;
    case bgfx::RendererType::Vulkan:
        vsData = vsSp;
        vsSize = vsSpSz;
        fsData = fsSp;
        fsSize = fsSpSz;
        break;
    default:
#ifdef __ANDROID__
        if (type == bgfx::RendererType::OpenGLES) {
            esslOf(vsGl, vsGlSz);
            esslOf(fsGl, fsGlSz);
        }
#endif
        return bgfx::createProgram(bgfx::createShader(glslWithUniforms(vsGl, vsGlSz, vsSp, vsSpSz)),
                                   bgfx::createShader(glslWithUniforms(fsGl, fsGlSz, fsSp, fsSpSz)), true);
    }
    bgfx::ShaderHandle vsh = bgfx::createShader(bgfx::copy(vsData, vsSize));
    bgfx::ShaderHandle fsh = bgfx::createShader(bgfx::copy(fsData, fsSize));
    return bgfx::createProgram(vsh, fsh, true);
}
}

inline bgfx::ProgramHandle createColorProgram() {
    return detail::createProgram(vs_color_dx11, sizeof(vs_color_dx11), fs_color_dx11, sizeof(fs_color_dx11),
                                 vs_color_spirv, sizeof(vs_color_spirv), fs_color_spirv, sizeof(fs_color_spirv),
                                 vs_color_glsl, sizeof(vs_color_glsl), fs_color_glsl, sizeof(fs_color_glsl));
}

inline bgfx::ProgramHandle createBlitProgram() {
    return detail::createProgram(vs_blit_dx11, sizeof(vs_blit_dx11), fs_blit_dx11, sizeof(fs_blit_dx11), vs_blit_spirv,
                                 sizeof(vs_blit_spirv), fs_blit_spirv, sizeof(fs_blit_spirv), vs_blit_glsl,
                                 sizeof(vs_blit_glsl), fs_blit_glsl, sizeof(fs_blit_glsl));
}

inline bgfx::ProgramHandle createDownscaleProgram() {
    return detail::createProgram(vs_blit_dx11, sizeof(vs_blit_dx11), fs_downscale_dx11, sizeof(fs_downscale_dx11),
                                 vs_blit_spirv, sizeof(vs_blit_spirv), fs_downscale_spirv, sizeof(fs_downscale_spirv),
                                 vs_blit_glsl, sizeof(vs_blit_glsl), fs_downscale_glsl, sizeof(fs_downscale_glsl));
}

inline bgfx::ProgramHandle createDownscaleRgbaProgram() {
    return detail::createProgram(vs_blit_dx11, sizeof(vs_blit_dx11), fs_downscale_rgba_dx11,
                                 sizeof(fs_downscale_rgba_dx11), vs_blit_spirv, sizeof(vs_blit_spirv),
                                 fs_downscale_rgba_spirv, sizeof(fs_downscale_rgba_spirv), vs_blit_glsl,
                                 sizeof(vs_blit_glsl), fs_downscale_rgba_glsl, sizeof(fs_downscale_rgba_glsl));
}

inline bgfx::ProgramHandle createTexturedProgram() {
    return detail::createProgram(vs_textured_dx11, sizeof(vs_textured_dx11), fs_textured_dx11, sizeof(fs_textured_dx11),
                                 vs_textured_spirv, sizeof(vs_textured_spirv), fs_textured_spirv,
                                 sizeof(fs_textured_spirv), vs_textured_glsl, sizeof(vs_textured_glsl),
                                 fs_textured_glsl, sizeof(fs_textured_glsl));
}

inline bgfx::ProgramHandle createModelLitProgram() {
    return detail::createProgram(vs_modellit_dx11, sizeof(vs_modellit_dx11), fs_modeltex_dx11, sizeof(fs_modeltex_dx11),
                                 vs_modellit_spirv, sizeof(vs_modellit_spirv), fs_modeltex_spirv,
                                 sizeof(fs_modeltex_spirv), vs_modellit_glsl, sizeof(vs_modellit_glsl),
                                 fs_modeltex_glsl, sizeof(fs_modeltex_glsl));
}

inline bgfx::ProgramHandle createModelTexProgram() {
    return detail::createProgram(vs_modeltex_dx11, sizeof(vs_modeltex_dx11), fs_modeltex_dx11, sizeof(fs_modeltex_dx11),
                                 vs_modeltex_spirv, sizeof(vs_modeltex_spirv), fs_modeltex_spirv,
                                 sizeof(fs_modeltex_spirv), vs_modeltex_glsl, sizeof(vs_modeltex_glsl),
                                 fs_modeltex_glsl, sizeof(fs_modeltex_glsl));
}

// vs_modelfur + fs_modelfur, or with `pack` fs_modelfur_pack: a sheet between two fur shells (fur_layers,
// GsMeshBackend::furPasses).
inline bgfx::ProgramHandle createModelFurProgram(bool pack) {
    if (pack)
        return detail::createProgram(vs_modelfur_dx11, sizeof(vs_modelfur_dx11), fs_modelfur_pack_dx11,
                                     sizeof(fs_modelfur_pack_dx11), vs_modelfur_spirv, sizeof(vs_modelfur_spirv),
                                     fs_modelfur_pack_spirv, sizeof(fs_modelfur_pack_spirv), vs_modelfur_glsl,
                                     sizeof(vs_modelfur_glsl), fs_modelfur_pack_glsl, sizeof(fs_modelfur_pack_glsl));
    return detail::createProgram(vs_modelfur_dx11, sizeof(vs_modelfur_dx11), fs_modelfur_dx11, sizeof(fs_modelfur_dx11),
                                 vs_modelfur_spirv, sizeof(vs_modelfur_spirv), fs_modelfur_spirv,
                                 sizeof(fs_modelfur_spirv), vs_modelfur_glsl, sizeof(vs_modelfur_glsl),
                                 fs_modelfur_glsl, sizeof(fs_modelfur_glsl));
}

// vs_modellit (lit) or vs_modeltex + fs_modeltex_xfade: a draw of a lod_crossfade fade (GsMeshBackend::xfadeProgram).
inline bgfx::ProgramHandle createModelXfadeProgram(bool lit) {
    return detail::createProgram(lit ? vs_modellit_dx11 : vs_modeltex_dx11,
                                 lit ? sizeof(vs_modellit_dx11) : sizeof(vs_modeltex_dx11), fs_modeltex_xfade_dx11,
                                 sizeof(fs_modeltex_xfade_dx11), lit ? vs_modellit_spirv : vs_modeltex_spirv,
                                 lit ? sizeof(vs_modellit_spirv) : sizeof(vs_modeltex_spirv), fs_modeltex_xfade_spirv,
                                 sizeof(fs_modeltex_xfade_spirv), lit ? vs_modellit_glsl : vs_modeltex_glsl,
                                 lit ? sizeof(vs_modellit_glsl) : sizeof(vs_modeltex_glsl), fs_modeltex_xfade_glsl,
                                 sizeof(fs_modeltex_xfade_glsl));
}

// createModelXfadeProgram's forms for a draw with the near clip and the affine GS Z on, in front of the eye
// (GsMeshBackend::modelProgramFor): `form` 0 fs_modeltex_xfadeg (ATST GEQUAL), 1 _xfader (no alpha test), 2 _bandg and
// 3 _bandn (MODELTEX_MASK 1 and 2); `taps2`: _xfadeg2, _xfader2, _bandg2 for two anisotropy taps.
inline bgfx::ProgramHandle createModelXfadeForm(bool lit, int form, bool taps2) {
    const char* off = std::getenv("AOM_MODELTEX_VARIANTS");
    if (off != nullptr && std::strcmp(off, "0") == 0)
        return BGFX_INVALID_HANDLE;
    struct Fs {
        const uint8_t *dx, *sp, *gl;
        uint32_t dxSz, spSz, glSz;
    };
#define AOM_MODELTEX_FS(n)                                                                                             \
    {                                                                                                                  \
        n##_dx11, n##_spirv, n##_glsl, sizeof(n##_dx11), sizeof(n##_spirv), sizeof(n##_glsl)                           \
    }
    const Fs kForms[2][4] = {{AOM_MODELTEX_FS(fs_modeltex_xfadeg), AOM_MODELTEX_FS(fs_modeltex_xfader),
                              AOM_MODELTEX_FS(fs_modeltex_bandg), AOM_MODELTEX_FS(fs_modeltex_bandn)},
                             {AOM_MODELTEX_FS(fs_modeltex_xfadeg2), AOM_MODELTEX_FS(fs_modeltex_xfader2),
                              AOM_MODELTEX_FS(fs_modeltex_bandg2), AOM_MODELTEX_FS(fs_modeltex_bandn)}};
#undef AOM_MODELTEX_FS
    const Fs& f = kForms[taps2 ? 1 : 0][form];
    return detail::createProgram(lit ? vs_modellit_dx11 : vs_modeltex_dx11,
                                 lit ? sizeof(vs_modellit_dx11) : sizeof(vs_modeltex_dx11), f.dx, f.dxSz,
                                 lit ? vs_modellit_spirv : vs_modeltex_spirv,
                                 lit ? sizeof(vs_modellit_spirv) : sizeof(vs_modeltex_spirv), f.sp, f.spSz,
                                 lit ? vs_modellit_glsl : vs_modeltex_glsl,
                                 lit ? sizeof(vs_modellit_glsl) : sizeof(vs_modeltex_glsl), f.gl, f.glSz);
}

// vs_modellit (lit) or vs_modeltex + fs_modeltex_geq (geq) or fs_modeltex_ref, unless AOM_MODELTEX_VARIANTS=0:
// fs_modeltex for the draws that set none of the uniforms these leave out (GsMeshBackend::modelProgramFor).
inline bgfx::ProgramHandle createModelVariantProgram(bool lit, bool geq) {
    const char* off = std::getenv("AOM_MODELTEX_VARIANTS");
    if (off != nullptr && std::strcmp(off, "0") == 0)
        return BGFX_INVALID_HANDLE;
    return detail::createProgram(
        lit ? vs_modellit_dx11 : vs_modeltex_dx11, lit ? sizeof(vs_modellit_dx11) : sizeof(vs_modeltex_dx11),
        geq ? fs_modeltex_geq_dx11 : fs_modeltex_ref_dx11,
        geq ? sizeof(fs_modeltex_geq_dx11) : sizeof(fs_modeltex_ref_dx11), lit ? vs_modellit_spirv : vs_modeltex_spirv,
        lit ? sizeof(vs_modellit_spirv) : sizeof(vs_modeltex_spirv),
        geq ? fs_modeltex_geq_spirv : fs_modeltex_ref_spirv,
        geq ? sizeof(fs_modeltex_geq_spirv) : sizeof(fs_modeltex_ref_spirv), lit ? vs_modellit_glsl : vs_modeltex_glsl,
        lit ? sizeof(vs_modellit_glsl) : sizeof(vs_modeltex_glsl), geq ? fs_modeltex_geq_glsl : fs_modeltex_ref_glsl,
        geq ? sizeof(fs_modeltex_geq_glsl) : sizeof(fs_modeltex_ref_glsl));
}

// createModelVariantProgram's folded form (GsMeshBackend::modelProgramFor): fs_modeltex_geqf / fs_modeltex_reff, or
// with mxl0 fs_modeltex_geqf0 / fs_modeltex_reff0. `form` 1 takes the e form (every vertex in front of the eye), 2
// the u form (a texture that is not RGBA16F; geq only), 3 both. Made whatever AOM_MODELTEX_FOLD says.
inline bgfx::ProgramHandle createModelFoldProgram(bool lit, bool geq, bool mxl0, int form = 0) {
    const char* off = std::getenv("AOM_MODELTEX_VARIANTS");
    if (off != nullptr && std::strcmp(off, "0") == 0)
        return BGFX_INVALID_HANDLE;
    struct Fs {
        const uint8_t *dx, *sp, *gl;
        uint32_t dxSz, spSz, glSz;
    };
#define AOM_MODELTEX_FS(n)                                                                                             \
    {                                                                                                                  \
        n##_dx11, n##_spirv, n##_glsl, sizeof(n##_dx11), sizeof(n##_spirv), sizeof(n##_glsl)                           \
    }
    const Fs kGeq[4][2] = {{AOM_MODELTEX_FS(fs_modeltex_geqf), AOM_MODELTEX_FS(fs_modeltex_geqf0)},
                           {AOM_MODELTEX_FS(fs_modeltex_geqfe), AOM_MODELTEX_FS(fs_modeltex_geqfe0)},
                           {AOM_MODELTEX_FS(fs_modeltex_geqfu), AOM_MODELTEX_FS(fs_modeltex_geqfu0)},
                           {AOM_MODELTEX_FS(fs_modeltex_geqfeu), AOM_MODELTEX_FS(fs_modeltex_geqfeu0)}};
    const Fs kRef[2][2] = {{AOM_MODELTEX_FS(fs_modeltex_reff), AOM_MODELTEX_FS(fs_modeltex_reff0)},
                           {AOM_MODELTEX_FS(fs_modeltex_reffe), AOM_MODELTEX_FS(fs_modeltex_reffe0)}};
#undef AOM_MODELTEX_FS
    if (form < 0 || form > 3 || (!geq && form > 1))
        return BGFX_INVALID_HANDLE;
    const Fs& f = geq ? kGeq[form][mxl0 ? 1 : 0] : kRef[form][mxl0 ? 1 : 0];
    const uint8_t *dx = f.dx, *sp = f.sp, *gl = f.gl;
    const uint32_t dxSz = f.dxSz, spSz = f.spSz, glSz = f.glSz;
    return detail::createProgram(
        lit ? vs_modellit_dx11 : vs_modeltex_dx11, lit ? sizeof(vs_modellit_dx11) : sizeof(vs_modeltex_dx11), dx, dxSz,
        lit ? vs_modellit_spirv : vs_modeltex_spirv, lit ? sizeof(vs_modellit_spirv) : sizeof(vs_modeltex_spirv), sp,
        spSz, lit ? vs_modellit_glsl : vs_modeltex_glsl, lit ? sizeof(vs_modellit_glsl) : sizeof(vs_modeltex_glsl), gl,
        glSz);
}

// The forms of createModelVariantProgram (`fold` false) and createModelFoldProgram (`fold` true, `form` as there, not
// split by mxl0) for a draw whose u_gsLod.x is the anisotropy taps: fs_modeltex_geqa / _refa, fs_modeltex_geqfa /
// _reffa, form 1 fs_modeltex_geqfea / _reffea, 2 fs_modeltex_geqfua, 3 fs_modeltex_geqfeua (GsMeshBackend::aniso).
// `taps2`: their MODELTEX_ANISO 2 forms, fs_modeltex_geqa2 and so on (GsMeshBackend::aniso2).
inline bgfx::ProgramHandle createModelAnisoProgram(bool lit, bool geq, bool fold, int form = 0, bool taps2 = false) {
    const char* off = std::getenv("AOM_MODELTEX_VARIANTS");
    if (off != nullptr && std::strcmp(off, "0") == 0)
        return BGFX_INVALID_HANDLE;
    struct Fs {
        const uint8_t *dx, *sp, *gl;
        uint32_t dxSz, spSz, glSz;
    };
#define AOM_MODELTEX_FS(n)                                                                                             \
    {                                                                                                                  \
        n##_dx11, n##_spirv, n##_glsl, sizeof(n##_dx11), sizeof(n##_spirv), sizeof(n##_glsl)                           \
    }
    const Fs kGeq[2][5] = {
        {AOM_MODELTEX_FS(fs_modeltex_geqa), AOM_MODELTEX_FS(fs_modeltex_geqfa), AOM_MODELTEX_FS(fs_modeltex_geqfea),
         AOM_MODELTEX_FS(fs_modeltex_geqfua), AOM_MODELTEX_FS(fs_modeltex_geqfeua)},
        {AOM_MODELTEX_FS(fs_modeltex_geqa2), AOM_MODELTEX_FS(fs_modeltex_geqfa2), AOM_MODELTEX_FS(fs_modeltex_geqfea2),
         AOM_MODELTEX_FS(fs_modeltex_geqfua2), AOM_MODELTEX_FS(fs_modeltex_geqfeua2)}};
    const Fs kRef[2][3] = {
        {AOM_MODELTEX_FS(fs_modeltex_refa), AOM_MODELTEX_FS(fs_modeltex_reffa), AOM_MODELTEX_FS(fs_modeltex_reffea)},
        {AOM_MODELTEX_FS(fs_modeltex_refa2), AOM_MODELTEX_FS(fs_modeltex_reffa2),
         AOM_MODELTEX_FS(fs_modeltex_reffea2)}};
#undef AOM_MODELTEX_FS
    if (form < 0 || form > 3 || (!geq && form > 1) || (!fold && form != 0))
        return BGFX_INVALID_HANDLE;
    const int t2 = taps2 ? 1 : 0;
    const Fs& f = geq ? kGeq[t2][fold ? 1 + form : 0] : kRef[t2][fold ? 1 + form : 0];
    return detail::createProgram(lit ? vs_modellit_dx11 : vs_modeltex_dx11,
                                 lit ? sizeof(vs_modellit_dx11) : sizeof(vs_modeltex_dx11), f.dx, f.dxSz,
                                 lit ? vs_modellit_spirv : vs_modeltex_spirv,
                                 lit ? sizeof(vs_modellit_spirv) : sizeof(vs_modeltex_spirv), f.sp, f.spSz,
                                 lit ? vs_modellit_glsl : vs_modeltex_glsl,
                                 lit ? sizeof(vs_modellit_glsl) : sizeof(vs_modeltex_glsl), f.gl, f.glSz);
}

inline bgfx::ProgramHandle createGsScreenProgram() {
    return detail::createProgram(vs_gsscreen_dx11, sizeof(vs_gsscreen_dx11), fs_gsscreen_dx11, sizeof(fs_gsscreen_dx11),
                                 vs_gsscreen_spirv, sizeof(vs_gsscreen_spirv), fs_gsscreen_spirv,
                                 sizeof(fs_gsscreen_spirv), vs_gsscreen_glsl, sizeof(vs_gsscreen_glsl),
                                 fs_gsscreen_glsl, sizeof(fs_gsscreen_glsl));
}

inline bgfx::ProgramHandle createGsClipColorProgram() {
    return detail::createProgram(vs_gsclip_dx11, sizeof(vs_gsclip_dx11), fs_color_dx11, sizeof(fs_color_dx11),
                                 vs_gsclip_spirv, sizeof(vs_gsclip_spirv), fs_color_spirv, sizeof(fs_color_spirv),
                                 vs_gsclip_glsl, sizeof(vs_gsclip_glsl), fs_color_glsl, sizeof(fs_color_glsl));
}

inline bgfx::ProgramHandle createGsClipTexProgram() {
    return detail::createProgram(vs_gsclip_tex_dx11, sizeof(vs_gsclip_tex_dx11), fs_gstex_dx11, sizeof(fs_gstex_dx11),
                                 vs_gsclip_tex_spirv, sizeof(vs_gsclip_tex_spirv), fs_gstex_spirv,
                                 sizeof(fs_gstex_spirv), vs_gsclip_tex_glsl, sizeof(vs_gsclip_tex_glsl), fs_gstex_glsl,
                                 sizeof(fs_gstex_glsl));
}

// vs_gsclip_tex + fs_gstex_plain, unless AOM_GSTEX_PLAIN=0: the same arithmetic as fs_gstex for a primitive whose
// u_gsPrim.z and .w are 0, without the destination code that every fragment of fs_gstex carries.
inline bgfx::ProgramHandle createGsClipTexPlainProgram() {
    const char* off = std::getenv("AOM_GSTEX_PLAIN");
    if (off != nullptr && std::strcmp(off, "0") == 0)
        return BGFX_INVALID_HANDLE;
    return detail::createProgram(vs_gsclip_tex_dx11, sizeof(vs_gsclip_tex_dx11), fs_gstex_plain_dx11,
                                 sizeof(fs_gstex_plain_dx11), vs_gsclip_tex_spirv, sizeof(vs_gsclip_tex_spirv),
                                 fs_gstex_plain_spirv, sizeof(fs_gstex_plain_spirv), vs_gsclip_tex_glsl,
                                 sizeof(vs_gsclip_tex_glsl), fs_gstex_plain_glsl, sizeof(fs_gstex_plain_glsl));
}

// vs_gsclip_tex + fs_gstex_plain_tex (`textured`) or fs_gstex_plain_col: fs_gstex_plain for a primitive with no
// GS-grid filter whose alpha test never discards (ATST NEVER drawn as its AFAIL pass, or ALWAYS), without the code
// those leave dead (GsPath1Backend::plainLean).
inline bgfx::ProgramHandle createGsPlainLeanProgram(bool textured) {
    return detail::createProgram(
        vs_gsclip_tex_dx11, sizeof(vs_gsclip_tex_dx11), textured ? fs_gstex_plain_tex_dx11 : fs_gstex_plain_col_dx11,
        textured ? sizeof(fs_gstex_plain_tex_dx11) : sizeof(fs_gstex_plain_col_dx11), vs_gsclip_tex_spirv,
        sizeof(vs_gsclip_tex_spirv), textured ? fs_gstex_plain_tex_spirv : fs_gstex_plain_col_spirv,
        textured ? sizeof(fs_gstex_plain_tex_spirv) : sizeof(fs_gstex_plain_col_spirv), vs_gsclip_tex_glsl,
        sizeof(vs_gsclip_tex_glsl), textured ? fs_gstex_plain_tex_glsl : fs_gstex_plain_col_glsl,
        textured ? sizeof(fs_gstex_plain_tex_glsl) : sizeof(fs_gstex_plain_col_glsl));
}

namespace detail {
// SPIR-V module `w` with the 2D image at binding `binding` turned into input attachment 0, each sample of it a read of
// the fragment's own pixel (OpImageRead at (0, 0)); empty when the module is not one this handles: every use of the
// image is an OpLoad whose every use is an OpSampledImage sampled by an implicit- or explicit-LOD sample.
inline std::vector<uint32_t> spirvSubpassRead(const std::vector<uint32_t>& w, uint32_t binding) {
    enum : uint32_t {
        kOpCapability = 17,
        kOpTypeInt = 21,
        kOpTypeVector = 23,
        kOpTypeImage = 25,
        kOpTypePointer = 32,
        kOpConstant = 43,
        kOpConstantComposite = 44,
        kOpFunction = 54,
        kOpVariable = 59,
        kOpLoad = 61,
        kOpDecorate = 71,
        kOpSampledImage = 86,
        kOpImageSampleImplicitLod = 87,
        kOpImageSampleExplicitLod = 88,
        kOpImageRead = 98,
        kBinding = 33,
        kInputAttachmentIndex = 43,
        kCapabilityInputAttachment = 40,
        kDimSubpassData = 6,
    };
    const size_t n = w.size();
    if (n < 5 || w[0] != 0x07230203u)
        return {};
    struct Ins {
        size_t at;
        uint32_t op, len;
    };
    std::vector<Ins> ins;
    size_t firstFn = 0;
    for (size_t at = 5; at < n;) {
        const uint32_t op = w[at] & 0xFFFFu, len = w[at] >> 16;
        if (len == 0 || at + len > n)
            return {};
        if (op == kOpFunction && firstFn == 0)
            firstFn = ins.size();
        ins.push_back({at, op, len});
        at += len;
    }
    if (firstFn == 0)
        return {};
    const auto find = [&](uint32_t op, uint32_t id) -> const Ins* {
        for (const Ins& i : ins)
            if (i.op == op && i.len > 1 && w[i.at + 1] == id)
                return &i;
        return nullptr;
    };
    uint32_t var = 0, sampledType = 0, intType = 0, v2int = 0;
    size_t varIns = 0;
    for (size_t k = 0; k < firstFn; ++k) {
        const Ins& i = ins[k];
        if (i.op == kOpVariable && i.len == 4 && w[i.at + 3] == 0 /* UniformConstant */) {
            bool bound = false;
            for (const Ins& d : ins)
                bound = bound || (d.op == kOpDecorate && d.len == 4 && w[d.at + 1] == w[i.at + 2] &&
                                  w[d.at + 2] == kBinding && w[d.at + 3] == binding);
            const Ins* ptr = bound ? find(kOpTypePointer, w[i.at + 1]) : nullptr;
            const Ins* img = ptr && ptr->len == 4 ? find(kOpTypeImage, w[ptr->at + 3]) : nullptr;
            // 2D, not depth, arrayed or multisampled, sampled.
            if (img && img->len >= 9 && w[img->at + 3] == 1 && w[img->at + 4] == 0 && w[img->at + 5] == 0 &&
                w[img->at + 6] == 0 && w[img->at + 7] == 1) {
                if (var != 0)
                    return {};
                var = w[i.at + 2];
                varIns = k;
                sampledType = w[img->at + 2];
            }
        } else if (i.op == kOpTypeInt && i.len == 4 && w[i.at + 2] == 32 && w[i.at + 3] == 1) {
            intType = w[i.at + 1];
        }
    }
    if (var == 0)
        return {};
    for (size_t k = 0; k < firstFn && intType != 0; ++k)
        if (ins[k].op == kOpTypeVector && ins[k].len == 4 && w[ins[k].at + 2] == intType && w[ins[k].at + 3] == 2)
            v2int = w[ins[k].at + 1];
    // The loads of the image and the sampled images made from them.
    std::vector<uint32_t> loads, sampled;
    const auto in = [](const std::vector<uint32_t>& v, uint32_t id) {
        for (const uint32_t x : v)
            if (x == id)
                return true;
        return false;
    };
    for (size_t k = firstFn; k < ins.size(); ++k) {
        const Ins& i = ins[k];
        if (i.op == kOpLoad && i.len >= 4 && w[i.at + 3] == var)
            loads.push_back(w[i.at + 2]);
        else if (i.op == kOpSampledImage && i.len == 5 && in(loads, w[i.at + 3]))
            sampled.push_back(w[i.at + 2]);
    }
    if (loads.empty())
        return {};
    // Any other use of them: not handled.
    for (size_t k = firstFn; k < ins.size(); ++k) {
        const Ins& i = ins[k];
        size_t from = 1;
        if (i.op == kOpLoad && w[i.at + 3] == var)
            continue;
        if (i.op == kOpSampledImage && in(loads, w[i.at + 3]))
            from = 4;  // the sampler
        else if ((i.op == kOpImageSampleImplicitLod || i.op == kOpImageSampleExplicitLod) && in(sampled, w[i.at + 3]))
            from = 4;  // the coordinate and image operands
        for (size_t j = from; j < i.len; ++j)
            if (in(loads, w[i.at + j]) || in(sampled, w[i.at + j]) || w[i.at + j] == var)
                return {};
    }
    uint32_t next = w[3];
    std::vector<uint32_t> globals;
    const auto emit = [](std::vector<uint32_t>& o, uint32_t op, std::initializer_list<uint32_t> args) {
        o.push_back(static_cast<uint32_t>((args.size() + 1) << 16) | op);
        o.insert(o.end(), args);
    };
    if (intType == 0) {
        intType = next++;
        emit(globals, kOpTypeInt, {intType, 32, 1});
    }
    if (v2int == 0) {
        v2int = next++;
        emit(globals, kOpTypeVector, {v2int, intType, 2});
    }
    const uint32_t zero = next++, origin = next++, subImg = next++, subPtr = next++;
    emit(globals, kOpConstant, {intType, zero, 0});
    emit(globals, kOpConstantComposite, {v2int, origin, zero, zero});
    emit(globals, kOpTypeImage, {subImg, sampledType, kDimSubpassData, 0, 0, 0, 2, 0 /* Unknown */});
    emit(globals, kOpTypePointer, {subPtr, 0 /* UniformConstant */, subImg});
    emit(globals, kOpVariable, {subPtr, var, 0});

    std::vector<uint32_t> out(w.begin(), w.begin() + 5);
    out[3] = next;
    bool capDone = false;
    for (size_t k = 0; k < ins.size(); ++k) {
        const Ins& i = ins[k];
        const uint32_t* p = &w[i.at];
        if (!capDone && i.op != kOpCapability) {
            emit(out, kOpCapability, {kCapabilityInputAttachment});
            capDone = true;
        }
        if (k == firstFn)
            out.insert(out.end(), globals.begin(), globals.end());
        if (k == varIns)
            continue;
        if (i.op == kOpCapability && p[1] == kCapabilityInputAttachment)
            continue;
        if (k >= firstFn && i.op == kOpLoad && p[3] == var) {
            out.insert(out.end(), p, p + i.len);
            out[out.size() - i.len + 1] = subImg;
            continue;
        }
        if (k >= firstFn && i.op == kOpSampledImage && in(loads, p[3]))
            continue;
        if (k >= firstFn && (i.op == kOpImageSampleImplicitLod || i.op == kOpImageSampleExplicitLod) &&
            in(sampled, p[3])) {
            uint32_t image = 0;
            for (const Ins& s : ins)
                if (s.op == kOpSampledImage && s.len == 5 && w[s.at + 2] == p[3])
                    image = w[s.at + 3];
            emit(out, kOpImageRead, {p[1], p[2], image, origin});
            continue;
        }
        out.insert(out.end(), p, p + i.len);
        if (i.op == kOpDecorate && p[1] == var && p[2] == kBinding)
            emit(out, kOpDecorate, {var, kInputAttachmentIndex, 0});
    }
    return out;
}

// A SPIR-V shader binary with sampler `name`'s texture made input attachment 0 (spirvSubpassRead), or nullptr.
inline const bgfx::Memory* spirvInputAttachment(const uint8_t* d, uint32_t sz, const char* name) {
    const uint8_t ver = sz >= 4 ? d[3] : 0;
    const uint32_t head = ver >= 6 ? 12 : 8;
    const uint32_t at = uniformTableEnd(d, sz, head, ver);
    if (at == 0 || at + 4 > sz)
        return nullptr;
    uint32_t binding = ~0u;
    const uint32_t fixed = 1 + 1 + 2 + 2 + (ver >= 8 ? 2 : 0) + (ver >= 10 ? 2 : 0);
    for (uint32_t u = head + 2; u < at; u += 1 + d[u] + fixed)
        if (d[u] == std::strlen(name) && std::memcmp(d + u + 1, name, d[u]) == 0)
            binding = d[u + 1 + d[u] + 2] | (d[u + 1 + d[u] + 3] << 8);
    const uint32_t codeSz = d[at] | (d[at + 1] << 8) | (d[at + 2] << 16) | (static_cast<uint32_t>(d[at + 3]) << 24);
    if (binding == ~0u || codeSz % 4 != 0 || at + 4 + codeSz > sz)
        return nullptr;
    std::vector<uint32_t> w(codeSz / 4);
    std::memcpy(w.data(), d + at + 4, codeSz);
    const std::vector<uint32_t> code = spirvSubpassRead(w, binding);
    if (code.empty())
        return nullptr;
    const uint32_t n = static_cast<uint32_t>(code.size() * 4);
    const uint32_t rest = sz - (at + 4 + codeSz);
    const bgfx::Memory* m = bgfx::alloc(at + 4 + n + rest);
    std::memcpy(m->data, d, at);
    const uint8_t len[4] = {static_cast<uint8_t>(n), static_cast<uint8_t>(n >> 8), static_cast<uint8_t>(n >> 16),
                            static_cast<uint8_t>(n >> 24)};
    std::memcpy(m->data + at, len, 4);
    std::memcpy(m->data + at + 4, code.data(), n);
    std::memcpy(m->data + at + 4 + n, d + at + 4 + codeSz, rest);
    return m;
}
}  // namespace detail

#ifdef __ANDROID__
namespace detail {
// The extension `name` on this device's OpenGL ES (a context of our own, as bgfx's lives on its render thread).
inline bool glesExtension(const char* name) {
    EGLDisplay dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (dpy == EGL_NO_DISPLAY || !eglInitialize(dpy, nullptr, nullptr))
        return false;
    const EGLint cfgAttr[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_NONE};
    EGLConfig cfg;
    EGLint n = 0;
    if (!eglChooseConfig(dpy, cfgAttr, &cfg, 1, &n) || n < 1)
        return false;
    const EGLint ctxAttr[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    const EGLint pbAttr[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE};
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctxAttr);
    EGLSurface surf = eglCreatePbufferSurface(dpy, cfg, pbAttr);
    EGLDisplay oldDpy = eglGetCurrentDisplay();
    EGLContext oldCtx = eglGetCurrentContext();
    EGLSurface oldDraw = eglGetCurrentSurface(EGL_DRAW), oldRead = eglGetCurrentSurface(EGL_READ);
    bool found = false;
    if (ctx != EGL_NO_CONTEXT && surf != EGL_NO_SURFACE && eglMakeCurrent(dpy, surf, surf, ctx)) {
        using GetStringi = const unsigned char* (*)(unsigned, unsigned);
        using GetIntegerv = void (*)(unsigned, int*);
        const auto getStringi = reinterpret_cast<GetStringi>(eglGetProcAddress("glGetStringi"));
        const auto getIntegerv = reinterpret_cast<GetIntegerv>(eglGetProcAddress("glGetIntegerv"));
        int count = 0;
        if (getStringi && getIntegerv)
            getIntegerv(0x821D /* GL_NUM_EXTENSIONS */, &count);
        for (int i = 0; i < count && !found; ++i) {
            const unsigned char* e = getStringi(0x1F03 /* GL_EXTENSIONS */, static_cast<unsigned>(i));
            found = e && std::strcmp(reinterpret_cast<const char*>(e), name) == 0;
        }
        if (oldCtx != EGL_NO_CONTEXT)
            eglMakeCurrent(oldDpy, oldDraw, oldRead, oldCtx);
        else
            eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    }
    if (surf != EGL_NO_SURFACE)
        eglDestroySurface(dpy, surf);
    if (ctx != EGL_NO_CONTEXT)
        eglDestroyContext(dpy, ctx);
    return found;
}

// GL_EXT_shader_framebuffer_fetch, unless AOM_GLES_FB_FETCH=0.
inline bool glesFramebufferFetch() {
    const char* off = std::getenv("AOM_GLES_FB_FETCH");
    if (off && std::strcmp(off, "0") == 0)
        return false;
    return glesExtension("GL_EXT_shader_framebuffer_fetch");
}

// An essl binary with each of `swaps` (from, to; every `from` exactly once in the code) applied and `head`
// put first, or nullptr when the text is not the one expected.
inline const bgfx::Memory* esslPatched(const uint8_t* d, uint32_t sz, const char* const (*swaps)[2], size_t nSwaps,
                                       const char* head) {
    const uint8_t ver = sz >= 4 ? d[3] : 0;
    const uint32_t at = uniformTableEnd(d, sz, ver >= 6 ? 12 : 8, ver);
    if (at == 0 || at + 4 > sz)
        return nullptr;
    const uint32_t codeSz = d[at] | (d[at + 1] << 8) | (d[at + 2] << 16) | (static_cast<uint32_t>(d[at + 3]) << 24);
    if (at + 4 + codeSz > sz)
        return nullptr;
    std::string code(reinterpret_cast<const char*>(d + at + 4), codeSz);
    const auto swap = [&code](const char* from, const char* to) {
        const size_t p = code.find(from);
        if (p == std::string::npos || code.find(from, p + 1) != std::string::npos)
            return false;
        code.replace(p, std::strlen(from), to);
        return true;
    };
    for (size_t i = 0; i < nSwaps; ++i)
        if (!swap(swaps[i][0], swaps[i][1]))
            return nullptr;
    code.insert(0, head);
    const uint32_t n = static_cast<uint32_t>(code.size());
    const uint32_t rest = sz - (at + 4 + codeSz);
    const bgfx::Memory* m = bgfx::alloc(at + 4 + n + rest);
    std::memcpy(m->data, d, at);
    const uint8_t len[4] = {static_cast<uint8_t>(n), static_cast<uint8_t>(n >> 8), static_cast<uint8_t>(n >> 16),
                            static_cast<uint8_t>(n >> 24)};
    std::memcpy(m->data + at, len, 4);
    std::memcpy(m->data + at + 4, code.data(), n);
    std::memcpy(m->data + at + 4 + n, d + at + 4 + codeSz, rest);
    return m;
}

// fs_gstex's essl with s_dstColor's read replaced by the fragment's own pixel of the bound target.
inline const bgfx::Memory* esslDstFetch(const uint8_t* d, uint32_t sz) {
    static const char* const kSwaps[][2] = {
        {"out mediump vec4 bgfx_FragColor;", "inout mediump vec4 bgfx_FragColor;"},
        {"texture (s_dstColor, (gl_FragCoord.xy * u_viewTexel.xy))", "bgfx_FragColor"},
    };
    // The same read inside a longer expression, which shaderc's essl writer breaks over three lines (fs_gstex_rblend).
    static const char* const kSwapsSplit[][2] = {
        {"out mediump vec4 bgfx_FragColor;", "inout mediump vec4 bgfx_FragColor;"},
        {"texture (s_dstColor, \n    (gl_FragCoord.xy * u_viewTexel.xy)\n  )", "bgfx_FragColor"},
    };
    static const char* const kHead = "#version 300 es\n#extension GL_EXT_shader_framebuffer_fetch : require\n";
    const bgfx::Memory* m = esslPatched(d, sz, kSwaps, 2, kHead);
    return m ? m : esslPatched(d, sz, kSwapsSplit, 2, kHead);
}
}  // namespace detail
#endif

// OpenGL ES with GL_EXT_shader_framebuffer_fetch, or Vulkan unless AOM_VK_FB_FETCH=0 (the target's colour as an input
// attachment, tools/patches/bgfx_vk_input_attachment.patch): vs_gsclip_tex + fs_gstex reading the destination from
// the bound target, so a destination reader draws without a copy of its target. Invalid elsewhere.
// `fsSpirv` / `fsEssl`: fs_gstex or one of its reader variants (fs_gstex_rdate, fs_gstex_rblend).
inline bgfx::ProgramHandle createGsClipTexFetchProgram(const uint8_t* fsSpirv = fs_gstex_spirv,
                                                       uint32_t fsSpirvSz = sizeof(fs_gstex_spirv),
                                                       [[maybe_unused]] const uint8_t* fsEssl = nullptr,
                                                       [[maybe_unused]] uint32_t fsEsslSz = 0) {
    if (bgfx::getRendererType() == bgfx::RendererType::Vulkan) {
        const char* off = std::getenv("AOM_VK_FB_FETCH");
        if (off != nullptr && std::strcmp(off, "0") == 0)
            return BGFX_INVALID_HANDLE;
        const bgfx::Memory* fs = detail::spirvInputAttachment(fsSpirv, fsSpirvSz, "s_dstColor");
        if (fs == nullptr)
            return BGFX_INVALID_HANDLE;
        return bgfx::createProgram(bgfx::createShader(bgfx::copy(vs_gsclip_tex_spirv, sizeof(vs_gsclip_tex_spirv))),
                                   bgfx::createShader(fs), true);
    }
#ifdef __ANDROID__
    if (bgfx::getRendererType() != bgfx::RendererType::OpenGLES || !detail::glesFramebufferFetch())
        return BGFX_INVALID_HANDLE;
    const bgfx::Memory* fs =
        fsEssl ? detail::esslDstFetch(fsEssl, fsEsslSz) : detail::esslDstFetch(fs_gstex_essl, sizeof(fs_gstex_essl));
    if (fs == nullptr)
        return BGFX_INVALID_HANDLE;
    const uint8_t* vs = vs_gsclip_tex_glsl;
    uint32_t vsSz = sizeof(vs_gsclip_tex_glsl);
    detail::esslOf(vs, vsSz);
    return bgfx::createProgram(
        bgfx::createShader(detail::glslWithUniforms(vs, vsSz, vs_gsclip_tex_spirv, sizeof(vs_gsclip_tex_spirv))),
        bgfx::createShader(fs), true);
#else
    return BGFX_INVALID_HANDLE;
#endif
}

// The destination readers' variants of fs_gstex (GsPath1Backend::readVariants) for a textured
// primitive with no GS-grid filter whose alpha test never discards (ATST NEVER drawn as its AFAIL pass, or ALWAYS):
// `blend` false fs_gstex_rdate (DATE, the blend in the blender), true fs_gstex_rblend (no DATE, the GS blend
// (Cs - Cd) * As + Cd here). `fetch`: the framebuffer fetch / input attachment form (createGsClipTexFetchProgram),
// else the form that reads a copy of the target.
inline bgfx::ProgramHandle createGsReadProgram(bool blend, bool fetch) {
    const uint8_t* fsSp = blend ? fs_gstex_rblend_spirv : fs_gstex_rdate_spirv;
    const uint32_t fsSpSz = blend ? sizeof(fs_gstex_rblend_spirv) : sizeof(fs_gstex_rdate_spirv);
    if (fetch) {
#ifdef __ANDROID__
        return createGsClipTexFetchProgram(fsSp, fsSpSz, blend ? fs_gstex_rblend_essl : fs_gstex_rdate_essl,
                                           blend ? sizeof(fs_gstex_rblend_essl) : sizeof(fs_gstex_rdate_essl));
#else
        return createGsClipTexFetchProgram(fsSp, fsSpSz);
#endif
    }
    return detail::createProgram(vs_gsclip_tex_dx11, sizeof(vs_gsclip_tex_dx11),
                                 blend ? fs_gstex_rblend_dx11 : fs_gstex_rdate_dx11,
                                 blend ? sizeof(fs_gstex_rblend_dx11) : sizeof(fs_gstex_rdate_dx11),
                                 vs_gsclip_tex_spirv, sizeof(vs_gsclip_tex_spirv), fsSp, fsSpSz, vs_gsclip_tex_glsl,
                                 sizeof(vs_gsclip_tex_glsl), blend ? fs_gstex_rblend_glsl : fs_gstex_rdate_glsl,
                                 blend ? sizeof(fs_gstex_rblend_glsl) : sizeof(fs_gstex_rdate_glsl));
}

inline bgfx::ProgramHandle createGsDepthProgram() {
    return detail::createProgram(vs_gsclip_tex_dx11, sizeof(vs_gsclip_tex_dx11), fs_gsdepth_dx11,
                                 sizeof(fs_gsdepth_dx11), vs_gsclip_tex_spirv, sizeof(vs_gsclip_tex_spirv),
                                 fs_gsdepth_spirv, sizeof(fs_gsdepth_spirv), vs_gsclip_tex_glsl,
                                 sizeof(vs_gsclip_tex_glsl), fs_gsdepth_glsl, sizeof(fs_gsdepth_glsl));
}

inline bgfx::ProgramHandle createGsShadowProgram() {
    return detail::createProgram(vs_gsclip_tex_dx11, sizeof(vs_gsclip_tex_dx11), fs_gsshadow_dx11,
                                 sizeof(fs_gsshadow_dx11), vs_gsclip_tex_spirv, sizeof(vs_gsclip_tex_spirv),
                                 fs_gsshadow_spirv, sizeof(fs_gsshadow_spirv), vs_gsclip_tex_glsl,
                                 sizeof(vs_gsclip_tex_glsl), fs_gsshadow_glsl, sizeof(fs_gsshadow_glsl));
}

inline bgfx::ProgramHandle createGsHazeProgram() {
    return detail::createProgram(vs_gsclip_tex_dx11, sizeof(vs_gsclip_tex_dx11), fs_gshaze_dx11, sizeof(fs_gshaze_dx11),
                                 vs_gsclip_tex_spirv, sizeof(vs_gsclip_tex_spirv), fs_gshaze_spirv,
                                 sizeof(fs_gshaze_spirv), vs_gsclip_tex_glsl, sizeof(vs_gsclip_tex_glsl),
                                 fs_gshaze_glsl, sizeof(fs_gshaze_glsl));
}

inline bgfx::ProgramHandle createGsFadeProgram() {
    return detail::createProgram(vs_gsclip_tex_dx11, sizeof(vs_gsclip_tex_dx11), fs_gsfade_dx11, sizeof(fs_gsfade_dx11),
                                 vs_gsclip_tex_spirv, sizeof(vs_gsclip_tex_spirv), fs_gsfade_spirv,
                                 sizeof(fs_gsfade_spirv), vs_gsclip_tex_glsl, sizeof(vs_gsclip_tex_glsl),
                                 fs_gsfade_glsl, sizeof(fs_gsfade_glsl));
}

inline bgfx::ProgramHandle createGsFadePrismProgram() {
    return detail::createProgram(vs_gsfadeprism_dx11, sizeof(vs_gsfadeprism_dx11), fs_gsfadeprism_dx11,
                                 sizeof(fs_gsfadeprism_dx11), vs_gsfadeprism_spirv, sizeof(vs_gsfadeprism_spirv),
                                 fs_gsfadeprism_spirv, sizeof(fs_gsfadeprism_spirv), vs_gsfadeprism_glsl,
                                 sizeof(vs_gsfadeprism_glsl), fs_gsfadeprism_glsl, sizeof(fs_gsfadeprism_glsl));
}

inline bgfx::ProgramHandle createGsSoftDownProgram() {
    return detail::createProgram(vs_gsclip_tex_dx11, sizeof(vs_gsclip_tex_dx11), fs_gssoftdown_dx11,
                                 sizeof(fs_gssoftdown_dx11), vs_gsclip_tex_spirv, sizeof(vs_gsclip_tex_spirv),
                                 fs_gssoftdown_spirv, sizeof(fs_gssoftdown_spirv), vs_gsclip_tex_glsl,
                                 sizeof(vs_gsclip_tex_glsl), fs_gssoftdown_glsl, sizeof(fs_gssoftdown_glsl));
}

inline bgfx::ProgramHandle createGsSoftBlurProgram() {
    return detail::createProgram(vs_gsclip_tex_dx11, sizeof(vs_gsclip_tex_dx11), fs_gssoftblur_dx11,
                                 sizeof(fs_gssoftblur_dx11), vs_gsclip_tex_spirv, sizeof(vs_gsclip_tex_spirv),
                                 fs_gssoftblur_spirv, sizeof(fs_gssoftblur_spirv), vs_gsclip_tex_glsl,
                                 sizeof(vs_gsclip_tex_glsl), fs_gssoftblur_glsl, sizeof(fs_gssoftblur_glsl));
}

inline bgfx::ProgramHandle createGsSoftUpProgram() {
    return detail::createProgram(vs_gsclip_tex_dx11, sizeof(vs_gsclip_tex_dx11), fs_gssoftup_dx11,
                                 sizeof(fs_gssoftup_dx11), vs_gsclip_tex_spirv, sizeof(vs_gsclip_tex_spirv),
                                 fs_gssoftup_spirv, sizeof(fs_gssoftup_spirv), vs_gsclip_tex_glsl,
                                 sizeof(vs_gsclip_tex_glsl), fs_gssoftup_glsl, sizeof(fs_gssoftup_glsl));
}

inline bgfx::ProgramHandle createGsClipTexturedProgram() {
    return detail::createProgram(vs_gsclip_tex_dx11, sizeof(vs_gsclip_tex_dx11), fs_textured_dx11,
                                 sizeof(fs_textured_dx11), vs_gsclip_tex_spirv, sizeof(vs_gsclip_tex_spirv),
                                 fs_textured_spirv, sizeof(fs_textured_spirv), vs_gsclip_tex_glsl,
                                 sizeof(vs_gsclip_tex_glsl), fs_textured_glsl, sizeof(fs_textured_glsl));
}

inline bgfx::ProgramHandle createFxaaProgram() {
    return detail::createProgram(vs_blit_dx11, sizeof(vs_blit_dx11), fs_fxaa_dx11, sizeof(fs_fxaa_dx11), vs_blit_spirv,
                                 sizeof(vs_blit_spirv), fs_fxaa_spirv, sizeof(fs_fxaa_spirv), vs_blit_glsl,
                                 sizeof(vs_blit_glsl), fs_fxaa_glsl, sizeof(fs_fxaa_glsl));
}

inline bgfx::ProgramHandle createSmaaEdgeProgram() {
    return detail::createProgram(vs_smaa_edge_dx11, sizeof(vs_smaa_edge_dx11), fs_smaa_edge_dx11,
                                 sizeof(fs_smaa_edge_dx11), vs_smaa_edge_spirv, sizeof(vs_smaa_edge_spirv),
                                 fs_smaa_edge_spirv, sizeof(fs_smaa_edge_spirv), vs_smaa_edge_glsl,
                                 sizeof(vs_smaa_edge_glsl), fs_smaa_edge_glsl, sizeof(fs_smaa_edge_glsl));
}

inline bgfx::ProgramHandle createSmaaWeightProgram() {
    return detail::createProgram(vs_smaa_weight_dx11, sizeof(vs_smaa_weight_dx11), fs_smaa_weight_dx11,
                                 sizeof(fs_smaa_weight_dx11), vs_smaa_weight_spirv, sizeof(vs_smaa_weight_spirv),
                                 fs_smaa_weight_spirv, sizeof(fs_smaa_weight_spirv), vs_smaa_weight_glsl,
                                 sizeof(vs_smaa_weight_glsl), fs_smaa_weight_glsl, sizeof(fs_smaa_weight_glsl));
}

inline bgfx::ProgramHandle createSmaaBlendProgram() {
    return detail::createProgram(vs_smaa_blend_dx11, sizeof(vs_smaa_blend_dx11), fs_smaa_blend_dx11,
                                 sizeof(fs_smaa_blend_dx11), vs_smaa_blend_spirv, sizeof(vs_smaa_blend_spirv),
                                 fs_smaa_blend_spirv, sizeof(fs_smaa_blend_spirv), vs_smaa_blend_glsl,
                                 sizeof(vs_smaa_blend_glsl), fs_smaa_blend_glsl, sizeof(fs_smaa_blend_glsl));
}
inline bgfx::ProgramHandle createEyeHaloProgram() {
    return detail::createProgram(vs_eyehalo_dx11, sizeof(vs_eyehalo_dx11), fs_eyehalo_dx11, sizeof(fs_eyehalo_dx11),
                                 vs_eyehalo_spirv, sizeof(vs_eyehalo_spirv), fs_eyehalo_spirv, sizeof(fs_eyehalo_spirv),
                                 vs_eyehalo_glsl, sizeof(vs_eyehalo_glsl), fs_eyehalo_glsl, sizeof(fs_eyehalo_glsl));
}

inline bgfx::ProgramHandle createEyeBlurProgram() {
    return detail::createProgram(vs_blit_dx11, sizeof(vs_blit_dx11), fs_eyeblur_dx11, sizeof(fs_eyeblur_dx11),
                                 vs_blit_spirv, sizeof(vs_blit_spirv), fs_eyeblur_spirv, sizeof(fs_eyeblur_spirv),
                                 vs_blit_glsl, sizeof(vs_blit_glsl), fs_eyeblur_glsl, sizeof(fs_eyeblur_glsl));
}

inline bgfx::ProgramHandle createPhotoImageProgram() {
    return detail::createProgram(vs_blit_dx11, sizeof(vs_blit_dx11), fs_photoimage_dx11, sizeof(fs_photoimage_dx11),
                                 vs_blit_spirv, sizeof(vs_blit_spirv), fs_photoimage_spirv, sizeof(fs_photoimage_spirv),
                                 vs_blit_glsl, sizeof(vs_blit_glsl), fs_photoimage_glsl, sizeof(fs_photoimage_glsl));
}

inline bgfx::ProgramHandle createParticleHalfProgram() {
    return detail::createProgram(vs_textured_dx11, sizeof(vs_textured_dx11), fs_ptclhalf_dx11, sizeof(fs_ptclhalf_dx11),
                                 vs_textured_spirv, sizeof(vs_textured_spirv), fs_ptclhalf_spirv,
                                 sizeof(fs_ptclhalf_spirv), vs_textured_glsl, sizeof(vs_textured_glsl),
                                 fs_ptclhalf_glsl, sizeof(fs_ptclhalf_glsl));
}

// vs_textured + fs_ptclhalf_lean: fs_ptclhalf for a card whose u_gsLod.x, u_gsAtest.x and u_gsClip.x are 0, without
// the branches they turn off (GsVramBackend::ptclCardLean).
inline bgfx::ProgramHandle createParticleHalfLeanProgram() {
    return detail::createProgram(vs_textured_dx11, sizeof(vs_textured_dx11), fs_ptclhalf_lean_dx11,
                                 sizeof(fs_ptclhalf_lean_dx11), vs_textured_spirv, sizeof(vs_textured_spirv),
                                 fs_ptclhalf_lean_spirv, sizeof(fs_ptclhalf_lean_spirv), vs_textured_glsl,
                                 sizeof(vs_textured_glsl), fs_ptclhalf_lean_glsl, sizeof(fs_ptclhalf_lean_glsl));
}

// `z`: fs_ptcldepth_z, which also writes target 0's value, 1e-6 farther, as the depth (GsVramBackend::ptclEarlyZ). On
// OpenGL ES it is fs_ptcldepth's own code with that write added, from the very value written to target 0.
inline bgfx::ProgramHandle createParticleDepthProgram(bool z = false) {
#ifdef __ANDROID__
    // shaderc declares an essl output mediump, which the Adreno writes at half precision: the depth needs highp.
    if (bgfx::getRendererType() == bgfx::RendererType::OpenGLES) {
        static const char* const kSwaps[][2] = {
            {"out mediump vec4 bgfx_FragData[", "out highp vec4 bgfx_FragData["},
            {"  bgfx_FragData[0] = tmpvar_12;\n",
             "  bgfx_FragData[0] = tmpvar_12;\n  highp float ptclZ_0 = tmpvar_12.x;\n"
             "  gl_FragDepth = min (ptclZ_0 + 1e-06, 1.0);\n"}};
        const bgfx::Memory* fs =
            detail::esslPatched(fs_ptcldepth_essl, sizeof(fs_ptcldepth_essl), kSwaps, z ? 2 : 1, "");
        if (fs == nullptr)
            return BGFX_INVALID_HANDLE;
        const uint8_t* vs = vs_blit_glsl;
        uint32_t vsSz = sizeof(vs_blit_glsl);
        detail::esslOf(vs, vsSz);
        return bgfx::createProgram(
            bgfx::createShader(detail::glslWithUniforms(vs, vsSz, vs_blit_spirv, sizeof(vs_blit_spirv))),
            bgfx::createShader(fs), true);
    }
#endif
    if (z)
        return detail::createProgram(vs_blit_dx11, sizeof(vs_blit_dx11), fs_ptcldepth_z_dx11,
                                     sizeof(fs_ptcldepth_z_dx11), vs_blit_spirv, sizeof(vs_blit_spirv),
                                     fs_ptcldepth_z_spirv, sizeof(fs_ptcldepth_z_spirv), vs_blit_glsl,
                                     sizeof(vs_blit_glsl), fs_ptcldepth_z_glsl, sizeof(fs_ptcldepth_z_glsl));
    return detail::createProgram(vs_blit_dx11, sizeof(vs_blit_dx11), fs_ptcldepth_dx11, sizeof(fs_ptcldepth_dx11),
                                 vs_blit_spirv, sizeof(vs_blit_spirv), fs_ptcldepth_spirv, sizeof(fs_ptcldepth_spirv),
                                 vs_blit_glsl, sizeof(vs_blit_glsl), fs_ptcldepth_glsl, sizeof(fs_ptcldepth_glsl));
}

inline bgfx::ProgramHandle createParticleCompositeProgram() {
    return detail::createProgram(vs_blit_dx11, sizeof(vs_blit_dx11), fs_ptclcomp_dx11, sizeof(fs_ptclcomp_dx11),
                                 vs_blit_spirv, sizeof(vs_blit_spirv), fs_ptclcomp_spirv, sizeof(fs_ptclcomp_spirv),
                                 vs_blit_glsl, sizeof(vs_blit_glsl), fs_ptclcomp_glsl, sizeof(fs_ptclcomp_glsl));
}

// The composite without framebuffer fetch, one mode a program: fs_ptclcomp_k (`k`: modes 1 and 2, the colour) or
// fs_ptclcomp_t (mode 0, the share), each without the other modes' code (GsVramBackend::ptclCompLean).
inline bgfx::ProgramHandle createParticleCompositeModeProgram(bool k) {
    return detail::createProgram(vs_blit_dx11, sizeof(vs_blit_dx11), k ? fs_ptclcomp_k_dx11 : fs_ptclcomp_t_dx11,
                                 k ? sizeof(fs_ptclcomp_k_dx11) : sizeof(fs_ptclcomp_t_dx11), vs_blit_spirv,
                                 sizeof(vs_blit_spirv), k ? fs_ptclcomp_k_spirv : fs_ptclcomp_t_spirv,
                                 k ? sizeof(fs_ptclcomp_k_spirv) : sizeof(fs_ptclcomp_t_spirv), vs_blit_glsl,
                                 sizeof(vs_blit_glsl), k ? fs_ptclcomp_k_glsl : fs_ptclcomp_t_glsl,
                                 k ? sizeof(fs_ptclcomp_k_glsl) : sizeof(fs_ptclcomp_t_glsl));
}

// OpenGL ES with GL_EXT_shader_framebuffer_fetch and GL_ARM_shader_framebuffer_fetch_depth_stencil: fs_ptclcomp
// reading the display pixel's colour and depth from the bound frame buffer (its mode 3), or with `lean`
// fs_ptclcomp_fetch, which has mode 3 only. Invalid elsewhere.
inline bgfx::ProgramHandle createParticleCompositeFetchProgram([[maybe_unused]] bool lean = false) {
#ifdef __ANDROID__
    if (bgfx::getRendererType() != bgfx::RendererType::OpenGLES || !detail::glesFramebufferFetch() ||
        !detail::glesExtension("GL_ARM_shader_framebuffer_fetch_depth_stencil"))
        return BGFX_INVALID_HANDLE;
    static const char* const kSwaps[][2] = {
        {"out mediump vec4 bgfx_FragColor;", "inout mediump vec4 bgfx_FragColor;"},
        {"textureLod (s_ptclDst, v_texcoord0, 0.0)", "bgfx_FragColor"},
        {"textureLod (s_ptclZ, v_texcoord0, 0.0).x", "gl_LastFragDepthARM"},
    };
    const bgfx::Memory* fs =
        detail::esslPatched(lean ? fs_ptclcomp_fetch_essl : fs_ptclcomp_essl,
                            lean ? sizeof(fs_ptclcomp_fetch_essl) : sizeof(fs_ptclcomp_essl), kSwaps, 3,
                            "#version 300 es\n#extension GL_EXT_shader_framebuffer_fetch : "
                            "require\n#extension GL_ARM_shader_framebuffer_fetch_depth_stencil "
                            ": require\n");
    if (fs == nullptr)
        return BGFX_INVALID_HANDLE;
    const uint8_t* vs = vs_blit_glsl;
    uint32_t vsSz = sizeof(vs_blit_glsl);
    detail::esslOf(vs, vsSz);
    return bgfx::createProgram(
        bgfx::createShader(detail::glslWithUniforms(vs, vsSz, vs_blit_spirv, sizeof(vs_blit_spirv))),
        bgfx::createShader(fs), true);
#else
    return BGFX_INVALID_HANDLE;
#endif
}

inline bgfx::ProgramHandle createParticleMixProgram() {
    return detail::createProgram(vs_blit_dx11, sizeof(vs_blit_dx11), fs_ptclmix_dx11, sizeof(fs_ptclmix_dx11),
                                 vs_blit_spirv, sizeof(vs_blit_spirv), fs_ptclmix_spirv, sizeof(fs_ptclmix_spirv),
                                 vs_blit_glsl, sizeof(vs_blit_glsl), fs_ptclmix_glsl, sizeof(fs_ptclmix_glsl));
}

inline bgfx::ProgramHandle createParticleBlockProgram() {
    return detail::createProgram(vs_blit_dx11, sizeof(vs_blit_dx11), fs_ptclblock_dx11, sizeof(fs_ptclblock_dx11),
                                 vs_blit_spirv, sizeof(vs_blit_spirv), fs_ptclblock_spirv, sizeof(fs_ptclblock_spirv),
                                 vs_blit_glsl, sizeof(vs_blit_glsl), fs_ptclblock_glsl, sizeof(fs_ptclblock_glsl));
}

}  // namespace render
