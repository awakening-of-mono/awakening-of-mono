#pragma once

#include <cstddef>
#include <cstdint>
#include "../memory/ps2_memory.h"

namespace kernel {

enum Sg2SlotFlags : std::int32_t {
    kSg2SlotInUse = 0x1,            // guess
    kSg2SlotLoop = 0x4,             // guess
    kSg2SlotDumper = 0x8,           // guess
    kSg2SlotTimePitch = 0x10,       // guess
    kSg2SlotTimeVol = 0x20,         // guess
    kSg2SlotTimePan = 0x40,         // guess
    kSg2SlotPitchDirty = 0x80,      // guess
    kSg2SlotVolPhaseDirty = 0x100,  // guess
    kSg2SlotPortamento = 0x200,     // guess
    kSg2SlotLfoPitch = 0x400,       // guess
    kSg2SlotLfoVol = 0x800,         // guess
    kSg2SlotVolDirty = 0x1000,      // guess
    kSg2SlotPanDirty = 0x2000,      // guess
    kSg2SlotPause = 0x4000,         // guess
    kSg2SlotMute = 0x8000,          // guess
};

// Sg2SlotTickProc walks 48 records with a stride of 224.
struct Sg2Slot {
    std::int32_t flags;  // guess
    std::int32_t type;
    std::int32_t allocStamp;  // guess
    std::int32_t slotClass;
    std::int32_t vab;
    std::int32_t ch;
    std::int32_t priority;
    std::int32_t group;
    std::int32_t age;  // guess
    std::int32_t note;
    std::int32_t baseNote;
    std::int32_t coarseTune;  // guess
    std::int32_t fineTune;    // guess
    std::int32_t masTune;
    std::int32_t masVolL;  // guess
    std::int32_t masVolR;  // guess
    std::int32_t seMasVol;
    std::int32_t baseVol;
    std::int32_t vol;
    std::int32_t masPan;
    std::int32_t basePan;
    std::int32_t pan;
    std::int32_t bendRange;
    std::int32_t bendValue;
    std::int32_t ssa;
    std::int16_t adsr1;    // guess
    std::int16_t adsr2;    // guess
    std::int32_t outVolL;  // guess
    std::int32_t outVolR;  // guess
    std::int32_t directPitch;
    std::int16_t volPhaseL;  // guess
    std::int16_t volPhaseR;  // guess
    std::int32_t lfoPitchSpeed;
    std::int32_t lfoPitchDepth;
    std::int32_t lfoPitchPhase;      // guess
    std::uint32_t lfoPitchTbl;       // guess
    std::uint32_t lfoPitchTblStart;  // guess
    std::uint32_t lfoPitchTblEnd;    // guess
    std::int32_t lfoVolSpeed;
    std::int32_t lfoVolDepth;
    std::uint8_t pad98[0x4];
    std::uint32_t lfoVolTbl;       // guess
    std::uint32_t lfoVolTblStart;  // guess
    std::uint32_t lfoVolTblEnd;    // guess
    float timeVolTarget;           // guess
    float timeVolRate;             // guess
    float timeVolAcc;              // guess
    float timePanTarget;           // guess
    float timePanRate;             // guess
    float timePanAcc;              // guess
    float timePitchTarget;         // guess
    float timePitchRate;           // guess
    float timePitchAcc;            // guess
    std::int32_t portaStartNote;   // guess
    std::int32_t portaNote;        // guess
    std::int32_t portaTargetNote;  // guess
    float portaRate;               // guess
    float portaAcc;                // guess
};
static_assert(offsetof(Sg2Slot, flags) == 0x0);
static_assert(offsetof(Sg2Slot, type) == 0x4);
static_assert(offsetof(Sg2Slot, allocStamp) == 0x8);
static_assert(offsetof(Sg2Slot, slotClass) == 0xC);
static_assert(offsetof(Sg2Slot, vab) == 0x10);
static_assert(offsetof(Sg2Slot, ch) == 0x14);
static_assert(offsetof(Sg2Slot, priority) == 0x18);
static_assert(offsetof(Sg2Slot, group) == 0x1C);
static_assert(offsetof(Sg2Slot, age) == 0x20);
static_assert(offsetof(Sg2Slot, note) == 0x24);
static_assert(offsetof(Sg2Slot, baseNote) == 0x28);
static_assert(offsetof(Sg2Slot, coarseTune) == 0x2C);
static_assert(offsetof(Sg2Slot, fineTune) == 0x30);
static_assert(offsetof(Sg2Slot, masTune) == 0x34);
static_assert(offsetof(Sg2Slot, masVolL) == 0x38);
static_assert(offsetof(Sg2Slot, masVolR) == 0x3C);
static_assert(offsetof(Sg2Slot, seMasVol) == 0x40);
static_assert(offsetof(Sg2Slot, baseVol) == 0x44);
static_assert(offsetof(Sg2Slot, vol) == 0x48);
static_assert(offsetof(Sg2Slot, masPan) == 0x4C);
static_assert(offsetof(Sg2Slot, basePan) == 0x50);
static_assert(offsetof(Sg2Slot, pan) == 0x54);
static_assert(offsetof(Sg2Slot, bendRange) == 0x58);
static_assert(offsetof(Sg2Slot, bendValue) == 0x5C);
static_assert(offsetof(Sg2Slot, ssa) == 0x60);
static_assert(offsetof(Sg2Slot, adsr1) == 0x64);
static_assert(offsetof(Sg2Slot, adsr2) == 0x66);
static_assert(offsetof(Sg2Slot, outVolL) == 0x68);
static_assert(offsetof(Sg2Slot, outVolR) == 0x6C);
static_assert(offsetof(Sg2Slot, directPitch) == 0x70);
static_assert(offsetof(Sg2Slot, volPhaseL) == 0x74);
static_assert(offsetof(Sg2Slot, volPhaseR) == 0x76);
static_assert(offsetof(Sg2Slot, lfoPitchSpeed) == 0x78);
static_assert(offsetof(Sg2Slot, lfoPitchDepth) == 0x7C);
static_assert(offsetof(Sg2Slot, lfoPitchPhase) == 0x80);
static_assert(offsetof(Sg2Slot, lfoPitchTbl) == 0x84);
static_assert(offsetof(Sg2Slot, lfoPitchTblStart) == 0x88);
static_assert(offsetof(Sg2Slot, lfoPitchTblEnd) == 0x8C);
static_assert(offsetof(Sg2Slot, lfoVolSpeed) == 0x90);
static_assert(offsetof(Sg2Slot, lfoVolDepth) == 0x94);
static_assert(offsetof(Sg2Slot, lfoVolTbl) == 0x9C);
static_assert(offsetof(Sg2Slot, lfoVolTblStart) == 0xA0);
static_assert(offsetof(Sg2Slot, lfoVolTblEnd) == 0xA4);
static_assert(offsetof(Sg2Slot, timeVolTarget) == 0xA8);
static_assert(offsetof(Sg2Slot, timeVolRate) == 0xAC);
static_assert(offsetof(Sg2Slot, timeVolAcc) == 0xB0);
static_assert(offsetof(Sg2Slot, timePanTarget) == 0xB4);
static_assert(offsetof(Sg2Slot, timePanRate) == 0xB8);
static_assert(offsetof(Sg2Slot, timePanAcc) == 0xBC);
static_assert(offsetof(Sg2Slot, timePitchTarget) == 0xC0);
static_assert(offsetof(Sg2Slot, timePitchRate) == 0xC4);
static_assert(offsetof(Sg2Slot, timePitchAcc) == 0xC8);
static_assert(offsetof(Sg2Slot, portaStartNote) == 0xCC);
static_assert(offsetof(Sg2Slot, portaNote) == 0xD0);
static_assert(offsetof(Sg2Slot, portaTargetNote) == 0xD4);
static_assert(offsetof(Sg2Slot, portaRate) == 0xD8);
static_assert(offsetof(Sg2Slot, portaAcc) == 0xDC);
static_assert(sizeof(Sg2Slot) == 0xE0);

}  // namespace kernel

inline ::kernel::Sg2Slot* sg2SlotTable() {
    return ::kernel::ps2mem::ps2ptr<::kernel::Sg2Slot>(cell::kernel::sg2SlotTable);
}
