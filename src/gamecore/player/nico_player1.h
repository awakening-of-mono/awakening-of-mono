#pragma once
#include "../../debug/debug_hooks_backend.h"
#include <cstdint>
#include "player_loop_decls.h"
#include "../boss/boss_status_struct.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../script/character_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "sword_extract_mot_list_struct.h"
#include "../../manager/motion/motion_kind_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace nico {
inline void scrRunM(int count);
}
namespace manager {
inline int32_t ExecEff(uint64_t animeNode, int64_t obj, uint32_t parentObj, uint32_t linkGroup, uint64_t geoPtr);
inline void CharaCtrlSetOutsideScriptCtrlStatus(uint8_t* obj, int bitIndex);
inline int32_t CheckPositionInsideOfJudgeVolumeObject(int32_t* resultBuf, int32_t obj, const uint32_t* resource,
                                                      const float* pos);
}  // namespace manager
void* get_game_camera(void* cameraman);
namespace gamecore {
inline void updateOmakeDisplayVisibility(uintptr_t playerWork);
inline std::int32_t nico_GetPlayerCharacterRidingHorseObject(uint64_t obj);
inline uint32_t StageManagerCheckAreaExist(const float* position);
int bossStatGetActiveBoss();
inline void* get_main_cameraman();
inline int32_t get_object_interest_mode_target_game_camera(const char* gameCam);
inline void set_object_interest_mode_target_game_camera(char* gameCam, int32_t target);
namespace player_input_leaves_re {
inline std::int32_t GAMEUTIL_is_push_or_down_1p_button(std::int32_t mode, std::int32_t bit);
inline std::uintptr_t GetPlayerControlButtonContext();
}  // namespace player_input_leaves_re
namespace objlist_re {
inline int32_t SearchNearestObjByGroup(uint32_t groupId, const void* posRef, uint32_t* outObj, float* outDist);
}  // namespace objlist_re
namespace player_power_re {
static inline float getAttackPowerRatio();
}  // namespace player_power_re
namespace player_start_re {

namespace np1_link {
using ::nico::scrRunM;
using ::gamecore::player_input_leaves_re::GetPlayerControlButtonContext;
using ::gamecore::player_input_leaves_re::GAMEUTIL_is_push_or_down_1p_button;
using ::gamecore::initializePlayerState;
using ::gamecore::StageManagerCheckAreaExist;
using ::gamecore::objlist_re::SearchNearestObjByGroup;
using ::updatePowerWork;
using ::gamecore::bossStatBootChk;
using ::gamecore::nico_GetPlayerCharacterRidingHorseObject;
}  // namespace np1_link

// Exact port of isPlayerInActiveBossJudgeVolume (RETAIL GAMECORE 0x40174100)
// Name invented: not in the binary
// The boss status row's +0xE0 ref is resolved to its block base only (+0x10, no index term).
inline std::int32_t isPlayerInActiveBossJudgeVolume(std::uint32_t obj) {
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t undef = static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol);
    const std::uint32_t row = static_cast<std::uint32_t>(::gamecore::bossStatGetActiveBoss());
    if (row == 0)
        return 0;
    const auto headOf = [](std::uint32_t cell) -> std::uint32_t {
        const std::uint32_t off = *ps2ptr<std::uint32_t>(cell) & ::kernel::ps2mem::kBackRefOffsetMask;
        return off != 0 ? *ps2ptr<std::uint32_t>(cell - off) : 0u;
    };
    const std::uint32_t volCell = row + offsetof(BossStatus, battleAreas[0]);
    std::uint32_t head = headOf(volCell);
    if (head == 0 || head == undef || ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(head)->dataAdrs == 0)
        return 0;
    head = headOf(volCell);
    const std::uint32_t vol =
        (head != 0 && head != undef) ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(head)->dataAdrs : 0u;
    if (*ps2ptr<std::uint32_t>(vol + 8u) == 0)
        return 0;
    const std::uint32_t resCell = row + offsetof(BossStatus, battleAreas[1]);
    const std::uint32_t tag = *ps2ptr<std::uint32_t>(resCell);
    const std::uint32_t rh = headOf(resCell);
    const std::uint32_t res =
        (rh != 0 && rh != undef)
            ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(rh)->dataAdrs +
                  ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(rh)->type->recordSize
            : 0u;
    if (res == 0)
        return 0;
    std::int32_t judgeOut[24];
    ::manager::LayoutClass* const lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<uint8_t>(obj))));
    return ::manager::CheckPositionInsideOfJudgeVolumeObject(
        judgeOut, static_cast<std::int32_t>(*ps2ptr<std::uint32_t>(vol + 8u)), ps2ptr<const std::uint32_t>(resCell),
        ps2ptr<const float>(lc->posPtr.addr));
}

// Exact port of nico_player1 (RETAIL GAMECORE 0x40176990)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4016EA08 -- sword-extract effect, avoid timer, jump low/middle/high from the power ratio, boss-exist / near (no far), camera interest and whistle; the sight update moves after the avoid test
// Entered through nico_playerstart's tail isysJumpSubThread(nico_player1, aiwork), so the
// argument arrives as the scheduler's void* work cell.
inline void hostEntry_nico_player1(void* work) {
    const std::uint32_t aiwork = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(work));
    ::gamecore::PlayerWork* const aiworkObj = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(aiwork);
    namespace L = plh_link;
    namespace N = np1_link;
    using namespace ::gamecore::player_collupd_re;  // MVHIST_Update / ColCont_Update / ColCont2_Update
    using ::kernel::ps2mem::ps2ptr;
    const auto ctrlKey = [](const char* def) {
        return importedRecordField(def, offsetof(::gamecore::ScriptCtrlDef, statusBit));
    };
    const auto objPtr = [](std::uint32_t o) { return reinterpret_cast<void*>(static_cast<std::uintptr_t>(o)); };
    // gcGlobalVar 0x4022C4F0.
    const auto gcw = [](std::uint32_t off) -> std::uint32_t {
        return *::kernel::ps2mem::ps2ptr<const std::uint32_t>(
            static_cast<std::uint32_t>(cell::gamecore::gcGlobalVar + off));
    };

    const std::uint32_t obj = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());  // s5
    N::initializePlayerState(static_cast<std::int32_t>(aiwork));

    std::uint64_t frame = 0;
    for (;;) {
        // Rider visibility byte.
        ::manager::CharacterClass* const s1cc = ::manager::GetCharacterClass(ps2ptr<uint8_t>(obj));
        bool vis = false;
        const std::int64_t horse = N::nico_GetPlayerCharacterRidingHorseObject(static_cast<std::uint64_t>(obj));
        if (horse == 0) {
            vis = true;
        } else {
            ::manager::CharacterClass* const hcc = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                    ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(horse))))));
            if (static_cast<std::uint32_t>(hcc->checkAreaExist) == 0) {
                vis = true;
            } else {
                ::manager::LayoutClass* const hlc =
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                        ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(horse)))));
                vis = N::StageManagerCheckAreaExist(
                          ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(hlc->posPtr.addr))) != 0;
            }
        }
        s1cc->visible = vis;

        MVHIST_Update(aiwork + offsetof(::gamecore::PlayerWork, mvhistE00), obj);

        const std::uint32_t o4 = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
        ::manager::CharacterClass* const cc =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(
                reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(ps2ptr<uint8_t>(o4)))));
        const std::uint32_t mode = cc->controlMode;
        const auto modeIs = [mode](const char* name) {
            return mode == ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(name));
        };
        const bool colFlag = modeIs("ControlMode_PLAYER_JUMP_ATTACK") || modeIs("ControlMode_PLAYER_JUMP") ||
                             modeIs("ControlMode_PLAYER_RUN_FALL") || modeIs("ControlMode_PLAYER_HANG_AFTER_FALL") ||
                             modeIs("ControlMode_PLAYER_JUMP_WATER");

        ColCont_Update(aiwork + offsetof(::gamecore::PlayerWork, colContDC0), o4, colFlag);
        ColCont2_Update(aiwork + offsetof(::gamecore::PlayerWork, colCont2DD0), o4);
        // sect-5 0x4022D860 / 0x4022D868: the ColCont2 status pair and the work's +0xDE0 word.
        playerLastAttrStatus() = aiworkObj->colCont2DD0.colStatus;
        playerLastParentObj() = aiworkObj->colCont2DD0.parentObj;

        updateWaterSwimmingAnimation(aiwork);

        if (aiworkObj->player1State == 1) {
            ::manager::CharaCtrlSetScriptCtrlStatus(objPtr(obj), ctrlKey("ScriptCtrlDef_SCRPlayerLockBeginFlyWeapon"));
            const std::uintptr_t ctx = N::GetPlayerControlButtonContext();
            // ctx is &GcGlobalVar::playerControlButtonContext[0].
            const std::uint32_t bit = ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(ctx))[3];
            if (N::GAMEUTIL_is_push_or_down_1p_button(0, static_cast<std::int32_t>(bit)) == 0)
                aiworkObj->player1State = 0;
        } else {
            ::manager::CharaCtrlResetScriptCtrlStatus(objPtr(obj),
                                                      ctrlKey("ScriptCtrlDef_SCRPlayerLockBeginFlyWeapon"));
        }

        const std::int64_t mk = ::manager::GAMEUTIL_get_motion_kind(static_cast<std::int32_t>(obj));
        if (mk != 0 &&
            ((static_cast<std::uint32_t>(
                  ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<std::uint32_t>(mk))->cameraFlags) >>
              9) &
             1u) == 1u) {
            ::manager::GetMotionNodeQuaternionPos(&aiworkObj->attentionRot[0], &aiworkObj->attentionPos[0],
                                                  reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(obj)),
                                                  0x10000, 1);
        }

        resetAccumulateAttackFlagUnlessMotion49(obj, aiwork);

        {
            const std::uint32_t o = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
            std::uint32_t outObj = 0;
            float outDistSq = 0.0f;
            if (L::chkPossessWeapon(9) == 0) {
                ::manager::LayoutClass* const lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                    reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<uint8_t>(o))));
                const std::int64_t hit = N::SearchNearestObjByGroup(
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->pickUpObjGroup)),
                    reinterpret_cast<const void*>(static_cast<std::uintptr_t>(lc->posPtr.addr)), &outObj, &outDistSq);
                if (hit != 0) {
                    const std::uint32_t pd = aiworkObj->editWorkInitData.addr;
                    const float r = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(pd + 0x74));
                    if (outDistSq < r * r) {
                        aiworkObj->pickUpObj.addr = static_cast<std::uint32_t>(hit);
                        ::manager::CharaCtrlSetScriptCtrlStatus(objPtr(o), ctrlKey("ScriptCtrlDef_SCRPlayerPickUp"));
                    }
                }
            }
        }

        findNearestObject3D(aiwork);
        updatePlayerStruggle(aiwork);

        // Sword-extract list entries are 8 bytes {packed ref, frame f}; the first entry for the current
        // motion with anim[+0xC] * anim[+0x2C] < f <= anim[+8] * anim[+0x2C] fires the effect.
        {
            const std::uint32_t o = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
            const std::uintptr_t anim =
                reinterpret_cast<std::uintptr_t>(::manager::GetAnimationClass(ps2ptr<std::uint8_t>(o)));
            const std::uint32_t list = ::kernel::xff_import::resolveImport("SH_SwordExtractMotListDEFAULT");
            const std::int32_t n =
                static_cast<std::int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(list)->count);
            std::uint32_t e = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(list)->dataAdrs;
            const std::uint32_t key = ::kernel::ps2mem::ps2ptr<::manager::AnimationClass>(anim)->curAnimation.addr;
            const std::uint32_t undef = static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol);
            for (std::int32_t i = 0; i < n;
                 ++i, e += static_cast<std::uint32_t>(sizeof(::gamecore::SwordExtractMotList))) {
                const std::uint32_t tag = rd32(e);
                const std::uint32_t rec = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                                              ? rd32(e - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                                              : 0u;
                const std::uint32_t r =
                    (rec != 0 && rec != undef)
                        ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(rec)->dataAdrs +
                              ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                                  ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(rec)->type->recordSize
                        : 0u;
                if (r != key)
                    continue;
                const float speed = ::kernel::ps2mem::ps2ptr<::manager::AnimationClass>(anim)->invMotionStretchRatio;
                const float extractFrame = ps2ptr<::gamecore::SwordExtractMotList>(e)->frame;
                if (::kernel::ps2mem::ps2ptr<::manager::AnimationClass>(anim)->pastAnimationFrame * speed <
                        extractFrame &&
                    extractFrame <= ::kernel::ps2mem::ps2ptr<::manager::AnimationClass>(anim)->animationFrame * speed) {
                    ::manager::ExecEff(
                        static_cast<std::uint64_t>(::kernel::xff_import::rd32(
                            ::kernel::xff_import::resolveImport("ScriptRequestEffectDef_SWORDEXTRACT"))),
                        0, o, 0u,
                        static_cast<std::uint64_t>(aiwork + offsetof(::gamecore::PlayerWork, weaponGeometryPointer)));
                    break;
                }
            }
        }

        // Avoid timer (work +0x164): 0.2 while the gcGlobalVar +0x32C button is held, counting down
        // after; the +0x31C button raises SCRPlayerAvoid while it runs, outside __gameMode bit 0.
        {
            const std::uint32_t o = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
            const ::kernel::IosPadData* const pad = &::manager::padManagerData()->state;
            float& avoid = aiworkObj->avoidTimer;
            const std::uint32_t holdBit = 1u << (gcw(0x32C) & 31u);
            if ((pad->pressed & holdBit) != 0) {
                avoid = __builtin_bit_cast(float, 0x3E4CCCCCu);
            } else if ((pad->held & holdBit) == 0) {
                avoid = 0.0f;
            } else {
                const float v = avoid - gcGlobal()->gameDelta;
                avoid = (v <= 0.0f) ? 0.0f : v;
            }
            if ((reinterpret_cast<const std::uint32_t&>(::__gameMode()) & 1u) == 0 && 0.0f < avoid &&
                (pad->pressed & (1u << (gcw(0x31C) & 31u))) != 0)
                ::manager::CharaCtrlSetScriptCtrlStatus(objPtr(o), ctrlKey("ScriptCtrlDef_SCRPlayerAvoid"));
        }

        updateWeaponSightState(obj, aiwork);
        checkPlayerObjectDistanceCollision(aiwork);

        {
            ::kernel::isysGetThisSubThread();
            const std::uint32_t o = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
            const std::uint32_t pd = aiworkObj->editWorkInitData.addr;
            const auto pf = [pd](std::uint32_t off) {
                return *::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(pd + off));
            };
            if (N::updatePowerWork(pf(0x18), pf(0x1C), pf(0x20), o) != 0) {
                const char* def = "ScriptCtrlDef_SCRPlayerJumpHigh";
                if (::gamecore::player_power_re::getAttackPowerRatio() < __builtin_bit_cast(float, 0x3EA8F5C2u))
                    def = "ScriptCtrlDef_SCRPlayerJumpLow";
                else if (::gamecore::player_power_re::getAttackPowerRatio() < __builtin_bit_cast(float, 0x3F28F5C2u))
                    def = "ScriptCtrlDef_SCRPlayerJumpMiddle";
                ::manager::CharaCtrlSetScriptCtrlStatus(objPtr(o), ctrlKey(def));
            }
        }

        {
            const std::uint32_t o = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
            const std::int64_t boss = ::gamecore::SCRGetFirstObj(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
            if (boss != 0 && N::bossStatBootChk() > 0) {
                const std::uint32_t row = static_cast<std::uint32_t>(::gamecore::bossStatGetActiveBoss());
                ::gamecore::BossStatus* const rowObj = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(row);
                ::manager::CharaCtrlSetScriptCtrlStatus(objPtr(o), ctrlKey("ScriptCtrlDef_SCRPlayerBossExist"));
                if (row != 0) {
                    using namespace vu0;
                    ::manager::LayoutClass* const plc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<uint8_t>(o))));
                    ::manager::LayoutClass* const blc =
                        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                            ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(boss)))));
                    const vec4f d =
                        vsub(load(ps2ptr<uint8_t>(plc->posPtr.addr)), load(ps2ptr<uint8_t>(blc->posPtr.addr)));
                    const float distXZ =
                        vsqrt(detail_vu0::vuAdd(detail_vu0::vuMul(d.x, d.x), detail_vu0::vuMul(d.z, d.z)));
                    if (distXZ <= rowObj->playerNearDist)
                        ::manager::CharaCtrlSetScriptCtrlStatus(objPtr(o), ctrlKey("ScriptCtrlDef_SCRPlayerBossNear"));
                }
            }
        }

        checkXZDistanceThresholds(aiwork);
        {
            const std::uint32_t o = static_cast<std::uint32_t>(::kernel::isysGetThisSubThread());
            if (L::_omakeSelectFlagChk(0x18) != 0)
                ::manager::CharaCtrlSetScriptCtrlStatus(objPtr(o), ctrlKey("ScriptCtrlDef_SCRPlayerParachute"));
        }
        ::gamecore::updateOmakeDisplayVisibility(static_cast<std::uintptr_t>(aiwork));

        {
            const std::int64_t boss = ::gamecore::SCRGetFirstObj(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
            char* const gameCam = static_cast<char*>(get_game_camera(::gamecore::get_main_cameraman()));
            const std::int32_t interest = ::gamecore::get_object_interest_mode_target_game_camera(gameCam);
            if (boss != 0 && isPlayerInActiveBossJudgeVolume(obj) != 0) {
                if (interest == 0)
                    ::gamecore::set_object_interest_mode_target_game_camera(gameCam, 1);
                ::manager::CharaCtrlSetOutsideScriptCtrlStatus(reinterpret_cast<uint8_t*>(objPtr(obj)),
                                                               ctrlKey("ScriptCtrlDef_SCRPlayerWhistle"));
            } else if (interest == 1) {
                ::gamecore::set_object_interest_mode_target_game_camera(gameCam, 0);
            }
        }

        if ((frame % 60) == 0) {
            AOM_DBG_ERR("[player1] obj=0x%08x aiwork=0x%08x frame=%llu mode=0x%08x "
                        "colFlag=%d (yield loop iterating)\n",
                        obj, aiwork, static_cast<unsigned long long>(frame), mode, static_cast<int>(colFlag));
        }
        ++frame;
        N::scrRunM(1);  // the cooperative host-fiber yield
        ::manager::CharaCtrlResetAllScriptCtrlStatus(objPtr(obj));
    }
}

}  // namespace player_start_re
}  // namespace gamecore
