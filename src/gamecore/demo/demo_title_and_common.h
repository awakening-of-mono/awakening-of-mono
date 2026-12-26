#pragma once
#include "demo_common_decls.h"
#include "demo_camera_orient_work_struct.h"
#include "demo_man_work_struct.h"
#include "demo_sequence_data_struct.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/memory/ios_malloc.h"        // kernel::iosMallocAlign — demo_title's 32-bit-addressable
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_struct.h"
// title-active handshake cell (0x401b1708 t0 = &cell)
#include "../../debug/debug_hooks_backend.h"
#include "../../manager/input/pad_manager_data.h"

namespace gamecore {

// GAMECORE anon .bss+0x1B780, de-fused from the shared lost-relocation placeholder.
// NAMESPACE scope on purpose (a block-scope `extern` does not pull in a later inline's COMDAT
// under MSVC). Definition and the full reloc/carry derivation: src/link/link_globals.cpp.
extern int32_t gDemoTitleStateB780;

// Exact port of demo_title (RETAIL GAMECORE 0x401C7D68)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B1490 -- titleWaitTime holds the title (pad re-arms it), titleDemoFinishFlag cleared, the menu runs until after the end sequence
// UPGRADED: mods -- demo_title is hookable
inline void demo_title() {
    AOM_MOD_HOOK(demo_title);
    using ::kernel::ps2mem::ps2ptr;
    constexpr uint32_t kTitleWaitTime = cell::gamecore::titleWaitTime;
    constexpr uint32_t kTitleDemoFinishFlag = cell::gamecore::titleDemoFinishFlag;
    auto starterId = [] { return *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(g_demoStarterTitle) + 8); };

    const int demoId = starterId();
    uint64_t ctx =
        static_cast<uint64_t>(static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    void* demoData = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x3b))));
    ::manager::ScriptLayoutClass* mgr = ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    mgr->workPartition = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(demoData));
    SetScriptLayoutObjLetterProcMode(ctx, 1);
    mgr = ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    uint32_t* taskData = (uint32_t*)_SCRMallocAlign(demoData, 8, 0x10);
    mgr->work = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData));

    *ps2ptr<int32_t>(kTitleDemoFinishFlag) = 0;
    demoManBootRequest(demoId);
    while (demoManBootChk(demoId) != 1) {
        ::gamecore::scrRun();
    }
    while (opflowChkTitleDemoStart() == 0) {
        ::gamecore::scrRun();
    }
    while (*reinterpret_cast<uint32_t*>(&gcGlobal()->pauseGame) != 0) {
        ::gamecore::scrRun();
    }

    ::gamecore::fadeIn(1.0f, 0, 0);

    void* cameraObj = ::gamecore::get_main_cameraman_camera_obj();
    ::manager::LayoutClass* data = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    // The playback speed: +0x10 of the record GetScriptLayoutClass(starter)+0x2DC names, 1.0 when none.
    float orientSpeed = 1.0f;
    {
        const ::manager::ScriptLayoutClass* const starterLc =
            ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(starterId())));
        const uint32_t ref = static_cast<const uint32_t>(starterLc->paramRef);
        if (ref != 0) {
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            uint32_t speedRec = 0;
            if (base != 0 && base != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
                speedRec = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            orientSpeed = ps2ptr<::gamecore::SDemoStationedData>(speedRec)->playSpeed;
        }
    }
    uint32_t orient = (uint32_t)reinterpret_cast<uintptr_t>(PlayDemoCameraOrient(
        orientSpeed, cameraObj, static_cast<int32_t>(SDemoStationedMotOriData_TITLEDEMO_CAMERA) + 4,
        static_cast<int32_t>(data->posPtr.addr), reinterpret_cast<void*>(static_cast<uintptr_t>(ctx)), starterId()));
    *taskData = orient;

    ::begin_stream_lws_movie_playing_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));

    // The two participants, unrolled, with no test on the object or its class; the +0x1204 store
    // sits in GetLayoutClass's delay slot.
    for (const uint32_t type :
         {static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)),
          static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))}) {
        void* const obj = reinterpret_cast<void*>(static_cast<uintptr_t>(::gamecore::SCRGetFirstObj(type)));
        ps2ptr<::manager::ScriptCharacterClass>(reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(
                                                    ps2ptr<uint8_t>(reinterpret_cast<uintptr_t>(obj)))))
            ->externalControl = 1;
        ::manager::LayoutClass* d2 = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
        SetCharacterObjDemoMotionMode(
            0, reinterpret_cast<uint64_t>(obj),
            (type == static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))
                 ? SDemoStationedMotOriData_TITLEDEMO_PLAYER
                 : SDemoStationedMotOriData_TITLEDEMO_HORSE) +
                4,
            d2->posPtr.addr);
        isysAddGroupWithLinkParam(reinterpret_cast<uint64_t>(obj), *taskData, 0, 0);
    }

    data = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    taskData[1] = (uint32_t)_SCRStartLwsDemoOrient(*taskData, SDemoStationedMotOriData_TITLEDEMO_LWS + 4,
                                                   data->posPtr.addr, static_cast<uint32_t>(ctx));

    demoManStart(static_cast<uint64_t>(static_cast<uint32_t>(starterId())), *taskData);
    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctx)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::endDemoSequence),
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData)));
    *ps2ptr<float>(kTitleWaitTime) = 0.0f;

    // The menu's running flag is a word of this frame (sp+0) in the binary; the host needs it
    // 32-bit addressable.
    static std::uint32_t* const titleActiveCell =
        static_cast<std::uint32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, sizeof(std::uint32_t), 16));
    if (titleActiveCell == nullptr)
        return;
    *titleActiveCell = 1;
    _SCRStartSpriteMenuAnim(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptSpriteMenuObjDef_SPRITE_TITLE")),
        static_cast<int>(ctx), nullptr, nullptr, titleActiveCell, nullptr);
    gDemoTitleStateB780 = 0;

    while (true) {
        if (*titleActiveCell != 0) {
            float& wait = *ps2ptr<float>(kTitleWaitTime);
            if ((::manager::padManagerData()->state.held &
                 (::kernel::kIosPadCross | ::kernel::kIosPadUp | ::kernel::kIosPadDown)) != 0)
                wait = 30.0f;
            if (0.0f < wait)
                wait -= gcGlobal()->gameDelta;
            const int abortResult = opflowChkAbort();
            gDemoTitleStateB780 = abortResult;
            if (abortResult != 0 || (CheckDemoCameraOrientFinished(
                                         ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(*taskData))) != 0 &&
                                     wait <= 0.0f))
                break;
        }
        ::gamecore::scrRun();
    }
    endDemoSequence(ctx, taskData);
    *titleActiveCell = 0;  // the delay slot of the call below
    ::manager::SetScriptObjDeleteCallBackFunc(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctx)), 0u, 0u);
}

void initStageDataLoader(uintptr_t taskData, uintptr_t subThread);

int stagemanager_getStageNumberWithStageDataStrptr(const uint32_t* strptr);

inline void initStageDataLoader(uintptr_t taskData, uintptr_t subThread);
inline int stagemanager_getStageNumberWithStageDataStrptr(const uint32_t* strptr);
// Exact port of demo_common (RETAIL GAMECORE 0x401D49F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B7150 -- the manager is clocked by the orient work (+0x48); work 0x54
// bytes; an unloaded segment at the cut boundary stops the scheduler until it loads
// UPGRADED: mods -- demo_common is hookable
inline void demo_common() {
    AOM_MOD_HOOK(demo_common);
    extern float averagePackedInt16Values(uintptr_t recAddr, int32_t* count);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);

    void* self = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    void* demoData = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 135))));
    ::manager::ScriptLayoutClass* lc = ::manager::GetScriptLayoutClass(static_cast<uint8_t*>(self));
    lc->workPartition = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(demoData));
    SetScriptLayoutObjLetterProcMode(reinterpret_cast<uint64_t>(self), 1);
    lc = ::manager::GetScriptLayoutClass(static_cast<uint8_t*>(self));
    uint8_t* d = reinterpret_cast<uint8_t*>(_SCRMallocAlign(demoData, 0x54, 0x10));
    lc->work = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(d));
    std::memset(d, 0, 0x54);

    DemoManWork* const dw = reinterpret_cast<DemoManWork*>(d);
    auto decode = [undef](uint32_t ref) -> int32_t {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base == 0 || base == undef)
            return 0;
        return static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
    };

    while (dw->bootRequest == 0)
        ::gamecore::scrRun();
    initStageDataLoader(reinterpret_cast<uintptr_t>(d), reinterpret_cast<uintptr_t>(self));
    dw->bootReady = 1;
    while (dw->startRequest == 0)
        ::gamecore::scrRun();
    int32_t state4Counter = 0;     // s2
    dw->state = kDemoManLoadNext;  // 0x401D4AD8, the bne's delay slot: stored on both paths
    if (dw->endRequest != 0)
        return;

    // sp+0 the load status, sp+4 the segment's cut count. HOST EQUIVALENT (32-bit-handle boundary):
    // the status goes into the sheet request record as a PS2 word, so it is backed by the low-4GB arena.
    const std::uintptr_t spCell = ::kernel::ps2mem::createPartition(0x10, 0x10);
    int32_t* const sp = reinterpret_cast<int32_t*>(spCell);
    sp[0] = 0;
    sp[1] = 0;
    auto loaded = [sp]() { return (static_cast<uint32_t>(sp[0]) - 0xdeafu) < 2u; };
    do {
        const uint32_t orient = static_cast<uint32_t>(dw->orientWork);
        const float prevClock = dw->frame;
        const float clock = ps2ptr<::gamecore::DemoCameraOrientWork>(orient)->clock;
        dw->frame = clock;
        const float step = (clock - prevClock) / 30.0f;
        dw->orientCutIndex = ps2ptr<::gamecore::DemoCameraOrientWork>(orient)->cutCount;
        switch (static_cast<uint32_t>(dw->state)) {
        case kDemoManLoadNext: {
            const int32_t sn = stagemanager_getStageNumberWithStageDataStrptr(reinterpret_cast<const uint32_t*>(
                static_cast<uintptr_t>(static_cast<uint32_t>(dw->cutRec) +
                                       static_cast<uint32_t>(offsetof(::gamecore::SDemoSequenceData, stageRef)))));
            dw->cutSegment2 = sn;
            if (sn <= 0) {
                dw->state = kDemoManLastCut;
            } else {
                sheetMgrLoadSegmentIndex(0, sn, sp);
                dw->state = kDemoManLoading;
            }
            break;
        }
        case kDemoManLoading:
            if (loaded()) {
                const float dur = averagePackedInt16Values(
                    static_cast<uintptr_t>(static_cast<uint32_t>(
                        decode(static_cast<uint32_t>(dw->cutRec) +
                               static_cast<uint32_t>(offsetof(::gamecore::SDemoSequenceData, nextSequence))))),
                    &sp[1]);
                dw->nextCutTime = dur;
                dw->state = kDemoManLoaded;
                dw->startCount = dw->startCount + 1;
                dw->loadedCutCount = dw->loadedCutCount + sp[1];
                dw->endTime = dw->endTime + dur;
            } else if (dw->cutEndTime <= dw->elapsedTime + 1.0f) {
                PauseGame(1);
                while (!loaded()) {
                    ::kernel::ischedStop();
                    DelayThread(1000000);
                    ::kernel::ischedRestart();
                }
                ReleaseGame(1);
            }
            break;
        case kDemoManCutSwapped:
            dw->state = kDemoManSettle;
            state4Counter = 0;
            break;
        case kDemoManSettle:
            if (state4Counter++ >= 3)  // 0x401D4CE4: the increment is the bne's delay slot
                dw->state = kDemoManUnloadPrev;
            break;
        case kDemoManUnloadPrev:
            sheetMgrUnloadSegmentIndex(0, dw->cutSegment2, 0);
            dw->cutSegment2 = 0;
            dw->state = kDemoManLoadNext;
            break;
        default:
            break;
        }

        const float cutEnd = dw->cutEndTime;
        const float elapsed = dw->elapsedTime + step;
        dw->elapsedTime = elapsed;
        dw->time = dw->time + step;
        dw->gameTime = dw->gameTime + gcGlobal()->gameDelta;  // gcGlobalVar+0x180; the bc1f's delay slot
        if (cutEnd <= elapsed) {
            const int32_t s = dw->state;
            if (s == kDemoManLoaded) {
                const int32_t nextCut =
                    decode(static_cast<uint32_t>(dw->cutRec) +
                           static_cast<uint32_t>(offsetof(::gamecore::SDemoSequenceData, nextSequence)));
                const int32_t prev = dw->cutSegment1;
                dw->cutSegment1 = dw->cutSegment2;
                dw->cutSegment2 = prev;
                dw->cutRec = nextCut;
                dw->elapsedTime = elapsed - cutEnd;
                dw->cutEndTime = dw->nextCutTime;
                dw->state = kDemoManCutSwapped;
            } else if (s == kDemoManLastCut) {
                dw->endRequest = 1;
            }
        }
        ::gamecore::scrRun();
    } while (dw->endRequest == 0);
}
}  // namespace gamecore
