#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
#include "../../debug/debug_hooks_backend.h"

#include <bgfx/bgfx.h>
#include <bx/math.h>
#include <cstdint>
#include <cstdlib>  // std::getenv (AOM_NMO_ALPHADUMP)
#include <cmath>
#include <utility>
#include <algorithm>
#include <vector>
#include "../../manager/debug/loaded_models.h"  // manager::loadedModels()
#include <cstring>
#include "../../shaders/embedded_shaders.h"          // render::createColorProgram (overlay lines)
#include "../../manager/debug/debug_draw_backend.h"  // DebugVertex layout
#include "../../manager/debug/debug_line_object.h"
#include "../../manager/geometry/gs_mesh_backend.h"  // GsMeshBackend::acquire / rd32 / textured program
#include "../../manager/geometry/layout_class_struct.h"

namespace manager {

extern int32_t objectManagerResourceInfo;  // object-manager resource block; +0x10 = display-object group

// Rebuild loadedModels() from the live display-object group (objectManagerResourceInfo+0x10, the group
// DispDispObjGroupModel draws). Reads the isys chain directly: isysGroupForFirst/Next
// bump object refcounts and open walk slots, which a debug panel must not do.
inline size_t refreshLoadedModelsFromDispGroup() {
    auto& out = loadedModels();
    out.clear();
    if (objectManagerResourceInfo == 0)
        return 0;
    auto mapped = [](uint32_t a) { return a >= 0x10000u && ::kernel::ps2mem::isMapped(a, 4); };
    auto rd = [](uint32_t a) { return *::kernel::ps2mem::ps2ptr<uint32_t>(a); };

    auto& mgr = ::kernel::getIsysManager();
    const auto it = mgr.groupKeyMap.find(objectManagerResourceInfo + 0x10);
    if (it == mgr.groupKeyMap.end())
        return 0;
    int guard = ::kernel::ISYS_MAX_NODES;
    for (uint16_t idx = mgr.groups[it->second].firstLink; idx != 0 && idx < ::kernel::ISYS_MAX_NODES && guard-- > 0;
         idx = mgr.nodes[idx].nextLink) {
        const auto& node = mgr.nodes[idx];
        const uint32_t obj = static_cast<uint32_t>(node.objDataPtr);
        if (node.deleteFlag != 0 || !mapped(obj) || !mapped(obj + 8))
            continue;
        LoadedModelInfo m;
        m.type = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type;
        m.placed = true;
        // Types whose GetLayoutClass is a plain offset; kScriptLayoutObj / kSCameraObj / kLightObj
        // call into script/camera/light lookups, which this read-only walk leaves alone.
        uint32_t lc = 0;
        ::manager::LayoutClass* lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
        switch (m.type) {
        case ::kernel::kScriptCharObj:
        case ::kernel::kScriptAnimationObj:
        case ::kernel::kScriptLwsOrientObj:
            lc = obj + 0x90;
            lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
            break;
        case ::kernel::kLayoutObj:
            lc = obj + 0x20;
            lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
            break;
        default:
            break;
        }
        if (lc && mapped(lc + offsetof(::manager::LayoutClass, dispBlock))) {
            m.lc = lc;
            const uint32_t pos = mapped(lc + offsetof(::manager::LayoutClass, posPtr))
                                     ? lcObj->posPtr.addr
                                     : 0;  // the position UpdateLayoutClass* reads
            if (mapped(pos) && mapped(pos + 8)) {
                const float* const posv = ::kernel::ps2mem::ps2ptr<float>(pos);
                m.x = posv[0];
                m.y = posv[1];
                m.z = posv[2];
            }
            const uint32_t matBlock = lcObj->dispBlock.addr;
            const uint32_t head =
                mapped(matBlock) ? ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(matBlock)->model.addr : 0;
            m.model = mapped(head + 0x20) ? rd(head + 0x20) : 0;
            // GetLayoutClassObjectName -> modelGetName: model+0x70 holds the name string's address.
            if (mapped(m.model + 0x70)) {
                const uint32_t nameAddr = rd(m.model + 0x70);
                if (mapped(nameAddr)) {
                    const char* nm = ::kernel::ps2mem::ps2ptr<const char>(nameAddr);
                    size_t n = 0;
                    while (n < 64 && nm[n] >= 0x20 && nm[n] < 0x7f)
                        ++n;
                    m.stem.assign(nm, n);
                }
            }
        }
        out.push_back(std::move(m));
    }
    return out.size();
}

struct ModelPreview {
    static constexpr bgfx::ViewId kView = 200;

    bgfx::FrameBufferHandle fb = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle colorTex = BGFX_INVALID_HANDLE;  // sampled by imgui (ImGui::Image)
    bgfx::TextureHandle depthTex = BGFX_INVALID_HANDLE;
    uint16_t dim = 0;

    // Resolve the mesh-resource (NMO header address) from a layout-class instance
    // (lc = obj+0x20), mirroring modelDisp's chain exactly:
    //   matBlock = *(lc+0x144);  resWrapper = *matBlock;  meshResource = *(resWrapper+0x20)
    static int32_t meshResourceFromLc(uint32_t lc) {
        ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
        auto mapped = [](uint32_t a) { return a >= 0x10000u && ::kernel::ps2mem::isMapped(a, 4); };
        auto rd = [&](uint32_t a) -> uint32_t {
            return mapped(a) ? static_cast<uint32_t>(GsMeshBackend::rd32(static_cast<int32_t>(a))) : 0u;
        };
        if (lc == 0)
            return 0;
        const uint32_t matBlock = lcObj->dispBlock.addr;
        if (matBlock == 0)
            return 0;
        const uint32_t resWrapper =
            mapped(matBlock) ? ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(matBlock)->model.addr : 0u;
        if (resWrapper == 0)
            return 0;
        const uint32_t meshResource = rd(resWrapper + 0x20);
        return ::kernel::ps2mem::isMapped(meshResource + 0x50, 0x18) ? static_cast<int32_t>(meshResource) : 0;
    }

    void destroy() {
        if (bgfx::isValid(fb))
            bgfx::destroy(fb);
        if (bgfx::isValid(colorTex))
            bgfx::destroy(colorTex);
        if (bgfx::isValid(depthTex))
            bgfx::destroy(depthTex);
        fb = BGFX_INVALID_HANDLE;
        colorTex = depthTex = BGFX_INVALID_HANDLE;
        dim = 0;
    }

    // (Re)create the offscreen colour+depth framebuffer at `size` x `size`. Cached: only
    // rebuilt when the requested size changes. Own the textures (destroyTextures=false) so
    // the colour handle we hand to imgui stays valid for its lifetime.
    void ensureFB(uint16_t size) {
        if (size == 0)
            size = 256;
        if (dim == size && bgfx::isValid(fb))
            return;
        destroy();
        dim = size;
        const uint64_t colorFlags = BGFX_TEXTURE_RT | BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
        colorTex = bgfx::createTexture2D(size, size, false, 1, bgfx::TextureFormat::BGRA8, colorFlags);
        depthTex = bgfx::createTexture2D(size, size, false, 1, bgfx::TextureFormat::D24S8, BGFX_TEXTURE_RT_WRITE_ONLY);
        bgfx::TextureHandle att[2] = {colorTex, depthTex};
        fb = bgfx::createFrameBuffer(2, att, /*destroyTextures=*/false);
    }

    // Viewer state the debug UI drives. `dist` is the eye distance as a multiple of the model's
    // bounding radius; `panX`/`panY` shift the orbit target along the camera's right/up axes,
    // also in radius units, so every control scales with the model.
    static constexpr float kFovDeg = 45.0f;
    float yaw = 0.6f, pitch = 0.4f, dist = 2.5f, panX = 0.0f, panY = 0.0f;
    bool autoOrbit = true;
    bool showBounds = true, showAxes = true, showGround = true;

    // What the last render() saw, for the UI's stats line.
    bool haveMesh = false;
    float boundsMin[3] = {0, 0, 0}, boundsMax[3] = {0, 0, 0};
    float radius = 1.0f;
    size_t surfaces = 0;

    bgfx::ProgramHandle lineProg = BGFX_INVALID_HANDLE;

    // The skin slot the bind pose is skinned into, past any slot the game's per-frame instances use.
    static constexpr int kSkinSlot = 63;
    static constexpr float kIdent[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    std::vector<float> bindPalette;

    void resetView() {
        yaw = 0.6f;
        pitch = 0.4f;
        dist = 2.5f;
        panX = panY = 0.0f;
    }

    void orbit(float dYaw, float dPitch) {
        yaw += dYaw;
        pitch += dPitch;
        const float lim = 1.55f;  // stay off the poles: lookAt's fixed +Y up flips there
        if (pitch > lim)
            pitch = lim;
        if (pitch < -lim)
            pitch = -lim;
    }

    void zoom(float wheel) {
        dist *= std::pow(0.88f, wheel);
        if (dist < 0.3f)
            dist = 0.3f;
        if (dist > 100.0f)
            dist = 100.0f;
    }

    // Pan by a screen-space delta in pixels of a `viewPx`-wide viewport: dragging one viewport
    // width moves the target by the visible width at the target's depth (radius units).
    void pan(float dxPx, float dyPx, float viewPx) {
        if (viewPx < 1.0f)
            return;
        const float visible = 2.0f * dist * std::tan(bx::toRad(kFovDeg) * 0.5f);
        panX -= dxPx / viewPx * visible;
        panY += dyPx / viewPx * visible;
    }

    uint16_t render(uint32_t lc, uint16_t size) {
        haveMesh = false;
        surfaces = 0;
        auto& mb = getGsMeshBackend();
        if (!mb.initialized)
            return 0xFFFF;
        ensureFB(size);
        if (!bgfx::isValid(fb))
            return 0xFFFF;

        bgfx::setViewName(kView, "model-preview");
        bgfx::setViewFrameBuffer(kView, fb);
        bgfx::setViewRect(kView, 0, 0, dim, dim);
        bgfx::setViewClear(kView, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0x202838ff, 1.0f, 0);
        bgfx::setViewMode(kView, bgfx::ViewMode::Sequential);  // submit order = GS order, as view 0
        bgfx::touch(kView);  // guarantees the clear runs even if nothing submits below

        int32_t meshResource = meshResourceFromLc(lc);
        if (AOM_DBG_ON(NmoAlphadump)) {
            static int32_t s_lastLogged = 0;
            if (meshResource != s_lastLogged) {
                s_lastLogged = meshResource;
                SDL_Log("[preview-mesh] lc=0x%08x -> meshResource=0x%08x", lc, static_cast<unsigned>(meshResource));
            }
        }
        if (meshResource == 0)
            return colorTex.idx;
        ModelRenderer* mr = mb.acquire(meshResource);
        if (!mr)
            return colorTex.idx;

        // A skinned mesh draws in its bind pose: NMO vertices are authored in model space, so an
        // identity palette leaves them there. It skins into its own slot; slot 0 holds the pose of
        // the first object the game drew this mesh for, and getBounds that pose's AABB.
        const bool skinned = (GsMeshBackend::rd32(meshResource + 0x18) & 1) != 0;
        int skinSlot = -1;
        if (skinned) {
            int maxJoint = 0;
            for (size_t i = 0; i < mr->surfaceCount(); ++i)
                for (const auto& v : mr->surface(i).srcVerts)
                    for (int k = 0; k < 4; ++k)
                        if (v.weights[k] > 0.0f && v.joints[k] > maxJoint)
                            maxJoint = v.joints[k];
            const int bones = maxJoint + 1;
            bindPalette.assign(static_cast<size_t>(bones) * 16, 0.0f);
            for (int b = 0; b < bones; ++b)
                for (int k = 0; k < 4; ++k)
                    bindPalette[static_cast<size_t>(b) * 16 + k * 5] = 1.0f;
            if (mr->applyWorldPalette(bindPalette.data(), bones, 0, kIdent, kSkinSlot) > 0)
                skinSlot = kSkinSlot;
            mr->finishSkin();  // submitPass2 below reads the slot's vertices
        }

        // Frame on the local-space AABB.
        float mn[3] = {-1, -1, -1}, mx[3] = {1, 1, 1};
        if (!(skinned && mr->getBindBounds(mn, mx)))
            mr->getBounds(mn, mx);
        for (int k = 0; k < 3; ++k) {
            boundsMin[k] = mn[k];
            boundsMax[k] = mx[k];
        }
        surfaces = mr->surfaceCount();
        haveMesh = true;
        const float ex = mx[0] - mn[0], ey = mx[1] - mn[1], ez = mx[2] - mn[2];
        radius = 0.5f * std::sqrt(ex * ex + ey * ey + ez * ez);
        if (!(radius > 1e-3f))
            radius = 1.0f;  // degenerate (1-tri dummy) -> sane default

        const float eyeDist = radius * dist;
        const float cp = std::cos(pitch), sp = std::sin(pitch);
        const bx::Vec3 dir = {cp * std::sin(yaw), sp, cp * std::cos(yaw)};  // target -> eye
        // Screen-right / screen-up of the left-handed lookAt below (forward = -dir).
        const bx::Vec3 right = bx::normalize(bx::cross(dir, {0.0f, 1.0f, 0.0f}));
        const bx::Vec3 up = bx::cross(bx::mul(dir, -1.0f), right);
        const bx::Vec3 center = {(mn[0] + mx[0]) * 0.5f + (right.x * panX + up.x * panY) * radius,
                                 (mn[1] + mx[1]) * 0.5f + (right.y * panX + up.y * panY) * radius,
                                 (mn[2] + mx[2]) * 0.5f + (right.z * panX + up.z * panY) * radius};
        const bx::Vec3 eye = {center.x + dir.x * eyeDist, center.y + dir.y * eyeDist, center.z + dir.z * eyeDist};

        float view[16], proj[16];
        bx::mtxLookAt(view, eye, center);  // default up=(0,1,0), left-handed (matches scene)
        const float nearP = bx::max(0.001f * radius, eyeDist - radius * 4.0f);
        const float farP = eyeDist + radius * 4.0f + 0.01f;
        bx::mtxProj(proj, kFovDeg, 1.0f, nearP, farP, bgfx::getCaps()->homogeneousDepth);
        bgfx::setViewTransform(kView, view, proj);

        submitSurfaces(mb, *mr, meshResource, skinSlot);
        submitOverlay(mn, mx);
        return colorTex.idx;
    }

    void submitSurfaces(GsMeshBackend& mb, ModelRenderer& mr, int32_t meshResource, int skinSlot) {
        const size_t n = mr.surfaceCount();
        int32_t lod = 0x7fffffff;
        for (size_t i = 0; i < n; ++i)
            lod = std::min(lod, mr.surfaceLodLevel(i));
        const int32_t surfBase = GsMeshBackend::rd32(meshResource + 0x50);
        const uint32_t surfCount = static_cast<uint32_t>(GsMeshBackend::rd32(meshResource + 0x54));
        struct Item {
            int32_t layer;
            size_t i;
        };
        std::vector<Item> items;
        items.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            if (mr.surfaceLodLevel(i) != lod)
                continue;
            const uint32_t rec = mr.surfaceRecordIndex(i);
            int32_t layer = 0;
            if (rec < surfCount) {
                const int32_t surf = surfBase + static_cast<int32_t>(rec) * 0x120;
                const uint64_t f =
                    *reinterpret_cast<const uint64_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(surf)) + 0x18u);
                if (((f >> 17) & 1) == 0 && ((f >> 24) & 1) != 0)
                    continue;  // boss-shadow surfaces
                layer = modelGetDlLayer(meshResource, surf, 0);
                mr.bindLive(
                    i, ntolive::surfaceTexture(static_cast<uint32_t>(meshResource), static_cast<uint32_t>(surf), 0x2Cu),
                    mr.hasPass2(i) ? ntolive::surfaceTexture(static_cast<uint32_t>(meshResource),
                                                             static_cast<uint32_t>(surf), 0x3Cu)
                                   : ntolive::Tex{});
            }
            items.push_back({layer, i});
        }
        std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.layer < b.layer; });

        // F = factor1 + factor0 / w = 255: no fog whatever the surface's FGE. Zero GS Z terms:
        // fs_modeltex keeps the rasterised depth.
        GsMeshBackend::CamPacket noFog;
        noFog.valid = true;
        noFog.fog0 = 0.0f;
        noFog.fog1 = 255.0f;
        float savedGsZ[8];
        std::memcpy(savedGsZ, mb.gsZ, sizeof(savedGsZ));
        std::memset(mb.gsZ, 0, sizeof(mb.gsZ));
        const GsMeshBackend::CamPacket* savedCam = mb.drawCam;
        mb.drawCam = &noFog;
        const bgfx::ProgramHandle prog = mb.unlitProgram();
        // The GS writes As to the frame buffer alpha; ImGui composites the preview texture with that
        // alpha, so a hair card's AFAIL pass would punch see-through holes. Keep the clear's alpha.
        const uint64_t state = GsMeshBackend::kFaithfulDrawState & ~static_cast<uint64_t>(BGFX_STATE_WRITE_A);
        for (const Item& it : items) {
            for (int k = 0; k < 2; ++k) {
                float atest[4];
                uint64_t writes = 0;
                if (!mr.alphaTestPass(it.i, k, atest, writes))
                    continue;
                if (mb.setDrawLod) {
                    float l[4];
                    mr.surfaceLod(it.i, l);
                    mb.setDrawLod(l);
                }
                if (mb.setDrawAtest)
                    mb.setDrawAtest(atest);
                mb.applyModelFog(false);
                bgfx::setUniform(mb.u_gsZ, mb.gsZ, 2);
                mr.submitSurface(it.i, prog, kIdent, mb.s_texColor, state, kView, k, writes, skinSlot);
            }
            if (mr.hasPass2(it.i))
                mb.submitPass2(mr, it.i, kIdent, state, kView, skinSlot);
        }
        mb.drawCam = savedCam;
        std::memcpy(mb.gsZ, savedGsZ, sizeof(savedGsZ));
    }

    // Bounding box, local axes at the model origin and a ground grid at the box floor, as one
    // line list in the preview view.
    void submitOverlay(const float* mn, const float* mx) {
        if (!showBounds && !showAxes && !showGround)
            return;
        if (!bgfx::isValid(lineProg))
            lineProg = render::createColorProgram();
        if (!bgfx::isValid(lineProg))
            return;
        DebugVertex::ensureLayout();
        constexpr uint32_t kMax = 128;
        DebugVertex v[kMax];
        uint32_t n = 0;
        auto line = [&](float ax, float ay, float az, float bx_, float by, float bz, uint32_t c) {
            if (n + 2 > kMax)
                return;
            v[n++] = {ax, ay, az, c};
            v[n++] = {bx_, by, bz, c};
        };
        // Colours are ABGR.
        if (showGround) {
            const float cx = (mn[0] + mx[0]) * 0.5f, cz = (mn[2] + mx[2]) * 0.5f;
            const float half = bx::max(mx[0] - mn[0], mx[2] - mn[2]);
            const float y = mn[1];
            for (int i = 0; i <= 10; ++i) {
                const float t = -half + 2.0f * half * static_cast<float>(i) / 10.0f;
                const uint32_t c = (i == 5) ? 0xc0b0b0b0u : 0x70808080u;
                line(cx + t, y, cz - half, cx + t, y, cz + half, c);
                line(cx - half, y, cz + t, cx + half, y, cz + t, c);
            }
        }
        if (showBounds) {
            const uint32_t c = 0xff00e0ffu;
            for (int i = 0; i < 4; ++i) {
                const float xa = (i & 1) ? mx[0] : mn[0], za = (i & 2) ? mx[2] : mn[2];
                line(xa, mn[1], za, xa, mx[1], za, c);
            }
            for (int yi = 0; yi < 2; ++yi) {
                const float y = yi ? mx[1] : mn[1];
                line(mn[0], y, mn[2], mx[0], y, mn[2], c);
                line(mn[0], y, mx[2], mx[0], y, mx[2], c);
                line(mn[0], y, mn[2], mn[0], y, mx[2], c);
                line(mx[0], y, mn[2], mx[0], y, mx[2], c);
            }
        }
        if (showAxes) {
            const float a = radius * 0.5f;
            line(0, 0, 0, a, 0, 0, 0xff3030ffu);  // +X red
            line(0, 0, 0, 0, a, 0, 0xff30ff30u);  // +Y green
            line(0, 0, 0, 0, 0, a, 0xffff6030u);  // +Z blue
        }
        if (n < 2 || bgfx::getAvailTransientVertexBuffer(n, DebugVertex::layout) < n)
            return;
        bgfx::TransientVertexBuffer tvb;
        bgfx::allocTransientVertexBuffer(&tvb, n, DebugVertex::layout);
        std::memcpy(tvb.data, v, n * sizeof(DebugVertex));
        bgfx::setTransform(kIdent);
        bgfx::setVertexBuffer(0, &tvb);
        bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_DEPTH_TEST_LESS | BGFX_STATE_PT_LINES |
                       BGFX_STATE_BLEND_ALPHA);
        bgfx::submit(kView, lineProg);
    }
};

inline ModelPreview& getModelPreview() {
    static ModelPreview instance;
    return instance;
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
