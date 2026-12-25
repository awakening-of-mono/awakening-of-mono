#pragma once

#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>

namespace manager {
namespace gs_swizzle {

// ---- PCSX2 GSTables.cpp (verbatim) ----------------------------------------

// PSMT4: page 128x128 (8192 bytes), block 32x16, 8 blocks high x 4 wide.
inline const uint8_t blockTable4[8][4] = {
    {0, 2, 8, 10},    {1, 3, 9, 11},    {4, 6, 12, 14},   {5, 7, 13, 15},
    {16, 18, 24, 26}, {17, 19, 25, 27}, {20, 22, 28, 30}, {21, 23, 29, 31},
};

// Nibble index within a 32x16 PSMT4 block.
inline const uint16_t columnTable4[16][32] = {
    {0, 8,  32, 40, 64, 72, 96,  104, 2, 10, 34, 42, 66, 74, 98,  106,
     4, 12, 36, 44, 68, 76, 100, 108, 6, 14, 38, 46, 70, 78, 102, 110},
    {16, 24, 48, 56, 80, 88, 112, 120, 18, 26, 50, 58, 82, 90, 114, 122,
     20, 28, 52, 60, 84, 92, 116, 124, 22, 30, 54, 62, 86, 94, 118, 126},
    {65, 73, 97,  105, 1, 9,  33, 41, 67, 75, 99,  107, 3, 11, 35, 43,
     69, 77, 101, 109, 5, 13, 37, 45, 71, 79, 103, 111, 7, 15, 39, 47},
    {81, 89, 113, 121, 17, 25, 49, 57, 83, 91, 115, 123, 19, 27, 51, 59,
     85, 93, 117, 125, 21, 29, 53, 61, 87, 95, 119, 127, 23, 31, 55, 63},
    {192, 200, 224, 232, 128, 136, 160, 168, 194, 202, 226, 234, 130, 138, 162, 170,
     196, 204, 228, 236, 132, 140, 164, 172, 198, 206, 230, 238, 134, 142, 166, 174},
    {208, 216, 240, 248, 144, 152, 176, 184, 210, 218, 242, 250, 146, 154, 178, 186,
     212, 220, 244, 252, 148, 156, 180, 188, 214, 222, 246, 254, 150, 158, 182, 190},
    {129, 137, 161, 169, 193, 201, 225, 233, 131, 139, 163, 171, 195, 203, 227, 235,
     133, 141, 165, 173, 197, 205, 229, 237, 135, 143, 167, 175, 199, 207, 231, 239},
    {145, 153, 177, 185, 209, 217, 241, 249, 147, 155, 179, 187, 211, 219, 243, 251,
     149, 157, 181, 189, 213, 221, 245, 253, 151, 159, 183, 191, 215, 223, 247, 255},
    {256, 264, 288, 296, 320, 328, 352, 360, 258, 266, 290, 298, 322, 330, 354, 362,
     260, 268, 292, 300, 324, 332, 356, 364, 262, 270, 294, 302, 326, 334, 358, 366},
    {272, 280, 304, 312, 336, 344, 368, 376, 274, 282, 306, 314, 338, 346, 370, 378,
     276, 284, 308, 316, 340, 348, 372, 380, 278, 286, 310, 318, 342, 350, 374, 382},
    {321, 329, 353, 361, 257, 265, 289, 297, 323, 331, 355, 363, 259, 267, 291, 299,
     325, 333, 357, 365, 261, 269, 293, 301, 327, 335, 359, 367, 263, 271, 295, 303},
    {337, 345, 369, 377, 273, 281, 305, 313, 339, 347, 371, 379, 275, 283, 307, 315,
     341, 349, 373, 381, 277, 285, 309, 317, 343, 351, 375, 383, 279, 287, 311, 319},
    {448, 456, 480, 488, 384, 392, 416, 424, 450, 458, 482, 490, 386, 394, 418, 426,
     452, 460, 484, 492, 388, 396, 420, 428, 454, 462, 486, 494, 390, 398, 422, 430},
    {464, 472, 496, 504, 400, 408, 432, 440, 466, 474, 498, 506, 402, 410, 434, 442,
     468, 476, 500, 508, 404, 412, 436, 444, 470, 478, 502, 510, 406, 414, 438, 446},
    {385, 393, 417, 425, 449, 457, 481, 489, 387, 395, 419, 427, 451, 459, 483, 491,
     389, 397, 421, 429, 453, 461, 485, 493, 391, 399, 423, 431, 455, 463, 487, 495},
    {401, 409, 433, 441, 465, 473, 497, 505, 403, 411, 435, 443, 467, 475, 499, 507,
     405, 413, 437, 445, 469, 477, 501, 509, 407, 415, 439, 447, 471, 479, 503, 511},
};

// PSMT8: page 128x64 (8192 bytes), block 16x16, 4 blocks high x 8 wide.
inline const uint8_t blockTable8[4][8] = {
    {0, 1, 4, 5, 16, 17, 20, 21},
    {2, 3, 6, 7, 18, 19, 22, 23},
    {8, 9, 12, 13, 24, 25, 28, 29},
    {10, 11, 14, 15, 26, 27, 30, 31},
};

// Byte index within a 16x16 PSMT8 block.
inline const uint8_t columnTable8[16][16] = {
    {0, 4, 16, 20, 32, 36, 48, 52, 2, 6, 18, 22, 34, 38, 50, 54},
    {8, 12, 24, 28, 40, 44, 56, 60, 10, 14, 26, 30, 42, 46, 58, 62},
    {33, 37, 49, 53, 1, 5, 17, 21, 35, 39, 51, 55, 3, 7, 19, 23},
    {41, 45, 57, 61, 9, 13, 25, 29, 43, 47, 59, 63, 11, 15, 27, 31},
    {96, 100, 112, 116, 64, 68, 80, 84, 98, 102, 114, 118, 66, 70, 82, 86},
    {104, 108, 120, 124, 72, 76, 88, 92, 106, 110, 122, 126, 74, 78, 90, 94},
    {65, 69, 81, 85, 97, 101, 113, 117, 67, 71, 83, 87, 99, 103, 115, 119},
    {73, 77, 89, 93, 105, 109, 121, 125, 75, 79, 91, 95, 107, 111, 123, 127},
    {128, 132, 144, 148, 160, 164, 176, 180, 130, 134, 146, 150, 162, 166, 178, 182},
    {136, 140, 152, 156, 168, 172, 184, 188, 138, 142, 154, 158, 170, 174, 186, 190},
    {161, 165, 177, 181, 129, 133, 145, 149, 163, 167, 179, 183, 131, 135, 147, 151},
    {169, 173, 185, 189, 137, 141, 153, 157, 171, 175, 187, 191, 139, 143, 155, 159},
    {224, 228, 240, 244, 192, 196, 208, 212, 226, 230, 242, 246, 194, 198, 210, 214},
    {232, 236, 248, 252, 200, 204, 216, 220, 234, 238, 250, 254, 202, 206, 218, 222},
    {193, 197, 209, 213, 225, 229, 241, 245, 195, 199, 211, 215, 227, 231, 243, 247},
    {201, 205, 217, 221, 233, 237, 249, 253, 203, 207, 219, 223, 235, 239, 251, 255},
};

// PSMCT32: page 64x32 (2048 words), block 8x8, 4 blocks high x 8 wide.
inline const uint8_t blockTable32[4][8] = {
    {0, 1, 4, 5, 16, 17, 20, 21},
    {2, 3, 6, 7, 18, 19, 22, 23},
    {8, 9, 12, 13, 24, 25, 28, 29},
    {10, 11, 14, 15, 26, 27, 30, 31},
};

// Word index within an 8x8 PSMCT32 block.
inline const uint8_t columnTable32[8][8] = {
    {0, 1, 4, 5, 8, 9, 12, 13},       {2, 3, 6, 7, 10, 11, 14, 15},     {16, 17, 20, 21, 24, 25, 28, 29},
    {18, 19, 22, 23, 26, 27, 30, 31}, {32, 33, 36, 37, 40, 41, 44, 45}, {34, 35, 38, 39, 42, 43, 46, 47},
    {48, 49, 52, 53, 56, 57, 60, 61}, {50, 51, 54, 55, 58, 59, 62, 63},
};

// ---- pixel address composition (PCSX2 GSLocalMemory, bp = 0) ---------------

// PSMT4 NIBBLE address. bwPg = buffer width in pages (T4 page = 128 px wide).
inline uint32_t pixelAddress4(uint32_t x, uint32_t y, uint32_t bwPg) {
    uint32_t pageIndex = (y >> 7) * bwPg + (x >> 7);
    uint32_t inX = x & 127, inY = y & 127;
    uint32_t block = blockTable4[(inY >> 4) & 7][inX >> 5];
    uint32_t sub = columnTable4[inY & 15][inX & 31];
    return pageIndex * 16384u + block * 512u + sub;
}

// PSMT8 BYTE address. bwPg = buffer width in pages (T8 page = 128 px wide).
inline uint32_t pixelAddress8(uint32_t x, uint32_t y, uint32_t bwPg) {
    uint32_t pageIndex = (y >> 6) * bwPg + (x >> 7);
    uint32_t inX = x & 127, inY = y & 63;
    uint32_t block = blockTable8[(inY >> 4) & 3][inX >> 4];
    uint32_t sub = columnTable8[inY & 15][inX & 15];
    return pageIndex * 8192u + block * 256u + sub;
}

// PSMCT32 WORD address. bwPg = buffer width in pages (CT32 page = 64 px wide).
inline uint32_t pixelAddress32(uint32_t x, uint32_t y, uint32_t bwPg) {
    uint32_t pageIndex = (y >> 5) * bwPg + (x >> 6);
    uint32_t inX = x & 63, inY = y & 31;
    uint32_t block = blockTable32[(inY >> 3) & 3][inX >> 3];
    uint32_t sub = columnTable32[inY & 7][inX & 7];
    return pageIndex * 2048u + block * 64u + sub;
}

// ---- deswizzle: emulate the game's PSMCT32 upload, read back as T4/T8 ------

// Scatter the level's bytes into a VRAM image exactly as the game's PSMCT32
// transfer (rect rrw x rrh, DBW = rrw/64) would. Returns the VRAM byte image.
inline std::vector<uint8_t> uploadAsCT32(const uint8_t* src, size_t srcLen, uint32_t rrw) {
    size_t nwords = srcLen / 4;
    uint32_t dbwPg = std::max<uint32_t>(1, rrw / 64);
    // Size the VRAM buffer to whole CT32 page rows (covers partial-row rects).
    uint32_t rrh = static_cast<uint32_t>((nwords + rrw - 1) / rrw);
    uint32_t pageRows = (rrh + 31) / 32;
    std::vector<uint32_t> vram(static_cast<size_t>(pageRows) * dbwPg * 2048u, 0);
    for (size_t i = 0; i < nwords; i++) {
        uint32_t w;
        std::memcpy(&w, src + i * 4, 4);  // little-endian source words
        uint32_t addr = pixelAddress32(static_cast<uint32_t>(i % rrw), static_cast<uint32_t>(i / rrw), dbwPg);
        if (addr < vram.size())
            vram[addr] = w;
    }
    std::vector<uint8_t> bytes(vram.size() * 4);
    std::memcpy(bytes.data(), vram.data(), bytes.size());
    return bytes;
}

// Decode one SWIZZLED PSMT4 level (w x h, w >= 128) to per-pixel CLUT indices.
// Game upload: PSMCT32 rect (w/2) x (h/4), DBW = (w/2)/64  [0x4022a658].
inline void deswizzleT4Level(const uint8_t* src, size_t srcLen, uint32_t w, uint32_t h,
                             std::vector<uint8_t>& outIndices) {
    uint32_t rrw = w / 2;
    uint32_t bw4Pg = std::max<uint32_t>(1, w / 128);
    std::vector<uint8_t> vram = uploadAsCT32(src, srcLen, rrw);
    outIndices.assign(static_cast<size_t>(w) * h, 0);
    for (uint32_t y = 0; y < h; y++) {
        for (uint32_t x = 0; x < w; x++) {
            uint32_t a4 = pixelAddress4(x, y, bw4Pg);
            size_t bi = a4 >> 1;
            if (bi >= vram.size())
                continue;
            uint8_t b = vram[bi];
            // low nibble first (even nibble address = low nibble)
            outIndices[static_cast<size_t>(y) * w + x] =
                (a4 & 1) ? static_cast<uint8_t>((b >> 4) & 0xF) : static_cast<uint8_t>(b & 0xF);
        }
    }
}

// Decode one SWIZZLED PSMT8 level (w x h, w >= 128) to per-pixel CLUT indices.
// Game upload: PSMCT32 rect (w/2) x (h/2), DBW = (w/2)/64  [0x4022a580].
inline void deswizzleT8Level(const uint8_t* src, size_t srcLen, uint32_t w, uint32_t h,
                             std::vector<uint8_t>& outIndices) {
    uint32_t rrw = w / 2;
    uint32_t bw8Pg = std::max<uint32_t>(1, w / 128);
    std::vector<uint8_t> vram = uploadAsCT32(src, srcLen, rrw);
    outIndices.assign(static_cast<size_t>(w) * h, 0);
    for (uint32_t y = 0; y < h; y++) {
        for (uint32_t x = 0; x < w; x++) {
            uint32_t a8 = pixelAddress8(x, y, bw8Pg);
            if (a8 < vram.size())
                outIndices[static_cast<size_t>(y) * w + x] = vram[a8];
        }
    }
}

}  // namespace gs_swizzle
}  // namespace manager
