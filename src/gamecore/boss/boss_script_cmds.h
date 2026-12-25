#pragma once
#include "../gamecore_cells_scalar.h"
#include <cstdint>

#include "boss_common_decls.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {
extern uint32_t& g_bossPathColiGroup;

// Exact port of setBossPathColiGroup (PREVIEW GAMECORE 0x401D9A58):
// UPGRADED: mods -- setBossPathColiGroup is hookable
inline void setBossPathColiGroup(uint32_t group) {
    AOM_MOD_HOOK(setBossPathColiGroup, group);
    g_bossPathColiGroup = group;
}

// Exact port of SCRFuncBootBoss (RETAIL GAMECORE 0x402183E0)
// UPGRADED: mods -- SCRFuncBootBoss is hookable
inline void SCRFuncBootBoss() {
    AOM_MOD_HOOK(SCRFuncBootBoss);
    bossStatStartDemo();
}

// Exact port of SCRFuncSetAutoBossGazePos (PREVIEW GAMECORE 0x401F7760):
// UPGRADED: mods -- SCRFuncSetAutoBossGazePos is hookable
inline void SCRFuncSetAutoBossGazePos() {
    AOM_MOD_HOOK(SCRFuncSetAutoBossGazePos);
    GAMEUTIL_set_auto_get_flag_boss_interest_position(1);
}

inline void setConditionResultBoss(int val);

// Exact port of setConditionBoss (PREVIEW GAMECORE 0x401F8008):
// UPGRADED: mods -- setConditionBoss is hookable
inline void setConditionBoss(void* charaObj, uint64_t condRef) {
    AOM_MOD_HOOK(setConditionBoss, charaObj, condRef);
    setConditionResultBoss(execCondition(reinterpret_cast<uint64_t>(charaObj), condRef));
}

// Exact port of setConditionResultBoss (PREVIEW GAMECORE 0x401FB180).
// UPGRADED: mods -- setConditionResultBoss is hookable
inline void setConditionResultBoss(int val) {
    AOM_MOD_HOOK(setConditionResultBoss, val);
    bossConditionResult() = static_cast<uint32_t>(val);
}

// Exact port of SCRConditionResultBoss (PREVIEW GAMECORE 0x401FB1A0):
// UPGRADED: mods -- SCRConditionResultBoss is hookable
inline uint32_t SCRConditionResultBoss() {
    AOM_MOD_HOOK(SCRConditionResultBoss);
    return bossConditionResult();
}

// Exact port of SCRConditionLessDistanceToBossWorldXZ (PREVIEW GAMECORE 0x401FCAA0)
// UPGRADED: mods -- SCRConditionLessDistanceToBossWorldXZ is hookable
inline uint64_t SCRConditionLessDistanceToBossWorldXZ(float maxDist, void* charaObj) {
    AOM_MOD_HOOK(SCRConditionLessDistanceToBossWorldXZ, maxDist, charaObj);
    std::int32_t boss = ::gamecore::SCRGetFirstObj(static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));  // 401fcab0 addiu a0,v0,-28048
    if (boss == 0) {
        return 0;
    }

    ::manager::LayoutClass* bossLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(boss)));
    ::manager::LayoutClass* selfLayout = ::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj));

    // VU0: distance calculation
    using namespace vu0;
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    vec4f* bossPos = ::kernel::ps2mem::ps2ptr<vec4f>(static_cast<std::uint32_t>(bossLayout->posPtr.addr));
    vec4f* playerPos = ::kernel::ps2mem::ps2ptr<vec4f>(static_cast<std::uint32_t>(selfLayout->posPtr.addr));
    vec4f bossVec = *bossPos;
    vec4f selfVec = *playerPos;
    vec4f diff = vsub(bossVec, selfVec);  // 401fcaf8 vsub.xyzw vf7,vf5,vf6
    vec4f sq = vmul(diff, diff);          // 401fcafc vmul.xz  vf7,vf7,vf7
    vec4f sum = vaddbc_z(sq, sq);         // 401fcb00 vaddbc.x.z -> sum.x = sq.x + sq.z
    float Q = vsqrt(sum.x);               // 401fcb04 vsqrt Q,vf7x (vwaitq at 401fcb08 is a no-op on PC)
    float distance = Q;

    return (distance <= maxDist) ? 1 : 0;  // 401fcb14 c.ole.s f0,f20 / bc1t
}

// Exact port of SCRConditionOverDistanceToBossWorldXZ (PREVIEW GAMECORE 0x401FCB40).
// UPGRADED: mods -- SCRConditionOverDistanceToBossWorldXZ is hookable
inline uint64_t SCRConditionOverDistanceToBossWorldXZ(float minDist, void* charaObj) {
    AOM_MOD_HOOK(SCRConditionOverDistanceToBossWorldXZ, minDist, charaObj);
    // 401fcb50/60: gcGlobalVar (0x40209000) + 0x270 = the BOSS group slot, passed BY VALUE to
    // the uint32_t overload -- the group-head walk at 0x4013C3A0, which is what `jal 0x4013c3a0`
    // names.  See defect (4) in the banner.
    uint64_t boss =
        ::gamecore::SCRGetFirstObj(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
    if (boss == 0) {
        return 0;  // 401fcb6c
    }

    ::manager::LayoutClass* bossLayout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(boss)));    // 401fcb74
    ::manager::LayoutClass* selfLayout = ::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj));  // 401fcb80

    // VU0: horizontal distance
    using namespace vu0;
    vec4f* bossPos = ::kernel::ps2mem::ps2ptr<vec4f>(static_cast<std::uint32_t>(bossLayout->posPtr.addr));
    vec4f* playerPos = ::kernel::ps2mem::ps2ptr<vec4f>(static_cast<std::uint32_t>(selfLayout->posPtr.addr));
    vec4f bossVec = *bossPos;             // 401fcb90 lqc2 vf5
    vec4f selfVec = *playerPos;           // 401fcb94 lqc2 vf6
    vec4f diff = vsub(bossVec, selfVec);  // 401fcb98 vsub.xyzw
    vec4f sq = vmul(diff, diff);          // 401fcb9c vmul.xz
    vec4f sum = vaddbc_z(sq, sq);         // 401fcba0 vaddbc.x.z -> .x = dx² + dz²
    float Q = vsqrt(sum.x);               // 401fcba4 (vwaitq is a no-op here)
    float distance = Q;

    return (minDist <= distance) ? 1 : 0;  // 401fcbb4 c.ole.s f20,f0
}

// Exact port of SCRConditionBossCheck (PREVIEW GAMECORE 0x401FD888)
// UPGRADED: mods -- SCRConditionBossCheck is hookable
inline bool SCRConditionBossCheck(uint32_t* gameObjRef) {
    AOM_MOD_HOOK(SCRConditionBossCheck, gameObjRef);
    int32_t boss = static_cast<int32_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup))));

    int sheet;
    if ((*gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask) == 0) {  // 0x401fd8b8 beq v0,zero,0x401fd8c8
        sheet = 0;                                                    // 0x401fd8c8 daddu t3,zero,zero
    } else {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(gameObjRef) -
                                        (*gameObjRef & ::kernel::ps2mem::kBackRefOffsetMask));
    }

    int gameObj;
    // 0x401fd8d4 lw v1,0x2f94(v0) -> *(int*)DldSysUndefSymbol : the packed-ref sentinel.
    // Host spelling is `DldSysUndefSymbol`, already declared at this file's line 166 and used
    // by every other packed-ref resolve in this file (e.g. lines 450, 573, 608).
    if (sheet == 0) {  // 0x401fd8cc beq t3,zero,0x401fd8e8
        gameObj = 0;
    } else if (sheet == DldSysUndefSymbol) {  // 0x401fd8d8 beql t3,v1
        gameObj = 0;
    } else {
        gameObj = static_cast<int>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))
                                       ->dataAdrs);  // 0x401fd8e4
    }

    if (boss == 0)
        return false;  // 0x401fd8ec beql a0,zero
    if (gameObj == 0)
        return false;  // 0x401fd8f4 bnel v0,zero (inverted)
    return static_cast<int>(::kernel::ps2mem::ps2ptr<GameObject>(static_cast<uint32_t>(gameObj))->loadedObj) == boss;
}
}  // namespace gamecore
