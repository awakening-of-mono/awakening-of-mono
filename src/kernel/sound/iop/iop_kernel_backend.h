#pragma once
#include "../../kernel_decls.h"
#include "iop_ram_backend.h"
#include "../../debug/crash_handler.h"
#include <cstdint>
#include <cstdlib>
#include <cstring>

// Rule 4(b): the IOP kernel services SG2IOPM1 imports -- thbase (THREADMAN), sifcmd (SIFCMD) and
// sysclib -- as host equivalents. IOP threads are host fibers on a scheduler of their own: the IOP
// is a second CPU, so its threads never enter the EE scheduler. iopRun() runs every ready IOP
// thread, highest priority (lowest number) first, until all of them wait. The EE calls it from
// sceSifCallRpc, so the driver advances on the game's clock, once per RPC, never on the audio
// thread. A thread yields exactly where THREADMAN would block it: SleepThread with no queued
// wakeup, DelayThread, and a WakeupThread/StartThread of a higher-priority thread.
namespace kernel {
namespace iop {

struct IopThreadParam {  // THREADMAN iop_thread_t, as CreateThread reads it
    std::uint32_t attr;
    std::uint32_t option;
    int (*thread)();  // both SG2IOPM1 entries ignore StartThread's argument (0x0474, 0x3E80)
    std::uint32_t stacksize;
    std::uint32_t priority;
};

struct IopThread {
    enum State { Free, Dormant, Ready, Sleeping, Delayed };
    State state = Free;
    int priority = 0;
    int wakeups = 0;
    std::uint64_t readySeq = 0;
    int (*entry)() = nullptr;
    void* fiber = nullptr;
};

struct IopKernel {
    static constexpr int kMaxThreads = 16;
    IopThread thread[kMaxThreads];
    int current = 0;  // 0: no IOP thread is running (the loader, or an EE-side caller)
    std::uint64_t seq = 0;
    void* schedFiber = nullptr;
    bool running = false;
};

inline IopKernel& iopKernel() {
    static IopKernel k;
    return k;
}

inline void makeReady(int thid) {
    IopKernel& k = iopKernel();
    k.thread[thid].state = IopThread::Ready;
    k.thread[thid].readySeq = ++k.seq;
}

// The running thread gives the CPU back to iopRun's loop; it resumes when picked again.
inline void switchToScheduler() {
#ifdef _WIN32
    IopKernel& k = iopKernel();
    SwitchToFiber(k.schedFiber);
#else
    IopKernel& k = iopKernel();
    ::kernel::platform::hostFiberSwitch(static_cast<::kernel::platform::HostFiber*>(k.schedFiber));
#endif
}

inline void preemptIfHigher(int thid) {
    IopKernel& k = iopKernel();
    if (k.current == 0 || k.thread[thid].priority >= k.thread[k.current].priority)
        return;
    makeReady(k.current);
    switchToScheduler();
}

#ifdef _WIN32
inline void CALLBACK iopFiberProc(void* param) {
    ::kernel::debug::fiberStackGuarantee();
    const int thid = static_cast<int>(reinterpret_cast<std::intptr_t>(param));
    IopKernel& k = iopKernel();
    k.thread[thid].entry();
    k.thread[thid].state = IopThread::Dormant;  // ExitThread
    for (;;)
        SwitchToFiber(k.schedFiber);
}
#else
inline void iopFiberProc(void* param) {
    const int thid = static_cast<int>(reinterpret_cast<std::intptr_t>(param));
    IopKernel& k = iopKernel();
    k.thread[thid].entry();
    k.thread[thid].state = IopThread::Dormant;
    for (;;)
        ::kernel::platform::hostFiberSwitch(static_cast<::kernel::platform::HostFiber*>(k.schedFiber));
}
#endif

// Host equivalent of CreateThread (IOPRP300 THREADMAN 0x0C90, thbase:4)
inline int CreateThread(const IopThreadParam* param) {
    IopKernel& k = iopKernel();
    for (int i = 1; i < IopKernel::kMaxThreads; ++i) {
        if (k.thread[i].state != IopThread::Free)
            continue;
        k.thread[i] = IopThread{};
        k.thread[i].state = IopThread::Dormant;
        k.thread[i].priority = static_cast<int>(param->priority);
        k.thread[i].entry = param->thread;
        return i;
    }
    return -400;  // KE_NO_MEMORY
}

// Host equivalent of StartThread (IOPRP300 THREADMAN 0x1074, thbase:6)
inline int StartThread(int thid, int /*arg*/) {
    IopKernel& k = iopKernel();
    if (thid <= 0 || thid >= IopKernel::kMaxThreads || k.thread[thid].state != IopThread::Dormant)
        return -406;  // KE_UNKNOWN_THID
#ifdef _WIN32
    if (k.thread[thid].fiber == nullptr)
        k.thread[thid].fiber =
            CreateFiber(0x100000, iopFiberProc, reinterpret_cast<void*>(static_cast<std::intptr_t>(thid)));
#else
    if (k.thread[thid].fiber == nullptr)
        k.thread[thid].fiber = ::kernel::platform::hostFiberCreate(
            0x100000, iopFiberProc, reinterpret_cast<void*>(static_cast<std::intptr_t>(thid)));
#endif
    makeReady(thid);
    preemptIfHigher(thid);
    return 0;
}

// Host equivalent of GetThreadId (IOPRP300 THREADMAN 0x1E94, thbase:20)
inline int GetThreadId() {
    return iopKernel().current;
}

// Host equivalent of SleepThread (IOPRP300 THREADMAN 0x2788, thbase:24): a queued wakeup is
// consumed without blocking.
inline int SleepThread() {
    IopKernel& k = iopKernel();
    IopThread& t = k.thread[k.current];
    if (t.wakeups > 0) {
        --t.wakeups;
        return 0;
    }
    t.state = IopThread::Sleeping;
    switchToScheduler();
    return 0;
}

// Host equivalent of WakeupThread (IOPRP300 THREADMAN 0x286C, thbase:25): wakes a sleeper, or
// counts the wakeup for the next SleepThread.
inline int WakeupThread(int thid) {
    IopKernel& k = iopKernel();
    if (thid <= 0 || thid >= IopKernel::kMaxThreads || k.thread[thid].state == IopThread::Free)
        return -406;
    if (k.thread[thid].state == IopThread::Sleeping) {
        makeReady(thid);
        preemptIfHigher(thid);
    } else {
        ++k.thread[thid].wakeups;
    }
    return 0;
}

// Host equivalent of DelayThread (IOPRP300 THREADMAN 0x2BCC, thbase:33).
// UNRECOVERABLE: how long the delay lasts against the other IOP threads -- the IOP's alarm clock
//   has no host counterpart that the EE can observe. CHOICE: the thread waits until no other IOP
//   thread is ready, then resumes in the same iopRun. Tie-breaker: the EE sees the IOP once per RPC
//   (16.7 ms), far longer than any delay the driver asks for (500 us, 0x383C).
inline int DelayThread(int /*usec*/) {
    IopKernel& k = iopKernel();
    k.thread[k.current].state = IopThread::Delayed;
    k.thread[k.current].readySeq = ++k.seq;
    switchToScheduler();
    return 0;
}

inline int pickNext() {
    IopKernel& k = iopKernel();
    int best = 0;
    for (int pass = 0; pass < 2 && best == 0; ++pass) {
        const IopThread::State want = pass == 0 ? IopThread::Ready : IopThread::Delayed;
        for (int i = 1; i < IopKernel::kMaxThreads; ++i) {
            const IopThread& t = k.thread[i];
            if (t.state != want)
                continue;
            if (best == 0 || t.priority < k.thread[best].priority ||
                (t.priority == k.thread[best].priority && t.readySeq < k.thread[best].readySeq))
                best = i;
        }
    }
    return best;
}

// Runs the IOP until every thread waits. Re-entry (an IOP thread reaching back to the EE) cannot
// happen in SG2IOPM1; it is refused rather than nesting fibers.
inline void iopRun() {
#ifdef _WIN32
    IopKernel& k = iopKernel();
    if (k.running)
        return;
    k.running = true;
    const bool converted = !IsThreadAFiber();
    k.schedFiber = converted ? ConvertThreadToFiber(nullptr) : GetCurrentFiber();
    for (int thid = pickNext(); thid != 0; thid = pickNext()) {
        k.thread[thid].state = IopThread::Ready;
        k.current = thid;
        SwitchToFiber(k.thread[thid].fiber);
        k.current = 0;
    }
    if (converted)
        ConvertFiberToThread();
    k.schedFiber = nullptr;
    k.running = false;
#else
    IopKernel& k = iopKernel();
    if (k.running)
        return;
    k.running = true;
    const bool converted = ::kernel::platform::hostFiberCurrent() == nullptr;
    k.schedFiber = converted ? ::kernel::platform::hostFiberThreadInit() : ::kernel::platform::hostFiberCurrent();
    for (int thid = pickNext(); thid != 0; thid = pickNext()) {
        k.thread[thid].state = IopThread::Ready;
        k.current = thid;
        ::kernel::platform::hostFiberSwitch(static_cast<::kernel::platform::HostFiber*>(k.thread[thid].fiber));
        k.current = 0;
    }
    if (converted)
        ::kernel::platform::hostFiberThreadExit();
    k.schedFiber = nullptr;
    k.running = false;
#endif
}

// sifcmd. The serve and queue records live where the IOP code puts them (the RPC thread's stack).
struct SifServeData;
typedef void* (*SifRpcFunc)(int fno, void* data, int size);

struct SifServeData {
    std::uint32_t command = 0;
    SifRpcFunc func = nullptr;
    void* buff = nullptr;
    SifRpcFunc cfunc = nullptr;
    void* cbuff = nullptr;
    SifServeData* link = nullptr;
    struct SifQueueData* base = nullptr;
    bool pending = false;  // a call the RPC loop has not executed yet
    int fno = 0;
    int size = 0;
    std::uint32_t recv = 0;  // EE address of the caller's receive buffer
    int rsize = 0;
};

struct SifQueueData {
    int thread_id = 0;
    SifServeData* link = nullptr;
    SifQueueData* next = nullptr;
};

struct SifRpcRegistry {
    SifQueueData* queues = nullptr;
    bool initialized = false;
};

inline SifRpcRegistry& sifRpcRegistry() {
    static SifRpcRegistry r;
    return r;
}

// Host equivalent of sceSifInitRpc (IOPRP300 SIFCMD 0x0820, sifcmd:14)
inline void sceSifInitRpc(int /*mode*/) {
    sifRpcRegistry().initialized = true;
}

// Host equivalent of sceSifSetRpcQueue (IOPRP300 SIFCMD 0x1564, sifcmd:19)
inline void sceSifSetRpcQueue(SifQueueData* qd, int thid) {
    SifRpcRegistry& r = sifRpcRegistry();
    qd->thread_id = thid;
    qd->link = nullptr;
    qd->next = nullptr;
    SifQueueData** tail = &r.queues;
    while (*tail != nullptr)
        tail = &(*tail)->next;
    *tail = qd;
}

// Host equivalent of sceSifRegisterRpc (IOPRP300 SIFCMD 0x160C, sifcmd:17)
inline void sceSifRegisterRpc(SifServeData* sd, std::uint32_t command, SifRpcFunc func, void* buff, SifRpcFunc cfunc,
                              void* cbuff, SifQueueData* qd) {
    sd->command = command;
    sd->func = func;
    sd->buff = buff;
    sd->cfunc = cfunc;
    sd->cbuff = cbuff;
    sd->base = qd;
    sd->link = nullptr;
    sd->pending = false;
    SifServeData** tail = &qd->link;
    while (*tail != nullptr)
        tail = &(*tail)->link;
    *tail = sd;
}

inline SifServeData* findRpcServer(std::uint32_t command) {
    for (SifQueueData* q = sifRpcRegistry().queues; q != nullptr; q = q->next)
        for (SifServeData* sd = q->link; sd != nullptr; sd = sd->link)
            if (sd->command == command)
                return sd;
    return nullptr;
}

// Host equivalent of sceSifRpcLoop (IOPRP300 SIFCMD 0x1A28, sifcmd:22): GetNextRequest /
// ExecRequest until the queue is empty, then SleepThread. ExecRequest DMAs rsize bytes of the
// buffer the handler returns to the caller's receive buffer.
inline void sceSifRpcLoop(SifQueueData* qd) {
    for (;;) {
        for (SifServeData* sd = qd->link; sd != nullptr; sd = sd->link) {
            if (!sd->pending)
                continue;
            void* reply = sd->func(sd->fno, sd->buff, sd->size);
            if (reply != nullptr && sd->rsize > 0)
                iopRead(ps2mem::ps2ptr<std::uint8_t>(sd->recv), iopAddrOf(reply),
                        static_cast<std::uint32_t>(sd->rsize));
            sd->pending = false;
        }
        SleepThread();
    }
}

// sysclib:12 memcpy (IOPRP300 SYSCLIB 0x0A20): a forward copy, on IOP addresses.
inline void memcpy(std::uint32_t dst, std::uint32_t src, std::uint32_t n) {
    for (std::uint32_t i = 0; i < n; ++i)
        *iopRam(dst + i) = *iopRam(src + i);
}

// sysclib:14 memset (IOPRP300 SYSCLIB 0x0AFC), on IOP addresses.
inline void memset(std::uint32_t dst, int c, std::uint32_t n) {
    for (std::uint32_t i = 0; i < n; ++i)
        *iopRam(dst + i) = static_cast<std::uint8_t>(c);
}

// sysclib:36 strtol (IOPRP300 SYSCLIB 0x1320): a NULL string returns 0.
inline std::int32_t strtol(const char* s, char** end, int base) {
    if (s == nullptr)
        return 0;
    return static_cast<std::int32_t>(std::strtol(s, end, base));
}

}  // namespace iop
}  // namespace kernel
