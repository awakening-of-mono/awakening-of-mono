#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "particle_effect_struct.h"
#include "../../kernel/render/gif_interp_backend.h"
#include <bgfx/bgfx.h>
#include <SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <unordered_map>
#include <vector>
#include "../asset/nto_loader.h"
#include "../asset/nto_live_backend.h"
#include "../tex/texture_enhance_backend.h"
#include "../geometry/gs_mesh_backend.h"
#include "../lighting/fog_backend.h"
#include "particle_interp_backend.h"
#include "../../kernel/render/dl_backend.h"
#include "../../gamecore/effects/glow_slot_struct.h"

namespace manager {

struct ParticleVu1Backend {
    static constexpr uint32_t kMicroCodeTable = cell::manager::MicroCode;  // transMicroCode's table
    static constexpr uint32_t kMicroCodeCache = cell::manager::vuSlots;    // transMicroCode's per-layer cache
    static constexpr uint32_t kFrameBufferCell =
        cell::manager::ptclmanFrameBufferCell;  // ptclmanBuildEnvPacket's ref source

    struct Vertex {
        float px, py, pz, nx, ny, nz, u, v;
        uint32_t rgba;
    };

    // VU1 data memory (1024 quadwords) and the VIF1 double-buffer registers.
    alignas(16) uint32_t mem[1024 * 4] = {};
    uint32_t base = 0, ofst = 0, tops = 0;
    bool dbf = false;

    // GS context-1 registers the DIRECT A+D writes set.
    uint64_t test1 = 0, clamp1 = 0, alpha1 = 0;

    int32_t layerTexObj[64] = {};                      // texTransRequest, per DL layer
    std::map<uint32_t, bgfx::TextureHandle> texByNto;  // by NTO2 header address
    // A palettized texture is created mutable with the CLUT its texels were decoded with, so the
    // CLUT the game animates (texTransResolve uploads rec+0x0C) re-decodes it.
    struct Palettized {
        uint32_t size = 0, w = 0, h = 0;
        std::vector<uint8_t> clut;
    };
    std::unordered_map<uint32_t, Palettized> palettizedByNto;
    // The texture-pack replacement drawn for an NTO2 of texByNto, for the CLUT it was last decoded with.
    std::unordered_map<uint32_t, bgfx::TextureHandle> packByNto;
    std::unordered_map<uint32_t, texenh::Pending> upWaitByNto;  // an upscale for it still being made
    uint32_t packGen = 0;                                       // texenh::generation() the maps were built under
    uint32_t loggedModes = 0;

    // A texture whose NTO2 block went onto a free list (dropRange), kept until no queued draw can still hold its
    // handles (GsMeshBackend::queueGen).
    struct Retired {
        uint32_t nto = 0;
        bgfx::TextureHandle h = BGFX_INVALID_HANDLE;
        bool palettized = false;
        Palettized pal;
        bgfx::TextureHandle pack = BGFX_INVALID_HANDLE;
        bool waiting = false;
        texenh::Pending wait;
        uint32_t gen = 0;
    };
    std::vector<Retired> retired;
    // Takes the texture at `nto` out of the maps.
    Retired take(uint32_t nto, bgfx::TextureHandle h) {
        Retired r;
        r.nto = nto;
        r.h = h;
        if (auto p = palettizedByNto.find(nto); p != palettizedByNto.end()) {
            r.palettized = true;
            r.pal = std::move(p->second);
            palettizedByNto.erase(p);
        }
        if (auto k = packByNto.find(nto); k != packByNto.end()) {
            r.pack = k->second;
            packByNto.erase(k);
        }
        if (auto w = upWaitByNto.find(nto); w != upWaitByNto.end()) {
            r.waiting = true;
            r.wait = std::move(w->second);
            upWaitByNto.erase(w);
        }
        return r;
    }
    void reap() {
        const uint32_t gen = getGsMeshBackend().queueGen;
        size_t keep = 0;
        for (size_t i = 0; i < retired.size(); ++i) {
            Retired& r = retired[i];
            if (r.gen == gen) {
                retired[keep++] = std::move(r);
                continue;
            }
            if (bgfx::isValid(r.pack))
                texenh::release(r.pack);
            if (r.h.idx != white().idx) {
                ntohalf::forget(r.h);
                bgfx::destroy(r.h);
            }
        }
        retired.resize(keep);
    }
    // A heap range linked free (aomcc_heapBlockFreed): the address can next hold another texture.
    void dropRange(uint32_t lo, uint32_t hi) {
        if (!retired.empty())
            reap();
        for (auto it = texByNto.lower_bound(lo); it != texByNto.end() && it->first < hi; it = texByNto.erase(it)) {
            retired.push_back(take(it->first, it->second));
            retired.back().gen = getGsMeshBackend().queueGen;
        }
    }
    // A garbage move of the NTO2 block (garbageNtoCallBack) copies it unchanged: its decode follows it. The slide
    // frees the vacated range first, which may hold the old header.
    void moveTexture(uint32_t oldNto, uint32_t newNto) {
        if (oldNto == 0 || newNto == 0 || oldNto == newNto)
            return;
        Retired r;
        if (auto it = texByNto.find(oldNto); it != texByNto.end()) {
            r = take(oldNto, it->second);
            texByNto.erase(it);
        } else {
            auto f = std::find_if(retired.rbegin(), retired.rend(), [&](const Retired& e) { return e.nto == oldNto; });
            if (f == retired.rend())
                return;
            r = std::move(*f);
            retired.erase(std::next(f).base());
        }
        dropRange(newNto, newNto + 1);
        texByNto.emplace(newNto, r.h);
        if (r.palettized)
            palettizedByNto.emplace(newNto, std::move(r.pal));
        if (bgfx::isValid(r.pack))
            packByNto.emplace(newNto, r.pack);
        if (r.waiting)
            upWaitByNto.emplace(newNto, std::move(r.wait));
    }

    static uint32_t rd32(uint32_t a) { return *::kernel::ps2mem::ps2ptr<uint32_t>(a); }
    static bgfx::TextureHandle white() {
        static bgfx::TextureHandle s_white = BGFX_INVALID_HANDLE;
        if (!bgfx::isValid(s_white)) {
            static const uint8_t kWhite[4] = {0xFF, 0xFF, 0xFF, 0xFF};
            s_white = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_NONE,
                                            bgfx::copy(kWhite, 4));
        }
        return s_white;
    }
    float memf(uint32_t qw, int lane) const {
        float f;
        std::memcpy(&f, &mem[(qw & 1023u) * 4 + lane], 4);
        return f;
    }

    void noteTexture(int32_t texObj) {
        const int32_t layer = ::kernel::iosDlGetLayer();
        if (layer >= 0 && layer < 64)
            layerTexObj[layer] = texObj;
    }

    // A DMA ADDR is the source address & 0x0FFFFFFF (4006DC98 masks the frame-buffer cell,
    // 4006DA80 masks the vertex list). Heap addresses come back through fromMasked; the one
    // module-resident source is the ptclmanFrameInit buffer named by 0x4030FBC4.
    static uint32_t dmaAddr(uint32_t addr) {
        const uint32_t cell = rd32(kFrameBufferCell);
        if (addr == (cell & 0x0FFFFFFFu))
            return cell;
        return ::kernel::ps2mem::fromMasked(addr);
    }

    bgfx::TextureHandle texture(int32_t texObj) {
        if (packGen != texenh::generation()) {
            packGen = texenh::generation();
            for (const auto& e : packByNto)
                texenh::release(e.second);
            for (const auto& e : texByNto)
                if (e.second.idx != white().idx) {
                    ntohalf::forget(e.second);
                    bgfx::destroy(e.second);
                }
            packByNto.clear();
            texByNto.clear();
            palettizedByNto.clear();
            upWaitByNto.clear();
        }
        if (texObj == 0)
            return white();
        const uint32_t nto = rd32(static_cast<uint32_t>(texObj) + 0x20u);
        const uint32_t xff = rd32(static_cast<uint32_t>(texObj) + 0x1cu);
        auto it = texByNto.find(nto);
        if (it != texByNto.end()) {
            refresh(nto, it->second);
            const auto w = upWaitByNto.find(nto);
            if (w != upWaitByNto.end())
                show(nto, texenh::choose(w->second, BGFX_SAMPLER_NONE));
            const auto pk = packByNto.find(nto);
            return pk != packByNto.end() ? pk->second : it->second;
        }
        bgfx::TextureHandle h = white();
        const uint8_t* p = ::kernel::ps2mem::ps2ptr<uint8_t>(nto);
        if (nto >= 0x100000u && xff >= 0x100000u && p[0] == 'N' && p[1] == 'T' && p[2] == 'O' && p[3] == '2') {
            NtoTexture tex;
            const uint32_t size = rd32(xff + 0x14u);
            if (loadNto(p, size, tex) && tex.width > 0) {
                const bool palettized = ntolive::clutBytes(tex.psm) != 0;
                const bgfx::TextureHandle t = ntohalf::uploadBase(tex, BGFX_INVALID_HANDLE, BGFX_SAMPLER_NONE);
                if (bgfx::isValid(t)) {
                    h = t;
                    if (palettized)
                        palettizedByNto[nto] = Palettized{size, tex.width, tex.height, tex.clut};
                }
                if (texenh::active() && bgfx::isValid(h))
                    repick(nto, p, size, tex);
            }
        }
        texByNto.emplace(nto, h);
        const auto pk = packByNto.find(nto);
        return pk != packByNto.end() ? pk->second : h;
    }

    void repick(uint32_t nto, const uint8_t* p, uint32_t size, const NtoTexture& t) {
        const texenh::UpSrc up{
            t.rgba.data(), t.rgba.size(), t.width, t.height, texture_upscale::Edge::Clamp, texture_upscale::Edge::Clamp,
            false,         false};
        texenh::Pending pending = texenh::prepare(p, size, t.clut.data(), t.clut.size(), t.rgba.data(),
                                                  BGFX_SAMPLER_NONE, "particle", t.alphaHi.empty() ? &up : nullptr);
        const auto old = packByNto.find(nto);
        if (old != packByNto.end()) {
            texenh::release(old->second);
            packByNto.erase(old);
        }
        upWaitByNto[nto] = std::move(pending);
        show(nto, texenh::choose(upWaitByNto[nto], BGFX_SAMPLER_NONE));
    }
    // `c` for the texture as it is now; while its upscale is made, the original is drawn.
    void show(uint32_t nto, const texenh::Choice& c) {
        if (c.wait)
            return;
        upWaitByNto.erase(nto);
        if (!c.valid())
            return;
        const auto old = packByNto.find(nto);
        if (old != packByNto.end()) {
            texenh::release(old->second);
            packByNto.erase(old);
        }
        packByNto.emplace(nto, c.h);
    }

    void refresh(uint32_t nto, bgfx::TextureHandle& h) {
        auto it = palettizedByNto.find(nto);
        if (it == palettizedByNto.end())
            return;
        Palettized& pz = it->second;
        const uint8_t* live = ntolive::clut(nto, pz.clut.size());
        if (!live || std::memcmp(live, pz.clut.data(), pz.clut.size()) == 0)
            return;
        NtoTexture tex;
        if (!::kernel::ps2mem::isMapped(nto, pz.size) ||
            !loadNto(::kernel::ps2mem::ps2ptr<uint8_t>(nto), pz.size, tex, live) || tex.width != pz.w ||
            tex.height != pz.h)
            return;
        pz.clut = tex.clut;
        h = ntohalf::uploadBase(tex, h, BGFX_SAMPLER_NONE);
        if (texenh::active())
            repick(nto, ::kernel::ps2mem::ps2ptr<uint8_t>(nto), pz.size, tex);
    }

    // ---- DMA / VIF1 -------------------------------------------------------------------------
    std::vector<uint32_t> vifDirect;  // Vif's DIRECT words, storage kept between chains
    struct Vif {
        ParticleVu1Backend& be;
        int32_t layer;
        uint32_t pendingCmd = 0;  // the code whose data the next words belong to
        uint32_t need = 0;        // words still owed to it
        uint32_t unpackAddr = 0, unpackWord = 0;
        bool stop = false;

        void code(uint32_t w) {
            const uint32_t cmd = (w >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) & ::kernel::gsp1::VIFCODE_CMD_MASK;
            const uint32_t imm = w & ::kernel::gsp1::VIFCODE_IMM_MASK;
            const uint32_t num = (w >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) & ::kernel::gsp1::VIFCODE_NUM_MASK;
            if ((cmd & ::kernel::gsp1::VIF_UNPACK) == ::kernel::gsp1::VIF_UNPACK) {
                if ((cmd & 0x0F) != 0x0C) {
                    stop = true;
                    return;
                }  // only V4-32 reaches here
                unpackAddr = (imm & ::kernel::gsp1::VIF_UNPACK_ADDR_MASK) +
                             ((imm & ::kernel::gsp1::VIF_UNPACK_FLG) ? be.tops : 0);
                unpackWord = 0;
                need = (num ? num : 256) * 4;
                pendingCmd = 0x6C;
                return;
            }
            switch (cmd) {
            case ::kernel::gsp1::VIF_NOP:
            case ::kernel::gsp1::VIF_STCYCL:
            case ::kernel::gsp1::VIF_STMOD:
            case ::kernel::gsp1::VIF_MSKPATH3:
            case ::kernel::gsp1::VIF_MARK:
            case ::kernel::gsp1::VIF_FLUSHE:
            case ::kernel::gsp1::VIF_FLUSH:
            case ::kernel::gsp1::VIF_FLUSHA:
                return;
            case ::kernel::gsp1::VIF_OFFSET:
                be.ofst = imm & 0x3FF;
                be.dbf = false;
                be.tops = be.base;
                return;
            case ::kernel::gsp1::VIF_BASE:
                be.base = imm & 0x3FF;
                return;
            case ::kernel::gsp1::VIF_MSCAL:
            case ::kernel::gsp1::VIF_MSCALF:
                be.run(imm, layer);
                return;  // MSCAL / MSCALF
            case ::kernel::gsp1::VIF_MSCNT:
                be.run(0xFFFFFFFFu, layer);
                return;  // MSCNT
            case ::kernel::gsp1::VIF_STMASK:
                pendingCmd = 0x20;
                need = 1;
                return;  // STMASK
            case ::kernel::gsp1::VIF_STROW:
            case ::kernel::gsp1::VIF_STCOL:
                pendingCmd = cmd;
                need = 4;
                return;
            case ::kernel::gsp1::VIF_MPG:
                pendingCmd = 0x4A;
                need = (num ? num : 256) * 2;
                return;
            case ::kernel::gsp1::VIF_DIRECT:
            case ::kernel::gsp1::VIF_DIRECTHL:
                pendingCmd = 0x50;
                need = (imm ? imm : 0x10000) * 4;
                be.vifDirect.clear();
                return;
            default:
                stop = true;
                return;
            }
        }
        void word(uint32_t w) {
            if (stop)
                return;
            if (need == 0) {
                code(w);
                return;
            }
            --need;
            if (pendingCmd == 0x6C) {
                be.mem[((unpackAddr + unpackWord / 4) & 1023u) * 4 + (unpackWord & 3)] = w;
                ++unpackWord;
            } else if (pendingCmd == 0x50) {
                be.vifDirect.push_back(w);
                if (need == 0)
                    be.gif(be.vifDirect);
            }
        }
    };

    void chain(int32_t target, int32_t layer) {
        if (layer < 0 || layer >= 32)
            return;
        if (static_cast<int32_t>(rd32(kMicroCodeCache + static_cast<uint32_t>(layer) * 4u)) != 7)
            return;
        const uint32_t prog = rd32(kMicroCodeTable + 7u * 4u);
        if (static_cast<uint32_t>(target) == prog || target == 0)
            return;
        Vif vif{*this, layer};
        uint32_t tagAddr = static_cast<uint32_t>(target);
        for (int guard = 0; guard < 4096 && !vif.stop; ++guard) {
            const uint32_t w0 = rd32(tagAddr), w1 = rd32(tagAddr + 4);
            const uint32_t id = (w0 >> ::kernel::gsp1::DMATAG_ID_SHIFT) & ::kernel::gsp1::DMATAG_ID_MASK,
                           qwc = w0 & ::kernel::gsp1::DMATAG_QWC_MASK;
            vif.word(rd32(tagAddr + 8));
            vif.word(rd32(tagAddr + 12));
            uint32_t data = tagAddr + 16, next = tagAddr + 16 + qwc * 16;
            if (id == 3) {
                data = dmaAddr(w1 & 0x0FFFFFFFu);
                next = tagAddr + 16;
            } else if (id != 1 && id != 6)
                break;  // only cnt / ref / ret occur
            for (uint32_t i = 0; i < qwc * 4 && !vif.stop; ++i)
                vif.word(rd32(data + i * 4));
            if (id == 6)
                break;
            tagAddr = next;
        }
    }

    // DIRECT: one GIF A+D packet (PACKED, REGS = 0xE) setting context-1 registers.
    void gif(const std::vector<uint32_t>& d) {
        if (d.size() < 4)
            return;
        const uint64_t tag = d[0] | (static_cast<uint64_t>(d[1]) << 32);
        const uint32_t nloop = static_cast<uint32_t>(tag & ::kernel::gsp1::GIFTAG_NLOOP_MASK);
        for (uint32_t i = 0; i < nloop && (i + 2) * 4 <= d.size(); ++i) {
            const uint32_t* q = &d[(i + 1) * 4];
            const uint64_t data = q[0] | (static_cast<uint64_t>(q[1]) << 32);
            switch (q[2] & 0xFF) {
            case ::kernel::gsp1::R_TEST_1:
                test1 = data;
                break;
            case ::kernel::gsp1::R_CLAMP_1:
                clamp1 = data;
                break;
            case ::kernel::gsp1::R_ALPHA_1:
                alpha1 = data;
                break;
            default:
                break;
            }
        }
    }

    // ---- microcode 7 --------------------------------------------------------------------------
    // MSCALF 0 runs the 0x0000 block, which only loads constants from data memory; MSCNT runs the
    // 0x0088 dispatcher on the batch at TOP.
    void run(uint32_t addr, int32_t layer) {
        const uint32_t top = tops;
        tops = dbf ? base : base + ofst;  // VIF1 double buffer
        dbf = !dbf;
        if (addr == 0)
            return;
        batch(top, layer);
    }

    // ftoi0 of (rgb*255, a*128); mode 7 clamps rgb to [0, 255] first (minii/maxx @0x17E8).
    static uint32_t gsColor(const float c[4], bool clampRgb) {
        auto b = [](float f) { return static_cast<uint32_t>(static_cast<int32_t>(f)) & 0xFFu; };
        auto k = [clampRgb](float f) { return clampRgb ? (f < 0.0f ? 0.0f : (255.0f < f ? 255.0f : f)) : f; };
        return b(k(c[0] * 255.0f)) | (b(k(c[1] * 255.0f)) << 8) | (b(k(c[2] * 255.0f)) << 16) |
               (b(c[3] * 128.0f) << 24);
    }

    // The data memory a batch reads besides its records (frame_interpolation rebuilds a batch from it).
    using Rec = ParticleInterp::Rec;
    struct Params {
        int32_t mode = 0;
        float U = 0.0f, V = 0.0f;
        float cam[4][4] = {};  // 0..3: the view
        float eye[4] = {};     // 16
        float mtx[4][4] = {};  // 18..21
        float one[4] = {};     // 23
        float light[4] = {};   // 26
        float lp[4] = {};      // 27
    };
    Params params() const {
        Params p;
        p.mode = static_cast<int32_t>(mem[22 * 4]);
        p.U = memf(24, 0);
        p.V = memf(24, 1);
        for (int l = 0; l < 4; ++l) {
            for (int r = 0; r < 4; ++r) {
                p.cam[r][l] = memf(static_cast<uint32_t>(r), l);
                p.mtx[r][l] = memf(18 + static_cast<uint32_t>(r), l);
            }
            p.eye[l] = memf(16, l);
            p.one[l] = memf(23, l);
            p.light[l] = memf(26, l);
            p.lp[l] = memf(27, l);
        }
        return p;
    }

    static void litFan(const Params& pm, const float ctr[4], const float c16[3], const float c17[3], const float c18[3],
                       const float c19[3], const float col[4], std::vector<Vertex>& tri, float U, float V) {
        const float L[3] = {pm.light[0], pm.light[1], pm.light[2]};
        const float P[4] = {pm.lp[0], pm.lp[1], pm.lp[2], pm.lp[3]};
        auto term = [&](const float d[3]) {
            const float x = d[0] * L[0], y = d[1] * L[1], z = d[2] * L[2];
            float t = ((x + y + P[3] * z) + P[3]) * 0.5f;
            if (1.0f < t)
                t = 1.0f;
            t = t * t;
            return t * P[1] + P[0];
        };
        auto rgba = [&](float k) {
            auto b = [](float f) { return static_cast<uint32_t>(static_cast<int32_t>(f)) & 0xFFu; };
            return b(col[0] * 255.0f * k) | (b(col[1] * 255.0f * k) << 8) | (b(col[2] * 255.0f * k) << 16) |
                   (b(col[3] * 128.0f) << 24);
        };
        auto unit = [&](const float c[3], float o[3], float sign) {
            const float d[3] = {ctr[0] - c[0], ctr[1] - c[1], ctr[2] - c[2]};
            const float q = 1.0f / std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            for (int k = 0; k < 3; ++k)
                o[k] = (sign < 0.0f) ? 0.0f - d[k] * q : d[k] * q;
        };
        // vf11 lane k = data memory 23.k * data memory k.z (0x0038..68).
        const float eye[3] = {pm.one[0] * pm.cam[0][2], pm.one[1] * pm.cam[1][2], pm.one[2] * pm.cam[2][2]};
        float d24[3], d23[3], d22[3], d21[3];
        unit(c16, d24, 1.0f);
        unit(c16, d22, -1.0f);
        unit(c17, d23, 1.0f);
        unit(c17, d21, -1.0f);
        const uint32_t kc = rgba(term(eye));
        const uint32_t k16 = rgba(term(d24)), k17 = rgba(term(d23));
        const uint32_t k19 = rgba(term(d22)), k18 = rgba(term(d21));
        const float hu = U * 0.5f, hv = V * 0.5f;
        auto v = [&](const float* p, float u, float t, uint32_t c) {
            tri.push_back({p[0], p[1], p[2], 0.0f, 0.0f, 0.0f, u, t, c});
        };
        v(ctr, hu, hv, kc);
        v(c16, 0, 0, k16);
        v(c17, U, 0, k17);
        v(ctr, hu, hv, kc);
        v(c17, U, 0, k17);
        v(c19, U, V, k19);
        v(ctr, hu, hv, kc);
        v(c19, U, V, k19);
        v(c18, 0, V, k18);
        v(ctr, hu, hv, kc);
        v(c18, 0, V, k18);
        v(c16, 0, 0, k16);
    }

    static bool modeBuilt(int32_t mode) { return (mode >= 1 && mode <= 5) || mode == 7; }

    // Microcode 7's records to triangles, from `p` (the batch's data memory).
    static void build(const Params& p, const Rec* recs, uint32_t count, std::vector<Vertex>& tri) {
        const int32_t mode = p.mode;
        const float U = p.U, V = p.V;
        tri.clear();
        tri.reserve(count * 6);
        auto vtx = [&](const float x[3], float u, float v, uint32_t c) {
            tri.push_back({x[0], x[1], x[2], 0.0f, 0.0f, 0.0f, u, v, c});
        };
        // 0x0670's two triangles: (16,17,18) and (17,18,19), STQ (0,0) (U,0) (0,V) (U,V);
        // mode 7 (0x1990) offsets them by the record's atlas cell origin (u0, v0).
        auto quad = [&](const float c16[3], const float c17[3], const float c18[3], const float c19[3], uint32_t c,
                        float u0, float v0) {
            vtx(c16, u0, v0, c);
            vtx(c17, u0 + U, v0, c);
            vtx(c18, u0, v0 + V, c);
            vtx(c17, u0 + U, v0, c);
            vtx(c18, u0, v0 + V, c);
            vtx(c19, u0 + U, v0 + V, c);
        };
        for (uint32_t i = 0; i < count; ++i) {
            const float* const pos = recs[i].pos;
            const float* const col = recs[i].col;
            const float* const sc = recs[i].sc;
            const uint32_t c = gsColor(col, mode == 7);
            if (mode == 1 || mode == 2 || mode == 4 || mode == 7) {
                // 0x01D0 / 0x02F0 / 0x0A88 / 0x1780: offsets (cos, sin) and (-sin, cos) scaled
                // by size/sqrt(2), through the camera axes (mode 1: vf09..vf11 from data memory
                // 0..2) or the packet matrix (modes 2, 4, 7: data memory 18..21, with row 3).
                const float s = pos[3] * 0x1.6a09e6p-1f;  // 0x3F3504F3
                const float a[2] = {p.one[0] * sc[0] * s, p.one[1] * sc[1] * s};
                const float b[2] = {(0.0f - sc[1]) * s, p.one[1] * sc[0] * s};
                float o1[3], o2[3];
                for (int k = 0; k < 3; ++k) {
                    if (mode == 1) {
                        // vf09 / vf10 lane k = data memory 23.k * data memory k.x / k.y (0x0028..68)
                        const float ax = p.one[k] * p.cam[k][0];
                        const float ay = p.one[k] * p.cam[k][1];
                        o1[k] = ax * a[0] + ay * a[1];
                        o2[k] = ax * b[0] + ay * b[1];
                    } else {
                        o1[k] = p.mtx[0][k] * a[0] + p.mtx[1][k] * a[1] + p.mtx[3][k];
                        o2[k] = p.mtx[0][k] * b[0] + p.mtx[1][k] * b[1] + p.mtx[3][k];
                    }
                }
                float c16[3], c17[3], c18[3], c19[3];
                for (int k = 0; k < 3; ++k) {
                    c17[k] = pos[k] + o1[k];
                    c18[k] = pos[k] - o1[k];
                    c16[k] = pos[k] + o2[k];
                    c19[k] = pos[k] - o2[k];
                }
                if (mode == 4)
                    litFan(p, pos, c16, c17, c18, c19, col, tri, U, V);
                else if (mode == 7)
                    quad(c16, c17, c18, c19, c, sc[2], sc[3]);
                else
                    quad(c16, c17, c18, c19, c, 0.0f, 0.0f);
            } else if (mode == 3 || mode == 5) {
                // 0x0410 / 0x0BA8: a streak from the head (rec+0) to the tail (rec+2), half size wide,
                // facing the eye at data memory 16. Mode 5 lights it through 0x0E48, mode 4's fan,
                // around the corners' mean (0x0DD8..0x0E10).
                const float* head = pos;
                const float tail[3] = {sc[0], sc[1], sc[2]};
                const float half = pos[3] * 0.5f;
                const float d[3] = {head[0] - tail[0], head[1] - tail[1], head[2] - tail[2]};
                const float eye[3] = {p.eye[0], p.eye[1], p.eye[2]};
                auto cross = [](const float x[3], const float y[3], float o[3]) {
                    o[0] = x[1] * y[2] - y[1] * x[2];
                    o[1] = x[2] * y[0] - y[2] * x[0];
                    o[2] = x[0] * y[1] - y[0] * x[1];
                };
                const float he[3] = {head[0] - eye[0], head[1] - eye[1], head[2] - eye[2]};
                const float te[3] = {tail[0] - eye[0], tail[1] - eye[1], tail[2] - eye[2]};
                float a[3], b[3];
                cross(he, d, a);
                cross(te, d, b);
                const float qa = half / std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
                const float qb = half / std::sqrt(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]);
                float c16[3], c17[3], c18[3], c19[3];
                for (int k = 0; k < 3; ++k) {
                    c16[k] = head[k] + a[k] * qa;
                    c17[k] = head[k] - a[k] * qa;
                    c18[k] = tail[k] + b[k] * qb;
                    c19[k] = tail[k] - b[k] * qb;
                }
                if (mode == 5) {
                    float ctr[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                    for (int k = 0; k < 3; ++k)
                        ctr[k] = (((c16[k] + c17[k]) + c18[k]) + c19[k]) * 0.25f;
                    litFan(p, ctr, c16, c17, c18, c19, col, tri, U, V);
                } else {
                    quad(c16, c17, c18, c19, c, 0.0f, 0.0f);
                }
            }
        }
    }

    // 0x0088: vi05 = count (header qw0 .w & 0x7FFF); the records start at TOP+2, 3 qw each;
    // mode = data memory 22.x (ptclmanBuildEnvPacket's texState).
    void batch(uint32_t top, int32_t layer) {
        const uint32_t count = mem[(top & 1023u) * 4 + 3] & 0x7FFFu;
        const Params p = params();
        if (!modeBuilt(p.mode)) {
            if (!(loggedModes & (1u << (p.mode & 31)))) {
                loggedModes |= 1u << (p.mode & 31);
                SDL_Log("[ptcl-vu1] microcode-7 mode %d has no host equivalent yet; batch "
                        "skipped",
                        p.mode);
            }
            return;
        }
        GsMeshBackend& mesh = getGsMeshBackend();
        if (arenaFrame != mesh.frameNo) {
            arenaFrame = mesh.frameNo;
            arenaUsed = 0;
            poolFrame = ~0u;
        }
        if (arenaUsed == arena.size())
            arena.emplace_back();
        const size_t slot = arenaUsed;
        Batch& bt = arena[slot];
        bt.recs.resize(count);
        uint32_t rec = top + 2;
        for (uint32_t i = 0; i < count; ++i, rec += 3)
            for (int l = 0; l < 4; ++l) {
                bt.recs[i].pos[l] = memf(rec, l);
                bt.recs[i].col[l] = memf(rec + 1, l);
                bt.recs[i].sc[l] = memf(rec + 2, l);
            }
        build(p, bt.recs.data(), count, bt.tri);
        if (bt.tri.empty())
            return;
        bt.p = p;
        bt.keep = mesh.holdTicks && !ParticleInterp::disabled();
        bt.turns = facesCamera(p);
        bt.facing = bt.keep && bt.turns;
        bt.glow = ofWeakPointGlow(bt.recs);
        // The header's xyz is the GIFtag the microcode stores ahead of the vertices (0x00D0/D8);
        // its PRIM (bits 47..57) carries FGE, which ptclmanBuildVtxPacket sets for every mode but 6.
        const uint64_t tag = mem[(top & 1023u) * 4] | (static_cast<uint64_t>(mem[(top & 1023u) * 4 + 1]) << 32);
        ++arenaUsed;
        submit(slot, layer, ((tag >> ::kernel::gsp1::GIFTAG_PRIM_SHIFT) & ::kernel::gsp1::PRIM_FGE) != 0);
        if (bt.keep)
            noteIds(slot);
    }

    // frame_interpolation: a card offset by the packet matrix (modes 2, 4 and 7) turns with the camera when the
    // matrix's rows lie in the tick's view plane; mode 1 offsets along the camera axes, modes 3 and 5 face the eye.
    static bool facesCamera(const Params& p) {
        if (p.mode == 1 || p.mode == 3 || p.mode == 5)
            return true;
        for (int r : {0, 1, 3}) {
            const float* m = p.mtx[r];
            const float len = std::sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
            const float z = m[0] * p.cam[0][2] + m[1] * p.cam[1][2] + m[2] * p.cam[2][2];
            if (std::fabs(z) > 1.0e-3f * len + 1.0e-6f)
                return false;
        }
        return true;
    }

    // soft_particles: a batch of a weak point's glow (boot_weakpoint_effect's emitters, and the hit's), told by a
    // record holding the position of one of their live particles, bit for bit.
    static bool ofWeakPointGlow(const std::vector<Rec>& recs) {
        namespace ps2 = ::kernel::ps2mem;
        static constexpr int kSlots = 8;  // init_weakpoint_effect
        const ::gamecore::GlowSlot* slots = ps2::ps2ptr<const ::gamecore::GlowSlot>(::cell::gamecore::glowSlots);
        // `link`: what the emitter was booted with, so one the slot no longer owns is never taken for it.
        auto holds = [&recs](const ::gamecore::GlowEmitter& e, const void* link) {
            const uint32_t addr = static_cast<uint32_t>(e.emitter);
            if (e.emitterId == 0 || addr == 0 || !ps2::isMapped(addr, sizeof(::manager::ParticleEmitter)))
                return false;
            const ::manager::ParticleEmitter* em = ps2::ps2ptr<const ::manager::ParticleEmitter>(addr);
            if (static_cast<uint32_t>(em->subLink) != static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(link)))
                return false;
            const ::manager::ParticleList& list = em->particles;
            uint32_t at = list.head.addr;
            for (int32_t i = 0; i < list.count && at != 0 && ps2::isMapped(at, kPoolStride); ++i) {
                const ::manager::ParticleRecord* q = ps2::ps2ptr<const ::manager::ParticleRecord>(at);
                if (q->life != 0.0f && posKey(q->pos) == posKey(recs[0].pos))
                    return true;
                at = q->next.addr;
            }
            return false;
        };
        for (int i = 0; i < kSlots; ++i) {
            for (const ::gamecore::GlowEmitter& e : slots[i].emitter1C)
                if (holds(e, &e))
                    return true;
            if (holds(slots[i].hitEmitter, &slots[i]))
                return true;
        }
        return false;
    }

    // The pool index of each record: the live pool record whose position is the record's, bit for bit
    // (particleBatchTransform, particleRenderWithClamp and particleProcessLoop copy it unchanged).
    struct PosKey {
        uint32_t x, y, z;
        bool operator==(const PosKey& o) const { return x == o.x && y == o.y && z == o.z; }
    };
    struct PosHash {
        size_t operator()(const PosKey& k) const {
            return (static_cast<size_t>(k.x) * 0x9E3779B1u) ^ (static_cast<size_t>(k.y) * 0x85EBCA77u) ^
                   (static_cast<size_t>(k.z) * 0xC2B2AE3Du);
        }
    };
    static constexpr uint32_t kPoolRecords = 800, kPoolStride = 0xB0;  // init_particle_manager
    std::unordered_map<PosKey, int32_t, PosHash> poolByPos;            // -2: two live records share the position
    uint32_t poolFrame = ~0u, poolBatch = ~0u;
    static PosKey posKey(const float* pos) {
        PosKey k;
        std::memcpy(&k.x, &pos[0], 4);
        std::memcpy(&k.y, &pos[1], 4);
        std::memcpy(&k.z, &pos[2], 4);
        return k;
    }
    void scanPool() {
        poolByPos.clear();
        const uint32_t base = rd32(cell::manager::particlePoolBase);
        if (base == 0 || !::kernel::ps2mem::isMapped(base, kPoolRecords * kPoolStride))
            return;
        for (uint32_t i = 0; i < kPoolRecords; ++i) {
            const float* r = ::kernel::ps2mem::ps2ptr<const float>(base + i * kPoolStride);
            if (r[0x40 / 4] == 0.0f)  // life
                continue;
            auto [it, added] = poolByPos.try_emplace(posKey(r), static_cast<int32_t>(i));
            if (!added)
                it->second = -2;
        }
    }
    void noteIds(size_t slot) {
        GsMeshBackend& mesh = getGsMeshBackend();
        const Batch& bt = arena[slot];
        ParticleInterp::Noted n;
        n.slot = static_cast<uint32_t>(slot);
        n.mode = bt.p.mode;
        n.recs = bt.recs;
        n.ids.assign(bt.recs.size(), -1);
        n.ages.assign(bt.recs.size(), 0.0f);
        const uint32_t base = rd32(cell::manager::particlePoolBase);
        for (size_t i = 0; i < bt.recs.size(); ++i) {
            const PosKey k = posKey(bt.recs[i].pos);
            auto it = poolByPos.find(k);
            if ((it == poolByPos.end() || it->second < 0) && (poolFrame != mesh.frameNo || poolBatch != slot)) {
                scanPool();
                poolFrame = mesh.frameNo;
                poolBatch = static_cast<uint32_t>(slot);
                it = poolByPos.find(k);
            }
            if (it == poolByPos.end() || it->second < 0)
                continue;
            n.ids[i] = it->second;
            n.ages[i] = ::kernel::ps2mem::ps2ptr<const ::manager::ParticleRecord>(
                            base + static_cast<uint32_t>(it->second) * kPoolStride)
                            ->age;
        }
        mesh.particles.note(mesh.frameNo, std::move(n));
    }

    // The batch at the held tick's alpha: records between the ticks where paired, cards turned to the
    // camera the replay draws with. Null: the tick's own triangles.
    const std::vector<Vertex>* blended(size_t slot) {
        GsMeshBackend& m = getGsMeshBackend();
        const Batch& bt = arena[slot];
        const float t = m.rigid.alpha;
        if (!bt.keep || !(t < 1.0f))
            return nullptr;
        const ParticleInterp::Held* h = m.particles.heldFor(static_cast<uint32_t>(slot));
        if (!h && !bt.facing)
            return nullptr;
        Params q = bt.p;
        if (bt.facing) {
            const float* Vb = ::kernel::getGsPath1Backend().view0;
            float rt[3][3], rb[3][3], et[3], eb[3];
            for (int k = 0; k < 3; ++k)
                for (int j = 0; j < 3; ++j) {
                    rt[k][j] = bt.p.cam[k][j];
                    rb[k][j] = Vb[k * 4 + j];
                }
            for (int i = 0; i < 3; ++i) {
                et[i] = -(bt.p.cam[3][0] * rt[i][0] + bt.p.cam[3][1] * rt[i][1] + bt.p.cam[3][2] * rt[i][2]);
                eb[i] = -(Vb[12] * rb[i][0] + Vb[13] * rb[i][1] + Vb[14] * rb[i][2]);
            }
            for (int k = 0; k < 3; ++k) {
                for (int j = 0; j < 3; ++j)
                    q.cam[k][j] = rb[k][j];
                q.eye[k] = bt.p.eye[k] + (eb[k] - et[k]);
            }
            if (bt.p.mode == 2 || bt.p.mode == 4 || bt.p.mode == 7)
                for (int r : {0, 1, 3}) {
                    float w[3];
                    for (int j = 0; j < 3; ++j)
                        w[j] = bt.p.mtx[r][0] * rt[0][j] + bt.p.mtx[r][1] * rt[1][j] + bt.p.mtx[r][2] * rt[2][j];
                    for (int k = 0; k < 3; ++k)
                        q.mtx[r][k] = w[0] * rb[k][0] + w[1] * rb[k][1] + w[2] * rb[k][2];
                }
            ++m.particles.refacedBatches;
        }
        const std::vector<Rec>* recs = &bt.recs;
        if (h) {
            lerped.resize(bt.recs.size());
            for (size_t i = 0; i < bt.recs.size(); ++i)
                lerped[i] =
                    h->has[i] ? ParticleInterp::lerp(h->prev[i], bt.recs[i], std::max(t, 0.0f), bt.p.mode) : bt.recs[i];
            recs = &lerped;
            ++m.particles.blendedBatches;
        }
        build(q, recs->data(), static_cast<uint32_t>(recs->size()), scratch);
        return &scratch;
    }
    std::vector<Rec> lerped;
    std::vector<Vertex> scratch;

    // Vertex lists of the batches queued this frame (arenaFrame = GsMeshBackend::frameNo), reused
    // with their capacity once the layered replay of that frame has run.
    struct Batch {
        std::vector<Vertex> tri;
        Params p;
        std::vector<Rec> recs;
        bool keep = false;    // frame_interpolation: the tick is held
        bool facing = false;  // its cards turn with the camera
        bool turns = false;   // facesCamera
        bool glow = false;    // ofWeakPointGlow
    };
    std::vector<Batch> arena;
    size_t arenaUsed = 0;
    uint32_t arenaFrame = ~0u;

    void submit(size_t slot, int32_t layer, bool fge) {
        GsMeshBackend& mesh = getGsMeshBackend();
        if (!mesh.initialized)
            return;
        const int32_t texObj = (layer >= 0 && layer < 64) ? layerTexObj[layer] : 0;
        const bgfx::TextureHandle th = texture(texObj);
        // CLAMP_1 WMS/WMT: 1 = CLAMP. ALPHA_1 equation byte as ModelRenderer decodes it.
        uint32_t sflags = 0;
        if ((clamp1 & 3u) == 1u)
            sflags |= BGFX_SAMPLER_U_CLAMP;
        if (((clamp1 >> 2) & 3u) == 1u)
            sflags |= BGFX_SAMPLER_V_CLAMP;
        uint64_t blend = BGFX_STATE_BLEND_ALPHA;
        switch (alpha1 & 0xFFu) {
        case 0x48:
            blend = BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_ONE);
            break;
        case 0x42:
            blend = BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_ONE) |
                    BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_REVSUB);
            break;
        default:
            break;
        }
        // TEST_1 0x51011: ATST NEVER + AFAIL FB_ONLY writes colour and never Z; ZTE with GEQUAL
        // (host depth runs the other way, as for the models).
        uint64_t state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | blend;
        if (test1 & 0x10000u)
            state |= BGFX_STATE_DEPTH_TEST_LEQUAL;
        // Microcode 7's fog is mem25.w + mem25.x / w: ptclmanBuildEnvPacket's getFogFactor0() and
        // getFogFactor1() * the emitter's scale.
        const float fog0 = memf(25, 0), fog1 = memf(25, 3);
        const uint32_t eq = alpha1 & 0xFFu;
        const bool both = mesh.queueLayered(layer, [this, slot, th, sflags, state, fog0, fog1, fge, eq]() {
            const std::vector<Vertex>* verts = blended(slot);
            if (verts == nullptr)
                verts = &arena[slot].tri;
            GsMeshBackend& m = getGsMeshBackend();
            static bgfx::VertexLayout s_layout;
            if (s_layout.getStride() == 0) {
                s_layout.begin()
                    .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
                    .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
                    .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
                    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
                    .end();
            }
            const uint32_t n = static_cast<uint32_t>(verts->size());
            if (bgfx::getAvailTransientVertexBuffer(n, s_layout) < n)
                return;
            bgfx::TransientVertexBuffer tvb;
            bgfx::allocTransientVertexBuffer(&tvb, n, s_layout);
            std::memcpy(tvb.data, verts->data(), n * sizeof(Vertex));
            // ADD / REVSUB with GS alpha above 0x80: fs_textured writes Cs x As, the blend factor ONE.
            bool amp = false;
            if (eq == 0x48u || eq == 0x42u) {
                amp = ntohalf::isHalf(th);
                for (uint32_t k = 0; k < n && !amp; ++k)
                    amp = ((*verts)[k].rgba >> 24) > 0x80u;
            }
            const uint64_t st = amp ? (state & ~(BGFX_STATE_BLEND_MASK | BGFX_STATE_BLEND_EQUATION_MASK)) |
                                          ntohalf::ampBlend(eq == 0x42u)
                                    : state;
            // Bound only once the card's view is known: particleView, softView and modelView may submit draws of
            // their own (the particle buffer's depth reduction, a run's composite), and a submit takes the state set
            // before it.
            auto bindCard = [&]() {
                float ident[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
                bgfx::setTransform(ident);
                bgfx::setVertexBuffer(0, &tvb);
                bgfx::setTexture(0, m.s_texColor, th, sflags ? sflags : UINT32_MAX);
            };
            // PC enhancement (soft_particles): a Z-tested card fades over half the longest edge of
            // the batch's first triangle in front of the scene behind it. A card lying flat (its first triangle
            // within 25 degrees of level) keeps the hard test: it lies on the surface it would fade against (a
            // swimmer's rings and wake 0.03 over a lake's base layer), which the fade hides whole at a low camera.
            // A card that turns with the camera is never such a card. A weak point's glow stands in the hide it is
            // drawn on, nearer than the fade's range, and keeps the hard test too.
            ::kernel::GsVramBackend& vram = ::kernel::getGsVramBackend();
            const bool zTest = (state & BGFX_STATE_DEPTH_TEST_MASK) != 0;
            auto lyingFlat = [verts]() {
                const Vertex* t = verts->data();
                const float ax = t[1].px - t[0].px, ay = t[1].py - t[0].py, az = t[1].pz - t[0].pz;
                const float bx = t[2].px - t[0].px, by = t[2].py - t[0].py, bz = t[2].pz - t[0].pz;
                const float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
                const float l2 = nx * nx + ny * ny + nz * nz;
                return l2 > 0.0f && ny * ny >= 0.82f * l2;  // cos^2 25 degrees
            };
            const bool soft =
                vram.softParticles && zTest && n >= 3 && !arena[slot].glow && (arena[slot].turns || !lyingFlat());
            auto firstEdge = [verts]() {
                const Vertex* t = verts->data();
                float edge = 0.0f;
                for (int k = 0; k < 3; ++k) {
                    const Vertex &a = t[k], &b = t[(k + 1) % 3];
                    const float dx = a.px - b.px, dy = a.py - b.py, dz = a.pz - b.pz;
                    const float l = std::sqrt(dx * dx + dy * dy + dz * dz);
                    if (l > edge)
                        edge = l;
                }
                return edge;
            };
            // PC enhancement (particle_resolution = half): a card on the display goes into the particle buffer,
            // Z-tested in the shader against its reduced depth, which a soft card reads as well; one wholly outside
            // the view is not drawn.
            if (vram.probe.inBetween && arena[slot].tri.size() == n)
                vram.probeCards(&verts->data()->px, &arena[slot].tri.data()->px, sizeof(Vertex), n);
            bgfx::TextureHandle low = BGFX_INVALID_HANDLE;
            const bgfx::ViewId halfV = vram.particleView(low, eq == 0x42u, &verts->data()->px, sizeof(Vertex), n);
            if (halfV == ::kernel::GsVramBackend::kPtclDrop)
                return;
            if (halfV != ::kernel::GsVramBackend::kNoView) {
                if (soft) {
                    const float edge = firstEdge();
                    float proj4[4], ndc[2];
                    vram.softTerms(proj4, ndc);
                    if (edge > 0.0f)
                        getFogBackend().setDrawSoft(low, 0.5f * edge, proj4, ndc);
                }
                getFogBackend().setDrawAmp(amp);
                getFogBackend().setDrawSkipClear(true);
                getFogBackend().setDrawSceneDepth(low);
                const bool lean = ::kernel::GsVramBackend::ptclCardLean() && bgfx::isValid(vram.ptcl.cardLean) &&
                                  getFogBackend().nextDrawLean();
                getFogBackend().applyUniforms(fog0, fog1, fge);
                vram.particleCard(zTest);
                const uint64_t hs = (st & ~BGFX_STATE_DEPTH_TEST_MASK) | vram.particleCardDepthTest(zTest);
                bgfx::setState(hs);
                bindCard();
                AOM_DBG_DRAW(halfV, hs, n);
                bgfx::submit(halfV, lean ? vram.ptcl.cardLean : vram.ptcl.card);
                return;
            }
            bgfx::TextureHandle depth = BGFX_INVALID_HANDLE;
            const bgfx::ViewId view = soft ? vram.softView(depth) : vram.modelView(nullptr, nullptr, true);
            if (view == ::kernel::GsVramBackend::kNoView)
                return;
            if (bgfx::isValid(depth)) {
                const float edge = firstEdge();
                float proj4[4], ndc[2];
                vram.softTerms(proj4, ndc);
                if (edge > 0.0f)
                    getFogBackend().setDrawSoft(depth, 0.5f * edge, proj4, ndc);
            }
            getFogBackend().setDrawAmp(amp);
            // Every blend above keeps the target where the card's alpha is 0, and no card writes Z.
            getFogBackend().setDrawSkipClear(true);
            getFogBackend().applyUniforms(fog0, fog1, fge);
            bgfx::setState(st);
            bindCard();
            AOM_DBG_DRAW(view, st, n);
            bgfx::submit(view, m.texturedProgram);
        });
        mesh.layeredDraws.back().src = GsMeshBackend::kSrcParticle;
        if (both)
            mesh.parked.layeredDraws.back().src = GsMeshBackend::kSrcParticle;
    }
};

inline ParticleVu1Backend& getParticleVu1Backend() {
    static ParticleVu1Backend instance;
    return instance;
}

}  // namespace manager
