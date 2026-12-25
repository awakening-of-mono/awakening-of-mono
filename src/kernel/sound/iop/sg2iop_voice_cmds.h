#pragma once
#include "sg2iop_rpc.h"

// SG2IOPM1 commands 0-21. Each handler reads its {id, p1, p2, p3} record through .bss 0x4C40 and
// takes no register arguments. A voice slot is core * 24 + v; libsd's voice entry is core | v << 1.
namespace kernel {

// Exact port of sg2iopCmdNop (PREVIEW SG2IOPM1 0x06E0)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdNop is hookable
inline void sg2iopCmdNop() {
    AOM_MOD_HOOK(sg2iopCmdNop);
}

// Exact port of sg2iopCmdSetVoiceVolume (PREVIEW SG2IOPM1 0x06FC)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetVoiceVolume is hookable
// A negative volume v becomes 32767 + v, written back into the record.
inline void sg2iopCmdSetVoiceVolume() {
    AOM_MOD_HOOK(sg2iopCmdSetVoiceVolume);
    std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    if (r[2] < 0)
        r[2] = static_cast<std::int32_t>(32767u - (0u - static_cast<std::uint32_t>(r[2])));  // 0x0748 subu
    if (r[3] < 0)
        r[3] = static_cast<std::int32_t>(32767u - (0u - static_cast<std::uint32_t>(r[3])));
    const std::uint16_t e = static_cast<std::uint16_t>((r[1] / 24) | ((r[1] % 24) << 1));
    sceSdSetParam(e, static_cast<std::uint16_t>(r[2]));
    sceSdSetParam(static_cast<std::uint16_t>(e | 0x0100), static_cast<std::uint16_t>(r[3]));
}

// Exact port of sg2iopCmdSetVoiceAdsr (PREVIEW SG2IOPM1 0x08E8)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetVoiceAdsr is hookable
inline void sg2iopCmdSetVoiceAdsr() {
    AOM_MOD_HOOK(sg2iopCmdSetVoiceAdsr);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    const std::uint16_t e = static_cast<std::uint16_t>((r[1] / 24) | ((r[1] % 24) << 1));
    sceSdSetParam(static_cast<std::uint16_t>(e | 0x0300), static_cast<std::uint16_t>(r[2]));
    sceSdSetParam(static_cast<std::uint16_t>(e | 0x0400), static_cast<std::uint16_t>(r[3]));
}

// Exact port of sg2iopCmdSetVoiceSsa (PREVIEW SG2IOPM1 0x0A44)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetVoiceSsa is hookable
inline void sg2iopCmdSetVoiceSsa() {
    AOM_MOD_HOOK(sg2iopCmdSetVoiceSsa);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    const std::uint16_t e = static_cast<std::uint16_t>((r[1] / 24) | ((r[1] % 24) << 1));
    sceSdSetAddr(static_cast<std::uint16_t>(e | 0x2040), static_cast<std::uint32_t>(r[2]));
}

// Exact port of sg2iopCmdSetVoicePitch (PREVIEW SG2IOPM1 0x0B04)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetVoicePitch is hookable
// p2 = {centre a, note b, fine c (signed), bend d} high to low, p3 = {range e, -, scale f (low 16)}.
// The bend term is `sra 2` (0x0C64), not a division: a negative product rounds down.
inline void sg2iopCmdSetVoicePitch() {
    AOM_MOD_HOOK(sg2iopCmdSetVoicePitch);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    const std::int32_t a = static_cast<std::int32_t>(static_cast<std::uint32_t>(r[2] & 0xFF000000) >> 24);
    const std::int32_t b = (r[2] & 0x00FF0000) >> 16;
    const std::int32_t c = static_cast<std::int8_t>((r[2] & 0xFF00) >> 8);
    const std::int32_t d = r[2] & 0xFF;
    const std::int32_t e = static_cast<std::int32_t>(static_cast<std::uint32_t>(r[3] & 0xFF000000) >> 24);
    const std::int32_t f = r[3] & 0xFFFF;
    std::uint32_t x;
    if (!(b < a)) {
        const std::int32_t q = (b - a) / 12;
        const std::int32_t i = ((b - a) - q * 12) * 16 + (((d - 64) * e) >> 2) + 208 + c;
        x = static_cast<std::uint32_t>(
                *iop::iopPtr<std::uint16_t>(sg2iopm1::at(0x46A0u + static_cast<std::uint32_t>(i) * 2u)))
            << (q & 31);
    } else {
        const std::int32_t q = (a - b) / 12;
        const std::int32_t i = (12 - ((a - b) - q * 12)) * 16 + (((d - 64) * e) >> 2) + 208 + c;
        x = static_cast<std::uint32_t>(
                *iop::iopPtr<std::uint16_t>(sg2iopm1::at(0x46A0u + static_cast<std::uint32_t>(i) * 2u))) >>
            ((q + 1) & 31);
    }
    x = (x * 441u) / 480u;  // 44.1 kHz samples on the 48 kHz SPU2
    x = (static_cast<std::uint32_t>(f) * x) >> 12;
    const std::uint16_t entry = static_cast<std::uint16_t>((r[1] / 24) | ((r[1] % 24) << 1));
    sceSdSetParam(static_cast<std::uint16_t>(entry | 0x0200), static_cast<std::uint16_t>(x));
}

// Exact port of sg2iopCmdSetCoreAttr (PREVIEW SG2IOPM1 0x0F04)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetCoreAttr is hookable
inline void sg2iopCmdSetCoreAttr() {
    AOM_MOD_HOOK(sg2iopCmdSetCoreAttr);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    switch (r[1]) {
    case sg2iopm1::kCoreAttrNoiseClock:
        sceSdSetCoreAttr(static_cast<std::uint16_t>((r[2] / 24) | 0x0008), static_cast<std::uint16_t>(r[3]));
        break;
    case sg2iopm1::kCoreAttrSpdifMode:
        sceSdSetCoreAttr(10, static_cast<std::uint16_t>(r[2]));
        break;
    default:
        break;
    }
}

// Exact port of sg2iopCmdSetMasterVolume (PREVIEW SG2IOPM1 0x0FDC)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetMasterVolume is hookable
inline void sg2iopCmdSetMasterVolume() {
    AOM_MOD_HOOK(sg2iopCmdSetMasterVolume);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    sceSdSetParam(static_cast<std::uint16_t>(static_cast<std::uint16_t>(r[1]) | 0x0980),
                  static_cast<std::uint16_t>(r[2]));
    sceSdSetParam(static_cast<std::uint16_t>(static_cast<std::uint16_t>(r[1]) | 0x0A80),
                  static_cast<std::uint16_t>(r[3]));
}

// Exact port of sg2iopCmdKeyOn (PREVIEW SG2IOPM1 0x1068)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdKeyOn is hookable
inline void sg2iopCmdKeyOn() {
    AOM_MOD_HOOK(sg2iopCmdKeyOn);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    sceSdSetSwitch(0x1500, static_cast<std::uint32_t>(r[2]));
    sceSdSetSwitch(0x1501, static_cast<std::uint32_t>(r[3]));
}

// Exact port of sg2iopCmdKeyOff (PREVIEW SG2IOPM1 0x10BC)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdKeyOff is hookable
inline void sg2iopCmdKeyOff() {
    AOM_MOD_HOOK(sg2iopCmdKeyOff);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    sceSdSetSwitch(0x1600, static_cast<std::uint32_t>(r[2]));
    sceSdSetSwitch(0x1601, static_cast<std::uint32_t>(r[3]));
}

// Exact port of sg2iopCmdSetEffectMix (PREVIEW SG2IOPM1 0x1110)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetEffectMix is hookable
// p2 is core 0's VMIXEL/VMIXER mask and p3 core 1's: Sg2DspEffectSetSwitch(core, enable) sends
// (9, 0, core, enable), so its core number lands in core 0's mask.
inline void sg2iopCmdSetEffectMix() {
    AOM_MOD_HOOK(sg2iopCmdSetEffectMix);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    sceSdSetSwitch(0x1900, static_cast<std::uint32_t>(r[2]));
    sceSdSetSwitch(0x1B00, static_cast<std::uint32_t>(r[2]));
    sceSdSetSwitch(0x1901, static_cast<std::uint32_t>(r[3]));
    sceSdSetSwitch(0x1B01, static_cast<std::uint32_t>(r[3]));
}

// Exact port of sg2iopCmdSetNoiseOn (PREVIEW SG2IOPM1 0x1194)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetNoiseOn is hookable
inline void sg2iopCmdSetNoiseOn() {
    AOM_MOD_HOOK(sg2iopCmdSetNoiseOn);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    sceSdSetSwitch(0x1400, static_cast<std::uint32_t>(r[2]));
    sceSdSetSwitch(0x1401, static_cast<std::uint32_t>(r[3]));
}

// Exact port of sg2iopCmdSetEffectEndAddr (PREVIEW SG2IOPM1 0x11E8)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetEffectEndAddr is hookable
inline void sg2iopCmdSetEffectEndAddr() {
    AOM_MOD_HOOK(sg2iopCmdSetEffectEndAddr);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    sceSdSetAddr(static_cast<std::uint16_t>(static_cast<std::uint16_t>(r[1]) | 0x1D00),
                 static_cast<std::uint32_t>(r[2]));
}

// Exact port of sg2iopCmdSetEffectModeNow (PREVIEW SG2IOPM1 0x1240)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetEffectModeNow is hookable
inline void sg2iopCmdSetEffectModeNow() {
    AOM_MOD_HOOK(sg2iopCmdSetEffectModeNow);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    const std::int32_t core = r[1];
    iop::iopPtr<sceSdEffectAttr>(sg2iopm1::at(0x4C48u + static_cast<std::uint32_t>(core) * 20u))->mode = r[2];
    sg2iopApplyEffect(core);
}

// Exact port of sg2iopCmdSetEffectModeQueued (PREVIEW SG2IOPM1 0x12BC)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetEffectModeQueued is hookable
// The 0x100 mode clears the reverb work area, so the transfer thread applies it (job 4).
inline void sg2iopCmdSetEffectModeQueued() {
    AOM_MOD_HOOK(sg2iopCmdSetEffectModeQueued);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    const std::int32_t core = r[1];
    sceSdEffectAttr* const attr =
        iop::iopPtr<sceSdEffectAttr>(sg2iopm1::at(0x4C48u + static_cast<std::uint32_t>(core) * 20u));
    if (attr->mode != r[2])
        attr->mode = r[2] | 0x100;
    sg2iopPostTransJob(sg2iopm1::kTransJobApplyEffect, core, 0, 0);
}

// Exact port of sg2iopCmdSetEffectDepth (PREVIEW SG2IOPM1 0x1384)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetEffectDepth is hookable
inline void sg2iopCmdSetEffectDepth() {
    AOM_MOD_HOOK(sg2iopCmdSetEffectDepth);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    sceSdEffectAttr* const attr =
        iop::iopPtr<sceSdEffectAttr>(sg2iopm1::at(0x4C48u + static_cast<std::uint32_t>(r[1]) * 20u));
    attr->depth_L = static_cast<short>(r[2]);
    attr->depth_R = static_cast<short>(r[3]);
}

// Exact port of sg2iopCmdSetEffectDelay (PREVIEW SG2IOPM1 0x1420)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetEffectDelay is hookable
inline void sg2iopCmdSetEffectDelay() {
    AOM_MOD_HOOK(sg2iopCmdSetEffectDelay);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    iop::iopPtr<sceSdEffectAttr>(sg2iopm1::at(0x4C48u + static_cast<std::uint32_t>(r[1]) * 20u))->delay = r[2];
}

// Exact port of sg2iopCmdSetEffectFeedback (PREVIEW SG2IOPM1 0x1488)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetEffectFeedback is hookable
inline void sg2iopCmdSetEffectFeedback() {
    AOM_MOD_HOOK(sg2iopCmdSetEffectFeedback);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    iop::iopPtr<sceSdEffectAttr>(sg2iopm1::at(0x4C48u + static_cast<std::uint32_t>(r[1]) * 20u))->feedback = r[2];
}

// Exact port of sg2iopCmdChipInit (PREVIEW SG2IOPM1 0x14F0)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdChipInit is hookable
inline void sg2iopCmdChipInit() {
    AOM_MOD_HOOK(sg2iopCmdChipInit);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    switch (r[1]) {
    case sg2iopm1::kChipInitCold:
        sceSdInit(0);
        for (int i = 0; i < 2; ++i) {
            const std::uint16_t c = static_cast<std::uint16_t>(i);
            sceSdSetParam(c | 0x0980, 0);
            sceSdSetParam(c | 0x0A80, 0);
            sceSdSetParam(c | 0x0B80, 0);
            sceSdSetParam(c | 0x0C80, 0);
            sceSdSetParam(c | 0x0F80, 0);
            sceSdSetParam(c | 0x1080, 0);
        }
        break;
    case sg2iopm1::kChipInitHot:
        sceSdInit(1);
        break;
    default:
        break;
    }
    sceSdSetCoreAttr(2, 1);
    sceSdSetCoreAttr(3, 1);
}

// Exact port of sg2iopCmdClearVoiceTransHandler (PREVIEW SG2IOPM1 0x1658)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdClearVoiceTransHandler is hookable
inline void sg2iopCmdClearVoiceTransHandler() {
    AOM_MOD_HOOK(sg2iopCmdClearVoiceTransHandler);
    sceSdSetTransIntrHandler(sg2iopm1::module().word4680, nullptr, nullptr);
}

// Exact port of sg2iopCmdVoiceTransWrite (PREVIEW SG2IOPM1 0x1690)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdVoiceTransWrite is hookable
// p1 is the IOP source, p2 the SPU destination, p3 the size (sndBDOpen via Sg2DmaTransVoice).
inline void sg2iopCmdVoiceTransWrite() {
    AOM_MOD_HOOK(sg2iopCmdVoiceTransWrite);
    sg2iopm1::Module& m = sg2iopm1::module();
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(m.word4C40);
    const std::int32_t src = r[1], dst = r[2], size = r[3];
    m.word7080 = sg2iopm1::kTransQueued;
    sg2iopPostTransJob(sg2iopm1::kTransJobVoiceWrite, src, dst, size);
}

// Exact port of sg2iopCmdVoiceTransRead (PREVIEW SG2IOPM1 0x1720)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdVoiceTransRead is hookable
inline void sg2iopCmdVoiceTransRead() {
    AOM_MOD_HOOK(sg2iopCmdVoiceTransRead);
    sg2iopm1::Module& m = sg2iopm1::module();
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(m.word4C40);
    const std::int32_t a = r[1], b = r[2], c = r[3];
    m.word7080 = sg2iopm1::kTransQueued;
    sg2iopPostTransJob(sg2iopm1::kTransJobVoiceRead, a, b, c);
}

// Exact port of sg2iopCmdSetEffectVolume (PREVIEW SG2IOPM1 0x17B0)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdSetEffectVolume is hookable
inline void sg2iopCmdSetEffectVolume() {
    AOM_MOD_HOOK(sg2iopCmdSetEffectVolume);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    sceSdSetParam(static_cast<std::uint16_t>(static_cast<std::uint16_t>(r[1]) | 0x0B80),
                  static_cast<std::uint16_t>(r[2]));
    sceSdSetParam(static_cast<std::uint16_t>(static_cast<std::uint16_t>(r[1]) | 0x0C80),
                  static_cast<std::uint16_t>(r[3]));
}

}  // namespace kernel
