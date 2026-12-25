#pragma once
#include "demo_common_decls.h"
#include "demo_camera_orient_work_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_struct.h"

namespace gamecore {

// Exact port of demoBattleDeleteCallback (RETAIL GAMECORE 0x4015EF98)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40158468 -- no motion shift or control change; an unresolved record falls back to the first gcGlobalVar+0x2B4 object
// UPGRADED: mods -- demoBattleDeleteCallback is hookable
inline void demoBattleDeleteCallback(std::uintptr_t unusedCtx, std::uint32_t* demoTaskData) {
    AOM_MOD_HOOK(demoBattleDeleteCallback, unusedCtx, demoTaskData);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);
    std::int32_t* const demoWorkHandle = &demoBattleStarter();
    std::int32_t* const recordBase = &demoBattleRecordsCursor();
    std::int32_t* const recordCount = &demoBattleObjBound();
    std::int32_t* const finishResult = &demoBattleFinishResult();

    const std::int32_t demoEndArg =
        ps2ptr<::gamecore::DemoCameraOrientWork>(demoTaskData[0])->cutCount + 1;  // sp+0, stored in the blez delay slot

    if (*recordCount > 0) {
        std::int32_t i = 0;
        std::int32_t off = 0;
        do {
            const std::uint32_t ref = static_cast<std::uint32_t>(*recordBase + off) + 8u;
            off += 12;
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
            const std::uint32_t resolved = (base != 0 && base != undef)
                                               ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                     tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                               : 0u;
            const std::uint32_t charObj =
                resolved != 0 ? ps2ptr<::gamecore::GameObject>(resolved)->loadedObj
                              : static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
                                    reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))));
            ++i;
            SetCharacterObjDemoMotionMode(0u, charObj, 0u, 0u);
            ::manager::GetScriptCharacterClass(ps2ptr<std::uint8_t>(charObj))->externalControl = 0;
        } while (i < *recordCount);
    }

    ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(demoTaskData[1]));
    FinishDemoCameraOrient(reinterpret_cast<void*>(static_cast<std::uintptr_t>(demoTaskData[0])));
    ::end_stream_lws_movie_playing_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));
    demoManEnd(static_cast<std::uint32_t>(*demoWorkHandle));
    jumphokoraflowDemoEnd(*finishResult != 0 ? static_cast<std::uint32_t>(demoEndArg) : 0u);  // movz a0,zero,v1
}

// Exact port of demo_battle (RETAIL GAMECORE 0x4015F128)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40158628 -- the orient speed held in sect-11 +0x745C, and an actor record that resolves to 0 falls back to the first gcGlobalVar+0x2B4 object
// UPGRADED: mods -- demo_battle is hookable
inline void demo_battle() {
    AOM_MOD_HOOK(demo_battle);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    auto resolve = [undef](uint32_t ref) {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        return (base != 0 && base != undef) ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                            : 0u;
    };
    const uint64_t ctx = static_cast<uint64_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread()));
    void* demoData = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x3b))));
    ::manager::ScriptLayoutClass* mgr = ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    mgr->workPartition = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(demoData));
    SetScriptLayoutObjLetterProcMode(ctx, 1);
    mgr = ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    uint32_t* const taskData = static_cast<uint32_t*>(_SCRMallocAlign(demoData, 8, 0x10));
    mgr->work = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData));

    // sect-11 +0x7444..+0x745C
    int32_t* const starterHandle = &demoBattleStarter();
    int32_t* const recordBaseCell = &demoBattleRecordsBase();
    int32_t* const recordLastCell = &demoBattleRecordsLast();
    int32_t* const recordCursorCell = &demoBattleRecordsCursor();
    int32_t* const objLoopBoundCell = &demoBattleObjBound();
    int32_t* const finishResultCell = &demoBattleFinishResult();
    float* const speedCell = &demoBattleSpeed();

    const uint32_t stageData = static_cast<uint32_t>(g_stageDataBase[4]);  // SH_StageDataDEFAULT+0x10
    *finishResultCell = 0;                                                 // the delay slot of the call below
    int info0;
    int info1[3];
    jumphokoraGetDemoInfo(reinterpret_cast<uint32_t*>(&info0), reinterpret_cast<uint32_t*>(info1));

    const uint32_t entry1 = resolve(stageData + static_cast<uint32_t>(info0) * 0x14u + 4u);
    const uint32_t entry2 = resolve(entry1);
    const uint32_t entry3 = resolve(entry2 + 4u);
    *starterHandle = static_cast<int32_t>(ps2ptr<::gamecore::GameObject>(entry3)->loadedObj);
    const uint32_t entry4 = resolve(entry3);
    const uint32_t demoObj = resolve(entry4 + 0x30u);
    const uint32_t recordBase = resolve(demoObj + offsetof(::gamecore::SDemoStationedData, motOrient));
    int32_t recordCount = 0;  // the container's element count, from the same reference
    {
        const uint32_t ref = demoObj + offsetof(::gamecore::SDemoStationedData, motOrient);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t c = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (c != 0 && c != undef)
            recordCount = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(c)->count);
    }
    *recordLastCell = static_cast<int32_t>(recordBase) + recordCount * 12 - 12;
    *speedCell = ps2ptr<::gamecore::SDemoStationedData>(demoObj)->playSpeed;
    *objLoopBoundCell = recordCount < 2 ? 0 : recordCount - 2;
    *recordCursorCell = static_cast<int32_t>(recordBase) + 12;
    *recordBaseCell = static_cast<int32_t>(recordBase);  // the delay slot of the call below
    demoManBootRequest(*starterHandle);
    while (demoManBootChk(*starterHandle) != 1)
        ::gamecore::scrRun();
    while (jumphokoraflowDemoStart() == 0)
        ::gamecore::scrRun();

    void* const cameraObj = ::gamecore::get_main_cameraman_camera_obj();
    ::manager::LayoutClass* data = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    taskData[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        PlayDemoCameraOrient(*speedCell, cameraObj, *recordBaseCell + 4, static_cast<int32_t>(data->posPtr.addr),
                             reinterpret_cast<void*>(static_cast<uintptr_t>(ctx)), *starterHandle)));
    ::begin_stream_lws_movie_playing_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));

    for (int32_t i = 0; i < *objLoopBoundCell; ++i) {
        const uint32_t record = static_cast<uint32_t>(*recordCursorCell) + static_cast<uint32_t>(i) * 12u;
        const uint32_t resolved = resolve(record + 8u);
        const uint32_t charObj =
            resolved != 0 ? ps2ptr<::gamecore::GameObject>(resolved)->loadedObj
                          : static_cast<uint32_t>(::gamecore::SCRGetFirstObj(
                                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))));
        ::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(charObj))->externalControl = 1;
        data = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
        SetCharacterObjDemoMotionMode(0, charObj, record + 4u, data->posPtr.addr);
        isysAddGroupWithLinkParam(charObj, taskData[0], 0, 0);
    }

    data = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    taskData[1] = static_cast<uint32_t>(
        _SCRStartLwsDemoOrient(taskData[0], *recordLastCell + 4, data->posPtr.addr, static_cast<uint32_t>(ctx)));
    demoManStart(static_cast<uint64_t>(static_cast<uint32_t>(*starterHandle)), taskData[0]);
    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctx)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::demoBattleDeleteCallback),
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData)));

    while (CheckDemoCameraOrientFinished(ps2ptr<const char>(taskData[0])) == 0) {
        const bool finishResult = demoscrCheckDemoFinish(0);
        *finishResultCell = finishResult;  // the beq's delay slot: stored on both arms
        if (finishResult)
            break;
        if (demoscrCheckDemoCutSkip() != 0 && demoManChkLoadFinish(*starterHandle) != 0)
            demoManSkip(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(*starterHandle)),
                        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(taskData[0])));
        ::gamecore::scrRun();
    }

    if (info1[0] != 0 || *finishResultCell != 0)
        fadeOut(1.0f, 1, 0);

    demoBattleDeleteCallback(static_cast<std::uintptr_t>(ctx), taskData);
    ::manager::SetScriptObjDeleteCallBackFunc(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctx)), 0u, 0u);
}
}  // namespace gamecore
