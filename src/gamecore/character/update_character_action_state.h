#pragma once

#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../../kernel/math/ios_math.h"            // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../../kernel/isys/xff_import_backend.h"  // importedRecordField
#include <cstring>
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/ai_util/animal_work_struct.h"
#include "../script/scr_mode_status_struct.h"

inline void updateSmallAnimalTurnState(std::uintptr_t gexAddr);  // 0x401AEDB8
inline void dashTowardHeading(std::uintptr_t gexAddr);           // 0x401AF770
inline void chooseTurnAnimation(std::uintptr_t gexAddr);         // 0x4019DE58
inline void refreshTurnState(std::uintptr_t gex);                // 0x4019E0A8
inline void computeQuatDirectionAndDispatch(std::uintptr_t gexWork, std::uintptr_t dirAddr, int32_t turnMode,
                                            float turnSpeed);  // 0x4019D900, global scope
namespace manager {
uint8_t* GetCollisionDBPlane(uint8_t* collResult);
}
namespace gamecore {
inline bool SCRSetRootScaleRatio(void* obj, float scale);                        // script/scr_set.h
inline void SCRSetCharaMotionPlaySpeedRatioDirect(void* obj, float speedRatio);  // script/scr_set.h
}

// Exact port of updateCharacterActionState (RETAIL GAMECORE 0x401AFDE0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019E4F8 -- 30 states and 17 script statuses (Shock, TailDamage,
// UPGRADED: mods -- updateCharacterActionState is hookable
// TailFallDamage), the action written before each turn dispatch, +0x204 cleared, the motion speed ratio; cells +0x10
inline void updateCharacterActionState(void* gexWork) {
    AOM_MOD_HOOK(updateCharacterActionState, gexWork);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    const std::uintptr_t s1 = reinterpret_cast<std::uintptr_t>(gexWork);
    ::gamecore::GexWork* const s1Obj = reinterpret_cast<::gamecore::GexWork*>(s1);
    auto layoutOf = [](std::int32_t obj) {
        return reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    };
    auto modeIs = [](std::int32_t mode, const char* name) {
        return mode == static_cast<std::int32_t>(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(name)));
    };
    // y of the ground plane under the layout, (0,1,0,0) when it stands on nothing
    auto groundY = [](uint8_t* layout) {
        alignas(16) float plane[4];
        std::memset(plane, 0, 16);
        plane[1] = 1.0f;
        if (reinterpret_cast<::manager::LayoutClass*>(layout)->hasGeometryPointer != 0)
            std::memcpy(plane, ::manager::GetCollisionDBPlane(layout + 0xC0), 16);
        return plane[1];
    };
    const float kSteep = detail_vu0::bitsToFloat(0x3F3504F1u);

    const int32_t selfThread = ::kernel::isysGetThisSubThread();
    const int32_t state = s1Obj->state;

    switch (static_cast<uint32_t>(state - 1)) {  // table 0x40232640
    case ::gamecore::kGexStateIdle - 1: {        // 0x401AFE58
        ::kernel::isysGetThisSubThread();
        const float r = ::kernel::iosGetRandom();
        const float prevPlayerDist = s1Obj->prevPlayerDist;
        const bool lateral = (2.0f <= prevPlayerDist && s1Obj->playerAIParam.dist < 2.0f) ||
                             (3.0f <= prevPlayerDist && s1Obj->playerAIParam.dist < 3.0f);
        if (lateral) {
            s1Obj->motion =
                (0.0f <= s1Obj->playerAIParam.dirDot) ? ::gamecore::kGexMotionBack : ::gamecore::kGexMotionGoF;
            s1Obj->turn = ::gamecore::kGexTurnNone;
        } else {
            int32_t action, turn;
            if (r < detail_vu0::bitsToFloat(0x3B03126Eu)) {
                action = ::gamecore::kGexMotionStopL;
                turn = ::gamecore::kGexTurnL;
            } else if (r < detail_vu0::bitsToFloat(0x3B83126Eu)) {
                action = ::gamecore::kGexMotionStopR;
                turn = ::gamecore::kGexTurnR;
            } else {
                action = (r < detail_vu0::bitsToFloat(0x3BC49BA5u)) ? ::gamecore::kGexMotionBack
                                                                    : ::gamecore::kGexMotionStop;
                turn = ::gamecore::kGexTurnNone;
            }
            s1Obj->motion = action;
            s1Obj->turn = turn;
        }
        reinterpret_cast<std::int32_t&>(s1Obj->turnInput) = 0;
        break;
    }
    case ::gamecore::kGexStateTurn - 1:  // 0x401AFE48
        chooseTurnAnimation(s1);
        break;
    case ::gamecore::kGexStateDash - 1:  // 0x401AFE38
        updateSmallAnimalTurnState(s1);
        break;
    case ::gamecore::kGexStatePlayerOn - 1: {  // 0x401B0268
        const int32_t self = ::kernel::isysGetThisSubThread();
        ::manager::LayoutClass* const layout = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
            reinterpret_cast<std::uintptr_t>(layoutOf(s1Obj->playerObj)));
        if (::manager::GetGeometryPointerObject(&layout->geometryPointer) == self)
            reinterpret_cast<std::int32_t&>(s1Obj->stateTime) = 0;
        reinterpret_cast<std::int32_t&>(s1Obj->turnInput) = 0;
        break;
    }
    case ::gamecore::kGexStateJump - 1:  // 0x401B0298
        s1Obj->motion = ::gamecore::kGexMotionJump;
        break;
    case ::gamecore::kGexStateReturn - 1: {  // 0x401AFF50
        if (s1Obj->prevState != state) {
            const vec4f p = vmul(load(s1Obj->aiParamB0.dir), load(s1Obj->forwardAxis));
            const float dot =
                detail_vu0::vuMadd(detail_vu0::vuMadd(detail_vu0::vuAdd(0.0f, p.x), 1.0f, p.y), 1.0f, p.z);
            if (0.0f <= dot) {
                s1Obj->turn = ::gamecore::kGexTurnForward;
                s1Obj->motion = ::gamecore::kGexMotionGoF;
            } else {
                s1Obj->turn = ::gamecore::kGexTurnBack;
                s1Obj->motion = ::gamecore::kGexMotionBack;
            }
        }
        reinterpret_cast<std::int32_t&>(s1Obj->turnInput) = 0;
        break;
    }
    case ::gamecore::kGexStateReturnTurn - 1: {  // 0x401AFFA8
        ::kernel::isysGetThisSubThread();
        alignas(16) float out[4];
        {
            vec4f r0, r1, r2;
            quat_matrix_rows(load(s1Obj->invQuat), r0, r1, r2);
            store(out, mat4_mul_vec4(r0, r1, r2, VF00, load(s1Obj->aiParamB0.dir)));
        }
        if (0.0f <= out[0]) {
            s1Obj->turn = ::gamecore::kGexTurnL;
            s1Obj->motion = ::gamecore::kGexMotionStopL;
        } else {
            s1Obj->turn = ::gamecore::kGexTurnR;
            s1Obj->motion = ::gamecore::kGexMotionStopR;
        }
        reinterpret_cast<std::int32_t&>(s1Obj->turnInput) = 0;
        break;
    }
    case ::gamecore::kGexStateFlee - 1:  // 0x401B0068
        dashTowardHeading(s1);
        break;
    case ::gamecore::kGexStateOnSurface - 1: {  // 0x401B00F0
        ::manager::LayoutClass* const layout =
            reinterpret_cast<::manager::LayoutClass*>(layoutOf(::kernel::isysGetThisSubThread()));
        alignas(16) float delta[4];  // sp+16
        store(delta, vmove_xyz(load(s1Obj->lastClearPos),
                               vsub(load(s1Obj->lastClearPos), load(ps2ptr<void>(layout->posPtr.addr)))));
        alignas(16) float conj[4];  // sp+48
        {
            const vec4f q = load(ps2ptr<void>(layout->quatPtr.addr));
            vec4f m1 = {0.0f, 0.0f, 0.0f, 0.0f};
            m1.x = VF00.x - VF00.w;
            store(conj, vmulbc_xyz_x(q, m1));
        }
        alignas(16) float local[4];  // sp+32
        {
            vec4f r0, r1, r2;
            quat_matrix_rows(load(conj), r0, r1, r2);
            store(local, mat4_mul_vec4(r0, r1, r2, VF00, load(delta)));
        }
        s1Obj->motion = ::gamecore::kGexMotionGoF;
        local[1] = 0.0f;
        float f12 = 0.0f;
        if (::gamecore::AI_CheckNormZero(local) != 0) {
            const vec4f v = load(local);
            store(local, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
            f12 = (local[2] < detail_vu0::bitsToFloat(0xBF666666u)) ? 0.0f : 1.0f;
        }
        ::computeQuatDirectionAndDispatch(s1, reinterpret_cast<std::uintptr_t>(delta), 12, f12);
        break;
    }
    case ::gamecore::kGexStateOutOfBounds - 1:
    case ::gamecore::kGexStateOnAttrGround - 1:  // 0x401B0230
        refreshTurnState(s1);
        break;
    case ::gamecore::kGexStateWanderOut - 1: {  // 0x401B0078
        s1Obj->motion = ::gamecore::kGexMotionGoF;
        alignas(16) float dir[4];
        std::memcpy(dir, s1Obj->aiParamB0.quat, 16);
        dir[1] = 0.0f;
        float f12 = 0.0f;
        if (::gamecore::AI_CheckNormZero(dir) != 0) {
            const vec4f v = load(dir);
            store(dir, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
            f12 = ps2_fmul(ps2_fadd(dir[2], 1.0f), 0.5f);
        }
        ::computeQuatDirectionAndDispatch(s1, reinterpret_cast<std::uintptr_t>(&s1Obj->aiParamB0.dir[0]), 12, f12);
        break;
    }
    case ::gamecore::kGexStateBackAway - 1:  // 0x401B0240
        reinterpret_cast<std::int32_t&>(s1Obj->turnInput) = 0;
        s1Obj->motion = ::gamecore::kGexMotionBack;
        break;
    case ::gamecore::kGexStateBackStop - 1:  // 0x401B0250
        s1Obj->motion =
            (s1Obj->turn != ::gamecore::kGexTurnL) ? ::gamecore::kGexMotionStopR : ::gamecore::kGexMotionStopL;
        break;
    case ::gamecore::kGexStateTailShot - 1: {  // 0x401B02A0
        ::manager::CharacterClass* const cc =
            ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
        const int32_t mode = static_cast<const int32_t>(cc->controlMode);
        if (modeIs(mode, "ControlMode_GEX_RE_FALL") || modeIs(mode, "ControlMode_GEX_RE_FALL_DEATH") ||
            modeIs(mode, "ControlMode_GEX_RE_CUT_TAIL") || modeIs(mode, "ControlMode_GEX_RE_FALL_CUT_TAIL"))
            s1Obj->motion = ::gamecore::kGexMotionTailDamage;
        reinterpret_cast<std::int32_t&>(s1Obj->turnInput) = 0;
        s1Obj->gexCommon.tailShot = 0;
        break;
    }
    case ::gamecore::kGexStateTailShotSlope - 1: {  // 0x401B0300
        s1Obj->motion = (groundY(layoutOf(::kernel::isysGetThisSubThread())) <= kSteep)
                            ? ::gamecore::kGexMotionReFall
                            : ::gamecore::kGexMotionTailFallDamage;
        reinterpret_cast<std::int32_t&>(s1Obj->turnInput) = 0;
        s1Obj->gexCommon.tailShot = 0;
        break;
    }
    case ::gamecore::kGexStateStartled - 1:  // 0x401B0388
        s1Obj->motion = (groundY(layoutOf(::kernel::isysGetThisSubThread())) <= kSteep) ? ::gamecore::kGexMotionReFall
                                                                                        : ::gamecore::kGexMotionDash;
        reinterpret_cast<std::int32_t&>(s1Obj->turnInput) = 0;
        break;
    case ::gamecore::kGexStateShot - 1:  // 0x401B005C
        reinterpret_cast<std::int32_t&>(s1Obj->turnInput) = 0;
        break;
    case ::gamecore::kGexStateDeath - 1: {  // 0x401B0408
        const int32_t self = ::kernel::isysGetThisSubThread();
        ::manager::CharacterClass* const cc =
            ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(self)));
        const int32_t mode = static_cast<const int32_t>(cc->controlMode);
        uint8_t* const ownLayout = layoutOf(self);
        if (groundY(layoutOf(::kernel::isysGetThisSubThread())) <= kSteep ||
            (reinterpret_cast<::manager::LayoutClass*>(ownLayout)->hasGeometryPointer == 0 &&
             modeIs(mode, "ControlMode_GEX_RE_FALL")))
            s1Obj->motion = ::gamecore::kGexMotionDeathFall;
        reinterpret_cast<std::int32_t&>(s1Obj->turnInput) = 0;
        break;
    }
    case ::gamecore::kGexStateSink - 1: {  // 0x401B04C8
        const int32_t self = ::kernel::isysGetThisSubThread();
        if (3.0f < s1Obj->stateTime) {
            ::manager::LayoutClass* const layout = reinterpret_cast<::manager::LayoutClass*>(layoutOf(self));
            const float step = ps2_fmul(gcGlobal()->animeDelta,
                                        detail_vu0::bitsToFloat(0xBDCCCCCCu));  // gcGlobalVar+0x190
            float* const y = &layout->posPtr.get()[1];
            *y = ps2_fadd(*y, step);
        }
        s1Obj->motion = 39;
        break;
    }
    default:  // 3, 5-9, 12, 13, 27, 30 and out of range
        break;
    }

    ::gamecore::SCRSetRootScaleRatio(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfThread)),
                                     s1Obj->rootScaleRatio);
    ::gamecore::SCRSetCharaMotionPlaySpeedRatioDirect(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfThread)), s1Obj->motionSpeedRatio);
    const char* def = nullptr;
    switch (static_cast<uint32_t>(s1Obj->motion - 39)) {  // table 0x402326C0
    case ::gamecore::kGexMotionDash - 39:
        def = "ScriptCtrlDef_SCRDash";
        break;
    case ::gamecore::kGexMotionGoF - 39:
        def = "ScriptCtrlDef_SCRGoF";
        break;
    case ::gamecore::kGexMotionBack - 39:
        def = "ScriptCtrlDef_SCRBack";
        break;
    case ::gamecore::kGexMotionStop - 39:
        def = "ScriptCtrlDef_SCRStop";
        break;
    case ::gamecore::kGexMotionStopL - 39:
        def = "ScriptCtrlDef_SCRStopL";
        break;
    case ::gamecore::kGexMotionStopR - 39:
        def = "ScriptCtrlDef_SCRStopR";
        break;
    case ::gamecore::kGexMotionReFall - 39:
        def = "ScriptCtrlDef_SCRReFall";
        break;
    case ::gamecore::kGexMotionAccel - 39:
        def = "ScriptCtrlDef_SCRAccel";
        break;
    case ::gamecore::kGexMotionDeath - 39:
        def = "ScriptCtrlDef_SCRDeath";
        break;
    case ::gamecore::kGexMotionDeathFall - 39:
        def = "ScriptCtrlDef_SCRDeathFall";
        break;
    case ::gamecore::kGexMotionJump - 39:
        def = "ScriptCtrlDef_SCRJump";
        break;
    case ::gamecore::kGexMotionShock - 39:
        def = "ScriptCtrlDef_SCRShock";
        break;
    case ::gamecore::kGexMotionTailDamage - 39:
        def = "ScriptCtrlDef_SCRTailDamage";
        break;
    case ::gamecore::kGexMotionTailFallDamage - 39:
        def = "ScriptCtrlDef_SCRTailFallDamage";
        break;
    default:  // 39, 46, 47 and out of range
        return;
    }
    ::manager::CharaCtrlSetScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfThread)),
        ::kernel::xff_import::importedRecordField(def, offsetof(::gamecore::ScriptCtrlDef, statusBit)));
}
