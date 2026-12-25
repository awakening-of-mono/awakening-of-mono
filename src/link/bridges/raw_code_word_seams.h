#include "../../kernel/platform/coop_area_backend.h"
#include "../../manager/input/pad_manager_data.h"
inline std::uint64_t processWorldLayoutSegment(std::uintptr_t stageContext);
inline std::uint64_t dispatchWorldLayoutEntry(std::uintptr_t stageContext);
extern "C" void aomcc_stageBoundary_execChangeCallback(std::uint32_t ps2CodeWord, std::uint32_t a0, const void* a1) {
    namespace fn = ::kernel::name_registry::fn;
    if (AOM_DBG_ON(DiagCooparea))
        SDL_Log("[coop-area] chip change to %d, set P%d (fn %u)",
                *reinterpret_cast<const std::int32_t*>(static_cast<std::uintptr_t>(a0) + 0x20u),
                ::kernel::platform::coop::areaState().swapped ? 2 : 1, static_cast<unsigned>(ps2CodeWord));
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::processWorldLayoutSegment:
        ::processWorldLayoutSegment(a0);
        return;
    case fn::gamecore::dispatchWorldLayoutEntry:
        ::dispatchWorldLayoutEntry(a0);
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("stage-boundary change callback", ps2CodeWord, "(a0=0x%08x a1=%p)",
                                             static_cast<unsigned>(a0), a1);
}

// st_activedemo's work block callbacks: work[3] (+0xC, 0x4012D868 `jalr`, no arguments) and
// work[2] (+0x8, scriptObjTeardown's delete path).  st_activedemo's only creator is
// demo_last_battle1 (0x4012D954..0x4012D984), which stores 0x4012DAA0 and 0x4012DA50.
inline std::uint64_t resetHorseRiderAndSpawnUnload();
inline void setGameflowFixedPos();
extern "C" void aomcc_activeDemo_execUserCallback(std::uint32_t ps2CodeWord) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::resetHorseRiderAndSpawnUnload:
        ::resetHorseRiderAndSpawnUnload();
        return;
    case fn::gamecore::setGameflowFixedPos:
        ::setGameflowFixedPos();
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("active-demo user callback", ps2CodeWord);
}

extern "C" void aomcc_lws_execFinishCallback(std::uint32_t ps2CodeWord, std::int32_t obj) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::manager::lwsFinishDeleteObj) {
        ::kernel::isysRequestDeleteObj(obj);  // 0x402E1D88 is `j isysRequestDeleteObj`
        return;
    }
    ::kernel::name_registry::missingFunction("camera-LWS finish callback", ps2CodeWord, "(a0=0x%08x)",
                                             static_cast<unsigned>(obj));
}

inline void maybe_select_scrdata_ctrl_ref(void* obj);
inline void clear_and_increment_scrdata_ctrl(void* obj, void* unusedMotionId, void* unusedIndex,
                                             const void* attackData);
inline void setScrDataCtrlFromParam(void* obj, void* unusedMotionId, void* unusedIndex, const void* attackData);
extern "C" void aomcc_motShift_execElemFunc(std::uint32_t ps2CodeWord, std::uint32_t objAddr, std::int32_t motionId,
                                            std::int32_t index, std::uint32_t argAddr) {
    void* const obj = reinterpret_cast<void*>(static_cast<std::uintptr_t>(objAddr));
    const void* const arg = reinterpret_cast<const void*>(static_cast<std::uintptr_t>(argAddr));
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::maybe_select_scrdata_ctrl_ref:
        ::maybe_select_scrdata_ctrl_ref(obj);
        return;
    case fn::gamecore::clear_and_increment_scrdata_ctrl:
        ::clear_and_increment_scrdata_ctrl(obj, nullptr, nullptr, arg);
        return;
    case fn::gamecore::setScrDataCtrlFromParam:
        ::setScrDataCtrlFromParam(obj, nullptr, nullptr, arg);
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("motion-shift callback entry", ps2CodeWord,
                                             "(a0=0x%08x motion=%d i=%d a3=0x%08x)", static_cast<unsigned>(objAddr),
                                             static_cast<int>(motionId), static_cast<int>(index),
                                             static_cast<unsigned>(argAddr));
}

extern "C" void aomcc_scrLwsOri_execReleaseCallback(std::uint32_t ps2CodeWord, std::int32_t a0) {
    ::kernel::name_registry::missingFunction("script LWS-orient release callback", ps2CodeWord, "(a0=0x%08x)",
                                             static_cast<unsigned>(a0));
}

// mpegChkPlaying's a0 (0x402E4A4C `jalr a0`, no arguments; v0 goes to setMovieSkip).  Its two
// callers pass 0 (GAMECORE 0x40114260) and 0x401157D8 (0x40114298), gameflowMpegCancelChk.
// options_ui: a movie from Extras (the title's bonus state set) also stops on the menus' Back button, as Back
// leaves every other Extras screen; the game's own check takes Start only.
namespace gamecore {
inline bool gameflowMpegCancelChk();
inline bool optionsUiEnabled();  // ui/options_ui_backend.h
}
namespace kernel::platform {
inline bool backIsCircle();  // manager/input/menu_back_button_backend.h
}
extern "C" std::int32_t aomcc_mpeg_execCancelCheck(std::uint32_t ps2CodeWord) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::gamecore::gameflowMpegCancelChk) {
        const bool extrasBack =
            ::gamecore::optionsUiEnabled() && titleBonusState() != 0 &&
            ((::manager::padManagerData()->state.pressed >> (::kernel::platform::backIsCircle() ? 5 : 4)) & 1u) != 0;
        return ::gamecore::gameflowMpegCancelChk() || extrasBack ? 1 : 0;
    }
    ::kernel::name_registry::missingFunction("mpeg cancel check", ps2CodeWord);
    return 0;
}

// mpegParseExtensions's extension-handler dispatch (0x402F04D8 `jalr`, a0 = the mpeg object): an
// index clamped to 0..10 into the eleven R_MIPS_32 words at 0x4031B1B8, copied to the stack.
namespace manager {
inline void mpegSequenceExtension(std::uint8_t* mpegObj);
inline void mpegQuantMatrixExtension(std::uint8_t* mpegObj);
inline void mpegSeqScalableNotImpl(std::uint8_t* mpegObj);
inline void mpegExtensionUnknown(std::uint8_t* mpegObj);
inline void mpegPictureCodingExtension(std::uint8_t* mpegObj);
inline void mpegPicSpatialScalableNotImpl(std::uint8_t* mpegObj);
inline void mpegPicTemporalScalableNotImpl(std::uint8_t* mpegObj);
inline void mpegSequenceDisplayExtension(std::uint8_t* mpegObj);
inline void mpegCopyrightExtension(std::uint8_t* mpegObj);
inline void mpegPictureDisplayExtension(std::uint8_t* mpegObj);
}  // namespace manager
extern "C" void aomcc_mpeg_execExtensionHandler(std::uint32_t ps2CodeWord, std::int32_t obj) {
    std::uint8_t* const o =
        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj)));
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::mpegSequenceExtension:
        ::manager::mpegSequenceExtension(o);
        return;
    case fn::manager::mpegQuantMatrixExtension:
        ::manager::mpegQuantMatrixExtension(o);
        return;
    case fn::manager::mpegSeqScalableNotImpl:
        ::manager::mpegSeqScalableNotImpl(o);
        return;
    case fn::manager::mpegExtensionUnknown:
        ::manager::mpegExtensionUnknown(o);
        return;
    case fn::manager::mpegPictureCodingExtension:
        ::manager::mpegPictureCodingExtension(o);
        return;
    case fn::manager::mpegPicSpatialScalableNotImpl:
        ::manager::mpegPicSpatialScalableNotImpl(o);
        return;
    case fn::manager::mpegPicTemporalScalableNotImpl:
        ::manager::mpegPicTemporalScalableNotImpl(o);
        return;
    case fn::manager::mpegSequenceDisplayExtension:
        ::manager::mpegSequenceDisplayExtension(o);
        return;
    case fn::manager::mpegCopyrightExtension:
        ::manager::mpegCopyrightExtension(o);
        return;
    case fn::manager::mpegPictureDisplayExtension:
        ::manager::mpegPictureDisplayExtension(o);
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("mpeg extension handler", ps2CodeWord);
}

namespace manager {
inline int32_t playPssNoDataCallback(void* mpegCtx);     // MANAGER 0x402E4C40
inline int32_t playPssBackgroundCallback();              // MANAGER 0x402E5270
inline void playPssErrorCallback();                      // MANAGER 0x402E5278
inline int32_t _sceMpegDefaultStopDMA(int32_t mpegObj);  // MANAGER 0x402E7818
inline int _sceMpegDefaultRestartDMA(uint8_t* obj);      // MANAGER 0x402E7840
}
namespace manager {
inline int32_t movieRingBufferCopy(int32_t unusedMpegCtx, int32_t* packet);        // MANAGER 0x402F1E20
inline int32_t movieDecodeStreamTransfer(int32_t unusedMpegCtx, int32_t* packet);  // MANAGER 0x402F24A0
}  // namespace manager
// sceMpegAddStrCallback's stream callbacks: a0 the decoder context, a1 the packet descriptor.
extern "C" std::int64_t aomcc_mpeg_execStrCallback(std::uint32_t ps2CodeWord, std::uint64_t a0, std::uint64_t a1,
                                                   std::uint64_t a2) {
    namespace fn = ::kernel::name_registry::fn;
    const std::int32_t ctx = static_cast<std::int32_t>(a0);
    std::int32_t* const packet = reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(a1));
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::movieRingBufferCopy:
        return ::manager::movieRingBufferCopy(ctx, packet);
    case fn::manager::movieDecodeStreamTransfer:
        return ::manager::movieDecodeStreamTransfer(ctx, packet);
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("mpeg stream callback", ps2CodeWord, "(a2=0x%08x)",
                                             static_cast<unsigned>(a2));
    return 0;
}

extern "C" std::int64_t aomcc_mpeg_execCallback(std::uint32_t ps2CodeWord, std::uint32_t mpegCtx) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::playPssErrorCallback:
        ::manager::playPssErrorCallback();
        return 0;
    case fn::manager::playPssNoDataCallback:
        return ::manager::playPssNoDataCallback(reinterpret_cast<void*>(static_cast<std::uintptr_t>(mpegCtx)));
    case fn::manager::_sceMpegDefaultStopDMA:
        return ::manager::_sceMpegDefaultStopDMA(static_cast<std::int32_t>(mpegCtx));
    case fn::manager::_sceMpegDefaultRestartDMA:
        return ::manager::_sceMpegDefaultRestartDMA(
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(mpegCtx)));
    case fn::manager::playPssBackgroundCallback:
        return ::manager::playPssBackgroundCallback();
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("mpeg callback slot", ps2CodeWord);
    return 0;
}

namespace gamecore {
inline uint32_t playerXZFitGpChangeJudgeFunc(uint64_t obj, uint64_t geoPtr);
}
extern "C" std::int32_t aomcc_charRootDyn_execGpChangeJudge(std::uint32_t ps2CodeWord, std::int32_t obj,
                                                            ::manager::GeometryPointer* gp) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::playerXZFitGpChangeJudgeFunc:
        return static_cast<std::int32_t>(
            ::gamecore::playerXZFitGpChangeJudgeFunc(static_cast<std::uint64_t>(static_cast<std::uint32_t>(obj)),
                                                     static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(gp))));
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("xzfit cc+0xA7C", ps2CodeWord);
    return 1;  // a choice: non-zero takes the binary's straight-to-finalize arm (0x400B4440)
}

inline bool isBit1Clear(const ::manager::GeometryPointer* geomPtr);  // GAMECORE 0x4013B630
namespace gamecore {
inline uint32_t isCollisionAttrKind1OrBit2(const std::uint8_t* geomPtr);
}  // GAMECORE 0x40171760
extern "C" std::int32_t aomcc_avgNormal_execPlaneJudge(std::uint32_t ps2CodeWord, ::manager::GeometryPointer* a0) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::isBit1Clear:
        return ::isBit1Clear(a0) ? 1 : 0;
    case fn::gamecore::isCollisionAttrKind1OrBit2:
        return static_cast<std::int32_t>(::gamecore::isCollisionAttrKind1OrBit2(reinterpret_cast<const uint8_t*>(a0)));
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("dirParams+8", ps2CodeWord);
    return 1;  // a choice: non-zero takes the plane path at 0x400A7838 and leaves s1 0 at 0x400A78C8
}

// A `jalr` through a 4-byte cell whose words the binary cannot deliver from code, or whose only
// deliverable words have no faithful body: the census doc names each cell and its writers.
// Reported once per cell and word, never run.  Its remaining callers are outside src/link/bridges/.
extern "C" void aomcc_rawcw_skipUnmapped(const char* cell, std::uint32_t ps2CodeWord) {
    static std::vector<std::pair<const char*, std::uint32_t>> seen;
    for (const auto& s : seen)
        if (s.first == cell && s.second == ps2CodeWord)
            return;
    seen.emplace_back(cell, ps2CodeWord);
    std::fprintf(stderr, "[rawcw-seam] skip UNMAPPED %s word 0x%08x\n", cell, static_cast<unsigned>(ps2CodeWord));
}

// graphFrameBufferReInitialize's 0x4031EE68 callback (0x40214940 `jalr`, no argument). Its one
// writer, graphFrameBufferReInitializeRequest, is handed setAspect by every caller.
void setAspect();
extern "C" void aomcc_graphFrame_execReInitCallback(std::uint32_t ps2CodeWord) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::gamecore::setAspect) {
        ::setAspect();
        return;
    }
    ::kernel::name_registry::missingFunction("graphFrameBufferReInitialize callback", ps2CodeWord);
}

// Wind-emitter stop callback, emitter +0xF4 (0x402C0588 `jalr v0`, a0 = +0xF8).  boot_wind_emitter
// stores its a2 there, and its three callers (SequenceKickWind / Box / VolumeShape) all pass
// 0x402E22B0, which is `j isysRequestDeleteObj` with a0 kept.
extern "C" void aomcc_wind_execStopCallback(std::uint32_t ps2CodeWord, std::int32_t obj) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::manager::windStopDeleteObj) {
        ::kernel::isysRequestDeleteObj(obj);  // 0x402E22B0 is `j isysRequestDeleteObj`
        return;
    }
    ::kernel::name_registry::missingFunction("wind emitter +0xF4", ps2CodeWord);
}

// USB mouse callbacks: the word iosMouseSetCallBackFunc keeps (usbdevInit hands it the dispatcher) and
// each node of the dispatcher's list (0x402D2AF0 `jalr v0`), a0 = one report.
namespace manager {
inline int32_t usbdevDispatchMouseCallbacks(const uint8_t* ev);  // RETAIL 0x402D2AC8
inline int32_t usbMouseEventCallback(const uint8_t* ev);         // RETAIL 0x402D1990
}  // namespace manager
extern "C" int32_t aomcc_usbdev_execMouseCallback(std::uint32_t ps2CodeWord, const std::uint8_t* ev) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::usbdevDispatchMouseCallbacks:
        return ::manager::usbdevDispatchMouseCallbacks(ev);
    case fn::manager::usbMouseEventCallback:
        return ::manager::usbMouseEventCallback(ev);
    default:
        ::kernel::name_registry::missingFunction("USB mouse callback", ps2CodeWord);
        return 0;
    }
}

// Sub-link delete function, sub-link class +0xC (0x4028FE08 `jalr v0`, a0 = obj, a1 = class+0x10).
// SetSubLinkObjDeleteFuncInfo's six MANAGER call sites store these four words; none reads a0.
namespace manager {
inline void subLinkDeleteCamVibration(int32_t, int32_t info);     // SequenceKickCameraVibration
inline void subLinkDeleteParticle(int32_t, int32_t info);         // SequenceKickParticle
inline void subLinkDeleteSound(std::int32_t, std::int32_t info);  // SequenceKickSE
inline void subLinkDeleteWind(int32_t, int32_t info);             // SequenceKickWind / Box / VolumeShape
}
extern "C" void aomcc_sublink_execDeleteCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::subLinkDeleteCamVibration:
        ::manager::subLinkDeleteCamVibration(a0, a1);
        return;
    case fn::manager::subLinkDeleteParticle:
        ::manager::subLinkDeleteParticle(a0, a1);
        return;
    case fn::manager::subLinkDeleteSound:
        ::manager::subLinkDeleteSound(a0, a1);
        return;
    case fn::manager::subLinkDeleteWind:
        ::manager::subLinkDeleteWind(a0, a1);
        return;
    default:
        ::kernel::name_registry::missingFunction("sub-link class +0xC", ps2CodeWord);
        return;
    }
}

// PlayScriptAnimationSequence's mode-3 callback, _ScriptAnimationObjDef +0x64 (image 0x400D14A4
// `jalr v0`, a0 = obj).  The three words NICO.DAT's type-99 defs deliver are nullary: each entry
// overwrites a0 with `lui a0,0x4021`.
namespace gamecore {
inline void SCRFuncSetFallRockTimer();
inline void SCRFuncSetFallRockTimerAndSetGroundDestFlag();
inline void SCRSetCrackAnimTimer_retail();
}
extern "C" void aomcc_anim_execSequenceCallback(std::uint32_t ps2CodeWord, std::int32_t /*obj*/) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::SCRFuncSetFallRockTimer:
        ::gamecore::SCRFuncSetFallRockTimer();
        return;
    case fn::gamecore::SCRFuncSetFallRockTimerAndSetGroundDestFlag:
        ::gamecore::SCRFuncSetFallRockTimerAndSetGroundDestFlag();
        return;
    case fn::gamecore::SCRSetCrackAnimTimer:
        ::gamecore::SCRSetCrackAnimTimer_retail();
        return;
    default:
        ::kernel::name_registry::missingFunction("animres +0x64", ps2CodeWord);
        return;
    }
}

namespace manager {
inline void motrootdyn_startchainhang(std::int32_t, std::uint8_t*, const float*);
inline void motrootdyn_startedgepoint(std::int32_t, std::uint8_t*);
inline void motrootdyn_startedgepoint_from_pendulum_with_edge(std::int32_t, std::uint8_t*);
inline void motrootdyn_startfreefall(std::int32_t, std::uint8_t*);
inline void motrootdyn_startfreefall_from_pendulum(std::int32_t, std::uint8_t*);
inline void motrootdyn_startmotionfall(std::int32_t, std::uint8_t*);
inline void motrootdyn_startparentpointxzfit(std::int32_t, std::uint8_t*, const float*);
inline void motrootdyn_startparentpointxzfit_from_falldown(std::int32_t, std::uint8_t*, const float*);
inline void motrootdyn_startparentpointxzfit_from_xzfit(std::int32_t, std::uint8_t*, const float*);
inline void motrootdyn_startparentpointxzfit_from_pendulum(std::int32_t, std::uint8_t*, std::uint8_t*);
inline void motrootdyn_startparentpointxzfit_from_xz(std::int32_t, std::uint8_t*, const float*);
inline void motrootdyn_startpendulum(std::int32_t, std::uint8_t*, std::uint8_t*);
inline void motrootdyn_startpendulum_nochange_parent(std::int32_t, std::uint8_t*, const float*);
inline void motrootdyn_startpendulum_with_VCOL(std::int32_t, std::uint8_t*, const float*);
inline void motrootdyn_startswim(std::int32_t, std::uint8_t*);
inline void motrootdyn_startxz(std::int32_t, std::uint8_t*);
inline void motrootdyn_startxz_from_edgepoint(std::int32_t, std::uint8_t*, std::uint8_t*);
inline void motrootdyn_startxz_from_parentpoint(std::int32_t, std::uint8_t*, const float*);
inline void motrootdyn_startxz_from_pendulum(std::int32_t, std::uint8_t*, const float*);
inline void motrootdyn_startxz_from_xzfit(std::int32_t, std::uint8_t*, const float*);
inline void motrootdyn_startxzfit(std::int32_t, std::uint8_t*);
inline void motrootdyn_startxzfit_from_edgepoint(std::int32_t, std::uint8_t*);
inline void motrootdyn_startxzfit_from_falldown(std::int32_t, std::uint8_t*);
inline void motrootdyn_startxzfit_from_parentpointxzfit(std::int32_t, std::uint8_t*);
inline void motrootdyn_startxzfit_from_pendulum(std::int32_t, std::uint8_t*);
inline void motrootdyn_startxzfit_from_xz(std::int32_t, std::uint8_t*);
}  // namespace manager
inline void motrootdyn_startcharnodeparent(std::int32_t, std::uint8_t*);
extern "C" void aomcc_charRootDyn_execPrepFunc(std::uint32_t ps2CodeWord, std::int32_t obj, std::uint8_t* cc,
                                               std::uint8_t* vec) {
    using namespace ::manager;
    const float* const vf = reinterpret_cast<const float*>(vec);
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::motrootdyn_startchainhang:
        motrootdyn_startchainhang(obj, cc, vf);
        return;
    case fn::manager::motrootdyn_startcharnodeparent:
        ::motrootdyn_startcharnodeparent(obj, cc);
        return;
    case fn::manager::motrootdyn_startedgepoint:
        motrootdyn_startedgepoint(obj, cc);
        return;
    case fn::manager::motrootdyn_startedgepoint_from_pendulum_with_edge:
        motrootdyn_startedgepoint_from_pendulum_with_edge(obj, cc);
        return;
    case fn::manager::motrootdyn_startfreefall:
        motrootdyn_startfreefall(obj, cc);
        return;
    case fn::manager::motrootdyn_startfreefall_from_pendulum:
        motrootdyn_startfreefall_from_pendulum(obj, cc);
        return;
    case fn::manager::motrootdyn_startmotionfall:
        motrootdyn_startmotionfall(obj, cc);
        return;
    case fn::manager::motrootdyn_startparentpointxzfit:
        motrootdyn_startparentpointxzfit(obj, cc, vf);
        return;
    case fn::manager::motrootdyn_startparentpointxzfit_from_falldown:
        motrootdyn_startparentpointxzfit_from_falldown(obj, cc, vf);
        return;
    case fn::manager::motrootdyn_startparentpointxzfit_from_xzfit:
        motrootdyn_startparentpointxzfit_from_xzfit(obj, cc, vf);
        return;
    case fn::manager::motrootdyn_startparentpointxzfit_from_pendulum:
        motrootdyn_startparentpointxzfit_from_pendulum(obj, cc, vec);
        return;
    case fn::manager::motrootdyn_startparentpointxzfit_from_xz:
        motrootdyn_startparentpointxzfit_from_xz(obj, cc, vf);
        return;
    case fn::manager::motrootdyn_startpendulum:
        motrootdyn_startpendulum(obj, cc, vec);
        return;
    case fn::manager::motrootdyn_startpendulum_nochange_parent:
        motrootdyn_startpendulum_nochange_parent(obj, cc, vf);
        return;
    case fn::manager::motrootdyn_startpendulum_with_VCOL:
        motrootdyn_startpendulum_with_VCOL(obj, cc, vf);
        return;
    case fn::manager::motrootdyn_startswim:
        motrootdyn_startswim(obj, cc);
        return;
    case fn::manager::motrootdyn_startxz:
        motrootdyn_startxz(obj, cc);
        return;
    case fn::manager::motrootdyn_startxz_from_edgepoint:
        motrootdyn_startxz_from_edgepoint(obj, cc, vec);
        return;
    case fn::manager::motrootdyn_startxz_from_parentpoint:
        motrootdyn_startxz_from_parentpoint(obj, cc, vf);
        return;
    case fn::manager::motrootdyn_startxz_from_pendulum:
        motrootdyn_startxz_from_pendulum(obj, cc, vf);
        return;
    case fn::manager::motrootdyn_startxz_from_xzfit:
        motrootdyn_startxz_from_xzfit(obj, cc, vf);
        return;
    case fn::manager::motrootdyn_startxzfit:
        motrootdyn_startxzfit(obj, cc);
        return;
    case fn::manager::motrootdyn_startxzfit_from_edgepoint:
        motrootdyn_startxzfit_from_edgepoint(obj, cc);
        return;
    case fn::manager::motrootdyn_startxzfit_from_falldown:
        motrootdyn_startxzfit_from_falldown(obj, cc);
        return;
    case fn::manager::motrootdyn_startxzfit_from_parentpointxzfit:
        motrootdyn_startxzfit_from_parentpointxzfit(obj, cc);
        return;
    case fn::manager::motrootdyn_startxzfit_from_pendulum:
        motrootdyn_startxzfit_from_pendulum(obj, cc);
        return;
    case fn::manager::motrootdyn_startxzfit_from_xz:
        motrootdyn_startxzfit_from_xz(obj, cc);
        return;
    default:
        ::kernel::name_registry::missingFunction("option-node record+4", ps2CodeWord);
        return;
    }
}

namespace manager {
inline void* menuScrollBlockAlloc(std::int32_t ptn);
inline void* paramMenuScrollBlockAlloc(std::int32_t ptn);
inline void* numDialogTextBufferAlloc(std::int32_t ptn);
inline void menuWindowProc(std::int32_t, std::int32_t win);
inline void menuScrollArrowDraw(std::int32_t, std::int32_t win);
inline void menuWindowDestroyCallback(std::int32_t, std::int32_t win);
inline void paramMenuWindowProc(std::int32_t, std::int32_t win);
inline void paramMenuDrawProc(std::int32_t, std::int32_t win);
inline void paramMenuDestroyCallback(std::int32_t, std::int32_t win);
inline void numDialogWindowProc(std::int32_t, std::int32_t win);
inline void numDialogDrawCallback(std::int32_t, std::int32_t win);
inline void numDialogCommitOnDestroy(std::int32_t, std::int32_t win);
inline void yesNoDialogWindowProc(std::int32_t, std::int32_t win);
inline void yesNoDialogDrawProc(std::int32_t, std::int32_t win);
inline void yesNoDialogDestroy(std::int32_t, std::int32_t win);
inline void menuControlDrawCallback(std::int32_t ctl);
inline void menuItemActionCallback(std::int32_t ctl);
inline void numpadControlDrawNop(std::int32_t ctl);
inline void numpadKeyActionCallback(std::int32_t ctl);
inline void yesNoButtonDrawCallback(std::int32_t ctl);
inline void yesNoButtonActionCallback(std::int32_t ctl);
inline void menuDestroyCallback(std::int32_t a0, std::int32_t* md);
}  // namespace manager
inline void debug_move_if_enabled();
namespace gamecore {
inline std::int32_t bossBloodParamGetter0();
inline std::int32_t bossBloodParamGetter1();
inline std::int32_t bossBloodParamGetter2();
inline std::int32_t bossBloodParamGetter3();
inline std::int32_t bossBloodParamGetter4();
inline std::int32_t bossBloodParamGetter5();
inline void stageCameraLookatForGS();
}  // namespace gamecore
extern "C" std::int32_t aomcc_ui_execCodeWord(const char* cell, std::uint32_t ps2CodeWord, std::int32_t a0,
                                              std::int32_t a1, std::int32_t a2) {
    using namespace ::manager;
    auto ptr = [](std::int32_t v) { return static_cast<std::uintptr_t>(static_cast<std::uint32_t>(v)); };
    auto asInt = [](void* p) {
        return static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p)));
    };
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    // window +0x3EC init, (obj[0], win) -> the instance block (arena, <4GB)
    case fn::manager::menuScrollBlockAlloc:
        return asInt(menuScrollBlockAlloc(a0));
    case fn::manager::paramMenuScrollBlockAlloc:
        return asInt(paramMenuScrollBlockAlloc(a0));
    case fn::manager::numDialogTextBufferAlloc:
        return asInt(numDialogTextBufferAlloc(a0));
    // window +0x3F0 / +0x3F4 / +0x3F8 procs, (node or obj[0], win)
    case fn::manager::menuWindowProc:
        menuWindowProc(a0, a1);
        return 0;
    case fn::manager::menuScrollArrowDraw:
        menuScrollArrowDraw(a0, a1);
        return 0;
    case fn::manager::menuWindowDestroyCallback:
        menuWindowDestroyCallback(a0, a1);
        return 0;
    case fn::manager::paramMenuWindowProc:
        paramMenuWindowProc(a0, a1);
        return 0;
    case fn::manager::paramMenuDrawProc:
        paramMenuDrawProc(a0, a1);
        return 0;
    case fn::manager::paramMenuDestroyCallback:
        paramMenuDestroyCallback(a0, a1);
        return 0;
    case fn::manager::numDialogWindowProc:
        numDialogWindowProc(a0, a1);
        return 0;
    case fn::manager::numDialogDrawCallback:
        numDialogDrawCallback(a0, a1);
        return 0;
    case fn::manager::numDialogCommitOnDestroy:
        numDialogCommitOnDestroy(a0, a1);
        return 0;
    case fn::manager::yesNoDialogWindowProc:
        yesNoDialogWindowProc(a0, a1);
        return 0;
    case fn::manager::yesNoDialogDrawProc:
        yesNoDialogDrawProc(a0, a1);
        return 0;
    case fn::manager::yesNoDialogDestroy:
        yesNoDialogDestroy(a0, a1);
        return 0;
    // control ctl+0xC0 / +0xC4, (ctl)
    case fn::manager::menuControlDrawCallback:
        menuControlDrawCallback(a0);
        return 0;
    case fn::manager::menuItemActionCallback:
        menuItemActionCallback(a0);
        return 0;
    case fn::manager::numpadControlDrawNop:
        numpadControlDrawNop(a0);
        return 0;
    case fn::manager::numpadKeyActionCallback:
        numpadKeyActionCallback(a0);
        return 0;
    case fn::manager::yesNoButtonDrawCallback:
        yesNoButtonDrawCallback(a0);
        return 0;
    case fn::manager::yesNoButtonActionCallback:
        yesNoButtonActionCallback(a0);
        return 0;
    // createMenu item rec[5..7], (win, ctl, rec)
    // menu-work destroy words: md[5] / md[6] (a0, md), param mw[3] (win, md)
    case fn::manager::menuDestroyCallback:
        menuDestroyCallback(a0, reinterpret_cast<std::int32_t*>(ptr(a1)));
        return 0;
    // param-menu item +4 getters, () -> the value cell
    case fn::gamecore::bossBloodParamGetter0:
        return ::gamecore::bossBloodParamGetter0();
    case fn::gamecore::bossBloodParamGetter1:
        return ::gamecore::bossBloodParamGetter1();
    case fn::gamecore::bossBloodParamGetter2:
        return ::gamecore::bossBloodParamGetter2();
    case fn::gamecore::bossBloodParamGetter3:
        return ::gamecore::bossBloodParamGetter3();
    case fn::gamecore::bossBloodParamGetter4:
        return ::gamecore::bossBloodParamGetter4();
    case fn::gamecore::bossBloodParamGetter5:
        return ::gamecore::bossBloodParamGetter5();
    // param-menu mw[2] per-frame (win, mw) and item +0xC frame (win)
    case fn::gamecore::debug_move_if_enabled:
        ::debug_move_if_enabled();
        return 0;
    case fn::gamecore::stageCameraLookatForGS:
        ::gamecore::stageCameraLookatForGS();
        return 0;
    // The yes/no answer 0x402E3170 stays unmapped: it writes through the loader ELF's FileWrite
    // import, which has no host body.
    default:
        break;
    }
    ::kernel::name_registry::missingFunction(cell, ps2CodeWord);
    return 0;
}

namespace gamecore {
inline void processCharacterActionDamage(std::int32_t obj);
namespace player_start_re {
inline void afterMotOrientWeaponSelectionChange(std::int32_t obj);
}
}  // namespace gamecore
// The character class control and after-motion-orient callbacks processCharaCtrlMailAndMotion runs.
extern "C" void aomcc_charCtrl_execControlCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::processCharacterActionDamage:
        ::gamecore::processCharacterActionDamage(a0);
        return;
    case fn::gamecore::afterMotOrientWeaponSelectionChange:
        ::gamecore::player_start_re::afterMotOrientWeaponSelectionChange(a0);
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("character control callback", ps2CodeWord, "(a0=0x%08x a1=0x%08x)",
                                             static_cast<unsigned>(a0), static_cast<unsigned>(a1));
}

namespace gamecore {
inline void drawSingleMapMarker(float* pos, std::uint8_t* work);
}
// getSmallAnimalSaveTypePos's a0 (0x401B5900 `jalr s8`; a0 = the layout point, a1 = its a1).
extern "C" void aomcc_smallAnimal_execPosCallback(std::uint32_t ps2CodeWord, std::uint8_t* item, std::uint8_t* param) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::drawSingleMapMarker:  // updateMinimapCollectionUI's a0
        ::gamecore::drawSingleMapMarker(reinterpret_cast<float*>(item), param);
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("small-animal position callback", ps2CodeWord);
}
