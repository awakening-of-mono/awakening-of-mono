#pragma once

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32

namespace gamecore {

inline constexpr std::uintptr_t kTaAnimCellIn = cell::gamecore::timeAttackInAnimFlag;
inline constexpr std::uintptr_t kTaAnimCellPause = cell::gamecore::timeAttackPauseAnimFlag;
inline constexpr std::uintptr_t kTaAnimCellOverBg = cell::gamecore::timeAttackOverBgAnimFlag;
inline constexpr std::uintptr_t kTaAnimCellOverAlert = cell::gamecore::timeAttackOverAlertAnimFlag;
inline constexpr std::uintptr_t kTaAnimCellTime = cell::gamecore::timeAttackTimeAnimFlag;

extern void _SCRStartSpriteMenuAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);

// Exact port of time_attack_get_boss_status (PREVIEW GAMECORE 0x4012A560).  Whole body, three instructions:
// UPGRADED: mods -- time_attack_get_boss_status is hookable
inline std::int32_t time_attack_get_boss_status() {
    AOM_MOD_HOOK(time_attack_get_boss_status);
    return timeAttackBossStatus();
}

// Exact port of timeAttackInScriptBegin (RETAIL GAMECORE 0x401C6BB0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B0878 -- g_TimeAttack fields at +4 (one word inserted at +0)
// UPGRADED: mods -- timeAttackInScriptBegin is hookable
// Begins time attack "In" script (boss select screen).
inline void timeAttackInScriptBegin() {
    AOM_MOD_HOOK(timeAttackInScriptBegin);
    ::gamecore::TimeAttack* const blk = g_TimeAttack();             // 0x401c6bb4/bc
    uint32_t* cell = reinterpret_cast<uint32_t*>(kTaAnimCellIn);    // 0x401c6bc0/c8
    // 0x401c6bd0/bdc/be4  v0 = *(v1+12) & ~2
    uint32_t flags = blk->closeFlags & ~::gamecore::kTaCloseIn;
    // 0x401c6bd4  a3 = t2 -- a3 is set BEFORE the guard, from t2, not from the state block.
    // 0x401c6bd8  a2 = *(t2) -- the guard reads the PENDING-ANIM CELL, not the state.
    uint32_t pending = cell[0];
    blk->menuState = 1;       // 0x401c6be0  sw a1,4(v1)   state = 1
    blk->closeFlags = flags;  // 0x401c6be4  sw v0,12(v1)
    blk->inOverMenu = 0;      // 0x401c6bec
    if (pending != 0) {
        cell[0] = 0;  // 0x401c6bf0  sw zero,0(t2)
        _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                    "ScriptSpriteMenuObjDef_SPRITE_TIME_ATTACK_IN")),
                                0, nullptr, cell, 0, nullptr);
    }
}

// Exact port of timeAttackPauseScriptBegin (RETAIL GAMECORE 0x401C6C28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B08F0 -- g_TimeAttack fields at +4 (one word inserted at +0)
// UPGRADED: mods -- timeAttackPauseScriptBegin is hookable
// Begins time attack pause script.  Identical shape to timeAttackInScriptBegin above with
// three constants changed: flag mask 4, state 2, and its own pending-anim cell.
inline void timeAttackPauseScriptBegin() {
    AOM_MOD_HOOK(timeAttackPauseScriptBegin);
    ::gamecore::TimeAttack* const blk = g_TimeAttack();              // 0x401c6c2c/34
    uint32_t* cell = reinterpret_cast<uint32_t*>(kTaAnimCellPause);  // 0x401c6c38/40
    uint32_t flags = blk->closeFlags & ~::gamecore::kTaClosePause;   // 0x401c6c48/54  and v0,v0,-5
    uint32_t pending = cell[0];                                      // 0x401c6c50  lw a2,0(t2)
    blk->menuState = 2;                                              // 0x401c6c58  state = 2
    blk->closeFlags = flags;                                         // 0x401c6c5c
    blk->inOverMenu = 0;  // 0x401c6c64  delay slot of a plain beq -> always runs
    if (pending != 0) {  // 0x401c6c60
        cell[0] = 0;     // 0x401c6c68
        _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                    "ScriptSpriteMenuObjDef_SPRITE_TIME_ATTACK_PAUSE")),
                                0, nullptr, cell, 0, nullptr);
    }
}

// Exact port of timeAttackTimeScriptBegin (RETAIL GAMECORE 0x401C6CA0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B0968 -- g_TimeAttack fields at +4 (one word inserted at +0)
// UPGRADED: mods -- timeAttackTimeScriptBegin is hookable
inline void timeAttackTimeScriptBegin(float timeLimit) {
    AOM_MOD_HOOK(timeAttackTimeScriptBegin, timeLimit);
    ::gamecore::TimeAttack* const blk = g_TimeAttack();             // 0x401c6ca4/ac
    uint32_t* cell = reinterpret_cast<uint32_t*>(kTaAnimCellTime);  // 0x401c6cb0/b4
    uint32_t flags = blk->closeFlags & ~::gamecore::kTaCloseTime;   // 0x401c6cbc/c8  and v1,v1,-33
    uint32_t pending = cell[0];                                     // 0x401c6cc4  lw a1,0(t2)
    blk->timeLimit = timeLimit;                                     // 0x401c6ccc  swc1 f12,20(v0)
    blk->closeFlags = flags;                                        // 0x401c6cd0
    blk->timeAttackTimeFlag = 0;                                    // 0x401c6cd4  sw zero,16(v0)  timerActive = 0
    *reinterpret_cast<uint32_t*>(&blk->timeAttackTimer) = 0;  // 0x401c6cdc  delay slot of a plain beq -> always runs
    if (pending != 0) {  // 0x401c6cd8
        cell[0] = 0;     // 0x401c6ce0
        _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                    "ScriptSpriteMenuObjDef_SPRITE_TIME_ATTACK_TIME")),
                                0, nullptr, cell, 0, nullptr);
    }
}

// Exact port of timeAttackGameOverScriptBegin (RETAIL GAMECORE 0x401C6D18)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B09E0 -- g_TimeAttack fields at +4 (one word inserted at +0)
// UPGRADED: mods -- timeAttackGameOverScriptBegin is hookable
// Begins time attack game over script.  The two blocks are NOT "duplicate logic": they are
// two different sprite anims (background then alert) with their own flag bit and their own
// pending-anim cell, and the second is guarded exactly like the first.
inline void timeAttackGameOverScriptBegin() {
    AOM_MOD_HOOK(timeAttackGameOverScriptBegin);
    ::gamecore::TimeAttack* const blk = g_TimeAttack();  // 0x401c6d1c/24

    // --- background ---
    uint32_t* cellBg = reinterpret_cast<uint32_t*>(kTaAnimCellOverBg);  // 0x401c6d3c/40
    uint32_t flagsBg = blk->closeFlags & ~::gamecore::kTaCloseOverBg;   // 0x401c6d48/54  and v0,v0,-129
    uint32_t pendBg = cellBg[0];                                        // 0x401c6d50  lw a0,0(t2)
    blk->inOverMenu = 1;                                                // 0x401c6d58  sw s1,8(s0)
    blk->closeFlags = flagsBg;                                          // 0x401c6d5c
    // 0x401c6d64  sw s2,4(s0) in the delay slot of a plain beq -> ALWAYS runs, and s2 is 7
    // (0x401c6d34 addiu s2,zero,7).
    blk->menuState = 7;  // state = 7
    if (pendBg != 0) {  // 0x401c6d60
        cellBg[0] = 0;  // 0x401c6d68
        // 0x401c6d80  jal (a REAL call here, not a tail call) _SCRStartSpriteMenuAnim;
        // a0 from ScriptSpriteMenuObjDef_SPRITE_TIME_ATTACK_OVER_BG (0x401c6d6c/78).
        // a3 = cellBg (0x401c6d4c daddu a3,t2,zero).
        _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                    "ScriptSpriteMenuObjDef_SPRITE_TIME_ATTACK_OVER_BG")),
                                0, nullptr, cellBg, 0, nullptr);
    }

    // --- alert ---
    uint32_t* cellAlert = reinterpret_cast<uint32_t*>(kTaAnimCellOverAlert);  // 0x401c6d8c/9c
    uint32_t flagsAlert = blk->closeFlags & ~::gamecore::kTaCloseOver;
    uint32_t pendAlert = cellAlert[0];
    blk->inOverMenu = 1;
    blk->menuState = 7;
    blk->closeFlags = flagsAlert;                                             // 0x401c6db0  delay slot of a plain beq
    if (pendAlert != 0) {
        cellAlert[0] = 0;  // 0x401c6db4
        _SCRStartSpriteMenuAnim(::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                    "ScriptSpriteMenuObjDef_SPRITE_TIME_ATTACK_OVER_ALERT")),
                                0, nullptr, cellAlert, 0, nullptr);
    }
}

}  // namespace gamecore

#include "scr_sprite_param.h"
// === end transitional wrapper ===
