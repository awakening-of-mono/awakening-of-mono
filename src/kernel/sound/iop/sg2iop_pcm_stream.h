#pragma once
#include "sg2iop_rpc.h"

// SG2IOPM1 PCM stream: commands 30-35. Core 0's ADMA input loops over the 2 KB buffer at .bss
// 0xC900; libsd calls sg2iopPcmTransHandler at every 1 KB half, which refills the idle half
// from the EE's IOP ring.
namespace kernel {

// Exact port of sg2iopPcmTransHandler (PREVIEW SG2IOPM1 0x36B0)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopPcmTransHandler is hookable
inline int sg2iopPcmTransHandler(int channel, void* arg) {
    AOM_MOD_HOOK(sg2iopPcmTransHandler, channel, arg);
    sg2iopm1::Module& m = sg2iopm1::module();
    std::uint32_t half;
    if ((sceSdBlockTransStatus(static_cast<std::int16_t>(m.word4684), 0) & 0x01000000u) != 0)
        half = 0;
    else
        half = 1024;
    if ((m.recordC8E8.flags & 1) != 0) {
        m.recordC8E8.offset += 2048;
        m.recordC8E8.flags &= ~1;
    } else {
        m.recordC8E8.offset += 1024;
    }
    if (!(m.recordC8E8.offset < m.recordC8E8.ringSize))
        m.recordC8E8.offset = 0;
    iop::memcpy(sg2iopm1::at(0xC900u) + half, static_cast<std::uint32_t>(m.recordC8E8.ringBase + m.recordC8E8.offset),
                1024);
    return 1;
}

// Exact port of sg2iopPcmWaitIdle (PREVIEW SG2IOPM1 0x37E8)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopPcmWaitIdle is hookable
// Spins on the transfer address without yielding, then delays once.
inline void sg2iopPcmWaitIdle(short channel) {
    AOM_MOD_HOOK(sg2iopPcmWaitIdle, channel);
    while ((sceSdBlockTransStatus(channel, 0) & 0x00FFFFFFu) != 0) {
    }
    iop::DelayThread(500);
}

// Exact port of sg2iopPcmBlockTrans (PREVIEW SG2IOPM1 0x3854)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopPcmBlockTrans is hookable
// Retries while libsd reports the channel busy (-210).
inline int sg2iopPcmBlockTrans(short channel, unsigned short mode, std::uint32_t iopAddr, std::uint32_t size) {
    AOM_MOD_HOOK(sg2iopPcmBlockTrans, channel, mode, iopAddr, size);
    int result = sceSdBlockTrans(channel, mode, iop::asLibsdAddr(iopAddr), size);
    while (result == -210) {
        sg2iopPcmWaitIdle(channel);
        result = sceSdBlockTrans(channel, mode, iop::asLibsdAddr(iopAddr), size);
    }
    return result;
}

// Exact port of sg2iopCmdStPcmInit (PREVIEW SG2IOPM1 0x3914)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdStPcmInit is hookable
inline void sg2iopCmdStPcmInit() {
    AOM_MOD_HOOK(sg2iopCmdStPcmInit);
    sg2iopm1::Module& m = sg2iopm1::module();
    iop::memset(sg2iopm1::at(0xC900u), 0, 2048);
    iop::memset(sg2iopm1::at(0xC8E8u), 0, 20);
    sceSdSetParam(static_cast<std::uint16_t>(static_cast<std::uint16_t>(m.word4684) | 0x0F80), 0);
    sceSdSetParam(static_cast<std::uint16_t>(static_cast<std::uint16_t>(m.word4684) | 0x1080), 0);
    sg2iopPcmBlockTrans(static_cast<short>(m.word4684), 0, sg2iopm1::at(0xC900u), 2048);
}

// Exact port of sg2iopCmdStPcmQuit (PREVIEW SG2IOPM1 0x39C4)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdStPcmQuit is hookable
inline void sg2iopCmdStPcmQuit() {
    AOM_MOD_HOOK(sg2iopCmdStPcmQuit);
    sg2iopm1::Module& m = sg2iopm1::module();
    sceSdSetTransIntrHandler(m.word4684, nullptr, nullptr);
    sceSdSetParam(static_cast<std::uint16_t>(static_cast<std::uint16_t>(m.word4684) | 0x0F80), 0);
    sceSdSetParam(static_cast<std::uint16_t>(static_cast<std::uint16_t>(m.word4684) | 0x1080), 0);
    sg2iopPcmBlockTrans(static_cast<short>(m.word4684), 2, 0, 0);
}

// Exact port of sg2iopCmdStPcmStart (PREVIEW SG2IOPM1 0x3A5C)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdStPcmStart is hookable
// mode 0x10 is the loop transfer: libsd plays the 2 KB buffer for ever, one handler call per half.
inline void sg2iopCmdStPcmStart() {
    AOM_MOD_HOOK(sg2iopCmdStPcmStart);
    sg2iopm1::Module& m = sg2iopm1::module();
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(m.word4C40);
    m.recordC8E8.ringBase = r[1];
    m.recordC8E8.ringSize = r[2];
    m.recordC8E8.offset = 0;
    iop::memcpy(sg2iopm1::at(0xC900u), static_cast<std::uint32_t>(m.recordC8E8.ringBase), 2048);
    m.recordC8E8.flags |= 1;
    sceSdSetParam(static_cast<std::uint16_t>(static_cast<std::uint16_t>(m.word4684) | 0x0F80), m.recordC8E8.avolL);
    sceSdSetParam(static_cast<std::uint16_t>(static_cast<std::uint16_t>(m.word4684) | 0x1080), m.recordC8E8.avolR);
    sg2iopPcmWaitIdle(static_cast<short>(m.word4684));
    sceSdSetTransIntrHandler(m.word4684, sg2iopPcmTransHandler, nullptr);
    sg2iopPcmBlockTrans(static_cast<short>(m.word4684), 0x10, sg2iopm1::at(0xC900u), 2048);
}

// Exact port of sg2iopCmdStPcmStop (PREVIEW SG2IOPM1 0x3B90)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdStPcmStop is hookable
inline void sg2iopCmdStPcmStop() {
    AOM_MOD_HOOK(sg2iopCmdStPcmStop);
    sg2iopm1::Module& m = sg2iopm1::module();
    sceSdSetTransIntrHandler(m.word4684, nullptr, nullptr);
    sceSdSetParam(static_cast<std::uint16_t>(static_cast<std::uint16_t>(m.word4684) | 0x0F80), 0);
    sceSdSetParam(static_cast<std::uint16_t>(static_cast<std::uint16_t>(m.word4684) | 0x1080), 0);
    sceSdBlockTrans(static_cast<std::int16_t>(m.word4684), 2, nullptr, 0);
}

// Exact port of sg2iopCmdStPcmSetVolume (PREVIEW SG2IOPM1 0x3C28)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdStPcmSetVolume is hookable
inline void sg2iopCmdStPcmSetVolume() {
    AOM_MOD_HOOK(sg2iopCmdStPcmSetVolume);
    sg2iopm1::Module& m = sg2iopm1::module();
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(m.word4C40);
    m.recordC8E8.avolL = static_cast<std::uint16_t>(r[1]);
    m.recordC8E8.avolR = static_cast<std::uint16_t>(r[2]);
    sceSdSetParam(static_cast<std::uint16_t>(static_cast<std::uint16_t>(m.word4684) | 0x0F80), m.recordC8E8.avolL);
    sceSdSetParam(static_cast<std::uint16_t>(static_cast<std::uint16_t>(m.word4684) | 0x1080), m.recordC8E8.avolR);
}

// Exact port of sg2iopCmdStPcmSetEffect (PREVIEW SG2IOPM1 0x3CD4)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopCmdStPcmSetEffect is hookable
inline void sg2iopCmdStPcmSetEffect() {
    AOM_MOD_HOOK(sg2iopCmdStPcmSetEffect);
    const std::int32_t* const r = iop::iopPtr<std::int32_t>(sg2iopm1::module().word4C40);
    switch (r[1]) {
    case 0:
        sceSdSetParam(0x0800, 0xFFC0);
        sceSdSetParam(0x0801, 0xFFCC);
        break;
    case 1:
        sceSdSetParam(0x0800, 0xFFF0);
        sceSdSetParam(0x0801, 0xFFFC);
        break;
    default:
        break;
    }
}

}  // namespace kernel
