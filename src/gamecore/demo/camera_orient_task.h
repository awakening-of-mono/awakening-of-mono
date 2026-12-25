#pragma once
#include "../../manager/effects/fs_effect_manager.h"  // manager::fsEffectManagerSetDemoParam (0x4020D1D0)

#include "demo_common.h"
#include "demo_camera_orient_work_struct.h"
#include "demo_motion_data_struct.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../../kernel/platform/platform_backend.h"
#include "../../debug/debug_hooks_backend.h"

namespace kernel {
// Kernel — the two-way list iteration + per-item delete (int32_t PS2-handle ABI).
int32_t isysGroupForFirst(int32_t groupId);        // 0x40019690
int32_t isysGroupForNext(int32_t prevObjPtr);      // 0x40019C50
void isysGroupForExit(int32_t objPtr);             // 0x40019D38
inline void isysRequestDeleteObj(int32_t objPtr);  // 0x40019AC8
}  // namespace kernel

namespace manager {
// The demo-orient consumers.
int32_t SetDemoMotionOrientInfo(int32_t* out, int32_t geoHandle, const int32_t* geoData);  // 0x40269d70
uint8_t* GetDemoOrientNext(uint8_t* iter);                                                 // 0x40269c80
// Cut motion frame-count.
int32_t GetMotionResourceFrames(int32_t motionPtr);  // 0x40237528
void SetCharacterObjDemoCutFinishFlag(int obj, int flag);
inline void SetLwoDemoOrientManagerObjCutFinishFlag(int objPtr, int flag);  // 0x40277050
inline void SetScriptObjDeleteCallBackFunc(uint8_t* scriptObj, uint32_t func, uint32_t data);
}  // namespace manager

namespace gamecore {
int32_t IsForwardTime__DemoMan(float time, const char* demoWork);  // 0x401B76C0
int32_t ForwardTime__DemoMan(float newTime, char* demoWork);       // 0x401B7718
// scrRun (0x40187200, cooperative yield) is already declared+defined earlier in
// the link_bridges.h TU (scr_condition.h); called below.
}  // namespace gamecore

// PS2-address -> host-function bridge for a cut callback (link_bridges.h).
extern "C" int aomcc_demo_cutCallback(uint32_t fnAddr, float f12);

namespace manager {
inline int32_t end_camera_lws_animation(int32_t slot);
}
namespace kernel::platform {
inline bool& lodCrossfadeOn();
inline void lodXfadeCutNow();
}  // namespace kernel::platform

namespace gamecore {

// boot_camera_lws_animation (MANAGER 0x402DA680); the inline definition is camera_lws_animation.h.
// Declared at ::manager scope, so the enclosing gamecore namespace is closed around it.
}  // namespace gamecore (temporarily closed)
namespace manager {
int32_t boot_camera_lws_animation(float startFrame, int32_t resObj, int32_t geoSrc, int32_t cbPC, int32_t cbArg,
                                  int32_t cbX);
}  // 0x402DA680
namespace gamecore {  // reopened
// Exact port of DisplayCaptionTable (RETAIL GAMECORE 0x40111DC0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40111260 -- a1 is the priority word of a 28-byte node on the caption list
// UPGRADED: mods -- DisplayCaptionTable is hookable
// a0 is the packed caption-table REFERENCE cell, not the table: the task resolves it.
inline int DisplayCaptionTable(uint32_t captionTableRef, uint32_t priority) {
    AOM_MOD_HOOK(DisplayCaptionTable, captionTableRef, priority);
    uint32_t* node = static_cast<uint32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 28, 16));
    const uint32_t nodeAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node));
    node[4] = 25;
    node[0] = captionTableRef;
    node[3] = priority;
    node[1] = 0;
    node[2] = 0;
    node[5] = 0;
    uint32_t* const listHead = &captionListHead();
    uint32_t* const captionCount = &::captionCount();
    node[6] = *listHead;
    *listHead = nodeAddr;
    *captionCount = *captionCount + 1;
    const int obj = gcCreateScriptObj(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::st_dispcaptiontable)),
        node, static_cast<int>(::kernel::rootPtn), 0x1000, 0, 10,
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStDispcaptiontable)));
    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::deleteCaptionNode), nodeAddr);
    return obj;
}

}  // namespace gamecore

#include "demo_cut_camera_lws_start.h"

namespace gamecore {

// Exact port of aom_cameraOrientTask (RETAIL GAMECORE 0x40110D30)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401103A8 -- the clock is the VBlank time scaled by the speed at work+0x44
// (gcGlobalVar+0x180/+0x190 are written from it); members other than characters and LWS managers are not deleted
// UPGRADED: lod_crossfade -- a demo's next cut lets the scenery it brings change at once
// UPGRADED: mods -- aom_cameraOrientTask is hookable
inline void aom_cameraOrientTask(int32_t work) {
    AOM_MOD_HOOK(aom_cameraOrientTask, work);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t w = static_cast<uint32_t>(work);
    ::gamecore::DemoCameraOrientWork* const ow = ps2ptr<::gamecore::DemoCameraOrientWork>(w);
    const uint32_t undef = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
    auto decode = [undef](uint32_t ref) -> int32_t {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base == 0 || base == undef)
            return 0;
        return static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
    };
    // The three equal sect-8 doubles 0x4022EF60 / 0x4022EF68 / 0x4022EF70.
    constexpr double kRate = 0x1.f63bfd35b60f5p-1;

    if (AOM_DBG_ON(Headless))
        AOM_DBG_ERR("[cam-orient-enter] camera-orient task RESUMED work=0x%08x orientRef(work+0x24)=0x%08x "
                    "ctx(work+0x28)=0x%08x\n",
                    w, ow->motoriRec, ow->scriptObj);

    const int32_t subThread = static_cast<int32_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread()));
    // sp+0x00..0x1F: the orient iterator SetDemoMotionOrientInfo fills and GetDemoOrientNext advances
    // (a PS2 block: the MANAGER side keeps PS2 words in it). sp+0x20: the VBlank record.
    int32_t* outBuf = static_cast<int32_t*>(::kernel::ps2mem::mallocAlign(0, 0x20, 0x10));
    if (outBuf == nullptr)
        return;
    for (int i = 0; i < 8; ++i)
        outBuf[i] = 0;
    std::uint32_t rec[2];
    float f20 = 0.0f;
    const int32_t orientInfo = ::manager::SetDemoMotionOrientInfo(outBuf, ow->motoriRec, ow->quat);
    ::kernel::setVIntrBaseTime(rec);
    if (orientInfo == 0) {
        if (AOM_DBG_ON(Headless))
            AOM_DBG_ERR("[cam-orient-enter] SetDemoMotionOrientInfo returned 0 -> task EXITS before the cut loop\n");
        return;
    }
    if (AOM_DBG_ON(Headless))
        AOM_DBG_ERR("[cam-orient-enter] SetDemoMotionOrientInfo OK v1=0x%08x -> entering cut loop\n",
                    static_cast<uint32_t>(orientInfo));

    const uint32_t slotCell = w + offsetof(::gamecore::DemoCameraOrientWork, lwsSlot);
    int32_t cut = decode(static_cast<uint32_t>(orientInfo));
    ps2ptr<::gamecore::SDemoMotionData>(static_cast<uint32_t>(cut))->cutCallbackFired = 0;
    float cutFrames =
        static_cast<float>(aom_co_demoOrientBuildHelper(static_cast<int32_t>(slotCell), cut, work, subThread));
    ow->cutCount = 0;
    float cutStart = 0.0f;
    const float f25 = cutStart;
    float cutEnd = cutFrames + cutStart;

    for (;;) {
        const float speed = ow->speed;
        if (gcGlobal()->pauseGame != 0) {  // paused: hold the clock at the previous pass
            ::kernel::addVIntrTime(rec, static_cast<float>(static_cast<double>(f20) *
                                                           (1.0 / (static_cast<double>(speed) * kRate * 30.0))));
        }
        float clock = static_cast<float>(static_cast<double>(::kernel::getVIntrDiffTime(rec)) *
                                         (static_cast<double>(speed) * kRate * 30.0));
        if (gcGlobal()->pauseGame == 0) {
            const float delta = (clock - f20) / 30.0f;
            gcGlobal()->gameDelta = delta;
            gcGlobal()->animeDelta = delta;
        }
        bool skipped = false;
        f20 = cutEnd * 0x1.11111p-5f;  // 0x3D088888
        if (ow->forwardPending != 0) {
            char* const demoWork = reinterpret_cast<char*>(static_cast<uintptr_t>(ow->demoWork));
            if (IsForwardTime__DemoMan(f20, demoWork) != 0) {
                skipped = true;
                ForwardTime__DemoMan(f20, demoWork);
                ow->forwardPending = 0;
            }
        }
        ::aom::dbg::fadeTraceCut(clock, cutEnd, ow->cutCount);

        const int32_t table = decode(static_cast<uint32_t>(outBuf[5]));
        ::aom::dbg::orientCutNumberPublish(table, undef);
        ::gamecore::SDemoMotionData* const md = ps2ptr<::gamecore::SDemoMotionData>(static_cast<uint32_t>(table));
        const uint32_t node = static_cast<uint32_t>(table) + offsetof(::gamecore::SDemoMotionData, cutCallbackTime);
        auto fire = [md, node]() {
            if (md->cutCallbackFired != 0)
                return;
            const uint32_t cb = md->cutCallback;
            if (cb == 0)
                return;
            const float trig = md->cutCallbackTime;
            std::fprintf(stderr,
                         "[cam-orient-fire] node+0x24 CALLBACK PC=0x%08x node=0x%08x trig(node+0x20)=0x%08x "
                         "fired(node+0x28)=0x%08x\n",
                         cb, node, reinterpret_cast<const uint32_t&>(md->cutCallbackTime),
                         static_cast<uint32_t>(md->cutCallbackFired));
            ::aom::dbg::fadeTraceFire(cb, trig, "orient");
            aomcc_demo_cutCallback(cb, trig);
            md->cutCallbackFired = 1;  // 0x40111058: only after the call
        };
        const float inCut = clock - cutStart;
        const bool started = inCut < f25 || (cutFrames - md->cutCallbackTime * 30.0f) < inCut;
        if (AOM_DBG_ON(Headless)) {
            static int s_ww = 0;
            if (++s_ww <= 80 || (s_ww % 256) == 0)
                AOM_DBG_ERR("[cam-orient-ww] frame f21=%.3f f22=%.3f f23=%.3f frameDelta=%.6f trigReached=%d "
                            "cutNode(s0)=0x%08x cb(node+0x24)=0x%08x fired(node+0x28)=0x%08x out[5]=0x%08x "
                            "w30=0x%08x s2=%d\n",
                            clock, cutEnd, cutFrames, gcGlobal()->gameDelta, static_cast<int>(started), node,
                            md->cutCallback, static_cast<uint32_t>(md->cutCallbackFired),
                            static_cast<uint32_t>(outBuf[5]), ow->forwardPending, skipped);
        }
        if (started)
            fire();
        ::aom::dbg::orientCutPublish(outBuf, ::gamecore::DldSysUndefSymbol);

        uint32_t effectRef = static_cast<uint32_t>(table) + offsetof(::gamecore::SDemoMotionData, demoEffectRef);
        if (cutEnd <= clock || skipped) {
            fire();
            const int32_t next = static_cast<int32_t>(
                reinterpret_cast<uintptr_t>(::manager::GetDemoOrientNext(reinterpret_cast<uint8_t*>(outBuf))));
            if (::kernel::platform::lodCrossfadeOn())
                ::kernel::platform::lodXfadeCutNow();
            if (AOM_DBG_ON(Headless)) {
                static int s_adv = 0;
                if ((s_adv++ % 64) == 0)
                    AOM_DBG_ERR("[cam-orient-adv] GetDemoOrientNext: iter=0x%08x next=0x%08x\n",
                                static_cast<uint32_t>(outBuf[5]), static_cast<uint32_t>(next));
            }
            if (next == 0) {
                ::manager::end_camera_lws_animation(*ps2ptr<int32_t>(slotCell));
                *ps2ptr<int32_t>(slotCell) = -1;
                ow->finished = 1;
                if (AOM_DBG_ON(Headless))
                    AOM_DBG_ERR("[cam-orient-exhaust] OP1 cut sequence EXHAUSTED -> work+0x38=1 (work=0x%08x "
                                "cutCount=%d)\n",
                                w, ow->cutCount);
                for (;;) {  // 0x401110E0: the effect parameter is re-applied every pass until the task is deleted
                    ::manager::fsEffectManagerSetDemoParam(
                        decode(static_cast<uint32_t>(table) + offsetof(::gamecore::SDemoMotionData, demoEffectRef)));
                    ::gamecore::scrRun();
                }
            }
            // The host isysGroupFor* walk returns the member object (the binary's `lw s1,0(s0)`).
            int32_t last = 0;
            for (int32_t obj = ::kernel::isysGroupForFirst(work); obj != 0; obj = ::kernel::isysGroupForNext(obj)) {
                last = obj;
                const uint8_t type = ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->type;
                if (type == ::kernel::kScriptCharObj)
                    ::manager::SetCharacterObjDemoCutFinishFlag(obj, 1);
                else if (type == ::kernel::kLwsDemoOrientManagerObj)
                    ::manager::SetLwoDemoOrientManagerObjCutFinishFlag(obj, 1);
            }
            if (last != 0)
                ::kernel::isysGroupForExit(last);
            cutStart = cutEnd;
            if (skipped) {
                clock = cutEnd;
                ::kernel::addVIntrTime(rec, static_cast<float>(static_cast<double>(cutEnd) *
                                                               (1.0 / (static_cast<double>(speed) * kRate * 30.0))));
            }
            cut = decode(static_cast<uint32_t>(next));
            ps2ptr<::gamecore::SDemoMotionData>(static_cast<uint32_t>(cut))->cutCallbackFired = 0;
            cutFrames =
                static_cast<float>(aom_co_demoOrientBuildHelper(static_cast<int32_t>(slotCell), cut, work, subThread));
            ow->cutCount = ow->cutCount + 1;
            cutEnd = cutEnd + cutFrames;
            effectRef = static_cast<uint32_t>(cut) + offsetof(::gamecore::SDemoMotionData, demoEffectRef);
        }
        ::manager::fsEffectManagerSetDemoParam(decode(effectRef));
        f20 = clock;
        ow->clock = f20;
        ::gamecore::scrRun();
    }
}

}  // namespace gamecore
