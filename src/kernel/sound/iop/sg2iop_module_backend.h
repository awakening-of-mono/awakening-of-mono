#pragma once
#include "sg2iop_adpcm_stream.h"
#include "sg2iop_pcm_stream.h"
#include "sg2iop_rpc.h"
#include "sg2iop_voice_cmds.h"
#include <cstdio>

// Rule 4(b): what MODLOAD does for SG2IOPM1.IRX (lay the image into IOP RAM, run its start
// routine) and the jalr through the .data 0x4BA0 command table, whose cells hold IOP code
// addresses that the host resolves to the ported bodies.
namespace kernel {
namespace iop {

inline void callSg2IopCode(std::uint32_t iopAddr) {
    switch (iopAddr - sg2iopm1::kSg2IopBase) {
    case 0x06E0:
        sg2iopCmdNop();
        return;
    case 0x06FC:
        sg2iopCmdSetVoiceVolume();
        return;
    case 0x08E8:
        sg2iopCmdSetVoiceAdsr();
        return;
    case 0x0A44:
        sg2iopCmdSetVoiceSsa();
        return;
    case 0x0B04:
        sg2iopCmdSetVoicePitch();
        return;
    case 0x0F04:
        sg2iopCmdSetCoreAttr();
        return;
    case 0x0FDC:
        sg2iopCmdSetMasterVolume();
        return;
    case 0x1068:
        sg2iopCmdKeyOn();
        return;
    case 0x10BC:
        sg2iopCmdKeyOff();
        return;
    case 0x1110:
        sg2iopCmdSetEffectMix();
        return;
    case 0x1194:
        sg2iopCmdSetNoiseOn();
        return;
    case 0x11E8:
        sg2iopCmdSetEffectEndAddr();
        return;
    case 0x1240:
        sg2iopCmdSetEffectModeNow();
        return;
    case 0x12BC:
        sg2iopCmdSetEffectModeQueued();
        return;
    case 0x1384:
        sg2iopCmdSetEffectDepth();
        return;
    case 0x1420:
        sg2iopCmdSetEffectDelay();
        return;
    case 0x1488:
        sg2iopCmdSetEffectFeedback();
        return;
    case 0x14F0:
        sg2iopCmdChipInit();
        return;
    case 0x1658:
        sg2iopCmdClearVoiceTransHandler();
        return;
    case 0x1690:
        sg2iopCmdVoiceTransWrite();
        return;
    case 0x1720:
        sg2iopCmdVoiceTransRead();
        return;
    case 0x17B0:
        sg2iopCmdSetEffectVolume();
        return;
    case 0x2BB0:
        sg2iopCmdStAdpcmInit();
        return;
    case 0x2C04:
        sg2iopCmdStAdpcmQuit();
        return;
    case 0x2C20:
        sg2iopCmdStAdpcmOpen();
        return;
    case 0x2FAC:
        sg2iopCmdStAdpcmClose();
        return;
    case 0x30A8:
        sg2iopCmdStAdpcmSetVolume();
        return;
    case 0x3234:
        sg2iopCmdStAdpcmSetPitch();
        return;
    case 0x3394:
        sg2iopCmdStAdpcmPlay();
        return;
    case 0x3634:
        sg2iopCmdStAdpcmStop();
        return;
    case 0x3914:
        sg2iopCmdStPcmInit();
        return;
    case 0x39C4:
        sg2iopCmdStPcmQuit();
        return;
    case 0x3A5C:
        sg2iopCmdStPcmStart();
        return;
    case 0x3B90:
        sg2iopCmdStPcmStop();
        return;
    case 0x3C28:
        sg2iopCmdStPcmSetVolume();
        return;
    case 0x3CD4:
        sg2iopCmdStPcmSetEffect();
        return;
    default:
        // An id past the table jumps through whatever word follows it; the IOP takes an
        // exception there. The host reports it and skips the record.
        std::fprintf(stderr, "[sg2iop] command table word 0x%08X is not a handler; record skipped\n",
                     static_cast<unsigned>(iopAddr));
        return;
    }
}

// The IRX's initialised .rodata and .data (link addresses; code words relocated by the base).
inline void layOutSg2Iopm1() {
    std::memset(iopRam(sg2iopm1::kSg2IopBase), 0, sizeof(sg2iopm1::Module));
    sg2iopm1::Module& m = sg2iopm1::module();
    m.word4680 = 1;
    m.word4684 = 0;
    std::memcpy(m.byte4690, "sg2iop_driver", 14);
    std::memcpy(m.half46A0, sg2iopm1::kPitchTable, sizeof(m.half46A0));
    constexpr std::uint32_t kJobSwitch[9] = {0x04FC, 0x0504, 0x0568, 0x064C, 0x05CC, 0x064C, 0x064C, 0x064C, 0x05E8};
    for (int i = 0; i < 9; ++i)
        m.word4B60[i] = sg2iopm1::at(kJobSwitch[i]);
    m.word4B90 = sg2iopm1::at(0x4690u);
    m.word4B94 = 0x0100u;
    constexpr std::uint32_t kCmdTable[36] = {0x06E0, 0x06FC, 0x08E8, 0x0A44, 0x0B04, 0x0F04, 0x0FDC, 0x1068, 0x10BC,
                                             0x1110, 0x1194, 0x11E8, 0x1240, 0x12BC, 0x1384, 0x1420, 0x1488, 0x14F0,
                                             0x1658, 0x1690, 0x1720, 0x17B0, 0x2BB0, 0x2C04, 0x2C20, 0x2FAC, 0x30A8,
                                             0x3234, 0x3394, 0x3634, 0x3914, 0x39C4, 0x3A5C, 0x3B90, 0x3C28, 0x3CD4};
    for (int i = 0; i < 36; ++i)
        m.word4BA0[i] = sg2iopm1::at(kCmdTable[i]);
}

// sceSifLoadModule("cdrom0:\SG2IOPM1.IRX;1", 0, NULL) from IosLoadIrxSimulation (KERNEL
// 0x400096B8) carries no argument string (a2 = a3 = 0 at 0x400096B4), so argv[1] is NULL and the
// RPC thread gets priority 32 whatever argc is; argc 1 with argv[0] the path is the MODLOAD
// convention. The module's threads then run until they wait for the first RPC. CHOICE: a second
// load (shutdownSequence calls IosLoadIrxSimulation again) is not a second instance.
inline void loadSg2Iopm1() {
    static bool s_loaded = false;
    if (s_loaded)
        return;
    s_loaded = true;
    spu2::setIopAccessor([](std::uintptr_t addr, std::uint32_t bytes) -> std::uint8_t* {
        const std::uint32_t at = static_cast<std::uint32_t>(addr) & (kIopRamSize - 1u);
        return at + bytes <= kIopRamSize ? iopRamBase() + at : nullptr;
    });
    layOutSg2Iopm1();
    static char s_path[] = "cdrom0:\\SG2IOPM1.IRX;1";
    char* argv[2] = {s_path, nullptr};
    sg2iopStart(1, argv);
    iopRun();
}

}  // namespace iop
}  // namespace kernel
