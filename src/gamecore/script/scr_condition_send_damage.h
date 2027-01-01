#pragma once
#include "../../manager/animation/script_animation_info_struct.h"
// SCRConditionSendDamageToCollisionObject3
// (GAMECORE preview 0x4013AF28..0x4013B3EC, 306 insns).
// UNRECOVERABLE: the ARGUMENT LIST, because no call site exists to settle it.
//   FACT (not a choice): the incoming registers actually read are a0 (-> s4), f12 (-> f20),
//   f13 (0x4013AF28 `neg.s f1,f13` and 0x4013AF94), f14 (0x4013AF8C/9C/A8), t0 (-> s7),
//   t1 (-> s5) and t3 (-> s6).  a1, a2, a3 and t2 are written before any read.
//   UNDECIDABLE: whether the three float arguments CONSUME the a1/a2/a3 integer slots (o32
//   style) or come from an independent FP pool (EABI), because both compile to byte-identical
//   PS2 code -- CLAUDE.md rule 8's canonical case.  The two readings give different C
//   signatures: 8 parameters with the floats in slots 1-3, or 11 with a1/a2/a3 as dead
//   integers.
//   CHOICE + TIE-BREAKER: the slot-consuming reading, because it is the only one that
//   EXPLAINS the skip -- t3 is read, so slots a1..t2 all exist, and under an independent-pool
//   reading a1/a2/a3 would be three dead parameters for no reason.  It also agrees with the
//   register map the sibling port independently recorded (see the duplicate note below), and
//   with SCRConditionSendDamageToCollisionObject2 (0x4013A310), whose prologue shows the same
//   a0 / f12 / f13 / t0 / t1 pattern with a1-a3 skipped.
//   t2 (unreadT2) is a real SLOT -- t3's use proves it -- but is never read here, so its type
//   is undecidable; spelled uint64_t to match its t0/t1 neighbours.
//   No call site anywhere constrains this: a scan of the whole preview GAMECORE image finds
//   ZERO `jal` words targeting 0x4013AF28 and ZERO data words equal to it, so this entry point
//   is reached only by name from the script runtime.
//
// ✅ COLUMN MAPPING SETTLED 2026-09-04.  The 28-COP2-op quaternion->matrix block at
// 0x4013AFC4..0x4013B02C was decoded instruction-by-instruction from raw MIPS.  The output is
// COLUMN-MAJOR: vf14/vf15/vf16 (stored at offsets 0/16/32) hold matrix columns 0/1/2, and the
// subsequent mat4×vec4 scales the first argument by v.x, confirming column-major layout.
// To access column 0, use rotMat[0,1,2], NOT rotMat[0,3,6].  This file previously used the
// transposed spelling (rows instead of columns) and has been corrected.  The tree split was
// 50/50 before; after fixes it is 6 sites using direct [0,1,2] for columns and 2 using
// transposed [0,3,6] for deliberate row/inverse extraction (time_attack's invCol0, and
// check_target_angle_threshold's broadcast row extraction).  Per-lane derivation recorded in
// session scratchpad/quat_matrix_decode.txt.
//
// ⚠ LIVENESS, and why none of the above is build-verified: this file is in NO translation unit.
// Its only includer is gamecore/gamecore.h:422, which nothing includes, and gamecore_active.h:758
// carries it commented out with a recorded "7 error(s), first: C2733 'GetLayoutClass'".  Agents
// cannot build, so the edits here are checked against the binary and by inspection only.  Note
// also that the declarations below are non-inline spellings of bodies that are `inline` in tree
// (filterGeometryAndDispatch in collision/geometry_filter_dispatch.h) -- the tree's usual
// "blocked provider, declared not included" convention, which an activation pass must reconcile
// before this file first compiles.

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint {0,0,0,1} — the reloc-named constant
#include <cstdint>
#include <cstring>
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "scr_data_ctrl_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../kernel/platform/coop_horse_backend.h"  // riddenHorse (UPGRADED)

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

namespace gamecore {
SCRDataCtrlWork* getSCRDataCtrlWork(void*);

int32_t filterGeometryAndDispatch(float angleDeg, void* charaObj, ::manager::GeometryPointer* geometry,
                                  uint64_t attrMask, uint64_t attrValue, void* listRef);

// Exact port of rejectSameObjFilter (PREVIEW GAMECORE 0x4013BA20), unnamed FUN_4013ba20
// Name invented: not in the binary
// UPGRADED: mods -- rejectSameObjFilter is hookable
inline int32_t rejectSameObjFilter(void* obj, void* excludeObj) {
    AOM_MOD_HOOK(rejectSameObjFilter, obj, excludeObj);
    return (obj != excludeObj) ? 1 : 0;
}
}  // namespace gamecore

namespace gamecore {

// Exact port of SCRConditionSendDamageToCollisionObject3 (RETAIL GAMECORE 0x401402F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013AF28 -- script control work offsets
// UPGRADED: mods -- SCRConditionSendDamageToCollisionObject3 is hookable
inline uint32_t SCRConditionSendDamageToCollisionObject3(
    int32_t selfObj,       // a0  — script/chara object handle
    float angleThreshold,  // f12 — angle threshold, forwarded to filterGeometryAndDispatch
    float sweepHalfWidth,  // f13 — sweep half-width (the ±X of probes 2 and 3)
    float sweepDistance,   // f14 — sweep forward distance (the Z of every probe)
    uint64_t attrMask,     // t0  — attribute filter mask
    uint64_t attrValue,    // t1  — expected attribute value
    uint64_t unreadT2,     // t2  — never read (0x4013B0C8 writes it); the slot is proven by t3's use
    void* dataTable)       // t3  — handle-based data table
{
    AOM_MOD_HOOK(SCRConditionSendDamageToCollisionObject3, selfObj, angleThreshold, sweepHalfWidth, sweepDistance,
                 attrMask, attrValue, unreadT2, dataTable);
    using namespace vu0;

    const vec4f probePoints[3] = {
        {0.0f, 0.0f, sweepDistance, 1.0f},            // sp+0x60
        {sweepHalfWidth, 0.0f, sweepDistance, 1.0f},  // sp+0x70
        {-sweepHalfWidth, 0.0f, sweepDistance, 1.0f}  // sp+0x80
    };

    // 0x4013AF38/0x4013AF40 reloc name='ZeroPoint' (the +0x10 stale decode; see banner).
    const vec4f zeroPoint = {::ZeroPoint[0], ::ZeroPoint[1], ::ZeroPoint[2], ::ZeroPoint[3]};

    static thread_local const std::uintptr_t s_hitRecord =
        ::kernel::ps2mem::createPartition(sizeof(int32_t) * 20, 0x10);
    int32_t* const hitRecord = reinterpret_cast<int32_t*>(s_hitRecord);

    for (int i = 0; i < 3; ++i) {
        // 0x4013AFB0 / 0x4013B104 / 0x4013B260: a0 = s4 = this function's OWN a0.
        ::manager::LayoutClass* const layout =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(selfObj)));
        const ::manager::LayoutClass* const obj = layout;

        // 0x4013AFB8 `lw a1,308(v0)` / 0x4013AFC0 `lw v1,316(v0)` — both 4-byte PS2 pointers.
        const uint32_t posPtr = obj->posPtr.addr;
        const uint32_t quatPtr = obj->quatPtr.addr;

        vec4f col0, col1, col2;  // vf14..vf16, 0x4013AFC4..B020
        quat_matrix_rows(load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(quatPtr))), col0, col1, col2);

        // 0x4013B030..0x4013B038: row 3 = the position, with `vmove.w vf4,vf0` forcing w = 1.0.
        const vec4f col3 = vmove_w(load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(posPtr))), VF00);

        // 0x4013B044..0x4013B068: ZeroPoint through the matrix = the ray ORIGIN.
        vec4f worldOrigin = mat4_mul_vec4(col0, col1, col2, col3, zeroPoint);
        // 0x4013B070..0x4013B094: the probe point through the matrix = the ray END POINT.
        vec4f worldEnd = mat4_mul_vec4(col0, col1, col2, col3, probePoints[i]);

        // a0 = s4 again; the word read here is the 9th (stack) argument below.
        const ::gamecore::SCRDataCtrlWork* const ctrl =
            ::gamecore::getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(selfObj)));
        const uint32_t userArgWord = ctrl->playerObj.addr;

        // 0x4013B0D0: a3 = gcGlobalVar+0x2B4, t0 = the 0x4013BA20 predicate, t1/t2/t3 = 0.
        const int64_t hit = ::manager::ClipCollisionDirectCallBack(
            hitRecord, reinterpret_cast<float*>(&worldOrigin), reinterpret_cast<float*>(&worldEnd),
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossColiGroup)),  // gcGlobalVar + 0x238
            &::gamecore::rejectSameObjFilter,                                                    // filterCb
            nullptr,                                                                             // preCb   (t1 = 0)
            nullptr,                                                                             // sweepCb (t2 = 0)
            nullptr,                                                                             // recCb   (t3 = 0)
            reinterpret_cast<void*>(static_cast<uintptr_t>(userArgWord)));

        // 0x4013B0D8 `beq v0,zero` — skip the dispatch on a miss.
        if (hit != 0) {
            // 0x4013B0F0: (f12, a0 = s4, a1 = sp+0x10, a2 = s7, a3 = s5, t0 = s6).
            const int32_t dispatched = ::gamecore::filterGeometryAndDispatch(
                angleThreshold, reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(selfObj))),
                reinterpret_cast<::manager::GeometryPointer*>(hitRecord), attrMask, attrValue, dataTable);
            // 0x4013B0F8 `bne v0,zero,0x4013B3BC` with `addiu v0,zero,1` in the delay slot.
            if (dispatched != 0) {
                return 1;
            }
        }
    }

    // 0x4013B3B8 `daddu v0,zero,zero`.
    return 0;
}

// Exact port of SCRFuncDamageSendFunc (RETAIL GAMECORE 0x40216288)
// UPGRADED: coop -- asks for the horse the player rides, whoever owns it
// UPGRADED: mods -- SCRFuncDamageSendFunc is hookable
// UNRECOVERABLE: the argument list. The body reads a0, a3, t0 and t2 only; no call site exists.
//   CHOICE: one slot per register a0..t2 in order, the unread a1/a2/t1 left unnamed. Tie-breaker:
//   the script runtime passes the SCRFunc argument registers positionally.
inline void SCRFuncDamageSendFunc(void* obj, uint64_t a1, uint64_t a2, int64_t attrMask, int64_t attrValue, uint64_t t1,
                                  uint32_t* damageRef) {
    AOM_MOD_HOOK(SCRFuncDamageSendFunc, obj, a1, a2, attrMask, attrValue, t1, damageRef);
    using ::kernel::ps2mem::ps2ptr;

    const int32_t info = ::manager::GetScriptAnimationGlobalBaseInfo();
    ::gamecore::SCRDataCtrlWork* const work = getSCRDataCtrlWork(obj);
    const bool riding = ::gamecore::nico_GetPlayerCharacterRidingHorseObject(work->playerObj.addr) != 0;
    const uint32_t player = work->playerObj.addr;
    const uint32_t horse = ::kernel::platform::coop::riddenHorse(static_cast<uint32_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)))));  // gcGlobalVar+0x2B4
    ::manager::LayoutClass* const target = work->playerLayout.get();
    uint8_t* const horseLayout = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(ps2ptr<uint8_t>(horse)));

    uint32_t damage = 0;
    {
        const uint32_t tag = *damageRef;
        const uint32_t base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                                  ? *reinterpret_cast<const uint32_t*>(reinterpret_cast<uint8_t*>(damageRef) -
                                                                       (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                                  : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            damage = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                     ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                         ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }

    alignas(16) float hit[4];
    if (!riding) {
        ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(ps2ptr<uint8_t>(player));
        ::manager::CharacterClass* const ccObj = ::manager::GetCharacterClass(ps2ptr<uint8_t>(player));
        ::manager::CharacterClass* const cc = ccObj;
        bool found = false;
        if (static_cast<const uint32_t>(layout->hasGeometryPointer) != 0) {
            uint8_t* const geo = reinterpret_cast<uint8_t*>(&layout->geometryPointer);
            const int64_t attr = static_cast<int64_t>(::manager::GetGeometryPointerCharColAttr(geo));
            const int64_t m = attrMask & attr;
            if ((attr & ::manager::kCollisionAttrBoss) != 0 &&
                (attrMask == -1 || (m != 0 && attrValue == -1) || m == attrValue)) {
                ::manager::GetGeometryPointerPosition(hit, reinterpret_cast<::manager::GeometryPointer*>(geo));
                found = true;
            }
        }
        if (!found && static_cast<const uint32_t>(ccObj->keepColHit) != 0 &&
            static_cast<const uint32_t>(ccObj->keepColHitFromRecord) != 0) {
            const int64_t attr = *ps2ptr<int64_t>(static_cast<uint32_t>(
                ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<uint8_t*>(&cc->keepColHitObject))));
            const int64_t m = attrMask & attr;
            if (attrMask == -1 || (m != 0 && attrValue == -1) || m == attrValue) {
                std::memcpy(hit, ccObj->keepColHitPos, 16);
                found = true;
            }
        }
        if (found) {
            const float* const p = ps2ptr<float>(target->posPtr.addr);
            const float dx = p[0] - hit[0], dy = p[1] - hit[1], dz = p[2] - hit[2];
            hit[3] = ::vu0::vsqrt(dx * dx + dy * dy + dz * dz) + 2.0f;
            ::manager::SendDamageLetter(
                0, ps2ptr<::manager::ScriptAnimationGlobalBaseInfo>(static_cast<uint32_t>(info))->damageRecvGroup,
                static_cast<int32_t>(damage), hit);
        }
    }

    {
        ::manager::LayoutClass* const layout = ::manager::GetLayoutClass(ps2ptr<uint8_t>(horse));
        ::manager::CharacterClass* const ccObj = ::manager::GetCharacterClass(ps2ptr<uint8_t>(horse));
        ::manager::CharacterClass* const cc = ccObj;
        bool found = false;
        if (static_cast<const uint32_t>(layout->hasGeometryPointer) != 0) {
            uint8_t* const geo = reinterpret_cast<uint8_t*>(&layout->geometryPointer);
            const int64_t attr = static_cast<int64_t>(::manager::GetGeometryPointerCharColAttr(geo));
            const int64_t m = attrMask & attr;
            if ((attr & ::manager::kCollisionAttrBoss) != 0 &&
                (attrMask == -1 || (m != 0 && attrValue == -1) || m == attrValue)) {
                ::manager::GetGeometryPointerPosition(hit, reinterpret_cast<::manager::GeometryPointer*>(geo));
                found = true;
            }
        }
        if (!found && static_cast<const uint32_t>(ccObj->keepColHit) != 0 &&
            static_cast<const uint32_t>(ccObj->keepColHitFromRecord) != 0) {
            const int64_t attr = *ps2ptr<int64_t>(static_cast<uint32_t>(
                ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<uint8_t*>(&cc->keepColHitObject))));
            const int64_t m = attrMask & attr;
            if (attrMask == -1 || (m != 0 && attrValue == -1) || m == attrValue) {
                std::memcpy(hit, ccObj->keepColHitPos, 16);
                found = true;
            }
        }
        if (found) {
            const uint8_t* const from = riding ? reinterpret_cast<const uint8_t*>(target) : horseLayout;
            const float* const p = ps2ptr<float>(reinterpret_cast<const ::manager::LayoutClass*>(from)->posPtr.addr);
            const float dx = p[0] - hit[0], dy = p[1] - hit[1], dz = p[2] - hit[2];
            hit[3] = ::vu0::vsqrt(dx * dx + dy * dy + dz * dz) + 2.0f;
            ::manager::SendDamageLetter(
                0, ps2ptr<::manager::ScriptAnimationGlobalBaseInfo>(static_cast<uint32_t>(info))->damageRecvGroup,
                static_cast<int32_t>(damage), hit);
        }
    }
}

}  // namespace gamecore
