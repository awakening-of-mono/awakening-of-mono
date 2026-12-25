#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include "../../animation/anim_control_entities_decls.h"
#include "../../render/lws_texture_setup.h"           // Canonical _SCRSetupLWS declaration
#include "../../../kernel/memory/ps2_memory.h"        // ps2ptr for the layout-class base, which can be 0
#include "../../../kernel/math/ios_math_constants.h"  // ::YUnitVector / ::XUnitVector / ::IdentityQuaternion
#include "../../../kernel/isys/xff_import_backend.h"
#include "arrow_thrust.h"
#include "../../math/matrix_from_direction.h"
#include "../../effects/projectile_trail.h"
#include "../../effects/arrow_water.h"
#include "../../../manager/geometry/geometry_pointer_struct.h"
#include "../../horse/entity_constraint_resolve.h"
#include "arrow_list_state_machine.h"
#include "../../boss/coop_colossus_target_backend.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "arrow_node_struct.h"

inline uint32_t arrowFilter(int32_t collResult);
inline void releaseArrowNode(uint32_t node);
inline float getValueInterp(float fromValue, float toValue, float total, float current);
namespace gamecore {
inline bool aom_coopFriendlyArrow(std::uint32_t arrowObj, const float* from, const float* to,
                                  ::manager::GeometryPointer* geo,
                                  bool hit);  // link/bridges/coop_friendly_fire.h
}

namespace gamecore {
inline void GetScaleQuaternion(float scale, float* out, const float* q);
inline void GetAdjustQuaternion(float newAngle, float* out, const float* q);

// Exact port of setArrowTrailDisp (RETAIL GAMECORE 0x40134AA0), unnamed FUN_40134aa0
// Name invented: not in the binary
// UPGRADED: mods -- setArrowTrailDisp is hookable
inline void setArrowTrailDisp(ArrowNode* node) {
    AOM_MOD_HOOK(setArrowTrailDisp, node);
    node->trailDisp = 1;
}

// Exact port of arrowEnterWater (RETAIL GAMECORE 0x40133E98), unnamed FUN_40133e98
// Name invented: not in the binary
// UPGRADED: mods -- arrowEnterWater is hookable
inline void arrowEnterWater(ArrowNode* node, ::manager::GeometryPointer* geo) {
    AOM_MOD_HOOK(arrowEnterWater, node, geo);
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    constexpr std::uint32_t kZeroPointPs2 = cell::kernel::ZeroPoint;
    constexpr std::uint32_t kIdentityQuaternionPs2 = cell::kernel::IdentityQuaternion;

    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x60, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    float* const nodeGeom = reinterpret_cast<float*>(sp + 0x10);
    float* const surfacePos = reinterpret_cast<float*>(sp + 0x50);
    const std::uint32_t spW = static_cast<std::uint32_t>(s_frame);

    ::manager::GetGeometryPointerPosition(surfacePos, geo);
    node->waterSurfaceY = surfacePos[1];
    ::manager::SetLayoutObjAccessSwitchThisObjOnly(ps2ptr<std::uint8_t>(node->layoutObj), 1);
    ::manager::SetGeometryPointerNodePosState(
        reinterpret_cast<::manager::GeometryPointer*>(nodeGeom), static_cast<std::int32_t>(node->layoutObj), 0,
        const_cast<float*>(::IdentityQuaternion), const_cast<float*>(::ZeroPoint));
    ::kernel::GetStabYRotQuaternion(reinterpret_cast<float*>(sp), node->rotQuat);

    const std::uint64_t splash = ::gamecore::_SCRSetupLWS(rd32(resolveImport("ScriptAnimationObjDef_ARROW_EFF_WATER")),
                                                          0, spW + 80u, kIdentityQuaternionPs2, 0);
    ::_SCRStartLWS(splash, -1, 3, 0);

    node->inWater = 1;
    node->hitKind = -1;
    const std::uint32_t lws = node->lws;
    if (lws != 0 && node->lwsEnded == 0)
        ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(lws));
    node->lws = 0;
    node->lwsEnded = 0;

    const std::uint64_t bubble = ::gamecore::_SCRSetupLWS(rd32(resolveImport("ScriptAnimationObjDef_ARROW_EFF_BUBBLE")),
                                                          spW + 16u, kZeroPointPs2, kIdentityQuaternionPs2, 0);
    node->lws = static_cast<std::uint32_t>(bubble);
    ::_SCRStartLWS(bubble, -1, 5, 0);
}
}  // namespace gamecore

// Exact port of arrowProjectileUpdateLoop (RETAIL GAMECORE 0x40131C68), unnamed FUN_40131c68
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012DAF0 -- 0xD0 node with one layout object, s16 state at +0xA0, water (state 6) and falling (state 8) arms, the trail drawn by a sub-disp hook
// UPGRADED: coop -- an arrow's camera work goes to the player who shot it; with coop_friendly_fire a flying arrow that meets the other player is spent on that player
// UPGRADED: mods -- arrowProjectileUpdateLoop is hookable
inline void arrowProjectileUpdateLoop() {
    AOM_MOD_HOOK(arrowProjectileUpdateLoop);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;

    constexpr std::uint32_t kZeroPointPs2 = cell::kernel::ZeroPoint;

    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x80, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);
    std::uint8_t* const sp10 = sp + 0x10;
    std::uint8_t* const sp20 = sp + 0x20;
    std::uint8_t* const sp30 = sp + 0x30;
    float* const sp40 = reinterpret_cast<float*>(sp + 0x40);
    std::uint8_t* const sp50 = sp + 0x50;
    float* const sp60 = reinterpret_cast<float*>(sp + 0x60);
    std::uint8_t* const sp70 = sp + 0x70;
    const std::uint32_t spW = static_cast<std::uint32_t>(s_frame);
    std::uint8_t* const s7 = sp10;
    std::uint8_t* const s6 = sp20;

    auto F = [](std::uintptr_t a) -> float& { return *reinterpret_cast<float*>(a); };
    auto W = [](std::uintptr_t a) -> std::uint32_t& { return *reinterpret_cast<std::uint32_t*>(a); };
    auto P = [](std::uint32_t a) { return reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(a)); };
    auto normQ = [](void* p) {
        const vec4f q = load(p);
        vec4f s = vmul(q, q);
        s.x = vaddbc_y(s, s).x;
        s.x = vaddbc_z(s, s).x;
        s.x = vaddbc_w(s, s).x;
        store(p, vmulq(q, vrsqrt(VF00.w, s.x)));
    };
    auto dotNegative = [](const void* a, const void* b) {
        vec4f s = vmul(load(a), load(b));
        s.x = vaddbc_y(s, s).x;
        s.x = vaddbc_z(s, s).x;
        s.x = vaddbc_w(s, s).x;
        return std::signbit(s.x);
    };
    auto negate = [](void* p) { store(p, vmulbc_x(load(p), qmtc2(-1.0f))); };
    auto blend = [](vec4f a, vec4f b, float t) {
        const vec4f tv = qmtc2(t);
        const vec4f mt = {0.0f, 0.0f, 0.0f, vsubbc_x(VF00, tv).w};
        return vmaddbc_w(vmulabc_x(a, tv), b, mt);
    };
    auto buildMatrix = [&](::manager::LayoutClass* lc) {
        ::kernel::Mat4* const mat = lc->nodeMatrices2.get();
        vec4f r0, r1, r2;
        quat_matrix_rows(load(lc->quatPtr.get()), r0, r1, r2);
        store(mat->m[0], r0);
        store(mat->m[1], r1);
        store(mat->m[2], r2);
        store(mat->m[3], vmove_w(load(lc->posPtr.get()), VF00));
    };
    auto releaseLws = [](::gamecore::ArrowNode* n) {
        const std::uint32_t lws = n->lws;
        if (lws != 0 && n->lwsEnded == 0)
            ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(lws));
        n->lws = 0;
        n->lwsEnded = 0;
    };
    auto player = [](::gamecore::ArrowNode* n) {
        return ::gamecore::coopArrowShooter(
            n->layoutObj, static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(
                              static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));
    };
    auto trail = [](::gamecore::ArrowNode* n) {
        if (n->inWater == 0)
            ::gamecore::setArrowTrailDisp(n);
    };

    const std::int32_t scriptId = ::kernel::isysGetThisSubThread();

    std::uintptr_t node = 0;
    ::gamecore::ArrowNode* arrow = nullptr;
    std::uintptr_t lcA = 0;
    ::manager::LayoutClass* lcAObj = reinterpret_cast<::manager::LayoutClass*>(lcA);
    std::uint32_t next = 0;
    std::int32_t state = 0;
    std::uint8_t* geo = nullptr;
    float* vel = nullptr;
    float thr = 0.0f;
    std::int32_t hit = 0;

    for (;;) {  // 40131cb8
        node = W(cell::gamecore::arrowActiveHead);
        if (node != 0) {
            do {  // 40131cc8
                arrow = ps2ptr<::gamecore::ArrowNode>(static_cast<std::uint32_t>(node));
                lcA =
                    reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<std::uint8_t>(arrow->layoutObj)));
                lcAObj = reinterpret_cast<::manager::LayoutClass*>(lcA);
                next = arrow->next.addr;
                arrow->age += F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animeDelta));
                if (F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animeDelta)) == 0.0f) {
                    trail(arrow);
                } else {
                    state = arrow->state;
                    bool redispatch;
                    do {  // 40131d10
                        redispatch = false;
                        if (static_cast<std::uint32_t>(state) < 10u) {
                            switch (state) {
                            case ::gamecore::kArrowStateFlight:  // 40131d38
                                ::gamecore::processSubObjectPair(arrow);
                                vel = arrow->velocity;
                                if (arrow->inWater == 0) {
                                    const float dt = F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta));
                                    store(P(lcAObj->posPtr.addr), vmove_w(vadd(vmulbc_x(load(vel), qmtc2(dt)),
                                                                               load(P(lcAObj->prevPosPtr.addr))),
                                                                          VF00));
                                    if (arrow->straightTime * arrow->powerRatio < arrow->age) {
                                        arrow->dropping = 1;
                                        arrow->velocity[1] = arrow->velocity[1] + dt * -0x1.d66664p+3f;
                                    }
                                    store(sp, normalize3(load(vel)));
                                    ::kernel::GetQuaternionByAxisDirZY(
                                        arrow->rotQuat, reinterpret_cast<const float*>(sp), ::YUnitVector);
                                } else {
                                    store(vel, vmulbc_xyz_x(load(vel), qmtc2(0x1.333332p-2f)));
                                    const float dt = F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta));
                                    store(P(lcAObj->posPtr.addr), vmove_w(vadd(vmulbc_x(load(vel), qmtc2(dt)),
                                                                               load(P(lcAObj->prevPosPtr.addr))),
                                                                          VF00));
                                }

                                geo = reinterpret_cast<std::uint8_t*>(&arrow->geometryPointer);
                                ::gamecore::getArrowPos(player(arrow),
                                                        reinterpret_cast<const float*>(P(lcAObj->posPtr.addr)));
                                ::gamecore::getArrowInfo(player(arrow), 1);
                                hit = ::gamecore::SCRGetCollisionCallBack(
                                    reinterpret_cast<::manager::GeometryPointer*>(geo),
                                    reinterpret_cast<std::uint64_t*>(P(lcAObj->prevPosPtr.addr)),
                                    reinterpret_cast<std::uint64_t*>(P(lcAObj->posPtr.addr)),
                                    reinterpret_cast<void*>(&gcGlobal()->arrowColiGroup),
                                    reinterpret_cast<void*>(&arrowFilter), nullptr);
                                if (arrow->inWater == 0 &&
                                    ::gamecore::aom_coopFriendlyArrow(
                                        arrow->layoutObj, reinterpret_cast<const float*>(P(lcAObj->prevPosPtr.addr)),
                                        reinterpret_cast<const float*>(P(lcAObj->posPtr.addr)),
                                        reinterpret_cast<::manager::GeometryPointer*>(geo), hit != 0)) {
                                    ::gamecore::getArrowInfo(player(arrow), 0);
                                    arrow->state = ::gamecore::kArrowStateRelease;
                                } else {
                                    if (arrow->inWater == 0) {
                                        if (hit != 0)
                                            ::manager::GetGeometryPointerPosition(
                                                reinterpret_cast<float*>(sp50),
                                                reinterpret_cast<::manager::GeometryPointer*>(geo));
                                        else
                                            std::memcpy(sp50, P(lcAObj->posPtr.addr), 16);
                                        if (::gamecore::tryFillBufferProcess(
                                                reinterpret_cast<::manager::GeometryPointer*>(s7),
                                                P(lcAObj->prevPosPtr.addr), sp50,
                                                reinterpret_cast<const std::uint8_t*>(&gcGlobal()->arrowColiGroup)) !=
                                            0) {
                                            const char* const eff = (arrow->kind == ::gamecore::kArrowKindHarpoon)
                                                                        ? "ScriptRequestEffectDef_HARPOONHIT"
                                                                        : "ScriptRequestEffectDef_BOWHIT";
                                            ::manager::ExecEff(rd32(resolveImport(eff)), 0,
                                                               static_cast<std::uint32_t>(scriptId), 0,
                                                               static_cast<std::uint64_t>(spW + 16u));
                                            ::gamecore::arrowEnterWater(
                                                arrow, reinterpret_cast<::manager::GeometryPointer*>(s7));
                                        }
                                    }
                                    if (hit != 0) {
                                        // 40131f54: the hit
                                        ::manager::ConvertGeometryPointerZNormalMode(
                                            reinterpret_cast<::manager::GeometryPointer*>(geo),
                                            reinterpret_cast<const ::manager::GeometryPointer*>(geo));
                                        {
                                            const char* const eff = (arrow->kind == ::gamecore::kArrowKindHarpoon)
                                                                        ? "ScriptRequestEffectDef_HARPOONHIT"
                                                                        : "ScriptRequestEffectDef_BOWHIT";
                                            ::manager::ExecEff(
                                                rd32(resolveImport(eff)), 0, static_cast<std::uint32_t>(scriptId), 0,
                                                static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(geo)));
                                        }
                                        arrow->hitKind = 0;
                                        ::manager::GetGeometryPointerQuaternion(
                                            reinterpret_cast<float*>(s7),
                                            reinterpret_cast<::manager::GeometryPointer*>(geo));
                                        ::manager::GetGeometryPointerPosition(
                                            reinterpret_cast<float*>(s6),
                                            reinterpret_cast<::manager::GeometryPointer*>(geo));
                                        ::kernel::DivQuaternion(arrow->hitLocalQuat, arrow->rotQuat,
                                                                reinterpret_cast<const float*>(s7));
                                        normQ(arrow->hitLocalQuat);
                                        releaseLws(arrow);

                                        if ((::gamecore::nico_GetGeometryPointerAttr(geo) & 1u) == 1u) {
                                            if (arrow->inWater == 0) {
                                                const std::uint32_t kind = static_cast<std::uint32_t>(arrow->kind);
                                                bool attacked = false;
                                                if (kind == ::gamecore::kArrowKindBow ||
                                                    kind == ::gamecore::kArrowKindSoundBow) {
                                                    if ((::gamecore::nico_GetGeometryPointerAttr(geo) &
                                                         ::manager::kCollisionAttrEtcMask) !=
                                                        ::manager::kCollisionEtcArrowNoDamage) {
                                                        const std::int32_t target = ::manager::GetGeometryPointerObject(
                                                            reinterpret_cast<::manager::GeometryPointer*>(geo));
                                                        ::manager::SendCharaAttackMsg(
                                                            static_cast<float>(arrow->dropping),
                                                            static_cast<std::int32_t>(arrow->layoutObj), target,
                                                            reinterpret_cast<::manager::GeometryPointer*>(geo),
                                                            (arrow->kind == ::gamecore::kArrowKindBow)
                                                                ? ::manager::kDamageWeaponBow
                                                                : ::manager::kDamageWeaponWhistleBow);
                                                        attacked = true;
                                                    }
                                                } else if (kind == ::gamecore::kArrowKindHarpoon ||
                                                           kind == ::gamecore::kArrowKindBombBow) {
                                                    const std::int32_t target = ::manager::GetGeometryPointerObject(
                                                        reinterpret_cast<::manager::GeometryPointer*>(geo));
                                                    ::manager::SendCharaAttackMsg(
                                                        -1.0f, static_cast<std::int32_t>(arrow->layoutObj), target,
                                                        reinterpret_cast<::manager::GeometryPointer*>(geo),
                                                        (kind == ::gamecore::kArrowKindHarpoon)
                                                            ? ::manager::kDamageWeaponHarpoon
                                                            : ::manager::kDamageWeaponExplosiveBow);
                                                    attacked = true;
                                                }
                                                if (attacked &&
                                                    (::gamecore::nico_GetGeometryPointerAttr(geo) & 8u) == 8u)
                                                    arrow->hitKind = 1;
                                            }
                                        } else if ((::gamecore::nico_GetGeometryPointerAttr(geo) & 8u) == 8u) {
                                            const std::uint32_t kind = static_cast<std::uint32_t>(arrow->kind);
                                            const int mode = (kind == ::gamecore::kArrowKindBow)
                                                                 ? ::manager::kDamageWeaponBow
                                                             : (kind == ::gamecore::kArrowKindSoundBow)
                                                                 ? ::manager::kDamageWeaponWhistleBow
                                                             : (kind == ::gamecore::kArrowKindBombBow)
                                                                 ? ::manager::kDamageWeaponExplosiveBow
                                                             : (kind == ::gamecore::kArrowKindHarpoon)
                                                                 ? ::manager::kDamageWeaponHarpoon
                                                                 : 0;
                                            if (mode != 0) {
                                                const std::int32_t target = ::manager::GetGeometryPointerObject(
                                                    reinterpret_cast<::manager::GeometryPointer*>(geo));
                                                ::manager::SendCharaAttackMsg(
                                                    -1.0f, static_cast<std::int32_t>(arrow->layoutObj), target,
                                                    reinterpret_cast<::manager::GeometryPointer*>(geo), mode);
                                            }
                                            arrow->hitKind = 1;
                                        } else {
                                            switch (::gamecore::nico_GetGeometryPointerAttr(geo) &
                                                    ::manager::kCollisionAttrMaterialMask) {
                                            case ::manager::kCollisionMaterialGrass:
                                            case ::manager::kCollisionMaterialSoil:
                                            case ::manager::kCollisionMaterialWood:
                                            case ::manager::kCollisionMaterialSand:
                                            case ::manager::kCollisionMaterialLeaf:
                                            case ::manager::kCollisionMaterialSwamp:
                                            case ::manager::kCollisionMaterialGrassLong:
                                                arrow->hitKind = 1;
                                                break;
                                            default:
                                                break;
                                            }
                                        }

                                        {  // 401322fc: the hit animation
                                            const std::uint32_t kind = static_cast<std::uint32_t>(arrow->kind);
                                            const std::int32_t hk = arrow->hitKind;
                                            const std::uint32_t nodeW = static_cast<std::uint32_t>(node);
                                            if (kind == ::gamecore::kArrowKindBow ||
                                                kind == ::gamecore::kArrowKindHarpoon) {
                                                if (hk == 0) {
                                                    const std::uint64_t lws = ::gamecore::_SCRSetupLWS(
                                                        rd32(resolveImport(
                                                            kind == ::gamecore::kArrowKindBow
                                                                ? "ScriptAnimationObjDef_ARROW_REBOUND"
                                                                : "ScriptAnimationObjDef_HARPOON_REBOUND")),
                                                        0, spW + 32u, nodeW, 0);
                                                    ::_SCRStartLWS(lws, -1, 3, 0);
                                                } else if (hk == 1) {
                                                    const std::uint64_t lws = ::gamecore::_SCRSetupLWS(
                                                        rd32(resolveImport(kind == ::gamecore::kArrowKindBow
                                                                               ? "ScriptAnimationObjDef_ARROW_HIT"
                                                                               : "ScriptAnimationObjDef_HARPOON_HIT")),
                                                        nodeW + 0x50u, kZeroPointPs2, nodeW + 0x10u, 0);
                                                    arrow->lws = static_cast<std::uint32_t>(lws);
                                                    ::_SCRStartLWS(lws, -1, 3,
                                                                   static_cast<std::int32_t>(nodeW + 0x9Cu));
                                                }
                                            } else if (kind == ::gamecore::kArrowKindBombBow) {
                                                if (hk >= 0 && hk < 2) {
                                                    const std::uint32_t expHit = W(cell::gamecore::arrowExpHitLws);
                                                    if (::manager::GetScriptAnimationClass(ps2ptr<std::uint8_t>(expHit))
                                                            ->playMode != 1)
                                                        ::_SCRStartLWS(W(cell::gamecore::arrowExpHitLws), -1, 1, 0);
                                                    ::gamecore::SCRSetLWSGeometry(
                                                        W(cell::gamecore::arrowExpHitLws), 0,
                                                        reinterpret_cast<std::uint64_t*>(s6),
                                                        reinterpret_cast<std::uint64_t*>(arrow->rotQuat));
                                                    ::_SCRStartLWS(W(cell::gamecore::arrowExpHitLws), -1, 6, 0);
                                                }
                                            } else if (kind == ::gamecore::kArrowKindSoundBow) {
                                                if (hk >= 0 && hk < 2) {
                                                    const std::uint64_t lws = ::gamecore::_SCRSetupLWS(
                                                        rd32(
                                                            resolveImport("ScriptAnimationObjDef_ARROW_SOUND_REBOUND")),
                                                        0, spW + 32u, nodeW, 0);
                                                    ::_SCRStartLWS(lws, -1, 3, 0);
                                                }
                                            }
                                        }
                                        if (static_cast<std::uint32_t>(arrow->hitKind) < 2u) {  // 4013249c
                                            ::manager::SetLayoutObjAccessSwitchThisObjOnly(
                                                ps2ptr<std::uint8_t>(arrow->layoutObj), 0);
                                            ::manager::LayoutClass* const lc =
                                                ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(arrow->layoutObj));
                                            std::memcpy(P(lc->posPtr.addr), s6, 16);
                                            ::gamecore::arrowListStateMachine(arrow);
                                            ::gamecore::buildMatrixFromDirection(
                                                static_cast<std::int32_t>(arrow->layoutObj), arrow);
                                            ::gamecore::copySubObjectData(arrow);
                                            state = arrow->state;
                                            redispatch = true;
                                            break;
                                        }
                                        ::gamecore::getArrowInfo(player(arrow), 0);
                                    }

                                    // 40132500
                                    if (20.0f < arrow->age) {
                                        ::gamecore::getArrowInfo(player(arrow), 0);
                                        arrow->state = ::gamecore::kArrowStateRelease;
                                    } else {
                                        if (arrow->inWater != 0) {
                                            if (vsqrt(dot3(load(vel), load(vel))) < 0x1.999998p-4f) {
                                                arrow->state = ::gamecore::kArrowStateFloating;
                                                arrow->stateTime = 0.0f;
                                                arrow->floatStartY = F(lcAObj->posPtr.addr + 4u);
                                                {
                                                    const float r = ::kernel::iosGetRandom() * 7.5f;
                                                    arrow->floatTurnSpeed = (r + r) - 7.5f;
                                                }
                                                std::memcpy(sp50, P(lcAObj->posPtr.addr), 16);
                                                *reinterpret_cast<float*>(sp50 + 0x4) += 50.0f;
                                                releaseLws(arrow);
                                                if (::gamecore::tryFillBufferProcess(
                                                        reinterpret_cast<::manager::GeometryPointer*>(s7), sp50,
                                                        P(lcAObj->posPtr.addr),
                                                        reinterpret_cast<const std::uint8_t*>(
                                                            &gcGlobal()->arrowColiGroup)) != 0) {
                                                    ::manager::GetGeometryPointerPosition(
                                                        sp60, reinterpret_cast<::manager::GeometryPointer*>(s7));
                                                    arrow->waterSurfaceY = sp60[1];
                                                } else {
                                                    arrow->state = ::gamecore::kArrowStateFalling;
                                                }
                                            }
                                        }
                                    }
                                }
                                // 40132640
                                ::gamecore::buildMatrixFromDirection(static_cast<std::int32_t>(arrow->layoutObj),
                                                                     arrow);
                                ::gamecore::copySubObjectData(arrow);

                                trail(arrow);  // 40132654
                                break;
                            case ::gamecore::kArrowStateRebound:
                            case ::gamecore::kArrowStateBombHit:  // 40132670 / 40133008
                                thr = (state == ::gamecore::kArrowStateRebound) ? 3.0f : 30.0f;
                                arrow->stateTime =
                                    arrow->stateTime + F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta));
                                if (thr <= arrow->stateTime)
                                    arrow->state = ::gamecore::kArrowStateRelease;
                                break;
                            case ::gamecore::kArrowStateStuck:
                            case ::gamecore::kArrowStateHarpoonStuck:  // 40133020
                                arrow->stateTime =
                                    arrow->stateTime + F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta));
                                ::resolveEntityConstraint(arrow);
                                if (::manager::GetLayoutClass(ps2ptr<std::uint8_t>(arrow->layoutObj))
                                        ->hasGeometryPointer == 0) {
                                    if (arrow->lws == 0 || ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(arrow->lws))
                                                                   ->hasGeometryPointer == 0) {
                                        arrow->state = ::gamecore::kArrowStateRelease;
                                        break;
                                    }
                                }
                                if (180.0f <= arrow->stateTime) {
                                    arrow->state = ::gamecore::kArrowStateFalling;
                                    arrow->stateTime = 0.0f;
                                    releaseLws(arrow);
                                }
                                break;
                            case ::gamecore::kArrowStateFloating:  // 401326a0
                                arrow->stateTime =
                                    arrow->stateTime + F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta));
                                if (F(lcAObj->posPtr.addr + 4u) < arrow->waterSurfaceY) {
                                    ::gamecore::processSubObjectPair(arrow);
                                    F(lcAObj->posPtr.addr + 4u) =
                                        F(lcAObj->posPtr.addr + 4u) +
                                        F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta)) * 0.5f;
                                    if (arrow->waterSurfaceY < F(lcAObj->posPtr.addr + 4u))
                                        F(lcAObj->posPtr.addr + 4u) = arrow->waterSurfaceY;
                                    const float surface = arrow->waterSurfaceY;
                                    const float turn = ((arrow->floatTurnSpeed *
                                                         F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta))) *
                                                        32768.0f) /
                                                       180.0f;
                                    const float sink =
                                        (surface - F(lcAObj->posPtr.addr + 4u)) / (surface - arrow->floatStartY);
                                    const std::int16_t angle = static_cast<std::int16_t>(-ps2_cvt_w_s(turn));
                                    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(s7),
                                                                                         angle, ::YUnitVector);
                                    std::uint8_t* const q = P(lcAObj->quatPtr.addr);
                                    store(q, quat_mul(load(s7), load(q)));
                                    ::kernel::GetStabYRotQuaternion(sp60, reinterpret_cast<const float*>(q));
                                    std::memcpy(s6, sp60, 16);
                                    if (dotNegative(q, s6))
                                        negate(s6);
                                    store(q, blend(load(q), load(s6), sink));
                                    normQ(q);
                                    buildMatrix(lcAObj);
                                    ::gamecore::copySubObjectData(arrow);
                                } else if (arrow->waterEffectOn == 0) {
                                    ::gamecore::EnableArrowWater(static_cast<std::int32_t>(arrow->layoutObj));
                                    arrow->waterEffectOn = 1;
                                }
                                if (180.0f <= arrow->stateTime)
                                    arrow->state = ::gamecore::kArrowStateRelease;
                                break;
                            case ::gamecore::kArrowStateFalling: {  // 40132940
                                ::manager::LayoutClass* const lcObj =
                                    ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(arrow->layoutObj));
                                std::uint8_t* const lvel = reinterpret_cast<std::uint8_t*>(&lcObj->velocity[0]);
                                float* const settle = arrow->hitGeoQuat;
                                if (arrow->stateTime == 0.0f) {
                                    arrow->fallSpinning = 0;
                                    if (::manager::GetLayoutClass(ps2ptr<std::uint8_t>(arrow->layoutObj))
                                            ->hasGeometryPointer != 0) {
                                        ::manager::GetGeometryPointerQuaternion(sp60, &arrow->geometryPointer);
                                        if (std::memcmp(settle, sp60, 16) != 0) {
                                            arrow->fallSpinning = 1;
                                            ::kernel::DivQuaternion(reinterpret_cast<float*>(settle), sp60,
                                                                    reinterpret_cast<const float*>(settle));
                                            normQ(settle);
                                            ::gamecore::GetScaleQuaternion(
                                                F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDeltaInv)),
                                                reinterpret_cast<float*>(settle),
                                                reinterpret_cast<const float*>(settle));
                                            normQ(settle);
                                            ::kernel::GetLimitationQuaternion(reinterpret_cast<float*>(settle),
                                                                              reinterpret_cast<const float*>(settle),
                                                                              0x1.0c1522p-1f);
                                            const float a = ::kernel::iosGetACosfExact(arrow->hitGeoQuat[3]);
                                            if (std::fabs(a + a) < 0x1.0c1522p-2f)
                                                ::gamecore::GetAdjustQuaternion(0x1.0c1522p-2f,
                                                                                reinterpret_cast<float*>(settle),
                                                                                reinterpret_cast<const float*>(settle));
                                        } else {
                                            store(settle, VF00);
                                        }
                                    } else {
                                        store(settle, VF00);
                                    }
                                    const float len = vsqrt(dot3(load(lvel), load(lvel)));
                                    if (20.0f < len) {
                                        store(lvel, normalize3(load(lvel)));
                                        store(lvel, vmulbc_xyz_x(load(lvel), qmtc2(20.0f)));
                                    } else if (len < 2.0f) {
                                        store(lvel, normalize3(load(lvel)));
                                        store(lvel, vmulbc_xyz_x(load(lvel), qmtc2(2.0f)));
                                    }
                                }

                                const float dt = F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta));
                                arrow->stateTime = arrow->stateTime + dt;
                                ::gamecore::processSubObjectPair(arrow);
                                F(reinterpret_cast<std::uintptr_t>(lvel) + 0) =
                                    ::getValueInterp(F(reinterpret_cast<std::uintptr_t>(lvel) + 0), 0.0f, 10.0f,
                                                     F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta)));
                                F(reinterpret_cast<std::uintptr_t>(lvel) + 4) =
                                    ::getValueInterp(F(reinterpret_cast<std::uintptr_t>(lvel) + 4), -15.0f, 2.0f,
                                                     F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta)));
                                F(reinterpret_cast<std::uintptr_t>(lvel) + 8) =
                                    ::getValueInterp(F(reinterpret_cast<std::uintptr_t>(lvel) + 8), 0.0f, 10.0f,
                                                     F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta)));
                                store(sp60,
                                      vmulbc_xyz_x(load(lvel),
                                                   qmtc2(F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta)))));
                                {
                                    std::uint8_t* const pos = P(lcObj->posPtr.addr);
                                    store(pos, vadd_xyz(load(pos), load(sp60)));
                                }
                                std::uint8_t* const lq = P(lcObj->quatPtr.addr);
                                if (arrow->fallSpinning != 0) {
                                    const float r = ::manager::getRatioFromInterp(
                                        5.0f, F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta)));
                                    std::memcpy(s6, settle, 16);
                                    if (dotNegative(::IdentityQuaternion, s6))
                                        negate(s6);
                                    store(settle, blend(load(::IdentityQuaternion), load(s6), r));
                                    normQ(settle);
                                    std::memcpy(sp30, ::IdentityQuaternion, 16);
                                    if (dotNegative(settle, sp30))
                                        negate(sp30);
                                    store(s7, blend(load(settle), load(sp30),
                                                    F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta))));
                                    normQ(s7);
                                    store(lq, quat_mul(load(settle), load(lq)));
                                } else {
                                    std::memcpy(sp40, reinterpret_cast<const void*>(&arrowProjectileDownVec()), 16);
                                    store(sp30, quat_axis_z(load(lq)));
                                    ::kernel::GetDifferencialQuaternionWithNoRegularize(
                                        reinterpret_cast<float*>(s6), sp40, reinterpret_cast<const float*>(sp30),
                                        ::XUnitVector);
                                    store(s6, quat_mul(load(lq), load(s6)));
                                    normQ(s6);
                                    const float r = ::manager::getRatioFromInterp(
                                        1.0f, F(reinterpret_cast<std::uintptr_t>(&gcGlobal()->gameDelta)));
                                    std::memcpy(sp70, lq, 16);
                                    if (dotNegative(s6, sp70))
                                        negate(sp70);
                                    store(lq, blend(load(s6), load(sp70), r));
                                    normQ(lq);
                                }
                                buildMatrix(lcObj);
                                ::gamecore::copySubObjectData(arrow);
                                if (5.0f <= arrow->stateTime)
                                    arrow->state = ::gamecore::kArrowStateRelease;
                                break;
                            }
                            case ::gamecore::kArrowStateRelease:
                                releaseArrowNode(static_cast<std::uint32_t>(node));
                                break;
                            default:
                                break;
                            }
                        }
                    } while (redispatch);
                }

                node = next;  // 401330d0
            } while (node != 0);
        }
        ::nico::scrRunM(1);  // 401330dc
    }
}
