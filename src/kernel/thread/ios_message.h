#pragma once

#include "../kernel_decls.h"
#include "ios_thread_record_struct.h"
#include "ios_msg_queue_struct.h"

namespace kernel {
// Exact port of _isysRecvSubMsg (PREVIEW KERNEL 0x4001BB60)
// UPGRADED: mods -- _isysRecvSubMsg is hookable
inline int32_t _isysRecvSubMsg(void* queue, void* buf, int32_t size) {
    AOM_MOD_HOOK(_isysRecvSubMsg, queue, buf, size);
    int32_t* q = static_cast<int32_t*>(queue);
    const int32_t elemSize = q[0];  // 4001bb74
    if (elemSize != size)
        return 0;                  // 4001bb78 / 4001bb7c
    const int32_t readIdx = q[4];  // 4001bb80
    if (readIdx == q[3])
        return 0;                            // 4001bb84 / 4001bb88
    const int32_t off = readIdx * elemSize;  // 4001bb8c
    // 4001bb90: the base is a 32-bit PS2 pointer stored by `sw`, so it is widened out of the
    // low-4GB arena window exactly as every other 1:1 deref in this tree does.
    const uint8_t* base = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(q[1]));
    std::memcpy(buf, base + off, static_cast<size_t>(size));  // 4001bb98
    int32_t next = q[4] + 1;                                  // 4001bba0 / 4001bbac
    if (!(next < q[2]))
        next = 0;  // 4001bbb0 / 4001bbb4
    q[4] = next;   // 4001bbb8
    return 1;      // 4001bba8
}

// Exact port of _isysSendSubMsg (PREVIEW KERNEL 0x4001BBD0)
// UPGRADED: mods -- _isysSendSubMsg is hookable
inline int32_t _isysSendSubMsg(void* queue, const void* msg, int32_t size) {
    AOM_MOD_HOOK(_isysSendSubMsg, queue, msg, size);
    int32_t* q = static_cast<int32_t*>(queue);
    const int32_t elemSize = q[0];  // 4001bbe4
    if (elemSize != size)
        return 0;                   // 4001bbe8 / 4001bbec
    const int32_t writeIdx = q[3];  // 4001bbf0
    const int32_t capacity = q[2];  // 4001bbf8
    const int32_t readIdx = q[4];   // 4001bc00
    int32_t nextWrite = 0;          // 4001bbf4 daddu s1,zero,zero
    if (writeIdx + 1 < capacity)
        nextWrite = writeIdx + 1;             // 4001bbfc / bc04 / bc0c
    const int32_t off = writeIdx * elemSize;  // 4001bc08
    if (nextWrite == readIdx) {               // 4001bc10 -- the queue is FULL
        int32_t r = nextWrite + 1;            // 4001bc14
        if (!(r < capacity))
            r = 0;  // 4001bc18 / 4001bc1c
        q[4] = r;   // 4001bc20
    }
    // 4001bc24: the base is a 32-bit PS2 pointer stored by `sw`, widened out of the low-4GB
    // arena window -- the same reconstruction the recv half above uses.
    uint8_t* base = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(q[1]));
    std::memcpy(base + off, msg, static_cast<size_t>(size));  // 4001bc28
    q[3] = nextWrite;                                         // 4001bc30
    return 1;                                                 // 4001bc34
}

// Exact port of wrapResourceFree (PREVIEW KERNEL 0x40004B40), unnamed FUN_40004b40
// Name invented: not in the binary
// UPGRADED: mods -- wrapResourceFree is hookable
// The callback iosSendMsg / iosRecvMsg post through iosCallBackThreadMgr: it runs on the thread
// manager, so a record of 0 wakes the manager itself.
inline void wrapResourceFree(int32_t record) {
    AOM_MOD_HOOK(wrapResourceFree, record);
    iosWakeupThread(record);  // 40004b4c j (a0 unchanged)
}

// Exact port of freeLinkedList (PREVIEW KERNEL 0x40004B58), unnamed FUN_40004b58
// Name invented: not in the binary
// UPGRADED: mods -- freeLinkedList is hookable
// iosRecvMsg's callback for a deleted queue: wakes every sender on the chain, following each
// record's +0x28 link after its wake (0x40004B78).
inline void freeLinkedList(int32_t record) {
    AOM_MOD_HOOK(freeLinkedList, record);
    for (int32_t r = record; r != 0;  // 40004b64 beq s0,zero
         r = ::kernel::ps2mem::ps2ptr<const IosThreadRecord>(static_cast<std::uint32_t>(r))
                 ->sendWaitNext) {                        // 40004b78
        iosWakeupThread(r);                               // 40004b70
    }
}

// Exact port of iosRecvMsg (PREVIEW KERNEL 0x40004950)
// UPGRADED: mods -- iosRecvMsg is hookable
inline int32_t iosRecvMsg(int32_t queue, void* msg, int32_t flag) {
    AOM_MOD_HOOK(iosRecvMsg, queue, msg, flag);
    const uintptr_t q = static_cast<uintptr_t>(static_cast<uint32_t>(queue));
    int32_t& qBuf = reinterpret_cast<IosMsgQueue*>(q)->buffer;
    int32_t& qSize = reinterpret_cast<IosMsgQueue*>(q)->capacity;
    int32_t& qCount = reinterpret_cast<IosMsgQueue*>(q)->count;
    int32_t& qWindex = reinterpret_cast<IosMsgQueue*>(q)->writeIndex;
    int32_t& qRecvWait = reinterpret_cast<IosMsgQueue*>(q)->recvWait;
    int32_t& qSendWait = reinterpret_cast<IosMsgQueue*>(q)->sendWait;

    if (qRecvWait != 0)
        iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::kernel::strRecvMsgMultipleWaiters)));  // 40004988 / 4000499c

    int32_t popped = 0;  // s4
    int32_t chain = 0;   // s6
    int32_t rc = -1;     // s2
    for (;;) {
        qRecvWait = iosGetThread();  // 400049c0 / 400049d4 (delay: every path)
        if (qBuf == 0) {             // 400049d0 beq a1,zero
            chain = qSendWait;       // 40004a58
            rc = 0;                  // 40004a5c -- 0, NOT -1
            qSendWait = 0;           // 40004a60
            break;
        }
        if (qCount != 0) {                    // 400049dc beq a0,zero
            int32_t ridx = qWindex - qCount;  // 400049e4 / 400049e8
            if (ridx < 0)
                ridx += qSize;     // 400049ec bgez / 400049f4 / 400049f8
            if (msg != nullptr) {  // 400049fc beq s5,zero
                *static_cast<int32_t*>(msg) = *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(
                    static_cast<uintptr_t>(static_cast<uint32_t>(qBuf)) +
                    (static_cast<uintptr_t>(static_cast<uint32_t>(ridx)) << 3)));  // a00/a04/a08
            }
            const int32_t sw = qSendWait;  // 40004a14
            qCount -= 1;                   // 40004a18 / 40004a1c
            rc = 0;                        // 40004a24 (delay: every path from here)
            if (sw != 0) {                 // 40004a20 beq v1,zero
                popped = sw;               // 40004a28
                qSendWait = ::kernel::ps2mem::ps2ptr<const IosThreadRecord>(static_cast<uint32_t>(popped))
                                ->sendWaitNext;  // 40004a2c / 40004a34
            }
            break;
        }
        rc = -1;  // 40004a3c (delay: runs either way)
        if (flag != 1)
            break;         // 40004a38 bne s3,v1(=1) -- non-blocking
        iosSleepThread();  // 40004a40 SignalSema / 40004a48 sleep
    }  // 40004a50 back-edge to 400049b8
    qRecvWait = 0;      // 40004a68 (delay: every path)
    if (popped != 0) {  // 40004a64 beq s4,zero
        iosCallBackThreadMgr(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::wrapResourceFree),
            qSendWait);  // 40004a70 POST-pop, see the defect note
    }
    if (chain != 0)
        iosCallBackThreadMgr(::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::freeLinkedList),
                             chain);  // 40004a7c / 40004a88
    return rc;                        // 40004a98 daddu v0,s2,zero
}

// Exact port of iosSendMsg (PREVIEW KERNEL 0x400047D8)
// UPGRADED: mods -- iosSendMsg is hookable
inline int32_t iosSendMsg(int32_t queue, const void* msg, int32_t flag) {
    AOM_MOD_HOOK(iosSendMsg, queue, msg, flag);
    const uintptr_t q = static_cast<uintptr_t>(static_cast<uint32_t>(queue));
    int32_t& qBuf = reinterpret_cast<IosMsgQueue*>(q)->buffer;
    int32_t& qSize = reinterpret_cast<IosMsgQueue*>(q)->capacity;
    int32_t& qCount = reinterpret_cast<IosMsgQueue*>(q)->count;
    int32_t& qWindex = reinterpret_cast<IosMsgQueue*>(q)->writeIndex;
    int32_t& qRecvWait = reinterpret_cast<IosMsgQueue*>(q)->recvWait;
    int32_t& qSendWait = reinterpret_cast<IosMsgQueue*>(q)->sendWait;

    const int32_t cur = iosGetThread();  // 4000480c jal iosGetThread
    const int32_t payload = static_cast<int32_t>(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(msg)));  // 40004848 `sw` -- a 32-bit store

    int32_t waiter = 0;  // s3
    int32_t rc = -1;     // s2
    for (;;) {
        rc = -1;               // 40004830 (delay: runs either way)
        if (qCount < qSize) {  // 40004828 slt / 4000482c beq -- SIGNED
            *::kernel::ps2mem::ps2ptr<int32_t>(
                static_cast<std::uint32_t>(static_cast<uintptr_t>(static_cast<uint32_t>(qBuf)) +
                                           (static_cast<uintptr_t>(static_cast<uint32_t>(qWindex)) << 3))) = payload;
            rc = 0;                      // 40004838
            int32_t next = qWindex + 1;  // 4000484c / 40004854
            if (!(next < qSize))
                next = 0;                  // 4000485c slt / 40004864 movz -- wrap
            const int32_t rw = qRecvWait;  // 40004860
            qCount += 1;                   // 40004868 / 4000486c
            qWindex = next;                // 40004874 (delay: runs on BOTH arms)
            if (rw != 0) {                 // 40004870 beq a1,zero
                if (waiter != 0)
                    __debugbreak();  // 40004880 `break` -- two receivers latched
                waiter = rw;         // 40004884 / 4000487c
                qRecvWait = 0;       // 40004888
            }
        }
        if (rc != -1)
            break;  // 40004890 bne s2,-1
        if (flag != 1)
            break;                     // 40004898 bne s5,1 -- non-blocking: -1
        auto link = [](int32_t rec) {  // rec 0 (no record) is a page-0 cell
            return &ps2mem::ps2ptr<IosThreadRecord>(static_cast<uint32_t>(rec))->sendWaitNext;
        };
        *link(cur) = 0;        // 400048a8 (delay: every path)
        if (qSendWait == 0) {  // 400048a4 beq a0,zero
            qSendWait = cur;   // 400048e0
        } else {
            int32_t tail = qSendWait;  // 400048ac..400048d0 walk to the tail
            while (*link(tail) != 0)
                tail = *link(tail);
            *link(tail) = cur;  // 400048b4 / 400048d8
        }
        iosSleepThread();  // 400048e4 SignalSema / 400048ec sleep
        if (qBuf == 0)
            return rc;  // 400048f4/f8 -- queue gone: -1, skipping the
    }  // wakeup and SignalSema exactly as 0x40004900
    if (waiter != 0)
        iosCallBackThreadMgr(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::wrapResourceFree),
            waiter);  // 40004908..40004914
    return rc;        // 40004924 daddu v0,s2,zero
}

// Exact port of iosInitMessageSystem (PREVIEW KERNEL 0x40004AC8) -- jr ra; nop.
// UPGRADED: mods -- iosInitMessageSystem is hookable
inline void iosInitMessageSystem() {
    AOM_MOD_HOOK(iosInitMessageSystem);
}

}  // namespace kernel
