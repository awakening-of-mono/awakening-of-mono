#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace gamecore {

// A row of SH_GameObjectStatusDEFAULT's data. processEntityFlagsFromModule steps the rows by 20
// (`addiu s0,s0,20` at 0x401100FC) and resolves bossStatusRef to a BossStatus row when kind is 0x303.
struct GameObjectStatus {
    ::kernel::ps2mem::BackRef<void> bossStatusRef;  // guess
    std::int32_t kind;                              // guess
    std::uint32_t dispFlagId;    // the game flag gStatGobjDispGflagChk/Set/Cls test and write  // guess
    std::uint32_t gobjAdrs;      // gStatSetGObjAdrs / gStatGetGObjAdrs; zero in all 173 retail rows
    std::uint32_t dispFlagMode;  // bit 1 inverts dispFlagId's sense  // guess
};
static_assert(offsetof(GameObjectStatus, bossStatusRef) == 0x0);
static_assert(offsetof(GameObjectStatus, kind) == 0x4);
static_assert(offsetof(GameObjectStatus, dispFlagId) == 0x8);
static_assert(offsetof(GameObjectStatus, gobjAdrs) == 0xC);
static_assert(offsetof(GameObjectStatus, dispFlagMode) == 0x10);
static_assert(sizeof(GameObjectStatus) == 0x14);

// GameObjectStatus::kind, the checkpoint object type backStageGobjCheckEntry reads through GameObject::gobjStatRef.
enum CheckpointObjectType : std::uint32_t {
    CHECKPOINT_TYPE_STANDARD = 0x103,  // Standard checkpoint
    CHECKPOINT_TYPE_VARIANT = 0x203,   // Variant checkpoint
    CHECKPOINT_TYPE_BOSS = 0x303,      // Boss arena checkpoint
};

}  // namespace gamecore
