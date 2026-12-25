#pragma once
#include "../../kernel/memory/ps2_memory.h"

#include "../../kernel/math/vu0_intrinsics.h"
#include <cstdint>
#include <cstring>
#include "../ai/dead_pos_and_quaternion.h"
#include "scr_data_ctrl_work_struct.h"
#include "character_work_struct.h"
#include "../../manager/character/character_class_struct.h"

namespace manager {
void ForceUnparentLayoutObj(std::int32_t obj);
void ResetCharacterClassIKInfo(::manager::CharacterClass* charClass);
void resetCharacterClassDynamicsElement(uint8_t* charClass);
void ResetCharacterClassPositionMemoryInfo(uint8_t* charClass);
void ResetCharacterClassIKNodeInterpInfo(::manager::CharacterClass* charClass);
int64_t ClipCollisionDirect(int32_t* out, float* pos, float* ray, int32_t params);
// 0x402535B8 — C++ linkage, link/bridges/render_chain.h.
void SetCharacterObjDemoCutFinishFlag(int obj, int flag);
}

namespace gamecore {
void* GetSCRCharaAIWorkPtr(void*);
}
inline void SetObjectGeo(uint64_t obj, uint64_t rootQuat, uint8_t* geoSource);

// Exact port of SCRJumpNearestDeadGeometry (RETAIL GAMECORE 0x4013DD78)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401389A8 -- resets the IK node interpolation too; character class offsets
// UPGRADED: mods -- SCRJumpNearestDeadGeometry is hookable
inline uint64_t SCRJumpNearestDeadGeometry(void* selfObj) {
    AOM_MOD_HOOK(SCRJumpNearestDeadGeometry, selfObj);
    using namespace vu0;

    // a0 is this function's own selfObj forwarded (the jal's delay slot only saves it).
    uint8_t* charWork = reinterpret_cast<uint8_t*>(::gamecore::GetSCRCharaAIWorkPtr(selfObj));

    alignas(16) float deadPos[4];
    // In the low-4GB arena: SetObjectGeo takes the quaternion as a 4-byte word.
    static thread_local const std::uintptr_t s_deadQuat = ::kernel::ps2mem::createPartition(16, 0x10);
    float* const deadQuat = reinterpret_cast<float*>(s_deadQuat);
    uint64_t result = ::gamecore::getDeadPosAndQuaternion(
        600.0f,                               // f12
        reinterpret_cast<uint64_t>(selfObj),  // a0
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            &reinterpret_cast<::gamecore::ScrCharaCtrlWork*>(charWork)->scrDataCtrlWork10.pathEx.path)),  // a1
        reinterpret_cast<uint32_t*>(deadPos),                                                             // a2
        reinterpret_cast<uint8_t (*)[16]>(deadQuat),                                                      // a3
        0);  // t0: retail 0x4013DDB4 `daddu t0,zero,zero`

    if (result != 0) {
        uint8_t* obj = reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(selfObj)));
        ::manager::CharacterClass* const objObj = reinterpret_cast<::manager::CharacterClass*>(obj);
        ::manager::ForceUnparentLayoutObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(selfObj)));
        ::manager::ResetCharacterClassIKInfo(objObj);
        ::manager::ResetCharacterClassIKNodeInterpInfo(objObj);  // 0x4013DDDC
        ::manager::resetCharacterClassDynamicsElement(obj);
        ::manager::ResetCharacterClassPositionMemoryInfo(obj);
        SetObjectGeo(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(selfObj)),
                     static_cast<uint64_t>(reinterpret_cast<uintptr_t>(deadQuat)), reinterpret_cast<uint8_t*>(deadPos));

        // Build local offset vector
        alignas(16) float offset[4];
        std::memset(offset, 0, 16);
        offset[1] = objObj->collisionRadius;

        vec4f r0, r1, r2;
        quat_matrix_rows(load(deadQuat), r0, r1, r2);  // row 3 = vf0
        vec4f worldOffset = mat4_mul_vec4(r0, r1, r2, VF00, load(offset));

        vec4f pos = load(deadPos);
        vec4f forwardPoint = vadd_xyz(pos, worldOffset);
        vec4f backPoint = vmove_xyz(pos, vsub(pos, worldOffset));
        vec4f backPoint2 = vmove_xyz(backPoint, vsub(backPoint, worldOffset));

        // Raycast
        ::manager::CharacterClass* objPtr = objObj;
        int32_t idx = objPtr->characterTypeGroups + objPtr->characterType * 4;
        // sp+32 reaches ParentLayoutObj as a 32-bit geometry-pointer address: arena-backed.
        static thread_local const uintptr_t s_hitNearest = ::kernel::ps2mem::createPartition(80, 0x10);
        uint8_t* const hitData = reinterpret_cast<uint8_t*>(s_hitNearest);  // sp+32 .. sp+112
        int64_t hit =
            ::manager::ClipCollisionDirect(reinterpret_cast<int32_t*>(hitData), reinterpret_cast<float*>(&forwardPoint),
                                           reinterpret_cast<float*>(&backPoint2), idx);

        if (hit != 0) {
            ::manager::ParentLayoutObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(selfObj)),
                                       reinterpret_cast<::manager::GeometryPointer*>(s_hitNearest));
        }
        ::manager::SetCharacterObjDemoCutFinishFlag(  // a1 = 1
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(selfObj)), 1);
    }

    return 0;
}

// Exact port of SCRJumpNearestPointUsingDeadGeometry (RETAIL GAMECORE 0x4013DF68)
// UPGRADED: mods -- SCRJumpNearestPointUsingDeadGeometry is hookable
// GAMECORE **retail** 0x4013DF68.
inline uint64_t SCRJumpNearestPointUsingDeadGeometry(void* selfObj) {
    AOM_MOD_HOOK(SCRJumpNearestPointUsingDeadGeometry, selfObj);
    using namespace vu0;

    uint8_t* charWork = reinterpret_cast<uint8_t*>(::gamecore::GetSCRCharaAIWorkPtr(selfObj));

    alignas(16) float deadPos[4];  // sp+16 (s1) — a2, the out POSITION
    // sp+0 -> a3, the out QUATERNION, in the low-4GB arena: SetObjectGeo takes it as a 4-byte word.
    static thread_local const std::uintptr_t s_deadQuat = ::kernel::ps2mem::createPartition(16, 0x10);
    float* const deadQuat = reinterpret_cast<float*>(s_deadQuat);

    // 4013df88/8c: `lui at,0x4416` + `mtc1 at,f12` = 0x44160000 = 600.0f exactly.
    // 4013dfa4 (the jal's delay slot) supplies the SIXTH slot, t0 = 1.
    uint64_t result = ::gamecore::getDeadPosAndQuaternion(                     // 4013dfa0
        600.0f,                                                                // f12
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(selfObj)),  // a0
        static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
            &reinterpret_cast<::gamecore::ScrCharaCtrlWork*>(charWork)->scrDataCtrlWork10.pathEx.path)),  // a1
        reinterpret_cast<std::uint32_t*>(deadPos),                                                        // a2
        reinterpret_cast<std::uint8_t (*)[16]>(deadQuat),                                                 // a3
        1);                                                                                               // t0 = 1

    if (result != 0) {  // 4013dfa8
        // 4013dfc0 `daddu s0,v0,zero` is the DELAY SLOT of the jal at 4013dfbc, so it captures
        // the PREVIOUS v0 — GetCharacterClass's result — not ForceUnparentLayoutObj's.
        uint8_t* obj = reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(selfObj)));
        ::manager::CharacterClass* const objObj = reinterpret_cast<::manager::CharacterClass*>(obj);
        ::manager::ForceUnparentLayoutObj(  // 4013dfbc
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(selfObj)));
        ::manager::ResetCharacterClassIKInfo(objObj);            // 4013dfc4
        ::manager::ResetCharacterClassIKNodeInterpInfo(objObj);  // 4013dfcc
        ::manager::resetCharacterClassDynamicsElement(obj);      // 4013dfd4
        ::manager::ResetCharacterClassPositionMemoryInfo(obj);   // 4013dfdc
        // 4013dfe8 a1 = sp+0 (the quaternion), 4013dff0 a2 = s1 = sp+16 (the position).
        SetObjectGeo(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(selfObj)),  // 4013dfec
                     static_cast<uint64_t>(reinterpret_cast<uintptr_t>(deadQuat)), reinterpret_cast<uint8_t*>(deadPos));

        alignas(16) float offset[4];  // sp+224/sp+208
        std::memset(offset, 0, 16);
        offset[1] = objObj->collisionRadius;  // 4013e004/010

        vec4f col0, col1, col2;  // sp+144..176, 4013e020..088
        quat_matrix_rows(load(deadQuat), col0, col1, col2);
        // 4013e090 `sqc2 vf0,0(v1)` with v1 = sp+192 writes the hardware constant vf0.
        vec4f col3 = {0.0f, 0.0f, 0.0f, 1.0f};  // sp+192

        // 4013e0b0..4013e0c0: ACC = col0*v.x + col1*v.y + col2*v.z, then + col3*v.w into vf10,
        // stored back over sp+208.  The offset's w lane is 0 (memset), so col3 contributes 0.
        vec4f worldOffset = mat4_mul_vec4(col0, col1, col2, col3, load(offset));

        vec4f pos = load(deadPos);
        vec4f forwardPoint = vadd_xyz(pos, worldOffset);                        // 4013e0c8..d4
        vec4f backPoint = vmove_xyz(pos, vsub(pos, worldOffset));               // 4013e0dc..e8
        vec4f backPoint2 = vmove_xyz(backPoint, vsub(backPoint, worldOffset));  // 4013e0ec..f8

        // 4013e0fc `lh a3,880(s0)` is SIGNED 16-bit; 4013e10c `sll a3,a3,2`; 4013e114
        // `addu a3,v0,a3` with v0 = *(charClass + 0xE38).  [preview: +0x360 and +0xD74]
        int32_t idx = objObj->characterTypeGroups + objObj->characterType * 4;
        // sp+32 reaches ParentLayoutObj as a 32-bit geometry-pointer address: arena-backed.
        static thread_local const uintptr_t s_hitDead = ::kernel::ps2mem::createPartition(80, 0x10);
        uint8_t* const hitData = reinterpret_cast<uint8_t*>(s_hitDead);  // sp+32 (s1)
        int64_t hit = ::manager::ClipCollisionDirect(                    // 4013e110
            reinterpret_cast<int32_t*>(hitData), reinterpret_cast<float*>(&forwardPoint),
            reinterpret_cast<float*>(&backPoint2), idx);

        if (hit != 0) {                  // 4013e11c
            ::manager::ParentLayoutObj(  // 4013e124
                static_cast<int32_t>(reinterpret_cast<uintptr_t>(selfObj)),
                reinterpret_cast<::manager::GeometryPointer*>(s_hitDead));
        }
        ::manager::SetCharacterObjDemoCutFinishFlag(  // 4013e130
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(selfObj)), 1);
    }

    return 0;  // 4013e13c
}
