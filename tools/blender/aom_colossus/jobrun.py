"""Long tool runs without freezing Blender: a modal timer polls a background Job (core/jobs.py), shows its step in the
sidebar's Progress panel, the status bar and the cursor's progress, and has a Cancel button. One job at a time.

An operator that runs a job subclasses JobOperator and defines job(context) -> Job (raises RuntimeError on a setup
problem) and done(context, job) -> the success message (main thread, after the tools ran; raises on a failure).
"""
import os
import tempfile
import time

import bpy

from .core import jobs

CURRENT = None  # the running Job, with .done_fn and .op_label
LAST = None     # dict(title, ok, message, log) of the job that ended last, until dismissed
LOG_TEXT = "aom_colossus log"


def log_path(name):
    return os.path.join(tempfile.gettempdir(), "aom_colossus_%s.log" % name)


def busy():
    return CURRENT is not None and CURRENT.state == jobs.RUNNING


def _redraw(context):
    wm = context.window_manager if context else bpy.context.window_manager
    for win in wm.windows:
        for area in win.screen.areas:
            if area.type in ("VIEW_3D", "PREFERENCES", "STATUSBAR"):
                area.tag_redraw()


def _status(context, text):
    try:
        ws = context.workspace
        if ws is not None:
            ws.status_text_set(text)
    except (AttributeError, RuntimeError):
        pass


def set_note(message, ok=True, title="Preview ledges"):
    """A result without a job (a background thread's), shown in the Progress panel like a job's."""
    global LAST
    LAST = dict(title=title, ok=ok, cancelled=False, message=message, log="", seconds=0.0)


def write_log_text(job, extra=""):
    """The whole log into a text block (Text Editor, aom_colossus log)."""
    txt = bpy.data.texts.get(LOG_TEXT) or bpy.data.texts.new(LOG_TEXT)
    txt.clear()
    txt.write("%s\n%s\n\n%s%s" % (job.title, "=" * len(job.title), job.log_text(), extra))
    return txt


def tick(context):
    """One poll of the running job: progress shown; at its end the operator's done() runs and the result is kept.
    -> True while it runs."""
    global CURRENT, LAST
    job = CURRENT
    if job is None:
        return False
    state = job.poll()
    wm = context.window_manager
    if state == jobs.RUNNING:
        try:
            wm.progress_update(int(job.fraction() * 100))
        except (AttributeError, RuntimeError):
            pass
        _status(context, "%s: %s  (Esc or Cancel in the sidebar's Progress panel stops it)" % (job.title,
                                                                                              job.status()))
        _redraw(context)
        return True
    CURRENT = None
    try:
        wm.progress_end()
    except (AttributeError, RuntimeError):
        pass
    _status(context, None)
    ok, msg = state == jobs.DONE, job.message
    if ok:
        try:
            msg = job.done_fn(context, job) or "%s: done" % job.title
        except Exception as e:  # noqa: BLE001 - the result must reach the user whatever went wrong
            ok, msg = False, "%s: %s" % (job.title, e)
    elif state == jobs.CANCELLED:
        msg = "%s: %s" % (job.title, job.message)
    else:
        msg = "%s: %s" % (job.title, job.message)
    write_log_text(job, "" if ok else "\n%s\n" % msg)
    LAST = dict(title=job.title, ok=ok, cancelled=state == jobs.CANCELLED, message=msg, log=job.log_path,
                seconds=job.elapsed())
    _redraw(context)
    return False


def start(context, job, done_fn):
    global CURRENT, LAST
    if busy():
        raise RuntimeError("%s is still running: wait for it or cancel it (sidebar, Colossus, Progress)" %
                           CURRENT.title)
    job.done_fn = done_fn
    CURRENT, LAST = job, None
    job.start()
    try:
        context.window_manager.progress_begin(0, 100)
    except (AttributeError, RuntimeError):
        pass
    return job


def _detached_tick():
    return 0.2 if tick(bpy.context) else None


def start_detached(context, job, done_fn):
    """A job no operator waits on (the setup window's install): polled by an app timer, shown in the Progress
    panel like any other."""
    start(context, job, done_fn)
    if bpy.app.background:
        while tick(context):
            time.sleep(0.1)
    else:
        bpy.app.timers.register(_detached_tick, first_interval=0.2)
    return job


class JobOperator:
    """Mixin: execute starts the job and a modal timer polls it. In a background run (no event loop) it waits."""
    _timer = None

    def job(self, context):
        raise NotImplementedError

    def done(self, context, job):
        return ""

    def execute(self, context):
        try:
            job = self.job(context)
            start(context, job, self.done)
        except (RuntimeError, OSError, ValueError) as e:
            self.report({"ERROR"}, str(e))
            return {"CANCELLED"}
        if bpy.app.background or context.window is None:
            while tick(context):
                time.sleep(0.1)
            return self._result()
        wm = context.window_manager
        self._timer = wm.event_timer_add(0.2, window=context.window)
        wm.modal_handler_add(self)
        self.report({"INFO"}, "%s: started (progress in the sidebar's Colossus tab)" % job.title)
        return {"RUNNING_MODAL"}

    def modal(self, context, event):
        if event.type == "ESC" and CURRENT is not None:
            CURRENT.cancel()
        if event.type != "TIMER":
            return {"PASS_THROUGH"}
        if tick(context):
            return {"PASS_THROUGH"}
        context.window_manager.event_timer_remove(self._timer)
        return self._result()

    def _result(self):
        r = LAST or {}
        if r.get("ok"):
            self.report({"INFO"}, r["message"])
            return {"FINISHED"}
        self.report({"WARNING"} if r.get("cancelled") else {"ERROR"},
                    "%s (the whole log: Text Editor, %s)" % (r.get("message", "failed"), LOG_TEXT))
        return {"CANCELLED"}


class AOM_OT_job_cancel(bpy.types.Operator):
    """Stop the running tool (its process is ended; nothing half-written is kept)"""
    bl_idname = "aom.job_cancel"
    bl_label = "Cancel"

    def execute(self, context):
        if CURRENT is not None:
            CURRENT.cancel()
        return {"FINISHED"}


class AOM_OT_job_dismiss(bpy.types.Operator):
    """Hide the last result"""
    bl_idname = "aom.job_dismiss"
    bl_label = "Dismiss"

    def execute(self, context):
        global LAST
        LAST = None
        _redraw(context)
        return {"FINISHED"}


class AOM_OT_job_log(bpy.types.Operator):
    """Show the last tool run's whole log in a Text Editor window"""
    bl_idname = "aom.job_log"
    bl_label = "Show the log"

    def execute(self, context):
        txt = bpy.data.texts.get(LOG_TEXT)
        if txt is None:
            self.report({"WARNING"}, "No log yet")
            return {"CANCELLED"}
        before = set(context.window_manager.windows[:])
        bpy.ops.wm.window_new()
        new = [w for w in context.window_manager.windows if w not in before]
        if new:
            area = new[0].screen.areas[0]
            area.type = "TEXT_EDITOR"
            area.spaces.active.text = txt
        return {"FINISHED"}


def draw_job(layout):
    """The Progress box: the running job (step, bar, log tail, Cancel) or the last result (message, log, Dismiss).
    -> True when it drew anything."""
    job = CURRENT
    if job is not None:
        box = layout.box()
        box.label(text=job.title, icon="SORTTIME")
        try:
            box.progress(factor=job.fraction(), type="BAR", text=job.step_text or "starting ...")
        except (AttributeError, TypeError):
            box.label(text="%d%%  %s" % (job.fraction() * 100, job.step_text))
        if job.total_n:
            box.label(text="%d of %d" % (job.done_n, job.total_n))
        col = box.column(align=True)
        col.scale_y = 0.75
        for ln in job.tail(6):
            col.label(text=ln[:90])
        box.label(text="%.0f s" % job.elapsed())
        box.operator("aom.job_cancel", icon="CANCEL")
        return True
    r = LAST
    if r is None:
        return False
    box = layout.box()
    icon = "CHECKMARK" if r["ok"] else ("CANCEL" if r["cancelled"] else "ERROR")
    box.label(text="%s (%.0f s)" % (r["title"], r["seconds"]), icon=icon)
    col = box.column(align=True)
    words, line = r["message"].split(), ""
    for w in words:
        if line and len(line) + len(w) > 70:
            col.label(text=line)
            line = w
        else:
            line = (line + " " + w).strip()
    if line:
        col.label(text=line)
    row = box.row()
    row.operator("aom.job_log", icon="TEXT")
    row.operator("aom.job_dismiss", icon="X")
    return True


class AOM_PT_job(bpy.types.Panel):
    bl_label = "Progress"
    bl_space_type = "VIEW_3D"
    bl_region_type = "UI"
    bl_category = "Colossus"
    bl_order = 0

    @classmethod
    def poll(cls, context):
        return CURRENT is not None or LAST is not None

    def draw(self, context):
        draw_job(self.layout)


CLASSES = (AOM_OT_job_cancel, AOM_OT_job_dismiss, AOM_OT_job_log, AOM_PT_job)


def register():
    for c in CLASSES:
        bpy.utils.register_class(c)


def unregister():
    global CURRENT
    if CURRENT is not None:
        CURRENT.cancel()
        CURRENT.poll()
        CURRENT = None
    for c in reversed(CLASSES):
        bpy.utils.unregister_class(c)
