"""Print the symbolised stack of every thread of a running awakening_of_mono.exe, by PID.

For a hang: run it against the frozen process (find the PID in Task Manager's Details tab, never
by name) and it suspends each thread in turn, walks its stack with DbgHelp StackWalk64 and resumes
it. The .pdb beside the .exe supplies function names and source lines. Fiber stacks walk like any
other: a thread's context is on whichever fiber it is running.

    python tools/dump_thread_stacks.py <pid> [--samples N] [--interval SEC] [--depth D]

Several samples tell a spin (the main thread's frames change) from a block (identical frames).
Exit 0 with the stacks, 3 UNMEASURED when the process cannot be opened or has no threads.
"""
import argparse
import ctypes
import os
import sys
import time
from ctypes import wintypes

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from profile_sample import (CONTEXT, CONTEXT_FULL, IMAGE_FILE_MACHINE_AMD64, STACKFRAME64,  # noqa: E402
                            SYMBOL_INFO, THREAD_ALL, dh, k32, threads_of)


class IMAGEHLP_LINE64(ctypes.Structure):
    _fields_ = [("SizeOfStruct", wintypes.DWORD), ("Key", ctypes.c_void_p),
                ("LineNumber", wintypes.DWORD), ("FileName", ctypes.c_char_p),
                ("Address", ctypes.c_uint64)]


dh.SymGetLineFromAddr64.argtypes = [wintypes.HANDLE, ctypes.c_uint64, ctypes.POINTER(wintypes.DWORD),
                                    ctypes.POINTER(IMAGEHLP_LINE64)]


def unmeasured(msg):
    print("UNMEASURED:", msg)
    sys.exit(3)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("pid", type=int)
    ap.add_argument("--samples", type=int, default=3)
    ap.add_argument("--interval", type=float, default=0.5)
    ap.add_argument("--depth", type=int, default=48)
    a = ap.parse_args()

    hproc = k32.OpenProcess(0x1F0FFF, False, a.pid)
    if not hproc:
        unmeasured(f"OpenProcess({a.pid}) failed ({ctypes.get_last_error()})")
    path = ctypes.create_unicode_buffer(1024)
    size = wintypes.DWORD(1024)
    k32.QueryFullProcessImageNameW(hproc, 0, path, ctypes.byref(size))
    print("exe:", path.value)
    dh.SymSetOptions(0x2 | 0x4 | 0x10)  # UNDNAME | DEFERRED_LOADS | LOAD_LINES
    if not dh.SymInitializeW(hproc, ctypes.c_wchar_p(os.path.dirname(path.value)), True):
        unmeasured(f"SymInitialize failed ({ctypes.get_last_error()})")
    fta = ctypes.cast(dh.SymFunctionTableAccess64, ctypes.c_void_p)
    gmb = ctypes.cast(dh.SymGetModuleBase64, ctypes.c_void_p)
    si = SYMBOL_INFO()

    def sym(pc):
        si.SizeOfStruct = 88
        si.MaxNameLen = 1000
        disp = ctypes.c_uint64(0)
        name = (si.Name.decode(errors="replace")
                if dh.SymFromAddr(hproc, pc, ctypes.byref(disp), ctypes.byref(si)) else f"?{pc:#x}")
        line = IMAGEHLP_LINE64()
        line.SizeOfStruct = ctypes.sizeof(line)
        d2 = wintypes.DWORD(0)
        loc = ""
        if dh.SymGetLineFromAddr64(hproc, pc, ctypes.byref(d2), ctypes.byref(line)):
            loc = f"  {line.FileName.decode(errors='replace')}:{line.LineNumber}"
        return f"{name}+{disp.value:#x}{loc}"

    any_thread = False
    for s in range(a.samples):
        tids = threads_of(a.pid)
        if not tids:
            break
        any_thread = True
        print(f"===== sample {s}")
        for tid in tids:
            hth = k32.OpenThread(THREAD_ALL, False, tid)
            if not hth:
                continue
            k32.SuspendThread(hth)
            ctx = CONTEXT()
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
            k32.CloseHandle(hth)
            print(f"--- tid {tid}")
            for pc in pcs:
                print("   ", sym(pc))
        time.sleep(a.interval)
    if not any_thread:
        unmeasured(f"no threads found for pid {a.pid}")


if __name__ == "__main__":
    main()
