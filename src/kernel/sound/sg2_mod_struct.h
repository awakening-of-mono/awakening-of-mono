#pragma once

#include <cstddef>
#include <cstdint>
#include "../memory/ps2_memory.h"

namespace kernel {

// Sg2ModInitBgmRec fills sixteen of these from Sg2Mod +0x2B0, stride 112.
struct Sg2ModMidiCh {
    std::int32_t modId;       // guess
    std::int32_t bankSelect;  // guess
    std::int32_t program;     // guess
    std::int32_t pan;         // guess
    std::int32_t mute;        // guess
    std::int32_t volume;      // guess
    std::int32_t velocity;    // guess
    std::int32_t note;        // guess
    std::int32_t expression;   // guess
    std::int32_t reverbDepth;  // guess
    std::int32_t isDrum;       // guess
    std::int32_t applyNoteShift;  // guess
    std::int32_t damper;  // guess
    std::int32_t bendValue;
    std::int32_t portamento;  // guess
    float portamentoTime;     // guess
    std::int32_t seProgram;   // guess
    std::int16_t volPhaseL;  // guess
    std::int16_t volPhaseR;  // guess
    std::int32_t directPitch;  // guess
    std::int32_t lfoPitchSpeed;
    std::int32_t lfoPitchDepth;
    std::int32_t lfoVolSpeed;
    std::int32_t lfoVolDepth;
    std::uint16_t adsrAttack;       // guess
    std::uint16_t adsrDecay;        // guess
    std::uint16_t adsrSustainRate;  // guess
    std::uint16_t adsrRelease;      // guess
    std::int8_t nrpnMsb;            // guess
    std::int8_t nrpnLsb;            // guess
    std::int8_t dataEntryMsb;       // guess
    std::int8_t unused_67;          // only zeroed
    std::uint32_t progChunk;   // guess
    std::uint32_t splitChunk;  // guess
};
static_assert(offsetof(Sg2ModMidiCh, modId) == 0x0);
static_assert(offsetof(Sg2ModMidiCh, bankSelect) == 0x4);
static_assert(offsetof(Sg2ModMidiCh, program) == 0x8);
static_assert(offsetof(Sg2ModMidiCh, pan) == 0xC);
static_assert(offsetof(Sg2ModMidiCh, mute) == 0x10);
static_assert(offsetof(Sg2ModMidiCh, volume) == 0x14);
static_assert(offsetof(Sg2ModMidiCh, velocity) == 0x18);
static_assert(offsetof(Sg2ModMidiCh, note) == 0x1C);
static_assert(offsetof(Sg2ModMidiCh, expression) == 0x20);
static_assert(offsetof(Sg2ModMidiCh, reverbDepth) == 0x24);
static_assert(offsetof(Sg2ModMidiCh, isDrum) == 0x28);
static_assert(offsetof(Sg2ModMidiCh, applyNoteShift) == 0x2C);
static_assert(offsetof(Sg2ModMidiCh, damper) == 0x30);
static_assert(offsetof(Sg2ModMidiCh, bendValue) == 0x34);
static_assert(offsetof(Sg2ModMidiCh, portamento) == 0x38);
static_assert(offsetof(Sg2ModMidiCh, portamentoTime) == 0x3C);
static_assert(offsetof(Sg2ModMidiCh, seProgram) == 0x40);
static_assert(offsetof(Sg2ModMidiCh, volPhaseL) == 0x44);
static_assert(offsetof(Sg2ModMidiCh, volPhaseR) == 0x46);
static_assert(offsetof(Sg2ModMidiCh, directPitch) == 0x48);
static_assert(offsetof(Sg2ModMidiCh, lfoPitchSpeed) == 0x4C);
static_assert(offsetof(Sg2ModMidiCh, lfoPitchDepth) == 0x50);
static_assert(offsetof(Sg2ModMidiCh, lfoVolSpeed) == 0x54);
static_assert(offsetof(Sg2ModMidiCh, lfoVolDepth) == 0x58);
static_assert(offsetof(Sg2ModMidiCh, adsrAttack) == 0x5C);
static_assert(offsetof(Sg2ModMidiCh, adsrDecay) == 0x5E);
static_assert(offsetof(Sg2ModMidiCh, adsrSustainRate) == 0x60);
static_assert(offsetof(Sg2ModMidiCh, adsrRelease) == 0x62);
static_assert(offsetof(Sg2ModMidiCh, nrpnMsb) == 0x64);
static_assert(offsetof(Sg2ModMidiCh, nrpnLsb) == 0x65);
static_assert(offsetof(Sg2ModMidiCh, dataEntryMsb) == 0x66);
static_assert(offsetof(Sg2ModMidiCh, unused_67) == 0x67);
static_assert(offsetof(Sg2ModMidiCh, progChunk) == 0x68);
static_assert(offsetof(Sg2ModMidiCh, splitChunk) == 0x6C);
static_assert(sizeof(Sg2ModMidiCh) == 0x70);

enum Sg2ModMode : std::int32_t {
    kBgmPlayModule = 1,
    kSePlayModule = 2,
    kAdpcmStreamModule = 3,
};

// Sg2ModSetParam / Sg2ModGetParam param codes, named from what each Sg2ModSetParam arm sets.
enum Sg2ModParam : std::int32_t {
    kSg2ModParamMasterVol = 0x1,  // both sides from value1
    kSg2ModParamSeMasterVol = 0x2,
    kSg2ModParamMasterPan = 0x4,
    kSg2ModParamNoteShift = 0x8,
    kSg2ModParamSoundMute = 0x10,
    kSg2ModParamSoundOff = 0x20,
    kSg2ModParamKeyOff = 0x40,
    kSg2ModParamSoundPause = 0x80,
    kSg2ModParamVolFade = 0x100,
    kSg2ModParamMasterTune = 0x200,
    kSg2ModParamVolPhase = 0x400,
    kSg2ModParamCore = 0x800,
    kSg2ModParamReverb = 0x1000,
    kSg2ModParamChVol = 0x2000,
    kSg2ModParamChPan = 0x4000,
    kSg2ModParamChMute = 0x8000,
    kSg2ModParamMasterVolLR = 0x10000,
};

// The SG2's own SysEx commands (F0 00 <cmd> ...), named from what each sg2ModEvSysEx arm does.
enum Sg2ModSysExCmd : std::int32_t {
    kSg2SysExMasterVol = 0x71,
    kSg2SysExVolFade = 0x72,
    kSg2SysExMasterPan = 0x73,
    kSg2SysExNoteShift = 0x74,
    kSg2SysExMasterTune = 0x76,
    kSg2SysExCore = 0x78,
    kSg2SysExSoundOff = 0x7C,
    kSg2SysExKeyOff = 0x7D,
    kSg2SysExTimeParam = 0x7E,  // pan / volume / pitch glide
    kSg2SysExLfoPitch = 0x7F,   // LFO pitch depth / speed
};

// MIDI control change numbers sg2ModEvControlChange handles. Standard MIDI names where the
// sg2ModCcNN handler does the standard thing; otherwise named from what the handler sets.
enum Sg2MidiController : std::int32_t {
    kSg2CcBankSelect = 0,
    kSg2CcLfoPitchDepth = 1,  // MIDI modulation
    kSg2CcLfoPitchSpeed = 2,
    kSg2CcLfoVolDepth = 3,
    kSg2CcLfoVolSpeed = 4,
    kSg2CcPortamentoTime = 5,
    kSg2CcDataEntryMsb = 6,
    kSg2CcVolume = 7,
    kSg2CcPan = 10,
    kSg2CcExpression = 11,
    kSg2CcBankSelectLsb = 32,
    kSg2CcDataEntryLsb = 38,
    kSg2CcDamper = 64,
    kSg2CcPortamento = 65,
    kSg2CcAdsrSustainRate = 70,
    kSg2CcAdsrDecay = 71,
    kSg2CcAdsrRelease = 72,
    kSg2CcAdsrAttack = 73,
    kSg2CcPortamentoControl = 84,
    kSg2CcReverbDepth = 91,
    kSg2CcVolPhase = 92,
    kSg2CcChorusDepth = 93,
    kSg2CcNrpnLsb = 98,
    kSg2CcNrpnMsb = 99,
    kSg2CcAllSoundOff = 120,
    kSg2CcAllNotesOff = 123,
};

// sg2ModCc06: the NRPN LSB under NRPN MSB 0 / 1 (the SPU2 core) picks the effect setting Data
// Entry writes, named from the Sg2DspEffect* call each arm makes.
enum Sg2NrpnEffectParam : std::int32_t {
    kSg2NrpnEffectType = 0,
    kSg2NrpnEffectDepth = 1,
    kSg2NrpnEffectDelay = 2,
    kSg2NrpnEffectFeedBack = 3,
    kSg2NrpnEffectChange = 127,
};

// A MIDI status byte's upper nibble (status >> 4), standard MIDI names.
enum MidiStatusKind : std::int32_t {
    kMidiNoteOff = 0x8,
    kMidiNoteOn = 0x9,
    kMidiPolyKeyPressure = 0xA,
    kMidiControlChange = 0xB,
    kMidiProgramChange = 0xC,
    kMidiChannelPressure = 0xD,
    kMidiPitchBend = 0xE,
    kMidiSystem = 0xF,
};

// Sg2ModInit memsets 32 records of 2480 bytes; the field names come from debug_mod_config's strings.
struct Sg2Mod {
    std::int32_t vab;
    std::int32_t slotClass;
    std::int32_t vabType;       // guess
    std::int32_t vabBdAddr;     // guess
    std::int32_t closePending;  // guess
    std::int32_t mode;
    std::int32_t core;         // guess
    std::int32_t fadeTargetL;  // guess
    std::int32_t fadeTargetR;  // guess
    std::int32_t fadeStepL;    // guess
    std::int32_t fadeStepR;    // guess
    std::int32_t fadeActive;   // guess
    std::int32_t muteMode;     // guess
    std::int32_t masVolL;
    std::int32_t masVolR;
    std::int32_t masPan;
    std::int32_t noteShift;
    std::int32_t masTune;
    std::uint8_t pad48[0x4];
    std::int32_t velCount;  // guess
    std::uint32_t velocityTable;
    std::int32_t lfoWaveTable;
    std::int32_t lfoTblBase;  // guess
    std::uint32_t lfoTbl;     // guess
    std::int32_t unused_60;   // only zeroed
    std::uint8_t midiBuf[0x200];
    std::int32_t midiBufWr;
    std::int32_t midiBufRd;
    std::uint8_t eventBuf[0x40];  // guess
    std::int32_t eventLen;        // guess
    Sg2ModMidiCh midiCh[16];
};
static_assert(offsetof(Sg2Mod, vab) == 0x0);
static_assert(offsetof(Sg2Mod, slotClass) == 0x4);
static_assert(offsetof(Sg2Mod, vabType) == 0x8);
static_assert(offsetof(Sg2Mod, vabBdAddr) == 0xC);
static_assert(offsetof(Sg2Mod, closePending) == 0x10);
static_assert(offsetof(Sg2Mod, mode) == 0x14);
static_assert(offsetof(Sg2Mod, core) == 0x18);
static_assert(offsetof(Sg2Mod, fadeTargetL) == 0x1C);
static_assert(offsetof(Sg2Mod, fadeTargetR) == 0x20);
static_assert(offsetof(Sg2Mod, fadeStepL) == 0x24);
static_assert(offsetof(Sg2Mod, fadeStepR) == 0x28);
static_assert(offsetof(Sg2Mod, fadeActive) == 0x2C);
static_assert(offsetof(Sg2Mod, muteMode) == 0x30);
static_assert(offsetof(Sg2Mod, masVolL) == 0x34);
static_assert(offsetof(Sg2Mod, masVolR) == 0x38);
static_assert(offsetof(Sg2Mod, masPan) == 0x3C);
static_assert(offsetof(Sg2Mod, noteShift) == 0x40);
static_assert(offsetof(Sg2Mod, masTune) == 0x44);
static_assert(offsetof(Sg2Mod, pad48) == 0x48);
static_assert(offsetof(Sg2Mod, velCount) == 0x4C);
static_assert(offsetof(Sg2Mod, velocityTable) == 0x50);
static_assert(offsetof(Sg2Mod, lfoWaveTable) == 0x54);
static_assert(offsetof(Sg2Mod, lfoTblBase) == 0x58);
static_assert(offsetof(Sg2Mod, lfoTbl) == 0x5C);
static_assert(offsetof(Sg2Mod, unused_60) == 0x60);
static_assert(offsetof(Sg2Mod, midiBuf) == 0x64);
static_assert(offsetof(Sg2Mod, midiBufWr) == 0x264);
static_assert(offsetof(Sg2Mod, midiBufRd) == 0x268);
static_assert(offsetof(Sg2Mod, eventBuf) == 0x26C);
static_assert(offsetof(Sg2Mod, eventLen) == 0x2AC);
static_assert(offsetof(Sg2Mod, midiCh) == 0x2B0);
static_assert(sizeof(Sg2Mod) == 0x9B0);

}  // namespace kernel

inline ::kernel::Sg2Mod* sg2ModRecBase() {
    return ::kernel::ps2mem::ps2ptr<::kernel::Sg2Mod>(cell::kernel::sg2ModRecBase);
}
