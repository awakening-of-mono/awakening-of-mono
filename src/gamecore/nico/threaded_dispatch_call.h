#pragma once
#include <cstdint>
#include "../../kernel/platform/coop_stream_backend.h"

// Unknown GAMECORE functions in 0x40128xxx range

namespace gamecore {
extern std::int64_t createScriptObj(uint32_t base, uint32_t p1, uint32_t type, uint32_t flags, int priority, int p5,
                                    std::uint64_t parent, int p7);
}

extern void initstage(uint64_t param1, uint64_t param2, uint64_t param3, uint64_t param4, uint64_t param5, int param6);

inline void unloadStageSegments(uint32_t segment);
inline void loadStageSegments2Slot(uint32_t segment);
namespace gamecore {
inline void loadStageSegments3Slot(uint32_t segment);
}
inline void loadStageSegments4Slot(uint32_t segment);

// Exact port of doubleDispatchCall (PREVIEW GAMECORE 0x40129C08)
// Name invented: not in the binary
// UPGRADED: coop -- while P2 streams, the segment reloads with the variation it was loaded with
// UPGRADED: mods -- doubleDispatchCall is hookable
inline void doubleDispatchCall(uint64_t param1) {
    AOM_MOD_HOOK(doubleDispatchCall, param1);
    const ::kernel::platform::coop::VariationScope variation(
        ::kernel::platform::coop::loadedVariation(0, static_cast<std::int32_t>(param1)));
    unloadStageSegments(static_cast<uint32_t>(param1));
    loadStageSegments4Slot(static_cast<uint32_t>(param1));
}

// Exact port of threadedDispatchCall (PREVIEW GAMECORE 0x40129C30)
// Name invented: not in the binary
// UPGRADED: mods -- threadedDispatchCall is hookable
inline void threadedDispatchCall(int32_t param1) {
    AOM_MOD_HOOK(threadedDispatchCall, param1);
    loadStageSegments2Slot(static_cast<uint32_t>(param1));

    uint64_t thread_id = static_cast<uint64_t>(::gamecore::createScriptObj(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::initiateStageLoad),
        static_cast<uint32_t>(param1), gcGlobal()->rootPtn, 0x1000u, 0, 1, static_cast<uintptr_t>(0), 0));
    ::kernel::isysAddGroupWithLinkParam(static_cast<int32_t>(static_cast<uint32_t>(thread_id)),
                                        static_cast<int>(cell::gamecore::stageStreamGroup), 0, 0);

    loadStageSegments4Slot(static_cast<uint32_t>(param1));
    ::gamecore::loadStageSegments3Slot(static_cast<uint32_t>(param1));
}

#include "../stage/seamless_stage.h"
// === end transitional wrapper ===
