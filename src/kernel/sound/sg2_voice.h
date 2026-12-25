#pragma once
#include <cstddef>
#include "../kernel_decls.h"
#include "sg2_slot_struct.h"

namespace kernel {
// Exact port of Sg2SlotBlock (RETAIL KERNEL 0x40029818)
// UPGRADED: mods -- Sg2SlotBlock is hookable
inline void Sg2SlotBlock(int32_t type, int32_t index) {
    AOM_MOD_HOOK(Sg2SlotBlock, type, index);
    int32_t* const counter = reinterpret_cast<int32_t*>(&sg2SlotAllocStamp());  // sect11 +0xA2160
    Sg2Slot* const rec = &sg2SlotTable()[index];
    const int32_t stamp = *counter;
    *counter = stamp + 1;
    rec->flags = 0;
    rec->type = type;
    rec->allocStamp = stamp;
    rec->slotClass = -1;
    rec->ch = -1;
    rec->priority = -1;
}

// Exact port of Sg2SlotCheckSlotClass (RETAIL KERNEL 0x400298B8)
// UPGRADED: mods -- Sg2SlotCheckSlotClass is hookable
inline int32_t Sg2SlotCheckSlotClass(int32_t slotClass) {
    AOM_MOD_HOOK(Sg2SlotCheckSlotClass, slotClass);
    Sg2Slot* p = sg2SlotTable();
    bool answer = false;
    for (int32_t i = 0; i < 48; ++i) {
        const int32_t flags = p->flags;
        if ((flags & kSg2SlotInUse) != 0 &&  // andi 0x0001
            p->slotClass                     // lw v0,12(v1)
                == slotClass) {
            answer = true;  // addiu a2,zero,1
            break;          // falls straight to the jr ra
        }
        ++p;  // addiu v1,v1,224
    }
    return answer;  // daddu v0,a2,zero
}

// Exact port of Sg2SlotEnvTbl (RETAIL KERNEL 0x4002BC28)
// UPGRADED: mods -- Sg2SlotEnvTbl is hookable
inline void Sg2SlotEnvTbl(char* out) {
    AOM_MOD_HOOK(Sg2SlotEnvTbl, out);
    out[0] = '\0';  // sb v1,0(s3) with *(u8*)0x40036430
    for (std::int32_t i = 0; i < 48;) {
        const std::int32_t lv = Sg2RemoteGetSlotReleaseLv(i);  // jal 0x400245A8
        ++i;                                                   // addiu s0,s1,1 (delay slot)
        char scratch[16];                                      // caller frame sp+0..15
        std::sprintf(scratch, "%04x ", lv);                    // jal sprintf
        if (i % 12 == 0)
            std::strcat(scratch, "\n");  // div/mfhi + bnel (LIKELY)
        std::strcat(out, scratch);       // jal strcat
    }
}

// Exact port of Sg2SlotFindLoop (RETAIL KERNEL 0x40029910)
// UPGRADED: mods -- Sg2SlotFindLoop is hookable
inline int32_t Sg2SlotFindLoop(int32_t* outSlots) {
    AOM_MOD_HOOK(Sg2SlotFindLoop, outSlots);
    Sg2Slot* p = sg2SlotTable();
    int32_t count = 0;
    for (int32_t i = 0; i < 48; ++i) {
        const int32_t flags = p->flags;
        if ((flags & kSg2SlotLoop) != 0) {  // andi 0x0004 / beq
            outSlots[count] = i;            // sw v1,0(a0); addiu a0,a0,4
            ++count;                        // addiu a2,a2,1
        }
        ++p;  // addiu a1,a1,224
    }
    return count;  // daddu v0,a2,zero
}

// Exact port of Sg2SlotFindSlotClass (RETAIL KERNEL 0x40029AE8)
// UPGRADED: mods -- Sg2SlotFindSlotClass is hookable
inline int32_t Sg2SlotFindSlotClass(int32_t* outSlots, int32_t slotClass) {
    AOM_MOD_HOOK(Sg2SlotFindSlotClass, outSlots, slotClass);
    Sg2Slot* p = sg2SlotTable();
    int32_t count = 0;
    for (int32_t i = 0; i < 48; ++i) {
        const int32_t flags = p->flags;
        if ((flags & kSg2SlotInUse) != 0 &&  // andi 0x0001
            p->slotClass                     // lw v0,12(a2)
                == slotClass) {
            outSlots[count] = i;  // sw v1,0(a0); addiu a0,a0,4
            ++count;              // addiu a3,a3,1
        }
        ++p;  // addiu a2,a2,224
    }
    return count;  // daddu v0,a3,zero
}

// Exact port of Sg2SlotFindSlotClassCh (RETAIL KERNEL 0x40029B38)
// UPGRADED: mods -- Sg2SlotFindSlotClassCh is hookable
inline int32_t Sg2SlotFindSlotClassCh(int32_t* outSlots, int32_t slotClass, int32_t ch) {
    AOM_MOD_HOOK(Sg2SlotFindSlotClassCh, outSlots, slotClass, ch);
    Sg2Slot* p = sg2SlotTable();
    int32_t count = 0;
    for (int32_t i = 0; i < 48; ++i) {
        const int32_t flags = p->flags;
        if ((flags & kSg2SlotInUse) != 0 &&
            p->slotClass  // lw v0,12(v1)
                == slotClass &&
            p->ch  // lw v0,20(v1)
                == ch) {
            outSlots[count] = i;  // sw a3,0(a0); addiu a0,a0,4
            ++count;              // addiu t0,t0,1
        }
        ++p;  // addiu v1,v1,224
    }
    return count;  // daddu v0,t0,zero
}

// Exact port of Sg2SlotFindSlotClassChNote (RETAIL KERNEL 0x40029B98)
// UPGRADED: mods -- Sg2SlotFindSlotClassChNote is hookable
inline int32_t Sg2SlotFindSlotClassChNote(int32_t* outSlots, int32_t slotClass, int32_t ch, int32_t note) {
    AOM_MOD_HOOK(Sg2SlotFindSlotClassChNote, outSlots, slotClass, ch, note);
    Sg2Slot* p = sg2SlotTable();
    int32_t count = 0;
    for (int32_t i = 0; i < 48; ++i) {
        const int32_t flags = p->flags;
        if ((flags & kSg2SlotInUse) != 0 &&
            p->slotClass  // lw v0,12(v1)
                == slotClass &&
            p->ch  // lw v0,20(v1)
                == ch &&
            p->note  // lw v0,36(v1)
                == note) {
            outSlots[count] = i;  // sw t0,0(a0); addiu a0,a0,4
            ++count;              // addiu t1,t1,1
        }
        ++p;  // addiu v1,v1,224
    }
    return count;  // daddu v0,t1,zero
}

// Exact port of Sg2SlotFindSlotClassChSsaBaseNote (RETAIL KERNEL 0x40029C00)
// UPGRADED: mods -- Sg2SlotFindSlotClassChSsaBaseNote is hookable
inline int32_t Sg2SlotFindSlotClassChSsaBaseNote(int32_t* outSlots, int32_t slotClass, int32_t ch, int32_t ssa,
                                                 int32_t baseNote) {
    AOM_MOD_HOOK(Sg2SlotFindSlotClassChSsaBaseNote, outSlots, slotClass, ch, ssa, baseNote);
    Sg2Slot* p = sg2SlotTable();
    int32_t count = 0;
    for (int32_t i = 0; i < 48; ++i) {
        const int32_t flags = p->flags;
        if ((flags & kSg2SlotInUse) != 0 &&
            p->slotClass  // lw v0,12(v1)
                == slotClass &&
            p->ch  // lw v0,20(v1)
                == ch &&
            p->ssa  // lw v0,96(v1)
                == ssa &&
            p->baseNote  // lw v0,40(v1)
                == baseNote) {
            outSlots[count] = i;  // sw t1,0(a0); addiu a0,a0,4
            ++count;              // addiu t2,t2,1
        }
        ++p;  // addiu v1,v1,224
    }
    return count;  // daddu v0,t2,zero
}

// Exact port of Sg2SlotFindVab (RETAIL KERNEL 0x40029958)
// UPGRADED: mods -- Sg2SlotFindVab is hookable
inline int32_t Sg2SlotFindVab(int32_t* outSlots, int32_t vabId) {
    AOM_MOD_HOOK(Sg2SlotFindVab, outSlots, vabId);
    Sg2Slot* p = sg2SlotTable();
    int32_t count = 0;
    for (int32_t i = 0; i < 48; ++i) {
        const int32_t flags = p->flags;
        if ((flags & kSg2SlotInUse) != 0 &&  // andi 0x0001
            p->vab                           // lw v0,16(a2)
                == vabId) {
            outSlots[count] = i;  // sw v1,0(a0); addiu a0,a0,4
            ++count;              // addiu a3,a3,1
        }
        ++p;  // addiu a2,a2,224
    }
    return count;  // daddu v0,a3,zero
}

// Exact port of Sg2SlotFindVabCh (RETAIL KERNEL 0x400299A8)
// UPGRADED: mods -- Sg2SlotFindVabCh is hookable
inline int32_t Sg2SlotFindVabCh(int32_t* outSlots, int32_t vabId, int32_t ch) {
    AOM_MOD_HOOK(Sg2SlotFindVabCh, outSlots, vabId, ch);
    Sg2Slot* p = sg2SlotTable();
    int32_t count = 0;
    for (int32_t i = 0; i < 48; ++i) {
        const int32_t flags = p->flags;
        if ((flags & kSg2SlotInUse) != 0 &&
            p->vab  // lw v0,16(v1)
                == vabId &&
            p->ch  // lw v0,20(v1)
                == ch) {
            outSlots[count] = i;  // sw a3,0(a0); addiu a0,a0,4
            ++count;              // addiu t0,t0,1
        }
        ++p;  // addiu v1,v1,224
    }
    return count;  // daddu v0,t0,zero
}

// Exact port of Sg2SlotFindVabChNote (RETAIL KERNEL 0x40029A08)
// UPGRADED: mods -- Sg2SlotFindVabChNote is hookable
inline int32_t Sg2SlotFindVabChNote(int32_t* outSlots, int32_t vabId, int32_t ch, int32_t note) {
    AOM_MOD_HOOK(Sg2SlotFindVabChNote, outSlots, vabId, ch, note);
    Sg2Slot* p = sg2SlotTable();
    int32_t count = 0;
    for (int32_t i = 0; i < 48; ++i) {
        const int32_t flags = p->flags;
        if ((flags & kSg2SlotInUse) != 0 &&
            p->vab  // lw v0,16(v1)
                == vabId &&
            p->ch  // lw v0,20(v1)
                == ch &&
            p->note  // lw v0,36(v1)
                == note) {
            outSlots[count] = i;  // sw t0,0(a0); addiu a0,a0,4
            ++count;              // addiu t1,t1,1
        }
        ++p;  // addiu v1,v1,224
    }
    return count;  // daddu v0,t1,zero
}

// Exact port of Sg2SlotFindVabChSsaBaseNote (RETAIL KERNEL 0x40029A70)
// UPGRADED: mods -- Sg2SlotFindVabChSsaBaseNote is hookable
inline int32_t Sg2SlotFindVabChSsaBaseNote(int32_t* outSlots, int32_t vabId, int32_t ch, int32_t ssa,
                                           int32_t baseNote) {
    AOM_MOD_HOOK(Sg2SlotFindVabChSsaBaseNote, outSlots, vabId, ch, ssa, baseNote);
    Sg2Slot* p = sg2SlotTable();
    int32_t count = 0;
    for (int32_t i = 0; i < 48; ++i) {
        const int32_t flags = p->flags;
        if ((flags & kSg2SlotInUse) != 0 &&
            p->vab  // lw v0,16(v1)
                == vabId &&
            p->ch  // lw v0,20(v1)
                == ch &&
            p->ssa  // lw v0,96(v1)
                == ssa &&
            p->baseNote  // lw v0,40(v1)
                == baseNote) {
            outSlots[count] = i;  // sw t1,0(a0); addiu a0,a0,4
            ++count;              // addiu t2,t2,1
        }
        ++p;  // addiu v1,v1,224
    }
    return count;  // daddu v0,t2,zero
}

// Exact port of Sg2SlotFree (RETAIL KERNEL 0x40029888)
// UPGRADED: mods -- Sg2SlotFree is hookable
inline void Sg2SlotFree(int32_t index) {
    AOM_MOD_HOOK(Sg2SlotFree, index);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    if (rec->type > 0)
        rec->type = 0;  // bgtzl a0 + delay-slot sw
}

// Exact port of Sg2SlotFreeSearch (RETAIL KERNEL 0x40027688)
// UPGRADED: mods -- Sg2SlotFreeSearch is hookable
// UNRECOVERABLE: for any a0 outside {0,1,2} the ladder reaches the DIntr with s0/s1/s2 NEVER
//   ASSIGNED -- they still hold the caller's callee-saved values, so the range is whatever was
//   in those registers. Nothing in the disassembly encodes a range there. CHOICE: begin == end,
//   i.e. scan nothing and return -1; tie-breaker is that the found-path is destructive, so a
//   guessed range could erase a live voice. Same choice, same reason, as Sg2SlotSearchParam.
// 🛑 DESTRUCTIVE. Do not route a predicate through this -- it resets 43 fields of the record it
//   returns. That mistake has already been made once in this family (Sg2SlotCheckSlotClass).
// HOST EQUIVALENT (rule 4a): DIntr/EIntr -> iosDI()/iosEI(); the host pair carries no nesting
//   state, so the binary's `EIntr only if DIntr returned non-zero` has nothing to test.
// STORAGE: raw 1:1 records at 0x400D8DB0 and the counter at 0x400D8DA0, NOT getSg2VoiceSystem().
inline int32_t Sg2SlotFreeSearch(int32_t mode) {
    AOM_MOD_HOOK(Sg2SlotFreeSearch, mode);
    int32_t begin = 0;   // s2
    int32_t end = 0;     // s1
    int32_t cursor = 0;  // s0 / t9
    if (mode == 0 || mode == 1 || mode == 2) {
        const std::uint32_t ctr = *::kernel::ps2mem::ps2ptr<std::uint32_t>(  // lw a0,8544(v0)
            static_cast<std::uint32_t>(cell::kernel::sg2SlotAllocStamp));
        if (mode == 1) {
            begin = 24;
            end = 48;
            cursor = static_cast<int32_t>(ctr % 24u) + 24;
        } else if (mode == 0) {
            begin = 0;
            end = 24;
            cursor = static_cast<int32_t>(ctr % 24u);
        } else {
            begin = 0;
            end = 48;
            cursor = static_cast<int32_t>(ctr % 48u);
        }
    }
    iosDI();  // jal 0x4010FB20 DIntr

    int32_t found = -1;                      // sw v1(-1),0(sp)
    for (int32_t n = begin; n < end; ++n) {  // slt v0,a1,s1 / bne v1,zero
        Sg2Slot* const rec = &sg2SlotTable()[cursor];
        if (rec->type == 0) {
            found = cursor;                                                 // sw t9,0(sp)
            rec->lfoPitchTblStart = cell::kernel::sg2SlotDefaultLfoTable;   // 400260fc sw
            rec->lfoPitchTbl = cell::kernel::sg2SlotDefaultLfoTable;        // 4002610c sw
            rec->volPhaseR = 1;                                             // 40026114 sh
            rec->volPhaseL = 1;                                             // 4002611c sh
            rec->lfoPitchTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;  // 4002613c sw
            rec->lfoVolTblStart = cell::kernel::sg2SlotDefaultLfoTable;     // 40026144 sw
            rec->lfoVolTbl = cell::kernel::sg2SlotDefaultLfoTable;          // 4002614c sw
            rec->lfoVolTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;    // 40026154 sw
            rec->flags = 0;                                                 // 4002616c sw
            rec->allocStamp = 0;                                            // 40026170 sw
            rec->type = 0;                                                  // 40026174 sw
            rec->age = 0;                                                   // 40026178 sw
            rec->group = -1;                                                // 40026180 sw
            rec->priority = -1;                                             // 40026188 sw
            rec->masVolR = 127;                                             // 40026190 sw
            rec->masVolL = 127;                                             // 40026198 sw
            rec->baseVol = 127;                                             // 400261a0 sw
            rec->seMasVol = 127;                                            // 400261ac sw
            rec->basePan = 64;                                              // 400261b4 sw
            rec->masPan = 64;                                               // 400261b8 sw
            rec->pan = -1;                                                  // 400261c0 sw
            rec->vol = -1;                                                  // 400261c8 sw
            rec->directPitch = 4096;                                        // 400261cc sw
            rec->masTune = 4096;                                            // 400261d0 sw
            rec->fineTune = 0;                                              // 400261d8 sw
            rec->bendRange = 0;                                             // 400261dc sw
            rec->bendValue = 64;                                            // 400261e4 sw
            rec->lfoVolDepth = 0;                                           // 400261ec sw
            rec->lfoPitchSpeed = 0;                                         // 400261f4 sw
            rec->lfoVolDepth = 0;                                           // 400261f8 sw
            rec->lfoVolSpeed = 0;                                           // 40026200 sw
            rec->outVolR = -1;                                              // 40026208 sw
            rec->outVolL = -1;                                              // 4002620c sw
            rec->portaAcc = 0.0f;                                           // 40026214 swc1
            rec->portaTargetNote = -1;                                      // 40026218 sw
            rec->portaNote = -1;                                            // 4002621c sw
            rec->portaStartNote = -1;                                       // 40026224 sw
            rec->portaRate = 0.0f;                                          // 4002622c swc1
            rec->timePanAcc = 0.0f;                                         // 40026234 swc1
            rec->flags = 0;                                                 // 40026238 sw
            rec->type = 5;                                                  // 4002623c sw
            rec->priority = -1;                                             // 40026244 sw
            rec->timePitchAcc = 0.0f;                                       // 4002624c swc1
            rec->timeVolAcc = 0.0f;                                         // 40026254 swc1
            rec->ch = -1;                                                   // 4002625c sw
            rec->slotClass = -1;                                            // 40026268 sw
            break;                                                          // beq zero,zero,0x400262F4
        }
        ++cursor;  // addiu t9,t9,1
        if (cursor >= end)
            cursor = begin;  // movz t9,s2,v0 (delay slot)
    }
    iosEI();       // jal 0x4010FB70 EIntr
    return found;  // lw v0,0(sp)
}

// Exact port of Sg2SlotFreeSearchTerm (RETAIL KERNEL 0x40027A90)
// UPGRADED: mods -- Sg2SlotFreeSearchTerm is hookable
// UNRECOVERABLE: same uninitialised-s0/s1 fall-through as Sg2SlotFreeSearch for a0 outside
//   {0,1,2}; same CHOICE (empty range -> -1) for the same reason.
// 🛑 DESTRUCTIVE, and the reset block is byte-identical to Sg2SlotFreeSearch's -- diffed store
//   for store from the symbolic address simulation of 0x400263B8..0x4002663C.
// HOST EQUIVALENT (rule 4a): DIntr/EIntr -> iosDI()/iosEI().
// STORAGE: raw 1:1 records at 0x400D8DB0, NOT getSg2VoiceSystem().
inline int32_t Sg2SlotFreeSearchTerm(int32_t mode) {
    AOM_MOD_HOOK(Sg2SlotFreeSearchTerm, mode);
    int32_t top = 0;     // s0
    int32_t bottom = 1;  // s1 -- top < bottom == empty
    if (mode == 1) {
        top = 47;
        bottom = 24;
    } else if (mode == 0) {
        top = 23;
        bottom = 0;
    } else if (mode == 2) {
        top = 47;
        bottom = 0;
    }
    iosDI();  // jal 0x4010FB20 DIntr

    int32_t found = -1;                        // sw v1(-1),0(sp)
    for (int32_t i = top; i >= bottom; --i) {  // slt v0,t8,s1 / beq v0,zero
        Sg2Slot* const rec = &sg2SlotTable()[i];
        if (rec->type == 0) {
            found = i;  // 400264d8 sw t8,0(sp)
            // Same 46-store reset as Sg2SlotFreeSearch above; 0x400263B8..0x4002663C.
            rec->lfoPitchTblStart = cell::kernel::sg2SlotDefaultLfoTable;   // 400264d0 sw
            rec->lfoPitchTbl = cell::kernel::sg2SlotDefaultLfoTable;        // 400264e0 sw
            rec->volPhaseR = 1;                                             // 400264e8 sh
            rec->volPhaseL = 1;                                             // 400264f0 sh
            rec->lfoPitchTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;  // 40026510 sw
            rec->lfoVolTblStart = cell::kernel::sg2SlotDefaultLfoTable;     // 40026518 sw
            rec->lfoVolTbl = cell::kernel::sg2SlotDefaultLfoTable;          // 40026520 sw
            rec->lfoVolTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;    // 40026528 sw
            rec->flags = 0;                                                 // 40026548 sw
            rec->allocStamp = 0;                                            // 4002654c sw
            rec->type = 0;                                                  // 40026550 sw
            rec->age = 0;                                                   // 40026554 sw
            rec->group = -1;                                                // 40026558 sw
            rec->priority = -1;                                             // 40026560 sw
            rec->masVolR = 127;                                             // 40026564 sw
            rec->masVolL = 127;                                             // 4002656c sw
            rec->baseVol = 127;                                             // 40026574 sw
            rec->seMasVol = 127;                                            // 40026580 sw
            rec->basePan = 64;                                              // 40026588 sw
            rec->masPan = 64;                                               // 4002658c sw
            rec->pan = -1;                                                  // 40026594 sw
            rec->vol = -1;                                                  // 4002659c sw
            rec->directPitch = 4096;                                        // 400265a0 sw
            rec->masTune = 4096;                                            // 400265a4 sw
            rec->fineTune = 0;                                              // 400265ac sw
            rec->bendRange = 0;                                             // 400265b0 sw
            rec->bendValue = 64;                                            // 400265b8 sw
            rec->lfoVolDepth = 0;                                           // 400265c0 sw
            rec->lfoPitchSpeed = 0;                                         // 400265c8 sw
            rec->lfoVolDepth = 0;                                           // 400265cc sw
            rec->lfoVolSpeed = 0;                                           // 400265d4 sw
            rec->outVolR = -1;                                              // 400265dc sw
            rec->outVolL = -1;                                              // 400265e0 sw
            rec->portaAcc = 0.0f;                                           // 400265e8 swc1
            rec->portaTargetNote = -1;                                      // 400265ec sw
            rec->portaNote = -1;                                            // 400265f0 sw
            rec->portaStartNote = -1;                                       // 400265f8 sw
            rec->portaRate = 0.0f;                                          // 40026600 swc1
            rec->timePanAcc = 0.0f;                                         // 40026608 swc1
            rec->flags = 0;                                                 // 4002660c sw
            rec->type = 5;                                                  // 40026610 sw
            rec->priority = -1;                                             // 40026618 sw
            rec->timePitchAcc = 0.0f;                                       // 40026620 swc1
            rec->timeVolAcc = 0.0f;                                         // 40026628 swc1
            rec->ch = -1;                                                   // 40026630 sw
            rec->slotClass = -1;                                            // 4002663c sw
            break;                                                          // beq zero,zero,0x400266B4
        }
    }
    iosEI();       // jal 0x4010FB70 EIntr
    return found;  // lw v0,0(sp)
}

// Exact port of Sg2SlotGetPan (RETAIL KERNEL 0x4002A8D0)
// UPGRADED: mods -- Sg2SlotGetPan is hookable
inline int32_t Sg2SlotGetPan(int32_t index) {
    AOM_MOD_HOOK(Sg2SlotGetPan, index);
    const Sg2Slot* const rec = &sg2SlotTable()[index];
    return rec->pan;
}

// Exact port of Sg2SlotGetSlotClassIdx (RETAIL KERNEL 0x40027668)
// UPGRADED: mods -- Sg2SlotGetSlotClassIdx is hookable
inline int32_t Sg2SlotGetSlotClassIdx() {
    AOM_MOD_HOOK(Sg2SlotGetSlotClassIdx);
    int32_t* const cell = &sg2SlotClassCounter();
    const int32_t cur = *cell;
    *cell = cur + 1;
    return cur;
}

// Exact port of Sg2SlotGetVol (RETAIL KERNEL 0x4002A8B0)
// UPGRADED: mods -- Sg2SlotGetVol is hookable
inline int32_t Sg2SlotGetVol(int32_t index) {
    AOM_MOD_HOOK(Sg2SlotGetVol, index);
    const Sg2Slot* const rec = &sg2SlotTable()[index];
    return rec->vol;
}

// Exact port of Sg2SlotGetVolShiftDownParam (RETAIL KERNEL 0x4002AFE8)
// UPGRADED: mods -- Sg2SlotGetVolShiftDownParam is hookable
inline int32_t Sg2SlotGetVolShiftDownParam() {
    AOM_MOD_HOOK(Sg2SlotGetVolShiftDownParam);
    return sg2SlotVolShiftDown();
}

// Exact port of Sg2SlotInit (RETAIL KERNEL 0x4002B9B0)
// UPGRADED: mods -- Sg2SlotInit is hookable
inline int32_t Sg2SlotInit() {
    AOM_MOD_HOOK(Sg2SlotInit);
    sg2SlotOutputMode() = 2;                              // 4002a2c8
    sg2SlotVolShiftDown() = 1;                            // 4002a2d0
    reinterpret_cast<int32_t&>(sg2SlotAllocStamp()) = 0;  // 4002a2f0
    sg2SlotClassCounter() = 0;                            // 4002a2f8
    sg2SlotNoiseBitsSent() = -1;                          // 4002a2e0
    sg2SlotKeyOffBits()[0] = 0x00FFFFFF;                  // 4002a2e8
    sg2SlotReverbBits()[0] = 0;                           // 4002a300
    sg2SlotNoiseBits()[0] = 0;                            // 4002a308
    sg2SlotReverbBitsSent() = -1;                         // 4002a310
    sg2SlotKeyOnBits()[0] = 0;                            // 4002a318
    sg2SlotReverbBitsHi() = 0;                            // 4002a320
    sg2SlotNoiseBitsHi() = 0;                             // 4002a324
    sg2SlotReverbBitsSentHi() = -1;                       // 4002a328
    sg2SlotNoiseBitsSentHi() = -1;                        // 4002a32c
    sg2SlotKeyOnBitsHi() = 0;                             // 4002a330
    sg2SlotKeyOffBitsHi() = 0x00FFFFFF;                   // 4002a334

    for (int32_t i = 0; i < 48; ++i) {  // addiu a1,a1,-1 / bgez a1
        Sg2Slot* const rec = &sg2SlotTable()[i];
        rec->flags = 0;                                                 // 4002a33c
        rec->allocStamp = 0;                                            // 4002a340
        rec->type = 0;                                                  // 4002a344
        rec->age = 0;                                                   // 4002a348
        rec->group = -1;                                                // 4002a34c
        rec->priority = -1;                                             // 4002a350
        rec->masVolR = 127;                                             // 4002a354
        rec->masVolL = 127;                                             // 4002a358
        rec->baseVol = 127;                                             // 4002a35c
        rec->seMasVol = 127;                                            // 4002a360
        rec->basePan = 64;                                              // 4002a364
        rec->masPan = 64;                                               // 4002a368
        rec->pan = -1;                                                  // 4002a36c
        rec->vol = -1;                                                  // 4002a370
        rec->directPitch = 4096;                                        // 4002a374
        rec->masTune = 4096;                                            // 4002a378
        rec->fineTune = 0;                                              // 4002a37c
        rec->bendRange = 0;                                             // 4002a380
        rec->bendValue = 64;                                            // 4002a384
        rec->volPhaseR = 1;                                             // 4002a388 sh
        rec->volPhaseL = 1;                                             // 4002a38c sh
        rec->lfoPitchTblStart = cell::kernel::sg2SlotDefaultLfoTable;   // 4002a390
        rec->lfoPitchTbl = cell::kernel::sg2SlotDefaultLfoTable;        // 4002a394
        rec->lfoPitchTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;  // 4002a398
        rec->lfoPitchSpeed = 0;                                         // 4002a39c
        rec->lfoVolTblStart = cell::kernel::sg2SlotDefaultLfoTable;     // 4002a3a0
        rec->lfoVolTbl = cell::kernel::sg2SlotDefaultLfoTable;          // 4002a3a4
        rec->lfoVolTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;    // 4002a3a8
        rec->lfoVolDepth = 0;                                           // 4002a3ac
        rec->lfoVolSpeed = 0;                                           // 4002a3b0
        rec->outVolR = -1;                                              // 4002a3b4
        rec->outVolL = -1;                                              // 4002a3b8
        rec->portaTargetNote = -1;                                      // 4002a3bc
        rec->portaNote = -1;                                            // 4002a3c0
        rec->portaStartNote = -1;                                       // 4002a3c4
        rec->portaAcc = 0.0f;                                           // 4002a3c8 swc1
        rec->portaRate = 0.0f;                                          // 4002a3cc swc1
        rec->timePanAcc = 0.0f;                                         // 4002a3d0 swc1
        rec->timePitchAcc = 0.0f;                                       // 4002a3d4 swc1
        rec->timeVolAcc = 0.0f;                                         // 4002a3d8 swc1
    }
    Sg2CtrlEntryTickProcById(
        3, ::kernel::name_registry::handleOf(
               ::kernel::name_registry::fn::kernel::Sg2SlotTickProc));  // Sg2SlotTickProc, 4002a3ec jal
    return 0;                                                           // 4002a3f4 daddu v0,zero,zero
}

// Exact port of Sg2SlotModKeyOff (RETAIL KERNEL 0x4002A9D0)
// UPGRADED: mods -- Sg2SlotModKeyOff is hookable
inline void Sg2SlotModKeyOff(int32_t key0C, int32_t key14, int32_t key24) {
    AOM_MOD_HOOK(Sg2SlotModKeyOff, key0C, key14, key24);
    iosDI();                            // jal 0x4010FB20 DIntr
    for (int32_t i = 0; i < 48; ++i) {  // slti v0,a2,48 / bne
        Sg2Slot* const rec = &sg2SlotTable()[i];
        int32_t flags = rec->flags;  // lw a0,0(a3)
        if ((flags & kSg2SlotInUse) == 0)
            continue;  // andi/beql
        if (rec->slotClass != key0C)
            continue;
        if (rec->ch != key14)
            continue;
        if (rec->note != key24)
            continue;
        flags &= ~kSg2SlotDumper;  // and a0,a0,t5 (-9)
        rec->flags = flags;
        int32_t* const word = &sg2SlotKeyOffBits()[i < 24 ? 0 : 1];  // movz v1,zero,v0
        *word |= 1 << (i < 24 ? i : i - 24);                         // sllv v0,t1,a2 / a2-24
    }
    iosEI();  // j 0x4010FB70 EIntr
}

// Exact port of Sg2SlotSearchParam (RETAIL KERNEL 0x40028650)
// UPGRADED: mods -- Sg2SlotSearchParam is hookable
inline int32_t Sg2SlotSearchParam(int32_t mode, int32_t key4, int32_t key12, int32_t key20, int32_t key36) {
    AOM_MOD_HOOK(Sg2SlotSearchParam, mode, key4, key12, key20, key36);
    // UNRECOVERABLE: for any other a0 the ladder falls through to the DIntr with s0 and s1
    //   NEVER ASSIGNED -- they still hold the caller's callee-saved values, so the scan range
    //   is whatever happened to be in those registers. That is not a range the binary encodes;
    //   there is nothing to recover. CHOICE: begin == end == 0, i.e. scan nothing and return
    //   -1. Tie-breaker: it is the only deterministic, side-effect-free outcome, and the reset
    //   block below is destructive -- guessing a range could erase a live voice.
    int32_t begin = 0;  // s1
    int32_t end = 0;    // s0
    if (mode == 1) {
        begin = 24;
        end = 48;
    } else if (mode == 0) {
        begin = 0;
        end = 24;
    } else if (mode == 2) {
        begin = 0;
        end = 48;
    }
    iosDI();  // jal 0x4010FB20 DIntr

    // PASS 1 -- collect EVERY slot in range matching the three keys, into the frame array at
    // sp+0. 48 int32 entries (192 bytes), which is why the frame is -576 / -384 and the second
    // list starts at sp+192.
    int32_t cand[48];                        // sp+0
    int32_t nCand = 0;                       // t1
    for (int32_t i = begin; i < end; ++i) {  // slt v0,a1,s0
        Sg2Slot* const rec = &sg2SlotTable()[i];
        if (rec->type != key4)
            continue;  // lw v0,-16(v1); bnel v0,s4
        if (rec->slotClass != key12)
            continue;  // lw v0,-8(v1);  bnel v0,s3
        if (rec->ch != key20)
            continue;
        cand[nCand] = i;
        ++nCand;
    }
    if (nCand == 0)
        return -1;  // beq t1,zero,0x40027388 -- past the EIntr call, see the banner
    // PASS 2 -- refine on rec+0x24 into the second frame array at sp+192.
    int32_t pick[48];                      // sp+192
    int32_t nPick = 0;                     // a3
    for (int32_t j = 0; j < nCand; ++j) {  // blez t1 guard, then countdown
        const int32_t i = cand[j];         // lw a0,0(t0)
        Sg2Slot* const rec = &sg2SlotTable()[i];
        if (rec->note == key36) {
            pick[nPick] = i;  // sw a0,0(a2); addiu a2,a2,4
            ++nPick;          // addiu a3,a3,1
        }
    }
    const int32_t* sel = (nPick > 0) ? pick : cand;    // bgtzl a3 / daddu v1,sp,zero
    const int32_t nSel = (nPick > 0) ? nPick : nCand;  // daddu a3,t1,zero

    // PASS 3 -- of the selected slots keep the one with the HIGHEST rec+0x18.
    int32_t found = -1;                   // sw v0(-1),384(sp)
    int32_t best = 0;                     // daddu t0,zero,zero
    for (int32_t j = 0; j < nSel; ++j) {  // blez a3 guard, then countdown
        const int32_t i = sel[j];         // lw a0,0(a2)
        Sg2Slot* const rec = &sg2SlotTable()[i];
        const int32_t pri =  // lw v0,16(v0)
            rec->priority;
        if (!(pri < best)) {
            found = i;
            best = pri;
        }
    }
    if (found >= 0) {  // bltz a0,0x40027370
        Sg2Slot* const rec = &sg2SlotTable()[found];
        rec->lfoPitchTblStart = cell::kernel::sg2SlotDefaultLfoTable;   // 40027f0c sw
        rec->volPhaseR = 1;                                             // 40027f1c sh
        rec->volPhaseL = 1;                                             // 40027f24 sh
        rec->lfoPitchTbl = cell::kernel::sg2SlotDefaultLfoTable;        // 40027f34 sw
        rec->lfoPitchTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;  // 40027f54 sw
        rec->lfoVolTblStart = cell::kernel::sg2SlotDefaultLfoTable;     // 40027f64 sw
        rec->lfoVolTbl = cell::kernel::sg2SlotDefaultLfoTable;          // 40027f6c sw
        rec->lfoVolTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;    // 40027f74 sw
        rec->flags = 0;                                                 // 40027f84 sw
        rec->allocStamp = 0;                                            // 40027f8c sw
        rec->type = 0;                                                  // 40027f94 sw
        rec->age = 0;                                                   // 40027f98 sw
        rec->group = -1;                                                // 40027f9c sw
        rec->priority = -1;                                             // 40027fa4 sw
        rec->masVolR = 127;                                             // 40027fa8 sw
        rec->masVolL = 127;                                             // 40027fb0 sw
        rec->baseVol = 127;                                             // 40027fb4 sw
        rec->seMasVol = 127;                                            // 40027fbc sw
        rec->basePan = 64;                                              // 40027fc4 sw
        rec->masPan = 64;                                               // 40027fcc sw
        rec->pan = -1;                                                  // 40027fd0 sw
        rec->vol = -1;                                                  // 40027fd8 sw
        rec->directPitch = 4096;                                        // 40027fdc sw
        rec->masTune = 4096;                                            // 40027fe0 sw
        rec->fineTune = 0;                                              // 40027fe8 sw
        rec->bendRange = 0;                                             // 40027fec sw
        rec->bendValue = 64;                                            // 40027ff4 sw
        rec->lfoVolDepth = 0;                                           // 40027ff8 sw
        rec->lfoPitchSpeed = 0;                                         // 40028000 sw
        rec->lfoVolDepth = 0;                                           // 40028004 sw
        rec->lfoVolSpeed = 0;                                           // 4002800c sw
        rec->outVolR = -1;                                              // 40028014 sw
        rec->outVolL = -1;                                              // 4002801c sw
        rec->portaAcc = 0.0f;                                           // 40028024 swc1
        rec->portaTargetNote = -1;                                      // 40028028 sw
        rec->portaNote = -1;                                            // 4002802c sw
        rec->portaStartNote = -1;                                       // 40028034 sw
        rec->portaRate = 0.0f;                                          // 4002803c swc1
        rec->flags = 0;                                                 // 40028044 sw
        rec->timePanAcc = 0.0f;                                         // 4002804c swc1
        rec->type = 5;                                                  // 40028050 sw
        rec->priority = -1;                                             // 40028058 sw
        rec->timePitchAcc = 0.0f;                                       // 40028060 swc1
        rec->timeVolAcc = 0.0f;                                         // 40028068 swc1
        rec->ch = -1;                                                   // 40028070 sw
        rec->slotClass = -1;                                            // 40028078 sw
    }
    iosEI();       // jal 0x4010FB70 EIntr
    return found;  // lw v0,384(sp)
}

// Exact port of Sg2SlotSearchParamOlder0 (RETAIL KERNEL 0x40028B08)
// UPGRADED: mods -- Sg2SlotSearchParamOlder0 is hookable
inline int32_t Sg2SlotSearchParamOlder0(int32_t mode, int32_t key4, int32_t key12, int32_t key20, int32_t key36) {
    AOM_MOD_HOOK(Sg2SlotSearchParamOlder0, mode, key4, key12, key20, key36);
    // UNRECOVERABLE: for any other a0 the ladder falls through to the DIntr with s0 and s1
    //   NEVER ASSIGNED -- they still hold the caller's callee-saved values, so the scan range
    //   is whatever happened to be in those registers. That is not a range the binary encodes;
    //   there is nothing to recover. CHOICE: begin == end == 0, i.e. scan nothing and return
    //   -1. Tie-breaker: it is the only deterministic, side-effect-free outcome, and the reset
    //   block below is destructive -- guessing a range could erase a live voice.
    int32_t begin = 0;  // s1
    int32_t end = 0;    // s0
    if (mode == 1) {
        begin = 24;
        end = 48;
    } else if (mode == 0) {
        begin = 0;
        end = 24;
    } else if (mode == 2) {
        begin = 0;
        end = 48;
    }
    iosDI();  // jal 0x4010FB20 DIntr

    // PASS 1 -- collect EVERY slot in range matching the three keys, into the frame array at
    // sp+0. 48 int32 entries (192 bytes), which is why the frame is -576 / -384 and the second
    // list starts at sp+192.
    int32_t cand[48];                        // sp+0
    int32_t nCand = 0;                       // t1
    for (int32_t i = begin; i < end; ++i) {  // slt v0,a1,s0
        Sg2Slot* const rec = &sg2SlotTable()[i];
        if (rec->type != key4)
            continue;  // lw v0,-16(v1); bnel v0,s4
        if (rec->slotClass != key12)
            continue;  // lw v0,-8(v1);  bnel v0,s3
        if (rec->ch != key20)
            continue;
        cand[nCand] = i;
        ++nCand;
    }
    if (nCand == 0)
        return -1;  // beq t1,zero,0x40027848 -- past the EIntr call, see the banner
    // PASS 2 -- refine on rec+0x24 into the second frame array at sp+192.
    int32_t pick[48];                      // sp+192
    int32_t nPick = 0;                     // t0
    for (int32_t j = 0; j < nCand; ++j) {  // blez t1 guard, then countdown
        const int32_t i = cand[j];         // lw a0,0(a3)
        Sg2Slot* const rec = &sg2SlotTable()[i];
        if (rec->note == key36) {
            pick[nPick] = i;  // sw a0,0(a2); addiu a2,a2,4
            ++nPick;          // addiu t0,t0,1
        }
    }
    const int32_t* sel = (nPick > 0) ? pick : cand;    // bgtzl t0 / daddu v1,sp,zero
    const int32_t nSel = (nPick > 0) ? nPick : nCand;  // daddu t0,t1,zero

    // PASS 3 -- of the selected slots keep the OLDEST (smallest rec+0x08 stamp).
    int32_t found = -1;     // sw a0(-1),384(sp)
    std::uint32_t oldest =  // lw a3,8544(v0)
        sg2SlotAllocStamp();
    for (int32_t j = 0; j < nSel; ++j) {  // blez t0 guard, then countdown
        const int32_t i = sel[j];         // lw a0,0(a2)
        Sg2Slot* const rec = &sg2SlotTable()[i];
        const std::uint32_t stamp =  // lw v0,0(v0)
            rec->allocStamp;
        if (stamp < oldest) {  // sltu v1,v0,a3 (UNSIGNED)
            found = i;         // sw a0,384(sp)
            oldest = stamp;    // daddu a3,v0,zero
        }
    }
    if (found >= 0) {  // bltz a1,0x40027830
        Sg2Slot* const rec = &sg2SlotTable()[found];
        rec->lfoPitchTblStart = cell::kernel::sg2SlotDefaultLfoTable;   // 40027f0c sw
        rec->volPhaseR = 1;                                             // 40027f1c sh
        rec->volPhaseL = 1;                                             // 40027f24 sh
        rec->lfoPitchTbl = cell::kernel::sg2SlotDefaultLfoTable;        // 40027f34 sw
        rec->lfoPitchTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;  // 40027f54 sw
        rec->lfoVolTblStart = cell::kernel::sg2SlotDefaultLfoTable;     // 40027f64 sw
        rec->lfoVolTbl = cell::kernel::sg2SlotDefaultLfoTable;          // 40027f6c sw
        rec->lfoVolTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;    // 40027f74 sw
        rec->flags = 0;                                                 // 40027f84 sw
        rec->allocStamp = 0;                                            // 40027f8c sw
        rec->type = 0;                                                  // 40027f94 sw
        rec->age = 0;                                                   // 40027f98 sw
        rec->group = -1;                                                // 40027f9c sw
        rec->priority = -1;                                             // 40027fa4 sw
        rec->masVolR = 127;                                             // 40027fa8 sw
        rec->masVolL = 127;                                             // 40027fb0 sw
        rec->baseVol = 127;                                             // 40027fb4 sw
        rec->seMasVol = 127;                                            // 40027fbc sw
        rec->basePan = 64;                                              // 40027fc4 sw
        rec->masPan = 64;                                               // 40027fcc sw
        rec->pan = -1;                                                  // 40027fd0 sw
        rec->vol = -1;                                                  // 40027fd8 sw
        rec->directPitch = 4096;                                        // 40027fdc sw
        rec->masTune = 4096;                                            // 40027fe0 sw
        rec->fineTune = 0;                                              // 40027fe8 sw
        rec->bendRange = 0;                                             // 40027fec sw
        rec->bendValue = 64;                                            // 40027ff4 sw
        rec->lfoVolDepth = 0;                                           // 40027ff8 sw
        rec->lfoPitchSpeed = 0;                                         // 40028000 sw
        rec->lfoVolDepth = 0;                                           // 40028004 sw
        rec->lfoVolSpeed = 0;                                           // 4002800c sw
        rec->outVolR = -1;                                              // 40028014 sw
        rec->outVolL = -1;                                              // 4002801c sw
        rec->portaAcc = 0.0f;                                           // 40028024 swc1
        rec->portaTargetNote = -1;                                      // 40028028 sw
        rec->portaNote = -1;                                            // 4002802c sw
        rec->portaStartNote = -1;                                       // 40028034 sw
        rec->portaRate = 0.0f;                                          // 4002803c swc1
        rec->flags = 0;                                                 // 40028044 sw
        rec->timePanAcc = 0.0f;                                         // 4002804c swc1
        rec->type = 5;                                                  // 40028050 sw
        rec->priority = -1;                                             // 40028058 sw
        rec->timePitchAcc = 0.0f;                                       // 40028060 swc1
        rec->timeVolAcc = 0.0f;                                         // 40028068 swc1
        rec->ch = -1;                                                   // 40028070 sw
        rec->slotClass = -1;                                            // 40028078 sw
    }
    iosEI();       // jal 0x4010FB70 EIntr
    return found;  // lw v0,384(sp)
}

// Exact port of Sg2SlotSearchParamOlder1 (RETAIL KERNEL 0x40028FC8)
// UPGRADED: mods -- Sg2SlotSearchParamOlder1 is hookable
inline int32_t Sg2SlotSearchParamOlder1(int32_t mode, int32_t key4, int32_t key12, int32_t key20) {
    AOM_MOD_HOOK(Sg2SlotSearchParamOlder1, mode, key4, key12, key20);
    // UNRECOVERABLE: for any other a0 the ladder falls through to the DIntr with s0 and s1
    //   NEVER ASSIGNED -- they still hold the caller's callee-saved values, so the scan range
    //   is whatever happened to be in those registers. That is not a range the binary encodes;
    //   there is nothing to recover. CHOICE: begin == end == 0, i.e. scan nothing and return
    //   -1. Tie-breaker: it is the only deterministic, side-effect-free outcome, and the reset
    //   block below is destructive -- guessing a range could erase a live voice.
    int32_t begin = 0;  // s1
    int32_t end = 0;    // s0
    if (mode == 1) {
        begin = 24;
        end = 48;
    } else if (mode == 0) {
        begin = 0;
        end = 24;
    } else if (mode == 2) {
        begin = 0;
        end = 48;
    }
    iosDI();  // jal 0x4010FB20 DIntr

    // PASS 1 -- collect EVERY slot in range matching the three keys, into the frame array at
    // sp+0. 48 int32 entries (192 bytes), which is why the frame is -576 / -384 and the second
    // list starts at sp+192.
    int32_t cand[48];                        // sp+0
    int32_t nCand = 0;                       // a3
    for (int32_t i = begin; i < end; ++i) {  // slt v0,a1,s0
        Sg2Slot* const rec = &sg2SlotTable()[i];
        if (rec->type != key4)
            continue;  // lw v0,-16(v1); bnel v0,s4
        if (rec->slotClass != key12)
            continue;  // lw v0,-8(v1);  bnel v0,s3
        if (rec->ch != key20)
            continue;
        cand[nCand] = i;
        ++nCand;
    }
    if (nCand == 0)
        return -1;  // beq a3,zero,0x40027CA0 -- past the EIntr call, see the banner
    // PASS 2 -- of the candidates keep the OLDEST (smallest rec+0x08 stamp).
    int32_t found = -1;     // sw v1(-1),192(sp)
    std::uint32_t oldest =  // lw a2,8544(v0)
        sg2SlotAllocStamp();
    for (int32_t j = 0; j < nCand; ++j) {  // blez a3 guard, then countdown
        const int32_t i = cand[j];         // lw a0,0(a3)
        Sg2Slot* const rec = &sg2SlotTable()[i];
        const std::uint32_t stamp =  // lw v0,0(v0)
            rec->allocStamp;
        if (stamp < oldest) {  // sltu v1,v0,a2 (UNSIGNED)
            found = i;         // sw a0,192(sp)
            oldest = stamp;    // daddu a2,v0,zero
        }
    }
    if (found >= 0) {  // bltz a0,0x40027C88
        Sg2Slot* const rec = &sg2SlotTable()[found];
        rec->lfoPitchTblStart = cell::kernel::sg2SlotDefaultLfoTable;   // 40027f0c sw
        rec->volPhaseR = 1;                                             // 40027f1c sh
        rec->volPhaseL = 1;                                             // 40027f24 sh
        rec->lfoPitchTbl = cell::kernel::sg2SlotDefaultLfoTable;        // 40027f34 sw
        rec->lfoPitchTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;  // 40027f54 sw
        rec->lfoVolTblStart = cell::kernel::sg2SlotDefaultLfoTable;     // 40027f64 sw
        rec->lfoVolTbl = cell::kernel::sg2SlotDefaultLfoTable;          // 40027f6c sw
        rec->lfoVolTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;    // 40027f74 sw
        rec->flags = 0;                                                 // 40027f84 sw
        rec->allocStamp = 0;                                            // 40027f8c sw
        rec->type = 0;                                                  // 40027f94 sw
        rec->age = 0;                                                   // 40027f98 sw
        rec->group = -1;                                                // 40027f9c sw
        rec->priority = -1;                                             // 40027fa4 sw
        rec->masVolR = 127;                                             // 40027fa8 sw
        rec->masVolL = 127;                                             // 40027fb0 sw
        rec->baseVol = 127;                                             // 40027fb4 sw
        rec->seMasVol = 127;                                            // 40027fbc sw
        rec->basePan = 64;                                              // 40027fc4 sw
        rec->masPan = 64;                                               // 40027fcc sw
        rec->pan = -1;                                                  // 40027fd0 sw
        rec->vol = -1;                                                  // 40027fd8 sw
        rec->directPitch = 4096;                                        // 40027fdc sw
        rec->masTune = 4096;                                            // 40027fe0 sw
        rec->fineTune = 0;                                              // 40027fe8 sw
        rec->bendRange = 0;                                             // 40027fec sw
        rec->bendValue = 64;                                            // 40027ff4 sw
        rec->lfoVolDepth = 0;                                           // 40027ff8 sw
        rec->lfoPitchSpeed = 0;                                         // 40028000 sw
        rec->lfoVolDepth = 0;                                           // 40028004 sw
        rec->lfoVolSpeed = 0;                                           // 4002800c sw
        rec->outVolR = -1;                                              // 40028014 sw
        rec->outVolL = -1;                                              // 4002801c sw
        rec->portaAcc = 0.0f;                                           // 40028024 swc1
        rec->portaTargetNote = -1;                                      // 40028028 sw
        rec->portaNote = -1;                                            // 4002802c sw
        rec->portaStartNote = -1;                                       // 40028034 sw
        rec->portaRate = 0.0f;                                          // 4002803c swc1
        rec->flags = 0;                                                 // 40028044 sw
        rec->timePanAcc = 0.0f;                                         // 4002804c swc1
        rec->type = 5;                                                  // 40028050 sw
        rec->priority = -1;                                             // 40028058 sw
        rec->timePitchAcc = 0.0f;                                       // 40028060 swc1
        rec->timeVolAcc = 0.0f;                                         // 40028068 swc1
        rec->ch = -1;                                                   // 40028070 sw
        rec->slotClass = -1;                                            // 40028078 sw
    }
    iosEI();       // jal 0x4010FB70 EIntr
    return found;  // lw v0,192(sp)
}

// Exact port of Sg2SlotSearchPriority (RETAIL KERNEL 0x40027E50)
// UPGRADED: mods -- Sg2SlotSearchPriority is hookable
inline int32_t Sg2SlotSearchPriority(int32_t mode, int32_t type, int32_t priorityCeiling) {
    AOM_MOD_HOOK(Sg2SlotSearchPriority, mode, type, priorityCeiling);
    // UNRECOVERABLE: for any other a0 the ladder falls through to the DIntr with s0 and s1
    //   NEVER ASSIGNED -- they still hold the caller's callee-saved values, so the scan range
    //   is whatever happened to be in those registers. That is not a range the binary encodes;
    //   there is nothing to recover. CHOICE: begin == end == 0, i.e. scan nothing and return
    //   -1. Tie-breaker: it is the only deterministic, side-effect-free outcome, and the reset
    //   block below is destructive -- guessing a range could erase a live voice.
    int32_t begin = 0;  // s1
    int32_t end = 0;    // s0
    if (mode == 1) {
        begin = 24;
        end = 48;
    } else if (mode == 0) {
        begin = 0;
        end = 24;
    } else if (mode == 2) {
        begin = 0;
        end = 48;
    }
    iosDI();
    int32_t found = -1;
    int32_t best = priorityCeiling;
    for (int32_t i = begin; i < end; ++i) {
        Sg2Slot* const rec = &sg2SlotTable()[i];
        if (rec->type != type)
            continue;        // lw v0,-20(a0); bnel v0,s3
        const int32_t pri =  // lw v1,0(a0)
            rec->priority;
        if (!(best < pri)) {
            found = i;
            best = pri;
        }
    }
    if (found >= 0) {  // bltz a0,0x40026AAC
        Sg2Slot* const rec = &sg2SlotTable()[found];
        rec->lfoPitchTblStart = cell::kernel::sg2SlotDefaultLfoTable;   // 40027f0c sw
        rec->volPhaseR = 1;                                             // 40027f1c sh
        rec->volPhaseL = 1;                                             // 40027f24 sh
        rec->lfoPitchTbl = cell::kernel::sg2SlotDefaultLfoTable;        // 40027f34 sw
        rec->lfoPitchTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;  // 40027f54 sw
        rec->lfoVolTblStart = cell::kernel::sg2SlotDefaultLfoTable;     // 40027f64 sw
        rec->lfoVolTbl = cell::kernel::sg2SlotDefaultLfoTable;          // 40027f6c sw
        rec->lfoVolTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;    // 40027f74 sw
        rec->flags = 0;                                                 // 40027f84 sw
        rec->allocStamp = 0;                                            // 40027f8c sw
        rec->type = 0;                                                  // 40027f94 sw
        rec->age = 0;                                                   // 40027f98 sw
        rec->group = -1;                                                // 40027f9c sw
        rec->priority = -1;                                             // 40027fa4 sw
        rec->masVolR = 127;                                             // 40027fa8 sw
        rec->masVolL = 127;                                             // 40027fb0 sw
        rec->baseVol = 127;                                             // 40027fb4 sw
        rec->seMasVol = 127;                                            // 40027fbc sw
        rec->basePan = 64;                                              // 40027fc4 sw
        rec->masPan = 64;                                               // 40027fcc sw
        rec->pan = -1;                                                  // 40027fd0 sw
        rec->vol = -1;                                                  // 40027fd8 sw
        rec->directPitch = 4096;                                        // 40027fdc sw
        rec->masTune = 4096;                                            // 40027fe0 sw
        rec->fineTune = 0;                                              // 40027fe8 sw
        rec->bendRange = 0;                                             // 40027fec sw
        rec->bendValue = 64;                                            // 40027ff4 sw
        rec->lfoVolDepth = 0;                                           // 40027ff8 sw
        rec->lfoPitchSpeed = 0;                                         // 40028000 sw
        rec->lfoVolDepth = 0;                                           // 40028004 sw
        rec->lfoVolSpeed = 0;                                           // 4002800c sw
        rec->outVolR = -1;                                              // 40028014 sw
        rec->outVolL = -1;                                              // 4002801c sw
        rec->portaAcc = 0.0f;                                           // 40028024 swc1
        rec->portaTargetNote = -1;                                      // 40028028 sw
        rec->portaNote = -1;                                            // 4002802c sw
        rec->portaStartNote = -1;                                       // 40028034 sw
        rec->portaRate = 0.0f;                                          // 4002803c swc1
        rec->flags = 0;                                                 // 40028044 sw
        rec->timePanAcc = 0.0f;                                         // 4002804c swc1
        rec->type = 5;                                                  // 40028050 sw
        rec->priority = -1;                                             // 40028058 sw
        rec->timePitchAcc = 0.0f;                                       // 40028060 swc1
        rec->timeVolAcc = 0.0f;                                         // 40028068 swc1
        rec->ch = -1;                                                   // 40028070 sw
        rec->slotClass = -1;                                            // 40028078 sw
    }
    iosEI();       // jal 0x4010FB70 EIntr
    return found;  // lw v0,0(sp)
}

// Exact port of Sg2SlotSearchPriorityOlder (RETAIL KERNEL 0x40028248)
// UPGRADED: mods -- Sg2SlotSearchPriorityOlder is hookable
inline int32_t Sg2SlotSearchPriorityOlder(int32_t mode, int32_t type, int32_t priorityCeiling) {
    AOM_MOD_HOOK(Sg2SlotSearchPriorityOlder, mode, type, priorityCeiling);
    // UNRECOVERABLE: for any other a0 the ladder falls through to the DIntr with s0 and s1
    //   NEVER ASSIGNED -- they still hold the caller's callee-saved values, so the scan range
    //   is whatever happened to be in those registers. That is not a range the binary encodes;
    //   there is nothing to recover. CHOICE: begin == end == 0, i.e. scan nothing and return
    //   -1. Tie-breaker: it is the only deterministic, side-effect-free outcome, and the reset
    //   block below is destructive -- guessing a range could erase a live voice.
    int32_t begin = 0;  // s1
    int32_t end = 0;    // s0
    if (mode == 1) {
        begin = 24;
        end = 48;
    } else if (mode == 0) {
        begin = 0;
        end = 24;
    } else if (mode == 2) {
        begin = 0;
        end = 48;
    }
    iosDI();                // jal 0x4010FB20 DIntr
    int32_t found = -1;     // sw v0(-1),0(sp)
    std::uint32_t oldest =  // lw a3,8544(v0)
        sg2SlotAllocStamp();
    for (int32_t i = begin; i < end; ++i) {  // slt v1,a2,s0
        Sg2Slot* const rec = &sg2SlotTable()[i];
        if (rec->type != type)
            continue;        // lw v1,0(v0); bnel v1,s3
        const int32_t pri =  // lw v0,16(v1)
            rec->priority;
        if (priorityCeiling < pri)
            continue;                // slt v0,s2,v0; bnel v0,zero
        const std::uint32_t stamp =  // lw v1,0(a1)
            rec->allocStamp;
        if (stamp < oldest) {  // sltu v0,v1,a3 (UNSIGNED)
            found = i;         // sw a2,0(sp)
            oldest = stamp;    // daddu a3,v1,zero
        }
    }
    if (found >= 0) {  // bltz a0,0x40026EB4
        Sg2Slot* const rec = &sg2SlotTable()[found];
        rec->lfoPitchTblStart = cell::kernel::sg2SlotDefaultLfoTable;   // 40027f0c sw
        rec->volPhaseR = 1;                                             // 40027f1c sh
        rec->volPhaseL = 1;                                             // 40027f24 sh
        rec->lfoPitchTbl = cell::kernel::sg2SlotDefaultLfoTable;        // 40027f34 sw
        rec->lfoPitchTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;  // 40027f54 sw
        rec->lfoVolTblStart = cell::kernel::sg2SlotDefaultLfoTable;     // 40027f64 sw
        rec->lfoVolTbl = cell::kernel::sg2SlotDefaultLfoTable;          // 40027f6c sw
        rec->lfoVolTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;    // 40027f74 sw
        rec->flags = 0;                                                 // 40027f84 sw
        rec->allocStamp = 0;                                            // 40027f8c sw
        rec->type = 0;                                                  // 40027f94 sw
        rec->age = 0;                                                   // 40027f98 sw
        rec->group = -1;                                                // 40027f9c sw
        rec->priority = -1;                                             // 40027fa4 sw
        rec->masVolR = 127;                                             // 40027fa8 sw
        rec->masVolL = 127;                                             // 40027fb0 sw
        rec->baseVol = 127;                                             // 40027fb4 sw
        rec->seMasVol = 127;                                            // 40027fbc sw
        rec->basePan = 64;                                              // 40027fc4 sw
        rec->masPan = 64;                                               // 40027fcc sw
        rec->pan = -1;                                                  // 40027fd0 sw
        rec->vol = -1;                                                  // 40027fd8 sw
        rec->directPitch = 4096;                                        // 40027fdc sw
        rec->masTune = 4096;                                            // 40027fe0 sw
        rec->fineTune = 0;                                              // 40027fe8 sw
        rec->bendRange = 0;                                             // 40027fec sw
        rec->bendValue = 64;                                            // 40027ff4 sw
        rec->lfoVolDepth = 0;                                           // 40027ff8 sw
        rec->lfoPitchSpeed = 0;                                         // 40028000 sw
        rec->lfoVolDepth = 0;                                           // 40028004 sw
        rec->lfoVolSpeed = 0;                                           // 4002800c sw
        rec->outVolR = -1;                                              // 40028014 sw
        rec->outVolL = -1;                                              // 4002801c sw
        rec->portaAcc = 0.0f;                                           // 40028024 swc1
        rec->portaTargetNote = -1;                                      // 40028028 sw
        rec->portaNote = -1;                                            // 4002802c sw
        rec->portaStartNote = -1;                                       // 40028034 sw
        rec->portaRate = 0.0f;                                          // 4002803c swc1
        rec->flags = 0;                                                 // 40028044 sw
        rec->timePanAcc = 0.0f;                                         // 4002804c swc1
        rec->type = 5;                                                  // 40028050 sw
        rec->priority = -1;                                             // 40028058 sw
        rec->timePitchAcc = 0.0f;                                       // 40028060 swc1
        rec->timeVolAcc = 0.0f;                                         // 40028068 swc1
        rec->ch = -1;                                                   // 40028070 sw
        rec->slotClass = -1;                                            // 40028078 sw
    }
    iosEI();       // jal 0x4010FB70 EIntr
    return found;  // lw v0,0(sp)
}

// Exact port of Sg2SlotSearchTypeOlder (RETAIL KERNEL 0x40029420)
// UPGRADED: mods -- Sg2SlotSearchTypeOlder is hookable
inline int32_t Sg2SlotSearchTypeOlder(int32_t mode, int32_t type) {
    AOM_MOD_HOOK(Sg2SlotSearchTypeOlder, mode, type);
    // UNRECOVERABLE: for any other a0 the ladder falls through to the DIntr with s0 and s1
    //   NEVER ASSIGNED -- they still hold the caller's callee-saved values, so the scan range
    //   is whatever happened to be in those registers. That is not a range the binary encodes;
    //   there is nothing to recover. CHOICE: begin == end == 0, i.e. scan nothing and return
    //   -1. Tie-breaker: it is the only deterministic, side-effect-free outcome, and the reset
    //   block below is destructive -- guessing a range could erase a live voice.
    int32_t begin = 0;  // s1
    int32_t end = 0;    // s0
    if (mode == 1) {
        begin = 24;
        end = 48;
    } else if (mode == 0) {
        begin = 0;
        end = 24;
    } else if (mode == 2) {
        begin = 0;
        end = 48;
    }
    iosDI();                // jal 0x4010FB20 DIntr
    int32_t found = -1;     // sw v0(-1),0(sp)
    std::uint32_t oldest =  // lw a2,8544(v0)
        sg2SlotAllocStamp();
    for (int32_t i = begin; i < end; ++i) {  // slt v0,a1,s0
        Sg2Slot* const rec = &sg2SlotTable()[i];
        if (rec->type != type)
            continue;                // lw v0,-4(a0); bnel v0,s2
        const std::uint32_t stamp =  // lw v1,0(a0)
            rec->allocStamp;
        if (stamp < oldest) {  // sltu v0,v1,a2 (UNSIGNED)
            found = i;         // sw a1,0(sp)
            oldest = stamp;    // daddu a2,v1,zero
        }
    }
    if (found >= 0) {  // bltz a0,0x4002807C
        Sg2Slot* const rec = &sg2SlotTable()[found];
        rec->lfoPitchTblStart = cell::kernel::sg2SlotDefaultLfoTable;   // 40027f0c sw
        rec->volPhaseR = 1;                                             // 40027f1c sh
        rec->volPhaseL = 1;                                             // 40027f24 sh
        rec->lfoPitchTbl = cell::kernel::sg2SlotDefaultLfoTable;        // 40027f34 sw
        rec->lfoPitchTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;  // 40027f54 sw
        rec->lfoVolTblStart = cell::kernel::sg2SlotDefaultLfoTable;     // 40027f64 sw
        rec->lfoVolTbl = cell::kernel::sg2SlotDefaultLfoTable;          // 40027f6c sw
        rec->lfoVolTblEnd = cell::kernel::sg2SlotDefaultLfoTableEnd;    // 40027f74 sw
        rec->flags = 0;                                                 // 40027f84 sw
        rec->allocStamp = 0;                                            // 40027f8c sw
        rec->type = 0;                                                  // 40027f94 sw
        rec->age = 0;                                                   // 40027f98 sw
        rec->group = -1;                                                // 40027f9c sw
        rec->priority = -1;                                             // 40027fa4 sw
        rec->masVolR = 127;                                             // 40027fa8 sw
        rec->masVolL = 127;                                             // 40027fb0 sw
        rec->baseVol = 127;                                             // 40027fb4 sw
        rec->seMasVol = 127;                                            // 40027fbc sw
        rec->basePan = 64;                                              // 40027fc4 sw
        rec->masPan = 64;                                               // 40027fcc sw
        rec->pan = -1;                                                  // 40027fd0 sw
        rec->vol = -1;                                                  // 40027fd8 sw
        rec->directPitch = 4096;                                        // 40027fdc sw
        rec->masTune = 4096;                                            // 40027fe0 sw
        rec->fineTune = 0;                                              // 40027fe8 sw
        rec->bendRange = 0;                                             // 40027fec sw
        rec->bendValue = 64;                                            // 40027ff4 sw
        rec->lfoVolDepth = 0;                                           // 40027ff8 sw
        rec->lfoPitchSpeed = 0;                                         // 40028000 sw
        rec->lfoVolDepth = 0;                                           // 40028004 sw
        rec->lfoVolSpeed = 0;                                           // 4002800c sw
        rec->outVolR = -1;                                              // 40028014 sw
        rec->outVolL = -1;                                              // 4002801c sw
        rec->portaAcc = 0.0f;                                           // 40028024 swc1
        rec->portaTargetNote = -1;                                      // 40028028 sw
        rec->portaNote = -1;                                            // 4002802c sw
        rec->portaStartNote = -1;                                       // 40028034 sw
        rec->portaRate = 0.0f;                                          // 4002803c swc1
        rec->flags = 0;                                                 // 40028044 sw
        rec->timePanAcc = 0.0f;                                         // 4002804c swc1
        rec->type = 5;                                                  // 40028050 sw
        rec->priority = -1;                                             // 40028058 sw
        rec->timePitchAcc = 0.0f;                                       // 40028060 swc1
        rec->timeVolAcc = 0.0f;                                         // 40028068 swc1
        rec->ch = -1;                                                   // 40028070 sw
        rec->slotClass = -1;                                            // 40028078 sw
    }
    iosEI();       // jal 0x4010FB70 EIntr
    return found;  // lw v0,0(sp)
}

// Exact port of Sg2SlotSetAdsr (RETAIL KERNEL 0x4002A230)
// UPGRADED: mods -- Sg2SlotSetAdsr is hookable
inline void Sg2SlotSetAdsr(int32_t index, int32_t adsr1, int32_t adsr2) {
    AOM_MOD_HOOK(Sg2SlotSetAdsr, index, adsr1, adsr2);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    const int32_t adsr1Lo = adsr1 & 0xFFFF;
    const int32_t adsr2Lo = adsr2 & 0xFFFF;
    rec->adsr2 = static_cast<int16_t>(adsr2Lo);
    rec->adsr1 = static_cast<int16_t>(adsr1Lo);
    Sg2RemoteSend(2, index, adsr1Lo, adsr2Lo);   // j Sg2RemoteSend
}

// Exact port of Sg2SlotSetBasePan (RETAIL KERNEL 0x4002A000)
// UPGRADED: mods -- Sg2SlotSetBasePan is hookable
inline void Sg2SlotSetBasePan(int32_t index, int32_t pan) {
    AOM_MOD_HOOK(Sg2SlotSetBasePan, index, pan);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->basePan = pan;  // sw a1,80(v1)
    if (rec->outVolL == -1)
        return;
    if (rec->outVolR == -1)
        return;
    rec->flags |= kSg2SlotPanDirty;
}

// Exact port of Sg2SlotSetBaseVol (RETAIL KERNEL 0x40029F18)
// UPGRADED: mods -- Sg2SlotSetBaseVol is hookable
inline void Sg2SlotSetBaseVol(int32_t index, int32_t vol) {
    AOM_MOD_HOOK(Sg2SlotSetBaseVol, index, vol);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->baseVol = vol;  // sw a1,68(v1)
    if (rec->outVolL == -1)
        return;
    if (rec->outVolR == -1)
        return;
    rec->flags |= kSg2SlotVolDirty;
}

// Exact port of Sg2SlotSetBasicParam (RETAIL KERNEL 0x40029C78)
// UPGRADED: mods -- Sg2SlotSetBasicParam is hookable
inline void Sg2SlotSetBasicParam(int32_t type, int32_t index, int32_t slotClass, int32_t vabId, int32_t ch,
                                 int32_t priority) {
    AOM_MOD_HOOK(Sg2SlotSetBasicParam, type, index, slotClass, vabId, ch, priority);
    int32_t* const counter = reinterpret_cast<int32_t*>(&sg2SlotAllocStamp());
    Sg2Slot* const rec = &sg2SlotTable()[index];
    const int32_t stamp = *counter;
    *counter = stamp + 1;
    rec->flags = 1;
    rec->type = type;
    rec->allocStamp = stamp;
    rec->slotClass = slotClass;
    rec->vab = vabId;
    rec->ch = ch;
    rec->priority = priority;
    const int32_t bank = (index < 24) ? 0 : 1;
    const int32_t mask = 1 << ((index < 24) ? index : index - 24);
    Sg2SlotSetReverbOffBit(bank, mask);
    Sg2SlotSetNoiseOffBit(bank, mask);                              // j   0x400297F8 (tail call)
}

// Exact port of Sg2SlotSetBendRange (RETAIL KERNEL 0x4002A088)
// UPGRADED: mods -- Sg2SlotSetBendRange is hookable
inline void Sg2SlotSetBendRange(int32_t index, int32_t range) {
    AOM_MOD_HOOK(Sg2SlotSetBendRange, index, range);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->bendRange = range;
}

// Exact port of Sg2SlotSetBendValue (RETAIL KERNEL 0x4002A0A8)
// UPGRADED: mods -- Sg2SlotSetBendValue is hookable
inline void Sg2SlotSetBendValue(int32_t index, int32_t value) {
    AOM_MOD_HOOK(Sg2SlotSetBendValue, index, value);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->bendValue = value;
    rec->flags |= kSg2SlotPitchDirty;
}

// Exact port of Sg2SlotSetDirectPitch (RETAIL KERNEL 0x4002A1D0)
// UPGRADED: mods -- Sg2SlotSetDirectPitch is hookable
inline void Sg2SlotSetDirectPitch(int32_t index, int32_t pitch) {
    AOM_MOD_HOOK(Sg2SlotSetDirectPitch, index, pitch);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->directPitch = pitch;
    rec->flags |= kSg2SlotPitchDirty;
}

// Exact port of Sg2SlotSetDumperOff (RETAIL KERNEL 0x4002A8F0)
// UPGRADED: mods -- Sg2SlotSetDumperOff is hookable
inline void Sg2SlotSetDumperOff(int32_t key0C, int32_t key14) {
    AOM_MOD_HOOK(Sg2SlotSetDumperOff, key0C, key14);
    iosDI();                            // jal 0x4010FB20 DIntr
    for (int32_t i = 0; i < 48; ++i) {  // slti v0,a2,48 / bne
        Sg2Slot* const rec = &sg2SlotTable()[i];
        int32_t flags = rec->flags;
        if ((flags & kSg2SlotInUse) == 0)
            continue;  // andi 0x0001
        if ((flags & kSg2SlotDumper) == 0)
            continue;  // andi 0x0008
        if (rec->slotClass != key0C)
            continue;
        if (rec->ch != key14)
            continue;
        flags &= ~kSg2SlotDumper;  // and a0,a0,t2 (-9)
        rec->flags = flags;
        int32_t* const word = &sg2SlotKeyOffBits()[i < 24 ? 0 : 1];
        *word |= 1 << (i < 24 ? i : i - 24);
    }
    iosEI();  // j 0x4010FB70 EIntr
}

// Exact port of Sg2SlotSetDumperOn (RETAIL KERNEL 0x4002A2E0)
// UPGRADED: mods -- Sg2SlotSetDumperOn is hookable
inline void Sg2SlotSetDumperOn(int32_t index) {
    AOM_MOD_HOOK(Sg2SlotSetDumperOn, index);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->flags |= kSg2SlotDumper;
}

// Exact port of Sg2SlotSetGroup (RETAIL KERNEL 0x40029DB0)
// UPGRADED: mods -- Sg2SlotSetGroup is hookable
inline void Sg2SlotSetGroup(int32_t index, int32_t group) {
    AOM_MOD_HOOK(Sg2SlotSetGroup, index, group);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->group = group;
}

// Exact port of Sg2SlotSetKeyOffBit (RETAIL KERNEL 0x4002ADA0)
// UPGRADED: mods -- Sg2SlotSetKeyOffBit is hookable
inline void Sg2SlotSetKeyOffBit(int32_t reg, int32_t mask) {
    AOM_MOD_HOOK(Sg2SlotSetKeyOffBit, reg, mask);
    iosDI();
    sg2SlotKeyOffBits()[static_cast<std::uint32_t>(reg)] |= mask;
    iosEI();
}

// Exact port of Sg2SlotSetKeyOnBit (RETAIL KERNEL 0x4002AD38)
// UPGRADED: mods -- Sg2SlotSetKeyOnBit is hookable
inline void Sg2SlotSetKeyOnBit(int32_t reg, int32_t mask) {
    AOM_MOD_HOOK(Sg2SlotSetKeyOnBit, reg, mask);
    iosDI();
    sg2SlotKeyOnBits()[static_cast<std::uint32_t>(reg)] |= mask;
    iosEI();
}

// Exact port of Sg2SlotSetLfoPitchDepth (RETAIL KERNEL 0x4002A408)
// UPGRADED: mods -- Sg2SlotSetLfoPitchDepth is hookable
inline void Sg2SlotSetLfoPitchDepth(int32_t index, int32_t depth) {
    AOM_MOD_HOOK(Sg2SlotSetLfoPitchDepth, index, depth);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    int32_t stored = 0;                           // daddu a2,zero,zero
    if (depth != 0) {                             // beq a1,zero
        stored = (rec->type == 1) ? (depth << 1)  // sll a2,a1,1
                                  : depth;
    }
    rec->lfoPitchDepth = stored;
    if (depth != 0 && rec->lfoPitchSpeed != 0) {
        rec->flags |= kSg2SlotLfoPitch;
    } else {
        rec->flags &= ~kSg2SlotLfoPitch;
    }
}

// Exact port of Sg2SlotSetLfoPitchSpeed (RETAIL KERNEL 0x4002A350)
// UPGRADED: mods -- Sg2SlotSetLfoPitchSpeed is hookable
inline void Sg2SlotSetLfoPitchSpeed(int32_t index, int32_t speed) {
    AOM_MOD_HOOK(Sg2SlotSetLfoPitchSpeed, index, speed);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    int32_t conv = speed;
    if (speed != 0) {
        const int32_t d = 60 - (speed * 58) / 127;
        conv = (d != 0) ? 240 / d : 0;  // see the note above
    }
    rec->lfoPitchSpeed = conv;  // sw a2,8(v0)
    rec->lfoPitchPhase = 0;     // sw zero,16(v1)
    if (conv != 0 && rec->lfoPitchDepth != 0) {
        rec->flags |= kSg2SlotLfoPitch;
    } else {
        rec->flags &= ~kSg2SlotLfoPitch;
    }
}

// Exact port of Sg2SlotSetLfoPitchTbl (RETAIL KERNEL 0x4002A308)
// UPGRADED: mods -- Sg2SlotSetLfoPitchTbl is hookable
inline void Sg2SlotSetLfoPitchTbl(int32_t index, const void* tbl) {
    AOM_MOD_HOOK(Sg2SlotSetLfoPitchTbl, index, tbl);
    if (tbl == nullptr)
        return;  // beq a2,zero
    const std::uint32_t t = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(tbl));
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->lfoPitchTbl = t;
    rec->lfoPitchTblStart = t;
    rec->lfoPitchTblEnd = t + 60u;
}

// Exact port of Sg2SlotSetLfoVolDepth (RETAIL KERNEL 0x4002A648)
// UPGRADED: mods -- Sg2SlotSetLfoVolDepth is hookable
inline void Sg2SlotSetLfoVolDepth(int32_t index, int32_t depth) {
    AOM_MOD_HOOK(Sg2SlotSetLfoVolDepth, index, depth);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    const float f = (depth == 0) ? 0.0f                                     // mtc1 zero,f12
                                 : static_cast<float>(depth) / 0x1.fcp+6f;  // div.s /127.0f
    const float bias = 2147483648.0f;                                       // lui at,0x4f00
    const int32_t raw = (bias <= f)                                         // c.ole.s f0,f12 / bc1f
                            ? (static_cast<int32_t>(f - bias) | static_cast<int32_t>(0x80000000u))
                            : static_cast<int32_t>(f);
    rec->lfoVolDepth = raw;    // sw v1,0(a0)
    const int32_t speedCell =  // lw v0,144(v0)
        rec->lfoVolSpeed;
    if (static_cast<double>(f) != 0.0 &&  // jal fptodp / jal dpcmp
        static_cast<float>(static_cast<std::uint32_t>(speedCell)) != 0.0f) {
        rec->flags |= kSg2SlotLfoVol;
    } else {
        rec->flags &= ~kSg2SlotLfoVol;
    }
}

// Exact port of Sg2SlotSetLfoVolSpeed (RETAIL KERNEL 0x4002A4F8)
// UPGRADED: mods -- Sg2SlotSetLfoVolSpeed is hookable
inline void Sg2SlotSetLfoVolSpeed(int32_t index, int32_t speed) {
    AOM_MOD_HOOK(Sg2SlotSetLfoVolSpeed, index, speed);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    const float f = (speed == 0) ? 0.0f : static_cast<float>(speed) / 0x1.966666p+2f;  // 6.35f
    const float bias = 2147483648.0f;                                                  // lui at,0x4f00
    const int32_t raw =
        (bias <= f) ? (static_cast<int32_t>(f - bias) | static_cast<int32_t>(0x80000000u)) : static_cast<int32_t>(f);
    rec->lfoVolSpeed = raw;    // sw v1,0(a0)
    const int32_t depthCell =  // lw v0,148(v0)
        rec->lfoVolDepth;
    if (static_cast<double>(f) != 0.0 && static_cast<float>(static_cast<std::uint32_t>(depthCell)) != 0.0f) {
        rec->flags |= kSg2SlotLfoVol;
    } else {
        rec->flags &= ~kSg2SlotLfoVol;
    }
}

// Exact port of Sg2SlotSetLfoVolTbl (RETAIL KERNEL 0x4002A4B0)
// UPGRADED: mods -- Sg2SlotSetLfoVolTbl is hookable
inline void Sg2SlotSetLfoVolTbl(int32_t index, const void* tbl) {
    AOM_MOD_HOOK(Sg2SlotSetLfoVolTbl, index, tbl);
    if (tbl == nullptr)
        return;  // beq a2,zero
    const std::uint32_t t = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(tbl));
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->lfoVolTbl = t;
    rec->lfoVolTblStart = t;
    rec->lfoVolTblEnd = t + 60u;
}

// Exact port of Sg2SlotSetLoop (RETAIL KERNEL 0x4002A2B8)
// UPGRADED: mods -- Sg2SlotSetLoop is hookable
inline void Sg2SlotSetLoop(int32_t index) {
    AOM_MOD_HOOK(Sg2SlotSetLoop, index);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->flags |= kSg2SlotLoop;
}

// Exact port of Sg2SlotSetMasPan (RETAIL KERNEL 0x40029FA0)
// UPGRADED: mods -- Sg2SlotSetMasPan is hookable
inline void Sg2SlotSetMasPan(int32_t index, int32_t pan) {
    AOM_MOD_HOOK(Sg2SlotSetMasPan, index, pan);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->masPan = pan;
    if (rec->outVolL == -1)
        return;
    if (rec->outVolR == -1)
        return;
    rec->flags |= kSg2SlotPanDirty;
}

// Exact port of Sg2SlotSetMasTune (RETAIL KERNEL 0x4002A200)
// UPGRADED: mods -- Sg2SlotSetMasTune is hookable
inline void Sg2SlotSetMasTune(int32_t index, int32_t tune) {
    AOM_MOD_HOOK(Sg2SlotSetMasTune, index, tune);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->masTune = tune;
    rec->flags |= kSg2SlotPitchDirty;
}

// Exact port of Sg2SlotSetMasVol (RETAIL KERNEL 0x40029E50)
// UPGRADED: mods -- Sg2SlotSetMasVol is hookable
inline void Sg2SlotSetMasVol(int32_t index, int32_t masterVolL, int32_t masterVolR) {
    AOM_MOD_HOOK(Sg2SlotSetMasVol, index, masterVolL, masterVolR);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->masVolL = masterVolL;
    rec->masVolR = masterVolR;
    if (rec->outVolL == -1)
        return;
    if (rec->outVolR == -1)
        return;
    rec->flags |= kSg2SlotVolDirty;
}

// Exact port of Sg2SlotSetMute (RETAIL KERNEL 0x40029DD0)
// UPGRADED: mods -- Sg2SlotSetMute is hookable
inline void Sg2SlotSetMute(int32_t index, int32_t mute) {
    AOM_MOD_HOOK(Sg2SlotSetMute, index, mute);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->flags = (mute != 0) ? (rec->flags | kSg2SlotMute)    // ori v0,v0,0x8000
                             : (rec->flags & ~kSg2SlotMute);  // and v0,v0,a0
    rec->flags |= kSg2SlotVolDirty;                           // ori v1,v1,0x1000
}

// Exact port of Sg2SlotSetNoiseOffBit (RETAIL KERNEL 0x4002AF48)
// UPGRADED: mods -- Sg2SlotSetNoiseOffBit is hookable
inline void Sg2SlotSetNoiseOffBit(int32_t reg, int32_t mask) {
    AOM_MOD_HOOK(Sg2SlotSetNoiseOffBit, reg, mask);
    iosDI();
    sg2SlotNoiseBits()[static_cast<std::uint32_t>(reg)] &= ~mask;
    iosEI();
}

// Exact port of Sg2SlotSetNoiseOnBit (RETAIL KERNEL 0x4002AEE0)
// UPGRADED: mods -- Sg2SlotSetNoiseOnBit is hookable
inline void Sg2SlotSetNoiseOnBit(int32_t reg, int32_t mask) {
    AOM_MOD_HOOK(Sg2SlotSetNoiseOnBit, reg, mask);
    iosDI();
    sg2SlotNoiseBits()[static_cast<std::uint32_t>(reg)] |= mask;
    iosEI();
}

// Exact port of Sg2SlotSetOutputMode (RETAIL KERNEL 0x4002AFB8)
// UPGRADED: mods -- Sg2SlotSetOutputMode is hookable
inline int32_t Sg2SlotSetOutputMode(int32_t mode) {
    AOM_MOD_HOOK(Sg2SlotSetOutputMode, mode);
    auto* cell = &sg2SlotOutputMode();
    const int32_t prev = *cell;
    *cell = mode;
    return prev;
}

// Exact port of Sg2SlotSetPan (RETAIL KERNEL 0x4002A058)
// UPGRADED: mods -- Sg2SlotSetPan is hookable
inline void Sg2SlotSetPan(int32_t index, int32_t pan) {
    AOM_MOD_HOOK(Sg2SlotSetPan, index, pan);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->pan = pan;
    rec->flags |= kSg2SlotPanDirty;
}

// Exact port of Sg2SlotSetPause (RETAIL KERNEL 0x4002A150)
// UPGRADED: mods -- Sg2SlotSetPause is hookable
inline void Sg2SlotSetPause(int32_t index, int32_t pause) {
    AOM_MOD_HOOK(Sg2SlotSetPause, index, pause);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->flags = (pause != 0) ? (rec->flags | kSg2SlotPause) : (rec->flags & ~kSg2SlotPause);  // addiu a0,zero,-16385
    rec->flags |= kSg2SlotPitchDirty;
}

// Exact port of Sg2SlotSetPitch (RETAIL KERNEL 0x4002A0D8)
// UPGRADED: mods -- Sg2SlotSetPitch is hookable
inline void Sg2SlotSetPitch(int32_t index, int32_t note, int32_t p44, int32_t baseNote, int32_t p48,
                            int32_t directPitch) {
    AOM_MOD_HOOK(Sg2SlotSetPitch, index, note, p44, baseNote, p48, directPitch);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->note = note;                // a1
    rec->coarseTune = p44;           // a2
    rec->baseNote = baseNote;        // a3
    rec->fineTune = p48;             // t0
    rec->directPitch = directPitch;  // t1
    rec->flags |= kSg2SlotPitchDirty;
}

// Exact port of Sg2SlotSetPoltamentParam (RETAIL KERNEL 0x4002A850)
// UPGRADED: mods -- Sg2SlotSetPoltamentParam is hookable
inline void Sg2SlotSetPoltamentParam(int32_t index, int32_t target, float rate) {
    AOM_MOD_HOOK(Sg2SlotSetPoltamentParam, index, target, rate);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    if ((rec->flags & kSg2SlotPortamento) == 0) {  // andi v0,v0,0x0200 / bnel
        const int32_t note =                       // lw v0,36(v1)
            rec->note;
        rec->flags |= kSg2SlotPortamento;  // sw a0,0(v1)
        rec->portaAcc = 0.0f;
        rec->portaStartNote = note;
        rec->portaNote = note;
    }
    const int32_t cur =  // lw v0,208(v1)
        rec->portaNote;
    rec->portaTargetNote = target;
    const float signed_ = (target < cur) ? -rate : rate;  // slt v0,a1,v0 / neg.s f12,f12
    rec->portaRate = signed_;
}

// Exact port of Sg2SlotSetReverbOffBit (RETAIL KERNEL 0x4002AE70)
// UPGRADED: mods -- Sg2SlotSetReverbOffBit is hookable
inline void Sg2SlotSetReverbOffBit(int32_t reg, int32_t mask) {
    AOM_MOD_HOOK(Sg2SlotSetReverbOffBit, reg, mask);
    iosDI();
    sg2SlotReverbBits()[static_cast<std::uint32_t>(reg)] &= ~mask;
    iosEI();
}

// Exact port of Sg2SlotSetReverbOnBit (RETAIL KERNEL 0x4002AE08)
// UPGRADED: mods -- Sg2SlotSetReverbOnBit is hookable
inline void Sg2SlotSetReverbOnBit(int32_t reg, int32_t mask) {
    AOM_MOD_HOOK(Sg2SlotSetReverbOnBit, reg, mask);
    iosDI();
    sg2SlotReverbBits()[static_cast<std::uint32_t>(reg)] |= mask;
    iosEI();
}

// Exact port of Sg2SlotSetSeMasVol (RETAIL KERNEL 0x40029EC0)
// UPGRADED: mods -- Sg2SlotSetSeMasVol is hookable
inline void Sg2SlotSetSeMasVol(int32_t index, int32_t vol) {
    AOM_MOD_HOOK(Sg2SlotSetSeMasVol, index, vol);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->seMasVol = vol;
    if (rec->outVolL == -1)
        return;
    if (rec->outVolR == -1)
        return;
    rec->flags |= kSg2SlotVolDirty;
}

// Exact port of Sg2SlotSetSsa (RETAIL KERNEL 0x40029D68)
// UPGRADED: mods -- Sg2SlotSetSsa is hookable
inline void Sg2SlotSetSsa(int32_t index, int32_t addr) {
    AOM_MOD_HOOK(Sg2SlotSetSsa, index, addr);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->ssa = addr;
    Sg2RemoteSend(3, index, addr, 0);  // j Sg2RemoteSend
}

// Exact port of Sg2SlotSetTimePanParam (RETAIL KERNEL 0x4002A810)
// UPGRADED: mods -- Sg2SlotSetTimePanParam is hookable
inline void Sg2SlotSetTimePanParam(int32_t index, float rate, float target) {
    AOM_MOD_HOOK(Sg2SlotSetTimePanParam, index, rate, target);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->flags |= kSg2SlotTimePan;
    rec->timePanRate = rate;      // f12
    rec->timePanTarget = target;  // f13
}

// Exact port of Sg2SlotSetTimePitchParam (RETAIL KERNEL 0x4002A7D0)
// UPGRADED: mods -- Sg2SlotSetTimePitchParam is hookable
inline void Sg2SlotSetTimePitchParam(int32_t index, float rate, float target) {
    AOM_MOD_HOOK(Sg2SlotSetTimePitchParam, index, rate, target);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->flags |= kSg2SlotTimePitch;
    rec->timePitchRate = rate;      // f12
    rec->timePitchTarget = target;  // f13
}

// Exact port of Sg2SlotSetTimeVolParam (RETAIL KERNEL 0x4002A790)
// UPGRADED: mods -- Sg2SlotSetTimeVolParam is hookable
inline void Sg2SlotSetTimeVolParam(int32_t index, float rate, float target) {
    AOM_MOD_HOOK(Sg2SlotSetTimeVolParam, index, rate, target);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->flags |= kSg2SlotTimeVol;
    rec->timeVolRate = rate;      // f12
    rec->timeVolTarget = target;  // f13
}

// Exact port of Sg2SlotSetVol (RETAIL KERNEL 0x40029F70)
// UPGRADED: mods -- Sg2SlotSetVol is hookable
inline void Sg2SlotSetVol(int32_t index, int32_t vol) {
    AOM_MOD_HOOK(Sg2SlotSetVol, index, vol);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->vol = vol;
    rec->flags |= kSg2SlotVolDirty;
}

// Exact port of Sg2SlotSetVolPhase (RETAIL KERNEL 0x4002A280)
// UPGRADED: mods -- Sg2SlotSetVolPhase is hookable
inline void Sg2SlotSetVolPhase(int32_t index, int32_t phase, int32_t phase2) {
    AOM_MOD_HOOK(Sg2SlotSetVolPhase, index, phase, phase2);
    Sg2Slot* const rec = &sg2SlotTable()[index];
    rec->volPhaseL = static_cast<int16_t>(phase);   // sh a1,116(a3)
    rec->volPhaseR = static_cast<int16_t>(phase2);  // sh a2,118(v0)
    rec->flags |= kSg2SlotVolPhaseDirty;
}

// Exact port of Sg2SlotSetVolShiftDownParam (RETAIL KERNEL 0x4002AFD0)
// UPGRADED: mods -- Sg2SlotSetVolShiftDownParam is hookable
inline int32_t Sg2SlotSetVolShiftDownParam(int32_t param) {
    AOM_MOD_HOOK(Sg2SlotSetVolShiftDownParam, param);
    auto* cell = &sg2SlotVolShiftDown();
    const int32_t prev = *cell;  // lw v0,0(v1)
    *cell = param;               // sw a0,0(v1)
    return prev;
}

// Exact port of Sg2SlotTbl (RETAIL KERNEL 0x4002BB60)
// UPGRADED: mods -- Sg2SlotTbl is hookable
inline char* Sg2SlotTbl(int32_t group, char* out) {
    AOM_MOD_HOOK(Sg2SlotTbl, group, out);
    int32_t idx = static_cast<int32_t>(static_cast<std::uint32_t>(group) * 24u);      // a2 = start slot
    const int32_t end = static_cast<int32_t>(static_cast<std::uint32_t>(idx) + 24u);  // t1, 32-bit wrap
    int32_t cursor = 0;                                                               // a1
    const Sg2Slot* rec = &sg2SlotTable()[idx];                                        // a3, minus 4
    // 0x4002BB74 slt v0,a2,v1 tests the range before the first pass too: no pass when start+24 wraps.
    for (; idx < end; ++idx, ++rec) {
        char ch = '-';               // addiu v1,zero,45
        if (rec->type != 0) {        // lw v0,0(a3) ; beq
            ch = static_cast<char>(  // lbu + 48, then sll/sra 24
                static_cast<int8_t>(static_cast<int32_t>(*reinterpret_cast<const uint8_t*>(&rec->type)) + 48));
        }
        out[cursor++] = ch;                             // sb v1,0(v0) -- always
        if (idx != 0 && idx != 24 && (idx % 4) == 3) {  // the two beq guards + bnel
            out[cursor++] = ' ';                        // sb t2,0(v0)
        }
    }
    out[cursor] = '\0';   // sb zero,0(v0)
    return out + cursor;  // addu v0,t0,a1
}

// Exact port of Sg2SlotTickProc (RETAIL KERNEL 0x4002AFF8)
// UPGRADED: mods -- Sg2SlotTickProc is hookable
inline void Sg2SlotTickProc() {
    AOM_MOD_HOOK(Sg2SlotTickProc);
    iosDI();  // 400298e8 jal DIntr

    for (std::int32_t slot = 0; slot < 48; ++slot) {  // 4002a114 slti v0,s5,48
        Sg2Slot* const rec = &sg2SlotTable()[slot];

        std::int32_t flags = rec->flags;  // 40029908
        if ((flags & kSg2SlotInUse) == 0)
            continue;  // 40029910 beql -- in use

        // 40029918..40029944  age the slot; three ticks on, ask the IOP whether the release
        //   has finished, and if it has hard-reset the record.
        const std::int32_t age = rec->age + 1;
        rec->age = age;                             // 40029928, a delay slot
        if (rec->type > 0 &&                        // 40029924 blez v1
            age >= 3 &&                             // 4002992c slti v0,v0,3
            Sg2RemoteGetSlotReleaseLv(slot) < 2) {  // 40029938 / slti v0,v0,2
            // 4002994c..40029a10.  s6 = 0x40033A30 and a1 = s6+60 = 0x40033A6C are the two
            // sect-5 wave tables; s2 = 127, s3 = -1, s8 = 64 are the prologue's constants;
            // the two `sh` stores are HALFWORDS.  Offsets below are s1(-relative) + 148.
            const std::uint32_t kWaveA = cell::kernel::sg2SlotDefaultLfoTable;
            const std::uint32_t kWaveB = cell::kernel::sg2SlotDefaultLfoTableEnd;
            rec->masTune = 4096;
            rec->volPhaseL = 1;
            rec->lfoVolTblEnd = kWaveB;
            rec->flags = 0;                                                        // ae20ff6c
            rec->allocStamp = 0;                                                   // ae20ff74
            rec->type = 0;                                                         // ae20ff70
            rec->age = 0;                                                          // ae20ff8c
            rec->group = -1;                                                       // ae33ff88
            rec->priority = -1;                                                    // ae33ff84
            rec->masVolR = 127;                                                    // ae32ffa8
            rec->masVolL = 127;                                                    // ae32ffa4
            rec->baseVol = 127;                                                    // ae32ffb0
            rec->seMasVol = 127;                                                   // ae32ffac
            rec->basePan = 64;                                                     // ae3effbc
            rec->masPan = 64;                                                      // ae3effb8
            rec->pan = -1;                                                         // ae33ffc0
            rec->vol = -1;                                                         // ae33ffb4
            rec->directPitch = 4096;                                               // ae23ffdc
            rec->fineTune = 0;                                                     // ae20ff9c
            rec->bendRange = 0;                                                    // ae20ffc4
            rec->bendValue = 64;                                                   // ae3effc8
            rec->volPhaseR = 1;                                                    // a624ffe2 sh a0,-30
            rec->lfoPitchTblStart = kWaveA;                                        // ae36fff4
            rec->lfoPitchTbl = kWaveA;                                             // ae36fff0
            rec->lfoPitchTblEnd = kWaveB;                                          // ae25fff8
            rec->lfoPitchSpeed = 0;                                                // ae20ffe4
            rec->lfoVolTblStart = kWaveA;                                          // ae36000c
            rec->lfoVolTbl = kWaveA;                                               // ae360008
            rec->lfoVolDepth = 0;                                                  // ae200000
            rec->lfoVolSpeed = 0;                                                  // ae20fffc
            rec->outVolR = -1;                                                     // ae33ffd8
            rec->outVolL = -1;                                                     // ae33ffd4
            rec->portaTargetNote = -1;                                             // ae330040 sw s3,+64
            rec->portaNote = -1;                                                   // ac5300c0 (via rec+16)
            rec->portaAcc = 0.0f;                                                  // e6200048
            rec->portaRate = 0.0f;                                                 // e6200044
            rec->timePanAcc = 0.0f;                                                // e6200028
            rec->timePitchAcc = 0.0f;                                              // e6200034
            rec->portaStartNote = -1;                                              // ae330038
            rec->timeVolAcc = 0.0f;                                                // e4c000a0 (via rec+16)
            continue;                                                              // b 0x4002a10c
        }
        // The `beql` at 0x40029944 reloads t0 from rec+0x00 on its taken path; nothing has
        // written that cell since 0x40029908, so `flags` already holds the same value.
        if (flags == 0)
            continue;  // 40029a18 beq t0,zero

        bool dirty = false;  // 40029a24 daddu a0,zero,zero

        // ── envelope A (flag 0x20).  rec+0xB0 accumulates rec+0xAC toward rec+0xA8, and every
        //    time its INTEGER part moves the step is added to the level at rec+0x48.
        if (flags & kSg2SlotTimeVol) {  // 40029a20
            const float delta = rec->timeVolRate;
            const float acc = rec->timeVolAcc;
            const std::int32_t oldI = static_cast<std::int32_t>(acc);  // cvt.w.s
            const float nacc = acc + delta;                            // add.s f1,f0,f2
            const std::int32_t newI = static_cast<std::int32_t>(nacc);
            rec->timeVolAcc = nacc;  // 40029a48, a delay slot
            if (newI != oldI) {      // 40029a44 beq v1,v0
                const std::int32_t lvl = rec->vol + newI;
                rec->vol = lvl;                       // 40029a64
                rec->timeVolAcc =                     // 40029a70, always
                    nacc - static_cast<float>(newI);  // sub.s f0,f1,f0
                float target = 0.0f;
                bool reached = false;
                if (0.0f < delta) {  // c.olt.s f3,f2 / bc1f
                    target = rec->timeVolTarget;
                    if (!(lvl < static_cast<std::int32_t>(target)))
                        reached = true;  // slt/beq
                }
                if (!reached && delta < 0.0f) {  // c.olt.s f2,f3 / bc1f
                    target = rec->timeVolTarget;
                    if (!(static_cast<std::int32_t>(target) < lvl))
                        reached = true;  // slt/bne
                }
                dirty = true;  // every arm reaches an a0 = 1
                if (reached) {
                    rec->vol =                              // 40029ab4: swc1 of
                        static_cast<std::int32_t>(target);  //   cvt.w.s(target)
                    rec->timeVolRate = 0.0f;                // 40029ac0
                    flags &= ~kSg2SlotTimeVol;              // and v0,t0,-33
                    rec->flags = flags;
                }
            }
        }

        // ── envelope B (flag 0x40).  Same shape over rec+0xBC / 0xB8 / 0xB4 and the level at
        //    rec+0x54, except the target test is done in FLOAT (c.ole.s), not in int.
        if (flags & kSg2SlotTimePan) {  // 40029ad4
            const float delta = rec->timePanRate;
            const float acc = rec->timePanAcc;
            const std::int32_t oldI = static_cast<std::int32_t>(acc);
            const float nacc = acc + delta;
            const std::int32_t newI = static_cast<std::int32_t>(nacc);
            rec->timePanAcc = nacc;  // 40029afc, a delay slot
            if (newI != oldI) {      // 40029af8
                const std::int32_t lvl = rec->pan + newI;
                rec->pan = lvl;    // 40029b18
                rec->timePanAcc =  // 40029b24, always
                    nacc - static_cast<float>(newI);
                float target = 0.0f;
                bool reached = false;
                if (0.0f < delta) {  // 40029b14 c.olt.s f3,f2
                    target = rec->timePanTarget;
                    if (target <= static_cast<float>(lvl))
                        reached = true;  // c.ole.s / bc1t
                }
                if (!reached && delta < 0.0f) {  // 40029b40 c.olt.s f2,f3
                    target = rec->timePanTarget;
                    if (static_cast<float>(lvl) <= target)
                        reached = true;  // c.ole.s / bc1f
                }
                dirty = true;
                if (reached) {
                    rec->pan =                              // 40029b68: swc1 of
                        static_cast<std::int32_t>(target);  //   cvt.w.s(target)
                    rec->timePanRate = 0.0f;                // 40029b74
                    flags &= ~kSg2SlotTimePan;              // and v0,t0,-65
                    rec->flags = flags;
                }
            }
        }

        // ── three self-clearing "something changed" bits.
        if (flags & kSg2SlotVolPhaseDirty) {  // 40029b88
            dirty = true;
            flags &= ~kSg2SlotVolPhaseDirty;  // and v0,t0,-257
            rec->flags = flags;
        }
        if (flags & kSg2SlotVolDirty) {  // 40029ba4
            dirty = true;
            flags &= ~kSg2SlotVolDirty;  // and v0,t0,-4097
            rec->flags = flags;
        }
        if (flags & kSg2SlotPanDirty) {  // 40029bc0
            dirty = true;
            flags &= ~kSg2SlotPanDirty;  // and v0,t0,-8193
            rec->flags = flags;
        }

        // ── volume / pan command (Sg2RemoteSend 1), only when something moved.
        if (dirty) {                       // 40029bd8 beq a0,zero
            const std::int32_t savedLvl =  // 40029be0 t7 = rec+0x48
                rec->vol;

            // 40029be4..40029c24  pan = clamp(rec+0x4C + rec+0x50 + rec+0x54 - 128) unless bit
            //   0 of the mode word forces the 64 centre.  Both clamps are slt + movz.
            std::int32_t pan = 64;  // 40029bf8 addiu a3,zero,64
            if ((sg2SlotOutputMode() & 1) == 0) {
                pan = rec->masPan + rec->basePan + rec->pan - 128;
                if (!(pan < 128))
                    pan = 127;  // slti v0 / movz a3,s2
                if (!(0 < pan))
                    pan = 1;  // slt  v1 / movz a3,a1
            }

            // 40029c28..40029cd4  each side is (base * velocity * envA) / 16129, and mode 2
            //   scales again by rec+0x40 / 127.  16129 = 127*127; the `beql .. break` pairs
            //   are the compiler's divide-by-zero traps on constants and never fire.
            const std::int32_t mode = rec->type;    // t3
            const std::int32_t vel = rec->baseVol;  // t1
            const std::int32_t envA = rec->vol;     // t2
            std::int32_t l = (rec->masVolL * vel) * envA / 16129;
            if (mode == 2)
                l = l * rec->seMasVol / 127;
            if (l < 0)
                l = 0;  // slti v1 / movn a2,zero
            std::int32_t r = (rec->masVolR * vel) * envA / 16129;
            if (mode == 2)
                r = r * rec->seMasVol / 127;
            if (r < 0)
                r = 0;  // slti v1 / movn a1,zero

            // 40029c58 `lhu a3,13664(a3)` -- pan_tbl at 0x40033560, indexed by pan*2.
            const std::uint16_t e = *::kernel::ps2mem::ps2ptr<const std::uint16_t>(
                static_cast<std::uint32_t>(static_cast<std::uintptr_t>(cell::kernel::pan_tbl) +
                                           static_cast<std::uintptr_t>(static_cast<std::uint32_t>(pan)) * 2u));
            const std::int32_t panL = static_cast<std::int32_t>(e >> 8) & 0xFF;  // sra 8 / andi
            const std::int32_t panR = static_cast<std::int32_t>(e) & 0xFF;       // andi 0x00ff
            const std::int32_t shift =                                           // 40029cfc, cell 0x400D8DAC
                sg2SlotVolShiftDown();
            // `mult v0,a2,v0` and `mult1 a0,a1,a0` are the R5900's TWO multiply pipelines --
            // the same arithmetic in a separate result register -- then an ARITHMETIC srav,
            // which uses only the low five bits of the shift amount.
            std::int32_t volL = (l * panL) >> (shift & 31);  // 40029cec / 40029d00
            std::int32_t volR = (r * panR) >> (shift & 31);  // 40029cf0 mult1 / 40029d04
            if (!(volL < 16384))
                volL = 16383;  // 40029d14 slti / bnel
            if (!(volR < 16384))
                volR = 16383;  // 40029d2c slti / bnel
            if (rec->volPhaseL == -1)
                volL = -volL;  // lh / bnel
            if (rec->volPhaseR == -1)
                volR = -volR;     // lh / bnel
            rec->outVolL = volL;  // 40029d80, a bnel delay
            rec->outVolR = volR;  // 40029d90, a bnel delay
            // 40029d9c `sw t7,72(s0)` sits in the ALWAYS-run delay slot of the 0x8000 test and
            // rewrites rec+0x48 with the value read at 0x40029BE0.  Nothing between the two
            // touches that cell, so it is a no-op; reproduced for exactness.
            rec->vol = savedLvl;
            if (flags & kSg2SlotMute) {        // 40029d94 andi / bne
                Sg2RemoteSend(1, slot, 0, 0);  // 40029dcc
            } else {
                Sg2RemoteSend(1, slot,  // 40029dac
                              rec->outVolL, rec->outVolR);
            }
            flags = rec->flags;  // 40029db8 / 40029dd4
        }

        // ── pitch half.  t1/t2/t3 start at zero; a3 and t4 default to the record's own
        //    modulation depth and value, both loaded BEFORE the 0x4000 test (0x40029DE8 and
        //    0x40029DF0, the latter a delay slot that always runs).
        bool pitchDirty = false;               // t1
        std::int32_t coarse = 0;               // t2
        std::int32_t fine = 0;                 // t3
        std::int32_t hiByte = rec->bendRange;  // a3
        std::int32_t loByte = rec->bendValue;  // t4

        if ((flags & kSg2SlotPause) == 0) {  // 40029dec bne -> 0x4002a018
            // pitch envelope (flag 0x10) over rec+0xC8 / 0xC4 / 0xC0, in cents: twelve cents
            // make a semitone (s4 = 12) and the remainder is scaled by 4/3 (a0 = 3).
            if (flags & kSg2SlotTimePitch) {  // 40029df8 beql
                const float delta = rec->timePitchRate;
                float acc = rec->timePitchAcc + delta;  // add.s
                rec->timePitchAcc = acc;                // 40029e18, always
                const float target = rec->timePitchTarget;
                bool reached = false;
                if (0.0f < delta)
                    reached = (target <= acc);  // c.olt.s / c.ole.s / bc1t
                else if (delta < 0.0f)
                    reached = (acc <= target);  // c.olt.s / c.ole.s / bc1fl
                if (reached) {
                    rec->timePitchAcc = target;   // 40029e4c
                    rec->timePitchRate = 0.0f;    // 40029e54
                    flags &= ~kSg2SlotTimePitch;  // and v0,t0,-17
                    rec->flags = flags;
                }
                acc = rec->timePitchAcc;                                    // reloaded on every path
                const std::int32_t cents = static_cast<std::int32_t>(acc);  // cvt.w.s
                pitchDirty = true;                                          // 40029e78
                coarse = cents / 12;                                        // div v1,s4 ; mflo
                fine = ((cents % 12) * 4) / 3;                              // mfhi ; sll 2 ; div a0
            }

            // portamento (flag 0x200): rec+0xDC accumulates rec+0xD8 clamped to +/-480, and
            // its integer part advances rec+0xD0 away from rec+0xCC.
            if (flags & kSg2SlotPortamento) {  // 40029ea0
                const std::int32_t shadow = rec->portaTargetNote;
                if (shadow != rec->portaNote) {  // 40029eb0 beql
                    float acc = rec->portaAcc + rec->portaRate;
                    rec->portaAcc = acc;  // 40029ed4, always
                    if (480.0f < acc) {   // lui at,0x43f0 -> 480.0f
                        acc = 480.0f;
                        rec->portaAcc = acc;  // 40029ed8
                    }
                    acc = rec->portaAcc;
                    if (acc < -480.0f) {  // lui at,0xc3f0 -> -480.0f
                        acc = -480.0f;
                        rec->portaAcc = acc;  // 40029ef4
                    }
                    const std::int32_t cents = static_cast<std::int32_t>(acc);  // cvt.w.s
                    pitchDirty = true;                                          // 40029f14
                    const std::int32_t semis = cents / 12;                      // div a0,s4 ; mflo
                    const std::int32_t frac = ((cents % 12) * 4) / 3;           // mfhi ; sll 2 ; div 3
                    const std::int32_t now = rec->portaStartNote + semis;
                    rec->portaNote = now;  // 40029f30
                    coarse += semis;       // 40029f3c, ALWAYS (delay slot)
                    if (shadow != now)
                        fine += frac;  // 40029f44, only when != (beq)
                } else {
                    rec->note = shadow;            // 40029f48
                    flags &= ~kSg2SlotPortamento;  // and v0,-513
                    rec->flags = flags;
                }
            }

            // vibrato / LFO (flag 0x400) over the four words at rec+0x78.
            if (flags & kSg2SlotLfoPitch) {  // 40029f5c
                std::int32_t ctr = rec->lfoPitchSpeed;
                if ((ctr & 0xF000) != 0) {                              // 40029f6c
                    const std::int32_t hi = static_cast<std::int32_t>(  // srl 12, then +0xFFFF
                        (0xFFFFu + (static_cast<std::uint32_t>(ctr) >> 12)) & 0xFFFFu);
                    ctr = (ctr & 0x0FFF) | (hi << 12);
                    rec->lfoPitchSpeed = ctr;  // 40029f94
                    rec->lfoPitchPhase +=      // 40029fa0
                        (ctr & 0x0FFF);
                } else {
                    ctr |= 0x6000;  // 40029fa8 ori v0,v1,0x6000
                    rec->lfoPitchSpeed = ctr;
                }
                std::int32_t phase = rec->lfoPitchPhase;
                if (!(static_cast<std::uint32_t>(phase) < 240u)) {  // 40029fb4 sltiu 240
                    phase = static_cast<std::int32_t>(              // 40029fc8 srl v0,v0,1
                        static_cast<std::uint32_t>(rec->lfoPitchSpeed & 0x0FFF) >> 1);
                    rec->lfoPitchPhase = phase;  // 40029fcc
                }
                const std::uint8_t* const wave = ::kernel::ps2mem::ps2ptr<const std::uint8_t>(
                    static_cast<std::uint32_t>(rec->lfoPitchTbl));  // lw v1,12(a2)
                const std::uint32_t depth = static_cast<std::uint32_t>(rec->lfoPitchDepth);
                const std::uint32_t sample =  // lbu at wave + (phase >> 2)
                    wave[static_cast<std::uint32_t>(phase) >> 2];
                flags = rec->flags;                                          // 40029ffc
                pitchDirty = true;                                           // 4002a004
                loByte = static_cast<std::int32_t>((sample * depth) / 255u)  // divu 255
                         - static_cast<std::int32_t>((depth + 1u) >> 1)      // srl a0,a0,1
                         + 64;                                               // 4002a014
            }
        }

        if (flags & kSg2SlotPitchDirty) {  // 4002a018
            pitchDirty = true;
            flags &= ~kSg2SlotPitchDirty;  // and v0,t0,-129
            rec->flags = flags;
        }
        if (!pitchDirty)
            continue;  // 4002a030 beq t1,zero

        // 4002a038..4002a09c  mode 1 bends around the 64 centre of rec+0x5C, scaled by
        //   rec+0x58; the 64 comparison is UNSIGNED (sltiu) and both shifts are LOGICAL.
        if (rec->type == 1) {  // 4002a03c bnel
            const std::uint32_t depth = static_cast<std::uint32_t>(rec->bendRange);
            const std::int32_t v = rec->bendValue;
            if (!(static_cast<std::uint32_t>(v) < 64u)) {  // 4002a048 sltiu v0,v1,64
                const std::uint32_t p = static_cast<std::uint32_t>(v - 64) * depth;
                coarse += static_cast<std::int32_t>(p >> 6);         // srl v0,v0,6
                fine += static_cast<std::int32_t>((p >> 2) & 0xFu);  // srl 2 ; andi 0xF
            } else {
                const std::uint32_t p = static_cast<std::uint32_t>(64 - v) * depth;
                coarse -= static_cast<std::int32_t>(p >> 6);
                fine -= static_cast<std::int32_t>((p >> 2) & 0xFu);
            }
            hiByte = 1;   // 4002a094
            loByte = 64;  // 4002a098
        }

        // 4002a0a0..4002a108  pack the two command words and ship it.
        coarse += rec->coarseTune;      // 4002a0ac
        coarse += rec->note;            // 4002a0b4
        fine += rec->fineTune;          // 4002a0c0
        const std::int32_t liveFlags =  // 4002a0b8 lw a0,0(s0)
            rec->flags;
        std::uint32_t w0 = (static_cast<std::uint32_t>(  // sll a2,a1,24
                                rec->baseNote)
                            << 24) |
                           ((static_cast<std::uint32_t>(coarse) << 16) & 0x00FF0000u)  // sll 16 / and
                           | ((static_cast<std::uint32_t>(fine) << 8) & 0x0000FF00u)   // sll 8  / andi
                           | static_cast<std::uint32_t>(loByte);                       // 4002a0e8 or
        std::uint32_t w1 = static_cast<std::uint32_t>(hiByte) << 24;                   // 4002a0a8
        if ((liveFlags & kSg2SlotPause) == 0) {                                        // 4002a0e4
            w1 |= static_cast<std::uint32_t>(                                          // 4002a0f8
                (rec->directPitch + rec->masTune) - 4096);
        }
        Sg2RemoteSend(4, slot, static_cast<std::int32_t>(w0),  // 4002a104
                      static_cast<std::int32_t>(w1));
    }

    // ── tail: four module-wide commands.  Two shadow-compare pairs (9 and 10) resend only when
    //    the live pair has moved; two accumulator pairs (7 = key-on, 8 = key-off) fire whenever
    //    their sum is non-zero and are then cleared.
    {
        std::int32_t* const shadow = ::kernel::ps2mem::ps2ptr<std::int32_t>(  // 0x400D8D98
            static_cast<std::uint32_t>(cell::kernel::sg2SlotReverbBitsSent));
        std::int32_t* const live = ::kernel::ps2mem::ps2ptr<std::int32_t>(  // 0x400D8D90
            static_cast<std::uint32_t>(cell::kernel::sg2SlotReverbBits));
        if (shadow[0] != live[0] || shadow[1] != live[1]) {  // 4002a13c / 4002a148
            Sg2RemoteSend(9, 0, live[0], live[1]);           // 4002a15c
            shadow[0] = live[0];                             // 4002a16c
            shadow[1] = live[1];                             // 4002a170
        }
    }
    {
        std::int32_t* const shadow = ::kernel::ps2mem::ps2ptr<std::int32_t>(  // 0x400D8D88
            static_cast<std::uint32_t>(cell::kernel::sg2SlotNoiseBitsSent));
        std::int32_t* const live = ::kernel::ps2mem::ps2ptr<std::int32_t>(  // 0x400D8D80
            static_cast<std::uint32_t>(cell::kernel::sg2SlotNoiseBits));
        if (shadow[0] != live[0] || shadow[1] != live[1]) {  // 4002a18c / 4002a198
            Sg2RemoteSend(10, 0, live[0], live[1]);          // 4002a1ac
            shadow[0] = live[0];                             // 4002a1bc
            shadow[1] = live[1];                             // 4002a1c0
        }
    }
    {
        std::int32_t* const keyOn = ::kernel::ps2mem::ps2ptr<std::int32_t>(  // 0x400D8D70
            static_cast<std::uint32_t>(cell::kernel::sg2SlotKeyOnBits));
        if (keyOn[0] + keyOn[1] != 0) {               // 4002a1d4 addu / beq
            Sg2RemoteSend(7, 0, keyOn[0], keyOn[1]);  // 4002a1e0
            keyOn[1] = 0;                             // 4002a1e8
            keyOn[0] = 0;                             // 4002a1ec
        }
    }
    {
        std::int32_t* const keyOff = ::kernel::ps2mem::ps2ptr<std::int32_t>(  // 0x400D8D78
            static_cast<std::uint32_t>(cell::kernel::sg2SlotKeyOffBits));
        if (keyOff[0] + keyOff[1] != 0) {               // 4002a200 addu / beq
            Sg2RemoteSend(8, 0, keyOff[0], keyOff[1]);  // 4002a20c
            keyOff[1] = 0;                              // 4002a214
            keyOff[0] = 0;                              // 4002a218
        }
    }

    iosEI();  // 4002a228 jal EIntr
}

// Exact port of Sg2SlotVabKeyOff (RETAIL KERNEL 0x4002AAE0)
// UPGRADED: mods -- Sg2SlotVabKeyOff is hookable
inline void Sg2SlotVabKeyOff(int32_t vabId, int32_t key14, int32_t key24) {
    AOM_MOD_HOOK(Sg2SlotVabKeyOff, vabId, key14, key24);
    iosDI();                            // jal 0x4010FB20 DIntr
    for (int32_t i = 0; i < 48; ++i) {  // slti v0,a2,48 / bne
        Sg2Slot* const rec = &sg2SlotTable()[i];
        int32_t flags = rec->flags;
        if ((flags & kSg2SlotInUse) == 0)
            continue;  // andi 0x0001
        if (rec->vab != vabId)
            continue;
        if (rec->ch != key14)
            continue;
        if (rec->note != key24)
            continue;
        flags &= ~kSg2SlotDumper;  // and a0,a1,t5 (-9)
        rec->flags = flags;
        int32_t* const word = &sg2SlotKeyOffBits()[i < 24 ? 0 : 1];  // movz v1,zero,v0
        *word |= 1 << (i < 24 ? i : i - 24);                         // sllv t1,a2 / a2-24
    }
    iosEI();  // j 0x4010FB70 EIntr
}

// Exact port of Sg2SlotVabKeyOffGroup (RETAIL KERNEL 0x4002ABF0)
// UPGRADED: mods -- Sg2SlotVabKeyOffGroup is hookable
inline void Sg2SlotVabKeyOffGroup(int32_t vabId, int32_t group) {
    AOM_MOD_HOOK(Sg2SlotVabKeyOffGroup, vabId, group);
    iosDI();                            // jal 0x4010FB20 DIntr
    for (int32_t i = 0; i < 48; ++i) {  // slti v0,s0,48 / bne
        Sg2Slot* const rec = &sg2SlotTable()[i];
        const int32_t flags = rec->flags;
        if ((flags & kSg2SlotInUse) == 0)
            continue;  // andi 0x0001
        if (rec->vab != vabId)
            continue;
        if (rec->group != group)
            continue;
        Sg2SlotSetAdsr(i, 0, 8);
        int32_t* const word = &sg2SlotKeyOffBits()[i < 24 ? 0 : 1];
        *word |= 1 << (i < 24 ? i : i - 24);
        rec->group = -1;
    }
    iosEI();  // j 0x4010FB70 EIntr
}

// Exact port of setPcmTickProcFunc (PREVIEW KERNEL 0x4001D7D8):
// UPGRADED: mods -- setPcmTickProcFunc is hookable
inline void setPcmTickProcFunc(void* func) {
    AOM_MOD_HOOK(setPcmTickProcFunc, func);
    pcmTickProcFunc() =  // sw a0,0x774c(v0)
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(func)));
}

// Exact port of setSoundMode (PREVIEW KERNEL 0x4001D858):
// UPGRADED: mods -- setSoundMode is hookable
// UNRECOVERABLE: whether setSoundMode RETURNS a value. It ends in `j Sg2SlotSetOutputMode`
// (which does return one), and a void function tail-calling a value-returning one compiles
// identically. CHOICE: void, the tie-breaker being that kernel_decls.h and the sole call site
// (which casts to `void(*)(int32_t)`) already agree on void.
inline void setSoundMode(int32_t mode) {
    AOM_MOD_HOOK(setSoundMode, mode);
    const int32_t outputMode = (mode == 0) ? 2 : 1;
    soundOutputMode = outputMode;
    Sg2SlotSetOutputMode(outputMode);  // 4001d874 a0=v1 / 4001d87c j -- tail call
}

}  // namespace kernel
