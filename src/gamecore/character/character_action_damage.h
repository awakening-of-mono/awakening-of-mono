#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
#include "../../manager/collision/damage_class_struct.h"
#include "../../manager/collision/damage_def_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../script/scr_mode_status_struct.h"

void* get_game_camera(void* cameraman);  // global scope, camera/game_camera_look_at.h

namespace manager {
inline int32_t ClipCollisionVariableXZSurface(int32_t outBuf, int32_t startPosPtr, int32_t endPosPtr,
                                              int32_t collParams);
inline void ResetCharacterObjGeoDynamics(int32_t obj);
}  // namespace manager

namespace gamecore {

extern int DldSysUndefSymbol;
extern std::uint8_t* const gcGlobalVar;
inline void gameflowGameOver();
inline void aom_coopDownTick(std::uint32_t obj, std::uint32_t work);      // link/bridges/coop_down.h
inline bool aom_coopPlayerDown(std::uint32_t obj);                        // link/bridges/coop_down.h
inline void aom_coopFriendlyTick(std::uint32_t obj, std::uint32_t work);  // link/bridges/coop_friendly_fire.h
inline bool aom_bossRushRunning();                                        // ui/boss_rush_backend.h
inline void* get_main_cameraman();
inline int is_hit_leave_plane_game_camera(void* cameraData);

// Exact port of dispatchEntitySubAction (PREVIEW GAMECORE 0x4016D490), unnamed FUN_4016d490
// Name invented: not in the binary
// UPGRADED: mods -- dispatchEntitySubAction is hookable
inline std::int32_t dispatchEntitySubAction(std::int32_t obj, std::int32_t dmgRaw) {
    AOM_MOD_HOOK(dispatchEntitySubAction, obj, dmgRaw);
    ::manager::DamageClass* const dmg =
        ::kernel::ps2mem::ps2ptr<::manager::DamageClass>(static_cast<std::uint32_t>(dmgRaw));
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    alignas(16) float sp0[4];
    alignas(16) float geoMtx[16];
    alignas(16) float invGeoMtx[16];
    alignas(16) float geoQuatPos[8];
    alignas(16) float lwVec[4];
    alignas(16) float sp192[4];

    if (static_cast<std::int32_t>(dmg->damageType) != ::manager::kDamageTypeSheet)
        return -1;
    const std::uint32_t effRec = dmg->damageDef;
    if (effRec == 0)
        return -1;
    const std::uint32_t refCell = effRec + offsetof(::manager::DamageDef, reactionGeometryRef);
    const std::uint32_t tag = *ps2ptr<std::uint32_t>(refCell);
    const std::uint32_t back = tag & ::kernel::ps2mem::kBackRefOffsetMask;
    const std::uint32_t tbl = (back != 0) ? *ps2ptr<std::uint32_t>(refCell - back) : 0u;
    std::uint32_t reactionRec = 0;
    if (tbl != 0 && tbl != static_cast<std::uint32_t>(DldSysUndefSymbol)) {
        const std::uint32_t stride = ps2ptr<::kernel::SheetHeader>(tbl)->type->recordSize;
        reactionRec = ps2ptr<::kernel::SheetHeader>(tbl)->dataAdrs +
                      ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride;
    }
    if (reactionRec == 0)
        return 0;  // 0x4016D524, v0 = 0 in the delay slot

    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    ::manager::GetGeometryPointerQuatPos(geoQuatPos, &dmg->hitGeometryPointer);

    {  // 0x4016D550..D5C4: quat -> rotation rows, row 3 = (pos.xyz, 1)
        vec4f vf11 = load(geoQuatPos);
        const vec4f vf12 = vaddbc_xyz_w(VF00, VF00);
        vec4f vf14{}, vf15{}, vf16{}, vf17{};
        vec4f acc = vopmula(vf11, vf12);
        vf11 = vmove_xyz(vf11, vmadd_xyz(acc, VF00, VF00));
        const vec4f vf10 = vmadd_xyz(acc, vf11, vf12);
        const vec4f vf13 = vmul(vf11, vf10);
        acc = vopmula(vf11, vf10);
        vf15 = vmove_xyz(vf15, vmaddbc_xyz_w(acc, vf10, vf11));
        vf16 = vmove_xyz(vf16, vmsubbc_xyz_w(acc, vf10, vf11));
        acc = vopmula(vf13, vf12);
        vf17 = vmadd_xyz(acc, vf13, vf12);
        acc = vopmula(vf15, vf12);
        vf15 = vmove_xyz(vf15, vmadd_xyz(acc, VF00, VF00));
        vf14 = vmove_xyz(vf14, vsub(vf12, vf17));
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);
        store(geoMtx + 0, vf14);
        store(geoMtx + 4, vf15);
        store(geoMtx + 8, vf16);
        store(geoMtx + 12, vmove_w(load(geoQuatPos + 4), VF00));
    }
    {  // 0x4016D5CC..D640: rigid inverse geoMtx -> invGeoMtx
        const vec4f vf24r = load(geoMtx + 12);
        const vec4f vf25r = vsubbc_w(VF00, VF00);  // vsubbc.x.w: .x = 0 - 1, the only lane read
        vec4f vf28 = vmulbc_xyz_x(vf24r, vf25r);
        vf28.w = 0.0f;  // vsub.w vf28,vf28,vf28
        const vec4i t0 = load_i(geoMtx + 0), t1 = load_i(geoMtx + 4), t2 = load_i(geoMtx + 8);
        const vec4i t3 = load_i(&VF00);
        const vec4i t4 = pextlw(t1, t0), t5 = pextuw(t1, t0);
        const vec4i t6 = pextlw(t3, t2), t7 = pextuw(t3, t2);
        store_i(invGeoMtx + 0, pcpyld(t6, t4));
        store_i(invGeoMtx + 4, pcpyud(t4, t6));
        store_i(invGeoMtx + 8, pcpyld(t7, t5));
        vec4f acc = vmulabc_x(load(invGeoMtx + 0), vf28);
        acc = vmaddabc_y(acc, load(invGeoMtx + 4), vf28);
        acc = vmaddabc_z(acc, load(invGeoMtx + 8), vf28);
        vec4f vf29 = vmaddbc_w(acc, VF00, vf28);
        vf29.w = vf29.w - vf29.w;
        vf29.w = vf29.w + VF00.w;
        store(invGeoMtx + 12, vf29);
    }

    const std::int32_t type = *ps2ptr<std::int32_t>(reactionRec);
    const float* const s1f = ps2ptr<float>(reactionRec);
    if (type == 3) {  // 0x4016D6F8
        const vec4f vf5 = load(ps2ptr<float>(lc->posPtr.addr));
        store(sp0, vmove_xyz(vf5, vsub(vf5, load(geoMtx + 12))));
        {
            vec4f v = load(sp0);
            const vec4f sq = vmul(v, v);
            const float q = vrsqrt(1.0f, (sq.x + sq.y) + sq.z);
            v = vmove_xyz(v, vmulq(v, q));
            store(sp0, v);
        }
        store(sp0, vmulbc_xyz_x(load(sp0), qmtc2(s1f[3])));
        return 0;
    }
    if (type < 4) {
        if (type != 2)
            return -1;
        sp192[0] = s1f[1];  // 0x4016D688
        sp192[1] = s1f[2];
        sp192[2] = s1f[3];
        *reinterpret_cast<std::uint32_t*>(&sp192[3]) = 0;
        std::memcpy(lwVec, sp192, 16);
        ::manager::ExchangeLWVector(lwVec, lwVec);
        const vec4f vf8 = load(lwVec);
        vec4f acc = vmulabc_x(load(geoMtx + 0), vf8);
        acc = vmaddabc_y(acc, load(geoMtx + 4), vf8);
        acc = vmaddabc_z(acc, load(geoMtx + 8), vf8);
        store(sp0, vmaddbc_w(acc, load(geoMtx + 12), vf8));
        return 0;
    }
    if (type != 4)
        return -1;
    {  // 0x4016D750
        const vec4f vf5 = load(ps2ptr<float>(lc->posPtr.addr));
        store(sp0, vmove_xyz(vf5, vsub(vf5, load(geoMtx + 12))));
        *reinterpret_cast<std::uint32_t*>(&sp0[3]) = 0;
        vec4f vf8 = load(sp0);
        vec4f acc = vmulabc_x(load(invGeoMtx + 0), vf8);
        acc = vmaddabc_y(acc, load(invGeoMtx + 4), vf8);
        acc = vmaddabc_z(acc, load(invGeoMtx + 8), vf8);
        store(sp192, vmaddbc_w(acc, load(invGeoMtx + 12), vf8));
        *reinterpret_cast<std::uint32_t*>(&sp192[1]) = 0;
        {
            vec4f v = load(sp192);
            const vec4f sq = vmul(v, v);
            const float q = vrsqrt(1.0f, (sq.x + sq.y) + sq.z);
            v = vmove_xyz(v, vmulq(v, q));
            store(sp192, v);
        }
        store(sp192, vmulbc_xyz_x(load(sp192), qmtc2(s1f[3])));
        sp192[1] = s1f[2];
        vf8 = load(sp192);
        acc = vmulabc_x(load(geoMtx + 0), vf8);
        acc = vmaddabc_y(acc, load(geoMtx + 4), vf8);
        acc = vmaddabc_z(acc, load(geoMtx + 8), vf8);
        store(sp0, vmaddbc_w(acc, load(geoMtx + 12), vf8));
    }
    return 0;
}

// Exact port of processCharacterActionDamage (RETAIL GAMECORE 0x40175620), unnamed FUN_4016d830
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016D830 -- sheet 2 kills, PRAY skips the turn, game over by gameflowGameOver, grip regen flag, camera leave-plane reset; edit-work, animation and character offsets
// UPGRADED: coop -- with two players in play an empty life is a down (a revive or bleed-out) instead of the game over; a friendly hit lands before the life test
// UPGRADED: boss_rush -- no natural life regeneration during a run (every mode); the run's heal after each kill is the only one
// UPGRADED: mods -- processCharacterActionDamage is hookable
inline void processCharacterActionDamage(std::int32_t obj) {
    AOM_MOD_HOOK(processCharacterActionDamage, obj);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::importedRecordField;
    using ::kernel::xff_import::resolveImport;
    using ::kernel::xff_import::rd32;

    const std::uint32_t objU = static_cast<std::uint32_t>(obj);
    void* const objP = reinterpret_cast<void*>(static_cast<std::uintptr_t>(objU));
    const float zero = 0.0f;
    auto dt = []() { return gcGlobal()->gameDelta; };
    auto animData = [objU]() {
        return *ps2ptr<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(::manager::GetAnimationClass(ps2ptr<std::uint8_t>(objU))));
    };
    auto animRate = [&animData](std::uint32_t off) { return *ps2ptr<float>(animData() + off); };

    const std::uint32_t work =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(objP)));  // s3
    ::gamecore::PlayerWork* const workObj = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(work);
    handleCollisionTwoBoneRayWeapon(static_cast<std::uint64_t>(objU), workObj);
    const float hpBefore = getPlayerHp();  // f21
    workObj->actionDamageFlag = 0;
    auto pd = [workObj](std::uint32_t off) { return *ps2ptr<float>(workObj->editWorkInitData.addr + off); };
    const std::uint32_t dmg = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    ::manager::DamageClass* const dmgObj = ps2ptr<::manager::DamageClass>(dmg);
    const std::int32_t kind = static_cast<std::int32_t>(dmgObj->damageType);

    if (kind == ::manager::kDamageTypeSheet) {
        const std::uint32_t geo = dmg + offsetof(::manager::DamageClass, hitGeometryPointer);  // s7
        uint8_t* const lc = reinterpret_cast<uint8_t*>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));  // s4
        ::manager::LayoutClass* const lcObj =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(lc));
        alignas(16) float geoPos[4];
        alignas(16) float pushVec[4];
        alignas(16) float awayDir[4];
        ::manager::GetGeometryPointerPosition(geoPos, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(geo));
        store(pushVec, vsub(load(ps2ptr<float>(lcObj->posPtr.addr)), load(geoPos)));
        {
            const vec4f v = load(pushVec);
            store(awayDir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
        }
        const float push = dmgObj->damageAmount * pd(0x3C) + 1.0f;
        store(pushVec, vmulbc_xyz_x(load(awayDir), qmtc2(push)));

        if (::manager::GetDamagerClassDamageSheetType(ps2ptr<std::uint8_t>(dmg)) == 2) {
            setPlayerHp(0.0f);
        } else if (dmgObj->damageDef != 0 && 0.0f < dmgObj->damageAmount) {
            ::manager::CharacterClass* const cc =
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // s6
            addPlayerHp(-dmgObj->damageAmount);
            {
                const std::uint32_t refCell = dmgObj->damageDef + offsetof(::manager::DamageDef, hitEffectRef);
                const std::uint32_t tag = *ps2ptr<std::uint32_t>(refCell);
                const std::uint32_t back = tag & ::kernel::ps2mem::kBackRefOffsetMask;
                const std::uint32_t tbl = (back != 0) ? *ps2ptr<std::uint32_t>(refCell - back) : 0u;
                std::uint32_t ref = 0;
                if (tbl != 0 && tbl != static_cast<std::uint32_t>(DldSysUndefSymbol)) {
                    const std::uint32_t stride = ps2ptr<::kernel::SheetHeader>(tbl)->type->recordSize;
                    ref =
                        ps2ptr<::kernel::SheetHeader>(tbl)->dataAdrs +
                        ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride;
                }
                if (ref != 0)
                    ::manager::ExecEff(static_cast<std::uint64_t>(refCell), static_cast<std::int64_t>(obj), objU, 0u,
                                       0u);
            }

            if (static_cast<std::uint32_t>(workObj->ridingFlag) == 0 &&
                cc->controlMode != rd32(resolveImport("ControlMode_PLAYER_PRAY"))) {
                const std::uint32_t effRec = dmgObj->damageDef;
                const float* unitVec = nullptr;
                float* turn = nullptr;
                alignas(16) float dirTurnQuat[4];
                alignas(16) float axisTurnQuat[4];
                switch (ps2ptr<::manager::DamageDef>(effRec)->reactionType) {
                case ::manager::kDamageReactionFacePush: {
                    vec4f vf7 = load(pushVec);
                    vf7.x = vf7.x * vf7.x;
                    vf7.z = vf7.z * vf7.z;
                    vf7.x = vf7.x + vf7.z;
                    float floorSq;
                    const std::uint32_t floorBits = 0x38D1B716u;
                    std::memcpy(&floorSq, &floorBits, 4);
                    if (!(floorSq < vf7.x))
                        break;
                    alignas(16) float invLayoutMtx[16];
                    alignas(16) float dir[4];
                    const float* lcQuat = ps2ptr<float>(lcObj->quatPtr.addr);
                    {
                        vec4f r0, r1, r2;
                        quat_matrix_rows(load(lcQuat), r0, r1, r2);
                        store(invLayoutMtx + 0, r0);
                        store(invLayoutMtx + 4, r1);
                        store(invLayoutMtx + 8, r2);
                    }
                    store(invLayoutMtx + 12, VF00);
                    {
                        // The rigid inverse: MMI 3x3 transpose, translation -R^T * row3.
                        const vec4f vf28 = vmove_w(vmulbc_xyz_x(load(invLayoutMtx + 12), vsubbc_w(VF00, VF00)),
                                                   vec4f{0.0f, 0.0f, 0.0f, 0.0f});
                        const vec4i row0 = load_i(invLayoutMtx + 0), row1 = load_i(invLayoutMtx + 4),
                                    row2 = load_i(invLayoutMtx + 8);
                        const vec4i vf0Row = load_i(&VF00);
                        const vec4i lo01 = pextlw(row1, row0), hi01 = pextuw(row1, row0);
                        const vec4i lo23 = pextlw(vf0Row, row2), hi23 = pextuw(vf0Row, row2);
                        store_i(invLayoutMtx + 0, pcpyld(lo23, lo01));
                        store_i(invLayoutMtx + 4, pcpyud(lo01, lo23));
                        store_i(invLayoutMtx + 8, pcpyld(hi23, hi01));
                        vec4f vf29 = mat4_mul_vec4(load(invLayoutMtx + 0), load(invLayoutMtx + 4),
                                                   load(invLayoutMtx + 8), VF00, vf28);
                        vf29.w = vf29.w - vf29.w;
                        vf29.w = vf29.w + VF00.w;
                        store(invLayoutMtx + 12, vf29);
                    }
                    store(dir, mat4_mul_vec4(load(invLayoutMtx + 0), load(invLayoutMtx + 4), load(invLayoutMtx + 8),
                                             load(invLayoutMtx + 12), load(awayDir)));
                    *reinterpret_cast<std::uint32_t*>(&dir[1]) = 0;
                    {
                        const vec4f v = load(dir);
                        store(dir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
                    }
                    store(dir, vmulbc_xyz_x(load(dir), qmtc2(-1.0f)));
                    ::kernel::GetYRotQuaternionFromDir(dirTurnQuat, dir);
                    turn = dirTurnQuat;
                    break;
                }
                case ::manager::kDamageReactionAxisX:
                    unitVec = ::XUnitVector;
                    break;
                case ::manager::kDamageReactionAxisNegX:
                    unitVec = ::XUnitVectorInv;
                    break;
                case ::manager::kDamageReactionAxisY:
                    unitVec = ::YUnitVector;
                    break;
                case ::manager::kDamageReactionAxisNegY:
                    unitVec = ::YUnitVectorInv;
                    break;
                case ::manager::kDamageReactionAxisZ:
                    unitVec = ::ZUnitVector;
                    break;
                case ::manager::kDamageReactionAxisNegZ:
                    unitVec = ::ZUnitVectorInv;
                    break;
                default:
                    break;
                }
                if (unitVec != nullptr) {  // 0x40175AF8
                    alignas(16) float worldAxis[4];
                    alignas(16) float geoMtx[16];
                    alignas(16) float geoQuatPos[8];
                    alignas(16) float invLayoutMtx[16];
                    alignas(16) float dir[4];
                    ::manager::GetGeometryPointerQuatPos(geoQuatPos,
                                                         ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(geo));
                    {
                        vec4f r0, r1, r2;
                        quat_matrix_rows(load(geoQuatPos), r0, r1, r2);
                        store(geoMtx + 0, r0);
                        store(geoMtx + 4, r1);
                        store(geoMtx + 8, r2);
                    }
                    store(geoMtx + 12, vmove_w(load(geoQuatPos + 4), VF00));
                    store(worldAxis, mat4_mul_vec4(load(geoMtx + 0), load(geoMtx + 4), load(geoMtx + 8),
                                                   load(geoMtx + 12), load(unitVec)));
                    {
                        vec4f r0, r1, r2;
                        quat_matrix_rows(load(ps2ptr<float>(lcObj->quatPtr.addr)), r0, r1, r2);
                        store(invLayoutMtx + 0, r0);
                        store(invLayoutMtx + 4, r1);
                        store(invLayoutMtx + 8, r2);
                    }
                    store(invLayoutMtx + 12, VF00);
                    {
                        // The rigid inverse: MMI 3x3 transpose, translation -R^T * row3.
                        const vec4f vf28 = vmove_w(vmulbc_xyz_x(load(invLayoutMtx + 12), vsubbc_w(VF00, VF00)),
                                                   vec4f{0.0f, 0.0f, 0.0f, 0.0f});
                        const vec4i row0 = load_i(invLayoutMtx + 0), row1 = load_i(invLayoutMtx + 4),
                                    row2 = load_i(invLayoutMtx + 8);
                        const vec4i vf0Row = load_i(&VF00);
                        const vec4i lo01 = pextlw(row1, row0), hi01 = pextuw(row1, row0);
                        const vec4i lo23 = pextlw(vf0Row, row2), hi23 = pextuw(vf0Row, row2);
                        store_i(invLayoutMtx + 0, pcpyld(lo23, lo01));
                        store_i(invLayoutMtx + 4, pcpyud(lo01, lo23));
                        store_i(invLayoutMtx + 8, pcpyld(hi23, hi01));
                        vec4f vf29 = mat4_mul_vec4(load(invLayoutMtx + 0), load(invLayoutMtx + 4),
                                                   load(invLayoutMtx + 8), VF00, vf28);
                        vf29.w = vf29.w - vf29.w;
                        vf29.w = vf29.w + VF00.w;
                        store(invLayoutMtx + 12, vf29);
                    }
                    store(dir, mat4_mul_vec4(load(invLayoutMtx + 0), load(invLayoutMtx + 4), load(invLayoutMtx + 8),
                                             load(invLayoutMtx + 12), load(worldAxis)));
                    *reinterpret_cast<std::uint32_t*>(&dir[1]) = 0;
                    {
                        const vec4f v = load(dir);
                        store(dir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
                    }
                    store(dir, vmulbc_xyz_x(load(dir), qmtc2(-1.0f)));
                    ::kernel::GetYRotQuaternionFromDir(axisTurnQuat, dir);
                    turn = axisTurnQuat;
                }
                if (turn != nullptr) {  // 0x40175D2C
                    float* const q = turn;
                    store(q, quat_mul(load(q), load(ps2ptr<float>(lcObj->quatPtr.addr))));
                    ::manager::SetLayoutClassRootQuaternion(lc, q);
                    workObj->actionDamageFlag = 1;
                }
            }

            if (::manager::GetDamagerClassDamageSheetType(ps2ptr<std::uint8_t>(dmg)) == 13)
                addPlayerHp(-dmgObj->damageAmount * dt());
        }
        dispatchEntitySubAction(obj, static_cast<std::int32_t>(dmg));  // 0x40175DB8
    } else if (kind == ::manager::kDamageTypeLetterSelf) {
        const std::int32_t sub = dmgObj->weaponType;
        if (sub == ::manager::kDamageWeaponFall) {
            float f12 = dmgObj->attackParam;
            const float hi = pd(0x30);
            if (hi <= f12) {
                setPlayerHp(0.0f);
            } else {
                const float lo = pd(0x2C);
                if (lo < f12) {
                    f12 = f12 - lo;
                    const float span = hi - lo;
                    f12 = -f12;
                    f12 = f12 * 100.0f;
                    f12 = ::vu0::ps2_div(f12, span);
                    addPlayerHp(f12);
                }
            }
        } else if (sub == ::manager::kDamageWeaponBound) {
            addPlayerHp(-dmgObj->attackParam);
        }
    }

    const std::int32_t* const enableDeath = ::kernel::ps2mem::ps2ptr<const std::int32_t>(
        static_cast<std::uint32_t>(cell::gamecore::playerEnableDeath));  // playerEnableDeath
    aom_coopFriendlyTick(objU, work);
    aom_coopDownTick(objU, work);
    if (workObj->deathLatched == 0 && getPlayerHp() <= 0.0f) {  // 0x40175DC4
        if (*enableDeath != 0) {
            workObj->deathLatched = 1;
            if (!aom_coopPlayerDown(objU))
                gameflowGameOver();
        } else {
            float hpFloor;
            const std::uint32_t hpFloorBits = 0x3C23D70Au;
            std::memcpy(&hpFloor, &hpFloorBits, 4);
            setPlayerHp(hpFloor);
        }
    }
    if (getPlayerHp() <= 0.0f && *enableDeath != 0)
        ::manager::CharaCtrlSetScriptCtrlStatus(
            objP,
            importedRecordField("ScriptCtrlDef_SCRPlayerLifeEmpty", offsetof(::gamecore::ScriptCtrlDef, statusBit)));

    if (0.0f < getPlayerHp()) {  // 0x40175E54
        if (animData() != 0 && animRate(0xB4) < 0.0f) {
            reinterpret_cast<std::uint32_t&>(workObj->damageTimer) = 0;
        } else if (getPlayerHp() < hpBefore) {
            reinterpret_cast<std::uint32_t&>(workObj->damageTimer) = 0;
        } else {
            workObj->damageTimer = workObj->damageTimer + dt();
        }

        if (animData() != 0 && zero < animRate(0xB4)) {  // 0x40175EC0
            if (pd(0x5C) < workObj->damageTimer && !aom_bossRushRunning()) {
                const float rate = pd(0x58);
                const float step = dt();
                const float hpRate = (animData() == 0) ? rate * zero : animRate(0xB4) * rate;
                addPlayerHp(hpRate * step);
            }
        } else if (animData() != 0 && animRate(0xB4) < zero) {  // 0x40175F50
            const float step = dt();
            const float rate = pd(0x60);
            const float hpRate = (animData() == 0) ? rate * zero : animRate(0xB4) * rate;
            addPlayerHp(hpRate * step);
        }
    }

    if (getPlayerHp() <= pd(0xC)) {  // 0x40175FC0
        if (nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint64_t>(objU)) == 0) {
            ::manager::CharaCtrlSetScriptCtrlStatus(
                objP, importedRecordField("ScriptCtrlDef_SCRPlayerBreathless",
                                          offsetof(::gamecore::ScriptCtrlDef, statusBit)));
            ::manager::CharaCtrlSetScriptCtrlStatus(
                objP, importedRecordField("ScriptCtrlDef_SCRPlayerBreathlessEndStop",
                                          offsetof(::gamecore::ScriptCtrlDef, statusBit)));
        }
    }

    {
        const float grab = workObj->gripDamage;  // 0x40176014
        if (grab < 0.0f) {
            addPlayerGrip(grab * pd(0x0));
            if (getPlayerGrip() == 0.0f)
                workObj->damageCooldown = pd(0x8);
        }
    }

    bool gripped = false;  // s4
    ::manager::CharacterClass* const charCls =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    if (charCls->waterIn != 0) {  // 0x40176060
        // ClipCollisionVariableXZSurface takes its vectors as 4-byte PS2 words.
        static thread_local const std::uintptr_t s_probe = ::kernel::ps2mem::createPartition(0x30, 0x10);
        float* const headPos = reinterpret_cast<float*>(s_probe);
        float* const probeFrom = headPos + 4;
        float* const probeTo = headPos + 8;
        const std::uint32_t headExp = resolveImport("SkelFocusDef_PLAYER_HEAD");
        SCRGetCharNodePos(headPos, static_cast<std::uint64_t>(objU),
                          reinterpret_cast<void*>(static_cast<std::uintptr_t>(headExp ? rd32(headExp) : 0u)));
        store(probeFrom, vmulbc_x(load(::YUnitVector), qmtc2(pd(0x24))));
        store(probeFrom, vadd_xyz(load(probeFrom), load(headPos)));
        probeFrom[3] = 1.0f;
        const float depth = 3.0f;
        std::uint8_t* const surfWork = reinterpret_cast<uint8_t*>(&gcGlobal()->worldColiGroup);
        auto depthOf = [obj]() {
            return ps2ptr<::manager::CharacterClass>(
                       reinterpret_cast<std::uintptr_t>(
                           ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))))
                ->waterIntrusion;
        };

        if (animData() != 0 && animRate(0xB8) < zero) {
            if (::manager::ClipCollisionVariableXZSurface(
                    0, static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(probeFrom)),
                    static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(headPos)),
                    static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(surfWork))) != 0 ||
                depth <= depthOf()) {
                gripped = true;
                workObj->damageCooldownArmed = 1;
                const float step = dt();
                addPlayerGrip((animData() == 0) ? step * zero : animRate(0xB8) * step);
            }
        } else {  // 0x40176180
            store(probeTo, vmulbc_x(load(::YUnitVector), qmtc2(pd(0x28))));
            store(probeTo, vadd_xyz(load(probeTo), load(headPos)));
            probeTo[3] = 1.0f;
            if (CheckUnderVariableXZSurface(nullptr, reinterpret_cast<const std::uint8_t*>(probeFrom),
                                            reinterpret_cast<const std::uint8_t*>(probeTo), surfWork) != 0 ||
                depth <= depthOf()) {
                gripped = true;
                workObj->damageCooldownArmed = 1;
                const float step = dt();
                addPlayerGrip(-std::fabs(pd(0x10)) * step);
            }
        }
    }

    {
        const float cool = workObj->damageCooldown;  // 0x40176218
        if (0.0f < cool) {
            const float left = cool - dt();
            workObj->damageCooldown = left;
            if (left < 0.0f)
                workObj->damageCooldown = 0.0f;
        }
    }

    if (!gripped) {  // 0x40176244
        if (animData() != 0 && animRate(0xB0) < zero) {
            const float step = dt();
            const float rate = pd(0x0);
            const float gripRate = (animData() == 0) ? step * zero : step * animRate(0xB0);
            addPlayerGrip(gripRate * rate);
            if (getPlayerGrip() == 0.0f)
                workObj->damageCooldown = pd(0x8);
        } else {  // 0x401762E8
            const float grip = getPlayerGrip();
            if (grip <= getPlayerMaxGrip()) {
                if (workObj->damageCooldownArmed != 0) {
                    addPlayerGrip(std::fabs(pd(0x14)) * dt());
                    reinterpret_cast<std::uint32_t&>(workObj->damageCooldown) = 0;
                    const float now = getPlayerGrip();
                    if (now == getPlayerMaxGrip())
                        workObj->damageCooldownArmed = 0;
                } else if (animData() != 0 && zero < animRate(0xB0) && zero <= workObj->gripDamage) {  // 0x40176350
                    const float step = dt();
                    const float rate = pd(0x4);
                    const float gripRate = (animData() == 0) ? rate * zero : animRate(0xB0) * rate;
                    addPlayerGrip(gripRate * step);
                }
            }
        }
    }

    reinterpret_cast<std::uint32_t&>(workObj->gripDamage) = 0;  // 0x401763D4 (delay slot)
    if (getPlayerGrip() <= 0.0f)
        ::manager::CharaCtrlSetScriptCtrlStatus(
            objP, importedRecordField("ScriptCtrlDef_SCRPlayerJump", offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    setrollup(getNowPowerRatio());
    player_updateSlipEffect(ps2ptr<std::uint8_t>(objU), workObj->slipEffect);

    if (is_hit_leave_plane_game_camera(::get_game_camera(get_main_cameraman())) != 0) {  // 0x40176424
        ::manager::CharacterClass* const cc =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        const float reach = 1000.0f;
        const std::uint32_t pos = cc->layout.posPtr.addr;
        cc->fallDownDamage = reach;
        cc->fallDistance = reach;
        std::memcpy(cc->fallDownTopPos, ps2ptr<std::uint8_t>(pos), 16);
        cc->fallDownTopPos[1] = cc->fallDownTopPos[1] + reach;
    }

    {
        ::gamecore::PlayerWork* const w = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(objP))));  // s1
        ::manager::CharacterClass* const cc =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // s0
        if (w->groundGeometry != 0 && static_cast<const std::uint32_t>(cc->layout.hasGeometryPointer) != 0 &&
            (w->groundColAttr & ::manager::kCollisionAttrBoss) != 0 &&
            (cc->parentColAttr & ::manager::kCollisionAttrBoss) == 0) {
            ::manager::ResetCharacterObjGeoDynamics(obj);
        }
        w->groundGeometry = static_cast<const std::uint32_t>(cc->layout.hasGeometryPointer);
        w->groundColAttr = cc->parentColAttr;
    }
    player_AvoidDangerCliff(static_cast<std::int32_t>(obj),
                            static_cast<int>(work + offsetof(::gamecore::PlayerWork, avoidDangerCliffWork)));
    player_updateAttrStatusAndFindHangPosWithFallDown(static_cast<std::uintptr_t>(objU),
                                                      reinterpret_cast<std::uint8_t*>(&workObj->hangPointWork),
                                                      workObj->ridingFlag);
}

}  // namespace gamecore
