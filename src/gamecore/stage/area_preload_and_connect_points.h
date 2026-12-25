#pragma once
#include "stage_camera_decls.h"
#include "../path/path_info_struct.h"
#include "../path/coop_path_backend.h"
#include "../path/user_path_work_struct.h"

namespace gamecore {

// Exact port of SetDefaultStageLoad (PREVIEW GAMECORE 0x401119D8)
// UPGRADED: mods -- SetDefaultStageLoad is hookable
inline void SetDefaultStageLoad(int32_t stageId) {
    AOM_MOD_HOOK(SetDefaultStageLoad, stageId);
    defaultStageLoad() = stageId;
}

// Exact port of YattsukeGetSeamlessAreaCenter (PREVIEW GAMECORE 0x401882A0)
// UPGRADED: mods -- YattsukeGetSeamlessAreaCenter is hookable
inline void YattsukeGetSeamlessAreaCenter(float* out, int32_t areaIndex) {
    AOM_MOD_HOOK(YattsukeGetSeamlessAreaCenter, out, areaIndex);
    int32_t xIdx = areaIndex % 10;
    int32_t zIdx = areaIndex / 10;

    out[0] = static_cast<float>(2700 - xIdx * 600);
    out[1] = 0.0f;
    out[2] = static_cast<float>(zIdx * 600 - 2700);
    out[3] = 1.0f;
}

// getPointData forward-declared in the extern "C" block above (uint32_t* version)

// Exact port of getConnectPointData (RETAIL GAMECORE 0x401FA2A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DB1D0 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- getConnectPointData is hookable
//   Searches for connection point data by node ID and point ID.
//   Returns pointer to connection point data, or 0 if not found.
//   If outPoint != 0, writes the index into *outPoint.
inline int64_t getConnectPointData(int pathWorkAddr, int areaType, int16_t pointIdx, void* outPoint) {
    AOM_MOD_HOOK(getConnectPointData, pathWorkAddr, areaType, pointIdx, outPoint);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkAddr));
    if (areaType == -1) {
        return 0;
    }
    if (pointIdx == -1) {
        return 0;
    }

    // 0x401db218/1c is a NOBITS (sect=11) HI16/LO16 pair, addend 0x20000 + 0x11f8, so the
    // table is symBase 0x4020FA00 + 0x211F8 = 0x40230BF8 -- the same area table
    // the path-area accessors already spell that way.
    ::gamecore::PathInfo* const areaInfo = &::gamecore::coopPathTableOf(pathWork)[pathWork->areaIdx];

    int entryIdx = 0;
    ::gamecore::PathAreaInfo* areaEntry = nullptr;

    // Search for matching areaType in list
    if (areaInfo->entryCount >= 1) {
        areaEntry = areaInfo->rec00;

        while (areaEntry->pathData->areaType != areaType) {
            entryIdx++;
            if (areaInfo->entryCount <= entryIdx) {
                areaEntry = nullptr;
                break;
            }
            ++areaEntry;
        }
    }

    if (areaEntry == nullptr) {
        return 0;
    }

    uint32_t* pointHeader = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(areaEntry->pointDataHeader.addr));
    if (pointHeader == nullptr) {
        return 0;
    }

    uint32_t pointIdxOut = 0;
    if (*pointHeader != 0) {
        do {
            uint8_t* pointData =
                ::manager::getPointData(reinterpret_cast<uint8_t*>(pointHeader), static_cast<int32_t>(pointIdxOut));
            if (reinterpret_cast<const ::gamecore::UserPathPointData*>(pointData)->connectPointIdx == pointIdx) {
                if (outPoint != nullptr) {
                    *reinterpret_cast<uint32_t*>(outPoint) = pointIdxOut;
                }
                return reinterpret_cast<int64_t>(pointData);
            }
            pointHeader = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(areaEntry->pointDataHeader.addr));
            pointIdxOut++;
        } while (pointIdxOut < *pointHeader);
    }

    return 0;
}

}  // namespace gamecore
