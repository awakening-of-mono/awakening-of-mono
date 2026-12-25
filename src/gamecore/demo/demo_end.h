#pragma once
#include <cstring>
#include "demo_camera_orient_work_struct.h"
#include "demo_common_decls.h"
#include "../../manager/input/pad_manager_data.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace manager {
// 0x40243a98 / 0x4024CEF8.  The relocations spell these PascalCase, but the ported bodies
// are camelCase and
// inline -- a PascalCase declaration would name nothing.
inline void SetCharacterObjScriptKeyEnableFlagOnDemoOrient(uint8_t* obj, uint8_t flag);
inline void CharaCtrlSetOutsideScriptCtrlStatus(uint8_t* obj, int bitIndex);
}

namespace gamecore {

// Exact port of demo_last_battle1 (RETAIL GAMECORE 0x40131920)
// UPGRADED: mods -- demo_last_battle1 is hookable
inline void demo_last_battle1() {
    AOM_MOD_HOOK(demo_last_battle1);
    uint64_t ctx =
        static_cast<uint64_t>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
    void* demoData = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x43))));
    ::manager::ScriptLayoutClass* mgr =
        ::manager::GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    mgr->workPartition = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(demoData));
    SetScriptLayoutObjLetterProcMode(ctx, 1);
    mgr = ::manager::GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    uint32_t* taskData = (uint32_t*)_SCRMallocAlign(demoData, 0x10, 0x10);
    mgr->work = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData));
    taskData[3] = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::setGameflowFixedPos);
    taskData[2] = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::gamecore::resetHorseRiderAndSpawnUnload);  // the teardown calls w[2]
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::st_activedemo))),
                                taskData);
}

// Exact port of resetDemoEndCamera (RETAIL GAMECORE 0x4014E078)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401482F8 -- ends the ADPCM sequence, pauses, fades out and releases the game first; GIRL_END and DORMIN_MORPH; no motion shift or control change
// UPGRADED: mods -- resetDemoEndCamera is hookable
inline void resetDemoEndCamera(std::uintptr_t unusedCtx, uint32_t* demoTaskData) {
    AOM_MOD_HOOK(resetDemoEndCamera, unusedCtx, demoTaskData);
    constexpr uint32_t kTenFloatBits = 0x41200000;
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::rd32;
    endingflowEndAdpcmSeq(demoTaskData[3]);
    PauseGame(1);
    fadeOut(0.39999998f, 1, 0);  // f12 = 0x3ECCCCCC
    setNowLoadingMessageDisplayFlag(1);
    ReleaseGame(1);
    static constexpr struct {
        const char* cell;
        uint32_t bits;
    } kActors[] = {
        {"GameObject_GIRL_END", 0},
        {"GameObject_DORMIN_MORPH", 0},
        {"GameObject_SMOKE_MAN", 0},
        {"GameObject_SMOKE_MAN_B", 0},
        {"GameObject_SMOKE_MAN_C", 0},
        {"GameObject_SMOKE_MAN_D", 0},
        {"GameObject_SMOKE_MAN_E", 0},
        {"GameObject_SHARMAN", 0},
        {"GameObject_GUARD_A", 0},
        {"GameObject_GUARD_B", 0},
        {"GameObject_GUARD_C", 0},
        {"GameObject_GUARD_D", 0},
        {"GameObject_GUARD_E", 0},
        {"GameObject_HORSE_B", 0},
        {"GameObject_HORSE_C", 0},
        {"GameObject_HORSE_D", 0},
        {"GameObject_HORSE_E", 0},
        {"GameObject_HORSE_F", 0},
        {"GameObject_HORSE_G", 0},
        {"GameObject_PLAYER_A_DEMO", kTenFloatBits},
        {"GameObject_PLAYER_A_DEMO_BLACK", kTenFloatBits},
    };
    for (const auto& a : kActors) {
        const uint32_t cell = ::kernel::xff_import::resolveImport(a.cell);
        SetCharacterObjDemoMotionMode(a.bits, ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(cell))->loadedObj,
                                      0, 0);
        ps2ptr<::manager::ScriptCharacterClass>(
            reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(
                ps2ptr<uint8_t>(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(cell))->loadedObj))))
            ->externalControl = 0;
    }

    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(demoTaskData[1]));
    FinishDemoCameraOrient(reinterpret_cast<void*>(static_cast<uintptr_t>(demoTaskData[0])));
    ::end_stream_lws_movie_playing_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));
    demoManEnd(::kernel::xff_import::importedRecordField("GameObject_DEMO_END_STARTER",
                                                         offsetof(::gamecore::GameObject, loadedObj)));
    endingflowDemoEnd();
}

// Exact port of resetDemoEnd2Camera (RETAIL GAMECORE 0x4014F1B8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40149AA8 -- ends the ADPCM sequence, pauses, fades to white and releases the game first; GIRL_END and PLAYER_A_DEMO_MORPH, no horses; no motion shift or control change
// UPGRADED: mods -- resetDemoEnd2Camera is hookable
inline void resetDemoEnd2Camera(std::uintptr_t unusedCtx, uint32_t* demoTaskData) {
    AOM_MOD_HOOK(resetDemoEnd2Camera, unusedCtx, demoTaskData);
    constexpr uint32_t kTenFloatBits = 0x41200000;
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::rd32;
    endingflowEndAdpcmSeq(demoTaskData[3]);
    PauseGame(1);
    fadeWhiteOut(0.39999998f, 1, 0);  // f12 = 0x3ECCCCCC
    ReleaseGame(1);
    static constexpr struct {
        const char* cell;
        uint32_t bits;
    } kActors[] = {
        {"GameObject_GIRL_END", 0}, {"GameObject_DORMIN", 0},  {"GameObject_SHARMAN", 0},
        {"GameObject_GUARD_A", 0},  {"GameObject_GUARD_B", 0}, {"GameObject_GUARD_C", 0},
        {"GameObject_GUARD_D", 0},  {"GameObject_GUARD_E", 0}, {"GameObject_PLAYER_A_DEMO_MORPH", kTenFloatBits},
    };
    for (const auto& a : kActors) {
        const uint32_t cell = ::kernel::xff_import::resolveImport(a.cell);
        SetCharacterObjDemoMotionMode(a.bits, ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(cell))->loadedObj,
                                      0, 0);
        ps2ptr<::manager::ScriptCharacterClass>(
            reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(
                ps2ptr<uint8_t>(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(cell))->loadedObj))))
            ->externalControl = 0;
    }
    SetCharacterObjDemoMotionMode(kTenFloatBits, demoTaskData[2], 0, 0);
    ps2ptr<::manager::ScriptCharacterClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(demoTaskData[2]))))
        ->externalControl = 0;

    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(demoTaskData[1]));
    FinishDemoCameraOrient(reinterpret_cast<void*>(static_cast<uintptr_t>(demoTaskData[0])));
    ::end_stream_lws_movie_playing_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));
    demoManEnd(::kernel::xff_import::importedRecordField("GameObject_DEMO_END2_STARTER",
                                                         offsetof(::gamecore::GameObject, loadedObj)));
    endingflowDemoEnd();
}

// Exact port of demo_end2 (RETAIL GAMECORE 0x4014F438)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014A280 -- the ending ADPCM sequence and its tick, the endingReady handshake, PLAYER_A_DEMO_MORPH and GIRL_END without the black player and horses B-D, and the Dormin pad control below cut 10
// UPGRADED: mods -- demo_end2 is hookable
inline void demo_end2() {
    AOM_MOD_HOOK(demo_end2);
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    auto starterId = [] {
        return ::kernel::xff_import::importedRecordField("GameObject_DEMO_END2_STARTER",
                                                         offsetof(::gamecore::GameObject, loadedObj));
    };
    auto dormin = [] {
        return ps2ptr<uint8_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_DORMIN")))->loadedObj);
    };

    // The ADPCM sequence the binary builds in this frame (sp+0..0x17), in the low-4GB arena.
    uint32_t* const adpcmSeq = reinterpret_cast<uint32_t*>(::kernel::ps2mem::createPartition(6 * 4, 0x10));
    {
        const uint32_t seq[6] = {0u, 99999u, rd32(resolveImport("AdpcmSeq_DEMO_ED3_C1")), 0u, 999u, 0u};
        std::memcpy(adpcmSeq, seq, sizeof(seq));
    }

    const int demoId = static_cast<int>(starterId());
    const uint64_t ctx = static_cast<uint64_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread()));
    void* demoData = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 71))));
    ::manager::ScriptLayoutClass* lc = ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    lc->workPartition = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(demoData));
    SetScriptLayoutObjLetterProcMode(ctx, 1);
    lc = ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    uint32_t* const taskData = static_cast<uint32_t*>(_SCRMallocAlign(demoData, 20, 0x10));
    lc->work = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData));
    taskData[3] = 0;  // the delay slot of the call below
    endingflowStartAdpcmSeq(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(adpcmSeq)));
    taskData[4] = 0;
    demoManBootRequest(demoId);
    while (demoManBootChk(demoId) != 1)
        ::gamecore::scrRun();
    // endingReady (GAMECORE .data): this demo raises bit 1, st_endingflow bit 0.
    volatile uint32_t* const endingReady = &::endingReady();
    *endingReady |= 2;
    while (*endingReady != 3)
        ::gamecore::scrRun();

    void* const cameraObj = ::gamecore::get_main_cameraman_camera_obj();
    ::manager::LayoutClass* data = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    // The playback speed: +0x10 of the record GetScriptLayoutClass(starter)+0x2DC names, 1.0 when none.
    float orientSpeed = 1.0f;
    {
        const ::manager::ScriptLayoutClass* const starterLc =
            ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(starterId()));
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
    taskData[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        PlayDemoCameraOrient(orientSpeed, cameraObj,
                             static_cast<int32_t>(rd32(resolveImport("SDemoStationedMotOriData_ENDDEMO2_CAMERA")) + 4),
                             static_cast<int32_t>(data->posPtr.addr),
                             reinterpret_cast<void*>(static_cast<uintptr_t>(ctx)), static_cast<int32_t>(starterId()))));
    ::begin_stream_lws_movie_playing_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));

    auto start = [&](uint64_t obj, const char* motOri) {
        ps2ptr<::manager::ScriptCharacterClass>(reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(
                                                    ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))))
            ->externalControl = 1;
        ::manager::LayoutClass* const d2 = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
        SetCharacterObjDemoMotionMode(0, obj, rd32(resolveImport(motOri)) + 4, d2->posPtr.addr);
        isysAddGroupWithLinkParam(obj, taskData[0], 0, 0);
    };
    start(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_PLAYER_A_DEMO_MORPH")))
              ->loadedObj,
          "SDemoStationedMotOriData_ENDDEMO2_PLAYER");
    {
        const uint64_t horse = reinterpret_cast<uint64_t>(::gamecore::gStatGetHorseDemoISYSObj());
        taskData[2] = static_cast<uint32_t>(horse);
        start(horse, "SDemoStationedMotOriData_ENDDEMO2_HORSE");
    }
    static constexpr struct {
        const char* gameObj;
        const char* motOri;
    } kParticipants[] = {
        {"GameObject_GIRL_END", "SDemoStationedMotOriData_ENDDEMO2_GIRL"},
        {"GameObject_DORMIN", "SDemoStationedMotOriData_ENDDEMO2_DORMIN"},
        {"GameObject_SHARMAN", "SDemoStationedMotOriData_ENDDEMO2_SHARMAN"},
        {"GameObject_GUARD_A", "SDemoStationedMotOriData_ENDDEMO2_GUARD_A"},
        {"GameObject_GUARD_B", "SDemoStationedMotOriData_ENDDEMO2_GUARD_B"},
        {"GameObject_GUARD_C", "SDemoStationedMotOriData_ENDDEMO2_GUARD_C"},
        {"GameObject_GUARD_D", "SDemoStationedMotOriData_ENDDEMO2_GUARD_D"},
        {"GameObject_GUARD_E", "SDemoStationedMotOriData_ENDDEMO2_GUARD_E"},
    };
    for (const auto& a : kParticipants)
        start(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport(a.gameObj)))->loadedObj, a.motOri);

    data = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    taskData[1] = static_cast<uint32_t>(
        _SCRStartLwsDemoOrient(taskData[0], rd32(resolveImport("SDemoStationedMotOriData_ENDDEMO2_LWS")) + 4,
                               data->posPtr.addr, static_cast<uint32_t>(ctx)));
    demoManStart(static_cast<uint64_t>(starterId()), taskData[0]);
    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctx)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::resetDemoEnd2Camera),
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData)));

    static constexpr struct {
        uint32_t bit;
        const char* def;
    } kKeys[] = {
        {0x20u, "ScriptCtrlDef_SCRDemoCharaMaru"},    {0x40u, "ScriptCtrlDef_SCRDemoCharaBatsu"},
        {0x10u, "ScriptCtrlDef_SCRDemoCharaSankaku"}, {0x80u, "ScriptCtrlDef_SCRDemoCharaShikaku"},
        {0x08u, "ScriptCtrlDef_SCRDemoCharaR1"},
    };
    while (CheckDemoCameraOrientFinished(ps2ptr<const char>(taskData[0])) == 0) {
        taskData[3] = demoscrCheckDemoFinish(0) ? 1u : 0u;  // the beq's delay slot: stored on both arms
        if (taskData[3] != 0)
            break;
        const int32_t cut =
            ps2ptr<::gamecore::DemoCameraOrientWork>(taskData[0])->cutCount;  // read before the skip test
        if (demoscrCheckDemoCutSkip() && demoManChkLoadFinish(starterId()) != 0)
            demoManSkip(reinterpret_cast<void*>(static_cast<uintptr_t>(starterId())),
                        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(taskData[0])));
        endingflowTickAdpcmSeq(static_cast<uint32_t>(ps2ptr<::gamecore::DemoCameraOrientWork>(taskData[0])->cutCount));
        if (cut < 10) {
            if (taskData[4] == 0) {
                ::manager::SetCharacterObjScriptKeyEnableFlagOnDemoOrient(dormin(), 1);
                taskData[4] = 1;
            }
            // Each arm re-reads the pad word after its call.
            const ::kernel::IosPadData* const pad = &::manager::padManagerData()->state;
            for (const auto& k : kKeys)
                if ((pad->pressed & k.bit) != 0)
                    ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                        dormin(),
                        static_cast<int>(ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport(k.def)))->statusBit));
        } else if (taskData[4] != 0) {
            ::manager::SetCharacterObjScriptKeyEnableFlagOnDemoOrient(dormin(), 0);
            taskData[4] = 0;
        }
        ::gamecore::scrRun();
    }

    resetDemoEnd2Camera(static_cast<std::uintptr_t>(ctx), taskData);
    ::manager::SetScriptObjDeleteCallBackFunc(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctx)), 0u, 0u);
}

// Exact port of resetDemoEnd3Camera (RETAIL GAMECORE 0x4014FBD8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014A908 -- ends the ADPCM sequence first; no motion shift or control change
// UPGRADED: mods -- resetDemoEnd3Camera is hookable
inline void resetDemoEnd3Camera(uint64_t unusedCtx, uint32_t* demoTaskData) {
    AOM_MOD_HOOK(resetDemoEnd3Camera, unusedCtx, demoTaskData);
    constexpr uint32_t kTenFloatBits = 0x41200000;
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::rd32;
    endingflowEndAdpcmSeq(demoTaskData[3]);
    static constexpr struct {
        const char* cell;
        uint32_t bits;
    } kActors[] = {
        {"GameObject_GIRL_END3", 0},   {"GameObject_SHARMAN", 0},     {"GameObject_GUARD_A", 0},
        {"GameObject_GUARD_B", 0},     {"GameObject_GUARD_C", 0},     {"GameObject_GUARD_D", 0},
        {"GameObject_GUARD_E", 0},     {"GameObject_HORSE_B", 0},     {"GameObject_HORSE_C", 0},
        {"GameObject_HORSE_D", 0},     {"GameObject_HORSE_E", 0},     {"GameObject_HORSE_F", 0},
        {"GameObject_HORSE_G", 0},     {"GameObject_BABY", 0},        {"GameObject_DEER", 0},
        {"GameObject_SQUIRREL", 0},    {"GameObject_BIRD_B_DEMO", 0}, {"GameObject_BIRD_C_DEMO", 0},
        {"GameObject_BIRD_D_DEMO", 0}, {"GameObject_BIRD_E_DEMO", 0}, {"GameObject_BIRD_F_DEMO", 0},
        {"GameObject_BIRD_G_DEMO", 0}, {"GameObject_BIRD_H_DEMO", 0}, {"GameObject_PLAYER_A_DEMO", kTenFloatBits},
    };
    for (const auto& a : kActors) {
        const uint32_t cell = ::kernel::xff_import::resolveImport(a.cell);
        SetCharacterObjDemoMotionMode(a.bits, ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(cell))->loadedObj,
                                      0, 0);
        ps2ptr<::manager::ScriptCharacterClass>(
            reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(
                ps2ptr<uint8_t>(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(cell))->loadedObj))))
            ->externalControl = 0;
    }
    SetCharacterObjDemoMotionMode(kTenFloatBits, demoTaskData[2], 0, 0);
    ps2ptr<::manager::ScriptCharacterClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(demoTaskData[2]))))
        ->externalControl = 0;

    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(demoTaskData[1]));
    FinishDemoCameraOrient(reinterpret_cast<void*>(static_cast<uintptr_t>(demoTaskData[0])));
    ::end_stream_lws_movie_playing_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));
    demoManEnd(::kernel::xff_import::importedRecordField("GameObject_DEMO_END3_STARTER",
                                                         offsetof(::gamecore::GameObject, loadedObj)));
    endingflowDemoEnd();
}
// Exact port of demo_end (RETAIL GAMECORE 0x4014E520)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40148EA8 -- the ending ADPCM sequence and its tick, GIRL_END and DORMIN_MORPH, a 67-page partition
// UPGRADED: mods -- demo_end is hookable
inline void demo_end() {
    AOM_MOD_HOOK(demo_end);
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    auto starterId = [] {
        return ::kernel::xff_import::importedRecordField("GameObject_DEMO_END_STARTER",
                                                         offsetof(::gamecore::GameObject, loadedObj));
    };

    // The ADPCM sequence (start cut, end cut, sequence) the binary builds in this frame (sp+0..0x2F);
    // the sequencer walks it as PS2 words, so it is in the low-4GB arena.
    uint32_t* const adpcmSeq = reinterpret_cast<uint32_t*>(::kernel::ps2mem::createPartition(12 * 4, 0x10));
    {
        const uint32_t seq[12] = {0u,  12u,    rd32(resolveImport("AdpcmSeq_DEMO_ED1_C0")),
                                  12u, 44u,    rd32(resolveImport("AdpcmSeq_DEMO_ED1_C12")),
                                  44u, 99999u, rd32(resolveImport("AdpcmSeq_DEMO_ED2_C17")),
                                  0u,  999u,   0u};
        std::memcpy(adpcmSeq, seq, sizeof(seq));
    }

    const int demoId = static_cast<int>(starterId());
    const uint64_t ctx = static_cast<uint64_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread()));
    void* demoData = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 67))));
    ::manager::ScriptLayoutClass* lc = ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    lc->workPartition = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(demoData));
    SetScriptLayoutObjLetterProcMode(ctx, 1);
    lc = ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    uint32_t* const taskData = static_cast<uint32_t*>(_SCRMallocAlign(demoData, 16, 0x10));
    lc->work = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData));
    taskData[3] = 0;  // the delay slot of the call below
    endingflowStartAdpcmSeq(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(adpcmSeq)));
    demoManBootRequest(demoId);
    while (demoManBootChk(demoId) != 1)
        ::gamecore::scrRun();
    while (gcGlobal()->pauseGame != 0)  // gcGlobalVar+0x1AC
        ::gamecore::scrRun();

    void* const cameraObj = ::gamecore::get_main_cameraman_camera_obj();
    ::manager::LayoutClass* data = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    // The playback speed: +0x10 of the record GetScriptLayoutClass(starter)+0x2DC names, 1.0 when none.
    float orientSpeed = 1.0f;
    {
        const ::manager::ScriptLayoutClass* const starterLc =
            ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(starterId()));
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
    taskData[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        PlayDemoCameraOrient(orientSpeed, cameraObj,
                             static_cast<int32_t>(rd32(resolveImport("SDemoStationedMotOriData_ENDDEMO_CAMERA")) + 4),
                             static_cast<int32_t>(data->posPtr.addr),
                             reinterpret_cast<void*>(static_cast<uintptr_t>(ctx)), static_cast<int32_t>(starterId()))));
    ::begin_stream_lws_movie_playing_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));

    static constexpr struct {
        const char* gameObj;
        const char* motOri;
    } kParticipants[] = {
        {"GameObject_PLAYER_A_DEMO", "SDemoStationedMotOriData_ENDDEMO_PLAYER"},
        {"GameObject_PLAYER_A_DEMO_BLACK", "SDemoStationedMotOriData_ENDDEMO_PLAYER_BLACK"},
        {"GameObject_GIRL_END", "SDemoStationedMotOriData_ENDDEMO_GIRL"},
        {"GameObject_DORMIN_MORPH", "SDemoStationedMotOriData_ENDDEMO_DORMIN"},
        {"GameObject_SMOKE_MAN", "SDemoStationedMotOriData_ENDDEMO_SMOKE_MAN_A"},
        {"GameObject_SMOKE_MAN_B", "SDemoStationedMotOriData_ENDDEMO_SMOKE_MAN_B"},
        {"GameObject_SMOKE_MAN_C", "SDemoStationedMotOriData_ENDDEMO_SMOKE_MAN_C"},
        {"GameObject_SMOKE_MAN_D", "SDemoStationedMotOriData_ENDDEMO_SMOKE_MAN_D"},
        {"GameObject_SMOKE_MAN_E", "SDemoStationedMotOriData_ENDDEMO_SMOKE_MAN_E"},
        {"GameObject_SHARMAN", "SDemoStationedMotOriData_ENDDEMO_SHARMAN"},
        {"GameObject_GUARD_A", "SDemoStationedMotOriData_ENDDEMO_GUARD_A"},
        {"GameObject_GUARD_B", "SDemoStationedMotOriData_ENDDEMO_GUARD_B"},
        {"GameObject_GUARD_C", "SDemoStationedMotOriData_ENDDEMO_GUARD_C"},
        {"GameObject_GUARD_D", "SDemoStationedMotOriData_ENDDEMO_GUARD_D"},
        {"GameObject_GUARD_E", "SDemoStationedMotOriData_ENDDEMO_GUARD_E"},
        {"GameObject_HORSE_B", "SDemoStationedMotOriData_ENDDEMO_HORSE_B"},
        {"GameObject_HORSE_C", "SDemoStationedMotOriData_ENDDEMO_HORSE_C"},
        {"GameObject_HORSE_D", "SDemoStationedMotOriData_ENDDEMO_HORSE_D"},
        {"GameObject_HORSE_E", "SDemoStationedMotOriData_ENDDEMO_HORSE_E"},
        {"GameObject_HORSE_F", "SDemoStationedMotOriData_ENDDEMO_HORSE_F"},
        {"GameObject_HORSE_G", "SDemoStationedMotOriData_ENDDEMO_HORSE_G"},
    };
    for (const auto& a : kParticipants) {
        const uint64_t handle =
            ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport(a.gameObj)))->loadedObj;
        ps2ptr<::manager::ScriptCharacterClass>(reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(
                                                    ps2ptr<uint8_t>(static_cast<uint32_t>(handle)))))
            ->externalControl = 1;
        ::manager::LayoutClass* const d2 = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
        SetCharacterObjDemoMotionMode(0, handle, rd32(resolveImport(a.motOri)) + 4, d2->posPtr.addr);
        isysAddGroupWithLinkParam(handle, taskData[0], 0, 0);
    }
    data = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    taskData[1] = static_cast<uint32_t>(
        _SCRStartLwsDemoOrient(taskData[0], rd32(resolveImport("SDemoStationedMotOriData_ENDDEMO_LWS")) + 4,
                               data->posPtr.addr, static_cast<uint32_t>(ctx)));
    demoManStart(static_cast<uint64_t>(starterId()), taskData[0]);
    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctx)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::resetDemoEndCamera),
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData)));

    while (CheckDemoCameraOrientFinished(ps2ptr<const char>(taskData[0])) == 0) {
        taskData[3] = demoscrCheckDemoFinish(0) ? 1u : 0u;  // the beq's delay slot: stored on both arms
        if (taskData[3] != 0)
            break;
        if (demoscrCheckDemoCutSkip() && demoManChkLoadFinish(starterId()) != 0)
            demoManSkip(reinterpret_cast<void*>(static_cast<uintptr_t>(starterId())),
                        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(taskData[0])));
        endingflowTickAdpcmSeq(static_cast<uint32_t>(
            ps2ptr<::gamecore::DemoCameraOrientWork>(taskData[0])->cutCount));  // the orient cut index
        ::gamecore::scrRun();
    }

    resetDemoEndCamera(static_cast<std::uintptr_t>(ctx), taskData);
    ::manager::SetScriptObjDeleteCallBackFunc(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctx)), 0u, 0u);
}

// Exact port of demo_end3 (RETAIL GAMECORE 0x40150100)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014B6C0 -- the ending ADPCM sequence and its tick, the endingReady handshake, the ENDDEMO3_LWS record, a cut skip on every pass and no demoscrCheckDemoFinish
// UPGRADED: mods -- demo_end3 is hookable
inline void demo_end3() {
    AOM_MOD_HOOK(demo_end3);
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    auto starterId = [] {
        return ::kernel::xff_import::importedRecordField("GameObject_DEMO_END3_STARTER",
                                                         offsetof(::gamecore::GameObject, loadedObj));
    };
    auto obj = [](const char* cell) {
        return ps2ptr<uint8_t>(ps2ptr<::gamecore::GameObject>(rd32(resolveImport(cell)))->loadedObj);
    };

    // The ADPCM sequence the binary builds in this frame (sp+0..0x3B), in the low-4GB arena.
    uint32_t* const adpcmSeq = reinterpret_cast<uint32_t*>(::kernel::ps2mem::createPartition(15 * 4, 0x10));
    {
        const uint32_t seq[15] = {0u,  999u, rd32(resolveImport("AdpcmSeq_DEMO_ED5_C1")),
                                  38u, 57u,  rd32(resolveImport("AdpcmSeq_DEMO_ED7_C2")),
                                  53u, 64u,  rd32(resolveImport("AdpcmSeq_DEMO_ED8_C11")),
                                  58u, 999u, rd32(resolveImport("AdpcmSeq_DEMO_ED8_C18")),
                                  0u,  999u, 0u};
        std::memcpy(adpcmSeq, seq, sizeof(seq));
    }

    const int demoId = static_cast<int>(starterId());
    const uint64_t ctx = static_cast<uint64_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread()));
    void* demoData = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 71))));
    ::manager::ScriptLayoutClass* lc = ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    lc->workPartition = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(demoData));
    SetScriptLayoutObjLetterProcMode(ctx, 1);
    lc = ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    uint32_t* const taskData = static_cast<uint32_t*>(_SCRMallocAlign(demoData, 20, 0x10));
    lc->work = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData));
    taskData[3] = 0;
    taskData[4] = 0;  // the delay slot of the call below
    endingflowStartAdpcmSeq(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(adpcmSeq)));
    demoManBootRequest(demoId);
    while (demoManBootChk(demoId) != 1)
        ::gamecore::scrRun();
    // endingReady (GAMECORE .data): this demo raises bit 1, st_endingflow bit 0.
    volatile uint32_t* const endingReady = &::endingReady();
    *endingReady |= 2;
    while (*endingReady != 3)
        ::gamecore::scrRun();

    void* const cameraObj = ::gamecore::get_main_cameraman_camera_obj();
    ::manager::LayoutClass* data = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    // The playback speed: +0x10 of the record GetScriptLayoutClass(starter)+0x2DC names, 1.0 when none.
    float orientSpeed = 1.0f;
    {
        const ::manager::ScriptLayoutClass* const starterLc =
            ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(starterId()));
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
    taskData[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        PlayDemoCameraOrient(orientSpeed, cameraObj,
                             static_cast<int32_t>(rd32(resolveImport("SDemoStationedMotOriData_ENDDEMO3_CAMERA")) + 4),
                             static_cast<int32_t>(data->posPtr.addr),
                             reinterpret_cast<void*>(static_cast<uintptr_t>(ctx)), static_cast<int32_t>(starterId()))));
    ::begin_stream_lws_movie_playing_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));

    auto start = [&](uint64_t o, const char* motOri) {
        ps2ptr<::manager::ScriptCharacterClass>(reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(
                                                    ps2ptr<uint8_t>(static_cast<uint32_t>(o)))))
            ->externalControl = 1;
        ::manager::LayoutClass* const d2 = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
        SetCharacterObjDemoMotionMode(0, o, rd32(resolveImport(motOri)) + 4, d2->posPtr.addr);
        isysAddGroupWithLinkParam(o, taskData[0], 0, 0);
    };
    start(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport("GameObject_PLAYER_A_DEMO")))->loadedObj,
          "SDemoStationedMotOriData_ENDDEMO3_PLAYER");
    {
        const uint64_t horse = reinterpret_cast<uint64_t>(::gamecore::gStatGetHorseDemoISYSObj());
        taskData[2] = static_cast<uint32_t>(horse);
        start(horse, "SDemoStationedMotOriData_ENDDEMO3_HORSE");
    }
    static constexpr struct {
        const char* gameObj;
        const char* motOri;
    } kParticipants[] = {
        {"GameObject_GIRL_END3", "SDemoStationedMotOriData_ENDDEMO3_GIRL"},
        {"GameObject_SHARMAN", "SDemoStationedMotOriData_ENDDEMO3_SHARMAN"},
        {"GameObject_GUARD_A", "SDemoStationedMotOriData_ENDDEMO3_GUARD_A"},
        {"GameObject_GUARD_B", "SDemoStationedMotOriData_ENDDEMO3_GUARD_B"},
        {"GameObject_GUARD_C", "SDemoStationedMotOriData_ENDDEMO3_GUARD_C"},
        {"GameObject_GUARD_D", "SDemoStationedMotOriData_ENDDEMO3_GUARD_D"},
        {"GameObject_GUARD_E", "SDemoStationedMotOriData_ENDDEMO3_GUARD_E"},
        {"GameObject_HORSE_B", "SDemoStationedMotOriData_ENDDEMO3_HORSE_B"},
        {"GameObject_HORSE_C", "SDemoStationedMotOriData_ENDDEMO3_HORSE_C"},
        {"GameObject_HORSE_D", "SDemoStationedMotOriData_ENDDEMO3_HORSE_D"},
        {"GameObject_HORSE_E", "SDemoStationedMotOriData_ENDDEMO3_HORSE_E"},
        {"GameObject_HORSE_F", "SDemoStationedMotOriData_ENDDEMO3_HORSE_F"},
        {"GameObject_HORSE_G", "SDemoStationedMotOriData_ENDDEMO3_HORSE_G"},
        {"GameObject_BABY", "SDemoStationedMotOriData_ENDDEMO3_BABY"},
        {"GameObject_DEER", "SDemoStationedMotOriData_ENDDEMO3_DEER"},
        {"GameObject_SQUIRREL", "SDemoStationedMotOriData_ENDDEMO3_SQUIRREL"},
        {"GameObject_BIRD_B_DEMO", "SDemoStationedMotOriData_ENDDEMO3_BIRD_B"},
        {"GameObject_BIRD_C_DEMO", "SDemoStationedMotOriData_ENDDEMO3_BIRD_C"},
        {"GameObject_BIRD_D_DEMO", "SDemoStationedMotOriData_ENDDEMO3_BIRD_D"},
        {"GameObject_BIRD_E_DEMO", "SDemoStationedMotOriData_ENDDEMO3_BIRD_E"},
        {"GameObject_BIRD_F_DEMO", "SDemoStationedMotOriData_ENDDEMO3_BIRD_F"},
        {"GameObject_BIRD_G_DEMO", "SDemoStationedMotOriData_ENDDEMO3_BIRD_G"},
        {"GameObject_BIRD_H_DEMO", "SDemoStationedMotOriData_ENDDEMO3_BIRD_H"},
    };
    for (const auto& a : kParticipants)
        start(::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(rd32(resolveImport(a.gameObj)))->loadedObj, a.motOri);

    data = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    taskData[1] = static_cast<uint32_t>(
        _SCRStartLwsDemoOrient(taskData[0], rd32(resolveImport("SDemoStationedMotOriData_ENDDEMO3_LWS")) + 4,
                               data->posPtr.addr, static_cast<uint32_t>(ctx)));
    demoManStart(static_cast<uint64_t>(starterId()), taskData[0]);
    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctx)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::resetDemoEnd3Camera),
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData)));

    static constexpr struct {
        uint32_t bit;
        const char* def;
    } kKeys[] = {
        {0x20u, "ScriptCtrlDef_SCRDemoCharaMaru"},    {0x40u, "ScriptCtrlDef_SCRDemoCharaBatsu"},
        {0x10u, "ScriptCtrlDef_SCRDemoCharaSankaku"}, {0x80u, "ScriptCtrlDef_SCRDemoCharaShikaku"},
        {0x08u, "ScriptCtrlDef_SCRDemoCharaR1"},
    };
    while (CheckDemoCameraOrientFinished(ps2ptr<const char>(taskData[0])) == 0) {
        const int32_t cut =
            ps2ptr<::gamecore::DemoCameraOrientWork>(taskData[0])->cutCount;  // read before the skip test
        if (demoscrCheckDemoCutSkip() && demoManChkLoadFinish(starterId()) != 0)
            demoManSkip(reinterpret_cast<void*>(static_cast<uintptr_t>(starterId())),
                        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(taskData[0])));
        if (cut >= 48) {
            if (taskData[3] == 0) {
                ::manager::SetCharacterObjScriptKeyEnableFlagOnDemoOrient(obj("GameObject_GIRL_END3"), 1);
                ::manager::SetCharacterObjScriptKeyEnableFlagOnDemoOrient(obj("GameObject_BABY"), 1);
                taskData[3] = 1;
            }
            // Each arm re-reads the pad word after its two calls.
            const ::kernel::IosPadData* const pad = &::manager::padManagerData()->state;
            for (const auto& k : kKeys) {
                if ((pad->pressed & k.bit) == 0)
                    continue;
                ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                    obj("GameObject_GIRL_END3"),
                    static_cast<int>(ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport(k.def)))->statusBit));
                ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                    obj("GameObject_BABY"),
                    static_cast<int>(ps2ptr<::gamecore::ScriptCtrlDef>(rd32(resolveImport(k.def)))->statusBit));
            }
        }
        ::gamecore::scrRun();
        endingflowTickAdpcmSeq(static_cast<uint32_t>(
            ps2ptr<::gamecore::DemoCameraOrientWork>(taskData[0])->cutCount));  // after the yield, unlike demo_end/end2
    }

    resetDemoEnd3Camera(static_cast<uint64_t>(ctx), taskData);
    ::manager::SetScriptObjDeleteCallBackFunc(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctx)), 0u, 0u);
}

}  // namespace gamecore
