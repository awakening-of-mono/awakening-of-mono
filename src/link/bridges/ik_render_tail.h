namespace gamecore {
inline void nico_playerIK_attention_head(uint64_t nicoObj);
inline void nico_playerIK_attention_chest(uint64_t nicoObj);
inline void nico_Meet2Main(uint32_t* work);
inline void nico_IK_recomputeAll(int* ikReq);
inline void nico_gazeHeadIK4(uint8_t* param);
extern "C" void pendulum_test(uint8_t* structPtr);
inline void nico_BeardNext(uint8_t* param1);                              // gamecore/animation/beard_ik.h
inline void nico_aimIK(uint8_t* ikParam);                                 // gamecore/animation/nico_aim_ik.h
inline int32_t nico_attackIK_waist(uint8_t* ikParam);                     // gamecore/animation/nico_attack_ik_waist.h
inline void nico_attackIK_optBone(uint8_t* ikParam);                      // gamecore/animation/ik_work_init.h
inline void nico_IK_legAddSubPosition(uint8_t* ikParam);                  // gamecore/animation/nico_ik_leg_set.h
inline void nico_player_colfit_HandEffector(uint32_t* effectorWork);      // gamecore/player/player_colfit_effectors.h
inline void nico_player_colfit_Shoulder(uint32_t* effectorWork);          // gamecore/player/player_colfit_effectors.h
inline void nico_player_edgecolfit_HandEffector(uint32_t* effectorWork);  // gamecore/player/player_colfit_effectors.h
inline void nico_player_edgecolfit_Shoulder(uint32_t* effectorWork);      // gamecore/player/player_colfit_effectors.h
inline void nico_calcTailGenealogicalNodeTail(uint8_t* params);           // gamecore/boss/worm/tail_genealogical_node.h
inline void nico_calcTailGenealogicalNodeHead(uint32_t* params);          // gamecore/boss/worm/tail_genealogical_node.h
inline void nico_calcTailGenealogicalNodeNext(uint32_t* entity);  // gamecore/boss/worm/tail_genealogical_node_next.h
inline int32_t nico_restartWormGenealogicalNodeFromOtherIK(uint32_t obj_ptr);  // gamecore/boss/worm/worm_ik_work.h
inline void
nico_restartWormGenealogicalNodeFromDemo(uint32_t* params);          // gamecore/boss/worm/worm_genealogical_node_down.h
inline void nico_calcWormGenealogicalNodeDownTail(uint8_t* params);  // gamecore/boss/worm/worm_genealogical_node_down.h
inline void nico_calcWormGenealogicalNodeDownNext(uint8_t* obj);     // gamecore/boss/worm/worm_genealogical_node_down.h
inline void nico_calcWormGenealogicalNodeDownHead(uint8_t* obj);     // gamecore/boss/worm/worm_genealogical_node_down.h
inline void nico_calcWormGenealogicalNodeTail(uint8_t* obj);         // gamecore/boss/worm/worm_ik_work.h
inline void nico_calcWormGenealogicalNodeNext(uint8_t* params);      // gamecore/boss/worm/worm_ik_work.h
inline void nico_calcWormGenealogicalNodeHead(uint8_t* params);      // gamecore/boss/worm/worm_ik_work.h
inline void lizard_head();                                           // gamecore/wildlife/lizard.h
inline void lizard_berry();                                          // gamecore/wildlife/lizard.h
inline void lizard_waist();                                          // gamecore/wildlife/lizard.h
inline int32_t lizard_chest(std::uint32_t* node);                    // gamecore/wildlife/lizard.h
inline int32_t lizard_tail(std::uint32_t* node);                     // gamecore/wildlife/lizard.h
inline void nico_player_pendulum_Shoulder(void* ikChain);            // gamecore/player/grip_point_and_pendulum.h
inline void nico_player_pendulum_Leg(void* ikParam);                 // gamecore/player/player_control.h
inline void nico_player_pendulum_HandEffector(void** params);        // gamecore/player/grip_point_and_pendulum.h
inline void
nico_player_pendulum_FootEffector(uint8_t* ikParam);     // gamecore/animation/ik_add_sub_position_and_foot_pendulum.h
inline void nico_player_colfit_SetLower(void* work);     // gamecore/player/player_colfit_effectors.h
inline void nico_player_colfit_GetUpper(void* ikParam);  // gamecore/player/player_control.h
inline void nico_player_colfit_GetLower(void* ikParam);  // gamecore/player/player_control.h
inline void nico_player_avoid_ControlRootY(uint8_t* work);  // gamecore/player/player_control.h
inline void nico_BeardTop(uint8_t* beardWork);              // gamecore/animation/beard_ik.h
inline void nico_BeardLast(uint32_t* ikCtrlWork);           // gamecore/animation/beard_ik.h
inline void
nico_calcWormGenealogicalNodeDownNextLast(uint8_t* obj);  // gamecore/boss/worm/worm_genealogical_node_down.h
inline void
nico_IK_footPosCalc_AimPositionXZ(::manager::MotIkCtrlWork* ikCtrl);  // gamecore/animation/nico_ik_leg_calc.h
inline void nico_IK_TargetFromRoot(int* ikReq);  // gamecore/script/script_tasks/nico_ik_recompute.h
}
extern "C" int aomcc_ik_execNodeCallback(std::uint32_t fnAddr, std::uint8_t* work) {
    static int s_log = 24;
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(fnAddr)) {
    case fn::gamecore::
        nico_neckFitToParentInvDirIKBankReverse:  // nico_neckFitToParentInvDirIKBankReverse (head KUBI neck-fit)
        if (s_log > 0 && AOM_DBG_ON(DiagIkexec)) {
            --s_log;
            std::fprintf(stderr, "[ikexec] 0x%08x -> nico_neckFitToParentInvDirIKBankReverse work=%p\n", fnAddr,
                         static_cast<void*>(work));
            std::fflush(stderr);
        }
        ::gamecore::nico_neckFitToParentInvDirIKBankReverse(work);
        return 1;
    case fn::gamecore::nico_neckFitToParentInvDirIK:  // nico_neckFitToParentInvDirIK (base neck-fit)
        if (s_log > 0 && AOM_DBG_ON(DiagIkexec)) {
            --s_log;
            std::fprintf(stderr, "[ikexec] 0x%08x -> nico_neckFitToParentInvDirIK work=%p\n", fnAddr,
                         static_cast<void*>(work));
            std::fflush(stderr);
        }
        ::gamecore::nico_neckFitToParentInvDirIK(work);
        return 1;
    case fn::gamecore::nico_playerIK_attention_head:  // nico_playerIK_attention_head
        ::gamecore::nico_playerIK_attention_head(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(work)));
        return 1;
    case fn::gamecore::nico_playerIK_attention_chest:  // nico_playerIK_attention_chest
        ::gamecore::nico_playerIK_attention_chest(static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(work)));
        return 1;
    case fn::gamecore::nico_Meet2Main:
        ::gamecore::nico_Meet2Main(reinterpret_cast<std::uint32_t*>(work));
        return 1;
    case fn::gamecore::pendulum_test:  // MotIKCtrlDefPLAYER_PENDULUM +0x4
        ::gamecore::pendulum_test(work);
        return 1;
    case fn::gamecore::nico_IK_footPosCalc:  // _MotIKCtrlDef +4 of 15 defs, HORSE_LOOKAT_FOOT among them
        ::gamecore::nico_IK_footPosCalc(reinterpret_cast<::manager::MotIkCtrlWork*>(work));
        return 1;
    case fn::gamecore::nico_IK_footPosCalcLeafDirectConnect:  // _MotIKCtrlDef +4 of 6 defs
        ::gamecore::nico_IK_footPosCalcLeafDirectConnect(reinterpret_cast<::manager::MotIkCtrlWork*>(work));
        return 1;
    case fn::gamecore::nico_IK_legGetLower:  // HORSE_LOOKAT_FOOT records 2/7/12/17
        ::gamecore::nico_IK_legGetLower(reinterpret_cast<::manager::MotIkCtrlWork*>(work));
        return 1;
    case fn::gamecore::nico_IK_legGetUpper:  // records 3/8/13/18
        ::gamecore::nico_IK_legGetUpper(work);
        return 1;
    case fn::gamecore::nico_IK_legCalcAndSetUpper:  // records 4/9/14/19
        ::gamecore::nico_IK_legCalcAndSetUpper(reinterpret_cast<::manager::MotIkCtrlWork*>(work));
        return 1;
    case fn::gamecore::nico_IK_legSetLower:  // records 5/10/15/20
        ::gamecore::nico_IK_legSetLower(work);
        return 1;
    case fn::gamecore::nico_IK_recomputeAll:  // record 21
        ::gamecore::nico_IK_recomputeAll(reinterpret_cast<int*>(work));
        return 1;
    case fn::gamecore::nico_IK_idDetect:  // records 22/24/26/28
        ::gamecore::nico_IK_idDetect(reinterpret_cast<::manager::MotIkCtrlWork*>(work));
        return 1;
    case fn::gamecore::nico_IK_legSetLowerFit:  // records 23/25/27/29
        ::gamecore::nico_IK_legSetLowerFit(work);
        return 1;
    case fn::gamecore::nico_gazeHeadIK4:  // HORSE_LOOKAT_FOOT record 0
        ::gamecore::nico_gazeHeadIK4(work);
        return 1;
    case fn::gamecore::nico_IK_TargetFromRoot:  // a0
        ::gamecore::nico_IK_TargetFromRoot(reinterpret_cast<int*>(work));
        return 1;
    case fn::gamecore::nico_IK_footPosCalc_AimPositionXZ:  // a0
        ::gamecore::nico_IK_footPosCalc_AimPositionXZ(reinterpret_cast<::manager::MotIkCtrlWork*>(work));
        return 1;
    case fn::gamecore::nico_calcWormGenealogicalNodeDownNextLast:  // a0
        ::gamecore::nico_calcWormGenealogicalNodeDownNextLast(work);
        return 1;
    case fn::gamecore::nico_BeardLast:  // a0
        ::gamecore::nico_BeardLast(reinterpret_cast<uint32_t*>(work));
        return 1;
    case fn::gamecore::nico_BeardTop:  // a0
        ::gamecore::nico_BeardTop(work);
        return 1;
    case fn::gamecore::nico_player_avoid_ControlRootY:  // a0
        ::gamecore::nico_player_avoid_ControlRootY(work);
        return 1;
    case fn::gamecore::nico_player_colfit_GetLower:  // a0
        ::gamecore::nico_player_colfit_GetLower(work);
        return 1;
    case fn::gamecore::nico_player_colfit_GetUpper:  // a0
        ::gamecore::nico_player_colfit_GetUpper(work);
        return 1;
    case fn::gamecore::nico_player_colfit_SetLower:  // a0
        ::gamecore::nico_player_colfit_SetLower(work);
        return 1;
    case fn::gamecore::nico_player_pendulum_FootEffector:  // a0
        ::gamecore::nico_player_pendulum_FootEffector(work);
        return 1;
    case fn::gamecore::nico_player_pendulum_HandEffector:  // a0
        ::gamecore::nico_player_pendulum_HandEffector(reinterpret_cast<void**>(work));
        return 1;
    case fn::gamecore::nico_player_pendulum_Leg:  // a0
        ::gamecore::nico_player_pendulum_Leg(work);
        return 1;
    case fn::gamecore::nico_player_pendulum_Shoulder:  // a0
        ::gamecore::nico_player_pendulum_Shoulder(work);
        return 1;
    case fn::gamecore::lizard_waist:  // reads no argument
        ::gamecore::lizard_waist();
        return 1;
    case fn::gamecore::lizard_berry:  // reads no argument
        ::gamecore::lizard_berry();
        return 1;
    case fn::gamecore::lizard_head:  // reads no argument
        ::gamecore::lizard_head();
        return 1;
    case fn::gamecore::lizard_chest:  // a0
        ::gamecore::lizard_chest(reinterpret_cast<std::uint32_t*>(work));
        return 1;
    case fn::gamecore::lizard_tail:  // a0
        ::gamecore::lizard_tail(reinterpret_cast<std::uint32_t*>(work));
        return 1;
    case fn::gamecore::nico_calcWormGenealogicalNodeHead:  // a0
        ::gamecore::nico_calcWormGenealogicalNodeHead(work);
        return 1;
    case fn::gamecore::nico_calcWormGenealogicalNodeNext:  // a0
        ::gamecore::nico_calcWormGenealogicalNodeNext(work);
        return 1;
    case fn::gamecore::nico_calcWormGenealogicalNodeTail:  // a0
        ::gamecore::nico_calcWormGenealogicalNodeTail(work);
        return 1;
    case fn::gamecore::nico_calcWormGenealogicalNodeDownHead:  // a0
        ::gamecore::nico_calcWormGenealogicalNodeDownHead(work);
        return 1;
    case fn::gamecore::nico_calcWormGenealogicalNodeDownNext:  // a0
        ::gamecore::nico_calcWormGenealogicalNodeDownNext(work);
        return 1;
    case fn::gamecore::nico_calcWormGenealogicalNodeDownTail:  // a0
        ::gamecore::nico_calcWormGenealogicalNodeDownTail(work);
        return 1;
    case fn::gamecore::nico_restartWormGenealogicalNodeFromOtherIK:  // a0
        ::gamecore::nico_restartWormGenealogicalNodeFromOtherIK(
            static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(work)));
        return 1;
    case fn::gamecore::nico_restartWormGenealogicalNodeFromDemo:  // a0
        ::gamecore::nico_restartWormGenealogicalNodeFromDemo(reinterpret_cast<uint32_t*>(work));
        return 1;
    case fn::gamecore::nico_calcTailGenealogicalNodeNext:  // a0
        ::gamecore::nico_calcTailGenealogicalNodeNext(reinterpret_cast<uint32_t*>(work));
        return 1;
    case fn::gamecore::nico_calcTailGenealogicalNodeHead:  // a0
        ::gamecore::nico_calcTailGenealogicalNodeHead(reinterpret_cast<uint32_t*>(work));
        return 1;
    case fn::gamecore::nico_calcTailGenealogicalNodeTail:  // a0
        ::gamecore::nico_calcTailGenealogicalNodeTail(work);
        return 1;
    case fn::gamecore::nico_player_edgecolfit_Shoulder:  // a0
        ::gamecore::nico_player_edgecolfit_Shoulder(reinterpret_cast<uint32_t*>(work));
        return 1;
    case fn::gamecore::nico_player_edgecolfit_HandEffector:  // a0
        ::gamecore::nico_player_edgecolfit_HandEffector(reinterpret_cast<uint32_t*>(work));
        return 1;
    case fn::gamecore::nico_player_colfit_Shoulder:  // a0
        ::gamecore::nico_player_colfit_Shoulder(reinterpret_cast<uint32_t*>(work));
        return 1;
    case fn::gamecore::nico_player_colfit_HandEffector:  // a0
        ::gamecore::nico_player_colfit_HandEffector(reinterpret_cast<uint32_t*>(work));
        return 1;
    case fn::gamecore::nico_IK_legAddSubPosition:  // a0
        ::gamecore::nico_IK_legAddSubPosition(work);
        return 1;
    case fn::gamecore::nico_attackIK_optBone:  // a0
        ::gamecore::nico_attackIK_optBone(work);
        return 1;
    case fn::gamecore::nico_attackIK_waist:  // a0
        ::gamecore::nico_attackIK_waist(work);
        return 1;
    case fn::gamecore::nico_aimIK:  // a0
        ::gamecore::nico_aimIK(work);
        return 1;
    case fn::gamecore::nico_BeardNext:  // a0
        ::gamecore::nico_BeardNext(work);
        return 1;
    default:
        if (s_log > 0 && AOM_DBG_ON(DiagIkexec)) {
            --s_log;
            std::fprintf(stderr, "[ikexec] 0x%08x UNMAPPED IK-work exec -> skipped\n", fnAddr);
            std::fflush(stderr);
        }
        return 0;
    }
}

// =============================================================================
// renderAnimDispatch (0x402784F8): included last so every manager:: callee is defined.
// =============================================================================
#include "../../manager/animation/compute_node0_base.h"  // computeNode0Base (called by renderAnimDispatch)
#include "../../manager/animation/render_anim_dispatch.h"

#include "../../gamecore/camera/cam_target_accessors.h"
