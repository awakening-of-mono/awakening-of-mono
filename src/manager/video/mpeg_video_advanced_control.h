#pragma once
#include <cstdint>

namespace manager {

extern "C" int64_t aomcc_mpeg_execCallback(uint32_t ps2CodeWord, uint32_t mpegCtx);  // link_bridges.h

int32_t sceMpegGetPictureBuffer(uint8_t* mpegObj, int32_t param2);
int32_t updateStateAndSelectTarget(uint8_t* obj);
void _sceMpegOutputFrame(uint8_t* obj, int unreadA1, int pictureCount);
int64_t _sceMpegNextHeader(int32_t* decoderState);
int32_t _sceMpegFlush(int32_t mpegCtx);

// Exact port of mpegVideoAdvancedControl (RETAIL MANAGER 0x402F4280)
// Name invented: not in the binary
// UPGRADED: mods -- mpegVideoAdvancedControl is hookable
// Field-picture step of the decode loop: the first field, then the next header, which must be the
// opposite field (else -1), then the second field. Outside [rangeStart, rangeEnd) neither field is
// decoded and callback slot 1 runs after the pair.
inline int32_t mpegVideoAdvancedControl(uint8_t* playerObj, int32_t rangeStart, int32_t rangeEnd) {
    AOM_MOD_HOOK(mpegVideoAdvancedControl, playerObj, rangeStart, rangeEnd);
    uint8_t* const dec =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(*reinterpret_cast<uint32_t*>(playerObj + 0x40)));
    auto cell = [dec](uint32_t off) -> int32_t& { return *reinterpret_cast<int32_t*>(dec + off); };

    cell(0x130) = 0;
    const bool decode = rangeEnd == -1 || rangeStart < rangeEnd;
    if (cell(8) == 0) {
        *reinterpret_cast<int32_t*>(playerObj + 8) = 0;
        cell(8) = 1;
    }
    if (sceMpegGetPictureBuffer(dec, 0) != 0 && decode)
        updateStateAndSelectTarget(dec);
    if (cell(0x878) != 0)
        return 0;

    cell(0x130) = 1;
    if (_sceMpegNextHeader(reinterpret_cast<int32_t*>(dec)) == 0) {
        _sceMpegFlush(static_cast<int32_t>(reinterpret_cast<uintptr_t>(playerObj)));
        cell(0) = 1;
        return 0;
    }
    const int32_t secondField = cell(0xE8) != 1 ? 1 : 2;
    if (cell(0x184) != secondField)
        return -1;

    int32_t result = 0;
    if (sceMpegGetPictureBuffer(dec, 1) != 0 && decode)
        result = updateStateAndSelectTarget(dec) != 0 ? 1 : 0;
    if (cell(0x878) != 0)
        return 0;

    _sceMpegOutputFrame(dec, cell(0x128), cell(4));
    cell(0x130) = 0;
    *reinterpret_cast<int32_t*>(playerObj + 8) = cell(0x128) - cell(0xC0);
    cell(0x128) = cell(0x128) + 1;
    cell(4) = cell(4) + 1;
    if (decode)
        return result;

    const uint32_t table = *reinterpret_cast<uint32_t*>(playerObj + 0x40);
    if (table != 0) {
        const uint32_t callback = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(table + 0x18));
        if (callback != 0)
            aomcc_mpeg_execCallback(callback, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(playerObj)));
    }
    return result;
}

}  // namespace manager
