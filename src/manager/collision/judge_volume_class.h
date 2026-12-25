#pragma once

#include <cstdint>
#include "../character/character_class_struct.h"
#include "judge_volume_class_struct.h"
#include "judge_volume_info_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace manager {

// Exact port of InitJudgeVolumeClass (RETAIL MANAGER 0x402739A8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026C578 -- also stores the resource's element pointer at classOut[2]
// UPGRADED: mods -- InitJudgeVolumeClass is hookable
inline void InitJudgeVolumeClass(int32_t* classOut, const uint32_t* resource, int32_t partition) {
    AOM_MOD_HOOK(InitJudgeVolumeClass, classOut, resource, partition);
    extern int32_t DldSysUndefSymbol;        // manager:: DldSysUndefSymbol VALUE
    uint32_t backRef = *resource & ::kernel::ps2mem::kBackRefOffsetMask;  // 400bc598/9c
    int32_t container = 0;
    if (backRef != 0)                                                                                    // 400bc5a0
        container = *reinterpret_cast<const int32_t*>(reinterpret_cast<uintptr_t>(resource) - backRef);  // 400bc5b0
    int32_t volumeCount = 0;
    if (container != 0 && container != DldSysUndefSymbol)  // 400bc5bc / 400bc5c8 beql sentinel
        volumeCount = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->count);  // 400bc5d4
    *classOut = volumeCount;  // 400bc5e0 (beq delay, always runs)
    if (volumeCount != 0) {   // 400bc5dc
        classOut[1] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(
            static_cast<::kernel::Partition>(partition), static_cast<size_t>(volumeCount) << 2, 4)));  // 400bc5e8
    } else {
        classOut[1] = 0;  // 400bc5fc
    }
    {
        using ::kernel::ps2mem::ps2ptr;
        const uint32_t tag = *resource;  // 40273a38
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(resource));
        const uint32_t base = (tag & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                                  ? *ps2ptr<uint32_t>(ref - (tag & ::kernel::ps2mem::kBackRefOffsetMask))
                                  : 0u;
        uint32_t entry = 0;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))  // 40273a54 / 40273a60
            entry = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    ((tag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                        ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;  // 40273a64..80
        classOut[2] = static_cast<int32_t>(entry);  // 40273a8c sw v0,8(s2)
    }
    for (int32_t i = 0; i < volumeCount; i++) {      // 400bc600 blez / 400bc620 slt
        int32_t arrayBase = classOut[1];             // 400bc608/628 — reloaded EACH pass
        ::kernel::isysInitGroup(arrayBase + i * 4);  // 400bc618 reloc name='isysInitGroup'
    }
}

int32_t ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject(int32_t* resultBuf, int32_t obj,
                                                                 const float* position);

// Exact port of CheckPositionInsideOfJudgeVolumeObject (PREVIEW MANAGER 0x4026C8E8)
// UPGRADED: mods -- CheckPositionInsideOfJudgeVolumeObject is hookable
inline int32_t CheckPositionInsideOfJudgeVolumeObject(int32_t* resultBuf, int32_t obj, const uint32_t* resource,
                                                      const float* posParam) {
    AOM_MOD_HOOK(CheckPositionInsideOfJudgeVolumeObject, resultBuf, obj, resource, posParam);
    uint8_t objType = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type;
    int32_t judgeBase = 0;
    if (objType == ::kernel::kScriptAnimationObj) {
        judgeBase =
            static_cast<int32_t>(GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))
                                     ->judgeVolume33C.addr);
    } else if (objType == ::kernel::kScriptCharObj || objType == ::kernel::kScriptLwsOrientObj) {
        judgeBase = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(
            &::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->judgeVolume));
    }

    bool inside = false;
    if (judgeBase != 0) {
        int32_t listHead = 0;
        int32_t listBase = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::JudgeVolumeClass>(static_cast<std::uint32_t>(judgeBase))->objectGroup);
        if (listBase != 0) {
            listHead = listBase +
                       ((*resource >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * 4;
        }

        // s1 is zeroed in the ForFirst delay slot (400bc99c) and then OUTLIVES the walk, so
        // 400bc9dc `beq s1,zero` releases the last object after normal exhaustion too, not only
        // on the early break.  The loop cursor is s0, a separate register, and is 0 by then.
        int32_t lastObj = 0;
        for (std::int32_t link = ::kernel::isysGroupForFirst(listHead); link != 0;
             link = ::kernel::isysGroupForNext(link)) {
            // Host ForFirst/ForNext already apply PS2's `lw s1,0(s0)` (400bc9bc), so link IS s1.
            lastObj = static_cast<int32_t>(link);
            if (ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject(resultBuf, lastObj, posParam) != 0) {
                inside = true;
                break;
            }
        }

        if (lastObj != 0) {                       // 400bc9dc
            ::kernel::isysGroupForExit(lastObj);  // 400bc9e4
        }
    }

    return inside;
}

// Exact port of SetJudgeVolumeInfo (PREVIEW MANAGER 0x4026CB40) -- address corrected 2026-08-04.

// Exact port of FlushJudgeVolumeClass (PREVIEW MANAGER 0x4026C790)
// UPGRADED: mods -- FlushJudgeVolumeClass is hookable
inline void FlushJudgeVolumeClass(int32_t judgeVolumeClass) {
    AOM_MOD_HOOK(FlushJudgeVolumeClass, judgeVolumeClass);
    // reloc2 0x400BC790 = `jr ra` / `nop`.  Faithful 1:1 reproduction: the body really is empty
    // in the shipped code.  The parameter exists in the ABI (see the call site above) and is
    // never read, so it is left unnamed rather than cast away.
}

// Exact port of GetJudgeVolumeClassWorkSize (PREVIEW MANAGER 0x4026C800):
// UPGRADED: mods -- GetJudgeVolumeClassWorkSize is hookable
inline int32_t GetJudgeVolumeClassWorkSize(const uint32_t* bonePtr) {
    AOM_MOD_HOOK(GetJudgeVolumeClassWorkSize, bonePtr);
    extern int32_t DldSysUndefSymbol;
    uint32_t entry = *bonePtr;
    uint32_t nmoOffset = entry & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t nmoBase = 0;
    if (nmoOffset != 0) {
        nmoBase = *reinterpret_cast<const int32_t*>(reinterpret_cast<uintptr_t>(bonePtr) - nmoOffset);
    }
    if (nmoBase == 0 || nmoBase == DldSysUndefSymbol)
        return 0;  // 0x4026c830 beql sentinel
    int32_t volCount = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(nmoBase))->count);
    if (volCount != 0)
        return volCount * 4 + 0x33;
    return 0;
}

// Exact port of GetJudgeVolumeClassObjectGroup (PREVIEW MANAGER 0x4026c8a0):
// UPGRADED: mods -- GetJudgeVolumeClassObjectGroup is hookable
inline int32_t GetJudgeVolumeClassObjectGroup(int32_t vol, const uint32_t* packed) {
    AOM_MOD_HOOK(GetJudgeVolumeClassObjectGroup, vol, packed);
    int32_t groupPtr = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::JudgeVolumeClass>(static_cast<std::uint32_t>(vol))->objectGroup);
    if (groupPtr != 0) {
        return groupPtr + ((*packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * 4;
    }
    return 0;
}

// Exact port of GetJudgeVolumeClassObjectGroupById (PREVIEW MANAGER 0x4026c8c8):
// UPGRADED: mods -- GetJudgeVolumeClassObjectGroupById is hookable
inline int32_t GetJudgeVolumeClassObjectGroupById(uint8_t* volRaw, int id) {
    AOM_MOD_HOOK(GetJudgeVolumeClassObjectGroupById, volRaw, id);
    ::manager::JudgeVolumeClass* const vol = reinterpret_cast<::manager::JudgeVolumeClass*>(volRaw);
    int32_t arrayPtr = static_cast<int32_t>(vol->objectGroup);
    if (arrayPtr == 0)
        return 0;
    return arrayPtr + id * 4;
}

// Exact port of GetCenterPositionOfJudgeVolumeInfo (PREVIEW MANAGER 0x4026CA10):
// UPGRADED: mods -- GetCenterPositionOfJudgeVolumeInfo is hookable
inline void GetCenterPositionOfJudgeVolumeInfo(float* outPos, const float* volInfo) {
    AOM_MOD_HOOK(GetCenterPositionOfJudgeVolumeInfo, outPos, volInfo);
    const ::manager::JudgeVolumeInfo* const vol = reinterpret_cast<const ::manager::JudgeVolumeInfo*>(volInfo);
    int32_t type = vol->type;  // 4026ca10 lw v1,80(a1)
    if (type != 0) {
        if (type == 1) {  // 4026ca20 beql v1,v0
            outPos[0] = volInfo[0];
            outPos[1] = volInfo[1];
            outPos[2] = volInfo[2];
            outPos[3] = volInfo[3];
        }
        return;  // 4026ca28 b -> jr ra
    }

    // 4026ca30-4026ca5c: take the copy shortcut only when *(vol+0x54) is STRICTLY greater than
    // the threshold and *(vol+0x58) is exactly 0.0. `c.olt.s f0,f1` + `bc1f` branches to the
    // matrix path when NOT (threshold < value), so equality goes to the matrix path.
    constexpr float kCenterShortcut = 5.9690256f;  // 0x40BF0242 (4026ca34 lui 0x40bf / 4026ca38 ori 0x0242)
    float shapeParam0 = vol->shapeParams[0];       // 4026ca30 lwc1 f1,84(a1)
    if (shapeParam0 > kCenterShortcut) {           // 4026ca40/44
        float shapeParam1 = vol->shapeParams[1];   // 4026ca4c lwc1 f1,88(a1)
        if (shapeParam1 == 0.0f) {                 // 4026ca54 c.eq.s / 4026ca58 bc1tl
            outPos[0] = volInfo[0];
            outPos[1] = volInfo[1];
            outPos[2] = volInfo[2];
            outPos[3] = volInfo[3];
            return;
        }
    }

    // 4026ca64-4026cac0 -> sp+0x00/0x10/0x20; 4026cad0-4026cad8 -> sp+0x30.
    const float qx = volInfo[4], qy = volInfo[5], qz = volInfo[6], qw = volInfo[7];  // vol+0x10
    const float row0[4] = {1.0f - (2.0f * qz * qz + 2.0f * qy * qy), 2.0f * qx * qy - 2.0f * qz * qw,
                           2.0f * qx * qz + 2.0f * qy * qw, 0.0f};
    const float row1[4] = {2.0f * qx * qy + 2.0f * qz * qw, 1.0f - (2.0f * qx * qx + 2.0f * qz * qz),
                           2.0f * qy * qz - 2.0f * qx * qw, 0.0f};
    const float row2[4] = {2.0f * qx * qz - 2.0f * qy * qw, 2.0f * qy * qz + 2.0f * qx * qw,
                           1.0f - (2.0f * qy * qy + 2.0f * qx * qx), 0.0f};
    // Row 3 is the volume's POSITION with w forced to 1 -- lqc2 vf4,0(a1) / vmove.w vf4,vf0.
    const float row3[4] = {volInfo[0], volInfo[1], volInfo[2], 1.0f};

    outPos[0] = 0.0f;
    outPos[1] = 0.0f;
    outPos[2] = 0.0f;
    outPos[3] = 1.0f;

    // 4026cae0-4026cafc: half = *(vol+0x48) * 0.5; out.z = *(vol+0x58) * half + half.
    float halfH = vol->scale[2];          // 4026cae0 lwc1 f1,72(a1)
    float vertOff = vol->shapeParams[1];  // 4026caec lwc1 f0,88(a1)
    float half = halfH * 0.5f;            // 4026cae4 lui 0x3f00 = 0.5f
    outPos[2] = vertOff * half + half;    // 4026caf4/f8/fc

    // 4026cb00-4026cb24: vf8 = out = (0,0,out.z,1); out = row0*x + row1*y + row2*z + row3*w.
    const float vx = outPos[0], vy = outPos[1], vz = outPos[2], vw = outPos[3];
    for (int i = 0; i < 4; ++i) {
        outPos[i] = row0[i] * vx + row1[i] * vy + row2[i] * vz + row3[i] * vw;
    }
}

// Exact port of FlushJudgeVolumeClassImmediate (PREVIEW MANAGER 0x4026C648):
// UPGRADED: mods -- FlushJudgeVolumeClassImmediate is hookable
inline void FlushJudgeVolumeClassImmediate(int32_t* classData) {
    AOM_MOD_HOOK(FlushJudgeVolumeClassImmediate, classData);
    int32_t base = classData[1];   // 400bc660
    int32_t count = classData[0];  // 400bc664
    if (count > 0) {               // 400bc668 blez v0
        do {
            count--;  // 400bc680 (delay slot)
            ::kernel::isysDeleteGroupAllObj(base);
            base += 4;  // 400bc678
        } while (count != 0);  // 400bc684
        base = classData[1];  // 400bc68c -- re-read after the loop
    }
    if (base != 0) {                                                                          // 400bc690 beql
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(base)));  // 400bc698 jal 0x40003b38
        classData[1] = 0;                                                                     // 400bc6a0
        classData[0] = 0;                                                                     // 400bc6a4
    }
}

// Exact port of FlushJudgeVolumeObjImmediate (PREVIEW MANAGER 0x4026C6C0):
// UPGRADED: mods -- FlushJudgeVolumeObjImmediate is hookable
inline void FlushJudgeVolumeObjImmediate(int32_t obj) {
    AOM_MOD_HOOK(FlushJudgeVolumeObjImmediate, obj);
    uint8_t objType = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type;
    // classData is an int32_t array: [0]=count, [1]=array pointer (stored as int).
    int32_t* classData = nullptr;

    if (objType == ::kernel::kScriptAnimationObj) {
        ::manager::ScriptAnimationClass* animCls =
            GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        // 400bc728 `lw s2,828(v0)` -- a LOAD through +0x33C, NOT the address of it. The
        // asymmetry with the 0x09/0x16 arm below is real: 400bc71c is `addiu s2,v0,672`,
        // i.e. genuinely the ADDRESS v0+0x2A0.
        classData = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(animCls->judgeVolume33C.addr));
    } else if (objType == ::kernel::kScriptCharObj || objType == ::kernel::kScriptLwsOrientObj) {
        ::manager::CharacterClass* charCls =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        classData = reinterpret_cast<int32_t*>(&charCls->judgeVolumeClass[0]);
    }

    if (!classData)
        return;

    int32_t groups = classData[1];
    int32_t groupsLeft = classData[0];
    if (groupsLeft > 0) {
        do {
            groupsLeft--;
            ::kernel::isysDeleteGroupAllObj(groups);
            groups += 4;
        } while (groupsLeft != 0);
        groups = classData[1];
    }
    if (groups != 0) {
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(
            static_cast<std::uint32_t>(groups)));  // manager::iosFree takes the int32_t partition handle here
        classData[1] = 0;
        classData[0] = 0;
    }
}

// Exact port of FlushJudgeVolumeObj (PREVIEW MANAGER 0x4026C798)
// UPGRADED: mods -- FlushJudgeVolumeObj is hookable
inline void FlushJudgeVolumeObj(int32_t obj) {
    AOM_MOD_HOOK(FlushJudgeVolumeObj, obj);
    uint8_t objType =
        ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type;  // 400bc7a8
    if (objType == ::kernel::kScriptAnimationObj) {
        GetScriptAnimationClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 400bc7e8 (result unused)
        FlushJudgeVolumeClass(obj);                                          // 0x4026C790 -- inlined, empty
    } else if (objType == ::kernel::kScriptCharObj || objType == ::kernel::kScriptLwsOrientObj) {
        ::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 400bc7d8 (result unused)
        FlushJudgeVolumeClass(obj);                                          // 0x4026C790 -- inlined, empty
    }
}

}  // namespace manager

#include "../character/character_obj.h"

#include "../geometry/layout_class_geometry_includes.h"
// === end transitional wrapper ===
