// Synthetic-packet tests for the host DMA/VIF/GIF/GS interpreter (src/kernel/render/gif_interp_backend.h).
// Build: cmake --build <dir> --target test_gif_interp ; exit code 0 = all pass.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "../src/kernel/render/gif_interp_backend.h"
#include "../src/manager/tex/nto_backend.h"

using kernel::gsp1::Batch;
using kernel::gsp1::Interp;

static int g_fail = 0, g_run = 0;
#define CHECK(c) do { ++g_run; if (!(c)) { ++g_fail; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

// A fake PS2 address space: PS2 address kBase maps to mem[0].
static constexpr uint32_t kBase = 0x00100000u;
struct Mem {
    std::vector<uint8_t> b = std::vector<uint8_t>(0x10000, 0);
    void w64(uint32_t a, uint64_t v) { std::memcpy(&b[a - kBase], &v, 8); }
    void w32(uint32_t a, uint32_t v) { std::memcpy(&b[a - kBase], &v, 4); }
    uintptr_t bias() const { return reinterpret_cast<uintptr_t>(b.data()) - kBase; }
};

// The shape gsRegBegin/gsReg/gsRegEnd leave: ret tag + FLUSHE + DIRECT, an A+D GIFtag, A+D qwords.
struct AdPacket {
    Mem& m; uint32_t base; std::vector<std::pair<uint8_t, uint64_t>> regs;
    AdPacket(Mem& mm, uint32_t b) : m(mm), base(b) {}
    void reg(uint8_t r, uint64_t v) { regs.push_back({r, v}); }
    void finish() {
        const uint32_t n = static_cast<uint32_t>(regs.size());
        const uint32_t qwc = n + 1;                                   // GIFtag + data
        m.w64(base, 0x60000000ull | qwc);                             // DMA ret
        m.w32(base + 8, 0x10000000u);                                 // VIF FLUSHE
        m.w32(base + 12, 0x50000000u | qwc);                          // VIF DIRECT
        m.w64(base + 16, (1ull << 60) | (1ull << 15) | n);            // NREG 1, EOP, NLOOP n
        m.w64(base + 24, 0xE);                                        // REGS = A+D
        for (uint32_t i = 0; i < n; ++i) {
            m.w64(base + 32 + i * 16, regs[i].second);
            m.w64(base + 40 + i * 16, regs[i].first);
        }
    }
};

static uint64_t xyz(int px, int py, uint32_t z = 0) {        // frame pixel -> GS 12.4 with origin 2048-256/2048-224
    const uint64_t X = static_cast<uint64_t>((px + 1792) * 16), Y = static_cast<uint64_t>((py + 1824) * 16);
    return X | (Y << 16) | (static_cast<uint64_t>(z) << 32);
}
static const uint64_t kXyofs = 0x7000ull | (0x7200ull << 32);

static void testAdSprite() {
    Mem m; Interp I; I.memBias = m.bias();
    std::vector<Batch> out; I.out = &out;
    AdPacket p(m, kBase + 0x100);
    p.reg(0x18, kXyofs);
    p.reg(0x42, (0x80ull << 32) | 0x64);
    p.reg(0x00, 0x146);
    p.reg(0x01, 0x3F80000080000000ull | 0x102030);
    p.reg(0x04, xyz(0, 0));
    p.reg(0x04, xyz(512, 448));
    p.finish();
    I.runChain(kBase + 0x100);
    CHECK(out.size() == 1);
    if (out.empty()) return;
    const Batch& b = out[0];
    CHECK(b.topo == kernel::gsp1::P_SPRITE);
    CHECK(b.verts.size() == 2);
    CHECK(b.alpha == ((0x80ull << 32) | 0x64));
    CHECK(b.verts[0].x == 0.0f && b.verts[0].y == 0.0f);
    CHECK(b.verts[1].x == 512.0f && b.verts[1].y == 448.0f);
    CHECK(b.verts[1].r == 0x30 && b.verts[1].g == 0x20 && b.verts[1].b == 0x10 && b.verts[1].a == 0x80);
    CHECK(I.cnt.aborted == 0);
}

// gsReglistEnd's shape: PACKED, NREG 3, REGS {ST, RGBAQ, XYZF2}, PRE with PRIM = tristrip|IIP.
static void testPackedStrip() {
    Mem m; Interp I; I.memBias = m.bias();
    std::vector<Batch> out; I.out = &out;
    I.writeReg(0x18, kXyofs);
    const uint32_t a = kBase + 0x200, nloop = 4, qwc = 1 + nloop * 3;
    m.w64(a, 0x60000000ull | qwc);
    m.w32(a + 8, 0x10000000u);
    m.w32(a + 12, 0x50000000u | qwc);
    m.w64(a + 16, (3ull << 60) | (0xCull << 47) | (1ull << 46) | (1ull << 15) | nloop);
    m.w64(a + 24, 0x412);
    const int px[4] = {10, 20, 10, 20}, py[4] = {10, 10, 30, 30};
    for (uint32_t i = 0; i < nloop; ++i) {
        const uint32_t q = a + 32 + i * 48;
        const float s = 0.5f, t = 0.25f, qq = 2.0f;
        uint32_t w[4]; std::memcpy(&w[0], &s, 4); std::memcpy(&w[1], &t, 4); std::memcpy(&w[2], &qq, 4); w[3] = 0;
        for (int k = 0; k < 4; ++k) m.w32(q + k * 4, w[k]);
        m.w32(q + 16, 10 * i); m.w32(q + 20, 1); m.w32(q + 24, 2); m.w32(q + 28, 0x40);
        const uint64_t X = static_cast<uint64_t>((px[i] + 1792) * 16), Y = static_cast<uint64_t>((py[i] + 1824) * 16);
        m.w32(q + 32, static_cast<uint32_t>(X)); m.w32(q + 36, static_cast<uint32_t>(Y));
        m.w32(q + 40, 5u << 4); m.w32(q + 44, 0);
    }
    I.runChain(a);
    CHECK(out.size() == 1);
    if (out.empty()) return;
    CHECK(out[0].topo == kernel::gsp1::P_TRI);
    CHECK(out[0].verts.size() == 6);                                 // 4 strip vertices -> 2 triangles
    CHECK(out[0].verts[3].x == 20.0f && out[0].verts[3].y == 10.0f); // second triangle starts at v1
    CHECK(out[0].verts[0].q == 2.0f && out[0].verts[0].s == 0.5f);   // Q from the ST in the same loop
    CHECK(out[0].verts[5].r == 30);                                  // gouraud: each vertex keeps its own
    CHECK(out[0].verts[0].z == 5);
}

// Fan anchoring, flat shading and the ADC (no-kick) bit.
static void testFanFlatAdc() {
    Mem m; Interp I; I.memBias = m.bias();
    std::vector<Batch> out; I.out = &out;
    I.writeReg(0x18, kXyofs);
    I.writeReg(0x00, 0x045);                                         // fan, flat (IIP=0), ABE
    const int pts[5][2] = {{100, 100}, {110, 100}, {110, 110}, {100, 110}, {90, 105}};
    for (int i = 0; i < 5; ++i) {
        I.writeReg(0x01, static_cast<uint64_t>(i * 10));             // R = 10*i
        I.writeReg(0x05, xyz(pts[i][0], pts[i][1]));
    }
    CHECK(out.size() == 1);
    if (out.empty()) return;
    CHECK(out[0].verts.size() == 9);                                 // 5 fan vertices -> 3 triangles
    CHECK(out[0].verts[6].x == 100.0f && out[0].verts[6].y == 100.0f); // every triangle starts at v0
    CHECK(out[0].verts[3].r == 30 && out[0].verts[5].r == 30);       // flat: colour of the kicking vertex
    // XYZ3 (no kick) advances the queue without drawing.
    out.clear();
    I.writeReg(0x00, 0x003);
    I.writeReg(0x0D, xyz(0, 0)); I.writeReg(0x0D, xyz(1, 0));
    I.writeReg(0x05, xyz(0, 1));
    CHECK(out.size() == 1 && out[0].verts.size() == 3);
}

// A call into a sub-chain, VIF UNPACK/MSCAL framed and skipped, REGLIST registers.
static void testCallUnpackReglist() {
    Mem m; Interp I; I.memBias = m.bias();
    std::vector<Batch> out; I.out = &out;
    I.writeReg(0x18, kXyofs);
    const uint32_t root = kBase + 0x400, sub = kBase + 0x800;
    // root: call sub (qwc 0), then end with a DIRECT REGLIST packet.
    m.w64(root, (static_cast<uint64_t>(sub) << 32) | 0x50000000ull);
    m.w32(root + 8, 0); m.w32(root + 12, 0);
    const uint32_t tail = root + 16;
    m.w64(tail, 0x70000000ull | 3);                                  // end, qwc 3
    m.w32(tail + 8, 0); m.w32(tail + 12, 0x50000000u | 3);
    m.w64(tail + 16, (2ull << 60) | (1ull << 58) | (1ull << 15) | 2); // REGLIST, NREG 2, NLOOP 2
    m.w64(tail + 24, 0x50);                                          // reg0 = PRIM(0), reg1 = XYZ2(5)
    m.w64(tail + 32, 0x006); m.w64(tail + 40, xyz(1, 1));
    m.w64(tail + 48, 0x006); m.w64(tail + 56, xyz(2, 2));
    // sub: cnt with UNPACK V4-32 num 2 (8 words) + MSCAL, then ret.
    m.w64(sub, 0x10000000ull | 3);                                   // cnt, qwc 3
    m.w32(sub + 8, 0); m.w32(sub + 12, 0x6C020000u);                 // NOP; UNPACK V4-32 num=2 -> 8 words follow
    for (int i = 0; i < 8; ++i) m.w32(sub + 16 + i * 4, 0xDEADBEEFu);
    m.w32(sub + 48, 0x14000000u); m.w32(sub + 52, 0); m.w32(sub + 56, 0); m.w32(sub + 60, 0);
    m.w64(sub + 64, 0x60000000ull); m.w32(sub + 72, 0); m.w32(sub + 76, 0);   // ret
    I.runChain(root);
    CHECK(I.cnt.aborted == 0);
    CHECK(I.cnt.vuCmds == 2);
    // PRIM write clears the queue, so each loop's single XYZ2 never completes a sprite.
    CHECK(out.empty());
    CHECK(I.reg[0x00] == 0x006);
}

// ---- image transfers into GS local memory -------------------------------------------------------

namespace gslm = kernel::gslm;

// A large fake address space for pixel data.
struct BigMem {
    std::vector<uint8_t> b = std::vector<uint8_t>(0x200000, 0);
    void w64(uint32_t a, uint64_t v) { std::memcpy(&b[a - kBase], &v, 8); }
    void w32(uint32_t a, uint32_t v) { std::memcpy(&b[a - kBase], &v, 4); }
    uintptr_t bias() const { return reinterpret_cast<uintptr_t>(b.data()) - kBase; }
};

static uint32_t g_rng = 12345;
static uint32_t rnd() { g_rng = g_rng * 1664525u + 1013904223u; return g_rng >> 8; }

// texTransResolve's shape: one chain, DIRECT: an A+D GIFtag (BITBLTBUF, TRXPOS, TRXREG, TRXDIR),
// then an IMAGE GIFtag and the data.
static void imageTransfer(BigMem& m, Interp& I, uint32_t at, uint64_t bitblt, uint64_t pos, uint64_t reg,
                          const std::vector<uint8_t>& data) {
    const uint32_t dq = static_cast<uint32_t>((data.size() + 15) / 16);
    const uint32_t qwc = 1 + 4 + 1 + dq;
    m.w64(at, 0x60000000ull | qwc);                                  // ret
    m.w32(at + 8, 0x10000000u);
    m.w32(at + 12, 0x50000000u | qwc);                               // DIRECT
    m.w64(at + 16, (1ull << 60) | 4);                                // A+D, NLOOP 4
    m.w64(at + 24, 0xE);
    const uint64_t v[4] = {bitblt, pos, reg, 0};
    for (int i = 0; i < 4; ++i) { m.w64(at + 32 + i * 16, v[i]); m.w64(at + 40 + i * 16, 0x50 + i); }
    m.w64(at + 96, (2ull << 58) | (1ull << 15) | dq);                // IMAGE, EOP, NLOOP dq
    m.w64(at + 104, 0);
    std::memcpy(&m.b[at + 112 - kBase], data.data(), data.size());
    I.runChain(at);
}

static uint64_t bitbltbuf(uint32_t dbp, uint32_t dbw, uint32_t dpsm) {
    return (static_cast<uint64_t>(dbp) << 32) | (static_cast<uint64_t>(dbw) << 48) | (static_cast<uint64_t>(dpsm) << 56);
}
static uint64_t trxpos(uint32_t dx, uint32_t dy) { return (static_cast<uint64_t>(dx) << 32) | (static_cast<uint64_t>(dy) << 48); }
static uint64_t trxreg(uint32_t w, uint32_t h) { return w | (static_cast<uint64_t>(h) << 32); }

// Pixels packed the way IMAGE data carries them: LSB first, bpp bits each.
static std::vector<uint8_t> packPixels(const std::vector<uint32_t>& px, int bpp) {
    std::vector<uint8_t> out((px.size() * bpp + 7) / 8, 0);
    size_t bit = 0;
    for (uint32_t p : px) {
        for (int k = 0; k < bpp; ++k, ++bit)
            if ((p >> k) & 1) out[bit >> 3] |= static_cast<uint8_t>(1u << (bit & 7));
    }
    return out;
}

// Every PSM: what a transfer writes, readPixel gives back, at an unaligned base and offset.
static void testTransferRoundTrip() {
    const uint32_t psms[] = {gslm::PSMCT32, gslm::PSMCT24, gslm::PSMCT16, gslm::PSMCT16S, gslm::PSMT8,
                             gslm::PSMT4, gslm::PSMT8H, gslm::PSMT4HL, gslm::PSMT4HH};
    for (uint32_t psm : psms) {
        BigMem m; Interp I; I.memBias = m.bias();
        gslm::LocalMemory lm; I.lm = &lm;
        const int bpp = gslm::bitsPerPixel(psm);
        const uint32_t w = 64, h = 40, bp = 0x1234, bw = 4, dx = 5, dy = 3;
        std::vector<uint32_t> px(w * h);
        for (auto& p : px) p = bpp == 32 ? rnd() * 7u + rnd() : rnd() & ((1u << bpp) - 1);
        imageTransfer(m, I, kBase + 0x100, bitbltbuf(bp, bw, psm), trxpos(dx, dy), trxreg(w, h), packPixels(px, bpp));
        bool ok = !lm.xfer.active && lm.transfers == 1;
        for (uint32_t y = 0; y < h && ok; ++y)
            for (uint32_t x = 0; x < w && ok; ++x) ok = lm.readPixel(psm, bp, bw, dx + x, dy + y) == px[y * w + x];
        if (!ok) std::printf("  round trip failed for PSM 0x%02X\n", psm);
        CHECK(ok);
    }
}

// The game's pre-swizzled levels: 8-bit and 4-bit indices uploaded as PSMCT32 at W/2 x H/2 and
// W/2 x H/4 (texTransResolve 0x40077E58 / 0x40077F38) and read back in their own PSM must match
// the NTO2 loader's deswizzle (corpus-verified, manager/asset/gs_swizzle_backend.h).
static void testSwizzledLevelsMatchNtoLoader() {
    for (int t4 = 0; t4 < 2; ++t4) {
        BigMem m; Interp I; I.memBias = m.bias();
        gslm::LocalMemory lm; I.lm = &lm;
        const uint32_t W = 256, H = 256, bp = 0x800;
        std::vector<uint8_t> src(t4 ? W * H / 2 : W * H);
        for (auto& b : src) b = static_cast<uint8_t>(rnd());
        const uint32_t rw = W / 2, rh = t4 ? H / 4 : H / 2;
        imageTransfer(m, I, kBase + 0x100, bitbltbuf(bp, rw / 64, gslm::PSMCT32), 0, trxreg(rw, rh), src);
        std::vector<uint8_t> oracle;
        if (t4) manager::gs_swizzle::deswizzleT4Level(src.data(), src.size(), W, H, oracle);
        else manager::gs_swizzle::deswizzleT8Level(src.data(), src.size(), W, H, oracle);
        const uint32_t psm = t4 ? gslm::PSMT4 : gslm::PSMT8;
        bool ok = oracle.size() == W * H;
        for (uint32_t y = 0; y < H && ok; ++y)
            for (uint32_t x = 0; x < W && ok; ++x) ok = lm.readPixel(psm, bp, W / 64, x, y) == oracle[y * W + x];
        if (!ok) std::printf("  swizzled %s level differs from the NTO2 deswizzle\n", t4 ? "T4" : "T8");
        CHECK(ok);
    }
}

static uint64_t tex0(uint32_t tbp, uint32_t tbw, uint32_t psm, uint32_t tw, uint32_t th, uint32_t cbp,
                     uint32_t cpsm, uint32_t csa, uint32_t cld) {
    return tbp | (static_cast<uint64_t>(tbw) << 14) | (static_cast<uint64_t>(psm) << 20) |
           (static_cast<uint64_t>(tw) << 26) | (static_cast<uint64_t>(th) << 30) | (1ull << 34) |
           (static_cast<uint64_t>(cbp) << 37) | (static_cast<uint64_t>(cpsm) << 51) |
           (static_cast<uint64_t>(csa) << 56) | (static_cast<uint64_t>(cld) << 61);
}

// A textured sprite drawn after a T8 upload and a CLUT load samples the CSM1 CLUT: the entry
// for index i is the one the NTO2 loader's unswizzlePSMT8CLUT puts at i.
static void testClutT8() {
    BigMem m; Interp I; I.memBias = m.bias();
    gslm::LocalMemory lm; I.lm = &lm;
    std::vector<Batch> out; I.out = &out;
    std::vector<uint32_t> clutRaster(256);
    for (auto& c : clutRaster) c = (rnd() & 0xFFFFFF) | ((rnd() % 0x81) << 24);
    imageTransfer(m, I, kBase + 0x100, bitbltbuf(0x3000, 1, gslm::PSMCT32), 0, trxreg(16, 16), packPixels(clutRaster, 32));
    std::vector<uint32_t> idx(16 * 16);
    for (uint32_t i = 0; i < 256; ++i) idx[i] = i;
    imageTransfer(m, I, kBase + 0x2000, bitbltbuf(0x2000, 2, gslm::PSMT8), 0, trxreg(16, 16), packPixels(idx, 8));
    I.writeReg(0x18, kXyofs);
    I.writeReg(0x06, tex0(0x2000, 2, gslm::PSMT8, 4, 4, 0x3000, gslm::PSMCT32, 0, 1));
    I.writeReg(0x00, 0x016);                                         // sprite, TME
    I.writeReg(0x05, xyz(0, 0));
    I.writeReg(0x05, xyz(16, 16));
    CHECK(out.size() == 1 && out[0].upload);
    if (out.empty() || !out[0].upload) return;
    const kernel::gslm::Decoded& d = *out[0].upload;
    CHECK(d.w == 16 && d.h == 16);
    uint8_t colors[256 * 4];
    std::memcpy(colors, clutRaster.data(), sizeof(colors));
    manager::unswizzlePSMT8CLUT(colors);
    bool ok = true;
    for (uint32_t i = 0; i < 256 && ok; ++i) {
        uint32_t e; std::memcpy(&e, colors + i * 4, 4);
        const uint32_t a = e >> 24;
        const uint32_t want = (e & 0xFFFFFF) | ((a >= 0x80 ? 0xFFu : a * 2) << 24);
        ok = d.rgba[i] == want;
    }
    CHECK(ok);
    // A primitive drawn before the texture existed is not an upload; neither is a render target.
    I.writeReg(0x06, tex0(0x2A00, 4, gslm::PSMCT32, 8, 8, 0, 0, 0, 0));
    I.writeReg(0x05, xyz(0, 0));
    I.writeReg(0x05, xyz(16, 16));
    CHECK(out.size() == 2 && !out[1].upload);
}

// 4-bit indices with a CT16 CLUT at CSA 2, and TEXA alpha for 16-bit entries.
static void testClutT4Csa() {
    BigMem m; Interp I; I.memBias = m.bias();
    gslm::LocalMemory lm; I.lm = &lm;
    std::vector<uint32_t> clutRaster(16 * 16);                       // 16x16 CT16 raster; CSA 2 = entries 32..47
    for (auto& c : clutRaster) c = rnd() & 0xFFFF;
    imageTransfer(m, I, kBase + 0x100, bitbltbuf(0x3000, 1, gslm::PSMCT16), 0, trxreg(16, 16), packPixels(clutRaster, 16));
    std::vector<uint32_t> idx(32 * 16);
    for (uint32_t i = 0; i < idx.size(); ++i) idx[i] = i & 15;
    imageTransfer(m, I, kBase + 0x2000, bitbltbuf(0x2000, 2, gslm::PSMT4), 0, trxreg(32, 16), packPixels(idx, 4));
    // CSA 2 with a 4-bit texture loads 16 entries from the 8x2 image at CBP into entries 32..47.
    const uint64_t t = tex0(0x2000, 2, gslm::PSMT4, 5, 4, 0x3000, gslm::PSMCT16, 2, 1);
    I.writeReg(0x06, t);
    const uint64_t texa = 0x40ull | (0x7Full << 32);
    std::vector<uint32_t> rgba; uint32_t w = 0, h = 0;
    lm.decode(t, texa, rgba, w, h);
    CHECK(w == 32 && h == 16);
    bool ok = true;
    for (uint32_t i = 0; i < 16 && ok; ++i) {
        const uint32_t c = clutRaster[(i >> 3) * 16 + (i & 7)];      // 8x2 image, row = i >> 3
        const uint32_t a = (c & 0x8000) ? 0x7F : 0x40;
        const uint32_t want = ((c & 0x1F) << 3) | (((c >> 5) & 0x1F) << 11) | (((c >> 10) & 0x1F) << 19) | ((a * 2) << 24);
        ok = rgba[i] == want;
    }
    CHECK(ok);
}

// XDIR 2: a local-to-local copy between two PSMs of the same width moves the pixels.
static void testLocalCopy() {
    BigMem m; Interp I; I.memBias = m.bias();
    gslm::LocalMemory lm; I.lm = &lm;
    std::vector<uint32_t> px(32 * 32);
    for (auto& p : px) p = rnd() * 3u;
    imageTransfer(m, I, kBase + 0x100, bitbltbuf(0x100, 1, gslm::PSMCT32), 0, trxreg(32, 32), packPixels(px, 32));
    I.writeReg(0x50, 0x100ull | (1ull << 16) | bitbltbuf(0x900, 2, gslm::PSMCT32));
    I.writeReg(0x51, trxpos(8, 4));
    I.writeReg(0x52, trxreg(32, 32));
    I.writeReg(0x53, 2);
    bool ok = true;
    for (uint32_t y = 0; y < 32 && ok; ++y)
        for (uint32_t x = 0; x < 32 && ok; ++x) ok = lm.readPixel(gslm::PSMCT32, 0x900, 2, 8 + x, 4 + y) == px[y * 32 + x];
    CHECK(ok);
}

// image() in random pieces against data64() a unit at a time: the same memory, clocks, generations and change count.
static void testImageMatchesData64() {
    using kernel::gslm::LocalMemory;
    const uint32_t psms[] = {0, 1, 2, 10, 19, 20, 27, 36, 44};
    uint32_t seed = 1;
    const auto rnd = [&seed] {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 8;
    };
    LocalMemory a, b;
    uint64_t ca = 1, cb = 1;
    a.clock = &ca;
    b.clock = &cb;
    std::vector<uint8_t> d(1 << 18);
    for (int i = 0; i < 900; ++i) {
        if (i % 3 == 0)  // the same data again leaves most pixels as they are
            for (uint8_t& v : d)
                v = static_cast<uint8_t>(rnd());
        if (i % 50 == 20) {
            a.snapshot();
            b.snapshot();
        }
        if (i % 50 == 40) {
            a.restoreSnapshot();
            b.restoreSnapshot();
        }
        uint32_t psm = psms[rnd() % 9], rw = 1 + rnd() % 256, rh = 1 + rnd() % 64;
        uint32_t x = rnd() % ((i & 8) ? 2048 : 64), y = rnd() % ((i & 8) ? 2048 : 64);
        if (i & 1) {  // whole blocks
            psm = (i & 2) ? 20 : 0;
            rw = (rw & ~31u) + 32;
            x &= ~31u;
            if (i & 4)
                y &= ~15u;
        }
        const uint64_t bitblt = (static_cast<uint64_t>(rnd() & 0x3FFF) << 32) |
                                (static_cast<uint64_t>(rnd() % 17) << 48) | (static_cast<uint64_t>(psm) << 56);
        const uint64_t pos = (static_cast<uint64_t>(x) << 32) | (static_cast<uint64_t>(y) << 48);
        const uint64_t size = rw | (static_cast<uint64_t>(rh) << 32);
        a.trxdir(bitblt, pos, size, 0);
        b.trxdir(bitblt, pos, size, 0);
        const size_t units = static_cast<size_t>(rw) * rh / 2 + 1;
        for (size_t u = 0; u < units;) {
            const size_t n = (std::min)(units - u, static_cast<size_t>((i & 16) ? 1 + rnd() % 300 : units));
            a.image(&d[u * 8], n);
            for (size_t k = 0; k < n; ++k) {
                uint64_t v;
                std::memcpy(&v, &d[(u + k) * 8], 8);
                b.data64(v);
            }
            u += n;
        }
        CHECK(ca == cb && a.mut == b.mut && a.pageGen == b.pageGen && a.pageClock == b.pageClock);
        if (i % 10 == 0)
            CHECK(a.w == b.w);
    }
    CHECK(a.w == b.w && a.pixelsWritten == b.pixelsWritten);
}

int main() {
    testImageMatchesData64();
    testAdSprite();
    testPackedStrip();
    testFanFlatAdc();
    testCallUnpackReglist();
    testTransferRoundTrip();
    testSwizzledLevelsMatchNtoLoader();
    testClutT8();
    testClutT4Csa();
    testLocalCopy();
    std::printf("%d checks, %d failed\n", g_run, g_fail);
    return g_fail == 0 ? 0 : 1;
}
