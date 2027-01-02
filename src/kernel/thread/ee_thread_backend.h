#pragma once
#include "../../debug/debug_hooks_backend.h"
// UNRECOVERABLE: the EE kernel ROM is not in the repo, so its other error returns, its semaphore
// wake order and its id numbering cannot be read. CHOICES: every syscall returns the id on
// success and -1 on any error; a wake aimed at another thread not in WAIT-SLEEP increments its
// wakeup count (iosSleepThread and iosWakeupThread rely on it); SignalSema
// wakes waiters FIFO; semaphore id 0, like thread id 0, is never handed out (iosCreateSema).
// Tie-breaker: the fewest states a caller can observe -- a sema-id cell the host never writes
// reads 0, and a reserved 0 makes that wait the EE error instead of a block on another semaphore.

#include "../kernel_decls.h"
#include "../debug/crash_handler.h"
#include "thread_id_map.h"
#include "../platform/coop_context_backend.h"

namespace kernel {

// AOM_TRACE_EE: host diagnostic inside the rule-4(b) seam, off by default.
inline bool eeTrace() {
    static const bool on = AOM_DBG_ON(TraceEe);
    return on;
}

// CHOICE: a host fiber reserves max(PS2 stack size, 1MB). PS2 stacks (0x1000..0x10000) are sized
// for MIPS frames; the same logic in x64 frames overflows them. Tie-breaker: the value
// ThreadingState::kHostMinFiberStack already uses for the sub-thread fibers.
constexpr int32_t kEeHostMinFiberStack = 0x100000;

#ifdef _WIN32
inline void CALLBACK eeThreadFiberProc(LPVOID param) {
    ::kernel::debug::fiberStackGuarantee();
    const int32_t id = static_cast<int32_t>(reinterpret_cast<intptr_t>(param));
    ThreadSystem& ts = getThreadSystem();
    for (;;) {
        if (ts.threads[id].hostEntry)
            ts.threads[id].hostEntry();
        ts.ExitThread();  // returns only when StartThread restarts this thread
    }
}
#else
inline void eeThreadFiberProc(void* param) {
    const int32_t id = static_cast<int32_t>(reinterpret_cast<intptr_t>(param));
    ThreadSystem& ts = getThreadSystem();
    for (;;) {
        if (ts.threads[id].hostEntry)
            ts.threads[id].hostEntry();
        ts.ExitThread();
    }
}
#endif

// The host main context becomes an EE thread in RUN state (the boot ELF's main thread). Nothing
// can be scheduled before this: with no current EE context there is nothing to switch back to.
inline int32_t ThreadSystem::InitMainThread(int32_t priority) {
    if (currentThread != 0)
        return currentThread;
    ::kernel::platform::getKernelPlatform().threading.convertToFiber();
    for (int32_t i = 1; i < THREAD_MAX; ++i) {
        if (threads[i].active)
            continue;
        threads[i] = {};
        threads[i].active = true;
        threads[i].priority = priority;
        threads[i].state = EeThreadState::Run;
#ifdef _WIN32
        threads[i].hostFiber = GetCurrentFiber();
#else
        threads[i].hostFiber = ::kernel::platform::hostFiberCurrent();
#endif
        currentThread = i;
        hostMainThread = i;
        return i;
    }
    return -1;
}

// Id 0 is reserved: the KERNEL's ios* layer reads handle 0 as "the current thread".
inline int32_t ThreadSystem::CreateThread(void (*entry)(), int32_t stackSize, int32_t priority) {
    for (int32_t i = 1; i < THREAD_MAX; ++i) {
        if (threads[i].active)
            continue;
        threads[i] = {};
        threads[i].active = true;
        threads[i].priority = priority;
        threads[i].stackSize = stackSize;
        threads[i].hostEntry = entry;
        threads[i].state = EeThreadState::Dormant;
        return i;
    }
    return -1;
}

inline int32_t ThreadSystem::StartThread(int32_t id, int32_t arg) {
    if (id <= 0 || id >= THREAD_MAX || !threads[id].active)
        return -1;
    ThreadSlot& t = threads[id];
    if (t.state != EeThreadState::Dormant || t.hostEntry == nullptr)
        return -1;
#ifdef _WIN32
    if (t.ownFiber != nullptr && t.fiberSpent) {
        DeleteFiber(t.ownFiber);
        t.ownFiber = nullptr;
    }
    if (t.ownFiber == nullptr) {
        const SIZE_T size =
            static_cast<SIZE_T>(t.stackSize > kEeHostMinFiberStack ? t.stackSize : kEeHostMinFiberStack);
        t.ownFiber = CreateFiber(size, eeThreadFiberProc, reinterpret_cast<LPVOID>(static_cast<intptr_t>(id)));
        if (t.ownFiber == nullptr)
            return -1;
    }
#else
    if (t.ownFiber != nullptr && t.fiberSpent) {
        ::kernel::platform::hostFiberDelete(static_cast<::kernel::platform::HostFiber*>(t.ownFiber));
        t.ownFiber = nullptr;
    }
    if (t.ownFiber == nullptr) {
        const std::size_t size =
            static_cast<std::size_t>(t.stackSize > kEeHostMinFiberStack ? t.stackSize : kEeHostMinFiberStack);
        t.ownFiber = ::kernel::platform::hostFiberCreate(size, eeThreadFiberProc,
                                                         reinterpret_cast<void*>(static_cast<intptr_t>(id)));
        if (t.ownFiber == nullptr)
            return -1;
    }
#endif
    t.fiberSpent = false;
    t.hostFiber = t.ownFiber;
    t.startArg = arg;
    t.wakeupCount = 0;
    makeReady(id, false);
    reschedule();
    return id;
}

// A thread whose entry returns becomes DORMANT, as the EE kernel's ExitThread makes it.
inline void ThreadSystem::ExitThread() {
    const int32_t cur = currentThread;
    if (cur <= 0 || cur >= THREAD_MAX)
        return;
    threads[cur].state = EeThreadState::Dormant;
    threads[cur].wakeupCount = 0;
    threads[cur].waitSema = -1;
    reschedule();
}

inline int32_t ThreadSystem::TerminateThread(int32_t id) {
    if (id <= 0 || id >= THREAD_MAX || !threads[id].active || id == currentThread)
        return -1;
    ThreadSlot& t = threads[id];
    if (t.state == EeThreadState::Dormant)
        return -1;
    t.state = EeThreadState::Dormant;
    t.wakeupCount = 0;
    t.waitSema = -1;
    t.fiberSpent = (t.ownFiber != nullptr);
    return id;
}

inline int32_t ThreadSystem::DeleteThread(int32_t id) {
    if (id <= 0 || id >= THREAD_MAX || !threads[id].active || id == currentThread)
        return -1;
    if (threads[id].state != EeThreadState::Dormant)
        return -1;
#ifdef _WIN32
    if (threads[id].ownFiber != nullptr)
        DeleteFiber(threads[id].ownFiber);
#else
    if (threads[id].ownFiber != nullptr)
        ::kernel::platform::hostFiberDelete(static_cast<::kernel::platform::HostFiber*>(threads[id].ownFiber));
#endif
    threads[id] = {};
    return id;
}

inline int32_t ThreadSystem::GetThreadId() {
    return currentThread;
}

inline int32_t ThreadSystem::SleepThread() {
    const int32_t cur = currentThread;
    if (cur <= 0 || cur >= THREAD_MAX)
        return -1;
    if (threads[cur].wakeupCount > 0) {
        --threads[cur].wakeupCount;
        return cur;
    }
    threads[cur].state = EeThreadState::WaitSleep;
    if (eeTrace() && cur == hostMainThread)
        std::fprintf(stderr, "[ee-seam] host-main blocks in SleepThread\n");
    reschedule();
    return cur;
}

inline int32_t ThreadSystem::WakeupThread(int32_t id) {
    if (id <= 0 || id >= THREAD_MAX || !threads[id].active)
        return -1;
    ThreadSlot& t = threads[id];
    if (t.state == EeThreadState::Dormant)
        return -1;
    if (id == currentThread)
        return id;
    if (t.state == EeThreadState::WaitSleep) {
        makeReady(id, false);
        reschedule();
    } else {
        ++t.wakeupCount;
    }
    return id;
}

// Interrupt-context form: it readies the thread and leaves the switch to raiseIntc's return.
inline int32_t ThreadSystem::iWakeupThread(int32_t id) {
    if (id <= 0 || id >= THREAD_MAX || !threads[id].active)
        return -1;
    ThreadSlot& t = threads[id];
    if (t.state == EeThreadState::Dormant)
        return -1;
    if (t.state == EeThreadState::WaitSleep) {
        makeReady(id, false);
        reschedulePending = true;
    } else {
        ++t.wakeupCount;
    }
    return id;
}

inline int32_t ThreadSystem::WaitSema(int32_t semaId) {
    if (semaId < 0 || semaId >= SEMA_MAX || !semas[semaId].active)
        return -1;
    if (semas[semaId].count > 0) {
        --semas[semaId].count;
        return semaId;
    }
    const int32_t cur = currentThread;
    if (cur <= 0 || cur >= THREAD_MAX)
        return -1;
    threads[cur].state = EeThreadState::WaitSema;
    threads[cur].waitSema = semaId;
    threads[cur].queueKey = ++readyTailKey;
    if (eeTrace() && cur == hostMainThread) {
        std::fprintf(stderr, "[ee-seam] host-main blocks in WaitSema(%d)\n", static_cast<int>(semaId));
    }
    reschedule();
    return semaId;
}

inline int32_t ThreadSystem::SignalSema(int32_t semaId) {
    if (semaId < 0 || semaId >= SEMA_MAX || !semas[semaId].active)
        return -1;
    int32_t waiter = 0;
    for (int32_t i = 1; i < THREAD_MAX; ++i) {
        const ThreadSlot& t = threads[i];
        if (!t.active || t.state != EeThreadState::WaitSema || t.waitSema != semaId)
            continue;
        if (waiter == 0 || t.queueKey < threads[waiter].queueKey)
            waiter = i;
    }
    if (waiter != 0) {
        threads[waiter].waitSema = -1;
        makeReady(waiter, false);
        if (inInterrupt)
            reschedulePending = true;
        else
            reschedule();
        return semaId;
    }
    if (semas[semaId].count >= semas[semaId].maxCount)
        return -1;
    ++semas[semaId].count;
    return semaId;
}

inline int32_t ThreadSystem::iSignalSema(int32_t semaId) {
    const bool was = inInterrupt;
    inInterrupt = true;
    const int32_t rc = SignalSema(semaId);
    inInterrupt = was;
    return rc;
}

inline int32_t ThreadSystem::AddIntcHandler(int32_t cause, int32_t (*handler)()) {
    if (cause < 0 || cause >= INTC_MAX)
        return -1;
    intcHandler[cause] = handler;
    return cause;
}

// sceCdSync(0): the caller blocks until the CD command in flight completes.
// UNRECOVERABLE: how long a read takes depends on the drive (seek, rotation, layer), and none of
//   it is in the binary. CHOICE: a host read budget -- the first kCdReadsPerVBlank completions
//   after a VBlank (INTC 2) return at once, and the one that uses the budget up blocks its caller
//   until the next VBlank, delivered in raiseIntc after the VBlank handler. Tie-breaker: the user
//   wants the port to stream faster than the console (no pop-in) and crash-free. 64 refills (2 MB)
//   a frame is the largest budget that passed every warp route; above it, layout objects find the
//   garbage partition full.
constexpr uint32_t kCdReadsPerVBlank = 64;
inline int32_t ThreadSystem::WaitCdSync() {
    const int32_t cur = currentThread;
    if (cur <= 0 || cur >= THREAD_MAX || intcHandler[2] == nullptr)
        return 0;
    if (++cdReadsThisVBlank < kCdReadsPerVBlank)
        return 0;
    threads[cur].state = EeThreadState::WaitCd;
    reschedule();
    return 0;
}

// file_backend.h: the sheet servicer's wait for a disc read, in the state the console's thread has while the drive
// works. Data the system has at hand comes within kAtOnce, and the load goes on in the same field.
// A disk that keeps one read waiting for kHold (asleep, or failing) holds the picture, as every read did before: the
// rider would outrun the ground. The console's drive takes about a tenth of a second for a seek.
inline void discAwait(uint64_t off, uint64_t n) {
    using namespace std::chrono_literals;
    constexpr auto kAtOnce = 1000us, kAtOncePerField = 2000us, kHold = 1000000us, kSlice = 100000us;
    ThreadSystem& ts = getThreadSystem();
    const int32_t cur = ts.currentThread;
    if (cur <= 0 || cur >= THREAD_MAX || cur == ts.hostMainThread || ts.inInterrupt || ts.intcHandler[2] == nullptr ||
        n > DiscReadAhead::kMaxWant || !discReadAheadOn() || !nicoOverlay().plainDisc(off, n))
        return;
    DiscReadAhead& ahead = discReadAhead();
    ahead.want(off, n);
    using Clock = std::chrono::steady_clock;
    const Clock::time_point t0 = Clock::now();
    static uint32_t s_field = ~0u;
    static std::chrono::microseconds s_spent{0};
    if (s_field != ts.vblankSerial) {
        s_field = ts.vblankSerial;
        s_spent = 0us;
    }
    const auto since = [&] { return std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - t0); };
    bool here = ahead.wait(off, n, std::min<std::chrono::microseconds>(kAtOnce, kAtOncePerField - s_spent));
    s_spent = std::min<std::chrono::microseconds>(s_spent + since(), kAtOncePerField);
    while (!here) {
        // A main thread that waits for this load has no picture to hold: a VBlank would only put the read off.
        const EeThreadState gp = ts.threads[ts.hostMainThread].state;
        if (since() >= kHold || (gp != EeThreadState::Ready && gp != EeThreadState::WaitFrame)) {
            here = ahead.wait(off, n, kSlice);
            continue;
        }
        ts.threads[cur].state = EeThreadState::WaitCd;
        ts.reschedule();
        here = ahead.wait(off, n, 0us);
    }
}

// Time is the seam's VBlank count (vblankSerial, one per INTC 2): the clock every blocked thread
// here already waits on, at the field rate displaymode() selects.
// UNRECOVERABLE: DelayThread is an EE-kernel import (libkernl), not in the binary, and its alarm
//   counts HSyncs, which the host does not have. CHOICE: block for the fewest whole fields that
//   cover usec. Tie-breaker: emulated time only advances by fields, so this is the earliest wake
//   at which at least usec has passed.
inline void ThreadSystem::DelayThread(uint32_t usec) {
    const int32_t cur = currentThread;
    if (cur <= 0 || cur >= THREAD_MAX || intcHandler[2] == nullptr)
        return;
    const bool pal = ::kernel::platform::displaymode() == 1;
    const uint64_t num = static_cast<uint64_t>(usec) * (pal ? 50u : 60u);
    const uint64_t den = pal ? 1000000u : 1001000u;
    const uint32_t fields = static_cast<uint32_t>((num + den - 1) / den);
    if (fields == 0)
        return;
    threads[cur].delayUntil = vblankSerial + fields;
    threads[cur].state = EeThreadState::WaitDelay;
    reschedule();
}

// An interrupt runs its handler on whatever context is current, then reschedules on return.
inline void ThreadSystem::raiseIntc(int32_t cause) {
    if (cause < 0 || cause >= INTC_MAX || intcHandler[cause] == nullptr)
        return;
    if (cause == 2) {
        ++vblankSerial;
        cdReadsThisVBlank = 0;
    }
    const bool was = inInterrupt;
    inInterrupt = true;
    intcHandler[cause]();
    if (cause == 2) {
        for (int32_t i = 1; i < THREAD_MAX; ++i) {
            if (!threads[i].active)
                continue;
            if (threads[i].state != EeThreadState::WaitCd &&
                (threads[i].state != EeThreadState::WaitDelay ||
                 static_cast<int32_t>(vblankSerial - threads[i].delayUntil) < 0))
                continue;
            makeReady(i, false);
            reschedulePending = true;
        }
    }
    inInterrupt = was;
    if (!was && reschedulePending) {
        reschedulePending = false;
        reschedule();
    }
}

inline int32_t ThreadSystem::pickReady() const {
    int32_t best = 0;
    for (int32_t i = 1; i < THREAD_MAX; ++i) {
        const ThreadSlot& t = threads[i];
        if (!t.active || t.state != EeThreadState::Ready)
            continue;
        if (best == 0 || t.priority < threads[best].priority ||
            (t.priority == threads[best].priority && t.queueKey < threads[best].queueKey)) {
            best = i;
        }
    }
    return best;
}

inline void ThreadSystem::makeReady(int32_t id, bool atHead) {
    threads[id].state = EeThreadState::Ready;
    threads[id].queueKey = atHead ? --readyHeadKey : ++readyTailKey;
}

// The outgoing thread's hostFiber is whatever fiber is executing on its behalf now: a script
// fiber, when the switch is taken inside a sub-thread that runs on host-main (plan §2).
inline void ThreadSystem::switchTo(int32_t id) {
    threads[id].state = EeThreadState::Run;
    idleRun = 0;
    if (id == currentThread)
        return;
#ifdef _WIN32
    const int32_t prev = currentThread;
    if (prev > 0 && prev < THREAD_MAX && threads[prev].active)
        threads[prev].hostFiber = GetCurrentFiber();
#else
    const int32_t prev = currentThread;
    if (prev > 0 && prev < THREAD_MAX && threads[prev].active)
        threads[prev].hostFiber = ::kernel::platform::hostFiberCurrent();
#endif
    currentThread = id;
    ::kernel::platform::coop::onEeSwitch(id);
#ifdef _WIN32
    SwitchToFiber(threads[id].hostFiber);
#else
    ::kernel::platform::hostFiberSwitch(static_cast<::kernel::platform::HostFiber*>(threads[id].hostFiber));
#endif
}

// Returns once the calling EE thread is the highest-priority runnable thread again.
inline void ThreadSystem::reschedule() {
    if (inInterrupt) {
        reschedulePending = true;
        return;
    }
    if (currentThread <= 0 || currentThread >= THREAD_MAX)
        return;
    for (;;) {
        const int32_t best = pickReady();
        const int32_t cur = currentThread;
        const bool running = threads[cur].active && threads[cur].state == EeThreadState::Run;
        if (running) {
            idleRun = 0;
            if (best == 0 || threads[best].priority >= threads[cur].priority)
                return;
            makeReady(cur, true);
            switchTo(best);
            return;
        }
        if (best != 0) {
            switchTo(best);
            return;
        }
        if (frameWaiter != 0) {
            const int32_t waiter = frameWaiter;
            frameWaiter = 0;
            switchTo(waiter);
            return;
        }
        idle();
    }
}

// The GP thread's end-of-frame wait on the vscheduler queue (0x4001A2C8) blocks it, so every
// ready thread below its priority runs until it blocks; host-main stands in for that wait here
// and resumes when nothing is ready, before the idle thread and the next VBlank.
inline void ThreadSystem::runFrameWait() {
    const int32_t cur = currentThread;
    if (cur <= 0 || cur >= THREAD_MAX || inInterrupt || pickReady() == 0)
        return;
    threads[cur].state = EeThreadState::WaitFrame;
    frameWaiter = cur;
    reschedule();
}

// UNRECOVERABLE: how many loop passes the console's idle thread makes between two VBlanks; it
//   spins on the EE clock, and the host clock only advances by VBlanks. CHOICE: at most one
//   releasing receive per VBlank. Tie-breaker: a sender that wakes, finds its condition unchanged
//   and waits again (sndBDOpen polls a DMA status only the VBlank tick retires) is released once
//   as on the console and then waits for a VBlank, never a receive loop with no VBlank raised.
// The loop's other arm, sceCdReadClock every 1000000 passes into 0x4003FCD8, is CD hardware
// (rule 4(a)) and is not run.
inline bool ThreadSystem::idleReceive() {
    const int32_t sendWait =
        *reinterpret_cast<const int32_t*>(static_cast<std::uintptr_t>(cell::kernel::idleThreadMsgQueue + 24u));
    if (sendWait == 0 || idleReleaseSerial == vblankSerial)
        return false;
    idleReleaseSerial = vblankSerial;
    iosRecvMsg(static_cast<int32_t>(cell::kernel::idleThreadMsgQueue), nullptr, 0);  // 40000920
    return true;
}

// The host clock's wait for the next field when every thread is blocked mid-frame (runtime.h), so a
// GP thread that waits for a VBlank inside its frame (playPss's waitVscheduler) spends a field of wall
// time as on the console. Null, or a no-op when frame-locked.
inline void (*g_waitForNextField)() = nullptr;

// On the host each idle() pass is the idle thread's receive when it releases a sender, else one
// virtual VBlank (INTC 2, INTC_VBLANK_START).
inline void ThreadSystem::idle() {
    if (idleReceive())
        return;
    ++virtualVBlanks;
    ++idleRun;
    if (eeTrace())
        std::fprintf(stderr, "[ee-seam] virtual VBlank %u\n", static_cast<unsigned>(virtualVBlanks));
    if (idleRun == 600) {
        const ThreadSlot& t = threads[currentThread];
        std::fprintf(stderr, "[ee-seam] 600 virtual VBlanks and thread %d is still blocked (state %d, sema %d)\n",
                     static_cast<int>(currentThread), static_cast<int>(t.state), static_cast<int>(t.waitSema));
    }
    if (intcHandler[2] == nullptr) {
        static bool warned = false;
        if (!warned) {
            warned = true;
            std::fprintf(stderr, "[ee-seam] idle with no VBlank handler: no thread can wake\n");
        }
        return;
    }
    if (g_waitForNextField != nullptr)
        g_waitForNextField();
    raiseIntc(2);
}

}  // namespace kernel
// MANAGER thread entries, resolved in link_bridges.h (KERNEL cannot name MANAGER bodies).
extern "C" void (*aomcc_ee_resolveManagerThreadEntry(std::uint32_t ps2Entry))();
namespace kernel {

inline void (*eeResolveThreadEntry(std::uint32_t ps2Entry))() {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2Entry)) {
    case fn::kernel::threadManagerThread:
        return &threadManagerThread;  // thread manager (iosInitThreadSystem)
    case fn::kernel::initTimingSystem:
        return &initTimingSystem;  // vscheduler (bootSchedulerThread)
    case fn::kernel::initKernelSystems:
        return nullptr;  // GP loop: bound to host-main, see below
    default:
        if (void (*const mgr)() = aomcc_ee_resolveManagerThreadEntry(ps2Entry))
            return mgr;
        ::kernel::name_registry::missingFunction("EE thread entry", ps2Entry);
        return nullptr;
    }
}

inline int32_t (*eeResolveIntcHandler(std::uint32_t ps2Handler))() {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2Handler)) {
    case fn::kernel::syncHardwareState:
        return &syncHardwareState;  // VBlank start (bootSchedulerThread)
    default:
        ::kernel::name_registry::missingFunction("EE INTC handler", ps2Handler);
        return nullptr;
    }
}

// Rule 4(b), until stage D2: the GP thread's context is the host main loop. The EE thread
// iosCreateThread made for `record` is deleted, and the record's +4 and the id -> record map at
// 0x40041DE0 name the calling thread (host-main) instead.
inline void eeBindRecordToCurrentThread(std::uint32_t record) {
    ThreadSystem& ts = getThreadSystem();
    std::int32_t* const recId = reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(record + 4u));
    auto map = [](std::int32_t id) { return &::threadIdToRecord()[static_cast<std::uint32_t>(id)]; };
    const std::int32_t made = *recId;
    const std::int32_t cur = ts.GetThreadId();
    if (made > 0 && made != cur) {
        ts.DeleteThread(made);
        *map(made) = 0;
    }
    *recId = cur;
    *map(cur) = static_cast<std::int32_t>(record);
}

// The thread manager's two jalr cells: the kind-1 callback (0x400065F8) and the reap hook
// record+0xC (0x40006550). Both take one argument in a0.
inline void eeCallPs2Function(std::uint32_t ps2Fn, std::int32_t a0) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2Fn)) {
    case fn::kernel::wrapResourceFree:
        wrapResourceFree(a0);
        return;  // iosSendMsg / iosRecvMsg: wake one
    case fn::kernel::freeLinkedList:
        freeLinkedList(a0);
        return;  // iosRecvMsg, queue gone: wake the chain
    default:
        ::kernel::name_registry::missingFunction("EE thread-manager callback", ps2Fn, "(a0=0x%08x)",
                                                 static_cast<unsigned>(a0));
        return;
    }
}

}  // namespace kernel
