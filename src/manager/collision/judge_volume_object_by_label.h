#pragma once

int32_t ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject(int32_t* resultBuf, int32_t obj,
                                                                 const float* position);

// Exact port of CheckPositionInsideOfJudgeVolumeObjectByLabel (RETAIL MANAGER 0x40273EA0):
// UPGRADED: mods -- CheckPositionInsideOfJudgeVolumeObjectByLabel is hookable
inline int32_t CheckPositionInsideOfJudgeVolumeObjectByLabel(int32_t* resultBuf, int32_t objectWithLabel, int32_t label,
                                                             const float* position) {
    AOM_MOD_HOOK(CheckPositionInsideOfJudgeVolumeObjectByLabel, resultBuf, objectWithLabel, label, position);
    uint8_t objectType =
        ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<uint32_t>(objectWithLabel))->type;  // 40273ec8

    int32_t volumeList = 0;
    if (objectType == ::kernel::kScriptAnimationObj) {
        volumeList = static_cast<int32_t>(
            GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objectWithLabel)))
                ->judgeVolume33C.addr);  // 40273f10/18
    } else if (objectType == ::kernel::kScriptCharObj ||
               objectType == ::kernel::kScriptLwsOrientObj) {  // 40273ee4 / 40273ef8
        volumeList = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
            &::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objectWithLabel)))
                 ->judgeVolume));  // 40273f00/0c
    }

    bool foundInside = false;  // s4
    if (volumeList == 0) {
        return foundInside;  // 40273f1c
    }

    const uintptr_t volumeListBase = static_cast<uintptr_t>(static_cast<uint32_t>(volumeList));
    int32_t volumeCount = reinterpret_cast<const ::manager::JudgeVolumeClass*>(volumeListBase)->groupCount;  // 40273f24

    int32_t groupEntry = 0;  // a0
    if (volumeCount > 0) {   // 40273f2c blez
        int32_t labelCursor = static_cast<int32_t>(
            reinterpret_cast<const ::manager::JudgeVolumeClass*>(volumeListBase)->label);  // 40273f30
        for (int32_t i = 0; i < volumeCount; ++i, labelCursor += 4) {                      // 40273f68/6c
            if (labelCursor == label) {                                                    // 40273f38 bnel
                int32_t groupArray = static_cast<int32_t>(
                    reinterpret_cast<const ::manager::JudgeVolumeClass*>(volumeListBase)->objectGroup);  // 40273f40
                if (groupArray != 0) {                                                                   // 40273f44
                    groupEntry = groupArray + i * 4;                                                     // 40273f48/50
                }
                break;
            }
        }
    }

    if (groupEntry == 0) {
        return foundInside;  // 40273f74
    }

    int32_t volumeObj = 0;                                   // s1 (40273f84)
    int32_t node = ::kernel::isysGroupForFirst(groupEntry);  // 40273f80
    while (node != 0) {                                      // 40273f9c
        volumeObj = node;                                    // 40273fa4
        if (ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject(resultBuf, volumeObj, position) !=
            0) {                 // 40273fac
            foundInside = true;  // 40273fc0
            break;
        }
        node = ::kernel::isysGroupForNext(node);  // 40273f90
    }

    if (volumeObj != 0) {                       // 40273fc4
        ::kernel::isysGroupForExit(volumeObj);  // 40273fcc
    }
    return foundInside;  // 40273fd4
}

// Exact port of SetClothSingleFixedChainLeafFixNodeOffset (RETAIL MANAGER 0x402C0B88)
//   Sets the fixed node offset for a cloth chain leaf (single fixed chain).
//   Stores byte value at cloth+0x71.
inline void SetClothSingleFixedChainLeafFixNodeOffset(uint8_t* clothChain, int32_t offsetValue) {
    reinterpret_cast<::manager::ClothChain*>(clothChain)->leafFixNodeOffset = static_cast<uint8_t>(offsetValue);
}

// Exact port of MatchLayoutChildrenAgainstNameTables (PREVIEW MANAGER 0x40279930), unnamed FUN_40279930
// Name invented: not in the binary
// UPGRADED: mods -- MatchLayoutChildrenAgainstNameTables is hookable
// skeleton is a skeleton's SKB header; nameTableRef is a packed-ref cell naming a SkelFocusDef
// container of 12-byte records {boneName, desc, nodeId}. Writes each nodeId: primary bone index,
// -2 for "__MOTION_ROOTPOSITION__", option index | 0x10000, or -256 for no match.
inline void MatchLayoutChildrenAgainstNameTables(int* skeleton, uint32_t* nameTableRef) {
    AOM_MOD_HOOK(MatchLayoutChildrenAgainstNameTables, skeleton, nameTableRef);
    extern int DldSysUndefSymbol;  // *(&DldSysUndefSymbol)
    const uint32_t cellAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nameTableRef));
    const uint32_t ref = *nameTableRef;
    const uint32_t back = ref & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t cont = back ? *::kernel::ps2mem::ps2ptr<const uint32_t>(cellAddr - back) : 0u;
    int32_t remaining = 0;
    if (cont != 0 && cont != static_cast<uint32_t>(DldSysUndefSymbol))
        remaining = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(cont)->count);
    uint32_t rec = 0;
    if (cont != 0 && cont != static_cast<uint32_t>(DldSysUndefSymbol))
        rec = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(cont)->dataAdrs;
    if (remaining <= 0)
        return;  // 402799e4 blez a0
    const ::manager::SkeletonRec* const tbl = ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(skeleton)));
    do {
        uint32_t* nodeId = reinterpret_cast<uint32_t*>(
            &::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(static_cast<std::uint32_t>(rec))->focusNode);
        const int32_t optGate = tbl->matchIkNodes;
        // 402799fc..40279a18: with *(tbl) <= 0 a record already holding an option index is kept.
        if (optGate <= 0 && static_cast<int32_t>(*nodeId) > 0 && (*nodeId & ::manager::kMotionOptionNode) != 0) {
            --remaining;
            rec += 12u;
            continue;
        }
        const uint32_t name = ::kernel::ps2mem::ps2ptr<const ::manager::SkelFocusDef>(rec)->boneName;
        int32_t result = static_cast<int32_t>(0xffffff00u);
        bool found = false;
        const int32_t priCount = tbl->nodeCount;
        uint32_t pri = tbl->nodes;
        for (int32_t i = 0; i < priCount; ++i, pri += 0x40u) {
            if (std::strcmp(::kernel::ps2mem::ps2ptr<const char>(
                                ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonNode>(pri)->name),
                            ::kernel::ps2mem::ps2ptr<const char>(name)) == 0) {
                result = i;
                found = true;
                break;
            }
        }
        if (!found && optGate > 0) {  // 40279a78 blez v1
            const int32_t optCount = tbl->ikCount;
            uint32_t opt = tbl->ikNodes;
            const uint32_t strBase = tbl->ikNodeNames;
            for (int32_t i = 0; i < optCount; ++i, opt += 0x40u) {
                // 40279aa4: MANAGER .rodata 0x403186c0, re-tested on every pass of the loop.
                if (std::strcmp("__MOTION_ROOTPOSITION__", ::kernel::ps2mem::ps2ptr<const char>(name)) == 0) {
                    result = -2;
                    break;
                }
                if (std::strcmp(::kernel::ps2mem::ps2ptr<const char>(
                                    strBase + ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonOptionNode>(opt)->name),
                                ::kernel::ps2mem::ps2ptr<const char>(name)) == 0) {
                    result = static_cast<int32_t>(static_cast<uint32_t>(i) | ::manager::kMotionOptionNode);
                    break;
                }
            }
        }
        *nodeId = static_cast<uint32_t>(result);  // 40279adc sw v0,8(s5)
        --remaining;
        rec += 12u;
    } while (remaining != 0);
}
