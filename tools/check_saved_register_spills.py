#!/usr/bin/env python3
"""Find x64 functions in a Windows exe that store into the stack slots holding their own saved callee-saved registers.

MSVC 19.44 with /USEPROFILE compiled the 2026-11-25 kernel::heapFreeCoalesceBlock with seven pushes, no stack
allocation, and a spill `movl %esi, 0x20(%rsp)` into the slot of the pushed RDI, so every caller got RDI back as the
freed block's owner partition. This scans every function the PDB names: the
prologue (pushes, `sub rsp`, nonvolatile registers saved into the home area or the frame, XMM6-15 saves) gives the
saved-register slots relative to the post-prologue RSP, and any later instruction whose destination is one of them
is reported. Epilogues are skipped; code after one is judged again (it is entered with the full frame).

  python tools/check_saved_register_spills.py <exe>     exit 0 none, 1 found, 2 UNMEASURED

Needs the exe's .pdb beside it and llvm-objdump (AOM_LLVM_OBJDUMP, else Visual Studio's bundled LLVM, else the
Android NDK's). Windows only (DbgHelp).
"""
import bisect
import ctypes
import glob
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import local_paths  # noqa: E402

BASE = 0x10000000
IMAGE_BASE = 0x140000000
NONVOL = r"(?:rbx|rbp|rsi|rdi|r1[2-5])"
ARG = r"(?:rcx|rdx|r8|r9|ecx|edx|r8d|r9d|xmm[0-3])"
OFF = r"(-?0x[0-9a-f]+|-?\d+)?"
LINE = re.compile(r"^\s*([0-9a-f]+):\s+(\S+)\s*(.*)$")
DEST_RSP = re.compile(r"^" + OFF + r"\(%rsp\)$")
HOME_SAVE = re.compile(r"^%" + NONVOL + r", " + OFF + r"\(%r(?:sp|ax)\)$")
ARG_SPILL = re.compile(r"^%" + ARG + r", " + OFF + r"\(%r(?:sp|ax)\)$")
XMM_SAVE = re.compile(r"^%xmm(?:[6-9]|1[0-5]), " + OFF + r"\(%rsp\)$")
NOWRITE = ("cmp", "test", "prefetch", "bt", "push", "nop", "ucomis", "comis")


def objdump():
    cands = [os.environ.get("AOM_LLVM_OBJDUMP", "")]
    cands += glob.glob(r"C:\Program Files\Microsoft Visual Studio\*\*\VC\Tools\Llvm\x64\bin\llvm-objdump.exe")
    cands += glob.glob(os.path.join(local_paths.android_sdk(),
                                    r"ndk\*\toolchains\llvm\prebuilt\windows-x86_64\bin\llvm-objdump.exe"))
    return next((c for c in cands if c and os.path.isfile(c)), None)


def num(s):
    return int(s, 0) if s else 0


def functions(exe):
    import ctypes.wintypes as wt

    class SYMBOL_INFO(ctypes.Structure):
        _fields_ = [("SizeOfStruct", wt.ULONG), ("TypeIndex", wt.ULONG), ("Reserved", ctypes.c_uint64 * 2),
                    ("Index", wt.ULONG), ("Size", wt.ULONG), ("ModBase", ctypes.c_uint64), ("Flags", wt.ULONG),
                    ("Value", ctypes.c_uint64), ("Address", ctypes.c_uint64), ("Register", wt.ULONG),
                    ("Scope", wt.ULONG), ("Tag", wt.ULONG), ("NameLen", wt.ULONG), ("MaxNameLen", wt.ULONG),
                    ("Name", ctypes.c_char * 1)]

    dbg = ctypes.windll.dbghelp
    proc = wt.HANDLE(0x5151)
    dbg.SymSetOptions(0x00000002)  # SYMOPT_UNDNAME
    if not dbg.SymInitialize(proc, os.path.dirname(exe).encode(), False):
        return None
    dbg.SymLoadModuleEx.restype = ctypes.c_uint64
    if not dbg.SymLoadModuleEx(proc, None, exe.encode(), None, ctypes.c_uint64(BASE), 0, None, 0):
        return None
    out = []
    callback = ctypes.WINFUNCTYPE(wt.BOOL, ctypes.POINTER(SYMBOL_INFO), wt.ULONG, ctypes.c_void_p)

    def cb(p, size, ctx):
        s = p.contents
        if s.Tag == 5 and s.Size > 0:  # SymTagFunction
            name = ctypes.string_at(ctypes.addressof(s) + SYMBOL_INFO.Name.offset, s.NameLen)
            out.append((IMAGE_BASE + s.Address - BASE, s.Size, name.decode(errors="replace")))
        return True

    ok = dbg.SymEnumSymbols(proc, ctypes.c_uint64(BASE), b"*", callback(cb), None)
    dbg.SymCleanup(proc)
    return sorted(out) if ok else None


class Fn:
    def __init__(self, index):
        self.index = index
        self.state = "prologue"
        self.pushes = 0
        self.frame = 0
        self.homes = []  # entry-RSP offsets of nonvolatile registers saved in the home area
        self.slots = []  # (post-prologue offset, size) of every saved register

    def end_prologue(self):
        top = self.frame + 8 * self.pushes
        self.slots += [(self.frame + 8 * k, 8) for k in range(self.pushes)]
        self.slots += [(top + h, 8) for h in self.homes]
        self.state = "body" if self.slots else "skip"


def prologue_step(f, mnem, ops, line):
    """True while the instruction still belongs to the prologue."""
    early = f.pushes == 0 and f.frame == 0
    if mnem == "pushq":
        f.pushes += 1
        return True
    if mnem == "subq" and ops.startswith("$") and ops.endswith(", %rsp"):
        f.frame = int(ops.split(",")[0][1:], 0)
        return True
    if mnem == "movq" and ops.startswith("%rsp, %r"):
        return True
    m = HOME_SAVE.match(ops) if mnem == "movq" else None
    if m and early:
        f.homes.append(num(m.group(1)))
        return True
    if m and f.frame and "(%rsp)" in ops:
        f.slots.append((num(m.group(1)), 8))  # SAVE_NONVOL into the allocated frame
        return True
    if early and mnem in ("movq", "movl", "movss", "movsd") and ARG_SPILL.match(ops):
        return True
    m = XMM_SAVE.match(ops) if mnem in ("movaps", "movdqa", "movups", "movdqu") else None
    if m:
        f.slots.append((num(m.group(1)), 16))
        return True
    if mnem in ("movq", "leaq") and ops.endswith(", %rbp") and "%rsp" in ops:
        return True
    if mnem == "movl" and ops.startswith("$") and ops.endswith(", %eax"):
        return True  # the __chkstk size
    if mnem == "callq" and "chkstk" in line:
        return True
    return False


def scan(exe, tool):
    fns = functions(exe)
    if not fns:
        print("UNMEASURED: no function symbols from the PDB of %s" % exe)
        return 2
    starts = [f[0] for f in fns]
    proc = subprocess.Popen([tool, "-d", "--no-show-raw-insn", "--section=.text", exe], stdout=subprocess.PIPE,
                            text=True, bufsize=1 << 20)
    found = checked = insns = 0
    cur = None
    for line in proc.stdout:
        m = LINE.match(line)
        if not m:
            continue
        insns += 1
        addr = int(m.group(1), 16)
        mnem = m.group(2)
        ops = m.group(3).split("#")[0].strip()
        i = bisect.bisect_right(starts, addr) - 1
        if i < 0 or addr >= fns[i][0] + fns[i][1]:
            cur = None
            continue
        if cur is None or cur.index != i:
            if addr != fns[i][0]:
                cur = None
                continue
            cur = Fn(i)
            checked += 1
        if cur.state == "prologue":
            if prologue_step(cur, mnem, ops, line):
                continue
            cur.end_prologue()
        if cur.state == "skip":
            continue
        if cur.state == "epilogue":
            if mnem.startswith(("ret", "jmp")):
                cur.state = "body"
            continue
        if ops.endswith(", %rsp"):
            if (mnem == "addq" and ops.startswith("$")) or (mnem == "leaq" and "(%rbp)" in ops):
                cur.state = "epilogue"
            else:
                cur.state = "skip"  # a dynamic RSP change: the offsets no longer hold
            continue
        if mnem == "popq":
            cur.state = "epilogue"
            continue
        if mnem.startswith(NOWRITE):
            continue
        dest = ops.rsplit(",", 1)[-1].strip() if ops else ""
        d = DEST_RSP.match(dest)
        if not d:
            continue
        off = num(d.group(1))
        if any(o <= off < o + n for o, n in cur.slots):
            found += 1
            print("%s+0x%x: %s %s   (pushes=%d frame=0x%x)" % (fns[i][2], addr - fns[i][0], mnem, ops, cur.pushes,
                                                               cur.frame))
    proc.wait()
    if insns == 0 or checked == 0:
        print("UNMEASURED: no instructions or no function starts from llvm-objdump")
        return 2
    print("%d function(s) scanned of %d named, %d instruction(s): %d store(s) into a saved-register slot" %
          (checked, len(fns), insns, found))
    return 1 if found else 0


def main():
    if len(sys.argv) != 2 or not os.path.isfile(sys.argv[1]):
        print("UNMEASURED: usage: check_saved_register_spills.py <exe>")
        return 2
    if os.name != "nt":
        print("UNMEASURED: needs Windows (DbgHelp)")
        return 2
    tool = objdump()
    if not tool:
        print("UNMEASURED: no llvm-objdump (set AOM_LLVM_OBJDUMP)")
        return 2
    return scan(os.path.abspath(sys.argv[1]), tool)


if __name__ == "__main__":
    sys.exit(main())
