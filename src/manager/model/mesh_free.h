#pragma once

namespace manager {

// Exact port of meshObjectFree (PREVIEW MANAGER 0x4021E680)
// UPGRADED: mods -- meshObjectFree is hookable
inline void meshObjectFree(int32_t meshObj) {
    AOM_MOD_HOOK(meshObjectFree, meshObj);
    ::kernel::isysRequestDeleteObj(meshObj);  // 4006E68C j 0x40019ac8
}

// Exact port of meshInstanceFree (PREVIEW MANAGER 0x4021E588)
// UPGRADED: mods -- meshInstanceFree is hookable
inline void meshInstanceFree(void* instance) {
    AOM_MOD_HOOK(meshInstanceFree, instance);
    ::kernel::iosFree(instance);  // 4006E594 j 0x40003b38
}

}  // namespace manager
