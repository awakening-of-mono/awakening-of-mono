#!/usr/bin/env python3
"""Find x64 functions in a Windows exe that store into the stack slots holding their own saved callee-saved registers.

MSVC 19.44 with /USEPROFILE compiled the 2026-11-25 kernel::heapFreeCoalesceBlock with seven pushes, no stack
allocation, and a spill `movl %esi, 0x20(%rsp)` into the slot of the pushed RDI, so every caller got RDI back as the
freed block's owner partition. This scans every function the PDB names: the
prologue (pushes, `sub rsp`, nonvolatile registers saved into the home area or the frame, XMM6-15 saves) gives the
saved-register slots relative to the post-prologue RSP, and any later instruction whose destination is one of them
is reported, through RSP or a frame pointer in RBP. Epilogues are skipped; code after one is judged again (it is
entered with the full frame). /USEPROFILE moves cold blocks out of their function, where the PDB names nothing: they
are found by the jumps that leave the function's body, and judged with that function's frame.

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
DEST = re.compile(r"^" + OFF + r"\(%(rsp|rbp)\)$")
FRAME_PTR = re.compile(r"^" + OFF + r"\(%(rsp|rax|r11)\), %rbp$")
TARGET = re.compile(r"^0x([0-9a-f]+)")
TABLE = re.compile(r"^0x([0-9a-f]+)\(%r\w+,%r\w+(?:,\d)?\), ")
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
        self.entry = {}  # registers that hold RSP, as entry-RSP offsets
        self.rbp = None  # RBP as an entry-RSP offset, then as a post-prologue one
        self.end = None  # start of the first jump table, data that follows the code
        self.left = False  # RBP no longer is the frame pointer
        self.jumps = []  # targets outside the function, taken with the full frame

    def end_prologue(self):
        top = self.frame + 8 * self.pushes
        self.slots += [(self.frame + 8 * k, 8) for k in range(self.pushes)]
        self.slots += [(top + h, 8) for h in self.homes]
        self.rbp = None if self.rbp is None else self.rbp + top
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
        f.entry[ops[6:]] = -f.frame - 8 * f.pushes
        f.rbp = f.entry.get("%rbp")
        return True
    m = FRAME_PTR.match(ops) if mnem == "leaq" else None
    if m:
        base = -f.frame - 8 * f.pushes if m.group(2) == "rsp" else f.entry.get("%" + m.group(2))
        f.rbp = None if base is None else base + num(m.group(1))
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


def bad_store(f, mnem, ops):
    """True if the instruction stores into a saved register's slot."""
    if mnem.startswith(NOWRITE):
        return False
    d = DEST.match(ops.rsplit(",", 1)[-1].strip()) if ops else None
    if not d or (d.group(2) == "rbp" and (f.rbp is None or f.left)):
        return False
    off = num(d.group(1)) + (f.rbp if d.group(2) == "rbp" else 0)
    return any(o <= off < o + n for o, n in f.slots)


def scan_cold(f, cold, cold_addrs, report):
    """Judges the unnamed code reached by the jumps of f. Returns the number of instructions read."""
    todo, done, read = list(f.jumps), set(), 0
    while todo:
        k = bisect.bisect_left(cold_addrs, todo.pop())
        while k < len(cold) and k not in done:
            done.add(k)
            addr, mnem, ops = cold[k]
            read += 1
            if mnem.startswith("j"):
                t = TARGET.match(ops)
                t = int(t.group(1), 16) if t else 0
                j = bisect.bisect_left(cold_addrs, t)
                if j < len(cold) and cold_addrs[j] == t:
                    todo.append(t)
            if mnem.startswith(("jmp", "ret", "int3", "ud2", "pop")) or ops.endswith(", %rsp"):
                break
            if bad_store(f, mnem, ops):
                report(f, addr, mnem, ops)
            k += 1
    return read


def scan(exe, tool):
    fns = functions(exe)
    if not fns:
        print("UNMEASURED: no function symbols from the PDB of %s" % exe)
        return 2
    starts = [f[0] for f in fns]
    proc = subprocess.Popen([tool, "-d", "--no-show-raw-insn", "--section=.text", exe], stdout=subprocess.PIPE,
                            text=True, bufsize=1 << 20)
    checked = insns = cold_read = 0
    found = []
    cur = None
    scanned = []
    cold = []  # code outside every named function

    def report(f, addr, mnem, ops):
        found.append(addr)
        print("%s+0x%x: %s %s   (pushes=%d frame=0x%x)" % (fns[f.index][2], addr - fns[f.index][0], mnem, ops,
                                                           f.pushes, f.frame))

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
            cold.append((addr, mnem, ops))
            continue
        if cur is None or cur.index != i:
            if addr != fns[i][0]:
                cur = None
                continue
            cur = Fn(i)
            checked += 1
            scanned.append(cur)
        if cur.end is not None and addr >= cur.end:
            continue
        m = TABLE.match(ops)
        if m and addr < IMAGE_BASE + int(m.group(1), 16) < fns[i][0] + fns[i][1]:
            cur.end = min(cur.end or 1 << 63, IMAGE_BASE + int(m.group(1), 16))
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
        if mnem.startswith("j"):
            t = TARGET.match(ops)
            t = int(t.group(1), 16) if t else 0
            if t and not fns[i][0] <= t < fns[i][0] + fns[i][1]:
                cur.jumps.append(t)
            continue
        if ops.endswith(", %rbp") and not mnem.startswith(NOWRITE):
            cur.left = True
        if bad_store(cur, mnem, ops):
            report(cur, addr, mnem, ops)
    proc.wait()
    cold_addrs = [c[0] for c in cold]
    named = set(starts)
    for f in scanned:
        f.jumps = [t for t in f.jumps if t not in named and cold_addrs and cold_addrs[0] <= t <= cold_addrs[-1]
                   and cold_addrs[min(bisect.bisect_left(cold_addrs, t), len(cold) - 1)] == t]
        if f.jumps and f.slots:
            cold_read += scan_cold(f, cold, cold_addrs, report)
    if insns == 0 or checked == 0:
        print("UNMEASURED: no instructions or no function starts from llvm-objdump")
        return 2
    print("%d function(s) scanned of %d named, %d instruction(s), %d of them in split-off cold code: %d store(s) into a "
          "saved-register slot" % (checked, len(fns), insns, cold_read, len(found)))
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
