#pragma once
#include <cstdint>
#include <cstring>

#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../boss/coop_colossus_target_backend.h"
#include "../boss/boss_status_struct.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../path/user_path_work_struct.h"
#include "scr_data_ctrl_work_struct.h"
#include "scr_mode_status_struct.h"
#include "../boss/boss_chara_work_struct.h"

namespace gamecore {

extern std::int32_t DldSysUndefSymbol;

inline bool aom_netColossusBrain(std::uint32_t obj, SCRDataCtrlWork* ctrl,
                                 bool* reenter);  // link/bridges/net_colossus.h

// Exact port of updateScriptDataSystem (RETAIL GAMECORE 0x4021ABA8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F8C38 -- script control work and character class offsets; arrow thrust
// work, start-cancel clear, gaze mode 5, horse way check, retail worm setters, degrees times pi/180
// UPGRADED: coop -- a colossus targets a player on its body, then for a while who hit it, else the nearest
// UPGRADED: online -- a colossus another machine controls takes its modes from that machine
// UPGRADED: mods -- updateScriptDataSystem is hookable
// a0 = the script object.
inline void updateScriptDataSystem(std::uint64_t objArg) {
    AOM_MOD_HOOK(updateScriptDataSystem, objArg);
    using u32 = std::uint32_t;
    using ::kernel::ps2mem::ps2ptr;

    void* const obj = reinterpret_cast<void*>(static_cast<std::uintptr_t>(objArg));
    const std::int32_t obj32 = static_cast<std::int32_t>(objArg);

    bool motionStarted = false;
    const u32 ctrlWorkAddr =
        static_cast<u32>((reinterpret_cast<std::uintptr_t>(::gamecore::GetSCRCharaAIWorkPtr(obj)) + 19u) &
                         ~static_cast<std::uintptr_t>(15u));
    ::gamecore::UserPathWorkEx* const pathWorkEx = ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWorkEx>(ctrlWorkAddr);
    ::gamecore::SCRDataCtrlWork* const scrCtrl = ::kernel::ps2mem::ps2ptr<::gamecore::SCRDataCtrlWork>(ctrlWorkAddr);
    ::gamecore::UserPathWork* const pathWorkObj = ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(ctrlWorkAddr);
    const int ctrlW = static_cast<int>(
        ctrlWorkAddr + offsetof(::gamecore::SCRDataCtrlWork, moveCtrlWork));  // the leg / bird / worm / horse work
    const int ctrlW2 = static_cast<int>(
        ctrlWorkAddr + offsetof(::gamecore::SCRDataCtrlWork, secondMoveCtrlWork));  // the second (bird) work of type 4
    const u32 perceptionAddr = ctrlWorkAddr + offsetof(::gamecore::SCRDataCtrlWork, perceptionWork);
    constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35

    scrCtrl->modeChanged = 0u;
    bool modeMatched = false;  // sp+0x10
    const u32 firstObj = ::gamecore::coopColossusTarget(
        static_cast<u32>(obj32),
        static_cast<u32>(::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));  // gcGlobalVar+0x2B0
    scrCtrl->playerObj.addr = firstObj;                                      // delay slot of the exit branch
    if (firstObj == 0u)
        return;
    if (::gamecore::CheckSCRCharaAIWorkPtr(reinterpret_cast<void*>(static_cast<std::uintptr_t>(firstObj))) == 0)
        return;
    scrCtrl->playerLayout.addr = static_cast<u32>(reinterpret_cast<uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(firstObj)))));
    if (static_cast<u32>(
            ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
                                                  ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj32)))))
                ->demoMotionMode) == 1u)
        return;

    ::gamecore::updatePerceptionWork(static_cast<std::uintptr_t>(objArg));
    ::gamecore::updateAngryWork(obj);
    ::gamecore::updateEyeWork(obj);
    ::gamecore::updateArrowThrustWork(obj, scrCtrl->arrowThrustWork);

    scrCtrl->targetAttr = 0u;
    {
        const u32 cur = scrCtrl->nowMode.addr;
        u32 vol = 0;
        if (cur != 0u) {
            const u32 ref = cur + static_cast<u32>(offsetof(SCRModeStatus, targetAttrVolume));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                vol = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (cur != 0u && vol != 0u) {
            const u32 surface = ps2ptr<SCRTargetAttrVolume>(vol)->targetAttrSurface;
            if (surface != 0u) {
                ::manager::CheckCollisionInsideOfSurfaceXZ(
                    &scrCtrl->targetAttr, static_cast<std::int32_t>(surface),
                    ::kernel::ps2mem::ps2ptr<const float>(
                        ps2ptr<::manager::LayoutClass>(scrCtrl->playerLayout.addr)->posPtr.addr));
            }
        }
    }

    if (static_cast<std::int32_t>(static_cast<u32>(scrCtrl->ctrlType)) != -1) {
        ::gamecore::updateUserPathWorkEx(obj, ps2ptr<std::uint8_t>(ctrlWorkAddr),
                                         static_cast<std::int32_t>(scrCtrl->playerObj.addr));
    }
    scrCtrl->randomVal = ::kernel::iosGetRandom();
    if (static_cast<u32>(pathWorkEx->exMode) == static_cast<u32>(::gamecore::kUserPathExSubPointAngle)) {
        const std::int32_t t = static_cast<std::int32_t>(static_cast<u32>(scrCtrl->ctrlType));
        if (t == ::gamecore::kMoveCtrlMulti || t == ::gamecore::kMoveCtrlHorse || t == ::gamecore::kMoveCtrlFastLeg ||
            t == ::gamecore::kMoveCtrlSlowLeg) {
            ::gamecore::setAttainModePathWork(static_cast<std::intptr_t>(ctrlWorkAddr),
                                              static_cast<u32>(pathWorkEx->exAttainMode));
        }
    }

    // Jump table indexed by ctrl type + 1 (sltiu 8).
    switch (static_cast<u32>(scrCtrl->ctrlType) + 1u) {
    case ::gamecore::kMoveCtrlFastLeg + 1:
        ::gamecore::updateFastLegCtrlWork(obj, ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)),
                                          ps2ptr<std::uint8_t>(ctrlWorkAddr));
        break;
    case ::gamecore::kMoveCtrlSlowLeg + 1:
        ::gamecore::updateSlowLegCtrlWork(static_cast<std::uintptr_t>(objArg), static_cast<std::uintptr_t>(ctrlW),
                                          static_cast<std::uintptr_t>(ctrlWorkAddr), scrCtrl->playerObj.addr);
        break;
    case ::gamecore::kMoveCtrlBird + 1:
        ::gamecore::updateBirdCtrlWork(obj, ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)),
                                       ps2ptr<std::uint8_t>(ctrlWorkAddr));
        break;
    case ::gamecore::kMoveCtrlWorm + 1:
        ::gamecore::updateWormCtrlWork(obj, ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)),
                                       ps2ptr<std::uint8_t>(ctrlWorkAddr));
        break;
    case ::gamecore::kMoveCtrlMulti + 1:
        ::gamecore::updateSlowLegCtrlWork(static_cast<std::uintptr_t>(objArg), static_cast<std::uintptr_t>(ctrlW),
                                          static_cast<std::uintptr_t>(ctrlWorkAddr), scrCtrl->playerObj.addr);
        ::gamecore::updateBirdCtrlWork(obj, ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW2)),
                                       ps2ptr<std::uint8_t>(ctrlWorkAddr));
        break;
    case ::gamecore::kMoveCtrlBird2 + 1:
        // UNRECOVERABLE: what the host does at `jal updateBirdCtrl2Work` (R_MIPS_26
        // sym.sect=0 sym.addr=0). No module of preview, retail or e3demo exports the name, so the
        // PS2 loader binds it to the DldSysUndefSymbol trap (unported rule-4(b)). CHOICE: the
        // import resolver's null route, as initScriptDataSystem does for createBirdCtrl2Work.
        // Tie-breaker: it keeps the task alive where the PS2 trap would park it.
        ::kernel::xff_import::resolveImport("updateBirdCtrl2Work");
        break;
    case ::gamecore::kMoveCtrlHorse + 1:
        ::gamecore::updateHorseCtrlWork(obj, ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)),
                                        ps2ptr<std::uint8_t>(ctrlWorkAddr));
        break;
    default:
        break;
    }

    {
        const u32 cur = scrCtrl->nowMode.addr;
        if (cur != 0u) {
            u32 mode = 0;
            {
                const u32 ref = cur;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                    mode = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            u32 gaze = 0;
            {
                const u32 ref = mode + static_cast<u32>(offsetof(SCRFixStatus, gazeStatus));
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                    gaze = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            if (gaze != 0u && ps2ptr<SCRGazeStatus>(gaze)->gazeTargetKind == ::gamecore::kGazeTargetPerception) {
                ::gamecore::setPosGazeCtrlWork(&scrCtrl->gazeCtrlWork,
                                               reinterpret_cast<const float*>(ps2ptr<std::uint8_t>(perceptionAddr)));
            } else if (gaze != 0u &&
                       ps2ptr<SCRGazeStatus>(gaze)->gazeTargetKind == ::gamecore::kGazeTargetNearBossObj) {
                // The first object (gcGlobalVar+0x270) when it is within the active boss's range of
                // this object in XZ, else the target.
                const u32 first = static_cast<u32>(::gamecore::SCRGetFirstObj(
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup))));
                const u32 boss = static_cast<u32>(::gamecore::bossStatGetActiveBoss());
                ::gamecore::BossStatus* const bossObj = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(boss);
                ::manager::LayoutClass* posLayout = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
                    static_cast<std::uint32_t>(scrCtrl->playerLayout.addr));
                if (first != 0u && boss != 0u) {
                    using namespace vu0;
                    ::manager::LayoutClass* const self =
                        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj32)));
                    ::manager::LayoutClass* const firstLc =
                        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(first)));
                    const vec4f a = load(ps2ptr<std::uint8_t>(self->posPtr.addr));
                    const vec4f b = load(ps2ptr<std::uint8_t>(firstLc->posPtr.addr));
                    vec4f d = vsub(a, b);
                    d.x = d.x * d.x;
                    d.z = d.z * d.z;
                    const float dist = vsqrt(d.x + d.z);
                    if (dist <= bossObj->playerNearDist) {
                        posLayout = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(
                            static_cast<u32>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(first)))))));
                    }
                }
                ::gamecore::setPosGazeCtrlWork(&scrCtrl->gazeCtrlWork, ps2ptr<const float>(posLayout->posPtr.addr));
            }
        }
    }
    ::gamecore::updateGazeCtrlWork(obj, reinterpret_cast<u32*>(&scrCtrl->gazeCtrlWork),
                                   ps2ptr<std::uint8_t>(ctrlWorkAddr),
                                   reinterpret_cast<u32*>(ps2ptr<std::uint8_t>(perceptionAddr)));

    if (scrCtrl->orientCheckCtrl.addr != 0u && scrCtrl->orientCheckMotion != 0u) {
        bool found = false;
        if (::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj32)))
                ->animation.curAnimation.addr == scrCtrl->orientCheckMotion) {
            found = true;
        } else {
            u32 entry = static_cast<u32>(
                ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
                                                      ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj32)))))
                    ->additionMotions);
            for (std::int32_t i = 0; i < static_cast<std::int32_t>(static_cast<u32>(
                                             ps2ptr<::manager::CharacterClass>(
                                                 reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
                                                     ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj32)))))
                                                 ->additionMotionCount));
                 ++i, entry += static_cast<u32>(sizeof(::manager::AdditionMotion))) {
                if (ps2ptr<::manager::AdditionMotion>(entry)->state != ::manager::kAdditionMotionFree &&
                    scrCtrl->orientCheckMotion ==
                        static_cast<std::uint32_t>(ps2ptr<::manager::AdditionMotion>(entry)->curAnimation)) {
                    found = true;
                }
            }
        }
        if (!found) {
            ::manager::CharaCtrlSetScriptCtrlStatus(obj,
                                                    ps2ptr<ScriptCtrlDef>(scrCtrl->orientCheckCtrl.addr)->statusBit);
        } else {
            scrCtrl->orientCheckCtrl.addr = 0u;
            scrCtrl->orientCheckMotion = 0u;
        }
    }

    if (static_cast<u32>(::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            &gcGlobal()->bossGroup)))) == static_cast<u32>(objArg) &&  // gcGlobalVar+0x2B8
        static_cast<u32>(scrCtrl->deathStartMotion) != 0u &&
        static_cast<u32>(scrCtrl->deathStartMotion) ==
            ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
                                                  ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj32)))))
                ->controlMode &&
        scrCtrl->nowMode.addr != scrCtrl->deathMode.addr) {
        const std::intptr_t boss = ::gamecore::SCRGetBossWork(static_cast<const char*>(obj));
        if (ps2ptr<::gamecore::BossWork>(static_cast<u32>(boss))->life <= 0.0f) {
            motionStarted = true;
            scrCtrl->modeMotionStarted = motionStarted;
            scrCtrl->nextMode.addr = scrCtrl->deathMode.addr;
        }
    }

    if (::gamecore::aom_netColossusBrain(static_cast<u32>(obj32), scrCtrl, &modeMatched))
        motionStarted = true;

    bool tryNext = false;
    if (static_cast<u32>(scrCtrl->modeMotionStarted) == 0u) {
        ::manager::CharacterClass* const cc =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj32)))));
        const u32 cur = scrCtrl->nowMode.addr;
        u32 motion = 0;
        {
            const u32 ref = cur + static_cast<u32>(offsetof(SCRModeStatus, modeMotion));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                motion = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                         tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (cc->animation.curAnimation.addr == motion) {
            scrCtrl->modeMotionStarted = 1u;
        } else if (cur != 0u) {
            u32 ctrl = 0;
            {
                const u32 ref = cur + static_cast<u32>(offsetof(SCRModeStatus, enterCtrl));
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                    ctrl = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            if (ctrl != 0u)
                ::manager::CharaCtrlSetScriptCtrlStatus(obj, ps2ptr<ScriptCtrlDef>(ctrl)->statusBit);
        }
        tryNext = static_cast<u32>(scrCtrl->modeMotionStarted) != 0u;
    } else {
        tryNext = true;
    }
    if (tryNext && !motionStarted) {
        const u32 cur = scrCtrl->nowMode.addr;
        u32 table = 0;
        if (cur != 0u) {
            const u32 ref = cur + static_cast<u32>(offsetof(SCRModeStatus, orientList));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                table = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (cur != 0u && table != 0u) {
            // The transition table: 12-byte entries ended by *SCRConditionDef_ORIENT_FINISH.
            u32 e = table;
            const u32 finish = *ps2ptr<u32>(::kernel::xff_import::resolveImport("SCRConditionDef_ORIENT_FINISH"));
            for (;;) {
                u32 cond = 0;
                {
                    const u32 ref = e;
                    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                    const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                    if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                        cond = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                }
                if (finish == cond)
                    break;
                if (ps2ptr<SCRModeOrient>(e)->minLapsedTime <= scrCtrl->orientLapsedTime &&
                    ::gamecore::execCondition(objArg, static_cast<std::uint64_t>(e)) != 0) {
                    u32 target = 0;
                    {
                        const u32 ref = e + static_cast<u32>(offsetof(SCRModeOrient, nextMode));
                        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                        const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                        if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                            target = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                     tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                    }
                    scrCtrl->nextMode.addr = target;
                    modeMatched = true;
                    break;
                }
                e += static_cast<u32>(sizeof(SCRModeOrient));
            }
        }
    }

    bool changed = true;  // s0
    if (scrCtrl->nowMode.addr == scrCtrl->nextMode.addr && !modeMatched) {
        changed = false;
    } else if (scrCtrl->nowMode.addr != 0u) {
        const u32 cur = scrCtrl->nowMode.addr;
        u32 ctrl = 0;
        {
            const u32 ref = cur + static_cast<u32>(offsetof(SCRModeStatus, exitCtrl));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                ctrl = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (ctrl != 0u) {
            u32 ctrlTable = 0;
            {
                const u32 ref = cur + static_cast<u32>(offsetof(SCRModeStatus, exitCtrl));
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                    ctrlTable = base;
            }
            if (ps2ptr<::kernel::SheetHeader>(ctrlTable)->type.addr ==
                ::kernel::xff_import::resolveImport("_ScriptCtrlDef")) {
                ::manager::CharaCtrlSetScriptCtrlStatus(obj, ps2ptr<ScriptCtrlDef>(ctrl)->statusBit);
            } else {
                scrCtrl->demoCtrl.addr = ctrl;
                ::gamecore::createScrDemoManager(obj);
            }
        }
        u32 endMotion = 0;
        if (!motionStarted) {
            const u32 ref = scrCtrl->nowMode.addr + static_cast<u32>(offsetof(SCRModeStatus, exitMotion));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                endMotion = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                            tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (!motionStarted && endMotion != 0u) {
            ::manager::CharacterClass* const cc =
                ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
                    ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj32)))));
            u32 endMotion2 = 0;
            {
                const u32 ref = scrCtrl->nowMode.addr + static_cast<u32>(offsetof(SCRModeStatus, exitMotion));
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                    endMotion2 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                 tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            changed = cc->animation.curAnimation.addr == endMotion2;
        }
        if (changed)
            ::gamecore::execSCRBaseFunc(
                obj, ps2ptr<std::uint8_t>(scrCtrl->nowMode.addr + static_cast<u32>(offsetof(SCRModeStatus, exitFunc))));
    }

    if (changed) {
        u32 next = 0;
        {
            const u32 ref = scrCtrl->nextMode.addr;
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                next = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        ::gamecore::setCreateTempAttain(static_cast<std::intptr_t>(ctrlWorkAddr),
                                        ps2ptr<SCRFixStatus>(next)->createTempAttain);
        ::gamecore::setGPSelectMode(ps2ptr<std::uint8_t>(ctrlWorkAddr),
                                    static_cast<int>(ps2ptr<SCRFixStatus>(next)->gpSelectMode));
        ::gamecore::setGpReferencePathEx(ps2ptr<std::uint8_t>(ctrlWorkAddr),
                                         static_cast<int>(ps2ptr<SCRFixStatus>(next)->gpReferencePathEx));
        ::gamecore::setForceInitPathEx(ps2ptr<std::uint8_t>(ctrlWorkAddr), 1);
        ::gamecore::setUserPathExMode(static_cast<int>(ctrlWorkAddr),
                                      static_cast<int>(ps2ptr<SCRFixStatus>(next)->userPathExMode));
        ::gamecore::setSCRAttainRange(
            static_cast<std::uint64_t>(ctrlWorkAddr),
            reinterpret_cast<u32*>(ps2ptr<std::uint8_t>(next + static_cast<u32>(offsetof(SCRFixStatus, attainRange)))));
        ::setAttackHeadDataFormNewMode(objArg);
        u32 perception = 0;
        {
            const u32 ref = next + static_cast<u32>(offsetof(SCRFixStatus, perceptionParam));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                perception = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                             tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (perception != 0u) {
            ::gamecore::setPerceptionParam(reinterpret_cast<u32*>(ps2ptr<std::uint8_t>(perceptionAddr)), perception);
        }
        ::gamecore::setSCRGazeStatus(
            obj32, static_cast<std::intptr_t>(ctrlWorkAddr),
            static_cast<std::intptr_t>(next + static_cast<u32>(offsetof(SCRFixStatus, gazeStatus))));

        // Jump table indexed by ctrl type + 1 (sltiu 8).
        switch (static_cast<u32>(scrCtrl->ctrlType) + 1u) {
        case ::gamecore::kMoveCtrlFastLeg + 1: {
            u32 r = 0;
            {
                const u32 ref = scrCtrl->nextMode.addr;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                    r = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            const SCRFastStatus* const st = ps2ptr<SCRFastStatus>(r);
            ::gamecore::_setExecBaseMoveWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)), st->exec);
            ::gamecore::setAttainModePathWork(static_cast<std::intptr_t>(ctrlWorkAddr), st->attainMode);
            ::gamecore::setDashFastLegCtrlWork(ctrlW, st->dash);
            ::gamecore::setFinalAttainWalkFastLegCtrlWork(ctrlW, st->finalAttainWalk);
            ::gamecore::setAllowMaxSpeedFastLegCtrlWork(ctrlW, st->allowMaxSpeed);
            ::gamecore::setBackFastLegCtrlWork(ctrlW, st->back);
            ::gamecore::setNotFastTurnFastLegCtrlWork(ctrlW, st->notFastTurn);
            ::gamecore::setRunStopTurnFastLegCtrlWork(ctrlW, st->runStopTurn);
            ::gamecore::setWalkStopTurnFastLegCtrlWork(ctrlW, st->walkStopTurn);
            ::gamecore::setCurveCollisionFastLegCtrlWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)),
                                                         static_cast<std::int32_t>(st->curveCollision));
            ::gamecore::setRunStopTurnAngleFastLegCtrlWork(st->runStopTurnAngle,
                                                           ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)));
            ::gamecore::_setBackVolumeBaseMoveWork(
                reinterpret_cast<char*>(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW))),
                static_cast<std::int32_t>(r + static_cast<u32>(offsetof(SCRFastStatus, backVolume))));
            break;
        }
        case ::gamecore::kMoveCtrlSlowLeg + 1: {
            u32 r = 0;
            {
                const u32 ref = scrCtrl->nextMode.addr;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                    r = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            const SCRSlowStatus* const st = ps2ptr<SCRSlowStatus>(r);
            ::gamecore::_setExecBaseMoveWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)), st->exec);
            ::gamecore::setAttainModePathWork(static_cast<std::intptr_t>(ctrlWorkAddr), st->attainMode);
            ::gamecore::setAttainRadPathWork(__builtin_bit_cast(u32, st->attainRadDeg * kDegToRad),
                                             static_cast<int>(ctrlWorkAddr));
            ::gamecore::setDashSlowLegCtrlWork(ctrlW, st->dash);
            ::gamecore::setStabilizeYSlowLegCtrlWork(ctrlW, st->stabilizeY);
            ::gamecore::setMoveModeSlowLegCtrlWork(ctrlW, st->moveMode);
            ::gamecore::setMotScaleMaxSlowLegCtrlWork(st->motScaleMax, ctrlW);
            ::gamecore::setGuardModeSlowLegCtrlWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)),
                                                    static_cast<int>(st->guardMode));
            ::gamecore::_setBackVolumeBaseMoveWork(
                reinterpret_cast<char*>(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW))),
                static_cast<std::int32_t>(r + static_cast<u32>(offsetof(SCRSlowStatus, backVolume))));
            ::gamecore::_setSlideVolumeBaseMoveWork(
                reinterpret_cast<char*>(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW))),
                static_cast<std::int32_t>(r + static_cast<u32>(offsetof(SCRSlowStatus, slideVolume))));
            break;
        }
        case ::gamecore::kMoveCtrlBird + 1: {
            u32 r = 0;
            {
                const u32 ref = scrCtrl->nextMode.addr;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                    r = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            const SCRBirdStatus* const st = ps2ptr<SCRBirdStatus>(r);
            ::gamecore::_setExecBaseMoveWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)), st->exec);
            ::gamecore::setAttainModePathWork(static_cast<std::intptr_t>(ctrlWorkAddr), st->attainMode);
            ::gamecore::setParamBirdCtrlWork(st->thrustAccel, st->gravityAccel, st->dragCoff, st->levelMinSpeed,
                                             st->minSpeed, st->brakeDragCoff, st->maxPitchRateDeg, st->maxTurnRateDeg,
                                             ctrlW, st->turnRollRatio, st->rotInterpTime);
            ::gamecore::setFlapWingBirdCtrlWork(ctrlW, st->flapWing);
            ::gamecore::setHoveringBirdCtrlWork(ctrlW, static_cast<int>(st->hovering));
            ::gamecore::setHoverAttackBirdCtrlWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)),
                                                   static_cast<int>(st->hoverAttack));
            if (st->routeAttack != 0u) {
                ::gamecore::setRouteAttackBirdCtrlWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)));
            } else {
                ::gamecore::resetRouteAttackBirdCtrlWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)));
            }
            break;
        }
        case ::gamecore::kMoveCtrlWorm + 1: {
            u32 r = 0;
            {
                const u32 ref = scrCtrl->nextMode.addr;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                    r = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            const int ik = static_cast<int>(::gamecore::getWormIKWork(obj));
            const SCRWormStatus* const st = ps2ptr<SCRWormStatus>(r);
            ::gamecore::_setExecBaseMoveWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)), st->exec);
            ::gamecore::setAttainModePathWork(static_cast<std::intptr_t>(ctrlWorkAddr), st->attainMode);
            ::gamecore::setAttainSpeedWormCtrlWork(st->attainSpeed, ctrlW);
            ::gamecore::setAttackParamWormCtrlWork(st->attackParam, ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)));
            ::gamecore::retail::setOffsetParamWormCtrlWork(obj32, st->offsetParam0, st->offsetParam1,
                                                           ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)),
                                                           st->offsetMode);
            ::gamecore::setRotParamWormCtrlWork(st->rotInterp, st->rotLimitDeg, static_cast<std::intptr_t>(ctrlW));
            ::gamecore::retail::setWorldPitchLimitWormCtrlWork(st->worldPitchLimitLowerDeg, st->worldPitchLimitUpperDeg,
                                                               static_cast<std::intptr_t>(ctrlW));
            ::gamecore::setChkKeepHitWormCtrlWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)),
                                                  static_cast<int>(st->chkKeepHit));
            ::gamecore::setSelfEvasionUpWormCtrlWork(static_cast<std::intptr_t>(ctrlW),
                                                     static_cast<std::int32_t>(st->selfEvasionUp));
            ::gamecore::setFallGravCoffWormCtrlWork(st->fallGravCoff, ctrlW);
            ::gamecore::setMaxFallSpeedWormCtrlWork(st->maxFallSpeed, ctrlW);
            ::gamecore::setGroundFrictionCoffWormCtrlWork(st->groundFrictionCoff, ctrlW);
            ::gamecore::setUnderFrictionCoffWormCtrlWork(st->underFrictionCoff, ctrlW);
            ::gamecore::setWormIKNodeLimit(st->ikNodeLimit, ik);
            ::gamecore::setWormIKBankInterpSec(st->ikBankInterpSec, ik);
            ::gamecore::setWormIKBoundDynamics(st->ikBoundDynamics0, st->ikBoundDynamics1, st->ikBoundDynamics2, ik);
            break;
        }
        case ::gamecore::kMoveCtrlMulti + 1: {
            const u32 cur = scrCtrl->nextMode.addr;
            u32 statusTable = 0;
            {
                const u32 ref = cur;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                    statusTable = base;
            }
            if (ps2ptr<::kernel::SheetHeader>(statusTable)->type.addr ==
                ::kernel::xff_import::resolveImport("_SCRSlowStatus")) {
                u32 r = 0;
                {
                    const u32 ref = cur;
                    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                    const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                    if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                        r = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                            tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                }

                const SCRSlowStatus* const st = ps2ptr<SCRSlowStatus>(r);
                ::gamecore::_setExecBaseMoveWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)), st->exec);
                ::gamecore::setAttainModePathWork(static_cast<std::intptr_t>(ctrlWorkAddr), st->attainMode);
                ::gamecore::setAttainRadPathWork(__builtin_bit_cast(u32, st->attainRadDeg * kDegToRad),
                                                 static_cast<int>(ctrlWorkAddr));
                ::gamecore::setDashSlowLegCtrlWork(ctrlW, st->dash);
                ::gamecore::setStabilizeYSlowLegCtrlWork(ctrlW, st->stabilizeY);
                ::gamecore::setMoveModeSlowLegCtrlWork(ctrlW, st->moveMode);
                ::gamecore::_setExecBaseMoveWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW2)), 0u);
            } else {
                u32 r = 0;
                {
                    const u32 ref = cur;
                    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                    const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                    if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                        r = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                            tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                }

                const SCRBirdStatus* const st = ps2ptr<SCRBirdStatus>(r);
                ::gamecore::_setExecBaseMoveWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW2)), st->exec);
                ::gamecore::setAttainModePathWork(static_cast<std::intptr_t>(ctrlWorkAddr), st->attainMode);
                ::gamecore::setParamBirdCtrlWork(st->thrustAccel, st->gravityAccel, st->dragCoff, st->levelMinSpeed,
                                                 st->minSpeed, st->brakeDragCoff, st->maxPitchRateDeg,
                                                 st->maxTurnRateDeg, ctrlW2, st->turnRollRatio, st->rotInterpTime);
                ::gamecore::setFlapWingBirdCtrlWork(ctrlW2, st->flapWing);
                ::gamecore::setHoveringBirdCtrlWork(ctrlW2, static_cast<int>(st->hovering));
                ::gamecore::setHoverAttackBirdCtrlWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW2)),
                                                       static_cast<int>(st->hoverAttack));
                if (st->routeAttack != 0u) {
                    ::gamecore::setRouteAttackBirdCtrlWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW2)));
                } else {
                    ::gamecore::resetRouteAttackBirdCtrlWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW2)));
                }
                ::gamecore::_setExecBaseMoveWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)), 0u);
            }
            break;
        }
        case ::gamecore::kMoveCtrlBird2 + 1: {
            u32 r = 0;
            {
                const u32 ref = scrCtrl->nextMode.addr;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                    r = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            const SCRBird2Status* const st = ps2ptr<SCRBird2Status>(r);
            ::gamecore::_setExecBaseMoveWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)), st->exec);
            ::gamecore::setAttainModePathWork(static_cast<std::intptr_t>(ctrlWorkAddr), st->attainMode);
            // UNRECOVERABLE: `jal setAttainObjBirdCtrl2Work` is an
            // import no module exports, like updateBirdCtrl2Work above; same CHOICE and
            // tie-breaker. The binary's a1 is the control work's playerObj when +44 is set, else 0.
            ::kernel::xff_import::resolveImport("setAttainObjBirdCtrl2Work");
            break;
        }
        case ::gamecore::kMoveCtrlHorse + 1: {
            u32 r = 0;
            {
                const u32 ref = scrCtrl->nextMode.addr;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                    r = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            const SCRHorseStatus* const st = ps2ptr<SCRHorseStatus>(r);
            ::gamecore::_setExecBaseMoveWork(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)), st->exec);
            ::gamecore::setAttainModePathWork(static_cast<std::intptr_t>(ctrlWorkAddr), st->attainMode);
            ::gamecore::setPlayerWayColCheckPathWork(pathWorkObj, static_cast<int>(st->playerWayColCheck));
            ::gamecore::setDashHorseCtrlWork(reinterpret_cast<char*>(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW))),
                                             st->dash);
            ::gamecore::setLimitModeHorseCtrlWork(
                reinterpret_cast<char*>(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW))), st->limitMode);
            ::gamecore::setFinalAttainWalkHorseCtrlWork(
                reinterpret_cast<char*>(ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW))), st->finalAttainWalk);
            ::gamecore::setAllowMaxSpeedHorseCtrlWork(st->allowMaxSpeed, ps2ptr<std::uint8_t>(static_cast<u32>(ctrlW)));
            ::gamecore::setHorseSemiAutomaticCtrl(obj, static_cast<std::int32_t>(st->semiAutomaticCtrl));
            break;
        }
        default:
            break;
        }

        const u32 next2 = scrCtrl->nextMode.addr;
        u32 status = 0;
        {
            const u32 ref = next2 + static_cast<u32>(offsetof(SCRModeStatus, enterCtrl));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                status = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                         tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        ::gamecore::execSCRBaseFunc(obj,
                                    ps2ptr<std::uint8_t>(next2 + static_cast<u32>(offsetof(SCRModeStatus, enterFunc))));
        if (status != 0u) {
            ::manager::CharaCtrlSetScriptCtrlStatus(obj, ps2ptr<ScriptCtrlDef>(status)->statusBit);
            u32 motion = 0;
            {
                const u32 ref = scrCtrl->nextMode.addr + static_cast<u32>(offsetof(SCRModeStatus, modeMotion));
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                    motion = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                             tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            if (motion != 0u)
                reinterpret_cast<u32&>(scrCtrl->modeMotionStarted) = 0u;
        }
        u32 cur = scrCtrl->nowMode.addr;
        u32 nxt = scrCtrl->nextMode.addr;
        if (cur != nxt)
            reinterpret_cast<u32&>(scrCtrl->modeTime) = 0u;
        reinterpret_cast<u32&>(scrCtrl->orientLapsedTime) = 0u;
        if (cur != 0u && static_cast<u32>(scrCtrl->ctrlType) != ::gamecore::kMoveCtrlHorse) {
            ::gamecore::startHintWork();
            cur = scrCtrl->nowMode.addr;
            nxt = scrCtrl->nextMode.addr;
        }
        scrCtrl->oldMode.addr = cur;
        scrCtrl->nowMode.addr = nxt;
        scrCtrl->modeChanged = 1u;
    }

    if (static_cast<u32>(scrCtrl->modeMotionStarted) != 0u) {
        u32 status = 0;
        {
            const u32 ref = scrCtrl->nextMode.addr + static_cast<u32>(offsetof(SCRModeStatus, mainCtrl));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                status = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                         tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        ::gamecore::execSCRBaseFunc(
            obj, ps2ptr<std::uint8_t>(scrCtrl->nowMode.addr + static_cast<u32>(offsetof(SCRModeStatus, mainFunc))));
        if (status != 0u)
            ::manager::CharaCtrlSetScriptCtrlStatus(obj, ps2ptr<ScriptCtrlDef>(status)->statusBit);
    }
    ::gamecore::execSCRBaseFunc(obj, ps2ptr<std::uint8_t>(scrCtrl->frameFuncList.addr));

    {
        u32 cur = 0;
        {
            const u32 ref = scrCtrl->nowMode.addr;
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                cur = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        u32 cond = 0;
        if (cur != 0u) {
            const u32 ref = cur + static_cast<u32>(offsetof(SCRFixStatus, attackHeadCondition));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                cond = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (cur != 0u && cond != 0u &&
            ::gamecore::execCondition(
                objArg,
                static_cast<std::uint64_t>(cur + static_cast<u32>(offsetof(SCRFixStatus, attackHeadCondition)))) != 0) {
            ::gamecore::setAttackHeadDataFormNowMode(objArg);
        }
    }

    scrCtrl->modeTime = scrCtrl->modeTime + gcGlobal()->animeDelta;  // gcGlobalVar+0x190, read once per add
    scrCtrl->orientLapsedTime = scrCtrl->orientLapsedTime + gcGlobal()->animeDelta;
    ::gamecore::updateHintWork(objArg);

    uint8_t* const objP = ps2ptr<uint8_t>(static_cast<u32>(obj32));
    if (static_cast<u32>(scrCtrl->deathLoopMotion) != 0u &&
        static_cast<u32>(scrCtrl->deathLoopMotion) == ::manager::GetAnimationClass(objP)->curAnimation.addr) {
        const ::manager::AnimationClass* const a = ::manager::GetAnimationClass(objP);
        const ::manager::AnimationClass* const b = ::manager::GetAnimationClass(objP);
        if (a->curAnimation.addr != static_cast<u32>(b->lastMotion) &&
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
                reinterpret_cast<std::uintptr_t>(
                    ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj32)))))
                    ->motionShifted != 0) {
            ::gamecore::CreateDeathTentacle(static_cast<u32>(objArg));
        }
    }
    if (scrCtrl->bossBgmScript.addr != 0u) {
        ::gamecore::bgmScriptBossTickProc(reinterpret_cast<void*>(static_cast<std::uintptr_t>(objArg)));
    }
    scrCtrl->returnStart = 0u;
}

}  // namespace gamecore
