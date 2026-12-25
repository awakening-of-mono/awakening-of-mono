#pragma once
#include "scr_condition_decls.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"

namespace gamecore {

// Exact port of setSCRAttainRange (RETAIL GAMECORE 0x4021CEE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401FAE88 -- degrees to radians is x * 0x3C8EFA35 (was x * pi / 180)
// UPGRADED: mods -- setSCRAttainRange is hookable
inline void setSCRAttainRange(uint64_t pathWorkAddr, uint32_t* rangeRef) {
    AOM_MOD_HOOK(setSCRAttainRange, pathWorkAddr, rangeRef);
    // Decode NICO object pointer from packed param
    int sheet = 0;
    uint32_t relOffset = *rangeRef & ::kernel::ps2mem::kBackRefOffsetMask;
    if (relOffset != 0) {
        sheet = *reinterpret_cast<int*>(reinterpret_cast<char*>(rangeRef) - relOffset);
    }

    uint32_t* rangeRecord = nullptr;
    if ((sheet != 0) && (static_cast<uint32_t>(sheet) != DldSysUndefSymbol)) {
        int objBase = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->dataAdrs);
        int objFields = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(sheet))->type->recordSize);
        uint32_t fieldIdx = (*rangeRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        rangeRecord = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(objBase + fieldIdx * objFields));
    }

    if (rangeRecord != nullptr) {
        // Build 32-byte attain range struct on stack
        uint32_t stack_struct[8];
        stack_struct[0] = rangeRecord[0];  // pos.x
        stack_struct[1] = rangeRecord[1];  // pos.y
        stack_struct[2] = rangeRecord[2];  // pos.z
        stack_struct[3] = 0x3f800000;      // w = 1.0f
        stack_struct[4] = rangeRecord[3];  // dir.x
        stack_struct[5] = rangeRecord[4];  // dir.y
        // stack_struct[6] = angle converted from degrees to radians
        float degToRad = *reinterpret_cast<float*>(&rangeRecord[5]) * 0x1.1df46ap-6f;  // 0x3C8EFA35
        stack_struct[6] = *reinterpret_cast<uint32_t*>(&degToRad);
        stack_struct[7] = rangeRecord[6];  // flag

        setAttainRangeStruct(static_cast<int>(pathWorkAddr), reinterpret_cast<uint64_t*>(stack_struct));
    }
}

// Exact port of SCRConditionSendDamageToCollisionObject (RETAIL GAMECORE 0x40140B28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013B848 -- character class offsets; the angle becomes radians by one multiply by pi/180
// UPGRADED: mods -- SCRConditionSendDamageToCollisionObject is hookable
inline int SCRConditionSendDamageToCollisionObject(void* scriptObj, float angleParam, int32_t expectedMask,
                                                   int32_t maskValue) {
    AOM_MOD_HOOK(SCRConditionSendDamageToCollisionObject, scriptObj, angleParam, expectedMask, maskValue);
    using namespace vu0;

    ::manager::CharacterClass* work = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(scriptObj)));
    ::manager::CharacterClass* workData = work;

    uint32_t* listPtr = reinterpret_cast<uint32_t*>(&workData->keepColHit);
    if (*listPtr == 0) {
        return 0;
    }

    // Get first element of linked list
    void* listEntry = reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(
        ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<uint8_t*>(&workData->keepColHitObject)))));
    uint64_t* entryData = reinterpret_cast<uint64_t*>(listEntry);
    uint64_t bitField = entryData[0];

    // Check mask/value match
    bool match = false;
    if (expectedMask == -1) {
        match = true;
    } else {
        if (maskValue == -1) {
            match = ((bitField & expectedMask) != 0);
        } else {
            match = ((bitField & expectedMask) == static_cast<uint64_t>(maskValue));
        }
    }

    if (!match) {
        return 0;
    }

    ::manager::LayoutClass* playerObj = ::manager::GetLayoutClass(static_cast<uint8_t*>(scriptObj));
    ::manager::LayoutClass* playerData = playerObj;

    const vec4f fwd =
        quat_axis_z(load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(playerData->quatPtr.addr))));

    // +0x134 is a 4-byte PS2 pointer field (`lw`).
    const vec4f playerPos =
        load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(playerData->posPtr.addr)));
    const vec4f targetPos = load(workData->keepColHitPos);
    const vec4f toTarget = normalize3(vsub(targetPos, playerPos));

    const float cosThreshold = ::kernel::iosGetCosf(ps2_fmul(angleParam, 0x1.1DF46Ap-6f));  // 0x3C8EFA35

    // vaddabc.x.x / vmaddabc.x.y / vmaddbc.x.z with vf7.x = 1.0.
    const vec4f dotVec = vmul(fwd, toTarget);
    const float dotResult =
        detail_vu0::vuMadd(detail_vu0::vuMadd(detail_vu0::vuAdd(VF00.x, dotVec.x), 1.0f, dotVec.y), 1.0f, dotVec.z);

    // 0x40140C74 c.olt.s f0,f1 with f0 = the cosine: the body runs iff cos(angle) < dot.
    if (cosThreshold < dotResult) {
        // sp+32 in the binary; 16-aligned in the arena because the callee stores a quadword at +16.
        static thread_local const std::uintptr_t s_damageInfo =
            ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 96, 0x10);
        uint8_t* const damageInfo = reinterpret_cast<uint8_t*>(s_damageInfo);
        ::manager::MakeGeometryPointerCollisionInfo(0.0f, 0.0f,
                                                    reinterpret_cast<::manager::GeometryPointer*>(  // f12, f13
                                                        reinterpret_cast<uint32_t*>(damageInfo)),   // a0
                                                    &workData->keepColHitPos[0],                    // a1
                                                    &workData->keepColHitObject);                   // a2

        // Get collision object ID
        uint32_t* collisionIdPtr = reinterpret_cast<uint32_t*>(&workData->keepColHitObject);
        uint32_t collisionId = *collisionIdPtr;

        // f12 = f20, cleared by 0x40140C7C mtc1 zero,f20.
        ::manager::SendCharaAttackMsg(0.0f, static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(scriptObj)),
                                      static_cast<std::int32_t>(collisionId),
                                      reinterpret_cast<::manager::GeometryPointer*>(damageInfo),
                                      ::manager::kDamageWeaponNone);

        return 1;
    }

    return 0;
}
}  // namespace gamecore
