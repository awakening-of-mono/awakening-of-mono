#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../../kernel/sound/snd_sep_player_struct.h"
#include "../../kernel/sound/others_voices_backend.h"
#include "../model/sub_link_class_struct.h"
#include "se_node_struct.h"

// SE record hook seams (DEFINED in src/link/link_bridges.h): the stage-env hook word at rec+0x3C
// that 0x402D1F70 `jalr`s, and the delete hook word at buf+0x40 that 0x402D2028 `jalr`s.
extern "C" void aomcc_sndSep_execEnvHook(std::uint32_t ps2CodeWord, std::uint8_t* rec);
extern "C" void aomcc_sndSep_execDeleteHook(std::uint32_t ps2CodeWord, std::int32_t subLink);
inline void aom_coopVoiceRequest(std::int32_t rec, std::uint32_t geo);          // link/bridges/coop_voice.h
inline std::uint32_t aom_coopVoiceLink(std::uint8_t* rec, std::uint32_t link);  // link/bridges/coop_voice.h

namespace manager {

// Exact port of initSoundManager (PREVIEW MANAGER 0x402D1540)
// UPGRADED: mods -- initSoundManager is hookable
inline void initSoundManager() {
    AOM_MOD_HOOK(initSoundManager);
    uint32_t layout = 0;
    ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("SH_SpuLayoutDEFAULT"), layout);  // 40121544/4c
    int32_t* const table = reinterpret_cast<int32_t*>(&seRegionTable());
    const ::kernel::SheetHeader* const layoutSheet = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(layout);
    const int32_t count = static_cast<int32_t>(layoutSheet->count);  // 40121574
    const uint32_t layoutBase = layoutSheet->dataAdrs;               // 40121578
    const int32_t bytes = count << 3;                                // 4012157c
    void* const buf = ::kernel::iosMallocAlign(                      // 40121580
        static_cast<int32_t>(::kernel::rootPtn), static_cast<size_t>(static_cast<uint32_t>(bytes)), 4);
    *table = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf)));     // 4012158c
    std::memset(buf, 0, static_cast<size_t>(static_cast<uint32_t>(bytes)));                     // 40121594
    for (int32_t i = 0; i < count; ++i) {                                                       // 4012159c blez
        ::kernel::ps2mem::ps2ptr<SeRegionEntry>(static_cast<uint32_t>(*table))[i].regionDesc =  // 401215c4
            static_cast<int32_t>(layoutBase + static_cast<uint32_t>(i) * 8u);
    }
    seRegionCount() = count;        // 401215d0
    ::kernel::sndSepInitTickParam(  // 401215f4 j
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::manager::seTickParam)), 32, 80);
}

// Exact port of sePlay (PREVIEW MANAGER 0x402D1600)
// UPGRADED: mods -- sePlay is hookable
inline int32_t sePlay(int32_t soundID) {
    AOM_MOD_HOOK(sePlay, soundID);
    extern int32_t DldSysUndefSymbol;  // v1, the DldSysUndefSymbol word

    int32_t exclusiveSound =
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(DldSysUndefSymbol));  // 40121620 lw v0,0(v1)
    int32_t result = 0;  // 40121628 daddu v1,zero,zero (delay, always)

    if (soundID != exclusiveSound) {  // 40121624 beq a1,v0,0x40121648
        result = ::kernel::sndSepReq(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::seHandlerNodeLink), 0, 0, soundID,
            0, 0, 0);  // 4012163c
    }

    return result;  // 4012164c daddu v0,v1,zero
}

// Exact port of seSetDebugTrigFunc (PREVIEW MANAGER 0x402D17A8):
// UPGRADED: mods -- seSetDebugTrigFunc is hookable
//   Sets debug trigger function callback pointer.
inline void seSetDebugTrigFunc(void* callback) {
    AOM_MOD_HOOK(seSetDebugTrigFunc, callback);
    extern void* seDebugTrigFunc;
    seDebugTrigFunc = callback;
}

// Exact port of seSetKeyOnOff (PREVIEW MANAGER 0x402E1FF0)
// UPGRADED: mods -- seSetKeyOnOff is hookable
inline void seSetKeyOnOff(int32_t handle, int32_t onOff) {
    AOM_MOD_HOOK(seSetKeyOnOff, handle, onOff);
    const SubLinkClass* const linkClass = ::kernel::ps2mem::ps2ptr<const SubLinkClass>(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetSubLinkClass(handle))));

    const uint32_t recTable = linkClass->deleteFuncInfo;
    const int32_t rec = *::kernel::ps2mem::ps2ptr<const int32_t>(recTable);
    void* recPtr = ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(rec));

    if (onOff != 0) {
        ::kernel::sndSepCont(recPtr);  // 40132018 j sndSepCont  (clears bit 33)
    } else {
        ::kernel::sndSepPause(recPtr);  // 40132028 j sndSepPause (sets bit 33)
    }
}

// Exact port of seSopStageTypeAll (PREVIEW MANAGER 0x402D1790)
// UPGRADED: mods -- seSopStageTypeAll is hookable
inline void seSopStageTypeAll() {
    AOM_MOD_HOOK(seSopStageTypeAll);
    ::kernel::sndSepStopTypeAll(2);  // 40121794 a0 = 2 / 401217a0 j sndSepStopTypeAll
}

// Exact port of seStopLoopType (PREVIEW MANAGER 0x402D1728)
// UPGRADED: mods -- seStopLoopType is hookable
inline void seStopLoopType(::kernel::SndSepPlayer* soundHandle) {
    AOM_MOD_HOOK(seStopLoopType, soundHandle);
    const SeNodeRec* const node =  // 40121738 lw v1,68(a2)
        ::kernel::ps2mem::ps2ptr<const SeNodeRec>(static_cast<uint32_t>(soundHandle->node));
    uint32_t flags = node->flags;

    soundHandle->deleteFn = 0;

    if (((flags >> 12) & 1) == 1) {
        ::kernel::sndSepStopReq(soundHandle);
    } else {
        soundHandle->control &= ~::kernel::kSndSepControlFollowGeometry;
    }
}

// Exact port of sePlay3D (PREVIEW MANAGER 0x402D12F0)
// UPGRADED: coop -- notes whether the claimed record is P2's request (P2's voice bank)
// UPGRADED: online -- another player's voice neither waits for a sound that plays here nor stops it
// UPGRADED: mods -- sePlay3D is hookable
inline int32_t sePlay3D(int32_t soundHandle, uint32_t tickParamSrc, uint32_t deleteHookArg, uint32_t deleteHook) {
    AOM_MOD_HOOK(sePlay3D, soundHandle, tickParamSrc, deleteHookArg, deleteHook);
    extern int32_t DldSysUndefSymbol;
    extern void* seDebugTrigFunc;  // Callback function pointer

    const SeNodeRec* const handle = ::kernel::ps2mem::ps2ptr<const SeNodeRec>(static_cast<uint32_t>(soundHandle));
    uint32_t flags = handle->flags;

    // Select callback based on bits 14-15
    uint32_t callback =
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::se3DTickOneShot);  // 402df344
    uint32_t callbackType = (flags >> 14) & 3;
    if (callbackType == 1) {
        callback = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::se3DTickTrackOnce);
    } else if (callbackType != 0) {
        callback = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::se3DTickTrack);
    }

    sePlay3DParam2() = tickParamSrc;   // 40121350
    sePlay3DParam3() = deleteHookArg;  // 40121354
    sePlay3DParam4() = deleteHook;     // 40121358

    // Handle sound emitter attachment if bits 16-17 != 0
    if (((flags >> 16) & 3) != 0 && !::kernel::othersVoices().asking) {
        uint32_t offset = handle->emitterRef.back();

        using ::kernel::ps2mem::ps2ptr;
        uint32_t emitterBase = 0;
        if (offset != 0)
            emitterBase =
                *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(&handle->emitterRef) - offset);

        int32_t emitterEntry = 0;
        if (emitterBase != 0 && emitterBase != static_cast<uint32_t>(DldSysUndefSymbol)) {
            emitterEntry = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(emitterBase)->dataAdrs +
                                                handle->emitterRef.index() *
                                                    ps2ptr<::kernel::SheetHeader>(emitterBase)->type->recordSize);
        }

        if (emitterEntry != 0) {
            int32_t voiceID = ps2ptr<const SeEmitterLink>(
                                  ps2ptr<const SeEmitterEntry>(static_cast<uint32_t>(emitterEntry))->voiceLink)
                                  ->voiceId;
            uint32_t voice = flags & kSeNodeSeqIdxMask;

            if (((flags >> 16) & 3) == 2) {
                // Check if voice is playing
                if (::kernel::sndSepPlayerSrh2(voiceID, voice) != 0) {
                    return 0;
                }
            } else {
                // Key-on voice with volume
                int32_t result =
                    ::kernel::sndSepPlayerSrh(voiceID, voice, (flags >> kSeNodeSeqSubIdxShift) & kSeNodeSeqSubIdxMask);
                if (result != 0) {
                    if ((handle->flagHalves[1] & 3) == 1) {
                        return 0;
                    }
                    ::kernel::sndSepStopReq(::kernel::ps2mem::ps2ptr<void>(  // 40121414
                        static_cast<uint32_t>(result)));
                }
            }
        }
    }

    int32_t voiceHandle = 0;
    if (soundHandle != *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(DldSysUndefSymbol))) {
        voiceHandle = ::kernel::sndSepReq(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::seHandlerNodeLink), callback,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::se3DDeleteHook),
            soundHandle,  // 40121480
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::se3DInitBuffer), 0, 0);
        ::aom_coopVoiceRequest(voiceHandle, tickParamSrc);
    }

    // Invoke registered callback if present
    if (seDebugTrigFunc != nullptr && voiceHandle != 0) {
        reinterpret_cast<void (*)(int32_t)>(seDebugTrigFunc)(voiceHandle);
    }

    return voiceHandle;
}

// Exact port of sePlayStageEnv (PREVIEW MANAGER 0x402D14C8)
// UPGRADED: mods -- sePlayStageEnv is hookable
inline int32_t sePlayStageEnv(int32_t seId, int32_t envParam) {
    AOM_MOD_HOOK(sePlayStageEnv, seId, envParam);
    extern int32_t DldSysUndefSymbol;  // v1, the DldSysUndefSymbol word

    int32_t exclusiveSound =
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(DldSysUndefSymbol));  // lw a2,0(v1)
    int32_t slot = 0;                                                                  // v1 = 0
    if (seId != exclusiveSound) {                                                      // beq t0,a2,0x40121520
        slot = ::kernel::sndSepReq(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::seHandlerNodeLink),
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::seTickStageEnv), 0, seId, 0, 2,
            0);  // 40121514
    }
    int32_t result = 0;  // v0 = 0 (delay slot, always)
    if (slot != 0) {     // beq v1,zero,0x40121530
        ::kernel::ps2mem::ps2ptr<::kernel::SndSepPlayer>(static_cast<uint32_t>(slot))->envHook =
            envParam;  // sw s0,60(v1)
        result = slot;
    }
    return result;
}

// Exact port of seHandlerNodeLink (PREVIEW MANAGER 0x402D1B28), unnamed FUN_402d1b28
// Name invented: not in the binary
// UPGRADED: coop -- P2's request on com_v's bank plays through P2's character's bank
// UPGRADED: mods -- seHandlerNodeLink is hookable
// The +0x34 handler sePlay, sePlaySystemSound, sePlayStageEnv and sePlay3D give sndSepReq.
// Resolves the SE node's packed emitter reference (the same arithmetic as sePlay3D) to the voice
// link; -1 when there is none.
inline int32_t seHandlerNodeLink(::kernel::SndSepPlayer* rec) {
    AOM_MOD_HOOK(seHandlerNodeLink, rec);
    extern int32_t DldSysUndefSymbol;  // the DldSysUndefSymbol word (40121b6c lw v1,12180(v0))
    using ::kernel::ps2mem::ps2ptr;
    const SeNodeRec* const node = ps2ptr<const SeNodeRec>(static_cast<uint32_t>(rec->node));  // 40121b3c
    const uint32_t off = node->emitterRef.back();                                             // 40121b44/48
    uint32_t base = (off != 0)
                        ? *reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(&node->emitterRef) - off)
                        : 0u;  // 40121b58
    uint32_t entry = 0;
    if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol)) {  // 40121b64/70
        entry = ps2ptr<const ::kernel::SheetHeader>(base)->dataAdrs +     // 40121b80..90
                node->emitterRef.index() * ps2ptr<const ::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (entry == 0)
        return -1;  // 40121b9c
    const uint32_t link = ::aom_coopVoiceLink(reinterpret_cast<uint8_t*>(rec),
                                              ps2ptr<const SeEmitterEntry>(entry)->voiceLink);  // 40121ba4
    rec->link = link;                                                                           // 40121bac (delay)
    if (link == 0)
        return -1;  // 40121ba8
    const uint32_t flags = node->flags;
    rec->seqIdx = static_cast<int16_t>(flags & kSeNodeSeqIdxMask);  // 40121bbc
    rec->seqSubIdx = static_cast<int16_t>((node->flags >> kSeNodeSeqSubIdxShift) & kSeNodeSeqSubIdxMask);
    const float vol = node->volume;
    rec->volScale = vol;                   // 40121bd4
    rec->baseVolScale = vol;               // 40121bdc (delay)
    ::kernel::sndSepSetDefaultParam(rec);  // 40121bd8
    return 0;
}

// Exact port of seTickStageEnv (PREVIEW MANAGER 0x402D1F70), unnamed FUN_402d1f70
// Name invented: not in the binary
// UPGRADED: mods -- seTickStageEnv is hookable
// The +0x38 tick sePlayStageEnv gives sndSepReq. envHook is the hook word sePlayStageEnv stores.
inline int32_t seTickStageEnv(::kernel::SndSepPlayer* rec) {
    AOM_MOD_HOOK(seTickStageEnv, rec);
    const uint32_t hook = static_cast<uint32_t>(rec->envHook);  // 40121f80
    if (hook != 0)
        aomcc_sndSep_execEnvHook(hook, reinterpret_cast<std::uint8_t*>(rec));  // 40121f8c jalr
    rec->volScale = rec->baseVolScale;                                         // 40121fa8 (delay)
    ::kernel::sndSepSetVol(rec, 1.0f);                                         // 40121fa4
    return 0;
}

// Exact port of se3DInitBuffer (PREVIEW MANAGER 0x402D1FC0), unnamed FUN_402d1fc0
// Name invented: not in the binary
// UPGRADED: mods -- se3DInitBuffer is hookable
// sePlay3D's init word: sndSepReq runs it on the claimed record. Copies the 64 bytes sePlay3D's
// a1 points at into the record's buffer, then its a3 and a2 after them.
inline void se3DInitBuffer(::kernel::SndSepPlayer* rec) {
    AOM_MOD_HOOK(se3DInitBuffer, rec);
    Se3DTickParam* const buf = ::kernel::ps2mem::ps2ptr<Se3DTickParam>(rec->tickParam);                     // 40121fc4
    const uint8_t* const src = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(sePlay3DParam2()));  // 40121fc8
    std::memcpy(buf->bytes00, src, 64);     // 40121fd4..40122010
    buf->deleteHook = sePlay3DParam4();     // 40122018
    buf->deleteHookArg = sePlay3DParam3();  // 40122024 (delay)
}

// Exact port of se3DDeleteHook (RETAIL MANAGER 0x402DFFB8), unnamed FUN_402d2028
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D2028 -- no hook while bit 12 of the SE node's +8 is set
// UPGRADED: mods -- se3DDeleteHook is hookable
// sePlay3D's +0x40 delete word: runs the deleteHook se3DInitBuffer left on deleteHookArg.
inline void se3DDeleteHook(::kernel::SndSepPlayer* rec) {
    AOM_MOD_HOOK(se3DDeleteHook, rec);
    const SeNodeRec* const owner =
        ::kernel::ps2mem::ps2ptr<const SeNodeRec>(static_cast<uint32_t>(rec->node));  // 402dffc0
    if (((owner->flags >> 12) & 1u) != 0)
        return;                                                                                      // 402dffc4..d0
    const Se3DTickParam* const buf = ::kernel::ps2mem::ps2ptr<const Se3DTickParam>(rec->tickParam);  // 402dffd4
    const uint32_t hook = buf->deleteHook;
    if (hook == 0)
        return;                                                                   // 402dffdc beql
    aomcc_sndSep_execDeleteHook(hook, static_cast<int32_t>(buf->deleteHookArg));  // 402dffe4 jalr, 402dffe8 (delay)
}

}  // namespace manager
