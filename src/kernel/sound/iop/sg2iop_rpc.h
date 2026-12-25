#pragma once
#include "../spu2_backend.h"  // libsd (sceSd*), the rule-4(a) boundary
#include "iop_kernel_backend.h"
#include "sg2iop_state.h"

// SG2IOPM1.IRX (PREVIEW): entry, threads, RPC server, command dispatch and the per-RPC tick.
// Addresses are the module's link addresses (base 0, .text from 0x0000); see sg2iop_state.h.
namespace kernel {
namespace iop {
inline void callSg2IopCode(std::uint32_t iopAddr);  // the .data 0x4BA0 table
}

inline void sg2iopStreamCopyOffsets();  // sg2iop_adpcm_stream.h
inline void sg2iopStreamWatchNax();
inline void sg2iopStreamPumpEvent();
inline int sg2iopRpcThread();
inline int sg2iopTransThread();
inline int sg2iopInit(int unused);
inline void* sg2iopRpcHandler(int fno, void* data, int size);

// Exact port of sg2iopStart (PREVIEW SG2IOPM1 0x0000)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopStart is hookable
inline int sg2iopStart(int argc, char** argv) {
    AOM_MOD_HOOK(sg2iopStart, argc, argv);
    sg2iopm1::Module& m = sg2iopm1::module();
    iop::sceSifInitRpc(0);
    if (argc == 0) {
        m.word4B98 = 32;
    } else if (iop::strtol(argv[1], nullptr, 10) != 0) {
        m.word4B98 = static_cast<std::int32_t>(iop::strtol(argv[1], nullptr, 10));
    } else {
        m.word4B98 = 32;
    }
    const iop::IopThreadParam param{0x02000000u, 0u, sg2iopRpcThread, 0x4000u, static_cast<std::uint32_t>(m.word4B98)};
    const int thid = iop::CreateThread(&param);
    if (thid > 0) {
        iop::StartThread(thid, 0);
        return 0;
    }
    return 1;
}

// Exact port of sg2iopApplyEffect (PREVIEW SG2IOPM1 0x0120)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopApplyEffect is hookable
inline void sg2iopApplyEffect(int core) {
    AOM_MOD_HOOK(sg2iopApplyEffect, core);
    sg2iopm1::Module& m = sg2iopm1::module();
    sceSdEffectAttr* const attr =
        iop::iopPtr<sceSdEffectAttr>(sg2iopm1::at(0x4C48u + static_cast<std::uint32_t>(core) * 20u));
    const std::uint16_t c = static_cast<std::uint16_t>(core);
    if ((attr->mode & 0x100) != 0) {
        const std::uint16_t mvolL = sceSdGetParam(c | 0x0980);
        const std::uint16_t mvolR = sceSdGetParam(c | 0x0A80);
        sceSdSetParam(c | 0x0980, 0);
        sceSdSetParam(c | 0x0A80, 0);
        sceSdSetParam(c | 0x0B80, 0);
        sceSdSetParam(c | 0x0C80, 0);
        if (m.word4680 != 0)  // 0x0210 lw .rodata 0x4680
            attr->mode |= 0x200;
        sceSdSetEffectAttr(core, attr);
        sceSdSetParam(c | 0x0980, mvolL);
        sceSdSetParam(c | 0x0A80, mvolR);
    } else {
        sceSdSetEffectAttr(core, attr);
    }
}

// Exact port of sg2iopPostTransJob (PREVIEW SG2IOPM1 0x0380)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopPostTransJob is hookable
inline void sg2iopPostTransJob(int type, int a, int b, int c) {
    AOM_MOD_HOOK(sg2iopPostTransJob, type, a, b, c);
    sg2iopm1::Module& m = sg2iopm1::module();
    std::int32_t* const job = m.word6C78[m.word7078];
    job[0] = type;
    job[1] = a;
    job[2] = b;
    job[3] = c;
    m.word7078 = (m.word7078 + 1) % 64;
    iop::WakeupThread(m.word7084);
}

// Exact port of sg2iopTransThread (PREVIEW SG2IOPM1 0x0474)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopTransThread is hookable
// One job per wakeup; WakeupThread counts, so a burst of posts is drained one SleepThread at a time.
inline int sg2iopTransThread() {
    AOM_MOD_HOOK(sg2iopTransThread);
    sg2iopm1::Module& m = sg2iopm1::module();
    for (;;) {
        iop::SleepThread();
        std::int32_t* const job = m.word6C78[m.word707C];
        switch (static_cast<std::uint32_t>(job[0])) {  // 0x04C4 sltiu 9, jump table .rodata 0x4B60
        case sg2iopm1::kTransJobVoiceWrite:
            sceSdVoiceTrans(static_cast<std::int16_t>(m.word4680), 0,
                            iop::asLibsdAddr(static_cast<std::uint32_t>(job[1])), static_cast<std::uint32_t>(job[2]),
                            static_cast<std::uint32_t>(job[3]));
            sceSdVoiceTransStatus(static_cast<std::int16_t>(m.word4680), 1);
            m.word7080 = sg2iopm1::kTransDone;
            break;
        case sg2iopm1::kTransJobVoiceRead:
            sceSdVoiceTrans(static_cast<std::int16_t>(m.word4680), 1,
                            iop::asLibsdAddr(static_cast<std::uint32_t>(job[1])), static_cast<std::uint32_t>(job[2]),
                            static_cast<std::uint32_t>(job[3]));
            sceSdVoiceTransStatus(static_cast<std::int16_t>(m.word4680), 1);
            m.word7080 = sg2iopm1::kTransDone;
            break;
        case sg2iopm1::kTransJobApplyEffect:
            sg2iopApplyEffect(job[1]);
            break;
        case sg2iopm1::kTransJobStreamRefill:
            sceSdVoiceTrans(static_cast<std::int16_t>(m.word4680), 0,
                            iop::asLibsdAddr(static_cast<std::uint32_t>(job[1])), static_cast<std::uint32_t>(job[2]),
                            static_cast<std::uint32_t>(job[3]));
            sceSdVoiceTransStatus(static_cast<std::int16_t>(m.word4680), 1);
            m.word4C30 = sg2iopm1::kTransDone;
            break;
        default:
            break;
        }
        if (job[0] != 0) {  // an empty slot does not advance the read index
            job[0] = 0;
            m.word707C = (m.word707C + 1) % 64;
        }
    }
    return 0;
}

// Exact port of sg2iopDispatchCommands (PREVIEW SG2IOPM1 0x3D74)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopDispatchCommands is hookable
// The id indexes the 36-entry .data 0x4BA0 table with no bounds check (0x3DE8).
inline void sg2iopDispatchCommands() {
    AOM_MOD_HOOK(sg2iopDispatchCommands);
    sg2iopm1::Module& m = sg2iopm1::module();
    while (m.word6C74 != m.word6C70) {
        m.word4C40 = sg2iopm1::at(0x4C70u) + static_cast<std::uint32_t>(m.word6C70) * 16u;
        const std::int32_t id = *iop::iopPtr<std::int32_t>(m.word4C40);
        iop::callSg2IopCode(*iop::iopPtr<std::uint32_t>(sg2iopm1::at(0x4BA0u) + static_cast<std::uint32_t>(id) * 4u));
        m.word6C70 = (m.word6C70 + 1) % 512;
    }
}

// Exact port of sg2iopRpcThread (PREVIEW SG2IOPM1 0x3E80)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopRpcThread is hookable
inline int sg2iopRpcThread() {
    AOM_MOD_HOOK(sg2iopRpcThread);
    iop::SifQueueData qd;  // s8+0x20
    iop::SifServeData sd;  // s8+0x38
    sg2iopInit(0);
    iop::sceSifSetRpcQueue(&qd, iop::GetThreadId());
    iop::sceSifRegisterRpc(&sd, 0x11223344u, sg2iopRpcHandler, sg2iopm1::module().byteD100, nullptr, nullptr, &qd);
    iop::sceSifRpcLoop(&qd);
    return 0;
}

// Exact port of sg2iopQueueCommand (PREVIEW SG2IOPM1 0x41B4)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopQueueCommand is hookable
inline int sg2iopQueueCommand(int id, int p1, int p2, int p3) {
    AOM_MOD_HOOK(sg2iopQueueCommand, id, p1, p2, p3);
    sg2iopm1::Module& m = sg2iopm1::module();
    m.word4C70[m.word6C74][0] = id;
    m.word4C70[m.word6C74][1] = p1;
    m.word4C70[m.word6C74][2] = p2;
    m.word4C70[m.word6C74][3] = p3;
    m.word6C74 = (m.word6C74 + 1) % 512;
    return 0;
}

// Exact port of sg2iopTick (PREVIEW SG2IOPM1 0x400C)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopTick is hookable
inline void sg2iopTick() {
    AOM_MOD_HOOK(sg2iopTick);
    sg2iopm1::Module& m = sg2iopm1::module();
    sg2iopDispatchCommands();
    m.word7088[0x180 / 4] = m.recordC8E8.offset;
    switch (m.word7080) {
    case sg2iopm1::kTransQueued:
        m.word7088[0x184 / 4] = 1;
        break;
    case sg2iopm1::kTransIdle:
        m.word7088[0x184 / 4] = 0;
        break;
    case sg2iopm1::kTransDone:
        m.word7088[0x184 / 4] = 0;
        m.word7080 = sg2iopm1::kTransIdle;
        break;
    default:
        break;
    }
    for (int core = 0; core < 2; ++core)
        for (int v = 0; v < 24; ++v)
            m.word7088[core * 24 + v] = sceSdGetParam(static_cast<std::uint16_t>(core | (v << 1) | 0x0500));
    sg2iopStreamCopyOffsets();
    sg2iopStreamWatchNax();
    sg2iopStreamPumpEvent();
}

// Exact port of sg2iopRpcHandler (PREVIEW SG2IOPM1 0x3F08)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopRpcHandler is hookable
inline void* sg2iopRpcHandler(int fno, void* data, int size) {
    AOM_MOD_HOOK(sg2iopRpcHandler, fno, data, size);
    if (fno != 0)
        return nullptr;
    const std::int32_t* rec = static_cast<const std::int32_t*>(data);
    const int n = static_cast<int>(static_cast<std::uint32_t>(size) >> 4);
    for (int i = 0; i < n; ++i) {
        sg2iopQueueCommand(rec[0], rec[1], rec[2], rec[3]);
        rec += 4;
    }
    sg2iopTick();
    return sg2iopm1::module().word7088;
}

// Exact port of sg2iopInit (PREVIEW SG2IOPM1 0x42C4)
// Name invented: not in the binary
// UPGRADED: mods -- sg2iopInit is hookable
// a0 is spilled and never read. StartThread's argument is the loop counter, 2 on exit.
inline int sg2iopInit(int unused) {
    AOM_MOD_HOOK(sg2iopInit, unused);
    sg2iopm1::Module& m = sg2iopm1::module();
    iop::memset(sg2iopm1::at(0x4C70u), 0, 0x2000);
    m.word6C74 = 0;
    m.word6C70 = 0;
    iop::memset(sg2iopm1::at(0x6C78u), 0, 0x400);
    m.word7080 = sg2iopm1::kTransIdle;
    m.word7078 = 0;
    m.word707C = 0;
    int i;
    for (i = 0; i < 2; ++i) {
        m.record4C48[i].mode = 0;
        m.record4C48[i].depth_L = 0;
        m.record4C48[i].depth_R = 0;
        m.record4C48[i].delay = 0;
        m.record4C48[i].feedback = 0;
    }
    const iop::IopThreadParam param{0x02000000u, 0u, sg2iopTransThread, 0x800u,
                                    static_cast<std::uint32_t>(m.word4B98 + 1)};
    m.word7084 = iop::CreateThread(&param);
    if (m.word7084 > 0)
        iop::StartThread(m.word7084, i);
    return 0;
}

}  // namespace kernel
