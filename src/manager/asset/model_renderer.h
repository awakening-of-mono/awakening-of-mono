#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <algorithm>
#include <chrono>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include <fstream>
#include <filesystem>
#include <SDL.h>
#include "nmo_loader.h"
#include "nto_loader.h"
#include "nto_live_backend.h"
#include "nto_half_backend.h"
#include "../../kernel/render/gs_vram_backend.h"      // TEX1 -> sampler / LOD
#include "../../kernel/render/gif_interp_backend.h"   // gsp1 TEST field values
#include "../../kernel/platform/coop_view_backend.h"  // AOM_LIVE_CLUT_SHARED: not with coop_split_render full
#include "../tex/texture_enhance_backend.h"
#include "skb_loader.h"
#include "skin_matrices.h"
#include "big_head_backend.h"
#include "../debug/loaded_textures.h"          // manager::registerLoadedTexture (texture inspector)
#include "../../debug/nmo_pose.h"              // AOM_NMO_POSE bake
#include "../../kernel/math/vu0_intrinsics.h"  // SSE2 (sse2neon on arm64) for the skinning lanes

namespace manager {

// One vertex as applyWorldPalette uploads it (ModelRenderer::m_layout).
struct SkinnedVertex {
    float px, py, pz, nx, ny, nz, u, v;
    uint32_t rgba;
    float lit;
};

// The bounds of the positions one vertex buffer holds (GsMeshBackend::drawInFront); ok false when unknown.
struct DrawBox {
    float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
    bool ok = false;
};

// fur_layers: a surface in the order a model's are drawn in, `strands`: only the alpha test's first pass.
struct FurDraw {
    uint32_t surface = 0;
    bool strands = false;
};
struct FurShell;

struct RenderSurface {
    bgfx::VertexBufferHandle vbh = BGFX_INVALID_HANDLE;
    bgfx::IndexBufferHandle ibh = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle texh = BGFX_INVALID_HANDLE;
    // Skinned surfaces switch to a dynamic VB on the first applyWorldPalette so
    // animation (a new palette every frame) updates in place instead of
    // destroy/create churn. When valid, dvbh supersedes vbh in render().
    bgfx::DynamicVertexBufferHandle dvbh = BGFX_INVALID_HANDLE;
    // Skin slots 1.. of one frame: every object that draws this mesh gets its own skinned
    // vertices (a model's objects share one cached renderer; one buffer drew them all in the
    // last object's pose).
    std::vector<bgfx::DynamicVertexBufferHandle> dvbhInst;
    uint32_t indexCount = 0;
    // shared: vbh / ibh / vbh2 are the model's buffers (ModelRenderer::sharedBuffersOn) and the surface draws
    // vbCount vertices from vbFirst (vb2First in vbh2) and indexCount indices from ibFirst; else they are its own.
    bool shared = false;
    uint32_t vbFirst = 0, vbCount = 0, ibFirst = 0, vb2First = 0;
    uint64_t gsAlpha = 0;      // GS ALPHA_1 reg from the surface record (0 = default)
    uint64_t gsTest = 0;       // GS TEST_1 reg (ATE/ATST/AREF) — alpha-test cutout (foliage); 0 = none
    uint64_t gsClamp = 0;      // GS CLAMP_1 reg (WMS/WMT wrap mode) — leaf/atlas cards clamp; 0 = REPEAT
    uint16_t gsPrim = 0xFFFF;  // strip GIFtag PRIM (bit 5 FGE); 0xFFFF = no tag
    bgfx::TextureHandle dress = BGFX_INVALID_HANDLE;  // this draw's cloak dress (cloak_dress_backend.h), or none
    uint32_t surfaceIndex = 0;                        // NMO surface record index: *(nmo+0x50) + surfaceIndex*0x120
    int32_t lod = 0;                                  // LOD level of the subgeometry entries merged into this surface
    std::vector<MeshVertex> srcVerts;                 // raw bind-pose verts + joints (palette skinning)
    bool flat = false;  // every vertex at one height: a water plane (haze_terrain's sea crossfade)
    float srcMin[3] = {0, 0, 0}, srcMax[3] = {0, 0, 0};  // srcVerts' bounds (a mod water body's mirrored draw)
    // A type-2 surface's context-2 pass (MeshSurface::multiTexture): the second ST set, the
    // texture of record +0x3C, ALPHA_2 / CLAMP_2, and the TEST texTransResolve builds for that
    // texture (0x40078460..0x400784EC: ATE, ATST/AREF/AFAIL from NTO2 +0x80/+0x84/+0x88, Z GEQUAL).
    bgfx::VertexBufferHandle vbh2 = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle texh2 = BGFX_INVALID_HANDLE;
    uint64_t gsAlpha2 = 0, gsClamp2 = 0, gsTest2 = 0, gsTex1_2 = 0x60;
    uint16_t gsPrim2 = 0xFFFF;  // PRIM of the context-2 pass (MeshSurface::gsPrim2)
    bool envMap = false;        // MeshSurface::envMap: the context-2 pass takes generated ST
    // An envMap surface of a skinned mesh, per skin slot: 9 floats a vertex, the world position
    // the draw takes, then the camera-space position and normal loop 0x0F90 writes back over
    // input slots 0 and 1, which the environment routine reads.
    std::vector<std::vector<float>> envSkin;
    // A type-2 surface of a skinned mesh, per skin slot: the skinned vertices of the first pass
    // with the second ST set (microcode 4/5 entry 0x90, routine 0x0EB8, rewrites only the ST of
    // the first pass's output and keeps its XYZF and lit RGBA).
    std::vector<std::vector<uint8_t>> pass2Skin;
    // frame_interpolation, per skin slot: the vertices the slot's buffer holds (only while
    // ModelRenderer::keepSkinTick; skin_interp_backend.h).
    std::vector<std::vector<SkinnedVertex>> skinTick;
    // fur_layers: per skin slot a fur shell's skinned vertices, and its partner shell (fur_layers_backend.h).
    std::vector<std::vector<SkinnedVertex>> furSkin;
    std::shared_ptr<FurShell> fur;
    bool sigil = false;  // a weak point's or trigger's mark, which glows on the skin under the fur
    bool furTexture = false;
    bool tuft = false;  // cards of longer strands (sz_fur_*_ita*) that stick out of the fur
    // The positions of vbh and vbh2, and per skin slot those applyWorldPalette last wrote (the slot's buffer,
    // pass2Skin and envSkin).
    DrawBox vbBox;
    std::vector<DrawBox> skinBox;
    uint64_t gsTex1 = 0x60;  // TEX1 texTransResolve builds for the surface's texture (NtoTexture::tex1)
    // The PS2 NTO2 headers of the two textures the surface requested this frame (bindLive), their
    // ModelRenderer::m_live entries (-1 none), and whether the strips take the VIF row on ST
    // (MeshSurface::stOffset).
    uint32_t nto = 0, nto2 = 0;
    int32_t live = -1, live2 = -1;
    bool stOffset = false;
    // A texture-pack replacement in texh / texh2 is this many levels larger than the PS2 texture.
    float lodShift = 0.0f, lodShift2 = 0.0f;
    // GS alpha above 0x80 in the texture (RGBA16F, ntohalf::levels), the second texture, or
    // the vertex colours.
    bool texHi = false, texHi2 = false, vertHi = false;
    // ModelRenderer::alphaFailEmpty: the smallest GS alpha (At, 0..128) of the levels texh was made from, valid while
    // texh is atMinTex (its own levels or their upscale; -1 unknown), and the smallest vertex alpha.
    int16_t atMin = -1;
    bgfx::TextureHandle atMinTex = BGFX_INVALID_HANDLE;
    uint8_t vaMin = 0;
    // Eye glow (eye_glow, eye_glow_backend.h): the surface draws a boss_eye texture. Its
    // bind-pose vertices fall into eyeClusters groups (one per eye); eyeCen[slot] holds, per group, the
    // world centre, radius and mean normal (7 floats) of that slot's skinned vertices.
    bool eyeGlow = false;
    int eyeClusters = 0;
    std::vector<int> eyeCluster;
    std::vector<std::vector<float>> eyeCen;
};

// Single-linkage groups of a surface's bind-pose vertices closer than 0.15 of its bounding diagonal.
inline void eyeClusterize(RenderSurface& rs) {
    const size_t n = rs.srcVerts.size();
    rs.eyeCluster.assign(n, -1);
    rs.eyeClusters = 0;
    if (n == 0)
        return;
    float mn[3] = {1e30f, 1e30f, 1e30f}, mx[3] = {-1e30f, -1e30f, -1e30f};
    for (const MeshVertex& v : rs.srcVerts) {
        const float p[3] = {v.px, v.py, v.pz};
        for (int k = 0; k < 3; ++k) {
            mn[k] = std::min(mn[k], p[k]);
            mx[k] = std::max(mx[k], p[k]);
        }
    }
    const float d2 =
        (mx[0] - mn[0]) * (mx[0] - mn[0]) + (mx[1] - mn[1]) * (mx[1] - mn[1]) + (mx[2] - mn[2]) * (mx[2] - mn[2]);
    const float t2 = d2 * 0.15f * 0.15f;
    std::vector<size_t> stack;
    for (size_t s = 0; s < n; ++s) {
        if (rs.eyeCluster[s] >= 0)
            continue;
        const int c = rs.eyeClusters++;
        rs.eyeCluster[s] = c;
        stack.assign(1, s);
        while (!stack.empty()) {
            const size_t a = stack.back();
            stack.pop_back();
            const MeshVertex& va = rs.srcVerts[a];
            for (size_t b = 0; b < n; ++b) {
                if (rs.eyeCluster[b] >= 0)
                    continue;
                const MeshVertex& vb = rs.srcVerts[b];
                const float dx = va.px - vb.px, dy = va.py - vb.py, dz = va.pz - vb.pz;
                if (dx * dx + dy * dy + dz * dz <= t2) {
                    rs.eyeCluster[b] = c;
                    stack.push_back(b);
                }
            }
        }
    }
}

// The groups' centre, radius and mean normal of positions `pos` (stride floats, xyz then normal xyz).
inline void eyeCentres(const RenderSurface& rs, const float* pos, size_t stride, std::vector<float>& out) {
    const int nc = rs.eyeClusters;
    out.assign(static_cast<size_t>(nc) * 7, 0.0f);
    std::vector<int> cnt(static_cast<size_t>(nc), 0);
    const size_t n = rs.eyeCluster.size();
    for (size_t i = 0; i < n; ++i) {
        const int c = rs.eyeCluster[i];
        const float* p = pos + i * stride;
        float* o = out.data() + c * 7;
        o[0] += p[0];
        o[1] += p[1];
        o[2] += p[2];
        o[4] += p[3];
        o[5] += p[4];
        o[6] += p[5];
        ++cnt[static_cast<size_t>(c)];
    }
    for (int c = 0; c < nc; ++c) {
        float* o = out.data() + c * 7;
        const float k = cnt[static_cast<size_t>(c)] ? 1.0f / static_cast<float>(cnt[static_cast<size_t>(c)]) : 0.0f;
        o[0] *= k;
        o[1] *= k;
        o[2] *= k;
        const float nl = std::sqrt(o[4] * o[4] + o[5] * o[5] + o[6] * o[6]);
        if (nl > 1e-6f) {
            o[4] /= nl;
            o[5] /= nl;
            o[6] /= nl;
        }
    }
    for (size_t i = 0; i < n; ++i) {
        const int c = rs.eyeCluster[i];
        const float* p = pos + i * stride;
        float* o = out.data() + c * 7;
        const float dx = p[0] - o[0], dy = p[1] - o[1], dz = p[2] - o[2];
        o[3] = std::max(o[3], std::sqrt(dx * dx + dy * dy + dz * dz));
    }
}

class ModelRenderer {
public:
    ~ModelRenderer() { destroy(); }

    // reminiscence_smooth: the next submits magnify their textures bilinear whatever TEX1 MMAG says.
    bool magLinear = false;

    // frame_interpolation (skin_interp_backend.h): applyWorldPalette keeps each slot's vertices in
    // RenderSurface::skinTick, and `skinBlend` names one surface and slot that the submits draw from
    // the blend's vertices instead of the slot's.
    static inline bool keepSkinTick = false;
    struct SkinBlend {
        size_t surface = 0;
        int slot = 0;
        bgfx::TransientVertexBuffer tvb{};
        const std::vector<uint8_t>* pass2 = nullptr;
        const std::vector<float>* env = nullptr;
        DrawBox box;  // the positions of tvb, pass2 and env
    };
    const SkinBlend* skinBlend = nullptr;
    const SkinBlend* blendOf(size_t index, int skinSlot) const {
        return skinBlend && skinSlot >= 0 && skinBlend->surface == index && skinBlend->slot == skinSlot ? skinBlend
                                                                                                        : nullptr;
    }
    const bgfx::VertexLayout& vertexLayout() const { return m_layout; }

    // Load with CPU skinning applied (baked into vertex positions)
    bool loadSkinned(const std::string& nmoPath, const std::string& texDir, const Skeleton& skel,
                     const std::vector<SkinMatrix>& skinMats) {
        auto nmoData = readFile(nmoPath);
        if (nmoData.empty())
            return false;

        NmoModel model;
        if (!loadNmo(nmoData.data(), nmoData.size(), model))
            return false;

        m_layout.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .add(bgfx::Attrib::TexCoord1, 1, bgfx::AttribType::Float)
            .end();

        for (auto& surf : model.surfaces) {
            RenderSurface rs;
            struct GpuVertex {
                float px, py, pz, nx, ny, nz, u, v;
                uint32_t rgba;
                float lit;
            };
            std::vector<GpuVertex> gpuVerts(surf.vertices.size());

            for (size_t i = 0; i < surf.vertices.size(); i++) {
                auto& sv = surf.vertices[i];
                uint8_t bi = sv.joints[0];
                // Apply dormin skinning to position
                math::Vec3 pos = (bi < skinMats.size()) ? skin::mapply(skinMats[bi], {sv.px, sv.py, sv.pz})
                                                        : math::Vec3{sv.px, sv.py, sv.pz};
                gpuVerts[i] = {pos.x,
                               pos.y,
                               pos.z,
                               sv.nx,
                               sv.ny,
                               sv.nz,
                               sv.u,
                               sv.v,
                               *reinterpret_cast<const uint32_t*>(sv.color),
                               sv.lit ? 1.0f : 0.0f};
            }

            rs.vbh = bgfx::createVertexBuffer(
                bgfx::copy(gpuVerts.data(), static_cast<uint32_t>(gpuVerts.size() * sizeof(GpuVertex))), m_layout);

            if (surf.indices.size() <= 65535) {
                std::vector<uint16_t> idx16(surf.indices.size());
                for (size_t i = 0; i < surf.indices.size(); i++)
                    idx16[i] = static_cast<uint16_t>(surf.indices[i]);
                rs.ibh = bgfx::createIndexBuffer(bgfx::copy(idx16.data(), static_cast<uint32_t>(idx16.size() * 2)));
            } else {
                rs.ibh = bgfx::createIndexBuffer(
                    bgfx::copy(surf.indices.data(), static_cast<uint32_t>(surf.indices.size() * 4)),
                    BGFX_BUFFER_INDEX32);
            }
            rs.indexCount = static_cast<uint32_t>(surf.indices.size());

            if (!texDir.empty() && !surf.textureName.empty()) {
                std::string ntoPath = texDir + "/nto_" + surf.textureName + ".nto";
                auto ntoData = readFile(ntoPath);
                if (!ntoData.empty()) {
                    NtoTexture tex;
                    if (loadNto(ntoData.data(), ntoData.size(), tex) && tex.width > 0) {
                        rs.texh =
                            bgfx::createTexture2D(static_cast<uint16_t>(tex.width), static_cast<uint16_t>(tex.height),
                                                  false, 1, bgfx::TextureFormat::RGBA8,
                                                  BGFX_SAMPLER_NONE /* bilinear: GS TEX1 MMAG/MMIN=1, SotC default */,
                                                  bgfx::copy(tex.rgba.data(), static_cast<uint32_t>(tex.rgba.size())));
                        registerLoadedTexture(surf.textureName, rs.texh, tex.width, tex.height, "model");
                    }
                }
            }
            m_surfaces.push_back(rs);
        }
        return !m_surfaces.empty();
    }

    bool load(const std::string& nmoPath, const std::string& texDir = "") {
        // Read NMO file
        auto nmoData = readFile(nmoPath);
        if (nmoData.empty())
            return false;

        NmoModel model;
        if (!loadNmo(nmoData.data(), nmoData.size(), model))
            return false;

        // bgfx vertex layout: pos(3f) + normal(3f) + uv(2f)
        m_layout.begin()
            .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .add(bgfx::Attrib::TexCoord1, 1, bgfx::AttribType::Float)
            .end();

        // Build per-surface GPU buffers
        for (auto& surf : model.surfaces) {
            RenderSurface rs;

            // Pack vertices: pos + normal + uv (skip joints/weights for now)
            struct GpuVertex {
                float px, py, pz, nx, ny, nz, u, v;
                uint32_t rgba;
                float lit;
            };
            std::vector<GpuVertex> gpuVerts(surf.vertices.size());
            for (size_t i = 0; i < surf.vertices.size(); i++) {
                auto& sv = surf.vertices[i];
                gpuVerts[i] = {sv.px,
                               sv.py,
                               sv.pz,
                               sv.nx,
                               sv.ny,
                               sv.nz,
                               sv.u,
                               sv.v,
                               *reinterpret_cast<const uint32_t*>(sv.color),
                               sv.lit ? 1.0f : 0.0f};
            }

            rs.vbh = bgfx::createVertexBuffer(
                bgfx::copy(gpuVerts.data(), static_cast<uint32_t>(gpuVerts.size() * sizeof(GpuVertex))), m_layout);

            if (surf.indices.size() <= 65535) {
                std::vector<uint16_t> idx16(surf.indices.size());
                for (size_t i = 0; i < surf.indices.size(); i++)
                    idx16[i] = static_cast<uint16_t>(surf.indices[i]);
                rs.ibh = bgfx::createIndexBuffer(bgfx::copy(idx16.data(), static_cast<uint32_t>(idx16.size() * 2)));
            } else {
                rs.ibh = bgfx::createIndexBuffer(
                    bgfx::copy(surf.indices.data(), static_cast<uint32_t>(surf.indices.size() * 4)),
                    BGFX_BUFFER_INDEX32);
            }

            rs.indexCount = static_cast<uint32_t>(surf.indices.size());

            // Load texture if available
            if (!texDir.empty() && !surf.textureName.empty()) {
                std::string ntoPath = texDir + "/nto_" + surf.textureName + ".nto";
                auto ntoData = readFile(ntoPath);
                if (!ntoData.empty()) {
                    NtoTexture tex;
                    if (loadNto(ntoData.data(), ntoData.size(), tex) && tex.width > 0) {
                        rs.texh =
                            bgfx::createTexture2D(static_cast<uint16_t>(tex.width), static_cast<uint16_t>(tex.height),
                                                  false, 1, bgfx::TextureFormat::RGBA8,
                                                  BGFX_SAMPLER_NONE /* bilinear: GS TEX1 MMAG/MMIN=1, SotC default */,
                                                  bgfx::copy(tex.rgba.data(), static_cast<uint32_t>(tex.rgba.size())));
                        registerLoadedTexture(surf.textureName, rs.texh, tex.width, tex.height, "model");
                    }
                }
            }

            m_surfaces.push_back(rs);
        }

        return !m_surfaces.empty();
    }

    struct Prepared {
        bool ok = false;
        NmoModel model;
        std::vector<NtoTexture> decoded;
        std::vector<char> texOk;
        std::vector<std::vector<uint8_t>> texChain;  // ntoTextureChain of each decoded texture
        std::vector<int16_t> texAtMin;               // chainAtMin of each texChain
        std::vector<XXH128_hash_t> texHash;          // of each texChain (sharedTexturesOn)
        std::vector<texenh::Pending> texPack;
        std::vector<uint8_t> texEdges;    // GS CLAMP of the first surface drawing each texture: bit 0 U, 1 V clamp
        std::vector<char> texWanted;      // a surface samples it
        uint32_t packGen = 0;             // texenh::generation() when prepared
        uint32_t parseUs = 0, texUs = 0;  // AOM_MESH_BUILD_NAMES: loadNmo's and the textures' wall time
    };
    // The build's first half: the model's surfaces, and the textures they sample (decoded by prepareTexture).
    static bool prepareModel(const uint8_t* nmoBytes, size_t len, Prepared& p) {
        p = Prepared{};
        p.packGen = texenh::generation();
        if (!nmoBytes || len == 0)
            return false;
        if (!loadNmo(nmoBytes, len, p.model))
            return false;
        NmoModel& model = p.model;
        // Each NTO2 a surface uses is decoded once, all of them on worker threads.
        const size_t texCount = model.inRamTextures.size();
        p.decoded.resize(texCount);
        p.texOk.assign(texCount, 0);
        p.texChain.resize(texCount);
        p.texAtMin.assign(texCount, -1);
        p.texHash.assign(texCount, XXH128_hash_t{});
        p.texPack.resize(texCount);
        p.texEdges.assign(texCount, 0);
        p.texWanted.assign(texCount, 0);
        auto edges = [](uint64_t clamp) {
            return static_cast<uint8_t>((texenh::edgeOf(clamp & 3) == texture_upscale::Edge::Clamp ? 1 : 0) |
                                        (texenh::edgeOf((clamp >> 2) & 3) == texture_upscale::Edge::Clamp ? 2 : 0));
        };
        for (const auto& surf : model.surfaces) {
            if (surf.textureIndex < texCount && !p.texWanted[surf.textureIndex]) {
                p.texWanted[surf.textureIndex] = 1;
                p.texEdges[surf.textureIndex] = edges(surf.gsClamp);
            }
            if ((surf.multiTexture || surf.envMap) && surf.textureIndex2 < texCount &&
                !p.texWanted[surf.textureIndex2]) {
                p.texWanted[surf.textureIndex2] = 1;
                p.texEdges[surf.textureIndex2] = edges(surf.gsClamp2);
            }
        }
        return true;
    }
    // Texture t of a prepareModel build: any thread, each t once.
    static void prepareTexture(Prepared& p, size_t t) {
        const auto& irt = p.model.inRamTextures[t];
        if (!p.texWanted[t] || !irt.ntoAddr || !irt.ntoSize)
            return;
        p.texOk[t] =
            loadNto(reinterpret_cast<const uint8_t*>(irt.ntoAddr), irt.ntoSize, p.decoded[t]) && p.decoded[t].width > 0;
        if (p.texOk[t]) {
            p.texChain[t] = ntoTextureChain(p.decoded[t]);
            p.texAtMin[t] = p.decoded[t].alphaHi.empty() ? chainAtMin(p.texChain[t]) : int16_t{-1};
            if (sharedTexturesOn())
                p.texHash[t] = XXH3_128bits(p.texChain[t].data(), p.texChain[t].size());
            const texenh::UpSrc up{p.texChain[t].data(),
                                   p.texChain[t].size(),
                                   p.decoded[t].width,
                                   p.decoded[t].height,
                                   p.texEdges[t] & 1 ? texture_upscale::Edge::Clamp : texture_upscale::Edge::Repeat,
                                   p.texEdges[t] & 2 ? texture_upscale::Edge::Clamp : texture_upscale::Edge::Repeat,
                                   true,
                                   false};
            p.texPack[t] = texenh::prepare(reinterpret_cast<const uint8_t*>(irt.ntoAddr), irt.ntoSize,
                                           p.decoded[t].clut.data(), p.decoded[t].clut.size(), p.decoded[t].rgba.data(),
                                           BGFX_SAMPLER_NONE, "model", p.decoded[t].alphaHi.empty() ? &up : nullptr);
        }
    }
    static bool prepareFromMemory(const uint8_t* nmoBytes, size_t len, Prepared& p) {
        const auto t0 = std::chrono::steady_clock::now();
        if (!prepareModel(nmoBytes, len, p))
            return false;
        const auto t1 = std::chrono::steady_clock::now();
        runTextureJobs(p.decoded.size(), [&p](size_t t) { prepareTexture(p, t); });
        const auto t2 = std::chrono::steady_clock::now();
        p.parseUs = microsBetween(t0, t1);
        p.texUs = microsBetween(t1, t2);
        p.ok = true;
        return true;
    }
    static uint32_t microsBetween(std::chrono::steady_clock::time_point a, std::chrono::steady_clock::time_point b) {
        return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::microseconds>(b - a).count());
    }

    bool loadFromMemory(const uint8_t* nmoBytes, size_t len) {
        Prepared p;
        if (!prepareFromMemory(nmoBytes, len, p))
            return false;
        return finishFromMemory(p);
    }

    // The main-thread half: the surfaces' vertex arrays and the bgfx buffers and textures.
    bool finishFromMemory(Prepared& p) {
        int all = INT_MAX;
        finishStep(p, all, false);
        return !m_surfaces.empty();
    }

    struct FinishState;
    // finishStep's costs in its budget's units: a texture, a palettized texture's levels (each one an update), a
    // buffer, and each 64 KB of texels, vertices and indices handed to bgfx.
    static constexpr int kFinishTexUnits = 2, kFinishLevelUnits = 8, kFinishBufferUnits = 1, kFinishUnitShift = 16;
    // finishFromMemory a part at a time (GsMeshBackend::finishAhead): the textures in the order the surfaces first
    // ask for them, then the surfaces, until `budget` is spent; true once the build is whole (or cannot be made).
    // Called again on a whole build it starts another. `quiet`: the [nmo-atest] / [nmo-blend] lines are only kept,
    // for replayFinishLog.
    bool finishStep(Prepared& p, int& budget, bool quiet) {
        if (!p.ok)
            return true;
        NmoModel& model = p.model;
        if (!m_fin) {
            m_fin = std::make_unique<FinishState>();
            FinishState& f = *m_fin;
            const size_t n = p.decoded.size();
            f.texHandle.assign(n, BGFX_INVALID_HANDLE);
            f.liveOf.assign(n, -1);
            f.texShift.assign(n, 0.0f);
            f.texOwnLevels.assign(n, 0);
            std::vector<char> seen(n, 0);
            auto want = [&](uint32_t t) {
                const auto& irt = model.inRamTextures[t];
                if (irt.ntoAddr && irt.ntoSize && p.texOk[t] && !seen[t]) {
                    seen[t] = 1;
                    f.order.push_back(t);
                }
            };
            for (const auto& surf : model.surfaces) {
                if (!(surf.gsPrim != 0xFFFF && (surf.gsPrim & ::kernel::gsp1::PRIM_TME) == 0) &&
                    surf.textureIndex < model.inRamTextures.size())
                    want(surf.textureIndex);
                if ((surf.multiTexture || surf.envMap) && surf.textureIndex2 < model.inRamTextures.size())
                    want(surf.textureIndex2);
            }
            m_layout.begin()
                .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
                .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
                .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
                .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
                .add(bgfx::Attrib::TexCoord1, 1, bgfx::AttribType::Float)
                .end();
            ::aom::dbg::nmoPoseLoad(f.poseMats);
            f.shared = sharedBuffersOn();
        }
        FinishState& f = *m_fin;
        while (budget > 0 && f.nextTex < f.order.size()) {
            const uint32_t t = f.order[f.nextTex++];
            const size_t before = f.sentBytes;
            finishTexture(p, t);
            budget -= kFinishTexUnits + (ntolive::clutBytes(p.decoded[t].psm) ? kFinishLevelUnits : 0) +
                      static_cast<int>((f.sentBytes - before) >> kFinishUnitShift);
        }
        while (budget > 0 && f.nextSurface < model.surfaces.size()) {
            finishSurface(p, model.surfaces[f.nextSurface++], quiet);
            const RenderSurface& s = m_surfaces.back();
            const bool two = bgfx::isValid(s.vbh2) || (s.shared && s.vb2First != UINT32_MAX);
            const size_t bytes = s.srcVerts.size() * sizeof(SkinnedVertex) * (two ? 2u : 1u) + s.indexCount * 2u;
            budget -= (s.shared ? 0 : kFinishBufferUnits * (two ? 3 : 2)) + static_cast<int>(bytes >> kFinishUnitShift);
        }
        if (f.nextTex < f.order.size() || f.nextSurface < model.surfaces.size())
            return false;
        if (f.shared)
            makeSharedBuffers(f);
        m_fin.reset();
        return true;
    }

    // AOM_MESH_SHARED_BUFFERS (=0 off): a model built by finishFromMemory keeps every surface's vertices in one
    // vertex buffer, their second-pass vertices in a second and their indices in one index buffer (32-bit when any
    // surface's would be), each surface drawing its range: the render thread creates three buffers for the model
    // instead of two or three for each surface. The vertices, indices and draws are the same.
    static bool sharedBuffersOn() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_MESH_SHARED_BUFFERS");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    bgfx::VertexBufferHandle m_sharedVb = BGFX_INVALID_HANDLE, m_sharedVb2 = BGFX_INVALID_HANDLE;
    bgfx::IndexBufferHandle m_sharedIb = BGFX_INVALID_HANDLE;
    void makeSharedBuffers(FinishState& f) {
        if (!f.verts.empty())
            m_sharedVb =
                bgfx::createVertexBuffer(bgfx::copy(f.verts.data(), static_cast<uint32_t>(f.verts.size())), m_layout);
        if (!f.verts2.empty())
            m_sharedVb2 =
                bgfx::createVertexBuffer(bgfx::copy(f.verts2.data(), static_cast<uint32_t>(f.verts2.size())), m_layout);
        if (!f.idx.empty()) {
            if (f.idx32) {
                m_sharedIb = bgfx::createIndexBuffer(bgfx::copy(f.idx.data(), static_cast<uint32_t>(f.idx.size() * 4)),
                                                     BGFX_BUFFER_INDEX32);
            } else {
                std::vector<uint16_t> idx16(f.idx.size());
                for (size_t i = 0; i < f.idx.size(); ++i)
                    idx16[i] = static_cast<uint16_t>(f.idx[i]);
                m_sharedIb = bgfx::createIndexBuffer(bgfx::copy(idx16.data(), static_cast<uint32_t>(idx16.size() * 2)));
            }
        }
        for (RenderSurface& rs : m_surfaces) {
            if (!rs.shared)
                continue;
            rs.vbh = m_sharedVb;
            rs.ibh = m_sharedIb;
            if (rs.vb2First != UINT32_MAX)
                rs.vbh2 = m_sharedVb2;
        }
    }
    // The surface's static vertices and its indices, for a draw.
    static void setSurfaceVertices(const RenderSurface& rs) {
        bgfx::setVertexBuffer(0, rs.vbh, rs.vbFirst, rs.shared ? rs.vbCount : UINT32_MAX);
    }
    static void setSurfaceVertices2(const RenderSurface& rs) {
        bgfx::setVertexBuffer(0, rs.vbh2, rs.shared ? rs.vb2First : 0u, rs.shared ? rs.vbCount : UINT32_MAX);
    }
    static void setSurfaceIndices(const RenderSurface& rs) {
        bgfx::setIndexBuffer(rs.ibh, rs.ibFirst, rs.shared ? rs.indexCount : UINT32_MAX);
    }
    bool finishing() const { return m_fin != nullptr; }

    // A build finishStep has begun: one bgfx texture per NTO2 of the model, shared by every surface that samples it.
    struct FinishState {
        std::vector<bgfx::TextureHandle> texHandle;
        std::vector<int32_t> liveOf;
        std::vector<float> texShift;
        std::vector<char> texOwnLevels;  // texAtMin[t] holds for texHandle[t]: its own levels or their upscale
        std::vector<uint32_t> order;     // the textures in the order the surfaces first ask for them
        size_t nextTex = 0, nextSurface = 0;
        size_t sentBytes = 0;         // texture bytes handed to bgfx (finishStep's budget)
        std::vector<float> poseMats;  // 12 floats per bone; AOM_NMO_POSE (src/debug/nmo_pose.h)
        // sharedBuffersOn: the surfaces' vertices, second-pass vertices and indices, made into the model's buffers
        // once the last surface is in.
        bool shared = false, idx32 = false;
        std::vector<uint8_t> verts, verts2;
        std::vector<uint32_t> idx;
    };
    std::unique_ptr<FinishState> m_fin;

    // A palettized texture keeps its own levels under a replacement: another CLUT may have none. With
    // AOM_LIVE_TEX_DEFER they are not sent: the replacement is drawn until a CLUT change writes h (refreshLive).
    bgfx::TextureHandle finishTexture(Prepared& p, uint32_t t) {
        FinishState& f = *m_fin;
        const std::vector<NtoTexture>& decoded = p.decoded;
        if (!bgfx::isValid(f.texHandle[t])) {
            const texenh::Choice c = texenh::choose(p.texPack[t], BGFX_SAMPLER_NONE);
            const bool palettized = ntolive::clutBytes(decoded[t].psm) != 0;
            const size_t bytes = p.texChain[t].size() * (c.valid() ? 5u : 1u);
            m_texBytes += bytes;
            f.sentBytes += bytes;
            if (c.valid() && !palettized) {
                f.texHandle[t] = c.h;
                f.texShift[t] = c.lodShift;
                f.texOwnLevels[t] = texenh::isUpscale(c.h) ? 1 : 0;
                return f.texHandle[t];
            }
            const bool deferred = palettized && c.valid() && liveTexDeferOn();
            if (deferred) {
                f.texHandle[t] = createUnwrittenTexture(decoded[t], p.texChain[t].size());
                // Freed on a worker: a free here stalled the main thread up to 11 ms (PC, the walk to the bridge).
                backgroundAssetJobs().post([c = std::move(p.texChain[t])] {});
            } else if (sharedTexturesOn()) {
                if (!shareTexture(p, t, f.texHandle[t]))
                    f.sentBytes -= bytes;
            } else {
                f.texHandle[t] = createNtoTexture(decoded[t], std::move(p.texChain[t]));
            }
            f.texOwnLevels[t] = 1;
            if (bgfx::isValid(f.texHandle[t]) && palettized) {
                f.liveOf[t] = static_cast<int32_t>(m_live.size());
                m_live.push_back(LiveTex{f.texHandle[t], 0, 0, decoded[t].clut, decoded[t].width, decoded[t].height,
                                         c.valid() ? c.h : f.texHandle[t], c.lodShift, !decoded[t].alphaHi.empty(),
                                         p.texEdges[t]});
                LiveTex& L = m_live.back();
                L.unwritten = deferred;
                L.atMin = p.texAtMin[t];
                L.shownAtMin = !c.valid() || texenh::isUpscale(c.h) ? L.atMin : int16_t{-1};
            } else if (c.valid()) {
                texenh::release(c.h);
            }
        }
        return f.texHandle[t];
    }

    void finishSurface(Prepared& p, const MeshSurface& surf, bool quiet) {
        NmoModel& model = p.model;
        const std::vector<NtoTexture>& decoded = p.decoded;
        const std::vector<char>& texOk = p.texOk;
        FinishState& f = *m_fin;
        const std::vector<float>& poseMats = f.poseMats;
        std::vector<int32_t>& liveOf = f.liveOf;
        std::vector<float>& texShift = f.texShift;
        std::vector<char>& texOwnLevels = f.texOwnLevels;
        auto textureOf = [&](uint32_t t) { return finishTexture(p, t); };
        {
            RenderSurface rs;
            struct GpuVertex {
                float px, py, pz, nx, ny, nz, u, v;
                uint32_t rgba;
                float lit;
            };
            std::vector<GpuVertex> gpuVerts(surf.vertices.size());
            for (size_t i = 0; i < surf.vertices.size(); i++) {
                auto& sv = surf.vertices[i];
                gpuVerts[i] = {sv.px,
                               sv.py,
                               sv.pz,
                               sv.nx,
                               sv.ny,
                               sv.nz,
                               sv.u,
                               sv.v,
                               *reinterpret_cast<const uint32_t*>(sv.color),
                               sv.lit ? 1.0f : 0.0f};
                if (!poseMats.empty() && sv.joints[0] * 12u + 12u <= poseMats.size()) {
                    const float* m = &poseMats[sv.joints[0] * 12u];
                    GpuVertex& gv = gpuVerts[i];
                    gv.px = m[0] * sv.px + m[1] * sv.py + m[2] * sv.pz + m[3];
                    gv.py = m[4] * sv.px + m[5] * sv.py + m[6] * sv.pz + m[7];
                    gv.pz = m[8] * sv.px + m[9] * sv.py + m[10] * sv.pz + m[11];
                    gv.nx = m[0] * sv.nx + m[1] * sv.ny + m[2] * sv.nz;
                    gv.ny = m[4] * sv.nx + m[5] * sv.ny + m[6] * sv.nz;
                    gv.nz = m[8] * sv.nx + m[9] * sv.ny + m[10] * sv.nz;
                }
                const float p[3] = {gpuVerts[i].px, gpuVerts[i].py, gpuVerts[i].pz};
                for (int k = 0; k < 3; k++) {
                    if (!m_hasBounds || p[k] < m_min[k])
                        m_min[k] = p[k];
                    if (!m_hasBounds || p[k] > m_max[k])
                        m_max[k] = p[k];
                    if (!rs.vbBox.ok || p[k] < rs.vbBox.lo[k])
                        rs.vbBox.lo[k] = p[k];
                    if (!rs.vbBox.ok || p[k] > rs.vbBox.hi[k])
                        rs.vbBox.hi[k] = p[k];
                }
                m_hasBounds = true;
                rs.vbBox.ok = true;
            }
            // Retain raw bind-pose verts + joints for later palette skinning
            // (applyWorldPalette — the VU1-equivalent transform at the GS seam).
            rs.srcVerts = surf.vertices;
            if (!surf.vertices.empty()) {
                float lo = surf.vertices[0].py, hi = lo;
                const MeshVertex& v0 = surf.vertices[0];
                rs.srcMin[0] = rs.srcMax[0] = v0.px;
                rs.srcMin[1] = rs.srcMax[1] = v0.py;
                rs.srcMin[2] = rs.srcMax[2] = v0.pz;
                for (const MeshVertex& v : surf.vertices) {
                    lo = std::min(lo, v.py);
                    hi = std::max(hi, v.py);
                    const float p[3] = {v.px, v.py, v.pz};
                    for (int k = 0; k < 3; ++k) {
                        rs.srcMin[k] = std::min(rs.srcMin[k], p[k]);
                        rs.srcMax[k] = std::max(rs.srcMax[k], p[k]);
                    }
                }
                rs.flat = hi - lo <= 1e-3f;
            }
            rs.gsAlpha = surf.gsAlpha;
            rs.gsTest = surf.gsTest;
            rs.gsClamp = surf.gsClamp;
            rs.gsPrim = surf.gsPrim;
            rs.gsPrim2 = surf.gsPrim2;
            rs.envMap = surf.envMap;
            rs.surfaceIndex = surf.surfaceIndex;
            rs.lod = surf.lod;
            rs.sigil = surf.textureName.rfind("weak_point_icon", 0) == 0 || surf.textureName.rfind("trigger_", 0) == 0;
            rs.furTexture = surf.textureName.find("fur") != std::string::npos;
            rs.tuft = rs.furTexture && surf.textureName.find("ita") != std::string::npos;
            rs.stOffset = surf.stOffset;
            rs.vaMin = 0xFF;
            for (const auto& sv : surf.vertices) {
                rs.vertHi = rs.vertHi || sv.color[3] > 0x80;
                rs.vaMin = std::min(rs.vaMin, sv.color[3]);
            }
            // [alpha-dump diag] AOM_NMO_ALPHADUMP: uncapped, per-surface blend/alpha-test config
            // tagged by texture name, so a specific model (e.g. OP1_CUT7_TREE_LEAF) can be
            // identified in a headless soak. Prints eq byte, ATE/ATST/AREF, and texture index.
            if (AOM_DBG_ON(NmoAlphadump)) {
                // UV range (min/max u,v) — UVs outside [0,1] tile/stretch under REPEAT (the leafB
                // "overflow"); also vertex/index counts for a geometry sanity check.
                float umn = 1e9f, umx = -1e9f, vmn = 1e9f, vmx = -1e9f;
                for (const auto& sv : surf.vertices) {
                    if (sv.u < umn)
                        umn = sv.u;
                    if (sv.u > umx)
                        umx = sv.u;
                    if (sv.v < vmn)
                        vmn = sv.v;
                    if (sv.v > vmx)
                        vmx = sv.v;
                }
                SDL_Log("[uv-range] mesh=0x%08x surf %2zu tex[%u]=%-20s verts=%zu idx=%zu  u=[%.3f,%.3f] v=[%.3f,%.3f]",
                        static_cast<unsigned>(dbgTag), m_surfaces.size(), surf.textureIndex,
                        surf.textureName.empty() ? "?" : surf.textureName.c_str(), surf.vertices.size(),
                        surf.indices.size(), umn, umx, vmn, vmx);
                // AOM_NMO_VERTDUMP: per-vertex pos + UV (raw int16 = uv*4096) for small meshes, to
                // check whether the UV/geometry parse is sane or a V-flip/offset/misalign artifact.
                if (AOM_DBG_ON(NmoVertdump) && surf.vertices.size() <= 64) {
                    for (size_t vi = 0; vi < surf.vertices.size(); ++vi) {
                        const auto& sv = surf.vertices[vi];
                        SDL_Log("[vert] mesh=0x%08x s%zu v%02zu pos=(%.2f,%.2f,%.2f) uv=(%.4f,%.4f) rawUV=(%d,%d)",
                                static_cast<unsigned>(dbgTag), m_surfaces.size(), vi, sv.px, sv.py, sv.pz, sv.u, sv.v,
                                static_cast<int>(sv.u * 4096.0f + (sv.u < 0 ? -0.5f : 0.5f)),
                                static_cast<int>(sv.v * 4096.0f + (sv.v < 0 ? -0.5f : 0.5f)));
                    }
                }
                const uint64_t t = rs.gsTest;
                const uint64_t c = surf.gsClamp;
                SDL_Log(
                    "[alpha-dump] surf %2zu tex[%u]=%-20s eq=0x%02x  ATE=%u ATST=%u AREF=%u AFAIL=%u  "
                    "CLAMP=0x%011llx WMS=%u WMT=%u MINU=%u MAXU=%u MINV=%u MAXV=%u",
                    m_surfaces.size(), surf.textureIndex, surf.textureName.empty() ? "?" : surf.textureName.c_str(),
                    static_cast<unsigned>(rs.gsAlpha & 0xFF), static_cast<unsigned>(t & 1u),
                    static_cast<unsigned>((t >> ::kernel::gsp1::TEST_ATST_SHIFT) & ::kernel::gsp1::TEST_ATST_MASK),
                    static_cast<unsigned>((t >> ::kernel::gsp1::TEST_AREF_SHIFT) & ::kernel::gsp1::TEST_AREF_MASK),
                    static_cast<unsigned>((t >> ::kernel::gsp1::TEST_AFAIL_SHIFT) & ::kernel::gsp1::TEST_AFAIL_MASK),
                    static_cast<unsigned long long>(c & 0x7ffffffffffull), static_cast<unsigned>(c & 3u),
                    static_cast<unsigned>((c >> 2) & 3u), static_cast<unsigned>((c >> 4) & 0x3ffu),
                    static_cast<unsigned>((c >> 14) & 0x3ffu), static_cast<unsigned>((c >> 24) & 0x3ffu),
                    static_cast<unsigned>((c >> 34) & 0x3ffu));
            }
            if (rs.gsTest != 0 && (rs.gsTest & 1u)) {
                m_finishLog.push_back({false, static_cast<uint32_t>(m_surfaces.size()), rs.gsTest});
                if (!quiet)
                    emitFinishLog(m_finishLog.back());
            }
            if (rs.gsAlpha != 0 && (rs.gsAlpha & 0xFF) != 0x44) {
                m_finishLog.push_back({true, static_cast<uint32_t>(m_surfaces.size()), rs.gsAlpha});
                if (!quiet)
                    emitFinishLog(m_finishLog.back());
            }
            if (f.shared) {
                rs.shared = true;
                rs.vbFirst = static_cast<uint32_t>(f.verts.size() / sizeof(GpuVertex));
                rs.vbCount = static_cast<uint32_t>(gpuVerts.size());
                rs.ibFirst = static_cast<uint32_t>(f.idx.size());
                rs.vb2First = UINT32_MAX;
                const uint8_t* vb = reinterpret_cast<const uint8_t*>(gpuVerts.data());
                f.verts.insert(f.verts.end(), vb, vb + gpuVerts.size() * sizeof(GpuVertex));
                f.idx.insert(f.idx.end(), surf.indices.begin(), surf.indices.end());
                f.idx32 = f.idx32 || surf.indices.size() > 65535;
            } else {
                rs.vbh = bgfx::createVertexBuffer(
                    bgfx::copy(gpuVerts.data(), static_cast<uint32_t>(gpuVerts.size() * sizeof(GpuVertex))), m_layout);
                if (surf.indices.size() <= 65535) {
                    std::vector<uint16_t> idx16(surf.indices.size());
                    for (size_t i = 0; i < surf.indices.size(); i++)
                        idx16[i] = static_cast<uint16_t>(surf.indices[i]);
                    rs.ibh = bgfx::createIndexBuffer(bgfx::copy(idx16.data(), static_cast<uint32_t>(idx16.size() * 2)));
                } else {
                    rs.ibh = bgfx::createIndexBuffer(
                        bgfx::copy(surf.indices.data(), static_cast<uint32_t>(surf.indices.size() * 4)),
                        BGFX_BUFFER_INDEX32);
                }
            }
            rs.indexCount = static_cast<uint32_t>(surf.indices.size());
            rs.texh = makeWhite1x1();  // default; replaced below by the in-RAM NTO2 if available
            rs.atMin = 128;            // both 1x1 textures hold alpha 0xFF
            bool textured = false;
            uint32_t tw = 0, th = 0;
            uint8_t tpsm = 0;
            // A surface of bind kind 0 (record +0x1C) binds no texture (modelSetSurface 0x4006D240)
            // and its strips' PRIM has TME clear: the GS writes the vertex colour and alpha alone.
            // The TEST left by an earlier bind is not known here; the draw-env 0x5100D stands.
            if (surf.gsPrim != 0xFFFF && (surf.gsPrim & ::kernel::gsp1::PRIM_TME) == 0)
                rs.texh = makeUntextured1x1();
            else if (surf.textureIndex < model.inRamTextures.size()) {
                const auto& irt = model.inRamTextures[surf.textureIndex];
                if (irt.ntoAddr && irt.ntoSize) {
                    const NtoTexture& tex = decoded[surf.textureIndex];
                    if (texOk[surf.textureIndex]) {
                        rs.texh = textureOf(surf.textureIndex);
                        rs.atMin = texOwnLevels[surf.textureIndex] ? p.texAtMin[surf.textureIndex] : int16_t{-1};
                        rs.live = liveOf[surf.textureIndex];
                        rs.lodShift = texShift[surf.textureIndex];
                        rs.texHi = !tex.alphaHi.empty();
                        rs.gsTex1 = tex.tex1();
                        if (!(rs.gsTest & 1u))
                            rs.gsTest = tex.test();
                        if (rs.live < 0 || !m_live[static_cast<size_t>(rs.live)].unwritten)
                            registerLoadedTexture("ram_tex#" + std::to_string(surf.textureIndex), rs.texh, tex.width,
                                                  tex.height, "model-ram");
                        textured = true;
                        tw = tex.width;
                        th = tex.height;
                        tpsm = tex.psm;
                        // [alpha-dump diag] alpha histogram: is this a cutout texture (many a==0
                        // background texels) or fully opaque (all a==255)?  Tagged by texture name.
                        if (AOM_DBG_ON(NmoAlphadump)) {
                            int a0 = 0, a255 = 0, amid = 0;
                            for (uint32_t p = 0; p < tw * th; ++p) {
                                uint8_t a = tex.rgba[p * 4 + 3];
                                if (a == 0)
                                    a0++;
                                else if (a == 255)
                                    a255++;
                                else
                                    amid++;
                            }
                            SDL_Log("[alpha-tex] tex[%u]=%-20s %ux%u psm=0x%02x alpha: zero=%d full=%d mid=%d",
                                    surf.textureIndex, surf.textureName.empty() ? "?" : surf.textureName.c_str(), tw,
                                    th, tpsm, a0, a255, amid);
                        }
                    }
                }
            }
            if (AOM_DBG_ON(NmoTexdiag)) {
                // Per-surface AABB (local space) — locates displaced/buried geometry.
                float smn[3] = {0, 0, 0}, smx[3] = {0, 0, 0};
                for (size_t i = 0; i < surf.vertices.size(); i++) {
                    const auto& sv = surf.vertices[i];
                    const float p[3] = {sv.px, sv.py, sv.pz};
                    for (int k = 0; k < 3; k++) {
                        if (i == 0 || p[k] < smn[k])
                            smn[k] = p[k];
                        if (i == 0 || p[k] > smx[k])
                            smx[k] = p[k];
                    }
                }
                SDL_Log("[nmo-texdiag] mesh=0x%08x surface %zu: texIdx=%u/%zu '%s' verts=%zu -> %s%ux%u psm=0x%02x "
                        "aabb=(%.2f,%.2f,%.2f)..(%.2f,%.2f,%.2f)",
                        static_cast<unsigned>(dbgTag), m_surfaces.size(), surf.textureIndex, model.inRamTextures.size(),
                        surf.textureName.c_str(), surf.vertices.size(), textured ? "TEXTURED " : "WHITE-FALLBACK ", tw,
                        th, tpsm, smn[0], smn[1], smn[2], smx[0], smx[1], smx[2]);
            }
            if ((surf.multiTexture || surf.envMap) && surf.textureIndex2 < model.inRamTextures.size()) {
                const auto& irt = model.inRamTextures[surf.textureIndex2];
                const NtoTexture& tex = decoded[surf.textureIndex2];
                if (irt.ntoAddr && irt.ntoSize && texOk[surf.textureIndex2]) {
                    rs.texh2 = textureOf(surf.textureIndex2);
                    rs.live2 = liveOf[surf.textureIndex2];
                    rs.lodShift2 = texShift[surf.textureIndex2];
                    rs.texHi2 = !tex.alphaHi.empty();
                    if (surf.multiTexture) {
                        std::vector<GpuVertex> v2 = gpuVerts;
                        for (size_t i = 0; i < v2.size(); i++) {
                            v2[i].u = surf.vertices[i].u2;
                            v2[i].v = surf.vertices[i].v2;
                        }
                        if (f.shared) {
                            rs.vb2First = static_cast<uint32_t>(f.verts2.size() / sizeof(GpuVertex));
                            const uint8_t* vb = reinterpret_cast<const uint8_t*>(v2.data());
                            f.verts2.insert(f.verts2.end(), vb, vb + v2.size() * sizeof(GpuVertex));
                        } else {
                            rs.vbh2 = bgfx::createVertexBuffer(
                                bgfx::copy(v2.data(), static_cast<uint32_t>(v2.size() * sizeof(GpuVertex))), m_layout);
                        }
                    }
                    const uint8_t* nto = reinterpret_cast<const uint8_t*>(irt.ntoAddr);
                    uint32_t atst, aref, afail;
                    rs.gsTex1_2 = tex.tex1();
                    std::memcpy(&atst, nto + 0x80, 4);
                    std::memcpy(&aref, nto + 0x84, 4);
                    std::memcpy(&afail, nto + 0x88, 4);
                    rs.gsTest2 = 0x40000ull | 0x10000ull | 1ull | (static_cast<uint64_t>(atst) << 1) |
                                 (static_cast<uint64_t>(aref) << 4) | (static_cast<uint64_t>(afail) << 12);
                    rs.gsAlpha2 = surf.gsAlpha2;
                    rs.gsClamp2 = surf.gsClamp2;
                    if (AOM_DBG_ON(NmoAlphadump))
                        SDL_Log("[nmo-pass2] surf %zu tex2[%u] %ux%u ALPHA_2=0x%llx CLAMP_2=0x%llx TEST_2=0x%llx",
                                m_surfaces.size(), surf.textureIndex2, tex.width, tex.height,
                                static_cast<unsigned long long>(rs.gsAlpha2),
                                static_cast<unsigned long long>(rs.gsClamp2),
                                static_cast<unsigned long long>(rs.gsTest2));
                }
            }
            m_diagVertexCount += static_cast<uint32_t>(surf.vertices.size());
            if (rs.atMin >= 0)
                rs.atMinTex = rs.texh;
            m_surfaces.push_back(rs);
        }
    }

    void render(bgfx::ProgramHandle program, const float* transform,
                bgfx::UniformHandle texSampler = BGFX_INVALID_HANDLE,
                uint64_t state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z |
                                 BGFX_STATE_DEPTH_TEST_LESS | BGFX_STATE_CULL_CW,
                bgfx::ViewId viewId = 0) {
        m_lastSubmitCount = 0;
        for (size_t i = 0; i < m_surfaces.size(); ++i)
            submitSurface(i, program, transform, texSampler, state, viewId);
    }

    // Pass k of surface i's GS alpha test (0: the texels that pass, every write; 1: those that
    // fail, AFAIL's writes): the u_gsAtest vector and the writes kept. False when it draws nothing.
    // The TEST is the surface's A+D TEST_1, else its texture's, else the draw-env 0x5100D.
    bool alphaTestPass(size_t i, int k, float u[4], uint64_t& writes) const {
        return gsAlphaTestPass(m_surfaces[i].gsTest, k, u, writes);
    }
    // Whether submitSurface(i, ..., state, k, writes) for the alpha-test passes alphaTestPass gives can write Z: not
    // through a pass gsTestState leaves without WRITE_Z. ALPHA has no say: the GS writes Z whatever the blend.
    bool surfaceWritesZ(size_t i, uint64_t state) const {
        if ((state & BGFX_STATE_WRITE_Z) == 0)
            return false;
        if (i >= m_surfaces.size())
            return true;
        const RenderSurface& rs = m_surfaces[i];
        for (int k = 0; k < 2; ++k) {
            float u[4];
            uint64_t writes = 0, st = state;
            if (gsAlphaTestPass(rs.gsTest, k, u, writes) && gsTestState(rs.gsTest, writes, st) &&
                (st & BGFX_STATE_WRITE_Z) != 0)
                return true;
        }
        return false;
    }

    // The smallest At (0..128) fs_modeltex reads from an RGBA8 level chain: stored alpha s is min(2 At, 255), read
    // back as 128 at 255, else floor(s / 2). A filtered read lies between the texels it blends, so no read is lower.
    static int16_t chainAtMin(const std::vector<uint8_t>& chain) {
        if (chain.size() < 4)
            return -1;
        uint8_t s = 0xFF;
        for (size_t k = 3; k < chain.size(); k += 4)
            s = std::min(s, chain[k]);
        return static_cast<int16_t>(s == 0xFF ? 128 : s >> 1);
    }
    // AOM_ATEST_SKIP=0: every alpha-test pass 1 is drawn, also when it can keep no fragment.
    static bool atestSkipOn() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_ATEST_SKIP");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    // True when no fragment of surface i drawn from its own vertex buffer can fail `atest` (alphaTestPass with its
    // ATST GEQUAL or GREATER and the AREF the draw sets): the smallest At of its texture times its smallest vertex
    // alpha, over 128, passes, so pass 1 (the failing fragments) would discard every fragment. `vaScale`:
    // vs_modellit's u_vuLight[8].y (each vertex alpha floor(a * scale)), or 1 for vs_modeltex.
    bool alphaFailEmpty(size_t i, int skinSlot, const float atest[4], float vaScale) const {
        if (!atestSkipOn() || i >= m_surfaces.size() || !(vaScale >= 0.0f))
            return false;
        const RenderSurface& rs = m_surfaces[i];
        if (bgfx::isValid(skinVertexBuffer(rs, skinSlot)) || blendOf(i, skinSlot) != nullptr || bgfx::isValid(rs.dress))
            return false;
        int at = -1;
        if (rs.live >= 0)
            at = static_cast<size_t>(rs.live) < m_live.size() ? m_live[static_cast<size_t>(rs.live)].shownAtMin : -1;
        else if (bgfx::isValid(rs.texh) && rs.texh.idx == rs.atMinTex.idx)
            at = rs.atMin;
        if (at < 0)
            return false;
        // floor(a * scale) taken one lower: the GPU's product need not round as the CPU's does.
        const int va = vaScale == 1.0f ? rs.vaMin : std::max(0, static_cast<int>(std::floor(rs.vaMin * vaScale)) - 1);
        const int a = std::min(at * va / 128, 255);
        const float aref = atest[2];
        if (atest[1] == static_cast<float>(::kernel::gsp1::ATST_GEQUAL))
            return static_cast<float>(a) >= aref;
        if (atest[1] == static_cast<float>(::kernel::gsp1::ATST_GREATER))
            return static_cast<float>(a) > aref;
        return false;
    }
    static bool gsAlphaTestPass(uint64_t test, int k, float u[4], uint64_t& writes) {
        const uint64_t t = (test & 1u) ? test : 0x5100Dull;
        const uint32_t atst =
            static_cast<uint32_t>((t >> ::kernel::gsp1::TEST_ATST_SHIFT) & ::kernel::gsp1::TEST_ATST_MASK);
        u[0] = 1.0f;
        u[1] = static_cast<float>(atst);
        u[2] = static_cast<float>((t >> ::kernel::gsp1::TEST_AREF_SHIFT) & ::kernel::gsp1::TEST_AREF_MASK);
        u[3] = static_cast<float>(k);
        if (k == 0) {
            writes = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z;
            return atst != ::kernel::gsp1::ATST_NEVER;
        }
        if (atst == ::kernel::gsp1::ATST_ALWAYS)
            return false;
        switch ((t >> ::kernel::gsp1::TEST_AFAIL_SHIFT) & ::kernel::gsp1::TEST_AFAIL_MASK) {
        case ::kernel::gsp1::AFAIL_FB_ONLY:
            writes = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A;
            return true;
        case ::kernel::gsp1::AFAIL_ZB_ONLY:
            writes = BGFX_STATE_WRITE_Z;
            return true;
        case ::kernel::gsp1::AFAIL_RGB_ONLY:
            writes = BGFX_STATE_WRITE_RGB;
            return true;
        default:
            return false;
        }
    }

    // The state of one gsAlphaTestPass: its writes, and ZTE / ZTST (GS GEQUAL = host LEQUAL).
    // False for ZTST NEVER.
    static bool gsTestState(uint64_t test, uint64_t writes, uint64_t& st) {
        const uint64_t t = (test & 1u) ? test : 0x5100Dull;
        const uint64_t all = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z;
        st &= ~(static_cast<uint64_t>(BGFX_STATE_ALPHA_REF_MASK) | (all & ~writes));
        if ((t >> 16) & 1u) {
            st &= ~static_cast<uint64_t>(BGFX_STATE_DEPTH_TEST_MASK);
            switch ((t >> 17) & 3u) {
            case ::kernel::gsp1::ZTST_NEVER:
                return false;
            case ::kernel::gsp1::ZTST_ALWAYS:
                st |= BGFX_STATE_DEPTH_TEST_ALWAYS;
                break;
            case ::kernel::gsp1::ZTST_GEQUAL:
                st |= BGFX_STATE_DEPTH_TEST_LEQUAL;
                break;
            default:
                st |= BGFX_STATE_DEPTH_TEST_LESS;
                break;
            }
        }
        return true;
    }

    // One surface's draw: the GS packet one NMO geometry entry sends. Split out of render() so
    // the GS mesh backend can submit surfaces in display-list layer order. atestPass -1: the
    // u_alphaRef cutout; 0 / 1: the alphaTestPass the caller set u_gsAtest for. A valid `ampProgram` draws in place of
    // `program` when the draw writes Cs x As (u_gsAmp.x 1), else a valid `unormProgram` when the surface's own texture
    // is bound and is not RGBA16F (ntohalf).
    void submitSurface(size_t index, bgfx::ProgramHandle program, const float* transform,
                       bgfx::UniformHandle texSampler, uint64_t state, bgfx::ViewId viewId, int atestPass = -1,
                       uint64_t atestWrites = 0, int skinSlot = 0,
                       bgfx::TextureHandle texOverride = BGFX_INVALID_HANDLE, uint32_t overrideFlags = 0,
                       bgfx::ProgramHandle ampProgram = BGFX_INVALID_HANDLE,
                       bgfx::ProgramHandle unormProgram = BGFX_INVALID_HANDLE) {
        {
            RenderSurface& rs = m_surfaces[index];
            bgfx::setTransform(transform);
            const bgfx::DynamicVertexBufferHandle dv = skinVertexBuffer(rs, skinSlot);
            if (const SkinBlend* sb = blendOf(index, skinSlot))
                bgfx::setVertexBuffer(0, &sb->tvb);
            else if (bgfx::isValid(dv))
                bgfx::setVertexBuffer(0, dv);
            else
                setSurfaceVertices(rs);
            setSurfaceIndices(rs);

            refreshLive(rs.live);
            setVifRow(rs, false);
            bgfx::TextureHandle th = bgfx::isValid(rs.dress) ? rs.dress : shownOf(rs.live, rs.texh);
            if (bgfx::isValid(texOverride) && bgfx::isValid(texSampler))
                bgfx::setTexture(0, texSampler, texOverride, overrideFlags ? overrideFlags : UINT32_MAX);
            else if (bgfx::isValid(th) && bgfx::isValid(texSampler)) {
                if (bgfx::isValid(unormProgram) && !ntohalf::isHalf(th))
                    program = unormProgram;
                const uint64_t tex1 = rs.gsTex1 | (magLinear ? 0x20u : 0u);
                bgfx::setTexture(0, texSampler, th,
                                 texenh::genMipsSampler(
                                     tex1, rs.gsTest,
                                     texenh::upscaleSampler(
                                         th, rs.gsTex1, ::kernel::GsVramBackend::samplerFlagsLod(tex1, rs.gsClamp))));
            }

            uint64_t st = state;
            if (rs.gsAlpha != 0 && (state & BGFX_STATE_BLEND_MASK) != 0) {
                const uint8_t eq = static_cast<uint8_t>(rs.gsAlpha & 0xFF);
                if (eq == 0x48) {
                    st = (state & ~(BGFX_STATE_BLEND_MASK | BGFX_STATE_BLEND_EQUATION_MASK)) |
                         BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_ONE,
                                                        BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ZERO);
                } else if (eq == 0x42) {
                    st = (state & ~(BGFX_STATE_BLEND_MASK | BGFX_STATE_BLEND_EQUATION_MASK)) |
                         BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_ONE,
                                                        BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ZERO) |
                         BGFX_STATE_BLEND_EQUATION_SEPARATE(BGFX_STATE_BLEND_EQUATION_REVSUB,
                                                            BGFX_STATE_BLEND_EQUATION_ADD);
                }
                // 0x44 and anything else: keep the caller's standard-alpha state.
            }
            uint64_t alpha = 0;
            const int amp = passAmp(index, 1, state, bgfx::isValid(texOverride), &alpha);
            applyAmp(amp, alpha, st);
            // GS TEST: ZTE / ZTST and the writes of this alpha-test pass; fs_textured tests the alpha.
            // The -1 form (the debug model preview) keeps the u_alphaRef cutout of the draw-env 0x5100D.
            if (atestPass >= 0) {
                if (!gsTestState(rs.gsTest, atestWrites, st)) {
                    bgfx::discard();
                    return;
                }
            } else {
                uint64_t t = rs.gsTest;
                const bool perSurface = (t & 1u) != 0;
                if (!perSurface)
                    t = 0x5100dull;  // no per-surface ATE -> global draw-env default
                const uint32_t atst =
                    static_cast<uint32_t>((t >> ::kernel::gsp1::TEST_ATST_SHIFT) & ::kernel::gsp1::TEST_ATST_MASK);
                const uint32_t aref =
                    static_cast<uint32_t>((t >> ::kernel::gsp1::TEST_AREF_SHIFT) & ::kernel::gsp1::TEST_AREF_MASK);
                // A per-surface TEST_1 overrides the caller; the global default only applies when the
                // caller has not already set its own AREF. Replace the field rather than OR (ORing
                // two refs corrupts it).
                const bool callerHasRef = (st & BGFX_STATE_ALPHA_REF_MASK) != 0;
                if ((t & 1u) && (atst == 5u || atst == 6u) && (perSurface || !callerHasRef))
                    st = (st & ~static_cast<uint64_t>(BGFX_STATE_ALPHA_REF_MASK)) |
                         BGFX_STATE_ALPHA_REF(static_cast<uint64_t>(aref > 0u ? aref : 1u));
            }
            bgfx::setState(st);
            AOM_DBG_DRAW(viewId, st, rs.indexCount);
            bgfx::submit(viewId, amp != 0 && bgfx::isValid(ampProgram) ? ampProgram : program);
            m_lastSubmitCount++;
        }
    }

    std::vector<FurDraw> furOrder;  // fur_layers: furOrderOf's, empty: not told yet

    // A surface with the state of a fur shell: alpha blended, its alpha test GEQUAL with AFAIL FB_ONLY, one pass.
    static bool furCandidate(const RenderSurface& rs) {
        const uint64_t t = rs.gsTest;
        return (t & 1u) != 0 && ((t >> ::kernel::gsp1::TEST_ATST_SHIFT) & ::kernel::gsp1::TEST_ATST_MASK) == 5u &&
               ((t >> ::kernel::gsp1::TEST_AFAIL_SHIFT) & ::kernel::gsp1::TEST_AFAIL_MASK) ==
                   ::kernel::gsp1::AFAIL_FB_ONLY &&
               (rs.gsAlpha & 0xFF) == 0x44 && !bgfx::isValid(rs.vbh2) && !rs.envMap;
    }
    // The first level of surface `i`'s own texture, from the game's memory. False: not a palettized one.
    bool surfaceTexels(size_t i, NtoTexture& tex) const {
        const int32_t live = m_surfaces[i].live;
        if (live < 0 || static_cast<size_t>(live) >= m_live.size())
            return false;
        const LiveTex& L = m_live[static_cast<size_t>(live)];
        return L.ntoSize && ::kernel::ps2mem::isMapped(L.nto, L.ntoSize) &&
               loadNto(::kernel::ps2mem::ps2ptr<uint8_t>(L.nto), L.ntoSize, tex, ntolive::clut(L.nto, L.clut.size()));
    }
    // The CLUT surface `i`'s texture shows, brought up to date. Null: it draws a replacement, an upscale or RGBA16F.
    const std::vector<uint8_t>* shownClut(size_t i) {
        const int32_t live = m_surfaces[i].live;
        if (live < 0 || static_cast<size_t>(live) >= m_live.size())
            return nullptr;
        refreshLive(live);
        const LiveTex& L = m_live[static_cast<size_t>(live)];
        const uint8_t* now = ntolive::clut(L.nto, L.clut.size());
        return L.shown.idx == L.h.idx && !L.half && now && std::memcmp(now, L.clut.data(), L.clut.size()) == 0
                   ? &L.clut
                   : nullptr;
    }
    // The highest alpha in the game's CLUT of surface `i` now, 1 at GS 128: how bright a weak point's mark glows.
    float clutGlow(size_t i) const {
        const int32_t live = m_surfaces[i].live;
        if (live < 0 || static_cast<size_t>(live) >= m_live.size())
            return 0.0f;
        const LiveTex& L = m_live[static_cast<size_t>(live)];
        const uint8_t* c = ntolive::clut(L.nto, L.clut.size());
        uint8_t most = 0;
        for (size_t k = 3; c != nullptr && k < L.clut.size(); k += 4)
            most = std::max(most, c[k]);
        return static_cast<float>(most) / 128.0f;
    }
    uint32_t furSampler(const RenderSurface& s, bgfx::TextureHandle th) const {
        const uint64_t tex1 = s.gsTex1 | (magLinear ? 0x20u : 0u);
        return texenh::genMipsSampler(
            tex1, s.gsTest,
            texenh::upscaleSampler(th, s.gsTex1, ::kernel::GsVramBackend::samplerFlagsLod(tex1, s.gsClamp)));
    }
    // One fur sheet (GsMeshBackend::furPasses): surface `index`'s triangles with the caller's vertices and program, its
    // own texture and surface `partner`'s, or `packed` in place of both.
    void submitFurSheet(size_t index, size_t partner, bgfx::ProgramHandle program, const float* transform,
                        const bgfx::TransientVertexBuffer& tvb, bgfx::UniformHandle texSampler,
                        bgfx::UniformHandle partnerSampler, bgfx::TextureHandle packed, uint64_t state,
                        uint64_t atestWrites, bgfx::ViewId viewId) {
        RenderSurface& rs = m_surfaces[index];
        if (!gsTestState(rs.gsTest, atestWrites, state)) {
            bgfx::discard();
            return;
        }
        bgfx::setTransform(transform);
        bgfx::setVertexBuffer(0, &tvb);
        setSurfaceIndices(rs);
        auto bind = [&](uint8_t stage, bgfx::UniformHandle sampler, RenderSurface& s) {
            refreshLive(s.live);
            const bgfx::TextureHandle th = shownOf(s.live, s.texh);
            bgfx::setTexture(stage, sampler, th, furSampler(s, th));
        };
        if (bgfx::isValid(packed)) {
            bgfx::setTexture(0, texSampler, packed, furSampler(rs, packed));
        } else {
            bind(1, partnerSampler, m_surfaces[partner]);
            bind(0, texSampler, rs);
        }
        setVifRow(rs, false);
        bgfx::setState(state);
        AOM_DBG_DRAW(viewId, state, rs.indexCount);
        bgfx::submit(viewId, program);
        m_lastSubmitCount++;
    }

    // One surface's geometry with a caller-chosen program, texture and GS state, from the unlit
    // vertex buffer when it has one: the host GS's extra VU1 passes (GsMeshBackend::submitScreenPass).
    void submitSurfaceWith(size_t index, bgfx::ProgramHandle program, const float* transform,
                           bgfx::UniformHandle texSampler, bgfx::TextureHandle tex, uint32_t samplerFlags,
                           uint64_t state, uint32_t blendRgba, bgfx::ViewId viewId, int skinSlot = 0) {
        RenderSurface& rs = m_surfaces[index];
        setVifRow(rs, false);
        bgfx::setTransform(transform);
        const bgfx::DynamicVertexBufferHandle dv = skinVertexBuffer(rs, skinSlot);
        if (const SkinBlend* const sb = blendOf(index, skinSlot))
            bgfx::setVertexBuffer(0, &sb->tvb);
        else if (bgfx::isValid(dv))
            bgfx::setVertexBuffer(0, dv);
        else if (bgfx::isValid(rs.vbh))
            setSurfaceVertices(rs);
        else {
            bgfx::discard();
            return;
        }
        setSurfaceIndices(rs);
        bgfx::setTexture(0, texSampler, tex, samplerFlags ? samplerFlags : UINT32_MAX);
        bgfx::setState(state, blendRgba);
        AOM_DBG_DRAW(viewId, state, rs.indexCount);
        bgfx::submit(viewId, program);
    }

    // A rigid mesh draws pass 2 from vbh2 (bind-pose positions and base colours: entry 0x90 runs
    // the unlit loop 0x10A8); a skinned one from the slot's pass2Skin (submitPass2).
    bool hasPass2(size_t index) const { return index < m_surfaces.size() && bgfx::isValid(m_surfaces[index].vbh2); }
    const RenderSurface& surface(size_t index) const { return m_surfaces[index]; }
    RenderSurface& surfaceMut(size_t index) { return m_surfaces[index]; }  // eye glow

    // An environment surface's context-2 pass: a rigid mesh's bind-pose vertices, or the skinned
    // vertices applyWorldPalette kept for the slot.
    bool hasEnvPass(size_t index) const {
        return index < m_surfaces.size() && m_surfaces[index].envMap && bgfx::isValid(m_surfaces[index].texh2);
    }
    bool skinned() const { return m_paletteBones != 0; }

    // The context-2 pass of an environment surface: the surface's vertices with the ST and RGBA
    // `gen` gives each one (GsMeshBackend::submitEnvPass), the second texture, the caller's state.
    // The ST is generated, not unpacked, so it takes no VIF row. `ampProgram` as in submitSurface.
    template <class Gen>
    void submitEnvPass(size_t index, bgfx::ProgramHandle program, const float* transform,
                       bgfx::UniformHandle texSampler, uint32_t samplerFlags, uint64_t state, uint32_t blendRgba,
                       bgfx::ViewId viewId, const Gen& gen, int skinSlot = 0,
                       bgfx::ProgramHandle ampProgram = BGFX_INVALID_HANDLE) {
        RenderSurface& rs = m_surfaces[index];
        struct GpuVertex {
            float px, py, pz, nx, ny, nz, u, v;
            uint32_t rgba;
            float lit;
        };
        const uint32_t n = static_cast<uint32_t>(rs.srcVerts.size());
        const float* sk = nullptr;
        if (m_paletteBones != 0 && skinSlot >= 0) {
            const size_t slot = static_cast<size_t>(skinSlot);
            const SkinBlend* const sb = blendOf(index, skinSlot);
            const std::vector<float>* const env = sb && sb->env              ? sb->env
                                                  : slot < rs.envSkin.size() ? &rs.envSkin[slot]
                                                                             : nullptr;
            if (!env || env->size() != static_cast<size_t>(n) * 9)
                return;
            sk = env->data();
        }
        if (n == 0 || bgfx::getAvailTransientVertexBuffer(n, m_layout) < n)
            return;
        bgfx::TransientVertexBuffer tvb;
        bgfx::allocTransientVertexBuffer(&tvb, n, m_layout);
        GpuVertex* out = reinterpret_cast<GpuVertex*>(tvb.data);
        for (uint32_t k = 0; k < n; ++k) {
            const MeshVertex& sv = rs.srcVerts[k];
            GpuVertex& g = out[k];
            if (sk) {
                const float* e = sk + static_cast<size_t>(k) * 9;
                MeshVertex cv = sv;
                cv.px = e[3];
                cv.py = e[4];
                cv.pz = e[5];
                cv.nx = e[6];
                cv.ny = e[7];
                cv.nz = e[8];
                g = {e[0], e[1], e[2], 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0u, 0.0f};
                gen(cv, g.u, g.v, g.rgba);
                continue;
            }
            g = {sv.px, sv.py, sv.pz, sv.nx, sv.ny, sv.nz, 0.0f, 0.0f, 0u, 0.0f};
            gen(sv, g.u, g.v, g.rgba);
        }
        refreshLive(rs.live2);
        bool hi = rs.texHi2;
        for (uint32_t k = 0; k < n && !hi; ++k)
            hi = (out[k].rgba >> 24) > 0x80u;
        uint64_t st = state;
        const int amp = alphaAmp(rs.gsAlpha2, hi);
        applyAmp(amp, rs.gsAlpha2, st);
        static bgfx::UniformHandle u = BGFX_INVALID_HANDLE;
        if (!bgfx::isValid(u))
            u = bgfx::createUniform("u_vifRow", bgfx::UniformType::Vec4);
        const float row[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        bgfx::setUniform(u, row);
        bgfx::setTransform(transform);
        bgfx::setVertexBuffer(0, &tvb);
        setSurfaceIndices(rs);
        const bgfx::TextureHandle tex2 = shownOf(rs.live2, rs.texh2);
        samplerFlags = texenh::genMipsSampler(rs.gsTex1_2 | (magLinear ? 0x20u : 0u), rs.gsTest2,
                                              texenh::upscaleSampler(tex2, rs.gsTex1_2, samplerFlags));
        bgfx::setTexture(0, texSampler, tex2, samplerFlags ? samplerFlags : UINT32_MAX);
        bgfx::setState(st, blendRgba);
        AOM_DBG_DRAW(viewId, st, rs.indexCount);
        bgfx::submit(viewId, amp != 0 && bgfx::isValid(ampProgram) ? ampProgram : program);
    }

    // 1 when ALPHA `alpha` scales only Cs by As and the draw can carry As above 0x80 (`hi`): the
    // shader writes Cs x As and the blend unit adds or subtracts it with factor ONE, which the GS
    // clamp after the sum keeps exact. A blend whose Cd factor depends on As (0x44: Cd + (Cs - Cd) As)
    // keeps the unit's factor, clamped to 1.0: a host choice, as the exact form needs the target read.
    static int alphaAmp(uint64_t alpha, bool hi) {
        if (!hi || ((alpha >> 4) & 3) != 0)
            return 0;
        const int A = static_cast<int>(alpha & 3), B = static_cast<int>((alpha >> 2) & 3);
        const int D = static_cast<int>((alpha >> 6) & 3);
        const int csC = (A == 0) - (B == 0), cdC = (A == 1) - (B == 1);
        return (csC != 0 && cdC == 0 && D != 0) ? 1 : 0;
    }
    // alphaAmp of pass `pass` (1 or 2) of surface `index`, its texture refreshed first; `alpha` = the
    // ALPHA the pass blends with (pass 1: 0x48 / 0x42 as the surface gives them, else 0x44).
    int passAmp(size_t index, int pass, uint64_t state, bool texOverride, uint64_t* alpha = nullptr) {
        RenderSurface& rs = m_surfaces[index];
        refreshLive(pass == 1 ? rs.live : rs.live2);
        const bool hi = rs.vertHi || (!texOverride && (pass == 1 ? rs.texHi : rs.texHi2));
        uint64_t a = rs.gsAlpha2;
        if (pass == 1) {
            if ((state & BGFX_STATE_BLEND_MASK) == 0)
                return 0;
            const uint8_t eq = static_cast<uint8_t>(rs.gsAlpha & 0xFF);
            a = (rs.gsAlpha != 0 && (eq == 0x48 || eq == 0x42)) ? rs.gsAlpha : 0x44;
        }
        if (alpha)
            *alpha = a;
        return alphaAmp(a, hi);
    }
    // The textures surface `index` requests this frame (ntolive::surfaceTexture), for its VIF row
    // and its CLUT.
    void bindLive(size_t index, const ntolive::Tex& t1, const ntolive::Tex& t2,
                  bgfx::TextureHandle dress = BGFX_INVALID_HANDLE) {
        if (index >= m_surfaces.size())
            return;
        RenderSurface& rs = m_surfaces[index];
        rs.dress = dress;
        rs.nto = t1.nto;
        rs.nto2 = t2.nto;
        if (rs.live >= 0) {
            m_live[static_cast<size_t>(rs.live)].nto = t1.nto;
            m_live[static_cast<size_t>(rs.live)].ntoSize = t1.size;
        }
        if (rs.live2 >= 0) {
            m_live[static_cast<size_t>(rs.live2)].nto = t2.nto;
            m_live[static_cast<size_t>(rs.live2)].ntoSize = t2.size;
        }
    }

    // A type-2 surface's context-2 pass: its second ST set and texture, with the caller's state. `ampProgram` as in
    // submitSurface.
    void submitPass2(size_t index, bgfx::ProgramHandle program, const float* transform, bgfx::UniformHandle texSampler,
                     uint32_t samplerFlags, uint64_t state, uint32_t blendRgba, bgfx::ViewId viewId, int skinSlot = 0,
                     bgfx::TextureHandle texOverride = BGFX_INVALID_HANDLE,
                     bgfx::ProgramHandle ampProgram = BGFX_INVALID_HANDLE) {
        RenderSurface& rs = m_surfaces[index];
        const int amp = passAmp(index, 2, state, bgfx::isValid(texOverride));
        applyAmp(amp, rs.gsAlpha2, state);
        if (amp != 0 && bgfx::isValid(ampProgram))
            program = ampProgram;
        // passAmp refreshed rs.live2, so its variant texture is the CLUT's own.
        const bgfx::TextureHandle tex2 = bgfx::isValid(texOverride) ? texOverride : shownOf(rs.live2, rs.texh2);
        if (!bgfx::isValid(texOverride))
            samplerFlags = texenh::genMipsSampler(rs.gsTex1_2 | (magLinear ? 0x20u : 0u), rs.gsTest2,
                                                  texenh::upscaleSampler(tex2, rs.gsTex1_2, samplerFlags));
        if (m_paletteBones != 0 && skinSlot >= 0) {
            const size_t slot = static_cast<size_t>(skinSlot);
            const uint32_t stride = m_layout.getStride();
            const SkinBlend* const sb = blendOf(index, skinSlot);
            const std::vector<uint8_t>* const p2 = sb && sb->pass2              ? sb->pass2
                                                   : slot < rs.pass2Skin.size() ? &rs.pass2Skin[slot]
                                                                                : nullptr;
            if (!p2 || stride == 0 || p2->size() != rs.srcVerts.size() * stride)
                return;
            const uint32_t n = static_cast<uint32_t>(rs.srcVerts.size());
            if (n == 0 || bgfx::getAvailTransientVertexBuffer(n, m_layout) < n)
                return;
            refreshLive(rs.live2);
            setVifRow(rs, true);
            bgfx::TransientVertexBuffer tvb;
            bgfx::allocTransientVertexBuffer(&tvb, n, m_layout);
            std::memcpy(tvb.data, p2->data(), p2->size());
            bgfx::setTransform(transform);
            bgfx::setVertexBuffer(0, &tvb);
            setSurfaceIndices(rs);
            bgfx::setTexture(0, texSampler, tex2, samplerFlags ? samplerFlags : UINT32_MAX);
            bgfx::setState(state, blendRgba);
            AOM_DBG_DRAW(viewId, state, rs.indexCount);
            bgfx::submit(viewId, program);
            return;
        }
        refreshLive(rs.live2);
        setVifRow(rs, true);
        bgfx::setTransform(transform);
        setSurfaceVertices2(rs);
        setSurfaceIndices(rs);
        bgfx::setTexture(0, texSampler, tex2, samplerFlags ? samplerFlags : UINT32_MAX);
        bgfx::setState(state, blendRgba);
        AOM_DBG_DRAW(viewId, state, rs.indexCount);
        bgfx::submit(viewId, program);
    }

    void destroy() {
        // Surfaces of one model share a texture per NTO2 (finishFromMemory): each handle goes once.
        std::vector<uint16_t> destroyedTex;
        for (uint16_t idx : m_sharedTex) {
            destroyedTex.push_back(idx);
            dropSharedTexture(idx);
        }
        m_sharedTex.clear();
        auto destroyTex = [&](bgfx::TextureHandle h) {
            if (std::find(destroyedTex.begin(), destroyedTex.end(), h.idx) != destroyedTex.end())
                return;
            destroyedTex.push_back(h.idx);
            if (texenh::release(h))
                return;
            unregisterLoadedTexture(h);  // drop the inspector entry before the idx is recycled
            ntohalf::forget(h);
            bgfx::destroy(h);
        };
        for (LiveTex& L : m_live) {
            if (L.shown.idx != L.h.idx)
                texenh::release(L.shown);
            L.shown = L.h;
            L.shownAtMin = L.atMin;
            L.var.reset();
            L.levels.reset();
        }
        for (auto& rs : m_surfaces) {
            if (bgfx::isValid(rs.vbh) && !rs.shared)
                bgfx::destroy(rs.vbh);
            if (bgfx::isValid(rs.dvbh))
                bgfx::destroy(rs.dvbh);
            for (auto& h : rs.dvbhInst)
                if (bgfx::isValid(h))
                    bgfx::destroy(h);
            rs.dvbhInst.clear();
            if (bgfx::isValid(rs.ibh) && !rs.shared)
                bgfx::destroy(rs.ibh);
            if (bgfx::isValid(rs.vbh2) && !rs.shared)
                bgfx::destroy(rs.vbh2);
            if (bgfx::isValid(rs.texh2))
                destroyTex(rs.texh2);
            rs.vbh2 = BGFX_INVALID_HANDLE;
            rs.texh2 = BGFX_INVALID_HANDLE;
            // Don't destroy the shared 1x1 white fallback (owned statically).
            if (bgfx::isValid(rs.texh) && rs.texh.idx != makeWhite1x1().idx && rs.texh.idx != untexturedSlot().idx)
                destroyTex(rs.texh);
            rs.vbh = BGFX_INVALID_HANDLE;
            rs.dvbh = BGFX_INVALID_HANDLE;
            rs.ibh = BGFX_INVALID_HANDLE;
            rs.texh = BGFX_INVALID_HANDLE;
        }
        m_surfaces.clear();
        if (bgfx::isValid(m_sharedVb))
            bgfx::destroy(m_sharedVb);
        if (bgfx::isValid(m_sharedVb2))
            bgfx::destroy(m_sharedVb2);
        if (bgfx::isValid(m_sharedIb))
            bgfx::destroy(m_sharedIb);
        m_sharedVb = m_sharedVb2 = BGFX_INVALID_HANDLE;
        m_sharedIb = BGFX_INVALID_HANDLE;
        // A build finishStep left part made: the textures no surface holds yet.
        if (m_fin) {
            for (bgfx::TextureHandle h : m_fin->texHandle)
                if (bgfx::isValid(h))
                    destroyTex(h);
            m_fin.reset();
        }
    }

    // Update vertex positions with new skin matrices (for animation playback)
    void updateSkin(const NmoModel& model, const std::vector<SkinMatrix>& skinMats) {
        for (size_t si = 0; si < m_surfaces.size() && si < model.surfaces.size(); si++) {
            auto& surf = model.surfaces[si];
            auto& rs = m_surfaces[si];

            struct GpuVertex {
                float px, py, pz, nx, ny, nz, u, v;
                uint32_t rgba;
                float lit;
            };
            std::vector<GpuVertex> gpuVerts(surf.vertices.size());
            for (size_t i = 0; i < surf.vertices.size(); i++) {
                auto& sv = surf.vertices[i];
                uint8_t bi = sv.joints[0];
                math::Vec3 pos = (bi < skinMats.size()) ? skin::mapply(skinMats[bi], {sv.px, sv.py, sv.pz})
                                                        : math::Vec3{sv.px, sv.py, sv.pz};
                gpuVerts[i] = {pos.x,
                               pos.y,
                               pos.z,
                               sv.nx,
                               sv.ny,
                               sv.nz,
                               sv.u,
                               sv.v,
                               *reinterpret_cast<const uint32_t*>(sv.color),
                               sv.lit ? 1.0f : 0.0f};
            }

            // Destroy old and create new VB (bgfx doesn't support updating static buffers)
            if (bgfx::isValid(rs.vbh) && !rs.shared)
                bgfx::destroy(rs.vbh);
            rs.shared = false;
            rs.vbBox.ok = false;
            rs.vbh = bgfx::createVertexBuffer(
                bgfx::copy(gpuVerts.data(), static_cast<uint32_t>(gpuVerts.size() * sizeof(GpuVertex))), m_layout);
        }
    }

    bool loaded() const { return !m_surfaces.empty(); }
    // finishFromMemory's first 16 alpha-tested and first 12 blended surfaces of the run are logged; a parked build
    // taken back logs what its rebuild would have (GsMeshBackend::acquire).
    struct FinishLog {
        bool blend;
        uint32_t surface;
        uint64_t reg;  // the surface's TEST_1 or ALPHA_1
    };
    static void emitFinishLog(const FinishLog& e) {
        static int s_atLog = 0, s_blendLog = 0;
        if (!e.blend && s_atLog < 16) {
            SDL_Log("[nmo-atest] surface %u gsTest=0x%016llx ATE=1 ATST=%u AREF=%u", e.surface,
                    static_cast<unsigned long long>(e.reg), static_cast<unsigned>((e.reg >> 1) & 7u),
                    static_cast<unsigned>((e.reg >> ::kernel::gsp1::TEST_AREF_SHIFT) & ::kernel::gsp1::TEST_AREF_MASK));
            s_atLog++;
        } else if (e.blend && s_blendLog < 12) {
            SDL_Log("[nmo-blend] surface %u gsAlpha=0x%016llx (eq=0x%02x)", e.surface,
                    static_cast<unsigned long long>(e.reg), static_cast<unsigned>(e.reg & 0xFF));
            s_blendLog++;
        }
    }
    void replayFinishLog() const {
        for (const FinishLog& e : m_finishLog)
            emitFinishLog(e);
    }
    // No draw has left state in the build (skinning, the eye glow's mark, an upscale still being made), so it can be
    // parked and drawn again as it was made (GsMeshBackend::parkBuild).
    bool reusable() const {
        if (m_paletteBones != 0 || !m_slotInputs.empty())
            return false;
        for (const RenderSurface& rs : m_surfaces)
            if (bgfx::isValid(rs.dvbh) || !rs.dvbhInst.empty() || !rs.skinTick.empty() || !rs.envSkin.empty() ||
                !rs.pass2Skin.empty() || !rs.skinBox.empty() || rs.eyeGlow)
                return false;
        for (const LiveTex& L : m_live)
            if (L.wait.upKeyed)
                return false;
        return true;
    }
    // The memory the build holds: its vertex and index buffers, the vertices kept for skinning, its textures.
    size_t hostBytes() const {
        size_t n = m_texBytes;
        for (const RenderSurface& rs : m_surfaces) {
            const size_t v = rs.srcVerts.size();
            n += v * (sizeof(MeshVertex) + 40u * (bgfx::isValid(rs.vbh2) ? 2u : 1u));
            n += static_cast<size_t>(rs.indexCount) * (v <= 65535 ? 2u : 4u);
        }
        return n;
    }

    // Diagnostics for the GS-seam (verify real geometry submits, not a degenerate mesh).
    // Local-space AABB of all loaded surfaces (for debug auto-framing). false if no geometry.
    bool getBounds(float out_min[3], float out_max[3]) const {
        if (!m_hasBounds)
            return false;
        for (int k = 0; k < 3; k++) {
            out_min[k] = m_min[k];
            out_max[k] = m_max[k];
        }
        return true;
    }

    bool getBindBounds(float out_min[3], float out_max[3]) const {
        bool has = false;
        for (const auto& rs : m_surfaces) {
            for (const auto& sv : rs.srcVerts) {
                const float p[3] = {sv.px, sv.py, sv.pz};
                for (int k = 0; k < 3; k++) {
                    if (!has || p[k] < out_min[k])
                        out_min[k] = p[k];
                    if (!has || p[k] > out_max[k])
                        out_max[k] = p[k];
                }
                has = true;
            }
        }
        return has;
    }

    int beginSkinInstance(uint32_t frame) {
        if (frame != m_skinFrame) {
            m_skinFrame = frame;
            m_skinSlots = 0;
        }
        return m_skinSlots++;
    }
    // slot < 0: a rigid draw, which takes the bind-pose vertices (vbh) even after the mesh was skinned.
    static bgfx::DynamicVertexBufferHandle skinVertexBuffer(const RenderSurface& rs, int slot) {
        if (slot < 0)
            return bgfx::DynamicVertexBufferHandle{BGFX_INVALID_HANDLE};
        if (slot == 0)
            return rs.dvbh;
        const size_t k = static_cast<size_t>(slot - 1);
        return k < rs.dvbhInst.size() ? rs.dvbhInst[k] : bgfx::DynamicVertexBufferHandle{BGFX_INVALID_HANDLE};
    }
    // The bounds of the positions surface `index` draws for skin slot `skinSlot` in submitSurface (pass 1),
    // submitPass2 (2) or submitEnvPass (3), taken from the vertices each of them picks; ok false when not known.
    DrawBox drawBox(size_t index, int pass, int skinSlot) const {
        if (index >= m_surfaces.size())
            return DrawBox{};
        const RenderSurface& rs = m_surfaces[index];
        const SkinBlend* const sb = blendOf(index, skinSlot);
        const size_t slot = static_cast<size_t>(skinSlot);
        const DrawBox slotBox = skinSlot >= 0 && slot < rs.skinBox.size() ? rs.skinBox[slot] : DrawBox{};
        if (pass == 1) {
            if (sb)
                return sb->box;
            return bgfx::isValid(skinVertexBuffer(rs, skinSlot)) ? slotBox : rs.vbBox;
        }
        if (m_paletteBones != 0 && skinSlot >= 0)
            return sb && (pass == 2 ? sb->pass2 != nullptr : sb->env != nullptr) ? sb->box : slotBox;
        if (pass == 2)
            return rs.vbBox;
        DrawBox src;
        std::memcpy(src.lo, rs.srcMin, sizeof(src.lo));
        std::memcpy(src.hi, rs.srcMax, sizeof(src.hi));
        src.ok = !rs.srcVerts.empty();
        return src;
    }

    // morph: per surface, the weight VU1 programs 5/6 entry 0xF0 add the displacement with (0 for every other
    // entry); nullptr when no surface takes that entry. batchAlpha: per surface, the factor entry 0xF0 scales
    // the alpha of each batch's first vertex by (GsMeshBackend::morphEntry); nullptr for none.
    int applyWorldPalette(const float* mats, int maxBones, uint32_t paletteKey, const float* cam, int skinSlot = 0,
                          const std::vector<float>* morph = nullptr, const std::vector<float>* batchAlpha = nullptr) {
        if (!mats || !cam || maxBones <= 0)
            return 0;
        AOM_HOST_PROF(Skin);
        if (skinSlot < 0)
            skinSlot = 0;
        static const bool s_diagPalette = AOM_DBG_ON(DiagPalette);
        // The slot's inputs as bytes (the palette address, the palette, the camera, the morph weights and batch
        // alphas): the same bytes as the slot's last skinning give its result again. With colossus_fur on or off as
        // the last byte: furSkin is only kept while it is on, and a paused game skins nothing else anew.
        std::vector<uint8_t>& in = m_inputScratch;
        {
            const size_t nMats = static_cast<size_t>(maxBones) * 16 * sizeof(float);
            const size_t nMorph = morph ? morph->size() * sizeof(float) : 0;
            const size_t nAlpha = batchAlpha ? batchAlpha->size() * sizeof(float) : 0;
            in.resize(sizeof(paletteKey) + nMats + 16 * sizeof(float) + nMorph + nAlpha + 1);
            uint8_t* o = in.data();
            std::memcpy(o, &paletteKey, sizeof(paletteKey));
            o += sizeof(paletteKey);
            std::memcpy(o, mats, nMats);
            o += nMats;
            std::memcpy(o, cam, 16 * sizeof(float));
            o += 16 * sizeof(float);
            if (nMorph)
                std::memcpy(o, morph->data(), nMorph);
            o += nMorph;
            if (nAlpha)
                std::memcpy(o, batchAlpha->data(), nAlpha);
            in.back() = ::kernel::platform::furLayers() > 0 ? 1 : 0;
        }
        const size_t slotIx = static_cast<size_t>(skinSlot);
        if (m_slotInputs.size() <= slotIx)
            m_slotInputs.resize(slotIx + 1);
        if (m_slotInputs[slotIx].size() == in.size() &&
            std::memcmp(m_slotInputs[slotIx].data(), in.data(), in.size()) == 0) {
            skinDumpLine(paletteKey, skinSlot, m_paletteBones, 0);
            return m_paletteBones;
        }
        uint64_t dumpDigest = 0x9E3779B97F4A7C15ull ^ paletteKey;

        std::vector<uint8_t>& valid = m_validScratch;
        valid.assign(static_cast<size_t>(maxBones), 0);
        int accepted = 0;
        for (int b = 0; b < maxBones; b++) {
            const float* m = mats + b * 16;
            const bool wOk = std::fabs(m[3]) < 1e-3f && std::fabs(m[7]) < 1e-3f && std::fabs(m[11]) < 1e-3f &&
                             std::fabs(m[15] - 1.0f) < 1e-3f;
            const bool tOk = std::fabs(m[12]) < 1e5f && std::fabs(m[13]) < 1e5f && std::fabs(m[14]) < 1e5f;
            if (wOk && tOk) {
                valid[static_cast<size_t>(b)] = 1;
                accepted++;
            } else if (b == 0)
                return 0;  // root must be valid or the palette is garbage
        }
        // The VU blends through B_i = W_i x Cam, the rows layoutObjModelDrawType10 writes (camera space). The
        // weights sum to 1 - 1e-5, which costs nothing there and ~4 cm at world translations.
        std::vector<float>& camPal = m_camPalScratch;
        camPal.resize(static_cast<size_t>(maxBones) * 16);
        for (int b = 0; b < maxBones; b++) {
            const float* w = mats + b * 16;
            float* o = camPal.data() + b * 16;
            for (int r = 0; r < 4; r++)
                for (int c = 0; c < 4; c++)
                    o[r * 4 + c] = cam[c] * w[r * 4 + 0] + cam[4 + c] * w[r * 4 + 1] + cam[8 + c] * w[r * 4 + 2] +
                                   cam[12 + c] * w[r * 4 + 3];
        }
        double camInv[16];
        {
            double a[16];
            for (int i = 0; i < 16; i++)
                a[i] = cam[i];
            const double s0 = a[0] * a[5] - a[4] * a[1], s1 = a[0] * a[6] - a[4] * a[2];
            const double s2 = a[0] * a[7] - a[4] * a[3], s3 = a[1] * a[6] - a[5] * a[2];
            const double s4 = a[1] * a[7] - a[5] * a[3], s5 = a[2] * a[7] - a[6] * a[3];
            const double c5 = a[10] * a[15] - a[14] * a[11], c4 = a[9] * a[15] - a[13] * a[11];
            const double c3 = a[9] * a[14] - a[13] * a[10], c2 = a[8] * a[15] - a[12] * a[11];
            const double c1 = a[8] * a[14] - a[12] * a[10], c0 = a[8] * a[13] - a[12] * a[9];
            const double det = s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0;
            if (det == 0.0)
                return 0;
            const double id = 1.0 / det;
            camInv[0] = (a[5] * c5 - a[6] * c4 + a[7] * c3) * id;
            camInv[1] = (-a[1] * c5 + a[2] * c4 - a[3] * c3) * id;
            camInv[2] = (a[13] * s5 - a[14] * s4 + a[15] * s3) * id;
            camInv[3] = (-a[9] * s5 + a[10] * s4 - a[11] * s3) * id;
            camInv[4] = (-a[4] * c5 + a[6] * c2 - a[7] * c1) * id;
            camInv[5] = (a[0] * c5 - a[2] * c2 + a[3] * c1) * id;
            camInv[6] = (-a[12] * s5 + a[14] * s2 - a[15] * s1) * id;
            camInv[7] = (a[8] * s5 - a[10] * s2 + a[11] * s1) * id;
            camInv[8] = (a[4] * c4 - a[5] * c2 + a[7] * c0) * id;
            camInv[9] = (-a[0] * c4 + a[1] * c2 - a[3] * c0) * id;
            camInv[10] = (a[12] * s4 - a[13] * s2 + a[15] * s0) * id;
            camInv[11] = (-a[8] * s4 + a[9] * s2 - a[11] * s0) * id;
            camInv[12] = (-a[4] * c3 + a[5] * c1 - a[6] * c0) * id;
            camInv[13] = (a[0] * c3 - a[1] * c1 + a[2] * c0) * id;
            camInv[14] = (-a[12] * s3 + a[13] * s1 - a[14] * s0) * id;
            camInv[15] = (a[8] * s3 - a[9] * s1 + a[10] * s0) * id;
        }
        // [AOM_DIAG_PALETTE] one-time: does this mesh reference bones the palette lacks?
        // (LV16 body = 2932 verts). maxJointIdx vs accepted tells us if high-index verts
        // are falling back to the root (the spike source).
        if (s_diagPalette) {
            size_t total = 0;
            for (auto& rs : m_surfaces)
                total += rs.srcVerts.size();
            static bool s_jl = false;
            if (!s_jl && total == 2932) {
                s_jl = true;
                int maxJ = -1, hi = 0, badSum = 0, blended = 0, zeroInfl = 0;
                float worstSum = 1.0f;
                for (auto& rs : m_surfaces)
                    for (auto& sv : rs.srcVerts) {
                        float s = 0.0f;
                        int infl = 0;
                        for (int k = 0; k < 4; k++) {
                            float w = sv.weights[k];
                            if (w > 0.0f) {
                                s += w;
                                infl++;
                                int j = sv.joints[k];
                                if (j > maxJ)
                                    maxJ = j;
                                if (j >= accepted)
                                    hi++;
                            }
                        }
                        if (infl == 0)
                            zeroInfl++;
                        else {
                            if (s < 0.9f || s > 1.1f) {
                                badSum++;
                                if (s < 0.0f || s > 2.0f || (s > 1.1f || s < 0.9f))
                                    worstSum = s;
                            }
                            if (infl > 1)
                                blended++;
                        }
                    }
                SDL_Log(
                    "[meshbones] LV16 verts=%zu maxJoint=%d accepted=%d oob=%d badWeightSum=%d worstSum=%.3f blended=%d zeroInfl=%d",
                    total, maxJ, accepted, hi, badSum, (double)worstSum, blended, zeroInfl);
            }
        }
        // The bounds are kept in locals while the vertices are written (stores to the vertex arrays may alias
        // members), and stored after the last surface.
        bool hasBounds = false;
        float bMin[3] = {m_min[0], m_min[1], m_min[2]}, bMax[3] = {m_max[0], m_max[1], m_max[2]};
        static const bool s_diagHeadSurf = AOM_DBG_ON(DiagHeadsurf);
        size_t s_totalV = 0;
        if (s_diagHeadSurf) {
            for (auto& q : m_surfaces)
                s_totalV += q.srcVerts.size();
        }
        // fire LATE: skip the first N head submits so the char has been placed at its
        // chartest seat (x~7) + is animating. AOM_DIAG_HEADSURF_AT=<submit#> (default 150).
        static int s_headSurfN = 0;
        static const int s_headSurfAt =
            AOM_DBG_PARAM("AOM_DIAG_HEADSURF_AT") ? std::atoi(AOM_DBG_PARAM("AOM_DIAG_HEADSURF_AT")) : 150;
        static bool s_headSurfDone = false;
        if (s_diagHeadSurf && s_totalV == 1862)
            ++s_headSurfN;
        const bool doHeadSurf = s_diagHeadSurf && !s_headSurfDone && s_totalV == 1862 && s_headSurfN >= s_headSurfAt;
        static const bool s_diagHeadCen = AOM_DBG_ON(DiagHeadcen);
        size_t s_hcTotalV = 0;
        if (s_diagHeadCen) {
            for (auto& q : m_surfaces)
                s_hcTotalV += q.srcVerts.size();
        }
        static const int s_hcEvery = AOM_DBG_PARAM("AOM_DIAG_HEADCEN_EVERY")
                                         ? (std::atoi(AOM_DBG_PARAM("AOM_DIAG_HEADCEN_EVERY")) > 0
                                                ? std::atoi(AOM_DBG_PARAM("AOM_DIAG_HEADCEN_EVERY"))
                                                : 1)
                                         : 40;
        static const int s_hcMax =
            AOM_DBG_PARAM("AOM_DIAG_HEADCEN_MAX") ? std::atoi(AOM_DBG_PARAM("AOM_DIAG_HEADCEN_MAX")) : 8;
        static int s_hcCall = 0, s_hcSnaps = 0;
        bool doHeadCen = false;
        if (s_diagHeadCen && s_hcTotalV == 1862) {
            ++s_hcCall;
            if (s_hcSnaps < s_hcMax && ((s_hcCall - 1) % s_hcEvery) == 0) {
                doHeadCen = true;
                ++s_hcSnaps;
            }
        }
        if (doHeadCen)
            std::fprintf(stderr,
                         "[headcen] === snapshot %d/%d headSubmit#%d palRoot(mats[12..14])=(%.4f,%.4f,%.4f) ===\n",
                         s_hcSnaps, s_hcMax, s_hcCall, mats[12], mats[13], mats[14]);
        const float* const normalScale = big_head::normalScale(paletteKey, mats, maxBones);
        using GpuVertex = SkinnedVertex;
        for (auto& rs : m_surfaces) {
            if (rs.srcVerts.empty())
                continue;
            if (!bgfx::isValid(rs.vbh) && !bgfx::isValid(rs.dvbh))
                continue;
            SkinUpload* const upload = takeSkinUpload(rs.srcVerts.size());
            std::vector<GpuVertex>& gpuVerts = upload->v;  // every field of every vertex is written below
            std::vector<float>* env = nullptr;
            if (rs.envMap) {
                if (rs.envSkin.size() <= slotIx)
                    rs.envSkin.resize(slotIx + 1);
                env = &rs.envSkin[slotIx];
                env->resize(rs.srcVerts.size() * 9);
            }
            float* const envOut = env ? env->data() : nullptr;
            const size_t surfIx = static_cast<size_t>(&rs - &m_surfaces[0]);
            const float mw = (morph && surfIx < morph->size()) ? (*morph)[surfIx] : 0.0f;
            const float ba = (batchAlpha && surfIx < batchAlpha->size()) ? (*batchAlpha)[surfIx] : 1.0f;
            // Back to world for bgfx, whose view 0 applies Cam (ctx+0x1A0) again: camInv's rows by column pair.
            const __m128d ci01 = _mm_loadu_pd(camInv + 0), ci23 = _mm_loadu_pd(camInv + 2);
            const __m128d ci45 = _mm_loadu_pd(camInv + 4), ci67 = _mm_loadu_pd(camInv + 6);
            const __m128d ci89 = _mm_loadu_pd(camInv + 8), ci1011 = _mm_loadu_pd(camInv + 10);
            const __m128d ci1213 = _mm_loadu_pd(camInv + 12), ci1415 = _mm_loadu_pd(camInv + 14);
            float sLo[3] = {0.0f, 0.0f, 0.0f}, sHi[3] = {0.0f, 0.0f, 0.0f};
            for (size_t i = 0; i < rs.srcVerts.size(); i++) {
                const auto& sv = rs.srcVerts[i];
                GpuVertex& gv = gpuVerts[i];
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
                    const float* m = camPal.data() + b * 16;
                    const __m128 r0 = _mm_loadu_ps(m), r1 = _mm_loadu_ps(m + 4), r2 = _mm_loadu_ps(m + 8);
                    const __m128 t = _mm_add_ps(
                        _mm_add_ps(_mm_add_ps(_mm_mul_ps(vax, r0), _mm_mul_ps(vay, r1)), _mm_mul_ps(vaz, r2)),
                        _mm_loadu_ps(m + 12));
                    pos = _mm_add_ps(pos, _mm_mul_ps(_mm_set1_ps(w), t));
                    const float wn = normalScale ? w * normalScale[b] : w;
                    const __m128 tn =
                        _mm_add_ps(_mm_add_ps(_mm_mul_ps(vnx, r0), _mm_mul_ps(vny, r1)), _mm_mul_ps(vnz, r2));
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
                    wv, _mm_movelh_ps(
                            _mm_cvtpd_ps(_mm_add_pd(_mm_add_pd(_mm_add_pd(_mm_mul_pd(dpx, ci01), _mm_mul_pd(dpy, ci45)),
                                                               _mm_mul_pd(dpz, ci89)),
                                                    ci1213)),
                            _mm_cvtpd_ps(_mm_add_pd(_mm_add_pd(_mm_add_pd(_mm_mul_pd(dpx, ci23), _mm_mul_pd(dpy, ci67)),
                                                               _mm_mul_pd(dpz, ci1011)),
                                                    ci1415))));
                _mm_storeu_ps(
                    gn, _mm_movelh_ps(_mm_cvtpd_ps(_mm_add_pd(_mm_add_pd(_mm_mul_pd(dnx, ci01), _mm_mul_pd(dny, ci45)),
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
            for (int k = 0; k < 3; k++) {
                if (!hasBounds || sLo[k] < bMin[k])
                    bMin[k] = sLo[k];
                if (!hasBounds || sHi[k] > bMax[k])
                    bMax[k] = sHi[k];
            }
            hasBounds = true;
            if (rs.skinBox.size() <= slotIx)
                rs.skinBox.resize(slotIx + 1);
            DrawBox& box = rs.skinBox[slotIx];
            std::memcpy(box.lo, sLo, sizeof(sLo));
            std::memcpy(box.hi, sHi, sizeof(sHi));
            box.ok = true;
            if (doHeadSurf) {
                size_t sidx = static_cast<size_t>(&rs - &m_surfaces[0]);
                float smn[3] = {1e9f, 1e9f, 1e9f}, smx[3] = {-1e9f, -1e9f, -1e9f}, cen[3] = {0, 0, 0};
                for (auto& gv : gpuVerts) {
                    const float p[3] = {gv.px, gv.py, gv.pz};
                    for (int k = 0; k < 3; k++) {
                        if (p[k] < smn[k])
                            smn[k] = p[k];
                        if (p[k] > smx[k])
                            smx[k] = p[k];
                        cen[k] += p[k];
                    }
                }
                if (!gpuVerts.empty())
                    for (int k = 0; k < 3; k++)
                        cen[k] = ::vu0::ps2_div(cen[k], static_cast<float>(gpuVerts.size()));
                // dominant joint = the joints[0] value shared by the most verts of this surface
                int histo[64] = {0};
                int maxJ = -1;
                for (auto& sv : rs.srcVerts) {
                    int j0 = sv.joints[0];
                    if (j0 > maxJ)
                        maxJ = j0;
                    if (j0 >= 0 && j0 < 64)
                        histo[j0]++;
                }
                int domJ = -1, domN = 0;
                for (int j = 0; j < 64; j++)
                    if (histo[j] > domN) {
                        domN = histo[j];
                        domJ = j;
                    }
                // also list every distinct joints[0] with a count (bounded)
                char jl[220] = {0};
                int off = 0;
                for (int j = 0; j < 64 && off < 200; j++)
                    if (histo[j] > 0)
                        off += std::snprintf(jl + off, sizeof(jl) - off, "%d:%d ", j, histo[j]);
                std::fprintf(stderr,
                             "[headsurf] surf#%zu verts=%zu domJoint=%d(%d) maxJ0=%d "
                             "cen=(%.3f,%.3f,%.3f) AABB=(%.3f,%.3f,%.3f)..(%.3f,%.3f,%.3f) j0hist{%s}\n",
                             sidx, gpuVerts.size(), domJ, domN, maxJ, cen[0], cen[1], cen[2], smn[0], smn[1], smn[2],
                             smx[0], smx[1], smx[2], jl);
            }
            if (doHeadCen) {
                size_t sidx = static_cast<size_t>(&rs - &m_surfaces[0]);
                float smn[3] = {1e9f, 1e9f, 1e9f}, smx[3] = {-1e9f, -1e9f, -1e9f}, cen[3] = {0, 0, 0};
                for (auto& gv : gpuVerts) {
                    const float p[3] = {gv.px, gv.py, gv.pz};
                    for (int k = 0; k < 3; k++) {
                        if (p[k] < smn[k])
                            smn[k] = p[k];
                        if (p[k] > smx[k])
                            smx[k] = p[k];
                        cen[k] += p[k];
                    }
                }
                if (!gpuVerts.empty())
                    for (int k = 0; k < 3; k++)
                        cen[k] = ::vu0::ps2_div(cen[k], static_cast<float>(gpuVerts.size()));
                int histo[64] = {0};
                for (auto& sv : rs.srcVerts) {
                    int j0 = sv.joints[0];
                    if (j0 >= 0 && j0 < 64)
                        histo[j0]++;
                }
                int domJ = -1, domN = 0;
                for (int j = 0; j < 64; j++)
                    if (histo[j] > domN) {
                        domN = histo[j];
                        domJ = j;
                    }
                const float* dm = (domJ >= 0 && domJ < maxBones) ? (mats + domJ * 16) : mats;
                std::fprintf(stderr,
                             "[headcen] surf#%2zu v=%4zu domJ=%2d(%d) cen=(%.4f,%.4f,%.4f) "
                             "bbox=(%.4f,%.4f,%.4f)..(%.4f,%.4f,%.4f) domR3=(%.4f,%.4f,%.4f) domR0=(%.3f,%.3f,%.3f)\n",
                             sidx, gpuVerts.size(), domJ, domN, cen[0], cen[1], cen[2], smn[0], smn[1], smn[2], smx[0],
                             smx[1], smx[2], dm[12], dm[13], dm[14], dm[0], dm[1], dm[2]);
            }
            if (rs.eyeGlow && !gpuVerts.empty()) {
                if (rs.eyeCluster.size() != rs.srcVerts.size())
                    eyeClusterize(rs);
                if (rs.eyeCen.size() <= slotIx)
                    rs.eyeCen.resize(slotIx + 1);
                static_assert(sizeof(GpuVertex) % sizeof(float) == 0);
                eyeCentres(rs, &gpuVerts[0].px, sizeof(GpuVertex) / sizeof(float), rs.eyeCen[slotIx]);
            }
            if (bgfx::isValid(rs.vbh2)) {
                if (rs.pass2Skin.size() <= slotIx)
                    rs.pass2Skin.resize(slotIx + 1);
                std::vector<GpuVertex>& p2 = m_pass2Scratch;
                p2.assign(gpuVerts.begin(), gpuVerts.end());
                for (size_t i = 0; i < p2.size(); ++i) {
                    p2[i].u = rs.srcVerts[i].u2;
                    p2[i].v = rs.srcVerts[i].v2;
                }
                const uint8_t* b = reinterpret_cast<const uint8_t*>(p2.data());
                rs.pass2Skin[slotIx].assign(b, b + p2.size() * sizeof(GpuVertex));
            }
            if (skinDumpFile()) {
                dumpDigest = skinDigest(dumpDigest, gpuVerts.data(), gpuVerts.size() * sizeof(GpuVertex));
                if (env)
                    dumpDigest = skinDigest(dumpDigest, env->data(), env->size() * sizeof(float));
                if (bgfx::isValid(rs.vbh2))
                    dumpDigest = skinDigest(dumpDigest, rs.pass2Skin[slotIx].data(), rs.pass2Skin[slotIx].size());
            }
            const bgfx::Memory* mem =
                bgfx::makeRef(gpuVerts.data(), static_cast<uint32_t>(gpuVerts.size() * sizeof(GpuVertex)),
                              &releaseSkinUpload, upload);
            if (skinSlot > 0) {
                const size_t k = static_cast<size_t>(skinSlot - 1);
                if (rs.dvbhInst.size() <= k)
                    rs.dvbhInst.resize(k + 1, bgfx::DynamicVertexBufferHandle{BGFX_INVALID_HANDLE});
                if (!bgfx::isValid(rs.dvbhInst[k]))
                    rs.dvbhInst[k] = bgfx::createDynamicVertexBuffer(mem, m_layout);
                else
                    bgfx::update(rs.dvbhInst[k], 0, mem);
            } else if (!bgfx::isValid(rs.dvbh)) {
                rs.dvbh = bgfx::createDynamicVertexBuffer(mem, m_layout);
            } else {
                bgfx::update(rs.dvbh, 0, mem);
            }
            if (::kernel::platform::furLayers() > 0 && furCandidate(rs)) {
                if (rs.furSkin.size() <= slotIx)
                    rs.furSkin.resize(slotIx + 1);
                rs.furSkin[slotIx].assign(gpuVerts.begin(), gpuVerts.end());
            }
            if (keepSkinTick) {
                if (rs.skinTick.size() <= slotIx)
                    rs.skinTick.resize(slotIx + 1);
                rs.skinTick[slotIx].assign(gpuVerts.begin(), gpuVerts.end());
            } else if (slotIx < rs.skinTick.size()) {
                rs.skinTick[slotIx].clear();
            }
        }
        if (doHeadSurf)
            s_headSurfDone = true;
        if (hasBounds)
            for (int k = 0; k < 3; k++) {
                m_min[k] = bMin[k];
                m_max[k] = bMax[k];
            }
        m_hasBounds = hasBounds;
        m_slotInputs[slotIx].swap(m_inputScratch);
        m_paletteBones = accepted;
        if (skinDumpFile()) {
            dumpDigest = skinDigest(dumpDigest, m_min, sizeof(m_min));
            dumpDigest = skinDigest(dumpDigest, m_max, sizeof(m_max));
            skinDumpLine(paletteKey, skinSlot, accepted, dumpDigest ^ m_hasBounds);
        }
        return accepted;
    }
    // AOM_SKIN_DUMP=<file>: one line per applyWorldPalette call (palette address, slot, bones, a digest of the
    // vertices, env copies and bounds it wrote; 0 when the slot's inputs were unchanged), for A/B equality.
    static std::FILE* skinDumpFile() {
        static std::FILE* const s_f = [] {
            const char* p = std::getenv("AOM_SKIN_DUMP");
            return p ? std::fopen(p, "w") : nullptr;
        }();
        return s_f;
    }
    static uint64_t skinDigest(uint64_t h, const void* p, size_t n) {
        const uint8_t* b = static_cast<const uint8_t*>(p);
        for (size_t i = 0; i < n; ++i)
            h = (h ^ b[i]) * 0x100000001B3ull;
        return h;
    }
    static void skinDumpLine(uint32_t key, int slot, int bones, uint64_t digest) {
        if (std::FILE* f = skinDumpFile()) {
            std::fprintf(f, "%08x %d %d %016llx\n", key, slot, bones, static_cast<unsigned long long>(digest));
            std::fflush(f);
        }
    }
    size_t surfaceCount() const { return m_surfaces.size(); }
    // False when a bgfx create returned BGFX_INVALID_HANDLE (handle pool exhausted).
    bool handlesValid() const {
        for (auto& rs : m_surfaces) {
            if (!bgfx::isValid(rs.ibh))
                return false;
            if (!bgfx::isValid(rs.vbh) && !bgfx::isValid(rs.dvbh))
                return false;
        }
        return true;
    }
    uint32_t totalIndexCount() const {
        uint32_t n = 0;
        for (auto& rs : m_surfaces)
            n += rs.indexCount;
        return n;
    }
    uint32_t totalVertexCount() const { return m_diagVertexCount; }
    uint32_t lastSubmitCount() const { return m_lastSubmitCount; }
    uint32_t surfaceRecordIndex(size_t i) const { return m_surfaces[i].surfaceIndex; }
    int32_t surfaceLodLevel(size_t i) const { return m_surfaces[i].lod; }
    // GS FGE of the surface's strips; a surface with no tag keeps fog on.
    void surfaceLod(size_t i, float out[4]) const {
        ::kernel::GsVramBackend::lodParams(ntolive::tex1K(m_surfaces[i].gsTex1, m_surfaces[i].nto), out);
        texenh::shiftLod(out, shiftOf(m_surfaces[i].live, m_surfaces[i].lodShift));
        texenh::packLod(shownOf(m_surfaces[i].live, m_surfaces[i].texh), out);
        texenh::upscaleLod(shownOf(m_surfaces[i].live, m_surfaces[i].texh), out);
        texenh::genMipsLod(m_surfaces[i].gsTex1, m_surfaces[i].gsTest, out);
    }
    void surfaceLod2(size_t i, float out[4]) const {
        ::kernel::GsVramBackend::lodParams(ntolive::tex1K(m_surfaces[i].gsTex1_2, m_surfaces[i].nto2), out);
        texenh::shiftLod(out, shiftOf(m_surfaces[i].live2, m_surfaces[i].lodShift2));
        texenh::packLod(shownOf(m_surfaces[i].live2, m_surfaces[i].texh2), out);
        texenh::upscaleLod(shownOf(m_surfaces[i].live2, m_surfaces[i].texh2), out);
        texenh::genMipsLod(m_surfaces[i].gsTex1_2, m_surfaces[i].gsTest2, out);
    }
    static std::vector<uint8_t> ntoTextureChain(const NtoTexture& t) {
        if (!t.alphaHi.empty())
            return ntohalf::levels(t, rgba8Chain(t));
        if ((t.levels <= 1 || t.mips.empty()) && texenh::genMipsOn())
            return texenh::genChain(t.rgba, t.width, t.height);
        return rgba8Chain(t);
    }
    // True when `chain` holds levels below level 0 (the NTO's own, or gen_mips's).
    static bool chainHasMips(const NtoTexture& t, size_t chainBytes) {
        return chainBytes > static_cast<size_t>(t.width) * t.height * (t.alphaHi.empty() ? 4u : 8u);
    }
    static std::vector<uint8_t> rgba8Chain(const NtoTexture& t) {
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
    // AOM_LIVE_TEX_DEFER (=0 off): a palettized texture whose upscale or pack replacement is shown is created without
    // its levels. Only a CLUT change makes `shown` the texture itself again (refreshLive), and it writes them first.
    static bool liveTexDeferOn() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_LIVE_TEX_DEFER");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    static bgfx::TextureHandle createUnwrittenTexture(const NtoTexture& t, size_t chainBytes) {
        const bool half = !t.alphaHi.empty();
        const bgfx::TextureHandle th = bgfx::createTexture2D(
            static_cast<uint16_t>(t.width), static_cast<uint16_t>(t.height), chainHasMips(t, chainBytes), 1,
            half ? bgfx::TextureFormat::RGBA16F : bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_NONE, nullptr);
        if (half && bgfx::isValid(th))
            ntohalf::handles().insert(th.idx);
        return th;
    }
    // A palettized texture is created mutable, so a CLUT the game animates can replace its levels.
    // As below, with bgfx reading `chain` in place until it releases it, instead of a copy.
    static bgfx::TextureHandle createNtoTexture(const NtoTexture& t, std::vector<uint8_t>&& chain) {
        using Ref = std::shared_ptr<std::vector<uint8_t>>;
        const Ref c = std::make_shared<std::vector<uint8_t>>(std::move(chain));
        const uint16_t w = static_cast<uint16_t>(t.width), h = static_cast<uint16_t>(t.height);
        const bool mips = chainHasMips(t, c->size());
        const bool half = !t.alphaHi.empty();
        const bgfx::TextureFormat::Enum fmt = half ? bgfx::TextureFormat::RGBA16F : bgfx::TextureFormat::RGBA8;
        bgfx::TextureHandle th;
        if (!ntolive::clutBytes(t.psm)) {
            th = bgfx::createTexture2D(w, h, mips, 1, fmt, BGFX_SAMPLER_NONE,
                                       bgfx::makeRef(
                                           c->data(), static_cast<uint32_t>(c->size()),
                                           [](void*, void* ref) { delete static_cast<Ref*>(ref); }, new Ref(c)));
        } else {
            th = bgfx::createTexture2D(w, h, mips, 1, fmt, BGFX_SAMPLER_NONE, nullptr);
            if (bgfx::isValid(th))
                uploadChainShared(th, w, h, mips, c, half ? 8u : 4u);
        }
        if (half && bgfx::isValid(th))
            ntohalf::handles().insert(th.idx);
        return th;
    }
    static bgfx::TextureHandle createNtoTexture(const NtoTexture& t, const std::vector<uint8_t>& chain) {
        const uint16_t w = static_cast<uint16_t>(t.width), h = static_cast<uint16_t>(t.height);
        const bool mips = chainHasMips(t, chain.size());
        const bool half = !t.alphaHi.empty();
        const bgfx::TextureFormat::Enum fmt = half ? bgfx::TextureFormat::RGBA16F : bgfx::TextureFormat::RGBA8;
        bgfx::TextureHandle th;
        if (!ntolive::clutBytes(t.psm)) {
            th = bgfx::createTexture2D(w, h, mips, 1, fmt, BGFX_SAMPLER_NONE,
                                       bgfx::copy(chain.data(), static_cast<uint32_t>(chain.size())));
        } else {
            th = bgfx::createTexture2D(w, h, mips, 1, fmt, BGFX_SAMPLER_NONE, nullptr);
            if (bgfx::isValid(th))
                uploadChain(th, w, h, mips, chain, half ? 8u : 4u);
        }
        if (half && bgfx::isValid(th))
            ntohalf::handles().insert(th.idx);
        return th;
    }
    // AOM_MESH_SHARED_TEXTURES (=0 off): models whose textures decode to the same levels draw one GPU texture instead
    // of one each. A model whose CLUT gives a texture other levels leaves it first (leaveSharedTexture). Main thread,
    // but for the hash.
    static bool sharedTexturesOn() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_MESH_SHARED_TEXTURES");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    struct SharedTexKey {
        XXH128_hash_t hash;
        size_t bytes;
        uint32_t w, h;
        bool half;
        bool operator==(const SharedTexKey& o) const {
            return XXH128_isEqual(hash, o.hash) && bytes == o.bytes && w == o.w && h == o.h && half == o.half;
        }
    };
    struct SharedTexKeyHash {
        size_t operator()(const SharedTexKey& k) const { return static_cast<size_t>(k.hash.low64); }
    };
    struct SharedTex {
        SharedTexKey key;
        uint32_t refs;
    };
    static std::unordered_map<SharedTexKey, bgfx::TextureHandle, SharedTexKeyHash>& sharedTexByKey() {
        static std::unordered_map<SharedTexKey, bgfx::TextureHandle, SharedTexKeyHash> s;
        return s;
    }
    static std::unordered_map<uint16_t, SharedTex>& sharedTexByHandle() {
        static std::unordered_map<uint16_t, SharedTex> s;
        return s;
    }
    std::vector<uint16_t> m_sharedTex;  // the shared textures the model holds, one entry a reference
    // `out` as the texture of p.texChain[t]: another model's with the same levels, or a new one (true).
    bool shareTexture(Prepared& p, uint32_t t, bgfx::TextureHandle& out) {
        const NtoTexture& d = p.decoded[t];
        const SharedTexKey key{p.texHash[t], p.texChain[t].size(), d.width, d.height, !d.alphaHi.empty()};
        const auto it = sharedTexByKey().find(key);
        if (it != sharedTexByKey().end()) {
            out = it->second;
            ++sharedTexByHandle()[out.idx].refs;
            m_sharedTex.push_back(out.idx);
            backgroundAssetJobs().post([c = std::move(p.texChain[t])] {});
            return false;
        }
        out = createNtoTexture(d, std::move(p.texChain[t]));
        if (bgfx::isValid(out)) {
            sharedTexByKey()[key] = out;
            sharedTexByHandle()[out.idx] = SharedTex{key, 1};
            m_sharedTex.push_back(out.idx);
        }
        return true;
    }
    static void dropSharedTexture(uint16_t idx) {
        const auto it = sharedTexByHandle().find(idx);
        if (it == sharedTexByHandle().end() || --it->second.refs != 0)
            return;
        sharedTexByKey().erase(it->second.key);
        sharedTexByHandle().erase(it);
        const bgfx::TextureHandle h{idx};
        unregisterLoadedTexture(h);
        ntohalf::forget(h);
        bgfx::destroy(h);
    }
    // uploadChain without a copy per upload: each level references `chain` until bgfx has run it.
    static void uploadChainShared(bgfx::TextureHandle th, uint32_t w, uint32_t h, bool mips,
                                  const std::shared_ptr<std::vector<uint8_t>>& chain, uint32_t bpp = 4) {
        using Ref = std::shared_ptr<std::vector<uint8_t>>;
        size_t at = 0;
        for (uint8_t m = 0;; ++m) {
            const size_t bytes = static_cast<size_t>(w) * h * bpp;
            if (at + bytes > chain->size())
                break;
            bgfx::updateTexture2D(th, 0, m, 0, 0, static_cast<uint16_t>(w), static_cast<uint16_t>(h),
                                  bgfx::makeRef(
                                      chain->data() + at, static_cast<uint32_t>(bytes),
                                      [](void*, void* ref) { delete static_cast<Ref*>(ref); }, new Ref(chain)));
            at += bytes;
            if (!mips || (w == 1 && h == 1))
                break;
            w = std::max(1u, w / 2);
            h = std::max(1u, h / 2);
        }
    }
    static void uploadChain(bgfx::TextureHandle th, uint32_t w, uint32_t h, bool mips,
                            const std::vector<uint8_t>& chain, uint32_t bpp = 4) {
        size_t at = 0;
        for (uint8_t m = 0;; ++m) {
            const size_t bytes = static_cast<size_t>(w) * h * bpp;
            if (at + bytes > chain.size())
                break;
            bgfx::updateTexture2D(th, 0, m, 0, 0, static_cast<uint16_t>(w), static_cast<uint16_t>(h),
                                  bgfx::copy(chain.data() + at, static_cast<uint32_t>(bytes)));
            at += bytes;
            if (!mips || (w == 1 && h == 1))
                break;
            w = std::max(1u, w / 2);
            h = std::max(1u, h / 2);
        }
    }
    bool surfaceFogEnable(size_t i) const {
        const uint16_t p = m_surfaces[i].gsPrim;
        return p == 0xFFFF || (p & ::kernel::gsp1::PRIM_FGE) != 0;
    }
    // FGE of the context-2 pass; a strip with no context-2 tag draws it with its one PRIM.
    bool surfaceFogEnable2(size_t i) const {
        const uint16_t p = m_surfaces[i].gsPrim2 != 0xFFFF ? m_surfaces[i].gsPrim2 : m_surfaces[i].gsPrim;
        return p == 0xFFFF || (p & ::kernel::gsp1::PRIM_FGE) != 0;
    }
    int32_t dbgTag = 0;  // meshResource id (set by GsMeshBackend::acquire) — diagnostics only

    // GsMeshBackend::submitLayered brackets its replay with these; no game code runs inside it, so
    // PS2 memory is constant there and one decode of an NTO2 and CLUT serves every mesh that draws it.
    static void beginLiveReplay() { liveReplayGen() += liveReplayGen() & 1 ? 2 : 1; }

    // The host texture of a cloak_dress.bin NTO, made on first use and kept to shutdown.
    static bgfx::TextureHandle dressTexture(const uint8_t* nto, size_t size) {
        auto& m = dressTextures();
        const auto it = m.find(nto);
        if (it != m.end())
            return it->second;
        NtoTexture tex;
        bgfx::TextureHandle h = BGFX_INVALID_HANDLE;
        if (loadNto(nto, size, tex) && tex.width > 0)
            h = createNtoTexture(tex, ntoTextureChain(tex));
        m[nto] = h;
        return h;
    }
    // A changed copy of a texture, made on first use for `key` and kept to shutdown.
    template <class Change>
    static bgfx::TextureHandle recolouredTexture(const std::string& key, const uint8_t* nto, size_t size,
                                                 const uint8_t* clut, Change change) {
        auto& m = recolouredTextures();
        const auto it = m.find(key);
        if (it != m.end())
            return it->second;
        NtoTexture tex;
        bgfx::TextureHandle h = BGFX_INVALID_HANDLE;
        if (loadNto(nto, size, tex, clut) && tex.width > 0) {
            change(tex);
            h = createNtoTexture(tex, ntoTextureChain(tex));
        }
        m[key] = h;
        return h;
    }
    static void destroyDressTextures() {
        for (const auto& kv : recolouredTextures())
            if (bgfx::isValid(kv.second))
                bgfx::destroy(kv.second);
        recolouredTextures().clear();
        for (const auto& kv : dressTextures())
            if (bgfx::isValid(kv.second))
                bgfx::destroy(kv.second);
        dressTextures().clear();
    }
    // GsMeshBackend::shutdown, after the models: the CLUT variants' textures go while bgfx is up.
    static void releaseLiveTextures() {
        for (auto& kv : liveDecodes()) {
            kv.second.gpu.reset();
            kv.second.cur.reset();
            for (LiveVariant& v : kv.second.variants)
                v.gpu.reset();
        }
    }
    // lod_crossfade: the CLUT variant textures surface `index` draws (LiveTex::var of its two passes), for a ghost to
    // hold while it fades so the variant cap cannot free them. The ghost draws through shownOf, as the model did.
    void liveVarHolds(size_t index, std::shared_ptr<const void>& pass1, std::shared_ptr<const void>& pass2) const {
        if (index >= m_surfaces.size())
            return;
        const RenderSurface& rs = m_surfaces[index];
        const auto var = [this](int32_t live) -> std::shared_ptr<const void> {
            if (live < 0 || static_cast<size_t>(live) >= m_live.size())
                return nullptr;
            return m_live[static_cast<size_t>(live)].var;
        };
        pass1 = var(rs.live);
        pass2 = var(rs.live2);
    }
    static void endLiveReplay() { liveReplayGen() += liveReplayGen() & 1 ? 1 : 2; }

private:
    std::vector<RenderSurface> m_surfaces;
    // One CLUT variant's levels on the GPU, shared by every LiveTex that shows that CLUT (AOM_LIVE_CLUT_TEXTURES), or
    // a decode's levels (LiveDecode::cur, AOM_LIVE_CLUT_SHARED: rewritten, not counted against the variants' cap).
    struct LiveGpuTex {
        bgfx::TextureHandle h = BGFX_INVALID_HANDLE;
        size_t bytes = 0;
        uint64_t serial = 0;  // LiveDecode::serial of the levels a decode's texture holds; 0 for a variant's
        bool counted = true;
        LiveGpuTex(bgfx::TextureHandle th, size_t n, bool count = true) : h(th), bytes(n), counted(count) {
            if (counted) {
                liveGpuBytes() += n;
                ++liveGpuCount();
            }
        }
        LiveGpuTex(const LiveGpuTex&) = delete;
        LiveGpuTex& operator=(const LiveGpuTex&) = delete;
        ~LiveGpuTex() {
            bgfx::destroy(h);
            if (counted) {
                liveGpuBytes() -= bytes;
                --liveGpuCount();
            }
        }
    };
    static size_t& liveGpuBytes() {
        static size_t s = 0;
        return s;
    }
    static size_t& liveGpuCount() {
        static size_t s = 0;
        return s;
    }
    // A palettized texture of the model and the CLUT its host levels were decoded with.
    struct LiveTex {
        bgfx::TextureHandle h;
        uint32_t nto, ntoSize;
        std::vector<uint8_t> clut;
        uint32_t w, hgt;
        bgfx::TextureHandle shown;  // h, or the texture-pack replacement or upscale for this CLUT
        float shift;                // RenderSurface::lodShift of `shown`
        bool half;                  // RGBA16F (ntohalf::levels)
        uint8_t edges = 0;          // Prepared::texEdges
        bool unwritten = false;     // h holds no levels yet (AOM_LIVE_TEX_DEFER): `shown` is drawn
        texenh::Pending wait;       // an upscale for `clut` still being made
        // chainAtMin of the levels h holds, and of those `shown` was made from (-1: a pack's, or unknown).
        int16_t atMin = -1, shownAtMin = -1;
        // The current CLUT's variant texture, drawn where `shown` is h: h then holds an earlier CLUT's levels.
        std::shared_ptr<LiveGpuTex> var;
        // var is a decode's texture (AOM_LIVE_CLUT_SHARED): the levels of `clut` are `levels`, which it held at serial
        // varSerial. Kept so h can take them should var move on before this texture decodes again (liveOwnLevels).
        std::shared_ptr<std::vector<uint8_t>> levels;
        uint64_t varSerial = 0;
    };
    std::vector<LiveTex> m_live;
    bgfx::TextureHandle shownOf(int32_t live, bgfx::TextureHandle own) const {
        if (live < 0 || static_cast<size_t>(live) >= m_live.size())
            return own;
        const LiveTex& L = m_live[static_cast<size_t>(live)];
        return L.var && L.shown.idx == L.h.idx ? L.var->h : L.shown;
    }
    float shiftOf(int32_t live, float own) const {
        return live >= 0 && static_cast<size_t>(live) < m_live.size() ? m_live[static_cast<size_t>(live)].shift : own;
    }

    // The levels an animated palette's CLUT was decoded to, kept for the next time the palette comes back to
    // that CLUT (AOM_LIVE_CLUT_CACHE): a cycling palette repeats a few dozen CLUTs.
    struct LiveVariant {
        std::vector<uint8_t> live;                    // the CLUT bytes as read from rec+0x0C (the lookup key)
        std::vector<uint8_t> clut;                    // NtoTexture::clut of the decode
        std::shared_ptr<std::vector<uint8_t>> chain;  // never written once made
        uint32_t w = 0, h = 0;
        bool mips = false, half = false, genMips = false;
        int16_t atMin = -1;  // chainAtMin of `chain`
        texpack::Key key;
        uint64_t lastUse = 0;             // liveClock()
        std::shared_ptr<LiveGpuTex> gpu;  // `chain` uploaded once (liveVariantTexture)
        size_t bytes() const { return chain->size() + live.size() + clut.size(); }
    };
    // The decode of a palettized NTO2 (address, size) shared by every ModelRenderer: its index levels,
    // and the levels last built with `clut` in replay `gen`.
    struct LiveDecode {
        NtoIndexCache idx;
        uint64_t gen = 0, lastUse = 0;
        std::vector<uint8_t> clut;
        std::shared_ptr<std::vector<uint8_t>> chain;  // also held by every upload bgfx has not run yet
        uint32_t w = 0, h = 0;
        bool mips = false, half = false;
        int16_t atMin = -1;  // chainAtMin of `chain`
        texpack::Key key;    // texture-pack key of the levels (texenh::active() only)
        std::vector<LiveVariant> variants;
        uint64_t texKey = 0;  // key.tex of the current indices (with the variants only)
        bool texKeyed = false;
        std::shared_ptr<LiveGpuTex> gpu;  // the texture of the variant `chain` came from, if it has one
        uint64_t serial = 0;              // a new one each time `chain` takes other levels (liveSerial)
        std::shared_ptr<LiveGpuTex> cur;  // AOM_LIVE_CLUT_SHARED: `chain` uploaded once for every model
        uint32_t curW = 0, curH = 0;
    };
    static constexpr size_t kLiveDecodeCap = 64;
    // AOM_LIVE_CLUT_CACHE=0: every CLUT change decodes again. AOM_LIVE_CLUT_CACHE_MB: the variants' size cap
    // (64 MB; the shrine's palettes hold about 50 MB of variants).
    static bool liveClutCacheOn() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_LIVE_CLUT_CACHE");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    static size_t liveClutCacheCap() {
        static const size_t s_cap = [] {
            const char* v = std::getenv("AOM_LIVE_CLUT_CACHE_MB");
            const int mb = v ? std::atoi(v) : 0;
            return static_cast<size_t>(mb > 0 ? mb : 64) << 20;
        }();
        return s_cap;
    }
    static size_t& liveVariantBytes() {
        static size_t s = 0;
        return s;
    }
    // AOM_LIVE_CLUT_TEXTURES=0: every CLUT change uploads the levels into each model's own texture. On (default) a
    // kept variant's levels go to a texture of their own the first time a model comes back to that CLUT, under the
    // same byte cap, and it draws that texture: the shrine's cycling palettes re-uploaded about 27 MB every second
    // frame. A CLUT seen once (a fade's step) uploads into the model's own texture and makes none.
    static bool liveClutTexturesOn() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_LIVE_CLUT_TEXTURES");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    static constexpr size_t kLiveGpuCap = 512;
    static std::shared_ptr<LiveGpuTex> liveVariantTexture(LiveVariant& v) {
        if (!v.gpu && liveClutTexturesOn() && !v.half && v.chain && liveGpuCount() < kLiveGpuCap &&
            liveGpuBytes() + v.chain->size() <= liveClutCacheCap()) {
            const bgfx::TextureHandle h =
                bgfx::createTexture2D(static_cast<uint16_t>(v.w), static_cast<uint16_t>(v.h), v.mips, 1,
                                      bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_NONE, nullptr);
            if (bgfx::isValid(h)) {
                uploadChainShared(h, v.w, v.h, v.mips, v.chain, 4u);
                v.gpu = std::make_shared<LiveGpuTex>(h, v.chain->size());
            }
        }
        return v.gpu;
    }
    // AOM_LIVE_CLUT_SHARED (=0 off): levels decoded for a CLUT that has no variant texture go once into a texture of
    // the decode's, which every model drawing that NTO2 draws in that replay, instead of once into each model's own
    // texture: at the D1 canyon junction one terrain texture went into up to 24 chips' textures, 9 levels each.
    // Inside a replay only (PS2 memory constant), and not with coop_split_render full (two replays a bgfx frame).
    static bool liveClutSharedOn() {
        static const bool s_on = [] {
            const char* v = std::getenv("AOM_LIVE_CLUT_SHARED");
            return !(v && v[0] == '0');
        }();
        return s_on;
    }
    static uint64_t liveSerial() {
        static uint64_t s = 0;
        return ++s;
    }
    // d.cur holding d.chain; false when it cannot be made.
    static bool liveDecodeTexture(LiveDecode& d) {
        if (d.cur && (d.cur->bytes != d.chain->size() || d.curW != d.w || d.curH != d.h))
            d.cur.reset();
        if (!d.cur) {
            const bgfx::TextureHandle h =
                bgfx::createTexture2D(static_cast<uint16_t>(d.w), static_cast<uint16_t>(d.h), d.mips, 1,
                                      bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_NONE, nullptr);
            if (!bgfx::isValid(h))
                return false;
            d.cur = std::make_shared<LiveGpuTex>(h, d.chain->size(), false);
            d.curW = d.w;
            d.curH = d.h;
        }
        if (d.cur->serial != d.serial) {
            uploadChainShared(d.cur->h, d.w, d.h, d.mips, d.chain, 4u);
            d.cur->serial = d.serial;
        }
        return true;
    }
    // Before L.h takes other levels: the model's alone, it is no longer shared; else L takes a texture of its own.
    // False when that cannot be made (L keeps what it draws).
    bool leaveSharedTexture(LiveTex& L, bool mips) {
        const auto held = std::find(m_sharedTex.begin(), m_sharedTex.end(), L.h.idx);
        if (held == m_sharedTex.end())
            return true;
        const bgfx::TextureHandle old = L.h;
        const auto it = sharedTexByHandle().find(old.idx);
        if (it->second.refs == 1) {
            sharedTexByKey().erase(it->second.key);
            sharedTexByHandle().erase(it);
            m_sharedTex.erase(held);
            return true;
        }
        const bgfx::TextureHandle h = bgfx::createTexture2D(
            static_cast<uint16_t>(L.w), static_cast<uint16_t>(L.hgt), mips, 1,
            L.half ? bgfx::TextureFormat::RGBA16F : bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_NONE, nullptr);
        if (!bgfx::isValid(h))
            return false;
        if (L.half)
            ntohalf::handles().insert(h.idx);
        const int32_t i = static_cast<int32_t>(&L - m_live.data());
        for (RenderSurface& rs : m_surfaces) {
            if (rs.live == i)
                rs.texh = h;
            if (rs.live2 == i)
                rs.texh2 = h;
        }
        if (L.shown.idx == old.idx)
            L.shown = h;
        L.h = h;
        m_sharedTex.erase(held);
        dropSharedTexture(old.idx);
        return true;
    }
    // L leaves a decode's texture that took other levels since L drew it: L's own texture takes L's levels, which
    // is what it would hold had the decode's texture not been used.
    void liveOwnLevels(LiveTex& L) {
        if (!L.var || L.var->serial == 0 || L.var->serial == L.varSerial || !L.levels)
            return;
        const bool mips = L.levels->size() > static_cast<size_t>(L.w) * L.hgt * 4u;
        if (!leaveSharedTexture(L, mips))
            return;
        uploadChainShared(L.h, L.w, L.hgt, mips, L.levels, 4u);
        L.unwritten = false;
        L.var.reset();
        L.levels.reset();
    }
    // Two a frame (begin/endLiveReplay); a variant unused for kLiveVariantAge goes first when the cap is reached.
    static uint64_t liveClock() { return liveReplayGen(); }
    static constexpr uint64_t kLiveVariantAge = 1200;
    static void dropVariants(LiveDecode& d) {
        for (const LiveVariant& v : d.variants)
            liveVariantBytes() -= v.bytes();
        d.variants.clear();
        d.texKeyed = false;
    }
    // Keeps d's decode as a variant for `live` when it fits under the cap (after the stale variants go);
    // returns its index, or -1.
    static int keepVariant(LiveDecode& d, const uint8_t* live, size_t n) {
        LiveVariant v;
        v.live.assign(live, live + n);
        v.clut = d.clut;
        v.chain = d.chain;
        v.w = d.w;
        v.h = d.h;
        v.mips = d.mips;
        v.half = d.half;
        v.atMin = d.atMin;
        v.genMips = texenh::genMipsOn();
        v.lastUse = liveClock();
        const size_t bytes = v.bytes();
        if (liveVariantBytes() + bytes > liveClutCacheCap()) {
            for (auto& kv : liveDecodes()) {
                auto& vs = kv.second.variants;
                for (size_t k = vs.size(); k-- > 0;)
                    if (vs[k].lastUse + kLiveVariantAge < v.lastUse) {
                        liveVariantBytes() -= vs[k].bytes();
                        vs.erase(vs.begin() + static_cast<std::ptrdiff_t>(k));
                    }
            }
            if (liveVariantBytes() + bytes > liveClutCacheCap())
                return -1;
        }
        liveVariantBytes() += bytes;
        d.variants.push_back(std::move(v));
        return static_cast<int>(d.variants.size()) - 1;
    }
    static std::unordered_map<uint64_t, LiveDecode>& liveDecodes() {
        static std::unordered_map<uint64_t, LiveDecode> s;
        return s;
    }
    static std::unordered_map<std::string, bgfx::TextureHandle>& recolouredTextures() {
        static std::unordered_map<std::string, bgfx::TextureHandle> m;
        return m;
    }
    static std::unordered_map<const uint8_t*, bgfx::TextureHandle>& dressTextures() {
        static std::unordered_map<const uint8_t*, bgfx::TextureHandle> s;
        return s;
    }
    static uint64_t& liveReplayGen() {
        static uint64_t s = 0;
        return s;
    }

    // Re-decode a texture when the CLUT texTransResolve would upload (rec+0x0C) is not the one its
    // host levels hold.
    void refreshLive(int32_t i) {
        if (i < 0 || static_cast<size_t>(i) >= m_live.size())
            return;
        AOM_HOST_PROF(LiveTex);
        LiveTex& L = m_live[static_cast<size_t>(i)];
        const uint8_t* live = ntolive::clut(L.nto, L.clut.size());
        if (!live || std::memcmp(live, L.clut.data(), L.clut.size()) == 0) {
            liveOwnLevels(L);
            if (L.wait.upKeyed)
                showLive(L, texenh::choose(L.wait, BGFX_SAMPLER_NONE));
            return;
        }
        if (!L.ntoSize || !::kernel::ps2mem::isMapped(L.nto, L.ntoSize)) {
            liveOwnLevels(L);
            return;
        }
        auto& decodes = liveDecodes();
        static uint64_t s_useClock = 0;
        const uint64_t key = static_cast<uint64_t>(L.nto) << 32 | L.ntoSize;
        if (decodes.size() >= kLiveDecodeCap && decodes.find(key) == decodes.end()) {
            auto oldest = decodes.begin();
            for (auto it = decodes.begin(); it != decodes.end(); ++it)
                if (it->second.lastUse < oldest->second.lastUse)
                    oldest = it;
            dropVariants(oldest->second);
            decodes.erase(oldest);
        }
        LiveDecode& d = decodes[key];
        d.lastUse = ++s_useClock;
        const uint64_t gen = liveReplayGen();
        int variant = -1;
        if (!((gen & 1) && d.gen == gen && !d.clut.empty() && std::memcmp(live, d.clut.data(), d.clut.size()) == 0)) {
            const bool cached = liveClutCacheOn();
            if (cached) {
                if (ntoIndicesCurrent(d.idx, ::kernel::ps2mem::ps2ptr<uint8_t>(L.nto))) {
                    const bool genMips = texenh::genMipsOn();
                    for (size_t k = 0; k < d.variants.size(); ++k) {
                        const LiveVariant& v = d.variants[k];
                        if (v.genMips == genMips && v.live.size() == L.clut.size() &&
                            std::memcmp(v.live.data(), live, v.live.size()) == 0) {
                            variant = static_cast<int>(k);
                            break;
                        }
                    }
                } else {
                    dropVariants(d);
                }
            }
            if (variant >= 0) {
                LiveVariant& v = d.variants[static_cast<size_t>(variant)];
                v.lastUse = liveClock();
                d.gen = gen;
                d.clut = v.clut;
                d.w = v.w;
                d.h = v.h;
                d.half = v.half;
                d.chain = v.chain;
                d.serial = liveSerial();
                d.mips = v.mips;
                d.atMin = v.atMin;
                d.key = v.key;
                d.gpu = liveVariantTexture(v);
            } else {
                NtoTexture tex;
                d.gen = 0;
                d.gpu.reset();
                if (!loadNto(::kernel::ps2mem::ps2ptr<uint8_t>(L.nto), L.ntoSize, tex, live, &d.idx)) {
                    liveOwnLevels(L);
                    return;
                }
                d.gen = gen;
                d.clut = tex.clut;
                d.w = tex.width;
                d.h = tex.height;
                d.half = !tex.alphaHi.empty();
                if (!d.chain || d.chain.use_count() > 1)
                    d.chain = std::make_shared<std::vector<uint8_t>>();
                *d.chain = ntoTextureChain(tex);
                d.serial = liveSerial();
                d.mips = chainHasMips(tex, d.chain->size());
                d.atMin = d.half ? int16_t{-1} : chainAtMin(*d.chain);
                d.key = texpack::Key{};
                if (cached)
                    variant = keepVariant(d, live, L.clut.size());
            }
        }
        // Keyed here, not at the decode: a pack switched on keeps the decodes made without one.
        texpack::NtoBase n;
        if (texenh::active() && !d.key.bits && !d.idx.levels.empty() &&
            texpack::ntoBase(::kernel::ps2mem::ps2ptr<uint8_t>(L.nto), L.ntoSize, n)) {
            if (!d.texKeyed || !liveClutCacheOn())
                d.texKey = texpack::texelHashIndices(n.psm, d.w, d.h, d.idx.levels[0].idx.data());
            d.texKeyed = liveClutCacheOn();
            d.key.tex = d.texKey;
            d.key.clut = texpack::clutHash(n.psm, d.clut.data(), d.clut.size());
            d.key.bits = texpack::keyBits(n);
            if (variant >= 0)
                d.variants[static_cast<size_t>(variant)].key = d.key;
        }
        // Recorded though not applied: the next draws do not look it up again.
        if (d.w != L.w || d.h != L.hgt) {
            liveOwnLevels(L);
            L.clut = d.clut;
            return;
        }
        // d.gpu is RGBA8: an RGBA16F h is first made RGBA8 below, so the surfaces' texHi flags follow.
        const bool shared = d.gpu && !L.half;
        const bool decodeTex = !shared && !d.half && !L.half && (gen & 1) && liveClutSharedOn() &&
                               !::kernel::platform::coop::view().full && liveDecodeTexture(d);
        if (!shared && d.half != L.half) {
            // A CLUT whose alpha crosses 0x80 switches the texture between RGBA8 and RGBA16F.
            const bgfx::TextureHandle old = L.h;
            const bgfx::TextureHandle h = bgfx::createTexture2D(
                static_cast<uint16_t>(d.w), static_cast<uint16_t>(d.h), d.mips, 1,
                d.half ? bgfx::TextureFormat::RGBA16F : bgfx::TextureFormat::RGBA8, BGFX_SAMPLER_NONE, nullptr);
            if (!bgfx::isValid(h)) {
                liveOwnLevels(L);
                return;
            }
            if (d.half)
                ntohalf::handles().insert(h.idx);
            for (RenderSurface& rs : m_surfaces) {
                if (rs.live == i) {
                    rs.texh = h;
                    rs.texHi = d.half;
                }
                if (rs.live2 == i) {
                    rs.texh2 = h;
                    rs.texHi2 = d.half;
                }
            }
            if (L.shown.idx == old.idx)
                L.shown = h;
            L.h = h;
            L.half = d.half;
            const auto held = std::find(m_sharedTex.begin(), m_sharedTex.end(), old.idx);
            if (held != m_sharedTex.end()) {
                m_sharedTex.erase(held);
                dropSharedTexture(old.idx);
            } else {
                unregisterLoadedTexture(old);
                ntohalf::forget(old);
                bgfx::destroy(old);
            }
        }
        L.clut = d.clut;
        if (shared) {
            L.var = d.gpu;
            L.levels.reset();
        } else if (decodeTex) {
            L.var = d.cur;
            L.varSerial = d.serial;
            L.levels = d.chain;
        } else {
            L.var.reset();
            L.levels.reset();
            if (!leaveSharedTexture(L, d.mips))
                return;
            uploadChainShared(L.h, d.w, d.h, d.mips, d.chain, d.half ? 8u : 4u);
            L.unwritten = false;
        }
        L.atMin = d.atMin;
        if (L.shown.idx == L.h.idx)
            L.shownAtMin = L.atMin;
        if (texenh::active() && d.key.bits) {
            const texenh::UpSrc up{d.chain->data(),
                                   d.chain->size(),
                                   d.w,
                                   d.h,
                                   L.edges & 1 ? texture_upscale::Edge::Clamp : texture_upscale::Edge::Repeat,
                                   L.edges & 2 ? texture_upscale::Edge::Clamp : texture_upscale::Edge::Repeat,
                                   false,
                                   false};
            L.wait = texenh::prepareKey(d.key, d.w, d.h, d.half ? nullptr : d.chain->data(),
                                        ::kernel::ps2mem::ps2ptr<uint8_t>(L.nto), L.ntoSize, BGFX_SAMPLER_NONE,
                                        "model-live", d.half ? nullptr : &up);
            const texenh::Choice c = texenh::choose(L.wait, BGFX_SAMPLER_NONE);
            if (L.shown.idx != L.h.idx)
                texenh::release(L.shown);
            L.shown = L.h;
            L.shownAtMin = L.atMin;
            L.shift = 0.0f;
            showLive(L, c);
        }
    }
    // `c` for the CLUT L holds now; while its upscale is made, L keeps drawing its own levels.
    static void showLive(LiveTex& L, const texenh::Choice& c) {
        if (c.wait)
            return;
        L.wait = texenh::Pending{};
        if (!c.valid())
            return;
        if (L.shown.idx != L.h.idx)
            texenh::release(L.shown);
        L.shown = c.h;
        L.shownAtMin = texenh::isUpscale(c.h) ? L.atMin : int16_t{-1};
        L.shift = c.lodShift;
    }

    // u_gsAmp of an fs_modeltex draw (alphaAmp `mode` under ALPHA `alpha`) and the blend of `st` it takes.
    static void applyAmp(int mode, uint64_t alpha, uint64_t& st) {
        static bgfx::UniformHandle u = BGFX_INVALID_HANDLE;
        if (!bgfx::isValid(u))
            u = bgfx::createUniform("u_gsAmp", bgfx::UniformType::Vec4);
        const int A = static_cast<int>(alpha & 3), B = static_cast<int>((alpha >> 2) & 3);
        const int D = static_cast<int>((alpha >> 6) & 3);
        const float v[4] = {static_cast<float>(mode), 0.0f, 0.0f, 0.0f};
        constexpr uint64_t kBlend = BGFX_STATE_BLEND_MASK | BGFX_STATE_BLEND_EQUATION_MASK;
        if (mode == 1) {
            const bool sub = (A == 0) - (B == 0) < 0;
            st = (st & ~kBlend) |
                 BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_ONE,
                                                D == 1 ? BGFX_STATE_BLEND_ONE : BGFX_STATE_BLEND_ZERO,
                                                BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_ZERO) |
                 BGFX_STATE_BLEND_EQUATION_SEPARATE(sub ? BGFX_STATE_BLEND_EQUATION_REVSUB
                                                        : BGFX_STATE_BLEND_EQUATION_ADD,
                                                    BGFX_STATE_BLEND_EQUATION_ADD);
        }
        bgfx::setUniform(u, v);
    }

    // u_vifRow (vs_modellit / vs_modeltex): the STROW row of the surface's texture. Pass 1 takes
    // its S/T lanes; pass 2 samples the second texture, whose halfwords are the row's Z/W lanes.
    // Zero when the strips unpack ST without STMOD 1.
    static void setVifRow(const RenderSurface& rs, bool pass2) {
        static bgfx::UniformHandle u = BGFX_INVALID_HANDLE;
        if (!bgfx::isValid(u))
            u = bgfx::createUniform("u_vifRow", bgfx::UniformType::Vec4);
        float row[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        if (rs.stOffset)
            ntolive::row(pass2 ? rs.nto2 : rs.nto, row[0], row[1]);
        bgfx::setUniform(u, row);
    }
    std::vector<std::vector<uint8_t>> m_slotInputs;  // per skin slot: the input bytes of its last skinning
    std::vector<uint8_t> m_inputScratch;
    // applyWorldPalette's working storage, kept between calls.
    std::vector<uint8_t> m_validScratch;
    std::vector<float> m_camPalScratch;
    std::vector<SkinnedVertex> m_pass2Scratch;
    // The skinned vertices go to bgfx by reference from buffers kept for reuse; bgfx hands each back once it has read
    // it (releaseSkinUpload, on its render thread).
    struct SkinUpload {
        std::vector<SkinnedVertex> v;
    };
    struct SkinUploads {
        std::mutex m;
        std::vector<SkinUpload*> free;
    };
    static SkinUploads& skinUploads() {
        static SkinUploads* const s = new SkinUploads;
        return *s;
    }
    // The free buffer with the least room for n vertices, else a new one; sized to n.
    static SkinUpload* takeSkinUpload(size_t n) {
        SkinUploads& p = skinUploads();
        SkinUpload* u = nullptr;
        {
            std::lock_guard<std::mutex> lock(p.m);
            size_t best = p.free.size();
            for (size_t i = 0; i < p.free.size(); ++i)
                if (p.free[i]->v.capacity() >= n &&
                    (best == p.free.size() || p.free[i]->v.capacity() < p.free[best]->v.capacity()))
                    best = i;
            if (best < p.free.size()) {
                u = p.free[best];
                p.free[best] = p.free.back();
                p.free.pop_back();
            }
        }
        if (u == nullptr)
            u = new SkinUpload;
        u->v.resize(n);
        return u;
    }
    static void releaseSkinUpload(void*, void* user) {
        SkinUploads& p = skinUploads();
        std::lock_guard<std::mutex> lock(p.m);
        p.free.push_back(static_cast<SkinUpload*>(user));
    }
    uint32_t m_skinFrame = 0xffffffffu;
    int m_skinSlots = 0;
    int m_paletteBones = 0;
    uint32_t m_diagVertexCount = 0;                    // total verts across surfaces (load-time diag)
    uint32_t m_lastSubmitCount = 0;                    // bgfx submit calls in the most recent render()
    float m_min[3] = {0, 0, 0}, m_max[3] = {0, 0, 0};  // local-space AABB (debug auto-framing)
    size_t m_texBytes = 0;                             // hostBytes: the textures finishFromMemory made or took
    std::vector<FinishLog> m_finishLog;                // replayFinishLog
    bool m_hasBounds = false;
    bgfx::VertexLayout m_layout;

    static std::vector<uint8_t> readFile(const std::string& path) {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        if (!f.is_open())
            return {};
        auto size = f.tellg();
        f.seekg(0);
        std::vector<uint8_t> data(static_cast<size_t>(size));
        f.read(reinterpret_cast<char*>(data.data()), size);
        return data;
    }

    // 1x1 opaque-white fallback texture, shared across surfaces missing an NTO
    // (the GS-seam in-RAM path has no tex directory yet). Static = one handle.
    static bgfx::TextureHandle makeWhite1x1() {
        static bgfx::TextureHandle s_white = BGFX_INVALID_HANDLE;
        if (!bgfx::isValid(s_white)) {
            static const uint8_t kWhite[4] = {0xFF, 0xFF, 0xFF, 0xFF};
            s_white = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA8,
                                            BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT,
                                            bgfx::copy(kWhite, sizeof(kWhite)));
        }
        return s_white;
    }

    // The texel an untextured (TME 0) strip samples: fs_textured's MODULATE (tex x colour x 2, alpha
    // 255 read as At 128) then yields the vertex RGBA, the colour 128/255 x 2 = 1.0039 of it (the
    // nearest 8-bit value to one half).
    static bgfx::TextureHandle& untexturedSlot() {
        static bgfx::TextureHandle s_untextured = BGFX_INVALID_HANDLE;
        return s_untextured;
    }
    static bgfx::TextureHandle makeUntextured1x1() {
        bgfx::TextureHandle& s_untextured = untexturedSlot();
        if (!bgfx::isValid(s_untextured)) {
            static const uint8_t kHalf[4] = {0x80, 0x80, 0x80, 0xFF};
            s_untextured = bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA8,
                                                 BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT,
                                                 bgfx::copy(kHalf, sizeof(kHalf)));
        }
        return s_untextured;
    }
};

}  // namespace manager
