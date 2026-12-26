#include "freeze_watch.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <thread>

#include <SDL_log.h>

#include "crash_stack.h"

#ifndef _WIN32
#include <pthread.h>
#include <signal.h>
#endif
#ifdef __APPLE__
#include <sys/sysctl.h>
#include <unistd.h>
#endif

namespace kernel {
namespace debug {
namespace {

constexpr int kLookMs = 500;
constexpr int kLongestLookMs = 1000;  // a longer gap is the system's sleep, not the game's
constexpr int kFreezeMs = 15000;
constexpr int kSampleGapMs = 100;

std::atomic<std::uint32_t> g_beats{0};
std::atomic<int> g_paused{0};
std::atomic<bool> g_away{false};
std::atomic<bool> g_started{false};

#ifdef _WIN32

HANDLE g_thread = nullptr;
constexpr std::size_t kStackCopy = 1024 * 1024;
alignas(16) char g_copy[kStackCopy];
std::uintptr_t g_copyFrom = 0;
std::size_t g_copySize = 0;

// The stopped thread's stack from the copy, everything else (code, unwind tables) from the process.
BOOL CALLBACK readCopied(HANDLE proc, DWORD64 at, PVOID out, DWORD n, LPDWORD got) {
    if (at >= g_copyFrom && at - g_copyFrom < g_copySize) {
        const std::size_t left = g_copySize - static_cast<std::size_t>(at - g_copyFrom);
        const DWORD take = n < left ? n : static_cast<DWORD>(left);
        std::memcpy(out, g_copy + (at - g_copyFrom), take);
        *got = take;
        return take == n;
    }
    SIZE_T done = 0;
    const BOOL ok = ReadProcessMemory(proc, reinterpret_cast<const void*>(at), out, n, &done);
    *got = static_cast<DWORD>(done);
    return ok;
}

// While the thread is suspended nothing here allocates or takes a lock it could hold.
bool stopAndCopy(CONTEXT& ctx) {
    std::memset(&ctx, 0, sizeof ctx);
    ctx.ContextFlags = CONTEXT_FULL;
    if (SuspendThread(g_thread) == static_cast<DWORD>(-1))
        return false;
    bool ok = GetThreadContext(g_thread, &ctx) != 0;
    if (ok) {
        MEMORY_BASIC_INFORMATION mbi{};
        ok = VirtualQuery(reinterpret_cast<void*>(ctx.Rsp), &mbi, sizeof mbi) != 0 && mbi.State == MEM_COMMIT &&
             (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) == 0;
        if (ok) {
            const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
            g_copyFrom = ctx.Rsp;
            g_copySize = end - ctx.Rsp < kStackCopy ? end - ctx.Rsp : kStackCopy;
            std::memcpy(g_copy, reinterpret_cast<const void*>(ctx.Rsp), g_copySize);
        }
    }
    ResumeThread(g_thread);
    return ok;
}

bool sampleThread(ReportStack& out) {
    static CONTEXT ctx;
    out.count = 0;
    if (!stopAndCopy(ctx))
        return false;
    const HANDLE proc = GetCurrentProcess();
    STACKFRAME64 sf = {};
    sf.AddrPC.Offset = ctx.Rip;
    sf.AddrPC.Mode = AddrModeFlat;
    sf.AddrFrame.Offset = ctx.Rbp;
    sf.AddrFrame.Mode = AddrModeFlat;
    sf.AddrStack.Offset = ctx.Rsp;
    sf.AddrStack.Mode = AddrModeFlat;
    // Samples are compared from the bottom, so a deep stack keeps its last frames.
    constexpr int kDeep = 512;
    static std::uintptr_t s_pc[kDeep];
    int n = 0;
    while (n < kDeep && StackWalk64(IMAGE_FILE_MACHINE_AMD64, proc, g_thread, &sf, &ctx, readCopied,
                                    SymFunctionTableAccess64, SymGetModuleBase64, nullptr)) {
        if (sf.AddrPC.Offset == 0)
            break;
        s_pc[n++] = sf.AddrPC.Offset;
    }
    const int skip = n > ReportStack::kMax ? n - ReportStack::kMax : 0;
    for (int i = skip; i < n; ++i) {
        const DWORD64 at = s_pc[i] - (i > 0 ? 1 : 0);
        const DWORD64 base = SymGetModuleBase64(proc, at);
        const auto* fn = static_cast<const RUNTIME_FUNCTION*>(SymFunctionTableAccess64(proc, at));
        frameAt(out.frame[out.count++], s_pc[i], base, fn != nullptr && base != 0 ? functionStart(base, fn) : 0u);
    }
    return n > 0;
}

bool debuggerAttached() {
    return IsDebuggerPresent() != 0;
}

#else

pthread_t g_thread;
ReportStack* g_into = nullptr;
std::atomic<bool> g_sampled{false};

void sampleHandler(int, siginfo_t*, void* ucv) {
    std::uintptr_t pc = 0;
#if defined(__APPLE__)
    pc = static_cast<std::uintptr_t>(static_cast<ucontext_t*>(ucv)->uc_mcontext->__ss.__pc);
#elif defined(__x86_64__)
    pc = static_cast<std::uintptr_t>(static_cast<ucontext_t*>(ucv)->uc_mcontext.gregs[REG_RIP]);
#elif defined(__aarch64__)
    pc = static_cast<std::uintptr_t>(static_cast<ucontext_t*>(ucv)->uc_mcontext.pc);
#endif
    if (g_into != nullptr)
        captureStack(pc, *g_into);
    g_sampled.store(true, std::memory_order_release);
}

bool sampleThread(ReportStack& out) {
    out.count = 0;
    g_into = &out;
    g_sampled = false;
    if (pthread_kill(g_thread, SIGURG) != 0)
        return false;
    for (int i = 0; i < 100 && !g_sampled.load(std::memory_order_acquire); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    return g_sampled.load(std::memory_order_acquire);
}

bool debuggerAttached() {
#ifdef __APPLE__
    int name[] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid()};
    kinfo_proc self = {};
    std::size_t n = sizeof self;
    return sysctl(name, 4, &self, &n, nullptr, 0) == 0 && (self.kp_proc.p_flag & P_TRACED) != 0;
#else
    bool traced = false;
    if (std::FILE* f = std::fopen("/proc/self/status", "r")) {
        char line[256];
        while (std::fgets(line, sizeof line, f))
            if (std::strncmp(line, "TracerPid:", 10) == 0)
                traced = std::atoi(line + 10) != 0;
        std::fclose(f);
    }
    return traced;
#endif
}

#endif

void recordFreeze() {
    int most = 0, n = 0;
    ReportStack* const samples = freezeSamples(most);
#ifdef _WIN32
    DbgHelpLock lock;
    if (!lock.mine)
        return;
    initSymbols(GetCurrentProcess());
#endif
    while (n < most) {
        if (!sampleThread(samples[n]))
            break;
        ++n;
        std::this_thread::sleep_for(std::chrono::milliseconds(kSampleGapMs));
    }
    nameFrames(samples[0]);
    writeFreezeReport(n > 0 ? n : 1);
#ifdef _WIN32
    SymCleanup(GetCurrentProcess());
#endif
}

void watch() {
    using Clock = std::chrono::steady_clock;
    auto last = Clock::now();
    std::uint32_t beats = g_beats, progress = g_freezeProgress;
    int still = 0;
    bool recorded = false;
    for (;;) {
        std::this_thread::sleep_for(std::chrono::milliseconds(kLookMs));
        const auto now = Clock::now();
        const auto gap = std::chrono::duration_cast<std::chrono::milliseconds>(now - last).count();
        last = now;
        const std::uint32_t b = g_beats, p = g_freezeProgress;
        if (b != beats && recorded) {
            markFreezeRecovered();
            SDL_Log("[freeze] frames are running again");
            recorded = false;
        }
        if (b != beats || p != progress || g_paused.load() > 0 || g_away.load()) {
            beats = b;
            progress = p;
            still = 0;
            continue;
        }
        still += gap < kLongestLookMs ? static_cast<int>(gap) : kLongestLookMs;
        if (still < kFreezeMs || recorded)
            continue;
        if (debuggerAttached()) {
            still = 0;
            continue;
        }
        recordFreeze();
        recorded = true;
        last = Clock::now();
    }
}

}  // namespace

void freezeWatchStart() {
    // A run without the frame cap or a window is a tool's: nobody is watching it for a frozen picture.
    const char* const force = std::getenv("AOM_FREEZE_WATCH");
    const bool forced = force != nullptr && *force == '1';
    if (!forced && (std::getenv("AOM_HEADLESS") != nullptr || std::getenv("AOM_NO_FPS_CAP") != nullptr))
        return;
    if (g_started.exchange(true))
        return;
#ifdef _WIN32
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_thread, 0, FALSE,
                         DUPLICATE_SAME_ACCESS))
        return;
#else
    g_thread = pthread_self();
    struct sigaction sa = {};
    sa.sa_sigaction = sampleHandler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGURG, &sa, nullptr);
#endif
    std::thread(watch).detach();
}

void freezeBeat(bool minimised, bool focused) {
#ifdef _WIN32
    (void)focused;
    g_away = minimised;
#else
    g_away = minimised || !focused;  // Wayland stops the swap of a hidden window without calling it minimised
#endif
    g_beats.fetch_add(1);
}

void freezePause(bool on) {
    g_paused.fetch_add(on ? 1 : -1);
}

}  // namespace debug
}  // namespace kernel
