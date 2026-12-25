#pragma once

#include "../kernel_decls.h"

namespace kernel {
// RETAIL KERNEL .bss+0x7A208: the semaphore schedAdd/DecGabageDisableCnt take. PREVIEW has no
// such cell, so it is host storage.
inline std::int32_t DAT_retail_kbss_7a208 = 0;

// Exact port of bootSchedulerThread (RETAIL KERNEL 0x4001B620)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4001A330 -- maps sceScfGetLanguage into systemConfLang; creates the garbage-disable semaphore
// UPGRADED: mods -- bootSchedulerThread is hookable
inline void bootSchedulerThread() {
    AOM_MOD_HOOK(bootSchedulerThread);
    auto cell = [](std::uint32_t addr) { return reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(addr)); };
    std::int32_t langMap[10];  // sp+0: five {sce language, game language} pairs copied from .rodata 0x400381D0
    std::memcpy(langMap, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::kernel::scfLanguageMap)),
                sizeof(langMap));
    const std::int32_t lang = ::kernel::platform::sceScfGetLanguage();  // 4001b680
    for (std::int32_t i = 0; i < 5; ++i) {
        if (langMap[i * 2] == lang) {
            *cell(cell::kernel::systemConfLang) = langMap[i * 2 + 1];  // systemConfLang, 4001b6a4 / 4001b6dc
            break;
        }
    }
    iosPadInit();                                 // 4001b6e0
    *cell(cell::kernel::ivSyncMode) = 0;                       // 4001b6f0 sw zero (delay slot)
    iosCreateIVArbitrationSema();                 // 4001b6ec
    DAT_retail_kbss_7a208 = iosCreateSema(1, 1);  // 4001b6fc, stored at 4001b728
    const std::int32_t vsched =
        iosCreateThread(::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::initTimingSystem),
                        cell::kernel::vschedThreadStack, 0x1000, 40);  // 4001b724
    *cell(cell::kernel::vschedThreadRecord) = vsched;                   // 4001b73c (delay slot)
    iosStartThread(vsched, 0);                     // 4001b738
    iosAddIntcHandler(
        2, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::syncHardwareState));  // 4001b748
    const std::int32_t gp =
        iosCreateThread(::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::initKernelSystems),
                        cell::kernel::gpThreadStack, 0x2000, 45);                 // 4001b768
    *cell(cell::kernel::gpThreadRecord) = gp;                                      // 4001b780, bss+0x7A20C
    eeBindRecordToCurrentThread(static_cast<std::uint32_t>(gp));  // rule 4(b), see above
    iosStartThread(gp, 0);                                        // 4001b77c
}

}  // namespace kernel
extern "C" void aomcc_schedAdpcmTickProc(std::uint32_t ps2CodeWord);  // link/bridges/kernel_seams.h
namespace kernel {

// Exact port of initTimingSystem (RETAIL KERNEL 0x4001BB68), unnamed FUN_4001bb68
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4001A500 -- vintr counts only while ischedStop is released; calls
// schedAdpcmTickProc (0x400354AC) after tickProcSound
// UPGRADED: mods -- initTimingSystem is hookable
// The vscheduler thread (prio 40) bootSchedulerThread creates; the VBlank handler wakes it. The
// receive on the buf-0 queue hands its whole sendWait chain to the thread manager, which is how every
// waitVscheduler sender is released once per VBlank.
inline void initTimingSystem() {
    AOM_MOD_HOOK(initTimingSystem);
    auto cell = [](std::uint32_t addr) { return reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(addr)); };
    iosCreateMsgQueue(static_cast<std::int32_t>(cell::kernel::vschedMsgQueue), 0, 0);
    for (;;) {
        iosSleepThread();                                                                      // 4001bbc8
        const std::uint64_t tcount = ::kernel::platform::iosGetTCountExtension();              // 4001bbd0
        const std::int32_t stopDepth = *cell(cell::kernel::ischedStopDepth);                                     // 4001bbd8
        vschedLastTCount() = tcount;  // 4001bbe0 sd
        if (stopDepth == 0)
            *cell(cell::kernel::vIntrCount) += 1;  // 4001bbe4..ec
        if (*cell(cell::kernel::vschedGameTimeExec) != 0)
            *cell(cell::kernel::vschedGameTime) += 1;        // 4001bbf0..4001bc04
        tickProcSound(*cell(cell::kernel::ischedStopDepth));  // 4001bc0c
        if (const std::uint32_t tick = static_cast<std::uint32_t>(*cell(cell::kernel::schedAdpcmTickProc)))
            aomcc_schedAdpcmTickProc(tick);                              // 4001bc20 jalr
        iosPadTickProc();                                                // 4001bc28
        iosRecvMsg(static_cast<std::int32_t>(cell::kernel::vschedMsgQueue), nullptr, 0);  // 4001bc38
    }
}

// Exact port of syncHardwareState (PREVIEW KERNEL 0x4001A5C0), unnamed FUN_4001a5c0
// Name invented: not in the binary
// UPGRADED: mods -- syncHardwareState is hookable
// The INTC 2 (VBlank start) handler bootSchedulerThread registers: it wakes the vscheduler thread,
// whose record bootSchedulerThread stores at 0x400BA144. a0 (the cause) is overwritten unread.
// The closing `sync` / `ei` (0x4001A5D8/DC) are COP0, rule 4(a); raiseIntc owns interrupt state.
inline int32_t syncHardwareState() {
    AOM_MOD_HOOK(syncHardwareState);
    iosiWakeupThread(vschedThreadRecord());                                         // 4001a5c8 lw / 4001a5d0 jal
    return 0;                                                                          // 4001a5e4
}

// Exact port of schedAddGabageDisableCnt (RETAIL KERNEL 0x4001B790)
// RETAIL-UPGRADE: replaces PREVIEW behaviour at GAMECORE 0x40120964 -- the chip load raised the count with a bare increment.
// UPGRADED: mods -- schedAddGabageDisableCnt is hookable
// The count is schedGarbageDisableFlag, PREVIEW cell 0x4003330C (RETAIL 0x400354C0).
inline void schedAddGabageDisableCnt() {
    AOM_MOD_HOOK(schedAddGabageDisableCnt);
    iosWaitSema(DAT_retail_kbss_7a208);                                            // 4001b7a4
    ++schedGarbageDisableFlag();                                                   // 4001b7b8..c8
    iosSignalSema(DAT_retail_kbss_7a208);                                          // 4001b7cc j
}

// Exact port of schedDecGabageDisableCnt (RETAIL KERNEL 0x4001B7D8)
// RETAIL-UPGRADE: replaces PREVIEW behaviour at GAMECORE 0x40120710 -- the chip create lowered the count with a bare decrement.
// UPGRADED: mods -- schedDecGabageDisableCnt is hookable
inline void schedDecGabageDisableCnt() {
    AOM_MOD_HOOK(schedDecGabageDisableCnt);
    iosWaitSema(DAT_retail_kbss_7a208);                                            // 4001b7ec
    --schedGarbageDisableFlag();                                                   // 4001b800..10
    iosSignalSema(DAT_retail_kbss_7a208);                                          // 4001b814 j
}

// RETAIL KERNEL .data 0x400354B0: the force-garbage request the GP loop reads at 0x4001B514. PREVIEW
// has no such cell, so it is host storage.
inline std::int32_t schedForceGarbageRequest = 0;

// Exact port of vschedSetNextFrameForceGarbage (RETAIL KERNEL 0x4001BB20)
// RETAIL-UPGRADE: replaces PREVIEW behaviour at KERNEL 0x40002018 -- a failed gbPtn allocation asks the next frame's collector to run in full instead of compacting in place.
// UPGRADED: mods -- vschedSetNextFrameForceGarbage is hookable
inline void vschedSetNextFrameForceGarbage() {
    AOM_MOD_HOOK(vschedSetNextFrameForceGarbage);
    schedForceGarbageRequest = 1;  // 4001bb24..2c
}

// Exact port of gcTimeBudgetCheck (RETAIL KERNEL 0x4001BC78), unnamed FUN_4001bc78
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4001A5F0 -- a forced collection keeps walking past the VBlank and the time budget.
// UPGRADED: mods -- gcTimeBudgetCheck is hookable
// The continuation the GP loop hands iosMallocGarbageTickProc: keep collecting while no VBlank has
// passed since the loop sampled vintr and the tcount since the vscheduler's last VBlank stamp is
// under 2124999.75. PREVIEW cells: vintr 0x400332FC, stamp 0x400BA110.
inline std::int32_t gcTimeBudgetCheck(std::int32_t vintr) {
    AOM_MOD_HOOK(gcTimeBudgetCheck, vintr);
    if (schedForceGarbageRequest != 0)
        return 1;  // 4001bc80 / 4001bc88 bne
    if (vintr != vIntrCount())  // 4001a608 / 4001a60c bnel
        return 0;
    const std::uint64_t elapsed =
        ::kernel::platform::iosGetTCountExtension() - vschedLastTCount();                // 4001a614..24 dsubu
    return static_cast<float>(elapsed) < 2124999.75f ? 1 : 0;                               // 4001a628..64 (u64->float)
}

// Exact port of iosAddISchedulerTaskList (PREVIEW KERNEL 0x4001A3D0)
// UPGRADED: mods -- iosAddISchedulerTaskList is hookable
inline void iosAddISchedulerTaskList(void* func, int32_t priority) {
    AOM_MOD_HOOK(iosAddISchedulerTaskList, func, priority);
    std::int32_t index = 0;            // 4001a3d4 daddu a2,zero,zero
    std::uint32_t slot = cell::kernel::ischedulerTaskTable;  // 4001a3d0/3d8
    do {
        if (*::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(slot)) ==
            0u) {  // 4001a3e0/3e4 lw / bnel
            *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(slot + 4u)) =
                priority;  // 4001a3ec sw a1,4(v1)
            *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(slot)) =
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(func));  // 4001a3f4 sw a0,0(v1)
            return;                                                                  // 4001a3f0 jr ra
        }
        ++index;     // 4001a3e8 likely-slot
        slot += 8u;  // 4001a400 delay slot
    } while (index < 3);  // 4001a3f8/3fc slti / bne
    __debugbreak();  // 4001a404 break
}  // 4001a408/40c jr ra / nop

// Exact port of iosGetISchedulerExecCnt (PREVIEW KERNEL 0x4001A410)
// UPGRADED: mods -- iosGetISchedulerExecCnt is hookable
inline int32_t iosGetISchedulerExecCnt() {
    AOM_MOD_HOOK(iosGetISchedulerExecCnt);
    return ischedulerExecCount();  // 4001a410/418 lui / lw
}

// Exact port of iosSetISchedulerSubthreadTask (PREVIEW KERNEL 0x4001A498):
// UPGRADED: mods -- iosSetISchedulerSubthreadTask is hookable
inline void iosSetISchedulerSubthreadTask(void* func) {
    AOM_MOD_HOOK(iosSetISchedulerSubthreadTask, func);
    ischedulerSubthreadTask() =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(func)));
}

// Exact port of ischedRestart (PREVIEW KERNEL 0x4001A460)
// 0x400BA120 (sect-11 + 0x834E0) is the stop nesting counter; the GP loop (0x4001A068/190) and
// the vscheduler's tickProcSound argument (0x4001A550) read it. The T0_MODE (0x10000010) CUE set
// on the outermost release is EE MMIO; its host equivalent is TimerState::startT0.
inline void ischedRestart() {
    std::int32_t* const depth = &ischedStopDepth();
    *depth = *depth - 1;  // 4001a468..70
    if (*depth == 0) {    // 4001a474 lw a0 / bne
        // 4001a47c..8c T0_MODE |= 0x80 (CUE): the host Timer 0 clock counts again
        ::kernel::platform::getKernelPlatform().timer.startT0(SDL_GetPerformanceCounter());
    }
}

// Exact port of ischedStop (PREVIEW KERNEL 0x4001A420)
// The counter is the one ischedRestart describes; the T0_MODE CUE clear on the outermost stop
// maps to TimerState::stopT0.
inline void ischedStop() {
    std::int32_t* const depth = &ischedStopDepth();
    if (*depth == 0) {  // 4001a428 lw / bne
        // 4001a434..44 T0_MODE &= ~0x80 (CUE): the host Timer 0 clock stops
        ::kernel::platform::getKernelPlatform().timer.stopT0(SDL_GetPerformanceCounter());
    }
    *depth = *depth + 1;  // 4001a448..50
}

}  // namespace kernel
