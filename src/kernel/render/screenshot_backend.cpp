#include "screenshot_backend.h"
#include "../platform/renderer_backend.h"
#include "post_aa_backend.h"
#include "shader_cache_backend.h"

#include <bimg/bimg.h>
#include <bx/file.h>
#include <bx/error.h>

#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "../debug/crash_report_writer.h"

namespace aom {
namespace {

// AOM_SHOT_ASYNC=1 (captures at speed): each capture is halved in each direction into opaque RGBA on the
// render thread and encoded to PNG on a worker thread, so a run capturing every frame keeps close to its own pace.
struct AsyncShots;
AsyncShots& asyncShots();
struct AsyncShots {
    struct Job {
        std::string path;
        uint32_t w, h;
        std::vector<uint8_t> rgba;
    };
    std::mutex m;
    std::condition_variable cv;
    std::deque<Job> q;
    std::thread worker;
    std::atomic<int> pending{0};
    void push(Job&& j) {
        ++pending;
        {
            std::lock_guard<std::mutex> lk(m);
            q.push_back(std::move(j));
        }
        cv.notify_one();
        if (!worker.joinable()) {
            worker = std::thread([this] {
                for (;;) {
                    Job j;
                    {
                        std::unique_lock<std::mutex> lk(m);
                        cv.wait(lk, [this] { return !q.empty(); });
                        j = std::move(q.front());
                        q.pop_front();
                    }
                    bx::FileWriter writer;
                    bx::Error err;
                    if (bx::open(&writer, j.path.c_str(), false, &err)) {
                        bimg::imageWritePng(&writer, j.w, j.h, j.w * 4, j.rgba.data(), bimg::TextureFormat::RGBA8,
                                            false, &err);
                        bx::close(&writer);
                    }
                    --pending;
                }
            });
            worker.detach();
            std::atexit([] {
                for (int i = 0; i < 1200 && asyncShots().pending.load() > 0; ++i)
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
            });
        }
    }
};
AsyncShots& asyncShots() {
    static AsyncShots* s = new AsyncShots();
    return *s;
}

struct AomCallback : public bgfx::CallbackI {
    virtual ~AomCallback() {}

    void fatal(const char* filePath, uint16_t line, bgfx::Fatal::Enum code, const char* str) override {
        if (code == bgfx::Fatal::InvalidShader && kernel::PostAa::takeShaderFailure()) {
            std::fprintf(stderr, "[bgfx] %s(%u): %s (antialiasing shader: that mode turns off)\n", filePath, line, str);
            std::fflush(stderr);
            return;
        }
        std::fprintf(stderr, "[bgfx FATAL] %s(%u) code=%d: %s\n", filePath, line, static_cast<int>(code), str);
        std::fflush(stderr);
        if (code != bgfx::Fatal::DebugCheck) {
            kernel::platform::renderer::onFatal(code);
            kernel::debug::noteStopCause(kernel::debug::StopCause::Graphics);
            std::abort();
        }
    }

    void traceVargs(const char* /*filePath*/, uint16_t /*line*/, const char* /*format*/, va_list /*argList*/) override {
        // Quiet by default (bgfx trace is verbose); enable here if debugging bgfx.
    }

    void profilerBegin(const char*, uint32_t, const char*, uint16_t) override {}
    void profilerBeginLiteral(const char*, uint32_t, const char*, uint16_t) override {}
    void profilerEnd() override {}

    uint32_t cacheReadSize(uint64_t id) override { return shaderCacheReadSize(id); }
    bool cacheRead(uint64_t id, void* data, uint32_t size) override { return shaderCacheRead(id, data, size); }
    void cacheWrite(uint64_t id, const void* data, uint32_t size) override { shaderCacheWrite(id, data, size); }

    void screenShot(const char* filePath, uint32_t width, uint32_t height, uint32_t pitch,
                    bgfx::TextureFormat::Enum format, const void* data, uint32_t /*size*/, bool yflip) override {
        static const bool s_async = std::getenv("AOM_SHOT_ASYNC") != nullptr;
        if (s_async) {
            AsyncShots::Job j{filePath, width / 2, height / 2, {}};
            j.rgba.resize(static_cast<size_t>(j.w) * j.h * 4);
            const int ri = format == bgfx::TextureFormat::RGBA8 ? 0 : 2, bi = 2 - ri;
            const uint8_t* src = static_cast<const uint8_t*>(data);
            for (uint32_t y = 0; y < j.h; ++y) {
                const uint32_t sy = yflip ? height - 2 - 2 * y : 2 * y;
                const uint8_t* r0 = src + static_cast<size_t>(sy) * pitch;
                const uint8_t* r1 = r0 + pitch;
                uint8_t* o = j.rgba.data() + static_cast<size_t>(y) * j.w * 4;
                for (uint32_t x = 0; x < j.w; ++x, o += 4) {
                    const uint8_t* a = r0 + x * 8;
                    const uint8_t* b = r1 + x * 8;
                    o[0] = static_cast<uint8_t>((a[ri] + a[ri + 4] + b[ri] + b[ri + 4] + 2) >> 2);
                    o[1] = static_cast<uint8_t>((a[1] + a[5] + b[1] + b[5] + 2) >> 2);
                    o[2] = static_cast<uint8_t>((a[bi] + a[bi + 4] + b[bi] + b[bi + 4] + 2) >> 2);
                    o[3] = 0xFF;
                }
            }
            asyncShots().push(std::move(j));
            return;
        }
        bx::FileWriter writer;
        bx::Error err;
        if (!bx::open(&writer, filePath, false, &err)) {
            std::fprintf(stderr, "[screenshot] FAILED to open %s\n", filePath);
            std::fflush(stderr);
            return;
        }
        // Direct3D 11 and Vulkan deliver BGRA8; OpenGL reads back RGBA8 when the driver offers no BGRA
        // read format. The window presents it opaque, so the capture drops the backbuffer alpha that
        // blended draws leave.
        std::vector<uint8_t> opaque(static_cast<size_t>(pitch) * height);
        std::memcpy(opaque.data(), data, opaque.size());
        for (uint32_t y = 0; y < height; ++y)
            for (uint32_t x = 0; x < width; ++x)
                opaque[static_cast<size_t>(y) * pitch + x * 4 + 3] = 0xFF;
        const bimg::TextureFormat::Enum pngFormat =
            format == bgfx::TextureFormat::RGBA8 ? bimg::TextureFormat::RGBA8 : bimg::TextureFormat::BGRA8;
        bimg::imageWritePng(&writer, width, height, pitch, opaque.data(), pngFormat, yflip, &err);
        bx::close(&writer);
        std::fprintf(stderr, "[screenshot] wrote %s (%ux%u)\n", filePath, width, height);
        std::fflush(stderr);
    }

    void captureBegin(uint32_t, uint32_t, uint32_t, bgfx::TextureFormat::Enum, bool) override {}
    void captureEnd() override {}
    void captureFrame(const void*, uint32_t) override {}
};

}  // anonymous

bgfx::CallbackI* bgfxCallback() {
    static AomCallback cb;
    return &cb;
}

}  // namespace aom
