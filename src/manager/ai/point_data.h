#pragma once

#include <cstdint>
#include "path_data_struct.h"
#include "../../gamecore/path/user_path_work_struct.h"

// iosFree canonical: extern "C" int32_t version (camera_context.h / clip_finder.h)

namespace manager {

void changeVolume(int32_t channel);
bool EE_MixBufClear();
void pcm_tickprocsub();

// Exact port of audioDecCreate (PREVIEW MANAGER 0x402e4010):
// UPGRADED: mods -- audioDecCreate is hookable
inline int32_t audioDecCreate(int32_t* dec, int32_t param2, int32_t param3, int32_t param4, int32_t param5) {
    AOM_MOD_HOOK(audioDecCreate, dec, param2, param3, param4, param5);
    dec[6] = param5;
    dec[5] = param4;
    dec[1] = param2;
    dec[3] = param3;
    dec[0] = 0;
    dec[2] = 0;
    dec[4] = 0;
    dec[7] = 0;                              // 4013404c, the jal delay slot
    dec[8] = ::kernel::iosCreateSema(1, 1);  // sw v0,32(s0)
    ::kernel::setPcmTickProcFunc(reinterpret_cast<void*>(static_cast<uintptr_t>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::pcm_tickprocsub))));
    return 1;  // addiu v0,zero,1 40134060
}

// Exact port of audioDecIsPreset (PREVIEW MANAGER 0x402e4078):
// UPGRADED: mods -- audioDecIsPreset is hookable
inline int32_t audioDecIsPreset(int32_t dec) {
    AOM_MOD_HOOK(audioDecIsPreset, dec);
    // 4013407c/84/88/8c: lui 0x0003 + ori 0xffff builds 0x3FFFF, then slt against lw 16(a0).
    if (*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(dec + 0x10)) > 0x3FFFF) {
        ::kernel::Sg2ExPcmOutputCtrl(5);  // jal 40134098, a0 = 5 @40134094
        changeVolume(0x7F);               // jal 401340a0 -> 0x402E4110
        return 1;                         // addiu v0,zero,1 401340ac
    }
    return 0;  // daddu v0,zero,zero 401340b0
}

// Exact port of audioDecReset (RETAIL MANAGER 0x402F11A8):
// UPGRADED: mods -- audioDecReset is hookable
//   Resets audio decoder state: stops the PCM tick callback, mutes channel 0, clears the audio mix
//   buffer, zeroes fields at decoderState[0,2,4,7], then tail-calls iosDeleteSema on decoderState[8].
inline void audioDecReset(int32_t* decoderState) {
    AOM_MOD_HOOK(audioDecReset, decoderState);
    ::kernel::setPcmTickProcFunc(nullptr);  // 401340d0 jal setPcmTickProcFunc, a0 = 0
    changeVolume(0);                        // 401340d8 jal 0x402E4110, a0 = 0
    EE_MixBufClear();
    decoderState[0] = 0;
    decoderState[2] = 0;
    decoderState[4] = 0;
    decoderState[7] = 0;
    ::kernel::iosDeleteSema(decoderState[8]);
}

// Exact port of loadPathData (PREVIEW MANAGER 0x402E3BD0):
// UPGRADED: mods -- loadPathData is hookable
inline void* loadPathData(void* source, int32_t unusedSubBuf, int32_t size) {
    AOM_MOD_HOOK(loadPathData, source, unusedSubBuf, size);
    void* buffer = ::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(size), 0x10);
    sheetFileRead(reinterpret_cast<uint32_t*>(source), static_cast<uint64_t>(reinterpret_cast<uintptr_t>(buffer)),
                  size);
    return buffer;  // 40133c14 daddu v0,s0,zero
}

// Exact port of getPointDataHeader (PREVIEW MANAGER 0x402E3C50):
// UPGRADED: mods -- getPointDataHeader is hookable
inline uint8_t* getPointDataHeader(PathData* base) {
    AOM_MOD_HOOK(getPointDataHeader, base);
    int32_t offset = base->pointDataHeader;
    return (offset != 0) ? (reinterpret_cast<uint8_t*>(base) + offset) : nullptr;
}

// Exact port of getLineDataHeader (PREVIEW MANAGER 0x402E3C68):
// UPGRADED: mods -- getLineDataHeader is hookable
inline uint8_t* getLineDataHeader(PathData* base) {
    AOM_MOD_HOOK(getLineDataHeader, base);
    int32_t offset = base->lineDataHeader;
    return (offset != 0) ? (reinterpret_cast<uint8_t*>(base) + offset) : nullptr;
}

// Exact port of getPointData (PREVIEW MANAGER 0x402E3C80):
// UPGRADED: mods -- getPointData is hookable
inline uint8_t* getPointData(uint8_t* array, int32_t index) {
    AOM_MOD_HOOK(getPointData, array, index);
    if (!array || index < 0)
        return nullptr;
    int32_t count = *reinterpret_cast<int32_t*>(array);
    if (index >= count)
        return nullptr;
    int32_t offset = ((index * 2) + index) * 16;  // index * 3 * 16
    return array + 0x10 + offset;
}

// Exact port of getConnectLineArray (PREVIEW MANAGER 0x402E3CC0):
uint8_t* getConnectLineArray(
    uint8_t* base,
    int32_t index);  // re-emit collapsed -> canonical in src/manager/ai/line_data_header.h (disasm-RE PICK_FAITHFUL)

// Exact port of getLineData (PREVIEW MANAGER 0x402E3D18):
inline uint8_t* getLineData(uint8_t* array, int32_t index) {
    if (!array || index < 0)
        return nullptr;
    int32_t count = *reinterpret_cast<int32_t*>(array);
    if (index >= count)
        return nullptr;
    int32_t offset = ((index * 2) + index) * 16;  // index * 3 * 16
    return array + 0x10 + offset;
}

// Exact port of getSubDataHeader (PREVIEW MANAGER 0x402E3D88):
// UPGRADED: mods -- getSubDataHeader is hookable
inline uint8_t* getSubDataHeader(PathData* base) {
    AOM_MOD_HOOK(getSubDataHeader, base);
    int32_t offset = base->subDataHeader;
    return (offset != 0) ? (reinterpret_cast<uint8_t*>(base) + offset) : nullptr;
}

// Exact port of getRootPointData (PREVIEW MANAGER 0x402E3DA0):
// UPGRADED: mods -- getRootPointData is hookable
inline uint8_t* getRootPointData(uint8_t* data, int index) {
    AOM_MOD_HOOK(getRootPointData, data, index);
    if (!data)
        return nullptr;
    if (index < 0)
        return nullptr;
    int count = *reinterpret_cast<int*>(data);
    if (index >= count)
        return nullptr;
    return data + index * 48 + 16;
}

// Exact port of getGoalPointData (PREVIEW MANAGER 0x402E3DE0):
// UPGRADED: mods -- getGoalPointData is hookable
inline uint8_t* getGoalPointData(uint8_t* data, int index) {
    AOM_MOD_HOOK(getGoalPointData, data, index);
    if (!data)
        return nullptr;
    if (index < 0)
        return nullptr;
    int count = *reinterpret_cast<int*>(data);
    if (index >= count)
        return nullptr;
    return data + index * 48 + 16;
}

// Exact port of getSubPointData (PREVIEW MANAGER 0x402e3e20):
// UPGRADED: mods -- getSubPointData is hookable
inline uint8_t* getSubPointData(uint8_t* data, int index) {
    AOM_MOD_HOOK(getSubPointData, data, index);
    if (!data)
        return nullptr;
    if (index < 0)
        return nullptr;
    int count = *reinterpret_cast<int*>(data);
    if (index >= count)
        return nullptr;
    return data + index * 48 + 16;
}

// Exact port of getChildSubPointIdxArray (PREVIEW MANAGER 0x402e3eb8):
// UPGRADED: mods -- getChildSubPointIdxArray is hookable
inline uint8_t* getChildSubPointIdxArray(uint8_t* data, int index) {
    AOM_MOD_HOOK(getChildSubPointIdxArray, data, index);
    uint8_t* entry = getSubPointData(data, index);
    if (!entry)
        return nullptr;
    const ::gamecore::UserPathGoalPointData* const goal = reinterpret_cast<::gamecore::UserPathGoalPointData*>(entry);
    if (goal->childSubPointCount == 0)
        return nullptr;
    return data + goal->childSubPointIdxOffset;
}

// Exact port of getDeadPointData (PREVIEW MANAGER 0x402e3f78):
// UPGRADED: mods -- getDeadPointData is hookable
inline uint8_t* getDeadPointData(uint8_t* data, int index) {
    AOM_MOD_HOOK(getDeadPointData, data, index);
    if (!data)
        return nullptr;
    if (index < 0)
        return nullptr;
    int count = *reinterpret_cast<int*>(data);
    if (index >= count)
        return nullptr;
    return data + index * 48 + 16;
}

// Exact port of getLayoutPointData (PREVIEW MANAGER 0x402E3FD0):
// UPGRADED: mods -- getLayoutPointData is hookable
inline uint8_t* getLayoutPointData(uint8_t* array, int32_t index) {
    AOM_MOD_HOOK(getLayoutPointData, array, index);
    if (!array || index < 0)
        return nullptr;
    int32_t count = *reinterpret_cast<int32_t*>(array);
    if (index >= count)
        return nullptr;
    int32_t offset = ((index * 2) + index) * 16;  // index * 3 * 16
    return array + 0x10 + offset;
}

// Exact port of delPathData (PREVIEW MANAGER 0x402E3C30):
// UPGRADED: mods -- delPathData is hookable
inline void delPathData(int32_t param1, int32_t param2, void* pathData) {
    AOM_MOD_HOOK(delPathData, param1, param2, pathData);
    ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(
        static_cast<std::uint32_t>(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(pathData)))));
}

// Exact port of getRootDataHeader (PREVIEW MANAGER 0x402E3D58):
// UPGRADED: mods -- getRootDataHeader is hookable
inline void* getRootDataHeader(PathData* base) {
    AOM_MOD_HOOK(getRootDataHeader, base);
    uint32_t offset = static_cast<uint32_t>(base->rootDataHeader);
    if (offset == 0)
        return nullptr;
    return reinterpret_cast<uint8_t*>(base) + offset;
}

// Exact port of getInterestDataHeader (PREVIEW MANAGER 0x402E3F10):
// UPGRADED: mods -- getInterestDataHeader is hookable
inline void* getInterestDataHeader(PathData* base) {
    AOM_MOD_HOOK(getInterestDataHeader, base);
    uint32_t offset = static_cast<uint32_t>(base->interestDataHeader);
    if (offset == 0)
        return nullptr;
    return reinterpret_cast<uint8_t*>(base) + offset;
}

// Exact port of changeVolume (PREVIEW MANAGER 0x402E4110):
// UPGRADED: mods -- changeVolume is hookable
inline void changeVolume(int32_t channel) {
    AOM_MOD_HOOK(changeVolume, channel);
    const int32_t scaled = (channel << 7) + channel;  // 40134114 / 4013411c
    ::kernel::Sg2ExPcmOutputSetVol(scaled, scaled);   // 4013412c tail call
}

// Exact port of changeVolumeDirect (PREVIEW MANAGER 0x402E4138):
void changeVolumeDirect(int32_t channel);  // dead/placeholder stub -> decl (real elsewhere)

// Exact port of getGoalDataHeader (PREVIEW MANAGER 0x402e3d70):
// UPGRADED: mods -- getGoalDataHeader is hookable
inline void* getGoalDataHeader(PathData* param) {
    AOM_MOD_HOOK(getGoalDataHeader, param);
    uint8_t* base = reinterpret_cast<uint8_t*>(param);
    int32_t offset = param->goalDataHeader;
    if (offset == 0) {
        return nullptr;
    }
    return base + offset;
}

// Exact port of getChildGoalPointIdxArray (PREVIEW MANAGER 0x402e3e60):
// UPGRADED: mods -- getChildGoalPointIdxArray is hookable
inline void* getChildGoalPointIdxArray(void* param1, int32_t index) {
    AOM_MOD_HOOK(getChildGoalPointIdxArray, param1, index);
    if (param1 == nullptr || index < 0) {
        return nullptr;
    }

    uint8_t* base = reinterpret_cast<uint8_t*>(param1);
    int32_t count = *reinterpret_cast<int32_t*>(base);

    // Bounds check: index must be < count
    if (index >= count) {
        return nullptr;
    }

    // Calculate entry: index * 3 * 16 = index * 48 (0x30)
    // ASM: sll v0,a1,1; addu v0,v0,a1; sll v0,v0,4 → (index*2 + index) << 4 = index*48
    uint8_t* entry = base + (index * 0x30) + 0x10;

    const ::gamecore::UserPathRootPointData* const root = reinterpret_cast<::gamecore::UserPathRootPointData*>(entry);
    if (root->childGoalPointCount == 0) {
        return nullptr;
    }

    return base + root->childGoalPointIdxOffset;
}

// Exact port of getInterestPointData (PREVIEW MANAGER 0x402e3f28):
// UPGRADED: mods -- getInterestPointData is hookable
inline void* getInterestPointData(void* param1, int32_t index) {
    AOM_MOD_HOOK(getInterestPointData, param1, index);
    if (param1 == nullptr || index < 0) {
        return nullptr;
    }

    uint8_t* base = reinterpret_cast<uint8_t*>(param1);
    int32_t count = *reinterpret_cast<int32_t*>(base);

    // Bounds check: index must be < count
    if (index >= count) {
        return nullptr;
    }

    // Calculate entry: index << 5 = index * 32 (0x20)
    return base + (index << 5) + 0x10;
}

// Exact port of getDeadDataHeader (PREVIEW MANAGER 0x402e3f60):
// UPGRADED: mods -- getDeadDataHeader is hookable
inline void* getDeadDataHeader(PathData* param) {
    AOM_MOD_HOOK(getDeadDataHeader, param);
    uint8_t* base = reinterpret_cast<uint8_t*>(param);
    int32_t offset = param->deadDataHeader;
    if (offset == 0) {
        return nullptr;
    }
    return base + offset;
}

// Exact port of getLayoutDataHeader (PREVIEW MANAGER 0x402e3fb8):
inline void* getLayoutDataHeader(PathData* param) {
    uint8_t* base = reinterpret_cast<uint8_t*>(param);
    int32_t offset = param->layoutDataHeader;
    if (offset == 0) {
        return nullptr;
    }
    return base + offset;
}

}  // namespace manager
