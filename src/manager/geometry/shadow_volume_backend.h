#pragma once

#include <SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <unordered_map>
#include <vector>
#include "gs_mesh_backend.h"
#include "../../kernel/render/gif_interp_backend.h"
#include "../render/colossus_shadow_backend.h"
#include "../../kernel/render/dl_backend.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/render/gs_path1_backend.h"
#include "../../kernel/render/gs_vram_backend.h"

namespace manager {

struct ShadowVolumeBackend {
    static constexpr uint32_t kMicroCodeTable = cell::manager::MicroCode;  // transMicroCode's table
    static constexpr uint32_t kMicroCodeCache = cell::manager::vuSlots;    // transMicroCode's per-layer cache

    // VU1 data memory (1024 quadwords) and the VIF1 registers the unpacks use.
    alignas(16) uint32_t mem[1024 * 4] = {};
    uint32_t base = 0, ofst = 0, tops = 0, top = 0;
    bool dbf = false;
    uint32_t cl = 1, wl = 1;

    // The last model packet chained into each layer while microcode 0 or 5 was resident.
    uint32_t lcmTarget[32] = {};
    int32_t lcmCode[32] = {};

    // The last packet iosDlChainTail chained into each layer, the GsMeshBackend frame and the
    // microcode resident there when it was chained (a later draw can load another into the layer).
    uint32_t indexedTarget[32] = {};
    uint32_t indexedFrame[32] = {};
    int32_t indexedCode[32] = {};

    // The init block's constants, kept across MSCNT.
    float vf05[4] = {};
    uint32_t vf06[4] = {}, vf07[4] = {};

    uint32_t loggedUnsupported = 0;

    static uint32_t rd32(uint32_t a) { return *::kernel::ps2mem::ps2ptr<uint32_t>(a); }
    const float* q(uint32_t qw) const { return reinterpret_cast<const float*>(&mem[(qw & 1023u) * 4]); }
    float f(uint32_t qw, int lane) const { return q(qw)[lane]; }
    void note(uint32_t bit, const char* what) {
        if (loggedUnsupported & bit)
            return;
        loggedUnsupported |= bit;
        SDL_Log("[shadow-vu1] %s: no host equivalent; the packet is skipped", what);
    }

    static bool isProgram(uint32_t target) {
        for (uint32_t k = 0; k < 13; ++k)
            if (target == rd32(kMicroCodeTable + k * 4u))
                return true;
        return false;
    }
    // A packet whose first tag carries DIRECT is a GS packet (gsRegBegin/gsRegEnd, a DC).
    static bool isGsPacket(uint32_t target) {
        return ((rd32(target + 8) >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) & 0x7E) == ::kernel::gsp1::VIF_DIRECT ||
               ((rd32(target + 12) >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) & 0x7E) == ::kernel::gsp1::VIF_DIRECT;
    }
    // A qwc-0 `ret` tag (transMicroCode's FLUSHA packet) carries no model data.
    static bool isEmptyRet(uint32_t target) {
        return (rd32(target) & ((::kernel::gsp1::DMATAG_ID_MASK << ::kernel::gsp1::DMATAG_ID_SHIFT) |
                                ::kernel::gsp1::DMATAG_QWC_MASK)) ==
               (static_cast<uint64_t>(::kernel::gsp1::DMA_RET) << ::kernel::gsp1::DMATAG_ID_SHIFT);
    }

    void chain(int32_t target, int32_t layer) {
        if (layer < 0 || layer >= 32 || target == 0)
            return;
        const uint32_t t = static_cast<uint32_t>(target);
        const int32_t mc = static_cast<int32_t>(rd32(kMicroCodeCache + static_cast<uint32_t>(layer) * 4u));
        if (mc != 0 && mc != 5 && mc != 8 && mc != 9)
            return;
        if (!::kernel::ps2mem::isMapped(t, 16) || isProgram(t) || isGsPacket(t) || isEmptyRet(t))
            return;
        if (mc == 0 || mc == 5) {
            lcmTarget[layer] = t;
            lcmCode[layer] = mc;
            return;
        }
        walkCameraPacket(layer);
        fadeModelPacket = lcmTarget[layer];
        if (lcmTarget[layer] != 0) {
            walk(lcmTarget[layer], lcmCode[layer], layer);
            lcmTarget[layer] = 0;
        }
        walk(t, mc, layer);
    }

    void chainIndexed(int32_t target, int32_t layer) {
        if (layer < 0 || layer >= 32 || target == 0)
            return;
        indexedTarget[layer] = static_cast<uint32_t>(target);
        indexedFrame[layer] = getGsMeshBackend().frameNo;
        indexedCode[layer] = static_cast<int32_t>(rd32(kMicroCodeCache + static_cast<uint32_t>(layer) * 4u));
    }

    // The nearest layer at or below `layer` whose packet was chained this frame.
    void walkCameraPacket(int32_t layer) {
        const uint32_t frame = getGsMeshBackend().frameNo;
        for (int32_t l = layer; l >= 0; --l) {
            if (indexedTarget[l] == 0 || indexedFrame[l] != frame)
                continue;
            walk(indexedTarget[l], indexedCode[l], l);
            return;
        }
    }

    // ---- DMAC / VIF1 -----------------------------------------------------------------------------
    struct Vif {
        ShadowVolumeBackend& be;
        int32_t mc, layer;
        uint32_t need = 0, cmd = 0, addr = 0, count = 0, usn = 0;
        uint32_t lane = 0, vec = 0;
        bool stop = false;

        void code(uint32_t w) {
            cmd = (w >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) & ::kernel::gsp1::VIFCODE_CMD_MASK;
            const uint32_t imm = w & ::kernel::gsp1::VIFCODE_IMM_MASK,
                           num = (w >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) & ::kernel::gsp1::VIFCODE_NUM_MASK;
            if ((cmd & ::kernel::gsp1::VIF_UNPACK) == ::kernel::gsp1::VIF_UNPACK) {
                if (cmd & ::kernel::gsp1::VIF_UNPACK_M) {
                    be.note(1, "masked UNPACK");
                    stop = true;
                    return;
                }
                const uint32_t vn = (cmd >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) & ::kernel::gsp1::VIF_UNPACK_VNVL_MASK,
                               vl = cmd & ::kernel::gsp1::VIF_UNPACK_VNVL_MASK;
                if (vl == 3 && vn != 3) {
                    be.note(2, "UNPACK format");
                    stop = true;
                    return;
                }
                count = num ? num : 256;
                addr = (imm & ::kernel::gsp1::VIF_UNPACK_ADDR_MASK) +
                       ((imm & ::kernel::gsp1::VIF_UNPACK_FLG) ? be.tops : 0);
                usn = (imm >> ::kernel::gsp1::VIF_UNPACK_USN_SHIFT) & 1;
                const uint32_t bits = (vn == 3 && vl == 3) ? count * 16 : count * (vn + 1) * (32u >> vl);
                need = (bits + 31) / 32;
                vec = 0;
                lane = 0;
                dq = addr;
                wc = 0;
                return;
            }
            cmd = 0;
            switch ((w >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) & ::kernel::gsp1::VIFCODE_CMD_MASK) {
            case ::kernel::gsp1::VIF_NOP:
            case ::kernel::gsp1::VIF_ITOP:
            case ::kernel::gsp1::VIF_MSKPATH3:
            case ::kernel::gsp1::VIF_MARK:
            case ::kernel::gsp1::VIF_FLUSHE:
            case ::kernel::gsp1::VIF_FLUSH:
            case ::kernel::gsp1::VIF_FLUSHA:
                return;
            case ::kernel::gsp1::VIF_STCYCL:
                be.cl = imm & 0xFF;
                be.wl = (imm >> 8) & 0xFF;
                return;  // STCYCL
            case ::kernel::gsp1::VIF_OFFSET:
                be.ofst = imm & 0x3FF;
                be.dbf = false;
                be.tops = be.base;
                return;  // OFFSET
            case ::kernel::gsp1::VIF_BASE:
                be.base = imm & 0x3FF;
                return;  // BASE
            case ::kernel::gsp1::VIF_STMOD:
                if (imm & 3) {
                    be.note(4, "STMOD");
                    stop = true;
                }
                return;
            case ::kernel::gsp1::VIF_MSCAL:
            case ::kernel::gsp1::VIF_MSCALF:
                be.start(mc, imm, false, layer);
                return;  // MSCAL/MSCALF
            case ::kernel::gsp1::VIF_MSCNT:
                be.start(mc, 0, true, layer);
                return;  // MSCNT
            case ::kernel::gsp1::VIF_STMASK:
                need = 1;
                return;  // STMASK
            case ::kernel::gsp1::VIF_STROW:
            case ::kernel::gsp1::VIF_STCOL:
                need = 4;
                return;  // STROW/STCOL
            case ::kernel::gsp1::VIF_MPG:
                need = (num ? num : 256) * 2;
                return;  // MPG
            case ::kernel::gsp1::VIF_DIRECT:
            case ::kernel::gsp1::VIF_DIRECTHL:
                need = (imm ? imm : 0x10000) * 4;
                return;  // DIRECT
            default:
                be.note(8, "VIF command");
                stop = true;
                return;
            }
        }
        // The vector an UNPACK writes next: STCYCL skipping write (WL <= CL) steps one qword
        // within a WL group and CL - WL + 1 after it.
        uint32_t dq = 0, wc = 0;
        void advance() {
            ++vec;
            if (++wc >= (be.wl ? be.wl : 1)) {
                wc = 0;
                dq += be.cl - (be.wl ? be.wl : 1) + 1;
            } else
                ++dq;
        }
        uint32_t* cur() { return &be.mem[(dq & 1023u) * 4]; }
        void data(uint32_t w) {
            if (cmd == 0)
                return;
            const uint32_t vn = (cmd >> 2) & 3, vl = cmd & 3, lanes = vn + 1;
            if (vl == 0) {  // 32-bit elements
                if (vn == 0) {
                    uint32_t* d = cur();
                    d[0] = d[1] = d[2] = d[3] = w;
                    advance();
                    return;
                }
                cur()[lane] = w;
                if (++lane == lanes) {
                    lane = 0;
                    advance();
                }
                return;
            }
            if (vl == 3) {  // V4-5: RGBA 5551 per halfword
                for (uint32_t h = 0; h < 2 && vec < count; ++h) {
                    const uint32_t c = (w >> (16 * h)) & 0xFFFF;
                    uint32_t* d = cur();
                    d[0] = (c & 0x1F) << 3;
                    d[1] = ((c >> 5) & 0x1F) << 3;
                    d[2] = ((c >> 10) & 0x1F) << 3;
                    d[3] = ((c >> 15) & 1) << 7;
                    advance();
                }
                return;
            }
            const uint32_t per = vl == 1 ? 2 : 4, bitsE = vl == 1 ? 16 : 8;
            for (uint32_t e = 0; e < per && vec < count; ++e) {
                uint32_t v = (w >> (bitsE * e)) & ((1u << bitsE) - 1u);
                if (!usn && (v >> (bitsE - 1)))
                    v |= ~((1u << bitsE) - 1u);
                if (vn == 0) {
                    uint32_t* d = cur();
                    d[0] = d[1] = d[2] = d[3] = v;
                    advance();
                    continue;
                }
                cur()[lane] = v;
                if (++lane == lanes) {
                    lane = 0;
                    advance();
                }
            }
        }
        // Whole 32-bit vectors of an UNPACK straight from the source, then word by word.
        void block(const uint32_t* p, uint32_t n) {
            uint32_t i = 0;
            while (i < n && !stop) {
                const uint32_t lanes = ((cmd >> 2) & 3) + 1;
                if (need >= lanes && cmd != 0 && (cmd & 3) == 0 && lanes > 1 && lane == 0 && n - i >= lanes) {
                    // Fixed sizes: inlined, where a size known only at run time calls memcpy for every qword.
                    if (lanes == 4)
                        std::memcpy(cur(), p + i, 16);
                    else if (lanes == 3)
                        std::memcpy(cur(), p + i, 12);
                    else
                        std::memcpy(cur(), p + i, 8);
                    advance();
                    i += lanes;
                    need -= lanes;
                    continue;
                }
                feed(p[i]);
                ++i;
            }
        }
        void feed(uint32_t w) {
            if (stop)
                return;
            if (need == 0) {
                code(w);
                return;
            }
            --need;
            data(w);
        }
    };

    void walk(uint32_t target, int32_t mc, int32_t layer) {
        walkRef = 0;
        walkOrdinal = 0;
        Vif vif{*this, mc, layer};
        uint32_t asr[2] = {0, 0};
        int sp = 0;
        uint32_t addr = target;
        for (int guard = 0; guard < 4096 && !vif.stop; ++guard) {
            if (addr == 0 || (addr & 0xF) != 0 || !::kernel::ps2mem::isMapped(addr, 16))
                break;
            const uint32_t w0 = rd32(addr), w1 = rd32(addr + 4);
            const uint32_t qwc = w0 & 0xFFFF, id = (w0 >> 28) & 7, ta = w1 & 0x7FFFFFF0u;
            vif.feed(rd32(addr + 8));
            vif.feed(rd32(addr + 12));
            uint32_t data = addr + 16, next = 0;
            bool stop = false, qwcOk = true;
            switch (id) {
            case ::kernel::gsp1::DMA_REFE:
                data = ta;
                stop = true;
                break;
            case ::kernel::gsp1::DMA_CNT:
                next = data + qwc * 16;
                break;
            case ::kernel::gsp1::DMA_NEXT:
                next = ta;
                break;
            case ::kernel::gsp1::DMA_REF:
            case ::kernel::gsp1::DMA_REFS:
                data = ta;
                if (ta != walkRef) {
                    walkRef = ta;
                    walkOrdinal = 0;
                }
                next = addr + 16;
                break;
            case ::kernel::gsp1::DMA_CALL:
                if (sp >= 2) {
                    stop = true;
                    qwcOk = false;
                    break;
                }
                asr[sp++] = data + qwc * 16;
                next = ta;
                break;
            case ::kernel::gsp1::DMA_RET:
                if (sp == 0)
                    stop = true;
                else
                    next = asr[--sp];
                break;
            default:  // DMA_END
                stop = true;
                break;
            }
            if (!qwcOk || (qwc && !::kernel::ps2mem::isMapped(data, qwc * 16)))
                break;
            if (qwc)
                vif.block(::kernel::ps2mem::ps2ptr<uint32_t>(data), qwc * 4);
            if (stop)
                break;
            addr = next;
        }
        flush(layer);
    }

    // One chain's prisms go to the GS as one batch: the GS state does not change inside it.
    std::vector<::kernel::gsp1::Vertex> pending;
    uint32_t pendingPrim = 0;
    void flush(int32_t layer) {
        const bool anyFade = fadeChain && !pendingFade.empty();
        if (pending.empty() && !anyFade) {
            pendingIn.clear();
            return;
        }
        queue(layer, pendingPrim, std::move(pending), anyFade);
        pending.clear();
        if (pending.capacity() == 0 && !spareVerts.empty()) {
            pending.swap(spareVerts.back());
            spareVerts.pop_back();
        }
        pendingIn.clear();
    }

    // frame_interpolation: each batch's vertices in the
    // tick's camera space, so a replay through a blended camera projects the prisms again from it.
    struct PrismInput {
        float P[4][4];          // 960..963
        float view[16];         // the camera context's view the batch was drawn with
        float dir[4];           // vf05
        std::vector<float> pe;  // per vertex: the near end (vf12) and the far end (vf15), 4 lanes each
        uint64_t key;           // ShadowInterp::keyOf
    };
    uint32_t walkRef = 0, walkOrdinal = 0;  // the data the chain last referenced, its batch count
    std::vector<PrismInput> pendingIn;
    PrismInput* keepInput(const float (*P)[4]) {
        if (!getGsMeshBackend().holdTicks || ShadowInterp::disabled())
            return nullptr;
        pendingIn.emplace_back();
        PrismInput& in = pendingIn.back();
        std::memcpy(in.P, P, sizeof(in.P));
        std::memcpy(in.view, iosgluGetCameraContext()->viewMatrix, sizeof(in.view));
        std::memcpy(in.dir, vf05, sizeof(in.dir));
        in.key = ShadowInterp::keyOf(walkRef, walkOrdinal++);
        return &in;
    }
    // The chain's prisms projected from the camera `Vb` (row vectors, as the camera context's view).
    bool anyCasterPair(size_t idx) const {
        const ShadowInterp& si = getGsMeshBackend().shadows;
        for (size_t n = 0; n < frameIn[idx].size(); ++n)
            if (si.prevFor(static_cast<uint32_t>(idx << 16 | n)))
                return true;
        return false;
    }
    // A tick's camera-space point in world space.
    static void toWorld(const float* Vt, const float* x, float* o) {
        const float d[3] = {x[0] - Vt[12], x[1] - Vt[13], x[2] - Vt[14]};
        for (int k = 0; k < 3; ++k)
            o[k] = d[0] * Vt[k * 4] + d[1] * Vt[k * 4 + 1] + d[2] * Vt[k * 4 + 2];
        o[3] = x[3];
    }
    void reproject(const std::vector<PrismInput>& ins, size_t idx, const float* Vb, float alpha,
                   std::vector<::kernel::gsp1::Vertex>& out) const {
        out.clear();
        const ShadowInterp& si = getGsMeshBackend().shadows;
        for (size_t n = 0; n < ins.size(); ++n) {
            const PrismInput& in = ins[n];
            const std::vector<float>* prev = si.prevFor(static_cast<uint32_t>(idx << 16 | n));
            const float* Vt = in.view;
            // x_b = ((x - t_t) R_t^T) R_b + t_b
            float D[3][3], dir[4] = {0.0f, 0.0f, 0.0f, in.dir[3]};
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    D[i][j] = Vt[0 + i] * Vb[0 + j] + Vt[4 + i] * Vb[4 + j] + Vt[8 + i] * Vb[8 + j];
            for (int j = 0; j < 3; ++j)
                dir[j] = in.dir[0] * D[0][j] + in.dir[1] * D[1][j] + in.dir[2] * D[2][j];
            auto map = [&](const float* x, float* o, std::size_t at) {
                if (prev) {
                    // The caster between the ticks: the world point lerped, then into the replay's camera.
                    float w[4];
                    toWorld(Vt, x, w);
                    const float* p = prev->data() + at;
                    for (int k = 0; k < 3; ++k)
                        w[k] = p[k] + (w[k] - p[k]) * alpha;
                    for (int j = 0; j < 3; ++j)
                        o[j] = w[0] * Vb[j] + w[1] * Vb[4 + j] + w[2] * Vb[8 + j] + Vb[12 + j];
                    o[3] = x[3];
                    return;
                }
                const float d[3] = {x[0] - Vt[12], x[1] - Vt[13], x[2] - Vt[14]};
                for (int j = 0; j < 3; ++j)
                    o[j] = d[0] * D[0][j] + d[1] * D[1][j] + d[2] * D[2][j] + Vb[12 + j];
                o[3] = x[3];
            };
            Walker w;
            for (std::size_t k = 0; k + 8 <= in.pe.size(); k += 8) {
                w.s[0] = w.s[1];
                w.s[1] = w.s[2];
                Slot& c = w.s[2];
                map(&in.pe[k], c.P, k);
                map(&in.pe[k + 4], c.E, k + 4);
                ++w.parity;
                --w.warm;
                prism(w, in.P, dir, out);
            }
        }
    }

    struct Slot {
        float P[4], E[4], n[4], e[4];
    };  // vf10..12, vf13..15, vf16..18, vf19..21

    // ---- PC enhancement: shadow distance fade (GsPath1Backend::ShadowFade) ----
    // Every caster's chain goes to the fade, its fade length a fraction of its own hull's height: the colossi's
    // chains share one hull; any other caster (Wander, Agro, a cutscene's characters) has its model packet's.
    using FadePrism = ::kernel::GsPath1Backend::FadePrism;
    bool fadeChain = false;  // this chain's prisms go to the fade
    std::vector<FadePrism> pendingFade;
    float fadeAxis[3] = {};
    struct FadeHull {
        float height = 0.0f;            // its height along the extrusion, held
        float lo = 1e30f, hi = -1e30f;  // this frame's so far
        uint32_t frame = ~0u;
    };
    FadeHull fadeColossusHull;
    std::unordered_map<uint32_t, FadeHull> fadeHulls;  // the other casters', by model packet
    FadeHull* fadeHull = &fadeColossusHull;            // the chain being walked

    uint32_t fadeModelPacket = 0;  // the model packet walked before the chain being walked
    bool fadeOn() {
        const auto& fade = ::kernel::getGsPath1Backend().fade;
        if (!fade.on && !fade.soft)
            return false;
        if (getColossusShadowBackend().is(fadeModelPacket)) {
            fadeHull = &fadeColossusHull;
            return true;
        }
        const uint32_t frame = getGsMeshBackend().frameNo;
        if (fadeHulls.size() > 64)
            for (auto it = fadeHulls.begin(); it != fadeHulls.end();)
                it = frame - it->second.frame > 60u ? fadeHulls.erase(it) : std::next(it);
        fadeHull = &fadeHulls[fadeModelPacket];
        return true;
    }

    // The batch once, its prisms kept whole, each with its chain's fade length over its extrusion.
    void fadeBatch(bool skinned, int32_t layer) {
        FadeHull& hull = *fadeHull;
        const uint32_t frame = getGsMeshBackend().frameNo;
        if (frame != hull.frame) {
            hull.frame = frame;
            if (hull.hi >= hull.lo)
                hull.height = std::max(hull.height * 0.98f, hull.hi - hull.lo);
            hull.lo = 1e30f;
            hull.hi = -1e30f;
        }
        const float len = std::sqrt(vf05[0] * vf05[0] + vf05[1] * vf05[1] + vf05[2] * vf05[2]);
        for (int l = 0; l < 3; ++l)
            fadeAxis[l] = vf05[l] / len;
        const float dist = fadeWorldDistance(len);
        // shadow_soft: GS pixels a camera-space length spans at w = 1, from the projection's x row (960..963).
        const float fx = std::sqrt(f(960, 0) * f(960, 0) + f(961, 0) * f(961, 0));
        const size_t from = pendingFade.size();
        batch(skinned, layer, &pendingFade);
        for (size_t i = from; i < pendingFade.size(); ++i) {
            pendingFade[i].a[3] = dist / len;
            pendingFade[i].b[3] = len * fx;
        }
    }
    float fadeWorldDistance(float len) const {
        const float h = fadeHull->height > 0.0f ? fadeHull->height : len * 0.25f;
        const auto& fade = ::kernel::getGsPath1Backend().fade;
        return (fadeHull == &fadeColossusHull ? fade.distance : fade.distanceCharacters) * h;
    }

    // The prism emit would draw for slots `s`, whole: its near corners and its extrusion, homogeneous. emit's odd
    // prisms run the other way round, so theirs swap b and c to wind as an even one.
    static void fadeRecord(const Slot s[3], bool odd, std::vector<FadePrism>& out) {
        FadePrism p{};
        const Slot& sb = s[odd ? 2 : 1];
        const Slot& sc = s[odd ? 1 : 2];
        for (int l = 0; l < 3; ++l) {
            const int k = l < 2 ? l : 3;
            p.a[l] = s[0].n[k];
            p.b[l] = sb.n[k];
            p.c[l] = sc.n[k];
            p.d[l] = s[0].e[k] - s[0].n[k];
        }
        out.push_back(p);
    }

    // 0x0CB0: n = (P0 - P1) x (P2 - P1); the triangle is extruded when vf05 . n is negative on an odd vertex
    // count and not negative on an even one.
    bool extrudes(const Slot s[3], uint32_t parity) const { return extrudes(s, parity, vf05); }
    static bool extrudes(const Slot s[3], uint32_t parity, const float* dir) {
        const float u0[3] = {s[0].P[0] - s[1].P[0], s[0].P[1] - s[1].P[1], s[0].P[2] - s[1].P[2]};
        const float u1[3] = {s[2].P[0] - s[1].P[0], s[2].P[1] - s[1].P[1], s[2].P[2] - s[1].P[2]};
        const float nx = u0[1] * u1[2] - u1[1] * u0[2];
        const float ny = u0[2] * u1[0] - u1[2] * u0[0];
        const float nz = u0[0] * u1[1] - u1[0] * u0[1];
        const bool neg = std::signbit(dir[0] * nx + dir[1] * ny + dir[2] * nz);
        return !((parity & 1) ? !neg : neg);
    }

    // A microprogram starts: TOP takes TOPS and the double buffer flips (VIF1 BASE/OFFSET).
    void start(int32_t mc, uint32_t addr, bool cont, int32_t layer) {
        top = tops;
        tops = dbf ? base : base + ofst;
        dbf = !dbf;
        if (mc == 0) {
            // MSCAL 6 = entry 0x0030 -> 0x01C8: the node matrix at TOP goes to 972..975 (0x03D0..E8).
            // Its other stores (1000..1007) feed the lit loop; the shadow programs do not read them.
            if (!cont && addr == 6)
                for (uint32_t q = 0; q < 4; ++q)
                    std::memcpy(&mem[(972 + q) * 4], &mem[((top + q) & 1023u) * 4], 16);
            return;
        }
        if (mc == 5)
            return;  // MSCAL 6 (0x0430) and 8 (0x04C0) only load registers
        if (!cont) {
            if (addr != 0) {
                note(16, "shadow microcode entry");
                return;
            }
            init();
            fadeChain = fadeOn();
        }
        if (fadeChain)
            fadeBatch(mc == 9, layer);
        else
            batch(mc == 9, layer);
    }

    // 0x0010..0x0078: vf06 = ftoi0(1, 1, 1, 128), vf07 = ftoi0(255, 255, 255, 128),
    // vf05.xyz = (984.w, 985.w, 986.w).
    void init() {
        vf06[0] = vf06[1] = vf06[2] = 1;
        vf06[3] = 128;
        vf07[0] = vf07[1] = vf07[2] = 255;
        vf07[3] = 128;
        vf05[0] = f(984, 3);
        vf05[1] = f(985, 3);
        vf05[2] = f(986, 3);
        vf05[3] = 0.0f;
    }

    // VU CLIP judgement of xyz against |w|: +x -x +y -y +z -z in bits 0..5.
    static uint32_t clipw(const float v[4], float w) {
        const float a = std::fabs(w);
        uint32_t c = 0;
        if (v[0] > a)
            c |= 1;
        if (v[0] < -a)
            c |= 2;
        if (v[1] > a)
            c |= 4;
        if (v[1] < -a)
            c |= 8;
        if (v[2] > a)
            c |= 16;
        if (v[2] < -a)
            c |= 32;
        return c;
    }
    static int32_t ftoi4(float v) { return static_cast<int32_t>(v * 16.0f); }

    // 0x0080: one batch at TOP. Header x & 0x7FFF = the vertex count, yzw the GIFtag's upper part.
    void batch(bool skinned, int32_t layer, std::vector<FadePrism>* fadeOut = nullptr) {
        const uint32_t hdr = top & 1023u;
        const uint32_t count = mem[hdr * 4] & 0x7FFFu;
        const uint32_t tagHi = mem[hdr * 4 + 1];
        const uint32_t prim = (tagHi >> 15) & 0x7FF;  // GIFtag bits 47..57
        const uint32_t flg = (tagHi >> 26) & 3, nreg = tagHi >> 28;
        const uint32_t regs = mem[hdr * 4 + 2];
        mem[hdr * 4] = 0x8000u;  // isw.x vi11 (0x00C0)
        // Each output qword pair is RGBAQ, XYZF2: a flat triangle strip, untextured.
        if ((prim & 7) != 4 || (prim & 0x18) != 0 || flg != 0 || nreg != 2 || (regs & 0xFF) != 0x41) {
            note(32, "shadow prism GIFtag");
            return;
        }
        Walker w;
        Slot* const s = w.s;
        uint32_t& parity = w.parity;
        int32_t& warm = w.warm;
        if (!fadeOut && !pending.empty() && prim != pendingPrim)
            flush(layer);
        pendingPrim = prim;
        std::vector<::kernel::gsp1::Vertex>& tris = pending;
        uint32_t in = top + 1;
        float P[4][4];
        for (int r = 0; r < 4; ++r)
            for (int l = 0; l < 4; ++l)
                P[r][l] = f(960 + static_cast<uint32_t>(r), l);
        PrismInput* const keep = fadeOut ? nullptr : keepInput(P);
        for (uint32_t k = 0; k < count; ++k) {
            s[0] = s[1];
            s[1] = s[2];
            Slot& c = s[2];
            c.P[0] = c.P[1] = c.P[2] = 0.0f;
            c.P[3] = 1.0f;  // vf12 = vf15 = vf00
            c.E[0] = c.E[1] = c.E[2] = 0.0f;
            c.E[3] = 1.0f;
            const float* v = q(in);
            if (!skinned) {
                const float *m0 = q(972), *m1 = q(973), *m2 = q(974), *m3 = q(975);
                for (int l = 0; l < 4; ++l)  // 0x01E8: M * v
                    c.P[l] = m0[l] * v[0] + m1[l] * v[1] + m2[l] * v[2] + m3[l];
            } else {
                // 0x01F0: vf09 = (i0 + w0, i1 + w1, i2 + w2, n): n + 1 bone matrices at 4 * i, the
                // lanes rotated by mr32 after each.
                uint32_t wraw[4];
                std::memcpy(wraw, &mem[((in + 1) & 1023u) * 4], 16);
                float wv[4];
                std::memcpy(wv, wraw, 16);
                int32_t idx[4];
                float wt[4];
                for (int l = 0; l < 4; ++l) {
                    idx[l] = static_cast<int32_t>(wv[l]);        // ftoi0
                    wt[l] = wv[l] - static_cast<float>(idx[l]);  // vf09 - itof0
                }
                const uint32_t n = wraw[3] & 0xFFFFu;  // mtir vi13, vf09.w
                for (uint32_t j = 0; j <= n; ++j) {
                    const uint32_t b = (static_cast<uint32_t>(idx[j & 3]) * 4u) & 1023u;
                    for (int l = 0; l < 3; ++l)
                        c.P[l] += (q(b)[l] * v[0] + q(b + 1)[l] * v[1] + q(b + 2)[l] * v[2] + q(b + 3)[l]) * wt[j & 3];
                }
            }
            if (fadeOut) {
                const float along = c.P[0] * fadeAxis[0] + c.P[1] * fadeAxis[1] + c.P[2] * fadeAxis[2];
                fadeHull->lo = std::min(fadeHull->lo, along);
                fadeHull->hi = std::max(fadeHull->hi, along);
            }
            for (int l = 0; l < 3; ++l)
                c.E[l] = c.P[l] + vf05[l];  // 0x0240 / 0x0328
            in += skinned ? 2 : 1;
            ++parity;
            --warm;
            if (fadeOut) {
                // Both ends projected and kept whole, for the GPU to clip.
                for (int l = 0; l < 4; ++l) {
                    c.n[l] = P[0][l] * c.P[0] + P[1][l] * c.P[1] + P[2][l] * c.P[2] + P[3][l];
                    c.e[l] = P[0][l] * c.E[0] + P[1][l] * c.E[1] + P[2][l] * c.E[2] + P[3][l];
                }
                if (warm < 0 && extrudes(s, parity))
                    fadeRecord(s, (parity & 1) != 0, *fadeOut);
                continue;
            }

            if (keep) {
                keep->pe.insert(keep->pe.end(), c.P, c.P + 4);
                keep->pe.insert(keep->pe.end(), c.E, c.E + 4);
            }
            prism(w, P, vf05, tris);
        }
    }

    // The loop state of the shadow programs' vertex loop (vf10..21, vi08..10 and the clip flags).
    struct Walker {
        Slot s[3] = {};
        uint32_t hist = 0;    // vi08: bit 0 = the newest vertex was rejected
        int32_t warm = 2;     // vi09
        uint32_t parity = 0;  // vi10
        uint32_t cf = 0;      // the clip flag register, 6 bits per judgement
    };
    // 0x0248..0x0DB8 for the newest vertex (w.s[2], camera space), projected by P; `dir` is vf05.
    void prism(Walker& w, const float (*P)[4], const float* dir, std::vector<::kernel::gsp1::Vertex>& tris) const {
        Slot* const s = w.s;
        Slot& c = s[2];
        uint32_t& hist = w.hist;
        uint32_t& cf = w.cf;
        auto judge = [&](const float v[4], float wv) { cf = ((cf << 6) | clipw(v, wv)) & 0xFFFFFFu; };
        // 0x0248: near clip at z = 0.1; the endpoint behind the plane moves to it.
        judge(c.P, 0.1f);
        judge(c.E, 0.1f);
        const uint32_t both = cf & 0x410u;
        bool rejected = false;
        if (both == 0) {
            rejected = true;
        } else if (both != 0x410u) {
            const bool eIn = (cf & 0x10u) != 0;
            float* moved = eIn ? c.P : c.E;
            const float* keep = eIn ? c.E : c.P;
            const float Q = ::vu0::vdiv(keep[2] - 0.1f, keep[2] - moved[2]);
            if (!(0.0f - Q < 0.0f && 1.0f - Q >= 0.0f))
                rejected = true;
            else
                for (int l = 0; l < 3; ++l)
                    moved[l] = moved[l] * Q + keep[l] * (1.0f - Q);
        }
        if (rejected) {
            hist = (hist << 1) | 1u;
            return;
        }  // 0x03D0 -> 0x01B8

        // 0x0400: project both endpoints, then clip the segment to +-1024 about the centre.
        float a[4], b[4];
        for (int l = 0; l < 4; ++l) {
            a[l] = P[0][l] * c.P[0] + P[1][l] * c.P[1] + P[2][l] * c.P[2] + P[3][l];
            b[l] = P[0][l] * c.E[0] + P[1][l] * c.E[1] + P[2][l] * c.E[2] + P[3][l];
        }
        const float qa = ::vu0::vdiv(1.0f, a[3]), qb = ::vu0::vdiv(1.0f, b[3]);
        for (int l = 0; l < 4; ++l) {
            c.n[l] = a[l] * qa;
            c.e[l] = b[l] * qb;
        }
        float p1[4] = {c.n[0] - 2048.0f, c.n[1] - 2048.0f, c.n[2], c.n[3]};
        float p2[4] = {c.e[0] - 2048.0f, c.e[1] - 2048.0f, c.e[2], c.e[3]};
        judge(p1, 1024.0f);
        judge(p2, 1024.0f);
        if ((cf & 0xFFFu) != 0) {
            // 0x0548..0x0598 `fcor` 0xDF7/0xEFB/0xF7D/0xFBE need bits 12..23 all set, i.e. +x and
            // -x on one judgement: never true. The edge tests below only act on x/y flags.
            bool out = false;
            if ((cf & 0x3CFu) != 0) {
                struct Edge {
                    uint32_t bit;
                    bool first;
                    int axis;
                    float bound;
                };
                static const Edge kEdges[8] = {
                    // 0x05A8..0x0C08
                    {0x040, true, 0, 1024.0f},   {0x001, false, 0, 1024.0f},  {0x080, true, 0, -1024.0f},
                    {0x002, false, 0, -1024.0f}, {0x100, true, 1, 1024.0f},   {0x004, false, 1, 1024.0f},
                    {0x200, true, 1, -1024.0f},  {0x008, false, 1, -1024.0f},
                };
                for (int e = 0; e < 8 && !out; ++e) {
                    judge(p1, 1024.0f);
                    judge(p2, 1024.0f);
                    if ((cf & kEdges[e].bit) == 0)
                        continue;
                    float* mv = kEdges[e].first ? p1 : p2;
                    const float* kp = kEdges[e].first ? p2 : p1;
                    const int ax = kEdges[e].axis;
                    const float Q = ::vu0::vdiv(kp[ax] - kEdges[e].bound, kp[ax] - mv[ax]);
                    if (!(0.0f - Q < 0.0f && 1.0f - Q >= 0.0f)) {
                        out = true;
                        break;
                    }
                    for (int l = 0; l < 3; ++l)
                        mv[l] = mv[l] * Q + kp[l] * (1.0f - Q);
                }
            }
            if (out) {
                hist = (hist << 1) | 1u;
                return;
            }  // 0x0C70
            for (int l = 0; l < 4; ++l) {
                c.n[l] = p1[l];
                c.e[l] = p2[l];
            }  // 0x0C18
            c.n[0] += 2048.0f;
            c.n[1] += 2048.0f;
            c.e[0] += 2048.0f;
            c.e[1] += 2048.0f;
        }
        hist = (hist << 1) & 6u;  // 0x0C50 / 0x0C90
        if (w.warm >= 0)
            return;

        if (!extrudes(s, w.parity, dir))
            return;
        if (hist & 7u)
            return;  // 0x0DB8
        emit(s, (w.parity & 1) != 0, tris);
    }

    void emit(const Slot s[3], bool odd, std::vector<::kernel::gsp1::Vertex>& out) const {
        const float* pts[10] = {s[0].n, s[1].n, s[0].e, s[1].e, s[2].e, s[1].n, s[2].n, s[0].n, s[2].e, s[0].e};
        auto cross = [](const float* a, const float* b, const float* c) {
            return (b[0] - a[0]) * (c[1] - b[1]) - (c[0] - b[0]) * (b[1] - a[1]);
        };
        const bool x1 = std::signbit(cross(s[0].n, s[1].n, s[0].e)) == odd;
        const bool x2 = std::signbit(cross(s[0].e, s[1].e, s[2].e)) == odd;
        const bool x3 = std::signbit(cross(s[1].e, s[2].e, s[1].n)) == odd;
        const bool x4 = std::signbit(cross(s[1].n, s[2].n, s[0].n)) == odd;
        const bool x5 = std::signbit(cross(s[2].n, s[0].n, s[2].e)) == odd;
        const uint32_t* col[10];
        col[0] = col[1] = vf07;
        col[2] = col[3] = x1 ? vf07 : vf06;
        col[4] = x2 ? vf07 : vf06;
        col[5] = col[6] = x3 ? vf06 : vf07;
        col[7] = x4 ? vf06 : vf07;
        col[8] = col[9] = x5 ? vf07 : vf06;
        ::kernel::gsp1::Vertex xyz[10];
        for (int i = 0; i < 10; ++i) {
            xyz[i].x = static_cast<float>(static_cast<uint32_t>(ftoi4(pts[i][0])) & 0xFFFFu);
            xyz[i].y = static_cast<float>(static_cast<uint32_t>(ftoi4(pts[i][1])) & 0xFFFFu);
            xyz[i].z = (static_cast<uint32_t>(ftoi4(pts[i][2])) >> 4) & 0xFFFFFFu;
            xyz[i].fog = static_cast<uint8_t>(static_cast<uint32_t>(ftoi4(pts[i][3])) >> 4);
        }
        ::kernel::gsp1::Vertex tri[24];
        for (int t = 0; t < 8; ++t) {
            const uint32_t* c = col[t + 2];
            for (int k = 0; k < 3; ++k) {
                ::kernel::gsp1::Vertex& v = tri[t * 3 + k];
                v = xyz[t + k];
                v.r = static_cast<uint8_t>(c[0]);
                v.g = static_cast<uint8_t>(c[1]);
                v.b = static_cast<uint8_t>(c[2]);
                v.a = static_cast<uint8_t>(c[3]);
            }
        }
        out.insert(out.end(), tri, tri + 24);
    }

    // The prisms reach the GS at their layer position, with the registers it holds there.
    std::vector<::kernel::gsp1::Batch> frameBatches;
    struct FadeChain {
        size_t batch = 0;
        std::vector<FadePrism> prisms;
    };
    std::vector<FadeChain> frameFade;
    // Each batch as its draw converted it, with the registers it took (alpha, test, frame, zbuf, scissor,
    // xyoffset, fba, pabe, colclamp, fogcol).
    using DrawRegs = std::array<uint64_t, 10>;
    std::vector<::kernel::gsp1::Batch> frameDrawn;
    std::vector<DrawRegs> drawnRegs;
    std::vector<uint8_t> drawnValid;
    std::vector<std::vector<PrismInput>> frameIn;
    // The vertex storage of the last frame's batches, emptied, for the next chains' pending prisms.
    std::vector<std::vector<::kernel::gsp1::Vertex>> spareVerts;
    ::kernel::gsp1::Batch blendedBatch;
    uint32_t batchFrame = ~0u;
    void queue(int32_t layer, uint32_t prim, std::vector<::kernel::gsp1::Vertex>&& tris, bool anyFade = false) {
        GsMeshBackend& mesh = getGsMeshBackend();
        if (!mesh.initialized) {
            pendingFade.clear();
            return;
        }
        if (batchFrame != mesh.frameNo) {
            batchFrame = mesh.frameNo;
            for (::kernel::gsp1::Batch& fb : frameBatches) {
                fb.verts.clear();
                spareVerts.push_back(std::move(fb.verts));
            }
            frameBatches.clear();
            frameFade.clear();
            // frameDrawn keeps its batches: drawnValid is cleared, so each is assigned again before it draws.
            drawnRegs.clear();
            drawnValid.clear();
            frameIn.clear();
        }
        ::kernel::gsp1::Batch b;
        b.topo = ::kernel::gsp1::P_TRI;
        b.prim = static_cast<uint16_t>((prim & 0x7F8) | ::kernel::gsp1::P_TRI);
        b.verts = std::move(tris);
        const size_t idx = frameBatches.size();
        frameBatches.push_back(std::move(b));
        frameIn.resize(frameBatches.size());
        if (!anyFade)
            frameIn[idx] = std::move(pendingIn);
        const bool noteIn = !frameIn[idx].empty() && getGsMeshBackend().holdTicks && !ShadowInterp::disabled();
        size_t fadeIdx = ~static_cast<size_t>(0);
        if (anyFade) {
            fadeIdx = frameFade.size();
            frameFade.emplace_back();
            FadeChain& f = frameFade.back();
            f.batch = idx;
            f.prisms = std::move(pendingFade);
            pendingFade.clear();
        }
        const uint32_t frame = batchFrame;
        mesh.queueLayered(layer, [this, idx, frame, fadeIdx]() {
            if (frame != batchFrame || idx >= frameBatches.size())
                return;
            const ::kernel::GsVramBackend& vram = ::kernel::getGsVramBackend();
            const bool c2 = (frameBatches[idx].prim & 0x200) != 0;
            const DrawRegs regs = {vram.reg[c2 ? 0x43 : 0x42],
                                   vram.reg[c2 ? 0x48 : 0x47],
                                   vram.reg[c2 ? 0x4D : 0x4C],
                                   vram.reg[c2 ? 0x4F : 0x4E],
                                   vram.reg[c2 ? 0x41 : 0x40],
                                   vram.reg[c2 ? 0x19 : 0x18],
                                   vram.reg[c2 ? 0x4B : 0x4A],
                                   vram.reg[0x49],
                                   vram.reg[0x46],
                                   vram.reg[0x3D]};
            auto withRegs = [&regs](::kernel::gsp1::Batch& bt) {
                bt.alpha = regs[0];
                bt.test = regs[1];
                bt.frame = regs[2];
                bt.zbuf = regs[3];
                bt.scissor = regs[4];
                bt.xyoffset = regs[5];
                bt.fba = regs[6];
                bt.pabe = regs[7];
                bt.colclamp = regs[8];
                bt.fogcol = regs[9];
            };
            if (fadeIdx != ~static_cast<size_t>(0)) {
                ::kernel::gsp1::Batch bt = frameBatches[idx];
                withRegs(bt);
                const FadeChain& f = frameFade[fadeIdx];
                ::kernel::getGsPath1Backend().fadeCollect(bt, f.prisms);
                return;
            }
            // frame_interpolation: a replay through a blended camera projects the prisms again.
            const float* const Vb = ::kernel::getGsPath1Backend().view0;
            const float alpha = getGsMeshBackend().rigid.alpha;
            if (alpha < 1.0f && idx < frameIn.size() && !frameIn[idx].empty() &&
                (std::memcmp(Vb, frameIn[idx].front().view, sizeof(float) * 16) != 0 || anyCasterPair(idx))) {
                ::kernel::gsp1::Batch& bb = blendedBatch;
                bb.topo = frameBatches[idx].topo;
                bb.prim = frameBatches[idx].prim;
                reproject(frameIn[idx], idx, Vb, std::max(alpha, 0.0f), bb.verts);
                withRegs(bb);
                const float ox = static_cast<float>(bb.xyoffset & 0xFFFF);
                const float oy = static_cast<float>((bb.xyoffset >> 32) & 0xFFFF);
                for (auto& v : bb.verts) {
                    v.x = (v.x - ox) / 16.0f;
                    v.y = (v.y - oy) / 16.0f;
                }
                ::kernel::getGsPath1Backend().submit(bb);
                return;
            }
            // The draw converts a copy. A tick can replay more than once (frame_interpolation): the copy
            // stays while the registers it took do, so a replay submits the same batch again.
            if (drawnValid.size() < frameBatches.size()) {
                if (frameDrawn.size() < frameBatches.size())
                    frameDrawn.resize(frameBatches.size());
                drawnRegs.resize(frameBatches.size());
                drawnValid.resize(frameBatches.size(), 0);
            }
            ::kernel::gsp1::Batch& bt = frameDrawn[idx];
            if (!drawnValid[idx] || drawnRegs[idx] != regs) {
                bt = frameBatches[idx];
                withRegs(bt);
                const float ox = static_cast<float>(bt.xyoffset & 0xFFFF);
                const float oy = static_cast<float>((bt.xyoffset >> 32) & 0xFFFF);
                for (auto& v : bt.verts) {
                    v.x = (v.x - ox) / 16.0f;
                    v.y = (v.y - oy) / 16.0f;
                }
                drawnRegs[idx] = regs;
                drawnValid[idx] = 1;
            }
            ::kernel::getGsPath1Backend().submit(bt);
        });
        mesh.layeredDraws.back().src = GsMeshBackend::kSrcShadow;
        if (noteIn)
            for (size_t n = 0; n < frameIn[idx].size(); ++n) {
                const PrismInput& in = frameIn[idx][n];
                ShadowInterp::Noted nt;
                nt.key = in.key;
                nt.handle = static_cast<uint32_t>(idx << 16 | n);
                nt.world.resize(in.pe.size());
                for (size_t k = 0; k + 4 <= in.pe.size(); k += 4)
                    toWorld(in.view, &in.pe[k], &nt.world[k]);
                mesh.shadows.note(mesh.frameNo, std::move(nt));
            }
    }
};

inline ShadowVolumeBackend& getShadowVolumeBackend() {
    static ShadowVolumeBackend instance;
    return instance;
}

}  // namespace manager
