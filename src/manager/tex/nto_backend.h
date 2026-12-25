#pragma once

#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>
#include "../../kernel/render/gs_psm.h"

namespace manager {

struct NTO2Info {
    uint32_t version = 0;
    uint32_t headerSize = 0;
    uint32_t clutOffset = 0;   // actually pixel data start (relative to NTO2)
    uint32_t pixelOffset = 0;  // pixel data end (relative to NTO2)
    uint32_t gsField = 0;
    uint32_t tw = 0, th = 0;
    uint32_t width = 0, height = 0;
    uint32_t psm = 0;
};

struct ParsedTexture {
    std::vector<uint8_t> rgba;  // width * height * 4 bytes (R, G, B, A)
    uint32_t width = 0;
    uint32_t height = 0;
    NTO2Info info;
    bool valid = false;
};

// Find NTO2 magic in data (may be inside XFF container)
inline int findNTO2(const uint8_t* data, size_t size) {
    for (size_t i = 0; i + 4 <= size; i++) {
        if (data[i] == 'N' && data[i + 1] == 'T' && data[i + 2] == 'O' && data[i + 3] == '2')
            return static_cast<int>(i);
    }
    return -1;
}

// Parse NTO2 header (32 bytes)
inline bool parseNTO2Header(const uint8_t* data, size_t size, int nto2Pos, NTO2Info& info) {
    if (nto2Pos < 0 || static_cast<size_t>(nto2Pos) + 32 > size)
        return false;
    const uint8_t* hdr = data + nto2Pos;

    if (hdr[0] != 'N' || hdr[1] != 'T' || hdr[2] != 'O' || hdr[3] != '2')
        return false;

    std::memcpy(&info.version, hdr + 0x04, 4);
    std::memcpy(&info.headerSize, hdr + 0x10, 4);
    std::memcpy(&info.clutOffset, hdr + 0x14, 4);   // pixel start
    std::memcpy(&info.pixelOffset, hdr + 0x18, 4);  // pixel end
    std::memcpy(&info.gsField, hdr + 0x1c, 4);

    uint16_t field1e;
    std::memcpy(&field1e, hdr + 0x1e, 2);
    info.tw = field1e & 0xf;
    info.th = (info.gsField >> 20) & 0xf;
    info.width = 1u << info.tw;
    info.height = 1u << info.th;
    info.psm = info.gsField & 0xff;

    return true;
}

// Decode PS2 CLUT colors. Alpha is 0-128, scale to 0-255.
inline void decodeCLUT(const uint8_t* clutData, size_t clutSize, int numColors, uint8_t* out /* numColors * 4 */) {
    for (int i = 0; i < numColors; i++) {
        size_t off = static_cast<size_t>(i) * 4;
        if (off + 4 <= clutSize) {
            out[i * 4 + 0] = clutData[off + 0];
            out[i * 4 + 1] = clutData[off + 1];
            out[i * 4 + 2] = clutData[off + 2];
            uint8_t a = clutData[off + 3];
            out[i * 4 + 3] = static_cast<uint8_t>(std::min(a * 2, 255));
        } else {
            out[i * 4 + 0] = out[i * 4 + 1] = out[i * 4 + 2] = 0;
            out[i * 4 + 3] = 255;
        }
    }
}

// Unswizzle PS2 PSMT8 CLUT order (CSM1 mode)
inline void unswizzlePSMT8CLUT(uint8_t* colors /* 256 * 4 */) {
    uint8_t temp[256 * 4];
    std::memcpy(temp, colors, 256 * 4);
    for (int i = 0; i < 256; i++) {
        int block = i & ~0x1f;
        int sub = i & 0x1f;
        int newSub;
        if (sub >= 8 && sub < 16)
            newSub = (sub - 8) | 0x10;
        else if (sub >= 16 && sub < 24)
            newSub = (sub - 16) | 0x08;
        else
            newSub = sub;
        int dst = block | newSub;
        std::memcpy(colors + dst * 4, temp + i * 4, 4);
    }
}

// Find CLUT at end of file (after pixel data, before .nto filename string)
inline const uint8_t* findCLUTAtEnd(const uint8_t* data, size_t size, int nto2Pos, uint32_t pixelEndOffset,
                                    uint32_t psm, size_t& clutSize) {
    size_t absPixelEnd = static_cast<size_t>(nto2Pos) + pixelEndOffset;
    if (absPixelEnd >= size) {
        clutSize = 0;
        return nullptr;
    }

    const uint8_t* remaining = data + absPixelEnd;
    size_t remSize = size - absPixelEnd;

    // Find .nto filename string near end
    int ntoStrPos = -1;
    for (int i = static_cast<int>(remSize) - 4; i >= 0; i--) {
        if (remaining[i] == '.' && remaining[i + 1] == 'n' && remaining[i + 2] == 't' && remaining[i + 3] == 'o') {
            ntoStrPos = i;
            break;
        }
    }

    if (ntoStrPos < 0) {
        clutSize = remSize;
        return remaining;
    }

    // Find null byte before filename
    int clutEnd = ntoStrPos;
    for (int i = ntoStrPos - 1; i >= 0; i--) {
        if (remaining[i] == 0) {
            clutEnd = i;
            break;
        }
    }

    size_t expected = (psm == ::kernel::gslm::PSMT4) ? 64 : 1024;
    if (static_cast<size_t>(clutEnd) < expected)
        clutEnd = ntoStrPos;

    clutSize = static_cast<size_t>(clutEnd);
    return remaining;
}

// Parse NTO2 texture data into RGBA pixels
inline ParsedTexture parseNTO2(const uint8_t* data, size_t size) {
    ParsedTexture result;

    int nto2Pos = findNTO2(data, size);
    if (nto2Pos < 0)
        return result;

    NTO2Info info;
    if (!parseNTO2Header(data, size, nto2Pos, info))
        return result;

    uint32_t w = info.width;
    uint32_t h = info.height;
    if (w == 0 || h == 0 || w > 2048 || h > 2048)
        return result;

    // Pixel data: from clutOffset to pixelOffset (both relative to NTO2 start)
    size_t pixelStart = static_cast<size_t>(nto2Pos) + info.clutOffset;
    size_t pixelEnd = static_cast<size_t>(nto2Pos) + info.pixelOffset;
    if (pixelStart >= size || pixelEnd > size || pixelEnd <= pixelStart)
        return result;

    const uint8_t* pixelData = data + pixelStart;
    size_t pixelSize = pixelEnd - pixelStart;

    // Find CLUT at end of file
    size_t clutSize = 0;
    const uint8_t* clutRaw = findCLUTAtEnd(data, size, nto2Pos, info.pixelOffset, info.psm, clutSize);

    result.rgba.resize(w * h * 4, 0);
    result.width = w;
    result.height = h;
    result.info = info;

    if (info.psm == ::kernel::gslm::PSMT4) {
        // PSMT4 — 4-bit indexed, 16 colors
        uint8_t colors[16 * 4];
        if (clutRaw && clutSize >= 64)
            decodeCLUT(clutRaw, clutSize, 16, colors);
        else
            for (int i = 0; i < 16; i++) {
                colors[i * 4 + 0] = colors[i * 4 + 1] = colors[i * 4 + 2] = static_cast<uint8_t>(i * 17);
                colors[i * 4 + 3] = 255;
            }

        for (uint32_t y = 0; y < h; y++) {
            for (uint32_t x = 0; x < w; x++) {
                uint32_t pixIdx = y * w + x;
                uint32_t byteIdx = pixIdx / 2;
                if (byteIdx < pixelSize) {
                    uint8_t byteVal = pixelData[byteIdx];
                    int colorIdx = (pixIdx % 2 == 0) ? (byteVal & 0x0f) : ((byteVal >> 4) & 0x0f);
                    uint32_t out = pixIdx * 4;
                    result.rgba[out + 0] = colors[colorIdx * 4 + 0];
                    result.rgba[out + 1] = colors[colorIdx * 4 + 1];
                    result.rgba[out + 2] = colors[colorIdx * 4 + 2];
                    result.rgba[out + 3] = colors[colorIdx * 4 + 3];
                }
            }
        }
    } else if (info.psm == ::kernel::gslm::PSMT8) {
        // PSMT8 — 8-bit indexed, 256 colors
        uint8_t colors[256 * 4];
        if (clutRaw && clutSize >= 1024) {
            decodeCLUT(clutRaw, clutSize, 256, colors);
            unswizzlePSMT8CLUT(colors);
        } else {
            for (int i = 0; i < 256; i++) {
                colors[i * 4 + 0] = colors[i * 4 + 1] = colors[i * 4 + 2] = static_cast<uint8_t>(i);
                colors[i * 4 + 3] = 255;
            }
        }

        for (uint32_t y = 0; y < h; y++) {
            for (uint32_t x = 0; x < w; x++) {
                uint32_t pixIdx = y * w + x;
                if (pixIdx < pixelSize) {
                    int colorIdx = pixelData[pixIdx];
                    uint32_t out = pixIdx * 4;
                    result.rgba[out + 0] = colors[colorIdx * 4 + 0];
                    result.rgba[out + 1] = colors[colorIdx * 4 + 1];
                    result.rgba[out + 2] = colors[colorIdx * 4 + 2];
                    result.rgba[out + 3] = colors[colorIdx * 4 + 3];
                }
            }
        }
    } else if (info.psm == 0x00) {
        // PSMCT32 — 32-bit RGBA direct
        uint32_t count = std::min(static_cast<uint32_t>(pixelSize / 4), w * h);
        for (uint32_t i = 0; i < count; i++) {
            result.rgba[i * 4 + 0] = pixelData[i * 4 + 0];
            result.rgba[i * 4 + 1] = pixelData[i * 4 + 1];
            result.rgba[i * 4 + 2] = pixelData[i * 4 + 2];
            result.rgba[i * 4 + 3] = static_cast<uint8_t>(std::min(pixelData[i * 4 + 3] * 2, 255));
        }
    } else {
        return result;  // unknown PSM
    }

    result.valid = true;
    return result;
}

}  // namespace manager
