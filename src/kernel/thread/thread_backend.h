#pragma once

#include "../kernel_decls.h"
#include "sub_thread_env_struct.h"
#include <intrin.h>  // __debugbreak() -- the R5900 BREAK traps in iosAddISchedulerTaskList
                     // (0x4001A404) and iosRecvMsg (0x40004880). It was arriving only
                     // transitively via isys/isys.h, and thread_backend.h is included FIRST in
                     // some TUs (gamecore/path/ai_path_work_update.h:39), so make it explicit.

#include "../sound/iop/iop_ram_backend.h"  // iosIopRead writes IOP RAM
#include "../platform/coop_context_backend.h"
#include "../platform/display_pacing_backend.h"

// The host map from a PS2 code word to its body (link/bridges/resolve_host_thread_entry.h),
// consulted by isysJumpSubThread below. `inline` matches the definition.
namespace gamecore {
inline void* resolveHostThreadEntry(void* entry);
}
extern "C" void aomcc_isysSubThreadHostFiber(std::int32_t objPtr, std::int32_t entry,
                                             std::int32_t stackSize);  // link/link_bridges.h

namespace kernel {
// PS2 code address -> host body, rule 4(b) glue defined in ee_thread_backend.h.
inline void (*eeResolveThreadEntry(std::uint32_t ps2Entry))();
inline int32_t (*eeResolveIntcHandler(std::uint32_t ps2Handler))();
inline void eeCallPs2Function(std::uint32_t ps2Fn, std::int32_t a0);
inline void eeBindRecordToCurrentThread(std::uint32_t record);

// Host equivalent of InitNet (PREVIEW KERNEL 0x40004FD8) -- 92 instructions.
inline void InitNet() { /* rule 4(a): IOP/SIF RPC + host-link TCP, see above */ }

// Host equivalent of SubThreadTerminateRestorePoint (PREVIEW KERNEL 0x4001C418)
inline void SubThreadTerminateRestorePoint() {
    /* raw R5900 context restore — fiber scheduler owns teardown; see above */
}

// Host equivalent of bootGPThread (RETAIL KERNEL 0x40016DB0)
// runtime.h runs InitDL (40016dc4) just before this. The GS CSR and IMR writes, the interrupt
// handler, the GP thread a0 is stored for (40016e48) and iosSyncV are PS2 hardware and bgfx's render
// thread.
inline void bootGPThread(int32_t /*gpThreadArg*/) {
    iosSetScreenEnv();                // 40016e1c
    platform::set_nowloadingflag(1);  // 40016e60
}

// Host equivalent of iosCreateSema (PREVIEW KERNEL 0x40000A60)
inline int32_t iosCreateSema(int32_t initCount, int32_t maxCount) {
    auto& ts = getThreadSystem();
    for (int i = 1; i < SEMA_MAX; i++) {
        if (!ts.semas[i].active) {
            ts.semas[i].active = true;
            ts.semas[i].count = initCount;
            ts.semas[i].maxCount = maxCount;
            return i;
        }
    }
    return -1;
}

// Host equivalent of iosDeleteSema (PREVIEW KERNEL 0x40000AA0)
inline void iosDeleteSema(int32_t semaId) {
    auto& ts = getThreadSystem();
    if (semaId >= 0 && semaId < SEMA_MAX)
        ts.semas[semaId] = {};
}

// Host equivalent of iosGetIopTotalFreeMemSize (PREVIEW KERNEL 0x4001D9F8). Callee names from the KERNEL.XFF
inline int32_t iosGetIopTotalFreeMemSize() {
    return 0x00200000;  // host stand-in for sceSifQueryTotalFreeMemSize(); see above
}

// Host equivalent of iosGetSecondFromTCount (PREVIEW KERNEL 0x40000BB8). Returns SECONDS as a FLOAT.
// The binary divides by 150 000 000 (lui/ori 0x08F0D180, RETAIL 0x40000DBC); a negative count keeps
// its sign here, where the binary's unsigned float conversion would not.
inline float iosGetSecondFromTCount(int64_t tcount) {
    return static_cast<float>(static_cast<double>(tcount) / 150000000.0);
}

// Host equivalent of iosGetTCount (PREVIEW KERNEL 0x40000B78)
// UNRECOVERABLE: a host frame can stall in ways the PS2 never does (breakpoint, window drag,
// synchronous load). Choice: one frame's delta is capped at 4 fields, the same "fell behind,
// resync" bound the runtime.h pacing uses; below 15 fps the game slows rather than jumps.
// Headless (no display) and AOM_NO_FPS_CAP runs advance exactly one field per frame in which
// Timer 0 counted, so the log gates stay reproducible.
inline int64_t iosGetTCount() {
    auto& t = ::kernel::platform::getKernelPlatform().timer;
    static const bool s_frameLocked =
        std::getenv("AOM_NO_FPS_CAP") != nullptr || std::getenv("AOM_HEADLESS") != nullptr;
    // The count is EE BUSCLK units: Timer 0 counts BUSCLK (T0_MODE 0x280, RETAIL 0x40000D28) and its
    // overflow handler adds 0x10000 (0x400010D4). The fixed frame-rate steps add 1/30 s in them.
    constexpr int64_t kBusClk = 150000000;
    static uint64_t s_lastPerf = ~0ull;
    static uint64_t s_lastT0 = 0;
    static int64_t s_clock = 0;        // BUSCLK
    static int64_t s_rem = 0;          // host ticks * kBusClk not yet a whole BUSCLK tick
    if (t.cachedPerf != s_lastPerf) {  // new render frame (updateFrame ran)
        const bool hz50 =
            ::kernel::platform::displaymode() == 1 || ::kernel::platform::getKernelPlatform().vintr.movieClock50;
        const uint64_t field = t.perfFreq / (hz50 ? 50u : 60u);
        uint64_t elapsed = field;
        // A frame-locked field is an exact BUSCLK count: one built from the host counter's frequency
        // (10 MHz on Windows, 1 GHz on Linux) truncates differently on each OS.
        bool exactField = s_frameLocked;
        if (s_lastPerf != ~0ull) {
            const uint64_t counted = t.cachedT0Perf - s_lastT0;
            if (const int64_t paced = ::kernel::platform::displayPacing().field; s_frameLocked || paced != 0) {
                // frame_interpolation: one field of the VBlank clock per pass, as a frame-locked run.
                if (counted == 0) {
                    elapsed = 0;
                    exactField = false;
                } else if (paced != 0) {
                    elapsed = static_cast<uint64_t>(paced);
                    exactField = false;
                }
            } else {
                elapsed = (counted > 4u * field) ? 4u * field : counted;
            }
        }
        s_lastPerf = t.cachedPerf;
        s_lastT0 = t.cachedT0Perf;
        // the debug transport (--cutscene-fast, the Cutscene Director) scales it here so every
        // game clock moves at one rate.
        if (exactField) {
            const long long bus = kBusClk / (hz50 ? 50 : 60);
            s_clock += static_cast<int64_t>(::aom::dbg::scaleHostTickQuantum(bus, kBusClk));
        } else {
            const int64_t freq = static_cast<int64_t>(t.perfFreq);
            s_rem +=
                static_cast<int64_t>(::aom::dbg::scaleHostTickQuantum(static_cast<long long>(elapsed), t.perfFreq)) *
                kBusClk;
            s_clock += s_rem / freq;
            s_rem %= freq;
        }
    }
    return s_clock;
}

// Host equivalent of iosInitIntrSystem (PREVIEW KERNEL 0x40000AC8) -- 44 instructions.
inline void iosInitIntrSystem() { /* rule 4(a): EE Timer 0/1 + INTC + CreateSema, see above */ }

// Host equivalent of iosIopRead (PREVIEW KERNEL 0x40000278)
// The host-file arm (0x400003B0): seek the stream file to lsn << 11 and move sectorCount * 2048
// bytes into IOP RAM through 8 KB EE bounces (LoaderSysFRead + iosEE2IopRequest). The host CD
// stream reads sequentially from the same FILE, so its position is restored afterwards, which is
// what the disc arm (sceCdReadIOPm, 0x400002D4) leaves untouched.
inline void iosIopRead(int32_t lsn, int32_t sectorCount, int32_t iopAddr) {
    auto& s = getCdStream();
    if (!s.fp && !s.overlay)
        return;
    int64_t saved = 0;
    if (s.fp) {
#ifdef _WIN32
        saved = _ftelli64(s.fp);
#else
        saved = ftello(s.fp);
#endif
    }
    int64_t at = static_cast<int64_t>(static_cast<uint32_t>(lsn)) << 11;  // 400003b4 dsll32/dsrl
    std::uint32_t dst = static_cast<std::uint32_t>(iopAddr);
    if (s.overlay && sectorCount > 0)
        discAwait(static_cast<uint64_t>(at), static_cast<uint64_t>(sectorCount) << 11);
    static std::uint8_t s_bounce[0x2000];                 // the 0x2000-byte frame buffer at sp+0x30
    for (int32_t left = sectorCount << 11; left > 0;) {   // 400003bc sll s1,s3,11
        const int32_t n = left < 0x2000 ? left : 0x2000;  // 400003e0..e8
        if (s.overlay) {
            discTake(static_cast<uint64_t>(at), s_bounce, static_cast<size_t>(n));
        } else {
            cdStreamSeek(s.fp, at);
            std::fread(s_bounce, 1, static_cast<size_t>(n), s.fp);  // 400003f4 LoaderSysFRead
        }
        iop::iopWrite(dst, s_bounce, static_cast<std::uint32_t>(n));  // 40000408 iosEE2IopRequest
        at += n;
        dst += static_cast<std::uint32_t>(n);  // 40000428
        left -= n;                             // 40000420
    }
    if (s.fp)
        cdStreamSeek(s.fp, saved);
}

namespace recover_host {
inline int formatGuarded(char* buf, std::size_t n, const char* fmt, std::va_list ap) {
#if defined(_WIN32)
    __try {
        return std::vsnprintf(buf, n, fmt, ap);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
#else
    return std::vsnprintf(buf, n, fmt, ap);
#endif
}
}  // namespace recover_host

// Host equivalent of iosJumpRecoverPoint (PREVIEW KERNEL 0x40006C28)
inline void iosJumpRecoverPoint(const char* fmt, ...) {
    // (1) 40006c80  vsprintf(<bss11+0xD5C8>, fmt, va) — ONE static buffer, as the binary has
    //     exactly one .bss cell for it.
    static char s_recoverMsg[1024];
    s_recoverMsg[0] = '\0';
    if (fmt != nullptr) {
        std::va_list ap;
        va_start(ap, fmt);
        const int n = recover_host::formatGuarded(s_recoverMsg, sizeof(s_recoverMsg), fmt, ap);
        va_end(ap);
        if (n < 0) {
            std::snprintf(s_recoverMsg, sizeof(s_recoverMsg), "<recover message at 0x%08X is not readable on the host>",
                          static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(fmt)));
        }
    } else {
        // The zero-argument spelling below: this call site never carried the PS2 message.
        std::snprintf(s_recoverMsg, sizeof(s_recoverMsg), "<call site carries no PS2 message>");
    }

    auto& ts = ::kernel::platform::getKernelPlatform().threading;
    const int tid = ts.currentThread;
    std::fflush(stdout);
    std::fprintf(stderr, "\n[recover] iosJumpRecoverPoint: %s", s_recoverMsg);
    const std::size_t msgLen = std::strlen(s_recoverMsg);
    if (msgLen == 0 || s_recoverMsg[msgLen - 1] != '\n')
        std::fputc('\n', stderr);
    std::fprintf(stderr, "[recover] in threadid: %d\n", tid);  // 0x00136320

    // (3) 0x00100A58 arm (B) — not the loader thread: park this task for ever.  0x00100BE8/BF0.
#if defined(_WIN32)
    if (ts.fiberMode && ts.mainFiber != nullptr && tid > 0 && tid < ::kernel::platform::MAX_THREADS &&
        ts.threads[tid].fiber != nullptr) {
        std::fprintf(stderr,
                     "[recover] hit 'reset' or push 'start key on pad-1' to restart system.\n"
                     "[recover] cooperative task %d parked permanently; the scheduler continues.\n",
                     tid);
        std::fflush(stderr);
        for (;;) {
            ts.threads[tid].active = false;  // isysWakeupSubThread skips !active for ever after
            SwitchToFiber(ts.mainFiber);     // == SleepThread(); the loop == 0x00100BF0
        }
    }
#else
    if (ts.fiberMode && ts.mainFiber != nullptr && tid > 0 && tid < ::kernel::platform::MAX_THREADS &&
        ts.threads[tid].fiber != nullptr) {
        std::fprintf(stderr,
                     "[recover] hit 'reset' or push 'start key on pad-1' to restart system.\n"
                     "[recover] cooperative task %d parked permanently; the scheduler continues.\n",
                     tid);
        std::fflush(stderr);
        for (;;) {
            ts.threads[tid].active = false;
            ::kernel::platform::hostFiberSwitch(static_cast<::kernel::platform::HostFiber*>(ts.mainFiber));
        }
    }
#endif

    // (3) 0x00100A58 arm (A) — the loader thread: restore the loader's sp and re-enter the
    //     loader's main (0x001039C0).  There is no host loader image to re-enter.
    std::fprintf(stderr, "[recover] no cooperative task is current: this is the loader-thread arm "
                         "(0x00100AC4..0x00100AF4), where the EE resets and the loader re-runs.\n"
                         "[recover] the host has no loader to re-enter — ending the run.\n");
    std::fflush(nullptr);
    std::_Exit(108);
}

// Host equivalent of iosResetCpuRapCounter (PREVIEW KERNEL 0x40000C90) -- 11 instructions.
inline void iosResetCpuRapCounter(int32_t /*mode*/) { /* rule 4(a): EE Timer 1 restart, see above */ }

// Host equivalent of iosResetGraph (PREVIEW KERNEL 0x40014FA0)
inline void iosResetGraph() { /* bgfx handles GS reset */ }

// Host equivalent of iosResetPath (PREVIEW KERNEL 0x40015550)
inline void iosResetPath() { /* GS path reset — bgfx handles */ }

// Exact port of iosSetIVSyncMode (PREVIEW KERNEL 0x4001A4A8)
// UPGRADED: mods -- iosSetIVSyncMode is hookable
inline void iosSetIVSyncMode(int32_t mode) {
    AOM_MOD_HOOK(iosSetIVSyncMode, mode);
    ivSyncMode() = mode;  // 4001a4b0 sw a0
}

// Host equivalent of iosSignalIopSema (PREVIEW KERNEL 0x4001DA90): signal IOP coprocessor semaphore.
inline void iosSignalIopSema() { /* no IOP on PC */ }

// Host equivalent of iosSignalMalloc (PREVIEW KERNEL 0x40003700): release malloc mutex
inline void iosSignalMalloc() { /* PC malloc is thread-safe */ }

// Host equivalent of iosSyncPath (PREVIEW KERNEL 0x40013FF0)
inline void iosSyncPath() { /* sync DMA path — bgfx is sync */ }

// Host equivalent of iosSyncV (PREVIEW KERNEL 0x400155B0)
inline void iosSyncV() { /* VSync wait — SDL handles */ }

// Host equivalent of iosUsbSerialPrintf (PREVIEW KERNEL 0x40006190)
inline void iosUsbSerialPrintf(const char* /*fmt*/, ...) { /* USB debug serial — not needed */ }

// UNRECOVERABLE: what that stub DOES.  Whether the loader's undefined-function stub prints,
// returns silently, or panics is not decidable from these four images — the stub lives in the
// XFF loader, not in any module the game ships here.  CHOICE (a choice, not a derivation):
// no-op.  Tie-breaker — it matches iosUsbSerialPrintf directly above, this tree's existing
// debug-output sink, and a no-op cannot manufacture console output the console never produced.
inline void dbgPrintf(const char* /*fmt*/, ...) { /* debug console — unresolved import on PS2 */ }

// Host equivalent of iosWaitDMA (PREVIEW KERNEL 0x400159C8): poll DMA channel status register
inline void iosWaitDMA() { /* bgfx transfers are synchronous */ }

// Host equivalent of iosWaitGPFinish (PREVIEW KERNEL 0x40015D68): poll GS path status
inline void iosWaitGPFinish() { /* bgfx rendering is synchronous */ }

// Host equivalent of iosWaitIopSema (PREVIEW KERNEL 0x4001DA70): wait on IOP coprocessor semaphore
inline void iosWaitIopSema() { /* no IOP on PC */ }

// Host equivalent of iosWaitMalloc (PREVIEW KERNEL 0x400036E0): acquire malloc mutex
inline void iosWaitMalloc() { /* PC malloc is thread-safe */ }

// Host equivalent of iosWaitVU1 (PREVIEW KERNEL 0x400159F0): poll VU1 microprogram status
inline void iosWaitVU1() { /* no VU1 on PC */ }

// Host equivalent of ioskernel (PREVIEW KERNEL 0x40006AB8)
// Rule 4(b): the KERNEL module entry the boot loader calls; runtime.h's iosInit runs its boot chain.
inline void ioskernel() { /* PC boot sequence in runtime.h */ }

// Host equivalent of isysDeleteSubThread (PREVIEW KERNEL 0x4001BD50)
inline void isysDeleteSubThread(int32_t objPtr) {
    const std::uint32_t obj = static_cast<std::uint32_t>(objPtr);
    const std::uint32_t sel = static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type) - 6u;
    const std::uint32_t ctx = (sel < 28u && ((0x088101E9u >> sel) & 1u)) ? obj + 0x20u : 0u;
    if (::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->ownsStack != 0)  // 4001bd94
        iosFree(reinterpret_cast<void*>(static_cast<std::uintptr_t>(                // 4001bda4
            ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->stackBase)));
    if (objPtr == 0)
        return;
    auto& th = ::kernel::platform::getKernelPlatform().threading;
    for (int i = 1; i < ::kernel::platform::MAX_THREADS; i++) {
        if (th.threads[i].inUse && th.threads[i].fiber && !th.threads[i].deletePending &&
            th.threads[i].psObj == objPtr) {
            th.deleteThread(i);
            return;
        }
    }
}

// Host equivalent of isysGetSubThreadStackUse (PREVIEW KERNEL 0x4001C8D0)
inline int32_t isysGetSubThreadStackUse(int32_t /*threadIdx*/) {
    return 0; /* stack tracking not needed on PC — heap allocated */
}

// Host equivalent of isysGetThisSubThread (PREVIEW KERNEL 0x4001C5D8)
inline int32_t isysGetThisSubThread() {
    return ::kernel::platform::getKernelPlatform().threading.currentPsObj;
}

// Host equivalent of isysInitSubThreadExecEnv (PREVIEW KERNEL 0x4001BC70)
inline void isysInitSubThreadExecEnv(int32_t objPtr, int32_t entry) {
    const std::uint32_t obj = static_cast<std::uint32_t>(objPtr);
    const std::uint32_t sel = static_cast<std::uint32_t>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type) - 6u;
    const std::uint32_t ctx = (sel < 28u && ((0x088101E9u >> sel) & 1u)) ? obj + 0x20u : 0u;
    const std::uint32_t top = ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->stackBase +
                              ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->stackSize;
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->entry = static_cast<std::uint32_t>(entry);
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->resumePc = static_cast<std::uint32_t>(entry);
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->stackTop = top;  // 4001bcc4

    auto& ts = ::kernel::platform::getKernelPlatform().threading;
    for (int i = 1; objPtr != 0 && i < ::kernel::platform::MAX_THREADS; i++) {
        auto& t = ts.threads[i];
        if (!t.inUse || t.deletePending || t.psObj != objPtr)
            continue;
        void* host = reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(entry)));
        host = ::gamecore::resolveHostThreadEntry(host);
        t.entry = host;
        t.jumpPending = false;
        t.returned = false;
        t.started = false;
        t.active = true;
#ifdef _WIN32
        if (ts.fiberMode && t.fiber && GetCurrentFiber() != t.fiber) {
            DeleteFiber(t.fiber);
            const SIZE_T fiberStack =
                static_cast<SIZE_T>(t.stackSize > ::kernel::platform::ThreadingState::kHostMinFiberStack
                                        ? t.stackSize
                                        : ::kernel::platform::ThreadingState::kHostMinFiberStack);
            t.fiber = CreateFiberEx(0, fiberStack, 0, ::kernel::platform::ThreadingState::fiberEntryProc,
                                    reinterpret_cast<void*>(static_cast<intptr_t>(i)));
        }
#else
        if (ts.fiberMode && t.fiber && ::kernel::platform::hostFiberCurrent() != t.fiber) {
            ::kernel::platform::hostFiberDelete(static_cast<::kernel::platform::HostFiber*>(t.fiber));
            const std::size_t fiberStack =
                static_cast<std::size_t>(t.stackSize > ::kernel::platform::ThreadingState::kHostMinFiberStack
                                             ? t.stackSize
                                             : ::kernel::platform::ThreadingState::kHostMinFiberStack);
            t.fiber =
                ::kernel::platform::hostFiberCreate(fiberStack, ::kernel::platform::ThreadingState::fiberEntryProc,
                                                    reinterpret_cast<void*>(static_cast<intptr_t>(i)));
        }
#endif
        break;
    }
}

// Host equivalent of isysJumpSubThread (PREVIEW KERNEL 0x4001C7F0)
inline void isysJumpSubThread(void* newEntry, void* arg) {
    auto& ts = ::kernel::platform::getKernelPlatform().threading;
    const int id = ts.currentThread;
    if (id > 0 && id < ::kernel::platform::MAX_THREADS) {
        void* host = newEntry;
        if (reinterpret_cast<std::uintptr_t>(host) < 0x100000000ULL)
            host = ::gamecore::resolveHostThreadEntry(host);
        ts.threads[id].entry = host;  // 4001c880 sw v1,bss+0x6708
        ts.threads[id].work = arg;    // 4001c870 sw s1,bss+0x6704
        ts.threads[id].entryArg =
            static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(arg)));  // 4001c8a8
        ts.threads[id].jumpPending = true;  // 4001c8ac j 0x4001C234
    } else {
        static int s_dropped = 0;
        if (s_dropped < 16) {
            ++s_dropped;
            std::fprintf(stderr, "[sched] isysJumpSubThread(0x%llx) outside a fiber — transfer dropped\n",
                         static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(newEntry)));
        }
    }
}

// Host equivalent of isysSleepSubThread (PREVIEW KERNEL 0x4001C274):
// UNRECOVERABLE: the binary's register save/restore has no host counterpart, so the
//   SWITCH is a rule-4(b) fiber-scheduler equivalent. The choice is to switch here and not
//   only set the flag: without the SwitchToFiber the caller keeps running, and every
//   `while (flag) { ...; isysSleepSubThread(); }` in scrRunExecYieldDispatcher becomes a hot
//   spin -- measured 2026-09-22 as a 44-minute, 2603-CPU-second live-lock at the first scrRun
//   of scriptTaskMainLoop frame 0. Tie-breaker: 0x4001C274 cannot return before another task
//   has run, because its callers busy-wait on cells only another task writes.
inline void isysSleepSubThread() {
    ::kernel::platform::getKernelPlatform().threading.yieldThread();
}

// Host equivalent of isysStartSubThread (PREVIEW KERNEL 0x4001BCC8)
inline int32_t isysStartSubThread(int32_t objPtr, int32_t arg) {
    // The saved-a0 slot 4001bd2c writes is what 0x4001C1AC loads before entering; the host cell is
    // the object's fiber's entryArg, which the host entry trampolines read.
    {
        auto& th = ::kernel::platform::getKernelPlatform().threading;
        for (int i = 1; objPtr != 0 && i < ::kernel::platform::MAX_THREADS; i++) {
            auto& t = th.threads[i];
            if (!t.active || t.deletePending || !t.fiber || t.psObj != objPtr)
                continue;
            t.entryArg = static_cast<std::int32_t>(static_cast<std::uint32_t>(arg));
            break;
        }
    }
    // 4001bcd4..bd08: ctx = obj+0x20 for types 6, 9, 11-14, 22, 29, 33 (table 0x40035D00), else 0.
    const std::uint32_t sel =
        static_cast<std::uint32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(objPtr))->type) -
        6u;
    const std::uint32_t ctx =
        (sel < 28u && ((0x088101E9u >> sel) & 1u)) ? static_cast<std::uint32_t>(objPtr) + 0x20u : 0u;
    ::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->finished = 0;  // 4001bd40
    return isysWakeupSubThread(objPtr);                         // 4001bd44
}

// Debug tools (debug/ui/eye_glow_ui.h, colossus freeze): wakeHold true leaves the object's thread asleep
// this frame; wakeAfter runs once its wake is over, slept or held.
inline bool (*wakeHold)(int32_t objPtr) = nullptr;
inline void (*wakeAfter)(int32_t objPtr) = nullptr;

// Host equivalent of isysWakeupSubThread (PREVIEW KERNEL 0x4001BE68)
inline int32_t isysWakeupSubThread(int32_t objPtr) {
    // 4001be70..bea8: ctx = obj+0x20 for types 6, 9, 11-14, 22, 29, 33 (table 0x40035E50), else 0.
    const std::uint32_t sel =
        static_cast<std::uint32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(objPtr))->type) -
        6u;
    const std::uint32_t ctx =
        (sel < 28u && ((0x088101E9u >> sel) & 1u)) ? static_cast<std::uint32_t>(objPtr) + 0x20u : 0u;
    std::uint32_t* const finished = &::kernel::ps2mem::ps2ptr<::kernel::IsysSubThreadEnv>(ctx)->finished;
    if (*finished != 0)
        return 1;  // 4001beb0/b4/b8
    if (wakeHold && wakeHold(objPtr)) {
        if (wakeAfter)
            wakeAfter(objPtr);
        return 0;
    }

    auto& th = ::kernel::platform::getKernelPlatform().threading;
    bool done = false;  // 4001bedc
    for (int i = 1; objPtr != 0 && i < ::kernel::platform::MAX_THREADS; i++) {
        auto& t = th.threads[i];
        if (!t.active || t.deletePending || !t.fiber || t.psObj != objPtr)
            continue;
        t.sleeping = false;
        th.currentThread = i;
        th.currentPsObj = objPtr;  // 4001becc
#ifdef _WIN32
        ::kernel::platform::ThreadingState::fibLog("wake   -> thread %d psObj=0x%08x", i,
                                                   static_cast<unsigned>(objPtr));
        {
            // coop: the object's thread runs in its player's context (player 0 unless registered).
            ::kernel::platform::coop::onEeSwitch(::kernel::getThreadSystem().currentThread);
            const ::kernel::platform::coop::Scope coopScope(
                ::kernel::platform::coop::playerOfObject(static_cast<std::uint32_t>(objPtr)));
            const ::kernel::platform::coop::PadScope padScope(
                ::kernel::platform::coop::padPlayerOfObject(static_cast<std::uint32_t>(objPtr)));
            SwitchToFiber(t.fiber);
        }
        ::kernel::platform::ThreadingState::fibLog("wake   <- thread %d", i);
#else
        ::kernel::platform::ThreadingState::fibLog("wake   -> thread %d psObj=0x%08x", i,
                                                   static_cast<unsigned>(objPtr));
        {
            ::kernel::platform::coop::onEeSwitch(::kernel::getThreadSystem().currentThread);
            const ::kernel::platform::coop::Scope coopScope(
                ::kernel::platform::coop::playerOfObject(static_cast<std::uint32_t>(objPtr)));
            const ::kernel::platform::coop::PadScope padScope(
                ::kernel::platform::coop::padPlayerOfObject(static_cast<std::uint32_t>(objPtr)));
            ::kernel::platform::hostFiberSwitch(static_cast<::kernel::platform::HostFiber*>(t.fiber));
        }
        ::kernel::platform::ThreadingState::fibLog("wake   <- thread %d", i);
#endif
        th.currentPsObj = 0;
        th.currentThread = 0;
        if (t.returned)
            done = true;  // 4001c264
        if (t.deletePending)
            th.deleteThread(i);  // back on mainFiber now
        break;
    }
    *finished = done;  // 4001c5c0/c4
    if (wakeAfter)
        wakeAfter(objPtr);
    return static_cast<std::int32_t>(done);
}

}  // namespace kernel

namespace kernel {
namespace platform {
// Host equivalent of iosGetTCountExtension (PREVIEW KERNEL 0x40000B90)
inline uint64_t iosGetTCountExtension() {
    return static_cast<uint64_t>(::kernel::iosGetTCount());
}

}  // namespace platform
}  // namespace kernel

#include "ios_kernel.h"
#include "ios_thread.h"
#include "ios_message.h"
#include "scheduler.h"
#include "gp_frame.h"
#include "sub_thread.h"

#include "ee_thread_backend.h"  // the EE system-thread seam (rule 4(b))
