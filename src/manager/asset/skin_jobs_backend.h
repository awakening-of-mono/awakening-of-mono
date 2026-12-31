#pragma once
// ModelRenderer::applyWorldPalette's vertices, skinned beside the game's thread. A job reads the bind pose and its batch's
// own copy of the palette, and writes only its own arrays; what else reads or writes those calls finish() first, and the
// batches' bounds are stored there, in the order of the calls. So no result depends on which thread ran a job, or when.
// AOM_SKIN_THREADS=<n> (measurement): that many threads; 0 skins where it is asked for.
#include <algorithm>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "model_renderer.h"

namespace manager {

class ModelRenderer;
struct SkinBatch;
struct SkinJob {
    const SkinBatch* batch = nullptr;
    const RenderSurface* rs = nullptr;
    size_t surface = 0;
    float morph = 0.0f, batchAlpha = 1.0f;
    SkinnedVertex* out = nullptr;
    // Each null when the surface keeps none: 9 floats a vertex, the second ST set's vertices, the two copies.
    float* env = nullptr;
    uint8_t* pass2 = nullptr;
    SkinnedVertex* fur = nullptr;
    SkinnedVertex* tick = nullptr;
    bool eye = false;
    float lo[3] = {}, hi[3] = {};
    std::vector<float> eyeCen;
};
struct SkinBatch {
    ModelRenderer* owner = nullptr;
    size_t slot = 0;
    int maxBones = 0;
    std::vector<uint8_t> valid;
    std::vector<float> camPal, normalScale;  // normalScale empty: none
    double camInv[16] = {};
    std::vector<SkinJob> jobs;
};

inline void runSkinJob(SkinJob& job) {
    const SkinBatch& b0 = *job.batch;
    const std::vector<MeshVertex>& src = job.rs->srcVerts;
    const size_t count = src.size();
    const int maxBones = b0.maxBones;
    const uint8_t* const valid = b0.valid.data();
    const float* const camPal = b0.camPal.data();
    const float* const normalScale = b0.normalScale.empty() ? nullptr : b0.normalScale.data();
    const double* const camInv = b0.camInv;
    SkinnedVertex* const out = job.out;
    float* const envOut = job.env;
    const float mw = job.morph, ba = job.batchAlpha;
    // Back to world for bgfx, whose view 0 applies Cam (ctx+0x1A0) again: camInv's rows by column pair.
    const __m128d ci01 = _mm_loadu_pd(camInv + 0), ci23 = _mm_loadu_pd(camInv + 2);
    const __m128d ci45 = _mm_loadu_pd(camInv + 4), ci67 = _mm_loadu_pd(camInv + 6);
    const __m128d ci89 = _mm_loadu_pd(camInv + 8), ci1011 = _mm_loadu_pd(camInv + 10);
    const __m128d ci1213 = _mm_loadu_pd(camInv + 12), ci1415 = _mm_loadu_pd(camInv + 14);
    float sLo[3] = {0.0f, 0.0f, 0.0f}, sHi[3] = {0.0f, 0.0f, 0.0f};
    for (size_t i = 0; i < count; i++) {
        const auto& sv = src[i];
        SkinnedVertex& gv = out[i];
        const float ax = mw != 0.0f ? sv.px + sv.dx * mw : sv.px;
        const float ay = mw != 0.0f ? sv.py + sv.dy * mw : sv.py;
        const float az = mw != 0.0f ? sv.pz + sv.dz * mw : sv.pz;
        // Lanes x, y, z hold px += w * (ax * m[0] + ay * m[4] + az * m[8] + m[12]) and the normal's sums, each
        // operation in the scalar order; lane w is unused.
        const __m128 vax = _mm_set1_ps(ax), vay = _mm_set1_ps(ay), vaz = _mm_set1_ps(az);
        const __m128 vnx = _mm_set1_ps(sv.nx), vny = _mm_set1_ps(sv.ny), vnz = _mm_set1_ps(sv.nz);
        __m128 pos = _mm_setzero_ps(), nrm = _mm_setzero_ps();
        for (int k = 0; k < 4; k++) {
            float w = sv.weights[k];
            if (w == 0.0f)
                continue;
            int b = sv.joints[k];
            if (b >= maxBones || !valid[static_cast<size_t>(b)])
                b = 0;
            const float* m = camPal + b * 16;
            const __m128 r0 = _mm_loadu_ps(m), r1 = _mm_loadu_ps(m + 4), r2 = _mm_loadu_ps(m + 8);
            const __m128 t =
                _mm_add_ps(_mm_add_ps(_mm_add_ps(_mm_mul_ps(vax, r0), _mm_mul_ps(vay, r1)), _mm_mul_ps(vaz, r2)),
                           _mm_loadu_ps(m + 12));
            pos = _mm_add_ps(pos, _mm_mul_ps(_mm_set1_ps(w), t));
            const float wn = normalScale ? w * normalScale[b] : w;
            const __m128 tn = _mm_add_ps(_mm_add_ps(_mm_mul_ps(vnx, r0), _mm_mul_ps(vny, r1)), _mm_mul_ps(vnz, r2));
            nrm = _mm_add_ps(nrm, _mm_mul_ps(_mm_set1_ps(wn), tn));
        }
        float pv[4], nv[4];
        _mm_storeu_ps(pv, pos);
        _mm_storeu_ps(nv, nrm);
        const float px = pv[0], py = pv[1], pz = pv[2], nx = nv[0], ny = nv[1], nz = nv[2];
        // In double: ((px * ci[0] + py * ci[4]) + pz * ci[8]) + ci[12] for x and y, and z the same.
        const __m128d dpx = _mm_set1_pd(px), dpy = _mm_set1_pd(py), dpz = _mm_set1_pd(pz);
        const __m128d dnx = _mm_set1_pd(nx), dny = _mm_set1_pd(ny), dnz = _mm_set1_pd(nz);
        float wv[4], gn[4];
        _mm_storeu_ps(
            wv,
            _mm_movelh_ps(_mm_cvtpd_ps(_mm_add_pd(_mm_add_pd(_mm_add_pd(_mm_mul_pd(dpx, ci01), _mm_mul_pd(dpy, ci45)),
                                                             _mm_mul_pd(dpz, ci89)),
                                                  ci1213)),
                          _mm_cvtpd_ps(_mm_add_pd(_mm_add_pd(_mm_add_pd(_mm_mul_pd(dpx, ci23), _mm_mul_pd(dpy, ci67)),
                                                             _mm_mul_pd(dpz, ci1011)),
                                                  ci1415))));
        _mm_storeu_ps(gn,
                      _mm_movelh_ps(_mm_cvtpd_ps(_mm_add_pd(_mm_add_pd(_mm_mul_pd(dnx, ci01), _mm_mul_pd(dny, ci45)),
                                                            _mm_mul_pd(dnz, ci89))),
                                    _mm_cvtpd_ps(_mm_add_pd(_mm_add_pd(_mm_mul_pd(dnx, ci23), _mm_mul_pd(dny, ci67)),
                                                            _mm_mul_pd(dnz, ci1011)))));
        const float wx = wv[0], wy = wv[1], wz = wv[2];
        gv.px = wx;
        gv.py = wy;
        gv.pz = wz;
        gv.nx = gn[0];
        gv.ny = gn[1];
        gv.nz = gn[2];
        if (envOut) {
            float* e = envOut + i * 9;
            e[0] = wx;
            e[1] = wy;
            e[2] = wz;
            e[3] = px;
            e[4] = py;
            e[5] = pz;
            e[6] = nx;
            e[7] = ny;
            e[8] = nz;
        }
        gv.u = sv.u;
        gv.v = sv.v;
        std::memcpy(&gv.rgba, sv.color, 4);
        if (sv.batchFirst && ba != 1.0f)
            reinterpret_cast<uint8_t*>(&gv.rgba)[3] =
                static_cast<uint8_t>(static_cast<float>(sv.color[3]) * ba);  // ftoi0
        gv.lit = sv.lit ? 1.0f : 0.0f;
        const float p[3] = {wx, wy, wz};
        for (int k = 0; k < 3; k++) {
            if (i == 0 || p[k] < sLo[k])
                sLo[k] = p[k];
            if (i == 0 || p[k] > sHi[k])
                sHi[k] = p[k];
        }
    }
    std::copy(sLo, sLo + 3, job.lo);
    std::copy(sHi, sHi + 3, job.hi);
    static_assert(sizeof(SkinnedVertex) % sizeof(float) == 0);
    if (job.eye)
        eyeCentres(*job.rs, &out[0].px, sizeof(SkinnedVertex) / sizeof(float), job.eyeCen);
    const size_t bytes = count * sizeof(SkinnedVertex);
    if (job.pass2) {
        std::memcpy(job.pass2, out, bytes);
        for (size_t i = 0; i < count; ++i) {
            float* const uv = reinterpret_cast<float*>(job.pass2 + i * sizeof(SkinnedVertex)) + 6;
            uv[0] = src[i].u2;
            uv[1] = src[i].v2;
        }
    }
    if (job.fur)
        std::memcpy(job.fur, out, bytes);
    if (job.tick)
        std::memcpy(job.tick, out, bytes);
}

class SkinJobs {
public:
    // Never destroyed: its threads sleep on it until the process ends.
    static SkinJobs& get() {
        static SkinJobs* const s = new SkinJobs;
        return *s;
    }
    // A batch to fill, then post(). It keeps the arrays of an earlier one.
    SkinBatch& next() {
        if (m_used == m_batches.size())
            m_batches.push_back(std::make_unique<SkinBatch>());
        SkinBatch& b = *m_batches[m_used++];
        b.jobs.clear();
        return b;
    }
    void post(SkinBatch& b) {
        // Below this many vertices a thread's waking costs more than it saves: the jobs wait for the next batch.
        constexpr size_t kWake = 512;
        if (m_threads == 0) {
            for (SkinJob& j : b.jobs)
                runSkinJob(j);
            return;
        }
        size_t vertices = 0;
        {
            std::lock_guard<std::mutex> lk(m_mutex);
            for (SkinJob& j : b.jobs)
                m_queue.push_back(&j);
            for (size_t i = m_next; i < m_queue.size() && vertices < kWake; ++i)
                vertices += m_queue[i]->rs->srcVerts.size();
        }
        if (vertices >= kWake)
            m_work.notify_all();
    }
    // Every posted job is done, by this thread where no other took it, and every batch's results are stored.
    void finish();

private:
    SkinJobs() {
        const int hw = static_cast<int>(std::thread::hardware_concurrency());
        const char* const v = std::getenv("AOM_SKIN_THREADS");
        // The game's and the render thread keep theirs.
        m_threads = v ? std::clamp(std::atoi(v), 0, 16) : std::clamp(hw - 2, 0, 3);
        for (int i = 0; i < m_threads; ++i)
            std::thread([this] { work(); }).detach();
    }
    SkinJob* take() { return m_next < m_queue.size() ? m_queue[m_next++] : nullptr; }
    void work() {
        std::unique_lock<std::mutex> lk(m_mutex);
        for (;;) {
            m_work.wait(lk, [this] { return m_next < m_queue.size(); });
            SkinJob* const j = take();
            ++m_running;
            lk.unlock();
            runSkinJob(*j);
            lk.lock();
            if (--m_running == 0)
                m_idle.notify_one();
        }
    }

    std::vector<std::unique_ptr<SkinBatch>> m_batches;  // the game's thread only
    size_t m_used = 0;
    int m_threads = 0;
    std::mutex m_mutex;
    std::condition_variable m_work, m_idle;
    std::vector<SkinJob*> m_queue;  // from here on under m_mutex
    size_t m_next = 0;
    int m_running = 0;
};

}  // namespace manager
