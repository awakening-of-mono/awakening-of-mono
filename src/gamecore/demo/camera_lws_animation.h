#ifndef AOM_CAMERA_LWS_ANIMATION_RE_H
#define AOM_CAMERA_LWS_ANIMATION_RE_H

#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cmath>                                              // std::sqrt/atan2/sin/cos/isfinite (up-roll)
#include "../../kernel/math/vu0_intrinsics.h"                 // vu0::vec4f + per-op VU0 intrinsics (P3 pose sampler)
#include "../../kernel/memory/ps2_memory.h"                   // kernel::ps2mem::isMapped (P3 self-test residency guard)
#include "../../debug/debug_hooks_backend.h"                  // gamecore::cutsceneDirector() — future-path sample sink
#include "../../kernel/math/ios_math_constants.h"             // ::ZeroPoint / ::YUnitVector / ::ZUnitVector
#include "../player/camera_space_axis.h"                      // ::gamecore::CAM_get_camera_space_axisXY
#include "../../manager/camera/is_camera_obj_value_active.h"  // ::manager::isCameraObjValueActive
#include "../../manager/character/character_class_struct.h"
#include "../../manager/camera/camera_lws_slot_struct.h"
#include "../../manager/camera/s_camera_lws_animation_param_struct.h"
#include "../camera/lws_anime_mode_base_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/motion/motion_kind_struct.h"
// (faithful 0x401C1CB0 — the mode-8 commit camera-up)

// camera/debug_camera.h, included after this file.
namespace gamecore {
inline int CAM_get_new_look_at_posi_from_camera_posi_and_rotXY(float* outPos, float rotX, float rotY, float distance,
                                                               int flag, const float* copySrc, const float* inPos,
                                                               const float* directionVec);
}

namespace manager {
struct AnimObjResource;

extern "C" void aomcc_lws_execFinishCallback(uint32_t ps2CodeWord, int32_t obj);  // link_bridges.h

inline void fsEffectSetParamSheetSeg(uint32_t packedRefPtr);
void* get_camera_lws_animation_by_type(int32_t type);      // 0x402DB550
int32_t initAnimationObjResource(const uint32_t* handle);  // 0x4027E358
inline void InitAnimationClassWithFrame(int unused, int frame, int* animClass, intptr_t motionRes);

// Exact port of camera_lws_animation_slot_frame_rate (RETAIL MANAGER 0x402E9478), unnamed FUN_402db240.
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DB240 -- the record's frame rate is at +0x0C (preview +0x10)
// UPGRADED: mods -- camera_lws_animation_slot_frame_rate is hookable
inline float camera_lws_animation_slot_frame_rate(const ::manager::SCameraLwsAnimationParam* rec, int32_t managerParamA,
                                                  int32_t managerParamB) {
    AOM_MOD_HOOK(camera_lws_animation_slot_frame_rate, rec, managerParamA, managerParamB);
    const int32_t mode = rec->frameRate;
    float frameRateOut = static_cast<float>(mode);
    int32_t charObj = 0;
    if (frameRateOut <= 0.0f) {
        frameRateOut = 30.0f;
        if (mode == -1)
            charObj = managerParamA;
        else if (mode == -2)
            charObj = managerParamB;
        else
            charObj = 0;
    }
    if (charObj != 0) {
        ::manager::CharacterClass* const cc = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj))))));
        // GetCharacterClassCurAnimationFrameRate: int rate-word = *(*(cc+0x1c0)+0x5c) if *(cc+0x1c0)!=0 else 0
        int32_t rateWord = 0;
        const int32_t animPtr = static_cast<int32_t>(cc->animation.curAnimation.addr);
        if (animPtr != 0)
            rateWord = ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(animPtr))->frameRate;
        ::manager::CharacterClass* const cc2 = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj))))));  // re-fetched (matches disasm)
        frameRateOut = static_cast<float>(rateWord) * cc2->motionPlaySpeedRatio;
    }
    return frameRateOut;
}

inline void fsEffectSetParam(int32_t newParam);  // effects/fs_effect_manager.h

// Exact port of camera_lws_animation_kick_effect (RETAIL MANAGER 0x402E9520), retail-only
// Name invented: not in the binary
// UPGRADED: mods -- camera_lws_animation_kick_effect is hookable
inline void camera_lws_animation_kick_effect(::manager::CameraLwsSlot* slot,
                                             const ::manager::SCameraLwsAnimationParam* boot, int32_t managerParamA) {
    AOM_MOD_HOOK(camera_lws_animation_kick_effect, slot, boot, managerParamA);
    using ::kernel::ps2mem::ps2ptr;
    extern int32_t DldSysUndefSymbol;
    const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&boot->effectRef));
    const uint32_t packed = boot->effectRef;
    const uint32_t back = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t container = (back == 0) ? 0u : *ps2ptr<uint32_t>(ref - back);
    int32_t effect = 0;
    if (container != 0 && container != static_cast<uint32_t>(DldSysUndefSymbol)) {
        const ::kernel::SheetHeader* const sheet = ps2ptr<::kernel::SheetHeader>(container);
        const uint32_t stride = sheet->type->recordSize;
        effect = static_cast<int32_t>(
            sheet->dataAdrs +
            ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride);
    }
    if (effect == 0)
        return;
    if (slot->effectTriggered == 0) {
        const float radius = boot->effectRadius;
        if (radius < 0.0f) {
            slot->effectTriggered = 1;
        } else if (managerParamA != 0) {
            const float r2 = radius * radius;
            ::manager::LayoutClass* const lc =
                ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(managerParamA)));
            const ::vu0::vec4f d = ::vu0::vsub(::vu0::load(slot->pos), ::vu0::load(ps2ptr<uint8_t>(lc->posPtr.addr)));
            // 0x402E95EC/F0 vaddbc.x.y, vaddbc.x.z fold the squared length into lane x.
            if ((d.x * d.x + d.y * d.y) + d.z * d.z <= r2)
                slot->effectTriggered = 1;
        }
    }
    if (slot->effectTriggered == 1)
        fsEffectSetParam(effect);
}

// Exact port of camera_lws_animation_update_slot (RETAIL MANAGER 0x402E7E90), unnamed FUN_402d9de0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D9DE0 -- play mode is bits 0..2 of +0x10, the effect moves to 0x402E9520
// UPGRADED: mods -- camera_lws_animation_update_slot is hookable
inline void camera_lws_animation_update_slot(float timeDelta, ::manager::CameraLwsSlot* slot, int32_t managerParamA,
                                             int32_t managerParamB) {
    AOM_MOD_HOOK(camera_lws_animation_update_slot, timeDelta, slot, managerParamA, managerParamB);
    const int32_t boot = slot->paramID;
    if (boot == 0) {
        return;
    }
    const ::manager::SCameraLwsAnimationParam* const rec =
        ::kernel::ps2mem::ps2ptr<::manager::SCameraLwsAnimationParam>(static_cast<uint32_t>(boot));
    int32_t* animClass = reinterpret_cast<int32_t*>(&slot->animationClass);
    const auto playMode = [rec]() { return rec->flags & 7u; };

    const float fps = camera_lws_animation_slot_frame_rate(rec, managerParamA, managerParamB);
    UpdateAnimationClassPastSimpleInfo(animClass);

    if (slot->animationEnded == 0) {
        uint8_t* resPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(slot->motionData));
        if (GetAnimationClassCurrentInfoDirectResource(reinterpret_cast<::manager::AnimationClass*>(animClass),
                                                       reinterpret_cast<::manager::AnimObjResource*>(resPtr), fps,
                                                       timeDelta) != 0) {
            slot->animationEnded = 1;
            if (playMode() == 2)
                SetAnimationClassLastInfoDirectResource(
                    reinterpret_cast<uint32_t*>(animClass),
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(slot->motionData)));
        }
    } else if (playMode() != 2) {
        GetAnimationClassCurrentInfoDirectResource(reinterpret_cast<::manager::AnimationClass*>(animClass),
                                                   reinterpret_cast<::manager::AnimObjResource*>(
                                                       static_cast<uintptr_t>(static_cast<uint32_t>(slot->motionData))),
                                                   fps, timeDelta);
    }

    if (slot->geometryPointerReference != 0) {
        GetGeometryPointerPosition(&slot->pos[0], &slot->geometryPointer);
    }
    camera_lws_animation_kick_effect(slot, rec, managerParamA);

    if (playMode() == 0 && slot->animationEnded == 1) {
        if (slot->callback != 0 && slot->finishCallback != 0) {
            aomcc_lws_execFinishCallback(static_cast<uint32_t>(slot->finishCallback),
                                         static_cast<int32_t>(slot->finishCallbackArg));
        }
        slot->paramID = 0;
        InitAnimationClass(animClass, static_cast<int32_t>(0));
        slot->motionData = 0;
        slot->geometryPointerReference = 0;
        ::manager::CopyGeometryPointer(&slot->geometryPointer,
                                       ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                           cell::manager::InitialGeometryPointer));  // InitialGeometryPointer
        slot->effectTriggered = 0;
        std::memcpy(slot->pos, static_cast<const void*>(::ZeroPoint), 16);
        slot->callback = 0;
        slot->finishCallback = 0;
        slot->finishCallbackArg = 0;
        slot->bootObj = 0;
        slot->animationEnded = 0;
    }
}

// Exact port of boot_camera_lws_animation (RETAIL MANAGER 0x402E8760)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DA680 -- type is bits 3..5 of +0x10, handle at +0x4, f12 start frame
// UPGRADED: mods -- boot_camera_lws_animation is hookable
inline int32_t boot_camera_lws_animation(float startFrame, int32_t resObj, int32_t geoSrc, int32_t cbPC, int32_t cbArg,
                                         int32_t cbX) {
    AOM_MOD_HOOK(boot_camera_lws_animation, startFrame, resObj, geoSrc, cbPC, cbArg, cbX);
    if (resObj == 0) {
        return -1;
    }
    const ::manager::SCameraLwsAnimationParam* const rec =
        ::kernel::ps2mem::ps2ptr<::manager::SCameraLwsAnimationParam>(static_cast<uint32_t>(resObj));
    const auto camType = [rec]() { return (rec->flags >> 3) & 7u; };
    const bool mainType = (camType() == 0);

    if (mainType && get_camera_lws_animation_by_type(0) != nullptr)
        return -1;
    if (camType() == 2 && get_camera_lws_animation_by_type(2) != nullptr)
        return -1;
    if (camType() == 3 && get_camera_lws_animation_by_type(3) != nullptr)
        return -1;

    int32_t slotIdx = 0;
    ::manager::CameraLwsSlot* slot = ::cameraLwsSlots();
    do {
        if (slot->paramID == 0) {
            if (mainType) {
                mainTypeCameraLwsAnimationUpdateFlag() = 1;
            }
            const int32_t res = initAnimationObjResource(&rec->animResource);
            if (res != 0) {
                int32_t frameBits;
                std::memcpy(&frameBits, &startFrame, sizeof(frameBits));
                InitAnimationClassWithFrame(0, frameBits, reinterpret_cast<int*>(&slot->animationClass), 0);
                slot->paramID = resObj;
                slot->motionData = *::kernel::ps2mem::ps2ptr<int32_t>((static_cast<uint32_t>(res) + 0x20));
                ::manager::CopyGeometryPointer(
                    &slot->geometryPointer,
                    ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoSrc)));
                slot->geometryPointerReference = 1;
                GetGeometryPointerPosition(slot->pos, &slot->geometryPointer);
                slot->callback = 1;
                slot->finishCallback = cbPC;
                slot->finishCallbackArg = cbArg;
                slot->bootObj = cbX;
                slot->effectTriggered = 0;
                slot->animationEnded = 0;
            }
            if (AOM_DBG_ON(Headless)) {
                std::fprintf(stderr,
                             "[lws-boot] boot_camera_lws_animation: slot[%d]@0x%08x %s "
                             "resObj=0x%08x mode=%d res(initAnimRes)=0x%08x geoSrc=0x%08x cb=0x%08x\n",
                             slotIdx, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(slot)),
                             (res != 0) ? "POPULATED" : "left-empty(res==0)", static_cast<uint32_t>(resObj),
                             static_cast<int32_t>(camType()), static_cast<uint32_t>(res), static_cast<uint32_t>(geoSrc),
                             static_cast<uint32_t>(cbPC));
            }
            if (res != 0)
                ::aom::dbg::lwsP3SampleSlot(static_cast<int32_t>(reinterpret_cast<uintptr_t>(slot)), slotIdx, "boot");
            return slotIdx;
        }
        ++slotIdx;
        ++slot;
    } while (slotIdx < 10);

    return -1;
}

// Exact port of doit_camera_lws_animation_manager (PREVIEW MANAGER 0x402DB168)
// UPGRADED: mods -- doit_camera_lws_animation_manager is hookable
inline void doit_camera_lws_animation_manager(float timeDelta, int32_t objA, int32_t objB) {
    AOM_MOD_HOOK(doit_camera_lws_animation_manager, timeDelta, objA, objB);
    ::manager::CameraLwsSlot* slot = ::cameraLwsSlots();
    for (int32_t i = 9; i >= 0; --i) {  // i = 9; do { i--; ... } while (-1 < i)
        camera_lws_animation_update_slot(timeDelta, slot, objA, objB);
        ++slot;
    }
}

// Exact port of camera_lws_eval_blend_weight (RETAIL MANAGER 0x402E8038)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D9F60 -- retail lws resource fields sit 0x14 lower
// UPGRADED: mods -- camera_lws_eval_blend_weight is hookable
inline float camera_lws_eval_blend_weight(::manager::CameraLwsSlot* slot, int32_t probePosAddr) {
    AOM_MOD_HOOK(camera_lws_eval_blend_weight, slot, probePosAddr);
    using namespace vu0;

    float weight = 1.0f;
    const int32_t res = slot->paramID;  // res = *slot
    const ::manager::SCameraLwsAnimationParam* const rec =
        ::kernel::ps2mem::ps2ptr<::manager::SCameraLwsAnimationParam>(static_cast<uint32_t>(res));
    if (is_sub_type_camera_lws_animation(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(res))) != 1) {
        return weight;  // not main/sub type -> 1.0
    }
    weight = rec->blendWeight;
    if (::manager::isCameraObjValueActive(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(res))) !=
        1) {  // 0x402D9FB0

        return weight;
    }

    const int32_t mode = rec->falloffShape;
    float falloffRate = 1.0f;

    if (mode == 1) {
        // --- DISTANCE falloff: len of (slot+0x90 - probePos), ramp 0x68..0x74 ---
        const vec4f a = load(slot->pos);  // slot+0x90 (s2+144)
        const vec4f b = load(::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(probePosAddr)));
        vec4f d = vsub(a, b);  // vsub.xyzw
        d = vmul(d, d);        // vmul.xyz d*d
        // horizontal sum x+y+z via vmulabc.x / vmaddabc.y / vmaddbc.z onto VF00(0,0,0,1)
        vec4f acc = vmulabc_x(VF00, d);     // ACC = vf0 * d.x  (vf0=VF00)
        acc = vmaddabc_y(acc, VF00, d);     // ACC += vf0 * d.y
        vec4f s = vmaddbc_z(acc, VF00, d);  // vf7 = ACC + vf0 * d.z
        float dist = ::vu0::ps2_sqrt(s.w);  // vsqrt Q,vf7w ; cfc2 (Q lane = .w here)
        const float lo = rec->innerX;
        if (lo < dist) {  // c.ole.s f2,f1 -> bc1t skip
            const float hi = rec->outerX;
            if (dist < hi)
                falloffRate = ::vu0::ps2_div((hi - dist), (hi - lo));
            else
                falloffRate = 0.0f;
        }  // else falloffRate stays 1.0
    } else {
        // --- VOLUME falloff (mode 2/3): build 4x4 xform from the resource quaternion ---
        float innerR[4];
        float outerR[4];
        innerR[0] = rec->innerX;
        innerR[1] = rec->innerY;
        innerR[2] = rec->innerZ;
        innerR[3] = 0.0f;
        outerR[0] = rec->outerX;
        outerR[1] = rec->outerY;
        outerR[2] = rec->outerZ;
        outerR[3] = 0.0f;

        // GetGeometryPointerQuaternion(&q, slot+0x14)  (0x402ABFA0); leaves q in qbuf.
        // The geo arg is the PS2 address slot+0x14 (geometry pointer embedded in the slot,
        // CopyGeometryPointer'd at boot to slot+0x50..; +0x14 int-word = slot byte +0x50).
        float qbuf[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        GetGeometryPointerQuaternion(qbuf, &slot->geometryPointer);  // slot + 0x14 int-words
        const vec4f vf0 = load(qbuf);                                // quat (x=I,y=J,z=K,w=S)
        vec4f vf11 = vf0;                                            // lqc2 vf11,0(s0)

        // ---- literal VU0 quat->matrix macro (0x4012a0c4..0x4012a138) ----
        // masked .w lanes keep the destination's prior .w (faithful VU0 semantics).
        vec4f vf12 = vaddbc_w(vf11, vf0);
        vf12.w = vf0.w;  // vaddbc.xyz.w vf12,vf0,vf0
        // vf12.xyz = vf0.xyz + vf0.w ; keep .w = vf0.w (dest vf12 prior = junk -> .w unused below)
        vec4f vf14 = vf0, vf15 = vf0, vf16 = vf0, vf17 = vf0;  // seed regs; .w set by vmr32 below
        // vmr32.w vfN,vf0  -> vfN.w = rot(vf0).w = vf0.x ; xyz unchanged (here junk, unused)
        vf14.w = vf0.x;
        vf15.w = vf0.x;
        vf16.w = vf0.x;
        vec4f acc = vopmula(vf11, vf12);  // ACC = vf11 x vf12 (xyz)
        {
            vec4f t = vmadd(acc, vf0, vf0);
            vf11.x = t.x;
            vf11.y = t.y;
            vf11.z = t.z;
        }  // vmadd.xyz vf11,vf0,vf0
        vec4f vf10;
        {
            vec4f t = vmadd(acc, vf11, vf12);
            vf10 = t;
        }  // vmadd.xyz vf10,vf11,vf12
        vec4f vf13;
        {
            vec4f t = vmul(vf11, vf10);
            vf13 = t;
            vf13.w = 0.0f;
        }  // vmul.xyz vf13,vf11,vf10
        acc = vopmula(vf11, vf10);  // ACC = vf11 x vf10
        {
            vec4f t = vmaddbc_w(acc, vf10, vf11);
            vf15.x = t.x;
            vf15.y = t.y;
            vf15.z = t.z;
        }  // vmaddbc.xyz.w vf15,vf10,vf11
        {
            vec4f t = vmsubbc_w(acc, vf10, vf11);
            vf16.x = t.x;
            vf16.y = t.y;
            vf16.z = t.z;
        }  // vmsubbc.xyz.w vf16,vf10,vf11
        acc = vopmula(vf13, vf12);  // ACC = vf13 x vf12
        {
            vec4f t = vmadd(acc, vf13, vf12);
            vf17.x = t.x;
            vf17.y = t.y;
            vf17.z = t.z;
        }  // vmadd.xyz vf17,vf13,vf12
        acc = vopmula(vf15, vf12);  // ACC = vf15 x vf12
        {
            vec4f t = vmadd(acc, vf0, vf0);
            vf15.x = t.x;
            vf15.y = t.y;
            vf15.z = t.z;
        }  // vmadd.xyz vf15,vf0,vf0
        {
            vec4f t = vsub(vf12, vf17);
            vf14.x = t.x;
            vf14.y = t.y;
            vf14.z = t.z;
        }
        vf17 = vmove_yz(vf17, vf14);
        vf14 = vmove_y(vf14, vf16);
        vf16 = vmove_y(vf16, vf15);
        vf15 = vmove_y(vf15, vf17);
        vf14 = vmove_z(vf14, vf15);
        vf15 = vmove_z(vf15, vf16);
        vf16 = vmove_z(vf16, vf17);

        float xform[16];
        store(&xform[0], vf14);  // row0
        store(&xform[4], vf15);  // row1
        store(&xform[8], vf16);  // row2
        vec4f vf4 = load(slot->pos);
        vf4 = vmove_w(vf4, vf0);
        store(&xform[12], vf4);  // row3

        const vec4f probe = load(::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(probePosAddr)));
        float pp[4];
        store(pp, probe);
        if (mode == 2) {
            falloffRate = GetRateInOutEllipticalSphereVolume(xform, pp, innerR, outerR);  // 0x402B0C50
        } else if (mode == 3) {
            falloffRate = GetRateInOutCubeVolume(xform, pp, innerR, outerR);  // 0x402B0DF8
        } else {
            falloffRate = 1.0f;
        }
    }

    if (falloffRate < 0.0f)
        falloffRate = 0.0f;         // c.olt.s f20,f0 clamp
    weight = weight * falloffRate;  // mul.s f21,f21,f20
    return weight;
}

// Exact port of camera_lws_sample_eye (RETAIL MANAGER 0x402E9650)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DB2E8 -- res+0x5C select; resource flag bit 11 picks the 0x84/0x88 pair
// UPGRADED: mods -- camera_lws_sample_eye is hookable
inline void camera_lws_sample_eye(::gamecore::CameraLwsAnimeData* outObj, ::manager::CameraLwsSlot* slot,
                                  int32_t probeA, int32_t probeB) {
    AOM_MOD_HOOK(camera_lws_sample_eye, outObj, slot, probeA, probeB);
    using namespace vu0;

    const int32_t res = slot->paramID;
    const ::manager::SCameraLwsAnimationParam* const rec =
        ::kernel::ps2mem::ps2ptr<::manager::SCameraLwsAnimationParam>(static_cast<uint32_t>(res));
    float w;
    if (rec->useProbeB == 0) {
        w = camera_lws_eval_blend_weight(slot, probeA);
    } else {
        w = camera_lws_eval_blend_weight(slot, probeB);
    }

    alignas(16) uint8_t stk[160] = {0};
    GetAnimationClassObjectAnimation(stk, &slot->animationClass,
                                     reinterpret_cast<const ::manager::AnimObjResource*>(
                                         ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(slot->motionData))),
                                     0);

    std::memcpy(reinterpret_cast<uint8_t*>(&outObj->baseSpaceNodeId0), stk + 0x40, 4);  // sw v1,8(s0)
    // GetEulerYXZFromQuaternion(outB+0x10, &stk[0x20]) — stk[0x20..0x2f] is the rot quat.
    ::kernel::GetEulerYXZFromQuaternion(outObj->sampledEyeEuler, reinterpret_cast<const float*>(stk + 0x20));
    if (AOM_DBG_ON(DiagDemoscene)) {  // [rawquat] the sampled keyframe rot quat
        static int32_t s_lastResRQ = -1;
        if (res != s_lastResRQ) {
            s_lastResRQ = res;
            const float* q = reinterpret_cast<const float*>(stk + 0x20);
            const float* e = outObj->sampledEyeEuler;
            AOM_DBG_ERR("[rawquat] res=0x%08x kfQuat=(% .5f,% .5f,% .5f,% .5f) -> euler=(% .5f,% .5f,% .5f)\n",
                        static_cast<uint32_t>(res), q[0], q[1], q[2], q[3], e[0], e[1], e[2]);
        }
    }
    std::memcpy(outObj->sampledEyePos, stk + 0x10, 16);  // sq v0,48(s0)

    if (w != 1.0f) {
        vec4f wbc = qmtc2(w);  // qmtc2 v0,vf6 (broadcast)
        vec4f r0 = load(outObj->sampledEyeEuler);
        r0 = vmulbc_x(r0, wbc);
        r0.w = (load(outObj->sampledEyeEuler)).w;  // vmulbc.xyz.x (w unchanged)
        store(outObj->sampledEyeEuler, r0);
        vec4f r1 = load(outObj->sampledEyePos);
        r1 = vmulbc_x(r1, wbc);
        r1.w = (load(outObj->sampledEyePos)).w;
        store(outObj->sampledEyePos, r1);
    }

    std::memcpy(reinterpret_cast<uint8_t*>(&outObj->hasViewAngle), stk + 0x48, 4);
    float viewAngle30;
    float sampledViewAngle;
    std::memcpy(&viewAngle30, stk + 0x30, 4);
    std::memcpy(&sampledViewAngle, stk + 0x34, 4);
    const uint32_t resFlags = rec->flags;
    if (((resFlags >> 11) & 1u) == 1u) {
        std::memcpy(reinterpret_cast<uint8_t*>(&outObj->viewAngle), &viewAngle30, 4);
        std::memcpy(reinterpret_cast<uint8_t*>(&outObj->unused_88), &sampledViewAngle, 4);
    } else {
        std::memcpy(reinterpret_cast<uint8_t*>(&outObj->viewAngle), &sampledViewAngle, 4);
        const float ratio = ::vu0::ps2_div(viewAngle30, sampledViewAngle);
        std::memcpy(reinterpret_cast<uint8_t*>(&outObj->unused_88), &ratio, 4);
    }
    std::memcpy(reinterpret_cast<uint8_t*>(&outObj->timeScaleRatio), stk + 0x38, 4);
}

// Exact port of camera_lws_sample_target (PREVIEW MANAGER 0x402DB3F0)
// Name invented: not in the binary
// UPGRADED: mods -- camera_lws_sample_target is hookable
inline void camera_lws_sample_target(::gamecore::CameraLwsAnimeData* outObj, ::manager::CameraLwsSlot* slot,
                                     int32_t probe) {
    AOM_MOD_HOOK(camera_lws_sample_target, outObj, slot, probe);
    using namespace vu0;

    const float w = camera_lws_eval_blend_weight(slot, probe);

    alignas(16) uint8_t stk[128] = {0};
    GetAnimationClassObjectAnimation(stk, &slot->animationClass,
                                     reinterpret_cast<const ::manager::AnimObjResource*>(
                                         ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(slot->motionData))),
                                     1);

    std::memcpy(reinterpret_cast<uint8_t*>(&outObj->baseSpaceNodeId1), stk + 0x30, 4);  // sw v1,84(s1)
    std::memcpy(outObj->sampledInterestPos, stk + 0x10, 16);                            // sq v0,96(s1)

    if (w != 1.0f) {
        vec4f wbc = qmtc2(w);
        vec4f r = load(outObj->sampledInterestPos);
        float keepW = r.w;
        r = vmulbc_x(r, wbc);
        r.w = keepW;  // vmulbc.xyz.x
        store(outObj->sampledInterestPos, r);
    }
}

// Exact port of camera_lws_finalize_rotquat (PREVIEW MANAGER 0x402DB480)
// Name invented: not in the binary
// UPGRADED: mods -- camera_lws_finalize_rotquat is hookable
inline void camera_lws_finalize_rotquat(float* dst, const float* src, int32_t res, int32_t layoutIdx, int32_t refFlag,
                                        const float* refVec) {
    AOM_MOD_HOOK(camera_lws_finalize_rotquat, dst, src, res, layoutIdx, refFlag, refVec);
    using namespace vu0;
    // copy src -> dst (16 bytes; matches the 4x lw/sw quad copy at 4012b480..)
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];

    if (is_sub_type_camera_lws_animation(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(res))) != 0) {
        return;  // a sub type -> done
    }
    if (layoutIdx != 0) {
        ::manager::LayoutClass* const lc =
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutIdx)));
        const vec4f a = load(dst);
        const vec4f b = load(lc->scale);
        store(dst, vec4f{ps2_fmul(a.x, b.x), ps2_fmul(a.y, b.y), ps2_fmul(a.z, b.z), a.w});  // 0x4012B4DC vmul.xyz
    }
    if (refFlag == 1) {
        store(dst, vadd_xyz(load(dst), load(refVec)));  // 0x4012B4F8 vadd.xyz
    }
}

}  // namespace manager

#endif  // AOM_CAMERA_LWS_ANIMATION_RE_H
