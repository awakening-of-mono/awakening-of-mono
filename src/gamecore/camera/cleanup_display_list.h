#pragma once
#include "../demo/demo_camera_orient_work_struct.h"

namespace manager {
inline int32_t end_camera_lws_animation(int32_t slot);
}

// isysDeleteGroupAllObj tail call: argument is the object pointer cast to int32_t.
// This is intentional — PS2 arena is in low 4GB, so pointers stay 32-bit.

// Exact port of cleanupDisplayList (PREVIEW GAMECORE 0x401109d8), unnamed FUN_401109d8:
// Name invented: not in the binary
// UPGRADED: mods -- cleanupDisplayList is hookable
// Display list cleanup wrapper. Clears the status field at +0x34,
// releases the KERNEL handle at +0x2C if valid, then tail-calls
// the KERNEL display list free routine.
inline void cleanupDisplayList(uint64_t unused, void* ptr) {
    AOM_MOD_HOOK(cleanupDisplayList, unused, ptr);
    ::gamecore::DemoCameraOrientWork* const work = static_cast<::gamecore::DemoCameraOrientWork*>(ptr);
    work->demoWork = 0;

    int32_t handle = work->lwsSlot;
    if (handle >= 0) {
        // 401109FC `jal end_camera_lws_animation` with `daddu a0,v0,zero` in the delay slot --
        // a0 is the signed word just loaded from +0x2C, unconverted.
        ::manager::end_camera_lws_animation(handle);
        work->lwsSlot = -1;
    }

    // 40110A0C `daddu a0,s0,zero` (s0 = this function's a1) then 40110A1C
    // `j 0x40019338` [R_MIPS_26 'isysDeleteGroupAllObj'] -- a TAIL call, so the argument is
    // the object pointer, unchanged.
    ::kernel::isysDeleteGroupAllObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(ptr)));
}
