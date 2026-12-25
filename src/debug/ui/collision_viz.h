#pragma once
#include "../debug_hooks_backend.h"
#include "../../manager/collision/layout_collision_work_struct.h"
#include "../warp_boss_backend.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <vector>
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/collision/collision_db_header_struct.h"

#if AOM_DEBUG_TOOLS
namespace gamecore {
inline void* get_main_cameraman();  // camera/cameraman_manager.h
}  // namespace gamecore
inline int32_t get_cur_camera_target(const char* cameraman);  // camera/cameraman_manager.h

namespace manager {

inline int* getZFogFar();  // render/zfog.h, MANAGER 0x4022DF08
inline uint32_t InitializeCollisionFinder(uint32_t* finder, uint8_t* dataArray, uint8_t* infoArray, int32_t count,
                                          int32_t relyNumber);  // collision/initialize_collision_finder.h
inline void collGetVertexPoints3Comp(void* out, void* outAlt, const ::manager::LayoutClass* layoutClass,
                                     unsigned int group,
                                     unsigned int surf);  // collision/coll_vertex_points3.h
inline void collGetVertexPoints3Full(void* out, void* outAlt, int a2, int a3, int t0, int t1, int t2,
                                     int t3);  // collision/coll_vertex_points3.h
namespace vu0_ports {
std::int32_t collTestSphereCapsule(float radius1, float radius2, int32_t* user_param, uint8_t* collision_obj,
                                   uint8_t* vec1, uint8_t* vec2, uint8_t* pos_ref, uint32_t callback0,
                                   uint32_t callback1, uint32_t callback2, void* user_data);  // 0x40291FE8
}

extern int32_t objectManagerResourceInfo;  // link/link_globals.cpp

struct HostVizStats {
    int groups = 0, surfaces = 0;  // collision
    double gatherMs = 0, drawMs = 0;
    float centre[3] = {};
    bool haveCentre = false;
    float eye[3] = {}, fadeNear = 0, fadeFar = 0;
    bool haveEye = false;
};
inline HostVizStats& hostVizStats() {
    static HostVizStats s;
    return s;
}

// The camera target's layout position (*(lc+0x134)), the centre updateVuColiDispWork (GAMECORE
// 0x4010DE70) gathers around.
inline bool hostVizCentre(float out[4]) {
    const int32_t cm =
        static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::gamecore::get_main_cameraman())));
    const int32_t tgt =
        cm ? ::get_cur_camera_target(reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(cm))))
           : 0;
    if (tgt == 0)
        return false;
    const int32_t lc = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
        GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(tgt)))));
    ::manager::LayoutClass* const lcObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(lc));
    if (lc == 0)
        return false;
    const uint32_t src = lcObj->posPtr.addr;
    if (!::kernel::ps2mem::isMapped(src, 16))
        return false;
    std::memcpy(out, ::kernel::ps2mem::ps2ptr<uint8_t>(src), 16);
    return true;
}

// The corners of the triangle a finder entry {object, packed surface} names, fetched the way
// DebugDispCollisionDBEdge fetches them: the PS2 addresses of its three vertices.
inline void hostCollisionTriangleCorners(const int32_t* ent, int32_t vp[4]) {
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t packed = static_cast<uint32_t>(ent[1]);
    const uint32_t surf = packed & ::manager::kCollisionSurfIndexMask;
    const uint32_t group = (packed >> ::manager::kCollisionSurfGroupShift) & ::manager::kCollisionSurfGroupMask;
    ::manager::LayoutClass* const lc = GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ent[0])));
    if (static_cast<int32_t>(packed) < 0) {
        collGetVertexPoints3Comp(vp, nullptr, lc, group, surf);
    } else {
        const int32_t work = static_cast<int32_t>(lc->collisionWork);
        ::manager::CollisionDbHeader* const collData =
            ps2ptr<::manager::LayoutCollisionData>(lc->collisionData.addr)->header20.get();
        const uint32_t info = collData->groups.addr;
        const int32_t vertSurf = *ps2ptr<int32_t>(collData->groups.get()[group].multiDepSurfaceSlots.addr + surf * 4u);
        collGetVertexPoints3Full(vp, nullptr, work + 0x28,
                                 ps2ptr<::manager::LayoutCollisionWork>(static_cast<uint32_t>(work))->groups,
                                 static_cast<int32_t>(lc->nodeMatrices4.addr), static_cast<int32_t>(info),
                                 static_cast<int32_t>(collData->vertexGroupLists.addr),
                                 static_cast<int32_t>(collData->cornerSurfaces.addr) + vertSurf * 0x40);
    }
}

// The triangle DebugDispCollisionDBEdge outlines, drawn as host lines in its colour (glColor4f 0,1,0,1).
// The edge body itself emits PS2 GL packets into the PATH1 bank (0x70000 bytes a frame); thousands of
// surfaces a frame overran it into the heap.
inline void hostDrawCollisionTriangle(const int32_t* ent) {
    using ::kernel::ps2mem::ps2ptr;
    alignas(16) int32_t vp[4] = {};
    hostCollisionTriangleCorners(ent, vp);
    const uint32_t green = debugColor(0, 255, 0);
    for (int e = 0; e < 3; ++e)
        debugDraw().line(ps2ptr<float>(static_cast<uint32_t>(vp[e])),
                         ps2ptr<float>(static_cast<uint32_t>(vp[(e + 1) % 3])), green);
}

// Recolours line vertices [first, count) by view depth along dir from eye: (1 - t)^2, t running 0 at
// nearDepth to 1 at farDepth, black beyond. Depth is linear along a segment and the rasteriser
// interpolates colour perspective-correctly, so a segment is cut where it crosses either end of the
// range and every kSteps-th of it in between; each piece is then a chord of the curve.
inline void hostFadeCollisionViz(int first, const float eye[3], const float dir[3], float nearDepth, float farDepth) {
    if (!(farDepth > nearDepth) || !std::isfinite(farDepth) || !std::isfinite(nearDepth))
        return;
    constexpr int kSteps = 16;
    constexpr int kVertexLimit = DebugDraw::MAX_VERTICES - 4096;  // the overlays drawn after this one
    DebugDraw& dd = debugDraw();
    const float inv = 1.0f / (farDepth - nearDepth);
    const auto param = [&](const DebugVertex& v) {
        return ((v.x - eye[0]) * dir[0] + (v.y - eye[1]) * dir[1] + (v.z - eye[2]) * dir[2] - nearDepth) * inv;
    };
    const auto shade = [](uint32_t color, float t) {
        const float u = 1.0f - std::clamp(t, 0.0f, 1.0f);
        const float k = u * u;
        uint32_t c = color & 0xFF000000u;
        for (int sh = 0; sh < 24; sh += 8)
            c |= static_cast<uint32_t>(static_cast<float>((color >> sh) & 0xFFu) * k + 0.5f) << sh;
        return c;
    };
    const int end = dd.count & ~1;
    for (int i = first; i + 1 < end; i += 2) {
        const DebugVertex a = dd.vertices[i], b = dd.vertices[i + 1];
        const float ta = param(a), tb = param(b);
        const float lo = std::min(ta, tb), hi = std::max(ta, tb);
        float cuts[kSteps + 1];
        int nc = 0;
        for (int s = 0; s <= kSteps; ++s) {
            const float edge = static_cast<float>(s) / kSteps;
            if (lo < edge && edge < hi)
                cuts[nc++] = edge;
        }
        if (dd.count + 2 * nc > kVertexLimit)
            nc = 0;
        const auto at = [&](float t) {
            const float u = tb != ta ? (t - ta) / (tb - ta) : 0.0f;
            return DebugVertex{a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, a.z + (b.z - a.z) * u, shade(a.color, t)};
        };
        DebugVertex prev = at(lo);
        for (int c = 0; c <= nc; ++c) {
            const DebugVertex next = at(c < nc ? cuts[c] : hi);
            if (c == 0) {
                dd.vertices[i] = prev;
                dd.vertices[i + 1] = next;
            } else {
                dd.vertices[dd.count++] = prev;
                dd.vertices[dd.count++] = next;
            }
            prev = next;
        }
    }
}

// The fade seen from the eye the game renders with (get_camera_parameter_cameraman): full colour at
// the nearest gathered geometry in view, black at the far edge of it, the player's depth plus the
// gather radius, or the BG zFog far point, whichever is nearest.
inline void hostFadeCollisionVizFromCamera(int first, float radius) {
    HostVizStats& st = hostVizStats();
    st.haveEye = false;
    void* const cm = ::gamecore::get_main_cameraman();
    if (!cm || *static_cast<const uint32_t*>(cm) == 0)
        return;
    alignas(16) float eye[4], dir[4], up[4];
    float fov = 0;
    ::get_camera_parameter_cameraman(eye, dir, up, &fov, cm);
    const float dl = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (!(dl > 1e-6f))
        return;
    for (int i = 0; i < 3; ++i)
        dir[i] /= dl;
    const auto depth = [&](const float* p) {
        return (p[0] - eye[0]) * dir[0] + (p[1] - eye[1]) * dir[1] + (p[2] - eye[2]) * dir[2];
    };
    // The range spans the geometry in view (a cone of the camera's view angle): its nearest vertex to
    // the 95th-percentile depth, so a few far floor triangles do not stretch it past the room.
    const float tanView = (fov > 1.0f && fov < 80.0f) ? std::tan(fov * 0.017453292f) : 0.6f;
    const DebugDraw& dd = debugDraw();
    std::vector<float> zs;
    zs.reserve(static_cast<size_t>(std::max(dd.count - first, 0)));
    for (int i = first; i < dd.count; ++i) {
        const float* p = &dd.vertices[i].x;
        const float z = depth(p);
        const float dx = p[0] - eye[0], dy = p[1] - eye[1], dz = p[2] - eye[2];
        if (z > 0.0f && dx * dx + dy * dy + dz * dz - z * z < z * z * tanView * tanView)
            zs.push_back(z);
    }
    if (zs.empty())
        return;
    const auto p95 = zs.begin() + static_cast<std::ptrdiff_t>((zs.size() - 1) * 95 / 100);
    std::nth_element(zs.begin(), p95, zs.end());
    const float nearDepth = *std::min_element(zs.begin(), p95 + 1);
    float focus[3];
    if (!::aom::dbg::playerPos(focus))
        std::memcpy(focus, st.centre, sizeof focus);
    float farDepth = std::min(*p95, std::max(depth(focus), 0.0f) + radius);
    const float fogFar = *reinterpret_cast<const float*>(getZFogFar());
    if (fogFar > nearDepth && fogFar < farDepth)
        farDepth = fogFar;
    std::memcpy(st.eye, eye, sizeof st.eye);
    st.fadeNear = nearDepth;
    st.fadeFar = farDepth;
    st.haveEye = true;
    hostFadeCollisionViz(first, eye, dir, nearDepth, farDepth);
}

inline int hostWalkCollisionViz(float radius) {
    HostVizStats& st = hostVizStats();
    st.groups = st.surfaces = 0;
    alignas(16) float c[4];
    st.haveCentre = hostVizCentre(c);
    if (!st.haveCentre)
        return 0;
    std::memcpy(st.centre, c, sizeof st.centre);

    constexpr int kCap = 16384;
    static const std::uintptr_t s_finder = ::kernel::ps2mem::createPartition(sizeof(::manager::CollisionFinder), 0x10);
    static const std::uintptr_t s_bufs = ::kernel::ps2mem::createPartition(kCap * 8 + kCap * 12, 0x10);
    static const std::uintptr_t s_pos = ::kernel::ps2mem::createPartition(16, 0x10);
    uint32_t* const finder = reinterpret_cast<uint32_t*>(s_finder);
    std::memcpy(reinterpret_cast<void*>(s_pos), c, 16);

    // An object sits in several groups, so the union is gathered once: GetCollisionDB's per-object
    // step (collTestSphereCapsule with vec1 == vec2, i.e. midpoint = pos, half-distance 0).
    // EntryObjectManagerCollisionGroup files objects in the 16 groups after +0x60.
    const uint32_t groupBlock = static_cast<uint32_t>(objectManagerResourceInfo) + 0x60u;
    std::vector<int32_t> objs;
    std::unordered_set<int32_t> seenObj;
    for (int g = 1; g <= 16; ++g) {
        int32_t buf[256];
        const int n = std::min(256, ::kernel::isysGroupCollect(static_cast<int32_t>(groupBlock + g * 4), buf, 256));
        if (n > 0)
            ++st.groups;
        for (int i = 0; i < n; ++i)
            if (seenObj.insert(buf[i]).second)
                objs.push_back(buf[i]);
    }
    const uint64_t t0 = SDL_GetPerformanceCounter();
    InitializeCollisionFinder(finder, reinterpret_cast<uint8_t*>(s_bufs), reinterpret_cast<uint8_t*>(s_bufs + kCap * 8),
                              kCap, -1);
    alignas(16) uint8_t mid[16];
    std::memcpy(mid, c, 16);
    for (const int32_t o : objs) {
        if (finder[0] >= finder[1])
            break;
        uint8_t* const pos = reinterpret_cast<uint8_t*>(s_pos);
        vu0_ports::collTestSphereCapsule(radius, 0.0f, reinterpret_cast<int32_t*>(s_finder),
                                         ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(o)), pos, pos, mid, 0u,
                                         0u, 0u, nullptr);
    }
    const uint64_t t1 = SDL_GetPerformanceCounter();
    const int32_t n = std::min(static_cast<int32_t>(finder[0]), static_cast<int32_t>(finder[1]));
    const int32_t* ent =
        ::kernel::ps2mem::ps2ptr<int32_t>(reinterpret_cast<::manager::CollisionFinder*>(finder)->entryArray.addr);
    int budget = 10000;  // 3 lines each; DebugDraw holds 32768 lines a frame
    const int firstVertex = debugDraw().count;
    for (int32_t i = 0; i < n && budget > 0; ++i, ent += 2) {
        if (ent[0] == 0)
            continue;
        hostDrawCollisionTriangle(ent);
        ++st.surfaces;
        --budget;
    }
    FlushCollisionFinder(reinterpret_cast<int32_t*>(finder));
    hostFadeCollisionVizFromCamera(firstVertex, radius);
    const double f = 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
    st.gatherMs = static_cast<double>(t1 - t0) * f;
    st.drawMs = static_cast<double>(SDL_GetPerformanceCounter() - t1) * f;
    return st.surfaces;
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
