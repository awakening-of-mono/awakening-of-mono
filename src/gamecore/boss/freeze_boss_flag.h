#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "boss_common_decls.h"
#include "../../manager/character/character_class_struct.h"

namespace manager {
int32_t GetSkeletonFocusNode(uint32_t* refAddr);                          // 0x4027e438
int GAMEUTIL_get_node_posi_by_id(float* outPos, int objPtr, int nodeId);  // 0x402043c0
}  // namespace manager

namespace gamecore {

// Exact port of getFreezeBossFlag (PREVIEW GAMECORE 0x40107310)
// UPGRADED: mods -- getFreezeBossFlag is hookable
inline int* getFreezeBossFlag() {
    AOM_MOD_HOOK(getFreezeBossFlag);
    return &::freezeBossFlag();
}

// Exact port of setFreezeBossFlag (RETAIL GAMECORE 0x40107B98)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40107320 -- character class offsets
// UPGRADED: mods -- setFreezeBossFlag is hookable
inline void setFreezeBossFlag() {
    AOM_MOD_HOOK(setFreezeBossFlag);
    int32_t bossNode = ::kernel::isysGroupForFirst(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
    int32_t lastNode = 0;

    if (bossNode != 0) {  // 0x4010734c beq s0,zero,0x40107380
        lastNode = bossNode;
        for (;;) {
            ::manager::CharacterClass* cc =
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lastNode)));
            uint8_t freezeFlag =
                *::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::gamecore::freezeBossFlag));
            if (cc != 0) {
                cc->freezeBossFlag = freezeFlag;
            }
            bossNode = ::kernel::isysGroupForNext(bossNode);
            if (bossNode == 0)
                break;
            lastNode = bossNode;
        }
    }

    if (lastNode != 0) {  // 0x40107380 beq s1,zero,0x401073a8
        ::kernel::isysGroupForExit(lastNode);
    }
}

}  // namespace gamecore
