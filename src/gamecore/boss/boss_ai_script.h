#pragma once
#include "../gamecore_cells_scalar.h"
#include <cstdint>
#include "boss_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../script/character_work_retail_layout.h"
#include "../../manager/character/character_class_struct.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "../effects/death_tentacle_work_struct.h"
#include "../script/scr_mode_status_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"

namespace manager {
void* CreateScriptAnimationSequence(std::uint8_t* seqParams);
}

namespace gamecore {

// Exact port of runBossScriptLoop (RETAIL GAMECORE 0x4013EF78)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401396C8 -- script control work offsets
// UPGRADED: mods -- runBossScriptLoop is hookable
inline void runBossScriptLoop(uint32_t* bossWork) {
    AOM_MOD_HOOK(runBossScriptLoop, bossWork);
    uint64_t initial_work = static_cast<uint64_t>(
        static_cast<uint32_t>(static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))));

    while (true) {
        uint64_t current_work = static_cast<uint64_t>(static_cast<uint32_t>(
            static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))));
        SCRExecBossPreProcess(*bossWork);
        ::manager::CharaCtrlResetAllScriptCtrlStatus(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(current_work)));
        updateScriptDataSystem(current_work);

        ::gamecore::SCRDataCtrlWork* ctrl_work =
            getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(initial_work)));
        ::manager::LayoutClass* const chara_work = ctrl_work->playerLayout.get();
        uint32_t aim_node = chara_work->posPtr.addr;
        updateAimIKWork(reinterpret_cast<void*>(static_cast<uintptr_t>(initial_work)),
                        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(aim_node)));

        ::kernel::isysGetThisSubThread();
        SCRExecBossPostProcess(*bossWork);
        scrRunM(1);
    }
}

// Exact port of runBossScriptLoopSimple (RETAIL GAMECORE 0x40140A28)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013B658 -- the same 22 instructions at the retail address
// UPGRADED: mods -- runBossScriptLoopSimple is hookable
inline void runBossScriptLoopSimple(uint32_t* bossWork) {
    AOM_MOD_HOOK(runBossScriptLoopSimple, bossWork);
    ::kernel::isysGetThisSubThread();

    while (true) {
        uint64_t work = static_cast<uint64_t>(static_cast<uint32_t>(
            static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))));
        SCRExecBossPreProcess(*bossWork);
        ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(work)));
        updateScriptDataSystem(work);
        ::kernel::isysGetThisSubThread();
        SCRExecBossPostProcess(*bossWork);
        scrRunM(1);
    }
}

// Exact port of NICO_is_quake_attack_hit_except_boss (RETAIL GAMECORE 0x401440D8)
// UPGRADED: mods -- NICO_is_quake_attack_hit_except_boss is hookable
inline uint64_t NICO_is_quake_attack_hit_except_boss(void* collisionObj) {
    AOM_MOD_HOOK(NICO_is_quake_attack_hit_except_boss, collisionObj);
    uint64_t parentAttr[2];
    parentAttr[0] = 0;
    std::int32_t hasParent = ::manager::GAMEUTIL_get_parent_collision_attribute(
        parentAttr, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(collisionObj)));
    bool nonBoss;
    if ((hasParent != 1) || ((parentAttr[0] & 1) != 0)) {
        nonBoss = false;
    } else {
        nonBoss = true;
    }
    return nonBoss;
}

// Exact port of NICO_is_quake_attack_hit_only_boss (PREVIEW GAMECORE 0x4013E658):
// UPGRADED: mods -- NICO_is_quake_attack_hit_only_boss is hookable
inline uint32_t NICO_is_quake_attack_hit_only_boss(void* collisionObj) {
    AOM_MOD_HOOK(NICO_is_quake_attack_hit_only_boss, collisionObj);
    uint64_t parentAttr[2];
    parentAttr[0] = 0;
    std::int32_t hasParent = ::manager::GAMEUTIL_get_parent_collision_attribute(
        parentAttr, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(collisionObj)));
    bool nonBoss = true;
    if ((hasParent != 1) || ((parentAttr[0] & 1) != 0)) {
        nonBoss = false;
    }
    return !nonBoss;
}

inline void initDeathTentacleNode(uint8_t* obj, void* allocator, uint8_t* param_data, int index_param);

// Exact port of runDeathTentacleChain (RETAIL GAMECORE 0x4014A118)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401445B0 -- the spawned script objects get a 0x2000-byte stack (preview 0x1000)
// UPGRADED: mods -- runDeathTentacleChain is hookable
inline void runDeathTentacleChain(uint32_t* tentacleWords) {
    AOM_MOD_HOOK(runDeathTentacleChain, tentacleWords);
    ::gamecore::DeathTentacleWork* const tentacle = reinterpret_cast<::gamecore::DeathTentacleWork*>(tentacleWords);
    using namespace vu0;

    uint32_t retVal =
        static_cast<uint32_t>(static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    deathTentaclePending() = 0;  // 0x401445FC

    int32_t count = tentacle->pointCount;
    float* ratioArr = tentacle->pointFade.get();

    // Build interpolation ratio table: last 10% of entries get interpolated to 0
    float fadeStart = (float)count - (float)count * 0.099999994f;
    for (int32_t i = 0; i < count; i++) {
        float fi = (float)i;
        if (fi < fadeStart) {
            ratioArr[i] = 1.0f;
        } else {
            ratioArr[i] = AI_GetInterRatio(fi, fadeStart, (float)(count - 1), 1.0f, 0.0f);
        }
    }

    // Build secondary data if field_0x1c > 0
    if (tentacle->ribbonNodeCount > 0) {
        int32_t* subArr = reinterpret_cast<int32_t*>(tentacle->ribbonPathTable.get());
        int32_t n1 = tentacle->pointCount;
        int32_t off8 = 0;

        for (int32_t outer = 0; outer < 2; outer++) {
            float outerF = (float)outer;
            for (int32_t inner = 0; inner < n1; inner++) {
                float* row = reinterpret_cast<float*>(subArr + off8 / 4 + 8);  // +0x20 offset
                if (inner == 0) {
                    *(row - 1) = outerF;  // +0x20 field
                    *row = 0.0f;          // +0x24 field
                } else {
                    *(row - 1) = outerF;
                    *row = 1.0f - (float)(inner % 2) * 0.5f;
                }
                off8 += 12 * 4;  // +0xc * 4 = 48 bytes per entry
            }
            off8 += 8;  // offset between outer loops
        }
    }

    // Main loop: create chained game objects
    int32_t iter;
    for (iter = 0; iter < tentacle->maxNodeCount; iter++) {
        int32_t priority = tentacle->pointCount * 32 + 0x429;
        if (tentacle->ribbonNodeCount <= iter) {
            priority += tentacle->meshNodePriorityAdd;
        }

        if (iter > 2 && iosGetMallocRootPtnRemainSize() < 0x100000)
            break;  // 0x40144844..64

        int64_t allocResult =
            createScriptObj(::kernel::name_registry::handleOf(
                                ::kernel::name_registry::fn::gamecore::jumpToWaitOwnerThenLoopUpdate),  // 4014a2c0
                            0, ::kernel::rootPtn, 0x2000, priority, 8, retVal, 0);
        if (allocResult == 0)
            break;

        const std::uint32_t newObj = tentacle->headNode.addr;
        // 0x40144780 `lw a0,0(s2)`: the new script object's first word is its partition.
        const int32_t objPtn = *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(allocResult));
        uintptr_t child = reinterpret_cast<uintptr_t>(kernel::iosMallocAlign(objPtn, 0x390, 0x10));
        int32_t childInt = static_cast<int32_t>(child);
        ::kernel::ps2mem::ps2ptr<::gamecore::DeathTentacleNodeWork>(static_cast<uint32_t>(childInt))->nextNode.addr =
            0u;

        if (newObj == 0u) {
            tentacle->headNode.addr = static_cast<uint32_t>(childInt);
        } else {
            std::uint32_t tail = ::kernel::ps2mem::ps2ptr<::gamecore::DeathTentacleNodeWork>(newObj)->nextNode.addr;
            if (tail == 0u) {
                ::kernel::ps2mem::ps2ptr<::gamecore::DeathTentacleNodeWork>(newObj)->nextNode.addr =
                    static_cast<uint32_t>(childInt);
            } else {
                while (true) {
                    const std::uint32_t next =
                        ::kernel::ps2mem::ps2ptr<::gamecore::DeathTentacleNodeWork>(tail)->nextNode.addr;
                    if (next == 0u)
                        break;
                    tail = next;
                }
                ::kernel::ps2mem::ps2ptr<::gamecore::DeathTentacleNodeWork>(tail)->nextNode.addr =
                    static_cast<uint32_t>(childInt);
            }
        }

        initDeathTentacleNode(reinterpret_cast<uint8_t*>(child),  // 0x401447D8 lw a1,0(s2)
                              reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(objPtn))),
                              reinterpret_cast<uint8_t*>(tentacle), iter);
        ::manager::setScriptObjArgument(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(allocResult)),
                                        static_cast<int32_t>(child));
        ::manager::SetScriptObjDeleteCallBackFunc(
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(allocResult)),
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::GAMEUTIL_cleanup_object_array),
            static_cast<uint32_t>(child));
        scrRunM(1);
    }

    tentacle->nodeCount = iter;
    tentacle->chainReady = 1;

    if (iter != 0) {
        float* avgVec = tentacle->interestPos;
        float fIter = (float)iter;
        int32_t chainHead = static_cast<int32_t>(tentacle->headNode.addr);
        bool flagSet = false;

        do {
            int32_t totalCount = 0;
            store(avgVec, VF00);  // sqc2 vf0 → zero vector

            int32_t node = chainHead;
            if (node != 0) {
                do {
                    int32_t nodeCount =
                        ::kernel::ps2mem::ps2ptr<::gamecore::DeathTentacleNodeWork>(static_cast<uint32_t>(node))
                            ->interestCount;
                    totalCount += nodeCount;

                    vec4f cur = load(avgVec);
                    vec4f nodePos =
                        load(::kernel::ps2mem::ps2ptr<::gamecore::DeathTentacleNodeWork>(static_cast<uint32_t>(node))
                                 ->interestPos);
                    cur = vadd_xyz(cur, nodePos);
                    store(avgVec, cur);

                    node = static_cast<int32_t>(
                        ::kernel::ps2mem::ps2ptr<::gamecore::DeathTentacleNodeWork>(static_cast<uint32_t>(node))
                            ->nextNode.addr);
                } while (node != 0);
            }

            // Divide by iteration count to get average position
            vec4f avg = load(avgVec);
            avg = vmulbc_x(avg, {::vu0::ps2_div(1.0f, fIter), ::vu0::ps2_div(1.0f, fIter), ::vu0::ps2_div(1.0f, fIter),
                                 ::vu0::ps2_div(1.0f, fIter)});
            store(avgVec, avg);

            reinterpret_cast<uint32_t&>(tentacle->interestPos[3]) = 0x3f800000;
            GAMEUTIL_set_custom_boss_interest_position(avgVec);

            if (totalCount > 0 && !flagSet) {
                deathTentaclePending() = 1;
                flagSet = true;  // 0x40144930 addiu s5,zero,1
            }

            scrRunM(1);
            chainHead = static_cast<int32_t>(tentacle->headNode.addr);
        } while (true);
    }

    deathTentaclePending() = 1;

    do {
        scrRunM(1);
    } while (true);
}

// Exact port of taskKirinBossScriptLoop (RETAIL GAMECORE 0x40160CA8)
// Name invented: not in the binary
// UPGRADED: mods -- taskKirinBossScriptLoop is hookable
inline void taskKirinBossScriptLoop(uint32_t* bossWork) {
    AOM_MOD_HOOK(taskKirinBossScriptLoop, bossWork);
    ::kernel::isysGetThisSubThread();
    while (true) {
        uint64_t obj = static_cast<uint64_t>(static_cast<uint32_t>(
            static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))));
        SCRExecBossPreProcess(*bossWork);
        ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)));
        updateScriptDataSystem(obj);
        ::kernel::isysGetThisSubThread();
        SCRExecBossPostProcess(*bossWork);
        scrRunM(1);
    }
}

// Exact port of taskKnightBossScriptLoop (PREVIEW GAMECORE 0x4015AC28)
// Name invented: not in the binary
// UPGRADED: mods -- taskKnightBossScriptLoop is hookable
inline void taskKnightBossScriptLoop(uint32_t* bossWork) {
    AOM_MOD_HOOK(taskKnightBossScriptLoop, bossWork);
    ::kernel::isysGetThisSubThread();
    while (true) {
        uint64_t obj = static_cast<uint64_t>(static_cast<uint32_t>(
            static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))));
        SCRExecBossPreProcess(*bossWork);
        ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)));
        updateScriptDataSystem(obj);
        ::kernel::isysGetThisSubThread();
        SCRExecBossPostProcess(*bossWork);
        scrRunM(1);
    }
}

// Exact port of taskMammosBossScriptLoop (PREVIEW GAMECORE 0x4015BC10)
// Name invented: not in the binary
// UPGRADED: mods -- taskMammosBossScriptLoop is hookable
inline void taskMammosBossScriptLoop(uint32_t* bossWork) {
    AOM_MOD_HOOK(taskMammosBossScriptLoop, bossWork);
    ::kernel::isysGetThisSubThread();
    while (true) {
        uint64_t obj = static_cast<uint64_t>(static_cast<uint32_t>(
            static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))));
        SCRExecBossPreProcess(*bossWork);
        ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)));
        updateScriptDataSystem(obj);
        ::kernel::isysGetThisSubThread();
        SCRExecBossPostProcess(*bossWork);
        scrRunM(1);
    }
}

// Exact port of taskMinotaurBossScriptLoop (RETAIL GAMECORE 0x40168DB0), unnamed FUN_40168db0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40160E30 -- the same 22 instructions at the retail address
// UPGRADED: mods -- taskMinotaurBossScriptLoop is hookable
inline void taskMinotaurBossScriptLoop(uint32_t* bossWork) {
    AOM_MOD_HOOK(taskMinotaurBossScriptLoop, bossWork);
    ::kernel::isysGetThisSubThread();

    while (true) {
        uint64_t work = static_cast<uint64_t>(static_cast<uint32_t>(
            static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))));
        SCRExecBossPreProcess(*bossWork);
        ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(work)));
        updateScriptDataSystem(work);
        ::kernel::isysGetThisSubThread();
        SCRExecBossPostProcess(*bossWork);
        scrRunM(1);
    }
}

// Exact port of taskMinotaurABossScriptLoop (RETAIL GAMECORE 0x40169460), unnamed FUN_40169460
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401612C0 -- the same 22 instructions at the retail address
// UPGRADED: mods -- taskMinotaurABossScriptLoop is hookable
inline void taskMinotaurABossScriptLoop(uint32_t* bossWork) {
    AOM_MOD_HOOK(taskMinotaurABossScriptLoop, bossWork);
    ::kernel::isysGetThisSubThread();

    while (true) {
        uint64_t work = static_cast<uint64_t>(static_cast<uint32_t>(
            static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))));
        SCRExecBossPreProcess(*bossWork);
        ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(work)));
        updateScriptDataSystem(work);
        ::kernel::isysGetThisSubThread();
        SCRExecBossPostProcess(*bossWork);
        if (AOM_DBG_ON(DiagBoss)) {  // host trace, AOM_DIAG_BOSS
            static unsigned s_iter = 0;
            static std::uint32_t s_motion = 0;
            const std::uintptr_t cc = reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(work))));
            ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
            const std::uint32_t motion = cc ? ccObj->animation.curAnimation.addr : 0u;
            if (motion != s_motion) {  // current motion record, read by SCRConditionMyselfMotionCheck (0x401FBD8C)
                s_motion = motion;
                const std::uint32_t* m =
                    motion ? reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(motion)) : nullptr;
                AOM_DBG_LOG("[boss-trace] iter=%u motion=0x%08x [%08x %08x %08x %08x]", s_iter, motion, m ? m[0] : 0u,
                            m ? m[1] : 0u, m ? m[2] : 0u, m ? m[3] : 0u);
            }
            if ((s_iter++ % 60u) == 0u) {
                const auto o = static_cast<std::int32_t>(work);
                const auto bw = static_cast<std::uintptr_t>(static_cast<std::uint32_t>(
                    ::gamecore::SCRGetBossWork(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(work)))));
                const auto lc = reinterpret_cast<uintptr_t>(
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(o))));
                const auto dc = reinterpret_cast<std::uintptr_t>(
                    ::gamecore::getSCRDataCtrlWork(reinterpret_cast<void*>(static_cast<std::uintptr_t>(work))));
                const float* p = lc ? reinterpret_cast<const float*>(lc) : nullptr;
                AOM_DBG_LOG("[boss-trace] iter=%u obj=0x%08x life=%.2f/%.2f pos=(%.2f,%.2f,%.2f) mode=0x%08x",
                            s_iter - 1u, static_cast<unsigned>(o),
                            bw ? reinterpret_cast<const ::gamecore::BossWork*>(bw)->life : -1.0f,
                            bw ? reinterpret_cast<const ::gamecore::BossWork*>(bw)->maxLife : -1.0f, p ? p[4] : 0.0f,
                            p ? p[5] : 0.0f, p ? p[6] : 0.0f,
                            dc ? reinterpret_cast<const ::gamecore::SCRDataCtrlWork*>(dc)->nowMode.addr : 0u);
            }
        }
        scrRunM(1);
    }
}

inline uint32_t SCRSetLWSGeometryWithZY(uint64_t obj, std::int32_t parentObj, uint64_t* localPos, uint64_t zDir,
                                        uint64_t yDir);  // script/scr_set.h

// Exact port of taskMinotaurCBossScriptLoop (RETAIL GAMECORE 0x401694F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401618B0 -- when +0x4200 is set the loop deletes the held weapon and drops the falling one at the sword node, facing the node's Z axis
// UPGRADED: mods -- taskMinotaurCBossScriptLoop is hookable
inline void taskMinotaurCBossScriptLoop(uint32_t* bossWork) {
    AOM_MOD_HOOK(taskMinotaurCBossScriptLoop, bossWork);
    using namespace vu0;

    // sp+0x00 node position, sp+0x10 Z axis, sp+0x20 node quaternion.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x30, 0x10);
    float* const pos = reinterpret_cast<float*>(s_frame);
    float* const zAxis = reinterpret_cast<float*>(s_frame + 0x10);
    float* const quat = reinterpret_cast<float*>(s_frame + 0x20);
    ::gamecore::MinotaurCWork* const work = reinterpret_cast<::gamecore::MinotaurCWork*>(bossWork);

    const std::uint32_t self = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());

    while (true) {
        uint64_t current = static_cast<uint64_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
        SCRExecBossPreProcess(*bossWork);
        ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(current)));
        updateScriptDataSystem(current);
        if (work->weaponDropRequest != 0) {
            ::kernel::isysRequestDeleteObj(work->weaponDefaultLws);
            ::manager::GetMotionNodeQuaternionPos(
                quat, pos, ::kernel::ps2mem::ps2ptr<std::uint8_t>(self),
                static_cast<std::int32_t>(::kernel::xff_import::importedRecordField(
                    "SkelFocusDef_MINOTAUR_SWORD", offsetof(::manager::SkelFocusDef, focusNode))),
                1);
            ::kernel::StabilizeToYRotQuaternion(quat);
            store(zAxis, quat_axis_z(load(quat)));
            ::manager::ForceUnparentLayoutObj(work->weaponFallLws);
            SCRSetLWSGeometryWithZY(static_cast<std::uint32_t>(work->weaponFallLws), 0,
                                    reinterpret_cast<std::uint64_t*>(pos), reinterpret_cast<std::uintptr_t>(zAxis),
                                    reinterpret_cast<std::uintptr_t>(::YUnitVector));
            ::_SCRStartLWS(static_cast<std::uint32_t>(work->weaponFallLws), -1, 4, 0);
            work->weaponDropRequest = 0;
        }
        ::kernel::isysGetThisSubThread();
        SCRExecBossPostProcess(*bossWork);
        scrRunM(1);
    }
}

// Exact port of bossScriptTaskLoop (PREVIEW GAMECORE 0x40186610)
// Name invented: not in the binary
// UPGRADED: mods -- bossScriptTaskLoop is hookable
inline void bossScriptTaskLoop(uint32_t* bossWork) {
    AOM_MOD_HOOK(bossScriptTaskLoop, bossWork);
    ::kernel::isysGetThisSubThread();
    while (true) {
        uint64_t work = static_cast<uint64_t>(static_cast<uint32_t>(
            static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))));
        SCRExecBossPreProcess(*bossWork);
        ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(work)));
        updateScriptDataSystem(work);
        ::kernel::isysGetThisSubThread();
        SCRExecBossPostProcess(*bossWork);
        scrRunM(1);
    }
}

// Exact port of getBossCloudObj (PREVIEW GAMECORE 0x40188280)
// UPGRADED: mods -- getBossCloudObj is hookable
inline void* getBossCloudObj() {
    AOM_MOD_HOOK(getBossCloudObj);
    return reinterpret_cast<void*>(static_cast<uintptr_t>(bossCloudObj()));
}

// Exact port of bossDemoPlayerBreakDownEnd (PREVIEW GAMECORE 0x401883B0)
// UPGRADED: mods -- bossDemoPlayerBreakDownEnd is hookable
inline void bossDemoPlayerBreakDownEnd() {
    AOM_MOD_HOOK(bossDemoPlayerBreakDownEnd);
    // sect 5 base 0x40208DF0 + addend 0x1568 = 0x4020A358 (preview cell).
    bossDemoPlayerBreakDownState() = 2;  // 401883bc
}

inline void setSnakePatrolLayoutFlag(void* obj);  // script/scr_data_ctrl.h

// Exact port of runBossScriptLoopWithAttacks (RETAIL GAMECORE 0x401BA690)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A6568 -- snake C work at +0x5A80.., damage state 3 no longer swells, setSnakePatrolLayoutFlag each frame; character class offsets
// UPGRADED: mods -- runBossScriptLoopWithAttacks is hookable
inline void runBossScriptLoopWithAttacks(uint32_t* bossWork) {
    AOM_MOD_HOOK(runBossScriptLoopWithAttacks, bossWork);
    ::gamecore::SnakeCWork* const snake = reinterpret_cast<::gamecore::SnakeCWork*>(bossWork);
    uintptr_t owner = static_cast<uintptr_t>(
        static_cast<uint32_t>(static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))));
    do {
        uintptr_t obj = static_cast<uintptr_t>(static_cast<uint32_t>(
            static_cast<uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()))));
        SCRExecBossPreProcess(*bossWork);
        ::manager::CharaCtrlResetAllScriptCtrlStatus(reinterpret_cast<void*>(static_cast<std::uintptr_t>(obj)));
        updateScriptDataSystem(obj);
        ::manager::CharacterClass* motion =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(owner)));
        uintptr_t record = static_cast<uintptr_t>(motion->additionMotions);
        snake->fadeFront = 0;
        snake->fadeCenter = 0;
        snake->fadeBack = 0;
        ::manager::DamageClass* damage =
            ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(owner)));
        for (int32_t index = 0; index < reinterpret_cast<::manager::CharacterClass*>(
                                            reinterpret_cast<char*>(::manager::GetCharacterClass(
                                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(owner)))))
                                            ->additionMotionCount;
             index++) {
            if (reinterpret_cast<const ::manager::AdditionMotion*>(record)->state != ::manager::kAdditionMotionFree) {
                if (snake->deflateEnd == 0) {
                    int32_t kind = reinterpret_cast<const ::manager::AdditionMotion*>(record)->curAnimation;
                    if (::kernel::xff_import::rd32(
                            ::kernel::xff_import::resolveImport("MotionKind_SNAKE_C_F_DEFLATE0")) == kind ||
                        ::kernel::xff_import::rd32(
                            ::kernel::xff_import::resolveImport("MotionKind_SNAKE_C_F_DEFLATE1")) == kind) {
                        snake->fadeFront = 1;
                        ::manager::CharaCtrlSetScriptCtrlStatus(
                            reinterpret_cast<void*>(owner),
                            ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                                ::kernel::xff_import::rd32(
                                    ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRSnakeFadeFront")))
                                ->statusBit);
                    } else if (::kernel::xff_import::rd32(
                                   ::kernel::xff_import::resolveImport("MotionKind_SNAKE_C_M_DEFLATE0")) == kind ||
                               ::kernel::xff_import::rd32(
                                   ::kernel::xff_import::resolveImport("MotionKind_SNAKE_C_M_DEFLATE1")) == kind) {
                        snake->fadeCenter = 1;
                        ::manager::CharaCtrlSetScriptCtrlStatus(
                            reinterpret_cast<void*>(owner),
                            ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                                ::kernel::xff_import::rd32(
                                    ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRSnakeFadeCenter")))
                                ->statusBit);
                    } else if (::kernel::xff_import::rd32(
                                   ::kernel::xff_import::resolveImport("MotionKind_SNAKE_C_B_DEFLATE0")) == kind ||
                               ::kernel::xff_import::rd32(
                                   ::kernel::xff_import::resolveImport("MotionKind_SNAKE_C_B_DEFLATE1")) == kind) {
                        snake->fadeBack = 1;
                        ::manager::CharaCtrlSetScriptCtrlStatus(
                            reinterpret_cast<void*>(owner),
                            ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                                ::kernel::xff_import::rd32(
                                    ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRSnakeFadeBack")))
                                ->statusBit);
                    }
                }
                if (damage != 0) {
                    int32_t damage_state = damage->weaponType;
                    if (damage_state == ::manager::kDamageWeaponBow ||
                        damage_state == ::manager::kDamageWeaponExplosiveBow ||
                        damage_state == ::manager::kDamageWeaponHarpoon) {  // 401ba7e8..f8
                        int32_t kind = reinterpret_cast<const ::manager::AdditionMotion*>(record)->curAnimation;
                        if (::kernel::xff_import::rd32(
                                ::kernel::xff_import::resolveImport("MotionKind_SNAKE_C_F_DEFLATE_SWELLING")) == kind) {
                            if (nico_GetCharacterAttackedGPAttr(reinterpret_cast<void*>(owner),
                                                                ::manager::kCollisionAttrPartsMask) ==
                                ::manager::kCollisionPartsHead2) {
                                ::manager::CharaCtrlSetScriptCtrlStatus(
                                    reinterpret_cast<void*>(owner),
                                    ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                                        ::kernel::xff_import::rd32(
                                            ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRSnakeFadeFront")))
                                        ->statusBit);
                                _SCRPlayLWSWithTargetAttackedPoint(
                                    ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                        "ScriptAnimationObjDef_SNAKE_BAG_FADE_EFF")),
                                    reinterpret_cast<void*>(owner));
                            }
                        } else if (::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                       "MotionKind_SNAKE_C_M_DEFLATE_SWELLING")) == kind) {
                            if (nico_GetCharacterAttackedGPAttr(reinterpret_cast<void*>(owner),
                                                                ::manager::kCollisionAttrPartsMask) ==
                                ::manager::kCollisionPartsBellyR) {
                                ::manager::CharaCtrlSetScriptCtrlStatus(
                                    reinterpret_cast<void*>(owner),
                                    ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                                        ::kernel::xff_import::rd32(
                                            ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRSnakeFadeCenter")))
                                        ->statusBit);
                                _SCRPlayLWSWithTargetAttackedPoint(
                                    ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                        "ScriptAnimationObjDef_SNAKE_BAG_FADE_EFF")),
                                    reinterpret_cast<void*>(owner));
                            }
                        } else if (::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                       "MotionKind_SNAKE_C_B_DEFLATE_SWELLING")) == kind &&
                                   nico_GetCharacterAttackedGPAttr(reinterpret_cast<void*>(owner),
                                                                   ::manager::kCollisionAttrPartsMask) ==
                                       ::manager::kCollisionPartsBellyL) {
                            ::manager::CharaCtrlSetScriptCtrlStatus(
                                reinterpret_cast<void*>(owner),
                                ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                                    ::kernel::xff_import::rd32(
                                        ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRSnakeFadeBack")))
                                    ->statusBit);
                            _SCRPlayLWSWithTargetAttackedPoint(
                                ::kernel::xff_import::rd32(
                                    ::kernel::xff_import::resolveImport("ScriptAnimationObjDef_SNAKE_BAG_FADE_EFF")),
                                reinterpret_cast<void*>(owner));
                        }
                    }
                }
            }
            record += 0x80;
        }
        snake->deflateEnd = 0;                                     // 401ba8e0
        setSnakePatrolLayoutFlag(reinterpret_cast<void*>(owner));  // 401ba8e4
        ::kernel::isysGetThisSubThread();
        SCRExecBossPostProcess(*bossWork);
        scrRunM(1);
    } while (true);
}
}  // namespace gamecore
