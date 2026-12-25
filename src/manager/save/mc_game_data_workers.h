#pragma once

#include <cstdint>
#include <cstring>
#include "mc_game_clear_flag.h"
#include "mc_get_complete_time_attack.h"
#include "mc_main_data_info_struct.h"
#include "../../gamecore/save/omake_stat_struct.h"

extern "C" int32_t sheetFsLanguageCode;

// Exact port of mcLoadGameDataWorker (PREVIEW MANAGER 0x402C23F8)
// Name invented: not in the binary
// UPGRADED: mods -- mcLoadGameDataWorker is hookable
// mcManager's type-4 worker (mcLoadGameData): runs each game handler's load word over slot
// cmd[5]'s game data.
inline void mcLoadGameDataWorker(uint8_t* cmd) {
    AOM_MOD_HOOK(mcLoadGameDataWorker, cmd);
    ::manager::McReq* const req = reinterpret_cast<::manager::McReq*>(cmd);
    int32_t* const result = &req->result;
    const int32_t port = req->port;     // s4
    const int32_t verbose = req->slot;  // s5
    const uint32_t* const list = reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(mcGameList()));

    // 40112448..40112460: the `addiu v1,v1,1` is the plain bne's delay slot, so it counts
    // every handler after a nonzero first one.
    int32_t n = 0;
    if (list[1] != 0) {
        const uint32_t* h = list;
        do {
            h += 2;
            ++n;
        } while (h[1] != 0);
    }
    float stepNum;
    const uint32_t kPoint8 = 0x3F4CCCCCu;
    std::memcpy(&stepNum, &kPoint8, 4);
    const float step = ::vu0::ps2_div(stepNum, static_cast<float>(n));  // 4011248c div.s

    int32_t r = ::kernel::iosMcChDir(
        port, verbose,  // 40112490
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::mcSaveDirPath)));
    *result = r;
    if (r != 0)
        return;

    float* const progress = &mcProcessPer();
    const uint32_t kPoint1 = 0x3DCCCCCCu;
    std::memcpy(progress, &kPoint1, 4);  // 401124b8
    ::manager::McWork* const work =
        ::kernel::ps2mem::ps2ptr<::manager::McWork>(static_cast<std::uint32_t>(cell::manager::mcWorkBuffer));
    const int32_t slot = req->dataSlot;
    work->port = port;
    work->slot = verbose;
    std::strcpy(work->fileName,
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::mcSaveDirName)));
    work->reserveSize = 0x5400;
    work->usedSize = 0;
    work->fileOffset = slot * 0x5800 + 0xC00;

    for (const uint32_t* h = list; h[1] != 0; h += 2) {  // +4 = the load handler
        r = ::kernel::mcHostCallHandler(h[1], static_cast<int32_t>(cell::manager::mcWorkBuffer));
        *result = r;
        if (r != 0)
            return;
        *progress += step;  // 40112530
    }
    *result = 0;  // 4011254c
    *progress = 1.0f;
}

#include <cstdint>
#include <cstring>
#include <vector>

// Exact port of mcSaveGameDataWorker (RETAIL MANAGER 0x402CF6F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C1D30 -- adds game clear / time attack flags to omake data, adds displaymode / language bits to header +0x18
// UPGRADED: mods -- mcSaveGameDataWorker is hookable
// mcManager's type-3 worker (mcSaveGameData): writes slot cmd[5] of the main file, the header,
// and the sheet files.
inline void mcSaveGameDataWorker(uint8_t* cmd) {
    AOM_MOD_HOOK(mcSaveGameDataWorker, cmd);
    ::manager::McReq* const req = reinterpret_cast<::manager::McReq*>(cmd);
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(1008 + 16, 0x10);
    ::manager::McDirEntry* const table = reinterpret_cast<::manager::McDirEntry*>(s_frame);
    int32_t* const count = reinterpret_cast<int32_t*>(s_frame + 1008);

    int32_t* const result = &req->result;
    const int32_t port = req->port;
    const int32_t verbose = req->slot;  // s7
    const char* const kDir =
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::mcSaveDirPath));
    const char* const kMain =
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::mcSaveDirName));
    const uint8_t* const kMagic =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::manager::mcStatMagic));
    float* const progress = &mcProcessPer();
    ::manager::McWork* const work =
        ::kernel::ps2mem::ps2ptr<::manager::McWork>(static_cast<std::uint32_t>(cell::manager::mcWorkBuffer));

    int32_t r = ::kernel::iosMcGetDir(
        port, verbose, static_cast<std::int32_t>(cell::manager::mcSaveDirGlob), 0, 18,  // 40111d98
        static_cast<int32_t>(static_cast<uint32_t>(s_frame)),
        static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(count))));
    *result = r;
    if (r != 0) {
        if (r != 6)
            return;
        *count = 0;                                     // 40111dcc delay slot
        r = ::kernel::iosMcMkDir(port, verbose, kDir);  // 40111dc8
        *result = r;
        if (r != 0)
            return;
    }
    *progress = 0x1.999998p-3f;  // 40111e04 delay slot
    r = ::kernel::iosMcChDir(port, verbose, kDir);
    *result = r;
    if (r != 0)
        return;

    bool found = false;  // 40111e28: the GetDir table scan, inlined
    int32_t mainSize = -1;
    {
        ::manager::McDirEntry* e = table;
        for (int32_t n = *count; n > 0; --n, ++e) {
            if (std::strcmp(kMain, e->name) == 0) {
                found = true;
                mainSize = e->fileSize;
                break;
            }
        }
    }
    if (!found || mainSize != 0x37C00) {
        r = ::kernel::iosMcDeleteFile(port, verbose, kMain);  // 40111e8c
        *result = r;
        if (r != 0 && r != 6)
            return;
        r = ::kernel::iosMcCreateFile(port, verbose, kMain);  // 40111eb8
        *result = r;
        if (r != 0)
            return;
        // 402cf8b8..402cf8dc: iosMcWriteFile(name, s8+8, 0, 0x37C00) with *(s8+8) = 0x402CF6F8,
        // the worker's own address (`sw v0,8(s8)` in the delay slot).
        // UNRECOVERABLE: the other 0x37BFC bytes are EE memory from the worker's frame upward at
        //   the time of the call. CHOICE: zero; every byte the save and load read is rewritten
        //   below, and the type-2 worker rejects a slot whose record lacks the magic.
        static const std::vector<uint8_t> s_prewrite = [] {
            std::vector<uint8_t> v(0x37C00, 0);
            const uint32_t self =
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::mcSaveGameDataWorker);
            std::memcpy(v.data(), &self, 4);
            return v;
        }();
        r = ::kernel::iosMcWriteFile(port, verbose, kMain, s_prewrite.data(), 0, 0x37C00);
        *result = r;
        if (r != 0)
            return;
    }

    *progress = 0x1.999998p-2f;          // 40111f14
    const int32_t slot = req->dataSlot;  // 40111f1c
    ::manager::McMainDataInfo* const info =
        ::kernel::ps2mem::ps2ptr<::manager::McMainDataInfo>(static_cast<std::uint32_t>(req->mainDataInfo));
    ::manager::McGameData* const rec = &info->mcGameDataD8[slot];  // s1
    const int32_t recOffset = 0x800 + slot * 0x5800;               // s5
    uint8_t* const omake = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(req->omakeData));

    std::memset(rec, 0, 152);  // 40111f58
    std::memcpy(&rec->magicTail[8], kMagic + 8, 2);
    std::memcpy(&rec->magic[8], kMagic + 8, 2);
    std::memcpy(rec->magicTail, kMagic, 8);
    std::memcpy(rec->magic, kMagic, 8);
    r = ::kernel::iosMcWriteFile(port, verbose, kMain, rec, recOffset, 152);
    *result = r;
    if (r != 0)
        return;
    work->port = port;  // 40111fb4..40111fd8
    work->slot = verbose;
    std::strcpy(work->fileName, kMain);
    work->reserveSize = 0x5400;
    work->fileOffset = slot * 0x5800 + 0xC00;
    work->usedSize = 0;
    for (const uint32_t* h = reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(mcGameList())); h[0] != 0;
         h += 2) {  // +0 = the save handler
        const int32_t hr = ::kernel::mcHostCallHandler(
            h[0], static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(work))));
        *result = hr;
        if (hr != 0)
            return;
    }
    rec->valid = 1;  // 402cf9e0; rec+0x10 stays 0 from the memset
    std::memcpy(rec->omakeData, omake, 112);
    std::memcpy(&rec->magicTail[8], kMagic + 8, 2);
    std::memcpy(&rec->magic[8], kMagic + 8, 2);
    std::memcpy(rec->magicTail, kMagic, 8);
    std::memcpy(rec->magic, kMagic, 8);
    r = ::kernel::iosMcWriteFile(port, verbose, kMain, rec, recOffset, 152);  // 401120a0
    *result = r;
    if (r != 0)
        return;

    *progress = 0x1.333332p-1f;                              // 401120c8
    ::manager::McGameData* const hdr = &info->mcGameData40;  // 401120d0
    std::memset(hdr, 0, 152);
    std::memcpy(&hdr->magicTail[8], kMagic + 8, 2);
    std::memcpy(&hdr->magic[8], kMagic + 8, 2);
    std::memcpy(hdr->magicTail, kMagic, 8);
    std::memcpy(hdr->magic, kMagic, 8);
    r = ::kernel::iosMcWriteFile(port, verbose, kMain, hdr, 0, 152);  // 40112100
    *result = r;
    if (r != 0)
        return;
    work->port = port;  // 40112120..40112140
    work->slot = verbose;
    std::strcpy(work->fileName, kMain);
    work->reserveSize = 0x400;
    work->fileOffset = 0x400;
    work->usedSize = 0;
    for (const uint32_t* h = reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(mcOptionList())); h[0] != 0;
         h += 2) {  // +0 = the save handler
        const int32_t hr = ::kernel::mcHostCallHandler(
            h[0], static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(work))));
        *result = hr;
        if (hr != 0)
            return;
    }
    // 402cfb40..402cfbb8: the omake flags are set after the header handlers, so only the header
    // copy below carries them.
    if (::manager::mcGetGameClearFlag() != 0 ||
        reinterpret_cast<const ::gamecore::OmakeStat*>(omake)->gameClearCnt > 0) {
        uint64_t v;
        std::memcpy(&v, omake, 8);
        v |= ::manager::kMcOmakeGameClear;
        std::memcpy(omake, &v, 8);
    }
    int32_t ta1 = 0, ta2 = 0;
    ::manager::mcGetCompleteTimeAttack(&ta1, &ta2);
    if (ta1 != 0) {
        uint64_t v;
        std::memcpy(&v, omake, 8);
        v |= ::manager::kMcOmakeTimeAttack1;
        std::memcpy(omake, &v, 8);
    }
    if (ta2 != 0) {
        uint64_t v;
        std::memcpy(&v, omake, 8);
        v |= ::manager::kMcOmakeTimeAttack2;
        std::memcpy(omake, &v, 8);
    }
    hdr->valid = 1;
    hdr->lastSlot = slot;
    std::memcpy(hdr->omakeData, omake, 112);
    uint64_t hdr18;
    std::memcpy(&hdr18, hdr->omakeData, 8);
    hdr18 &= ~(1uLL << ::manager::kMcOmakeDisplayModeShift);
    if ((::kernel::platform::displaymode() ^ 1) < 1) {
        hdr18 |= (1uLL << ::manager::kMcOmakeDisplayModeShift);
    }
    hdr18 &= ~(static_cast<uint64_t>(::manager::kMcOmakeLanguageMask) << ::manager::kMcOmakeLanguageShift);
    const uint32_t lang = static_cast<uint32_t>(sheetFsLanguageCode) & ::manager::kMcOmakeLanguageMask;
    hdr18 |= (static_cast<uint64_t>(lang) << ::manager::kMcOmakeLanguageShift);
    std::memcpy(hdr->omakeData, &hdr18, 8);
    std::memcpy(&hdr->magicTail[8], kMagic + 8, 2);
    std::memcpy(&hdr->magic[8], kMagic + 8, 2);
    std::memcpy(hdr->magicTail, kMagic, 8);
    std::memcpy(hdr->magic, kMagic, 8);
    r = ::kernel::iosMcWriteFile(port, verbose, kMain, hdr, 0, 152);  // 4011220c
    *result = r;
    if (r != 0)
        return;

    *progress = 0x1.999998p-1f;  // 40112234
    const int32_t* sheet = reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(mcSheetList()));
    for (; sheet[0] >= 0; sheet += 2) {  // 40112238
        const char* const name = reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(sheet[1])));
        const int32_t size = ::manager::sheetFsGetDirectFileSize(sheet[0]);  // 40112248
        void* const buf = ::kernel::iosMallocAlign(                          // 40112260, a0 = &rootPtn
            static_cast<int32_t>(::kernel::rootPtn), static_cast<std::size_t>(size), 16);
        bool onCard = false;
        int32_t cardSize = -1;
        {
            ::manager::McDirEntry* e = table;
            for (int32_t n = *count; n > 0; --n, ++e) {
                if (std::strcmp(name, e->name) == 0) {
                    onCard = true;
                    cardSize = e->fileSize;
                    break;
                }
            }
        }
        if (!onCard || cardSize != size) {                                                         // 401122a8..401122b4
            static const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(0x10, 0x10);  // s8+12
            const int32_t& status = *reinterpret_cast<const int32_t*>(s_status);
            ::manager::sheetMgrDirectFileLoad(sheet[0], 0, buf, size, static_cast<int32_t>(s_status));
            while (static_cast<uint32_t>(status - 0xDEAF) >= 2u) {  // 401122d4..4011230c
                ::kernel::waitVscheduler();
            }
            r = ::kernel::iosMcDeleteFile(port, verbose, name);  // 40112318
            *result = r;
            if (r == 0 || r == 6) {
                r = ::kernel::iosMcCreateFile(port, verbose, name);  // 40112340
                *result = r;
                if (r == 0) {
                    *result = ::kernel::iosMcWriteFile(port, verbose, name, buf, 0, size);
                }
            }
        }
        ::kernel::iosFree(buf);  // 40112370
        if (*result != 0)
            return;
    }
    *progress = 1.0f;  // 401123bc
    *result = 0;
}

#include <cstdint>
#include <cstring>

namespace manager {
extern int32_t& mcMainNeedCluster;
}  // link/link_globals.cpp

// Exact port of mcGetMainDataInfoWorker (RETAIL MANAGER 0x402CF130)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C17F8 -- GetDir result 4 reads the directory too; bits 9..11 of the main record +0x18 latch 0x40320BC0/C4/C8
// UPGRADED: mods -- mcGetMainDataInfoWorker is hookable
// mcManager's type-2 worker (mcGetMainDataInfo): reads the card index into cmd[10].
inline void mcGetMainDataInfoWorker(uint8_t* cmd) {
    AOM_MOD_HOOK(mcGetMainDataInfoWorker, cmd);
    ::manager::McReq* const req = reinterpret_cast<::manager::McReq*>(cmd);
    // The frame's GetDir table (18 x 56 bytes) and its count go to iosMcGetDir as 32-bit
    // addresses, so they live in the PS2 arena.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(1008 + 16, 0x10);
    ::manager::McDirEntry* const table = reinterpret_cast<::manager::McDirEntry*>(s_frame);
    int32_t* const count = reinterpret_cast<int32_t*>(s_frame + 1008);

    int32_t* const result = &req->result;
    const int32_t port = req->port;
    const int32_t verbose = req->slot;
    ::manager::McMainDataInfo* const info =
        ::kernel::ps2mem::ps2ptr<::manager::McMainDataInfo>(static_cast<std::uint32_t>(req->mainDataInfo));
    const char* const kDir =
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::mcSaveDirPath));
    const char* const kMagic =
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::mcStatMagic));
    const char* const kMain =
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::mcSaveDirName));
    const int32_t need = ::manager::mcMainNeedCluster;

    int32_t freeClusters = 0;                                          // s8+0
    *count = 0;                                                        // 402cf180 sw zero,4(s8)
    int32_t r = ::kernel::iosMcGetInfo(port, verbose, &freeClusters);  // 40111858
    if (r != 0) {
        *result = r;
        return;
    }
    int32_t mainSize = 0;  // 40111868 sw zero,32(s8)

    r = ::kernel::iosMcGetDir(port, verbose, static_cast<std::int32_t>(cell::manager::mcSaveDirGlob), 0,
                              18,  // 40111894
                              static_cast<int32_t>(static_cast<uint32_t>(s_frame)),
                              static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(count))));
    bool haveDir;
    if (r == 0 || r == 4)  // 402cf1e0..f4
        haveDir = true;
    else if (r == 6)
        haveDir = false;
    else {
        *result = r;
        return;
    }

    info->cardState = ::manager::kMcCardUsable;  // 401118d4
    std::memset(&info->mcGetDir04, 0, 56);
    std::memset(&info->mcGameData40, 0, 152);
    info->mcGameData40.valid = 0;
    info->mcGameData40.lastSlot = -1;
    for (int32_t i = 0; i < 10; ++i) {
        ::manager::McGameData* const rec = &info->mcGameDataD8[i];
        std::memset(rec, 0, 152);
        rec->valid = 0;
        rec->lastSlot = -1;
    }

    if (!haveDir) {  // 40111b58
        info->cardState = (freeClusters < need) ? ::manager::kMcCardNoSpace : ::manager::kMcCardUsable;
        *result = 0;
        return;
    }

    int32_t used = 2;   // s4
    int32_t files = 0;  // s7
    const int32_t* sheet = reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(mcSheetList()));
    for (; sheet[0] >= 0; sheet += 2) {  // 40111944
        const char* const name = ::kernel::ps2mem::ps2ptr<const char>(static_cast<uint32_t>(sheet[1]));
        const ::manager::McDirEntry* e = table;
        int32_t n = *count;
        for (; n > 0; --n, ++e) {
            if (std::strcmp(name, e->name) == 0)
                break;
        }
        if (n > 0) {
            ++files;
            const int32_t size = e->fileSize;
            used += ((size + 1023 < 0) ? size + 2046 : size + 1023) >> 10;
        }
    }
    {
        const ::manager::McDirEntry* e = table;  // 40111a00
        int32_t n = *count;
        for (; n > 0; --n, ++e) {
            if (std::strcmp(kMain, e->name) == 0)
                break;
        }
        if (n > 0) {
            ++files;
            std::memcpy(&info->mcGetDir04, e, 56);  // unaligned ldl/sdl copy
            mainSize = e->fileSize;
            used += ((mainSize + 1023 < 0) ? mainSize + 2046 : mainSize + 1023) >> 10;
        }
    }
    used += (files + 1) / 2;           // 40111ad8..40111af4
    if (freeClusters < need - used) {  // 40111afc slt
        info->cardState = ::manager::kMcCardNoSpace;
        *result = 0;
        return;
    }
    // 40111b20..40111b48 counts to *count with no side effect.
    info->cardState = ::manager::kMcCardUsable;  // 40111b88

    r = ::kernel::iosMcChDir(port, verbose, kDir);  // 40111b94
    *result = r;
    if (r != 0)
        return;

    r = 0;
    if (0 < mainSize) {  // 40111bb0
        ::manager::McGameData* const rec = &info->mcGameData40;
        r = ::kernel::iosMcReadFile(port, verbose, kMain, rec, 0, 152);
        if (r == 0 && (std::strcmp(kMagic, rec->magic) != 0 || std::strcmp(kMagic, rec->magicTail) != 0)) {
            std::memset(rec, 0, 152);
            rec->valid = 0;
            rec->lastSlot = -1;
        }
    }
    *result = r;
    if (r != 0)
        return;
    for (int32_t i = 0; i < 10; ++i) {  // 40111c50
        const int32_t offset = 0x800 + i * 0x5800;
        r = 0;
        if (offset < mainSize) {
            ::manager::McGameData* const rec = &info->mcGameDataD8[i];
            r = ::kernel::iosMcReadFile(port, verbose, kMain, rec, offset, 152);
            if (r == 0 && (std::strcmp(kMagic, rec->magic) != 0 || std::strcmp(kMagic, rec->magicTail) != 0)) {
                std::memset(rec, 0, 152);
                rec->valid = 0;
                rec->lastSlot = -1;
            }
        }
        *result = r;
        if (r != 0)
            return;
    }
    *result = 0;  // 402cf65c
    // 402cf660..6bc: the main record's +0x18 doubleword; each set bit latches its cell to 1.
    const uint64_t flags = info->mcGameData40.omakeFlags;
    if (flags & ::manager::kMcOmakeGameClear)
        mcGameClearFlag() = 1;
    if (flags & ::manager::kMcOmakeTimeAttack1)
        mcCompleteTimeAttack1() = 1;
    if (flags & ::manager::kMcOmakeTimeAttack2)
        mcCompleteTimeAttack2() = 1;
}

#include <cstdint>
#include <cstring>

// Exact port of mcDeleteGameDataWorker (PREVIEW MANAGER 0x402C2588)
// Name invented: not in the binary
// UPGRADED: mods -- mcDeleteGameDataWorker is hookable
//   Memory card file initialization with directory checking
//   87 instructions across 0x40112588-0x401126E4
//   Calls iosMcGetDir, iosMcChDir, memset, iosMcWriteFile to set up save directory
inline int mcDeleteGameDataWorker(uint8_t* arg_obj) {
    AOM_MOD_HOOK(mcDeleteGameDataWorker, arg_obj);
    ::manager::McReq* const req = reinterpret_cast<::manager::McReq*>(arg_obj);
    extern void* memset(void*, int, size_t);

    // Low-4GB arena: stack goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 1136, 0x10);
    uint8_t* const stack = reinterpret_cast<uint8_t*>(s_stack);
    uint32_t* stack_vars = reinterpret_cast<uint32_t*>(stack);
    uint8_t* sp_extra = stack + 128;

    uint32_t reqAddr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(arg_obj));
    uint32_t stackAddr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(stack));
    uint32_t dirTable = stackAddr;

    uint32_t mcPort = static_cast<uint32_t>(req->port);
    uint32_t mcSlot = static_cast<uint32_t>(req->slot);

    // Try to enumerate directory (18 entries max)
    uint32_t dirGlob = cell::manager::mcSaveDirGlob;
    uint32_t dirMode = 0;
    uint32_t maxEntries = 18;
    uint32_t dirOut = dirTable;

    // Adjust sp for call
    uint8_t* call_sp = stack - 1008;
    uint32_t callSpAddr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(call_sp));

    int result = ::kernel::iosMcGetDir(static_cast<int32_t>(mcPort), static_cast<int32_t>(mcSlot),
                                       static_cast<int32_t>(dirGlob), 0, 18, static_cast<int32_t>(dirOut), 0);

    req->result = result;

    if (result != 0) {
        return result;
    }

    // Directory exists, now change to it
    uint32_t dirPath = cell::manager::mcSaveDirPath;
    result = ::kernel::iosMcChDir(static_cast<int32_t>(mcPort), static_cast<int32_t>(mcSlot),
                                  reinterpret_cast<const char*>(static_cast<uintptr_t>(dirPath)));
    req->result = result;

    if (result != 0) {
        return result;
    }

    // Calculate offsets based on arg_obj+0x14
    uint32_t slotIndex = static_cast<uint32_t>(req->dataSlot);
    uint32_t mainDataBase = req->mainDataInfo;

    // s0 = (v0 * 19) << 3 + 216
    // Computed as: s0 = v0 << 2; s0 = s0 + v0; s0 = s0 << 2; s0 = s0 - v0; s0 = s0 << 3
    uint32_t slotRecord = slotIndex << 2;    // v0 * 4
    slotRecord = slotRecord + slotIndex;     // v0 * 5
    slotRecord = slotRecord << 2;            // v0 * 20
    slotRecord = slotRecord - slotIndex;     // v0 * 19
    slotRecord = slotRecord << 3;            // v0 * 152
    slotRecord = slotRecord + mainDataBase;  // base + offset
    slotRecord = slotRecord + 216;           // + 216

    // s1 = (v0 * 11) << 11 + 2048
    uint32_t fileOffset = slotIndex << 1;  // v0 * 2
    fileOffset = fileOffset + slotIndex;   // v0 * 3
    fileOffset = fileOffset << 2;          // v0 * 12
    fileOffset = fileOffset - slotIndex;   // v0 * 11
    fileOffset = fileOffset << 11;         // v0 * 22528
    fileOffset = fileOffset + 2048;        // + 2048

    // Clear the slot buffer (152 bytes)
    memset(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(slotRecord)), 0, 152);

    // Load template data from 0x40319728
    uint8_t* tmpl_addr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::manager::mcStatMagic));
    uint64_t tmpl = *reinterpret_cast<uint64_t*>(tmpl_addr);
    uint16_t tmpl_hw = *reinterpret_cast<uint16_t*>(tmpl_addr + 8);

    ::manager::McGameData* slotData =
        ::kernel::ps2mem::ps2ptr<::manager::McGameData>(static_cast<std::uint32_t>(slotRecord));
    uint32_t fileNameAddr = cell::manager::mcSaveDirName;

    // Set template data
    reinterpret_cast<uint16_t&>(slotData->magicTail[8]) = tmpl_hw;
    reinterpret_cast<uint64_t&>(slotData->magicTail[0]) = tmpl;
    reinterpret_cast<uint64_t&>(slotData->magic[0]) = tmpl;
    reinterpret_cast<uint16_t&>(slotData->magic[8]) = tmpl_hw;

    // Write the file
    result = ::kernel::iosMcWriteFile(
        static_cast<int32_t>(mcPort), static_cast<int32_t>(mcSlot), ::kernel::ps2mem::ps2ptr<const char>(fileNameAddr),
        ::kernel::ps2mem::ps2ptr<void>(slotRecord), static_cast<int32_t>(fileOffset), 152);

    if (result != 0) {
        req->result = result;
        return result;
    }

    // Success
    req->result = 0;
    return 0;
}

#include <cstdint>
#include <cstring>

// Exact port of mcDirectFileCreateWorker (PREVIEW MANAGER 0x402C26E8)
// Name invented: not in the binary
// UPGRADED: mods -- mcDirectFileCreateWorker is hookable
inline int mcDirectFileCreateWorker(uint8_t* arg_obj) {
    AOM_MOD_HOOK(mcDirectFileCreateWorker, arg_obj);
    ::manager::McReq* const req = reinterpret_cast<::manager::McReq*>(arg_obj);
    // Low-4GB arena: stack goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 144, 0x10);
    uint8_t* const stack = reinterpret_cast<uint8_t*>(s_stack);
    uint32_t reqAddr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(arg_obj));
    uint32_t stackAddr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(stack));
    uint32_t dirTable = stackAddr;

    // Get filename pointer from arg_obj+0xC
    uint32_t filename_ptr = req->fileName;

    // Calculate length and allocate stack space
    size_t len = std::strlen(::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(filename_ptr)));
    size_t alloc_size = (len + 16) & ~0xF;  // Round up to 16 bytes

    uint8_t* temp_path = stack - alloc_size;
    uint32_t sp_temp = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(temp_path));

    // Copy the filename to temp buffer
    std::strcpy(reinterpret_cast<char*>(temp_path),
                ::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(filename_ptr)));

    // Find last '/' in the path
    char* last_slash = std::strrchr(reinterpret_cast<char*>(temp_path), '/');

    if (last_slash != nullptr) {
        // Null-terminate at the slash to get directory path
        *last_slash = '\0';

        uint32_t dev = static_cast<uint32_t>(req->port);
        uint32_t path = static_cast<uint32_t>(req->slot);

        // Create directory
        ::kernel::iosMcMkDir(static_cast<int32_t>(dev), static_cast<int32_t>(path),
                             ::kernel::ps2mem::ps2ptr<const char>(sp_temp));
    }

    // Create the file
    uint32_t dev = static_cast<uint32_t>(req->port);
    uint32_t path = static_cast<uint32_t>(req->slot);
    uint32_t filename = req->fileName;

    int result = ::kernel::iosMcCreateFile(static_cast<int32_t>(dev), static_cast<int32_t>(path),
                                           ::kernel::ps2mem::ps2ptr<const char>(filename));
    req->result = result;

    // Get directory info
    uint8_t* dirTablePtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(dirTable));
    result =
        ::kernel::iosMcGetDir(static_cast<int32_t>(dev), static_cast<int32_t>(path), static_cast<int32_t>(filename), 0,
                              1, static_cast<int32_t>(dirTable), static_cast<int32_t>(dirTable + 64));

    // Read the results and store in arg_obj+0x18
    uint32_t dirCount = *reinterpret_cast<uint32_t*>(dirTablePtr + 64);
    const ::manager::McDirEntry* const dirEntry = reinterpret_cast<const ::manager::McDirEntry*>(dirTablePtr);
    uint32_t size = static_cast<uint32_t>(dirEntry->fileSize);

    // v0 ^= 1; if (v0) v1 = 0
    dirCount ^= 1;
    if (dirCount != 0) {
        size = 0;
    }

    req->fileSize = size;

    return 0;
}
