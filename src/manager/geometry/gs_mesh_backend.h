#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <bgfx/bgfx.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>  // std::fprintf (AOM_DIAG_CENSUS diag)
#include <cstdlib>
#include <cstring>
#include <string>
#include <cmath>
#include <atomic>
#include <chrono>
#include <climits>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <map>
#include <set>
#include <tuple>
#include <vector>
#include <SDL.h>
#include "../asset/model_renderer.h"
#include "../asset/cloak_dress_backend.h"
#include "fur_layers_backend.h"
#include "../../kernel/render/dl_backend.h"             // kernel::iosDlGetLayer
#include "../../kernel/render/gs_path1_backend.h"       // display-list GS packets share the layered queue
#include "../../kernel/platform/settings_backend.h"     // terrain_fade
#include "../../link/data_cells.h"                      // cell::gamecore::stageChipSizeX
#include "../../kernel/platform/coop_stream_backend.h"  // far_tint: P2's half takes P2's far mark
#include "../../kernel/platform/terrain_radius_backend.h"
#include "layout_class_struct.h"
#include "rigid_interp_backend.h"
#include "cloth_interp_backend.h"
#include "skin_interp_backend.h"
#include "../particle/particle_interp_backend.h"
#include "shadow_interp_backend.h"
#include "interp_gc_follow_backend.h"
#include "../camera/camera_context_struct.h"
#include "eye_glow_backend.h"                                // eye_glow
#include "../../kernel/platform/water_reflection_backend.h"  // a mod water body's mirrored draw

namespace manager {
struct CameraContext;
inline CameraContext* iosgluGetCameraContext();
}  // 0x40213570

namespace manager {

inline int modelGetDlLayer(int modelPtr, int surfacePtr, int isTransparent);  // model_displaylist_init.h
inline int32_t getModelDisplayLayerIndex(int32_t modelData, int32_t sub);     // model_displaylist_init.h
inline void setShadowEffect();                                                // MANAGER 0x4020B9C0
inline int getNowBossEffect();                                                // MANAGER 0x4020B908
inline void setBossEffectTexture();                                           // MANAGER 0x4020A0E8
inline int* getFogUnderWater();                                               // MANAGER 0x4020DD98
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);                         // game_util/extend.h
inline float getZFogNear();                                                   // MANAGER 0x40231748
inline int* getZFogScissorMargin();                                           // render/zfog.h

struct GsMeshBackend {
    bgfx::ProgramHandle texturedProgram = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle s_texColor = BGFX_INVALID_HANDLE;
    struct VuLight {
        float v[36] = {};
    };  // readVuLight
    // A mod's imported colossus, by its layout class: its scale, which its skinned normals carry. Its light directions
    // are divided by it, so its sun is the same at every scale (hookLightScale: the light matrix is without it).
    std::unordered_map<uint32_t, float> importedLightScale;
    // sheathed_sword: the name (an address) of the layout objects that draw without their blade, 0: none.
    uint32_t hiltOnlyName = 0;
    // A surface that lies wholly down the sheath.
    static bool bladeSurface(const RenderSurface& rs) { return rs.srcMin[2] < -0.25f && rs.srcMax[2] < -0.03f; }
    // A mod's sword can have hilt and blade in one surface: what lies deeper in the sheath is flattened to this depth.
    static constexpr float kCutBladeZ = -0.11f;  // just below the guard of the game's first sword
    static bool cutBladeOff(const ModelRenderer& mr, size_t i, ModelRenderer::SkinBlend& out) {
        const RenderSurface& rs = mr.surface(i);
        const uint32_t n = static_cast<uint32_t>(rs.srcVerts.size());
        const bgfx::VertexLayout& layout = mr.vertexLayout();
        if (n == 0 || layout.getStride() != sizeof(SkinnedVertex) || bgfx::getAvailTransientVertexBuffer(n, layout) < n)
            return false;
        bgfx::allocTransientVertexBuffer(&out.tvb, n, layout);
        SkinnedVertex* const v = reinterpret_cast<SkinnedVertex*>(out.tvb.data);
        for (uint32_t k = 0; k < n; ++k) {
            const MeshVertex& s = rs.srcVerts[k];
            uint32_t rgba;
            std::memcpy(&rgba, s.color, sizeof(rgba));
            v[k] = {s.px, s.py, std::max(s.pz, kCutBladeZ), s.nx, s.ny, s.nz, s.u, s.v, rgba, s.lit ? 1.0f : 0.0f};
        }
        out.surface = i;
        out.slot = -1;
        std::memcpy(out.box.lo, rs.srcMin, sizeof(out.box.lo));
        std::memcpy(out.box.hi, rs.srcMax, sizeof(out.box.hi));
        out.box.ok = true;
        return true;
    }
    // VU1 0x3D8..0x3DF (L rows, then C rows) as the last model light packet chained before the
    // current replay position left them. Microcode 9 (cloth) lights with them and chains no packet.
    std::array<float, 32> vuLightRows{};
    struct CamPacket {
        bool valid = false;
        float P[16] = {};
        float fog0 = 0.0f, fog1 = 0.0f;
        float spec[2] = {};  // 976.y / .z, vf17.yz of a draw that chains no light packet
        float nearDepth = 0.0f;
    };
    std::array<CamPacket, 32> camPkt{};

    // Auto fit: the now-loading tunnel (LOAD_EFF_START/LOOP/END) is three planes facing the camera,
    // textured loading_white, load_boss_worm and rainbow_flare_small, sized to the PS2's 640-pixel draw
    // width: through the auto-fit camera the loading_white backdrop ends short of the window's sides.
    // Each side past it takes the backdrop's own edge column, drawn again with the same state through a
    // screen x map that spreads that column over the side (tunnelSides). The texture name is read as
    // texSearchMopByName reads it.
    static std::string ntoName(uint32_t nto) {
        if (nto < 0x100000u || !::kernel::ps2mem::isMapped(nto + 0x18u, 8))
            return {};
        const uint32_t fmt = ntolive::rd32(nto + 0x1Cu) & ::manager::kNtoFormatPsmMask;
        const uint32_t off =
            (fmt == 0x13 || fmt == 0x1b) ? 0x400u : ((fmt == 0x14 || fmt == 0x24 || fmt == 0x2c) ? 0x40u : 0u);
        const uint32_t at = nto + ntolive::rd32(nto + 0x18u) + off;
        std::string n;
        for (uint32_t k = 0; k < 32 && ::kernel::ps2mem::isMapped(at + k, 1); ++k) {
            const char c = *::kernel::ps2mem::ps2ptr<const char>(at + k);
            if (c == 0)
                break;
            n.push_back(c);
        }
        return n;
    }
    // The screen matrices and scissors that draw surface `i`'s left and right edge columns over the
    // display's sides past it: a mirror about a seam one GS pixel inside the edge that spreads the column
    // just inside the seam over the side, clipped to the side. `main` clips the surface's own draw to the
    // seams: its outermost sliver takes the texture's wrapped border, a light line beside the fill. A side
    // the surface already reaches stays false.
    static void tunnelSides(const ModelRenderer& mr, size_t i, const float* mtx, const float* P, float out[2][16],
                            uint16_t clip[2][4], bool has[2], uint16_t main[4]) {
        has[0] = has[1] = false;
        const ::kernel::GsVramBackend& gv = ::kernel::getGsVramBackend();
        main[0] = 0;
        main[1] = 0;
        main[2] = gv.dispW;
        main[3] = gv.dispH;
        float shown[2];
        if (P == nullptr || !gv.isDisplay(gv.reg[::kernel::GsVramBackend::R_FRAME_1]) || !gv.shownScreenX(shown))
            return;
        // The surface's screen x through the display's camera, display NDC -> GS.
        float vp[16];
        bx::mtxMul(vp, gv.view, gv.proj);
        float edge[2] = {0.0f, 0.0f};
        bool any = false;
        for (const MeshVertex& v : mr.surface(i).srcVerts) {
            float x = 0.0f, w = 0.0f;
            for (int c = 0; c < 4; ++c) {
                const float wc = v.px * mtx[c] + v.py * mtx[4 + c] + v.pz * mtx[8 + c] + mtx[12 + c];
                x += wc * vp[c * 4];
                w += wc * vp[c * 4 + 3];
            }
            if (!(w > 0.0f))
                return;
            x = 0.5f * (shown[0] + shown[1]) + x / w * 0.5f * (shown[1] - shown[0]);
            edge[0] = any ? std::min(edge[0], x) : x;
            edge[1] = any ? std::max(edge[1], x) : x;
            any = true;
        }
        if (!any)
            return;
        constexpr float kInset = 1.0f, kColumn = 0.5f;  // GS pixels
        const float hostPerGs = gv.dispW / (shown[1] - shown[0]);
        float seams[2] = {0.0f, static_cast<float>(gv.dispW)};
        for (int s = 0; s < 2; ++s) {
            const float from = s == 0 ? edge[0] + kInset : edge[1] - kInset;
            const float gap = s == 0 ? from - shown[0] : shown[1] - from;
            const float seam = std::round((from - shown[0]) * hostPerGs);
            if ((s == 0 ? edge[0] - shown[0] : shown[1] - edge[1]) * hostPerGs < 1.0f || seam <= 0.0f ||
                seam >= gv.dispW)
                continue;
            const float k = gap / kColumn;
            std::memcpy(out[s], P, 16 * sizeof(float));
            for (int c = 0; c < 4; ++c)
                out[s][c * 4] = -k * P[c * 4] + (1.0f + k) * from * P[c * 4 + 3];
            clip[s][0] = s == 0 ? 0 : static_cast<uint16_t>(seam);
            clip[s][1] = 0;
            clip[s][2] = static_cast<uint16_t>(s == 0 ? seam : gv.dispW - seam);
            clip[s][3] = gv.dispH;
            seams[s] = seam;
            has[s] = true;
        }
        main[0] = static_cast<uint16_t>(seams[0]);
        main[2] = static_cast<uint16_t>(seams[1] - seams[0]);
    }
    // Auto fit: a film overlay (layer 22, a plane before the camera sized to the PS2's 4:3 view) ends short of the
    // display's sides through the widened clip screen; `out` spreads its screen x about the display's centre by the
    // camera's widening (autoFitScale). False when nothing is widened.
    static bool filmFitP(const float* P, float out[16]) {
        const ::kernel::GsVramBackend& gv = ::kernel::getGsVramBackend();
        const float k = ::kernel::GsVramBackend::autoFitScale();
        float shown[2];
        if (P == nullptr || !(k > 1.0f) || !gv.shownScreenX(shown))
            return false;
        const float cx = 0.5f * (shown[0] + shown[1]);
        std::memcpy(out, P, 16 * sizeof(float));
        for (int c = 0; c < 4; ++c)
            out[c * 4] = k * P[c * 4] + (1.0f - k) * cx * P[c * 4 + 3];
        return true;
    }
    void noteCameraPacket(uint32_t target, int32_t layer) {
        if (layer < 0 || layer >= 32 || target < 0x10000u)
            return;
        const float* q = reinterpret_cast<const float*>(static_cast<uintptr_t>(target));
        // Retail UNPACK V4-32 of 19 qwords to 960 (MANAGER 0x4021DE98 `lui v1,0x6c13`); preview sent 18.
        if (*reinterpret_cast<const uint32_t*>(q + 3) != 0x6C1303C0u)
            return;
        CamPacket& c = camPkt[static_cast<size_t>(layer)];
        std::memcpy(c.P, q + 4, sizeof(c.P));
        const float* B = q + 20;
        const float den = B[10] + B[11];
        c.nearDepth = den != 0.0f ? -(B[14] + B[15]) / den : 0.0f;
        if (!(c.nearDepth > 0.0f))
            c.nearDepth = 0.0f;
        c.fog0 = q[68];
        c.spec[0] = q[69];
        c.spec[1] = q[70];
        c.fog1 = q[71];
        c.valid = true;
    }
    CamPacket camPacketAt(int32_t layer) const {
        for (int32_t l = std::min(layer, 31); l >= 0; --l)
            if (camPkt[static_cast<size_t>(l)].valid)
                return camPkt[static_cast<size_t>(l)];
        return CamPacket{};
    }
    // The packet of the model draw being submitted, for its fog and clip (applyModelFog).
    const CamPacket* drawCam = nullptr;
    void (*applyDrawFogPair)(float f0, float f1, bool fge) = nullptr;
    void (*setDrawClip)(float nearDepth) = nullptr;
    void applyModelFog(bool fge) {
        if (drawCam != nullptr && applyDrawFogPair != nullptr) {
            if (setDrawClip)
                setDrawClip(drawCam->nearDepth);
            applyDrawFogPair(drawCam->fog0, drawCam->fog1, fge);
            return;
        }
        if (applyDrawFog)
            applyDrawFog(fge);
    }
    // vs_modellit + fs_textured: rigid model surfaces, lit per draw from u_vuLight (readVuLight).
    bgfx::ProgramHandle litProgram = BGFX_INVALID_HANDLE;
    // vs_modeltex + fs_textured: texturedProgram's pair with the VIF row (ModelRenderer::setVifRow).
    bgfx::ProgramHandle modelProgram = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle unlitProgram() const { return bgfx::isValid(modelProgram) ? modelProgram : texturedProgram; }
    // lod_crossfade: vs_modeltex / vs_modellit + fs_modeltex_xfade, [lit], made by makeXfadePrograms after every other
    // model program (graphInit, or the first fade after the setting is turned on).
    bgfx::ProgramHandle xfadeProgram[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
    bgfx::ProgramHandle (*makeXfadeProgram)(bool lit) = nullptr;
    bgfx::UniformHandle u_lodXfade = BGFX_INVALID_HANDLE;
    // Its forms (createModelXfadeForm), [taps2][form][lit], made with it (modelProgramFor).
    bgfx::ProgramHandle xfadeForm[2][4][2] = {};
    bgfx::ProgramHandle (*makeXfadeForm)(bool lit, int form, bool taps2) = nullptr;
    bool xfadeDraw = false;  // the draw being submitted fades: each of its passes takes xfadeProgram or a form of it
    uint8_t xfadeMask = 0;   // the draw's MODELTEX_MASK: 1 kBandMark or kBandShare, 2 and its alpha test passes all
    float lodXfadeU[8] = {};
    void makeXfadePrograms() {
        if (makeXfadeProgram == nullptr || bgfx::isValid(xfadeProgram[0]))
            return;
        for (int lit = 0; lit < 2; ++lit)
            xfadeProgram[lit] = makeXfadeProgram(lit != 0);
        for (int f = 0; f < 16; ++f)
            xfadeForm[f >> 3][(f >> 1) & 3][f & 1] = makeXfadeForm != nullptr
                                                         ? makeXfadeForm((f & 1) != 0, (f >> 1) & 3, f >= 8)
                                                         : bgfx::ProgramHandle(BGFX_INVALID_HANDLE);
        u_lodXfade = bgfx::createUniform("u_lodXfade", bgfx::UniformType::Vec4, 2);
    }
    bool xfadeReady() {
        makeXfadePrograms();
        return bgfx::isValid(xfadeProgram[0]) && bgfx::isValid(xfadeProgram[1]);
    }
    // fur_layers: vs_modelfur + fs_modelfur and fs_modelfur_pack, made at the first fur shell drawn.
    bgfx::ProgramHandle furProgram = BGFX_INVALID_HANDLE, furPackProgram = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle (*makeFurProgram)(bool pack) = nullptr;
    bgfx::UniformHandle u_fur = BGFX_INVALID_HANDLE, s_texFur = BGFX_INVALID_HANDLE, u_furPack = BGFX_INVALID_HANDLE,
                        u_furSigil = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle modelFullProgram(bool lit) const {
        if (xfadeDraw)
            return xfadeProgram[lit ? 1 : 0];
        return lit ? litProgram : unlitProgram();
    }
    void xfadeUniform() {
        if (xfadeDraw)
            bgfx::setUniform(u_lodXfade, lodXfadeU, 2);
    }
    // fs_modeltex_geq and fs_modeltex_ref, [0] with vs_modeltex, [1] with vs_modellit (createModelVariantProgram).
    bgfx::ProgramHandle geqProgram[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
    bgfx::ProgramHandle refProgram[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
    // Their folded forms (createModelFoldProgram), [mxl0][lit], for a draw with the near clip and the GS Z on and an
    // affine Z map (u_gsZ[1].z 0); mxl0 1 for u_gsLod.w 0.
    bgfx::ProgramHandle geqFoldProgram[2][2] = {{BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE},
                                                {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}};
    bgfx::ProgramHandle refFoldProgram[2][2] = {{BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE},
                                                {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}};
    // The folded forms a draw takes on what the CPU proves of it (createModelFoldProgram's form), [form - 1][mxl0][lit]:
    // form 1 every vertex in front of the eye (drawInFront), 2 a texture that is not RGBA16F, 3 both; ref: form 1.
    bgfx::ProgramHandle geqDrawProgram[3][2][2] = {
        {{BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}, {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}},
        {{BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}, {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}},
        {{BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}, {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}}};
    bgfx::ProgramHandle refDrawProgram[2][2] = {{BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE},
                                                {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}};
    // The forms above for a draw whose u_gsLod.x is the anisotropy taps (createModelAnisoProgram), [lit]; the folded
    // ones are not split by mxl0, the per-draw ones are [form - 1][lit] (ref: form 1 only).
    struct AnisoForms {
        bgfx::ProgramHandle geq[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
        bgfx::ProgramHandle ref[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
        bgfx::ProgramHandle geqFold[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
        bgfx::ProgramHandle refFold[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
        bgfx::ProgramHandle geqDraw[3][2] = {{BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE},
                                             {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE},
                                             {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE}};
        bgfx::ProgramHandle refDraw[2] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
    } aniso;
    // The same forms for u_gsLod.x below 3 (one or two taps, MODELTEX_ANISO 2).
    AnisoForms aniso2;
    // AOM_MODELTEX_ANISO=0: the forms are not made and a draw with the anisotropy taps keeps fs_modeltex.
    static bool anisoOn() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_MODELTEX_ANISO");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    // AOM_MODELTEX_ANISO2=0: aniso2 is not made and every draw with the anisotropy taps takes aniso.
    static bool aniso2On() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_MODELTEX_ANISO2");
            return anisoOn() && !(v && v[0] == '0');
        }();
        return s_on;
    }
    // AOM_MODELTEX_FOLD=0: no draw takes the folded forms. They are made either way, so the programs made after them
    // keep their handles (bgfx sorts a view that is not sequential by program).
    static bool foldOn() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_MODELTEX_FOLD");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    // AOM_MODELTEX_PERDRAW: which per-draw forms the folded draws take, bit 0 the front form, bit 1 the RGBA8 form
    // (default 3, both; 0 none, as round 4 drew).
    static unsigned perDraw() {
        static const unsigned s_bits = [] {
            const char* v = std::getenv("AOM_MODELTEX_PERDRAW");
            return v && v[0] >= '0' && v[0] <= '3' && v[1] == 0 ? static_cast<unsigned>(v[0] - '0') : 3u;
        }();
        return s_bits;
    }
    // AOM_MODELTEX_ATST=0: only draws with no alpha test or ATST GEQUAL take the forms, and ATST GREATER stays.
    static bool atstOn() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_MODELTEX_ATST");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    // ATST GREATER AREF n as GEQUAL n + 1, which fs_modeltex's forms draw. Its As is a whole number (the floor of
    // At Av / 128, at most 255) and so is n, so As > n is As >= n + 1. GREATER 255 passes no As: left as it is.
    static void greaterAsGequal(float atest[4]) {
        if (atstOn() && atest[1] == static_cast<float>(::kernel::gsp1::ATST_GREATER) && atest[2] >= 0.0f &&
            atest[2] < 255.0f && atest[2] == std::floor(atest[2])) {
            atest[1] = static_cast<float>(::kernel::gsp1::ATST_GEQUAL);
            atest[2] += 1.0f;
        }
    }
    // The program of a model draw with u_gsLod `lod` and u_gsAtest `atest` (null: x 0) whose fs_modeltex program is
    // `full`: the variant that leaves out only what the draw does not run (eye tone, level choice; GS amp, for which
    // the submit takes `full`), else `full`. `front`: every vertex of the draw is in front of the eye (drawInFront);
    // `unorm`: its texture is not RGBA16F. Called after the draw's fog uniforms and u_gsZ (gsZ) are set.
    bgfx::ProgramHandle modelProgramFor(bgfx::ProgramHandle full, bool lit, const float lod[4], const float* atest,
                                        bool front = false, bool unorm = false) const {
        if (!bgfx::isValid(modelProgram) || !(lod[0] > 0.5f) || getFogBackend().eyeTone[0] > 0.0f)
            return full;
        const bool an = lod[0] > 1.5f;
        if (an && !anisoOn())
            return full;
        const bool geq = atest != nullptr && atest[1] == static_cast<float>(::kernel::gsp1::ATST_GEQUAL);
        // ATST ALWAYS drawn for the texels that pass and NEVER for those that fail discard nothing, and their state
        // has no alpha ref (ModelRenderer::gsTestState), so the forms without the test draw them.
        const bool none =
            atest == nullptr ||
            (atstOn() && ((atest[1] == static_cast<float>(::kernel::gsp1::ATST_ALWAYS) && atest[3] < 0.5f) ||
                          (atest[1] == static_cast<float>(::kernel::gsp1::ATST_NEVER) && atest[3] > 0.5f)));
        const int l = lit ? 1 : 0;
        if (xfadeDraw) {
            if (!front || !(perDraw() & 1u) || !foldOn() || !(getFogBackend().appliedClip > 0.0f) || !(gsZ[7] > 0.5f) ||
                gsZ[6] != 0.0f || (an && (!(lod[0] < 3.0f) || !aniso2On())))
                return full;
            const int form = xfadeMask == 2 || (xfadeMask != 0 && none) ? 3 : geq ? (xfadeMask != 0 ? 2 : 0) : 1;
            const bgfx::ProgramHandle f = geq || none ? xfadeForm[an ? 1 : 0][form][l] : full;
            return bgfx::isValid(f) ? f : full;
        }
        const AnisoForms& af = an && lod[0] < 3.0f && aniso2On() ? aniso2 : aniso;
        const bgfx::ProgramHandle v = none ? (an ? af.ref : refProgram)[l] : geq ? (an ? af.geq : geqProgram)[l] : full;
        if (!bgfx::isValid(v))
            return full;
        if (v.idx != full.idx && foldOn() && getFogBackend().appliedClip > 0.0f && gsZ[7] > 0.5f && gsZ[6] == 0.0f) {
            const int m = lod[3] == 0.0f ? 1 : 0;
            const int form = (front && (perDraw() & 1u) ? 1 : 0) | (geq && unorm && (perDraw() & 2u) ? 2 : 0);
            if (form != 0) {
                const bgfx::ProgramHandle d = an    ? (geq ? af.geqDraw[form - 1][l] : af.refDraw[l])
                                              : geq ? geqDrawProgram[form - 1][m][l]
                                                    : refDrawProgram[m][l];
                if (bgfx::isValid(d))
                    return d;
            }
            const bgfx::ProgramHandle f =
                an ? (geq ? af.geqFold : af.refFold)[l] : (geq ? geqFoldProgram : refFoldProgram)[m][l];
            if (bgfx::isValid(f))
                return f;
        }
        return v;
    }
    // True when every vertex surface `i` of `mr` draws in `pass` (ModelRenderer::drawBox) through model matrix `mtx`
    // into view `v` has a clip w (vs_modeltex's gl_Position.w, the u_modelViewProj bgfx forms from `mtx` and the
    // view's transform) above 0. The box's lowest w must exceed 1e-4 of the sum of the absolute terms, far above
    // what float rounding in the GPU's product can take off it; a view GsVramBackend did not make proves nothing.
    bool drawInFront(const ModelRenderer& mr, size_t i, int pass, int skinSlot, const float* mtx,
                     bgfx::ViewId v) const {
        if (!(perDraw() & 1u) || !foldOn() || mtx == nullptr)
            return false;
        const ViewW* const vw = viewW(v);
        if (vw == nullptr)
            return false;
        const DrawBox b = mr.drawBox(i, pass, skinSlot);
        if (!b.ok)
            return false;
        double lo = 0.0, sum = 0.0;
        for (int j = 0; j < 4; ++j) {
            double mj = 0.0, aj = 0.0;
            for (int r = 0; r < 4; ++r) {
                mj += static_cast<double>(mtx[j * 4 + r]) * vw->w[r];
                aj += std::fabs(static_cast<double>(mtx[j * 4 + r])) * vw->aw[r];
            }
            if (j == 3) {
                lo += mj;
                sum += aj;
                break;
            }
            lo += mj * (mj >= 0.0 ? b.lo[j] : b.hi[j]);
            sum += aj * std::max(std::fabs(static_cast<double>(b.lo[j])), std::fabs(static_cast<double>(b.hi[j])));
        }
        return sum > 0.0 && std::isfinite(sum) && lo > 1e-4 * sum;
    }
    // Per view: the w column of its view times projection, and the same of their absolute values, as GsVramBackend set
    // them in replay `replay`.
    struct ViewW {
        uint32_t replay = ~0u;
        bool ok = false;
        double w[4] = {}, aw[4] = {};
    };
    mutable std::vector<ViewW> m_viewW;
    const ViewW* viewW(bgfx::ViewId v) const {
        const ::kernel::GsVramBackend& gv = ::kernel::getGsVramBackend();
        if (!gv.replaying || v >= ::kernel::GsVramBackend::kMaxViews)
            return nullptr;
        if (m_viewW.empty())
            m_viewW.resize(::kernel::GsVramBackend::kMaxViews);
        ViewW& e = m_viewW[v];
        if (e.replay != gv.replayNo) {
            e.replay = gv.replayNo;
            e.ok = false;
            if (const ::kernel::GsVramBackend::Seg* sg = gv.segOf(v)) {
                for (int r = 0; r < 4; ++r) {
                    e.w[r] = e.aw[r] = 0.0;
                    for (int k = 0; k < 4; ++k) {
                        e.w[r] += static_cast<double>(sg->vmat[r * 4 + k]) * sg->pmat[k * 4 + 3];
                        e.aw[r] += std::fabs(static_cast<double>(sg->vmat[r * 4 + k]) * sg->pmat[k * 4 + 3]);
                    }
                }
                e.ok = true;
            }
        }
        return e.ok ? &e : nullptr;
    }
    bgfx::UniformHandle u_vuLight = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_gsZ = BGFX_INVALID_HANDLE;
    float gsZ[8] = {};  // the GS Z terms of the model draw being submitted (gsZTerms)
    // haze_terrain's sea crossfade (vs_modeltex / vs_modellit), zero for every other draw.
    bgfx::UniformHandle u_seaFade = BGFX_INVALID_HANDLE;
    // Sets the global fog uniforms for one draw (FogBackend::applyUniforms, bound by graphInit);
    // the argument is the draw's PRIM FGE.
    void (*applyDrawFog)(bool fge) = nullptr;
    void (*setDrawLod)(const float* lod) = nullptr;  // u_gsLod for the next applyDrawFog
    void (*setDrawAtest)(const float* t) = nullptr;  // u_gsAtest for the next applyDrawFog
    bool initialized = false;
    std::unordered_map<int32_t /*meshResource*/, ModelRenderer> cache;

    // The cache keeps every model the game holds (a freed block leaves through invalidateRange). endFrame lets the
    // least recently drawn go only while the cache holds over half of a bgfx buffer pool: counted in buffers, not
    // surfaces, as a model's surfaces share theirs (sharedBuffersOn). Consecutive surfaces sharing a buffer count once.
    struct BufferUse {
        uint32_t vb = 0, ib = 0, dvb = 0;
        BufferUse& operator+=(const BufferUse& o) {
            vb += o.vb;
            ib += o.ib;
            dvb += o.dvb;
            return *this;
        }
        BufferUse& operator-=(const BufferUse& o) {
            vb -= o.vb;
            ib -= o.ib;
            dvb -= o.dvb;
            return *this;
        }
        bool over(const BufferUse& cap) const { return vb > cap.vb || ib > cap.ib || dvb > cap.dvb; }
    };
    static BufferUse bufferUse(const ModelRenderer& mr) {
        BufferUse u;
        uint16_t vb = UINT16_MAX, vb2 = UINT16_MAX, ib = UINT16_MAX, dvb = UINT16_MAX;
        auto count = [](auto h, uint16_t& last, uint32_t& n) {
            if (bgfx::isValid(h) && h.idx != last) {
                last = h.idx;
                ++n;
            }
        };
        for (size_t i = 0; i < mr.surfaceCount(); ++i) {
            const auto& rs = mr.surface(i);
            count(rs.vbh, vb, u.vb);
            count(rs.vbh2, vb2, u.vb);
            count(rs.ibh, ib, u.ib);
            count(rs.dvbh, dvb, u.dvb);
            u.dvb += static_cast<uint32_t>(rs.dvbhInst.size());
        }
        return u;
    }
    static BufferUse bufferBudget() {
        BufferUse b{2048, 2048, 2048};
        if (const bgfx::Caps* c = bgfx::getCaps())
            b = {c->limits.maxVertexBuffers / 2, c->limits.maxIndexBuffers / 2, c->limits.maxDynamicVertexBuffers / 2};
        return b;
    }
    uint32_t frameNo = 0;
    uint32_t packGen = 0;  // texenh::generation() the cached models were built under
    std::unordered_map<int32_t /*meshResource*/, uint32_t /*frameNo*/> lastDrawn;
    std::set<uint32_t> cachedKeys;   // cache's keys, ordered for the range lookup
    std::vector<int32_t> freedKeys;  // entries whose block was freed, dropped at the next lookup

    void invalidateRange(uint32_t lo, uint32_t hi) {
        for (auto it = cachedKeys.lower_bound(lo); it != cachedKeys.end() && *it < hi; it = cachedKeys.erase(it))
            freedKeys.push_back(static_cast<int32_t>(*it));
        // A build started ahead of the draw whose model block goes onto a free list is dropped: the
        // address can now hold another model.
        for (auto it = prefetches.lower_bound(lo > prefetchMaxOwn ? lo - prefetchMaxOwn : 0u);
             it != prefetches.end() && it->first < hi;) {
            if (lo < it->second->ownEnd) {
                prefetchLimbo.push_back(std::move(it->second));
                it = prefetches.erase(it);
            } else
                ++it;
        }
    }

    // What a build reads from PS2 memory, for its snapshot: the spans, the words among them it follows as pointers
    // (written apart by the content key), and the bytes of its records it never reads (left out of the key: the game
    // writes some of them, such as the header's data and packet words and the GS packets of the surface records).
    // False when a span is not mapped.
    struct BuildSpans {
        std::vector<std::pair<uint32_t, uint32_t>> spans;
        std::vector<uint32_t> ptrs;                       // addresses of the pointer words the build follows
        std::vector<std::pair<uint32_t, uint32_t>> skip;  // (address, bytes) loadNmoRelocatedHeader never reads
        std::vector<char> nto;                            // spans[i] is a texture's NTO2 (ntoDigest)
        uint32_t nmo = 0;
    };
    // The keys of the parked builds, for a build job to look up on its worker (meshReuseOn).
    struct ParkedKeys {
        std::mutex m;
        std::unordered_multiset<uint64_t> keys;
        bool has(uint64_t k) {
            std::lock_guard<std::mutex> lk(m);
            return keys.count(k) != 0;
        }
        void add(uint64_t k) {
            std::lock_guard<std::mutex> lk(m);
            keys.insert(k);
        }
        void remove(uint64_t k) {
            std::lock_guard<std::mutex> lk(m);
            if (auto it = keys.find(k); it != keys.end())
                keys.erase(it);
        }
        void clear() {
            std::lock_guard<std::mutex> lk(m);
            keys.clear();
        }
    };
    ParkedKeys parkedKeys;

    using CacheNode = std::unordered_map<int32_t, ModelRenderer>::node_type;
    struct Prefetch : std::enable_shared_from_this<Prefetch> {
        enum : int { Queued, Running, Done };
        std::atomic<int> state{Queued};
        const uint8_t* base = nullptr;  // live XFF container
        size_t size = 0;
        uint32_t nmo = 0;                // the NMO header the build parses (live +0x10)
        uint32_t ownEnd = 0;             // the container from its header to the NMO header's end
        uint32_t frame = 0;              // frameNo when queued (AOM_MESH_BUILD_NAMES)
        uint64_t key = 0;                // contentKey of `snap` (0: none), once keyState is 2
        BuildSpans bs;                   // the walk `snap` was taken from, for the key
        ParkedKeys* parked = nullptr;    // meshReuseOn: the job keys the snapshot first
        std::atomic<int> keyState{0};    // 0 not keyed, 1 a thread is keying, 2 keyed
        std::atomic<bool> reuse{false};  // the job found its key parked and built nothing
        NmoSnapshot snap;
        ModelRenderer::Prepared prepared;
        ModelRenderer::Prepared local;  // take()'s own build when the worker is still running
        std::mutex m;
        std::condition_variable cv;
        std::shared_ptr<JobGroup> group;  // the build's texture jobs once posted (texJobsOn)
        std::chrono::steady_clock::time_point parsed;
        // finishAhead (main thread): the renderer made from `prepared` before the model's first draw, whole once
        // aheadDone, under texenh generation aheadGen.
        CacheNode ahead;
        bool aheadDone = false;
        uint32_t aheadGen = 0, aheadFrame = 0;
        std::string name;  // AOM_MESH_BUILD_NAMES
        // Any thread: the snapshot's content key, made by the first caller, waited for by the others.
        void ensureKey() {
            int s = 0;
            if (keyState.compare_exchange_strong(s, 1)) {
                const uint64_t k = contentKey(snap, bs);
                {
                    std::lock_guard<std::mutex> lk(m);
                    key = k;
                    keyState = 2;
                }
                cv.notify_all();
                return;
            }
            if (s == 1) {
                std::unique_lock<std::mutex> lk(m);
                cv.wait(lk, [this] { return keyState.load() == 2; });
            }
        }
        void run(bool urgent = false) {  // any thread; the first caller builds, a later one returns
            int s = Queued;
            if (!state.compare_exchange_strong(s, Running))
                return;
            if (parked) {
                // Keyed on the worker, off the draw thread; a parked build of this content is taken at the draw.
                ensureKey();
                if (key && parked->has(key)) {
                    reuse = true;
                    complete();
                    return;
                }
            }
            NmoSnapshot* prev = tl_nmoSnapshot;
            tl_nmoSnapshot = &snap;
            if (!texJobsOn()) {
                ModelRenderer::prepareFromMemory(nmoHostPtr(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(base))),
                                                 size, prepared);
                tl_nmoSnapshot = prev;
                complete();
                return;
            }
            // The surfaces here; each texture a pool job, the last one to end completing the build.
            const auto t0 = std::chrono::steady_clock::now();
            const bool ok = ModelRenderer::prepareModel(
                nmoHostPtr(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(base))), size, prepared);
            tl_nmoSnapshot = prev;
            parsed = std::chrono::steady_clock::now();
            prepared.parseUs = ModelRenderer::microsBetween(t0, parsed);
            const size_t n = prepared.decoded.size();
            if (!ok || n == 0) {
                prepared.ok = ok;
                complete();
                return;
            }
            std::shared_ptr<Prefetch> self = shared_from_this();
            auto g = std::make_shared<JobGroup>(
                n, [self](size_t t) { ModelRenderer::prepareTexture(self->prepared, t); },
                [self] {
                    self->prepared.texUs = ModelRenderer::microsBetween(self->parsed, std::chrono::steady_clock::now());
                    self->prepared.ok = true;
                    self->complete();
                });
            {
                std::lock_guard<std::mutex> lk(m);
                group = g;
            }
            cv.notify_all();
            texJobs().postTextures(std::move(g), urgent);
        }
        // finishAhead made the whole renderer (main thread): the snapshot and the decoded model it came from go, on a
        // worker. Nothing reads them again: the draw takes the renderer, and dropAhead clears prepared.ok.
        // AOM_MESH_DROP_SOURCES (=0 off).
        void dropSources() {
            static const bool s_on = [] {
                const char* v = std::getenv("AOM_MESH_DROP_SOURCES");
                return !(v && v[0] == '0');
            }();
            if (!s_on || reuseVerifyOn() || (parked && keyState.load() != 2))
                return;
            struct Sources {
                std::unique_ptr<uint8_t[]> bytes;
                NmoModel model;
                std::vector<NtoTexture> decoded;
                std::vector<std::vector<uint8_t>> texChain;
            };
            auto s = std::make_shared<Sources>();
            s->bytes = std::move(snap.bytes);
            snap.spans.clear();
            s->model = std::move(prepared.model);
            s->decoded = std::move(prepared.decoded);
            s->texChain = std::move(prepared.texChain);
            prepared.model = NmoModel{};
            prepared.decoded = std::vector<NtoTexture>(s->decoded.size());  // logBuildName's count
            prepared.texChain.clear();
            bs = BuildSpans{};
            backgroundAssetJobs().post([s = std::move(s)]() mutable { s.reset(); });
        }
        // Lets go of `group`: its jobs hold this build (`self`), so keeping it would keep both for good. The
        // thread running the group holds its own reference until runOne returns.
        void complete() {
            if (snap.missed)
                prepared.ok = false;
            std::shared_ptr<JobGroup> g;
            {
                std::lock_guard<std::mutex> lk(m);
                state = Done;
                g = std::move(group);
            }
            cv.notify_all();
        }
        // The draw's turn: build it here if no worker has started. A running worker gets 2 ms;
        // then the draw builds its own copy from the snapshot (in parallel, as the draw-time build
        // did) rather than wait on a low-priority thread a busy machine may not be running. With the
        // texture jobs on the pool, a build whose jobs are posted gets the draw's help instead.
        ModelRenderer::Prepared* take() {
            run(true);
            std::shared_ptr<JobGroup> g;
            {
                std::unique_lock<std::mutex> lk(m);
                if (cv.wait_for(lk, std::chrono::milliseconds(2),
                                [this] { return state.load() == Done || (texJobsOn() && group); })) {
                    if (state.load() == Done)
                        return prepared.ok ? &prepared : nullptr;
                    g = group;
                }
            }
            if (g) {
                g->finish();
                std::unique_lock<std::mutex> lk(m);
                cv.wait(lk, [this] { return state.load() == Done; });
                return prepared.ok ? &prepared : nullptr;
            }
            NmoSnapshot* prev = tl_nmoSnapshot;
            tl_nmoSnapshot = &snap;
            ModelRenderer::prepareFromMemory(nmoHostPtr(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(base))), size,
                                             local);
            tl_nmoSnapshot = prev;
            if (snap.missed)
                local.ok = false;
            return local.ok ? &local : nullptr;
        }
    };
    std::map<uint32_t /*container*/, std::shared_ptr<Prefetch>> prefetches;
    // Prefetches dropped this frame; a garbage move of their model takes one back (movePrefetch).
    std::vector<std::shared_ptr<Prefetch>> prefetchLimbo;
    // The build reads the snapshot taken at the old address, which holds the bytes the move copied.
    bool movePrefetch(int32_t oldRes, int32_t newRes) {
        if (oldRes == 0 || newRes == 0 || oldRes == newRes)
            return false;
        auto own = [&](const std::shared_ptr<Prefetch>& q) { return q->nmo == static_cast<uint32_t>(oldRes); };
        auto p = std::find_if(prefetchLimbo.begin(), prefetchLimbo.end(), own);
        // A block that slides by less than its size leaves its prefetch in place, under the old key.
        auto m = prefetches.end();
        if (p == prefetchLimbo.end()) {
            m = std::find_if(prefetches.begin(), prefetches.end(), [&](const auto& kv) { return own(kv.second); });
            if (m == prefetches.end())
                return false;
        }
        const std::shared_ptr<Prefetch>& found = p != prefetchLimbo.end() ? *p : m->second;
        const NmoBlob blob = resolveBlob(newRes);
        if (!blob.base || blob.size != found->size || !nmoIsRelocatedXff(blob.base))
            return false;
        const uint32_t b = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(blob.base));
        const uint32_t nmo = reinterpret_cast<const uint32_t*>(blob.base)[4];
        if (nmo < b || prefetches.count(b))
            return false;
        std::shared_ptr<Prefetch> q = found;
        if (p != prefetchLimbo.end())
            prefetchLimbo.erase(p);
        else
            prefetches.erase(m);
        q->nmo = nmo;
        q->ownEnd = nmo + 0x70;
        prefetchMaxOwn = std::max(prefetchMaxOwn, q->ownEnd - b);
        prefetches[b] = std::move(q);
        return true;
    }
    uint32_t prefetchMaxOwn = 0;  // the longest [container, ownEnd), bounding the free lookup
    uint32_t prefetchUsed = 0, prefetchMissed = 0, prefetchMismatch = 0;

    // A model made final at nmoHdr (modelInitialize, or a garbage move no cached build followed) is a new
    // model there: a build still cached under that key is of the block freed before it, and a garbage move
    // of this model would otherwise carry that build to its new address.
    void dropStaleBuild(int32_t key) {
        parkBuild(key);
        lastDrawn.erase(key);
        cachedKeys.erase(static_cast<uint32_t>(key));
        freedKeys.erase(std::remove(freedKeys.begin(), freedKeys.end(), key), freedKeys.end());
        for (auto* v : {&movedFrom, &movedKept})
            v->erase(std::remove_if(
                         v->begin(), v->end(),
                         [key](const std::pair<int32_t, int32_t>& m) { return m.first == key || m.second == key; }),
                     v->end());
    }

    static bool buildSpans(uint32_t b, BuildSpans& out) {
        auto rd = [](uint32_t a) {
            uint32_t v;
            std::memcpy(&v, reinterpret_cast<const void*>(static_cast<uintptr_t>(a)), 4);
            return v;
        };
        const uint32_t nmo = rd(b + 0x10);
        out.nmo = nmo;
        if (nmo < b)
            return false;  // the container is found by scanning back from the NMO header
        auto& spans = out.spans;
        spans = {{b, b + 0x14}, {nmo, nmo + 0x70}};
        out.ptrs = {b + 0x10, nmo + 0x40, nmo + 0x50, nmo + 0x60};
        // The container's magic and +0x10, the header's magic and its three (pointer, count) pairs.
        out.skip = {{b + 4, 0x0C}, {nmo + 4, 0x3C}, {nmo + 0x48, 8}, {nmo + 0x58, 8}, {nmo + 0x68, 8}};
        const uint32_t texPtr = rd(nmo + 0x40), texCnt = rd(nmo + 0x44);
        const uint32_t surfPtr = rd(nmo + 0x50), surfCnt = rd(nmo + 0x54);
        const uint32_t geoPtr = rd(nmo + 0x60), geoCnt = rd(nmo + 0x64);
        if (surfPtr >= 0x100000) {
            spans.push_back({surfPtr, surfPtr + surfCnt * 288});
            // A surface record's +0x18, +0x1C, +0x2C, +0x3C and its A+D block's register ids, with the values of
            // ALPHA_1/2, TEST_1 and CLAMP_1/2 (loadNmoRelocatedHeader's surface loop).
            for (uint32_t i = 0; i < surfCnt && surfCnt <= 0x10000; ++i) {
                const uint32_t se = surfPtr + i * 288;
                out.skip.insert(out.skip.end(), {{se, 0x18}, {se + 0x20, 0x0C}, {se + 0x30, 0x0C}, {se + 0x40, 0x40}});
                for (uint32_t ad = 0x80; ad <= 0xF0; ad += 0x10) {
                    if (!::kernel::ps2mem::isMapped(se + ad, 0x10))
                        break;
                    const uint32_t id = rd(se + ad + 8);
                    if (id != 0x42 && id != 0x47 && id != 0x08 && id != 0x43 && id != 0x09)
                        out.skip.push_back({se + ad, 8});
                    out.skip.push_back({se + ad + 0x0C, 4});
                }
                out.skip.push_back({se + 0x100, 0x20});
            }
        }
        if (geoPtr >= 0x100000 && geoCnt != 0 && geoCnt <= 0x10000) {
            spans.push_back({geoPtr, geoPtr + geoCnt * 32});
            for (uint32_t i = 0; i < geoCnt; ++i) {
                const uint32_t ge = geoPtr + i * 32;
                out.skip.insert(out.skip.end(), {{ge + 0x0C, 4}, {ge + 0x14, 0x0C}});
                const uint32_t size = rd(ge), strip = rd(ge + 0x10);
                if (size == 0 || size > (8u << 20) || strip < 0x100000)
                    continue;
                out.ptrs.push_back(ge + 0x10);
                spans.push_back({strip, strip + size});
            }
        }
        if (texCnt <= 0x1000 && texPtr >= 0x100000) {
            spans.push_back({texPtr, texPtr + texCnt * 32});
            for (uint32_t i = 0; i < texCnt; ++i) {
                const uint32_t te = texPtr + i * 32;
                out.skip.insert(out.skip.end(), {{te, 4}, {te + 8, 8}, {te + 0x14, 0x0C}});
                const uint32_t name = rd(te + 4), res = rd(te + 0x10);
                if (name >= 0x100000) {
                    const size_t n = strnlen(reinterpret_cast<const char*>(static_cast<uintptr_t>(name)), 64);
                    out.ptrs.push_back(te + 4);
                    spans.push_back({name, name + static_cast<uint32_t>(std::min<size_t>(n + 1, 64))});
                }
                if (res < 0x100000)
                    continue;
                out.ptrs.push_back(te + 0x10);
                spans.push_back({res, res + 0x24});
                out.skip.push_back({res, 0x1C});
                const uint32_t nto = rd(res + 0x20), xff = rd(res + 0x1C);
                if (xff >= 0x100000) {
                    out.ptrs.push_back(res + 0x1C);
                    if (xff != b)
                        out.skip.push_back({xff, 0x14});  // the texture's container: its +0x14 (size) alone
                    spans.push_back({xff, xff + 0x18});
                }
                if (nto >= 0x100000) {
                    out.ptrs.push_back(res + 0x20);
                    out.nto.resize(spans.size(), 0);
                    out.nto.push_back(1);
                    spans.push_back({nto, nto + std::max<uint32_t>(4, xff >= 0x100000 ? rd(xff + 0x14) : 0)});
                }
            }
        }
        out.nto.resize(spans.size(), 0);
        for (const auto& sp : spans)
            if (sp.second <= sp.first || !::kernel::ps2mem::isMapped(sp.first, sp.second - sp.first))
                return false;
        return true;
    }

    // AOM_MESH_REUSE=0: a build goes when its block is freed. On: it is parked under the content key of what it
    // read, and a model made final later whose snapshot has the same key (the same terrain chip streamed back in,
    // wherever it lands) takes it instead of building. AOM_MESH_REUSE_MB caps the parked builds (256 MB), the
    // least recently parked going first.
    static bool meshReuseOn() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_MESH_REUSE");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    static size_t meshReuseCap() {
        static const size_t s_cap = [] {
            const char* v = std::getenv("AOM_MESH_REUSE_MB");
            const int mb = v ? std::atoi(v) : 0;
            return static_cast<size_t>(mb > 0 ? mb : 256) << 20;
        }();
        return s_cap;
    }
    // The snapshot's ranges in the order the walk took them, each by its length and bytes, with the record bytes the
    // build never reads cleared and a texture's range by what loadNto reads of it (ntoDigest); each pointer the build
    // follows by whether it passes the build's 0x100000 test alone. The build keeps no PS2 address (a draw binds them
    // again, bindLive), so two snapshots with one key make the same build wherever their blocks are: a chip streamed
    // back in, its texture block too. 0: no key. `parts`: each range's hash (diagnostics).
    static uint64_t contentKey(const NmoSnapshot& s, const BuildSpans& bs, std::vector<uint64_t>* parts = nullptr) {
        const size_t total = s.size - 0x10000;
        std::vector<uint8_t> w(s.bytes.get(), s.bytes.get() + total);
        auto at = [&s](uint32_t a, uint32_t len = 4) -> size_t {
            auto it = std::upper_bound(s.spans.begin(), s.spans.end(), a,
                                       [](uint32_t v, const NmoSnapshot::Span& sp) { return v < sp.lo; });
            if (it == s.spans.begin() || static_cast<uint64_t>(a) + len > (it - 1)->hi)
                return SIZE_MAX;
            return (it - 1)->off + (a - (it - 1)->lo);
        };
        for (const auto& [a, len] : bs.skip) {
            const size_t o = at(a, len);
            if (o != SIZE_MAX)
                std::memset(w.data() + o, 0, len);
        }
        uint64_t hp = keyMix(0x51ED270B27D9A5C3ull, bs.ptrs.size());
        for (uint32_t a : bs.ptrs) {
            const size_t o = at(a);
            if (o == SIZE_MAX)
                return 0;
            uint32_t v;
            std::memcpy(&v, w.data() + o, 4);
            hp = keyMix(hp, v >= 0x100000u);
            std::memset(w.data() + o, 0, 4);
        }
        if (parts)
            parts->assign(1, hp);
        uint64_t h = hp;
        for (size_t i = 0; i < bs.spans.size(); ++i) {
            const uint32_t a = bs.spans[i].first, n = bs.spans[i].second - a;
            const size_t o = at(a, n);
            if (o == SIZE_MAX)
                return 0;
            uint64_t r = keyMix(0x2545F4914F6CDD1Dull, n);
            r = bs.nto[i] ? ntoDigest(s.bytes.get() + o, n, r) : keyBytes(r, w.data() + o, n);
            if (r == 0)
                return 0;
            if (parts)
                parts->push_back(r);
            h = keyMix(h, r);
        }
        return h ? h : 1;
    }
    static uint64_t keyMix(uint64_t h, uint64_t v) {
        h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2);
        h *= 0xFF51AFD7ED558CCDull;
        return h ^ (h >> 33);
    }
    static uint64_t keyBytes(uint64_t h, const uint8_t* p, size_t n) {
        return keyMix(keyMix(h, n), XXH3_64bits_withSeed(p, n, h));
    }
    // What the build reads of a texture's range (loadNto, texpack::ntoBase, finishFromMemory): its magic, the
    // header's +0x14..+0x1F, +0x74..+0x7B, +0x80..+0x8B and +0x90..+0x97, the texels, and the CLUT bytes loadNto
    // takes after them. The rest (the GS packets and per-frame words the game writes in the header and after the
    // texels, and the container's tables) changes no decode. 0: no key (texels that end before they start).
    static uint64_t ntoDigest(const uint8_t* f, size_t size, uint64_t h) {
        if (size < 4 || std::memcmp(f, "NTO2", 4) != 0)
            return keyBytes(h, f, std::min<size_t>(size, 4));
        if (size < 32)
            return keyBytes(h, f, size);
        h = keyBytes(h, f + 0x14, 12);
        if (size >= 0x98) {
            h = keyBytes(h, f + 0x74, 8);
            h = keyBytes(h, f + 0x80, 12);
            h = keyBytes(h, f + 0x90, 8);
        }
        uint32_t pixStart, pixEnd, gs;
        std::memcpy(&pixStart, f + 0x14, 4);
        std::memcpy(&pixEnd, f + 0x18, 4);
        std::memcpy(&gs, f + 0x1C, 4);
        const size_t e = std::min<size_t>(size, pixEnd);
        if (pixStart > e)
            return 0;
        h = keyBytes(h, f + pixStart, e - pixStart);
        const uint8_t psm = static_cast<uint8_t>(gs & 0xFF);
        const size_t clutFull = psm == 0x14 ? 64 : (psm == 0x13 ? 1024 : 0);
        if (clutFull && pixEnd < size) {
            const size_t n = std::min(ntoClutLength(f, size, pixEnd, psm), clutFull);
            h = keyBytes(h, f + pixEnd, n);
        }
        return h;
    }

    struct ParkedBuild {
        CacheNode node;
        uint64_t key = 0;
        uint32_t gen = 0;
        size_t bytes = 0;
        uint64_t digest = 0;  // AOM_MESH_REUSE_VERIFY: preparedDigest of its build
    };
    std::deque<ParkedBuild> parkedBuilds;  // oldest first
    size_t parkedBytes = 0;
    uint32_t reuseHits = 0, reuseParked = 0, reuseEvicted = 0, reuseVerified = 0, reuseDiffer = 0, reuseLost = 0;
    std::unordered_map<int32_t, uint64_t> buildKey;     // cache key -> the content key of its build
    std::unordered_map<int32_t, uint64_t> buildDigest;  // AOM_MESH_REUSE_VERIFY: cache key -> preparedDigest

    // Drops the cache entry `k`, parking its build when it has a key and no draw has left state in it.
    void parkBuild(int32_t k) {
        auto it = cache.find(k);
        const auto kk = buildKey.find(k);
        const uint64_t key = kk != buildKey.end() ? kk->second : 0;
        if (kk != buildKey.end())
            buildKey.erase(kk);
        uint64_t digest = 0;
        if (auto d = buildDigest.find(k); d != buildDigest.end()) {
            digest = d->second;
            buildDigest.erase(d);
        }
        if (it == cache.end())
            return;
        if (!meshReuseOn() || key == 0 || !it->second.loaded() || !it->second.reusable()) {
            cache.erase(it);
            return;
        }
        ParkedBuild pb;
        pb.node = cache.extract(it);
        pb.key = key;
        pb.gen = texenh::generation();
        pb.bytes = pb.node.mapped().hostBytes();
        pb.digest = digest;
        parkNode(std::move(pb));
        if (lodXfadeSingleView())
            lodParked[k] = {key, frameNo};
    }
    void parkNode(ParkedBuild&& pb) {
        parkedBytes += pb.bytes;
        parkedKeys.add(pb.key);
        parkedBuilds.push_back(std::move(pb));
        ++reuseParked;
        std::vector<uint64_t> gone;
        while (parkedBytes > meshReuseCap() && !parkedBuilds.empty()) {
            parkedBytes -= parkedBuilds.front().bytes;
            parkedKeys.remove(parkedBuilds.front().key);
            gone.push_back(parkedBuilds.front().key);
            parkedBuilds.pop_front();
            ++reuseEvicted;
        }
        for (uint64_t k : gone)
            rebuildUnparked(k);
    }
    // A prefetch whose job built nothing because its content was parked builds after all, on its worker, once that
    // build has left the pool before the model's draw (evicted, or taken by another draw); else the draw builds it.
    void rebuildUnparked(uint64_t key) {
        if (key == 0 || parkedKeys.has(key))
            return;
        for (auto& kv : prefetches) {
            const std::shared_ptr<Prefetch>& q = kv.second;
            if (q->keyState.load() != 2 || q->key != key || !q->reuse.load() || q->state.load() != Prefetch::Done)
                continue;
            q->reuse = false;
            q->state = Prefetch::Queued;
            if (texJobsOn())
                texJobs().postBuild([q] { q->run(); });
            else
                backgroundAssetJobs().post([q] { q->run(); });
        }
    }
    // The parked build of `key`, taken out of the pool (its digest in unparkedDigest), or an empty node.
    CacheNode unpark(uint64_t key) {
        const uint32_t gen = texenh::generation();
        for (auto it = parkedBuilds.end(); it != parkedBuilds.begin();) {
            --it;
            if (it->key != key || it->gen != gen)
                continue;
            CacheNode n = std::move(it->node);
            unparkedDigest = it->digest;
            parkedBytes -= it->bytes;
            parkedKeys.remove(key);
            parkedBuilds.erase(it);
            ++reuseHits;
            rebuildUnparked(key);
            return n;
        }
        return CacheNode{};
    }
    uint64_t unparkedDigest = 0;
    void clearParked() {
        parkedBuilds.clear();
        parkedBytes = 0;
        parkedKeys.clear();
    }

    static bool buildNamesOn() {
        static const bool s_names = std::getenv("AOM_MESH_BUILD_NAMES") != nullptr;
        return s_names;
    }
    // AOM_MESH_FINISH_AHEAD (=0 off): a prefetched build that is done before its model's first draw is made into its
    // renderer (finishStep: its bgfx textures, then its surfaces' buffers) at the end of each frame, up to
    // AOM_MESH_FINISH_AHEAD_UNITS a frame (finishStep's units: each 64 KB handed to bgfx, plus a few for a texture, a
    // palettized texture's levels and a buffer), so the render thread creates them over the frames before the draw
    // instead of all in the one after it. The draw takes the renderer and finishes what is left; its log lines print
    // there, as a build made at the draw prints them.
    static constexpr int kFinishAheadUnits = 128;
    static int finishAheadUnits() {
        static const int s_units = [] {
            const char* on = std::getenv("AOM_MESH_FINISH_AHEAD");
            if (on && on[0] == '0')
                return 0;
            const char* v = std::getenv("AOM_MESH_FINISH_AHEAD_UNITS");
            const int n = v ? std::atoi(v) : 0;
            return n > 0 ? n : kFinishAheadUnits;
        }();
        return s_units;
    }
    void finishAhead() {
        const int units = finishAheadUnits();
        // The diagnostics' per-surface lines name the draw's mesh resource, which a build made ahead does not know.
        if (units <= 0 || prefetches.empty() || AOM_DBG_ON(NmoAlphadump) || AOM_DBG_ON(NmoTexdiag))
            return;
        const uint32_t gen = texenh::generation();
        std::vector<Prefetch*> todo;
        for (auto& kv : prefetches) {
            Prefetch& q = *kv.second;
            if (!q.aheadDone && q.state.load() == Prefetch::Done && !q.reuse.load() && q.prepared.ok &&
                q.prepared.packGen == gen)
                todo.push_back(&q);
        }
        // A build begun goes on first, then the oldest.
        std::sort(todo.begin(), todo.end(), [](const Prefetch* a, const Prefetch* b) {
            if (a->ahead.empty() != b->ahead.empty())
                return !a->ahead.empty();
            return a->frame != b->frame ? a->frame < b->frame : a->nmo < b->nmo;
        });
        int budget = units;
        for (Prefetch* q : todo) {
            if (budget <= 0)
                break;
            if (q->ahead.empty()) {
                std::unordered_map<int32_t, ModelRenderer> one;
                q->ahead = one.extract(one.try_emplace(static_cast<int32_t>(q->nmo)).first);
                q->aheadGen = gen;
            }
            if (q->ahead.mapped().finishStep(q->prepared, budget, true)) {
                q->aheadDone = true;
                q->aheadFrame = frameNo;
                q->dropSources();
            }
        }
    }
    // A prefetch dropped before its draw: a whole renderer made ahead is parked under its content key like a cached
    // build (meshReuseOn), else let go here, on the main thread.
    void dropAhead(Prefetch& q, bool park = true) {
        if (q.ahead.empty())
            return;
        CacheNode n = std::move(q.ahead);
        q.ahead = CacheNode{};
        const bool whole = q.aheadDone;
        q.aheadDone = false;
        const bool parks = park && whole && meshReuseOn() && q.key && q.aheadGen == texenh::generation() &&
                           n.mapped().loaded() && n.mapped().reusable();
#if AOM_DEBUG_TOOLS
        if (buildNamesOn())
            SDL_Log("[gs-mesh-ahead] frame=%u dropped name=%s queued=%u made=%u %s surfaces=%zu %s", frameNo,
                    q.name.c_str(), q.frame, q.aheadFrame, whole ? "whole" : "part", n.mapped().surfaceCount(),
                    parks ? "parked" : "let go");
#endif
        if (parks) {
            ParkedBuild pb;
            pb.node = std::move(n);
            pb.key = q.key;
            pb.gen = q.aheadGen;
            pb.bytes = pb.node.mapped().hostBytes();
            pb.digest = reuseVerifyOn() ? reuseDigest(q.prepared) : 0;
            parkNode(std::move(pb));
        }
        q.prepared.ok = false;  // finishStep took its texture levels: a draw builds again
    }

    void prefetchModel(uint32_t nmoHdr) {
        if (!initialized)
            return;
        dropStaleBuild(static_cast<int32_t>(nmoHdr));
        const uint64_t t0 = SDL_GetPerformanceCounter();
        const NmoBlob blob = resolveBlob(static_cast<int32_t>(nmoHdr));
        if (!blob.base || !blob.size || !nmoIsRelocatedXff(blob.base))
            return;
        const uint32_t b = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(blob.base));
        if (auto old = prefetches.find(b); old != prefetches.end()) {
            dropAhead(*old->second);
            prefetches.erase(old);
        }
        auto p = std::make_shared<Prefetch>();
        p->base = blob.base;
        p->size = blob.size;
        p->frame = frameNo;
        BuildSpans bs;
        const bool spansOk = buildSpans(b, bs);
        p->nmo = bs.nmo;
        if (bs.nmo < b)
            return;
        p->ownEnd = bs.nmo + 0x70;
        if (!spansOk)
            return;
        p->snap.take(bs.spans);
#if AOM_DEBUG_TOOLS
        if (buildNamesOn()) {
            const uint32_t nameAt = static_cast<uint32_t>(rd32(static_cast<int32_t>(nmoHdr) + 0x70));
            p->name = nameAt >= 0x10000u && ::kernel::ps2mem::isMapped(nameAt, 4)
                          ? std::string(::kernel::ps2mem::ps2ptr<const char>(nameAt))
                          : std::string("?");
        }
#endif
        prefetches[b] = p;
        prefetchMaxOwn = std::max(prefetchMaxOwn, p->ownEnd - b);
        if (meshReuseOn()) {
            p->bs = std::move(bs);
            p->parked = &parkedKeys;
            if (reuseDiffOn()) {
                p->key = contentKey(p->snap, p->bs, &reuseDiffParts);
                p->keyState = 2;
                reuseDiff(nmoHdr, *p, p->bs);
            }
        }
        if (texJobsOn())
            texJobs().postBuild([p] { p->run(); });
        else
            backgroundAssetJobs().post([p] { p->run(); });
        if (AOM_DBG_ON(MeshPrefetchVerify))
            SDL_Log("[mesh-prefetch] queued nmoHdr=0x%08x blob=0x%08x copied=%zu pending=%zu main=%.0fus", nmoHdr, b,
                    p->snap.size, prefetches.size(),
                    static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1e6 /
                        static_cast<double>(SDL_GetPerformanceFrequency()));
    }

    // AOM_MESH_REUSE_DIFF=1 (debug): each prefetch's key and whether a parked build was taken; for a model prefetched
    // again under another key, the words of its normalized snapshot that changed since its last prefetch.
    static bool reuseDiffOn() {
#if AOM_DEBUG_TOOLS
        static const bool s_on = std::getenv("AOM_MESH_REUSE_DIFF") != nullptr;
        return s_on;
#else
        return false;
#endif
    }
    std::vector<uint64_t> reuseDiffParts;
    struct ReuseDiffSeen {
        uint64_t key = 0;
        std::vector<uint64_t> parts;
    };
    std::unordered_map<std::string, ReuseDiffSeen> reuseDiffSeen;
    void reuseDiff(uint32_t nmoHdr, const Prefetch& p, const BuildSpans& bs) {
        const uint32_t nameAt = static_cast<uint32_t>(rd32(static_cast<int32_t>(nmoHdr) + 0x70));
        const std::string name = nameAt >= 0x10000u && ::kernel::ps2mem::isMapped(nameAt, 4)
                                     ? std::string(::kernel::ps2mem::ps2ptr<const char>(nameAt))
                                     : std::string("?");
        const uint32_t b = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p.base));
        ReuseDiffSeen& seen = reuseDiffSeen[name];
        size_t alive = 0;  // cached builds of this key now (an older copy not freed yet)
        for (const auto& kv : buildKey)
            alive += kv.second == p.key;
        SDL_Log("[mesh-reuse] frame=%u name=%s base=0x%08x key=%016llx %s ranges=%zu ptrs=%zu alive=%zu", frameNo,
                name.c_str(), b, static_cast<unsigned long long>(p.key),
                parkedKeys.has(p.key) ? "HIT"
                : seen.key            ? (seen.key == p.key ? "same-key" : "changed")
                                      : "new",
                bs.spans.size(), bs.ptrs.size(), alive);
        if (seen.key && seen.key != p.key) {
            if (seen.parts.size() != reuseDiffParts.size())
                SDL_Log("[mesh-reuse]   ranges %zu -> %zu", seen.parts.size(), reuseDiffParts.size());
            int shown = 0;
            for (size_t i = 0; i < std::min(seen.parts.size(), reuseDiffParts.size()) && shown < 12; ++i) {
                if (seen.parts[i] == reuseDiffParts[i])
                    continue;
                if (i == 0) {
                    SDL_Log("[mesh-reuse]   the pointers differ");
                } else {
                    const auto& sp = bs.spans[i - 1];
                    SDL_Log("[mesh-reuse]   range %zu %s (container%+lld, %u bytes) differs", i - 1,
                            bs.nto[i - 1] ? "nto" : "raw", static_cast<long long>(sp.first) - static_cast<long long>(b),
                            sp.second - sp.first);
                }
                ++shown;
            }
        }
        seen.key = p.key;
        seen.parts = reuseDiffParts;
    }

    // AOM_MESH_PREFETCH_VERIFY: a digest of everything finishFromMemory reads from a Prepared.
    static uint64_t preparedDigest(const ModelRenderer::Prepared& p) {
        uint64_t h = 1469598103934665603ull;
        auto mix = [&h](const void* d, size_t n) {
            const uint8_t* c = static_cast<const uint8_t*>(d);
            for (size_t i = 0; i < n; ++i) {
                h ^= c[i];
                h *= 1099511628211ull;
            }
        };
        auto val = [&mix](const auto& v) { mix(&v, sizeof(v)); };
        val(p.ok);
        for (const auto& s : p.model.surfaces) {
            val(s.surfaceIndex);
            val(s.textureIndex);
            mix(s.textureName.data(), s.textureName.size());
            val(s.gsAlpha);
            val(s.gsTest);
            val(s.gsClamp);
            val(s.gsPrim);
            val(s.gsPrim2);
            val(s.multiTexture);
            val(s.envMap);
            val(s.textureIndex2);
            val(s.gsAlpha2);
            val(s.gsClamp2);
            for (const auto& v : s.vertices) {
                val(v.px);
                val(v.py);
                val(v.pz);
                val(v.nx);
                val(v.ny);
                val(v.nz);
                val(v.u);
                val(v.v);
                val(v.u2);
                val(v.v2);
                val(v.joints);
                val(v.weights);
                val(v.color);
                val(v.lit);
            }
            mix(s.indices.data(), s.indices.size() * sizeof(uint32_t));
        }
        for (const auto& n : p.model.textureNames)
            mix(n.data(), n.size() + 1);
        // ntoAddr is the copy's address in a prefetched build; the bytes finish reads through it are.
        for (const auto& t : p.model.inRamTextures) {
            val(t.ntoSize);
            if (t.ntoAddr && t.ntoSize >= 0x8C)
                mix(reinterpret_cast<const uint8_t*>(t.ntoAddr) + 0x80, 12);
        }
        for (size_t i = 0; i < p.decoded.size(); ++i) {
            const NtoTexture& t = p.decoded[i];
            val(p.texOk[i]);
            val(t.width);
            val(t.height);
            val(t.psm);
            val(t.levels);
            val(t.mmag);
            val(t.mmin);
            val(t.l);
            val(t.k);
            val(t.atst);
            val(t.aref);
            val(t.afail);
            mix(t.rgba.data(), t.rgba.size());
            mix(t.mips.data(), t.mips.size());
        }
        return h;
    }
    // Advances once no draw queued before it is left to submit or replay (the pass's end, or with a held tick the
    // next pass's frameBegin): another backend lets go of a texture a heap free took from its cache once it has.
    uint32_t queueGen = 0;
    void dropFreed() {
        for (int32_t k : freedKeys) {
            parkBuild(k);
            lastDrawn.erase(k);
        }
        freedKeys.clear();
        movedFrom.clear();
    }

    // A garbage move (garbageNmoCallBack) copies a model's block unchanged to a new address, so its
    // mesh is the one a rebuild there would make: the cached build moves with it. Until the old key
    // would have been dropped (dropFreed), draws queued under it still find the build.
    // A block that slides by less than its size keeps its old start allocated, so that key is never
    // freed: it stays found until the frame's draws are submitted (movedKept).
    std::vector<std::pair<int32_t, int32_t>> movedFrom, movedKept;
    bool moveModel(int32_t oldRes, int32_t newRes) {
        if (oldRes == 0 || newRes == 0 || oldRes == newRes)
            return false;
        auto freed = [this](int32_t k) { return std::find(freedKeys.begin(), freedKeys.end(), k) != freedKeys.end(); };
        auto it = cache.find(oldRes);
        if (it == cache.end() || !it->second.loaded())
            return false;
        const bool oldFreed = freed(oldRes);
        if (cache.count(newRes) && !freed(newRes))
            return false;
        cache.erase(newRes);
        buildKey.erase(newRes);
        buildDigest.erase(newRes);
        lastDrawn.erase(newRes);
        freedKeys.erase(
            std::remove_if(freedKeys.begin(), freedKeys.end(), [&](int32_t k) { return k == oldRes || k == newRes; }),
            freedKeys.end());
        auto node = cache.extract(oldRes);
        node.key() = newRes;
        node.mapped().dbgTag = newRes;
        cache.insert(std::move(node));
        cachedKeys.insert(static_cast<uint32_t>(newRes));
        if (auto ld = lastDrawn.find(oldRes); ld != lastDrawn.end()) {
            lastDrawn[newRes] = ld->second;
            lastDrawn.erase(oldRes);
        }
        for (auto* m : {&buildKey, &buildDigest})
            if (auto k = m->find(oldRes); k != m->end()) {
                (*m)[newRes] = k->second;
                m->erase(oldRes);
            }
        (oldFreed ? movedFrom : movedKept).emplace_back(oldRes, newRes);
        return true;
    }
    // A garbage move of a texture's NTO2 block (garbageNtoCallBack) after the frame queued its surfaces: they take
    // the header where the move left it, as texTransResolve reads the texture object only after the collector ran.
    // The submit reads the texture's CLUT, VIF row and K through it (ModelRenderer::bindLive).
    void moveTexture(uint32_t oldNto, const ntolive::Tex& moved) {
        if (oldNto == 0 || moved.nto == 0 || moved.nto == oldNto)
            return;
        for (std::vector<SurfaceRecord>* records : {&surfaceRecords, &parked.surfaceRecords})
            for (SurfaceRecord& r : *records) {
                if (r.tex1.nto == oldNto)
                    r.tex1 = moved;
                if (r.tex2.nto == oldNto)
                    r.tex2 = moved;
            }
    }
    std::unordered_map<int32_t, ModelRenderer>::iterator findCached(int32_t meshResource) {
        auto it = cache.find(meshResource);
        if (it != cache.end())
            return it;
        for (const auto& m : movedFrom)
            if (m.first == meshResource)
                return cache.find(m.second);
        for (const auto& m : movedKept)
            if (m.first == meshResource)
                return cache.find(m.second);
        return it;
    }

    // [meshvis] AOM_DIAG_MESHVIS: per host frame, what modelDisp did for each layout object, and
    // for an object drawn last frame but not this one, what decided it (a host skip, or the game
    // state the sort walk tests: lc+0x1b8, sub+0x20, sub+0x30, matBlock+0x260).
    enum MvOut : uint8_t { MvRigid = 1, MvSkin, MvHidden, MvNoRes, MvNoMesh, MvNoModel, MvNoWorld, MvDropped };
    struct MvRec {
        uint8_t out;
        int32_t mesh;
        const void* mr;
        uint32_t pal;
        bool hasB;
        float bmin[3], bmax[3];
    };
    std::unordered_map<uint32_t, MvRec> mvCur, mvPrev;
    std::unordered_map<uint32_t, uint32_t> mvLostAt;
    uint32_t mvFrames = 0, mvCalls = 0, mvEmptyFrames = 0, mvSkipped = 0, mvShared = 0, mvLostGame = 0, mvLostHost = 0,
             mvLostNoDraw = 0, mvBack = 0, mvLines = 0, mvWrongCull = 0, mvCut = 0, mvCamSplit = 0;
    // Camera eye the clip/sort path saw at this frame's first draw, against the one bgfx renders
    // with at frame end (both read from the camera context slot 0, ctx+0x140).
    bool mvHaveCullEye = false;
    float mvCullEye[3] = {0, 0, 0};
    static const float* mvCtxEye() {
        const uint32_t ctx = cameraContextArray();
        return ctx < 0x10000u ? nullptr : reinterpret_cast<const float*>(static_cast<uintptr_t>(ctx + 0x140));
    }
    int32_t mvLastCutRes = 0;
    static const char* mvName(uint8_t o) {
        static const char* const n[] = {"-",      "rigid",   "skin",    "hidden",           "noRes",
                                        "noMesh", "noModel", "noWorld", "queuedDrawDropped"};
        return o < 9 ? n[o] : "?";
    }
    // A queued surface whose cache entry was dropped before submitLayered ran.
    void mvDropped(int32_t lc) {
        auto it = mvCur.find(static_cast<uint32_t>(lc));
        if (it != mvCur.end() && it->second.out != MvDropped) {
            it->second.out = MvDropped;
            ++mvSkipped;
        }
    }
    // World AABB of the draw: a skinned renderer's bounds are already world-space; a rigid one's
    // are local, so its corners go through the world matrix (row-vector, translation in m[12..14]).
    void mvNote(int32_t lc, uint8_t out, int32_t mesh, const ModelRenderer* mr, uint32_t pal,
                const float* world = nullptr) {
        ++mvCalls;
        if (!mvHaveCullEye) {
            if (const float* e = mvCtxEye()) {
                for (int k = 0; k < 3; ++k)
                    mvCullEye[k] = e[k];
                mvHaveCullEye = true;
            }
        }
        if (out != MvRigid && out != MvSkin)
            ++mvSkipped;
        MvRec r{out, mesh, mr, pal, false, {0, 0, 0}, {0, 0, 0}};
        float mn[3], mx[3];
        if (mr && mr->getBounds(mn, mx)) {
            r.hasB = true;
            if (!world) {
                for (int k = 0; k < 3; ++k) {
                    r.bmin[k] = mn[k];
                    r.bmax[k] = mx[k];
                }
            } else {
                for (int c = 0; c < 8; ++c) {
                    const float v[3] = {(c & 1) ? mx[0] : mn[0], (c & 2) ? mx[1] : mn[1], (c & 4) ? mx[2] : mn[2]};
                    for (int k = 0; k < 3; ++k) {
                        const float w = v[0] * world[k] + v[1] * world[4 + k] + v[2] * world[8 + k] + world[12 + k];
                        if (c == 0 || w < r.bmin[k])
                            r.bmin[k] = w;
                        if (c == 0 || w > r.bmax[k])
                            r.bmax[k] = w;
                    }
                }
            }
        }
        mvCur[static_cast<uint32_t>(lc)] = r;
    }
    // 1 when the AABB is inside the frustum of the WORLD->CLIP matrix the render camera uses
    // (ctx+0x5A0 = ctx+0x1a0 x ctx+0x1e0, the pair bgfx view 0 is given), 0 when outside, -1 unknown.
    static int mvOnScreen(const MvRec& r) {
        if (!r.hasB)
            return -1;
        const uint32_t ctx = cameraContextArray();
        if (ctx < 0x10000u)
            return -1;
        const float* M = reinterpret_cast<const float*>(static_cast<uintptr_t>(ctx + 0x5A0));
        int outs[5] = {0, 0, 0, 0, 0};
        for (int c = 0; c < 8; ++c) {
            const float v[3] = {(c & 1) ? r.bmax[0] : r.bmin[0], (c & 2) ? r.bmax[1] : r.bmin[1],
                                (c & 4) ? r.bmax[2] : r.bmin[2]};
            float h[4];
            for (int k = 0; k < 4; ++k)
                h[k] = v[0] * M[k] + v[1] * M[4 + k] + v[2] * M[8 + k] + M[12 + k];
            if (h[0] > h[3])
                ++outs[0];
            if (h[0] < -h[3])
                ++outs[1];
            if (h[1] > h[3])
                ++outs[2];
            if (h[1] < -h[3])
                ++outs[3];
            if (h[3] <= 0.0f)
                ++outs[4];
        }
        for (int i = 0; i < 5; ++i)
            if (outs[i] == 8)
                return 0;
        return 1;
    }
    void mvEndFrame() {
        auto RF = [](uint32_t a) { return *reinterpret_cast<const float*>(static_cast<uintptr_t>(a)); };
        auto drawn = [](uint8_t o) { return o == MvRigid || o == MvSkin; };
        const bool noGameDraw = mvCur.empty();
        if (noGameDraw && !mvPrev.empty())
            ++mvEmptyFrames;
        static const uint32_t s_budget =
            AOM_DBG_PARAM("AOM_DIAG_MESHVIS_LINES")
                ? static_cast<uint32_t>(std::strtoul(AOM_DBG_PARAM("AOM_DIAG_MESHVIS_LINES"), nullptr, 10))
                : 600u;
        auto line = [&]() { return mvLines++ < s_budget; };
        {
            // The OP1 LWS camera slot's resident cut record (the same cell the cut publish reads).
            const int32_t res =
                *reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(cell::manager::cameraLwsSlots));
            if (res != mvLastCutRes) {
                ++mvCut;
                if (line())
                    SDL_Log("[meshvis] f=%u CUT res=0x%08x", frameNo, static_cast<uint32_t>(res));
                mvLastCutRes = res;
            }
        }
        for (const auto& p : mvPrev) {
            if (!drawn(p.second.out))
                continue;
            auto c = mvCur.find(p.first);
            if (c != mvCur.end() && drawn(c->second.out))
                continue;
            mvLostAt[p.first] = frameNo;
            char why[160];
            const uint32_t lc = p.first;
            ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
            if (c != mvCur.end()) {
                ++mvLostHost;
                std::snprintf(why, sizeof why, "host:%s", mvName(c->second.out));
            } else if (noGameDraw) {
                ++mvLostNoDraw;
                std::snprintf(why, sizeof why, "frame:no-modelDisp-at-all");
            } else {
                ++mvLostGame;
                const int vis = lcObj->collisionEnable;
                const uint32_t sub = lcObj->sortObj;
                const float prio = sub ? RF(sub + 0x20) : 0.0f, clip = sub ? RF(sub + 0x30) : 0.0f;
                const uint32_t f260 =
                    lcObj->dispBlock ? reinterpret_cast<const uint32_t*>(&lcObj->dispBlock->dispFlags)[0] : 0u;
                const int on = mvOnScreen(p.second);
                if (on == 1 && clip < 0.0f)
                    ++mvWrongCull;
                std::snprintf(why, sizeof why, "game: vis=%d prio=%.3f clip=%.3f f260=0x%x parent=0x%08x onScreen=%d",
                              vis, (double)prio, (double)clip, f260,
                              static_cast<const uint32_t>(lcObj->hasGeometryPointer), on);
            }
            if (line())
                SDL_Log("[meshvis] f=%u LOST lc=0x%08x mesh=0x%08x was=%s -> %s", frameNo, lc,
                        static_cast<uint32_t>(p.second.mesh), mvName(p.second.out), why);
        }
        if (mvHaveCullEye) {
            if (const float* e = mvCtxEye()) {
                const float dx = e[0] - mvCullEye[0], dy = e[1] - mvCullEye[1], dz = e[2] - mvCullEye[2];
                const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (d > 0.01f) {
                    ++mvCamSplit;
                    if (line())
                        SDL_Log("[meshvis] f=%u CAMSPLIT cull eye=(%.2f,%.2f,%.2f) render eye=(%.2f,%.2f,%.2f) "
                                "dist=%.2f",
                                frameNo, (double)mvCullEye[0], (double)mvCullEye[1], (double)mvCullEye[2], (double)e[0],
                                (double)e[1], (double)e[2], (double)d);
                }
            }
            mvHaveCullEye = false;
        }
        std::unordered_map<const void*, const std::pair<const uint32_t, MvRec>*> skinBy;
        for (const auto& c : mvCur) {
            if (!drawn(c.second.out))
                continue;
            auto pv = mvPrev.find(c.first);
            if (pv == mvPrev.end() || !drawn(pv->second.out)) {
                auto l = mvLostAt.find(c.first);
                if (l != mvLostAt.end()) {
                    ++mvBack;
                    if (line())
                        SDL_Log("[meshvis] f=%u BACK lc=0x%08x mesh=0x%08x after %u frame(s)", frameNo, c.first,
                                static_cast<uint32_t>(c.second.mesh), frameNo - l->second);
                    mvLostAt.erase(l);
                }
            }
            if (c.second.out != MvSkin)
                continue;
            auto s = skinBy.find(c.second.mr);
            if (s == skinBy.end()) {
                skinBy.emplace(c.second.mr, &c);
                continue;
            }
            if (s->second->second.pal == c.second.pal)
                continue;
            ++mvShared;
            if (line())
                SDL_Log("[meshvis] f=%u SHARED-SKIN mesh=0x%08x lc=0x%08x pal=0x%08x and lc=0x%08x "
                        "pal=0x%08x share one renderer (separate skin slots)",
                        frameNo, static_cast<uint32_t>(c.second.mesh), s->second->first, s->second->second.pal, c.first,
                        c.second.pal);
        }
        ++mvFrames;
        if ((mvFrames % 300) == 0)
            SDL_Log("[meshvis] summary frames=%u calls=%u skipped=%u sharedSkin=%u emptyFrames=%u "
                    "lost(game=%u host=%u noDraw=%u) back=%u clipCulledOnScreen=%u cuts=%u camSplit=%u",
                    mvFrames, mvCalls, mvSkipped, mvShared, mvEmptyFrames, mvLostGame, mvLostHost, mvLostNoDraw, mvBack,
                    mvWrongCull, mvCut, mvCamSplit);
        mvPrev.swap(mvCur);
        mvCur.clear();
    }

    // A model surface or screen pass is a record (surfaceDraws / screenDraws[index]); any other
    // backend's draw is a closure (`host`). submitDraw replays one.
    struct LayeredDraw {
        enum Kind : uint8_t { kHost, kSurface, kScreen };
        int32_t layer;
        Kind kind;
        uint32_t index;
        std::function<void()> host;
        uint32_t geodisp;   // the particle geodisp being displayed when it was queued (0: none)
        uint8_t src = 0;    // a host closure's backend (HostSrc), for AOM_DIAG_TICK_REPLAY
        bool kick = false;  // a path-1 kick (GsPath1Backend::chain), which may extend the open path-1 draw
        bool rain = false;  // its geodisp is rain (aom_isRainGeodisp), which the fog order crossfade leaves out
        bool fades() const { return geodisp != 0 && !rain; }
    };
    enum HostSrc : uint8_t { kSrcPath1, kSrcCloth, kSrcShadow, kSrcParticle, kSrcCount };
    std::vector<LayeredDraw> layeredDraws;
    // Per DL layer, the texture object of the frame's last texture request: texTransRequest's
    // (aom_texTransRequestHost) and modelDisp's, which this backend makes. The TEX0 (with its TEX1 and
    // TEST_1) a later draw that requests none samples (cloth_mesh_backend.h).
    std::array<int32_t, 32> layerRequest{};
    void noteTexRequest(int32_t layer, int32_t texObj) {
        if (layer >= 0 && layer < static_cast<int32_t>(layerRequest.size()) && texObj != 0)
            layerRequest[static_cast<size_t>(layer)] = texObj;
    }
    int32_t lastTexRequest(int32_t layer) const {
        return layer >= 0 && layer < static_cast<int32_t>(layerRequest.size())
                   ? layerRequest[static_cast<size_t>(layer)]
                   : 0;
    }
    uint32_t geodisp = 0;  // set around disp_particle_geodisp (link/bridges/draw_dispatch.h)
    bool geodispRain = false;

    // Returns true when the draw also went to the parked half.
    bool queueLayered(int32_t layer, std::function<void()> submit) {
        const bool both = routeQueue();
        if (both) {
            parked.layeredDraws.push_back({layer, LayeredDraw::kHost, 0, submit, geodisp});
            parked.layeredDraws.back().rain = geodispRain;
        }
        layeredDraws.push_back({layer, LayeredDraw::kHost, 0, std::move(submit), geodisp});
        layeredDraws.back().rain = geodispRain;
        return both;
    }

    uint32_t hazeDraws = 0;  // haze_terrain: surfaces drawn a second time this frame
    // haze_terrain's sea crossfade: the world heights of the background layer's flat surfaces (the PS2's far
    // stand-in water planes), this frame's and the last frame's.
    std::vector<float> standinPlaneY, standinPlaneYPrev;
    // A flat surface's world height through `t`, from its first vertex.
    static float planeY(const RenderSurface& rs, const float* t) {
        const MeshVertex& v = rs.srcVerts[0];
        return v.px * t[1] + v.py * t[5] + v.pz * t[9] + t[13];
    }
    bool onStandinPlane(float y) const {
        for (const float h : standinPlaneYPrev)
            if (std::fabs(h - y) < 0.5f)
                return true;
        return false;
    }
    // haze_terrain: the background layer's clip at the haze, getZFogNear() less the scissor margin, as
    // sendCameraFogPacket computes it.
    static float hazeClip() { return getZFogNear() - *reinterpret_cast<const float*>(getZFogScissorMargin()); }
    // haze_terrain: some part of the model (its bounds through `transform`, translation in row 3) lies
    // as far from the eye as the haze's clip.
    static bool reachesHaze(const ModelRenderer& mr, const float* transform) {
        float mn[3], mx[3];
        if (!mr.getBounds(mn, mx))
            return true;
        const float* V = ::manager::iosgluGetCameraContext()->viewMatrix;
        float eye[3];
        for (int i = 0; i < 3; ++i)
            eye[i] = -(V[12] * V[i * 4 + 0] + V[13] * V[i * 4 + 1] + V[14] * V[i * 4 + 2]);
        float far2 = 0.0f;
        for (int k = 0; k < 8; ++k) {
            const float p[3] = {(k & 1) ? mx[0] : mn[0], (k & 2) ? mx[1] : mn[1], (k & 4) ? mx[2] : mn[2]};
            float d2 = 0.0f;
            for (int c = 0; c < 3; ++c) {
                const float w =
                    p[0] * transform[c] + p[1] * transform[4 + c] + p[2] * transform[8 + c] + transform[12 + c];
                d2 += (w - eye[c]) * (w - eye[c]);
            }
            far2 = std::max(far2, d2);
        }
        const float near = hazeClip();
        return far2 >= near * near;
    }
    // terrain_far: the model's bounds (through `transform`) lie both nearer and farther than view depth `clip`.
    static bool straddlesClip(const ModelRenderer& mr, const float* transform, float clip) {
        float mn[3], mx[3];
        if (!mr.getBounds(mn, mx) && !mr.getBindBounds(mn, mx))
            return false;
        const float* V = ::manager::iosgluGetCameraContext()->viewMatrix;
        bool nearer = false, farther = false;
        for (int k = 0; k < 8; ++k) {
            const float p[3] = {(k & 1) ? mx[0] : mn[0], (k & 2) ? mx[1] : mn[1], (k & 4) ? mx[2] : mn[2]};
            float w[3];
            for (int c = 0; c < 3; ++c)
                w[c] = p[0] * transform[c] + p[1] * transform[4 + c] + p[2] * transform[8 + c] + transform[12 + c];
            const float d = w[0] * V[2] + w[1] * V[6] + w[2] * V[10] + V[14];
            nearer = nearer || d < clip;
            farther = farther || d > clip;
        }
        return nearer && farther;
    }

    // terrain_far: matBlock is a slow grid tile's (initSlowObject's group 0x40238A70).
    static bool slowGridTile(int32_t matBlock) {
        int32_t objs[64];
        const int n = std::min(
            ::kernel::isysGroupCollect(static_cast<std::int32_t>(cell::gamecore::slowObjectGroup), objs, 64), 64);
        for (int k = 0; k < n; ++k)
            if (objs[k] != 0 &&
                static_cast<int32_t>(GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objs[k])))
                                         ->dispBlock.addr) == matBlock)
                return true;
        return false;
    }

    // far_tint: the stage cells the PS2 streamed (terrain_far's PS2 reach), centred on the stream eye rather
    // than its rounded corner so the mark's edge does not step a cell when the corner moves; for
    // GsVramBackend::farMark.
    void noteFarMark() {
        auto f32 = [](uint32_t a) { return *reinterpret_cast<const float*>(static_cast<uintptr_t>(a)); };
        const float cell = f32(::cell::gamecore::stageChipSizeX);
        if (!(cell > 0.0f))
            return;
        float p[2];
        int reach = 0;
        ::kernel::platform::coop::farMarkCentre(::kernel::platform::terrainFarStreamPos(),
                                                ::kernel::platform::terrainFarPs2Reach(), p, reach);
        const float r = static_cast<float>(reach);
        const float params[4] = {1.0f, 1.0f / cell, f32(::cell::gamecore::stageOriginWorldX),
                                 f32(::cell::gamecore::stageOriginWorldZ)};
        const float ring[4] = {p[0] - r, p[0] + r, p[1] - r, p[1] + r};
        ::kernel::getGsVramBackend().noteFarMark(params, ring);
    }

    // Retail 0x4021C3C4..0x4021C418 / 0x4021C540..0x4021C56C: the opacity is (1 - +0x244), times
    // (1 - +0x248) when the NMO has a fade table, and above 0.99 the model draws opaque.
    static float modelOpacity(int32_t matBlock, int32_t meshResource) {
        const DispModelClass* const dm = ::kernel::ps2mem::ps2ptr<DispModelClass>(static_cast<std::uint32_t>(matBlock));
        float opacity = 1.0f - dm->transparency;
        if (rd32(meshResource + 0xC) != 0)
            opacity *= 1.0f - dm->fadeTransparency;
        // terrain_fade / scenery_fade: a chip streamed past the PS2's reach, or a stage model streamed in
        // during play, fades in as if the game faded it.
        opacity *= ::kernel::platform::terrainFadeOpacity(static_cast<uint32_t>(matBlock)) *
                   ::kernel::platform::sceneryFadeOpacity(static_cast<uint32_t>(matBlock));
        return opacity;
    }
    static bool modelMc3(int32_t matBlock) {
        return ((::kernel::ps2mem::ps2ptr<DispModelClass>(static_cast<std::uint32_t>(matBlock))->dispFlags >> 2) & 1) !=
               0;
    }
    // The fade of a layer's transparent microcode (lcm+0xDC, see queueModelSurfaces), 1 when it has none.
    static float layerFade(int isTransparent, bool mc3, int32_t layer, float opacity) {
        return (isTransparent && !mc3 && layer != 9 && layer != 14 && layer != 15) ? opacity : 1.0f;
    }
    // smooth_dissolve (PC): a dissolving model's texels fail an AREF test while their faded alpha is
    // below it and, under AFAIL FB_ONLY, draw without Z, so particles drawn after it cover it until the
    // fade passes the reference (OP2 cut 17's mask). Both
    // alpha-test passes take AREF scaled by the fade: the texels the model will Z-write once faded in
    // write Z now. Each texel is still drawn once with the same colour, so only Z changes.
    // Only while the dissolve (+0x244) moves: a model the game holds part-transparent keeps the PS2's Z. A
    // byte table can repeat a value for a few ticks, so a change counts for kDissolveHold frames.
    static constexpr uint32_t kDissolveHold = 30;
    struct DissolveSeen {
        float transparency;
        uint32_t changedAt;
    };
    std::unordered_map<int32_t, DissolveSeen> dissolveSeen;
    bool dissolving(int32_t matBlock, float transparency) {
        if (!::kernel::platform::smoothDissolveOn())
            return false;
        if (dissolveSeen.size() > 4096)
            dissolveSeen.clear();
        auto it = dissolveSeen.find(matBlock);
        if (it == dissolveSeen.end()) {
            dissolveSeen[matBlock] = {transparency, frameNo - kDissolveHold};
            return false;
        }
        if (it->second.transparency != transparency)
            it->second = {transparency, frameNo};
        return frameNo - it->second.changedAt < kDissolveHold;
    }
    static void dissolveRef(uint64_t test, float fade, float atest[4]) {
        const uint32_t atst = static_cast<uint32_t>((test >> 1) & 7u), afail = static_cast<uint32_t>((test >> 12) & 3u);
        if ((test & 1u) == 0 || (atst != 5 && atst != 6) || afail != 1)
            return;
        atest[2] = std::max(1.0f, std::floor(atest[2] * fade));
    }
    // VU1 program 6 entry 0xF0 (the morph, MSCAL entry 30) scales only each batch's first vertex by the fade:
    // its prologue multiplies alpha by 996.w (0x16D0), but its loop by vf31.w (0x18D0), which it does not
    // reload from 996 as entry 0x80 does (0x1150) and which holds the last bone's row-3 w, 1.
    static bool morphEntry(int32_t meshResource, int32_t surf) {
        return (rd32(meshResource + 0x18) & 1) != 0 && getModelDisplayLayerIndex(meshResource, surf) == 30;
    }
    // VU1 program 5 entry 0xE0 (MSCAL entry 28, a flag-bit-27 surface such as Phalanx's sac glow) runs the
    // batch routine 0x1F48, which skins the position but kicks the vertex colour unlit (0x2210 minii.xyzw
    // vf09,vf20,I with I = 255); entry 0x80's routine 0x10E0 lights it with vf13..vf16 and 988..991.
    static bool unlitEntry(int32_t meshResource, int32_t surf, int isTransparent, bool mc3, int32_t layer) {
        return (rd32(meshResource + 0x18) & 1) != 0 && !isTransparent && !mc3 && layer != 9 && layer != 14 &&
               layer != 15 && getModelDisplayLayerIndex(meshResource, surf) == 28;
    }

    // A mod water body's reflection (water_reflection_backend.h). The game's lakes reflect through their own
    // Water_Ref_* surfaces (flag bit 10, layers 12/13: nearby scenery already mirrored about the lake's height).
    // The sky model's own Water_Ref surfaces (clouds and sun) are drawn there everywhere, so the sky's reflection is
    // the game's. Around each of the kReflectBodies bodies nearest the eye that the eye is above, in a frame after
    // one whose display list held no reflection surface of the game's within kReflectReach of that body (the sky's
    // are camera-wide), every static surface of layers 2/3/5/6 within kReflectReach of it and not wholly under its
    // plane is queued again mirrored about that plane into layer 12 (13 when transparent) through layer 12's camera.
    // Each body's mirrored draws go in a view of their own (GsVramBackend::modelViewMirror), grouped at the layer's
    // first mirrored draw, farthest body first: scissored to the body's box at its plane and clipped at the plane,
    // so a surface crossing it reflects only its part above, and each body's reflection lands only where its own
    // surface samples the target. A mirrored draw whose box projects wholly off that scissor is not submitted.
    static constexpr float kReflectReach = 600.0f;
    static constexpr float kReflectSkySpan = 1000.0f;  // a reflection surface wider than this is the sky's
    static constexpr int kReflectBodies = 4;
    struct ReflectBody {
        ::kernel::platform::WaterReflectPlane plane;
        int index = -1;                        // in waterReflectPlanes()
        int gameNear = 0, gameNearPrev = 0;    // the game's layer 12/13 surfaces near the plane, this frame / the last
        int mirrored[3] = {0, 0, 0};           // queued mirrored: from layer 2, 3, 5/6
        int crossing = 0, below = 0, far = 0;  // queued crossing the plane (clipped); left out: under it, too far
        // submitted this frame: draws, dropped as off the view or without the GS Z the clip needs; the scissor
        int drawn = 0, offView = 0, noZ = 0, culled = 0;
        int noView = 0, noSeg = 0;  // of offView: no view left, no seg (not replaying)
        uint16_t scissor[4] = {0, 0, 0, 0};
        float raw[4] = {0, 0, 0, 0};  // the last seg's box extent before the clamp
        int whole = 0, target = -2, viewId = -1;
    };
    struct ReflectFrame {
        uint32_t frame = ~0u;
        std::vector<ReflectBody> bodies;  // farthest from the eye first
        std::vector<int> nearByPlane;     // the last frame's gameNear by plane index
        int gameOther = 0;                // the game's other layer 12/13 surfaces (the sky's, far ones)
        float otherSpan = 0.0f;           // the widest of those, in x or z
        bool legacy = false;              // AOM_WATER_REFL_SHOT's before half (debug): the first form
        int dbgMode = 0;                  // AOM_WATER_REFL_DBG_CYCLE (debug): 1 no mirrored submit, 2 no Z write
    };
    ReflectFrame refl;
    // The surface's world bounds through the record's matrix.
    static void worldBounds(const RenderSurface& rs, const float* t, float lo[3], float hi[3]) {
        for (int c = 0; c < 3; ++c) {
            lo[c] = 1e30f;
            hi[c] = -1e30f;
        }
        for (int k = 0; k < 8; ++k) {
            const float q[3] = {(k & 1) ? rs.srcMax[0] : rs.srcMin[0], (k & 2) ? rs.srcMax[1] : rs.srcMin[1],
                                (k & 4) ? rs.srcMax[2] : rs.srcMin[2]};
            for (int c = 0; c < 3; ++c) {
                const float w = q[0] * t[c] + q[1] * t[4 + c] + q[2] * t[8 + c] + t[12 + c];
                lo[c] = std::min(lo[c], w);
                hi[c] = std::max(hi[c], w);
            }
        }
    }
    static bool nearPlane(const ::kernel::platform::WaterReflectPlane& p, const float lo[3], const float hi[3]) {
        return !(lo[0] > p.x1 + kReflectReach || hi[0] < p.x0 - kReflectReach || lo[2] > p.z1 + kReflectReach ||
                 hi[2] < p.z0 - kReflectReach);
    }
#if AOM_DEBUG_TOOLS
    // AOM_WATER_REFL_SHOT=<prefix> (with a renderer: AOM_HIDDEN_WINDOW, not AOM_HEADLESS, whose Noop renderer leaves
    // GsVramBackend inactive): a before/after pair each time the count of reflecting planes changes to a non-zero
    // one: the first form (the nearest plane only, nothing clipped, no view of its own) for kAbBefore frames, its
    // backbuffer PNG and GS targets at kAbBefore - 40, then this form's at kAbAfter. At most 3 pairs.
    static constexpr uint32_t kAbBefore = 240, kAbAfter = 420;
    struct ReflectAb {
        size_t planes = 0;
        uint32_t since = 0;
        int pairs = 0;
        bool armed = false;
    } reflAb;
    void reflectShot(const char* tag) {
        static const char* prefix = std::getenv("AOM_WATER_REFL_SHOT");
        char path[600];
        std::snprintf(path, sizeof(path), "%s_%d_%s_planes%zu_f%u.png", prefix, reflAb.pairs, tag, reflAb.planes,
                      frameNo);
        bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path);
        std::snprintf(path, sizeof(path), "%s_%d_%s_planes%zu_f%u_gs", prefix, reflAb.pairs, tag, reflAb.planes,
                      frameNo);
        ::kernel::getGsVramBackend().armDump(path);
        SDL_Log("[water-refl] shot pair %d %s: %zu planes, frame %u, %s", reflAb.pairs, tag, reflAb.planes, frameNo,
                path);
    }
    // True while a pair's before half runs.
    bool reflectAb() {
        static const bool on = std::getenv("AOM_WATER_REFL_SHOT") != nullptr;
        if (!on)
            return false;
        const size_t n = ::kernel::platform::waterReflectPlanes().size();
        if (n != reflAb.planes) {
            reflAb.planes = n;
            reflAb.since = frameNo;
            reflAb.armed = n > 0 && reflAb.pairs < 3;
        }
        if (!reflAb.armed)
            return false;
        const uint32_t t = frameNo - reflAb.since;
        if (t == kAbBefore - 40)
            reflectShot("before");
        if (t == kAbAfter) {
            reflectShot("after");
            reflAb.armed = false;
            ++reflAb.pairs;
        }
        return t < kAbBefore;
    }
#endif
    void reflectRoll() {
        if (refl.frame == frameNo)
            return;
#if AOM_DEBUG_TOOLS
        if (refl.frame != ~0u) {
            if (AOM_DBG_ON(DiagSurflook))
                for (size_t k = 0; k < refl.bodies.size(); ++k) {
                    const ReflectBody& b = refl.bodies[k];
                    SDL_Log("[water-refl] frame=%u body %d/%d plane=%d y=%.2f box=%.1f..%.1f,%.1f..%.1f "
                            "game12 near=%d (last %d) other=%d (widest %.0f) mirrored=%d (layer2 %d, layer3 %d, "
                            "layer5/6 %d) crossing=%d below=%d far=%d drawn=%d culled=%d offview=%d noz=%d "
                            "scissor=%u,%u %ux%u raw=%.1f,%.1f..%.1f,%.1f whole=%d target=%d view=%d noview=%d "
                            "noseg=%d%s",
                            refl.frame, static_cast<int>(k), static_cast<int>(refl.bodies.size()), b.index,
                            static_cast<double>(b.plane.y), static_cast<double>(b.plane.x0),
                            static_cast<double>(b.plane.x1), static_cast<double>(b.plane.z0),
                            static_cast<double>(b.plane.z1), b.gameNear, b.gameNearPrev, refl.gameOther,
                            static_cast<double>(refl.otherSpan), b.mirrored[0] + b.mirrored[1] + b.mirrored[2],
                            b.mirrored[0], b.mirrored[1], b.mirrored[2], b.crossing, b.below, b.far, b.drawn, b.culled,
                            b.offView, b.noZ, static_cast<unsigned>(b.scissor[0]), static_cast<unsigned>(b.scissor[1]),
                            static_cast<unsigned>(b.scissor[2]), static_cast<unsigned>(b.scissor[3]),
                            static_cast<double>(b.raw[0]), static_cast<double>(b.raw[1]), static_cast<double>(b.raw[2]),
                            static_cast<double>(b.raw[3]), b.whole, b.target, b.viewId, b.noView, b.noSeg,
                            refl.legacy ? " legacy" : "");
                }
        }
        refl.legacy = reflectAb();
        // AOM_WATER_REFL_DBG_CYCLE=<frames>: the modes 0..3 in turn, each for that many frames (0 as made, 1 the
        // mirrored draws not submitted, 2 submitted without the Z write, 3 as made with soft_particles off).
        static const int s_cycle =
            std::getenv("AOM_WATER_REFL_DBG_CYCLE") ? std::atoi(std::getenv("AOM_WATER_REFL_DBG_CYCLE")) : 0;
        if (s_cycle > 0) {
            const int m = static_cast<int>((frameNo / static_cast<uint32_t>(s_cycle)) % 4u);
            static bool s_soft = ::kernel::getGsVramBackend().softParticles;
            if (m != refl.dbgMode)
                SDL_Log("[water-refl] debug mode %d from frame %u", m, frameNo);
            if (refl.dbgMode != 3)
                s_soft = ::kernel::getGsVramBackend().softParticles;
            refl.dbgMode = m;
            ::kernel::getGsVramBackend().softParticles = m == 3 ? false : s_soft;
        }
#endif
        const bool consecutive = refl.frame + 1u == frameNo;
        refl.nearByPlane.assign(::kernel::platform::waterReflectPlanes().size(), 0);
        if (consecutive)
            for (const ReflectBody& b : refl.bodies)
                if (b.index >= 0 && static_cast<size_t>(b.index) < refl.nearByPlane.size())
                    refl.nearByPlane[static_cast<size_t>(b.index)] = b.gameNear;
        refl.frame = frameNo;
        refl.gameOther = 0;
        refl.otherSpan = 0.0f;
        refl.bodies.clear();
        const std::vector<::kernel::platform::WaterReflectPlane>& planes = ::kernel::platform::waterReflectPlanes();
        if (planes.empty())
            return;
        const float* V = ::manager::iosgluGetCameraContext()->viewMatrix;
        float eye[3];
        for (int i = 0; i < 3; ++i)
            eye[i] = -(V[12] * V[i * 4 + 0] + V[13] * V[i * 4 + 1] + V[14] * V[i * 4 + 2]);
        // the planes nearest the eye in x and z, of those the eye is above
        std::vector<std::pair<float, int>> byDist;
        for (size_t i = 0; i < planes.size(); ++i) {
            const ::kernel::platform::WaterReflectPlane& p = planes[i];
            if (!(eye[1] > p.y))
                continue;
            const float dx = std::max({p.x0 - eye[0], 0.0f, eye[0] - p.x1});
            const float dz = std::max({p.z0 - eye[2], 0.0f, eye[2] - p.z1});
            byDist.emplace_back(dx * dx + dz * dz, static_cast<int>(i));
        }
        std::sort(byDist.begin(), byDist.end());
        const size_t n = std::min(byDist.size(), static_cast<size_t>(refl.legacy ? 1 : kReflectBodies));
        for (size_t k = n; k-- > 0;) {
            ReflectBody b;
            b.index = byDist[k].second;
            b.plane = planes[static_cast<size_t>(b.index)];
            b.gameNearPrev = refl.nearByPlane[static_cast<size_t>(b.index)];
            refl.bodies.push_back(b);
        }
    }
    void reflectSurface(ModelRenderer& mr, size_t i, uint32_t record, int32_t layer, bool rigid) {
        if (refl.bodies.empty())
            return;
        AOM_HOST_PROF(ReflectQ);
        const RenderSurface& rs = mr.surface(i);
        if (rs.srcVerts.empty())
            return;
        const float* t = surfaceRecords[record].mtx.data();
        float lo[3], hi[3];
        if (layer == 12 || layer == 13) {
            worldBounds(rs, t, lo, hi);
            const bool sky = hi[0] - lo[0] > kReflectSkySpan || hi[2] - lo[2] > kReflectSkySpan;
            bool isNear = false;
            for (ReflectBody& b : refl.bodies)
                if (!sky && nearPlane(b.plane, lo, hi)) {
                    ++b.gameNear;
                    isNear = true;
                }
            if (!isNear) {
                ++refl.gameOther;
                refl.otherSpan = std::max({refl.otherSpan, hi[0] - lo[0], hi[2] - lo[2]});
            }
            return;
        }
        if (!rigid)
            return;
        const int src = layer == 2 ? 0 : layer == 3 ? 1 : (layer == 5 || layer == 6) ? 2 : -1;
        if (src < 0)
            return;
        worldBounds(rs, t, lo, hi);
        for (size_t k = 0; k < refl.bodies.size(); ++k) {
            ReflectBody& b = refl.bodies[k];
            const ::kernel::platform::WaterReflectPlane& p = b.plane;
            if (b.gameNearPrev > 0)
                continue;
            if (!nearPlane(p, lo, hi)) {
                ++b.far;
                continue;
            }
            const bool crosses = lo[1] < p.y - 0.05f;
            if (hi[1] < p.y - 0.05f || (crosses && refl.legacy)) {
                ++b.below;
                continue;
            }
            SurfaceRecord m = surfaceRecords[record];
            // y' = 2 h - y: the y column of the world matrix negated, its translation reflected
            m.mtx[1] = -m.mtx[1];
            m.mtx[5] = -m.mtx[5];
            m.mtx[9] = -m.mtx[9];
            m.mtx[13] = 2.0f * p.y - m.mtx[13];
            m.state &= ~BGFX_STATE_CULL_MASK;
            m.layoutObj = 0;  // drawn at this matrix, never paired with the object's interpolated one
            m.eye = false;
            m.dissolveFade = 0.0f;
            const int32_t into = (layer == 3 || layer == 6) ? 13 : 12;
            const uint32_t mirrored = static_cast<uint32_t>(surfaceRecords.size());
            surfaceRecords.push_back(m);
            queueSurface(into, mirrored, camPacketAt(into));
            SurfaceDraw& d = surfaceDraws.back();
            d.reflRank = static_cast<int8_t>(k);
            d.reflCrosses = crosses;
            d.mirror = {p.y, p.x0, p.z0, p.x1, p.z1, refl.legacy ? 0.0f : 1.0f};
            ++b.mirrored[src];
            if (crosses)
                ++b.crossing;
        }
    }
    void queueModelSurfaces(ModelRenderer& mr, int32_t meshResource, int32_t matBlock, const float* transform,
                            uint64_t state, int32_t layoutObj = 0, const VuLight* light = nullptr, int skinSlot = -1,
                            bool rigid = false) {
        // terrain_detail's band: a chip whose other copy shows every pixel of the cell draws nothing.
        namespace kp = ::kernel::platform;
        kp::TerrainBandDraw band;
        if (rigid && !kp::terrainBand().pairs.empty()) {
            band = kp::terrainBandDraw(static_cast<uint32_t>(matBlock));
            if (band.kind == kp::TerrainBandDraw::kSkip)
                return;
        }
        routeQueue();
        reflectRoll();
        if (::kernel::platform::sceneryFadeOn()) {  // scenery_fade: drawn where its double just was: no fade
            const uint32_t name = static_cast<uint32_t>(rd32(meshResource + 0x70));
            const uint32_t pos =  // a skinned model's transform is the identity: its object's position instead
                !rigid && layoutObj
                    ? ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<uint32_t>(layoutObj))->posPtr.addr
                    : 0u;
            ::kernel::platform::sceneryFadeNoteDraw(
                static_cast<uint32_t>(matBlock),
                name >= 0x10000u && ::kernel::ps2mem::isMapped(name, 4) ? ::kernel::ps2mem::ps2ptr<const char>(name)
                                                                        : nullptr,
                pos >= 0x10000u && ::kernel::ps2mem::isMapped(pos, 12) ? ::kernel::ps2mem::ps2ptr<const float>(pos)
                                                                       : transform + 12,
                mvCtxEye());
        }
        const float opacity = modelOpacity(matBlock, meshResource);
        const bool isTransparent = !(0.99f < opacity);  // 0x3F7D70A3
        const int32_t surfBase = rd32(meshResource + 0x50);
        const uint32_t surfCount = static_cast<uint32_t>(rd32(meshResource + 0x54));
        std::array<float, 16> mtx;
        std::memcpy(mtx.data(), transform, sizeof(float) * 16);
        const bool lit = light != nullptr && bgfx::isValid(litProgram);
        const VuLight vu = lit ? *light : VuLight{};
        const bool mc3 = modelMc3(matBlock);
        const DispModelClass* const dm = ::kernel::ps2mem::ps2ptr<DispModelClass>(static_cast<std::uint32_t>(matBlock));
        std::array<float, 32> pkt{};
        const uint32_t lcm = dm->currentPacket.addr;
        const bool hasPkt = lcm >= 0x10000u;
        if (hasPkt) {
            std::memcpy(pkt.data(), dm->currentPacket->lightVector, sizeof(DispModelPacket::lightVector));
            std::memcpy(pkt.data() + 16, dm->currentPacket->lightColor, sizeof(DispModelPacket::lightColor));
        }
        // 4006b364..4006b39c: the level is matBlock+0x254 bits 8..10 (signed); a skinned model at or
        // past its LOD count draws its last level. 4006b910: an entry of another level is skipped.
        int32_t lodLevel = static_cast<int32_t>((dm->clipFlags & 0xffffu) << 21) >> 29;
        {
            const uint32_t lodCount = static_cast<uint32_t>(rd32(meshResource + 0x1c));
            if (static_cast<uint32_t>(lodLevel) >= lodCount && (rd32(meshResource + 0x18) & 1) != 0)
                lodLevel = static_cast<int32_t>(lodCount) - 1;
        }
#if AOM_DEBUG_TOOLS
        if (AOM_DBG_ON(DiagTerrclip)) {
            size_t match = 0, other = 0;
            for (size_t i = 0; i < mr.surfaceCount(); ++i)
                (mr.surfaceLodLevel(i) == lodLevel ? match : other)++;
            static std::unordered_map<int32_t, int32_t> s_seen;
            if (other != 0) {
                auto it = s_seen.find(meshResource);
                if (it == s_seen.end() || it->second != lodLevel) {
                    s_seen[meshResource] = lodLevel;
                    SDL_Log("[terrclip-draw] mesh=0x%08x lc=0x%08x level=%d surfaces drawn=%zu skipped=%zu n=%d",
                            static_cast<uint32_t>(meshResource), static_cast<uint32_t>(layoutObj), lodLevel, match,
                            other, rd32(meshResource + 0x1c));
                }
            }
        }
#endif
        const bool hazeModel = rigid && ::kernel::platform::hazeTerrainActive() && reachesHaze(mr, mtx.data());
        const bool farMark = rigid && ::kernel::platform::farTintActive();
        // terrain_far: a slow grid tile the moved clip cuts would show its inside wherever no streamed model
        // stands in front of it (its far walls, white in the glare); it draws whole, from the PS2's clip.
        const CamPacket bgCam = camPacketAt(1);
        const bool slowWhole = bgCam.valid && ::kernel::platform::terrainFarBackgroundNearPs2() > 0.0f &&
                               bgCam.nearDepth > ::kernel::platform::terrainFarBackgroundNearPs2() &&
                               slowGridTile(matBlock) && straddlesClip(mr, mtx.data(), bgCam.nearDepth);
        // lod_crossfade: a chip that arrived dithers in; a model whose tier changed draws the tier it left too, on the
        // dither's other side. No lookup while nothing fades.
        float xfT = 0.0f;
        int32_t xfFrom = -1;
        if (::kernel::platform::lodXfade().active != 0 && rigid && !isTransparent)
            lodXfadeOf(matBlock, lodLevel, xfT, xfFrom);
        // A fade by time wins over the band.
        const bool banded = band.kind != kp::TerrainBandDraw::kWhole && xfT <= 0.0f && !isTransparent && xfadeReady();
        const size_t xfPasses = xfFrom >= 0 ? 2 : 1;
        const std::vector<FurDraw>* const order = !rigid && kp::furLayers() > 0 ? &furOrderOf(mr) : nullptr;
        const size_t draws = order != nullptr ? order->size() : mr.surfaceCount();
        const bool hiltOnly =
            hiltOnlyName != 0 && layoutObj != 0 &&
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<uint32_t>(layoutObj))->name.addr ==
                hiltOnlyName;
        for (size_t k = 0; k < draws * xfPasses; ++k) {
            const size_t i = order != nullptr ? (*order)[k % draws].surface : k % draws;
            const bool xfOld = k >= draws;
            if (mr.surfaceLodLevel(i) != (xfOld ? xfFrom : lodLevel))
                continue;
            if (hiltOnly && bladeSurface(mr.surface(i)))
                continue;
            const uint32_t rec = mr.surfaceRecordIndex(i);
            const int32_t surf = surfBase + static_cast<int32_t>(rec) * 0x120;
            // 4006b930: a bit-29 surface is never drawn.
            if (rec < surfCount &&
                ((*reinterpret_cast<const uint64_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(surf)) + 0x18u) >>
                  29) &
                 1) != 0)
                continue;
            // A surface with no record in the NMO keeps the layer it would have been chained into.
            const int32_t layer =
                (rec < surfCount) ? modelGetDlLayer(meshResource, surf, isTransparent) : ::kernel::iosDlGetLayer();
            // 4006b990..4006b9fc: a bit-17 surface draws only while the boss-death effect runs, with
            // setBossEffectTexture's mask as the TEX0 of both contexts in place of its own textures
            // (the texture requests at 4006ba30 are skipped). A bit-24 surface (the shadow creatures,
            // layer 8) arms the shadow effect and draws only once bossDeathEffectEnd has turned that
            // into flag bit 1. 4006ba04: any other bit-26 surface is skipped under water.
            bool drawLayer = true;
            bool bossTex = false;
            if (rec < surfCount) {
                const uint64_t f =
                    *reinterpret_cast<const uint64_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(surf)) + 0x18u);
                if (((f >> 17) & 1) != 0) {
                    drawLayer = (getNowBossEffect() & 1) != 0;
                    if (drawLayer) {
                        ::kernel::iosDlPushLayer(layer);
                        setBossEffectTexture();
                        ::kernel::iosDlPopLayer();
                        bossTex = true;
                    }
                } else {
                    if (((f >> 24) & 1) != 0) {
                        setShadowEffect();
                        drawLayer = (getNowBossEffect() & 2) != 0;
                    }
                    if (drawLayer && ((f >> 26) & 1) != 0 && *getFogUnderWater() != 0)
                        drawLayer = false;
                }
            }
            // Transparent and no microcode 4: lcm+0xDC = the opacity and the layer draws with
            // microcode 3 (6 when skinned), whose loops scale alpha by it; layer 9 takes microcode 2
            // and layers 14/15 microcode 1, which do not (retail 0x4021C350).
            VuLight sv = vu;
            sv.v[33] = (!rigid && rec < surfCount && morphEntry(meshResource, surf))
                           ? 1.0f  // applyWorldPalette faded the batches' first vertices
                           : layerFade(isTransparent, mc3, layer, opacity);
            if (rec < surfCount && unlitEntry(meshResource, surf, isTransparent, mc3, layer))
                sv.v[32] = 0.0f;
            CamPacket cam = camPacketAt(layer);
            if (layer == 1 && cam.valid && ::kernel::platform::terrainFarBackgroundNearPs2() > 0.0f &&
                cam.nearDepth > ::kernel::platform::terrainFarBackgroundNearPs2() &&
                (slowWhole || !slowGridTile(matBlock)))
                cam.nearDepth = ::kernel::platform::terrainFarBackgroundNearPs2();
            const ntolive::Tex tex1 = rec < surfCount ? ntolive::surfaceTexture(static_cast<uint32_t>(meshResource),
                                                                                static_cast<uint32_t>(surf), 0x2Cu)
                                                      : ntolive::Tex{};
            const bool eye = rec < surfCount && eyeglow::isEye(tex1.nto);
            if (eye) {
                mr.surfaceMut(i).eyeGlow = true;
                if (eyeglow::unlit())
                    sv.v[32] = 0.0f;
            }
            // Play as Mono: the dress of the cloak this draw's player wears.
            bgfx::TextureHandle dress = BGFX_INVALID_HANDLE;
            if (rec < surfCount && aom_cloakDressAny()) {
                const cloakdress::Nto n =
                    cloakdress::pick(static_cast<uint32_t>(layoutObj), ntoName(tex1.nto), ntolive::clut(tex1.nto, 64));
                if (n.data)
                    dress = ModelRenderer::dressTexture(n.data, n.size);
            }
            const EnvPass env = (rec < surfCount && mr.hasEnvPass(i))
                                    ? envPassOf(meshResource, surf, rec, xfOld ? xfFrom : lodLevel, mc3, layer,
                                                isTransparent, opacity, hasPkt, lcm, cam)
                                    : EnvPass{};
            const ntolive::Tex tex2 =
                (rec < surfCount && (mr.hasPass2(i) || env.mode != EnvPass::kNone))
                    ? ntolive::surfaceTexture(static_cast<uint32_t>(meshResource), static_cast<uint32_t>(surf), 0x3Cu)
                    : ntolive::Tex{};
            // The running now-loading effect's id (inInNowLoadingEffect).
            const std::string tunnelTex =
                drawLayer && layer == 18 && nowLoadingId() != 0 ? ntoName(tex1.nto) : std::string();
            const bool tunnelFill = tunnelTex == "loading_white";
            const bool tunnelCard = tunnelFill || tunnelTex == "load_boss_worm" || tunnelTex == "rainbow_flare_small";
            // Reminiscence Mode's film overlay (reminiscence_smooth).
            const bool film = drawLayer && layer == 22 && gstatKaisouMode() != 0;
            // The film overlays (FILM_NOISE: Reminiscence, the ending's colossus scenes) on layer 22.
            const bool filmLayer = drawLayer && layer == 22;
            // modelSetSurface's texture request for the entry: bit 5 or kind 2 context 1's
            // texture of a pair, kind 1 the one.
            if (drawLayer && !bossTex && rec < surfCount) {
                const uint32_t s = static_cast<uint32_t>(surf);
                const uint64_t f = *reinterpret_cast<const uint64_t*>(static_cast<uintptr_t>(s) + 0x18u);
                const uint32_t kind = ntolive::rd32(s + 0x1Cu), idx = ntolive::rd32(s + 0x2Cu);
                const uint32_t nmo = static_cast<uint32_t>(meshResource);
                if ((((f >> 5) & 1) != 0 || kind == 1 || kind == 2) && idx < ntolive::rd32(nmo + 0x44u))
                    noteTexRequest(layer,
                                   static_cast<int32_t>(ntolive::rd32(ntolive::rd32(nmo + 0x40u) + idx * 32u + 0x10u)));
            }
#if AOM_DEBUG_TOOLS
            if (AOM_DBG_ON(DiagSurflook) && drawLayer && rec < surfCount) {
                // once per mesh, record, layer and bound texture: a texture that resolves later logs again
                static std::set<std::tuple<int32_t, uint32_t, int32_t, uint32_t>> s_seen;
                if (s_seen.size() < 32768 && s_seen.insert({meshResource, rec, layer, tex1.nto}).second) {
                    const RenderSurface& rs = mr.surface(i);
                    // A texture's animation as its NTO2 header carries it: the ST row's scroll steps (+0x28/+0x2C)
                    // and the CLUT rotation's window, hold and step (+0x60..+0x6C); "-" with no texture bound.
                    auto anim = [](uint32_t nto) {
                        if (nto < 0x100000u || !::kernel::ps2mem::isMapped(nto + 0x20u, 0x50))
                            return std::string("-");
                        char b[96];
                        std::snprintf(b, sizeof b, "%d,%d/%d..%d,%d,%d",
                                      static_cast<int32_t>(ntolive::rd32(nto + 0x28)),
                                      static_cast<int32_t>(ntolive::rd32(nto + 0x2C)),
                                      static_cast<int32_t>(ntolive::rd32(nto + 0x60)),
                                      static_cast<int32_t>(ntolive::rd32(nto + 0x64)),
                                      static_cast<int32_t>(ntolive::rd32(nto + 0x68)),
                                      static_cast<int32_t>(ntolive::rd32(nto + 0x6C)));
                        return std::string(b);
                    };
                    // FNV-1a of the texture's index image (+0x14..+0x18) and of the palette stored after it
                    // (64 or 1024 bytes): the same image and palette hash the same wherever they were loaded.
                    auto bytesHash = [](uint32_t nto) {
                        if (nto < 0x100000u || !::kernel::ps2mem::isMapped(nto, 0x20))
                            return std::string("-");
                        const uint32_t fmt = ntolive::rd32(nto + 0x1Cu) & ::manager::kNtoFormatPsmMask;
                        const uint32_t pal = (fmt == 0x13 || fmt == 0x1b)                  ? 0x400u
                                             : (fmt == 0x14 || fmt == 0x24 || fmt == 0x2c) ? 0x40u
                                                                                           : 0u;
                        const uint32_t a = ntolive::rd32(nto + 0x14u), e = ntolive::rd32(nto + 0x18u);
                        if (e < a || e - a > 0x400000u || !::kernel::ps2mem::isMapped(nto + a, e - a + pal))
                            return std::string("?");
                        auto fnv = [](const uint8_t* p, uint32_t n) {
                            uint32_t h = 2166136261u;
                            for (uint32_t k = 0; k < n; ++k)
                                h = (h ^ p[k]) * 16777619u;
                            return h;
                        };
                        char b[40];
                        std::snprintf(b, sizeof b, "%08x/%08x", fnv(::kernel::ps2mem::ps2ptr<uint8_t>(nto + a), e - a),
                                      fnv(::kernel::ps2mem::ps2ptr<uint8_t>(nto + e), pal));
                        return std::string(b);
                    };
                    const uint32_t f32 = static_cast<uint32_t>(rd32(surf + 0x18));
                    SDL_Log(
                        "[surflook] mesh=0x%08x rec=%u flags=0x%08x kind=%d layer=%d entry=%d tex=%s verts=%zu "
                        "ALPHA_1=0x%llx TEST=0x%llx vertexAlpha=%u unlit=%d tex2=%s pass2=%d ALPHA_2=0x%llx flat=%d rigid=%d "
                        "screen=%s CLAMP_2=0x%llx stRow=%d anim1=%s anim2=%s bytes1=%s bytes2=%s",
                        static_cast<uint32_t>(meshResource), rec, f32, rd32(surf + 0x1C), layer,
                        getModelDisplayLayerIndex(meshResource, surf), ntoName(tex1.nto).c_str(), rs.srcVerts.size(),
                        static_cast<unsigned long long>(rs.gsAlpha), static_cast<unsigned long long>(rs.gsTest),
                        rs.srcVerts.empty() ? 0u : static_cast<unsigned>(rs.srcVerts[0].color[3]),
                        sv.v[32] == 0.0f ? 1 : 0, tex2.nto != 0 ? ntoName(tex2.nto).c_str() : "-",
                        mr.hasPass2(i) ? 1 : 0, static_cast<unsigned long long>(rs.gsAlpha2), rs.flat ? 1 : 0,
                        rigid ? 1 : 0, ((f32 >> 25) & 1) == 0 && (f32 & 0x2200) == 0x2200 ? "9,15" : "-",
                        static_cast<unsigned long long>(rs.gsClamp2), rs.stOffset ? 1 : 0, anim(tex1.nto).c_str(),
                        anim(tex2.nto).c_str(), bytesHash(tex1.nto).c_str(), bytesHash(tex2.nto).c_str());
                }
            }
            if (AOM_DBG_ON(DiagSurflook) && drawLayer && layer == 17 && rec < surfCount) {
                // A water texture whose CLUT rotates (index step +0x6C): its rotation's form and where the
                // rotation stands (TexClutRecord scrollIndex / scrollPhase), every 60 frames per texture.
                static std::unordered_map<uint32_t, uint32_t> s_animAt;
                for (const uint32_t nto : {tex1.nto, tex2.nto}) {
                    if (nto < 0x100000u || !::kernel::ps2mem::isMapped(nto, 0x70) ||
                        static_cast<int32_t>(ntolive::rd32(nto + 0x6C)) == 0)
                        continue;
                    auto it = s_animAt.find(nto);
                    if (it != s_animAt.end() && frameNo - it->second < 60u)
                        continue;
                    s_animAt[nto] = frameNo;
                    const uint32_t cr = ntolive::rd32(nto + 0xC);
                    const bool live = cr >= 0x100000u && ::kernel::ps2mem::isMapped(cr, 0xC);
                    SDL_Log("[surfanim] frame=%u tex=%s psm=0x%x window=%d..%d hold=%d step=%d index=%u phase=%u",
                            frameNo, ntoName(nto).c_str(), ntolive::rd32(nto + 0x1C) & ::manager::kNtoFormatPsmMask,
                            static_cast<int32_t>(ntolive::rd32(nto + 0x60)),
                            static_cast<int32_t>(ntolive::rd32(nto + 0x64)),
                            static_cast<int32_t>(ntolive::rd32(nto + 0x68)),
                            static_cast<int32_t>(ntolive::rd32(nto + 0x6C)),
                            live ? (ntolive::rd32(cr + 8) & 0xFFFFu) : 0u, live ? (ntolive::rd32(cr + 8) >> 16) : 0u);
                }
            }
#endif
            if (drawLayer) {
                const uint32_t record = static_cast<uint32_t>(surfaceRecords.size());
                surfaceRecords.push_back({meshResource, i, mtx, state, layoutObj, lit, sv, hasPkt, pkt, tex1, tex2,
                                          skinSlot, env, bossTex, tunnelFill, film, farMark, dress});
                surfaceRecords.back().skinned = !rigid;
                surfaceRecords.back().filmLayer = filmLayer;
                surfaceRecords.back().eye = eye;
                surfaceRecords.back().cutBlade = hiltOnly && mr.surface(i).srcMin[2] < -0.25f;
                surfaceRecords.back().matBlock = matBlock;
                surfaceRecords.back().xfadeT = xfT;
                surfaceRecords.back().xfadeOut = xfOld;
                if (order != nullptr)
                    surfaceRecords.back().strands = (*order)[k % draws].strands;
                if (banded)
                    surfaceRecords.back().band = band;
                if (lit && sv.v[33] < 1.0f && dm->transparency > 0.0f && dissolving(matBlock, dm->transparency))
                    surfaceRecords.back().dissolveFade = sv.v[33];
                if (sv.v[33] < 1.0f) {
                    const float sf = ::kernel::platform::sceneryFadeOpacity(static_cast<uint32_t>(matBlock));
                    surfaceRecords.back().sceneryFade = sf < 1.0f ? sf : 0.0f;
                }
                // In the background layer every band pixel lies past the zone: the outgoing copy draws it all.
                if (banded && layer != 1)
                    queueBand(mr, i, layer, record, cam);
                else
                    queueSurface(layer, record, cam);
                // In front of any GS Z, so a water plane just under the eye cannot out-depth the tunnel's cards.
                if (tunnelCard)
                    surfaceDraws.back().zBias = kTunnelCardZBias;
                reflectSurface(mr, i, record, layer, rigid);
                if (layer == 1 && rigid && mr.surface(i).flat && ::kernel::platform::hazeTerrainActive()) {
                    const float y = planeY(mr.surface(i), mtx.data());
                    if (std::none_of(standinPlaneY.begin(), standinPlaneY.end(),
                                     [y](float h) { return std::fabs(h - y) < 0.01f; }))
                        standinPlaneY.push_back(y);
                }
                // haze_terrain: every opaque or blended world surface again in the background layer, clipped
                // at the haze, so bgEnd's copy holds what the frame holds past it.
                CamPacket bg = camPacketAt(1);
                if (hazeModel && (layer == 2 || layer == 3 || layer == 5 || layer == 6) && bg.valid) {
                    bg.nearDepth = hazeClip();
                    queueSurface(1, record, bg);
                    // Nearer by 4 GS Z units: the copy lies in the plane of the PS2's far stand-ins (the sea)
                    // and would win or lose that tie chip by chip as the camera moves.
                    surfaceDraws.back().zBias = 4;
                    // The sea: a flat surface in the plane of a flat background-layer stand-in. It fades into
                    // that stand-in over the stream's outer ring instead of ending on it.
                    surfaceDraws.back().fade = mr.surface(i).flat && ::kernel::platform::terrainFarRingLive() &&
                                               onStandinPlane(planeY(mr.surface(i), mtx.data()));
                    ++hazeDraws;
                }
            }
            if (rec >= surfCount || xfOld)
                continue;
            const uint64_t flags =
                *reinterpret_cast<const uint64_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(surf)) + 0x18u);
            if (((flags >> 25) & 1) == 0 && (flags & 0x2200) == 0x2200) {
                const float aScale = static_cast<float>(*reinterpret_cast<const int32_t*>(
                                         static_cast<uintptr_t>(static_cast<uint32_t>(surf)) + 0x10Cu)) /
                                     128.0f;
                // Layer 9 runs microcode 2 over it, layer 15 microcode 1 (retail 0x4021C350).
                for (const int dl : {9, 15}) {
                    layeredDraws.push_back(
                        {dl, LayeredDraw::kScreen, static_cast<uint32_t>(screenDraws.size()), nullptr, geodisp});
                    screenDraws.push_back({meshResource, i, mtx, aScale, skinSlot, dl, layoutObj});
                    screenDraws.back().skinned = !rigid;
                    screenDraws.back().cam = camPacketAt(dl);
                }
            }
        }
    }

    // A skinned mesh's pass 2 keeps the first pass's lit colour (microcode 4/5 routine 0x0EB8), so
    // it draws with the first pass's program and light.
    void submitPass2(ModelRenderer& mr, size_t i, const float* mtx, uint64_t pass1State, bgfx::ViewId view,
                     int skinSlot = 0, const VuLight* light = nullptr,
                     bgfx::TextureHandle texOverride = BGFX_INVALID_HANDLE, uint32_t overrideFlags = 0) {
        const RenderSurface& rs = mr.surface(i);
        uint64_t st = 0;
        uint32_t blendRgba = 0;
        float lod[4];
        if (!pass2State(mr, i, pass1State, st, blendRgba, lod))
            return;
        bool lit = skinSlot >= 0 && mr.skinned() && light != nullptr;
        if (lit)
            bgfx::setUniform(u_vuLight, light->v, 9);
        // Microcode 2's entry 0x90 runs pass 2 (0x0D08) over pass 1's output (0x0DF8), rewriting
        // only STQ, so the context-2 strip keeps pass 1's faded alpha: base RGB, unlit.
        if (!lit && light != nullptr && light->v[33] != 1.0f && bgfx::isValid(litProgram)) {
            VuLight faded = *light;
            faded.v[32] = 0.0f;
            bgfx::setUniform(u_vuLight, faded.v, 9);
            lit = true;
        }
        const bgfx::ProgramHandle full = modelFullProgram(lit);
        mr.submitPass2(
            i, modelProgramFor(full, lit, lod, nullptr, drawInFront(mr, i, 2, skinSlot, mtx, view)), mtx, s_texColor,
            bgfx::isValid(texOverride)
                ? overrideFlags
                : ::kernel::GsVramBackend::samplerFlagsLod(rs.gsTex1_2 | (mr.magLinear ? 0x20u : 0u), rs.gsClamp2),
            st, blendRgba, view, skinSlot, texOverride, full);
    }

    // The GS state of a context-2 pass: ALPHA_2, TEST_2, TEX1_2's LOD (`lod`, its u_gsLod) and the context-2 PRIM's
    // FGE.
    bool pass2State(ModelRenderer& mr, size_t i, uint64_t pass1State, uint64_t& st, uint32_t& blendRgba, float lod[4]) {
        lod[0] = 0.0f;
        lod[1] = 0.0f;
        lod[2] = 1.0f;
        lod[3] = 0.0f;
        const RenderSurface& rs = mr.surface(i);
        st = (pass1State & (BGFX_STATE_CULL_MASK | BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A)) |
             BGFX_STATE_DEPTH_TEST_LEQUAL;
        blendRgba = 0;
        if (!::kernel::GsPath1Backend::blendState(rs.gsAlpha2, st, blendRgba))
            return false;
        // A failing texel still writes colour under AFAIL FB_ONLY / RGB_ONLY, and pass 2 writes no
        // Z (it would write the first pass's), so only KEEP discards and ZB_ONLY draws nothing.
        const uint64_t t = rs.gsTest2;
        const uint32_t atst = static_cast<uint32_t>((t >> ::kernel::gsp1::TEST_ATST_SHIFT) &
                                                    ::kernel::gsp1::TEST_ATST_MASK),
                       aref = static_cast<uint32_t>((t >> ::kernel::gsp1::TEST_AREF_SHIFT) &
                                                    ::kernel::gsp1::TEST_AREF_MASK);
        const uint32_t afail = static_cast<uint32_t>((t >> 12) & 3);
        if ((t & 1) && atst != 1) {
            if (afail == 2)
                return false;
            if (afail == 0) {
                if (atst != 5 && atst != 6)
                    return false;  // no host form for the other tests
                st |= BGFX_STATE_ALPHA_REF(static_cast<uint64_t>(aref >= 0x80 ? 0xFF : (aref ? aref * 2 : 1)));
            }
        }
        if (setDrawLod) {
            mr.surfaceLod2(i, lod);
            setDrawLod(lod);
        }
        applyModelFog(mr.surfaceFogEnable2(i));
        bgfx::setUniform(u_gsZ, gsZ, 2);
        xfadeUniform();
        return true;
    }

    // UNRECOVERABLE: microcode 0's 0x26 after its clipper ran (vf24 = a lit colour it loaded,
    // 0x1BD8); microcode 4's 0x22 RGB (vf20.xyz, never set: microcode 5's twin sets 1010) and
    // the first vertex of a skinned 0x26 batch (vf18, never preloaded). The host has no VU
    // batches; the choice is the unclipped vf24, 1010 and the vertex's own position.
    struct EnvPass {
        enum Mode : uint8_t { kNone, kModelNormal, kNormalZ, kViewDot, kNormalXY } mode = kNone;
        float R[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        float specY = 0.0f, specZ = 0.0f;
        float alphaMul = 1.0f;
        float viewZ = 0.0f;  // vf24.z of the 0x26 routine
        bool skinned = false;
        uint32_t rgb = 0;
    };

    // What a queued model surface draw replays with: queueModelSurfaces' values at queue time.
    struct SurfaceRecord {
        int32_t meshResource;
        size_t i;
        std::array<float, 16> mtx;
        uint64_t state;
        int32_t layoutObj;
        bool lit;
        VuLight vu;
        bool hasPkt;
        std::array<float, 32> pkt;
        ntolive::Tex tex1, tex2;
        int skinSlot;
        EnvPass env;
        bool bossTex, tunnelFill, film, farMark;
        bgfx::TextureHandle dress;
        int32_t rigidPair = -1;  // RigidInterp's pair, -1: drawn at the tick's matrix
        bool skinned = false;
        int32_t skinPair = -1;      // SkinInterp's pair, -1: drawn with the tick's vertices
        bool eye = false;           // eye glow: a boss_eye surface
        bool cutBlade = false;      // sheathed_sword: cutBladeOff, and no second pass (it would draw the whole blade)
        bool filmLayer = false;     // a film overlay on layer 22 (filmFitP)
        float dissolveFade = 0.0f;  // smooth_dissolve: the fade of a dissolving model's vertex alpha, 0: none
        float sceneryFade = 0.0f;   // scenery_fade: its share of the vertex alpha's fade, 0: none
        int32_t matBlock = 0;
        float xfadeT = 0.0f;    // lod_crossfade: the dither threshold, 0: not fading
        bool xfadeOut = false;  // lod_crossfade: the picture fading out (the threshold's other side)
        bool strands = false;   // fur_layers: only the alpha test's first pass (FurDraw)
        // terrain_detail's band, kWhole: the chip is not in it.
        ::kernel::platform::TerrainBandDraw band;
        // lod_crossfade: a ghost's build (the model left), drawn while the cache or the reuse pool still holds it
        // as the build of content key ghostKey (ghostRenderer).
        ModelRenderer* ghost = nullptr;
        uint64_t ghostKey = 0;
    };
    // terrain_detail's band. Once per group of layers (bandGroup) the outgoing copies of its pairs draw as they would
    // alone, marking the pixels they show (stencil 1), and the target is copied. The incoming copies take over
    // the marked pixels they cover at most kBandReach behind (2) and draw there as they would alone too; their share of
    // the picture goes to the target's alpha, by which the copy is mixed back in. So ground both cover shows no dither.
    // Everywhere else each comes or goes pixel by pixel (kBandRest).
    enum BandStep : uint8_t { kBandNone, kBandOut, kBandMark, kBandIn, kBandRest, kBandShare };
    static constexpr float kBandReach = 40.0f;  // units, along the view
    static constexpr float kBandTie = 2.0f;     // a share is the nearest surface's, within this
    // The ground and the surfaces faded over it (layers 2 and 3) are one picture, drawn at the end of layer 2 since
    // layer 3 goes over all of layer 2; a later layer's is its own, drawn at its last band surface.
    static int32_t bandGroup(int32_t layer) { return std::max(layer, 3); }
    // The PSMZ24 Z range: the GS Z of the layer packets' near plane (0.05) is about this.
    static constexpr int kTunnelCardZBias = 1 << 24;
    // One queue entry of a record, with the camera packet it draws through (the haze copy draws its
    // surface again through layer 1's).
    struct SurfaceDraw {
        uint32_t record;
        CamPacket cam;
        int zBias = 0;  // GS Z units added to the surface's Z (the haze copy, the now-loading tunnel's cards)
        // The haze copy of a water plane, faded at the stream's edge.
        bool fade = false;
        uint8_t bandStep = kBandNone;
        // A mod water body's mirrored draw (reflectSurface): the body's rank in refl.bodies, -1: none; whether the
        // surface crosses the plane; the plane, box and clip flag for GsVramBackend::modelViewMirror.
        int8_t reflRank = -1;
        bool reflCrosses = false;
        std::array<float, 6> mirror{};
    };
    struct ScreenDraw {
        int32_t meshResource;
        size_t i;
        std::array<float, 16> mtx;
        float aScale;
        int skinSlot;
        int dl;
        int32_t layoutObj;
        int32_t rigidPair = -1;
        bool skinned = false;
        int32_t skinPair = -1;
        CamPacket cam;  // its layer's, for the GS Z it tests (fs_gsscreen)
    };
    std::vector<SurfaceRecord> surfaceRecords;
    std::vector<SurfaceDraw> surfaceDraws;
    std::vector<ScreenDraw> screenDraws;

    // A body's mirrored draw at submit: its view, or kNoView when the body's box is off the target, the draw
    // crosses the plane without the GS Z the clip needs, or its mirrored box (surface rs at mtx) projects wholly
    // off the body's scissor.
    bgfx::ViewId reflectView(const SurfaceDraw& d, const RenderSurface& rs, const float* mtx) {
        ::kernel::GsVramBackend& gv = ::kernel::getGsVramBackend();
        if (refl.dbgMode == 1)
            return ::kernel::GsVramBackend::kNoView;
        ReflectBody* b = refl.frame == frameNo && static_cast<size_t>(d.reflRank) < refl.bodies.size()
                             ? &refl.bodies[static_cast<size_t>(d.reflRank)]
                             : nullptr;
        float z[8];
        gv.gsZTerms(d.cam.valid ? d.cam.P : nullptr, z);
        std::array<float, 6> mirror = d.mirror;
        if (!(z[7] > 0.5f)) {
            // without GS Z, fs_modeltex's depth is the projection's z: keep it, and leave out what crosses
            mirror[5] = 0.0f;
            if (d.reflCrosses) {
                if (b != nullptr)
                    ++b->noZ;
                return ::kernel::GsVramBackend::kNoView;
            }
        }
        if (refl.legacy) {
            if (b != nullptr)
                ++b->drawn;
            return gv.modelView(nullptr, d.cam.valid ? d.cam.P : nullptr);
        }
        const bgfx::ViewId v = gv.modelViewMirror(d.cam.valid ? d.cam.P : nullptr, mirror.data());
        const ::kernel::GsVramBackend::Seg* sg = gv.currentSeg();
        if (b != nullptr) {
            b->noView += v == ::kernel::GsVramBackend::kNoView ? 1 : 0;
            b->noSeg += sg == nullptr ? 1 : 0;
            if (sg != nullptr) {
                std::memcpy(b->raw, sg->mirrorRaw, sizeof(b->raw));
                b->whole = sg->mirrorWhole ? 1 : 0;
                b->target = sg->target;
                b->viewId = static_cast<int>(sg->id);
            }
        }
        if (v == ::kernel::GsVramBackend::kNoView || sg == nullptr || sg->mirrorEmpty) {
            if (b != nullptr)
                ++b->offView;
            return ::kernel::GsVramBackend::kNoView;
        }
        if (!rs.srcVerts.empty()) {
            float lo[3], hi[3];
            worldBounds(rs, mtx, lo, hi);
            if (gv.mirrorBoxOff(*sg, lo, hi)) {
                if (b != nullptr)
                    ++b->culled;
                return ::kernel::GsVramBackend::kNoView;
            }
        }
        if (b != nullptr) {
            ++b->drawn;
            std::memcpy(b->scissor, sg->mirrorScissor, sizeof(b->scissor));
        }
        return v;
    }

    void queueSurface(int32_t layer, uint32_t record, const CamPacket& cam) {
        layeredDraws.push_back(
            {layer, LayeredDraw::kSurface, static_cast<uint32_t>(surfaceDraws.size()), nullptr, geodisp});
        surfaceDraws.push_back({record, cam});
    }

    void queueBand(const ModelRenderer& mr, size_t i, int32_t layer, uint32_t record, const CamPacket& cam) {
        const SurfaceRecord& r = surfaceRecords[record];
        auto queue = [&](uint8_t step) {
            queueSurface(layer, record, cam);
            surfaceDraws.back().bandStep = step;
        };
        if (r.band.kind == ::kernel::platform::TerrainBandDraw::kOut) {
            queue(kBandOut);
            return;
        }
        const bool writesZ = mr.surfaceWritesZ(i, r.state);
        if (writesZ)
            queue(kBandMark);
        queue(kBandIn);
        queue(kBandRest);
        if (writesZ)
            queue(kBandShare);
    }
    int32_t bandOpen = INT32_MIN;  // the group being drawn
    uint8_t bandAt = kBandNone;
    uint8_t bandSeen = kBandNone;  // the last step past kBandOut it came to, drawn or not
    bool bandZero = false;    // its stencil is still to be zeroed
    bool bandCopied = false;  // its outgoing copies' picture is in xfBefore
    bgfx::ViewId bandView = ::kernel::GsVramBackend::kNoView;
    void bandQuad(uint64_t state, uint32_t stencil, bgfx::TextureHandle tex = BGFX_INVALID_HANDLE) {
        ::kernel::GsPath1Backend& p1 = ::kernel::getGsPath1Backend();
        const bool flipV = bgfx::getCaps()->originBottomLeft;
        render::Vertex q[6];
        ::kernel::GsPath1Backend::targetQuad(q, 1.0f, 0xFFFFFFFFu, 0.0f, flipV ? 1.0f : 0.0f, 1.0f,
                                             flipV ? 0.0f : 1.0f);
        if (bgfx::isValid(tex)) {
            // As GsPath1Backend::drawTargetCopy: the colour and the stored alpha unchanged.
            const float uTex[4] = {1.0f, 1.0f, 0.0f, 0.0f}, one[4] = {1.0f, 0.0f, 0.0f, 0.0f}, zero[4] = {};
            bgfx::setUniform(p1.u_gsTex, uTex);
            bgfx::setUniform(p1.u_gsPrim, one);
            bgfx::setUniform(p1.u_gsTest, one);
            bgfx::setUniform(p1.u_gsBlend, zero);
            bgfx::setUniform(p1.u_gsFix, zero);
            bgfx::setTexture(1, p1.s_dstColor, ::kernel::getGsVramBackend().whiteTexture(), BGFX_SAMPLER_POINT);
        }
        p1.drawQuad(bandView, q, state | BGFX_STATE_DEPTH_TEST_ALWAYS, stencil,
                    bgfx::isValid(tex) ? p1.clipTexProgram : p1.clipColorProgram, tex);
    }
    // The box of a band surface's vertices, in the model's space. False: unknown.
    static bool bandBox(const ModelRenderer& mr, const SurfaceRecord& r, float lo[3], float hi[3]) {
        const DrawBox a = mr.drawBox(r.i, 1, r.skinSlot), b = mr.drawBox(r.i, 3, r.skinSlot);
        for (int c = 0; c < 3; ++c) {
            lo[c] = std::min(a.lo[c], b.lo[c]);
            hi[c] = std::max(a.hi[c], b.hi[c]);
        }
        return a.ok && b.ok;
    }
    // The least and the most share (fs_modeltex_xfade) a pixel in the box can have. False: not a number.
    static bool bandShares(const SurfaceRecord& r, const float* mv, const float* lo, const float* hi, float& least,
                           float& most) {
        float vlo[3] = {1e30f, 1e30f, 1e30f}, vhi[3] = {-1e30f, -1e30f, -1e30f}, farthest = 0.0f;
        for (int k = 0; k < 8; ++k) {
            const float q[3] = {(k & 1) ? hi[0] : lo[0], (k & 2) ? hi[1] : lo[1], (k & 4) ? hi[2] : lo[2]};
            float len = 0.0f;
            for (int c = 0; c < 3; ++c) {
                const float v = q[0] * mv[c] + q[1] * mv[4 + c] + q[2] * mv[8 + c] + mv[12 + c];
                vlo[c] = std::min(vlo[c], v);
                vhi[c] = std::max(vhi[c], v);
                len += v * v;
            }
            farthest = std::max(farthest, std::sqrt(len));
        }
        float nearest = 0.0f;
        for (int c = 0; c < 3; ++c) {
            const float d = std::max({vlo[c], -vhi[c], 0.0f});
            nearest += d * d;
        }
        constexpr float kMargin = 1.0f;  // units: the shader's own rounding is far below it
        auto share = [&](float d) {
            return std::max(r.band.lo, std::min(r.band.hi, (r.band.edge - d) / r.band.width));
        };
        least = share(farthest + kMargin);
        most = share(std::sqrt(nearest) - kMargin);
        return std::isfinite(farthest);
    }
    // What the dither of a band draw (fs_modeltex_xfade's share) leaves of its surface, by the distances from the eye
    // its box can have: nothing, every pixel, or some of them (also when the box or the projection proves nothing).
    enum class BandKeeps : uint8_t { kNone, kAll, kSome };
    BandKeeps bandKeeps(const ModelRenderer& mr, const SurfaceRecord& r, const float* mtx, uint8_t step) const {
        const ::kernel::GsVramBackend& gv = ::kernel::getGsVramBackend();
        // The shader's distance is the view position's length where the clip w is the view depth.
        if (gv.proj[3] != 0.0f || gv.proj[7] != 0.0f || gv.proj[15] != 0.0f || gv.proj[11] != 1.0f)
            return BandKeeps::kSome;
        float mv[16], lo[3], hi[3], least = 0.0f, most = 0.0f;
        bx::mtxMul(mv, mtx, gv.view);
        if (!bandBox(mr, r, lo, hi) || !bandShares(r, mv, lo, hi, least, most))
            return BandKeeps::kSome;
        const bool out = r.band.kind == ::kernel::platform::TerrainBandDraw::kOut;
        if (out ? least >= 1.0f : most <= 0.0f)
            return BandKeeps::kNone;
        bool all = false;
        switch (step) {
        case kBandNone:
            all = out ? most <= 0.0f : least >= 1.0f;
            break;
        case kBandOut:
            all = most < 0.6f;
            break;
        case kBandIn:
            all = least > 0.0f;
            break;
        case kBandRest:
            all = least > 0.6f;
            break;
        default:  // kBandMark and kBandShare write what only fs_modeltex_xfade does
            break;
        }
        return all ? BandKeeps::kAll : BandKeeps::kSome;
    }
    // Before a band draw takes its view. False: the step has nothing to draw.
    bool bandBegin(int32_t layer, uint8_t step, bool draws) {
        if (bandGroup(layer) != bandOpen || step < bandSeen) {
            bandEnd();
            bandOpen = bandGroup(layer);
            bandZero = true;
        }
        if (step > kBandOut)
            bandSeen = step;
        if (!draws)
            return false;
        if (step > kBandOut && bandAt < kBandMark) {
            ::kernel::GsVramBackend& vram = ::kernel::getGsVramBackend();
            ::kernel::GsVramBackend::EnhanceScope scope(vram);
            bandCopied = vram.enhanceRoom(2) && vram.xfadeBegin();
            bandAt = kBandMark;
        }
        if (step > kBandIn)
            bandAt = step;
        return bandCopied || step == kBandOut || step == kBandRest;
    }
    // ...and once it has it: the group starts on a zero stencil, the pixels taken over on the far depth.
    void bandDraw(uint8_t step, bgfx::ViewId view) {
        bandView = view;
        if (bandZero)
            bandQuad(0, BGFX_STENCIL_TEST_ALWAYS | BGFX_STENCIL_FUNC_REF(0) | BGFX_STENCIL_FUNC_RMASK(0xFF) |
                            BGFX_STENCIL_OP_FAIL_S_REPLACE | BGFX_STENCIL_OP_FAIL_Z_REPLACE |
                            BGFX_STENCIL_OP_PASS_Z_REPLACE);
        bandZero = false;
        if (step == kBandIn && bandAt < kBandIn) {
            bandQuad(BGFX_STATE_WRITE_Z, bandStencil(kBandIn));
            bandAt = kBandIn;
        }
    }
    // After a group's last draw: the copy over the pixels taken over, by what the share leaves it.
    void bandEnd() {
        if (bandCopied && bandAt == kBandShare)
            bandQuad(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A |
                         BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_INV_DST_ALPHA, BGFX_STATE_BLEND_DST_ALPHA,
                                                        BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ZERO),
                     bandStencil(kBandIn), bgfx::getTexture(::kernel::getGsVramBackend().xfBefore));
        bandOpen = INT32_MIN;
        bandAt = bandSeen = kBandNone;
        bandZero = bandCopied = false;
    }
    void bandEndBefore(const LayeredDraw& d) {
        if (bandOpen != INT32_MIN && (d.kind != LayeredDraw::kSurface || surfaceDraws[d.index].bandStep == kBandNone ||
                                      bandGroup(d.layer) != bandOpen))
            bandEnd();
    }
    static uint32_t bandStencil(uint8_t step) {
        constexpr uint32_t keep =
            BGFX_STENCIL_FUNC_RMASK(0xFF) | BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP;
        switch (step) {
        case kBandOut:
            return keep | BGFX_STENCIL_TEST_ALWAYS | BGFX_STENCIL_FUNC_REF(1) | BGFX_STENCIL_OP_PASS_Z_REPLACE;
        case kBandMark:
            return keep | BGFX_STENCIL_TEST_EQUAL | BGFX_STENCIL_FUNC_REF(1) | BGFX_STENCIL_OP_PASS_Z_INCR;
        case kBandRest:
            return keep | BGFX_STENCIL_TEST_NOTEQUAL | BGFX_STENCIL_FUNC_REF(2) | BGFX_STENCIL_OP_PASS_Z_KEEP;
        default:
            return keep | BGFX_STENCIL_TEST_EQUAL | BGFX_STENCIL_FUNC_REF(2) | BGFX_STENCIL_OP_PASS_Z_KEEP;
        }
    }

    void submitDraw(const LayeredDraw& d) {
        if (d.kind == LayeredDraw::kHost && d.src == kSrcShadow)
            ::kernel::getGsPath1Backend().flushBeforeCount();
        else if (!d.kick)
            ::kernel::getGsPath1Backend().flushOpenDraw();
        // particle_resolution = half: the open particle run reaches the display before any other draw. A path-1 kick
        // closes it only when it draws (every view it opens does): the particle geodisps' kicks between the cards
        // mostly set registers.
        if (d.kind != LayeredDraw::kHost || (d.src != kSrcParticle && d.src != kSrcPath1))
            ::kernel::getGsVramBackend().particleFlush();
        switch (d.kind) {
        case LayeredDraw::kSurface:
            if (surfaceDraws[d.index].reflRank >= 0) {
                AOM_HOST_PROF(Reflect);
                submitSurfaceDraw(surfaceDraws[d.index], d.layer);
            } else {
                submitSurfaceDraw(surfaceDraws[d.index], d.layer);
            }
            break;
        case LayeredDraw::kScreen:
            submitScreenDraw(screenDraws[d.index]);
            break;
        default:
            d.host();
            break;
        }
    }

    void submitScreenDraw(const ScreenDraw& d) {
        auto it = findCached(d.meshResource);
        if (it == cache.end() || d.i >= it->second.surfaceCount())
            return;
        const SkinBlendScope blended(
            it->second, d.skinPair >= 0 ? skin.blend(d.skinPair, d.i, it->second, d.skinSlot, rigid.alpha) : nullptr);
        ::kernel::getGsVramBackend().gsZTerms(d.cam.valid ? d.cam.P : nullptr, gsZ);
        submitScreenPass(it->second, d.i, rigid.matrix(d.rigidPair, d.mtx.data()), d.dl == 15, d.aScale, d.skinSlot);
    }

    // fur_layers: a fur shell drawn as itself and the sheets between it and its partner. False: not a shell.
    bool furPasses(ModelRenderer& mr, const SurfaceRecord& r, const float* mtx, uint64_t state, bgfx::ViewId view) {
        const int layers = ::kernel::platform::furLayers();
        if (layers == 0 || r.skinSlot < 0 || makeFurProgram == nullptr || !ModelRenderer::furCandidate(mr.surface(r.i)))
            return false;
        const FurShell& shell = furShellOf(mr, r.i);
        if (shell.partner == FurShell::kNone)
            return false;
        auto vertices = [&](size_t i) -> const SkinnedVertex* {
            if (const ModelRenderer::SkinBlend* sb =
                    r.skinPair >= 0 ? skin.blend(r.skinPair, i, mr, r.skinSlot, rigid.alpha) : nullptr)
                return reinterpret_cast<const SkinnedVertex*>(sb->tvb.data);
            const auto& s = mr.surface(i).furSkin;
            const size_t slot = static_cast<size_t>(r.skinSlot);
            return slot < s.size() && s[slot].size() == mr.surface(i).srcVerts.size() ? s[slot].data() : nullptr;
        };
        const SkinnedVertex *own = vertices(r.i), *other = vertices(shell.partner);
        bgfx::TransientVertexBuffer tvb;
        if (own == nullptr || other == nullptr || !furVertices(shell, mr.surface(r.i).srcVerts, own, other, tvb))
            return false;
        if (!bgfx::isValid(furProgram)) {
            furProgram = makeFurProgram(false);
            furPackProgram = makeFurProgram(true);
            u_fur = bgfx::createUniform("u_fur", bgfx::UniformType::Vec4, 4);
            s_texFur = bgfx::createUniform("s_texFur", bgfx::UniformType::Sampler);
            u_furPack = bgfx::createUniform("u_furPack", bgfx::UniformType::Vec4, 4);
            u_furSigil = bgfx::createUniform("u_furSigil", bgfx::UniformType::Vec4, 14);
        }
        float lod[4] = {0.0f, 0.0f, 1.0f, 0.0f};
        if (setDrawLod)
            mr.surfaceLod(r.i, lod);
        const FurPack* const pack = furPackOf(mr, r.i, shell);
        FurSheet sheets[FurShell::kMaxSheets];
        const int n = furSheets(shell, layers, sheets);
#if AOM_DEBUG_TOOLS
        FurSeen& seen = furSeen();
        seen.sheets += static_cast<unsigned>(n);
        if (const DrawBox& box = mr.surface(r.i).skinBox[static_cast<size_t>(r.skinSlot)];
            shell.map.size() >= seen.vertices) {
            seen.vertices = shell.map.size();
            std::copy(box.lo, box.lo + 3, seen.lo);
            std::copy(box.hi, box.hi + 3, seen.hi);
        }
#endif
        // The alpha test's first pass only: fs_modelfur lets the second one's strands into it.
        float atest[4];
        uint64_t writes = 0;
        if (!mr.alphaTestPass(r.i, 0, atest, writes))
            return false;
        float sigil[14 * 4] = {};
        int lit = 0;
        for (const FurSigil& m : shell.sigils)
            // A choice: no mark shows below a sixth of its full glow, and the calm pulse goes on from a fifth.
            if (const float glow = std::clamp((mr.clutGlow(m.surface) - 0.06f) / 0.1f, 0.0f, 1.0f);
                glow > 0.0f && lit < 4) {
                sigil[lit] = glow;
                std::copy(m.row, m.row + 12, sigil + 4 + 12 * lit++);
            }
        auto draw = [&](const FurSheet& sheet) {
            if (setDrawLod)
                setDrawLod(lod);
            if (setDrawAtest)
                setDrawAtest(atest);
            applyModelFog(mr.surfaceFogEnable(r.i));
            bgfx::setUniform(u_vuLight, r.vu.v, 9);
            bgfx::setUniform(u_gsZ, gsZ, 2);
            bgfx::setUniform(u_fur, sheet.u, 4);
            bgfx::setUniform(u_furSigil, sigil, 14);
            if (pack != nullptr)
                bgfx::setUniform(u_furPack, pack->u, 4);
            mr.submitFurSheet(r.i, shell.partner, pack != nullptr ? furPackProgram : furProgram, mtx, tvb, s_texColor,
                              s_texFur, pack != nullptr ? pack->h : bgfx::TextureHandle{bgfx::kInvalidHandle}, state,
                              writes, view);
        };
        for (int s = 0; s < n; ++s)
            draw(sheets[s]);
        // Over a mark the alpha test's second pass too, the haze that writes no Z: the mark's upper copy is drawn after
        // the fur, wherever no strand did.
        if (float fail[4]; lit > 0 && mr.alphaTestPass(r.i, 1, fail, writes)) {
            sigil[13 * 4] = 1.0f;
            draw(sheets[n - 1]);
        }
        return true;
    }

    // AOM_QUIET_SURFACES=1 (measurement): a dropped frame's surfaces are submitted too.
    static bool dropsSurfaces() {
        static const bool s_submit = std::getenv("AOM_QUIET_SURFACES") != nullptr;
        return ::kernel::getGsVramBackend().frameDropped && !s_submit;
    }
    // drawCam points into `d` while the surface submits (and after an early return).
    void submitSurfaceDraw(const SurfaceDraw& d, int32_t layer) {
        const CamPacket& cam = d.cam;
        const SurfaceRecord& r = surfaceRecords[d.record];
        // A fade by time that began after the chip was queued wins over the band: it draws once.
        const bool banded =
            r.xfadeT <= 0.0f && r.band.kind != ::kernel::platform::TerrainBandDraw::kWhole && xfadeReady();
        if (!banded && d.bandStep != kBandNone && d.bandStep != kBandOut && d.bandStep != kBandRest)
            return;
        const uint8_t step = banded ? d.bandStep : static_cast<uint8_t>(kBandNone);
        const size_t i = r.i;
        const float* const mtx = rigid.matrix(r.rigidPair, r.mtx.data());
        BandKeeps keeps = BandKeeps::kSome;
        if (banded && d.reflRank < 0) {
            if (const auto c = findCached(r.meshResource); c != cache.end() && i < c->second.surfaceCount())
                keeps = bandKeeps(c->second, r, mtx, step);
        }
        if (step != kBandNone ? !bandBegin(layer, step, keeps != BandKeeps::kNone) : keeps == BandKeeps::kNone)
            return;
        uint64_t state = r.state;
        // haze_terrain: a faded water plane's alpha (and colour, toward the far sea's 0.72) goes from 1 to 0 over
        // the stream's outer cell; the uniform goes back to 0 (no fade) for every other draw.
        struct SeaFadeReset {
            bgfx::UniformHandle u;
            bool on;
            ~SeaFadeReset() {
                if (on) {
                    const float z[8] = {};
                    bgfx::setUniform(u, z, 2);
                }
            }
        } seaFadeReset{u_seaFade, d.fade};
        // Set after the view lookups below, which may submit draws of their own (a run's composite, a mask copy).
        float seaFade[8] = {};
        bool seaFadeOn = false;
        if (d.fade) {
            constexpr float kBandCells = 1.0f, kFarSeaShade = 0.72f;
            auto f32 = [](uint32_t a) { return *reinterpret_cast<const float*>(static_cast<uintptr_t>(a)); };
            const float cell = f32(::cell::gamecore::stageChipSizeX);
            const int* c = ::kernel::platform::terrainFarStreamCentre();
            const float R =
                static_cast<float>(::kernel::platform::terrainFarPs2Reach() + ::kernel::platform::terrainFarApplied());
            float ctr[2], half = 0.0f;
            for (int a = 0; a < 2; ++a) {
                const float kmin = std::ceil(static_cast<float>(c[a]) - 0.5f - R);
                const float kmax = std::floor(static_cast<float>(c[a]) - 0.5f + R);
                ctr[a] = 0.5f * (kmin + kmax + 1.0f);
                half = 0.5f * (kmax - kmin + 1.0f);
            }
            if (cell > 0.0f && half > 0.0f) {
                const float u[8] = {ctr[0],
                                    ctr[1],
                                    half,
                                    kBandCells,
                                    kFarSeaShade,
                                    1.0f / cell,
                                    f32(::cell::gamecore::stageOriginWorldX),
                                    f32(::cell::gamecore::stageOriginWorldZ)};
                std::memcpy(seaFade, u, sizeof(seaFade));
                seaFadeOn = true;
                state = (state & ~(BGFX_STATE_BLEND_MASK | BGFX_STATE_BLEND_EQUATION_MASK)) | BGFX_STATE_BLEND_ALPHA;
            }
        }
        const bool lit = r.lit;
        const VuLight& vu = r.vu;
        const int skinSlot = r.skinSlot;
        const bool bossTex = r.bossTex;
        float filmP[16];
        const float* const camP =
            !cam.valid ? nullptr : (r.filmLayer && filmFitP(cam.P, filmP) ? static_cast<const float*>(filmP) : cam.P);
        if (r.hasPkt)
            vuLightRows = r.pkt;  // the layer chains *(disp+0x0C) after transMicroCode
        ModelRenderer* const held = r.ghost != nullptr ? ghostRenderer(r) : nullptr;
        auto it = r.ghost != nullptr ? cache.end() : findCached(r.meshResource);
        if ((held == nullptr && it == cache.end()) || i >= (held != nullptr ? *held : it->second).surfaceCount()) {
            if (AOM_DBG_ON(DiagMeshvis))
                mvDropped(r.layoutObj);
            return;
        }
        ModelRenderer& model = held != nullptr ? *held : it->second;
        ModelRenderer::SkinBlend cut;
        if (r.cutBlade && !cutBladeOff(model, i, cut))
            return;
        const SkinBlendScope blended(model, r.cutBlade        ? &cut
                                            : r.skinPair >= 0 ? skin.blend(r.skinPair, i, model, skinSlot, rigid.alpha)
                                                              : nullptr);
        profLap(0);
        const bool noZ =
            step == kBandNone && ::kernel::GsVramBackend::ptclNoZDraws() && !model.surfaceWritesZ(i, state);
        bgfx::ViewId view = d.reflRank >= 0 ? reflectView(d, model.surface(i), mtx)
                                            : ::kernel::getGsVramBackend().modelView(nullptr, camP, noZ);
        if (view == ::kernel::GsVramBackend::kNoView)
            return;
        if (d.reflRank >= 0 && refl.dbgMode == 2)
            state &= ~BGFX_STATE_WRITE_Z;
        if (step != kBandNone)
            bandDraw(step, view);
        if (r.farMark)
            noteFarMark();
        // A dropped frame draws nothing: past the view, only an eye (eyeglow::seen), a boss mask (its copy's view), a
        // band and a mirrored draw leave anything for a later frame.
        if (dropsSurfaces() && !bossTex && !r.eye && step == kBandNone && d.reflRank < 0) {
            drawCam = nullptr;
            return;
        }
        drawCam = cam.valid ? &cam : nullptr;
        ::kernel::getGsVramBackend().gsZTerms(camP, gsZ);
        if (d.zBias != 0 && gsZ[7] > 0.5f) {
            const float k = static_cast<float>(d.zBias), n = gsZ[6] * k + 1.0f;
            gsZ[5] = (gsZ[4] * k + gsZ[5]) / n;
            gsZ[4] /= n;
            gsZ[6] /= n;
        }
        model.bindLive(i, r.tex1, r.tex2, r.dress);
        // The boss-death mask as the TEX0 setBossEffectTexture left in each context.
        ::kernel::GsVramBackend& gv = ::kernel::getGsVramBackend();
        bgfx::TextureHandle mask1 = BGFX_INVALID_HANDLE, mask2 = BGFX_INVALID_HANDLE;
        uint32_t maskFlags1 = 0, maskFlags2 = 0;
        if (bossTex) {
            const size_t segsBefore = gv.segs.size();
            const ::kernel::GsVramBackend::Tex m1 = gv.meshTexture(gv.reg[::kernel::GsVramBackend::R_TEX0_1]);
            const ::kernel::GsVramBackend::Tex m2 = gv.meshTexture(gv.reg[::kernel::GsVramBackend::R_TEX0_2]);
            if (!bgfx::isValid(m1.handle))
                return;
            mask1 = m1.handle;
            mask2 = m2.handle;
            maskFlags1 = ::kernel::GsVramBackend::samplerFlags(gv.reg[::kernel::GsVramBackend::R_TEX1_1],
                                                               gv.reg[::kernel::GsVramBackend::R_CLAMP_1]);
            maskFlags2 = ::kernel::GsVramBackend::samplerFlags(gv.reg[::kernel::GsVramBackend::R_TEX1_2],
                                                               gv.reg[::kernel::GsVramBackend::R_CLAMP_2]);
            // A wide mask was copied in a view of its own: draw after it.
            if (gv.segs.size() != segsBefore) {
                view = gv.modelView(nullptr, camP, noZ && d.reflRank < 0);
                if (view == ::kernel::GsVramBackend::kNoView)
                    return;
            }
        }
        if (seaFadeOn)
            bgfx::setUniform(u_seaFade, seaFade, 2);
        struct XfadeEnd {
            bool& on;
            uint8_t& mask;
            ~XfadeEnd() {
                on = false;
                mask = 0;
            }
        } xfadeEnd{xfadeDraw, xfadeMask};
        xfadeDraw = banded ? keeps != BandKeeps::kAll : r.xfadeT > 0.0f && xfadeReady();
        lodXfadeU[0] = r.xfadeT;
        lodXfadeU[1] = r.xfadeOut ? 1.0f : 0.0f;
        lodXfadeU[2] = 0.0f;
        if (banded) {
            lodXfadeU[1] = r.band.kind == ::kernel::platform::TerrainBandDraw::kOut ? 1.0f : 0.0f;
            lodXfadeU[2] = 1.0f / r.band.width;
            lodXfadeU[3] = r.band.edge;
            lodXfadeU[4] = r.band.lo;
            lodXfadeU[5] = r.band.hi;
            lodXfadeU[6] = step == kBandNone                       ? 0.0f
                           : step == kBandOut || step == kBandRest ? 1.0f
                           : step == kBandShare                    ? 3.0f
                                                                   : 2.0f;
            lodXfadeU[7] = step == kBandMark ? kBandReach : step == kBandShare ? kBandTie : 0.0f;
        }
        const bool maskOnly = step == kBandMark || step == kBandShare;
        if (maskOnly)
            state &= ~(BGFX_STATE_BLEND_MASK | BGFX_STATE_BLEND_EQUATION_MASK);
        auto bandTest = [&](bool writesZ) {
            if (step != kBandNone && (step != kBandOut || writesZ))
                bgfx::setStencil(bandStencil(step));
        };
        auto passes = [&](bgfx::ViewId into, uint64_t st, const uint16_t* clip) {
            const bool front = drawInFront(model, i, 1, skinSlot, mtx, into);
            for (int k = 0; k < 2; ++k) {
                float atest[4];
                uint64_t writes = 0;
                if ((r.strands && k != 0) || !model.alphaTestPass(i, k, atest, writes))
                    continue;
                if (maskOnly) {
                    if ((writes & BGFX_STATE_WRITE_Z) == 0)
                        continue;
                    writes = step == kBandShare ? BGFX_STATE_WRITE_A : 0;
                }
                if (r.dissolveFade > 0.0f)
                    dissolveRef(model.surface(i).gsTest, r.dissolveFade, atest);
                // scenery_fade: the texels that pass the alpha test unfaded pass it while the model fades in.
                if (r.sceneryFade > 0.0f && (atest[1] == 5.0f || atest[1] == 6.0f) && atest[2] > 1.0f)
                    atest[2] = std::max(1.0f, std::floor(atest[2] * r.sceneryFade));
                // A failing-fragment pass no fragment can reach draws nothing: it is left out. Not for a sea fade
                // (vertex alpha times the fade), an eye (u_eyeTone) or a mask in place of the texture.
                if (k == 1 && !d.fade && !r.eye && !bossTex &&
                    model.alphaFailEmpty(i, skinSlot, atest, lit ? vu.v[33] : 1.0f))
                    continue;
                // What no fragment can fail as pass 1, every one passes as pass 0.
                xfadeMask = !maskOnly ? 0
                            : k == 0 && !d.fade && !r.eye && !bossTex &&
                                    model.alphaFailEmpty(i, skinSlot, atest, lit ? vu.v[33] : 1.0f)
                                ? 2
                                : 1;
                greaterAsGequal(atest);
                float lod[4] = {0.0f, 0.0f, 1.0f, 0.0f};
                if (setDrawLod) {
                    model.surfaceLod(i, lod);
                    setDrawLod(lod);
                }
                if (setDrawAtest)
                    setDrawAtest(atest);
                applyModelFog(model.surfaceFogEnable(i));
                if (lit)
                    bgfx::setUniform(u_vuLight, vu.v, 9);
                bgfx::setUniform(u_gsZ, gsZ, 2);
                if (clip != nullptr)
                    bgfx::setScissor(clip[0], clip[1], clip[2], clip[3]);
                xfadeUniform();
                bandTest((writes & BGFX_STATE_WRITE_Z) != 0);
                const bgfx::ProgramHandle full = modelFullProgram(lit);
                const float* const at = setDrawAtest ? atest : nullptr;
                model.submitSurface(i, modelProgramFor(full, lit, lod, at, front), mtx, s_texColor, st, into, k, writes,
                                    skinSlot, mask1, maskFlags1, full,
                                    modelProgramFor(full, lit, lod, at, front, true));
            }
            if (model.hasPass2(i) && (!bossTex || bgfx::isValid(mask2)) && !maskOnly && !r.cutBlade) {
                if (clip != nullptr)
                    bgfx::setScissor(clip[0], clip[1], clip[2], clip[3]);
                bandTest(false);
                submitPass2(model, i, mtx, st, into, skinSlot, lit ? &vu : nullptr, mask2, maskFlags2);
            }
        };
        model.magLinear = r.film && gv.filmSmooth;
        profLap(1);
        if (r.eye)
            eyeglow::tone(true);
        float sideP[2][16];
        uint16_t sideClip[2][4], mainClip[4];
        bool side[2] = {false, false};
        if (r.tunnelFill && cam.valid)
            tunnelSides(model, i, mtx, cam.P, sideP, sideClip, side, mainClip);
        const bool plain = lit && step == kBandNone && !xfadeDraw && !bossTex && !r.eye && !d.fade && d.reflRank < 0 &&
                           !bgfx::isValid(r.dress) && r.dissolveFade <= 0.0f && r.sceneryFade <= 0.0f;
        if (!plain || !furPasses(model, r, mtx, state, view))
            passes(view, state, side[0] || side[1] ? mainClip : nullptr);
        if (r.eye) {
            const RenderSurface& rs = model.surface(i);
            eyeglow::Seen& sn = eyeglow::seen();
            eyeglow::colour(r.tex1.nto, sn.rgb);
            // The eye drew the vertices blended between two ticks (frame interpolation): centre the glow on those.
            static std::vector<float> blendCen;
            const std::vector<float>* cen = nullptr;
            if (const ModelRenderer::SkinBlend* sb = model.blendOf(i, skinSlot);
                sb != nullptr && rs.eyeClusters > 0 && rs.eyeCluster.size() == sb->tvb.size / sizeof(SkinnedVertex)) {
                eyeCentres(rs, reinterpret_cast<const float*>(sb->tvb.data), sizeof(SkinnedVertex) / sizeof(float),
                           blendCen);
                cen = &blendCen;
            } else if (skinSlot >= 0 && static_cast<size_t>(skinSlot) < rs.eyeCen.size() &&
                       !rs.eyeCen[skinSlot].empty())
                cen = &rs.eyeCen[skinSlot];
            if (cen != nullptr) {
                const std::vector<float>& c = *cen;
                const size_t n = c.size() / 7;
                float p[3] = {0, 0, 0}, q[3] = {0, 0, 0};
                for (size_t k = 0; k < n; ++k)
                    for (int a = 0; a < 3; ++a) {
                        p[a] += c[k * 7 + a] / n;
                        q[a] += c[k * 7 + 4 + a];
                    }
                const float ql = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
                for (int a = 0; a < 3; ++a) {
                    sn.pos[a] = p[a];
                    sn.nrm[a] = ql > 1e-6f ? q[a] / ql : 0.0f;
                }
                sn.clusters = static_cast<int>(n);
                sn.valid = true;
                ++sn.frame;
            }
            if (eyeglow::halo()) {
                const bgfx::ViewId hv = eyeglow::haloView(view);
                if (hv != ::kernel::GsVramBackend::kNoView)
                    eyeglow::submitHalo(rs, cen, mtx, hv, sn.rgb, 1.0f);
            }
            if (eyeglow::bloom()) {
                const bgfx::ViewId mv = eyeglow::maskView(view, model, i, skinSlot, mtx);
                if (mv != ::kernel::GsVramBackend::kNoView)
                    passes(mv, state, nullptr);
            }
            eyeglow::tone(false);
        }
        profLap(2);
        model.magLinear = false;
        if (r.env.mode != EnvPass::kNone && model.hasEnvPass(i) && !maskOnly && !r.cutBlade) {
            bandTest(false);
            submitEnvPass(model, i, mtx, state, view, r.env, skinSlot);
        }
        if (step != kBandNone)
            bgfx::discard();  // a stencil left by a pass that submitted nothing
        if (side[0] || side[1]) {
            for (int s = 0; s < 2; ++s) {
                if (!side[s])
                    continue;
                const bgfx::ViewId into = gv.modelView(nullptr, sideP[s]);
                if (into != ::kernel::GsVramBackend::kNoView)
                    passes(into, state & ~BGFX_STATE_CULL_MASK, sideClip[s]);  // the mirror turns the winding
            }
            bgfx::discard();  // a scissor left by a pass that submitted nothing
        }
        profLap(3);
        drawCam = nullptr;
    }

    static EnvPass envPassOf(int32_t meshResource, int32_t surf, uint32_t rec, int32_t lodLevel, bool mc3,
                             int32_t layer, int isTransparent, float opacity, bool hasPkt, uint32_t lcm,
                             const CamPacket& cam) {
        EnvPass e;
        // modelDisp's microcode: 4 (disp flag bit 2), 2 (layer 9) and 1 (layers 14/15), where every
        // entry from 0x20 up is the single pass 0x0558, 3 / 6 (0 < fade), else 0 / 5 (skinned).
        if (mc3 || layer == 9 || layer == 14 || layer == 15)
            return e;
        const bool mc2 = isTransparent != 0;
        e.skinned = (rd32(meshResource + 0x18) & 1) != 0;
        // The entry the display list carries: the MSCAL word modelCreatePacketTransPacket writes at
        // packet+0x18 of each geometry entry of this surface (subgeo+0x1C -> packet).
        uint32_t entry = 0;
        const uint32_t geoBase = static_cast<uint32_t>(rd32(meshResource + 0x60));
        const uint32_t geoCnt = static_cast<uint32_t>(rd32(meshResource + 0x64));
        for (uint32_t g = 0; g < geoCnt; ++g) {
            const int32_t sg = static_cast<int32_t>(geoBase + g * 0x20u);
            if (static_cast<uint32_t>(rd32(sg + 0x08)) != rec || rd32(sg + 0x04) != lodLevel)
                continue;
            const uint32_t pk = static_cast<uint32_t>(rd32(sg + 0x1C));
            if (pk < 0x10000u)
                continue;
            const uint32_t w = static_cast<uint32_t>(rd32(static_cast<int32_t>(pk + 0x18u)));
            if ((w >> 24) == 0x14u) {
                entry = w & 0xFFFFu;
                break;
            }
        }
        switch (entry) {
        case 0x20:
            e.mode = EnvPass::kModelNormal;
            break;
        case 0x22:
            e.mode = EnvPass::kNormalZ;
            break;
        case 0x26:
            e.mode = EnvPass::kViewDot;
            break;
        case 0x28:
            e.mode = EnvPass::kNormalXY;
            break;
        default:
            return e;
        }
        const DispModelPacket* const lightPkt = ::kernel::ps2mem::ps2ptr<DispModelPacket>(lcm);
        if (!mc2 && !e.skinned) {
            const uint32_t m = lcm >= 0x10000u ? lightPkt->nodeMatrices : 0u;
            if (m < 0x10000u)
                return EnvPass{};
            std::memcpy(e.R, ::kernel::ps2mem::ps2ptr<const float>(m), sizeof(e.R));
        }
        e.specY = hasPkt ? lightPkt->shadingParams[1] : cam.spec[0];
        e.specZ = hasPkt ? lightPkt->shadingParams[2] : cam.spec[1];
        e.alphaMul = mc2 ? opacity : 1.0f;
        e.viewZ = (mc2 && !e.skinned) ? 1.0f : 0.0f;
        auto ftoi0 = [](float f) -> uint32_t { return static_cast<uint32_t>(static_cast<int32_t>(f)) & 0xFFu; };
        const float* c = reinterpret_cast<const float*>(static_cast<uintptr_t>(static_cast<uint32_t>(surf) + 0xF0u));
        e.rgb = ftoi0(c[0]) | (ftoi0(c[1]) << 8) | (ftoi0(c[2]) << 16);
        return e;
    }

    void submitEnvPass(ModelRenderer& mr, size_t i, const float* mtx, uint64_t pass1State, bgfx::ViewId view,
                       const EnvPass& e, int skinSlot) {
        const RenderSurface& rs = mr.surface(i);
        uint64_t st = 0;
        uint32_t blendRgba = 0;
        float lod[4];
        if (!pass2State(mr, i, pass1State, st, blendRgba, lod))
            return;
        mr.submitEnvPass(
            i,
            modelProgramFor(modelFullProgram(false), false, lod, nullptr, drawInFront(mr, i, 3, skinSlot, mtx, view)),
            mtx, s_texColor, ::kernel::GsVramBackend::samplerFlagsLod(rs.gsTex1_2, rs.gsClamp2), st, blendRgba, view,
            [&e](const MeshVertex& v, float& s, float& t, uint32_t& rgba) {
                const float* R = e.R;
                const float nx = v.nx * R[0] + v.ny * R[4] + v.nz * R[8];
                const float ny = v.nx * R[1] + v.ny * R[5] + v.nz * R[9];
                const float nz = v.nx * R[2] + v.ny * R[6] + v.nz * R[10];
                const float a1 = std::min(255.0f, static_cast<float>(v.color[3])) * e.alphaMul;
                uint32_t a = static_cast<uint32_t>(static_cast<int32_t>(a1)) & 0xFFu;
                switch (e.mode) {
                case EnvPass::kModelNormal:
                    s = (v.nx + 1.0f) * 0.5f;
                    t = (v.ny + 1.0f) * 0.5f;
                    a = static_cast<uint32_t>(static_cast<int32_t>(a1 * e.specY)) & 0xFFu;
                    break;
                case EnvPass::kNormalZ:
                    s = t = (nz + 1.0f) * (e.skinned ? 0.4f : 0.5f);
                    if (e.skinned)
                        a = static_cast<uint32_t>(static_cast<int32_t>(a1 * e.specZ)) & 0xFFu;
                    break;
                case EnvPass::kViewDot: {
                    const float px = v.px * R[0] + v.py * R[4] + v.pz * R[8];
                    const float py = v.px * R[1] + v.py * R[5] + v.pz * R[9];
                    const float pz = v.px * R[2] + v.py * R[6] + v.pz * R[10] + e.viewZ;
                    const float q = 1.0f / std::sqrt(px * px + py * py + pz * pz);
                    s = t = ((px * nx + py * ny + pz * nz) * q + 1.0f) * 0.5f;
                    if (e.skinned)
                        a = static_cast<uint32_t>(static_cast<int32_t>(a1 * e.specY)) & 0xFFu;
                    break;
                }
                default:
                    s = (nx + 1.0f) * 0.5f;
                    t = (ny + 1.0f) * 0.5f;
                    if (e.skinned)
                        a = static_cast<uint32_t>(static_cast<int32_t>(a1 * e.specY)) & 0xFFu;
                    break;
                }
                rgba = e.rgb | (a << 24);
            },
            skinSlot, modelFullProgram(false));
    }

    // Microcode 1 (layer 15) or 2 (layer 9), routine 0x0648, with the context-1 GIFtag (PRIM 0x7D:
    // tristrip, gouraud, textured, fogged, blended) and the GS state of the layer: TEX0_1 / TEX1_1 / CLAMP_1 /
    // ALPHA_1 / TEST_1 (0x51001 there: colour only, Z GEQUAL, no Z write).
    bgfx::ProgramHandle screenProgram = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle u_gsScreen = BGFX_INVALID_HANDLE;
    void submitScreenPass(ModelRenderer& mr, size_t i, const float* mtx, bool program1, float aScale,
                          int skinSlot = 0) {
        ::kernel::GsVramBackend& vram = ::kernel::getGsVramBackend();
        if (!bgfx::isValid(screenProgram))
            return;
        // STQ is the fragment's PS2 screen position, (x - 1792) / 512, which runs past 0..1 on a display
        // wider than 4:3: the region is read whole (its sides too), u = u0 + us * s.
        const ::kernel::GsVramBackend::Tex tex = vram.textureFor(vram.reg[::kernel::GsVramBackend::R_TEX0_1]);
        if (!bgfx::isValid(tex.handle))
            return;
        const bgfx::ViewId view = vram.modelView(nullptr, nullptr, ::kernel::GsVramBackend::ptclNoZDraws());
        if (view == ::kernel::GsVramBackend::kNoView)
            return;
        uint64_t st = BGFX_STATE_WRITE_RGB;
        uint32_t blendRgba = 0;
        if (!::kernel::GsPath1Backend::blendState(vram.reg[::kernel::GsVramBackend::R_ALPHA_1], st, blendRgba))
            return;
        const uint64_t test = vram.reg[::kernel::GsVramBackend::R_TEST_1];
        if ((test >> 16) & 1) {
            switch ((test >> 17) & 3) {
            case ::kernel::gsp1::ZTST_NEVER:
                return;
            case ::kernel::gsp1::ZTST_GEQUAL:
                st |= BGFX_STATE_DEPTH_TEST_LEQUAL;
                break;
            case ::kernel::gsp1::ZTST_GREATER:
                st |= BGFX_STATE_DEPTH_TEST_LESS;
                break;
            default:
                break;
            }
        }
        if (!bgfx::isValid(u_gsScreen))
            u_gsScreen = bgfx::createUniform("u_gsScreen", bgfx::UniformType::Vec4);
        float su = 1.0f, sc = 0.0f;
        if (vram.dispW != 0) {
            const float a = vram.frame43X() / vram.dispW, b = vram.frame43W() / vram.dispW;
            su = tex.us / b;
            sc = tex.u0 - tex.us * a / b;
        }
        const float u[4] = {program1 ? 1.0f : 0.0f, aScale, su, sc};
        bgfx::setUniform(u_gsScreen, u);
        bgfx::setUniform(u_gsZ, gsZ, 2);
        if (applyDrawFog)
            applyDrawFog(true);  // PRIM 0x7D: FGE
        mr.submitSurfaceWith(i, screenProgram, mtx, s_texColor, tex.handle,
                             ::kernel::GsVramBackend::samplerFlags(vram.reg[::kernel::GsVramBackend::R_TEX1_1],
                                                                   vram.reg[::kernel::GsVramBackend::R_CLAMP_1]),
                             st, blendRgba, view, skinSlot);
    }

    // Layer order, queue order within a layer: the order a stable sort by layer gives, sorted as
    // (layer, index) keys so the queue itself is never moved.
    std::vector<uint64_t> layeredOrder;
    std::vector<std::tuple<uint32_t, uint64_t, uint32_t>> layeredKeyed;  // submitLayered's sort keys

    // frame_interpolation: the tick's queue
    // stays after its replay (tickHeld) until the next tick's frameBegin, so a display frame with no GP
    // pass replays it again (replayHeldTick) from the GS state the tick's replay started from.
    bool holdTicks = false;  // set per tick by runtime::frameBegin
    bool tickHeld = false;
    struct TickState {
        ::kernel::GsVramBackend::TickRegs vram;
        ::kernel::GsPath1Backend::TickRegs path1;
        std::array<float, 32> vuLightRows;
        const CamPacket* drawCam;
    };
    TickState tickStart{};
    // AOM_DIAG_TICK_REPLAY: CPU ms of the replays' state restores, of their draws by kind
    // (LayeredDraw::Kind: host closures, model surfaces, screen passes), and of a surface draw's
    // parts (view and bind; its passes; the env and tunnel passes).
    double profRestore = 0.0;
    double profKind[3] = {};
    double profSrc[kSrcCount] = {};
    bool profOn = false;
    double profSurf[3] = {};
    uint64_t profLast = 0;
    void profLap(int k) {
        if (!profOn)
            return;
        const uint64_t t = SDL_GetPerformanceCounter();
        if (k > 0)
            profSurf[k - 1] +=
                static_cast<double>(t - profLast) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
        profLast = t;
    }
    size_t tickFaithfulLast = 0;
    bool heldCleanup = false;  // endFrame left dropFreed and movedKept to the next frameBegin
    void dropHeldTick() {
        if (heldCleanup) {
            heldCleanup = false;
            dropFreed();
            movedKept.clear();
            ++queueGen;
        }
        ::kernel::getGsPath1Backend().holdingTick = false;
        ::kernel::getGsPath1Backend().localMemory.endSnapshot();
        if (parked.tickHeld) {
            parked.tickHeld = false;
            parked.layeredDraws.clear();
            parked.surfaceRecords.clear();
            parked.surfaceDraws.clear();
            parked.screenDraws.clear();
        }
        if (!tickHeld)
            return;
        tickHeld = false;
        keepLastTick();
        layeredDraws.clear();
        surfaceRecords.clear();
        surfaceDraws.clear();
        screenDraws.clear();
    }
    // ---- PC enhancement: lod_crossfade ----
    // A model that streaming hides while it is drawn (settings_backend.h lodXfadeLeave) leaves a ghost: the draws of
    // the last tick that drew it, queued again each tick through the tick's camera on the dither's outgoing side, from
    // the build the cache or the reuse pool still holds. One view only: split screen draws as with the setting off.
    struct LodGhost {
        SurfaceRecord rec;
        SurfaceDraw draw;
        int32_t layer;
        uint32_t start;
        std::shared_ptr<const void> hold[2];  // its CLUT variant textures (ModelRenderer::liveVarHolds)
    };
    struct LodWatch {
        uint32_t matBlock, age;
    };
    std::vector<LodGhost> lodGhosts;
    std::vector<LodWatch> lodWatch;  // left, and still drawn (a deletion the isys runs later)
    static constexpr uint32_t kLodWatchTicks = 8;
    // A model's block -> the content key of the build parkBuild put in the reuse pool, and the frame: a chip the stream
    // deletes as its sibling arrives is freed in that tick, and the tick's first lookup (acquire's dropFreed) parks its
    // build before its ghost is made.
    std::unordered_map<int32_t, std::pair<uint64_t, uint32_t>> lodParked;
    std::vector<LayeredDraw> lastLayered;
    std::vector<SurfaceRecord> lastRecords;
    std::vector<SurfaceDraw> lastSurfaceDraws;
    bool lodXfadeSingleView() const {
        return ::kernel::platform::lodCrossfadeOn() && !::kernel::platform::coop::view().split;
    }
    // At the queues' clear: the tick's draws stay one more tick, for a model that leaves in the next.
    void keepLastTick() {
        if (lodXfadeSingleView()) {
            std::swap(layeredDraws, lastLayered);
            std::swap(surfaceRecords, lastRecords);
            std::swap(surfaceDraws, lastSurfaceDraws);
        } else if (!lastRecords.empty()) {
            lastLayered.clear();
            lastRecords.clear();
            lastSurfaceDraws.clear();
        }
    }
    void lodXfadeOf(int32_t matBlock, int32_t lodLevel, float& t, int32_t& from) {
        if (!lodXfadeSingleView() || !xfadeReady())
            return;
        const ::kernel::platform::LodXfadeState& x = ::kernel::platform::lodXfade();
        const uint32_t m = static_cast<uint32_t>(matBlock);
        if (const auto a = x.arrivals.find(m); a != x.arrivals.end()) {
            t = ::kernel::platform::lodXfadeT(a->second);
            return;
        }
        if (const auto c = x.tiers.find(m); c != x.tiers.end() && c->second.to == lodLevel) {
            t = ::kernel::platform::lodXfadeT(c->second.start);
            if (t > 0.0f)
                from = c->second.from;
        }
    }
    ModelRenderer* ghostRenderer(const SurfaceRecord& r) {
        if (const auto it = cache.find(r.meshResource); it != cache.end() && &it->second == r.ghost) {
            const auto k = buildKey.find(r.meshResource);
            if (k != buildKey.end() && k->second == r.ghostKey)
                return r.ghost;
        }
        for (ParkedBuild& pb : parkedBuilds)
            if (pb.key == r.ghostKey && pb.node && &pb.node.mapped() == r.ghost)
                return &pb.node.mapped();
        return nullptr;
    }
    // A chip that arrives again while its ghost fades (its own build in the same material block, not another chip the
    // stream gave the freed block; or a reload drawing the ghost's build): the ghost ends and the arrival goes on from
    // the ghost's coverage, so the two dithers never overlap or leave a gap. Its records of this tick take the new
    // threshold too.
    void lodGhostTakeover(::kernel::platform::LodXfadeState& x) {
        if (lodGhosts.empty() || x.arrivals.empty())
            return;
        std::vector<uint32_t> back;  // ghosts' material blocks whose chip is back
        for (const SurfaceRecord& r : surfaceRecords) {
            if (r.ghost != nullptr || r.xfadeOut || r.xfadeT <= 0.0f)
                continue;
            const auto a = x.arrivals.find(static_cast<uint32_t>(r.matBlock));
            if (a == x.arrivals.end())
                continue;
            const auto it = cache.find(r.meshResource);
            const auto rk = buildKey.find(r.meshResource);
            for (const LodGhost& h : lodGhosts) {
                const uint32_t gm = static_cast<uint32_t>(h.rec.matBlock);
                if (static_cast<int32_t>(a->second - h.start) < 0 ||
                    std::find(back.begin(), back.end(), gm) != back.end())
                    continue;
                if (r.matBlock == h.rec.matBlock ? rk == buildKey.end() || rk->second != h.rec.ghostKey
                                                 : it == cache.end() || &it->second != h.rec.ghost)
                    continue;
                const float tg = ::kernel::platform::lodXfadeT(h.start);
                const uint32_t age = static_cast<uint32_t>((1.0f - tg) * ::kernel::platform::kLodXfadeTicks + 0.5f);
                if (tg > 0.0f && age > 0 && ::kernel::platform::lodXfadeT(a->second) < 1.0f - tg) {
                    a->second = ::kernel::platform::terrainFadeFrame() + 1u - age;
                    const float ta = ::kernel::platform::lodXfadeT(a->second);
                    for (SurfaceRecord& q : surfaceRecords)
                        if (q.matBlock == r.matBlock && q.ghost == nullptr && !q.xfadeOut && q.xfadeT > 0.0f)
                            q.xfadeT = ta;
                }
                back.push_back(gm);
            }
        }
        if (back.empty())
            return;
        lodGhosts.erase(std::remove_if(lodGhosts.begin(), lodGhosts.end(),
                                       [&back](const LodGhost& h) {
                                           return std::find(back.begin(), back.end(),
                                                            static_cast<uint32_t>(h.rec.matBlock)) != back.end();
                                       }),
                        lodGhosts.end());
    }
    void lodGhostTick() {
        ::kernel::platform::LodXfadeState& x = ::kernel::platform::lodXfade();
        for (auto p = lodParked.begin(); p != lodParked.end();)
            p = frameNo - p->second.second > kLodWatchTicks ? lodParked.erase(p) : std::next(p);
        if (x.leaving.empty() && lodWatch.empty() && lodGhosts.empty())
            return;
        if (!lodXfadeSingleView() || !xfadeReady()) {
            x.leaving.clear();
            lodWatch.clear();
            lodGhosts.clear();
            return;
        }
        for (const uint32_t m : x.leaving)
            lodWatch.push_back({m, 0});
        x.leaving.clear();
        const uint32_t now = ::kernel::platform::terrainFadeFrame();
        bool unghosted = false;  // a model drawn last tick left and no build of it is left to fade out
        for (size_t w = 0; w < lodWatch.size();) {
            const int32_t m = static_cast<int32_t>(lodWatch[w].matBlock);
            const bool drawn = std::any_of(surfaceRecords.begin(), surfaceRecords.end(), [m](const SurfaceRecord& r) {
                return r.matBlock == m && r.ghost == nullptr;
            });
            if (drawn && ++lodWatch[w].age < kLodWatchTicks) {
                ++w;
                continue;
            }
            for (const LayeredDraw& d : lastLayered) {
                if (drawn || d.kind != LayeredDraw::kSurface || d.index >= lastSurfaceDraws.size())
                    continue;
                const SurfaceDraw& sd = lastSurfaceDraws[d.index];
                const SurfaceRecord& r = lastRecords[sd.record];
                if (r.matBlock != m || r.ghost != nullptr || r.xfadeOut || r.skinned || r.skinSlot >= 0 ||
                    sd.reflRank >= 0 || r.bossTex || r.eye || r.tunnelFill || r.film)
                    continue;
                ModelRenderer* built = nullptr;
                uint64_t key = 0;
                int32_t res = r.meshResource;  // where the build is now: a garbage move takes it to another block
                if (const auto it = findCached(r.meshResource); it != cache.end()) {
                    if (const auto k = buildKey.find(it->first); k != buildKey.end()) {
                        built = &it->second;
                        key = k->second;
                        res = it->first;
                    }
                } else if (const auto pk = lodParked.find(r.meshResource); pk != lodParked.end()) {
                    for (auto pb = parkedBuilds.rbegin(); pb != parkedBuilds.rend(); ++pb)
                        if (pb->key == pk->second.first && pb->node && pb->node.key() == r.meshResource) {
                            built = &pb->node.mapped();
                            key = pb->key;
                            break;
                        }
                }
                if (built == nullptr) {
                    unghosted = true;
                    continue;
                }
                LodGhost g{r, sd, d.layer, now, {}};
                built->liveVarHolds(r.i, g.hold[0], g.hold[1]);
                g.rec.ghost = built;
                g.rec.ghostKey = key;
                g.rec.meshResource = res;
                g.rec.tex1 = ntolive::Tex{};  // its textures' blocks go with it: the last decode stays bound
                g.rec.tex2 = ntolive::Tex{};
                g.rec.dress = BGFX_INVALID_HANDLE;
                g.rec.layoutObj = 0;
                g.rec.rigidPair = -1;
                g.rec.xfadeOut = true;
                lodGhosts.push_back(g);
            }
            lodWatch.erase(lodWatch.begin() + static_cast<std::ptrdiff_t>(w));
        }
        // With nothing to fade out over, the chips arriving this tick come in at once, as with the setting off, rather
        // than over the fog or sky behind the one that went.
        if (unghosted) {
            for (auto a = x.arrivals.begin(); a != x.arrivals.end();) {
                if (a->second != now) {
                    ++a;
                    continue;
                }
                for (SurfaceRecord& q : surfaceRecords)
                    if (static_cast<uint32_t>(q.matBlock) == a->first && q.ghost == nullptr && !q.xfadeOut)
                        q.xfadeT = 0.0f;
                a = x.arrivals.erase(a);
            }
            ::kernel::platform::lodXfadeCount();
        }
        lodGhostTakeover(x);
        for (size_t g = 0; g < lodGhosts.size();) {
            LodGhost& h = lodGhosts[g];
            h.rec.xfadeT = ::kernel::platform::lodXfadeT(h.start);
            if (h.rec.xfadeT <= 0.0f || ghostRenderer(h.rec) == nullptr) {
                lodGhosts.erase(lodGhosts.begin() + static_cast<std::ptrdiff_t>(g));
                continue;
            }
            CamPacket cam = camPacketAt(h.layer);
            if (cam.valid) {
                cam.nearDepth = h.draw.cam.nearDepth;
                surfaceRecords.push_back(h.rec);
                queueSurface(h.layer, static_cast<uint32_t>(surfaceRecords.size() - 1), cam);
                surfaceDraws.back().zBias = h.draw.zBias;
                surfaceDraws.back().fade = h.draw.fade;
            }
            ++g;
        }
    }

    // coop_split_render = full: each half has its own queue,
    // held tick and interpolation state; the other half's is parked here and swapped in by useSlot.
    struct QueueSlot {
        std::vector<LayeredDraw> layeredDraws;
        std::vector<uint64_t> layeredOrder;
        std::vector<SurfaceRecord> surfaceRecords;
        std::vector<SurfaceDraw> surfaceDraws;
        std::vector<ScreenDraw> screenDraws;
        TickState tickStart{};
        bool tickHeld = false;
        size_t tickFaithfulLast = 0;
        RigidInterp rigid;
        SkinInterp skin;
        ClothInterp cloth;
        ParticleInterp particles;
        ShadowInterp shadows;
        std::vector<GcMove> interpMoves;
        // texTransRequest's per-layer request lists (the two arrays texReset clears), so each half's textures
        // are resolved, and uploaded, in that half's own display list (aom_coopResolveOtherHalf).
        std::vector<int32_t> texLists;
    };
    QueueSlot parked;
    int activeSlot = 0;
    void useSlot(int slot) {
        if (slot == activeSlot)
            return;
        std::swap(layeredDraws, parked.layeredDraws);
        std::swap(layeredOrder, parked.layeredOrder);
        std::swap(surfaceRecords, parked.surfaceRecords);
        std::swap(surfaceDraws, parked.surfaceDraws);
        std::swap(screenDraws, parked.screenDraws);
        std::swap(xfSpans, xfSpansParked);
        std::swap(tickStart, parked.tickStart);
        std::swap(tickHeld, parked.tickHeld);
        std::swap(tickFaithfulLast, parked.tickFaithfulLast);
        std::swap(rigid, parked.rigid);
        std::swap(skin, parked.skin);
        std::swap(clothInterp(), parked.cloth);
        std::swap(particles, parked.particles);
        std::swap(shadows, parked.shadows);
        std::swap(interpMoves, parked.interpMoves);
        swapTexLists();
        ::kernel::getGsPath1Backend().swapTickSlot();
        activeSlot = slot;
    }
    void swapTexLists() {
        auto cell = [](uint32_t a) { return *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(a)); };
        const int32_t n = cell(::cell::manager::texSlotCountCell);
        const int32_t a = cell(::cell::manager::texSlotArrayACell), b = cell(::cell::manager::texSlotArrayBCell);
        if (n <= 0 || a == 0 || b == 0)
            return;
        std::vector<int32_t>& t = parked.texLists;
        t.resize(static_cast<size_t>(n) * 2, 0);
        for (int32_t i = 0; i < n; ++i) {
            std::swap(*reinterpret_cast<int32_t*>(static_cast<uintptr_t>(a + i * 4)), t[static_cast<size_t>(i)]);
            std::swap(*reinterpret_cast<int32_t*>(static_cast<uintptr_t>(b + i * 4)), t[static_cast<size_t>(n + i)]);
        }
    }
    // The parked half's request lists, once resolved or dropped.
    void clearParkedTexLists() { std::fill(parked.texLists.begin(), parked.texLists.end(), 0); }
    // A draw being queued goes to the half coop::view().route names; true: to both (the caller also queues it in
    // the parked half).
    bool routeQueue() {
        const ::kernel::platform::coop::ViewState& v = ::kernel::platform::coop::view();
        if (!v.full)
            return false;
        if (v.route < 0)
            return true;
        useSlot(v.route);
        return false;
    }

    // frame_interpolation: rigid draws blended between ticks (rigid_interp_backend.h).
    RigidInterp rigid;
    // frame_interpolation: particle records blended between ticks (particle_interp_backend.h).
    ParticleInterp particles;
    // frame_interpolation: shadow volume batches blended between ticks (shadow_interp_backend.h).
    ShadowInterp shadows;
    void pairRigidDraws() {
        for (const SurfaceRecord& r : surfaceRecords)
            if (r.skinSlot < 0 && r.layoutObj != 0)
                rigid.note(r.layoutObj, r.meshResource, r.mtx);
        for (const ScreenDraw& d : screenDraws)
            if (d.skinSlot < 0 && d.layoutObj != 0)
                rigid.note(d.layoutObj, d.meshResource, d.mtx);
        rigid.pairTick();
        if (rigid.pairs.empty())
            return;
        for (SurfaceRecord& r : surfaceRecords)
            if (r.skinSlot < 0 && r.layoutObj != 0)
                r.rigidPair = rigid.pairOf(r.layoutObj, r.meshResource);
        for (ScreenDraw& d : screenDraws)
            if (d.skinSlot < 0 && d.layoutObj != 0)
                d.rigidPair = rigid.pairOf(d.layoutObj, d.meshResource);
    }
    // frame_interpolation: skinned draws blended between ticks (skin_interp_backend.h), at the rigid
    // draws' alpha and keyed against the same camera ticks.
    SkinInterp skin;
    void pairSkinDraws() {
        for (const SurfaceRecord& r : surfaceRecords)
            if (r.skinned && r.layoutObj != 0)
                if (auto it = findCached(r.meshResource); it != cache.end() && r.i < it->second.surfaceCount())
                    skin.note(r.layoutObj, r.meshResource, r.i, r.skinSlot, it->second.surface(r.i));
        for (const ScreenDraw& d : screenDraws)
            if (d.skinned && d.layoutObj != 0)
                if (auto it = findCached(d.meshResource); it != cache.end() && d.i < it->second.surfaceCount())
                    skin.note(d.layoutObj, d.meshResource, d.i, d.skinSlot, it->second.surface(d.i));
        skin.pairTick(rigid.view, rigid.tick, rigid.prevTick);
        if (skin.pairs.empty())
            return;
        for (SurfaceRecord& r : surfaceRecords)
            if (r.skinned && r.layoutObj != 0)
                r.skinPair = skin.pairOf(r.layoutObj, r.meshResource);
        for (ScreenDraw& d : screenDraws)
            if (d.skinned && d.layoutObj != 0)
                d.skinPair = skin.pairOf(d.layoutObj, d.meshResource);
    }
    // frame_interpolation: this tick's garbage moves, followed once it has paired (interp_gc_follow_backend.h).
    std::vector<GcMove> interpMoves;
    bool replayHeldTick() {
        if (!tickHeld)
            return false;
        submitLayered(true);
        return true;
    }

    void submitLayered(bool replay = false) {
        AOM_HOST_PROF(Layered);
        ModelRenderer::finishAllSkins();
        ::kernel::GsVramBackend& vram = ::kernel::getGsVramBackend();
        ::kernel::GsPath1Backend& path1 = ::kernel::getGsPath1Backend();
        const bool hold = !replay && holdTicks;
        static const bool s_profDiag = std::getenv("AOM_DIAG_TICK_REPLAY") != nullptr;
        profOn = replay && s_profDiag;
        skin.beginFrame();
        if (replay) {
            const uint64_t profT0 = SDL_GetPerformanceCounter();
            vram.restoreTickRegs(tickStart.vram);
            path1.restoreTickRegs(tickStart.path1);
            vuLightRows = tickStart.vuLightRows;
            drawCam = tickStart.drawCam;
            path1.replayingTick = true;
            profRestore += static_cast<double>(SDL_GetPerformanceCounter() - profT0) * 1000.0 /
                           static_cast<double>(SDL_GetPerformanceFrequency());
        } else {
            if (hold) {
                clothInterp().pairTick(frameNo, rigid.requested, rigid.view, rigid.tick, rigid.prevTick);
                particles.pairTick(frameNo, rigid.requested, rigid.view, rigid.tick, rigid.prevTick);
                shadows.pairTick(frameNo, rigid.requested, rigid.view, rigid.tick, rigid.prevTick);
            }
            if (hold && rigid.requested) {
                if (ModelRenderer::keepSkinTick)
                    pairSkinDraws();
                pairRigidDraws();
            }
            gcFollowInterp(interpMoves, rigid.tick, rigid, skin, clothInterp(), shadows);
            if (hold) {
                vram.saveTickRegs(tickStart.vram);
                path1.saveTickRegs(tickStart.path1);
                tickStart.vuLightRows = vuLightRows;
                tickStart.drawCam = drawCam;
                path1.holdingTick = true;
            }
            layeredOrder.clear();
            layeredOrder.reserve(layeredDraws.size());
            // haze_terrain: a faded water plane draws after layer 1's last other model surface, so the far sea
            // it blends over is already there (bgEnd's copy still follows).
            auto isFade = [&](size_t i) {
                return layeredDraws[i].kind == LayeredDraw::kSurface && surfaceDraws[layeredDraws[i].index].fade;
            };
            size_t lastL1 = 0;
            for (size_t i = 0; i < layeredDraws.size(); ++i)
                if (layeredDraws[i].layer == 1 && layeredDraws[i].kind == LayeredDraw::kSurface && !isFade(i))
                    lastL1 = i;
            // A mod water body's mirrored draws go together at their layer's first one, farthest body first
            // (reflectSurface), so each body's view is one run.
            auto reflRank = [&](size_t i) {
                return layeredDraws[i].kind == LayeredDraw::kSurface ? surfaceDraws[layeredDraws[i].index].reflRank
                                                                     : static_cast<int8_t>(-1);
            };
            size_t firstRefl[2] = {SIZE_MAX, SIZE_MAX};
            for (size_t i = 0; i < layeredDraws.size(); ++i)
                if (reflRank(i) >= 0 && (layeredDraws[i].layer == 12 || layeredDraws[i].layer == 13)) {
                    size_t& f = firstRefl[layeredDraws[i].layer - 12];
                    f = std::min(f, i);
                }
            std::array<size_t, 32> lastBand{};
            auto bandStepOf = [&](size_t i) {
                return layeredDraws[i].kind == LayeredDraw::kSurface ? surfaceDraws[layeredDraws[i].index].bandStep
                                                                     : static_cast<uint8_t>(kBandNone);
            };
            auto bandPos = [&](int32_t layer) -> size_t& {
                return lastBand[static_cast<size_t>(bandGroup(layer)) & 31];
            };
            for (size_t i = 0; i < layeredDraws.size(); ++i)
                if (bandStepOf(i) != kBandNone)
                    bandPos(layeredDraws[i].layer) = i;
            bandPos(2) = layeredDraws.size();
            std::vector<std::tuple<uint32_t, uint64_t, uint32_t>>& keyed = layeredKeyed;
            keyed.clear();
            keyed.reserve(layeredDraws.size());
            for (size_t i = 0; i < layeredDraws.size(); ++i) {
                const int8_t rank = reflRank(i);
                const size_t at = rank >= 0 ? firstRefl[layeredDraws[i].layer - 12] : i;
                int32_t layer = layeredDraws[i].layer;
                uint64_t pos = isFade(i) ? ((static_cast<uint64_t>(std::max(i, lastL1)) << 1) | 1u)
                                         : (static_cast<uint64_t>(at) << 1);
                uint64_t sub = static_cast<uint64_t>(rank + 1);
                if (const uint8_t step = bandStepOf(i); step != kBandNone) {
                    pos = (static_cast<uint64_t>(bandPos(layer)) << 1) | 1u;
                    sub = static_cast<uint64_t>(step * 4 + std::clamp(layer, 0, 3));
                    layer = bandGroup(layer) == bandGroup(2) ? 2 : layer;
                }
                keyed.emplace_back(static_cast<uint32_t>(layer) ^ 0x80000000u, (pos << 8) | sub,
                                   static_cast<uint32_t>(i));
            }
            std::sort(keyed.begin(), keyed.end());
            for (const auto& k : keyed)
                layeredOrder.push_back((static_cast<uint64_t>(std::get<0>(k)) << 32) | std::get<2>(k));
        }
        vram.holdTick = hold;
        vram.tickReplay = replay;
        vram.pictureBlended = rigid.alpha < 1.0f;
        vram.beginReplay();
        if (vram.probe.inBetween && rigid.alpha < 1.0f)
            for (const RigidInterp::Pair& pr : rigid.pairs) {
                float a[3];
                for (int i = 0; i < 3; ++i)
                    a[i] = pr.a.t[i] + (pr.b.t[i] - pr.a.t[i]) * std::max(rigid.alpha, 0.0f);
                vram.probeObject(a, pr.b.t);
            }
        ModelRenderer::beginLiveReplay();
        xfadeFor(vram.split().on ? vram.split().player & 1 : 0);
        if (!replay) {
            xfadeQuality(vram.fogOrderCrossfadeFast);
            xfadeDecide(vram.fogOrderCrossfade, vram.fogOrderCrossfadeFrames);
            xfadeSpans(vram.fogOrderCrossfadeFrames);
        }
        size_t sp = 0, spanFirstSeg = 0;
        bool begun = false;
        xfRain.clear();
        path1.layeredOpen = true;
        for (size_t n = 0; n < layeredOrder.size(); ++n) {
            bandEndBefore(layeredDraws[static_cast<uint32_t>(layeredOrder[n])]);
            if (const int64_t layer = static_cast<int32_t>(static_cast<uint32_t>(layeredOrder[n] >> 32) ^ 0x80000000u);
                vram.dumpLayerEnds(layer)) {
                path1.flushOpenDraw();
                vram.dumpLayerAt(layer);
            }
            vram.drawPictureAt(layeredDraws[static_cast<uint32_t>(layeredOrder[n])].layer);
            vram.drawPhotoImageAt(static_cast<uint32_t>(layeredOrder[n]));
            if (sp < xfSpans.size() && n == xfSpans[sp].first) {
                path1.flushOpenDraw();
                ::kernel::GsVramBackend::EnhanceScope scope(vram);
                begun = vram.xfadeBegin(vram.particleHalf && xfParticlesOnly(xfSpans[sp]));
                spanFirstSeg = vram.segs.size();
                xfBlk.on = begun && vram.ptclLayerActive() && vram.ptclBlocksWanted() &&
                           xfBlocksPlan(xfSpans[sp], vram.fogOrderCrossfadeFrames) &&
                           vram.ptclBlocksBegin(xfBlk.blocks);
            }
            const bool mixing = begun && sp < xfSpans.size() && n >= xfSpans[sp].first && n <= xfSpans[sp].last;
            if (mixing && layeredDraws[static_cast<uint32_t>(layeredOrder[n])].rain) {
                xfRain.push_back(n);
                continue;
            }
            if (xfBlk.on && mixing)
                vram.ptclBlockAt(xfBlk.of[n - xfSpans[sp].first]);
            if (profOn) {
                const LayeredDraw& d = layeredDraws[static_cast<uint32_t>(layeredOrder[n])];
                const uint64_t t0 = SDL_GetPerformanceCounter();
                submitDraw(d);
                const double ms = static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1000.0 /
                                  static_cast<double>(SDL_GetPerformanceFrequency());
                profKind[d.kind] += ms;
                if (d.kind == LayeredDraw::kHost)
                    profSrc[d.src] += ms;
            } else {
                submitDraw(layeredDraws[static_cast<uint32_t>(layeredOrder[n])]);
            }
            if (sp < xfSpans.size() && n == xfSpans[sp].last) {
                if (begun) {
                    path1.flushOpenDraw();
                    path1.layeredOpen = false;
                    ::kernel::GsVramBackend::EnhanceScope scope(vram);
                    xfadeMix(xfSpans[sp], vram.fogOrderCrossfadeFrames, vram.segs.size() - spanFirstSeg);
                    path1.layeredOpen = true;
                }
                for (const size_t r : xfRain)
                    submitDraw(layeredDraws[static_cast<uint32_t>(layeredOrder[r])]);
                xfRain.clear();
                xfBlk.on = begun = false;
                ++sp;
            }
        }
        bandEnd();
        path1.flushOpenDraw();
        path1.layeredOpen = false;
        vram.drawPictureAt(INT32_MAX);
        vram.drawPhotoImageAt(SIZE_MAX);
        vram.endReplay();
        ModelRenderer::endLiveReplay();
        vram.tickReplay = false;
        if (replay) {
            // The next tick takes the view budget the tick left, not its replay's.
            vram.faithfulLast = tickFaithfulLast;
            path1.replayingTick = false;
            return;
        }
        tickFaithfulLast = vram.faithfulLast;
        if (hold) {
            tickHeld = true;
        } else {
            keepLastTick();
            layeredDraws.clear();
            surfaceRecords.clear();
            surfaceDraws.clear();
            screenDraws.clear();
        }
        layerRequest.fill(0);
    }

    // ---- PC enhancement: fog order crossfade ----
    // A layer's particle geodisps draw in the order of DispDispObjGroupModel's depth sort. When that
    // order changes, the next frames replay the layer's geodisp draws again in each earlier order
    // still showing, over the picture as it stood before them, and mix the pictures by weight; the
    // new order's share follows a smoothstep over the fade length. A reorder during a fade fades
    // from the mix on screen, so nothing jumps. The sort itself is untouched; a frame outside a fade
    // replays as before. The rain's geodisps (LayeredDraw::rain) take no part: they are left out of the orders and
    // the replays, and those inside a mixing span are drawn once, right after its mix.
    struct XfMix {
        std::vector<uint32_t> order;
        float weight;  // share of the picture at the last reorder
    };
    struct XfLayer {
        std::vector<uint32_t> order;  // the geodisp order last frame
        std::vector<XfMix> from;      // the mix shown at the last reorder (empty: no fade)
        int step = 0;                 // frames since it
        bool mixing = false;          // this frame shows an order other than the current one
    };
    struct XfSpan {
        int32_t layer;
        size_t first, last;  // positions in layeredOrder of the layer's first and last geodisp draw
    };
    // At most this many orders in a mix; an earlier order whose share is under kXfMinShare is not
    // replayed (each replay redraws the layer's span).
    static constexpr size_t kXfMaxMix = 4;
    static constexpr float kXfMinShare = 1.0f / 32.0f;
    // A span replays only from its first to its last geodisp that some showing order draws elsewhere
    // (the common head and tail are drawn once, after the mix). fog_order_crossfade_quality = fast:
    // at most kXfFastReplays earlier orders, none whose share is under kXfFastMinShare.
    static constexpr size_t kXfFastReplays = 1;
    static constexpr float kXfFastMinShare = 1.0f / 8.0f;
    bool xfFast = false;
    float xfMinShare = kXfMinShare;
    size_t xfMaxReplays = kXfMaxMix;
    void xfadeQuality(bool fast) {
        xfFast = fast;
        xfMinShare = fast ? kXfFastMinShare : kXfMinShare;
        xfMaxReplays = fast ? kXfFastReplays : kXfMaxMix;
    }
    std::vector<XfLayer> xfLayers = std::vector<XfLayer>(64);
    // coop split: each player's camera sorts the layers its own way, so each keeps its own last orders.
    std::vector<XfLayer> xfLayersOther = std::vector<XfLayer>(64);
    int xfPlayer = 0;
    void xfadeFor(int player) {
        if (player == xfPlayer)
            return;
        xfPlayer = player;
        xfLayers.swap(xfLayersOther);
    }
    std::vector<XfSpan> xfSpans;
    std::vector<size_t> xfRain;         // the mixing span's rain draws, held until after its mix
    std::vector<XfSpan> xfSpansParked;  // the other half's (useSlot)

    static float xfEase(int step, int frames) {
        const float t = std::min(1.0f, static_cast<float>(step) / static_cast<float>(frames));
        return t * t * (3.0f - 2.0f * t);
    }

    std::vector<uint32_t> geodispOrder(int32_t layer) const {
        std::vector<uint32_t> o;
        for (const LayeredDraw& d : layeredDraws)
            if (d.layer == layer && d.fades() && std::find(o.begin(), o.end(), d.geodisp) == o.end())
                o.push_back(d.geodisp);
        return o;
    }
    // True when the geodisps `a` and `b` share appear in a different relative order.
    static bool reordered(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
        auto in = [](const std::vector<uint32_t>& v, uint32_t x) {
            return std::find(v.begin(), v.end(), x) != v.end();
        };
        size_t i = 0, j = 0;
        for (;; ++i, ++j) {
            while (i < a.size() && !in(b, a[i]))
                ++i;
            while (j < b.size() && !in(a, b[j]))
                ++j;
            if (i == a.size() || j == b.size())
                return (i == a.size()) != (j == b.size());
            if (a[i] != b[j])
                return true;
        }
    }

    void xfadeDecide(bool on, int frames) {
        if (!on) {
            for (XfLayer& x : xfLayers) {
                x.order.clear();
                x.from.clear();
                x.mixing = false;
            }
            return;
        }
        std::vector<std::vector<uint32_t>> now(xfLayers.size());
        for (const LayeredDraw& d : layeredDraws) {
            if (!d.fades() || d.layer < 0 || d.layer >= static_cast<int32_t>(now.size()))
                continue;
            std::vector<uint32_t>& o = now[static_cast<size_t>(d.layer)];
            if (std::find(o.begin(), o.end(), d.geodisp) == o.end())
                o.push_back(d.geodisp);
        }
        for (size_t l = 0; l < now.size(); ++l) {
            XfLayer& x = xfLayers[l];
            if (!x.from.empty())
                ++x.step;
            if (now[l].size() >= 2 && x.order.size() >= 2 && reordered(x.order, now[l])) {
                // Last frame showed the mix at step - 1; it is what the new order fades in over.
                const float e = x.from.empty() ? 1.0f : xfEase(x.step - 1, frames);
                std::vector<XfMix> mix;
                for (const XfMix& m : x.from)
                    xfAdd(mix, m.order, m.weight * (1.0f - e));
                xfAdd(mix, x.order, e);
                std::sort(mix.begin(), mix.end(), [](const XfMix& a, const XfMix& b) { return a.weight > b.weight; });
                while (mix.size() > kXfMaxMix || (!mix.empty() && mix.back().weight < 1.0f / 1024.0f))
                    mix.pop_back();
                float sum = 0.0f;
                for (const XfMix& m : mix)
                    sum += m.weight;
                for (XfMix& m : mix)
                    m.weight /= sum;
                x.from = std::move(mix);
                x.step = 1;
            } else if (!x.from.empty() && x.step >= frames) {
                x.from.clear();
            }
            x.order = std::move(now[l]);
            x.mixing = false;
            for (const XfMix& m : x.from)
                x.mixing = x.mixing || xfShows(m, x, xfEase(x.step, frames));
        }
    }
    bool xfShows(const XfMix& m, const XfLayer& x, float e) const {
        return m.weight * (1.0f - e) >= xfMinShare && reordered(m.order, x.order);
    }
    // `w` of the picture drawn in `order`, merged with an entry drawing the same order.
    static void xfAdd(std::vector<XfMix>& mix, const std::vector<uint32_t>& order, float w) {
        for (XfMix& m : mix)
            if (!reordered(m.order, order)) {
                m.weight += w;
                return;
            }
        mix.push_back({order, w});
    }

    // The spans of the layers mixing this frame, in replay order.
    void xfadeSpans(int frames) {
        xfSpans.clear();
        for (size_t n = 0; n < layeredOrder.size(); ++n) {
            const LayeredDraw& d = layeredDraws[static_cast<uint32_t>(layeredOrder[n])];
            if (!d.fades() || d.layer < 0 || d.layer >= static_cast<int32_t>(xfLayers.size()) ||
                !xfLayers[static_cast<size_t>(d.layer)].mixing)
                continue;
            if (xfSpans.empty() || xfSpans.back().layer != d.layer)
                xfSpans.push_back({d.layer, n, n});
            else
                xfSpans.back().last = n;
        }
        // A model inside the span (a dissolving one in OP2 cut 17) writes Z in the first pass, and the
        // replays run against that depth, so it hides the cards an earlier order drew behind it first and
        // the mixed picture changes the model: such a span shows the new order only.
        xfSpans.erase(std::remove_if(xfSpans.begin(), xfSpans.end(),
                                     [&](const XfSpan& s) {
                                         for (size_t n = s.first; n <= s.last; ++n)
                                             if (layeredDraws[static_cast<uint32_t>(layeredOrder[n])].kind ==
                                                 LayeredDraw::kSurface)
                                                 return true;
                                         return false;
                                     }),
                      xfSpans.end());
        for (XfSpan& s : xfSpans)
            xfadeTrim(s, frames);
    }

    // Every draw of the span is a particle card or a path-1 kick (one that draws ends the particle layer's mix:
    // GsVramBackend::particleFlush).
    bool xfParticlesOnly(const XfSpan& s) const {
        for (size_t n = s.first; n <= s.last; ++n) {
            const LayeredDraw& d = layeredDraws[static_cast<uint32_t>(layeredOrder[n])];
            if (d.kind != LayeredDraw::kHost || (d.src != kSrcParticle && d.src != kSrcPath1))
                return false;
        }
        return true;
    }

    // Each span draw's geodisp: a draw with no geodisp goes with the one after it. The rain's is 0.
    std::vector<uint32_t> xfOwners(const XfSpan& s) const {
        std::vector<uint32_t> owner(s.last - s.first + 1, 0);
        uint32_t next = 0;
        for (size_t n = s.last + 1; n-- > s.first;) {
            const LayeredDraw& d = layeredDraws[static_cast<uint32_t>(layeredOrder[n])];
            if (d.rain)
                continue;
            if (d.geodisp != 0)
                next = d.geodisp;
            owner[n - s.first] = next;
        }
        return owner;
    }

    // The layer's geodisps in the order a replay in `order` draws them: a geodisp of `order` keeps
    // its place there; a new one follows its predecessor.
    std::vector<uint32_t> xfReplaySeq(int32_t layer, const std::vector<uint32_t>& order) const {
        std::vector<std::pair<float, uint32_t>> keyed;
        float prevKey = -1.0f;
        for (uint32_t g : geodispOrder(layer)) {
            const auto it = std::find(order.begin(), order.end(), g);
            const float k = it != order.end() ? static_cast<float>(it - order.begin()) : prevKey + 0.5f;
            prevKey = k;
            keyed.push_back({k, g});
        }
        std::stable_sort(
            keyed.begin(), keyed.end(),
            [](const std::pair<float, uint32_t>& a, const std::pair<float, uint32_t>& b) { return a.first < b.first; });
        std::vector<uint32_t> seq;
        seq.reserve(keyed.size());
        for (const auto& kg : keyed)
            seq.push_back(kg.second);
        return seq;
    }

    // AOM_PTCL_BLOCKS=1 (GsVramBackend::ptclBlocksWanted): a particle span under particle_resolution = half is drawn
    // once. Its geodisps fall into blocks that every order xfadeMix would show draws together, in the same order; each
    // block goes to a buffer of its own and the orders are composed from the blocks (fs_ptclblock).
    struct XfBlocks {
        bool on = false;
        std::vector<int8_t> of;  // each span draw's block
        int8_t seq[::kernel::GsVramBackend::kPtclSlots][::kernel::GsVramBackend::kPtclBufs];
        float share[::kernel::GsVramBackend::kPtclSlots];
        int orders = 0, blocks = 0;
    } xfBlk;
    // The orders and shares are xfadeMix's for this span (its particle-buffer loop with every replay whole).
    bool xfBlocksPlan(const XfSpan& s, int frames) {
        constexpr size_t kOrders = ::kernel::GsVramBackend::kPtclSlots;
        constexpr int kBlocks = ::kernel::GsVramBackend::kPtclBufs;
        const XfLayer& x = xfLayers[static_cast<size_t>(s.layer)];
        const float e = xfEase(x.step, frames);
        const std::vector<uint32_t> owner = xfOwners(s);
        auto drawsIn = [&](uint32_t g) { return std::find(owner.begin(), owner.end(), g) != owner.end(); };
        std::vector<uint32_t> cur;
        for (uint32_t g : geodispOrder(s.layer))
            if (drawsIn(g))
                cur.push_back(g);
        std::vector<std::vector<uint32_t>> seqs{cur};
        float share[kOrders] = {1.0f};
        float shown = e;
        for (const XfMix& m : x.from)
            if (!reordered(m.order, x.order))
                shown += m.weight * (1.0f - e);
        size_t replays = 0;
        for (const XfMix& m : x.from) {
            if (!xfShows(m, x, e))
                continue;
            if (replays++ == xfMaxReplays || seqs.size() == kOrders)
                break;
            const float w = m.weight * (1.0f - e);
            const float a = shown / (shown + w);
            for (size_t i = 0; i < seqs.size(); ++i)
                share[i] *= a;
            share[seqs.size()] = 1.0f - a;
            std::vector<uint32_t> q;
            for (uint32_t g : xfReplaySeq(s.layer, m.order))
                if (drawsIn(g))
                    q.push_back(g);
            seqs.push_back(std::move(q));
            shown += w;
        }
        if (seqs.size() < 2)
            return false;
        auto at = [](const std::vector<uint32_t>& v, uint32_t g) {
            return static_cast<size_t>(std::find(v.begin(), v.end(), g) - v.begin());
        };
        // cur[i] joins cur[i - 1]'s block when every order draws it right after cur[i - 1].
        std::vector<int> blockOf(cur.size());
        int blocks = 0;
        for (size_t i = 0; i < cur.size(); ++i) {
            bool join = i > 0;
            for (const std::vector<uint32_t>& q : seqs)
                join = join && at(q, cur[i]) == at(q, cur[i - 1]) + 1;
            blockOf[i] = join ? blocks - 1 : blocks++;
        }
        if (blocks < 2 || blocks > kBlocks)
            return false;
        // The span draws each block's cards one block after another (else a block's slot would be cleared twice).
        xfBlk.of.assign(owner.size(), 0);
        int prev = 0;
        for (size_t n = 0; n < owner.size(); ++n) {
            if (owner[n] == 0)
                continue;
            const int b = blockOf[at(cur, owner[n])];
            if (b < prev)
                return false;
            xfBlk.of[n] = static_cast<int8_t>(prev = b);
        }
        std::memset(xfBlk.seq, -1, sizeof(xfBlk.seq));
        for (size_t o = 0; o < seqs.size(); ++o) {
            int len = 0;
            for (uint32_t g : seqs[o]) {
                const int b = blockOf[at(cur, g)];
                if (len == 0 || xfBlk.seq[o][len - 1] != b)
                    xfBlk.seq[o][len++] = static_cast<int8_t>(b);
            }
            xfBlk.share[o] = share[o];
        }
        xfBlk.orders = static_cast<int>(seqs.size());
        xfBlk.blocks = blocks;
        return true;
    }

    // Alpha blending is affine in the destination, so geodisps that every replayed order draws at the
    // same place at the head or tail give the same mix drawn once outside it: the span shrinks to the rest.
    void xfadeTrim(XfSpan& s, int frames) {
        const XfLayer& x = xfLayers[static_cast<size_t>(s.layer)];
        const std::vector<uint32_t> cur = geodispOrder(s.layer);
        const float e = xfEase(x.step, frames);
        size_t head = cur.size(), tail = cur.size(), replays = 0;
        for (const XfMix& m : x.from) {
            if (!xfShows(m, x, e))
                continue;
            if (replays++ == xfMaxReplays)
                break;
            const std::vector<uint32_t> seq = xfReplaySeq(s.layer, m.order);
            size_t h = 0;
            while (h < cur.size() && seq[h] == cur[h])
                ++h;
            size_t t = 0;
            while (t + h < cur.size() && seq[cur.size() - 1 - t] == cur[cur.size() - 1 - t])
                ++t;
            head = std::min(head, h);
            tail = std::min(tail, t);
        }
        if (head + tail >= cur.size())
            return;
        const std::vector<uint32_t> owner = xfOwners(s);
        size_t first = s.last + 1, last = s.first;
        for (size_t n = s.first; n <= s.last; ++n) {
            const auto it = std::find(cur.begin(), cur.end(), owner[n - s.first]);
            const size_t i = static_cast<size_t>(it - cur.begin());
            if (it != cur.end() && i >= head && i < cur.size() - tail) {
                first = std::min(first, n);
                last = n;
            }
        }
        if (first <= last) {
            s.first = first;
            s.last = last;
        }
    }

    // The target holds the span in the current order. Each earlier order still showing is replayed
    // over the picture as it stood before the span and mixed with what is shown so far.
    // A replay starts only with room for as many views as the span took in the current order
    // (`spanViews`); one that runs out of room stops, and the picture shown before it is put back.
    void xfadeMix(const XfSpan& s, int frames, size_t spanViews) {
        ::kernel::GsVramBackend& vram = ::kernel::getGsVramBackend();
        const XfLayer& x = xfLayers[static_cast<size_t>(s.layer)];
        const float e = xfEase(x.step, frames);
        float shown = e;
        for (const XfMix& m : x.from)
            if (!reordered(m.order, x.order))
                shown += m.weight * (1.0f - e);
        size_t replays = 0;
        // particle_resolution = half: each order in a particle buffer of its own, mixed there by the same shares.
        if (vram.ptclLayerActive()) {
            if (xfBlk.on && vram.ptclBlocksOn()) {
                vram.ptclBlocksEnd(xfBlk.seq, xfBlk.share, xfBlk.orders);
                return;
            }
            for (const XfMix& m : x.from) {
                if (vram.ptclLayerBroken())
                    break;
                if (!xfShows(m, x, e))
                    continue;
                if (replays++ == xfMaxReplays || !vram.ptclLayerNext())
                    break;
                const float w = m.weight * (1.0f - e);
                const bool whole = xfadeReplay(s, m.order);
                vram.ptclLayerShare(whole ? shown / (shown + w) : 1.0f);
                if (!whole)
                    break;
                shown += w;
            }
            vram.ptclLayerEnd();
            return;
        }
        for (const XfMix& m : x.from) {
            if (!xfShows(m, x, e))
                continue;
            if (replays++ == xfMaxReplays)
                return;
            const float w = m.weight * (1.0f - e);
            if (!vram.xfadeRestore(spanViews + 1))
                return;
            const bool whole = xfadeReplay(s, m.order);
            vram.xfadeComposite(whole ? shown / (shown + w) : 1.0f);
            if (!whole)
                return;
            shown += w;
        }
    }

    // The span again in `order`, into the target. A draw of the span with no geodisp goes with the
    // one after it. False when it stopped short: a draw starts only with room for the views one draw
    // can open (a copy and its view, twice) and the composite after it.
    static constexpr size_t kXfDrawViews = 5;
    bool xfadeReplay(const XfSpan& s, const std::vector<uint32_t>& order) {
        ::kernel::GsVramBackend& vram = ::kernel::getGsVramBackend();
        const size_t first = s.first, last = s.last;
        const std::vector<uint32_t> owner = xfOwners(s);
        for (uint32_t g : xfReplaySeq(s.layer, order))
            for (size_t n = first; n <= last; ++n)
                if (owner[n - first] == g) {
                    if (!vram.enhanceRoom(kXfDrawViews) || vram.ptclLayerBroken())
                        return false;
                    submitDraw(layeredDraws[static_cast<uint32_t>(layeredOrder[n])]);
                }
        return true;
    }

    // Called once per frame just before bgfx::frame(), so the destroys are released by it.
    void endFrame() {
        lodGhostTick();
        submitLayered();
        finishFrame();
    }
    // endFrame after the frame's replays (with full split, both halves').
    void finishFrame() {
        for (CamPacket& c : camPkt)
            c.valid = false;
        if (AOM_DBG_ON(DiagMeshvis))
            mvEndFrame();
        // frame_interpolation: a held tick's replays still find the builds its draws were queued under (a
        // block freed or moved after its draw was queued); they go at the next tick's frameBegin, before
        // any lookup, as they go here with the setting off.
        const bool defer = tickHeld;
        if (defer) {
            heldCleanup = true;
        } else {
            dropFreed();
            ++queueGen;
        }
        ::kernel::platform::terrainFadeEndFrame();
        ::kernel::platform::lodXfadeEndFrame();
        for (const std::shared_ptr<Prefetch>& q : prefetchLimbo)
            dropAhead(*q);
        prefetchLimbo.clear();
        if (!defer)
            movedKept.clear();
        texenh::applyRequestedPack(frameNo);
        if (packGen != texenh::generation()) {
            packGen = texenh::generation();
            for (auto& kv : prefetches)
                dropAhead(*kv.second, false);
            cache.clear();
            clearParked();
            buildKey.clear();
            buildDigest.clear();
            lastDrawn.clear();
            cachedKeys.clear();
        }
        auto freed = [&](int32_t k) {
            return defer && std::find(freedKeys.begin(), freedKeys.end(), k) != freedKeys.end();
        };
        BufferUse held;
        for (const auto& e : cache)
            if (!freed(e.first))
                held += bufferUse(e.second);
        const BufferUse budget = bufferBudget();
        while (held.over(budget)) {
            auto victim = cache.end();
            uint32_t oldest = frameNo;
            for (auto it = cache.begin(); it != cache.end(); ++it) {
                if (freed(it->first))
                    continue;
                auto ld = lastDrawn.find(it->first);
                const uint32_t last = (ld != lastDrawn.end()) ? ld->second : 0u;
                if (last < oldest) {
                    oldest = last;
                    victim = it;
                }
            }
            if (victim == cache.end())
                break;  // everything left was drawn this frame
            held -= bufferUse(victim->second);
            const int32_t vk = victim->first;
            lastDrawn.erase(vk);
            cachedKeys.erase(static_cast<uint32_t>(vk));
            parkBuild(vk);
        }
        static const bool s_hazeDiag = SDL_getenv("AOM_DIAG_HEAP") != nullptr;
        if (s_hazeDiag && frameNo % 300 == 0)
            SDL_Log("[haze-terrain] f=%u surfaces drawn again=%u clip=%.0f", frameNo, hazeDraws,
                    static_cast<double>(hazeClip()));
        hazeDraws = 0;
        standinPlaneYPrev.swap(standinPlaneY);
        standinPlaneY.clear();
        finishAhead();
        ++frameNo;
    }

    uint32_t alphaRefDefault = 0;

    std::unordered_set<uint32_t> hiddenLayoutObjs;
    void setLayoutObjVisible(uint32_t lc, bool visible) {
        if (visible)
            hiddenLayoutObjs.erase(lc);
        else
            hiddenLayoutObjs.insert(lc);
    }

    void init(bgfx::ProgramHandle texProg, bgfx::UniformHandle sampler) {
        texturedProgram = texProg;
        s_texColor = sampler;
        u_vuLight = bgfx::createUniform("u_vuLight", bgfx::UniformType::Vec4, 9);
        u_gsZ = bgfx::createUniform("u_gsZ", bgfx::UniformType::Vec4, 2);
        u_seaFade = bgfx::createUniform("u_seaFade", bgfx::UniformType::Vec4, 2);
        initialized = true;
        bgfx::setViewMode(0, bgfx::ViewMode::Sequential);
        ::kernel::getGsPath1Backend().sink = [this](int32_t layer, std::function<void()> fn) {
            const bool kick = ::kernel::getGsPath1Backend().queuingKick;
            if (queueLayered(layer, std::move(fn)))
                parked.layeredDraws.back().kick = kick;
            layeredDraws.back().kick = kick;
        };
    }

    void shutdown() {
        lodGhosts.clear();   // they hold CLUT variant textures: freed while bgfx is up
        prefetches.clear();  // a finished prefetch owns bgfx handles: free it while bgfx is up
        prefetchLimbo.clear();
        cache.clear();  // ~ModelRenderer -> destroy() runs now, bgfx still up
        clearParked();
        buildKey.clear();
        buildDigest.clear();
        ModelRenderer::destroyDressTextures();
        ModelRenderer::releaseLiveTextures();
        lastDrawn.clear();
        cachedKeys.clear();
        freedKeys.clear();
        initialized = false;
    }

    static int32_t rd32(int32_t ps2addr) {
        return *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(ps2addr)));
    }

    static VuLight readVuLight(int32_t matBlock, int32_t meshResource) {
        VuLight out;
        const DispModelClass* const dm = ::kernel::ps2mem::ps2ptr<DispModelClass>(static_cast<std::uint32_t>(matBlock));
        const uint64_t dispFlags = dm->dispFlags;
        if ((dispFlags >> 2) & 1)
            return out;  // 4006b660: microcode 3, no lit loop
        if (rd32(meshResource + 0x18) & 1)
            return out;  // 4006b6e0: microcode 4/5
        const uint32_t lcm = dm->currentPacket.addr;
        if (lcm < 0x10000u)
            return out;
        const DispModelPacket* const pk = dm->currentPacket.get();
        const uint32_t mtx = pk->nodeMatrices;
        if (mtx < 0x10000u)
            return out;
        const float (&L)[4][4] = pk->lightVector;
        const float (&C)[4][4] = pk->lightColor;
        const float* M = ::kernel::ps2mem::ps2ptr<const float>(mtx);
        for (int i = 0; i < 3; ++i)
            for (int k = 0; k < 4; ++k)
                out.v[i * 4 + k] =
                    L[0][k] * M[i * 4 + 0] + L[1][k] * M[i * 4 + 1] + L[2][k] * M[i * 4 + 2] + L[3][k] * M[i * 4 + 3];
        for (int k = 0; k < 4; ++k)
            out.v[12 + k] = L[3][k];
        for (int k = 0; k < 16; ++k)
            out.v[16 + k] = C[k / 4][k % 4];
        out.v[32] = 1.0f;
        out.v[33] = 1.0f;  // vf30.w; queueModelSurfaces sets the fade
        if (AOM_DBG_ON(LightDiag)) {
            static int s_n = 0;
            if (s_n++ < 64)
                SDL_Log("[vu-light] disp=0x%08x lcm=disp+0x%x mtx=0x%08x L0=(%.3f,%.3f,%.3f,%.3f) "
                        "L3=(%.3f,%.3f,%.3f) C0=(%.3f,%.3f,%.3f) C3=(%.3f,%.3f,%.3f)",
                        static_cast<unsigned>(matBlock), static_cast<unsigned>(lcm - static_cast<uint32_t>(matBlock)),
                        static_cast<unsigned>(mtx), (double)L[0][0], (double)L[0][1], (double)L[0][2], (double)L[0][3],
                        (double)L[3][0], (double)L[3][1], (double)L[3][2], (double)C[0][0], (double)C[0][1],
                        (double)C[0][2], (double)C[3][0], (double)C[3][1], (double)C[3][2]);
        }
        return out;
    }

    static VuLight readVuLightSkinned(int32_t matBlock, int32_t meshResource) {
        VuLight out;
        const DispModelClass* const dm = ::kernel::ps2mem::ps2ptr<DispModelClass>(static_cast<std::uint32_t>(matBlock));
        const uint64_t dispFlags = dm->dispFlags;
        if ((dispFlags >> 2) & 1)
            return out;  // 4006b660: microcode 3, no lit loop
        if ((rd32(meshResource + 0x18) & 1) == 0)
            return out;  // 4006b6e0: not microcode 4/5
        const uint32_t lcm = dm->currentPacket.addr;
        const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
        if (lcm < 0x10000u || reinterpret_cast<uintptr_t>(ctx) < 0x10000u)
            return out;
        const float (&L)[4][4] = dm->currentPacket->lightVector;
        const float (&C)[4][4] = dm->currentPacket->lightColor;
        const float* M = ctx->viewMatrix;
        for (int i = 0; i < 3; ++i) {
            for (int k = 0; k < 3; ++k)
                out.v[i * 4 + k] = L[0][k] * M[i * 4 + 0] + L[1][k] * M[i * 4 + 1] + L[2][k] * M[i * 4 + 2];
            out.v[i * 4 + 3] = 0.0f;
        }
        for (int k = 0; k < 3; ++k)
            out.v[12 + k] = L[3][k];
        out.v[15] = 1.0f;
        for (int k = 0; k < 16; ++k)
            out.v[16 + k] = C[k / 4][k % 4];
        out.v[32] = 1.0f;
        out.v[33] = 1.0f;
        return out;
    }

    static bool hasXffMagic(const uint8_t* p) {
        return p && p[0] == 'x' && p[1] == 'f' && p[2] == 'f' && (p[3] == '\0' || p[3] == '2');
    }
    static bool hasNmoMagic(const uint8_t* p) { return p && p[0] == 'N' && p[1] == 'M' && p[2] == 'O' && p[3] == '\0'; }
    // A module blob fits in EE main RAM; the ending streams an NMO whose header is 4.2 MB into its XFF.
    static constexpr uintptr_t kMaxXffBytes = 32u << 20;
    static const uint8_t* findContainingXff(const uint8_t* nmoHdr) {
        const uintptr_t h = reinterpret_cast<uintptr_t>(nmoHdr);
        uintptr_t a = h & ~uintptr_t(0xf);
        namespace pm = ::kernel::ps2mem;
        const uint32_t h32 = static_cast<uint32_t>(h);
        const uintptr_t regionBase = pm::inModelRes(h32)    ? pm::MODEL_RES_BASE
                                     : pm::inRootArena(h32) ? pm::ARENA_BASE
                                                            : 0x10000;  // the mapped region holding the header
        const uintptr_t lo = (a > kMaxXffBytes + regionBase) ? (a - kMaxXffBytes) : regionBase;
        for (; a >= lo; a -= 0x10) {
            const uint8_t* p = reinterpret_cast<const uint8_t*>(a);
            if (hasXffMagic(p) && xffSectionHolds(p, h32))
                return p;
            if (a < 0x10)
                break;
        }
        return nullptr;
    }

    static uint32_t xffWord(const uint8_t* p, size_t o) {
        uint32_t v;
        std::memcpy(&v, p + o, 4);
        return v;
    }
    static bool xffTableOk(const uint8_t* p) {
        const uint32_t secCount = xffWord(p, 0x40), secBase = xffWord(p, 0x5C);
        return secCount > 0 && secCount <= 64 && secBase >= 0x70 && secBase < (1u << 24);
    }
    // A loaded container's section i (from 1; 0 is the null entry, which holds junk such as
    // 0x3F800000 at +28) has +4 = container + offset (isysGetXffEntryPointPreRelocation). A stray
    // "xff" word ahead of the header cannot pass this.
    static bool xffSectionHolds(const uint8_t* p, uint32_t addr) {
        if (!xffTableOk(p))
            return false;
        const uint32_t base = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
        const uint32_t secCount = xffWord(p, 0x40), secBase = xffWord(p, 0x5C);
        for (uint32_t i = 1; i < secCount; i++) {
            const uint32_t so = secBase + i * 32, at = xffWord(p, so + 4), len = xffWord(p, so + 8);
            if (len != 0 && at == base + xffWord(p, so + 28) && addr >= at && addr - at < len)
                return true;
        }
        return false;
    }

    // XFF total size from the section table (offsets at 0x40 count / 0x5C base; 32B sections,
    // len@+8, dataOff@+28). loadNmo bounds-checks internally; 4 MB if the table is bad. Past 4 MB
    // only the real sections (from 1) count.
    static size_t blobSize(const uint8_t* p) {
        constexpr size_t kBadTable = 4u * 1024 * 1024;
        size_t end = 0x70, real = 0x70;
        if (xffTableOk(p)) {
            const uint32_t secCount = xffWord(p, 0x40), secBase = xffWord(p, 0x5C);
            for (uint32_t i = 0; i < secCount; i++) {
                const uint32_t so = secBase + i * 32;
                const size_t e = static_cast<size_t>(xffWord(p, so + 28)) + xffWord(p, so + 8);
                end = std::max(end, e);
                if (i != 0)
                    real = std::max(real, e);
            }
        }
        if (end <= kBadTable)
            return end;
        return (real > kBadTable && real <= kMaxXffBytes) ? real : kBadTable;
    }

    struct NmoBlob {
        const uint8_t* base = nullptr;
        size_t size = 0;
    };

    static NmoBlob resolveBlob(int32_t meshResource) {
        NmoBlob b;
        if (meshResource == 0)
            return b;
        const uint8_t* p =
            reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(meshResource)));
        if (hasXffMagic(p)) {
            b.base = p;
            b.size = blobSize(p);
            return b;
        }
        // The mesh resource points at the NMO header inside an XFF rodata -> find the container.
        if (hasNmoMagic(p)) {
            if (const uint8_t* xff = findContainingXff(p)) {
                b.base = xff;
                b.size = blobSize(xff);
            }
            return b;  // an NMO header's words are not pointers to its container
        }
        // Fallback: scan the first ~0x40 bytes for a pointer-to-header or an inline header.
        for (int off = 0; off <= 0x40; off += 4) {
            int32_t cand = *reinterpret_cast<const int32_t*>(p + off);
            if (cand >= 0x00010000 && static_cast<uint32_t>(cand) < 0x80000000u) {
                const uint8_t* cp =
                    reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(cand)));
                if (hasXffMagic(cp)) {
                    b.base = cp;
                    b.size = blobSize(cp);
                    return b;
                }
                if (hasNmoMagic(cp)) {
                    const uint8_t* xff = findContainingXff(cp);
                    if (xff) {
                        b.base = xff;
                        b.size = blobSize(xff);
                        return b;
                    }
                }
            }
            if (hasXffMagic(p + off)) {
                b.base = p + off;
                b.size = blobSize(p + off);
                return b;
            }
        }
        return b;
    }

    // The snapshot and content key of a build made at its draw (meshReuseOn).
    struct LiveSnap {
        BuildSpans bs;
        NmoSnapshot snap;
        uint64_t key = 0;
    };
    static bool takeLive(const NmoBlob& blob, LiveSnap& ls) {
        const uint32_t b = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(blob.base));
        if (!buildSpans(b, ls.bs))
            return false;
        ls.snap.take(ls.bs.spans);
        ls.key = contentKey(ls.snap, ls.bs);
        return ls.key != 0;
    }
    // AOM_MESH_REUSE_VERIFY=1 (debug): a parked build taken back is checked against a fresh build of the snapshot
    // that found it: preparedDigest (vertices, indices, decoded texels) and the upscale and pack keys.
    static bool reuseVerifyOn() {
#if AOM_DEBUG_TOOLS
        static const bool s_on = std::getenv("AOM_MESH_REUSE_VERIFY") != nullptr;
        return s_on;
#else
        return false;
#endif
    }
    static uint64_t reuseDigest(const ModelRenderer::Prepared& p) {
        uint64_t h = preparedDigest(p);
        auto mix = [&h](uint64_t v) {
            h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2);
            h *= 0xFF51AFD7ED558CCDull;
        };
        for (const texenh::Pending& t : p.texPack) {
            mix(t.keyed);
            mix(t.key.tex);
            mix(t.key.clut);
            mix(t.key.bits);
            mix(t.upKeyed);
            mix(t.upKey.edges);
        }
        return h;
    }
    // A fresh build of `snap` at `b`, for reuseVerifyOn.
    static uint64_t freshDigest(NmoSnapshot& snap, uint32_t b, size_t size) {
        ModelRenderer::Prepared fresh;
        NmoSnapshot* prev = tl_nmoSnapshot;
        tl_nmoSnapshot = &snap;
        ModelRenderer::prepareFromMemory(nmoHostPtr(b), size, fresh);
        tl_nmoSnapshot = prev;
        return reuseDigest(fresh);
    }

    ModelRenderer* acquire(int32_t meshResource) {
        if (!freedKeys.empty() || !movedFrom.empty())
            dropFreed();
        lastDrawn[meshResource] = frameNo;
        auto it = cache.find(meshResource);
        if (it != cache.end())
            return it->second.loaded() ? &it->second : nullptr;
        NmoBlob blob = resolveBlob(meshResource);
        cachedKeys.insert(static_cast<uint32_t>(meshResource));
        const uint32_t blobAt = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(blob.base));
#if AOM_DEBUG_TOOLS
        const uint64_t tBuild = SDL_GetPerformanceCounter();
        int buildWay = 0;  // 1 prefetched and done, 3 prefetched and still running, 2 built here, 4 a parked build
        uint32_t queuedAt = frameNo, parseUs = 0, texUs = 0;
        size_t texN = 0;
#endif
        std::shared_ptr<Prefetch> p;
        if (blob.base && blob.size) {
            auto pf = prefetches.find(blobAt);
            if (pf != prefetches.end()) {
                p = pf->second;
                prefetches.erase(pf);
            }
        }
        const bool sameBlob = p && p->size == blob.size && p->nmo == reinterpret_cast<const uint32_t*>(blob.base)[4];
#if AOM_DEBUG_TOOLS
        if (p)
            queuedAt = p->frame;
#endif
        if (p && !sameBlob)
            dropAhead(*p);
        std::unique_ptr<LiveSnap> live;  // a build at the draw: its snapshot and key
        if (meshReuseOn() && blob.base && blob.size) {
            const uint64_t tk = SDL_GetPerformanceCounter();
            CacheNode n;
            uint64_t key = 0, digest = 0;
            if (sameBlob) {
                // A parked build of this content is drawn even when the job has built one: it needs no new buffers.
                p->ensureKey();
                key = p->key;
                if (key) {
                    n = unpark(key);
                    digest = unparkedDigest;
                }
            } else if (!p) {
                live = std::make_unique<LiveSnap>();
                if (takeLive(blob, *live)) {
                    key = live->key;
                    n = unpark(key);
                    digest = unparkedDigest;
                }
            }
            if (!n.empty()) {
                if (p)
                    dropAhead(*p);
                n.key() = meshResource;
                n.mapped().dbgTag = meshResource;
                ModelRenderer& mr = cache.insert(std::move(n)).position->second;
                buildKey[meshResource] = key;
                if (digest)
                    buildDigest[meshResource] = digest;
                aom::dbg::hostProfAdd(aom::dbg::HostSec::MeshKey, SDL_GetPerformanceCounter() - tk);
                // The log a rebuild here would make.
                mr.replayFinishLog();
                SDL_Log("[gs-mesh] meshRes=0x%08x blobBase=0x%08x size=0x%zx loaded=%d "
                        "surfaces=%zu verts=%u indices=%u",
                        static_cast<unsigned>(static_cast<uint32_t>(meshResource)), static_cast<unsigned>(blobAt),
                        blob.size, mr.loaded() ? 1 : 0, mr.surfaceCount(), mr.totalVertexCount(), mr.totalIndexCount());
                if (reuseVerifyOn()) {
                    const uint64_t f =
                        p ? freshDigest(p->snap, blobAt, blob.size) : freshDigest(live->snap, blobAt, blob.size);
                    ++reuseVerified;
                    if (f != digest)
                        ++reuseDiffer;
                    SDL_Log("[mesh-reuse-verify] meshRes=0x%08x key=%016llx parked=%016llx fresh=%016llx %s "
                            "(%u checked, %u differ)",
                            static_cast<unsigned>(static_cast<uint32_t>(meshResource)),
                            static_cast<unsigned long long>(key), static_cast<unsigned long long>(digest),
                            static_cast<unsigned long long>(f), f == digest ? "same" : "DIFFERENT", reuseVerified,
                            reuseDiffer);
                }
#if AOM_DEBUG_TOOLS
                buildWay = 4;
                logBuildName(meshResource, buildWay, tBuild, queuedAt, 0, 0, 0, key);
#endif
                return &mr;
            }
            aom::dbg::hostProfAdd(aom::dbg::HostSec::MeshKey, SDL_GetPerformanceCounter() - tk);
        }
        if (sameBlob && !p->ahead.empty() && p->aheadGen == texenh::generation())
            return takeAhead(meshResource, blob, *p);
        if (p)
            dropAhead(*p, false);
        ModelRenderer& mr = cache[meshResource];
        mr.dbgTag = meshResource;  // tag so the load-time UV/alpha dump can be grouped by model
        uint64_t key = 0;
        if (blob.base && blob.size) {
            const int stateAtDraw = p ? p->state.load() : -1;
            const uint64_t tTake = SDL_GetPerformanceCounter();
            ModelRenderer::Prepared* pp = nullptr;
            if (sameBlob)
                pp = p->take();
            if (!pp && sameBlob && p->reuse.load()) {
                // The job found the key parked and built nothing, and the parked build went before this draw.
#if AOM_DEBUG_TOOLS
                ++reuseLost;
#endif
                NmoSnapshot* prev = tl_nmoSnapshot;
                tl_nmoSnapshot = &p->snap;
                if (ModelRenderer::prepareFromMemory(nmoHostPtr(blobAt), blob.size, p->local) && !p->snap.missed)
                    pp = &p->local;
                tl_nmoSnapshot = prev;
            }
            if (p)
                aom::dbg::hostProfAdd(stateAtDraw == Prefetch::Done      ? aom::dbg::HostSec::MeshTakeDone
                                      : stateAtDraw == Prefetch::Running ? aom::dbg::HostSec::MeshTakeRunning
                                                                         : aom::dbg::HostSec::MeshTakeQueued,
                                      SDL_GetPerformanceCounter() - tTake);
            if (pp && pp->packGen != texenh::generation())
                pp = nullptr;
            if (pp) {
#if AOM_DEBUG_TOOLS
                buildWay = stateAtDraw == Prefetch::Done ? 1 : 3;
                parseUs = pp->parseUs;
                texUs = pp->texUs;
                texN = pp->decoded.size();
#endif
                ++prefetchUsed;
                const uint64_t tFinish = SDL_GetPerformanceCounter();
                mr.finishFromMemory(*pp);
                const uint64_t tDone = SDL_GetPerformanceCounter();
                aom::dbg::hostProfAdd(aom::dbg::HostSec::MeshFinish, tDone - tFinish);
                key = p->key;
                if (key && reuseVerifyOn())
                    buildDigest[meshResource] = reuseDigest(*pp);
                if (AOM_DBG_ON(MeshPrefetchVerify)) {
                    ModelRenderer::Prepared fresh;
                    ModelRenderer::prepareFromMemory(blob.base, blob.size, fresh);
                    const uint64_t a = preparedDigest(*pp), b = preparedDigest(fresh);
                    if (a != b)
                        ++prefetchMismatch;
                    const double us = 1e6 / static_cast<double>(SDL_GetPerformanceFrequency());
                    SDL_Log("[mesh-prefetch] meshRes=0x%08x prefetched=%016llx drawtime=%016llx %s "
                            "(used %u, missed %u, mismatched %u) state=%d wait=%.0fus finish=%.0fus",
                            static_cast<unsigned>(static_cast<uint32_t>(meshResource)),
                            static_cast<unsigned long long>(a), static_cast<unsigned long long>(b),
                            a == b ? "same" : "DIFFERENT", prefetchUsed, prefetchMissed, prefetchMismatch, stateAtDraw,
                            static_cast<double>(tFinish - tTake) * us, static_cast<double>(tDone - tFinish) * us);
                }
            } else {
#if AOM_DEBUG_TOOLS
                buildWay = 2;
#endif
                ++prefetchMissed;
                if (AOM_DBG_ON(MeshPrefetchVerify)) {
                    const uint32_t* w =
                        reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(meshResource)));
                    const uint32_t* x = reinterpret_cast<const uint32_t*>(blob.base);
                    SDL_Log("[mesh-prefetch] meshRes=0x%08x blob=0x%08x not prefetched (used %u, missed %u) "
                            "res: %08x %08x %08x %08x %08x %08x %08x %08x %08x blob+0x10=%08x",
                            static_cast<unsigned>(static_cast<uint32_t>(meshResource)),
                            static_cast<unsigned>(reinterpret_cast<uintptr_t>(blob.base)), prefetchUsed, prefetchMissed,
                            w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], x[4]);
                }
                const uint64_t tLoad = SDL_GetPerformanceCounter();
                // With reuse on, the build reads a snapshot, so its key is the key of what it read.
                bool built = false;
                if (meshReuseOn()) {
                    if (!live) {
                        live = std::make_unique<LiveSnap>();
                        takeLive(blob, *live);
                    }
                    if (live->key) {
                        ModelRenderer::Prepared lp;
                        NmoSnapshot* prev = tl_nmoSnapshot;
                        tl_nmoSnapshot = &live->snap;
                        const bool ok = ModelRenderer::prepareFromMemory(nmoHostPtr(blobAt), blob.size, lp);
                        tl_nmoSnapshot = prev;
                        if (ok && !live->snap.missed) {
                            mr.finishFromMemory(lp);
                            key = live->key;
                            if (reuseVerifyOn())
                                buildDigest[meshResource] = reuseDigest(lp);
                            built = true;
#if AOM_DEBUG_TOOLS
                            parseUs = lp.parseUs;
                            texUs = lp.texUs;
                            texN = lp.decoded.size();
#endif
                        }
                    }
                }
                if (!built)
                    mr.loadFromMemory(blob.base, blob.size);
                aom::dbg::hostProfAdd(aom::dbg::HostSec::MeshFinish, SDL_GetPerformanceCounter() - tLoad);
            }
        }
        if (key && meshReuseOn())
            buildKey[meshResource] = key;
        if (!mr.handlesValid()) {
            const bgfx::Stats* st = bgfx::getStats();
            SDL_Log("[gs-mesh] ERROR meshRes=0x%08x surfaces=%zu: bgfx create returned an invalid "
                    "handle (live ib=%u vb=%u tex=%u, cache=%zu models); aborting",
                    static_cast<unsigned>(static_cast<uint32_t>(meshResource)), mr.surfaceCount(),
                    st ? st->numIndexBuffers : 0u, st ? st->numVertexBuffers : 0u, st ? st->numTextures : 0u,
                    cache.size());
            std::abort();
        }
        SDL_Log("[gs-mesh] meshRes=0x%08x blobBase=0x%08x size=0x%zx loaded=%d "
                "surfaces=%zu verts=%u indices=%u",
                static_cast<unsigned>(static_cast<uint32_t>(meshResource)),
                static_cast<unsigned>(blob.base ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(blob.base)) : 0u),
                blob.size, mr.loaded() ? 1 : 0, mr.surfaceCount(), mr.totalVertexCount(), mr.totalIndexCount());
#if AOM_DEBUG_TOOLS
        logBuildName(meshResource, buildWay, tBuild, queuedAt, parseUs, texUs, texN, key);
#endif
        return mr.loaded() ? &mr : nullptr;
    }
    // The draw of a model finishAhead began: what is left of it is made here and its log lines printed.
    ModelRenderer* takeAhead(int32_t meshResource, const NmoBlob& blob, Prefetch& q) {
        const uint64_t tBuild = SDL_GetPerformanceCounter();
#if AOM_DEBUG_TOOLS
        const int way = q.aheadDone ? 5 : 6;
        const uint32_t aheadFrame = q.aheadDone ? q.aheadFrame : frameNo;
#endif
        CacheNode n = std::move(q.ahead);
        q.ahead = CacheNode{};
        q.aheadDone = false;
        int rest = INT_MAX;
        if (n.mapped().finishing())
            n.mapped().finishStep(q.prepared, rest, true);
        n.key() = meshResource;
        n.mapped().dbgTag = meshResource;
        ModelRenderer& mr = cache.insert(std::move(n)).position->second;
        aom::dbg::hostProfAdd(aom::dbg::HostSec::MeshFinish, SDL_GetPerformanceCounter() - tBuild);
        ++prefetchUsed;
        mr.replayFinishLog();
        const uint64_t key = meshReuseOn() ? q.key : 0;
        if (key) {
            buildKey[meshResource] = key;
            if (reuseVerifyOn())
                buildDigest[meshResource] = reuseDigest(q.prepared);
        }
        if (!mr.handlesValid()) {
            const bgfx::Stats* st = bgfx::getStats();
            SDL_Log("[gs-mesh] ERROR meshRes=0x%08x surfaces=%zu: bgfx create returned an invalid "
                    "handle (live ib=%u vb=%u tex=%u, cache=%zu models); aborting",
                    static_cast<unsigned>(static_cast<uint32_t>(meshResource)), mr.surfaceCount(),
                    st ? st->numIndexBuffers : 0u, st ? st->numVertexBuffers : 0u, st ? st->numTextures : 0u,
                    cache.size());
            std::abort();
        }
        SDL_Log("[gs-mesh] meshRes=0x%08x blobBase=0x%08x size=0x%zx loaded=%d "
                "surfaces=%zu verts=%u indices=%u",
                static_cast<unsigned>(static_cast<uint32_t>(meshResource)),
                static_cast<unsigned>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(blob.base))), blob.size,
                mr.loaded() ? 1 : 0, mr.surfaceCount(), mr.totalVertexCount(), mr.totalIndexCount());
#if AOM_DEBUG_TOOLS
        logBuildName(meshResource, way, tBuild, q.frame, q.prepared.parseUs, q.prepared.texUs,
                     q.prepared.decoded.size(), key, aheadFrame);
#endif
        return mr.loaded() ? &mr : nullptr;
    }
#if AOM_DEBUG_TOOLS
    // AOM_MESH_BUILD_NAMES=1: each build's model name, how it was made, its main-thread ms, the frame its prefetch
    // was queued, the build's own parse and texture ms (on whichever threads ran them) and its content key.
    void logBuildName(int32_t meshResource, int way, uint64_t tBuild, uint32_t queuedAt, uint32_t parseUs,
                      uint32_t texUs, size_t texN, uint64_t key, uint32_t aheadFrame = 0) {
        if (!buildNamesOn())
            return;
        const uint32_t name = static_cast<uint32_t>(rd32(meshResource + 0x70));
        SDL_Log("[gs-mesh-name] frame=%u meshRes=0x%08x name=%s way=%s ms=%.2f queued=%u parse=%.1f tex=%.1f ntex=%zu "
                "key=%016llx parked=%zu/%zuMB ahead=%u lost=%u",
                frameNo, static_cast<unsigned>(static_cast<uint32_t>(meshResource)),
                name >= 0x10000u && ::kernel::ps2mem::isMapped(name, 4) ? ::kernel::ps2mem::ps2ptr<const char>(name)
                                                                        : "?",
                way == 1   ? "prefetched"
                : way == 3 ? "prefetch-running"
                : way == 2 ? "at-draw"
                : way == 4 ? "reused"
                : way == 5 ? "made-ahead"
                : way == 6 ? "part-ahead"
                           : "-",
                static_cast<double>(SDL_GetPerformanceCounter() - tBuild) * 1000.0 /
                    static_cast<double>(SDL_GetPerformanceFrequency()),
                queuedAt, parseUs / 1000.0, texUs / 1000.0, texN, static_cast<unsigned long long>(key),
                parkedBuilds.size(), parkedBytes >> 20, aheadFrame, reuseLost);
    }
#endif

    static constexpr uint64_t kFaithfulDrawState =
        BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS |
        BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA, BGFX_STATE_BLEND_ONE,
                                       BGFX_STATE_BLEND_ZERO);

    void modelDisp(int64_t matBlock, int64_t nodeMtx, int32_t layoutObj) {
        ::manager::LayoutClass* const layoutObjObj =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(layoutObj));
        if (!initialized || matBlock == 0 || layoutObj == 0)
            return;
        static const bool s_mv = AOM_DBG_ON(DiagMeshvis);
        // PHASE D: position-driven LOD visibility cull (gamecore::updateTerrainLodByPos decides).
        if (!hiddenLayoutObjs.empty() && hiddenLayoutObjs.count(static_cast<uint32_t>(layoutObj))) {
            if (s_mv)
                mvNote(layoutObj, MvHidden, 0, nullptr, 0);
            return;
        }
        DispModelClass* const dm = ::kernel::ps2mem::ps2ptr<DispModelClass>(static_cast<std::uint32_t>(matBlock));
        int32_t resWrapper = static_cast<int32_t>(dm->model.addr);
        if (resWrapper == 0) {
            if (s_mv)
                mvNote(layoutObj, MvNoRes, 0, nullptr, 0);
            return;
        }
        int32_t meshResource = rd32(resWrapper + 0x20);
        if (meshResource == 0) {
            if (s_mv)
                mvNote(layoutObj, MvNoMesh, 0, nullptr, 0);
            return;
        }
        // terrain_far: a chip fading in past the PS2's reach is drawn once its build is done, or built here after
        // kTerrainFadeDeferMax frames; its fade starts then.
        if (auto& fades = ::kernel::platform::terrainFadeStarts();
            !fades.empty() && cache.find(meshResource) == cache.end()) {
            if (const auto f = fades.find(static_cast<uint32_t>(matBlock)); f != fades.end()) {
                auto& deferred = ::kernel::platform::terrainFadeDeferredSince();
                const uint32_t now = ::kernel::platform::terrainFadeFrame();
                const NmoBlob blob = resolveBlob(meshResource);
                const auto pf = blob.base && blob.size
                                    ? prefetches.find(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(blob.base)))
                                    : prefetches.end();
                if (pf != prefetches.end() && pf->second->state.load() != Prefetch::Done) {
                    f->second = now;
                    if (now - deferred.try_emplace(f->first, now).first->second <
                        ::kernel::platform::kTerrainFadeDeferMax)
                        return;
                }
                deferred.erase(f->first);
            }
        }
        ModelRenderer* mr = acquire(meshResource);
        if (!mr) {
            if (s_mv)
                mvNote(layoutObj, MvNoModel, meshResource, nullptr, 0);
            return;
        }
        // [AOM_DIAG_FRINGE] fringe reaches the GS seam? The fringe.nmo is uniquely 30 verts.
        // Logs whether modelDisp is entered for it (if never -> gated upstream in layoutObjModelDrawType36
        // by matBlock+0x260 & 0x20 set), its world row3 (the drawn position), and the LOD-cull state.
        if (AOM_DBG_ON(DiagFringe) && mr->totalVertexCount() == 30) {
            static int s_fm = 0;
            if (s_fm++ < 300) {
                const float* w =
                    (nodeMtx >= 0x10000)
                        ? reinterpret_cast<const float*>(static_cast<uintptr_t>(static_cast<uint32_t>(nodeMtx)))
                        : nullptr;
                const uint64_t f260 = dm->dispFlags;
                const bool culled =
                    !hiddenLayoutObjs.empty() && hiddenLayoutObjs.count(static_cast<uint32_t>(layoutObj)) != 0;
                std::fprintf(stderr,
                             "[fringe-gs] modelDisp ENTER obj=0x%08x meshRes=0x%08x verts=%d nodeMtx=0x%08x "
                             "row3=(%.3f,%.3f,%.3f) matBlk+0x260=0x%llx (&0x20=%llu &0x40=%llu) culled=%d\n",
                             static_cast<uint32_t>(layoutObj), static_cast<uint32_t>(meshResource),
                             mr->totalVertexCount(), static_cast<uint32_t>(nodeMtx), w ? (double)w[12] : 0.0,
                             w ? (double)w[13] : 0.0, w ? (double)w[14] : 0.0, (unsigned long long)f260,
                             (unsigned long long)(f260 & 0x20), (unsigned long long)(f260 & 0x40), culled ? 1 : 0);
            }
        }
        if (AOM_DBG_ON(DiagSchar) && layoutObj == 0x38015580) {
            static int s_pdrawCalls = 0;
            ++s_pdrawCalls;
            // Log the first few AND a periodic heartbeat so a long soak shows the player
            // keeps drawing (not just the early frames).
            if (s_pdrawCalls <= 3 || (s_pdrawCalls % 50) == 0) {
                int32_t posMtxP = layoutObjObj->nodeMatrices8.addr;
                SDL_Log("[player-draw] PLAYER reaches GS-seam modelDisp #%d: meshRes=0x%08x verts=%d "
                        "surfaces=%d posMtx(lc+0x160)=0x%08x (player_A_LV16 full body)",
                        s_pdrawCalls, static_cast<unsigned>(static_cast<uint32_t>(meshResource)),
                        mr->totalVertexCount(), mr->surfaceCount(),
                        static_cast<unsigned>(static_cast<uint32_t>(posMtxP)));
            }
        }

        // 0x4021C3E8..C400, ahead of the palette below, which reads it as VU1 996.x.
        if ((rd32(meshResource + 0x18) & 1) != 0) {
            const float w = dm->morphWeight;
            float& lcmD0 = dm->currentPacket->shadingParams[0];
            if (!(lcmD0 == w))
                lcmD0 = w;
        }

        int32_t posMtx = layoutObjObj->nodeMatrices8.addr;
        if (AOM_DBG_ON(DiagHeadfk) && posMtx != 0 && mr->totalVertexCount() == 1862) {
            static int s_fkN = 0;
            ++s_fkN;
            static bool s_fkDone = false;
            if (s_fkN >= 40 && !s_fkDone) {
                s_fkDone = true;
                auto rdF = [](uint32_t a) -> float { return *reinterpret_cast<float*>(static_cast<uintptr_t>(a)); };
                const uint32_t cc = static_cast<uint32_t>(layoutObj);
                ::manager::LayoutClass* const ccObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(cc);
                const uint32_t nm = static_cast<uint32_t>(layoutObjObj->nodeMatrices2.addr);  // node matrices
                const uint32_t bw = static_cast<uint32_t>(layoutObjObj->nodeMatrices4.addr);  // bone-world
                const uint32_t md = static_cast<uint32_t>(rd32(layoutObj + 0x354));           // motData/skel
                const uint32_t nodeBase = md ? static_cast<uint32_t>(rd32(static_cast<int32_t>(md + 8))) : 0;
                SDL_Log("[headfk] cc=0x%08x scale(cc+0x90)=(%.4f,%.4f,%.4f) pos(cc+0x40)=(%.4f,%.4f,%.4f)", cc,
                        (double)ccObj->scale[0], (double)ccObj->scale[1], (double)ccObj->scale[2],
                        (double)ccObj->rootPos[0], (double)ccObj->rootPos[1], (double)ccObj->rootPos[2]);
                SDL_Log("[headfk] nodeMat(0x158)=0x%08x boneWorld(0x15c)=0x%08x skel=0x%08x nodeBase=0x%08x", nm, bw,
                        md, nodeBase);
                for (int b = 0; b < 2; ++b) {
                    float nr3[3] = {0, 0, 0}, br3[3] = {0, 0, 0}, np[3] = {0, 0, 0};
                    if (nm)
                        for (int k = 0; k < 3; k++)
                            nr3[k] = layoutObjObj->nodeMatrices2.get()[b].m[3][k];
                    if (bw)
                        for (int k = 0; k < 3; k++)
                            br3[k] = layoutObjObj->nodeMatrices4.get()[b].m[3][k];
                    if (nodeBase)
                        for (int k = 0; k < 3; k++)
                            np[k] = rdF(nodeBase + b * 64 + 0x10 + k * 4);
                    SDL_Log(
                        "[headfk]  bone%d nodePos(+0x10)=(%.5f,%.5f,%.5f) nodeMat.r3=(%.4f,%.4f,%.4f) boneWorld.r3=(%.4f,%.4f,%.4f)",
                        b, (double)np[0], (double)np[1], (double)np[2], (double)nr3[0], (double)nr3[1], (double)nr3[2],
                        (double)br3[0], (double)br3[1], (double)br3[2]);
                }
            }
        }
        if (AOM_DBG_ON(DiagPalette) && posMtx != 0 && mr->totalVertexCount() == 2932) {
            static int s_palLog = 0;
            if (s_palLog < 2) {
                int16_t boneCount = layoutObjObj->nbNodes;
                SDL_Log("[pal] layoutObj=0x%08x meshRes=0x%08x posMtx=0x%08x boneCount(cc+0x1b4)=%d",
                        static_cast<unsigned>(static_cast<uint32_t>(layoutObj)),
                        static_cast<unsigned>(static_cast<uint32_t>(meshResource)),
                        static_cast<unsigned>(static_cast<uint32_t>(posMtx)), (int)boneCount);
                for (int b = 0; b < 32; b++) {
                    const float* m = &layoutObjObj->nodeMatrices8.get()[b].m[0][0];
                    float det = m[0] * (m[5] * m[10] - m[6] * m[9]) - m[1] * (m[4] * m[10] - m[6] * m[8]) +
                                m[2] * (m[4] * m[9] - m[5] * m[8]);
                    float l0 = std::sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
                    float l1 = std::sqrt(m[4] * m[4] + m[5] * m[5] + m[6] * m[6]);
                    float l2 = std::sqrt(m[8] * m[8] + m[9] * m[9] + m[10] * m[10]);
                    const char* flag =
                        (det < 0.5f) ? "  <<BAD(refl/degen)"
                                     : ((l0 < 0.9f || l0 > 1.1f || l1 < 0.9f || l1 > 1.1f || l2 < 0.9f || l2 > 1.1f)
                                            ? "  <<SCALE"
                                            : "");
                    SDL_Log("[pal]  bone%2d det=%.3f |rows|=(%.2f,%.2f,%.2f) trans=(%.2f,%.2f,%.2f)%s", b, (double)det,
                            (double)l0, (double)l1, (double)l2, (double)m[12], (double)m[13], (double)m[14], flag);
                }
                s_palLog++;
            }
        }
        // Only a skinned resource (+0x18 bit 0) draws through +0x160, as DispLayoutObjModel picks its draw type: a
        // solid model's +0x160 array is not kept up and can hold stale heap matrices.
        if (posMtx != 0 && (rd32(meshResource + 0x18) & 1) != 0) {
            const float* mats = &layoutObjObj->nodeMatrices8->m[0][0];
            int realBones = static_cast<int>(layoutObjObj->nbNodes);
            if (realBones <= 0 || realBones > 128)
                realBones = 128;
            if (AOM_DBG_ON(DiagCensus)) {
                static Uint32 s_cT0 = SDL_GetTicks();
                static Uint32 s_cAt =
                    AOM_DBG_PARAM("AOM_DIAG_CENSUS_AT_MS")
                        ? static_cast<Uint32>(std::strtoul(AOM_DBG_PARAM("AOM_DIAG_CENSUS_AT_MS"), nullptr, 10))
                        : 0u;
                const Uint32 dt = SDL_GetTicks() - s_cT0;
                if (dt >= s_cAt && dt < s_cAt + 2500u) {
                    static int s_cn = 0;
                    if (s_cn < 2000) {
                        ++s_cn;
                        std::fprintf(stderr,
                                     "[census] t=%u lc=0x%08x obj=0x%08x meshRes=0x%08x mr=%p verts=%u "
                                     "posMtx=0x%08x nb=%d palRoot=(%.3f,%.3f,%.3f)\n",
                                     dt, static_cast<uint32_t>(layoutObj), static_cast<uint32_t>(layoutObj) - 0x90u,
                                     static_cast<uint32_t>(meshResource), (void*)mr, mr->totalVertexCount(),
                                     static_cast<uint32_t>(posMtx), realBones, (double)mats[12], (double)mats[13],
                                     (double)mats[14]);
                    }
                }
                if (const char* cfEnv = AOM_DBG_PARAM("AOM_DIAG_CENSUS_FULL")) {
                    const uint32_t wantV = static_cast<uint32_t>(std::strtoul(cfEnv, nullptr, 10));
                    static Uint32 s_fT0 = SDL_GetTicks();
                    static Uint32 s_fAt =
                        AOM_DBG_PARAM("AOM_DIAG_CENSUS_AT_MS")
                            ? static_cast<Uint32>(std::strtoul(AOM_DBG_PARAM("AOM_DIAG_CENSUS_AT_MS"), nullptr, 10))
                            : 0u;
                    static Uint32 s_fNext = 0;
                    static int s_fSnap = 0;
                    const Uint32 dtf = SDL_GetTicks() - s_fT0;
                    if (mr->totalVertexCount() == wantV && s_fSnap < 4 && dtf >= s_fAt && dtf >= s_fNext) {
                        s_fNext = dtf + 1500u;
                        ++s_fSnap;
                        auto rdU = [](uint32_t a) -> uint32_t {
                            return *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(a));
                        };
                        auto rdF = [](uint32_t a) -> float {
                            return *reinterpret_cast<float*>(static_cast<uintptr_t>(a));
                        };
                        const uint32_t lc = static_cast<uint32_t>(layoutObj);
                        ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
                        const uint32_t loc = lcObj->nodeMatrices4.addr;
                        const uint32_t xf = rdU(lc + 0x2d4);
                        const float motFrame = rdF(lc + 0x1c8);
                        const uint32_t motNode = rdU(lc + 0x1c0);
                        std::fprintf(stderr,
                                     "[census-full] snap=%d t=%u lc=0x%08x verts=%u nb=%d motNode=0x%08x "
                                     "motFrame=%.4f pal=0x%08x loc=0x%08x xf=0x%08x\n",
                                     s_fSnap, dtf, lc, wantV, realBones, motNode, (double)motFrame,
                                     static_cast<uint32_t>(posMtx), loc, xf);
                        auto dumpArr = [&](const char* tag, uint32_t base) {
                            if (base < 0x10000u)
                                return;
                            for (int b = 0; b < realBones; ++b) {
                                const float* m = reinterpret_cast<const float*>(
                                    static_cast<uintptr_t>(base + static_cast<uint32_t>(b) * 0x40u));
                                std::fprintf(stderr,
                                             "[census-full] %s[%d] %.6f %.6f %.6f %.6f | %.6f %.6f %.6f %.6f | "
                                             "%.6f %.6f %.6f %.6f | %.6f %.6f %.6f %.6f\n",
                                             tag, b, m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8], m[9], m[10],
                                             m[11], m[12], m[13], m[14], m[15]);
                            }
                        };
                        dumpArr("PAL", static_cast<uint32_t>(posMtx));
                        dumpArr("LOC", loc);
                        dumpArr("XF", xf);
                        // per-node quat arrays (post-FK 0x154, pre-FK 0x2e4) for stage isolation
                        const uint32_t q154 = lcObj->nodeQuats.addr, q2e4 = rdU(lc + 0x2e4);
                        auto dumpQ = [&](const char* tag, uint32_t base) {
                            if (base < 0x10000u)
                                return;
                            for (int b = 0; b < realBones; ++b) {
                                const float* q = reinterpret_cast<const float*>(
                                    static_cast<uintptr_t>(base + static_cast<uint32_t>(b) * 0x10u));
                                std::fprintf(stderr, "[census-full] %s[%d] %.6f %.6f %.6f %.6f\n", tag, b, q[0], q[1],
                                             q[2], q[3]);
                            }
                        };
                        dumpQ("Q154", q154);
                        dumpQ("Q2E4", q2e4);
                    }
                }
            }
            const ::manager::CameraContext* const camCtx = ::manager::iosgluGetCameraContext();
            const float* cam = reinterpret_cast<uintptr_t>(camCtx) >= 0x10000u ? camCtx->viewMatrix : nullptr;
            const int skinSlot = mr->beginSkinInstance(frameNo);
            // A surface taking MSCAL entry 30 draws through VU1 programs 5/6 entry 0xF0: position + displacement
            // times 996.x (lcm+0xD0), before the influences.
            std::vector<float> morph, batchAlpha;
            if ((rd32(meshResource + 0x18) & 1) != 0) {
                const int32_t surfBase = rd32(meshResource + 0x50);
                const uint32_t surfCount = static_cast<uint32_t>(rd32(meshResource + 0x54));
                const DispModelPacket* const pk = dm->currentPacket.get();
                const float opacity = modelOpacity(static_cast<int32_t>(matBlock), meshResource);
                const bool isTransparent = !(0.99f < opacity);
                const bool mc3 = modelMc3(static_cast<int32_t>(matBlock));
                for (size_t i = 0; i < mr->surfaceCount(); ++i) {
                    const uint32_t rec = mr->surfaceRecordIndex(i);
                    const int32_t surf = surfBase + static_cast<int32_t>(rec) * 0x120;
                    if (rec >= surfCount || !morphEntry(meshResource, surf))
                        continue;
                    morph.resize(mr->surfaceCount(), 0.0f);
                    morph[i] = pk->shadingParams[0];
                    batchAlpha.resize(mr->surfaceCount(), 1.0f);
                    batchAlpha[i] =
                        layerFade(isTransparent, mc3, modelGetDlLayer(meshResource, surf, isTransparent), opacity);
                }
                if (!morph.empty() && AOM_DBG_ON(DiagMorph)) {
                    static float s_last = -1.0f;
                    const float w = pk->shadingParams[0];
                    if (w != s_last) {
                        s_last = w;
                        SDL_Log("[morph] frame=%u meshRes=0x%08x layout=0x%08x weight=%.4f", frameNo,
                                static_cast<unsigned>(meshResource), static_cast<unsigned>(layoutObj), (double)w);
                    }
                }
            }
            int bones =
                mr->applyWorldPalette(mats, realBones, static_cast<uint32_t>(posMtx), cam, skinSlot,
                                      morph.empty() ? nullptr : &morph, batchAlpha.empty() ? nullptr : &batchAlpha);
            // [AOM_DIAG_PALETTE] NARROW: per-submit bone count for the LV16 body (2932v)
            // so a soak shows whether it KEEPS submitting + picks up the 29-bone deform.
            if (AOM_DBG_ON(DiagPalette) && mr->totalVertexCount() == 2932) {
                static int s_lv16Submit = 0;
                ++s_lv16Submit;
                if (s_lv16Submit <= 40)
                    SDL_Log("[lv16-submit] #%d bones=%d posMtx=0x%08x", s_lv16Submit, bones,
                            static_cast<unsigned>(static_cast<uint32_t>(posMtx)));
            }
            if (bones > 0) {
                static const float kIdent[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
                uint64_t skinState = kFaithfulDrawState;
                VuLight skinLight = readVuLightSkinned(static_cast<int32_t>(matBlock), meshResource);
                if (!importedLightScale.empty())
                    if (const auto s = importedLightScale.find(static_cast<uint32_t>(layoutObj));
                        s != importedLightScale.end())
                        for (int i = 0; i < 12; ++i)
                            skinLight.v[i] /= s->second;
                queueModelSurfaces(*mr, meshResource, static_cast<int32_t>(matBlock), kIdent, skinState, layoutObj,
                                   &skinLight, skinSlot);
                if (s_mv)
                    mvNote(layoutObj, MvSkin, meshResource, mr, static_cast<uint32_t>(posMtx));
                if (AOM_DBG_ON(DiagMeshid) && layoutObj == 0x38015580) {
                    static int s_meshidCalls = 0;
                    ++s_meshidCalls;
                    if (s_meshidCalls <= 6 || (s_meshidCalls % 50) == 0) {
                        uint32_t idx = mr->totalIndexCount();
                        float bmn[3] = {0, 0, 0}, bmx[3] = {0, 0, 0};
                        float smn[3] = {0, 0, 0}, smx[3] = {0, 0, 0};
                        bool hb = mr->getBindBounds(bmn, bmx);
                        bool hs = mr->getBounds(smn, smx);
                        SDL_Log("[meshid] #%d player schar SUBMITTED mesh: meshRes=0x%08x "
                                "verts=%u tris=%u idx=%u surfaces=%zu bones=%d",
                                s_meshidCalls, static_cast<unsigned>(static_cast<uint32_t>(meshResource)),
                                mr->totalVertexCount(), idx / 3u, idx, mr->surfaceCount(), bones);
                        SDL_Log("[meshid]   bind-AABB%s   =(%.3f,%.3f,%.3f)..(%.3f,%.3f,%.3f)", hb ? "" : "(none)",
                                (double)bmn[0], (double)bmn[1], (double)bmn[2], (double)bmx[0], (double)bmx[1],
                                (double)bmx[2]);
                        SDL_Log("[meshid]   submit-AABB%s =(%.3f,%.3f,%.3f)..(%.3f,%.3f,%.3f) (skinned)",
                                hs ? "" : "(none)", (double)smn[0], (double)smn[1], (double)smn[2], (double)smx[0],
                                (double)smx[1], (double)smx[2]);
                    }
                }
                static int s_loggedSkin = 0;
                if (s_loggedSkin < 4) {
                    float mn[3], mx[3];
                    mr->getBounds(mn, mx);
                    SDL_Log("[gs-mesh] modelDisp SKINNED meshRes=0x%08x palette=0x%08x bones=%d "
                            "aabb=(%.1f,%.1f,%.1f)..(%.1f,%.1f,%.1f)",
                            static_cast<unsigned>(static_cast<uint32_t>(meshResource)),
                            static_cast<unsigned>(static_cast<uint32_t>(posMtx)), bones, (double)mn[0], (double)mn[1],
                            (double)mn[2], (double)mx[0], (double)mx[1], (double)mx[2]);
                    s_loggedSkin++;
                }
                if (AOM_DBG_ON(DiagSkincensus)) {
                    static uint32_t s_seen[64];
                    static int s_seenN = 0;
                    static std::int32_t s_epoch = 0;
                    if ((++s_epoch % 2000) == 0)
                        s_seenN = 0;  // re-census periodically
                    const uint32_t mrid = static_cast<uint32_t>(meshResource);
                    bool fresh = true;
                    for (int i = 0; i < s_seenN; ++i)
                        if (s_seen[i] == mrid) {
                            fresh = false;
                            break;
                        }
                    if (fresh && s_seenN < 64) {
                        s_seen[s_seenN++] = mrid;
                        const uint32_t pm = static_cast<uint32_t>(posMtx);
                        float rx = 0.f, ry = 0.f, rz = 0.f;
                        if (pm >= 0x10000u) {
                            const ::kernel::Mat4* const m = layoutObjObj->nodeMatrices8.get();
                            rx = m->m[3][0];
                            ry = m->m[3][1];
                            rz = m->m[3][2];
                        }
                        float mn[3], mx[3];
                        mr->getBounds(mn, mx);
                        SDL_Log("[skincensus] meshRes=0x%08x bones=%d rootRow3=(%.2f,%.2f,%.2f) "
                                "aabb=(%.1f,%.1f,%.1f)..(%.1f,%.1f,%.1f)",
                                mrid, bones, (double)rx, (double)ry, (double)rz, (double)mn[0], (double)mn[1],
                                (double)mn[2], (double)mx[0], (double)mx[1], (double)mx[2]);
                    }
                }
                return;
            }
            // palette rejected (garbage root) -> fall through to the rigid path
        }

        const VuLight vuLight = readVuLight(static_cast<int32_t>(matBlock), meshResource);

        // Rigid: world = node-0 matrix from the caller's *(layout+0x15c) array.
        const uint32_t worldPtr = static_cast<uint32_t>(nodeMtx);
        if (worldPtr == 0) {
            if (s_mv)
                mvNote(layoutObj, MvNoWorld, meshResource, mr, 0);
            return;
        }
        const float* world = reinterpret_cast<const float*>(static_cast<uintptr_t>(worldPtr));
        // [AOM_DIAG_CENSUS] rigid-path census (see skinned twin above).
        if (AOM_DBG_ON(DiagCensus)) {
            static Uint32 s_cT0r = SDL_GetTicks();
            static Uint32 s_cAtr =
                AOM_DBG_PARAM("AOM_DIAG_CENSUS_AT_MS")
                    ? static_cast<Uint32>(std::strtoul(AOM_DBG_PARAM("AOM_DIAG_CENSUS_AT_MS"), nullptr, 10))
                    : 0u;
            const Uint32 dtr = SDL_GetTicks() - s_cT0r;
            if (dtr >= s_cAtr && dtr < s_cAtr + 2500u) {
                static int s_cnr = 0;
                if (s_cnr < 2000) {
                    ++s_cnr;
                    std::fprintf(stderr,
                                 "[census] t=%u lc=0x%08x obj=0x%08x meshRes=0x%08x mr=%p verts=%u "
                                 "RIGID nodeRoot=(%.3f,%.3f,%.3f)\n",
                                 dtr, static_cast<uint32_t>(layoutObj), static_cast<uint32_t>(layoutObj) - 0x90u,
                                 static_cast<uint32_t>(meshResource), (void*)mr, mr->totalVertexCount(),
                                 (double)world[12], (double)world[13], (double)world[14]);
                }
            }
        }
        // Rigid terrain: apply the default alpha-test reference so cutout foliage (the garden
        // tree's leaf cards) discards its transparent texels instead of occluding what's behind.
        uint64_t rigidState = kFaithfulDrawState;
        if (alphaRefDefault != 0)
            rigidState |= BGFX_STATE_ALPHA_REF(static_cast<uint64_t>(alphaRefDefault));
        queueModelSurfaces(*mr, meshResource, static_cast<int32_t>(matBlock), world, rigidState, layoutObj, &vuLight,
                           -1, true);
        if (s_mv)
            mvNote(layoutObj, MvRigid, meshResource, mr, 0, world);
        static const bool s_diag = AOM_DBG_ON(DiagSchar);
        if (s_diag) {
            static int s_logAny = 0, s_logNz = 0, s_nz = 0, s_z = 0;
            const bool nzRow3 = (world[12] != 0.0f) || (world[13] != 0.0f) || (world[14] != 0.0f);
            if (nzRow3)
                ++s_nz;
            else
                ++s_z;
            bool doLog = false;
            if (s_logAny < 4) {
                ++s_logAny;
                doLog = true;
            } else if (nzRow3 && s_logNz < 40) {
                ++s_logNz;
                doLog = true;
            }
            if (doLog) {
                SDL_Log("[gs-mesh] modelDisp submit meshRes=0x%08x submits=%u nodeMtx=0x%08x "
                        "row3=(%.2f,%.2f,%.2f)",
                        static_cast<unsigned>(static_cast<uint32_t>(meshResource)),
                        static_cast<unsigned>(mr->surfaceCount()), worldPtr, (double)world[12], (double)world[13],
                        (double)world[14]);
            }
            if (((s_nz + s_z) % 200) == 0)
                SDL_Log("[gs-mesh] submit row3 tally: %d placed(non-zero) / %d origin(zero)", s_nz, s_z);
        }
    }
};

inline GsMeshBackend& getGsMeshBackend();
inline void gsMeshSetGeodisp(int32_t obj, bool rain) {
    getGsMeshBackend().geodisp = static_cast<uint32_t>(obj);
    getGsMeshBackend().geodispRain = rain;
}
inline GsMeshBackend& getGsMeshBackend() {
    static GsMeshBackend instance;
    return instance;
}

}  // namespace manager
