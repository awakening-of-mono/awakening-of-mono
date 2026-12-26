#pragma once
// Host fibers off Windows: the five Win32 fiber users call this
// API from their #else branches with the arguments their Win32 lines pass. Switching is symmetric, to
// any fiber, over Boost.Context's make_fcontext/jump_fcontext (third_party/boost_context, BSL-1.0).
#ifndef _WIN32

#include <atomic>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <signal.h>
#include <sys/mman.h>
#include <unistd.h>
#ifdef __APPLE__
#include <pthread.h>
#define MAP_STACK 0
#endif

extern "C" {
typedef void* fcontext_t;
struct transfer_t {
    fcontext_t fctx;
    void* data;
};
transfer_t jump_fcontext(fcontext_t const to, void* vp);
fcontext_t make_fcontext(void* sp, std::size_t size, void (*fn)(transfer_t));
}

namespace kernel {
namespace platform {

struct HostFiber {
    fcontext_t ctx = nullptr;  // saved while the fiber is not running
    void (*fn)(void*) = nullptr;
    void* arg = nullptr;
    unsigned char* map = nullptr;  // guard page + stack; null for a thread's own context
    std::size_t mapSize = 0;
};

inline thread_local HostFiber* t_hostFiberCurrent = nullptr;
inline thread_local HostFiber* t_hostFiberThread = nullptr;  // the thread's own context, while it is a fiber
inline thread_local bool t_hostFiberOnThreadStack = false;   // inside hostFiberRunOnThreadStack

// Every live stack, for the crash handler: a fault inside a guard page names its fiber.
constexpr int kHostFiberRegistrySlots = 4096;
inline std::atomic<HostFiber*> g_hostFiberRegistry[kHostFiberRegistrySlots];

inline std::size_t hostFiberPageSize() {
    static const std::size_t page = static_cast<std::size_t>(sysconf(_SC_PAGESIZE));
    return page;
}

// AOM_FIBER_HIGHWATER=1: every stack is filled with 0xCD at create and scanned at delete and at
// exit; the deepest use per entry function prints as one [fib-hw] line. It commits every stack page.
struct HostFiberHighWaterRow {
    void (*fn)(void*);
    std::size_t stack;
    std::size_t maxUsed;
    unsigned fibers;
};
constexpr int kHostFiberHighWaterRows = 64;
inline HostFiberHighWaterRow g_hostFiberHighWater[kHostFiberHighWaterRows];
inline std::atomic_flag g_hostFiberHighWaterLock = ATOMIC_FLAG_INIT;

inline bool hostFiberHighWaterOn() {
    static const bool on = [] {
        const char* e = std::getenv("AOM_FIBER_HIGHWATER");
        return e && *e && *e != '0';
    }();
    return on;
}

inline void hostFiberHighWaterScan(const HostFiber* f) {
    const std::size_t page = hostFiberPageSize();
    const unsigned char* lo = f->map + page;
    const unsigned char* hi = f->map + f->mapSize;
    const unsigned char* p = lo;
    while (p < hi && *p == 0xCD)
        ++p;
    const std::size_t used = static_cast<std::size_t>(hi - p);
    while (g_hostFiberHighWaterLock.test_and_set(std::memory_order_acquire)) {
    }
    for (auto& row : g_hostFiberHighWater) {
        if (row.fn && (row.fn != f->fn || row.stack != f->mapSize - page))
            continue;
        row.fn = f->fn;
        row.stack = f->mapSize - page;
        row.maxUsed = used > row.maxUsed ? used : row.maxUsed;
        ++row.fibers;
        break;
    }
    g_hostFiberHighWaterLock.clear(std::memory_order_release);
}

inline void hostFiberHighWaterReport();

// GetCurrentThreadId.
inline std::uint32_t hostThreadId() {
#ifdef __APPLE__
    return pthread_mach_thread_np(pthread_self());
#else
    return static_cast<std::uint32_t>(gettid());
#endif
}

// One signal stack per OS thread that runs fibers, so a guard-page fault still reaches the handler.
inline void hostFiberInstallAltStack() {
    stack_t cur = {};
    if (sigaltstack(nullptr, &cur) == 0 && !(cur.ss_flags & SS_DISABLE))
        return;
    constexpr std::size_t kAltStack = 64 * 1024;
    void* mem = mmap(nullptr, kAltStack, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED)
        return;
    stack_t ss = {};
    ss.ss_sp = mem;
    ss.ss_size = kAltStack;
    sigaltstack(&ss, nullptr);
}

[[noreturn]] inline void hostFiberEntry(transfer_t t) {
    static_cast<HostFiber*>(t.data)->ctx = t.fctx;
    HostFiber* self = t_hostFiberCurrent;
    self->fn(self->arg);
    std::fprintf(stderr, "[fib] host fiber %p returned from its entry; a Win32 fiber ends its thread here\n",
                 static_cast<void*>(self));
    std::fflush(stderr);
    std::abort();
}

// ConvertThreadToFiber: the calling thread's own context becomes a fiber record.
inline HostFiber* hostFiberThreadInit() {
    if (t_hostFiberCurrent)
        return t_hostFiberCurrent;
    hostFiberInstallAltStack();
    t_hostFiberCurrent = new HostFiber();
    t_hostFiberThread = t_hostFiberCurrent;
    return t_hostFiberCurrent;
}

// ConvertFiberToThread.
inline void hostFiberThreadExit() {
    HostFiber* self = t_hostFiberCurrent;
    if (!self || self->map)
        return;
    t_hostFiberCurrent = nullptr;
    t_hostFiberThread = nullptr;
    delete self;
}

inline HostFiber* hostFiberCurrent() {
    return t_hostFiberCurrent;
}

// CreateFiber / CreateFiberEx: the stack is reserved, not committed, with a PROT_NONE guard page below it.
inline HostFiber* hostFiberCreate(std::size_t size, void (*fn)(void*), void* arg) {
    const std::size_t page = hostFiberPageSize();
    const std::size_t stack = (size + page - 1) / page * page;
    const std::size_t total = stack + page;
    void* mem =
        mmap(nullptr, total, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_STACK, -1, 0);
    if (mem == MAP_FAILED)
        return nullptr;
    if (mprotect(mem, page, PROT_NONE) != 0) {
        munmap(mem, total);
        return nullptr;
    }
    auto* f = new HostFiber();
    f->fn = fn;
    f->arg = arg;
    f->map = static_cast<unsigned char*>(mem);
    f->mapSize = total;
    if (hostFiberHighWaterOn()) {
        [[maybe_unused]] static const int registered = std::atexit(hostFiberHighWaterReport);
        std::memset(f->map + page, 0xCD, stack);
    }
    f->ctx = make_fcontext(f->map + total, stack, hostFiberEntry);
    for (auto& slot : g_hostFiberRegistry) {
        HostFiber* empty = nullptr;
        if (slot.compare_exchange_strong(empty, f))
            break;
    }
    return f;
}

// DeleteFiber. Never the running fiber: Win32 ends the thread there, and no caller does it.
inline void hostFiberDelete(HostFiber* f) {
    if (!f || f == t_hostFiberCurrent)
        return;
    for (auto& slot : g_hostFiberRegistry) {
        HostFiber* mine = f;
        if (slot.compare_exchange_strong(mine, nullptr))
            break;
    }
    if (f->map && hostFiberHighWaterOn())
        hostFiberHighWaterScan(f);
    if (f->map)
        munmap(f->map, f->mapSize);
    delete f;
}

// The fibers still alive at exit are scanned here, then one line per entry function and stack size.
inline void hostFiberHighWaterReport() {
    for (const auto& slot : g_hostFiberRegistry) {
        const HostFiber* f = slot.load(std::memory_order_relaxed);
        if (f && f->map)
            hostFiberHighWaterScan(f);
    }
    for (const auto& row : g_hostFiberHighWater) {
        if (!row.fn)
            continue;
        Dl_info info = {};
        const bool named = dladdr(reinterpret_cast<void*>(row.fn), &info) != 0;
        const std::uintptr_t fn = reinterpret_cast<std::uintptr_t>(row.fn);
        const std::uintptr_t off = named ? fn - reinterpret_cast<std::uintptr_t>(info.dli_fbase) : fn;
        std::fprintf(stderr,
                     "[fib-hw] entry %s (+0x%" PRIxPTR ") fibers %u used %" PRIu64 " of %" PRIu64 " bytes (%.1f%%)\n",
                     named && info.dli_sname ? info.dli_sname : "?", off, row.fibers,
                     static_cast<std::uint64_t>(row.maxUsed), static_cast<std::uint64_t>(row.stack),
                     100.0 * static_cast<double>(row.maxUsed) / static_cast<double>(row.stack));
    }
    std::fflush(stderr);
}

// SwitchToFiber. The fiber we left is handed over as the jump's data and saves its own context.
inline void hostFiberSwitch(HostFiber* to) {
    HostFiber* from = t_hostFiberCurrent;
    if (!to || to == from)
        return;
    t_hostFiberCurrent = to;
    const transfer_t t = jump_fcontext(to->ctx, from);
    static_cast<HostFiber*>(t.data)->ctx = t.fctx;
}

// fn(arg) on the thread's own stack when a fiber calls it: in a context made below the frame the thread's suspended
// context left (the thread is suspended while any of its fibers runs, so that stack is free there), entered and left
// within the call. On the thread itself, or nested, fn runs where it is. fn must not switch fibers.
struct HostFiberThreadStackCall {
    void (*fn)(void*);
    void* arg;
};

[[noreturn]] inline void hostFiberThreadStackEntry(transfer_t t) {
    const auto* call = static_cast<const HostFiberThreadStackCall*>(t.data);
    call->fn(call->arg);
    jump_fcontext(t.fctx, nullptr);
    std::abort();
}

inline void hostFiberRunOnThreadStack(void (*fn)(void*), void* arg) {
    HostFiber* const thread = t_hostFiberThread;
    if (t_hostFiberOnThreadStack || thread == nullptr || t_hostFiberCurrent == thread || thread->ctx == nullptr) {
        fn(arg);
        return;
    }
    constexpr std::uintptr_t kGap = 4096;  // left untouched below the suspended frame
    const std::uintptr_t top = (reinterpret_cast<std::uintptr_t>(thread->ctx) - kGap) & ~std::uintptr_t{15};
    HostFiberThreadStackCall call{fn, arg};
    t_hostFiberOnThreadStack = true;
    jump_fcontext(make_fcontext(reinterpret_cast<void*>(top), 1u << 20, hostFiberThreadStackEntry), &call);
    t_hostFiberOnThreadStack = false;
}

// The crash handler's question: is addr in a live fiber's guard page? Reads the registry without locks.
inline const HostFiber* hostFiberGuardOwner(const void* addr) {
    const auto a = reinterpret_cast<std::uintptr_t>(addr);
    const std::size_t page = hostFiberPageSize();
    for (const auto& slot : g_hostFiberRegistry) {
        const HostFiber* f = slot.load(std::memory_order_relaxed);
        if (!f || !f->map)
            continue;
        const auto lo = reinterpret_cast<std::uintptr_t>(f->map);
        if (a >= lo && a < lo + page)
            return f;
    }
    return nullptr;
}

}  // namespace platform
}  // namespace kernel

#endif
