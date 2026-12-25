#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of AIDebug_GetFirstObjOfMyGroup (PREVIEW GAMECORE 0x4018C800):
// UPGRADED: mods -- AIDebug_GetFirstObjOfMyGroup is hookable
static int AIDebug_GetFirstObjOfMyGroup() {
    AOM_MOD_HOOK(AIDebug_GetFirstObjOfMyGroup);
    return 0;
}

// Exact port of SetKiteAdvertiseStartFlag (RETAIL GAMECORE 0x4019A5F8)
// UPGRADED: mods -- SetKiteAdvertiseStartFlag is hookable
// All 3 instructions
static void SetKiteAdvertiseStartFlag(int32_t flag) {
    AOM_MOD_HOOK(SetKiteAdvertiseStartFlag, flag);
    kiteAdvertiseStartFlag() = flag;  // 4019a600
}

// Exact port of GetKiteAdvertiseStartFlag (RETAIL GAMECORE 0x4019A608)
// UPGRADED: mods -- GetKiteAdvertiseStartFlag is hookable
// All 3 instructions
static int32_t GetKiteAdvertiseStartFlag() {
    AOM_MOD_HOOK(GetKiteAdvertiseStartFlag);
    return kiteAdvertiseStartFlag();  // 4019a610
}

// Exact port of AIDebug_GetAnimalMode (PREVIEW GAMECORE 0x4018C808):
// UPGRADED: mods -- AIDebug_GetAnimalMode is hookable
static int AIDebug_GetAnimalMode() {
    AOM_MOD_HOOK(AIDebug_GetAnimalMode);
    return 0;
}

// Exact port of AIDebug_CheckPlayerParent (PREVIEW GAMECORE 0x4018C810)
// UPGRADED: mods -- AIDebug_CheckPlayerParent is hookable
static int AIDebug_CheckPlayerParent() {
    AOM_MOD_HOOK(AIDebug_CheckPlayerParent);
    return 0;
}

// Exact port of AIDebug_SetID (PREVIEW GAMECORE 0x4018C818).
// UPGRADED: mods -- AIDebug_SetID is hookable
static int AIDebug_SetID() {
    AOM_MOD_HOOK(AIDebug_SetID);
    return 0;
}

// Exact port of AIDebug_GetAnimalDispType (PREVIEW GAMECORE 0x4018C820) -- return 0;
// UPGRADED: mods -- AIDebug_GetAnimalDispType is hookable
static int AIDebug_GetAnimalDispType() {
    AOM_MOD_HOOK(AIDebug_GetAnimalDispType);
    return 0;
}

// Exact port of AIDebug_GetAnimalDispID (PREVIEW GAMECORE 0x4018C828).
// UPGRADED: mods -- AIDebug_GetAnimalDispID is hookable
static int AIDebug_GetAnimalDispID() {
    AOM_MOD_HOOK(AIDebug_GetAnimalDispID);
    return 0;
}

// Exact port of getDebugAnimalMode (PREVIEW GAMECORE 0x4018C830): `jr ra` +
// UPGRADED: mods -- getDebugAnimalMode is hookable
static int getDebugAnimalMode() {
    AOM_MOD_HOOK(getDebugAnimalMode);
    return 0;
}

// Exact port of getDebugAnimalDispType (PREVIEW GAMECORE 0x4018C838): `jr ra` + `daddu v0,zero,zero` — the
// UPGRADED: mods -- getDebugAnimalDispType is hookable
static int getDebugAnimalDispType() {
    AOM_MOD_HOOK(getDebugAnimalDispType);
    return 0;
}

// Exact port of getDebugAnimalDispID (PREVIEW GAMECORE 0x4018C840): `jr ra` +
// UPGRADED: mods -- getDebugAnimalDispID is hookable
static int getDebugAnimalDispID() {
    AOM_MOD_HOOK(getDebugAnimalDispID);
    return 0;
}

}  // namespace gamecore

#include "ai_util/ai_geometry_queries.h"

#include "../nico/nico_script_funcs.h"

#include "../boss/leo.h"
// === end transitional wrapper ===
