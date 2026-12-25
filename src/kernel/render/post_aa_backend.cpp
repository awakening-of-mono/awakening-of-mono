#include "post_aa_backend.h"

#include <bx/math.h>
#include <SDL.h>

#include <algorithm>
#include <atomic>
#include <cstring>

#include "../../debug/debug_hooks_backend.h"
#include "../../shaders/embedded_shaders.h"
#include "../platform/settings_backend.h"
#include "bgfx_debug_backend.h"
#include "render_backend.h"

#include "AreaTex.h"
#include "SearchTex.h"

namespace kernel {
namespace {

// OpenGL (ES) drivers compile a shader's text on bgfx's render thread when bgfx creates it, and one they reject is a
// bgfx fatal there. A pass's programs are on trial from their creation until bgfx has run it: a shader failure in
// that time is taken (the fatal returns; renderer_gl.cpp leaves the program unlinked and skips its draws) and the
// pass stays off. bgfx::frame() waits for the previous frame's render, so the creation has run by the second apply
// after it; the third is the margin.
constexpr int kTrialApplies = 3;
std::atomic<int> g_trials{0}, g_shaderFailures{0};

struct Pass {
    bgfx::ProgramHandle prog[3] = {BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE, BGFX_INVALID_HANDLE};
    int trial = -1;  // -1 not created, > 0 apply calls left on trial, 0 usable
    int failuresAt = 0;
    bool failed = false;
};

struct PostAaState {
    bool init = false;
    Pass fxaa, smaa;  // smaa.prog: edge, weight, blend
    bgfx::UniformHandle uTexel = BGFX_INVALID_HANDLE, uMetrics = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle sColor = BGFX_INVALID_HANDLE, sSmaaColor = BGFX_INVALID_HANDLE, sEdges = BGFX_INVALID_HANDLE,
                        sArea = BGFX_INVALID_HANDLE, sSearch = BGFX_INVALID_HANDLE, sBlend = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle areaTex = BGFX_INVALID_HANDLE, searchTex = BGFX_INVALID_HANDLE;
    uint16_t w = 0, h = 0;
    bgfx::FrameBufferHandle outFb = BGFX_INVALID_HANDLE, edgesFb = BGFX_INVALID_HANDLE, blendFb = BGFX_INVALID_HANDLE;
    // DiagPostaa: per-view GPU time of the passes, from bgfx's profiler.
    std::vector<float> gpuMs[4];
};

PostAaState& st() {
    static PostAaState s;
    return s;
}

constexpr bgfx::ViewId kPresentView = 99;  // GsVramBackend::kPresent
constexpr uint64_t kClampLinear = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;

void createShared(PostAaState& s) {
    s.uTexel = bgfx::createUniform("u_aaTexel", bgfx::UniformType::Vec4);
    s.uMetrics = bgfx::createUniform("u_smaaMetrics", bgfx::UniformType::Vec4);
    s.sColor = bgfx::createUniform("s_aaColor", bgfx::UniformType::Sampler);
    s.sSmaaColor = bgfx::createUniform("s_smaaColor", bgfx::UniformType::Sampler);
    s.sEdges = bgfx::createUniform("s_smaaEdges", bgfx::UniformType::Sampler);
    s.sArea = bgfx::createUniform("s_smaaArea", bgfx::UniformType::Sampler);
    s.sSearch = bgfx::createUniform("s_smaaSearch", bgfx::UniformType::Sampler);
    s.sBlend = bgfx::createUniform("s_smaaBlend", bgfx::UniformType::Sampler);
    s.areaTex = bgfx::createTexture2D(AREATEX_WIDTH, AREATEX_HEIGHT, false, 1, bgfx::TextureFormat::RG8, kClampLinear,
                                      bgfx::makeRef(areaTexBytes, sizeof(areaTexBytes)));
    s.searchTex = bgfx::createTexture2D(SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, false, 1, bgfx::TextureFormat::R8,
                                        kClampLinear, bgfx::makeRef(searchTexBytes, sizeof(searchTexBytes)));
    s.init = true;
}

void createPass(Pass& p, int m) {
    const bgfx::RendererType::Enum r = bgfx::getRendererType();
    const bool gl = r == bgfx::RendererType::OpenGL || r == bgfx::RendererType::OpenGLES;
    if (gl) {
        p.failuresAt = g_shaderFailures.load();
        ++g_trials;
    }
    if (m == PostAa::kFxaa) {
        p.prog[0] = render::createFxaaProgram();
    } else {
        p.prog[0] = render::createSmaaEdgeProgram();
        p.prog[1] = render::createSmaaWeightProgram();
        p.prog[2] = render::createSmaaBlendProgram();
    }
    p.trial = gl ? kTrialApplies : 0;
}

// One apply call of a pass's trial, whether or not the pass draws; at the end it is usable or off for good.
void advanceTrial(Pass& p, int m) {
    if (p.trial <= 0 || --p.trial > 0)
        return;
    --g_trials;
    if (g_shaderFailures.load() == p.failuresAt)
        return;
    p.failed = true;
    for (bgfx::ProgramHandle& h : p.prog)
        if (bgfx::isValid(h)) {
            bgfx::destroy(h);
            h = BGFX_INVALID_HANDLE;
        }
    SDL_Log("[post-aa] %s: a shader did not compile on this renderer, so it stays off", PostAa::settingValue(m));
}

void destroyTargets(PostAaState& s) {
    for (bgfx::FrameBufferHandle* fb : {&s.outFb, &s.edgesFb, &s.blendFb})
        if (bgfx::isValid(*fb)) {
            bgfx::destroy(*fb);
            *fb = BGFX_INVALID_HANDLE;
        }
    s.w = s.h = 0;
}

bgfx::FrameBufferHandle target(uint16_t w, uint16_t h, bgfx::TextureFormat::Enum fmt) {
    return bgfx::createFrameBuffer(w, h, fmt, BGFX_TEXTURE_RT | kClampLinear);
}

// One full-target quad in view `v`: texcoords follow present()'s, so a pass copies 1:1.
bool quad(bgfx::ViewId v, bgfx::FrameBufferHandle fb, uint16_t w, uint16_t h, bool clear, bgfx::ProgramHandle prog) {
    if (bgfx::getAvailTransientVertexBuffer(6, render::Vertex::layout) < 6)
        return false;
    bgfx::setViewFrameBuffer(v, fb);
    bgfx::setViewRect(v, 0, 0, w, h);
    bgfx::setViewClear(v, clear ? BGFX_CLEAR_COLOR : BGFX_CLEAR_NONE, 0, 1.0f, 0);
    bgfx::setViewMode(v, bgfx::ViewMode::Sequential);
    float ortho[16];
    bx::mtxOrtho(ortho, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, bgfx::getCaps()->homogeneousDepth);
    bgfx::setViewTransform(v, nullptr, ortho);
    bgfx::TransientVertexBuffer tvb;
    bgfx::allocTransientVertexBuffer(&tvb, 6, render::Vertex::layout);
    render::Vertex* p = reinterpret_cast<render::Vertex*>(tvb.data);
    const bool flipV = bgfx::getCaps()->originBottomLeft;
    static const float kXy[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 6; ++i) {
        p[i] = render::Vertex{};
        p[i].x = kXy[i][0];
        p[i].y = kXy[i][1];
        p[i].u = kXy[i][0];
        p[i].v = flipV ? 1.0f - kXy[i][1] : kXy[i][1];
        p[i].color = 0xFFFFFFFFu;
    }
    bgfx::setVertexBuffer(0, &tvb);
    bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
    AOM_DBG_DRAW(v, BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A, 6);
    bgfx::submit(v, prog);
    return true;
}

void timing(PostAaState& s, int passes) {
    static bool on = [] {
        if (AOM_DBG_ON(DiagPostaa))
            kernel::setBgfxDebug(BGFX_DEBUG_PROFILER);
        return AOM_DBG_ON(DiagPostaa);
    }();
    if (!on)
        return;
    const bgfx::Stats* stats = bgfx::getStats();
    if (!stats || stats->gpuTimerFreq == 0)
        return;
    const double toMs = 1000.0 / static_cast<double>(stats->gpuTimerFreq);
    for (uint16_t i = 0; i < stats->numViews; ++i) {
        const bgfx::ViewStats& vs = stats->viewStats[i];
        const int k = vs.view == kPresentView ? 3 : vs.view - PostAa::kViewFirst;
        if (k >= 0 && k < 4 && (k == 3 || k < passes))
            s.gpuMs[k].push_back(static_cast<float>((vs.gpuTimeEnd - vs.gpuTimeBegin) * toMs));
    }
    if (s.gpuMs[3].size() < 300)
        return;
    auto median = [](std::vector<float>& v) {
        if (v.empty())
            return 0.0f;
        std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
        return v[v.size() / 2];
    };
    SDL_Log("[post-aa] %s %ux%u gpu ms median of %zu frames: pass1 %.3f pass2 %.3f pass3 %.3f present %.3f",
            PostAa::settingValue(PostAa::mode()), s.w, s.h, s.gpuMs[3].size(), static_cast<double>(median(s.gpuMs[0])),
            static_cast<double>(median(s.gpuMs[1])), static_cast<double>(median(s.gpuMs[2])),
            static_cast<double>(median(s.gpuMs[3])));
    for (std::vector<float>& v : s.gpuMs)
        v.clear();
}

}  // namespace

int& PostAa::mode() {
    static int m = [] {
        const char* v = ::kernel::platform::setting("AOM_ANTIALIASING");
        if (v && SDL_strcasecmp(v, "fxaa") == 0)
            return static_cast<int>(kFxaa);
        if (v && SDL_strcasecmp(v, "smaa") == 0)
            return static_cast<int>(kSmaa);
        return static_cast<int>(kOff);
    }();
    return m;
}

const char* PostAa::settingValue(int m) {
    return m == kFxaa ? "fxaa" : (m == kSmaa ? "smaa" : "");
}

bgfx::TextureHandle PostAa::apply(bgfx::TextureHandle src, uint16_t w, uint16_t h, std::vector<bgfx::ViewId>& order) {
    PostAaState& s = st();
    advanceTrial(s.fxaa, kFxaa);
    advanceTrial(s.smaa, kSmaa);
    int& m = mode();
    // A pass whose shader failed reverts the setting's live value to off; the saved value stays.
    if (m != kOff && (m == kFxaa ? s.fxaa : s.smaa).failed)
        m = kOff;
    if (m == kOff || bgfx::getRendererType() == bgfx::RendererType::Noop || w == 0 || h == 0) {
        if (s.w != 0)
            destroyTargets(s);
        return src;
    }
    if (!s.init)
        createShared(s);
    Pass& pass = m == kFxaa ? s.fxaa : s.smaa;
    if (pass.trial < 0)
        createPass(pass, m);
    if (pass.trial > 0)
        return src;
    if (s.w != w || s.h != h) {
        destroyTargets(s);
        s.w = w;
        s.h = h;
    }
    if (!bgfx::isValid(s.outFb))
        s.outFb = target(w, h, bgfx::TextureFormat::RGBA8);
    const float metrics[4] = {1.0f / w, 1.0f / h, static_cast<float>(w), static_cast<float>(h)};
    const bgfx::ViewId v0 = kViewFirst;
    if (m == kFxaa) {
        if (bgfx::isValid(s.edgesFb)) {
            bgfx::destroy(s.edgesFb);
            bgfx::destroy(s.blendFb);
            s.edgesFb = s.blendFb = BGFX_INVALID_HANDLE;
        }
        bgfx::setUniform(s.uTexel, metrics);
        bgfx::setTexture(0, s.sColor, src, kClampLinear);
        if (!quad(v0, s.outFb, w, h, false, pass.prog[0]))
            return src;
        order.push_back(v0);
        timing(s, 1);
        return bgfx::getTexture(s.outFb);
    }
    if (!bgfx::isValid(s.edgesFb)) {
        s.edgesFb = target(w, h, bgfx::TextureFormat::RG8);
        s.blendFb = target(w, h, bgfx::TextureFormat::RGBA8);
    }
    bgfx::setUniform(s.uMetrics, metrics);
    bgfx::setTexture(0, s.sSmaaColor, src, kClampLinear);
    if (!quad(v0, s.edgesFb, w, h, true, pass.prog[0]))
        return src;
    bgfx::setUniform(s.uMetrics, metrics);
    bgfx::setTexture(0, s.sEdges, bgfx::getTexture(s.edgesFb), kClampLinear);
    bgfx::setTexture(1, s.sArea, s.areaTex, kClampLinear);
    bgfx::setTexture(2, s.sSearch, s.searchTex, kClampLinear);
    if (!quad(v0 + 1, s.blendFb, w, h, true, pass.prog[1]))
        return src;
    bgfx::setUniform(s.uMetrics, metrics);
    bgfx::setTexture(0, s.sSmaaColor, src, kClampLinear);
    bgfx::setTexture(1, s.sBlend, bgfx::getTexture(s.blendFb), kClampLinear);
    if (!quad(v0 + 2, s.outFb, w, h, false, pass.prog[2]))
        return src;
    order.push_back(v0);
    order.push_back(v0 + 1);
    order.push_back(v0 + 2);
    timing(s, 3);
    return bgfx::getTexture(s.outFb);
}

bool PostAa::takeShaderFailure() {
    if (g_trials.load() == 0)
        return false;
    ++g_shaderFailures;
    return true;
}

}  // namespace kernel
