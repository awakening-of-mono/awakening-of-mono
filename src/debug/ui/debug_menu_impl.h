#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)

#include "debug_ui.h"              // DebugUI + manager::dbg:: helpers (already present via runtime.h)
#include "../warp_boss_backend.h"  // requestStageLoad
#include "../../kernel/platform/settings_backend.h"
#include "../../kernel/platform/frame_rate_backend.h"
#include "../../gamecore/ui/achievements_backend.h"

#include <cstdlib>  // std::getenv
#include <cstring>
#include <vector>
#if !defined(_WIN32) && defined(__GLIBC__)
#include <iconv.h>
#endif

#include "../../manager/render/screen_effects_includes.h"  // getShadowDispFlag / getShadowDebug
#include "../../manager/sprite/sprite_draw_uv_st.h"
#include "../../manager/tex/tex_object.h"
#include "../../manager/tex/tex_trans.h"
#include "../../manager/tex/tex_scale_clut.h"
#include "../../manager/render/get_stack_view_flag.h"                      // getStackViewFlag
#include "../../manager/render/layout_sort.h"                              // motionBlurTestType
#include "../../manager/render/camera_blur_params.h"                       // getCameraBlurSw
#include "../../manager/particle/particle_effect.h"                        // getPtclDisp
#include "../../manager/render/zfog.h"                                     // getBgFogOffset
#include "../../manager/root_dynamics/root_fitting_ik_switch_accessors.h"  // getRootFittingEnableFlag
#include "../../manager/root_dynamics/root_dynamics_mode_handlers.h"
#include "../../manager/root_dynamics/reset_expression_local_height_diff.h"
#include "../../manager/motion/get_jump_speed_limit_enable_flag.h"  // getJumpSpeedLimitEnableFlag
#include "../../gamecore/debug/debug_status_mode_accessors.h"       // getDispGpsMarker / getGpsGridWidth
#include "../camera/free_cam.h"  // aom::freeCam() — host free-fly camera status panel
#include "../../gamecore/camera/debug_camera_accessor.h"
#include "../../gamecore/camera/camera_options_backend.h"
#include "../../gamecore/stage/terrain_settings_backend.h"
#include "../../gamecore/gameflow/gameflow_accessors.h"
#include "../../gamecore/game_util/game_main_loop.h"
#include "../../gamecore/animation/gaze_ctrl_work.h"
#include "../../manager/nico/script_switch_disp_sw.h"  // gamecore debug-camera view-angle / disp-model accessors (Rule-9 light header)

namespace manager {

template <class T> inline void* origCell(T* p) {
    return const_cast<void*>(static_cast<const void*>(p));
}
template <class T> inline void* origCell(T v) {
    return reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(v)));
}
#define AOM_ORIG_CELL(expr) (+[]() -> void* { return ::manager::origCell(expr); })

// One createParamMenu item (stride 0x38): +0 label, +4 getter, +8 setter, +0x14 type,
// +0x18/+0x1c min/max, +0x2c value-label table (shown entry = table[*cell - min]).
struct OrigParamRow {
    const char* label;
    void* (*cell)();      // the preview getter; null when unbound
    const char* unbound;  // why, when cell is null
    int type;             // 0 int, 2 float
    float lo, hi;
    const char* const* names;  // value labels, or null
    void (*setter)();          // the preview body the binary's +0x8 setter reaches, or null
};

extern std::uint32_t& fsEffectListHead;   // link_globals.cpp
extern std::uint32_t& fsEffectFogRecord;  // link_globals.cpp

namespace orig {
inline const char* const kOffOn[] = {"off", "on"};
inline const char* const kOffOnC[] = {"Off", "On"};
inline const char* const kOnOff[] = {"on", "off"};
inline const char* const kNoOk[] = {"No", "OK"};
inline const char* const kPrintf[] = {"off", "Async", "Sync"};
inline const char* const kCollPerf[] = {"None", "By finder OBJ only", "All chara OBJ"};
inline const char* const kHideDisp[] = {"Hide", "Disp", "DetailVi"};
inline const char* const kFrame[] = {"Vari", "Fixed 1/30"};
inline const char* const kAnimeTs[] = {"50%",  "55%",  "60%",  "65%",  "70%",  "75%",  "80%",
                                       "85%",  "90%",  "95%",  "100%", "105%", "110%", "115%",
                                       "120%", "125%", "130%", "135%", "140%", "145%", "150%"};
inline const char* const kSubObj[] = {"Base only", "Show all", "Base + cross"};
inline const char* const kFreeze[] = {"NrmlOper", "Geometry all stop", "AddMot(asGaze)"};
inline const char* const kBossSts[] = {"off", "Master", "Debug"};
inline const char* const kMotTgt[] = {"AllTransitObjs", "Chara only", "LWS TransBody", "Target only",
                                      "Player only",    "Horse",      "BossOnly"};
inline const char* const kInterp[] = {
    "Transit frame", "NoInterp",   "Frc 1 frm",  "Frc 2 frm",  "Frc 3 frm",  "Frc 4 frm",  "Frc 5 frm",  "Frc 6 frm",
    "Frc 7 frm",     "Frc 8 frm",  "Frc 9 frm",  "Frc 10 frm", "Frc 11 frm", "Frc 12 frm", "Frc 13 frm", "Frc 14 frm",
    "Frc 15 frm",    "Frc 16 frm", "Frc 17 frm", "Frc 18 frm", "Frc 19 frm", "Frc 20 frm"};
inline const char* const kVolColl[] = {"Hide", "Keep", "Base"};
inline const char* const kAddMot[] = {"None", "AddTransit + AddSync", "AddTrans", "AdditiveSync"};
inline const char* const kEdge[] = {"Hide", "Move R", "Move L"};
inline const char* const kPcWin[] = {"off", "Current", "Peek", "Now", "Current+Peek"};
inline const char* const kPcType[] = {"CPU Cycle;D Cash Miss",
                                      "I Cash Miss;CPU Cycle",
                                      "Single inst:Dual inst",
                                      "Br issued:Br miss",
                                      "BTAC miss:TLB miss",
                                      "ITLB miss:DTLB miss",
                                      "DTLB ac:WBB sru",
                                      "NB load:WBB bru",
                                      "WBB sr:WBB braf",
                                      "WBB br:WBB brf",
                                      "CPU address:CPU data",
                                      "Instruction:Non-BDS",
                                      "COP2:COP1",
                                      "Load:Store"};
inline const char* const kSolar[] = {"None", "SKY_GROW", "SOLAR_FLARE"};
inline const char* const kFogMode[] = {"Don't", "Do"};

inline constexpr const char* kAbsent = "no symbol of this name in the retail build";
inline constexpr const char* kToolCell = "cell is local to the DBGCORE module, which retail does not ship";
inline constexpr const char* kGrpCell = "getter is local to the GRPTOOLS module, which retail does not ship";
inline constexpr const char* kZero = "the retail getter returns 0 (compiled out of this build)";
inline constexpr const char* kDead = "no code in preview, retail or e3demo reads this cell";
inline constexpr const char* kDeadMuteki = "only DebugGetMutekiMode reads this cell, and nothing calls it in any build";
inline constexpr const char* kDeadPcWin = "only GetDebPcWin* reads this cell, and nothing calls it in any build";
inline constexpr const char* kDeadGeoDebug =
    "read only by st_geodebug, which createDebugSubThreads starts; nothing in retail calls that (DBGCORE did)";
inline constexpr const char* kDeadSpriteDisp = "only kPrintfAsSprite reads this cell, and nothing calls it in retail";
inline constexpr const char* kDeadCamModel =
    "read only on the doit_game_camera_model path, which nothing creates in any build";
inline constexpr const char* kDeadObjInfo =
    "only is_disp_debug_object_info and the unnamed GAMECORE 0x40100F08 read this cell; nothing in retail calls either";
inline constexpr const char* kDeadCollDisp =
    "read only by the unnamed GAMECORE 0x40101140 and DebugSnapShot; nothing in retail calls either";
inline constexpr const char* kDeadSnapShot =
    "read only by DebugSnapShot, which nothing in retail calls; its SnapShotHigh is not in the retail build";
inline constexpr const char* kDeadStatus = "read only by camdebug_for_new_camera's demoUpdateFrame, "
                                           "DebugDispMotionTurnRequest and the unnamed GAMECORE 0x401015F0; "
                                           "nothing in retail calls them";
inline constexpr const char* kDeadRootFit =
    "only getRootFittingEnableFlag reads this cell, and nothing in retail calls it";
inline constexpr const char* kDeadIkExpr =
    "only getIkExpressionSw / getIkExpressionSwBool read this cell, and nothing in retail calls them";
inline constexpr const char* kDeadColLight =
    "only getColLightDebugSts / GetColLightDebugSts read this cell, and nothing in retail calls them";

inline constexpr const char* kDeadMemWarn =
    "retail createBinaryMemoryInfoWindow is empty and the window procs that read the cell are in a table nothing "
    "references";

#define AOM_ROW_NONE(label, why) {label, nullptr, why, 0, 0.0f, 0.0f, nullptr, nullptr}

// DEBUGPARAM, "Debug parameters" (DBGCORE .data 0xb628, 116 items, every one type 0).
inline const OrigParamRow kDebugParam[] = {
    AOM_ROW_NONE("GL Debug disp", kAbsent),
    AOM_ROW_NONE("Option menu display when pausing", kAbsent),
    AOM_ROW_NONE("Auto load start", "gameflowGetAutoLoadStart has no retail symbol"),
    {"DemoAct", AOM_ORIG_CELL(::gamecore::getDemoEnableFlag()), nullptr, 0, 0, 1, kOffOn, nullptr},
    AOM_ROW_NONE("Demo debug message display", kAbsent),
    AOM_ROW_NONE("Demo bars", kDead),
    {"# NumGameClears", AOM_ORIG_CELL(::gamecore::getGameClearCntAdrs()), nullptr, 0, 0, 255, nullptr, nullptr},
    // setter DBGCORE 0x3a28: setGameHardMode(getGameHardMode())
    {"# Hard mode", AOM_ORIG_CELL(::gamecore::getGameHardModeAdrs()), nullptr, 0, 0, 1, kOffOn,
     +[] { ::gamecore::setGameHardMode(::gamecore::getGameHardMode()); }},
    {"#ICO hasSave", AOM_ORIG_CELL(::gamecore::getGameDataExistIcoDataAdrs()), nullptr, 0, 0, 1, kNoOk, nullptr},
    {"Font background", AOM_ORIG_CELL(::manager::getFontBoard()), nullptr, 0, 0, 1, kOffOn, nullptr},
    {"Window transp", AOM_ORIG_CELL(::manager::windowSemiTransRate()), nullptr, 0, 0, 5, nullptr, nullptr},
    AOM_ROW_NONE("print output", kDead),
    // getter DBGCORE 0x38d0: _optionWorkPtr(17)
    {"Vibr on", AOM_ORIG_CELL(::gamecore::_optionWorkPtr(17)), nullptr, 0, 0, 1, kOffOn, nullptr},
    AOM_ROW_NONE("Camera mode", kToolCell),
    AOM_ROW_NONE("On posing, onlyPlayerMove", kDead),
    AOM_ROW_NONE("Performance counter", kToolCell),
    AOM_ROW_NONE("Default size of", kToolCell),
    AOM_ROW_NONE("Performance log", kToolCell),
    AOM_ROW_NONE("Performance graph", kToolCell),
    AOM_ROW_NONE("Collision performance disp", kDead),
    AOM_ROW_NONE("Performance warn printf", kDead),
    AOM_ROW_NONE("Memory mon", kToolCell),
    AOM_ROW_NONE("Memory warn window", kDeadMemWarn),
    AOM_ROW_NONE("Memory warn win simple disp", kDeadMemWarn),
    AOM_ROW_NONE("Subthread stack CHECK (need FILL)", kDead),
    AOM_ROW_NONE("MemSafeProc(safe/forceFillAtFree)", kDead),
    // setter DBGCORE 0x38a8: setFrameRateMode()
    {"Frame rate", AOM_ORIG_CELL(::getFrameRateMode()), nullptr, 0, 0, 1, kFrame,
     +[] { ::gamecore::setFrameRateMode(); }},
    AOM_ROW_NONE("Frame advance", kAbsent),
    AOM_ROW_NONE("Time scale", kToolCell),
    AOM_ROW_NONE("Anime time scale (product adj)", kDead),
    AOM_ROW_NONE("Timer disp", kToolCell),
    {"# Data read force cancel", AOM_ORIG_CELL(::getSheetDebugNoLoadMode()), nullptr, 0, 0, 1, kOffOn, nullptr},
    AOM_ROW_NONE("SE Trig test", kDead),
    AOM_ROW_NONE("Seamless stage status display", kToolCell),
    {"Seamless stage High", AOM_ORIG_CELL(::gamecore::getSeamlessStageHighModelDispDistDefault()), nullptr, 0, 0, 2,
     nullptr, nullptr},
    {"Seamless stage Middle", AOM_ORIG_CELL(::gamecore::getSeamlessStageMiddleModelDispDistDefault()), nullptr, 0, 0, 3,
     nullptr, nullptr},
    AOM_ROW_NONE("Area staff disp", kToolCell),
    AOM_ROW_NONE("AreaBoundDisp", kToolCell),
    AOM_ROW_NONE("AreaBoundaryPolyDisp", kToolCell),
    {"CRTC FlickerSuppress", AOM_ORIG_CELL(&::kernel::getAntiAlias()), nullptr, 0, 0, 1, kOffOn, nullptr},
    AOM_ROW_NONE("Game camera disp in debug cam mode", kDeadCamModel),
    AOM_ROW_NONE("Object display type 1", kAbsent),
    {"Object display type 2", AOM_ORIG_CELL(::manager::getSubObjDispSw()), nullptr, 0, 0, 2, kSubObj, nullptr},
    {"FullScreenEffect", AOM_ORIG_CELL(::manager::getFullScreenEffect()), nullptr, 0, 0, 1, kOffOn, nullptr},
    {"Shadow disp", AOM_ORIG_CELL(::manager::getShadowDispFlag()), nullptr, 0, 0, 1, kOffOn, nullptr},
    {"Particle display", AOM_ORIG_CELL(::manager::getPtclDisp()), nullptr, 0, 0, 1, kOffOn, nullptr},
    AOM_ROW_NONE("Particle printf level", kDead),
    AOM_ROW_NONE("ExtrAcrLWSDisp", kDead),
    AOM_ROW_NONE("Sprite display", kDeadSpriteDisp),
    AOM_ROW_NONE("Debug object info disp", kDeadObjInfo),
    AOM_ROW_NONE("Paint effect on boss kill", kDead),
    AOM_ROW_NONE("Maximum texture size", kAbsent),
    AOM_ROW_NONE("Texture forced mipmap type", kAbsent),
    AOM_ROW_NONE("Pseudo chara motion blur", kDead),
    AOM_ROW_NONE("Test type", kDead),
    AOM_ROW_NONE("PlayerInvincibl", kDeadMuteki),
    AOM_ROW_NONE("PauseDsp", kDead),
    AOM_ROW_NONE("SmryMAX", kDead),
    AOM_ROW_NONE("NoGripChng", kDead),
    AOM_ROW_NONE("Force release player jump script key", kAbsent),
    // setter DBGCORE 0x38e8: setFreezeBossFlag()
    {"Boss freeze", AOM_ORIG_CELL(::gamecore::getFreezeBossFlag()), nullptr, 0, 0, 2, kFreeze,
     +[] { ::gamecore::setFreezeBossFlag(); }},
    {"# Boss PAD2 Control", AOM_ORIG_CELL(::gamecore::getBossExtControl()), nullptr, 0, 0, 1, kOffOn, nullptr},
    AOM_ROW_NONE("Boss status disp", kDead),
    AOM_ROW_NONE("Motion debug printf", kDead),
    AOM_ROW_NONE("Motion debug printf Target", kDead),
    AOM_ROW_NONE("Motion interp", kDead),
    AOM_ROW_NONE("SpecialNoWallJudge", kDead),
    AOM_ROW_NONE("StopColInvalidatOnPlayback", kDead),
    AOM_ROW_NONE("Collision disp", kDeadCollDisp),
    AOM_ROW_NONE("VirtVeWallDisp", kDead),
    AOM_ROW_NONE("VirtualOopsWallDisp", kAbsent),
    AOM_ROW_NONE("Collision finder disp", kDead),
    AOM_ROW_NONE("CollisionMissDistDisp", kDead),
    AOM_ROW_NONE("Colli detect disp", kDead),
    AOM_ROW_NONE("LWS Debug disp", kDead),
    AOM_ROW_NONE("LWS Debug disp 2 (Volume disp)", kDead),
    AOM_ROW_NONE("Collision volume debug display", kDead),
    AOM_ROW_NONE("Bone collision debug display", kDead),
    AOM_ROW_NONE("Acceleration disp", kDead),
    {"Force control target AI Permit", AOM_ORIG_CELL(::gamecore::getTargetAIControlMode()), nullptr, 0, 0, 1, kOffOn,
     nullptr},
    AOM_ROW_NONE("Script switch debug display", kDead),
    AOM_ROW_NONE("Status display of target object", kDeadStatus),
    AOM_ROW_NONE("AdditiveMotAllow", kDead),
    AOM_ROW_NONE("Camera target GPS Marker disp", kDeadGeoDebug),
    AOM_ROW_NONE("GPSMarkrSpacing", kDeadGeoDebug),
    AOM_ROW_NONE("NoRouteMove", kDead),
    AOM_ROW_NONE("RouteUpDownMKyoka", kDeadRootFit),
    AOM_ROW_NONE("RootVerticalMoveProcDisp", kDead),
    AOM_ROW_NONE("IKProcAlow", kDead),
    AOM_ROW_NONE("IK Proc dbg disp", kAbsent),
    AOM_ROW_NONE("IK Expression", kDeadIkExpr),
    AOM_ROW_NONE("Edge catch debug disp", kDead),
    AOM_ROW_NONE("AirResistAtten", kDead),
    AOM_ROW_NONE("Speed limit ctrl on jump", kDead),
    AOM_ROW_NONE("Fog DbgDispCount", kAbsent),
    AOM_ROW_NONE("Work LightDebugDispCount", kAbsent),
    AOM_ROW_NONE("Global LightDebugDispCount", kAbsent),
    AOM_ROW_NONE("Game LightDebugDispCount", kAbsent),
    AOM_ROW_NONE("PlayerLight DetailView", kDeadColLight),
    AOM_ROW_NONE("DtailPCDispSel", kDeadPcWin),
    AOM_ROW_NONE("Detail PCTYPE", kDeadPcWin),
    AOM_ROW_NONE("Detail PC ctgry", kDeadPcWin),
    AOM_ROW_NONE("Parent attr reset in debug-move", kZero),
    AOM_ROW_NONE("Char ScriptDisp Type", kZero),
    AOM_ROW_NONE("Char ScriptMotion forced stop", kZero),
    AOM_ROW_NONE("Path debug disp", kAbsent),
    AOM_ROW_NONE("Path volume disp", kAbsent),
    AOM_ROW_NONE("Vision dbg disp", kZero),
    AOM_ROW_NONE("script printf", kZero),
    AOM_ROW_NONE("Horse wander", kZero),
    AOM_ROW_NONE("Horse bikko", kZero),
    AOM_ROW_NONE("Small animal dbgMode", kZero),
    AOM_ROW_NONE("DispOffAtStart", kAbsent),
    AOM_ROW_NONE("Want to see event cam?", kDead),
    AOM_ROW_NONE("Snapshot size", kDeadSnapShot),
    AOM_ROW_NONE("Snapshot format", kDeadSnapShot),
};

// FSEFFECTTOOL, "Full Screen Effect Tool" (GRPTOOLS .data 0x4210, 46 items), reached by
// DEBUGTOOL > TOOL_FSEFFECT. Fog rows' setter is GRPTOOLS 0x310 -> changeFogParam; refraction
// rows' is 0x328 -> refractionInit, which retail replaced with inWaterEffectInit (no realloc here).
inline const OrigParamRow kFsEffect[] = {
    {"Shadow strength", AOM_ORIG_CELL(::manager::getShadowIntensity()), nullptr, 0, 0, 128, nullptr, nullptr},
    {"Shadow debugDisp", AOM_ORIG_CELL(::manager::getShadowDebug()), nullptr, 0, 0, 1, kOffOnC, nullptr},
    AOM_ROW_NONE("Player shadow length", kGrpCell),
    AOM_ROW_NONE("Boss shadow length", kGrpCell),
    {"DepthOfField", AOM_ORIG_CELL(::manager::getDepthOfFieldSw()), nullptr, 0, 0, 1, kOffOnC, nullptr},
    {"DepthOfField Level", AOM_ORIG_CELL(::manager::getDepthOfFieldLevel()), nullptr, 0, 0, 2, nullptr, nullptr},
    {"DOF Number planes", AOM_ORIG_CELL(::manager::getDepthOfFieldPlanes()), nullptr, 0, 0, 16, nullptr, nullptr},
    {"DOF Start Z (m)", AOM_ORIG_CELL(::manager::getDepthOfFieldNearZ()), nullptr, 0, 0, 500, nullptr, nullptr},
    {"Motion blur", AOM_ORIG_CELL(::manager::getMBlur()), nullptr, 0, 0, 127, nullptr, nullptr},
    {"Boss effect blur level", AOM_ORIG_CELL(::manager::getBossEffectBlurLevel()), nullptr, 0, 0, 16, nullptr, nullptr},
    {"Boss effect color R", AOM_ORIG_CELL(::manager::getBossEffectColorR()), nullptr, 0, 0, 255, nullptr, nullptr},
    {"Boss effect color G", AOM_ORIG_CELL(::manager::getBossEffectColorG()), nullptr, 0, 0, 255, nullptr, nullptr},
    {"Boss effect color B", AOM_ORIG_CELL(::manager::getBossEffectColorB()), nullptr, 0, 0, 255, nullptr, nullptr},
    {"Boss effect alpha", AOM_ORIG_CELL(::manager::getBossEffectBlendRatio()), nullptr, 0, 0, 255, nullptr, nullptr},
    {"BossEff contour alpha", AOM_ORIG_CELL(::manager::getBossEffectOutLine()), nullptr, 0, 0, 255, nullptr, nullptr},
    {"Reflect", AOM_ORIG_CELL(::manager::getSpecularity()), nullptr, 2, 0, 1, nullptr, nullptr},
    {"WaterRefl blurLevel", AOM_ORIG_CELL(::manager::getRefBlurLevel()), nullptr, 0, 0, 2, nullptr, nullptr},
    {"UWatrShakeSpeed", AOM_ORIG_CELL(::manager::getRefractBlurSpeed()), nullptr, 2, 0, 1, nullptr,
     +[] { ::manager::inWaterEffectInit(0); }},
    {"UnderWaterShakeSpeedVariRange", AOM_ORIG_CELL(::manager::getRefractBlurSpeedRand()), nullptr, 2, 0, 1, nullptr,
     +[] { ::manager::inWaterEffectInit(0); }},
    {"UWatrVariation", AOM_ORIG_CELL(::manager::getRefractBlurLevel()), nullptr, 2, 0, 1, nullptr,
     +[] { ::manager::inWaterEffectInit(0); }},
    {"UWatrVariation Range", AOM_ORIG_CELL(::manager::getRefractBlurLevelRand()), nullptr, 2, 0, 1, nullptr,
     +[] { ::manager::inWaterEffectInit(0); }},
    {"UWatrVari AspectRatio", AOM_ORIG_CELL(::manager::getRefractLengthRatio()), nullptr, 2, 0, 2, nullptr, nullptr},
    {"UWatrVari BlendRate", AOM_ORIG_CELL(::manager::getRefractBlendRatio()), nullptr, 0, 0, 128, nullptr, nullptr},
    {"UWatrVari Brightness", AOM_ORIG_CELL(::manager::getRefractBrightness()), nullptr, 0, 0, 255, nullptr, nullptr},
    {"SolarFlare Proc", AOM_ORIG_CELL(::manager::getSolarFlareSw()), nullptr, 0, 0, 2, kSolar, nullptr},
    {"SolarFlare Blur", AOM_ORIG_CELL(::manager::getSolarFlareBlur()), nullptr, 0, 0, 127, nullptr, nullptr},
    {"SolarFlr Bright", AOM_ORIG_CELL(::manager::getSolarFlareSolarLevel()), nullptr, 0, 0, 255, nullptr, nullptr},
    {"SolarGlowBright", AOM_ORIG_CELL(::manager::getSolarGlowLevel()), nullptr, 0, 0, 255, nullptr, nullptr},
    {"SolarFlare R", AOM_ORIG_CELL(::manager::getSolarFlareColorR()), nullptr, 0, 0, 255, nullptr, nullptr},
    {"SolarFlare G", AOM_ORIG_CELL(::manager::getSolarFlareColorG()), nullptr, 0, 0, 255, nullptr, nullptr},
    {"SolarFlare B", AOM_ORIG_CELL(::manager::getSolarFlareColorB()), nullptr, 0, 0, 255, nullptr, nullptr},
    {"SolarFlare SamplePixels", AOM_ORIG_CELL(::manager::getSolarFlareSamplePix()), nullptr, 0, 0, 128, nullptr,
     nullptr},
    {"Fog pos near", AOM_ORIG_CELL(::manager::getFogNearDist()), nullptr, 2, 1, 16777216.0f, nullptr,
     +[] { ::changeFogParam(); }},
    {"Fog pos far", AOM_ORIG_CELL(::manager::getFogFarDist()), nullptr, 2, 1, 16777216.0f, nullptr,
     +[] { ::changeFogParam(); }},
    {"Fog near point rate", AOM_ORIG_CELL(::manager::getFogNearRate()), nullptr, 2, 0, 255, nullptr,
     +[] { ::changeFogParam(); }},
    {"Fog far point rate", AOM_ORIG_CELL(::manager::getFogFarRate()), nullptr, 2, 0, 255, nullptr,
     +[] { ::changeFogParam(); }},
    {"Fog color R", AOM_ORIG_CELL(::manager::getFogColorR()), nullptr, 0, 0, 255, nullptr, +[] { ::changeFogParam(); }},
    {"Fog color G", AOM_ORIG_CELL(::manager::getFogColorG()), nullptr, 0, 0, 255, nullptr, +[] { ::changeFogParam(); }},
    {"Fog color B", AOM_ORIG_CELL(::manager::getFogColorB()), nullptr, 0, 0, 255, nullptr, +[] { ::changeFogParam(); }},
    {"Fog offset", AOM_ORIG_CELL(::manager::getFogOffset()), nullptr, 0, 0, 255, nullptr, +[] { ::changeFogParam(); }},
    {"BGIntrp", AOM_ORIG_CELL(::manager::getFogMode()), nullptr, 0, 0, 1, kFogMode, +[] { ::changeFogParam(); }},
    {"BG Fog interp step", AOM_ORIG_CELL(::manager::getZFogDivide()), nullptr, 0, 1, 128, nullptr, nullptr},
    {"BG Fog interp width(m)", AOM_ORIG_CELL(::manager::getZFogWidth()), nullptr, 2, 10, 200, nullptr, nullptr},
    {"BG Fog farPoint margin(m)", AOM_ORIG_CELL(::manager::getZFogFarMargin()), nullptr, 2, 0, 100, nullptr, nullptr},
    {"BG Fog far point(m)", AOM_ORIG_CELL(::manager::getZFogFar()), nullptr, 2, 0, 2000, nullptr, nullptr},
    {"BG Transit margin(m)", AOM_ORIG_CELL(::manager::getZFogScissorMargin()), nullptr, 2, 1, 100, nullptr, nullptr},
};
#undef AOM_ROW_NONE

// Lock marks each edited row's field "unset" (all ones, -1 or -1.0f) in the area's effect records, so
// effectSet (RETAIL MANAGER 0x4020D720), which re-applies them every frame, leaves the edited cell
// alone. rec 0: every record on the list at 0x40319890 (node: +0 record, +4 next), fields as
// fsEffectApply (RETAIL MANAGER 0x4020D048) reads them; rec 1: the fog record at *0x4032AB30.
struct FsLockField {
    int8_t rec;
    uint8_t word;
    uint32_t mask;  // 0: the whole word is a float, unset as -1.0f
};
inline constexpr int kFsRows = static_cast<int>(sizeof(kFsEffect) / sizeof(kFsEffect[0]));
inline constexpr FsLockField kFsLockMap[kFsRows] = {
    {0, 13, 0xFFFFFFFFu},
    {-1, 0, 0},
    {-1, 0, 0},
    {-1, 0, 0},  //  0..3 shadow
    {0, 5, 0x3u},
    {0, 5, 0x3Cu},
    {0, 5, 0xFFC0u},
    {0, 5, 0xFFFF0000u},  //  4..7 DOF
    {0, 14, 0x1FFu},      //  8 mblur
    {0, 21, 0x1Fu},
    {0, 21, 0x3FE0u},
    {0, 21, 0x7FC000u},
    {0, 21, 0xFF800000u},  //  9..12 boss
    {0, 22, 0xFFFFu},
    {0, 22, 0xFFFF0000u},  // 13..14
    {0, 12, 0},
    {0, 6, 0x1Cu},  // 15..16
    {0, 7, 0},
    {0, 8, 0},
    {0, 9, 0},
    {0, 10, 0},  // 17..20 refract
    {0, 11, 0},
    {0, 6, 0x3FE0u},
    {0, 6, 0x7FC000u},  // 21..23
    {0, 2, 0x1Fu},
    {0, 2, 0x3FE0u},
    {0, 2, 0x7FC000u},
    {0, 2, 0xFF800000u},  // 24..27 solar
    {0, 3, 0x1FFu},
    {0, 3, 0x3FE00u},
    {0, 3, 0x7FC0000u},
    {0, 4, 0xFFFFFFFFu},  // 28..31
    {1, 1, 0},
    {1, 2, 0},
    {1, 3, 0},
    {1, 4, 0},  // 32..35 fog
    {1, 5, 0xFFFFFFFFu},
    {1, 6, 0xFFFFFFFFu},
    {1, 7, 0xFFFFFFFFu},
    {1, 8, 0xFFFFFFFFu},  // 36..39
    {0, 23, 0xFFFFu},
    {0, 23, 0xFFFFu},  // 40..41 fog mode
    {-1, 0, 0},
    {-1, 0, 0},
    {-1, 0, 0},
    {-1, 0, 0},  // 42..45 zfog
};

struct FsLockState {
    bool on = false;
    bool edited[kFsRows] = {};
    uint32_t bits[kFsRows] = {};
    struct Saved {
        uint32_t addr, orig;
    };
    std::vector<Saved> saved;  // record words overwritten, restored on unlock
};
inline FsLockState& fsLock() {
    static FsLockState s;
    return s;
}

inline void fsLockRecord(int row) {
    void* c = (row >= 0 && row < kFsRows && kFsEffect[row].cell) ? kFsEffect[row].cell() : nullptr;
    if (!dbg::ptrReadable(c))
        return;
    fsLock().edited[row] = true;
    std::memcpy(&fsLock().bits[row], c, 4);
}

// The records effectSet applies this frame: rec 0 the list's, rec 1 the fog record.
template <class F> inline void fsLockForEachRecord(F&& f) {
    using ::kernel::ps2mem::ps2ptr;
    int guard = 0;
    for (uint32_t node = ::manager::fsEffectListHead; node != 0 && guard < 64; ++guard) {
        const uint32_t* n = ps2ptr<uint32_t>(node);
        if (!dbg::ptrReadable(n))
            break;
        if (n[0] != 0)
            f(0, n[0]);
        node = n[1];
    }
    if (const uint32_t fog = ::manager::fsEffectFogRecord)
        f(1, fog);
}

inline void fsLockTick() {
    using ::kernel::ps2mem::ps2ptr;
    FsLockState& L = fsLock();
    if (!L.on)
        return;
    bool fog = false;
    for (int r = 0; r < kFsRows; ++r) {
        if (!L.edited[r])
            continue;
        void* c = kFsEffect[r].cell();
        if (dbg::ptrReadable(c))
            std::memcpy(c, &L.bits[r], 4);
        fog |= kFsLockMap[r].rec == 1;
    }
    fsLockForEachRecord([&](int rec, uint32_t base) {
        for (int r = 0; r < kFsRows; ++r) {
            const FsLockField& m = kFsLockMap[r];
            if (!L.edited[r] || m.rec != rec)
                continue;
            const uint32_t addr = base + 4u * m.word;
            uint32_t* const p = ps2ptr<uint32_t>(addr);
            if (!dbg::ptrReadable(p))
                continue;
            bool known = false;
            for (const FsLockState::Saved& s : L.saved)
                known |= (s.addr == addr);
            if (!known)
                L.saved.push_back({addr, *p});
            *p = m.mask ? (*p | m.mask) : 0xBF800000u;
        }
    });
    if (fog)
        ::changeFogParam();
}

// Restores only words of records still applied: an earlier area's records may have been released.
inline void fsLockSet(bool on) {
    using ::kernel::ps2mem::ps2ptr;
    FsLockState& L = fsLock();
    if (L.on == on)
        return;
    L.on = on;
    if (on) {
        fsLockTick();
        return;
    }
    fsLockForEachRecord([&](int rec, uint32_t base) {
        const uint32_t size = rec == 0 ? 0x60u : 0x24u;
        for (const FsLockState::Saved& s : L.saved)
            if (s.addr - base < size)
                *ps2ptr<uint32_t>(s.addr) = s.orig;
    });
    L.saved.clear();
}

// The stage names in the stage data are EUC-JP; ImGui draws UTF-8.
inline const char* eucJpToUtf8(const char* s, char* out, int n) {
#ifdef _WIN32
    wchar_t w[128];
    const int wn = ::MultiByteToWideChar(20932, 0, s, -1, w, 128);
    if (wn > 0 && ::WideCharToMultiByte(CP_UTF8, 0, w, wn, out, n, nullptr, nullptr) > 0)
        return out;
#elif defined(__GLIBC__)
    // glibc only: Bionic (Android) has no iconv, so Android needs its own table here.
    static iconv_t cd = iconv_open("UTF-8", "EUC-JP");
    if (cd != reinterpret_cast<iconv_t>(-1) && n > 1) {
        iconv(cd, nullptr, nullptr, nullptr, nullptr);
        char* in = const_cast<char*>(s);
        size_t inLeft = std::strlen(s);
        char* o = out;
        size_t oLeft = static_cast<size_t>(n) - 1;
        if (iconv(cd, &in, &inLeft, &o, &oLeft) != static_cast<size_t>(-1)) {
            *o = '\0';
            return out;
        }
    }
#endif
    (void)out;
    (void)n;
    return s;
}

// STAGESELECT / RELOADUPDATE request words: DBGCORE .data 0xd8ac (stage) / 0xd8b0 (area, initial 0).
inline int32_t& reqStage() {
    static int32_t s = 0;
    return s;
}
inline int32_t& reqArea() {
    static int32_t a = 0;
    return a;
}
// preview gcGlobalVar+0x308, the current stage st_reloadtask reads (e3demo +0x2ec).
inline int32_t currentStage() {
    return *reinterpret_cast<const volatile int32_t*>(&gcGlobal()->curStage);
}
// st_loadstage (DBGCORE 0x3dd8) = reloadStage(stage, area), queued behind the game's loading
// screen (warp_boss_backend.h requestStageLoad). The seamless pick's SetDefaultStageLoad (0x3ec8)
// is issued there, just before reloadStage.
inline void stLoadStage(bool seamlessPick) {
    SDL_Log("[orig-menu] reloadStage(%d, %d)", reqStage(), reqArea());
    ::aom::dbg::requestStageLoad(reqStage(), reqArea(), seamlessPick);
}
}  // namespace orig

// debug_hide_unused_ps2 (Other > Hide unused PS2 debug features): greyed PS2 rows are not drawn.
inline bool& hideUnusedPs2() {
    static bool on = [] {
        const char* v = ::kernel::platform::setting("AOM_DEBUG_HIDE_UNUSED_PS2");
        return !(v && std::strcmp(v, "0") == 0);
    }();
    return on;
}

// No retail cell, or a cell not mapped (yet): the row draws greyed.
inline bool origRowGreyed(const OrigParamRow& r) {
    return !r.cell || !dbg::ptrReadable(r.cell());
}

#if HAS_IMGUI
inline bool drawOrigParamRow(const OrigParamRow& r, int idx, bool showGreyed = !hideUnusedPs2()) {
    if (!showGreyed && origRowGreyed(r))
        return false;
    bool changed = false;
    ImGui::PushID(idx);
    void* cell = r.cell ? r.cell() : nullptr;
    if (!r.cell) {
        ImGui::TextDisabled("%s", r.label);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", r.unbound);
    } else if (!dbg::ptrReadable(cell)) {
        dbg::unmappedRow(r.label);
    } else {
        ImGuiDrv::SetNextItemWidth(170);
        if (r.type == 2) {
            changed = ImGuiDrv::DragFloat(r.label, static_cast<float*>(cell), 0.01f, r.lo, r.hi, "%10.4f");
        } else if (r.names) {
            int* p = static_cast<int*>(cell);
            const int lo = static_cast<int>(r.lo), hi = static_cast<int>(r.hi);
            char buf[24];
            const char* cur =
                (*p >= lo && *p <= hi) ? r.names[*p - lo] : (std::snprintf(buf, sizeof buf, "(%d)", *p), buf);
            if (ImGuiDrv::BeginCombo(r.label, cur)) {
                for (int v = lo; v <= hi; ++v)
                    if (ImGuiDrv::Selectable(r.names[v - lo], *p == v)) {
                        *p = v;
                        changed = true;
                    }
                ImGuiDrv::EndCombo();
            }
        } else {
            changed =
                ImGuiDrv::SliderInt(r.label, static_cast<int*>(cell), static_cast<int>(r.lo), static_cast<int>(r.hi));
        }
        if (changed && std::strcmp(r.label, "# NumGameClears") == 0)
            ::gamecore::achievements::taint("# NumGameClears");
        if (changed && r.setter)
            r.setter();
    }
    ImGui::PopID();
    return changed;
}
#endif

// The Camera menu's free-fly entry (AOM_FREE_CAM).
inline void DebugUI::drawFreeCamEntry() {
#if HAS_IMGUI
    aom::FreeCam& fc = aom::freeCam();
    ImGuiDrv::MenuItem("Free-fly camera", "F8", &fc.enabled);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Flies the camera; the game keeps running but gets no pad, keyboard or mouse\n"
                          "input until it is off, so the player stands still.\n"
                          "F8 on/off | WASD move | mouse look | Space/E up | Q/LAlt down\n"
                          "Shift faster | Ctrl slower | TAB frees/recaptures the cursor\n"
                          "Starts at the game camera. AOM_FREE_CAM=1 turns it on at boot,\n"
                          "AOM_FREE_CAM=<from>,<to> on and off at those frames;\n"
                          "AOM_FREECAM_POSE=x,y,z,yawDeg,pitchDeg, AOM_FREECAM_SPEED=<units/frame>.");
    ImGuiDrv::MenuItem("Stream terrain at free cam", nullptr, &fc.streamAtCam);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("While the free camera flies, the terrain and area streaming follow it\n"
                          "instead of the game camera (same detail radius). Off by default;\n"
                          "AOM_FREECAM_STREAM=1 turns it on at boot.");
    if (fc.enabled) {
        ImGui::TextDisabled("eye = (%.1f, %.1f, %.1f)", fc.x, fc.y, fc.z);
        const float kR2D = 57.29578f;
        ImGui::TextDisabled("yaw = %.1f deg   pitch = %.1f deg", fc.yaw * kR2D, fc.pitch * kR2D);
        ImGui::TextDisabled(fc.inited ? "seeded" : "not yet seeded");
    }
#endif
}

// PC camera options (Camera menu).
inline void DebugUI::drawPcCameraOptions() {
#if HAS_IMGUI
    if (ImGuiDrv::Checkbox("No camera auto-recentre (PC)", &::gamecore::CameraOptionsBackend::noRecenter()))
        ::kernel::platform::SettingsBackend::get().saveFlag("cam_no_recenter",
                                                            ::gamecore::CameraOptionsBackend::noRecenter());
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Off: the game turns the camera back behind Wander on its own once the\n"
                          "right stick is released. On: it stays where the stick left it; view\n"
                          "blocking, obstacle avoidance and scripted cameras are unchanged.\n"
                          "Saved as cam_no_recenter in aom_settings.ini (AOM_CAM_NO_RECENTER).");
    if (ImGuiDrv::Checkbox("Aiming turns Wander to the camera (PC)",
                           &::gamecore::CameraOptionsBackend::aimTurnsPlayer()))
        ::kernel::platform::SettingsBackend::get().saveFlag("cam_aim_turns_player",
                                                            ::gamecore::CameraOptionsBackend::aimTurnsPlayer());
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Off: drawing the bow or raising the sword swings the camera round behind\n"
                          "Wander. On: Wander turns on the spot to face where the camera looks, up or\n"
                          "down too, and the camera stays put. On Agro, Wander turns in the saddle to\n"
                          "the camera; with the sword, which he can only twist so far, Agro turns the\n"
                          "rest. The camera keeps pointing where it was until you move it.\n"
                          "Saved as cam_aim_turns_player in aom_settings.ini (AOM_CAM_AIM_TURNS_PLAYER).");
    if (ImGuiDrv::Checkbox("Aim with the right stick (PC)", &::gamecore::CameraOptionsBackend::aimRightStick()))
        ::kernel::platform::SettingsBackend::get().saveFlag("aim_right_stick",
                                                            ::gamecore::CameraOptionsBackend::aimRightStick());
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Off: the left stick moves the bow's and the raised sword's aim, as on the PS2.\n"
                          "On: the right stick does, and the camera ignores the right stick meanwhile.\n"
                          "The Modern control style turns it on, Original off.\n"
                          "Saved as aim_right_stick in aom_settings.ini (AOM_AIM_RIGHT_STICK).");
    if (ImGuiDrv::Checkbox("Swap camera Normal/Reverse (PC)", &::gamecore::CameraOptionsBackend::swapInvert()))
        ::kernel::platform::SettingsBackend::get().saveFlag("cam_swap_invert",
                                                            ::gamecore::CameraOptionsBackend::swapInvert());
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("On: the options menu's Normal turns the camera the modern way and\n"
                          "Reverse the PS2 way, for both directions. Off: as on the PS2.\n"
                          "Saved as cam_swap_invert in aom_settings.ini (AOM_CAM_SWAP_INVERT).");
#endif
}

// Render options (F5): the PC rendering settings and the performance overlay, by topic.
inline void DebugUI::drawRenderOptions() {
#if HAS_IMGUI
    if (!ImGuiDrv::shown(showRenderOptions))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(520, 560), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Render options", &showRenderOptions)) {
        ImGuiDrv::End();
        return;
    }
    if (ImGui::BeginTabBar("##renderopts")) {
        if (ImGuiDrv::BeginTabItem("Shadows")) {
            if (ImGuiDrv::Checkbox("Smooth shadows (PC)", &::kernel::getGsPath1Backend().smoothShadows))
                ::kernel::platform::SettingsBackend::get().saveFlag("smooth_shadows",
                                                                    ::kernel::getGsPath1Backend().smoothShadows);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Cast shadows blurred at the host resolution instead of on the PS2's\n"
                                  "256/128 grids, which show as faint blocks at high resolution.\n"
                                  "Saved as smooth_shadows in aom_settings.ini (AOM_SMOOTH_SHADOWS).");
            if (ImGuiDrv::Checkbox("Colossus shadows follow the sun (PC)", &::kernel::platform::shadowFollowSunOn()))
                ::kernel::platform::SettingsBackend::get().saveFlag("shadow_follow_sun",
                                                                    ::kernel::platform::shadowFollowSunOn());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("A colossus's shadow falls away from the sun, as Wander's and Agro's do,\n"
                                  "instead of straight down. Applies on the next frame.\n"
                                  "Saved as shadow_follow_sun in aom_settings.ini (AOM_SHADOW_FOLLOW_SUN).");
            {
                auto& fade = ::kernel::getGsPath1Backend().fade;
                if (ImGuiDrv::Checkbox("Shadow fade (PC)", &fade.on)) {
                    ::kernel::platform::shadowDistanceFadeOn() = fade.on;
                    ::kernel::platform::SettingsBackend::get().saveFlag("shadow_distance_fade", fade.on);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("A shadow (a colossus's on itself, Wander's, Agro's) is at full strength where\n"
                                      "it starts and grows lighter the further it falls. Applies on the next frame.\n"
                                      "Saved as shadow_distance_fade in aom_settings.ini (AOM_SHADOW_DISTANCE_FADE).");
                if (fade.on) {
                    char buf[32];
                    ImGuiDrv::SetNextItemWidth(120.0f);
                    ImGuiDrv::SliderFloat("Colossus shadow fade distance", &fade.distance, 0.01f, 4.0f, "%.2f",
                                          ImGuiSliderFlags_AlwaysClamp);
                    if (ImGuiDrv::IsItemDeactivatedAfterEdit()) {
                        std::snprintf(buf, sizeof(buf), "%.2f", fade.distance);
                        ::kernel::platform::SettingsBackend::get().save("shadow_fade_distance", buf);
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip(
                            "How far a colossus's shadow falls before it is at its lightest, as a fraction of\n"
                            "the colossus's height. Saved as shadow_fade_distance (AOM_SHADOW_FADE_DISTANCE).");
                    ImGuiDrv::SetNextItemWidth(120.0f);
                    ImGuiDrv::SliderFloat("Character shadow fade distance", &fade.distanceCharacters, 0.01f, 8.0f,
                                          "%.2f", ImGuiSliderFlags_AlwaysClamp);
                    if (ImGuiDrv::IsItemDeactivatedAfterEdit()) {
                        std::snprintf(buf, sizeof(buf), "%.2f", fade.distanceCharacters);
                        ::kernel::platform::SettingsBackend::get().save("shadow_fade_distance_characters", buf);
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip(
                            "How far every other shadow (Wander's, Agro's, a cutscene's characters) falls\n"
                            "before it is at its lightest, as a fraction of its caster's height.\n"
                            "Saved as shadow_fade_distance_characters "
                            "(AOM_SHADOW_FADE_DISTANCE_CHARACTERS).");
                    ImGuiDrv::SetNextItemWidth(120.0f);
                    ImGuiDrv::SliderFloat("Shadow fade floor", &fade.floor, 0.0f, 1.0f, "%.2f",
                                          ImGuiSliderFlags_AlwaysClamp);
                    if (ImGuiDrv::IsItemDeactivatedAfterEdit()) {
                        std::snprintf(buf, sizeof(buf), "%.2f", fade.floor);
                        ::kernel::platform::SettingsBackend::get().save("shadow_fade_floor", buf);
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("The shadow's strength left past the fade distance, 0..1.\n"
                                          "Saved as shadow_fade_floor (AOM_SHADOW_FADE_FLOOR).");
                }
                if (ImGuiDrv::Checkbox("Soft shadows (PC)", &fade.soft))
                    ::kernel::platform::SettingsBackend::get().saveFlag("shadow_soft", fade.soft);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("A shadow keeps its darkness, and its edge softens the further it falls from\n"
                                      "what casts it: sharp where it touches it. Works with the fade and Follow Sun.\n"
                                      "Saved as shadow_soft in aom_settings.ini (AOM_SHADOW_SOFT).");
                if (fade.soft) {
                    char buf[32];
                    ImGuiDrv::SetNextItemWidth(120.0f);
                    ImGuiDrv::SliderFloat("Shadow softness", &fade.softness, 0.1f, 10.0f, "%.1f",
                                          ImGuiSliderFlags_AlwaysClamp);
                    if (ImGuiDrv::IsItemDeactivatedAfterEdit()) {
                        std::snprintf(buf, sizeof(buf), "%.1f", fade.softness);
                        ::kernel::platform::SettingsBackend::get().save("shadow_softness", buf);
                    }
                    if (ImGui::IsItemHovered())
                        ImGui::SetTooltip("The light's apparent size in degrees (the real sun is about 0.5): larger\n"
                                          "widens the soft edge faster with distance.\n"
                                          "Saved as shadow_softness (AOM_SHADOW_SOFTNESS).");
                }
            }
            ImGuiDrv::EndTabItem();
        }
        if (ImGuiDrv::BeginTabItem("Effects")) {
            if (ImGuiDrv::Checkbox("Soft particles (PC)", &::kernel::getGsVramBackend().softParticles))
                ::kernel::platform::SettingsBackend::get().saveFlag("soft_particles",
                                                                    ::kernel::getGsVramBackend().softParticles);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Fog, cloud and other particle cards fade out where they meet the scene\n"
                                  "behind them instead of ending in the hard line of the PS2's Z test.\n"
                                  "Saved as soft_particles in aom_settings.ini (AOM_SOFT_PARTICLES).");
            if (ImGuiDrv::Checkbox("Particles at half resolution (PC)", &::kernel::getGsVramBackend().particleHalf))
                ::kernel::platform::SettingsBackend::get().save(
                    "particle_resolution", ::kernel::getGsVramBackend().particleHalf ? "" : "full");
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("The particle cards drawn onto the display go into a buffer of half its\n"
                                  "width and height, laid over it after each run of cards.\n"
                                  "Saved as particle_resolution in aom_settings.ini (AOM_PARTICLE_RESOLUTION).");
            if (ImGuiDrv::Checkbox("Cape collision (PC)", &::kernel::platform::capeCollisionOn()))
                ::kernel::platform::SettingsBackend::get().saveFlag("cape_collision",
                                                                    ::kernel::platform::capeCollisionOn());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Wander's cape is pushed out of his arms, legs, shoulders and back after each\n"
                                  "cloth step, so it no longer passes through him. Off: as on the PS2.\n"
                                  "Saved as cape_collision in aom_settings.ini (AOM_CAPE_COLLISION).");
            if (ImGuiDrv::Checkbox("Colossus eye glow (PC)", &::kernel::platform::eyeGlowOn()))
                ::kernel::platform::SettingsBackend::get().saveFlag("eye_glow", ::kernel::platform::eyeGlowOn());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("A colossus's lit eyes skip the light and get a soft halo and bloom. Off: as on the\n"
                                  "PS2. Render > Eye glow tuning overrides it live.\n"
                                  "Saved as eye_glow in aom_settings.ini (AOM_EYE_GLOW).");
            if (ImGuiDrv::Checkbox("Smooth fade (PC)", &::kernel::platform::smoothDissolveOn()))
                ::kernel::platform::SettingsBackend::get().saveFlag("smooth_dissolve",
                                                                    ::kernel::platform::smoothDissolveOn());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip(
                    "A dissolving model's alpha-test-failing texels write Z where they will once it is\n"
                    "faded in, so particles behind it stop covering it (OP2's mask). Off: as on the PS2.\n"
                    "Saved as smooth_dissolve in aom_settings.ini (AOM_SMOOTH_DISSOLVE).");
            if (ImGuiDrv::Checkbox("Steady fog (PC)", &::kernel::platform::particleLagSmoothOn()))
                ::kernel::platform::SettingsBackend::get().saveFlag("particle_lag_smooth",
                                                                    ::kernel::platform::particleLagSmoothOn());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip(
                    "An emitter that follows a node (OP1's near fog) is drawn without the extra tick of lag\n"
                    "a two-VBlank tick gives it, so it stops jumping for one frame. Off: as on the PS2.\n"
                    "Saved as particle_lag_smooth in aom_settings.ini (AOM_PARTICLE_LAG_SMOOTH).");
            if (ImGuiDrv::Checkbox("Scenery fade-in (PC)", &::kernel::platform::sceneryFadeOn()))
                ::kernel::platform::SettingsBackend::get().saveFlag("scenery_fade",
                                                                    ::kernel::platform::sceneryFadeOn());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip(
                    "A layout model a stage creates while you play (a segment's sub-stage streamed in, such as\n"
                    "the arches of the bridge behind the shrine) fades in over 30 frames. Off: as on the PS2.\n"
                    "Saved as scenery_fade in aom_settings.ini (AOM_SCENERY_FADE).");
            if (ImGuiDrv::Checkbox("Detail cross-fade (PC)", &::kernel::platform::lodCrossfadeOn()))
                ::kernel::platform::SettingsBackend::get().saveFlag("lod_crossfade",
                                                                    ::kernel::platform::lodCrossfadeOn());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip(
                    "A model that changes LOD tier, a chip or far stand-in that streams in, and a chip that\n"
                    "streaming hides while drawn dither from one picture to the other over 30 ticks.\n"
                    "Off: as on the PS2. Saved as lod_crossfade in aom_settings.ini (AOM_LOD_CROSSFADE).");
            if (bool fur = ::kernel::platform::furLayers() > 0; ImGuiDrv::Checkbox("Colossus fur (PC)", &fur)) {
                ::kernel::platform::furLayers() = fur ? ::kernel::platform::kFurLayers : 0;
                ::kernel::platform::SettingsBackend::get().saveFlag("colossus_fur", fur);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip(
                    "A colossus's fur is drawn in eight layers of finer strands between its three shells.\n"
                    "Off: the three shells, as on the PS2. Saved as colossus_fur in aom_settings.ini\n"
                    "(AOM_COLOSSUS_FUR; AOM_FUR_LAYERS, a number of layers, wins over it).");
            if (ImGuiDrv::Checkbox("Shot flash on hand (PC)", &::kernel::platform::shotFlashOn()))
                ::kernel::platform::SettingsBackend::get().saveFlag("shot_flash", ::kernel::platform::shotFlashOn());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip(
                    "The glow before the last colossus's shot and the flash after it sit in front of the\n"
                    "palm the shot leaves from, on the shot's line. Off: off the hand, as on the PS2.\n"
                    "Saved as shot_flash in aom_settings.ini (AOM_SHOT_FLASH).");
            if (ImGuiDrv::Checkbox("Shadow man over his circle (PC)", &::kernel::platform::shadowManOverCircleOn()))
                ::kernel::platform::SettingsBackend::get().saveFlag("shadow_man_over_circle",
                                                                    ::kernel::platform::shadowManOverCircleOn());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip(
                    "In the ending, the dark circle at a rising shadow man's feet draws before him in the\n"
                    "shadow effect, so he is drawn whole over it. Off: the circle's square cuts him off, as on\n"
                    "the PS2. Saved as shadow_man_over_circle in aom_settings.ini (AOM_SHADOW_MAN_OVER_CIRCLE).");
            {
                static const char* const kEs[] = {"Full", "3", "2"};
                static const char* const kEsValue[] = {"", "3", "2"};
                const float cap = ::kernel::getGsVramBackend().effectsCap;
                int es = cap <= 0.0f ? 0 : cap <= 2.0f ? 2 : 1;
                ImGuiDrv::SetNextItemWidth(120.0f);
                if (ImGuiDrv::Combo("Effects scale (PC)", &es, kEs, 3))
                    ::kernel::platform::SettingsBackend::get().save("effects_scale", kEsValue[es]);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("The blur, depth-of-field and glare buffers at most this many pixels per PS2\n"
                                      "pixel instead of the window's: faster at high resolutions, softer effects.\n"
                                      "Applies on the next frame.\n"
                                      "Saved as effects_scale in aom_settings.ini (AOM_EFFECTS_SCALE).");
            }
            if (ImGuiDrv::Checkbox("Motion blur (PC)", &::kernel::platform::motionBlurOn()))
                ::kernel::platform::SettingsBackend::get().saveFlag("motion_blur", ::kernel::platform::motionBlurOn());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("The camera blur and the frame feedback blur. The pause map keeps its blur.\n"
                                  "Saved as motion_blur in aom_settings.ini (AOM_MOTION_BLUR).");
            if (ImGuiDrv::Checkbox("PS2-resolution camera blur (PC)", &::kernel::getGsVramBackend().blurPs2Res))
                ::kernel::platform::SettingsBackend::get().saveFlag("blur_ps2_res",
                                                                    ::kernel::getGsVramBackend().blurPs2Res);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("The camera blur copies the picture into its work buffer at the PS2's\n"
                                  "resolution, so the copies are soft as on the console instead of sharp\n"
                                  "outlines. Saved as blur_ps2_res in aom_settings.ini (AOM_BLUR_PS2_RES).");
            ImGuiDrv::EndTabItem();
        }
        if (ImGuiDrv::BeginTabItem("Terrain & haze")) {
            if (ImGuiDrv::Checkbox("Smooth depth haze (PC)", &::kernel::getGsPath1Backend().smoothDepthHaze))
                ::kernel::platform::SettingsBackend::get().saveFlag("smooth_depth_haze",
                                                                    ::kernel::getGsPath1Backend().smoothDepthHaze);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Distant scenery blends into the blurred haze evenly with distance instead\n"
                                  "of in the PS2's few depth steps, whose hard edges slide as the camera moves.\n"
                                  "Saved as smooth_depth_haze in aom_settings.ini (AOM_SMOOTH_DEPTH_HAZE).");
            {
                int td = ::kernel::platform::terrainDetailShift();
                ImGuiDrv::SetNextItemWidth(120.0f);
                if (ImGuiDrv::SliderInt("Terrain detail (PC)", &td, 0, ::kernel::platform::kTerrainDetailMax, "%d",
                                        ImGuiSliderFlags_AlwaysClamp))
                    ::gamecore::setTerrainDetail(td);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Rings of ground around Wander drawn with the detailed terrain instead of the\n"
                                      "plain one, so the detail swaps in further away. 0: as on the PS2. The plain\n"
                                      "rings number 2 + Terrain distance, so values above that change nothing.\n"
                                      "Applies at once: the stage re-scans its grid (a short hitch while it loads).\n"
                                      "Saved as terrain_detail in aom_settings.ini (AOM_TERRAIN_DETAIL).");
            }
            {
                int tf = ::kernel::platform::terrainFarCells();
                ImGuiDrv::SetNextItemWidth(120.0f);
                if (ImGuiDrv::SliderInt("Terrain distance (PC)", &tf, 0, ::kernel::platform::kTerrainFarMax, "%d",
                                        ImGuiSliderFlags_AlwaysClamp))
                    ::gamecore::setTerrainFar(tf);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip(
                        "Rings of plain ground streamed around Wander beyond the PS2's (about 100 each).\n"
                        "They show only out to the haze (Haze distance). 0: as on the PS2.\n"
                        "Applies within a second: the stage re-scans its grid.\n"
                        "Saved as terrain_far in aom_settings.ini (AOM_TERRAIN_FAR).");
            }
            {
                int& ff = ::kernel::platform::fogFarCells();
                ImGuiDrv::SetNextItemWidth(120.0f);
                ImGuiDrv::SliderInt("Haze distance (PC)", &ff, ::kernel::platform::kFogFarAuto, 4,
                                    ff == ::kernel::platform::kFogFarAuto ? "Auto" : "%d",
                                    ImGuiSliderFlags_AlwaysClamp);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Rings of Terrain distance the haze and the blurred far scenery move out with\n"
                                      "(at most Terrain distance). 0: where the PS2 puts them. Auto (left of 0):\n"
                                      "all of Terrain distance's rings.\n"
                                      "For testing only: not saved, every start is Auto.");
            }
            ImGuiDrv::Checkbox("Real terrain in the haze (PC)", &::kernel::platform::hazeTerrainOn());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip(
                    "Past the haze the blurred far scenery is the streamed ground itself, out to Terrain\n"
                    "distance's edge, instead of the PS2's low-detail stand-ins. No effect at Terrain distance 0.\n"
                    "For testing only: not saved, every start is off.");
            if (ImGuiDrv::Checkbox("Far glare matches PS2 (PC)", &::kernel::platform::farTintOn()))
                ::kernel::platform::SettingsBackend::get().saveFlag("far_tint", ::kernel::platform::farTintOn());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip(
                    "The sun's glare falls on the ground Terrain distance draws past the PS2's reach, as it\n"
                    "fell on the PS2's low-detail stand-ins there, fading in over about one cell. No effect\n"
                    "at Terrain distance 0. Saved as far_tint in aom_settings.ini (AOM_FAR_TINT).");
            {
                int& fade = ::kernel::platform::terrainFadeFrames();
                bool on = fade > 0;
                bool changed = ImGuiDrv::Checkbox("Terrain fade-in (PC)", &on);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Ground that Terrain distance streams past the PS2's reach fades in over the\n"
                                      "frames below instead of appearing at once. The PS2's own rings never fade.\n"
                                      "Saved as terrain_fade in aom_settings.ini (AOM_TERRAIN_FADE).");
                if (changed)
                    fade = on ? ::kernel::platform::kTerrainFadeDefault : 0;
                if (on)
                    changed |=
                        ImGuiDrv::SliderInt("Terrain fade frames", &fade, 2, ::kernel::platform::kTerrainFadeMax);
                if (changed)
                    ::kernel::platform::SettingsBackend::get().save(
                        "terrain_fade", fade <= 0                                         ? std::string("0")
                                        : fade == ::kernel::platform::kTerrainFadeDefault ? std::string("1")
                                                                                          : std::to_string(fade));
            }
            ImGuiDrv::EndTabItem();
        }
        if (ImGuiDrv::BeginTabItem("Fog")) {
            {
                ::kernel::GsVramBackend& gv = ::kernel::getGsVramBackend();
                bool xfChanged = ImGuiDrv::Checkbox("Fog order crossfade (PC)", &gv.fogOrderCrossfade);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("When overlapping fog or cloud emitters swap their drawing order, the sky\n"
                                      "blends from one order to the other over the frames below instead of jumping.\n"
                                      "Saved as fog_order_crossfade in aom_settings.ini (AOM_FOG_ORDER_CROSSFADE).");
                if (gv.fogOrderCrossfade &&
                    ImGuiDrv::Checkbox("Fog crossfade fast (fog_order_crossfade_quality)", &gv.fogOrderCrossfadeFast))
                    ::kernel::platform::SettingsBackend::get().save("fog_order_crossfade_quality",
                                                                    gv.fogOrderCrossfadeFast ? "fast" : "");
                if (gv.fogOrderCrossfade)
                    xfChanged |= ImGuiDrv::SliderInt("Fog crossfade frames", &gv.fogOrderCrossfadeFrames, 2,
                                                     ::kernel::GsVramBackend::kFogOrderCrossfadeMax);
                if (xfChanged)
                    ::kernel::platform::SettingsBackend::get().save(
                        "fog_order_crossfade",
                        !gv.fogOrderCrossfade ? std::string("0")
                        : gv.fogOrderCrossfadeFrames == ::kernel::GsVramBackend::kFogOrderCrossfadeDefault
                            ? std::string("1")
                            : std::to_string(gv.fogOrderCrossfadeFrames));
            }
            ImGuiDrv::EndTabItem();
        }
        if (ImGuiDrv::BeginTabItem("Image")) {
            {
                static const char* const kAa[] = {"Off", "FXAA", "SMAA"};
                int& aa = ::kernel::PostAa::mode();
                ImGuiDrv::SetNextItemWidth(120.0f);
                if (ImGuiDrv::Combo("Anti-aliasing (PC)", &aa, kAa, 3))
                    ::kernel::platform::SettingsBackend::get().save("antialiasing", ::kernel::PostAa::settingValue(aa));
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Smooths polygon edges in the finished picture (HUD, captions and menus\n"
                                      "included: the PS2 draws them into the same frame). FXAA is cheaper and\n"
                                      "softer, SMAA keeps more texture detail. Applies on the next frame.\n"
                                      "Saved as antialiasing in aom_settings.ini (AOM_ANTIALIASING).");
            }
            {
                bool mips = ::manager::texenh::genMipsChoice();
                if (ImGuiDrv::Checkbox("Generated mipmaps (PC)", &mips))
                    ::manager::texenh::setGenMips(mips);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip(
                        "Model textures the game ships with one level (TEX1 MXL 0) get a host mip chain,\n"
                        "and their draws pick the level from the pixel's footprint, so far surfaces stop\n"
                        "shimmering (Phalanx's air sacs). Alpha-tested cut-outs keep level 0.\n"
                        "Applies at the end of the frame (models reload their textures).\n"
                        "Saved as gen_mips in aom_settings.ini (AOM_GEN_MIPS).");
            }
            if (ImGuiDrv::Checkbox("Scaled flicker filter (PC)", &::kernel::getGsVramBackend().scaledFlicker))
                ::kernel::platform::SettingsBackend::get().saveFlag("scaled_flicker",
                                                                    ::kernel::getGsVramBackend().scaledFlicker);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("The PS2 blends the picture with a copy one PS2 line lower. Off: that\n"
                                  "line spans several host pixels and edges show a shifted copy. On: the\n"
                                  "copy is one host pixel lower.\n"
                                  "Saved as scaled_flicker in aom_settings.ini (AOM_SCALED_FLICKER).");
            if (ImGuiDrv::Checkbox("Auto fit to window (PC)", &::kernel::GsVramBackend::autoFitSetting()))
                ::kernel::platform::SettingsBackend::get().saveFlag("autofit",
                                                                    ::kernel::GsVramBackend::autoFitSetting());
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("A window wider than 4:3 is filled: the 3D view keeps the 4:3 mode's\n"
                                  "vertical view and sees further to the sides; 2D stays centred at 4:3.\n"
                                  "The in-game 4:3 / 16:9 option is ignored while on.\n"
                                  "Saved as autofit in aom_settings.ini (AOM_AUTOFIT).");
            {
                struct Res {
                    uint32_t w, h;
                };
                static const Res kRes[] = {{0, 0},       {640, 448},   {640, 480},   {960, 720},
                                           {1280, 720},  {1280, 960},  {1600, 900},  {1920, 1080},
                                           {1920, 1440}, {2560, 1440}, {3440, 1440}, {3840, 2160}};
                auto& rs = ::kernel::GsVramBackend::renderSize();
                char cur[32];
                if (rs.w == 0 || rs.h == 0)
                    std::snprintf(cur, sizeof(cur), "Auto (window)");
                else
                    std::snprintf(cur, sizeof(cur), "%ux%u", rs.w, rs.h);
                const bool bloomOn = ::manager::getBloomBackend().initialized;
                ImGui::BeginDisabled(bloomOn);
                ImGuiDrv::SetNextItemWidth(160.0f);
                if (ImGuiDrv::BeginCombo("Render resolution (PC)", cur)) {
                    for (const Res& r : kRes) {
                        char label[32];
                        if (r.w == 0)
                            std::snprintf(label, sizeof(label), "Auto (window)");
                        else
                            std::snprintf(label, sizeof(label), "%ux%u", r.w, r.h);
                        const bool sel = r.w == rs.w && r.h == rs.h;
                        if (ImGuiDrv::Selectable(label, sel)) {
                            rs.w = r.w;
                            rs.h = r.h;
                            ::kernel::platform::SettingsBackend::get().save("render_res", r.w == 0 ? "" : label);
                        }
                        if (sel)
                            ImGui::SetItemDefaultFocus();
                    }
                    ImGuiDrv::EndCombo();
                }
                ImGui::EndDisabled();
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                    ImGui::SetTooltip("The size the frame renders at, scaled (linear) to fill the window.\n"
                                      "Auto renders at the window's size. A fixed size keeps its own shape:\n"
                                      "auto fit widens it only as far as that shape. Off while AOM_BLOOM is on.\n"
                                      "Saved as render_res in aom_settings.ini (AOM_RENDER_RES).");
            }
            ImGui::Separator();
            {
                bool galleryClassic = ::kernel::platform::galleryClassic();
                if (ImGuiDrv::Checkbox("Classic title gallery", &galleryClassic))
                    ::kernel::platform::SettingsBackend::get().save("gallery_classic", galleryClassic ? "1" : "");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("On: the Extras gallery as on the PS2: it plays its own music and\n"
                                      "a button starts a slideshow. Off: the menu music keeps playing and pictures\n"
                                      "change only when you press a direction.\n"
                                      "Saved as gallery_classic in aom_settings.ini (AOM_GALLERY_CLASSIC).");
            }
            struct CaptionSize {
                const char* label;
                const char* key;
                const char* env;
                int def;
            };
            static const CaptionSize kCaptionSizes[] = {
                {"Subtitle size % (PC)", "subtitle_size", "AOM_SUBTITLE_SIZE", 90},
                {"Hint size % (PC)", "hint_size", "AOM_HINT_SIZE", 100}};
            for (const CaptionSize& cs : kCaptionSizes) {
                const char* v = ::kernel::platform::setting(cs.env);
                int pct = v && *v ? std::clamp(std::atoi(v), 40, 150) : cs.def;
                ImGuiDrv::SetNextItemWidth(160.0f);
                auto& settings = ::kernel::platform::SettingsBackend::get();
                if (ImGuiDrv::SliderInt(cs.label, &pct, 40, 150)) {
                    settings.values[cs.key] = std::to_string(pct);  // live while dragging; the file on release
                    ++settings.generation;
                }
                if (ImGuiDrv::IsItemDeactivatedAfterEdit())
                    settings.save(cs.key, pct == cs.def ? "" : std::to_string(pct));
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Font-drawn captions: %s, in percent of the\n"
                                      "original captions (100); %d when unset.\n"
                                      "Saved as %s in aom_settings.ini (%s; the variable, when set, wins).",
                                      cs.key[0] == 's' ? "subtitles and Dormin's lines" : "hints and item captions",
                                      cs.def, cs.key, cs.env);
            }
            ImGuiDrv::EndTabItem();
        }
        if (ImGuiDrv::BeginTabItem("Frame rate")) {
            {
                static const char* const kRates[] = {"30", "60", "Match Screen", "Unlimited"};
                static const char* const kValues[] = {"30", "", "match", "unlimited"};
                int rate = static_cast<int>(::kernel::platform::frameRateLimit());
                ImGuiDrv::SetNextItemWidth(120.0f);
                if (ImGuiDrv::Combo("Frame rate limit (PC)", &rate, kRates, 4)) {
                    ::kernel::platform::SettingsBackend::get().save("frame_interpolation", "");
                    ::kernel::platform::SettingsBackend::get().save("frame_rate", kValues[rate]);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip(
                        "30: a picture every second vblank, steady where the GPU cannot hold 60. Match\n"
                        "Screen / Unlimited: frame_interpolation pacing, one picture per display refresh\n"
                        "(Unlimited with vsync off: no cap); as 60 on a display of 62 Hz or less. The game\n"
                        "runs at the same speed. Headless and AOM_NO_FPS_CAP runs ignore it. Saved as\n"
                        "frame_rate (AOM_FRAME_RATE).");
                bool vsync = ::kernel::platform::hostVsync();
                if (ImGuiDrv::Checkbox("VSync (PC)", &vsync))
                    ::kernel::platform::SettingsBackend::get().saveFlag("vsync", vsync);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Off: the present does not wait for the vblank; a timer paces the frame rate\n"
                                      "limit. Saved as vsync in aom_settings.ini (AOM_VSYNC).");
            }
            ImGuiDrv::EndTabItem();
        }
        if (ImGuiDrv::BeginTabItem("Overlay")) {
            namespace po = ::kernel::platform::perfOverlay;
            bool on = po::enabled();
            if (ImGuiDrv::Checkbox("Show", &on))
                po::saveEnabled(on);
            float sc = po::scale();
            ImGuiDrv::SetNextItemWidth(120.0f);
            if (ImGuiDrv::SliderFloat("Size", &sc, po::kScaleMin, po::kScaleMax, "%.2f"))
                po::saveScale(sc);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("FPS, frame time, renderer, GPU time and memory, CPU and RAM use, top left.\n"
                                  "Saved as perf_overlay and perf_overlay_scale in aom_settings.ini\n"
                                  "(AOM_PERF_OVERLAY, AOM_PERF_OVERLAY_SCALE).");
            ImGuiDrv::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGuiDrv::End();
#endif
}

inline void DebugUI::logAccessorLiveness() {
    if (!std::getenv("AOM_SHOW_DEBUG"))
        return;
    int n = 0, mapped = 0;
    auto dump = [&](const char* table, const OrigParamRow* rows, int count) {
        for (int i = 0; i < count; ++i) {
            if (!rows[i].cell)
                continue;
            void* p = rows[i].cell();
            const bool ok = dbg::ptrReadable(p);
            ++n;
            if (ok)
                ++mapped;
            SDL_Log("[orig-menu] %s[%d] %-36s cell=0x%08llx %s val=%d", table, i, rows[i].label,
                    static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(p)), ok ? "MAPPED" : "unmapped",
                    ok ? *static_cast<const int*>(p) : 0);
        }
    };
    dump("DEBUGPARAM", orig::kDebugParam, static_cast<int>(sizeof(orig::kDebugParam) / sizeof(orig::kDebugParam[0])));
    dump("FSEFFECT", orig::kFsEffect, static_cast<int>(sizeof(orig::kFsEffect) / sizeof(orig::kFsEffect[0])));
    SDL_Log("[orig-menu] %d/%d bound cells mapped", mapped, n);
}

// AOM_SETTING_SAVE_AT="<frame>:<key>=<value>;..." makes the SettingsBackend::save calls the PC rows of
// the debug menu make (an empty value clears the key), at that UI frame, so a live change can be measured.
inline void settingsScriptTick() {
    static const char* spec = std::getenv("AOM_SETTING_SAVE_AT");
    static long frame = 0;
    if (!spec)
        return;
    ++frame;
    for (const char* s = spec; *s;) {
        char* e = nullptr;
        const long f = std::strtol(s, &e, 10);
        if (!e || *e != ':')
            return;
        const char* key = e + 1;
        const char* eq = std::strchr(key, '=');
        if (!eq)
            return;
        const char* end = std::strchr(eq, ';');
        if (!end)
            end = eq + std::strlen(eq);
        if (f == frame) {
            const std::string k(key, eq), v(eq + 1, end);
            ::kernel::platform::SettingsBackend::get().save(k.c_str(), v);
            SDL_Log("[settings-script] frame %ld %s=%s", frame, k.c_str(), v.c_str());
        }
        s = *end ? end + 1 : end;
    }
}

// AOM_ORIG_MENU_SET="<frame>:P<row>=<v>;<frame>:F<row>=<v>;<frame>:S<stage>[.<area>]" drives the
// rows above headlessly through the same cell write + setter (P = DEBUGPARAM, F = FSEFFECTTOOL,
// S = STAGESELECT), so a toggle can be verified from a log or a screenshot.
inline void origMenuScriptTick() {
    static const char* spec = std::getenv("AOM_ORIG_MENU_SET");
    static long frame = 0;
    if (!spec)
        return;
    ++frame;
    for (const char* s = spec; *s;) {
        char* e = nullptr;
        const long f = std::strtol(s, &e, 10);
        if (!e || *e != ':')
            return;
        const char kind = e[1];
        const long row = std::strtol(e + 2, &e, 10);
        double v = 0;
        long area = -1;
        bool hasVal = false;
        if (kind == 'S' && *e == '.')
            area = std::strtol(e + 1, &e, 10);
        else if (*e == '=') {
            v = std::strtod(e + 1, &e);
            hasVal = true;
        }
        if (f == frame) {
            if (kind == 'L') {  // log the STAGESELECT list as the menu builds it
                for (int i = 1; i < 100; ++i) {
                    const uint32_t* sd = ::gamecore::gcGetStageData(i);
                    if (!dbg::ptrReadable(sd))
                        continue;
                    const char* nm = reinterpret_cast<const char*>(static_cast<uintptr_t>(sd[0]));
                    const uint32_t off = sd[2] & ::kernel::ps2mem::kBackRefOffsetMask;
                    const uint32_t* q = off ? reinterpret_cast<const uint32_t*>(
                                                  reinterpret_cast<const uint8_t*>(
                                                      &reinterpret_cast<const ::gamecore::StageData*>(sd)->unused_08) -
                                                  off)
                                            : nullptr;
                    SDL_Log("[orig-menu] STG%03d '%s' seamless=%d (cur %d)", i, dbg::ptrReadable(nm) ? nm : "?",
                            (q && dbg::ptrReadable(q) && *q) ? 1 : 0, orig::currentStage());
                }
            } else if (kind == 'K') {  // "<frame>:K1" / "K0": FullScreenEffect Lock on / off
                orig::fsLockSet(row != 0);
                SDL_Log("[orig-menu] frame %ld lock %s", frame, row ? "on" : "off");
            } else if (kind == 'S') {
                orig::reqStage() = static_cast<int32_t>(row);
                orig::reqArea() = static_cast<int32_t>(area);
                orig::stLoadStage(area >= 0);
            } else {
                const OrigParamRow* t = kind == 'P' ? orig::kDebugParam : orig::kFsEffect;
                const long n = kind == 'P' ? static_cast<long>(sizeof(orig::kDebugParam) / sizeof(OrigParamRow))
                                           : static_cast<long>(sizeof(orig::kFsEffect) / sizeof(OrigParamRow));
                void* c = (row >= 0 && row < n && t[row].cell) ? t[row].cell() : nullptr;
                if (!c && row >= 0 && row < n && t[row].unbound) {
                    SDL_Log("[orig-menu] frame %ld %c%ld '%s' greyed: %s", frame, kind, row, t[row].label,
                            t[row].unbound);
                } else if (dbg::ptrReadable(c) && !hasVal) {
                    // "<frame>:P<row>" with no value: log the cell's current contents
                    SDL_Log("[orig-menu] frame %ld read %c%ld '%s' = %d (raw)", frame, kind, row, t[row].label,
                            *static_cast<const int*>(c));
                } else if (dbg::ptrReadable(c)) {
                    if (t[row].type == 2)
                        *static_cast<float*>(c) = static_cast<float>(v);
                    else
                        *static_cast<int*>(c) = static_cast<int>(v);
                    if (t[row].setter)
                        t[row].setter();
                    if (kind == 'F')
                        orig::fsLockRecord(static_cast<int>(row));
                    SDL_Log("[orig-menu] frame %ld set %c%ld '%s' = %d (x1000)", frame, kind, row, t[row].label,
                            static_cast<int>(v * 1000.0));
                }
            }
        }
        while (*e && *e != ';')
            ++e;
        s = *e ? e + 1 : e;
    }
}

inline const char* objClassName(int t) {
    switch (t) {
    case ::kernel::kSheetHeaderObj:
        return "sheet-mgr";
    case ::kernel::kSheetDataObj:
        return "sheet-req";
    case ::kernel::kScriptObj:
        return "script-base";
    case ::kernel::kScriptCharObj:
        return "script_char";
    case ::kernel::kLayoutObj:
        return "layout";
    case ::kernel::kScriptLayoutObj:
        return "script_layout";
    case ::kernel::kWindowObj:
        return "window";
    case ::kernel::kScriptAnimationObj:
        return "script_anim";
    case ::kernel::kScriptSpriteObj:
        return "script_sprite";
    case ::kernel::kSCameraObj:
        return "camera";
    case ::kernel::kAnimationDefObj:
        return "anim_def";
    case ::kernel::kLightObj:
        return "light";
    case ::kernel::kAmbientLightObj:
        return "ambient_light";
    case ::kernel::kSubLinkObj:
        return "sublink";
    case ::kernel::kScriptLwsOrientObj:
        return "lwsorient";
    case ::kernel::kScriptLwsOrientDefObj:
        return "lwsorient_def";
    case ::kernel::kFogColObj:
        return "fog_colman";
    case ::kernel::kGlobalLightObj:
        return "light_colman";
    case ::kernel::kGameLightObj:
        return "light_colman2";
    case ::kernel::kDebugLineObject:
        return "line";
    case ::kernel::kIsysPathObj:
        return "gameobject";
    case ::kernel::kLwsDemoOrientManagerObj:
        return "lws_demo_mgr";
    case ::kernel::kEventScriptObj:
        return "event_script";
    case ::kernel::kScriptSpriteMenuObj:
        return "spritemenu";
    case ::kernel::kSpecialEffectObj:
        return "special_fx";
    case ::kernel::kMeshObject:
        return "mesh";
    case ::kernel::kGeoDispObj:
        return "geo_disp";
    default:
        return nullptr;
    }
}

inline void DebugUI::drawObjectInspector() {
#if HAS_IMGUI
    if (!ImGuiDrv::shown(showObjectInspector))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(840, 480), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Object Inspector", &showObjectInspector)) {
        ImGuiDrv::End();
        return;
    }

    auto okp = [](int32_t a) -> bool {
        return dbg::ptrReadable(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(a))));
    };
    auto RD = [&](int32_t a) -> int32_t {
        return okp(a) ? *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(a))) : 0;
    };
    auto RDB = [&](int32_t a) -> int {
        return okp(a) ? *reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(a))) : -1;
    };

    struct Row {
        int32_t obj;
        const char* grp;
        int prio;
    };
    static Row rows[1024];
    int nrows = 0;
    auto addGroup = [&](int32_t groupKey, const char* label, int prio) {
        int32_t buf[256];
        const int n = ::kernel::isysGroupCollect(groupKey, buf, 256);
        const int take = (n < 256) ? n : 256;
        for (int i = 0; i < take && nrows < 1024; ++i)
            rows[nrows++] = Row{buf[i], label, prio};
    };
    addGroup(objectManagerResourceInfo + 0x10, "layout", -1);
    for (int p = 0; p < 16 && nrows < 1024; ++p) {
        const int32_t key = GetScriptPriorityGroup(p);
        if (::kernel::isysGroupGetObjNumForce(key) > 0)
            addGroup(key, "script", p);
    }

    struct Disp {
        const char* grp;
        int prio, type, vis;
        uint32_t obj, lc, meshRes;
        float x, y, z;
        bool coll;
    };
    static Disp disp[1024];
    int dispN = 0;
    static char filt[48] = "";
    for (int i = 0; i < nrows && dispN < 1024; ++i) {
        const Row& r = rows[i];
        const int32_t obj = r.obj;
        const int type = RDB(obj + 8);
        if (filt[0]) {
            char tbuf[16];
            std::snprintf(tbuf, sizeof(tbuf), "%d", type);
            if (!aomStrCaseStr(r.grp, filt) && !aomStrCaseStr(tbuf, filt))
                continue;
        }
        const int32_t lc = okp(obj + 8)
                               ? static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(manager::GetLayoutClass(
                                     ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))))
                               : 0;
        const ::manager::LayoutClass* const lcObj =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(lc));
        const int32_t matBlk =
            lc && dbg::ptrReadable(&lcObj->dispBlock) ? static_cast<int32_t>(lcObj->dispBlock.addr) : 0;
        const ::manager::DispModelClass* const matBlkObj =
            matBlk && okp(matBlk)
                ? ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<std::uint32_t>(matBlk))
                : nullptr;
        const int32_t resW = matBlkObj ? static_cast<int32_t>(matBlkObj->model.addr) : 0;
        disp[dispN++] = Disp{
            r.grp,
            r.prio,
            type,
            lc ? (dbg::ptrReadable(&lcObj->collisionEnable) ? static_cast<uint8_t>(lcObj->collisionEnable) : -1) : -1,
            static_cast<uint32_t>(obj),
            static_cast<uint32_t>(lc),
            static_cast<uint32_t>(resW ? RD(resW + 0x20) : 0),
            lc && dbg::ptrReadable(&lcObj->pos[0]) ? lcObj->pos[0] : 0.0f,
            lc && dbg::ptrReadable(&lcObj->pos[1]) ? lcObj->pos[1] : 0.0f,
            lc && dbg::ptrReadable(&lcObj->pos[2]) ? lcObj->pos[2] : 0.0f,
            lc && dbg::ptrReadable(&lcObj->collisionData) ? (lcObj->collisionData.addr != 0) : false};
    }

    ImGui::Text("%d live objects  (layout disp group + script-object priorities)", nrows);
    ImGuiDrv::SetNextItemWidth(220.0f);
    ImGuiDrv::InputTextWithHint("##objfilter", "filter by group / type...", filt, sizeof(filt));
    ImGui::SameLine();
    ImGui::TextDisabled("showing %d", dispN);
    ImGui::Separator();

    const ImGuiTableFlags tf =
        ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV;
    if (ImGui::BeginTable("objs", 11, tf)) {
        ImGui::TableSetupScrollFreeze(0, 1);
        const char* cols[] = {"group", "prio", "obj", "class", "lc", "X", "Y", "Z", "vis", "meshRes", "coll"};
        const char* help[] = {
            "object group: 'layout' = stage/terrain display objects; 'script' = script-driven objects (characters, sprites, menus)",
            "script-object priority slot (draw/update order); '-' for layout objects",
            "object handle = its address in PS2 memory (for breakpoints / log cross-reference)",
            "runtime class (obj+8 byte) decoded to a name. Hover a cell for the raw byte. NOT the loadObj asset-def type (95/98/100/102)",
            "layout-class struct address (the obj's matrices, mesh refs and flags live here)",
            "world X (negated render frame)",
            "world Y",
            "world Z",
            "visibility flag at lc+0x1b8 (1 = visible, 0 = hidden, -1 = lc unreadable)",
            "resolved mesh-resource address (lc+0x144 -> resW -> +0x20); 0 = no geometry bound",
            "collision data resident? (lc+0x184 != 0) -- 'yes' objects could show in the collision wireframe",
        };
        for (const char* c : cols)
            ImGui::TableSetupColumn(c);
        // Manual header row so each column header carries an explanatory hover tooltip.
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
        for (int c = 0; c < 11; ++c) {
            ImGui::TableSetColumnIndex(c);
            ImGui::TableHeader(ImGui::TableGetColumnName(c));
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", help[c]);
        }
        ImGuiListClipper clipper;
        clipper.Begin(dispN);
        while (clipper.Step()) {
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                const Disp& d = disp[i];
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::PushID(i);
                if (ImGuiDrv::Selectable(d.grp, selectedObj == d.obj, ImGuiSelectableFlags_SpanAllColumns)) {
                    selectedObj = d.obj;
                    showObjectDetail = true;
                }
                ImGui::PopID();
                ImGui::TableNextColumn();
                if (d.prio >= 0)
                    ImGui::Text("%d", d.prio);
                else
                    ImGui::TextUnformatted("-");
                ImGui::TableNextColumn();
                ImGui::Text("0x%08x", d.obj);
                ImGui::TableNextColumn();
                if (d.type < 0) {
                    ImGui::TextUnformatted("?");
                } else {
                    const char* cn = objClassName(d.type);
                    if (cn)
                        ImGui::TextUnformatted(cn);
                    else
                        ImGui::Text("0x%02x", d.type);
                }
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("obj+8 class byte = 0x%02x (%d)", d.type, d.type);
                ImGui::TableNextColumn();
                ImGui::Text("0x%08x", d.lc);
                ImGui::TableNextColumn();
                ImGui::Text("%.1f", d.x);
                ImGui::TableNextColumn();
                ImGui::Text("%.1f", d.y);
                ImGui::TableNextColumn();
                ImGui::Text("%.1f", d.z);
                ImGui::TableNextColumn();
                ImGui::Text("%d", d.vis);
                ImGui::TableNextColumn();
                ImGui::Text("0x%08x", d.meshRes);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(d.coll ? "yes" : "-");
            }
        }
        ImGui::EndTable();
    }
    ImGuiDrv::End();
#endif
}

inline void DebugUI::drawObjectDetail() {
#if HAS_IMGUI
    if (!ImGuiDrv::shown(showObjectDetail))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(460, 540), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Object Detail", &showObjectDetail)) {
        ImGuiDrv::End();
        return;
    }
    const int32_t obj = static_cast<int32_t>(selectedObj);
    if (!obj) {
        ImGui::TextDisabled("click a row in the Object Inspector");
        ImGuiDrv::End();
        return;
    }

    auto okp = [](int32_t a) -> bool {
        return dbg::ptrReadable(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(a))));
    };
    auto RD = [&](int32_t a) -> int32_t {
        return okp(a) ? *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(a))) : 0;
    };
    auto RDB = [&](int32_t a) -> int {
        return okp(a) ? *reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(a))) : -1;
    };

    const int type = okp(obj + 8) ? RDB(obj + 8) : -1;
    const char* cn = (type >= 0) ? objClassName(type) : nullptr;
    const int32_t lc = okp(obj + 8)
                           ? static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(manager::GetLayoutClass(
                                 ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))))
                           : 0;
    ImGui::Text("obj 0x%08x   class %s (0x%02x)   lc 0x%08x", static_cast<uint32_t>(obj), cn ? cn : "?", type & 0xff,
                static_cast<uint32_t>(lc));
    ImGui::Separator();

    if (type == 0x0a && lc) {
        const ::manager::LayoutClass* const lcObj =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(lc));
        auto ok = [](const void* field) { return dbg::ptrReadable(field); };
        const int32_t matBlk = ok(&lcObj->dispBlock) ? static_cast<int32_t>(lcObj->dispBlock.addr) : 0;
        const ::manager::DispModelClass* const matBlkObj =
            matBlk && okp(matBlk)
                ? ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<std::uint32_t>(matBlk))
                : nullptr;
        const int32_t resW = matBlkObj ? static_cast<int32_t>(matBlkObj->model.addr) : 0;
        const int32_t coll = ok(&lcObj->collisionData) ? static_cast<int32_t>(lcObj->collisionData.addr) : 0;
        ImGui::Text("vis        (lc+0x1b8) = %d",
                    ok(&lcObj->collisionEnable) ? static_cast<uint8_t>(lcObj->collisionEnable) : -1);
        ImGui::Text("world xlate(lc+0x10)  = (%.2f, %.2f, %.2f)", ok(&lcObj->pos[0]) ? lcObj->pos[0] : 0.0f,
                    ok(&lcObj->pos[1]) ? lcObj->pos[1] : 0.0f, ok(&lcObj->pos[2]) ? lcObj->pos[2] : 0.0f);
        ImGui::Text("world mtx  (lc+0x134) = 0x%08x", ok(&lcObj->posPtr) ? lcObj->posPtr.addr : 0u);
        ImGui::Text("skin posMtx(lc+0x160) = 0x%08x", ok(&lcObj->nodeMatrices8) ? lcObj->nodeMatrices8.addr : 0u);
        ImGui::Text("sub-disp   (lc+0x140) = 0x%08x", ok(&lcObj->sortObj) ? lcObj->sortObj : 0u);
        ImGui::Text("matBlk slot(lc+0x144) = 0x%08x", static_cast<uint32_t>(matBlk));
        ImGui::Text("  resW (*matBlk)      = 0x%08x", static_cast<uint32_t>(resW));
        ImGui::Text("  meshRes(resW+0x20)  = 0x%08x", static_cast<uint32_t>(resW ? RD(resW + 0x20) : 0));
        ImGui::Text("collHdr slot(lc+0x184)= 0x%08x %s", static_cast<uint32_t>(coll), coll ? "(resident)" : "");
        ImGui::Text("nodeCount  (lc+0x1b4) = %d", ok(&lcObj->nbNodes) ? static_cast<uint16_t>(lcObj->nbNodes) : 0);
    } else {
        ImGui::TextDisabled("(decoded fields are layout-object (0x0a) specific;");
        ImGui::TextDisabled(" for this class read the raw dump below)");
    }

    // Universal raw hex dump from the object handle (0x280 bytes covers obj+0x20 layout and
    // obj+0x90 char-cc field regions). Watch this live during a respawn/promotion to spot writes.
    ImGui::Separator();
    ImGui::TextDisabled("raw dump from obj 0x%08x (+0x000 .. +0x280):", static_cast<uint32_t>(obj));
    ImGui::BeginChild("objhex");
    for (int off = 0; off < 0x280; off += 16) {
        const int32_t a = obj + off;
        if (!okp(a) || !okp(a + 12)) {
            ImGui::Text("+%03x: (unmapped)", off);
            continue;
        }
        const uint8_t* p = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(a)));
        ImGui::Text("+%03x: %02x %02x %02x %02x %02x %02x %02x %02x  %02x %02x %02x %02x %02x %02x %02x %02x", off,
                    p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14],
                    p[15]);
    }
    ImGui::EndChild();
    ImGuiDrv::End();
#endif
}

inline void DebugUI::drawPadVisualizer() {
#if HAS_IMGUI
    if (!ImGuiDrv::shown(showPadVisualizer))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(360, 330), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Pad / Input", &showPadVisualizer)) {
        ImGuiDrv::End();
        return;
    }
    static int padId = 0;
    ImGuiDrv::SetNextItemWidth(80);
    ImGuiDrv::SliderInt("pad", &padId, 0, 1);
    ImGui::Separator();

    struct B {
        const char* name;
        uint16_t bit;
    };
    const B btns[] = {
        {"UP", ::kernel::PadButton::UP},        {"DOWN", ::kernel::PadButton::DOWN},
        {"LEFT", ::kernel::PadButton::LEFT},    {"RIGHT", ::kernel::PadButton::RIGHT},
        {"/\\", ::kernel::PadButton::TRIANGLE}, {"O", ::kernel::PadButton::CIRCLE},
        {"X", ::kernel::PadButton::CROSS},      {"[]", ::kernel::PadButton::SQUARE},
        {"L1", ::kernel::PadButton::L1},        {"R1", ::kernel::PadButton::R1},
        {"L2", ::kernel::PadButton::L2},        {"R2", ::kernel::PadButton::R2},
        {"L3", ::kernel::PadButton::L3},        {"R3", ::kernel::PadButton::R3},
        {"STA", ::kernel::PadButton::START},    {"SEL", ::kernel::PadButton::SELECT},
    };
    // The port's driver record as padSysTickProc filled it for the game, so scripted and injected presses show too.
    const ::kernel::PadSysRecord* const rec =
        reinterpret_cast<const ::kernel::PadSysRecord*>(::kernel::padSysGet(padId, 0));
    const std::uint16_t held = static_cast<std::uint16_t>(rec->buttons[0] | (rec->buttons[1] << 8));
    auto axis = [&](int i) { return ::kernel::PadSystem::stickByteToFloat(rec->sticks[i]); };
    int col = 0;
    for (const B& b : btns) {
        const bool down = (held & b.bit) != 0;
        if (col++ % 4 != 0)
            ImGui::SameLine();
        if (down)
            ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(90, 200, 90, 255));
        ImGuiDrv::Button(b.name, ImGuiDrv::px(72, 0));
        if (down)
            ImGui::PopStyleColor();
    }
    ImGui::Separator();

    auto stick = [&](const char* lbl, float x, float y) {
        ImGui::BeginGroup();
        ImGui::TextUnformatted(lbl);
        const float R = ImGuiDrv::px(42.0f);
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const ImVec2 c = ImVec2(p0.x + R, p0.y + R);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddCircle(c, R, IM_COL32(120, 120, 120, 255));
        dl->AddLine(ImVec2(c.x - R, c.y), ImVec2(c.x + R, c.y), IM_COL32(70, 70, 70, 255));
        dl->AddLine(ImVec2(c.x, c.y - R), ImVec2(c.x, c.y + R), IM_COL32(70, 70, 70, 255));
        dl->AddCircleFilled(ImVec2(c.x + x * R, c.y + y * R), ImGuiDrv::px(5.0f), IM_COL32(255, 220, 80, 255));
        ImGui::Dummy(ImVec2(2 * R, 2 * R));
        ImGui::Text("(%.2f, %.2f)", x, y);
        ImGui::EndGroup();
    };
    stick("L stick", axis(2), axis(3));
    ImGui::SameLine();
    stick("R stick", axis(0), axis(1));
    ImGuiDrv::End();
#endif
}

inline void DebugUI::drawCutsceneDirector() {
#if HAS_IMGUI
    ::gamecore::CutsceneDirectorState& d = ::gamecore::cutsceneDirector();
    if (!ImGuiDrv::shown(showCutsceneDirector)) {
        // Window closed -> release control + resume normal playback (never leave the clock frozen).
        // BUT do not clobber an AOM_CUTSCENE_* env activation (headless diagnostic) — only release
        // what the PANEL itself activated.
        if (d.active && !d.envActivated) {
            d.active = false;
            d.paused = false;
            d.speed = 1.0f;
            d.stepFrames = 0;
        }
        return;
    }
    ImGuiDrv::SetNextWindowSize(ImVec2(380, 350), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Cutscene Director", &showCutsceneDirector)) {
        ImGuiDrv::End();
        return;
    }

    // Window open -> the director drives 0x40209180.  With paused=false + speed=1.0 this is
    // transparent (delta passes through unchanged), so merely opening it does not alter playback.
    d.active = true;

    // ---- live readout ----
    const int camCut = ::gamecore::cutsceneDirector().curCutNumber;  // LWS camera cut 1..16 (or -1 = unresolved)
    if (camCut >= 0)
        ImGui::Text("Active camera cut : %d / 16", camCut);
    else
        ImGui::TextDisabled("Active camera cut : (not resolved / -1)");
    ImGui::Text("Frame delta : real %.5fs  applied %.5fs", d.lastRealDelta, d.appliedDelta);
    ImGui::Text("Elapsed : %.2fs   frames played : %llu", d.elapsedTime,
                static_cast<unsigned long long>(d.playedFrames));
    if (d.paused)
        ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.2f, 1.0f), "[ PAUSED ]");
    else
        ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "[ PLAYING %.2fx ]", d.speed);
    ImGui::Separator();

    // ---- transport ----
    if (::aom::dbg::iconButton("##cdplay", d.paused ? ::aom::dbg::Icon::Play : ::aom::dbg::Icon::Pause,
                               d.paused ? "Play" : "Pause", false))
        d.paused = !d.paused;
    ImGui::SameLine();
    if (::aom::dbg::iconButton("##cdstep", ::aom::dbg::Icon::StepFwd, "Step one frame", false)) {
        d.paused = true;
        d.stepFrames += 1;
    }
    ImGui::SameLine();
    if (::aom::dbg::textIconButton(">|x10##cdstep10", "Step 10 frames", false)) {
        d.paused = true;
        d.stepFrames += 10;
    }

    ImGuiDrv::SetNextItemWidth(230);
    ImGuiDrv::SliderFloat("speed", &d.speed, 0.05f, 60.0f, "%.2fx", ImGuiSliderFlags_Logarithmic);
    if (ImGuiDrv::Button("0.25x"))
        d.speed = 0.25f;
    ImGui::SameLine();
    if (ImGuiDrv::Button("0.5x"))
        d.speed = 0.5f;
    ImGui::SameLine();
    if (ImGuiDrv::Button("1x"))
        d.speed = 1.0f;
    ImGui::SameLine();
    if (ImGuiDrv::Button("5x"))
        d.speed = 5.0f;
    ImGui::SameLine();
    if (ImGuiDrv::Button("15x"))
        d.speed = 15.0f;
    ImGui::SameLine();
    if (ImGuiDrv::Button("30x turbo"))
        d.speed = 30.0f;
    if (d.speed > 4.0f)
        ImGui::TextDisabled("TURBO: fast-forward to reach a state / gather logs (motion jumps)");
    if (d.stepFrames > 0)
        ImGui::Text("stepping %d frame(s)...", d.stepFrames);

    // ---- cut navigation: the camera-orient task publishes curCutIndex/cutCount; clicking a later
    // cut sets seekToCutIndex, which cutsceneSnapshotTick serves by fast-forwarding the clock. ----
    ImGui::Separator();
    if (d.cutCount > 0) {
        const int liveCutNum = ::gamecore::cutsceneDirector().curCutNumber;
        ImGui::Text("Cut %d / %d", (d.curCutIndex >= 0 ? d.curCutIndex + 1 : 0), d.cutCount);
        if (liveCutNum >= 0) {
            ImGui::SameLine();
            ImGui::TextDisabled("(LWS cam cut %d)", liveCutNum);
        }
        ImGui::BeginDisabled(d.curCutIndex >= d.cutCount - 1);
        if (::aom::dbg::iconButton("##cdnext", ::aom::dbg::Icon::Next, "Next cut", false))
            d.seekToCutIndex = d.curCutIndex + 1;
        ImGui::EndDisabled();
        ImGui::TextDisabled("Fast-forward to cut (earlier cuts cannot be replayed):");
        for (int i = 0; i < d.cutCount && i < 64; ++i) {
            if ((i % 8) != 0)
                ImGui::SameLine();
            char lbl[24];
            std::snprintf(lbl, sizeof(lbl), "%d##jc%d", i + 1, i);
            const bool cur = (i == d.curCutIndex);
            const bool played = (i < d.curCutIndex);
            ImGui::BeginDisabled(played);
            if (cur)
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.55f, 0.85f, 1.0f));
            if (ImGuiDrv::Button(lbl, ImGuiDrv::px(34, 0)) && i > d.curCutIndex)
                d.seekToCutIndex = i;
            if (cur)
                ImGui::PopStyleColor();
            ImGui::EndDisabled();
            if (played && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("Cut %d has already played: the demo only runs forward.\n"
                                  "Restart the cutscene to see it again.",
                                  i + 1);
            else if (cur && ImGui::IsItemHovered())
                ImGui::SetTooltip("Cut %d is playing now", i + 1);
        }
        if (d.seekToCutIndex >= 0)
            ImGui::Text("fast-forwarding to cut %d...", d.seekToCutIndex + 1);
    } else {
        ImGui::TextDisabled("Cut list: waiting for the demo-orient table");
        ImGui::TextDisabled("(needs the camera-orient task running — unconditional on the OP1 boot).");
    }

    // ---- free-fly inspection camera + shot-camera readout ----
    // Lets you leave the cinematic ("shot") camera and fly around the scene (WASD + mouse) to
    // inspect it, while a marker shows where the shot camera sits + looks.  Pure host debug aid.
    ImGui::Separator();
    const float kR2D = 57.29578f;
    aom::FreeCam& fc = aom::freeCam();
    bool freeOn = d.freeCam;
    if (ImGuiDrv::Checkbox("Free-fly camera (WASD + mouse)", &freeOn)) {
        d.freeCam = freeOn;
        fc.enabled = freeOn;
        if (freeOn) {
            fc.inited = false;                   // re-seed at the current shot camera on next frame
            SDL_SetRelativeMouseMode(SDL_TRUE);  // capture mouse for look (TAB frees it for ImGui)
        } else {
            SDL_SetRelativeMouseMode(SDL_FALSE);
        }
    }
    if (d.freeCam) {
        ImGui::TextDisabled("WASD move | mouse look | Space/E up | Q/LAlt down");
        ImGui::TextDisabled("Shift faster | Ctrl slower | TAB free/recapture cursor");
        ImGui::Text("free eye = (%.2f, %.2f, %.2f)", fc.x, fc.y, fc.z);
        ImGui::Text("free yaw %.1f  pitch %.1f deg", fc.yaw * kR2D, fc.pitch * kR2D);
        ImGui::SameLine();
        if (::aom::dbg::iconButton("##cdsnap", ::aom::dbg::Icon::Here, "Snap to shot: back onto the shot camera"))
            fc.inited = false;  // jump back onto the shot camera
        ImGuiDrv::Checkbox("Show shot-camera marker", &d.showShotGizmo);
    } else {
        ImGui::TextDisabled("Engage to fly the scene; the cinematic still plays.");
    }
    // path trails: PAST (green) followed trajectory + FUTURE (cyan) upcoming trajectory
    ImGuiDrv::Checkbox("Show camera path", &d.showPath);
    ImGui::SameLine();
    if (ImGuiDrv::SmallButton("Clear path"))
        d.pathClear = true;
    if (d.showPath) {
        ImGui::SameLine();
        ImGui::TextDisabled("(%d pts)", d.pathCount);
    }
    ImGuiDrv::Checkbox("Show future path", &d.showFuture);
    if (d.showFuture) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.35f, 0.8f, 1.0f, 1.0f), "cyan = upcoming (%d)", d.futureCount);
    }
    // logging
    if (ImGuiDrv::Button("Log position"))
        d.logCamOnce = true;
    ImGui::SameLine();
    ImGuiDrv::Checkbox("log every frame", &d.logCamContinuous);
    // shot ("cinematic") camera readout — where it is + where it looks
    ImGui::Separator();
    if (d.shotValid) {
        const float* E = d.shotEye;
        const float* D = d.shotDir;
        ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.35f, 1.0f), "Shot camera (the cinematic view):");
        ImGui::Text("  cut-frame = %.2f / %d  (playhead; freezes on pause)", d.shotCutTime, d.shotCutFrames);
        ImGui::Text("  eye    = (%.2f, %.2f, %.2f)", E[0], E[1], E[2]);
        ImGui::Text("  look   = (%.3f, %.3f, %.3f)", D[0], D[1], D[2]);
        const float yawDeg = std::atan2(D[0], D[2]) * kR2D;
        const float pitchDeg = std::asin(D[1] < -1.0f ? -1.0f : (D[1] > 1.0f ? 1.0f : D[1])) * kR2D;
        ImGui::Text("  facing : yaw %.1f  pitch %.1f deg", yawDeg, pitchDeg);
        if (d.freeCam)
            ImGui::TextDisabled("  (red cross = body, amber = frustum/look, blue = up)");
    } else {
        ImGui::TextDisabled("Shot camera pose: (no cinematic frame applied yet)");
    }

    // Copy the free-cam + shot-cam values to the clipboard as shareable text.
    static double s_copiedAt = -100.0;
    if (::aom::dbg::iconButton("##cdcopy", ::aom::dbg::Icon::Copy, "Copy camera values", false)) {
        const float* E = d.shotEye;
        const float* D = d.shotDir;
        const float* U = d.shotUp;
        const float sYaw = std::atan2(D[0], D[2]) * kR2D;
        const float sPitch = std::asin(D[1] < -1.0f ? -1.0f : (D[1] > 1.0f ? 1.0f : D[1])) * kR2D;
        char buf[512];
        std::snprintf(
            buf, sizeof(buf),
            "OP1 cutscene camera\n"
            "cut: %d/%d   cut-frame: %.2f / %d\n"
            "free cam: eye=(%.3f, %.3f, %.3f)  yaw=%.2f  pitch=%.2f  (deg)\n"
            "shot cam: eye=(%.3f, %.3f, %.3f)  dir=(%.4f, %.4f, %.4f)  yaw=%.2f  pitch=%.2f (deg)  up=(%.4f, %.4f, %.4f)%s\n",
            (d.curCutIndex >= 0 ? d.curCutIndex + 1 : 0), (d.cutCount > 0 ? d.cutCount : 0), d.shotCutTime,
            d.shotCutFrames, fc.x, fc.y, fc.z, fc.yaw * kR2D, fc.pitch * kR2D, E[0], E[1], E[2], D[0], D[1], D[2], sYaw,
            sPitch, U[0], U[1], U[2], d.shotValid ? "" : "  (shot pose not captured yet)");
        ImGui::SetClipboardText(buf);
        s_copiedAt = ImGui::GetTime();
    }
    if (ImGui::GetTime() - s_copiedAt < 2.0) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "copied!");
    }

    ImGui::Separator();
    ImGui::TextDisabled("Pause + Step to freeze on a shot; click a later cut to jump");
    ImGui::TextDisabled("ahead and compare with the PS2 intro.");
    ImGuiDrv::End();
#endif
}

}  // namespace manager

namespace aom::dbg {
void orientCutNumberPublish(std::int32_t a6, std::uint32_t nullSentinel) {
    using ::kernel::ps2mem::ps2ptr;
    if (a6 == 0)
        return;
    std::int32_t orientNode = 0;
    const std::uint32_t ref = static_cast<std::uint32_t>(a6) + 4u;
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
    if (base != 0 && base != nullSentinel)
        orientNode = static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
    if (orientNode <= 0x1000)
        return;
    const int cutNum = ::manager::getSheetBackend().readActiveCutNumber(static_cast<std::uint32_t>(orientNode));
    if (cutNum >= 0)
        ::gamecore::cutsceneDirector().curCutNumber = cutNum;
}
}  // namespace aom::dbg

#include "debug_menu_bar.h"
#endif  // AOM_DEBUG_TOOLS
