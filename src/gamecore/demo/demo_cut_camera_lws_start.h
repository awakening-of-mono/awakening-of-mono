#pragma once
#include "../../debug/debug_hooks_backend.h"

#include "demo_common.h"
#include "demo_motion_data_struct.h"
#include "../../manager/camera/s_camera_lws_animation_param_struct.h"

namespace manager {
inline int32_t end_camera_lws_animation(int32_t slot);
}

namespace gamecore {

inline int32_t DisplayCaptionTableChild(uint32_t captionTableRef, void* parent,
                                        uint32_t priority);  // ui/display_caption.h

// Exact port of aom_co_demoOrientBuildHelper (RETAIL GAMECORE 0x40110B08)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40110170 -- motion ref at +4 and the quat at +0xBC of the
// camera resource; the caption table spawns through DisplayCaptionTableChild under the caller's sub-thread
// UPGRADED: mods -- aom_co_demoOrientBuildHelper is hookable
inline int32_t aom_co_demoOrientBuildHelper(int32_t cursor, int32_t cutRecord, int32_t work, int32_t subThread) {
    AOM_MOD_HOOK(aom_co_demoOrientBuildHelper, cursor, cutRecord, work, subThread);
    using ::kernel::ps2mem::ps2ptr;
    const int32_t s3 = cursor;     // a0
    const int32_t s2 = cutRecord;  // a1
    const int32_t s4 = subThread;  // a3

    const uint32_t undef = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
    int32_t motionData = 0;
    {
        const uint32_t ref =
            static_cast<uint32_t>(s2) + static_cast<uint32_t>(offsetof(SDemoMotionData, cameraMotionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            motionData = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                              tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
    }

    const int32_t cutFrames = ::manager::GetMotionResourceFrames(
        motionData + static_cast<int32_t>(offsetof(::manager::SCameraLwsAnimationParam, animResource)));

    const uint32_t workVec = static_cast<uint32_t>(work) + 0x10u;
    ps2ptr<::manager::SCameraLwsAnimationParam>(static_cast<uint32_t>(motionData))->refPosX =
        *ps2ptr<float>(workVec + 0u);
    ps2ptr<::manager::SCameraLwsAnimationParam>(static_cast<uint32_t>(motionData))->refPosY =
        *ps2ptr<float>(workVec + 4u);
    ps2ptr<::manager::SCameraLwsAnimationParam>(static_cast<uint32_t>(motionData))->refPosZ =
        *ps2ptr<float>(workVec + 8u);

    const int32_t lwsHandle = *ps2ptr<int32_t>(static_cast<uint32_t>(s3));
    if (lwsHandle >= 0) {
        ::manager::end_camera_lws_animation(lwsHandle);
        *ps2ptr<int32_t>(static_cast<uint32_t>(s3)) = -1;
    }

    // The resolved table only gates the spawn; the reference cell s2+8 itself is passed.
    {
        const uint32_t ref =
            static_cast<uint32_t>(s2) + static_cast<uint32_t>(offsetof(SDemoMotionData, captionTableRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        uint32_t table = 0;
        if (base != 0 && base != undef)
            table = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        if (table != 0) {
            DisplayCaptionTableChild(ref, reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(s4))),
                                     2);
        }
    }

    int32_t effectParam = 0;
    {
        const uint32_t ref =
            static_cast<uint32_t>(s2) + static_cast<uint32_t>(offsetof(SDemoMotionData, demoEffectRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            effectParam = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
    }
    ::manager::fsEffectManagerSetDemoParam(effectParam);  // 0x4011032c

    // boot_camera_lws_animation (MANAGER 0x402DA680): a1 is the DATA import
    // InitialGeometryPointer (true cell 0x40310B00), a2/a3/t0 = 0, f12 = 0.0.
    *ps2ptr<int32_t>(static_cast<uint32_t>(s3)) = ::manager::boot_camera_lws_animation(
        0.0f, motionData, cell::manager::InitialGeometryPointer, 0, 0, 0);  // 0x40110354

    // ---- THE 2nd WRITER PATH: per-cut callback fire loop (0x40110358..0x40110378) ----
    // s0 = s2+0x10; iterate 2 entries {float@+0, fnptr@+4} (s1=1 downto s2=-1, s0+=8):
    //   if (*(entry+4) != 0) jalr *(entry+4) with f12 = *(entry+0).
    {
        int32_t entry = s2 + static_cast<int32_t>(offsetof(SDemoMotionData, cutTriggers));  // addiu s0,s2,16
        for (int i = 1; i >= 0; --i) {                                        // s1=1 .. s2(-1): runs i=1, i=0
            int32_t cb =
                static_cast<int32_t>(ps2ptr<DemoCutTrigger>(static_cast<uint32_t>(entry))->callback);  // lw v0,4(s0)
            if (cb != 0) {
                // 0x4011036c: jalr v0: cbPC from the cut record, f12 = *(node+0), no GPR argument.
                std::fprintf(stderr,
                             "[cam-orient-fire] node+0x24 CALLBACK PC=0x%08x node=0x%08x "
                             "trig(node+0x20)=0x%08x fired(node+0x28)=0x%08x\n",
                             static_cast<uint32_t>(cb), static_cast<uint32_t>(entry),
                             *ps2ptr<uint32_t>(static_cast<uint32_t>(entry)),
                             *ps2ptr<uint32_t>(static_cast<uint32_t>(entry + 8)));
                const float trigTime = ps2ptr<DemoCutTrigger>(static_cast<uint32_t>(entry))->time;
                ::aom::dbg::fadeTraceFire(static_cast<uint32_t>(cb), trigTime, "orient");
                aomcc_demo_cutCallback(static_cast<uint32_t>(cb), trigTime);
            }
            entry += static_cast<int32_t>(sizeof(DemoCutTrigger));  // addiu s0,s0,8
        }
    }

    // 0x40110380: return s5 (the frame-count).
    return cutFrames;
}

}  // namespace gamecore
