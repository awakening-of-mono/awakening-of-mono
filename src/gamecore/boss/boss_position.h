#pragma once
#include "../gamecore_cells_scalar.h"

#include "../../kernel/math/ios_math_constants.h"
#include "boss_common_decls.h"
#include "../../manager/character/character_class_struct.h"

namespace gamecore {
// Exact port of getBossOrDefaultPosition (RETAIL GAMECORE 0x4010A808)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40109D70 -- character-class word +0x740 -> +0x750
// UPGRADED: mods -- getBossOrDefaultPosition is hookable
inline uint64_t getBossOrDefaultPosition(void* outPos) {
    AOM_MOD_HOOK(getBossOrDefaultPosition, outPos);
    int bossObj = 0;

    // Get first object from script list
    int64_t groupFirst = ::kernel::isysGroupForFirst(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));  // gcGlobalVar
    if (groupFirst != 0) {
        bossObj = static_cast<int32_t>(groupFirst);  // folded into the host iterator
    }

    if (bossObj != 0) {
        // Deselect/release current object
        ::kernel::isysGroupForExit(bossObj);

        // Check if boss is active
        int64_t bossBooted = ::gamecore::bossStatBootChk();
        if (bossBooted > 0) {
            // Get object's AIWork
            ::manager::CharacterClass* bossClass =
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bossObj)));

            // Get target pointer from AIWork +0x750 -> +0x14
            const int32_t refAddrRaw = static_cast<int32_t>(bossClass->controlMode) + 0x14;
            int32_t focusNode =
                ::manager::GetSkeletonFocusNode(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(refAddrRaw)));

            // Calculate position from target
            uint64_t gotNode = static_cast<uint64_t>(
                ::manager::GAMEUTIL_get_node_posi_by_id(reinterpret_cast<float*>(outPos), bossObj, focusNode));

            // Return if calculation succeeded (matches boss active state)
            if (gotNode == (uint64_t)(bossBooted > 0)) {
                return gotNode;
            }
        }
    }

    // ZeroPoint
    uint32_t* outWords = (uint32_t*)outPos;
    outWords[0] = reinterpret_cast<const uint32_t*>(::ZeroPoint)[0];
    outWords[1] = reinterpret_cast<const uint32_t*>(::ZeroPoint)[1];
    outWords[2] = reinterpret_cast<const uint32_t*>(::ZeroPoint)[2];
    outWords[3] = reinterpret_cast<const uint32_t*>(::ZeroPoint)[3];

    return 0;
}

// Exact port of GAMEUTIL_get_boss_interest_position (RETAIL GAMECORE 0x40108028)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40107730 -- character-class word +0x740 -> +0x750
// UPGRADED: mods -- GAMEUTIL_get_boss_interest_position is hookable
inline int32_t GAMEUTIL_get_boss_interest_position(uint8_t* outPos, int32_t which) {
    AOM_MOD_HOOK(GAMEUTIL_get_boss_interest_position, outPos, which);
    // Walk the BOSS group at gcGlobalVar+0x270.
    int32_t bossObj = 0;
    int32_t cursor = ::kernel::isysGroupForFirst(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)));
    if (cursor != 0) {
        bossObj = cursor;  // (see the host note)
    }
    if (bossObj != 0) {
        ::kernel::isysGroupForExit(bossObj);
    }

    // Walk the PLAYER group at gcGlobalVar+0x268.
    int32_t playerObj = 0;
    cursor = ::kernel::isysGroupForFirst(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));
    if (cursor != 0) {
        playerObj = cursor;
    }
    if (playerObj != 0) {
        ::kernel::isysGroupForExit(playerObj);
    }

    // While the player is in sight-on, the boss-or-default producer wins outright.
    if (static_cast<int32_t>(nico_playerIsActingSightOn(static_cast<uint32_t>(playerObj))) == 1) {
        if (static_cast<int32_t>(getBossOrDefaultPosition(outPos)) == 1) {
            return 1;
        }
    }

    // The sect=5 override -- flag at 0x4022C4C8, quad at 0x4022C4D0.
    if (bossInterestAutoGetFlag() == 0) {
        std::memcpy(outPos,
                    ::kernel::ps2mem::ps2ptr<const void>(
                        static_cast<std::uint32_t>(cell::gamecore::customBossInterestPosition)),
                    16);
        return 1;
    }

    if (bossObj != 0) {
        if (bossStatBootChk() > 0) {
            void* animSlot = ::manager::get_interest_type_camera_lws_animation();
            if (animSlot != nullptr) {
                // The 0xB0-byte pose block the data sampler fills, at sp+0.
                alignas(16) uint8_t pose[0xB0];
                if (::manager::get_interest_type_camera_lws_animation_data(
                        reinterpret_cast<int32_t*>(pose), reinterpret_cast<int32_t*>(animSlot), bossObj) == 1) {
                    float* const quat = reinterpret_cast<float*>(pose + 0x90);  // s4 = sp+144
                    float* const pos = reinterpret_cast<float*>(pose + 0xA0);   // s3 = sp+160
                    const int32_t nodeId = *reinterpret_cast<int32_t*>(pose + 0x54);
                    if (::manager::GAMEUTIL_get_node_quaternion_posi_by_id(quat, pos, bossObj,
                                                                           static_cast<int64_t>(nodeId)) == 1) {
                        // Out = pos + rotate(quat, pose+0x70)
                        ::manager::GetOffsetPositionQuaternion(reinterpret_cast<float*>(outPos), pos,
                                                               reinterpret_cast<const float*>(pose + 0x70), quat);
                        return 1;
                    }
                }
            } else {
                // No interest animation -- fall back to the boss's focus node.
                ::manager::CharacterClass* const charClass =
                    ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(bossObj)));
                const int32_t refAddrRaw = static_cast<int32_t>(charClass->controlMode) + 0x10;
                const int32_t focusNode = ::manager::GetSkeletonFocusNode(
                    ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(refAddrRaw)));
                if (::manager::GAMEUTIL_get_node_posi_by_id(reinterpret_cast<float*>(outPos), bossObj, focusNode) ==
                    1) {
                    return 1;
                }
            }
        }
    }

    // Only selector 1 gets the boss-cloud fallback.
    if (which == 1) {
        const int32_t activeBoss = bossStatGetActiveBoss();
        if (activeBoss != 0) {
            bossStatGetBossCloudPos(outPos, activeBoss);
            // y += 140.0f (lui at,0x430C)
            *reinterpret_cast<float*>(outPos + 4) = *reinterpret_cast<float*>(outPos + 4) + 140.0f;
            return 1;
        }
    }

    std::memcpy(outPos, ::ZeroPoint, 16);
    return 0;
}

}  // namespace gamecore
