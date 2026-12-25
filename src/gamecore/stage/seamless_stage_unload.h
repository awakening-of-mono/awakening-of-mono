#pragma once
#include "../../debug/debug_hooks_backend.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include <cstdint>
#include "seamless_stage_decls.h"
#include <cstdio>   // AOM-TRACE heartbeat below; remove with it
#include <cstdlib>  // AOM-TRACE heartbeat below; remove with it
#include "seamless_stage_load.h"

inline void processObjectListsAndWaitEmpty(std::uint64_t group);
inline void reset_game_camera(char* gameCam);  // camera/game_camera.h, 0x401CDA48

namespace gamecore {

// Exact port of unloadCdSeamlessStageFile (RETAIL GAMECORE 0x40124BB8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401218E0 -- hands unregisterDisplayObject a 16-byte node {object, state, stage, slot} instead of the object
// UPGRADED: mods -- unloadCdSeamlessStageFile is hookable
inline void unloadCdSeamlessStageFile(int stageIndex, int fileSlot) {
    AOM_MOD_HOOK(unloadCdSeamlessStageFile, stageIndex, fileSlot);
    const SeamlessStageChip* const chip =  // 40124bdc..f8
        ::kernel::ps2mem::ps2ptr<SeamlessStageChip>(static_cast<std::uint32_t>(stageIndex * 0x18 + stageChipTable));
    const int32_t entry = static_cast<int32_t>(chip->objEntry[fileSlot]);  // 40124bfc
    const int32_t object =
        (entry != 0)
            ? ::kernel::ps2mem::ps2ptr<const SeamlessStageObjEntry>(static_cast<std::uint32_t>(entry))->objHandle
            : 0;  // 40124c00/08

    const uint32_t stateFlags =
        (stageIndex == -1)
            ? 7u
            : (static_cast<uint32_t>(chip->objState[fileSlot]) & ::gamecore::kStageChipStatMask);  // 40124c10..38
    int32_t handle = 0;                                                                            // s1
    uint32_t state = 0;                                                                            // sp+0
    if (stateFlags == 5) {                                                                         // 40124c40
        state = 0;                                                                                 // 40124c48
    } else {
        handle = object;                                               // 40124c64
        state = static_cast<uint32_t>(chip->objState[fileSlot]) >> 4;  // 40124c70..78
    }

    if (handle != 0) {  // 40124c7c
        int32_t* const node = reinterpret_cast<int32_t*>(
            ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(::kernel::rootPtn), 16, 16));  // 40124c8c
        node[0] = handle;                                                                            // 40124c98
        node[2] = stageIndex;                                                                        // 40124ca0
        node[3] = fileSlot;                                                                          // 40124ca8
        node[1] = static_cast<int32_t>(state);                                                       // 40124cc8
        createScriptObj(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::unregisterDisplayObject),
            static_cast<uint64_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node))), gcGlobal()->rootPtn,
            0x1000, 0, 1, 0,
            0);  // 40124ccc
    }
}

// Exact port of DeleteAllSeamlessStageObject (RETAIL GAMECORE 0x40124570)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401203A0 -- only the unlink/activate walk of the entry list is left
// UPGRADED: mods -- DeleteAllSeamlessStageObject is hookable
// Faithful, and it never returns once the list is non-empty: the node is loaded once (0x4012458C)
// and the `bne s0` at 0x401245B8 tests that register, which nothing rewrites. Retail has no caller.
// `volatile` keeps the host loop endless: C++ may assume a loop without side effects terminates.
inline void DeleteAllSeamlessStageObject() {
    AOM_MOD_HOOK(DeleteAllSeamlessStageObject);
    SeamlessStageEnv& env = *seamlessStageEnv();
    if (env.stageChipParam == 0) {
        return;
    }
    const volatile uint32_t node = env.objListHead;
    if (node == 0) {
        return;
    }
    do {
        if (unlinkSeamlessStageObject(node) != 0) {
            const SeamlessStageObjEntry* const e = ::kernel::ps2mem::ps2ptr<SeamlessStageObjEntry>(node);
            ::activateGridTileIfState3or6(e->objType, e->cellX, e->cellZ);
        }
    } while (node != 0);
}

// Exact port of WaitUnloadSeamlessStageObject (RETAIL GAMECORE 0x40124CF0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401219C8 -- runs DeleteAllSeamlessStageObject's retail walk in line instead of calling it
// UPGRADED: mods -- WaitUnloadSeamlessStageObject is hookable
// The walk is DeleteAllSeamlessStageObject's: it never leaves once the list is non-empty (`bne s0`
// at 0x40124D50 on a register loaded once). Retail has no caller.
inline void WaitUnloadSeamlessStageObject(int32_t waitMode) {
    AOM_MOD_HOOK(WaitUnloadSeamlessStageObject, waitMode);
    SeamlessStageEnv& env = *seamlessStageEnv();

    if (env.stageChipParam != 0) {
        const volatile uint32_t node = env.objListHead;
        if (node != 0) {
            do {
                if (unlinkSeamlessStageObject(node) != 0) {
                    const SeamlessStageObjEntry* const e = ::kernel::ps2mem::ps2ptr<SeamlessStageObjEntry>(node);
                    ::activateGridTileIfState3or6(e->objType, e->cellX, e->cellZ);
                }
            } while (node != 0);
        }
    }

    for (;;) {
        int32_t count = 0;    // s1
        int32_t lastObj = 0;  // s0
        int32_t cursor = ::kernel::isysGroupForFirst(static_cast<int32_t>(cell::gamecore::seamlessStageObjectGroup));
        if (cursor != 0) {
            do {
                lastObj = cursor;  // host cursor IS the object
                cursor = ::kernel::isysGroupForNext(cursor);
                ++count;
            } while (cursor != 0);
        }

        if (lastObj != 0) {
            ::kernel::isysGroupForExit(lastObj);
        }

        if (count != 0) {
            isysSleepSubThread();
            continue;
        }

        if (waitMode != 0) {
            return;
        }

        if (env.stageChipParam != 0) {
            ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(env.stageChipParam));
            env.stageChipParam = 0;
        }
        return;
    }
}

// Exact port of unlinkAllSeamlessStageObjectsTask (RETAIL GAMECORE 0x40124E00)
// Name invented: not in the binary
// UPGRADED: mods -- unlinkAllSeamlessStageObjectsTask is hookable
// work is UnloadAllSeamlessStageObject's block: [0] its done flag, [1] the entries per scrRun.
inline void unlinkAllSeamlessStageObjectsTask(int32_t* work) {
    AOM_MOD_HOOK(unlinkAllSeamlessStageObjectsTask, work);
    uint32_t node = seamlessStageObjListHead;
    int32_t count = 0;
    while (node != 0) {
        const SeamlessStageObjEntry* const e = ::kernel::ps2mem::ps2ptr<SeamlessStageObjEntry>(node);
        if (unlinkSeamlessStageObject(node) != 0) {
            ++count;
            ::activateGridTileIfState3or6(e->objType, e->cellX, e->cellZ);
            if (count % work[1] == 0) {
                ::gamecore::scrRun();
            }
        }
        node = e->prev;
    }
    work[0] = 0;
}

// Exact port of UnloadAllSeamlessStageObject (RETAIL GAMECORE 0x40124660)
// UPGRADED: mods -- UnloadAllSeamlessStageObject is hookable
inline void UnloadAllSeamlessStageObject(int32_t entriesPerScrRun) {
    AOM_MOD_HOOK(UnloadAllSeamlessStageObject, entriesPerScrRun);
    SeamlessStageEnv& env = *seamlessStageEnv();

    // 0x40124668/0x4012467C: nothing to unload if the grid was never allocated.
    if (env.stageChipParam == 0) {  // 0x4012467C beq v0,zero,0x40124728
        return;
    }

    // sp+0 goes to createScriptObj as a 4-byte word and the script reads it while this loop
    // yields, so it is a low-4GB arena block, one per call (the arena has no free).
    int32_t* const work = static_cast<int32_t*>(::kernel::ps2mem::mallocAlign(0, 16, 16));
    work[1] = entriesPerScrRun;  // 0x401246B0 sw t4,4(sp)
    work[0] = 1;                 // 0x401246B8 sw v0,0(sp)  (delay slot)

    createScriptObj(
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::gamecore::unlinkAllSeamlessStageObjectsTask),  // a0 0x40124688/0x40124694
        static_cast<uint64_t>(reinterpret_cast<uintptr_t>(work)),                       // a1 0x40124698
        gcGlobal()->rootPtn,
        // a2 0x4012468C: retail 0x4022C7F8 = retail gcGlobalVar+0x308, the rootPtn cell
        0x4000,  // a3 0x4012469C
        0,       // t0 0x401246A0
        1,       // t1 0x401246A4
        0,       // t2 0x401246A8
        0);      // t3 0x401246AC

    for (;;) {
        // 0x401246C8-0x401246F4: walk the whole group, counting the nodes.
        int32_t count = 0;    // s1 0x401246D0
        int32_t lastObj = 0;  // s0 0x401246D8 (plain-beq delay slot)
        int32_t cursor = ::kernel::isysGroupForFirst(static_cast<int32_t>(cell::gamecore::seamlessStageObjectGroup));
        if (cursor != 0) {  // 0x401246D4
            do {
                lastObj = cursor;  // 0x401246EC -- host cursor IS the object
                cursor = ::kernel::isysGroupForNext(cursor);
                ++count;  // 0x401246F4
            } while (cursor != 0);  // 0x401246F0
        }

        // 0x401246F8-0x40124704
        if (lastObj != 0) {
            ::kernel::isysGroupForExit(lastObj);
        }

        // 0x40124708-0x40124714: both conditions must hold to leave.
        if (count == 0 && work[0] == 0) {
            return;
        }

        // 0x40124718-0x40124724
        ::kernel::isysSleepSubThread();
    }
}

// Exact port of RestartSeamlessStage (PREVIEW GAMECORE 0x40121A98)
// UPGRADED: mods -- RestartSeamlessStage is hookable
inline void RestartSeamlessStage() {
    AOM_MOD_HOOK(RestartSeamlessStage);
    SeamlessStageEnv& env = *seamlessStageEnv();
    if (env.stageChipParam != 0) {
        env.isSeamlessStage = 1;
    }
}

// Exact port of initStageAlignParam (PREVIEW GAMECORE 0x40121AB8):
// UPGRADED: mods -- initStageAlignParam is hookable
inline void initStageAlignParam(void* stageDesc) {
    AOM_MOD_HOOK(initStageAlignParam, stageDesc);
    InitSeamlessStageLoad(stageDesc);
}

inline void bgmStageInit();                                  // 0x4012D060 (bgm_stage_init.h, entry 1150)
inline void st_WaitGPFinish(int64_t ticks);                  // 0x401174D0 (st_wait_gp_finish.h:53, entry 1755)
inline void fadeIn(float speed, int wait, int releaseGame);  // 0x40112160 (entry 1154)
// processObjectListsAndWaitEmpty is declared at GLOBAL scope at the top of this file -- its
// definition is at global scope too; see the note there.
void sheetMgrLoadSegmentIndex(int, int, int*);    // 0x402D7A10 (gamecore_forwarders.h)
void sheetMgrUnloadSegmentIndex(int, int, int*);  // 0x402D7BE0 (gamecore_forwarders.h)
void processStructArrayWithDependencies(uint32_t, uint32_t, uint32_t,
                                        uint32_t);  // 0x40118BA8 (gamecore/stage/stage_layout_load.h)
extern uint32_t* g_stageDataBase;                   // &SH_StageDataDEFAULT

// Trace marks for this file: src/debug/trace_marks.h (via debug_hooks_backend.h).

// Exact port of st_reloadtask (RETAIL GAMECORE 0x4011C790) — the stage-RELOAD fiber.
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40119440 -- the teardown calls UnloadAllSeamlessStageObject(3), not WaitUnloadSeamlessStageObject(0)
// UPGRADED: mods -- st_reloadtask is hookable
inline void st_reloadtask() {
    AOM_MOD_HOOK(st_reloadtask);
    using namespace vu0;

    static constexpr uint32_t kRootPtn = ::kernel::rootPtn;  // KERNEL DATA import `rootPtn`

    int32_t* const reloadReq = &stageReloadRequest();                                            // s6 / s3-26756
    int32_t* const reloadParam = &stageReloadParam();                                            // s8-26752
    int32_t* const bootFlag = &reloadTaskBootFlag();                                             // checkBoot's cell
    int32_t* const curStage = &gcGlobal()->curStage;                                             // s4+780
    int64_t* const timeStamp = reinterpret_cast<int64_t*>(&gcGlobal()->gpFrameInitTaskEndTick);  // s4+136
    const uint32_t objGroup =
        static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->rootScriptGroup));  // s4+640
    const uint32_t scrGroup =
        static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup));  // v0-28056
    const float* const savedPos = ::commonDataOrigin();
    void* const savedQuat = ::commonDataOriginW();

    aom_rtLog(0, "40119440 enter st_reloadtask");

    for (;;) {                           // 0x40119490 loop head
        const int32_t req = *reloadReq;  // 0x4011948C / 0x401197BC (delay)
        aom_rtLogV(1, "40119490 loop head", static_cast<std::int32_t>(req), static_cast<std::int32_t>(*curStage),
                   static_cast<std::int32_t>(*reloadParam));
        bool teardown;
        if (req != *curStage) {  // 0x40119494 bne
            teardown = true;
        } else if (*reloadParam < 0) {  // 0x4011949C/A0 bltz
            teardown = true;
        } else {
            teardown = false;
        }

        if (!teardown) {
            // ---- 0x401194A8-0x40119568: same stage, valid area param -> re-seat + reload wait.
            aom_rtLog(2, "401194B0 wait fadeChkStat(2)");
            while (!fadeChkStat(2)) {  // 0x401194B0-C0 (test first)
                aom_rtLog(3, "401194B0 spin fadeChkStat(2)");
                ::gamecore::scrRun();
            }
            const int32_t areaParam = *reloadParam;                         // 0x401194C8
            const uint64_t obj = SCRGetFirstObj(scrGroup);                  // 0x401194CC/D0
            if (obj != 0) {                                                 // 0x401194D8 beq
                float pos[4];                                               // sp+0 (16-byte slot)
                ::gamecore::YattsukeGetSeamlessAreaCenter(pos, areaParam);  // 0x401194E0/E4
                // The add writes only xyz, so w is preserved.
                store(pos, vadd_xyz(load(pos), load(savedPos)));
                ::manager::ForceUnparentLayoutObj(static_cast<int32_t>(obj));  // 0x40119500/04
                DebugSetObjectGeometry(obj, savedQuat, pos);                   // 0x40119508-18
                void* const cameraman = ::gamecore::get_main_cameraman();      // 0x4011951C
                void* const gameCam = ::get_game_camera(cameraman);            // 0x40119524/28
                ::reset_game_camera(static_cast<char*>(gameCam));              // 0x4011952C/30
            }
            ::gamecore::scrRun();                  // 0x40119534
            ::gamecore::forceLoadSeamlessStage();  // 0x4011953C
            aom_rtLog(4, "40119558 wait SeamlessStageLoadComplete");
            while (::gamecore::SeamlessStageLoadComplete() == 0) {  // 0x40119558-64 (test first)
                aom_rtLog(5, "40119558 spin SeamlessStageLoadComplete");
                ::gamecore::scrRun();  // 0x40119550
            }
            aom_rtLog(6, "4011956C reloadReq=-1 (seamless path DONE)");
            *reloadReq = -1;     // 0x4011956C (delay slot, s7 = -1)
        } else if (req != -1) {  // 0x40119570 beq v0,s7
            // ---- 0x40119578-0x401197A4: full stage teardown and rebuild.
            aom_rtLog(7, "40119578 iosStopPc (TEARDOWN arm)");
            ::kernel::iosStopPc();  // 0x40119578
            aom_rtLog(8, "40119580 SetupStageManager(-1)");
            ::gamecore::SetupStageManager(-1);  // 0x40119580/84

            // sp+16 is kept by the sheet servicer as a 32-bit word, so it lives in the ps2mem arena.
            static const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(0x10, 0x10);
            const int32_t& status = *reinterpret_cast<const int32_t*>(s_status);
            aom_rtLog(9, "40119588 sheetMgrAllReqWait");
            ::manager::sheetMgrAllReqWait(static_cast<int32_t>(s_status));  // 0x40119588/8C
            while (static_cast<uint32_t>(status - 0xDEAFu) >= 2u) {         // 0x40119590-C8
                aom_rtLog(10, "40119590 spin sheetMgrAllReqWait status");
                ::gamecore::scrRun();  // 0x401195B0
            }
            aom_rtLog(11, "UnloadAllSeamlessStageObject(3)");
            UnloadAllSeamlessStageObject(3);
            aom_rtLog(12, "401195D4 processObjectListsAndWaitEmpty");
            ::processObjectListsAndWaitEmpty(objGroup);  // 0x401195D4-DC
            aom_rtLog(13, "401195E4 windowDeleteAllObjByGroup(1)");
            ::manager::windowDeleteAllObjByGroup(1);  // 0x401195E4/E8
            aom_rtLog(14, "401195EC seSopStageTypeAll");
            ::manager::seSopStageTypeAll();  // 0x401195EC
            aom_rtLog(15, "401195F4 bgmStageInit");
            bgmStageInit();  // 0x401195F4

            const int32_t oldStage = *curStage;  // 0x401195FC
            if (oldStage >= 0) {                 // 0x40119600 bltz -> skip
                // sp+20, in the low-4GB arena: a PS2 word in the sheet request.
                static int32_t& unloadStatus =
                    *reinterpret_cast<int32_t*>(::kernel::ps2mem::createPartition(0x10, 0x10));
                aom_rtLog(16, "40119608 sheetMgrUnloadSegmentIndex");
                sheetMgrUnloadSegmentIndex(  // 0x40119608-14
                    static_cast<int>(reinterpret_cast<uintptr_t>(g_stageDataBase)), static_cast<int>(oldStage),
                    &unloadStatus);
                while (static_cast<uint32_t>(unloadStatus - 0xDEAFu) >= 2u) {  // 0x40119618-50
                    aom_rtLog(17, "40119618 spin unloadStatus");
                    ::gamecore::scrRun();  // 0x40119638
                }
            }
            aom_rtLog(18, "40119654 st_WaitGPFinish(3)");
            st_WaitGPFinish(3);  // 0x40119654/58

            // sp+24, in the low-4GB arena: a PS2 word in the sheet request.
            static int32_t& loadStatus = *reinterpret_cast<int32_t*>(::kernel::ps2mem::createPartition(0x10, 0x10));
            aom_rtLog(19, "4011965C sheetMgrLoadSegmentIndex");
            sheetMgrLoadSegmentIndex(  // 0x4011965C-6C
                static_cast<int>(reinterpret_cast<uintptr_t>(g_stageDataBase)), static_cast<int>(*reloadReq),
                &loadStatus);
            while (static_cast<uint32_t>(loadStatus - 0xDEAFu) >= 2u) {  // 0x40119670-A8
                aom_rtLog(20, "40119670 spin loadStatus");
                ::gamecore::scrRun();  // 0x40119690
            }

            aom_rtLog(21, "401196B0 SetupStageManager(newStage)");
            ::gamecore::SetupStageManager(*reloadReq);  // 0x401196B0-BC (a0 = *(0x4020977C))
            const int32_t newStage = *reloadReq;        // 0x401196C0
            *curStage = newStage;                       // 0x401196CC (delay slot)
            aom_rtLog(22, "401196C8 gcGetStageData(newStage)");
            uint32_t* const stageData = ::gamecore::gcGetStageData(newStage);  // 0x401196C8

            // ---- 0x401196D0-0x40119744: resolve the layout element table out of the stage-data
            // node table (the packed-ref back-deref + sentinel guard + index*stride form that
            // commonDataLoad performs on the same structure), then drive the per-element create.
            uint32_t layoutTable = 0;  // a0
            {
                const uint32_t layoutRefAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stageData)) + 4;
                const uint32_t op = *::kernel::ps2mem::ps2ptr<uint32_t>(layoutRefAddr);  // a2
                const uint32_t back = op & ::kernel::ps2mem::kBackRefOffsetMask;         // and v0,a2,0x3ffff
                const uint32_t obj = back ? *::kernel::ps2mem::ps2ptr<uint32_t>(layoutRefAddr - back)  // lw a0,0(v0)
                                          : 0u;                                                        // 0x401196F8
                if (obj != 0 && static_cast<int32_t>(obj) != DldSysUndefSymbol) {  // 0x401196FC / 0x40119708
                    // Same page-0 disposition as the two reads above: until the stage table is
                    // populated these resolve through low RAM, which the console reads as 0.
                    const uint32_t cls =
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(obj)->type.addr;  // lw a1,8(a0)
                    const uint32_t nodeTbl =
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(obj)->dataAdrs;  // lw a0,16(a0)
                    const uint32_t stride =
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(cls)->recordSize;  // lw v0,12(a1)
                    const uint32_t index =
                        (op >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;  // srl/andi
                    layoutTable = nodeTbl + index * stride;  // mult/addu
                }
            }
            if (layoutTable != 0) {  // 0x40119734 beq a0,zero
                aom_rtLog(23, "40119740 processStructArrayWithDependencies");
                processStructArrayWithDependencies(  // 0x40119740/44
                    layoutTable, kRootPtn, objGroup, 4u);
            }

            // ---- 0x40119748-0x401197A4.
            aom_rtLog(24, "40119748 GetStageNumberNumber");
            const int64_t stageNo = static_cast<int64_t>(::gamecore::GetStageNumberNumber());  // 0x40119748
            const int32_t dataStage = (stageNo == -1)  // movz a0,s0,v1 (v1 = stageNo ^ -1)
                                          ? newStage
                                          : static_cast<int32_t>(stageNo);
            ::gamecore::gcGetStageData(dataStage);  // 0x4011975C
            aom_rtLog(25, "40119764 setLightParamDefault");
            ::manager::setLightParamDefault();  // 0x40119764
            ::manager::setFogParamDefault();    // 0x4011976C
            aom_rtLog(26, "40119774 forceLoadSeamlessStage");
            ::gamecore::forceLoadSeamlessStage();  // 0x40119774
            if (*reloadReq != 1) {                 // 0x4011977C-84
                aom_rtLog(27, "4011978C fadeIn");
                fadeIn(1.0f, 1, 1);  // 0x4011978C-98 (f12, a0, a1)
            }
            aom_rtLog(28, "401197A0 reloadReq=-1 (TEARDOWN DONE)");
            *reloadReq = -1;  // 0x401197A0 (s2 = -1)
            *bootFlag = 0;    // 0x401197A4
        }

        // ---- 0x401197A8-B8: frame tail, reached from every path.
        aom_rtLog(29, "401197A8 frame tail scrRun");
        const uint64_t tick = ::kernel::platform::iosGetTCountExtension();  // 0x401197A8
        *timeStamp = static_cast<int64_t>(tick);                            // 0x401197B4 (delay slot: BEFORE scrRun)
        ::gamecore::scrRun();                                               // 0x401197B0
    }
}
}  // namespace gamecore
