#pragma once

// Host equivalent of the PS2 IPU (0x10002000..0x10002030, FIFOs 0x10007000/0x10007010) and of the
// DMAC channels the sceMpeg/libipu code drives: 3 fromIPU, 4 toIPU, 8 fromSPR, 9 toSPR, plus D_STAT
// and D_ENABLER/W. The ported library issues the binary's register accesses through mmio*; nothing
// above this file decodes video. Behavioural reference: PCSX2 pcsx2/IPU (IPU.cpp, IPU_MultiISA.cpp,
// mpeg2_vlc.h, yuv2rgb.cpp, IPUdither.cpp; GPL-2.0+), whose VLC tables, IDCT and colour conversion
// are reproduced here.
//
// UNRECOVERABLE: the IPU's IDCT rounding, its YCbCr->RGB arithmetic and whether it applies MPEG-2
// mismatch control are not in any binary we hold. CHOICE: PCSX2's (libmpeg2 integer IDCT, no
// mismatch control, the 0x95/0xCC/-0x68/-0x32/0x102 coefficients); tie-breaker: the reference that
// plays every PS2 title's FMV.
//
// Timing is collapsed: a DMA transfer and an IPU command advance whenever the EE touches a register,
// as far as the data allows. A command that runs out of input restarts from its last checkpoint once
// D4 brings more; while it waits, IPU_BP/IPU_CTRL report an empty FIFO, which is what sends the
// library's wait loops (_sceMpegWaitIpuIdle) to the no-data callback.

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <vector>

#include "../memory/ps2_memory.h"  // SPR_HOST_BASE

// Game DMAC interrupt handlers (AddDmacHandler2), dispatched by PS2 code word: link/bridges.
extern "C" int32_t aomcc_dmacHandler(uint32_t ps2CodeWord, int32_t channel, uintptr_t arg);

namespace kernel {
namespace ipu {

using Qw = std::array<uint8_t, 16>;

// A DMA address as the DMAC sees it -> host pointer. Bit 31 (or a 0x70000000 address) selects the
// scratchpad. Host map: module images sit at 0x40000000 and the root arena at ARENA_BASE, which the
// game's `& 0x0FFFFFFF` physical form folds to [0, 0x400000) and [0x08000000, ...).
inline uint8_t* dmaPtr(uint32_t a) {
    if ((a & 0x80000000u) != 0 || (a & 0xF0000000u) == 0x70000000u)
        return reinterpret_cast<uint8_t*>(::kernel::ps2mem::SPR_HOST_BASE + (a & 0x3FF0u));
    const uint32_t p = a & 0x0FFFFFFFu;
    if (p < 0x00400000u)
        return reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(0x40000000u + p));
    if (::kernel::ps2mem::HOST_REBASE == 0 && p >= 0x08000000u)
        return reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(p | 0x30000000u));
    return reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(::kernel::ps2mem::fromMasked(p)));
}

// An EE address in the uncached (0x20000000) or uncached-accelerated (0x30000000) mirror of RAM: the
// same memory as its 0x0FFFFFFF-masked form.
inline uint8_t* eeMirrorPtr(uint32_t a) {
    return dmaPtr(a & 0x0FFFFFFFu);
}

inline bool traceOn() {
    static const bool on = std::getenv("AOM_IPU_TRACE") != nullptr;
    return on;
}

struct Stall {};  // thrown by the bit reader when the input runs dry; the command retries later

// ---------------------------------------------------------------------------------------------
// Tables (MPEG-2 Annex B as laid out by libmpeg2/PCSX2 mpeg2_vlc.h)
// ---------------------------------------------------------------------------------------------
enum : int {
    MB_INTRA = 1,
    MB_PATTERN = 2,
    MB_BACKWARD = 4,
    MB_FORWARD = 8,
    MB_QUANT = 16,
    DCT_INTERLACED = 32,
    MC_FRAME = 2 * 64,
};
struct Tab2 {
    uint8_t v, len;
};
struct STab2 {
    int8_t v;
    uint8_t len;
};
struct DctTab {
    uint8_t run, level, len;
};

inline constexpr Tab2 kMB_I[] = {{MB_INTRA | MB_QUANT, 2}, {MB_INTRA, 1}};
#define AOM_MC MB_FORWARD
#define AOM_CO MB_PATTERN
#define AOM_Q MB_QUANT
inline constexpr Tab2 kMB_P[] = {{MB_INTRA | AOM_Q, 6}, {AOM_CO | AOM_Q, 5},  {AOM_MC | AOM_CO | AOM_Q, 5},
                                 {MB_INTRA, 5},         {AOM_MC, 3},          {AOM_MC, 3},
                                 {AOM_MC, 3},           {AOM_MC, 3},          {AOM_CO, 2},
                                 {AOM_CO, 2},           {AOM_CO, 2},          {AOM_CO, 2},
                                 {AOM_CO, 2},           {AOM_CO, 2},          {AOM_CO, 2},
                                 {AOM_CO, 2},           {AOM_MC | AOM_CO, 1}, {AOM_MC | AOM_CO, 1},
                                 {AOM_MC | AOM_CO, 1},  {AOM_MC | AOM_CO, 1}, {AOM_MC | AOM_CO, 1},
                                 {AOM_MC | AOM_CO, 1},  {AOM_MC | AOM_CO, 1}, {AOM_MC | AOM_CO, 1},
                                 {AOM_MC | AOM_CO, 1},  {AOM_MC | AOM_CO, 1}, {AOM_MC | AOM_CO, 1},
                                 {AOM_MC | AOM_CO, 1},  {AOM_MC | AOM_CO, 1}, {AOM_MC | AOM_CO, 1},
                                 {AOM_MC | AOM_CO, 1},  {AOM_MC | AOM_CO, 1}};
#define AOM_F MB_FORWARD
#define AOM_B MB_BACKWARD
#define AOM_I (MB_FORWARD | MB_BACKWARD)
inline constexpr Tab2 kMB_B[] = {{0, 0},
                                 {MB_INTRA | AOM_Q, 6},
                                 {AOM_B | AOM_CO | AOM_Q, 6},
                                 {AOM_F | AOM_CO | AOM_Q, 6},
                                 {AOM_I | AOM_CO | AOM_Q, 5},
                                 {AOM_I | AOM_CO | AOM_Q, 5},
                                 {MB_INTRA, 5},
                                 {MB_INTRA, 5},
                                 {AOM_F, 4},
                                 {AOM_F, 4},
                                 {AOM_F, 4},
                                 {AOM_F, 4},
                                 {AOM_F | AOM_CO, 4},
                                 {AOM_F | AOM_CO, 4},
                                 {AOM_F | AOM_CO, 4},
                                 {AOM_F | AOM_CO, 4},
                                 {AOM_B, 3},
                                 {AOM_B, 3},
                                 {AOM_B, 3},
                                 {AOM_B, 3},
                                 {AOM_B, 3},
                                 {AOM_B, 3},
                                 {AOM_B, 3},
                                 {AOM_B, 3},
                                 {AOM_B | AOM_CO, 3},
                                 {AOM_B | AOM_CO, 3},
                                 {AOM_B | AOM_CO, 3},
                                 {AOM_B | AOM_CO, 3},
                                 {AOM_B | AOM_CO, 3},
                                 {AOM_B | AOM_CO, 3},
                                 {AOM_B | AOM_CO, 3},
                                 {AOM_B | AOM_CO, 3},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2},
                                 {AOM_I | AOM_CO, 2}};
#undef AOM_MC
#undef AOM_CO
#undef AOM_Q
#undef AOM_F
#undef AOM_B
#undef AOM_I

inline constexpr Tab2 kMV_4[] = {{3, 6}, {2, 4}, {1, 3}, {1, 3}, {0, 2}, {0, 2}, {0, 2}, {0, 2}};
inline constexpr Tab2 kMV_10[] = {
    {0, 10},  {0, 10},  {0, 10},  {0, 10},  {0, 10},  {0, 10},  {0, 10}, {0, 10}, {0, 10}, {0, 10}, {0, 10}, {0, 10},
    {15, 10}, {14, 10}, {13, 10}, {12, 10}, {11, 10}, {10, 10}, {9, 9},  {9, 9},  {8, 9},  {8, 9},  {7, 9},  {7, 9},
    {6, 7},   {6, 7},   {6, 7},   {6, 7},   {6, 7},   {6, 7},   {6, 7},  {6, 7},  {5, 7},  {5, 7},  {5, 7},  {5, 7},
    {5, 7},   {5, 7},   {5, 7},   {5, 7},   {4, 7},   {4, 7},   {4, 7},  {4, 7},  {4, 7},  {4, 7},  {4, 7},  {4, 7}};
inline constexpr STab2 kDMV_2[] = {{0, 1}, {0, 1}, {1, 2}, {-1, 2}};

inline constexpr Tab2 kCBP_7[] = {
    {0x22, 7}, {0x12, 7}, {0x0a, 7}, {0x06, 7}, {0x21, 7}, {0x11, 7}, {0x09, 7}, {0x05, 7}, {0x3f, 6}, {0x3f, 6},
    {0x03, 6}, {0x03, 6}, {0x24, 6}, {0x24, 6}, {0x18, 6}, {0x18, 6}, {0x3e, 5}, {0x3e, 5}, {0x3e, 5}, {0x3e, 5},
    {0x02, 5}, {0x02, 5}, {0x02, 5}, {0x02, 5}, {0x3d, 5}, {0x3d, 5}, {0x3d, 5}, {0x3d, 5}, {0x01, 5}, {0x01, 5},
    {0x01, 5}, {0x01, 5}, {0x38, 5}, {0x38, 5}, {0x38, 5}, {0x38, 5}, {0x34, 5}, {0x34, 5}, {0x34, 5}, {0x34, 5},
    {0x2c, 5}, {0x2c, 5}, {0x2c, 5}, {0x2c, 5}, {0x1c, 5}, {0x1c, 5}, {0x1c, 5}, {0x1c, 5}, {0x28, 5}, {0x28, 5},
    {0x28, 5}, {0x28, 5}, {0x14, 5}, {0x14, 5}, {0x14, 5}, {0x14, 5}, {0x30, 5}, {0x30, 5}, {0x30, 5}, {0x30, 5},
    {0x0c, 5}, {0x0c, 5}, {0x0c, 5}, {0x0c, 5}, {0x20, 4}, {0x20, 4}, {0x20, 4}, {0x20, 4}, {0x20, 4}, {0x20, 4},
    {0x20, 4}, {0x20, 4}, {0x10, 4}, {0x10, 4}, {0x10, 4}, {0x10, 4}, {0x10, 4}, {0x10, 4}, {0x10, 4}, {0x10, 4},
    {0x08, 4}, {0x08, 4}, {0x08, 4}, {0x08, 4}, {0x08, 4}, {0x08, 4}, {0x08, 4}, {0x08, 4}, {0x04, 4}, {0x04, 4},
    {0x04, 4}, {0x04, 4}, {0x04, 4}, {0x04, 4}, {0x04, 4}, {0x04, 4}, {0x3c, 3}, {0x3c, 3}, {0x3c, 3}, {0x3c, 3},
    {0x3c, 3}, {0x3c, 3}, {0x3c, 3}, {0x3c, 3}, {0x3c, 3}, {0x3c, 3}, {0x3c, 3}, {0x3c, 3}, {0x3c, 3}, {0x3c, 3},
    {0x3c, 3}, {0x3c, 3}};
inline constexpr Tab2 kCBP_9[] = {
    {0, 0},    {0x00, 9}, {0x27, 9}, {0x1b, 9}, {0x3b, 9}, {0x37, 9}, {0x2f, 9}, {0x1f, 9}, {0x3a, 8}, {0x3a, 8},
    {0x36, 8}, {0x36, 8}, {0x2e, 8}, {0x2e, 8}, {0x1e, 8}, {0x1e, 8}, {0x39, 8}, {0x39, 8}, {0x35, 8}, {0x35, 8},
    {0x2d, 8}, {0x2d, 8}, {0x1d, 8}, {0x1d, 8}, {0x26, 8}, {0x26, 8}, {0x1a, 8}, {0x1a, 8}, {0x25, 8}, {0x25, 8},
    {0x19, 8}, {0x19, 8}, {0x2b, 8}, {0x2b, 8}, {0x17, 8}, {0x17, 8}, {0x33, 8}, {0x33, 8}, {0x0f, 8}, {0x0f, 8},
    {0x2a, 8}, {0x2a, 8}, {0x16, 8}, {0x16, 8}, {0x32, 8}, {0x32, 8}, {0x0e, 8}, {0x0e, 8}, {0x29, 8}, {0x29, 8},
    {0x15, 8}, {0x15, 8}, {0x31, 8}, {0x31, 8}, {0x0d, 8}, {0x0d, 8}, {0x23, 8}, {0x23, 8}, {0x13, 8}, {0x13, 8},
    {0x0b, 8}, {0x0b, 8}, {0x07, 8}, {0x07, 8}};

inline constexpr Tab2 kMBA5[] = {{6, 5}, {5, 5}, {4, 4}, {4, 4}, {3, 4}, {3, 4}, {2, 3}, {2, 3}, {2, 3}, {2, 3},
                                 {1, 3}, {1, 3}, {1, 3}, {1, 3}, {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1},
                                 {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}};
inline constexpr Tab2 kMBA11[] = {
    {32, 11}, {31, 11}, {30, 11}, {29, 11}, {28, 11}, {27, 11}, {26, 11}, {25, 11}, {24, 11}, {23, 11}, {22, 11},
    {21, 11}, {20, 10}, {20, 10}, {19, 10}, {19, 10}, {18, 10}, {18, 10}, {17, 10}, {17, 10}, {16, 10}, {16, 10},
    {15, 10}, {15, 10}, {14, 8},  {14, 8},  {14, 8},  {14, 8},  {14, 8},  {14, 8},  {14, 8},  {14, 8},  {13, 8},
    {13, 8},  {13, 8},  {13, 8},  {13, 8},  {13, 8},  {13, 8},  {13, 8},  {12, 8},  {12, 8},  {12, 8},  {12, 8},
    {12, 8},  {12, 8},  {12, 8},  {12, 8},  {11, 8},  {11, 8},  {11, 8},  {11, 8},  {11, 8},  {11, 8},  {11, 8},
    {11, 8},  {10, 8},  {10, 8},  {10, 8},  {10, 8},  {10, 8},  {10, 8},  {10, 8},  {10, 8},  {9, 8},   {9, 8},
    {9, 8},   {9, 8},   {9, 8},   {9, 8},   {9, 8},   {9, 8},   {8, 7},   {8, 7},   {8, 7},   {8, 7},   {8, 7},
    {8, 7},   {8, 7},   {8, 7},   {8, 7},   {8, 7},   {8, 7},   {8, 7},   {8, 7},   {8, 7},   {8, 7},   {8, 7},
    {7, 7},   {7, 7},   {7, 7},   {7, 7},   {7, 7},   {7, 7},   {7, 7},   {7, 7},   {7, 7},   {7, 7},   {7, 7},
    {7, 7},   {7, 7},   {7, 7},   {7, 7},   {7, 7}};

inline constexpr Tab2 kDCLum0[] = {{1, 2}, {1, 2}, {1, 2}, {1, 2}, {1, 2}, {1, 2}, {1, 2}, {1, 2},
                                   {2, 2}, {2, 2}, {2, 2}, {2, 2}, {2, 2}, {2, 2}, {2, 2}, {2, 2},
                                   {0, 3}, {0, 3}, {0, 3}, {0, 3}, {3, 3}, {3, 3}, {3, 3}, {3, 3},
                                   {4, 3}, {4, 3}, {4, 3}, {4, 3}, {5, 4}, {5, 4}, {6, 5}, {0, 0}};
inline constexpr Tab2 kDCLum1[] = {{7, 6}, {7, 6}, {7, 6}, {7, 6}, {7, 6}, {7, 6}, {7, 6},  {7, 6},
                                   {8, 7}, {8, 7}, {8, 7}, {8, 7}, {9, 8}, {9, 8}, {10, 9}, {11, 9}};
inline constexpr Tab2 kDCChr0[] = {{0, 2}, {0, 2}, {0, 2}, {0, 2}, {0, 2}, {0, 2}, {0, 2}, {0, 2},
                                   {1, 2}, {1, 2}, {1, 2}, {1, 2}, {1, 2}, {1, 2}, {1, 2}, {1, 2},
                                   {2, 2}, {2, 2}, {2, 2}, {2, 2}, {2, 2}, {2, 2}, {2, 2}, {2, 2},
                                   {3, 3}, {3, 3}, {3, 3}, {3, 3}, {4, 4}, {4, 4}, {5, 5}, {0, 0}};
inline constexpr Tab2 kDCChr1[] = {{6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6},   {6, 6},
                                   {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6},   {6, 6},
                                   {7, 7}, {7, 7}, {7, 7}, {7, 7}, {7, 7}, {7, 7}, {7, 7},   {7, 7},
                                   {8, 8}, {8, 8}, {8, 8}, {8, 8}, {9, 9}, {9, 9}, {10, 10}, {11, 10}};

// DCT coefficient tables; run 64 = end of block, run 65 = escape.
inline constexpr DctTab kDctFirst[] = {{0, 2, 4}, {2, 1, 4}, {1, 1, 3}, {1, 1, 3}, {0, 1, 1}, {0, 1, 1},
                                       {0, 1, 1}, {0, 1, 1}, {0, 1, 1}, {0, 1, 1}, {0, 1, 1}, {0, 1, 1}};
inline constexpr DctTab kDctNext[] = {{0, 2, 4},  {2, 1, 4},  {1, 1, 3}, {1, 1, 3}, {64, 0, 2}, {64, 0, 2},
                                      {64, 0, 2}, {64, 0, 2}, {0, 1, 2}, {0, 1, 2}, {0, 1, 2},  {0, 1, 2}};
inline constexpr DctTab kDctTab0[] = {
    {65, 0, 6}, {65, 0, 6}, {65, 0, 6}, {65, 0, 6}, {2, 2, 7}, {2, 2, 7},  {9, 1, 7}, {9, 1, 7}, {0, 4, 7},  {0, 4, 7},
    {8, 1, 7},  {8, 1, 7},  {7, 1, 6},  {7, 1, 6},  {7, 1, 6}, {7, 1, 6},  {6, 1, 6}, {6, 1, 6}, {6, 1, 6},  {6, 1, 6},
    {1, 2, 6},  {1, 2, 6},  {1, 2, 6},  {1, 2, 6},  {5, 1, 6}, {5, 1, 6},  {5, 1, 6}, {5, 1, 6}, {13, 1, 8}, {0, 6, 8},
    {12, 1, 8}, {11, 1, 8}, {3, 2, 8},  {1, 3, 8},  {0, 5, 8}, {10, 1, 8}, {0, 3, 5}, {0, 3, 5}, {0, 3, 5},  {0, 3, 5},
    {0, 3, 5},  {0, 3, 5},  {0, 3, 5},  {0, 3, 5},  {4, 1, 5}, {4, 1, 5},  {4, 1, 5}, {4, 1, 5}, {4, 1, 5},  {4, 1, 5},
    {4, 1, 5},  {4, 1, 5},  {3, 1, 5},  {3, 1, 5},  {3, 1, 5}, {3, 1, 5},  {3, 1, 5}, {3, 1, 5}, {3, 1, 5},  {3, 1, 5}};
inline const std::array<DctTab, 252>& dctTab0a() {
    static const std::array<DctTab, 252> t = [] {
        std::array<DctTab, 252> a{};
        const DctTab head[] = {
            {65, 0, 6}, {65, 0, 6}, {65, 0, 6}, {65, 0, 6}, {7, 1, 7},  {7, 1, 7},  {8, 1, 7},  {8, 1, 7}, {6, 1, 7},
            {6, 1, 7},  {2, 2, 7},  {2, 2, 7},  {0, 7, 6},  {0, 7, 6},  {0, 7, 6},  {0, 7, 6},  {0, 6, 6}, {0, 6, 6},
            {0, 6, 6},  {0, 6, 6},  {4, 1, 6},  {4, 1, 6},  {4, 1, 6},  {4, 1, 6},  {5, 1, 6},  {5, 1, 6}, {5, 1, 6},
            {5, 1, 6},  {1, 5, 8},  {11, 1, 8}, {0, 11, 8}, {0, 10, 8}, {13, 1, 8}, {12, 1, 8}, {3, 2, 8}, {1, 4, 8}};
        int n = 0;
        for (const DctTab& d : head)
            a[n++] = d;
        auto rep = [&](DctTab d, int count) {
            for (int i = 0; i < count; ++i)
                a[n++] = d;
        };
        rep({2, 1, 5}, 8);
        rep({1, 2, 5}, 8);
        rep({3, 1, 5}, 8);
        rep({1, 1, 3}, 32);
        rep({64, 0, 4}, 16);
        rep({0, 3, 4}, 16);
        rep({0, 1, 2}, 64);
        rep({0, 2, 3}, 32);
        rep({0, 4, 5}, 8);
        rep({0, 5, 5}, 8);
        const DctTab tail[] = {{9, 1, 7}, {9, 1, 7}, {1, 3, 7},  {1, 3, 7}, {10, 1, 7}, {10, 1, 7},
                               {0, 8, 7}, {0, 8, 7}, {0, 9, 7},  {0, 9, 7}, {0, 12, 8}, {0, 13, 8},
                               {2, 3, 8}, {4, 2, 8}, {0, 14, 8}, {0, 15, 8}};
        for (const DctTab& d : tail)
            a[n++] = d;
        if (n != 252)
            std::abort();
        return a;
    }();
    return t;
}
inline constexpr DctTab kDctTab1[] = {{16, 1, 10}, {5, 2, 10},  {0, 7, 10},  {2, 3, 10},
                                      {1, 4, 10},  {15, 1, 10}, {14, 1, 10}, {4, 2, 10}};
inline constexpr DctTab kDctTab1a[] = {{5, 2, 9},  {5, 2, 9},   {14, 1, 9}, {14, 1, 9},
                                       {2, 4, 10}, {16, 1, 10}, {15, 1, 9}, {15, 1, 9}};
inline constexpr DctTab kDctTab2[] = {{0, 11, 12}, {8, 2, 12},  {4, 3, 12}, {0, 10, 12}, {2, 4, 12},  {7, 2, 12},
                                      {21, 1, 12}, {20, 1, 12}, {0, 9, 12}, {19, 1, 12}, {18, 1, 12}, {1, 5, 12},
                                      {3, 3, 12},  {0, 8, 12},  {6, 2, 12}, {17, 1, 12}};
inline constexpr DctTab kDctTab3[] = {{10, 2, 13}, {9, 2, 13},  {5, 3, 13},  {3, 4, 13},  {2, 5, 13},  {1, 7, 13},
                                      {1, 6, 13},  {0, 15, 13}, {0, 14, 13}, {0, 13, 13}, {0, 12, 13}, {26, 1, 13},
                                      {25, 1, 13}, {24, 1, 13}, {23, 1, 13}, {22, 1, 13}};
inline constexpr DctTab kDctTab4[] = {{0, 31, 14}, {0, 30, 14}, {0, 29, 14}, {0, 28, 14}, {0, 27, 14}, {0, 26, 14},
                                      {0, 25, 14}, {0, 24, 14}, {0, 23, 14}, {0, 22, 14}, {0, 21, 14}, {0, 20, 14},
                                      {0, 19, 14}, {0, 18, 14}, {0, 17, 14}, {0, 16, 14}};
inline constexpr DctTab kDctTab5[] = {{0, 40, 15}, {0, 39, 15}, {0, 38, 15}, {0, 37, 15}, {0, 36, 15}, {0, 35, 15},
                                      {0, 34, 15}, {0, 33, 15}, {0, 32, 15}, {1, 14, 15}, {1, 13, 15}, {1, 12, 15},
                                      {1, 11, 15}, {1, 10, 15}, {1, 9, 15},  {1, 8, 15}};
inline constexpr DctTab kDctTab6[] = {{1, 18, 16}, {1, 17, 16}, {1, 16, 16}, {1, 15, 16}, {6, 3, 16},  {16, 2, 16},
                                      {15, 2, 16}, {14, 2, 16}, {13, 2, 16}, {12, 2, 16}, {11, 2, 16}, {31, 1, 16},
                                      {30, 1, 16}, {29, 1, 16}, {28, 1, 16}, {27, 1, 16}};

inline constexpr int kNonLinearQScale[32] = {0,  1,  2,  3,  4,  5,  6,  7,  8,  10, 12, 14, 16, 18, 20,  22,
                                             24, 28, 32, 36, 40, 44, 48, 52, 56, 64, 72, 80, 88, 96, 104, 112};

// Zig-zag and alternate scans, permuted for the row/column IDCT below (libmpeg2's C IDCT order).
struct Scans {
    uint8_t norm[64], alt[64];
};
inline const Scans& scans() {
    static const Scans s = [] {
        static const uint8_t zz[64] = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,
                                       12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
                                       35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
                                       58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
        static const uint8_t al[64] = {0,  8,  16, 24, 1, 9,  2,  10, 17, 25, 32, 40, 48, 56, 57, 49,
                                       41, 33, 26, 18, 3, 11, 4,  12, 19, 27, 34, 42, 50, 58, 35, 43,
                                       51, 59, 20, 28, 5, 13, 6,  14, 21, 29, 36, 44, 52, 60, 37, 45,
                                       53, 61, 22, 30, 7, 15, 23, 31, 38, 46, 54, 62, 39, 47, 55, 63};
        Scans r{};
        for (int i = 0; i < 64; ++i) {
            r.norm[i] = static_cast<uint8_t>(((zz[i] & 0x36) >> 1) | ((zz[i] & 0x09) << 2));
            r.alt[i] = static_cast<uint8_t>(((al[i] & 0x36) >> 1) | ((al[i] & 0x09) << 2));
        }
        return r;
    }();
    return s;
}

inline void idctBlock(int16_t* block) {
    constexpr int W1 = 2841, W2 = 2676, W3 = 2408, W5 = 1609, W6 = 1108, W7 = 565;
    auto bf = [](int& t0, int& t1, int w0, int w1, int d0, int d1) {
        const int tmp = w0 * (d0 + d1);
        t0 = tmp + (w1 - w0) * d1;
        t1 = tmp - (w1 + w0) * d0;
    };
    for (int i = 0; i < 8; i++) {
        int16_t* const r = block + 8 * i;
        if (!(r[1] | r[2] | r[3] | r[4] | r[5] | r[6] | r[7])) {
            const int16_t v = static_cast<int16_t>(static_cast<uint16_t>(r[0] << 3));
            for (int k = 0; k < 8; ++k)
                r[k] = v;
            continue;
        }
        int a0, a1, a2, a3, b0, b1, b2, b3;
        {
            const int d0 = (r[0] * 2048) + 128, d1 = r[1], d2 = r[2] * 2048, d3 = r[3];
            const int t0 = d0 + d2, t1 = d0 - d2;
            int t2, t3;
            bf(t2, t3, W6, W2, d3, d1);
            a0 = t0 + t2;
            a1 = t1 + t3;
            a2 = t1 - t3;
            a3 = t0 - t2;
        }
        {
            int t0, t1, t2, t3;
            bf(t0, t1, W7, W1, r[7], r[4]);
            bf(t2, t3, W3, W5, r[5], r[6]);
            b0 = t0 + t2;
            b3 = t1 + t3;
            t0 -= t2;
            t1 -= t3;
            b1 = ((t0 + t1) * 181) >> 8;
            b2 = ((t0 - t1) * 181) >> 8;
        }
        r[0] = static_cast<int16_t>((a0 + b0) >> 8);
        r[1] = static_cast<int16_t>((a1 + b1) >> 8);
        r[2] = static_cast<int16_t>((a2 + b2) >> 8);
        r[3] = static_cast<int16_t>((a3 + b3) >> 8);
        r[4] = static_cast<int16_t>((a3 - b3) >> 8);
        r[5] = static_cast<int16_t>((a2 - b2) >> 8);
        r[6] = static_cast<int16_t>((a1 - b1) >> 8);
        r[7] = static_cast<int16_t>((a0 - b0) >> 8);
    }
    for (int i = 0; i < 8; i++) {
        int16_t* const c = block + i;
        int a0, a1, a2, a3, b0, b1, b2, b3;
        {
            const int d0 = (c[0] * 2048) + 65536, d1 = c[8], d2 = c[16] * 2048, d3 = c[24];
            const int t0 = d0 + d2, t1 = d0 - d2;
            int t2, t3;
            bf(t2, t3, W6, W2, d3, d1);
            a0 = t0 + t2;
            a1 = t1 + t3;
            a2 = t1 - t3;
            a3 = t0 - t2;
        }
        {
            int t0, t1, t2, t3;
            bf(t0, t1, W7, W1, c[56], c[32]);
            bf(t2, t3, W3, W5, c[40], c[48]);
            b0 = t0 + t2;
            b3 = t1 + t3;
            t0 = (t0 - t2) >> 8;
            t1 = (t1 - t3) >> 8;
            b1 = (t0 + t1) * 181;
            b2 = (t0 - t1) * 181;
        }
        c[0] = static_cast<int16_t>((a0 + b0) >> 17);
        c[8] = static_cast<int16_t>((a1 + b1) >> 17);
        c[16] = static_cast<int16_t>((a2 + b2) >> 17);
        c[24] = static_cast<int16_t>((a3 + b3) >> 17);
        c[32] = static_cast<int16_t>((a3 - b3) >> 17);
        c[40] = static_cast<int16_t>((a2 - b2) >> 17);
        c[48] = static_cast<int16_t>((a1 - b1) >> 17);
        c[56] = static_cast<int16_t>((a0 - b0) >> 17);
    }
}

// ---------------------------------------------------------------------------------------------
// DMAC
// ---------------------------------------------------------------------------------------------
struct Chan {
    uint32_t chcr = 0, madr = 0, qwc = 0, tadr = 0, asr0 = 0, asr1 = 0, sadr = 0;
    bool tagEnd = false;
};

struct State {
    // DMAC
    Chan ch[10];
    uint32_t dStat = 0, dCtrl = 0, dPcr = 0, dSqwc = 0, dRbsr = 0, dRbor = 0, dStadr = 0, dEnable = 0;
    struct Handler {
        int32_t channel, id;
        uint32_t code;
        uintptr_t arg;
    };
    std::vector<Handler> handlers;
    int32_t nextHandlerId = 1;
    bool intEnabled = true;
    bool inHandler = false;

    // IPU input: qwords pulled from D4 or written to IPUin, not yet fully consumed. bp counts
    // bits from the front qword (it may run past the end after a forward skip).
    struct InQueue {  // qwords, contiguous so the bit reader loads 8 bytes at once
        std::vector<uint8_t> b = std::vector<uint8_t>(8192);
        size_t h = 0, t = 0;
        size_t size() const { return (t - h) >> 4; }
        bool empty() const { return t == h; }
        void clear() { h = t = 0; }
        void pop_front() {
            h += 16;
            if (h == t)
                h = t = 0;
        }
        void push_back(const Qw& q) {
            if (t + 16 > b.size()) {
                if (h != 0) {
                    std::memmove(b.data(), b.data() + h, t - h);
                    t -= h;
                    h = 0;
                }
                if (t + 16 > b.size())
                    b.resize(b.size() * 2);
            }
            std::memcpy(b.data() + t, q.data(), 16);
            t += 16;
        }
        const uint8_t* data() const { return b.data() + h; }
    } inq;
    uint32_t bp = 0;
    std::deque<Qw> outq;

    // registers
    uint32_t cmdWord = 0xFFFFFFFFu;  // last command written
    uint32_t cmdData = 0;
    bool cmdDataBusy = false;
    uint32_t top = 0;
    bool topBusy = false;
    uint32_t ctrl = 0;  // IDP/AS/IVF/QST/MP1/PCT as written, ECD/SCD/CBP as produced
    bool busy = false;

    // command progress: phase and the bit position it restarts from
    int phase = 0;
    uint32_t phaseBp = 0;
    bool stalled = false;
    uint32_t mbIndex = 0;

    // decoder state
    uint8_t iq[64] = {}, niq[64] = {};
    uint16_t vqclut[16] = {};
    uint16_t th0 = 0, th1 = 0;
    int dcPred[3] = {128, 128, 128};
    int dcPredAtStart[3] = {128, 128, 128};  // a restarted BDEC re-adds its DC differentials from here
    size_t inqAtStall = 0;
    int16_t block[64] = {};
    uint8_t mb8[384] = {};
    int16_t mb16[384] = {};

    bool pumping = false, pumpAgain = false;
};
inline State& st() {
    static State s;
    return s;
}

enum : int { CH_FROM_IPU = 3, CH_TO_IPU = 4, CH_FROM_SPR = 8, CH_TO_SPR = 9 };

// DMAC channel register blocks (Dn_CHCR addresses) and the register offsets inside one.
enum : uint32_t {
    D0_VIF0 = 0x10008000u,
    D1_VIF1 = 0x10009000u,
    D2_GIF = 0x1000A000u,
    D3_FROM_IPU = 0x1000B000u,
    D4_TO_IPU = 0x1000B400u,
    D5_SIF0 = 0x1000C000u,
    D6_SIF1 = 0x1000C400u,
    D7_SIF2 = 0x1000C800u,
    D8_FROM_SPR = 0x1000D000u,
    D9_TO_SPR = 0x1000D400u,
};
enum : uint32_t {
    DN_CHCR = 0x00,
    DN_MADR = 0x10,
    DN_QWC = 0x20,
    DN_TADR = 0x30,
    DN_ASR0 = 0x40,
    DN_ASR1 = 0x50,
    DN_SADR = 0x80
};

// IPU registers (offsets from 0x10002000) and the IPU_CMD command codes (bits 28-31).
enum : uint32_t { IPU_CMD = 0x00, IPU_CTRL = 0x10, IPU_BP = 0x20, IPU_TOP = 0x30 };
enum : uint32_t {
    CMD_BCLR = 0,
    CMD_IDEC = 1,
    CMD_BDEC = 2,
    CMD_VDEC = 3,
    CMD_FDEC = 4,
    CMD_SETIQ = 5,
    CMD_SETVQ = 6,
    CMD_CSC = 7,
    CMD_PACK = 8,
    CMD_SETTH = 9,
};
// VDEC TBL (bits 26-27): which VLC table the command decodes.
enum : uint32_t { VDEC_MBAI = 0, VDEC_MBTYPE = 1, VDEC_MOTIONCODE = 2, VDEC_DMVECTOR = 3 };

inline int chanIndex(uint32_t base) {
    switch (base) {
    case D0_VIF0:
        return 0;
    case D1_VIF1:
        return 1;
    case D2_GIF:
        return 2;
    case D3_FROM_IPU:
        return 3;
    case D4_TO_IPU:
        return 4;
    case D5_SIF0:
        return 5;
    case D6_SIF1:
        return 6;
    case D7_SIF2:
        return 7;
    case D8_FROM_SPR:
        return 8;
    case D9_TO_SPR:
        return 9;
    default:
        return -1;
    }
}

inline bool dmaSuspended() {
    return (st().dEnable & 0x10000u) != 0;
}

inline void dmaComplete(int c) {
    State& s = st();
    s.ch[c].chcr &= ~0x100u;
    s.dStat |= 1u << c;
    if (traceOn())
        std::fprintf(stderr, "[ipu] D%d done madr=%08x\n", c, s.ch[c].madr);
}

// Reads the source-chain tag at TADR into MADR/QWC/TADR; tagEnd marks the last block of the chain.
inline void dmaReadTag(Chan& c) {
    const uint8_t* const p = dmaPtr(c.tadr);
    uint64_t tag;
    std::memcpy(&tag, p, 8);
    const uint32_t id = static_cast<uint32_t>(tag >> 28) & 7u;
    const uint32_t addr = static_cast<uint32_t>(tag >> 32) & 0xFFFFFFF0u;
    c.qwc = static_cast<uint32_t>(tag) & 0xFFFFu;
    c.chcr = (c.chcr & 0xFFFFu) | (static_cast<uint32_t>(tag) & 0xFFFF0000u);
    c.tagEnd = false;
    switch (id) {
    case 0:  // refe
        c.madr = addr;
        c.tadr += 16;
        c.tagEnd = true;
        break;
    case 1:  // cnt
        c.madr = c.tadr + 16;
        c.tadr = c.madr + c.qwc * 16;
        break;
    case 2:  // next
        c.madr = c.tadr + 16;
        c.tadr = addr;
        break;
    case 3:  // ref
    case 4:  // refs
        c.madr = addr;
        c.tadr += 16;
        break;
    case 5:  // call
        c.madr = c.tadr + 16;
        if (((c.chcr >> 4) & 3) == 0)
            c.asr0 = c.madr + c.qwc * 16;
        else
            c.asr1 = c.madr + c.qwc * 16;
        c.chcr = (c.chcr & ~0x30u) | ((((c.chcr >> 4) & 3) + 1) << 4);
        c.tadr = addr;
        break;
    case 6: {  // ret
        c.madr = c.tadr + 16;
        const uint32_t asp = (c.chcr >> 4) & 3;
        if (asp == 0) {
            c.tagEnd = true;
        } else {
            c.tadr = asp == 2 ? c.asr1 : c.asr0;
            c.chcr = (c.chcr & ~0x30u) | ((asp - 1) << 4);
        }
        break;
    }
    default:  // end
        c.madr = c.tadr + 16;
        c.tagEnd = true;
        break;
    }
    if ((c.chcr & 0x40u) != 0 && traceOn())
        std::fprintf(stderr, "[ipu] D tag transfer (TTE) not modelled\n");
}

// One qword out of a source channel (normal or chain); false when it has nothing (idle or done).
inline bool dmaSrcPull(int ci, Qw& q) {
    State& s = st();
    Chan& c = s.ch[ci];
    if ((c.chcr & 0x100u) == 0 || dmaSuspended())
        return false;
    const bool chain = ((c.chcr >> 2) & 3) == 1;
    for (int guard = 0; guard < 4096; ++guard) {
        if (c.qwc > 0) {
            std::memcpy(q.data(), dmaPtr(c.madr), 16);
            c.madr += 16;
            --c.qwc;
            if (c.qwc == 0 && (!chain || c.tagEnd))
                dmaComplete(ci);
            return true;
        }
        if (!chain || c.tagEnd) {
            dmaComplete(ci);
            return false;
        }
        dmaReadTag(c);
    }
    std::fprintf(stderr, "[ipu] D%d chain of empty tags at %08x\n", ci, c.tadr);
    dmaComplete(ci);
    return false;
}

inline bool dmaDstPush(int ci, const Qw& q) {
    State& s = st();
    Chan& c = s.ch[ci];
    if ((c.chcr & 0x100u) == 0 || dmaSuspended() || c.qwc == 0)
        return false;
    std::memcpy(dmaPtr(c.madr), q.data(), 16);
    c.madr += 16;
    if (--c.qwc == 0)
        dmaComplete(ci);
    return true;
}

// toSPR / fromSPR run to completion when started.
inline void dmaRunSpr(int ci) {
    State& s = st();
    Chan& c = s.ch[ci];
    uint8_t* const spr = reinterpret_cast<uint8_t*>(::kernel::ps2mem::SPR_HOST_BASE);
    if (ci == CH_TO_SPR) {
        Qw q;
        while (dmaSrcPull(ci, q)) {
            std::memcpy(spr + (c.sadr & 0x3FF0u), q.data(), 16);
            c.sadr = (c.sadr + 16) & 0x3FF0u;
        }
        if ((c.chcr & 0x100u) != 0)
            dmaComplete(ci);
        return;
    }
    if (((c.chcr >> 2) & 3) != 0)
        std::fprintf(stderr, "[ipu] fromSPR chain mode not modelled (chcr=%08x)\n", c.chcr);
    while (c.qwc > 0) {
        std::memcpy(dmaPtr(c.madr), spr + (c.sadr & 0x3FF0u), 16);
        c.madr += 16;
        c.sadr = (c.sadr + 16) & 0x3FF0u;
        --c.qwc;
    }
    dmaComplete(ci);
}

// ---------------------------------------------------------------------------------------------
// IPU bit reader
// ---------------------------------------------------------------------------------------------
inline uint8_t inByte(uint32_t k) {
    return st().inq.data()[k];
}
inline void ensure(uint32_t bits) {
    State& s = st();
    while (s.inq.size() * 128u < s.bp + bits) {
        Qw q;
        if (!dmaSrcPull(CH_TO_IPU, q))
            throw Stall{};
        s.inq.push_back(q);
    }
}
inline uint32_t ubits(uint32_t n) {  // 1..32
    ensure(n);
    const State& s = st();
    const uint32_t byte = s.bp >> 3;
    uint64_t w = 0;
    const uint32_t have = static_cast<uint32_t>(s.inq.size()) * 16u;
    if (byte + 8 <= have) {
        std::memcpy(&w, s.inq.data() + byte, 8);
#if defined(_MSC_VER)
        w = _byteswap_uint64(w);
#else
        w = __builtin_bswap64(w);
#endif
    } else {
        for (uint32_t i = 0; i < 8; ++i)
            w = (w << 8) | (byte + i < have ? inByte(byte + i) : 0u);
    }
    w <<= (s.bp & 7);
    return static_cast<uint32_t>(w >> (64 - n));
}
inline int32_t sbits(uint32_t n) {
    const uint32_t u = ubits(n);
    return static_cast<int32_t>(u << (32 - n)) >> (32 - n);
}
inline void dumpBits(uint32_t n) {
    st().bp += n;
}
inline uint32_t getBits(uint32_t n) {
    const uint32_t v = ubits(n);
    dumpBits(n);
    return v;
}
// Drops fully consumed qwords from the front.
inline void commitBits() {
    State& s = st();
    while (s.bp >= 128 && !s.inq.empty()) {
        s.inq.pop_front();
        s.bp -= 128;
    }
}
// Up to 2 internal + 8 FIFO qwords, the most the IPU holds between commands.
inline void prefetch() {
    State& s = st();
    commitBits();
    while (s.inq.size() < 10) {
        Qw q;
        if (!dmaSrcPull(CH_TO_IPU, q))
            break;
        s.inq.push_back(q);
    }
}
inline bool tryPeek32(uint32_t& out) {
    State& s = st();
    while (s.inq.size() * 128u < s.bp + 32u) {
        Qw q;
        if (!dmaSrcPull(CH_TO_IPU, q))
            return false;
        s.inq.push_back(q);
    }
    out = ubits(32);
    return true;
}

// ---------------------------------------------------------------------------------------------
// Decode primitives
// ---------------------------------------------------------------------------------------------
inline uint32_t ctrlField(int shift, uint32_t mask) {
    return (st().ctrl >> shift) & mask;
}
inline bool mpeg1() {
    return ctrlField(23, 1) != 0;
}

inline int lumaDcDiff() {
    int size;
    const uint32_t code = ubits(5);
    if (code < 31) {
        size = kDCLum0[code].v;
        dumpBits(kDCLum0[code].len);
    } else {
        const uint32_t c9 = ubits(9) - 0x1F0;
        size = kDCLum1[c9].v;
        dumpBits(kDCLum1[c9].len);
    }
    if (size == 0)
        return 0;
    int d = static_cast<int>(getBits(size));
    if ((d & (1 << (size - 1))) == 0)
        d -= (1 << size) - 1;
    return d;
}
inline int chromaDcDiff() {
    int size;
    const uint32_t code = ubits(5);
    if (code < 31) {
        size = kDCChr0[code].v;
        dumpBits(kDCChr0[code].len);
    } else {
        const uint32_t c10 = ubits(10) - 0x3E0;
        size = kDCChr1[c10].v;
        dumpBits(kDCChr1[c10].len);
    }
    if (size == 0)
        return 0;
    int d = static_cast<int>(getBits(size));
    if ((d & (1 << (size - 1))) == 0)
        d -= (1 << size) - 1;
    return d;
}
inline void saturate(int& v) {
    if (static_cast<uint32_t>(v + 2048) > 4095)
        v = (v >> 31) ^ 2047;
}
inline const DctTab* dctLookup(uint32_t code, bool first, bool table1) {
    if (code >= 16384 && !table1)
        return first ? &kDctFirst[(code >> 12) - 4] : &kDctNext[(code >> 12) - 4];
    if (code >= 1024)
        return table1 ? &dctTab0a()[(code >> 8) - 4] : &kDctTab0[(code >> 8) - 4];
    if (code >= 512)
        return table1 ? &kDctTab1a[(code >> 6) - 8] : &kDctTab1[(code >> 6) - 8];
    if (code >= 256)
        return &kDctTab2[(code >> 4) - 16];
    if (code >= 128)
        return &kDctTab3[(code >> 3) - 16];
    if (code >= 64)
        return &kDctTab4[(code >> 2) - 16];
    if (code >= 32)
        return &kDctTab5[(code >> 1) - 16];
    if (code >= 16)
        return &kDctTab6[code - 16];
    return nullptr;
}

inline void intraBlock(int qscale) {
    State& s = st();
    const uint8_t* const scan = ctrlField(20, 1) ? scans().alt : scans().norm;
    const bool table1 = ctrlField(21, 1) != 0 && !mpeg1();
    for (int i = 1;; i++) {
        const DctTab* tab = dctLookup(ubits(16), false, table1);
        if (tab == nullptr)
            return;
        dumpBits(tab->len);
        if (tab->run == 64)
            return;
        i += (tab->run == 65) ? static_cast<int>(getBits(6)) : tab->run;
        if (i >= 64)
            return;
        const int j = scan[i];
        int val;
        if (tab->run == 65) {
            if (!mpeg1()) {
                val = (sbits(12) * qscale * s.iq[i]) >> 4;
                dumpBits(12);
            } else {
                val = sbits(8);
                dumpBits(8);
                if (!(val & 0x7F))
                    val = static_cast<int>(getBits(8)) + 2 * val;
                val = (val * qscale * s.iq[i]) >> 4;
                val = (val + ~(val >> 31)) | 1;
            }
        } else {
            val = (tab->level * qscale * s.iq[i]) >> 4;
            if (mpeg1())
                val = (val - 1) | 1;
            const int bit1 = sbits(1);
            val = (val ^ bit1) - bit1;
            dumpBits(1);
        }
        saturate(val);
        s.block[j] = static_cast<int16_t>(val);
    }
}
inline void nonIntraBlock(int qscale) {
    State& s = st();
    const uint8_t* const scan = ctrlField(20, 1) ? scans().alt : scans().norm;
    for (int i = 0;; i++) {
        const DctTab* tab = dctLookup(ubits(16), i == 0, false);
        if (tab == nullptr)
            return;
        dumpBits(tab->len);
        if (tab->run == 64)
            return;
        i += (tab->run == 65) ? static_cast<int>(getBits(6)) : tab->run;
        if (i >= 64)
            return;
        const int j = scan[i];
        int val;
        if (tab->run == 65) {
            if (!mpeg1()) {
                val = ((2 * (sbits(12) + sbits(1)) + 1) * qscale * s.niq[i]) >> 5;
                dumpBits(12);
            } else {
                val = sbits(8);
                dumpBits(8);
                if (!(val & 0x7F))
                    val = static_cast<int>(getBits(8)) + 2 * val;
                val = ((2 * (val + (val >> 31)) + 1) * qscale * s.niq[i]) / 32;
                val = (val + ~(val >> 31)) | 1;
            }
        } else {
            const int bit1 = sbits(1);
            val = ((2 * tab->level + 1) * qscale * s.niq[i]) >> 5;
            val = (val ^ bit1) - bit1;
            dumpBits(1);
        }
        saturate(val);
        s.block[j] = static_cast<int16_t>(val);
    }
}

inline void intraDct(int cc, uint8_t* dest, int stride, int qscale) {
    State& s = st();
    std::memset(s.block, 0, sizeof(s.block));
    s.dcPred[cc] += cc == 0 ? lumaDcDiff() : chromaDcDiff();
    s.block[0] = static_cast<int16_t>(s.dcPred[cc] << (3 - static_cast<int>(ctrlField(16, 3))));
    intraBlock(qscale);
    idctBlock(s.block);
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) {
            const int v = s.block[y * 8 + x];
            dest[y * stride + x] = static_cast<uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v));
        }
}
inline void nonIntraDct(int16_t* dest, int stride, int qscale) {
    State& s = st();
    std::memset(s.block, 0, sizeof(s.block));
    nonIntraBlock(qscale);
    idctBlock(s.block);
    for (int y = 0; y < 8; ++y)
        std::memcpy(dest + y * stride, s.block + y * 8, 16);
}

// One BDEC macroblock into mb16 (Y 16x16, Cb 8x8, Cr 8x8).
inline void bdecMacroblock(uint32_t cmd) {
    State& s = st();
    const bool intra = (cmd >> 27) & 1, dct = (cmd >> 25) & 1;
    const uint32_t qsc = (cmd >> 16) & 0x1F;
    const int qscale = ctrlField(22, 1) ? kNonLinearQScale[qsc] : static_cast<int>(qsc << 1);
    if ((cmd >> 26) & 1)
        s.dcPred[0] = s.dcPred[1] = s.dcPred[2] = 128 << ctrlField(16, 3);
    std::memset(s.mb8, 0, sizeof(s.mb8));
    std::memset(s.mb16, 0, sizeof(s.mb16));
    const int off = dct ? 16 : 128, stride = dct ? 32 : 16;
    int cbp;
    if (intra) {
        cbp = 0x3F;
        intraDct(0, s.mb8, stride, qscale);
        intraDct(0, s.mb8 + 8, stride, qscale);
        intraDct(0, s.mb8 + off, stride, qscale);
        intraDct(0, s.mb8 + off + 8, stride, qscale);
        intraDct(1, s.mb8 + 256, 8, qscale);
        intraDct(2, s.mb8 + 320, 8, qscale);
        for (int i = 0; i < 384; ++i)
            s.mb16[i] = s.mb8[i];
    } else {
        const uint32_t code = ubits(16);
        const Tab2& t = code >= 0x2000 ? kCBP_7[ubits(7) - 16] : kCBP_9[ubits(9)];
        dumpBits(t.len);
        cbp = t.v;
        if (cbp & 0x20)
            nonIntraDct(s.mb16, stride, qscale);
        if (cbp & 0x10)
            nonIntraDct(s.mb16 + 8, stride, qscale);
        if (cbp & 0x08)
            nonIntraDct(s.mb16 + off, stride, qscale);
        if (cbp & 0x04)
            nonIntraDct(s.mb16 + off + 8, stride, qscale);
        if (cbp & 0x02)
            nonIntraDct(s.mb16 + 256, 8, qscale);
        if (cbp & 0x01)
            nonIntraDct(s.mb16 + 320, 8, qscale);
    }
    s.ctrl = (s.ctrl & ~(0x3Fu << 8)) | (static_cast<uint32_t>(cbp) << 8);
}

// After BDEC/IDEC: a zero byte means stuffing up to a start code; SCD/ECD report what follows.
inline void startCodeCheck() {
    State& s = st();
    if (ubits(8) != 0)
        return;
    s.bp = (s.bp + 7) & ~7u;
    for (;;) {
        const uint32_t sc = ubits(24);
        if (sc != 0) {
            s.ctrl |= sc == 1 ? 0x8000u : 0x4000u;
            return;
        }
        dumpBits(8);
    }
}

inline uint32_t macroblockModes() {
    const uint32_t pct = ctrlField(24, 7) ? ctrlField(24, 7) : 1;
    if (pct == 1) {
        const uint32_t c = ubits(2);
        if (c == 0)
            return 0;
        const Tab2& t = kMB_I[c >> 1];
        dumpBits(t.len);
        return t.v;
    }
    if (pct == 2) {
        const uint32_t c = ubits(6);
        if (c == 0)
            return 0;
        const Tab2& t = kMB_P[c >> 1];
        dumpBits(t.len);
        uint32_t m = t.v;
        if (m & MB_FORWARD)
            m |= MC_FRAME;
        return m;
    }
    if (pct == 3) {
        const uint32_t c = ubits(6);
        if (c == 0)
            return 0;
        const Tab2& t = kMB_B[c];
        dumpBits(t.len);
        return (static_cast<uint32_t>(t.v) | MC_FRAME) | (static_cast<uint32_t>(t.len) << 16);
    }
    if (pct == 4) {
        if (getBits(1) == 0)
            return 0;
        return MB_INTRA | (1u << 16);
    }
    return 0;
}
inline uint32_t mbAddressIncrement() {
    const uint32_t code = ubits(16);
    const Tab2* t;
    if (code >= 4096)
        t = &kMBA5[ubits(5) - 2];
    else if (code >= 768)
        t = &kMBA11[ubits(11) - 24];
    else {
        const uint32_t c11 = ubits(11);
        if (c11 == 8) {
            dumpBits(11);
            return 0xB0023u;
        }
        if (c11 == 15 && mpeg1()) {
            dumpBits(11);
            return 0xB0022u;
        }
        return 0;
    }
    dumpBits(t->len);
    return static_cast<uint32_t>(t->v + 1) | (static_cast<uint32_t>(t->len) << 16);
}
inline uint32_t motionCode() {
    const uint32_t code = ubits(16);
    if (code & 0x8000u) {
        dumpBits(1);
        return 0x00010000u;
    }
    const Tab2& t = ((code & 0xF000u) || ((code & 0xFC00u) == 0x0C00u)) ? kMV_4[ubits(4)] : kMV_10[ubits(10)];
    const int delta = t.v + 1;
    dumpBits(t.len);
    const int sign = sbits(1);
    dumpBits(1);
    return static_cast<uint32_t>((delta ^ sign) - sign) | (static_cast<uint32_t>(t.len) << 16);
}

inline void cscMacroblock(uint32_t cmd) {
    State& s = st();
    uint8_t rgb[256][4];
    int rC[64], gC[64], bC[64];
    for (int i = 0; i < 64; ++i) {
        const int cb = s.mb8[256 + i] - 128, cr = s.mb8[320 + i] - 128;
        rC[i] = (0xCC * cr) >> 6;
        gC[i] = ((-0x68 * cr) >> 6) + ((-0x32 * cb) >> 6);
        bC[i] = (0x102 * cb) >> 6;
    }
    auto clip = [](int v) { return static_cast<uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v)); };
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            const int Y = s.mb8[y * 16 + x];
            const int c = (y >> 1) * 8 + (x >> 1);
            const int lum = (0x95 * std::max(0, Y - 16)) >> 6;
            uint8_t* const p = rgb[y * 16 + x];
            p[0] = clip((lum + rC[c] + 1) >> 1);
            p[1] = clip((lum + gC[c] + 1) >> 1);
            p[2] = clip((lum + bC[c] + 1) >> 1);
            p[3] = 0x80;
        }
    for (auto& p : rgb) {
        if (s.th0 == 0 && s.th1 == 0)
            break;
        if (s.th0 > 0) {
            if (p[0] < s.th0 && p[1] < s.th0 && p[2] < s.th0)
                p[0] = p[1] = p[2] = p[3] = 0;
            else if (p[0] < s.th1 && p[1] < s.th1 && p[2] < s.th1)
                p[3] = 0x40;
        } else if (s.th1 > 0 && p[0] < s.th1 && p[1] < s.th1 && p[2] < s.th1) {
            p[3] = 0x40;
        }
    }
    if (((cmd >> 27) & 1) == 0) {
        for (int q = 0; q < 64; ++q) {
            Qw w;
            std::memcpy(w.data(), rgb[q * 4], 16);
            s.outq.push_back(w);
        }
        return;
    }
    static const int dither[4][4] = {{-4, 0, -3, 1}, {2, -2, 3, -1}, {-3, 1, -4, 0}, {3, -1, 2, -2}};
    const bool dte = (cmd >> 26) & 1;
    uint16_t px[256];
    for (int i = 0; i < 256; ++i) {
        const int d = dte ? dither[(i >> 4) & 3][i & 3] : 0;
        auto ch5 = [&](int v) { return static_cast<uint16_t>(std::max(0, std::min(v + d, 255)) >> 3); };
        px[i] = static_cast<uint16_t>(ch5(rgb[i][0]) | (ch5(rgb[i][1]) << 5) | (ch5(rgb[i][2]) << 10) |
                                      ((rgb[i][3] == 0x40) ? 0x8000 : 0));
    }
    for (int q = 0; q < 32; ++q) {
        Qw w;
        std::memcpy(w.data(), px + q * 8, 16);
        s.outq.push_back(w);
    }
}

// ---------------------------------------------------------------------------------------------
// Command engine
// ---------------------------------------------------------------------------------------------
inline void finishCommand() {
    State& s = st();
    s.busy = false;
    s.cmdDataBusy = false;
    s.topBusy = false;
    s.phase = 0;
    s.stalled = false;
    commitBits();
    if (traceOn())
        std::fprintf(stderr, "[ipu] cmd %08x done data=%08x top=%08x ctrl=%08x\n", s.cmdWord, s.cmdData, s.top, s.ctrl);
}

// Advances the current command as far as the data allows. Each phase restarts from phaseBp.
inline void runCommand() {
    State& s = st();
    const uint32_t cmd = s.cmdWord;
    s.bp = s.phaseBp;
    try {
        switch (cmd >> 28) {
        case CMD_BDEC:
            if (s.phase == 0) {
                std::memcpy(s.dcPred, s.dcPredAtStart, sizeof(s.dcPred));
                bdecMacroblock(cmd);
                for (int q = 0; q < 48; ++q) {
                    Qw w;
                    std::memcpy(w.data(), s.mb16 + q * 8, 16);
                    s.outq.push_back(w);
                }
                s.ctrl &= ~0x8000u;
                s.phase = 1;
                s.phaseBp = s.bp;
            }
            if (s.phase == 1) {
                startCodeCheck();
                s.top = ubits(32);
                s.phase = 2;
                s.phaseBp = s.bp;
            }
            if (s.outq.size() > 8)
                return;
            finishCommand();
            return;
        case CMD_VDEC:
            if (s.phase == 0) {
                switch ((cmd >> 26) & 3) {
                case VDEC_MBAI:
                    s.cmdData = mbAddressIncrement();
                    break;
                case VDEC_MBTYPE:
                    s.cmdData = macroblockModes();
                    break;
                case VDEC_MOTIONCODE:
                    s.cmdData = motionCode();
                    break;
                default: {  // VDEC_DMVECTOR
                    const STab2& t = kDMV_2[ubits(2)];
                    dumpBits(t.len);
                    s.cmdData = static_cast<uint32_t>(static_cast<int32_t>(t.v) | (t.len << 16));
                    break;
                }
                }
                if (s.cmdData == 0)
                    s.ctrl |= 0x4000u;
                else
                    s.ctrl &= ~0x4000u;
                s.phase = 1;
                s.phaseBp = s.bp;
            }
            s.top = ubits(32);
            finishCommand();
            return;
        case CMD_FDEC:
            s.cmdData = ubits(32);
            s.top = s.cmdData;
            finishCommand();
            return;
        case CMD_SETIQ: {
            uint8_t* const m = ((cmd >> 27) & 1) ? s.niq : s.iq;
            uint8_t tmp[64];
            for (int i = 0; i < 64; ++i)
                tmp[i] = static_cast<uint8_t>(getBits(8));
            std::memcpy(m, tmp, 64);
            finishCommand();
            return;
        }
        case CMD_SETVQ: {
            uint8_t tmp[32];
            for (int i = 0; i < 32; ++i)
                tmp[i] = static_cast<uint8_t>(getBits(8));
            std::memcpy(s.vqclut, tmp, 32);
            finishCommand();
            return;
        }
        case CMD_CSC: {
            const uint32_t mbc = cmd & 0x7FFu;
            while (s.mbIndex < mbc) {
                if (s.outq.size() >= 8)
                    return;
                ensure(384 * 8);
                if ((s.bp & 7) == 0) {
                    std::memcpy(s.mb8, s.inq.data() + (s.bp >> 3), 384);
                    s.bp += 384 * 8;
                } else {
                    for (int i = 0; i < 384; ++i)
                        s.mb8[i] = static_cast<uint8_t>(getBits(8));
                }
                cscMacroblock(cmd);
                ++s.mbIndex;
                s.phaseBp = s.bp;
                commitBits();
                s.phaseBp = s.bp;
            }
            if (s.outq.size() > 8)
                return;
            finishCommand();
            return;
        }
        default:
            std::fprintf(stderr, "[ipu] command %08x (IDEC/PACK) not modelled -- completed empty\n", cmd);
            finishCommand();
            return;
        }
    } catch (const Stall&) {
        s.bp = s.phaseBp;
        s.stalled = true;
        s.inqAtStall = s.inq.size();
    }
}

inline void deliverInterrupts();

inline void drainOut() {
    State& s = st();
    while (!s.outq.empty() && dmaDstPush(CH_FROM_IPU, s.outq.front()))
        s.outq.pop_front();
}

inline void pump() {
    State& s = st();
    if (s.pumping) {
        s.pumpAgain = true;
        return;
    }
    s.pumping = true;
    for (;;) {
        s.pumpAgain = false;
        drainOut();
        // A command stalled on input stays stalled until toIPU runs or the FIFO is written.
        const Chan& in = s.ch[CH_TO_IPU];
        const bool inputPending = (in.chcr & 0x100u) != 0 && !dmaSuspended();
        if (s.busy && (!s.stalled || inputPending || s.inq.size() != s.inqAtStall)) {
            s.stalled = false;
            runCommand();
        }
        const size_t before = s.outq.size();
        drainOut();
        const bool drained = s.outq.size() != before;
        if (!s.busy)
            prefetch();
        if (s.pumpAgain || (s.busy && !s.stalled && drained))
            continue;
        break;
    }
    s.pumping = false;
    deliverInterrupts();
}

inline void startCommand(uint32_t v) {
    State& s = st();
    if (s.busy)
        std::fprintf(stderr, "[ipu] command %08x written while %08x is busy\n", v, s.cmdWord);
    s.ctrl &= ~0xC000u;  // ECD, SCD
    s.cmdWord = v;
    s.phase = 0;
    s.mbIndex = 0;
    s.stalled = false;
    if (traceOn())
        std::fprintf(stderr, "[ipu] cmd %08x bp=%u inq=%zu\n", v, s.bp, s.inq.size());
    switch (v >> 28) {
    case CMD_BCLR:
        s.inq.clear();
        s.bp = v & 0x7F;
        s.busy = false;
        return;
    case CMD_SETTH:
        s.th0 = static_cast<uint16_t>(v & 0x1FF);
        s.th1 = static_cast<uint16_t>((v >> 16) & 0x1FF);
        s.busy = false;
        return;
    case CMD_IDEC:
    case CMD_BDEC:
        s.bp += v & 0x3F;
        s.topBusy = true;
        std::memcpy(s.dcPredAtStart, s.dcPred, sizeof(s.dcPred));
        break;
    case CMD_VDEC:
    case CMD_FDEC:
        s.bp += v & 0x3F;
        s.cmdDataBusy = true;
        s.topBusy = true;
        break;
    case CMD_SETIQ:
        s.bp += v & 0x3F;
        break;
    default:
        break;
    }
    s.phaseBp = s.bp;
    s.busy = true;
}

inline void softReset() {
    State& s = st();
    s.inq.clear();
    s.outq.clear();
    s.bp = 0;
    s.th0 = s.th1 = 0;
    s.ctrl &= 0x07F30000u;
    s.top = 0;
    s.busy = false;
    s.cmdDataBusy = false;
    s.topBusy = false;
    s.cmdData = 0;
    s.phase = 0;
    s.stalled = false;
    s.cmdWord = 0xFFFFFFFFu;
}

// IFC/FP/BP as the hardware would show them: a command waiting for input has taken all of it.
inline void visibleFifo(uint32_t& bp, uint32_t& fp, uint32_t& ifc) {
    State& s = st();
    if (s.busy && s.stalled) {
        bp = fp = ifc = 0;
        return;
    }
    uint32_t n = static_cast<uint32_t>(s.inq.size());
    const uint32_t gone = std::min(s.bp >> 7, n);
    n -= gone;
    fp = n < 2 ? n : 2;
    ifc = n - fp;
    if (ifc > 8)
        ifc = 8;
    bp = (s.bp - gone * 128) & 0x7F;
}

// ---------------------------------------------------------------------------------------------
// Register interface
// ---------------------------------------------------------------------------------------------
inline uint32_t ipuCtrlValue() {
    State& s = st();
    uint32_t bp, fp, ifc;
    visibleFifo(bp, fp, ifc);
    const uint32_t ofc = s.outq.size() > 8 ? 8u : static_cast<uint32_t>(s.outq.size());
    return (s.ctrl & 0x47F3FF00u) | ifc | (ofc << 4) | (s.busy ? 0x80000000u : 0u);
}

inline uint64_t mmioRead64(uint32_t addr);

inline uint32_t mmioRead32(uint32_t addr) {
    pump();
    State& s = st();
    if ((addr & 0xFFFFFF00u) == 0x10002000u) {
        switch (addr & 0xF0u) {
        case IPU_CMD:
            return static_cast<uint32_t>(mmioRead64(addr));
        case IPU_CTRL:
            return ipuCtrlValue();
        case IPU_BP: {
            uint32_t bp, fp, ifc;
            visibleFifo(bp, fp, ifc);
            return bp | (ifc << 8) | (fp << 16);
        }
        default:
            return s.top;
        }
    }
    if (addr == 0x1000E010u)
        return s.dStat;
    if (addr == 0x1000E000u)
        return s.dCtrl;
    if (addr == 0x1000E020u)
        return s.dPcr;
    if (addr == 0x1000E030u)
        return s.dSqwc;
    if (addr == 0x1000F520u)
        return s.dEnable;
    const int ci = chanIndex(addr & 0xFFFFFF00u);
    if (ci >= 0) {
        const Chan& c = s.ch[ci];
        switch (addr & 0xF0u) {
        case DN_CHCR:
            return c.chcr;
        case DN_MADR:
            return c.madr;
        case DN_QWC:
            return c.qwc;
        case DN_TADR:
            return c.tadr;
        case DN_ASR0:
            return c.asr0;
        case DN_ASR1:
            return c.asr1;
        case DN_SADR:
            return c.sadr;
        default:
            return 0;
        }
    }
    std::fprintf(stderr, "[ipu] read32 of unmodelled register %08x\n", addr);
    return 0;
}

inline uint64_t mmioRead64(uint32_t addr) {
    pump();
    State& s = st();
    if (addr == 0x10002000u) {
        const uint32_t op = s.cmdWord >> 28;
        if (op != 3 && op != 4 && !(s.busy && s.stalled)) {
            uint32_t peek;
            if (tryPeek32(peek))
                s.cmdData = peek;
        }
        return s.cmdData | (s.cmdDataBusy ? 0x8000000000000000ull : 0ull);
    }
    if (addr == 0x10002030u)
        return s.top | (s.topBusy ? 0x8000000000000000ull : 0ull);
    return mmioRead32(addr);
}

inline void mmioWrite32(uint32_t addr, uint32_t v) {
    State& s = st();
    if ((addr & 0xFFFFFF00u) == 0x10002000u) {
        if (addr == 0x10002000u) {
            startCommand(v);
        } else if (addr == 0x10002010u) {
            s.ctrl = (v & 0x47F30000u) | (s.ctrl & 0x0000FF00u);
            if (((s.ctrl >> 16) & 3) == 3)
                s.ctrl = (s.ctrl & ~0x30000u) | 0x10000u;
            if (v & 0x40000000u)
                softReset();
            s.ctrl &= ~0x40000000u;
        }
        pump();
        return;
    }
    if (addr == 0x1000E010u) {
        s.dStat &= ~(v & 0x3FFu);
        s.dStat ^= (v & 0x03FF0000u);
        pump();
        return;
    }
    if (addr == 0x1000E000u) {
        s.dCtrl = v;
        return;
    }
    if (addr == 0x1000E020u) {
        s.dPcr = v;
        return;
    }
    if (addr == 0x1000E030u) {
        s.dSqwc = v;
        return;
    }
    if (addr == 0x1000F590u) {
        s.dEnable = v;
        pump();
        return;
    }
    const int ci = chanIndex(addr & 0xFFFFFF00u);
    if (ci == CH_FROM_IPU || ci == CH_TO_IPU || ci == CH_FROM_SPR || ci == CH_TO_SPR) {
        Chan& c = s.ch[ci];
        switch (addr & 0xF0u) {
        case DN_CHCR: {
            const bool start = (v & 0x100u) != 0 && (c.chcr & 0x100u) == 0;
            c.chcr = v;
            if (start) {
                const uint32_t id = (v >> 28) & 7u;
                c.tagEnd = c.qwc > 0 && (id == 0 || id == 7);
                if (traceOn())
                    std::fprintf(stderr, "[ipu] D%d start chcr=%08x madr=%08x qwc=%u tadr=%08x\n", ci, v, c.madr, c.qwc,
                                 c.tadr);
                if (ci == CH_FROM_SPR || ci == CH_TO_SPR)
                    dmaRunSpr(ci);
                else if (ci == CH_FROM_IPU && c.qwc == 0)
                    dmaComplete(ci);
            }
            break;
        }
        case DN_MADR:
            c.madr = v;
            break;
        case DN_QWC:
            c.qwc = v & 0xFFFFu;
            break;
        case DN_TADR:
            c.tadr = v;
            break;
        case DN_ASR0:
            c.asr0 = v;
            break;
        case DN_ASR1:
            c.asr1 = v;
            break;
        case DN_SADR:
            c.sadr = v & 0x3FF0u;
            break;
        default:
            break;
        }
        pump();
        return;
    }
    std::fprintf(stderr, "[ipu] write32 of unmodelled register %08x = %08x\n", addr, v);
}

inline void mmioWrite64(uint32_t addr, uint64_t v) {
    mmioWrite32(addr, static_cast<uint32_t>(v));
}

// IPUout FIFO (0x10007000) pop / IPUin FIFO (0x10007010) push, one quadword.
inline void mmioRead128(uint32_t addr, void* out) {
    pump();
    State& s = st();
    if (addr == 0x10007000u && !s.outq.empty()) {
        std::memcpy(out, s.outq.front().data(), 16);
        s.outq.pop_front();
        pump();
        return;
    }
    std::memset(out, 0, 16);
}
inline void mmioWrite128(uint32_t addr, const void* in) {
    State& s = st();
    if (addr == 0x10007010u) {
        Qw q;
        std::memcpy(q.data(), in, 16);
        s.inq.push_back(q);
        pump();
    }
}

inline void deliverInterrupts() {
    State& s = st();
    if (!s.intEnabled || s.inHandler || (s.dStat & (s.dStat >> 16) & 0x3FFu) == 0)
        return;
    for (bool again = true; again;) {
        again = false;
        for (int c = 0; c < 10; ++c) {
            const uint32_t bit = 1u << c;
            if ((s.dStat & bit) == 0 || (s.dStat & (bit << 16)) == 0)
                continue;
            s.dStat &= ~bit;
            s.inHandler = true;
            for (size_t i = 0; i < s.handlers.size(); ++i) {
                const State::Handler h = s.handlers[i];
                if (h.channel == c)
                    aomcc_dmacHandler(h.code, c, h.arg);
            }
            s.inHandler = false;
            again = true;
        }
    }
}

}  // namespace ipu
}  // namespace kernel

// EE kernel calls the sceMpeg/libipu code imports (boot ELF syscalls).
extern "C" inline int32_t DIntr() {
    ::kernel::ipu::State& s = ::kernel::ipu::st();
    const bool was = s.intEnabled;
    s.intEnabled = false;
    return was ? 1 : 0;
}
extern "C" inline int32_t EIntr() {
    ::kernel::ipu::State& s = ::kernel::ipu::st();
    const bool was = s.intEnabled;
    s.intEnabled = true;
    ::kernel::ipu::deliverInterrupts();
    return was ? 1 : 0;
}
extern "C" inline int32_t AddDmacHandler2(int32_t channel, uint32_t handler, int32_t next, uintptr_t arg) {
    ::kernel::ipu::State& s = ::kernel::ipu::st();
    const int32_t id = s.nextHandlerId++;
    const ::kernel::ipu::State::Handler h{channel, id, handler, arg};
    if (next < 0)
        s.handlers.push_back(h);
    else
        s.handlers.insert(s.handlers.begin(), h);
    return id;
}
extern "C" inline int32_t RemoveDmacHandler(int32_t channel, int32_t id) {
    ::kernel::ipu::State& s = ::kernel::ipu::st();
    for (size_t i = 0; i < s.handlers.size(); ++i)
        if (s.handlers[i].channel == channel && s.handlers[i].id == id) {
            s.handlers.erase(s.handlers.begin() + static_cast<std::ptrdiff_t>(i));
            return id;
        }
    return -1;
}
extern "C" inline int32_t EnableDmac(int32_t channel) {
    ::kernel::ipu::State& s = ::kernel::ipu::st();
    const uint32_t bit = 1u << (channel + 16);
    const bool was = (s.dStat & bit) ? true : false;
    s.dStat |= bit;
    ::kernel::ipu::deliverInterrupts();
    return was;
}
extern "C" inline int32_t DisableDmac(int32_t channel) {
    ::kernel::ipu::State& s = ::kernel::ipu::st();
    const uint32_t bit = 1u << (channel + 16);
    const bool was = (s.dStat & bit) ? true : false;
    s.dStat &= ~bit;
    return was;
}
