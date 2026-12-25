#pragma once
#include "../../manager/camera/s_camera_lws_animation_param_struct.h"
#include "../camera/lws_anime_mode_base_struct.h"
#include "../demo/demo_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/isys/sheet_header_struct.h"
#include "adpcm_orient_struct.h"
#include "bgm_channel_struct.h"

namespace manager {
void scriptIntrSignal(std::uint32_t signalRec);
}

namespace gamecore {

extern int32_t bgmStandbyWithPriority(int32_t entry, int32_t a1, int32_t a2, int32_t a3, int32_t cb0, int32_t cb1,
                                      float vol);

// Exact port of bgmDemoPackagePreload (RETAIL GAMECORE 0x4012F968)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012B9D8 -- 0x50-byte records, the demoNormalHook next-voice hook
// UPGRADED: mods -- bgmDemoPackagePreload is hookable
inline uint32_t bgmDemoPackagePreload(int scriptCtx) {
    AOM_MOD_HOOK(bgmDemoPackagePreload, scriptCtx);
    const uint32_t ctxField = static_cast<uint32_t>(scriptCtx) + 4u;
    int count = 0;
    {
        const ::kernel::ps2mem::BackRef<void> tag =
            *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ctxField);
        const int base = tag.back() == 0 ? 0 : *::kernel::ps2mem::ps2ptr<int>(ctxField - tag.back());
        if (base != 0 && base != g_nullSentinel)
            count =
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(base))->count);
    }
    uint32_t entries = 0;
    {
        const ::kernel::ps2mem::BackRef<void> tag =
            *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ctxField);
        const int base = tag.back() == 0 ? 0 : *::kernel::ps2mem::ps2ptr<int>(ctxField - tag.back());
        if (base != 0 && base != g_nullSentinel)
            entries =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(base))->dataAdrs +
                tag.index() *
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(base))->type->recordSize;
    }
    bool allAllocated = true;
    uint32_t cursor = entries;
    for (int left = count; left > 0; --left, cursor += sizeof(AdpcmOrient)) {
        if (::kernel::ps2mem::ps2ptr<AdpcmOrient>(cursor)->channel == 0) {
            bgmStandbyWithPriority(
                static_cast<int32_t>(cursor), 5, 1, 0,
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoNormalHook),
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::nopBgmCallback), 100.0f);
            allAllocated = false;
        }
    }
    if (!allAllocated)
        return 0;
    cursor = entries;
    for (int i = 0; i < count; ++i, cursor += sizeof(AdpcmOrient)) {
        if (::kernel::ps2mem::ps2ptr<BgmChannel>(::kernel::ps2mem::ps2ptr<AdpcmOrient>(cursor)->channel)->state !=
            ::gamecore::kBgmChannelStandbyHold)
            return 0;
    }
    return 1;
}

extern "C" void aomcc_bgm_execSlotHook(std::uint32_t ps2CodeWord, std::int32_t slot);  // link_bridges.h

// Exact port of bgmPlayerDemoEndTypeAllClose (RETAIL GAMECORE 0x401304C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012C4F8 -- 0x40-byte channels, the 0x50-byte record's end type at +0x34
// UPGRADED: mods -- bgmPlayerDemoEndTypeAllClose is hookable
inline void bgmPlayerDemoEndTypeAllClose() {
    AOM_MOD_HOOK(bgmPlayerDemoEndTypeAllClose);
    using ::kernel::ps2mem::ps2ptr;
    BgmChannel* chan = bgmChannels();
    for (uint32_t n = 0; n < 3; ++n, ++chan) {
        const int32_t state = chan->state;
        if (state == ::gamecore::kBgmChannelFree)
            continue;
        const uint32_t attr = chan->attr;
        if (ps2ptr<AdpcmOrient>(attr)->endType != ::gamecore::kAdpcmEndFirstLoop)
            continue;
        chan->fadeTime = ps2ptr<AdpcmOrient>(attr)->endFadeTime;
        if (static_cast<uint32_t>(state - ::gamecore::kBgmChannelStop) >= 2u) {
            ps2ptr<AdpcmOrient>(attr)->retryFlags &= ~3u;
            chan->state = ::gamecore::kBgmChannelStop;
            ps2ptr<AdpcmOrient>(chan->attr)->channel = 0;
        }
        const uint32_t cb = chan->callback;
        if (cb != 0)
            aomcc_bgm_execSlotHook(cb, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(chan)));
    }
}

// Exact port of bgmDemoPackagePlay (RETAIL GAMECORE 0x40130748)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012C670 -- 0x50-byte records, the channel at +0x40
// UPGRADED: mods -- bgmDemoPackagePlay is hookable
inline void bgmDemoPackagePlay(int scriptCtx) {
    AOM_MOD_HOOK(bgmDemoPackagePlay, scriptCtx);
    const uint32_t ctxField = static_cast<uint32_t>(scriptCtx) + 4u;
    int count = 0;
    {
        const ::kernel::ps2mem::BackRef<void> tag =
            *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ctxField);
        const int base = tag.back() == 0 ? 0 : *::kernel::ps2mem::ps2ptr<int>(ctxField - tag.back());
        if (base != 0 && base != g_nullSentinel)
            count =
                static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(base))->count);
    }
    uint32_t entries = 0;
    {
        const ::kernel::ps2mem::BackRef<void> tag =
            *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ctxField);
        const int base = tag.back() == 0 ? 0 : *::kernel::ps2mem::ps2ptr<int>(ctxField - tag.back());
        if (base != 0 && base != g_nullSentinel)
            entries =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(base))->dataAdrs +
                tag.index() *
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(base))->type->recordSize;
    }
    uint32_t cursor = entries;
    for (int i = count; i > 0; --i, cursor += sizeof(AdpcmOrient))
        ::kernel::ps2mem::ps2ptr<BgmChannel>(::kernel::ps2mem::ps2ptr<AdpcmOrient>(cursor)->channel)->standbyHold = 0;
}

// Exact port of bgmDemoPackageTick (RETAIL GAMECORE 0x401EDEE8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CFF50 -- the LWS animation param's segment list is at +0x14
// UPGRADED: mods -- bgmDemoPackageTick is hookable

inline void bgmDemoPackageTick(int32_t* workStruct, int32_t mode) {
    AOM_MOD_HOOK(bgmDemoPackageTick, workStruct, mode);
    // workStruct+0x88 = pending flag (offset 0x88/4 = word 34)
    // workStruct+0x90 = enable flag (offset 0x90/4 = word 36)
    ::gamecore::LwsAnimeModeBase* const modeBase = reinterpret_cast<::gamecore::LwsAnimeModeBase*>(workStruct);
    int32_t* pendingPtr = &modeBase->bgmDemoPending;
    int32_t* enablePtr = reinterpret_cast<int32_t*>(&modeBase->lwsAnimation);

    // If mode == 1: set pending flag
    if (mode == 1) {
        *pendingPtr = 1;
    }

    // If enable is 0: clear pending
    if (*enablePtr == 0) {
        *pendingPtr = 0;
    }

    // If pending is 1: do the work
    if (*pendingPtr == 1) {
        int32_t ctx =
            ::manager::get_camera_lws_animation_param(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(*enablePtr)));

        int32_t package = ::manager::GAMEUTIL_get_segment_num_and_data(
            0, reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(ctx)) +
                                                 offsetof(::manager::SCameraLwsAnimationParam, bgmPackageList)));

        if (package == 0) {
            // No package: clear pending
            *pendingPtr = 0;
        } else {
            // Preload the package
            uint32_t preloadResult = bgmDemoPackagePreload(package);

            if (preloadResult == 1) {
                // Ready: play and clear pending
                bgmDemoPackagePlay(package);
                *pendingPtr = 0;

                if (mode == 0) {
                    ::manager::scriptIntrSignal(::kernel::xff_import::rd32(
                        ::kernel::xff_import::resolveImport("ScrIntrDef_DEMO_CONTINUE")));  // 401cfff0 j
                }
            } else if (mode == 1) {
                ::manager::scriptIntrSignal(::kernel::xff_import::rd32(
                    ::kernel::xff_import::resolveImport("ScrIntrDef_DEMO_PAUSE")));  // 401d0018 j
            }
        }
    }
}

}  // namespace gamecore
