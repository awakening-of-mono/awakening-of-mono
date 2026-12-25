#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace gamecore {

float getPlayerHp();
float getPlayerMaxHp();
void setPlayerHp(float hp);
inline void addPlayerHp(float delta);                                        // player/player_vitals.h
extern void scrInit(void*);                                                  // GAMECORE 0x401874E8
inline void bgmPlay(float vol, char* bgmWork);                               // audio/bgm_play.h
inline void bgmStop(void* bgmStreamPtr, int32_t* callback, float fadeTime);  // audio/bgm_play.h
inline std::int32_t bgmStopChk(uint32_t handle);                             // audio/bgm.h

// The ending ADPCM slots: 3 x 0x1C at sect-11 +0x2F0. +0x10..+0x18 is a copy of one 12-byte
// sequence record {start cut, end cut, sequence}.
struct EndingAdpcmSlot {
    uint32_t active;      // +0x00: stood by, not yet playing
    int32_t loopCount;    // +0x04: raised by endingAdpcmLoopHook
    uint32_t threadFlag;  // +0x08: the stop task is spawned
    uint32_t handle;      // +0x0c: bgmStandby handle
    int32_t startCut;     // +0x10
    int32_t endCut;       // +0x14
    uint32_t seqId;       // +0x18
};
static_assert(offsetof(EndingAdpcmSlot, startCut) == 0x10);
// One 12-byte record of the cursor's sequence; endingAdpcmSeqTask copies it whole to EndingAdpcmSlot::startCut.
struct EndingAdpcmSeqRec {  // guess
    int32_t startCut;       // guess
    int32_t endCut;         // guess
    uint32_t seqId;         // guess
};
static_assert(offsetof(EndingAdpcmSeqRec, startCut) == 0x0);
static_assert(offsetof(EndingAdpcmSeqRec, endCut) == 0x4);
static_assert(offsetof(EndingAdpcmSeqRec, seqId) == 0x8);
static_assert(sizeof(EndingAdpcmSeqRec) == 0xC);
constexpr uint32_t kEndingAdpcmSlots = cell::gamecore::endingAdpcmSlots;    // sect-11 +0x2F0
constexpr uint32_t kEndingAdpcmTick = cell::gamecore::endingAdpcmTick;      // sect-11 +0x344
constexpr uint32_t kEndingAdpcmCursor = cell::gamecore::endingAdpcmCursor;  // the current sequence record
constexpr uint32_t kEndingHpRate = cell::gamecore::endingHpRate;

// Exact port of endingflowTickAdpcmSeq (RETAIL GAMECORE 0x401139E8)
// UPGRADED: mods -- endingflowTickAdpcmSeq is hookable
// The tick parameter is sect-11 (.bss, retail base 0x40233F80) + 0x344 (0x401139F0).
inline void endingflowTickAdpcmSeq(uint32_t tickParam) {
    AOM_MOD_HOOK(endingflowTickAdpcmSeq, tickParam);
    uint32_t* tickGlobal = reinterpret_cast<uint32_t*>(&endingAdpcmTick());
    *tickGlobal = tickParam;
}

// Exact port of endingflowStartAdpcmSeq (RETAIL GAMECORE 0x401138E8)
// UPGRADED: mods -- endingflowStartAdpcmSeq is hookable
// a0 is a sequence table of 12-byte entries (cut frame, flag, ADPCM sequence); the first entry is
// copied into a free slot's +0x10 and its sequence stood by.
inline void endingflowStartAdpcmSeq(uint32_t seqTable) {
    AOM_MOD_HOOK(endingflowStartAdpcmSeq, seqTable);
    uint32_t* const seqTableCell = &endingAdpcmCursor();
    *seqTableCell = seqTable;
    reinterpret_cast<uint32_t&>(endingAdpcmTick()) = 0xffffffffu;

    // The slot array is sect-11 + 0x2F0 (0x40113914): 3 slots, stride 0x1c.
    EndingAdpcmSlot* const slots =
        ::kernel::ps2mem::ps2ptr<EndingAdpcmSlot>(static_cast<std::uint32_t>(cell::gamecore::endingAdpcmSlots));
    for (;;) {
        const uint32_t table = *seqTableCell;
        for (int i = 0; i < 3; ++i) {
            EndingAdpcmSlot* const slot = &slots[i];
            if (slot->handle != 0)
                continue;
            std::memcpy(&slot->startCut, ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(table)),
                        12);
            const int32_t handle = ::gamecore::bgmStandby(
                slot->seqId, 0u,
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::endingAdpcmLoopHook),
                static_cast<uint32_t>(reinterpret_cast<uintptr_t>(slot)));
            slot->handle = static_cast<uint32_t>(handle);
            if (handle != 0)
                slot->active = 1;
            return;
        }
        ::gamecore::scrRun();
    }
}

// Exact port of endingflowEndAdpcmSeq (RETAIL GAMECORE 0x401139F8)
// UPGRADED: mods -- endingflowEndAdpcmSeq is hookable
// a0 != 0 (a skip) stops every playing slot and stands the skip sequence (0x4022C9E4) by; the
// standby handle is left at 0x4022C9E8.
inline void endingflowEndAdpcmSeq(uint32_t mode) {
    AOM_MOD_HOOK(endingflowEndAdpcmSeq, mode);
    using ::kernel::ps2mem::ps2ptr;
    uint32_t* const skipSeq = &endingAdpcmSkipSeq();
    int32_t* const skipHandle = &endingAdpcmSkipHandle();
    *ps2ptr<uint32_t>(kEndingAdpcmCursor) = 0;
    *skipHandle = 0;
    if (mode != 0) {
        EndingAdpcmSlot* const slots = ps2ptr<EndingAdpcmSlot>(kEndingAdpcmSlots);
        for (int i = 0; i < 3; ++i)
            if (slots[i].handle != 0 && slots[i].threadFlag == 0) {
                slots[i].threadFlag = 1;
                ::gamecore::gcCreateScriptObj(
                    ::kernel::ps2mem::ps2ptr<void>(
                        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::endingAdpcmStopTask)),
                    &slots[i], static_cast<int>(::kernel::rootPtn), 0x1000, 0, 4,
                    ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strEndingAdpcmTaskName)));
            }
        if (*skipSeq != 0) {
            for (;;) {
                const int32_t h = ::gamecore::bgmStandby(*skipSeq, 0u, 0u, 0u);
                *skipHandle = h;
                if (h != 0)
                    break;
                ::gamecore::scrRun();
            }
        }
    }
    *skipSeq = 0;
}

// Exact port of endingAdpcmLoopHook (RETAIL GAMECORE 0x40113BE0), unnamed FUN_40113be0
// Name invented: not in the binary
// UPGRADED: mods -- endingAdpcmLoopHook is hookable
// The ADPCM next-voice hook the sequencer stands each record by with; t0 is the slot.
inline void endingAdpcmLoopHook(uint32_t slotAddr) {
    AOM_MOD_HOOK(endingAdpcmLoopHook, slotAddr);
    EndingAdpcmSlot* const slot = ::kernel::ps2mem::ps2ptr<EndingAdpcmSlot>(slotAddr);
    if (slot->endCut <= 99998)
        ++slot->loopCount;
}

// Exact port of endingAdpcmStopTask (RETAIL GAMECORE 0x40113C10), unnamed FUN_40113c10
// Name invented: not in the binary
// UPGRADED: mods -- endingAdpcmStopTask is hookable
inline void endingAdpcmStopTask(uint32_t slotAddr) {
    AOM_MOD_HOOK(endingAdpcmStopTask, slotAddr);
    EndingAdpcmSlot* const slot = ::kernel::ps2mem::ps2ptr<EndingAdpcmSlot>(slotAddr);
    // sp+0, the stop result: bgmStop keeps its address as a 4-byte word, so the cell is in the
    // low-4GB arena.
    int32_t* const done = reinterpret_cast<int32_t*>(::kernel::ps2mem::createPartition(0x10, 0x10));
    const float fade = 99998 < slot->endCut ? 0.79999995f : 2.0f;  // 0x3F4CCCCC / 0x40000000
    bgmStop(reinterpret_cast<void*>(static_cast<std::uintptr_t>(slot->handle)), done, fade);
    while (bgmStopChk(static_cast<uint32_t>(*done)) == 0)
        ::gamecore::scrRun();
    std::memset(slot, 0, sizeof(EndingAdpcmSlot));
}

// Exact port of endingAdpcmSeqTask (RETAIL GAMECORE 0x40112B30), unnamed FUN_40112b30
// Name invented: not in the binary
// UPGRADED: mods -- endingAdpcmSeqTask is hookable
// The ending/OP2 ADPCM sequencer: plays each record of the cursor's sequence when the tick (the
// orient cut index) reaches its start cut, stops it past its end cut or once its data has looped,
// and refills HP at the endingflowSetTimePlayerHpMax rate. A tick of -2 ends it.
inline void endingAdpcmSeqTask() {
    AOM_MOD_HOOK(endingAdpcmSeqTask);
    using ::kernel::ps2mem::ps2ptr;
    scrInit(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
    EndingAdpcmSlot* const slots = ps2ptr<EndingAdpcmSlot>(kEndingAdpcmSlots);
    std::memset(slots, 0, 3 * sizeof(EndingAdpcmSlot));
    uint32_t* const cursor = ps2ptr<uint32_t>(kEndingAdpcmCursor);
    volatile int32_t* const tick = ps2ptr<int32_t>(kEndingAdpcmTick);
    float* const hpRate = ps2ptr<float>(kEndingHpRate);
    *cursor = 0;
    *tick = 0;
    *hpRate = 0.0f;
    int32_t now = *tick;
    do {
        int32_t standing = 0;
        for (int i = 0; i < 3; ++i) {
            EndingAdpcmSlot* const s = &slots[i];
            if (s->handle == 0)
                continue;
            if (s->active != 0) {
                ++standing;  // 0x40112BEC, the bne's delay slot
                if (now < s->startCut)
                    continue;
                ::gamecore::bgmPlay(100.0f, reinterpret_cast<char*>(static_cast<std::uintptr_t>(s->handle)));
                s->active = 0;
                if (*cursor != 0)
                    *cursor += static_cast<uint32_t>(sizeof(EndingAdpcmSeqRec));
                continue;
            }
            if (!(s->endCut < now) && s->loopCount == 0)
                continue;
            if (s->threadFlag == 0) {
                s->threadFlag = 1;
                ::gamecore::gcCreateScriptObj(
                    ::kernel::ps2mem::ps2ptr<void>(
                        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::endingAdpcmStopTask)),
                    s, static_cast<int>(::kernel::rootPtn), 0x1000, 0, 4,
                    ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strEndingAdpcmTaskName)));
            }
        }
        const uint32_t rec = *cursor;
        if (rec != 0 && standing == 0 && ps2ptr<EndingAdpcmSeqRec>(rec)->seqId != 0) {
            for (int i = 0; i < 3; ++i) {
                EndingAdpcmSlot* const s = &slots[i];
                if (s->handle != 0)
                    continue;
                std::memcpy(&s->startCut, ps2ptr<uint8_t>(rec), sizeof(EndingAdpcmSeqRec));
                const int32_t h = ::gamecore::bgmStandby(
                    s->seqId, 0u,
                    ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::endingAdpcmLoopHook),
                    static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(s)));
                s->handle = static_cast<uint32_t>(h);
                if (h != 0)
                    s->active = 1;
                break;
            }
        }
        if (*hpRate != 0.0f) {
            addPlayerHp(gcGlobal()->gameDelta * *hpRate);  // gcGlobalVar+0x180
            const float maxHp = getPlayerMaxHp();
            if (maxHp == getPlayerHp())
                *hpRate = 0.0f;
        }
        ::gamecore::scrRun();
        now = *tick;
    } while (now != -2);

    for (int i = 0; i < 3; ++i)
        if (slots[i].handle != 0 && slots[i].threadFlag == 0) {
            slots[i].threadFlag = 1;
            ::gamecore::gcCreateScriptObj(
                ::kernel::ps2mem::ps2ptr<void>(
                    ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::endingAdpcmStopTask)),
                &slots[i], static_cast<int>(::kernel::rootPtn), 0x1000, 0, 4,
                ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strEndingAdpcmTaskName)));
        }
}

// Exact port of endingflow_create_adpcm_tick_proc (RETAIL GAMECORE 0x40113B28)
// UPGRADED: mods -- endingflow_create_adpcm_tick_proc is hookable
inline void endingflow_create_adpcm_tick_proc(void* self) {
    AOM_MOD_HOOK(endingflow_create_adpcm_tick_proc, self);
    _gcCreateChildScriptObj(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::endingAdpcmSeqTask), nullptr,
        ::kernel::rootPtn, 0x4000u, 0, 4, cell::gamecore::strEndingflowCreateAdpcmTickProc, self);
}

// Exact port of endingflowDecPlayerHpPersent (RETAIL GAMECORE 0x40113B68)
// UPGRADED: mods -- endingflowDecPlayerHpPersent is hookable
// Decreases player HP by percentage.
// Calls getPlayerHp (get player HP), multiplies by input factor, calls setPlayerHp (set HP).
inline void endingflowDecPlayerHpPersent(float factor) {
    AOM_MOD_HOOK(endingflowDecPlayerHpPersent, factor);
    float currentHp = getPlayerHp();
    float newHp = currentHp * factor;
    setPlayerHp(newHp);
}

// Exact port of endingflowSetTimePlayerHpMax (RETAIL GAMECORE 0x40113B90)
// UPGRADED: mods -- endingflowSetTimePlayerHpMax is hookable
// Sets time-based player HP decay rate.
// Calculates (maxHp - currentHp) / time, stores result at global 0x4022c9ec.
inline void endingflowSetTimePlayerHpMax(float time) {
    AOM_MOD_HOOK(endingflowSetTimePlayerHpMax, time);
    float maxHp = getPlayerMaxHp();
    float currentHp = getPlayerHp();
    float delta = maxHp - currentHp;
    float rate = ::vu0::ps2_div(delta, time);

    float* rateGlobal = &endingHpRate();
    *rateGlobal = rate;
}

}  // namespace gamecore
