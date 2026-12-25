#pragma once
// Photo mode's Save Photo (PC feature, photo mode): the display
// as the image pass leaves it (graded, before the panel's view draws over the window), cut to the Aspect Ratio crop
// and written as a PNG to a Screenshots folder beside the saves. Photo Size 2x / 4x draw that frame at two or four
// times the base display size (GsVramBackend::photoCaptureScale) and scale it down to the base size here. The read
// back and the file write run off the frame; a Save Photo while one is in progress is ignored. Included from
// runtime.h, where GsVramBackend is complete.
#include <SDL.h>
#include <bgfx/bgfx.h>
#include <bimg/bimg.h>
#include <bx/error.h>
#include <bx/file.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include "../platform/photo_index_backend.h"
#include "../platform/settings_backend.h"
#include "../save/mc_backend.h"
#include "gs_vram_backend.h"
#include "photo_image_backend.h"

namespace kernel {
namespace photo_save {

enum class Stage { Idle, Wanted, Reading, Writing };

struct Job {
    std::vector<std::uint8_t> px;  // RGBA8, w x h
    std::uint32_t w = 0, h = 0;
    bool flipY = false;  // rows come bottom up (bgfx originBottomLeft)
    // The PCRTC merge present() draws (two read circuits, the second offset, blended at alp): the offset in pixels.
    bool merge = false;
    float mergeX = 0.0f, mergeY = 0.0f, mergeAlp = 0.0f;
    float src[4] = {};  // the photo in the read-back's pixels, top-left origin: x0, y0, x1, y1
    std::uint32_t outW = 0, outH = 0;
    std::filesystem::path path, thumb;
    std::string taken;    // YYYY-MM-DD HH:MM:SS, for the album's index
    int thumbResult = 0;  // the worker's: 1 written, -1 failed
};

struct State {
    Stage stage = Stage::Idle;
    int size = 0;  // the panel's Photo Size: 0 Screen, 1 2x, 2 4x
    std::uint32_t baseW = 0, baseH = 0;
    bool capped = false;
    bgfx::TextureHandle rb = BGFX_INVALID_HANDLE;
    int wait = 0;
    Job job;
    std::thread worker;
    std::atomic<int> result{0};  // the worker's: 1 written, -1 failed
    Uint32 flashAt = 0, savedAt = 0;
    bool flash = false, saved = false;
};
inline State& state() {
    static State s;
    return s;
}

// HOST CHOICE: the flash's fade, and how long the "Photo saved" line shows (its last 0.3 s fading).
inline constexpr float kFlashSeconds = 0.45f, kSavedSeconds = 2.0f, kSavedFade = 0.3f;
// HOST CHOICE: frames from the read request to reading its data (bgfx hands it over within two).
inline constexpr int kReadWait = 5;

// Square in the panel. Returns false when a save is still in progress, or when the renderer cannot copy the display
// and read it back (the photo would be the zero-filled buffer: black).
inline bool request(int size) {
    State& s = state();
    if (s.stage != Stage::Idle) {
        SDL_Log("[photo-save] Save Photo ignored: a save is in progress");
        return false;
    }
    constexpr std::uint64_t kNeeds = BGFX_CAPS_TEXTURE_BLIT | BGFX_CAPS_TEXTURE_READ_BACK;
    if (const bgfx::Caps* const caps = bgfx::getCaps(); caps == nullptr || (caps->supported & kNeeds) != kNeeds) {
        SDL_Log("[photo-save] Save Photo ignored: %s cannot copy and read back a texture",
                caps != nullptr ? bgfx::getRendererName(caps->rendererType) : "no renderer");
        return false;
    }
    s.stage = Stage::Wanted;
    s.size = std::clamp(size, 0, 2);
    SDL_Log("[photo-save] Save Photo (%s)", s.size == 0 ? "Screen" : (s.size == 1 ? "2x" : "4x"));
    return true;
}

using ::kernel::photo_index::utf8;

inline std::filesystem::path folder() {
    return ::kernel::photo_index::folder();
}

// photo_YYYY-MM-DD_HH-MM-SS.png, with _2, _3 ... when one by that name exists; `taken` gets the time.
inline std::filesystem::path fileName(const std::filesystem::path& dir, std::string& taken) {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    char stamp[40];
    std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", &tm);
    taken = stamp;
    std::strftime(stamp, sizeof stamp, "photo_%Y-%m-%d_%H-%M-%S", &tm);
    std::error_code ec;
    std::filesystem::path p = dir / (std::string(stamp) + ".png");
    for (int k = 2; std::filesystem::exists(p, ec) && k < 1000; ++k)
        p = dir / (std::string(stamp) + "_" + std::to_string(k) + ".png");
    return p;
}

// The job's photo, area-averaged (or, smaller than the output, bilinear) to outW x outH, written as an opaque PNG,
// then its album thumbnail from the same pixels.
inline bool write(Job& j) {
    const float sx0 = j.src[0], sy0 = j.src[1];
    const float kx = (j.src[2] - j.src[0]) / static_cast<float>(j.outW);
    const float ky = (j.src[3] - j.src[1]) / static_cast<float>(j.outH);
    auto raw = [&](int x, int y) {
        x = std::clamp(x, 0, static_cast<int>(j.w) - 1);
        y = std::clamp(y, 0, static_cast<int>(j.h) - 1);
        return &j.px[(static_cast<std::size_t>(j.flipY ? j.h - 1 - y : y) * j.w + x) * 4u];
    };
    // Top-down RGB, with the merge as present() blends it: the circuit offset by (mergeX, mergeY), then the
    // unshifted one over it at mergeAlp.
    std::vector<std::uint8_t> img(static_cast<std::size_t>(j.w) * j.h * 3u);
    const int ix = static_cast<int>(std::floor(j.mergeX)), iy = static_cast<int>(std::floor(j.mergeY));
    const float fx = j.mergeX - static_cast<float>(ix), fy = j.mergeY - static_cast<float>(iy);
    for (std::uint32_t y = 0; y < j.h; ++y)
        for (std::uint32_t x = 0; x < j.w; ++x) {
            const std::uint8_t* const p = raw(static_cast<int>(x), static_cast<int>(y));
            std::uint8_t* const o = &img[(static_cast<std::size_t>(y) * j.w + x) * 3u];
            if (!j.merge) {
                o[0] = p[0], o[1] = p[1], o[2] = p[2];
                continue;
            }
            const int sx = static_cast<int>(x) - ix - 1, sy = static_cast<int>(y) - iy - 1;
            const std::uint8_t *a = raw(sx, sy), *b = raw(sx + 1, sy), *c = raw(sx, sy + 1), *d = raw(sx + 1, sy + 1);
            for (int k = 0; k < 3; ++k) {
                const float s = (a[k] * fx + b[k] * (1.0f - fx)) * fy + (c[k] * fx + d[k] * (1.0f - fx)) * (1.0f - fy);
                o[k] = static_cast<std::uint8_t>(
                    std::clamp(std::lround(p[k] * j.mergeAlp + s * (1.0f - j.mergeAlp)), 0l, 255l));
            }
        }
    auto texel = [&](std::uint32_t x, std::uint32_t y) {
        x = std::min(x, j.w - 1);
        y = std::min(y, j.h - 1);
        return &img[(static_cast<std::size_t>(y) * j.w + x) * 3u];
    };
    // The weights of source cells [lo, lo + k) on a line: whole cells 1, the edge cells their covered part.
    auto span = [](float lo, float k, std::uint32_t n, std::vector<std::pair<std::uint32_t, float>>& out) {
        out.clear();
        if (k <= 1.0f) {  // bilinear at the footprint's centre
            const float c = std::clamp(lo + k * 0.5f - 0.5f, 0.0f, static_cast<float>(n - 1));
            const std::uint32_t a = static_cast<std::uint32_t>(c);
            const float f = c - static_cast<float>(a);
            out.emplace_back(a, 1.0f - f);
            if (f > 0.0f && a + 1 < n)
                out.emplace_back(a + 1, f);
            return;
        }
        const float hi = lo + k;
        for (std::uint32_t i = static_cast<std::uint32_t>(std::max(0.0f, std::floor(lo)));
             i < n && static_cast<float>(i) < hi; ++i) {
            const float w = std::min(hi, static_cast<float>(i + 1)) - std::max(lo, static_cast<float>(i));
            if (w > 0.0f)
                out.emplace_back(i, w / k);
        }
    };
    std::vector<std::vector<std::pair<std::uint32_t, float>>> cols(j.outW);
    for (std::uint32_t x = 0; x < j.outW; ++x)
        span(sx0 + kx * static_cast<float>(x), kx, j.w, cols[x]);
    std::vector<std::uint8_t> out(static_cast<std::size_t>(j.outW) * j.outH * 4u);
    std::vector<std::pair<std::uint32_t, float>> rows;
    std::vector<float> acc(static_cast<std::size_t>(j.outW) * 3u);
    for (std::uint32_t y = 0; y < j.outH; ++y) {
        span(sy0 + ky * static_cast<float>(y), ky, j.h, rows);
        std::fill(acc.begin(), acc.end(), 0.0f);
        for (const auto& [ry, wy] : rows)
            for (std::uint32_t x = 0; x < j.outW; ++x)
                for (const auto& [cx, wx] : cols[x]) {
                    const std::uint8_t* const t = texel(cx, ry);
                    const float w = wx * wy;
                    acc[x * 3u] += t[0] * w;
                    acc[x * 3u + 1] += t[1] * w;
                    acc[x * 3u + 2] += t[2] * w;
                }
        std::uint8_t* const o = &out[static_cast<std::size_t>(y) * j.outW * 4u];
        for (std::uint32_t x = 0; x < j.outW; ++x) {
            for (int c = 0; c < 3; ++c)
                o[x * 4u + c] = static_cast<std::uint8_t>(std::clamp(std::lround(acc[x * 3u + c]), 0l, 255l));
            o[x * 4u + 3] = 0xFF;
        }
    }
    if (!::kernel::photo_index::writePng(j.path, out.data(), j.outW, j.outH))
        return false;
    j.thumbResult = ::kernel::photo_index::writeThumbnail(j.thumb, out.data(), j.outW, j.outH) ? 1 : -1;
    return true;
}

// Waits for the worker to end the write, then reports it and adds the photo to the album.
inline void writeEnded(State& s) {
    s.worker.join();
    const bool ok = s.result.load() > 0;
    SDL_Log("[photo-save] %s %s (%ux%u)", ok ? "wrote" : "FAILED to write", utf8(s.job.path).c_str(), s.job.outW,
            s.job.outH);
    if (ok) {
        s.saved = true;
        s.savedAt = SDL_GetTicks();
        const std::string file = utf8(s.job.path.filename());
        if (s.job.thumbResult < 0)
            SDL_Log("[photo-save] FAILED to write the thumbnail %s", utf8(s.job.thumb).c_str());
        ::kernel::photo_index::add(file, s.job.taken, s.job.outW, s.job.outH);
    }
    s.job = Job{};
    s.stage = Stage::Idle;
}

// The game's end: a photo still being written is finished.
inline void finish() {
    if (state().stage == Stage::Writing)
        writeEnded(state());
}

// runtime::presentPhotoFrame, before frameBegin: a finished write is reported, a landed read handed to the writer,
// and a wanted save sets this frame's draw size. `winW` x `winH` is the window.
inline void beginFrame(std::uint32_t winW, std::uint32_t winH) {
    State& s = state();
    GsVramBackend& vram = getGsVramBackend();
    vram.photoResize = true;
    GsVramBackend::photoCaptureScale() = 0.0f;
    if (s.flash && s.flashAt == 0)
        s.flashAt = SDL_GetTicks();
    if (s.stage == Stage::Writing && s.result.load() != 0)
        writeEnded(s);
    if (s.stage == Stage::Reading && --s.wait <= 0) {
        bgfx::destroy(s.rb);
        s.rb = BGFX_INVALID_HANDLE;
        s.stage = Stage::Writing;
        s.result.store(0);
        s.worker = std::thread([&s] { s.result.store(write(s.job) ? 1 : -1); });
    }
    if (s.stage != Stage::Wanted)
        return;
    std::uint32_t bw = 0, bh = 0;
    GsVramBackend::photoCaptureScale() = 1.0f;
    GsVramBackend::fitDisplay(winW, winH, bw, bh);
    s.baseW = bw;
    s.baseH = bh;
    s.capped = false;
    if (s.size == 0) {
        GsVramBackend::photoCaptureScale() = 0.0f;
        return;
    }
    const float k = s.size == 1 ? 2.0f : 4.0f;
    // The regions' largest side (GsVramBackend::create): a larger display would leave a wide display's side margins,
    // and its bottom rows, outside the display-sized regions, so the photo would lose their passes past the 4:3 frame.
    const std::uint32_t maxSide =
        std::min<std::uint32_t>(GsVramBackend::kRenderMaxSide, bgfx::getCaps()->limits.maxTextureSize);
    GsVramBackend::photoCaptureMaxSide() = maxSide;
    s.capped = static_cast<float>(bw) * k > static_cast<float>(maxSide) ||
               static_cast<float>(bh) * k > static_cast<float>(maxSide);
    GsVramBackend::photoCaptureScale() = k;
}

// After the panel's draw, on its view `view` (after the present): the display is read back for the wanted save.
// Returns true on the frame the photo is taken.
inline bool capture(bgfx::ViewId view) {
    State& s = state();
    GsVramBackend& vram = getGsVramBackend();
    if (s.stage != Stage::Wanted || !bgfx::isValid(vram.dispTex) || vram.dispW == 0 || vram.dispH == 0)
        return false;
    const std::uint32_t w = vram.dispW, h = vram.dispH;
    s.rb = bgfx::createTexture2D(static_cast<std::uint16_t>(w), static_cast<std::uint16_t>(h), false, 1,
                                 bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    if (!bgfx::isValid(s.rb)) {
        SDL_Log("[photo-save] no read-back texture %ux%u", w, h);
        s.stage = Stage::Idle;
        return false;
    }
    bgfx::blit(view, s.rb, 0, 0, vram.dispTex);
    Job& j = s.job;
    j.px.assign(static_cast<std::size_t>(w) * h * 4u, 0);
    bgfx::readTexture(s.rb, j.px.data());
    j.w = w;
    j.h = h;
    j.flipY = bgfx::getCaps()->originBottomLeft;
    {  // present()'s merge, as presentTexture works out its offset (one full display, not split)
        const std::uint64_t* const rec = crtcDispRecord(crtcFieldSelect() & 1);
        const std::uint64_t pmode = rec[0], disp2 = rec[3], disp1 = rec[5];
        const std::uint32_t dw = static_cast<std::uint32_t>((disp1 >> gsp1::DISPLAY_DW_SHIFT) & gsp1::DISPLAY_DW_MASK) +
                                 1,
                            dh = static_cast<std::uint32_t>((disp1 >> gsp1::DISPLAY_DH_SHIFT) & gsp1::DISPLAY_DH_MASK) +
                                 1;
        j.merge = (pmode & 3) == 3 && ((pmode >> 5) & 1) != 0 && dw > 1 && dh > 1 && !GsVramBackend::split().on;
        if (j.merge) {
            const float shown = static_cast<float>(w) - 2.0f * vram.cropX();
            float fx = static_cast<float>(static_cast<std::int32_t>(disp2 & gsp1::DISPLAY_DX_MASK) -
                                          static_cast<std::int32_t>(disp1 & gsp1::DISPLAY_DX_MASK)) /
                       static_cast<float>(dw);
            float fy = static_cast<float>(
                           static_cast<std::int32_t>((disp2 >> gsp1::DISPLAY_DY_SHIFT) & gsp1::DISPLAY_DY_MASK) -
                           static_cast<std::int32_t>((disp1 >> gsp1::DISPLAY_DY_SHIFT) & gsp1::DISPLAY_DY_MASK)) /
                       static_cast<float>(dh);
            if (vram.scaledFlicker) {
                fx = fx * vram.displayW() / static_cast<float>(w);
                fy = fy * vram.displayH() / static_cast<float>(h);
            } else {
                fx = fx * vram.frame43W() / static_cast<float>(w);
            }
            if (vram.cropX() != 0.0f)
                fx = fx * static_cast<float>(w) / shown;
            j.mergeX = fx * shown;
            j.mergeY = fy * static_cast<float>(h);
            j.mergeAlp = static_cast<float>((pmode >> 8) & 0xFF) / 255.0f;
            SDL_Log("[photo-save] the display's merge: second circuit at %.2f, %.2f px, first over it at %.3f",
                    static_cast<double>(j.mergeX), static_cast<double>(j.mergeY), static_cast<double>(j.mergeAlp));
        }
    }
    // The shown columns (split hides some on each side), and in them the crop of the image pass.
    const float* const c = photoImage().crop;
    const float cx = vram.cropX(), shownW = static_cast<float>(w) - 2.0f * cx;
    j.src[0] = cx + c[0] * shownW;
    j.src[1] = c[1] * static_cast<float>(h);
    j.src[2] = cx + c[2] * shownW;
    j.src[3] = c[3] * static_cast<float>(h);
    // The output: the crop as the image pass cuts it from the base display (cropRect's rounding), so a 2x / 4x photo
    // has the Screen photo's size.
    const float baseShown = std::round(static_cast<float>(s.baseW) * shownW / static_cast<float>(w));
    const float baseH = static_cast<float>(s.baseH), aspect = photoImage().aspect;
    float outW = baseShown, outH = baseH;
    if (aspect > 0.0f && baseShown > 0.0f && baseH > 0.0f) {
        if (aspect > baseShown / baseH)
            outH = std::round(baseShown / aspect);
        else
            outW = std::round(baseH * aspect);
    }
    j.outW = static_cast<std::uint32_t>(std::max(1.0f, outW));
    j.outH = static_cast<std::uint32_t>(std::max(1.0f, outH));
    j.path = fileName(folder(), j.taken);
    j.thumb = ::kernel::photo_index::thumbPath(utf8(j.path.filename()));
    s.wait = kReadWait;
    s.stage = Stage::Reading;
    s.flash = true;
    s.flashAt = 0;  // the fade starts once this frame, slow at 2x / 4x, is out (beginFrame)
    const float drawn = static_cast<float>(w) / static_cast<float>(std::max<std::uint32_t>(1, s.baseW));
    SDL_Log("[photo-save] drawn at %ux%u (%.2fx of %ux%u%s), crop %.3f %.3f %.3f %.3f -> %ux%u", w, h,
            static_cast<double>(drawn), s.baseW, s.baseH, s.capped ? ", capped at the regions' largest side" : "",
            static_cast<double>(c[0]), static_cast<double>(c[1]), static_cast<double>(c[2]), static_cast<double>(c[3]),
            j.outW, j.outH);
    return true;
}

// The flash over the window, 1 at the capture and 0 after kFlashSeconds; and the "Photo saved" line's alpha.
inline float flashAlpha() {
    State& s = state();
    if (!s.flash)
        return 0.0f;
    if (s.flashAt == 0)
        return 1.0f;
    const float t = static_cast<float>(SDL_GetTicks() - s.flashAt) / 1000.0f;
    if (t >= kFlashSeconds) {
        s.flash = false;
        return 0.0f;
    }
    const float a = 1.0f - t / kFlashSeconds;
    return a * a;
}
inline float savedAlpha() {
    State& s = state();
    if (!s.saved)
        return 0.0f;
    const float t = static_cast<float>(SDL_GetTicks() - s.savedAt) / 1000.0f;
    if (t >= kSavedSeconds) {
        s.saved = false;
        return 0.0f;
    }
    return std::min(1.0f, (kSavedSeconds - t) / kSavedFade);
}

// Photo mode closed: the flash and the line end; a save in progress still finishes.
inline void close() {
    State& s = state();
    s.flash = s.saved = false;
    if (s.stage == Stage::Wanted)
        s.stage = Stage::Idle;
}

// runtime::presentPhotoFrame, after the frame: the next frame draws at its usual size.
inline void endFrame() {
    GsVramBackend::photoCaptureScale() = 0.0f;
    getGsVramBackend().photoResize = false;
}

}  // namespace photo_save
}  // namespace kernel
