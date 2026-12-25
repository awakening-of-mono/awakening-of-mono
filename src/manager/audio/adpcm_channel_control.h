#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>
#include "adpcm_channel_struct.h"

namespace manager {}
namespace kernel {
inline void iosJumpRecoverPoint(const char* fmt, ...);
}
namespace manager {

extern int DldSysUndefSymbol;

// Exact port of _adpcmOpenReq (RETAIL MANAGER 0x402DDE10)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402CFBA8 -- the voice record is copied into the 0x560 pool record
// UPGRADED: mods -- _adpcmOpenReq is hookable
inline int32_t _adpcmOpenReq(int32_t voiceSetup, int32_t flags, int32_t hook, int32_t hookArg) {
    AOM_MOD_HOOK(_adpcmOpenReq, voiceSetup, flags, hook, hookArg);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t shFile = [] {  // &SH_AdpcmFileDEFAULT, 0 when it is the loader's undefined marker (xor / movz)
        uint32_t sh = 0;
        ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("SH_AdpcmFileDEFAULT"), sh);
        return sh == static_cast<uint32_t>(DldSysUndefSymbol) ? 0u : sh;
    }();
    const uint32_t voiceEntry =
        ps2ptr<::kernel::SheetHeader>(shFile)->dataAdrs +
        static_cast<uint32_t>(ps2ptr<AdpcmSeq>(static_cast<uint32_t>(voiceSetup))->fileIndices[0]) * 20u;
    for (int32_t i = 0; i < 3; ++i) {
        ::manager::AdpcmChannel* const p = &::adpcmChannels()[i];
        if (p->inUse != 0)
            continue;
        uint64_t& fl = p->flags;
        std::memcpy(&p->openRequest, ps2ptr<uint8_t>(static_cast<uint32_t>(voiceSetup)),
                    0x38);  // 402ddeb8..f24, ldl/ldr
        const int32_t work = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&p->adpcmWork));
        fl &= ~(::manager::kAdpcmFileSelMask << ::manager::kAdpcmFileSelShift);  // 402ddf28..54
        ::kernel::Sg2ExStAdpcmWorkClear(work, 59);                               // 402ddf50
        uint64_t f = fl;
        f = (f & ~(1ull << 32)) | (static_cast<uint64_t>(static_cast<uint32_t>(flags) & 1u) << 32);
        f = (f & ~(1ull << 33)) | (1ull << 35);
        f &= ~(1ull << 34) & ~(1ull << 36) & ~(1ull << 37) & ~(1ull << 38) & ~(1ull << 39);
        *reinterpret_cast<int32_t*>(&p->volumeStep) = 0;  // 402ddffc
        const float panZero = p->volumeStep;
        p->pitchPercent = 100.0f;
        fl = f;
        p->appliedScale = -1.0f;
        p->appliedPan = panZero;
        p->volume = 100.0f;
        p->volumeTarget = 100.0f;
        p->pitchStep = 100.0f;
        p->pitchTarget = 100.0f;
        p->pan = panZero;  // 402de058, the jal's delay slot
        const int32_t tick = ::kernel::soundGetTickProcCnt();
        const int32_t iopBuf = *reinterpret_cast<int32_t*>(&p->iopBuffer);
        fl &= ~(1ull << 40);
        p->tickProcCnt = tick;
        p->inUse = 1;
        p->readHook = hook;
        p->readHookArg = hookArg;
        p->pause = 0;
        p->adpcmFile = voiceEntry;
        p->readSector = 0;
        p->writePos = iopBuf;
        const int32_t r = ::kernel::Sg2ExStAdpcmOpen(
            work, static_cast<int32_t>(ps2ptr<::manager::AdpcmFile>(voiceEntry)->header.addr), iopBuf,
            adpcmBufferSize(), *reinterpret_cast<int32_t*>(&p->spuBuffer), 0x4000);  // 402de0bc
        if (r != 0)
            ::kernel::iosJumpRecoverPoint(
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errAdpcmOpenReq)),
                static_cast<uint32_t>(r));
        ::kernel::Sg2ExStAdpcmSetLsn(work, 0);
        ::kernel::Sg2ExStAdpcmSetUserParam(work, static_cast<int32_t>(reinterpret_cast<uintptr_t>(p)));
        ::kernel::Sg2ExStAdpcmPreLoad(work);
        return i;
    }
    return -1;
}

// Exact port of adpcmOpenChkComplete (RETAIL MANAGER 0x402DEA80)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D0468 -- no enable gate; open-complete is flag bit 36
// UPGRADED: mods -- adpcmOpenChkComplete is hookable
inline int32_t adpcmOpenChkComplete(int32_t channel) {
    AOM_MOD_HOOK(adpcmOpenChkComplete, channel);
    const uint64_t flags = ::adpcmChannels()[channel].flags;
    return static_cast<int32_t>((flags >> 36) & 1u);
}

// Exact port of adpcmCloseReq (RETAIL MANAGER 0x402DEB50)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D0518 -- no enable gate; 0x560 record
// UPGRADED: mods -- adpcmCloseReq is hookable
inline void adpcmCloseReq(int32_t channel, int32_t* callback) {
    AOM_MOD_HOOK(adpcmCloseReq, channel, callback);
    ::manager::AdpcmChannel* const entry = &::adpcmChannels()[channel];
    entry->closeDone = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(callback));
    if (callback != nullptr)
        *callback = 0;
    entry->flags |= 1ull << 37;
}

// Exact port of adpcmCloseFadeReq (RETAIL MANAGER 0x402DEB88)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D0570 -- no enable gate; 0x560 record
// UPGRADED: mods -- adpcmCloseFadeReq is hookable
// UNRECOVERABLE: the float's POSITION among the host parameters.  PS2 EABI draws GPR and FP
//   argument registers from independent pools, so (channel, callback, f12) is byte-identical to
//   any interleaving of the three.  CHOICE: keep fadeVol FIRST, where this signature already had
//   it.  Tie-breaker: it changes no existing declaration order, only the type.
inline void adpcmCloseFadeReq(float fadeVol, int32_t channel, int32_t* callback) {
    AOM_MOD_HOOK(adpcmCloseFadeReq, fadeVol, channel, callback);
    ::manager::AdpcmChannel* const entry = &::adpcmChannels()[channel];
    uint64_t& flags = entry->flags;
    entry->volumeStep = fadeVol;
    *reinterpret_cast<int32_t*>(&entry->volumeTarget) = 0;
    flags |= 1ull << 39;
    entry->closeDone = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(callback));
    if (callback != nullptr)
        *callback = 0;
    flags |= 1ull << 37;
}

// Exact port of adpcmSetVol (RETAIL MANAGER 0x402DEC50)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D0608 -- no enable gate; target +0x58, rate +0x50
// UPGRADED: mods -- adpcmSetVol is hookable
// UNRECOVERABLE: cross-pool argument ORDER.  a0 and f12/f13 come from independent PS2 EABI
// pools, so (int, float, float) and (float, float, int) are byte-identical PS2 code.  CHOICE:
// the channel index FIRST, the order the BGM tick's host call already uses.
inline void adpcmSetVol(int32_t channel, float target, float rate) {
    AOM_MOD_HOOK(adpcmSetVol, channel, target, rate);
    ::manager::AdpcmChannel* const entry = &::adpcmChannels()[channel];
    if (((entry->flags >> 39) & 1u) != 0)
        return;
    entry->volumeTarget = target;
    entry->volumeStep = rate;
}

// Exact port of adpcmCloseChkComplete (RETAIL MANAGER 0x402DEC10)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D05E8 -- no enable gate
// UPGRADED: mods -- adpcmCloseChkComplete is hookable
inline bool adpcmCloseChkComplete(int32_t param) {
    AOM_MOD_HOOK(adpcmCloseChkComplete, param);
    return (param ^ 1) == 0;
}

// Exact port of adpcmCloseFadeSetVol (RETAIL MANAGER 0x402DEBE0)
// UPGRADED: mods -- adpcmCloseFadeSetVol is hookable
inline void adpcmCloseFadeSetVol(int32_t index, float vol) {
    AOM_MOD_HOOK(adpcmCloseFadeSetVol, index, vol);
    ::manager::AdpcmChannel* entry = &::adpcmChannels()[index];
    if (entry->volume != 0.0f) {  // c.eq.s + bc1fl
        entry->volumeStep = vol;  // nullified delay slot
    }
}

// Exact port of adpcmSetPitch (RETAIL MANAGER 0x402DEC88)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D0660 -- no enable gate; target +0x60, step +0x64
// UPGRADED: mods -- adpcmSetPitch is hookable
inline void adpcmSetPitch(int32_t channel, float target, float step) {
    AOM_MOD_HOOK(adpcmSetPitch, channel, target, step);
    ::manager::AdpcmChannel* const entry = &::adpcmChannels()[channel];
    entry->pitchStep = step;
    entry->pitchTarget = target;
}

// Exact port of adpcmSetPan (RETAIL MANAGER 0x402DECA8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D06A0 -- no enable gate; 0x560 record
// UPGRADED: mods -- adpcmSetPan is hookable
inline void adpcmSetPan(int32_t channel, float pan) {
    AOM_MOD_HOOK(adpcmSetPan, channel, pan);
    ::adpcmChannels()[channel].pan = pan;
}

// Exact port of adpcmPlay (RETAIL MANAGER 0x402DEAA0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D04A0 -- sets the output mode before playing
// UPGRADED: mods -- adpcmPlay is hookable
// UNRECOVERABLE: the float's POSITION among the host parameters.  PS2 EABI draws GPR and FP
//   argument registers from independent pools, so (int, float) and (float, int) compile to
//   byte-identical PS2 code.  CHOICE: channel first.  Tie-breaker: it is the order the sibling
//   manager::adpcmSetVol(int32_t, float, float) / adpcmSetPan(int32_t, float) already use.
inline void adpcmPlay(int32_t channel, float playParam) {
    AOM_MOD_HOOK(adpcmPlay, channel, playParam);
    ::manager::AdpcmChannel* const entry = &::adpcmChannels()[channel];
    const int32_t work = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&entry->adpcmWork));
    const uint64_t mode = (::kernel::platform::getSoundMode() == 0 ? 1ull : 2ull);
    ::kernel::Sg2ExStAdpcmSetOutputMode(work, static_cast<int32_t>(mode));
    ::kernel::Sg2ExStAdpcmPlay(work);
    uint64_t& flags = entry->flags;
    entry->volume = playParam;
    flags = ((flags | (1ull << 33)) & ~(3ull << 46)) | (mode << 46);
}

inline int32_t LoaderSysCheckCDBootMode();  // defined in nico/nicosysd_device_comm.h
inline void adpcmFileInit();                // adpcmFileInit, adpcm_file_stream.h

// Exact port of adpcmMgrInit (RETAIL MANAGER 0x402DECC8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D06D8 -- the two ticks go to KERNEL schedAdpcmFunc / schedAdpcmTickProc
// UPGRADED: mods -- adpcmMgrInit is hookable
inline void adpcmMgrInit() {
    AOM_MOD_HOOK(adpcmMgrInit);
    const int32_t boot = LoaderSysCheckCDBootMode();
    if (boot == 1) {
        adpcmBoot() = boot;
        adpcmBufferSize() = 0x20000;
    }
    reinterpret_cast<int32_t&>(adpcmStreamSectors()) = (LoaderSysCheckCDBootMode() ^ 1) != 0 ? 360 : 180;
    adpcmSema() = ::kernel::iosCreateSema(1, 1);
    ::kernel::Sg2ExStAdpcmInit();
    ::kernel::Sg2ExStAdpcmSlotReserv(0, 6);
    adpcmFileInit();
    namespace fn = ::kernel::name_registry::fn;
    ::schedAdpcmFunc() = ::kernel::name_registry::handleOf(fn::manager::adpcmSchedulerTask);  // schedAdpcmFunc
    ::schedAdpcmTickProc() =
        ::kernel::name_registry::handleOf(fn::manager::adpcmVolumePitchTick);  // schedAdpcmTickProc
    ::kernel::Sg2ExStAdpcmSetSignal(
        static_cast<int32_t>(::kernel::name_registry::handleOf(fn::manager::adpcmStreamSignal)));
}

inline void adpcmQueueSectorReads(::manager::AdpcmChannel* p, int32_t count);  // adpcm_file_stream.h
inline void sheetMgrAdpcmIntLoad(int32_t channel, int32_t entryIndex, int32_t sector, int32_t sectorCount, int32_t dest,
                                 int32_t bufferSize,
                                 int32_t statusOut);  // asset/sheet_mgr_requests.h
inline void sheetMgrNopSegmentIndex(int32_t status);  // asset/sheet_mgr_requests.h

// Exact port of adpcmStreamSignal (RETAIL MANAGER 0x402DEDA0), unnamed FUN_402deda0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D07B8 -- the 0x560 record's flags at +0x38
// UPGRADED: mods -- adpcmStreamSignal is hookable
inline int32_t adpcmStreamSignal(int32_t work, int32_t kind, int32_t v1, int32_t v2) {
    AOM_MOD_HOOK(adpcmStreamSignal, work, kind, v1, v2);
    const uint32_t p = static_cast<uint32_t>(::kernel::Sg2ExStAdpcmGetUserParam(work));
    uint64_t& flags = ::kernel::ps2mem::ps2ptr<::manager::AdpcmChannel>(p)->flags;
    switch (static_cast<uint32_t>(kind - 1)) {  // the jump table at 0x40329B50
    case ::kernel::kExStCmdTransfer - 1: {
        int32_t bytes = v2;
        if (bytes < 0)
            bytes += 2047;
        adpcmQueueSectorReads(::kernel::ps2mem::ps2ptr<::manager::AdpcmChannel>(p), bytes >> 11);
        return 0;
    }
    case ::kernel::kExStCmdTransferMark - 1:
        return ((flags >> 35) & 1u) != 0 ? -1 : 0;
    case ::kernel::kExStCmdPreloadTail - 1:
        flags |= 1ull << 36;
        return 0;
    default:
        return 0;
    }
}

// Exact port of adpcmVolumePitchTick (RETAIL MANAGER 0x402DE128), unnamed FUN_402de128
// Name invented: not in the binary
// UPGRADED: mods -- adpcmVolumePitchTick is hookable
// The schedAdpcmTickProc proc: ramps the pause fade scale, then each playing record's volume and pitch.
inline void adpcmVolumePitchTick() {
    AOM_MOD_HOOK(adpcmVolumePitchTick);
    float* const scaleCell = &adpcmPauseFadeScale();
    if (adpcmGamePausedFlag() != 0) {
        const float now = *scaleCell;
        *scaleCell = (now < 0.53f) ? 0.5f : now - 0.03f;  // 0x3F07AE14, 0x3CF5C28F
    } else {
        const float now = *scaleCell;
        *scaleCell = (0.97f < now) ? 1.0f : now + 0.03f;  // 0x3F7851EB
    }
    const int32_t sema = adpcmSema();
    ::kernel::iosWaitSema(sema);
    for (int32_t i = 0; i < 3; ++i) {
        ::manager::AdpcmChannel* const p = &::adpcmChannels()[i];
        if (p->inUse == 0)
            continue;
        if (((p->flags >> 33) & 1u) == 0)
            continue;
        const int32_t work = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&p->adpcmWork));
        float& vol = p->volume;
        float& step = p->volumeStep;
        float& target = p->volumeTarget;
        const float pan = p->pan;
        if (step == 0.0f && p->appliedScale == *scaleCell && pan == p->appliedPan)
            continue;
        float clamped;  // 402de270..298
        if (100.0f < target)
            clamped = 100.0f;
        else if (target < 0.0f)
            clamped = 0.0f;
        else
            clamped = target;
        const float cur = vol;
        target = clamped;
        p->appliedScale = *scaleCell;
        bool reached;
        if (cur < clamped) {
            vol = cur + step;
            reached = clamped <= vol;
        } else if (clamped < cur) {
            vol = cur - step;
            reached = vol <= clamped;
        } else {
            reached = true;
        }
        if (reached) {
            *reinterpret_cast<int32_t*>(&p->volumeStep) = 0;
            vol = target;
        }
        p->appliedPan = pan;
        float level = vol * *scaleCell;
        if (pan == 0.0f) {
            ::kernel::Sg2ExStAdpcmVolumePercent(work, static_cast<int32_t>(level));
        } else {
            level = level * 127.0f;
            float right = level;
            if (0.0f < pan)
                level = level * (1.0f - pan);
            if (pan < 0.0f)
                right = right * (pan + 1.0f);
            const int32_t l = static_cast<int32_t>(level);
            const int32_t r = static_cast<int32_t>(right);
            ::kernel::Sg2ExStAdpcmTrkVolumeDirect(work, 0, l, r);
            ::kernel::Sg2ExStAdpcmTrkVolumeDirect(work, 1, l, r);
        }
        const float pitch = p->pitchPercent;
        const float pitchTarget = p->pitchTarget;
        if (pitch == pitchTarget)
            continue;
        float delta = pitchTarget - pitch;
        const float maxStep = p->pitchStep;
        if (0.0f < delta) {
            if (maxStep < delta)
                delta = maxStep;
        } else if (delta < 0.0f && delta < -maxStep) {
            delta = -maxStep;
        }
        const float next = pitch + delta;
        p->pitchPercent = next;
        ::kernel::Sg2ExStAdpcmPitchPercent(work, static_cast<int32_t>(next));
    }
    ::kernel::iosSignalSema(sema);
}

extern "C" void aomcc_adpcmScriptTickProc(std::uint32_t ps2CodeWord);  // link/bridges/kernel_seams.h

// Exact port of adpcmSchedulerTask (RETAIL MANAGER 0x402DE460), unnamed FUN_402de460
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402CFDC8 -- the schedAdpcmFunc task: runs the BGM tick
// (adpcmScriptTickProc), output mode, pause, reads and close; the volume ramp moved to
// adpcmVolumePitchTick and the stream tick (preview adpcmStreamPoolTick) is its tail.
// UPGRADED: mods -- adpcmSchedulerTask is hookable
inline void adpcmSchedulerTask() {
    AOM_MOD_HOOK(adpcmSchedulerTask);
    using ::kernel::ps2mem::ps2ptr;
    const uint64_t outMode = (::kernel::platform::getSoundMode() == 0 ? 1ull : 2ull);  // sp+16
    const int32_t sema = adpcmSema();
    ::kernel::iosWaitSema(sema);
    const uint32_t scriptTick = adpcmScriptTickProc();
    if (scriptTick != 0)
        aomcc_adpcmScriptTickProc(scriptTick);  // 402de4c0 jalr, a0 = 0
    for (int32_t i = 0; i < 3; ++i) {
        ::manager::AdpcmChannel* const p = &::adpcmChannels()[i];
        const int32_t work = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&p->adpcmWork));
        uint64_t& flags = p->flags;
        if (p->inUse == 0)
            continue;
        if (((flags >> 33) & 1u) == 0) {
            constexpr uint64_t kReady = (1ull << 36) | (1ull << 32);  // 0x8800 << 21
            if ((flags & kReady) == kReady) {
                const uint64_t mode = (::kernel::platform::getSoundMode() == 0 ? 1ull : 2ull);
                ::kernel::Sg2ExStAdpcmSetOutputMode(work, static_cast<int32_t>(mode));
                ::kernel::Sg2ExStAdpcmPlay(work);
                flags = ((flags | (1ull << 33)) & ~(3ull << 46)) | (mode << 46);
            }
        } else {
            if (outMode != ((flags >> 46) & 3u)) {
                ::kernel::Sg2ExStAdpcmSetOutputMode(work, static_cast<int32_t>(outMode));
                flags = (flags & ~(3ull << 46)) | (outMode << 46);
            }
            if ((p->setupFlags & 1u) != 0) {
                int32_t& paused = p->pause;
                if (adpcmGamePausedFlag() != 0) {
                    if (paused == 0) {
                        ::kernel::Sg2ExStAdpcmPause(work);
                        paused = 1;
                    }
                } else if (paused != 0) {
                    ::kernel::Sg2ExStAdpcmCont(work);
                    paused = 0;
                }
            }
        }
        const int32_t tick = ::kernel::soundGetTickProcCnt();
        const bool due =
            ((flags >> 35) & 1u) != 0 || !(static_cast<uint32_t>(tick - p->tickProcCnt) < adpcmStreamSectors());
        if (due) {
            p->tickProcCnt = tick;
            for (;;) {
                const uint32_t n = p->queuedNodes;
                if (n == 0)
                    break;
                const uint32_t next = ps2ptr<::manager::AdpcmReadNode>(n)->next;
                p->queuedNodes = next;
                if (next == 0)
                    p->queuedTail = 0;
                ps2ptr<::manager::AdpcmReadNode>(n)->next = p->issuedNodes;
                p->issuedNodes = n;
                if (ps2ptr<::manager::AdpcmReadNode>(n)->sectorCount == 0)
                    continue;
                const uint32_t shFile =
                    [] {  // &SH_AdpcmFileDEFAULT, 0 when it is the loader's undefined marker (xor / movz)
                        uint32_t sh = 0;
                        ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("SH_AdpcmFileDEFAULT"), sh);
                        return sh == static_cast<uint32_t>(DldSysUndefSymbol) ? 0u : sh;
                    }();
                if (shFile == 0)
                    ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                        static_cast<std::uint32_t>(cell::manager::errAdpcmSegHeader)));
                const uint32_t entryIndex = (static_cast<uint32_t>(ps2ptr<::manager::AdpcmReadNode>(n)->fileEntry) -
                                             ps2ptr<::kernel::SheetHeader>(shFile)->dataAdrs) /
                                            20u;
                if (adpcmBoot() != 0) {
                    sheetMgrNopSegmentIndex(static_cast<int32_t>(n + offsetof(::manager::AdpcmReadNode, status)));
                } else {
                    sheetMgrAdpcmIntLoad(
                        i, static_cast<int32_t>(entryIndex), ps2ptr<::manager::AdpcmReadNode>(n)->sector,
                        ps2ptr<::manager::AdpcmReadNode>(n)->sectorCount, ps2ptr<::manager::AdpcmReadNode>(n)->dest,
                        adpcmBufferSize(), static_cast<int32_t>(n + offsetof(::manager::AdpcmReadNode, status)));
                }
            }
        }
        if (((flags >> 37) & 1u) != 0 && (((flags >> 39) & 1u) == 0 || p->volumeStep == 0.0f)) {
            flags = flags & ~(1ull << 37) & ~(1ull << 39);
            ::kernel::Sg2ExStAdpcmClose(work);
            const uint32_t done = p->closeDone;
            if (done != 0)
                *ps2ptr<int32_t>(done) = 1;
            p->inUse = 0;
        }
        constexpr uint64_t kQueuedPreload = (1ull << 34) | (1ull << 35);  // 0xC000 << 20
        if ((flags & kQueuedPreload) != kQueuedPreload)
            continue;
        int32_t pending = 0;
        uint32_t prev = 0;
        for (uint32_t n = p->issuedNodes; n != 0;) {
            const uint32_t next = ps2ptr<::manager::AdpcmReadNode>(n)->next;
            const bool done = ps2ptr<::manager::AdpcmReadNode>(n)->sectorCount == 0 ||
                              static_cast<uint32_t>(ps2ptr<::manager::AdpcmReadNode>(n)->status - 0xDEAF) < 2u;
            if (done) {
                ps2ptr<::manager::AdpcmReadNode>(n)->next = p->freeNodes;
                p->freeNodes = n;
                if (prev == 0)
                    p->issuedNodes = next;
                else
                    ps2ptr<::manager::AdpcmReadNode>(prev)->next = next;
            } else {
                ++pending;
                prev = n;
            }
            n = next;
        }
        if (pending == 0)
            flags &= ~(1ull << 35);
    }
    ::kernel::iosSignalSema(sema);
    ::manager::AdpcmChannel* slot = ::adpcmChannels();
    for (int32_t i = 2; i >= 0; --i, ++slot) {
        if (slot->inUse != 0)
            ::kernel::Sg2ExStAdpcmTickProc(&slot->adpcmWork);
    }
}

// Exact port of adpcmGamePause (RETAIL MANAGER 0x402DED88)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D07A8 -- also pauses the vibration (shockManagerVibePause)
// UPGRADED: mods -- adpcmGamePause is hookable
inline void adpcmGamePause(int32_t val) {
    AOM_MOD_HOOK(adpcmGamePause, val);
    adpcmGamePausedFlag() = val;
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::shockManagerVibePause)) =
        val;  // shockManagerVibePause
}

// Exact port of adpcmDeleteAdpcmSeq (RETAIL MANAGER 0x402DEC20)
// UPGRADED: mods -- adpcmDeleteAdpcmSeq is hookable
inline void adpcmDeleteAdpcmSeq(int32_t index) {
    AOM_MOD_HOOK(adpcmDeleteAdpcmSeq, index);
    // `mult` and `addu` are both 32-bit on the R5900, so the offset is computed in 32 bits and
    // only then widened -- a negative index wraps here exactly as it does on the console.
    const uint32_t cell = cell::manager::adpcmChannelOpenState + static_cast<uint32_t>(index) * 0x560u;
    uint64_t* const flags = ::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(cell));
    *flags |= (1ull << 38);
}

}  // namespace manager

#include "../window/window.h"
// === end transitional wrapper ===
