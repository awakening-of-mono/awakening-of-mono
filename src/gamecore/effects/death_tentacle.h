#pragma once
#include <cstdint>
#include <cstring>

#include "../../kernel/memory/ps2_memory.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "death_tentacle_work_struct.h"

namespace manager {
inline int32_t createScriptObj(int32_t p1, int32_t p2, int32_t pool, int32_t paramData, int32_t extraSize, int32_t p6,
                               int32_t p7, int32_t p8);
inline void SetScriptObjDeleteCallBackFunc(uint8_t* scriptObj, uint32_t func, uint32_t data);
inline void setScriptObjArgument(uint8_t* scriptObj, int32_t arg);
}

namespace gamecore {

inline uint32_t effectGetDamageWork(uint32_t* outWorkPtr);                      // 0x40148020
inline void GAMEUTIL_set_auto_get_flag_boss_interest_position(int32_t flag);    // 0x40109270
inline void GAMEUTIL_set_custom_boss_interest_position(const float* position);  // 0x40109280

// Exact port of CreateDeathTentacle (RETAIL GAMECORE 0x4014A4B0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40144948 -- a 0x2000 stack, and a successful create clears the failure cell 0x4022D398
inline void CreateDeathTentacle(uint32_t ownerObj) {
    using u32 = std::uint32_t;

    alignas(8) u32 sp0[2];    // sp+0, copied to +0x4C as one doubleword
    u32 damageWorkArea = 0u;  // sp+16, effectGetDamageWork's out-cell

    std::int32_t remaining = 202;
    u32 count = 1u;
    do {
        remaining -= 58;
        ++count;
    } while (60 < remaining);
    sp0[1] = count;
    sp0[0] = 0u;

    const u32 damage = ::gamecore::effectGetDamageWork(&damageWorkArea);
    const std::int32_t obj = ::manager::createScriptObj(
        static_cast<std::int32_t>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::gamecore::jumpToRunDeathTentacleChain)),  // 4014a514
        0,
        static_cast<std::int32_t>(::kernel::rootPtn),  // rootPtn
        0x2000, 0x26A, 8, static_cast<std::int32_t>(ownerObj), 0);
    if (obj == 0) {
        deathTentaclePending() = 1u;
        return;
    }
    deathTentaclePending() = 0u;  // 4014a55c
    std::uint8_t* const objP = ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<u32>(obj));
    const ::kernel::Partition pool =
        static_cast<::kernel::Partition>(reinterpret_cast<::kernel::IsysObj*>(objP)->partition);
    ::gamecore::DeathTentacleWork* const tentacle =
        static_cast<::gamecore::DeathTentacleWork*>(::kernel::iosMallocAlign(pool, 96, 16));
    const u32 sub = static_cast<u32>(reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(pool, 404, 16)));
    tentacle->pointFade.addr = sub;
    tentacle->ribbonPathTable.addr = 0u;
    tentacle->maxNodeCount = 10;
    tentacle->pointCount = 101;
    tentacle->damagePointCount = static_cast<std::int32_t>(damage);
    tentacle->ownerObj = static_cast<std::int32_t>(ownerObj);
    tentacle->nodeCount = 0;
    tentacle->ribbonNodeCount = 0;
    std::memcpy(&tentacle->meshNodePriorityAdd, sp0, 8);
    tentacle->headNode.addr = 0u;
    tentacle->damagePoints = static_cast<std::int32_t>(damageWorkArea);
    tentacle->chainReady = 0;

    ::manager::LayoutClass* const layout =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<u32>(reinterpret_cast<uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(ownerObj))))));
    const std::uint8_t* const pos = ::kernel::ps2mem::ps2ptr<std::uint8_t>(layout->posPtr.addr);
    std::memcpy(tentacle->interestPos, pos, 16);
    std::memcpy(tentacle->originPos, pos, 16);
    const u32 s0Word = static_cast<u32>(reinterpret_cast<std::uintptr_t>(tentacle));
    ::manager::SetScriptObjDeleteCallBackFunc(
        objP, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::enableAutoGetBossInterestPos),
        s0Word);
    ::manager::setScriptObjArgument(objP, static_cast<std::int32_t>(s0Word));
    ::gamecore::GAMEUTIL_set_auto_get_flag_boss_interest_position(0);
    ::gamecore::GAMEUTIL_set_custom_boss_interest_position(tentacle->interestPos);
}

}  // namespace gamecore
