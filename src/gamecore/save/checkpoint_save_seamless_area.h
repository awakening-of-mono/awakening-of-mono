#pragma once
#include "../math/geom_vu0_decls.h"
#include <cstdint>
#include <cstring>                           // std::memset — the two memset imports below
#include "../../kernel/memory/ps2_memory.h"  // ps2lowp: sub-64KB PS2 reads
#include "../gamestat/game_flags.h"          // _gameFlagSet / _gameFlagCls
#include "../boss/boss_status_struct.h"

namespace gamecore {

extern std::int32_t _gameWorkChk(int index);
extern void gStatCheckPointSave();
extern void YattsukeGetSeamlessAreaCenter(float* out, int32_t areaIndex);
extern void gStatChekcPointSaveHookPlayerHorsePos(void* playerVec1, void* playerVec2, void* horseVec1, void* horseVec2,
                                                  int32_t conditionalParam);

int bossStatGetActiveBoss();

// Exact port of checkpointSaveWithSeamlessArea (RETAIL GAMECORE 0x4010FAE8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010F170 -- 0xEC rows: restart points (x, y, z, yaw) at +0x54 / +0x64, areas +0x51 / +0x52; game flag 29 held across the save
// UPGRADED: mods -- checkpointSaveWithSeamlessArea is hookable
inline void checkpointSaveWithSeamlessArea() {
    AOM_MOD_HOOK(checkpointSaveWithSeamlessArea);
    // 4010fb04..4010fb94 is bossStatGetActiveBoss inlined (the _gameWorkChk(8) row cache).
    const std::uint32_t rec = static_cast<std::uint32_t>(bossStatGetActiveBoss());
    ::gamecore::BossStatus* const recObj = ::kernel::ps2mem::ps2ptr<::gamecore::BossStatus>(rec);

    if (rec == 0) {             // 4010fb98 bne s3,zero
        gStatCheckPointSave();  // 4010fba0
        return;                 // 4010fba8 -> epilogue
    }

    vu0::vec4f q0;  // sp+0x00 -- filled by YattsukeGetSeamlessAreaCenter
    vu0::vec4f q1;  // sp+0x10 -- restart point 1
    vu0::vec4f q2;  // sp+0x20 -- euler 1
    vu0::vec4f q3;  // sp+0x30 -- euler 2; .w is never written, as in the binary
    vu0::vec4f q4;  // sp+0x40 -- restart point 2
    vu0::vec4f q5;  // sp+0x50

    std::memset(&q2, 0, 16);  // 4010fbb0 memset(sp+32,0,16)

    const BossStatus* const row = recObj;
    q2.x = -row->restartPoint[0];  // 4010fbbc/cc/d4
    q2.y = row->restartPoint[1];   // 4010fbd8/dc
    q2.z = -row->restartPoint[2];  // 4010fbe0/e8/f4
    q1 = q2;                       // 4010fbe4/f0 + fbf8/fc (.w = the memset zero)

    q3.x = 0.0f;                  // 4010fbec
    q3.y = row->restartPoint[3];  // 4010fc00/08
    q3.z = 0.0f;                  // 4010fc04
    q2.x = q3.x;                  // 4010fc0c..24 -- the 12-byte
    q2.y = q3.y;                  //   ldl/ldr+lw -> sdl/sdr+sw copy;
    q2.z = q3.z;                  //   q2.w keeps the memset zero

    std::memset(&q5, 0, 16);  // 4010fc20 memset(sp+80,0,16)

    q5.x = -row->horseRestartPoint[0];  // 4010fc28/30/34
    q5.y = row->horseRestartPoint[1];   // 4010fc38/3c
    q5.z = -row->horseRestartPoint[2];  // 4010fc40/48/54
    q4 = q5;                            // 4010fc44/50 + fc58/5c

    q5.x = 0.0f;                       // 4010fc4c
    q5.y = row->horseRestartPoint[3];  // 4010fc60/68
    q5.z = 0.0f;                       // 4010fc64
    q3.x = q5.x;                       // 4010fc6c..80 -- the
    q3.y = q5.y;                       //   second 12-byte copy
    q3.z = q5.z;

    // a0 = sp (4010fc2c), a1 = the record's +0x51 byte (the jal's delay slot).
    YattsukeGetSeamlessAreaCenter(&q0.x, row->area);  // 4010fc84/88

    q1 = vu0::vadd_xyz(q0, q1);  // 4010fc90..9c
    q4 = vu0::vadd_xyz(q0, q4);  // 4010fca4..b0

    _gameFlagSet(29);                                                                   // 4010fcb4/b8
    gStatChekcPointSaveHookPlayerHorsePos(&q1,                                          // 4010fcbc a0 = s0
                                          &q2,                                          // 4010fcc4 a1 = s4
                                          &q4,                                          // 4010fcc8 a2 = s1
                                          &q3,                                          // 4010fcd0 a3 = s2
                                          static_cast<std::int32_t>(row->secondArea));  // 4010fcc0 t0
    _gameFlagCls(29);                                                                   // 4010fcd4/d8
}

}  // namespace gamecore
