#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../manager/collision/collision_point_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace kernel {
inline float iosGetATan2fExact(float y, float x);
}  // namespace kernel

namespace manager {
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
inline float GetPlaneSlopeDegree(const float* plane);
}  // namespace manager

namespace gamecore {

extern int DldSysUndefSymbol;
void* GetSCRCharaAIWorkPtr(void* obj);

// Exact port of checkTargetAngleThreshold (RETAIL GAMECORE 0x401595F8), unnamed FUN_401595f8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40152FC0 -- reports distance and angle; a steer past the limit picks the stop side
// UPGRADED: mods -- checkTargetAngleThreshold is hookable
// Arguments are the caller's PS2 frame and work addresses: a1 the wall hit record, a2 the edge-probe
// pair, a3/t0 the hit and edge probe indices, t1 = work+0x80, t2 = work, t3 the selected control row,
// the two stack words the distance and angle outputs; f12 the reach limit.
inline int checkTargetAngleThreshold(int32_t obj, uint32_t hit, uint32_t edge, int32_t hitIdx, int32_t edgeIdx,
                                     uint32_t ctlWork, uint32_t work, uint32_t selRow, float* outDist, float* outAngle,
                                     float maxDist) {
    AOM_MOD_HOOK(checkTargetAngleThreshold, obj, hit, edge, hitIdx, edgeIdx, ctlWork, work, selRow, outDist, outAngle,
                 maxDist);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    namespace xi = ::kernel::xff_import;

    const uint32_t ai = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(
        GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(obj)))));
    HorseWork* const horse = ::kernel::ps2mem::ps2ptr<HorseWork>(ai);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))))));
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));

    alignas(16) float point[4];  // sp+0x00
    const float* plane;          // s0
    if (edgeIdx != 0) {
        std::memcpy(point, ps2ptr<::manager::CollisionEdgeHit>(edge)->point, 16);
        plane = ps2ptr<::manager::CollisionEdgeHit>(edge)->plane;
    } else if (hitIdx == 0) {
        return 0;
    } else {
        std::memcpy(point, ps2ptr<::manager::CollisionPoint>(hit)->hitPoint, 16);
        plane = ::manager::GetGeometryPointerSurfacePlane(ps2ptr<::manager::GeometryPointer>(hit));
    }
    const float slopeMin = cc->slopeLimitAngle * 0x1.ca5dcp+5f;  // 0x42652EE0
    if (!(slopeMin <= std::fabs(::manager::GetPlaneSlopeDegree(plane))))
        return 0;

    float dist;
    {
        const vec4f d = vsub(load(ps2ptr<uint8_t>(lc->posPtr.addr)), load(point));
        dist = vsqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    }

    alignas(16) float dir[4];  // sp+0x10
    std::memcpy(dir, plane, 16);
    dir[1] = 0.0f;
    {
        vec4f v = load(dir);
        const float q = vrsqrt(1.0f, v.x * v.x + v.y * v.y + v.z * v.z);
        v.x *= q;
        v.y *= q;
        v.z *= q;
        store(dir, v);
    }

    // Rotation matrix of the class quaternion, rows sp+0x20..0x50.
    vec4f r0, r1, r2;
    {
        const vec4f q = load(cc->rootQuaternion);
        const vec4f one = {1.0f, 1.0f, 1.0f, 0.0f};
        const vec4f qr = {q.y, q.z, q.x, q.w};                           // vf11
        const vec4f q2 = {qr.x + qr.x, qr.y + qr.y, qr.z + qr.z, 0.0f};  // vf10
        const vec4f sq = {qr.x * q2.x, qr.y * q2.y, qr.z * q2.z, 0.0f};  // vf13
        const vec4f acc = {qr.y * q2.z, qr.z * q2.x, qr.x * q2.y, 0.0f};
        vec4f v15 = {acc.x + q2.x * qr.w, acc.y + q2.y * qr.w, acc.z + q2.z * qr.w, 0.0f};
        vec4f v16 = {acc.x - q2.x * qr.w, acc.y - q2.y * qr.w, acc.z - q2.z * qr.w, 0.0f};
        vec4f v17 = {sq.y * one.z + sq.x * one.x, sq.z * one.x + sq.y * one.y, sq.x * one.y + sq.z * one.z, 0.0f};
        v15 = {v15.y, v15.z, v15.x, 0.0f};
        vec4f v14 = {one.x - v17.x, one.y - v17.y, one.z - v17.z, 0.0f};
        v17 = vmove_yz(v17, v14);
        v14 = vmove_y(v14, v16);
        v16 = vmove_y(v16, v15);
        v15 = vmove_y(v15, v17);
        v14 = vmove_z(v14, v15);
        v15 = vmove_z(v15, v16);
        v16 = vmove_z(v16, v17);
        r0 = v14;
        r1 = v15;
        r2 = v16;
    }
    // Rigid inverse: transpose (MMI, fourth input row vf0); the translation row is vf0, so the new
    // fourth row is (-0 terms, 1).
    vec4f c0 = {r0.x, r1.x, r2.x, 0.0f};
    vec4f c1 = {r0.y, r1.y, r2.y, 0.0f};
    vec4f c2 = {r0.z, r1.z, r2.z, 0.0f};
    const float nt = 0.0f * -1.0f;
    vec4f c3 = {c0.x * nt + c1.x * nt + c2.x * nt, c0.y * nt + c1.y * nt + c2.y * nt, c0.z * nt + c1.z * nt + c2.z * nt,
                1.0f};
    const vec4f d = load(dir);
    const vec4f local = {
        c0.x * d.x + c1.x * d.y + c2.x * d.z + c3.x * d.w, c0.y * d.x + c1.y * d.y + c2.y * d.z + c3.y * d.w,
        c0.z * d.x + c1.z * d.y + c2.z * d.z + c3.z * d.w, c0.w * d.x + c1.w * d.y + c2.w * d.z + c3.w * d.w};
    const float angle = ::kernel::iosGetATan2fExact(local.x, local.z);

    *outDist = dist;
    *outAngle = angle;
    if (!(dist < maxDist))
        return 0;

    uint32_t& state = horse->turnState;
    float& stateTime = horse->turnTime;
    state = 0;
    bool dash = false;
    if (selRow != 0) {
        const uint32_t field = selRow + 4;
        const uint32_t v = *ps2ptr<uint32_t>(field);
        const uint32_t back = v & ::kernel::ps2mem::kBackRefOffsetMask;
        uint32_t base = back ? *ps2ptr<uint32_t>((field - back)) : 0u;
        if (base == static_cast<uint32_t>(DldSysUndefSymbol))
            base = 0;
        const uint32_t row =
            base ? static_cast<uint32_t>(
                       ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base))->dataAdrs) +
                       ((v >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                           static_cast<uint32_t>(
                               ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base))
                                   ->type->recordSize)
                 : 0u;
        dash = row == xi::rd32(xi::resolveImport("ScriptCtrlDef_SCRHorseDash"));
    }
    // ctlWork is work + 0x80 (chara_aiaction_decision passes s8 = s7 + 0x80): the stick block of the same record.
    ::manager::CharaControlInput* const ctl = ps2ptr<::manager::CharaControlInput>(
        ctlWork - static_cast<uint32_t>(offsetof(::manager::CharaControlInput, stickLengthSq)));
    ::manager::CharaControlInput* const input = ps2ptr<::manager::CharaControlInput>(work);
    const float steer = ctl->stickX;
    if (dash || std::fabs(steer) <= *ps2ptr<float>(horse->editData.addr)) {
        const uint32_t prev = horse->prevTurnState;
        const uint32_t hold = (0.0f <= angle) ? 2u : 1u;
        if (prev == hold && stateTime < 2.0f) {
            state = prev;
            stateTime = stateTime + gcGlobal()->gameDelta;
        } else {
            stateTime = 0.0f;
            state = (hold == 2u) ? 1u : 2u;
        }
        ctl->stickX = 0.0f;
    } else {
        stateTime = 0.0f;
        state = (0.0f < steer) ? 1u : 2u;
    }
    uint64_t& keys = reinterpret_cast<uint64_t&>(input->scriptCtrlStatus);
    const bool right = state == 1u;
    keys |= uint64_t{1} << (xi::importedRecordField(right ? "ScriptCtrlDef_SCRStopR" : "ScriptCtrlDef_SCRStopL",
                                                    offsetof(::gamecore::ScriptCtrlDef, statusBit)) &
                            63u);
    keys &= ~(uint64_t{1} << (xi::importedRecordField(right ? "ScriptCtrlDef_SCRStopL" : "ScriptCtrlDef_SCRStopR",
                                                      offsetof(::gamecore::ScriptCtrlDef, statusBit)) &
                              63u));
    return 1;
}

}  // namespace gamecore
