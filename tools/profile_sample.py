"""Sampling CPU profiler for a running awakening_of_mono.exe (Windows, no admin needed).

Launches the exe (cwd = the corpus root above it), waits --warmup seconds, then for --seconds
suspends the game's main thread about once a millisecond, walks its stack with DbgHelp
StackWalk64 and resumes it. Fiber stacks walk like any other: the context's RSP is on the
running fiber. Prints the top functions by SELF samples (leaf frame) and by INCLUSIVE samples
(any frame, each function counted once per stack), then kills the exe it started.

  python tools/profile_sample.py <exe> [--seconds 20] [--warmup 8] [--top 40] [--stacks SUBSTR]... [-- exe args...]

Exit 0 with a report, 3 UNMEASURED when it could not attach, symbolise or collect samples.
The main thread is the process's first thread (the one that entered main); a bgfx render thread
and SDL's helpers are skipped.
"""
import argparse, collections, ctypes, os, subprocess, sys, time
from ctypes import wintypes

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
dh = ctypes.WinDLL("dbghelp", use_last_error=True)

TH32CS_SNAPTHREAD = 0x4
THREAD_ALL = 0x0002 | 0x0008 | 0x0010 | 0x0040   # suspend/resume, get/set context, query
CONTEXT_FULL = 0x10000B
IMAGE_FILE_MACHINE_AMD64 = 0x8664


class THREADENTRY32(ctypes.Structure):
    _fields_ = [("dwSize", wintypes.DWORD), ("cntUsage", wintypes.DWORD),
                ("th32ThreadID", wintypes.DWORD), ("th32OwnerProcessID", wintypes.DWORD),
                ("tpBasePri", ctypes.c_long), ("tpDeltaPri", ctypes.c_long),
                ("dwFlags", wintypes.DWORD)]


class M128A(ctypes.Structure):
    _fields_ = [("Low", ctypes.c_uint64), ("High", ctypes.c_int64)]


class CONTEXT(ctypes.Structure):
    _pack_ = 16
    _fields_ = [("P1Home", ctypes.c_uint64), ("P2Home", ctypes.c_uint64),
                ("P3Home", ctypes.c_uint64), ("P4Home", ctypes.c_uint64),
                ("P5Home", ctypes.c_uint64), ("P6Home", ctypes.c_uint64),
                ("ContextFlags", wintypes.DWORD), ("MxCsr", wintypes.DWORD),
                ("SegCs", wintypes.WORD), ("SegDs", wintypes.WORD), ("SegEs", wintypes.WORD),
                ("SegFs", wintypes.WORD), ("SegGs", wintypes.WORD), ("SegSs", wintypes.WORD),
                ("EFlags", wintypes.DWORD),
                ("Dr0", ctypes.c_uint64), ("Dr1", ctypes.c_uint64), ("Dr2", ctypes.c_uint64),
                ("Dr3", ctypes.c_uint64), ("Dr6", ctypes.c_uint64), ("Dr7", ctypes.c_uint64),
                ("Rax", ctypes.c_uint64), ("Rcx", ctypes.c_uint64), ("Rdx", ctypes.c_uint64),
                ("Rbx", ctypes.c_uint64), ("Rsp", ctypes.c_uint64), ("Rbp", ctypes.c_uint64),
                ("Rsi", ctypes.c_uint64), ("Rdi", ctypes.c_uint64), ("R8", ctypes.c_uint64),
                ("R9", ctypes.c_uint64), ("R10", ctypes.c_uint64), ("R11", ctypes.c_uint64),
                ("R12", ctypes.c_uint64), ("R13", ctypes.c_uint64), ("R14", ctypes.c_uint64),
                ("R15", ctypes.c_uint64), ("Rip", ctypes.c_uint64),
                ("FltSave", ctypes.c_byte * 512),
                ("VectorRegister", M128A * 26), ("VectorControl", ctypes.c_uint64),
                ("DebugControl", ctypes.c_uint64), ("LastBranchToRip", ctypes.c_uint64),
                ("LastBranchFromRip", ctypes.c_uint64), ("LastExceptionToRip", ctypes.c_uint64),
                ("LastExceptionFromRip", ctypes.c_uint64)]


class ADDRESS64(ctypes.Structure):
    _fields_ = [("Offset", ctypes.c_uint64), ("Segment", wintypes.WORD), ("Mode", ctypes.c_int)]


class KDHELP64(ctypes.Structure):
    _fields_ = [("Thread", ctypes.c_uint64), ("ThCallbackStack", wintypes.DWORD),
                ("ThCallbackBStore", wintypes.DWORD), ("NextCallback", wintypes.DWORD),
                ("FramePointer", wintypes.DWORD), ("KiCallUserMode", ctypes.c_uint64),
                ("KeUserCallbackDispatcher", ctypes.c_uint64),
                ("SystemRangeStart", ctypes.c_uint64),
                ("KiUserExceptionDispatcher", ctypes.c_uint64), ("StackBase", ctypes.c_uint64),
                ("StackLimit", ctypes.c_uint64), ("BuildVersion", wintypes.DWORD),
                ("RetpolineStubFunctionTableSize", wintypes.DWORD),
                ("RetpolineStubFunctionTable", ctypes.c_uint64),
                ("RetpolineStubOffset", wintypes.DWORD), ("RetpolineStubSize", wintypes.DWORD),
                ("Reserved0", ctypes.c_uint64 * 2)]


class STACKFRAME64(ctypes.Structure):
    _fields_ = [("AddrPC", ADDRESS64), ("AddrReturn", ADDRESS64), ("AddrFrame", ADDRESS64),
                ("AddrStack", ADDRESS64), ("AddrBStore", ADDRESS64),
                ("FuncTableEntry", ctypes.c_void_p), ("Params", ctypes.c_uint64 * 4),
                ("Far", wintypes.BOOL), ("Virtual", wintypes.BOOL),
                ("Reserved", ctypes.c_uint64 * 3), ("KdHelp", KDHELP64)]


class SYMBOL_INFO(ctypes.Structure):
    _fields_ = [("SizeOfStruct", wintypes.ULONG), ("TypeIndex", wintypes.ULONG),
                ("Reserved", ctypes.c_uint64 * 2), ("Index", wintypes.ULONG),
                ("Size", wintypes.ULONG), ("ModBase", ctypes.c_uint64), ("Flags", wintypes.ULONG),
                ("Value", ctypes.c_uint64), ("Address", ctypes.c_uint64),
                ("Register", wintypes.ULONG), ("Scope", wintypes.ULONG), ("Tag", wintypes.ULONG),
                ("NameLen", wintypes.ULONG), ("MaxNameLen", wintypes.ULONG),
                ("Name", ctypes.c_char * 1024)]


dh.StackWalk64.argtypes = [wintypes.DWORD, wintypes.HANDLE, wintypes.HANDLE,
                           ctypes.POINTER(STACKFRAME64), ctypes.c_void_p, ctypes.c_void_p,
                           ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p]
dh.SymFunctionTableAccess64.restype = ctypes.c_void_p
dh.SymGetModuleBase64.restype = ctypes.c_uint64
dh.SymFromAddr.argtypes = [wintypes.HANDLE, ctypes.c_uint64, ctypes.POINTER(ctypes.c_uint64),
                           ctypes.POINTER(SYMBOL_INFO)]
k32.OpenThread.restype = wintypes.HANDLE
k32.OpenProcess.restype = wintypes.HANDLE
k32.CreateToolhelp32Snapshot.restype = wintypes.HANDLE


def unmeasured(msg):
    print("UNMEASURED:", msg)
    sys.exit(3)


def threads_of(pid):
    snap = k32.CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0)
    te = THREADENTRY32()
    te.dwSize = ctypes.sizeof(te)
    out = []
    ok = k32.Thread32First(snap, ctypes.byref(te))
    while ok:
        if te.th32OwnerProcessID == pid:
            out.append(te.th32ThreadID)
        ok = k32.Thread32Next(snap, ctypes.byref(te))
    k32.CloseHandle(snap)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("exe")
    ap.add_argument("--seconds", type=float, default=20.0)
    ap.add_argument("--warmup", type=float, default=8.0)
    ap.add_argument("--top", type=int, default=40)
    ap.add_argument("--depth", type=int, default=64)
    ap.add_argument("--stacks", action="append", default=[],
                    help="print the commonest call chains through frames matching this substring")
    ap.add_argument("rest", nargs=argparse.REMAINDER)
    a = ap.parse_args()
    exe = os.path.abspath(a.exe)
    if not os.path.isfile(exe):
        unmeasured(f"exe not found: {exe}")
    root = os.path.dirname(exe)
    while not os.path.isfile(os.path.join(root, "extracted", "preview", "nico_manifest.json")):
        up = os.path.dirname(root)
        if up == root:
            unmeasured(f"no extracted/preview/ above {exe}")
        root = up
    extra = [x for x in a.rest if x != "--"]
    log = open(os.path.join(os.environ.get("TEMP", "."), f"aom_profile_{os.getpid()}.log"), "w")
    p = subprocess.Popen([exe] + extra, cwd=root, stdout=log, stderr=subprocess.STDOUT)
    try:
        time.sleep(a.warmup)
        if p.poll() is not None:
            unmeasured(f"exe exited during warmup (code {p.returncode})")
        tids = threads_of(p.pid)
        if not tids:
            unmeasured("no threads found")
        hth = k32.OpenThread(THREAD_ALL, False, tids[0])
        hproc = k32.OpenProcess(0x1F0FFF, False, p.pid)
        if not hth or not hproc:
            unmeasured(f"OpenThread/OpenProcess failed ({ctypes.get_last_error()})")
        dh.SymSetOptions(0x2 | 0x4 | 0x10)   # UNDNAME | DEFERRED_LOADS | LOAD_LINES
        if not dh.SymInitializeW(hproc, None, True):
            unmeasured(f"SymInitialize failed ({ctypes.get_last_error()})")
        fta = ctypes.cast(dh.SymFunctionTableAccess64, ctypes.c_void_p)
        gmb = ctypes.cast(dh.SymGetModuleBase64, ctypes.c_void_p)
        ctx = CONTEXT()
        stacks = []
        t_end = time.perf_counter() + a.seconds
        while time.perf_counter() < t_end:
            if k32.SuspendThread(hth) == 0xFFFFFFFF:
                break
            ctx.ContextFlags = CONTEXT_FULL
            pcs = []
            if k32.GetThreadContext(hth, ctypes.byref(ctx)):
                sf = STACKFRAME64()
                sf.AddrPC.Offset, sf.AddrPC.Mode = ctx.Rip, 3
                sf.AddrFrame.Offset, sf.AddrFrame.Mode = ctx.Rbp, 3
                sf.AddrStack.Offset, sf.AddrStack.Mode = ctx.Rsp, 3
                for _ in range(a.depth):
                    if not dh.StackWalk64(IMAGE_FILE_MACHINE_AMD64, hproc, hth, ctypes.byref(sf),
                                          ctypes.byref(ctx), None, fta, gmb, None):
                        break
                    if sf.AddrPC.Offset == 0:
                        break
                    pcs.append(sf.AddrPC.Offset)
            k32.ResumeThread(hth)
            if pcs:
                stacks.append(pcs)
            time.sleep(0.001)
        if not stacks:
            unmeasured("no samples")
        cache = {}
        si = SYMBOL_INFO()

        def sym(pc):
            if pc in cache:
                return cache[pc]
            si.SizeOfStruct = 88
            si.MaxNameLen = 1000
            disp = ctypes.c_uint64(0)
            name = (si.Name.decode(errors="replace")
                    if dh.SymFromAddr(hproc, pc, ctypes.byref(disp), ctypes.byref(si))
                    else f"?{pc:#x}")
            cache[pc] = name
            return name

        self_c, incl_c = collections.Counter(), collections.Counter()
        for pcs in stacks:
            names = [sym(pc) for pc in pcs]
            self_c[names[0]] += 1
            for n in set(names):
                incl_c[n] += 1
        n = len(stacks)
        print(f"exe={exe}\nsamples={n} over {a.seconds:.0f}s (warmup {a.warmup:.0f}s), "
              f"main thread tid={tids[0]}")
        print("\n-- SELF (leaf) --")
        for name, c in self_c.most_common(a.top):
            print(f"{100.0 * c / n:6.2f}%  {c:6d}  {name}")
        print("\n-- INCLUSIVE --")
        for name, c in incl_c.most_common(a.top):
            print(f"{100.0 * c / n:6.2f}%  {c:6d}  {name}")
        for pat in a.stacks:
            chains = collections.Counter()
            for pcs in stacks:
                names = [sym(pc) for pc in pcs]
                hit = next((i for i, nm in enumerate(names) if pat in nm), None)
                if hit is not None:
                    chains[" <- ".join(names[hit:hit + 8])] += 1
            print(f"\n-- STACKS through '{pat}' ({sum(chains.values())} samples) --")
            for chain, c in chains.most_common(12):
                print(f"{100.0 * c / n:6.2f}%  {c:6d}  {chain}")
    finally:
        if p.poll() is None:
            p.kill()
            p.wait()
        log.close()


if __name__ == "__main__":
    main()
