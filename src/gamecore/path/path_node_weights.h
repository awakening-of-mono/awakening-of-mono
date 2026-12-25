#pragma once
#include <cstdint>
#include "user_path_work_struct.h"
#include "path_info_struct.h"
#include "coop_path_backend.h"

// Exact port of updatePathNodeWeights (RETAIL GAMECORE 0x401F6F58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D8A18 -- user path work offsets
// UPGRADED: coop -- reads the area table of the player the path work belongs to
// UPGRADED: mods -- updatePathNodeWeights is hookable
inline void updatePathNodeWeights(::gamecore::UserPathWork* work, uint8_t* listHead, int32_t srcIndex, int32_t filter1,
                                  int32_t filter2, int32_t flagValue, float weightDelta) {
    AOM_MOD_HOOK(updatePathNodeWeights, work, listHead, srcIndex, filter1, filter2, flagValue, weightDelta);
    // 401d8a18-401d8a1c: lw v1,15404(a0) + lui/addiu to build base
    int32_t stageIndex = work->areaIdx;

    // 401d8a20-401d8a3c: compute base address using stage index
    uint32_t temp = (stageIndex << 2);  // v1 * 4
    temp = temp + stageIndex;           // v1 * 5
    temp = temp << 2;                   // v1 * 20
    temp = temp - stageIndex;           // v1 * 19
    temp = temp << 3;                   // v1 * 152

    // 401d8a1c/401d8a20 are a NOBITS (sect=11, sym_idx=4) HI16/LO16 pair, so the decoded
    // operand is meaningless: symBase 0x4020FA00 + ((0x20000) + (-16904)) = 0x4022B7F8, the
    // 24-byte node table.  +21504 reaches the 152-byte area table at 0x40230BF8.
    uintptr_t baseAddr = cell::gamecore::pathNodeTable;
    uintptr_t arrayBase = reinterpret_cast<uintptr_t>(::gamecore::coopPathTableOf(work)) + temp;

    // 401d8a24: t3 = 0 (accumulator)
    int32_t accumulator = 0;

    // 401d8a40-401d8a4c: early exit checks
    int32_t resultIndex = -1;

    if (filter1 < 0) {
        return;
    }

    if (filter2 >= 0) {
        // 401d8a50-401d8aa0: scan through node array
        const ::gamecore::PathInfo* const nodeArray = reinterpret_cast<const ::gamecore::PathInfo*>(arrayBase);
        int32_t nodeCount = nodeArray->entryCount;

        // 401d8a54-401d8a58: check if accumulator < nodeCount
        if (accumulator < nodeCount) {
            // 401d8a60-401d8a9c: loop through nodes
            int32_t loopIdx = 0;
            const ::gamecore::PathAreaInfo* nodePtr = nodeArray->rec00;

            while (loopIdx < nodeCount) {
                const ::gamecore::PathDataHead* node = nodePtr->pathData.get();

                int32_t nodeField = node->areaType;

                if (filter2 == nodeField) {
                    resultIndex = accumulator + filter1;
                    break;
                }

                // 401d8a7c-401d8a8c: accumulate weight if node+4 is non-null
                uint8_t* nodeData =
                    reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(nodePtr->pointDataHeader.addr));
                if (nodeData != nullptr) {
                    int32_t weight = *reinterpret_cast<int32_t*>(nodeData);
                    accumulator += weight;
                }

                // 401d8a90-401d8a9c: advance to next node entry (36 bytes each)
                loopIdx++;
                ++nodePtr;
            }
        }
    }

    // 401d8aa4-401d8aa8: if resultIndex == -1, return
    if (resultIndex == -1) {
        return;
    }

    // 401d8aac-401d8abc: compute target structure address
    // resultIndex * 3 * 8 + baseAddr
    uint32_t targetOffset = (resultIndex << 1) + resultIndex;  // idx * 3
    targetOffset = targetOffset << 3;                          // idx * 24
    uint8_t* targetNode = reinterpret_cast<uint8_t*>(baseAddr + targetOffset);

    // 401d8abc-401d8ac4: lh v1,10(a3) - load halfword at offset 10
    int16_t nodeActive = reinterpret_cast<::gamecore::PathNode*>(targetNode)->unsettled;
    if (nodeActive == 0) {
        return;  // 401d8ac0: beq v1,zero,0x401d8b70
    }

    // 401d8ac8-401d8acc: lh v0,6(a3) - load halfword at offset 6
    int16_t nodePrev = reinterpret_cast<::gamecore::PathNode*>(targetNode)->parentNode;

    if (nodePrev == -1) {
        reinterpret_cast<::gamecore::PathNode*>(targetNode)->parentNode = static_cast<int16_t>(srcIndex);

        // 401d8ad8-401d8ae4: compute source node address
        uint32_t srcOffset = (srcIndex << 1) + srcIndex;  // src * 3
        srcOffset = srcOffset << 3;                       // src * 24
        uint8_t* srcNode = reinterpret_cast<uint8_t*>(baseAddr + srcOffset);

        // 401d8ae4-401d8af0: load source weight, add delta, store to target
        float srcWeight = reinterpret_cast<::gamecore::PathNode*>(srcNode)->weight;
        float newWeight = srcWeight + weightDelta;

        reinterpret_cast<::gamecore::PathNode*>(targetNode)->lineIdx = static_cast<int16_t>(flagValue);

        reinterpret_cast<::gamecore::PathNode*>(targetNode)->weight = newWeight;

        // 401d8af4-401d8b30: linked list insertion
        std::uint32_t* headPtr = reinterpret_cast<std::uint32_t*>(listHead);
        uint8_t* listNode = reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(*headPtr));

        if (listNode == nullptr) {
            reinterpret_cast<::gamecore::PathNode*>(targetNode)->next = 0;

            // 401d8b1c-401d8b20: update head and clear prev
            *headPtr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(targetNode));
            reinterpret_cast<::gamecore::PathNode*>(targetNode)->prev = 0;
        } else {
            reinterpret_cast<::gamecore::PathNode*>(listNode)->next =
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(targetNode));

            *headPtr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(targetNode));

            reinterpret_cast<::gamecore::PathNode*>(targetNode)->next = 0;

            // 401d8b0c-401d8b14: targetNode->prev = old_head
            reinterpret_cast<::gamecore::PathNode*>(targetNode)->prev =
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(listNode));
        }

        // 401d8b24-401d8b30: increment list count
        int32_t* countPtr = reinterpret_cast<int32_t*>(listHead + 4);
        *countPtr = *countPtr + 1;

        return;  // 401d8b2c: jr ra
    } else {
        uint32_t srcOffset = ((srcIndex << 1) + srcIndex) << 3;
        uint8_t* srcNode = reinterpret_cast<uint8_t*>(baseAddr + srcOffset);
        float srcWeight = reinterpret_cast<::gamecore::PathNode*>(srcNode)->weight;

        int16_t prevPrev = reinterpret_cast<::gamecore::PathNode*>(srcNode)->parentNode;

        if (prevPrev == resultIndex) {
            return;
        }

        float newWeight = srcWeight + weightDelta;

        // 401d8b54-401d8b5c: load current weight and compare
        float curWeight = reinterpret_cast<::gamecore::PathNode*>(targetNode)->weight;

        if (!(newWeight < curWeight)) {
            return;  // 401d8b5c: bc1f (branch if not less-than)
        }

        // 401d8b64-401d8b6c: update node with better path
        reinterpret_cast<::gamecore::PathNode*>(targetNode)->lineIdx = static_cast<int16_t>(flagValue);
        reinterpret_cast<::gamecore::PathNode*>(targetNode)->parentNode = static_cast<int16_t>(srcIndex);
        reinterpret_cast<::gamecore::PathNode*>(targetNode)->weight = newWeight;

        return;  // 401d8b70: jr ra
    }
}
