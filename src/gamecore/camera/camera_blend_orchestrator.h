#pragma once

#include <cstdint>
#include <cstring>
#include <vector>
#include "camera_blend_regions.h"
#include "camera_blend_normal_camera_param.h"  // copyRegionsDispatch

namespace gamecore {
namespace camera {

// Exact port of cameraBlendOrchestrator (RETAIL GAMECORE 0x401EF4D0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D1560 -- retail 0x65C-byte entries and mode-common offsets; a3 carries the game camera to copyRegionsDispatch
// UPGRADED: mods -- cameraBlendOrchestrator is hookable
inline void cameraBlendOrchestrator(uint8_t* srcCamera, uint8_t* sourceTemplate, int32_t* arrayDesc, uint8_t* gameCam) {
    AOM_MOD_HOOK(cameraBlendOrchestrator, srcCamera, sourceTemplate, arrayDesc, gameCam);
    // An entry is one 8-byte header (weight first) followed by a work block.
    constexpr int32_t kEntryStride = static_cast<int32_t>(sizeof(::gamecore::GameCameraParamUpdateData));
    ::gamecore::GameCameraParam* const srcParam = reinterpret_cast<::gamecore::GameCameraParam*>(srcCamera);

    initBlendStructFromSource(srcCamera, sourceTemplate);

    int32_t count = arrayDesc[0];
    if (count < 2) {
        return;
    }

    // Two count-sized arrays the binary carves off the stack; host pointers, so no 32-bit slots.
    std::vector<uintptr_t> ptrArray1Vec(static_cast<size_t>(count));
    std::vector<uintptr_t> ptrArray2Vec(static_cast<size_t>(count));
    uintptr_t* ptrArray1 = ptrArray1Vec.data();
    uintptr_t* ptrArray2 = ptrArray2Vec.data();

    float tempWeight;
    uintptr_t tempBaseA = 0;
    float tempWeightB;
    uintptr_t tempBaseB = 0;

    for (int32_t i = 0; i < arrayDesc[0]; i++) {
        uint8_t* objArray = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(arrayDesc[1]));
        ptrArray1[i] = reinterpret_cast<uintptr_t>(objArray + i * kEntryStride);
    }

    for (int32_t i = 0; i < arrayDesc[0] - 1; i++) {
        weightedBlendSetup(i, reinterpret_cast<uintptr_t>(srcCamera), ptrArray1, &tempWeight, &tempBaseA, &tempWeightB,
                           &tempBaseB, 1.0f);
        copyRegionsDispatch(srcCamera, reinterpret_cast<uint8_t*>(tempBaseA), reinterpret_cast<uint8_t*>(tempBaseB), 0,
                            gameCam, tempWeight, tempWeightB);
    }

    int32_t validCount = 0;
    float accumulatedWeight = 0.0f;
    for (int32_t i = 0; i < arrayDesc[0]; i++) {
        uint8_t* obj =
            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(arrayDesc[1]))) + i * kEntryStride;
        ::gamecore::GameCameraParamUpdateData* const objEntry =
            reinterpret_cast<::gamecore::GameCameraParamUpdateData*>(obj);
        bool valid = false;
        // A null array makes obj+8 wrap to 0 on the PS2; host addresses never do.
        if (reinterpret_cast<uintptr_t>(&objEntry->param) != 0) {
            const ::gamecore::SCameraModeCommonParam* const srcBase = &srcParam->commonParam;
            const ::gamecore::SCameraModeCommonParam* const objBase = &objEntry->param.commonParam;
            const int32_t kind = srcBase->baseDirectionKind;
            if (kind == objBase->baseDirectionKind && srcBase->baseDirectionYawOnly == objBase->baseDirectionYawOnly) {
                if (kind == 1) {
                    valid = true;
                } else {
                    const int32_t sub = srcBase->baseDirectionObj;
                    if (sub == objBase->baseDirectionObj && static_cast<uint32_t>(sub - 100) < 3u) {
                        valid = (kind == 0 || kind == 4 || kind == 5 || kind == 6);
                    }
                }
            }
        }
        if (valid) {
            ptrArray2[validCount] = reinterpret_cast<uintptr_t>(obj);
            validCount++;
            accumulatedWeight += objEntry->weight;
        }
    }

    if (validCount < 2) {
        return;
    }

    float invWeight = ::vu0::ps2_div(1.0f, accumulatedWeight);
    for (int32_t i = 0; i < validCount - 1; i++) {
        weightedBlendSetup(i, reinterpret_cast<uintptr_t>(srcCamera), ptrArray2, &tempWeight, &tempBaseA, &tempWeightB,
                           &tempBaseB, invWeight);
        ::gamecore::GameCameraParam* const paramA = reinterpret_cast<::gamecore::GameCameraParam*>(tempBaseA);
        ::gamecore::GameCameraParam* const paramB = reinterpret_cast<::gamecore::GameCameraParam*>(tempBaseB);
        angleWrapInterpolation(reinterpret_cast<uint8_t*>(&srcParam->commonParam),
                               reinterpret_cast<uint8_t*>(&paramA->commonParam),
                               reinterpret_cast<uint8_t*>(&paramB->commonParam), tempWeight, tempWeightB);
    }
}

}  // namespace camera
}  // namespace gamecore
