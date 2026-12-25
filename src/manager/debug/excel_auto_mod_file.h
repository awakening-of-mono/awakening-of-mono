#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/isys/sheet_header_struct.h"
#include "dsys_file_struct.h"

// sheetFsLanguageCode (RETAIL MANAGER sect6 0x40323138, reloc-NAMED): ONE storage,
// defined in link_globals.cpp with the .data seed 1.
extern "C" int32_t sheetFsLanguageCode;

namespace manager {

// Forward decls for the de-parameterized dsys bodies below (definitions later in this
// file / the kernel seam):
inline int32_t prepareExcelAutoModFile(int32_t handle, const char* path, int32_t mode);
inline int32_t CloseCsvModChkTempFile(int32_t* fileHandle, int32_t param2, int32_t param3, int32_t param4);
extern "C" int32_t LoaderSysFClose(int32_t fd);
extern "C" int32_t LoaderSysFWrite(int32_t fd, const void* buf, int32_t len);
// nicosysd send path (defined in nico/nicosysd_device_comm.h — included AFTER this file
// by every umbrella, so namespace-scope inline fwd decls, not block-scope externs):
inline void nicosysdSendDataStart(int32_t* buffer, int32_t scriptId, void* partition, int32_t dataSize);
inline void nicosysdSendDataWrite(int32_t* buffer, const void* data, int32_t byteCount);
inline void nicosysdExec(int32_t* buffer, int32_t* outResult, void* callback);

// Exact port of InitExcelAutoModFile (PREVIEW MANAGER 0x402D22C0)
// UPGRADED: mods -- InitExcelAutoModFile is hookable
inline void InitExcelAutoModFile(const char* name) {
    AOM_MOD_HOOK(InitExcelAutoModFile, name);
    int32_t& freeList = reinterpret_cast<int32_t&>(dsysFreeList());
    int32_t& activeList = reinterpret_cast<int32_t&>(dsysOpenList());
    char pathBuf[208];
    ::kernel::iosSPrintf(pathBuf,
                         ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::csvModPathFmt)),
                         name);  // "%s.mod"
    int32_t handle = freeList;
    if (freeList) {
        freeList = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(freeList))->next;
        ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->next = activeList;
        activeList = handle;
    }
    int32_t result = 0;
    if (handle) {
        ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->flags = 0x602;
        ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->mode = kDsysModeHost;
        result = handle;
        if (prepareExcelAutoModFile(handle, pathBuf, 0x602) < 0)
            result = 0;
        if (!result) {
            int32_t p = 0, c = activeList;
            while (c) {
                if (c == handle) {
                    int32_t n = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(c))->next;
                    if (p)
                        ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(p))->next = n;
                    else
                        activeList = n;
                    ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->next = freeList;
                    freeList = handle;
                    break;
                }
                p = c;
                c = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(c))->next;
            }
        }
    }
    int32_t rs = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(result))->mode;
    if (rs == 0)
        LoaderSysFClose(::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(result))->fd);
    else
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errDsysClose)));  // sect10+0x5930
    int32_t p = 0, c = activeList;
    while (c) {
        if (c == result) {
            int32_t n = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(c))->next;
            if (p)
                ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(p))->next = n;
            else
                activeList = n;
            ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(result))->next = freeList;
            freeList = result;
            break;
        }
        p = c;
        c = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(c))->next;
    }
}

// Exact port of OpenCsvModChkTempFile (PREVIEW MANAGER 0x402D2438)
// UPGRADED: mods -- OpenCsvModChkTempFile is hookable
inline int32_t OpenCsvModChkTempFile(const char* name) {
    AOM_MOD_HOOK(OpenCsvModChkTempFile, name);
    int32_t& freeList = reinterpret_cast<int32_t&>(dsysFreeList());
    int32_t& activeList = reinterpret_cast<int32_t&>(dsysOpenList());
    char pathBuf[208];
    ::kernel::iosSPrintf(pathBuf,
                         ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::csvTmpPathFmt)),
                         name);  // "%s.tmp"

    int32_t handle = freeList;
    if (freeList != 0) {
        int32_t next = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(freeList))->next;
        freeList = next;
        ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->next = activeList;
        activeList = handle;
    }

    if (handle == 0)
        return 0;

    ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->flags = 0x602;
    ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->mode = kDsysModeHost;

    int32_t result = handle;
    if (prepareExcelAutoModFile(handle, pathBuf, 0x602) < 0) {
        result = 0;
    }
    if (result != 0) {
        return result;
    }

    // Failed to open — unlink the handle from the active list and push it back on the free list.
    int32_t prev = 0;
    int32_t cur = activeList;
    while (cur != 0) {
        if (cur == handle) {
            int32_t nextLink = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(cur))->next;
            if (prev != 0) {
                ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(prev))->next = nextLink;
            } else {
                activeList = nextLink;
            }
            ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->next = freeList;
            freeList = handle;
            break;
        }
        prev = cur;
        cur = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(cur))->next;
    }

    // 401224f4 / 4012251c: not-found and empty-list exits both `daddu v0,s1,zero` -> 0.
    return result;
}

// Exact port of WriteMemberCsvModChkTempFile (PREVIEW MANAGER 0x402D2538)
// UPGRADED: mods -- WriteMemberCsvModChkTempFile is hookable
inline int32_t WriteMemberCsvModChkTempFile(DsysFile* fileHandle, int32_t memberCount, int32_t memberTable) {
    AOM_MOD_HOOK(WriteMemberCsvModChkTempFile, fileHandle, memberCount, memberTable);
    char piece[128];                                          // sp+0..0x7f
    char* buf = nullptr;                                      // s6
    int32_t size = 0;                                         // s7
    const char seed = *::kernel::ps2mem::ps2ptr<const char>(  // lbu @0x40122540: "" first byte
        static_cast<std::uint32_t>(cell::manager::csvEmptyStr));
    for (int32_t pass = 0; pass < 2; pass++) {  // s3
        if (pass == 1) {
            if (buf != nullptr) {
                __debugbreak();  // break @0x401225a0
            }
            buf = static_cast<char*>(::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(size), 16));
            buf[0] = seed;  // sb @0x401225c8 (no null check)
        }
        if (memberCount >= 0) {  // bltz s2 @0x401225cc
            const CsvModChkMember* entry =
                ::kernel::ps2mem::ps2ptr<const CsvModChkMember>(static_cast<uint32_t>(memberTable - 12));  // s0
            for (int32_t i = -1; i < memberCount; i++, ++entry) {                                          // s1
                if (i == -1) {
                    // ld/sd pair: the 8 bytes at 0x4031A118 = "MEMBER:\0"
                    std::memcpy(piece, reinterpret_cast<const void*>(&csvMemberTag()), 8);
                } else {
                    // entry name cell is a 32-bit PS2 string pointer; widen for the host
                    // vsprintf %s (varargs read a full 64-bit slot).
                    const char* name =
                        reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(entry->name)));
                    ::kernel::iosSPrintf(
                        piece,  // "%s\n" last / "%s," else
                        reinterpret_cast<const char*>(static_cast<uintptr_t>(
                            (i == memberCount - 1) ? cell::manager::csvFmtStrEol : cell::manager::csvFmtStrComma)),
                        name);
                }
                if (pass != 0) {
                    std::strcat(buf, piece);  // jal strcat @0x40122658
                } else {
                    size += static_cast<int32_t>(std::strlen(piece)) + 2;
                }
            }
        }
    }
    const int32_t len = static_cast<int32_t>(std::strlen(buf));  // strlen BEFORE the gate
    int32_t result = -1;                                         // s0
    if (fileHandle->mode == kDsysModeHost) {
        result = LoaderSysFWrite(fileHandle->fd, buf, len);
    } else {
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errDsysWrite)));  // sect10+0x5970
    }
    if (buf != nullptr) {
        ::kernel::iosFree(buf);
    }
    return static_cast<int32_t>(~static_cast<uint32_t>(result) >> 31);
}

extern "C" void aomcc_rawcw_skipUnmapped(const char* cell, uint32_t ps2CodeWord);  // link_bridges.h

// Exact port of AddSegmentCsvModChkTempFile (PREVIEW MANAGER 0x402D2708)
// UPGRADED: mods -- AddSegmentCsvModChkTempFile is hookable
inline int32_t AddSegmentCsvModChkTempFile(DsysFile* fileHandle, int32_t rowStride, int32_t segmentPS2,
                                           int32_t columnCount, int32_t columnTable) {
    AOM_MOD_HOOK(AddSegmentCsvModChkTempFile, fileHandle, rowStride, segmentPS2, columnCount, columnTable);
    const CsvModChkSegment* segment =
        ::kernel::ps2mem::ps2ptr<const CsvModChkSegment>(static_cast<uint32_t>(segmentPS2));
    // --- "SEGMENT:<name>\n" header line (fixed 128-byte allocation, 0x40122724) ---
    char* line = static_cast<char*>(::kernel::iosMallocAlign(  // s1
        ::kernel::rootPtn, 128, 16));
    int32_t result = -1;  // s0
    ::kernel::iosSPrintf(line,
                         ::kernel::ps2mem::ps2ptr<const char>(
                             static_cast<std::uint32_t>(cell::manager::csvFmtSegment)),  // "SEGMENT:%s\n"
                         reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(segment->name))));
    int32_t len = static_cast<int32_t>(std::strlen(line));
    if (fileHandle->mode == kDsysModeHost) {
        result = LoaderSysFWrite(fileHandle->fd, line, len);
    } else {
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errDsysWrite)));  // sect10+0x5970
    }
    int32_t ok = static_cast<int32_t>(~static_cast<uint32_t>(result) >> 31);
    if (line != nullptr) {
        ::kernel::iosFree(line);
        line = nullptr;
    }
    if (ok == 0)
        return 0;

    // --- VALUE rows (0x401227d8) ---
    if (segment->rowCount <= 0)
        return 1;                                           // blez @0x401227e0; line is null
    const uint8_t* row = reinterpret_cast<const uint8_t*>(  // s2
        static_cast<uintptr_t>(static_cast<uint32_t>(segment->rows)));
    const char seed = *::kernel::ps2mem::ps2ptr<const char>(  // lbu @0x401227f0: "" first byte
        static_cast<std::uint32_t>(cell::manager::csvEmptyStr));
    int32_t rowIdx = 0;  // sp+0x4c
    do {
        int32_t size = 0;                           // s7 (re-zeroed per row)
        for (int32_t pass = 0; pass < 2; pass++) {  // s4
            if (pass == 1) {
                if (line != nullptr) {
                    __debugbreak();  // break @0x40122818
                }
                line = static_cast<char*>(::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(size), 16));
                line[0] = seed;  // sb @0x40122840
            }
            if (columnCount >= 0) {  // bltz s6 @0x40122844
                const CsvModChkMember* desc =
                    ::kernel::ps2mem::ps2ptr<const CsvModChkMember>(static_cast<uint32_t>(columnTable - 12));  // s0
                char piece[64];                                                                                // sp+0
                for (int32_t col = -1; col < columnCount; col++, ++desc) {                                     // s3
                    if (col == -1) {
                        // sw+sh+sb: the 7 bytes at 0x4031A140 = "VALUE:\0"
                        std::memcpy(piece, reinterpret_cast<const void*>(&csvValueTag()), 7);
                    } else {
                        const bool last = (col == columnCount - 1);
                        if (desc->intGetter != 0) {  // int getter -> "%d"
                            // Getter words come from the column table of the only caller,
                            // CreateCsvModChkTempFileIppatu, which nothing calls; not run, and the 0
                            // printed in its place is a choice.
                            aomcc_rawcw_skipUnmapped("csv int getter", static_cast<uint32_t>(desc->intGetter));
                            const int32_t v = 0;
                            ::kernel::iosSPrintf(piece,
                                                 reinterpret_cast<const char*>(static_cast<uintptr_t>(
                                                     last ? cell::manager::csvFmtIntEol
                                                          : cell::manager::csvFmtIntComma)),  // "%d\n" / "%d,"
                                                 v);
                        } else {  // float getter -> fptodp -> "%f"
                            // Same column table as the int getter above: not run, 0.0f is a choice.
                            aomcc_rawcw_skipUnmapped("csv float getter", static_cast<uint32_t>(desc->floatGetter));
                            const float f = 0.0f;
                            ::kernel::iosSPrintf(piece,
                                                 reinterpret_cast<const char*>(static_cast<uintptr_t>(
                                                     last ? cell::manager::csvFmtFloatEol
                                                          : cell::manager::csvFmtFloatComma)),  // "%f\n" / "%f,"
                                                 static_cast<double>(f));  // fptodp @0x401228b8/0x40122918
                        }
                    }
                    if (pass != 0) {
                        std::strcat(line, piece);  // jal strcat @0x40122950
                    } else {
                        size += static_cast<int32_t>(std::strlen(piece)) + 2;
                    }
                }
            }
            if (pass == 1) {  // flush @0x40122974
                len = static_cast<int32_t>(std::strlen(line));
                result = -1;
                if (fileHandle->mode == kDsysModeHost) {
                    result = LoaderSysFWrite(fileHandle->fd, line, len);
                } else {
                    ::kernel::iosJumpRecoverPoint(
                        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errDsysWrite)));
                }
                ok = static_cast<int32_t>(~static_cast<uint32_t>(result) >> 31);
                if (line != nullptr) {
                    ::kernel::iosFree(line);
                    line = nullptr;
                }
                if (ok == 0)
                    return 0;  // beq s0,zero -> 0x401227d0
            }
        }
        rowIdx++;
        row += rowStride;
    } while (rowIdx < segment->rowCount);  // row count RELOADED @0x401229e0
    if (line != nullptr) {  // 0x40122a08 (null on this path)
        ::kernel::iosFree(line);
    }
    return 1;
}

// Exact port of _dsysOpen (PREVIEW MANAGER 0x402D2DD0)
// UPGRADED: mods -- _dsysOpen is hookable
inline int32_t _dsysOpen(const char* name, int32_t mode, int32_t flags) {
    AOM_MOD_HOOK(_dsysOpen, name, mode, flags);
    int32_t& freeList = reinterpret_cast<int32_t&>(dsysFreeList());
    int32_t& activeList = reinterpret_cast<int32_t&>(dsysOpenList());
    const int32_t handle = freeList;  // s0
    if (handle != 0) {
        freeList = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->next;
        ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->next = activeList;
        activeList = handle;
    }
    if (handle == 0)
        return 0;  // beq @0x40122e18
    DsysFile* const h = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle));
    h->flags = flags;                                            // sw a3,8(s0)
    h->mode = mode;                                              // sw a1,4(s0) (delay, always)
    int32_t result = handle;                                     // s1
    if (mode == kDsysModeHost) {                                 // bne a1,zero @0x40122e28
        if (prepareExcelAutoModFile(handle, name, flags) < 0) {  // a2 pass-through (see banner)
            result = 0;                                          // bltzl delay @0x40122e3c
        }
    } else {
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errDsysOpen)));  // sect10+0x5908
    }
    if (result != 0)
        return result;  // bne s1,zero @0x40122e5c
    // failure: unlink from the active list, push back on the free list; return 0
    int32_t prev = 0, cur = activeList;
    while (cur != 0) {
        if (cur == handle) {
            const int32_t next = h->next;
            if (prev != 0) {
                ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(prev))->next = next;
            } else {
                activeList = next;
            }
            h->next = freeList;
            freeList = handle;
            break;
        }
        prev = cur;
        cur = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(cur))->next;
    }
    return 0;
}

// Exact port of dsysClose (PREVIEW MANAGER 0x402D2ED8)
// UPGRADED: mods -- dsysClose is hookable
inline void dsysClose(int32_t handle) {
    AOM_MOD_HOOK(dsysClose, handle);
    int32_t& freeList = reinterpret_cast<int32_t&>(dsysFreeList());
    int32_t& activeList = reinterpret_cast<int32_t&>(dsysOpenList());
    DsysFile* const h = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle));
    if (h->mode == kDsysModeHost) {  // bnel @0x40122eec
        LoaderSysFClose(h->fd);
    } else {
        ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::manager::errDsysClose)));  // sect10+0x5930
    }
    int32_t prev = 0, cur = activeList;
    while (cur != 0) {
        if (cur == handle) {
            const int32_t next = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(cur))->next;
            if (prev != 0) {
                ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(prev))->next = next;
            } else {
                activeList = next;
            }
            h->next = freeList;
            freeList = handle;
            return;
        }
        prev = cur;
        cur = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(cur))->next;
    }
}

// The IOP loader file syscalls — reloc-NAMED imports (sym 1611 / 2341 / 550), unported
// backend seam; decl-only, args pass through from the dsys wrappers.
extern "C" int32_t LoaderSysFRead(int32_t fd, void* buf, int32_t len);
extern "C" int32_t LoaderSysFWrite(int32_t fd, const void* buf, int32_t len);
extern "C" int32_t LoaderSysFOpen(const char* path, int32_t mode, int32_t perms);

// Exact port of prepareExcelAutoModFile (PREVIEW MANAGER 0x402D2080)
// Name invented: not in the binary
// UPGRADED: mods -- prepareExcelAutoModFile is hookable
// symtab-absent
inline int32_t prepareExcelAutoModFile(int32_t handle, const char* path, int32_t mode) {
    AOM_MOD_HOOK(prepareExcelAutoModFile, handle, path, mode);
    char buf[272];  // alloca(strlen+22 aligned)
    ::kernel::iosSPrintf(
        buf, ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::dsysHostPathFmt)),
        path);  // "host0:%s"
    const int32_t fd = LoaderSysFOpen(buf, mode, 511);
    ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->fd = fd;  // sw v1,0(s2) — always
    return (fd >= 0) ? 0 : -1;
}

// Exact port of dsysRead (PREVIEW MANAGER 0x402D2F78)
// UPGRADED: mods -- dsysRead is hookable
inline int32_t dsysRead(int32_t handle, void* buf, int32_t len) {
    AOM_MOD_HOOK(dsysRead, handle, buf, len);
    if (::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->mode != kDsysModeHost) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errDsysRead)));
        return -1;
    }
    return LoaderSysFRead(::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->fd, buf, len);
}

// Exact port of dsysWrite (PREVIEW MANAGER 0x402D2FC0)
// UPGRADED: mods -- dsysWrite is hookable
inline int32_t dsysWrite(int32_t handle, const void* buf, int32_t len) {
    AOM_MOD_HOOK(dsysWrite, handle, buf, len);
    if (::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->mode != kDsysModeHost) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errDsysWrite)));
        return -1;
    }
    return LoaderSysFWrite(::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle))->fd, buf, len);
}

// Exact port of CreateCsvModChkTempFileIppatu (PREVIEW MANAGER 0x402D2BA8)
// UPGRADED: mods -- CreateCsvModChkTempFileIppatu is hookable
inline int32_t CreateCsvModChkTempFileIppatu(const char* name, const char* modName, int32_t memberCount,
                                             int32_t memberTable, int32_t rootPS2, int32_t rowStride) {
    AOM_MOD_HOOK(CreateCsvModChkTempFileIppatu, name, modName, memberCount, memberTable, rootPS2, rowStride);
    int32_t& freeList = reinterpret_cast<int32_t&>(dsysFreeList());
    int32_t& activeList = reinterpret_cast<int32_t&>(dsysOpenList());
    const CsvModChkRoot* const root = ::kernel::ps2mem::ps2ptr<const CsvModChkRoot>(static_cast<uint32_t>(rootPS2));

    const int32_t handle = OpenCsvModChkTempFile(name);
    if (handle == 0)
        return 0;                 // beq a0,zero @0x40122bf4
    int32_t handleSlot = handle;  // sw a0,0(sp)
    DsysFile* const h = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(handle));

    if (WriteMemberCsvModChkTempFile(h, memberCount, memberTable) == 0) {
        // failure block 1 @0x40122c10: close + unlink to free list, return 0
        if (h->mode == kDsysModeHost)
            LoaderSysFClose(h->fd);
        else
            ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                static_cast<std::uint32_t>(cell::manager::errDsysClose)));  // "dsysCloseclose dev code error"
        int32_t prev = 0, cur = activeList;
        if (cur == 0)
            return 0;
        while (cur != handle) {
            prev = cur;
            cur = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(cur))->next;
            if (cur == 0)
                return 0;  // walk fell off @0x40122c68
        }
        const int32_t next = h->next;
        if (prev != 0) {
            ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(prev))->next = next;
        } else {
            activeList = next;
        }
        h->next = freeList;
        freeList = handle;
        return 0;
    }

    // s0 = *(root+0x40), loaded in the bnel delay (taken-only on WriteMember success)
    uint32_t nodeWord = root->firstNode;
    while (nodeWord != 0) {
        const CsvModChkNode* const node = ::kernel::ps2mem::ps2ptr<const CsvModChkNode>(nodeWord);
        const int32_t segment = node->segment;
        if (AddSegmentCsvModChkTempFile(h, rowStride, segment, memberCount, memberTable) == 0) {
            // failure block 2 @0x40122cdc — the binary duplicates the whole block
            if (h->mode == kDsysModeHost)
                LoaderSysFClose(h->fd);
            else
                ::kernel::iosJumpRecoverPoint(
                    ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errDsysClose)));
            int32_t prev = 0, cur = activeList;
            if (cur == 0)
                return 0;
            while (cur != handle) {
                prev = cur;
                cur = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(cur))->next;
                if (cur == 0)
                    return 0;  // walk fell off @0x40122d38
            }
            const int32_t next = h->next;
            if (prev != 0) {
                ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(prev))->next = next;
            } else {
                activeList = next;
            }
            h->next = freeList;
            freeList = handle;
            return 0;
        }
        nodeWord = node->next;  // lw s0,84(s0) (bnel delay)
    }

    // finish @0x40122d80: dispatch the csvmodchk command and return 1
    const int32_t* const desc = ::kernel::ps2mem::ps2ptr<const int32_t>(root->desc);
    CloseCsvModChkTempFile(&handleSlot, desc[0],
                           static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(name))),
                           static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(modName))));
    return 1;
}

// Name invented: not in the binary
inline void processSheetEntriesWithCallback(void* obj, void (*callback)(void*)) {
    SheetModule* const sheetModule = static_cast<SheetModule*>(obj);
    extern int DldSysUndefSymbol;
    const int32_t SENTINEL = static_cast<int32_t>(DldSysUndefSymbol);

    // Decrement main counter at +0x44
    int32_t* const counterPtr = &sheetModule->flags;
    int32_t counter = *counterPtr;
    int32_t sheetHeaderAddr = sheetModule->desc;
    ::kernel::SheetHeader* const sheetHeader =
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(sheetHeaderAddr));

    int32_t extracted = counter << 2;
    int32_t cleared = counter & ~(kSheetModuleRefCountMask << kSheetModuleRefCountShift);
    extracted = extracted >> 22;
    extracted -= 1;
    extracted &= kSheetModuleRefCountMask;
    counter = cleared | (extracted << kSheetModuleRefCountShift);
    *counterPtr = counter;

    if (!(counter & (kSheetModuleRefCountMask << kSheetModuleRefCountShift))) {
        callback(obj);
    }

    // Iterate sub-entries.  0x4012677c `lw a2,24(s0)` / 0x40126780 `blez a2,0x4012684c`.
    int32_t count = static_cast<int32_t>(sheetHeader->entryCount);
    if (count <= 0)
        return;

    // s2 = entry counter (compared against a2), s1 = byte offset (0x40126848
    // `addiu s1,s1,12` in the loop-back delay slot, so it always advances).
    for (int32_t i = 0, off = 0; i < count; i++, off += 12) {
        uint8_t* const array = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(sheetHeader->entries));
        SheetModuleEntry* const entry = reinterpret_cast<SheetModuleEntry*>(array + off);  // 0x401267a4 addu a0,v0,s1
        int32_t field08 = entry->flags;                                                    // 0x401267a8 lw a1,8(a0)

        // 0x401267ac `srl v0,a1,11` + 0x401267b0 `andi v1,v0,0x000f` -> language code.
        int32_t langCode = static_cast<int32_t>((static_cast<uint32_t>(field08) >> kSheetEntryLanguageShift) &
                                                kSheetEntryLanguageMask);

        if (langCode != 0) {
            if (langCode != ::sheetFsLanguageCode)
                continue;
        }

        // 0x401267c4-0x401267dc: handle is dropped when it is 0 OR still equals the
        // undefined-symbol sentinel's value.
        int32_t entryObjVal = entry->sheet;
        if (entryObjVal == 0 || entryObjVal == SENTINEL)
            entryObjVal = 0;
        if (entryObjVal == 0)
            continue;
        ::kernel::SheetHeader* const entryObj =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(entryObjVal));

        // 0x401267e0 `srl v0,a1,10` + 0x401267e8 `bnel` -> bit 10 skip flag
        if ((static_cast<uint32_t>(field08) >> 10) & 1)
            continue;

        // 0x401267f0 `lw a1,20(a0)` -> sub-object at entryObj+0x14.  HOST GUARD: the
        // binary dereferences this straight away at 0x401267f4 with no null test; the
        // check below only exists so a 0 handle cannot deref low RAM on the host.
        int32_t subObjPtr = static_cast<int32_t>(entryObj->owner);
        if (!subObjPtr)
            continue;
        SheetModule* const subObj = ::kernel::ps2mem::ps2ptr<SheetModule>(static_cast<uint32_t>(subObjPtr));

        // Bit 19 skip flag in sub-object counter
        int32_t subCounter = subObj->flags;
        if ((subCounter >> 19) & 1)
            continue;

        // Decrement sub-object counter
        int32_t subExtracted = subCounter << 2;
        int32_t subCleared = subCounter & ~(kSheetModuleRefCountMask << kSheetModuleRefCountShift);
        subExtracted = subExtracted >> 22;
        subExtracted -= 1;
        subExtracted &= kSheetModuleRefCountMask;
        subCounter = subCleared | (subExtracted << kSheetModuleRefCountShift);
        subObj->flags = subCounter;

        if (!(subCounter & (kSheetModuleRefCountMask << kSheetModuleRefCountShift))) {
            callback(subObj);
        }

        // Reload count (callback may have modified it)
        count = static_cast<int32_t>(sheetHeader->entryCount);
    }
}

// Exact port of CloseCsvModChkTempFile (PREVIEW MANAGER 0x402D2A50)
// UPGRADED: mods -- CloseCsvModChkTempFile is hookable
inline int32_t CloseCsvModChkTempFile(int32_t* fileHandle, int32_t param2, int32_t param3, int32_t param4) {
    AOM_MOD_HOOK(CloseCsvModChkTempFile, fileHandle, param2, param3, param4);
    int32_t& freeList = reinterpret_cast<int32_t&>(dsysFreeList());
    int32_t& activeList = reinterpret_cast<int32_t&>(dsysOpenList());

    DsysFile* entry = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(*fileHandle));
    if (entry->mode == kDsysModeHost) {
        LoaderSysFClose(entry->fd);
    } else {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errDsysClose)));
    }

    const int32_t handle = *fileHandle;  // s0 as a PS2 cell value
    int32_t prev = 0, cur = activeList;
    while (cur != 0) {
        if (cur == handle) {
            const int32_t next = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(cur))->next;
            if (prev != 0) {
                ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(prev))->next = next;
            } else {
                activeList = next;
            }
            entry->next = freeList;
            freeList = handle;
            break;
        }
        prev = cur;
        cur = ::kernel::ps2mem::ps2ptr<DsysFile>(static_cast<uint32_t>(cur))->next;
    }
    *fileHandle = 0;

    int32_t finalizer[4];  // sp+0
    int32_t tracker[8];    // sp+16
    char formatted[208];   // sp+48
    char segment[208];     // sp+256
    // 0x4031A100 = "%s.tmp" (one %s, one argument). Was 0x4030A100 -- 0x10000 low, and
    // that address holds ZEROS, so this formatted an EMPTY string.
    ::kernel::iosSPrintf(segment,
                         ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::csvTmpPathFmt)),
                         reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(param3))));
    // 0x4031A168 = "csvmodchk %s -i %s -e %s.mod" (three %s, three arguments). Was
    // 0x4030A168 -- 0x10000 low, holding zeros, so the whole command line came out empty.
    ::kernel::iosSPrintf(
        formatted, ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::csvModChkCmdFmt)),
        reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(param2))), segment,
        reinterpret_cast<const char*>(static_cast<uintptr_t>(static_cast<uint32_t>(param4))));
    int32_t length = static_cast<int32_t>(std::strlen(formatted));
    nicosysdSendDataStart(tracker, 0x3ea,
                          reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::rootPtn))),
                          length + 1);
    nicosysdSendDataWrite(tracker, formatted, length + 1);  // a1 = sp+48 @0x40122b64
    // Callback 0x402D3998 = nicosysdEchoReadCallBack, passed as the raw PS2 code address
    // (the open callback-thunk arc; family precedent — sheetExecUpdate does the same with
    // 0x402D3B28).
    nicosysdExec(tracker, finalizer,
                 reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                     ::kernel::name_registry::fn::manager::nicosysdEchoReadCallBack))));
    return 1;
}

}  // namespace manager
