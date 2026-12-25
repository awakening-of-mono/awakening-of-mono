#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../../kernel/isys/sheet_header_struct.h"
#include "sheet_stream_desc_struct.h"
#include <cstring>                      // strchr/strlen/strcmp/memset — the four EE-ELF library
                                        // imports sheetFsLoadIndexTables calls (resolved by reloc NAME:
                                        // their preview addresses are build-dependent)
#include "../nico/create_script_obj.h"  // createScriptObj
#include "../particle/particle.h"
#include "../../kernel/io/file_backend.h"        // kernel::iosCdStRead (0x40000498) — CD/IOP host equiv
#include "../../kernel/memory/ios_malloc.h"      // kernel::iosMallocAlign (0x40003848) — sheetFsLoadIndexTables
#include "../../kernel/thread/thread_backend.h"  // kernel::iosSleepThread
#include "sheet_request_struct.h"
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2lowp — sub-64KB low-RAM shadow,
                                             // needed by sheetFileGetDataAdrs(0) below
#include "../window/window_class_struct.h"

extern "C" void aomcc_sheet_execCompletionCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1);

namespace gamecore {
extern int DldSysUndefSymbol;
}  // *(DldSysUndefSymbol), link_globals.cpp

namespace manager {

inline void SetScriptObjDeleteCallBackFunc(uint8_t* scriptObj, uint32_t func, uint32_t data);

#include "../effects/fs_effect_param_sheet_seg.h"

// Exact port of AddObjectManagerSheetWorkSize (PREVIEW MANAGER 0x4027EF30):

#include "../ui/sheet_menu_create.h"

// Exact port of sheetWait (RETAIL MANAGER 0x402E5A38)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D7DB8 -- raises the servicer's wake flag and sleeps instead of polling the sheet semaphore
// The flag is the waker's (sheetServicerSchedulerTask).
inline void sheetWait() {
    sheetServicerWakeRequest() = 1;  // 402e5a3c..48
    ::kernel::iosSleepThread();      // 402e5a50 j
}

// Exact port of sheetFsDataRead (RETAIL MANAGER 0x402E2DE0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D4B80 -- a tail call to iosCdStRead, no sheetWait
// UPGRADED: mods -- sheetFsDataRead is hookable
inline void sheetFsDataRead(int stream /*sectorOffset: dead in the binary*/, void* buffer, int byteCount) {
    AOM_MOD_HOOK(sheetFsDataRead, stream, buffer, byteCount);
    kernel::iosCdStRead(buffer, byteCount);
}

// Exact port of sheetFsSkipRead (RETAIL MANAGER 0x402E2E00)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D4BA0 -- a tail call to iosCdStSkip, no sheetWait
// UPGRADED: mods -- sheetFsSkipRead is hookable
inline void sheetFsSkipRead(int a0 /*sectorOffset: dead in the binary*/,
                            int byteCount) {  // BYTES: iosCdStSkip is `readPos += (u32)a0`
    AOM_MOD_HOOK(sheetFsSkipRead, a0, byteCount);
    kernel::iosCdStSkip(byteCount);
}

// Exact port of sheetFsSectorAlignSkip (RETAIL MANAGER 0x402E2E18)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D4BC0 -- a tail call to iosCdStSectorAlignSkip, no sheetWait
// UPGRADED: mods -- sheetFsSectorAlignSkip is hookable
inline void sheetFsSectorAlignSkip() {
    AOM_MOD_HOOK(sheetFsSectorAlignSkip);
    kernel::iosCdStSectorAlignSkip();
}

// Exact port of sheetFsLoadBootData (PREVIEW MANAGER 0x402D4BE0)
// UPGRADED: mods -- sheetFsLoadBootData is hookable
inline void sheetFsLoadBootData(void (*callback)(int, int)) {
    AOM_MOD_HOOK(sheetFsLoadBootData, callback);
    kernel::iosCdStStart(sheetBootHeader());  // 0x40124bf0 lw / 0x40124bf8 jal
    aomcc_sheet_execCompletionCallback(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(callback)), 0, 0);
    kernel::iosCdStStop();  // 0x40124c14 j (tail call)
}

// Exact port of sheetFsLoadDirectFile (RETAIL MANAGER 0x402E2A70)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D4920 -- no sheetWait after either read
// UPGRADED: mods -- sheetFsLoadDirectFile is hookable
inline void sheetFsLoadDirectFile(std::int32_t fileIndex, std::int32_t byteOffset, void* dest, std::int32_t size) {
    AOM_MOD_HOOK(sheetFsLoadDirectFile, fileIndex, byteOffset, dest, size);
    const std::int32_t* table =
        reinterpret_cast<const std::int32_t*>(static_cast<std::uintptr_t>(sheetDirectFileTable()));  // 40124958 lw v0
    const std::int32_t baseLsn = table[fileIndex * 2];  // 4012492c sll / 4012496c lw

    // 4012495c slti / 40124960 movn / 40124968 sra: sector = byteOffset / 2048 rounded TOWARD
    // ZERO.  The `addiu t1,a1,2047` bias is the compiler's standard fix-up for a negative
    // dividend in front of an ARITHMETIC right shift; reproduce it, do not "simplify" it to >>.
    const std::int32_t biased = (byteOffset < 0) ? (byteOffset + 2047) : byteOffset;
    const std::int32_t sector = biased >> 11;
    const std::int32_t within = byteOffset - (sector << 11);  // 40124970 sll / 40124974 subu

    kernel::iosCdStStart(baseLsn + sector);  // 40124978 jal, a0 = t0 + a0

    if (within != 0) {  // 4012498c beq s0,zero
        std::uint8_t skip[2048];
        kernel::iosCdStRead(skip, within);  // 4012499c jal, a0=sp a1=s0
    }

    kernel::iosCdStRead(dest, size);  // 401249b4 jal, a0=s3 a1=s2
    kernel::iosCdStStop();            // 401249c4 jal
}

// Exact port of sheetFsLoadIndexTables (RETAIL MANAGER 0x402E2088)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D40E8 -- language-indexed rows are 40 bytes, not 8
// UPGRADED: mods -- sheetFsLoadIndexTables is hookable
// This is the whole body of sheetFsInit: the NICO.DAT index
inline void sheetFsLoadIndexTables() {
    AOM_MOD_HOOK(sheetFsLoadIndexTables);
    // Every allocation below is an iosMallocAlign block inside the low-4GB ps2mem arena, so the 32-bit
    // cells that hold them truncate losslessly.
    using ::kernel::ps2mem::ps2ptr;
    const ::kernel::Partition ptn = ::kernel::rootPtn;

    std::int32_t* const gBootHdr = &sheetBootHeader();                                    // 0xA378
    std::int32_t* const gHdrPair = &sheetRootHeader();                                    // 0xA380
    std::int32_t* const gDefCount = &sheetSegDefCount();                                  // 0xA388
    std::int32_t* const gDefNames = &sheetSegDefNames();                                  // 0xA38C
    std::int32_t* const gDefTable = &sheetSegDefTable();                                  // 0xA390
    std::int32_t* const gFileCount = &sheetMapCount();                                    // 0xA398 (+4 = 0xA39C table)
    std::int32_t* const gFileIndex = reinterpret_cast<std::int32_t*>(&sheetFileIndex());  // 0xA370
    std::int32_t* const gTable0 = &sheetAdpcmIntCount();                                  // 0xA3A0 (+4 = 0xA3A4 table)
    std::int32_t* const gDirect = &sheetDirectFileCount();                                // 0xA3A8 (+4 = 0xA3AC table)
    std::int32_t* const gSpecial = &sheetSpecialFs();                                     // 0xA3B0 (+4 = 0xA3B4 table)
    std::int32_t* const gTexSegBuf = reinterpret_cast<std::int32_t*>(&stageTexSegTable());  // 0xA368
    std::int32_t* const gTexSegCnt = &stageTexSegCount();                                   // 0xA36C

    ::kernel::iosCdStStart(0);
    ::kernel::iosCdStRead(gBootHdr, 8);
    ::kernel::iosCdStRead(gHdrPair, 8);
    ::kernel::iosCdStRead(gDefCount, 4);

    std::int32_t nameBlobSize = 0;  // sp+0
    ::kernel::iosCdStRead(&nameBlobSize, 4);
    void* const nameBlob =
        ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(nameBlobSize)), 16);
    *gDefNames = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(nameBlob)));
    ::kernel::iosCdStRead(nameBlob, nameBlobSize);

    void* const defTable =
        ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(*gDefCount * 28)), 16);
    *gDefTable = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(defTable)));

    if (*gDefCount > 0) {
        std::int32_t i = 0;
        std::int32_t defOff = 0;
        do {
            // The name blob is a run of NUL-terminated strings; the i-th name is found by
            // walking i terminators from the front — O(n^2), and faithful (401241e0..f0).
            const char* name =
                reinterpret_cast<const char*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(*gDefNames)));
            std::int32_t* const e =
                reinterpret_cast<std::int32_t*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(*gDefTable)) + defOff);
            if (i > 0) {
                for (std::int32_t k = i; k != 0; --k)
                    name = std::strchr(name, 0) + 1;
            }
            e[0] = static_cast<std::int32_t>(
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(const_cast<char*>(name))));

            ::kernel::iosCdStRead(&e[1], 4);
            void* const pA =
                ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(e[1] * 2)), 4);
            e[2] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(pA)));
            ::kernel::iosCdStRead(pA, e[1] * 2);
            ::kernel::iosCdStRead(&e[3], 4);
            ::kernel::iosCdStRead(&e[4], 4);

            std::int32_t pB = 0;
            if (e[3] != 0)
                pB = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                    ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(e[3] * 8)), 4))));
            e[5] = pB;
            if (e[3] > 0) {
                std::int32_t k = 0;
                do {
                    ::kernel::iosCdStRead(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(e[5])) + k * 8, 8);
                    ++k;
                } while (k < e[3]);
            }

            // The language-indexed table: one 40-byte row (5 languages x {sector, size}) per entry.
            const std::int32_t countC = e[4];
            std::int32_t pC = 0;
            if (countC != 0)
                pC = static_cast<std::int32_t>(
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(
                        ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(countC * 40)), 4))));  // 402e2264
            e[6] = pC;
            if (countC > 0) {
                std::int32_t k = 0;
                do {
                    ::kernel::iosCdStRead(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(e[6])) + k * 40,
                                          40);  // 402e229c
                    ++k;
                } while (k < e[4]);
            }

            ++i;
            defOff += 28;
        } while (i < *gDefCount);
    }

    std::int32_t fileCount = 0;  // sp+4
    ::kernel::iosCdStRead(&fileCount, 4);
    *gFileCount = fileCount;

    gFileCount[1] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(fileCount * 40)), 16))));

    *gFileIndex = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(fileCount * 12)), 16))));

    std::int32_t processed = 0;
    if (fileCount > 0) {
        std::int32_t idxOff = 0;
        std::int32_t entOff = 0;
        do {
            std::int32_t* const e = reinterpret_cast<std::int32_t*>(
                ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(gFileCount[1])) + entOff);
            std::int32_t blobSize = 0;  // sp+8
            ::kernel::iosCdStRead(&blobSize, 4);
            void* const blob =
                ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(blobSize)), 4);
            e[0] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(blob)));
            ::kernel::iosCdStRead(blob, blobSize);
            ::kernel::iosCdStRead(&e[1], 4);
            ::kernel::iosCdStRead(&e[2], 4);
            ::kernel::iosCdStRead(&e[3], 4);
            e[4] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(e[1] * 8)), 16))));
            e[5] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(e[1] * 8)), 16))));
            e[6] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(e[2] * 8)), 16))));
            e[7] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(e[2] * 8)), 16))));
            e[8] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(e[3] * 8)), 16))));
            e[9] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(e[3] * 8)), 16))));

            if (e[1] > 0) {
                std::int32_t k = 0;
                do {
                    ::kernel::iosCdStRead(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(e[4])) + k * 8, 8);
                    ++k;
                } while (k < e[1]);
            }
            if (e[1] > 0) {
                std::int32_t k = 0;
                do {
                    ::kernel::iosCdStRead(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(e[5])) + k * 8, 8);
                    ++k;
                } while (k < e[1]);
            }
            if (e[2] > 0) {
                std::int32_t k = 0;
                do {
                    ::kernel::iosCdStRead(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(e[6])) + k * 8, 8);
                    ++k;
                } while (k < e[2]);
            }
            if (e[2] > 0) {
                std::int32_t k = 0;
                do {
                    ::kernel::iosCdStRead(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(e[7])) + k * 8, 8);
                    ++k;
                } while (k < e[2]);
            }
            if (e[3] > 0) {
                std::int32_t k = 0;
                do {
                    ::kernel::iosCdStRead(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(e[8])) + k * 8, 8);
                    ++k;
                } while (k < e[3]);
            }
            if (e[3] > 0) {
                std::int32_t k = 0;
                do {
                    ::kernel::iosCdStRead(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(e[9])) + k * 8, 8);
                    ++k;
                } while (k < e[3]);
            }

            std::int32_t* const idx =
                reinterpret_cast<std::int32_t*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(*gFileIndex)) + idxOff);
            idx[0] = e[0];
            ::kernel::iosCdStRead(&idx[1], 4);

            void* const sub =
                ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(idx[1] * 12)), 16);
            idx[2] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(sub)));
            ::kernel::iosCdStRead(sub, idx[1] * 12);

            ++processed;
            idxOff += 12;
            entOff += 40;
        } while (processed < fileCount);
    }

    ::kernel::iosCdStRead(gTable0, 4);
    gTable0[1] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(gTable0[0] * 8)), 16))));
    if (gTable0[0] > 0) {
        std::int32_t k = 0;
        do {
            ::kernel::iosCdStRead(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(gTable0[1])) + k * 8, 8);
            ++k;
        } while (k < gTable0[0]);
    }

    ::kernel::iosCdStRead(gDirect, 4);
    gDirect[1] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(gDirect[0] * 8)), 16))));
    if (gDirect[0] > 0) {
        std::int32_t k = 0;
        do {
            ::kernel::iosCdStRead(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(gDirect[1])) + k * 8, 8);
            ++k;
        } while (k < gDirect[0]);
    }

    std::int32_t specialCount = 0;  // sp+12
    ::kernel::iosCdStRead(&specialCount, 4);
    *gSpecial = specialCount;
    if (specialCount != 0) {
        gSpecial[1] = static_cast<std::int32_t>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(
                ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(specialCount * 12)), 16))));
        std::int32_t nameBytes = 0;  // sp+16
        ::kernel::iosCdStRead(&nameBytes, 4);
        void* const names =
            ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(nameBytes)), 16);
        ::kernel::iosCdStRead(names, nameBytes);
        std::uint8_t* cur = static_cast<std::uint8_t*>(names);

        if (specialCount > 0) {
            std::int32_t n = 0;
            std::int32_t off = 0;
            do {
                std::int32_t* const se = reinterpret_cast<std::int32_t*>(
                    ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(gSpecial[1])) + off);
                se[0] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cur)));
                cur += std::strlen(reinterpret_cast<const char*>(cur)) + 1;
                ++n;
                off += 12;
            } while (n < specialCount);
        }
        if (specialCount > 0) {
            std::int32_t n = 0;
            std::int32_t off = 0;
            do {
                std::int32_t* const se = reinterpret_cast<std::int32_t*>(
                    ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(gSpecial[1])) + off);
                ::kernel::iosCdStRead(&se[1], 4);
                std::int32_t bytes = 0;  // sp+20
                ::kernel::iosCdStRead(&bytes, 4);
                void* const p =
                    ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(bytes)), 4);
                se[2] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p)));
                ::kernel::iosCdStRead(p, bytes);
                ++n;
                off += 12;
            } while (n < specialCount);
        }
    }

    ::kernel::iosCdStStop();

    // Locate the "stagetexseg_def" segment definition and reserve its zeroed slot array.
    if (*gDefCount > 0) {
        std::int32_t n = 0;
        std::int32_t off = 0;
        do {
            std::int32_t* const e =
                reinterpret_cast<std::int32_t*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(*gDefTable)) + off);
            off += 28;
            if (std::strcmp(reinterpret_cast<const char*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(e[0]))),
                            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(
                                cell::manager::sheetStageTexSegDefName))) == 0) {  //   section 10
                *gTexSegCnt = e[1];
                void* const slots =
                    ::kernel::iosMallocAlign(ptn, static_cast<std::size_t>(static_cast<std::uint32_t>(e[1] * 8)), 16);
                *gTexSegBuf =
                    static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(slots)));
                std::memset(slots, 0, static_cast<std::size_t>(static_cast<std::uint32_t>(*gTexSegCnt * 8)));
                break;
            }
            ++n;
        } while (n < *gDefCount);
    }
}

// Exact port of sheetFsInit (PREVIEW MANAGER 0x402D49F0)
// UPGRADED: mods -- sheetFsInit is hookable
inline void sheetFsInit() {
    AOM_MOD_HOOK(sheetFsInit);
    const char* const mergeDataFile = ::kernel::IosGetMergeDataFileName();

    ::kernel::iosCdStInit(mergeDataFile);

    sheetFsLoadIndexTables();  // 40124a0c j 0x402D40E8
}

inline void sheetFsLoadRootSegment(void (*callback)(int, int));

// Exact port of sheetFileLoadRootSegment (PREVIEW MANAGER 0x402D5FD8)
// UPGRADED: mods -- sheetFileLoadRootSegment is hookable
inline void sheetFileLoadRootSegment(std::int32_t ptn, std::int32_t completion) {
    AOM_MOD_HOOK(sheetFileLoadRootSegment, ptn, completion);
    sheetFileCompletion() = completion;  // 0xA3CC
    sheetFilePtn() = ptn;                // 0xA3D0
    sheetFsLoadRootSegment(reinterpret_cast<void (*)(int, int)>(static_cast<std::uintptr_t>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::sheetFsLoadRootSegmentDone))));
}

// Exact port of sheetFileLoadBootData (PREVIEW MANAGER 0x402D6010)
// UPGRADED: mods -- sheetFileLoadBootData is hookable
inline void sheetFileLoadBootData(std::int32_t ptn, std::int32_t callbackA3E0, std::int32_t callbackA3DC,
                                  std::int32_t callbackA3E4) {
    AOM_MOD_HOOK(sheetFileLoadBootData, ptn, callbackA3E0, callbackA3DC, callbackA3E4);
    sheetBootCallbackA() = callbackA3E0;
    sheetBootCallbackB() = callbackA3DC;
    sheetBootCallbackC() = callbackA3E4;
    sheetFilePtn() = ptn;  // 0xA3D0
    sheetFsLoadBootData(reinterpret_cast<void (*)(int, int)>(static_cast<std::uintptr_t>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::sheetFileBootDataCallback))));
}

// Exact port of sheetMgrInit (RETAIL MANAGER 0x402E5958)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D7920 -- no resolve group to initialise; the resolve lists are .data words
// UPGRADED: mods -- sheetMgrInit is hookable
// UPGRADED: terrain_far -- more request records than the PS2's 320 while Terrain Distance or Terrain Detail is above 0
inline void sheetMgrInit() {
    AOM_MOD_HOOK(sheetMgrInit);
    using ::kernel::ps2mem::ps2ptr;

    // 402e595c a0=1 / 402e5960 a1=1 / 402e5970 (delay slot) a2=0. The host takes two: a2 is never
    // read by 0x40000A60 (arity note at kernel/thread/thread_backend.h), so nothing is dropped.
    const int32_t sema = ::kernel::iosCreateSema(1, 1);  // 402e596c jal

    sheetMgrSema() = sema;  // 402e597c

    // --- free-record pool: 320 records of 48 bytes, link word at +0x2C ---
    const uint32_t recordBase = cell::manager::sheetMgrRecords;  // 402e5980
    SheetRequest* const records = ps2ptr<SheetRequest>(recordBase);
    int32_t counter = 318;                                          // 402e598c addiu a1,zero,318
    uint32_t nextRec = recordBase + 15312;                          // 402e5984 a0 = record[319]
    do {                                                            // 402e5988 v0 = rec[318]+0x2C
        --counter;                                                  // 402e5990 addiu a1,a1,-1
        records[counter + 1].next = static_cast<int32_t>(nextRec);  // 402e5994 sw a0,0(v0); 402e5998 v0 -= 48
        nextRec -= 48;                                              // 402e59a8 addiu a0,a0,-48
                                                                    //   (delay slot of a PLAIN
                                                                    //   bgez -- always executes,
                                                                    //   incl. the exit pass; a0
                                                                    //   is dead afterwards)
    } while (counter >= 0);  // 402e59a4 bgez a1

    int32_t* const freeList = reinterpret_cast<int32_t*>(&sheetReqFreeHead());  // 402e59bc
    freeList[1] = static_cast<int32_t>(recordBase + 15312);                     // 402e59c4 sw t1,4(v0) tail
    records[319].next = 0;                                                      // 402e59cc record[319]+0x2C
    freeList[0] = static_cast<int32_t>(recordBase);                             // 402e59d4 sw v1,0(v0) head
    sheetReqPoolForTerrain();

    const int32_t servicer = ::kernel::iosCreateThread(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::sheetRequestServicerThread),
        cell::manager::sheetServicerStack, 0x8000, 43);  // 402e59c0..e0 (t0 dead)
    // 402e59fc is the delay slot of the iosStartThread jal: the record is stored before the
    // thread starts, and the servicer's prologue (it outranks the caller) runs inside the start.
    sheetServicerThreadId() = servicer;     // 402e59fc sw v0,-8120(v1)
    ::kernel::iosStartThread(servicer, 0);  // 402e59f8 jal
    if (sheetServicerStarted() == 0) {      // 402e5a00/04 bnel
        do {
            ::kernel::waitVscheduler();  // 402e5a10 jal
        } while (sheetServicerStarted() == 0);  // 402e5a18/1c
    }
}

// Exact port of fsEffectCreateSetScriptSheetSeg (RETAIL MANAGER 0x4020DA60)
// UPGRADED: mods -- fsEffectCreateSetScriptSheetSeg is hookable
inline void* fsEffectCreateSetScriptSheetSeg(int32_t a0 /* a0: dead, never read */, void* passThrough,
                                             uint32_t* scriptSheetPtr) {
    AOM_MOD_HOOK(fsEffectCreateSetScriptSheetSeg, a0, passThrough, scriptSheetPtr);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(scriptSheetPtr));
    const uint32_t packedRef = *ps2ptr<uint32_t>(ref);
    const uint32_t offset = packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t segment = offset != 0 ? *ps2ptr<uint32_t>(ref - offset) : 0u;
    // 4020daa4 `lw v1,0x5094(v0)`: the reloc names DldSysUndefSymbol (retail skew +0x30).
    uint32_t groupData = 0;
    if (segment != 0 && segment != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
        groupData = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(segment)->dataAdrs +
                    ((packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(segment)->type->recordSize;
    if (groupData == 0)
        return nullptr;

    const int32_t effectObj =
        createScriptObj(static_cast<int32_t>(::kernel::name_registry::handleOf(
                            ::kernel::name_registry::fn::manager::fsEffectScriptFiber)),
                        static_cast<int32_t>(groupData), static_cast<int32_t>(::kernel::rootPtn), 0x1800, 0, 8,
                        static_cast<int32_t>(reinterpret_cast<uintptr_t>(passThrough)), 0);
    if (effectObj != 0)
        SetScriptObjDeleteCallBackFunc(
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(effectObj))),
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::fsEffectInstallReset), groupData);
    return reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(effectObj)));
}

// Exact port of fsEffectCreateSetScriptWithPlayMode (RETAIL MANAGER 0x4020DB40)
// UPGRADED: mods -- fsEffectCreateSetScriptWithPlayMode is hookable
inline void* fsEffectCreateSetScriptWithPlayMode(int32_t a0 /* a0: dead, never read */, int32_t passThrough,
                                                 int32_t scriptData, int32_t playMode) {
    AOM_MOD_HOOK(fsEffectCreateSetScriptWithPlayMode, a0, passThrough, scriptData, playMode);
    const int32_t rootPtn = ::kernel::rootPtn;  // 4020db48/4020db4c

    // 4020db74: iosMallocAlign(rootPtn, size = 8, alignment = 16).
    void* block = ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(rootPtn), 8, 16);
    int32_t* blockWords = reinterpret_cast<int32_t*>(block);
    blockWords[1] = playMode;    // 4020db7c
    blockWords[0] = scriptData;  // 4020db84

    int32_t effectObj =
        createScriptObj(static_cast<int32_t>(::kernel::name_registry::handleOf(
                            ::kernel::name_registry::fn::manager::fsEffectPlayModeFiber)),  // 4020db80/4020db8c
                        static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(block))),  // 4020db90
                        rootPtn,                                                                          // 4020db88
                        0x1800,                                                                           // 4020db98
                        0,                                                                                // 4020db9c
                        8,                                                                                // 4020dba0
                        passThrough,                                                                      // 4020db94
                        0);                                                                               // 4020dba8

    if (effectObj != 0) {  // 4020dbbc
        SetScriptObjDeleteCallBackFunc(
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(effectObj))),  // 4020dbc0
            ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::fsEffectInstallReset),  // 4020dbac/4020dbb4
            static_cast<uint32_t>(scriptData));                               // 4020dbb8
    }

    return reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(effectObj)));  // 4020dbcc
}

// Exact port of sheetMgrGetClock (RETAIL MANAGER 0x402E6698), 54 instructions,
// UPGRADED: mods -- sheetMgrGetClock is hookable
inline void sheetMgrGetClock(int32_t segmentIndex, uint32_t statusAddr) {
    AOM_MOD_HOOK(sheetMgrGetClock, segmentIndex, statusAddr);
    const int32_t semaId = sheetMgrSema();  // 402e66ac
    ::kernel::iosWaitSema(semaId);          // 402e66bc jal WaitSema

    uint32_t* const poolHead = &sheetReqFreeHead();  // 402e66c8
    uint32_t* const poolTail = &sheetReqFreeTail();
    const uint32_t node = *poolHead;  // 402e66cc
    SheetRequest* const nodeObj = ::kernel::ps2mem::ps2ptr<SheetRequest>(node);

    if (node != 0) {                                                 // 402e66d0
        const uint32_t next = static_cast<uint32_t>(nodeObj->next);  // 402e66d8
        *poolHead = next;   // 402e66e0 -- delay slot of a PLAIN bne, always runs
        if (next == 0) {    // 402e66dc
            *poolTail = 0;  // 402e66e4
        }
    } else {
        ::kernel::iosJumpRecoverPoint("getSheetMgrReqEmpty: req over\n");  // 402e66f4
    }

    nodeObj->flags &= ~1;  // 402e670c / 402e6714

    nodeObj->opcode = ::manager::kSheetReqGetClock;               // 402e671c
    nodeObj->arg0 = segmentIndex;                                 // 402e6720
    nodeObj->status = static_cast<int32_t>(statusAddr);           // 402e6728 -- delay slot of a
                                                                  // PLAIN beq, always runs
    if (statusAddr != 0) {                                        // 402e6724
        *::kernel::ps2mem::ps2ptr<int32_t>(statusAddr) = 0xDEAD;  // 402e672c/6730
    }
    nodeObj->next = 0;  // 402e6734

    uint32_t* const queueHead = ::kernel::ps2mem::ps2ptr<uint32_t>(cell::manager::sheetReqQueue4Head);  // 402e6710/6718
    uint32_t* const queueTail = ::kernel::ps2mem::ps2ptr<uint32_t>(cell::manager::sheetReqQueue4Tail);
    const uint32_t tail = *queueTail;  // 402e6738
    if (tail == 0) {                   // 402e673c beql
        *queueHead = node;             // 402e6740 -- likely delay slot, TAKEN path only
    } else {
        ::kernel::ps2mem::ps2ptr<SheetRequest>(tail)->next = static_cast<int32_t>(node);  // 402e6744
    }
    *queueTail = node;  // 402e6748

    // 402e674c re-reads the semaphore id, then 402e6764 leaves by TAIL `j SignalSema`.
    ::kernel::iosSignalSema(sheetMgrSema());
}

// Exact port of sheetFileGetDataAdrs (PREVIEW MANAGER 0x402d5f58):
// UPGRADED: mods -- sheetFileGetDataAdrs is hookable
inline int sheetFileGetDataAdrs(int loadArg) {
    AOM_MOD_HOOK(sheetFileGetDataAdrs, loadArg);
    // Load base pointer from context+4 → field+0x10
    const int32_t filePtr =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<SheetFileLoadArg>(static_cast<uint32_t>(loadArg))->sheet);
    int32_t recordAddr =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(filePtr))->dataAdrs);

    if (recordAddr != 0) {
        // Compute offset: stride * index + base
        // stride = *(context+4 → field+8 → field+0xc)
        // index = *(context+8)
        const int32_t t = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(filePtr))->type.addr);
        const int32_t stride =
            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<uint32_t>(t))->recordSize);
        const int32_t index = ::kernel::ps2mem::ps2ptr<SheetFileLoadArg>(static_cast<uint32_t>(loadArg))->index;
        recordAddr = stride * index + recordAddr;
    }

    return recordAddr;
}

}  // namespace manager
