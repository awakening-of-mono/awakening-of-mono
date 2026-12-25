#pragma once
#include "scr_func_decls.h"

inline void setLoadingCheckFunc(std::uint32_t checkFunc, std::uint32_t checkParam);

namespace manager {
void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, std::uint8_t* obj, std::int32_t nodeId,
                                std::int32_t flags);
}

namespace gamecore {

// Exact port of SCRFuncSegmentLoadRequestByMyself (RETAIL GAMECORE 0x40219A78)
// UPGRADED: mods -- SCRFuncSegmentLoadRequestByMyself is hookable
inline void SCRFuncSegmentLoadRequestByMyself(void* selfObj, void* stageStrPtr) {
    AOM_MOD_HOOK(SCRFuncSegmentLoadRequestByMyself, selfObj, stageStrPtr);
    uint16_t alreadyRequested =
        stagemanager_checkstageAlreadyLoadRequestedByStrptr(reinterpret_cast<const uint32_t*>(stageStrPtr));
    if (alreadyRequested == 0) {
        stagemanager_loadstageByStrptrWithTargetObjectAreaCenter(
            static_cast<const uint32_t*>(stageStrPtr), static_cast<uint64_t>(reinterpret_cast<uintptr_t>(selfObj)));
    }
}

// Exact port of SCRFuncSegmentLoadWait (PREVIEW GAMECORE 0x401F7E78):
// UPGRADED: mods -- SCRFuncSegmentLoadWait is hookable
inline void SCRFuncSegmentLoadWait(void* stageStrPtr) {
    AOM_MOD_HOOK(SCRFuncSegmentLoadWait, stageStrPtr);
    uint16_t alreadyRequested =
        stagemanager_checkstageAlreadyLoadRequestedByStrptr(reinterpret_cast<const uint32_t*>(stageStrPtr));
    if (alreadyRequested == 0) {
        // 401f7ea8 `j setLoadingCheckFunc` with a1 = s0 = the incoming t2 (401f7e9c
        // `daddu a1,s0,zero`): a 32-bit register, stored by the callee with `sw` into the
        // uint32_t cell 0x4020A3B0.  `::`-qualified because the one body is at global scope.
        ::setLoadingCheckFunc(
            ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::stagemanager_checkstageAlreadyLoadRequestedByStrptr),
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stageStrPtr)));
    }
}

inline void stagemanager_changeSegmentVariation(int variation);

uint32_t stagemanager_getSegmentVariation();

inline uint32_t stagemanager_getSegmentVariation();
// Exact port of SCRFuncChangeSegmentVariation (PREVIEW GAMECORE 0x401F7F50).  WHOLE FUNCTION, 12 instructions:
// UPGRADED: mods -- SCRFuncChangeSegmentVariation is hookable
inline void SCRFuncChangeSegmentVariation(void* obj, int segVariation) {
    AOM_MOD_HOOK(SCRFuncChangeSegmentVariation, obj, segVariation);

    if (segVariation != stagemanager_getSegmentVariation()) {
        stagemanager_changeSegmentVariation(segVariation);  // 401f7f74 TAIL CALL
    }
}

}  // namespace gamecore
