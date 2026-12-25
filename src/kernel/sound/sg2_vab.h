#pragma once
#include "../kernel_decls.h"
#include "sg2_iop_backend.h"
#include "sg2_vab_struct.h"

// sndBDOpen's two MANAGER code words (DEFINED in src/link/link_bridges.h): the feed returns the
// byte count it staged, 0 at the end; the pump takes nothing and returns nothing.
extern "C" std::int32_t aomcc_sndBDOpenFeed(std::uint32_t ps2CodeWord);
extern "C" void aomcc_sndBDOpenPump(std::uint32_t ps2CodeWord);

namespace kernel {
// Exact port of Sg2RemoteDmaTransStatus (PREVIEW KERNEL 0x40024560)
// UPGRADED: mods -- Sg2RemoteDmaTransStatus is hookable
// Six instructions, one load,
inline int32_t Sg2RemoteDmaTransStatus(int32_t ch) {
    AOM_MOD_HOOK(Sg2RemoteDmaTransStatus, ch);
    return *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(
        static_cast<uintptr_t>(cell::kernel::sg2RemoteDmaTransStatus) + static_cast<uintptr_t>(ch) * 20u));
}

inline int32_t Sg2RemoteGetAdpStmAdr(int32_t slot) {
    return *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(
        static_cast<uintptr_t>(cell::kernel::sg2RemoteAdpStmAdr) + static_cast<uintptr_t>(slot) * 4u));
}
// Exact port of Sg2RemoteGetDspChangeStatus (PREVIEW KERNEL 0x400245C0)
// preview / 0x40025D10 retail.
// UPGRADED: mods -- Sg2RemoteGetDspChangeStatus is hookable
inline int32_t Sg2RemoteGetDspChangeStatus(int32_t slot) {
    AOM_MOD_HOOK(Sg2RemoteGetDspChangeStatus, slot);
    return *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(
        static_cast<uintptr_t>(cell::kernel::sg2RemoteDspChangeStatus) + static_cast<uintptr_t>(slot) * 4u));
}

inline int32_t Sg2RemoteGetPcmStmTransOffset() {
    return sg2RemotePcmStmTransOffset();
}

inline int32_t Sg2RemoteGetSlotReleaseLv(int32_t slot) {
    return *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(
        static_cast<uintptr_t>(cell::kernel::sg2RemoteReply) + static_cast<uintptr_t>(slot) * 4u));
}

// Exact port of Sg2RemoteInit (PREVIEW KERNEL 0x400247E8)
// The bind retries until the IOP fills the client's server word (+0x24); sceSifBindRpc is the
// rule-4(a) host equivalent in sg2_iop_backend.h. 0x40024870..8C is a fixed delay loop with no
// side effect.
inline int32_t Sg2RemoteInit() {
    std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::kernel::sg2RemoteCmdRing)), 0,
                8192);                                                                         // 40024808
    sg2RemoteCmdWrite() = 0;                                                                   // 40024828
    sg2RemoteCmdRead() = 0;                                                                    // 40024834
    std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::kernel::sg2RemoteDmaRing)), 0,
                640);                                                                          // 40024830
    sg2RemoteDmaRead() = 0;                                                                    // 40024840
    sg2RemoteDmaWrite() = 0;                                                                   // 40024844
    do {
        if (sceSifBindRpc(cell::kernel::sg2RemoteClient, 0x11223344u, 0) < 0)
            return -1;  // 40024854 / 5c
    } while (*::kernel::ps2mem::ps2ptr<const int32_t>(
                 static_cast<std::uint32_t>(cell::kernel::sg2RemoteClientServer)) == 0);  // 40024890/94
    Sg2CtrlEntryTickProcById(
        4, ::kernel::name_registry::handleOf(
               ::kernel::name_registry::fn::kernel::Sg2RemoteTickProc));  // 400248a4, Sg2RemoteTickProc
    return 0;                                                             // 400248a8
}

// Exact port of Sg2RemoteSend (PREVIEW KERNEL 0x40024420)
// UPGRADED: mods -- Sg2RemoteSend is hookable
// THIRTY-SIX instructions
inline int32_t Sg2RemoteSend(int32_t cmd, int32_t p1, int32_t p2, int32_t p3) {
    AOM_MOD_HOOK(Sg2RemoteSend, cmd, p1, p2, p3);
    int32_t* const index = &sg2RemoteCmdWrite();
    int32_t* const rec = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(  // 4002443c lw v0,0(s0)
        static_cast<uintptr_t>(cell::kernel::sg2RemoteCmdRing) +                        // 40024440 sll v0,v0,4
        static_cast<uintptr_t>(static_cast<uint32_t>(*index * 16))));
    rec[0] = cmd;
    rec[1] = p1;
    rec[2] = p2;
    rec[3] = p3;
    iosDI();                      // 40024460 jal DIntr
    *index = (*index + 1) % 512;  // 40024468..40024490
    iosEI();                      // 40024494 jal EIntr
    return 0;                     // daddu v0,zero,zero
}

// Exact port of Sg2RemoteSendDmaCom (PREVIEW KERNEL 0x400244B0)
// UPGRADED: mods -- Sg2RemoteSendDmaCom is hookable
// FORTY-THREE instructions
inline int32_t Sg2RemoteSendDmaCom(int32_t cmd, int32_t p1, int32_t p2, int32_t p3) {
    AOM_MOD_HOOK(Sg2RemoteSendDmaCom, cmd, p1, p2, p3);
    int32_t* const index = &sg2RemoteDmaWrite();
    const int32_t slot = *index;  // 400244d4 lw s1,0(s0)
    int32_t* const rec = ::kernel::ps2mem::ps2ptr<int32_t>(
        static_cast<std::uint32_t>(static_cast<uintptr_t>(cell::kernel::sg2RemoteDmaRing) +  // sll/addu/sll = slot*20
                                   static_cast<uintptr_t>(static_cast<uint32_t>(slot * 20))));
    rec[4] = -1;
    rec[0] = cmd;
    rec[1] = p1;
    rec[2] = p2;
    rec[3] = p3;
    iosDI();                     // 40024508 jal DIntr
    *index = (*index + 1) % 32;  // 40024510..40024538
    iosEI();                     // 4002453c jal EIntr
    return slot;                 // daddu v0,s1,zero
}

// Exact port of Sg2RemoteSyncStatus (PREVIEW KERNEL 0x400245D8)
// A tail thunk to sceSifCheckStatRpc on the client block; non-zero makes tickProcSound skip
// Sg2CtrlTickProc for the tick.
inline int32_t Sg2RemoteSyncStatus() {
    return sceSifCheckStatRpc(cell::kernel::sg2RemoteClient);  // 400245ec j
}

// Exact port of Sg2VabBdOpen (PREVIEW KERNEL 0x4002C940)
// UPGRADED: mods -- Sg2VabBdOpen is hookable
// TWENTY-SIX instructions
inline int32_t Sg2VabBdOpen(int32_t vabId, const uint8_t* bdData) {
    AOM_MOD_HOOK(Sg2VabBdOpen, vabId, bdData);
    if (vab_check_alive(vabId) == 0)
        return -1;                                                                      // bnel v0,zero / addiu -1
    ::sg2VabTable()[vabId].bd =                                                      // sw s1,12(s0)
        static_cast<int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bdData)));
    return 0;  // daddu v0,zero,zero
}

// Exact port of Sg2VabClose (PREVIEW KERNEL 0x4002C9A8)
// UPGRADED: mods -- Sg2VabClose is hookable
// TWENTY-ONE instructions
inline int32_t Sg2VabClose(int32_t vabId) {
    AOM_MOD_HOOK(Sg2VabClose, vabId);
    if (vab_check_alive(vabId) == 0)
        return -1;                // bne v0,zero / addiu v0,zero,-1
    Sg2SmfpVabStopSndOff(vabId);  // jal Sg2SmfpVabStopSndOff
    Sg2SepVabStopSndOff(vabId);   // jal Sg2SepVabStopSndOff
    return Sg2VabHdClose(vabId);  // j 0x4002CA00 (TAIL)
}

// Exact port of Sg2VabGetBdSize (PREVIEW KERNEL 0x4002C8B8)
// UPGRADED: mods -- Sg2VabGetBdSize is hookable
// THIRTY-THREE instructions
inline int32_t Sg2VabGetBdSize(int32_t vabId) {
    AOM_MOD_HOOK(Sg2VabGetBdSize, vabId);
    if (vab_check_alive(vabId) == 0)
        return -1;  // bnel v0,zero / addiu -1
    Sg2Vab* const rec = &::sg2VabTable()[vabId];
    if (rec->type == 0)
        return -1;                             // lw v0,0(s0) / beq
    const int32_t hd = rec->hd;                // lw v1,20(v0)
    return *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(  // lw v0,4(v1)
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hd)) + 4u));
}

// Exact port of Sg2VabHdClose (PREVIEW KERNEL 0x4002CA00)
// UPGRADED: mods -- Sg2VabHdClose is hookable
// FORTY-EIGHT instructions
inline int32_t Sg2VabHdClose(int32_t vabId) {
    AOM_MOD_HOOK(Sg2VabHdClose, vabId);
    if (vab_check_alive(vabId) == 0)
        return -1;  // bne v0,zero / addiu -1
    Sg2Vab* const rec = &::sg2VabTable()[vabId];
    rec->type = 0;
    rec->unused_hdAddr = 0;
    rec->velTbl = 0;
    rec->unused_08 = 0;
    rec->hd = 0;
    rec->bd = 0;
    rec->lfoTbl = 0;
    rec->seMasterVol = 0;
    rec->lfoBase = 0;
    rec->velCount = 0;
    rec->lfoCount = 0;
    return 0;
}

// Exact port of Sg2VabParseHeader (PREVIEW KERNEL 0x4002C318)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2VabParseHeader is hookable
// the file-static VAB-header parser Sg2VabHdOpen calls.
inline int32_t Sg2VabParseHeader(Sg2Vab* rec, uint8_t* hd) {
    AOM_MOD_HOOK(Sg2VabParseHeader, rec, hd);
    if (*reinterpret_cast<const int32_t*>(hd + 12) != static_cast<int32_t>(0x64685353))
        return -1;  // "SShd"
    if (rec->type != 0)
        return -1;
    rec->type = (*reinterpret_cast<const int32_t*>(hd + 124) != -1) ? 4 : 3;
    rec->unused_hdAddr = static_cast<int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(hd)));
    for (std::uint32_t k = 0; k < 6u; ++k) {  // 4002c358..4002c410
        const int32_t off = *reinterpret_cast<const int32_t*>(hd + 0x10 + k * 4u);
        *reinterpret_cast<int32_t*>(hd + 0x30 + k * 4u) =
            (off == -1) ? 0
                        : static_cast<int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(hd)) +
                                               static_cast<std::uint32_t>(off));
    }
    rec->hd =  // sw a2,20(a0) -- ALWAYS
        static_cast<int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(hd)));
    const int32_t vel = *reinterpret_cast<const int32_t*>(hd + 52);
    if (vel != 0) {
        rec->velCount = *::kernel::ps2mem::ps2ptr<const uint16_t>(static_cast<std::uint32_t>(vel));
        rec->velTbl = vel + 2;
    } else {
        rec->velTbl = 0;   // sw zero,28(a0)
        rec->velCount = -1;  // sw v0,24(a0)
    }
    const int32_t lfo = *reinterpret_cast<const int32_t*>(hd + 56);
    if (lfo != 0) {
        rec->lfoCount = *::kernel::ps2mem::ps2ptr<const uint16_t>(static_cast<std::uint32_t>(lfo));
        rec->lfoBase = lfo;
        rec->lfoTbl = lfo + 2;
    } else {
        rec->lfoTbl = 0;   // sw zero,40(a0)
        rec->lfoCount = -1;  // sw v0,32(a0); +36 UNTOUCHED
    }
    rec->seMasterVol = 127;  // sw v1,16(a0)
    return 0;                // daddu v0,zero,zero
}

// Exact port of Sg2VabHdOpen (PREVIEW KERNEL 0x4002C830)
// UPGRADED: mods -- Sg2VabHdOpen is hookable
// THIRTY-FOUR instructions
inline int32_t Sg2VabHdOpen(uint8_t* hdData) {
    AOM_MOD_HOOK(Sg2VabHdOpen, hdData);
    iosDI();                            // jal DIntr
    const int32_t vabId = get_vabid();  // jal 0x4002C2D8
    const int32_t parsed = Sg2VabParseHeader(&::sg2VabTable()[vabId],
                                                hdData);  // jal 0x4002C318
    const int32_t result = (parsed != -1) ? vabId : -1;   // xor v0,v0,-1 / movn s1,s0,v0
    iosEI();                                              // jal EIntr
    return result;
}

// Exact port of Sg2VabInit (PREVIEW KERNEL 0x4002CAC0)
// UPGRADED: mods -- Sg2VabInit is hookable
// SIXTEEN instructions
inline int32_t Sg2VabInit() {
    AOM_MOD_HOOK(Sg2VabInit);
    for (int32_t i = 0; i < 8; ++i)
        Sg2VabHdClose(i);  // jal 0x4002CA00 x8
    return 0;              // daddu v0,zero,zero
}

// Exact port of sndBDClose (PREVIEW KERNEL 0x4001D590):
// UPGRADED: mods -- sndBDClose is hookable
inline void sndBDClose() {
    AOM_MOD_HOOK(sndBDClose);
    /* original is empty: jr ra; nop at 0x4001D590 */
}

// Exact port of sndBDOpen (PREVIEW KERNEL 0x4001D438)
// feedFn and pumpFn are MANAGER code words, called through the link_bridges.h seams. slot+0x10 is
// the SPU address of the region the caller claimed; this function reads it and never writes it.
// UPGRADED: mods -- sndBDOpen is hookable
// Sg2DmaTransVoice's a0 is the IOP source and a1 the SPU destination (4001d4d4 / 4001d4e4).
inline int32_t sndBDOpen(SndVabSlot* slot, uint32_t feedFn, int32_t eeBuf, int32_t iopSize, uint32_t pumpFn) {
    AOM_MOD_HOOK(sndBDOpen, slot, feedFn, eeBuf, iopSize, pumpFn);
    const intptr_t iop = iosAllocIopHeap(iopSize);  // 4001d474
    if (iop == 0)
        iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::kernel::strBDOpenNoIopArea)));                       // 4001d48c
    int32_t done = 0;                                                                             // s5
    for (;;) {
        const int32_t n = aomcc_sndBDOpenFeed(feedFn);  // 4001d524 jalr s7
        if (n == 0)
            break;                                              // 4001d530
        iosEE2IopRequest(eeBuf, static_cast<int32_t>(iop), n);  // 4001d4a8
        while (iosEE2IopEndChk() == 0) {                        // 4001d4c8
            if (pumpFn != 0)
                aomcc_sndBDOpenPump(pumpFn);  // 4001d4b8..c0
        }
        const int32_t ch = Sg2DmaTransVoice(
            static_cast<int32_t>(iop),  // 4001d4e0
            reinterpret_cast<const void*>(static_cast<uintptr_t>(static_cast<uint32_t>(slot->bdCallback + done))), n);
        while (Sg2DmaTransStatus(ch) != 0) {  // 4001d510
            if (pumpFn == 0)
                iosWaitIdleThread();  // 4001d4f8
            else
                aomcc_sndBDOpenPump(pumpFn);  // 4001d508
        }
        done += n;  // 4001d520
    }
    if (slot->sg2VabId >= 0 && slot->bdCallback != 0) {                 // 4001d53c / 548
        Sg2VabBdOpen(slot->sg2VabId, reinterpret_cast<const uint8_t*>(  // 4001d550
                                         static_cast<uintptr_t>(static_cast<uint32_t>(slot->bdCallback))));
    }
    return iosFreeIopHeap(iop);  // 4001d558
}

// Exact port of sndVabCreate (PREVIEW KERNEL 0x4001D338)
// UPGRADED: mods -- sndVabCreate is hookable
// TWENTY-NINE instructions
inline SndVabSlot* sndVabCreate() {
    AOM_MOD_HOOK(sndVabCreate);
    for (int32_t i = 0; i < 20; ++i) {  // 4001d370 slti v0,t0,20
        SndVabSlot* const slot =
            ::kernel::ps2mem::ps2ptr<SndVabSlot>(static_cast<std::uint32_t>(cell::kernel::sndVabSlots)) +
            i;                              // addiu a3,a3,28
        const int32_t flags = slot->flags;  // 4001d350 lw a2,0(a3)
        if ((flags & 1) == 0) {             // 4001d35c/60 andi 1 / beq
            slot->flags = flags | 1;        // 4001d390/98 ori 1 / sw 0(t1)
            slot->sg2VabId = -1;            // 4001d394/a0 addiu -1 / sw 4(a0)
            slot->bdCallback = 0;           // 4001d3a8 sw zero,16(a1)
            return slot;                    // 4001d39c daddu v0,t1,zero
        }
    }
    return nullptr;  // 4001d380 daddu v0,zero,zero
}

// Exact port of sndVabDelete (PREVIEW KERNEL 0x4001D3B0)
// UPGRADED: mods -- sndVabDelete is hookable
// FIVE instructions
inline void sndVabDelete(SndVabSlot* slot) {
    AOM_MOD_HOOK(sndVabDelete, slot);
    slot->flags &= ~1;  // and v0,v0,-2 / sw v0,0(a0)
}

// Exact port of sndVabHDClose (PREVIEW KERNEL 0x4001D420)
// UPGRADED: mods -- sndVabHDClose is hookable
// SIX instructions
inline int32_t sndVabHDClose(SndVabSlot* slot) {
    AOM_MOD_HOOK(sndVabHDClose, slot);
    return Sg2VabClose(slot->sg2VabId);  // lw a0,4(a0) ; j 0x4002C9A8
}

// Exact port of sndVabHDOpen (PREVIEW KERNEL 0x4001D3C8)
// UPGRADED: mods -- sndVabHDOpen is hookable
// TWENTY-TWO instructions
inline int32_t sndVabHDOpen(SndVabSlot* slot, uint8_t* hdData, int32_t hdSize) {
    AOM_MOD_HOOK(sndVabHDOpen, slot, hdData, hdSize);
    slot->hdSize = hdSize;                                      // 4001d3dc sw a2,8(s0)
    slot->hdData = static_cast<int32_t>(static_cast<uint32_t>(  // 4001d3e4 sw a1,12(s0)
        reinterpret_cast<uintptr_t>(hdData)));                  //   4-byte PS2 cell
    const int32_t sg2Id = Sg2VabHdOpen(hdData);                 // 4001d3e0 jal Sg2VabHdOpen
    slot->sg2VabId = sg2Id;                                     // 4001d3ec sw v0,4(s0) -- ALWAYS
    if (sg2Id < 0)
        return sg2Id;                     // 4001d3e8 bltz v0,0x4001d410
    const int32_t bd = slot->bdCallback;  // 4001d3f0 lw a1,16(s0)
    if (bd == 0)
        return sg2Id;                                             // 4001d3f4 beq a1,zero
    return Sg2VabBdOpen(sg2Id, reinterpret_cast<const uint8_t*>(  // 4001d404 j Sg2VabBdOpen
                                   static_cast<uintptr_t>(static_cast<uint32_t>(bd))));
}

// Exact port of sndVabInit (PREVIEW KERNEL 0x4001D598)
// UPGRADED: mods -- sndVabInit is hookable
// THIRTEEN instructions
inline void sndVabInit() {
    AOM_MOD_HOOK(sndVabInit);
    for (int32_t i = 0; i < 20; ++i) {  // a0 = 19 down to -1
        int32_t* const flags =
            &(::kernel::ps2mem::ps2ptr<SndVabSlot>(static_cast<std::uint32_t>(cell::kernel::sndVabSlots)) + i)
                 ->flags;  // addiu v1,v1,28
        *flags &= -2;  // lw / and a1 = -2 / sw
    }
}

// Exact port of vab_check_alive (PREVIEW KERNEL 0x4002C4B0)
// UPGRADED: mods -- vab_check_alive is hookable
// FIFTEEN instructions
inline int32_t vab_check_alive(int32_t vabId) {
    AOM_MOD_HOOK(vab_check_alive, vabId);
    if (vabId < 0)
        return 0;  // bltz a0
    if (!(vabId < 8))
        return 0;  // slti v1,a0,8 / beq
    return ::sg2VabTable()[vabId].type != 0 ? 1 : 0;  // lw v0,24576(v0) / sltu v0,zero,v0
}

// Exact port of vab_get_info (PREVIEW KERNEL 0x4002C4F0)
// UPGRADED: mods -- vab_get_info is hookable
// FIFTEEN instructions
inline int32_t vab_get_info(int32_t vabId, int32_t* outBdAddr, int32_t* outType) {
    AOM_MOD_HOOK(vab_get_info, vabId, outBdAddr, outType);
    Sg2Vab* const rec = &::sg2VabTable()[vabId];
    *outBdAddr = rec->bd;
    *outType = rec->type;
    return 0;
}

// Exact port of vab_get_lfotbl_param (PREVIEW KERNEL 0x4002C790):
// UPGRADED: mods -- vab_get_lfotbl_param is hookable
inline const uint8_t* vab_get_lfotbl_param(int32_t vabId, int32_t* outCount, int32_t* outBase) {
    AOM_MOD_HOOK(vab_get_lfotbl_param, vabId, outCount, outBase);
    const Sg2Vab* const rec = &::sg2VabTable()[vabId];
    const int32_t base = rec->lfoBase;
    const int32_t count = rec->lfoCount;
    *outBase = base;
    *outCount = count;
    return reinterpret_cast<const uint8_t*>(static_cast<std::uintptr_t>(  // delay-slot load
        static_cast<std::uint32_t>(rec->lfoTbl)));
}

// Exact port of vab_get_progchunk (PREVIEW KERNEL 0x4002C690)
// UPGRADED: mods -- vab_get_progchunk is hookable
// FORTY-THREE instructions
inline const uint8_t* vab_get_progchunk(int32_t vabId, int32_t index) {
    AOM_MOD_HOOK(vab_get_progchunk, vabId, index);
    if (vab_check_alive(vabId) == 0)
        return nullptr;  // beql v0,zero
    const int32_t hd = ::sg2VabTable()[vabId].hd;  // lw v1,20(s0)
    if (hd == 0)
        return nullptr;                                           // beq v1,zero
    const int32_t chunkAddr = *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(  // lw a2,48(v1)
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hd)) + 48u));
    if (chunkAddr == 0)
        return nullptr;  // beq a2,zero
    if ((chunkAddr & 1) != 0)
        return nullptr;  // andi v1,a2,1 / bne
    const uint8_t* const chunk =
        reinterpret_cast<const uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(chunkAddr)));
    if (*reinterpret_cast<const uint16_t*>(chunk) <  // lhu v1,0(a2)
        static_cast<std::uint32_t>(index))
        return nullptr;                                         // sltu v1,v1,s1 / bnel
    const uint16_t entry = *reinterpret_cast<const uint16_t*>(  // lhu a0,0(v1)
        chunk + static_cast<std::uint32_t>(index) * 2u + 2u);
    if (entry == 0xFFFFu)
        return nullptr;    // beq a0,a1 (ori 0xffff)
    return chunk + entry;  // addu v0,a2,v0
}

// Exact port of vab_get_semastervol (PREVIEW KERNEL 0x4002C808) -- the read half of the pair whose
// UPGRADED: mods -- vab_get_semastervol is hookable
inline int32_t vab_get_semastervol(int32_t vabId) {
    AOM_MOD_HOOK(vab_get_semastervol, vabId);
    return ::sg2VabTable()[vabId].seMasterVol;
}

// Exact port of vab_get_seprogchunk (PREVIEW KERNEL 0x4002C5F8)
// UPGRADED: mods -- vab_get_seprogchunk is hookable
// THIRTY-EIGHT instructions
inline const uint8_t* vab_get_seprogchunk(int32_t vabId, int32_t index) {
    AOM_MOD_HOOK(vab_get_seprogchunk, vabId, index);
    if (vab_check_alive(vabId) == 0)
        return nullptr;  // beql v0,zero
    const int32_t hd = ::sg2VabTable()[vabId].hd;  // lw v1,20(s0)
    if (hd == 0)
        return nullptr;                                           // beq v1,zero
    const int32_t chunkAddr = *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(  // lw a0,68(v1)
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hd)) + 68u));
    if (chunkAddr == 0)
        return nullptr;  // beq a0,zero
    if ((chunkAddr & 1) != 0)
        return nullptr;  // andi v1,a0,1 / bne
    const uint8_t* const chunk =
        reinterpret_cast<const uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(chunkAddr)));
    if (*reinterpret_cast<const uint16_t*>(chunk) <  // lhu v1,0(a0)
        static_cast<std::uint32_t>(index))
        return nullptr;                                                       // sltu v1,v1,s1 / bnel
    return chunk + *reinterpret_cast<const uint16_t*>(                        // lhu v0,2(v1)
                       chunk + static_cast<std::uint32_t>(index) * 2u + 2u);  // addu v0,a0,v0
}

// Exact port of vab_get_seseq (PREVIEW KERNEL 0x4002C530)
// UPGRADED: mods -- vab_get_seseq is hookable
// FORTY-NINE instructions
inline const uint8_t* vab_get_seseq(int32_t vabId, int32_t seqIdx, int32_t subIdx) {
    AOM_MOD_HOOK(vab_get_seseq, vabId, seqIdx, subIdx);
    if (vab_check_alive(vabId) == 0)
        return nullptr;  // beql v0,zero
    const int32_t hd = ::sg2VabTable()[vabId].hd;  // lw v1,20(s0)
    if (hd == 0)
        return nullptr;                                           // beq v1,zero
    const int32_t chunkAddr = *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(  // lw a2,60(v1)
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(hd)) + 60u));
    if (chunkAddr == 0)
        return nullptr;  // beq a2,zero
    const uint8_t* const chunk =
        reinterpret_cast<const uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(chunkAddr)));
    if (*reinterpret_cast<const uint16_t*>(chunk) <  // lhu v1,0(a2)
        static_cast<std::uint32_t>(seqIdx))
        return nullptr;  // sltu v1,v1,s1 / bnel
    const std::uint32_t sub =
        static_cast<std::uint32_t>(  // lhu v1,2(a0)
            *reinterpret_cast<const uint16_t*>(chunk + static_cast<std::uint32_t>(seqIdx) * 2u + 2u)) >>
        1;                                                      // srl v1,v1,1
    if (*reinterpret_cast<const uint16_t*>(chunk + sub * 2u) <  // lhu a0,0(v1)
        static_cast<std::uint32_t>(subIdx))
        return nullptr;                                                                // sltu a0,a0,s2 / bne
    return chunk + *reinterpret_cast<const uint16_t*>(                                 // lhu v0,2(a1)
                       chunk + (sub + static_cast<std::uint32_t>(subIdx)) * 2u + 2u);  // addu v0,a2,v0
}

// Exact port of vab_get_splitchunk (PREVIEW KERNEL 0x4002C740)
// UPGRADED: mods -- vab_get_splitchunk is hookable
// FIVE instructions
inline const uint8_t* vab_get_splitchunk(const uint8_t* progEntry) {
    AOM_MOD_HOOK(vab_get_splitchunk, progEntry);
    return progEntry != nullptr ? progEntry + 8 : nullptr;  // addiu 8 / movz v0,zero,v1
}

// Exact port of vab_get_veltbl (PREVIEW KERNEL 0x4002C758)
// UPGRADED: mods -- vab_get_veltbl is hookable
// FOURTEEN instructions
inline const uint8_t* vab_get_veltbl(int32_t vabId, int32_t* outCount) {
    AOM_MOD_HOOK(vab_get_veltbl, vabId, outCount);
    const Sg2Vab* const rec = &::sg2VabTable()[vabId];
    const int32_t count = rec->velCount;  // lw a2,8(a0)
    const int32_t tbl = rec->velTbl;    // lw v0,12(v1)
    *outCount = count;                  // sw a2,0(a1)
    return reinterpret_cast<const uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(tbl)));
}

// Exact port of vab_set_semastervol (PREVIEW KERNEL 0x4002C7D8). Twelve instructions, no calls:
// UPGRADED: mods -- vab_set_semastervol is hookable
inline int32_t vab_set_semastervol(int32_t vabId, int32_t vol) {
    AOM_MOD_HOOK(vab_set_semastervol, vabId, vol);
    int32_t* slot = &::sg2VabTable()[vabId].seMasterVol;
    const int32_t prev = *slot;  // lw v0,0(v1)
    *slot = vol;                 // sw a1,0(v1)  (delay slot -- always runs)
    return prev;
}

}  // namespace kernel
