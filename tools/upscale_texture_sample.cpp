// Runs manager::texture_upscale (src/manager/tex/texture_upscale_backend.h) on decoded NTO2 files and
// writes, per texture, <name>_src.png, <name>_nn4.png (nearest 4x, for side by side), <name>_xbrz2.png,
// <name>_xbrz4.png, <name>_lanczos2.png and <name>_lanczos4.png. Checks that every output alpha is a
// source alpha, the pass rate under the texture's own alpha test, and that upscaleChain keeps the PS2
// chain byte for byte with either method; then times 256x256 at 2x and 4x.
// Usage: upscale_texture_sample <nto dir> <out dir> [name[:clamp] ...]   (name without nto_ / .nto)
// Exit code: 0 when every check passes.
#include <bimg/bimg.h>
#include <bx/error.h>
#include <bx/file.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "../src/manager/asset/nto_loader.h"
#include "../src/manager/tex/texture_upscale_backend.h"

namespace tu = manager::texture_upscale;

static bool writePng(const std::string& path, uint32_t w, uint32_t h, const std::vector<uint8_t>& rgba) {
    bx::FileWriter writer;
    bx::Error err;
    if (!bx::open(&writer, bx::FilePath(path.c_str()), false, &err))
        return false;
    bimg::imageWritePng(&writer, w, h, w * 4, rgba.data(), bimg::TextureFormat::RGBA8, false, &err);
    bx::close(&writer);
    return err.isOk();
}

// The same chain as ModelRenderer::ntoTextureChain (model_renderer.h), which this tool cannot include.
static std::vector<uint8_t> ps2Chain(const manager::NtoTexture& t) {
    if (t.levels <= 1 || t.mips.empty())
        return t.rgba;
    std::vector<uint8_t> chain(t.rgba);
    chain.insert(chain.end(), t.mips.begin(), t.mips.end());
    uint32_t lw = std::max(1u, t.width >> (t.levels - 1)), lh = std::max(1u, t.height >> (t.levels - 1));
    size_t last = chain.size() - static_cast<size_t>(lw) * lh * 4;
    while (lw > 1 || lh > 1) {
        const uint32_t nw = std::max(1u, lw / 2), nh = std::max(1u, lh / 2);
        const size_t at = chain.size();
        chain.resize(at + static_cast<size_t>(nw) * nh * 4);
        for (uint32_t y = 0; y < nh; ++y)
            for (uint32_t x = 0; x < nw; ++x)
                for (int c = 0; c < 4; ++c) {
                    uint32_t sum = 0;
                    for (uint32_t dy = 0; dy < 2; ++dy)
                        for (uint32_t dx = 0; dx < 2; ++dx) {
                            const uint32_t sx = std::min(lw - 1, x * 2 + dx), sy = std::min(lh - 1, y * 2 + dy);
                            sum += chain[last + (static_cast<size_t>(sy) * lw + sx) * 4 + c];
                        }
                    chain[at + (static_cast<size_t>(y) * nw + x) * 4 + c] = static_cast<uint8_t>((sum + 2) / 4);
                }
        last = at;
        lw = nw;
        lh = nh;
    }
    return chain;
}

// The shaders' GS alpha (t255 > 254.5 -> 128, else floor(t255 / 2)) against the texture's own TEST
// (ATST 0 NEVER .. 7 NOTEQUAL, AREF).
static double passRate(const std::vector<uint8_t>& rgba, uint32_t atst, uint32_t aref) {
    size_t pass = 0, n = rgba.size() / 4;
    for (size_t i = 0; i < n; ++i) {
        const uint32_t a = rgba[i * 4 + 3], gs = a == 255 ? 128 : a / 2;
        const bool test[8] = {false, true, gs<aref, gs <= aref, gs >= aref, gs> aref, gs == aref, gs != aref};
        pass += test[atst & 7];
    }
    return n ? static_cast<double>(pass) / n : 0.0;
}

static std::string alphaSet(const std::vector<uint8_t>& rgba, std::array<bool, 256>& has) {
    has = {};
    for (size_t i = 3; i < rgba.size(); i += 4)
        has[rgba[i]] = true;
    std::string s;
    int n = 0;
    for (int v = 0; v < 256; ++v)
        if (has[v] && n++ < 8)
            s += std::to_string(v) + " ";
    return std::to_string(n) + " values: " + s + (n > 8 ? "..." : "");
}

static double msOf(int reps, const std::function<void()>& f) {
    f();
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < reps; ++i)
        f();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / reps;
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s <nto dir> <out dir> [name[:clamp] ...]\n", argv[0]);
        return 2;
    }
    const std::string ntoDir = argv[1], outDir = argv[2];
    std::vector<std::string> names;
    for (int i = 3; i < argc; ++i)
        names.push_back(argv[i]);
    if (names.empty())
        names = {"wanda_face2_LV16_mip", "p_hair_all_LV16_mip", "sz_fur_a1",   "sz_iwa_k5",
                 "hw_stone_ground_01",   "ab_grass02b:clamp",   "leaf_C:clamp"};

    bool ok = true;
    std::vector<uint8_t> timeOpaque, timeAlpha;
    for (const std::string& spec : names) {
        const size_t colon = spec.find(':');
        const std::string name = spec.substr(0, colon);
        const tu::Edge edge = colon != std::string::npos ? tu::Edge::Clamp : tu::Edge::Repeat;
        std::ifstream f(ntoDir + "/nto_" + name + ".nto", std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        manager::NtoTexture tex;
        if (data.empty() || !manager::loadNto(data.data(), data.size(), tex) || tex.width == 0) {
            std::printf("%-22s cannot load\n", name.c_str());
            ok = false;
            continue;
        }
        const uint32_t w = tex.width, h = tex.height;
        std::array<bool, 256> srcHas{}, outHas{};
        const std::string srcSet = alphaSet(tex.rgba, srcHas);
        std::printf("%-22s %ux%u psm=0x%02x levels=%u %s alpha %s, ATST %u AREF %u pass %.4f\n", name.c_str(), w, h,
                    tex.psm, tex.levels, edge == tu::Edge::Clamp ? "clamp" : "repeat", srcSet.c_str(), tex.atst,
                    tex.aref, passRate(tex.rgba, tex.atst, tex.aref));

        std::vector<uint8_t> nn(static_cast<size_t>(w) * 4 * h * 4 * 4);
        for (uint32_t y = 0; y < h * 4; ++y)
            for (uint32_t x = 0; x < w * 4; ++x)
                std::memcpy(&nn[(static_cast<size_t>(y) * w * 4 + x) * 4],
                            &tex.rgba[(static_cast<size_t>(y / 4) * w + x / 4) * 4], 4);
        writePng(outDir + "/" + name + "_src.png", w, h, tex.rgba);
        writePng(outDir + "/" + name + "_nn4.png", w * 4, h * 4, nn);
        for (const char* m : {"xbrz", "lanczos"})
            for (int s : {2, 4}) {
                const std::vector<uint8_t> up = m[0] == 'x' ? tu::upscaleRgba8(tex.rgba.data(), w, h, s, edge, edge, 0)
                                                            : tu::lanczosRgba8(tex.rgba.data(), w, h, s, edge, edge, 0);
                writePng(outDir + "/" + name + "_" + m + std::to_string(s) + ".png", w * s, h * s, up);
                const std::string outSet = alphaSet(up, outHas);
                bool subset = true;
                for (int a = 0; a < 256; ++a)
                    subset &= !outHas[a] || srcHas[a];
                std::printf("  %s%d alpha %s subset=%s, pass %.4f\n", m, s, outSet.c_str(), subset ? "yes" : "NO",
                            passRate(up, tex.atst, tex.aref));
                ok &= subset;
            }
        const std::vector<uint8_t> chain = ps2Chain(tex);
        for (int s : {2, 3, 4, 6, -2, -4}) {
            const tu::Method method = s < 0 ? tu::Method::Lanczos : tu::Method::Xbrz;
            s = std::abs(s);
            const tu::UpscaledChain r = tu::upscaleChain(chain.data(), chain.size(), w, h, s, edge, edge, 0, method);
            size_t above = 0;
            for (uint32_t m = 0, lw = r.width, lh = r.height; m < r.lodOffset; ++m, lw /= 2, lh /= 2)
                above += static_cast<size_t>(lw) * lh * 4;
            size_t full = 0;
            for (uint32_t lw = r.width, lh = r.height;; lw = std::max(1u, lw / 2), lh = std::max(1u, lh / 2)) {
                full += static_cast<size_t>(lw) * lh * 4;
                if (lw == 1 && lh == 1)
                    break;
            }
            const bool same =
                r.chain.size() >= above + chain.size() &&
                std::equal(chain.begin(), chain.end(), r.chain.begin() + static_cast<std::ptrdiff_t>(above));
            std::printf("  chain %s x%d -> %ux%u lodOffset=%u bytes=%zu (full chain %zu) ps2 levels kept=%s\n",
                        method == tu::Method::Lanczos ? "lanczos" : "xbrz", s, r.width, r.height, r.lodOffset,
                        r.chain.size(), full, same ? "yes" : "NO");
            ok &= same && r.chain.size() == full;
        }
        if (w == 256 && h == 256) {
            bool one = true;
            for (size_t i = 7; i < tex.rgba.size() && one; i += 4)
                one = tex.rgba[i] == tex.rgba[3];
            (one ? timeOpaque : timeAlpha) = tex.rgba;
        }
    }

    const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
    for (const std::vector<uint8_t>* t : {&timeOpaque, &timeAlpha}) {
        if (t->empty())
            continue;
        std::printf("timing 256x256 %s (upscaleRgba8, mean of 5):\n", t == &timeOpaque ? "one alpha" : "alpha");
        for (int s : {2, 4})
            for (unsigned th : {1u, hw})
                std::printf("  %dx threads=%2u  %7.1f ms\n", s, th, msOf(5, [&] {
                                tu::upscaleRgba8(t->data(), 256, 256, s, tu::Edge::Repeat, tu::Edge::Repeat, th);
                            }));
        for (int s : {2, 4})
            std::printf("  lanczos %dx      %7.1f ms\n", s,
                        msOf(5, [&] { tu::lanczosRgba8(t->data(), 256, 256, s, tu::Edge::Repeat, tu::Edge::Repeat); }));
    }
    // xBRZ's own formats on one thread, for the choice in upscaleRgba8.
    const std::vector<uint8_t>& t = timeAlpha.empty() ? timeOpaque : timeAlpha;
    if (!t.empty()) {
        std::vector<uint32_t> src(256 * 256), trg(256 * 256 * 16);
        for (size_t i = 0; i < src.size(); ++i)
            src[i] = static_cast<uint32_t>(t[i * 4 + 3]) << 24 | t[i * 4] << 16 | t[i * 4 + 1] << 8 | t[i * 4 + 2];
        const auto t0 = std::chrono::steady_clock::now();
        xbrz::scale(4, src.data(), trg.data(), 256, 256, xbrz::ColorFormat::argb);
        const double lut = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::printf("xbrz::scale 4x 256x256, one thread: argb first call (64 MB table) %.1f ms\n", lut);
        for (auto [fmt, label] : {std::pair{xbrz::ColorFormat::rgb, "rgb"}, std::pair{xbrz::ColorFormat::argb, "argb"},
                                  std::pair{xbrz::ColorFormat::argbUnbuffered, "argbUnbuffered"}})
            std::printf("  %-15s %7.1f ms\n", label,
                        msOf(5, [&] { xbrz::scale(4, src.data(), trg.data(), 256, 256, fmt); }));
    }
    std::printf("%s\n", ok ? "ALL CHECKS PASS" : "CHECK FAILED");
    return ok ? 0 : 1;
}
