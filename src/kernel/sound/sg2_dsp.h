#pragma once
#include "../kernel_decls.h"
#include "sg2_ctrl_tick_entry_struct.h"

// Sg2Ctrl tick-proc seam (DEFINED in src/link/link_bridges.h): executes the PS2 code word a
// 0x400C04C0 proc cell holds, at Sg2CtrlTickProc's `jalr` below.
extern "C" void aomcc_sg2CtrlTickProc(std::uint32_t ps2CodeWord);

namespace kernel {
// Exact port of Sg2ChipInit (PREVIEW KERNEL 0x4001E3D0) -- THIRTEEN instructions, zero arguments
// UPGRADED: mods -- Sg2ChipInit is hookable
inline int32_t Sg2ChipInit() {
    AOM_MOD_HOOK(Sg2ChipInit);
    Sg2CtrlSetTickTime(0);       // jal 0x4001E660, a0 = 0 in the delay slot
    Sg2RemoteSend(17, 0, 0, 0);  // jal 0x40024420, cmd 17
    return 0;                    // daddu v0,zero,zero
}

// Exact port of Sg2ChipInitHot (PREVIEW KERNEL 0x4001E408)
// UPGRADED: mods -- Sg2ChipInitHot is hookable
inline int32_t Sg2ChipInitHot() {
    AOM_MOD_HOOK(Sg2ChipInitHot);
    Sg2RemoteSend(17, 1, 0, 0);  // 4001e41c, cmd 17 p1 1: sceSdInit(1) on the IOP
    return 0;
}

// Exact port of Sg2ChipSetDigitalOutputMode (PREVIEW KERNEL 0x4001E3A0)
// UPGRADED: mods -- Sg2ChipSetDigitalOutputMode is hookable
inline int32_t Sg2ChipSetDigitalOutputMode(int32_t mode) {
    AOM_MOD_HOOK(Sg2ChipSetDigitalOutputMode, mode);
    Sg2RemoteSend(5, 1, mode, 0);  // 4001e3b4, cmd 5 p1 1: SetCoreAttr(SPDIF_MODE, mode) on the IOP
    return 0;
}

// Exact port of Sg2CtrlEntryTickProc (PREVIEW KERNEL 0x4001E440)
// UPGRADED: mods -- Sg2CtrlEntryTickProc is hookable
// THIRTY-SEVEN instructions
inline int32_t Sg2CtrlEntryTickProc(std::uint32_t func) {
    AOM_MOD_HOOK(Sg2CtrlEntryTickProc, func);
    iosDI();                            // jal DIntr
    int32_t result = -1;                // addiu s1,zero,-1
    for (int32_t i = 0; i < 16; ++i) {  // slti v0,a0,16
        Sg2CtrlTickEntry* const entry = ::kernel::ps2mem::ps2ptr<Sg2CtrlTickEntry>(
            static_cast<std::uint32_t>(cell::kernel::sg2CtrlTickProcTable) + static_cast<std::uint32_t>(i) * 8u);
        if (::kernel::name_registry::functionOf(static_cast<uint32_t>(entry->func)) ==
            ::kernel::name_registry::fn::kernel::nopFileCallback) {
            Sg2CtrlEntryTickProcById(i, func);
            result = 0;
            break;
        }
    }
    iosEI();  // jal EIntr
    return result;
}

// Exact port of Sg2CtrlEntryTickProcById (PREVIEW KERNEL 0x4001E4D8)
// UPGRADED: mods -- Sg2CtrlEntryTickProcById is hookable
// SIXTEEN instructions
inline int32_t Sg2CtrlEntryTickProcById(int32_t id, std::uint32_t func) {
    AOM_MOD_HOOK(Sg2CtrlEntryTickProcById, id, func);
    Sg2CtrlTickEntry* const entry =
        ::kernel::ps2mem::ps2ptr<Sg2CtrlTickEntry>(static_cast<std::uint32_t>(cell::kernel::sg2CtrlTickProcTable) +
                                                   static_cast<std::uint32_t>(id * 8));  // sll v1,a3,3
    if (::kernel::name_registry::functionOf(static_cast<uint32_t>(entry->func)) !=       // lw a0,0(a2)
        ::kernel::name_registry::fn::kernel::nopFileCallback)
        return -1;
    entry->func = static_cast<int32_t>(func);
    entry->ticks = 0;
    return id;
}

// Exact port of Sg2CtrlGetTickMode (PREVIEW KERNEL 0x4001E650)
// UPGRADED: mods -- Sg2CtrlGetTickMode is hookable
// THREE instructions
inline int32_t Sg2CtrlGetTickMode() {
    AOM_MOD_HOOK(Sg2CtrlGetTickMode);
    return sg2CtrlTickMode();
}

// Exact port of Sg2CtrlGetTickTime (PREVIEW KERNEL 0x4001E678)
// UPGRADED: mods -- Sg2CtrlGetTickTime is hookable
// THREE instructions
inline int32_t Sg2CtrlGetTickTime() {
    AOM_MOD_HOOK(Sg2CtrlGetTickTime);
    return sg2CtrlTickTime();
}

// Exact port of Sg2CtrlInit (PREVIEW KERNEL 0x4001E688)
// UPGRADED: mods -- Sg2CtrlInit is hookable
// TWENTY-ONE instructions
inline int32_t Sg2CtrlInit() {
    AOM_MOD_HOOK(Sg2CtrlInit);
    for (int32_t i = 0; i < 16; ++i) {  // a0 = 15 down to -1
        Sg2CtrlTickEntry* const entry = ::kernel::ps2mem::ps2ptr<Sg2CtrlTickEntry>(
            static_cast<std::uint32_t>(cell::kernel::sg2CtrlTickProcTable) + static_cast<std::uint32_t>(i) * 8u);
        entry->func =  // sw v0,0(v1)
            static_cast<int32_t>(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::kernel::nopFileCallback));  // the `jr ra` empty proc
        entry->ticks = 0;                                                // sw zero,4(v1)
    }
    Sg2CtrlSetTickTime(0);  // jal 0x4001E660, a0 = 0
    return 0;               // daddu v0,zero,zero
}

// Exact port of Sg2CtrlRemoveTickProc (PREVIEW KERNEL 0x4001E518)
// UPGRADED: mods -- Sg2CtrlRemoveTickProc is hookable
// FORTY-SIX instructions
inline int32_t Sg2CtrlRemoveTickProc(std::uint32_t func) {
    AOM_MOD_HOOK(Sg2CtrlRemoveTickProc, func);
    iosDI();              // jal DIntr
    int32_t result = -1;  // addiu s1,zero,-1
    const int32_t want = static_cast<int32_t>(func);
    if (*::kernel::ps2mem::ps2ptr<const int32_t>(                                       // lw v0,0(v1)
            static_cast<std::uint32_t>(cell::kernel::sg2CtrlTickProcTable)) == want) {  // bne v0,s0
        sg2CtrlTickProcArg0() = 0;
        sg2CtrlTickProcTable() = static_cast<int32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::nopFileCallback));
        result = 0;  // daddu s1,zero,zero
    } else {
        for (int32_t i = 1; i < 16; ++i) {  // a1 = 1.. ; slti v0,a1,16
            Sg2CtrlTickEntry* const entry = ::kernel::ps2mem::ps2ptr<Sg2CtrlTickEntry>(
                static_cast<std::uint32_t>(cell::kernel::sg2CtrlTickProcTable) + static_cast<std::uint32_t>(i) * 8u);
            if (entry->func == want) {  // lw v0,0(a0) / bnel
                entry->ticks = 0;       // sw zero,4(v1)
                entry->func =           // sw v0,0(a0)
                    static_cast<int32_t>(
                        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::nopFileCallback));
                result = 0;  // daddu s1,zero,zero
                break;
            }
        }
    }
    iosEI();  // jal EIntr
    return result;
}

// Exact port of Sg2CtrlSetTickMode (PREVIEW KERNEL 0x4001E638)
// (retail 0x4001FD88), FIVE instructions
// UPGRADED: mods -- Sg2CtrlSetTickMode is hookable
inline int32_t Sg2CtrlSetTickMode(int32_t mode) {
    AOM_MOD_HOOK(Sg2CtrlSetTickMode, mode);
    int32_t* const cell = &sg2CtrlTickMode();
    const int32_t prev = *cell;  // lw v0,0(v1)
    *cell = mode;                // sw a0,0(v1)
    return prev;
}

// Exact port of Sg2CtrlSetTickTime (PREVIEW KERNEL 0x4001E660)
// (retail 0x4001FDB0), FIVE instructions
// UPGRADED: mods -- Sg2CtrlSetTickTime is hookable
inline int32_t Sg2CtrlSetTickTime(int32_t time) {
    AOM_MOD_HOOK(Sg2CtrlSetTickTime, time);
    int32_t* const cell = &sg2CtrlTickTime();
    const int32_t prev = *cell;  // lw v0,0(v1)
    *cell = time;                // sw a0,0(v1)
    return prev;
}

// Exact port of Sg2CtrlTickProc (PREVIEW KERNEL 0x4001E5D0)
// (retail 0x4001FD20), TWENTY-FIVE
// UPGRADED: mods -- Sg2CtrlTickProc is hookable
inline void Sg2CtrlTickProc() {
    AOM_MOD_HOOK(Sg2CtrlTickProc);
    ++sg2CtrlTickTime();                // tick time
    for (int32_t i = 0; i < 16; ++i) {  // s1 = 15 down to -1
        Sg2CtrlTickEntry* const entry = ::kernel::ps2mem::ps2ptr<Sg2CtrlTickEntry>(
            static_cast<std::uint32_t>(cell::kernel::sg2CtrlTickProcTable) + static_cast<std::uint32_t>(i) * 8u);
        const int32_t proc = entry->func;                         // lw v1,0(s0)
        aomcc_sg2CtrlTickProc(static_cast<std::uint32_t>(proc));  // jalr ra,v1
        ++entry->ticks;                                           // lw/addiu/sw 4(s0)
    }
}

// Exact port of Sg2DmaInit (PREVIEW KERNEL 0x4001E728)
// UPGRADED: mods -- Sg2DmaInit is hookable
// TWO instructions (0x4001E728..0x4001E72C;
inline int32_t Sg2DmaInit() {
    AOM_MOD_HOOK(Sg2DmaInit);
    return 0;  // daddu v0,zero,zero
}

// Exact port of Sg2DmaTransStatus (PREVIEW KERNEL 0x4001E710)
// UPGRADED: mods -- Sg2DmaTransStatus is hookable
// A pure TAIL-CALL THUNK, five
inline int32_t Sg2DmaTransStatus(int32_t ch) {
    AOM_MOD_HOOK(Sg2DmaTransStatus, ch);
    return Sg2RemoteDmaTransStatus(ch);  // j 0x40024560
}

// Exact port of Sg2DmaTransVoice (PREVIEW KERNEL 0x4001E6E0)
// UPGRADED: mods -- Sg2DmaTransVoice is hookable
// ELEVEN instructions
inline int32_t Sg2DmaTransVoice(int32_t iopSrc, const void* spuDst, int32_t size) {
    AOM_MOD_HOOK(Sg2DmaTransVoice, iopSrc, spuDst, size);
    return Sg2RemoteSendDmaCom(19, iopSrc,                                       // a0 = 19, a1 = arg0
                               static_cast<int32_t>(static_cast<std::uint32_t>(  // a2 = arg1, 4-byte PS2 cell
                                   reinterpret_cast<std::uintptr_t>(spuDst))),
                               size);  // a3 = arg2
}

// Exact port of Sg2DspEffectChange (PREVIEW KERNEL 0x4001E9A0)
// UPGRADED: mods -- Sg2DspEffectChange is hookable
// EIGHTY-SEVEN instructions
inline int32_t Sg2DspEffectChange(int32_t core) {
    AOM_MOD_HOOK(Sg2DspEffectChange, core);
    iosDI();  // 4001e9e4 jal DIntr
    Sg2DspCoreParams* const rec = &::sg2DspCoreParams()[core];
    const int32_t depthR = rec->depthR;              // lh a2,14(v1)
    const int32_t depthL = rec->depthL;              // lh a1,12(v1)
    const int32_t scaledR = (depthR * 32767) / 127;  // sll 15 / subu ; div  ; mflo
    const int32_t scaledL = (depthL * 32767) / 127;  // sll 15 / subu ; div1 ; mflo1
    Sg2RemoteSend(11, core,                          // 4001ea40 jal Sg2RemoteSend
                  rec->endAdr, 0);                   //   lw a2,8(a3) = end address
    Sg2RemoteSend(16, core,                          // 4001ea5c jal Sg2RemoteSend
                  rec->feedBack, 0);                 //   feedback  (0x400C055C+)
    Sg2RemoteSend(15, core,                          // 4001ea70 jal Sg2RemoteSend
                  rec->delay, 0);                    //   delay     (0x400C0558+)
    Sg2RemoteSend(14, core, scaledL, scaledR);       // 4001ea84 jal Sg2RemoteSend
    int32_t* const typeCell = &rec->type;
    const int32_t type = *typeCell;
    const int32_t masked = type & ~0x100;
    *typeCell = masked;
    Sg2RemoteSend((type & 0x100) != 0 ? 13 : 12, core, masked, 0);  // 4001eab4 jal Sg2RemoteSend
    iosEI();                                      // 4001eac4 jal EIntr
    return 0;                                     // 4001ead0 daddu v0,zero,zero
}

// Exact port of Sg2DspEffectSetDelay (PREVIEW KERNEL 0x4001E8E0)
// UPGRADED: mods -- Sg2DspEffectSetDelay is hookable
// TWENTY-FOUR instructions
inline int32_t Sg2DspEffectSetDelay(int32_t core, int32_t delay) {
    AOM_MOD_HOOK(Sg2DspEffectSetDelay, core, delay);
    iosDI();  // 4001e8f4 jal DIntr
    int32_t* const cell = reinterpret_cast<int32_t*>(
        static_cast<std::uintptr_t>(cell::kernel::sg2DspCoreEffectDelay) +    // 0x400C0548 + 0x10
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(core * 24)));  // sll/addu/sll
    const int32_t prev = *cell;                                               // lw s0,0(v1)
    *cell = delay;                                                            // sw s1,0(v1)
    iosEI();                                                                  // 4001e920 jal EIntr
    return prev;                                                              // daddu v0,s0,zero
}

// Exact port of Sg2DspEffectSetDepth (PREVIEW KERNEL 0x4001E800)
// UPGRADED: mods -- Sg2DspEffectSetDepth is hookable
// TWENTY-SIX instructions
inline int32_t Sg2DspEffectSetDepth(int32_t core, int32_t depth) {
    AOM_MOD_HOOK(Sg2DspEffectSetDepth, core, depth);
    const std::int16_t d = static_cast<std::int16_t>(depth);  // sll s0,a1,16 / sra s0,s0,16
    iosDI();                                                  // 4001e814 jal DIntr
    Sg2DspCoreParams* const rec = &::sg2DspCoreParams()[core];
    const int32_t prev = rec->depthL;  // lh s1,12(v1)
    rec->depthR = d;                   // sh s0,14(v1)
    rec->depthL = d;                   // sh s0,12(v1)  (delay slot)
    iosEI();                           // 4001e848 jal EIntr
    return prev;                       // daddu v0,s1,zero
}

// Exact port of Sg2DspEffectSetDepth2 (PREVIEW KERNEL 0x4001E868)
// UPGRADED: mods -- Sg2DspEffectSetDepth2 is hookable
// THIRTY instructions
inline int32_t Sg2DspEffectSetDepth2(int32_t core, int32_t depthL, int32_t depthR) {
    AOM_MOD_HOOK(Sg2DspEffectSetDepth2, core, depthL, depthR);
    const std::int16_t dl = static_cast<std::int16_t>(depthL);  // sll s1,a1,16 / sra
    const std::int16_t dr = static_cast<std::int16_t>(depthR);  // sll s0,a2,16 / sra
    iosDI();                                                    // 4001e884 jal DIntr
    Sg2DspCoreParams* const rec = &::sg2DspCoreParams()[core];
    rec->depthR = dr;                  // sh s0,14(v1)
    const int32_t prev = rec->depthL;  // lh s0,12(v1) -- AFTER it
    rec->depthL = dl;                  // sh s1,12(v1)  (delay slot)
    iosEI();                           // 4001e8bc jal EIntr
    return prev;                       // daddu v0,s0,zero
}

// Exact port of Sg2DspEffectSetEndAdr (PREVIEW KERNEL 0x4001E730)
// UPGRADED: mods -- Sg2DspEffectSetEndAdr is hookable
// TWENTY-FIVE instructions
inline int32_t Sg2DspEffectSetEndAdr(int32_t core, int32_t addr) {
    AOM_MOD_HOOK(Sg2DspEffectSetEndAdr, core, addr);
    iosDI();  // 4001e744 jal DIntr
    int32_t* const cell = reinterpret_cast<int32_t*>(
        static_cast<std::uintptr_t>(cell::kernel::sg2DspCoreEffectEndAdr) +  // 0x400C0548 + 8
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(core * 24)));
    const int32_t prev = *cell;  // lw s0,0(v1)
    *cell = addr;                // sw s1,0(v1)
    iosEI();                     // 4001e774 jal EIntr
    return prev;                 // daddu v0,s0,zero
}

// Exact port of Sg2DspEffectSetFeedBack (PREVIEW KERNEL 0x4001E940)
// UPGRADED: mods -- Sg2DspEffectSetFeedBack is hookable
// TWENTY-FOUR instructions
inline int32_t Sg2DspEffectSetFeedBack(int32_t core, int32_t feedback) {
    AOM_MOD_HOOK(Sg2DspEffectSetFeedBack, core, feedback);
    iosDI();  // 4001e954 jal DIntr
    int32_t* const cell = reinterpret_cast<int32_t*>(
        static_cast<std::uintptr_t>(cell::kernel::sg2DspCoreEffectFeedBack) +  // 0x400C0548 + 0x14
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(core * 24)));
    const int32_t prev = *cell;  // lw s0,0(v1)
    *cell = feedback;            // sw s1,0(v1)
    iosEI();                     // 4001e980 jal EIntr
    return prev;                 // daddu v0,s0,zero
}

// Exact port of Sg2DspEffectSetSwitch (PREVIEW KERNEL 0x4001EB00)
// UPGRADED: mods -- Sg2DspEffectSetSwitch is hookable
// NINE instructions
inline int32_t Sg2DspEffectSetSwitch(int32_t core, int32_t enable) {
    AOM_MOD_HOOK(Sg2DspEffectSetSwitch, core, enable);
    return Sg2RemoteSend(9, 0, core, enable);  // j 0x40024420
}

// Exact port of Sg2DspEffectSetType (PREVIEW KERNEL 0x4001E798)
// UPGRADED: mods -- Sg2DspEffectSetType is hookable
// TWENTY-FIVE instructions
inline int32_t Sg2DspEffectSetType(int32_t core, int32_t type) {
    AOM_MOD_HOOK(Sg2DspEffectSetType, core, type);
    iosDI();  // 4001e7ac jal DIntr
    int32_t* const cell =
        reinterpret_cast<int32_t*>(static_cast<std::uintptr_t>(cell::kernel::sg2DspCoreEffectType) +  // 0x400C0548 + 4
                                   static_cast<std::uintptr_t>(static_cast<std::uint32_t>(core * 24)));
    const int32_t prev = *cell;  // lw s0,0(v1)
    *cell = type;                // sw s1,0(v1)
    iosEI();                     // 4001e7dc jal EIntr
    return prev;                 // daddu v0,s0,zero
}

// Exact port of Sg2DspGetMasterVolume (PREVIEW KERNEL 0x4001EBE8)
// UPGRADED: mods -- Sg2DspGetMasterVolume is hookable
// EIGHT instructions
inline int32_t Sg2DspGetMasterVolume(int32_t core) {
    AOM_MOD_HOOK(Sg2DspGetMasterVolume, core);
    return ::sg2DspCoreParams()[core].masterVolume;  // lw v0,-26360(v0)
}

// Exact port of Sg2DspInit (PREVIEW KERNEL 0x4001EC08)
// UPGRADED: mods -- Sg2DspInit is hookable
// FIFTEEN instructions
inline int32_t Sg2DspInit() {
    AOM_MOD_HOOK(Sg2DspInit);
    for (int32_t i = 0; i < 2; ++i) {  // v1 = 1 down to -1
        Sg2DspCoreParams* const rec = &::sg2DspCoreParams()[i];
        rec->masterVolume = 0;
        rec->type = 0;
        rec->depthL = 0;
        rec->depthR = 0;
        rec->delay = 0;
        rec->feedBack = 0;
    }
    return 0;  // daddu v0,zero,zero
}

// Exact port of Sg2DspSetMasterVolume (PREVIEW KERNEL 0x4001EB28)
// UPGRADED: mods -- Sg2DspSetMasterVolume is hookable
// THIRTY-SIX instructions
inline void Sg2DspSetMasterVolume(int32_t core, int32_t volL, int32_t volR) {
    AOM_MOD_HOOK(Sg2DspSetMasterVolume, core, volL, volR);
    iosDI();                                         // 4001eb48 jal DIntr
    ::sg2DspCoreParams()[core].masterVolume = volL;  // sw s1,-26360(at)
    Sg2RemoteSend(6, core, volL, volR);              // jal Sg2RemoteSend, a0 = 6
    iosEI();                                         // j 0x4010FB70 EIntr (tail)
}

// Exact port of Sg2DspSetMasterVolumeMax (PREVIEW KERNEL 0x4001EBB8)
// UPGRADED: mods -- Sg2DspSetMasterVolumeMax is hookable
// TWELVE instructions
inline void Sg2DspSetMasterVolumeMax() {
    AOM_MOD_HOOK(Sg2DspSetMasterVolumeMax);
    Sg2DspSetMasterVolume(0, SG2_MASTER_VOL_MAX, SG2_MASTER_VOL_MAX);  // jal 0x4001EB28
    Sg2DspSetMasterVolume(1, SG2_MASTER_VOL_MAX, SG2_MASTER_VOL_MAX);  // j   0x4001EB28
}

}  // namespace kernel
