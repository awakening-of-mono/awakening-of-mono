#pragma once

#include "../boss/boss_chara_work_struct.h"
#include "demo_bar.h"
#include "active_demo_flags.h"
#include "demo_camera_orient.h"
#include "flow_demo_hooks.h"
#include "../audio/bgm_demo_package.h"
#include "demo_end.h"
#include "demo_battle.h"
#include "demo_teardown_callbacks.h"
#include "demo_op1.h"
#include "demo_op2.h"
#include "demo_title_and_common.h"
#include "demo_manager.h"
#include "demo_manager_movie_skip.h"
#include "../player/player_demo_cloth_collision.h"

#include <cstring>  // std::strcmp -- syncDorminTransformationScale's node-name test
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace manager {
inline int GetTwoWayLinkNext(int linkNode);  // 0x402C1420
inline int GetTwoWayLinkData(int linkNode);  // 0x402C1440
struct ObjectAnimationFrame;
struct AnimObjResource;
inline uint64_t GetObjectAnimationFloatFrame(float curFrame, float prevFrame, ::manager::ObjectAnimationFrame* frame,
                                             const ::manager::AnimObjResource* res,
                                             int nodeIdx);  // 0x40232A78
inline void SetLayoutClassScaleElem(::manager::LayoutClass* layoutClass, const float* scaleVec,
                                    int flag);  // 0x402704C0
}

namespace gamecore {

// Exact port of syncDorminTransformationScale (RETAIL GAMECORE 0x40141E58)
// Name invented: not in the binary
// UPGRADED: mods -- syncDorminTransformationScale is hookable
//   UNRECOVERABLE: the relative ORDER of the two float parameters and the three pointer/int
//   parameters of GetObjectAnimationFloatFrame.  PS2 EABI draws GPR and FP arguments from
//   independent pools, so `f(float,float,ptr,ptr,int)` and any interleaving compile to identical
//   PS2 code.  CHOICE: floats first, which is what the canonical body
//   (manager/animation/animation_class.h:7) and manager/motion/motion_resource_time.h:31 already chose,
//   and what every existing call site agrees on.
//
//   ABI: a0 is READ at 0x40141E60 and a1 at 0x40141E68 before either is written -> arity 2.
//   v0 is never set on the exit path -> void.  Both arguments come straight from the call site:
//   a0 = the character class from ::manager::GetCharacterClass, a1 = the 16-byte scale quad on
//   nico_demoCharaScaleSync's own stack.
inline void syncDorminTransformationScale(::manager::CharacterClass* cc, const void* scaleQuad) {
    AOM_MOD_HOOK(syncDorminTransformationScale, cc, scaleQuad);
    const float* const arg = static_cast<const float*>(scaleQuad);  // *(sp+0x80)

    // The 0xE0 PS2 frame; only sp+0x00..sp+0x8F is data (sp+0x90 up is the saved-register block).
    alignas(16) float combinedScale[4] = {};                                         // the combined scale quad
    alignas(16) uint32_t animFrame[24] = {};                                         // GetObjectAnimationFloatFrame out
    alignas(16) float scaleVec[4] = {};                                              // the product handed to the setter
    const float* const animScale = reinterpret_cast<const float*>(&animFrame[0xC]);  // its animated scale quad

    // 0x40141e8c: the child-link cursor starts at the character class's own link head, cc+0x10C.
    int link = ::manager::GetTwoWayLinkNext(static_cast<int>(reinterpret_cast<std::uintptr_t>(cc->layout.childLinks)));

    {
        // 0x40141ea0/a4/a8/ac/b0/b4 -- vmul.xyz vf5,vf5,vf6 ; w = the caller's quad w
        const float* const mul = &cc->layout.invScale[0];  // v1
        combinedScale[0] = arg[0] * mul[0];
        combinedScale[1] = arg[1] * mul[1];
        combinedScale[2] = arg[2] * mul[2];
        combinedScale[3] = arg[3];
    }
    {
        // 0x40141e98/b8/bc/c0/c4 -- cc+0x4E0 scaled in place, its own w kept
        float* const q = &cc->rootOffset[0];  // v0
        q[0] *= combinedScale[0];
        q[1] *= combinedScale[1];
        q[2] *= combinedScale[2];
    }
    {
        // 0x40141e9c/c8/cc/d0/d4 -- cc+0x4F0 scaled in place, its own w kept
        float* const q = &cc->rootDynamicsMove[0];  // a0
        q[0] *= combinedScale[0];
        q[1] *= combinedScale[1];
        q[2] *= combinedScale[2];
    }

    while (link != 0) {                                           // 0x40141ed8/fc0
        const int linkData = ::manager::GetTwoWayLinkData(link);  // 0x40141ee0
        ::manager::ScriptAnimationClass* const ac = ::manager::GetScriptAnimationClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(linkData)));  // 0x40141ee8, s2
        if (ac != nullptr) {                                                      // 0x40141ef4
            const uint8_t* const frameSrc = cc->animationClass;                   // s8, 0x40141f00
            const uint32_t* entry =
                ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<uint32_t>(ac->entryObjs));  // s1
            int remaining =
                *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(ac->animDefClass)) - 1;  // s0, 0x40141f08/10
            int index = 0;                                                                    // s4, 0x40141f18
            while (remaining != -1) {                                                         // 0x40141f14/fac
                const uint32_t nodeObj = entry[0];                                            // 0x40141f28
                entry += 2;                                                                   // 0x40141f2c (+8)
                if (nodeObj != 0) {                                                           // 0x40141f30
                    ::manager::LayoutClass* const layoutClass = ::manager::GetLayoutClass(
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(nodeObj)));  // 0x40141f38
                    const char* const nodeName = ::kernel::ps2mem::ps2ptr<const char>(
                        static_cast<std::uint32_t>(layoutClass->name.addr));  // 0x40141f48
                    // 0x40141f40 a1 = 0x4022F7B0, the sect=8 literal below.
                    if (std::strcmp(nodeName, "dormin_transformation_scale") == 0) {  // 0x40141f44/4c
                        ::manager::GetObjectAnimationFloatFrame(
                            *reinterpret_cast<const float*>(frameSrc + 8),                  // f12, 0x40141f68
                            *reinterpret_cast<const float*>(frameSrc + 0xc),                // f13, 0x40141f5c
                            reinterpret_cast<::manager::ObjectAnimationFrame*>(animFrame),  // a0,  0x40141f58
                            reinterpret_cast<const ::manager::AnimObjResource*>(::kernel::ps2mem::ps2ptr<short>(
                                static_cast<uint32_t>(ac->resource))),  // a1,  0x40141f54
                            index);                                     // a2,  0x40141f60
                        // 0x40141f78/7c/80/84 -- vmul.xyz vf5,vf5,vf6, w from the caller's quad
                        scaleVec[0] = arg[0] * animScale[0];
                        scaleVec[1] = arg[1] * animScale[1];
                        scaleVec[2] = arg[2] * animScale[2];
                        scaleVec[3] = arg[3];
                        ::manager::SetLayoutClassScaleElem(&cc->layout, scaleVec, 1);  // 0x40141f94
                        return;                                                        // 0x40141f9c
                    }
                }
                remaining -= 1;  // 0x40141f50/fa8
                index += 1;      // 0x40141fb0
            }
        }
        link = ::manager::GetTwoWayLinkNext(link);  // 0x40141fb4
    }

    // 0x40141fc8/cc: no child carried the name -- apply the caller's quad unchanged.
    ::manager::SetLayoutClassScaleElem(&cc->layout, arg, 1);
}

// Exact port of nico_demoCharaScaleSync (RETAIL GAMECORE 0x40143E40)
// UPGRADED: mods -- nico_demoCharaScaleSync is hookable
inline void nico_demoCharaScaleSync() {
    AOM_MOD_HOOK(nico_demoCharaScaleSync);
    const std::int32_t obj =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));  // 0x40143e4c
    ::manager::CharacterClass* const charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 0x40143e54

    // 0x40143e60 `lq v0,144(s0)` + 0x40143e64 `sq v0,0(sp)`: one 128-bit copy of the scale quad
    // into the frame, done once before the loop.  Two 64-bit words is the host equivalent of the
    // lq/sq pair (no <cstring> dependency in this TU).
    const std::uint64_t* const src = reinterpret_cast<const std::uint64_t*>(&charClass->layout.scale[0]);
    alignas(16) std::uint64_t scaleQuad[2];
    scaleQuad[0] = src[0];
    scaleQuad[1] = src[1];

    for (;;) {
        syncDorminTransformationScale(charClass, scaleQuad);  // 0x40143e70, a1 = sp (delay slot 0x40143e74)
        ::gamecore::scrRun();                                 // 0x40143e78
    }  // 0x40143e80 beq zero,zero -> 0x40143e70
}

// Exact port of SCRFuncKameDemoFlagSet (RETAIL GAMECORE 0x401CB588)
// UPGRADED: mods -- SCRFuncKameDemoFlagSet is hookable
inline void SCRFuncKameDemoFlagSet(void* ctx) {
    AOM_MOD_HOOK(SCRFuncKameDemoFlagSet, ctx);
    ::gamecore::TortoiseWork* const kameWork = static_cast<::gamecore::TortoiseWork*>(GetSCRCharaAIWorkPtr(ctx));
    kameWork->demoFlag = 1;
}

// Exact port of SCRFuncKameDemoFlagReset (RETAIL GAMECORE 0x401CB5B0)
// UPGRADED: mods -- SCRFuncKameDemoFlagReset is hookable
inline void SCRFuncKameDemoFlagReset(void* ctx) {
    AOM_MOD_HOOK(SCRFuncKameDemoFlagReset, ctx);
    ::gamecore::TortoiseWork* const kameWork = static_cast<::gamecore::TortoiseWork*>(GetSCRCharaAIWorkPtr(ctx));
    kameWork->demoFlag = 0;
}

// Exact port of SCRFallRockDelete (RETAIL GAMECORE 0x401CB5D0)
// UPGRADED: mods -- SCRFallRockDelete is hookable
inline void SCRFallRockDelete(void* charaObj) {
    AOM_MOD_HOOK(SCRFallRockDelete, charaObj);
    // The callback word is fallRockDeleteCallback below -- kept as the raw PS2 address, see above.
    ::manager::RequestCharacterMotionShiftFunc(
        charaObj, ::kernel::name_registry::handleOf(
                      ::kernel::name_registry::fn::gamecore::fallRockDeleteCallback));  // 0x401cb5e4 tail call
}

inline uint64_t SCRGetFirstObj(uint32_t listAddr);

// Exact port of fallRockDeleteCallback (RETAIL GAMECORE 0x401CBD60)
// Name invented: not in the binary
// UPGRADED: mods -- fallRockDeleteCallback is hookable
inline void fallRockDeleteCallback(void* charaObj) {
    AOM_MOD_HOOK(fallRockDeleteCallback, charaObj);
    const uint64_t groupObj = SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));  // 0x401cbd74
    if (groupObj != 0) {                                                                        // 0x401cbd7c
        const ::gamecore::TortoiseWork* const aiWork = static_cast<const ::gamecore::TortoiseWork*>(
            GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(groupObj))));  // 0x401cbd84
        if (aiWork->demoFlag == 0) {  // 0x401cbd8c/90
            ::kernel::isysRequestDeleteObj(
                static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(charaObj)));  // 0x401cbd98
        }
    }
}

// Exact port of demoManSkip (RETAIL GAMECORE 0x401D4FF8):
// UPGRADED: mods -- demoManSkip is hookable
inline void demoManSkip(void* starterObj, void* demoTask) {
    AOM_MOD_HOOK(demoManSkip, starterObj, demoTask);
    ::manager::GetScriptLayoutClass(static_cast<uint8_t*>(starterObj));  // 401d5004
    ::gamecore::SkipCutDemoCameraOrient(static_cast<char*>(demoTask));   // 401d500c, a0 = s0 = a1
    ::gamecore::CancelCaptionSubThreadAll();                             // 401d5014
}

// Exact port of setScrDemoMangerFinishCallback (RETAIL GAMECORE 0x40221CD0):
// UPGRADED: mods -- setScrDemoMangerFinishCallback is hookable
inline void setScrDemoMangerFinishCallback(uint32_t funcPtr, uint32_t param) {
    AOM_MOD_HOOK(setScrDemoMangerFinishCallback, funcPtr, param);
    scrDemoManagerFinishFunc() = funcPtr;
    scrDemoManagerFinishParam() = param;
}

void bgmStop(void* bgmStreamPtr, int32_t* callback, float fadeTime);

// Exact port of eventBgmAllClose (RETAIL GAMECORE 0x40221D18)
// UPGRADED: mods -- eventBgmAllClose is hookable
inline void eventBgmAllClose() {
    AOM_MOD_HOOK(eventBgmAllClose);
    using ::kernel::ps2mem::ps2ptr;
    ScrEventDemoManager* rec = eventDemoSlots();
    for (int i = 1; i >= 0; --i, ++rec) {
        if (rec->scriptObj != 0 && rec->bgmStopped == 0) {
            bgmStop(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<uint32_t>(rec->bgmWork))), nullptr,
                    5.0f);
            rec->bgmStopped = 1;
        }
    }
}

// Exact port of pauseEventDemoManger (RETAIL GAMECORE 0x40221CE8):
// UPGRADED: mods -- pauseEventDemoManger is hookable
inline void pauseEventDemoManger(int enable) {
    AOM_MOD_HOOK(pauseEventDemoManger, enable);
    int32_t* const count = &eventDemoManagerCount();
    if (enable == 1) {
        ++*count;
    } else {
        --*count;
    }
}

}  // namespace gamecore

#include "../boss/worm.h"

#include "../boss/evis.h"
// === end transitional wrapper ===
