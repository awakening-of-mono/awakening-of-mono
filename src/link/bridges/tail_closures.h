#include "../../gamecore/player/weapon/scr_setup_weapon_player.h"
#include "../../gamecore/player/scr_player_motion.h"
#include "../../gamecore/player/script_layout_obj_init.h"

#include "../../manager/animation/exec_motion_sync_anim.h"  // LANE 1 leaf (compile-verified, dormant)
#include "../../manager/animation/lws_draw_group_link.h"    // LANE 3 leaf (gsDrawVol 11-arg, isysAddGroup 4-void*)

namespace manager {

inline void isysAddGroupWithLinkParam(void* obj, void* groupKey, void* linkParam, void* caller) {
    ::kernel::isysAddGroupWithLinkParam(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
                                        static_cast<int32_t>(reinterpret_cast<uintptr_t>(groupKey)),
                                        static_cast<int>(reinterpret_cast<uintptr_t>(linkParam)),
                                        static_cast<int32_t>(reinterpret_cast<uintptr_t>(caller)));
}

}  // namespace manager

#include "../../manager/animation/exec_object_animation.h"  // LANE 1 ExecObjectAnimation (4-arg)
#include <cstdint>

#include <cstdint>
#include "../../manager/geometry/layout_user_clip_func.h"
#include "../../gamecore/player/player_lws_setup.h"        // WIRED: _SCRSetupLWSWithTargetNodeParent (via LANE B)
#include "../../gamecore/player/player_end_hoist_sword.h"  // WIRED: gauge publishers + CancelSwordEffect
#include "../../gamecore/player/player_clear_lws.h"        // WIRED: clearLWSAndSetupWeapon
#include "../../manager/collision/clip_collision_db_stage_out.h"     // WIRED: _CalcCollisionMultiDepSurfBoundary
#include "../../manager/collision/clip_collision_direct_callback.h"  // manager::ClipCollisionDirectCallBack

#include "../../manager/motion/get_motion_frame_direct_resource.h"  // (1) extern "C" leaf
#include "../../gamecore/player/scr_start_lws.h"                    // (2..8) 2nd-ring sig/scope binds
#include "../../manager/animation/get_animation_class_current_info.h"
#include "charactrl_wire_adapters.h"                    // processCharaCtrlMailAndMotion wire layer-1 adapters
#include "../../manager/animation/motion_slot_find.h"   // findMotionSlotByKind (RE leaf)
#include "../../manager/animation/motion_setup_slot.h"  // setupCrossfadeAnimSlot + setupSingleAnimSlot (RE leaves)
#include "../../manager/motion/motion_frame_limit_calibration.h"  // group-(a) forward bridges
#include "gamecore_forwarders.h"
#include "../../gamecore/boot/game_pause.h"
#include "../../gamecore/script/scr_malloc_align.h"
#include "../../gamecore/ui/cancel_caption_sub_thread_all.h"

#include "../../gamecore/demo/camera_lws_animation.h"
namespace gamecore {
extern uint32_t* g_stageDataBase;
}  // link_globals.cpp (= &SH_StageDataDEFAULT)
namespace gamecore {
extern int32_t g_op1PlayerOrientRec;
extern int32_t g_op1HorseOrientRec;
extern int32_t g_op1GirlBOrientRec;
extern int32_t g_op1BirdBOrientRec;
extern int32_t g_op1LeafOrientRec;
}  // link_globals.cpp (FIX 1 / SEED-FIX)
// The host cells of the GAMECORE runtime-linked DATA imports the stage-3/5 demo bodies read
// (link_globals.cpp): each holds the word at its export.
namespace gamecore {
extern uint32_t& g_demoStarterOp1;
extern uint32_t& g_demoStarterTitle;
extern uint32_t GameObject_BIRD_B_DEMO;
extern uint32_t GameObject_GIRL_B;
extern uint32_t GameObject_OP1_LEAF;
extern uint32_t SDemoStationedMotOriData_OPDEMO1_CAMERA;
extern uint32_t SDemoStationedMotOriData_OPDEMO1_LWS;
extern uint32_t SDemoStationedMotOriData_OPDEMO1_PLAYER;
extern uint32_t SDemoStationedMotOriData_OPDEMO1_HORSE;
extern uint32_t SDemoStationedMotOriData_OPDEMO1_GIRL_B;
extern uint32_t SDemoStationedMotOriData_OPDEMO1_BIRD_B;
extern uint32_t SDemoStationedMotOriData_OPDEMO1_LEAF;
extern uint32_t SDemoStationedMotOriData_TITLEDEMO_CAMERA;
extern uint32_t SDemoStationedMotOriData_TITLEDEMO_PLAYER;
extern uint32_t SDemoStationedMotOriData_TITLEDEMO_HORSE;
extern uint32_t SDemoStationedMotOriData_TITLEDEMO_LWS;
extern uint32_t g_demoStarterOp2;
extern uint32_t GameObject_GIRL;
extern uint32_t GameObject_GIRL_CLOTH;
extern uint32_t GameObject_SMOKE_MAN;
extern uint32_t GameObject_SMOKE_MAN_B;
extern uint32_t GameObject_SMOKE_MAN_C;
extern uint32_t GameObject_SMOKE_MAN_D;
extern uint32_t GameObject_SMOKE_MAN_E;
extern uint32_t StageLayout_HOME_STOP_LWS;
extern uint32_t StageLayout_HOME_EFF_LWS;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_CAMERA;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_PLAYER;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_HORSE;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_GIRL;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_GIRL_B;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_GIRL_CLOTH;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_A;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_B;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_C;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_D;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_E;
extern uint32_t SDemoStationedMotOriData_OPDEMO2_LWS;
}  // namespace gamecore
// XFF-link plumbing (rule 4(b)): the program-module half of isysResolveAllProgramModule
// (KERNEL 0x40009B78), which sheetMgrResolve(1) tail-jumps to after every segment-index load
// (0x402D6504).  GAMECORE is statically linked on the host except for its DATA imports of disc
// module exports; each such cell takes the word at its export once the export is registered,
// and keeps its value while it is not.
namespace manager {
extern std::uint32_t MotRootDyn_FREEFALL, MotRootDyn_FREEFALL_FORCESTOP, MotRootDyn_DIRECTPLAY, MotRootDyn_XZ,
    MotRootDyn_XZFIT, MotRootDyn_FALL_WITH_MOTION, MotRootDyn_EDGEPOINT, MotRootDyn_PARENTPOINTXZFIT, MotRootDyn_EDGEXZ,
    MotRootDyn_CHAINHANG, MotRootDyn_CHARNODE_PARENT, MotRootDyn_PENDULUM, MotRootDyn_SWIM, MotRootDyn_MODECHANGE,
    MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB, MotRootDyn_NOROOTDYNAMICS_VEL, MotRootDyn_NOROOTDYNAMICS_POS_FREE,
    MotRootDyn_AFTERADD, MotRootDyn_AFTERPOSADD, MotRootDyn_AFTERPOSADD_NOSKEL, MotRootDyn_AFTERPOSADD_NOSKEL_STEMONLY;
}  // namespace manager
extern "C" {  // collisionSubtaskDispatch's MotOriKind_* dispatch markers (link_globals.cpp)
extern uint32_t MotOriKind_TURN;
extern uint32_t MotOriKind_GLOBAL_XP;
extern uint32_t MotOriKind_GLOBAL_XM;
extern uint32_t MotOriKind_GLOBAL_ZP;
extern uint32_t MotOriKind_GLOBAL_ZM;
extern uint32_t MotOriKind_SLOPEHEAD_TURN;
extern uint32_t MotOriKind_WINDDIR;
extern uint32_t MotOriKind_WINDINVDIR;
extern uint32_t MotOriKind_WINDINVDIR_NATIVESPEED;
extern uint32_t MotOriKind_ADD_ROOTPOS_OFFSET;
extern uint32_t MotOriKind_SLOPETAIL_TURN;
extern uint32_t MotOriKind_RADICON_TURN;
extern uint32_t MotOriKind_FORCE_RADICON_MAXLEFTTURN;
extern uint32_t MotOriKind_FORCE_RADICON_MAXRIGHTTURN;
extern uint32_t MotOriKind_RADICON_TURN_INVERSE;
extern uint32_t MotOriKind_MOTPLAYSPEEDUP;
extern uint32_t MotOriKind_MOTPLAYSPEEDDOWN;
extern uint32_t MotOriKind_MOTPLAYSPEEDDOWN2;
extern uint32_t MotOriKind_AIRRESIST_MOVE;
extern uint32_t MotOriKind_SLIP;
extern uint32_t MotOriKind_NOCLIMBABLESLIP;
extern uint32_t MotOriKind_CTRLCHANGE;
extern uint32_t MotOriKind_WALLAVOIDTURN;
extern uint32_t MotOriKind_WALLATTACKTURN;
extern uint32_t MotOriKind_CURRENTOBJECTSELECTOR;
}
extern "C" void aomcc_isys_resolveProgramDataImports() {
    struct Import {
        const char* name;
        uint32_t* cell;
    };
    static const Import kImports[] = {
        {"MotRootDyn_FREEFALL", &::manager::MotRootDyn_FREEFALL},
        {"MotRootDyn_FREEFALL_FORCESTOP", &::manager::MotRootDyn_FREEFALL_FORCESTOP},
        {"MotRootDyn_DIRECTPLAY", &::manager::MotRootDyn_DIRECTPLAY},
        {"MotRootDyn_XZ", &::manager::MotRootDyn_XZ},
        {"MotRootDyn_XZFIT", &::manager::MotRootDyn_XZFIT},
        {"MotRootDyn_FALL_WITH_MOTION", &::manager::MotRootDyn_FALL_WITH_MOTION},
        {"MotRootDyn_EDGEPOINT", &::manager::MotRootDyn_EDGEPOINT},
        {"MotRootDyn_PARENTPOINTXZFIT", &::manager::MotRootDyn_PARENTPOINTXZFIT},
        {"MotRootDyn_EDGEXZ", &::manager::MotRootDyn_EDGEXZ},
        {"MotRootDyn_CHAINHANG", &::manager::MotRootDyn_CHAINHANG},
        {"MotRootDyn_CHARNODE_PARENT", &::manager::MotRootDyn_CHARNODE_PARENT},
        {"MotRootDyn_PENDULUM", &::manager::MotRootDyn_PENDULUM},
        {"MotRootDyn_SWIM", &::manager::MotRootDyn_SWIM},
        {"MotRootDyn_MODECHANGE", &::manager::MotRootDyn_MODECHANGE},
        {"MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB", &::manager::MotRootDyn_NOROOTDYNAMICS_VEL_XZSTAB},
        {"MotRootDyn_NOROOTDYNAMICS_VEL", &::manager::MotRootDyn_NOROOTDYNAMICS_VEL},
        {"MotRootDyn_NOROOTDYNAMICS_POS_FREE", &::manager::MotRootDyn_NOROOTDYNAMICS_POS_FREE},
        {"MotRootDyn_AFTERADD", &::manager::MotRootDyn_AFTERADD},
        {"MotRootDyn_AFTERPOSADD", &::manager::MotRootDyn_AFTERPOSADD},
        {"MotRootDyn_AFTERPOSADD_NOSKEL", &::manager::MotRootDyn_AFTERPOSADD_NOSKEL},
        {"MotRootDyn_AFTERPOSADD_NOSKEL_STEMONLY", &::manager::MotRootDyn_AFTERPOSADD_NOSKEL_STEMONLY},
        {"MotOriKind_TURN", &::MotOriKind_TURN},
        {"MotOriKind_GLOBAL_XP", &::MotOriKind_GLOBAL_XP},
        {"MotOriKind_GLOBAL_XM", &::MotOriKind_GLOBAL_XM},
        {"MotOriKind_GLOBAL_ZP", &::MotOriKind_GLOBAL_ZP},
        {"MotOriKind_GLOBAL_ZM", &::MotOriKind_GLOBAL_ZM},
        {"MotOriKind_SLOPEHEAD_TURN", &::MotOriKind_SLOPEHEAD_TURN},
        {"MotOriKind_WINDDIR", &::MotOriKind_WINDDIR},
        {"MotOriKind_WINDINVDIR", &::MotOriKind_WINDINVDIR},
        {"MotOriKind_WINDINVDIR_NATIVESPEED", &::MotOriKind_WINDINVDIR_NATIVESPEED},
        {"MotOriKind_ADD_ROOTPOS_OFFSET", &::MotOriKind_ADD_ROOTPOS_OFFSET},
        {"MotOriKind_SLOPETAIL_TURN", &::MotOriKind_SLOPETAIL_TURN},
        {"MotOriKind_RADICON_TURN", &::MotOriKind_RADICON_TURN},
        {"MotOriKind_FORCE_RADICON_MAXLEFTTURN", &::MotOriKind_FORCE_RADICON_MAXLEFTTURN},
        {"MotOriKind_FORCE_RADICON_MAXRIGHTTURN", &::MotOriKind_FORCE_RADICON_MAXRIGHTTURN},
        {"MotOriKind_RADICON_TURN_INVERSE", &::MotOriKind_RADICON_TURN_INVERSE},
        {"MotOriKind_MOTPLAYSPEEDUP", &::MotOriKind_MOTPLAYSPEEDUP},
        {"MotOriKind_MOTPLAYSPEEDDOWN", &::MotOriKind_MOTPLAYSPEEDDOWN},
        {"MotOriKind_MOTPLAYSPEEDDOWN2", &::MotOriKind_MOTPLAYSPEEDDOWN2},
        {"MotOriKind_AIRRESIST_MOVE", &::MotOriKind_AIRRESIST_MOVE},
        {"MotOriKind_SLIP", &::MotOriKind_SLIP},
        {"MotOriKind_NOCLIMBABLESLIP", &::MotOriKind_NOCLIMBABLESLIP},
        {"MotOriKind_CTRLCHANGE", &::MotOriKind_CTRLCHANGE},
        {"MotOriKind_WALLAVOIDTURN", &::MotOriKind_WALLAVOIDTURN},
        {"MotOriKind_WALLATTACKTURN", &::MotOriKind_WALLATTACKTURN},
        {"MotOriKind_CURRENTOBJECTSELECTOR", &::MotOriKind_CURRENTOBJECTSELECTOR},
        {"GameObject_DEMO_OP1_STARTER", &::gamecore::g_demoStarterOp1},
        {"GameObject_DEMO_TITLE_STARTER", &::gamecore::g_demoStarterTitle},
        {"GameObject_BIRD_B_DEMO", &::gamecore::GameObject_BIRD_B_DEMO},
        {"GameObject_GIRL_B", &::gamecore::GameObject_GIRL_B},
        {"GameObject_OP1_LEAF", &::gamecore::GameObject_OP1_LEAF},
        {"SDemoStationedMotOriData_OPDEMO1_CAMERA", &::gamecore::SDemoStationedMotOriData_OPDEMO1_CAMERA},
        {"SDemoStationedMotOriData_OPDEMO1_LWS", &::gamecore::SDemoStationedMotOriData_OPDEMO1_LWS},
        {"SDemoStationedMotOriData_OPDEMO1_PLAYER", &::gamecore::SDemoStationedMotOriData_OPDEMO1_PLAYER},
        {"SDemoStationedMotOriData_OPDEMO1_HORSE", &::gamecore::SDemoStationedMotOriData_OPDEMO1_HORSE},
        {"SDemoStationedMotOriData_OPDEMO1_GIRL_B", &::gamecore::SDemoStationedMotOriData_OPDEMO1_GIRL_B},
        {"SDemoStationedMotOriData_OPDEMO1_BIRD_B", &::gamecore::SDemoStationedMotOriData_OPDEMO1_BIRD_B},
        {"SDemoStationedMotOriData_OPDEMO1_LEAF", &::gamecore::SDemoStationedMotOriData_OPDEMO1_LEAF},
        {"SDemoStationedMotOriData_TITLEDEMO_CAMERA", &::gamecore::SDemoStationedMotOriData_TITLEDEMO_CAMERA},
        {"SDemoStationedMotOriData_TITLEDEMO_PLAYER", &::gamecore::SDemoStationedMotOriData_TITLEDEMO_PLAYER},
        {"SDemoStationedMotOriData_TITLEDEMO_HORSE", &::gamecore::SDemoStationedMotOriData_TITLEDEMO_HORSE},
        {"SDemoStationedMotOriData_TITLEDEMO_LWS", &::gamecore::SDemoStationedMotOriData_TITLEDEMO_LWS},
        {"GameObject_DEMO_OP2_STARTER", &::gamecore::g_demoStarterOp2},
        {"GameObject_GIRL", &::gamecore::GameObject_GIRL},
        {"GameObject_GIRL_CLOTH", &::gamecore::GameObject_GIRL_CLOTH},
        {"GameObject_SMOKE_MAN", &::gamecore::GameObject_SMOKE_MAN},
        {"GameObject_SMOKE_MAN_B", &::gamecore::GameObject_SMOKE_MAN_B},
        {"GameObject_SMOKE_MAN_C", &::gamecore::GameObject_SMOKE_MAN_C},
        {"GameObject_SMOKE_MAN_D", &::gamecore::GameObject_SMOKE_MAN_D},
        {"GameObject_SMOKE_MAN_E", &::gamecore::GameObject_SMOKE_MAN_E},
        {"StageLayout_HOME_STOP_LWS", &::gamecore::StageLayout_HOME_STOP_LWS},
        {"StageLayout_HOME_EFF_LWS", &::gamecore::StageLayout_HOME_EFF_LWS},
        {"SDemoStationedMotOriData_OPDEMO2_CAMERA", &::gamecore::SDemoStationedMotOriData_OPDEMO2_CAMERA},
        {"SDemoStationedMotOriData_OPDEMO2_PLAYER", &::gamecore::SDemoStationedMotOriData_OPDEMO2_PLAYER},
        {"SDemoStationedMotOriData_OPDEMO2_HORSE", &::gamecore::SDemoStationedMotOriData_OPDEMO2_HORSE},
        {"SDemoStationedMotOriData_OPDEMO2_GIRL", &::gamecore::SDemoStationedMotOriData_OPDEMO2_GIRL},
        {"SDemoStationedMotOriData_OPDEMO2_GIRL_B", &::gamecore::SDemoStationedMotOriData_OPDEMO2_GIRL_B},
        {"SDemoStationedMotOriData_OPDEMO2_GIRL_CLOTH", &::gamecore::SDemoStationedMotOriData_OPDEMO2_GIRL_CLOTH},
        {"SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_A", &::gamecore::SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_A},
        {"SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_B", &::gamecore::SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_B},
        {"SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_C", &::gamecore::SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_C},
        {"SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_D", &::gamecore::SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_D},
        {"SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_E", &::gamecore::SDemoStationedMotOriData_OPDEMO2_SMOKE_MAN_E},
        {"SDemoStationedMotOriData_OPDEMO2_LWS", &::gamecore::SDemoStationedMotOriData_OPDEMO2_LWS},
    };
    for (const Import& im : kImports) {
        int32_t addr = 0;
        if (::kernel::isysSearchSymbol(&addr, ::kernel::MakeStrHashValue(im.name)) == 0 || addr == 0)
            continue;
        *im.cell = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(addr));
    }
}
