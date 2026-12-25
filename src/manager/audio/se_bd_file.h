#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "se_node_struct.h"
#include "../debug/dsys_file_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../kernel/sound/snd_sep_player_struct.h"
#include "../../kernel/sound/sg2_vab.h"      // kernel::sndBDClose / sndVabHDClose / sndVabDelete
#include "../../kernel/memory/ios_malloc.h"  // kernel::iosFree (KERNEL 0x40003B38)
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2lowp -- seLoadHDFile's rec+0x1C
                                             // store guard (see its body below)

extern "C" void aomcc_sndBDOpenPump(uint32_t ps2CodeWord);          // seBDFeedDirectFile's pump (link_bridges.h)
extern "C" void aomcc_seLoadHDFile_execWait(uint32_t ps2CodeWord);  // seLoadHDFile's wait call (link_bridges.h)

namespace manager {

int32_t sheetFsGetDirectFileSize(int32_t index);

inline int32_t prepareExcelAutoModFile(int32_t handle, const char* path, int32_t mode);
inline int32_t dsysGetFileStatSize(const char* path);

// sheetSeBDRegionLoad -- PREVIEW MANAGER 0x402D0EB8, image 0x40120EB8..0x40121120, ONE HUNDRED
// Name invented: not in the binary
inline ::kernel::SndVabSlot* sheetSeBDRegionLoad(int32_t record, int32_t regionDesc, int32_t byteSize,
                                                    int32_t directFileHandle, int32_t directFileIndex,
                                                    int32_t pumpOrCallback) {
    using ::kernel::ps2mem::ps2ptr;

    // 40120ef8/efc/f08 slotAddr = *(record+0x1C); if (slotAddr==0) warn-and-continue.
    const int32_t slotAddr = ps2ptr<::manager::SeFile>(static_cast<uint32_t>(record))->vabSlot;
    if (slotAddr == 0) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errSeHdNotInit)),
            std::uintptr_t{0});
    }
    ::kernel::SndVabSlot* const slot = ps2ptr<::kernel::SndVabSlot>(static_cast<uint32_t>(slotAddr));

    // 40120f10..f34 -- populate the async feed-state cells.
    if (directFileHandle != 0) {
        seHdDirectFileHandle() = directFileHandle;  // 40120f1c
    } else {
        seHdDirectFileIndex() = directFileIndex;  // 40120f2c
        seHdLoadOffset() = 0;                     // 40120f30
        seHdLoadCallback() = pumpOrCallback;      // 40120f34
    }

    // 40120f40/44/48 -- unconditional prep, before the size gate.
    const int32_t descBase0 = ps2ptr<::manager::SpuLayout>(static_cast<uint32_t>(regionDesc))->spuAddr;  // 40120f44
    seHdBytesLeft() = byteSize;                                                        // 40120f40 "bytes remaining"
    slot->bdRegionEntry = 0;                                                           // 40120f48 slot->bdRegionEntry

    int32_t claimed = 0;
    const int32_t descSizeKB = ps2ptr<::manager::SpuLayout>(static_cast<uint32_t>(regionDesc))->sizeKB;  // 40120f4c
    if (byteSize <= (descSizeKB << 10)) {                                                // 40120f50/54/58
        const int32_t regionCount = seRegionCount();
        const int32_t tableBase = reinterpret_cast<int32_t&>(seRegionTable());
        int32_t entryAddr = 0;
        bool matched = false;
        for (int32_t i = 0; i < regionCount; ++i) {  // 40120f70 blez skips if <=0
            entryAddr = tableBase + i * 8;
            slot->bdRegionEntry = entryAddr;  // 40120f90, every iteration
            if (ps2ptr<::manager::SeRegionEntry>(static_cast<uint32_t>(entryAddr))->regionDesc ==
                regionDesc) {  // 40120f94/98
                matched = true;
                break;
            }
        }
        if (!matched) {
            // 40120fb8 -- table empty, or the scan exhausted without a match.
            ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                              static_cast<std::uint32_t>(cell::manager::errSpuLayoutInfoNotFound)),
                                          static_cast<std::uintptr_t>(static_cast<uint32_t>(regionDesc)));
        }

        bool busy;
        if (ps2ptr<::manager::SeRegionEntry>(static_cast<uint32_t>(entryAddr))->claimed ==
            0) {  // 40120fc0/c4 entry.claimed==0
            const int32_t entryDescAddr = ps2ptr<::manager::SeRegionEntry>(static_cast<uint32_t>(entryAddr))
                                              ->regionDesc;  // 40120fc8 v1 = entry.field1
            const int32_t newSizeKB =
                ps2ptr<::manager::SpuLayout>(static_cast<uint32_t>(entryDescAddr))->sizeKB;  // 40120fe0
            const int32_t newBase =
                ps2ptr<::manager::SpuLayout>(static_cast<uint32_t>(entryDescAddr))->spuAddr;       // 40120fe4
            const int32_t newEnd = newBase + (newSizeKB << 10);                                    // 40120fe8/f0
            bool overlap = false;
            int32_t scanAddr = tableBase;
            for (int32_t j = 0; j < regionCount; ++j, scanAddr += 8) {
                const int32_t scanOwner = ps2ptr<::manager::SeRegionEntry>(static_cast<uint32_t>(scanAddr))->claimed;
                if (scanOwner != 0) {                                                                    // 40121000/04
                    const int32_t scanDescAddr =
                        ps2ptr<::manager::SeRegionEntry>(static_cast<uint32_t>(scanAddr))->regionDesc;  // 4012100c
                    const int32_t scanBase =
                        ps2ptr<::manager::SpuLayout>(static_cast<uint32_t>(scanDescAddr))->spuAddr;      // 40121010
                    if (scanBase < newEnd) {                                                             // 40121014/18
                        const int32_t scanSizeKB =
                            ps2ptr<::manager::SpuLayout>(static_cast<uint32_t>(scanDescAddr))->sizeKB;  // 40121020
                        const int32_t scanEnd = scanBase + (scanSizeKB << 10);          // 40121024/28
                        if (newBase < scanEnd) {
                            overlap = true;
                            break;
                        }  // 4012102c/30
                    }
                }
            }
            if (!overlap) {
                ps2ptr<::manager::SeRegionEntry>(static_cast<uint32_t>(entryAddr))->claimed = record;  // 40121048 claim
                busy = false;
            } else {
                busy = true;
            }
        } else {
            busy = true;  // entry already occupied
        }
        claimed = busy ? 0 : descBase0;  // LAB_402d1050
    }

    if (claimed == 0) {
        // FAILURE: tear the slot down (identical to seUnloadBDFile minus the dead sndBDClose).
        const int32_t hdData = slot->hdData;                                             // 401210d0
        ::kernel::sndVabHDClose(slot);                                                   // 401210d4
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(                                // 401210dc
            static_cast<uint32_t>(hdData)));
        ::kernel::sndVabDelete(slot);  // 401210e4
        return nullptr;                // 401210ec
    }

    // SUCCESS -- finish populating the slot and open the BD stream.
    slot->bdCallback = claimed;  // 40121060 (overwritten below)
    slot->bdSize = byteSize;     // 40121068

    void* const buf = ::kernel::iosMallocAlign(static_cast<int32_t>(::kernel::rootPtn), 0x10000, 0x40);
    seHdLoadBuffer() = static_cast<int32_t>(reinterpret_cast<uintptr_t>(buf));  // 40121080
    if (buf == nullptr) {
        ::kernel::iosJumpRecoverPoint(
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errSeEeBufAlloc)),
            std::uintptr_t{0});
    }

    const uint32_t feedFn =
        (directFileHandle == 0)
            ? ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::seBDFeedDirectFile)
            : ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::seBDFeedSheetFile);
    ::kernel::sndBDOpen(slot, feedFn,  // 401210b8
                        static_cast<int32_t>(reinterpret_cast<uintptr_t>(buf)), 0x10000,
                        static_cast<uint32_t>(pumpOrCallback));
    ::kernel::iosFree(buf);

    return slot;  // 401212ac..cc
}

// Exact port of seLoadHDFile (RETAIL MANAGER 0x402DF7A0)
// UPGRADED: mods -- seLoadHDFile is hookable
inline void* seLoadHDFile(int32_t fileCtx, int32_t a1 /*unusedArg -- DEAD: 401217e4 `daddu a1,s2,zero` overwrites it
                                    before any read; arity is a property of the CALL, so the dead
                                    EABI slot stays in the signature*/
                          ,
                          int32_t hdSize) {
    AOM_MOD_HOOK(seLoadHDFile, fileCtx, a1, hdSize);
    // 401217d8 rec = sheetFileGetDataAdrs(a0=fileCtx); its v0 is captured in the delay slot of
    // the NEXT jal (401217f4) -- the standard jal-delay-slot v0 capture.  fileCtx == 0 on the
    // async arm below; sheetFileGetDataAdrs is now safe with 0 (see its own note, above).
    const int32_t rec = sheetFileGetDataAdrs(fileCtx);

    const int32_t kRootPtn = static_cast<int32_t>(::kernel::rootPtn);
    void* buf = ::kernel::iosMallocAlign(kRootPtn, static_cast<size_t>(static_cast<uint32_t>(hdSize)), 0x10);

    // 401217f8 slot = sndVabCreate() -- a0 is NOT reloaded after the iosMallocAlign call, so this
    // really is the zero-argument host sndVabCreate (kernel/sound/sg2_vab.h).
    ::kernel::SndVabSlot* slot = ::kernel::sndVabCreate();

    if (fileCtx != 0) {
        // 40121800/10 -- SYNCHRONOUS arm: sheetFileRead(a0=fileCtx, a1=buf, a2=hdSize).
        sheetFileRead(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(fileCtx)),
                      reinterpret_cast<uint64_t>(buf), hdSize);
    } else {
        static const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(0x10, 0x10);
        const int32_t& status = *reinterpret_cast<const int32_t*>(s_status);
        sheetMgrDirectFileLoad(0, 0, buf, hdSize, static_cast<int32_t>(s_status));

        // 402df840 `addiu at,zero,0 ; jalr ra,at` has no relocation: the binary calls code word 0.
        // Unreachable: the only caller (sheetFileLoadStream's entry-load jalr) passes a0 = s8+48.
        while ((static_cast<uint32_t>(status) - 0xDEAFu) >= 2u)
            aomcc_seLoadHDFile_execWait(0u);
    }

    // 4012187c sndVabHDOpen(slot, buf, hdSize)  (a2 set at 40121878, a1 = buf, a0 = slot)
    ::kernel::sndVabHDOpen(slot, reinterpret_cast<uint8_t*>(buf), hdSize);

    const int32_t slotAddr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(slot));
    ::kernel::ps2mem::ps2ptr<::manager::SeFile>(static_cast<uint32_t>(rec))->vabSlot = slotAddr;

    // 40121888 return slot (v0 = s3)
    return slot;
}

// Exact port of seLoadBDFile (PREVIEW MANAGER 0x402D1A10)
// UPGRADED: mods -- seLoadBDFile is hookable
inline ::kernel::SndVabSlot* seLoadBDFile(int32_t sheetFileId /*a0 -> s1*/,
                                          int32_t a1 /*a1 -- DEAD: 0x40121A2C overwrites it before any read*/,
                                          int32_t byteSize /*a2 -> s0*/) {
    AOM_MOD_HOOK(seLoadBDFile, sheetFileId, a1, byteSize);
    using ::kernel::ps2mem::ps2ptr;

    const int32_t record = sheetFileGetDataAdrs(sheetFileId);                // 40121a24
    const int32_t descAt = record + static_cast<int32_t>(offsetof(::manager::SeFile, spuLayout));  // 40121a2c
    const int32_t packed = *ps2ptr<int32_t>(static_cast<uint32_t>(descAt));  // 40121a34 t3
    const int32_t back = packed & ::kernel::ps2mem::kBackRefOffsetMask;      // 40121a30/38/44 lui 3|0xffff

    int32_t regionDesc;
    if (back == 0)
        regionDesc = 0;  // 40121a54 -> 40121a68
    else
        regionDesc = *ps2ptr<int32_t>(static_cast<uint32_t>(descAt - back));  // 40121a58 subu / 40121a60 lw

    // 40121a6c / 40121a78: a null descriptor, or one still pointing at the XFF
    // undefined-symbol sentinel *(0x40032F94) (KERNEL DldSysUndefSymbol), means "no region".
    extern int32_t DldSysUndefSymbol;
    const int32_t undefSym = DldSysUndefSymbol;
    if (regionDesc != 0 && regionDesc != undefSym) {
        const int32_t index =  // 40121a7c srl / 84 andi
            static_cast<int32_t>((static_cast<uint32_t>(packed) >> ::kernel::ps2mem::kBackRefIndexShift) &
                                 ::kernel::ps2mem::kBackRefIndexMask);
        const int32_t layout = static_cast<int32_t>(
            ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(regionDesc))->type.addr);  // 40121a80 t2
        const int32_t base = static_cast<int32_t>(
            ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(regionDesc))->dataAdrs);  // 40121a88
        const int32_t stride =
            static_cast<int32_t>(ps2ptr<::kernel::SheetType>(static_cast<uint32_t>(layout))->recordSize);  // 40121a8c
        regionDesc = base + index * stride;                                               // 40121a90 mult / 98 addu
    } else {
        regionDesc = 0;  // 40121aa0
    }

    // 40121ab0 TAIL CALL: a0=record a1=regionDesc a2=s0 a3=s1 t0=0 t1=0.
    return sheetSeBDRegionLoad(record, regionDesc, byteSize, sheetFileId, 0, 0);
}

// Exact port of seBDFeedSheetFile (PREVIEW MANAGER 0x402D18B0), unnamed FUN_402d18b0
// Name invented: not in the binary
// UPGRADED: mods -- seBDFeedSheetFile is hookable
// sndBDOpen's feed when the BD comes from a sheet file: stages the next <= 64 KB of it into the
// staging buffer and returns the byte count, 0 once 0x40324078 (bytes remaining) is spent.
inline int32_t seBDFeedSheetFile() {
    AOM_MOD_HOOK(seBDFeedSheetFile);
    int32_t* const remaining = &seHdBytesLeft();
    int32_t chunk = *remaining;  // 401218c8
    if (0x10000 < chunk)
        chunk = 0x10000;  // 401218d8 / e0 movn
    if (*remaining <= 0)
        return 0;   // 401218dc blez
    sheetFileRead(  // 401218f4
        ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(seHdDirectFileHandle())),
        static_cast<uint64_t>(static_cast<uint32_t>(seHdLoadBuffer())), chunk);
    *remaining -= chunk;  // 401218fc..908
    return chunk;
}

// Exact port of seBDFeedDirectFile (PREVIEW MANAGER 0x402D1920), unnamed FUN_402d1920
// Name invented: not in the binary
// UPGRADED: mods -- seBDFeedDirectFile is hookable
// sndBDOpen's feed when the BD is a direct file: loads the next <= 64 KB at the byte offset
// 0x40324080 of direct file *0x4032407C, pumping *0x40324084 (reloaded every pass, 401219c8)
// until the load status reads 0xDEAF or 0xDEB0.
inline int32_t seBDFeedDirectFile() {
    AOM_MOD_HOOK(seBDFeedDirectFile);
    using ::kernel::ps2mem::ps2ptr;
    int32_t chunk = seHdBytesLeft();  // 4012194c
    if (0x10000 < chunk)
        chunk = 0x10000;  // 40121954 / 5c movn
    if (seHdBytesLeft() <= 0)
        return 0;                                                                          // 40121958 blez
    static const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(0x10, 0x10);  // sp[0]
    const int32_t& status = *reinterpret_cast<const int32_t*>(s_status);
    sheetMgrDirectFileLoad(seHdDirectFileIndex(),
                           seHdLoadOffset(),  // 4012197c
                           reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(seHdLoadBuffer()))),
                           chunk, static_cast<int32_t>(s_status));
    while (static_cast<uint32_t>(status) - 0xDEAFu >= 2u)  // 40121990..c4
        aomcc_sndBDOpenPump(static_cast<uint32_t>(seHdLoadCallback()));  // 401219b0 jalr v1
    seHdBytesLeft() -= chunk;                                            // 401219e0 / e8
    seHdLoadOffset() += chunk;                                           // 401219e4 / ec
    return chunk;
}

// Exact port of seUnloadBDFile (PREVIEW MANAGER 0x402D1AB8)
// UPGRADED: mods -- seUnloadBDFile is hookable
inline void seUnloadBDFile(int32_t a0 /*a0 — DEAD: overwritten at 0x40121AC8 before any read*/,
                           int32_t a1 /*a1 — DEAD: never read*/, ::kernel::SndVabSlot* vab) {
    AOM_MOD_HOOK(seUnloadBDFile, a0, a1, vab);
    if (vab == nullptr)
        return;  // 40121acc beq s1,zero,0x40121b10

    // 40121adc `sw zero,0(v0)` is the DELAY SLOT of the jal at 40121ad8, so it lands FIRST.
    // v0 came from 40121ad4 `lw v0,24(s1)`: the region-table entry this slot reserved.
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(vab->bdRegionEntry)) = 0;

    // 40121ad8: a0 = s1 was set at 40121AC8, but KERNEL 0x4001D590 is literally `jr ra; nop`,
    // so the argument is dead in the callee and the host form takes none.
    ::kernel::sndBDClose();

    const int32_t hdBlob = vab->hdData;         // 40121ae0 lw s0,12(s1)
    ::kernel::sndVabHDClose(vab);               // 40121ae4 jal, a0 = s1 (delay slot)
    ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(  // 40121aec jal, a0 = s0 (delay slot)
        static_cast<uint32_t>(hdBlob)));
    ::kernel::sndVabDelete(vab);  // 40121b04 j — TAIL CALL, a0 = s1
}

// Exact port of dsysExistFileOpen (PREVIEW MANAGER 0x402D21A8)
// dsysExistFileOpen -- PREVIEW 0x402D21A8 (image 0x401221A8) / retail 0x402E0148, at most 70
// UPGRADED: mods -- dsysExistFileOpen is hookable
inline int32_t dsysExistFileOpen(int32_t* out /*a0 -> s2*/, const char* name /*a1 -> s3*/) {
    AOM_MOD_HOOK(dsysExistFileOpen, out, name);
    using ::kernel::ps2mem::ps2ptr;
    int32_t* const freeHead = reinterpret_cast<int32_t*>(&dsysFreeList());
    int32_t* const openHead = reinterpret_cast<int32_t*>(&dsysOpenList());

    const int32_t node = *freeHead;                                                  // 401221d0
    if (node != 0) {                                                                 // 401221d4
        const int32_t next = ps2ptr<::manager::DsysFile>(static_cast<uint32_t>(node))->next;  // 401221e0
        const int32_t open = *openHead;                                              // 401221e8
        *freeHead = next;                                                            // 401221ec
        ps2ptr<::manager::DsysFile>(static_cast<uint32_t>(node))->next = open;       // 401221f0
        *openHead = node;                                                            // 401221f4
    }

    int32_t result = 0;                                           // 401221fc (always-run delay slot)
    if (node != 0) {                                              // 401221f8
        result = node;                                            // 40122204
        ps2ptr<::manager::DsysFile>(static_cast<uint32_t>(node))->flags = 1;  // 40122208
        ps2ptr<::manager::DsysFile>(static_cast<uint32_t>(node))->mode = 0;   // 40122210
        if (prepareExcelAutoModFile(node, name, 1) < 0)
            result = 0;               // 40122214 / 4012221c slti / 20 movn
        if (result == 0) {            // 40122224 bne s1,zero -> skip
            int32_t cur = *openHead;  // 4012222c
            int32_t prev = 0;         // 40122234
            bool found = false;
            while (cur != 0) {  // 40122230 / 40122248
                if (cur == node) {
                    found = true;
                    break;
                }  // 40122238
                prev = cur;                                                  // 40122240
                cur = ps2ptr<::manager::DsysFile>(static_cast<uint32_t>(cur))->next;  // 40122244
            }
            if (found) {
                const int32_t nxt =
                    ps2ptr<::manager::DsysFile>(static_cast<uint32_t>(cur))->next;  // 4012225c (always-run delay slot)
                if (prev != 0)
                    ps2ptr<::manager::DsysFile>(static_cast<uint32_t>(prev))->next = nxt;  // 40122264
                else
                    *openHead = nxt;                                                // 40122268
                ps2ptr<::manager::DsysFile>(static_cast<uint32_t>(node))->next = *freeHead;  // 40122270 / 74
                *freeHead = node;                                                   // 40122278
            }
        }
    }

    if (out != nullptr) {  // 4012227c
        if (result == 0)
            *out = 0;  // 40122284 BEQL delay slot
        else
            *out = dsysGetFileStatSize(name);  // 4012228c jal a0=s3 / 40122294
    }
    return result;  // 40122280 / 40122298
}

// Exact port of seSetVol (PREVIEW MANAGER 0x402D1708)
// UPGRADED: mods -- seSetVol is hookable
inline void seSetVol(int32_t* sfx, float volume) {
    AOM_MOD_HOOK(seSetVol, sfx, volume);
    reinterpret_cast<::kernel::SndSepPlayer*>(sfx)->baseVolScale = volume;  // 4012170c
}

// Exact port of seStop (PREVIEW MANAGER 0x402D1710)
// UPGRADED: mods -- seStop is hookable
inline void seStop(std::int32_t handle) {
    AOM_MOD_HOOK(seStop, handle);
    ::kernel::ps2mem::ps2ptr<::kernel::SndSepPlayer>(static_cast<std::uint32_t>(handle))->deleteFn = 0;
    ::kernel::sndSepStopReq(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(handle)));
}

int32_t sePlay(int32_t soundID);

// Exact port of sePlaySystemSound (PREVIEW MANAGER 0x402D16B0)
// sePlay with t1 = 1 (0x401216E8), the type sndSepReq packs into bits 34..36 of the record.
// UPGRADED: mods -- sePlaySystemSound is hookable
inline int32_t sePlaySystemSound(int32_t seId) {
    AOM_MOD_HOOK(sePlaySystemSound, seId);
    extern int32_t DldSysUndefSymbol;  // v1, the DldSysUndefSymbol word (401216b8)
    int32_t result = 0;                // 401216d8 (delay, always)
    if (seId != *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(DldSysUndefSymbol))) {  // 401216d0/d4
        result = ::kernel::sndSepReq(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::seHandlerNodeLink), 0, 0, seId,
            0, 1, 0);  // 401216ec
    }
    return result;  // 401216fc
}

void dsysFileInit();

void nicosysdInit();

inline void dsysFileInit();
inline void nicosysdInit();
// Exact port of dsysInit (PREVIEW MANAGER 0x402D2060):
// UPGRADED: mods -- dsysInit is hookable
inline void dsysInit() {
    AOM_MOD_HOOK(dsysInit);
    dsysFileInit();
    nicosysdInit();
}

}  // namespace manager
