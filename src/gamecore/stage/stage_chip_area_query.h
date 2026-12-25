#pragma once
#include "seamless_stage_decls.h"
#include "seamless_stage_env_struct.h"

namespace gamecore {

// Exact port of getStageAreaID (PREVIEW GAMECORE 0x40120AD0)
// UPGRADED: mods -- getStageAreaID is hookable
inline void getStageAreaID(const float* pos, int* outAreaX, int* outAreaZ) {
    AOM_MOD_HOOK(getStageAreaID, pos, outAreaX, outAreaZ);
    if (stageAreaCellsX == 0) {
        // Original: trap(7) — division by zero
        *outAreaX = -1;
        *outAreaZ = -1;
        return;
    }
    if (stageAreaCellsZ == 0) {
        *outAreaX = -1;
        *outAreaZ = -1;
        return;
    }
    int areaX = static_cast<int>(::vu0::ps2_div((-pos[0] - stageOriginWorldX), stageChipSizeX)) / stageAreaCellsX;
    int areaZ = stageAreaCountZ -
                static_cast<int>(::vu0::ps2_div((-pos[2] - stageOriginWorldZ), stageChipSizeZ)) / stageAreaCellsZ - 1;

    if (areaX < 0 || stageAreaCountX - 1 < areaX) {
        *outAreaX = -1;
    } else {
        *outAreaX = areaX;
    }

    if (areaZ >= 0 && areaZ <= stageAreaCountZ - 1) {
        *outAreaZ = areaZ;
    } else {
        *outAreaZ = -1;
    }
}

// Exact port of getStageAreaName (PREVIEW GAMECORE 0x40120BB0)
// UPGRADED: mods -- getStageAreaName is hookable
inline void getStageAreaName(char* outName, float* pos) {
    AOM_MOD_HOOK(getStageAreaName, outName, pos);
    if (stageAreaCellsX == 0) {
        return;  // trap(7) divide-by-zero guard
    }
    int cellX = static_cast<int>(::vu0::ps2_div((-pos[0] - stageOriginWorldX), stageChipSizeX));
    int areaX = cellX / stageAreaCellsX;
    int cellZ = static_cast<int>(::vu0::ps2_div((-pos[2] - stageOriginWorldZ), stageChipSizeZ));
    int areaZ = (stageAreaCountZ - cellZ / stageAreaCellsZ) - 1;
    if (areaX < 0 || areaX >= stageAreaCountX) {
        outName[0] = static_cast<char>(areaX) + '?';
    } else {
        outName[0] = static_cast<char>(areaX) + 'A';
    }
    if (areaZ < 0) {
        outName[1] = static_cast<char>(areaZ) + '?';
    } else if (areaZ >= stageAreaCountZ) {
        outName[1] = static_cast<char>(areaZ) + '?';
    } else {
        outName[1] = static_cast<char>(areaZ) + '0';
    }
    outName[2] = '\0';
}

// Exact port of getStageAreaNameUV (PREVIEW GAMECORE 0x40120CA0)
// UPGRADED: mods -- getStageAreaNameUV is hookable
inline void getStageAreaNameUV(char* outName, int chipX, int chipZ) {
    AOM_MOD_HOOK(getStageAreaNameUV, outName, chipX, chipZ);
    if (stageAreaCellsX == 0) {
        return;  // trap(7) divide-by-zero guard
    }
    int areaX = chipX / stageAreaCellsX;
    int areaZ1 = stageAreaCountZ - chipZ / stageAreaCellsZ;  // areaZ + 1
    int areaZ = areaZ1 - 1;
    if (areaX < 0 || areaX >= stageAreaCountX) {
        outName[0] = static_cast<char>(areaX) + '?';
    } else {
        outName[0] = static_cast<char>(areaX) + 'A';
    }
    char areaZByte = static_cast<char>(areaZ1);
    char zChar = areaZByte + '>';
    if (areaZ >= 0) {
        if (areaZ >= stageAreaCountZ) {
            zChar = areaZByte + '>';
        } else {
            zChar = areaZByte + '/';
        }
    }
    outName[1] = zChar;
    outName[2] = '\0';
}

// Exact port of getStageChipIDReal (PREVIEW GAMECORE 0x40120E18)
// UPGRADED: mods -- getStageChipIDReal is hookable
inline void getStageChipIDReal(float* pos, int* outChipX, int* outChipZ) {
    AOM_MOD_HOOK(getStageChipIDReal, pos, outChipX, outChipZ);
    *outChipX = static_cast<int>(::vu0::ps2_div((-pos[0] - stageOriginWorldX), stageChipSizeX));
    *outChipZ = static_cast<int>(::vu0::ps2_div((-pos[2] - stageOriginWorldZ), stageChipSizeZ));
}

// Exact port of getStageChipIDWithOffset (PREVIEW GAMECORE 0x40120E78)
// UPGRADED: mods -- getStageChipIDWithOffset is hookable
inline void getStageChipIDWithOffset(float* pos, int* outChipX, int* outChipZ, float* outFracX, float* outFracZ) {
    AOM_MOD_HOOK(getStageChipIDWithOffset, pos, outChipX, outChipZ, outFracX, outFracZ);
    float chipZf = ::vu0::ps2_div((-pos[2] - stageOriginWorldZ), stageChipSizeZ);
    float chipXf = ::vu0::ps2_div((-pos[0] - stageOriginWorldX), stageChipSizeX);
    *outChipX = static_cast<int>(chipXf);
    *outChipZ = static_cast<int>(chipZf);
    *outFracX = chipXf - static_cast<float>(*outChipX);
    *outFracZ = chipZf - static_cast<float>(*outChipZ);
}

// Exact port of getStageNormalizePosition (PREVIEW GAMECORE 0x40120EF8)
// UPGRADED: mods -- getStageNormalizePosition is hookable
inline void getStageNormalizePosition(float* pos, float* outX, float* outZ) {
    AOM_MOD_HOOK(getStageNormalizePosition, pos, outX, outZ);
    *outX = ::vu0::ps2_div((-pos[0] - stageOriginWorldX), stageChipSizeX);
    *outZ = ::vu0::ps2_div((-pos[2] - stageOriginWorldZ), stageChipSizeZ);
}

// Exact port of getStageLayout (PREVIEW GAMECORE 0x40121078)
// UPGRADED: mods -- getStageLayout is hookable
inline uint32_t getStageLayout(int chipX, int chipZ, int slotIndex) {
    AOM_MOD_HOOK(getStageLayout, chipX, chipZ, slotIndex);
    // Calculate grid index, checking bounds
    int chipIndex;
    if (chipX < 0) {
        chipIndex = -1;
    } else if (chipX < stageChipCountX) {
        if (chipZ < 0) {
            chipIndex = -1;
        } else {
            chipIndex = chipZ * stageChipCountX + chipX;
            if (stageChipCountZ <= chipZ) {
                chipIndex = -1;
            }
        }
    } else {
        chipIndex = -1;
    }

    // Check if entry exists
    uint32_t stageObj = 0;
    int32_t* entry_ptr = ::kernel::ps2mem::ps2ptr<int32_t>(
        static_cast<std::uint32_t>(chipIndex * 0x18 + stageChipTable + slotIndex * 4));

    if (*entry_ptr != 0) {
        // Recalculate index (code duplication from original)
        if (chipX >= 0) {
            if (chipX < stageChipCountX) {
                if (chipZ >= 0 && chipZ < stageChipCountZ) {
                    chipIndex = chipZ * stageChipCountX + chipX;
                } else {
                    chipIndex = -1;
                }
            } else {
                chipIndex = -1;
            }
        } else {
            chipIndex = -1;
        }

        // Load value from layout entry
        int32_t* final_entry = ::kernel::ps2mem::ps2ptr<int32_t>(
            static_cast<std::uint32_t>(chipIndex * 0x18 + stageChipTable + slotIndex * 4));
        stageObj = static_cast<uint32_t>(
            ::kernel::ps2mem::ps2ptr<const SeamlessStageObjEntry>(static_cast<std::uint32_t>(*final_entry))->objHandle);
    }
    return stageObj;
}

// Exact port of getStageStat (PREVIEW GAMECORE 0x40121148)
// UPGRADED: mods -- getStageStat is hookable
inline uint32_t getStageStat(int chipX, int chipZ, int slotIndex) {
    AOM_MOD_HOOK(getStageStat, chipX, chipZ, slotIndex);
    int index = -1;

    if (chipX >= 0 && chipX < stageChipCountX && chipZ >= 0 && chipZ < stageChipCountZ) {
        index = chipZ * stageChipCountX + chipX;
    }

    if (index != -1) {
        // Entry is 0x18 bytes, value at offset 8 + slotIndex * 4
        // 0x40121198 `lw v1,-26640(a0)` = 0x402097F0 = stageChipTable (was spelled iRam40100000)
        uint32_t* entry = reinterpret_cast<uint32_t*>(
            &::kernel::ps2mem::ps2ptr<SeamlessStageChip>(static_cast<std::uint32_t>(stageChipTable + index * 0x18))
                 ->objState[slotIndex]);
        return *entry & ::gamecore::kStageChipStatMask;
    }
    return 7;
}

// Exact port of forceLoadSeamlessStage (PREVIEW GAMECORE 0x40121298), 3 instructions:
// UPGRADED: mods -- forceLoadSeamlessStage is hookable
inline void forceLoadSeamlessStage() {
    AOM_MOD_HOOK(forceLoadSeamlessStage);
    seamlessReloadRequest() = 1;  // 0x401212A4
}

// Exact port of DeleteSeamlessStageLoad (PREVIEW GAMECORE 0x401212D8)
// UPGRADED: mods -- DeleteSeamlessStageLoad is hookable
inline void DeleteSeamlessStageLoad() {
    AOM_MOD_HOOK(DeleteSeamlessStageLoad);
    SeamlessStageEnv& env = *seamlessStageEnv();  // 0x401212E4 -> 0x402097E8
    if (env.stageChipParam != 0) {
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(env.stageChipParam));
        env.stageChipParam = 0;
    }
}

// Exact port of ClearStageChipParam (PREVIEW GAMECORE 0x40121580)
// UPGRADED: mods -- ClearStageChipParam is hookable
inline void ClearStageChipParam(int32_t tileIndex, int32_t slotIndex, int32_t attr) {
    AOM_MOD_HOOK(ClearStageChipParam, tileIndex, slotIndex, attr);
    const int32_t rowOfs = tileIndex * 0x18;                        // s0
    const int32_t slotOfs = slotIndex * 4;                          // s1
    const int32_t lowBits = attr & ::gamecore::kStageChipStatMask;  // a1

    int32_t* entry = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(stageChipTable + rowOfs + slotOfs));
    if (entry[0] != 0) {                                                                          // lw v1,0(v0)
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(entry[0])));  // jal 0x40003B38
    }

    entry = ::kernel::ps2mem::ps2ptr<int32_t>(
        static_cast<std::uint32_t>(stageChipTable + rowOfs + slotOfs));  // 0x401215D4 reload
    entry[0] = 0;                                                        // sw zero,0(v0)

    entry = ::kernel::ps2mem::ps2ptr<int32_t>(
        static_cast<std::uint32_t>(stageChipTable + rowOfs + slotOfs));  // 0x401215F0 reload
    entry[2] = (entry[2] & ~::gamecore::kStageChipStatMask) | lowBits;   // and/or/sw 8(a0)

    entry = ::kernel::ps2mem::ps2ptr<int32_t>(
        static_cast<std::uint32_t>(stageChipTable + rowOfs + slotOfs));  // 0x40121610 reload
    entry[2] = entry[2] & ::gamecore::kStageChipStatMask;                // andi/sw 8(v1)
}

// Exact port of GetStageChipNum (PREVIEW GAMECORE 0x40121318)
// UPGRADED: mods -- GetStageChipNum is hookable
inline int32_t GetStageChipNum() {
    AOM_MOD_HOOK(GetStageChipNum);
    int32_t result = 0;
    if (stageChipTable != 0) {
        result = stageChipNum;
    }
    return result;
}

// Exact port of getStageIDWithOffset (PREVIEW GAMECORE 0x401214B0)
// UPGRADED: mods -- getStageIDWithOffset is hookable
void getStageIDWithOffset(float* pos, int* outAreaX, int* outAreaZ, float* outFracX, float* outFracZ) {
    AOM_MOD_HOOK(getStageIDWithOffset, pos, outAreaX, outAreaZ, outFracX, outFracZ);
    float areaXf =
        ::vu0::ps2_div((-pos[0] - stageOriginWorldX), (stageChipSizeX * static_cast<float>(stageAreaCellsX)));
    float areaZf = ::vu0::ps2_div((pos[2] - stageOriginWorldZ), (stageChipSizeZ * static_cast<float>(stageAreaCellsZ)));
    *outAreaX = static_cast<int>(areaXf);
    *outAreaZ = static_cast<int>(areaZf);
    *outFracX = areaXf - static_cast<float>(*outAreaX);
    *outFracZ = areaZf - static_cast<float>(*outAreaZ);
}

// Exact port of getStageStatByChipNo (PREVIEW GAMECORE 0x40121540)
// UPGRADED: mods -- getStageStatByChipNo is hookable
inline uint32_t getStageStatByChipNo(int32_t chipNo, int slotIndex) {
    AOM_MOD_HOOK(getStageStatByChipNo, chipNo, slotIndex);
    if (chipNo != -1) {
        // 0x4012155c `lw v1,-26640(v0)` = 0x402097F0 = stageChipTable (was spelled iRam40100000)
        uint32_t* entry = reinterpret_cast<uint32_t*>(
            &::kernel::ps2mem::ps2ptr<SeamlessStageChip>(static_cast<std::uint32_t>(stageChipTable + chipNo * 0x18))
                 ->objState[slotIndex]);
        return *entry & ::gamecore::kStageChipStatMask;
    }
    return 7;
}

// Exact port of getStageChipIDFloat (PREVIEW GAMECORE 0x40121640)
// UPGRADED: mods -- getStageChipIDFloat is hookable
inline void getStageChipIDFloat(float* pos, float* outChipX, float* outChipZ) {
    AOM_MOD_HOOK(getStageChipIDFloat, pos, outChipX, outChipZ);
    *outChipX = ::vu0::ps2_div((-pos[0] - stageOriginWorldX), stageChipSizeX);
    *outChipZ = ::vu0::ps2_div((-pos[2] - stageOriginWorldZ), stageChipSizeZ);
}
}  // namespace gamecore
