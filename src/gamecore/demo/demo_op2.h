#pragma once
#include "demo_common_decls.h"
#include "../stage/stage_layout_struct.h"
#include "demo_camera_orient_work_struct.h"
#include <cstring>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/memory/ios_malloc.h"        // kernel::iosMallocAlign
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_struct.h"

inline int32_t inInNowLoadingEffect();  // gamecore/effects/now_loading_effect.h

namespace gamecore {

extern void* gStatGetHorseDemoISYSObj();                 // 0x40116FB0
inline void endingflowStartAdpcmSeq(uint32_t seqId);     // audio/ending_adpcm.h
inline void endingflowTickAdpcmSeq(uint32_t tickParam);  // audio/ending_adpcm.h

// Exact port of demo_op2 (RETAIL GAMECORE 0x4016FE88)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40166010 -- the OP2 ADPCM sequence, five demo birds, a second opflowOp2Start after the now-loading effect, demoManSkip and the ADPCM tick in the finish loop
// UPGRADED: mods -- demo_op2 is hookable
inline void demo_op2() {
    AOM_MOD_HOOK(demo_op2);
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::rd32;
    using ::kernel::xff_import::resolveImport;
    auto starterId = [] { return ps2ptr<::gamecore::GameObject>(g_demoStarterOp2)->loadedObj; };

    // The ADPCM sequence (cut frame, 99 / 999, sequence) the binary builds in this frame (sp+0..0x38)
    // and hands endingflowStartAdpcmSeq; the host needs it 32-bit addressable for the demo's length.
    static uint32_t* const adpcmSeq =
        static_cast<uint32_t*>(::kernel::iosMallocAlign(::kernel::rootPtn, 15 * sizeof(uint32_t), 16));
    if (adpcmSeq == nullptr)
        return;
    {
        const uint32_t seq[15] = {0u,  99u,  rd32(resolveImport("AdpcmSeq_DEMO_OP2_C1")),
                                  17u, 99u,  rd32(resolveImport("AdpcmSeq_DEMO_OP2_C18")),
                                  29u, 99u,  rd32(resolveImport("AdpcmSeq_DEMO_OP2_C28")),
                                  36u, 99u,  rd32(resolveImport("AdpcmSeq_DEMO_OP2_C37")),
                                  0u,  999u, 0u};
        std::memcpy(adpcmSeq, seq, sizeof(seq));
    }

    const uint32_t demoId = starterId();
    const uint64_t ctx = static_cast<uint64_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread()));
    void* demoData = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x3f))));
    ::manager::ScriptLayoutClass* lc = ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    lc->workPartition = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(demoData));
    SetScriptLayoutObjLetterProcMode(ctx, 1);
    lc = ::manager::GetScriptLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)));
    uint32_t* taskData = static_cast<uint32_t*>(_SCRMallocAlign(demoData, 12, 0x10));
    lc->work = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData));

    gDemoOp2Skipped = 0;  // the delay slot of the call below
    endingflowStartAdpcmSeq(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(adpcmSeq)));
    demoManBootRequest(static_cast<int>(demoId));
    while (demoManBootChk(static_cast<int>(demoId)) != 1)
        ::gamecore::scrRun();

    ::opflowOp2Start();

    void* cameraObj = ::gamecore::get_main_cameraman_camera_obj();
    ::manager::LayoutClass* data = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)))));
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
        PlayDemoCameraOrient(orientSpeed, cameraObj, static_cast<int32_t>(SDemoStationedMotOriData_OPDEMO2_CAMERA + 4),
                             static_cast<int32_t>(data->posPtr.addr),
                             reinterpret_cast<void*>(static_cast<uintptr_t>(ctx)), static_cast<int32_t>(starterId()))));
    ::begin_stream_lws_movie_playing_game_camera(static_cast<char*>(get_game_camera(get_main_cameraman())));

    // The participants, unrolled in program order: the gcGlobalVar+0x2B0 object, the horse demo
    // object, then thirteen import cells.
    auto start = [&](uint32_t obj, uint32_t motOri) {
        ::manager::ScriptCharacterClass* const aiWork = ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(
            reinterpret_cast<std::uintptr_t>(::manager::GetScriptCharacterClass(ps2ptr<uint8_t>(obj))));
        aiWork->externalControl = 1;
        ::manager::LayoutClass* const d = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
            reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)))));
        SetCharacterObjDemoMotionMode(0, obj, motOri + 4, d->posPtr.addr);
        isysAddGroupWithLinkParam(obj, taskData[0], 0, 0);
    };
    start(static_cast<uint32_t>(::gamecore::SCRGetFirstObj(
              static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))),
          SDemoStationedMotOriData_OPDEMO2_PLAYER);
    {
        const uint32_t horse = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gStatGetHorseDemoISYSObj()));
        taskData[2] = horse;
        start(horse, SDemoStationedMotOriData_OPDEMO2_HORSE);
    }
    static const struct {
        const char* gameObj;
        const char* motOri;
    } kParticipants[] = {
        {"GameObject_GIRL", "SDemoStationedMotOriData_OPDEMO2_GIRL"},
        {"GameObject_GIRL_B", "SDemoStationedMotOriData_OPDEMO2_GIRL_B"},
        {"GameObject_GIRL_CLOTH", "SDemoStationedMotOriData_OPDEMO2_GIRL_CLOTH"},
        {"GameObject_SMOKE_MAN", "SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_A"},
        {"GameObject_SMOKE_MAN_B", "SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_B"},
        {"GameObject_SMOKE_MAN_C", "SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_C"},
        {"GameObject_SMOKE_MAN_D", "SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_D"},
        {"GameObject_SMOKE_MAN_E", "SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_E"},
        {"GameObject_BIRD_B_DEMO", "SDemoStationedMotOriData_OPDEMO2_BIRD_B1"},
        {"GameObject_BIRD_B2_DEMO", "SDemoStationedMotOriData_OPDEMO2_BIRD_B2"},
        {"GameObject_BIRD_B3_DEMO", "SDemoStationedMotOriData_OPDEMO2_BIRD_B3"},
        {"GameObject_BIRD_B4_DEMO", "SDemoStationedMotOriData_OPDEMO2_BIRD_B4"},
        {"GameObject_BIRD_B5_DEMO", "SDemoStationedMotOriData_OPDEMO2_BIRD_B5"},
    };
    for (const auto& a : kParticipants)
        start(rd32(rd32(resolveImport(a.gameObj)) + 8), rd32(resolveImport(a.motOri)));

    data = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(ctx)))));
    taskData[1] = static_cast<uint32_t>(_SCRStartLwsDemoOrient(taskData[0], SDemoStationedMotOriData_OPDEMO2_LWS + 4,
                                                               data->posPtr.addr, static_cast<uint32_t>(ctx)));
    SCRSetDispFlag(static_cast<int32_t>(ps2ptr<StageLayout>(StageLayout_HOME_STOP_LWS)->loadedObj), 0);
    SCRSetDispFlag(static_cast<int32_t>(ps2ptr<StageLayout>(StageLayout_HOME_EFF_LWS)->loadedObj), 0);
    demoManStart(static_cast<uint64_t>(starterId()), taskData[0]);
    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctx)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::cleanupDemo2AndReleaseGame),
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(taskData)));

    do {
        ::gamecore::scrRun();
    } while (::inInNowLoadingEffect() != 0);
    ::opflowOp2Start();

    while (CheckDemoCameraOrientFinished(
               ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(taskData[0]))) == 0) {
        const bool finish = demoscrCheckDemoFinish(0);
        if (finish)
            gDemoOp2Skipped = finish;
        if (finish)
            break;
        if (demoscrCheckDemoCutSkip() && demoManChkLoadFinish(static_cast<uint64_t>(starterId())) != 0)
            demoManSkip(reinterpret_cast<void*>(static_cast<uintptr_t>(starterId())),
                        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(taskData[0])));
        endingflowTickAdpcmSeq(static_cast<uint32_t>(ps2ptr<::gamecore::DemoCameraOrientWork>(taskData[0])->cutCount));
        ::gamecore::scrRun();
    }

    cleanupDemo2AndReleaseGame(ctx, taskData);
    ::manager::SetScriptObjDeleteCallBackFunc(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ctx)), 0u, 0u);
}

}  // namespace gamecore
