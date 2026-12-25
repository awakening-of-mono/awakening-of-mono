#pragma once
#include "../ios/isys_accessors.h"
#include <cstdint>
#include <cstddef>
#include <cstring>

namespace manager {
int32_t GetCollisionDBAttributeAdr(const uint8_t*);
int32_t GetJudgeVolumeClassObjectGroupById(uint8_t* vol, int id);
// 0x40288FA0 (jal @0x40136220) — THREE arguments.
int32_t ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject(int32_t* resultBuf, int32_t obj,
                                                                 const float* position);
// 0x4023A9D0 / 0x4023AA90 (jal @0x40136C84 / @0x40136D38)
void convert_from_quater_to_rotXYZ_direct_motion_ik_base(float* rotXYZ, const float* quat, int mode);
void convert_from_rotXYZ_to_quater_direct_motion_ik_base(float* quat, const float* rotXYZ, int mode);
}

namespace kernel {
int32_t isysGroupForFirst(int32_t groupId);
int32_t isysGroupForNext(int32_t prevObjPtr);
void isysGroupForExit(int32_t objPtr);
}

namespace gamecore {
extern int32_t DldSysUndefSymbol;
}

// Exact port of getCollisionAttrBit46 (PREVIEW GAMECORE 0x401360C8)
// Name invented: not in the binary
// UPGRADED: mods -- getCollisionAttrBit46 is hookable
inline uint64_t getCollisionAttrBit46(int32_t collResult) {
    AOM_MOD_HOOK(getCollisionAttrBit46, collResult);
    const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(collResult)));              // 401360d0
    const uint64_t value = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(attrAdr));  // 401360d8 ld
    return (value >> 46) & 0x0001;                                                                    // 401360e0/e4
}

// Exact port of GetVolumeClippedTargetPos (PREVIEW GAMECORE 0x401360F0):
// UPGRADED: mods -- GetVolumeClippedTargetPos is hookable
inline void GetVolumeClippedTargetPos(float* outPos, int32_t character, uint32_t volumeParam,
                                      const float* fallbackPos) {
    AOM_MOD_HOOK(GetVolumeClippedTargetPos, outPos, character, volumeParam, fallbackPos);
    // Prologue: sd s0-s6, ra, swc1 f20 at sp offsets
    // s0 = volumeParam (a2), s2 = fallbackPos (a3), s3 = outPos (a0)
    // s6 = sp (stack base for copies)

    alignas(16) uint8_t sp_frame[208];
    uint8_t* const sp_0 = sp_frame;                                  // s6, 0x40136140
    float* const sp_96 = reinterpret_cast<float*>(sp_frame + 96);    // 0x4013621C
    float* const sp_192 = reinterpret_cast<float*>(sp_frame + 192);  // 0x40136178

    uint8_t* const charClass = reinterpret_cast<uint8_t*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(character))));

    const uint32_t volumeWord =
        *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(volumeParam));  // 40136130
    uint32_t shifted = volumeWord >> ::kernel::ps2mem::kBackRefIndexShift;
    int index = static_cast<int>(shifted & ::kernel::ps2mem::kBackRefIndexMask);
    // bgez is always true (index is 0-4095, bit 31 always 0)
    // Dead code at 0x40136144: lq v0,0(s2); beq zero,zero,epilogue; sq v0,0(s3)
    // Would have copied fallbackPos to outPos and returned, but unreachable.

    float minDistance = 0.0f;

    int32_t listHead = ::manager::GetJudgeVolumeClassObjectGroupById(charClass + 0x2a0, index);

    // 0x40136164: s5 = 1 (firstIteration flag)
    bool firstIteration = true;

    // 0x40136164-0x4013616c: isysGroupForFirst(listHead, 0) → s1
    int32_t elem = ::kernel::isysGroupForFirst(listHead);

    // 0x40136170: s4 = 0
    int32_t elemData = 0;

    // 0x4013616c: jump to loop condition at 0x4013620c

    // Loop: while (elem != 0)
    while (elem != 0) {
        elemData = elem;

        int32_t clipResult = ::manager::ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject(
            reinterpret_cast<int32_t*>(sp_96), elemData, fallbackPos);

        // 0x40136228: if (clipResult != 0) break → fallback path at 0x40136230
        if (clipResult != 0) {
            // 0x40136230/0x4013623C: lq v0,0(s2) / sq v0,0(s3) — outPos = fallbackPos (one quad)
            outPos[0] = fallbackPos[0];
            outPos[1] = fallbackPos[1];
            outPos[2] = fallbackPos[2];
            outPos[3] = fallbackPos[3];
            std::memcpy(sp_0, sp_96, 96);
            break;
        }

        float dist = ::manager::ClipJudgeVolumeInfo(sp_192, reinterpret_cast<const uint8_t*>(sp_96), fallbackPos);

        // 0x40136188: s0 = 0 (local copyFlag)
        bool copyFlag = false;

        // 0x4013618c: if (firstIteration) goto setClosest
        if (firstIteration) {
            firstIteration = false;
            copyFlag = true;
        } else if (dist < minDistance) {
            // 0x401361a0-0x401361ac: c.olt.s f0,f20; bc1f; set copyFlag
            copyFlag = true;
        }

        // 0x401361b0: if (!copyFlag) goto advance
        if (copyFlag) {
            // 0x401361B8-0x401361C4: lq v0,192(sp) / mov.s f20,f0 / sq v0,0(s3)
            minDistance = dist;
            outPos[0] = sp_192[0];
            outPos[1] = sp_192[1];
            outPos[2] = sp_192[2];
            outPos[3] = sp_192[3];
            // 0x401361CC-0x401361FC: ld/sd copy loop, a0 = sp+96 walking to v0 = sp+192,
            // v1 = s6 = sp+0 — the same 96-byte copy as the fallback path above.
            std::memcpy(sp_0, sp_96, 96);
        }

        // 0x40136200-0x40136208: isysGroupForNext(elem, 0) → advance to next
        elem = ::kernel::isysGroupForNext(elem);
    }

    if (elemData != 0) {
        ::kernel::isysGroupForExit(elemData);
    }
    // Epilogue: ld s0-s6, ra, lwc1 f20; jr ra; addiu sp,sp,288
}
