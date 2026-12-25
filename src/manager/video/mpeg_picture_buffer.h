#pragma once

#include <cstdint>

#include "../../kernel/memory/ps2_memory.h"

namespace manager {

// Exact port of sceMpegGetPictureBuffer (RETAIL MANAGER 0x402F3E58)
// Name invented: not in the binary
// UPGRADED: mods -- sceMpegGetPictureBuffer is hookable
// Rotates the three reference/output frame slots (+0x1C8.. forward, +0x1D8.. backward, +0x1E8.. output
// pairs), picks the slot the coming picture decodes into and stamps the picture's header fields on it.
// Returns 1 when the picture's references are ready. A picture_structure outside 1..3 leaves the slot
// at 0, so the stamp lands in low RAM as on the PS2.
inline int32_t sceMpegGetPictureBuffer(uint8_t* mpegObj, int32_t param2) {
    AOM_MOD_HOOK(sceMpegGetPictureBuffer, mpegObj, param2);
    auto cell = [mpegObj](uint32_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(mpegObj + off); };
    auto at = [](uint32_t base, uint32_t off) -> int32_t& { return *::kernel::ps2mem::ps2ptr<int32_t>(base + off); };
    auto ready = [&](uint32_t slotCell) { return at(static_cast<uint32_t>(cell(slotCell)), 0x28) == 1; };

    int32_t structure = cell(0x184);
    const int32_t codingType = cell(0x160);
    const int32_t fieldsNeeded = (structure == 3) ? 2 : 4;
    int32_t result = 0;

    if (codingType == 3) {
        const int32_t fields = cell(0xB4) + cell(0xB8);
        cell(0x1D0) = cell(0x1D4);
        cell(0x1E0) = cell(0x1E4);
        cell(0x1F0) = cell(0x1F4);
        if (!(fields < fieldsNeeded)) {
            cell(0xFC) = 0;
            cell(0x1B8) = 0;
            cell(0x1B4) = 0;
        }
        if ((cell(0xFC) != 0 || cell(0x1B8) != 0) && cell(0x1B4) == 0) {
            at(static_cast<uint32_t>(cell(0x1C8)), 0x28) = 0;
            at(static_cast<uint32_t>(cell(0x1D8)), 0x28) = 0;
            at(static_cast<uint32_t>(cell(0x1E8)), 0x28) = 0;
            structure = cell(0x184);
        }
        cell(0xFC) = 0;
        cell(0x1B8) = 0;
        if (structure == 3) {
            if (ready(0x1C8) || cell(0x1B4) != 0)
                result = ready(0x1CC) ? 1 : 0;
        } else if ((ready(0x1D8) && ready(0x1E8)) || cell(0x1B4) != 0) {
            if (ready(0x1DC))
                result = ready(0x1EC) ? 1 : 0;
        }
    } else {
        if (param2 == 0) {
            const int32_t f0 = cell(0x1C8), f1 = cell(0x1CC);
            const int32_t b0 = cell(0x1D8), b1 = cell(0x1DC);
            const int32_t o0 = cell(0x1E8), o1 = cell(0x1EC);
            cell(0x1CC) = f0;
            cell(0x1DC) = b0;
            cell(0x1C8) = f1;
            cell(0x1D8) = b1;
            cell(0x1E8) = o1;
            cell(0x1EC) = o0;
        }
        cell(0x1D0) = cell(0x1CC);
        cell(0x1E0) = cell(0x1DC);
        cell(0x1F0) = cell(0x1EC);
        if (structure == 3) {
            if (codingType != 2) {
                result = 1;
            } else if (ready(0x1C8)) {
                result = 1;
            }
        } else if (codingType != 2) {
            result = 1;
        } else {
            if (param2 != 0 && at(static_cast<uint32_t>(structure != 1 ? cell(0x1DC) : cell(0x1EC)), 0x28) == 1) {
                result = 1;
            } else if (ready(0x1D8) && ready(0x1E8)) {
                result = 1;
            }
        }
    }

    uint32_t slot = 0;
    if (structure == 2)
        slot = static_cast<uint32_t>(cell(0x1F0));
    else if (structure == 1)
        slot = static_cast<uint32_t>(cell(0x1E0));
    else if (structure == 3)
        slot = static_cast<uint32_t>(cell(0x1D0));
    at(slot, 0x28) = 0;
    *::kernel::ps2mem::ps2ptr<int64_t>(slot + 0x18) = *reinterpret_cast<int64_t*>(mpegObj + 0x838);
    at(slot, 0x2C) = cell(0x160);
    *::kernel::ps2mem::ps2ptr<int64_t>(slot + 0x20) = *reinterpret_cast<int64_t*>(mpegObj + 0x840);
    at(slot, 0x30) = cell(0x184);
    at(slot, 0x34) = cell(0x14C);
    at(slot, 0x38) = cell(0x198);
    at(slot, 0x3C) = cell(0x188);
    at(slot, 0x40) = cell(0x194);
    at(slot, 0x44) = cell(0x19C);
    at(slot, 0x48) = cell(0x1A0);
    at(slot, 0x4C) = cell(0x1A4);
    at(slot, 0x50) = cell(0x1A8);
    at(slot, 0x54) = cell(0x1AC);
    at(slot, 0x58) = cell(0x1B0);
    at(slot, 0x5C) = cell(0x158);
    at(slot, 0x60) = cell(0x15C);
    return result;
}

}  // namespace manager
