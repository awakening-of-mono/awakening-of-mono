#pragma once
// Rule-4(a) host equivalent of the PS2 SPU2 and of the IOP libsd API above it. Hardware rules from
// Martin Korth's PSX specifications, PS2SDK's libsd reimplementation and PCSX2 (behaviour only).
#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// Host SIMD for the per-sample sums: SSE2 on x86-64, NEON on arm64, plain C++ elsewhere. Every path computes the
// same integer sums exactly, so the output does not depend on which one is built.
#ifndef AOM_SPU2_SIMD
#if defined(__aarch64__) || defined(_M_ARM64)
#define AOM_SPU2_SIMD 2
#elif defined(__SSE2__) || defined(_M_X64) || defined(_M_AMD64)
#define AOM_SPU2_SIMD 1
#else
#define AOM_SPU2_SIMD 0
#endif
#endif
#if AOM_SPU2_SIMD == 1
#include <emmintrin.h>
#elif AOM_SPU2_SIMD == 2
#include <arm_neon.h>
#endif
#if defined(_MSC_VER)
#include <intrin.h>  // _BitScanForward
#endif
#ifndef AOM_FORCEINLINE  // as kernel/math/vu0_intrinsics.h
#if defined(_MSC_VER)
#define AOM_FORCEINLINE __forceinline
#else
#define AOM_FORCEINLINE inline __attribute__((always_inline))
#endif
#endif

namespace kernel {
namespace spu2 {

// The console's SPU2 RAM is 2 MB (kPs2RamBytes); the host keeps 2 MB more above it, which no game address
// reaches: co-op P2's own voice bank lives there (PC upgrade, coop).
constexpr std::uint32_t kPs2RamBytes = 2u << 20;
constexpr std::uint32_t kRamBytes = 4u << 20;
constexpr std::uint32_t kRamMask = kRamBytes - 1u;
constexpr int kCores = 2;
constexpr int kVoices = 24;

// SPU2 register fields (PSX-SPX / SPU2 names). VOL: bit 15 sweep mode; a sweep's bit 14 exponential, 13 decrease,
// 12 negative phase, shift 2..6. ADSR1: AM 15, AR shift 10..14, DR 4..7, SL 0..3. ADSR2: SM 15, SD 14, SR shift
// 8..12, RM 5, RR 0..4. ATTR: core enable 15, mute 14, noise clock 8..13, effect enable 7, IRQ enable 6.
// MMIX: SINWR/SINWL/SINR/SINL bits 0..3, MINWR/MINWL/MINR/MINL 4..7, MSNDWR/MSNDWL/MSNDR/MSNDL 8..11.
constexpr std::uint16_t VOL_SWEEP = 0x8000;
constexpr std::uint16_t VOL_SWEEP_EXP = 0x4000;
constexpr std::uint16_t VOL_SWEEP_DECR = 0x2000;
constexpr std::uint16_t VOL_SWEEP_NEG = 0x1000;
constexpr int VOL_SWEEP_SHIFT_BIT = 2;
constexpr std::uint16_t ENV_SHIFT_MASK = 0x1F;
constexpr std::uint16_t ADSR1_AM = 0x8000;
constexpr int ADSR1_AR_SHIFT = 10;
constexpr int ADSR1_DR_SHIFT = 4;
constexpr std::uint16_t ADSR1_DR_MASK = 0xF;
constexpr std::uint16_t ADSR1_SL_MASK = 0xF;
constexpr std::uint16_t ADSR2_SM = 0x8000;
constexpr std::uint16_t ADSR2_SD = 0x4000;
constexpr int ADSR2_SR_SHIFT = 8;
constexpr std::uint16_t ADSR2_RM = 0x20;
constexpr std::uint16_t ATTR_CORE_ENABLE = 0x8000;
constexpr std::uint16_t ATTR_MUTE = 0x4000;
constexpr int ATTR_NOISE_CLK_SHIFT = 8;
constexpr std::uint16_t ATTR_NOISE_CLK_MASK = 0x3F;
constexpr std::uint16_t ATTR_EFFECT_ENABLE = 0x80;
constexpr std::uint16_t ATTR_IRQ_ENABLE = 0x40;
constexpr std::uint32_t MMIX_SINWR = 0x001;
constexpr std::uint32_t MMIX_SINWL = 0x002;
constexpr std::uint32_t MMIX_SINR = 0x004;
constexpr std::uint32_t MMIX_SINL = 0x008;
constexpr std::uint32_t MMIX_MINWR = 0x010;
constexpr std::uint32_t MMIX_MINWL = 0x020;
constexpr std::uint32_t MMIX_MINR = 0x040;
constexpr std::uint32_t MMIX_MINL = 0x080;
constexpr std::uint32_t MMIX_MSNDWR = 0x100;
constexpr std::uint32_t MMIX_MSNDWL = 0x200;
constexpr std::uint32_t MMIX_MSNDR = 0x400;
constexpr std::uint32_t MMIX_MSNDL = 0x800;
constexpr int kSampleRate = 48000;

// PSX-SPX "SPU ADPCM Pitch", 4-Point Gaussian Interpolation table (problemkaputt.de/psx-spx.htm).
inline constexpr std::int16_t kGauss[512] = {
    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,    -1,
    0,     0,     0,     0,     0,     0,     0,     1,     1,     1,     1,     2,     2,     2,     3,     3,
    3,     4,     4,     5,     5,     6,     7,     7,     8,     9,     9,     10,    11,    12,    13,    14,
    15,    16,    17,    18,    19,    21,    22,    24,    25,    27,    28,    30,    32,    33,    35,    37,
    39,    41,    44,    46,    48,    51,    53,    56,    58,    61,    64,    67,    70,    73,    77,    80,
    84,    87,    91,    95,    99,    103,   107,   111,   116,   120,   125,   130,   135,   140,   145,   150,
    156,   161,   167,   173,   179,   186,   192,   199,   205,   212,   219,   227,   234,   242,   250,   257,
    266,   274,   283,   291,   300,   309,   319,   328,   338,   348,   358,   369,   379,   390,   401,   412,
    424,   436,   448,   460,   473,   485,   498,   512,   525,   539,   553,   567,   582,   597,   612,   627,
    643,   659,   675,   692,   708,   726,   743,   761,   779,   797,   816,   835,   854,   874,   894,   914,
    935,   956,   977,   999,   1020,  1043,  1066,  1089,  1112,  1136,  1160,  1184,  1209,  1234,  1260,  1286,
    1312,  1339,  1366,  1394,  1422,  1450,  1479,  1508,  1537,  1567,  1598,  1628,  1660,  1691,  1723,  1756,
    1789,  1822,  1856,  1890,  1924,  1959,  1995,  2031,  2067,  2104,  2141,  2179,  2217,  2256,  2295,  2334,
    2374,  2415,  2456,  2497,  2539,  2582,  2624,  2668,  2712,  2756,  2801,  2846,  2892,  2938,  2985,  3032,
    3079,  3128,  3176,  3225,  3275,  3325,  3376,  3427,  3479,  3531,  3584,  3637,  3691,  3745,  3799,  3855,
    3910,  3967,  4023,  4081,  4138,  4197,  4255,  4315,  4374,  4435,  4495,  4557,  4619,  4681,  4744,  4807,
    4871,  4935,  5000,  5065,  5131,  5197,  5264,  5332,  5399,  5468,  5536,  5606,  5676,  5746,  5817,  5888,
    5959,  6032,  6104,  6177,  6251,  6325,  6400,  6475,  6550,  6626,  6702,  6779,  6856,  6934,  7012,  7091,
    7170,  7249,  7329,  7409,  7490,  7571,  7653,  7735,  7817,  7900,  7983,  8066,  8150,  8234,  8319,  8404,
    8489,  8575,  8661,  8748,  8834,  8922,  9009,  9097,  9185,  9273,  9362,  9451,  9541,  9630,  9720,  9811,
    9901,  9992,  10083, 10174, 10266, 10358, 10450, 10542, 10635, 10727, 10820, 10913, 11007, 11100, 11194, 11288,
    11382, 11476, 11571, 11665, 11760, 11855, 11950, 12045, 12140, 12236, 12331, 12427, 12522, 12618, 12714, 12809,
    12905, 13001, 13097, 13193, 13289, 13385, 13481, 13577, 13673, 13769, 13865, 13961, 14056, 14152, 14248, 14343,
    14439, 14534, 14630, 14725, 14820, 14915, 15010, 15104, 15199, 15293, 15387, 15481, 15575, 15669, 15762, 15855,
    15948, 16041, 16133, 16226, 16317, 16409, 16500, 16592, 16682, 16773, 16863, 16953, 17042, 17131, 17220, 17308,
    17396, 17484, 17571, 17658, 17744, 17830, 17916, 18001, 18086, 18170, 18254, 18337, 18420, 18502, 18584, 18665,
    18746, 18826, 18905, 18985, 19063, 19141, 19219, 19295, 19372, 19447, 19522, 19597, 19671, 19744, 19816, 19888,
    19959, 20030, 20100, 20169, 20238, 20306, 20373, 20439, 20505, 20570, 20634, 20698, 20760, 20822, 20884, 20944,
    21004, 21063, 21121, 21178, 21235, 21290, 21345, 21399, 21452, 21505, 21556, 21607, 21657, 21706, 21754, 21801,
    21848, 21893, 21938, 21982, 22025, 22066, 22107, 22148, 22187, 22225, 22262, 22299, 22334, 22369, 22402, 22435,
    22467, 22498, 22527, 22556, 22584, 22611, 22637, 22662, 22686, 22709, 22731, 22752, 22772, 22791, 22809, 22826,
    22842, 22857, 22872, 22885, 22897, 22908, 22918, 22927, 22935, 22942, 22948, 22953, 22957, 22960, 22962, 22963,
};

// kGauss in the order the 4-tap interpolation reads it for a counter fraction i: 0xFF-i, 0x1FF-i, 0x100+i, i.
struct GaussQuads {
    alignas(8) std::int16_t g[256][4];
};
inline constexpr GaussQuads kGaussQuad = [] {
    GaussQuads q{};
    for (int i = 0; i < 256; ++i) {
        q.g[i][0] = kGauss[0xFF - i];
        q.g[i][1] = kGauss[0x1FF - i];
        q.g[i][2] = kGauss[0x100 + i];
        q.g[i][3] = kGauss[i];
    }
    return q;
}();

inline constexpr std::int32_t kAdpcmFilter[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};

using Spu2IntrHandler = int (*)(int coreBit, void* arg);
using TransIntrHandler = int (*)(int core, void* arg);
using OutputSink = void (*)(const std::int16_t* frames, int count, void* user);
// IOP RAM is owned by the IOP-RAM model, bound at merge: the host bytes of the libsd m_addr
// argument (an IOP address carried in a pointer) for `bytes` bytes, or null when out of range.
using IopAccessor = std::uint8_t* (*)(std::uintptr_t iopAddr, std::uint32_t bytes);

// Host volume settings (PC upgrade): a voice is tagged with a category when it is keyed on, and its
// share of the dry and wet sums is scaled by that category's gain. Gains are Q16; kGainUnity leaves
// every sample as the PS2 mixes it.
enum VoiceCategory : std::uint8_t { kCatEffects, kCatMusic, kCatAmbience };
enum Gain : int { kGainMaster, kGainMusic, kGainAmbience, kGainEffects, kGainReverb, kGains };
constexpr std::int32_t kGainUnity = 1 << 16;
using VoiceClassifier = VoiceCategory (*)(int core, int voice);
using GainSource = void (*)(std::int32_t* gains);
// Host sounds mixed over the SPU2's output (mods' sound.play, kernel/sound/mod_sound_backend.h): adds into `frames`
// (count stereo frames, 48 kHz) with the volume gains of the advance in force.
using ExtraMix = void (*)(std::int16_t* frames, int count, const std::int32_t* gains);

enum EnvPhase : std::uint8_t { kOff, kAttack, kDecay, kSustain, kRelease };

// One envelope step of PSX-SPX "Envelope Operation depending on Shift/Step/Mode/Direction",
// shared by ADSR and volume sweep. Returns true when the level was updated this tick.
struct EnvCounter {
    std::uint32_t wait = 0;
    AOM_FORCEINLINE bool tick(std::int32_t& level, bool exp, bool decr, int shift, int step) {
        std::uint32_t cycles = 1u << std::max(0, shift - 11);
        std::int32_t inc = step * (1 << std::max(0, 11 - shift));
        if (exp && !decr && level > 0x6000)
            cycles *= 4u;
        if (exp && decr)
            inc = (inc * level) >> 15;
        if (++wait < cycles)
            return false;
        wait = 0;
        level = std::clamp(level + inc, 0, 0x7FFF);
        return true;
    }
};

struct Volume {
    std::uint16_t reg = 0;
    std::int32_t level = 0;  // current volume, the VOLX register
    EnvCounter env;

    void write(std::uint16_t v) {
        reg = v;
        if ((v & VOL_SWEEP) == 0)
            level = static_cast<std::int16_t>(static_cast<std::uint16_t>(v << 1));
    }
    void tick() {
        if (reg & VOL_SWEEP)
            sweep();
    }
    // UNRECOVERABLE: what the sweep does in negative phase (PSX-SPX: "not yet tested"). CHOICE: the
    // envelope runs on the magnitude and the phase bit gives the sign. Tie-breaker: it keeps the
    // documented 0..7FFFh range and the documented "phase has no effect in exp decrease".
    void sweep() {
        const bool exp = (reg & VOL_SWEEP_EXP) != 0, decr = (reg & VOL_SWEEP_DECR) != 0,
                   neg = (reg & VOL_SWEEP_NEG) != 0;
        const int shift = (reg >> VOL_SWEEP_SHIFT_BIT) & ENV_SHIFT_MASK, bits = reg & 3;
        std::int32_t mag = level < 0 ? -level : level;
        mag = std::min(mag, 0x7FFF);
        env.tick(mag, exp, decr, shift, decr ? -8 + bits : 7 - bits);
        level = (neg && !(exp && decr)) ? -mag : mag;
    }
};

// The fields every tick reads of every voice (pitch counter, PITCH, ENVX, OUTX, envelope phase) are in Core, by voice.
struct Voice {
    Volume vol[2];
    std::uint16_t adsr1 = 0, adsr2 = 0;
    EnvCounter envCounter;
    std::uint32_t ssa = 0, lsa = 0, nax = 0;  // byte addresses; nax = block being decoded
    bool lsaWritten = false;
    std::uint8_t flags = 0;  // header flags of the block being decoded
    std::int32_t prev1 = 0, prev2 = 0;
    std::int16_t win[31] = {};  // three samples of the previous block, then the 28 of this one
    VoiceCategory category = kCatEffects;
};

// Reverb registers in libsd's preset order (the PS1 order); address entries hold halfword offsets.
enum RevReg : int {
    kDApf1,
    kDApf2,
    kVIir,
    kVComb1,
    kVComb2,
    kVComb3,
    kVComb4,
    kVWall,
    kVApf1,
    kVApf2,
    kMLSame,
    kMRSame,
    kMLComb1,
    kMRComb1,
    kMLComb2,
    kMRComb2,
    kDLSame,
    kDRSame,
    kMLDiff,
    kMRDiff,
    kMLComb3,
    kMRComb3,
    kMLComb4,
    kMRComb4,
    kDLDiff,
    kDRDiff,
    kMLApf1,
    kMRApf1,
    kMLApf2,
    kMRApf2,
    kVLin,
    kVRin,
    kRevRegs
};

constexpr bool revIsAddr(int i) {
    return i < kVIir || (i >= kMLSame && i < kVLin);
}

// LIBSD.IRX .data 0x4DB8 (work-area size per mode, 8-byte units) and .data 0x4DE0 (presets).
inline constexpr std::uint32_t kEffectSize[10] = {0x0002, 0x04D8, 0x03E8, 0x0908, 0x0DFC,
                                                  0x15BC, 0x1ED8, 0x3008, 0x3008, 0x0780};
inline constexpr std::uint16_t kEffectPreset[10][kRevRegs] = {
    {0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0001,
     0x0001, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0001, 0x0001, 0x0000, 0x0000,
     0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000},
    {0x007D, 0x005B, 0x6D80, 0x54B8, 0xBED0, 0x0000, 0x0000, 0xBA80, 0x5800, 0x5300, 0x04D6,
     0x0333, 0x03F0, 0x0227, 0x0374, 0x01EF, 0x0336, 0x01B7, 0x0335, 0x01B6, 0x0334, 0x01B5,
     0x0334, 0x01B5, 0x0334, 0x01B5, 0x01B4, 0x0136, 0x00B8, 0x005C, 0x8000, 0x8000},
    {0x0033, 0x0025, 0x70F0, 0x4FA8, 0xBCE0, 0x4410, 0xC0F0, 0x9C00, 0x5280, 0x4EC0, 0x03E4,
     0x031B, 0x03A4, 0x02AF, 0x0372, 0x0266, 0x031C, 0x025D, 0x025C, 0x018E, 0x022F, 0x0135,
     0x01D2, 0x00B7, 0x018F, 0x00B5, 0x00B4, 0x0080, 0x004C, 0x0026, 0x8000, 0x8000},
    {0x00B1, 0x007F, 0x70F0, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0xB4C0, 0x5280, 0x4EC0, 0x0904,
     0x076B, 0x0824, 0x065F, 0x07A2, 0x0616, 0x076C, 0x05ED, 0x05EC, 0x042E, 0x050F, 0x0305,
     0x0462, 0x02B7, 0x042F, 0x0265, 0x0264, 0x01B2, 0x0100, 0x0080, 0x8000, 0x8000},
    {0x00E3, 0x00A9, 0x6F60, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0xA680, 0x5680, 0x52C0, 0x0DFB,
     0x0B58, 0x0D09, 0x0A3C, 0x0BD9, 0x0973, 0x0B59, 0x08DA, 0x08D9, 0x05E9, 0x07EC, 0x04B0,
     0x06EF, 0x03D2, 0x05EA, 0x031D, 0x031C, 0x0238, 0x0154, 0x00AA, 0x8000, 0x8000},
    {0x01A5, 0x0139, 0x6000, 0x5000, 0x4C00, 0xB800, 0xBC00, 0xC000, 0x6000, 0x5C00, 0x15BA,
     0x11BB, 0x14C2, 0x10BD, 0x11BC, 0x0DC1, 0x11C0, 0x0DC3, 0x0DC0, 0x09C1, 0x0BC4, 0x07C1,
     0x0A00, 0x06CD, 0x09C2, 0x05C1, 0x05C0, 0x041A, 0x0274, 0x013A, 0x8000, 0x8000},
    {0x033D, 0x0231, 0x7E00, 0x5000, 0xB400, 0xB000, 0x4C00, 0xB000, 0x6000, 0x5400, 0x1ED6,
     0x1A31, 0x1D14, 0x183B, 0x1BC2, 0x16B2, 0x1A32, 0x15EF, 0x15EE, 0x1055, 0x1334, 0x0F2D,
     0x11F6, 0x0C5D, 0x1056, 0x0AE1, 0x0AE0, 0x07A2, 0x0464, 0x0232, 0x8000, 0x8000},
    {0x0003, 0x0003, 0x7FFF, 0x7FFF, 0x0000, 0x0000, 0x0000, 0x8100, 0x0000, 0x0000, 0x1FFD,
     0x0FFD, 0x1009, 0x0009, 0x0000, 0x0000, 0x1009, 0x0009, 0x1FFF, 0x1FFF, 0x1FFE, 0x1FFE,
     0x1FFE, 0x1FFE, 0x1FFE, 0x1FFE, 0x1008, 0x1004, 0x0008, 0x0004, 0x8000, 0x8000},
    {0x0003, 0x0003, 0x7FFF, 0x7FFF, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x1FFD,
     0x0FFD, 0x1009, 0x0009, 0x0000, 0x0000, 0x1009, 0x0009, 0x1FFF, 0x1FFF, 0x1FFE, 0x1FFE,
     0x1FFE, 0x1FFE, 0x1FFE, 0x1FFE, 0x1008, 0x1004, 0x0008, 0x0004, 0x8000, 0x8000},
    {0x0017, 0x0013, 0x70F0, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0x8500, 0x5F80, 0x54C0, 0x0371,
     0x02AF, 0x02E5, 0x01DF, 0x02B0, 0x01D7, 0x0358, 0x026A, 0x01D6, 0x011E, 0x012D, 0x00B1,
     0x011F, 0x0059, 0x01A0, 0x00E3, 0x0058, 0x0040, 0x0028, 0x0014, 0x8000, 0x8000},
};

// PSX-SPX "SPU Reverb Formula", 39-tap FIR for the half-rate down/up-sampling, and a 40th tap of 0 for the SIMD width.
struct RevFirTaps {
    alignas(16) std::int16_t c[40];
};
inline constexpr RevFirTaps kRevFir = {{-1,   0, 2,     0, -10,   0,     35,    0, -103,  0, 266,  0, -616, 0,
                                        1332, 0, -2960, 0, 10246, 16384, 10246, 0, -2960, 0, 1332, 0, -616, 0,
                                        266,  0, -103,  0, 35,    0,     -10,   0, 2,     0, -1,   0}};

// The FIR rings hold int16: the up-sampling input is clamped to int16, and a down-sampling input x (a sum of three
// int16-range terms) is kept as x >> 15 and x & 0x7FFF, so x = hi * 32768 + lo.
struct Reverb {
    std::uint32_t reg[kRevRegs] = {};
    std::uint32_t pos = 0;  // current buffer address, halfwords from ESA
    std::uint32_t fir = 0;  // newest entry of the FIR rings; each ring is mirrored at +64
    alignas(16) std::int16_t downHi[2][128] = {};
    alignas(16) std::int16_t downLo[2][128] = {};
    alignas(16) std::int16_t up[2][128] = {};
};

// Sum of kRevFir.c[i] * x[i] over the 40 taps. Exact in int32: sum |c| = 47526 and |x| <= 32768, so no partial sum
// reaches 2^31 in any order.
inline std::int32_t revDot(const std::int16_t* x) {
#if AOM_SPU2_SIMD == 1
    const __m128i* c = reinterpret_cast<const __m128i*>(kRevFir.c);
    const __m128i* p = reinterpret_cast<const __m128i*>(x);
    __m128i acc = _mm_madd_epi16(_mm_loadu_si128(p), _mm_load_si128(c));
    acc = _mm_add_epi32(acc, _mm_madd_epi16(_mm_loadu_si128(p + 1), _mm_load_si128(c + 1)));
    acc = _mm_add_epi32(acc, _mm_madd_epi16(_mm_loadu_si128(p + 2), _mm_load_si128(c + 2)));
    acc = _mm_add_epi32(acc, _mm_madd_epi16(_mm_loadu_si128(p + 3), _mm_load_si128(c + 3)));
    acc = _mm_add_epi32(acc, _mm_madd_epi16(_mm_loadu_si128(p + 4), _mm_load_si128(c + 4)));
    acc = _mm_add_epi32(acc, _mm_shuffle_epi32(acc, _MM_SHUFFLE(1, 0, 3, 2)));
    acc = _mm_add_epi32(acc, _mm_shuffle_epi32(acc, _MM_SHUFFLE(2, 3, 0, 1)));
    return _mm_cvtsi128_si32(acc);
#elif AOM_SPU2_SIMD == 2
    int32x4_t acc = vmull_s16(vld1_s16(x), vld1_s16(kRevFir.c));
    for (int i = 4; i < 40; i += 4)
        acc = vmlal_s16(acc, vld1_s16(x + i), vld1_s16(kRevFir.c + i));
    return vaddvq_s32(acc);
#else
    std::int32_t acc = 0;
    for (int i = 0; i < 40; ++i)
        acc += kRevFir.c[i] * x[i];
    return acc;
#endif
}

struct BlockTrans {
    bool active = false, loop = false;
    std::uintptr_t iopBase = 0;
    std::uint32_t half = 0, offset = 0, buff = 0;
};

struct Core {
    Voice voice[kVoices];
    alignas(16) std::uint32_t counter[kVoices] = {};  // 4.12 pitch counter within the current block
    alignas(16) std::int32_t env[kVoices] = {};
    alignas(16) std::int32_t outx[kVoices] = {};
    alignas(16) std::uint16_t pitch[kVoices] = {};
    alignas(16) EnvPhase phase[kVoices] = {};
    std::uint32_t sweep = 0;  // voices whose VOLL or VOLR is in sweep mode
    std::uint16_t attr = 0, mmix = 0;
    Volume mvol[2];
    std::int16_t evol[2] = {}, avol[2] = {}, bvol[2] = {};
    std::uint32_t pmon = 0, non = 0, endx = 0, vmixl = 0, vmixel = 0, vmixr = 0, vmixer = 0;
    std::uint32_t pendingKon = 0, pendingKoff = 0;
    std::uint32_t esa = 0, eea = 0x1FFFF, tsa = 0, irqa = 0;
    std::int32_t noiseTimer = 0;
    std::uint16_t noiseLevel = 0;
    std::uint16_t spdif = 0;
    BlockTrans adma;
    TransIntrHandler transHandler = nullptr;
    void* transArg = nullptr;
    bool transPending = false;
    struct EffectAttr {  // libsd's stored copy, .data 0x55F0 + core * 20
        int mode, delay, feedback;
    } effect{};
    Reverb rev;
};

struct State {
    std::uint8_t ram[kRamBytes];
    Core core[kCores];
    std::uint32_t outPos = 0;  // ADMA / output-area position, 0..511
    std::uint32_t fieldRem = 0;
    std::uint64_t ticks = 0;
    bool hold = false;  // host debug pause: fields are not advanced, so nothing plays or moves
    Spu2IntrHandler spu2Handler = nullptr;
    void* spu2Arg = nullptr;
    std::uint32_t irqPending = 0;
    IopAccessor iop = nullptr;
    OutputSink sink = nullptr;
    void* sinkUser = nullptr;
    VoiceClassifier classify = nullptr;
    GainSource gainSource = nullptr;
    ExtraMix extraMix = nullptr;
    std::int32_t gain[kGains] = {kGainUnity, kGainUnity, kGainUnity, kGainUnity, kGainUnity};
};

// UNRECOVERABLE: the ESA/EEA power-on values (no libsd path writes ESA before sceSdSetEffectAttr).
// CHOICE: an 8-halfword work area at the top of each core's default EEA. Tie-breaker: PCSX2's reset.
inline State& state() {
    static State* s = [] {
        State* n = new State();
        for (int c = 0; c < kCores; ++c) {
            n->core[c].eea = (c == 0 ? 0xEu : 0xFu) << 17 | 0x1FFFFu;
            n->core[c].esa = n->core[c].eea - 15u;
        }
        return n;
    }();
    return *s;
}

inline void setIopAccessor(IopAccessor iop) {
    state().iop = iop;
}

inline void setOutputSink(OutputSink sink, void* user) {
    state().sink = sink;
    state().sinkUser = user;
}

inline void setExtraMix(ExtraMix mix) {
    state().extraMix = mix;
}

inline void setVolumeHooks(VoiceClassifier classify, GainSource gains) {
    state().classify = classify;
    state().gainSource = gains;
}

// The State& forms serve the per-sample paths, which look the state up once.
inline void irqCheckCores(State& s, std::uint32_t addr, std::uint32_t bytes) {
    for (int c = 0; c < kCores; ++c) {
        const Core& k = s.core[c];
        if ((k.attr & ATTR_IRQ_ENABLE) && ((k.irqa - addr) & kRamMask) < bytes)
            s.irqPending |= 1u << c;
    }
}
inline void irqCheckRange(State& s, std::uint32_t addr, std::uint32_t bytes) {
    if (((s.core[0].attr | s.core[1].attr) & ATTR_IRQ_ENABLE) != 0)
        irqCheckCores(s, addr, bytes);
}
inline void irqCheckRange(std::uint32_t addr, std::uint32_t bytes) {
    irqCheckRange(state(), addr, bytes);
}

inline std::int16_t ramRead16(const State& s, std::uint32_t addr) {
    const std::uint8_t* p = s.ram + (addr & kRamMask & ~1u);
    return static_cast<std::int16_t>(p[0] | (p[1] << 8));
}
inline std::int16_t ramRead16(std::uint32_t addr) {
    return ramRead16(state(), addr);
}

inline void ramWrite16(State& s, std::uint32_t addr, std::int16_t v) {
    std::uint8_t* p = s.ram + (addr & kRamMask & ~1u);
    p[0] = static_cast<std::uint8_t>(v);
    p[1] = static_cast<std::uint8_t>(static_cast<std::uint16_t>(v) >> 8);
    irqCheckRange(s, addr & kRamMask & ~1u, 2);
}
inline void ramWrite16(std::uint32_t addr, std::int16_t v) {
    ramWrite16(state(), addr, v);
}

inline void ramWrite(std::uint32_t addr, const std::uint8_t* src, std::uint32_t bytes) {
    std::uint8_t* ram = state().ram;
    for (std::uint32_t i = 0; i < bytes; ++i)
        ram[(addr + i) & kRamMask] = src[i];
    irqCheckRange(addr & kRamMask, bytes);
}

// PS-ADPCM block at v.nax into win[3..30]; header flag LOOP_START captures the loop address.
inline void decodeBlock(State& s, Voice& v, bool off) {
    const std::uint32_t a = v.nax & kRamMask & ~15u;
    irqCheckRange(s, a, 16);
    const std::uint8_t* b = s.ram + a;
    v.flags = b[1];
    if ((v.flags & 4) && !v.lsaWritten)
        v.lsa = a;
    int shift = b[0] & 0xF;
    if (shift > 12)
        shift = 9;
    const int filter = (b[0] >> 4) & 0xF;
    const std::int32_t f0 = filter < 5 ? kAdpcmFilter[filter][0] : 0;
    const std::int32_t f1 = filter < 5 ? kAdpcmFilter[filter][1] : 0;
    // A voice that is off only walks its blocks (flags, loop address, IRQ); keyOn decodes afresh, so its samples
    // and history are never read.
    if (off)
        return;
    for (int i = 0; i < 28; ++i) {
        const int nib = (b[2 + (i >> 1)] >> ((i & 1) * 4)) & 0xF;
        const std::int32_t t = static_cast<std::int32_t>(static_cast<std::int16_t>(nib << 12)) >> shift;
        const std::int32_t smp = std::clamp(t + ((v.prev1 * f0 + v.prev2 * f1 + 32) >> 6), -0x8000, 0x7FFF);
        v.prev2 = v.prev1;
        v.prev1 = smp;
        v.win[3 + i] = static_cast<std::int16_t>(smp);
    }
}

// End of a 28-sample block: act on its flags (PSX-SPX Flag Bits, SPU2 stop per PCSX2), fetch the next.
inline void nextBlock(State& s, Core& k, int vi) {
    Voice& v = k.voice[vi];
    v.win[0] = v.win[28];
    v.win[1] = v.win[29];
    v.win[2] = v.win[30];
    if (v.flags & 1) {
        k.endx |= 1u << vi;
        v.nax = v.lsa;
        if ((v.flags & 2) == 0) {
            k.phase[vi] = kOff;
            k.env[vi] = 0;
        }
    } else {
        v.nax = (v.nax + 16) & kRamMask;
    }
    decodeBlock(s, v, k.phase[vi] == kOff);
}

inline void keyOn(Core& k, int vi) {
    Voice& v = k.voice[vi];
    v.nax = v.ssa;
    k.counter[vi] = 0;
    v.prev1 = v.prev2 = 0;
    std::memset(v.win, 0, sizeof(v.win));
    v.lsaWritten = false;
    k.phase[vi] = kAttack;
    k.env[vi] = 0;
    v.envCounter.wait = 0;
    k.endx &= ~(1u << vi);
    decodeBlock(state(), v, false);
}

// VOLL (i 0) or VOLR (i 1) of a voice; keeps the core's mask of voices in sweep mode.
inline void writeVoiceVolume(Core& k, int vi, int i, std::uint16_t value) {
    Voice& v = k.voice[vi];
    v.vol[i].write(value);
    const std::uint32_t bit = 1u << vi;
    k.sweep = ((v.vol[0].reg | v.vol[1].reg) & VOL_SWEEP) ? (k.sweep | bit) : (k.sweep & ~bit);
}

inline void envTick(Core& k, int vi) {
    EnvPhase& phase = k.phase[vi];
    std::int32_t& env = k.env[vi];
    if (phase == kOff) {
        env = 0;
        return;
    }
    Voice& v = k.voice[vi];
    const std::uint16_t a1 = v.adsr1, a2 = v.adsr2;
    bool exp = true, decr = true;
    int shift = 0, step = -8;
    switch (phase) {
    case kAttack:
        exp = (a1 & ADSR1_AM) != 0;
        decr = false;
        shift = (a1 >> ADSR1_AR_SHIFT) & ENV_SHIFT_MASK;
        step = 7 - ((a1 >> 8) & 3);
        break;
    case kDecay:
        shift = (a1 >> ADSR1_DR_SHIFT) & ADSR1_DR_MASK;
        break;
    case kSustain: {
        decr = (a2 & ADSR2_SD) != 0;
        const int bits = (a2 >> 6) & 3;
        exp = (a2 & ADSR2_SM) != 0;
        shift = (a2 >> ADSR2_SR_SHIFT) & ENV_SHIFT_MASK;
        step = decr ? -8 + bits : 7 - bits;
        break;
    }
    case kRelease:
        exp = (a2 & ADSR2_RM) != 0;
        shift = a2 & ENV_SHIFT_MASK;
        break;
    default:
        return;
    }
    v.envCounter.tick(env, exp, decr, shift, step);
    EnvPhase next = phase;
    if (phase == kAttack && env >= 0x7FFF)
        next = kDecay;
    else if (phase == kDecay && env <= static_cast<std::int32_t>(((a1 & ADSR1_SL_MASK) + 1) << 11))
        next = kSustain;
    else if (phase == kRelease && env <= 0)
        next = kOff;
    if (next != phase) {
        phase = next;
        v.envCounter.wait = 0;
    }
}

// PSX-SPX SPU Noise Generator, clocked at the output rate; NOISE_CLK is core attr bits 8-13.
inline void noiseTick(Core& k) {
    const int clk = (k.attr >> ATTR_NOISE_CLK_SHIFT) & ATTR_NOISE_CLK_MASK;
    const int shift = clk >> 2, step = 4 + (clk & 3);
    k.noiseTimer -= step;
    const std::uint16_t n = k.noiseLevel;
    const int parity = ((n >> 15) ^ (n >> 12) ^ (n >> 11) ^ (n >> 10) ^ 1) & 1;
    if (k.noiseTimer < 0) {
        k.noiseLevel = static_cast<std::uint16_t>(n * 2 + parity);
        k.noiseTimer += 0x20000 >> shift;
        if (k.noiseTimer < 0)
            k.noiseTimer += 0x20000 >> shift;
    }
}

struct Stereo {
    std::int32_t l = 0, r = 0;
};

inline std::int32_t clamp16(std::int32_t v) {
    return std::clamp(v, -0x8000, 0x7FFF);
}

inline Stereo applyGain(Stereo v, std::int32_t gain) {
    return {static_cast<std::int32_t>((static_cast<std::int64_t>(v.l) * gain) >> 16),
            static_cast<std::int32_t>((static_cast<std::int64_t>(v.r) * gain) >> 16)};
}

// The 4-tap gaussian of the voices listed in idx (n of them, the list padded to a multiple of 4 with repeats) into
// smp[voice]; each product is shifted before the sum.
inline void gaussSamples(const Core& k, const std::uint8_t* idx, int n, std::int32_t* smp) {
#if AOM_SPU2_SIMD == 1
    auto win = [&](int vi) {
        return _mm_loadl_epi64(reinterpret_cast<const __m128i*>(k.voice[vi].win + (k.counter[vi] >> 12)));
    };
    auto taps = [&](int vi) {
        return _mm_loadl_epi64(reinterpret_cast<const __m128i*>(kGaussQuad.g[(k.counter[vi] >> 4) & 0xFFu]));
    };
    // Rows of four products for voices a and b, as int32 lanes (the int16 products' low and high halves).
    auto pair = [&](int a, int b, __m128i& pa, __m128i& pb) {
        const __m128i w = _mm_unpacklo_epi64(win(a), win(b)), g = _mm_unpacklo_epi64(taps(a), taps(b));
        const __m128i lo = _mm_mullo_epi16(w, g), hi = _mm_mulhi_epi16(w, g);
        pa = _mm_srai_epi32(_mm_unpacklo_epi16(lo, hi), 15);
        pb = _mm_srai_epi32(_mm_unpackhi_epi16(lo, hi), 15);
    };
    for (int j = 0; j < n; j += 4) {
        __m128i a, b, c, d;
        pair(idx[j], idx[j + 1], a, b);
        pair(idx[j + 2], idx[j + 3], c, d);
        const __m128i ab = _mm_add_epi32(_mm_unpacklo_epi32(a, b), _mm_unpackhi_epi32(a, b));
        const __m128i cd = _mm_add_epi32(_mm_unpacklo_epi32(c, d), _mm_unpackhi_epi32(c, d));
        alignas(16) std::int32_t r[4];
        _mm_store_si128(reinterpret_cast<__m128i*>(r),
                        _mm_add_epi32(_mm_unpacklo_epi64(ab, cd), _mm_unpackhi_epi64(ab, cd)));
        smp[idx[j]] = r[0];
        smp[idx[j + 1]] = r[1];
        smp[idx[j + 2]] = r[2];
        smp[idx[j + 3]] = r[3];
    }
#elif AOM_SPU2_SIMD == 2
    for (int j = 0; j < n; ++j) {
        const std::uint32_t c = k.counter[idx[j]];
        const int32x4_t p =
            vmull_s16(vld1_s16(k.voice[idx[j]].win + (c >> 12)), vld1_s16(kGaussQuad.g[(c >> 4) & 0xFFu]));
        smp[idx[j]] = vaddvq_s32(vshrq_n_s32(p, 15));
    }
#else
    for (int j = 0; j < n; ++j) {
        const std::uint32_t c = k.counter[idx[j]];
        const std::int16_t* w = k.voice[idx[j]].win + (c >> 12);
        const std::int16_t* g = kGaussQuad.g[(c >> 4) & 0xFFu];
        smp[idx[j]] = ((g[0] * w[0]) >> 15) + ((g[1] * w[1]) >> 15) + ((g[2] * w[2]) >> 15) + ((g[3] * w[3]) >> 15);
    }
#endif
}

inline int lowestBit(std::uint32_t m) {
#if defined(_MSC_VER)
    unsigned long i;
    _BitScanForward(&i, m);
    return static_cast<int>(i);
#else
    return __builtin_ctz(m);
#endif
}

// The voices whose pitch counter has reached the end of the block (counters stay below 2^18).
inline std::uint32_t blockEnds(const Core& k) {
    std::uint32_t m = 0;
#if AOM_SPU2_SIMD == 1
    const __m128i last = _mm_set1_epi32((28 << 12) - 1);
    for (int j = 0; j < kVoices; j += 4) {
        const __m128i c = _mm_load_si128(reinterpret_cast<const __m128i*>(k.counter + j));
        m |= static_cast<std::uint32_t>(_mm_movemask_ps(_mm_castsi128_ps(_mm_cmpgt_epi32(c, last)))) << j;
    }
#elif AOM_SPU2_SIMD == 2
    const uint32x4_t last = vdupq_n_u32((28u << 12) - 1u), sel = {1u, 2u, 4u, 8u};
    for (int j = 0; j < kVoices; j += 4)
        m |= vaddvq_u32(vandq_u32(vcgtq_u32(vld1q_u32(k.counter + j), last), sel)) << j;
#else
    for (int vi = 0; vi < kVoices; ++vi)
        m |= static_cast<std::uint32_t>((k.counter[vi] >> 12) >= 28) << vi;
#endif
    return m;
}

// The voices that are off.
static_assert(kOff == 0);
inline std::uint32_t offVoices(const Core& k) {
    const std::uint8_t* p = reinterpret_cast<const std::uint8_t*>(k.phase);
#if AOM_SPU2_SIMD == 1
    const __m128i z = _mm_setzero_si128();
    const std::uint32_t lo = static_cast<std::uint32_t>(
        _mm_movemask_epi8(_mm_cmpeq_epi8(_mm_load_si128(reinterpret_cast<const __m128i*>(p)), z)));
    const std::uint32_t hi = static_cast<std::uint32_t>(_mm_movemask_epi8(
                                 _mm_cmpeq_epi8(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(p + 16)), z))) &
                             0xFFu;
    return lo | hi << 16;
#elif AOM_SPU2_SIMD == 2
    const uint8x16_t w = {1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128};
    const uint8x16_t a = vandq_u8(vceqzq_u8(vld1q_u8(p)), w);
    const uint8x8_t b = vand_u8(vceqz_u8(vld1_u8(p + 16)), vget_low_u8(w));
    return static_cast<std::uint32_t>(vaddv_u8(vget_low_u8(a))) |
           static_cast<std::uint32_t>(vaddv_u8(vget_high_u8(a))) << 8 | static_cast<std::uint32_t>(vaddv_u8(b)) << 16;
#else
    std::uint32_t m = 0;
    for (int vi = 0; vi < kVoices; ++vi)
        m |= static_cast<std::uint32_t>(p[vi] == kOff) << vi;
    return m;
#endif
}

// The rest of an off voice's tick: ENVX and OUTX are 0 (its envelope is 0 after envTick, whatever the sample), and the
// voices in `step` advance their counter by PITCH, capped at 0x4000 (the others' pitch step waits for PMON).
inline void offTick(Core& k, std::uint32_t off, std::uint32_t step) {
#if AOM_SPU2_SIMD == 1
    const __m128i sel = _mm_setr_epi32(1, 2, 4, 8), cap = _mm_set1_epi32(0x3FFF), top = _mm_set1_epi32(0x4000);
    const __m128i z = _mm_setzero_si128();
    for (int j = 0; j < kVoices; j += 4) {
        const __m128i o = _mm_cmpeq_epi32(_mm_and_si128(_mm_set1_epi32(static_cast<int>(off >> j)), sel), sel);
        const __m128i st = _mm_cmpeq_epi32(_mm_and_si128(_mm_set1_epi32(static_cast<int>(step >> j)), sel), sel);
        __m128i* env = reinterpret_cast<__m128i*>(k.env + j);
        __m128i* outx = reinterpret_cast<__m128i*>(k.outx + j);
        __m128i* cnt = reinterpret_cast<__m128i*>(k.counter + j);
        _mm_store_si128(env, _mm_andnot_si128(o, _mm_load_si128(env)));
        _mm_store_si128(outx, _mm_andnot_si128(o, _mm_load_si128(outx)));
        const __m128i p = _mm_unpacklo_epi16(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(k.pitch + j)), z);
        const __m128i over = _mm_cmpgt_epi32(p, cap);
        const __m128i inc = _mm_or_si128(_mm_andnot_si128(over, p), _mm_and_si128(over, top));
        _mm_store_si128(cnt, _mm_add_epi32(_mm_load_si128(cnt), _mm_and_si128(inc, st)));
    }
#elif AOM_SPU2_SIMD == 2
    const uint32x4_t sel = {1u, 2u, 4u, 8u}, top = vdupq_n_u32(0x4000u);
    for (int j = 0; j < kVoices; j += 4) {
        const uint32x4_t o = vtstq_u32(vdupq_n_u32(off >> j), sel), st = vtstq_u32(vdupq_n_u32(step >> j), sel);
        vst1q_s32(k.env + j, vbicq_s32(vld1q_s32(k.env + j), vreinterpretq_s32_u32(o)));
        vst1q_s32(k.outx + j, vbicq_s32(vld1q_s32(k.outx + j), vreinterpretq_s32_u32(o)));
        const uint32x4_t inc = vminq_u32(vmovl_u16(vld1_u16(k.pitch + j)), top);
        vst1q_u32(k.counter + j, vaddq_u32(vld1q_u32(k.counter + j), vandq_u32(inc, st)));
    }
#else
    for (int vi = 0; vi < kVoices; ++vi) {
        if ((off >> vi) & 1) {
            k.env[vi] = 0;
            k.outx[vi] = 0;
        }
        if ((step >> vi) & 1)
            k.counter[vi] += k.pitch[vi] > 0x3FFFu ? 0x4000u : k.pitch[vi];
    }
#endif
}

// One tick of a core's 24 voices into out[]; OUTX is left in k.outx for PMON and the write-back areas. Per voice the
// order is the hardware's: volume sweep, block fetch, sample, envelope, OUTX and volume, pitch step. The steps run for
// all voices in turn, the last three voice by voice: no step reads what another voice writes in the tick but the
// PMON pitch step, which reads the voice below's OUTX of this tick.
inline void voicesTick(State& s, Core& k, Stereo* out) {
    for (std::uint32_t m = k.sweep; m != 0; m &= m - 1) {
        Voice& v = k.voice[lowestBit(m)];
        v.vol[0].tick();
        v.vol[1].tick();
    }
    for (std::uint32_t m = blockEnds(k); m != 0; m &= m - 1) {
        const int vi = lowestBit(m);
        while ((k.counter[vi] >> 12) >= 28) {
            k.counter[vi] -= 28u << 12;
            nextBlock(s, k, vi);
        }
    }
    const std::uint32_t pmon = k.pmon & ~1u;  // voice 0 has no voice below
    const std::uint32_t off = offVoices(k), on = ~off & ((1u << kVoices) - 1u);
    if (off != 0)
        offTick(k, off, off & ~pmon);
    std::fill_n(out, kVoices, Stereo{});
    std::uint8_t idx[kVoices + 3];
    int n = 0;
    for (std::uint32_t m = on & ~k.non; m != 0; m &= m - 1)
        idx[n++] = static_cast<std::uint8_t>(lowestBit(m));
    std::int32_t smp[kVoices];
    if (n > 0) {
        for (int j = n; j < ((n + 3) & ~3); ++j)
            idx[j] = idx[n - 1];
        gaussSamples(k, idx, n, smp);
    }
    for (std::uint32_t m = on | (off & pmon); m != 0; m &= m - 1) {
        const int vi = lowestBit(m);
        const std::uint32_t bit = 1u << vi;
        if (on & bit) {
            const std::int32_t x = (k.non & bit) ? static_cast<std::int16_t>(k.noiseLevel) : smp[vi];
            envTick(k, vi);
            k.outx[vi] = (x * k.env[vi]) >> 15;
            const Voice& v = k.voice[vi];
            out[vi] = {(k.outx[vi] * v.vol[0].level) >> 15, (k.outx[vi] * v.vol[1].level) >> 15};
        }
        std::uint32_t step = k.pitch[vi];
        if (pmon & bit) {
            const std::int32_t factor = k.outx[vi - 1] + 0x8000;
            step = static_cast<std::uint32_t>(
                       (static_cast<std::int32_t>(static_cast<std::int16_t>(k.pitch[vi])) * factor) >> 15) &
                   0xFFFFu;
        }
        if (step > 0x3FFFu)
            step = 0x4000u;
        k.counter[vi] += step;
    }
}

inline void admaFill(int c, std::uint32_t half) {
    State& s = state();
    Core& k = s.core[c];
    BlockTrans& t = k.adma;
    if (!t.active)
        return;
    const std::uintptr_t src = t.iopBase + t.buff * t.half + t.offset;
    const std::uint32_t areaL = 0x4000u + static_cast<std::uint32_t>(c) * 0x800u + half * 0x200u;
    if (const std::uint8_t* p = s.iop ? s.iop(src, 1024u) : nullptr) {
        ramWrite(areaL, p, 512);
        ramWrite(areaL + 0x400u, p + 512, 512);
    }
    t.offset += 1024u;
    if (t.offset >= t.half) {
        t.offset = 0;
        if (t.loop) {
            t.buff ^= 1u;
        } else {
            t.active = false;
            k.mmix &= ~(MMIX_MINR | MMIX_MINL);
        }
        k.transPending = true;
    }
}

inline void dispatchPending(State& s) {
    for (int c = 0; c < kCores; ++c) {
        Core& k = s.core[c];
        if (k.transPending) {
            k.transPending = false;
            if (k.transHandler)
                k.transHandler(c, k.transArg);
        }
    }
    if (s.irqPending) {
        const std::uint32_t bits = s.irqPending;
        s.irqPending = 0;
        for (int c = 0; c < kCores; ++c)
            if (bits & (1u << c))
                s.core[c].attr &= static_cast<std::uint16_t>(~ATTR_IRQ_ENABLE);
        if (s.spu2Handler)
            s.spu2Handler(static_cast<int>(bits), s.spu2Arg);
    }
}

// Byte addresses of the 16 halfword offsets o from the buffer address pos, wrapped inside the work area (start and
// size in halfwords; pos < 2^21, |o| < 2^19, so int32 holds every step). One shift by size brings an offset within
// one size of the area inside; one still outside wraps as x % size, which that shift leaves unchanged.
inline void revAddrs(const std::int32_t* o, std::uint32_t* a, std::int32_t pos, std::int32_t start, std::int32_t size) {
    alignas(16) std::int32_t x[16];
    bool outside = false;
#if AOM_SPU2_SIMD == 1
    const __m128i vpos = _mm_set1_epi32(pos), vsize = _mm_set1_epi32(size), vlast = _mm_set1_epi32(size - 1);
    const __m128i zero = _mm_setzero_si128();
    __m128i out = zero;
    for (int j = 0; j < 16; j += 4) {
        __m128i v = _mm_add_epi32(vpos, _mm_load_si128(reinterpret_cast<const __m128i*>(o + j)));
        v = _mm_sub_epi32(v, _mm_and_si128(_mm_cmpgt_epi32(v, vlast), vsize));
        v = _mm_add_epi32(v, _mm_and_si128(_mm_cmplt_epi32(v, zero), vsize));
        out = _mm_or_si128(out, _mm_or_si128(_mm_cmplt_epi32(v, zero), _mm_cmpgt_epi32(v, vlast)));
        _mm_store_si128(reinterpret_cast<__m128i*>(x + j), v);
    }
    outside = _mm_movemask_epi8(out) != 0;
#elif AOM_SPU2_SIMD == 2
    const int32x4_t vpos = vdupq_n_s32(pos), vsize = vdupq_n_s32(size), vlast = vdupq_n_s32(size - 1);
    const int32x4_t zero = vdupq_n_s32(0);
    uint32x4_t out = vdupq_n_u32(0);
    for (int j = 0; j < 16; j += 4) {
        int32x4_t v = vaddq_s32(vpos, vld1q_s32(o + j));
        v = vsubq_s32(v, vandq_s32(vreinterpretq_s32_u32(vcgtq_s32(v, vlast)), vsize));
        v = vaddq_s32(v, vandq_s32(vreinterpretq_s32_u32(vcltq_s32(v, zero)), vsize));
        out = vorrq_u32(out, vorrq_u32(vcltq_s32(v, zero), vcgtq_s32(v, vlast)));
        vst1q_s32(x + j, v);
    }
    outside = vmaxvq_u32(out) != 0;
#else
    for (int j = 0; j < 16; ++j) {
        std::int32_t v = pos + o[j];
        v -= v >= size ? size : 0;
        v += v < 0 ? size : 0;
        x[j] = v;
        outside |= v < 0 || v >= size;
    }
#endif
    if (outside) {
        for (int j = 0; j < 16; ++j) {
            if (x[j] < 0 || x[j] >= size) {
                x[j] %= size;
                if (x[j] < 0)
                    x[j] += size;
            }
        }
    }
    for (int j = 0; j < 16; ++j)
        a[j] = static_cast<std::uint32_t>((start + x[j]) * 2) & kRamMask;
}

// One output tick of the core's reverb (PSX-SPX formula; SPU2 half-rate L/R interleave per
// PCSX2): the side computed this tick is L on even ticks and R on odd ones.
inline Stereo reverbTick(State& s, Core& k, Stereo in) {
    Reverb& r = k.rev;
    const std::int64_t start = k.esa >> 1, size = static_cast<std::int64_t>(k.eea >> 1) - start + 1;
    if (size <= 0)
        return {};
    const std::uint32_t f = r.fir, w0 = (f - 38u) & 63u;
    r.downHi[0][f] = r.downHi[0][f + 64] = static_cast<std::int16_t>(in.l >> 15);
    r.downLo[0][f] = r.downLo[0][f + 64] = static_cast<std::int16_t>(in.l & 0x7FFF);
    r.downHi[1][f] = r.downHi[1][f + 64] = static_cast<std::int16_t>(in.r >> 15);
    r.downLo[1][f] = r.downLo[1][f + 64] = static_cast<std::int16_t>(in.r & 0x7FFF);
    const int side = static_cast<int>(s.ticks & 1u);
    const std::uint32_t* g = r.reg;
    auto mul = [](std::int64_t a, std::int64_t b) { return static_cast<std::int32_t>((a * b) >> 15); };
    auto vol = [](std::uint32_t v) { return static_cast<std::int64_t>(static_cast<std::int16_t>(v)); };
    const int mSame = side ? kMRSame : kMLSame, dSame = side ? kDRSame : kDLSame;
    const int mDiff = side ? kMRDiff : kMLDiff, dDiff = side ? kDLDiff : kDRDiff;
    const int mApf1 = side ? kMRApf1 : kMLApf1, mApf2 = side ? kMRApf2 : kMLApf2;
    // Halfword offsets from the buffer address: the formula's ten reads in its order, then its four writes (offsets
    // are preset values * 4, below 2^18).
    auto off = [&](int i) { return static_cast<std::int32_t>(g[i]); };
    alignas(16) const std::int32_t o[16] = {off(mSame) - 1,
                                            off(mDiff) - 1,
                                            off(dSame),
                                            off(dDiff),
                                            off(side ? kMRComb1 : kMLComb1),
                                            off(side ? kMRComb2 : kMLComb2),
                                            off(side ? kMRComb3 : kMLComb3),
                                            off(side ? kMRComb4 : kMLComb4),
                                            off(mApf1) - off(kDApf1),
                                            off(mApf2) - off(kDApf2),
                                            off(mSame),
                                            off(mDiff),
                                            off(mApf1),
                                            off(mApf2),
                                            0,
                                            0};
    alignas(16) std::uint32_t a[16];
    revAddrs(o, a, static_cast<std::int32_t>(r.pos), static_cast<std::int32_t>(start), static_cast<std::int32_t>(size));
    if (((s.core[0].attr | s.core[1].attr) & ATTR_IRQ_ENABLE) != 0)
        for (int i = 0; i < 10; ++i)
            irqCheckRange(s, a[i], 2);
    const bool write = (k.attr & ATTR_EFFECT_ENABLE) != 0;

    // The FIR of x = hi * 32768 + lo, >> 15.
    const std::int32_t fir = revDot(r.downHi[side] + w0) + (revDot(r.downLo[side] + w0) >> 15);
    const std::int32_t x = mul(clamp16(fir), vol(g[side ? kVRin : kVLin]));
    const std::int64_t vIir = vol(g[kVIir]), vWall = vol(g[kVWall]), vApf1 = vol(g[kVApf1]), vApf2 = vol(g[kVApf2]);
    const std::int32_t samePrev = ramRead16(s, a[0]), diffPrev = ramRead16(s, a[1]);
    const std::int32_t same = mul(vIir, x + mul(vWall, ramRead16(s, a[2])) - samePrev) + samePrev;
    if (write)
        ramWrite16(s, a[10], static_cast<std::int16_t>(clamp16(same)));
    const std::int32_t diff = mul(vIir, x + mul(vWall, ramRead16(s, a[3])) - diffPrev) + diffPrev;
    if (write)
        ramWrite16(s, a[11], static_cast<std::int16_t>(clamp16(diff)));
    std::int32_t out = mul(vol(g[kVComb1]), ramRead16(s, a[4])) + mul(vol(g[kVComb2]), ramRead16(s, a[5])) +
                       mul(vol(g[kVComb3]), ramRead16(s, a[6])) + mul(vol(g[kVComb4]), ramRead16(s, a[7]));
    const std::int32_t apf1Src = ramRead16(s, a[8]);
    const std::int32_t apf1 = out - mul(vApf1, apf1Src);
    if (write)
        ramWrite16(s, a[12], static_cast<std::int16_t>(clamp16(apf1)));
    out = apf1Src + mul(vApf1, apf1);
    const std::int32_t apf2Src = ramRead16(s, a[9]);
    const std::int32_t apf2 = out - mul(vApf2, apf2Src);
    if (write)
        ramWrite16(s, a[13], static_cast<std::int16_t>(clamp16(apf2)));
    out = clamp16(apf2Src + mul(vApf2, apf2));

    r.up[side][f] = r.up[side][f + 64] = static_cast<std::int16_t>(out);
    r.up[side ^ 1][f] = r.up[side ^ 1][f + 64] = 0;
    const Stereo res{clamp16(revDot(r.up[0] + w0) >> 14), clamp16(revDot(r.up[1] + w0) >> 14)};
    r.fir = (f + 1u) & 63u;
    if (side == 1) {
        const std::int64_t next = static_cast<std::int64_t>(r.pos) + 1;
        r.pos = static_cast<std::uint32_t>(next < size ? next : next % size);
    }
    return res;
}

// Core mix (gates per MMIX, PCSX2 bit map): dry sum plus the reverb of the wet sum at EVOL. The
// output areas get the sums before the host volume gains (rawDry / rawWet).
inline Stereo coreMix(State& s, int c, Stereo dry, Stereo wet, Stereo rawDry, Stereo rawWet, Stereo input, Stereo ext) {
    Core& k = s.core[c];
    const std::uint32_t m = k.mmix & (c == 0 ? 0xFF0u : 0xFFFu);
    dry = {clamp16(dry.l), clamp16(dry.r)};
    wet = {clamp16(wet.l), clamp16(wet.r)};
    const std::uint32_t base = c == 0 ? 0x2000u : 0x3000u;
    ramWrite16(s, base + 2 * s.outPos, static_cast<std::int16_t>(clamp16(rawDry.l)));
    ramWrite16(s, base + 0x400u + 2 * s.outPos, static_cast<std::int16_t>(clamp16(rawDry.r)));
    ramWrite16(s, base + 0x800u + 2 * s.outPos, static_cast<std::int16_t>(clamp16(rawWet.l)));
    ramWrite16(s, base + 0xC00u + 2 * s.outPos, static_cast<std::int16_t>(clamp16(rawWet.r)));
    Stereo td;
    td.l = ((m & MMIX_MINL) ? input.l : 0) + ((m & MMIX_MSNDL) ? dry.l : 0) + ((m & MMIX_SINL) ? ext.l : 0);
    td.r = ((m & MMIX_MINR) ? input.r : 0) + ((m & MMIX_MSNDR) ? dry.r : 0) + ((m & MMIX_SINR) ? ext.r : 0);
    Stereo tw;
    tw.l = ((m & MMIX_MINWL) ? input.l : 0) + ((m & MMIX_MSNDWL) ? wet.l : 0) + ((m & MMIX_SINWL) ? ext.l : 0);
    tw.r = ((m & MMIX_MINWR) ? input.r : 0) + ((m & MMIX_MSNDWR) ? wet.r : 0) + ((m & MMIX_SINWR) ? ext.r : 0);
    const Stereo rev = applyGain(reverbTick(s, k, tw), s.gain[kGainReverb]);
    return {td.l + ((rev.l * k.evol[0]) >> 15), td.r + ((rev.r * k.evol[1]) >> 15)};
}

// The voice outputs gated into a core's dry (VMIXL/VMIXR) and wet (VMIXEL/VMIXER) sums.
inline void voiceSums(const Core& k, const Stereo* v, Stereo& dry, Stereo& wet) {
#if AOM_SPU2_SIMD == 1
    // Two voices a step, lanes (l, r) of voice 2n and of 2n + 1; lane bit 0 holds the voice's gate.
    __m128i gd = _mm_set_epi32(static_cast<int>(k.vmixr >> 1), static_cast<int>(k.vmixl >> 1),
                               static_cast<int>(k.vmixr), static_cast<int>(k.vmixl));
    __m128i gw = _mm_set_epi32(static_cast<int>(k.vmixer >> 1), static_cast<int>(k.vmixel >> 1),
                               static_cast<int>(k.vmixer), static_cast<int>(k.vmixel));
    __m128i ad = _mm_setzero_si128(), aw = _mm_setzero_si128();
    for (int vi = 0; vi < kVoices; vi += 2) {
        const __m128i o = _mm_loadu_si128(reinterpret_cast<const __m128i*>(v + vi));
        ad = _mm_add_epi32(ad, _mm_and_si128(o, _mm_srai_epi32(_mm_slli_epi32(gd, 31), 31)));
        aw = _mm_add_epi32(aw, _mm_and_si128(o, _mm_srai_epi32(_mm_slli_epi32(gw, 31), 31)));
        gd = _mm_srli_epi32(gd, 2);
        gw = _mm_srli_epi32(gw, 2);
    }
    ad = _mm_add_epi32(ad, _mm_unpackhi_epi64(ad, ad));
    aw = _mm_add_epi32(aw, _mm_unpackhi_epi64(aw, aw));
    dry.l += _mm_cvtsi128_si32(ad);
    dry.r += _mm_cvtsi128_si32(_mm_shuffle_epi32(ad, _MM_SHUFFLE(1, 1, 1, 1)));
    wet.l += _mm_cvtsi128_si32(aw);
    wet.r += _mm_cvtsi128_si32(_mm_shuffle_epi32(aw, _MM_SHUFFLE(1, 1, 1, 1)));
#elif AOM_SPU2_SIMD == 2
    const std::uint32_t d[4] = {k.vmixl, k.vmixr, k.vmixl >> 1, k.vmixr >> 1};
    const std::uint32_t w[4] = {k.vmixel, k.vmixer, k.vmixel >> 1, k.vmixer >> 1};
    uint32x4_t gd = vld1q_u32(d), gw = vld1q_u32(w);
    const uint32x4_t one = vdupq_n_u32(1);
    int32x4_t ad = vdupq_n_s32(0), aw = vdupq_n_s32(0);
    for (int vi = 0; vi < kVoices; vi += 2) {
        const int32x4_t o = vld1q_s32(&v[vi].l);
        ad = vaddq_s32(ad, vandq_s32(o, vreinterpretq_s32_u32(vtstq_u32(gd, one))));
        aw = vaddq_s32(aw, vandq_s32(o, vreinterpretq_s32_u32(vtstq_u32(gw, one))));
        gd = vshrq_n_u32(gd, 2);
        gw = vshrq_n_u32(gw, 2);
    }
    const int32x2_t sd = vadd_s32(vget_low_s32(ad), vget_high_s32(ad));
    const int32x2_t sw = vadd_s32(vget_low_s32(aw), vget_high_s32(aw));
    dry.l += vget_lane_s32(sd, 0);
    dry.r += vget_lane_s32(sd, 1);
    wet.l += vget_lane_s32(sw, 0);
    wet.r += vget_lane_s32(sw, 1);
#else
    for (int vi = 0; vi < kVoices; ++vi) {
        const std::uint32_t bit = 1u << vi;
        dry.l += (k.vmixl & bit) ? v[vi].l : 0;
        dry.r += (k.vmixr & bit) ? v[vi].r : 0;
        wet.l += (k.vmixel & bit) ? v[vi].l : 0;
        wet.r += (k.vmixer & bit) ? v[vi].r : 0;
    }
#endif
}

inline void tick(std::int16_t* outFrame) {
    State& s = state();
    for (int c = 0; c < kCores; ++c) {
        Core& k = s.core[c];
        const std::uint32_t koff = k.pendingKoff, kon = k.pendingKon;
        if ((koff | kon) == 0)
            continue;
        k.pendingKoff = k.pendingKon = 0;
        for (int vi = 0; vi < kVoices; ++vi) {
            Voice& v = k.voice[vi];
            if ((koff & (1u << vi)) && k.phase[vi] != kOff) {
                k.phase[vi] = kRelease;
                v.envCounter.wait = 0;
            }
            if (kon & (1u << vi)) {
                keyOn(k, vi);
                v.category = s.classify ? s.classify(c, vi) : kCatEffects;
            }
        }
    }
    if (s.outPos == 0x100u || s.outPos == 0u) {
        for (int c = 0; c < kCores; ++c)
            admaFill(c, s.outPos == 0x100u ? 0u : 1u);
    }
    Stereo input[kCores];
    for (int c = 0; c < kCores; ++c) {
        const std::uint32_t areaL = 0x4000u + static_cast<std::uint32_t>(c) * 0x800u + 2u * s.outPos;
        irqCheckRange(s, areaL, 2);
        const Core& k = s.core[c];
        input[c] = {(ramRead16(s, areaL) * k.bvol[0]) >> 15, (ramRead16(s, areaL + 0x400u) * k.bvol[1]) >> 15};
        input[c] = applyGain(input[c], s.gain[kGainMusic]);
    }
    const std::int32_t catGain[3] = {s.gain[kGainEffects], s.gain[kGainMusic], s.gain[kGainAmbience]};
    const bool unity = catGain[0] == kGainUnity && catGain[1] == kGainUnity && catGain[2] == kGainUnity;
    Stereo dry[kCores], wet[kCores], rawDry[kCores], rawWet[kCores];
    for (int c = 0; c < kCores; ++c) {
        Core& k = s.core[c];
        noiseTick(k);
        Stereo vout[kVoices];
        voicesTick(s, k, vout);
        voiceSums(k, vout, rawDry[c], rawWet[c]);
        if (unity) {
            dry[c] = rawDry[c];
            wet[c] = rawWet[c];
        } else {
            for (int vi = 0; vi < kVoices; ++vi)
                vout[vi] = applyGain(vout[vi], catGain[k.voice[vi].category]);
            voiceSums(k, vout, dry[c], wet[c]);
        }
        const std::uint32_t vbase = c == 0 ? 0x800u : 0x1800u;
        ramWrite16(s, vbase + 2 * s.outPos, static_cast<std::int16_t>(k.outx[1]));
        ramWrite16(s, vbase + 0x400u + 2 * s.outPos, static_cast<std::int16_t>(k.outx[3]));
        k.mvol[0].tick();
        k.mvol[1].tick();
    }
    Stereo ext = coreMix(s, 0, dry[0], wet[0], rawDry[0], rawWet[0], input[0], {});
    ext = {(clamp16(ext.l) * s.core[0].mvol[0].level) >> 15, (clamp16(ext.r) * s.core[0].mvol[1].level) >> 15};
    ramWrite16(s, 0x1000u + 2 * s.outPos, static_cast<std::int16_t>(ext.l));
    ramWrite16(s, 0x1400u + 2 * s.outPos, static_cast<std::int16_t>(ext.r));
    ext = {(ext.l * s.core[1].avol[0]) >> 15, (ext.r * s.core[1].avol[1]) >> 15};
    Stereo out = coreMix(s, 1, dry[1], wet[1], rawDry[1], rawWet[1], input[1], ext);
    out = {(clamp16(out.l) * s.core[1].mvol[0].level) >> 15, (clamp16(out.r) * s.core[1].mvol[1].level) >> 15};
    out = applyGain(out, s.gain[kGainMaster]);
    outFrame[0] = static_cast<std::int16_t>(clamp16(out.l));
    outFrame[1] = static_cast<std::int16_t>(clamp16(out.r));
    s.outPos = (s.outPos + 1u) & 0x1FFu;
    ++s.ticks;
    dispatchPending(s);
}

// Advances the SPU2 by `frames` output samples on the caller's thread; dst (2 x frames) may be null.
inline void advance(int frames, std::int16_t* dst = nullptr) {
    State& s = state();
    if (s.gainSource)
        s.gainSource(s.gain);
    std::int16_t chunk[2 * 256];
    while (frames > 0) {
        const int n = std::min(frames, 256);
        for (int i = 0; i < n; ++i)
            tick(chunk + 2 * i);
        if (s.extraMix)
            s.extraMix(chunk, n, s.gain);
        if (dst) {
            std::memcpy(dst, chunk, sizeof(std::int16_t) * 2u * static_cast<std::size_t>(n));
            dst += 2 * n;
        }
        if (s.sink)
            s.sink(chunk, n, s.sinkUser);
        frames -= n;
    }
}

// One field: NTSC 1001/60000 s = 800.8 samples (the remainder carried exactly), PAL 1/50 s = 960.
inline int advanceField(bool pal = false, std::int16_t* dst = nullptr) {
    State& s = state();
    if (s.hold)
        return 0;
    s.fieldRem += pal ? 57600u : 48048u;
    const int n = static_cast<int>(s.fieldRem / 60u);
    s.fieldRem %= 60u;
    advance(n, dst);
    return n;
}

// libsd entry encodings (SD_VP_*, SD_P_*, SD_S_*, SD_A_*, SD_VA_*, SD_CORE_*, SD_TRANS_*) without the
// SD_ prefix, so they cannot collide with libsd.h macros; values as PS2SDK libsd-common.h and the
// driver map. entry = reg | (voice << 1) | core.
namespace sd {
constexpr std::uint16_t CORE_0 = 0, CORE_1 = 1;
constexpr std::uint16_t VP_VOLL = 0x0000, VP_VOLR = 0x0100, VP_PITCH = 0x0200, VP_ADSR1 = 0x0300, VP_ADSR2 = 0x0400,
                        VP_ENVX = 0x0500, VP_VOLXL = 0x0600, VP_VOLXR = 0x0700;
constexpr std::uint16_t P_MMIX = 0x0800, P_MVOLL = 0x0980, P_MVOLR = 0x0A80, P_EVOLL = 0x0B80, P_EVOLR = 0x0C80,
                        P_AVOLL = 0x0D80, P_AVOLR = 0x0E80, P_BVOLL = 0x0F80, P_BVOLR = 0x1080, P_MVOLXL = 0x1180,
                        P_MVOLXR = 0x1280;
constexpr std::uint16_t S_PMON = 0x1300, S_NON = 0x1400, S_KON = 0x1500, S_KOFF = 0x1600, S_ENDX = 0x1700,
                        S_VMIXL = 0x1800, S_VMIXEL = 0x1900, S_VMIXR = 0x1A00, S_VMIXER = 0x1B00;
constexpr std::uint16_t A_ESA = 0x1C00, A_EEA = 0x1D00, A_TSA = 0x1E00, A_IRQA = 0x1F00;
constexpr std::uint16_t VA_SSA = 0x2040, VA_LSAX = 0x2140, VA_NAX = 0x2240;
constexpr std::uint16_t CORE_EFFECT_ENABLE = 0x2, CORE_IRQ_ENABLE = 0x4, CORE_MUTE_ENABLE = 0x6, CORE_NOISE_CLK = 0x8,
                        CORE_SPDIF_MODE = 0xA;
constexpr std::uint16_t TRANS_MODE_WRITE = 0, TRANS_MODE_READ = 1, TRANS_MODE_STOP = 2, TRANS_MODE_WRITE_FROM = 3,
                        TRANS_LOOP = 0x10, TRANS_BY_DMA = 0, TRANS_BY_IO = 8;
constexpr std::int16_t TRANS_STATUS_CHECK = 0, TRANS_STATUS_WAIT = 1;
constexpr inline std::uint16_t VOICE(int core, int voice) {
    return static_cast<std::uint16_t>(core | (voice << 1));
}
}  // namespace sd
}  // namespace spu2

// libsd host equivalent, defined with the standard libsd.h signatures for the IOP driver port.
using sceSdTransIntrHandler = int (*)(int channel, void* arg);
using sceSdSpu2IntrHandler = int (*)(int coreBit, void* arg);

struct sceSdEffectAttr {
    int core;
    int mode;
    short depth_L;
    short depth_R;
    int delay;
    int feedback;
};

inline void sceSdSetParam(std::uint16_t entry, std::uint16_t value) {
    spu2::Core& k = spu2::state().core[entry & 1];
    const int slot = (entry >> 1) & 0x1F, vi = slot < spu2::kVoices ? slot : 0;
    spu2::Voice& v = k.voice[vi];
    switch ((entry >> 8) & 0xFF) {
    case spu2::sd::VP_VOLL >> 8:
        spu2::writeVoiceVolume(k, vi, 0, value);
        break;
    case spu2::sd::VP_VOLR >> 8:
        spu2::writeVoiceVolume(k, vi, 1, value);
        break;
    case spu2::sd::VP_PITCH >> 8:
        k.pitch[vi] = value;
        break;
    case spu2::sd::VP_ADSR1 >> 8:
        v.adsr1 = value;
        break;
    case spu2::sd::VP_ADSR2 >> 8:
        v.adsr2 = value;
        break;
    case spu2::sd::VP_ENVX >> 8:
        k.env[vi] = static_cast<std::int16_t>(value);
        break;
    case spu2::sd::VP_VOLXL >> 8:
        v.vol[0].level = static_cast<std::int16_t>(value);
        break;
    case spu2::sd::VP_VOLXR >> 8:
        v.vol[1].level = static_cast<std::int16_t>(value);
        break;
    case spu2::sd::P_MMIX >> 8:
        k.mmix = value;
        break;
    case spu2::sd::P_MVOLL >> 8:
        k.mvol[0].write(value);
        break;
    case spu2::sd::P_MVOLR >> 8:
        k.mvol[1].write(value);
        break;
    case spu2::sd::P_EVOLL >> 8:
        k.evol[0] = static_cast<std::int16_t>(value);
        break;
    case spu2::sd::P_EVOLR >> 8:
        k.evol[1] = static_cast<std::int16_t>(value);
        break;
    case spu2::sd::P_AVOLL >> 8:
        k.avol[0] = static_cast<std::int16_t>(value);
        break;
    case spu2::sd::P_AVOLR >> 8:
        k.avol[1] = static_cast<std::int16_t>(value);
        break;
    case spu2::sd::P_BVOLL >> 8:
        k.bvol[0] = static_cast<std::int16_t>(value);
        break;
    case spu2::sd::P_BVOLR >> 8:
        k.bvol[1] = static_cast<std::int16_t>(value);
        break;
    case spu2::sd::P_MVOLXL >> 8:
        k.mvol[0].level = static_cast<std::int16_t>(value);
        break;
    case spu2::sd::P_MVOLXR >> 8:
        k.mvol[1].level = static_cast<std::int16_t>(value);
        break;
    default:
        break;
    }
}

inline std::uint16_t sceSdGetParam(std::uint16_t entry) {
    const spu2::Core& k = spu2::state().core[entry & 1];
    const int slot = (entry >> 1) & 0x1F, vi = slot < spu2::kVoices ? slot : 0;
    const spu2::Voice& v = k.voice[vi];
    auto u = [](std::int32_t x) { return static_cast<std::uint16_t>(x); };
    switch ((entry >> 8) & 0xFF) {
    case spu2::sd::VP_VOLL >> 8:
        return v.vol[0].reg;
    case spu2::sd::VP_VOLR >> 8:
        return v.vol[1].reg;
    case spu2::sd::VP_PITCH >> 8:
        return k.pitch[vi];
    case spu2::sd::VP_ADSR1 >> 8:
        return v.adsr1;
    case spu2::sd::VP_ADSR2 >> 8:
        return v.adsr2;
    case spu2::sd::VP_ENVX >> 8:
        return u(k.env[vi]);
    case spu2::sd::VP_VOLXL >> 8:
        return u(v.vol[0].level);
    case spu2::sd::VP_VOLXR >> 8:
        return u(v.vol[1].level);
    case spu2::sd::P_MMIX >> 8:
        return k.mmix;
    case spu2::sd::P_MVOLL >> 8:
        return k.mvol[0].reg;
    case spu2::sd::P_MVOLR >> 8:
        return k.mvol[1].reg;
    case spu2::sd::P_EVOLL >> 8:
        return u(k.evol[0]);
    case spu2::sd::P_EVOLR >> 8:
        return u(k.evol[1]);
    case spu2::sd::P_AVOLL >> 8:
        return u(k.avol[0]);
    case spu2::sd::P_AVOLR >> 8:
        return u(k.avol[1]);
    case spu2::sd::P_BVOLL >> 8:
        return u(k.bvol[0]);
    case spu2::sd::P_BVOLR >> 8:
        return u(k.bvol[1]);
    case spu2::sd::P_MVOLXL >> 8:
        return u(k.mvol[0].level);
    case spu2::sd::P_MVOLXR >> 8:
        return u(k.mvol[1].level);
    default:
        return 0;
    }
}

// UNRECOVERABLE: what a write to ENDX does on SPU2 (PSX-SPX: overwritten by hardware). CHOICE: it
// clears ENDX. Tie-breaker: PCSX2's register write clears it; reading it back is the only use.
inline void sceSdSetSwitch(std::uint16_t entry, std::uint32_t value) {
    spu2::Core& k = spu2::state().core[entry & 1];
    value &= 0xFFFFFFu;
    switch ((entry >> 8) & 0xFF) {
    case spu2::sd::S_PMON >> 8:
        k.pmon = value;
        break;
    case spu2::sd::S_NON >> 8:
        k.non = value;
        break;
    case spu2::sd::S_KON >> 8:
        k.pendingKon |= value;
        break;
    case spu2::sd::S_KOFF >> 8:
        k.pendingKoff |= value;
        break;
    case spu2::sd::S_ENDX >> 8:
        k.endx = 0;
        break;
    case spu2::sd::S_VMIXL >> 8:
        k.vmixl = value;
        break;
    case spu2::sd::S_VMIXEL >> 8:
        k.vmixel = value;
        break;
    case spu2::sd::S_VMIXR >> 8:
        k.vmixr = value;
        break;
    case spu2::sd::S_VMIXER >> 8:
        k.vmixer = value;
        break;
    default:
        break;
    }
}

inline std::uint32_t sceSdGetSwitch(std::uint16_t entry) {
    const spu2::Core& k = spu2::state().core[entry & 1];
    switch ((entry >> 8) & 0xFF) {
    case spu2::sd::S_PMON >> 8:
        return k.pmon;
    case spu2::sd::S_NON >> 8:
        return k.non;
    case spu2::sd::S_KON >> 8:
        return k.pendingKon;
    case spu2::sd::S_KOFF >> 8:
        return k.pendingKoff;
    case spu2::sd::S_ENDX >> 8:
        return k.endx;
    case spu2::sd::S_VMIXL >> 8:
        return k.vmixl;
    case spu2::sd::S_VMIXEL >> 8:
        return k.vmixel;
    case spu2::sd::S_VMIXR >> 8:
        return k.vmixr;
    case spu2::sd::S_VMIXER >> 8:
        return k.vmixer;
    default:
        return 0;
    }
}

// Byte addresses; libsd stores (hi = val >> 17, lo = (val >> 1) & 0xFFF8), so 16-byte units.
inline void sceSdSetAddr(std::uint16_t entry, std::uint32_t value) {
    spu2::Core& k = spu2::state().core[entry & 1];
    const int vi = (entry >> 1) & 0x1F;
    spu2::Voice& v = k.voice[vi < spu2::kVoices ? vi : 0];
    const std::uint32_t a = value & spu2::kRamMask & ~0xFu;  // 0x1FFFF0 on the console (kPs2RamBytes)
    switch ((entry >> 8) & 0xFF) {
    case spu2::sd::A_ESA >> 8:
        k.esa = a;
        break;
    case spu2::sd::A_EEA >> 8:
        k.eea = (value & 0x1E0000u) | 0x1FFFFu;
        break;
    case spu2::sd::A_TSA >> 8:
        k.tsa = a;
        break;
    case spu2::sd::A_IRQA >> 8:
        k.irqa = a;
        break;
    case spu2::sd::VA_SSA >> 8:
        v.ssa = a;
        break;
    case spu2::sd::VA_LSAX >> 8:
        v.lsa = a;
        v.lsaWritten = true;
        break;
    case spu2::sd::VA_NAX >> 8:
        v.nax = a;
        break;
    default:
        break;
    }
}

inline std::uint32_t sceSdGetAddr(std::uint16_t entry) {
    const spu2::Core& k = spu2::state().core[entry & 1];
    const int vi = (entry >> 1) & 0x1F;
    const spu2::Voice& v = k.voice[vi < spu2::kVoices ? vi : 0];
    switch ((entry >> 8) & 0xFF) {
    case spu2::sd::A_ESA >> 8:
        return k.esa;
    case spu2::sd::A_EEA >> 8:
        return k.eea;
    case spu2::sd::A_TSA >> 8:
        return k.tsa;
    case spu2::sd::A_IRQA >> 8:
        return k.irqa;
    case spu2::sd::VA_SSA >> 8:
        return v.ssa;
    case spu2::sd::VA_LSAX >> 8:
        return v.lsa;
    case spu2::sd::VA_NAX >> 8:
        return v.nax & ~15u;
    default:
        return 0;
    }
}

// Attribute bits per FREESD's CoreAttrShifts: effect 7, irq 6, mute 14, noise clock 8-13.
inline void sceSdSetCoreAttr(std::uint16_t entry, std::uint16_t value) {
    spu2::Core& k = spu2::state().core[entry & 1];
    switch (entry & ~1) {
    case spu2::sd::CORE_EFFECT_ENABLE:
        k.attr = static_cast<std::uint16_t>((k.attr & ~spu2::ATTR_EFFECT_ENABLE) | ((value & 1) << 7));
        break;
    case spu2::sd::CORE_IRQ_ENABLE:
        k.attr = static_cast<std::uint16_t>((k.attr & ~spu2::ATTR_IRQ_ENABLE) | ((value & 1) << 6));
        break;
    case spu2::sd::CORE_MUTE_ENABLE:
        k.attr = static_cast<std::uint16_t>((k.attr & ~spu2::ATTR_MUTE) | ((value & 1) << 14));
        break;
    case spu2::sd::CORE_NOISE_CLK:
        k.attr = static_cast<std::uint16_t>((k.attr & ~(spu2::ATTR_NOISE_CLK_MASK << spu2::ATTR_NOISE_CLK_SHIFT)) |
                                            ((value & spu2::ATTR_NOISE_CLK_MASK) << spu2::ATTR_NOISE_CLK_SHIFT));
        break;
    case spu2::sd::CORE_SPDIF_MODE:
        k.spdif = value;
        break;
    default:
        break;
    }
}

inline std::uint16_t sceSdGetCoreAttr(std::uint16_t entry) {
    const spu2::Core& k = spu2::state().core[entry & 1];
    switch (entry & ~1) {
    case spu2::sd::CORE_EFFECT_ENABLE:
        return (k.attr >> 7) & 1;
    case spu2::sd::CORE_IRQ_ENABLE:
        return (k.attr >> 6) & 1;
    case spu2::sd::CORE_MUTE_ENABLE:
        return (k.attr >> 14) & 1;
    case spu2::sd::CORE_NOISE_CLK:
        return (k.attr >> spu2::ATTR_NOISE_CLK_SHIFT) & spu2::ATTR_NOISE_CLK_MASK;
    case spu2::sd::CORE_SPDIF_MODE:
        return k.spdif;
    default:
        return 0;
    }
}

// LIBSD.IRX 0x0660: zero DMA writes over the mode's
// work area below EEA. The DMA is immediate here, so no transfer handler runs, as libsd's nulled ones.
inline int sceSdClearEffectWorkArea(int core, int channel, int effectMode) {
    static const std::uint8_t zeros[1024] = {};
    const int mode = effectMode & 0xFF;
    if (mode >= 10)
        return -100;
    if (mode == 0)
        return 0;
    spu2::State& s = spu2::state();
    if (s.core[channel & 1].adma.active)
        return -210;
    const std::uint32_t eea = s.core[core & 1].eea;
    std::uint32_t bytes = spu2::kEffectSize[mode] * 8u;
    std::uint32_t start = (eea - (bytes - 1u)) >> 1;
    if (bytes & 0x3Fu) {
        bytes &= ~0x3Fu;
        spu2::ramWrite(start * 2u, zeros, 64u);
        start = (eea - (bytes - 1u)) >> 1;
    }
    for (;;) {
        const std::uint32_t n = std::min(bytes, 1024u);
        spu2::ramWrite(start * 2u, zeros, n);
        if (bytes <= 1024u)
            break;
        bytes -= 1024u;
        start += 512u;
    }
    return 0;
}

// LIBSD.IRX 0x0C2C: preset registers, ECHO/DELAY rewrite, EVOL = depth, ESA = EEA - size + 1, and the
// work-area clear for mode & 0x100 (the old mode's area first, only while effects are on).
inline int sceSdSetEffectAttr(int core, sceSdEffectAttr* attr) {
    spu2::Core& k = spu2::state().core[core & 1];
    int mode = attr->mode;
    const bool clear = (mode & 0x100) != 0;
    const int oldMode = k.effect.mode, channel = (mode & 0x200) != 0 ? 1 : 0;
    mode &= 0xFF;
    if (mode >= 10)
        return -100;
    k.effect.mode = mode;
    const std::uint32_t esa = (k.eea - (spu2::kEffectSize[mode] * 8u - 1u)) & spu2::kRamMask;
    std::uint16_t reg[spu2::kRevRegs];
    std::memcpy(reg, spu2::kEffectPreset[mode], sizeof(reg));
    k.effect.delay = mode == 7 || mode == 8 ? 0x80 : 0;
    k.effect.feedback = mode == 7 ? 0x80 : 0;
    if (mode == 7 || mode == 8) {
        k.effect.delay = attr->delay;
        const int d = attr->delay + 1;
        auto u = [](int v) { return static_cast<std::uint16_t>(v); };
        reg[spu2::kMLSame] = u(d * 64 - reg[spu2::kDApf1]);
        reg[spu2::kMRSame] = u(d * 32 - reg[spu2::kDApf2]);
        reg[spu2::kDLSame] = u(reg[spu2::kDRSame] + d * 32);
        reg[spu2::kMLComb1] = u(reg[spu2::kMRComb1] + d * 32);
        reg[spu2::kMLApf1] = u(reg[spu2::kMLApf2] + d * 32);
        reg[spu2::kMRApf1] = u(reg[spu2::kMRApf2] + d * 32);
        k.effect.feedback = attr->feedback;
        reg[spu2::kVWall] = u(attr->feedback * 258);
    }
    const bool wasOn = (k.attr & spu2::ATTR_EFFECT_ENABLE) != 0;
    if (wasOn && clear) {
        const int rc = sceSdClearEffectWorkArea(core, channel, oldMode);
        if (rc < 0)
            return rc;
    }
    k.evol[0] = attr->depth_L;
    k.evol[1] = attr->depth_R;
    for (int i = 0; i < spu2::kRevRegs; ++i)
        k.rev.reg[i] = spu2::revIsAddr(i) ? static_cast<std::uint32_t>(reg[i]) << 2 : reg[i];
    k.esa = esa;
    const int rc = clear ? sceSdClearEffectWorkArea(core, channel, mode) : 0;
    if (std::getenv("AOM_SPU2_FXLOG") != nullptr)
        std::fprintf(stderr, "[spu2-fx] core %d mode 0x%X depth %d/%d delay %d feedback %d esa 0x%X eea 0x%X rc %d\n",
                     core, static_cast<unsigned>(attr->mode), attr->depth_L, attr->depth_R, attr->delay, attr->feedback,
                     esa, k.eea, rc);
    return rc;
}

// LIBSD.IRX 0x0BBC: the depth is read back from EVOL.
inline void sceSdGetEffectAttr(int core, sceSdEffectAttr* attr) {
    const spu2::Core& k = spu2::state().core[core & 1];
    attr->core = core;
    attr->mode = k.effect.mode;
    attr->delay = k.effect.delay;
    attr->feedback = k.effect.feedback;
    attr->depth_L = k.evol[0];
    attr->depth_R = k.evol[1];
}

// The DMA completes at once (in 64-byte units); the transfer handler runs at the next mixer tick.
inline int sceSdVoiceTrans(std::int16_t chan, std::uint16_t mode, std::uint8_t* iopAddr, std::uint32_t spuAddr,
                           std::uint32_t size) {
    spu2::State& s = spu2::state();
    spu2::Core& k = s.core[chan & 1];
    const std::uint32_t bytes = (mode & spu2::sd::TRANS_BY_IO) ? size : (size + 63u) & ~63u;
    if (size == 0)
        return -100;
    if (k.adma.active)
        return -210;
    std::uint8_t* const iop = s.iop ? s.iop(reinterpret_cast<std::uintptr_t>(iopAddr), bytes) : nullptr;
    if (!iop)
        return -1;
    switch (mode & 3) {
    case spu2::sd::TRANS_MODE_WRITE:
        spu2::ramWrite(spuAddr, iop, bytes);
        break;
    case spu2::sd::TRANS_MODE_READ:
        for (std::uint32_t i = 0; i < bytes; ++i)
            iop[i] = s.ram[(spuAddr + i) & spu2::kRamMask];
        break;
    default:
        return -1;
    }
    if ((mode & spu2::sd::TRANS_BY_IO) == 0)
        k.transPending = true;
    return static_cast<int>(size);
}

inline std::uint32_t sceSdVoiceTransStatus(std::int16_t, std::int16_t) {
    return 1;
}

inline std::uint32_t blockTransStatusWord(const spu2::BlockTrans& t) {
    const std::uintptr_t addr = t.active ? t.iopBase + t.buff * t.half + t.offset : 0u;
    return (t.buff << 24) | static_cast<std::uint32_t>(addr & 0xFFFFFFu);
}

// Write (auto-DMA ADMA input) only: with spu2::sd::TRANS_LOOP `size` is the whole ring, two halves.
inline int sceSdBlockTrans(std::int16_t chan, std::uint16_t mode, std::uint8_t* iopAddr, std::uint32_t size, ...) {
    spu2::Core& k = spu2::state().core[chan & 1];
    spu2::BlockTrans& t = k.adma;
    const std::uint32_t dir = mode & 3;
    if (dir == spu2::sd::TRANS_MODE_STOP) {
        const std::uint32_t w = blockTransStatusWord(t);
        t.active = false;
        return static_cast<int>(w);
    }
    if (dir != spu2::sd::TRANS_MODE_WRITE && dir != spu2::sd::TRANS_MODE_WRITE_FROM)
        return -1;
    if (t.active)
        return -210;
    const bool loop = (mode & spu2::sd::TRANS_LOOP) != 0;
    const std::uint32_t half = loop ? size / 2u : size;
    std::uint32_t buff = 0, offset = 0;
    std::uint8_t* startAddr = nullptr;
    if (dir == spu2::sd::TRANS_MODE_WRITE_FROM) {
        std::va_list ap;
        va_start(ap, size);
        startAddr = va_arg(ap, std::uint8_t*);
        va_end(ap);
    }
    if (startAddr != nullptr) {
        offset = static_cast<std::uint32_t>(startAddr - iopAddr);
        if (offset > half) {
            if (!loop)
                return -1;
            offset -= half;
            buff = 1;
        }
        if (offset & 1023u)
            offset = (offset & ~1023u) + 1024u;
    }
    t = {true, loop, reinterpret_cast<std::uintptr_t>(iopAddr), half, offset, buff};
    return 0;
}

inline std::uint32_t sceSdBlockTransStatus(std::int16_t chan, std::int16_t) {
    return blockTransStatusWord(spu2::state().core[chan & 1].adma);
}

inline sceSdTransIntrHandler sceSdSetTransIntrHandler(int chan, sceSdTransIntrHandler func, void* arg) {
    spu2::Core& k = spu2::state().core[chan & 1];
    const sceSdTransIntrHandler old = k.transHandler;
    k.transHandler = func;
    k.transArg = arg;
    return old;
}

inline sceSdSpu2IntrHandler sceSdSetSpu2IntrHandler(sceSdSpu2IntrHandler func, void* arg) {
    spu2::State& s = spu2::state();
    const sceSdSpu2IntrHandler old = s.spu2Handler;
    s.spu2Handler = func;
    s.spu2Arg = arg;
    return old;
}

// FREESD sceSdInit: Reset, InitVoices, InitCoreVolume. LIBSD.IRX cold-resets when flag & 0xF == 0;
// a hot init keeps the volumes and the effect area.
inline int sceSdInit(int flag) {
    spu2::State& s = spu2::state();
    flag = (flag & 0xF) == 0 ? 0 : 1;
    for (int c = 0; c < spu2::kCores; ++c) {
        spu2::Core& k = s.core[c];
        k.transHandler = nullptr;
        k.transArg = nullptr;
        k.transPending = false;
        k.adma = {};
        k.effect = {};
        if (flag == 0) {
            k.attr = 0x8000;
            k.mvol[0].write(0);
            k.mvol[1].write(0);
            for (spu2::EnvPhase& phase : k.phase)
                phase = spu2::kOff;
        }
    }
    if (flag == 0) {
        s.core[1].pmon = 0;
        s.core[1].non = 0;
    }
    s.spu2Handler = nullptr;
    s.spu2Arg = nullptr;
    s.irqPending = 0;

    std::uint8_t block[32] = {};  // FREESD VoiceDataInit: eight halfwords 0x0707, eight zero
    std::memset(block, 0x07, 16);
    spu2::ramWrite(0x5000u, block, 32);
    for (int c = 0; c < spu2::kCores; ++c) {
        spu2::Core& k = s.core[c];
        for (int vi = 0; vi < spu2::kVoices; ++vi) {
            spu2::Voice& v = k.voice[vi];
            spu2::writeVoiceVolume(k, vi, 0, 0);
            spu2::writeVoiceVolume(k, vi, 1, 0);
            k.pitch[vi] = 0x3FFF;
            v.adsr1 = 0;
            v.adsr2 = 0;
            v.ssa = 0x5000u;
            spu2::keyOn(k, vi);
            k.phase[vi] = spu2::kRelease;
        }
        k.pendingKon = k.pendingKoff = 0;
        k.endx = 0;

        k.attr = static_cast<std::uint16_t>(spu2::ATTR_CORE_ENABLE | spu2::ATTR_MUTE |
                                            (flag ? spu2::ATTR_EFFECT_ENABLE : 0) | (c == 1 ? 0x0001 : 0));
        k.vmixl = k.vmixr = k.vmixel = k.vmixer = 0xFFFFFFu;
        k.mmix = c == 0 ? 0xFF0 : 0xFFC;
        if (flag == 0) {
            k.mvol[0].write(0);
            k.mvol[1].write(0);
            k.evol[0] = k.evol[1] = 0;
            k.eea = (c == 0 ? 0xEu : 0xFu) << 17 | 0x1FFFFu;
        }
        k.avol[0] = k.avol[1] = c == 1 ? 0x7FFF : 0;
        k.bvol[0] = k.bvol[1] = 0;
    }
    return 0;
}

}  // namespace kernel
