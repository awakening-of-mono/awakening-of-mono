#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of getStatusMode (PREVIEW GAMECORE 0x40107000).
// UPGRADED: mods -- getStatusMode is hookable
inline int* getStatusMode() {
    AOM_MOD_HOOK(getStatusMode);
    return reinterpret_cast<int*>(&::statusMode());
}

// Exact port of getDispCollisionPerfFlag (PREVIEW GAMECORE 0x40107010).
// UPGRADED: mods -- getDispCollisionPerfFlag is hookable
inline int* getDispCollisionPerfFlag() {
    AOM_MOD_HOOK(getDispCollisionPerfFlag);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::gamecore::dispCollisionPerfFlag));
}

// Exact port of getPrintfPerfWarning (PREVIEW GAMECORE 0x40107020).
// UPGRADED: mods -- getPrintfPerfWarning is hookable
inline int* getPrintfPerfWarning() {
    AOM_MOD_HOOK(getPrintfPerfWarning);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::gamecore::printfPerfWarning));
}

// Exact port of ResetObject (PREVIEW GAMECORE 0x40107030).
// UPGRADED: mods -- ResetObject is hookable
inline void ResetObject(uint64_t obj) {
    AOM_MOD_HOOK(ResetObject, obj);
    const int32_t objAddr = static_cast<int32_t>(static_cast<uint32_t>(obj));
    ::manager::ForceUnparentLayoutObj(objAddr);       // 0x4010703c (a0 = incoming obj)
    ::manager::CallLayoutObjDebugResetFunc(objAddr);  // 0x40107044 (a0 = s0 = obj)
    ::gamecore::initLayoutCharObj(                    // 0x40107058 tail call, a0 = s0 = obj
        reinterpret_cast<int*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))), 0);
}

// Exact port of getCollisionDispMode (PREVIEW GAMECORE 0x40107070)
// UPGRADED: mods -- getCollisionDispMode is hookable
inline int* getCollisionDispMode() {
    AOM_MOD_HOOK(getCollisionDispMode);
    return &collisionDispMode();
}

// Exact port of getPlayerPowerDisp (PREVIEW GAMECORE 0x40107090).
// UPGRADED: mods -- getPlayerPowerDisp is hookable
inline int* getPlayerPowerDisp() {
    AOM_MOD_HOOK(getPlayerPowerDisp);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::gamecore::playerPowerDisp));
}

// Exact port of getPlayerPowerMax (PREVIEW GAMECORE 0x401070A0).
// UPGRADED: mods -- getPlayerPowerMax is hookable
inline int* getPlayerPowerMax() {
    AOM_MOD_HOOK(getPlayerPowerMax);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::gamecore::playerPowerMax));
}

// Exact port of getGripCalcCancelMode (PREVIEW GAMECORE 0x401070B0).
// UPGRADED: mods -- getGripCalcCancelMode is hookable
inline int* getGripCalcCancelMode() {
    AOM_MOD_HOOK(getGripCalcCancelMode);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::gamecore::gripCalcCancelMode));
}

// Exact port of getSnapShotSize (PREVIEW GAMECORE 0x40107218)
// UPGRADED: mods -- getSnapShotSize is hookable
inline int* getSnapShotSize() {
    AOM_MOD_HOOK(getSnapShotSize);
    return &snapShotSize();
}

// Exact port of getSnapShotFormat (PREVIEW GAMECORE 0x40107228)
// UPGRADED: mods -- getSnapShotFormat is hookable
inline int* getSnapShotFormat() {
    AOM_MOD_HOOK(getSnapShotFormat);
    return &snapShotFormat();
}

int gcCreateScriptObj(void* entry, void* parent, int stackSize, int workSize, int unused, int priority, void* ctx);
}  // namespace gamecore
namespace manager {
void DEBUG_set_update_position_method_pointer(void* func);
}
namespace gamecore {

// Exact port of createDebugSubThreads (RETAIL GAMECORE 0x40107D68)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40107480 -- stacks 0x2000 and 0x1000 (preview 0x4000 each)
// UPGRADED: mods -- createDebugSubThreads is hookable
inline void createDebugSubThreads() {
    AOM_MOD_HOOK(createDebugSubThreads);
    static constexpr std::uintptr_t kRootPtn = ::kernel::rootPtn;

    gcCreateScriptObj(::kernel::ps2mem::ps2ptr<void>(
                          ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::st_geodebug)),
                      nullptr, static_cast<int>(kRootPtn), 0x2000, 0, 8,
                      ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStGeodebug)));

    gcCreateScriptObj(::kernel::ps2mem::ps2ptr<void>(::kernel::name_registry::handleOf(
                          ::kernel::name_registry::fn::gamecore::debugCollisionDisplayMainLoop)),
                      nullptr, static_cast<int>(kRootPtn), 0x1000, 0, 8,
                      ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strToolTaskTest)));

    ::manager::DEBUG_set_update_position_method_pointer(reinterpret_cast<void*>(static_cast<std::uintptr_t>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::DebugGlobalMoveWith2ndController))));
}

// Exact port of getDispGpsMarker (PREVIEW GAMECORE 0x40107460)
// UPGRADED: mods -- getDispGpsMarker is hookable
inline int* getDispGpsMarker() {
    AOM_MOD_HOOK(getDispGpsMarker);
    return &dispGpsMarker();
}

// Exact port of getGpsGridWidth (PREVIEW GAMECORE 0x40107470)
// UPGRADED: mods -- getGpsGridWidth is hookable
inline int* getGpsGridWidth() {
    AOM_MOD_HOOK(getGpsGridWidth);
    return reinterpret_cast<int*>(&gpsGridWidth());
}

}  // namespace gamecore
