static void aom_diagHorseClothFinite(const char* who, int32_t obj, int& calls) {
    if (!AOM_DBG_ON(DiagCloth))
        return;
    static int s_bad = 0;
    ++calls;
    const auto u32 = [](std::uintptr_t a) { return *reinterpret_cast<const std::uint32_t*>(a); };
    ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    ::manager::ClothWork* const work = lc->clothWork.get();
    const int chains = work->chainCount;
    int nodes = 0, nonFinite = 0;
    float maxAbs = 0.0f;
    for (int c = 0; c < chains; ++c) {
        const std::uintptr_t chain = work->chains.addr + static_cast<std::uintptr_t>(c) * 0x90;
        const std::uintptr_t def = u32(chain);
        const std::int32_t rows = reinterpret_cast<const ::manager::ClothChainDef*>(def)->strandCount;
        const std::int32_t perRow = reinterpret_cast<const ::manager::ClothChainDef*>(def)->nodeCount;
        for (std::int32_t r = 0; r < rows; ++r) {
            const std::uintptr_t arr = u32(u32(chain + 0xC) + static_cast<std::uintptr_t>(r) * 0x18 + 0x10);
            for (std::int32_t n = 0; n < perRow; ++n, ++nodes) {
                const float* v = reinterpret_cast<const float*>(arr + static_cast<std::uintptr_t>(n) * 16);
                for (int k = 0; k < 3; ++k) {
                    if (!std::isfinite(v[k]))
                        ++nonFinite;
                    else if (std::fabs(v[k]) > maxAbs)
                        maxAbs = std::fabs(v[k]);
                }
            }
        }
    }
    if (nonFinite && s_bad < 8) {
        ++s_bad;
        std::fprintf(stderr, "[cloth-nan] %s obj=0x%08x call=%d chains=%d nodes=%d NONFINITE=%d\n", who,
                     static_cast<unsigned>(obj), calls, chains, nodes, nonFinite);
    }
    if (calls % 600 == 1)
        std::fprintf(stderr, "[cloth-nan] %s obj=0x%08x call=%d chains=%d nodes=%d nonfinite=%d maxAbs=%.3f\n", who,
                     static_cast<unsigned>(obj), calls, chains, nodes, nonFinite, maxAbs);
}
namespace gamecore {
inline void nico_execGuardACloth(uint8_t* obj, int32_t targetParam, float dt,
                                 float coef);  // gamecore/boss/boss_cloth.h
inline void nico_execMinotaurC_Cloth(uint8_t* obj, int32_t targetParam, float dt, float coef);
inline void nico_execMinotaurA_Cloth(uint8_t* obj, int32_t targetParam, float dt, float coef);
}
extern "C" int aomcc_cloth_execCustomSim(uint32_t fnAddr, int32_t obj, float dt, float p2, int32_t tgt, int32_t flag) {
    static int s_log = 6;
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(fnAddr)) {
    case fn::gamecore::nico_execPlayerMantle:  // nico_execPlayerMantle — the mantle per-object custom sim
        if (s_log > 0 && AOM_DBG_ON(DiagCloth)) {
            --s_log;
            std::fprintf(stderr, "[cloth-dispatch] 0x%08x->nico_execPlayerMantle obj=0x%08x\n", fnAddr, (unsigned)obj);
        }
        ::gamecore::nico_execPlayerMantle(obj, dt, p2, tgt, flag);
        return 1;
    case fn::gamecore::nico_execPlayerFringe:  // nico_execPlayerFringe — the belt-fringe per-object custom sim
        if (s_log > 0 && AOM_DBG_ON(DiagCloth)) {
            --s_log;
            std::fprintf(stderr, "[cloth-dispatch] 0x%08x->nico_execPlayerFringe obj=0x%08x\n", fnAddr, (unsigned)obj);
        }
        ::gamecore::nico_execPlayerFringe(obj, dt, p2, tgt, flag);
        return 1;
    // The two horse sims read a0, a1, f12, f13 only: flag (a2) is dead in both.
    case fn::gamecore::nico_execHorseCloth:  // nico_execHorseCloth -- Agro's saddle blanket
        if (s_log > 0 && AOM_DBG_ON(DiagCloth)) {
            --s_log;
            std::fprintf(stderr, "[cloth-dispatch] 0x%08x->nico_execHorseCloth obj=0x%08x\n", fnAddr, (unsigned)obj);
        }
        ::gamecore::nico_execHorseCloth(obj, tgt, dt, p2);
        {
            static int s_n = 0;
            aom_diagHorseClothFinite("horseCloth", obj, s_n);
        }
        return 1;
    case fn::gamecore::nico_execHorseBriddle:  // nico_execHorseBriddle -- Agro's bridle
        if (s_log > 0 && AOM_DBG_ON(DiagCloth)) {
            --s_log;
            std::fprintf(stderr, "[cloth-dispatch] 0x%08x->nico_execHorseBriddle obj=0x%08x\n", fnAddr, (unsigned)obj);
        }
        ::gamecore::nico_execHorseBriddle(obj, tgt, dt, p2);
        {
            static int s_n = 0;
            aom_diagHorseClothFinite("horseBriddle", obj, s_n);
        }
        return 1;
    case fn::gamecore::nico_execGuardACloth:  // a0, a1, f12, f13 like the horse sims
        ::gamecore::nico_execGuardACloth(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))), tgt, dt, p2);
        return 1;
    case fn::gamecore::nico_execMinotaurC_Cloth:  // same registers as nico_execGuardACloth
        ::gamecore::nico_execMinotaurC_Cloth(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))), tgt, dt, p2);
        return 1;
    case fn::gamecore::nico_execMinotaurA_Cloth:
        ::gamecore::nico_execMinotaurA_Cloth(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))), tgt, dt, p2);
        return 1;
    default:
        if (s_log > 0 && AOM_DBG_ON(DiagCloth)) {
            --s_log;
            std::fprintf(stderr, "[cloth-dispatch] 0x%08x UNMAPPED custom-sim -> generic\n", fnAddr);
        }
        return 0;
    }
}
// The demo-addition cloth collisions the nico_setPlayerDemoAdditionClothCollision* setters install in
// 0x4022D8A0 (fringe) and 0x4022D880 / 0x4022D888 (mantle), called by clothFringeDemoConstraint and
// nico_playerMantleOverBodyConstraint as (node, arg cell, anchor); none reads a2.
// Returns 0 for an unmapped word (the node is left where it is).
extern "C" int aomcc_cloth_demoCollision(uint32_t fnAddr, uint8_t* pos, uint32_t arg, uint8_t* /*anchor*/) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(fnAddr)) {
    case fn::gamecore::demoClothFloorTable1Collision:
        return ::gamecore::demoClothFloorTable1Collision(pos);
    case fn::gamecore::demoClothRightArmCollision:
        return ::gamecore::demoClothRightArmCollision(pos, arg);
    case fn::gamecore::demoClothRightHandAndSwordCollision:
        return ::gamecore::demoClothRightHandAndSwordCollision(pos, arg);
    case fn::gamecore::demoClothRightFootAndHomeBaseFloorCollision:
        return ::gamecore::demoClothRightFootAndHomeBaseFloorCollision(pos, arg);
    case fn::gamecore::demoClothRightHandCollision:
        return ::gamecore::demoClothRightHandCollision(pos, arg);
    case fn::gamecore::demoClothRightHandYCollision:
        return ::gamecore::demoClothRightHandYCollision(pos, arg);
    case fn::gamecore::demoClothHandCollision:
        return ::gamecore::demoClothHandCollision(pos, arg);
    case fn::gamecore::demoClothLeftHandYCollision:
        return ::gamecore::demoClothLeftHandYCollision(pos, arg);
    case fn::gamecore::demoClothLastBattleEvisFloor2FootCollision:
        return ::gamecore::demoClothLastBattleEvisFloor2FootCollision(pos, arg);
    case fn::gamecore::demoClothFloorTableCollision:
        return ::gamecore::demoClothFloorTableCollision(pos);
    case fn::gamecore::demoClothHomeBaseFloorCollision:
        return ::gamecore::demoClothHomeBaseFloorCollision(pos);
    case fn::gamecore::demoClothEvisFloorCollision:
        return ::gamecore::demoClothEvisFloorCollision(pos);
    case fn::gamecore::demoClothLastBattleEvisFloorCollision:
        return ::gamecore::demoClothLastBattleEvisFloorCollision(pos);
    case fn::gamecore::demoClothLastBattleEvisFloor2Collision:
        return ::gamecore::demoClothLastBattleEvisFloor2Collision(pos);
    default:
        if (fnAddr != 0)
            aomcc_rawcw_skipUnmapped("0x4022D880/D888/D8A0", fnAddr);
        return 0;
    }
}
#include "../../gamecore/player/cape_collision_backend.h"
#include "../../kernel/platform/settings_backend.h"
extern "C" int aomcc_cloth_constraintCb(uint32_t fnAddr, uint8_t* clothNode, uint8_t* objData, void* clothParams) {
    static int s_log = 6;
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(fnAddr)) {
    case fn::gamecore::
        nico_playerMantleOverBodyConstraint:  // nico_playerMantleOverBodyConstraint — the mantle over-body PUSH-OUT constraint (now ported).
        if (s_log > 0 && AOM_DBG_ON(DiagCloth)) {
            --s_log;
            std::fprintf(stderr, "[cloth-dispatch] constraint 0x%08x -> FUN_40174268\n", fnAddr);
        }
        // clothParams is the SAME host pointer nico_execPlayerMantle passed to getClothDynamics
        // (the ClothParamsA/B struct); nico_playerMantleOverBodyConstraint reads it as a host pointer (not a PS2 addr).
        ::gamecore::nico_playerMantleOverBodyConstraint(clothNode, objData, clothParams);
        {
            const uint64_t t0 = SDL_GetPerformanceCounter();
            if (::kernel::platform::capeCollisionOn())  // PC upgrade: cape_collision
                ::gamecore::cape::collide(clothNode, objData, clothParams);
            if (AOM_DBG_ON(DiagCape))
                ::gamecore::cape::measureCollision(clothNode, objData, clothParams,
                                                   1e6 * static_cast<double>(SDL_GetPerformanceCounter() - t0) /
                                                       static_cast<double>(SDL_GetPerformanceFrequency()));
        }
        return 1;
    case fn::gamecore::clothFringeDemoConstraint:  // nico_execPlayerFringe while 0x4022D8A0 is set
        ::gamecore::clothFringeDemoConstraint(clothNode, objData, 0);
        return 1;
    case fn::gamecore::
        clothFringeConstraint:  // clothFringeConstraint — the fringe per-node length + screen-avoid constraint.
        if (s_log > 0 && AOM_DBG_ON(DiagCloth)) {
            --s_log;
            std::fprintf(stderr, "[cloth-dispatch] constraint 0x%08x -> clothFringeConstraint\n", fnAddr);
        }
        // getClothDynamics passes (clothNode, objData, clothParams) — clothFringeConstraint(obj, ctx,
        // unused); obj=clothNode, ctx=objData (= the fringe layout class nico_execPlayerFringe passed).
        ::gamecore::clothFringeConstraint(clothNode, objData, 0);
        return 1;
    // Agro's three callbacks.  0x4015C0E8 and 0x40155D30 read (a0, a2), 0x40155B00 reads (a0, a1);
    // clothParams is the installing sim's own host frame.
    case fn::gamecore::transformArrayPointsZClip:  // nico_execHorseBriddle, every chain
        ::gamecore::transformArrayPointsZClip(reinterpret_cast<std::uintptr_t>(clothNode),
                                              reinterpret_cast<std::uintptr_t>(clothParams));
        return 1;
    case fn::gamecore::
        updateParticleWithFrustumClip:  // updateParticleWithFrustumClip -- nico_execHorseCloth, chains 0-1
        ::gamecore::updateParticleWithFrustumClip(reinterpret_cast<std::uintptr_t>(clothNode),
                                                  reinterpret_cast<std::uintptr_t>(clothParams));
        return 1;
    case fn::gamecore::transformGridAndClampOffsets:  // transformGridAndClampOffsets -- nico_execHorseCloth, chains 2+
        ::gamecore::transformGridAndClampOffsets(reinterpret_cast<std::uintptr_t>(clothNode),
                                                 reinterpret_cast<std::uintptr_t>(objData));
        return 1;
    case fn::gamecore::minotaurClothConstraint:  // RETAIL 0x4015D498..0x4015D644
        // Installed by nico_execMinotaurC_Cloth / nico_execMinotaurA_Cloth (retail 0x4015D8A0, 0x4015DB60), gated by `movn a3,zero,v1`; clothParams is the caller's host block.
        if (s_log > 0 && AOM_DBG_ON(DiagCloth)) {
            --s_log;
            std::fprintf(stderr, "[cloth-dispatch] constraint 0x%08x -> func_retail_0x4015d498\n", fnAddr);
        }
        ::gamecore::minotaurClothConstraint(clothNode, objData, clothParams);
        return 1;
    case fn::gamecore::guardAClothConstraint:  // RETAIL 0x4015DBD8..0x4015DDE4
        // Installed unconditionally by nico_execGuardACloth (retail 0x4015E090); runs the rest-length pull before and after the cylinder pass.
        if (s_log > 0 && AOM_DBG_ON(DiagCloth)) {
            --s_log;
            std::fprintf(stderr, "[cloth-dispatch] constraint 0x%08x -> func_retail_0x4015dbd8\n", fnAddr);
        }
        ::gamecore::guardAClothConstraint(clothNode, objData, clothParams);
        return 1;
    default:
        // Any other constraint token is not reconciled -> return 0 so getClothDynamics keeps the
        // binary's callback==0 arm (ClothConstraintSolve, byte-identical to the generic sim).
        (void)clothNode;
        (void)objData;
        (void)clothParams;
        if (s_log > 0 && AOM_DBG_ON(DiagCloth)) {
            --s_log;
            std::fprintf(stderr, "[cloth-dispatch] constraint 0x%08x DEFERRED -> ClothConstraintSolve\n", fnAddr);
        }
        return 0;
    }
}
namespace gamecore {
inline uint32_t nico_horseClothOverSurfDetectFunc(int32_t charObj);       // gamecore/horse/horse_parent_checks.h
inline int nico_individualClothOverSurfDetectFunc(void* p_a, void* p_b);  // gamecore/animation/cloth_drive.h
}
extern "C" int aomcc_cloth_surfDetect(uint32_t fnAddr, int32_t a0, int32_t a1, int32_t* out) {
    // a1 is the collision DB: the player and horse callbacks read only a0, the individual one both.
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(fnAddr)) {
    case fn::gamecore::
        nico_playerClothOverSurfDetectFunc:  // nico_playerClothOverSurfDetectFunc(charObj) -- a0 forwarded to
                                             // GetCharacterClass; see gamecore/player/player_cloth_over_surf_detect.h
        if (out)
            *out = static_cast<int32_t>(::gamecore::nico_playerClothOverSurfDetectFunc(a0));
        return 1;
    case fn::gamecore::nico_horseClothOverSurfDetectFunc:
        if (out)
            *out = static_cast<int32_t>(::gamecore::nico_horseClothOverSurfDetectFunc(a0));
        return 1;
    case fn::gamecore::nico_individualClothOverSurfDetectFunc:  // a0, a1
        if (out)
            *out = ::gamecore::nico_individualClothOverSurfDetectFunc(
                reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))),
                reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a1))));
        return 1;
    default:  // no cloth def in NICO.DAT delivers another word to cfg+0x18
        ::kernel::name_registry::missingFunction("cloth surf-detect", fnAddr, "(a0=0x%08x)", static_cast<uint32_t>(a0));
        return 0;
    }
}
// GetClothDynamics' per-chain callback (retail `jalr` at MANAGER 0x402BECC0, a0 = the chain, a1 =
// GetClothDynamics' a2). Retail cloth defs deliver nico_individualClothOverSurfDetectFunc here (Hydrus).
extern "C" int32_t aomcc_cloth_execChainCallback(uint32_t ps2CodeWord, uint8_t* chain, int32_t a1) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::nico_individualClothOverSurfDetectFunc:  // a0 = the chain, a1 = the collision DB
        return ::gamecore::nico_individualClothOverSurfDetectFunc(
            chain, reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a1))));
    default:
        ::kernel::name_registry::missingFunction("cloth work[3]", ps2CodeWord);
        return 0;
    }
}
// Defined later in this TU (gamecore/horse/horse.h, via gamecore_active.h).
namespace gamecore {
inline void nico_initHorseBriddle(int param);
}
// InitClothWork's cfg+0x10 create callback: `jalr v0` at 0x40102918 with a0 = the cloth obj.
extern "C" int aomcc_cloth_createCb(uint32_t fnAddr, int32_t obj) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(fnAddr) == fn::gamecore::nico_initHorseBriddle) {  // HORSE_BRIDGE
        ::gamecore::nico_initHorseBriddle(obj);
        return 1;
    }
    ::kernel::name_registry::missingFunction("cloth create callback", fnAddr, "(obj=0x%08x)",
                                             static_cast<uint32_t>(obj));
    return 0;
}

// Defined later in this TU (gamecore/horse/player_horse_riding_control.h).
namespace gamecore {
inline void resetHorseRidingIfOnHorse(int playerObj);
}
// CallLayoutObjDebugResetFunc's `jalr` on *(GetLayoutClass(obj)+0x14c) with a0 = obj.
extern "C" int aomcc_layout_debugResetCb(uint32_t fnAddr, int32_t obj) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(fnAddr) ==
        fn::gamecore::resetHorseRidingIfOnHorse) {  // set by nico_playerstart
        ::gamecore::resetHorseRidingIfOnHorse(obj);
        return 1;
    }
    ::kernel::name_registry::missingFunction("layout debug-reset callback", fnAddr, "(obj=0x%08x)",
                                             static_cast<uint32_t>(obj));
    return 0;
}

inline void nico_SmokemanBodyTexEnd();  // GLOBAL scope, later in this TU
inline void StaffRollStart();           // gameflow/staff_roll_start.h, GLOBAL scope
namespace gamecore {
inline void StaffRollCancel();              // gameflow/staff_roll_cancel.h
inline void demo_brige_resetHorseParent();  // horse/demo_horse_bridle.h
inline void demo_brige_resetHorseBridle();
inline void demo_bridge_setHorseBridle();
inline void demo_end_setHorseBridle();            // horse/demo_horse_bridle.h
inline void demo_end_resetHorseBridle();          // horse/demo_horse_bridle.h
inline void demo_PlayerDeathEffectStart();        // demo/demo_manager.h
inline void demo_PlayerDeathEffectEnd();          // demo/demo_manager.h
inline void endingflowDecPlayerHpPersent(float);  // audio/ending_adpcm.h
inline void endingflowSetTimePlayerHpMax(float);  // audio/ending_adpcm.h
}  // namespace gamecore
// The type-170 demo cut callback (aom_co_FireCutCallback): `jalr` with f12 only.
extern "C" int aomcc_demo_cutCallback(uint32_t fnAddr, float f12) {
    namespace fn = ::kernel::name_registry::fn;
    const int32_t f = ::kernel::name_registry::functionOf(fnAddr);
    if (f == fn::gamecore::demo_op1_resetHorseBridle || f == fn::gamecore::demo_op1_setHorseBridle ||
        f == fn::gamecore::demo_op2_resetHorseBridle || f == fn::gamecore::demo_op2_setHorseBridle) {
        const bool op2 = f == fn::gamecore::demo_op2_resetHorseBridle || f == fn::gamecore::demo_op2_setHorseBridle;
        const uint64_t horse =
            op2 ? static_cast<uint64_t>(reinterpret_cast<uintptr_t>(::gamecore::gStatGetHorseDemoISYSObj()))
                : static_cast<uint64_t>(::gamecore::SCRGetFirstObj(
                      static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))));
        if (!(op2 && horse == 0) &&
            ::gamecore::GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(static_cast<uintptr_t>(horse))) == nullptr) {
            static bool s_logged[4] = {};
            bool& logged = s_logged
                [(f == fn::gamecore::demo_op1_setHorseBridle || f == fn::gamecore::demo_op2_setHorseBridle ? 1 : 0) +
                 (op2 ? 2 : 0)];
            if (!logged) {
                logged = true;
                SDL_Log("[cut-callback] *** 0x%08x skipped: HORSE obj=0x%08x has no AIWork "
                        "(producer nico_horseRStart 0x401504D8 not run) ***",
                        fnAddr, static_cast<uint32_t>(horse));
            }
            return 0;
        }
    }
    switch (f) {
    case fn::gamecore::scrFadeIn:
        ::gamecore::scrFadeIn(f12);
        return 1;
    case fn::gamecore::scrFadeBlackOut:
        ::gamecore::scrFadeBlackOut(f12);
        return 1;
    case fn::gamecore::scrFadeWhiteIn:
        ::gamecore::scrFadeWhiteIn(f12);
        return 1;
    case fn::gamecore::scrFadeWhiteOut:
        ::gamecore::scrFadeWhiteOut(f12);
        return 1;
    case fn::gamecore::StaffRollStart:
        ::StaffRollStart();
        return 1;  // END_MINO_A_CAM
    case fn::gamecore::StaffRollCancel:
        ::gamecore::StaffRollCancel();
        return 1;
    case fn::gamecore::demo_end_setHorseBridle:  // END_DEMO1_1_CAM, END_DEMO5_1CAM
        ::gamecore::demo_end_setHorseBridle();
        return 1;
    case fn::gamecore::demo_end_resetHorseBridle:  // END_DEMO1_2_CAM, END_DEMO8_1CAM
        ::gamecore::demo_end_resetHorseBridle();
        return 1;
    case fn::gamecore::demo_PlayerDeathEffectStart:  // END_DEMO2_3_CAM
        ::gamecore::demo_PlayerDeathEffectStart();
        return 1;
    case fn::gamecore::demo_PlayerDeathEffectEnd:  // END_DEMO3_3_CAM, END_DEMO5_1CAM
        ::gamecore::demo_PlayerDeathEffectEnd();
        return 1;
    case fn::gamecore::endingflowDecPlayerHpPersent:  // END_DEMO2_1_CAM
        ::gamecore::endingflowDecPlayerHpPersent(f12);
        return 1;
    case fn::gamecore::endingflowSetTimePlayerHpMax:  // END_DEMO2_4_CAM
        ::gamecore::endingflowSetTimePlayerHpMax(f12);
        return 1;
    case fn::gamecore::demo_op1_resetHorseBridle:
        ::gamecore::demo_op1_resetHorseBridle();
        return 1;
    case fn::gamecore::demo_op1_setHorseBridle:
        ::gamecore::demo_op1_setHorseBridle();
        return 1;
    case fn::gamecore::demo_op2_resetHorseBridle:
        ::gamecore::demo_op2_resetHorseBridle();
        return 1;
    case fn::gamecore::demo_op2_setHorseBridle:
        ::gamecore::demo_op2_setHorseBridle();
        return 1;
    case fn::gamecore::demo_brige_resetHorseParent:
        ::gamecore::demo_brige_resetHorseParent();
        return 1;  // LAST_BATTLE1_CAM
    case fn::gamecore::demo_brige_resetHorseBridle:
        ::gamecore::demo_brige_resetHorseBridle();
        return 1;
    case fn::gamecore::demo_bridge_setHorseBridle:
        ::gamecore::demo_bridge_setHorseBridle();
        return 1;
    case fn::gamecore::nico_SmokemanBodyTexEnd:
        ::nico_SmokemanBodyTexEnd();
        return 1;  // DEMO2_6_CAM
    default: {
        static uint32_t s_logged[8] = {};
        static int s_nLogged = 0;
        bool seen = false;
        for (int i = 0; i < s_nLogged; ++i)
            seen = seen || (s_logged[i] == fnAddr);
        if (!seen && s_nLogged < 8) {
            s_logged[s_nLogged++] = fnAddr;
            SDL_Log("[cut-callback] *** 0x%08x UNMAPPED -> not called (f12=%f) ***", fnAddr, static_cast<double>(f12));
        }
        return 0;
    }
    }
}

namespace gamecore {
inline void charaAIActionDecision(int32_t obj, uint32_t work);
}
extern "C" int aomcc_charCtrl_bypassFunc(uint32_t fnAddr, int32_t obj, void* stage) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(fnAddr) ==
        fn::gamecore::charaAIActionDecision) {  // retail nico_horseRStart
        ::gamecore::charaAIActionDecision(obj, static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(stage)));
        return 1;
    }
    ::kernel::name_registry::missingFunction("character-control bypass callback", fnAddr, "(obj=0x%08x)",
                                             static_cast<uint32_t>(obj));
    return 0;
}

inline int32_t scanCollisionGeometryEntries(int32_t edgeLinkDB, int32_t* finder);
namespace gamecore {
inline int filterItemsByFlags(int param1, int* param2);
}
extern "C" int32_t aomcc_edgeLinkFinder_collect(uint32_t fnAddr, int32_t finder, int32_t* edgeInfo) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(fnAddr)) {
    case fn::gamecore::scanCollisionGeometryEntries:
        return ::scanCollisionGeometryEntries(finder, edgeInfo);  // horse, blank horse
    case fn::gamecore::filterItemsByFlags:
        return ::gamecore::filterItemsByFlags(finder, edgeInfo);  // nico_playerstart
    default:
        ::kernel::name_registry::missingFunction("edge-link finder collect", fnAddr, "(finder=0x%08x)",
                                                 static_cast<uint32_t>(finder));
        // HOST CHOICE: a skipped callback collects 0 entries, which the caller stores at +0x20.
        return 0;
    }
}

#include "../../gamecore/boot/gc_global_var_struct.h"
#include <array>
#include "../../kernel/io/nico_overlay_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include <cstdio>
#include <unordered_map>
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/geometry/geometry_pointer/cloth_work_struct.h"
#include "../../gamecore/boss/boss_cloth_struct.h"
// PC upgrade (player_character != wander): a cloth grid whose def name starts with kAomLegColliderTag
// (the character converter writes it on the converted skirt) is carried with the pelvis
// before each step and pushed out of capsules on the player's thighs and shins after it. The push is the
// minotaur robe's cylinder constraint (minotaurClothConstraint); nothing else in the engine collides a
// cloth with a moving limb from data. The tag is followed by the converter's values:
// "r=<thigh>,<shin>,<hip>,<knee> carry=<xz>,<y> cone=<deg> " (radii, the thigh's reach above the hip joint
// and the overlap at the knee in metres; the carry fractions; the cone half-angle, 0 for none).
static constexpr char kAomLegColliderTag[] = "aom:leg-colliders ";
struct AomLegColliderParams {
    float thigh = 0.1f, shin = 0.08f, hip = 0.0f, knee = 0.0f, carryXZ = 0.0f, carryY = 0.0f, cone = 0.0f;
};
static bool aom_legColliderParams(const uint8_t* chain, AomLegColliderParams& p) {
    const uint32_t def = *reinterpret_cast<const uint32_t*>(chain);
    const uint32_t name =
        static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(def)->childName);
    if (name < 0x10000u)
        return false;
    const char* s = ::kernel::ps2mem::ps2ptr<char>(name);
    if (std::strncmp(s, kAomLegColliderTag, sizeof(kAomLegColliderTag) - 1) != 0)
        return false;
    s += sizeof(kAomLegColliderTag) - 1;
    std::sscanf(s, "r=%f,%f,%f,%f carry=%f,%f cone=%f", &p.thigh, &p.shin, &p.hip, &p.knee, &p.carryXZ, &p.carryY,
                &p.cone);
    return true;
}
// The character in force on the virtual disc (the title's character menu can change it at run time).
extern "C" bool aomcc_cloth_legCollidersOn() {
    return !::kernel::nicoOverlay().character.empty();
}
static std::array<float, 3> aom_paletteJoint(const ::manager::LayoutClass* lc, int b) {
    const uint32_t pal = lc->nodeMatrices4.addr;
    const float* m = ::kernel::ps2mem::ps2ptr<float>(pal + static_cast<uint32_t>(b) * 0x40u);
    return {m[12], m[13], m[14]};
}
// Before ClothForceDrive: last step's nodes (strand +0x14 after the swap) move with the pelvis (KOSI)
// by the carry fractions, so a fall or a run no longer leaves the skirt behind while its sway is kept.
extern "C" void aomcc_cloth_carry(uint8_t* chain, const uint8_t* lcRaw) {
    const ::manager::LayoutClass* const lc = reinterpret_cast<const ::manager::LayoutClass*>(lcRaw);
    AomLegColliderParams p;
    if (!aom_legColliderParams(chain, p) || lc->nodeMatrices4.addr < 0x10000u)
        return;
    static std::unordered_map<const uint8_t*, std::array<float, 3>> s_last;
    const auto k = aom_paletteJoint(lc, 0);
    auto it = s_last.find(chain);
    if (it == s_last.end()) {
        s_last[chain] = k;
        return;
    }
    float d[3] = {k[0] - it->second[0], k[1] - it->second[1], k[2] - it->second[2]};
    it->second = k;
    // A warp or a respawn moves the pelvis by metres in one step: the cloth goes with it.
    const bool jump = d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > 1.0f;
    d[0] *= jump ? 1.0f : p.carryXZ;
    d[1] *= jump ? 1.0f : p.carryY;
    d[2] *= jump ? 1.0f : p.carryXZ;
    const uint32_t def = *reinterpret_cast<const uint32_t*>(chain);
    const int32_t rows = ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(def)->strandCount;
    const int32_t cols = ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(def)->nodeCount;
    uint32_t sr = static_cast<uint32_t>(reinterpret_cast<const ::manager::ClothChain*>(chain)->strands);
    for (int32_t r = 0; r < rows; ++r, sr += 0x18u) {
        float* n = ::kernel::ps2mem::ps2ptr<float>(
            static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::ClothStrand>(sr)->prevPositions));
        for (int32_t c = 0; c < cols; ++c, n += 4)
            for (int a = 0; a < 3; ++a)
                n[a] += d[a];
    }
}
// One minotaurClothConstraint segment record (144 bytes) for the capsule from joint o toward joint c,
// radius r, lengthened by eo past o and ec past c. False for a degenerate segment.
static bool aom_clothSegment(uint8_t* rec, std::array<float, 3> o, const std::array<float, 3>& c, float r, float eo,
                             float ec) {
    float z[3] = {o[0] - c[0], o[1] - c[1], o[2] - c[2]};
    const float len = std::sqrt(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
    if (len < 1e-4f)
        return false;
    for (float& k : z)
        k /= len;
    for (int k = 0; k < 3; ++k)
        o[k] += eo * z[k];
    // x: any unit vector perpendicular to z; y = z cross x.
    float x[3] = {std::fabs(z[0]) < 0.9f ? 1.0f : 0.0f, std::fabs(z[0]) < 0.9f ? 0.0f : 1.0f, 0.0f};
    const float d = x[0] * z[0] + x[1] * z[1] + x[2] * z[2];
    for (int k = 0; k < 3; ++k)
        x[k] -= d * z[k];
    const float xl = std::sqrt(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
    for (float& k : x)
        k /= xl;
    const float y[3] = {z[1] * x[2] - z[2] * x[1], z[2] * x[0] - z[0] * x[2], z[0] * x[1] - z[1] * x[0]};
    float* fwd = reinterpret_cast<float*>(rec);
    float* inv = fwd + 16;
    const float* axes[3] = {x, y, z};
    for (int a = 0; a < 3; ++a) {
        for (int k = 0; k < 3; ++k) {
            fwd[a * 4 + k] = axes[a][k];
            inv[k * 4 + a] = axes[a][k];
        }
        fwd[a * 4 + 3] = 0.0f;
        inv[a * 4 + 3] = 0.0f;
        inv[12 + a] = -(o[0] * axes[a][0] + o[1] * axes[a][1] + o[2] * axes[a][2]);
    }
    fwd[12] = o[0];
    fwd[13] = o[1];
    fwd[14] = o[2];
    fwd[15] = 1.0f;
    inv[15] = 1.0f;
    reinterpret_cast<::gamecore::ClothCylinderCollider*>(rec)->radiusSq = r * r;
    reinterpret_cast<::gamecore::ClothCylinderCollider*>(rec)->zLimit = -(len + eo + ec);
    return true;
}
// Each node's offset from its strand's pinned node 0 is held within `deg` of the strand's rest direction
// in the pelvis frame, its length kept: a leg tucked in a jump or a swing on a vine cannot lift the hem or
// flare it past that angle. The rest direction is node 0 toward the strand's L2 point as its KOSI (bone 0)
// anchor alone carries it, so the thigh share of L2 does not tilt it; a strand with no KOSI anchor uses L2.
static void aom_clothCone(uint8_t* chain, const ::manager::LayoutClass* lc, float deg) {
    const uint32_t def = *reinterpret_cast<const uint32_t*>(chain);
    const int32_t rows = ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(def)->strandCount;
    const int32_t cols = ::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(def)->nodeCount;
    uint32_t rt =
        static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::ClothChainDef>(def)->strandAnchorTable);
    uint32_t sr = static_cast<uint32_t>(reinterpret_cast<const ::manager::ClothChain*>(chain)->strands);
    const uint32_t pal = lc->nodeMatrices4.addr;
    const float cosMax = std::cos(deg * 0.017453292f), sinMax = std::sin(deg * 0.017453292f);
    for (int32_t r = 0; r < rows; ++r, rt += 0x24u, sr += 0x18u) {
        const int32_t count = ::kernel::ps2mem::ps2ptr<const ::manager::ClothStrandAnchorDef>(rt)->pullAnchorCount;
        const uint32_t list =
            static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::ClothStrandAnchorDef>(rt)->pullAnchors);
        float l2[3] = {0.0f, 0.0f, 0.0f};
        bool kosi = false;
        for (int32_t i = 0; i < count && !kosi; ++i) {
            const uint32_t a = list + static_cast<uint32_t>(i) * 0x20u;
            const float* v = ::kernel::ps2mem::ps2ptr<const ::manager::ClothAnchor>(a)->weightedLocalPos;
            kosi = *::kernel::ps2mem::ps2ptr<int32_t>(a) == 0 && v[3] > 1e-4f;
        }
        for (int32_t i = 0; i < count; ++i) {
            const uint32_t a = list + static_cast<uint32_t>(i) * 0x20u;
            const int32_t b = *::kernel::ps2mem::ps2ptr<int32_t>(a);
            if (kosi && b != 0)
                continue;
            const float* v = ::kernel::ps2mem::ps2ptr<const ::manager::ClothAnchor>(a)->weightedLocalPos;
            const float* m = ::kernel::ps2mem::ps2ptr<float>(pal + static_cast<uint32_t>(b) * 0x40u);
            const float w = kosi ? 1.0f / v[3] : 1.0f;
            for (int k = 0; k < 3; ++k)
                l2[k] += w * (m[k] * v[0] + m[4 + k] * v[1] + m[8 + k] * v[2] + m[12 + k] * v[3]);
        }
        float* n = ::kernel::ps2mem::ps2ptr<float>(
            static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::ClothStrand>(sr)->curPositions));
        float ax[3] = {l2[0] - n[0], l2[1] - n[1], l2[2] - n[2]};
        const float al = std::sqrt(ax[0] * ax[0] + ax[1] * ax[1] + ax[2] * ax[2]);
        if (al < 1e-4f)
            continue;
        for (float& k : ax)
            k /= al;
        for (int32_t c = 1; c < cols; ++c) {
            float* q = n + c * 4;
            float d[3] = {q[0] - n[0], q[1] - n[1], q[2] - n[2]};
            const float len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            const float along = d[0] * ax[0] + d[1] * ax[1] + d[2] * ax[2];
            if (len < 1e-5f || along >= cosMax * len)
                continue;
            float perp[3] = {d[0] - along * ax[0], d[1] - along * ax[1], d[2] - along * ax[2]};
            const float pl = std::sqrt(perp[0] * perp[0] + perp[1] * perp[1] + perp[2] * perp[2]);
            for (int k = 0; k < 3; ++k)
                q[k] = n[k] + len * (cosMax * ax[k] + (pl > 1e-6f ? sinMax * perp[k] / pl : 0.0f));
        }
    }
}
extern "C" void aomcc_cloth_legColliders(uint8_t* chain, const uint8_t* lcRaw) {
    const ::manager::LayoutClass* const lc = reinterpret_cast<const ::manager::LayoutClass*>(lcRaw);
    AomLegColliderParams p;
    if (!aom_legColliderParams(chain, p) || lc->nodeMatrices4.addr < 0x10000u)
        return;
    // player_A: MOMO_L 1 -> SUNE_L 2 -> TOE_L 3, MOMO_R 5 -> SUNE_R 6 -> TOE_R 7. The thigh starts `hip`
    // above the hip joint (the buttock and hip) and runs `knee` past the knee joint, the shin starts `knee`
    // above it, so a bent knee stays covered. Every push is across a leg axis: a capsule across the hips
    // would push the strands above its axis up and lift the skirt.
    static constexpr int kLeg[2][3] = {{1, 2, 3}, {5, 6, 7}};
    for (const auto& leg : kLeg) {
        alignas(16) uint8_t block[304] = {};
        const auto m = aom_paletteJoint(lc, leg[0]), s = aom_paletteJoint(lc, leg[1]), t = aom_paletteJoint(lc, leg[2]);
        if (!aom_clothSegment(block, m, s, p.thigh, p.hip, p.knee) ||
            !aom_clothSegment(block + 144, s, t, p.shin, p.knee, 0.0f))
            return;
        *reinterpret_cast<int32_t*>(block + 288) = 2;
        ::gamecore::minotaurClothConstraint(chain, nullptr, block);
    }
    if (p.cone > 0.0f)
        aom_clothCone(chain, lc, p.cone);
}
