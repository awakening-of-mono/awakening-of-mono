#pragma once
#include "../manager_cells_scalar.h"

#include <cstddef>
#include <cstdint>
#include "mc_main_data_info_struct.h"
#include "../../gamecore/save/omake_stat_struct.h"
#include <cstring>  // std::memcpy used in mcLoadGameData

// mcManager's worker arms (manager/unknown/func_402c*.h, global scope).
inline void mcGetMainDataInfoWorker(uint8_t* cmd);      // type 2
inline void mcSaveGameDataWorker(uint8_t* cmd);         // type 3
inline void mcLoadGameDataWorker(uint8_t* cmd);         // type 4
inline int mcDeleteGameDataWorker(uint8_t* arg_obj);    // type 5
inline int mcDirectFileCreateWorker(uint8_t* arg_obj);  // type 11

namespace manager {

enum McCommand : std::int32_t {  // guess
    kMcCmdGetInfo = 1,            // guess
    kMcCmdGetMainDataInfo = 2,    // guess
    kMcCmdSaveGameData = 3,       // guess
    kMcCmdLoadGameData = 4,       // guess
    kMcCmdDeleteGameData = 5,     // guess
    kMcCmdLoadOptionData = 6,     // guess
    kMcCmdFormat = 7,             // guess
    kMcCmdUnformat = 8,           // guess
    kMcCmdGetDir = 10,            // guess
    kMcCmdDirectFileCreate = 11,  // guess
    kMcCmdDirectFileDelete = 12,  // guess
    kMcCmdDirectFileRead = 13,    // guess
    kMcCmdDirectFileWrite = 14,   // guess
};

// GAMECORE loader import (R_MIPS_26 sym 'LoaderSysPrintf', sym.sect=0, baked 0x40102cf8).
// Backend seam: declared at the binary call signature; host body owned by src/link.
extern "C" int32_t LoaderSysPrintf(const char* fmt, ...);

// Exact port of mcWrite (PREVIEW MANAGER 0x402C2A10)
// UPGRADED: mods -- mcWrite is hookable
inline int32_t mcWrite(int32_t mcWork, int32_t src, int32_t size) {
    AOM_MOD_HOOK(mcWrite, mcWork, src, size);
    const uintptr_t w = static_cast<uintptr_t>(static_cast<uint32_t>(mcWork));
    McWork* const mw = reinterpret_cast<McWork*>(w);
    int32_t newOffset = mw->usedSize + size;
    const bool over = mw->reserveSize < newOffset;  // slt @0x40112a3c
    mw->usedSize = newOffset;                       // delay slot: both paths
    if (over) {
        LoaderSysPrintf("mcWrite:\x1b[31m reserve size over \x1b[m\n");  // 0x403196A0
        __debugbreak();  // break @0x402C2A54 — binary falls through to the write after it
    }
    int32_t result = ::kernel::iosMcWriteFile(
        mw->port, mw->slot, reinterpret_cast<const char*>(w),
        reinterpret_cast<const void*>(static_cast<uintptr_t>(static_cast<uint32_t>(src))), mw->fileOffset, size);
    mw->fileOffset += size;
    return result;  // v0 pass-through at jr ra
}

// Exact port of mcRead (PREVIEW MANAGER 0x402C2A98)
// UPGRADED: mods -- mcRead is hookable
inline int32_t mcRead(int32_t mcWork, int32_t dest, int32_t size) {
    AOM_MOD_HOOK(mcRead, mcWork, dest, size);
    const uintptr_t w = static_cast<uintptr_t>(static_cast<uint32_t>(mcWork));
    McWork* const mw = reinterpret_cast<McWork*>(w);
    int32_t newOffset = mw->usedSize + size;
    const bool over = mw->reserveSize < newOffset;  // slt @0x40112ac4
    mw->usedSize = newOffset;                       // delay slot: both paths
    if (over) {
        LoaderSysPrintf("mcRead:\x1b[31m reserve size over \x1b[m\n");  // 0x403196C8
    }
    int32_t result = ::kernel::iosMcReadFile(
        mw->port, mw->slot, reinterpret_cast<const char*>(w),
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(dest))), mw->fileOffset, size);
    mw->fileOffset += size;
    return result;  // v0 pass-through at jr ra
}

// Exact port of mcProgressThread (RETAIL MANAGER 0x402D16A0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C3A50 -- stops early once the request-done flag 0x40320BCC is set
// UPGRADED: mods -- mcProgressThread is hookable
inline void mcProgressThread() {
    AOM_MOD_HOOK(mcProgressThread);
    volatile int32_t* const done = reinterpret_cast<volatile int32_t*>(&mcRequestActive());
    int32_t start = ::kernel::getVIntrCnt();  // jal @0x402D16C4
    float expected = ::mcProgress();
    if (0.0f < expected && *done == 0) {   // c.olt.s @0x402D16D4, bne @0x402D16E8
        const float tick = 0x1.11111p-6f;  // 0x3c888888 (~1/60, bit-exact)
        do {
            int32_t now = ::kernel::getVIntrCnt();  // jal @0x402D1708
            int32_t d = now - start;
            float fd;
            if (d >= 0) {                    // bltz @0x402D171C
                fd = static_cast<float>(d);  // signed cvt.s.w
            } else {                         // unsigned-halving conversion
                uint32_t u = (static_cast<uint32_t>(d) >> 1) | (static_cast<uint32_t>(d) & 1u);
                fd = static_cast<float>(static_cast<int32_t>(u)) * 2.0f;  // add.s f0,f0
            }
            float elapsed = fd * tick;   // mul.s in the jal delay slot
            ::kernel::waitVscheduler();  // jal @0x402D1744
            float exp2 = ::mcProgress();
            float frac = 1.0f - ::vu0::ps2_div((exp2 - elapsed), exp2);  // @0x402D1750/0x402D1760/64
            // bc1f delay slot @0x402D176C: the progress store runs on EVERY pass.
            mcProcessPer() = frac;
            if (!(elapsed < exp2))
                break;  // c.olt.s @0x402D1754
        } while (*done == 0);  // lw/beq @0x402D1770
    }
    mcProcessPer() = 1.0f;  // @0x402D179C
    ::kernel::iosDeleteThread(0);                                           // j iosDeleteThread, a0=0
}

// Exact port of mcGetInfo (RETAIL MANAGER 0x402D0660)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C2B30 -- sets the request-done flag 0x40320BCC after the wait
// UPGRADED: mods -- mcGetInfo is hookable
inline int32_t mcGetInfo(int32_t port, int32_t slot) {
    AOM_MOD_HOOK(mcGetInfo, port, slot);
    int32_t* cmd = &mcCommand();
    for (int32_t i = 0;;) {  // 0x40112b58 slot search
        if (*cmd == 0)
            break;
        cmd += 12;
        ++i;  // stride 0x30
        if (i >= 2) {
            LoaderSysPrintf("getMcReq:\x1b[31m mc req over \x1b[m\n");  // 0x403196F0
            cmd = nullptr;  // s0 = 0 — the binary continues and stores through PS2 low RAM
            break;
        }
    }
    cmd[1] = port;  // sw s1,4(s0)
    cmd[2] = slot;  // sw s2,8(s0)
    reinterpret_cast<int32_t&>(mcProcessPer()) = 0;
    cmd[0] = ::manager::kMcCmdGetInfo;
    ::kernel::iosSendMsg(static_cast<int32_t>(cell::manager::mcMsgQueue), cmd, 1);
    while (*reinterpret_cast<volatile int32_t*>(cmd) != 0) {  // spin until served
        ::kernel::mcHostCallWaitFunc(mcWaitFunc());        // jalr the wait cell
    }
    mcRequestActive() = 1;                                              // request done (retail progress thread)
    return cmd[11];                                                        // result at +0x2c
}

// Exact port of mcGetMainDataInfo (RETAIL MANAGER 0x402D0748)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C2C08 -- clears request-done 0x40320BCC before the progress thread, sets it after
// UPGRADED: mods -- mcGetMainDataInfo is hookable
inline int32_t mcGetMainDataInfo(int32_t port, int32_t slot, int32_t infoPtr) {
    AOM_MOD_HOOK(mcGetMainDataInfo, port, slot, infoPtr);
    int32_t* cmd = &mcCommand();
    for (int32_t i = 0;;) {  // 0x40112c38 slot search
        if (*cmd == 0)
            break;
        cmd += 12;
        ++i;
        if (i >= 2) {
            LoaderSysPrintf("getMcReq:\x1b[31m mc req over \x1b[m\n");  // 0x403196F0
            cmd = nullptr;                                              // s0 = 0 — binary continues through PS2 low RAM
            break;
        }
    }
    cmd[1] = port;      // sw s1,4(s0)
    cmd[2] = slot;      // sw s2,8(s0)
    cmd[10] = infoPtr;  // sw s3,40(s0)
    // expected duration = 0x3dcccccc, NOT 0.1f (0x3dcccccd).
    ::mcProgress() = 0x1.999998p-4f;
    mcRequestActive() = 0;  // 0x402D07FC (jal delay slot)
    int32_t tid = ::kernel::iosCreateThreadS(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::mcProgressThread), ::kernel::rootPtn,
        0x1000, 0x2f);                 // jal @0x402D07F8, a2 = rootPtn
    ::kernel::iosStartThread(tid, 0);  // jal @0x402D0804
    reinterpret_cast<int32_t&>(mcProcessPer()) = 0;
    cmd[0] = ::manager::kMcCmdGetMainDataInfo;
    ::kernel::iosSendMsg(static_cast<int32_t>(cell::manager::mcMsgQueue), cmd, 1);
    while (*reinterpret_cast<volatile int32_t*>(cmd) != 0) {
        ::kernel::mcHostCallWaitFunc(mcWaitFunc());  // jalr the wait cell
    }
    mcRequestActive() = 1;                                              // request done (retail progress thread)
    return cmd[11];                                                        // result at +0x2c
}

// Exact port of mcSaveGameData (RETAIL MANAGER 0x402D0888)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C2D38 -- sets the request-done flag 0x40320BCC after the wait
// UPGRADED: mods -- mcSaveGameData is hookable
inline int32_t mcSaveGameData(int32_t port, int32_t slot, int32_t saveSlot, int32_t iconData, int32_t dateInfo) {
    AOM_MOD_HOOK(mcSaveGameData, port, slot, saveSlot, iconData, dateInfo);
    int32_t* cmd = &mcCommand();
    for (int32_t i = 0;;) {  // 0x40112d78 slot search
        if (*cmd == 0)
            break;
        cmd += 12;
        ++i;
        if (i >= 2) {
            LoaderSysPrintf("getMcReq:\x1b[31m mc req over \x1b[m\n");  // 0x403196F0
            cmd = nullptr;                                              // s0 = 0 — binary continues through PS2 low RAM
            break;
        }
    }
    cmd[1] = port;
    cmd[2] = slot;
    cmd[5] = saveSlot;
    cmd[4] = iconData;
    cmd[10] = dateInfo;
    reinterpret_cast<int32_t&>(mcProcessPer()) = 0;
    cmd[0] = ::manager::kMcCmdSaveGameData;
    ::kernel::iosSendMsg(static_cast<int32_t>(cell::manager::mcMsgQueue), cmd, 1);
    while (*reinterpret_cast<volatile int32_t*>(cmd) != 0) {
        ::kernel::mcHostCallWaitFunc(mcWaitFunc());  // jalr the wait cell
    }
    mcRequestActive() = 1;                                              // request done (retail progress thread)
    int32_t result = cmd[11];                                              // +0x2c
    if (result == 0) {
        mcLastSaveGameDataIndex() = 0;                                      // date ptr
        result = cmd[11];                                                      // re-load @0x40112e28
    }
    return result;
}

// Exact port of mcLoadGameData (RETAIL MANAGER 0x402D09B0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C2E50 -- sets the request-done flag 0x40320BCC after the wait
// UPGRADED: mods -- mcLoadGameData is hookable
inline int32_t mcLoadGameData(int32_t port, int32_t slot, int32_t saveSlot, int32_t saveTable) {
    AOM_MOD_HOOK(mcLoadGameData, port, slot, saveSlot, saveTable);
    int32_t* cmd = &mcCommand();
    for (int32_t i = 0;;) {  // 0x40112e88 slot search
        if (*cmd == 0)
            break;
        cmd += 12;
        ++i;
        if (i >= 2) {
            LoaderSysPrintf("getMcReq:\x1b[31m mc req over \x1b[m\n");  // 0x403196F0
            cmd = nullptr;                                              // s0 = 0 — binary continues through PS2 low RAM
            break;
        }
    }
    cmd[1] = port;      // sw s1,4(s0)
    cmd[2] = slot;      // sw s3,8(s0)
    cmd[5] = saveSlot;  // sw s2,20(s0)
    reinterpret_cast<int32_t&>(mcProcessPer()) = 0;
    cmd[0] = ::manager::kMcCmdLoadGameData;
    ::kernel::iosSendMsg(static_cast<int32_t>(cell::manager::mcMsgQueue), cmd, 1);
    while (*reinterpret_cast<volatile int32_t*>(cmd) != 0) {
        ::kernel::mcHostCallWaitFunc(mcWaitFunc());  // jalr the wait cell
    }
    mcRequestActive() = 1;                                              // request done (retail progress thread)
    int32_t result = cmd[11];                                              // +0x2c
    if (result == 0) {
        // 0x40112f28..44: entry = saveTable + saveSlot*0x98; ld a0,0x118(entry)
        int64_t date;
        std::memcpy(&date,
                    &reinterpret_cast<const ::gamecore::OmakeStat*>(
                         ::kernel::ps2mem::ps2ptr<const McMainDataInfo>(static_cast<uint32_t>(saveTable))
                             ->mcGameDataD8[saveSlot]
                             .omakeData)
                         ->savedClock,
                    8);
        mcLastSaveGameDataIndex() =
            static_cast<int32_t>(cell::manager::mcLoadDate);  // sw v1 @0x40112f50 (ptr first)
        std::memcpy(reinterpret_cast<void*>(&mcLoadDate()), &date, 8);
        result = cmd[11];  // re-load @0x40112f58
    }
    return result;
}

// Exact port of mcDeleteGameData (RETAIL MANAGER 0x402D0AE8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C2F80 -- sets the request-done flag 0x40320BCC after the wait
// UPGRADED: mods -- mcDeleteGameData is hookable
inline int32_t mcDeleteGameData(int32_t port, int32_t slot, int32_t saveSlot, int32_t dateInfo) {
    AOM_MOD_HOOK(mcDeleteGameData, port, slot, saveSlot, dateInfo);
    int32_t* cmd = &mcCommand();
    for (int32_t i = 0;;) {  // 0x40112fb8 slot search
        if (*cmd == 0)
            break;
        cmd += 12;
        ++i;
        if (i >= 2) {
            LoaderSysPrintf("getMcReq:\x1b[31m mc req over \x1b[m\n");  // 0x403196F0
            cmd = nullptr;                                              // s0 = 0 — binary continues through PS2 low RAM
            break;
        }
    }
    cmd[1] = port;
    cmd[2] = slot;
    cmd[5] = saveSlot;
    cmd[10] = dateInfo;
    reinterpret_cast<int32_t&>(mcProcessPer()) = 0;
    cmd[0] = ::manager::kMcCmdDeleteGameData;
    ::kernel::iosSendMsg(static_cast<int32_t>(cell::manager::mcMsgQueue), cmd, 1);
    while (*reinterpret_cast<volatile int32_t*>(cmd) != 0) {
        ::kernel::mcHostCallWaitFunc(mcWaitFunc());  // jalr the wait cell
    }
    mcRequestActive() = 1;                                              // request done (retail progress thread)
    return cmd[11];                                                        // result at +0x2c
}

// Exact port of mcLoadOptionData (RETAIL MANAGER 0x402D0BF0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C3078 -- sets the request-done flag 0x40320BCC after the wait
// UPGRADED: mods -- mcLoadOptionData is hookable
inline int32_t mcLoadOptionData(int32_t port, int32_t slot) {
    AOM_MOD_HOOK(mcLoadOptionData, port, slot);
    int32_t* cmd = &mcCommand();
    for (int32_t i = 0;;) {  // 0x401130a0 slot search
        if (*cmd == 0)
            break;
        cmd += 12;
        ++i;
        if (i >= 2) {
            LoaderSysPrintf("getMcReq:\x1b[31m mc req over \x1b[m\n");  // 0x403196F0
            cmd = nullptr;                                              // s0 = 0 — binary continues through PS2 low RAM
            break;
        }
    }
    cmd[1] = port;  // sw s1,4(s0)
    cmd[2] = slot;  // sw s2,8(s0)
    reinterpret_cast<int32_t&>(mcProcessPer()) = 0;
    cmd[0] = ::manager::kMcCmdLoadOptionData;
    ::kernel::iosSendMsg(static_cast<int32_t>(cell::manager::mcMsgQueue), cmd, 1);
    while (*reinterpret_cast<volatile int32_t*>(cmd) != 0) {
        ::kernel::mcHostCallWaitFunc(mcWaitFunc());  // jalr the wait cell
    }
    mcRequestActive() = 1;                                              // request done (retail progress thread)
    return cmd[11];                                                        // result at +0x2c
}

// Exact port of mcFormat (RETAIL MANAGER 0x402D0CD8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C3150 -- clears request-done 0x40320BCC before the progress thread, sets it after
// UPGRADED: mods -- mcFormat is hookable
inline int32_t mcFormat(int32_t port, int32_t slot) {
    AOM_MOD_HOOK(mcFormat, port, slot);
    int32_t* cmd = &mcCommand();
    for (int32_t i = 0;;) {  // 0x40113178 slot search
        if (*cmd == 0)
            break;
        cmd += 12;
        ++i;
        if (i >= 2) {
            LoaderSysPrintf("getMcReq:\x1b[31m mc req over \x1b[m\n");  // 0x403196F0
            cmd = nullptr;                                              // s0 = 0 — binary continues through PS2 low RAM
            break;
        }
    }
    cmd[1] = port;                                                         // sw s1,4(s0)
    cmd[2] = slot;                                                         // sw s2,8(s0)
    mcRequestActive() = 0;                                              // 0x402D0D74
    // 0x402D0D7C (jal delay slot): expected duration 17.0f (0x41880000).
    ::mcProgress() = 17.0f;
    int32_t tid = ::kernel::iosCreateThreadS(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::mcProgressThread), ::kernel::rootPtn,
        0x1000, 0x2f);                 // jal @0x402D0D78, a2 = rootPtn
    ::kernel::iosStartThread(tid, 0);  // jal @0x402D0D84
    reinterpret_cast<int32_t&>(mcProcessPer()) = 0;
    cmd[0] = ::manager::kMcCmdFormat;
    ::kernel::iosSendMsg(static_cast<int32_t>(cell::manager::mcMsgQueue), cmd, 1);
    while (*reinterpret_cast<volatile int32_t*>(cmd) != 0) {
        ::kernel::mcHostCallWaitFunc(mcWaitFunc());  // jalr the wait cell
    }
    mcRequestActive() = 1;                                              // request done (retail progress thread)
    return cmd[11];                                                        // result at +0x2c
}

// Exact port of mcUnformat (RETAIL MANAGER 0x402D0E00)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C3268 -- sets the request-done flag 0x40320BCC after the wait
// UPGRADED: mods -- mcUnformat is hookable
inline int32_t mcUnformat(int32_t port, int32_t slot) {
    AOM_MOD_HOOK(mcUnformat, port, slot);
    int32_t* cmd = &mcCommand();
    for (int32_t i = 0;;) {  // 0x40113290 slot search
        if (*cmd == 0)
            break;
        cmd += 12;
        ++i;
        if (i >= 2) {
            LoaderSysPrintf("getMcReq:\x1b[31m mc req over \x1b[m\n");  // 0x403196F0
            cmd = nullptr;                                              // s0 = 0 — binary continues through PS2 low RAM
            break;
        }
    }
    cmd[1] = port;  // sw s1,4(s0)
    cmd[2] = slot;  // sw s2,8(s0)
    reinterpret_cast<int32_t&>(mcProcessPer()) = 0;
    cmd[0] = ::manager::kMcCmdUnformat;
    ::kernel::iosSendMsg(static_cast<int32_t>(cell::manager::mcMsgQueue), cmd, 1);
    while (*reinterpret_cast<volatile int32_t*>(cmd) != 0) {
        ::kernel::mcHostCallWaitFunc(mcWaitFunc());  // jalr the wait cell
    }
    mcRequestActive() = 1;                                              // request done (retail progress thread)
    return cmd[11];                                                        // result at +0x2c
}

// Exact port of mcDirectFileCreate (RETAIL MANAGER 0x402D0EF8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C3350 -- sets the request-done flag 0x40320BCC after the wait
// UPGRADED: mods -- mcDirectFileCreate is hookable
inline int32_t mcDirectFileCreate(int32_t port, int32_t slot, int32_t filename, int32_t* sizeOut) {
    AOM_MOD_HOOK(mcDirectFileCreate, port, slot, filename, sizeOut);
    int32_t* cmd = &mcCommand();
    for (int32_t i = 0;;) {  // 0x40113388 slot search
        if (*cmd == 0)
            break;
        cmd += 12;
        ++i;
        if (i >= 2) {
            LoaderSysPrintf("getMcReq:\x1b[31m mc req over \x1b[m\n");  // 0x403196F0
            cmd = nullptr;                                              // s0 = 0 — binary continues through PS2 low RAM
            break;
        }
    }
    cmd[1] = port;      // sw s1,4(s0)
    cmd[2] = slot;      // sw s2,8(s0)
    cmd[3] = filename;  // sw s3,12(s0)
    reinterpret_cast<int32_t&>(mcProcessPer()) = 0;
    cmd[0] = ::manager::kMcCmdDirectFileCreate;
    ::kernel::iosSendMsg(static_cast<int32_t>(cell::manager::mcMsgQueue), cmd, 1);
    while (*reinterpret_cast<volatile int32_t*>(cmd) != 0) {
        ::kernel::mcHostCallWaitFunc(mcWaitFunc());  // jalr the wait cell
    }
    mcRequestActive() = 1;                                              // request done (retail progress thread)
    *sizeOut = cmd[6];                                                     // lw @+0x18, sw @0x402D0FDC
    return cmd[11];                                                        // result at +0x2c
}

// Exact port of mcDirectFileDelete (RETAIL MANAGER 0x402D1000)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C3448 -- sets the request-done flag 0x40320BCC after the wait
// UPGRADED: mods -- mcDirectFileDelete is hookable
inline int32_t mcDirectFileDelete(int32_t port, int32_t slot, int32_t filename) {
    AOM_MOD_HOOK(mcDirectFileDelete, port, slot, filename);
    int32_t* cmd = &mcCommand();
    for (int32_t i = 0;;) {  // slot search
        if (*cmd == 0)
            break;
        cmd += 12;
        ++i;
        if (i >= 2) {
            LoaderSysPrintf("getMcReq:\x1b[31m mc req over \x1b[m\n");  // 0x403196F0
            cmd = nullptr;                                              // s0 = 0 — binary continues through PS2 low RAM
            break;
        }
    }
    cmd[1] = port;      // sw s1,4(s0)
    cmd[2] = slot;      // sw s2,8(s0)
    cmd[3] = filename;  // sw s3,12(s0)
    reinterpret_cast<int32_t&>(mcProcessPer()) = 0;
    cmd[0] = ::manager::kMcCmdDirectFileDelete;
    ::kernel::iosSendMsg(static_cast<int32_t>(cell::manager::mcMsgQueue), cmd, 1);
    while (*reinterpret_cast<volatile int32_t*>(cmd) != 0) {
        ::kernel::mcHostCallWaitFunc(mcWaitFunc());  // jalr the wait cell
    }
    mcRequestActive() = 1;                                              // request done (retail progress thread)
    return cmd[11];                                                        // result at +0x2c
}

// Exact port of mcDirectFileWrite (RETAIL MANAGER 0x402D10F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C3530 -- sets the request-done flag 0x40320BCC after the wait
// UPGRADED: mods -- mcDirectFileWrite is hookable
inline int32_t mcDirectFileWrite(int32_t port, int32_t slot, int32_t filename, int32_t buffer, int32_t offset,
                                 int32_t size) {
    AOM_MOD_HOOK(mcDirectFileWrite, port, slot, filename, buffer, offset, size);
    int32_t* cmd = &mcCommand();
    for (int32_t i = 0;;) {  // slot search
        if (*cmd == 0)
            break;
        cmd += 12;
        ++i;
        if (i >= 2) {
            LoaderSysPrintf("getMcReq:\x1b[31m mc req over \x1b[m\n");  // 0x403196F0
            cmd = nullptr;                                              // s0 = 0 — binary continues through PS2 low RAM
            break;
        }
    }
    cmd[1] = port;
    cmd[2] = slot;
    cmd[3] = filename;
    cmd[6] = buffer;
    cmd[9] = offset;
    cmd[7] = size;
    reinterpret_cast<int32_t&>(mcProcessPer()) = 0;
    cmd[0] = ::manager::kMcCmdDirectFileWrite;
    ::kernel::iosSendMsg(static_cast<int32_t>(cell::manager::mcMsgQueue), cmd, 1);
    while (*reinterpret_cast<volatile int32_t*>(cmd) != 0) {
        ::kernel::mcHostCallWaitFunc(mcWaitFunc());  // jalr the wait cell
    }
    mcRequestActive() = 1;                                              // request done (retail progress thread)
    return cmd[11];                                                        // result at +0x2c
}

// Exact port of mcDirectFileRead (RETAIL MANAGER 0x402D1218)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C3648 -- sets the request-done flag 0x40320BCC after the wait
// UPGRADED: mods -- mcDirectFileRead is hookable
inline int32_t mcDirectFileRead(int32_t port, int32_t slot, int32_t filename, int32_t buffer, int32_t offset,
                                int32_t size) {
    AOM_MOD_HOOK(mcDirectFileRead, port, slot, filename, buffer, offset, size);
    int32_t* cmd = &mcCommand();
    for (int32_t i = 0;;) {  // slot search
        if (*cmd == 0)
            break;
        cmd += 12;
        ++i;
        if (i >= 2) {
            LoaderSysPrintf("getMcReq:\x1b[31m mc req over \x1b[m\n");  // 0x403196F0
            cmd = nullptr;                                              // s0 = 0 — binary continues through PS2 low RAM
            break;
        }
    }
    cmd[1] = port;
    cmd[2] = slot;
    cmd[3] = filename;
    cmd[6] = buffer;
    cmd[9] = offset;
    cmd[7] = size;
    reinterpret_cast<int32_t&>(mcProcessPer()) = 0;
    cmd[0] = ::manager::kMcCmdDirectFileRead;
    ::kernel::iosSendMsg(static_cast<int32_t>(cell::manager::mcMsgQueue), cmd, 1);
    while (*reinterpret_cast<volatile int32_t*>(cmd) != 0) {
        ::kernel::mcHostCallWaitFunc(mcWaitFunc());  // jalr the wait cell
    }
    mcRequestActive() = 1;                                              // request done (retail progress thread)
    return cmd[11];                                                        // result at +0x2c
}

// Exact port of mcReqGetDir (RETAIL MANAGER 0x402D1340)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C3760 -- sets the request-done flag 0x40320BCC after the wait
// UPGRADED: mods -- mcReqGetDir is hookable
inline int32_t mcReqGetDir(int32_t port, int32_t slot, int32_t dirname, int32_t buffer, int32_t maxEntries,
                           int32_t entrySize, int32_t countOut) {
    AOM_MOD_HOOK(mcReqGetDir, port, slot, dirname, buffer, maxEntries, entrySize, countOut);
    int32_t* cmd = &mcCommand();
    for (int32_t i = 0;;) {  // slot search
        if (*cmd == 0)
            break;
        cmd += 12;
        ++i;
        if (i >= 2) {
            LoaderSysPrintf("getMcReq:\x1b[31m mc req over \x1b[m\n");  // 0x403196F0
            cmd = nullptr;                                              // s0 = 0 — binary continues through PS2 low RAM
            break;
        }
    }
    cmd[1] = port;
    cmd[2] = slot;
    cmd[3] = dirname;
    cmd[6] = buffer;
    cmd[7] = maxEntries;
    cmd[8] = entrySize;
    cmd[9] = countOut;
    reinterpret_cast<int32_t&>(mcProcessPer()) = 0;
    cmd[0] = ::manager::kMcCmdGetDir;
    ::kernel::iosSendMsg(static_cast<int32_t>(cell::manager::mcMsgQueue), cmd, 1);
    while (*reinterpret_cast<volatile int32_t*>(cmd) != 0) {
        ::kernel::mcHostCallWaitFunc(mcWaitFunc());  // jalr the wait cell
    }
    mcRequestActive() = 1;                                              // request done (retail progress thread)
    return cmd[11];                                                        // result at +0x2c
}

// Exact port of mcGetLastSaveGameDataIndex (PREVIEW MANAGER 0x402C3888)
// UPGRADED: mods -- mcGetLastSaveGameDataIndex is hookable
inline int32_t mcGetLastSaveGameDataIndex(int32_t mcInfo) {
    AOM_MOD_HOOK(mcGetLastSaveGameDataIndex, mcInfo);
    const uintptr_t info = static_cast<uintptr_t>(static_cast<uint32_t>(mcInfo));
    if (mcLastSaveGameDataIndex() != 0) {
        for (int32_t i = 0; i < 10; i++) {
            uintptr_t slot =
                info + offsetof(McMainDataInfo, mcGameDataD8) + static_cast<uintptr_t>(i) * sizeof(McGameData);
            if (reinterpret_cast<const McGameData*>(slot)->valid == 1) {  // valid flag
                int32_t p = mcLastSaveGameDataIndex();  // re-load per hit
                int64_t slotDate, curDate;
                std::memcpy(&slotDate,
                            &reinterpret_cast<const ::gamecore::OmakeStat*>(
                                 reinterpret_cast<const McGameData*>(slot)->omakeData)
                                 ->savedClock,
                            8);
                std::memcpy(&curDate, ::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(p)), 8);
                if (curDate == slotDate)
                    return i;  // beq @0x401138c8
            }
        }
    }
    const McMainDataInfo* const mi = reinterpret_cast<const McMainDataInfo*>(info);
    if (mi->mcGameData40.valid == 0)
        return -1;
    return mi->mcGameData40.lastSlot;
}

inline int32_t sheetFsGetDirectFileSize(int32_t index);
extern int32_t& mcMainNeedCluster;                       // link/link_globals.cpp

// Exact port of initMcManager (RETAIL MANAGER 0x402D1558)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C3908 -- the base card-block count is 225, not 224
// UPGRADED: mods -- initMcManager is hookable
// a0 = the sheet-file list, a1 = the option handler list, a2 = the game handler list; the
// three cells are what the mcManager workers read. mcMainNeedCluster is the card blocks the
// save needs: 225 + each sheet file's 1 KB blocks + (files + 2) / 2.
inline void initMcManager(int32_t* fileTable, int32_t optionList, int32_t gameList) {
    AOM_MOD_HOOK(initMcManager, fileTable, optionList, gameList);
    reinterpret_cast<int32_t&>(mcOptionList()) = optionList;  // 4011393c
    reinterpret_cast<int32_t&>(mcGameList()) = gameList;      // 40113940
    reinterpret_cast<int32_t&>(mcSheetList()) =
        static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(fileTable)));
    int32_t* const need = &::manager::mcMainNeedCluster;
    *need = 225;  // addiu a0,zero,225 @0x402D1578
    int32_t count = 0;
    for (int32_t* e = fileTable; e[0] >= 0; e += 2) {  // 4011394c
        const int32_t size = sheetFsGetDirectFileSize(e[0]);
        const int32_t rounded = (size + 1023 < 0) ? size + 2046 : size + 1023;  // movn
        *need += rounded >> 10;
        ++count;
    }
    *need += (count + 2) / 2;                                                      // 401139c4
    mcListCount() = count + 1;                                                  // 401139bc
    ::kernel::iosCreateMsgQueue(static_cast<int32_t>(cell::manager::mcMsgQueue), static_cast<int32_t>(cell::manager::mcMsgQueueBuffer),
                                1);  // 401139d0
    const int32_t tid =
        ::kernel::iosCreateThread(::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::mcManager),
                                  cell::manager::mcThreadStack, 0x1000, 47);                  // 401139f0
    mcThreadId() = tid;                                                                       // 40113a00
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::mcCommandResult)) = 0;  // 40113a14
    mcCommand() = 0;
    ::kernel::iosStartThread(mcThreadId(),
                             0);  // 40113a48 j
}

// Exact port of mcManager (PREVIEW MANAGER 0x402C27B8)
// UPGRADED: pc_save_ui -- a save is made in a copy, which replaces the card's main file once it is whole
// UPGRADED: mods -- mcManager is hookable
inline void mcManager() {
    AOM_MOD_HOOK(mcManager);
    for (;;) {
        int32_t frame[2];                                                      // sp+0 message, sp+4 info out
        ::kernel::iosRecvMsg(static_cast<int32_t>(cell::manager::mcMsgQueue), &frame[0], 1);  // 40112804
        int32_t* const cmd = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(frame[0])));
        switch (cmd[0]) {
        case ::manager::kMcCmdGetInfo:  // 402c2840
            cmd[11] = ::kernel::iosMcGetInfo(cmd[1], cmd[2], &frame[1]);
            break;
        case ::manager::kMcCmdGetMainDataInfo:
            mcGetMainDataInfoWorker(reinterpret_cast<uint8_t*>(cmd));
            break;  // 402c2858
        case ::manager::kMcCmdSaveGameData:
            if (::kernel::mcHostSaveBegin(&cmd[11])) {
                mcSaveGameDataWorker(reinterpret_cast<uint8_t*>(cmd));
                ::kernel::mcHostSaveEnd(&cmd[11]);
            }
            break;  // 402c2868
        case ::manager::kMcCmdLoadGameData:
            mcLoadGameDataWorker(reinterpret_cast<uint8_t*>(cmd));
            break;  // 402c2878
        case ::manager::kMcCmdDeleteGameData:
            mcDeleteGameDataWorker(reinterpret_cast<uint8_t*>(cmd));
            break;  // 402c2888
        case ::manager::kMcCmdLoadOptionData: {  // 402c2898
            const int32_t port = cmd[1];
            const int32_t slot = cmd[2];
            const int32_t r = ::kernel::iosMcChDir(
                port, slot,
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(cell::manager::mcSaveDirPath)));  // "/BESCES-53326nico/"
            cmd[11] = r;                                                                   // 401128b8 (delay slot)
            if (r != 0)
                break;
            uint8_t* const work =
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::manager::mcWorkBuffer));
            McWork* const mw = reinterpret_cast<McWork*>(work);
            mw->port = port;
            std::strcpy(reinterpret_cast<char*>(work),
                        ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(cell::manager::mcSaveDirName)));  // "BESCES-53326nico"
            mw->slot = slot;
            mw->fileOffset = 1024;
            mw->reserveSize = 1024;
            mw->usedSize = 0;
            const int32_t* h = reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(mcOptionList()));
            cmd[11] = 0;                 // 401128f0 / 4011291c
            for (; h[1] != 0; h += 2) {  // +4 = the load handler
                const int32_t hr =
                    ::kernel::mcHostCallHandler(static_cast<uint32_t>(h[1]), static_cast<int32_t>(cell::manager::mcWorkBuffer));
                cmd[11] = hr;  // 40112904 (delay slot)
                if (hr != 0)
                    break;
            }
            break;
        }
        case ::manager::kMcCmdFormat:
            cmd[11] = ::kernel::iosMcFormat(cmd[1], cmd[2]);
            break;  // 402c2920
        case ::manager::kMcCmdUnformat:
            cmd[11] = ::kernel::iosMcUnformat(cmd[1], cmd[2]);
            break;  // 402c2938
        case ::manager::kMcCmdGetDir:  // 402c2950
            cmd[11] = ::kernel::iosMcGetDir(cmd[1], cmd[2], cmd[3], cmd[6], cmd[7], cmd[8], cmd[9]);
            break;
        case ::manager::kMcCmdDirectFileCreate:
            mcDirectFileCreateWorker(reinterpret_cast<uint8_t*>(cmd));
            break;  // 402c2980
        case ::manager::kMcCmdDirectFileDelete:
            cmd[11] = ::kernel::iosMcDeleteFile(cmd[1], cmd[2],
                                                ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(cmd[3])));
            break;
        case ::manager::kMcCmdDirectFileRead:  // 402c29d0: a3 = cmd[9], t0 = cmd[6]
            cmd[11] = ::kernel::iosMcReadFile(
                cmd[1], cmd[2], ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(cmd[3])),
                ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(cmd[9])), cmd[6], cmd[7]);
            break;
        case ::manager::kMcCmdDirectFileWrite:  // 402c29a8: a3 = cmd[9], t0 = cmd[6]
            cmd[11] = ::kernel::iosMcWriteFile(
                cmd[1], cmd[2], ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(cmd[3])),
                ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(cmd[9])), cmd[6], cmd[7]);
            break;
        default:                                                                      // 9, and cmd[0]-1 >=u 14
            LoaderSysPrintf("mcManager:\x1b[31m op code error %d \x1b[m\n", cmd[0]);  // 0x40319768
            break;
        }
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(frame[0])) = 0;
    }
}

// Exact port of mcGetProcessPer (PREVIEW MANAGER 0x402C3340):
// UPGRADED: mods -- mcGetProcessPer is hookable
inline float mcGetProcessPer() {
    AOM_MOD_HOOK(mcGetProcessPer);
    return mcProcessPer();
}

extern void (*g_mcWaitFunc)();

}  // namespace manager
