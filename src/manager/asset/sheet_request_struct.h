#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

enum SheetRequestOpcode : std::int32_t {  // guess
    kSheetReqSegmentLoad = 0,             // guess
    kSheetReqSegmentUnload = 1,           // guess
    kSheetReqMapDataLoad = 2,             // guess
    kSheetReqMapDataUnload = 3,           // guess
    kSheetReqStageTexLoad = 4,            // guess
    kSheetReqStageTexUnload = 5,          // guess
    kSheetReqTexSegReleaseAll = 6,        // guess
    kSheetReqAdpcmIntLoad = 7,            // guess
    kSheetReqDirectFileLoad = 8,          // guess
    kSheetReqNop = 9,                     // guess
    kSheetReqAllWait = 10,                // guess
    kSheetReqSpecialFsStart = 11,         // guess
    kSheetReqSpecialFsEnd = 12,           // guess
    kSheetReqGetClock = 13,               // guess
};

// sheetMgrInit links a pool of 320 records with a stride of 48; +0x2C is the link word.
struct SheetRequest {
    std::int32_t opcode;  // guess
    std::int32_t flags;   // guess
    std::int32_t segDesc;   // guess
    std::int32_t segIndex;  // guess
    std::int32_t arg0;      // arg0..arg4: the opcode's arguments  // guess
    std::int32_t arg1;      // guess
    std::int32_t arg2;      // guess
    std::int32_t arg3;      // guess
    std::int32_t arg4;      // guess
    std::int32_t unused_adpcmBufferSize;  // a dead t1 argument: sheetFsLoadAdpcmInt never reads it
    std::int32_t status;  // guess
    std::int32_t next;    // guess
};
static_assert(offsetof(SheetRequest, opcode) == 0x0);
static_assert(offsetof(SheetRequest, flags) == 0x4);
static_assert(offsetof(SheetRequest, segDesc) == 0x8);
static_assert(offsetof(SheetRequest, segIndex) == 0xC);
static_assert(offsetof(SheetRequest, arg0) == 0x10);
static_assert(offsetof(SheetRequest, arg1) == 0x14);
static_assert(offsetof(SheetRequest, arg2) == 0x18);
static_assert(offsetof(SheetRequest, arg3) == 0x1C);
static_assert(offsetof(SheetRequest, arg4) == 0x20);
static_assert(offsetof(SheetRequest, unused_adpcmBufferSize) == 0x24);
static_assert(offsetof(SheetRequest, status) == 0x28);
static_assert(offsetof(SheetRequest, next) == 0x2C);
static_assert(sizeof(SheetRequest) == 0x30);

}  // namespace manager
