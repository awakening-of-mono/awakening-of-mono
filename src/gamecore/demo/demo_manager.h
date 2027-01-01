#pragma once
#include <cstring>
#include "../../manager/input/pad_manager_data.h"
#include "../../kernel/platform/coop_hint_backend.h"
#include <cstdio>
#include "demo_common_decls.h"
#include "../../link/extern_c_forward_decls.h"
#include "../../kernel/memory/ps2_memory.h"  // ps2ptr (demoData may be unset: page 0)
#include "../camera/camera_control_block_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "scr_event_demo_manager_struct.h"
#include "demo_man_work_struct.h"
#include "../stage/stage_layout_struct.h"

inline uint32_t CAM_get_target_obj(const void* obj);  // 0x401C26A0

namespace gamecore {

// Exact port of demoManBootRequest (RETAIL GAMECORE 0x401D4E38)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B7538 -- turns model near clipping off first
// UPGRADED: mods -- demoManBootRequest is hookable
inline void demoManBootRequest(int obj) {
    AOM_MOD_HOOK(demoManBootRequest, obj);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::ScriptLayoutClass* const lc =
        ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    DemoManWork* const demoData = ps2ptr<DemoManWork>(static_cast<uint32_t>(lc->work));
    ::manager::SetDisplayModelNearClippingSwitch(0);
    demoData->bootRequest = 1;
}

// Exact port of demoManBootChk (PREVIEW GAMECORE 0x401B7560)
// UPGRADED: mods -- demoManBootChk is hookable
inline int demoManBootChk(int obj) {
    AOM_MOD_HOOK(demoManBootChk, obj);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::ScriptLayoutClass* const lc =
        ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    DemoManWork* const demoData = ps2ptr<DemoManWork>(static_cast<uint32_t>(lc->work));
    return demoData->bootReady;
}

// Exact port of demoManStart (RETAIL GAMECORE 0x401D4E98)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B7588 -- a1 is the orient work the manager is clocked by
// UPGRADED: mods -- demoManStart is hookable
inline void demoManStart(uint64_t obj, uint32_t orientWork) {
    AOM_MOD_HOOK(demoManStart, obj, orientWork);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::ScriptLayoutClass* const lc = ::kernel::ps2mem::ps2ptr<::manager::ScriptLayoutClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    DemoManWork* const demoData = ps2ptr<DemoManWork>(static_cast<uint32_t>(lc->work));
    demoData->orientWork = orientWork;
    demoData->startRequest = 1;
    demoData->time = 0.0f;
    demoData->gameTime = 0.0f;
    demoData->frame = 0.0f;
    demoData->startCount = 0;
}

// Exact port of demoManChkStart (RETAIL GAMECORE 0x401D4EE0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B75B8 -- the started count is +0x44
// UPGRADED: mods -- demoManChkStart is hookable
inline bool demoManChkStart(uint64_t obj) {
    AOM_MOD_HOOK(demoManChkStart, obj);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::ScriptLayoutClass* const lc = ::kernel::ps2mem::ps2ptr<::manager::ScriptLayoutClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    DemoManWork* const demoData = ps2ptr<DemoManWork>(static_cast<uint32_t>(lc->work));
    return demoData->startCount != 0;
}

// Exact port of demoCleanupStageDataRef (PREVIEW GAMECORE 0x401B7760), unnamed FUN_401b7760
// Name invented: not in the binary
// UPGRADED: mods -- demoCleanupStageDataRef is hookable
// The script-object entry demoManEnd spawns once per resident cut (demoData+0x20, +0x2C).
// 0x401B777C `j` is R_MIPS_26 name='sheetMgrUnloadSegmentIndex' (a0 = SH_StageDataDEFAULT, a2 = 0).
inline void demoCleanupStageDataRef(uint32_t segmentIndex) {
    AOM_MOD_HOOK(demoCleanupStageDataRef, segmentIndex);
    sheetMgrUnloadSegmentIndex(static_cast<int>(reinterpret_cast<uintptr_t>(g_stageDataBase)),
                               static_cast<int>(segmentIndex), 0);  // 0x401B777C j
}

// Exact port of demoManEnd (RETAIL GAMECORE 0x401D4F08)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B75E0 -- captions are cancelled after the unload tasks and the end
// flag; model near clipping goes back on
// UPGRADED: mods -- demoManEnd is hookable
inline void demoManEnd(uint32_t obj) {
    AOM_MOD_HOOK(demoManEnd, obj);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::ScriptLayoutClass* const lc =
        ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    DemoManWork* const demoData = ps2ptr<DemoManWork>(static_cast<uint32_t>(lc->work));
    const int32_t seg1 = demoData->cutSegment1;
    if (seg1 > 0)
        createScriptObj(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoCleanupStageDataRef), seg1,
            ::kernel::rootPtn, 0x1000, 0, 1, 0, 0);
    const int32_t seg2 = demoData->cutSegment2;
    if (seg2 > 0)
        createScriptObj(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoCleanupStageDataRef), seg2,
            ::kernel::rootPtn, 0x1000, 0, 1, 0, 0);
    demoData->endRequest = 1;  // the jal's delay slot: before the cancel
    CancelCaptionSubThreadAll();
    ::manager::SetDisplayModelNearClippingSwitch(1);
}

// Exact port of demoManChkLoadFinish (RETAIL GAMECORE 0x401D4FB0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B7680 -- loaded once the orient cut index is below the loaded cut
// count minus one, else at state 6
// UPGRADED: mods -- demoManChkLoadFinish is hookable
inline uint32_t demoManChkLoadFinish(uint64_t obj) {
    AOM_MOD_HOOK(demoManChkLoadFinish, obj);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::ScriptLayoutClass* const lc =
        ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    DemoManWork* const demoData = ps2ptr<DemoManWork>(static_cast<uint32_t>(lc->work));
    if (demoData->orientCutIndex < demoData->loadedCutCount - 1)
        return 1;
    return demoData->state == kDemoManLastCut ? 1u : 0u;
}

// Exact port of IsForwardTime__DemoMan (RETAIL GAMECORE 0x401D5030)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B76C0 -- the loaded total is +0x40
// UPGRADED: mods -- IsForwardTime__DemoMan is hookable
// UNRECOVERABLE: PS2 EABI draws GPR (a0 = obj) and FP (f12 = time) from independent pools, so
// (float,obj) and (obj,float) are byte-identical. (float, ptr) is KEPT -- every existing call
// site already spells it that way.
inline int32_t IsForwardTime__DemoMan(float time, const char* obj) {
    AOM_MOD_HOOK(IsForwardTime__DemoMan, time, obj);
    ::manager::ScriptLayoutClass* lc =
        ::manager::GetScriptLayoutClass(reinterpret_cast<uint8_t*>(const_cast<char*>(obj)));
    const DemoManWork* const demoWork = ::kernel::ps2mem::ps2ptr<DemoManWork>(static_cast<uint32_t>(lc->work));
    if (demoWork->cutSegment2 <= 0)
        return 1;
    if (!(demoWork->time <= time))
        return 0;
    return (time <= demoWork->endTime) ? 1 : 0;
}

// Exact port of ForwardTime__DemoMan (RETAIL GAMECORE 0x401D5088)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B7718 -- also sets +0x38 and the orient clock mirror +0x3C (frames)
// UPGRADED: mods -- ForwardTime__DemoMan is hookable
inline int32_t ForwardTime__DemoMan(float newTime, char* obj) {
    AOM_MOD_HOOK(ForwardTime__DemoMan, newTime, obj);
    ::manager::ScriptLayoutClass* lc = ::manager::GetScriptLayoutClass(reinterpret_cast<uint8_t*>(obj));
    DemoManWork* const demoWork = ::kernel::ps2mem::ps2ptr<DemoManWork>(static_cast<uint32_t>(lc->work));
    const float oldTime = demoWork->time;
    demoWork->gameTime = newTime;
    demoWork->time = newTime;
    demoWork->frame = newTime * 30.0f;
    demoWork->elapsedTime += (newTime - oldTime);
    return 1;
}

void initCameraWorkStruct(std::uint32_t* lwsCntrl);

inline void setDemoBar(float, float);

inline void setDemoBar(float, float);
inline void nico_playerSetAttentionHeadActFlag(void*, uint32_t);
inline void initCameraWorkStruct(std::uint32_t* lwsCntrl);
inline void gameModeSet(int32_t);
inline void gameModeCls(int32_t);
// Exact port of transitionCameraDemoMode (RETAIL GAMECORE 0x401ECFE8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CEEC0 -- control-block CAM target +0x240 -> +0x23C
// UPGRADED: mods -- transitionCameraDemoMode is hookable
inline void transitionCameraDemoMode(int controlBlockAddr, ::gamecore::LwsAnimeModeBase* lwsMode) {
    AOM_MOD_HOOK(transitionCameraDemoMode, controlBlockAddr, lwsMode);
    ::gamecore::CameraControlBlock* const controlBlock =
        ::kernel::ps2mem::ps2ptr<::gamecore::CameraControlBlock>(static_cast<std::uint32_t>(controlBlockAddr));
    setDemoBar(0.0f, 2.0f);  // f12=0.0, f13=2.0 (bit pattern 0x40000000)
    int modeCounter = lwsMode->gameModeSetCount;
    while (modeCounter != 0) {
        if (modeCounter < 1) {
            gameModeSet(1);
            modeCounter = lwsMode->gameModeSetCount + 1;
        } else {
            gameModeCls(1);
            modeCounter = lwsMode->gameModeSetCount - 1;
        }
        lwsMode->gameModeSetCount = modeCounter;
        modeCounter = lwsMode->gameModeSetCount;
    }
    void* targetObj = reinterpret_cast<void*>(static_cast<uintptr_t>(
        static_cast<uint32_t>(CAM_get_target_obj(reinterpret_cast<const int32_t*>(&controlBlock->camTarget)))));
    nico_playerSetAttentionHeadActFlag(targetObj, 0u);
    initCameraWorkStruct(reinterpret_cast<std::uint32_t*>(lwsMode));
}

inline bool itemLineWaits(std::int32_t onceFlag);  // omake/restored_items_backend.h

// Exact port of SCRFuncStartEventDemo (RETAIL GAMECORE 0x40218018)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F6890 -- f15 is read and passed to the creator as its 8(sp) word
// UPGRADED: restored_items, new_game_plus -- an item's line waits while the shrine part that holds it is leaving
// UPGRADED: mods -- SCRFuncStartEventDemo is hookable
// Reads a0..a3, t1..t3, the 0(sp) word and f12..f15 (t0 is never read). The tail jump moves them to
// createScrEventDemoManager's t0 = a1, t1 = (int)f13, t2 = 0(sp), t3 = (int)f14, 0(sp) = a3, 8(sp) = (int)f15.
inline void SCRFuncStartEventDemo(void* obj, int32_t flagId, int32_t lwsMode, int64_t spawnChild, uint32_t lwsRef,
                                  uint32_t bgmRef, uint32_t condRef, uint32_t condListRef, float duration,
                                  float activeFlagId, float clsFlagId, float gateFlags) {
    AOM_MOD_HOOK(SCRFuncStartEventDemo, obj, flagId, lwsMode, spawnChild, lwsRef, bgmRef, condRef, condListRef,
                 duration, activeFlagId, clsFlagId, gateFlags);
    if (flagId != 0 && _gameFlagChk(static_cast<uint32_t>(flagId)) != 0)
        return;
    if (itemLineWaits(flagId))
        return;
    const uint32_t objWord = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj));
    if (execCondition(objWord, condRef) == 0)
        return;

    const uint32_t lwsWord = *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(lwsRef));
    int32_t lwsContainer = 0;
    if ((lwsWord & ::kernel::ps2mem::kBackRefOffsetMask) != 0)
        lwsContainer = *reinterpret_cast<const int32_t*>(
            static_cast<uintptr_t>(lwsRef - (lwsWord & ::kernel::ps2mem::kBackRefOffsetMask)));
    int32_t lws = 0;
    if (lwsContainer != 0 && lwsContainer != DldSysUndefSymbol)
        lws = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(lwsContainer))->dataAdrs);

    const uint32_t bgmWord = *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(bgmRef));
    int32_t bgmContainer = 0;
    if ((bgmWord & ::kernel::ps2mem::kBackRefOffsetMask) != 0)
        bgmContainer = *reinterpret_cast<const int32_t*>(
            static_cast<uintptr_t>(bgmRef - (bgmWord & ::kernel::ps2mem::kBackRefOffsetMask)));
    int32_t bgm = 0;
    if (bgmContainer != 0 && bgmContainer != DldSysUndefSymbol) {
        const ::kernel::SheetHeader* const sheet =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(bgmContainer));
        bgm = static_cast<int32_t>(sheet->dataAdrs) +
              static_cast<int32_t>((bgmWord >> ::kernel::ps2mem::kBackRefIndexShift) &
                                   ::kernel::ps2mem::kBackRefIndexMask) *
                  static_cast<int32_t>(sheet->type->recordSize);
    }

    int32_t durationBits = 0;
    std::memcpy(&durationBits, &duration, sizeof durationBits);  // f12 passes through
    createScrEventDemoManager(durationBits, static_cast<int>(objWord), lws, lwsMode, bgm, flagId,
                              static_cast<int32_t>(activeFlagId), static_cast<int>(condListRef),
                              static_cast<int32_t>(clsFlagId), static_cast<int32_t>(spawnChild),
                              static_cast<int32_t>(gateFlags));
}

// Exact port of createScrDemoManager (PREVIEW GAMECORE 0x401FEF80):
// UPGRADED: mods -- createScrDemoManager is hookable
inline void createScrDemoManager(void* scriptObj) {
    AOM_MOD_HOOK(createScrDemoManager, scriptObj);
    extern int _gcCreateChildScriptObj(uint32_t p1, void* p2, uint32_t p3, uint32_t p4, int p5, int p6, uint32_t p7,
                                       void* p8);
    // Verified operands (LEG-10): real def/entry + name + work-base from the binary.
    _gcCreateChildScriptObj(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::scrDemoManagerFiber), scriptObj,
        ::kernel::rootPtn, 0x4000, 0, 4, static_cast<int>(cell::gamecore::strCreateScrDemoManager), scriptObj);
}

// Exact port of createScrEventDemoManager (RETAIL GAMECORE 0x40221D98)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FEFC0 -- 0x58-byte slots, the f15 word at +0x48, busy flag +0x54, pause-count guard 0x4022E558
// UPGRADED: coop -- a caption-only event demo (a hint) belongs to the player whose context started it
// UPGRADED: mods -- createScrEventDemoManager is hookable
inline void createScrEventDemoManager(int durationBits, int obj, int lws, int lwsMode, int bgm, int flagId,
                                      int64_t activeFlagId, int condList, int clsFlagId, int spawnChild,
                                      int gateFlags) {
    AOM_MOD_HOOK(createScrEventDemoManager, durationBits, obj, lws, lwsMode, bgm, flagId, activeFlagId, condList,
                 clsFlagId, spawnChild, gateFlags);
    if (eventDemoManagerCount() > 0)
        return;  // pauseEventDemoManger's count
    ScrEventDemoManager* const slots = eventDemoSlots();

    for (int i = 0; i < 2; ++i) {
        ScrEventDemoManager* const slot = &slots[i];
        if (slot->scriptObj == 0)
            continue;
        if (lws != 0) {
            if (slot->lws == lws)
                return;
        } else if (bgm != 0) {
            if (slot->bgm == bgm) {
                ::kernel::platform::coop::noteEventDemoAgain(i);
                return;
            }
        } else if (spawnChild != 0) {
            if (slot->spawnChild != 0) {
                if (slot->spawnChild == spawnChild)
                    ::kernel::platform::coop::noteEventDemoAgain(i);
                return;
            }
        }
    }

    ScrEventDemoManager* freeSlot = nullptr;
    for (int i = 0; i < 2; ++i) {
        ScrEventDemoManager* const slot = &slots[i];
        if (slot->scriptObj != 0 || slot->captionTask != 0)
            continue;
        slot->obj = obj;
        slot->lws = lws;
        slot->lwsMode = lwsMode;
        slot->bgm = bgm;
        slot->flagId = flagId;
        std::memcpy(&slot->duration, &durationBits, 4);  // swc1 f12
        slot->condList = condList;
        slot->clsFlagId = clsFlagId;
        slot->spawnChild = spawnChild;
        slot->gateFlags = gateFlags;
        slot->lwsDone = 0;
        slot->bgmWork = 0;
        slot->bgmStopped = 0;
        slot->elapsed = 0.0f;
        slot->activeFlagId = static_cast<int>(activeFlagId);
        slot->managerDeleted = 0;
        slot->captionTask = 0;
        slot->eyeCameraDisabled = 0;  // the beq's delay slot
        if (activeFlagId != 0) {
            extern void _gameFlagSet(int bit_index);
            _gameFlagSet(static_cast<int32_t>(activeFlagId));
        }
        freeSlot = slot;
        break;
    }
    if (freeSlot == nullptr)
        return;
    if (::kernel::platform::coop::playerObject(1) != 0) {
        const int owner = ::kernel::platform::coop::noteEventDemo(static_cast<int>(freeSlot - slots),
                                                                  lws == 0 && spawnChild != 0, spawnChild);
        std::fprintf(stderr, "[coop-hint] event demo slot %d: caption sheet %d, lws 0x%08x, obj 0x%08x -> %s\n",
                     static_cast<int>(freeSlot - slots), spawnChild, static_cast<unsigned>(lws),
                     static_cast<unsigned>(obj),
                     owner < 0    ? "both halves"
                     : owner == 0 ? "player 1's half"
                                  : "player 2's half");
    }

    const uint32_t parent = getNowExecEventScriptObj();
    extern int _gcCreateChildScriptObj(uint32_t p1, void* p2, uint32_t p3, uint32_t p4, int p5, int p6, uint32_t p7,
                                       void* p8);
    const int created = _gcCreateChildScriptObj(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::scrEventDemoManagerBody), freeSlot,
        ::kernel::rootPtn, 0x4000, 0, 4, static_cast<int>(cell::gamecore::strCreateScrEventDemoManager),
        reinterpret_cast<void*>(static_cast<intptr_t>(parent)));
    freeSlot->scriptObj = created;
    ::kernel::isysSetObjImmediateDeleteFunc(
        created, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
                     ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::searchAndNotify))));
}

}  // namespace gamecore

extern "C" void _SCRStartLWS(std::uint64_t handle, std::int32_t dur, std::int32_t mode, std::int32_t flags);

inline std::int32_t compel_end_lws_movie_mode_game_camera(void* cameraman);

namespace gamecore {

int SCRDeleteAllActiveScriptAnimationObj();

void _gameFlagCls(uint32_t);

inline void bgmPlay(float vol, char* bgmWork);  // audio/bgm_play.h, 0x4012CF98

int bgmStandby(uint32_t, uint32_t, uint32_t, uint32_t);

inline void gameflowBossEyeCameraDisable(int32_t enable);  // gameflow/gameflow_controls.h

inline int gcCreateScriptObj(void*, void*, int, int, int, int, void*);
inline void gameflowSetPauseEnable(int enable);
inline float getDemoBarFade();
inline void bgmStop(void* bgmWork, int32_t* callback, float fadeTime);
// Exact port of scrEventDemoManagerBody (RETAIL GAMECORE 0x40221610)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FEAE0 -- skip state in the slot (+0x50), pause/eye-camera gates (+0x48 bits, +0x4C), BGM fade-out and demo-bar wait at the end
// UPGRADED: mods -- scrEventDemoManagerBody is hookable
// UNRECOVERABLE: bgmStandby's argument split (four GPRs, no FP register set at the call) and
//   bgmPlay's (vol, handle) order -- PS2 EABI draws GPR and FP arguments from independent pools.
//   CHOICE: the shapes audio/bgm_play.h and st_opflow_lws_and_omake.h already define.
inline void scrEventDemoManagerBody(void* slotAddr) {
    AOM_MOD_HOOK(scrEventDemoManagerBody, slotAddr);
    using ::kernel::ps2mem::ps2ptr;

    const uint32_t w = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(slotAddr));  // s0
    ScrEventDemoManager* const slot = ps2ptr<ScrEventDemoManager>(w);
    const float& frameDelta = gcGlobal()->gameDelta;  // gcGlobalVar+0x180
    const float& gameClock = gcGlobal()->gameTime;    // gcGlobalVar+0x178
    const uint32_t& padButtons = ::manager::padManagerData()->state.pressed;
    const float kSkipFadeSecs = 0x1.999998p-2f;  // 0x3ECCCCCC
    const float kSkipBgmHold = 0x1.999998p-3f;   // 0x3E4CCCCC

    bool padSkip = false;  // s4
    bool fadeBgm = false;  // s6

    slot->skipped = 0;  // the beq's delay slot: runs before the null test
    if (w == 0)
        return;

    const auto skipCheck = [&] {
        if (padSkip && (padButtons & ::kernel::kIosPadStart) != 0) {
            if (slot->skipped == 0)
                fadeOut(kSkipFadeSecs, 1, 0);
            slot->skipped = 1;
        }
    };

    if ((slot->gateFlags & 1) != 0)
        gameflowSetPauseEnable(0);

    if (slot->bgm != 0) {
        fadeBgm = (slot->gateFlags & 2) == 0;
        int32_t handle;
        for (;;) {
            handle = bgmStandby(
                static_cast<uint32_t>(slot->bgm), 0u,
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::loadMotionRequestList), w);
            slot->bgmWork = handle;
            if (handle != 0)
                break;
            scrRun();
        }
        bgmPlay(100.0f, reinterpret_cast<char*>(static_cast<uintptr_t>(static_cast<uint32_t>(handle))));
    } else {
        slot->bgmStopped = 1;
    }

    if (slot->spawnChild != 0) {
        slot->captionReady = 0;
        slot->captionFinished = 0;
        const int32_t created = gcCreateScriptObj(
            ::kernel::ps2mem::ps2ptr<void>(
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::waitSheetAndShowCaption)),
            slotAddr, static_cast<int>(::kernel::rootPtn), 0x1000, 0, 10,
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStCaptionStream)));
        const int32_t ready = slot->captionReady;
        slot->captionTask = created;
        if (ready == 0) {
            do {
                scrRun();
            } while (slot->captionReady == 0);
        }
    }

    if (slot->flagId != 0)
        _gameFlagSet(slot->flagId);
    if (slot->clsFlagId != 0)
        _gameFlagCls(static_cast<uint32_t>(slot->clsFlagId));

    const uint32_t lwsSource = static_cast<uint32_t>(slot->lws);  // s1
    if (lwsSource != 0) {
        slot->eyeCameraDisabled = 1;
        gameflowBossEyeCameraDisable(1);
        scrRun();
        const int32_t mode = slot->lwsMode;
        const int32_t doneCell = (static_cast<uint32_t>(mode) ^ 5u) == 0
                                     ? 0
                                     : static_cast<int32_t>(reinterpret_cast<uintptr_t>(&slot->lwsDone));
        ::_SCRStartLWS(static_cast<uint64_t>(ps2ptr<::gamecore::GameObject>(lwsSource)->loadedObj), -1, mode, doneCell);
        padSkip = (slot->gateFlags & 1) == 0;
    } else {
        fadeBgm = false;
        slot->lwsDone = 1;
        padSkip = false;
    }

    const uint32_t condRef = static_cast<uint32_t>(slot->condList);
    const uint32_t packed = *ps2ptr<uint32_t>(condRef);
    const uint32_t back = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    const int32_t container = back != 0 ? *ps2ptr<int32_t>(condRef - back) : 0;
    int32_t conditionList = 0;
    if (container != 0 && container != static_cast<int32_t>(DldSysUndefSymbol)) {
        const ::kernel::SheetHeader* const sheet = ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(container));
        conditionList = static_cast<int32_t>(sheet->dataAdrs) +
                        static_cast<int32_t>((packed >> ::kernel::ps2mem::kBackRefIndexShift) &
                                             ::kernel::ps2mem::kBackRefIndexMask) *
                            static_cast<int32_t>(sheet->type->recordSize);
    }

    float elapsed;  // f1
    if (conditionList != 0) {
        for (;;) {
            if (execCondition(static_cast<uint64_t>(static_cast<uint32_t>(slot->obj)),
                              static_cast<uint64_t>(static_cast<uint32_t>(slot->condList))) == 0) {
                elapsed = slot->elapsed;
                break;
            }
            elapsed = slot->elapsed;
            if (slot->lwsDone != 0 || slot->skipped != 0)
                break;
            elapsed = elapsed + frameDelta;
            slot->elapsed = elapsed;
            scrRun();
            skipCheck();
        }
    } else if (slot->lwsDone != 0 || slot->skipped != 0) {
        elapsed = slot->elapsed;
    } else {
        float t = slot->elapsed;
        for (;;) {
            t = t + frameDelta;
            slot->elapsed = t;
            scrRun();
            skipCheck();
            if (slot->lwsDone != 0 || slot->skipped != 0)
                break;
            t = slot->elapsed;
        }
        elapsed = slot->elapsed;
    }

    if (elapsed < slot->duration && slot->skipped == 0) {
        for (;;) {
            slot->elapsed = elapsed + frameDelta;
            scrRun();
            skipCheck();
            elapsed = slot->elapsed;
            if (!(elapsed < slot->duration) || slot->skipped != 0)
                break;
        }
    }

    if (slot->spawnChild != 0 && slot->skipped == 0 && slot->captionFinished == 0) {
        do {
            scrRun();
            skipCheck();
        } while (slot->captionFinished == 0);
    }

    if (slot->lwsDone == 0 && slot->lws != 0) {
        ::_SCRStartLWS(
            static_cast<uint64_t>(ps2ptr<::gamecore::GameObject>(static_cast<uint32_t>(slot->lws))->loadedObj), -1, 1,
            0);
        slot->lwsDone = 1;
    }

    if (slot->skipped != 0) {
        ::compel_end_lws_movie_mode_game_camera(get_main_cameraman());
        SCRDeleteAllActiveScriptAnimationObj();
        scrRun();
        if (slot->bgmWork != 0 && (slot->spawnChild != 0 || fadeBgm)) {
            bgmStop(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(slot->bgmWork))), nullptr,
                    5.0f);
            slot->bgmWork = 0;
            slot->bgmStopped = 1;
        }
        const float start = gameClock;  // f20
        if (start - start < kSkipBgmHold) {
            do {
                scrRun();
            } while (gameClock - start < kSkipBgmHold);
        }
        fadeIn(1.0f, 0, 0);
    }

    if (slot->eyeCameraDisabled != 0) {
        slot->eyeCameraDisabled = 0;
        gameflowBossEyeCameraDisable(0);
    }
    const int32_t gates = slot->gateFlags;
    if ((gates & 1) != 0) {
        slot->gateFlags = gates & ~1;
        gameflowSetPauseEnable(1);
    }

    if (slot->bgmStopped == 0 && fadeBgm) {
        while (getDemoBarFade() == 0.0f)
            scrRun();
        if (slot->bgmStopped != 0) {  // 0x40221C00 beql: the stop runs only once +0x1C is already set
            bgmStop(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(slot->bgmWork))), nullptr,
                    1.0f);
            slot->bgmStopped = 1;
        }
    }

    if (slot->activeFlagId != 0)
        _gameFlagCls(static_cast<uint32_t>(slot->activeFlagId));
    while (slot->bgmStopped == 0)
        scrRun();
}

// Exact port of SCRFuncActiveDemoStandby (PREVIEW GAMECORE 0x402087C8):
// UPGRADED: mods -- SCRFuncActiveDemoStandby is hookable
inline void SCRFuncActiveDemoStandby(uint32_t* demoRef) {
    AOM_MOD_HOOK(SCRFuncActiveDemoStandby, demoRef);
    uint32_t relOffset = *demoRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int demoSheet;

    if (relOffset == 0) {
        demoSheet = 0;
    } else {
        demoSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(demoRef) - relOffset);
    }

    int demoRecord;
    if ((demoSheet == 0) || (static_cast<uint32_t>(demoSheet) == DldSysUndefSymbol)) {
        demoRecord = 0;
    } else {
        const ::kernel::SheetHeader* const sheet =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(demoSheet));
        int objBase = static_cast<int>(sheet->dataAdrs);
        int objTable = static_cast<int>(sheet->type->recordSize);
        uint32_t index = (*demoRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        demoRecord = objBase + index * objTable;
    }

    activeDemoStandby(demoRecord);
}

// Exact port of SCRFuncActiveDemoCancel (PREVIEW GAMECORE 0x40208838):
// UPGRADED: mods -- SCRFuncActiveDemoCancel is hookable
inline void SCRFuncActiveDemoCancel(uint32_t* demoRef) {
    AOM_MOD_HOOK(SCRFuncActiveDemoCancel, demoRef);
    uint32_t relOffset = *demoRef & ::kernel::ps2mem::kBackRefOffsetMask;
    int demoSheet;

    if (relOffset == 0) {
        demoSheet = 0;
    } else {
        demoSheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(demoRef) - relOffset);
    }

    int demoRecord;
    if ((demoSheet == 0) || (static_cast<uint32_t>(demoSheet) == DldSysUndefSymbol)) {
        demoRecord = 0;
    } else {
        const ::kernel::SheetHeader* const sheet =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(demoSheet));
        int objBase = static_cast<int>(sheet->dataAdrs);
        int objTable = static_cast<int>(sheet->type->recordSize);
        uint32_t index = (*demoRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        demoRecord = objBase + index * objTable;
    }

    activeDemoCancel(demoRecord);
}

// Exact port of SCRFuncActiveDemoStart (PREVIEW GAMECORE 0x402088A8):
// UPGRADED: mods -- SCRFuncActiveDemoStart is hookable
inline void SCRFuncActiveDemoStart(uint32_t* scriptContext) {
    AOM_MOD_HOOK(SCRFuncActiveDemoStart, scriptContext);
    uint32_t demoId = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(scriptContext));  // 402088b8
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            demoId = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                     tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    activeDemoStart(demoId);  // 0x40208910 j
}

// Exact port of demo_PlayerDeathEffectStart (RETAIL GAMECORE 0x4014F178)
// UPGRADED: mods -- demo_PlayerDeathEffectStart is hookable
inline void demo_PlayerDeathEffectStart() {
    AOM_MOD_HOOK(demo_PlayerDeathEffectStart);
    ::manager::setBossDeathEffect(2048, 2048, __builtin_bit_cast(float, 0x3CBE60A0u));  // f12, 4014f17c..84
}

// Exact port of demo_PlayerDeathEffectEnd (RETAIL GAMECORE 0x4014F1A0)
// UPGRADED: mods -- demo_PlayerDeathEffectEnd is hookable
inline void demo_PlayerDeathEffectEnd() {
    AOM_MOD_HOOK(demo_PlayerDeathEffectEnd);
    ::manager::endBossDeathEffect();
}
}  // namespace gamecore
