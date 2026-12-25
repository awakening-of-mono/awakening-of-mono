#pragma once
#include <cstdint>

namespace manager {

extern "C" int64_t aomcc_mpeg_execCallback(uint32_t ps2CodeWord, uint32_t mpegCtx);  // link_bridges.h

int32_t sceMpegGetPictureBuffer(uint8_t* mpegObj, int32_t param2);
int32_t updateStateAndSelectTarget(uint8_t* obj);
void _sceMpegOutputFrame(uint8_t* obj, int unreadA1, int pictureCount);

// Exact port of mpegVideoControl (RETAIL MANAGER 0x402F4110)
// Name invented: not in the binary
// UPGRADED: mods -- mpegVideoControl is hookable
// Frame-picture step of the decode loop. Inside [rangeStart, rangeEnd) (or with no end) the picture is
// decoded; outside it only its buffer is claimed and callback slot 1 runs with a {1} packet.
inline int32_t mpegVideoControl(uint8_t* playerObj, int32_t rangeStart, int32_t rangeEnd) {
    AOM_MOD_HOOK(mpegVideoControl, playerObj, rangeStart, rangeEnd);
    uint8_t* const dec =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(*reinterpret_cast<uint32_t*>(playerObj + 0x40)));
    auto cell = [dec](uint32_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(dec + off); };
    int32_t skipped = 0;
    int32_t result;

    if (rangeEnd == -1 || rangeStart < rangeEnd) {
        if (cell(8) == 0) {
            *reinterpret_cast<int32_t*>(playerObj + 8) = 0;
            cell(8) = 1;
        }
        result = 0;
        if (sceMpegGetPictureBuffer(dec, 0) != 0)
            result = updateStateAndSelectTarget(dec) != 0 ? 1 : 0;
    } else {
        result = sceMpegGetPictureBuffer(dec, 0);
        if (playerObj != nullptr) {
            const uint32_t table = *reinterpret_cast<uint32_t*>(playerObj + 0x40);
            if (table != 0) {
                const uint32_t callback = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(table + 0x18));
                if (callback != 0)
                    aomcc_mpeg_execCallback(callback, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(playerObj)));
            }
        }
        skipped = 1;
    }

    if (cell(0x878) != 0)
        return 0;
    _sceMpegOutputFrame(dec, cell(0x128), cell(4));
    if (cell(0x184) != 3 && skipped == 0)
        cell(0x130) = cell(0x130) == 0 ? 1 : 0;
    *reinterpret_cast<int32_t*>(playerObj + 8) = cell(0x128) - cell(0xC0);
    if (cell(0x130) != 0)
        return result;
    cell(0x128) = cell(0x128) + 1;
    cell(4) = cell(4) + 1;
    return result;
}

}  // namespace manager
