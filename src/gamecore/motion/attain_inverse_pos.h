#pragma once
#include "../math/geom_vu0_decls.h"

#include "move_ctrl_clip_collision_direct.h"  // ClipCollisionDirectCallBack, moveCtrlClipCollisionDirect
#include "../path/user_path_work_struct.h"

// ClipCollisionDirect -- MANAGER 0x402A9270, manager/collision/clip_collision_direct_dispatch.h.
namespace manager {
int64_t ClipCollisionDirect(int32_t* out, float* pos, float* ray, int32_t params);
}  // namespace manager

// getConnectLineArrayByAreaIdx (GAMECORE 0x401DB130) is at GLOBAL scope in
// path/point_data_by_area_idx.h; the other two ...ByAreaIdx bodies there are in gamecore.
void* getConnectLineArrayByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx);

namespace gamecore {

void* getLineDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx);   // 0x401DAFF0
void* getPointDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx, int32_t areaIdx);  // 0x401DB090

inline uintptr_t getPathColiGroup(uint32_t pathWork);

// Exact port of getAttainInversePos (RETAIL GAMECORE 0x4020C288)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401ECBF8 -- user path work offsets
extern "C" int getAttainInversePos(uint8_t* baseObj, const uint8_t* targetPos, uint32_t maxResults, uint8_t* outPos);

inline int getAttainInversePos(uint8_t* baseObj, const uint8_t* targetPos, uint32_t maxResults, uint8_t* outPos) {
    ::gamecore::UserPathWork* const baseObjObj = reinterpret_cast<::gamecore::UserPathWork*>(baseObj);
    using namespace vu0;

    // Step 1: Compute reference XZ direction from targetPos to baseObj
    // 0x401ecc40-0x401ecc74
    vec4f basePos = load(baseObjObj->pos);  // s1+0 = position
    vec4f tgtPos = load(targetPos);         // a1

    vec4f refDir = vsub(tgtPos, basePos);  // diff = target - base
    uint8_t refStack[16];
    store(refStack, refDir);
    *reinterpret_cast<float*>(refStack + 4) = 0.0f;  // zero Y (XZ plane)

    // normalize3: vmul.xyz + vmulabc.w.x + vmaddabc.w.y + vmaddbc.w.z + vrsqrt + vmulq.xyz
    refDir = load(refStack);
    refDir = normalize3(refDir);
    store(refStack, refDir);

    // The entry count is re-read by every loop test.
    const uint32_t* entryCount = reinterpret_cast<const uint32_t*>(&baseObjObj->pointListCount);
    if (*entryCount == 0)
        return 0;

    // Entry array: each entry is 8 bytes (two halfwords)
    uint8_t* entries = reinterpret_cast<uint8_t*>(&baseObjObj->pointList);
    // sp+120 = result counter, sp+124 = found flag
    uint32_t foundCount = 0;
    bool foundFlag = false;
    uint8_t* outBuf = outPos;  // sp+116

    for (uint32_t i = 0; i < *entryCount; i++) {
        int16_t* entry = reinterpret_cast<int16_t*>(entries + i * 8);
        int16_t param1 = entry[0];  // lh a1,0(s3)
        int16_t param2 = entry[1];  // lh a2,2(s3)

        uint8_t* pointData = reinterpret_cast<uint8_t*>(
            ::gamecore::getPointDataByAreaIdx(baseObjObj, static_cast<uint32_t>(param1), param2));  // 401ecca0
        uint8_t* connectLines = reinterpret_cast<uint8_t*>(
            ::getConnectLineArrayByAreaIdx(baseObjObj, static_cast<uint32_t>(param1), param2));  // 401eccb4

        // Sub-entry count at s2+0x10, re-read and compared unsigned per iteration (0x401eccc0/c8).
        const uint32_t* subCount = &reinterpret_cast<const ::gamecore::UserPathPointData*>(pointData)->connectLineCount;
        bool s6_found = false;

        for (uint32_t j = 0; j < *subCount; j++) {
            uint16_t subIdx = *reinterpret_cast<uint16_t*>(connectLines + j * 2);
            uint8_t* subResult =
                reinterpret_cast<uint8_t*>(::gamecore::getLineDataByAreaIdx(baseObjObj, subIdx, entry[1]));  // 401ecce0

            int32_t subFlags =
                static_cast<int32_t>(reinterpret_cast<const ::gamecore::UserPathLineData*>(subResult)->attrFlags);
            if (!(subFlags & ::gamecore::kPathLineClosed)) {
                s6_found = true;
                break;
            }
        }

        if (!s6_found)
            continue;

        // Check flag at s2+0x18
        int32_t s2_flags = reinterpret_cast<const ::gamecore::UserPathPointData*>(pointData)->attrFlags;
        if (!(s2_flags & 1))
            continue;

        // Step 2: Compute XZ direction for this entry
        // 0x401ecd14-0x401ecd48
        vec4f entryPos = load(pointData);          // s2+0 = position
        vec4f entryDir = vsub(entryPos, basePos);  // diff

        uint8_t entryStack[16];  // sp+16 (s5)
        store(entryStack, entryDir);
        *reinterpret_cast<float*>(entryStack + 4) = 0.0f;

        entryDir = load(entryStack);
        entryDir = normalize3(entryDir);
        store(entryStack, entryDir);

        vec4f vf5 = load(refStack);
        vec4f vf6 = load(entryStack);

        // vmul.xyz: component-wise multiply xyz
        vec4f prod = vmul(vf5, vf6);

        // vaddabc.x.x ACC,vf0,vf6 → ACC.w = vf0.w * prod.x = prod.x
        // vmaddabc.x.y ACC,vf7,vf6 → actually these accumulate: result = prod.x + prod.y + prod.z
        // Simpler: compute dot3 directly
        float dotXZ = prod.x + prod.y + prod.z;
        // Since Y is zero for both, this is effectively prod.x + prod.z

        if (dotXZ < 0.0f) {
            foundCount++;

            uint8_t* a3_result = reinterpret_cast<uint8_t*>(
                ::gamecore::getPathColiGroup(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(baseObj))));

            alignas(16) int32_t workBuf[0x50 / 4];  // sp+0x20..0x70
            // 0x401ecda0 `jal ClipCollisionDirect` (reloc-named MANAGER import):
            // a0 = sp+32, a1 = s1, a2 = s2 (delay slot), a3 = getPathColiGroup's v0.
            int64_t matchResult = ::manager::ClipCollisionDirect(
                workBuf, reinterpret_cast<float*>(baseObj), reinterpret_cast<float*>(pointData),
                static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(a3_result)));

            if (matchResult == 0) {
                // Store entry position to output
                vec4f pos = load(pointData);
                store(outBuf, pos);
                foundFlag = true;
            }

            if (!(foundCount < maxResults)) {  // 401ecdcc sltu / 401ecdd0
                return foundFlag;              // 401ecdd4 delay-slot load
            }
        }
    }

    // Exhausting the entries returns 0 whatever foundFlag holds (0x401ecdec).
    return 0;
}
}  // namespace gamecore
