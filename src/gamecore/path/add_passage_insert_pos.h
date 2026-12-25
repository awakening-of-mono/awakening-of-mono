#pragma once

#include <cstdint>
#include <cstring>  // std::memcpy -- the `lq`/`sq` quadword move in setPassageInsertSlot
#include "user_path_work_struct.h"

namespace gamecore {

// Exact port of setPassageInsertSlot (PREVIEW GAMECORE 0x401DC020)
// Name invented: not in the binary
// UPGRADED: mods -- setPassageInsertSlot is hookable
inline uint64_t setPassageInsertSlot(uint64_t work, int32_t field14, int32_t field1c, uint64_t record, int32_t field16,
                                     int32_t slot) {
    AOM_MOD_HOOK(setPassageInsertSlot, work, field14, field1c, record, field16, slot);
    if (slot >= 20) {
        return 0;
    }
    PassageWork* slotPtr = &::kernel::ps2mem::ps2ptr<UserPathWork>(static_cast<std::uint32_t>(work))->passages[slot];
    const uint8_t* recordPtr = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(record));

    std::memcpy(slotPtr->pos, recordPtr, 16);

    slotPtr->rayCut = 1;

    slotPtr->pointIdx = static_cast<int16_t>(field14);
    slotPtr->areaIdx = field1c;
    slotPtr->lineIdx = static_cast<int16_t>(field16);
    slotPtr->routeEnd = 0;
    slotPtr->lock = 0;

    return 1;  // 401dc03c v0 = 1
}

// Exact port of addPassageInsertPos (RETAIL GAMECORE 0x401FA4A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DB510 -- user path work offsets
// UPGRADED: mods -- addPassageInsertPos is hookable
inline uint64_t addPassageInsertPos(uint64_t pathWorkAddr, uint64_t record) {
    AOM_MOD_HOOK(addPassageInsertPos, pathWorkAddr, record);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkAddr));
    uint32_t count = static_cast<uint32_t>(pathWork->passageCount);

    if (pathWork->userPathMode == kUserPathModeAttain) {
        uint32_t shiftLeft = count;
        if (count == 0x14) {  // Cap at 20 entries
            shiftLeft = 0x13;
        }

        // Shift existing entries down by 4 uint64_t's (0x20 bytes)
        if (0 < static_cast<int>(shiftLeft)) {
            uint64_t* passageWords = reinterpret_cast<uint64_t*>(&pathWork->passages[0]);
            do {
                shiftLeft = shiftLeft - 1;
                passageWords[4] = passageWords[0];
                passageWords[5] = passageWords[1];
                passageWords[6] = passageWords[2];
                passageWords[7] = passageWords[3];
                passageWords = passageWords + 4;
            } while (shiftLeft != 0);
            count = static_cast<uint32_t>(pathWork->passageCount);
        }

        if (count < 0x14) {
            pathWork->passageCount = count + 1;
        }

        uint64_t slot = setPassageInsertSlot(pathWorkAddr, -1, -1, record, -1, 0);
        return slot;
    }
    return 0;
}

}  // namespace gamecore
