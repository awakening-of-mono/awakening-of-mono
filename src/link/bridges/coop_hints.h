// Co-op hints (PC upgrade, setting coop; no PS2 equivalent): the event scripts' hints checked for player 2.
// The event-script loop (execCallbackLoop) runs the scripts of the area player 1 stands in, in player 1's
// context, and their event conditions (SCREventCondition*) read the player through the event-script work
// (getSScriptWork: +0 the player, +4 its layout class), so a hint an area's script starts (the control tips:
// JUMP_ALERT, RIDE_ALERT, ...) could only ever fire for player 1. For the area player 2 stands in, with player 2
// in that work and in player 2's context, these passes walk only the scripts' event-demo records that show a
// caption and no LWS, and the condition records (SCRFuncConditionExecFunc) on the way to them:
// - before player 1's pass, the check: the caption sheets whose conditions hold for player 2 this frame; a hint
//   player 1's pass then starts from one of them holds for both players and shows in both halves;
// - after it, the run: a hint whose conditions hold for player 2 only is player 2's, and a segment-variation
//   record reached sets player 2's variation (link/bridges/coop_stream.h) in place of the world's.
// kernel/platform/coop_hint_backend.h.
#pragma once
#include "../../gamecore/boot/gc_global_var_struct.h"
#include "../../gamecore/script/scr_base_func_def_struct.h"
#include "../../gamecore/script/event_script_class_struct.h"
#include <cstdint>
#include "../../kernel/platform/coop_colossus_backend.h"
#include "../../kernel/platform/coop_hint_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/geometry/layout_class_struct.h"

extern uint32_t& g_nowExecEventScriptObj;  // GAMECORE .data 0x4020A3AC (link_globals.cpp)

namespace gamecore {

inline void aom_coopNotePlayer2Variation(std::int32_t variation);  // link/bridges/coop_stream.h
void* GetSCRCharaAIWorkPtr(void* obj);                             // script/scr_chara_ai_work_ptr.h

namespace coop_hints_detail {

inline std::uint32_t rd(std::uint32_t a) {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(a);
}

// The packed reference at `ref` (execSCRBaseFunc's decode): its container, 0 when unresolved.
inline std::uint32_t container(std::uint32_t ref) {
    const std::uint32_t tag = rd(ref);
    const std::uint32_t c =
        (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0 ? rd(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask)) : 0u;
    return c == static_cast<std::uint32_t>(DldSysUndefSymbol) ? 0u : c;
}

// An event-demo record that shows a caption (its caption sheet, a3 = +0x20) and plays no LWS (t1 = +0x30).
inline bool hintRecord(std::uint32_t rec) {
    namespace fn = ::kernel::name_registry::fn::gamecore;
    const std::int32_t f = ::kernel::name_registry::functionOf(rd(rec));
    if (f != fn::SCRFuncStartEventDemo && f != fn::SCRFuncStartEventDemoGameModeCheck)
        return false;
    if (rd(rec + 0x20u) == 0)
        return false;
    const std::uint32_t lws = container(rec + 0x30u);
    return lws == 0 || rd(lws + 0x10u) == 0;
}

// The 0x40-byte records of the list at `ref` (execSCRBaseFunc's walk): a condition record's list when its
// condition (t2 = +0x34) holds, then its records (t3 = +0x38). A hint record not yet shown (its flag, a1) whose
// condition (t3) holds is noted (check) or run as execSCRBaseFunc runs it.
inline void walk(std::uint32_t ref, std::uint32_t scriptObj, bool run, int depth) {
    namespace fn = ::kernel::name_registry::fn::gamecore;
    const std::uint32_t c = container(ref);
    if (c == 0 || depth > 4)
        return;
    std::uint32_t rec =
        rd(c + 16u) + ((rd(ref) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                          rd(rd(c + 8u) + 12u);
    if (rec == 0)
        return;
    for (; rd(rec) != 0; rec += 0x40u) {
        if (::kernel::name_registry::functionOf(rd(rec)) == fn::SCRFuncConditionExecFunc) {
            if (execCondition(static_cast<std::uint64_t>(scriptObj), static_cast<std::uint64_t>(rec + 0x34u)) != 0)
                walk(rec + 0x38u, scriptObj, run, depth + 1);
            continue;
        }
        if (run && ::kernel::name_registry::functionOf(rd(rec)) == fn::SCRFuncChangeSegmentVariation) {
            aom_coopNotePlayer2Variation(static_cast<std::int32_t>(rd(rec + 4u)));
            continue;
        }
        if (!hintRecord(rec))
            continue;
        if (!run) {
            const std::uint32_t flag = rd(rec + 4u);
            if ((flag == 0 || _gameFlagChk(flag) == 0) &&
                execCondition(static_cast<std::uint64_t>(scriptObj), static_cast<std::uint64_t>(rec + 0x38u)) != 0)
                ::kernel::platform::coop::noteHintReady(static_cast<std::int32_t>(rd(rec + 0x20u)));
            continue;
        }
        const auto f = [rec](std::uint32_t off) { return *::kernel::ps2mem::ps2ptr<float>(rec + off); };
        aomcc_scr_execBaseFuncRecord(rd(rec), reinterpret_cast<void*>(static_cast<std::uintptr_t>(scriptObj)),
                                     static_cast<std::int32_t>(rd(rec + 4u)), static_cast<std::int32_t>(rd(rec + 8u)),
                                     ::kernel::ps2mem::ps2ptr<const ::gamecore::SCRBaseFuncDef>(rec)->longArg[0],
                                     ::kernel::ps2mem::ps2ptr<const ::gamecore::SCRBaseFuncDef>(rec)->longArg[1],
                                     rec + 0x30u, rec + 0x34u, rec + 0x38u, rec + 0x3Cu, f(0x0C), f(0x10), f(0x14),
                                     f(0x18));
    }
}

// One pass over the scripts of player 2's area, as player 2.
inline void pass(std::uint32_t scriptObj, bool run) {
    namespace coop = ::kernel::platform::coop;
    if (!run)
        coop::clearHintReady();
    if (!::kernel::platform::coopOn())
        return;
    const std::uint32_t p2 = coop::playerObject(1);
    if (p2 == 0)
        return;
    const std::uint32_t lc = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(p2))));
    ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
    if (lc == 0 || lcObj->posPtr.addr == 0)
        return;
    // A P2 just spawned has no AI work until its nico_player1 thread first runs; the conditions read through it.
    if (GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(p2)) == nullptr)
        return;
    std::uint32_t* const sw = ::kernel::ps2mem::ps2ptr<std::uint32_t>(
        static_cast<std::uint32_t>(static_cast<std::intptr_t>(getSScriptWork())));
    if (sw[0] == 0)
        return;
    const std::int32_t area =
        GetStageAreaNumberByPos(reinterpret_cast<void*>(static_cast<std::uintptr_t>(lcObj->posPtr.addr)));
    std::int32_t scripts[64];
    const int n = ::kernel::isysGroupCollect(
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->eventScriptGroup)), scripts, 64);
    const std::uint32_t saved[2] = {sw[0], sw[1]};
    if (saved[0] == coop::groupFirst(coop::kPlayerGroup))
        sw[0] = p2;
    sw[1] = lc;
    {
        const coop::Scope scope(1);
        for (int i = 0; i < n && i < 64; ++i) {
            const std::intptr_t cls = getEventScriptClass(scripts[i]);
            if (cls == 0 || area != reinterpret_cast<const ::gamecore::EventScriptClass*>(cls)->stageArea)
                continue;
            g_nowExecEventScriptObj = static_cast<std::uint32_t>(scripts[i]);
            walk(static_cast<std::uint32_t>(reinterpret_cast<const ::gamecore::EventScriptClass*>(cls)->scriptFunc),
                 scriptObj, run, 0);
            g_nowExecEventScriptObj = 0;
        }
    }
    sw[0] = saved[0];
    sw[1] = saved[1];
}

}  // namespace coop_hints_detail

// execCallbackLoop, before its own pass over the event scripts.
inline void aom_coopEventHintsCheckPlayer2(std::uint32_t scriptObj) {
    coop_hints_detail::pass(scriptObj, false);
}

// execCallbackLoop, after its own pass over the event scripts.
inline void aom_coopEventHintsForPlayer2(std::uint32_t scriptObj) {
    coop_hints_detail::pass(scriptObj, true);
}

}  // namespace gamecore
