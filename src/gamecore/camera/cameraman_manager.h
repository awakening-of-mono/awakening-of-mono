#pragma once

#include "game_camera_struct.h"
#include <cstdint>
#include <cstring>

#include "../../kernel/memory/ios_malloc.h"        // kernel::iosMallocAlign
#include "../../kernel/memory/ps2_memory.h"        // kernel::ps2mem::mallocAlign (1:1-model low-4GB arena)
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint / ::ZeroVector / ::ZUnitVector (KERNEL .rodata)
#include "../../kernel/kernel_decls.h"             // kernel::Partition

#include "game_camera_param_manager.h"
#include "cameraman_struct.h"
#include "../../manager/camera/camera_obj_struct.h"
#include "../game_util/gameutil_position_filter.h"
#include "camera_control_block_struct.h"

// constructor_game_camera (0x401C6D68) -- the port is at global scope in game_camera.h.
inline void constructor_game_camera(int32_t* gameCam, void* scriptCtx);
inline void cameraEmptyEntry();                             // camera/camera_empty_entry.h
inline void reset_game_camera_standby_flag(char* gameCam);  // camera/game_camera.h

// NOTE: manager/game_util/interp_cntrl.h is a body fragment, not a standalone header.
// Instead of including it, forward-declare the types and functions we need here.

namespace kernel {}
namespace manager {
int32_t create_camera_obj(int32_t partition, int32_t width, int32_t height, float viewAngle);  // create_camera_obj.h
void set_scissor_screen_size(int base, int index, int width, int height);                      // clip_screen.h
void update_clip_screen(void* clipObj);                                                        // clip_screen.h

// Forward declarations for double-spring interpolation functions (interp_cntrl.h / local.h)
void constructor_double_spring_interp_cntrl(float epsilon, float* ctrl);  // local.h:827, 0x402091D0
void set_param_double_spring_interp_common(float a, float b, float c, float d,
                                           float* params);  // interp_cntrl.h:188, 0x402091B8
struct DoubleSpringInterpCntrl;
struct DoubleSpringInterpCntrl3D;
inline float* reset_double_spring_interp_cntrl(DoubleSpringInterpCntrl* ctrl,
                                               float val);  // interp_cntrl.h:177, 0x40209238
inline void
constructor_double_spring_interp_cntrl3D(float threshold, float param2,
                                         DoubleSpringInterpCntrl3D& ctrl);  // interp_cntrl.h:270, 0x402092A0
}

namespace gamecore {

int gcCreateScriptObj(void* entry, void* parent, int stackSize, int workSize, int unused, int priority, void* ctx);

// The manager block is .bss (sect 11, base 0x4020FA00) + 0x1B7B0 = 0x4022B1B0: +0 main index,
// +4 count, +8 five 4-byte cameraman pointers.

// Exact port of reset_camera_vs_ofst_cntrl_param_segment_array (PREVIEW GAMECORE 0x401BABA0)
// UPGRADED: mods -- reset_camera_vs_ofst_cntrl_param_segment_array is hookable
inline void reset_camera_vs_ofst_cntrl_param_segment_array() {
    AOM_MOD_HOOK(reset_camera_vs_ofst_cntrl_param_segment_array);
    std::memset(reinterpret_cast<int32_t*>(&vsOfstSegments()), 0, 0x28);
}

// Exact port of constructor_camera_etc_condition (PREVIEW GAMECORE 0x401BA830).
// UPGRADED: mods -- constructor_camera_etc_condition is hookable
inline void constructor_camera_etc_condition(int32_t* camEtcCond) {
    AOM_MOD_HOOK(constructor_camera_etc_condition, camEtcCond);
    CameraEtcCondition* const p = reinterpret_cast<CameraEtcCondition*>(camEtcCond);

    p->offGround = 0;                              // 401baa7c
    p->leaveHit = 0;                               // 401baa80
    p->horseOnGround = 0;                          // 401baa88
    p->onBossCamColl = 0;                          // 401baa8c
    p->leavePosUsed = 0;                           // 401baa94
    std::memcpy(p->leaveHitPos, ::ZeroPoint, 16);  // 401baa9c (sq, delay slot of jr ra)

    p->postBossDeadPlayable = 0;  // 401ba848
}

// Exact port of constructor_game_camera_param_manager (RETAIL GAMECORE 0x401F2DC8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D4D68 -- 0x654-byte work blocks at +0x10/+0x664/+0xCB8; the mode condition at +0x130C
// UPGRADED: mods -- constructor_game_camera_param_manager is hookable
inline void constructor_game_camera_param_manager(int32_t* paramMgr) {
    AOM_MOD_HOOK(constructor_game_camera_param_manager, paramMgr);
    ::gamecore::GameCameraParamManager* const p = reinterpret_cast<::gamecore::GameCameraParamManager*>(paramMgr);

    p->baseModeManagerUpdate = 0;
    p->interpElapsed = 0.0f;
    p->cameraCutoutFlag = 0;
    p->cutoutTimer = 0.0f;
    ::init_camera_work_struct(reinterpret_cast<uint32_t*>(&p->interpFromParam));
    ::init_camera_work_struct(reinterpret_cast<uint32_t*>(&p->curParam));
    ::init_camera_work_struct(reinterpret_cast<uint32_t*>(&p->interpParam));
    p->curBaseModeCondition = 0;
}

// Exact port of constructor_camera_pause_rise (PREVIEW GAMECORE 0x401BB300).
// UPGRADED: mods -- constructor_camera_pause_rise is hookable
inline void constructor_camera_pause_rise(int32_t* pauseRise) {
    AOM_MOD_HOOK(constructor_camera_pause_rise, pauseRise);
    char* p = reinterpret_cast<char*>(pauseRise);

    *reinterpret_cast<int32_t*>(p + 0x00) = 0;    // 401bb300
    *reinterpret_cast<int32_t*>(p + 0x04) = 0;    // 401bb308
    std::memcpy(p + 0x10, ::ZeroPoint, 16);       // 401bb32c
    std::memcpy(p + 0x20, ::ZeroPoint, 16);       // 401bb334
    *reinterpret_cast<float*>(p + 0x48) = 45.0f;  // 401bb33c (0x42340000)
    std::memcpy(p + 0x30, ::ZeroVector, 16);      // 401bb340
    *reinterpret_cast<float*>(p + 0x40) = 4.5f;   // 401bb344 (0x40900000)
    *reinterpret_cast<float*>(p + 0x44) = 4.5f;   // 401bb34c (delay slot)
}

// Exact port of clearGameCameraPtr (PREVIEW GAMECORE 0x401CE3C8)
// Name invented: not in the binary
// UPGRADED: mods -- clearGameCameraPtr is hookable
inline void clearGameCameraPtr(int32_t* p) {
    AOM_MOD_HOOK(clearGameCameraPtr, p);
    *p = 0;
}

// Exact port of linkGameCameraSubControllers (RETAIL GAMECORE 0x401EC738)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401CE6D8 -- the retail work-block records and game camera links
inline void linkGameCameraSubControllers(int32_t gameCam, int32_t work) {
    ::gamecore::GameCamera* const gc = ::kernel::ps2mem::ps2ptr<::gamecore::GameCamera>(static_cast<uint32_t>(gameCam));
    gc->ctrl3120.modeParam = static_cast<uint32_t>(work + 0x5C8);
    gc->controlBlock.commonParam.addr = static_cast<uint32_t>(work + 0x04C);
    gc->ctrl2C44.modeParam = static_cast<uint32_t>(work + 0x1E0);
    gc->ctrl2D20.modeParam = static_cast<uint32_t>(work + 0x2AC);
    gc->ctrl2DE0.modeParam = static_cast<uint32_t>(work + 0x330);
    gc->ctrl2ED0.modeParam = static_cast<uint32_t>(work + 0x400);
    gc->ctrl2FF0.modeParam = static_cast<uint32_t>(work + 0x4E4);
}

// Forward declarations for callees, namespace-scope (not block-scope, per the MSVC COMDAT rule).
// Six callees are defined at ::global scope (their fragments open no namespace), so they are
// declared there and called ::-qualified; the rest are gamecore:: on both sides.
}  // namespace gamecore
inline void constructor_camera_target_lost_angle(int32_t* lostAngle);                        // 0x401BD4A8
inline void constructor_camera_target_approach(char* targetApproach);                        // 0x401BCE00
inline void constructor_camera_default_angle(::gamecore::CameraDefaultAngle* defaultAngle);  // 0x401B8E90
inline void constructor_camera_dist_to_look_at(::gamecore::CameraDistToLookAt* distLookAt);  // 0x401BA278
inline void init_camera_place_status(int32_t* placeStatus);                                  // 0x401BB988
inline void abortIfMemcpyFails(void* finder, uint32_t partition);                            // 0x401CF4F8
namespace gamecore {
void constructor_camera_view_angle_cntrl(::gamecore::CameraViewAngleCntrl* viewAngleCntrl);  // 0x401C4E78
void CAM_constructor_target(uint32_t* targetWords, ::kernel::Partition partition);           // 0x401C2408
void CAM_constructor_target_visibility(::gamecore::CameraTargetVisibility* visibility);      // 0x401C27F8
void CAM_constructor_look_at_spring(::gamecore::CameraLookAtSpring* lookAtSpring);           // 0x401C3178
void CAM_constructor_base_look_at(int32_t* work);                                            // 0x401C30C8
void CAM_reset_target_offset(::gamecore::CameraTargetOffset* work);                          // 0x401C2988
void CAM_constructor_follow_rot(::gamecore::CameraFollowRot* work);                          // 0x401C0D00
void CAM_reset_view_cut_avoid_cntrl(int32_t* viewCutCntrl, int32_t initMode);                // 0x401C2C90
void CAM_reset_obstacle_avoid_cntrl(int32_t* obstacleAvoidCntrl);                            // 0x401C2FE8
void constructor_camera_collision_data(::gamecore::CameraCollisionData* colData);            // 0x401B89D8
void init_camera_warp_work(::gamecore::CameraControlBlock* cameraWork);                      // 0x401CF520
inline void constructor_camera_final_update(int32_t* work);  // RETAIL 0x401D8CF0, camera_aim_control.h

// Exact port of constructor_game_camera_cntrl_block (RETAIL GAMECORE 0x401E6BE0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C82A0 -- the retail control block (0x18D0 bytes), with constructor_camera_final_update at +0x1760
// UPGRADED: mods -- constructor_game_camera_cntrl_block is hookable
inline void constructor_game_camera_cntrl_block(::gamecore::CameraControlBlock* self, ::kernel::Partition scriptCtx) {
    AOM_MOD_HOOK(constructor_game_camera_cntrl_block, self, scriptCtx);
    constexpr float F_ZERO = 0.0f;
    constexpr float F_ONE = 1.0f;
    constexpr float F_EPSILON = 9.999999747e-05f;  // 0x38D1B717
    constexpr float F_4_5 = 4.5f;                  // 0x40900000

    ::gamecore::CameraControlBlock* const blk = self;

    blk->interestAllowed = 1;
    blk->manualAllowed = 1;
    blk->pitchInput = F_ZERO;
    blk->yawInput = F_ZERO;
    blk->commonParam.addr = 0;
    ::constructor_game_camera_mode_local_parameter(reinterpret_cast<int32_t*>(blk->modeLocalParam));

    // Five identical blocks: ZeroPoint, ZeroPoint, ZUnitVector, 0.0f, 0.0f, 4.5f.
    for (int i = 0; i < 5; i++) {
        ::gamecore::CameraData& block = blk->camData[i];
        std::memcpy(block.position, ::ZeroPoint, 16);
        std::memcpy(block.lookAt, ::ZeroPoint, 16);
        std::memcpy(block.direction, ::ZUnitVector, 16);
        block.yaw = F_ZERO;
        block.pitch = F_ZERO;
        block.distance = F_4_5;
    }

    blk->lookAtXZDist = F_ONE;
    ::manager::constructor_double_spring_interp_cntrl(F_EPSILON, reinterpret_cast<float*>(&blk->rollSpring));

    blk->roll = F_ZERO;
    constructor_camera_view_angle_cntrl(&blk->viewAngleCntrl);

    ::manager::constructor_double_spring_interp_cntrl(F_EPSILON, reinterpret_cast<float*>(&blk->timeScaleRatioSpring));
    ::manager::reset_double_spring_interp_cntrl(&blk->timeScaleRatioSpring, F_ONE);

    blk->modeTime = F_ZERO;
    blk->modeEnterPitchSpeed = F_ZERO;
    blk->modeEnterYawSpeed = F_ZERO;
    blk->pitchSpeed = F_ZERO;
    blk->yawSpeed = F_ZERO;

    CAM_constructor_target(reinterpret_cast<uint32_t*>(&blk->camTarget), scriptCtx);
    CAM_constructor_target_visibility(&blk->targetVisibility);
    ::constructor_camera_target_lost_angle(reinterpret_cast<int32_t*>(&blk->targetLostAngle));
    ::constructor_camera_target_approach(reinterpret_cast<char*>(blk->targetApproach));
    ::constructor_camera_default_angle(&blk->defaultAngle);

    std::memcpy(blk->defaultDir, ::ZUnitVector, 16);
    blk->defaultPitch = F_ZERO;
    blk->defaultYaw = F_ZERO;
    blk->pitchMoving = 0;
    blk->yawMoving = 0;

    CAM_constructor_look_at_spring(&blk->lookAtSpring);
    CAM_constructor_base_look_at(reinterpret_cast<int32_t*>(&blk->baseLookAt));

    blk->smoothLookAtDist = F_ONE;
    std::memcpy(blk->smoothLookAt, ::ZeroPoint, 16);
    CAM_reset_target_offset(&blk->targetOffset);

    ::constructor_camera_dist_to_look_at(&blk->distToLookAt);
    ::init_camera_place_status(reinterpret_cast<int32_t*>(&blk->placeStatus));
    ::GAMEUTIL_constructor_col_plane_info(reinterpret_cast<char*>(blk->colPlaneInfo));
    CAM_constructor_follow_rot(&blk->followRot);
    CAM_reset_view_cut_avoid_cntrl(reinterpret_cast<int32_t*>(blk->viewCutAvoidCntrl), 1);
    CAM_reset_obstacle_avoid_cntrl(reinterpret_cast<int32_t*>(&blk->obstacleAvoidCntrl));

    constructor_camera_final_update(reinterpret_cast<int32_t*>(blk->finalUpdate));

    constructor_camera_collision_data(&blk->collisionData);

    ::abortIfMemcpyFails(reinterpret_cast<char*>(blk->collisionFinder1800), static_cast<uint32_t>(scriptCtx));
    ::abortIfMemcpyFails(reinterpret_cast<char*>(blk->collisionFinder1814), static_cast<uint32_t>(scriptCtx));

    blk->timer = F_ZERO;
    blk->collisionStuckCount = 0;

    init_camera_warp_work(self);

    std::memcpy(blk->unused_1880, ::ZeroVector, 16);
    std::memcpy(blk->unused_1890, ::ZeroPoint, 16);
    std::memcpy(blk->unused_18A0, ::ZeroVector, 16);
    std::memcpy(blk->unused_18B0, ::ZeroPoint, 16);
    blk->aimRegionHoldTime = F_ZERO;
    blk->yawPitchGettable = 0;
    blk->aimRegionHeld = 0;
}

// Exact port of create_cameraman (RETAIL GAMECORE 0x401E37C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401C50E8 -- the cameraman is 0x3810 bytes; timer/WV matrix 0x10 lower
// UPGRADED: mods -- create_cameraman is hookable
inline void* create_cameraman(float viewAngle, int32_t scriptSize, int32_t timeScale, int32_t p4, int32_t p5,
                              int32_t p6, void* p7, void* p8) {
    AOM_MOD_HOOK(create_cameraman, viewAngle, scriptSize, timeScale, p4, p5, p6, p7, p8);
    void* cameraman = ::kernel::iosMallocAlign(scriptSize, sizeof(::gamecore::Cameraman), 0x10);
    ::gamecore::Cameraman* const cameramanObj = reinterpret_cast<::gamecore::Cameraman*>(cameraman);
    if (!cameraman)
        return nullptr;
    int32_t* camPtr = static_cast<int32_t*>(cameraman);
    ::gamecore::Cameraman* const camObj = cameramanObj;

    int32_t screenW = static_cast<int32_t>(reinterpret_cast<uintptr_t>(p7));
    int32_t screenH = static_cast<int32_t>(reinterpret_cast<uintptr_t>(p8));
    int32_t cameraObj = ::manager::create_camera_obj(scriptSize, screenW, screenH, viewAngle);
    camObj->cameraObj = cameraObj;

    camObj->targetGroup = timeScale;
    camObj->moveCollisionGroup = p4;
    camObj->visibleCollisionGroup = p5;
    camObj->playerCollisionGroup = p6;
    camObj->cameraMode = 0;
    camObj->prevCameraTarget = 0;
    camObj->curCameraTarget = 0;

    ::constructor_game_camera(&camPtr[8], reinterpret_cast<void*>(static_cast<uintptr_t>(scriptSize)));

    camObj->timer = 0.0f;
    camObj->targetNameDispTime = 0.0f;
    {  // iosUnitMatrix(cameraman + wv_matrix) -- 4x4 identity
        float* m = camObj->wvMatrix;
        std::memset(m, 0, 64);
        m[0] = 1.0f;
        m[5] = 1.0f;
        m[10] = 1.0f;
        m[15] = 1.0f;
    }
    return cameraman;
}

// GAMECORE .bss, no symbol: [0] main cameraman index, [1] count, [2..6] cameraman slots.
static constexpr std::uintptr_t kCameramanManagerAddr = cell::gamecore::cameramanManagerAddr;

// Exact port of init_cameraman_manager (RETAIL GAMECORE 0x401E3E30)
// UPGRADED: mods -- init_cameraman_manager is hookable
inline void init_cameraman_manager() {
    AOM_MOD_HOOK(init_cameraman_manager);
    int32_t* const mgr = reinterpret_cast<int32_t*>(kCameramanManagerAddr);
    mgr[1] = 0;
    mgr[0] = -1;
    for (int i = 4; i >= 0; i--)
        mgr[2 + i] = 0;
    ::manager::init_camera_lws_animation_manager();
    ::manager::init_camera_region_manager();
    // The camera context lives in the manager block at +0x20 (0x6A0 bytes).
    uint32_t* const ctx = reinterpret_cast<uint32_t*>(mgr + 8);
    ::manager::constructor_camera_context(ctx);
    // Not yet bound: push_camera_context(ctx) -- the host renderer reads context slot 0, not the current one.
    reset_camera_vs_ofst_cntrl_param_segment_array();
}

// Exact port of employ_cameraman (PREVIEW GAMECORE 0x401C5958)
// UPGRADED: mods -- employ_cameraman is hookable
inline int32_t employ_cameraman(void* cameraman) {
    AOM_MOD_HOOK(employ_cameraman, cameraman);
    int32_t* const mgr = reinterpret_cast<int32_t*>(kCameramanManagerAddr);
    for (int32_t i = 0; i < 5; i++) {
        if (mgr[2 + i] == 0) {
            mgr[2 + i] = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(cameraman));  // 401c5974
            mgr[1]++;                                                                        // 401c5988
            return i;
        }
    }
    return -1;
}
// Exact port of change_main_cameraman (RETAIL GAMECORE 0x401E40A8)
// UPGRADED: mods -- change_main_cameraman is hookable
inline void change_main_cameraman(int32_t cameramanIndex) {
    AOM_MOD_HOOK(change_main_cameraman, cameramanIndex);
    ::cameraEmptyEntry();
    *reinterpret_cast<int32_t*>(kCameramanManagerAddr) = cameramanIndex;
}

// Exact port of get_main_cameraman (PREVIEW GAMECORE 0x401C5898)
// UPGRADED: mods -- get_main_cameraman is hookable
inline void* get_main_cameraman() {
    AOM_MOD_HOOK(get_main_cameraman);
    const int32_t* const mgr = reinterpret_cast<const int32_t*>(kCameramanManagerAddr);
    return reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(mgr[2 + mgr[0]])));  // 401c58a0..401c58b0
}

// Exact port of get_main_cameraman_camera_obj (PREVIEW GAMECORE 0x401C58B8):
// UPGRADED: mods -- get_main_cameraman_camera_obj is hookable
inline void* get_main_cameraman_camera_obj() {
    AOM_MOD_HOOK(get_main_cameraman_camera_obj);
    const int32_t* const mgr = reinterpret_cast<const int32_t*>(kCameramanManagerAddr);
    const std::uint32_t cm = static_cast<std::uint32_t>(mgr[2 + mgr[0]]);  // 401c58d8
    return reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(*::kernel::ps2mem::ps2ptr<std::uint32_t>(cm)));  // 401c5298
}

// Exact port of ResetCamFinalizer (RETAIL GAMECORE 0x401109E8)
// UPGRADED: mods -- ResetCamFinalizer is hookable
inline void ResetCamFinalizer() {
    AOM_MOD_HOOK(ResetCamFinalizer);
    const std::uint32_t cm = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(get_main_cameraman()));
    const std::uint32_t gameCam = cm + 0x20;  // get_game_camera
    ::reset_game_camera_standby_flag(::kernel::ps2mem::ps2ptr<char>(gameCam));
}

// Exact port of initCameraSystemAndManager (RETAIL GAMECORE 0x4010A900)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40109E68 -- draw-screen size, a 0x3000 stack, scissor sizes from 0x4022C870/74
// UPGRADED: mods -- initCameraSystemAndManager is hookable
inline void initCameraSystemAndManager(int32_t priority) {
    AOM_MOD_HOOK(initCameraSystemAndManager, priority);
    void* w = reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::getDrawScreenWidth()));
    void* h = reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::getDrawScreenHeight()));
    // a1 = gcGlobalVar+0x274; a2/a3 are a1-72 and a1-68, and t0 is a copy of a3.
    void* cm = create_cameraman(
        45.0f, ::kernel::rootPtn,
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraTargetGroup)),
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraMoveColiGroup)),
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)),
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->worldColiGroup)), w, h);
    gcCreateScriptObj(
        ::kernel::ps2mem::ps2ptr<void>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::gameLoopCameraManager)),
        nullptr, ::kernel::rootPtn, 0x3000, 0, static_cast<int>(priority),
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strCameramanManagerTask)));
    init_cameraman_manager();
    void* camObj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(*reinterpret_cast<const std::uint32_t*>(cm)));  // get_camera_obj(cm), a 4-byte cell
    // get_clip_screen(o) = *(int32_t*)(o + 0x250)
    int32_t clip = static_cast<int32_t>(static_cast<::manager::CameraObj*>(camObj)->clipScreen);
    const int32_t scissor0 = ::cullingScreenSize();
    ::manager::set_scissor_screen_size(clip, 0, scissor0, scissor0);
    const int32_t scissor1 = ::scissoringScreenSize();
    ::manager::set_scissor_screen_size(clip, 1, scissor1, scissor1);
    ::manager::update_clip_screen(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(clip))));
    int32_t idx = employ_cameraman(cm);
    change_main_cameraman(idx);
}

}  // namespace gamecore

inline int32_t get_cur_camera_target(const char* cameraman) {
    return reinterpret_cast<const ::gamecore::Cameraman*>(cameraman)->curCameraTarget;
}

inline bool is_camera_target_change(const char* cameramanRaw) {
    const ::gamecore::Cameraman* const cameraman = reinterpret_cast<const ::gamecore::Cameraman*>(cameramanRaw);
    int32_t curTarget = cameraman->curCameraTarget;
    int32_t prevTarget = cameraman->prevCameraTarget;
    return curTarget != prevTarget;
}
