#pragma once
#include "sg2iop_rpc.h"

// SG2IOPM1 ADPCM streams: commands 22-29 and the engine that refills each voice's two SPU halves
// from its IOP ring. A stream event is {type, w1..w6} in .bss 0x78D8 (128 x 32 bytes): type 1
// refill {slot, half, nch, src, spuDst, size}, 2 key-on {mask0, mask1}, 3 key-off {mask0, mask1}.
namespace kernel {

inline void sg2iopPostRefillTrans(int iopSrc, int spuDst, int size);
inline int sg2iopRefillBusy();

// Exact port of sg2iopPostStreamEvent (PREVIEW SG2IOPM1 0x183C)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopPostStreamEvent is hookable
inline int sg2iopPostStreamEvent(int type, int w1, int w2, int w3, int w4, int w5, int w6) {
    AOM_MOD_HOOK(sg2iopPostStreamEvent, type, w1, w2, w3, w4, w5, w6);
    sg2iopm1::Module& m = sg2iopm1::module();
    std::int32_t* ev = m.word78D8[m.word88D8];
    m.word88D8 = (m.word88D8 + 1) % 128;
    *ev++ = type;
    *ev++ = w1;
    *ev++ = w2;
    *ev++ = w3;
    *ev++ = w4;
    *ev++ = w5;
    *ev++ = w6;
    return 0;
}

// Exact port of sg2iopCancelStreamEvents (PREVIEW SG2IOPM1 0x1988)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCancelStreamEvents is hookable
// The key-on mask test is `srav` (shift amount mod 32) on mask0 only, for any slot up to 47.
inline void sg2iopCancelStreamEvents(int slot) {
    AOM_MOD_HOOK(sg2iopCancelStreamEvents, slot);
    sg2iopm1::Module& m = sg2iopm1::module();
    if ((m.word88E0 & 0xFF) == slot)
        m.word88E0 = 0;
    std::int32_t* ev = m.word78D8[0];
    for (int i = 0; i < 128; ++i) {
        switch (ev[0]) {
        case sg2iopm1::kStreamEvRefill:
            if ((ev[1] & 0xFF) == slot)
                ev[0] = 0;
            break;
        case sg2iopm1::kStreamEvKeyOn:
            if (((ev[1] >> (slot & 31)) & 1) != 0)
                ev[1] = static_cast<std::int32_t>(static_cast<std::uint32_t>(ev[1]) & ~(1u << (slot & 31)));
            break;
        default:
            break;
        }
        ev += 8;
    }
}

// Exact port of sg2iopStreamRefill (PREVIEW SG2IOPM1 0x1ADC)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopStreamRefill is hookable
// De-interleaves: the first 2048 / nch bytes of each 2048-byte ring sector go to the staging
// buffer, then the first and last ADPCM blocks get their loop flags (half 1: 2 / 3, half 2: 6 / 2).
inline int sg2iopStreamRefill(std::int32_t* ev) {
    AOM_MOD_HOOK(sg2iopStreamRefill, ev);
    sg2iopm1::Module& m = sg2iopm1::module();
    const std::int32_t chunk = 2048 / ev[3];  // 0x1B18: `break 7` on nch == 0
    const std::int32_t n = ev[6] / chunk;
    std::uint32_t src = static_cast<std::uint32_t>(ev[4]);
    for (std::int32_t i = 0; i < n; ++i) {
        iop::memcpy(sg2iopm1::at(0x88E8u) + static_cast<std::uint32_t>(i * chunk), src,
                    static_cast<std::uint32_t>(chunk));
        src += 2048u;
    }
    std::uint32_t flag = sg2iopm1::at(0x88E9u);
    switch (ev[2]) {
    case sg2iopm1::kStreamHalfFirst:
        *iop::iopRam(flag) = 2;
        flag += static_cast<std::uint32_t>(ev[6] - 16);
        *iop::iopRam(flag) = 3;
        break;
    case sg2iopm1::kStreamHalfSecond:
        *iop::iopRam(flag) = 6;
        flag += static_cast<std::uint32_t>(ev[6] - 16);
        *iop::iopRam(flag) = 2;
        break;
    default:
        return -1;
    }
    sg2iopPostRefillTrans(static_cast<std::int32_t>(sg2iopm1::at(0x88E8u)), ev[5], ev[6]);
    m.word88E0 = ev[1] | 0x10000;
    return 0;
}

// Exact port of sg2iopStreamKeyOn (PREVIEW SG2IOPM1 0x1D38)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopStreamKeyOn is hookable
inline int sg2iopStreamKeyOn(const std::int32_t* ev) {
    AOM_MOD_HOOK(sg2iopStreamKeyOn, ev);
    sg2iopm1::Module& m = sg2iopm1::module();
    if (ev[1] != 0)
        sceSdSetSwitch(0x1500, static_cast<std::uint32_t>(ev[1]));
    if (ev[2] != 0)
        sceSdSetSwitch(0x1501, static_cast<std::uint32_t>(ev[2]));
    const std::int32_t mask[2] = {ev[1], ev[2]};
    for (int core = 0; core < 2; ++core) {
        for (int v = 0; v < 24; ++v) {
            if (((mask[core] >> v) & 1) == 0)
                continue;
            sg2iopm1::StreamVoice& sv = m.record7218[core * 24 + v];
            sv.state = 2;
            sv.prevHalf = 0;
            sv.half = 0;
        }
    }
    return 0;
}

// Exact port of sg2iopStreamKeyOff (PREVIEW SG2IOPM1 0x1F64)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopStreamKeyOff is hookable
inline int sg2iopStreamKeyOff(const std::int32_t* ev) {
    AOM_MOD_HOOK(sg2iopStreamKeyOff, ev);
    sg2iopm1::Module& m = sg2iopm1::module();
    if (ev[1] != 0)
        sceSdSetSwitch(0x1600, static_cast<std::uint32_t>(ev[1]));
    if (ev[2] != 0)
        sceSdSetSwitch(0x1601, static_cast<std::uint32_t>(ev[2]));
    const std::int32_t mask[2] = {ev[1], ev[2]};
    for (int core = 0; core < 2; ++core) {
        for (int v = 0; v < 24; ++v) {
            if (((mask[core] >> v) & 1) == 0)
                continue;
            sg2iopCancelStreamEvents(core * 24 + v);
            sg2iopm1::StreamVoice& sv = m.record7218[core * 24 + v];
            sv.state = 0;
            sv.prevHalf = 0;
            sv.half = 0;
            sv.offset = 0;
        }
    }
    return 0;
}

// Exact port of sg2iopStreamWatchNax (PREVIEW SG2IOPM1 0x2204)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopStreamWatchNax is hookable
// NAX inside the first half: half 1, refill the second; inside the second: half 2, refill the
// first. A NAX exactly on a half's start changes nothing.
inline void sg2iopStreamWatchNax() {
    AOM_MOD_HOOK(sg2iopStreamWatchNax);
    sg2iopm1::Module& m = sg2iopm1::module();
    for (int core = 0; core < 2; ++core) {
        for (int v = 0; v < 24; ++v) {
            sg2iopm1::StreamVoice& sv = m.record7218[core * 24 + v];
            if (sv.state == 0)
                continue;
            const std::int32_t nax =
                static_cast<std::int32_t>(sceSdGetAddr(static_cast<std::uint16_t>(core | (v << 1) | 0x2240)));
            std::int32_t dst = sv.spuStart;
            if (sv.spuStart < nax && nax < sv.spuSize / 2 + sv.spuStart) {
                sv.half = sg2iopm1::kStreamHalfFirst;
                dst += sv.spuSize / 2;
            }
            if (sv.spuSize / 2 + sv.spuStart < nax && nax < sv.spuStart + sv.spuSize)
                sv.half = sg2iopm1::kStreamHalfSecond;
            if (sv.half != sv.prevHalf) {
                sg2iopPostStreamEvent(sg2iopm1::kStreamEvRefill, core * 24 + v, sv.half, sv.nch,
                                      sv.ringBase + sv.offset, dst, sv.spuSize / 2);
                sv.prevHalf = sv.half;
            }
        }
    }
}

// Exact port of sg2iopStreamCopyOffsets (PREVIEW SG2IOPM1 0x2518)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopStreamCopyOffsets is hookable
inline void sg2iopStreamCopyOffsets() {
    AOM_MOD_HOOK(sg2iopStreamCopyOffsets);
    sg2iopm1::Module& m = sg2iopm1::module();
    for (int core = 0; core < 2; ++core)
        for (int v = 0; v < 24; ++v)
            m.word7088[0xC0 / 4 + core * 24 + v] = m.record7218[core * 24 + v].offset;
}

// Exact port of sg2iopStreamPumpEvent (PREVIEW SG2IOPM1 0x2620)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopStreamPumpEvent is hookable
// Retires a finished refill (offset += half * nch, modulo the ring), then takes events until one
// refill, key-on or key-off has run; unknown types are skipped.
inline void sg2iopStreamPumpEvent() {
    AOM_MOD_HOOK(sg2iopStreamPumpEvent);
    sg2iopm1::Module& m = sg2iopm1::module();
    if (sg2iopRefillBusy() != 0)
        return;
    for (;;) {
        if (m.word4C30 == sg2iopm1::kTransDone)
            m.word4C30 = sg2iopm1::kTransIdle;
        if (m.word88E0 != 0) {
            const std::int32_t s = m.word88E0 & 0xFF;
            const std::int32_t core = s / 24;
            const std::int32_t v = s - core * 24;
            sg2iopm1::StreamVoice* const sv = iop::iopPtr<sg2iopm1::StreamVoice>(
                sg2iopm1::at(0x7218u + static_cast<std::uint32_t>(v) * 36u + static_cast<std::uint32_t>(core) * 864u));
            sv->offset += (sv->spuSize / 2) * sv->nch;
            if (sv->offset != 0 && sv->ringSize != 0)
                sv->offset = sv->offset % sv->ringSize;
            m.word88E0 = 0;
        }
        if (m.word88D8 == m.word88DC)
            return;
        int skipped = 0;
        std::int32_t* const ev = m.word78D8[m.word88DC];
        switch (ev[0]) {
        case sg2iopm1::kStreamEvRefill:
            sg2iopStreamRefill(ev);
            break;
        case sg2iopm1::kStreamEvKeyOn:
            sg2iopStreamKeyOn(ev);
            break;
        case sg2iopm1::kStreamEvKeyOff:
            sg2iopStreamKeyOff(ev);
            break;
        default:
            ++skipped;
            break;
        }
        ev[0] = 0;
        m.word88DC = (m.word88DC + 1) % 128;
        if (skipped == 0)
            return;
    }
}

// Exact port of sg2iopStreamResetQueue (PREVIEW SG2IOPM1 0x2B6C)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopStreamResetQueue is hookable
inline int sg2iopStreamResetQueue() {
    AOM_MOD_HOOK(sg2iopStreamResetQueue);
    sg2iopm1::Module& m = sg2iopm1::module();
    m.word4C30 = sg2iopm1::kTransIdle;
    m.word88E0 = 0;
    m.word88DC = 0;
    m.word88D8 = 0;
    return 0;
}

// Exact port of sg2iopCmdStAdpcmInit (PREVIEW SG2IOPM1 0x2BB0)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdStAdpcmInit is hookable
inline void sg2iopCmdStAdpcmInit() {
    AOM_MOD_HOOK(sg2iopCmdStAdpcmInit);
    iop::memset(sg2iopm1::at(0x7218u), 0, 1728);
    iop::memset(sg2iopm1::at(0x78D8u), 0, 4096);
    sg2iopStreamResetQueue();
}

// Exact port of sg2iopCmdStAdpcmQuit (PREVIEW SG2IOPM1 0x2C04)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdStAdpcmQuit is hookable
inline void sg2iopCmdStAdpcmQuit() {
    AOM_MOD_HOOK(sg2iopCmdStAdpcmQuit);
}

// Exact port of sg2iopCmdStAdpcmOpen (PREVIEW SG2IOPM1 0x2C20)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdStAdpcmOpen is hookable
// p1 = {voice, nch, spuSize high byte, spuStart bits 16-23}, p2 = {spuStart low 16, ringSize
// bits 8-23}, p3 = {ringSize low byte, ringBase (24 bits)}, the inverse of Sg2StAdpcmOpen.
inline void sg2iopCmdStAdpcmOpen() {
    AOM_MOD_HOOK(sg2iopCmdStAdpcmOpen);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    const std::int32_t voice = static_cast<std::int32_t>(static_cast<std::uint32_t>(r[1] & 0xFF000000) >> 24);
    const std::int32_t nch = (r[1] & 0x00FF0000) >> 16;
    const std::int32_t spuSize = r[1] & 0xFF00;
    const std::int32_t spuStart =
        ((r[1] & 0xFF) << 16) | static_cast<std::int32_t>(static_cast<std::uint32_t>(r[2] & 0xFFFF0000) >> 16);
    const std::int32_t ringSize =
        ((r[2] & 0xFFFF) << 8) | static_cast<std::int32_t>(static_cast<std::uint32_t>(r[3] & 0xFF000000) >> 24);
    const std::int32_t ringBase = r[3] & 0x00FFFFFF;
    const std::int32_t core = voice / 24;
    const std::int32_t v = voice - core * 24;
    sg2iopm1::StreamVoice* const sv = iop::iopPtr<sg2iopm1::StreamVoice>(
        sg2iopm1::at(0x7218u + static_cast<std::uint32_t>(v) * 36u + static_cast<std::uint32_t>(core) * 864u));
    sv->nch = nch;
    sv->ringBase = ringBase;
    sv->ringSize = ringSize;
    sv->spuStart = spuStart;
    sv->spuSize = spuSize;
    const std::uint16_t e =
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(core) | (static_cast<std::uint16_t>(v) << 1));
    sceSdSetAddr(static_cast<std::uint16_t>(e | 0x2040), static_cast<std::uint32_t>(spuStart));
    sceSdSetParam(static_cast<std::uint16_t>(e | 0x0300), 0x8080);
    sceSdSetParam(static_cast<std::uint16_t>(e | 0x0400), 0x808A);
}

// Exact port of sg2iopCmdStAdpcmClose (PREVIEW SG2IOPM1 0x2FAC)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdStAdpcmClose is hookable
// Cancels the events of p1 % 24, not of the slot: closing a core-1 voice also cancels the
// core-0 voice with the same index.
inline void sg2iopCmdStAdpcmClose() {
    AOM_MOD_HOOK(sg2iopCmdStAdpcmClose);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    const std::int32_t core = r[1] / 24;
    const std::int32_t v = r[1] - core * 24;
    sg2iopCancelStreamEvents(v);
    iop::memset(sg2iopm1::at(0x7218u + static_cast<std::uint32_t>(v) * 36u + static_cast<std::uint32_t>(core) * 864u),
                0, 36);
}

// Exact port of sg2iopCmdStAdpcmSetVolume (PREVIEW SG2IOPM1 0x30A8)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdStAdpcmSetVolume is hookable
inline void sg2iopCmdStAdpcmSetVolume() {
    AOM_MOD_HOOK(sg2iopCmdStAdpcmSetVolume);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    const std::int32_t volL = (r[3] >> 16) & 0xFFFF;
    const std::int32_t volR = r[3] & 0xFFFF;
    const std::int32_t mask[2] = {r[1], r[2]};
    for (int core = 0; core < 2; ++core) {
        for (int v = 0; v < 24; ++v) {
            if (((mask[core] >> v) & 1) == 0)
                continue;
            const std::uint16_t e = static_cast<std::uint16_t>(core | (v << 1));
            sceSdSetParam(e, static_cast<std::uint16_t>(volL));
            sceSdSetParam(static_cast<std::uint16_t>(e | 0x0100), static_cast<std::uint16_t>(volR));
        }
    }
}

// Exact port of sg2iopCmdStAdpcmSetPitch (PREVIEW SG2IOPM1 0x3234)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdStAdpcmSetPitch is hookable
// p3 is the stream's rate in Hz (Sg2StAdpcmSetPitch caps it at 192000), not a pitch register.
inline void sg2iopCmdStAdpcmSetPitch() {
    AOM_MOD_HOOK(sg2iopCmdStAdpcmSetPitch);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    const std::int32_t pitch = static_cast<std::int32_t>(static_cast<std::uint32_t>(r[3]) << 12) / 48000;
    const std::int32_t mask[2] = {r[1], r[2]};
    for (int core = 0; core < 2; ++core) {
        for (int v = 0; v < 24; ++v) {
            if (((mask[core] >> v) & 1) == 0)
                continue;
            sceSdSetParam(static_cast<std::uint16_t>(core | (v << 1) | 0x0200), static_cast<std::uint16_t>(pitch));
        }
    }
}

// Exact port of sg2iopCmdStAdpcmPlay (PREVIEW SG2IOPM1 0x3394)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdStAdpcmPlay is hookable
// Each masked voice gets a refill of its second half from the ring start, then one key-on.
inline void sg2iopCmdStAdpcmPlay() {
    AOM_MOD_HOOK(sg2iopCmdStAdpcmPlay);
    sg2iopm1::Module& m = sg2iopm1::module();
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(m.word4C40);
    const std::int32_t mask[2] = {r[1], r[2]};
    for (int core = 0; core < 2; ++core) {
        for (int v = 0; v < 24; ++v) {
            if (((mask[core] >> v) & 1) == 0)
                continue;
            const sg2iopm1::StreamVoice& sv = m.record7218[core * 24 + v];
            sg2iopPostStreamEvent(sg2iopm1::kStreamEvRefill, core * 24 + v, sg2iopm1::kStreamHalfSecond, sv.nch,
                                  sv.ringBase, sv.spuStart, sv.spuSize / 2);
        }
    }
    sg2iopPostStreamEvent(sg2iopm1::kStreamEvKeyOn, r[1], r[2], 0, 0, 0, 0);
}

// Exact port of sg2iopCmdStAdpcmStop (PREVIEW SG2IOPM1 0x3634)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdStAdpcmStop is hookable
inline void sg2iopCmdStAdpcmStop() {
    AOM_MOD_HOOK(sg2iopCmdStAdpcmStop);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    if ((r[1] | r[2]) != 0)
        sg2iopPostStreamEvent(sg2iopm1::kStreamEvKeyOff, r[1], r[2], 0, 0, 0, 0);
}

// Exact port of sg2iopPostRefillTrans (PREVIEW SG2IOPM1 0x44A0)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopPostRefillTrans is hookable
inline void sg2iopPostRefillTrans(int iopSrc, int spuDst, int size) {
    AOM_MOD_HOOK(sg2iopPostRefillTrans, iopSrc, spuDst, size);
    sg2iopPostTransJob(sg2iopm1::kTransJobStreamRefill, iopSrc, spuDst, size);
    sg2iopm1::module().word4C30 = sg2iopm1::kTransQueued;
}

// Exact port of sg2iopRefillBusy (PREVIEW SG2IOPM1 0x44F4)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopRefillBusy is hookable
inline int sg2iopRefillBusy() {
    AOM_MOD_HOOK(sg2iopRefillBusy);
    return sg2iopm1::module().word4C30 == sg2iopm1::kTransQueued ? 1 : 0;
}

}  // namespace kernel
