#pragma once
#include <cstdint>

#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "scr_data_ctrl_work_struct.h"
#include "scr_data_manager_struct.h"
#include "scr_mode_status_struct.h"
#include "../locomotion/leg_move_data_struct.h"
#include "../boot/game_object_status_struct.h"
#include "../boss/boss_status_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"

namespace gamecore {

extern std::int32_t DldSysUndefSymbol;

// Exact port of initScriptDataSystem (RETAIL GAMECORE 0x40219F90)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F80D0 -- script control work offsets; the retail init record (start-cancel def, arrow thrust work), path params, degrees times pi/180
// UPGRADED: mods -- initScriptDataSystem is hookable
// a0 = the script object, a1 = the PS2 address of a packed XFF reference to the init record.
inline void initScriptDataSystem(void* obj, std::uint32_t params) {
    AOM_MOD_HOOK(initScriptDataSystem, obj, params);
    using u32 = std::uint32_t;
    using ::kernel::ps2mem::ps2ptr;

    const std::uint64_t obj64 = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(obj));
    const std::int32_t obj32 = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(obj));

    u32 dataManager = 0;
    {
        const u32 ref = params;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
            dataManager = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
    }
    const std::uintptr_t ctrlWorkAddr =
        (reinterpret_cast<std::uintptr_t>(::gamecore::GetSCRCharaAIWorkPtr(obj)) + 19u) &
        ~static_cast<std::uintptr_t>(15u);
    ::gamecore::SCRDataCtrlWork* const ctrlWork = ::kernel::ps2mem::ps2ptr<::gamecore::SCRDataCtrlWork>(ctrlWorkAddr);
    if (dataManager == 0u)
        return;

    const u32 ctrlWork32 = static_cast<u32>(ctrlWorkAddr);

    ctrlWork->ctrlType = ps2ptr<SCRDataManager>(dataManager)->ctrlType;
    ctrlWork->frameFuncList.addr = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, frameFuncListRef));
    ctrlWork->baseFuncList.addr = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, baseFuncListRef));
    ctrlWork->stageList.addr = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, stageListRef));
    const u32 deadMotionListAddr = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, deadMotionListRef));
    ctrlWork->deadMotionList.addr = deadMotionListAddr;
    u32 rec24 = 0;
    {
        const u32 ref = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, deathModeRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
            rec24 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    ctrlWork->deathMode.addr = rec24;
    u32 rec28 = 0;
    {
        const u32 ref = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, deathStartMotionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
            rec28 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    ctrlWork->deathStartMotion = rec28;
    ctrlWork->modeChanged = 0u;
    ctrlWork->oldMode.addr = 0u;
    ctrlWork->nowMode.addr = 0u;
    ctrlWork->nextMode.addr = 0u;

    const u32 returnModeAddr = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, returnModeRef));
    bool returnStart = false;
    u32 rec16 = 0;
    {
        const u32 ref = returnModeAddr;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
            rec16 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (rec16 != 0u) {
        const u32 layoutObj =
            (::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj32))) != 0)
                ? ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj32)))
                      ->ownerObj.addr
                : 0u;
        if (layoutObj != 0u) {
            const u32 layoutRef = layoutObj + static_cast<u32>(offsetof(GameObject, gobjStatRef));
            u32 group = 0;
            {
                const u32 ref = layoutRef;  // resolved twice by the binary
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                    group = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                            tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            if (group != 0u) {
                u32 flagRec = 0;
                {
                    const u32 ref = group + static_cast<u32>(offsetof(GameObjectStatus,
                                                                      bossStatusRef));  // resolved twice by the binary
                    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                    const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                    if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                        flagRec = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                }
                if (flagRec != 0u) {
                    if (::gamecore::_gameFlagChk(ps2ptr<BossStatus>(flagRec)->bootFlag) != 0) {
                        u32 rec16b = 0;
                        {
                            const u32 ref = returnModeAddr;
                            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
                            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                                rec16b = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                         tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                        }
                        ctrlWork->nextMode.addr = rec16b;
                        returnStart = true;
                    }
                }
            }
        }
    }
    if (ctrlWork->nextMode.addr == 0u) {
        u32 rec12 = 0;
        {
            const u32 ref = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, startModeRef));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                rec12 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        ctrlWork->nextMode.addr = rec12;
    }
    ctrlWork->returnStart = static_cast<u32>(returnStart);

    u32 rec64 = 0;
    if (returnStart) {
        const u32 ref = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, returnEyeModeRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
            rec64 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (returnStart && rec64 != 0u) {
        ::gamecore::createEyeWork(obj64,
                                  ::kernel::ps2mem::ps2ptr<u32>(
                                      dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, returnEyeModeRef))));
    } else {
        ::gamecore::createEyeWork(
            obj64,
            ::kernel::ps2mem::ps2ptr<u32>(dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, eyeModeRef))));
    }
    reinterpret_cast<u32&>(ctrlWork->modeTime) = 0u;
    ctrlWork->modeMotionStarted = 1u;
    reinterpret_cast<u32&>(ctrlWork->orientLapsedTime) = 0u;

    u32 rec8 = 0;
    {
        const u32 ref = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, perceptionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
            rec8 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                   tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    ::gamecore::createPerceptionWork(obj64, rec8);

    u32 rec4 = 0;
    {
        const u32 ref = dataManager +
                        static_cast<uint32_t>(offsetof(SCRDataManager, pathParamRef));  // resolved twice by the binary
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
            rec4 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                   tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (rec4 != 0u) {
        const std::uintptr_t pp = rec4;
        const SCRInitPathStatus* const f = reinterpret_cast<const SCRInitPathStatus*>(pp);
        constexpr float kDegToRad = 0x1.1df46ap-6f;  // 0x3C8EFA35
        constexpr float k180 = 180.0f;
        ::gamecore::createUserPathWorkEx(f->passageRange, f->attainRange, reinterpret_cast<std::uintptr_t>(obj),
                                         ctrlWorkAddr, f->pathGroupIndex);
        ::gamecore::setSearchRouteMaxAngle(reinterpret_cast<std::uint8_t*>(ctrlWorkAddr),
                                           f->searchRouteMaxAngle * kDegToRad);
        ::gamecore::setRouteMinAngle(static_cast<int>(ctrlWork32), (k180 - f->routeMinAngle) * kDegToRad);
        ::gamecore::setPathRayWideParam(reinterpret_cast<std::uint8_t*>(ctrlWorkAddr), static_cast<int>(f->pathRayWide),
                                        f->pathRayWideDist);
        ::gamecore::setStabilizeYPathWork(static_cast<int>(ctrlWork32), static_cast<int>(f->stabilizeY));
        ::gamecore::setAngleStabilizeYPathWork(reinterpret_cast<std::uint8_t*>(ctrlWorkAddr),
                                               static_cast<int>(f->angleStabilizeY));
        ::gamecore::setRayByRealColPathWork(reinterpret_cast<std::uint8_t*>(ctrlWorkAddr),
                                            static_cast<int>(f->rayByRealCol));
        ::gamecore::setPassageWideRayPathWork(reinterpret_cast<std::uint8_t*>(ctrlWorkAddr),
                                              static_cast<int>(f->passageWideRay));
        ::gamecore::setSearchRadius(f->searchRadius, static_cast<int>(ctrlWork32));
    } else {
        ::gamecore::createUserPathWorkEx(1.0f, 1.0f, reinterpret_cast<std::uintptr_t>(obj), ctrlWorkAddr, 0u);
    }

    ::gamecore::initGazeCtrlWork(&ctrlWork->gazeCtrlWork);
    ::manager::SetScriptObjDeleteCallBackFunc2(
        reinterpret_cast<std::uint8_t*>(obj),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::scrDataSystemDeleteCallBack), 0u);

    u32 loadedMotList = 0u;
    u32 rec36 = 0;
    if (returnStart) {
        const u32 ref = deadMotionListAddr;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
            rec36 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (returnStart && rec36 != 0u) {
        ::loadRequestMotList(obj64, ::kernel::ps2mem::ps2ptr<u32>(static_cast<std::uint32_t>(deadMotionListAddr)));
        loadedMotList = deadMotionListAddr;
    } else {
        const u32 alt = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, motionListRef));
        u32 rec32 = 0;
        {
            const u32 ref = alt;
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                rec32 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (rec32 != 0u) {
            ::loadRequestMotList(obj64, ::kernel::ps2mem::ps2ptr<u32>(static_cast<std::uint32_t>(alt)));
            loadedMotList = alt;
        }
    }
    if (loadedMotList != 0u) {
        while (::gamecore::finishLoadMotList(reinterpret_cast<u32*>(static_cast<std::uintptr_t>(loadedMotList))) == 0) {
            ::nico::scrRunM(1);
        }
    }

    if (returnStart) {
        u32 rec20 = 0;
        {
            const u32 ref = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, returnCtrlStatusRef));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                rec20 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (rec20 != 0u) {
            ::manager::CharaCtrlSetScriptCtrlStatus(obj, ps2ptr<ScriptCtrlDef>(rec20)->statusBit);
        }
    }

    // Jump table indexed by ctrl type + 1 (sltiu 8); every arm clears the 8-byte cell in a delay slot.
    std::uint8_t* const ctrl = ctrlWork->moveCtrlWork;
    std::uint8_t* const aiw = reinterpret_cast<std::uint8_t*>(ctrlWorkAddr);

    switch (static_cast<u32>(ctrlWork->ctrlType) + 1u) {
    case ::gamecore::kMoveCtrlFastLeg + 1:
        ::gamecore::createFastLegCtrlWork(obj, ctrl,
                                          ps2ptr<u32>(reinterpret_cast<const ::manager::ScriptClassHeader*>(
                                                          ::manager::GetScriptClass(reinterpret_cast<uint8_t*>(obj)))
                                                          ->moveCtrlParamRef),
                                          aiw);
        break;
    case ::gamecore::kMoveCtrlSlowLeg + 1:
        ::gamecore::createSlowLegCtrlWork(obj, ctrl,
                                          ps2ptr<u32>(reinterpret_cast<const ::manager::ScriptClassHeader*>(
                                                          ::manager::GetScriptClass(reinterpret_cast<uint8_t*>(obj)))
                                                          ->moveCtrlParamRef),
                                          aiw);
        break;
    case ::gamecore::kMoveCtrlBird + 1:
        ::gamecore::createBirdCtrlWork(obj, ctrl,
                                       ps2ptr<u32>(reinterpret_cast<const ::manager::ScriptClassHeader*>(
                                                       ::manager::GetScriptClass(reinterpret_cast<uint8_t*>(obj)))
                                                       ->moveCtrlParamRef),
                                       aiw);
        break;
    case ::gamecore::kMoveCtrlWorm + 1:
        ::gamecore::createWormCtrlWork(obj, ctrl,
                                       ps2ptr<u32>(reinterpret_cast<const ::manager::ScriptClassHeader*>(
                                                       ::manager::GetScriptClass(reinterpret_cast<uint8_t*>(obj)))
                                                       ->moveCtrlParamRef),
                                       aiw);
        // initWormIKWork's second parameter is read by no instruction of its body.
        ::gamecore::initWormIKWork(static_cast<u32>(obj32), 0u, 0x1.921fb4p+1f);
        break;
    case ::gamecore::kMoveCtrlMulti + 1: {
        u32 legDef = 0;
        {
            const u32 ref = reinterpret_cast<const ::manager::ScriptClassHeader*>(
                                ::manager::GetScriptClass(reinterpret_cast<uint8_t*>(obj)))
                                ->moveCtrlParamRef;
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
                legDef = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
        }
        ::gamecore::createSlowLegCtrlWork(
            obj, ctrl, ps2ptr<u32>(legDef + static_cast<u32>(offsetof(::gamecore::MultiMoveData, slowLegMoveRef))),
            aiw);
        ::gamecore::createBirdCtrlWork(
            obj, ctrlWork->secondMoveCtrlWork,
            ps2ptr<u32>(legDef + static_cast<u32>(offsetof(::gamecore::MultiMoveData, birdMoveRef))), aiw);
        break;
    }
    case ::gamecore::kMoveCtrlBird2 + 1:
        // UNRECOVERABLE: what the host does at `jal createBirdCtrl2Work` (R_MIPS_26 sym.sect=0
        // sym.addr=0, in both builds). No module of preview, retail or e3demo exports the name; the
        // loader (xff2_import_resolve.h) binds the slot to the DldSysUndefSymbol trap, whose
        // reporter ends in iosJumpRecoverPoint, and both are unported rule-4(b). CHOICE: the
        // import resolver's null route (one loud log, nothing called), the host policy for every
        // unresolved import. Tie-breaker: it keeps the task alive where the PS2 trap would park it.
        reinterpret_cast<const ::manager::ScriptClassHeader*>(
            ::manager::GetScriptClass(reinterpret_cast<uint8_t*>(obj)))
            ->moveCtrlParamRef;
        ::kernel::xff_import::resolveImport("createBirdCtrl2Work");
        break;
    case ::gamecore::kMoveCtrlHorse + 1:
        ::gamecore::createHorseCtrlWork(reinterpret_cast<std::uint8_t*>(obj), ctrl,
                                        ps2ptr<u32>(reinterpret_cast<const ::manager::ScriptClassHeader*>(
                                                        ::manager::GetScriptClass(reinterpret_cast<uint8_t*>(obj)))
                                                        ->moveCtrlParamRef),
                                        aiw);
        break;
    default:
        break;
    }
    ctrlWork->targetAttr = 0u;

    ctrlWork->orientCheckCtrl.addr = 0u;
    ctrlWork->orientCheckMotion = 0u;
    ::gamecore::execSCRBaseFunc(obj,
                                reinterpret_cast<void*>(static_cast<std::uintptr_t>(
                                    dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, startFuncListRef)))));
    reinterpret_cast<u32&>(ctrlWork->parentRelateTime) = 0u;
    ctrlWork->parentRelateEntry = 0u;
    u32 rec76 = 0;
    {
        const u32 ref = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, deathLoopMotionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
            rec76 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    ctrlWork->deathLoopMotion = rec76;
    ::gamecore::createHintWork(
        obj, ::kernel::ps2mem::ps2ptr<u32>(dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, hintRef))));
    ::gamecore::createAngryWork(
        obj64, ::kernel::ps2mem::ps2ptr<u32>(dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, angryRef))));
    u32 arrowNode = 0;
    {
        // Only the back-reference target is taken here, not the indexed element.
        const u32 ref = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, arrowNodeRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
            arrowNode = base;
    }
    ::gamecore::createArrowThrustWork(obj, ctrlWork->arrowThrustWork, static_cast<int>(arrowNode));
    u32 rec68 = 0;
    {
        const u32 ref = dataManager + static_cast<uint32_t>(offsetof(SCRDataManager, bossBgmScriptRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const u32 base = tag.back() != 0 ? *ps2ptr<u32>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<u32>(DldSysUndefSymbol))
            rec68 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    ctrlWork->bossBgmScript.addr = rec68;
    ::nico::scrRunM(1);
}

}  // namespace gamecore
