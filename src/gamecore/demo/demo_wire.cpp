#include "../../manager/geometry/geometry_pointer_struct.h"
#include "../gamecore_cells_scalar.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../debug/debug_hooks_backend.h"
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem (the 1:1 reserved windows).
#include "../../kernel/render/ios_gs.h"      // kernel::platform::set_nowloadingflag (inline, defined here)
#include "../../kernel/math/ios_math.h"      // kernel::iosGetSinf / iosGetCosf (inline, defined here)

namespace manager {

::manager::LayoutClass* GetLayoutClass(uint8_t* obj);

}  // namespace manager

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include "demo_motion_data_struct.h"
#include "demo_sequence_data_struct.h"
#include "../../manager/camera/s_camera_lws_animation_param_struct.h"
#include "../../manager/motion/anim_obj_def_struct.h"

namespace manager {
void* getAnimObjResource(std::uint32_t* chainPtr);
}  // 0x40238418

namespace gamecore {

extern std::int32_t DldSysUndefSymbol;

// Exact port of averagePackedInt16Values (RETAIL GAMECORE 0x401D46D8), unnamed FUN_401b6e48
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B6E48 -- also stores the entry count through a1
// UPGRADED: mods -- averagePackedInt16Values is hookable
float averagePackedInt16Values(std::uintptr_t sequenceData, std::int32_t* countOut) {
    AOM_MOD_HOOK(averagePackedInt16Values, sequenceData, countOut);
    using ::kernel::ps2mem::ps2ptr;
    const std::int32_t kNullSentinel = DldSysUndefSymbol;
    const std::uint32_t list =
        static_cast<std::uint32_t>(sequenceData) +
        static_cast<std::uint32_t>(offsetof(::gamecore::SDemoSequenceData, motionListRef));  // 401b6e4c
    float total = 0.0f;
    std::uint32_t count = 0;
    std::uint32_t owner = 0;
    {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(list);
        owner = tag.back() != 0 ? *ps2ptr<std::uint32_t>(list - tag.back()) : 0u;
        if (owner != 0 && owner != static_cast<std::uint32_t>(kNullSentinel))
            count = ps2ptr<::kernel::SheetHeader>(owner)->count;  // 401b6eac
    }
    std::uint32_t item = 0;
    {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(list);  // 401b6eb4
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(list - tag.back()) : 0u;
        if (base != 0 && base != static_cast<std::uint32_t>(kNullSentinel))
            item = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                   tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const bool dbg = AOM_DBG_ON(DiagDemoscene);
    if (dbg)
        std::fprintf(stderr, "[demo-dur] param=0x%08x packed@+4=0x%08x owner=0x%08x count=%d\n",
                     static_cast<std::uint32_t>(sequenceData), *ps2ptr<std::uint32_t>(list), owner,
                     static_cast<std::int32_t>(count));
    *countOut = static_cast<std::int32_t>(count);
    std::int32_t remaining = static_cast<std::int32_t>(count) - 1;
    if (count != 0) {
        do {
            const std::uint32_t ref =
                item + static_cast<std::uint32_t>(offsetof(::gamecore::SDemoMotionData, cameraMotionRef));  // 401b6f30
            item += sizeof(::gamecore::SDemoMotionData);
            const ::kernel::ps2mem::BackRef<void> raw = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            std::uint32_t resolved = 0;
            {
                const std::uint32_t base = raw.back() != 0 ? *ps2ptr<std::uint32_t>(ref - raw.back()) : 0u;
                if (base != 0 && base != static_cast<std::uint32_t>(kNullSentinel))
                    resolved = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                               raw.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            remaining = remaining - 1;
            std::uintptr_t valuePtr =
                reinterpret_cast<std::uintptr_t>(::manager::getAnimObjResource(ps2ptr<std::uint32_t>(
                    resolved + static_cast<std::uint32_t>(
                                   offsetof(::manager::SCameraLwsAnimationParam, animObjDefRef)))));  // 401b6f84
            total += static_cast<float>(reinterpret_cast<const ::manager::AnimObjResource*>(valuePtr)->frameCount);
        } while (remaining != -1);
    }
    return total * 0.03333333f;
}

}  // namespace gamecore

namespace gamecore {

// Exact port of opflowOp1End (PREVIEW GAMECORE 0x4011A8E0): *(0x402097A8) |= 0x0011  (bit0 OP1-end + bit4 title-demo-start).
// UPGRADED: mods -- opflowOp1End is hookable
void opflowOp1End() {
    AOM_MOD_HOOK(opflowOp1End);
    std::uint32_t* f = &opFlag();
    *f |= 0x0011u;
}

// Exact port of opflowSetDemoFrame (PREVIEW GAMECORE 0x4011A970): *(float*)(sect11 + 0x49F4) = f12 / 30.0 (the demo settle float).
// UPGRADED: mods -- opflowSetDemoFrame is hookable
void opflowSetDemoFrame(float demoFrame) {
    AOM_MOD_HOOK(opflowSetDemoFrame, demoFrame);
    opflowDemoTime() = demoFrame / 30.0f;
}

// Exact port of setNowLoadingMessageDisplayFlag (RETAIL GAMECORE 0x40162A68)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015BA20 -- a tail call to KERNEL set_nowloadingflag; the preview cell is nowLoadingScript's layer state in retail
// UPGRADED: mods -- setNowLoadingMessageDisplayFlag is hookable
void setNowLoadingMessageDisplayFlag(int flag) {
    AOM_MOD_HOOK(setNowLoadingMessageDisplayFlag, flag);
    ::kernel::platform::set_nowloadingflag(flag);
}

// ----------------------------------------------------------------------------
// TITLE-demo opflow leaves (demo_title / endDemoSequence).  0x402097A8 = the opflow event bits.
// Exact port of opflowChkTitleDemoStart (PREVIEW GAMECORE 0x4011A940): (read >> 4) & 1 (bit4 title-demo-start).
// UPGRADED: mods -- opflowChkTitleDemoStart is hookable
int opflowChkTitleDemoStart() {
    AOM_MOD_HOOK(opflowChkTitleDemoStart);
    std::uint32_t flags = opFlag();
    return static_cast<int>((flags >> 4) & 1u);
}

// Exact port of opflowChkAbort (PREVIEW GAMECORE 0x4011A990): read the ADVERTISE selector and return (selector != 0).  The SAME
// UPGRADED: mods -- opflowChkAbort is hookable
int opflowChkAbort() {
    AOM_MOD_HOOK(opflowChkAbort);
    std::uint32_t sel = reinterpret_cast<std::uint32_t&>(opflowSelector());
    return sel != 0u ? 1 : 0;
}

// Exact port of opflowChkLoadStart (RETAIL GAMECORE 0x4011DCD0)
// UPGRADED: mods -- opflowChkLoadStart is hookable
int opflowChkLoadStart() {
    AOM_MOD_HOOK(opflowChkLoadStart);
    return opflowSelector();
}

// Exact port of opflowTitleDmoeEnd (PREVIEW GAMECORE 0x4011A958): *(0x402097A8) |= 0x0020 (bit5 title-demo-end).
// UPGRADED: mods -- opflowTitleDmoeEnd is hookable
void opflowTitleDmoeEnd() {
    AOM_MOD_HOOK(opflowTitleDmoeEnd);
    std::uint32_t* f = &opFlag();
    *f |= 0x0020u;
}

}  // namespace gamecore
