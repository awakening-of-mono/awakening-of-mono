#pragma once
#include "demo_common_decls.h"
#include "../script/scr_mode_status_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"

inline std::int32_t is_playing_lws_movie_now_game_camera(void* cameraman);
inline std::int32_t compel_end_lws_movie_mode_game_camera(void* cameraman);
extern "C" void aomcc_scrDemoMgr_execFinishCallback(std::uint32_t ps2CodeWord, std::uint32_t param);  // link_bridges.h

namespace gamecore {

extern std::int32_t DldSysUndefSymbol;

extern SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);
inline void scrRunM(int count);
inline int SCRDeleteAllActiveScriptAnimationObj();
inline void bgmPlayerDemoEndTypeAllClose();
inline void gameflowSetPauseEnable(int enable);
inline void gameflowSheetMgrAllReqWait();

// Exact port of scrDemoManagerFiber (RETAIL GAMECORE 0x40221270)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FE8D8 -- pause-enable bracket, skip gated on gcGlobalVar+0x1AC, finish callback, sheet wait
// UPGRADED: mods -- scrDemoManagerFiber is hookable
inline void scrDemoManagerFiber(void* scriptObjArg) {
    AOM_MOD_HOOK(scrDemoManagerFiber, scriptObjArg);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t* const kPadButtonWord = &::manager::padManagerData()->state.pressed;
    // 0x4022139C `lui at,0x3ecc` / `ori at,at,0xcccc`: one ULP below 0.4f.
    const float kSkipFadeSecs = 0x1.999998p-2f;  // 0x3ECCCCCC
    const float kFadeInSecs = 1.0f;
    const std::uint32_t kFinishFunc = cell::gamecore::scrDemoManagerFinishFunc;  // setScrDemoMangerFinishCallback
    const std::uint32_t kFinishParam = cell::gamecore::scrDemoManagerFinishParam;

    void* const scriptObj = scriptObjArg;  // s5
    ::gamecore::SCRDataCtrlWork* const dataCtrl = getSCRDataCtrlWork(scriptObj);
    const std::uint32_t refs = dataCtrl->demoCtrl.addr;
    gameflowSetPauseEnable(0);

    const auto resolveRec = [](std::uint32_t ref) -> std::uint32_t {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base == 0 || base == static_cast<std::uint32_t>(DldSysUndefSymbol))
            return 0u;
        return ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    };
    const auto runFinishCallback = [&]() {
        const std::uint32_t func = *ps2ptr<std::uint32_t>(kFinishFunc);
        if (func != 0) {
            aomcc_scrDemoMgr_execFinishCallback(func, *ps2ptr<std::uint32_t>(kFinishParam));
            *ps2ptr<std::uint32_t>(kFinishFunc) = 0;
        }
    };

    const std::uint32_t startRec = resolveRec(refs);
    if (startRec != 0)
        ::manager::CharaCtrlSetScriptCtrlStatus(scriptObj,
                                                ps2ptr<const ::gamecore::ScriptCtrlDef>(startRec)->statusBit);

    // Loop head is 0x40221328 (the test), so the first pass does not yield.
    while (::is_playing_lws_movie_now_game_camera(get_main_cameraman()) == 0)
        scrRun();

    for (;;) {
        void* const cam = get_main_cameraman();  // s1
        if (::is_playing_lws_movie_now_game_camera(cam) == 0)
            break;
        const std::uint32_t pad = *kPadButtonWord;
        if ((pad & ::kernel::kIosPadStart) == 0u || gcGlobal()->pauseGame != 0) {
            scrRun();
            continue;
        }

        PauseGame(1);
        bgmPlayerDemoEndTypeAllClose();
        runFinishCallback();
        fadeOut(kSkipFadeSecs, 1, 0);
        scrRunM(20);
        ReleaseGame(1);

        const std::uint32_t skipRec = resolveRec(refs + 4u);
        if (skipRec != 0) {
            ::manager::CharaCtrlSetScriptCtrlStatus(scriptObj,
                                                    ps2ptr<const ::gamecore::ScriptCtrlDef>(skipRec)->statusBit);
            scrRun();
        }
        ::compel_end_lws_movie_mode_game_camera(cam);
        SCRDeleteAllActiveScriptAnimationObj();
        gameflowSheetMgrAllReqWait();
        fadeIn(kFadeInSecs, 0, 0);
        break;
    }

    runFinishCallback();
    gameflowSetPauseEnable(1);
}

}  // namespace gamecore
