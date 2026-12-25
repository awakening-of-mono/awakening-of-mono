#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>                           // std::memcpy for doit_game_camera_model quadword copy
#include "../../kernel/memory/ps2_memory.h"  // ::kernel::ps2mem::createPartition
#include "../stage/seamless_stage_env_struct.h"
#include "../stage/load_area_group_data_struct.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/platform/coop_view_backend.h"
#include "../../kernel/platform/coop_stream_backend.h"
#include "../../kernel/platform/terrain_radius_backend.h"
#include "camera_mode_condition_matcher.h"
#include "lws_mode_flag.h"
#include "../../manager/character/character_class_struct.h"
#include "camera_control_block_struct.h"
#include "../../manager/camera/camera_context_struct.h"

namespace manager {
inline CameraContext* iosgluGetCameraContext();
inline void setZFogFar(float value);
}  // namespace manager
inline float& zFogFar();

// Resolved from initNicoEntity placeholder â€” unnamed GAMECORE statics, reloc vaddrs 0x401C7C24/48/68

inline int32_t getCameraCondLayoutMode(int32_t layoutHandle);  // 0x401CED68, reloc 0x401C7C24
inline void getCameraCondCharaKeys(int32_t* outCharaType, int32_t* outMotionKind, int32_t charaObj,
                                   int32_t etcCondWork);  // camera_control_mode_update.h

#include "cameraman_manager.h"                    // ResetCamFinalizer
#include "camera_place_status.h"                  // get_manage_obj_/get_mode_condition_segment_camera_place_status
#include "../game_util/interest_key_accessors.h"  // CheckCamFinalizerReady
#include "../stage/update_timer_countdown.h"      // the gamecore:: grid RAM cells
#include "camera_cutout_transition.h"  // findMaxCameraWeight, checkCameraCutoutTransition, compareCameraParamRegions, callObjectFromPackedRef, release_resource, is_reset_or_lws_movie_or_cutout_game_camera (extern "C")
#include "camera_blend_regions.h"      // copyCameraBlendStruct (0x401d0188), blend*CameraParam
#include "game_camera_param_manager.h"         // get_interp_{time,ratio}_game_camera_param_manager
#include "camera_blend_orchestrator.h"         // cameraBlendOrchestrator
#include "camera_blend_normal_camera_param.h"  // copyRegionsDispatch

namespace manager {
void ConstructorCollisionObjectJudgeCallbackData(std::uint32_t* data);
int64_t ClipCollisionDirectCallBack(std::int32_t* out, float* pos, float* ray, std::int32_t params,
                                    std::int32_t (*filterCb)(void*, void*),
                                    std::int32_t (*preCb)(void*, void*, void*, void*, float),  // 5 params: ccd_ObjPreFn
                                    std::int32_t (*sweepCb)(void*, void*, void*), std::int32_t (*recCb)(void*, void*),
                                    void* userArg);
std::int32_t CollisionObjectJudgeCallbackExceptPluralObj(void*, void*);
std::int32_t CollisionObjectJudgeCallbackExceptDescendPluralObj(void*, void*);
std::int32_t CollisionPlaneJudgeCallbackCameraMove(void*, void*);
std::int32_t CollisionPlaneJudgeCallbackCameraVisibility(void*, void*);
}  // namespace manager

int32_t get_camera_move_collision_group(const char* cameraman);
int32_t get_camera_visible_collision_group(const char* cameraman);
// GAMECORE 0x401C5370, similar to get_camera_move_collision_group
// two-instruction accessor `jr ra ; lw v0,12(a0)`, so a0 is a pointer and v0 an int32_t.
int32_t is_pass_camera_etc_condition(uint32_t conditionId, int32_t etcCondWork);
void reset_game_camera_param_update_data_manager(int32_t* updateDataMgr, int32_t count);
void set_update_data_game_camera_param_update_data_manager(int32_t param1, int32_t updateDataMgr, int32_t index,
                                                           int32_t param4, int32_t param5, int32_t param6);
bool is_already_set_game_camera_param_update_data_manager(const char* updateDataMgr, int32_t modeIndex);

namespace manager {
void UpdateLayoutClassPastSimpleGeometry(::manager::LayoutClass* layoutClass);  // 0x4026FBE8
void UpdateLayoutClassSimpleGeometry(uint8_t* layoutClass, float timeScale);    // 0x4026CC98
}  // namespace manager

// Forward declarations for doit_game_camera_model callees
namespace kernel {
int32_t isysGetThisSubThread();                           // KERNEL 0x4001C5D8
inline int32_t isysGroupGetObjNumForce(int32_t groupId);  // KERNEL 0x400198E0
void GetQuaternionFromMatrix(float* q, const float* m);   // KERNEL 0x4000FFE0
}  // namespace kernel
void iosInverseMatrix(uint8_t* dst, const uint8_t* src);  // KERNEL 0x4000CA08
// Camera accessor functions â€” defined in cameraman.h and
// debug_camera_accessor.h (cannot include directly due to activation dependency chain)
int32_t is_disp_game_camera_model_ok();             // GAMECORE 0x401C6BA0
bool is_game_camera_mode_now(const char* camWork);  // GAMECORE 0x401C53A0
char* get_game_camera_WV_matrix(char* gameCam);     // GAMECORE 0x401C5398 (retail 0x401E3A90)

uint32_t CAM_get_target_riding_obj(const void* obj);  // 0x401C26A8
int32_t CAM_get_warp_position(float* posOut, void* colDynOut, const void* srcPos, void* posA, void* posB,
                              void* cameraman, void* exceptionObj, void* colData, int32_t enableFloatCheck, float p1,
                              float p2);                           // 0x401BE6D8
bool is_leave_camera_dist_to_look_at(const int32_t* distWorkPtr);  // 0x401BA4E0

int32_t findAndReleaseObjectFromList(uint8_t* param);                               // GAMECORE 0x401C5610
void updateCameramanFromObject(float frameTime, ::gamecore::Cameraman* cameraman);  // GAMECORE 0x401C56B8
inline void cameramanDoitNopPost();                                                 // camera/cameraman_object_list.h
inline void cameramanDoitNopPre();                                                  // camera/cameraman_object_list.h

namespace gamecore {

inline void demoUpdateFrame();  // demo/demo_update.h (0x40104BF0)

float get_boss_param_conditional(void* obj, float* paramPair);

int32_t adjustPositionWithCollision(uint8_t* obj, ::gamecore::CameraControlBlock* player_obj, uint8_t* target_pos,
                                    float radius, float planeOffset, float bossPlaneOffset, uint32_t warpPosB,
                                    uint32_t cameraman);  // 0x401B8B10
int32_t testCollisionPathMultiStep(int32_t* flagOut, uint8_t* param2, uint8_t* sourceVec, uint8_t* param4,
                                   uint8_t* param5);  // 0x401B8CA0

// Exact port of camdebug_for_new_camera (PREVIEW GAMECORE 0x401073C0)
// UPGRADED: mods -- camdebug_for_new_camera is hookable
inline void camdebug_for_new_camera() {
    AOM_MOD_HOOK(camdebug_for_new_camera);
    int64_t timer1 = static_cast<int64_t>(::kernel::platform::iosGetTCountExtension());

    // sd v0,208(s0) -- gcGlobalVar(0x40209000) + 0xD0. Executes in the delay slot of the
    // jal below, i.e. before demoUpdateFrame runs.
    gcGlobal()->demoTaskStartTick = timer1;

    // Call the per-frame demo/cutscene update
    demoUpdateFrame();  // jal 0x40104bf0

    // Read second timer value
    int64_t timer2 = static_cast<int64_t>(::kernel::platform::iosGetTCountExtension());

    // sd v0,216(s0) -- gcGlobalVar(0x40209000) + 0xD8
    gcGlobal()->demoTaskEndTick = timer2;
}

}  // namespace gamecore
// Callees of cameraGridTrackingLoop defined at global scope later in the TU.
inline void processGridAreaWithTileTypes(int centerChipX, int centerChipZ, int chipX, int chipZ);  // 0x4011D858
inline void searchGridForMatchingTiles(int centerChipX, int centerChipZ, int chipX, int chipZ);    // grid_tile_types.h
inline int32_t gridCellMatchesTilePattern(int x, int y, int layer, int centerX, int centerY, int refX, int refY);
inline void updateTimerCountdown();  // 0x4011EF90
namespace gamecore {
inline void getStageChipID(float* pos, int* outChipX, int* outChipZ);                                // 0x4011BA68
inline void extractGridCellTiles(uint32_t centerChipX, uint32_t centerChipZ, int chipX, int chipZ);  // 0x4011DDC8
inline void deactivateStaleSeamlessStageEntries(int32_t centreChipX, int32_t centreChipZ, int32_t refCellX,
                                                int32_t refCellZ);    // 0x4011DFF0
inline void aom_coopStreamChips();                                    // link/bridges/coop_stream.h
inline void terrainBandTick(int32_t chipX, int32_t chipZ);            // stage/terrain_band_backend.h
inline int getChipNo(int x, int y);                                   // stage/stage_chip_and_area_group.h
inline uint32_t getStageStatByChipNo(int32_t chipNo, int slotIndex);  // stage/stage_chip_area_query.h

// Exact port of cameraGridTrackingLoop (RETAIL GAMECORE 0x401224B8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011F090 -- retail skips the whole tile update while 0x4022CD2C is set, and a set reload flag (0x4022CD14) also runs searchGridForMatchingTiles
// UPGRADED: terrain_far -- where the stream takes the square around Wander, or on any cell while terrain_far or terrain_detail is above 0, the middle radius gains that many cells; the slow tiles move out with it
// UPGRADED: terrain_far -- while terrain_far or terrain_detail is above 0 the zFog far stays at the distance terrain_far gives the default pair, every zone streams a disc around Wander that reaches past it (terrainDisc), and any tick that finds a cell of it not asked for runs the tile pass
// UPGRADED: terrain_far -- terrainFarHeldReach is the rings' r1 + r2 while terrain_far or terrain_detail is above 0, for deactivateStaleSeamlessStageEntries' keep
// UPGRADED: terrain_far -- the tile pass holds the cells past the PS2 pair's square (every cell under the constant haze, but after a jump) and a reload pass keeps them held; a second pass asks for them while fewer than kTerrainFarLoading of them load, in view and nearest first, or for all while a fade-in waits for the stream or a fade covers the screen
// UPGRADED: terrain_detail -- at its max the detailed ring follows the garbage partition's free memory (terrainDetailStep); a move runs the tile pass
// UPGRADED: terrain_detail -- the chips in the band at the detailed ring's edge keep both copies (terrainBandTick)
// UPGRADED: fog_far -- the zfog target, and with it the background clip, takes only min(fog_far, widen) of those cells
// UPGRADED: coop -- before the tile pass, the same pass loads around P2's position; terrain_far is capped while P2 streams
// UPGRADED: far_tint -- the stream eye in grid cells is kept for the far mark's ring (GsMeshBackend::noteFarMark)
// UPGRADED: lod_crossfade -- the stream eye is kept, so a camera cut lets the chips the next ticks bring change at once
// UPGRADED: mods -- cameraGridTrackingLoop is hookable
inline void cameraGridTrackingLoop() {
    AOM_MOD_HOOK(cameraGridTrackingLoop);
    using ::kernel::ps2mem::ps2ptr;
    float* const target = &gcGlobal()->cameraPos[0];

    float prevX = -1.0f;    // f20
    float prevZ = -1.0f;    // f21
    int32_t prevInfo = 0;   // s5
    int32_t passReach = 0;  // r1 + r2 of the last square tile pass

    ::kernel::platform::terrainFarHeldReach() = 0;
    ::kernel::platform::terrainRadiusLeave();
    ::kernel::platform::terrainRadius() = {};
    ::kernel::platform::terrainBand() = {};
    ::kernel::platform::terrainFarHoldPass(false);
    ResetCamFinalizer();
    while (::CheckCamFinalizerReady() == 0) {
        isysSleepSubThread();
    }
    if (static_cast<uint32_t>(::stageChipTable()) == 0)
        return;

    do {
        gcGlobal()->stageStreamTaskEndTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
        isysSleepSubThread();
        gcGlobal()->stageStreamTaskStartTick = static_cast<uint64_t>(::kernel::platform::iosGetTCountExtension());
        ::kernel::platform::terrainFarRingLive() = false;
        if (seamlessStageEnv()->isSeamlessStage == 0) {
            ::kernel::platform::terrainRadiusLeave();
            continue;
        }

        int32_t chip[2];
        getStageChipID(target, &chip[0], &chip[1]);
        ::kernel::platform::terrainFarStreamCentre()[0] = chip[0];
        ::kernel::platform::terrainFarStreamCentre()[1] = chip[1];

        const float fx = ::vu0::ps2_div((-target[0] - ::stageOriginWorldX()), ::stageChipSizeX());
        const float fz = ::vu0::ps2_div((-target[2] - ::stageOriginWorldZ()), ::stageChipSizeZ());
        ::kernel::platform::terrainFarStreamPos()[0] = fx;
        ::kernel::platform::terrainFarStreamPos()[1] = fz;
        if (::kernel::platform::lodCrossfadeOn())
            ::kernel::platform::lodXfadeStreamEye(target[0], target[2]);
        const int32_t cx = static_cast<int32_t>(fx);  // s0
        const int32_t cz = static_cast<int32_t>(fz);  // s1
        int32_t cell0 = -1;
        if (cx >= 0 && cx < ::stageChipCountX() && cz >= 0 && cz < ::stageChipCountZ())
            cell0 = cz * ::stageChipCountX() + cx;
        if (cell0 < 0) {
            ::kernel::platform::terrainRadiusLeave();
            updateTimerCountdown();
            continue;
        }

        int32_t cell1 = -1;
        if (cx >= 0 && cx < ::stageChipCountX() && cz >= 0 && cz < ::stageChipCountZ())
            cell1 = cz * ::stageChipCountX() + cx;
        const int32_t info =
            ps2ptr<SeamlessStageChip>(static_cast<uint32_t>(::stageChipTable()) + static_cast<uint32_t>(cell1 * 0x18))
                ->areaGroup;     // s4
        const float fullX = fx;  // f24
        const float fullZ = fz;  // f25
        const float baseX = static_cast<float>(static_cast<int32_t>(fullX));
        const float baseZ = static_cast<float>(static_cast<int32_t>(fullZ));
        const float prevRelX = prevX - baseX;  // f22
        const float curX = fullX - baseX;      // f20
        const float prevRelZ = prevZ - baseZ;  // f23
        const float curZ = fullZ - baseZ;      // f21

        int32_t cell2 = -1;
        if (cx >= 0 && cx < ::stageChipCountX() && cz >= 0 && cz < ::stageChipCountZ())
            cell2 = cz * ::stageChipCountX() + cx;
        const int32_t tinfo =
            ps2ptr<SeamlessStageChip>(static_cast<uint32_t>(::stageChipTable()) + static_cast<uint32_t>(cell2 * 0x18))
                ->areaGroup;
        const int32_t type = (tinfo != 0) ? ps2ptr<LoadAreaGroupData>(static_cast<uint32_t>(tinfo))->tileType : 0;

        // terrain_far widens in play, where the stream's eye follows the camera. In a camera movie, and where a flow
        // pins that eye (PauseCamFinalizer), it does only while slow tiles (initSlowObject's group 0x40238A70) are
        // resident: without them the PS2 shows other scenery past the stream (OP1's own landscape model), which the
        // extra chips would cut through. A gap under 150 passes (a slow stage swapped out before its successor) keeps
        // the ring.
        static int s_slowAbsent = 0x7FFF;
        s_slowAbsent = ::kernel::isysGroupGetObjNumForce(cell::gamecore::slowObjectGroup) > 0
                           ? 0
                           : std::min(s_slowAbsent + 1, 0x7FFF);
        const bool rings =
            ::kernel::platform::coop::streamFarCells() > 0 || ::kernel::platform::terrainDetailShift() > 0;
        const bool widens = s_slowAbsent < 150 || (rings && camFinalizerPause() == 0 &&
                                                   ::is_playing_lws_movie_now_game_camera(get_main_cameraman()) == 0);
        // terrain_radius_backend.h: every zone streams the square out past a haze that stays put.
        const bool radius = rings && widens;
        auto fogFar = [](int32_t reach) {
            return ::stageChipSizeX() * 0.5f + ::stageChipSizeX() * static_cast<float>(reach - 1);
        };
        const int32_t pairDefault = seamlessHighModelDispDistDefault() + seamlessMiddleModelDispDistDefault();
        float haze = 0.0f;
        if (radius) {
            const ::manager::CameraContext* const ctx =
                reinterpret_cast<const ::manager::CameraContext*>(::kernel::platform::coop::simCameraContext(
                    reinterpret_cast<std::uint8_t*>(::manager::iosgluGetCameraContext())));
            // clipMatrix has the width autofit gives the picture; scissorClipMatrix keeps the game's.
            ::kernel::platform::terrainViewSet(ctx->viewMatrix, ::vu0::ps2_div(1.0f, ctx->clipMatrix[0]),
                                               ::vu0::ps2_div(1.0f, std::fabs(ctx->clipMatrix[5])));
        } else {
            ::kernel::platform::terrainRadiusLeave();
        }
        // Only where the stream's candidate cells are the whole square around Wander
        // (processGridAreaWithTileTypes): a rect list cannot grow with the radius.
        const bool square = type == 0 || type == 4 ||
                            (type <= 3 && ps2ptr<SeamlessStageChip>(static_cast<uint32_t>(::stageChipTable()) +
                                                                    static_cast<uint32_t>(cell2 * 0x18))
                                                  ->seesOutside != 0);

        // zfog chip pair per tile type 0..5.
        if (type >= 0 && type <= 5) {
            int32_t highDispDist, middleDispDist;
            if (type >= 1 && type <= 4) {
                highDispDist = ps2ptr<LoadAreaGroupData>(static_cast<uint32_t>(info))->highModelDispDist;
                middleDispDist = ps2ptr<LoadAreaGroupData>(static_cast<uint32_t>(info))->middleModelDispDist;
            } else {  // type 0 or 5
                highDispDist = seamlessHighModelDispDistDefault();
                middleDispDist = seamlessMiddleModelDispDistDefault();
            }
            // A type-5 cell, and a type 1-3 cell that does not see outside, keep the square's rings while terrain_far
            // or terrain_detail is above 0, so nothing in view has to arrive, drop or swap on it or when Wander steps
            // off it.
            const bool held = square || rings;
            const int32_t widen = held && widens ? ::kernel::platform::coop::streamFarCells() : 0;
            const int32_t fogWiden = std::min(::kernel::platform::fogFarEffective(), widen);
            ::kernel::platform::terrainFarPs2Reach() = highDispDist + middleDispDist;
            ::kernel::platform::terrainFarRingLive() = widen > 0;
            middleDispDist += widen;
            int32_t fogReach = highDispDist + middleDispDist - widen + fogWiden;
            if (radius) {
                const float disc = ::kernel::platform::terrainDisc(fogFar(pairDefault + widen));
                const int32_t hidden = std::max(static_cast<int32_t>(std::ceil(disc)) - pairDefault - widen, 1);
                ::kernel::platform::terrainDiscCells() = disc;
                ::kernel::platform::terrainHiddenApplied() = hidden;
                ::kernel::platform::terrainFarPs2Reach() =
                    std::max(::kernel::platform::terrainFarPs2Reach(), pairDefault);
                middleDispDist = std::max(middleDispDist, pairDefault + widen - highDispDist) + hidden;
                fogReach = pairDefault + fogWiden;
                haze = fogFar(fogReach);
            }
            ::kernel::platform::terrainFarHeldReach() = held && rings ? highDispDist + middleDispDist : 0;
            const bool retarget = zfogLastChipBase() != highDispDist || zfogLastChipCount() != middleDispDist;
            if (retarget)
                ::kernel::platform::terrainFarRampFrom() =
                    std::max(::kernel::platform::terrainFarApplied(),
                             zfogRampFrames() != 0 ? ::kernel::platform::terrainFarRampFrom() : 0);
            ::kernel::platform::terrainFarApplied() = widen;
            if (retarget || fogWiden != ::kernel::platform::fogFarApplied()) {
                const float fogDist = fogFar(fogReach);
                zfogLastChipBase() = highDispDist;
                zfogLastChipCount() = middleDispDist;
                zfogRampFrames() = 15;
                seamlessZFogDist() = (fogDist - zfogNearBias()) / 15.0f;
                ::kernel::platform::fogFarApplied() = fogWiden;
                ::kernel::platform::fogFarTarget()[0] = highDispDist;
                ::kernel::platform::fogFarTarget()[1] = middleDispDist;
            }
        }
        ::kernel::platform::terrainRadiusHaze(haze,
                                              fogFar(seamlessHighModelDispDist() + seamlessMiddleModelDispDist() -
                                                     ::kernel::platform::terrainHiddenApplied()),
                                              chip[0], chip[1]);
        // A changed terrain_far, or its widen starting or ending, re-scans the grid once the countdown has moved the
        // radii.
        {
            static int s_far = ::kernel::platform::coop::streamFarCells();
            static bool s_widens = widens;
            static bool s_rescan = false;
            if (s_far != ::kernel::platform::coop::streamFarCells() || (s_far > 0 && s_widens != widens)) {
                s_far = ::kernel::platform::coop::streamFarCells();
                s_rescan = true;
            }
            s_widens = widens;
            if (s_rescan && zfogRampFrames() == 0) {
                seamlessReloadRequest() = 1;
                s_rescan = false;
            }
        }

        auto chipState = [](int x, int z, int layer) {
            return ::gamecore::getStageStatByChipNo(::gamecore::getChipNo(x, z), layer);
        };
        const bool ringMoved =
            rings && seamlessStageManagerPaused() == 0 &&
            ::kernel::platform::terrainDetailStep(seamlessHighModelDispDist(), seamlessMiddleModelDispDist(), passReach,
                                                  chip[0], chip[1], chipState);
        // A cell of the square whose chip no pass has asked for. A pass never asks for the grid's last row and column.
        auto cellDue = [&]() {
            const int32_t reach = seamlessHighModelDispDist() + seamlessMiddleModelDispDist();
            const int32_t endX = std::min(chip[0] + reach, ::stageChipCountX() - 1);
            const int32_t endZ = std::min(chip[1] + reach, ::stageChipCountZ() - 1);
            for (int32_t z = std::max(chip[1] - reach, 0); z < endZ; ++z)
                for (int32_t x = std::max(chip[0] - reach, 0); x < endX; ++x)
                    for (int32_t layer = 0; layer < 2; ++layer)
                        if (chipState(x, z, layer) == 0 &&
                            ::gridCellMatchesTilePattern(x, z, layer, chip[0], chip[1], cx, cz) != 0 &&
                            !::kernel::platform::terrainFarHolds(x, z, layer))
                            return true;
            return false;
        };
        const bool due = ringMoved || (radius && cellDue());
        aom_coopStreamChips();
        const bool crossX = (curX < 0.42f && 0.42f <= prevRelX) || (0.58f < curX && prevRelX <= 0.58f);
        const bool crossZ = (curZ < 0.42f && 0.42f <= prevRelZ) || (0.58f < curZ && prevRelZ <= 0.58f);
        int32_t* const paused = &seamlessStageManagerPaused();
        int32_t* const reload = &seamlessReloadRequest();
        const bool far = radius || (type != 5 && ::kernel::platform::terrainFarApplied() > 0);
        const bool stagger = far && *reload == 0;
        const bool staggerAll = radius && !::kernel::platform::terrainRadius().jump;
        if (!far)
            ::kernel::platform::terrainFarHoldPass(false);
        const bool squarePass =
            *paused == 0 && (square || radius) && (*reload != 0 || info != prevInfo || crossX || crossZ || due);
        // After a tile pass, a pending reload also searches the grid and is then cleared.
        auto searchIfReload = [&]() {
            if (*reload != 0) {
                ::searchGridForMatchingTiles(chip[0], chip[1], cx, cz);
                *reload = 0;
            }
        };
        if (*paused == 0) {
            if (type == 3) {
                deactivateStaleSeamlessStageEntries(chip[0], chip[1], cx, cz);
                if (*paused == 0 && (*reload != 0 || info != prevInfo || crossX || crossZ || due)) {
                    if (*reload != 0)
                        ::kernel::platform::terrainFarKeepPass();
                    else
                        ::kernel::platform::terrainFarHoldPass(stagger, staggerAll);
                    ::processGridAreaWithTileTypes(chip[0], chip[1], cx, cz);
                    searchIfReload();
                }
            } else if (type == 5 && !radius) {
                // The crossing tests run z first here.
                if (*reload != 0 || info != prevInfo || crossZ || crossX || due) {
                    extractGridCellTiles(static_cast<uint32_t>(chip[0]), static_cast<uint32_t>(chip[1]), cx, cz);
                    searchIfReload();
                }
                if (*paused == 0) {
                    deactivateStaleSeamlessStageEntries(chip[0], chip[1], cx, cz);
                }
            } else {
                if (*reload != 0 || info != prevInfo || crossX || crossZ || due) {
                    if (*reload != 0)
                        ::kernel::platform::terrainFarKeepPass();
                    else
                        ::kernel::platform::terrainFarHoldPass(stagger, staggerAll);
                    ::processGridAreaWithTileTypes(chip[0], chip[1], cx, cz);
                    searchIfReload();
                }
                if (*paused == 0) {
                    deactivateStaleSeamlessStageEntries(chip[0], chip[1], cx, cz);
                }
            }
        }
        if (stagger && *paused == 0 && *reload == 0) {
            // cameraDir is the view direction; a cell's index grows as the world coordinate falls.
            const float fwd[2] = {-gcGlobal()->cameraDir[0] / ::stageChipSizeX(),
                                  -gcGlobal()->cameraDir[2] / ::stageChipSizeZ()};
            // Under a full fade every cell is asked for at once: the game's own waits after a load
            // (SeamlessStageLoadComplete) then take them in, ahead of a boss's movie too.
            const bool unseen = ::kernel::platform::terrainRadius().waiting || (radius && screenFadeValue() >= 1.0f);
            if (::kernel::platform::terrainFarAdmit(::kernel::platform::terrainFarStreamPos(), fwd, unseen, chipState))
                ::processGridAreaWithTileTypes(chip[0], chip[1], cx, cz);
        }
        ::kernel::platform::terrainFarPassEnd();
        if (squarePass)
            passReach = seamlessHighModelDispDist() + seamlessMiddleModelDispDist();
        terrainBandTick(chip[0], chip[1]);

#if AOM_DEBUG_TOOLS
        if (AOM_DBG_ON(DiagTerrclip) &&
            (static_cast<int32_t>(prevX) != cx || static_cast<int32_t>(prevZ) != cz || info != prevInfo)) {
            AOM_DBG_LOG(
                "[terrclip-grid] f=%u target=(%.1f,%.1f,%.1f) chip=(%d,%d) cell=(%d,%d) frac=(%.2f,%.2f) type=%d info=0x%08x pause=%d",
                ::aom::dbg::clipProbeFrame(), target[0], target[1], target[2], chip[0], chip[1], cx, cz, curX, curZ,
                type, static_cast<uint32_t>(info), seamlessStageManagerPaused());
        }
        if (AOM_DBG_ON(DiagTerrclip) && ::aom::dbg::clipProbeSampled()) {
            static std::uint32_t s_gridFrame = 0xffffffffu;
            if (s_gridFrame != ::aom::dbg::clipProbeFrame()) {
                s_gridFrame = ::aom::dbg::clipProbeFrame();
                char buf[512];
                int n = 0;
                for (int32_t z = chip[1] - 3; z <= chip[1] + 2; ++z) {
                    n += std::snprintf(buf + n, sizeof(buf) - n, " z%d:", z);
                    for (int32_t x = chip[0] - 3; x <= chip[0] + 2; ++x) {
                        if (x < 0 || x >= ::stageChipCountX() || z < 0 || z >= ::stageChipCountZ()) {
                            n += std::snprintf(buf + n, sizeof(buf) - n, " --");
                            continue;
                        }
                        const uint32_t cell = static_cast<uint32_t>(::stageChipTable()) +
                                              static_cast<uint32_t>((z * ::stageChipCountX() + x) * 0x18);
                        n += std::snprintf(
                            buf + n, sizeof(buf) - n, " %x%x",
                            static_cast<unsigned>(ps2ptr<::gamecore::SeamlessStageChip>(cell)->objState[0] &
                                                  ::gamecore::kStageChipStatMask),
                            static_cast<unsigned>(ps2ptr<::gamecore::SeamlessStageChip>(cell)->objState[1] &
                                                  ::gamecore::kStageChipStatMask));
                    }
                }
                AOM_DBG_LOG("[terrclip-tiles] f=%u chip=(%d,%d) x%d..%d r=(%d,%d)%s", ::aom::dbg::clipProbeFrame(),
                            chip[0], chip[1], chip[0] - 3, chip[0] + 2, seamlessHighModelDispDist(),
                            seamlessMiddleModelDispDist(), buf);
            }
        }
#endif
        prevX = fullX;
        prevZ = fullZ;
        prevInfo = info;
        updateTimerCountdown();
        if (radius) {
            const int32_t reach = seamlessHighModelDispDist() + seamlessMiddleModelDispDist();
            const bool settled = !due && *reload == 0 && seamlessHighModelDispDist() == zfogLastChipBase() &&
                                 seamlessMiddleModelDispDist() == zfogLastChipCount() &&
                                 !::kernel::platform::terrainStreamBusy(chip[0], chip[1], reach, chipState);
            ::kernel::platform::TerrainRadius& r = ::kernel::platform::terrainRadius();
            r.ready = settled && !r.jump ? r.ready + 1 : 0;
            ::manager::setZFogFar(r.end);
        }
    } while (static_cast<uint32_t>(::stageChipTable()) != 0);
    ::kernel::platform::terrainFarRingLive() = false;
    ::kernel::platform::terrainRadiusLeave();
    ::kernel::platform::terrainBand() = {};
}

uint64_t GAMEUTIL_get_first_obj(uint32_t coliGroup);  // GAMECORE 0x401085C8
void SetSeamlessStageControlObject(uint32_t target);  // GAMECORE 0x401212A8

// Exact port of doit_cameraman (RETAIL GAMECORE 0x401E38A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C51C8 -- cameraman timer +0x37D0 -> +0x37C0; retail tail-calls an empty function after update_camera_obj
// UPGRADED: coop -- P2's cameraman leaves the seamless-stage control object to P1's
// UPGRADED: mods -- doit_cameraman is hookable
inline void doit_cameraman(float dt, uint8_t* cameraman) {
    AOM_MOD_HOOK(doit_cameraman, dt, cameraman);
    ::gamecore::Cameraman* const cameramanObj = reinterpret_cast<::gamecore::Cameraman*>(cameraman);

    // Save previous target
    int32_t prevTarget = cameramanObj->curCameraTarget;
    cameramanObj->prevCameraTarget = prevTarget;

    // Tick per-cameraman timer: timer -= *(float*)gcGlobalVar[0x170]
    float* timerPtr = &cameramanObj->timer;
    float timeDelta = gcGlobal()->systemDelta;
    *timerPtr -= timeDelta;

    ::cameramanDoitNopPre();

    // Try to find a target object
    if (findAndReleaseObjectFromList(cameraman) == 0) {
        // No current target, try to find one
        int32_t coliGroup = cameramanObj->targetGroup;

        // DebugFindPlayer's definition lands at global scope in main.cpp's TU
        // (resolve_effective_scope.py on gameutil_queries.h).
        int32_t target = ::DebugFindPlayer(coliGroup);
        cameramanObj->curCameraTarget = target;  // delay slot

        if (target == 0) {
            // `lw a0,8(s0)` in the delay slot, then `sw v0,28(s0)`: the argument is the 32-bit word
            // at cm+8 and only the LOW 32 bits of the 64-bit return are stored back.
            target = static_cast<int32_t>(GAMEUTIL_get_first_obj(static_cast<uint32_t>(coliGroup)));
            cameramanObj->curCameraTarget = target;

            if (target == 0) {
                int32_t mode = cameramanObj->cameraMode;
                if (mode != 2) {
                    return;
                }
            }
        }
    }

    ::cameramanDoitNopPost();

    // Update seamless stage control and cameraman
    int32_t currentTarget = cameramanObj->curCameraTarget;
    if (::kernel::platform::coop::activePlayer() == 0)
        SetSeamlessStageControlObject(currentTarget);
    updateCameramanFromObject(dt, cameramanObj);

    uint8_t* cameraObj =
        reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(cameramanObj->cameraObj)));
    ::manager::update_camera_obj(cameraObj);
    // Then a tail call (a0 = cameraman) to a retail function whose whole body is `jr ra`.
}

// Forward declarations for doit_cameraman_manager callees
int32_t GAMEUTIL_get_player_obj();      // GAMECORE 0x40108BD0
int32_t GAMEUTIL_get_boss_obj();        // GAMECORE 0x40109118
void* get_main_cameraman_camera_obj();  // GAMECORE 0x401C58B8

inline void aom_coopViewEnsureCameraman();              // link/bridges/coop_view.h
inline int aom_coopCameramanPlayer(std::int32_t slot);  // link/bridges/coop_view.h
inline void aom_coopViewOpenWindow(std::uint8_t* ctx);  // link/bridges/coop_view.h

// Exact port of doit_cameraman_manager (PREVIEW GAMECORE 0x401C57A8):
// UPGRADED: coop -- P2's cameraman updates in P2's context (not at all while P2 is despawned); on P2's frames the context then takes P2's camera
// UPGRADED: mods -- doit_cameraman_manager is hookable
inline void doit_cameraman_manager(float dt) {
    AOM_MOD_HOOK(doit_cameraman_manager, dt);
    aom_coopViewEnsureCameraman();
    const int32_t player = GAMEUTIL_get_player_obj();  // 0x401C57C0
    const int32_t bossLws = GAMEUTIL_get_boss_obj();   // 0x401C57C8
    // 0x401C57D8: reloc-named import doit_camera_lws_animation_manager, MANAGER 0x402DB168
    ::manager::doit_camera_lws_animation_manager(dt, player, bossLws);
    const int32_t boss = GAMEUTIL_get_boss_obj();     // 0x401C57E0
    ::manager::doit_camera_region_manager(dt, boss);  // 0x401C57EC

    // Iterate all cameramen (0x401C57F4..0x401C5824)
    const std::uint32_t* const cameramen = &cameramanTable();
    for (int i = 0; i < 5; i++) {
        void* cm = reinterpret_cast<void*>(static_cast<std::uintptr_t>(cameramen[i]));  // 401c5800
        const int coopPlayer = aom_coopCameramanPlayer(i);
        if (cm != nullptr && coopPlayer >= 0) {
            const ::kernel::platform::coop::Scope coopScope(coopPlayer);
            doit_cameraman(dt, static_cast<uint8_t*>(cm));
        }
    }

    // reset_main_type_camera_lws_animation_update_flag (0x401C5828)
    ::manager::reset_main_type_camera_lws_animation_update_flag();

    // If main cameraman exists, update camera context (0x401C5830..0x401C5878)
    void* mainCm = get_main_cameraman();
    if (mainCm != nullptr) {
        // get_camera_obj(main) = *(void**)main (camPtr[0])
        void* camObj = get_main_cameraman_camera_obj();
        ::manager::gluUpdateCameraContext();  // 0x40013810 -> MANAGER 0x40213810

        auto* ctx = reinterpret_cast<uint8_t*>(::manager::get_cur_camera_context());
        if (ctx) {
            ::manager::update_camera_context(ctx, static_cast<uint8_t*>(camObj));
            AOM_DBG_CAMERA_CONTEXT(ctx, static_cast<uint8_t*>(camObj));
            aom_coopViewOpenWindow(ctx);
        }
    }
}

// Exact port of get_camera_collision_data (RETAIL GAMECORE 0x401D52D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B7788 -- retail keeps 0x3DCCCCCC/0x3ECCCCCC instead of reading them from the target; CAM target +0x23C, collision word +0x1814
// UPGRADED: mods -- get_camera_collision_data is hookable
// UNRECOVERABLE: the INTERLEAVING of the FP and GPR parameters.  PS2 EABI draws f12..f19 and
//   a0..t3 from INDEPENDENT pools, so any interleaving compiles to byte-identical PS2 code.
//   CHOICE: all FP first, then GPR in a0..t3 order, then the three stack slots (3 FP / 8 GPR /
//   3 stack, counted from both sides).  TIE-BREAKER: the shape the callers already use.
// Host-model caveats:
//  * Keep4DCB types its 2nd parameter `int32_t rayParams` (a 4-byte word), so sp+32 lives in the
//    low-4GB arena.  The sibling KeepCB types the same register `void*`.
//  * adjustPositionWithCollision types its a3/t0 slots `uint32_t`, so the host pointer passed in
//    t0 truncates; the fix is widening that signature, not editing here.
inline int32_t get_camera_collision_data(float param_f12,  // f12  -> f22
                                         float param_f13,  // f13  -> f23
                                         float unreadF14 /* f14: the caller fills it; this body never reads f14. */,
                                         void* outBuf,        // a0   -> s1
                                         void* camTarget,     // a1   -> spilled to sp+196 @0x401b77c0
                                         void* srcQuadARaw,   // a2   -> quad copied to sp+32  @0x401b77f0/0x401b7800
                                         void* srcQuadB,      // a3   -> quad copied to sp+48  @0x401b780c/0x401b7824
                                         void* collArray,     // t0   -> spilled to sp+200 @0x401b77fc
                                         void* pathBasis,     // t1   -> spilled to sp+204 @0x401b7804
                                         void* targetPos,     // t2   -> spilled to sp+208 @0x401b7808
                                         int32_t layoutWord,  // t3   -> spilled to sp+212 @0x401b7810
                                         int32_t stack8 /* sp+0: written by the caller, never read here. */,
                                         int32_t warpMode,  // sp+8  -> s3
                                         void* cameraman) {
    AOM_MOD_HOOK(get_camera_collision_data, param_f12, param_f13, unreadF14, outBuf, camTarget, srcQuadARaw, srcQuadB,
                 collArray, pathBasis, targetPos, layoutWord, stack8, warpMode, cameraman);
    ::gamecore::CameraData* const srcQuadA = reinterpret_cast<::gamecore::CameraData*>(srcQuadARaw);
    ::gamecore::CameraControlBlock* const camTargetObj =
        reinterpret_cast<::gamecore::CameraControlBlock*>(camTarget);  // sp+16

    using namespace vu0;

    int32_t* const out = static_cast<int32_t*>(outBuf);             // s1
    uint8_t* const dynData = static_cast<uint8_t*>(outBuf) + 16;    // s7 @0x401b77ac
    uint8_t* const offsetSrc = static_cast<uint8_t*>(outBuf) + 32;  // s8 @0x401b7900

    // Frame locals, at their exact offsets.  Sizes are the distance to the next live slot, which
    // is what the callees actually touch (see caveat 8 in the block above).
    alignas(16) uint8_t keepData[16];  // sp+16  (s0)  -- two floats, 8 dead bytes
    // sp+32, in the low-4GB arena: the Keep4DCB call below takes it as a 4-byte word (a1).
    static thread_local const std::uintptr_t s_rayParams = ::kernel::ps2mem::createPartition(16, 0x10);
    uint8_t* const rayParams = reinterpret_cast<uint8_t*>(s_rayParams);
    alignas(16) uint8_t rayHead[16];    // sp+48
    alignas(16) uint8_t offsetBuf[16];  // sp+64  (s4)
    alignas(16) uint8_t pathTail[16];   // sp+80
    alignas(16) uint8_t rayState[48];   // sp+96  (s2 in the loop, s0 in the retry)
    // sp+144 and sp+176, in the arena: ClipCollisionFinderWithVariableKeepCB passes a1 on to
    // collConstraintSolver's 4-byte a3.
    static thread_local const std::uintptr_t s_clipBasis = ::kernel::ps2mem::createPartition(0x20, 0x10);
    uint8_t* const adjustedPos = reinterpret_cast<uint8_t*>(s_clipBasis);      // sp+144 (s6)
    alignas(16) uint8_t crossPos[16];                                          // sp+160
    uint8_t* const retryPos = reinterpret_cast<uint8_t*>(s_clipBasis + 0x10);  // sp+176

    const float value_20 = 0x1.999998p-4f;  // f21 = 0x3DCCCCCC
    const float value_24 = 0x1.999998p-2f;  // f20 = 0x3ECCCCCC
    const vec4f quadA = load(srcQuadA->position);
    store(rayParams, quadA);
    const vec4f quadB = load(srcQuadB);

    out[0] = 0;  // 0x401b7814
    out[1] = 0;  // 0x401b7818
    out[2] = 0;  // 0x401b781c
    out[3] = 0;  // 0x401b7820

    store(rayHead, quadB);  // 0x401b7824

    *reinterpret_cast<float*>(keepData) = value_20;      // 0x401b7828 swc1 f21,0(s0)
    *reinterpret_cast<float*>(keepData + 4) = value_24;  // 0x401b7830 swc1 f22,20(sp) == s0+4

    ::manager::ConstructorCollisionDynamics(  // 0x401b782c, a0 = s7
        reinterpret_cast<uint64_t*>(dynData));

    const int32_t collisionResult = ::manager::ClipCollisionFinderWithVariableKeep4DCB(
        reinterpret_cast<uint64_t*>(dynData),                          // a0
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(rayParams)),  // a1
        reinterpret_cast<const uint64_t*>(rayHead),                    // a2
        static_cast<int32_t*>(collArray),                              // a3
        reinterpret_cast<float (*)(int32_t, uint64_t)>(                // t0
            &get_boss_param_conditional),
        nullptr,                                // t1
        nullptr,                                // t2
        reinterpret_cast<uint64_t>(keepData));  // t3
    out[0] = collisionResult;                   // 0x401b7864 sw v0,0(s1)

    if (collisionResult == 1) {
        ::manager::FilterCopyCollisionDynamics(dynData, dynData);  // 0x401b786c, a0 = a1 = s7

        if (warpMode == 1) {                                                // 0x401b7874 bne s2,s3
            adjustPositionWithCollision(reinterpret_cast<uint8_t*>(out),    // a0
                                        camTargetObj,                       // a1
                                        static_cast<uint8_t*>(targetPos),   // a2
                                        param_f13,                          // f12
                                        value_20,                           // f13
                                        value_24,                           // f14
                                        static_cast<uint32_t>(layoutWord),  // a3
                                        static_cast<uint32_t>(              // t0 (truncating; see caveats)
                                            reinterpret_cast<uintptr_t>(cameraman)));
            return out[0];  // 0x401b78a0
        }

        // 0x401b78a8 `jal 0x401ba4e0` with a0 = *(sp+196).  0x401b78b0 `bnel v0,s3` is LIKELY:
        // != 1 jumps to the loop set-up (its delay slot `lq v0,48(sp)` runs), == 1 FALLS THROUGH
        // to the direct path here.  The old body had this test inverted.
        if (is_leave_camera_dist_to_look_at(static_cast<const int32_t*>(camTarget))) {
            testCollisionPathMultiStep(out + 2, offsetBuf, dynData, static_cast<uint8_t*>(targetPos), rayHead);
            return out[0];  // 0x401b78d8
        }

        // ---- loop set-up, 0x401b78e0..0x401b7914 --------------------------------------------
        // `lq v0,48(sp)` @0x401b78b4 is the BNEL delay slot and runs only on this path;
        // `sq v0,80(sp)` @0x401b78f4 lands it in sp+80.
        store(pathTail, load(rayHead));
        const float offsetScale = 0x1.47ae14p-7f;
        bool iterFlag = true;     // sp+216 = 1 @0x401b78fc
        int32_t sweepResult = 0;  // sp+220 = 0 @0x401b7904
        int32_t iter = 0;         // s5 = 0    @0x401b78f0
        int32_t colResult = 0;    // sp+192

        for (;;) {
            colResult = 0;  // 0x401b7918 sw zero,192(sp)

            // 0x401b791c..0x401b792c: a1 <- f20 bits, qmtc2 -> vf6, vf5 <- *(s8),
            //                         vmulbc.xyz.x vf5,vf5,vf6, sqc2 -> *(s4).
            // vmulbc_xyz_x already leaves .w as the loaded quad's .w, exactly like the hardware.
            store(offsetBuf, vmulbc_xyz_x(load(offsetSrc), qmtc2(offsetScale)));
            // 0x401b7930..0x401b793c: vf5 <- *(s3 = s7), vf6 <- *(s4), vadd.xyz, sqc2 -> *(s6)
            store(adjustedPos, vadd_xyz(load(dynData), load(offsetBuf)));

            // 0x401b7940..0x401b795c -- FIVE registers again:
            //   a0 = sp+192 (&colResult)   a1 = sp+160 (crossPos)   a2 = s3 (= s7, dynData)
            //   a3 = *(sp+208) targetPos   t0 = sp+80  (pathTail)
            const int32_t stepResult =
                testCollisionPathMultiStep(&colResult, crossPos, dynData, static_cast<uint8_t*>(targetPos), pathTail);

            // 0x401b7978 `beq v0,zero` -> failure.  Only when the result is non-zero do
            // 0x401b7980 `beq s5,zero` and 0x401b798c `beq v0,v1` decide, and either of THOSE
            // taken means ACCEPT.  So the failure condition is exactly:
            if (stepResult == 0 || (iter != 0 && out[2] != colResult)) {
                // 0x401b7994..0x401b79b4 sets the same eight registers as the warp arm above.
                adjustPositionWithCollision(reinterpret_cast<uint8_t*>(out),                                 // a0
                                            camTargetObj,                                                    // a1
                                            static_cast<uint8_t*>(targetPos),                                // a2
                                            param_f13,                                                       // f12
                                            value_20,                                                        // f13
                                            value_24,                                                        // f14
                                            static_cast<uint32_t>(layoutWord),                               // a3
                                            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cameraman)));  // t0
                iterFlag = false;  // 0x401b79bc sw zero,216(sp)
                break;             // 0x401b79b8 -> 0x401b7a58
            }

            out[2] = colResult;  // 0x401b79c4 sw v1,8(s1)

            const int32_t pathOk = ::camera_hermite_interpolation_with_distance_check(
                crossPos, adjustedPos, crossPos, reinterpret_cast<uint8_t*>(pathBasis), param_f12);

            if (pathOk != 1) {  // 0x401b79f8 bne s0,v0(=1)
                // 0x401b7a38 `beql s5,zero` is LIKELY, so `sw zero,216(sp)` in its delay slot
                // runs ONLY on iteration 0.  On iteration 1 the flag keeps the 1 it was seeded
                // with, and the post-loop block below therefore still runs.
                if (iter == 0) {
                    iterFlag = false;
                }
                break;
            }

            sweepResult =
                ::manager::ClipCollisionFinderWithVariableKeepCB(reinterpret_cast<uint64_t*>(rayState),           // a0
                                                                 adjustedPos,                                     // a1
                                                                 reinterpret_cast<const uint64_t*>(crossPos),     // a2
                                                                 static_cast<int32_t*>(collArray),                // a3
                                                                 reinterpret_cast<float (*)(int32_t, uint64_t)>(  // t0
                                                                     &get_boss_param_conditional),
                                                                 nullptr,                                // t1
                                                                 nullptr,                                // t2
                                                                 reinterpret_cast<uint64_t>(keepData));  // t3

            if (sweepResult != 1) {  // 0x401b7a10 bne v0,s0(=1)
                // 0x401b7a28 `lq v0,160(sp)` / 0x401b7a30 `sq v0,16(s1)` (delay slot).
                store(dynData, load(crossPos));
                break;  // 0x401b7a2c -> 0x401b7a58
            }

            ::manager::FilterCopyCollisionDynamics(dynData, rayState);  // 0x401b7a18
            {
                // 0x401b7a24 `lq v0,160(sp)` is the delay slot of the branch to 0x401b7a48;
                // 0x401b7a54 `sq v0,80(sp)` is the loop-back branch's delay slot and therefore
                // runs on BOTH the continue and the fall-out.
                const vec4f keep = load(crossPos);
                ++iter;                 // 0x401b7a48
                store(pathTail, keep);  // 0x401b7a54
                if (!(iter < 2)) {      // 0x401b7a4c/50 slti/bne
                    break;
                }
            }
        }

        // ---- 0x401b7a58 ---------------------------------------------------------------------
        if (!iterFlag) {  // 0x401b7a60 bnel a1,v0(=1), delay `lw v0,0(s1)`
            return out[0];
        }

        // 0x401b7a6c `bnel v0,a1` is LIKELY and a1 is known to be 1 here; the delay slot
        // `lq v0,16(s1)` runs only when sp+220 != 1.  sp+220 is `sweepResult`, written by the
        // loop at 0x401b7a0c -- the old body hard-coded 0 here and made this arm dead.
        if (sweepResult == 1) {
            // 0x401b7a74..0x401b7a94: the same 0x3c23d70a scale, re-materialised into f0.
            store(offsetBuf, vmulbc_xyz_x(load(offsetSrc), qmtc2(offsetScale)));
            // 0x401b7aa0..0x401b7aac: vf5 <- *(s7), vf6 <- *(v0 = sp+64), vadd.xyz -> sp+176
            store(retryPos, vadd_xyz(load(dynData), load(offsetBuf)));
        } else {
            // 0x401b7a70 `lq v0,16(s1)` (BNEL delay slot) / 0x401b7abc `sq v0,176(sp)`
            store(retryPos, load(dynData));
        }

        const int32_t retrySweep =
            ::manager::ClipCollisionFinderWithVariableKeepCB(reinterpret_cast<uint64_t*>(rayState),           // a0
                                                             retryPos,                                        // a1
                                                             reinterpret_cast<const uint64_t*>(rayHead),      // a2
                                                             static_cast<int32_t*>(collArray),                // a3
                                                             reinterpret_cast<float (*)(int32_t, uint64_t)>(  // t0
                                                                 &get_boss_param_conditional),
                                                             nullptr,                                // t1
                                                             nullptr,                                // t2
                                                             reinterpret_cast<uint64_t>(keepData));  // t3

        if (retrySweep == 1) {                                          // 0x401b7af0 bnel v0,v1(=1)
            ::manager::FilterCopyCollisionDynamics(dynData, rayState);  // 0x401b7afc
            return out[0];                                              // 0x401b7b04/08
        }
        // 0x401b7af4 `lq v0,48(sp)` (BNEL delay slot) / 0x401b7b14 `sq v0,16(s1)` (delay slot)
        store(dynData, load(rayHead));
        return out[0];  // 0x401b7b10 -> 0x401b7b70
    }

    // ---- 0x401b7b18: the Keep4DCB sweep did not report 1 ------------------------------------
    if (warpMode != 1) {  // 0x401b7b18 bnel s2,s3(=1)
        return out[0];    // delay slot `lw v0,0(s1)`
    }

    // The CAM-target bias rides in the delay slot.
    const int32_t ridingObj = CAM_get_target_riding_obj(reinterpret_cast<const char*>(&camTargetObj->camTarget));

    CAM_get_warp_position(reinterpret_cast<float*>(dynData),               // posOut          (a0)
                          dynData,                                         // colDynOut       (a1)
                          rayHead,                                         // srcPos          (a2)
                          targetPos,                                       // posA            (a3)
                          reinterpret_cast<void*>(static_cast<uintptr_t>(  // posB            (t0)
                              static_cast<uint32_t>(layoutWord))),
                          cameraman,                                       // cameraman       (t1)
                          reinterpret_cast<void*>(static_cast<uintptr_t>(  // exceptionObj    (t2)
                              static_cast<uint32_t>(ridingObj))),
                          static_cast<uint8_t*>(camTarget) + 0x1814,  // colData         (t3)
                          warpMode,                                   // enableFloatCheck(sp[0])
                          value_20,                                   // p1              (f12)
                          value_24);                                  // p2              (f13)

    out[3] = warpMode;  // 0x401b7b64 sw s2,12(s1)
    out[0] = warpMode;  // 0x401b7b68 sw s2,0(s1)
    out[2] = warpMode;  // 0x401b7b6c sw s2,8(s1)

    return out[0];  // 0x401b7b70 lw v0,0(s1)
}

// Exact port of acted_camera_warp (PREVIEW GAMECORE 0x401B7E38)
// UPGRADED: mods -- acted_camera_warp is hookable
inline bool acted_camera_warp(int32_t state) {
    AOM_MOD_HOOK(acted_camera_warp, state);
    return state == 1;
}

// Exact port of camera_collision_check_direct (PREVIEW GAMECORE 0x401B7E48)
// UPGRADED: mods -- camera_collision_check_direct is hookable
inline std::int64_t camera_collision_check_direct(void* resultOut, void* rayStart, void* rayEnd, void* cameraman,
                                                  bool useMoveGroup, bool useDescendExcept, std::uint32_t exceptionObj,
                                                  bool addTarget) {
    AOM_MOD_HOOK(camera_collision_check_direct, resultOut, rayStart, rayEnd, cameraman, useMoveGroup, useDescendExcept,
                 exceptionObj, addTarget);
    // sp+16 : CollisionObjectJudgeCallbackData -- data[0] = count, data[1..5] = handles.
    // The list holds 4-byte EE object handles (that is what the judges compare against the
    // isys cursor).
    std::uint32_t data[6];
    ::manager::ConstructorCollisionObjectJudgeCallbackData(data);  // 0x401B7E98

    // 0x401B7EA0..0x401B7EC0 : append exceptionObj when non-zero.
    if (exceptionObj != 0) {
        data[1 + data[0]] = exceptionObj;
        data[0] = data[0] + 1;
    }

    // 0x401B7EC8..0x401B7EFC : append the current camera target when addTarget == 1.
    if (addTarget) {
        std::int32_t tgt = ::get_cur_camera_target(static_cast<const char*>(cameraman));  // 0x401B7ED0
        if (tgt != 0) {
            data[1 + data[0]] = static_cast<std::uint32_t>(tgt);
            data[0] = data[0] + 1;
        }
    }

    // 0x401B7F04..0x401B7F18 : t0 slot = the object judge (s2).
    std::int32_t (*objCb)(void*, void*) = useDescendExcept
                                              ? &::manager::CollisionObjectJudgeCallbackExceptDescendPluralObj
                                              : &::manager::CollisionObjectJudgeCallbackExceptPluralObj;

    // 0x401B7F1C..0x401B7F50 : the group (a3) and the t3 slot (plane judge) move together.
    std::int32_t group;
    std::int32_t (*planeCb)(void*, void*);
    if (useMoveGroup) {
        group = get_camera_move_collision_group(static_cast<const char*>(cameraman));  // 0x401B7F28
        planeCb = &::manager::CollisionPlaneJudgeCallbackCameraMove;                   // 0x4029E5E8
    } else {
        group = get_camera_visible_collision_group(static_cast<const char*>(cameraman));  // 0x401B7F40
        planeCb = &::manager::CollisionPlaneJudgeCallbackCameraVisibility;                // 0x4029E7D0
    }

    // 0x401B7F54..0x401B7F70 : the 9-argument tail call (t1 = t2 = 0, stack[0] = &data).
    return ::manager::ClipCollisionDirectCallBack(reinterpret_cast<std::int32_t*>(resultOut),  // a0 = s8
                                                  reinterpret_cast<float*>(rayStart),          // a1 = s6
                                                  reinterpret_cast<float*>(rayEnd),            // a2 = s7
                                                  group,                                       // a3
                                                  objCb,                                       // t0 = s2
                                                  nullptr,                                     // t1 = 0
                                                  nullptr,                                     // t2 = 0
                                                  planeCb,                                     // t3
                                                  data);  // sp+0 = s0 (the 9th, stack arg)
}

inline std::int32_t isHorseWithCheck(void* objPtr, void* exceptListPtr);

// Exact port of camera_invisible_collision_check_direct_by_exception_obj (PREVIEW GAMECORE 0x401B7FA8).
// UPGRADED: mods -- camera_invisible_collision_check_direct_by_exception_obj is hookable
inline std::int64_t camera_invisible_collision_check_direct_by_exception_obj(void* resultOut, void* rayStart,
                                                                             void* rayEnd, void* cameraman,
                                                                             void* exceptionObj, bool addTarget) {
    AOM_MOD_HOOK(camera_invisible_collision_check_direct_by_exception_obj, resultOut, rayStart, rayEnd, cameraman,
                 exceptionObj, addTarget);
    // sp+16: CollisionObjectJudgeCallbackData -- data[0] = count, data[1..5] = handles.
    std::uint32_t data[6];
    ::manager::ConstructorCollisionObjectJudgeCallbackData(data);  // 0x401B7FE8

    // 0x401B7FF4..0x401B8018 : append exceptionObj when non-null.
    if (exceptionObj != nullptr) {
        data[1 + data[0]] = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(exceptionObj));
        data[0] = data[0] + 1;
    }

    // 0x401B8018..0x401B804C : append the current camera target when addTarget == 1.
    if (addTarget) {
        std::int32_t tgt = ::get_cur_camera_target(static_cast<const char*>(cameraman));  // 0x401B8020
        if (tgt != 0) {
            data[1 + data[0]] = static_cast<std::uint32_t>(tgt);
            data[0] = data[0] + 1;
        }
    }

    // 0x401B8050 : always the MOVE collision group (no selector in this variant).
    std::int32_t group = get_camera_move_collision_group(static_cast<const char*>(cameraman));

    // 0x401B807C : 9-argument tail call. t1 (preCb) and t2 (sweepCb) are always null, same as
    // the sibling; t3 (plane judge) is also null here -- no plane occlusion test.
    return ::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<std::int32_t*>(resultOut), reinterpret_cast<float*>(rayStart),
        reinterpret_cast<float*>(rayEnd), group, &::gamecore::isHorseWithCheck, nullptr, nullptr, nullptr, data);
}

inline float get_camera_collision_data_base_filter_radius(float radius, float minRadius, float baseRadius);

// Exact port of create_camera_collisionDB (PREVIEW GAMECORE 0x401B82C0)
// UPGRADED: mods -- create_camera_collisionDB is hookable
//
inline void create_camera_collisionDB(float p1, float p2, float p3, void* finder, void* cameraman, void* listHandle,
                                      void* exceptionObj, std::int32_t addTarget, void* pos1, void* pos2) {
    AOM_MOD_HOOK(create_camera_collisionDB, p1, p2, p3, finder, cameraman, listHandle, exceptionObj, addTarget, pos1,
                 pos2);
    // 0x401B82C8 `addiu s1,sp,16`: the six-word CollisionObjectJudgeCallbackData block.
    alignas(16) std::uint32_t data[8];
    ::manager::ConstructorCollisionObjectJudgeCallbackData(data);  // 0x401B8320

    if (exceptionObj != nullptr) {  // 0x401B832C
        std::uint32_t count = data[0];
        data[1 + count] = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(exceptionObj));  // 0x401B8340
        data[0] = count + 1;
    }

    // 0x401B8350 `bne s3,a1` with a1 = 1: an equality test against 1, not a truth test -- which
    // is why the t0 slot is std::int32_t and not bool.
    if (addTarget == 1) {
        std::int32_t tgt = ::get_cur_camera_target(static_cast<const char*>(cameraman));
        if (tgt != 0) {  // 0x401B8364
            std::uint32_t count = data[0];
            data[1 + count] = static_cast<std::uint32_t>(tgt);  // 0x401B8378
            data[0] = count + 1;
        }
    }

    float filterRadius = get_camera_collision_data_base_filter_radius(p1, p2, p3);  // 0x401B838C

    // 0x401B83C0, with `sw s1,0(sp)` in the DELAY SLOT -- that store is the tenth argument.
    ::manager::GetCollisionDBCallBack(
        reinterpret_cast<std::uint32_t*>(finder),                                  // a0
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(listHandle)),  // a1
        static_cast<const float*>(pos1),                                           // a2
        static_cast<const float*>(pos2),                                           // a3
        filterRadius,                                                              // f12
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::
                CollisionObjectJudgeCallbackExceptPluralObj),  // t0 CollisionObjectJudgeCallbackExceptPluralObj
        0u,                                                    // t1
        0u,                                                    // t2
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::
                CollisionPlaneJudgeCallbackCameraMove),  // t3 CollisionPlaneJudgeCallbackCameraMove
        data);                                           // sp[0]
}

// Exact port of get_camera_collision_data_base_filter_radius (PREVIEW GAMECORE 0x401B8400):
// UPGRADED: mods -- get_camera_collision_data_base_filter_radius is hookable
inline float get_camera_collision_data_base_filter_radius(float radius, float minRadius, float baseRadius) {
    AOM_MOD_HOOK(get_camera_collision_data_base_filter_radius, radius, minRadius, baseRadius);
    if (minRadius < baseRadius) {
        minRadius = baseRadius;
    }
    float threshold = minRadius + 0.099999994f;  // 0x3dcccccc
    if (radius < threshold) {
        radius = threshold;
    }
    return radius;
}

// Exact port of camera_collision_check_with_keep (RETAIL GAMECORE 0x401D5F90)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B8430 -- retail keeps 0x3DCCCCCC/0x3ECCCCCC instead of reading them from the target; CAM target +0x23C, collision DB +0x1800
// UPGRADED: mods -- camera_collision_check_with_keep is hookable
inline int32_t camera_collision_check_with_keep(void* finder, int32_t* camTargetRaw, void* startPos, void* endPos,
                                                void* cameraman, int32_t keepMode) {
    AOM_MOD_HOOK(camera_collision_check_with_keep, finder, camTargetRaw, startPos, endPos, cameraman, keepMode);
    ::gamecore::CameraControlBlock* const camTarget = reinterpret_cast<::gamecore::CameraControlBlock*>(camTargetRaw);
    const float colParam1 = 0x1.999998p-4f;  // f20 = 0x3DCCCCCC
    const float colParam2 = 0x1.999998p-2f;  // f21 = 0x3ECCCCCC

    // The return value survives into GetCollisionDBCallBack below as the collision GROUP
    // (captured before the riding-obj call clobbers v0).
    int32_t collisionGroup = get_camera_move_collision_group(static_cast<const char*>(cameraman));

    int32_t ridingObj = CAM_get_target_riding_obj(reinterpret_cast<const char*>(&camTarget->camTarget));

    // exceptionList = sp+32.
    alignas(16) uint32_t exceptionList[8];
    ::manager::ConstructorCollisionObjectJudgeCallbackData(exceptionList);

    // If (ridingObj != 0) append it.
    if (ridingObj != 0) {
        uint32_t count = exceptionList[0];
        exceptionList[1 + count] = static_cast<uint32_t>(ridingObj);
        exceptionList[0] = count + 1;
    }

    // If (curTarget != 0) append it too.
    int32_t curTarget = ::get_cur_camera_target(static_cast<const char*>(cameraman));
    if (curTarget != 0) {
        uint32_t count = exceptionList[0];
        exceptionList[1 + count] = static_cast<uint32_t>(curTarget);
        exceptionList[0] = count + 1;
    }

    // f13 is a copy of f12 here (`mov.s f13,f12` in the branch delay slot).
    float filterRadius = get_camera_collision_data_base_filter_radius(colParam1, colParam1, colParam2);

    // The collision-finder block the two siblings above call `finder`/`colData`.
    int32_t* colData = reinterpret_cast<int32_t*>(camTarget->collisionFinder1800);

    ::manager::GetCollisionDBCallBack(
        reinterpret_cast<uint32_t*>(colData),   // a0
        static_cast<uint32_t>(collisionGroup),  // a1
        static_cast<const float*>(startPos),    // a2
        static_cast<const float*>(endPos),      // a3
        filterRadius,                           // f12
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::
                CollisionObjectJudgeCallbackExceptPluralObj),  // t0 CollisionObjectJudgeCallbackExceptPluralObj
        0u,                                                    // t1
        0u,                                                    // t2
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::
                CollisionPlaneJudgeCallbackCameraMove),  // t3 CollisionPlaneJudgeCallbackCameraMove
        exceptionList);                                  // sp[0]

    // t3 = &{colParam1,colParam2} for both finder calls.
    alignas(16) float radiusPair[4];  // only [0],[1] used
    radiusPair[0] = colParam1;
    radiusPair[1] = colParam2;

    if (keepMode == 1) {
        return ::manager::ClipCollisionFinderWithVariableKeep4DCB(
            reinterpret_cast<uint64_t*>(finder), static_cast<int32_t>(reinterpret_cast<uintptr_t>(startPos)),
            reinterpret_cast<const uint64_t*>(endPos), colData,
            reinterpret_cast<float (*)(int32_t, uint64_t)>(&get_boss_param_conditional), nullptr, nullptr,
            reinterpret_cast<uint64_t>(radiusPair));
    } else {
        return ::manager::ClipCollisionFinderWithVariableKeepCB(
            reinterpret_cast<uint64_t*>(finder), startPos, reinterpret_cast<const uint64_t*>(endPos), colData,
            reinterpret_cast<float (*)(int32_t, uint64_t)>(&get_boss_param_conditional), nullptr, nullptr,
            reinterpret_cast<uint64_t>(radiusPair));
    }
}

// Exact port of get_camera_position_float_by_hit_collision (PREVIEW GAMECORE 0x401B87C0)
// UPGRADED: mods -- get_camera_position_float_by_hit_collision is hookable
// UNRECOVERABLE: the int-vs-float argument ORDER.  PS2 EABI draws GPR and FPR argument registers
// from independent pools, so f12/f13 could sit at any position among the seven integers and the
// PS2 code would be byte-identical.  The two floats are kept FIRST, unchanged -- tie-breaker:
// that is the order the three existing call sites and the sibling
// check_camera_position_float_by_collision already use, and the pools are NOT independent on the
// x64 host, so every call site must agree.
// The host `bool` return is likewise kept rather than widened to the disasm-true int32_t 1/0,
// because the other forward declarations spell it `bool` or `void`;
// collapsing the three spellings is a canonicalization task, not this one.
//
// EXTENT: 0x401B87C0..0x401B89D4 = 134 instructions (0x214 bytes).
//
// ARITY EVIDENCE (prologue arg shuffle 0x401B87C8..0x401B8818):
//   GPR: a0 -> s7 (posOut), a1 -> s1 (startPos), a2 -> s0 (endPos), a3 -> s5 (finder),
//        t0 -> s2 (cameraman), t1 -> s3 (exceptionObj), t2 -> s4 (addTarget)
//   FPR: f12 -> f20 (p1), f13 -> f21 (p2) â€” independent pool, spilled to sp+96/sp+100
// RETURN TYPE: v0 = 1 on hit, 0 on miss -> bool (0x401B8998 sets v0=0, hit preserves v0=1)
//
// FLOAT CONSTANTS (hex-float, verified bit patterns):
//   0x3C23D70A = 0x1.47ae14p-7f  (0.01f) at 0x401B8860/64 lui+ori
//   0x3DCCCCCC = 0x1.999998p-4f  (0.1f)  at 0x401B890C/10 lui+ori
//   âš  CONSTANT CORRECTED 2026-09-01: this
//   spot previously wrote `0x1.99999ap-4f`, which is 0x3DCCCCCD -- one ULP above the true
//   0x3DCCCCCC the binary loads. 0x3DCCCCCC is 0x1.999998p-4f, mechanically re-derived from
//   its 32 bits (sign 0, exponent 0x7B, mantissa 0x999998).
//
// CALLEE TABLE:
//   0x401c5368 -> get_camera_move_collision_group -> ::gamecore::get_camera_move_collision_group
//                 int32_t(const char*)
//   0x400a3228 -> ConstructorCollisionObjectJudgeCallbackData -> ::manager::ConstructorCollisionObjectJudgeCallbackData
//                 void(uint32_t*)
//   0x401c5390 -> get_cur_camera_target -> ::get_cur_camera_target
//                 cameraman_manager.h:996, int32_t(const char*)
//   0x401b8400 -> get_camera_collision_data_base_filter_radius
//                 float(float, float, float)
//   0x4009f9d8 -> GetCollisionDBCallBack (MANAGER import 0x4029F9D8) -> ::manager::GetCollisionDBCallBack
//   0x4009f5d8 -> ClipCollisionFinderWithVariableKeepCB (MANAGER import 0x4029F5D8)
//                 -> ::manager::ClipCollisionFinderWithVariableKeepCB
//   t0 of ClipCollisionFinder: 0x401B8AC8 = get_boss_param_conditional
//                 boss/boss_camera_interest.h
//   t0 of GetCollisionDB: CollisionObjectJudgeCallbackExceptPluralObj (0x402A3260)
//   t3 of GetCollisionDB: CollisionPlaneJudgeCallbackCameraMove (0x4029E5E8)
//
// UNRECOVERABLE: int-vs-float argument ORDER. PS2 EABI draws GPR and FPR argument
// registers from independent pools; f12/f13 could sit at any position among the seven
// integers and the PS2 code would be byte-identical. Floats kept FIRST (tie-breaker:
// existing call sites and sibling check_camera_position_float_by_collision use that order).
inline bool get_camera_position_float_by_hit_collision(float p1, float p2, float* posOut, const float* startPos,
                                                       const float* endPos, void* finder, void* cameraman,
                                                       void* exceptionObj, int32_t addTarget) {
    AOM_MOD_HOOK(get_camera_position_float_by_hit_collision, p1, p2, posOut, startPos, endPos, finder, cameraman,
                 exceptionObj, addTarget);
    int32_t collisionGroup = get_camera_move_collision_group(static_cast<const char*>(cameraman));

    // 0x401B8820/28: save f12/f13 to stack for userData of ClipCollisionFinderWithVariableKeepCB
    alignas(16) float radiusPair[4];  // sp+96 area (only [0],[1] used)
    radiusPair[0] = p1;               // swc1 f20, 96(sp)
    radiusPair[1] = p2;               // swc1 f21, 100(sp)

    // 0x401B882C..0x401B889C: VU0 block to compute nudged position
    // diff = startPos - endPos (vsub.xyz)
    const ::vu0::vec4f start = ::vu0::load(startPos), end = ::vu0::load(endPos);
    const ::vu0::vec4f diff = ::vu0::vmove_xyz(start, ::vu0::vsub(start, end));  // vsub.xyz
    const float len = ::vu0::vsqrt(::vu0::dot3(diff, diff));                     // 0x401b8850 vsqrt Q,vf7w

    // 0x401B8874 div.s, unguarded; 0x3C23D70A.
    const float scale = ::vu0::ps2_div(0x1.47ae14p-7f, len);

    // sp+16, in the low-4GB arena: ClipCollisionFinderWithVariableKeepCB passes a1 on to
    // collConstraintSolver's 4-byte a3.
    static thread_local const std::uintptr_t s_nudged = ::kernel::ps2mem::createPartition(16, 0x10);
    float* const nudgedPos = reinterpret_cast<float*>(s_nudged);
    ::vu0::store(nudgedPos, ::vu0::vmove_xyz(end, ::vu0::vadd(end, ::vu0::vmulbc_xyz_x(diff, ::vu0::qmtc2(scale)))));
    // 0x401B88A0/A4: s0 = sp+112; ConstructorCollisionObjectJudgeCallbackData(s0)
    alignas(16) uint32_t exceptionList[8];
    ::manager::ConstructorCollisionObjectJudgeCallbackData(exceptionList);

    // 0x401B88B0..0x401B88D0: if (exceptionObj != 0) { data[1+data[0]] = exceptionObj; data[0]++; }
    if (exceptionObj != nullptr) {
        uint32_t count = exceptionList[0];
        exceptionList[1 + count] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(exceptionObj));
        exceptionList[0] = count + 1;
    }

    // 0x401B88D4..0x401B8908: if (addTarget == 1) { tgt = get_cur_camera_target(cameraman);
    //                          if (tgt) { data[1+data[0]] = tgt; data[0]++; } }
    if (addTarget == 1) {
        int32_t tgt = ::get_cur_camera_target(static_cast<const char*>(cameraman));
        if (tgt != 0) {
            uint32_t count = exceptionList[0];
            exceptionList[1 + count] = static_cast<uint32_t>(tgt);
            exceptionList[0] = count + 1;
        }
    }

    // 0x401B890C..0x401B8920: f12 = 0.1f, f13 = f20 (p1), f14 = f21 (p2)
    // jal get_camera_collision_data_base_filter_radius -> f0
    // 0x3DCCCCCC = 0x1.999998p-4f (see FLOAT CONSTANTS correction above)
    float filterRadius = get_camera_collision_data_base_filter_radius(0x1.999998p-4f, p1, p2);

    ::manager::GetCollisionDBCallBack(
        reinterpret_cast<uint32_t*>(finder),    // a0
        static_cast<uint32_t>(collisionGroup),  // a1
        nudgedPos,                              // a2
        nudgedPos,                              // a3
        filterRadius,                           // f12
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::
                CollisionObjectJudgeCallbackExceptPluralObj),  // t0 CollisionObjectJudgeCallbackExceptPluralObj
        0u,                                                    // t1
        0u,                                                    // t2
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::
                CollisionPlaneJudgeCallbackCameraMove),  // t3 CollisionPlaneJudgeCallbackCameraMove
        exceptionList);                                  // sp[0]

    alignas(16) uint8_t resultBuffer[0x30];  // sp+48..sp+0x5F

    int32_t collisionFound = ::manager::ClipCollisionFinderWithVariableKeepCB(
        reinterpret_cast<uint64_t*>(resultBuffer), nudgedPos, reinterpret_cast<const uint64_t*>(nudgedPos),
        reinterpret_cast<int32_t*>(finder), reinterpret_cast<float (*)(int32_t, uint64_t)>(&get_boss_param_conditional),
        nullptr,  // t1 = 0 (filterCB)
        nullptr,  // t2 = 0 (postCB)
        reinterpret_cast<uint64_t>(radiusPair));

    if (collisionFound == 1) {
        std::memcpy(posOut, resultBuffer, 16);
        return true;
    } else {
        std::memcpy(posOut, nudgedPos, 16);
        return false;
    }
}

void reset_camera_collision_data_except_slide_move_ratio(
    ::gamecore::CameraCollisionData* colData);  // GAMECORE 0x401B8A18

// Exact port of constructor_camera_collision_data (PREVIEW GAMECORE 0x401B89D8):
// UPGRADED: mods -- constructor_camera_collision_data is hookable
inline void constructor_camera_collision_data(::gamecore::CameraCollisionData* colData) {
    AOM_MOD_HOOK(constructor_camera_collision_data, colData);
    reset_camera_collision_data_except_slide_move_ratio(colData);  // jal 0x401b8a18
    colData->slideMoveRatioMin = -1.0f;                            // 0xbf800000
    colData->slideMoveRatioMax = 1.0f;                             // 0x3f800000
}

// Exact port of constructor_camera_view_angle_cntrl (PREVIEW GAMECORE 0x401C4E78):
// UPGRADED: mods -- constructor_camera_view_angle_cntrl is hookable
inline void constructor_camera_view_angle_cntrl(::gamecore::CameraViewAngleCntrl* viewAngleCntrl) {
    AOM_MOD_HOOK(constructor_camera_view_angle_cntrl, viewAngleCntrl);
    ::manager::constructor_double_spring_interp_cntrl(0x1.0624dcp-10f,  // 0x3A83126E
                                                      reinterpret_cast<float*>(&viewAngleCntrl->spring00));
    ::manager::reset_double_spring_interp_cntrl(&viewAngleCntrl->spring00, 45.0f);  // 0x42340000
    ::manager::constructor_double_spring_interp_cntrl(0.0001f,                      // 0x38D1B717
                                                      reinterpret_cast<float*>(&viewAngleCntrl->spring20));
    ::manager::reset_double_spring_interp_cntrl(&viewAngleCntrl->spring20, 1.0f);  // tail j
}

// Exact port of cameraParamUpdateDispatcher (RETAIL GAMECORE 0x401E64B0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C7B78 -- retail place status +0x1270 (records at +0x1290), CAM target +0x23C, character link +0x950; the chara keys take the etc-condition work (etcCondWork)
// UPGRADED: mods -- cameraParamUpdateDispatcher is hookable
inline uint64_t cameraParamUpdateDispatcher(int32_t updateDataMgr, int32_t cameraWork, int32_t paramMgr,
                                            int32_t modeFilter, int32_t placeFilter, int32_t etcCondWork,
                                            int32_t targetWork) {
    AOM_MOD_HOOK(cameraParamUpdateDispatcher, updateDataMgr, cameraWork, paramMgr, modeFilter, placeFilter, etcCondWork,
                 targetWork);
    ::gamecore::CameraControlBlock* const cameraWorkObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::CameraControlBlock>(static_cast<std::uint32_t>(cameraWork));
    constexpr int32_t kAny = 1000000;  // a record field that matches every value
    const uint32_t placeStatus =
        static_cast<uint32_t>(cameraWork) + static_cast<int>(offsetof(::gamecore::CameraControlBlock, placeStatus));
    bool matched = false;  // sp+96

    const int32_t manageObj = get_manage_obj_camera_place_status(
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(placeStatus)));
    if (manageObj != 0) {
        int32_t segCount = 0;  // sp+64
        const int32_t segArray =
            get_mode_condition_segment_camera_place_status(&segCount, 2, static_cast<int32_t>(placeStatus));

        // sp+0..sp+12: the four values every segment is matched against.
        int32_t key[4];
        int32_t charaType[2];   // sp+28
        int32_t motionKind[2];  // sp+40
        int32_t nChara = 0;

        const int32_t target = CAM_get_target_obj(reinterpret_cast<const int32_t*>(&cameraWorkObj->camTarget));
        const intptr_t charClass = static_cast<intptr_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(target)))));
        ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
        key[0] = modeFilter;
        key[1] = placeFilter;
        key[2] = ::getCameraCondLayoutMode(manageObj);
        if (charClass != 0) {
            const int32_t rider = charClassObj->controlTarget;
            nChara = 1;
            ::getCameraCondCharaKeys(&charaType[0], &motionKind[0], rider, etcCondWork);
            if (charClassObj->controlTarget != target) {
                ::getCameraCondCharaKeys(&charaType[1], &motionKind[1], target, etcCondWork);
                nChara = 2;
            }
        }
        key[3] = nChara;

        const int32_t nRec = cameraWorkObj->placeStatus.shareArrayCount;
        reset_game_camera_param_update_data_manager(
            ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(updateDataMgr)), nRec);
        if (0 < nRec) {
            const ::gamecore::CameraAttributeShareEntry* rec = cameraWorkObj->placeStatus.shareArray;
            for (int32_t idx = 0; idx < nRec; ++idx, ++rec) {
                const uint64_t recKey = rec->attributeKey & ::manager::kCollisionAttrCameraMask;
                std::uint8_t* seg =
                    reinterpret_cast<std::uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(segArray)));
                for (int32_t j = 0; j < segCount; ++j, seg += 0x48) {
                    const ::gamecore::SCameraModeConditionParam* const cond =
                        reinterpret_cast<const ::gamecore::SCameraModeConditionParam*>(seg);
                    const uint64_t segKey = static_cast<uint64_t>(cond->placeKey);
                    if (segKey != recKey && segKey != 0x1F8000ULL)
                        continue;
                    bool hit = false;
                    if (cond->priority == key[0] &&
                        (cond->manageObjStatus == key[1] || cond->manageObjStatus == kAny) &&
                        (cond->layoutMode == key[2] || cond->layoutMode == kAny)) {
                        for (int32_t k = 0; k < key[3]; ++k) {
                            if (cond->characterType != charaType[k])
                                continue;
                            if (cond->motionKind != motionKind[k] && cond->motionKind != kAny)
                                continue;
                            if (::is_pass_camera_etc_condition(cond->etcCondition, etcCondWork + 16) == 1) {
                                hit = true;
                                break;
                            }
                        }
                    }
                    if (hit) {
                        set_update_data_game_camera_param_update_data_manager(
                            *reinterpret_cast<const int32_t*>(&rec->weight), updateDataMgr, idx,
                            static_cast<int32_t>(reinterpret_cast<uintptr_t>(seg)), paramMgr, cameraWork);
                        break;
                    }
                }
                if (!is_already_set_game_camera_param_update_data_manager(
                        ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(updateDataMgr)), idx)) {
                    break;
                }
                if (idx == nRec - 1) {
                    matched = true;
                }
            }
        }
    }

    if (matched) {
        return 1;
    }
    return static_cast<uint64_t>(::cameraModeMatchSegment(updateDataMgr, cameraWork, paramMgr, modeFilter, placeFilter,
                                                          etcCondWork, targetWork));
}

// Exact port of is_lws_movie_mode_game_camera (RETAIL GAMECORE 0x401EC3D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CE348 -- retail no longer looks up the camera object; a1 is unread
// UPGRADED: mods -- is_lws_movie_mode_game_camera is hookable
inline std::uintptr_t is_lws_movie_mode_game_camera(void* lwsModeObj, void* cameraman) {
    AOM_MOD_HOOK(is_lws_movie_mode_game_camera, lwsModeObj, cameraman);
    std::uintptr_t resolved = reinterpret_cast<std::uintptr_t>(::manager::get_main_type_camera_lws_animation());
    return ::setLwsModeFlag(lwsModeObj, resolved);
}

// Exact port of doit_game_camera_param_manager (RETAIL GAMECORE 0x401EEFE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D1040 -- retail param-manager offsets; the game camera (a3) also goes to the blend orchestrator and dispatch
// UPGRADED: mods -- doit_game_camera_param_manager is hookable
// targetWork (a3) is the game camera itself; gameCam (a2) is the caller's control block.
inline void doit_game_camera_param_manager(float deltaTime, std::uint8_t* paramMgr, std::int32_t* camTarget,
                                           std::uint8_t* gameCam, std::uint64_t targetWork) {
    AOM_MOD_HOOK(doit_game_camera_param_manager, deltaTime, paramMgr, camTarget, gameCam, targetWork);
    ::gamecore::GameCameraParamManager* const paramMgrObj =
        reinterpret_cast<::gamecore::GameCameraParamManager*>(paramMgr);
    std::uint8_t* region16 = reinterpret_cast<std::uint8_t*>(&paramMgrObj->interpFromParam);
    std::uint8_t* regionCF0 = reinterpret_cast<std::uint8_t*>(&paramMgrObj->interpParam);
    std::uint8_t* region680 = reinterpret_cast<std::uint8_t*>(&paramMgrObj->curParam);
    std::uint8_t* const gameCamera = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(targetWork));

    std::int32_t newMode = 0;

    findMaxCameraWeight(&paramMgrObj->curBaseModeCondition,  // a0 = out1
                        &newMode,                            // a1 = out2 (sp)
                        camTarget                            // a2 = arrayDesc
    );

    std::int32_t prevMode = paramMgrObj->curParam.baseModeManager;

    checkCameraCutoutTransition(deltaTime,                                   // f12
                                reinterpret_cast<std::uintptr_t>(paramMgr),  // a0 = state
                                static_cast<std::uint32_t>(prevMode),        // a1 = targetA
                                static_cast<std::uint32_t>(newMode),         // a2 = targetB
                                reinterpret_cast<std::uintptr_t>(gameCam),   // a3 = manager
                                targetWork                                   // t0 = param
    );

    std::uint8_t* blendSrc = region680;

    if (newMode != prevMode) {
        camera::copyCameraBlendStruct(region16, regionCF0);

        paramMgrObj->baseModeManagerUpdate = 1;
        paramMgrObj->curParam.baseModeManager = newMode;
    } else {
        paramMgrObj->baseModeManagerUpdate = 0;
    }

    ::gamecore::camera::cameraBlendOrchestrator(
        region680, reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(newMode))),
        camTarget, gameCamera);

    std::int32_t isResetOrLws =
        ::is_reset_or_lws_movie_or_cutout_game_camera(reinterpret_cast<char*>(static_cast<std::uintptr_t>(targetWork)));

    if (isResetOrLws == 1) {
        float interpTime = get_interp_time_game_camera_param_manager(reinterpret_cast<const char*>(paramMgr));
        paramMgrObj->interpElapsed = interpTime;
    } else {
        std::int32_t modeFlag = paramMgrObj->baseModeManagerUpdate;
        if (modeFlag == 1) {
            paramMgrObj->interpElapsed = 0.0f;
        } else {
            float accumTime = paramMgrObj->interpElapsed;
            accumTime += deltaTime;
            paramMgrObj->interpElapsed = accumTime;
        }
    }

    float ratio = get_interp_ratio_game_camera_param_manager(reinterpret_cast<const char*>(paramMgr));
    float oneMinusRatio = 1.0f - ratio;

    if (paramMgrObj->interpFromParam.baseModeManager != 0) {
        blendSrc = region16;
    }

    camera::copyCameraBlendStruct(regionCF0, region680);

    std::int32_t blendMode = compareCameraParamRegions(region680, blendSrc);

    ::gamecore::camera::copyRegionsDispatch(regionCF0,      // a0 = dest
                                            blendSrc,       // a1 = srcA
                                            region680,      // a2 = srcB
                                            blendMode,      // a3 = mode
                                            gameCamera,     // t0
                                            oneMinusRatio,  // f12 = weightA
                                            ratio           // f13 = weightB
    );

    callObjectFromPackedRef(paramMgr);

    release_resource(camTarget);
}

// Exact port of get_debug_camera_dist_to_look_at_pointer (RETAIL GAMECORE 0x401E52B8)
// UPGRADED: mods -- get_debug_camera_dist_to_look_at_pointer is hookable
inline float* get_debug_camera_dist_to_look_at_pointer() {
    AOM_MOD_HOOK(get_debug_camera_dist_to_look_at_pointer);
    return &debugCameraDistToLookAt();  // lui 0x4023 + -0x1C48
}

inline int32_t
check_camera_position_float_by_collision(float posX, float posY,         // f12, f13: position coordinates
                                         uint8_t* outResult,             // a0: output buffer (16 bytes)
                                         uint8_t* optionalDynamicsPtr,   // a1: optional dynamics (can be null)
                                         uint8_t* collisionFinderState,  // a2: collision finder state
                                         const uint8_t* basisInputVec,   // a3: input/basis vector
                                         const char* cameraman,          // t0: cameraman pointer
                                         void* optionalObjPtr,  // t1: optional object (can be null); PS2 stores it
                                                                // as a 32-bit `sw`, widened here to match the
                                                                // sibling camera_collision_check_direct's
                                                                // exceptionObj slot (rule 4a: pointer at the host
                                                                // boundary, same PS2 cell either way).
                                         int32_t useCurrentTarget) {  // t2: flag to add current target (checked == 1)

    // 0x401B8660 `jal 0x401c5368` -- GAMECORE-local get_camera_move_collision_group(t0).
    int32_t collisionGroup = get_camera_move_collision_group(cameraman);

    // 0x401B8668 `addiu s0,sp,80` -- the CollisionObjectJudgeCallbackData block, zeroed by the
    // constructor at 0x401B8678.  The append sites index it as sp+84+count*4 = &block[1+count].
    alignas(16) uint32_t callbackData[8];

    // 0x401B8674 `swc1 f20,64(sp)` / 0x401B867C `swc1 f21,68(sp)` -- the radius pair at sp+64,
    // stored BEFORE the constructor call and later handed to the finder as its t3 userData.
    float positionData[2];  // sp+64 (sp+0x40)
    positionData[0] = posX;
    positionData[1] = posY;

    // 0x401B8678 `jal 0x400a3228` -> MANAGER 0x402A3228
    ::manager::ConstructorCollisionObjectJudgeCallbackData(callbackData);

    // 401b8680-86a4: add optional object to array if provided
    if (optionalObjPtr != nullptr) {
        int count = static_cast<int>(callbackData[0]);
        callbackData[count + 1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(optionalObjPtr));
        callbackData[0] = static_cast<uint32_t>(count + 1);
    }

    // 401b86a8-86dc: if useCurrentTarget == 1, get current target and add to array
    if (useCurrentTarget == 1) {
        int32_t currentTarget = ::get_cur_camera_target(cameraman);
        if (currentTarget != 0) {
            int count = static_cast<int>(callbackData[0]);
            callbackData[count + 1] = static_cast<uint32_t>(currentTarget);
            callbackData[0] = static_cast<uint32_t>(count + 1);
        }
    }

    float clampedDistance = get_camera_collision_data_base_filter_radius(0x1.999998p-4f, posX, posY);

    // 401b86f8-8728: GetCollisionDBCallBack setup and call.
    ::manager::GetCollisionDBCallBack(
        reinterpret_cast<uint32_t*>(collisionFinderState),  // a0
        static_cast<uint32_t>(collisionGroup),              // a1
        reinterpret_cast<const float*>(basisInputVec),      // a2
        reinterpret_cast<const float*>(basisInputVec),      // a3
        clampedDistance,                                    // f12 (a plain float)
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::
                CollisionObjectJudgeCallbackExceptPluralObj),  // t0 CollisionObjectJudgeCallbackExceptPluralObj
        0u,                                                    // t1
        0u,                                                    // t2
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::
                CollisionPlaneJudgeCallbackCameraMove),  // t3 CollisionPlaneJudgeCallbackCameraMove
        callbackData);                                   // sp[0]

    alignas(16) uint8_t localResultBuffer[48];  // sp+16

    int32_t collisionFound = ::manager::ClipCollisionFinderWithVariableKeepCB(
        reinterpret_cast<uint64_t*>(localResultBuffer),    // a0: outRayState
        const_cast<uint8_t*>(basisInputVec),               // a1: basis
        reinterpret_cast<const uint64_t*>(basisInputVec),  // a2: rayHead
        reinterpret_cast<int32_t*>(collisionFinderState),  // a3: collArray
        reinterpret_cast<float (*)(int32_t, uint64_t)>(    // t0: distanceFn = 0x401B8AC8
            &get_boss_param_conditional),
        nullptr,                                    // t1: filterCB = 0
        nullptr,                                    // t2: postCB = 0
        reinterpret_cast<uint64_t>(positionData));  // t3: userData

    // 401b8754-8784: check result and write output
    if (collisionFound == 1) {
        // 401b8760-8768: copy local result to output (128-bit quadword)
        std::memcpy(outResult, localResultBuffer, 16);

        // 401b8764-8774: if optionalDynamicsPtr provided, copy dynamics
        if (optionalDynamicsPtr != nullptr) {
            ::manager::CopyCollisionDynamics(reinterpret_cast<int32_t*>(optionalDynamicsPtr),
                                             reinterpret_cast<const int64_t*>(localResultBuffer));
        }
        return 1;
    } else {
        // 401b8780-8784: copy input vector to output
        std::memcpy(outResult, basisInputVec, 16);
        return 0;
    }
}

}  // namespace gamecore
