#pragma once
// Exact port of GlobalLightConsistencyWorkGrp (PREVIEW MANAGER 0x40275750):

#include <cstdint>

extern "C" inline void initGlobalLightConsistencyWork(int32_t lightClass);

namespace manager {

inline void updateType25ObjectList() {
    bool changed = false;

    intptr_t lightColManAddr = static_cast<intptr_t>(static_cast<uint32_t>(GetLightColMan()));
    if (lightColManAddr == 0)
        return;  // s3 is used for dereferencing, guard
    ::manager::LightColMan* const lightColMan =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(lightColManAddr));

    // Setup list head pointer (s4 = s3 + 0x518)
    intptr_t groupHead = static_cast<intptr_t>(reinterpret_cast<std::uintptr_t>(&lightColMan->globalLightGroup518));

    // Get first node from linked list (s1 = isysGroupForFirst(s4, 0))
    intptr_t iter =
        static_cast<intptr_t>(static_cast<uint32_t>(::kernel::isysGroupForFirst(static_cast<int32_t>(groupHead))));
    if (iter == 0)
        return;

    // Constant masks
    constexpr int32_t kFlagsMask_0600 = 0x0600;   // bits 9-10
    constexpr int32_t kFlagsMask_003C = 0x003C;   // bits 2-5
    constexpr int32_t kFlags_Set16 = 0x00010000;  // bit 16
    constexpr int32_t kFlags_Chk17 = 0x00020000;  // bit 17
    constexpr int32_t kTarget0600 = 0x0600;       // s8

    // 400c57b4 / 400c5874 lw s2,0(s1): node->obj, folded into the host iterator
    intptr_t curObj = iter;

    while (iter != 0) {
        ::manager::GlobalLightClass* const s0Obj =
            (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(curObj))->type ==
             ::kernel::kGlobalLightObj)
                ? &::kernel::ps2mem::ps2ptr<::manager::GlobalLightObj>(static_cast<std::uint32_t>(curObj))
                       ->globalLight20
                : nullptr;

        // Load flags from object (or class) at offset 0x110
        if (s0Obj != nullptr) {
            int32_t flags = static_cast<int32_t>(s0Obj->flags);
            int32_t v0_and3C = flags & kFlagsMask_003C;   // bits 2-5
            int32_t v1_and600 = flags & kFlagsMask_0600;  // bits 9-10

            bool didDispatch = false;

            // If bits 9-10 == 0x600 AND bits 2-5 != 0: dispatch events
            if (v1_and600 == kTarget0600 && v0_and3C != 0) {
                ::kernel::isysAddGroupWithLinkParam(
                    static_cast<int32_t>(curObj),
                    static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&lightColMan->globalLightActiveGroup)), 0, 0);
                ::kernel::_isysDeleteGroup(static_cast<int32_t>(curObj), static_cast<int32_t>(groupHead), 0);
                didDispatch = true;
            }

            if (didDispatch) {
                // Reload flags (may have been modified by dispatch)
                int32_t flags2 = static_cast<int32_t>(s0Obj->flags);
                int32_t flags_or = flags2 | kFlags_Set16;   // set bit 16
                int32_t flags_and = flags2 & kFlags_Chk17;  // check bit 17

                if (flags_and == 0) {
                    // Bit 17 not set: set bit 16, call update if +0x120 >= 2
                    int32_t val120 = s0Obj->distantLightNum;
                    changed = true;
                    if (val120 >= 2) {
                        s0Obj->flags = static_cast<uint32_t>(flags_or);
                        ::initGlobalLightConsistencyWork(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(s0Obj)));
                    }
                } else {
                    // Bit 17 is set: call update if +0x120 >= 2
                    int32_t val120 = s0Obj->distantLightNum;
                    if (val120 >= 2) {
                        ::initGlobalLightConsistencyWork(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(s0Obj)));
                    }
                }
            }
        }

        // Get next node in linked list
        iter = static_cast<intptr_t>(static_cast<uint32_t>(::kernel::isysGroupForNext(static_cast<int32_t>(iter))));
        if (iter != 0) {
            curObj = iter;
        }
    }

    // Release last object if non-null
    if (curObj != 0) {
        ::kernel::isysGroupForExit(static_cast<int32_t>(curObj));
    }

    // Set changed flag at s3[0x52C] |= 1 if anything was modified
    if (changed) {
        lightColMan->dirtyFlags |= ::manager::kLightColGlobalAdded;
    }
}

}  // namespace manager
