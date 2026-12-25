#pragma once
// Photo mode's image pass, its draw (photo_image_backend.h): included where GsVramBackend is complete (runtime.h).
#include "photo_image_backend.h"

#include <bx/math.h>
#include <SDL.h>

#include <algorithm>
#include <cmath>

#include "../../debug/debug_hooks_backend.h"
#include "../../shaders/embedded_shaders.h"
#include "gs_vram_backend.h"
#include "render_backend.h"

namespace kernel {
namespace photo_image_detail {

struct PhotoImageState {
    bool init = false;
    bgfx::ProgramHandle program = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle sSrc = BGFX_INVALID_HANDLE, uColour = BGFX_INVALID_HANDLE, uBalance = BGFX_INVALID_HANDLE,
                        uRoll = BGFX_INVALID_HANDLE, uSize = BGFX_INVALID_HANDLE, uCrop = BGFX_INVALID_HANDLE,
                        sDepth = BGFX_INVALID_HANDLE, uDof = BGFX_INVALID_HANDLE, uProj = BGFX_INVALID_HANDLE,
                        uNdc = BGFX_INVALID_HANDLE;
    bgfx::FrameBufferHandle copyFb = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle copyTex = BGFX_INVALID_HANDLE;
    uint16_t w = 0, h = 0;
    std::uint32_t frames = 0;
};

inline PhotoImageState& st() {
    static PhotoImageState s;
    return s;
}

// The shown display (its columns past cropX hidden), and the crop of `p.aspect` centred in it on whole pixels.
inline void cropRect(const GsVramBackend& vram, const PhotoImage& p, float out[4]) {
    const float W = static_cast<float>(vram.dispW) - 2.0f * vram.cropX(), H = static_cast<float>(vram.dispH);
    out[0] = out[1] = 0.0f;
    out[2] = out[3] = 1.0f;
    if (p.aspect <= 0.0f || W <= 0.0f || H <= 0.0f)
        return;
    float cw = W, ch = H;
    if (p.aspect > W / H)
        ch = std::round(W / p.aspect);
    else
        cw = std::round(H * p.aspect);
    const float x0 = std::floor((W - cw) * 0.5f), y0 = std::floor((H - ch) * 0.5f);
    out[0] = x0 / W;
    out[1] = y0 / H;
    out[2] = (x0 + cw) / W;
    out[3] = (y0 + ch) / H;
}

// One view of the frame's segment pool, as GsVramBackend::drawPictureAt takes one.
inline bgfx::ViewId takeView(GsVramBackend& vram, uint8_t kind) {
    vram.particleFlush();
    const bgfx::ViewId v = GsVramBackend::segView(vram.segs.size());
    if (v == GsVramBackend::kNoView)
        return v;
    GsVramBackend::Seg cs{};
    cs.id = v;
    cs.target = GsVramBackend::kCopyTarget;
    cs.kind = kind;
    cs.px = static_cast<uint32_t>(vram.dispW) * vram.dispH;
    vram.segs.push_back(cs);
    vram.cur = vram.segs.size() - 1;
    return v;
}

inline void draw(GsVramBackend& vram) {
    PhotoImageState& s = st();
    const PhotoImage& p = photoImage();
    const uint16_t w = vram.dispW, h = vram.dispH;
    if (bgfx::getRendererType() == bgfx::RendererType::Noop || w == 0 || h == 0 || !bgfx::isValid(vram.dispFb) ||
        !bgfx::isValid(vram.dispTex) || vram.copyDraw == nullptr)
        return;
    if (!s.init) {
        s.program = render::createPhotoImageProgram();
        s.sSrc = bgfx::createUniform("s_photoSrc", bgfx::UniformType::Sampler);
        s.uColour = bgfx::createUniform("u_piColour", bgfx::UniformType::Vec4);
        s.uBalance = bgfx::createUniform("u_piBalance", bgfx::UniformType::Vec4);
        s.uRoll = bgfx::createUniform("u_piRoll", bgfx::UniformType::Vec4);
        s.uSize = bgfx::createUniform("u_piSize", bgfx::UniformType::Vec4);
        s.uCrop = bgfx::createUniform("u_piCrop", bgfx::UniformType::Vec4);
        s.sDepth = bgfx::createUniform("s_photoDepth", bgfx::UniformType::Sampler);
        s.uDof = bgfx::createUniform("u_piDof", bgfx::UniformType::Vec4);
        s.uProj = bgfx::createUniform("u_piProj", bgfx::UniformType::Vec4);
        s.uNdc = bgfx::createUniform("u_piNdc", bgfx::UniformType::Vec4);
        s.init = true;
    }
    if (!bgfx::isValid(s.program) || bgfx::getAvailTransientVertexBuffer(6, render::Vertex::layout) < 6)
        return;
    if (s.w != w || s.h != h) {
        if (bgfx::isValid(s.copyFb))
            bgfx::destroy(s.copyFb);
        s.copyTex = bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::RGBA8,
                                          BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
        s.copyFb = bgfx::createFrameBuffer(1, &s.copyTex, true);
        s.w = w;
        s.h = h;
    }
    const bgfx::ViewId vCopy = takeView(vram, aom::dbg::kVkFrameCopy);
    if (vCopy == GsVramBackend::kNoView)
        return;
    vram.drawCopy(vCopy, s.copyFb, w, h, vram.dispTex);
    // Depth of field reads a copy of the display's depth: the pass draws into the display's frame buffer.
    const bgfx::TextureHandle srcDepth = vram.displayDepth();
    const bool dof = p.dof && bgfx::isValid(srcDepth);
    const bgfx::TextureHandle depth = dof ? vram.depthCopy(w, h) : bgfx::TextureHandle(BGFX_INVALID_HANDLE);
    if (dof)
        bgfx::blit(vCopy, depth, 0, 0, srcDepth);
    const bgfx::ViewId v = takeView(vram, aom::dbg::kVkFrameCopy);
    if (v == GsVramBackend::kNoView)
        return;

    // The crop in texture space: the shown display's fractions, past the hidden columns.
    const float crop43 = vram.cropX();
    const float shownW = static_cast<float>(w) - 2.0f * crop43;
    const bool flipV = bgfx::getCaps()->originBottomLeft;
    const float* const c = p.crop;
    const float cropUv[4] = {(crop43 + c[0] * shownW) / w, flipV ? 1.0f - c[3] : c[1], (crop43 + c[2] * shownW) / w,
                             flipV ? 1.0f - c[1] : c[3]};
    // Roll: the zoom that keeps the turned image over the whole crop, never below 1.
    const float a = p.rollDeg * 0.017453292f;
    const float ca = std::cos(a), sa = std::sin(a);
    const float cw = (c[2] - c[0]) * shownW, ch = (c[3] - c[1]) * h;
    const float zoom = std::max({1.0f, (cw * std::fabs(ca) + ch * std::fabs(sa)) / static_cast<float>(w),
                                 (cw * std::fabs(sa) + ch * std::fabs(ca)) / static_cast<float>(h)});
    const float colour[4] = {std::exp2(p.exposureEv), p.contrast, p.saturation, static_cast<float>(p.filter)};
    const float balance[4] = {p.temperature, p.tint, p.vignette, p.grain};
    const float roll[4] = {ca, flipV ? -sa : sa, 1.0f / zoom, static_cast<float>(p.seed % 1024u)};
    const float size[4] = {static_cast<float>(w), static_cast<float>(h), 1.0f / w, 1.0f / h};
    // HOST CHOICE: a full-frame lens (24 mm high) at f/1.4 at
    // the photo camera's field of view. proj[5] = 2F / sensor height, so the aperture is 0.012 proj[5] / 1.4 and the
    // blur radius in pixels is h (proj[5] / 2) aperture / 2 |1/s - 1/d|, at most 2.5% of the height.
    constexpr float kSensorHalf = 0.012f, kFNumber = 1.4f, kMaxRadius = 0.025f;
    const float p5 = std::fabs(vram.proj[5]);
    const float dofTerms[4] = {dof ? 1.0f : 0.0f, h * p5 * p5 * kSensorHalf / (4.0f * kFNumber), p.focusInv,
                               std::max(1.0f, kMaxRadius * h)};
    const float projTerms[4] = {vram.proj[10], vram.proj[11], vram.proj[14], vram.proj[15]};
    const bool hom = bgfx::getCaps()->homogeneousDepth;
    const float ndcTerms[4] = {hom ? 2.0f : 1.0f, hom ? -1.0f : 0.0f, 0.0f, 0.0f};

    bgfx::setViewFrameBuffer(v, vram.dispFb);
    bgfx::setViewRect(v, 0, 0, w, h);
    bgfx::setViewClear(v, BGFX_CLEAR_NONE);
    bgfx::setViewMode(v, bgfx::ViewMode::Sequential);
    float ortho[16];
    bx::mtxOrtho(ortho, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, bgfx::getCaps()->homogeneousDepth);
    bgfx::setViewTransform(v, nullptr, ortho);
    bgfx::TransientVertexBuffer tvb;
    bgfx::allocTransientVertexBuffer(&tvb, 6, render::Vertex::layout);
    render::Vertex* q = reinterpret_cast<render::Vertex*>(tvb.data);
    static const float kXy[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 6; ++i) {
        q[i] = render::Vertex{};
        q[i].x = kXy[i][0];
        q[i].y = kXy[i][1];
        q[i].u = kXy[i][0];
        q[i].v = flipV ? 1.0f - kXy[i][1] : kXy[i][1];
        q[i].color = 0xFFFFFFFFu;
    }
    bgfx::setUniform(s.uColour, colour);
    bgfx::setUniform(s.uBalance, balance);
    bgfx::setUniform(s.uRoll, roll);
    bgfx::setUniform(s.uSize, size);
    bgfx::setUniform(s.uCrop, cropUv);
    bgfx::setUniform(s.uDof, dofTerms);
    bgfx::setUniform(s.uProj, projTerms);
    bgfx::setUniform(s.uNdc, ndcTerms);
    // Unturned, every pixel reads its own texel: point sampling keeps it exact.
    const uint32_t filter = zoom == 1.0f && sa == 0.0f && !dof ? BGFX_SAMPLER_POINT : 0u;
    bgfx::setTexture(0, s.sSrc, s.copyTex, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | filter);
    if (dof)
        bgfx::setTexture(1, s.sDepth, depth, BGFX_SAMPLER_POINT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP);
    bgfx::setVertexBuffer(0, &tvb);
    bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
    AOM_DBG_DRAW(v, BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A, 6);
    bgfx::submit(v, s.program);
    if (s.frames++ % 600 == 0)
        SDL_Log("[photo-image] %ux%u ev %.2f con %.2f sat %.2f temp %.2f tint %.2f filter %d vig %.2f grain %.2f "
                "roll %.1f zoom %.3f crop %.3f %.3f %.3f %.3f dof %d focus %.3f p5 %.3f",
                w, h, static_cast<double>(p.exposureEv), static_cast<double>(p.contrast),
                static_cast<double>(p.saturation), static_cast<double>(p.temperature), static_cast<double>(p.tint),
                p.filter, static_cast<double>(p.vignette), static_cast<double>(p.grain), static_cast<double>(p.rollDeg),
                static_cast<double>(zoom), static_cast<double>(c[0]), static_cast<double>(c[1]),
                static_cast<double>(c[2]), static_cast<double>(c[3]), dof ? 1 : 0,
                p.focusInv > 0.0f ? 1.0 / static_cast<double>(p.focusInv) : -1.0, static_cast<double>(p5));
}

}  // namespace photo_image_detail

inline void photoImageBeginFrame() {
    using namespace photo_image_detail;
    PhotoImage& p = photoImage();
    GsVramBackend& vram = getGsVramBackend();
    p.frame = true;
    cropRect(vram, p, p.crop);
    vram.photoImageDraw = &draw;
    vram.photoImagePending = p.forcePass || !p.passNeutral();
}

inline void photoImageEndFrame() {
    photoImage().frame = false;
    getGsVramBackend().photoImagePending = false;
}

}  // namespace kernel
