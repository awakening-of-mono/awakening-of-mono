#pragma once

#include <cstdint>
#include "../kernel_decls.h"
#include "shock_request_struct.h"
#include "ios_pad_data_struct.h"

extern "C" std::uint32_t aomcc_shockListAlloc(std::uint32_t ps2CodeWord, std::uint32_t pool);

namespace kernel {

// Exact port of shockPoolAlloc (PREVIEW KERNEL 0x400078E8)
// Name invented: not in the binary
// UPGRADED: mods -- shockPoolAlloc is hookable
inline std::uint8_t* shockPoolAlloc(const std::int32_t* pool) {
    AOM_MOD_HOOK(shockPoolAlloc, pool);
    const std::int32_t count = pool[0];
    std::uint8_t* slot =
        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(pool[1])));
    for (std::int32_t i = 0; i < count; ++i, slot += 64) {
        if (slot[0] == 0)
            return slot;
    }
    return nullptr;
}

// Exact port of shockPoolFree (PREVIEW KERNEL 0x40007930)
// Name invented: not in the binary
// UPGRADED: mods -- shockPoolFree is hookable
inline void shockPoolFree(std::uint8_t* node) {
    AOM_MOD_HOOK(shockPoolFree, node);
    node[0] = 0;
}

// Exact port of shockCreateNode (PREVIEW KERNEL 0x40007268)
// Name invented: not in the binary
// UPGRADED: mods -- shockCreateNode is hookable
inline void* shockCreateNode(void* listHead, const std::uint8_t* entry, std::uint32_t word, std::uint32_t arg3,
                             std::uint32_t arg4) {
    AOM_MOD_HOOK(shockCreateNode, listHead, entry, word, arg3, arg4);
    auto u32at = [](std::uint32_t addr) -> std::uint32_t& {
        return *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(addr));
    };
    const std::uint32_t reg = u32at(cell::kernel::shockVoiceSetRegistry);
    if (reg == 0 || listHead == nullptr)
        return nullptr;

    std::uint8_t* const list = static_cast<std::uint8_t*>(listHead);
    const IosPadData* const pad = reinterpret_cast<const IosPadData*>(list - offsetof(IosPadData, shockList));
    const std::uint32_t sel = word & 0xFFu;
    const std::uint32_t vset = u32at(ps2mem::ps2ptr<const ShockVoiceSetRegistry>(reg)->slots + sel * 4u);
    if (vset == 0)
        return nullptr;

    const std::uint32_t nodeWord = aomcc_shockListAlloc(pad->shockAlloc, pad->shockPool);
    if (nodeWord == 0)
        return nullptr;
    ShockRequest* const node = ps2mem::ps2ptr<ShockRequest>(nodeWord);

    node->requestFlags = arg4;
    node->voiceSet = static_cast<std::uint8_t>(sel);
    node->requestSeq = arg3;

    std::uint32_t flagsStream = 0;
    if (entry[0] != 0xFF) {
        const std::uint32_t table = ps2mem::ps2ptr<ShockVoiceSet>(vset)->flagsTable;
        flagsStream = table + u32at(table + entry[0] * 4u);
    }
    std::uint32_t levelStream = 0;
    if (entry[1] != 0xFF) {
        const std::uint32_t table = ps2mem::ps2ptr<ShockVoiceSet>(vset)->levelTable;
        levelStream = table + u32at(table + entry[1] * 4u);
    }

    node->flagsStream = flagsStream;
    node->levelStream = levelStream;
    node->timeScale = 64;
    node->state = kShockBothActive;
    node->levelFrom = 0;
    node->flagsCursor = 0;
    node->flagsSegLen = 0;
    node->flagsTime = 0;
    node->flagsSegStart = 0;
    node->flagsPos = 0;
    node->flagsLoopCount = 0;
    node->levelCursor = 0;
    node->levelSegLen = 0;
    node->levelTime = 0;
    node->levelSegStart = 0;
    node->levelPos = 0;
    node->levelLoopCount = 0;
    node->intensity = 0xFF;
    node->unused_patternByte1 = static_cast<std::uint8_t>(word >> 8);

    const std::int32_t level =
        static_cast<std::int32_t>(entry[2]) * static_cast<std::int32_t>((word >> 16) & 0xFFu) / 255;
    node->intensity = static_cast<std::uint8_t>(level < 256 ? level : 255);
    node->prev = 0;
    const std::int32_t scale = (static_cast<std::int32_t>(entry[3]) * static_cast<std::int32_t>(word >> 24)) >> 6;
    node->timeScale = static_cast<std::uint8_t>(scale < 256 ? scale : 255);

    const std::uint32_t head = *reinterpret_cast<const std::uint32_t*>(list);
    node->next = head;
    if (head != 0)
        ps2mem::ps2ptr<ShockRequest>(head)->prev = nodeWord;
    *reinterpret_cast<std::uint32_t*>(list) = nodeWord;
    return node;
}

}  // namespace kernel
