#pragma once

#include <cstdint>
#include "../geometry/layout_class_struct.h"

namespace kernel {
void iosResetCpuRapCounter(int32_t mode);
}

void* ResetDamageClass(void* obj);
void CheckLetter(void* obj, void (*callback)(void*, void*));

#include "exec_motion_sync_anim.h"  // manager::execMotionSyncAnimInternal_re::execMotionSyncAnimInternal (faithful body)

namespace manager {

void UpdateLayoutClassSimpleGeometry(uint8_t* lc, float timeScale);

void gsDrawVolumeDispatcher(void*, int32_t, void*, void*, int32_t, void*, int32_t, void*, float, float, int32_t);

void ExecChildGroupManagerObj(int32_t obj, void (*callback)(int32_t));

void GetLayoutClassWindGeometry(::manager::LayoutClass* obj, const float* windVector);
int32_t GetClothDynamics(int32_t objHandle, float dt, float param2, int32_t targetParam, int32_t flagParam);

}  // namespace manager

namespace manager {

struct ObjectAnimationFrame;
struct AnimObjResource;
uint64_t GetObjectAnimationFloatFrame(float f1, float f2, ::manager::ObjectAnimationFrame* out,
                                      const ::manager::AnimObjResource* resPtr, int index);

// -----------------------------------------------------------------------------

// Exact port of ExecObjectAnimation (RETAIL MANAGER 0x4028FA00)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40287750 -- scriptAnimFollowCollisionSurface runs after the motion sync
// UPGRADED: mods -- ExecObjectAnimation is hookable
inline uint32_t ExecObjectAnimation(int64_t obj, uint32_t param2, float arg_f12, float arg_f13) {
    AOM_MOD_HOOK(ExecObjectAnimation, obj, param2, arg_f12, arg_f13);
    // Address of the CheckLetter callback (lui 0x402e / addiu -0x2ad8 = 0x402df528)
    void (*const checkLetterCb)(void*, void*) = reinterpret_cast<void (*)(void*, void*)>(static_cast<uintptr_t>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::CheckDamageLetter)));
    // ExecChildGroupManagerObj callback (lui 0x4029 / addiu -0x6288 = 0x40289d78)
    void (*const childGroupCb)(int32_t) = reinterpret_cast<void (*)(int32_t)>(static_cast<uintptr_t>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::ReparentChildObjects)));

    // 400d77a8 `lbu v0,8(s4)` is unconditional; a fiber with no published psObj hands this body
    // a zero handle and the console reads low RAM, leaving s0 at 0.
    uint8_t* objp = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj));

    // s0 = (type == 0x0d) ? obj+0x20 : 0   (xori v0,type,0xd; movz s0,obj+0x20,v0)
    int64_t animClassAddr = 0;
    if (reinterpret_cast<const ::kernel::IsysObj*>(objp)->type == ::kernel::kScriptAnimationObj) {
        animClassAddr = obj + 0x20;
    }
    uint8_t* wp = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(animClassAddr));
    ::manager::ScriptAnimationClass* const sac = reinterpret_cast<::manager::ScriptAnimationClass*>(wp);

    ::kernel::iosResetCpuRapCounter(1);

    void* prepData = ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint32_t result = 0;  // sp+0x70 local, init 0 (sw zero,112(sp))
    ::ResetDamageClass(prepData);
    ::CheckLetter(reinterpret_cast<void*>(static_cast<uintptr_t>(obj)), checkLetterCb);

    // if (arg_f12 == 0.0f) return result;     (c.eq.s f21,0 ; bc1t epilogue)
    if (arg_f12 == 0.0f) {
        return result;
    }
    if (sac->playMode == 1) {
        return result;
    }

    result = ::manager::execMotionSyncAnimInternal_re::execMotionSyncAnimInternal(obj, arg_f12, arg_f13);
    ::manager::execMotionSyncAnimInternal_re::scriptAnimFollowCollisionSurface(
        reinterpret_cast<::manager::ScriptAnimationClass*>(wp), arg_f13);

    // Optional custom callback at wp+0x358 (beql nullify: only when != 0)
    int32_t cbPtr = sac->geometryOverrideCallBackFunc;
    if (cbPtr != 0) {
        // (*cb)(obj, *(uint*)(wp+0x35c))    ; a0=obj, a1=wp+0x35c
        // SetScriptAnimationObjGeometryOverrideCallBackFunc (0x40287EC0) has no caller; the other
        // writer, InitLwsOrientObj (image 0x400C962C), copies +0x30 of the record at +0x1118.
        ::kernel::name_registry::missingFunction("objanim wp+0x358", static_cast<uint32_t>(cbPtr));
        // UpdateLayoutClassSimpleGeometry(f12=arg_f13, a0=wp+0x70)
        UpdateLayoutClassSimpleGeometry(reinterpret_cast<uint8_t*>(&sac->scriptLayout.layout70), arg_f13);
    }

    // First pass gate: enter when (mode==0) || (wp+0x369 == 0).
    int8_t mode = sac->useSingleBone;
    bool doFirstPass;
    if (mode == 0) {
        doFirstPass = true;
    } else {
        doFirstPass = (sac->animUpdatedOnce == 0);
    }

    if (doFirstPass) {
        // animData = *(wp+0x328); entryCount = animData[0]; entryArray = animData[6].
        int32_t animData = sac->animDefClass;
        int32_t* animDataP = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(animData));
        int32_t entryCount = animDataP[0];  // lw s6,0(v0)
        int32_t entryArray = animDataP[6];  // lw s2,24(v0)

        float curFrame = sac->animation2E0.animationFrame;       // lwc1 f22,8(wp+0x2e0)
        float pastFrame = sac->animation2E0.pastAnimationFrame;  // lwc1 f23,12(wp+0x2e0)
        int32_t scriptData = sac->resource;                      // s7
        int32_t activeArray = sac->entryObjs;                    // s1

        if (entryCount > 0) {  // blez s6 guard
            // s1 walks activeArray by 8 bytes; s2 walks entryArray by 12 bytes.
            int32_t* actP = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(activeArray));
            int32_t* entP = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(entryArray));
            for (int32_t i = 0; i < entryCount; i++) {
                int32_t activeEntry = actP[0];  // lw s3,0(s1)
                bool shouldProcess;
                if (activeEntry != 0) {
                    shouldProcess = true;  // bne s3,zero -> process
                } else {
                    int32_t entryType = entP[0];  // lw v1,0(s2)
                    // process if type in [15..28] or [32..35]
                    if (entryType < 15) {
                        shouldProcess = false;
                    } else if (entryType < 29) {  // 15..28
                        shouldProcess = true;
                    } else if (entryType >= 36) {
                        shouldProcess = false;
                    } else if (entryType < 32) {  // 29..31
                        shouldProcess = false;
                    } else {  // 32..35
                        shouldProcess = true;
                    }
                }

                if (shouldProcess) {
                    // sp+16 scratch (96 bytes).  PS2-addressable: the particle cases hand
                    // buffer+0x10 to updateParticleGeo as a 4-byte word.
                    static thread_local const std::uintptr_t s_scratch = ::kernel::ps2mem::createPartition(96, 0x10);
                    float* const buffer = reinterpret_cast<float*>(s_scratch);
                    manager::GetObjectAnimationFloatFrame(
                        curFrame, pastFrame, reinterpret_cast<::manager::ObjectAnimationFrame*>(buffer),
                        reinterpret_cast<const ::manager::AnimObjResource*>(
                            ::kernel::ps2mem::ps2ptr<short>(static_cast<uint32_t>(scriptData))),
                        i);
                    gsDrawVolumeDispatcher(
                        reinterpret_cast<void*>(wp), activeEntry, reinterpret_cast<void*>(static_cast<uintptr_t>(obj)),
                        reinterpret_cast<void*>(static_cast<uintptr_t>(obj)), 0, reinterpret_cast<void*>(buffer),
                        static_cast<int32_t>(param2), reinterpret_cast<void*>(entP), arg_f12, arg_f13, actP[1]);
                }

                actP += 2;  // addiu s1,s1,8
                entP += 3;  // addiu s2,s2,12
            }
        }

        ExecChildGroupManagerObj(static_cast<int32_t>(obj), childGroupCb);
        sac->animUpdatedOnce = 1;
    }

    // Second pass: wind/cloth over the layout array at wp+0x354 (count at wp+0x34c, 4-byte cells).
    const uint32_t layoutCount = static_cast<uint32_t>(sac->clothCount);
    if (layoutCount != 0) {
        int32_t* layoutArray =
            ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(static_cast<uint32_t>(sac->clothWork)));
        for (uint32_t i = 0; i < layoutCount; i++) {
            int32_t layoutObj = layoutArray[i];  // s0 = *(s2); s2 += 4
            ::manager::LayoutClass* layoutClass = ::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutObj)));  // a0 = v0 result
            // GetLayoutClassWindGeometry(layoutClass, layoutClass+0x30)
            GetLayoutClassWindGeometry(layoutClass, &layoutClass->velocity[0]);
            // GetClothDynamics(a0=layoutObj, f12=arg_f12, f13=arg_f13, a1=1, a2=0)
            GetClothDynamics(layoutObj, arg_f12, arg_f13, 1, 0);
        }
    }

    return result;
}

}  // namespace manager
