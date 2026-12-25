#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstdio>   // [p4-drive] AOM_DIAG_SWORDCASE probe
#include <cstdlib>  // std::getenv (probe gate)
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../motion/anim_obj_def_struct.h"

// KERNEL 0x4000fec8 — GetDifferencialQuaternionWithNoRegularize(out,a,b)
//   (ns kernel). Builds the differential quaternion of two
//   vectors (cross/dot then no normalize) — matches the inline VU0 block here.
namespace kernel {}

namespace manager {

bool CheckLegalCollisionGP(const ::manager::GeometryPointer* collDB);  // CheckLegalCollisionGP 0x402ACC60
const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
int32_t UpdateLayoutClassParentGeometry(::manager::LayoutClass* lc, const float* posOffset, const float* localOffset);
void UpdateLayoutClassSimpleGeometry(uint8_t* lc, float timeScale);
// 0x40280c40 InitScriptAnimationObjAccessSwitchAllChildOff(int32_t obj)
inline void InitScriptAnimationObjAccessSwitchAllChildOff(int32_t obj);
// 0x4023bcc0 GetAnimationClassCurrentInfoDirectResource(animClass,resPtr,f12,f13)->int
//   (animation/animation_class.h)
struct AnimationClass;
struct AnimObjResource;
int GetAnimationClassCurrentInfoDirectResource(::manager::AnimationClass* animClass, ::manager::AnimObjResource* resPtr,
                                               float time, float speed);
int GetAnimationClassCurrentInfoWithOutsideLimit(::manager::AnimationClass* animClass, int resource, float time,
                                                 float multiplier);
void ResetAnimeFrameTableInfo(int32_t* slot, int32_t resA, int32_t resB);
void ExecAnimeTableInfo(float time, int32_t* tableWork, int32_t objHandle);

}  // namespace manager

namespace manager {
namespace execMotionSyncAnimInternal_re {

// Exact port of animKeyframeEventCheck (RETAIL MANAGER 0x4028C968)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402845B8 -- script-anim class offsets; both paths then step the +0x340 counter
// UPGRADED: mods -- animKeyframeEventCheck is hookable
inline void animKeyframeEventCheck(int64_t obj, float f12, float f13) {
    AOM_MOD_HOOK(animKeyframeEventCheck, obj, f12, f13);
    const float multiplier = f13;  // 0x400D45C4 mov.s f2,f13

    uint8_t* objp = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj));

    // wp = (type==0x0d) ? obj+0x20 : 0
    ::manager::ScriptAnimationClass* const wp =
        reinterpret_cast<const ::kernel::IsysObj*>(objp)->type == ::kernel::kScriptAnimationObj
            ? &reinterpret_cast<::manager::ScriptAnimationObj*>(objp)->scriptAnimation20
            : nullptr;

    ::manager::AnimationClass* const animClass = &wp->animation2E0;  // s0
    int32_t frameIdx = wp->startFrame;
    const ::manager::AnimationDefClass* const resBlock =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimationDefClass>(static_cast<uint32_t>(wp->animDefClass));  // a2
    ::manager::AnimObjResource* const resPtr =
        ::kernel::ps2mem::ps2ptr<::manager::AnimObjResource>(static_cast<uint32_t>(wp->resource));  // a1

    const float directTime = f12;  // f3 = incoming f12; the Direct leaf's time.

    bool callDirect = true;    // default (frameIdx<0 / f1<0 / lastFrame<=f1)
    float frameLimit = -1.0f;  // f1 = -1.0f (lui 0xbf80)

    if (frameIdx >= 0) {  // bltz v1 -> Direct
        int32_t next = frameIdx + 1;
        int32_t count = resBlock->startFrameCount;  // lw v0,8(a2)
        if (next < count) {                         // slt a0,v0
            frameLimit =
                ::kernel::ps2mem::ps2ptr<float>(resBlock->startFrames)[next];  // lw v1,12(a2); lwc1 f1,0(tab+next*4)
        }
        if (frameLimit >= 0.0f) {                              // c.olt.s f1,0 false
            int16_t frames = resPtr->frameCount;               // lh v0,4(a1)
            float lastFrame = static_cast<float>(frames - 1);  // cvt.s.w
            // c.ole.s f0,f1 (lastFrame <= f1) ; bc1f -> WithOutsideLimit.
            if (lastFrame > frameLimit) {
                callDirect = false;  // 0x4670 WithOutsideLimit
            }
        }
    }

    int32_t state;
    if (callDirect) {
        // 0x465c: Direct(a0=animClass, a1=resPtr, f12=directTime, f13=multiplier).
        GetAnimationClassCurrentInfoDirectResource(animClass, resPtr, directTime, multiplier);
        state = animClass->motionEnd;  // lw v0,32(s0)
    } else {
        // 0x4670: a1 = (int)f1 (cvt.w.s ; mfc1) ; WithOutsideLimit(animClass, a1,
        //   f12=directTime). In-tree decl: (animClass, resource, time).
        int32_t limitInt = static_cast<int32_t>(frameLimit);  // cvt.w.s f0,f1 ; mfc1 a1
        GetAnimationClassCurrentInfoWithOutsideLimit(animClass, limitInt, directTime,
                                                     multiplier);  // f13, 0x400D4650
        state = animClass->motionEnd;                              // lw v0,32(s0)
    }

    // 0x4684: dispatch on state.
    if (state == 0) {
        float fa = animClass->animationFrame;         // lwc1 f0,8(s0)
        float fb = animClass->invMotionStretchRatio;  // lwc1 f12,44(s0)
        float time = fa * fb;                         // mul.s f12,f0,f12
        ExecAnimeTableInfo(time, reinterpret_cast<int32_t*>(&animClass->animeFrameTableInfo),
                           static_cast<int32_t>(obj));
    } else {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(
            &::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationObjDef>(static_cast<uint32_t>(wp->animDefSegElement))
                 ->eventTableRef));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t node = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        const uint32_t resolved =
            (node != 0 && node != static_cast<uint32_t>(::manager::DldSysUndefSymbol))
                ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(node)->dataAdrs +
                      tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(node)->type->recordSize
                : 0u;
        ResetAnimeFrameTableInfo(reinterpret_cast<int32_t*>(&animClass->animeFrameTableInfo),
                                 static_cast<int32_t>(resolved), 0);
    }

    const int32_t steps = wp->playedFrames;
    if (steps != -1)
        wp->playedFrames = steps + 1;
}

// -----------------------------------------------------------------------------

// Exact port of scriptAnimFollowCollisionSurface (RETAIL MANAGER 0x402893C0), unnamed FUN_402893c0
// Name invented: not in the binary
// UPGRADED: mods -- scriptAnimFollowCollisionSurface is hookable
// THERE IS NO PREVIEW COPY: preview execMotionSyncAnimInternal ran this as its tail
inline void scriptAnimFollowCollisionSurface(::manager::ScriptAnimationClass* wp, float dt) {
    AOM_MOD_HOOK(scriptAnimFollowCollisionSurface, wp, dt);
    using namespace vu0;
    ::manager::LayoutClass* const lcObj = &wp->scriptLayout.layout70;
    if (lcObj->hasGeometryPointer == 0)
        return;
    ::manager::GeometryPointer* gp = nullptr;
    if (wp->useCarrierGeometry != 0 && !CheckLegalCollisionGP(&lcObj->geometryPointer)) {
        const int32_t carrier = GetGeometryPointerObject(&lcObj->geometryPointer);
        ::manager::LayoutClass* const carrierLc =
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(carrier)));
        if (carrierLc->hasGeometryPointer != 0 && CheckLegalCollisionGP(&carrierLc->geometryPointer))
            gp = &carrierLc->geometryPointer;
    }
    if (gp != nullptr) {
        const float* const plane = GetGeometryPointerSurfacePlane(gp);
        uint8_t* const orient = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(lcObj->quatPtr.addr));
        alignas(16) float diff[4];
        ::kernel::GetDifferencialQuaternionWithNoRegularize(diff, plane, ::YUnitVector, ::ZUnitVector);
        store(orient, quat_mul(load(orient), load(diff)));
        const vec4f q = load(orient);
        const float sum = detail_vu0::vuAdd(
            detail_vu0::vuAdd(detail_vu0::vuAdd(detail_vu0::vuMul(q.x, q.x), detail_vu0::vuMul(q.y, q.y)),
                              detail_vu0::vuMul(q.z, q.z)),
            detail_vu0::vuMul(q.w, q.w));
        store(orient, vmulq(q, vrsqrt(1.0f, sum)));
        GetGeometryPointerPosition(reinterpret_cast<float*>(static_cast<uintptr_t>(lcObj->posPtr.addr)), gp);
    } else {
        UpdateLayoutClassParentGeometry(lcObj, ::ZeroVector, ::ZeroVector);
    }
    UpdateLayoutClassSimpleGeometry(reinterpret_cast<uint8_t*>(lcObj), dt);
}

// Exact port of execMotionSyncAnimInternal (RETAIL MANAGER 0x4028CAF8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40284748 -- the speed gate is bit 8 of +0x14, the surface-follow tail moved to scriptAnimFollowCollisionSurface, and the frame is published through +0x348
// UPGRADED: mods -- execMotionSyncAnimInternal is hookable
inline uint32_t execMotionSyncAnimInternal(int64_t obj, float multiplier,
                                           float f13 /*f13: unread by the retail body*/) {
    AOM_MOD_HOOK(execMotionSyncAnimInternal, obj, multiplier, f13);
    uint8_t* objp = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj));
    ::manager::ScriptAnimationClass* const wp =
        reinterpret_cast<const ::kernel::IsysObj*>(objp)->type == ::kernel::kScriptAnimationObj
            ? &reinterpret_cast<::manager::ScriptAnimationObj*>(objp)->scriptAnimation20
            : nullptr;
    ::manager::AnimationClass* const frame = &wp->animation2E0;
    float speed = 30.0f;
    bool synced = false;
    const int32_t animRes = wp->animDefClass;

    ::manager::LayoutClass* const lc = GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    int32_t carrier = 0;
    if (lc->hasGeometryPointer != 0)
        carrier = GetGeometryPointerObject(&lc->geometryPointer);
    if (carrier != 0) {
        const ::manager::ScriptAnimationObjDef* const def =
            ::kernel::ps2mem::ps2ptr<const ::manager::ScriptAnimationObjDef>(
                static_cast<uint32_t>(wp->animDefSegElement));
        if (((def->segFlags >> 8) & 1) != 0) {
            ::manager::CharacterClass* const cc =
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(carrier)));
            if (cc != nullptr) {
                const float rate = cc->motionPlaySpeedRatio;
                const int32_t motion = static_cast<int32_t>(cc->animation.curAnimation.addr);
                const float scale = cc->animation.motionSpeed;
                float f0, f1;
                if (motion != 0) {
                    f0 = static_cast<float>(cc->animation.curAnimation->frameRate);
                    f1 = cc->motionSpeedScale;
                } else {
                    f0 = cc->motionSpeedScale;
                    f1 = 30.0f;
                }
                speed = f0 * f1 * scale * rate;
            }
        }
    }
    frame->pastAnimationFrame = frame->animationFrame;

    const int32_t mode = wp->playMode;
    if (mode == 3 || mode == 4 || mode == 6) {
        animKeyframeEventCheck(obj, speed, multiplier);
        if (frame->motionEnd != 0) {
            const float last = static_cast<float>(
                ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjResource>(static_cast<uint32_t>(wp->resource))
                    ->frameCount -
                1);
            frame->animationFrame = last;
            frame->pastAnimationFrame = last;
            const int32_t m2 = wp->playMode;
            if (m2 == 3) {
                const uint32_t ctx =
                    ::kernel::ps2mem::ps2ptr<const ::manager::AnimationDefClass>(static_cast<uint32_t>(animRes))
                        ->motionDef;
                const int32_t cb =
                    ::kernel::ps2mem::ps2ptr<const ::manager::ScriptAnimationObjDef>(ctx)->sequenceEndFunc;
                synced = true;
                if (cb != 0) {
                    // _ScriptAnimationObjDef +0x68: no type-99 def in NICO.DAT fills it.
                    ::kernel::name_registry::missingFunction("animres +0x68", static_cast<uint32_t>(cb));
                }
            } else if (m2 == 4) {
                wp->playMode = 2;
            } else {
                InitScriptAnimationObjAccessSwitchAllChildOff(static_cast<int32_t>(obj));
            }
        }
    } else if (mode != 2 && mode != 7) {
        animKeyframeEventCheck(obj, speed, multiplier);
    }

    const int32_t publish = wp->notifyPtr;
    if (publish != 0)
        *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(publish))) = frame->motionEnd;
    return synced;
}

}  // namespace execMotionSyncAnimInternal_re
}  // namespace manager
