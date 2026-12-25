#include "crash_handler.h"
#include "crash_stack.h"

#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#ifdef _WIN32
#include <crtdbg.h>
#include <csignal>
#include <rtcapi.h>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dbghelp.h>

#pragma comment(lib, "dbghelp.lib")

namespace kernel {
namespace debug {
namespace {

// The crash type of a report's signature.
const char* reportType(DWORD code) {
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:
        return "EXCEPTION_ACCESS_VIOLATION";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
        return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED";
    case EXCEPTION_BREAKPOINT:
        return "EXCEPTION_BREAKPOINT";
    case EXCEPTION_DATATYPE_MISALIGNMENT:
        return "EXCEPTION_DATATYPE_MISALIGNMENT";
    case EXCEPTION_FLT_DIVIDE_BY_ZERO:
        return "EXCEPTION_FLT_DIVIDE_BY_ZERO";
    case EXCEPTION_ILLEGAL_INSTRUCTION:
        return "EXCEPTION_ILLEGAL_INSTRUCTION";
    case EXCEPTION_IN_PAGE_ERROR:
        return "EXCEPTION_IN_PAGE_ERROR";
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
        return "EXCEPTION_INT_DIVIDE_BY_ZERO";
    case EXCEPTION_PRIV_INSTRUCTION:
        return "EXCEPTION_PRIV_INSTRUCTION";
    case EXCEPTION_STACK_OVERFLOW:
        return "EXCEPTION_STACK_OVERFLOW";
    case 0xC0000374u:
        return "EXCEPTION_HEAP_CORRUPTION";
    case 0xC0000409u:
        return "EXCEPTION_STACK_BUFFER_OVERRUN";
    default: {
        static char other[] = "EXCEPTION_0x00000000";
        for (int i = 0; i < 8; ++i)
            other[12 + i] = "0123456789abcdef"[(code >> (28 - 4 * i)) & 15u];
        return other;
    }
    }
}

// An uncaught C++ exception (0xE06D7363) that is a std::bad_alloc or derives from it: the thrown type's list.
bool isBadAlloc(const EXCEPTION_RECORD* er) {
    if (er->ExceptionCode != 0xE06D7363u || er->NumberParameters < 4)
        return false;
    __try {
        const std::uintptr_t base = er->ExceptionInformation[3];
        const auto* const info = reinterpret_cast<const std::int32_t*>(er->ExceptionInformation[2]);
        const auto* const types = reinterpret_cast<const std::int32_t*>(base + info[3]);
        for (int i = 0; i < types[0]; ++i) {
            const auto* const type = reinterpret_cast<const std::int32_t*>(base + types[1 + i]);
            const char* const name = reinterpret_cast<const char*>(base + type[1] + 2 * sizeof(void*));
            if (std::strcmp(name, ".?AVbad_alloc@std@@") == 0)
                return true;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return false;
}

const char* exceptionName(DWORD code) {
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:
        return "ACCESS_VIOLATION";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
        return "ARRAY_BOUNDS_EXCEEDED";
    case EXCEPTION_DATATYPE_MISALIGNMENT:
        return "DATATYPE_MISALIGNMENT";
    case EXCEPTION_FLT_DIVIDE_BY_ZERO:
        return "FLT_DIVIDE_BY_ZERO";
    case EXCEPTION_ILLEGAL_INSTRUCTION:
        return "ILLEGAL_INSTRUCTION";
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
        return "INT_DIVIDE_BY_ZERO";
    case EXCEPTION_PRIV_INSTRUCTION:
        return "PRIV_INSTRUCTION";
    case EXCEPTION_STACK_OVERFLOW:
        return "STACK_OVERFLOW";
    default:
        return "UNKNOWN";
    }
}

}  // namespace

// DbgHelp's default search path is the working directory and the PDB path baked into the
// executable (the build machine's). A user's crash log is symbolised from the .pdb shipped beside
// the .exe, so that directory goes first.
void initSymbols(HANDLE proc) {
    char exe[MAX_PATH] = {};
    char path[2 * MAX_PATH + 8] = {};
    const DWORD n = GetModuleFileNameA(nullptr, exe, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        char* slash = std::strrchr(exe, '\\');
        if (slash != nullptr)
            *slash = '\0';
        std::snprintf(path, sizeof(path), "%s;.", exe);
    }
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_DEFERRED_LOADS | SYMOPT_UNDNAME);
    SymInitialize(proc, path[0] ? path : nullptr, TRUE);
}

namespace {

void printFrame(HANDLE proc, DWORD64 addr, int idx) {
    // Symbol name
    char symBuf[sizeof(SYMBOL_INFO) + 512] = {};
    SYMBOL_INFO* sym = reinterpret_cast<SYMBOL_INFO*>(symBuf);
    sym->SizeOfStruct = sizeof(SYMBOL_INFO);
    sym->MaxNameLen = 511;
    DWORD64 disp = 0;
    const char* name = "<unknown>";
    if (SymFromAddr(proc, addr, &disp, sym))
        name = sym->Name;

    // Module
    char modName[MAX_PATH] = "?";
    IMAGEHLP_MODULE64 mod = {};
    mod.SizeOfStruct = sizeof(mod);
    if (SymGetModuleInfo64(proc, addr, &mod))  // the RVA lets an unsymbolised log be read offline
        std::snprintf(modName, sizeof(modName), "%s[+0x%llx]", mod.ModuleName,
                      static_cast<unsigned long long>(addr - mod.BaseOfImage));

    // Line
    IMAGEHLP_LINE64 line = {};
    line.SizeOfStruct = sizeof(line);
    DWORD lineDisp = 0;
    if (SymGetLineFromAddr64(proc, addr, &lineDisp, &line)) {
        std::fprintf(stderr, "  [%2d] 0x%016llx %s!%s + 0x%llx  (%s:%lu)\n", idx, (unsigned long long)addr, modName,
                     name, (unsigned long long)disp, line.FileName, line.LineNumber);
    } else {
        std::fprintf(stderr, "  [%2d] 0x%016llx %s!%s + 0x%llx\n", idx, (unsigned long long)addr, modName, name,
                     (unsigned long long)disp);
    }
}

// The filter ends the process itself, so Windows Error Reporting never writes its LocalDumps file:
// write one where WER would (%LOCALAPPDATA%\CrashDumps), with every thread's stack.
void writeMinidump(EXCEPTION_POINTERS* ep) {
    char dir[MAX_PATH] = {};
    const DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", dir, MAX_PATH);
    if (n == 0 || n >= MAX_PATH)
        return;
    char path[MAX_PATH + 64] = {};
    std::snprintf(path, sizeof(path), "%s\\CrashDumps", dir);
    CreateDirectoryA(path, nullptr);
    std::snprintf(path, sizeof(path), "%s\\CrashDumps\\awakening_of_mono.exe.%lu.dmp", dir, GetCurrentProcessId());
    HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return;
    MINIDUMP_EXCEPTION_INFORMATION mei = {};
    mei.ThreadId = GetCurrentThreadId();
    mei.ExceptionPointers = ep;
    mei.ClientPointers = FALSE;
    const BOOL ok = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), f,
                                      static_cast<MINIDUMP_TYPE>(MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules |
                                                                 MiniDumpWithIndirectlyReferencedMemory),
                                      &mei, nullptr, nullptr);
    CloseHandle(f);
    noteMinidump(std::strrchr(path, '\\') + 1);
    std::fprintf(stderr, "Minidump: %s%s\n", path, ok ? "" : " (write failed)");
    std::fflush(stderr);
}

LONG WINAPI filter(EXCEPTION_POINTERS* ep) {
    EXCEPTION_RECORD* er = ep->ExceptionRecord;
    CONTEXT* ctx = ep->ContextRecord;

    // The report first with offsets only: the names below need the heap and DbgHelp, which may be what broke.
    const bool report = claimCrash();
    if (report) {
        static CONTEXT s_copy;
        s_copy = *ctx;
        if (isBadAlloc(er))
            noteStopCause(StopCause::OutOfMemory);
        captureStack(s_copy, crashStack());
        writeCrashReport(reportType(er->ExceptionCode));
    }

    std::fprintf(stderr, "\n========== CRASH ==========\n");
    std::fprintf(stderr, "Exception: %s (0x%08lx) at PC 0x%016llx, thread %lu\n", exceptionName(er->ExceptionCode),
                 er->ExceptionCode, (unsigned long long)er->ExceptionAddress, GetCurrentThreadId());
    if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2) {
        const char* op = er->ExceptionInformation[0] == 0   ? "READ"
                         : er->ExceptionInformation[0] == 1 ? "WRITE"
                         : er->ExceptionInformation[0] == 8 ? "EXECUTE"
                                                            : "?";
        std::fprintf(stderr, "Access violation: %s of address 0x%016llx\n", op,
                     (unsigned long long)er->ExceptionInformation[1]);
    }

    HANDLE proc = GetCurrentProcess();
    DbgHelpLock lock;
    initSymbols(proc);

    STACKFRAME64 sf = {};
    DWORD machine;
#if defined(_M_X64)
    machine = IMAGE_FILE_MACHINE_AMD64;
    sf.AddrPC.Offset = ctx->Rip;
    sf.AddrPC.Mode = AddrModeFlat;
    sf.AddrFrame.Offset = ctx->Rbp;
    sf.AddrFrame.Mode = AddrModeFlat;
    sf.AddrStack.Offset = ctx->Rsp;
    sf.AddrStack.Mode = AddrModeFlat;
#else
    machine = IMAGE_FILE_MACHINE_I386;
    sf.AddrPC.Offset = ctx->Eip;
    sf.AddrPC.Mode = AddrModeFlat;
    sf.AddrFrame.Offset = ctx->Ebp;
    sf.AddrFrame.Mode = AddrModeFlat;
    sf.AddrStack.Offset = ctx->Esp;
    sf.AddrStack.Mode = AddrModeFlat;
#endif

    std::fprintf(stderr, "Stack trace:\n");
    for (int i = 0; i < 48; ++i) {
        if (!StackWalk64(machine, proc, GetCurrentThread(), &sf, ctx, nullptr, SymFunctionTableAccess64,
                         SymGetModuleBase64, nullptr))
            break;
        if (sf.AddrPC.Offset == 0)
            break;
        printFrame(proc, sf.AddrPC.Offset, i);
    }
    std::fprintf(stderr, "===========================\n");
    std::fflush(stderr);

    if (report) {
        nameFrames(crashStack());
        writeCrashReport(reportType(er->ExceptionCode));
    }
    SymCleanup(proc);
    writeMinidump(ep);
    return EXCEPTION_EXECUTE_HANDLER;  // terminate
}

}  // anonymous (crash filter)

// --- DEBUG memory write-watchpoint -------------------------------------------------
namespace {
void* g_watchAddr = nullptr;
char g_watchLabel[64] = {};
bool g_watchSymInit = false;

void symbolizeWriter(CONTEXT* trapCtx) {
    HANDLE proc = GetCurrentProcess();
    if (!g_watchSymInit) {
        initSymbols(proc);
        g_watchSymInit = true;
    }
    std::fprintf(stderr, "[memwatch %s] WRITE detected — caller stack:\n", g_watchLabel);
    CONTEXT ctx = *trapCtx;  // copy: StackWalk64 mutates the context
    STACKFRAME64 sf = {};
    sf.AddrPC.Offset = ctx.Rip;
    sf.AddrPC.Mode = AddrModeFlat;
    sf.AddrFrame.Offset = ctx.Rbp;
    sf.AddrFrame.Mode = AddrModeFlat;
    sf.AddrStack.Offset = ctx.Rsp;
    sf.AddrStack.Mode = AddrModeFlat;
    for (int i = 0; i < 12; ++i) {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, proc, GetCurrentThread(), &sf, &ctx, nullptr,
                         SymFunctionTableAccess64, SymGetModuleBase64, nullptr))
            break;
        if (sf.AddrPC.Offset == 0)
            break;
        char symBuf[sizeof(SYMBOL_INFO) + 512] = {};
        SYMBOL_INFO* sym = reinterpret_cast<SYMBOL_INFO*>(symBuf);
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen = 511;
        DWORD64 disp = 0;
        const char* name = "<unknown>";
        if (SymFromAddr(proc, sf.AddrPC.Offset, &disp, sym))
            name = sym->Name;
        IMAGEHLP_LINE64 line = {};
        line.SizeOfStruct = sizeof(line);
        DWORD lineDisp = 0;
        if (SymGetLineFromAddr64(proc, sf.AddrPC.Offset, &lineDisp, &line))
            std::fprintf(stderr, "    [%2d] %s + 0x%llx  (%s:%lu)\n", i, name, (unsigned long long)disp, line.FileName,
                         line.LineNumber);
        else
            std::fprintf(stderr, "    [%2d] 0x%016llx %s + 0x%llx\n", i, (unsigned long long)sf.AddrPC.Offset, name,
                         (unsigned long long)disp);
    }
    std::fflush(stderr);
}

LONG CALLBACK watchVeh(EXCEPTION_POINTERS* ep) {
    if (ep->ExceptionRecord->ExceptionCode == EXCEPTION_SINGLE_STEP) {
        CONTEXT* c = ep->ContextRecord;
        if (c->Dr6 & 0xfull) {  // a hardware DR fired
            static int hits = 0;
            if (++hits <= 3)
                symbolizeWriter(c);  // walk caller stack (limit log spam)
            c->Dr6 = 0;              // clear status; breakpoint stays armed via Dr7
            return EXCEPTION_CONTINUE_EXECUTION;
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
}  // anonymous

void armWriteWatch(void* addr, const char* label) {
    g_watchAddr = addr;
    std::snprintf(g_watchLabel, sizeof(g_watchLabel), "%s", label ? label : "");
    AddVectoredExceptionHandler(1 /*first*/, watchVeh);

    // Set DR0 = addr, DR7: L0 enable, RW0=01 (write), LEN0=11 (4 bytes). Use a real handle to
    // the current thread (the pseudo-handle does not reliably apply debug regs).
    HANDLE h = OpenThread(THREAD_ALL_ACCESS, FALSE, GetCurrentThreadId());
    if (!h) {
        std::fprintf(stderr, "[memwatch] OpenThread failed\n");
        return;
    }
    CONTEXT c = {};
    c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    if (!GetThreadContext(h, &c)) {
        std::fprintf(stderr, "[memwatch] GetThreadContext failed\n");
        CloseHandle(h);
        return;
    }
    c.Dr0 = reinterpret_cast<DWORD64>(addr);
    c.Dr7 &= ~0xffffull;       // clear existing L/G bits for DR0..3 region we touch
    c.Dr7 |= 0x1ull;           // L0 = 1 (local enable DR0)
    c.Dr7 &= ~(0xfull << 16);  // clear RW0/LEN0
    c.Dr7 |= (0x1ull << 16);   // RW0 = 01 (break on data write)
    c.Dr7 |= (0x3ull << 18);   // LEN0 = 11 (4 bytes)
    c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    if (!SetThreadContext(h, &c))
        std::fprintf(stderr, "[memwatch] SetThreadContext failed (%lu)\n", GetLastError());
    else
        std::fprintf(stderr, "[memwatch %s] armed write-watch on 0x%p (Dr7=0x%llx)\n", g_watchLabel, addr,
                     (unsigned long long)c.Dr7);
    CloseHandle(h);
}

namespace {

// The game's own stops (abort, a failed runtime check): their callers are the stack.
void reportStop(const char* type) {
    if (!claimCrash())
        return;
    static CONTEXT s_ctx;
    RtlCaptureContext(&s_ctx);
    captureStack(s_ctx, crashStack());
    writeCrashReport(type);
    DbgHelpLock lock;
    initSymbols(GetCurrentProcess());
    nameFrames(crashStack());
    writeCrashReport(type);
}

// abort() goes on to its exit code 3 when this returns.
void __cdecl onAbort(int) {
    reportStop("abort");
}

int __cdecl rtcErrorFunc(int errType, const wchar_t* file, int line, const wchar_t* module, const wchar_t* fmt, ...) {
    wchar_t msg[512] = L"";
    if (fmt) {
        std::va_list ap;
        va_start(ap, fmt);
        _vsnwprintf_s(msg, _countof(msg), _TRUNCATE, fmt, ap);
        va_end(ap);
    }
    std::fprintf(stderr, "\n[rtc] runtime check %d FAILED: %ls\n", errType, msg);
    std::fprintf(stderr, "[rtc]   %ls:%d (%ls)\n", file ? file : L"?", line, module ? module : L"?");
    std::fflush(stderr);
    reportStop("assert");
    // CHOICE (host equivalent failure value): exit rather than resume.  A frame check fires
    // because the frame is ALREADY corrupt, so resuming is undefined.  109 sits beside
    // iosJumpRecoverPoint's 108 so a log says which arm ended the run.
    std::_Exit(109);
}

void __cdecl invalidParamHandler(const wchar_t* expr, const wchar_t* func, const wchar_t* file, unsigned int line,
                                 std::uintptr_t) {
    std::fprintf(stderr, "\n[crt] invalid parameter: %ls in %ls (%ls:%u)\n", expr ? expr : L"?", func ? func : L"?",
                 file ? file : L"?", line);
    std::fflush(stderr);
    reportStop("assert");
    std::_Exit(110);  // CHOICE, same tie-breaker as 109 above
}
}  // anonymous (CRT report routing)

void fiberStackGuarantee() {
    ULONG guarantee = 64 * 1024;
    SetThreadStackGuarantee(&guarantee);
}

void installCrashHandler() {
    // Reserve guaranteed stack so the filter can still run on a STACK_OVERFLOW
    // (otherwise the handler faults again on the exhausted stack and we get a
    // bare segfault with no dump). 64 KB is ample for StackWalk + DbgHelp.
    fiberStackGuarantee();
    SetUnhandledExceptionFilter(filter);

    const int reportTypes[3] = {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT};
    for (int i = 0; i < 3; ++i) {
        _CrtSetReportMode(reportTypes[i], _CRTDBG_MODE_FILE);
        _CrtSetReportFile(reportTypes[i], _CRTDBG_FILE_STDERR);
    }
    std::signal(SIGABRT, onAbort);
    _set_invalid_parameter_handler(invalidParamHandler);
    _set_abort_behavior(_WRITE_ABORT_MSG, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    _RTC_error_fnW hook = rtcErrorFunc;  // signature checked in every configuration
#if defined(__MSVC_RUNTIME_CHECKS)
    _RTC_SetErrorFuncW(hook);
#else
    (void)hook;
#endif
}

}
}  // namespace kernel::debug

#else

#include <csignal>
#include <dlfcn.h>
#include <exception>
#include <new>
#include <typeinfo>
#ifdef __APPLE__
#include <sys/ucontext.h>
#else
#include <ucontext.h>
#endif
#include <unwind.h>
#include "../platform/host_fiber_backend.h"

namespace kernel {
namespace debug {
namespace {

const char* signalName(int sig) {
    switch (sig) {
    case SIGSEGV:
        return "SIGSEGV";
    case SIGBUS:
        return "SIGBUS";
    case SIGILL:
        return "SIGILL";
    case SIGFPE:
        return "SIGFPE";
    case SIGABRT:
        return "SIGABRT";
    case SIGTRAP:
        return "SIGTRAP";
    default:
        return "UNKNOWN";
    }
}

const int kCrashSignals[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGTRAP};

// Frames are named from the dynamic symbol table (-rdynamic); file:line comes offline from
// llvm-symbolizer on the printed module offset.
_Unwind_Reason_Code printFrame(_Unwind_Context* uc, void* arg) {
    int* idx = static_cast<int*>(arg);
    const std::uintptr_t pc = _Unwind_GetIP(uc);
    if (pc == 0 || *idx >= 48)
        return _URC_END_OF_STACK;
    Dl_info info = {};
    if (dladdr(reinterpret_cast<void*>(pc), &info) != 0 && info.dli_fname != nullptr) {
        const char* mod = std::strrchr(info.dli_fname, '/');
        mod = mod ? mod + 1 : info.dli_fname;
        const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(info.dli_fbase);
        if (info.dli_sname != nullptr)
            std::fprintf(stderr, "  [%2d] 0x%016llx %s[+0x%llx]!%s + 0x%llx\n", *idx, (unsigned long long)pc, mod,
                         (unsigned long long)(pc - base), info.dli_sname,
                         (unsigned long long)(pc - reinterpret_cast<std::uintptr_t>(info.dli_saddr)));
        else
            std::fprintf(stderr, "  [%2d] 0x%016llx %s[+0x%llx]!<unknown>\n", *idx, (unsigned long long)pc, mod,
                         (unsigned long long)(pc - base));
    } else {
        std::fprintf(stderr, "  [%2d] 0x%016llx ?!<unknown>\n", *idx, (unsigned long long)pc);
    }
    ++*idx;
    return _URC_NO_REASON;
}

// No in-process minidump: after the stack the default action runs, so the kernel writes a core
// (ulimit -c unlimited / coredumpctl).
void handler(int sig, siginfo_t* si, void* ucv) {
    std::uintptr_t pc = 0, sp = 0;
#if defined(__APPLE__) && defined(__x86_64__)
    pc = static_cast<ucontext_t*>(ucv)->uc_mcontext->__ss.__rip;
    sp = static_cast<ucontext_t*>(ucv)->uc_mcontext->__ss.__rsp;
#elif defined(__x86_64__)
    pc = static_cast<std::uintptr_t>(static_cast<ucontext_t*>(ucv)->uc_mcontext.gregs[REG_RIP]);
    sp = static_cast<std::uintptr_t>(static_cast<ucontext_t*>(ucv)->uc_mcontext.gregs[REG_RSP]);
#elif defined(__APPLE__) && defined(__aarch64__)
    pc = static_cast<ucontext_t*>(ucv)->uc_mcontext->__ss.__pc;
    sp = static_cast<ucontext_t*>(ucv)->uc_mcontext->__ss.__sp;
#elif defined(__aarch64__)
    pc = static_cast<std::uintptr_t>(static_cast<ucontext_t*>(ucv)->uc_mcontext.pc);
    sp = static_cast<std::uintptr_t>(static_cast<ucontext_t*>(ucv)->uc_mcontext.sp);
#endif
    // The report first with offsets only, then with names (dladdr takes the dynamic linker's lock).
    const bool report = claimCrash();
    const char* const type = sig == SIGABRT ? "abort" : signalName(sig);
    if (report) {
        // An overflow faults in a fiber's guard page, or next to the stack pointer on a thread's own stack.
        const std::uintptr_t at = reinterpret_cast<std::uintptr_t>(si->si_addr);
        if ((sig == SIGSEGV || sig == SIGBUS) &&
            (::kernel::platform::hostFiberGuardOwner(si->si_addr) != nullptr || at + 0x10000 - sp < 0x11000))
            noteStopCause(StopCause::StackOverflow);
        captureStack(pc, crashStack());
        writeCrashReport(type);
    }
    std::fprintf(stderr, "\n========== CRASH ==========\n");
    std::fprintf(stderr, "Signal: %s (%d, code %d) at PC 0x%016llx\n", signalName(sig), sig, si->si_code,
                 (unsigned long long)pc);
    if (sig == SIGSEGV || sig == SIGBUS)
        std::fprintf(stderr, "Fault address: 0x%016llx\n",
                     (unsigned long long)reinterpret_cast<std::uintptr_t>(si->si_addr));
    if (sig == SIGSEGV || sig == SIGBUS) {
        if (const auto* f = ::kernel::platform::hostFiberGuardOwner(si->si_addr)) {
            Dl_info entry = {};
            const bool named = dladdr(reinterpret_cast<void*>(f->fn), &entry) != 0 && entry.dli_sname != nullptr;
            std::fprintf(stderr, "fiber stack overflow (thread %lld)\n  entry %s, stack %llu bytes\n",
                         (long long)reinterpret_cast<std::intptr_t>(f->arg), named ? entry.dli_sname : "?",
                         (unsigned long long)(f->mapSize - ::kernel::platform::hostFiberPageSize()));
        }
    }
    std::fprintf(stderr, "Stack trace:\n");
    int idx = 0;
    _Unwind_Backtrace(printFrame, &idx);
    std::fprintf(stderr, "===========================\n");
    std::fflush(stderr);
    if (report) {
        nameFrames(crashStack());
        writeCrashReport(type);
    }

    struct sigaction dfl = {};
    dfl.sa_handler = SIG_DFL;
    sigemptyset(&dfl.sa_mask);
    sigaction(sig, &dfl, nullptr);
    raise(sig);
}

std::terminate_handler g_terminateBefore = nullptr;
void onTerminate() {
    const std::type_info* const t = abi::__cxa_current_exception_type();
    if (t != nullptr && std::strcmp(t->name(), typeid(std::bad_alloc).name()) == 0)
        noteStopCause(StopCause::OutOfMemory);
    if (g_terminateBefore != nullptr)
        g_terminateBefore();
    std::abort();
}

}  // anonymous (crash handler)

void armWriteWatch(void* addr, const char* label) {
    std::fprintf(stderr, "[memwatch %s] hardware write-watch on %p is Windows-only; use gdb watch\n",
                 label ? label : "", addr);
}

void installCrashHandler() {
    // The handler runs on its own stack, so a stack overflow still reports.
    ::kernel::platform::hostFiberInstallAltStack();
    findOwnImage();
    captureStack(0, crashStack());  // the first unwind loads and allocates
    crashStack().count = 0;
    g_terminateBefore = std::set_terminate(onTerminate);

    struct sigaction sa = {};
    sa.sa_sigaction = handler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    for (int sig : kCrashSignals)
        sigaction(sig, &sa, nullptr);
}

}
}  // namespace kernel::debug

#endif
