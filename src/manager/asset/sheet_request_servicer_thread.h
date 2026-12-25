#pragma once
#include <cstdint>
#include <cstring>

#include "sheet_request_struct.h"

// The _StageSegDef unload-word seam, defined in link/link_bridges.h.
extern "C" void aomcc_sheet_execMapEntryUnloadCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1);

namespace manager {

// Exact port of sheetRequestServicerThread (RETAIL MANAGER 0x402E5258)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D7498 -- segment load counts and skip-info bits, load/unload cancellation, the next request picked by type
// UPGRADED: mods -- sheetRequestServicerThread is hookable
inline void sheetRequestServicerThread() {
    AOM_MOD_HOOK(sheetRequestServicerThread);
    // ONE declaration each, at function scope.
    int32_t node = 0;  // s1
    int32_t st = 0;    // v0, node+0x28
    int32_t type = 0;  // a1, node+0x00
    int32_t arg = 0;
    int32_t idx = 0;
    int32_t picked = 0;
    int32_t* slot = nullptr;
    int32_t head = 0;
    int32_t next = 0;
    int32_t tail = 0;
    int32_t segDef = 0;  // the runtime-linked _StageSegDef import
    uint8_t* count = nullptr;
    uint8_t* bits = nullptr;
    bool cancelled = false;
    int32_t scan = 0;
    int32_t flags = 0;
    int32_t other = 0;
    int32_t scanType = 0;
    int32_t cursorType = 0;
    SheetRequest* req = nullptr;      // node, mapped
    SheetRequest* scanReq = nullptr;  // scan, mapped
    SheetRequest* linkReq = nullptr;  // tail, then head, mapped
    SheetRequest* curReq = nullptr;   // *cursor, mapped
    uint32_t* const skipInfo = ::kernel::ps2mem::ps2ptr<uint32_t>(cell::manager::stageIndexSkipInfo);
    int32_t* const cursor = reinterpret_cast<int32_t*>(&sheetCurrentRequest());

    ::kernel::iosAddISchedulerTaskList(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::sheetServicerSchedulerTask))),
        0);  // 402e529c

    ::waitSemaphore() = 1;  // 402e52b0 (delay slot of the next call)
    sheetfileInit();        // 402e52ac

    reinterpret_cast<int32_t&>(::segLoadListHead()) = 0;  // 402e52cc
    segLoadListTail() = 0;                                // 402e52d4
    reinterpret_cast<int32_t&>(::segInitListHead()) = 0;  // 402e52dc
    ::segInitListTail() = 0;                              // 402e52e4

    sheetFileLoadBootData(static_cast<int32_t>(::kernel::rootPtn),  // 402e52fc
                          static_cast<int32_t>(::kernel::name_registry::handleOf(
                              ::kernel::name_registry::fn::manager::ensureSheetRegistry)),  // 402e52ec
                          static_cast<int32_t>(::kernel::name_registry::handleOf(
                              ::kernel::name_registry::fn::manager::nameTableLoadCallback)),  // 402e52f0
                          static_cast<int32_t>(::kernel::name_registry::handleOf(
                              ::kernel::name_registry::fn::manager::registerSheetTypeDescriptor)));  // 402e52f4/f8
    sheetMgrResolve(1);                                                                              // 402e5300

    reinterpret_cast<int32_t&>(::segLoadListHead()) = 0;  // 402e5308
    segLoadListTail() = 0;                                // 402e5310
    reinterpret_cast<int32_t&>(::segInitListHead()) = 0;  // 402e5314
    ::segInitListTail() = 0;                              // 402e531c

    sheetFileLoadRootSegment(static_cast<int32_t>(::kernel::rootPtn),
                             static_cast<int32_t>(::kernel::name_registry::handleOf(
                                 ::kernel::name_registry::fn::manager::rootSegmentLoadCallback)));  // 402e5328

    sheetServicerStarted() = 1;  // 402e5338

    for (;;) {
        ::kernel::iosSleepThread();  // 402e5340
        node = *cursor;              // 402e5348
        req = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(node));

        bool signalled = false;  // the queues ran dry: the sema is already signalled
        for (;;) {
            st = req->status;  // 402e534c
            if (st != 0) {
                *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(st)) =
                    static_cast<int32_t>(0xDEAEu);  // 402e5358
            }
            // true: the request was skipped (402e5370) rather than run.
            const bool skipped = [&]() {
                if ((req->flags & 1) != 0) {  // 402e535c..64
                    return true;
                }

                type = req->opcode;                        // 402e5368 (beql delay)
                if (static_cast<uint32_t>(type) >= 14u) {  // 402e5378/7c
                    ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                        static_cast<std::uint32_t>(cell::manager::errSheetManagerOp)));  // 402e57e0
                    // Falls through into 402e57e8, as the binary does.
                } else {
                    // 402e5384..98: jr through 0x4032A330, the fourteen targets of its R_MIPS_32 relocations.
                    switch (type) {
                    case ::manager::kSheetReqSegmentLoad:   // 402e53a0
                        if (sheetDebugNoLoadMode() != 0) {  // 402e53a4/a8 debug no-load
                            return true;
                        }
                        [[fallthrough]];
                    case ::manager::kSheetReqSegmentUnload:  // 402e54e8
                        scanType = type;                     // 402e53c0 a2 = a1 on the load path

                        // The load (scanType 0, 402e53b0) and unload (scanType 1, 402e54e8) cases run the same scan
                        // of slot 1: the first live request for the same segDesc/segIndex of the other kind is marked
                        // done (+4 bit 0) and this one is skipped, so the pair cancels.
                        cancelled = false;                                    // 402e53bc
                        scan = reinterpret_cast<int32_t&>(sheetReqQueue1());  // 402e53b4
                        while (scan != 0) {                                   // 402e53b8 / 402e5430
                            scanReq = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(scan));
                            flags = scanReq->flags;                    // 402e53c8
                            if ((flags & 1) == 0 &&                    // 402e53d0/d4
                                scanReq->segDesc == req->segDesc &&    // 402e53dc..e4
                                scanReq->segIndex == req->segIndex) {  // 402e53ec..f4
                                other = scanReq->opcode;               // 402e53fc
                                if ((other == ::manager::kSheetReqSegmentLoad &&
                                     scanType == ::manager::kSheetReqSegmentUnload) ||
                                    (other == ::manager::kSheetReqSegmentUnload &&
                                     scanType == ::manager::kSheetReqSegmentLoad)) {  // 402e5400..18
                                    scanReq->flags = flags | 1;                       // 402e5420/2c
                                    cancelled = true;                                 // 402e5424
                                    break;
                                }
                            }
                            scan = scanReq->next;  // 402e5430 (bnel delay)
                        }
                        if (scanType == ::manager::kSheetReqSegmentLoad) {
                            if (cancelled) {  // 402e543c
                                return true;
                            }
                            idx = req->segIndex;  // 402e544c
                            count = ::kernel::ps2mem::ps2ptr<uint8_t>(skipInfo[1] + static_cast<uint32_t>(idx));
                            *count = static_cast<uint8_t>(*count + 1);  // 402e5458..60
                            idx = req->segIndex;                        // 402e5468
                            if (*::kernel::ps2mem::ps2ptr<uint8_t>(skipInfo[1] + static_cast<uint32_t>(idx)) >=
                                2) {  // 402e5464..78
                                return true;
                            }
                            arg = req->segDesc;                                   // 402e5480
                            reinterpret_cast<int32_t&>(::segLoadListHead()) = 0;  // 402e5494
                            segLoadListTail() = 0;                                // 402e5498
                            reinterpret_cast<int32_t&>(::segInitListHead()) = 0;  // 402e549c
                            ::segInitListTail() = 0;                              // 402e54a4 (delay)
                            sheetFileLoadSegmentIndex(
                                reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(arg))), idx,
                                ::kernel::rootPtn,
                                static_cast<int32_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::manager::streamOneLayoutBindAsset)));  // 402e54a0
                            idx = req->segIndex;                                                        // 402e54a8
                            bits = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                skipInfo[2] +
                                static_cast<uint32_t>(((idx < 0) ? (idx + 7) : idx) >> 3));  // 402e54b0..d0
                            *bits = static_cast<uint8_t>(*bits | (1u << (idx & 7)));         // 402e54d4..e0
                        } else {
                            if (cancelled) {  // 402e5574
                                return true;
                            }
                            idx = req->segIndex;  // 402e5584
                            count = ::kernel::ps2mem::ps2ptr<uint8_t>(skipInfo[1] + static_cast<uint32_t>(idx));
                            *count = static_cast<uint8_t>(*count + 0xFF);  // 402e5590..98
                            idx = req->segIndex;                           // 402e55a0
                            if (*::kernel::ps2mem::ps2ptr<uint8_t>(skipInfo[1] + static_cast<uint32_t>(idx)) !=
                                0) {  // 402e55a8/ac
                                return true;
                            }
                            bits = ::kernel::ps2mem::ps2ptr<uint8_t>(
                                skipInfo[2] +
                                static_cast<uint32_t>(((idx < 0) ? (idx + 7) : idx) >> 3));  // 402e55b4..d4
                            *bits = static_cast<uint8_t>(*bits & ~(1u << (idx & 7)));        // 402e55d8..ec
                            // 402e55e4 a2 = 0 is not passed: sheetCollectCategoryModules writes a2 before any read.
                            sheetCollectCategoryModules(req->segDesc,
                                                        req->segIndex);  // 402e55f0..f8
                            sheetMgrReleaseCollected();                  // 402e55fc
                        }
                        break;
                    case ::manager::kSheetReqMapDataLoad:   // 402e5610
                        if (sheetDebugNoLoadMode() != 0) {  // 402e5614/18
                            return true;
                        }
                        arg = req->segDesc;                                   // 402e5624
                        reinterpret_cast<int32_t&>(::segLoadListHead()) = 0;  // 402e5640
                        segLoadListTail() = 0;                                // 402e5648
                        reinterpret_cast<int32_t&>(::segInitListHead()) = 0;  // 402e564c
                        ::segInitListTail() = 0;                              // 402e5650
                        sheetFileLoadMap(
                            reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(
                                *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(arg))))),  // 402e5658 (delay)
                            req->arg0,                                                              // 402e5628 a1
                            req->arg2,                                                              // 402e5630 a2
                            req->arg1,                                                              // 402e5638 a3
                            req->arg3,                                                              // 402e563c t0
                            ::kernel::rootPtn,                                                      // 402e562c t1
                            static_cast<int32_t>(::kernel::name_registry::handleOf(
                                ::kernel::name_registry::fn::manager::
                                    streamOneLayoutBindAsset)));  // 402e5634 t2; 402e5654
                        break;
                    case ::manager::kSheetReqMapDataUnload:  // 402e5668
                        ::kernel::isysSearchSymbol(&segDef,
                                                   ::kernel::MakeStrHashValue("_StageSegDef"));  // 402e5670 the import
                        arg = static_cast<int32_t>(
                            ::kernel::ps2mem::ps2ptr<::kernel::SheetTypeEntry>(
                                ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<uint32_t>(segDef))->entries)
                                ->unloadFunc);  // 402e5674/78
                        aomcc_sheet_execMapEntryUnloadCallback(static_cast<uint32_t>(arg), req->arg1, req->arg0);
                        reinterpret_cast<int32_t&>(::segLoadListHead()) = 0;  // 402e568c
                        segLoadListTail() = 0;                                // 402e5690
                        reinterpret_cast<int32_t&>(::segInitListHead()) = 0;  // 402e5694
                        ::segInitListTail() = 0;                              // 402e569c (delay)
                        sheetMgrReleaseCollected();                           // 402e5698
                        break;
                    case ::manager::kSheetReqStageTexLoad:  // 402e56a8
                        if (sheetDebugNoLoadMode() != 0) {  // 402e56ac/b0
                            return true;
                        }
                        arg = req->segIndex;  // 402e56b8
                        if (arg < 0) {        // 402e56bc
                            break;
                        }
                        reinterpret_cast<int32_t&>(::segLoadListHead()) = 0;  // 402e56d0
                        segLoadListTail() = 0;                                // 402e56dc
                        reinterpret_cast<int32_t&>(::segInitListHead()) = 0;  // 402e56e0
                        ::segInitListTail() = 0;                              // 402e56e8 (delay)
                        sheetFileLoadStageTex(
                            arg, ::kernel::rootPtn,
                            static_cast<int32_t>(::kernel::name_registry::handleOf(
                                ::kernel::name_registry::fn::manager::streamOneLayoutBindAsset)));  // 402e56e4
                        sheetFsSetStageTexSegTexSegDef(
                            static_cast<int>(arg),
                            static_cast<uint32_t>(reinterpret_cast<int32_t&>(::segLoadListHead())));  // 402e56f0
                        break;
                    case ::manager::kSheetReqStageTexUnload:  // 402e5700
                        arg = req->segIndex;                  // 402e5700
                        if (arg < 0) {                        // 402e5704 bltzl
                            break;
                        }
                        texSegHashTableManager(static_cast<uint32_t>(arg));  // 402e570c
                        break;
                    case ::manager::kSheetReqTexSegReleaseAll:  // 402e5720
                        sheetFsExistTexSegIndexCallBack(
                            reinterpret_cast<void (*)(int32_t)>(&texSegHashTableManager));  // 402e5724
                        break;
                    case ::manager::kSheetReqAdpcmIntLoad:
                        // 402e5738; t1 = node+0x24 and t2 = rootPtn are formed, the callee reads a1..t0
                        sheetFsLoadAdpcmInt(static_cast<int>(req->arg0), static_cast<int>(req->arg1),
                                            static_cast<int>(req->arg2), static_cast<int>(req->arg3),
                                            static_cast<int>(req->arg4));  // 402e5750
                        break;
                    case ::manager::kSheetReqDirectFileLoad:
                        // 402e5760; t0 = rootPtn is formed, the callee overwrites t0 first
                        sheetFsLoadDirectFile(
                            req->arg0, req->arg1,
                            reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(req->arg2))),
                            req->arg3);  // 402e5770
                        break;
                    case ::manager::kSheetReqNop:
                    case ::manager::kSheetReqAllWait:
                        break;
                    case ::manager::kSheetReqSpecialFsStart:  // 402e57b0
                        sheetFsSetSpecialFs(req->arg2,
                                            req->arg1);  // 402e57b4
                        break;
                    case ::manager::kSheetReqSpecialFsEnd:  // 402e57c8
                        sheetFsSetSpecialFs(0, 0);          // 402e57cc
                        break;
                    default:  // 402e5780
                    {
                        alignas(8) std::uint8_t clock[8] = {};
                        if (::kernel::sceCdReadClock(clock) == 1 && clock[0] == 0) {  // 402e5788 / 402e5794
                            std::memcpy(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(req->arg0)),
                                        clock,
                                        8);  // 402e57ac sd
                        }
                    } break;
                    }
                }

                return false;
            }();

            if (!skipped) {
                st = req->status;  // 402e57e8
                if (st != 0) {
                    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(st)) =
                        static_cast<int32_t>(0xDEAFu);  // 402e57f4
                }
            } else {
                st = req->status;  // 402e5370, the bnel/beql delay loads
                if (st != 0) {
                    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(st)) =
                        static_cast<int32_t>(0xDEB0u);  // 402e57f4
                }
            }

            ::kernel::iosWaitSema(sheetMgrSema());                   // 402e57f8
            req->next = 0;                                           // 402e5804
            slot = reinterpret_cast<int32_t*>(&sheetReqFreeHead());  // 402e5808 the free list
            tail = slot[1];                                          // 402e580c
            if (tail == 0) {
                slot[0] = node;  // 402e5814
            } else {
                linkReq = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(tail));
                linkReq->next = node;  // 402e5818
            }
            slot[1] = node;  // 402e581c

            // 402e5820..74: with the no-wait mode on and no script sub-thread running, a finished segment
            // unload, map unload or texture-segment release chains straight to the next request;
            // otherwise only a map unload does, and anything else sleeps until the next wakeup.
            curReq = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(*cursor));
            cursorType = curReq->opcode;                                    // 402e5844 / 402e58cc
            if (sheetMgrNoWaitMode() != 0 && ischedExecSubThread() == 0) {  // 402e5824..34, ischedExecSubThread
                if (cursorType != 1 && cursorType != 3 && cursorType != 5 && cursorType != 6) {  // 402e5848..6c
                    break;
                }
            } else if (cursorType != 3) {  // 402e58d0
                break;
            }

            picked = 0;
            for (idx = 0; idx < 5; ++idx) {         // 402e58a8 slti
                slot = sheetReqQueues() + idx * 2;  // 402e587c / 58b0
                head = slot[0];                     // 402e5880
                if (head == 0) {
                    continue;
                }
                linkReq = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(head));
                next = linkReq->next;  // 402e588c
                slot[0] = next;        // 402e5894 (delay)
                if (next == 0) {
                    slot[1] = 0;  // 402e5898
                }
                picked = head;  // 402e58a0
                break;
            }

            arg = sheetMgrSema();          // 402e5924
            *cursor = picked;              // 402e592c (delay)
            ::kernel::iosSignalSema(arg);  // 402e5928
            if (*cursor == 0) {            // 402e5930/34, back to 402e5340
                signalled = true;
                break;
            }
            node = *cursor;  // 402e5938 (delay)
            req = ::kernel::ps2mem::ps2ptr<SheetRequest>(static_cast<uint32_t>(node));
        }  // 402e593c

        if (!signalled) {
            arg = sheetMgrSema();          // 402e58d4 (delay)
            *cursor = 0;                   // 402e594c (delay)
            ::kernel::iosSignalSema(arg);  // 402e5948
        }
    }  // 402e5950
}

}  // namespace manager
