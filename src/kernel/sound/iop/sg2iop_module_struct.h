#pragma once

#include "../spu2_backend.h"  // sceSdEffectAttr
#include <cstddef>
#include <cstdint>

namespace kernel {
namespace sg2iopm1 {

struct StreamVoice {        // .bss 0x7218 + slot * 36
    std::int32_t state;     // +0x00: 0 off, 2 keyed on
    std::int32_t nch;       // +0x04
    std::int32_t spuStart;  // +0x08
    std::int32_t spuSize;   // +0x0C: both halves
    std::int32_t ringBase;  // +0x10: IOP address
    std::int32_t ringSize;  // +0x14
    std::int32_t offset;    // +0x18: IOP ring read offset
    std::int32_t half;      // +0x1C: StreamHalf
    std::int32_t prevHalf;  // +0x20
};
static_assert(sizeof(StreamVoice) == 36, "StreamVoice");

// StreamVoice::half and a refill event's w2: the SPU buffer half the voice's NAX is in (0 none
// yet); the refill fills the other half.
enum StreamHalf : std::int32_t {
    kStreamHalfFirst = 1,
    kStreamHalfSecond = 2,
};

// sg2iopCmdSetCoreAttr's p1: the libsd core attribute its arm sets (EE Sg2RemoteSend(5, ...)).
enum CoreAttrCmd : std::int32_t {
    kCoreAttrNoiseClock = 0,
    kCoreAttrSpdifMode = 1,
};

// sg2iopCmdChipInit's p1, passed on as sceSdInit's flag: Sg2ChipInit sends cold, Sg2ChipInitHot hot.
enum ChipInitMode : std::int32_t {
    kChipInitCold = 0,
    kChipInitHot = 1,
};

// Module::word7080 (voice transfer) and word4C30 (stream refill transfer): a command or the
// refill sets queued, sg2iopTransThread done; sg2iopTick / sg2iopStreamPumpEvent clear it.
enum TransState : std::int32_t {
    kTransIdle = 0,
    kTransQueued = 1,
    kTransDone = 2,
};

// A transfer job's type word (.bss 0x6C78), named from the poster and the sg2iopTransThread arm.
enum TransJobType : std::int32_t {
    kTransJobVoiceWrite = 1,
    kTransJobVoiceRead = 2,
    kTransJobApplyEffect = 4,
    kTransJobStreamRefill = 8,
};

// A stream event's type word (.bss 0x78D8), named from the sg2iopStreamPumpEvent arm it runs.
enum StreamEventType : std::int32_t {
    kStreamEvRefill = 1,
    kStreamEvKeyOn = 2,
    kStreamEvKeyOff = 3,
};

struct PcmState {           // .bss 0xC8E8
    std::int32_t flags;     // bit 0: the first block is still to come
    std::int32_t ringBase;  // IOP address
    std::int32_t ringSize;
    std::int32_t offset;
    std::uint16_t avolL;
    std::uint16_t avolR;
};
static_assert(sizeof(PcmState) == 20, "PcmState");

static_assert(sizeof(sceSdEffectAttr) == 20, "sceSdEffectAttr");

struct Module {
    std::uint8_t byte00[0x4680];
    // .rodata
    std::int32_t word4680;  // 0x4680 = 1
    std::int32_t word4684;  // 0x4684 = 0
    std::int32_t rodataPad0[2];
    char byte4690[16];            // 0x4690 "sg2iop_driver"
    std::uint16_t half46A0[608];  // 0x46A0: 1/16-semitone steps, 0x1000 at index 208
    std::uint32_t word4B60[9];    // 0x4B60: sg2iopTransThread's case labels
    std::uint32_t rodataPad1[3];
    // .data
    std::uint32_t word4B90;  // 0x4B90 ModuleInfo
    std::uint32_t word4B94;
    std::int32_t word4B98;  // 0x4B98
    std::int32_t dataPad0;
    std::uint32_t word4BA0[36];  // 0x4BA0
    std::int32_t word4C30;       // 0x4C30: TransState of the stream refill
    std::int32_t dataPad1[3];
    // .bss
    std::uint32_t word4C40;  // 0x4C40: IOP address of the record being dispatched
    std::int32_t bssPad0;
    sceSdEffectAttr record4C48[2];  // 0x4C48
    std::int32_t word4C70[512][4];  // 0x4C70
    std::int32_t word6C70;          // 0x6C70
    std::int32_t word6C74;
    std::int32_t word6C78[64][4];  // 0x6C78
    std::int32_t word7078;         // 0x7078
    std::int32_t word707C;
    std::int32_t word7080;          // 0x7080: TransState of the voice transfer
    std::int32_t word7084;          // 0x7084
    std::int32_t word7088[100];     // 0x7088 -> EE 0x400D7CC0
    StreamVoice record7218[48];     // 0x7218
    std::int32_t word78D8[128][8];  // 0x78D8
    std::int32_t word88D8;          // 0x88D8
    std::int32_t word88DC;
    std::int32_t word88E0;  // 0x88E0: slot | 0x10000
    std::int32_t bssPad1;
    std::uint8_t byte88E8[0x4000];  // 0x88E8
    PcmState recordC8E8;            // 0xC8E8
    std::int32_t bssPad2;
    std::uint8_t byteC900[0x800];   // 0xC900: two 1 KB halves
    std::uint8_t byteD100[0x2000];  // 0xD100
};
static_assert(offsetof(Module, word4680) == 0x4680 && offsetof(Module, half46A0) == 0x46A0 &&
                  offsetof(Module, word4B60) == 0x4B60 && offsetof(Module, word4B90) == 0x4B90 &&
                  offsetof(Module, word4B98) == 0x4B98 && offsetof(Module, word4BA0) == 0x4BA0 &&
                  offsetof(Module, word4C30) == 0x4C30 && offsetof(Module, word4C40) == 0x4C40 &&
                  offsetof(Module, record4C48) == 0x4C48 && offsetof(Module, word4C70) == 0x4C70 &&
                  offsetof(Module, word6C70) == 0x6C70 && offsetof(Module, word6C78) == 0x6C78 &&
                  offsetof(Module, word7078) == 0x7078 && offsetof(Module, word7080) == 0x7080 &&
                  offsetof(Module, word7088) == 0x7088 && offsetof(Module, record7218) == 0x7218 &&
                  offsetof(Module, word78D8) == 0x78D8 && offsetof(Module, word88D8) == 0x88D8 &&
                  offsetof(Module, word88E0) == 0x88E0 && offsetof(Module, byte88E8) == 0x88E8 &&
                  offsetof(Module, recordC8E8) == 0xC8E8 && offsetof(Module, byteC900) == 0xC900 &&
                  offsetof(Module, byteD100) == 0xD100 && sizeof(Module) == 0xF100,
              "SG2IOPM1 image layout");
static_assert(offsetof(Module, byte00) == 0x0000);
static_assert(offsetof(Module, word4684) == 0x4684);
static_assert(offsetof(Module, byte4690) == 0x4690);
static_assert(offsetof(Module, word4B94) == 0x4B94);
static_assert(offsetof(Module, word6C74) == 0x6C74);
static_assert(offsetof(Module, word707C) == 0x707C);
static_assert(offsetof(Module, word7084) == 0x7084);
static_assert(offsetof(Module, word88DC) == 0x88DC);

}  // namespace sg2iopm1
}  // namespace kernel
