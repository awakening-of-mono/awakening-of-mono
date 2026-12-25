#pragma once

inline int32_t GetLightColMan();
// Exact port of ForceDelGlobalLighObj (PREVIEW MANAGER 0x402760A8)
// UPGRADED: mods -- ForceDelGlobalLighObj is hookable
inline void ForceDelGlobalLighObj(uint8_t* obj) {
    AOM_MOD_HOOK(ForceDelGlobalLighObj, obj);
    ::manager::LightColMan* const lightColMan =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(GetLightColMan()));

    ::manager::GlobalLightClass* const glc =
        (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kGlobalLightObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::GlobalLightObj>(
                   static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj)))
                   ->globalLight20
            : ::kernel::ps2mem::ps2ptr<::manager::GlobalLightClass>(0u);
    glc->flags = 0;
    for (int32_t i = 2; i >= 0; i--) {
        glc->slots[i].flags = 0;
    }

    isysAddGroupWithLinkParam(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
                              static_cast<int32_t>(reinterpret_cast<uintptr_t>(&lightColMan->globalLightFreeGroup)), 0,
                              0);

    ::kernel::_isysDeleteGroup(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
                               static_cast<int32_t>(reinterpret_cast<uintptr_t>(&lightColMan->globalLightActiveGroup)),
                               0);
}
