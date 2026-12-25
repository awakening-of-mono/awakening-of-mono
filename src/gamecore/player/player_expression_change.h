#pragma once
#include "../ios/isys_accessors.h"

#include <cstdint>
#include "player_expression_params.h"           // gamecore::initPlayerExpressionParams
#include "../collision/geo_collision_status.h"  // ::checkGeoCollisionStatus

namespace manager {
int32_t GetCollisionDBAttributeAdr(const uint8_t* collResult);
}
extern void updateScriptDataSystem(uint64_t work);
extern void SCRExecBossPreProcess(uint32_t boss_id);
extern void SCRExecBossPostProcess(uint32_t boss_id);

// GetCharacterClassMotionInterpNodePosition -- PREVIEW MANAGER 0x40243318 (exact symbol; retail
namespace manager {
int32_t GetCharacterClassMotionInterpNodePosition(float* out, ::manager::CharacterClass* cc, int32_t nodeId);
}
// GAMECORE 0x4013D128, body in script/scr_get_collision.h.
namespace gamecore {
inline bool _SCRGetCollisionTwoBoneRay3D(std::uint32_t out, std::int32_t node1, std::int32_t node2,
                                         std::int32_t filterObj, std::int32_t obj, std::uint32_t cbWord,
                                         std::int32_t cbParam);
}
namespace gamecore {}

namespace gamecore {
void* nico_playerGetExpressionChange(void* obj);
void constructor_expression_change(uint32_t* p);  // 0x4014C7D8
}

extern "C" int64_t is_doing_nico_sight_on(uint32_t sightPtr);  // GAMECORE 0x40164C70
namespace gamecore {
inline float get_object_local_base_yaw_nico_sight_on(std::uint8_t* work);
}
namespace gamecore {
struct ExpressionChangeWork;
}
extern int64_t doit_expression_change(float yaw, ::gamecore::ExpressionChangeWork* w, int64_t index, uint64_t param);

// Exact port of buildPlayerExpressionChange (RETAIL GAMECORE 0x4018DBE8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40182660 -- one multiply by pi/180 (0x3C8EFA35) where preview multiplied by pi, then divided by 180
// UPGRADED: mods -- buildPlayerExpressionChange is hookable
inline float buildPlayerExpressionChange(uint64_t playerObj, int64_t expressionType, uint64_t sightWork) {
    AOM_MOD_HOOK(buildPlayerExpressionChange, playerObj, expressionType, sightWork);
    void* expression_change =
        ::gamecore::nico_playerGetExpressionChange(reinterpret_cast<void*>(static_cast<std::uintptr_t>(playerObj)));
    float yaw = 0.0f;  // f20, zeroed before the sight-on test

    ::gamecore::constructor_expression_change(static_cast<uint32_t*>(expression_change));
    if ((::gamecore::kPlayerExpressionBow < expressionType) &&
        ((expressionType < ::gamecore::kPlayerExpressionHarpoon) ||
         ((expressionType < ::gamecore::kPlayerExpressionSwordHoist) &&
          (::gamecore::kPlayerExpressionHarpoon < expressionType)))) {
        ::gamecore::PlayerExpressionParams element{};
        ::gamecore::initPlayerExpressionParams(&element, static_cast<uint32_t>(expressionType));
        // Convert float angles to radians and reinterpret as int bits
        constexpr float kDegToRad = 0.0174532924f;  // 0x3C8EFA35
        float rad1 = element.baseYaw * kDegToRad;
        float rad2 = element.posDeltaLimit * kDegToRad;
        float rad3 = element.negDeltaLimit * kDegToRad;
        add_element_expression_change(*reinterpret_cast<int*>(&rad1), *reinterpret_cast<int*>(&rad2),
                                      *reinterpret_cast<int*>(&rad3),
                                      reinterpret_cast<::gamecore::ExpressionChangeWork*>(expression_change),
                                      static_cast<int>(expressionType), element.posMotion, element.negMotion);
    }

    if (is_doing_nico_sight_on(static_cast<uint32_t>(sightWork)) == 1) {
        yaw = ::gamecore::get_object_local_base_yaw_nico_sight_on(
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(sightWork)));
    }

    int64_t result = doit_expression_change(yaw, reinterpret_cast<::gamecore::ExpressionChangeWork*>(expression_change),
                                            expressionType, playerObj);
    if (result != 0) {  // bnel v0,zero
        return reinterpret_cast<const ::gamecore::ExpressionChangeElement*>(static_cast<intptr_t>(result))->baseYaw;
    }
    return 0.0f;  // mtc1 zero,f0
}

// Exact port of checkTwoBoneCollisionRay (RETAIL GAMECORE 0x4018EF50)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401839A8 -- two output geometry pointers (a1 wall, a2 grip), the object in t0; ORs 1 / 2 into the chained bits
// UPGRADED: mods -- checkTwoBoneCollisionRay is hookable
//   hangPointRow is a 6-word hang-point record: [0] [1] bone ids, [2] [3] script-ctrl statuses, [4] the
//   wall-probe flag, [5] the copy-out enable.
inline int64_t checkTwoBoneCollisionRay(uint32_t* hangPointRow, ::manager::GeometryPointer* outWall,
                                        ::manager::GeometryPointer* outGrip, int64_t bits, uint64_t obj) {
    AOM_MOD_HOOK(checkTwoBoneCollisionRay, hangPointRow, outWall, outGrip, bits, obj);
    uint8_t nodePos[16]{};  // sp+0
    // Low-4GB arena: sp+16 / sp+80 / sp+144 are geometry pointers; sp+144 goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0xC0, 0x10);
    uint8_t* const wallGeo = reinterpret_cast<uint8_t*>(s_frame);                                            // sp+16
    ::manager::GeometryPointer* const gripGeo = reinterpret_cast<::manager::GeometryPointer*>(wallGeo) + 1;  // sp+80
    uint8_t* const hitGeo =
        reinterpret_cast<uint8_t*>(reinterpret_cast<::manager::GeometryPointer*>(wallGeo) + 2);  // sp+144
    std::memset(wallGeo, 0, 0xC0);

    uintptr_t cc = reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    if (::manager::GetCharacterClassMotionInterpNodePosition(reinterpret_cast<float*>(nodePos), ccObj,
                                                             static_cast<int32_t>(hangPointRow[1])) == 0)
        return bits;
    if (!::gamecore::_SCRGetCollisionTwoBoneRay3D(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(hitGeo)),
            static_cast<std::int32_t>(hangPointRow[0]), static_cast<std::int32_t>(hangPointRow[1]),
            static_cast<int>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),
            static_cast<std::int32_t>(obj),
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::isValidCollisionSurface), 0))
        return bits;

    const uint32_t kind = checkGeoCollisionStatus(reinterpret_cast<::manager::GeometryPointer*>(wallGeo), gripGeo,
                                                  reinterpret_cast<::manager::GeometryPointer*>(hitGeo), cc,
                                                  static_cast<int64_t>(hangPointRow[4]));
    void* const objPtr = reinterpret_cast<void*>(static_cast<uintptr_t>(obj));
    if ((kind & 4) != 0) {
        if (static_cast<int32_t>(hangPointRow[3]) >= 0)
            ::manager::CharaCtrlSetScriptCtrlStatus(objPtr, hangPointRow[3]);
        if (outWall != nullptr && hangPointRow[5] != 0) {
            ::manager::CopyGeometryPointer(outWall, reinterpret_cast<::manager::GeometryPointer*>(wallGeo));
            bits |= 1;
        }
    }
    if ((kind & 2) != 0) {
        if (static_cast<int32_t>(hangPointRow[3]) >= 0)
            ::manager::CharaCtrlSetScriptCtrlStatus(objPtr, hangPointRow[3]);
        if (outGrip != nullptr && hangPointRow[5] != 0) {
            ::manager::CopyGeometryPointer(outGrip, gripGeo);
            bits |= 2;
        }
    }
    if ((kind & 1) != 0 && static_cast<int32_t>(hangPointRow[2]) >= 0)
        ::manager::CharaCtrlSetScriptCtrlStatus(objPtr, hangPointRow[2]);
    return bits;
}

// Exact port of isValidCollisionSurface (RETAIL GAMECORE 0x401904F0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40184EA0 -- attribute 0x24000000 is also rejected
// UPGRADED: mods -- isValidCollisionSurface is hookable
inline bool isValidCollisionSurface(int32_t collResult) {
    AOM_MOD_HOOK(isValidCollisionSurface, collResult);
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));
    const uint64_t flags = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));

    const uint64_t high_mask = flags & ::manager::kCollisionAttrEtcMask;  // bits 31-35
    if (high_mask == ::manager::kCollisionEtcHorseAt ||                   // 0xc000<<18
        high_mask == ::manager::kCollisionEtcHorseAt2 ||                  // 0xa000<<19
        high_mask == ::manager::kCollisionEtcCameraOnlyStop) {            // 0xa000<<18
        return false;
    }

    const uint64_t mid_mask = flags & ::manager::kCollisionAttrActionMask;  // bits 26-30
    if (mid_mask == ::manager::kCollisionActGripWall || mid_mask == ::manager::kCollisionActJumpWall ||
        mid_mask == ::manager::kCollisionActBirdWall || mid_mask == ::manager::kCollisionActThruByRolling ||
        mid_mask == ::manager::kCollisionActHorseJump || mid_mask == ::manager::kCollisionActFallWall ||
        mid_mask == ::manager::kCollisionActFlyWall) {
        return false;
    }

    return (flags & ::manager::kCollisionAttrCamOptMask) != ::manager::kCollisionCamOptLeave;
}

// Exact port of horse_hoist_sword (PREVIEW GAMECORE 0x40180F38):
// UPGRADED: mods -- horse_hoist_sword is hookable
inline float horse_hoist_sword(float pitchPosNear, float pitchPosFar, float pitchNegNear, float pitchNegFar,
                               float yawPos, float yawNeg, float pitch, float yaw) {
    AOM_MOD_HOOK(horse_hoist_sword, pitchPosNear, pitchPosFar, pitchNegNear, pitchNegFar, yawPos, yawNeg, pitch, yaw);
    float bias;
    if (0.0f <= yaw) {        // 40180f48 c.ole.s f0,f19 / 40180f7c bc1f
        bias = yaw * yawPos;  // 40180f88 mul.s f12,f19,f16
    } else {
        bias = -(yaw * yawNeg);  // 40180f90 mul.s / 40180f94 neg.s
    }
    const double base = static_cast<double>(bias);  // 40180f98 fptodp -> s3

    double acc;
    if (0.0f <= pitch) {                              // 40180fa8 c.ole.s f0,f20 / 40180fac bc1f
        const double t = static_cast<double>(pitch);  // 40180fbc fptodp -> s1
        const float m = pitch * pitchPosNear;         // 40180fdc mul.s f12,f20,f22 (bltz delay slot)
        if (t < 0.5) {                                // 40180fd0 dpcmp / 40180fd8 bltz
            acc = static_cast<double>(m + m);         // 40181098 add.s / 40181094 fptodp
        } else {
            const double w = static_cast<double>(m + m);           // 40180fe4 add.s / 40180fe0 fptodp -> s0
            const double d = t - 0.5;                              // 40180ff4 dpsub
            const double u = d + d;                                // 40181004 dpadd -> s1
            acc = w * (1.0 - u)                                    // 4018101c dpsub / 4018102c dpmul -> s0
                  + u * static_cast<double>(pitch * pitchPosFar);  // 40181038 fptodp / 40181048 dpmul
        }  // 40181058 dpadd
    } else {
        const double t = static_cast<double>(pitch);      // 40181068 fptodp -> s1
        const float m = pitch * -pitchNegNear;            // 4018108c neg.s (blez delay slot) / 40181090,401810b8 mul.s
        if (t <= -0.5) {                                  // 40181080 dpcmp / 40181088 blez
            const double w = static_cast<double>(m + m);  // 401810c0 add.s / 401810bc fptodp -> s0
            const double s = t + 0.5;                     // 401810d4 dpadd
            const double q = s + s;                       // 401810e4 dpadd -> s1
            acc = w * (q + 1.0)                           // 401810fc dpadd / 4018110c dpmul -> s0
                  - q * static_cast<double>(pitch * -pitchNegFar);  // 4018111c fptodp / 4018112c dpmul
        } else {                                                    // 4018113c dpsub
            acc = static_cast<double>(m + m);                       // 40181098 add.s / 40181094 fptodp
        }
    }
    return static_cast<float>(acc + base);  // 401810a4 / 4018114c dpadd, 40181158 dptofp
}

#include "../demo/demo.h"
#include "../nico/nico_common.h"
#include "../animation/expression_data_point.h"

#include "../boss/boss_common.h"
// === end transitional wrapper ===
