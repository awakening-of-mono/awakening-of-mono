// Photo mode's draw-only pass (PC feature, photo mode; no PS2 equivalent): one GP tick's draw steps on a
// frozen frame, from the photo camera, with no logic task run.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>
#include "../../gamecore/ui/photo_panel_backend.h"
#include "../../kernel/platform/photo_camera_backend.h"
#include "../../kernel/render/photo_image_backend.h"
#include "../../gamecore/effects/arrow_water_work_struct.h"
#include "../../gamecore/effects/fallen_leaf_data_struct.h"
#include "../../gamecore/effects/fallen_leaf_work_struct.h"

inline int computeSteeringBlendWeights(std::uint8_t* obj);  // gamecore/camera/init_mesh_table_planes.h

namespace gamecore {
inline void dischargeMain(std::uint8_t* discharge_obj);  // gamecore/effects/discharge.h
inline void renderParticleEffects(int effectObjAddr, int sysWorkAddr, int particleAddr, std::uint32_t* colorOutBase);
inline void renderParticleEffectsVariant(std::int32_t effectObjAddr, std::int32_t sysWorkAddr, std::int64_t unreadA2,
                                         std::int64_t unreadA3, const std::uint8_t* effectNodes);
extern std::uintptr_t getEditWorkInitData(std::uint32_t objId);
extern std::int32_t DldSysUndefSymbol;

inline constexpr std::uint64_t kPhotoLodTierBits = 0x7ull << 40;

// gamecore/camera/cameraman_doit.h
inline std::int64_t camera_collision_check_direct(void* resultOut, void* rayStart, void* rayEnd, void* cameraman,
                                                  bool useMoveGroup, bool useDescendExcept, std::uint32_t exceptionObj,
                                                  bool addTarget);
inline bool get_camera_position_float_by_hit_collision(float p1, float p2, float* posOut, const float* startPos,
                                                       const float* endPos, void* finder, void* cameraman,
                                                       void* exceptionObj, int32_t addTarget);
inline int32_t check_camera_position_float_by_collision(float posX, float posY, uint8_t* outResult,
                                                        uint8_t* optionalDynamicsPtr, uint8_t* collisionFinderState,
                                                        const uint8_t* basisInputVec, const char* cameraman,
                                                        void* optionalObjPtr, int32_t useCurrentTarget);

// The photo pose's up and left with no roll: +Y made square to the direction, and the direction's left.
inline void aom_photoUpLeft(const ::kernel::platform::PhotoCamera& pc, float* up, float* left) {
    const float cp = std::cos(pc.pitch), sp = std::sin(pc.pitch);
    const float cy = std::cos(pc.yaw), sy = std::sin(pc.yaw);
    up[0] = -sp * sy, up[1] = cp, up[2] = -sp * cy;
    left[0] = -cy, left[1] = 0.0f, left[2] = sy;
}

// The camera task's composition, from the photo pose: the camera object and the context from update_camera_obj /
// update_camera_context, the context's previous eye, direction and up and the object's own pose kept. The up is +Y,
// turned about the direction by a cutscene camera's own roll when one was kept.
inline void aom_photoComposeCamera(std::uint8_t* ctx, std::uint8_t* camObj) {
    const ::kernel::platform::PhotoCamera& pc = ::kernel::platform::photoCamera();
    float* const pose = reinterpret_cast<float*>(camObj + 0x1e0);  // eye +0x1e0, dir +0x1f0, up +0x200
    float game[12], prev[12];
    std::memcpy(game, pose, sizeof game);
    std::memcpy(prev, ctx + 0x170, sizeof prev);
    const float cp = std::cos(pc.pitch), sp = std::sin(pc.pitch);
    const float cy = std::cos(pc.yaw), sy = std::sin(pc.yaw);
    float up[3] = {0.0f, 1.0f, 0.0f};
    if (pc.roll != 0.0f) {
        float u0[3], left[3];
        aom_photoUpLeft(pc, u0, left);
        const float cr = std::cos(pc.roll), sr = std::sin(pc.roll);
        for (int i = 0; i < 3; ++i)
            up[i] = cr * u0[i] + sr * left[i];
    }
    const float set[12] = {pc.eye[0], pc.eye[1], pc.eye[2], pose[3], cp * sy, sp,
                           cp * cy,   pose[7],   up[0],     up[1],   up[2],   pose[11]};
    std::memcpy(pose, set, sizeof set);
    ::manager::update_camera_obj(camObj);
    ::manager::update_camera_context(ctx, camObj);
    std::memcpy(ctx + 0x170, prev, sizeof prev);
    std::memcpy(pose, game, sizeof game);
}

// aom_photoComposeCamera with no camera move left in it, for the photo pass and the debug free camera's live frames
// (freeCamCameraContext). The camera layout's +0x16C is the move since the last view at +0x168 (update_camera_obj), by
// which the sword and torch trails and the skin reflection draw; that view is the game camera's, so the way from it to
// this pose drew as a fast camera move. +0x168 takes this view and the camera is composed again.
inline void aom_photoComposeCameraAtRest(std::uint8_t* ctx, std::uint8_t* camObj) {
    aom_photoComposeCamera(ctx, camObj);
    if (::manager::LayoutClass* const camLc = ::manager::GetLayoutClass(camObj);
        camLc != nullptr && camLc->nodeMatrices20.addr >= 0x10000u) {
        std::memcpy(camLc->nodeMatrices20.get(), ctx + 0x1A0, sizeof(::kernel::Mat4));
        aom_photoComposeCamera(ctx, camObj);
    }
}

// The frozen view zoomed, once a photo pass and before the camera is composed (which may be more than once): the half
// angle's tangent (the focal length's inverse) over the zoom. The hold puts the clip screen back after the frame.
inline void aom_photoZoomView(std::uint8_t* camObj) {
    const float zoom = ::kernel::platform::photoCamera().zoom;
    ::manager::ClipScreen* const cs =
        ::kernel::ps2mem::ps2ptr<::manager::ClipScreen>(reinterpret_cast<::manager::CameraObj*>(camObj)->clipScreen);
    if (zoom == 1.0f || zoom <= 0.0f || cs == nullptr)
        return;
    constexpr float kHalfDegToRad = 3.14159265f / 360.0f;
    const float deg = std::atan(std::tan(cs->viewAngle * kHalfDegToRad) / zoom) / kHalfDegToRad;
    cs->viewAngle = std::fmin(150.0f, std::fmax(5.0f, deg));
}

// The photo camera's start on the frozen frame: the eye and direction of camera object `camObj` (pose at +0x1e0),
// and the radius centred on `player`'s position. With `keepRoll` the object's up, turned about the direction, is kept
// as the pose's roll (a cutscene camera's own roll); without, the up is +Y.
inline void aom_photoCameraStartFrom(const std::uint8_t* camObj, std::uint32_t player, bool keepRoll = false) {
    ::kernel::platform::PhotoCamera& pc = ::kernel::platform::photoCamera();
    const float* const pose = reinterpret_cast<const float*>(camObj + 0x1e0);
    const float* const d = pose + 4;
    const float dl = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    const float dy = dl > 1e-6f ? d[1] / dl : 0.0f;
    for (int i = 0; i < 3; ++i)
        pc.eye[i] = pc.want[i] = pc.centre[i] = pose[i];
    pc.yaw = std::atan2(d[0], d[2]);
    pc.pitch = std::asin(dy < -1.0f ? -1.0f : (dy > 1.0f ? 1.0f : dy));
    pc.roll = 0.0f;
    if (keepRoll) {
        const float* const u = pose + 8;
        float u0[3], left[3];
        aom_photoUpLeft(pc, u0, left);
        pc.roll =
            std::atan2(u[0] * left[0] + u[1] * left[1] + u[2] * left[2], u[0] * u0[0] + u[1] * u0[1] + u[2] * u0[2]);
    }
    ::manager::LayoutClass* const lc =
        player != 0 ? ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(player)) : nullptr;
    if (lc != nullptr && lc->posPtr.addr != 0)
        std::memcpy(pc.centre, ::kernel::ps2mem::ps2ptr<const float>(lc->posPtr.addr), sizeof pc.centre);
}

// From the game camera, centred on Wander (the player group's first object).
inline void aom_photoCameraStart() {
    aom_photoCameraStartFrom(static_cast<const std::uint8_t*>(get_main_cameraman_camera_obj()),
                             static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
                                 reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));
}

// The eye this pass draws from: the one asked for, brought back onto the radius when it lies beyond, then moved there
// from the last eye as the game camera moves (CAM_get_warp_position's pattern): a ray against the camera move
// collision, stopped at the first surface and pushed out by the follow camera's keep radii
// (camera_collision_check_with_keep's 0.1 / 0.4), or with no hit the point itself pushed out. Wander is the camera
// target, so the queries leave him out. Their scratch writes land in game memory, which the hold puts back.
inline void aom_photoPlaceEye() {
    ::kernel::platform::PhotoCamera& pc = ::kernel::platform::photoCamera();
    static const std::uintptr_t s_buf = ::kernel::ps2mem::createPartition(0xC0, 0x10);
    float* const from = reinterpret_cast<float*>(s_buf);
    float* const to = from + 4;
    float* const out = from + 8;
    std::uint8_t* const hit = reinterpret_cast<std::uint8_t*>(s_buf + 0x30);  // 0x50 bytes
    std::uint8_t* const dyn = reinterpret_cast<std::uint8_t*>(s_buf + 0x80);  // 0x30 bytes
    std::memcpy(from, pc.eye, 12);
    std::memcpy(to, pc.want, 12);
    from[3] = to[3] = 1.0f;
    const float v[3] = {to[0] - pc.centre[0], to[1] - pc.centre[1], to[2] - pc.centre[2]};
    const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > ::kernel::platform::kPhotoRadius)
        for (int i = 0; i < 3; ++i)
            to[i] = pc.centre[i] + v[i] * (::kernel::platform::kPhotoRadius / l);
    void* const cameraman = get_main_cameraman();
    std::uint8_t* const finder =
        static_cast<::gamecore::GameCamera*>(::get_game_camera(cameraman))->controlBlock.collisionFinder1814;
    const float kKeepMin = 0x1.999998p-4f, kKeepBase = 0x1.999998p-2f;
    if (camera_collision_check_direct(hit, from, to, cameraman, true, false, 0u, true) != 0) {
        ::manager::ConvertFromCollisionPointToDynamics(dyn, hit);
        get_camera_position_float_by_hit_collision(kKeepMin, kKeepBase, out, from, reinterpret_cast<float*>(dyn),
                                                   finder, cameraman, nullptr, 1);
    } else if (check_camera_position_float_by_collision(kKeepMin, kKeepBase, reinterpret_cast<std::uint8_t*>(out),
                                                        nullptr, finder, reinterpret_cast<std::uint8_t*>(to),
                                                        static_cast<const char*>(cameraman), nullptr, 1) != 1) {
        std::memcpy(out, to, 16);
    }
    std::memcpy(pc.eye, out, 12);
}

inline std::int32_t aom_coopSecondPlayer();  // coop_second_pair.h
inline std::int32_t aom_coopSecondHorse();

// InitLayoutObjMatrix's packet choice without its flip: each display object's DispModelClass draws from its own packet
// of the two, the one bit 9 already picks. The frozen tick's draw pointed every aliased object at its source's packet
// (layout_obj_model_draw.h), and calcLightSortListObjs scales the ambient row of each sorted object's packet by its
// lightColorScale, so the source's packet would be scaled again for each of them (Wander 4.41x, two at 2.1). Game
// memory: the hold puts it back.
inline void aom_photoOwnPackets() {
    const std::int32_t group =
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutDispObjGroup()));
    std::int32_t last = 0;
    for (std::int32_t o = ::kernel::isysGroupForFirst(group); o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(o)));
        if (lc == nullptr || lc->dispBlock.addr == 0)
            continue;
        const std::uint32_t bit9 = static_cast<std::uint32_t>((lc->dispBlock->dispFlags >> 9) & 1u);
        lc->dispBlock->currentPacket.addr = lc->dispBlock.addr + bit9 * 0x110u + 0x10u;
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
}

// The Scene tab's Wander, Agro and Colossus OFF: the game's access switch (SCRSetDispFlag's), whose link tree holds
// the weapons, mantle, reins and the colossus's armour; the hold puts it back.
inline void aom_photoHideObjects() {
    namespace pp = photoPanel;
    auto hideGroup = [](std::uint32_t group) {
        std::vector<std::int32_t> objs;
        std::int32_t last = 0;
        for (std::int32_t o = ::kernel::isysGroupForFirst(static_cast<std::int32_t>(group)); o != 0;
             o = ::kernel::isysGroupForNext(o))
            objs.push_back(last = o);
        if (last != 0)
            ::kernel::isysGroupForExit(last);
        for (const std::int32_t o : objs)
            ::manager::SetLayoutObjAccessSwitch(o, 0);
    };
    auto cellOf = [](std::uint32_t& g) { return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&g)); };
    if (pp::values()[pp::kWander] == 0) {
        hideGroup(cellOf(gcGlobal()->playerGroup));
        if (const std::int32_t p2 = aom_coopSecondPlayer())
            ::manager::SetLayoutObjAccessSwitch(p2, 0);
    }
    if (pp::values()[pp::kAgro] == 0) {
        hideGroup(cellOf(gcGlobal()->horseGroup));
        if (const std::int32_t h2 = aom_coopSecondHorse())
            ::manager::SetLayoutObjAccessSwitch(h2, 0);
        // The opening's and the ending's Agro is the horse type's demo object, outside the horse group.
        if (const std::uint32_t demo =
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::gamecore::gStatGetHorseDemoISYSObj()));
            demo != 0)
            ::manager::SetLayoutObjAccessSwitch(static_cast<std::int32_t>(demo), 0);
    }
    if (pp::values()[pp::kColossus] == 0)
        hideGroup(cellOf(gcGlobal()->bossGroup));
}

// Test harness (AOM_PHOTO_CAM starts the camera without opening the panel): the Scene tab's toggles at their defaults,
// so Wander, Agro and the colossus are drawn as when photo mode opens.
inline void aom_photoSceneDefaults() {
    namespace pp = photoPanel;
    for (const pp::Item& it : pp::tabItems(3))
        pp::values()[it.value] = it.e.def;
}

inline bool aom_photoModeOpen();  // photo_mode.h

// The panel's value of entry `k` as a fraction of its range: a bar's steps, or a list's labels.
inline float aom_photoPanelFraction(int k) {
    namespace pp = photoPanel;
    for (int t = 0; t < pp::kTabs; ++t)
        for (const pp::Item& it : pp::tabItems(t))
            if (it.value == k) {
                const int lo = it.e.labels.empty() ? it.e.lo : 0;
                const int hi = it.e.labels.empty() ? it.e.hi : static_cast<int>(it.e.labels.size()) - 1;
                return hi > lo ? static_cast<float>(pp::values()[k] - lo) / static_cast<float>(hi - lo) : 0.0f;
            }
    return 0.0f;
}

// runtime::presentPhotoFrame, before the pass: the image controls from the panel, in the ranges the user approved
// (the Photo mode preview canvas, PM_TABS); neutral while the panel is not open. A new photo mode session gets a new
// grain seed.
inline void aom_photoImageFromPanel() {
    namespace pp = photoPanel;
    if (::kernel::platform::photoCamera().passes == 0)
        ::kernel::photoImageReset();
    ::kernel::PhotoImage& p = ::kernel::photoImage();
    const std::uint32_t seed = p.seed;
    p = ::kernel::PhotoImage{};
    p.seed = seed;
    if (!aom_photoModeOpen())
        return;
    auto f = aom_photoPanelFraction;
    p.exposureEv = 4.0f * f(pp::kExposure) - 2.0f;
    p.contrast = 2.0f * f(pp::kContrast);
    p.saturation = 2.0f * f(pp::kSaturation);
    p.temperature = 2.0f * f(pp::kTemperature) - 1.0f;
    p.tint = 2.0f * f(pp::kTint) - 1.0f;
    p.filter = pp::values()[pp::kFilter];
    // HOST CHOICE: a mod's filter (photo.add_filter) is one of the game's filters with its Colour controls on top of
    // the player's: exposure added, contrast and saturation multiplied, temperature and tint added.
    if (const pp::ModFilter* mf = pp::modFilterAt(p.filter)) {
        p.filter = mf->base;
        p.exposureEv += mf->exposureEv;
        p.contrast *= mf->contrast;
        p.saturation *= mf->saturation;
        p.temperature += mf->temperature;
        p.tint += mf->tint;
    } else if (p.filter >= pp::kBuiltinFilters) {
        p.filter = 0;
    }
    p.bloom = 2.0f * f(pp::kBloom);
    p.fog = 2.0f * f(pp::kFog);
    p.vignette = f(pp::kVignette);
    p.grain = f(pp::kGrain);
    p.rollDeg = std::round(180.0f * f(pp::kRoll) - 90.0f);
    static const float kAspects[] = {0.0f,        16.0f / 9.0f, 4.0f / 3.0f, 3.0f / 2.0f, 1.0f,
                                     4.0f / 5.0f, 9.0f / 16.0f, 1.85f,       2.39f};
    const int a = pp::values()[pp::kAspect];
    p.aspect = a >= 0 && a < 9 ? kAspects[a] : 0.0f;
    // Focus: the approved stops (PM_TABS), 0 for infinity, spread over the entry's range.
    static const float kFocus[] = {1.0f, 2.0f, 3.0f, 5.0f, 8.0f, 12.0f, 20.0f, 30.0f, 50.0f, 80.0f, 120.0f, 0.0f};
    const int fi = static_cast<int>(std::lround(11.0f * f(pp::kFocus)));
    p.dof = pp::values()[pp::kDof] != 0;
    p.focusInv = kFocus[fi] > 0.0f ? 1.0f / kFocus[fi] : 0.0f;
}

// Fog strength, the GS colour fog: the current fog block's two rates moved so that every vertex's fog share
// (255 - F) is the strength times the game's. Game memory:
// the hold puts it back.
inline void aom_photoScaleColourFog(float s) {
    ::manager::FogCellParams* const cur = ::fogCurrentParams();
    if (s == 1.0f || cur == nullptr || cur->rate == 0.0f)
        return;
    const float x = 255.0f * (1.0f - s) / (2.0f * cur->rate);
    cur->nearRate = cur->nearRate * s + x;
    cur->farRate = cur->farRate * s + x;
}

// Bloom strength: the glow composite's alpha and its target, so the ease keeps the scaled value; fog strength, the
// front fog's alpha. Game memory: the hold puts both back.
inline void aom_photoScaleGlowAndFrontFog(float bloom, float fog) {
    auto scaled = [](std::int32_t v, float s, std::int32_t hi) {
        return static_cast<std::int32_t>(std::clamp(std::lround(static_cast<float>(v) * s), 0l, static_cast<long>(hi)));
    };
    if (bloom != 1.0f) {
        ::solarGlowLevel() = scaled(::solarGlowLevel(), bloom, 255);
        ::solarFlareFinalAlpha() = scaled(::solarFlareFinalAlpha(), bloom, 255);
    }
    if (fog != 1.0f) {
        std::int32_t* const frontFog = &::manager::genv()->imageBlock;
        frontFog[8] = scaled(frontFog[8], fog, 128);
    }
}

// The particle cards that turn with the camera through globalXformMatrix (particleBatchTransform, matrixSelect 1 and
// 2) read the two matrices particleCameraWaterSetup fills from doit_particle_manager, the simulation the pass does
// not run: filled here from the photo camera as it fills them, its water probe left as the frozen tick found it.
// Its last word, the underwater flag particleEffectDispatch shows or hides an effect by (the swim bubbles' light
// specks draw only under water), is taken from the flag the photo eye's ExecFogColMan just set, as it takes it.
// Game memory: the hold puts it back.
inline void aom_photoParticleCamera() {
    auto* const blk = reinterpret_cast<::manager::GlobalXformBlock*>(::globalXformMatrix());
    const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
    ::kernel::Mat4& view = *reinterpret_cast<::kernel::Mat4*>(blk->matrix00);
    ::kernel::iosCopyMatrix(view, *reinterpret_cast<const ::kernel::Mat4*>(ctx->viewMatrix));
    blk->matrix00[12] = blk->matrix00[13] = blk->matrix00[14] = 0.0f;
    ::kernel::iosTransposeMatrix(view, view);
    alignas(16) float dir[4];
    std::memcpy(dir, ctx->direction, sizeof dir);
    dir[1] = 0.0f;
    const float d = dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2];
    const float inv = d > 0.0f ? ::vu0::vrsqrt(1.0f, d) : 0.0f;
    for (int i = 0; i < 3; ++i)
        dir[i] *= inv;
    ::manager::create_original_view_matrix(reinterpret_cast<std::uint8_t*>(blk->matrix40), ::ZeroPoint, dir,
                                           ::YUnitVector);
    ::kernel::Mat4& level = *reinterpret_cast<::kernel::Mat4*>(blk->matrix40);
    ::kernel::iosTransposeMatrix(level, level);
    blk->fogUnderWater = (*::manager::getFogUnderWater() != 0) ? 1 : 0;
}

// Pelagia's death tendrils: each child of CreateDeathTentacle draws from its own script thread
// (waitOwnerThenLoopUpdate), which the pass does not run. At animeDelta 0 computeSteeringBlendWeights skips the AI
// tick and only draws, from the photo camera's ctx+0x1A0. The tentacle is the script object whose delete callback
// is enableAutoGetBossInterestPos (CreateDeathTentacle), in the groups execScript walks. Game memory: the hold puts
// it back.
inline void aom_photoDeathTendrils() {
    const std::uint32_t tentacleTag =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::enableAutoGetBossInterestPos);
    float& delta = gcGlobal()->animeDelta;
    const float keptDelta = delta;
    delta = 0.0f;
    std::uint32_t group = cell::manager::execScriptGroup;
    for (int g = 0; g < 16; ++g, group += 4u) {
        std::int32_t last = 0;
        for (std::int32_t o = ::kernel::isysGroupForFirst(static_cast<std::int32_t>(group)); o != 0;
             o = ::kernel::isysGroupForNext(o)) {
            last = o;
            const auto* const cls = reinterpret_cast<const ::manager::ScriptClassHeader*>(
                ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(o))));
            if (cls == nullptr || cls->deleteCallback != tentacleTag || cls->deleteCallbackArg == 0)
                continue;
            const auto* const work = ::kernel::ps2mem::ps2ptr<const ::gamecore::DeathTentacleWork>(
                static_cast<std::uint32_t>(cls->deleteCallbackArg));
            if (work->chainReady == 0)
                continue;
            for (std::uint32_t n = work->headNode.addr; n != 0u;
                 n = ::kernel::ps2mem::ps2ptr<::gamecore::DeathTentacleNodeWork>(n)->nextNode.addr)
                ::computeSteeringBlendWeights(::kernel::ps2mem::ps2ptr<std::uint8_t>(n));
        }
        if (last != 0)
            ::kernel::isysGroupForExit(last);
    }
    delta = keptDelta;
}

// fallenLeafMain's draw half (Pelagia's leaves): its bounds clipped against the context's +0x5A0, its two counts
// zeroed, the edit work's six values copied and its two draws. Its step (sampleGeometryPositions,
// updateAttractionForces, updateTimedWorkBlock) is left out: it draws random numbers at any animeDelta and can spawn
// nodes, so the leaves stay where the frozen tick left them.
inline void aom_photoFallenLeafDraw(SpecialEffectObj* obj) {
    using ::kernel::ps2mem::ps2ptr;
    const FallenLeafWork* const work = ps2ptr<FallenLeafWork>(static_cast<std::uint32_t>(obj->work));
    SpecialEffectSysWork* const sys = work->sys.get();
    SpecialEffectDef* const def = obj->def.get();
    const std::uintptr_t editData = getEditWorkInitData(def->editWorkDef);
    const SpecialEffectEditData* const edit = reinterpret_cast<const SpecialEffectEditData*>(editData);
    const ::kernel::ps2mem::BackRef<void> tag = def->groupRef;
    const std::int32_t sheet =
        tag.back() != 0 ? *ps2ptr<std::int32_t>(
                              static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&def->groupRef)) - tag.back())
                        : 0;
    std::uint32_t leafData = 0;
    if (sheet != 0 && sheet != DldSysUndefSymbol) {
        const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet));
        leafData = h->dataAdrs + tag.index() * h->type->recordSize;
    }
    alignas(16) float minCorner[4];
    alignas(16) float maxCorner[4];
    std::memcpy(minCorner, obj->pos, 16);
    std::memcpy(maxCorner, obj->pos, 16);
    const float m10 = ps2ptr<FallenLeafData>(leafData)->boundsMargin;
    const float m14 = edit->sizeMax;
    const bool grid = def->circleMode == 0;
    const float lowX = grid ? def->gridWidth * 0.5f : def->minRadius;
    const float lowZ = grid ? def->gridDepth * 0.5f : def->minRadius;
    const float highX = grid ? def->gridWidth * 0.5f : def->maxRadius;
    const float highZ = grid ? def->gridDepth * 0.5f : def->maxRadius;
    minCorner[0] = minCorner[0] - ((lowX + m10) + m14);
    minCorner[2] = minCorner[2] - ((lowZ + m10) + m14);
    maxCorner[0] = maxCorner[0] + ((highX + m10) + m14);
    maxCorner[2] = maxCorner[2] + ((highZ + m10) + m14);
    const std::uint32_t clipped =
        ::manager::clipByMinMaxCube(minCorner, maxCorner, ::manager::iosgluGetCameraContext()->matrix5A0);
    sys->activeCount = 0;
    sys->nodeDrawCount = 0;
    if (clipped != 0)
        return;
    sys->sizeMin = edit->sizeMin;
    sys->sizeMax = edit->sizeMax;
    sys->jitterStrength = edit->jitterStrength;
    sys->drag = edit->drag;
    sys->forceScale = edit->forceScale;
    sys->returnPull = edit->returnPull;
    const std::int32_t self = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(obj));
    const std::int32_t sysAddr = static_cast<std::int32_t>(work->sys.addr);
    const std::int32_t particles = static_cast<std::int32_t>(work->particles.addr);
    renderParticleEffectsVariant(self, sysAddr, static_cast<std::int64_t>(static_cast<std::uint32_t>(particles)),
                                 static_cast<std::int64_t>(editData),
                                 reinterpret_cast<const std::uint8_t*>(work->nodes.get()));
    renderParticleEffects(self, sysAddr, particles, reinterpret_cast<std::uint32_t*>(editData));
}

// arrowWaterMain's draw half (the rings round an arrow floating on water): its node count zeroed and
// renderParticleEffectsVariant. The rest (the spawns, the surface probe's round robin, the step, the latch and the
// slot timers) is left out: the step draws random numbers and turns the arrow.
inline void aom_photoArrowWaterDraw(SpecialEffectObj* obj) {
    const ArrowWaterWork* const work = ::kernel::ps2mem::ps2ptr<ArrowWaterWork>(static_cast<std::uint32_t>(obj->work));
    const std::uintptr_t editWork = getEditWorkInitData(obj->def->editWorkDef);
    work->sys->nodeDrawCount = 0;
    renderParticleEffectsVariant(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(obj)),
                                 static_cast<std::int32_t>(work->sys.addr),
                                 static_cast<std::int64_t>(work->particles.addr), static_cast<std::int64_t>(editWork),
                                 reinterpret_cast<const std::uint8_t*>(work->nodes.get()));
}

// The special-effect manager's draws, which updateSpecialEffectManager makes after disp_particle_manager in the
// particle task, so a pass that skips the manager draws none: each object of the group in the group's order, from
// the photo camera, at animeDelta 0. Hydrus's fin sparks run dischargeMain itself: at delta 0 its ring slots keep the
// angles the frozen tick rolled and no random number is drawn. The leaves and the arrow's rings run only their
// functions' draw halves. Game memory: the hold puts it back.
inline void aom_photoSpecialEffects() {
    namespace nr = ::kernel::name_registry;
    float& delta = gcGlobal()->animeDelta;
    const float keptDelta = delta;
    delta = 0.0f;
    std::int32_t last = 0;
    for (std::int32_t o = ::kernel::isysGroupForFirst(
             static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->specialEffectGroup)));
         o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        auto* const obj = ::kernel::ps2mem::ps2ptr<SpecialEffectObj>(static_cast<std::uint32_t>(o));
        const std::int32_t fn = nr::functionOf(obj->def->updateFunc);
        if (fn == nr::fn::gamecore::dischargeMain)
            dischargeMain(reinterpret_cast<std::uint8_t*>(obj));
        else if (fn == nr::fn::gamecore::fallenLeafMain)
            aom_photoFallenLeafDraw(obj);
        else if (fn == nr::fn::gamecore::arrowWaterMain)
            aom_photoArrowWaterDraw(obj);
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    delta = keptDelta;
}

// Full split, in the other half's scope: the special effects culled and faded by that half's camera. fallenLeafMain
// draws its rings before renderParticleEffects sets each leaf's alpha, and skips a leaf whose alpha is negative, so the
// leaves out of this camera's reach are marked first.
inline void aom_coopOtherViewSpecialEffects() {
    using ::kernel::ps2mem::ps2ptr;
    const float* const eye = ::manager::iosgluGetCameraContext()->position;
    std::int32_t last = 0;
    for (std::int32_t o = ::kernel::isysGroupForFirst(
             static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->specialEffectGroup)));
         o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        const auto* const obj = ps2ptr<SpecialEffectObj>(static_cast<std::uint32_t>(o));
        if (::kernel::name_registry::functionOf(obj->def->updateFunc) !=
            ::kernel::name_registry::fn::gamecore::fallenLeafMain)
            continue;
        const FallenLeafWork* const work = ps2ptr<FallenLeafWork>(static_cast<std::uint32_t>(obj->work));
        const float reach = work->sys->editData->drawDistance;
        SpecialEffectParticle* const leaf = work->particles.get();
        for (std::int32_t i = 0; i < work->sys->particleCount; ++i) {
            const float d[3] = {eye[0] - leaf[i].pos[0], eye[1] - leaf[i].pos[1], eye[2] - leaf[i].pos[2]};
            leaf[i].alpha = d[0] * d[0] + d[1] * d[1] + d[2] * d[2] < reach * reach ? 0.0f : -1.0f;
        }
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    aom_photoSpecialEffects();
}

// The draw steps of one tick, in the scheduler's order: st_gpframeinit's graphFrameInit (frame delta 0), the
// camera, particle_task's ptclmanFrameInit, disp_particle_manager and the special effects, st_disp's
// DispDispObjGroupModel, st_gpframefinish at the frozen fade and demo-bar values, and iFinish's texTransResolve.
// Not run: the frame clock (iStart), InitLayoutObjMatrix (its flip already chose the matrices the frozen tick
// wrote), the light colour manager, the particle simulation, windowDraw, calcFadeParam and the frame counters.
inline void aom_photoDrawPass() {
    std::uint8_t* const ctx =
        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(::manager::g_cameraContextArray[0]));
    std::uint8_t* const camObj = static_cast<std::uint8_t*>(get_main_cameraman_camera_obj());
    if (ctx == nullptr || camObj == nullptr)
        return;
    aom_photoPlaceEye();
    ::manager::graphFrameInit(0.0f);
    aom_photoZoomView(camObj);
    aom_photoComposeCameraAtRest(ctx, camObj);
    // The fog colour manager from the photo eye, as gameLoopCameraObjectUpdate runs it after the camera: its volumes
    // set the underwater flag (refractionEnd's in-water draw) and the fog. The ease timer is zeroed so the still
    // shows the fog this eye settles on, not one frame of the ease from the frozen tick's. It tests the camera
    // object's eye and direction (+0x1E0, +0x1F0), which aom_photoComposeCamera leaves at the frozen camera's: the
    // photo pose is put there for the call.
    {
        float* const pose = reinterpret_cast<float*>(camObj + 0x1e0);
        float kept[8];
        std::memcpy(kept, pose, sizeof kept);
        const ::kernel::platform::PhotoCamera& pc = ::kernel::platform::photoCamera();
        const float cp = std::cos(pc.pitch);
        const float set[8] = {
            pc.eye[0], pc.eye[1], pc.eye[2], kept[3], cp * std::sin(pc.yaw), std::sin(pc.pitch), cp * std::cos(pc.yaw),
            kept[7]};
        std::memcpy(pose, set, sizeof set);
        ::fogInterpTimer() = 0;
        ::manager::ExecFogColMan(static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(camObj)));
        std::memcpy(pose, kept, sizeof kept);
    }
    aom_photoScaleColourFog(::kernel::photoImage().fog);
    // cameraBlur measures the move from its saved look-at, which the hold puts back to the frozen camera's every
    // frame: a camera held at the photo pose has its own look-at saved and no blur history.
    ::manager::gluGetLookAtPosition(::cameraBlurSavedLookAt(), ::blurDistArray());
    for (int i = 0; i < 8; ++i)
        (&::cameraBlurIntensity())[i] = 0.0f;
    aom_photoOwnPackets();
    aom_photoHideObjects();
    aom_photoParticleCamera();
    ::manager::ptclmanFrameInit();
    ::manager::disp_particle_manager();
    aom_photoSpecialEffects();
    if (static_cast<float>(getFadeValue()) != 1.0f)
        ::manager::DispDispObjGroupModel(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(camObj)));
    aom_photoDeathTendrils();
    // HUD ON: the frozen tick's gauges and captions, as their threads drew them (gs_path1_backend.h replayHud), and a
    // cutscene's demo bars; HUD OFF takes the letterbox away with the subtitles.
    const bool hud = photoPanel::values()[photoPanel::kHud] != 0;
    if (hud)
        ::kernel::getGsPath1Backend().replayHud();
    auto* const fade = screenFadeParam();
    auto* const bars = demoBarFadeParam();
    ::manager::setFadeLayer(fade->layer);
    ::manager::fadeScreen(fade->currentValue);
    if (hud)
        ::manager::drawDemoBar(bars->currentValue, 27, 64);
    aom_photoScaleGlowAndFrontFog(::kernel::photoImage().bloom, ::kernel::photoImage().fog);
    ::manager::graphFrameFinish();
    ::manager::texTransResolve();
    ++::kernel::platform::photoCamera().passes;
}

// Each drawn model's last LOD tier, bits 40..42 of its DispModelClass word at +0x250, which modelClipSolid and
// modelClipSkin read for their hysteresis. The hold keeps the tier the photo camera chose, so a held pose settles
// on the tier the game reaches after a few frames at that camera.
inline void aom_photoLodTiers(std::vector<std::pair<std::uint64_t*, std::uint64_t>>& out) {
    out.clear();
    const std::int32_t group =
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutDispObjGroup()));
    std::int32_t last = 0;
    for (std::int32_t o = ::kernel::isysGroupForFirst(group); o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(o)));
        if (lc == nullptr || lc->dispBlock.addr == 0)
            continue;
        std::uint64_t* const w = reinterpret_cast<std::uint64_t*>(&lc->dispBlock->scale);
        out.emplace_back(w, *w & kPhotoLodTierBits);
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
}

// AOM_PHOTO_DIFF's names: the structures of the drawn objects, so a changed address reads as structure + offset.
struct PhotoDiffRange {
    std::uintptr_t lo, hi;
    const char* what;
    std::uint32_t obj;
};
inline std::vector<PhotoDiffRange>& aom_photoDiffRanges() {
    static std::vector<PhotoDiffRange> r;
    return r;
}
inline void aom_photoDiffIndex() {
    std::vector<PhotoDiffRange>& r = aom_photoDiffRanges();
    r.clear();
    auto add = [&](std::uintptr_t a, std::size_t n, const char* what, std::int32_t o) {
        if (a != 0 && a != 0xDEADFACEu)
            r.push_back({a, a + n, what, static_cast<std::uint32_t>(o)});
    };
    const std::int32_t group =
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutDispObjGroup()));
    std::int32_t last = 0;
    for (std::int32_t o = ::kernel::isysGroupForFirst(group); o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(o)));
        if (lc == nullptr)
            continue;
        add(reinterpret_cast<std::uintptr_t>(lc), sizeof(::manager::LayoutClass), "LayoutClass", o);
        add(lc->sortObj, 0xF0, "sortObj", o);
        add(lc->dispBlock.addr, sizeof(::manager::DispModelClass), "DispModelClass", o);
        add(lc->posPtr.addr, 16, "pos", o);
        add(lc->quatPtr.addr, 16, "quat", o);
        add(lc->nodeMatrices2.addr, static_cast<std::size_t>(lc->nbNodes > 0 ? lc->nbNodes : 0) * 0x40, "nodeMatrices2",
            o);
        if (::manager::CharacterClass* const cc =
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(o))))
            add(reinterpret_cast<std::uintptr_t>(cc), sizeof(::manager::CharacterClass), "CharacterClass", o);
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
}
inline void aom_photoDiffNamePrint(std::uintptr_t a) {
    for (const PhotoDiffRange& x : aom_photoDiffRanges())
        if (a >= x.lo && a < x.hi) {
            std::fprintf(stderr, " %s+0x%llx obj=0x%08x\n", x.what, static_cast<unsigned long long>(a - x.lo), x.obj);
            return;
        }
    std::fprintf(stderr, "\n");
}

}  // namespace gamecore
