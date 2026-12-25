"""A long tool run in the background: one or more command lines, one after another, their output into a log file that
is read as it grows. No bpy here (tested without Blender); the add-on polls a Job from a modal timer (jobrun.py).

A tool reports what it is doing with lines `step: <text>` (the step shown) and `progress: <done>/<total>`; any other
line is shown as the latest output.
"""
import os
import subprocess
import time

from . import runner

RUNNING, DONE, FAILED, CANCELLED = "running", "done", "failed", "cancelled"


class Job:
    def __init__(self, title, steps, log_path):
        """steps: [(name, command line)], run in order; a step that exits non-zero ends the job."""
        self.title, self.steps, self.log_path = title, list(steps), log_path
        self.index, self.proc, self.state, self.rc = -1, None, RUNNING, None
        self.step_text, self.last_line, self.done_n, self.total_n = "", "", 0, 0
        self.lines, self._pos, self.cancel_requested = [], 0, False
        self.started = time.time()
        self.message = ""
        open(log_path, "w", encoding="utf-8").close()

    # ---------------------------------------------------------------- running
    def start(self):
        self._next()
        return self

    def _next(self):
        self.index += 1
        if self.index >= len(self.steps):
            self.state = DONE
            return
        name, cmd = self.steps[self.index]
        self.step_text, self.done_n, self.total_n = name, 0, 0
        with open(self.log_path, "a", encoding="utf-8") as f:
            f.write("== %s\n" % name)
        log = open(self.log_path, "a", encoding="utf-8")
        env = dict(os.environ, PYTHONIOENCODING="utf-8", PYTHONUNBUFFERED="1")
        try:
            self.proc = subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT, env=env, stdin=subprocess.DEVNULL,
                                         creationflags=runner.NO_WINDOW)
        except OSError as e:
            log.write("could not start: %s\n" % e)
            log.close()
            self.state, self.message = FAILED, "%s: could not start (%s)" % (name, e)
            return
        log.close()

    def poll(self):
        """Reads the new output and moves on when a step ends. -> the state."""
        self._read()
        if self.state != RUNNING:
            return self.state
        if self.cancel_requested:
            self._kill()
            self._read()
            self.state, self.message = CANCELLED, "cancelled during: %s" % self.step_text
            return self.state
        if self.proc is None or self.proc.poll() is None:
            return self.state
        self.rc = self.proc.returncode
        self._read()
        if self.rc != 0:
            self.state = FAILED
            self.message = "%s failed (exit %s): %s" % (self.steps[self.index][0], self.rc, self.last_line)
            return self.state
        self._next()
        return self.state

    def cancel(self):
        self.cancel_requested = True

    def _kill(self):
        p = self.proc
        if p is None or p.poll() is not None:
            return
        p.terminate()
        try:
            p.wait(5)
        except subprocess.TimeoutExpired:
            p.kill()
            p.wait(5)

    def wait(self, timeout=None, tick=0.1):
        """Polls until the job ends (a background run with no event loop). -> the state."""
        end = None if timeout is None else time.time() + timeout
        while self.poll() == RUNNING:
            if end is not None and time.time() > end:
                self.cancel()
            time.sleep(tick)
        return self.state

    # ---------------------------------------------------------------- what it says
    def _read(self):
        try:
            with open(self.log_path, "rb") as f:
                f.seek(self._pos)
                data = f.read()
        except OSError:
            return
        nl = data.rfind(b"\n")
        if nl < 0:
            return
        self._pos += nl + 1
        for raw in data[:nl].decode("utf-8", "replace").replace("\r", "\n").split("\n"):
            line = raw.strip()
            if not line:
                continue
            self.lines.append(line)
            if line.startswith("step: "):
                self.step_text = line[6:]
            elif line.startswith("progress: "):
                try:
                    a, b = line[10:].split("/")
                    self.done_n, self.total_n = int(a), int(b)
                except ValueError:
                    pass
            elif not line.startswith("== "):
                self.last_line = line
        del self.lines[:-200]

    def fraction(self):
        """0..1: the steps done, the current one by its progress lines."""
        n = max(1, len(self.steps))
        if self.state == DONE:
            return 1.0
        inner = (self.done_n / self.total_n) if self.total_n else 0.0
        return min(1.0, (max(0, self.index) + inner) / n)

    def status(self):
        """One line for the status bar: the step, its count and the latest output."""
        s = self.step_text or self.title
        if self.total_n:
            s += " %d/%d" % (self.done_n, self.total_n)
        if self.last_line and self.state == RUNNING:
            s += ": " + self.last_line[:80]
        return s

    def tail(self, n=8):
        return [ln for ln in self.lines if not ln.startswith(("step: ", "progress: "))][-n:]

    def log_text(self):
        try:
            with open(self.log_path, encoding="utf-8", errors="replace") as f:
                return f.read()
        except OSError:
            return ""

    def elapsed(self):
        return time.time() - self.started
