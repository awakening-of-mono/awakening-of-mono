#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/input/pad_manager_data.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
#include "../script/scr_mode_status_struct.h"
#include "../ai/ai_util/edit_work_init_data_struct.h"
#include "../path/user_path_work_struct.h"
#include "../../manager/collision/collision_point_struct.h"

// CheckControlDef (MANAGER 0x4024C8C8): manager/character/check_control_def.h.
extern "C" std::int32_t CheckControlDef(std::int32_t obj, std::int32_t cc, std::int32_t def, std::int32_t childRef);

namespace kernel {
inline float iosGetATan2fExact(float y, float x);
int32_t isysGroupForFirst(int32_t groupId);
int32_t isysGroupForNext(int32_t prevObjPtr);
void isysGroupForExit(int32_t objPtr);
}  // namespace kernel

namespace manager {
inline int checkScriptControlDef(uint64_t padState, int32_t controlDef, int defaultVal);
inline void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId, int32_t flags);
inline int CheckCollisionInsideOfObjectBoundary(float margin, const std::uint8_t* obj, const float* position);
inline std::int64_t ClipCollisionDirectCallBackObjAry(std::int32_t* out, float* pos, float* ray, std::int32_t* objAry,
                                                      std::int32_t objCount, std::int32_t (*filterCb)(void*, void*),
                                                      std::int32_t (*preCb)(void*, void*, void*, void*, float),
                                                      std::int32_t (*sweepCb)(void*, void*, void*),
                                                      std::int32_t (*recCb)(void*, void*), void* userArg);
inline int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                           int32_t (*filterCb)(void*, void*),
                                           int32_t (*preCb)(void*, void*, void*, void*, float),
                                           int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                           void* userArg);
inline int32_t ReconstructCollisionEdgeLinkDBVWallFinder(int32_t finder, int32_t* collisionDB);
inline bool ClipEdgeLinkDBFinder(float* workPt, int32_t p2, const float* start, int32_t edgeLinkDB, float f12);
inline const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
inline float GetPlaneSlopeDegree(const float* plane);
inline uint64_t GetGeometryPointerCharColAttr(const void* geo);
inline float GetTurnYAngleFromGlobalDir(const float* quat, const float* refDir);
void GetGeometryPointerSurfaceYTopZMinusPlaneCoordQuaternion(uint8_t* output, const ::manager::GeometryPointer* input);
}  // namespace manager

inline float getValueInterp(float fromValue, float toValue, float total, float current);

namespace gamecore {

extern int DldSysUndefSymbol;
void* GetSCRCharaAIWorkPtr(void* obj);
inline uint64_t nico_GetGeometryPointerAttr(void* geo);
inline float adjustAnglePI(float angle);
inline int32_t isCollisionValidBasic(int32_t collResult);
inline int32_t isCollisionValidMovement(int32_t collResult);
inline uint32_t calculateSteeringRotation(float turnInput, std::uintptr_t charaObj, std::uintptr_t stateRec,
                                          std::uintptr_t controlInputAddr);
inline int checkTargetAngleThreshold(int32_t obj, uint32_t hit, uint32_t edge, int32_t hitIdx, int32_t edgeIdx,
                                     uint32_t ctlWork, uint32_t work, uint32_t selRow, float* outDist, float* outAngle,
                                     float maxDist);
inline ::gamecore::PassageWork* getPassageWork(void* pathWorkBytes, uint32_t passageIndex);
inline void* getLineDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx);
inline void computeDistAndLocalAngle(int32_t obj, float* outDist, float* outAngle, const float* point,
                                     const float* plane);
inline int32_t checkDamageThresholdAngleWithRecheck(int32_t objHandle, void* p1, uint8_t* p2, void* geo,
                                                    int32_t rawFlag0, int32_t rawFlag1, int32_t deepVerifyFlag,
                                                    uint8_t* stateRec, uint8_t* ctrlObj, float* outDist,
                                                    float* outAngle, float steerDist, float touchWallDist,
                                                    float angleStopDist, float angleStopDeg, float forceStopLength);

// Exact port of charaAIActionForceSlowDown (PREVIEW GAMECORE 0x40152910), unnamed FUN_40152910
// Name invented: not in the binary
// UPGRADED: mods -- charaAIActionForceSlowDown is hookable
inline uint32_t charaAIActionForceSlowDown(uint32_t ccMoveRaw, uint32_t outState, uint32_t selRow, uint32_t work,
                                           float speedThreshold) {
    AOM_MOD_HOOK(charaAIActionForceSlowDown, ccMoveRaw, outState, selRow, work, speedThreshold);
    ::manager::AnimationClass* const ccMove = ::kernel::ps2mem::ps2ptr<::manager::AnimationClass>(ccMoveRaw);
    namespace xi = ::kernel::xff_import;
    using ::kernel::ps2mem::ps2ptr;
    // a1 is this same record's +0x80 (both call sites pass s8 = s7 + 0x80).
    ::manager::CharaControlInput* const stateRec = ps2ptr<::manager::CharaControlInput>(outState - 0x80u);
    uint64_t& ctrl = reinterpret_cast<uint64_t&>(ps2ptr<::manager::CharaControlInput>(work)->scriptCtrlStatus);
    if (!(speedThreshold < ccMove->motionSpeed))
        return 0;
    bool clear = false;
    if (selRow != 0) {
        uint32_t def = 0;
        {
            const uint32_t ref = selRow + 4u;  // 40152934
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                def = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (def == xi::rd32(xi::resolveImport("ScriptCtrlDef_SCRAccel")) ||
            def == xi::rd32(xi::resolveImport("ScriptCtrlDef_SCRHorseDash")) ||
            def == xi::rd32(xi::resolveImport("ScriptCtrlDef_SCRDash")) ||
            def == xi::rd32(xi::resolveImport("ScriptCtrlDef_SCRHorseShiftUp")) ||
            def == xi::rd32(xi::resolveImport("ScriptCtrlDef_SCRHorseSuperShiftUp"))) {
            clear = true;
        }
    }
    if (clear) {
        stateRec->stickY = 0.0f;
        stateRec->horseCallPressed = 0;
        stateRec->horseCallHeld = 0;
        stateRec->horseCallHeldTime = 0.0f;
        stateRec->horseCallReleased = 0;
        stateRec->horseCallReleasedHeldTime = 0.0f;
        uint64_t c = ctrl;
        c &= ~(uint64_t(1) << (xi::importedRecordField("ScriptCtrlDef_SCRHorseShiftUp",
                                                       offsetof(::gamecore::ScriptCtrlDef, statusBit)) &
                               63u));
        ctrl = c;
        c &= ~(uint64_t(1) << (xi::importedRecordField("ScriptCtrlDef_SCRHorseRepeateAccele",
                                                       offsetof(::gamecore::ScriptCtrlDef, statusBit)) &
                               63u));
        ctrl = c;
        c &= ~(uint64_t(1) << (xi::importedRecordField("ScriptCtrlDef_SCRHorseKicked",
                                                       offsetof(::gamecore::ScriptCtrlDef, statusBit)) &
                               63u));
        ctrl = c;
    }
    ctrl |= (uint64_t(1) << (xi::importedRecordField("ScriptCtrlDef_SCRSlowDown",
                                                     offsetof(::gamecore::ScriptCtrlDef, statusBit)) &
                             63u));
    return 1;
}

// Exact port of isPadNeutral (RETAIL GAMECORE 0x40159FE8), unnamed FUN_40159fe8
// Name invented: not in the binary
// UPGRADED: mods -- isPadNeutral is hookable
// 1 when none of the ten configured buttons (gcGlobalVar+0x314..0x338 hold their bit numbers) is
// held and both analog sticks shape to zero.
inline int32_t isPadNeutral() {
    AOM_MOD_HOOK(isPadNeutral);
    const ::kernel::IosPadData* const pad = &::manager::padManagerData()->state;
    const float kHalfRange = 127.5f;           // 0x42FF0000
    const float kDeadZoneSq = 0x1.47ae1p-3f;   // 0x3E23D708
    const float kInnerRatio = 0x1.999998p-2f;  // 0x3ECCCCCC
    // One stick: inside the dead zone it is 0; past the unit circle it is normalised; between, each
    // axis below 0.4 of its unit share is 0 and the rest is rescaled to reach the unit share.
    auto shape = [&](float& x, float& y) {
        const float m2 = x * x + y * y;
        if (m2 < kDeadZoneSq) {
            y = 0.0f;
            x = y;
            return;
        }
        const float mag = ::vu0::ps2_sqrt(m2);
        const float inv = ::vu0::ps2_div(1.0f, mag);
        const float uy = y * inv;
        const float ux = x * inv;
        if (1.0f < mag) {
            x = ux;
            y = uy;
            return;
        }
        const float ax = (ux < 0.0f) ? -ux : ux;
        const float ay = (uy < 0.0f) ? -uy : uy;
        const float iy = ay * kInnerRatio;
        const float ix = ax * kInnerRatio;
        float nx = 0.0f;
        if (!((x < 0.0f) ? (-x < ix) : (x < ix))) {
            const float scale = ::vu0::ps2_div(ax, ax - ix);
            nx = (x < 0.0f) ? -1.0f * ((-x - ix) * scale) : 1.0f * ((x - ix) * scale);
        }
        float ny = 0.0f;
        if (!((y < 0.0f) ? (-y < iy) : (y < iy))) {
            const float scale = ::vu0::ps2_div(ay, ay - iy);
            ny = (y < 0.0f) ? -1.0f * ((-y - iy) * scale) : 1.0f * ((y - iy) * scale);
        }
        x = nx;
        y = ny;
    };
    float lx = -(::vu0::ps2_div(static_cast<float>(static_cast<int32_t>(pad->leftStickX)), kHalfRange) - 1.0f);
    float ly = -(::vu0::ps2_div(static_cast<float>(static_cast<int32_t>(pad->leftStickY)), kHalfRange) - 1.0f);
    float rx = -(::vu0::ps2_div(static_cast<float>(static_cast<int32_t>(pad->rightStickX)), kHalfRange) - 1.0f);
    float ry = -(::vu0::ps2_div(static_cast<float>(static_cast<int32_t>(pad->rightStickY)), kHalfRange) - 1.0f);
    shape(lx, ly);
    shape(rx, ry);

    const uint32_t held = pad->pressed;
    for (uint32_t k = 0; k < 10; ++k) {
        const uint32_t bit = *::kernel::ps2mem::ps2ptr<uint32_t>(
            cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, playerControlButtonContext) +
            4u * k);  // gcGlobalVar
        if ((held & (1u << (bit & 31u))) != 0)
            return 0;
    }
    return (lx == 0.0f && ly == 0.0f && rx == 0.0f && ry == 0.0f) ? 1 : 0;
}

// Exact port of charaAIActionDecision (RETAIL GAMECORE 0x40156EA8), unnamed FUN_40156ea8
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40151058 -- steer smoothing, idle slow-down, path-line ground kinds, run-mode wall angle gate, heading keep
// UPGRADED: mods -- charaAIActionDecision is hookable
// `work` is the caller's stack copy of the class control block; its +0x80 is s8.
inline void charaAIActionDecision(int32_t obj, uint32_t work) {
    AOM_MOD_HOOK(charaAIActionDecision, obj, work);
    using namespace vu0;
    namespace xi = ::kernel::xff_import;
    using ::kernel::ps2mem::ps2ptr;
    constexpr uint32_t kGcGlobalVar = cell::gamecore::gcGlobalVar;  // gcGlobalVar (sect 5)
    constexpr uint32_t kIsysGroup = kGcGlobalVar + offsetof(::gamecore::GcGlobalVar, horseColiGroup);
    typedef int32_t (*RecFn)(void*, void*);

    // The 736-byte frame lives in the ps2mem arena: its addresses cross into callees as
    // 32-bit words (ClipEdgeLinkDBFinder a1, the collision records, the out-pointers).
    static thread_local std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x2E0, 0x40);
    const uint32_t sp = static_cast<uint32_t>(s_frame);
    std::memset(reinterpret_cast<void*>(s_frame), 0, 0x2E0);

    // R5900 c.eq.s: no NaN, so the 0xFFFFFFFF / 0x7FFFFFFF sentinels compare equal to themselves.
    auto eqS = [](float a, float b) {
        uint32_t ua, ub;
        std::memcpy(&ua, &a, 4);
        std::memcpy(&ub, &b, 4);
        return ua == ub || ((ua | ub) & 0x7FFFFFFFu) == 0;
    };
    auto resolveRef = [](uint32_t ref) -> uint32_t {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base == 0 || base == static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
            return 0;
        return ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    };
    auto imp = [](const char* name) { return xi::rd32(xi::resolveImport(name)); };
    auto bitOf = [](const char* name) {
        return uint64_t(1) << (xi::importedRecordField(name, offsetof(::gamecore::ScriptCtrlDef, statusBit)) & 63u);
    };

    const uint32_t s7 = work;
    const uint32_t outState = work + 0x80;
    const uint32_t objU = static_cast<uint32_t>(obj);
    const uint32_t ai = static_cast<uint32_t>(
        reinterpret_cast<std::uintptr_t>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(objU))));
    HorseWork* const horse = ps2ptr<HorseWork>(ai);
    ::manager::LayoutClass* const lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<uint8_t>(objU)))));  // sp+0x234
    const uint32_t cc = static_cast<uint32_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(ps2ptr<uint8_t>(objU))));  // sp+0x238
    ::manager::CharacterClass* const ccObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(cc);
    const uint32_t ccMove = cc + offsetof(::manager::CharacterClass, animationClass);  // sp+0x23C
    const HorseEditWorkInitData* const edit = ps2ptr<const HorseEditWorkInitData>(horse->editData.addr);
    const float frameTime = gcGlobal()->animeDelta;
    bool pendingSet = false;  // sp+0x240
    bool accelRepeating = false;
    ::manager::CharaControlInput* const ctrlRec = ps2ptr<::manager::CharaControlInput>(work);
    uint64_t& ctrl = reinterpret_cast<uint64_t&>(ctrlRec->scriptCtrlStatus);
    float& steer = ctrlRec->stickX;
    auto mode = [&]() { return ccObj->controlMode; };
    auto rider = [&]() { return static_cast<uint32_t>(ccObj->controlledTarget); };

    if (rider() != objU) {
        ctrl &= bitOf("ScriptCtrlDef_SCRPlayerBreakDown") | bitOf("ScriptCtrlDef_SCRPlayerLifeEmpty") |
                bitOf("ScriptCtrlDef_SCRPlayerWeaponChangeExec");
        const uint32_t list = xi::resolveImport("SH_HandleCutCtrlmodeListDEFAULT");
        const int32_t n = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(list)->count);
        uint32_t elem = ps2ptr<::kernel::SheetHeader>(list)->dataAdrs;
        ::manager::CharacterClass* const riderCls =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(
                reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(ps2ptr<uint8_t>(rider())))));
        if (n > 0) {
            const uint32_t riderMode = riderCls->controlMode;
            for (int32_t i = 0; i < n; ++i, elem += 4) {
                if (riderMode == resolveRef(elem)) {
                    steer = 0.0f;
                    break;
                }
            }
        }
    }
    float steerOut = steer;
    {
        ::manager::LayoutClass* posLc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(0));
        bool copyPos = true;
        if (objU == rider()) {
            horse->riderlessRunTime = 0;
            posLc = lc;
        } else {
            const uint32_t m = mode();
            if ((m == imp("ControlMode_HORSE_WALK") || m == imp("ControlMode_HORSE_RUN_N") ||
                 m == imp("ControlMode_HORSE_TURN_RUN_N") || m == imp("ControlMode_HORSE_RUN") ||
                 m == imp("ControlMode_HORSE_TURN_RUN")) &&
                ccObj->slideCornerHit != 0) {
                horse->riderlessRunTime = horse->riderlessRunTime + frameTime;
                copyPos = false;
            } else {
                horse->riderlessRunTime = 0;
                posLc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(
                    reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<uint8_t>(objU)))));
            }
        }
        if (copyPos)
            std::memcpy(horse->followPos, ps2ptr<uint8_t>(posLc->posPtr.addr), 16);
    }

    {
        const uint32_t v = horse->turnState;
        horse->turnState = 0;
        horse->prevTurnState = v;
        const uint32_t m = mode();
        if (m != imp("ControlMode_HORSE_TURN_WALK") && m != imp("ControlMode_HORSE_TURN")) {
            horse->prevTurnState = 0;
            horse->turnTime = 0;
        }
    }

    // 0x4022FAF8 (sect 8) holds 0xFFFFFFFF, the timers' "unset" word.
    const float kUnset = charaAITimerUnset();
    for (float* t = &horse->accelTimes[0]; t <= &horse->accelTimes[2]; ++t) {
        const float cur = *t;
        if (0.0f <= cur) {
            const float nv = cur + gcGlobal()->animeDelta;
            *t = nv;
            if (edit->acceleMeasureTime < nv)
                *t = kUnset;
        }
    }
    if (ctrlRec->horseCallPressed != 0) {
        horse->accelTimes[2] = horse->accelTimes[1];
        horse->accelTimes[1] = horse->accelTimes[0];
        horse->accelTimes[0] = 0;
    }
    {
        const float last = horse->accelTimes[2];
        if (!eqS(last, kUnset) && last <= edit->acceleMeasureTime) {
            horse->repeatAccelTime = edit->runMaxSpeedTime;
            ctrl |= bitOf("ScriptCtrlDef_SCRHorseRepeateAccele");
        }
    }
    {
        const float rep = horse->repeatAccelTime;
        if (0.0f < rep) {
            accelRepeating = true;
            horse->repeatAccelTime = rep - gcGlobal()->animeDelta;
        } else {
            horse->repeatAccelTime = 0.0f;
        }
    }

    if (objU == rider()) {
        horse->padNeutralTime = 0;
    } else if (isPadNeutral() == 0) {
        horse->padNeutralTime = 0;
    } else {
        const float idle = horse->padNeutralTime + gcGlobal()->animeDelta;
        horse->padNeutralTime = idle;
        if (edit->padNeutralSlowDownTime < idle && mode() != imp("ControlMode_HORSE_DEFAULT"))
            ctrl |= bitOf("ScriptCtrlDef_SCRSlowDown");
    }

    {
        const uint64_t pend = horse->forceScriptKey;
        if (pend != 0) {
            pendingSet = true;
            const uint64_t idleKeys =
                bitOf("ScriptCtrlDef_SCRHorseTired") | bitOf("ScriptCtrlDef_SCRHorseSightOnTurnLeft") |
                bitOf("ScriptCtrlDef_SCRHorseStand3") | bitOf("ScriptCtrlDef_SCRHorseStand5") |
                bitOf("ScriptCtrlDef_SCRHorseStand1") | bitOf("ScriptCtrlDef_SCRHorseStand2") |
                bitOf("ScriptCtrlDef_SCRHorseStand4") | bitOf("ScriptCtrlDef_SCRHorseSightOnTurnRight") |
                bitOf("ScriptCtrlDef_SCRHorseSightOnTurnNone") | bitOf("ScriptCtrlDef_SCRHorseKicked") |
                bitOf("ScriptCtrlDef_SCRHorseRepeateAccele");
            ctrl |= pend;
            horse->forceScriptKey = 0;
            if ((ctrl & ~idleKeys) == 0)
                pendingSet = false;
        }
    }

    if (objU != rider()) {
        const bool running = mode() == imp("ControlMode_HORSE_RUN") || mode() == imp("ControlMode_HORSE_TURN_RUN");
        if (running) {
            // Dead zone 0.3 on the steer and its last value, interpolated, then re-expanded; the
            // compares and the +/-0.3 steps are soft-float doubles (fptodp / dpcmp / dpsub / dpadd).
            const float kSpan = 0x1.6db6dap+0f;  // 0x3FB6DB6D, 1/0.7
            const float in = steer;
            if (static_cast<double>(std::fabs(in)) > 0.3) {
                float target = 0.0f;
                float prev = 0.0f;
                const double din = static_cast<double>(in);
                if (din > 0.3)
                    target = static_cast<float>(din - 0.3);
                else if (din < -0.3)
                    target = static_cast<float>(din - -0.3);
                const float last = horse->keptSteer;
                target = target * kSpan;
                const double dlast = static_cast<double>(last);
                if (dlast > 0.3)
                    prev = static_cast<float>(dlast - 0.3);
                else if (dlast < -0.3)
                    prev = static_cast<float>(dlast - -0.3);
                const float r = ::vu0::ps2_div(
                    ::getValueInterp(prev * kSpan, target, edit->steerInterpRate, gcGlobal()->animeDelta), kSpan);
                if (0.0f < r)
                    steerOut = static_cast<float>(static_cast<double>(r) + 0.3);
                else if (r < 0.0f)
                    steerOut = static_cast<float>(static_cast<double>(r) + -0.3);
                else
                    steerOut = r;
            } else {
                steerOut = ::getValueInterp(horse->keptSteer, 0.0f, edit->steerInterpRate, gcGlobal()->animeDelta);
            }
            const float lo = (steerOut <= -1.0f) ? -1.0f : steerOut;
            steerOut = (1.0f <= lo) ? 1.0f : lo;
        }
        if ((mode() == imp("ControlMode_HORSE_RUN") || mode() == imp("ControlMode_HORSE_TURN_RUN")) &&
            !accelRepeating) {
            const float speed = ccObj->motionMaximumSpeed * edit->runNrmSpeedRatio;
            const float slow = ccObj->animation.motionSpeed;
            if (speed < slow) {
                ctrl |= bitOf("ScriptCtrlDef_SCRSlowDown");
            } else if (ctrlRec->horseCallHeld != 0 && speed - 0.01f < slow) {
                ctrlRec->horseCallPressed = 0;
                ctrlRec->horseCallHeld = 0;
                ctrlRec->horseCallHeldTime = 0.0f;
                ctrlRec->horseCallReleased = 0;
                ctrlRec->horseCallReleasedHeldTime = 0.0f;
                ctrlRec->stickY = 0.0f;
            }
        }
    }

    // Publishes the steer kept for the next frame (0x40158E8C / 0x40158E90).
    auto keepSteer = [&](float v) { horse->keptSteer = v; };

    const uint32_t charaCls =
        static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(ps2ptr<uint8_t>(objU))));
    ::manager::CharacterClass* const charaClsObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(charaCls);
    const uint32_t tbl = charaClsObj->controlMode;
    if (tbl == 0) {
        keepSteer(steer);
        return;
    }
    uint32_t rowCount = 0;
    {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(tbl);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(tbl - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
            rowCount = ps2ptr<::kernel::SheetHeader>(base)->count;
    }
    const int32_t rows = static_cast<int32_t>(rowCount);
    uint32_t row = resolveRef(tbl);
    const uint64_t padMask = ctrl | static_cast<uint64_t>(ctrlRec->outsideScriptCtrlStatus);  // sp+0x248
    uint32_t sel = 0;                                                                         // sp+0x250
    if (rows > 0) {
        for (int32_t n = rows; n != 0; --n, row += 0x10) {
            const int32_t cd = CheckControlDef(obj, static_cast<int32_t>(charaCls), static_cast<int32_t>(s7),
                                               static_cast<int32_t>(row));
            if (::manager::checkScriptControlDef(padMask, static_cast<int32_t>(resolveRef(row + 4u)), cd) <= 0)
                continue;
            const uint32_t kind = resolveRef(row + 8u);
            if (kind == imp("MotOriKind_TURN") || kind == imp("MotOriKind_GLOBAL_XP") ||
                kind == imp("MotOriKind_GLOBAL_XM") || kind == imp("MotOriKind_GLOBAL_ZP") ||
                kind == imp("MotOriKind_GLOBAL_ZM") || kind == imp("MotOriKind_SLOPEHEAD_TURN") ||
                kind == imp("MotOriKind_WINDDIR") || kind == imp("MotOriKind_WINDINVDIR") ||
                kind == imp("MotOriKind_ADD_ROOTPOS_OFFSET") || kind == imp("MotOriKind_SLOPETAIL_TURN") ||
                kind == imp("MotOriKind_RADICON_TURN") || kind == imp("MotOriKind_RADICON_TURN_INVERSE") ||
                kind == imp("MotOriKind_MOTPLAYSPEEDUP") || kind == imp("MotOriKind_MOTPLAYSPEEDDOWN") ||
                kind == imp("MotOriKind_MOTPLAYSPEEDDOWN2") || kind == imp("MotOriKind_AIRRESIST_MOVE") ||
                kind == imp("MotOriKind_SLIP") || kind == imp("MotOriKind_NOCLIMBABLESLIP") ||
                kind == imp("MotOriKind_CTRLCHANGE") || kind == imp("MotOriKind_WALLAVOIDTURN") ||
                kind == imp("MotOriKind_WALLATTACKTURN"))
                continue;
            if (kind != imp("MotOriKind_CURRENTOBJECTSELECTOR"))
                sel = row;
        }
    }
    auto selDef = [&]() { return sel != 0 ? resolveRef(sel + 4u) : 0u; };

    const uint32_t shiftUp = imp("ScriptCtrlDef_SCRHorseShiftUp");
    if (mode() == imp("ControlMode_HORSE_WALK") || mode() == imp("ControlMode_HORSE_TURN_WALK")) {
        if (sel != 0 && selDef() == shiftUp)
            horse->walkShiftUp = 1;
        else if (horse->walkShiftUp != 0)
            ctrl |= bitOf("ScriptCtrlDef_SCRHorseShiftUp");
    } else {
        horse->walkShiftUp = 0;
    }
    if (mode() == imp("ControlMode_HORSE_RUN_N") || mode() == imp("ControlMode_HORSE_TURN_RUN_N")) {
        if (sel != 0 && selDef() == shiftUp)
            horse->runShiftUp = 1;
        else if (horse->runShiftUp != 0)
            ctrl |= bitOf("ScriptCtrlDef_SCRHorseShiftUp");
    } else {
        horse->runShiftUp = 0;
    }

    // The path line under a following horse stands in for the ground attribute: 1 grass-like
    // (0x08000000), 2 the 0x0C000000 kind.
    int32_t lineKind = 0;  // s1
    if (horse->advertisFlag != 0) {
        uint8_t* const pathWork = reinterpret_cast<uint8_t*>(&horse->scrDataCtrlWork10);
        ::gamecore::UserPathWork* const pathWorkObj = reinterpret_cast<::gamecore::UserPathWork*>(pathWork);
        ::gamecore::PassageWork* const pass = ::gamecore::getPassageWork(pathWork, 0);
        if (pass != nullptr) {
            const uint32_t line =
                static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(::gamecore::getLineDataByAreaIdx(
                    pathWorkObj, static_cast<uint32_t>(static_cast<int32_t>(pass->lineIdx)), pass->areaIdx)));
            if (line != 0) {
                const UserPathLineData* const lineObj = ps2ptr<const UserPathLineData>(line);
                const int16_t a = lineObj->eventLineIdA;
                const int16_t b = lineObj->eventLineIdB;
                if (a == 1 || b == 1)
                    lineKind = 1;
                else if (a == 2 || b == 2)
                    lineKind = 2;
            }
        }
    }

    if (static_cast<uint32_t>(lc->hasGeometryPointer) != 0) {
        void* const geo = reinterpret_cast<void*>(&lc->geometryPointer);
        auto ground = [&]() { return nico_GetGeometryPointerAttr(geo) & ::manager::kCollisionAttrActionMask; };
        if (ground() == ::manager::kCollisionActHorseSpeedLow || lineKind == 1) {
            const uint32_t m = mode();
            if (m != imp("ControlMode_HORSE_DEFAULT") && m != imp("ControlMode_HORSE_TURN")) {
                charaAIActionForceSlowDown(ccMove, outState, sel, s7, edit->lowMotionSpeed);
                ctrlRec->horseCallPressed = 0;
                horse->walkShiftUp = 0;
                ctrl &= ~bitOf("ScriptCtrlDef_SCRHorseShiftUp");
                ctrl &= ~bitOf("ScriptCtrlDef_SCRHorseKicked");
            }
            ctrl &= ~bitOf("ScriptCtrlDef_SCRHorseRepeateAccele");
            if (sel != 0 && selDef() == imp("ScriptCtrlDef_SCRHorseDash"))
                ctrl |= bitOf("ScriptCtrlDef_SCRHorseNeigh");
        } else if (ground() == ::manager::kCollisionActHorseSpeedMid || lineKind == 2) {
            const uint32_t m = mode();
            if (m != imp("ControlMode_HORSE_DEFAULT") && m != imp("ControlMode_HORSE_TURN")) {
                charaAIActionForceSlowDown(ccMove, outState, sel, s7, edit->midMotionSpeed);
                const uint32_t m2 = mode();
                if (m2 == imp("ControlMode_HORSE_RUN_N") || m2 == imp("ControlMode_HORSE_TURN_RUN_N") ||
                    m2 == imp("ControlMode_HORSE_RUN") || m2 == imp("ControlMode_HORSE_TURN_RUN")) {
                    ctrlRec->horseCallPressed = 0;
                    horse->runShiftUp = 0;
                    ctrl &= ~bitOf("ScriptCtrlDef_SCRHorseShiftUp");
                    ctrl &= ~bitOf("ScriptCtrlDef_SCRHorseKicked");
                    ctrl &= ~bitOf("ScriptCtrlDef_SCRHorseRepeateAccele");
                }
            }
        } else if (ground() == ::manager::kCollisionActHorseSpeedHigh) {
            const uint32_t m = mode();
            if (m != imp("ControlMode_HORSE_DEFAULT") && m != imp("ControlMode_HORSE_TURN"))
                charaAIActionForceSlowDown(ccMove, outState, sel, s7, edit->highMotionSpeed);
        }
        if ((ground() == ::manager::kCollisionActHorseSpeedLow || ground() == ::manager::kCollisionActHorseSpeedMid) &&
            sel != 0) {
            const uint32_t def = selDef();
            if (def == imp("ScriptCtrlDef_SCRDash"))
                ctrl &= ~(uint64_t(1) << (ps2ptr<ScriptCtrlDef>(def)->statusBit & 63u));
        }
    }
    if (pendingSet) {
        steer = steerOut;
        keepSteer(steerOut);
        horse->steerDecided = 0;
        return;
    }
    if (objU == rider() && horse->semiAutomaticCtrl == 0) {
        steer = steerOut;
        keepSteer(steerOut);
        horse->steerDecided = 0;
        return;
    }

    int32_t& hitIdx = *ps2ptr<int32_t>(sp + 0x254);
    int32_t& edgeIdx = *ps2ptr<int32_t>(sp + 0x258);
    int32_t& decided = *ps2ptr<int32_t>(sp + 0x25C);
    int32_t& runFlag = *ps2ptr<int32_t>(sp + 0x260);
    if (mode() == imp("ControlMode_HORSE_RUN") || mode() == imp("ControlMode_HORSE_TURN_RUN"))
        runFlag = 1;

    const uint32_t quat = sp + 0x160;
    const uint32_t fwd = sp + 0x140;
    ::manager::GetMotionNodeQuaternionPos(ps2ptr<float>(quat), ps2ptr<float>(fwd), ps2ptr<uint8_t>(objU),
                                          static_cast<int32_t>(static_cast<uint32_t>(ccObj->baseNode)), 1);
    {
        const vec4f q = load(ps2ptr<uint8_t>(quat));
        vec4f qq = vmul(q, q);  // vf5
        vec4f r = vmr32(q);
        const vec4f p7 = vmul(r, q);
        r = vmr32(r);
        const vec4f p8 = vmul(r, q);
        vec4f z = r;                         // vf6: every lane is rewritten below
        z.z = vsubbc_x(VF00, qq).z;          // vsubbc.z.x
        z.z = vsubbc_y(z, qq).z;             // vsubbc.z.y
        z.y = vaddbc_w(p7, p7).y;            // vaddbc.y.w
        z.x = vsubbc_y(p8, p8).x;            // vsubbc.x.y
        z.w = vsub(VF00, VF00).w;            // vsub.w
        qq = vmove_w(qq, vadd(VF00, VF00));  // vadd.w: 2
        z = vmulbc_xyz_w(z, qq);             // vmulbc.xyz.w
        z.z = vaddbc_w(z, VF00).z;           // vaddbc.z.w: + 1
        store(ps2ptr<uint8_t>(fwd), z);
    }
    if (ps2ptr<float>(fwd)[1] < 0.0f || ccObj->animation.curAnimation.addr == imp("PHMotionKind_HORSE_DASH_START")) {
        ps2ptr<float>(fwd)[1] = 0.0f;
        const vec4f vf5 = load(ps2ptr<uint8_t>(fwd));
        vec4f vf7 = vmul(vf5, vf5);
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7 = vmaddbc_z(acc, VF00, vf7);
        store(ps2ptr<uint8_t>(fwd), vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
    }

    const uint32_t lat = sp + 0x150;
    {
        const vec4f f = load(ps2ptr<uint8_t>(fwd));
        const vec4f y = load(::YUnitVector);
        vec4f c = vopmsub(vopmula(f, y), y, f);  // vopmula.xyz / vopmsub.xyz
        c.w = vsub(c, c).w;                      // vsub.w
        store(ps2ptr<uint8_t>(lat), c);
        {
            const vec4f vf5 = load(ps2ptr<uint8_t>(lat));
            vec4f vf7 = vmul(vf5, vf5);
            vec4f acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7 = vmaddbc_z(acc, VF00, vf7);
            store(ps2ptr<uint8_t>(lat), vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
        }
        store(ps2ptr<uint8_t>(lat), vmulbc_xyz_x(load(ps2ptr<uint8_t>(lat)), qmtc2(edit->rayWidth)));
        ps2ptr<float>(lat)[3] = 0.0f;
    }

    // Three probe rays: base (sp+0xE0/F0/100) -> end (sp+0x110/120/130), centre / +lat / -lat.
    const uint32_t base = sp + 0xE0;
    const uint32_t endp = sp + 0x110;
    std::memcpy(ps2ptr<uint8_t>(base), ps2ptr<uint8_t>(lc->posPtr.addr), 16);
    {
        const vec4f e = vmulbc_xyz_x(load(ps2ptr<uint8_t>(fwd)), qmtc2(edit->runStopColiParam[0]));
        store(ps2ptr<uint8_t>(endp), e);
        const vec4f p = load(ps2ptr<uint8_t>(lc->posPtr.addr));
        store(ps2ptr<uint8_t>(endp), vadd_xyz(load(ps2ptr<uint8_t>(endp)), p));
        ps2ptr<float>(endp)[3] = 1.0f;
    }
    std::memcpy(ps2ptr<uint8_t>(base + 0x20), ps2ptr<uint8_t>(base), 16);
    std::memcpy(ps2ptr<uint8_t>(base + 0x10), ps2ptr<uint8_t>(base), 16);
    std::memcpy(ps2ptr<uint8_t>(endp + 0x20), ps2ptr<uint8_t>(endp), 16);
    std::memcpy(ps2ptr<uint8_t>(endp + 0x10), ps2ptr<uint8_t>(endp), 16);
    {
        const vec4f l = load(ps2ptr<uint8_t>(lat));
        store(ps2ptr<uint8_t>(base + 0x10), vadd(load(ps2ptr<uint8_t>(base + 0x10)), l));
        store(ps2ptr<uint8_t>(endp + 0x10), vadd(load(ps2ptr<uint8_t>(endp + 0x10)), l));
        store(ps2ptr<uint8_t>(base + 0x20), vsub(load(ps2ptr<uint8_t>(base + 0x20)), l));
        store(ps2ptr<uint8_t>(endp + 0x20), vsub(load(ps2ptr<uint8_t>(endp + 0x20)), l));
    }

    const uint32_t mid = sp + 0x1F0;
    const float half = edit->runStopColiParam[0] * 0.5f;
    const float wid = edit->rayWidth;
    // mul.s, mul.s, add.s, COP1 sqrt.s, mul.s by 0x3F866666.
    const float reach = ::vu0::ps2_fmul(
        ::vu0::ps2_sqrt(::vu0::ps2_fadd(::vu0::ps2_fmul(wid, wid), ::vu0::ps2_fmul(half, half))), 0x1.0cccccp+0f);
    {
        const vec4f m = vmulbc_xyz_x(load(ps2ptr<uint8_t>(fwd)), qmtc2(half));
        store(ps2ptr<uint8_t>(mid), m);
        store(ps2ptr<uint8_t>(mid), vadd_xyz(load(ps2ptr<uint8_t>(mid)), load(ps2ptr<uint8_t>(base))));
    }

    // Collect the group's objects whose boundary holds the probe midpoint, up to 32.
    const uint32_t list = sp + 0x170;
    int32_t listN = 0;
    int32_t& overflow = *ps2ptr<int32_t>(sp + 0x264);
    int32_t last = 0;
    ps2ptr<float>(mid)[3] = 1.0f;
    int32_t it = ::kernel::isysGroupForFirst(static_cast<int32_t>(kIsysGroup));
    while (it != 0) {
        last = it;  // host isys returns the object where PS2 returns its node (`lw s1,0(s0)`)
        if (::manager::CheckCollisionInsideOfObjectBoundary(reach, ps2ptr<uint8_t>(static_cast<uint32_t>(last)),
                                                            ps2ptr<float>(mid)) != 0) {
            if (listN >= 32) {
                overflow = 1;
                break;
            }
            *ps2ptr<uint32_t>(list + 4 * listN) = static_cast<uint32_t>(last);
            ++listN;
        }
        it = ::kernel::isysGroupForNext(it);
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);

    // The record judges are local GAMECORE code words in the binary (0x4015A988 the probe rays,
    // 0x4015A900 the centre ray); the host passes their ported bodies.
    RecFn judgeProbe = [](void* rec, void*) -> int32_t {
        return isCollisionValidMovement(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(rec)));
    };
    RecFn judgeFront = [](void* rec, void*) -> int32_t {
        return isCollisionValidBasic(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(rec)));
    };
    // A steep surface the horse already runs along (|turn to it| < edit+0xC) is not a wall.
    const uint32_t planeQuat = sp + 0x200;
    auto alongWall = [&](uint32_t rec) {
        if ((::manager::GetGeometryPointerCharColAttr(ps2ptr<uint8_t>(rec)) & ::manager::kCollisionAttrActionMask) !=
            ::manager::kCollisionActHorseJump)
            return false;
        ::manager::GetGeometryPointerSurfaceYTopZMinusPlaneCoordQuaternion(ps2ptr<uint8_t>(planeQuat),
                                                                           ps2ptr<::manager::GeometryPointer>(rec));
        const float limit = edit->alongWallAngle;
        return std::fabs(::manager::GetTurnYAngleFromGlobalDir(ps2ptr<float>(planeQuat), ps2ptr<float>(fwd))) < limit;
    };

    const uint32_t hit = sp + 0x20;
    const int32_t nObj = overflow ? -1 : listN;
    for (int32_t i = 0; i < 3; ++i) {
        int64_t r = 0;
        if (nObj > 0) {
            r = ::manager::ClipCollisionDirectCallBackObjAry(
                reinterpret_cast<int32_t*>(ps2ptr<uint8_t>(hit)), ps2ptr<float>(base + 0x10 * i),
                ps2ptr<float>(endp + 0x10 * i), reinterpret_cast<int32_t*>(ps2ptr<uint8_t>(list)), nObj, nullptr,
                nullptr, nullptr, judgeProbe, nullptr);
        } else if (nObj < 0) {
            r = ::manager::ClipCollisionDirectCallBack(reinterpret_cast<int32_t*>(ps2ptr<uint8_t>(hit)),
                                                       ps2ptr<float>(base + 0x10 * i), ps2ptr<float>(endp + 0x10 * i),
                                                       static_cast<int32_t>(kIsysGroup), nullptr, nullptr, nullptr,
                                                       judgeProbe, nullptr);
        }
        if (runFlag != 0 && r != 0 && alongWall(hit))
            r = 0;
        if (r != 0) {
            hitIdx = i + 1;
            break;
        }
    }

    const uint32_t front = sp + 0x70;
    int64_t frontHit = ::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(ps2ptr<uint8_t>(front)), ps2ptr<float>(base), ps2ptr<float>(endp),
        static_cast<int32_t>(kIsysGroup), nullptr, nullptr, nullptr, judgeFront, nullptr);
    if (runFlag != 0 && frontHit != 0 && alongWall(front))
        frontHit = 0;

    const uint32_t edge = sp + 0xC0;
    ::manager::ReconstructCollisionEdgeLinkDBVWallFinder(
        static_cast<int32_t>(static_cast<uint32_t>(ccObj->collisionEdgeLinkDB)), &ccObj->collisionFinderCount);
    for (int32_t i = 0; i < 3; ++i) {
        if (::manager::ClipEdgeLinkDBFinder(
                ps2ptr<float>(edge), static_cast<int32_t>(base + 0x10 * i), ps2ptr<float>(endp + 0x10 * i),
                static_cast<int32_t>(static_cast<uint32_t>(ccObj->collisionEdgeLinkDB)), 3.0f)) {
            edgeIdx = i + 1;
            break;
        }
    }

    float* const outDist = ps2ptr<float>(sp + 0x220);
    float* const outAngle = ps2ptr<float>(sp + 0x224);
    float& wallDist = *ps2ptr<float>(sp + 0x228);
    float& wallAngle = *ps2ptr<float>(sp + 0x22C);
    auto clearRun = [&]() {
        ctrlRec->horseCallPressed = 0;
        ctrlRec->horseCallHeld = 0;
        ctrlRec->horseCallHeldTime = 0.0f;
        ctrlRec->horseCallReleased = 0;
        ctrlRec->horseCallReleasedHeldTime = 0.0f;
    };
    auto clearAccelKeys = [&]() {
        ctrlRec->stickY = 0.0f;
        ctrl &= ~bitOf("ScriptCtrlDef_SCRHorseShiftUp");
        ctrl &= ~bitOf("ScriptCtrlDef_SCRHorseRepeateAccele");
        ctrl &= ~bitOf("ScriptCtrlDef_SCRHorseKicked");
    };
    // The f12..f16 bands of checkDamageThresholdAngleWithRecheck: four words from edit+o, f16 at
    // edit+0x7C on a steep hit and edit+0x48 otherwise.
    auto recheck = [&](const float* band, int32_t steepHit) {
        const float forceStopLength = steepHit ? edit->cliffForceStopLength : edit->forceStopLength;
        return checkDamageThresholdAngleWithRecheck(
            obj, ps2ptr<uint8_t>(hit), ps2ptr<uint8_t>(edge), ps2ptr<uint8_t>(front), hitIdx, edgeIdx,
            static_cast<int32_t>(frontHit), ps2ptr<uint8_t>(outState), ps2ptr<uint8_t>(s7), outDist, outAngle, band[0],
            band[1], band[2], band[3], forceStopLength);
    };
    const float kRadToDeg = 0x1.ca5dcp+5f;  // 0x42652EE0

    if (hitIdx != 0 || edgeIdx != 0 || frontHit != 0) {
        bool steep = false;  // s1
        if (hitIdx != 0) {
            if ((nico_GetGeometryPointerAttr(ps2ptr<uint8_t>(hit)) & ::manager::kCollisionAttrEtcMask) ==
                    ::manager::kCollisionEtcHorseOnlyStop ||
                (nico_GetGeometryPointerAttr(ps2ptr<uint8_t>(hit)) & ::manager::kCollisionAttrEtcMask) ==
                    ::manager::kCollisionEtcHorseStopPasThrough)
                steep = true;
        }
        const uint32_t m = mode();
        if (m == imp("ControlMode_HORSE_DEFAULT") || m == imp("ControlMode_HORSE_TURN")) {
            const uint32_t d = selDef();
            if (sel != 0 && (d == imp("ScriptCtrlDef_SCRAccel") || d == imp("ScriptCtrlDef_SCRHorseShiftUp") ||
                             d == imp("ScriptCtrlDef_SCRHorseSuperShiftUp"))) {
                if (checkTargetAngleThreshold(obj, hit, edge, hitIdx, edgeIdx, outState, s7, sel, outDist, outAngle,
                                              edit->stopColiLength) != 0) {
                    clearRun();
                    decided = 1;
                    clearAccelKeys();
                } else if (*outDist < edit->cancelWalkLength &&
                           edit->cancelWalkDeg < std::fabs(*outAngle * kRadToDeg)) {
                    ctrl &= ~bitOf("ScriptCtrlDef_SCRHorseRepeateAccele");
                }
            }
        } else if (m == imp("ControlMode_HORSE_WALK") || m == imp("ControlMode_HORSE_TURN_WALK")) {
            decided = recheck(steep ? edit->cliffWalkStopColiParam : edit->walkStopColiParam, steep);
            const uint32_t d = selDef();
            if (sel != 0 && d != imp("ScriptCtrlDef_SCRHorseDash") && d != imp("ScriptCtrlDef_SCRDash") &&
                decided == 1 && *outDist < edit->cancelWalkLength &&
                edit->cancelWalkDeg < std::fabs(*outAngle * kRadToDeg)) {
                clearRun();
                clearAccelKeys();
            }
        } else if (m == imp("ControlMode_HORSE_RUN_N") || m == imp("ControlMode_HORSE_TURN_RUN_N")) {
            decided = recheck(steep ? edit->cliffRunNStopColiParam : edit->runNStopColiParam, steep);
        } else if (m == imp("ControlMode_HORSE_RUN") || m == imp("ControlMode_HORSE_TURN_RUN") ||
                   m == imp("ControlMode_HORSE_RUN_STOP") || m == imp("ControlMode_HORSE_RUN_STOP_TURN")) {
            if (ccObj->animation.curAnimation.addr == imp("PHMotionKind_HORSE_DASH_START")) {
                const float kPi = 0x1.921fb4p+1f;        // 0x40490FDA
                const float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35
                const float* plane = nullptr;
                const uint32_t point = sp + 0x210;
                if (edgeIdx != 0) {
                    std::memcpy(ps2ptr<uint8_t>(point), ps2ptr<::manager::CollisionEdgeHit>(edge)->point, 16);
                    plane = ps2ptr<::manager::CollisionEdgeHit>(edge)->plane;
                } else if (hitIdx != 0) {
                    std::memcpy(ps2ptr<uint8_t>(point), ps2ptr<::manager::CollisionPoint>(hit)->hitPoint, 16);
                    plane = ::manager::GetGeometryPointerSurfacePlane(ps2ptr<::manager::GeometryPointer>(hit));
                }
                if (plane != nullptr) {
                    const float slopeMin = ccObj->slopeLimitAngle * kRadToDeg;
                    if (slopeMin <= std::fabs(::manager::GetPlaneSlopeDegree(plane))) {
                        computeDistAndLocalAngle(obj, &wallDist, &wallAngle, ps2ptr<float>(point), plane);
                        if (wallDist < edit->dashTurnColiLength) {
                            const float arc = edit->dashTurnColiAngle * kDegToRad;
                            const float ang = wallAngle;
                            const float lo = arc + -kPi;
                            if ((ang <= lo || kPi - arc <= ang) && std::fabs(steer) <= edit->sidePlay) {
                                const char* key = (lo <= ang) ? "ScriptCtrlDef_SCRFastR" : "ScriptCtrlDef_SCRFastL";
                                decided = 1;
                                ctrl |= bitOf(key);
                            }
                        }
                    }
                }
            }
            if (decided == 0)
                decided = recheck(steep ? edit->cliffRunStopColiParam : edit->runStopColiParam, steep);
        }
    }

    if (decided == 0) {
        const float kNoHeading = charaAINoHeading();  // 0x7FFFFFFF
        float heading = horse->targetHeading;
        if (!eqS(heading, kNoHeading)) {
            if (edit->sidePlay <= std::fabs(steer) ||
                (ctrl & (bitOf("ScriptCtrlDef_SCRGoR") | bitOf("ScriptCtrlDef_SCRGoL"))) != 0) {
                horse->targetHeading = kNoHeading;
                heading = kNoHeading;
            }
            if (!eqS(heading, kNoHeading)) {
                const uint32_t face = sp + 0x210;
                {
                    const vec4f q = load(ccObj->rootQuaternion);
                    vec4f qq = vmul(q, q);
                    vec4f r = vmr32(q);
                    const vec4f p7 = vmul(r, q);
                    r = vmr32(r);
                    const vec4f p8 = vmul(r, q);
                    vec4f z = r;
                    z.z = vsubbc_x(VF00, qq).z;
                    z.z = vsubbc_y(z, qq).z;
                    z.y = vaddbc_w(p7, p7).y;
                    z.x = vsubbc_y(p8, p8).x;
                    z.w = vsub(VF00, VF00).w;
                    qq = vmove_w(qq, vadd(VF00, VF00));
                    z = vmulbc_xyz_w(z, qq);
                    z.z = vaddbc_w(z, VF00).z;
                    store(ps2ptr<uint8_t>(face), z);
                }
                ps2ptr<float>(face)[1] = 0.0f;
                {
                    const vec4f vf5 = load(ps2ptr<uint8_t>(face));
                    vec4f vf7 = vmul(vf5, vf5);
                    vec4f acc = vmulabc_x(VF00, vf7);
                    acc = vmaddabc_y(acc, VF00, vf7);
                    vf7 = vmaddbc_z(acc, VF00, vf7);
                    store(ps2ptr<uint8_t>(face), vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w))));
                }
                const float yaw = ::kernel::iosGetATan2fExact(ps2ptr<float>(face)[0], ps2ptr<float>(face)[2]);
                const float turn = adjustAnglePI(horse->targetHeading - yaw);
                if (calculateSteeringRotation(turn, objU, outState, s7) != 0) {
                    decided = 3;
                } else if (mode() == imp("ControlMode_HORSE_TURN_WALK")) {
                    decided = 3;
                    ctrl |= bitOf("ScriptCtrlDef_SCRGoF");
                }
            }
        }
    }

    if (decided != 0) {
        horse->steerDecided = 1;
        keepSteer(steer);
        return;
    }
    // A decision of the last frame is kept while its steer stays outside the 0.3 dead zone and
    // inside the steer limit.
    if (horse->steerDecided != 0) {
        if (static_cast<double>(std::fabs(horse->keptSteer)) < 0.3 || edit->sidePlay < std::fabs(steer)) {
            horse->steerDecided = 0;
        } else {
            keepSteer(steer);
            return;
        }
    }
    steer = steerOut;
    keepSteer(steerOut);
}

}  // namespace gamecore
