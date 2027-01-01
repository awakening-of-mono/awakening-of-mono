#pragma once
#include "../../manager/animation/script_animation_info_struct.h"
#include "projectile_script_decls.h"
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"  // createPartition (the contact block)
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../boss/missile_work_struct.h"
#include "../../manager/geometry/geometry_pointer_struct.h"
#include "../../kernel/platform/coop_horse_backend.h"  // riddenHorse (UPGRADED)

namespace gamecore {
inline uint64_t getPlayerLastAttrStatus();            // player/player_aiwork_getters.h
inline int32_t nico_returnPlayerRidingFlag(void* p);  // player/nico_player.h
}  // namespace gamecore
namespace manager {
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
}  // namespace manager

inline void projectileUpdateCoroutine(uint8_t* missileWork);

// Exact port of extractProjectileDirection (RETAIL GAMECORE 0x4016B480), unnamed FUN_4016b480
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40162830 -- no launch time at +0x14 (the coroutine counts its own life)
// UPGRADED: mods -- extractProjectileDirection is hookable
inline void extractProjectileDirection(uint8_t* missileWork) {
    AOM_MOD_HOOK(extractProjectileDirection, missileWork);
    using namespace vu0;

    const int32_t thread = ::kernel::isysGetThisSubThread();
    ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thread)));

    float scale = 0.0f;
    switch (static_cast<uint32_t>(
        reinterpret_cast<::gamecore::MissileWork*>(missileWork)->missileType)) {  // table 0x40230580
    case ::gamecore::kMissileTortoise:
        scale = 200.0f;
        break;
    case ::gamecore::kMissilePoseidon:
        scale = 140.0f;
        break;
    case ::gamecore::kMissileBuddha:
    case ::gamecore::kMissileBuddha2:
        scale = 160.0f;
        break;
    case ::gamecore::kMissileYamoriBreath:
        scale = 300.0f;
        break;
    default:
        reinterpret_cast<::gamecore::MissileWork*>(missileWork)->missileType = ::gamecore::kMissileRejected;
        break;
    }

    const vec4f z = quat_axis_z(load(::kernel::ps2mem::ps2ptr<uint8_t>(lc->quatPtr.addr)));
    const float k = ps2_div(ps2_fmul(scale, 1000.0f), 3600.0f);  // km/h -> m/s
    store(lc->velocity, vmulbc_x(z, qmtc2(k)));

    ::manager::LayoutClass* const lc2 =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thread)));
    alignas(16) uint8_t dir[16];  // sp+0x10
    store(dir, normalize3(load(lc2->velocity)));
    ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<uint8_t>(lc2->quatPtr.addr)),
                                       reinterpret_cast<const float*>(dir), ::YUnitVector);

    ::manager::UpdateLayoutClassGeometry(lc);
    ::nico::scrRunM(1);
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&projectileUpdateCoroutine), missileWork);  // 0x4016A7B8
}

// Exact port of setGameFlag78IfClear (RETAIL GAMECORE 0x4016A328)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40161C18 -- the flag is 319 (preview 0x78)
// UPGRADED: mods -- setGameFlag78IfClear is hookable
inline void setGameFlag78IfClear() {
    AOM_MOD_HOOK(setGameFlag78IfClear);
    std::int32_t flag_set = ::gamecore::_gameFlagChk(319);
    if (flag_set == 0) {
        ::gamecore::_gameFlagSet(319);
    }
}

// Exact port of isCollisionAttributeValid (RETAIL GAMECORE 0x4016B6D8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40162AB8 -- class 0x24000000 is rejected too
// UPGRADED: mods -- isCollisionAttributeValid is hookable
inline uint32_t isCollisionAttributeValid(int32_t collResult) {
    AOM_MOD_HOOK(isCollisionAttributeValid, collResult);
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    const uint64_t value = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));  // 4016b6e8 ld

    const uint64_t cls = value & ::manager::kCollisionAttrActionMask;
    const uint64_t group = value & ::manager::kCollisionAttrEtcMask;
    if (cls == ::manager::kCollisionActHorseJump || cls == ::manager::kCollisionActFallWall ||
        cls == ::manager::kCollisionActFlyWall || cls == ::manager::kCollisionActBirdWall ||
        cls == ::manager::kCollisionActThruByRolling) {
        return 0;
    }
    if (group == ::manager::kCollisionEtcHorseOnlyStop || group == ::manager::kCollisionEtcHorseStopPasThrough ||
        group == ::manager::kCollisionEtcHorseAt || group == ::manager::kCollisionEtcHorseAt2 ||
        group == ::manager::kCollisionEtcArrowThrough || group == ::manager::kCollisionEtcCameraOnlyStop ||
        group == ::manager::kCollisionEtcExplodeThrough) {
        return 0;
    }
    return (value & ::manager::kCollisionAttrCamOptMask) != ::manager::kCollisionCamOptLeave
               ? 1u
               : 0u;  // 4016b7b0 bne, not beq
}

// Exact port of projectileHitFilter (RETAIL GAMECORE 0x4016B7C8), unnamed FUN_4016b7c8
// Name invented: not in the binary
// The projectile's record callback: arrowFilter, then only records without attribute bit 0.
inline uint32_t projectileHitFilter(int32_t collResult) {
    if (arrowFilter(collResult) == 0) {
        return 0;
    }
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    return (*::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr)) & 1u) == 0 ? 1u : 0u;
}

// Exact port of waitFor5Seconds (RETAIL GAMECORE 0x4016B810)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40162BA0 -- the same body at the retail address
// UPGRADED: mods -- waitFor5Seconds is hookable
//   Gets the current script/thread context, then yields one frame at a time
//   while accumulating gcGlobalVar+0x180 until the timer reaches 5.0.
inline void waitFor5Seconds() {
    AOM_MOD_HOOK(waitFor5Seconds);
    ::kernel::isysGetThisSubThread();

    float timer = 0.0f;
    float limit = 5.0f;
    do {
        timer += gcGlobal()->gameDelta;
        ::nico::scrRunM(1);
    } while (timer < limit);
}

// Exact port of isProjectileCollisionTargetExcluded (RETAIL GAMECORE 0x4016B6A8), unnamed FUN_4016b6a8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40162A88 -- the same body at the retail address
// UPGRADED: mods -- isProjectileCollisionTargetExcluded is hookable
inline uint32_t isProjectileCollisionTargetExcluded(uint32_t obj) {
    AOM_MOD_HOOK(isProjectileCollisionTargetExcluded, obj);
    if (projectileExcludedPlayer() == obj) {
        return 0;
    }
    return (projectileExcludedHorse() != obj) ? 1u : 0u;
}

// Exact port of projectileUpdateCoroutine (RETAIL GAMECORE 0x4016A7B8), unnamed FUN_4016a7b8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40161FC8 -- hits on the shooter's own +0x5B4 geometry, the player or horse,
// and the world are told apart; each type has its own lifetime (the table at 0x40230560)
// UPGRADED: coop -- asks for the horse the player rides, whoever owns it
// UPGRADED: mods -- projectileUpdateCoroutine is hookable
inline void projectileUpdateCoroutine(uint8_t* missileWork) {
    AOM_MOD_HOOK(projectileUpdateCoroutine, missileWork);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    constexpr uint32_t kZeroPointPs2 = cell::kernel::ZeroPoint;
    constexpr uint32_t kIdentityQuaternionPs2 = cell::kernel::IdentityQuaternion;
    constexpr uint32_t kRotX90QuaternionPs2 = cell::kernel::RotX90Quaternion;
    constexpr uint32_t gc = cell::gamecore::gcGlobalVar;                               // gcGlobalVar
    constexpr uint32_t kShooter = gc + offsetof(::gamecore::GcGlobalVar, bossGroup);   // 0x4022C7A8
    constexpr uint32_t kPlayer = gc + offsetof(::gamecore::GcGlobalVar, playerGroup);  // 0x4022C7A0
    constexpr uint32_t kHorse = gc + offsetof(::gamecore::GcGlobalVar, horseGroup);
    auto first = [](uint32_t group) { return static_cast<uint32_t>(::gamecore::SCRGetFirstObj(group)); };
    auto setup = [](const char* def, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t obj) {
        return ::gamecore::_SCRSetupLWS(rd32(resolveImport(def)), a1, a2, a3, obj);
    };
    auto recCb = reinterpret_cast<int32_t (*)(void*, void*)>(&projectileHitFilter);

    // The 0x180-byte frame in the low-4GB arena: sp+0x20, sp+0x40 and sp+0x90 reach _SCRSetupLWS as words.
    static thread_local const uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x180, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_frame);
    std::uint8_t* const homingOffset = sp + 0x20;
    std::uint8_t* const moveStep = sp + 0x20;
    std::uint8_t* const hitPos = sp + 0x20;
    std::uint8_t* const velDir = sp + 0x20;
    float* const homingAimPos = reinterpret_cast<float*>(sp + 0x30);
    float* const flightDir = reinterpret_cast<float*>(sp + 0x30);
    float* const geoQuat = reinterpret_cast<float*>(sp + 0x30);
    std::uint8_t* const sp40 = sp + 0x40;
    float* const hitQuat = reinterpret_cast<float*>(sp + 0x90);
    float* const hitGeoPos = reinterpret_cast<float*>(sp + 0xa0);
    std::uint8_t* const blockerGeom = sp + 0xb0;
    std::uint8_t* const blastPos = sp + 0xf0;
    float* const damageSphere = reinterpret_cast<float*>(sp + 0x100);
    const uint32_t spPs2 = static_cast<uint32_t>(s_frame);
    ::manager::GeometryPointer* const s6 =
        reinterpret_cast<::manager::GeometryPointer*>(sp40);  // the clip result (a geometry pointer)

    uint64_t spawnedObj = 0;
    const int32_t thread = ::kernel::isysGetThisSubThread();  // sp+0x110
    ::manager::LayoutClass* const s5Obj = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(thread)));
    uint8_t* const s5 = reinterpret_cast<uint8_t*>(s5Obj);
    float life = 0.0f;  // f20
    ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(thread)));
    if (reinterpret_cast<::gamecore::MissileWork*>(missileWork)->missileType == ::gamecore::kMissileRejected) {
        ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&waitFor5Seconds), missileWork);  // 0x4016B810
        return;
    }
    switch (static_cast<uint32_t>(
        reinterpret_cast<::gamecore::MissileWork*>(missileWork)->missileType)) {  // table 0x40230520
    case ::gamecore::kMissileTortoise:
        spawnedObj =
            setup("ScriptAnimationObjDef_TTS_PLS_SHOOT", 0, kZeroPointPs2, kIdentityQuaternionPs2, first(kShooter));
        break;
    case ::gamecore::kMissilePoseidon:
        spawnedObj =
            setup("ScriptAnimationObjDef_PSD_PLS_SHOOT", 0, kZeroPointPs2, kIdentityQuaternionPs2, first(kShooter));
        break;
    case ::gamecore::kMissileBuddha:
    case ::gamecore::kMissileBuddha2:
        spawnedObj =
            setup("ScriptAnimationObjDef_BUDDHA_SHOOT", 0, kZeroPointPs2, kIdentityQuaternionPs2, first(kShooter));
        break;
    case ::gamecore::kMissileYamoriBreath:
        spawnedObj = setup("ScriptAnimationObjDef_YAMORI_B_BREATH_BALL", 0, kZeroPointPs2, kIdentityQuaternionPs2,
                           first(kShooter));
        break;
    default:
        break;
    }
    if (spawnedObj != 0) {
        ::_SCRStartLWS(spawnedObj, -1, 4, 0);
    }

    uint8_t* const s3 = reinterpret_cast<uint8_t*>(&s5Obj->velocity[0]);  // the velocity
    auto posOf = [](const uint8_t* layout) {
        return ps2ptr<uint8_t>(reinterpret_cast<const ::manager::LayoutClass*>(layout)->posPtr.addr);
    };
    auto finish = [&](uint64_t lws) {  // 4016b314: start the hit effect, then wait out the 5 seconds
        ::_SCRStartLWS(lws, -1, 3, 0);
        ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&waitFor5Seconds), missileWork);
    };
    for (;;) {
        ::manager::UpdateLayoutClassPastGeometry(s5Obj);

        if (reinterpret_cast<::gamecore::MissileWork*>(missileWork)->missileType ==
            ::gamecore::kMissileBuddha) {  // 4016a910: home on the player
            const uint32_t pObj = first(kPlayer);
            const uint32_t tObj = first(kShooter);
            if (pObj != 0 && tObj != 0) {
                uint8_t* const pLc = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(ps2ptr<uint8_t>(pObj)));
                uint8_t* const tLc = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(ps2ptr<uint8_t>(tObj)));
                const float speed = length3(load(s3));
                const vec4f pPos = load(posOf(pLc));
                const vec4f mPos = load(posOf(s5));
                if (pPos.y < mPos.y) {
                    const vec4f tPos = load(posOf(tLc));
                    vec4f a = vsub(tPos, pPos);
                    const float tpXZ = ps2_fadd(ps2_fmul(a.x, a.x), ps2_fmul(a.z, a.z));
                    a = vsub(tPos, mPos);
                    const float tmXZ = ps2_fadd(ps2_fmul(a.x, a.x), ps2_fmul(a.z, a.z));
                    if (tmXZ < tpXZ) {
                        a = vsub(pPos, mPos);
                        if (25.0f < ps2_fadd(ps2_fadd(ps2_fmul(a.x, a.x), ps2_fmul(a.y, a.y)), ps2_fmul(a.z, a.z))) {
                            vec4f d = vsub(tPos, pPos);
                            d.y = 0.0f;
                            d = normalize3(d);
                            d = vmulbc_xyz_x(d, qmtc2(3.0f));
                            store(homingOffset, d);
                            store(homingAimPos, vadd_xyz(pPos, d));
                            vec4f v = vmove_xyz(load(homingAimPos), vsub(load(homingAimPos), mPos));
                            v = normalize3(v);
                            store(s3, vmulbc_xyz_x(v, qmtc2(speed)));
                            s5Obj->velocity[3] = 1.0f;  // 4016aad4
                        }
                    }
                }
            }
        }

        // 4016aadc: move by velocity * dt from the past position.
        const float dt = gcGlobal()->gameDelta;
        store(moveStep, vmulbc_xyz_x(load(s3), qmtc2(dt)));
        store(posOf(s5), vadd_xyz(load(ps2ptr<uint8_t>(s5Obj->prevPosPtr.addr)), load(moveStep)));

        bool hitTarget = false;  // sp+0x114: the player or the horse was hit
        bool hitAny = false;     // sp+0x118
        uint32_t aim = first(kPlayer);
        if (::gamecore::nico_returnPlayerRidingFlag(
                reinterpret_cast<void*>(static_cast<std::uintptr_t>(first(kPlayer)))) != 0) {
            aim = ::kernel::platform::coop::riddenHorse(first(kHorse));
        }
        ::manager::LayoutClass* const aimLc = ::manager::GetLayoutClass(ps2ptr<uint8_t>(aim));  // sp+0x11C
        float* const past = reinterpret_cast<float*>(ps2ptr<uint8_t>(s5Obj->prevPosPtr.addr));
        float* const now = reinterpret_cast<float*>(posOf(s5));
        const uint32_t type =
            static_cast<uint32_t>(reinterpret_cast<::gamecore::MissileWork*>(missileWork)->missileType);
        auto clip = [&](int32_t (*filter)(void*, void*)) {
            return ::manager::ClipCollisionDirectCallBack(
                reinterpret_cast<int32_t*>(s6), past, now,
                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->particleColiGroup)), filter, nullptr,
                nullptr, recCb, nullptr);
        };
        auto hitIsTarget = [&] {
            const uint32_t geo = static_cast<uint32_t>(::manager::GetGeometryPointerObject(s6));
            if (first(kPlayer) == geo) {
                return true;
            }
            return ::kernel::platform::coop::riddenHorse(first(kHorse)) ==
                   static_cast<uint32_t>(::manager::GetGeometryPointerObject(s6));
        };
        if (type < 2) {  // 4016ab68
            if (clip(nullptr) != 0) {
                hitAny = true;
                if (hitIsTarget()) {
                    hitTarget = true;
                }
                ::manager::CharacterClass* const shooterCc =
                    ::manager::GetCharacterClass(ps2ptr<uint8_t>(first(kShooter)));
                if (static_cast<uint32_t>(shooterCc->collisionObjs[1]) ==
                    static_cast<uint32_t>(::manager::GetGeometryPointerObject(s6))) {
                    // 4016ac10: the shot came back onto its shooter
                    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(spawnedObj));
                    if (type == ::gamecore::kMissileTortoise) {
                        spawnedObj = setup("ScriptAnimationObjDef_TTS_PLS_HIT", spPs2 + 0x40, kZeroPointPs2,
                                           kIdentityQuaternionPs2, first(kShooter));
                    } else {
                        spawnedObj = setup("ScriptAnimationObjDef_PSD_PLS_HIT", spPs2 + 0x40, kZeroPointPs2,
                                           kIdentityQuaternionPs2, first(kShooter));
                    }
                    finish(spawnedObj);
                    return;
                }
            }
        } else if (type == ::gamecore::kMissileYamoriBreath) {  // 4016acc8
            if (clip(nullptr) != 0) {
                hitAny = true;
                if (hitIsTarget()) {
                    hitTarget = true;
                }
            }
        } else {  // 4016ad40: the Buddha shots ignore the player and the horse
            projectileExcludedPlayer() = first(kPlayer);
            projectileExcludedHorse() = ::kernel::platform::coop::riddenHorse(first(kHorse));
            hitAny = clip(reinterpret_cast<int32_t (*)(void*, void*)>(&isProjectileCollisionTargetExcluded)) != 0;
        }

        if (hitTarget) {  // 4016ad9c
            ::manager::GetGeometryPointerPosition(reinterpret_cast<float*>(hitPos), s6);
            ::kernel::isysRequestDeleteObj(static_cast<int32_t>(spawnedObj));
            if (type == ::gamecore::kMissileTortoise) {
                spawnedObj = setup("ScriptAnimationObjDef_TTS_PLS_HIT", 0, spPs2 + 0x20, kIdentityQuaternionPs2,
                                   first(kShooter));
            } else if (type == ::gamecore::kMissilePoseidon) {
                spawnedObj = setup("ScriptAnimationObjDef_PSD_PLS_HIT", 0, spPs2 + 0x20, kIdentityQuaternionPs2,
                                   first(kShooter));
            } else if (type ==
                       ::gamecore::kMissileYamoriBreath) {  // 4016ae48: the breath faces along its flight, flattened
                vec4f d = vmove_xyz(load(now), vsub(load(now), load(past)));
                d.y = 0.0f;
                store(flightDir, normalize3(d));
                flightDir[3] = 1.0f;
                ::kernel::GetQuaternionByAxisDirZY(hitQuat, flightDir, ::YUnitVector);
                spawnedObj = setup("ScriptAnimationObjDef_YAMORI_B_BREATH_HIT", 0, aimLc->posPtr.addr, spPs2 + 0x90,
                                   first(kShooter));
            }
            finish(spawnedObj);
            return;
        }
        if (hitAny) {  // 4016af18: the world
            ::manager::ConvertGeometryPointerZNormalMode(s6, s6);
            ::manager::GetGeometryPointerQuaternion(geoQuat, s6);
            ::manager::GetGeometryPointerPosition(hitGeoPos, s6);
            ::kernel::DivQuaternion(hitQuat, reinterpret_cast<const float*>(missileWork), geoQuat);
            ::kernel::isysRequestDeleteObj(static_cast<int32_t>(spawnedObj));
            const uint32_t geoWord = spPs2 + 0x40;
            switch (type) {  // table 0x40230540
            case ::gamecore::kMissileTortoise:
                spawnedObj = setup((::gamecore::nico_GetGeometryPointerAttr(s6) &
                                    ::manager::kCollisionAttrMaterialMask) == ::manager::kCollisionMaterialWaterLow
                                       ? "ScriptAnimationObjDef_TTS_PLS_HIT_WATER"
                                       : "ScriptAnimationObjDef_TTS_PLS_HIT_GROUND",
                                   geoWord, kZeroPointPs2, kRotX90QuaternionPs2, first(kShooter));
                break;
            case ::gamecore::kMissilePoseidon: {
                const int32_t attr = static_cast<int32_t>(::gamecore::nico_GetGeometryPointerAttr(s6) &
                                                          ::manager::kCollisionAttrMaterialMask);
                const char* def =
                    attr == ::manager::kCollisionMaterialWaterLow ? "ScriptAnimationObjDef_PSD_PLS_HIT_WATER"
                    : attr == ::manager::kCollisionMaterialStone  ? "ScriptAnimationObjDef_PSD_PLS_HIT_PILLAR"
                                                                  : "ScriptAnimationObjDef_PSD_PLS_HIT_GROUND";
                spawnedObj = setup(def, geoWord, kZeroPointPs2, kRotX90QuaternionPs2, first(kShooter));
                break;
            }
            case ::gamecore::kMissileBuddha:
            case ::gamecore::kMissileBuddha2: {  // 4016b0c8: the explosion, and its damage when the player is close
                spawnedObj = setup("ScriptAnimationObjDef_BUDDHA_EXPLODE_NO_DAMAGE", geoWord, kZeroPointPs2,
                                   kRotX90QuaternionPs2, first(kShooter));
                if ((::gamecore::getPlayerLastAttrStatus() & ::manager::kCollisionAttrEventMask) == 0x01a00000u) {
                    break;
                }
                const uint32_t pObj = first(kPlayer);
                const uint32_t tObj = first(kShooter);
                if (pObj == 0 || tObj == 0) {
                    break;
                }
                uint8_t* const pLc = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(ps2ptr<uint8_t>(pObj)));
                uint8_t* const tLc = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(ps2ptr<uint8_t>(tObj)));
                const float* const plane = ::manager::GetGeometryPointerSurfacePlane(s6);
                store(blastPos, vadd(vmulbc_x(load(plane), qmtc2(0x1.999998p-5f)), load(sp40 + 0x40)));  // 0.05
                const vec4f r = vsub(load(posOf(pLc)), load(sp40 + 0x40));
                if (!(ps2_fadd(ps2_fadd(ps2_fmul(r.x, r.x), ps2_fmul(r.y, r.y)), ps2_fmul(r.z, r.z)) <=
                      0x1.2763d4p+4f)) {  // 0x4193EB83, 18.49 (4.3 squared)
                    break;
                }
                if ((::gamecore::getPlayerLastAttrStatus() & ::manager::kCollisionAttrEventMask) != 0x01400000u &&
                    ::gamecore::SCRGetCollisionCallBack(
                        reinterpret_cast<::manager::GeometryPointer*>(blockerGeom),
                        reinterpret_cast<uint64_t*>(blastPos), reinterpret_cast<uint64_t*>(posOf(pLc)),
                        reinterpret_cast<void*>(&gcGlobal()->worldColiGroup),
                        reinterpret_cast<void*>(&isCollisionAttributeValid), nullptr) != 0) {
                    break;
                }
                const int32_t baseInfo = ::manager::GetScriptAnimationGlobalBaseInfo();
                vec4f d = vsub(load(posOf(tLc)), load(posOf(pLc)));
                d.y = 0.0f;
                d = vmulbc_x(normalize3(d), qmtc2(0.5f));
                d = vadd(d, load(posOf(pLc)));
                d.w = 0x1.133332p+2f;  // 0x40899999, 4.3
                store(damageSphere, d);
                ::manager::SendDamageLetter(
                    0,
                    ps2ptr<::manager::ScriptAnimationGlobalBaseInfo>(static_cast<uint32_t>(baseInfo))->damageRecvGroup,
                    static_cast<int32_t>(rd32(resolveImport("DamageDef_BUDDHA_EXPLODE_IMPACT"))), damageSphere);
                break;
            }
            case ::gamecore::kMissileYamoriBreath:
                spawnedObj = setup("ScriptAnimationObjDef_YAMORI_B_BREATH_HIT", geoWord, kZeroPointPs2, spPs2 + 0x90,
                                   first(kShooter));
                break;
            default:
                break;
            }
            finish(spawnedObj);
            return;
        }

        // 4016b334: face along the flight, then the life timer.
        alignas(16) uint8_t dir[16];
        store(dir, normalize3(load(s3)));
        ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(missileWork), reinterpret_cast<const float*>(dir),
                                           ::YUnitVector);
        if (spawnedObj != 0) {
            ::gamecore::SCRSetLWSGeometry(spawnedObj, 0, reinterpret_cast<uint64_t*>(posOf(s5)),
                                          reinterpret_cast<uint64_t*>(missileWork));
        }
        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(thread)));
        store(velDir, normalize3(load(lc->velocity)));
        ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(ps2ptr<uint8_t>(lc->quatPtr.addr)),
                                           reinterpret_cast<const float*>(velDir), ::YUnitVector);
        ::manager::UpdateLayoutClassGeometry(s5Obj);

        life = ps2_fadd(life, gcGlobal()->gameDelta);
        float limit = 0.0f;
        switch (static_cast<uint32_t>(
            reinterpret_cast<::gamecore::MissileWork*>(missileWork)->missileType)) {  // table 0x40230560
        case ::gamecore::kMissileTortoise:
            limit = 5.0f;
            break;
        case ::gamecore::kMissilePoseidon:
            limit = 0x1.c92492p+2f;  // 0x40E49249
            break;
        case ::gamecore::kMissileBuddha:
        case ::gamecore::kMissileBuddha2:
            limit = 6.25f;  // 0x40C80000
            break;
        case ::gamecore::kMissileYamoriBreath:
            limit = 0x1.aaaaaap+1f;  // 0x40555555
            break;
        default:
            break;
        }
        if (limit < life) {
            ::kernel::isysRequestDeleteObj(static_cast<int32_t>(spawnedObj));
            ::kernel::isysRequestDeleteObj(thread);
        }
        ::nico::scrRunM(1);
    }
}
