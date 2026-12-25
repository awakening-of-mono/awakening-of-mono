#pragma once
// Camera interpolation (PC setting frame_interpolation, no PS2 equivalent).
// Each GP pass keys its view's camera (ctx+0x1A0 view, the host projection of the ctx+0x1E0 clip
// matrix); a display frame draws the held tick through a camera blended between the view's previous
// key and its current one: the eye lerped, the rotation slerped, the clip matrix's x and y outputs
// (focal length and centre) lerped and its depth terms kept. A key that may not be blended from the
// one before (a cut) is drawn as it is. The blend is host state only: nothing here writes game memory.
#include <bx/math.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace kernel {

struct CameraKey {
    bool valid = false;
    bool split = false;
    float view[16] = {};
    float proj[16] = {};
    float eye[3] = {};
    std::int64_t t = 0;  // the tick's field on the perf counter
    std::uint32_t tick = 0;
    const char* cut = nullptr;  // why this key is not blended from the one before; nullptr: blended
    float moved = 0.0f, turned = 0.0f;
};

// What the tick's game state says about a cut, read by the runtime after the GP pass.
struct CameraTickSignals {
    std::int32_t resetSw = 0;        // cell::manager::cameraResetSw
    std::int32_t nowLoading = 0;     // KERNEL nowLoadingFlag
    std::int32_t reinitRequest = 0;  // cell::manager::frameBufferReInitRequest, consumed at the next iStart
    std::int32_t displaymode = 0;    // KERNEL displaymode
    std::int32_t lwsParam[10] = {};  // cell::manager::cameraLwsSlots, each slot's paramID
};

struct CameraInterp {
    static constexpr int kViews = 2;  // coop::kLocalPlayers: the split's two halves
    // The thresholds (a choice, tuned on OP1's LWS cuts and the shrine; see the notes): the eye moving
    // more than kCutMove units, the view turning more than kCutTurnDeg degrees or the focal length
    // changing by more than kCutFocal of itself in one tick is a cut.
    static constexpr float kCutMove = 8.0f;
    static constexpr float kCutTurnDeg = 30.0f;
    static constexpr float kCutFocal = 0.15f;
    static constexpr std::int64_t kStallFields = 4;

    CameraKey cur[kViews], prev[kViews];
    int heldView = 0;    // the view the held tick drew
    bool keyed = false;  // the held tick keyed its camera (cleared before each GP pass)
    std::uint32_t tickNo = 0;
    CameraTickSignals last{};
    bool haveLast = false;
    bool lwsChangedLast = false;
    // A submission since the held tick drew through a camera other than the tick's: the GS targets and
    // the display no longer hold the tick's picture, so it is drawn again before the next tick reads them.
    bool offTick = false;
    std::uint32_t framesShown = 0;  // display frames that showed the held tick before this one
    bool snapTick = false;          // the held tick draws at its own camera only (runtime::noteCameraTick)
    int snapLeft = 0;
    std::uint32_t blendedDraws = 0, restores = 0;  // AOM_DIAG_CAMINTERP

    static bool rigid(const float* v, float& det) {
        float m[3][3];
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                m[i][j] = v[i * 4 + j];
        det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
              m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) {
                const float d = m[i][0] * m[j][0] + m[i][1] * m[j][1] + m[i][2] * m[j][2];
                if (!std::isfinite(d) || std::fabs(d - (i == j ? 1.0f : 0.0f)) > 2.0e-3f)
                    return false;
            }
        return v[3] == 0.0f && v[7] == 0.0f && v[11] == 0.0f && v[15] == 1.0f;
    }
    // The rotation of a view whose determinant is `det`, as a proper rotation: column 2 negated when det < 0.
    static void rotation(const float* v, float det, float m[3][3]) {
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                m[i][j] = v[i * 4 + j] * (j == 2 && det < 0.0f ? -1.0f : 1.0f);
    }
    static void quatOf(const float m[3][3], float q[4]) {
        const float tr = m[0][0] + m[1][1] + m[2][2];
        if (tr > 0.0f) {
            const float s = std::sqrt(tr + 1.0f) * 2.0f;
            q[3] = 0.25f * s;
            q[0] = (m[2][1] - m[1][2]) / s;
            q[1] = (m[0][2] - m[2][0]) / s;
            q[2] = (m[1][0] - m[0][1]) / s;
        } else if (m[0][0] > m[1][1] && m[0][0] > m[2][2]) {
            const float s = std::sqrt(1.0f + m[0][0] - m[1][1] - m[2][2]) * 2.0f;
            q[3] = (m[2][1] - m[1][2]) / s;
            q[0] = 0.25f * s;
            q[1] = (m[0][1] + m[1][0]) / s;
            q[2] = (m[0][2] + m[2][0]) / s;
        } else if (m[1][1] > m[2][2]) {
            const float s = std::sqrt(1.0f + m[1][1] - m[0][0] - m[2][2]) * 2.0f;
            q[3] = (m[0][2] - m[2][0]) / s;
            q[0] = (m[0][1] + m[1][0]) / s;
            q[1] = 0.25f * s;
            q[2] = (m[1][2] + m[2][1]) / s;
        } else {
            const float s = std::sqrt(1.0f + m[2][2] - m[0][0] - m[1][1]) * 2.0f;
            q[3] = (m[1][0] - m[0][1]) / s;
            q[0] = (m[0][2] + m[2][0]) / s;
            q[1] = (m[1][2] + m[2][1]) / s;
            q[2] = 0.25f * s;
        }
    }
    static void matOf(const float q[4], float m[3][3]) {
        const float x = q[0], y = q[1], z = q[2], w = q[3];
        m[0][0] = 1.0f - 2.0f * (y * y + z * z);
        m[0][1] = 2.0f * (x * y - z * w);
        m[0][2] = 2.0f * (x * z + y * w);
        m[1][0] = 2.0f * (x * y + z * w);
        m[1][1] = 1.0f - 2.0f * (x * x + z * z);
        m[1][2] = 2.0f * (y * z - x * w);
        m[2][0] = 2.0f * (x * z - y * w);
        m[2][1] = 2.0f * (y * z + x * w);
        m[2][2] = 1.0f - 2.0f * (x * x + y * y);
    }
    static void slerp(const float a[4], const float b0[4], float t, float out[4]) {
        float b[4] = {b0[0], b0[1], b0[2], b0[3]};
        float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
        if (d < 0.0f) {
            d = -d;
            for (float& c : b)
                c = -c;
        }
        float wa = 1.0f - t, wb = t;
        if (d < 0.9995f) {
            const float th = std::acos(std::min(d, 1.0f)), s = std::sin(th);
            wa = std::sin((1.0f - t) * th) / s;
            wb = std::sin(t * th) / s;
        }
        float n = 0.0f;
        for (int i = 0; i < 4; ++i) {
            out[i] = wa * a[i] + wb * b[i];
            n += out[i] * out[i];
        }
        n = 1.0f / std::sqrt(n);
        for (int i = 0; i < 4; ++i)
            out[i] *= n;
    }
    // The eye of a rigid view: p * V = 0.
    static void eyeOf(const float* v, float e[3]) {
        for (int i = 0; i < 3; ++i)
            e[i] = -(v[12] * v[i * 4 + 0] + v[13] * v[i * 4 + 1] + v[14] * v[i * 4 + 2]);
    }
    // The angle between two rigid views' rotations, in degrees.
    static float turnDeg(const float* a, const float* b) {
        float tr = 0.0f;
        for (int i = 0; i < 3; ++i)
            for (int k = 0; k < 3; ++k)
                tr += a[i * 4 + k] * b[i * 4 + k];
        const float c = std::clamp(0.5f * (tr - 1.0f), -1.0f, 1.0f);
        return std::acos(c) * 57.29578f;
    }

    // Keys view `viewIdx`'s camera for the tick just run. `t` is the tick's field, `field` one field.
    void noteTick(int viewIdx, bool split, const float* view, const float* proj, std::int64_t t, std::int64_t field,
                  const CameraTickSignals& sig) {
        viewIdx = std::clamp(viewIdx, 0, kViews - 1);
        heldView = viewIdx;
        keyed = true;
        ++tickNo;
        CameraKey& c = cur[viewIdx];
        prev[viewIdx] = c;
        const CameraKey& p = prev[viewIdx];
        c.valid = true;
        c.split = split;
        std::memcpy(c.view, view, sizeof(c.view));
        std::memcpy(c.proj, proj, sizeof(c.proj));
        eyeOf(view, c.eye);
        c.t = t;
        c.tick = tickNo;
        c.moved = c.turned = 0.0f;
        bool lwsChanged = false;
        if (haveLast)
            for (int i = 0; i < 10; ++i)
                lwsChanged |= sig.lwsParam[i] != last.lwsParam[i];
        float detC = 0.0f, detP = 0.0f;
        const char* cut = nullptr;
        if (!p.valid)
            cut = "first";
        else if (p.split != split)
            cut = "split";
        else if (t - p.t > kStallFields * field || t <= p.t)
            cut = "stall";
        else if (sig.resetSw != 0)
            cut = "resetSw";
        else if (sig.nowLoading != 0 || (haveLast && last.nowLoading != 0))
            cut = "loading";
        else if (haveLast && last.reinitRequest != 0)
            cut = "reinit";
        else if (haveLast && last.displaymode != sig.displaymode)
            cut = "displaymode";
        else if (lwsChanged || lwsChangedLast)
            cut = "lws";
        else if (!rigid(view, detC) || !rigid(p.view, detP) || (detC < 0.0f) != (detP < 0.0f))
            cut = "matrix";
        if (cut == nullptr) {
            c.moved = std::sqrt((c.eye[0] - p.eye[0]) * (c.eye[0] - p.eye[0]) +
                                (c.eye[1] - p.eye[1]) * (c.eye[1] - p.eye[1]) +
                                (c.eye[2] - p.eye[2]) * (c.eye[2] - p.eye[2]));
            c.turned = turnDeg(view, p.view);
            const float fc = std::fabs(proj[0]), fp = std::fabs(p.proj[0]);
            if (!(c.moved <= kCutMove))
                cut = "move";
            else if (!(c.turned <= kCutTurnDeg))
                cut = "turn";
            else if (!(fp > 0.0f) || !(std::fabs(fc / fp - 1.0f) <= kCutFocal))
                cut = "focal";
        }
        c.cut = cut;
        lwsChangedLast = lwsChanged;
        last = sig;
        haveLast = true;
    }

    // The held tick's alpha at perf time `now`: 0 at its field, 1 one key period later.
    float alphaAt(std::int64_t now) const {
        const CameraKey& c = cur[heldView];
        const CameraKey& p = prev[heldView];
        if (!c.valid || c.cut != nullptr || !p.valid || c.t <= p.t)
            return 1.0f;
        return std::clamp(static_cast<float>(now - c.t) / static_cast<float>(c.t - p.t), 0.0f, 1.0f);
    }

    // The held tick's camera at `alpha`. False when it is the tick's own (alpha 1 or a cut).
    bool blend(float alpha, float outView[16], float outProj[16]) const {
        const CameraKey& c = cur[heldView];
        const CameraKey& p = prev[heldView];
        std::memcpy(outView, c.view, 16 * sizeof(float));
        std::memcpy(outProj, c.proj, 16 * sizeof(float));
        if (!keyed || !c.valid || !p.valid || c.cut != nullptr || !(alpha < 1.0f))
            return false;
        alpha = std::max(alpha, 0.0f);
        float detC = 0.0f, detP = 0.0f;
        rigid(c.view, detC);
        rigid(p.view, detP);
        float mc[3][3], mp[3][3], qc[4], qp[4], q[4], m[3][3];
        rotation(c.view, detC, mc);
        rotation(p.view, detP, mp);
        quatOf(mc, qc);
        quatOf(mp, qp);
        slerp(qp, qc, alpha, q);
        matOf(q, m);
        float eye[3];
        for (int i = 0; i < 3; ++i)
            eye[i] = p.eye[i] + (c.eye[i] - p.eye[i]) * alpha;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                outView[i * 4 + j] = m[i][j] * (j == 2 && detC < 0.0f ? -1.0f : 1.0f);
        for (int j = 0; j < 3; ++j)
            outView[12 + j] =
                -(eye[0] * outView[0 * 4 + j] + eye[1] * outView[1 * 4 + j] + eye[2] * outView[2 * 4 + j]);
        // The clip matrix's x and y outputs (columns 0 and 1) carry the focal length and the screen centre;
        // its depth terms stay the tick's, as the camera packets' do.
        for (int r = 0; r < 4; ++r)
            for (int k = 0; k < 2; ++k)
                outProj[r * 4 + k] = p.proj[r * 4 + k] + (c.proj[r * 4 + k] - p.proj[r * 4 + k]) * alpha;
        return true;
    }
};

inline CameraInterp& cameraInterp() {
    static CameraInterp c;
    return c;
}

// The blend runs with frame_interpolation. AOM_INTERP_CAMERA=0 (debug control): it does not, and the display
// frames between ticks repeat the tick.
inline bool cameraInterpEnabled() {
    static const bool s_on = [] {
        const char* v = std::getenv("AOM_INTERP_CAMERA");
        return v == nullptr || std::strcmp(v, "0") != 0;
    }();
    return s_on;
}
// AOM_INTERP_ALPHA=<a> (debug captures): every replay of a held tick blends at a, every GP pass at 1.
inline float cameraInterpForcedAlpha() {
    static const float s_a = [] {
        const char* v = std::getenv("AOM_INTERP_ALPHA");
        if (v == nullptr)
            return -1.0f;
        const float a = std::strtof(v, nullptr);
        return std::isfinite(a) ? std::clamp(a, 0.0f, 1.0f) : -1.0f;
    }();
    return s_a;
}

}  // namespace kernel
