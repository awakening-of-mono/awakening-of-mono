#pragma once

#include <cstddef>
#include <cstdint>

#include "../../manager/save/mc_main_data_info_struct.h"

namespace gamecore {

// The load/save menus' work block (cell mcWork), shared by the two scripts, their state machines and the card-I/O
// child. It runs up to the next cell, mcLoadCheck, at +0x708.
struct MemoryCardWork {
    int32_t ioRunning;                       // guess
    int32_t ioCommand;                       // guess
    int32_t portStatus[2];                   // guess
    int32_t cardChanged;                     // guess
    int32_t cardMask;                        // guess
    uint8_t pad_0x18[0x004];                 // touched by none of the users
    int32_t polledPort;                      // guess
    int32_t commandDone;                     // guess
    int32_t ioSucceeded;                     // guess
    int32_t port;                            // guess
    int32_t selectedFile;                    // guess
    int32_t progressPercent;                 // guess
    int32_t slotSelectShown;                 // guess
    ::manager::McMainDataInfo mainDataInfo;  // guess
    uint32_t savePointRecord;                // guess
    uint8_t pad_0x704[0x004];
};

static_assert(offsetof(MemoryCardWork, ioRunning) == 0x000, "MemoryCardWork +0x00");
static_assert(offsetof(MemoryCardWork, ioCommand) == 0x004, "MemoryCardWork +0x04");
static_assert(offsetof(MemoryCardWork, portStatus) == 0x008, "MemoryCardWork +0x08");
static_assert(offsetof(MemoryCardWork, cardChanged) == 0x010, "MemoryCardWork +0x10");
static_assert(offsetof(MemoryCardWork, cardMask) == 0x014, "MemoryCardWork +0x14");
static_assert(offsetof(MemoryCardWork, pad_0x18) == 0x018, "MemoryCardWork +0x18");
static_assert(offsetof(MemoryCardWork, polledPort) == 0x01c, "MemoryCardWork +0x1c");
static_assert(offsetof(MemoryCardWork, commandDone) == 0x020, "MemoryCardWork +0x20");
static_assert(offsetof(MemoryCardWork, ioSucceeded) == 0x024, "MemoryCardWork +0x24");
static_assert(offsetof(MemoryCardWork, port) == 0x028, "MemoryCardWork +0x28");
static_assert(offsetof(MemoryCardWork, selectedFile) == 0x02c, "MemoryCardWork +0x2c");
static_assert(offsetof(MemoryCardWork, progressPercent) == 0x030, "MemoryCardWork +0x30");
static_assert(offsetof(MemoryCardWork, slotSelectShown) == 0x034, "MemoryCardWork +0x34");
static_assert(offsetof(MemoryCardWork, mainDataInfo) == 0x038, "MemoryCardWork +0x38");
static_assert(offsetof(MemoryCardWork, savePointRecord) == 0x700, "MemoryCardWork +0x700");
static_assert(offsetof(MemoryCardWork, pad_0x704) == 0x704, "MemoryCardWork +0x704");
static_assert(sizeof(MemoryCardWork) == 0x708, "MemoryCardWork spans mcWork..mcLoadCheck");

}  // namespace gamecore
