#pragma once

#include <cstddef>
#include <cstdint>
#include "omake_stat_struct.h"

namespace gamecore {

// The cell checkpointSaveImage: gStatCheckPointSaveCore fills it block by block, gStatMcSave writes 0x3C90 bytes of
// it to the card. The blocks are byte areas copied by size (gameFlagCheckPointSave, backStageCheckPointSave, the
// sprite-log work and status).
struct CheckpointSaveImage {
    std::uint8_t gameFlags[0x50];  // guess
    std::uint8_t pad50[0x14];
    std::uint8_t gameWork[0x68];  // guess
    std::uint8_t padCC[0x128];
    std::uint8_t fruitsFlags[0x190];  // guess
    std::uint8_t tailsFlags[0x320];   // guess
    std::uint8_t gexsFlags[0x320];    // guess
    std::uint8_t backStage[0x24C];    // guess
    std::uint8_t sprLogWork[0x2D00];  // guess
    std::uint8_t pad3910[0x300];
    std::uint8_t sprLogStatus[0xC];  // guess
    std::uint8_t context;            // guess
    std::uint8_t pad3C1D[3];
    OmakeStat omakeStat;  // guess
};

static_assert(offsetof(CheckpointSaveImage, gameFlags) == 0x00);
static_assert(offsetof(CheckpointSaveImage, gameWork) == 0x64);
static_assert(offsetof(CheckpointSaveImage, fruitsFlags) == 0x1F4);
static_assert(offsetof(CheckpointSaveImage, tailsFlags) == 0x384);
static_assert(offsetof(CheckpointSaveImage, gexsFlags) == 0x6A4);
static_assert(offsetof(CheckpointSaveImage, backStage) == 0x9C4);
static_assert(offsetof(CheckpointSaveImage, sprLogWork) == 0xC10);
static_assert(offsetof(CheckpointSaveImage, sprLogStatus) == 0x3C10);
static_assert(offsetof(CheckpointSaveImage, context) == 0x3C1C);
static_assert(offsetof(CheckpointSaveImage, omakeStat) == 0x3C20);
static_assert(sizeof(CheckpointSaveImage) == 0x3C90);

}  // namespace gamecore
