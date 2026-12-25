#pragma once
#include "../kernel_decls.h"
#include "sg2_ex_pcm_input_struct.h"
#include "sg2_ex_st_adpcm_work_struct.h"

extern "C" void aomcc_pcmSignalCallback(std::uint32_t ps2CodeWord, std::int32_t sel, std::int32_t eeAddr,
                                        std::int32_t iopAddr, std::int32_t size);
// Stream-signal seam: the word in cell 0x400C0640 (Sg2ExStAdpcmSetSignal).
extern "C" std::int32_t aomcc_adpcmStreamSignal(std::uint32_t ps2CodeWord, std::int32_t work, std::int32_t kind,
                                                std::int32_t v1, std::int32_t v2);

namespace kernel {
inline int32_t Sg2ExPcmCheckAutoFilterSeq(const std::uint8_t* seq) {
    if (seq[0] != 'E')
        return -1;  // lbu 0(a0) vs 69
    if (seq[1] != 'Q')
        return -1;  // lbu 1(a0) vs 81
    if (seq[2] != 'A')
        return -1;  // lbu 2(a0) vs 65
    if (seq[3] != 'T')
        return -1;                                           // lbu 3(a0) vs 84
    return *reinterpret_cast<const std::int32_t*>(seq + 4);  // lw v0,4(a0)
}

// UNRECOVERABLE: these four are unnamed statics.  Neither KERNEL symbol table
// carries an identifier for them.  A name is
// not in the binary at all, so it cannot be derived; spelled by ADDRESS, the same choice
// already made for the Iir mode helpers in sound/sg2_remote.h.
//
// The sequence blob and block words (Sg2ExPcmAutoFilter +0x1C, +0x28, +0x2C) are four-byte PS2
// addresses and stay int32_t: Sg2ExPcmRunAutoFilterSeq writes them back and recurses on them.
//
// The DIntr / EIntr bracket every one of these four opens with is handed to the host by
// rule 4(a) -- the same omission, for the same reason, as Sg2ExPcmInputCtrl below: the
// return value feeds nothing but the decision to re-enable.

// Exact port of Sg2ExPcmResetAutoFilter (PREVIEW KERNEL 0x4002D3B0)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmResetAutoFilter is hookable
inline void Sg2ExPcmResetAutoFilter(Sg2ExPcmBuffer* arrayBase, std::int32_t index) {
    AOM_MOD_HOOK(Sg2ExPcmResetAutoFilter, arrayBase, index);
    iosDI();                                                        // jal 0x4010FB20 DIntr
    Sg2ExPcmAutoFilter* const rec = &arrayBase->autoFilter[index];  // v0 = s0 + 20
    rec->seqIdx = -1;
    rec->loopCount = 0;
    rec->ctrl = 0;
    rec->filterMode = 0;
    rec->qStep = 0.0f;
    rec->freqStep = 0.0f;
    rec->targetQ = 0.0f;
    rec->targetFreq = 0.0f;
    rec->seq = 0;
    rec->seqBlock = 0;
    rec->loopBlock = 0;
    IirState* const chanA = &rec->iir[0];                           // s1
    IirState* const chanB = &rec->iir[1];                           // s0
    IirInit(chanA);                                                 // jal 0x4002ee38
    IirInit(chanB);                                                 // jal 0x4002ee38
    IirParam(chanA, 1, 0.0f, 0.0f);                                 // jal 0x4002ee58, a1=1
    IirParam(chanB, 1, 0.0f, 0.0f);                                 // f13 = f12 = 0.0f
    iosEI();                                                        // j 0x4010FB70 EIntr
}

// Exact port of Sg2ExPcmSetAutoFilterRamp (PREVIEW KERNEL 0x4002D498)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmSetAutoFilterRamp is hookable
// UNRECOVERABLE: because the pools are independent, the INTERLEAVING of the four GPR and
// two FP parameters in a host signature is not decidable from the binary -- any ordering
// compiles to identical PS2 code.  Choice: all GPRs first, then the floats, which is what
// IirParam(state,mode,freq,q) in sound/sg2_remote.h already does and what keeps the two
// call sites in this file consistent.
//   record+100 is the channel's current freq, record+96 its Q.
//   0x4002D538: the tick count is clamped to at least 1.
//   0x4002D564: -1000.0f means "leave unchanged", tested on the value truncated to int and back.
inline void Sg2ExPcmSetAutoFilterRamp(Sg2ExPcmBuffer* arrayBase, std::int32_t index, std::int32_t ms, std::int32_t mode,
                                      float freq, float q) {
    AOM_MOD_HOOK(Sg2ExPcmSetAutoFilterRamp, arrayBase, index, ms, mode, freq, q);
    Sg2ExPcmAutoFilter* const rec = &arrayBase->autoFilter[index];  // s1 = a0 + 20
    const float curFreq = rec->iir[0].freq;                         // lwc1 f22,100(s1)
    const float curQ = rec->iir[0].q_factor;                        // lwc1 f23,96(s1)
    iosDI();                                                        // jal 0x4010FB20
    // 4002d500..4002d540 -- ms converted to a tick count, floored at one tick.
    float ticks =
        ::vu0::ps2_div(static_cast<float>(ms), (::vu0::ps2_div(1000.0f, static_cast<float>(Sg2CtrlGetTickMode()))));
    if (ticks < 1.0f)
        ticks = 1.0f;            // c.olt.s + bc1tl
    if (mode != 0) {             // beq s2,zero
        rec->filterMode = mode;  // sw s2,8(s1)
        rec->rampFlags |= 0x4;   // ori v0,v0,4
    }
    // The sentinel test is on the TRUNCATED value, not on freq itself: cvt.w.s then
    // cvt.s.w then c.eq.s against -1000.0f.  Kept in that form.
    if (static_cast<float>(static_cast<std::int32_t>(freq)) != -1000.0f) {
        rec->targetFreq = freq;                                   // swc1 f20,12(s1)
        rec->rampFlags |= 0x1;                                    // ori v0,v0,1
        rec->freqStep = ::vu0::ps2_div((freq - curFreq), ticks);  // swc1 f0,20(s1)
    }
    if (static_cast<float>(static_cast<std::int32_t>(q)) != -1000.0f) {
        rec->targetQ = q;                                // swc1 f21,16(s1)
        rec->rampFlags |= 0x2;                           // ori v0,v0,2
        rec->qStep = ::vu0::ps2_div((q - curQ), ticks);  // swc1 f0,24(s1)
    }
    if (rec->rampFlags != 0) {  // beq v0,zero
        rec->ctrl = 1;          // sw v0,0(s1)
    }
    iosEI();  // 4002d618 EIntr
}

// Exact port of Sg2ExPcmGetAutoFilterSeqBlock (PREVIEW KERNEL 0x4002D828)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmGetAutoFilterSeqBlock is hookable
inline std::int32_t Sg2ExPcmGetAutoFilterSeqBlock(std::int32_t seq, std::int32_t idx) {
    AOM_MOD_HOOK(Sg2ExPcmGetAutoFilterSeqBlock, seq, idx);
    const std::uint8_t* const blob = ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(seq));
    std::int32_t off =
        *reinterpret_cast<const std::int32_t*>(blob + static_cast<std::uintptr_t>(idx) * 4u + 8u);  // lw v0,8(a1)
    if (off < 0)
        off = off + 3;      // movn v0,a1,v1
    off = (off >> 2) << 2;  // sra / sll
    return seq + off;       // addu v0,a0,v0
}

// Exact port of Sg2ExPcmRunAutoFilterSeq (PREVIEW KERNEL 0x4002D648)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmRunAutoFilterSeq is hookable
inline void Sg2ExPcmRunAutoFilterSeq(std::int32_t blk, std::int32_t bank, std::int32_t seq, std::int32_t seqIdx) {
    AOM_MOD_HOOK(Sg2ExPcmRunAutoFilterSeq, blk, bank, seq, seqIdx);
    iosDI();  // jal 0x4010FB20
    // 4002d67c..4002d6a4 -- SIGNED bound; the addends are sect-11 (NOBITS base 0x40036C40)
    // 0xA631C -> 0x400DCF5C and 0xA6168 -> 0x400DCDA8, neither needing the LO16 carry.
    Sg2ExPcmBuffer* const base = (bank < 4) ? &::sg2ExPcmInputs()[bank].buffer : &sg2ExPcmState()->buffer;
    Sg2ExPcmAutoFilter* const seqRec = &base->autoFilter[0];
    const std::uint8_t* b =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(blk)));
    std::int32_t type = *reinterpret_cast<const std::int32_t*>(b + 8);  // lw a3,8(s0)
    std::int32_t index = 0;                                             // a1
    if (type == 12) {                                                   // beq a3,12
        const std::int32_t count = *reinterpret_cast<const std::int32_t*>(b + 4);
        blk += 20;                                         // addiu s0,s0,20
        seqRec->loopBlock = blk;                           // sw s0,64(v1)
        seqRec->loopCount = count;                         // sw v0,68(v1)
        Sg2ExPcmRunAutoFilterSeq(blk, bank, seq, seqIdx);  // jal SELF
        iosEI();
        return;
    }
    if (type == 13) {
        const std::int32_t n = seqRec->loopCount - 1;
        seqRec->loopCount = n;
        if (n != 0) {
            if (n < 0) {                               // bgezl (LIKELY)
                seqRec->loopCount = -1;                // pin at -1
            }
            Sg2ExPcmRunAutoFilterSeq(seqRec->loopBlock, bank, seq,
                                     seqIdx);  // lw a0,64(v1)
            iosEI();
            return;
        }
        seqRec->loopBlock = 0;  // sw zero,64(v1)
        blk += 20;              // addiu s0,s0,20
        b += 20;
    } else if (type >= 6) {  // slti v0,a3,6
        index = 1;           // addiu a1,zero,1
        type -= 6;           // addiu a3,a3,-6
    }
    // 4002d748..4002d78c -- the apply path.
    const std::int32_t ms = *reinterpret_cast<const std::int32_t*>(b + 4);  // lw a2,4(s0)
    constexpr std::int32_t kNever = 0x7FFFFFFF;                             // lui/ori 0x7fffffff
    seqRec->seqIdx = seqIdx;                                                // sw s2,52(v1)
    seqRec->seq = seq;                                                      // sw s3,48(v1)
    seqRec->seqBlock = blk;                                                 // sw s0,60(v1)
    const std::int32_t now = *reinterpret_cast<const std::int32_t*>(b + 0);
    const float targetFreq = *reinterpret_cast<const float*>(b + 12);  // lwc1 f12,12(s0)
    const float targetQ = *reinterpret_cast<const float*>(b + 16);     // lwc1 f13,16(s0)
    std::int32_t untilNext = kNever;
    if (now != kNever) {  // beq a0,t0
        const std::int32_t next = *reinterpret_cast<const std::int32_t*>(b + 20);
        if (next != kNever)
            untilNext = next - now;  // subu v0,v0,a0
    }
    seqRec->untilNext = untilNext;                                          // sw v0,56(v1)
    Sg2ExPcmSetAutoFilterRamp(base, index, ms, type, targetFreq, targetQ);  // jal 0x4002d498
    iosEI();                                                                // 4002d7ac EIntr
}

// UNRECOVERABLE: 0x4002DA88, 0x4002DAD0 and 0x4002DE48 are unnamed statics -- absent from
// both KERNEL symbol tables --
// so the identifier is not in the binary and is spelled by address.

inline const std::uint16_t pan_tbl[129] = {
    0x0000, 0x7f00, 0x7f02, 0x7f04, 0x7f06, 0x7f08, 0x7f0a, 0x7f0c, 0x7f0e, 0x7f10, 0x7f12, 0x7f14, 0x7f16,
    0x7f18, 0x7f1a, 0x7f1c, 0x7f1e, 0x7f20, 0x7f22, 0x7f24, 0x7f26, 0x7f28, 0x7f2a, 0x7f2c, 0x7f2e, 0x7f30,
    0x7f32, 0x7f34, 0x7f36, 0x7f38, 0x7f3a, 0x7f3c, 0x7f3e, 0x7f40, 0x7f42, 0x7f44, 0x7f46, 0x7f48, 0x7f4a,
    0x7f4c, 0x7f4e, 0x7f50, 0x7f52, 0x7f54, 0x7f56, 0x7f58, 0x7f5a, 0x7f5c, 0x7f5e, 0x7f60, 0x7f61, 0x7f62,
    0x7f63, 0x7f64, 0x7f65, 0x7f66, 0x7f67, 0x7f68, 0x7f69, 0x7f6a, 0x7f6b, 0x7f6c, 0x7f6d, 0x7f6e, 0x7878,
    0x6e7f, 0x6d7f, 0x6c7f, 0x6b7f, 0x6a7f, 0x697f, 0x687f, 0x677f, 0x667f, 0x657f, 0x647f, 0x637f, 0x627f,
    0x617f, 0x607f, 0x5e7f, 0x5c7f, 0x5a7f, 0x587f, 0x567f, 0x547f, 0x527f, 0x507f, 0x4e7f, 0x4c7f, 0x4a7f,
    0x487f, 0x467f, 0x447f, 0x427f, 0x407f, 0x3e7f, 0x3c7f, 0x3a7f, 0x387f, 0x367f, 0x347f, 0x327f, 0x307f,
    0x2e7f, 0x2c7f, 0x2a7f, 0x287f, 0x267f, 0x247f, 0x227f, 0x207f, 0x1e7f, 0x1c7f, 0x1a7f, 0x187f, 0x167f,
    0x147f, 0x127f, 0x107f, 0x0e7f, 0x0c7f, 0x0a7f, 0x087f, 0x067f, 0x047f, 0x027f, 0x007f, 0x0000,
};

// Exact port of Sg2ExPcmInputUpdateGain (PREVIEW KERNEL 0x4002DE48)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmInputUpdateGain is hookable
inline void Sg2ExPcmInputUpdateGain(std::int32_t id) {
    AOM_MOD_HOOK(Sg2ExPcmInputUpdateGain, id);
    if (static_cast<std::uint32_t>(id) >= 4u)
        return;
    Sg2ExPcmInput* const rec = &::sg2ExPcmInputs()[id];
    const std::int32_t vol = rec->vol;
    const std::int32_t phaseR = rec->phase[1];
    const std::int32_t phaseL = rec->phase[0];
    const std::int32_t pan = rec->pan;
    const std::uint16_t e = pan_tbl[pan];
    const std::int32_t panR = static_cast<std::int32_t>(e & 0x00FFu);
    const std::int32_t panL = static_cast<std::int32_t>(e >> 8);
    rec->gainL = (vol * phaseL) * panL / 127;
    rec->gainR = (vol * phaseR) * panR / 127;
}

// Exact port of Sg2ExPcmInputFindFreeSlot (PREVIEW KERNEL 0x4002DA88)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmInputFindFreeSlot is hookable
inline std::int32_t Sg2ExPcmInputFindFreeSlot() {
    AOM_MOD_HOOK(Sg2ExPcmInputFindFreeSlot);
    const Sg2ExPcmInput* p = ::sg2ExPcmInputs();  // a2 = base + 4
    std::int32_t i = 0;                           // a1
    std::int32_t slotPcmBuf = p->buffer.pcmBuf;   // lw v1,0(a2)
    for (;;) {
        ++p;                           // addiu a2,a2,468
        const std::int32_t found = i;  // daddu v0,a1,zero
        ++i;                           // addiu a1,a1,1
        if (slotPcmBuf == 0)
            return found;  // beq v1,zero
        if (i >= 4)
            return -1;                  // slti a0,a1,4 ; bnel
        slotPcmBuf = p->buffer.pcmBuf;  // delay slot of the bnel
    }
}

// Exact port of Sg2ExPcmInputOpenCommon (PREVIEW KERNEL 0x4002DAD0)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmInputOpenCommon is hookable
inline std::int32_t Sg2ExPcmInputOpenCommon(std::int32_t a0, std::int32_t a1, std::int32_t a2, std::int32_t a3,
                                            std::int32_t t0, std::int32_t t1, std::int32_t t2, std::int32_t t3) {
    AOM_MOD_HOOK(Sg2ExPcmInputOpenCommon, a0, a1, a2, a3, t0, t1, t2, t3);
    const std::int32_t slot = Sg2ExPcmInputFindFreeSlot();  // jal 0x4002da88
    Sg2ExPcmInput* const rec = &::sg2ExPcmInputs()[slot];   // mult a1,s2,468
    if (slot == -1)
        return -1;  // beq s2,v1
    const std::int32_t buf = static_cast<std::int32_t>(
        reinterpret_cast<std::uintptr_t>(ps2mem::mallocAlign(0, static_cast<std::size_t>(a2 * 4), 16)));  // jal malloc
    rec->buffer.scratchBuf = buf;  // sw v1,8(s1) -- ALWAYS
    if (buf == 0)
        return -2;
    iosDI();
    rec->outputMode = a3;
    rec->ctrl = 2;
    rec->bufferMode = t0;
    rec->ringStart = t1;
    rec->ringLimit = t2;
    rec->ringSpan = t3;
    rec->openMode = a3;
    Sg2ExPcmInputSetVol(slot, 100);
    Sg2ExPcmInputSetPan(slot, 64);
    Sg2ExPcmInputSetPhase(slot, 1, 1);
    rec->buffer.scratchCount = a2;
    rec->buffer.pcmBuf = a0;
    rec->realPlayFrameCount = 0;
    rec->buffer.capacity = a1;
    rec->buffer.lipFrame = 0;
    Sg2ExPcmInputAutoFilterInit(slot, 0);
    Sg2ExPcmInputAutoFilterInit(slot, 1);
    iosEI();
    return slot;
}

// Exact port of Sg2ExPcmInit (PREVIEW KERNEL 0x4002E6F0)
// 36 instructions (0x4002E6F0..0x4002E77C;
// UPGRADED: mods -- Sg2ExPcmInit is hookable
inline int32_t Sg2ExPcmInit() {
    AOM_MOD_HOOK(Sg2ExPcmInit);
    // 4002e6fc sets a0 = 0 in the delay slot, but the callee WRITES a0 at 4002f174 before any
    // read, so Sg2StPcmInit takes nothing -- caller-sets-a0 is not callee-reads-a0.
    Sg2StPcmInit();  // jal 0x4002f170
    std::memset(sg2ExPcmState(), 0, sizeof(Sg2ExPcmOutput));
    Sg2ExPcmInput* rec = ::sg2ExPcmInputs();  // addiu v1,v1,25368
    for (int32_t i = 0; i < 4; ++i) {
        rec->ctrl = 2;
        rec->bufferMode = 0;
        rec->buffer.autoFilter[0].ctrl = 0;
        rec->buffer.autoFilter[0].rampFlags = 0;
        rec->buffer.autoFilter[0].seq = 0;
        rec->buffer.autoFilter[0].seqBlock = 0;
        rec->buffer.autoFilter[1].ctrl = 0;
        rec->buffer.autoFilter[1].rampFlags = 0;
        rec->buffer.autoFilter[1].seq = 0;
        rec->buffer.autoFilter[1].seqBlock = 0;
        rec->buffer.pcmBuf = 0;
        rec->buffer.capacity = 0;
        rec->buffer.lipFrame = 0;
        ++rec;
    }
    Sg2ExPcmOutputCtrl(2);  // jal 0x4002e3d8, a0 = 2
    return 0;               // daddu v0,zero,zero
}

// Exact port of Sg2ExPcmInputAutoFilterCtrl (PREVIEW KERNEL 0x4002E1A0). Sixteen instructions, no calls,
// UPGRADED: mods -- Sg2ExPcmInputAutoFilterCtrl is hookable
inline void Sg2ExPcmInputAutoFilterCtrl(int32_t bank, int32_t chan, int32_t value) {
    AOM_MOD_HOOK(Sg2ExPcmInputAutoFilterCtrl, bank, chan, value);
    if (static_cast<std::uint32_t>(bank) >= 4u)
        return;  // sltiu a0,4 + beq
    Sg2ExPcmInput* const rec = &::sg2ExPcmInputs()[bank];
    rec->buffer.autoFilter[chan].ctrl = value;
}

// Exact port of Sg2ExPcmInputAutoFilterInit (PREVIEW KERNEL 0x4002DFD8)
// seventeen instructions
// UPGRADED: mods -- Sg2ExPcmInputAutoFilterInit is hookable
inline void Sg2ExPcmInputAutoFilterInit(int32_t bank, int32_t index) {
    AOM_MOD_HOOK(Sg2ExPcmInputAutoFilterInit, bank, index);
    if (static_cast<uint32_t>(bank) >= 4u)
        return;  // sltiu v0,v1,4 ; beq v0,zero
    Sg2ExPcmResetAutoFilter(&::sg2ExPcmInputs()[bank].buffer,
                            index);  // j 0x4002d3b0 (TAIL, a1 forwarded)
}

// Exact port of Sg2ExPcmInputClose (PREVIEW KERNEL 0x4002DCD0)
// 35 instructions
// UPGRADED: mods -- Sg2ExPcmInputClose is hookable
inline void Sg2ExPcmInputClose(int32_t id) {
    AOM_MOD_HOOK(Sg2ExPcmInputClose, id);
    if (static_cast<uint32_t>(id) >= 4u)
        return;  // sltiu v0,s0,4
    iosDI();     // jal 0x4010FB20 DIntr
    Sg2ExPcmInput* const rec = &::sg2ExPcmInputs()[id];
    Sg2ExPcmInputCtrl(id, 2);
    rec->buffer.pcmBuf = 0;
    rec->buffer.scratchBuf = 0;
    iosEI();
}

// Exact port of Sg2ExPcmInputCtrl (PREVIEW KERNEL 0x4002DD60)
// UPGRADED: mods -- Sg2ExPcmInputCtrl is hookable
// Bounds-checked writes into a sect-11
inline void Sg2ExPcmInputCtrl(int32_t id, int32_t flags) {
    AOM_MOD_HOOK(Sg2ExPcmInputCtrl, id, flags);
    if (static_cast<uint32_t>(id) >= 4u)
        return;  // sltiu v0,s0,4
    if ((flags & 3) == 3)
        return;                                          // andi/beql
    Sg2ExPcmInput* const rec = &::sg2ExPcmInputs()[id];
    if (flags & 1) {
        rec->buffer.lipFrame = 0;
        rec->realPlayFrameCount = 0;
    }
    rec->ctrl = flags;  // sw s1,0(v0)
}

// Exact port of Sg2ExPcmInputGetLipFrame (PREVIEW KERNEL 0x4002DDF8)
// nine instructions
// UPGRADED: mods -- Sg2ExPcmInputGetLipFrame is hookable
inline int32_t Sg2ExPcmInputGetLipFrame(int32_t id) {
    AOM_MOD_HOOK(Sg2ExPcmInputGetLipFrame, id);
    if (static_cast<uint32_t>(id) >= 4u)
        return -1;  // sltiu v1,a0,4 ; beq
    return ::sg2ExPcmInputs()[id].buffer.lipFrame;
}

// Exact port of Sg2ExPcmInputGetRealPlayFrameCount (PREVIEW KERNEL 0x4002DE20)
// nine instructions
// UPGRADED: mods -- Sg2ExPcmInputGetRealPlayFrameCount is hookable
inline int32_t Sg2ExPcmInputGetRealPlayFrameCount(int32_t id) {
    AOM_MOD_HOOK(Sg2ExPcmInputGetRealPlayFrameCount, id);
    if (static_cast<uint32_t>(id) >= 4u)
        return -1;  // sltiu v1,a0,4 ; beq
    return ::sg2ExPcmInputs()[id].realPlayFrameCount;
}

// Exact port of Sg2ExPcmInputOpen (PREVIEW KERNEL 0x4002DC60)
// twenty instructions
// UPGRADED: mods -- Sg2ExPcmInputOpen is hookable
inline int32_t Sg2ExPcmInputOpen(int32_t param1, int32_t cfg) {
    AOM_MOD_HOOK(Sg2ExPcmInputOpen, param1, cfg);
    const uint8_t* const c = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(cfg));
    const int32_t half = *reinterpret_cast<const int32_t*>(c + 0x10) / 2;
    const int32_t global = sg2ExPcmState()->buffer.capacity / 2;
    const int32_t f14 = *reinterpret_cast<const int32_t*>(c + 0x14);
    const int32_t f18 = *reinterpret_cast<const int32_t*>(c + 0x18);
    const int32_t t0 = (f14 == 0 && f18 == 0) ? 2 : 4;
    return Sg2ExPcmInputOpenCommon(param1, half, global,
                                   *reinterpret_cast<const int32_t*>(c + 0x0C),  // a3 = lw a3,12(t4)
                                   t0, f14, f18,
                                   *reinterpret_cast<const int32_t*>(c + 0x10));  // t3 = the UNHALVED +0x10
}

// Exact port of Sg2ExPcmInputOpenDoubleBuffer (PREVIEW KERNEL 0x4002DC28)
// thirteen instructions
// UPGRADED: mods -- Sg2ExPcmInputOpenDoubleBuffer is hookable
inline int32_t Sg2ExPcmInputOpenDoubleBuffer(int32_t param1, int32_t size, int32_t param3) {
    AOM_MOD_HOOK(Sg2ExPcmInputOpenDoubleBuffer, param1, size, param3);
    return Sg2ExPcmInputOpenCommon(param1, size, size / 2, param3, 1, 0, 0, 0);
}

// Exact port of Sg2ExPcmInputSetAutoFilter (PREVIEW KERNEL 0x4002E110)
// 35 instructions
// UPGRADED: mods -- Sg2ExPcmInputSetAutoFilter is hookable
inline int32_t Sg2ExPcmInputSetAutoFilter(int32_t bank, int32_t seq, int32_t idx) {
    AOM_MOD_HOOK(Sg2ExPcmInputSetAutoFilter, bank, seq, idx);
    int32_t ret = -2;  // 4002e114 -- the DEFAULT return
    if (static_cast<uint32_t>(bank) >= 4u)
        return ret;  // sltiu v1,s2,4 ; beq v1,zero
    const int32_t count =
        Sg2ExPcmCheckAutoFilterSeq(::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<uint32_t>(seq)));
    if (count == -1)
        return count;  // beq a0,v1 -> RETURN -1
    if (!(idx < count))
        return -2;  // slt a1,s0,a0 (delay, ALWAYS)
                    //   then beq a1,zero with
                    //   `addiu v0,zero,-2` in ITS delay
                    //   slot -- also ALWAYS
    Sg2ExPcmRunAutoFilterSeq(Sg2ExPcmGetAutoFilterSeqBlock(seq, idx), bank, seq,
                             idx);  // jal 0x4002d828 / 0x4002d648
    return 0;                       // daddu v0,zero,zero
}

// Exact port of Sg2ExPcmInputSetAutoFilterDirect (PREVIEW KERNEL 0x4002E020)
// 60 instructions
// UPGRADED: mods -- Sg2ExPcmInputSetAutoFilterDirect is hookable
// UNRECOVERABLE: the INTERLEAVING of the four GPR and two FP parameters in a host signature is
// not decidable -- PS2 EABI draws them from independent pools, so every ordering compiles to the
// same PS2 code.  Choice: GPRs first, then floats, matching Sg2ExPcmSetAutoFilterRamp and IirParam.
// The three cells cleared before the call are the SEQUENCE-PLAYER binding (blob, index, current
// block) that Sg2ExPcmRunAutoFilterSeq maintains -- "Direct" means "stop following a sequence".  Note the
// asymmetry, reproduced as found: 0x4002D648 addresses that state at the BANK base (record 0's
// copy) while this function addresses it at the INDEXED record.
inline void Sg2ExPcmInputSetAutoFilterDirect(int32_t bank, int32_t index, int32_t ms, int32_t mode, float freq,
                                             float q) {
    AOM_MOD_HOOK(Sg2ExPcmInputSetAutoFilterDirect, bank, index, ms, mode, freq, q);
    if (static_cast<uint32_t>(bank) >= 4u)
        return;
    iosDI();
    Sg2ExPcmBuffer* const arrayBase =
        &::sg2ExPcmInputs()[bank].buffer;
    Sg2ExPcmAutoFilter* const p196 = &arrayBase->autoFilter[index];  // v0 = s2*196 ; addu v0,v0,s0
    // 4002e078/80/a8: `xor v1,s3,-1000` then `movn a3,s3,v1` -- the mode is passed through
    // unless it is the -1000 sentinel, in which case 0 (which Sg2ExPcmSetAutoFilterRamp reads as
    // "leave the mode alone").
    const int32_t modeArg = (mode == -1000) ? 0 : mode;
    p196->seq = 0;
    p196->seqIdx = -1;
    p196->seqBlock = 0;
    Sg2ExPcmSetAutoFilterRamp(arrayBase, index, ms, modeArg, freq, q);
    iosEI();
}

// Exact port of Sg2ExPcmInputSetOutputMode (PREVIEW KERNEL 0x4002DFB0)
// eight instructions
// UPGRADED: mods -- Sg2ExPcmInputSetOutputMode is hookable
inline void Sg2ExPcmInputSetOutputMode(int32_t id, int32_t mode) {
    AOM_MOD_HOOK(Sg2ExPcmInputSetOutputMode, id, mode);
    if (static_cast<uint32_t>(id) >= 4u)
        return;  // sltiu v0,a0,4 ; beq
    ::sg2ExPcmInputs()[id].outputMode = mode;
}

// Exact port of Sg2ExPcmInputSetPan (PREVIEW KERNEL 0x4002DF18)
// eighteen instructions
// UPGRADED: mods -- Sg2ExPcmInputSetPan is hookable
inline void Sg2ExPcmInputSetPan(int32_t id, int32_t pan) {
    AOM_MOD_HOOK(Sg2ExPcmInputSetPan, id, pan);
    if (static_cast<uint32_t>(id) >= 4u)
        return;                        // sltiu v0,v1,4
    ::sg2ExPcmInputs()[id].pan = pan;  // sw a1,+0x1C0
    Sg2ExPcmInputUpdateGain(id);       // j 0x4002de48 (TAIL)
}

// Exact port of Sg2ExPcmInputSetPhase (PREVIEW KERNEL 0x4002DF60)
// twenty instructions
// UPGRADED: mods -- Sg2ExPcmInputSetPhase is hookable
inline void Sg2ExPcmInputSetPhase(int32_t id, int32_t phaseL, int32_t phaseR) {
    AOM_MOD_HOOK(Sg2ExPcmInputSetPhase, id, phaseL, phaseR);
    if (static_cast<uint32_t>(id) >= 4u)
        return;  // sltiu v0,v1,4
    Sg2ExPcmInput* const rec = &::sg2ExPcmInputs()[id];
    rec->phase[1] = phaseR;       // sw a2,436(v0)
    rec->phase[0] = phaseL;       // sw a1,432(v0)
    Sg2ExPcmInputUpdateGain(id);  // j 0x4002de48 (TAIL)
}

// Exact port of Sg2ExPcmInputSetVol (PREVIEW KERNEL 0x4002DED0)
// eighteen instructions
// UPGRADED: mods -- Sg2ExPcmInputSetVol is hookable
inline void Sg2ExPcmInputSetVol(int32_t id, int32_t vol) {
    AOM_MOD_HOOK(Sg2ExPcmInputSetVol, id, vol);
    if (static_cast<uint32_t>(id) >= 4u)
        return;                        // sltiu v0,v1,4
    ::sg2ExPcmInputs()[id].vol = vol;  // sw a1,+0x1AC
    Sg2ExPcmInputUpdateGain(id);       // j 0x4002de48 (TAIL)
}

// Exact port of Sg2ExPcmOutputAutoFilterCtrl (PREVIEW KERNEL 0x4002E5E0). Ten instructions, no calls,
// UPGRADED: mods -- Sg2ExPcmOutputAutoFilterCtrl is hookable
inline void Sg2ExPcmOutputAutoFilterCtrl(int32_t id, int32_t cmd) {
    AOM_MOD_HOOK(Sg2ExPcmOutputAutoFilterCtrl, id, cmd);
    sg2ExPcmState()->buffer.autoFilter[id].ctrl = cmd;
}

// Exact port of Sg2ExPcmOutputAutoFilterInit (RETAIL KERNEL 0x4002FBD8)
// UPGRADED: mods -- Sg2ExPcmOutputAutoFilterInit is hookable
inline void Sg2ExPcmOutputAutoFilterInit(int32_t id) {
    AOM_MOD_HOOK(Sg2ExPcmOutputAutoFilterInit, id);
    // 4002e48c daddu a1,a0,zero -- the id is COPIED into a1, so unlike its input twin this one
    // genuinely takes ONE argument.
    Sg2ExPcmResetAutoFilter(&sg2ExPcmState()->buffer,
                            id);  // j 0x4002d3b0 (TAIL)
}

// ============================================================================
// The ExPcm software MIXER -- KERNEL 0x4002CB00..0x4002D30C, unnamed statics.
// UNRECOVERABLE: none of them appears in kernel_full_KERNEL_XFF_symbols.txt or
// sotc_prev_01_KERNEL_XFF_symbols.txt, so the identifier is not in the binary and is spelled
// by ADDRESS.  Every extent below is bounded on the NEXT ENTRY (symbol or decoded jal target),
// never on the first `jr ra` -- three of them end on a tail `j`, which a terminator scan
// overruns.  Zero MMIO `lui` in the whole range: this is arithmetic on RAM buffers.
//
// Sg2ExPcmBuffer +0x00 (S16 source) and +0x04 (float scratch) are four-byte PS2 addresses, read as
// int32_t and widened.

// Exact port of Sg2ExPcmClearScratch (PREVIEW KERNEL 0x4002CB00)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmClearScratch is hookable
// Zeroes `count` floats of the scratch buffer.
// It ends on a TAIL `j memset` (R_MIPS_26 name='memset', 0x401283D0) -- there is no `jr ra`.
// TWO arguments: a0 is read at 4002CB10 and a1 at 4002CB04, both before any write.
// UNRECOVERABLE: the tail jump makes the ABI return type memset's, but the sole call site
// (0x4002D24C, inside 0x4002D208) discards v0 -- its delay slot loads s3 and nothing reads v0
// afterwards.  Choice: void.  Tie-breaker: a value no caller reads is not part of the
// interface, and `void` keeps the four sibling converters uniform.
inline void Sg2ExPcmClearScratch(Sg2ExPcmBuffer* blk, std::int32_t count) {
    AOM_MOD_HOOK(Sg2ExPcmClearScratch, blk, count);
    const std::uint32_t bytes = static_cast<std::uint32_t>(count) << 2;                       // sll a2,a1,2
    std::memset(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(blk->scratchBuf)),  // lw a0,4(a0)
                0, static_cast<std::size_t>(bytes));                                          // j memset
}

// Exact port of Sg2ExPcmWriteBackS16 (PREVIEW KERNEL 0x4002CB20)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmWriteBackS16 is hookable
inline void Sg2ExPcmWriteBackS16(Sg2ExPcmBuffer* blk, std::int32_t count) {
    AOM_MOD_HOOK(Sg2ExPcmWriteBackS16, blk, count);
    const std::int32_t pos = blk->lipFrame;  // lw v0,16(a0)
    std::int16_t* dst =
        reinterpret_cast<std::int16_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(blk->pcmBuf))) +
        pos;  // sll v0,v0,1 ; addu
    const float* src =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(blk->scratchBuf));  // lw a0,4(a0)
    if (count <= 0)
        return;  // blez a1
    do {
        float s = *src++;  // lwc1 f0 ; addiu a0,4
        if (32767.0f < s)
            s = 32767.0f;  // c.olt.s f2,f0
        if (s < -32768.0f)
            s = -32768.0f;                                                 // c.olt.s f0,f1
        *dst++ = static_cast<std::int16_t>(static_cast<std::int32_t>(s));  // cvt.w.s ; sh
    } while (--count != 0);  // addiu a1,-1 ; bne
}

// Exact port of Sg2ExPcmConvMono (PREVIEW KERNEL 0x4002CBA0)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmConvMono is hookable
inline void Sg2ExPcmConvMono(Sg2ExPcmBuffer* blk, std::int32_t count, std::int32_t gainL, std::int32_t gainR) {
    AOM_MOD_HOOK(Sg2ExPcmConvMono, blk, count, gainL, gainR);
    const std::int32_t pos = blk->lipFrame;                                                      // lw t7,16(a0)
    float* dstL = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(blk->scratchBuf));  // lw t3,4(a0)
    float* dstR = dstL + 256;                                                                    // addiu t2,t3,1024
    const std::int16_t* const src0 =
        reinterpret_cast<const std::int16_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(blk->pcmBuf))) +
        pos;                    // addu t6,v1,v0
    if (count > 0) {            // blez a1
        std::int32_t done = 0;  // t5
        do {
            const std::int16_t* s = src0 + done;
            for (std::int32_t k = 255; k >= 0; --k) {
                const std::int32_t v = *s++;
                ++done;
                *dstL++ = static_cast<float>((v * gainL) / 100);  // mult1/div/mflo -> 0(t3)
                *dstR++ = static_cast<float>((v * gainR) / 100);  // mult/div1/mflo1 -> 0(t2)
            }
            dstL += 256;  // addiu t3,t3,1024
            dstR += 256;  // addiu t2,t2,1024
        } while (done < count);  // slt v0,t5,a1 ; bne
    }
    const std::int32_t cap = blk->capacity;  // lw v1,8(a0)
    const std::int32_t next = pos + count;   // addu v0,t7,a1
    blk->lipFrame = next;                    // sw v0,16(a0)
    if (!(next < cap))
        blk->lipFrame = 0;  // beql ; sw zero,16(a0)
}

// Exact port of Sg2ExPcmConvMonoRing (PREVIEW KERNEL 0x4002CC60)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmConvMonoRing is hookable
inline void Sg2ExPcmConvMonoRing(Sg2ExPcmBuffer* blk, std::int32_t count, std::int32_t gainL, std::int32_t gainR,
                                 std::int32_t ringStart, std::int32_t ringEnd) {
    AOM_MOD_HOOK(Sg2ExPcmConvMonoRing, blk, count, gainL, gainR, ringStart, ringEnd);
    float* dstL = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(blk->scratchBuf));  // lw t5,4(t8)
    const std::int16_t* const src =
        ::kernel::ps2mem::ps2ptr<const std::int16_t>(static_cast<std::uint32_t>(blk->pcmBuf));
    float* dstR = dstL + 256;
    std::int32_t pos = blk->lipFrame;
    if (count > 0) {
        std::int32_t done = 0;                                                                  // t9
        do {
            for (std::int32_t k = 255; k >= 0; --k) {
                const std::int16_t* const p = src + pos;
                ++pos;
                const std::int32_t v = *p;
                if (ringEnd < pos)
                    pos = ringStart;                              // slt a0,t1,t2 ; movn
                *dstL++ = static_cast<float>((v * gainL) / 100);  // mult1/div1/mflo1 -> 0(t5)
                *dstR++ = static_cast<float>((v * gainR) / 100);  // mult/div/mflo   -> 0(t4)
            }
            done += 256;
            dstL += 256;
            dstR += 256;
        } while (done < count);
    }
    blk->lipFrame = pos;  // sw t2,16(t8)
}

// Exact port of Sg2ExPcmConvStereo (PREVIEW KERNEL 0x4002CD08)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmConvStereo is hookable
inline void Sg2ExPcmConvStereo(Sg2ExPcmBuffer* blk, std::int32_t count, std::int32_t gainL, std::int32_t gainR) {
    AOM_MOD_HOOK(Sg2ExPcmConvStereo, blk, count, gainL, gainR);
    const std::int32_t pos = blk->lipFrame;  // lw t5,16(a0)
    const std::int16_t* src =
        reinterpret_cast<const std::int16_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(blk->pcmBuf))) +
        pos;                                                                                    // addu v1,v1,v0
    float* dst = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(blk->scratchBuf));  // lw t0,4(a0)
    if (count > 0) {                                                                            // blez a1
        std::int32_t done = 0;                                                                  // t4
        do {
            for (std::int32_t k = 255; k >= 0; --k) {            // t1 255 -> -1, bgez
                const std::int32_t v = *src++;
                *dst++ = static_cast<float>((v * gainL) / 100);
            }
            for (std::int32_t k = 255; k >= 0; --k) {
                const std::int32_t v = *src++;
                *dst++ = static_cast<float>((v * gainR) / 100);  // mult a3 ; div t2
            }
            done += 512;  // addiu t4,t4,512
        } while (done < count);  // slt v0,t4,a1 ; bnel
    }
    const std::int32_t cap = blk->capacity;  // lw v1,8(a0)
    const std::int32_t next = pos + count;   // addu v0,t5,a1
    blk->lipFrame = next;                    // sw v0,16(a0)
    if (!(next < cap))
        blk->lipFrame = 0;  // beql ; sw zero,16(a0)
}

// Exact port of Sg2ExPcmConvStereoRing (PREVIEW KERNEL 0x4002CDD8)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmConvStereoRing is hookable
inline void Sg2ExPcmConvStereoRing(Sg2ExPcmBuffer* blk, std::int32_t count, std::int32_t gainL, std::int32_t gainR,
                                   std::int32_t ringStart, std::int32_t ringLimit) {
    AOM_MOD_HOOK(Sg2ExPcmConvStereoRing, blk, count, gainL, gainR, ringStart, ringLimit);
    float* dstL = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(blk->scratchBuf));  // lw t5,4(t8)
    const std::int16_t* const src =
        ::kernel::ps2mem::ps2ptr<const std::int16_t>(static_cast<std::uint32_t>(blk->pcmBuf));
    float* dstR = dstL + 256;
    std::int32_t pos = blk->lipFrame;
    if (count > 0) {
        std::int32_t done = 0;                                                                  // t9
        do {
            for (std::int32_t k = 255; k >= 0; --k) {
                const std::int32_t L = src[pos];
                const std::int32_t R = src[pos + 256];  // the old pos
                ++pos;
                if (!((pos + 256) < ringLimit))
                    pos = ringStart;  // slt v0,v0,t1 ; movz
                if ((pos & 0x100) != 0)
                    pos += 256;                                   // andi 0x100 ; movn
                *dstL++ = static_cast<float>((L * gainL) / 100);  // div a1,t3 ; swc1 0(t5)
                *dstR++ = static_cast<float>((R * gainR) / 100);  // div a0,t3 ; swc1 0(t4)
            }
            done += 512;
            dstL += 256;
            dstR += 256;
        } while (done < count);
    }
    blk->lipFrame = pos;  // sw t2,16(t8)
}

// Exact port of Sg2ExPcmDownmixMono (PREVIEW KERNEL 0x4002CEC0)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmDownmixMono is hookable
inline void Sg2ExPcmDownmixMono(Sg2ExPcmBuffer* blk, std::int32_t count) {
    AOM_MOD_HOOK(Sg2ExPcmDownmixMono, blk, count);
    float* const base = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(blk->scratchBuf));  // lw t0,4(a0)
    if (count <= 0)
        return;          // blez a3
    std::int32_t i = 0;  // a2
    do {
        float* const p = base + i;
        ++i;
        float* const q = p + 256;
        const float s = (*p + *q) * 0.5f;
        if ((i & 0x100) != 0)
            i += 256;
        *q = s;
        *p = s;
    } while (i < count);
}

// Exact port of Sg2ExPcmApplyAutoFilter (PREVIEW KERNEL 0x4002CF20)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmApplyAutoFilter is hookable
inline void Sg2ExPcmApplyAutoFilter(Sg2ExPcmBuffer* blk, std::int32_t count) {
    AOM_MOD_HOOK(Sg2ExPcmApplyAutoFilter, blk, count);
    std::int32_t n = count;  // sw a1,4(sp)
    if (count < 0)
        n = count + 511;                                         // movn a1,v1,v0
    for (std::int32_t chan = 0; chan < 2; ++chan) {              // s5 ; slti v0,s5,2
        Sg2ExPcmAutoFilter* const rec = &blk->autoFilter[chan];  // s4 += 196
        if (rec->ctrl == 0)
            continue;                        // lw v0,0(s4) ; beq
        const std::int32_t blocks = n >> 9;  // sra a1,a2,9
        if (blocks <= 0)
            continue;  // blez a1
        float* samples = reinterpret_cast<float*>(
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(blk->scratchBuf)));
        IirState* const chanA = &rec->iir[0];
        IirState* const chanB = &rec->iir[1];
        for (std::int32_t b = blocks; b != 0; --b) {
            IirFilter(chanA, 256, samples);
            samples += 256;
            IirFilter(chanB, 256, samples);
            samples += 256;
        }
    }
}

// Exact port of Sg2ExPcmMixVoice (PREVIEW KERNEL 0x4002D028)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmMixVoice is hookable
inline void Sg2ExPcmMixVoice(Sg2ExPcmBuffer* dstBlk, const Sg2ExPcmBuffer* srcBlk, std::int32_t count) {
    AOM_MOD_HOOK(Sg2ExPcmMixVoice, dstBlk, srcBlk, count);
    float* dst = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(dstBlk->scratchBuf));  // lw v0,4(a0)
    const float* src =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(srcBlk->scratchBuf));  // lw v1,4(a1)
    if (count <= 0)
        return;  // blez a2
    do {
        *dst = *dst + *src;  // lwc1/lwc1/add.s/swc1
        ++src;               // addiu v1,v1,4
        ++dst;               // addiu v0,v0,4
    } while (--count != 0);  // addiu a2,-1 ; bne
}

// Exact port of Sg2ExPcmConvertVoice (PREVIEW KERNEL 0x4002D060)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmConvertVoice is hookable
inline void Sg2ExPcmConvertVoice(Sg2ExPcmInput* rec, std::int32_t count) {
    AOM_MOD_HOOK(Sg2ExPcmConvertVoice, rec, count);
    Sg2ExPcmBuffer* const blk = &rec->buffer;
    const std::int32_t cap = blk->capacity;
    const std::int32_t pos = blk->lipFrame;
    if ((rec->bufferMode & 2) != 0) {
        if (!(pos + count < cap)) {            // addu ; slt ; bnel
            count = cap - pos;                 // subu s1,a0,v1
            rec->ctrl = 2;                     // sw v0,0(s0)
        }
    }
    const std::int32_t mode = rec->openMode;
    const std::int32_t gainL = rec->gainL;
    const std::int32_t gainR = rec->gainR;
    const std::int32_t ringStart = rec->ringStart;  // t0
    const std::int32_t ringLimit = rec->ringLimit;  // t1
    if (mode == 0) {                                // beq v1,zero
        const std::int32_t half = (count + (static_cast<std::int32_t>(static_cast<std::uint32_t>(count) >> 31))) >>
                                  1;                    // srl 31 ; addu ; sra 1
        if (ringStart == 0 && ringLimit == 0) {         // bne t0 ; bne t1
            Sg2ExPcmConvMono(blk, half, gainL, gainR);  // jal 0x4002cba0
        } else {
            Sg2ExPcmConvMonoRing(blk, half, gainL, gainR, ringStart, ringLimit);  // jal 0x4002cc60
        }
    } else if (mode == 1) {
        if (ringStart == 0 && ringLimit == 0) {
            Sg2ExPcmConvStereo(blk, count, gainL, gainR);
        } else {
            Sg2ExPcmConvStereoRing(blk, count, gainL, gainR, ringStart, ringLimit);  // jal 0x4002cdd8
        }
    }
    // 4002d180: every arm converges here with v0 == 1.
    if (mode == 1 && rec->outputMode == 0) {
        Sg2ExPcmDownmixMono(blk, count);  // jal 0x4002cec0
    }
    Sg2ExPcmApplyAutoFilter(blk, count);      // jal 0x4002cf20
    const std::int32_t span = rec->ringSpan;  // lw v1,452
    if (span == 0)
        return;                 // beql v1,zero -> exit
    std::int32_t step = count;  // s1
    if (mode == 0) {            // bnel v0,zero
        step = (count + (static_cast<std::int32_t>(static_cast<std::uint32_t>(count) >> 31))) >>
               1;  // srl 31 ; addu ; sra 1
    }
    const std::uint32_t half = static_cast<std::uint32_t>(span) >> 1;
    const std::int32_t sum = rec->realPlayFrameCount + step;
    rec->realPlayFrameCount = sum;
    if (half != 0) {
        rec->realPlayFrameCount = static_cast<std::int32_t>(static_cast<std::uint32_t>(sum) % half);  // mfhi ; sw
    }
}

// Exact port of Sg2ExPcmMixOutput (PREVIEW KERNEL 0x4002D208)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmMixOutput is hookable
inline void Sg2ExPcmMixOutput(Sg2ExPcmOutput* rec, std::int32_t count) {
    AOM_MOD_HOOK(Sg2ExPcmMixOutput, rec, count);
    if ((rec->ctrl & 4) != 0)
        return;                                            // andi 4 ; bne
    Sg2ExPcmBuffer* const blk = &rec->buffer;              // addiu s2,s4,8
    Sg2ExPcmClearScratch(blk, count);                      // jal 0x4002cb00
    Sg2ExPcmInput* const inputs = ::sg2ExPcmInputs();      // lui/addiu sect11 0xA6318
    for (std::int32_t n = 3; n >= 0; --n) {                // s3 3 -> -1 ; bgez
        Sg2ExPcmInput* const voice = inputs + (3 - n);     // addu a0,s1,s5 ; s1 += 468
        if ((voice->ctrl & 1) != 0) {                      // andi 1 ; beql
            Sg2ExPcmConvertVoice(voice, count);            // jal 0x4002d060
            Sg2ExPcmMixVoice(blk, &voice->buffer, count);  // jal 0x4002d028
        }
    }
    Sg2ExPcmApplyAutoFilter(blk, count);  // jal 0x4002cf20
    if (rec->outputMode == 0) {           // lw v0,0(s4) ; bne
        Sg2ExPcmDownmixMono(blk, count);  // jal 0x4002cec0
    }
    Sg2ExPcmWriteBackS16(blk, count);  // j 0x4002cb20 (TAIL)
}

// Exact port of Sg2ExPcmSignalCallback (PREVIEW KERNEL 0x4002D310)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmSignalCallback is hookable
inline void Sg2ExPcmSignalCallback(Sg2ExPcmOutput* rec, std::int32_t count) {
    AOM_MOD_HOOK(Sg2ExPcmSignalCallback, rec, count);
    const std::int32_t signalCb = sg2ExPcmSignalFunc();
    const std::int32_t eeAddr = rec->buffer.pcmBuf + (rec->buffer.lipFrame << 1);
    const std::int32_t iopAddr = rec->iopAddr + (rec->iopPos << 1);
    aomcc_pcmSignalCallback(static_cast<std::uint32_t>(signalCb), 0, eeAddr, iopAddr, count << 1);
    const std::int32_t size = rec->buffer.capacity;
    const std::int32_t sum1 = rec->buffer.lipFrame + count;
    rec->buffer.lipFrame = sum1;
    const std::int32_t lim2 = rec->iopSize;
    const std::int32_t sum2 = rec->iopPos + count;
    rec->iopPos = sum2;
    if (size != 0) {
        rec->buffer.lipFrame = sum1 % size;
    }
    if (lim2 != 0) {                // no guard in the binary
        rec->iopPos = sum2 % lim2;  // mfhi v1 ; sw v1,428(s0)
    }
}

// Exact port of Sg2ExPcmUpdateAutoFilters (PREVIEW KERNEL 0x4002D850)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExPcmUpdateAutoFilters is hookable
inline void Sg2ExPcmUpdateAutoFilters() {
    AOM_MOD_HOOK(Sg2ExPcmUpdateAutoFilters);
    for (std::int32_t bank = 0; bank < 5; ++bank) {
        Sg2ExPcmBuffer* const arrayBase = (bank < 4)
                                              ? &::sg2ExPcmInputs()[bank].buffer
                                              : &sg2ExPcmState()->buffer;
        Sg2ExPcmAutoFilter* rec = &arrayBase->autoFilter[0];  // addiu s0,v0,20
        for (std::int32_t idx = 0; idx < 2; ++idx, ++rec) {   // s2 ; addiu s0,s0,196
            const std::int32_t active = rec->ctrl;
            std::int32_t flags = rec->rampFlags;
            if (active != 0 && flags != 0) {  // beq v0,zero ; beq v1,zero
                std::int32_t mode = rec->iir[0].mode;
                if ((flags & 4) != 0) {      // andi v0,v1,4 ; beq
                    mode = rec->filterMode;  // lw s1,8(s0)
                    flags &= -5;             // and v0,v1,-5
                    rec->rampFlags = flags;
                }
                float freq = rec->iir[0].freq;  // ALWAYS
                if ((flags & 1) != 0) {         // andi v0,v1,1 ; beq
                    const float d = rec->freqStep;
                    freq = freq + d;  // add.s, ALWAYS
                    const float tgt = rec->targetFreq;
                    bool clamped = false;
                    if (0.0f < d) {  // c.olt.s f2,f1 ; bc1f
                        if (tgt < freq)
                            clamped = true;  // c.olt.s f0,f21 ; bc1t
                    }
                    if (!clamped && d < 0.0f) {  // c.olt.s f1,f2 ; bc1f
                        if (freq < tgt)
                            clamped = true;  // c.olt.s f21,f0 ; bc1f
                    }
                    if (clamped) {
                        freq = tgt;   // mov.s f21,f0
                        flags &= -2;  // and v0,v1,-2
                        rec->rampFlags = flags;
                    }
                }
                float q = rec->iir[0].q_factor;  // ALWAYS
                if ((flags & 2) != 0) {          // andi v0,v1,2 ; beq
                    const float d = rec->qStep;
                    q = q + d;  // add.s, ALWAYS
                    const float tgt = rec->targetQ;
                    bool clamped = false;
                    if (0.0f <= d) {  // c.ole.s f2,f1 ; bc1f
                        if (tgt <= q)
                            clamped = true;  // c.ole.s f0,f20 ; bc1t
                    }
                    if (!clamped && d < 0.0f) {  // c.olt.s f1,f2 ; bc1f
                        if (q < tgt)
                            clamped = true;  // c.olt.s f20,f0 ; bc1f
                    }
                    if (clamped) {
                        q = tgt;  // mov.s f20,f0
                        rec->rampFlags = flags & -3;
                    }
                }
                IirParam(&rec->iir[0], mode, freq, q);  // jal 4002ee58
                IirParam(&rec->iir[1], mode, freq, q);  // a0 = s0+124
            }
            if (idx != 0)
                continue;  // bnel s2,zero
            const std::int32_t block = rec->seqBlock;
            if (block == 0)
                continue;                        // beq v0,zero
            if (rec->untilNext == 0x7FFFFFFF) {  // beql
                rec->seqBlock = 0;               // sw zero,40(s0)
                continue;
            }
            const std::int32_t tickMode = Sg2CtrlGetTickMode();  // jal 0x4001e650
            if (tickMode == 0)
                continue;  // beql v0,zero -> break
            const std::int32_t left = rec->untilNext - 1000 / tickMode;
            rec->untilNext = left;  // sw v0,36(s0), ALWAYS
            if (left >= 0)
                continue;                          // bgez v0
            const std::int32_t next = block + 20;  // addiu a0,a0,20
            rec->seqBlock = next;                  // sw a0,40(s0), ALWAYS
            Sg2ExPcmRunAutoFilterSeq(next, bank, rec->seq,
                                     rec->seqIdx);  // jal 0x4002d648
        }
    }
}

// Exact port of Sg2ExPcmOutputBufferClear (RETAIL KERNEL 0x4002FA70)
// UPGRADED: mods -- Sg2ExPcmOutputBufferClear is hookable
// HOST EQUIVALENT (rule 4a): DIntr/EIntr -> iosDI()/iosEI(); the host pair carries no nesting
//   state, so the binary's `EIntr only if DIntr returned non-zero` has nothing to test.
inline int32_t Sg2ExPcmOutputBufferClear() {
    AOM_MOD_HOOK(Sg2ExPcmOutputBufferClear);
    Sg2ExPcmOutput* const rec = sg2ExPcmState();  // 4002e324/4002e32c
    if (rec->buffer.scratchBuf != 0)
        return -1;
    iosDI();
    Sg2ExPcmMixOutput(rec, rec->buffer.capacity);
    iosEI();
    Sg2ExPcmSignalCallback(rec, rec->buffer.capacity);  // 4002e370/74
    rec->buffer.lipFrame = 0;                           // 4002e378 sw zero,24(s1)
    return 0;                                           // 4002e37c daddu v0,zero,zero
}

// Exact port of Sg2ExPcmOutputClose (PREVIEW KERNEL 0x4002E2C0)
// 24 instructions
// UPGRADED: mods -- Sg2ExPcmOutputClose is hookable
inline int32_t Sg2ExPcmOutputClose() {
    AOM_MOD_HOOK(Sg2ExPcmOutputClose);
    iosDI();
    Sg2ExPcmOutputCtrl(2);
    Sg2ExPcmOutput* const st = sg2ExPcmState();
    st->buffer.scratchBuf = 0;
    iosEI();
    return 0;
}

// Exact port of Sg2ExPcmOutputCtrl (PREVIEW KERNEL 0x4002E3D8)
// UPGRADED: mods -- Sg2ExPcmOutputCtrl is hookable
inline void Sg2ExPcmOutputCtrl(int32_t flags) {
    AOM_MOD_HOOK(Sg2ExPcmOutputCtrl, flags);
    if ((flags & 3) == 3)
        return;                                               // andi v0,s0,3 ; beq v0,v1(=3)
    Sg2ExPcmOutput* const st = sg2ExPcmState();               // sect11 +0xA6160
    if (flags & 1) {
        if ((st->ctrl & 1) == 0) {
            const int32_t handle = st->iopAddr;
            st->buffer.lipFrame = 0;
            if (handle != 0 && st->buffer.scratchBuf != 0) {
                Sg2RemoteSend(32, handle,
                              st->iopSize << 1, 0);
            }
        }
    }
    if (flags & 2)
        Sg2RemoteSend(33, 0, 0, 0);  // jal 0x4002F0C8 inlined
    st->ctrl = flags;                // sw s0,4(v0)
}

// Exact port of Sg2ExPcmOutputGetLipFrame (PREVIEW KERNEL 0x4002E478)
// UPGRADED: mods -- Sg2ExPcmOutputGetLipFrame is hookable
// THREE instructions
inline int32_t Sg2ExPcmOutputGetLipFrame() {
    AOM_MOD_HOOK(Sg2ExPcmOutputGetLipFrame);
    return sg2ExPcmState()->buffer.lipFrame;
}

// Exact port of Sg2ExPcmOutputOpen (PREVIEW KERNEL 0x4002E1E0)
// 56 instructions
// UPGRADED: mods -- Sg2ExPcmOutputOpen is hookable
inline int32_t Sg2ExPcmOutputOpen(int32_t iopAddr, int32_t pcmBuf, int32_t size) {
    AOM_MOD_HOOK(Sg2ExPcmOutputOpen, iopAddr, pcmBuf, size);
    Sg2ExPcmOutput* const st = sg2ExPcmState();  // sect-11 +0xA6160
    if (st->buffer.scratchBuf != 0)
        return -1;  // lw a2,12(s1) ; bne
    const int32_t buf = static_cast<int32_t>(
        reinterpret_cast<uintptr_t>(ps2mem::mallocAlign(0, static_cast<std::size_t>((size / 2) * 4), 16)));
    st->buffer.scratchBuf = buf;  // sw v1,12(s1) -- ALWAYS
    if (buf == 0)
        return -2;
    iosDI();
    st->buffer.scratchCount = size;
    st->iopSize = size;
    st->iopAddr = iopAddr;
    st->buffer.pcmBuf = pcmBuf;
    st->signalHalf = 0;
    st->buffer.capacity = size;
    st->buffer.lipFrame = 0;
    Sg2ExPcmOutputBufferClear();
    st->buffer.lipFrame = 0;
    st->iopPos = 0;
    Sg2ExPcmOutputAutoFilterInit(0);
    Sg2ExPcmOutputAutoFilterInit(1);
    st->outputMode = 1;
    iosEI();
    return 0;
}

// Exact port of Sg2ExPcmOutputSetAutoFilter (PREVIEW KERNEL 0x4002E570)
// 27 instructions
// UPGRADED: mods -- Sg2ExPcmOutputSetAutoFilter is hookable
inline int32_t Sg2ExPcmOutputSetAutoFilter(int32_t seq, int32_t idx) {
    AOM_MOD_HOOK(Sg2ExPcmOutputSetAutoFilter, seq, idx);
    const int32_t count =
        Sg2ExPcmCheckAutoFilterSeq(::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<uint32_t>(seq)));
    if (count == -1)
        return count;  // beq v1,a0 -> RETURN -1
    if (!(idx < count))
        return -2;  // slt a1,s0,v1 then beq, both
                    //   delay slots ALWAYS run
    // 4002e5b0 addiu a1,zero,5 -- the bank argument.  5 is >= 4, which is exactly how
    // 0x4002D648's `slti v0,s1,4` selects the OUTPUT record array 0x400DCDA8 instead of the
    // input one; the output side has no bank index of its own.
    Sg2ExPcmRunAutoFilterSeq(Sg2ExPcmGetAutoFilterSeqBlock(seq, idx), 5, seq,
                             idx);  // jal 0x4002d828 / 0x4002d648
    return 0;                       // daddu v0,zero,zero
}

// Exact port of Sg2ExPcmOutputSetAutoFilterDirect (PREVIEW KERNEL 0x4002E4A8)
// 77 instructions
// UPGRADED: mods -- Sg2ExPcmOutputSetAutoFilterDirect is hookable
// UNRECOVERABLE: the GPR/FP interleave in the host signature, exactly as for the input twin --
// same choice, GPRs first.
// ⚠ Unlike the input twin there is NO bounds check on the index here, and EIntr runs BEFORE the
// call rather than after it (4002e520 vs 4002e568 `j 0x4002d498`, a TAIL jump).  Both are kept.
inline void Sg2ExPcmOutputSetAutoFilterDirect(int32_t index, int32_t ms, int32_t mode, float freq, float q) {
    AOM_MOD_HOOK(Sg2ExPcmOutputSetAutoFilterDirect, index, ms, mode, freq, q);
    iosDI();                           // jal 0x4010FB20 DIntr
    Sg2ExPcmBuffer* const arrayBase =  // addiu s1,v0,24936 -> 0xA6168
        &sg2ExPcmState()->buffer;
    Sg2ExPcmAutoFilter* const p196 = &arrayBase->autoFilter[index];
    p196->seq = 0;
    p196->seqIdx = -1;
    p196->seqBlock = 0;
    iosEI();                                                            // jal 0x4010FB70, BEFORE the call
    const int32_t modeArg = (mode == -1000) ? 0 : mode;                 // xor v0,s2,-1000 ; movn a3,s2,v0
    Sg2ExPcmSetAutoFilterRamp(arrayBase, index, ms, modeArg, freq, q);  // j 0x4002d498 (TAIL)
}

// Exact port of Sg2ExPcmOutputSetEffect (PREVIEW KERNEL 0x4002E3B0) -- FIVE instructions, a pure
// UPGRADED: mods -- Sg2ExPcmOutputSetEffect is hookable
inline int32_t Sg2ExPcmOutputSetEffect(int32_t enable) {
    AOM_MOD_HOOK(Sg2ExPcmOutputSetEffect, enable);
    return Sg2StPcmSetEffect(enable);  // j 0x4002f128 (TAIL CALL)
}

// Exact port of Sg2ExPcmOutputSetOutputMode (PREVIEW KERNEL 0x4002E3C8)
// UPGRADED: mods -- Sg2ExPcmOutputSetOutputMode is hookable
// THREE instructions
inline void Sg2ExPcmOutputSetOutputMode(int32_t mode) {
    AOM_MOD_HOOK(Sg2ExPcmOutputSetOutputMode, mode);
    sg2ExPcmState()->outputMode = mode;
}

// Exact port of Sg2ExPcmOutputSetVol (PREVIEW KERNEL 0x4002E398)
// five instructions
// UPGRADED: mods -- Sg2ExPcmOutputSetVol is hookable
inline void Sg2ExPcmOutputSetVol(int32_t arg0, int32_t arg1) {
    AOM_MOD_HOOK(Sg2ExPcmOutputSetVol, arg0, arg1);
    Sg2RemoteSend(34, arg0, arg1, 0);  // j 0x4002f0f8 inlined
}

// Exact port of Sg2ExPcmSetSignal (PREVIEW KERNEL 0x4002E6E0)
// UPGRADED: mods -- Sg2ExPcmSetSignal is hookable
// THREE instructions:
inline void Sg2ExPcmSetSignal(int32_t callback) {
    AOM_MOD_HOOK(Sg2ExPcmSetSignal, callback);
    sg2ExPcmSignalFunc() = callback;  // sw a0
}

// Exact port of Sg2ExPcmTickProc (PREVIEW KERNEL 0x4002E620)
// UPGRADED: mods -- Sg2ExPcmTickProc is hookable
inline void Sg2ExPcmTickProc() {
    AOM_MOD_HOOK(Sg2ExPcmTickProc);
    Sg2ExPcmUpdateAutoFilters();            // jal @0x4002e630, no args
    Sg2ExPcmOutput* rec = sg2ExPcmState();  // 4002e638/4002e63c
    if ((rec->ctrl & 2) != 0)
        return;
    // 4002e65c/64/70 `srl v1,v0,31 / addu / sra v1,v1,1` is the signed divide-by-2 idiom
    // (round toward zero), applied to Sg2StPcmIopTransOffset's return.
    const std::int32_t offsetHalf = Sg2StPcmIopTransOffset() / 2;  // jal @0x4002e650
    const std::int32_t count = rec->iopSize / 2;
    if (count == 0)
        return;
    if (offsetHalf / count == rec->signalHalf)
        return;
    Sg2ExPcmMixOutput(rec, count);       // jal @0x4002e694 (s1, s0)
    Sg2ExPcmSignalCallback(rec, count);  // jal @0x4002e6a0 (s1, s0)
    // 4002e6a8..4002e6c4: v1 = *(rec+0x1B0) + 1, then v1 -= ((v1/2) << 1) -- the signed
    // modulo-2 idiom, so the block index toggles 0/1.
    const std::int32_t next = rec->signalHalf + 1;
    rec->signalHalf = next - ((next / 2) * 2);
}

// Exact port of Sg2ExStAdpcmClose (PREVIEW KERNEL 0x400200C0)
// fifty-three instructions
// UPGRADED: mods -- Sg2ExStAdpcmClose is hookable
inline int32_t Sg2ExStAdpcmClose(int32_t work) {
    AOM_MOD_HOOK(Sg2ExStAdpcmClose, work);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    int32_t status = -1;                  // s4, set in a PLAIN bne's delay
    if (w->state >= kExStAdpcmPlaying) {  // slti v0,v0,16 ; bne
        Sg2ExStAdpcmStop(work);           // jal 0x4001F9F0
    }
    w->state = kExStAdpcmClosed;  // sw zero,0(s1)
    int32_t* const slotFlags = &sg2ExStAdpcmSlotFlags();
    for (int32_t bit = 0; bit < 48; ++bit) {  // sltiu v0,s0,48 ; bne
        const uint64_t mask = w->voiceMask;   // ld v0,160(s1)
        if ((mask & (1ull << (bit & 63))) == 0)
            continue;          // dsllv ; and ; beq
        Sg2StAdpcmClose(bit);  // jal 0x4002C0B0
        status = 0;            // the jal's delay slot
        slotFlags[bit] = 1;    // sw s3,0(s2)
    }
    if ((w->flags & kExStEndSignalled) == 0) {  // andi 2 ; bne
        const uint32_t fn = static_cast<uint32_t>(sg2ExStAdpcmSignalFunc());
        aomcc_adpcmStreamSignal(fn, work, kExStCmdEnd, 0, 0);  // 40020168 jalr
    }
    return status;  // daddu v0,s4,zero
}

// Exact port of Sg2ExStAdpcmCont (PREVIEW KERNEL 0x4001F9C8)
// nine instructions
// UPGRADED: mods -- Sg2ExStAdpcmCont is hookable
inline int32_t Sg2ExStAdpcmCont(int32_t work) {
    AOM_MOD_HOOK(Sg2ExStAdpcmCont, work);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    const int32_t saved = w->pausedState;            // lw v0,4(a0)
    const int32_t pitch = w->header.pitch;           // lw a1,48(a0)
    w->state = saved;                                // sw v0,0(a0)
    return Sg2StAdpcmSetPitch(w->voiceMask, pitch);  // j 0x4002C158
}

// Exact port of Sg2ExStAdpcmGetBuffer (PREVIEW KERNEL 0x4001FB20)
// ten instructions
// UPGRADED: mods -- Sg2ExStAdpcmGetBuffer is hookable
inline int32_t Sg2ExStAdpcmGetBuffer(int32_t work, int32_t* out0, int32_t* out1, int32_t* out2, int32_t* out3) {
    AOM_MOD_HOOK(Sg2ExStAdpcmGetBuffer, work, out0, out1, out2, out3);
    const Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<const Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    *out0 = w->buffer[0];
    *out1 = w->buffer[1];
    *out2 = w->buffer[2];
    *out3 = w->buffer[3];
    return 0;  // daddu v0,zero,zero
}

// Exact port of Sg2ExStAdpcmGetFd (PREVIEW KERNEL 0x4001F2F0)
// UPGRADED: mods -- Sg2ExStAdpcmGetFd is hookable
// TWO instructions, and they are the
inline int32_t Sg2ExStAdpcmGetFd(int32_t work) {
    AOM_MOD_HOOK(Sg2ExStAdpcmGetFd, work);
    return ps2mem::ps2ptr<const Sg2ExStAdpcmWork>(static_cast<uint32_t>(work))->lsn;
}

// Exact port of Sg2ExStAdpcmGetLsn (PREVIEW KERNEL 0x4001F308)
// UPGRADED: mods -- Sg2ExStAdpcmGetLsn is hookable
// TWO instructions, byte-identical to
inline int32_t Sg2ExStAdpcmGetLsn(int32_t work) {
    AOM_MOD_HOOK(Sg2ExStAdpcmGetLsn, work);
    return ps2mem::ps2ptr<const Sg2ExStAdpcmWork>(static_cast<uint32_t>(work))->lsn;
}

// Exact port of Sg2ExStAdpcmGetTargetLsn (PREVIEW KERNEL 0x4001F310)
// five instructions
// UPGRADED: mods -- Sg2ExStAdpcmGetTargetLsn is hookable
inline int32_t Sg2ExStAdpcmGetTargetLsn(int32_t work) {
    AOM_MOD_HOOK(Sg2ExStAdpcmGetTargetLsn, work);
    const Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<const Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    const uint32_t bytes = static_cast<uint32_t>(w->transferPos);  // lw v0,584(a0)
    return w->lsn +                                                // lw v1,728(a0)
           static_cast<int32_t>(bytes >> 11);                      // srl 11 ; addu
}

// Exact port of Sg2ExStAdpcmGetUserParam (PREVIEW KERNEL 0x4001F338)
// UPGRADED: mods -- Sg2ExStAdpcmGetUserParam is hookable
// TWO instructions:
inline int32_t Sg2ExStAdpcmGetUserParam(int32_t work) {
    AOM_MOD_HOOK(Sg2ExStAdpcmGetUserParam, work);
    return ps2mem::ps2ptr<const Sg2ExStAdpcmWork>(static_cast<uint32_t>(work))->userParam;
}

// Exact port of Sg2ExStAdpcmInit (PREVIEW KERNEL 0x4001EC48)
// twenty-four instructions
// UPGRADED: mods -- Sg2ExStAdpcmInit is hookable
inline void Sg2ExStAdpcmInit() {
    AOM_MOD_HOOK(Sg2ExStAdpcmInit);
    int32_t* const slotFlags = &sg2ExStAdpcmSlotFlags();
    for (int32_t i = 47; i >= 0; --i)
        slotFlags[i] = 0;          // the backwards 48-entry sweep
    Sg2StAdpcmInit();              // jal 0x4002C278
    sg2ExStAdpcmOutputMode() = 1;  // output mode
    sg2ExStAdpcmStopMode() = 0;    // stop mode
}

// Exact port of Sg2ExStAdpcmIopReadAdr (PREVIEW KERNEL 0x4001FA70)
// UPGRADED: mods -- Sg2ExStAdpcmIopReadAdr is hookable
// Not "no IOP": it walks a 64-bit
inline int32_t Sg2ExStAdpcmIopReadAdr(int32_t work, int32_t n) {
    AOM_MOD_HOOK(Sg2ExStAdpcmIopReadAdr, work, n);
    const uint64_t mask = ps2mem::ps2ptr<const Sg2ExStAdpcmWork>(static_cast<uint32_t>(work))->voiceMask;
    uint32_t i = 0;
    for (;;) {
        const int32_t bit = static_cast<int32_t>(i);  // dsll32/dsra32
        ++i;                                          // daddiu a2,a2,1
        if (mask & (1ULL << (bit & 63))) {            // dsllv / and
            if (--n < 0)
                return Sg2StAdpcmIopReadAdr(bit);  // addiu a1,-1 ; bgez ; jal
        }
        if (!(i < 48))
            return 0;  // sltiu v1,a2,48 ; bne
    }
}

// Exact port of Sg2ExStAdpcmLoopSecNum (PREVIEW KERNEL 0x4001FB08)
// six instructions
// UPGRADED: mods -- Sg2ExStAdpcmLoopSecNum is hookable
inline int32_t Sg2ExStAdpcmLoopSecNum(int32_t work, int32_t* out0, int32_t* out1) {
    AOM_MOD_HOOK(Sg2ExStAdpcmLoopSecNum, work, out0, out1);
    const Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<const Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    *out0 = w->header.loopStart;    // lw v1,56(a0)
    *out1 = w->header.sectorCount;  // lw a1,60(a0)
    return 0;                       // daddu v0,zero,zero
}

// Exact port of Sg2ExStAdpcmOpen (PREVIEW KERNEL 0x4001F180)
// eighty-eight instructions
// UPGRADED: mods -- Sg2ExStAdpcmOpen is hookable
inline int32_t Sg2ExStAdpcmOpen(int32_t work, int32_t src, int32_t a2, int32_t a3, int32_t t0, int32_t t1) {
    AOM_MOD_HOOK(Sg2ExStAdpcmOpen, work, src, a2, a3, t0, t1);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    const Sg2ExStHeader* const s = ps2mem::ps2ptr<const Sg2ExStHeader>(static_cast<uint32_t>(src));
    std::memcpy(&w->header, s, 120);       // the two 120-byte copy loops
    w->buffer[0] = a2;
    w->buffer[1] = a3;
    w->buffer[2] = t0;
    w->buffer[3] = t1;
    w->lsn = 0;
    w->userParam = 0;
    w->loopStartPos = s->loopStart << 11;  // lw 16(a1) ; sll 11
    w->endPos = s->sectorCount << 11;      // lw 20(a1) ; sll 11
    for (int32_t i = 0; i < 16; ++i) {     // eight passes, two words each
        w->trkVolume[i] = 100;
    }
    w->pitchPercent = 100;              // sw v0,716(t2)
    return Sg2ExStAdpcmOpenFake(work);  // j 0x4001F0F8
}

// Exact port of Sg2ExStAdpcmAllocVoices (PREVIEW KERNEL 0x4001EE60)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExStAdpcmAllocVoices is hookable
inline int32_t Sg2ExStAdpcmAllocVoices(int32_t work) {
    AOM_MOD_HOOK(Sg2ExStAdpcmAllocVoices, work);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    const int32_t nch = w->header.channelCount;              // lh s6,6(s7), s7 = s1 + 40
    const int32_t chStride = (nch != 0) ? (2048 / nch) : 0;  // div v0,s6 (+ the trap)
    uint64_t reverbOn[2] = {0, 0};                           // sp+0,  sp+8
    uint64_t reverbOff[2] = {0, 0};                          // sp+16, sp+24
    int32_t byteBase = 0;                                    // s8
    int32_t cursor = 80;                                     // sp+36
    int32_t* const slotFlags = &sg2ExStAdpcmSlotFlags();
    for (int32_t ch = 0; ch < nch; ++ch) {
        const int32_t sizePerCh = w->buffer[3];
        const int32_t startBase = w->buffer[0];
        const int32_t altBase = w->buffer[2];
        const int32_t flags = w->flags;
        const int32_t span = w->buffer[1];
        w->open.bufAddr = startBase + byteBase;
        w->open.bufSize = span;
        w->open.chAddr = altBase + sizePerCh * ch;
        w->open.chSize = sizePerCh;
        const int32_t first = ((flags & kExStUpperVoices) != 0) ? 24 : 0;  // andi 0x40 ; beq
        const int32_t end = ((flags & kExStUpperVoices) != 0) ? 48 : 24;
        int32_t idx = first;  // a1
        int32_t slot = 0;     // s2
        while (idx < end && slotFlags[idx] != 1)
            ++idx;  // the two bnel scans
        if (idx == end)
            return -1;                                                            // beq a1,a2 -> 0x4001F0C4
        slot = idx;                                                               // daddu s2,a1,zero
        slotFlags[idx] = 2;                                                       // sw a3/v0,0(...)
        w->open.voice = slot;
        w->open.format = w->header.format;
        const int32_t trkSw = w->header.trkDspSw[(cursor - 80) / 4];
        uint64_t* const acc = (trkSw != 0)
                                  ? &reverbOn[static_cast<uint32_t>(slot) / 24u]  // __udivdi3
                                  : &reverbOff[static_cast<uint32_t>(slot) / 24u];
        *acc |=
            static_cast<uint64_t>(static_cast<uint32_t>(1 << (static_cast<uint32_t>(slot) % 24u)));  // __umoddi3 ; sllv
        Sg2StAdpcmOpen(work + static_cast<int32_t>(offsetof(Sg2ExStAdpcmWork, open)));               // jal 0x4002C028
        w->voiceMask |= (1ull << (slot & 63));  // dsllv ; or ; sd 160(s1)
        cursor += 4;                            // addiu a1,a1,4
        byteBase += chStride;                   // addu s8,s8,a3
    }
    for (int32_t core = 0; core < 2; ++core) {  // slti v0,s3,2 ; bne
        if (reverbOn[core] != 0) {              // beql v0,zero
            Sg2SlotSetReverbOnBit(
                core, static_cast<int32_t>(static_cast<uint32_t>(reverbOn[core])));  // lw a1,0(a1) -- LOW word
        }
        if (reverbOff[core] != 0) {  // beql v0,zero
            Sg2SlotSetReverbOffBit(core, static_cast<int32_t>(static_cast<uint32_t>(reverbOff[core])));
        }
    }
    w->state = kExStAdpcmOpen;  // sw v1,0(s1)
    return 0;                   // daddu v0,zero,zero
}

// Exact port of Sg2ExStAdpcmOpenFake (PREVIEW KERNEL 0x4001F0F8)
// thirty-three instructions
// UPGRADED: mods -- Sg2ExStAdpcmOpenFake is hookable
inline int32_t Sg2ExStAdpcmOpenFake(int32_t work) {
    AOM_MOD_HOOK(Sg2ExStAdpcmOpenFake, work);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    if (w->state != kExStAdpcmClosed)
        return -3;  // lw v1,0(s0) ; bne
    if (w->header.magic != 0x54535845)
        return -1;                                    // 'EXST' ; bne
    w->iopReadPos = 0;
    w->transferPos = 0;
    w->voiceMask = 0;
    w->commandRead = 0;
    w->commandWrite = 0;
    std::memset(w->commandRing, 0, 384);              // jal memset
    w->flags = w->initFlags;                          // lw v1,12(s0) ; sw 8(s0)
    const int32_t r = Sg2ExStAdpcmAllocVoices(work);  // jal 0x4001EE60
    return (r == 0) ? 0 : -2;                         // movz v1,zero,v0
}

// Exact port of Sg2ExStAdpcmPause (PREVIEW KERNEL 0x4001F980)
// fourteen instructions
// UPGRADED: mods -- Sg2ExStAdpcmPause is hookable
inline int32_t Sg2ExStAdpcmPause(int32_t work) {
    AOM_MOD_HOOK(Sg2ExStAdpcmPause, work);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    const int32_t state = w->state;  // lw v1,0(a0)
    if (state == kExStAdpcmPaused)
        return -1;                               // beq v1,a2
    w->pausedState = state;                      // sw v1,4(a0)
    w->state = kExStAdpcmPaused;                 // sw a2,0(a0)
    return Sg2StAdpcmSetPitch(w->voiceMask, 0);  // j 0x4002C158
}

// Exact port of Sg2ExStAdpcmPitchPercent (PREVIEW KERNEL 0x4001F8A8)
// twenty instructions
// UPGRADED: mods -- Sg2ExStAdpcmPitchPercent is hookable
inline int32_t Sg2ExStAdpcmPitchPercent(int32_t work, int32_t pct) {
    AOM_MOD_HOOK(Sg2ExStAdpcmPitchPercent, work, pct);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    w->pitchPercent = pct;  // sw a2,716(a0)
    if (w->state < kExStAdpcmPlaying)
        return -1;                                        // slti 16 ; bne
    const int32_t base = w->header.pitch;                 // lw a1,48(a0)
    const uint64_t mask = w->voiceMask;                   // ld a0,160(a0)
    return Sg2StAdpcmSetPitch(mask, (base * pct) / 100);  // mult ; div ; j 0x4002C158
}

// Exact port of Sg2ExStAdpcmPlay (PREVIEW KERNEL 0x4001F908)
// twenty-nine instructions
// 🛑 UNRECOVERABLE: the value returned on the `state != 8` arm.  s1 is saved at 0x4001F918 and
// UPGRADED: mods -- Sg2ExStAdpcmPlay is hookable
//   restored at 0x4001F970, and on that arm nothing writes it in between, so 0x4001F968 hands
//   back the CALLER's s1 -- a callee-saved register this function never defines.  The binary
//   determines the value on the success arm only; on this one it is whatever the caller left,
//   which no host can reproduce and no call site in this tree consumes.
//   CHOICE: return -1.  Tie-breaker: -1 is what every state-gated neighbour in this family
//   (PitchPercent, Pause, Stop, TrkDspSw, VolumePercent) returns for "wrong state", and this
//   arm IS the wrong-state arm; returning 0 would report success for a stream that did not
//   start.  Labelled as a choice rather than derived.
inline int32_t Sg2ExStAdpcmPlay(int32_t work) {
    AOM_MOD_HOOK(Sg2ExStAdpcmPlay, work);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    if (w->state != kExStAdpcmReady) {  // bnel v0,v1
        w->flags |= kExStPlayPending;   // ori v0,v0,4 ; sw 8(s0)
        return -1;                      // see UNRECOVERABLE above
    }
    w->state = kExStAdpcmPlaying;
    const int32_t r = Sg2StAdpcmPlay(w->voiceMask);
    ____VolReflection(work);
    Sg2ExStAdpcmPitchPercent(work, w->pitchPercent);
    return r;
}

// Exact port of Sg2ExStAdpcmPreLoad (PREVIEW KERNEL 0x40020030)
// UPGRADED: mods -- Sg2ExStAdpcmPreLoad is hookable
// Not disc I/O at all: it pushes up to
inline int32_t Sg2ExStAdpcmPreLoad(int32_t work) {
    AOM_MOD_HOOK(Sg2ExStAdpcmPreLoad, work);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    if (w->state != kExStAdpcmOpen)
        return -1;
    const int32_t flags = w->flags;
    w->state = kExStAdpcmPreloading;
    if ((flags & kExStNoSeek) == 0)
        Sg2ExStAdpcmPushCommand(w, kExStCmdSeek, 0, 0);                        // bne v0,zero skips the push
    Sg2ExStAdpcmPushCommand(w, kExStCmdTransfer, w->buffer[0], w->buffer[1]);  // lw a2,560 ; lw a3,564
    if ((w->flags & kExStPreloadTail) != 0)
        Sg2ExStAdpcmPushCommand(w, kExStCmdPreloadTail, 0, 0);  // andi 0x10 ; beq
    return 0;                                                   // daddu v0,zero,zero
}

// Exact port of Sg2ExStAdpcmPushCommand (PREVIEW KERNEL 0x4001FB58), unnamed FUN_4001fb58
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExStAdpcmPushCommand is hookable
// Pushes {kind, v1, v2} onto the stream work's 32-entry command ring (+0xA8, 12-byte records,
// write cursor +0x22C). A kind-1 push repeats once as kind 8, values zeroed, while flags bit 3
// is set (0x4001FBF8 `bne` with `addiu t1,zero,8` in its delay slot).
inline void Sg2ExStAdpcmPushCommand(Sg2ExStAdpcmWork* obj, int32_t kind, int32_t v1, int32_t v2) {
    AOM_MOD_HOOK(Sg2ExStAdpcmPushCommand, obj, kind, v1, v2);
    int32_t* const cursor = &obj->commandWrite;
    for (;;) {
        obj->commandRing[*cursor][0] = kind;  // 4001fb8c
        obj->commandRing[*cursor][1] = v1;    // 4001fba4
        v1 = 0;                               // 4001fba8
        const int32_t old = *cursor;          // 4001fbac
        obj->commandRing[old][2] = v2;        // 4001fbd8
        v2 = 0;                               // 4001fbe0
        *cursor = (old + 1) % 32;             // 4001fbec
        if (kind != kExStCmdTransfer)
            return;  // 4001fbe8
        if ((obj->flags & kExStTransferMark) == 0)
            return;                   // 4001fbf0..f8
        kind = kExStCmdTransferMark;  // 4001fbfc
    }
}

// Exact port of Sg2ExStAdpcmQuit (PREVIEW KERNEL 0x4001ECB8)
// seven instructions
// UPGRADED: mods -- Sg2ExStAdpcmQuit is hookable
inline int32_t Sg2ExStAdpcmQuit() {
    AOM_MOD_HOOK(Sg2ExStAdpcmQuit);
    Sg2ExStAdpcmSlotFree();   // jal 0x4001EDA8
    return Sg2StAdpcmQuit();  // j 0x4002C2A8
}

// Exact port of Sg2ExStAdpcmSetFd (PREVIEW KERNEL 0x4001F2E0)
// UPGRADED: mods -- Sg2ExStAdpcmSetFd is hookable
// THREE instructions:
inline int32_t Sg2ExStAdpcmSetFd(int32_t work, int32_t fd) {
    AOM_MOD_HOOK(Sg2ExStAdpcmSetFd, work, fd);
    ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work))->lsn = fd;
    return 0;  // daddu v0,zero,zero
}

// Exact port of Sg2ExStAdpcmSetLsn (PREVIEW KERNEL 0x4001F2F8)
// UPGRADED: mods -- Sg2ExStAdpcmSetLsn is hookable
// THREE instructions, byte-identical to
inline int32_t Sg2ExStAdpcmSetLsn(int32_t work, int32_t lsn) {
    AOM_MOD_HOOK(Sg2ExStAdpcmSetLsn, work, lsn);
    ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work))->lsn = lsn;
    return 0;  // daddu v0,zero,zero
}

// Exact port of Sg2ExStAdpcmSetOutputMode (PREVIEW KERNEL 0x4001FAD8)
// eleven instructions
// UPGRADED: mods -- Sg2ExStAdpcmSetOutputMode is hookable
inline void Sg2ExStAdpcmSetOutputMode(int32_t work, int32_t mode) {
    AOM_MOD_HOOK(Sg2ExStAdpcmSetOutputMode, work, mode);
    sg2ExStAdpcmOutputMode() = mode;  // sw a1,0(v0)
    if (work == 0)
        return;               // beq a0,zero
    ____VolReflection(work);  // j 0x4001F7C8
}

// Exact port of Sg2ExStAdpcmSetSignal (PREVIEW KERNEL 0x4001FB48)
// UPGRADED: mods -- Sg2ExStAdpcmSetSignal is hookable
// THREE instructions:
inline void Sg2ExStAdpcmSetSignal(int32_t callback) {
    AOM_MOD_HOOK(Sg2ExStAdpcmSetSignal, callback);
    sg2ExStAdpcmSignalFunc() = callback;
}

// Exact port of Sg2ExStAdpcmSetUserParam (PREVIEW KERNEL 0x4001F328)
// UPGRADED: mods -- Sg2ExStAdpcmSetUserParam is hookable
// THREE instructions:
inline int32_t Sg2ExStAdpcmSetUserParam(int32_t work, int32_t param) {
    AOM_MOD_HOOK(Sg2ExStAdpcmSetUserParam, work, param);
    ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work))->userParam = param;
    return 0;  // daddu v0,zero,zero
}

// Exact port of Sg2ExStAdpcmSlotFree (PREVIEW KERNEL 0x4001EDA8)
// UPGRADED: mods -- Sg2ExStAdpcmSlotFree is hookable
inline std::int32_t Sg2ExStAdpcmSlotFree() {
    AOM_MOD_HOOK(Sg2ExStAdpcmSlotFree);
    std::int32_t* tbl = &sg2ExStAdpcmSlotFlags();
    std::int32_t freed = 0;
    for (std::int32_t i = 0; i < 48; ++i) {
        if (tbl[i] > 0) {  // blezl: entries <= 0 are already free
            Sg2SlotFree(i);
            tbl[i] = 0;
            ++freed;
        }
    }
    return freed;
}

// Exact port of Sg2ExStAdpcmSlotMalloc (PREVIEW KERNEL 0x4001ECD8)
// UPGRADED: mods -- Sg2ExStAdpcmSlotMalloc is hookable
// UNBLOCKED 2026-08-20: both of the
inline int32_t Sg2ExStAdpcmSlotMalloc(int32_t count) {
    AOM_MOD_HOOK(Sg2ExStAdpcmSlotMalloc, count);
    return Sg2ExStAdpcmSlotReserv(0, count);  // daddu a1,a0 / daddu a0,zero / j 0x4001ECF8
}

// Exact port of Sg2ExStAdpcmSlotReserv (PREVIEW KERNEL 0x4001ECF8)
// 43 instructions
// UPGRADED: mods -- Sg2ExStAdpcmSlotReserv is hookable
inline int32_t Sg2ExStAdpcmSlotReserv(int32_t flag, int32_t count) {
    AOM_MOD_HOOK(Sg2ExStAdpcmSlotReserv, flag, count);
    const int32_t mode = (flag != 0) ? 1 : 0;  // sltu s3,zero,a0 -- a0 is a BOOLEAN
    if (count <= 0)
        return 0;                                          // blez a1 -> falls straight to the return
    int32_t* const flags = &sg2ExStAdpcmSlotFlags();       // HI16 0x00090000 + LO16 0xFFFF9940 = +0x89940
                                                           //   on sect-11 base 0x40036C40 (the carry rule:
                                                           //   a naive concat would give 0x99940)
    int32_t taken = 0;                                     // s2
    for (int32_t i = count; i != 0; --i) {                 // addiu s1,s1,-1 ; bne s1,zero
        const int32_t slot = Sg2SlotFreeSearchTerm(mode);  // jal 0x40026340, a0 = s3
        if (slot == -1)
            continue;           // beq s0,s5(=-1)
        Sg2SlotBlock(3, slot);  // jal 0x400280C8 (a0 = 3, a1 = slot)
        ++taken;                // the jal delay slot
        flags[slot] = 1;        // sw s4,0(v0)
    }
    return taken;  // daddu v0,s2,zero
}

// Exact port of Sg2ExStAdpcmStepState (PREVIEW KERNEL 0x4001FC08), unnamed FUN_4001fc08
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExStAdpcmStepState is hookable
// The stream state step 0x4001FD40 runs after each drained command. State 2 becomes 8 once the
// NEXT unread command is the last preload kind (16, else 8, else 1, by flags bits 4/3); the
// store at 0x4001FD24 is a delay slot, so it happens whether or not play was requested.
inline void Sg2ExStAdpcmStepState(Sg2ExStAdpcmWork* obj) {
    AOM_MOD_HOOK(Sg2ExStAdpcmStepState, obj);
    int32_t* const state = &obj->state;
    const int32_t st = static_cast<int32_t>(static_cast<uint32_t>(*state) & 0xFFFF7FFFu);
    const int32_t work = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj));
    if (st == kExStAdpcmPlaying)
        return;     // 4001fc2c
    if (st < 17) {  // 4001fc30 slti
        if (st != kExStAdpcmPreloading)
            return;                                                  // 4001fc40 beql
        const int32_t flags = obj->flags;                            // 4001fcb4
        const int32_t kind = obj->commandRing[obj->commandRead][0];  // 4001fcd4
        bool last;
        if ((flags & kExStPreloadTail) != 0)
            last = (kind == 16);  // 4001fcd8
        else if ((flags & kExStTransferMark) != 0)
            last = (kind == 8);  // 4001fcf4
        else
            last = (kind == kExStCmdTransfer);  // 4001fd08/0c
        if (!last)
            return;                                // 4001fd10
        *state = kExStAdpcmReady;                  // 4001fd24
        if ((obj->flags & kExStPlayPending) != 0)  // 4001fd18..20
            Sg2ExStAdpcmPlay(work);                // 4001fd28
        return;
    }
    if (st == kExStAdpcmLoopWrap) {  // 4001fc50
        *state = kExStAdpcmPlaying;  // 4001fca4
        obj->transferPos = obj->loopStartPos;
        return;
    }
    if (st != kExStAdpcmEnded)
        return;              // 4001fc58 bnel
    Sg2ExStAdpcmStop(work);  // 4001fc60
    if ((obj->flags & kExStEndSignalled) != 0)
        return;                                       // 4001fc68..70
    Sg2ExStAdpcmPushCommand(obj, kExStCmdEnd, 0, 0);  // 4001fc84
    obj->flags |= kExStEndSignalled;                  // 4001fc8c..98
}

// Exact port of Sg2ExStAdpcmStop (PREVIEW KERNEL 0x4001F9F0)
// thirty-two instructions
// UPGRADED: mods -- Sg2ExStAdpcmStop is hookable
inline int32_t Sg2ExStAdpcmStop(int32_t work) {
    AOM_MOD_HOOK(Sg2ExStAdpcmStop, work);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    if (sg2ExStAdpcmStopMode() == 0) {       // bne
        const uint64_t mask = w->voiceMask;  // ld t0,160(a0)
        int32_t* const slotFlags = &sg2ExStAdpcmSlotFlags();
        for (int32_t bit = 0; bit < 48; ++bit) {  // sltiu v1,a1,48 ; bne
            if ((mask & (1ull << (bit & 63))) != 0)
                slotFlags[bit] = 1;  // dsllv ; and ; beq ; sw
        }
    }
    const int32_t state = w->state;  // lw v0,0(a0)
    w->state = kExStAdpcmClosed;     // sw zero,0(a0) -- always
    if (state < kExStAdpcmPlaying)
        return -1;                        // slti 16 ; beq
    return Sg2StAdpcmStop(w->voiceMask);  // j 0x4002C210
}

// Exact port of Sg2ExStAdpcmStopMode (PREVIEW KERNEL 0x4001ECA8)
// UPGRADED: mods -- Sg2ExStAdpcmStopMode is hookable
// THREE instructions:
inline void Sg2ExStAdpcmStopMode(int32_t mode) {
    AOM_MOD_HOOK(Sg2ExStAdpcmStopMode, mode);
    sg2ExStAdpcmStopMode() = mode;
}

// Exact port of Sg2ExStAdpcmTransferData (PREVIEW KERNEL 0x4001FF08)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExStAdpcmTransferData is hookable
// ADPCM stream buffer manager: polls IOP read address, copies new data chunks,
// handles buffer wraparound. Second callee of Sg2ExStAdpcmTickProc.
inline void Sg2ExStAdpcmTransferData(Sg2ExStAdpcmWork* streamObj) {
    AOM_MOD_HOOK(Sg2ExStAdpcmTransferData, streamObj);
    Sg2ExStAdpcmWork* const w = streamObj;
    uint32_t s0 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(streamObj));
    uint32_t chunkBytes, overflowBytes, newReadPos, oldReadPos, v0, v1, a0, a1, a2, a3;

    // 4001ff28-4001ff2c: Check obj[0] == 16
    v0 = static_cast<uint32_t>(w->state);
    if (v0 != kExStAdpcmPlaying) {
        return;  // bnel taken, delay slot nullified, jump to 0x40020014
    }

    // 4001ff34-4001ff38: Call Sg2ExStAdpcmIopReadAdr(streamObj, 0)
    a0 = s0;
    a1 = 0;  // delay slot
    v0 = static_cast<uint32_t>(::kernel::Sg2ExStAdpcmIopReadAdr(static_cast<int32_t>(a0), static_cast<int32_t>(a1)));

    // 4001ff3c-4001ff40
    oldReadPos = static_cast<uint32_t>(w->iopReadPos);
    newReadPos = v0;

    // 4001ff44-4001ff48: no new data
    if (newReadPos == oldReadPos) {
        return;  // jump to 0x40020014
    }
    v0 = (static_cast<int32_t>(oldReadPos) < static_cast<int32_t>(newReadPos)) ? 1 : 0;  // delay slot: slt

    // 4001ff4c-4001ff58: Calculate available data
    if (v0 != 0) {
        // straightforward delta
        chunkBytes = newReadPos - oldReadPos;  // delay slot of bne
    } else {
        // wraparound case
        v0 = static_cast<uint32_t>(w->buffer[1]);
        chunkBytes = v0 - oldReadPos;
    }

    // 4001ff5c-4001ff74: Calculate buffer space and clamp the chunk
    a0 = static_cast<uint32_t>(w->transferPos);  // write position
    v0 = static_cast<uint32_t>(w->endPos);       // buffer end
    v1 = a0 + chunkBytes;
    overflowBytes = v1 - v0;  // overflow amount
    v0 = v0 - a0;             // space available
    v1 = (static_cast<int32_t>(overflowBytes) < 0) ? 1 : 0;
    if (v1 == 0) {        // movz: move if v1 == 0
        chunkBytes = v0;  // clamp to available space
    }

    // 4001ff78-4001ff90: Copy the first chunk
    if (static_cast<int32_t>(chunkBytes) > 0) {
        a0 = s0;  // delay slot
        a2 = static_cast<uint32_t>(w->buffer[0]);
        a1 = kExStCmdTransfer;
        a3 = chunkBytes;
        a2 = a2 + oldReadPos;  // delay slot of jal
        ::kernel::Sg2ExStAdpcmPushCommand(w, static_cast<int32_t>(a1), static_cast<int32_t>(a2),
                                          static_cast<int32_t>(a3));
    }

    // 4001ff94 bltzl s2: its delay slot 4001ff98 `lw v0,724(s0)` runs only when TAKEN, and
    // L_update compares that v0 against newReadPos.
    if (static_cast<int32_t>(overflowBytes) < 0) {
        v0 = static_cast<uint32_t>(w->iopReadPos);
    } else {
        // 4001ff9c-4001ffa4: Check obj[52]
        v0 = static_cast<uint32_t>(w->header.loop);
        if (v0 != 0) {
            v1 = kExStAdpcmLoopWrap;  // delay slot

            // 4001ffa8-4001ffb4: Check obj[8] & 1
            v0 = static_cast<uint32_t>(w->flags);
            v0 = v0 & kExStNoSeek;
            w->state = static_cast<int32_t>(v1);  // delay slot: set state to 32
            if (v0 == 0) {
                // 4001ffb8-4001ffc8: Second copy (mode 2)
                a2 = static_cast<uint32_t>(w->loopStartPos);
                a0 = s0;
                a1 = kExStCmdSeek;
                a3 = 0;  // delay slot
                ::kernel::Sg2ExStAdpcmPushCommand(w, static_cast<int32_t>(a1), static_cast<int32_t>(a2),
                                                  static_cast<int32_t>(a3));
            }
            // 4001ffcc-4001ffe8: Third copy (wraparound data)
            a2 = static_cast<uint32_t>(w->buffer[0]);
            a3 = overflowBytes;
            v0 = static_cast<uint32_t>(w->iopReadPos);
            a0 = s0;
            a1 = kExStCmdTransfer;
            a2 = a2 + v0;
            a2 = a2 + chunkBytes;  // delay slot
            ::kernel::Sg2ExStAdpcmPushCommand(w, static_cast<int32_t>(a1), static_cast<int32_t>(a2),
                                              static_cast<int32_t>(a3));

            // 4001ffec-4001fff0: Unconditional jump to update
            v0 = static_cast<uint32_t>(w->iopReadPos);  // delay slot

        } else {
            // 4001fff8-40020000: Set state to 64
            v0 = kExStAdpcmEnded;
            w->state = static_cast<int32_t>(v0);
            v0 = static_cast<uint32_t>(w->iopReadPos);
        }
    }
    // 40020004-40020010
    v1 = 0;
    v0 = (static_cast<int32_t>(v0) < static_cast<int32_t>(newReadPos)) ? 1 : 0;  // slt
    if (v0 != 0) {                                                               // movn: move if v0 != 0
        v1 = newReadPos;
    }
    w->iopReadPos = static_cast<int32_t>(v1);

    // Epilogue at 40020014-4002002c
    return;
}

inline void Sg2ExStAdpcmDrainCommands(Sg2ExStAdpcmWork* obj);

// Exact port of Sg2ExStAdpcmTickProc (PREVIEW KERNEL 0x40020198):
// UPGRADED: mods -- Sg2ExStAdpcmTickProc is hookable
inline void Sg2ExStAdpcmTickProc(Sg2ExStAdpcmWork* obj) {
    AOM_MOD_HOOK(Sg2ExStAdpcmTickProc, obj);
    // 0x400201B0 -- the first jal's delay slot, so this read happens BEFORE the call.
    const int32_t before = obj->commandWrite;

    // 0x400201AC -- a0 is still the incoming argument here (0x400201A0 only wrote s0), so the
    // argument is FORWARDED rather than re-set; a "no register written before the jal" reading
    // would wrongly conclude this call takes nothing.
    Sg2ExStAdpcmDrainCommands(obj);

    // 0x400201B4, with `daddu a0,s0,zero` in its delay slot.
    Sg2ExStAdpcmTransferData(obj);

    // 0x400201BC/0x400201C0 -- `lw v0,556(s0)` then `beq v0,s1,0x400201E0`: unchanged takes the
    // plain epilogue. Changed falls through to the tail call at 0x400201D4 (`j 0x4001FD40`),
    // whose argument a0 = s0 is set in the BRANCH's delay slot at 0x400201C4.
    if (obj->commandWrite != before) {
        Sg2ExStAdpcmDrainCommands(obj);
    }
}

// Exact port of Sg2ExStAdpcmTrkDspSw (PREVIEW KERNEL 0x4001F6C8)
// 64 instructions
// UPGRADED: mods -- Sg2ExStAdpcmTrkDspSw is hookable
inline int32_t Sg2ExStAdpcmTrkDspSw(int32_t work, int32_t trk, int32_t sw) {
    AOM_MOD_HOOK(Sg2ExStAdpcmTrkDspSw, work, trk, sw);
    const Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<const Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    if (w->state < kExStAdpcmPlaying)
        return -1;
    const uint64_t mask = w->voiceMask;
    if (sw == -1) {
        sw = w->header.trkDspSw[trk];
    }
    for (int32_t bit = 0; bit < 48; ++bit) {  // sltiu v0,t0,48 ; bne
        if ((mask & (1ull << (bit & 63))) == 0)
            continue;  // dsllv ; and ; beql
        if (--trk >= 0)
            continue;  // addiu a1,a1,-1 ; bgezl
        // Found the (trk+1)-th set voice.  Banks split at 24: core 0 shifts by `bit`, core 1
        // by `bit - 24`.  `sllv` here is the 32-bit form.
        const int32_t core = (bit < 24) ? 0 : 1;
        const int32_t shift = (bit < 24) ? bit : (bit - 24);
        if (sw == 0) {
            Sg2SlotSetReverbOffBit(core, 1 << (shift & 31));
            return 0;
        }
        if (sw == 1) {  // beq a2,t1(=1)
            // 4001f78c/9c shift a2 rather than the literal 1, and a2 is 1 on this arm.
            Sg2SlotSetReverbOnBit(core, sw << (shift & 31));  // jal 0x400296b8
            return 0;
        }
        return 0;  // daddu v0,zero,zero (delay)
    }
    return -1;  // addiu v0,zero,-1 (delay)
}

// Exact port of Sg2ExStAdpcmApplyTrackVolume (PREVIEW KERNEL 0x4001F340)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ExStAdpcmApplyTrackVolume is hookable
inline int32_t Sg2ExStAdpcmApplyTrackVolume(int32_t work, int32_t voiceBit, int32_t trk) {
    AOM_MOD_HOOK(Sg2ExStAdpcmApplyTrackVolume, work, voiceBit, trk);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    const int32_t volL = w->trkVolume[trk * 2];
    const int32_t volR = w->trkVolume[trk * 2 + 1];
    const int32_t divL = w->header.trkBaseVolL[trk];
    const int32_t divR = w->header.trkBaseVolR[trk];
    const int32_t mode = sg2ExStAdpcmOutputMode();
    int32_t left = (divL * volL) / 100;   // mult ; div  ; mflo
    int32_t right = (divR * volR) / 100;  // mult ; div1 ; mflo1
    if (!(left < 16384))
        left = 16383;  // slti ; movz
    if (!(right < 16384))
        right = 16383;             // slti ; movz
    if (mode == 0 || mode == 2) {  // beq a2,zero / bne v1,v0(=2)
        if (right < left)
            right = left;
        else
            left = right;                      // slt ; beql -- both = max
        if ((mode & 2) != 0 &&                 // andi 2 ; beq
            w->header.format == 0x00020000) {  // lw v1,44(t3) ; bne
            left = static_cast<int32_t>(left + static_cast<int32_t>(static_cast<uint32_t>(left) >> 31)) >> 1;
            right = static_cast<int32_t>(right + static_cast<int32_t>(static_cast<uint32_t>(right) >> 31)) >> 1;
        }
    }
    return Sg2StAdpcmSetVolume(1ull << (voiceBit & 63), left, right);  // dsllv ; j 0x4002C0E0
}

// Exact port of Sg2ExStAdpcmTrkVolumeDirect (PREVIEW KERNEL 0x4001F500)
// seventy-two instructions
// UPGRADED: mods -- Sg2ExStAdpcmTrkVolumeDirect is hookable
inline int32_t Sg2ExStAdpcmTrkVolumeDirect(int32_t work, int32_t trk, int32_t volL, int32_t volR) {
    AOM_MOD_HOOK(Sg2ExStAdpcmTrkVolumeDirect, work, trk, volL, volR);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    const float kScale = 8191.0f;                                     // 0x45FFF800
    const float kFull = 127.0f;                                       // 0x42FE0000
    const float dL = static_cast<float>(w->header.trkBaseVolL[trk]);  // lwc1 48(v0) ; cvt.s.w
    w->trkVolume[trk * 2] = ::vu0::ps2_cvt_w_s(::vu0::ps2_div((::vu0::ps2_div(kScale, dL)) * static_cast<float>(volL),
                                                              kFull));  // div.s ; mul.s ; div.s ; cvt.w.s
    const float dR = static_cast<float>(w->header.trkBaseVolR[trk]);    // lwc1 80(a0) ; cvt.s.w
    w->trkVolume[trk * 2 + 1] =
        ::vu0::ps2_cvt_w_s(::vu0::ps2_div((::vu0::ps2_div(kScale, dR)) * static_cast<float>(volR), kFull));
    if (w->state < kExStAdpcmPlaying)
        return -1;                            // slti 16 ; beql
    const uint64_t mask = w->voiceMask;       // ld a3,160(t2)
    int32_t n = trk;                          // t1, counted down
    for (int32_t bit = 0; bit < 48; ++bit) {  // sltiu v1,a0,48 ; bne
        if ((mask & (1ull << (bit & 63))) == 0)
            continue;                                      // dsllv ; and ; beq
        if (--n < 0) {                                     // addiu t1,-1 ; bltz
            Sg2ExStAdpcmApplyTrackVolume(work, bit, trk);  // jal 0x4001F340
            return 0;                                      // daddu v0,zero,zero (delay)
        }
    }
    return -1;  // addiu v0,zero,-1 (delay)
}

// Exact port of Sg2ExStAdpcmTrkVolumePercent (PREVIEW KERNEL 0x4001F628)
// sixty-eight instructions
// UPGRADED: mods -- Sg2ExStAdpcmTrkVolumePercent is hookable
inline int32_t Sg2ExStAdpcmTrkVolumePercent(int32_t work, int32_t trk, int32_t volL, int32_t volR) {
    AOM_MOD_HOOK(Sg2ExStAdpcmTrkVolumePercent, work, trk, volL, volR);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    w->trkVolume[trk * 2] = volL;      // sw a2,576(v0)
    w->trkVolume[trk * 2 + 1] = volR;  // sw a3,580(a0)
    if (w->state < kExStAdpcmPlaying)
        return -1;                            // slti 16 ; beql
    const uint64_t mask = w->voiceMask;       // ld t1,160(t0)
    int32_t n = trk;                          // a1, counted down
    for (int32_t bit = 0; bit < 48; ++bit) {  // sltiu v1,a0,48 ; bne
        if ((mask & (1ull << (bit & 63))) == 0)
            continue;                                      // dsllv ; and ; beq
        if (--n < 0) {                                     // addiu a1,-1 ; bltzl
            Sg2ExStAdpcmApplyTrackVolume(work, bit, trk);  // jal 0x4001F340
            return 0;                                      // daddu v0,zero,zero (delay)
        }
    }
    return -1;  // addiu v0,zero,-1 (delay)
}

// Exact port of Sg2ExStAdpcmVolumePercent (PREVIEW KERNEL 0x4001F448)
// forty-six instructions
// UPGRADED: mods -- Sg2ExStAdpcmVolumePercent is hookable
inline int32_t Sg2ExStAdpcmVolumePercent(int32_t work, int32_t pct) {
    AOM_MOD_HOOK(Sg2ExStAdpcmVolumePercent, work, pct);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    for (int32_t i = 0; i < 16; ++i) {  // eight passes, two words each
        w->trkVolume[i] = pct;
    }
    if (w->state < kExStAdpcmPlaying)
        return -1;                            // slti 16 ; bne
    int32_t status = -1;                      // a0
    int32_t ordinal = 0;                      // s2
    for (int32_t bit = 0; bit < 48; ++bit) {  // sltiu v0,s0,48 ; bne
        const uint64_t mask = w->voiceMask;   // ld v0,160(s1)
        if ((mask & (1ull << (bit & 63))) == 0)
            continue;                                      // dsllv ; and ; beq
        Sg2ExStAdpcmApplyTrackVolume(work, bit, ordinal);  // jal 0x4001F340
        ++ordinal;                                         // addiu s2,s2,1
        status = 0;                                        // daddu a0,zero,zero
    }
    return status;  // daddu v0,a0,zero
}

// Exact port of Sg2ExStAdpcmWorkClear (PREVIEW KERNEL 0x4001EE18)
// UPGRADED: mods -- Sg2ExStAdpcmWorkClear is hookable
// It really does clear a work
inline void Sg2ExStAdpcmWorkClear(int32_t work, int32_t value) {
    AOM_MOD_HOOK(Sg2ExStAdpcmWorkClear, work, value);
    Sg2ExStAdpcmWork* const w = ps2mem::ps2ptr<Sg2ExStAdpcmWork>(static_cast<uint32_t>(work));
    std::memset(w, 0, 736);       // jal memset (a1=0, a2=736)
    w->state = kExStAdpcmClosed;  // sw zero,0(s0)
    w->initFlags = value;         // sw s1,12(s0)
    w->flags = value;             // sw s1,8(s0)
}

// Exact port of Sg2StAdpcmClose (PREVIEW KERNEL 0x4002C0B0)
// eleven instructions
// UPGRADED: mods -- Sg2StAdpcmClose is hookable
inline int32_t Sg2StAdpcmClose(int32_t voice) {
    AOM_MOD_HOOK(Sg2StAdpcmClose, voice);
    Sg2RemoteSend(25, voice, 0, 0);  // jal 0x40024420, a0 = 25
    return 0;                        // daddu v0,zero,zero
}

// Exact port of Sg2StAdpcmInit (PREVIEW KERNEL 0x4002C278)
// eleven instructions
// UPGRADED: mods -- Sg2StAdpcmInit is hookable
inline int32_t Sg2StAdpcmInit() {
    AOM_MOD_HOOK(Sg2StAdpcmInit);
    Sg2RemoteSend(22, 0, 0, 0);  // jal 0x40024420
    return 0;                    // daddu v0,zero,zero
}

// Exact port of Sg2StAdpcmIopReadAdr (PREVIEW KERNEL 0x4002C260)
// UPGRADED: mods -- Sg2StAdpcmIopReadAdr is hookable
// A pure TAIL-CALL THUNK with no
inline int32_t Sg2StAdpcmIopReadAdr(int32_t id) {
    AOM_MOD_HOOK(Sg2StAdpcmIopReadAdr, id);
    return Sg2RemoteGetAdpStmAdr(id);  // j 0x40024580
}

// Exact port of Sg2StAdpcmOpen (PREVIEW KERNEL 0x4002C028)
// 33 instructions
// UPGRADED: mods -- Sg2StAdpcmOpen is hookable
inline int32_t Sg2StAdpcmOpen(int32_t cfg) {
    AOM_MOD_HOOK(Sg2StAdpcmOpen, cfg);
    const Sg2StAdpcmOpenArgs* const c = ::kernel::ps2mem::ps2ptr<const Sg2StAdpcmOpenArgs>(static_cast<uint32_t>(cfg));
    const uint32_t f00 = *reinterpret_cast<const uint8_t*>(&c->voice);
    const uint32_t f04 = static_cast<uint32_t>(c->format);
    const uint32_t f08 = static_cast<uint32_t>(c->bufAddr);
    const uint32_t f12 = static_cast<uint32_t>(c->bufSize);
    const uint32_t f16 = static_cast<uint32_t>(c->chAddr);
    const uint32_t f20 = static_cast<uint32_t>(c->chSize);
    const uint32_t p1 = (f00 << 24)
                        | (f04 & 0x00FF0000u)
                        | (f20 & 0x0000FF00u)
                        | ((f16 & 0x00FF0000u) >> 16);
    const uint32_t p2 = (f16 << 16) | ((f12 >> 8) & 0x0000FFFFu);
    const uint32_t p3 = (f12 << 24) | (f08 & 0x00FFFFFFu);
    Sg2RemoteSend(24, static_cast<int32_t>(p1), static_cast<int32_t>(p2),
                  static_cast<int32_t>(p3));  // jal 0x40024420
    return 0;                                 // daddu v0,zero,zero
}

// Exact port of Sg2StAdpcmPlay (PREVIEW KERNEL 0x4002C1C0)
// nineteen instructions
// UPGRADED: mods -- Sg2StAdpcmPlay is hookable
inline int32_t Sg2StAdpcmPlay(uint64_t voiceMask) {
    AOM_MOD_HOOK(Sg2StAdpcmPlay, voiceMask);
    if (voiceMask != 0) {  // beq a1,zero
        Sg2RemoteSend(28,
                      static_cast<int32_t>(voiceMask & 0x00FFFFFFull),          // and a1,a1,a2
                      static_cast<int32_t>((voiceMask >> 24) & 0x00FFFFFFull),  // dsrl 24 ; and
                      0);                                                       // a3 = 0
    }
    return 0;  // daddu v0,zero,zero
}

// Exact port of Sg2StAdpcmQuit (PREVIEW KERNEL 0x4002C2A8)
// eleven instructions
// UPGRADED: mods -- Sg2StAdpcmQuit is hookable
inline int32_t Sg2StAdpcmQuit() {
    AOM_MOD_HOOK(Sg2StAdpcmQuit);
    Sg2RemoteSend(23, 0, 0, 0);  // jal 0x40024420, a0 = 23
    return 0;                    // daddu v0,zero,zero
}

// Exact port of Sg2StAdpcmSetPitch (PREVIEW KERNEL 0x4002C158)
// twenty-six instructions
// UPGRADED: mods -- Sg2StAdpcmSetPitch is hookable
inline int32_t Sg2StAdpcmSetPitch(uint64_t voiceMask, int32_t pitch) {
    AOM_MOD_HOOK(Sg2StAdpcmSetPitch, voiceMask, pitch);
    if (0x0002EE00ull < static_cast<uint64_t>(static_cast<int64_t>(pitch))) {
        return -1;  // sltu v0,v0,a3 ; bne
    }
    if (voiceMask == 0)
        return -1;  // beq a0,zero
    Sg2RemoteSend(27,
                  static_cast<int32_t>(voiceMask & 0x00FFFFFFull),          // and a1,a0,a1
                  static_cast<int32_t>((voiceMask >> 24) & 0x00FFFFFFull),  // dsrl 24 ; and
                  pitch);                                                   // a3 untouched
    return 0;                                                               // daddu v0,zero,zero
}

// Exact port of Sg2StAdpcmSetVolume (PREVIEW KERNEL 0x4002C0E0)
// thirty instructions
// UPGRADED: mods -- Sg2StAdpcmSetVolume is hookable
inline int32_t Sg2StAdpcmSetVolume(uint64_t voiceMask, int32_t volL, int32_t volR) {
    AOM_MOD_HOOK(Sg2StAdpcmSetVolume, voiceMask, volL, volR);
    if (!(static_cast<uint64_t>(static_cast<int64_t>(volL)) < 16384ull)) {
        return -1;  // sltiu v0,a3,16384
    }
    if (volR < 0)
        return -1;  // bltz v1
    if (!(volR < 16384))
        return -1;  // slti ; beql
    if (voiceMask == 0)
        return -1;  // beq a0,zero
    Sg2RemoteSend(
        26,
        static_cast<int32_t>(voiceMask & 0x00FFFFFFull),                                           // and a1,a0,a1
        static_cast<int32_t>((voiceMask >> 24) & 0x00FFFFFFull),                                   // dsrl 24 ; and
        static_cast<int32_t>((static_cast<uint32_t>(volL) << 16) | static_cast<uint32_t>(volR)));  // sll 16 ; or
    return 0;                                                                                      // daddu v0,zero,zero
}

// Exact port of Sg2StAdpcmStop (PREVIEW KERNEL 0x4002C210)
// nineteen instructions
// UPGRADED: mods -- Sg2StAdpcmStop is hookable
inline int32_t Sg2StAdpcmStop(uint64_t voiceMask) {
    AOM_MOD_HOOK(Sg2StAdpcmStop, voiceMask);
    if (voiceMask != 0) {  // beq a1,zero
        Sg2RemoteSend(29, static_cast<int32_t>(voiceMask & 0x00FFFFFFull),
                      static_cast<int32_t>((voiceMask >> 24) & 0x00FFFFFFull), 0);
    }
    return 0;  // daddu v0,zero,zero
}

// Exact port of Sg2StPcmInit (PREVIEW KERNEL 0x4002F170)
// eleven instructions
// UPGRADED: mods -- Sg2StPcmInit is hookable
inline int32_t Sg2StPcmInit() {
    AOM_MOD_HOOK(Sg2StPcmInit);
    Sg2RemoteSend(30, 0, 0, 0);  // jal 0x40024420
    return 0;                    // daddu v0,zero,zero
}

// Exact port of Sg2StPcmIopTransOffset (PREVIEW KERNEL 0x4002F158)
// UPGRADED: mods -- Sg2StPcmIopTransOffset is hookable
// The same tail-call-thunk shape
inline int32_t Sg2StPcmIopTransOffset() {
    AOM_MOD_HOOK(Sg2StPcmIopTransOffset);
    return Sg2RemoteGetPcmStmTransOffset();  // j 0x40024598
}

// Exact port of Sg2StPcmQuit (PREVIEW KERNEL 0x4002F1A0):
// UPGRADED: mods -- Sg2StPcmQuit is hookable
inline void Sg2StPcmQuit() {
    AOM_MOD_HOOK(Sg2StPcmQuit);
    Sg2RemoteSend(31, 0, 0, 0);  // jal 0x40024420, a0=31 set before the delay slot
}

// Exact port of Sg2StPcmSetEffect (PREVIEW KERNEL 0x4002F128) -- twelve instructions, no invented
// UPGRADED: mods -- Sg2StPcmSetEffect is hookable
inline int32_t Sg2StPcmSetEffect(int32_t enable) {
    AOM_MOD_HOOK(Sg2StPcmSetEffect, enable);
    Sg2RemoteSend(35, enable, 0, 0);  // jal 0x40024420, a0=35 in the delay slot
    return 0;                         // daddu v0,zero,zero
}

// Exact port of Sg2StPcmSetVolume (PREVIEW KERNEL 0x4002F0F8) -- twelve instructions (extent =
// UPGRADED: mods -- Sg2StPcmSetVolume is hookable
inline int32_t Sg2StPcmSetVolume(int32_t vol, int32_t p2) {
    AOM_MOD_HOOK(Sg2StPcmSetVolume, vol, p2);
    Sg2RemoteSend(34, vol, p2, 0);  // jal 0x40024420, a0=34 set before the delay slot
    return 0;                       // daddu v0,zero,zero
}

// Exact port of Sg2StPcmStart (RETAIL KERNEL 0x400307E8)
// UPGRADED: mods -- Sg2StPcmStart is hookable
inline int32_t Sg2StPcmStart(int32_t arg0, int32_t arg1) {
    AOM_MOD_HOOK(Sg2StPcmStart, arg0, arg1);
    Sg2RemoteSend(32, arg0, arg1, 0);
    return 0;
}

// Exact port of Sg2StPcmStop (PREVIEW KERNEL 0x4002F0C8) -- eleven instructions, extent
// UPGRADED: mods -- Sg2StPcmStop is hookable
inline int32_t Sg2StPcmStop() {
    AOM_MOD_HOOK(Sg2StPcmStop);
    Sg2RemoteSend(33, 0, 0, 0);  // 4002f0dc
    return 0;                    // 4002f0e4 daddu v0,zero,zero
}

}  // namespace kernel
