#pragma once
#include "../stage/stage_layout_struct.h"

#include <cstdint>
#include "../../kernel/isys/sheet_header_struct.h"
#include "../ios/isys_accessors.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/xff_import_backend.h"
#include "../boss/coop_colossus_target_backend.h"
#include "../boss/boss_status_struct.h"
#include "../script/scr_mode_status_struct.h"

// GAMECORE 0x401BAA50 -- body at global scope in camera/camera_etc_condition.h
void set_post_boss_dead_playable_flag_camera_etc_condition(void* cameraman, int32_t flag);

namespace gamecore {

inline void addPlayerMaxHp(float delta);               // player/attack_power_decay.h
inline void addPlayerMaxGrip(float amount);            // player/grip.h
float _gameFWorkChk(int32_t index);                    // gamestat/game_f_work.h
inline bool aom_bossRushAfterKill(std::int32_t next);  // ui/boss_rush_backend.h

// Exact port of st_boss_dead (RETAIL GAMECORE 0x401951E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40187C78 -- 0xEC rows; alert/eye-camera disable around the body, P_DOWN BGM replaces the swap sound, max HP / grip are added from the row, time attack never signals GAME_ENDING
// UPGRADED: coop -- the colossus's death runs in player 1's context; the kill's max HP and grip go to every player, each in its own context
// UPGRADED: boss_rush -- during a Boss Rush the jump to the next colossus (or the run's end) replaces JUMP_HOKORA / GAME_ENDING
// UPGRADED: mods -- st_boss_dead is hookable
inline void st_boss_dead(void* taskData) {
    AOM_MOD_HOOK(st_boss_dead, taskData);
    namespace xi = ::kernel::xff_import;
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t undef = static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol);
    auto decode = [undef](std::uint32_t ref) -> std::uint32_t {
        const std::uint32_t w = xi::rd32(ref);
        const std::uint32_t off = w & ::kernel::ps2mem::kBackRefOffsetMask;
        const std::uint32_t rec = off != 0 ? xi::rd32(ref - off) : 0u;
        if (rec == 0 || rec == undef)
            return 0;
        return ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(rec)->dataAdrs +
               ((w >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                   ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(rec)->type->recordSize;
    };

    const std::uint32_t boss = static_cast<std::uint32_t>(::gamecore::bossStatGetActiveBoss());  // 40195210
    ::gamecore::BossStatus* const bossObj = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(boss);
    BossStatus* const row = bossObj;
    ::gamecore::coopReleaseColossi();
    void* const self = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    ::gamecore::scrInit(self);                           // 40195224
    ::manager::scriptIntrAllDeleteJump(self);            // 4019522c
    xi::wr32(cell::gamecore::gameflowAlertDisable, 1u);  // gameflowAlertDisable, 40195240
    ::gamecore::gameflowBossEyeCameraDisable(1);         // 4019523c
    ::gamecore::setSmallManagerSystemLock(1);            // 40195244

    if (boss != 0) {
        const std::uint64_t bossGroupObj = ::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));  // 40195258
        ::gamecore::gameflowSetPauseEnable(0);                                                      // 40195264
        if (xi::rd32(cell::gamecore::gstatTimeAttackMode) != 0) {  // gstatTimeAttackMode
            ::gamecore::gStatStopTimeAttack();                     // 40195278
        }
        const std::uintptr_t anim = reinterpret_cast<std::uintptr_t>(
            ::manager::GetAnimationClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(bossGroupObj))));
        const std::uint32_t sync = decode(boss + offsetof(BossStatus, deathMotion));  // 40195288
        while (*reinterpret_cast<const std::uint32_t*>(anim) != sync)
            ::gamecore::scrRun();  // 401952f0..fc
        ::gamecore::scrRun();      // 40195304

        if (((row->flags >> 1) & 1u) != 0)        // flags bit 1 (R1), 4019530c
            ::manager::YattsukeSetPlayerR1ON(1);  // 40195320

        if (row->deadStage != 0) {                                                                    // 4019532c
            ::gamecore::stagemanager_loadstagecore(::kernel::rootPtn, row->deadStage, row->area, 0);  // 4019533c
            const std::uint64_t obj2 = ::gamecore::SCRGetFirstObj(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));  // 40195344
            const std::uintptr_t anim2 = reinterpret_cast<std::uintptr_t>(
                ::manager::GetAnimationClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj2))));
            const std::uint32_t sync2 = decode(boss + offsetof(BossStatus, deadStageMotion));  // 40195358
            while (*reinterpret_cast<const std::uint32_t*>(anim2) != sync2)
                ::gamecore::scrRun();  // 401953c0..cc
            // a1 = obj2 at 4019543c is dead: retail effect_death overwrites a1 before reading it.
            ::gamecore::effect_death(xi::rd32(decode(boss + offsetof(BossStatus, deathEffectDef)) + 8u));  // 40195438
        }

        xi::wr32(cell::gamecore::bossCloudState, 4u);                           // 4019544c (delay slot)
        void* const cameraman = ::gamecore::get_main_cameraman();               // 40195448
        ::set_post_boss_dead_playable_flag_camera_etc_condition(cameraman, 1);  // 4019545c
        while ((xi::rd32(cell::gamecore::__gameMode) & 1u) != 0)
            ::gamecore::scrRun();             // __gameMode
        ::manager::YattsukeSetPlayerR1ON(0);  // 40195490

        int bgm;
        while ((bgm = ::gamecore::bgmStandby(xi::rd32(xi::resolveImport("AdpcmSeq_P_DOWN")), 0, 0, 0)) == 0)
            ::gamecore::scrRun();  // 401954a0..c0
        while (::gamecore::CheckDeathTentacle() != 0)
            ::gamecore::scrRun();                                                                  // 401954d0..e0
        if (::gamecore::bgmChkStandbyComplete(ps2ptr<int>(static_cast<std::uint32_t>(bgm))) != 0)  // 401954e8
            ::gamecore::bgmPlay(100.0f, ps2ptr<char>(static_cast<std::uint32_t>(bgm)));            // 40195500

        xi::wr32(cell::gamecore::bossDemoPlayerBreakDownState, 0u);  // 40195514 (delay slot)
        ::gamecore::SetPlayerStatusDispSw(1);                        // 40195510
        if (xi::rd32(cell::gamecore::gstatTimeAttackMode) == 0) {    // 40195518
            ::gamecore::coopForEachPlayer([row](int player) {
                ::gamecore::addPlayerMaxHp(row->playerMaxHpBonus);      // 40195524
                ::gamecore::addPlayerMaxGrip(row->playerMaxGripBonus);  // 4019552c
                if (::kernel::platform::coopOn())
                    std::fprintf(stderr, "[coop-boss] kill reward: player %d max HP %.1f grip %.1f\n", player + 1,
                                 ::gamecore::_gameFWorkChk(0x0b), ::gamecore::_gameFWorkChk(0x0c));
            });
        }

        ::gamecore::SCRDataCtrlWork* const ctrlWork =
            ::gamecore::getSCRDataCtrlWork(reinterpret_cast<void*>(static_cast<std::uintptr_t>(bossGroupObj)));
        if (decode(ctrlWork->stageList.addr) != 0) {  // 40195540..9c
            const char* const battleEndMot = "StageData_PLAYER_BATTLE_END_MOT";
            if (::gamecore::stagemanager_checkstageAlreadyLoadedByStageData(
                    static_cast<int>(xi::rd32(xi::resolveImport(battleEndMot)))) == 0) {  // 401955a8
                ::gamecore::PauseGame(1);                                                 // 401955b8
                while (::gamecore::stagemanager_checkstageAlreadyLoadedByStageData(
                           static_cast<int>(xi::rd32(xi::resolveImport(battleEndMot)))) == 0) {
                    ::gamecore::scrRun();
                }
                ::gamecore::ReleaseGame(1);  // 401955e0
            }
        }

        while (xi::rd32(cell::gamecore::bossDemoPlayerBreakDownState) == 0) {  // 401955ec
            const std::uint64_t player = ::gamecore::SCRGetFirstObj(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));  // 40195600
            ::manager::CharaCtrlSetOutsideScriptCtrlStatus(
                reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(player)),
                static_cast<int>(::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(
                                     xi::rd32(xi::resolveImport("ScriptCtrlDef_SCRPlayerBreakDown")))
                                     ->statusBit));
            ::gamecore::scrRun();
        }
        ::set_post_boss_dead_playable_flag_camera_etc_condition(cameraman, 0);  // 40195630
        while (xi::rd32(cell::gamecore::bossDemoPlayerBreakDownState) != 2)
            ::gamecore::scrRun();  // 40195650..5c
        ::gamecore::bgmStop(reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(bgm))),
                            nullptr, 2.0f);  // 40195670

        const std::uint32_t stageCore = row->deadStage;  // 40195678
        if (stageCore != 0) {
            ::gamecore::stagemanager_unloadstagecore(stageCore);  // 40195684
            ::manager::endBossDeathEffect();                      // 4019568c
        }
        ::gamecore::bossStatSetDeadBoss(static_cast<std::int32_t>(boss));   // 40195694
        ::gamecore::SetPlayerStatusDispSw(0);                               // 4019569c
        xi::wr32(cell::gamecore::playerEnableDeath, 1u);                    // playerEnableDeath (delay slot)
        const std::int32_t next = ::gamecore::bossStatSrhSheetAliveBoss();  // 401956ac
        if (::gamecore::aom_bossRushAfterKill(next)) {
        } else if (next == 0 && xi::rd32(cell::gamecore::gstatTimeAttackMode) == 0) {            // 401956b8 / 401956c4
            ::manager::scriptIntrSignal(xi::rd32(xi::resolveImport("ScrIntrDef_GAME_ENDING")));  // 401956d0
        } else {
            ::manager::scriptIntrSignal(xi::rd32(xi::resolveImport("ScrIntrDef_JUMP_HOKORA")));  // 401956e0
            ::gamecore::bossStatSetActiveBoss(next);                                             // 401956e8
        }
        ::gamecore::gameflowSetPauseEnable(1);  // 401956f0
    }

    xi::wr32(cell::gamecore::gameflowAlertDisable, 0u);  // gameflowAlertDisable, 40195700
    ::gamecore::gameflowBossEyeCameraDisable(0);         // 401956fc
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<std::uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::st_boss_status))),
                                taskData);  // 40195738
}

inline void YattsukeGetSeamlessAreaCenter(float* out, int32_t areaIndex);  // stage/area_preload_and_connect_points.h

// UNRECOVERABLE: obj's ORDER relative to the six floats (independent GPR/FP pools make every
// interleaving byte-identical on PS2).  CHOICE: obj first, as the
// definition (gameflow/gameflow_accessors.h) has it.
void gameflowSetPos(void* obj, float posX, float posY, float posZ, float rotYDeg, float rotXDeg, float rotZDeg);

// Exact port of bossStatSekibanJumpSetHorsePos (RETAIL GAMECORE 0x401107E8)
// UPGRADED: mods -- bossStatSekibanJumpSetHorsePos is hookable
inline void bossStatSekibanJumpSetHorsePos(::gamecore::BossStatus* boss) {
    AOM_MOD_HOOK(bossStatSekibanJumpSetHorsePos, boss);
    using namespace vu0;

    uint8_t* horse = reinterpret_cast<uint8_t*>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup))));
    if (horse == nullptr) {
        return;
    }

    // Load boss position and negate X/Z
    const BossStatus* const row = boss;
    float boss_x = row->horseRestartPoint[0];
    float boss_z = row->horseRestartPoint[2];
    float boss_y = row->horseRestartPoint[1];
    float boss_w = 1.0f;

    vec4f boss_pos;
    boss_pos.x = -boss_x;
    boss_pos.y = boss_y;
    boss_pos.z = -boss_z;
    boss_pos.w = boss_w;

    // Get bone offset (bone index from boss+0x51)
    uint32_t bone_idx = row->area;
    vec4f bone_offset;
    YattsukeGetSeamlessAreaCenter(&bone_offset.x, static_cast<int32_t>(bone_idx));

    // Add bone offset to boss position (VU0 vadd.xyz)
    vec4f result;
    result.x = boss_pos.x + bone_offset.x;
    result.y = boss_pos.y + bone_offset.y;
    result.z = boss_pos.z + bone_offset.z;
    result.w = boss_pos.w;

    // Set horse position (negate X/Z again)
    float horse_x = -result.x;
    float horse_y = result.y;
    float horse_z = -result.z;
    float horse_rotX = row->horseRestartPoint[3];  // 4011087c lwc1 f16,112(s0)

    gameflowSetPos(horse, horse_x, horse_y, horse_z,
                   0.0f,        // f15 rotY -- 40110888 mtc1 zero,f15
                   horse_rotX,  // f16 rotX
                   0.0f);       // f17 rotZ -- 40110890 mov.s f17,f15
}

extern std::uint32_t* g_bossStatusBase;  // &SH_BossStatusDEFAULT
inline void SCRSetDispFlag(int obj, int accessSwitch);

// Exact port of bossStatInitCloudLayout (RETAIL GAMECORE 0x4010FE88)
// UPGRADED: mods -- bossStatInitCloudLayout is hookable
// Each boss row's +0x10 ref names a layout entry whose +4 ref names the cloud object: shown until the
// row's flag (+0x18) is set.
inline void bossStatInitCloudLayout() {
    AOM_MOD_HOOK(bossStatInitCloudLayout);
    namespace xi = ::kernel::xff_import;
    const std::uint32_t undef = static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol);
    const std::uint32_t imp = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(g_bossStatusBase));
    const std::uint32_t base = (undef ^ imp) != 0 ? imp : 0u;  // 4010feb0 movz
    const std::int32_t count = static_cast<std::int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count);
    if (count <= 0)
        return;
    auto resolve = [undef](std::uint32_t ref) -> std::uint32_t {
        const std::uint32_t w = xi::rd32(ref);
        const std::uint32_t off = w & ::kernel::ps2mem::kBackRefOffsetMask;
        const std::uint32_t rec = off != 0 ? xi::rd32(ref - off) : 0u;
        if (rec == 0 || rec == undef)
            return 0u;
        return ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(rec)->dataAdrs +
               ((w >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                   ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(rec)->type->recordSize;
    };
    std::uint32_t row = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
    for (std::int32_t n = count; n != 0; --n, row += sizeof(BossStatus)) {
        const std::uint32_t entry = resolve(row + offsetof(BossStatus, cloudParent));
        if (entry == 0)
            continue;
        const std::uint32_t cloud = resolve(entry + static_cast<std::uint32_t>(offsetof(StageLayout, gameObjectRef)));
        const int obj = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<GameObject>(cloud)->loadedObj);  // no null test: an unresolved ref reads page 0
        SCRSetDispFlag(obj, _gameFlagChk(::kernel::ps2mem::ps2ptr<BossStatus>(row)->deadFlag) != 0 ? 0 : 1);
    }
}

}  // namespace gamecore
