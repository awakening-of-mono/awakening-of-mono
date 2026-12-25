#pragma once

// Exact port of IsNonISysObjTypeRes (PREVIEW MANAGER 0x40288E30):
// UPGRADED: mods -- IsNonISysObjTypeRes is hookable
inline bool IsNonISysObjTypeRes(int32_t type) {
    AOM_MOD_HOOK(IsNonISysObjTypeRes, type);
    return (type > 0xe && (type < 0x1d || (type > 0x1f && type < 0x24)));
}
