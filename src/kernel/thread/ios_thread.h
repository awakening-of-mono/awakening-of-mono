#pragma once

#include "../kernel_decls.h"
#include "thread_id_map.h"
#include "ios_thread_record_struct.h"

namespace kernel {
// Exact port of iosAddIntcHandler (PREVIEW KERNEL 0x400009A0)
// UPGRADED: mods -- iosAddIntcHandler is hookable
inline void iosAddIntcHandler(int32_t intc, std::uint32_t handler) {
    AOM_MOD_HOOK(iosAddIntcHandler, intc, handler);
    IntcHandlerEntry* entry = nullptr;
    for (std::uint32_t i = 0; i < 11u; ++i) {  // 400009c0..dc
        if (::intcHandlerTable()[i].intc == intc) {
            entry = ::intcHandlerTable() + i;
            break;
        }
    }
    if (entry == nullptr) {
        iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::kernel::strIntcNotFound)));  // 400009f4 j
        return;
    }
    if (entry->handler != 0) {                                                                       // 40000a08/0c
        iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::kernel::strIntcAlreadyRegistered)));  // 40000a20 j
        return;
    }
    entry->handler = static_cast<std::int32_t>(handler);  // 40000a28
    getThreadSystem().AddIntcHandler(entry->cause,
                                     eeResolveIntcHandler(handler));  // 40000a38 AddIntcHandler
}

// Exact port of iosCallBackThreadMgr (PREVIEW KERNEL 0x40006A58)
// UPGRADED: mods -- iosCallBackThreadMgr is hookable
// Posts a kind-1 request (fn, arg) to the thread manager and wakes it; the manager runs fn(arg)
// through eeCallPs2Function and signals the semaphore taken here. fn is a PS2 code address.
inline void iosCallBackThreadMgr(std::uint32_t fn, int32_t arg) {
    AOM_MOD_HOOK(iosCallBackThreadMgr, fn, arg);
    auto cell = [](std::uint32_t addr) { return reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(addr)); };
    ThreadSystem& ts = getThreadSystem();
    ts.WaitSema(*cell(cell::kernel::threadMgrSema));                     // 40006a74 WaitSema
    *cell(cell::kernel::threadMgrRequestKind) = 1;                              // 40006a90
    *cell(cell::kernel::threadMgrCallbackFn) = static_cast<std::int32_t>(fn);  // 40006a94
    *cell(cell::kernel::threadMgrCallbackArg) = arg;                            // 40006a98
    ts.WakeupThread(
        ps2mem::ps2ptr<const IosThreadRecord>(static_cast<std::uint32_t>(*cell(cell::kernel::threadMgrRecord)))
            ->eeThreadId);  // 40006a9c/a4, 40006ab0 j
}

// Exact port of iosChangeThreadPriority (PREVIEW KERNEL 0x40006958)
// UPGRADED: mods -- iosChangeThreadPriority is hookable
// Stores the priority in the RECORD (0 = the calling thread) and nothing else: it does not call
// the EE ChangeThreadPriority, so the scheduling priority is unchanged.
inline void iosChangeThreadPriority(int32_t record, int32_t priority) {
    AOM_MOD_HOOK(iosChangeThreadPriority, record, priority);
    std::uint32_t rec = static_cast<std::uint32_t>(record);
    if (rec == 0) {  // 40006968 bne a0,zero
        rec = static_cast<std::uint32_t>(
            ::threadIdToRecord()[static_cast<std::uint32_t>(getThreadSystem().GetThreadId())]);  // 40006970..84
    }
    ps2mem::ps2ptr<IosThreadRecord>(rec)->priority = priority;  // 40006988 sw s1,20(a0)
}

// Exact port of iosCreateIdleThread (PREVIEW KERNEL 0x40000800)
// UPGRADED: mods -- iosCreateIdleThread is hookable
inline void iosCreateIdleThread() {
    AOM_MOD_HOOK(iosCreateIdleThread);
    iosCreateMsgQueue(static_cast<int32_t>(cell::kernel::idleThreadMsgQueue), 0, 0);  // 40000814
}

// Exact port of iosCreateThread (PREVIEW KERNEL 0x40006300)
// UPGRADED: mods -- iosCreateThread is hookable
inline int32_t iosCreateThread(std::uint32_t entry, std::uint32_t stack, int32_t stackSize, int32_t priority) {
    AOM_MOD_HOOK(iosCreateThread, entry, stack, stackSize, priority);
    auto cell = [](std::uint32_t addr) { return reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(addr)); };
    const std::uint32_t rec = static_cast<std::uint32_t>(*cell(cell::kernel::threadFreeList));  // 40006344
    if (rec == 0) {                                                            // 40006348
        iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::kernel::strCreateThreadFailed)));  // 4000647c
        return 0;                                                              // 4000648c
    }
    const std::int32_t next = reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->next;  // 40006350
    *cell(cell::kernel::threadFreeList) = next;                     // 40006358 (delay slot)
    if (next != 0)
        reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(next)))->prev =
            0;                                                                       // 4000635c
    reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->prev = 0;  // 40006360
    const std::int32_t used = *cell(cell::kernel::threadUsedList);             // 4000636c
    reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->next = used;  // 40006370
    if (used != 0)
        reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(used)))->prev =
            static_cast<std::int32_t>(rec);
    *cell(cell::kernel::threadUsedList) = static_cast<std::int32_t>(rec);  // 40006380
    reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->flags &= ~1;  // 40006384..90

    std::int32_t serial = *cell(cell::kernel::threadSerial) + 1;  // 400063a0/a4
    *cell(cell::kernel::threadSerial) = serial;                   // 400063ac (delay slot)
    if (serial == 0) {                             // 400063a8 bne
        serial += 1;                               // 400063b0 v1+2
        *cell(cell::kernel::threadSerial) = serial;               // 400063b4
    }
    reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->serial = serial;  // 400063c4

    const std::uint32_t block =
        static_cast<std::uint32_t>(reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->threadParam);
    *cell(block + 4u) = static_cast<std::int32_t>(entry);  // 400063cc
    *cell(block + 8u) = static_cast<std::int32_t>(stack);  // 400063e4
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(stack)),
                ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::kernel::strThreadSp)),
                16);  // 400063ec..408 "<THREAD_SP>"
    std::memcpy(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(stack + static_cast<std::uint32_t>(stackSize) - 16u)),
        ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::kernel::strThreadSpEnd)),
        16);                                // 40006410..42c
    *cell(block + 0x0Cu) = stackSize - 16;  // 40006434
    reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->priority = priority;  // 40006440
    *cell(block + 0x14u) = priority;        // 40006448

    const std::int32_t id = getThreadSystem().CreateThread(eeResolveThreadEntry(entry), stackSize - 16,
                                                           priority);  // 4000644c CreateThread(block)
    reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->eeThreadId = id;  // 40006458
    ::threadIdToRecord()[static_cast<std::uint32_t>(id)] = static_cast<std::int32_t>(rec);
    return static_cast<std::int32_t>(rec);  // 40006464 / 4000648c
}

// Exact port of iosCreateThreadS (PREVIEW KERNEL 0x400067B0)
// iosCreateThread on a stack from iosMallocAlign(partition, size, 16), marked in flags bit 0 so
// the thread manager frees it. a1 is never read (overwritten at 0x400067C4), and t1, the attr
// word, is forwarded into iosCreateThread's unread t0, so neither is a parameter.
// UPGRADED: mods -- iosCreateThreadS is hookable
inline int32_t iosCreateThreadS(std::uint32_t entry, int32_t partition, int32_t stackSize, int32_t priority) {
    AOM_MOD_HOOK(iosCreateThreadS, entry, partition, stackSize, priority);
    void* const stack = iosMallocAlign(partition, static_cast<size_t>(stackSize), 16);  // 400067e4
    if (stack == nullptr) {                                                             // 40006804
        iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::kernel::strCreateThreadSNoStack)));  // 40006810
        return 0;
    }
    const std::int32_t rec = iosCreateThread(entry, static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(stack)),
                                             stackSize, priority);  // 40006820
    if (rec == 0) {                                                 // 4000682c
        iosFree(stack);                                             // 40006848
        return 0;
    }
    ::kernel::ps2mem::ps2ptr<IosThreadRecord>(static_cast<std::uint32_t>(rec))->flags |= 1;  // 40006834..40
    return rec;
}

// Exact port of iosDeleteThread (PREVIEW KERNEL 0x400069E0)
// UPGRADED: mods -- iosDeleteThread is hookable
// Posts a kind-0 (reap) request for the RECORD (0 = the calling thread) to the thread manager
// and wakes it. The manager reaps the record and signals the semaphore taken here.
inline void iosDeleteThread(int32_t record) {
    AOM_MOD_HOOK(iosDeleteThread, record);
    auto cell = [](std::uint32_t addr) { return reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(addr)); };
    ThreadSystem& ts = getThreadSystem();
    ts.WaitSema(*cell(cell::kernel::threadMgrSema));  // 400069fc WaitSema
    std::int32_t rec = record;
    if (rec == 0) {                                                                    // 40006a08 bne s0,zero
        rec = ::threadIdToRecord()[static_cast<std::uint32_t>(ts.GetThreadId())];   // 40006a10..20
    }
    *cell(cell::kernel::threadMgrDeleteRecord) = rec;  // 40006a30
    *cell(cell::kernel::threadMgrRequestKind) = 0;    // 40006a34
    ts.WakeupThread(
        ps2mem::ps2ptr<const IosThreadRecord>(static_cast<std::uint32_t>(*cell(cell::kernel::threadMgrRecord)))
            ->eeThreadId);  // 40006a38/40, 40006a4c j
}

// Exact port of iosGetThread (PREVIEW KERNEL 0x40006778)
// UPGRADED: mods -- iosGetThread is hookable
// Returns the calling thread's RECORD, not its id: 0 on a thread iosCreateThread did not make.
inline int32_t iosGetThread() {
    AOM_MOD_HOOK(iosGetThread);
    return ::threadIdToRecord()[static_cast<std::uint32_t>(getThreadSystem().GetThreadId())];  // 40006784..9c
}

// Exact port of iosGetThreadPriority (PREVIEW KERNEL 0x400069A0)
// UPGRADED: mods -- iosGetThreadPriority is hookable
inline int32_t iosGetThreadPriority(int32_t thread) {
    AOM_MOD_HOOK(iosGetThreadPriority, thread);
    int32_t record = thread;                                 // 400069a8 (a0)
    if (record == 0) {                                       // 400069a8 bne a0,zero
        const int32_t id = getThreadSystem().GetThreadId();  // 400069b0 jal GetThreadId
        record = ::threadIdToRecord()[static_cast<std::uint32_t>(id)];  // 400069bc/c0/c4
    }
    *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(  // 400069d4 sw zero,20(a0)
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(record)) + 0x14)) = 0;
    return 0;  // 400069cc daddu v0,zero,zero
}

// Exact port of threadManagerThread (PREVIEW KERNEL 0x400064B8), unnamed FUN_400064b8
// Name invented: not in the binary
// UPGRADED: mods -- threadManagerThread is hookable
inline void threadManagerThread() {
    AOM_MOD_HOOK(threadManagerThread);
    auto cell = [](std::uint32_t addr) { return reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(addr)); };
    ThreadSystem& ts = getThreadSystem();
    *cell(cell::kernel::threadMgrSema) = iosCreateSema(1, 1);  // 40006508 / 40006514
    for (;;) {
        ts.SleepThread();                                                               // 40006518 SleepThread
        const std::int32_t kind = *cell(cell::kernel::threadMgrRequestKind);                                   // 40006524
        if (kind == 0) {                                                                // 40006528 beql
            const std::uint32_t rec = static_cast<std::uint32_t>(*cell(cell::kernel::threadMgrDeleteRecord));   // 40006540
            const std::uint32_t hook = static_cast<std::uint32_t>(
                reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->reapHook);  // 40006544
            if (hook != 0) {                                                            // 40006548
                eeCallPs2Function(hook, static_cast<std::int32_t>(rec));                // 40006550 jalr
            }
            const std::int32_t tid =
                reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->eeThreadId;  // 4000655c
            const std::int32_t prev =
                reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->prev;  // 4000656c
            const std::int32_t next =
                reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->next;  // 40006564
            if (static_cast<std::int32_t>(rec) == *cell(cell::kernel::threadUsedList))
                *cell(cell::kernel::threadUsedList) = next;
            if (prev != 0)
                reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(prev)))
                    ->next = next;  // 40006574
            if (next != 0)
                reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(next)))
                    ->prev = prev;                                                           // 4000657c
            reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->prev = 0;  // 40006584
            const std::int32_t freeHead = *cell(cell::kernel::threadFreeList);            // 4000658c
            reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->next = freeHead;  // 40006590
            if (freeHead != 0) {                                         // 40006598 bnel
                reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(freeHead)))
                    ->prev = static_cast<std::int32_t>(rec);
            }
            *cell(cell::kernel::threadFreeList) = static_cast<std::int32_t>(rec);  // 400065a0
            ts.TerminateThread(tid);                              // 400065a4
            ts.DeleteThread(tid);                                 // 400065ac
            // 400065b4 LoaderSysDeleteExternalThreadList(tid): the EE loader's debug thread list;
            // the host has no EE loader (rule 4(b)).
            if ((reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->flags & 1) !=
                0) {  // 400065bc..c4
                const std::uint32_t block = static_cast<std::uint32_t>(
                    reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->threadParam);
                iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(*cell(block + 8u))));  // 400065cc..d4
            }
            reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(rec))->serial = 0;  // 400065e4
            ::threadIdToRecord()[static_cast<std::uint32_t>(tid)] = 0;   // 400065dc..f0
        } else if (kind == 1) {                                             // 40006530
            eeCallPs2Function(static_cast<std::uint32_t>(*cell(cell::kernel::threadMgrCallbackFn)),
                              *cell(cell::kernel::threadMgrCallbackArg));  // 400065f8 jalr
        } else {
            iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::kernel::strThreadMgrOpError)));  // 40006608
        }
        ts.SignalSema(*cell(cell::kernel::threadMgrSema));  // 40006610 SignalSema
    }
}

// Exact port of iosInitThreadSystem (PREVIEW KERNEL 0x40006620)
// UPGRADED: mods -- iosInitThreadSystem is hookable
// Clears the EE id -> record map and the 32 records, links each record to its ThreadParam block,
// threads every record onto the free list, then creates and starts the thread manager (prio 2).
inline void iosInitThreadSystem() {
    AOM_MOD_HOOK(iosInitThreadSystem);
    auto cell = [](std::uint32_t addr) { return reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(addr)); };
    constexpr std::uint32_t kMap = cell::kernel::threadIdToRecord, kRecords = cell::kernel::threadRecords, kParams = cell::kernel::threadParamBlocks;
    std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(kMap)), 0, 0x400);  // 40006648
    std::memset(reinterpret_cast<void*>(static_cast<std::uintptr_t>(kRecords)), 0, 0x580);  // 4000665c
    for (std::int32_t i = 31; i >= 0; --i) {                                                // 40006678..90
        reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(kRecords))[i].threadParam =
            static_cast<std::int32_t>(kParams + static_cast<std::uint32_t>(i) * 48u);
    }
    *cell(cell::kernel::threadFreeList) = static_cast<std::int32_t>(kRecords);  // 400066a0
    *cell(cell::kernel::threadUsedList) = 0;                                    // 400066a4
    for (std::int32_t i = 30; i >= 0; --i) {                   // 400066b8..d0
        reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(kRecords))[i].next = static_cast<std::int32_t>(
            kRecords + static_cast<std::uint32_t>(i + 1) * static_cast<std::uint32_t>(sizeof(IosThreadRecord)));
    }
    reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(kRecords))[31].next = 0;  // 400066dc
    reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(kRecords))->prev = 0;     // 400066e4
    for (std::int32_t i = 1; i <= 31; ++i) {  // 400066f0..708
        reinterpret_cast<IosThreadRecord*>(static_cast<std::uintptr_t>(kRecords))[i].prev =
            static_cast<std::int32_t>(kRecords + static_cast<std::uint32_t>(i - 1) * 44u);
    }
    std::int32_t rec =
        iosCreateThread(::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::threadManagerThread),
                        cell::kernel::threadMgrStack, 0x2000, 2);  // 40006724
    *cell(cell::kernel::threadMgrRecord) = rec;                     // 40006738 (delay slot)
    if (rec == 0) {                               // 40006734
        rec = ::threadIdToRecord()[static_cast<std::uint32_t>(getThreadSystem().GetThreadId())];
    }
    getThreadSystem().StartThread(ps2mem::ps2ptr<const IosThreadRecord>(static_cast<std::uint32_t>(rec))->eeThreadId,
                                  0);  // 40006754 / 4000676c j
}

// Exact port of iosSleepThread (PREVIEW KERNEL 0x400068C8)
// UPGRADED: mods -- iosSleepThread is hookable
inline int32_t iosSleepThread() {
    AOM_MOD_HOOK(iosSleepThread);
    return getThreadSystem().SleepThread();  // 400068d4 j SleepThread
}

// Exact port of iosStartThread (PREVIEW KERNEL 0x40006878)
// UPGRADED: mods -- iosStartThread is hookable
// Takes a thread RECORD (0 = the calling thread) and forwards a1 to StartThread as the entry's
// argument. The tail `j StartThread` passes its v0 through; no caller reads it.
inline void iosStartThread(int32_t record, int32_t arg) {
    AOM_MOD_HOOK(iosStartThread, record, arg);
    ThreadSystem& ts = getThreadSystem();
    std::uint32_t rec = static_cast<std::uint32_t>(record);
    if (rec == 0) {  // 40006888 bne a0,zero
        rec = static_cast<std::uint32_t>(
            ::threadIdToRecord()[static_cast<std::uint32_t>(ts.GetThreadId())]);  // 40006890..a4
    }
    ts.StartThread(ps2mem::ps2ptr<const IosThreadRecord>(rec)->eeThreadId, arg);  // 400068b0 / 400068bc j
}

// Exact port of iosWaitIdleThread (PREVIEW KERNEL 0x400007D8)
// UPGRADED: mods -- iosWaitIdleThread is hookable
// A blocking send on the idle thread's buf-0 queue 0x4003ECB0 (sect-11 +0x8070): it sleeps until
// the lowest-priority thread's receive releases it, i.e. until every other thread has blocked.
// The receive is ThreadSystem::idle's (ee_thread_backend.h).
inline int32_t iosWaitIdleThread() {
    AOM_MOD_HOOK(iosWaitIdleThread);
    return iosSendMsg(static_cast<int32_t>(cell::kernel::idleThreadMsgQueue), nullptr, 1);  // 400007f4 j iosSendMsg
}

// Exact port of iosWakeupThread (PREVIEW KERNEL 0x400068E0)
// UPGRADED: mods -- iosWakeupThread is hookable
// Takes a thread RECORD; 0 means the calling thread. A record of 0 on a thread with no record
// reads EE id 0 from page 0, which WakeupThread rejects, so the call recovers.
inline void iosWakeupThread(int32_t record) {
    AOM_MOD_HOOK(iosWakeupThread, record);
    ThreadSystem& ts = getThreadSystem();
    std::uint32_t rec = static_cast<std::uint32_t>(record);
    if (rec == 0) {  // 400068e8 bne a0,zero
        rec = static_cast<std::uint32_t>(
            ::threadIdToRecord()[static_cast<std::uint32_t>(ts.GetThreadId())]);  // 400068f0..40006904
    }
    if (ts.WakeupThread(ps2mem::ps2ptr<const IosThreadRecord>(rec)->eeThreadId) < 0) {  // 40006908/0c, 14
        iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::kernel::strWakeupThreadError)));  // 40006924 j
    }
}

// Exact port of iosiWakeupThread (PREVIEW KERNEL 0x40006940)
// UPGRADED: mods -- iosiWakeupThread is hookable
// The argument is a thread RECORD (0x40006948 `lw a0,4(a0)`), and the tail `j` carries an
// R_MIPS_26 reloc named 'iWakeupThread' (EE kernel, sect 65521): the seam's interrupt-context wake.
inline int32_t iosiWakeupThread(int32_t record) {
    AOM_MOD_HOOK(iosiWakeupThread, record);
    return getThreadSystem().iWakeupThread(*::kernel::ps2mem::ps2ptr<const int32_t>(
        static_cast<std::uint32_t>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(record)) + 4u)));
}

}  // namespace kernel
