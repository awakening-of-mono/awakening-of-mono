#pragma once
#include "../kernel_decls.h"
#include "sg2_mod_struct.h"
#include "sg2_sep_struct.h"
#include "sg2_smfp_struct.h"
#include "snd_sep_player_struct.h"
#include "others_voices_backend.h"
#include <cstring>  // memcpy - Sg2ModMidiout ring append

extern "C" void aomcc_adpcmTickProc(std::uint32_t ps2CodeWord);
// PCM-tick seam, the same shape for the 0x400BE38C cell.
extern "C" void aomcc_pcmTickProc(std::uint32_t ps2CodeWord);
// SE record code-word seams, the same shape: sndSepReq's t0 init word, and the +0x34 handler,
// +0x38 tick and +0x40 delete words sndSepTickProc `jalr`s, each with a0 = the record.
extern "C" void aomcc_sndSep_execInit(std::uint32_t ps2CodeWord, std::uint8_t* rec);
extern "C" std::int32_t aomcc_sndSep_execHandler(std::uint32_t ps2CodeWord, std::uint8_t* rec);
extern "C" std::int32_t aomcc_sndSep_execTick(std::uint32_t ps2CodeWord, std::uint8_t* rec);
extern "C" void aomcc_sndSep_execDelete(std::uint32_t ps2CodeWord, std::uint8_t* rec);

namespace kernel {
inline constexpr std::uint32_t kSg2ModRecStride = 2480u;

enum Sg2SplitFlags : std::int32_t {
    kSg2SplitLoop = 0x1,            // guess
    kSg2SplitNoise = 0x2,           // guess
    kSg2SplitProgBendRange = 0x10,  // guess
    kSg2SplitVibrato = 0x20,        // guess
    kSg2SplitProgLfoKey = 0x40,     // guess
    kSg2SplitReverb = 0x80,         // guess
};

// Exact port of Sg2ModCheckSndOn (PREVIEW KERNEL 0x40021048)
// UPGRADED: mods -- Sg2ModCheckSndOn is hookable
// FOURTEEN instructions
inline int32_t Sg2ModCheckSndOn(int32_t id) {
    AOM_MOD_HOOK(Sg2ModCheckSndOn, id);
    if (id < 0)
        return 0;                                         // bltz a0
    const std::int32_t v = sg2ModRecBase()[id].vab;       // lw v0,-26088(v0)
    return static_cast<std::uint32_t>(~v) != 0u ? 1 : 0;  // nor / sltu
}

// Exact port of Sg2ModClose (PREVIEW KERNEL 0x40021080)
// UPGRADED: mods -- Sg2ModClose is hookable
// TWELVE instructions
inline int32_t Sg2ModClose(int32_t id) {
    AOM_MOD_HOOK(Sg2ModClose, id);
    if (id >= 0) {  // bltz a0
        sg2ModRecBase()[id].closePending = 1;
    }
    return 0;  // daddu v0,zero,zero
}

// Exact port of Sg2ModGetParam (PREVIEW KERNEL 0x40021AF8)
// UPGRADED: mods -- Sg2ModGetParam is hookable
// Pure address arithmetic over a sect-11
inline int32_t Sg2ModGetParam(int32_t id, int32_t param, int32_t* out1, int32_t* out2) {
    AOM_MOD_HOOK(Sg2ModGetParam, id, param, out1, out2);
    const Sg2Mod* const rec = &sg2ModRecBase()[id];  // sect11 +0x89A18
    if (param == kSg2ModParamMasterVol) {
        *out1 = rec->masVolL;
        *out2 = rec->masVolR;
    } else if (param == kSg2ModParamMasterPan) {
        *out1 = rec->masPan;
    } else if (param == kSg2ModParamNoteShift) {  // 40021b30 beql a1,8 (LIKELY)
        *out1 = rec->noteShift;
    }
    return 0;
}

// Exact port of Sg2ModInitBgmRec (PREVIEW KERNEL 0x400201F8)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ModInitBgmRec is hookable
inline void Sg2ModInitBgmRec(std::int32_t id) {
    AOM_MOD_HOOK(Sg2ModInitBgmRec, id);
    Sg2Mod* const rec = &sg2ModRecBase()[id];
    rec->midiBuf[0] = static_cast<std::uint8_t>(0x80);
    rec->mode = kBgmPlayModule;
    rec->masVolR = 127;
    rec->masTune = 4096;
    rec->muteMode = 0;                                  // 40020258
    rec->eventLen = 1;                                  // 40020260 sw a3,684(v0)
    rec->masVolL = 127;                                 // 40020268
    rec->fadeActive = 0;
    rec->fadeStepL = 0;
    rec->fadeStepR = 0;
    rec->fadeTargetL = 0;
    rec->fadeTargetR = 0;  // 4002026c..4002027c
    rec->noteShift = 0;
    rec->unused_60 = 0;
    rec->closePending = 0;                      // 40020280..40020288
    rec->masPan = 64;                           // 4002028c sw a1,60(v0) ; a1 = 64
    rec->vab = -1;                              // 40020294 sw a2,0(v0)  ; a2 = -1 FREE
    for (std::int32_t ch = 0; ch < 16; ++ch) {  // 400202ac slti a0,t2,16
        Sg2ModMidiCh* const c = &rec->midiCh[ch];
        const bool drum = ch == 9;     // xor t2,9 / movz v1,a1
        c->modId = id;                 // 400202b4 sw t3,0(t1)
        c->bankSelect = 0;             // 400202bc
        c->applyNoteShift = 1 - drum;  // 400202c0 sw v0,44(t1) ; v0 = a1 - v1
        c->program = 255;              // 400202c4 sw t8,8(t1)
        c->pan = 64;                   // 400202c8 sw t5,12(t1)
        c->mute = 0;                   // 400202cc
        c->volume = 127;
        c->expression = 127;  // 400202d0 / 400202d4 sw t4
        c->reverbDepth = 0;   // 400202d8 sw zero,36(t1)
        c->damper = 0;        // 400202dc
        c->bendValue = 64;    // 400202e0 sw t5,52(t1)
        c->nrpnMsb = 0;
        c->nrpnLsb = 0;
        c->dataEntryMsb = 0;
        c->unused_67 = 0;       // 400202e4..400202f0 sb
        c->directPitch = 4096;  // 400202f4 sw t7,72(t1)
        c->progChunk = 0;
        c->splitChunk = 0;  // 400202f8 / 400202fc
        c->adsrAttack = 0;
        c->adsrDecay = 0;
        c->adsrSustainRate = 0;
        c->adsrRelease = 0;  // 40020300..4002030c sh
        c->lfoPitchSpeed = 0;
        c->lfoPitchDepth = 0;
        c->lfoVolSpeed = 0;
        c->lfoVolDepth = 0;  // 40020310..4002031c
        c->portamento = 0;
        c->portamentoTime = 0.0f;  // 40020320 / 40020324 sw zero
        c->volPhaseR = 1;
        c->volPhaseL = 1;  // 40020328 / 4002032c sh a2 ; a2 = 1
        c->isDrum = drum;  // 40020330 sw v1,40(t1)
    }
}

// Exact port of Sg2ModInitSeRec (PREVIEW KERNEL 0x40020348)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2ModInitSeRec is hookable
inline void Sg2ModInitSeRec(std::int32_t id) {
    AOM_MOD_HOOK(Sg2ModInitSeRec, id);
    Sg2Mod* const rec = &sg2ModRecBase()[id];
    rec->masVolR = 127;   // 40020388 sw t1,56(v0)
    rec->masTune = 4096;  // 40020390 sw t0,68(v0)
    rec->muteMode = 0;    // 40020398
    rec->masVolL = 127;   // 400203a0
    rec->fadeActive = 0;
    rec->fadeStepL = 0;
    rec->fadeStepR = 0;
    rec->fadeTargetL = 0;
    rec->fadeTargetR = 0;  // 400203a4..400203b4
    rec->noteShift = 0;
    rec->unused_60 = 0;
    rec->closePending = 0;                              // 400203b8..400203c0
    rec->eventLen = 1;
    rec->midiBuf[0] = static_cast<std::uint8_t>(0x80);
    rec->mode = kSePlayModule;
    rec->masPan = 64;
    rec->vab = -1;
    for (std::int32_t ch = 0; ch < 16; ++ch) {
        Sg2ModMidiCh* const c = &rec->midiCh[ch];
        c->modId = id;        // 400203f4 sw t2,0(a0)
        c->bankSelect = 0;    // 400203f8
        c->program = 255;     // 400203fc sw t5,8(a0)
        c->pan = 64;          // 40020400 sw a2,12(a0)  ; a2 = 64
        c->mute = 0;          // 40020404
        c->volume = 100;      // 40020408 sw t4,20(a0)  ; t4 = 100
        c->expression = 127;  // 4002040c sw t3,32(a0)
        c->reverbDepth = 0;   // 40020410
        c->damper = 0;        // 40020414
        c->bendValue = 64;    // 40020418 sw a2,52(a0)
        c->nrpnMsb = 0;
        c->nrpnLsb = 0;
        c->dataEntryMsb = 0;
        c->unused_67 = 0;       // 4002041c..40020428 sb
        c->directPitch = 4096;  // 4002042c sw a3,72(a0)  ; a3 = 4096
        c->progChunk = 0;
        c->splitChunk = 0;  // 40020430 / 40020434
        c->adsrAttack = 0;
        c->adsrDecay = 0;
        c->adsrSustainRate = 0;
        c->adsrRelease = 0;  // 40020438..40020444 sh
        c->portamento = 0;
        c->portamentoTime = 0.0f;  // 40020448 / 4002044c sw zero
        c->lfoPitchSpeed = 0;
        c->lfoPitchDepth = 0;
        c->lfoVolSpeed = 0;
        c->lfoVolDepth = 0;  // 40020450..4002045c
        c->volPhaseR = 1;
        c->volPhaseL = 1;  // 40020460 / 40020464 sh a1 ; a1 = 1
    }
}

// Exact port of Sg2ModInit (PREVIEW KERNEL 0x40021BD8)
// UPGRADED: mods -- Sg2ModInit is hookable
// THIRTY-ONE instructions
inline int32_t Sg2ModInit() {
    AOM_MOD_HOOK(Sg2ModInit);
    Sg2Mod* rec = sg2ModRecBase();
    for (std::int32_t i = 0; i < 32; ++i) {     // slti v0,s0,32
        std::memset(rec, 0, kSg2ModRecStride);  // jal memset
        Sg2ModInitBgmRec(i);                    // jal 0x400201F8
        ++rec;                                  // addiu s1,s1,2480
    }
    sg2ModOpenCursor() = 1;  // sw v0,-12264(v1)
    Sg2CtrlEntryTickProcById(2,
                             ::kernel::name_registry::handleOf(
                                 ::kernel::name_registry::fn::kernel::Sg2ModTickProc));  // Sg2ModTickProc, 40021c20/28
    return 0;                                                                            // daddu v0,zero,zero
}

// Exact port of Sg2ModMidiout (PREVIEW KERNEL 0x40020800). Ring append; derivation above.
// UPGRADED: mods -- Sg2ModMidiout is hookable
inline void Sg2ModMidiout(int32_t id, int32_t len, const void* src) {
    AOM_MOD_HOOK(Sg2ModMidiout, id, len, src);
    iosDI();
    Sg2Mod* const rec = &sg2ModRecBase()[id];
    const std::int32_t at = rec->midiBufWr;
    const std::int32_t tail = 512 - at;  // 4002086C subu v0,s1,s2
    if (len <= tail) {                   // 40020870 bltz -> wrap when tail-len < 0
        std::memcpy(rec->midiBuf + at, src, static_cast<std::size_t>(len));
        rec->midiBufWr = (at + len) & 0x1FF;  // 40020888 andi v1,v1,0x01ff
    } else {
        std::memcpy(rec->midiBuf + at, src, static_cast<std::size_t>(tail));
        std::memcpy(rec->midiBuf, static_cast<const std::uint8_t*>(src) + tail, static_cast<std::size_t>(len - tail));
        rec->midiBufWr = len - tail;  // 400208B0 sw s4 -- stored RAW, no mask; the
    }  //   overflow is < 512 by construction
    iosEI();
}

// Exact port of Sg2ModMidiout1 (PREVIEW KERNEL 0x400206D8). Appends ONE byte to the same ring.
// UPGRADED: mods -- Sg2ModMidiout1 is hookable
inline void Sg2ModMidiout1(int32_t id, int32_t byte) {
    AOM_MOD_HOOK(Sg2ModMidiout1, id, byte);
    iosDI();
    Sg2Mod* const rec = &sg2ModRecBase()[id];
    rec->midiBuf[rec->midiBufWr] = static_cast<std::uint8_t>(byte & 0xFF);  // 400206F0 andi s1,a1,0x00ff
    rec->midiBufWr = (rec->midiBufWr + 1) & 0x1FF;                          // 40020728 andi a0,a0,0x01ff
    iosEI();
}

// Exact port of Sg2ModMidiout1Exclusive (PREVIEW KERNEL 0x40020760)
// UPGRADED: mods -- Sg2ModMidiout1Exclusive is hookable
inline void Sg2ModMidiout1Exclusive(int32_t id, const void* src) {
    AOM_MOD_HOOK(Sg2ModMidiout1Exclusive, id, src);
    iosDI();
    Sg2Mod* const rec = &sg2ModRecBase()[id];
    const auto* p = static_cast<const std::uint8_t*>(src);
    for (;;) {
        rec->midiBuf[rec->midiBufWr] = *p;
        rec->midiBufWr = (rec->midiBufWr + 1) & 0x1FF;
        const std::uint8_t b = *p++;
        if (b == 0xF7)
            break;  // 400207CC bne v1,a3
    }
    iosEI();
}

inline int32_t Sg2ModOpenBgm(int32_t vabId, int32_t core) {
    if (vab_check_alive(vabId) == 0)
        return -1;                                   // 40020cdc bne v0,zero / -1 arm
    iosDI();                                         // 40020cd4 jal DIntr
    auto* cursor = &sg2ModOpenCursor();
    const std::int32_t start = *cursor;
    std::int32_t found = -1;
    for (std::int32_t i = 0; i < 32; ++i) {
        const std::int32_t slot = (start + i) % 32;  // sra/sll/subu = C truncating %
        Sg2Mod* const cand = &sg2ModRecBase()[slot];
        if (cand->vab == -1) {
            found = slot;
            *cursor = start + 1;
            cand->slotClass = Sg2SlotGetSlotClassIdx();
            break;
        }
    }
    iosEI();  // 40020d94 jal EIntr
    if (found == -1)
        return found;         // 40020da0 beq s4,v0
    Sg2ModInitBgmRec(found);  // 40020da8 jal 0x400201F8  <-- BGM
    Sg2Mod* const rec = &sg2ModRecBase()[found];
    rec->core = core;              // 40020de0 sw s7,16(v0)
    vab_get_info(vabId,            // 40020de4 jal vab_get_info
                 &rec->vabBdAddr,  //   a1 = rec+12
                 &rec->vabType);   //   a2 = rec+8 (v0 discarded)
    rec->vab = vabId;              // 40020df8 sw s6,0(v0)
    rec->lfoTbl =                  // 40020e18 sw v0,0(s0)
        static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(vab_get_lfotbl_param(vabId, &rec->lfoWaveTable, &rec->lfoTblBase)));
    if (rec->lfoWaveTable < 0) {  // 40020e14 bgez a0
        rec->lfoTblBase =
            static_cast<std::int32_t>(cell::kernel::sg2ModDefaultLfoTable);  // sect-5 PROGBITS default LFO table
    }
    rec->velocityTable =  // 40020e40 sw v0,0(v1)
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(vab_get_veltbl(vabId, &rec->velCount)));
    return found;  // 40020e44 daddu v0,s4
}

// Exact port of Sg2ModOpenSe (PREVIEW KERNEL 0x40020E78)
// UPGRADED: mods -- Sg2ModOpenSe is hookable
// See Sg2ModOpenBgm above: same 116
inline int32_t Sg2ModOpenSe(int32_t vabId, int32_t core) {
    AOM_MOD_HOOK(Sg2ModOpenSe, vabId, core);
    if (vab_check_alive(vabId) == 0)
        return -1;                           // 40020eac bne v0,zero
    iosDI();                                 // 40020ea4 jal DIntr
    auto* cursor = &sg2ModOpenCursor();
    const std::int32_t start = *cursor;
    std::int32_t found = -1;
    for (std::int32_t i = 0; i < 32; ++i) {
        const std::int32_t slot = (start + i) % 32;
        Sg2Mod* const cand = &sg2ModRecBase()[slot];
        if (cand->vab == -1) {
            found = slot;
            *cursor = start + 1;
            cand->slotClass = Sg2SlotGetSlotClassIdx();
            break;
        }
    }
    iosEI();  // 40020f64 jal EIntr
    if (found == -1)
        return found;        // 40020f70 beq s4,v0
    Sg2ModInitSeRec(found);  // 40020f78 jal 0x40020348  <-- SE
    Sg2Mod* const rec = &sg2ModRecBase()[found];
    rec->core = core;                                     // 40020fb0 sw s7,16(v0)
    vab_get_info(vabId, &rec->vabBdAddr, &rec->vabType);  // 40020fb4 jal vab_get_info
    rec->vab = vabId;                                     // 40020fc8 sw s6,0(v0)
    rec->lfoTbl =                                         // 40020fe8 sw v0,0(s0)
        static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(vab_get_lfotbl_param(vabId, &rec->lfoWaveTable, &rec->lfoTblBase)));
    if (rec->lfoWaveTable < 0) {  // 40020fe4 bgez a0
        rec->lfoTblBase = static_cast<std::int32_t>(cell::kernel::sg2ModDefaultLfoTable);
    }
    rec->velocityTable =  // 40021010 sw v0,0(v1)
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(vab_get_veltbl(vabId, &rec->velCount)));
    return found;  // 40021014 daddu v0,s4
}

// Exact port of Sg2ModSetOutputMode (PREVIEW KERNEL 0x40021BC0)
// UPGRADED: mods -- Sg2ModSetOutputMode is hookable
// SIX instructions
// UNRECOVERABLE: whether the C source declared this `void` or `int`.  A tail `j` leaves
//   the callee's v0 in place, so the machine returns Sg2SlotSetOutputMode's previous-mode
//   value either way, and no call site exists to constrain the choice.  CHOSEN int32_t
//   (reproduce-the-machine), matching the callee and the same call this tree already made
//   for setSoundMode / initSound, which end in the identical tail jump.
inline int32_t Sg2ModSetOutputMode(int32_t mode) {
    AOM_MOD_HOOK(Sg2ModSetOutputMode, mode);
    return Sg2SlotSetOutputMode(mode);  // 40021bcc j Sg2SlotSetOutputMode
}

inline int32_t Sg2ModSetParam(int32_t id, int32_t param, int32_t value1, int32_t value2) {
    if (id < 0)
        return 0;  // 400210e4 bltz s1 (past EIntr)
    iosDI();       // 400210ec jal DIntr
    Sg2Mod* const rec = &sg2ModRecBase()[id];
    std::int32_t slots[48];

    switch (param) {
    case kSg2ModParamMasterVol: {  // 40021220
        rec->masVolL = value1;     // 40021250 sw s2,0(v0)
        rec->masVolR = value1;     // 40021258 sw s2,8(a1)
        rec->fadeActive = 0;       // 4002125c sw zero,44(a3)
        const std::int32_t n = Sg2SlotFindSlotClass(slots, rec->slotClass);
        for (std::int32_t i = n - 1; i >= 0; --i)        // walks BACKWARDS
            Sg2SlotSetMasVol(slots[i], value1, value1);  // 4002128c a1 = a2 = s2
        break;
    }
    case kSg2ModParamMasterVolLR: {  // 400212a8 -- lui v0,0x0001
        rec->masVolL = value1;       // 400212d8
        rec->masVolR = value2;       // 400212e0 sw s3 -- the ONLY
        rec->fadeActive = 0;         //   difference from case 1
        const std::int32_t n = Sg2SlotFindSlotClass(slots, rec->slotClass);
        for (std::int32_t i = n - 1; i >= 0; --i)
            Sg2SlotSetMasVol(slots[i], value1, value2);  // 40021314 a1 = s2, a2 = s3
        break;
    }
    case kSg2ModParamSeMasterVol: {  // 40021330
        if (rec->mode != kSePlayModule)
            break;                                                           // 4002135c bne v1,a1(=2) -- the SE
        const std::int32_t n = Sg2SlotFindSlotClass(slots, rec->slotClass);  // record type from
        for (std::int32_t i = n - 1; i >= 0; --i)                            // Sg2ModInitSeRec
            Sg2SlotSetSeMasVol(slots[i], value1);                            // 40021390
        break;
    }
    case kSg2ModParamMasterPan: {  // 400213a8
        rec->masPan = value1;      // 400213cc sw s2,60(v1)
        const std::int32_t n = Sg2SlotFindSlotClass(slots, rec->slotClass);
        for (std::int32_t i = n - 1; i >= 0; --i)
            Sg2SlotSetMasPan(slots[i], value1);  // 400213f8
        break;
    }
    case kSg2ModParamNoteShift:            // 40021410
        if (rec->mode == kBgmPlayModule)   // 40021438 bne v0,a0(=1) -- BGM
            rec->noteShift = value1 - 64;  // 40021444 sw v0,64(v1)
        break;
    case kSg2ModParamSoundMute:          // 400214b0
        rec->muteMode = value1;          // 400214cc (LO16 0xFFFF9A48)
        ios::all_soundmute(id, value1);  // 400214d0 (kernel::ios)
        break;
    case kSg2ModParamSoundOff:   // 400214e0
        rec->muteMode = value1;  // 400214fc
        if (value1 != 0)
            ios::all_soundoff(id);  // 40021500 beq s2,zero
        break;
    case kSg2ModParamKeyOff:     // 40021518
        rec->muteMode = value1;  // 40021534
        if (value1 != 0)
            all_keyoff(id);  // 40021538 beq s2,zero
        break;
    case kSg2ModParamSoundPause:          // 40021550 -- no cell write at all
        ios::all_soundpause(id, value1);  // 40021550 a0 = s1, a1 = s2
        break;
    case kSg2ModParamVolFade: {  // 40021618
        if (value2 == 0)
            break;                               // 40021618 beq s3,zero
        const std::int32_t volL = rec->masVolL;  // 40021650 lw a2,0(t3)
        const std::int32_t volR = rec->masVolR;  // 40021654 lw v1,0(t2)
        std::int32_t stepL, stepR;
        if (volR < volL) {                                      // 40021658 slt v0,v1,a2
            const std::int32_t q1 = static_cast<std::int32_t>(  // 40021664 mult v0,s2,v1
                                        static_cast<std::uint32_t>(value1) * static_cast<std::uint32_t>(volR)) /
                                    volL;                       // 40021684 div v0,a2
            const std::int32_t q2 = static_cast<std::int32_t>(  // 40021668 mult1 t0,s3,v1
                                        static_cast<std::uint32_t>(value2) * static_cast<std::uint32_t>(volR)) /
                                    volL;  // 40021688 div1 t0,a2
            rec->fadeTargetL = value1;     // 4002168c sw s2,16(a0)
            rec->fadeTargetR = q1;         // 40021698 sw v0,0(a1)
            stepL = value2;
            stepR = q2;  // t1 = s3 ; t0 = v1 (always)
            if (value1 < rec->masVolL) {
                stepL = -value2;
                stepR = -q2;
            }  // 400216a0 slt s2,rec[52]
        } else if (volL < volR) {                               // 400216c8 slt v0,a2,v1
            const std::int32_t q1 = static_cast<std::int32_t>(  // 400216d4 mult v0,s2,a2
                                        static_cast<std::uint32_t>(value1) * static_cast<std::uint32_t>(volL)) /
                                    volR;                       // 400216f4 div v0,v1
            const std::int32_t q2 = static_cast<std::int32_t>(  // 400216d8 mult1 t1,s3,a2
                                        static_cast<std::uint32_t>(value2) * static_cast<std::uint32_t>(volL)) /
                                    volR;  // 400216f8 div1 t1,v1
            rec->fadeTargetL = q1;         // 40021704 sw v0,16(a0)
            rec->fadeTargetR = value1;     // 40021708 sw s2,0(a1)
            stepL = q2;
            stepR = value2;  // t1 = v1 (always) ; t0 = s3
            if (value1 < rec->masVolR) {
                stepL = -q2;
                stepR = -value2;
            }  // 40021710 slt s2,rec[56]
        } else {                        // 40021748 -- volL == volR
            rec->fadeTargetL = value1;  // 40021758 sw s2,16(v0)
            rec->fadeTargetR = value1;  // 4002175c sw s2,0(a1)
            stepR = value2;             // 40021764 t0 = s3
            if (value1 < rec->masVolL)
                stepR = -value2;  // 4002177c movn t0,a3,v0
            stepL = stepR;        // both stores use t0
        }
        rec->fadeStepL = stepL;  // 40021734 / 40021780
        rec->fadeStepR = stepR;  // 40021738 / 40021784
        rec->fadeActive = 1;     // 40021740 / 4002178c
        break;
    }
    case kSg2ModParamMasterTune: {  // 40021448
        rec->masTune = value1;      // 4002146c sw s2,64(v1) ; v1 = rec+4
        const std::int32_t n = Sg2SlotFindSlotClass(slots, rec->slotClass);
        for (std::int32_t i = n - 1; i >= 0; --i)
            Sg2SlotSetMasTune(slots[i], value1);  // 40021498
        break;
    }
    case kSg2ModParamVolPhase: {  // 40021560
        if (static_cast<std::int32_t>(static_cast<std::uint32_t>(value1) * static_cast<std::uint32_t>(value1)) != 1)
            break;
        if (static_cast<std::int32_t>(static_cast<std::uint32_t>(value2) * static_cast<std::uint32_t>(value2)) != 1)
            break;
        for (std::int32_t c = 0; c < 16; ++c) {                            // 40021598 a2 = 15 ; bgez
            rec->midiCh[c].volPhaseL = static_cast<std::int16_t>(value1);  // 4002159c sh s2,-2(v0)
            rec->midiCh[c].volPhaseR = static_cast<std::int16_t>(value2);  // 400215a0 sh s3,0(v0)
        }
        const std::int32_t n = Sg2SlotFindSlotClass(slots, rec->slotClass);
        for (std::int32_t i = n - 1; i >= 0; --i)
            Sg2SlotSetVolPhase(slots[i], value1, value2);  // 400215fc a1 = s2, a2 = s3
        break;
    }
    case kSg2ModParamCore:   // 40021790
        rec->core = value1;  // 400217a8 (LO16 0xFFFF9A30)
        break;
    case kSg2ModParamReverb: {                 // 400217b8
        std::int32_t fill = 0;                 // 400217bc s2 = 0 on the <= 0 arm
        if (value1 > 0) {                      // 400217b8 blezl s2
            std::int32_t revMask[2] = {0, 0};  // 400217cc/d0 sw zero,196/192(sp)
            const std::int32_t n = Sg2SlotFindSlotClass(slots, rec->slotClass);
            fill = 127;                                  // 400217f0 -- set in the delay slot,
            for (std::int32_t i = n - 1; i >= 0; --i) {  //   BEFORE the call, so it survives
                const std::int32_t v = slots[i];         //   the n == 0 early-out too
                if (v < 24)
                    revMask[0] |= (1 << v);  // 40021848 or v0,v0,a3
                else
                    revMask[1] |= (1 << (v - 24));  // 40021850 or v0,v0,v1
            }
            if (revMask[0] != 0)
                Sg2SlotSetReverbOnBit(0, revMask[0]);  // 4002186c
            if (revMask[1] != 0)
                Sg2SlotSetReverbOnBit(1, revMask[1]);  // 40021880
        }
        for (std::int32_t c = 0; c < 16; ++c)   // 400218c0 slti a2,16
            rec->midiCh[c].reverbDepth = fill;  // 400218bc sw s2,0(v1)
        break;
    }
    case kSg2ModParamChVol: {                                                          // 400218e0 (reached by beql)
        rec->midiCh[value1].volume = value2;                                           // 40021914 sw s3,704(v0)
        const std::int32_t n = Sg2SlotFindSlotClassCh(slots, rec->slotClass, value1);  // 40021920
        for (std::int32_t i = n - 1; i >= 0; --i)
            Sg2SlotSetVol(slots[i], value2);  // 40021948
        break;
    }
    case kSg2ModParamChPan: {                                                          // 40021960
        rec->midiCh[value1].pan = value2;                                              // 40021998 sw s3,700(v0)
        const std::int32_t n = Sg2SlotFindSlotClassCh(slots, rec->slotClass, value1);  // 400219a0
        for (std::int32_t i = n - 1; i >= 0; --i)
            Sg2SlotSetPan(slots[i], value2);  // 400219c8
        break;
    }
    case kSg2ModParamChMute: {                                                         // 400219e0 -- channel MUTE
        rec->midiCh[value1].mute = value2;                                             // 40021a18 sw s3,704(v1)
        const std::int32_t n = Sg2SlotFindSlotClassCh(slots, rec->slotClass, value1);  // 40021a20
        if (value2 != 0) {                                                             // 40021a28 beq s3,zero
            for (std::int32_t i = n - 1; i >= 0; --i)
                Sg2SlotSetVol(slots[i], 0);  // 40021a50 a1 = zero
        } else {
            const std::int32_t vol =  // 40021a90 lw s2,708(v0)
                rec->midiCh[value1].volume;
            for (std::int32_t i = n - 1; i >= 0; --i)
                Sg2SlotSetVol(slots[i], vol);  // 40021aa8 a1 = s2
        }
        break;
    }
    default:    // 40021ab8 -- unrecognised codes
        break;  //   fall straight to the epilogue
    }
    iosEI();   // 40021ac0 jal EIntr
    return 0;  // 40021acc daddu v0,zero,zero
}

// Exact port of sg2ModEvIgnore (PREVIEW KERNEL 0x40024418)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModEvIgnore is hookable
// TWO instructions (0x40024418..0x4002441F; the
inline void sg2ModEvIgnore() {
    AOM_MOD_HOOK(sg2ModEvIgnore);
}

// Exact port of sg2ModEvSongPos (PREVIEW KERNEL 0x40024318)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModEvSongPos is hookable
// TWO instructions (0x40024318..0x4002431F;
inline void sg2ModEvSongPos() {
    AOM_MOD_HOOK(sg2ModEvSongPos);
}

// Exact port of sg2ModEvSongSelect (PREVIEW KERNEL 0x40024320)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModEvSongSelect is hookable
// TWO instructions (0x40024320..0x40024328 exclusive;
inline void sg2ModEvSongSelect() {
    AOM_MOD_HOOK(sg2ModEvSongSelect);
}

// Exact port of sg2ModEvSysF4 (PREVIEW KERNEL 0x40024328)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModEvSysF4 is hookable
// TWO instructions (0x40024328..0x40024330 exclusive;
inline void sg2ModEvSysF4() {
    AOM_MOD_HOOK(sg2ModEvSysF4);
}

// Exact port of sg2ModEvSysF5 (PREVIEW KERNEL 0x40024330)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModEvSysF5 is hookable
// TWO instructions (0x40024330..0x40024338 exclusive;
inline void sg2ModEvSysF5() {
    AOM_MOD_HOOK(sg2ModEvSysF5);
}

// Exact port of sg2ModEvChannelPressure (PREVIEW KERNEL 0x40023CE8)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModEvChannelPressure is hookable
// TWO instructions (0x40023CE8..0x40023CEF; the
inline void sg2ModEvChannelPressure() {
    AOM_MOD_HOOK(sg2ModEvChannelPressure);
}

// Exact port of sg2ModEvNoteOff (PREVIEW KERNEL 0x40021F38)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModEvNoteOff is hookable
// THIRTEEN instructions plus one alignment nop
inline void sg2ModEvNoteOff() {
    AOM_MOD_HOOK(sg2ModEvNoteOff);
    const std::uint8_t* const ev = reinterpret_cast<const std::uint8_t*>(  // 40021f48
        static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    const Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<const Sg2Mod>(  // 40021f4c
        sg2ModCurrentRec());
    Sg2SlotModKeyOff(rec->slotClass,                            // 40021f54
                     static_cast<std::int32_t>(ev[0] & 0x0Fu),  // 40021f5c
                     static_cast<std::int32_t>(ev[1]));         // 40021f60
}

// Exact port of sg2ModEvProgramChange (PREVIEW KERNEL 0x40023C60)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModEvProgramChange is hookable
// THIRTY-FOUR instructions
inline void sg2ModEvProgramChange() {
    AOM_MOD_HOOK(sg2ModEvProgramChange);
    const std::uint8_t* const ev = reinterpret_cast<const std::uint8_t*>(  // 40023c7c
        static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    const std::uint32_t ch = ev[0] & 0x0Fu;          // 40023c90
    Sg2Mod* rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(  // 40023c80
        sg2ModCurrentRec());
    rec->midiCh[ch].program = static_cast<std::int32_t>(ev[1]);  // 40023ca4
    const std::uint8_t* const prog = vab_get_progchunk(          // 40023cac
        rec->vab,                                                // 40023ca8
        static_cast<std::int32_t>(ev[1]));                       // 40023cb0
    rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(                      // 40023cb4 re-read
        sg2ModCurrentRec());
    rec->midiCh[ch].progChunk =  // 40023cc4
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(prog));
    const std::uint8_t* const split = vab_get_splitchunk(prog);  // 40023cc0
    rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(                      // 40023cc8 re-read
        sg2ModCurrentRec());
    rec->midiCh[ch].splitChunk =  // 40023cdc
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(split));
}

// Exact port of sg2ModEvPitchBend (PREVIEW KERNEL 0x40023CF0)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModEvPitchBend is hookable
// FORTY-TWO instructions
inline void sg2ModEvPitchBend() {
    AOM_MOD_HOOK(sg2ModEvPitchBend);
    std::int32_t slots[48];                                                // the -224 frame
    const std::uint8_t* const ev = reinterpret_cast<const std::uint8_t*>(  // 40023d10
        static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(  // 40023d14/d20 (a0 = rec + 4)
        sg2ModCurrentRec());
    const std::int32_t ch = static_cast<std::int32_t>(ev[0] & 0x0Fu);  // 40023d24
    const std::int32_t bend =                                          // 40023d38/d40
        (static_cast<std::int32_t>(ev[1]) + (static_cast<std::int32_t>(ev[2]) << 7)) >> 7;
    rec->midiCh[ch].bendValue = bend;               // 40023d48
    const std::int32_t n = Sg2SlotFindSlotClassCh(  // 40023d4c
        slots, rec->slotClass, ch);                 // 40023d50
    for (std::int32_t i = n - 1; i >= 0; --i)       // 40023d54 bltz
        Sg2SlotSetBendValue(slots[i], bend);        // 40023d70
}

// Exact port of sg2ModEvMeta (PREVIEW KERNEL 0x40024338)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModEvMeta is hookable
// FIFTY-SIX instructions
inline void sg2ModEvMeta() {
    AOM_MOD_HOOK(sg2ModEvMeta);
    const std::uint8_t* const ev = reinterpret_cast<const std::uint8_t*>(  // 4002434c
        static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    const std::int32_t type = static_cast<std::int32_t>(ev[1]);  // 40024350
    const std::int32_t* const idCell = &sg2ModCurrentId();
    if (type == 64) {          // 40024354
        all_keyoff(*idCell);   // 400243c8/cc
        Sg2ModClose(*idCell);  // 400243d0/dc
    } else if (type < 65) {    // 40024358 slti
        if (type == 47)
            all_keyoff(*idCell);  // 40024390 j
        else if (type == 63)
            Sg2ModClose(*idCell);    // 400243a8 j
    } else if (type == 65) {         // 40024380
        ios::all_soundoff(*idCell);  // kernel::ios     // 400243f0/f4
        Sg2ModClose(*idCell);        // 400243f8/404
    }
}

// Exact port of sg2ModEvSeNoteOn (PREVIEW KERNEL 0x40022B40)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModEvSeNoteOn is hookable
// FOUR HUNDRED AND TWO instructions
inline void sg2ModEvSeNoteOn() {
    AOM_MOD_HOOK(sg2ModEvSeNoteOn);
    const std::uint8_t* const ev = reinterpret_cast<const std::uint8_t*>(  // 40022b70
        static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(  // 40022b94
        sg2ModCurrentRec());
    if (ev[2] == 0) {                                        // 40022b7c
        Sg2SlotVabKeyOff(rec->vab,                           // 40023120
                         static_cast<std::int32_t>(ev[3]),   // 4002311c
                         static_cast<std::int32_t>(ev[1]));  // 40023114
        return;                                              // 4002314c j
    }
    Sg2ModMidiCh* const chan = &rec->midiCh[ev[0] & 0x0Fu];  // 40022b88..a8
    chan->modId =                                            // 40022bac
        sg2ModCurrentId();
    chan->note =  // 40022bb4
        static_cast<std::int32_t>(ev[1]);
    chan->velocity =  // 40022bbc
        static_cast<std::int32_t>(ev[2]);
    chan->seProgram =  // 40022bc4
        static_cast<std::int32_t>(ev[3]);
    const std::uint8_t* const prog = vab_get_seprogchunk(  // 40022bcc
        rec->vab,                                          // 40022bc8
        static_cast<std::int32_t>(ev[3]));                 // 40022bd0
    chan->progChunk =                                      // 40022bd8
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(prog));
    const std::uint8_t* const spl0 = vab_get_splitchunk(                                       // 40022be0
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(chan->progChunk)));  // 40022be4
    chan->splitChunk =                                                                         // 40022bec
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(spl0));
    if (rec->muteMode == 1)
        return;  // 40022bf8

    Sg2ModMidiCh* const ch0 = &rec->midiCh[0];  // 40022bfc -- see above
    const std::uint8_t* const seProg = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(  // 40022c00
        ch0->progChunk));
    if (seProg == nullptr)
        return;                                                                                     // 40022c04 beql
    const std::uint8_t* split = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(  // 40022c0c
        ch0->splitChunk));
    if (split == nullptr)
        return;                // 40022c10 beql
    const std::int32_t note =  // 40022c18
        ch0->note;
    const std::int32_t low = static_cast<std::int32_t>(seProg[6]);  // 40022c1c
    if (low - note > 0)
        return;                                              // 40022c24 bgtzl
    split += static_cast<std::uint32_t>((note - low) << 4);  // 40022c2c/30/34
    ch0->splitChunk =                                        // 40022c38
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(split));
    const std::int32_t group = static_cast<std::int32_t>(split[0]);  // 40022c3c
    if (group != 0)                                                  // 40022c40 beql
        Sg2SlotVabKeyOffGroup(                                       // 40022c4c
            rec->vab, group);                                        // 40022c48

    const std::int32_t mode =  // 40022c5c
        rec->core;
    std::int32_t slot = Sg2SlotFreeSearch(mode);  // 40022c60
    if (slot == -1) {                             // 40022c6c
        slot = Sg2SlotSearchParamOlder0(          // 40022c88
            mode, 2,
            rec->slotClass,                                                     // a2 = slot class
            ch0->seProgram,                                                     // a3 = 40022c7c
            note);                                                              // t0 = 40022c78
        if (slot == -1)                                                         // 40022c94
            slot = Sg2SlotSearchPriority(mode, 2,                               // 40022ca4
                                         static_cast<std::int32_t>(split[1]));  // 40022c9c
    }
    Sg2SlotSetBasicParam(2, slot,                                     // 40022ccc
                         rec->slotClass,                              // 40022cd0
                         rec->vab,                                    // 40022cc8
                         ch0->seProgram,                              // 40022cb4
                         static_cast<std::int32_t>(split[1]));        // 40022cc0
    Sg2SlotSetGroup(slot, group);                                     // 40022cd8
    const std::int32_t flags = static_cast<std::int32_t>(split[15]);  // 40022ce0
    if ((flags & kSg2SplitLoop) != 0)
        Sg2SlotSetLoop(slot);                                                // 40022cf4
    const std::int32_t lfoKey = ((flags & kSg2SplitProgLfoKey) != 0)         // 40022d04 bnel
                                    ? static_cast<std::int32_t>(seProg[5])   // 40022d08
                                    : static_cast<std::int32_t>(split[14]);  // 40022d0c
    if (rec->lfoWaveTable > 0) {                                             // 40022d1c blez
        const std::uint32_t tbl =                                            // 40022d24/2c
            rec->lfoTbl;
        const std::uint32_t bank = static_cast<std::uint32_t>(rec->lfoTblBase);
        const std::uint16_t off = *::kernel::ps2mem::ps2ptr<const std::uint16_t>(  // 40022d38
            static_cast<std::uint32_t>(tbl + static_cast<std::uint32_t>(lfoKey * 2)));
        Sg2SlotSetLfoPitchTbl(slot, reinterpret_cast<const void*>(                  // 40022d3c
                                        static_cast<std::uintptr_t>(bank + off)));  // 40022d40
    }
    if ((flags & kSg2SplitProgBendRange) != 0)                            // 40022d4c beql
        Sg2SlotSetBendRange(slot, static_cast<std::int32_t>(seProg[4]));  // 40022d54/58
    else
        Sg2SlotSetBendRange(slot, static_cast<std::int32_t>(split[13]));  // 40022d50/68
    Sg2SlotSetBendValue(slot,                                             // 40022d74
                        ch0->bendValue);                                  // 40022d64/70
    if ((flags & kSg2SplitVibrato) != 0) {                                // 40022d84 beql
        Sg2SlotSetLfoPitchSpeed(slot, 10);                                // 40022d90
        Sg2SlotSetLfoPitchDepth(slot, 127);                               // 40022d9c
    }
    // The five bank/mask sites: `slti s7,s4,24` / `xori a0,s7,1` (always, delay slot).
    const bool lowBank = slot < 24;                                      // 40022db0 slti
    const std::int32_t bankIdx = lowBank ? 0 : 1;                        // xori s7,1
    const std::int32_t bit = 1 << (lowBank ? slot : slot - 24);          // sllv
    if ((flags & kSg2SplitNoise) != 0) {                                 // 40022dac beq
        Sg2SlotSetNoiseOnBit(bankIdx, bit);                              // 40022dd4
        Sg2RemoteSend(5, 0, slot, static_cast<std::int32_t>(split[2]));  // 40022de8
    } else {
        Sg2SlotSetNoiseOffBit(bankIdx, bit);  // 40022e1c
    }
    if (ch0->damper != 0)          // 40022e28 beql
        Sg2SlotSetDumperOn(slot);  // 40022e30
    bool reverbOn;
    if (ch0->reverbDepth == 127) {                                                         // 40022e40 bnel
        reverbOn = *::kernel::ps2mem::ps2ptr<const std::int32_t>(                          // 40022e4c
                       static_cast<std::uint32_t>(cell::kernel::sg2NicoReverbMode)) != 0;  // 40022e50
        if (!reverbOn)                                                                     // fall to 40022e5c
            reverbOn = (flags & kSg2SplitReverb) != 0 &&                                   // 40022e60
                       sg2NicoReverbMode() != 0;                                           // 40022e6c
    } else {
        reverbOn = (flags & kSg2SplitReverb) != 0 &&  // 40022e5c/60
                   sg2NicoReverbMode() != 0;          // 40022e68/6c
    }
    if (reverbOn)
        Sg2SlotSetReverbOnBit(bankIdx, bit);  // 40022e94
    else
        Sg2SlotSetReverbOffBit(bankIdx, bit);        // 40022ecc
    std::int32_t adsr1 = static_cast<std::int32_t>(  // 40022edc lhu
        *reinterpret_cast<const std::uint16_t*>(split + 6));
    std::int32_t v;
    v = static_cast<std::int32_t>(ch0->adsrAttack);
    if (v != 0)
        adsr1 = v | (adsr1 & 0x80FF);  // 40022ee0/e4
    v = static_cast<std::int32_t>(ch0->adsrDecay);
    if (v != 0)
        adsr1 = v | (adsr1 & 0xFF0F);                // 40022ef0/f4
    std::int32_t adsr2 = static_cast<std::int32_t>(  // 40022f00 lhu
        *reinterpret_cast<const std::uint16_t*>(split + 8));
    v = static_cast<std::int32_t>(ch0->adsrSustainRate);
    if (v != 0)
        adsr2 = v | (adsr2 & 0x803F);  // 40022f04/08
    v = static_cast<std::int32_t>(ch0->adsrRelease);
    if (v != 0)
        adsr2 = v | (adsr2 & 0xFFE0);                     // 40022f14/18
    Sg2SlotSetAdsr(slot, adsr1, adsr2);                   // 40022f24
    Sg2SlotSetMasTune(slot,                               // 40022f40
                      rec->masTune);                      // 40022f3c
    Sg2SlotSetPitch(slot, note,                           // 40022f60
                    rec->noteShift,                       // 40022f5c
                    static_cast<std::int32_t>(split[2]),  // 40022f4c lbu
                    static_cast<std::int32_t>(            // 40022f54 lb -- SIGNED
                        *reinterpret_cast<const std::int8_t*>(split + 3)),
                    ch0->directPitch);  // 40022f58
    Sg2SlotSetMasPan(slot,              // 40022f70
                     rec->masPan);      // 40022f74
    std::int32_t pan = ch0->pan;        // 40022f78
    if (pan >= 128)
        pan = 127;  // 40022f80/84 movz
    if (pan <= 0)
        pan = 1;                                 // 40022f88/90 movz
    Sg2SlotSetBasePan(slot, pan);                // 40022f8c
    pan = static_cast<std::int32_t>(split[12]);  // 40022f94
    if (pan >= 128)
        pan = 127;  // 40022f9c/a0
    if (pan <= 0)
        pan = 1;               // 40022fa4/ac
    Sg2SlotSetPan(slot, pan);  // 40022fa8
    Sg2SlotSetVolPhase(slot,   // 40022fb8
                       static_cast<std::int32_t>(ch0->volPhaseL), static_cast<std::int32_t>(ch0->volPhaseR));
    Sg2SlotSetMasVol(slot,           // 40022fcc
                     rec->masVolL,   // 40022fd0
                     rec->masVolR);  // 40022fc8
    // 0x40022FD8 / FE8 / FF4 __muldi3, 0x40023004 __udivdi3 -- the EE's 64-bit
    // integer runtime; 0x001F417F is 127*127*127.
    std::int64_t prod = static_cast<std::int64_t>(ch0->volume) * static_cast<std::int64_t>(ch0->expression);
    prod *= static_cast<std::int64_t>(  // 40022fec lbu
        *::kernel::ps2mem::ps2ptr<const std::uint8_t>(
            static_cast<std::uint32_t>(static_cast<std::uintptr_t>(ch0->progChunk) + 1u)));
    prod *= static_cast<std::int64_t>(split[11]);                                  // 40022ff0
    Sg2SlotSetBaseVol(slot, static_cast<std::int32_t>(                             // 40023014
                                static_cast<std::uint64_t>(prod) / 0x1F417Full));  // 40023004
    Sg2SlotSetSeMasVol(slot, vab_get_semastervol(                                  // 4002302c / 40023020
                                 rec->vab));                                       // 40023024
    // 0x40023034: back to the record TABLE, indexed by ch0[0] -- the cell 0x40022BAC
    // wrote through chan[ch].  Stride 2480 over 0x400C0658, the family's own base.
    const Sg2Mod* const other = &sg2ModRecBase()[ch0->modId];  // 40023040..54
    std::int32_t vol;
    if (other->velCount != 0) {  // 40023058 bnel
        vol = static_cast<std::int32_t>(
            *::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(  // 40023074/78/7c
                other->velocityTable + static_cast<std::uint32_t>(ch0->velocity))));
    } else {
        vol = ch0->velocity;  // 40023068
    }
    Sg2SlotSetVol(slot, vol);                             // 40023088
    Sg2SlotSetSsa(slot, static_cast<std::int32_t>(        // 400230b4
                            (static_cast<std::uint32_t>(  // 400230a4 sllv
                                 *reinterpret_cast<const std::uint16_t*>(split + 4))
                             << rec->vabType) +
                            static_cast<std::uint32_t>(rec->vabBdAddr)));  // 400230a8
    Sg2SlotSetKeyOnBit(bankIdx, bit);                                      // 40023104 j
}

// Exact port of sg2ModEvSysEx (PREVIEW KERNEL 0x40023D98)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModEvSysEx is hookable
// THREE HUNDRED AND FIFTY-TWO instructions
inline void sg2ModEvSysEx() {
    AOM_MOD_HOOK(sg2ModEvSysEx);
    std::int32_t slots[48];  // the -288 frame
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));  // 40023dd0
    const std::int32_t* const idCell = &sg2ModCurrentId();
    const std::int32_t sub = static_cast<std::int32_t>(ev[1]);  // 40023dd4

    if (sub == 127) {  // 40023df8
        if (ev[2] != 125)
            return;  // 40024274
        if (ev[3] != 4)
            return;                                                                               // 40024284
        if (ev[4] == 1) {                                                                         // 40024294
            Sg2ModSetParam(*idCell, kSg2ModParamMasterVol, static_cast<std::int32_t>(ev[6]), 0);  // 400242c0
        } else if (ev[4] == 2) {                                                                  // 4002429c
            Sg2ModSetParam(*idCell, kSg2ModParamMasterPan, static_cast<std::int32_t>(ev[6]), 0);  // 400242dc
        }
        return;
    }
    if (sub != 0)
        return;  // 40023dd8 / 40023de8

    const std::uint32_t sel =  // 40023e0c
        static_cast<std::uint32_t>(static_cast<std::int32_t>(ev[2]) - 113);
    if (sel >= 15u)
        return;                                  // 40023e10 sltiu
    switch (static_cast<std::int32_t>(ev[2])) {  // 40023e2c jr v1
    case kSg2SysExMasterVol:                     // 40023e38
        Sg2ModSetParam(*idCell, kSg2ModParamMasterVol, static_cast<std::int32_t>(ev[3]), 0);
        return;
    case kSg2SysExVolFade:  // 40023e50
        Sg2ModSetParam(*idCell, kSg2ModParamVolFade, static_cast<std::int32_t>(ev[3]),
                       static_cast<std::int32_t>(ev[4]));  // 40023e60/64/68
        return;
    case kSg2SysExMasterPan:  // 40023e78
        Sg2ModSetParam(*idCell, kSg2ModParamMasterPan, static_cast<std::int32_t>(ev[3]), 0);
        return;
    case kSg2SysExNoteShift:  // 40023e90
        Sg2ModSetParam(*idCell, kSg2ModParamNoteShift, static_cast<std::int32_t>(ev[3]), 0);
        return;
    case kSg2SysExMasterTune: {  // 40023ea8
        // Four nibbles reassembled into one 16-bit word, each masked AFTER its shift:
        //   ev[3] << 12 & 0xF000 | ev[6] & 0x000F | ev[5] << 4 & 0x00F0 | ev[4] << 8 & 0x0F00
        const std::int32_t packed = ((static_cast<std::int32_t>(ev[3]) << 12) & 0xF000) |  // 40023ed0/d8
                                    (static_cast<std::int32_t>(ev[6]) & 0x000F) |          // 40023ecc/dc
                                    ((static_cast<std::int32_t>(ev[5]) << 4) & 0x00F0) |   // 40023ed4/e0
                                    ((static_cast<std::int32_t>(ev[4]) << 8) & 0x0F00);    // 40023ec8/e4
        Sg2ModSetParam(*idCell, kSg2ModParamMasterTune, packed, 0);                        // 40023ef0
        return;
    }
    case kSg2SysExCore:  // 40023f00
        Sg2ModSetParam(*idCell, kSg2ModParamCore, static_cast<std::int32_t>(ev[3]), 0);
        return;
    case kSg2SysExSoundOff:          // 40023f18
        ios::all_soundoff(*idCell);  // 40023f1c
        return;
    case kSg2SysExKeyOff:     // 40023f30
        all_keyoff(*idCell);  // 40023f34
        return;
    case kSg2SysExTimeParam: {                                       // 40023f48
        const std::int32_t note = static_cast<std::int32_t>(ev[9]);  // s5
        const std::int32_t kind = static_cast<std::int32_t>(ev[3]);  // s2
        const std::int32_t ch = static_cast<std::int32_t>(ev[8]);    // s4
        const std::int32_t mode = Sg2CtrlGetTickMode();              // 40023f64
        const float rate = static_cast<float>(                       // 40023f98 dpdiv
            60.0 / static_cast<double>(static_cast<std::uint32_t>(mode)));
        const std::int32_t timeVal =  // 40023fa8/b0/c0
            (((static_cast<std::int32_t>(ev[4]) << 4) & 0xFF) | static_cast<std::int32_t>(ev[5]));
        const std::int32_t tgtVal =  // 40023fac/b4/c8
            (((static_cast<std::int32_t>(ev[6]) << 4) & 0xFF) | static_cast<std::int32_t>(ev[7]));
        if (kind != 0 && kind != 1 && kind != 2)
            return;  // 40023fc4..fe8
        const Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<const Sg2Mod>(sg2ModCurrentRec());
        const std::int32_t n = Sg2SlotFindVabChNote(slots,                // 4002400c
                                                    rec->vab, ch, note);  // 40024010
        if (n - 1 < 0)
            return;                                   // 40024018 bltz
        if (kind == 2) {                              // 40024118 arm
            const float target = static_cast<float>(  // 4002413c/4c sll/sra 24
                                     static_cast<std::int8_t>(tgtVal)) *
                                 0x1.333332p+0f;                                  // 4002416c mul.s
            const float step = ::vu0::ps2_div(target,                             // 40024178 div.s -- this
                                              static_cast<float>(timeVal << 2));  //   REPLACES f21
            for (std::int32_t i = n - 1; i >= 0; --i)
                Sg2SlotSetTimePitchParam(slots[i], step, target);  // 4002418c
            return;
        }
        const float target = static_cast<float>(tgtVal);      // f20
        const float span = static_cast<float>(timeVal << 2);  // f0
        for (std::int32_t i = n - 1; i >= 0; --i) {
            const std::int32_t cur = (kind == 0)  // 40024038 / 400240c8
                                         ? Sg2SlotGetPan(slots[i])
                                         : Sg2SlotGetVol(slots[i]);
            const float step =  // mul.s then div.s
                ::vu0::ps2_div((static_cast<float>(tgtVal - cur) * rate), span);
            if (kind == 0)
                Sg2SlotSetTimePanParam(slots[i], step, target);  // 4002406c
            else
                Sg2SlotSetTimeVolParam(slots[i], step, target);  // 400240fc
        }
        return;
    }
    case kSg2SysExLfoPitch: {  // 400241a8
        const std::int32_t which = static_cast<std::int32_t>(ev[3]);
        if (which != 1 && which != 2)
            return;                                                    // 400241bc/c8
        const std::int32_t amount = static_cast<std::int32_t>(ev[4]);  // s2
        const Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<const Sg2Mod>(sg2ModCurrentRec());
        const std::int32_t n = Sg2SlotFindSlotClassChNote(slots,                              // 400241e4
                                                          rec->slotClass,                     // 400241e8
                                                          static_cast<std::int32_t>(ev[5]),   // 400241c0
                                                          static_cast<std::int32_t>(ev[6]));  // 400241b4
        for (std::int32_t i = n - 1; i >= 0; --i) {
            if (which == 1)
                Sg2SlotSetLfoPitchDepth(slots[i], amount);  // 40024208
            else
                Sg2SlotSetLfoPitchSpeed(slots[i], amount);  // 40024250
        }
        return;
    }
    default:     // 0x75 0x77 0x79
        return;  // 0x7A 0x7B -> 400242e4
    }
}

// Exact port of sg2ModEvNoteOn (PREVIEW KERNEL 0x40021F70)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModEvNoteOn is hookable
// SEVEN HUNDRED AND FIFTY-SIX instructions
inline void sg2ModEvNoteOn() {
    AOM_MOD_HOOK(sg2ModEvNoteOn);
    std::int32_t slots[48];  // the -320 frame
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));  // 40021fa4
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());                      // 40021fa8
    const std::int32_t ch = static_cast<std::int32_t>(ev[0] & 0x0Fu);                              // 40021fb4
    if (ev[2] == 0) {                                                                              // 40021fcc
        Sg2SlotModKeyOff(rec->slotClass,                                                           // 40022b00
                         ch, static_cast<std::int32_t>(ev[1]));                                    // 40022b04/08
        return;
    }
    Sg2ModMidiCh* const chan = &rec->midiCh[ch];  // 40021fd0
    chan->modId =                                 // 40021fe4
        sg2ModCurrentId();
    chan->note =  // 40021fec
        static_cast<std::int32_t>(ev[1]);
    chan->seProgram = -1;  // 40021ff4
    chan->velocity =       // 40021ff8
        static_cast<std::int32_t>(ev[2]);
    const bool poltament =  // 40021ffc/40022000
        chan->portamento != 0;

    // The guard chain, byte-identical at 0x40022008 and 0x40022560.
    if (rec->muteMode != 0)
        return;
    if (rec->masVolL == 0 && rec->masVolR == 0)
        return;
    if (chan->mute != 0)
        return;
    if (chan->volume == 0)
        return;
    if (chan->velocity == 0)
        return;  // 40022044/4002259c
    if (chan->expression == 0)
        return;
    const std::uint8_t* const prog =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(chan->progChunk));  // 40022058
    if (prog == nullptr)
        return;
    const std::uint8_t* const splitBase =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(chan->splitChunk));  // 40022064
    if (splitBase == nullptr)
        return;

    // 40022070 / 400225C8: chan[+44] selects whether rec[+64] is added as a transpose.
    std::int32_t transpose = 0;
    std::int32_t key = chan->note;
    if (chan->applyNoteShift != 0) {
        transpose = rec->noteShift;  // 4002207c
        key += transpose;            // 40022080
    }
    if (static_cast<std::int32_t>(prog[6]) - key > 0)
        return;  // 400220a0 bgtz

    // 400220A8 / 4002260C: prog[0] chooses the split range to walk.
    bool loopFlag;
    std::int32_t last;
    std::int32_t idx;
    const std::int32_t count = static_cast<std::int32_t>(prog[0]);
    if (count == 255) {                                   // 400220b0
        loopFlag = false;                                 // 400220b4
        last = key - static_cast<std::int32_t>(prog[6]);  // 400220bc
        idx = last;                                       // 400220c8
    } else if ((count & 0x80) != 0) {                     // 400220d0
        loopFlag = true;                                  // 400220e0
        last = count - 128;                               // 400220e4
        idx = 0;                                          // 400220f8
    } else {
        loopFlag = false;  // 400220b4 (shared)
        last = count;      // 400220f4
        idx = 0;           // 400220f8
    }
    if (last < idx)
        return;  // 40022108 slt
    const std::uint8_t* split = splitBase + static_cast<std::uint32_t>(idx) * 16u;

    // The 90-instruction parameter tail, one copy per half: 0x400221D8..0x40022518 and
    // 0x400227A4..0x40022AC0.  Written once; every line cites the FIRST copy.
    auto applySlot = [&](std::int32_t slot, const std::uint8_t* sp3, std::int32_t ssa) {
        const std::int32_t flags = static_cast<std::int32_t>(sp3[15]);               // 400221d8
        const std::int32_t lfoKey = ((flags & kSg2SplitProgLfoKey) != 0)             // 400221e0 bnel
                                        ? static_cast<std::int32_t>(prog[5])         // 400221e4
                                        : static_cast<std::int32_t>(sp3[14]);        // 400221e8
        if (rec->lfoWaveTable > 0) {                                                 // 400221f8 blez
            const std::uint32_t tbl = rec->lfoTbl;                                   // 40022200
            const std::uint32_t bank = static_cast<std::uint32_t>(rec->lfoTblBase);  // 40022208
            const std::uint16_t off =
                *::kernel::ps2mem::ps2ptr<const std::uint16_t>(static_cast<std::uint32_t>(  // 40022214
                    tbl + static_cast<std::uint32_t>(lfoKey * 2)));
            Sg2SlotSetLfoPitchTbl(slot, reinterpret_cast<const void*>(  // 40022218
                                            static_cast<std::uintptr_t>(bank + off)));
        }
        if ((flags & kSg2SplitProgBendRange) != 0)                          // 40022228 beql
            Sg2SlotSetBendRange(slot, static_cast<std::int32_t>(prog[4]));  // 40022234
        else
            Sg2SlotSetBendRange(slot, static_cast<std::int32_t>(sp3[13]));  // 40022248
        Sg2SlotSetBendValue(slot,                                           // 40022254
                            chan->bendValue);
        const std::int32_t lfoPitchSpeed = chan->lfoPitchSpeed;                       // 40022268
        const std::int32_t lfoPitchDepth = chan->lfoPitchDepth;                       // 4002226c
        if ((flags & kSg2SplitVibrato) != 0 || lfoPitchSpeed + lfoPitchDepth != 0) {  // 40022264/74
            Sg2SlotSetLfoPitchSpeed(slot, lfoPitchSpeed);                             // 4002227c
            Sg2SlotSetLfoPitchDepth(slot, lfoPitchDepth);                             // 40022288
        }
        const std::int32_t lfoVolSpeed = chan->lfoVolSpeed;  // 40022278/90
        const std::int32_t lfoVolDepth = chan->lfoVolDepth;  // 40022294
        if (lfoVolSpeed + lfoVolDepth != 0) {                // 4002229c beql
            Sg2SlotSetLfoVolSpeed(slot, lfoVolSpeed);        // 400222a4
            Sg2SlotSetLfoVolDepth(slot, lfoVolDepth);        // 400222b0
        }
        if (chan->damper != 0)         // 400222bc beql
            Sg2SlotSetDumperOn(slot);  // 400222c4
        // 400222D8 `slti s1,s0,24` (the beq's delay slot, so it always runs) and
        // `xori a0,s1,1` -- the SPU2 core / bit split, reused by the key-on below.
        const bool lowBank = slot < 24;  // 400222d8
        const std::int32_t bankIdx = lowBank ? 0 : 1;
        const std::int32_t bit = 1 << (lowBank ? slot : slot - 24);
        const bool reverbOn =  // 400222d4 / e4
            chan->reverbDepth == 127 || (flags & kSg2SplitReverb) != 0;
        if (reverbOn)
            Sg2SlotSetReverbOnBit(bankIdx, bit);  // 40022300
        else
            Sg2SlotSetReverbOffBit(bankIdx, bit);  // 40022320
        Sg2SlotSetMasTune(slot,                    // 40022338
                          rec->masTune);
        Sg2SlotSetPitch(slot,                               // 40022354
                        chan->note,                         // 40022358
                        transpose,                          // 40022344 sp[208]
                        static_cast<std::int32_t>(sp3[2]),  // 40022348
                        static_cast<std::int32_t>(          // 4002234c lb -- SIGNED
                            *reinterpret_cast<const std::int8_t*>(sp3 + 3)),
                        chan->directPitch);  // 40022350
        Sg2SlotSetMasPan(slot,               // 4002236c
                         rec->masPan);
        std::int32_t pan = chan->pan;
        if (pan >= 128)
            pan = 127;  // 40022380/84 movz
        if (pan <= 0)
            pan = 1;                               // 4002238c/94 movz
        Sg2SlotSetBasePan(slot, pan);              // 40022390
        pan = static_cast<std::int32_t>(sp3[12]);  // 40022398
        if (pan >= 128)
            pan = 127;
        if (pan <= 0)
            pan = 1;
        Sg2SlotSetPan(slot, pan);  // 400223b4
        Sg2SlotSetVolPhase(slot,   // 400223c4
                           static_cast<std::int32_t>(chan->volPhaseL), static_cast<std::int32_t>(chan->volPhaseR));
        Sg2SlotSetMasVol(slot,  // 400223e0
                         rec->masVolL, rec->masVolR);
        std::int64_t prod =  // 400223ec __muldi3
            static_cast<std::int64_t>(chan->volume) * static_cast<std::int64_t>(chan->expression);
        prod *= static_cast<std::int64_t>(  // 400223fc / 40022400
            *::kernel::ps2mem::ps2ptr<const std::uint8_t>(
                static_cast<std::uint32_t>(static_cast<std::uintptr_t>(chan->progChunk) + 1u)));
        prod *= static_cast<std::int64_t>(sp3[11]);                                    // 40022408
        Sg2SlotSetBaseVol(slot, static_cast<std::int32_t>(                             // 40022428
                                    static_cast<std::uint64_t>(prod) / 0x1F417Full));  // 40022418 __udivdi3
        const Sg2Mod* const other = &sg2ModRecBase()[chan->modId];                     // 40022438..4c
        std::int32_t vol;
        if (other->velCount != 0) {  // 40022458 bnel
            vol = static_cast<std::int32_t>(
                *::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(  // 4002246c..74
                    other->velocityTable + static_cast<std::uint32_t>(chan->velocity))));
        } else {
            vol = chan->velocity;  // 40022464
        }
        Sg2SlotSetVol(slot, vol);                        // 40022480
        Sg2SlotSetSsa(slot, ssa);                        // 400224ac / 40022a54
        std::int32_t adsr1 = static_cast<std::int32_t>(  // 400224bc lhu
            *reinterpret_cast<const std::uint16_t*>(sp3 + 6));
        std::int32_t w;
        w = static_cast<std::int32_t>(chan->adsrAttack);
        if (w != 0)
            adsr1 = w | (adsr1 & 0x80FF);  // 400224c0/c4
        w = static_cast<std::int32_t>(chan->adsrDecay);
        if (w != 0)
            adsr1 = w | (adsr1 & 0xFF0F);                // 400224d0/d4
        std::int32_t adsr2 = static_cast<std::int32_t>(  // 400224e0 lhu
            *reinterpret_cast<const std::uint16_t*>(sp3 + 8));
        w = static_cast<std::int32_t>(chan->adsrSustainRate);
        if (w != 0)
            adsr2 = w | (adsr2 & 0x803F);  // 400224e4/e8
        w = static_cast<std::int32_t>(chan->adsrRelease);
        if (w != 0)
            adsr2 = w | (adsr2 & 0xFFE0);    // 400224f4/f8
        Sg2SlotSetAdsr(slot, adsr1, adsr2);  // 400224fc
        Sg2SlotSetKeyOnBit(bankIdx, bit);    // 40022518
    };

    for (;;) {
        const bool inRange =  // 40022118..40022140
            !(key < static_cast<std::int32_t>(split[0])) && !(static_cast<std::int32_t>(split[1]) < key);
        bool play = true;
        if (!inRange) {
            if (count != 255)
                play = false;  // 40022144 bne -> 4002252c
        }
        if (play) {
            if (split[13] == 255)
                return;                                          // 40022154 beq
            const std::int32_t ssa = static_cast<std::int32_t>(  // 4002249c / 400226d8
                (static_cast<std::uint32_t>(*reinterpret_cast<const std::uint16_t*>(split + 4)) << rec->vabType) +
                static_cast<std::uint32_t>(rec->vabBdAddr));
            bool allocate = true;
            if (poltament) {
                // 400226F4: look for a voice already playing this class/ch/ssa/note.
                const std::int32_t found = Sg2SlotFindSlotClassChSsaBaseNote(slots, rec->slotClass, ch, ssa,
                                                                             static_cast<std::int32_t>(split[2]));
                if (found > 0) {                                     // 400226fc blezl
                    Sg2SlotSetPoltamentParam(slots[0],               // 4002271c
                                             chan->note,             // 40022710
                                             chan->portamentoTime);  // 40022704 lwc1 f12
                    allocate = false;                                // 40022724 -> 40022ad4
                }
            }
            if (allocate) {
                const std::int32_t mode =  // 40022168 / 40022734
                    rec->core;
                std::int32_t slot = Sg2SlotFreeSearch(mode);  // 4002216c
                if (slot == -1) {                             // 40022178
                    slot = Sg2SlotSearchParamOlder1(mode, 1,  // 40022190
                                                    rec->slotClass, ch);
                    if (slot == -1)                              // 4002219c
                        slot = Sg2SlotSearchTypeOlder(mode, 1);  // 400221a8
                }
                Sg2SlotSetBasicParam(1, slot,         // 400221d0
                                     rec->slotClass,  // 400221d4
                                     rec->vab,        // 400221cc
                                     ch, 0);          // 400221b8 / c8
                applySlot(slot, split, ssa);
                if (!loopFlag)
                    return;  // 40022520 / 40022ac8
            }
        }
        ++idx;  // 4002252c / 40022ad4
        if (last < idx)
            return;   // 40022530 slt
        split += 16;  // 40022538 (delay)
    }
}

// Exact port of sg2ModCcIgnore (PREVIEW KERNEL 0x40023C20)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCcIgnore is hookable
// TWO instructions (0x40023C20..0x40023C27; the
// dispatcher 0x40023C28 opens there).
//   40023c20 jr ra / 40023c24 nop        ; plain nop -> void
// The default slot: 102 of the 128 controllers land here.  Empty IS faithful.
inline void sg2ModCcIgnore() {
    AOM_MOD_HOOK(sg2ModCcIgnore);
}

// Exact port of sg2ModCc00 (PREVIEW KERNEL 0x40023188)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc00 is hookable
// 14 instructions (0x40023188..0x400231C0;
inline void sg2ModCc00() {
    AOM_MOD_HOOK(sg2ModCc00);
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    rec->midiCh[ev[0] & 0x0Fu].bankSelect = static_cast<std::int32_t>(ev[2]);
}

// Exact port of sg2ModCc07 (PREVIEW KERNEL 0x400236B8)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc07 is hookable
// 14 instructions (0x400236B8..0x400236F0;
inline void sg2ModCc07() {
    AOM_MOD_HOOK(sg2ModCc07);
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    rec->midiCh[ev[0] & 0x0Fu].volume = static_cast<std::int32_t>(ev[2]);
}

// Exact port of sg2ModCc10 (PREVIEW KERNEL 0x400236F0)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc10 is hookable
// 14 instructions (0x400236F0..0x40023728;
inline void sg2ModCc10() {
    AOM_MOD_HOOK(sg2ModCc10);
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    rec->midiCh[ev[0] & 0x0Fu].pan = static_cast<std::int32_t>(ev[2]);
}

// Exact port of sg2ModCc11 (PREVIEW KERNEL 0x40023728)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc11 is hookable
// 14 instructions (0x40023728..0x40023760;
inline void sg2ModCc11() {
    AOM_MOD_HOOK(sg2ModCc11);
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    rec->midiCh[ev[0] & 0x0Fu].expression = static_cast<std::int32_t>(ev[2]);
}

// Exact port of sg2ModCc65 (PREVIEW KERNEL 0x400237F8)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc65 is hookable
// 14 instructions (0x400237F8..0x40023830;
inline void sg2ModCc65() {
    AOM_MOD_HOOK(sg2ModCc65);
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    rec->midiCh[ev[0] & 0x0Fu].portamento = static_cast<std::int32_t>(ev[2]);
}

// Exact port of sg2ModCc91 (PREVIEW KERNEL 0x40023990)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc91 is hookable
// 14 instructions (0x40023990..0x400239C8;
inline void sg2ModCc91() {
    AOM_MOD_HOOK(sg2ModCc91);
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    rec->midiCh[ev[0] & 0x0Fu].reverbDepth = static_cast<std::int32_t>(ev[2]);
}

// Exact port of sg2ModCc98 (PREVIEW KERNEL 0x40023A70)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc98 is hookable
// 14 instructions (0x40023A70..0x40023AA8;
inline void sg2ModCc98() {
    AOM_MOD_HOOK(sg2ModCc98);
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    rec->midiCh[ev[0] & 0x0Fu].nrpnLsb = static_cast<std::int8_t>(ev[2]);
}

// Exact port of sg2ModCc99 (PREVIEW KERNEL 0x40023AA8)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc99 is hookable
// 14 instructions (0x40023AA8..0x40023AE0;
inline void sg2ModCc99() {
    AOM_MOD_HOOK(sg2ModCc99);
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    rec->midiCh[ev[0] & 0x0Fu].nrpnMsb = static_cast<std::int8_t>(ev[2]);
}

// Exact port of sg2ModCc32 (PREVIEW KERNEL 0x40023760)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc32 is hookable
// TWO instructions (0x40023760..0x40023768; the next
inline void sg2ModCc32() {
    AOM_MOD_HOOK(sg2ModCc32);
}

// Exact port of sg2ModCc38 (PREVIEW KERNEL 0x40023768)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc38 is hookable
// TWO instructions (0x40023768..0x40023770; the next
inline void sg2ModCc38() {
    AOM_MOD_HOOK(sg2ModCc38);
}

// Exact port of sg2ModCc84 (PREVIEW KERNEL 0x40023988)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc84 is hookable
// TWO instructions (0x40023988..0x40023990; the next
inline void sg2ModCc84() {
    AOM_MOD_HOOK(sg2ModCc84);
}

// Exact port of sg2ModCc93 (PREVIEW KERNEL 0x40023A68)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc93 is hookable
// TWO instructions (0x40023A68..0x40023A70; the next
inline void sg2ModCc93() {
    AOM_MOD_HOOK(sg2ModCc93);
}

// Exact port of sg2ModCc01 (PREVIEW KERNEL 0x400231C0)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc01 is hookable
// 40 instructions (0x400231C0..0x40023260;
inline void sg2ModCc01() {
    AOM_MOD_HOOK(sg2ModCc01);
    std::int32_t slots[48];
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    const std::uint8_t* ev = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    const std::int32_t ch = static_cast<std::int32_t>(ev[0] & 0x0Fu);
    rec->midiCh[ch].lfoPitchDepth = static_cast<std::int32_t>(ev[2]);
    const std::int32_t n = Sg2SlotFindSlotClassCh(slots, rec->slotClass, ch);
    for (std::int32_t i = n - 1; i >= 0; --i) {
        ev = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
        Sg2SlotSetLfoPitchDepth(slots[i], static_cast<std::int32_t>(ev[2]));
    }
}

// Exact port of sg2ModCc02 (PREVIEW KERNEL 0x40023260)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc02 is hookable
// 40 instructions (0x40023260..0x40023300;
inline void sg2ModCc02() {
    AOM_MOD_HOOK(sg2ModCc02);
    std::int32_t slots[48];
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    const std::uint8_t* ev = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    const std::int32_t ch = static_cast<std::int32_t>(ev[0] & 0x0Fu);
    rec->midiCh[ch].lfoPitchSpeed = static_cast<std::int32_t>(ev[2]);
    const std::int32_t n = Sg2SlotFindSlotClassCh(slots, rec->slotClass, ch);
    for (std::int32_t i = n - 1; i >= 0; --i) {
        ev = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
        Sg2SlotSetLfoPitchSpeed(slots[i], static_cast<std::int32_t>(ev[2]));
    }
}

// Exact port of sg2ModCc03 (PREVIEW KERNEL 0x40023300)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc03 is hookable
// 40 instructions (0x40023300..0x400233A0;
inline void sg2ModCc03() {
    AOM_MOD_HOOK(sg2ModCc03);
    std::int32_t slots[48];
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    const std::uint8_t* ev = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    const std::int32_t ch = static_cast<std::int32_t>(ev[0] & 0x0Fu);
    rec->midiCh[ch].lfoVolDepth = static_cast<std::int32_t>(ev[2]);
    const std::int32_t n = Sg2SlotFindSlotClassCh(slots, rec->slotClass, ch);
    for (std::int32_t i = n - 1; i >= 0; --i) {
        ev = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
        Sg2SlotSetLfoVolDepth(slots[i], static_cast<std::int32_t>(ev[2]));
    }
}

// Exact port of sg2ModCc04 (PREVIEW KERNEL 0x400233A0)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc04 is hookable
// 42 instructions (0x400233A0..0x40023448;
inline void sg2ModCc04() {
    AOM_MOD_HOOK(sg2ModCc04);
    std::int32_t slots[48];
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    const std::uint8_t* ev = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    const std::int32_t ch = static_cast<std::int32_t>(ev[0] & 0x0Fu);
    // 400233CC `addiu a3,a3,4` -- this one indexes from rec + 4, so its store
    // lands four bytes further on than the same instruction in controllers 1..3.
    rec->midiCh[ch].lfoVolSpeed = static_cast<std::int32_t>(ev[2]);
    const std::int32_t n = Sg2SlotFindSlotClassCh(slots, rec->slotClass, ch);
    for (std::int32_t i = n - 1; i >= 0; --i) {
        ev = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
        Sg2SlotSetLfoVolSpeed(slots[i], static_cast<std::int32_t>(ev[2]));
    }
}

// Exact port of sg2ModCc05 (PREVIEW KERNEL 0x40023448)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc05 is hookable
// TWENTY-EIGHT instructions
inline void sg2ModCc05() {
    AOM_MOD_HOOK(sg2ModCc05);
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    rec->midiCh[ev[0] & 0x0Fu].portamentoTime = static_cast<float>(static_cast<double>(ev[2]) / 12.0);
}

// Exact port of sg2ModCc64 (PREVIEW KERNEL 0x40023770)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc64 is hookable
// THIRTY-FOUR instructions
inline void sg2ModCc64() {
    AOM_MOD_HOOK(sg2ModCc64);
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    const std::int32_t ch = static_cast<std::int32_t>(ev[0] & 0x0Fu);  // 40023790
    if (static_cast<std::uint32_t>(ev[2]) < 126u) {                    // 40023788 sltiu
        Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(          // 4002379c
            sg2ModCurrentRec());
        rec->midiCh[ch].damper = 0;  // 400237b4
        Sg2SlotSetDumperOff(         // 400237bc j
            rec->slotClass, ch);     // 400237b8/b0
        return;
    }
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(  // 400237d0
        sg2ModCurrentRec());
    rec->midiCh[ch].damper = 1;  // 400237e8
}

// Exact port of sg2ModCc70 (PREVIEW KERNEL 0x40023830)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc70 is hookable
// TWENTY instructions
inline void sg2ModCc70() {
    AOM_MOD_HOOK(sg2ModCc70);
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    std::int32_t v = (static_cast<std::int32_t>(ev[2]) << 1) - 128;  // 40023848/4c
    if (v < 0)
        v |= 0x100;                                                              // 40023858/60 movn
    v = (v << 6) & 0x7FC0;                                                       // 40023868/70
    rec->midiCh[ev[0] & 0x0Fu].adsrSustainRate = static_cast<std::uint16_t>(v);  // 4002387c sh
}

// Exact port of sg2ModCc71 (PREVIEW KERNEL 0x40023880)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc71 is hookable
// TWENTY-TWO instructions
inline void sg2ModCc71() {
    AOM_MOD_HOOK(sg2ModCc71);
    std::uint8_t* ev = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    const std::int32_t ch = static_cast<std::int32_t>(ev[0] & 0x0Fu);  // 4002389c
    if (static_cast<std::uint32_t>(ev[2]) >= 16u) {                    // 40023894 sltiu
        ev[2] = 15;                                                    // 400238a4 sb
        ev = reinterpret_cast<std::uint8_t*>(                          // 400238a8 re-read
            static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    }
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    rec->midiCh[ch].adsrDecay =  // 400238d4 sh
        static_cast<std::uint16_t>((static_cast<std::int32_t>(ev[2]) << 1) & 0x00F0);
}

// Exact port of sg2ModCc72 (PREVIEW KERNEL 0x400238D8)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc72 is hookable
// TWENTY-TWO instructions
inline void sg2ModCc72() {
    AOM_MOD_HOOK(sg2ModCc72);
    std::uint8_t* ev = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    const std::int32_t ch = static_cast<std::int32_t>(ev[0] & 0x0Fu);  // 400238f4
    if (static_cast<std::uint32_t>(ev[2]) >= 32u) {                    // 400238ec sltiu
        ev[2] = 31;                                                    // 400238fc sb
        ev = reinterpret_cast<std::uint8_t*>(                          // 40023900 re-read
            static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    }
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    rec->midiCh[ch].adsrRelease =  // 4002392c sh
        static_cast<std::uint16_t>((static_cast<std::int32_t>(ev[2]) >> 2) & 0x001F);
}

// Exact port of sg2ModCc73 (PREVIEW KERNEL 0x40023930)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc73 is hookable
// TWENTY-TWO instructions
inline void sg2ModCc73() {
    AOM_MOD_HOOK(sg2ModCc73);
    std::uint8_t* ev = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    const std::int32_t ch = static_cast<std::int32_t>(ev[0] & 0x0Fu);  // 40023944
    if (*reinterpret_cast<const std::int8_t*>(ev + 2) < 0) {           // 40023940/48 lb/bgez
        ev[2] = 127;                                                   // 40023954 sb
        ev = reinterpret_cast<std::uint8_t*>(                          // 40023958 re-read
            static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    }
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    rec->midiCh[ch].adsrAttack =  // 40023980 sh
        static_cast<std::uint16_t>((static_cast<std::int32_t>(ev[2]) << 8) & 0x7F00);
}

// Exact port of sg2ModCc92 (PREVIEW KERNEL 0x400239C8)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc92 is hookable
// FORTY instructions
inline void sg2ModCc92() {
    AOM_MOD_HOOK(sg2ModCc92);
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    const std::int32_t ch = static_cast<std::int32_t>(ev[0] & 0x0Fu);  // 400239e4
    std::int16_t lo;
    std::int16_t hi;
    if (static_cast<std::uint32_t>(ev[2]) >= 4u) {  // 400239dc sltiu
        lo = -1;
        hi = -1;              // 400239ec/f4
    } else if (ev[2] == 2) {  // 400239fc
        lo = 1;
        hi = -1;              // 40023a10 / 40023a30
    } else if (ev[2] == 1) {  // 40023a18
        lo = -1;
        hi = 1;  // 40023a2c / 40023a24
    } else {     // 0 or 3
        lo = 1;
        hi = 1;  // 40023a1c / 40023a30
    }
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    rec->midiCh[ch].volPhaseL = lo;  // 40023a50 sh
    rec->midiCh[ch].volPhaseR = hi;  // 40023a5c sh
}

// Exact port of sg2ModCc120 (PREVIEW KERNEL 0x40023AE0)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc120 is hookable
// FORTY-TWO instructions
inline void sg2ModCc120() {
    AOM_MOD_HOOK(sg2ModCc120);
    std::int32_t slots[48];
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    const std::int32_t n = Sg2SlotFindSlotClassCh(slots,                                      // 40023b10
                                                  rec->slotClass,                             // 40023b0c
                                                  static_cast<std::int32_t>(ev[0] & 0x0Fu));  // 40023b14
    for (std::int32_t i = n - 1; i >= 0; --i) {                                               // 40023b1c bltz
        Sg2SlotSetAdsr(slots[i], 0, 8);                                                       // 40023b34
        const std::int32_t s = slots[i];                                                      // 40023b3c re-read
        const bool low = s < 24;                                                              // 40023b44 slti
        Sg2SlotSetKeyOffBit(low ? 0 : 1, 1 << (low ? s : s - 24));                            // 40023b5c
    }
}

// Exact port of sg2ModCc123 (PREVIEW KERNEL 0x40023B88)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc123 is hookable
// THIRTY-EIGHT instructions
inline void sg2ModCc123() {
    AOM_MOD_HOOK(sg2ModCc123);
    std::int32_t slots[48];
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());
    const std::int32_t n = Sg2SlotFindSlotClassCh(slots,                                      // 40023bb8
                                                  rec->slotClass,                             // 40023bb4
                                                  static_cast<std::int32_t>(ev[0] & 0x0Fu));  // 40023bbc
    for (std::int32_t i = n - 1; i >= 0; --i) {                                               // 40023bc4 bltz
        const std::int32_t s = slots[i];                                                      // 40023bd4
        const bool low = s < 24;                                                              // 40023bdc slti
        Sg2SlotSetKeyOffBit(low ? 0 : 1, 1 << (low ? s : s - 24));                            // 40023bf4
    }
}

// Exact port of sg2ModCc06 (PREVIEW KERNEL 0x400234B8)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModCc06 is hookable
// ONE HUNDRED AND TWENTY-EIGHT instructions
inline void sg2ModCc06() {
    AOM_MOD_HOOK(sg2ModCc06);
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));  // 400234c0
    Sg2Mod* const rec = ::kernel::ps2mem::ps2ptr<Sg2Mod>(sg2ModCurrentRec());                      // 400234d0
    Sg2ModMidiCh* const chan = &rec->midiCh[ev[0] & 0x0Fu];                                        // 400234f8
    chan->dataEntryMsb = static_cast<std::int8_t>(ev[2]);                                          // 400234f4 sb
    const std::int32_t sel = chan->nrpnMsb;                                                        // 400234fc lb
    const std::int32_t data = chan->dataEntryMsb;                                                  // lb, SIGNED
    if (sel == 2) {                                                                                // 40023520
        if (chan->nrpnLsb != 0)
            return;                                                    // 40023684
        Sg2ModSetParam(*::kernel::ps2mem::ps2ptr<const std::int32_t>(  // 400236a4 j
                           static_cast<std::uint32_t>(cell::kernel::sg2ModCurrentId)),
                       kSg2ModParamCore, data, 0);
        return;
    }
    if (sel != 0 && sel != 1)
        return;                              // 40023500/10/18
    const std::int32_t core = sel;           // 40023578 / 40023620
    const std::int32_t sub = chan->nrpnLsb;  // 40023530 / 400235d8 lb
    switch (sub) {
    case kSg2NrpnEffectType:
        Sg2DspEffectSetType(core, data);
        break;  // 40023580 / 40023628
    case kSg2NrpnEffectDepth:
        Sg2DspEffectSetDepth(core, data);
        break;  // 40023590 / 40023638
    case kSg2NrpnEffectDelay:
        Sg2DspEffectSetDelay(core, data);
        break;  // 400235a4 / 4002364c
    case kSg2NrpnEffectFeedBack:
        Sg2DspEffectSetFeedBack(core, data);
        break;  // 400235bc / 40023664
    case kSg2NrpnEffectChange:
        Sg2DspEffectChange(core);
        break;  // 400235cc / 40023674
    default:
        break;  // -> 400236b0
    }
}

// Exact port of sg2ModEvControlChange (PREVIEW KERNEL 0x40023C28)
// Name invented: not in the binary
// UPGRADED: mods -- sg2ModEvControlChange is hookable
// FOURTEEN instructions
inline void sg2ModEvControlChange() {
    AOM_MOD_HOOK(sg2ModEvControlChange);
    const std::uint8_t* const ev =
        reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(sg2ModCurrentEvent()));  // 40023c34
    switch (static_cast<std::int32_t>(ev[1])) {  // 40023c38 / 40023c4c
    case kSg2CcBankSelect:
        sg2ModCc00();
        return;
    case kSg2CcLfoPitchDepth:
        sg2ModCc01();
        return;
    case kSg2CcLfoPitchSpeed:
        sg2ModCc02();
        return;
    case kSg2CcLfoVolDepth:
        sg2ModCc03();
        return;
    case kSg2CcLfoVolSpeed:
        sg2ModCc04();
        return;
    case kSg2CcPortamentoTime:
        sg2ModCc05();
        return;
    case kSg2CcDataEntryMsb:
        sg2ModCc06();
        return;
    case kSg2CcVolume:
        sg2ModCc07();
        return;
    case kSg2CcPan:
        sg2ModCc10();
        return;
    case kSg2CcExpression:
        sg2ModCc11();
        return;
    case kSg2CcBankSelectLsb:
        sg2ModCc32();
        return;
    case kSg2CcDataEntryLsb:
        sg2ModCc38();
        return;
    case kSg2CcDamper:
        sg2ModCc64();
        return;
    case kSg2CcPortamento:
        sg2ModCc65();
        return;
    case kSg2CcAdsrSustainRate:
        sg2ModCc70();
        return;
    case kSg2CcAdsrDecay:
        sg2ModCc71();
        return;
    case kSg2CcAdsrRelease:
        sg2ModCc72();
        return;
    case kSg2CcAdsrAttack:
        sg2ModCc73();
        return;
    case kSg2CcPortamentoControl:
        sg2ModCc84();
        return;
    case kSg2CcReverbDepth:
        sg2ModCc91();
        return;
    case kSg2CcVolPhase:
        sg2ModCc92();
        return;
    case kSg2CcChorusDepth:
        sg2ModCc93();
        return;
    case kSg2CcNrpnLsb:
        sg2ModCc98();
        return;
    case kSg2CcNrpnMsb:
        sg2ModCc99();
        return;
    case kSg2CcAllSoundOff:
        sg2ModCc120();
        return;
    case kSg2CcAllNotesOff:
        sg2ModCc123();
        return;
    default:
        sg2ModCcIgnore();
        return;  // 102 of the 128 slots, plus the >= 128 arm
    }
}

// Exact port of Sg2ModTickProc (PREVIEW KERNEL 0x40020900)
// UPGRADED: mods -- Sg2ModTickProc is hookable
// TWO HUNDRED AND THIRTY-FOUR
inline void Sg2ModTickProc() {
    AOM_MOD_HOOK(Sg2ModTickProc);
    struct Entry {
        void (*fn)();
        std::int32_t len;
    };
    static const Entry kTableA[15] = {
        // 0x400338C8, index = first >> 4
        {&sg2ModEvIgnore, 1},          {&sg2ModEvIgnore, 1}, {&sg2ModEvIgnore, 1}, {&sg2ModEvMeta, 1},
        {&sg2ModEvIgnore, 1},          {&sg2ModEvIgnore, 1}, {&sg2ModEvIgnore, 1}, {&sg2ModEvMeta, 1},
        {&sg2ModEvNoteOff, 3},          // 0x8x note off
        {&sg2ModEvNoteOn, 3},           // 0x9x note on
        {&sg2ModEvSeNoteOn, 4},         // 0xAx SE note on -- FOUR bytes, not three
        {&sg2ModEvControlChange, 3},    // 0xBx control change
        {&sg2ModEvProgramChange, 2},    // 0xCx program change
        {&sg2ModEvChannelPressure, 2},  // 0xDx channel pressure
        {&sg2ModEvPitchBend, 3},        // 0xEx pitch bend
    };
    static const Entry kTableB[16] = {
        // 0x40033940, index = first & 0x0F
        {&sg2ModEvSysEx, 256},  // 0xF0 SysEx
        {&sg2ModEvIgnore, 1},  {&sg2ModEvSongPos, 3}, {&sg2ModEvSongSelect, 2}, {&sg2ModEvSysF4, 1},
        {&sg2ModEvSysF5, 2},   {&sg2ModEvIgnore, 1},  {&sg2ModEvIgnore, 1},     {&sg2ModEvIgnore, 1},
        {&sg2ModEvIgnore, 1},  {&sg2ModEvIgnore, 1},  {&sg2ModEvIgnore, 1},     {&sg2ModEvIgnore, 1},
        {&sg2ModEvIgnore, 1},  {&sg2ModEvIgnore, 1},  {&sg2ModEvMeta, 3},  // 0xFF meta
    };
    iosDI();  // 40020930
    std::int32_t* const idCell = &sg2ModCurrentId();
    std::uint32_t* const evCell = &sg2ModCurrentEvent();
    std::uint32_t* const recCell = &sg2ModCurrentRec();
    *idCell = 0;  // 40020940
    for (;;) {
        Sg2Mod* const rec = &sg2ModRecBase()[*idCell];  // 40020954..68
        std::uint8_t* const ring = rec->midiBuf;        // 4002096c
        std::uint8_t* const buf = rec->eventBuf;        // 40020970
        std::int32_t* const wr = &rec->midiBufWr;
        std::int32_t* const rd = &rec->midiBufRd;
        std::int32_t* const cnt = &rec->eventLen;
        *evCell = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(buf));
        *recCell = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(rec));
        while (*wr != *rd) {                  // 40020980 / 40020ae0
            const std::int32_t at = *rd;      // 400209a0
            const std::uint8_t b = ring[at];  // 400209a8
            *rd = (at + 1) & 0x1FF;           // 400209ac / b8
            if (b < 247) {                    // 400209b0 sltiu 247
                if ((b & 0x80u) != 0u)
                    *cnt = 0;                                    // 400209c0 bltzl
                const std::int32_t c = *cnt;                     // 400209cc
                buf[c] = b;                                      // 400209d8
                *cnt = c + 1;                                    // 400209dc
                const Entry& e = (buf[0] < 240)                  // 400209e4 sltiu 240
                                     ? kTableA[buf[0] >> 4]      // 400209fc..a0c
                                     : kTableB[buf[0] & 0x0Fu];  // 40020a28..a38
                if (!(c + 1 < e.len)) {                          // 40020a10 / a3c slt
                    e.fn();                                      // 40020acc jalr
                    *cnt = 1;                                    // 40020ad4
                }
            } else if (b == 247) {                    // 40020a54 -- 0xF7
                kTableB[buf[0] & 0x0Fu].fn();         // 40020a74 jalr
                *cnt = 1;                             // 40020a80
            } else {                                  // 0xF8..0xFF
                *cnt = 0;                             // 40020a8c bltzl, always
                buf[0] = b;                           // 40020ab4 (count is 0)
                *cnt = 1;                             // 40020ac0
                const Entry& e = kTableB[b & 0x0Fu];  // 40020a98..aa8
                if (!(1 < e.len)) {                   // 40020ab8 slt
                    e.fn();                           // 40020acc jalr
                    *cnt = 1;                         // 40020ad4
                }
            }
        }
        // 40020AE8: drop the record's slot class when no voice still holds it.
        Sg2Mod* cur = ::kernel::ps2mem::ps2ptr<Sg2Mod>(*recCell);
        if (cur->closePending != 0) {                              // 40020af4
            if (Sg2SlotCheckSlotClass(cur->slotClass) == 0) {      // 40020afc / 40020b00
                cur = ::kernel::ps2mem::ps2ptr<Sg2Mod>(*recCell);  // 40020b0c
                cur->vab = -1;                                     // 40020b14
                cur->closePending = 0;                             // 40020b18
            }
        }
        // 40020B20: one fade step on the master volume pair, clamped at its target.
        Sg2Mod* const t = ::kernel::ps2mem::ps2ptr<Sg2Mod>(*recCell);
        if (t->fadeActive != 0) {  // 40020b24
            const std::int32_t stepL = t->fadeStepL;
            const std::int32_t stepR = t->fadeStepR;
            const std::int32_t absL = (stepL < 0) ? -stepL : stepL;   // 40020b38/40
            const std::int32_t absR = (stepR < 0) ? -stepR : stepR;   // 40020b48/50
            const std::int32_t lead = (absR < absL) ? stepL : stepR;  // 40020b54/64 movz
            std::int32_t* const volL = &t->masVolL;
            std::int32_t* const volR = &t->masVolR;
            *volL = *volL + stepL;  // 40020b5c/70
            *volR = *volR + stepR;  // 40020b60/68
            const std::int32_t tgtL = t->fadeTargetL;
            if (lead > 0) {
                if (!(*volL < tgtL))
                    *volL = tgtL;
            }  // 40020b6c..b84
            else if (lead < 0) {
                if (!(tgtL < *volL))
                    *volL = tgtL;
            }  // 40020b8c..ba0
            const std::int32_t tgtR = t->fadeTargetR;
            if (lead > 0) {
                if (!(*volR < tgtR))
                    *volR = tgtR;
            }  // 40020bb0..bc4
            else if (lead < 0) {
                if (!(tgtR < *volR))
                    *volR = tgtR;
            }  // 40020bcc..be4
            if (*volL == tgtL && *volR == tgtR)  // 40020c04 / c14
                t->fadeActive = 0;               // 40020c18 (beql)
        }
        const std::int32_t next = *idCell + 1;  // 40020c2c
        *idCell = next;                         // 40020c38
        if (static_cast<std::uint32_t>(next) >= 32u)
            break;  // 40020c30 sltiu
    }
    iosEI();  // 40020c6c
}

inline constexpr std::uint32_t kSg2SepRecStride = 80u;

// Exact port of Sg2SepAllStopSndOff (PREVIEW KERNEL 0x40024F68)
// UPGRADED: mods -- Sg2SepAllStopSndOff is hookable
// SIXTEEN instructions
inline int32_t Sg2SepAllStopSndOff() {
    AOM_MOD_HOOK(Sg2SepAllStopSndOff);
    for (std::int32_t i = 0; i < 32; ++i)
        Sg2SepStopSndOff(i);  // 40024f80 jal
    return 0;                 // 40024f98
}

// Exact port of Sg2SepCheckSndOn (PREVIEW KERNEL 0x40024FD8)
// UPGRADED: mods -- Sg2SepCheckSndOn is hookable
// SIXTEEN instructions
inline int32_t Sg2SepCheckSndOn(int32_t id) {
    AOM_MOD_HOOK(Sg2SepCheckSndOn, id);
    if (static_cast<std::uint32_t>(id) >= 32u)
        return 0;                               // sltiu a0,32
    Sg2ModCheckSndOn(sg2SepRecBase()[id].mod);  // lw a0,5392(a0)
    return 0;                                   // 4002500c -- see above
}

// Exact port of Sg2SepCont (PREVIEW KERNEL 0x40024E40)
// UPGRADED: mods -- Sg2SepCont is hookable
// FORTY-SIX instructions
inline int32_t Sg2SepCont(int32_t id) {
    AOM_MOD_HOOK(Sg2SepCont, id);
    if (static_cast<std::uint32_t>(id) >= 32u)
        return 0;  // sltiu a0,32
    Sg2Sep* const rec = &sg2SepRecBase()[id];
    const std::int32_t st = rec->status;
    if (static_cast<std::uint32_t>(st - 3) >= 2u)
        return 0;  // addiu -3 / sltiu 2
    iosDI();       // 40024e8c jal DIntr
    const std::int32_t mod = rec->mod;
    Sg2ModSetParam(mod, kSg2ModParamSoundPause, 0, 0);  // 40024ea8
    Sg2ModSetParam(mod, kSg2ModParamSoundMute, 0, 0);   // 40024ebc
    rec->status =                                       // 40024ecc sw v1,0(s2)
        rec->pausedStatus;
    iosEI();  // 40024ed0 jal EIntr
    return 0;
}

// Exact port of Sg2SepInit (PREVIEW KERNEL 0x400255B0):
// UPGRADED: mods -- Sg2SepInit is hookable
inline int32_t Sg2SepInit() {
    AOM_MOD_HOOK(Sg2SepInit);
    Sg2Sep* rec = sg2SepRecBase();
    for (std::int32_t i = 0; i < 32; ++i) {     // s1 = 31 ; bgez
        std::memset(rec, 0, kSg2SepRecStride);  // jal memset
        rec->status = 0;
        rec->seqIdx = -1;
        rec->seqFlags = -1;
        rec->vab = -1;
        ++rec;
    }
    sg2SepOpenCursor() = 1;  // sw v0,7936(v1)
    Sg2CtrlEntryTickProcById(1, ::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::kernel::Sg2SepTickProc));  // Sg2SepTickProc, 4002562c
    return 0;
}

// Exact port of Sg2SepMasterVol (PREVIEW KERNEL 0x40025270)
// UPGRADED: mods -- Sg2SepMasterVol is hookable
// THIRTY-NINE instructions
inline int32_t Sg2SepMasterVol(int32_t vabId, int32_t vol) {
    AOM_MOD_HOOK(Sg2SepMasterVol, vabId, vol);
    if (vab_check_alive(vabId) == 0)
        return -1;                    // 40025294 / 400252a0
    vab_set_semastervol(vabId, vol);  // 400252a8 (v0 discarded)
    Sg2Sep* rec = sg2SepRecBase();
    for (std::int32_t i = 0; i < 32; ++i) {  // s1 = 31 ; bgez
        if (rec->vab == vabId) {
            Sg2ModSetParam(rec->mod, kSg2ModParamSeMasterVol, vol, 0);  // 400252d8
        }
        ++rec;  // addiu s0,s0,80
    }
    return vol;  // 400252ec
}

inline std::int32_t Sg2SepMidiOut(std::int32_t port, std::int32_t count, const std::uint8_t* data) {
    if (static_cast<std::uint32_t>(port) >= 32u)
        return -1;  // sltiu a0,32
    const Sg2Sep* const rec = &sg2SepRecBase()[port];
    const std::int32_t state = rec->status;
    if (state == 0 || state == 2)
        return -1;  // both arms jump to the -1
    std::int32_t* idx = &sg2SepCmdRingIdx();
    std::uint8_t* ring =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::kernel::sg2SepCmdRing));
    const std::int32_t at = *idx;
    ring[at] = *reinterpret_cast<const std::uint8_t*>(&rec->mod);  // lbu a1,16(a0)
    ring[at + 1] = static_cast<std::uint8_t>(count);
    *idx = at + 2;
    for (std::int32_t n = count; n != 0; --n) {
        const std::int32_t j = *idx;
        ring[j] = *data++;
        *idx = j + 1;
    }
    return 0;
}

// Exact port of Sg2SepPause (PREVIEW KERNEL 0x40024D68)
// UPGRADED: mods -- Sg2SepPause is hookable
// FIFTY-THREE instructions
inline int32_t Sg2SepPause(int32_t id, int32_t mute) {
    AOM_MOD_HOOK(Sg2SepPause, id, mute);
    if (static_cast<std::uint32_t>(id) >= 32u)
        return 0;  // sltiu a0,32
    Sg2Sep* const rec = &sg2SepRecBase()[id];
    const std::int32_t st = rec->status;
    if (static_cast<std::uint32_t>(st - 1) >= 2u)
        return 0;        // addiu -1 / sltiu 2
    iosDI();             // 40024dbc jal DIntr
    rec->pausedStatus =  // 40024dd4 sw v0,4(s1)
        rec->status;
    const std::int32_t mod = rec->mod;
    Sg2ModSetParam(mod, kSg2ModParamSoundPause, 1, 0);    // 40024de0
    Sg2ModSetParam(mod, kSg2ModParamSoundMute, mute, 0);  // 40024df4
    rec->status = (mute != 0) ? 3 : 4;                    // 40024e0c
    iosEI();                                              // 40024e10 jal EIntr
    return 0;
}

// Exact port of Sg2SepPlay (PREVIEW KERNEL 0x400249C8)
// UPGRADED: mods -- Sg2SepPlay is hookable
// SIX instructions
inline int32_t Sg2SepPlay(int32_t vabId, int32_t seqIdx, int32_t flags, int32_t limit) {
    AOM_MOD_HOOK(Sg2SepPlay, vabId, seqIdx, flags, limit);
    return Sg2SepPlaySelectCore(vabId, seqIdx, flags, limit, 2);  // j + t0 = 2
}

// Exact port of Sg2SepLimitVoices (PREVIEW KERNEL 0x400248C0)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2SepLimitVoices is hookable
inline void Sg2SepLimitVoices(int32_t vabId, int32_t seqIdx, int32_t flags, int32_t limit) {
    AOM_MOD_HOOK(Sg2SepLimitVoices, vabId, seqIdx, flags, limit);
    std::int32_t idx[32];
    std::uint32_t serial[32];
    std::int32_t n = 0;                      // t2
    for (std::int32_t i = 0; i < 32; ++i) {  // 40024924 slti t0,32
        const Sg2Sep* const rec = &sg2SepRecBase()[i];
        if (rec->vab != vabId)
            continue;
        if (rec->seqIdx != seqIdx)
            continue;
        if (rec->seqFlags != flags)
            continue;
        idx[n] = i;  // 40024914 sw t0,0(t1)
        serial[n] = rec->openStamp;
        ++n;  // 40024910 addiu t2,t2,1
    }
    if (static_cast<std::uint32_t>(limit) >= static_cast<std::uint32_t>(n))
        return;
    std::int32_t best = idx[0];  // 4002493c / 4002494c
    std::uint32_t bestS = serial[0];
    for (std::int32_t k = 1; static_cast<std::uint32_t>(k) < static_cast<std::uint32_t>(n); ++k) {
        if (serial[k] < bestS) {
            best = idx[k];
            bestS = serial[k];
        }  // sltu, UNSIGNED
    }
    Sg2SepStopSndOff(best);             // 40024990 jal
    sg2SepRecBase()[best].seqIdx = -1;  // 400249b4 sw a0,20(v0)
}

inline int32_t Sg2SepPlaySelectCore(int32_t vabId, int32_t seqIdx, int32_t flags, int32_t limit, int32_t core) {
    iosDI();  // 40024a1c jal DIntr
    if (vab_check_alive(vabId) == 0) {
        iosEI();
        return -4;
    }  // 40024a30 / -4 arm
    auto* cursor = &sg2SepOpenCursor();           // 40024a5c
    const std::int32_t start = *cursor;           // 40024a64 lw t0,0(t3)
    std::int32_t slot = -1;                       // 40024a60 t1 = -1
    for (std::int32_t i = 0; i < 32; ++i) {       // 40024ab0 slti a2,32
        const std::int32_t s = (start + i) % 32;  // sra/sll/subu = C %
        Sg2Sep* const r = &sg2SepRecBase()[s];
        if (r->status == 0) {
            r->openStamp = static_cast<std::uint32_t>(start);
            *cursor = start + 1;
            slot = s;
            break;
        }
    }
    if (slot == -1) {
        iosEI();
        return -3;
    }  // 40024ac0 beq t1,s5
    Sg2Sep* const rec = &sg2SepRecBase()[slot];
    if ((flags & 0x10000) != 0) {                         // 40024adc and v0,s2
        Sg2SepSetParam(slot, kSg2SepParamReverb, 1, 0);   // 40024b04 jal
        flags &= static_cast<std::int32_t>(0xFFFEFFFFu);  // 40024b08 and s2,s2,v0
    }
    rec->vab = vabId;                                       // 40024b0c sw s3,12(s0)
    const auto* seq = vab_get_seseq(vabId, seqIdx, flags);  // 40024b18 jal
    rec->seqCursor =                                        // 40024b24 sw v0,64(s0)
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(seq));
    if (seq == nullptr) {
        iosEI();
        return -1;
    }  // 40024b20 bne v0,zero
    const std::int32_t mod = Sg2ModOpenSe(vabId, core);  // 40024b34 jal
    if (mod == -1) {
        iosEI();
        return -2;
    }
    rec->mod = mod;
    rec->seqPosition = 0.0;
    rec->nextEventTicks = 0.0;
    rec->seqBase = rec->seqCursor;
    rec->tickStep = 480.0 / static_cast<double>(Sg2CtrlGetTickMode());  // dpdiv(480.0, litodp(.))
    rec->loopPasses = 0;
    rec->status = 1;
    rec->seqIdx = seqIdx;
    rec->seqFlags = flags;
    rec->pausedStatus = 0;
    if (limit != 0)
        Sg2SepLimitVoices(vabId, seqIdx, flags, limit);     // 40024bac jal
    iosEI();                                                // 40024bbc jal EIntr
    return slot;                                            // 40024bc4 daddu v0,s1
}

inline int32_t Sg2SepSetParam(int32_t id, int32_t param, int32_t value1, int32_t value2) {
    if (static_cast<std::uint32_t>(id) >= 32u)
        return 0;  // sltiu a0,32
    std::int32_t modParam;
    switch (param) {
    case kSg2SepParamMasterVol:
        modParam = kSg2ModParamMasterVol;
        break;  // 400250d8
    case kSg2SepParamMasterPan:
        modParam = kSg2ModParamMasterPan;
        break;  // 40025048 -> tail, a1 kept
    case kSg2SepParamMuteOn:
        modParam = kSg2ModParamSoundMute;
        value1 = 1;
        value2 = 0;
        break;  // 400250f8 a2 = 1, a3 = 0
    case kSg2SepParamMuteOff:
        modParam = kSg2ModParamSoundMute;
        value1 = 0;
        value2 = 0;
        break;  // 40025110 a2 = 0, a3 = 0
    case kSg2SepParamVolFade:
        modParam = kSg2ModParamVolFade;
        break;  // 40025128
    case kSg2SepParamMasterTune:
        modParam = kSg2ModParamMasterTune;
        break;  // 40025130
    case kSg2SepParamVolPhase:
        modParam = kSg2ModParamVolPhase;
        break;  // 40025140
    case kSg2SepParamCore:
        modParam = kSg2ModParamCore;
        break;  // 40025150
    case kSg2SepParamReverb:
        modParam = kSg2ModParamReverb;
        break;  // 40025180
    case kSg2SepParamMasterVolLR:
        modParam = kSg2ModParamMasterVolLR;
        break;  // 400250e8 lui a1,0x0001
    default:
        return 0;  // every other code exits
    }
    Sg2ModSetParam(sg2SepRecBase()[id].mod,  // lw a0,5392(a0)
                   modParam, value1, value2);
    return 0;  // 400251a4
}

// Exact port of Sg2SepStatus (PREVIEW KERNEL 0x40024FA8)
// UPGRADED: mods -- Sg2SepStatus is hookable
// TWELVE instructions
inline int32_t Sg2SepStatus(int32_t id) {
    AOM_MOD_HOOK(Sg2SepStatus, id);
    if (static_cast<std::uint32_t>(id) >= 32u)
        return 0;                       // sltiu a0,32
    return sg2SepRecBase()[id].status;  // lw v0,5376(v0)
}

// UNRECOVERABLE: what the machine actually does on that path depends on the caller's s3,
//   which the disassembly cannot decide.  CHOSEN: take no interrupt action at all (the
//   s3 == 0 arm).  Tie-breaker: the twin at 0x40024CB0 is the same function with the same
//   guard and it branches past the test, so "no interrupt work when nothing is playing" is
//   the intended behaviour and the leak is the accident.  Emitting an unconditional iosEI()
//   here would unbalance the nesting counter on every call against a stopped sequence.
inline int32_t Sg2SepStop(int32_t id) {
    if (static_cast<std::uint32_t>(id) >= 32u)
        return 0;  // sltiu a0,32
    Sg2Sep* const rec = &sg2SepRecBase()[id];
    if (rec->status <= 0)
        return 0;                  // 40024c34 blez
    iosDI();                       // 40024c3c jal DIntr
    rec->vab = -1;                 // 40024c50
    rec->status = kSg2SepStopped;  // 40024c54
    const std::int32_t mod = rec->mod;
    Sg2ModMidiout1(mod, 255);  // 40024c60
    Sg2ModMidiout1(mod, 64);   // 40024c6c
    Sg2ModMidiout1(mod, 247);  // 40024c78  (0xF7 = EOX)
    iosEI();                   // 40024c88 jal EIntr
    return 0;
}

// Exact port of Sg2SepStopSndOff (PREVIEW KERNEL 0x40024cb0)
// UPGRADED: mods -- Sg2SepStopSndOff is hookable
inline int32_t Sg2SepStopSndOff(int32_t id) {
    AOM_MOD_HOOK(Sg2SepStopSndOff, id);
    if (static_cast<std::uint32_t>(id) >= 32u)
        return 0;  // sltiu a0,32
    Sg2Sep* const rec = &sg2SepRecBase()[id];
    if (rec->status <= 0)
        return 0;                  // 40024cec blezl
    iosDI();                       // 40024cf4 jal DIntr
    rec->vab = -1;                 // 40024d08
    rec->status = kSg2SepStopped;  // 40024d0c
    const std::int32_t mod = rec->mod;
    Sg2ModMidiout1(mod, 255);  // 40024d18
    Sg2ModMidiout1(mod, 65);   // 40024d24  <- 0x41, not 0x40
    Sg2ModMidiout1(mod, 247);  // 40024d30
    iosEI();                   // 40024d40 jal EIntr
    return 0;
}

// Exact port of sg2SepEvIgnore (PREVIEW KERNEL 0x40025838)
// Name invented: not in the binary
// UPGRADED: mods -- sg2SepEvIgnore is hookable
// TWO instructions (0x40025838..0x4002583F;
inline void sg2SepEvIgnore(Sg2Sep* rec) {
    AOM_MOD_HOOK(sg2SepEvIgnore, rec);
}

// Exact port of sg2SepEvPolyAftertouch (PREVIEW KERNEL 0x40025840)
// Name invented: not in the binary
// UPGRADED: mods -- sg2SepEvPolyAftertouch is hookable
// FORTY-FOUR instructions
inline void sg2SepEvPolyAftertouch(Sg2Sep* rec) {
    AOM_MOD_HOOK(sg2SepEvPolyAftertouch, rec);
    std::uint32_t* const cursorCell =  // 40025840
        &rec->seqCursor;
    const std::uint8_t* const cur =
        ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(*cursorCell));  // 40025848
    const std::int32_t status =
        static_cast<std::int32_t>(*reinterpret_cast<const std::uint8_t*>(&rec->runningStatus));  // 40025850
    const std::uint8_t b0 = cur[0];                                                              // 40025854
    const std::uint8_t b1 = cur[1];                                                              // 4002586c
    const std::uint8_t b2 = cur[2];                                                              // 40025874
    *cursorCell = static_cast<std::uint32_t>(                                                    // 4002587c
        reinterpret_cast<std::uintptr_t>(cur + 3));
    std::int32_t* const idx = &sg2SepEventRingIdx();
    std::int32_t* const last = &sg2SepEventRingLastStatus();
    std::uint8_t* const ring = &sg2SepEventRing();
    if (*last != status) {                             // 40025878 beq
        *last = status;                                // 40025880
        const std::int32_t at = *idx;                  // 40025890
        ring[at] = static_cast<std::uint8_t>(status);  // 4002589c
        *idx = at + 1;                                 // 400258a8
    }
    const std::int32_t at = *idx;  // 400258c0
    ring[at] = b0;                 // 400258d8
    ring[at + 1] = b1;             // 400258e0
    ring[at + 2] = b2;             // 400258e8
    *idx = at + 3;                 // 400258dc
}

// Exact port of sg2SepEvEndOfTrack (PREVIEW KERNEL 0x40025E58)
// Name invented: not in the binary
// UPGRADED: mods -- sg2SepEvEndOfTrack is hookable
// FORTY-EIGHT instructions
inline void sg2SepEvEndOfTrack(Sg2Sep* rec) {
    AOM_MOD_HOOK(sg2SepEvEndOfTrack, rec);
    const std::int32_t status = rec->runningStatus;  // 40025e60
    if (status != 255)
        return;                        // 40025e64
    std::uint32_t* const cursorCell =  // 40025e68
        &rec->seqCursor;
    const std::uint8_t* const cur =
        ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(*cursorCell));  // 40025e6c
    const std::uint8_t b0 = cur[0];                                                             // 40025e74
    const std::uint8_t b1 = cur[1];                                                             // 40025e84
    *cursorCell = static_cast<std::uint32_t>(                                                   // 40025e7c/e8c
        reinterpret_cast<std::uintptr_t>(cur + 2));
    if (b0 != 47)
        return;                    // 40025e88
    *cursorCell = 0;               // 40025e94
    rec->status = kSg2SepStopped;  // 40025eac
    std::int32_t* const idx = &sg2SepEventRingIdx();
    std::int32_t* const last = &sg2SepEventRingLastStatus();
    std::uint8_t* const ring = &sg2SepEventRing();
    if (*last != status) {                             // 40025ea8 beq
        *last = status;                                // 40025eb0
        const std::int32_t at = *idx;                  // 40025ec0
        ring[at] = static_cast<std::uint8_t>(status);  // 40025ecc
        *idx = at + 1;                                 // 40025ed8
    }
    const std::int32_t at = *idx;  // 40025ef0
    ring[at] = 63;                 // 40025f04 (t0 = 63)
    ring[at + 1] = b1;             // 40025f0c
    *idx = at + 2;                 // 40025f08
}

// Exact port of sg2SepEvControlChange (PREVIEW KERNEL 0x400258F0)
// Name invented: not in the binary
// UPGRADED: mods -- sg2SepEvControlChange is hookable
// THREE HUNDRED AND FORTY-SIX instructions
inline void sg2SepEvControlChange(Sg2Sep* rec) {
    AOM_MOD_HOOK(sg2SepEvControlChange, rec);
    std::uint32_t* const cursorCell =  // 40025904
        &rec->seqCursor;
    const std::uint8_t* const C =
        ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(*cursorCell));  // 40025924
    const std::int32_t cc = static_cast<std::int32_t>(C[0]);                                    // 40025928
    const std::int32_t b1 = static_cast<std::int32_t>(C[1]);                                    // 40025940
    const std::int32_t b2 = static_cast<std::int32_t>(C[2]);                                    // 40025948
    const std::int32_t b3 = static_cast<std::int32_t>(C[3]);                                    // 40025950
    *cursorCell = static_cast<std::uint32_t>(                                                   // 40025930..58
        reinterpret_cast<std::uintptr_t>(C + 4));

    std::int32_t* const idx = &sg2SepEventRingIdx();
    std::int32_t* const last = &sg2SepEventRingLastStatus();
    std::uint8_t* const ring = &sg2SepEventRing();
    // The four byte-identical copies at 0x400259E0 / 0x40025AC8 / 0x40025B60 /
    // 0x40025C40.  `addiu a1,zero,-16` is where the 0xF0 comes from.
    auto emitF0 = [idx, last, ring]() {
        if (*last == 240)
            return;
        *last = 240;
        const std::int32_t at = *idx;
        ring[at] = 0xF0u;
        *idx = at + 1;
    };

    if (cc == 7 || cc == 10 || cc == 65) {                        // 40025954/88/9c
        const std::int32_t b4 = static_cast<std::int32_t>(C[4]);  // 400259d4 lbu t9
        *cursorCell = static_cast<std::uint32_t>(                 // 400259dc sw v1
            reinterpret_cast<std::uintptr_t>(C + 5));
        emitF0();
        const std::int32_t sub = (cc == 10) ? 0 : (cc == 7 ? 1 : 2);  // 40025a7c/b38/bcc
        const std::int32_t at = *idx;                                 // 40025a28 / 40025ba8
        *idx = at + 10;                                               // 40025a64 / 40025bec
        ring[at + 0] = 0u;                                            // sb zero
        ring[at + 1] = 126u;                                          // sb s1 / s2 (0x7E)
        ring[at + 2] = static_cast<std::uint8_t>(sub);
        ring[at + 3] = static_cast<std::uint8_t>(b1 >> 4);    // srl t1/t0,s6,4
        ring[at + 4] = static_cast<std::uint8_t>(b1 & 0x0F);  // andi s2/s3
        ring[at + 5] = static_cast<std::uint8_t>(b2 >> 4);    // srl a0,s7,4
        ring[at + 6] = static_cast<std::uint8_t>(b2 & 0x0F);  // andi s4/s5
        ring[at + 7] = static_cast<std::uint8_t>(b3);         // sb t8
        ring[at + 8] = static_cast<std::uint8_t>(b4);         // sb t9
        ring[at + 9] = 0xF7u;                                 // sb a3 (= -9)
        return;
    }
    if (cc == 1 || cc == 2) {  // 4002596c / 40025974
        emitF0();
        const std::int32_t at = *idx;                  // 40025c7c
        *idx = at + 7;                                 // 40025c9c
        ring[at + 0] = 0u;                             // 40025ca4
        ring[at + 1] = 127u;                           // 40025cac (0x7F)
        ring[at + 2] = static_cast<std::uint8_t>(cc);  // 40025cb4 sb t6
        ring[at + 3] = static_cast<std::uint8_t>(b1);  // 40025cbc
        ring[at + 4] = static_cast<std::uint8_t>(b2);  // 40025cc0
        ring[at + 5] = static_cast<std::uint8_t>(b3);  // 40025cc4
        ring[at + 6] = 0xF7u;                          // 40025ccc (= -9)
        return;
    }
    if (cc != 96)
        return;  // 400259b0

    std::int32_t* const passes = &rec->loopPasses;
    if (b3 != 0) {            // 40025cd0 beq t8,zero
        if (*passes == b3) {  // 40025cdc bne
            *passes = 0;      // 40025ce8 (delay)
            return;
        }
    }
    rec->jumped = 1;       // 40025cf4 / 40025d9c
    std::int64_t acc = 0;  // 40025cf8 / 40025da0
    for (;;) {             // 40025d00 / 40025da8
        const std::uint8_t b =
            *::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(*cursorCell));  // lbu a0,0(v1)
        *cursorCell += 1;                                                                            // sw v1,0(a3)
        acc = (acc << 7) + static_cast<std::int64_t>(b & 0x7Fu);                                     // dsll / daddu
        if ((b & 0x80u) == 0u)
            break;  // bne a0,zero
    }
    double delta;
    if (acc >= 0) {                                           // 40025d2c bltzl
        delta = static_cast<double>(acc);                     // 40025d34 __floatdidf
    } else {                                                  // the unsigned-64 idiom
        const std::int64_t half = static_cast<std::int64_t>(  // 40025d30 dsrl
                                      static_cast<std::uint64_t>(acc) >> 1) |
                                  (acc & 1);  // 40025d48 andi / or
        delta = static_cast<double>(half);    // 40025d4c __floatdidf
        delta = delta + delta;                // 40025d58 dpadd(x,x)
    }
    rec->nextEventTicks = delta;  // 40025d78 / 40025e18
    if (b3 != 0)
        *passes = *passes + 1;                                 // 40025d64/74/84 only
    rec->seqPosition = 0.0;                                    // 40025d8c / 40025e24
    *cursorCell = rec->seqBase +                               // 40025d6c/7c/88
                  static_cast<std::uint32_t>((b2 << 8) | b1);  // 40025d68/70
}

// Exact port of Sg2SepTickProc (PREVIEW KERNEL 0x40025310)
// UPGRADED: mods -- Sg2SepTickProc is hookable
// ONE HUNDRED SIXTY-SEVEN instructions
inline void Sg2SepTickProc() {
    AOM_MOD_HOOK(Sg2SepTickProc);
    iosDI();  // 40025340 jal DIntr

    for (std::int32_t i = 0; i < 32; ++i) {  // LOOP1, 0x40025358..7C
        Sg2Sep* const rec = &sg2SepRecBase()[i];
        if (rec->status == kSg2SepStopped) {       // 40025358/5c
            const std::int32_t handle = rec->mod;  // 40025368
            if (Sg2ModCheckSndOn(handle) == 0) {   // 40025364/6c
                rec->status = 0;                   // 40025370
            }
        }
    }

    std::int32_t* const midiOutIdx =  // 0x400D8D60
        &sg2SepCmdRingIdx();
    *midiOutIdx = 0;  // 4002538c

    std::int32_t* const ringIdx =  // 0x400D8C50
        &sg2SepEventRingIdx();
    std::int32_t* const ringLast =  // 0x400D8C54
        &sg2SepEventRingLastStatus();
    std::uint8_t* const ring =  // 0x400D8B50
        &sg2SepEventRing();

    for (std::int32_t i = 0; i < 32; ++i) {  // LOOP2, 0x400253a0..400254e4
        Sg2Sep* const rec = &sg2SepRecBase()[i];
        if (rec->status != 1)
            continue;  // 400253a8 bnel

        *ringIdx = 0;   // 400253b8
        *ringLast = 0;  // 400253b4

        double* const accum = &rec->seqPosition;
        double* const threshold = &rec->nextEventTicks;
        std::uint32_t* const cursorCell = &rec->seqCursor;
        *accum = *accum + rec->tickStep;  // 400253bc..d0 dpadd

        while (*accum >= *threshold) {  // 400254ac/b0/b8 dpcmp >= 0
            const std::uint8_t* cur =
                reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(*cursorCell));  // 400254bc (prefetch)
            const std::int8_t probe = static_cast<std::int8_t>(cur[0]);  // 400253e0 lb (signed)
            if (probe < 0) {                                             // 400253e4 bgezl NOT taken
                cur = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(*cursorCell));  // 400253ec
                const std::uint8_t status = cur[0];                                                     // 400253f0
                *cursorCell = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cur + 1));    // 400253f8
                rec->runningStatus = status;                                                            // 400253fc
            }
            const std::uint8_t status = static_cast<std::uint8_t>(rec->runningStatus);  // 40025400/e8 running status

            switch (status >> 4) {  // 40025404/8/c/10 jr v1
            case kMidiPolyKeyPressure:
                sg2SepEvPolyAftertouch(rec);
                break;
            case kMidiControlChange:
                sg2SepEvControlChange(rec);
                break;
            case kMidiSystem:
                sg2SepEvEndOfTrack(rec);
                break;
            default:
                sg2SepEvIgnore(rec);
                break;
            }

            if (rec->status == kSg2SepStopped)
                break;  // 4002541c/24 End-of-Track

            if (rec->jumped != 0) {  // 4002542c/30
                rec->jumped = 0;     // 40025434
                continue;            // handler set threshold/accum
            }

            // Generic MIDI variable-length delta decode -- identical to sg2SepEvControlChange's
            // controller-96 arm (see there for the derivation of the halve/double idiom).
            std::int64_t acc = 0;  // 40025438
            for (;;) {             // 40025440..64
                const std::uint8_t b =
                    *::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(*cursorCell));
                *cursorCell = *cursorCell + 1;
                acc = (acc << 7) + static_cast<std::int64_t>(b & 0x7Fu);
                if ((b & 0x80u) == 0u)
                    break;
            }
            double delta;
            if (acc >= 0) {                        // 4002546c bltzl NOT taken
                delta = static_cast<double>(acc);  // 40025478 __floatdidf
            } else {
                const std::int64_t half = static_cast<std::int64_t>(  // 40025470 dsrl
                                              static_cast<std::uint64_t>(acc) >> 1) |
                                          (acc & 1);  // 40025488 andi/or
                delta = static_cast<double>(half);    // 4002548c __floatdidf
                delta = delta + delta;                // 40025498 dpadd(x,x)
            }
            *threshold = delta;  // 400254a0
            *accum = 0.0;        // 400254a4/a8
        }

        if (*ringIdx != 0) {                        // 400254c4 beql
            const std::int32_t handle = rec->mod;   // 400254cc
            Sg2ModMidiout(handle, *ringIdx, ring);  // 400254d0
        }
    }

    if (*midiOutIdx != 0) {               // 400254ec beql
        std::uint8_t* const publicRing =  // 0x400D8C60
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::kernel::sg2SepCmdRing));
        std::int32_t pos = 0;                              // 400254f8
        while (pos < *midiOutIdx) {                        // 40025538/3c slt/bne
            const std::int32_t id = publicRing[pos];       // 40025518
            const std::int32_t len = publicRing[pos + 1];  // 4002551c/28
            Sg2ModMidiout(id, len, publicRing + pos + 2);  // 40025520/24
            pos = pos + len + 2;                           // 40025530/34
        }
        *midiOutIdx = 0;  // 40025544
    }

    iosEI();  // rule 4(a): unconditional
}

// Exact port of Sg2SepVabStopSndOff (PREVIEW KERNEL 0x40024EF8)
// UPGRADED: mods -- Sg2SepVabStopSndOff is hookable
// TWENTY-SIX instructions
inline int32_t Sg2SepVabStopSndOff(int32_t vabId) {
    AOM_MOD_HOOK(Sg2SepVabStopSndOff, vabId);
    if (vab_check_alive(vabId) == 0)
        return 0;                            // 40024f14 beq v0,zero
    for (std::int32_t i = 0; i < 32; ++i) {  // 40024f3c slti s0,32
        const Sg2Sep* const rec = &sg2SepRecBase()[i];
        if (rec->vab == vabId)
            Sg2SepStopSndOff(i);  // 40024f30 jal
    }
    return 0;  // 40024f4c
}

inline constexpr std::uint32_t kSg2SmfpRecStride = 128u;

// Exact port of Sg2SmfpCheckSndOn (PREVIEW KERNEL 0x4002AD30)
// UPGRADED: mods -- Sg2SmfpCheckSndOn is hookable
// FOURTEEN instructions
inline int32_t Sg2SmfpCheckSndOn(int32_t id) {
    AOM_MOD_HOOK(Sg2SmfpCheckSndOn, id);
    if (id < 0)
        return 0;                                       // 4002ad38 bltz
    return Sg2ModCheckSndOn(sg2SmfpRecBase()[id].mod);  // 4002ad50 j
}

// Exact port of Sg2SmfpCheckHeader (PREVIEW KERNEL 0x4002A5A0)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2SmfpCheckHeader is hookable
inline int32_t Sg2SmfpCheckHeader(Sg2Smfp* rec) {
    AOM_MOD_HOOK(Sg2SmfpCheckHeader, rec);
    auto* d = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(rec->cursor));
    const std::int32_t len = (static_cast<std::int32_t>(d[4]) << 24) | d[7] |
                             ((static_cast<std::int32_t>(d[6]) << 8) | (static_cast<std::int32_t>(d[5]) << 16));
    const std::int32_t fmt = (static_cast<std::int32_t>(d[8]) << 8) | d[9];
    const std::int32_t ntrk = (static_cast<std::int32_t>(d[10]) << 8) | d[11];
    const std::int32_t divis = (static_cast<std::int32_t>(d[12]) << 8) | d[13];
    if (len != 6)
        return -1;  // 4002a614 bne v1,t2
    if (fmt != 0)
        return -1;  // 4002a61c bnel a3,zero
    if (ntrk != 1)
        return -1;                                                                       // 4002a628 bnel t0,v1
    rec->cursor = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(d + 14));  // 4002a63c sw v1,96(s1)
    rec->division = static_cast<double>(divis);  // 4002a640 sd v0,56(s1) ; 4002a630 jal litodp
    return 0;                                    // 4002a644
}

// Exact port of Sg2SmfpSkipTrackHeader (PREVIEW KERNEL 0x4002A660)
// Name invented: not in the binary
// UPGRADED: mods -- Sg2SmfpSkipTrackHeader is hookable
inline int32_t Sg2SmfpSkipTrackHeader(Sg2Smfp* rec) {
    AOM_MOD_HOOK(Sg2SmfpSkipTrackHeader, rec);
    rec->cursor += 8u;  // 4002a668 / 4002a670
    return 0;           // 4002a664
}

// Exact port of Sg2SmfpClose (PREVIEW KERNEL 0x4002A8A8)
// UPGRADED: mods -- Sg2SmfpClose is hookable
// TWENTY-TWO instructions
inline int32_t Sg2SmfpClose(int32_t id) {
    AOM_MOD_HOOK(Sg2SmfpClose, id);
    if (id < 0)
        return 0;  // 4002a8b8 bltz
    Sg2Smfp* const rec = &sg2SmfpRecBase()[id];
    if (rec->status != 0)       // 4002a8d0 beq v0,zero
        Sg2SmfpStopSndOff(id);  // 4002a8d8 jal
    Sg2ModClose(rec->mod);      // 4002a8e0 jal
    rec->status = 0;            // 4002a8e8
    return 0;
}

// Exact port of Sg2SmfpCont (PREVIEW KERNEL 0x4002ACB0)
// UPGRADED: mods -- Sg2SmfpCont is hookable
// TWENTY-TWO instructions
inline int32_t Sg2SmfpCont(int32_t id) {
    AOM_MOD_HOOK(Sg2SmfpCont, id);
    Sg2Smfp* const rec = &sg2SmfpRecBase()[id];
    if (id >= 0)
        rec->status = kSg2SmfpPlaying;                   // 4002accc
    Sg2ModSetParam(rec->mod, kSg2ModParamKeyOff, 0, 0);  // 4002acf0 jal
    return 0;                                            // 4002acf8
}

// Exact port of Sg2SmfpGetParam (PREVIEW KERNEL 0x4002B120)
// UPGRADED: mods -- Sg2SmfpGetParam is hookable
// Address arithmetic over a sect-11
// UNRECOVERABLE: the value returned for an UNRECOGNISED param.  Both fall-through paths
//   (0x4002B14C and 0x4002B168) reach `daddu v0,v1,zero` with v1 still holding the 4 that
//   0x4002B12C loaded as the `param == 4` comparand -- the signature of a C `int ret;` the
//   source never initialised on that path, so the 4 is an artifact of register allocation
//   rather than a designed value.  It is nonetheless what the hardware returns, and rule 1
//   says match the binary, so 4 is reproduced here AS A CHOICE: reproduce-the-machine beats
//   substituting a tidier 0, which no evidence supports either.
inline int32_t Sg2SmfpGetParam(int32_t id, int32_t param) {
    AOM_MOD_HOOK(Sg2SmfpGetParam, id, param);
    if (id < 0)
        return 0;  // bltz a0
    const Sg2Smfp* const rec = &sg2SmfpRecBase()[id];
    switch (param) {
    case kSg2SmfpParamMasterVol:
        return rec->masVolL;  // 4002b178
    case kSg2SmfpParamMasterPan:
        return rec->masPan;  // 4002b194
    case kSg2SmfpParamNoteShift:
        return rec->noteShift;  // 4002b1ac
    case kSg2SmfpParamTempo:
        return static_cast<int32_t>(rec->bpm);  // ld a0,19440(...) ; jal dptoli
    default:
        return 4;  // see UNRECOVERABLE above
    }
}

// Exact port of Sg2SmfpInit (PREVIEW KERNEL 0x4002B588)
// THIRTY-THREE instructions
#ifdef _MSC_VER
#pragma function(memset)
#endif
inline int32_t Sg2SmfpInit() {
    Sg2Smfp* rec = sg2SmfpRecBase();
    for (std::int32_t i = 0; i < 8; ++i) {        // s1 = 7 ; bgez
        std::memset(rec, -1, kSg2SmfpRecStride);  // a1 = -1, NOT 0
        rec->status = 0;                          // 4002b5bc
        ++rec;
    }
    sg2SmfpOpenCursor() = 1;      // cursor
    sg2SmfpMidiOutRingIdx() = 0;  // MidiOut ring index
    sg2SmfpSignalFunc() = 0;      // signal cell
    Sg2CtrlEntryTickProcById(0,
                             ::kernel::name_registry::handleOf(
                                 ::kernel::name_registry::fn::kernel::Sg2SmfpTickProc));  // Sg2SmfpTickProc, 4002b5ec
    return 0;
}
#ifdef _MSC_VER
#pragma intrinsic(memset)
#endif

// Exact port of Sg2SmfpMidiOut (PREVIEW KERNEL 0x4002B1F0). No calls at all -- the whole range carries no
// UPGRADED: mods -- Sg2SmfpMidiOut is hookable
inline std::int32_t Sg2SmfpMidiOut(std::int32_t port, std::int32_t count, const std::uint8_t* data) {
    AOM_MOD_HOOK(Sg2SmfpMidiOut, port, count, data);
    if (port < 0)
        return 0;  // bltz a0
    const Sg2Smfp* const rec = &sg2SmfpRecBase()[port];
    if (rec->status == 0)
        return -1;
    std::int32_t* idx = &sg2SmfpMidiOutRingIdx();
    std::uint8_t* ring =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::kernel::sg2SmfpMidiOutRing));
    const std::int32_t at = *idx;
    ring[at] = *reinterpret_cast<const std::uint8_t*>(&rec->mod);  // lbu a1,8(a0)
    ring[at + 1] = static_cast<std::uint8_t>(count);               // delay slot: always written
    *idx = at + 2;
    for (std::int32_t n = count; n != 0; --n) {
        const std::int32_t j = *idx;
        ring[j] = *data++;
        *idx = j + 1;
    }
    return 0;
}

// Exact port of Sg2SmfpOpen (PREVIEW KERNEL 0x4002A678)
// UPGRADED: mods -- Sg2SmfpOpen is hookable
// SIX instructions
inline int32_t Sg2SmfpOpen(int32_t vabId, const std::uint8_t* data) {
    AOM_MOD_HOOK(Sg2SmfpOpen, vabId, data);
    return Sg2SmfpOpenSelCore(vabId, data, 2);  // j + a2 = 2
}

// Exact port of Sg2SmfpOpenSelCore (PREVIEW KERNEL 0x4002A690)
// = 134 instructions
// UPGRADED: mods -- Sg2SmfpOpenSelCore is hookable
inline int32_t Sg2SmfpOpenSelCore(int32_t vabId, const std::uint8_t* data, int32_t core) {
    AOM_MOD_HOOK(Sg2SmfpOpenSelCore, vabId, data, core);
    iosDI();  // 4002a6bc jal DIntr
    std::int32_t found = -1;
    if (vab_check_alive(vabId) != 0) {                  // 4002a6d0 bne v0,zero
        auto* cursor = &sg2SmfpOpenCursor();            // 4002a704
        const std::int32_t start = *cursor;             // 4002a70c lw t1,0(t4)
        for (std::int32_t i = 0; i < 8; ++i) {          // 4002a738 slti a3,8
            const std::int32_t slot = (start + i) & 7;  // 4002a724 andi 0x0007
            Sg2Smfp* const r = &sg2SmfpRecBase()[slot];
            if (r->status == 0) {      // 4002a734 beq v1,zero
                *cursor = start + 1;   // 4002a6e8
                r->status = 1;         // 4002a6f0
                r->openStamp = start;  // 4002a6f8
                found = slot;          // 4002a6ec daddu t2,t0
                break;
            }
        }
    }
    std::int32_t result = -1;
    if (found != -1) {  // 4002a748 beq t2,s2
        Sg2Smfp* const rec = &sg2SmfpRecBase()[found];
        result = found;
        // Each test below is a `bnel`/`beql` whose delay slot reloads s3 with -1.
        if (rec->status != 1)
            result = -1;  // 4002a768
        else {
            rec->cursor = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(data));  // 4002a770 sw s4,96(s1)
            if (Sg2SmfpCheckHeader(rec) != 0)
                result = -1;  // 4002a774 / 4002a77c
            else if (Sg2SmfpSkipTrackHeader(rec) != 0)
                result = -1;  // 4002a784 / 4002a78c
            else {
                const std::int32_t mod = Sg2ModOpenBgm(vabId, core);  // 4002a798
                if (mod == -1)
                    result = -1;  // 4002a7a4 beql v1,s2
                else {
                    rec->mod = mod;                                         // 4002a7c8
                    rec->vab = vabId;                                       // 4002a7cc
                    rec->bpm = 120.0;                                       // 4002a7d0
                    rec->playerSpeed = 100.0;                               // 4002a7d8
                    const double ticks = 2.0 * rec->division;               // 4002a7d4 jal dpmul
                    const double tm = static_cast<double>(                  // litodp (+ dpadd 2^32
                        static_cast<std::uint32_t>(Sg2CtrlGetTickMode()));  // when < 0)
                    double w = ticks / tm;                                  // 4002a80c jal dpdiv
                    rec->tickStep = w;                                      // 4002a818 sd v0,64(s1)
                    w = w * rec->playerSpeed;                               // 4002a81c
                    w = w / 100.0;                                          // 4002a828 jal dpdiv
                    rec->tickStep = w;                                      // 4002a83c
                    rec->tickAccum = 0.0;                                   // 4002a844 sd v0,72(s1)
                    rec->trackStart = rec->cursor;                          // 4002a848
                    rec->noteShift = 64;                                    // 4002a84c
                    rec->loopCount = 127;                                   // 4002a850
                    rec->masVolL = 127;                                     // 4002a854
                    rec->masVolR = 127;                                     // 4002a858
                    rec->masPan = 64;                                       // 4002a85c
                    rec->loopCursor = 0;                                    // 4002a860
                    rec->loopStatus = 0;                                    // 4002a864 sb
                }
            }
        }
    }
    iosEI();        // 4002a870 jal EIntr
    return result;  // 4002a878 daddu v0,s3
}

// Exact port of Sg2SmfpPause (PREVIEW KERNEL 0x4002AC30)
// UPGRADED: mods -- Sg2SmfpPause is hookable
// TWENTY-EIGHT instructions
inline int32_t Sg2SmfpPause(int32_t id, int32_t sndOff) {
    AOM_MOD_HOOK(Sg2SmfpPause, id, sndOff);
    if (id < 0)
        return 0;  // 4002ac38 bltz
    Sg2Smfp* const rec = &sg2SmfpRecBase()[id];
    const std::int32_t mod = rec->mod;
    if (sndOff != 0) {                                    // 4002ac40 beq a1,zero
        Sg2ModSetParam(mod, kSg2ModParamSoundOff, 1, 0);  // 4002ac60 jal
        rec->status = 3;                                  // 4002ac6c / 4002ac94
    } else {
        Sg2ModSetParam(mod, kSg2ModParamKeyOff, 1, 0);  // 4002ac88 jal
        rec->status = 4;                                // 4002ac90 / 4002ac94
    }
    return 0;  // 4002ac9c
}

// Exact port of Sg2SmfpPlay (PREVIEW KERNEL 0x4002A970)
// = 123 instructions
// UPGRADED: mods -- Sg2SmfpPlay is hookable
inline int32_t Sg2SmfpPlay(int32_t id) {
    AOM_MOD_HOOK(Sg2SmfpPlay, id);
    if (id < 0)
        return 0;                                      // 4002a98c bltz
    if ((id & 0x10000) != 0) {                         // 4002a99c beq v0,zero
        id &= static_cast<std::int32_t>(0xFFFEFFFFu);  // 4002a9b0
        Sg2SmfpSetParam(sg2SmfpRecBase()[id].mod,      // 4002a9c4 lw a0,19400
                        kSg2SmfpParamReverb, 1, 0);    // 4002a9c8 jal
    }
    Sg2Smfp* const rec = &sg2SmfpRecBase()[id];
    rec->bpm = 120.0;                          // 4002aa00 sd v0,48(s1)
    const double ticks = 2.0 * rec->division;  // 4002a9fc jal dpmul
    const double tm = static_cast<double>(     // litodp (+ dpadd 2^32)
        static_cast<std::uint32_t>(Sg2CtrlGetTickMode()));
    double w = ticks / tm;          // 4002aa34 jal dpdiv
    rec->tickStep = w;              // 4002aa40 sd v0,64(s1)
    w = w * rec->playerSpeed;       // 4002aa44 jal dpmul
    w = w / 100.0;                  // 4002aa54 jal dpdiv
    rec->tickStep = w;
    rec->tickAccum = 0.0;
    rec->nowTime = 0.0;
    rec->cursor = rec->trackStart;
    rec->beatsPerBar = 4;
    rec->beatInBar = 1;
    rec->timeSigDenom = 4;
    rec->barCount = 1;
    std::int64_t vlq = 0;           // 4002aaa4 a2 = 0
    for (;;) {                      // 4002aab0 loop head
        auto* p = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(rec->cursor));
        vlq <<= 7;
        const std::uint8_t b = *p;
        rec->cursor = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p + 1));
        vlq += (b & 0x7F);                                                                  // 4002aad8 (delay, always)
        if ((b & 0x80) == 0)
            break;  // 4002aad4 bne a0,zero
    }
    rec->nextEventTicks =
        static_cast<double>(static_cast<std::uint64_t>(vlq));  // 4002ab2c sd a0,0(s0) ; __floatdidf, UNSIGNED
    rec->status = kSg2SmfpPlaying;                             // 4002ab30 sw v1,0(v0)
    return 0;                                                  // 4002ab38
}

inline int32_t Sg2SmfpSetParam(int32_t id, int32_t param, int32_t value1, int32_t value2) {
    if (id < 0)
        return 0;  // 4002ad84 bltz
    Sg2Smfp* const rec = &sg2SmfpRecBase()[id];
    if (rec->status == 0)
        return -1;  // 4002ada0
    const std::int32_t mod = rec->mod;
    switch (param) {
    case kSg2SmfpParamMasterVol:  // 4002aec0
        rec->masVolR = value1;
        rec->masVolL = value1;                                       // 4002aecc / 4002aed0
        Sg2ModSetParam(mod, kSg2ModParamMasterVol, value1, value2);  // 4002af08 (a2/a3 kept)
        break;
    case kSg2SmfpParamMasterVolLR:  // 4002aed8
        rec->masVolR = value2;
        rec->masVolL = value1;                                         // 4002aee4 / 4002aee8
        Sg2ModSetParam(mod, kSg2ModParamMasterVolLR, value1, value2);  // 4002af08
        break;
    case kSg2SmfpParamMasterPan:                                     // 4002aef0
        rec->masPan = value1;                                        // 4002aef8 sw t2,24(v0)
        Sg2ModSetParam(mod, kSg2ModParamMasterPan, value1, value2);  // a1 left at the incoming 4
        break;
    case kSg2SmfpParamNoteShift:  // 4002af00
        rec->noteShift = value1;  // 4002af04 sw t2,28(v0)
        Sg2ModSetParam(mod, kSg2ModParamNoteShift, value1, value2);
        break;
    case kSg2SmfpParamVolFade: {                    // 4002af18
        const std::int32_t b = rec->masVolR;        // 4002af24 lw a1,4(v0)
        const std::int32_t a = rec->masVolL;        // 4002af28 lw a0,0(v0)
        std::int32_t outA = value1, outB = value1;  // 4002af1c / 4002af34
        if (b < a) {                                // 4002af2c slt v1,a1,a0
            outB = static_cast<std::int32_t>(       // 4002af38 mult s0,t2,a1
                       static_cast<std::uint32_t>(value1) * static_cast<std::uint32_t>(b)) /
                   a;                          // 4002af44 div s0,a0
        } else if (a < b) {                    // 4002af58 slt v0,a0,a1
            outA = static_cast<std::int32_t>(  // 4002af64 mult a3,t2,a0
                       static_cast<std::uint32_t>(value1) * static_cast<std::uint32_t>(a)) /
                   b;  // 4002af70 div a3,a1
        }
        rec->masVolL = outA;                                       // 4002af8c sw a3,0(v0)
        rec->masVolR = outB;                                       // 4002af94 sw s0,4(v0)
        Sg2ModSetParam(mod, kSg2ModParamVolFade, value1, value2);  // 4002afa0 jal
        break;
    }
    case kSg2SmfpParamSoundOffSet:
        Sg2ModSetParam(mod, kSg2ModParamSoundOff, 1, 0);
        break;  // 4002afb0 -> 4002b0b8
    case kSg2SmfpParamSoundOffClear:
        Sg2ModSetParam(mod, kSg2ModParamSoundOff, 0, 0);
        break;  // 4002afc0 -> 4002b0b8
    case kSg2SmfpParamMasterTune:
        Sg2ModSetParam(mod, kSg2ModParamMasterTune, value1, 0);
        break;  // 4002afd0 -> 4002b0b8
    case kSg2SmfpParamVolPhase:
        Sg2ModSetParam(mod, kSg2ModParamVolPhase, value1, value2);
        break;  // 4002afe0 jal directly
    case kSg2SmfpParamCore:
        Sg2ModSetParam(mod, kSg2ModParamCore, value1, 0);
        break;  // 4002b0a0 -> 4002b0b8
    case kSg2SmfpParamReverb:
        Sg2ModSetParam(mod, kSg2ModParamReverb, value1, 0);
        break;  // 4002b0b0 -> 4002b0b8
    case kSg2SmfpParamChVol:
        Sg2ModSetParam(mod, kSg2ModParamChVol, value1, value2);
        break;  // 4002b0c8
    case kSg2SmfpParamChPan:
        Sg2ModSetParam(mod, kSg2ModParamChPan, value1, value2);
        break;  // 4002b0e0
    case kSg2SmfpParamChMute:
        Sg2ModSetParam(mod, kSg2ModParamChMute, value1, value2);
        break;                                             // 4002b0f8
    case kSg2SmfpParamTempo: {                             // 4002aff8 -- TEMPO
        const double bpm = static_cast<double>(value1);    // 4002b000 jal litodp
        rec->bpm = bpm;                                    // 4002b008 / 4002b01c
        const double usPerBeat = 60000000.0 / bpm;         // 4002b018 dpdiv, 0x40036448
        const double beatsPerSec = 1000000.0 / usPerBeat;  // 4002b028 dpdiv, 0x40036450
        const double ticks = beatsPerSec * rec->division;  // 4002b034 jal dpmul
        const double tm = static_cast<double>(             // litodp (+ dpadd 2^32)
            static_cast<std::uint32_t>(Sg2CtrlGetTickMode()));
        double w = ticks / tm;     // 4002b06c jal dpdiv
        rec->tickStep = w;         // 4002b078 sd v0,64(s1)
        w = w * rec->playerSpeed;  // 4002b07c jal dpmul
        w = w / 100.0;             // 4002b08c jal dpdiv
        rec->tickStep = w;         // 4002b094
        break;
    }
    default:
        break;  // every other code: 0
    }
    return 0;
}

// Exact port of Sg2SmfpSetSignal (PREVIEW KERNEL 0x4002B288)
// UPGRADED: mods -- Sg2SmfpSetSignal is hookable
// THREE instructions
inline void Sg2SmfpSetSignal(int32_t signal) {
    AOM_MOD_HOOK(Sg2SmfpSetSignal, signal);
    sg2SmfpSignalFunc() = signal;  // 4002b290
}

// Exact port of Sg2SmfpStatus (PREVIEW KERNEL 0x4002AD08)
// UPGRADED: mods -- Sg2SmfpStatus is hookable
// TEN instructions
inline int32_t Sg2SmfpStatus(int32_t id) {
    AOM_MOD_HOOK(Sg2SmfpStatus, id);
    if (id < 0)
        return 1;                        // 4002ad2c -- ONE
    return sg2SmfpRecBase()[id].status;  // 4002ad18
}

// Exact port of Sg2SmfpStop (PREVIEW KERNEL 0x4002AB60)
// UPGRADED: mods -- Sg2SmfpStop is hookable
// TWENTY-SIX instructions
inline int32_t Sg2SmfpStop(int32_t id) {
    AOM_MOD_HOOK(Sg2SmfpStop, id);
    if (id < 0)
        return 0;  // 4002ab74 bltz
    Sg2Smfp* const rec = &sg2SmfpRecBase()[id];
    if (rec->status != kSg2SmfpPlaying)
        return 0;         // 4002ab90 bnel
    Sg2SmfpPause(id, 0);  // 4002ab98 jal
    Sg2SmfpCont(id);      // 4002aba0 jal
    rec->status = 1;      // 4002abac
    return 0;
}

// Exact port of Sg2SmfpStopSndOff (PREVIEW KERNEL 0x4002ABC8)
// UPGRADED: mods -- Sg2SmfpStopSndOff is hookable
// TWENTY-SIX instructions
inline int32_t Sg2SmfpStopSndOff(int32_t id) {
    AOM_MOD_HOOK(Sg2SmfpStopSndOff, id);
    if (id < 0)
        return 0;  // 4002abdc bltz
    Sg2Smfp* const rec = &sg2SmfpRecBase()[id];
    if (rec->status != kSg2SmfpPlaying)
        return 0;         // 4002abf8 bnel
    Sg2SmfpPause(id, 1);  // 4002ac00 jal, a1 = 1
    Sg2SmfpCont(id);      // 4002ac08 jal
    rec->status = 1;      // 4002ac14
    return 0;
}

// Exact port of sg2SmfpEvIgnore (PREVIEW KERNEL 0x4002B9D8)
// Name invented: not in the binary
// UPGRADED: mods -- sg2SmfpEvIgnore is hookable
// TWO instructions (0x4002B9D8..0x4002B9DF;
inline void sg2SmfpEvIgnore(Sg2Smfp* rec) {
    AOM_MOD_HOOK(sg2SmfpEvIgnore, rec);
}

// Exact port of sg2SmfpEvTwoByte (PREVIEW KERNEL 0x4002B9E0)
// Name invented: not in the binary
// UPGRADED: mods -- sg2SmfpEvTwoByte is hookable
// THIRTY-SIX instructions
inline void sg2SmfpEvTwoByte(Sg2Smfp* rec) {
    AOM_MOD_HOOK(sg2SmfpEvTwoByte, rec);
    std::uint32_t* const cursorCell = &rec->cursor;  // 4002b9e0
    const std::uint8_t* const cur =
        ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(*cursorCell));  // 4002b9e8
    std::int32_t* const last = &sg2SmfpEventRingLastStatus();
    const std::int32_t prev = *last;           // 4002b9f0
    const std::uint8_t b0 = cur[0];            // 4002b9f4
    const std::uint8_t b1 = cur[1];            // 4002ba04
    *cursorCell = static_cast<std::uint32_t>(  // 4002b9fc/ba08
        reinterpret_cast<std::uintptr_t>(cur + 2));
    const std::int32_t status = static_cast<std::int32_t>(rec->runningStatus);  // 4002ba0c
    std::int32_t* const idx = &sg2SmfpEventRingIdx();
    std::uint8_t* const ring = &sg2SmfpEventRing();
    if (prev != status) {                              // 4002ba10 beq
        *last = status;                                // 4002ba18
        const std::int32_t at = *idx;                  // 4002ba24
        ring[at] = static_cast<std::uint8_t>(status);  // 4002ba30
        *idx = at + 1;                                 // 4002ba3c
    }
    const std::int32_t at = *idx;  // 4002ba4c
    ring[at] = b0;                 // 4002ba60
    ring[at + 1] = b1;             // 4002ba6c
    *idx = at + 2;                 // 4002ba64
}

// Exact port of sg2SmfpEvOneByte (PREVIEW KERNEL 0x4002BC00)
// Name invented: not in the binary
// UPGRADED: mods -- sg2SmfpEvOneByte is hookable
// THIRTY-TWO instructions
inline void sg2SmfpEvOneByte(Sg2Smfp* rec) {
    AOM_MOD_HOOK(sg2SmfpEvOneByte, rec);
    std::uint32_t* const cursorCell = &rec->cursor;  // 4002bc00
    const std::uint8_t* const cur =
        ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(*cursorCell));  // 4002bc08
    std::int32_t* const last = &sg2SmfpEventRingLastStatus();
    const std::int32_t prev = *last;           // 4002bc10
    const std::uint8_t b0 = cur[0];            // 4002bc14
    *cursorCell = static_cast<std::uint32_t>(  // 4002bc1c
        reinterpret_cast<std::uintptr_t>(cur + 1));
    const std::int32_t status = static_cast<std::int32_t>(rec->runningStatus);  // 4002bc20
    std::int32_t* const idx = &sg2SmfpEventRingIdx();
    std::uint8_t* const ring = &sg2SmfpEventRing();
    if (prev != status) {                              // 4002bc24 beql
        *last = status;                                // 4002bc2c
        const std::int32_t at = *idx;                  // 4002bc3c
        ring[at] = static_cast<std::uint8_t>(status);  // 4002bc48
        *idx = at + 1;                                 // 4002bc54
    }
    const std::int32_t at = *idx;  // 4002bc64
    ring[at] = b0;                 // 4002bc70
    *idx = at + 1;                 // 4002bc78
}

// Exact port of sg2SmfpEvControlChange (PREVIEW KERNEL 0x4002BA70)
// Name invented: not in the binary
// UPGRADED: mods -- sg2SmfpEvControlChange is hookable
// ONE HUNDRED instructions
// UNRECOVERABLE: the RETURN TYPE of the *0x400DBC08 callback.  A `jalr` says
//    nothing about it -- v0 is dead on every path out of 0x4002BB68, and the only
//    writer of the cell (Sg2SmfpSetSignal, 0x4002B288) stores a bare 32-bit word.
//    CHOICE: `void (*)(int32_t, int32_t, int32_t)`.  Tie-breaker: no call site
//    consumes a result, and no other site in the tree constrains the type.
// HOST WIDTH: the cell is a four-byte PS2 pointer at a 1:1-mapped address, with
//   0x400DBC04 and 0x400DBC0C as immediate neighbours, so it is read as a uint32 and
//   widened -- it can only ever name a target in the low 4 GB.  Nothing sets it
//   today (Sg2SmfpSetSignal has no call site and Sg2SmfpInit zeroes it), so the
//   guarded call is inert; the guard is the binary's own `beq v1,zero`.
// ONE argument; void.
inline void sg2SmfpEvControlChange(Sg2Smfp* rec) {
    AOM_MOD_HOOK(sg2SmfpEvControlChange, rec);
    std::uint32_t* const cursorCell = &rec->cursor;  // 4002ba8c
    const std::uint8_t* const cur =
        ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(*cursorCell));  // 4002ba98
    const std::int32_t cc = static_cast<std::int32_t>(cur[0]);                                  // 4002ba9c
    const std::int32_t val = static_cast<std::int32_t>(cur[1]);                                 // 4002baac
    *cursorCell = static_cast<std::uint32_t>(                                                   // 4002baa4/bab4
        reinterpret_cast<std::uintptr_t>(cur + 2));
    bool emit = false;                             // 4002ba84 s3 = 0
    if (cc == 99) {                                // 4002bab0
        if (val == 20) {                           // 4002baec
            rec->loopStatus = rec->runningStatus;  // 4002bb08/0c
            rec->loopCursor = *cursorCell;         // 4002bb10/18
        } else if (val == 30) {                    // 4002baf4 beql
            std::int32_t n = rec->loopCount;       // 4002baf8 (delay)
            const std::int32_t dec = n - 1;        // 4002bb28 (always)
            if (n != 127) {                        // 4002bb24
                rec->loopCount = dec;              // 4002bb2c
                n = dec;                           // 4002bb30
            }
            if (n > 0) {                               // 4002bb34 blez
                rec->runningStatus = rec->loopStatus;  // 4002bb3c/44
                *cursorCell = rec->loopCursor;         // 4002bb40/4c
            }
        } else {
            emit = true;  // 4002bb00
        }
    } else if (cc < 100) {                                                                          // 4002bab8 slti
        if (cc == 90) {                                                                             // 4002bac8
            const std::uint32_t sig = reinterpret_cast<const std::uint32_t&>(sg2SmfpSignalFunc());  // 4002bb50
            if (sig != 0u) {                                                                        // 4002bb54
                reinterpret_cast<void (*)(std::int32_t, std::int32_t, std::int32_t)>(
                    static_cast<std::uintptr_t>(sig))(                      // 4002bb68 jalr
                    static_cast<std::int32_t>(sg2SmfpTickingIndex()),       // 4002bb60
                    static_cast<std::int32_t>(rec->runningStatus & 0x0Fu),  // 4002bb5c/6c
                    val);                                                   // 4002bb64
            }
        } else {
            emit = true;  // 4002bad4
        }
    } else if (cc == 102) {    // 4002bad8 beql
        rec->loopCount = val;  // 4002badc (delay)
    } else {
        emit = true;  // 4002bae4
    }
    if (!emit)
        return;                                                                 // 4002bb70 beq
    const std::int32_t status = static_cast<std::int32_t>(rec->runningStatus);  // 4002bb78
    std::int32_t* const last = &sg2SmfpEventRingLastStatus();
    std::int32_t* const idx = &sg2SmfpEventRingIdx();
    std::uint8_t* const ring = &sg2SmfpEventRing();
    if (*last != status) {                             // 4002bb84
        *last = status;                                // 4002bb8c
        const std::int32_t at = *idx;                  // 4002bb98
        ring[at] = static_cast<std::uint8_t>(status);  // 4002bba4
        *idx = at + 1;                                 // 4002bbb0
    }
    const std::int32_t at = *idx;                   // 4002bbc4
    ring[at] = static_cast<std::uint8_t>(cc);       // 4002bbd8
    ring[at + 1] = static_cast<std::uint8_t>(val);  // 4002bbe0
    *idx = at + 2;                                  // 4002bbdc
}

// Exact port of sg2SmfpEvSystem (PREVIEW KERNEL 0x4002BC80)
// Name invented: not in the binary
// UPGRADED: mods -- sg2SmfpEvSystem is hookable
// TWO HUNDRED AND THIRTY-FOUR instructions
inline void sg2SmfpEvSystem(Sg2Smfp* rec) {
    AOM_MOD_HOOK(sg2SmfpEvSystem, rec);
    const std::int32_t status = static_cast<std::int32_t>(rec->runningStatus);  // 4002bc9c
    std::uint32_t* const cursorCell = &rec->cursor;
    std::int32_t* const idx = &sg2SmfpEventRingIdx();
    std::uint8_t* const ring = &sg2SmfpEventRing();

    if (status == 247 || status == 240) {  // 4002bca0 / 4002bcb4
        std::int64_t acc = 0;              // 4002bcd8 a2 = 0
        for (;;) {                         // 4002bce0 / 4002bd88
            const std::uint8_t b = *::kernel::ps2mem::ps2ptr<const std::uint8_t>(
                static_cast<std::uint32_t>(*cursorCell));  // 4002bcec lbu a0
            *cursorCell += 1;                              // 4002bcfc sw
            acc = (acc << 7) + static_cast<std::int64_t>(b & 0x7Fu);
            if ((b & 0x80u) == 0u)
                break;  // 4002bd04 bne
        }
        const std::int32_t len = static_cast<std::int32_t>(acc);  // dsll32/dsra32
        if (status == 240) {                                      // the 0xF0 arm only
            const std::int32_t at = *idx;                         // 4002bd1c
            ring[at] = 0xF0u;                                     // 4002bd34 sb a0 (a0 = -16)
            *idx = at + 1;                                        // 4002bd38
        }
        const std::uint8_t* src =
            reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(*cursorCell));  // 4002bd3c / 4002bdb4
        for (std::int32_t n = len; n != 0; --n) {                                             // 4002bd40 beq / 4002bdc0
            const std::int32_t at = *idx;                                                     // 4002bd48 / 4002bdd8
            ring[at] = *src++;                                                                // 4002bd60 / 4002bdf0
            *idx = at + 1;                                                                    // 4002bd68 / 4002bdf8
        }
        *cursorCell += static_cast<std::uint32_t>(len);  // 4002bd7c / 4002be0c
        return;
    }
    if (status != 255)
        return;  // 4002bcc8 -> 4002c018

    // ---- 0x4002BE10: the meta events -------------------------------------------
    const std::uint32_t base = *cursorCell;               // 4002be18 a2
    const std::int32_t type = static_cast<std::int32_t>(  // 4002be1c t0
        *::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(base)));
    const std::int32_t lenByte = static_cast<std::int32_t>(  // 4002be2c t1
        *::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(base + 1)));
    *cursorCell = base + 2;  // 4002be24 / 4002be34

    if (type == 81) {                                 // 4002be30 -- Tempo
        std::int32_t us = static_cast<std::int32_t>(  // 4002beec s0
                              *::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(base + 2)))
                          << 16;
        *cursorCell = base + 3;           // 4002bef0
        us |= static_cast<std::int32_t>(  // 4002bf00 / 4002bf08
                  *::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(base + 3)))
              << 8;
        *cursorCell = base + 4;           // 4002bf04
        us |= static_cast<std::int32_t>(  // 4002bf0c
            *::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(base + 4)));
        *cursorCell = base + 5;  // 4002bf14
        const double usd =       // 4002bf1c litodp (+ 2^32 fixup)
            static_cast<double>(static_cast<std::uint32_t>(us));
        const double perMin = *::kernel::ps2mem::ps2ptr<const double>(   // 4002bf40 ld s0
            static_cast<std::uint32_t>(cell::kernel::smfpUsPerMinute));  // = 60000000.0
        const double bpm = perMin / usd;                                 // 4002bf48 dpdiv
        rec->bpm = bpm;                                                  // 4002bf54 sd
        const double back = perMin / bpm;                                // 4002bf58 dpdiv
        const double perSec = *::kernel::ps2mem::ps2ptr<const double>(   // 4002bf64 ld a0
            static_cast<std::uint32_t>(cell::kernel::smfpUsPerSecond));  // = 1000000.0
        const double qps = perSec / back;                                // 4002bf68 dpdiv
        const double scaled =                                            // 4002bf74 dpmul
            qps * rec->division;
        const std::int32_t mode = Sg2CtrlGetTickMode();  // 4002bf7c jal
        const double moded =                             // 4002bf88 litodp (+ fixup)
            static_cast<double>(static_cast<std::uint32_t>(mode));
        double step = scaled / moded;    // 4002bfac dpdiv
        rec->tickStep = step;            // 4002bfb8 sd
        step = step * rec->playerSpeed;  // 4002bfbc dpmul
        step = step / 100.0;             // 4002bfcc dpdiv (0x80B2<<47)
        rec->tickStep = step;            // 4002bfd4 sd
        return;
    }
    if (type < 82) {                                             // 4002be38 slti
        if (type != 47) {                                        // 4002be48 beql
            *cursorCell += static_cast<std::uint32_t>(lenByte);  // 4002be54 / 4002c008
            return;
        }
        *cursorCell = 0;  // 4002be4c (the beql delay)
        std::int32_t* const last = &sg2SmfpEventRingLastStatus();
        rec->status = 1;                                   // 4002be80 sw v1,0(s1)
        if (*last != status) {                             // 4002be7c beq
            *last = status;                                // 4002be84
            const std::int32_t at = *idx;                  // 4002be94
            ring[at] = static_cast<std::uint8_t>(status);  // 4002bea0
            *idx = at + 1;                                 // 4002beac
        }
        const std::int32_t at = *idx;                       // 4002bec0
        ring[at] = static_cast<std::uint8_t>(type);         // 4002bed4  (= 0x2F)
        ring[at + 1] = static_cast<std::uint8_t>(lenByte);  // 4002bee0
        *idx = at + 2;                                      // 4002bed8
        return;
    }
    if (type != 88) {                                        // 4002be58 beql
        *cursorCell += static_cast<std::uint32_t>(lenByte);  // 4002be64 / 4002c008
        return;
    }
    const std::int32_t sig = static_cast<std::int32_t>(  // 4002be5c (the beql delay)
        *::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(base + 2)));
    *cursorCell = base + 3;                               // 4002bfe8
    rec->beatsPerBar = sig;                               // 4002bfec
    const std::int32_t next = static_cast<std::int32_t>(  // 4002bff0
        *::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(base + 3)));
    *cursorCell = base + 6;           // 4002bff4
    rec->timeSigDenom = next * next;  // 4002bff8 mult / 4002c000
}

// Exact port of Sg2SmfpTickProc (PREVIEW KERNEL 0x4002B298)
// UPGRADED: mods -- Sg2SmfpTickProc is hookable
// ONE HUNDRED EIGHTY-EIGHT instructions
inline void Sg2SmfpTickProc() {
    AOM_MOD_HOOK(Sg2SmfpTickProc);
    iosDI();  // 4002b2d0 jal DIntr

    std::int32_t* const ringIdx =  // 0x400DC410
        &sg2SmfpEventRingIdx();
    std::int32_t* const ringLast =  // 0x400DC414
        &sg2SmfpEventRingLastStatus();
    std::uint8_t* const ring =  // 0x400DBC10
        &sg2SmfpEventRing();
    std::uint8_t* const tickingIdx =  // 0x400DBC00
        &sg2SmfpTickingIndex();

    for (std::int32_t i = 0; i < 8; ++i) {  // 4002b4dc/e0, stride 128
        Sg2Smfp* const rec = &sg2SmfpRecBase()[i];
        *ringLast = 0;                               // 4002b2f4
        *ringIdx = 0;                                // 4002b2f8
        *tickingIdx = static_cast<std::uint8_t>(i);  // 4002b300 (bne delay slot)
        if (rec->status != kSg2SmfpPlaying)
            continue;  // 4002b2fc bne

        double* const accum = &rec->tickAccum;
        double* const threshold = &rec->nextEventTicks;
        std::uint32_t* const cursorCell = &rec->cursor;
        std::int32_t* const beatInBar = &rec->beatInBar;
        std::int32_t* const barCount = &rec->barCount;
        const std::int32_t beatsPerBar = rec->beatsPerBar;
        const double division = rec->division;

        // 4002b304..2c: oldBeat, from the accumulator BEFORE this frame's update.
        const std::int32_t oldBeat = static_cast<std::int32_t>(static_cast<double>(static_cast<std::int32_t>(*accum)) /
                                                               division);  // dptoli/litodp/dpdiv/dptoli

        *accum = *accum + rec->tickStep;  // 4002b33c..58 dpadd

        // 4002b344..70: speed-percent accumulator (rec[+0x58]) -- side effect, no reader traced
        // in this function or elsewhere in this file; ported for completeness of the store.
        double* const speedAccum = &rec->nowTime;
        const double speedFraction = rec->playerSpeed / 100.0;  // 4002b354 dpdiv, /100.0
        *speedAccum = *speedAccum + speedFraction;              // 4002b360/70 dpadd

        // 4002b374..90: newBeat, from the accumulator AFTER this frame's update.
        const std::int32_t newBeat = static_cast<std::int32_t>(static_cast<double>(static_cast<std::int32_t>(*accum)) /
                                                               division);  // litodp/dpdiv/dptoli

        if (newBeat != oldBeat) {            // 4002b390 (see banner: the
                                             // binary's 2nd beq is dead)
            *beatInBar = *beatInBar + 1;     // 4002b3a0..b4, unconditional
            if (beatsPerBar < *beatInBar) {  // 4002b3ac/b0
                *beatInBar = 1;              // 4002b3c0
                *barCount = *barCount + 1;   // 4002b3c4/c8
            }
        }

        for (;;) {  // dispatch while-loop
            if (!(*accum - *threshold >= 0.0))
                break;  // 4002b4a4..b8 dpsub+dpcmp

            const std::uint8_t* cur =
                reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(*cursorCell));  // 4002b4bc prefetch
            const std::int8_t probe = static_cast<std::int8_t>(cur[0]);  // 4002b3e0 lb (signed)
            if (probe < 0) {                                             // 4002b3e4 bgezl NOT taken
                cur = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(*cursorCell));  // 4002b3ec
                const std::uint8_t status = cur[0];                                                     // 4002b3f0
                *cursorCell = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cur + 1));    // 4002b3f8
                rec->runningStatus = status;                                                            // 4002b3fc
            }
            const std::uint8_t status = rec->runningStatus;  // 4002b400/e8 running status

            switch (status >> 4) {  // 4002b404/8/c/10 jr v1
            case kMidiNoteOff:
            case kMidiNoteOn:
            case kMidiPolyKeyPressure:
            case kMidiPitchBend:
                sg2SmfpEvTwoByte(rec);
                break;  // table idx 8,9,10,14
            case kMidiControlChange:
                sg2SmfpEvControlChange(rec);
                break;  // table idx 11
            case kMidiProgramChange:
            case kMidiChannelPressure:
                sg2SmfpEvOneByte(rec);
                break;  // table idx 12,13
            case kMidiSystem:
                sg2SmfpEvSystem(rec);
                break;  // table idx 15
            default:
                sg2SmfpEvIgnore(rec);
                break;  // table idx 0-7
            }

            if (*cursorCell == 0)
                break;  // 4002b41c/20 End-of-Track

            // Generic MIDI variable-length delta decode -- SMFP has no per-event opt-out (every
            // dispatched event carries a standard delta-time). Same acc<<7|byte&0x7F loop and
            // halve-if-negative/__floatdidf/dpadd*2 idiom as Sg2SepTickProc's copy.
            std::int64_t acc = 0;  // 4002b428.. a1 = 0
            for (;;) {             // 4002b430..5c
                const std::uint8_t b =
                    *::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(*cursorCell));
                *cursorCell = *cursorCell + 1;
                acc = (acc << 7) + static_cast<std::int64_t>(b & 0x7Fu);
                if ((b & 0x80u) == 0u)
                    break;
            }
            double delta;
            if (acc >= 0) {                        // 4002b460 bltzl NOT taken
                delta = static_cast<double>(acc);  // 4002b46c __floatdidf
            } else {
                const std::int64_t half = static_cast<std::int64_t>(  // 4002b464 dsrl
                                              static_cast<std::uint64_t>(acc) >> 1) |
                                          (acc & 1);  // 4002b478 andi/or
                delta = static_cast<double>(half);    // 4002b47c __floatdidf
                delta = delta + delta;                // 4002b488 dpadd(x,x)
            }
            *threshold = *threshold + delta;  // 4002b494/9c dpadd -- ACCUMULATES
        }

        if (*ringIdx != 0) {                        // 4002b4c4 beql
            const std::int32_t handle = rec->mod;   // 4002b4cc
            Sg2ModMidiout(handle, *ringIdx, ring);  // 4002b4d0
        }
    }

    std::int32_t* const midiOutIdx =  // 0x400DCC20
        &sg2SmfpMidiOutRingIdx();
    if (*midiOutIdx != 0) {               // 4002b4f0 beq
        std::uint8_t* const publicRing =  // 0x400DC420
            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::kernel::sg2SmfpMidiOutRing));
        std::int32_t pos = 0;                              // 4002b4fc
        while (pos < *midiOutIdx) {                        // 4002b538/3c slt/bne
            const std::int32_t id = publicRing[pos];       // 4002b518
            const std::int32_t len = publicRing[pos + 1];  // 4002b51c/28
            Sg2ModMidiout(id, len, publicRing + pos + 2);  // 4002b520/24
            pos = pos + len + 2;                           // 4002b530/34
        }
        *midiOutIdx = 0;  // 4002b544
    }

    iosEI();  // rule 4(a): unconditional
}

// Exact port of Sg2SmfpVabStopSndOff (PREVIEW KERNEL 0x4002A900)
// UPGRADED: mods -- Sg2SmfpVabStopSndOff is hookable
// TWENTY-SIX instructions
inline int32_t Sg2SmfpVabStopSndOff(int32_t vabId) {
    AOM_MOD_HOOK(Sg2SmfpVabStopSndOff, vabId);
    if (vab_check_alive(vabId) == 0)
        return 0;                           // 4002a91c beq v0,zero
    for (std::int32_t i = 0; i < 8; ++i) {  // 4002a944 slti s0,8
        const Sg2Smfp* const rec = &sg2SmfpRecBase()[i];
        if (rec->vab == vabId)
            Sg2SmfpClose(i);  // 4002a938 jal
    }
    return 0;  // 4002a954
}

inline constexpr std::uint32_t kSndSepRecBase = cell::kernel::sndSepRecBase;
inline constexpr std::uint32_t kSndSepRecStride = 112u;

// Exact port of sndSepCont (PREVIEW KERNEL 0x4001D1F8)
// UPGRADED: mods -- sndSepCont is hookable
// TEN instructions
inline void sndSepCont(void* rec) {
    AOM_MOD_HOOK(sndSepCont, rec);
    static_cast<SndSepPlayer*>(rec)->control &= ~(static_cast<std::uint64_t>(1) << 33);  // 4001d210 / 4001d218
}

// Exact port of sndSepInit (PREVIEW KERNEL 0x4001D2E0):
// UPGRADED: mods -- sndSepInit is hookable
// UNRECOVERABLE: whether the C source declared this void or int.  Nothing writes v0
//   after iosCreateSema returns, so the machine returns the SEMAPHORE HANDLE.  CHOSEN
//   int32_t (reproduce-the-machine); both call sites (ios_vector.h, runtime.h) discard it.
inline int32_t sndSepInit() {
    AOM_MOD_HOOK(sndSepInit);
    const std::int32_t sema = iosCreateSema(1, 1);                          // 4001d2f0 jal
    sndSepSema() = sema;                                                    // 4001d304
    SndSepPlayer* rec = ps2mem::ps2ptr<SndSepPlayer>(kSndSepRecBase) + 31;  // 4001d308: base + 3472
    for (std::int32_t i = 31; i >= 0; --i) {                                // 4001d324 bgez
        rec->state = kSndSepFree;                                           // 4001d314
        rec = rec - 1;                                                      // 4001d328 addiu -112
    }
    return sema;
}

// Exact port of sndSepInitTickParam (PREVIEW KERNEL 0x4001D270):
// UPGRADED: mods -- sndSepInitTickParam is hookable
inline void sndSepInitTickParam(void* buffer, int32_t count, int32_t advance) {
    AOM_MOD_HOOK(sndSepInitTickParam, buffer, count, advance);
    if (count != 32)
        iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
            static_cast<std::uint32_t>(cell::kernel::strSepTickParamMismatch)));  // 4001d288 / 4001d294
    auto* p = static_cast<std::uint8_t*>(buffer);
    SndSepPlayer* const recs = ps2mem::ps2ptr<SndSepPlayer>(kSndSepRecBase);
    for (std::int32_t i = 0; i < 32; ++i) {  // 4001d2b0 v1 = 31; bgez
        recs[i].tickParam =                  // 4001d2b4 sw a0,0(v0)
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p));
        p += advance;  // 4001d2c8 addu a0,a0,s1
    }
}

// Exact port of sndSepPause (PREVIEW KERNEL 0x4001D1E0):
// UPGRADED: mods -- sndSepPause is hookable
inline void sndSepPause(void* rec) {
    AOM_MOD_HOOK(sndSepPause, rec);
    static_cast<SndSepPlayer*>(rec)->control |= (static_cast<std::uint64_t>(1) << 33);  // ld v0,8(a0) / or / sd
}

// Exact port of sndSepPauseAll (PREVIEW KERNEL 0x4001D1B8):
// UPGRADED: mods -- sndSepPauseAll is hookable
inline void sndSepPauseAll(int32_t pause) {
    AOM_MOD_HOOK(sndSepPauseAll, pause);
    sndSepAllPausedFlag() = (pause != 0) ? 1 : 0;
}

// Exact port of sndSepPlayerSrh (PREVIEW KERNEL 0x4001CFA8)
// UPGRADED: online -- does not find a record that plays another player's voice
// UPGRADED: mods -- sndSepPlayerSrh is hookable
// Returns the first live record whose owner +0x10 is non-zero with *(owner+4) == voice and whose
// int16 keys at +0x14/+0x16 match; 0 when none does.
inline int32_t sndSepPlayerSrh(int32_t voice, int32_t key14, int32_t key16) {
    AOM_MOD_HOOK(sndSepPlayerSrh, voice, key14, key16);
    for (std::uint32_t i = 0; i < 32u; ++i) {  // 4001cfcc slti 32
        const std::uint32_t rec = kSndSepRecBase + i * kSndSepRecStride;
        const SndSepPlayer* const r = ps2mem::ps2ptr<const SndSepPlayer>(rec);
        if (r->state == kSndSepFree)
            continue;  // 4001cfe8 beql
        if (r->seqIdx != key14)
            continue;  // 4001cff4
        if (r->seqSubIdx != key16)
            continue;  // 4001d000
        const std::uint32_t owner = r->link;
        if (owner == 0)
            continue;  // 4001d00c
        if (*::kernel::ps2mem::ps2ptr<const std::int32_t>(static_cast<std::uint32_t>(owner + 4u)) != voice)
            continue;                      // 4001d018
        if (isOthersVoice(i, r->node))
            continue;
        return static_cast<int32_t>(rec);  // 4001d020
    }
    return 0;
}

// Exact port of sndSepPlayerSrh2 (PREVIEW KERNEL 0x4001D030)
// sndSepPlayerSrh without the +0x16 key.
// UPGRADED: online -- does not find a record that plays another player's voice
// UPGRADED: mods -- sndSepPlayerSrh2 is hookable
inline int32_t sndSepPlayerSrh2(int32_t voice, int32_t key14) {
    AOM_MOD_HOOK(sndSepPlayerSrh2, voice, key14);
    for (std::uint32_t i = 0; i < 32u; ++i) {  // 4001d054 slti 32
        const std::uint32_t rec = kSndSepRecBase + i * kSndSepRecStride;
        const SndSepPlayer* const r = ps2mem::ps2ptr<const SndSepPlayer>(rec);
        if (r->state == kSndSepFree)
            continue;  // 4001d070 beql
        if (r->seqIdx != key14)
            continue;  // 4001d07c
        const std::uint32_t owner = r->link;
        if (owner == 0)
            continue;  // 4001d088
        if (*::kernel::ps2mem::ps2ptr<const std::int32_t>(static_cast<std::uint32_t>(owner + 4u)) != voice)
            continue;                      // 4001d094
        if (isOthersVoice(i, r->node))
            continue;
        return static_cast<int32_t>(rec);  // 4001d09c
    }
    return 0;
}

// Exact port of sndSepReq (RETAIL KERNEL 0x4001E4F8)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4001CE38 -- a new record also clears flag bit 33
// UPGRADED: mods -- sndSepReq is hookable
// Claims the first free record under the semaphore sndSepInit made (WaitSema/SignalSema are
// SHN_ABS boot-ELF imports) and returns it, or 0 when all 32 are live. t3 is never read.
inline int32_t sndSepReq(uint32_t handlerWord, uint32_t tickWord, uint32_t deleteWord, int32_t node, uint32_t initWord,
                         int32_t type, int32_t link) {
    AOM_MOD_HOOK(sndSepReq, handlerWord, tickWord, deleteWord, node, initWord, type, link);
    const std::int32_t sema = sndSepSema();
    iosWaitSema(sema);  // 4001ce88
    SndSepPlayer* rec = nullptr;
    for (std::uint32_t i = 0; i < 32u; ++i) {  // 4001ceb8 slti 32
        SndSepPlayer* const r = ps2mem::ps2ptr<SndSepPlayer>(kSndSepRecBase + i * kSndSepRecStride);
        if (r->state == kSndSepFree) {
            rec = r;
            break;
        }  // 4001ceac
    }
    if (rec != nullptr) {
        std::uint64_t flags = rec->control;  // 4001cf10
        flags &= 0xFFFFFFFEFFFFFFFFull;
        flags &= 0xFFFFFFFDFFFFFFFFull;  // retail also clears bit 33
        flags &= 0xFFFFFFE3FFFFFFFFull;
        flags |= static_cast<std::uint64_t>(static_cast<std::uint32_t>(type) & 7u) << 34;
        flags |= kSndSepControlFollowGeometry;         // 4001cf3c
        rec->handler = handlerWord;                    // 4001cf20
        rec->tickFn = tickWord;                        // 4001cf28
        rec->deleteFn = deleteWord;                    // 4001cf30
        rec->node = node;                              // 4001cf38
        rec->link = static_cast<std::uint32_t>(link);  // 4001cf40
        rec->control = flags;                          // 4001cf44
        rec->envHook = 0;                              // 4001cf4c
        if (initWord != 0)
            aomcc_sndSep_execInit(initWord, reinterpret_cast<std::uint8_t*>(rec));  // 4001cf50 jalr s2
        rec->state = kSndSepStarting;                                               // 4001cf64
        rec->startTick =                                                            // 4001cf68
            soundTickProcCnt();
    }
    iosSignalSema(sema);  // 4001cf6c
    return static_cast<int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(rec)));
}

// Exact port of sndSepSetDefaultParam (PREVIEW KERNEL 0x4001D158):
// UPGRADED: mods -- sndSepSetDefaultParam is hookable
inline void sndSepSetDefaultParam(void* rec) {
    AOM_MOD_HOOK(sndSepSetDefaultParam, rec);
    SndSepPlayer* const r = static_cast<SndSepPlayer*>(rec);
    r->dirtyParams = 12;
    r->curVol = -1;
    r->curPan = -1.0f;
    r->pan = 64.0f;
    r->volPhaseL = 1;
    r->masTune = 4096;
    r->volPhaseR = 1;
    r->vol = static_cast<std::int16_t>(static_cast<std::int32_t>(  // cvt.w.s, truncating
        r->volScale * 127.0f));
}

// Exact port of sndSepSetPan (PREVIEW KERNEL 0x4001D100):
// UPGRADED: mods -- sndSepSetPan is hookable
inline void sndSepSetPan(void* rec, float pan) {
    AOM_MOD_HOOK(sndSepSetPan, rec, pan);
    if (0x1.0p+0f < pan)
        pan = 0x1.0p+0f;  // 4001d10c bc1tl
    if (pan < -0x1.0p+0f)
        pan = -0x1.0p+0f;                                                                 // 4001d120 bc1tl
    static_cast<SndSepPlayer*>(rec)->pan = static_cast<float>(static_cast<std::int32_t>(  // cvt.w.s then cvt.s.w
        pan * 0x1.f8p+5f + 0x1.0p+6f));                                                   // 63.0f, 64.0f
}

// Exact port of sndSepSetVol (PREVIEW KERNEL 0x4001D0C0):
// UPGRADED: mods -- sndSepSetVol is hookable
inline void sndSepSetVol(void* rec, float vol) {
    AOM_MOD_HOOK(sndSepSetVol, rec, vol);
    SndSepPlayer* const r = static_cast<SndSepPlayer*>(rec);
    const std::int32_t raw = static_cast<std::int32_t>(  // cvt.w.s, truncating
        vol * 0x1.fcp+6f * r->volScale);                 // 127.0f
    std::int32_t v = raw;
    if (raw < 0)
        v = 0;  // movn v0,zero,a1
    if (raw >= 128)
        v = 127;                            // movz v0,a2,v1
    r->vol = static_cast<std::int16_t>(v);  // 4001d0f8 sh v0,40(a0)
}

// Exact port of sndSepStopReq (PREVIEW KERNEL 0x4001D0A8):
// UPGRADED: mods -- sndSepStopReq is hookable
inline void sndSepStopReq(void* rec) {
    AOM_MOD_HOOK(sndSepStopReq, rec);
    static_cast<SndSepPlayer*>(rec)->control |= (static_cast<std::uint64_t>(1) << 32);  // 4001d0b4 / 4001d0bc
}

// Exact port of sndSepStopTypeAll (PREVIEW KERNEL 0x4001D220):
// UPGRADED: mods -- sndSepStopTypeAll is hookable
inline void sndSepStopTypeAll(int32_t type) {
    AOM_MOD_HOOK(sndSepStopTypeAll, type);
    for (std::int32_t i = 0; i < 32; ++i) {  // 4001d260 bgez a2
        SndSepPlayer* const rec =
            ps2mem::ps2ptr<SndSepPlayer>(kSndSepRecBase + static_cast<std::uint32_t>(i) * kSndSepRecStride);
        if (rec->state == kSndSepFree)
            continue;                // 4001d23c beql
        auto& flags = rec->control;  // 4001d244 ld v1,8(a1)
        if (static_cast<std::int32_t>((flags >> 34) & 7) != type)
            continue;
        flags |= (static_cast<std::uint64_t>(1) << 32);  // 4001d254 / 4001d258
    }
}

// Exact port of sndSepRampParams (PREVIEW KERNEL 0x4001C9E0)
// Name invented: not in the binary
// UPGRADED: mods -- sndSepRampParams is hookable
inline void sndSepRampParams(SndSepPlayer* obj) {
    AOM_MOD_HOOK(sndSepRampParams, obj);
    uint32_t sep_id = static_cast<uint32_t>(obj->sepId);

    // Check pause flag at 0x4003353C
    int32_t pause_flag = sndSepAllPausedFlag();

    // Determine target volume value
    float target_vol;
    if (pause_flag != 0) {
        // Paused: check mode bits [34:32] from obj+8
        uint64_t control = obj->control;
        uint32_t mode = static_cast<uint32_t>((control >> 34) & 0x7);
        target_vol = (mode == 1) ? static_cast<float>(obj->vol) : 0.0f;
    } else {
        target_vol = static_cast<float>(obj->vol);
    }

    // Rate-limit volume changes
    int16_t current_vol = obj->curVol;
    float current_vol_f = static_cast<float>(current_vol);

    if (current_vol_f != target_vol) {
        float diff = current_vol_f - target_vol;
        int32_t diff_int = static_cast<int32_t>(diff);
        int16_t new_vol;

        if (current_vol < 0) {
            new_vol = static_cast<int16_t>(target_vol);
        } else if (diff_int <= 0) {
            new_vol = (diff_int < -9) ? static_cast<int16_t>(current_vol + 10) : static_cast<int16_t>(target_vol);
        } else if (diff_int < 10) {
            new_vol = static_cast<int16_t>(target_vol);
        } else {
            new_vol = static_cast<int16_t>(current_vol - 10);
        }

        obj->curVol = new_vol;
        ::kernel::Sg2SepSetParam(static_cast<int32_t>(sep_id), kSg2SepParamMasterVol, static_cast<int32_t>(new_vol), 0);
    }

    // Rate-limit pan changes with double-precision thresholds
    float current_pan = obj->curPan;
    float target_pan = obj->pan;

    if (current_pan != target_pan) {
        if (current_pan < 0.0f) {
            obj->curPan = target_pan;
        } else {
            double diff_d = static_cast<double>(current_pan - target_pan);

            if (diff_d > 0.0) {
                // current > target
                if (diff_d >= 2.5) {
                    double pan_d = static_cast<double>(current_pan) - 2.5;
                    obj->curPan = static_cast<float>(pan_d);
                } else {
                    obj->curPan = target_pan;
                }
            } else {
                // current < target
                if (diff_d > -2.5) {
                    obj->curPan = target_pan;
                } else {
                    double pan_d = static_cast<double>(current_pan) + 2.5;
                    obj->curPan = static_cast<float>(pan_d);
                }
            }
        }
        float final_pan = obj->curPan;
        ::kernel::Sg2SepSetParam(static_cast<int32_t>(sep_id), kSg2SepParamMasterPan, static_cast<int32_t>(final_pan),
                                 0);
    }

    // Process optional flag-based parameters
    uint32_t flags = obj->dirtyParams;

    if (flags & 0x4) {
        int16_t param = obj->masTune;
        ::kernel::Sg2SepSetParam(static_cast<int32_t>(sep_id), kSg2SepParamMasterTune, static_cast<int32_t>(param), 0);
        flags = obj->dirtyParams;  // Reload after potential callback
    }

    if (flags & 0x8) {
        int16_t param1 = obj->volPhaseL;
        int16_t param2 = obj->volPhaseR;
        ::kernel::Sg2SepSetParam(static_cast<int32_t>(sep_id), kSg2SepParamVolPhase, static_cast<int32_t>(param1),
                                 static_cast<int32_t>(param2));
    }

    // Clear processed flags
    obj->dirtyParams = 0;
}

// Exact port of sndSepTickProc (RETAIL KERNEL 0x4001E2C8)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4001CC28 -- a paused record being deleted has flag bit 33 cleared
// UPGRADED: mods -- sndSepTickProc is hookable
inline void sndSepTickProc() {
    AOM_MOD_HOOK(sndSepTickProc);
    std::uint32_t off = 0;   // 4001cc4c  s4 = 0
    std::int32_t left = 31;  // 4001cc3c  s2 = 31

    // The shared tail each record ends in.
    enum class Tail {
        deleteRecord,  // 4001cd14
        stop,          // 4001cdb0
        end,           // 4001cdbc
        next,          // 4001ce04
    };
    do {
        SndSepPlayer* const rec = ps2mem::ps2ptr<SndSepPlayer>(kSndSepRecBase + off);  // 4001cc68/6c
        const std::int32_t state = rec->state;                                         // 4001cc70
        bool ran = false;                                                              // 4001cc78  s1 = 0
        std::uint64_t flags = 0;                                                       // v1, `ld 8(s0)`
        std::uint32_t del = 0;                                                         // v0, `lw 0x40(s0)`
        std::uint32_t tickFn = 0;                                                      // v0, `lw 0x38(s0)`
        std::int32_t r = 0;                                                            // v0/v1

        const Tail tail = [&]() {
            if (state != kSndSepStarting) {
                if (state < kSndSepPlaying)
                    return Tail::next;                     // 4001cc80
                if (state != kSndSepPlaying) {             // 4001cc88
                    if (state != kSndSepPaused)            // 4001cc90 beql
                        return Tail::next;                 // 4001cc98
                    flags = rec->control;                  // 4001cc94 delay
                    if (((flags >> 32) & 1u) == 0) {       // 4001cdd8
                        if (((flags >> 33) & 1u) == 0) {   // 4001cdf0/f8 beql
                            rec->state = kSndSepStarting;  // 4001cdfc delay
                        }
                        return Tail::next;  // 4001ce00
                    }
                    rec->tickFn = 0;
                    rec->control = flags & 0xFFFFFFFDFFFFFFFFull;  // retail: bit 33 cleared
                    del = rec->deleteFn;                           // 4001cd14
                    return Tail::deleteRecord;
                }
            } else {
                // 4001cca0
                bool started = false;          // the beql at 4001ccd8 skips the delete below
                r = aomcc_sndSep_execHandler(  // 4001cca4 jalr
                    rec->handler, reinterpret_cast<std::uint8_t*>(rec));
                if (r != 0) {             // 4001ccac bnel
                    del = rec->deleteFn;  // 4001ccb0 delay
                } else {
                    const std::uint32_t owner = rec->link;        // 4001ccb4
                    const std::int32_t h = Sg2SepPlay(            // 4001ccc4 jal
                        *::kernel::ps2mem::ps2ptr<std::int32_t>(  // 4001ccc0 a0
                            static_cast<std::uint32_t>(owner + 4u)),
                        rec->seqIdx,     // 4001ccbc a1 (lh)
                        rec->seqSubIdx,  // 4001ccc8 a2 (lh)
                        0);              // 4001ccb8 a3
                    rec->sepId = h;      // 4001ccd0
                    // 4001cccc `slti v1,v0,0` + 4001ccd4 `movz v0,s1,v1`: the value the beql tests is
                    // h when h < 0, and `ran` otherwise. Written as the machine builds it rather than
                    // simplified to `h >= 0`, which would silently depend on ran still being 0 here.
                    const std::int32_t sel = (h < 0) ? h : ran;  // 4001cccc/ccd4
                    if (sel == 0) {                              // 4001ccd8 beql
                        rec->state = kSndSepPlaying;             // 4001ccdc delay
                        ran = true;                              // 4001cd00
                        started = true;
                    } else {
                        del = rec->deleteFn;  // 4001cce0
                    }
                }
                if (!started) {
                    // 4001cce4
                    if (del != 0) {                                                          // 4001cce4 beql
                        aomcc_sndSep_execDelete(del, reinterpret_cast<std::uint8_t*>(rec));  // 4001ccec jalr
                    }
                    rec->state = kSndSepFree;  // 4001cce8 / ccf8
                }
                // BOTH arms land on 4001cd04, so this block falls INTO the status check.
            }

            if (Sg2SepStatus(rec->sepId) == 0) {  // 4001cd04/08
                del = rec->deleteFn;              // 4001cd14
                return Tail::deleteRecord;
            }
            flags = rec->control;  // 4001cd10 bnel delay
            if (((flags >> 32) & 1u) != 0)
                return Tail::stop;             // 4001cd30/38
            if (((flags >> 33) & 1u) != 0) {   // 4001cd40/48 beql
                Sg2SepStopSndOff(rec->sepId);  // 4001cd50/54
                rec->state = kSndSepPaused;    // 4001cd5c
                return Tail::end;              // 4001cd58
            }
            tickFn = rec->tickFn;  // 4001cd4c delay
            if (tickFn == 0)
                return Tail::end;                                                     // 4001cd60
            r = aomcc_sndSep_execTick(tickFn, reinterpret_cast<std::uint8_t*>(rec));  // 4001cd68 jalr
            if (r == 1)
                return Tail::stop;  // 4001cd74
            if (r < 2) {            // 4001cd78/7c
                if (r == 0)
                    ran = true;    // 4001cd84/88 beql
                return Tail::end;  // 4001cd8c
            }
            if (r == 2)
                return Tail::stop;  // 4001cd98
            if (r == 3) {           // 4001cda0 beql
                rec->tickFn = 0;    // 4001cda4 delay
            }
            return Tail::end;  // 4001cda8
        }();

        if (tail == Tail::deleteRecord) {
            if (del != 0) {                                                          // 4001cd18 beql
                aomcc_sndSep_execDelete(del, reinterpret_cast<std::uint8_t*>(rec));  // 4001cd20 jalr
            }
            rec->state = kSndSepFree;  // 4001cd1c / cd2c, then 4001cd28 j 4001cdbc
        } else if (tail == Tail::stop) {
            Sg2SepStop(rec->sepId);  // 4001cdb0/b4
            rec->tickFn = 0;         // 4001cdb8
        }
        if (tail != Tail::next && ran)
            sndSepRampParams(rec);  // 4001cdbc/c4 beql

        --left;                   // every path decrements s2 exactly once, in a delay slot before the test
        off += kSndSepRecStride;  // 4001ce08 delay
    } while (left >= 0);  // 4001ce04 bgez
}  // 4001ce30 jr ra

// Exact port of soundGetTickProcCnt (PREVIEW KERNEL 0x4001D7E8)
// UPGRADED: mods -- soundGetTickProcCnt is hookable
// THREE instructions
inline int32_t soundGetTickProcCnt() {
    AOM_MOD_HOOK(soundGetTickProcCnt);
    return soundTickProcCnt();
}

// Exact port of soundSetRevMode (PREVIEW KERNEL 0x4001D7F8)
// UPGRADED: mods -- soundSetRevMode is hookable
inline void soundSetRevMode(int32_t clear, int32_t mask) {
    AOM_MOD_HOOK(soundSetRevMode, clear, mask);
    std::int32_t* cell = &sg2NicoReverbMode();  // sg2NicoReverbMode
    if (clear == 0) {
        *cell = *cell | mask;  // 4001d808 / 0c / 14
    } else {
        *cell = *cell & ~mask;  // 4001d818 / 20 / 24 / 2c
    }
}

// Exact port of tickProcSound (PREVIEW KERNEL 0x4001D6E8):
// UPGRADED: mods -- tickProcSound is hookable
inline void tickProcSound(int32_t mode) {
    AOM_MOD_HOOK(tickProcSound, mode);
    std::int32_t* cur = &soundTickStopMode();  // sect-5 symBase 0x40032bf0 + 0x958
    if (*cur != mode) {                        // 4001d6f4/4001d700
        if (mode != 0) {                       // 4001d708
            Sg2DspSetMasterVolume(0, 0, 0);    // 4001d714
            Sg2DspSetMasterVolume(1, 0, 0);    // 4001d724
        } else {
            Sg2DspSetMasterVolumeMax();  // 4001d738
        }
    }
    // 4001d744 re-LOADS the cell; the Sg2Dsp calls above sit between the two reads.
    if (mode != 0 && *cur != 0) {  // 4001d740 / bnel 4001d748
        *cur = mode;               // 4001d74c
        return;
    }
    if (Sg2RemoteSyncStatus() == 0) {  // 4001d750 / bnel 4001d758
        Sg2CtrlTickProc();             // 4001d760
    }
    ++soundTickProcCnt();  // soundTickProcCnt, 4001d770/74, stored 4001d77c
    Sg2ExPcmTickProc();    // 4001d778
    // sect-11 NOBITS base 0x40036C40 + 0x8774C / + 0x87748; neither jalr sets an argument register.
    if (std::int32_t pcmTick = pcmTickProcFunc()) {              // 4001d784 / beql 4001d788
        aomcc_pcmTickProc(static_cast<std::uint32_t>(pcmTick));  // 4001d790
    }
    if (std::int32_t adpcmTick = adpcmTickProcFunc()) {  // 4001d79c / beql 4001d7a0
        // The cell holds a PS2 .text word over a region committed as DATA, so the raw jalr
        // jumped into non-executable memory; routed through the link_bridges.h choke point.
        aomcc_adpcmTickProc(static_cast<std::uint32_t>(adpcmTick));  // 4001d7a8
    }
    *cur = mode;  // 4001d7a4 / 4001d7b0
}

// Exact port of waitVscheduler (PREVIEW KERNEL 0x4001A308):
// UPGRADED: mods -- waitVscheduler is hookable
inline void waitVscheduler() {
    AOM_MOD_HOOK(waitVscheduler);
    iosSendMsg(static_cast<int32_t>(cell::kernel::vschedMsgQueue), nullptr, 1);
}

}  // namespace kernel
