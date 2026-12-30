#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <unordered_map>
#include <vector>

#include "gs_hw_fields.h"
#include "gs_local_memory_backend.h"
#include "../memory/ps2_memory.h"

namespace kernel {
namespace gsp1 {

struct Vertex {
    float x = 0, y = 0;  // frame-buffer pixels: (XYZ - XYOFFSET) / 16
    uint32_t z = 0;
    uint8_t r = 0, g = 0, b = 0, a = 0;
    float s = 0, t = 0, q = 1.0f;
    uint16_t u = 0, v = 0;  // 10.4 texel coordinates as written
    uint8_t fog = 0;
};

// One run of primitives sharing every piece of GS state that decides how they are drawn.
// `topo` is the expanded list kind: points (1 vertex each), lines (2), triangles (3), sprites (2).
struct Batch {
    uint8_t topo = P_TRI;
    uint16_t prim = 0;  // attribute bits of the kicking PRIM/PRMODE (IIP..FIX), type in 0..2
    uint64_t alpha = 0, test = 0, frame = 0, zbuf = 0, tex0 = 0, scissor = 0, xyoffset = 0;
    uint64_t pabe = 0, fba = 0, fogcol = 0;
    uint64_t clamp = 0, tex1 = 0, texa = 0;
    uint64_t colclamp = 1;  // COLCLAMP: 0 = colour values wrap mod 256 after blending
    uint32_t packet = 0;    // chain target the batch came from
    // TEX0 names pages an image transfer wrote: the texture as local memory held it at the kick.
    std::shared_ptr<const gslm::Decoded> upload;
    std::vector<Vertex> verts;
    // Host: the batch's converted vertices in GsPath1Backend::batchVerts while its tick is held. A copy
    // (a batch derived from this one) starts without them.
    struct HostSlot {
        uint32_t v = ~0u;
        HostSlot() = default;
        HostSlot(const HostSlot&) {}
        HostSlot& operator=(const HostSlot&) {
            v = ~0u;
            return *this;
        }
    };
    mutable HostSlot hostSlot;
};

struct Counters {
    uint32_t dmaTags = 0, vuCmds = 0, directQw = 0, gifTags = 0, kicks = 0, drawn = 0;
    uint32_t aborted = 0;                     // chains stopped on a malformed tag or command
    uint32_t decodes = 0, decodedPixels = 0;  // uploaded textures decoded from local memory
};

// The GS and the GIF/VIF parser state. The GS registers persist across packets and frames, as
// the hardware's do.
struct Interp {
    // Host address of PS2 address `a` is memBias + a. The game's PS2 memory is mapped 1:1, so the
    // runtime uses 0; the unit test points it at a buffer.
    uintptr_t memBias = 0;
    // Optional check that [addr, addr+n) is readable; a chain that leaves it is abandoned. DMA tags
    // can carry physical (0x0FFFFFFF-masked) addresses the host does not map.
    bool (*readable)(uint32_t addr, uint32_t n) = nullptr;

    uint64_t reg[0x64] = {};
    bool wrote[0x64] = {};  // registers the current chain wrote (host: layer-order replay)
    float qReg = 1.0f;      // Q latched by a PACKED ST write, used by the next PACKED RGBAQ
    Vertex cur;             // the RGBAQ/ST/UV/FOG latches
    Vertex queue[3];
    int qn = 0;

    std::vector<Batch>* out = nullptr;
    // Emptied vertex storage of dropped batches (recycle), taken by the next batches emit starts.
    std::vector<std::vector<Vertex>> spareVerts;
    void recycle(std::vector<Batch>& bs) {
        for (Batch& b : bs) {
            b.verts.clear();
            spareVerts.push_back(std::move(b.verts));
        }
        bs.clear();
    }
    uint32_t packet = 0;
    // The state the last primitive of `emitOut` was drawn with, until a register write or a transfer that can change
    // what emit reads (emitKnown false). emitClock: that FRAME's entry of drawnAt.
    bool emitKnown = false;
    uint16_t emitAttr = 0;
    size_t emitCount = 0;
    const std::vector<Batch>* emitOut = nullptr;
    uint64_t* emitClock = nullptr;
    bool suppressKicks = false;  // the host already drew this packet another way
    Counters cnt;

    // GS local memory for image transfers and uploaded textures; null = not modelled.
    gslm::LocalMemory* lm = nullptr;
    bool (*wantsUpload)(uint64_t tex0, uint64_t drawnAt) = nullptr;
    std::unordered_map<uint32_t, uint64_t> drawnAt;  // (FBP << 6 | FBW) -> clock of the last kick
    std::unordered_map<uint64_t, std::shared_ptr<const gslm::Decoded>> decoded;
    std::unordered_map<uint64_t, uint64_t> digestByGen;  // (TEX0, page generations) -> content digest
    bool digestDecodes = false;                          // AOM_GSLM_DUMP (GsPath1Backend::dumpLocalMemory)
    uint64_t decodeDigest = 0;

    Interp() { reset(); }

    void reset() {
        std::memset(reg, 0, sizeof(reg));
        reg[R_PRMODECONT] = 1;  // GS power-on value: attributes from PRIM
        qReg = 1.0f;
        cur = Vertex{};
        qn = 0;
    }

    const uint8_t* mem(uint32_t a) const {
        return reinterpret_cast<const uint8_t*>(memBias + static_cast<uintptr_t>(a));
    }
    uint64_t rd64(uint32_t a) const {
        uint64_t v;
        std::memcpy(&v, mem(a), 8);
        return v;
    }
    uint32_t rd32(uint32_t a) const {
        uint32_t v;
        std::memcpy(&v, mem(a), 4);
        return v;
    }

    static float f32(uint32_t w) {
        float f;
        std::memcpy(&f, &w, 4);
        return f;
    }

    // ---- GS ------------------------------------------------------------------------------------

    uint16_t attributes() const {
        const uint16_t type = static_cast<uint16_t>(reg[R_PRIM] & PRIM_TYPE_MASK);
        const uint16_t attr = (reg[R_PRMODECONT] & 1) ? static_cast<uint16_t>(reg[R_PRIM] & PRIM_ATTR_MASK)
                                                      : static_cast<uint16_t>(reg[R_PRMODE] & PRIM_ATTR_MASK);
        return static_cast<uint16_t>(type | attr);
    }

    static int needed(uint8_t type) {
        switch (type) {
        case P_POINT:
            return 1;
        case P_LINE:
        case P_LINESTRIP:
        case P_SPRITE:
            return 2;
        case P_TRI:
        case P_TRISTRIP:
        case P_TRIFAN:
            return 3;
        default:
            return 0;
        }
    }

    void writeReg(uint8_t r, uint64_t v) {
        switch (r) {
        case R_PRIM:
            emitKnown = emitKnown && reg[R_PRIM] == (v & PRIM_MASK);
            reg[R_PRIM] = v & PRIM_MASK;
            wrote[R_PRIM] = true;
            qn = 0;  // a PRIM write restarts the vertex queue
            return;
        case R_RGBAQ:
            cur.r = static_cast<uint8_t>(v);
            cur.g = static_cast<uint8_t>(v >> 8);
            cur.b = static_cast<uint8_t>(v >> 16);
            cur.a = static_cast<uint8_t>(v >> 24);
            cur.q = f32(static_cast<uint32_t>(v >> 32));
            break;
        case R_ST:
            cur.s = f32(static_cast<uint32_t>(v));
            cur.t = f32(static_cast<uint32_t>(v >> 32));
            break;
        case R_UV:
            cur.u = static_cast<uint16_t>(v & UV_COORD_MASK);
            cur.v = static_cast<uint16_t>((v >> UV_V_SHIFT) & UV_COORD_MASK);
            break;
        case R_FOG:
            cur.fog = static_cast<uint8_t>(v >> 56);
            break;
        case R_XYZF2:
        case R_XYZF3:
            vertex(static_cast<uint16_t>(v), static_cast<uint16_t>(v >> 16),
                   static_cast<uint32_t>((v >> XYZ_Z_SHIFT) & XYZF_Z_MASK), static_cast<uint8_t>(v >> 56), true,
                   r == R_XYZF2);
            return;
        case R_XYZ2:
        case R_XYZ3:
            vertex(static_cast<uint16_t>(v), static_cast<uint16_t>(v >> 16), static_cast<uint32_t>(v >> 32), 0, false,
                   r == R_XYZ2);
            return;
        case R_TEX2_1:
        case R_TEX2_2: {
            // TEX2 rewrites TEX0's PSM and CLUT fields and loads the CLUT as a TEX0 write would.
            const uint8_t t = r == R_TEX2_1 ? R_TEX0_1 : R_TEX0_2;
            const uint64_t mask = (0x3Full << 20) | (~0ull << 37);
            emitKnown = false;
            reg[t] = (reg[t] & ~mask) | (v & mask);
            wrote[t] = true;
            if (lm)
                lm->texWrite(reg[t]);
            break;
        }
        case R_TEX0_1:
        case R_TEX0_2:
            emitKnown = false;
            if (lm)
                lm->texWrite(v);
            break;
        case R_TRXDIR:
            emitKnown = false;
            if (lm)
                lm->trxdir(reg[R_BITBLTBUF], reg[R_TRXPOS], reg[R_TRXREG], v);
            break;
        case R_HWREG:
            emitKnown = false;
            if (lm)
                lm->data64(v);
            break;
        default:
            emitKnown = emitKnown && r < 0x64 && reg[r] == v;
            break;
        }
        if (r < 0x64) {
            reg[r] = v;
            wrote[r] = true;
        }
    }

    // The texture a textured primitive samples when TEX0 names transferred pages, decoded from
    // local memory and the CLUT as they are now; later transfers do not change it.
    struct LastUpload {
        uint64_t tex0 = 0, texa = 0, mut = ~0ull;
        std::shared_ptr<const gslm::Decoded> d;
    } lastUpload;
    std::shared_ptr<const gslm::Decoded> uploadFor(uint64_t tex0, uint64_t texa) {
        if (!lm || lm->transfers == 0)
            return nullptr;
        LastUpload& l = lastUpload;
        if (l.tex0 == tex0 && l.texa == texa && l.mut == lm->mut)
            return l.d;
        l.tex0 = tex0;
        l.texa = texa;
        l.mut = lm->mut;
        l.d = uploadLookup(tex0, texa);
        return l.d;
    }
    std::shared_ptr<const gslm::Decoded> uploadLookup(uint64_t tex0, uint64_t texa) {
        uint64_t gen = 0;
        if (!lm->uploaded(tex0, &gen))
            return nullptr;
        const uint64_t genKey = (tex0 & 0x3FFFFFFFFull) * 0x9E3779B97F4A7C15ull ^ gen;
        auto g = digestByGen.find(genKey);
        if (g == digestByGen.end()) {
            if (digestByGen.size() >= 1024)
                digestByGen.clear();
            g = digestByGen.emplace(genKey, lm->contentDigest(tex0)).first;
        }
        const uint64_t content = g->second;
        const int bpp = gslm::bitsPerPixel(static_cast<uint32_t>((tex0 >> TEX0_PSM_SHIFT) & TEX0_PSM_MASK));
        uint64_t key = (tex0 & 0x1FFFFFFFFFFFFFFFull) * 0x9E3779B97F4A7C15ull;
        key ^= content + 0x7F4A7C159E3779B9ull + (key << 6) + (key >> 2);
        key ^= (texa & (TEXA_TA1 | TEXA_AEM | TEXA_TA0_MASK)) * 0xC2B2AE3D27D4EB4Full;
        if (bpp <= 8) {  // the CLUT entries it can index
            const uint32_t csa = static_cast<uint32_t>((tex0 >> TEX0_CSA_SHIFT) & TEX0_CSA_MASK);
            const bool ct32 = ((tex0 >> TEX0_CPSM_SHIFT) & TEX0_CPSM_MASK) == gslm::PSMCT32;
            const uint32_t base = bpp == 4 ? (ct32 ? (csa & 15) : csa) * 16 : 0, n = bpp == 4 ? 16 : 256;
            for (uint32_t i = 0; i < n; ++i)
                key = (key ^ lm->clut[(base + i) & 511]) * 0x100000001B3ull;
        }
        auto it = decoded.find(key);
        if (it != decoded.end())
            return it->second;
        if (decoded.size() >= 256)
            decoded.clear();
        auto d = std::make_shared<gslm::Decoded>();
        d->key = key;
        lm->decode(tex0, texa, d->rgba, d->w, d->h, &d->alphaHi);
        ++cnt.decodes;
        cnt.decodedPixels += d->w * d->h;
        if (digestDecodes) {
            for (const uint32_t c : d->rgba)
                decodeDigest = (decodeDigest ^ c) * 0x100000001B3ull;
            for (const uint8_t a : d->alphaHi)
                decodeDigest = (decodeDigest ^ a) * 0x100000001B3ull;
            decodeDigest = (decodeDigest ^ key) * 0x100000001B3ull;
        }
        decoded.emplace(key, d);
        return d;
    }

    void vertex(uint16_t X, uint16_t Y, uint32_t Z, uint8_t F, bool hasF, bool kick) {
        const uint16_t attr = attributes();
        const bool ctxt2 = (attr & PRIM_CTXT) != 0;
        const uint64_t ofs = reg[ctxt2 ? R_XYOFFSET_2 : R_XYOFFSET_1];
        Vertex v = cur;
        v.x = (static_cast<float>(X) - static_cast<float>(ofs & XYOFFSET_MASK)) / 16.0f;
        v.y = (static_cast<float>(Y) - static_cast<float>((ofs >> XYOFFSET_OFY_SHIFT) & XYOFFSET_MASK)) / 16.0f;
        v.z = Z;
        if (hasF)
            v.fog = F;
        const uint8_t type = static_cast<uint8_t>(attr & 7);
        const int n = needed(type);
        if (n == 0)
            return;  // type 7 is reserved: nothing is drawn
        queue[qn++] = v;
        if (qn < n)
            return;
        if (kick)
            emit(type, attr);
        switch (type) {  // what the queue keeps for the next vertex
        case P_LINESTRIP:
            queue[0] = queue[1];
            qn = 1;
            break;
        case P_TRISTRIP:
            queue[0] = queue[1];
            queue[1] = queue[2];
            qn = 2;
            break;
        case P_TRIFAN:
            queue[1] = queue[2];
            qn = 2;
            break;
        default:
            qn = 0;
            break;
        }
    }

    void emit(uint8_t type, uint16_t attr) {
        ++cnt.kicks;
        if (suppressKicks || out == nullptr)
            return;
        Batch* b;
        if (emitKnown && emitAttr == attr && emitOut == out && emitCount == out->size()) {
            b = &out->back();
            if (emitClock)
                *emitClock = ++*lm->clock;
        } else {
            const bool ctxt2 = (attr & PRIM_CTXT) != 0;
            uint8_t topo;
            switch (type) {
            case P_POINT:
                topo = P_POINT;
                break;
            case P_LINE:
            case P_LINESTRIP:
                topo = P_LINE;
                break;
            case P_SPRITE:
                topo = P_SPRITE;
                break;
            default:
                topo = P_TRI;
                break;
            }
            const uint16_t key = static_cast<uint16_t>((attr & PRIM_ATTR_MASK) | topo);
            const uint64_t alpha = reg[ctxt2 ? R_ALPHA_2 : R_ALPHA_1];
            const uint64_t test = reg[ctxt2 ? R_TEST_2 : R_TEST_1];
            const uint64_t frame = reg[ctxt2 ? R_FRAME_2 : R_FRAME_1];
            const uint64_t zbuf = reg[ctxt2 ? R_ZBUF_2 : R_ZBUF_1];
            const uint64_t tex0 = reg[ctxt2 ? R_TEX0_2 : R_TEX0_1];
            const uint64_t sc = reg[ctxt2 ? R_SCISSOR_2 : R_SCISSOR_1];
            const uint64_t ofs = reg[ctxt2 ? R_XYOFFSET_2 : R_XYOFFSET_1];
            const uint64_t fba = reg[ctxt2 ? R_FBA_2 : R_FBA_1];
            std::shared_ptr<const gslm::Decoded> upload;
            uint32_t texKey = ~0u;
            if (attr & PRIM_TME) {
                const uint32_t tbp = static_cast<uint32_t>(tex0 & TEX0_TBP0_MASK);
                uint64_t at = 0;
                if ((tbp & 31) == 0) {
                    texKey = ((tbp >> 5) << 6) | static_cast<uint32_t>((tex0 >> TEX0_TBW_SHIFT) & TEX0_TBW_MASK);
                    const auto it = drawnAt.find(texKey);
                    if (it != drawnAt.end())
                        at = it->second;
                }
                if (!wantsUpload || wantsUpload(tex0, at))
                    upload = uploadFor(tex0, reg[R_TEXA]);
            }
            const uint32_t frameKey =
                static_cast<uint32_t>(((frame & FRAME_FBP_MASK) << 6) | ((frame >> FRAME_FBW_SHIFT) & FRAME_FBW_MASK));
            emitClock = nullptr;
            if (lm && lm->clock) {
                emitClock = &drawnAt[frameKey];
                *emitClock = ++*lm->clock;
            }
            b = out->empty() ? nullptr : &out->back();
            if (!b || b->prim != key || b->alpha != alpha || b->test != test || b->frame != frame || b->zbuf != zbuf ||
                b->tex0 != tex0 || b->scissor != sc || b->xyoffset != ofs || b->pabe != reg[R_PABE] || b->fba != fba ||
                b->fogcol != reg[R_FOGCOL] || b->packet != packet || b->clamp != reg[ctxt2 ? R_CLAMP_2 : R_CLAMP_1] ||
                b->tex1 != reg[ctxt2 ? 0x15 : 0x14] || b->texa != reg[0x3B] || b->colclamp != reg[0x46] ||
                b->upload != upload) {
                out->push_back(Batch{});
                b = &out->back();
                if (!spareVerts.empty()) {
                    b->verts.swap(spareVerts.back());
                    spareVerts.pop_back();
                }
                b->topo = topo;
                b->prim = key;
                b->alpha = alpha;
                b->test = test;
                b->frame = frame;
                b->zbuf = zbuf;
                b->tex0 = tex0;
                b->scissor = sc;
                b->xyoffset = ofs;
                b->pabe = reg[R_PABE];
                b->fba = fba;
                b->fogcol = reg[R_FOGCOL];
                b->packet = packet;
                b->clamp = reg[ctxt2 ? R_CLAMP_2 : R_CLAMP_1];
                b->tex1 = reg[ctxt2 ? 0x15 : 0x14];
                b->texa = reg[0x3B];
                b->colclamp = reg[0x46];
                b->upload = upload;
            }
            // A primitive that samples its own target sees its clock move, so the next one decides again.
            emitKnown = texKey != frameKey;
            emitAttr = attr;
            emitOut = out;
            emitCount = out->size();
        }
        const int n = needed(type);
        Vertex tri[3];
        if (type == P_TRIFAN) {
            tri[0] = queue[0];
            tri[1] = queue[1];
            tri[2] = queue[2];
        } else
            for (int i = 0; i < n; ++i)
                tri[i] = queue[i];
        // Flat shading (IIP=0) and every sprite take the colour of the vertex that kicked.
        if ((attr & PRIM_IIP) == 0 || type == P_SPRITE) {
            for (int i = 0; i < n - 1; ++i) {
                tri[i].r = tri[n - 1].r;
                tri[i].g = tri[n - 1].g;
                tri[i].b = tri[n - 1].b;
                tri[i].a = tri[n - 1].a;
            }
        }
        for (int i = 0; i < n; ++i)
            b->verts.push_back(tri[i]);
        ++cnt.drawn;
    }

    // ---- GIF -----------------------------------------------------------------------------------

    struct Gif {
        bool inTag = false;
        uint32_t nloop = 0, nreg = 0, flg = 0, idx = 0;
        uint64_t regs = 0;
        bool eop = false;
    } gif;

    void gifQword(const uint8_t* q) {
        uint64_t lo, hi;
        std::memcpy(&lo, q, 8);
        std::memcpy(&hi, q + 8, 8);
        if (!gif.inTag) {
            ++cnt.gifTags;
            gif.nloop = static_cast<uint32_t>(lo & GIFTAG_NLOOP_MASK);
            gif.eop = ((lo >> GIFTAG_EOP_SHIFT) & 1) != 0;
            const bool pre = ((lo >> GIFTAG_PRE_SHIFT) & 1) != 0;
            gif.flg = static_cast<uint32_t>((lo >> GIFTAG_FLG_SHIFT) & GIFTAG_FLG_MASK);
            gif.nreg = static_cast<uint32_t>((lo >> GIFTAG_NREG_SHIFT) & GIFTAG_NREG_MASK);
            if (gif.nreg == 0)
                gif.nreg = 16;
            gif.regs = hi;
            gif.idx = 0;
            if (pre && gif.flg == FLG_PACKED)
                writeReg(R_PRIM, (lo >> GIFTAG_PRIM_SHIFT) & GIFTAG_PRIM_MASK);
            if (gif.flg == FLG_PACKED)
                qReg = 1.0f;  // Q is 1.0 at each GIFtag until a PACKED ST sets it
            gif.inTag = gif.nloop != 0;
            return;
        }
        switch (gif.flg) {
        case FLG_PACKED: {  // one register per qword
            const uint8_t d = static_cast<uint8_t>((gif.regs >> (4 * (gif.idx % gif.nreg))) & GIFTAG_REGS_DESC_MASK);
            packed(d, lo, hi);
            ++gif.idx;
            break;
        }
        case FLG_REGLIST: {  // two registers per qword
            for (int h = 0; h < 2 && gif.idx < gif.nloop * gif.nreg; ++h) {
                const uint8_t d =
                    static_cast<uint8_t>((gif.regs >> (4 * (gif.idx % gif.nreg))) & GIFTAG_REGS_DESC_MASK);
                const uint64_t v = h == 0 ? lo : hi;
                if (d != PK_AD && d != PK_NOP)
                    writeReg(reglistAddr(d), v);
                ++gif.idx;
            }
            break;
        }
        default:  // IMAGE: NLOOP data qwords
            emitKnown = false;
            if (lm)
                lm->image(q, 2);
            ++gif.idx;
            break;
        }
        const uint32_t total = gif.flg <= 1 ? gif.nloop * gif.nreg : gif.nloop;
        if (gif.idx >= total)
            gif.inTag = false;
    }

    // REGLIST descriptor -> register address; descriptors 0x0..0xD name registers 0x00..0x0D.
    static uint8_t reglistAddr(uint8_t d) { return d; }

    void packed(uint8_t d, uint64_t lo, uint64_t hi) {
        const uint32_t w0 = static_cast<uint32_t>(lo), w1 = static_cast<uint32_t>(lo >> 32);
        const uint32_t w2 = static_cast<uint32_t>(hi), w3 = static_cast<uint32_t>(hi >> 32);
        switch (d) {
        case PK_PRIM:
            writeReg(R_PRIM, lo & PRIM_MASK);
            break;
        case PK_RGBAQ:
            cur.r = static_cast<uint8_t>(w0);
            cur.g = static_cast<uint8_t>(w1);
            cur.b = static_cast<uint8_t>(w2);
            cur.a = static_cast<uint8_t>(w3);
            cur.q = qReg;
            break;
        case PK_ST:
            cur.s = f32(w0);
            cur.t = f32(w1);
            qReg = f32(w2);
            break;
        case PK_UV:
            cur.u = static_cast<uint16_t>(w0 & UV_COORD_MASK);
            cur.v = static_cast<uint16_t>(w1 & UV_COORD_MASK);
            break;
        case PK_XYZF2: {
            const bool adc = ((w3 >> 15) & 1) != 0;
            vertex(static_cast<uint16_t>(w0), static_cast<uint16_t>(w1), (w2 >> 4) & XYZF_Z_MASK,
                   static_cast<uint8_t>(w3 >> 4), true, !adc);
            break;
        }
        case PK_XYZ2: {
            const bool adc = ((w3 >> 15) & 1) != 0;
            vertex(static_cast<uint16_t>(w0), static_cast<uint16_t>(w1), w2, 0, false, !adc);
            break;
        }
        case PK_FOG:
            cur.fog = static_cast<uint8_t>(w3 >> 4);
            break;
        case PK_AD:
            writeReg(static_cast<uint8_t>(hi & GIF_AD_ADDR_MASK), lo);
            break;
        case PK_NOP:
            break;
        default:
            writeReg(d, lo);
            break;  // TEX0/CLAMP/XYZF3/XYZ3: raw format
        }
    }

    // ---- VIF1 ----------------------------------------------------------------------------------

    struct Vif {
        uint32_t skipWords = 0;    // payload words of a command that is not DIRECT
        uint32_t directWords = 0;  // DIRECT/DIRECTHL payload words still to come
        uint8_t qbuf[16] = {};
        uint32_t qfill = 0;
    } vif;

    // Returns false on a command this interpreter does not know the size of; the rest of the
    // chain cannot be framed after that.
    bool vifWord(uint32_t w) {
        if (vif.directWords) {
            std::memcpy(vif.qbuf + vif.qfill, &w, 4);
            vif.qfill += 4;
            --vif.directWords;
            if (vif.qfill == 16) {
                ++cnt.directQw;
                gifQword(vif.qbuf);
                vif.qfill = 0;
            }
            return true;
        }
        if (vif.skipWords) {
            --vif.skipWords;
            return true;
        }
        const uint8_t cmd = static_cast<uint8_t>((w >> VIFCODE_CMD_SHIFT) & VIFCODE_CMD_MASK);
        const uint32_t imm = w & VIFCODE_IMM_MASK;
        const uint32_t num = (w >> VIFCODE_NUM_SHIFT) & VIFCODE_NUM_MASK;
        switch (cmd) {
        case VIF_NOP:
        case VIF_STCYCL:
        case VIF_OFFSET:
        case VIF_BASE:
        case VIF_ITOP:
        case VIF_STMOD:
        case VIF_MSKPATH3:
        case VIF_MARK:
        case VIF_FLUSHE:
        case VIF_FLUSH:
        case VIF_FLUSHA:
            return true;
        case VIF_MSCAL:
        case VIF_MSCALF:
        case VIF_MSCNT:
            ++cnt.vuCmds;
            return true;
        case VIF_STMASK:
            vif.skipWords = 1;
            return true;
        case VIF_STROW:
        case VIF_STCOL:
            vif.skipWords = 4;
            return true;
        case VIF_MPG:
            ++cnt.vuCmds;
            vif.skipWords = (num ? num : 256) * 2;
            return true;
        case VIF_DIRECT:
        case VIF_DIRECTHL:
            vif.directWords = (imm ? imm : 65536) * 4;
            vif.qfill = 0;
            return true;
        default:
            if (cmd >= VIF_UNPACK) {
                ++cnt.vuCmds;
                const uint32_t vn = (cmd >> VIF_UNPACK_VN_SHIFT) & VIF_UNPACK_VNVL_MASK,
                               vl = cmd & VIF_UNPACK_VNVL_MASK;
                const uint32_t n = num ? num : 256;
                const uint32_t bits = (vn == 3 && vl == 3) ? n * 16 : n * (vn + 1) * (32u >> vl);
                vif.skipWords = (bits + 31) / 32;
                return true;
            }
            return false;
        }
    }

    // ---- DMAC source chain -----------------------------------------------------------------

    // Walk the chain that starts at `addr`, the way the DL's `call` tag enters it: until a `ret`
    // with an empty address stack, or an `end`. The tag's upper 64 bits go to VIF1 as two
    // commands (TTE) -- that is where gsRegEnd puts its FLUSHE / DIRECT pair.
    void runChain(uint32_t addr) {
        uint32_t asr[2] = {0, 0};
        int sp = 0;
        packet = addr;
        emitKnown = false;
        std::memset(wrote, 0, sizeof(wrote));
        vif = Vif{};
        gif = Gif{};
        for (int guard = 0; guard < 4096; ++guard) {
            if (addr == 0 || (addr & 0xF) != 0 || (readable && !readable(addr, 16))) {
                ++cnt.aborted;
                return;
            }
            ++cnt.dmaTags;
            const uint64_t tag = rd64(addr);
            const uint32_t qwc = static_cast<uint32_t>(tag & DMATAG_QWC_MASK);
            const uint32_t id = static_cast<uint32_t>((tag >> DMATAG_ID_SHIFT) & DMATAG_ID_MASK);
            const uint32_t ta =
                ps2mem::fromMasked(static_cast<uint32_t>((tag >> DMATAG_ADDR_SHIFT) & DMATAG_ADDR_MASK));
            if (!vifWord(rd32(addr + 8)) || !vifWord(rd32(addr + 12))) {
                ++cnt.aborted;
                return;
            }
            // Source of this tag's data, and the next tag.
            uint32_t data = addr + 16, next = 0;
            bool stop = false;
            switch (id) {
            case DMA_REFE:
                data = ta;
                stop = true;
                break;
            case DMA_CNT:
                next = data + qwc * 16;
                break;
            case DMA_NEXT:
                next = ta;
                break;
            case DMA_REF:
            case DMA_REFS:
                data = ta;
                next = addr + 16;
                break;  // ref / refs
            case DMA_CALL:
                if (sp >= 2) {
                    ++cnt.aborted;
                    return;
                }
                asr[sp++] = data + qwc * 16;
                next = ta;
                break;
            case DMA_RET:
                if (sp == 0)
                    stop = true;
                else
                    next = asr[--sp];
                break;
            default:  // DMA_END
                stop = true;
                break;
            }
            if (qwc && readable && !readable(data, qwc * 16)) {
                ++cnt.aborted;
                return;
            }
            for (uint32_t i = 0; i < qwc * 4;) {
                // A non-DIRECT payload (UNPACK, MPG, STMASK...) is skipped unread, in one step.
                if (vif.skipWords && !vif.directWords) {
                    const uint32_t n = (std::min)(vif.skipWords, qwc * 4 - i);
                    vif.skipWords -= n;
                    i += n;
                    continue;
                }
                // DIRECT IMAGE data: the whole qwords this tag holds go to local memory in one call.
                if (lm && vif.directWords >= 4 && vif.qfill == 0 && gif.inTag && gif.flg >= 2 && qwc * 4 - i >= 4) {
                    const uint32_t n =
                        (std::min)((std::min)(vif.directWords / 4, (qwc * 4 - i) / 4), gif.nloop - gif.idx);
                    emitKnown = false;
                    lm->image(mem(data + i * 4), 2u * n);
                    vif.directWords -= 4 * n;
                    cnt.directQw += n;
                    gif.idx += n;
                    if (gif.idx >= gif.nloop)
                        gif.inTag = false;
                    i += 4 * n;
                    continue;
                }
                if (vif.directWords >= 4 && vif.qfill == 0 && qwc * 4 - i >= 4) {
                    ++cnt.directQw;
                    vif.directWords -= 4;
                    gifQword(mem(data + i * 4));
                    i += 4;
                    continue;
                }
                if (!vifWord(rd32(data + i * 4))) {
                    ++cnt.aborted;
                    return;
                }
                ++i;
            }
            if (stop)
                return;
            addr = next;
        }
        ++cnt.aborted;
    }
};

}  // namespace gsp1
}  // namespace kernel
