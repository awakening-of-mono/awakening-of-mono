#pragma once

#include <cstddef>
#include <cstdint>
#include "../memory/ps2_memory.h"

namespace kernel {

// The display-list record every iosDl* accessor reaches from one base register; distinct from
// DLState (the callback block). The binary bounds layerStack at 256 (iosDlPushLayer slti a1,256).
struct DlStateRecord {
    std::int32_t bufferBase[2];  // guess
    std::int32_t transAdrs[2];   // guess
    std::int32_t packetPtrPath1;
    std::int32_t layerNum;
    std::int32_t workBufId;
    std::int32_t layer;
    std::int32_t lockGroup[2];  // guess
    std::int32_t lockCount[2];  // guess
    std::int32_t layerStack[256];
};

static_assert(offsetof(DlStateRecord, bufferBase) == 0x00);
static_assert(offsetof(DlStateRecord, transAdrs) == 0x08);
static_assert(offsetof(DlStateRecord, packetPtrPath1) == 0x10);
static_assert(offsetof(DlStateRecord, layerNum) == 0x14);
static_assert(offsetof(DlStateRecord, workBufId) == 0x18);
static_assert(offsetof(DlStateRecord, layer) == 0x1C);
static_assert(offsetof(DlStateRecord, lockGroup) == 0x20);
static_assert(offsetof(DlStateRecord, lockCount) == 0x28);
static_assert(offsetof(DlStateRecord, layerStack) == 0x30);

}  // namespace kernel

inline ::kernel::DlStateRecord* dlState() {
    return ::kernel::ps2mem::ps2ptr<::kernel::DlStateRecord>(cell::kernel::dlState);
}
