#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <algorithm>
#include <array>
#include <vector>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <map>
#include <unordered_map>
#include <SDL.h>
#include "gs_mesh_backend.h"      // getGsMeshBackend (textured program + sampler), kFaithfulDrawState
#include "../asset/nmo_loader.h"  // readU32, loadNto, NtoTexture (house NTO2 decode/deswizzle)
#include "../asset/big_head_backend.h"
#include "../asset/cloth_owner_backend.h"
#include "../model/mesh_work_struct.h"
#include "../../kernel/kernel.h"  // kernel::iosDlPushLayer / iosDlPopLayer

namespace manager {

struct ClothMeshBackend {
    bgfx::VertexLayout layout;
    bool layoutInit = false;

    static uint32_t layerSurface(int32_t layer) {
        const uint32_t arr = readU32(ptr(cell::manager::modelArray));
        return arr != 0 ? readU32(ptr(arr + static_cast<uint32_t>(layer) * 4u)) : 0u;
    }
    static int32_t layerTexture(int32_t layer) {
        const uint32_t heads = readU32(ptr(cell::manager::texSlotArrayACell));
        if (heads == 0)
            return 0;
        int32_t tex = 0;
        uint32_t node = readU32(ptr(heads + static_cast<uint32_t>(layer) * 4u));
        for (int guard = 0; node != 0 && guard < 4096; ++guard) {
            if (readU32(ptr(node)) == 0) {
                const uint32_t t0 = readU32(ptr(node + 0x10)), t1 = readU32(ptr(node + 0x14));
                if (t0 != 0 || t1 != 0)
                    tex = static_cast<int32_t>(t0 != 0 ? t0 : t1);
            }
            node = readU32(ptr(node + 0x1C));
        }
        return tex;
    }

    void ensureLayout() {
        if (layoutInit)
            return;
        layout.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .end();
        layoutInit = true;
    }

    struct ClothVertex {
        float px, py, pz;
        float nx, ny, nz;
        float s, t;
        uint32_t rgba;
    };

    // 1x1 opaque-white fallback texture (ModelRenderer's twin is private to it).
    // One handle per process; bgfx frees all textures at shutdown.
    static bgfx::TextureHandle white1x1() {
        static bgfx::TextureHandle s_white = BGFX_INVALID_HANDLE;
        if (!bgfx::isValid(s_white)) {
            static const uint8_t kWhite[4] = {0xFF, 0xFF, 0xFF, 0xFF};
            s_white = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA8,
                                            BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT,
                                            bgfx::copy(kWhite, sizeof(kWhite)));
        }
        return s_white;
    }

    std::map<uint32_t, bgfx::TextureHandle> ntoCache;  // by NTO2 header address
    // The TEX1 texTransResolve builds for each decoded texture (NtoTexture::tex1), by handle.
    std::unordered_map<uint16_t, uint64_t> tex1Of;
    std::unordered_map<uint16_t, float> lodShiftOf;        // texture-pack replacements: RenderSurface::lodShift
    std::unordered_map<uint32_t, texenh::Pending> upWait;  // by NTO2: an upscale still being made
    uint32_t packGen = 0;                                  // texenh::generation() ntoCache was built under

    // A decode whose NTO2 block went onto a free list (dropRange), kept until no queued draw can still hold its
    // handle (GsMeshBackend::queueGen).
    struct Retired {
        uint32_t nto;
        bgfx::TextureHandle h;
        bool waiting;
        texenh::Pending wait;
        uint32_t gen;
    };
    std::vector<Retired> retired;
    void releaseHandle(bgfx::TextureHandle h) {
        if (h.idx == white1x1().idx)
            return;
        if (std::none_of(ntoCache.begin(), ntoCache.end(), [&](const auto& e) { return e.second.idx == h.idx; })) {
            tex1Of.erase(h.idx);
            lodShiftOf.erase(h.idx);
        }
        if (!texenh::release(h)) {
            unregisterLoadedTexture(h);
            bgfx::destroy(h);
        }
    }
    void reap() {
        const uint32_t gen = getGsMeshBackend().queueGen;
        size_t keep = 0;
        for (size_t i = 0; i < retired.size(); ++i) {
            if (retired[i].gen == gen)
                retired[keep++] = std::move(retired[i]);
            else
                releaseHandle(retired[i].h);
        }
        retired.resize(keep);
    }
    // A heap range linked free (aomcc_heapBlockFreed): the address can next hold another texture.
    void dropRange(uint32_t lo, uint32_t hi) {
        if (!retired.empty())
            reap();
        for (auto it = ntoCache.lower_bound(lo); it != ntoCache.end() && it->first < hi; it = ntoCache.erase(it)) {
            Retired r{it->first, it->second, false, {}, getGsMeshBackend().queueGen};
            if (auto w = upWait.find(it->first); w != upWait.end()) {
                r.wait = std::move(w->second);
                r.waiting = true;
                upWait.erase(w);
            }
            retired.push_back(std::move(r));
        }
    }
    // A garbage move of the NTO2 block (garbageNtoCallBack) copies it unchanged: its decode follows it. The slide
    // frees the vacated range first, which may hold the old header.
    void moveTexture(uint32_t oldNto, uint32_t newNto) {
        if (oldNto == 0 || newNto == 0 || oldNto == newNto)
            return;
        bgfx::TextureHandle h = BGFX_INVALID_HANDLE;
        bool waiting = false;
        texenh::Pending wait;
        if (auto it = ntoCache.find(oldNto); it != ntoCache.end()) {
            h = it->second;
            ntoCache.erase(it);
            if (auto w = upWait.find(oldNto); w != upWait.end()) {
                wait = std::move(w->second);
                waiting = true;
                upWait.erase(w);
            }
        } else {
            auto r = std::find_if(retired.rbegin(), retired.rend(), [&](const Retired& e) { return e.nto == oldNto; });
            if (r == retired.rend())
                return;
            h = r->h;
            waiting = r->waiting;
            wait = std::move(r->wait);
            retired.erase(std::next(r).base());
        }
        dropRange(newNto, newNto + 1);
        ntoCache.emplace(newNto, h);
        if (waiting)
            upWait[newNto] = std::move(wait);
    }

    // ps2mem 1:1 window cast — identical idiom to disp()/gs_mesh_backend's rd32.
    static const uint8_t* ptr(uint32_t addr) { return reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(addr)); }

    // The bgfx texture for a texture object (the texTransRequest argument): its NTO2 blob at
    // +0x20, its XFF at +0x1c (blob size at +0x14). Reuses the house decode+upload (loadNto ->
    // ModelRenderer::createNtoTexture); returns the shared 1x1 white on any failed resolve.
    bgfx::TextureHandle resolveClothTex(int32_t texObjArg) {
        if (packGen != texenh::generation()) {
            packGen = texenh::generation();
            for (const auto& e : ntoCache)
                if (e.second.idx != white1x1().idx && !texenh::release(e.second)) {
                    unregisterLoadedTexture(e.second);
                    bgfx::destroy(e.second);
                }
            ntoCache.clear();
            tex1Of.clear();
            lodShiftOf.clear();
            upWait.clear();
        }
        const uint32_t resPtr = static_cast<uint32_t>(texObjArg);
        if (resPtr < 0x100000)
            return white1x1();

        const uint8_t* res = ptr(resPtr);
        const uint32_t ntoAddr = readU32(res + 0x20);
        const uint32_t xffAddr = readU32(res + 0x1c);
        if (ntoAddr < 0x100000)
            return white1x1();

        auto ni = ntoCache.find(ntoAddr);
        if (ni != ntoCache.end()) {
            const auto w = upWait.find(ntoAddr);
            if (w != upWait.end()) {
                const texenh::Choice c = texenh::choose(w->second, BGFX_SAMPLER_NONE);
                if (!c.wait)
                    upWait.erase(w);
                if (c.valid()) {
                    const bgfx::TextureHandle old = ni->second;
                    tex1Of[c.h.idx] = tex1Of[old.idx];
                    tex1Of.erase(old.idx);
                    lodShiftOf[c.h.idx] = c.lodShift;
                    unregisterLoadedTexture(old);
                    bgfx::destroy(old);
                    ni->second = c.h;
                }
            }
            return ni->second;
        }

        // Fail path: cache white under the blob, log once, return white.
        auto fail = [&](const char* why, uint32_t f1, uint32_t f2) -> bgfx::TextureHandle {
            SDL_Log("[cloth-mesh] tex resolve FAILED (%s) texObj=0x%08x "
                    "f1=0x%08x f2=0x%08x — keeping 1x1 white",
                    why, resPtr, f1, f2);
            bgfx::TextureHandle w = white1x1();
            ntoCache.emplace(ntoAddr, w);
            return w;
        };

        const uint8_t* ntoBytes = ptr(ntoAddr);
        if (!(ntoBytes[0] == 'N' && ntoBytes[1] == 'T' && ntoBytes[2] == 'O' && ntoBytes[3] == '2'))
            return fail("blob not NTO2", ntoAddr, 0);

        const uint32_t ntoSize = (xffAddr >= 0x100000) ? readU32(ptr(xffAddr) + 0x14) : 0;
        NtoTexture tex;
        if (!loadNto(ntoBytes, ntoSize, tex) || tex.width == 0)
            return fail("loadNto decode", ntoAddr, ntoSize);

        std::vector<uint8_t> chain = ModelRenderer::ntoTextureChain(tex);
        const texenh::UpSrc up{chain.data(), chain.size(), tex.width, tex.height};
        texenh::Pending pending = texenh::prepare(ntoBytes, ntoSize, tex.clut.data(), tex.clut.size(), tex.rgba.data(),
                                                  BGFX_SAMPLER_NONE, "cloth", tex.alphaHi.empty() ? &up : nullptr);
        const texenh::Choice c = texenh::choose(pending, BGFX_SAMPLER_NONE);
        if (c.valid())
            lodShiftOf[c.h.idx] = c.lodShift;
        if (c.wait)
            upWait[ntoAddr] = std::move(pending);
        bgfx::TextureHandle h = c.valid() ? c.h : ModelRenderer::createNtoTexture(tex, std::move(chain));
        if (!bgfx::isValid(h))
            return fail("createTexture2D", ntoAddr, ntoSize);
        tex1Of[h.idx] = tex.tex1();

        if (AOM_DBG_ON(DiagCloth)) {
            SDL_Log("[cloth-mesh] tex resolved texObj=0x%08x nto=0x%08x %ux%u psm=0x%02x", resPtr, ntoAddr, tex.width,
                    tex.height, tex.psm);
        }
        ntoCache.emplace(ntoAddr, h);
        return h;
    }

    void resolveClothGs(uint32_t surf, int32_t texObj, uint64_t& gsAlpha, uint64_t& gsTest) {
        gsAlpha = 0;
        gsTest = 0;
        if (surf < 0x100000)
            return;
        const uint8_t* se = ptr(surf);
        // ALPHA_1 value @+0x80 (reg id 0x42 @+0x88).
        if (readU32(se + 0x88) == 0x42)
            std::memcpy(&gsAlpha, se + 0x80, 8);
        // Scan the A+D block (+0x80..+0xF0, 16B entries {value@+0, regid@+8}) for TEST_1 (0x47).
        for (uint32_t ad = 0x80; ad <= 0xF0; ad += 0x10) {
            if (readU32(se + ad + 8) == 0x47) {
                std::memcpy(&gsTest, se + ad, 8);
                break;
            }
        }
        // Otherwise the TEST_1 the texture's bind packet sets (modelSetSurface's texture request;
        // texTransResolve 0x40078460..0x400784EC packs NTO2+0x80/+0x84/+0x88).
        const uint32_t resPtr = static_cast<uint32_t>(texObj);
        if ((gsTest & 1u) || resPtr < 0x100000)
            return;
        const uint32_t ntoAddr = readU32(ptr(resPtr) + 0x20);
        if (ntoAddr < 0x100000 || std::memcmp(ptr(ntoAddr), "NTO2", 4) != 0)
            return;
        NtoTexture t;
        t.atst = readU32(ptr(ntoAddr) + 0x80);
        t.aref = readU32(ptr(ntoAddr) + 0x84);
        t.afail = readU32(ptr(ntoAddr) + 0x88);
        gsTest = t.test();
    }

    void disp(int32_t meshObj) {
        auto& gs = getGsMeshBackend();
        if (!gs.initialized) {
            static bool warned = false;
            if (!warned) {
                warned = true;
                SDL_Log("[cloth-mesh] meshDisp reached before GsMeshBackend init — skipped");
            }
            return;
        }
        gs.routeQueue();  // coop_split_render: the interpolation copy goes to the half the draw goes to
        const uint8_t* objP = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(meshObj)));
        if (!objP || reinterpret_cast<const ::kernel::IsysObj*>(objP)->type != ::kernel::kMeshObject)
            return;
        const ::manager::MeshWork* work = &reinterpret_cast<const ::manager::MeshObject*>(objP)->mesh20;
        const int32_t rows = static_cast<int32_t>(work->rows);
        const int32_t cols = static_cast<int32_t>(work->cols);
        const int32_t flip = static_cast<int32_t>(work->bufferIndex);
        const uint8_t* buf = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(work->buffers[flip]));
        if (!buf || rows < 2 || cols < 2 || rows > 64 || cols > 64)
            return;

        ensureLayout();
        const uint32_t numVerts = static_cast<uint32_t>(rows * cols);
        const uint32_t numIdx = static_cast<uint32_t>((rows - 1) * (cols - 1) * 6);
        // The draw owns its vertices and takes its transient buffers when it replays, which can be in a
        // later bgfx frame (frame_interpolation).
        std::vector<ClothVertex> verts(numVerts);
        std::vector<uint16_t> indices(numIdx);
        ClothVertex* v = verts.data();
        const int32_t rowStride = cols * 0x40 + 0x10;
        // The matrix routine 0x0138 reads at xtop: displayClothSegmentMesh's copy of ctx+0x1A0 at buffer+0x40.
        std::array<float, 16> xtopM;
        std::memcpy(xtopM.data(), buf + 0x40, sizeof(xtopM));
        // Records are placed by that matrix (cloth: the camera over world points; the death-tentacle
        // ribbon 0x40142598: UnitMatrix over camera-space points). The host view is the camera.
        std::array<float, 16> placeM = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        {
            const ::manager::CameraContext* const camCtx = ::manager::iosgluGetCameraContext();
            if (reinterpret_cast<uintptr_t>(camCtx) >= 0x10000u) {
                const float* cam = camCtx->viewMatrix;
                if (std::memcmp(cam, xtopM.data(), sizeof(xtopM)) != 0) {
                    float camInv[16];
                    bx::mtxInverse(camInv, cam);
                    bx::mtxMul(placeM.data(), xtopM.data(), camInv);
                }
            }
        }
        std::vector<float> normCol(static_cast<size_t>(numVerts) * 7u);  // normal xyz, colour rgba
        // Big head (link/bridges/big_head.h): a grid hung on the grown head draws grown with it, about the same joint.
        float headK = 1.0f, headJoint[3] = {};
        const bool bigHead = !big_head::scaled().empty() && big_head::clothScale(meshObj, headK, headJoint);
        for (int32_t r = 0; r < rows; r++) {
            for (int32_t c = 0; c < cols; c++) {
                const uint8_t* rec = buf + 0xB0 + r * rowStride + c * 0x40;
                const float* pos = reinterpret_cast<const float*>(rec + 0x00);
                const float* nrm = reinterpret_cast<const float*>(rec + 0x10);
                const float* st = reinterpret_cast<const float*>(rec + 0x20);
                const float* col = reinterpret_cast<const float*>(rec + 0x30);
                ClothVertex& o = v[r * cols + c];
                o.px = bigHead ? (pos[0] - headJoint[0]) * headK + headJoint[0] : pos[0];
                o.py = bigHead ? (pos[1] - headJoint[1]) * headK + headJoint[1] : pos[1];
                o.pz = bigHead ? (pos[2] - headJoint[2]) * headK + headJoint[2] : pos[2];
                o.nx = nrm[0];
                o.ny = nrm[1];
                o.nz = nrm[2];
                o.s = st[0];
                o.t = st[1];
                // The GS RGBAQ byte (128 = 1.0) is written at replay, once the VU light is known;
                // fs_textured applies the single GS "*2" modulate.
                o.rgba = 0;
                float* nc = normCol.data() + static_cast<size_t>(r * cols + c) * 7u;
                nc[0] = nrm[0];
                nc[1] = nrm[1];
                nc[2] = nrm[2];
                nc[3] = col[0];
                nc[4] = col[1];
                nc[5] = col[2];
                nc[6] = col[3];
            }
        }
        uint16_t* ix = indices.data();
        uint32_t w = 0;
        for (int32_t r = 0; r < rows - 1; r++) {
            for (int32_t c = 0; c < cols - 1; c++) {
                const uint16_t v00 = static_cast<uint16_t>(r * cols + c);
                const uint16_t v01 = static_cast<uint16_t>(v00 + 1);
                const uint16_t v10 = static_cast<uint16_t>(v00 + cols);
                const uint16_t v11 = static_cast<uint16_t>(v10 + 1);
                ix[w++] = v00;
                ix[w++] = v10;
                ix[w++] = v01;  // no-cull state: winding free
                ix[w++] = v01;
                ix[w++] = v10;
                ix[w++] = v11;
            }
        }

        // The surface and texture modelSetSurface bound on this layer (e.g. wanda_mantle_LV0_mip).
        const int32_t layer = ::kernel::iosDlGetLayer();
        const uint32_t surf = layerSurface(layer);
        // A surface modelSetSurface binds no texture for (record +0x1C == 0, +0x18 bit 5 clear: the white
        // coat's horsechain strips, its mane) still draws textured (meshCreate PRIM TME): the GS holds the
        // layer's last request, here the owner's last layer-6 body entry, horse_hair_white_mip. A layer with
        // no request this frame draws with no texture object (the 1x1 white).
        const bool bindsTexture =
            surf >= 0x100000 && (((readU32(ptr(surf + 0x18)) >> 5) & 1u) != 0 || readU32(ptr(surf + 0x1C)) == 1 ||
                                 readU32(ptr(surf + 0x1C)) == 2);
        const int32_t texObj = bindsTexture || surf < 0x100000 ? layerTexture(layer) : gs.lastTexRequest(layer);
        if (bindsTexture)
            gs.noteTexRequest(layer, texObj);
        bgfx::TextureHandle clothTex = resolveClothTex(texObj);
        uint64_t gsAlpha = 0, gsTest = 0;
        resolveClothGs(surf, texObj, gsAlpha, gsTest);
        uint64_t st = GsMeshBackend::kFaithfulDrawState;
        // (a) Blend from GS ALPHA_1 eq (low byte): 0x48 additive Cs*As+Cd, 0x42
        //     reverse-subtract (both also drop WRITE_Z, translucent pass); 0x44/else keep
        //     the caller's standard-alpha BLEND_ALPHA.
        if (gsAlpha != 0 && (st & BGFX_STATE_BLEND_MASK) != 0) {
            const uint8_t eq = static_cast<uint8_t>(gsAlpha & 0xFF);
            if (eq == 0x48) {
                st = (st & ~(BGFX_STATE_BLEND_MASK | BGFX_STATE_BLEND_EQUATION_MASK | BGFX_STATE_WRITE_Z)) |
                     BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_ONE);
            } else if (eq == 0x42) {
                st = (st & ~(BGFX_STATE_BLEND_MASK | BGFX_STATE_BLEND_EQUATION_MASK | BGFX_STATE_WRITE_Z)) |
                     BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_ONE) |
                     BGFX_STATE_BLEND_EQUATION(BGFX_STATE_BLEND_EQUATION_REVSUB);
            }
        }
        // (b) The GS alpha test of that TEST_1, as ModelRenderer's two passes.
        // meshDisp chains the buffer into the CURRENT layer (j iosDlChainTailCurrent), the one
        // displayClothSegmentMesh pushed from modelGetDlLayerIndex.
        const auto t1 = tex1Of.find(clothTex.idx);
        const bool hasTex1 = t1 != tex1Of.end();
        const uint64_t clothTex1 =
            hasTex1 ? ntolive::tex1K(t1->second, ntolive::texObject(static_cast<uint32_t>(texObj)).nto) : 0;
        const auto sh = lodShiftOf.find(clothTex.idx);
        const float clothShift = sh != lodShiftOf.end() ? sh->second : 0.0f;
        // Online: the mane and the tail in the colour of their horse.
        if (aom_horseColourAny()) {
            const ntolive::Tex tex = ntolive::texObject(static_cast<uint32_t>(texObj));
            const bgfx::TextureHandle coloured = horsecoat::pick(clothOwner(), GsMeshBackend::ntoName(tex.nto), tex.nto,
                                                                 tex.size, ntolive::clut(tex.nto, 64));
            if (bgfx::isValid(coloured))
                clothTex = coloured;
        }
        // The strip GIFtag's PRIM (bits 47..57) carries meshCreate's fog argument as FGE (bit 5).
        const bool fge = ((*reinterpret_cast<const uint64_t*>(buf + 0x90) >> 47) & 0x20u) != 0;
        // frame_interpolation: the held tick's copy, drawn between ticks at replay (cloth_interp_backend.h).
        const int32_t interpIdx =
            gs.holdTicks ? clothInterp().note(gs.frameNo, static_cast<uint32_t>(meshObj), rows, cols, &verts[0].px,
                                              sizeof(ClothVertex) / sizeof(float), normCol.data(), 7u, placeM.data())
                         : -1;
        const uint32_t interpSerial = clothInterp().serialOfPending();
        std::array<float, 16> placeInv = placeM;
        if (interpIdx >= 0)
            bx::mtxInverse(placeInv.data(), placeM.data());
        gs.queueLayered(layer, [this, &gs, verts = std::move(verts), indices = std::move(indices), clothTex, hasTex1,
                                clothTex1, clothShift, st, gsTest, xtopM, placeM, fge, normCol = std::move(normCol),
                                numVerts, numIdx, interpIdx, interpSerial, placeInv]() {
            if (bgfx::getAvailTransientVertexBuffer(numVerts, layout) < numVerts)
                return;
            if (bgfx::getAvailTransientIndexBuffer(numIdx) < numIdx)
                return;
            bgfx::TransientVertexBuffer tvb;
            bgfx::TransientIndexBuffer tib;
            bgfx::allocTransientVertexBuffer(&tvb, numVerts, layout);
            bgfx::allocTransientIndexBuffer(&tib, numIdx);
            std::memcpy(tvb.data, verts.data(), verts.size() * sizeof(ClothVertex));
            std::memcpy(tib.data, indices.data(), indices.size() * sizeof(uint16_t));
            ClothVertex* out = reinterpret_cast<ClothVertex*>(tvb.data);
            const float* ncBase = normCol.data();
            if (interpIdx >= 0) {
                static std::vector<float> s_nc;
                s_nc = normCol;
                if (clothInterp().blend(interpSerial, interpIdx, gs.rigid.alpha, placeInv.data(), &out[0].px,
                                        sizeof(ClothVertex) / sizeof(float), s_nc.data(), 7u)) {
                    ncBase = s_nc.data();
                    for (uint32_t n = 0; n < numVerts; ++n) {
                        out[n].nx = s_nc[n * 7u];
                        out[n].ny = s_nc[n * 7u + 1];
                        out[n].nz = s_nc[n * 7u + 2];
                    }
                }
            }
            const float* L = gs.vuLightRows.data();
            const float* C = gs.vuLightRows.data() + 16;
            float R[3][3];
            for (int i = 0; i < 3; ++i)
                for (int k = 0; k < 3; ++k)
                    R[i][k] = L[k] * xtopM[i * 4 + 0] + L[4 + k] * xtopM[i * 4 + 1] + L[8 + k] * xtopM[i * 4 + 2] +
                              L[12 + k] * xtopM[i * 4 + 3];
            auto byte0 = [](float f) -> uint32_t { return static_cast<uint32_t>(static_cast<int32_t>(f)) & 0xFFu; };
            for (uint32_t n = 0; n < numVerts; ++n) {
                const float* nc = ncBase + static_cast<size_t>(n) * 7u;
                float lv[3], rgb[3];
                for (int k = 0; k < 3; ++k)
                    lv[k] = std::max(R[0][k] * nc[0] + R[1][k] * nc[1] + R[2][k] * nc[2] + L[12 + k], 0.0f);
                for (int k = 0; k < 3; ++k) {
                    const float f = C[k] * lv[0] + C[4 + k] * lv[1] + C[8 + k] * lv[2] + C[12 + k];
                    rgb[k] = std::min(nc[3 + k] * f, 255.0f);
                }
                out[n].rgba = byte0(rgb[0]) | (byte0(rgb[1]) << 8) | (byte0(rgb[2]) << 16) |
                              (byte0(std::min(nc[6], 255.0f)) << 24);
            }
            const bgfx::ViewId view = ::kernel::getGsVramBackend().modelView();
            if (view == ::kernel::GsVramBackend::kNoView)
                return;
            for (int k = 0; k < 2; ++k) {
                float atest[4];
                uint64_t writes = 0, pst = st;
                if (!ModelRenderer::gsAlphaTestPass(gsTest, k, atest, writes) ||
                    !ModelRenderer::gsTestState(gsTest, writes, pst))
                    continue;
                bgfx::setTransform(placeM.data());
                bgfx::setVertexBuffer(0, &tvb);
                bgfx::setIndexBuffer(&tib);
                // The texture's TEX1 selects the level from Q, as on the model path.
                if (hasTex1) {
                    bgfx::setTexture(
                        0, gs.s_texColor, clothTex,
                        texenh::genMipsSampler(
                            clothTex1, gsTest,
                            texenh::upscaleSampler(clothTex, clothTex1,
                                                   ::kernel::GsVramBackend::samplerFlagsLod(clothTex1, 0))));
                    float lod[4];
                    ::kernel::GsVramBackend::lodParams(clothTex1, lod);
                    texenh::shiftLod(lod, clothShift);
                    texenh::packLod(clothTex, lod);
                    texenh::upscaleLod(clothTex, lod);
                    texenh::genMipsLod(clothTex1, gsTest, lod);
                    if (gs.setDrawLod)
                        gs.setDrawLod(lod);
                } else {
                    bgfx::setTexture(0, gs.s_texColor, clothTex);
                }
                bgfx::setState(pst);
                if (gs.setDrawAtest)
                    gs.setDrawAtest(atest);
                if (gs.applyDrawFog)
                    gs.applyDrawFog(fge);
                AOM_DBG_DRAW(view, pst, tib.size / (tib.isIndex16 ? 2u : 4u));
                bgfx::submit(view, gs.texturedProgram);
            }
        });
        gs.layeredDraws.back().src = GsMeshBackend::kSrcCloth;

        if (AOM_DBG_ON(DiagCloth)) {
            static int s_n = 0;
            if (s_n < 12 || (s_n % 97) == 0) {
                const float* p0 = reinterpret_cast<const float*>(buf + 0xB0);
                const float* pN =
                    reinterpret_cast<const float*>(buf + 0xB0 + (rows - 1) * rowStride + (cols - 1) * 0x40);
                std::fprintf(stderr,
                             "[cloth-mesh] disp obj=0x%08x %dx%d flip=%d "
                             "rec0.pos=(%.3f,%.3f,%.3f) recN.pos=(%.3f,%.3f,%.3f) surf=0x%08x texObj=0x%08x\n",
                             static_cast<unsigned>(static_cast<uint32_t>(meshObj)), rows, cols, flip, (double)p0[0],
                             (double)p0[1], (double)p0[2], (double)pN[0], (double)pN[1], (double)pN[2],
                             static_cast<unsigned>(surf), static_cast<unsigned>(static_cast<uint32_t>(texObj)));
            }
            s_n++;
        }

        {
            static const bool s_mantle = AOM_DBG_ON(DiagMantle);
            const uint32_t mo = static_cast<uint32_t>(meshObj);
            if (s_mantle && (mo == 0x3806a490u || mo == 0x3806c7d0u)) {
                static int s_mf = 0;
                auto NP = [&](int r, int c) -> const float* {
                    return reinterpret_cast<const float*>(buf + 0xB0 + r * rowStride + c * 0x40);
                };
                const float* a = NP(0, 0);
                const float* b = NP(0, cols - 1);
                const float* c = NP(rows - 1, 0);
                const float* d = NP(rows - 1, cols - 1);
                const float* e = NP(rows / 2, cols / 2);
                std::fprintf(stderr,
                             "[mantle] L=%d obj=0x%08x tex=0x%08x %dx%d flip=%d "
                             "c00=(%.4f,%.4f,%.4f) c0N=(%.4f,%.4f,%.4f) cM0=(%.4f,%.4f,%.4f) "
                             "cMN=(%.4f,%.4f,%.4f) mid=(%.4f,%.4f,%.4f)\n",
                             s_mf, mo, static_cast<unsigned>(static_cast<uint32_t>(texObj)), rows, cols, flip,
                             (double)a[0], (double)a[1], (double)a[2], (double)b[0], (double)b[1], (double)b[2],
                             (double)c[0], (double)c[1], (double)c[2], (double)d[0], (double)d[1], (double)d[2],
                             (double)e[0], (double)e[1], (double)e[2]);
                s_mf++;
            }
        }
    }
};

inline ClothMeshBackend& getClothMeshBackend() {
    static ClothMeshBackend instance;
    return instance;
}

// Host body of meshDisp (0x4021E520): PS2 = work=obj+0x20 (type '#'), submit the
// CURRENT flip buffer (*(work + *(work+0x10)*4)) via j iosDlChainTailCurrent (DMA
// kick = the hardware boundary). PC = bgfx submission of the same buffer's records.
inline void meshDisp(int meshObj) {
    getClothMeshBackend().disp(meshObj);
}

}  // namespace manager

#include "mesh_flip.h"
