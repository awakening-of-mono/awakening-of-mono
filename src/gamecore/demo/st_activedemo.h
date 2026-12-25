#pragma once
#include "demo_common.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../../manager/character/script_class_struct.h"

namespace gamecore {

// st_activedemo's cells, sect-11 +0x4E64..+0x4E78.
constexpr uint32_t kActiveDemoStarter = cell::gamecore::activeDemoStarter;
constexpr uint32_t kActiveDemoRecordsBase = cell::gamecore::activeDemoRecordsBase;
constexpr uint32_t kActiveDemoRecordsLast = cell::gamecore::activeDemoRecordsLast;
constexpr uint32_t kActiveDemoRecordsCursor = cell::gamecore::activeDemoRecordsCursor;  // the first actor record
constexpr uint32_t kActiveDemoRecordBound = cell::gamecore::activeDemoRecordBound;      // the actor record count
constexpr uint32_t kActiveDemoSpeed = cell::gamecore::activeDemoSpeed;

extern uint32_t getActivedemoStage();  // 0x4010E148

// Exact port of chkActiveDemoStart (PREVIEW GAMECORE 0x4010E158)
// UPGRADED: mods -- chkActiveDemoStart is hookable
inline uint32_t chkActiveDemoStart() {
    AOM_MOD_HOOK(chkActiveDemoStart);
    return g_activeDemoFlags & 1;
}

inline void scriptObjTeardown(void* unusedCtx, uint32_t* work);
extern "C" void aomcc_activeDemo_execUserCallback(uint32_t ps2CodeWord);  // link_bridges.h

// Exact port of st_activedemo (RETAIL GAMECORE 0x401310E0), unnamed FUN_401310e0
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012D2C8 -- waits for chkActiveDemoStart after the boot, the speed cell, a 0-record fallback to SCRGetFirstObj, no finish test, skip fades or w[3] call
// UPGRADED: mods -- st_activedemo is hookable
inline void st_activedemo(uint32_t* demoTaskData) {
    AOM_MOD_HOOK(st_activedemo, demoTaskData);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    auto resolve = [undef](uint32_t ref) {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        return (base != 0 && base != undef) ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                            : 0u;
    };
    int32_t* const starter = ps2ptr<int32_t>(kActiveDemoStarter);
    int32_t* const recordsBase = ps2ptr<int32_t>(kActiveDemoRecordsBase);
    int32_t* const recordsLast = ps2ptr<int32_t>(kActiveDemoRecordsLast);
    int32_t* const recordsCursor = ps2ptr<int32_t>(kActiveDemoRecordsCursor);
    int32_t* const recordBound = ps2ptr<int32_t>(kActiveDemoRecordBound);
    float* const speed = ps2ptr<float>(kActiveDemoSpeed);

    const uint64_t ctx = static_cast<uint64_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread()));  // s6
    uint8_t* const ctxP = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctx));

    const uint32_t hop1 = resolve(getActivedemoStage() + 4u);
    const uint32_t hop2 = resolve(hop1);
    const uint32_t hop3 = resolve(hop2 + 4u);
    *starter = static_cast<int32_t>(ps2ptr<::gamecore::GameObject>(hop3)->loadedObj);
    const uint32_t hop4 = resolve(hop3);
    const uint32_t demoObj = resolve(hop4 + 0x30u);
    const uint32_t base = resolve(demoObj + offsetof(::gamecore::SDemoStationedData, motOrient));
    int32_t count = 0;  // the container's element count, from the same reference
    {
        const uint32_t ref = demoObj + offsetof(::gamecore::SDemoStationedData, motOrient);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t c = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (c != 0 && c != undef)
            count = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(c)->count);
    }
    *recordsLast = static_cast<int32_t>(base) + count * 12 - 12;
    *speed = ps2ptr<::gamecore::SDemoStationedData>(demoObj)->playSpeed;
    *recordBound = count < 2 ? 0 : count - 2;
    *recordsCursor = static_cast<int32_t>(base) + 12;
    *recordsBase = static_cast<int32_t>(base);  // the delay slot of the call below
    demoManBootRequest(*starter);
    while (demoManBootChk(*starter) != 1)
        ::gamecore::scrRun();
    while (chkActiveDemoStart() == 0)
        ::gamecore::scrRun();

    void* const cameraObj = get_main_cameraman_camera_obj();
    ::manager::LayoutClass* lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)))));
    demoTaskData[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(PlayDemoCameraOrient(
        *speed, cameraObj, *recordsBase + 4, static_cast<int32_t>(lc->posPtr.addr), ctxP, *starter)));
    ::begin_stream_lws_movie_playing_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));

    for (int32_t i = 0; i < *recordBound; ++i) {
        const uint32_t record = static_cast<uint32_t>(*recordsCursor) + static_cast<uint32_t>(i) * 12u;
        const uint32_t resolved = resolve(record + 8u);
        const uint32_t charObj =
            resolved != 0 ? ps2ptr<::gamecore::GameObject>(resolved)->loadedObj
                          : static_cast<uint32_t>(::gamecore::SCRGetFirstObj(
                                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))));
        ps2ptr<::manager::ScriptCharacterClass>(
            reinterpret_cast<uintptr_t>(::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(charObj))))
            ->externalControl = 1;
        lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
            reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)))));
        SetCharacterObjDemoMotionMode(0, charObj, record + 4u, lc->posPtr.addr);
        isysAddGroupWithLinkParam(charObj, demoTaskData[0], 0, 0);
    }

    lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)))));
    demoTaskData[1] = static_cast<uint32_t>(_SCRStartLwsDemoOrient(
        demoTaskData[0], static_cast<uint32_t>(*recordsLast + 4), lc->posPtr.addr, static_cast<uint32_t>(ctx)));
    demoManStart(static_cast<uint64_t>(static_cast<uint32_t>(*starter)), demoTaskData[0]);
    ::manager::SetScriptObjDeleteCallBackFunc(
        ctxP, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::scriptObjTeardown),
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(demoTaskData)));

    while (CheckDemoCameraOrientFinished(ps2ptr<const char>(demoTaskData[0])) == 0) {
        if (demoscrCheckDemoCutSkip() &&
            demoManChkLoadFinish(static_cast<uint64_t>(static_cast<uint32_t>(*starter))) != 0)
            demoManSkip(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(*starter)),
                        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(demoTaskData[0])));
        ::gamecore::scrRun();
    }

    scriptObjTeardown(ctxP, demoTaskData);  // inlined at 0x40131634..0x40131744
    ::manager::SetScriptObjDeleteCallBackFunc(ctxP, 0u, 0u);
}

// Exact port of scriptObjTeardown (RETAIL GAMECORE 0x401317A0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012D110 -- no motion shift or control change, no demoManEnd (active_demo_end does it); an unresolved record falls back to the first gcGlobalVar+0x2B4 object
// UPGRADED: mods -- scriptObjTeardown is hookable
inline void scriptObjTeardown(void* unusedCtx, uint32_t* work) {
    AOM_MOD_HOOK(scriptObjTeardown, unusedCtx, work);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);

    const int32_t* const recordBound = ps2ptr<int32_t>(kActiveDemoRecordBound);
    if (*recordBound > 0) {
        int32_t recIdx = 0;
        int32_t scanOffset = 0;
        do {
            const uint32_t ref = static_cast<uint32_t>(*ps2ptr<int32_t>(kActiveDemoRecordsCursor) + scanOffset) + 8u;
            scanOffset += 12;
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            const uint32_t objPtr = (base != 0 && base != undef)
                                        ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                              tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                        : 0u;
            const uint32_t charObjId =
                objPtr != 0 ? ps2ptr<::gamecore::GameObject>(objPtr)->loadedObj
                            : static_cast<uint32_t>(::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
                                  reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))));
            recIdx++;
            SetCharacterObjDemoMotionMode(0, charObjId, 0, 0);
            ::manager::ScriptCharacterClass* const aiWork = ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(
                reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(charObjId))));
            aiWork->externalControl = 0;
        } while (recIdx < *recordBound);
    }

    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(work[1]));
    FinishDemoCameraOrient(reinterpret_cast<void*>(static_cast<uintptr_t>(work[0])));
    ::end_stream_lws_movie_playing_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));
    activedemoflowDemoEnd();
    if (work[2] != 0)
        aomcc_activeDemo_execUserCallback(work[2]);
}

// Exact port of active_demo_end (RETAIL GAMECORE 0x40131780)
// UPGRADED: mods -- active_demo_end is hookable
inline void active_demo_end() {
    AOM_MOD_HOOK(active_demo_end);
    demoManEnd(static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(kActiveDemoStarter)));
}

}  // namespace gamecore
