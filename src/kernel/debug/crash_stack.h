#pragma once
// Stacks for the crash and freeze reports: raw frames without the heap or a lock, then their names. Shared by
// crash_handler.cpp and freeze_watch.cpp.
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "crash_report_writer.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dbghelp.h>

extern "C" IMAGE_DOS_HEADER __ImageBase;
#else
#include <cxxabi.h>
#include <dlfcn.h>
#include <signal.h>
#include <unwind.h>
#ifdef __APPLE__
#include <mach-o/loader.h>
#else
#include <link.h>
#include <ucontext.h>
#endif
#endif

namespace kernel {
namespace debug {

inline void frameModule(ReportFrame& f, const char* path) {
    const char* name = path;
    for (const char* p = path; *p; ++p)
        if (*p == '/' || *p == '\\')
            name = p + 1;
    std::size_t n = 0;
    for (; name[n] && n + 1 < sizeof f.module; ++n)
        f.module[n] = name[n];
    f.module[n] = 0;
}

#ifdef _WIN32

// DbgHelp is single-threaded and the freeze watchdog uses it beside the crash filter. A crash gives up waiting after
// 3 s and goes on: its own thread, or one that is stuck, may hold it.
inline std::atomic<DWORD> g_dbghelpOwner{0};
struct DbgHelpLock {
    bool mine = false;
    DbgHelpLock() {
        const DWORD self = GetCurrentThreadId();
        for (int i = 0; i < 300; ++i) {
            DWORD none = 0;
            if (g_dbghelpOwner.compare_exchange_strong(none, self)) {
                mine = true;
                return;
            }
            if (none == self)
                return;
            Sleep(10);
        }
    }
    ~DbgHelpLock() {
        if (mine)
            g_dbghelpOwner = 0;
    }
    DbgHelpLock(const DbgHelpLock&) = delete;
    DbgHelpLock& operator=(const DbgHelpLock&) = delete;
};

void initSymbols(HANDLE proc);  // crash_handler.cpp

// The first address of the function an unwind entry belongs to: a function split in parts has one entry a part, chained
// to the first.
inline std::uintptr_t functionStart(std::uintptr_t base, const RUNTIME_FUNCTION* fn) {
    for (int i = 0; i < 32 && (fn->UnwindData & 1) == 0; ++i) {  // bit 0: not an unwind record
        const auto* const info = reinterpret_cast<const std::uint8_t*>(base + fn->UnwindData);
        if (((info[0] >> 3) & UNW_FLAG_CHAININFO) == 0)
            break;
        fn = reinterpret_cast<const RUNTIME_FUNCTION*>(info + 4 + 2 * ((info[2] + 1) & ~1));
    }
    return base + fn->BeginAddress;
}

inline void frameAt(ReportFrame& f, std::uintptr_t pc, std::uintptr_t base, std::uintptr_t start) {
    f = ReportFrame();
    f.pc = pc;
    f.start = start;
    f.offset = base != 0 ? static_cast<std::uint32_t>(pc - base) : 0u;
    f.ours = base == reinterpret_cast<std::uintptr_t>(&__ImageBase);
    if (base == 0)
        return;
    if (f.ours) {
        frameModule(f, "awakening_of_mono");
        return;
    }
    // A DLL's own name, from its export directory: the loader's lists need the loader lock.
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(
        base + static_cast<std::uintptr_t>(reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew));
    const DWORD dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress;
    if (dir != 0)
        frameModule(
            f, reinterpret_cast<const char*>(base + reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(base + dir)->Name));
}

// The stack of a stopped context of this very thread. ctx is used up.
inline void captureStack(CONTEXT& ctx, ReportStack& out) {
    out.count = 0;
    __try {
        while (out.count < ReportStack::kMax) {
            DWORD64 base = 0;
            // A return address may be the first byte after its function.
            const DWORD64 at = ctx.Rip - (out.count > 0 ? 1 : 0);
            const PRUNTIME_FUNCTION fn = RtlLookupFunctionEntry(at, &base, nullptr);
            if (ctx.Rip != 0) {
                if (base == 0) {
                    MEMORY_BASIC_INFORMATION mbi{};
                    if (VirtualQuery(reinterpret_cast<void*>(ctx.Rip), &mbi, sizeof mbi) != 0 && mbi.Type == MEM_IMAGE)
                        base = reinterpret_cast<DWORD64>(mbi.AllocationBase);
                }
                frameAt(out.frame[out.count], ctx.Rip, base, fn != nullptr ? functionStart(base, fn) : 0u);
                ++out.count;
            }
            if (fn == nullptr) {  // a leaf, or a call to nowhere: the return address is on top of the stack
                ctx.Rip = *reinterpret_cast<DWORD64*>(ctx.Rsp);
                ctx.Rsp += 8;
            } else {
                void* handler = nullptr;
                DWORD64 frame = 0;
                RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, at, fn, &ctx, &handler, &frame, nullptr);
            }
            if (ctx.Rip == 0)
                break;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// Under a DbgHelpLock, after initSymbols. Allocates.
inline void nameFrames(ReportStack& s) {
    const HANDLE proc = GetCurrentProcess();
    alignas(SYMBOL_INFO) static char buf[sizeof(SYMBOL_INFO) + 512];
    for (int i = 0; i < s.count; ++i) {
        ReportFrame& f = s.frame[i];
        const DWORD64 at = f.pc - (i > 0 ? 1 : 0);
        std::memset(buf, 0, sizeof buf);
        SYMBOL_INFO* const sym = reinterpret_cast<SYMBOL_INFO*>(buf);
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen = 511;
        DWORD64 disp = 0;
        if (!SymFromAddr(proc, at, &disp, sym))
            continue;
        IMAGEHLP_MODULE64 mod = {};
        mod.SizeOfStruct = sizeof mod;
        // Without its PDB the game's own frames would all take the name of the nearest export.
        if (f.ours && SymGetModuleInfo64(proc, at, &mod) && mod.SymType != SymPdb)
            continue;
        // A static function of a library built without debug information has no symbol, and DbgHelp then answers with the
        // nearest one before it. The unwind table knows where the function really starts.
        constexpr ULONG kTagFunction = 5;
        const bool holds = sym->Tag == kTagFunction && at >= sym->Address && at < sym->Address + sym->Size;
        if (!holds && sym->Address != f.start && (f.ours || f.start != 0))
            continue;
        std::strncpy(f.name, sym->Name, sizeof f.name - 1);
    }
}

#else

// The game's own image, found before anything goes wrong.
struct OwnImage {
    std::uintptr_t base = 0, end = 0;
    char name[48] = {};
};
inline OwnImage g_ownImage;

inline void findOwnImage() {
    Dl_info self = {};
    if (dladdr(reinterpret_cast<void*>(&findOwnImage), &self) == 0)
        return;
    g_ownImage.base = reinterpret_cast<std::uintptr_t>(self.dli_fbase);
#ifdef __APPLE__
    const auto* const header = static_cast<const mach_header_64*>(self.dli_fbase);
    const auto* at = reinterpret_cast<const std::uint8_t*>(header + 1);
    std::uint64_t text = 0, last = 0;
    for (std::uint32_t i = 0; i < header->ncmds; ++i) {
        const auto* const command = reinterpret_cast<const load_command*>(at);
        if (command->cmd == LC_SEGMENT_64) {
            const auto* const segment = reinterpret_cast<const segment_command_64*>(at);
            if (std::strcmp(segment->segname, SEG_TEXT) == 0)
                text = segment->vmaddr;
            if (segment->vmaddr + segment->vmsize > last)
                last = segment->vmaddr + segment->vmsize;
        }
        at += command->cmdsize;
    }
    g_ownImage.end = g_ownImage.base + static_cast<std::uintptr_t>(last - text);
#else
    dl_iterate_phdr(
        [](dl_phdr_info* info, std::size_t, void*) {
            std::uintptr_t lo = ~std::uintptr_t{0}, hi = 0;
            for (int i = 0; i < info->dlpi_phnum; ++i)
                if (info->dlpi_phdr[i].p_type == PT_LOAD) {
                    const std::uintptr_t a = info->dlpi_addr + info->dlpi_phdr[i].p_vaddr;
                    lo = a < lo ? a : lo;
                    hi = a + info->dlpi_phdr[i].p_memsz > hi ? a + info->dlpi_phdr[i].p_memsz : hi;
                }
            if (g_ownImage.base >= lo && g_ownImage.base < hi)
                g_ownImage.end = hi;
            return 0;
        },
        nullptr);
#endif
}

struct UnwindTo {
    ReportStack* out;
    std::uintptr_t from;  // the interrupted instruction: the frames above it are the signal handler's
};
inline _Unwind_Reason_Code unwindFrame(_Unwind_Context* uc, void* arg) {
    UnwindTo& to = *static_cast<UnwindTo*>(arg);
    const std::uintptr_t pc = _Unwind_GetIP(uc);
    if (pc == 0 || to.out->count >= ReportStack::kMax)
        return _URC_END_OF_STACK;
    if (to.from != 0 && pc == to.from) {
        to.out->count = 0;
        to.from = 0;
    }
    ReportFrame& f = to.out->frame[to.out->count++];
    f.pc = pc;
    f.start = _Unwind_GetRegionStart(uc);
    f.offset = 0;
    f.ours = pc >= g_ownImage.base && pc < g_ownImage.end;
    f.varies = false;
    f.module[0] = f.name[0] = 0;
    if (f.ours) {
        f.offset = static_cast<std::uint32_t>(pc - g_ownImage.base);
        frameModule(f, "awakening_of_mono");
    }
    return _URC_NO_REASON;
}
inline void captureStack(std::uintptr_t pc, ReportStack& out) {
    out.count = 0;
    UnwindTo to{&out, pc};
    _Unwind_Backtrace(unwindFrame, &to);
}

// dladdr takes the dynamic linker's lock: never inside the freeze watchdog's signal handler.
inline void nameFrames(ReportStack& s) {
    for (int i = 0; i < s.count; ++i) {
        ReportFrame& f = s.frame[i];
        Dl_info info = {};
        if (dladdr(reinterpret_cast<void*>(f.pc - (i > 0 ? 1 : 0)), &info) == 0)
            continue;
        if (!f.ours && info.dli_fname != nullptr) {
            f.offset = static_cast<std::uint32_t>(f.pc - reinterpret_cast<std::uintptr_t>(info.dli_fbase));
            frameModule(f, info.dli_fname);
        }
        if (info.dli_sname != nullptr)
            std::strncpy(f.name, info.dli_sname, sizeof f.name - 1);
    }
}

#endif

}  // namespace debug
}  // namespace kernel
