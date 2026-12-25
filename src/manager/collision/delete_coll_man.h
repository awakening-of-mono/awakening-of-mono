#pragma once

// Exact port of DeleteCollMan (PREVIEW MANAGER 0x4026B290):
// UPGRADED: mods -- DeleteCollMan is hookable
inline int DeleteCollMan(int32_t collManPtr) {
    AOM_MOD_HOOK(DeleteCollMan, collManPtr);
    ::manager::FogColMan* const stateBase = ::manager::fogColMan();
    // Group IDs are addresses in BSS (passed to isysGroupForFirst as int32_t)
    constexpr int32_t COLL_MAN_GROUP = cell::manager::fogColGroupActive;     // stateBase + 0xA0
    constexpr int32_t INACTIVE_COLL_GROUP = cell::manager::fogColGroupPool;  // stateBase + 0x98

    int32_t objPtr = ::kernel::isysGroupForFirst(COLL_MAN_GROUP);
    // Host isysGroupForFirst returns objDataPtr directly (PS2's lw at offset 0 is already applied)
    int32_t currentObj = objPtr;

    while (objPtr != 0) {
        currentObj = objPtr;

        const uint32_t cur = static_cast<uint32_t>(currentObj);
        const bool isFogCol = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(cur)->type == ::kernel::kFogColObj;
        ::manager::FogColClass* const collManObj = isFogCol
                                                       ? &::kernel::ps2mem::ps2ptr<::manager::FogColObj>(cur)->fogCol20
                                                       : ::kernel::ps2mem::ps2ptr<::manager::FogColClass>(0u);
        const int32_t collMan = isFogCol ? static_cast<int32_t>(reinterpret_cast<uintptr_t>(collManObj)) : 0;

        if (collMan != 0 && collMan == collManPtr) {
            collManObj->flags = 0;

            // Move to inactive list
            isysAddGroupWithLinkParam(currentObj, INACTIVE_COLL_GROUP, 0, 0);

            // Remove from active list
            ::kernel::_isysDeleteGroup(currentObj, COLL_MAN_GROUP, 0);

            // Release iterator
            if (currentObj != 0) {
                ::kernel::isysGroupForExit(currentObj);
            }

            stateBase->flags |= ::manager::kFogColManRemoved;
            return 0;
        }

        // Continue iteration
        objPtr = ::kernel::isysGroupForNext(objPtr);
    }

    // Not found - still release iterator if needed
    if (currentObj != 0) {
        ::kernel::isysGroupForExit(currentObj);
    }

    stateBase->flags |= ::manager::kFogColManRemoved;
    return 0;
}
