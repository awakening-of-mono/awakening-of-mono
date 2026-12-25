#pragma once
#include <cstdint>

namespace manager {

// Exact port of sheetServicerSchedulerTask (PREVIEW MANAGER 0x402D73B8), unnamed FUN_402d73b8
// Name invented: not in the binary
// UPGRADED: mods -- sheetServicerSchedulerTask is hookable
// The iScheduler task sheetRequestServicerThread's prologue registers (iosAddISchedulerTaskList, word 0); the
// KERNEL GP loop calls it once per iteration.  a0 is not read.  Unnamed in both symbol tables.
inline void sheetServicerSchedulerTask() {
    AOM_MOD_HOOK(sheetServicerSchedulerTask);
    sheetServicerExecCnt() = ::kernel::iosGetISchedulerExecCnt();  // 401273c8 jal / 401273d8 sw

    if (sheetServicerWakeRequest() != 0) {                      // 401273e0/e4
        sheetServicerWakeRequest() = 0;                         // 401273ec
        ::kernel::iosWakeupThread(sheetServicerThreadId());     // 401273f0, a0 in delay slot
    }

    if (reinterpret_cast<int32_t&>(sheetCurrentRequest()) != 0)
        return;  // 401273fc/40127400 bnel

    ::kernel::iosWaitSema(sheetMgrSema());  // 4012740c, a0 in delay slot

    int32_t picked = 0;
    for (int32_t idx = 0; idx < 5; ++idx) {  // 40127414..50
        int32_t* const slot = sheetReqQueues() + idx * 2;
        const int32_t head = slot[0];  // 40127420
        if (head == 0)
            continue;                                                                                  // 40127424 beql
        const int32_t next =
            ::kernel::ps2mem::ps2ptr<::manager::SheetRequest>(static_cast<uint32_t>(head))->next;  // 4012742c
        slot[0] = next;  // 40127434 (bne delay slot)
        if (next == 0)
            slot[1] = 0;  // 40127438
        picked = head;    // 4012743c/40 always taken
        break;
    }

    reinterpret_cast<int32_t&>(sheetCurrentRequest()) = picked;                   // 4012745c (beq delay slot)
    if (picked != 0) {                                                               // 40127458
        ::kernel::iosWakeupThread(sheetServicerThreadId());                       // 40127464, a0 in delay slot
    }
    ::kernel::iosSignalSema(sheetMgrSema());  // 4012747c j SignalSema
}

}  // namespace manager
