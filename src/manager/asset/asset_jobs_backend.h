#pragma once
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdlib>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include <SDL.h>

namespace manager {

// Set on the background workers: a build they run keeps to its own thread, so a stage's worth of
// queued builds does not spawn a pool per model.
inline thread_local bool tl_assetJobsSerial = false;

template <typename Fn> inline void runParallelJobs(size_t count, bool serial, Fn&& fn) {
    const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
    const size_t workers = (serial || tl_assetJobsSerial) ? 1 : std::min<size_t>(count, hw);
    if (workers <= 1) {
        for (size_t k = 0; k < count; ++k)
            fn(k);
        return;
    }
    std::atomic<size_t> next{0};
    auto drain = [&] {
        for (size_t k = next.fetch_add(1); k < count; k = next.fetch_add(1))
            fn(k);
    };
    std::vector<std::thread> pool;
    pool.reserve(workers - 1);
    for (size_t w = 1; w < workers; ++w)
        pool.emplace_back(drain);
    drain();
    for (std::thread& t : pool)
        t.join();
}

// A FIFO of builds started ahead of their first draw (GsMeshBackend::prefetchModel), run on
// hardware_concurrency / 4 threads at low priority, so a stage load's burst of builds cannot
// take the cores the game thread and the render thread need to hold the frame.
class BackgroundAssetJobs {
public:
    BackgroundAssetJobs() {
        const unsigned n = std::max(2u, std::thread::hardware_concurrency() / 4);
        for (unsigned i = 0; i < n; ++i)
            m_threads.emplace_back([this] {
                SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
                tl_assetJobsSerial = true;
                for (;;) {
                    std::function<void()> job;
                    {
                        std::unique_lock<std::mutex> lk(m_mutex);
                        m_cv.wait(lk, [this] { return m_stop || !m_queue.empty(); });
                        if (m_stop)
                            return;
                        job = std::move(m_queue.front());
                        m_queue.pop_front();
                    }
                    job();
                }
            });
    }
    ~BackgroundAssetJobs() {
        {
            std::lock_guard<std::mutex> lk(m_mutex);
            m_stop = true;
            m_queue.clear();
        }
        m_cv.notify_all();
        for (std::thread& t : m_threads)
            t.join();
    }
    void post(std::function<void()> job) {
        {
            std::lock_guard<std::mutex> lk(m_mutex);
            m_queue.push_back(std::move(job));
        }
        m_cv.notify_one();
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::deque<std::function<void()>> m_queue;
    std::vector<std::thread> m_threads;
    bool m_stop = false;
};

inline BackgroundAssetJobs& backgroundAssetJobs() {
    static BackgroundAssetJobs jobs;
    return jobs;
}

// AOM_TEX_JOBS=0: a model build decodes and upscales its textures on its own thread (runParallelJobs), and the builds
// started ahead of their draw run one a thread on backgroundAssetJobs. On: every texture of a build is a job of the
// shared pool (TexJobs), so a large model's textures are spread over the cores, and the thread that runs a build or
// waits for it takes its jobs too.
inline bool texJobsOn() {
    static const bool s_on = [] {
        const char* v = std::getenv("AOM_TEX_JOBS");
        return !(v && v[0] == '0');
    }();
    return s_on;
}

// `count` jobs taken one at a time by whichever threads call runOne; `onDone` runs on the thread that ends the last.
class JobGroup {
public:
    JobGroup(size_t count, std::function<void(size_t)> fn, std::function<void()> onDone = nullptr)
        : m_count(count), m_fn(std::move(fn)), m_onDone(std::move(onDone)) {}
    // Runs one job no thread has taken; false when every job is taken.
    bool runOne() {
        const size_t k = m_next.fetch_add(1);
        if (k >= m_count)
            return false;
        m_fn(k);
        if (m_done.fetch_add(1) + 1 == m_count) {
            if (m_onDone)
                m_onDone();
            std::lock_guard<std::mutex> lk(m_mutex);
            m_cv.notify_all();
        }
        return true;
    }
    // Takes jobs until none is left, then waits for the ones other threads took.
    void finish() {
        while (runOne()) {
        }
        std::unique_lock<std::mutex> lk(m_mutex);
        m_cv.wait(lk, [this] { return m_done.load() == m_count; });
    }

private:
    const size_t m_count;
    std::function<void(size_t)> m_fn;
    std::function<void()> m_onDone;
    std::atomic<size_t> m_next{0}, m_done{0};
    std::mutex m_mutex;
    std::condition_variable m_cv;
};

// hardware_concurrency - 2 threads (the game and render threads keep theirs) at low priority. They take texture
// jobs, the oldest group first, before they start another build.
class TexJobs {
public:
    TexJobs() {
        const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
        const unsigned n = hw > 3 ? hw - 2 : 1;
        for (unsigned i = 0; i < n; ++i)
            m_threads.emplace_back([this] {
                SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
                tl_assetJobsSerial = true;
                for (;;) {
                    std::shared_ptr<JobGroup> g;
                    std::deque<std::shared_ptr<JobGroup>>* q = nullptr;
                    {
                        std::unique_lock<std::mutex> lk(m_mutex);
                        m_cv.wait(lk, [this] { return m_stop || !m_tex.empty() || !m_builds.empty(); });
                        if (m_stop)
                            return;
                        q = !m_tex.empty() ? &m_tex : &m_builds;
                        g = q->front();
                    }
                    if (!g->runOne()) {
                        std::lock_guard<std::mutex> lk(m_mutex);
                        if (!q->empty() && q->front() == g)
                            q->pop_front();
                    }
                }
            });
    }
    ~TexJobs() {
        {
            std::lock_guard<std::mutex> lk(m_mutex);
            m_stop = true;
            m_tex.clear();
            m_builds.clear();
        }
        m_cv.notify_all();
        for (std::thread& t : m_threads)
            t.join();
    }
    // A build's texture jobs; `urgent` (a draw waits for them) ahead of the rest.
    void postTextures(std::shared_ptr<JobGroup> g, bool urgent) {
        {
            std::lock_guard<std::mutex> lk(m_mutex);
            if (urgent)
                m_tex.push_front(std::move(g));
            else
                m_tex.push_back(std::move(g));
        }
        m_cv.notify_all();
    }
    void postBuild(std::function<void()> job) {
        {
            std::lock_guard<std::mutex> lk(m_mutex);
            m_builds.push_back(std::make_shared<JobGroup>(1, [job = std::move(job)](size_t) { job(); }));
        }
        m_cv.notify_one();
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::deque<std::shared_ptr<JobGroup>> m_tex, m_builds;
    std::vector<std::thread> m_threads;
    bool m_stop = false;
};

inline TexJobs& texJobs() {
    static TexJobs jobs;
    return jobs;
}

// runParallelJobs(count, false, fn) for a build's textures; with texJobsOn, on the pool ahead of its other jobs, this
// thread taking jobs too.
template <typename Fn> inline void runTextureJobs(size_t count, Fn&& fn) {
    if (!texJobsOn() || count <= 1) {
        runParallelJobs(count, false, std::forward<Fn>(fn));
        return;
    }
    auto g = std::make_shared<JobGroup>(count, std::function<void(size_t)>(std::ref(fn)));
    texJobs().postTextures(g, true);
    g->finish();
}

}  // namespace manager
