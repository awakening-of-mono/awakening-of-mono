#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace manager {

// One node of an LWS-orient segment element's table: deleteLwsOriDefSeg steps by 0x2C.
struct LwsOriDefSegNode {
    std::uint8_t pad00[0x28];
    std::int32_t defObj;  // guess
};
static_assert(offsetof(LwsOriDefSegNode, defObj) == 0x28);
static_assert(sizeof(LwsOriDefSegNode) == 0x2C);

// One element of an LWS-orient segment: initLwsOriDefSeg and deleteLwsOriDefSeg step by 0x18.
struct ScriptLwsorientObjDef {
    std::uint8_t pad00[0x4];
    ::kernel::ps2mem::BackRef<void>
        kindRecRef;  // CreateScriptAnimationObj reads the resolved record's +4 kind  // guess
    ::kernel::ps2mem::BackRef<void> ref08;
    float unused_0C;                           // halved into LwsOrientDef::unused_12C, which nothing reads
    ::kernel::ps2mem::BackRef<void> nodesRef;  // guess
    std::uint32_t flags;                       // bit 1: updateObjectGeo's collisionLatch  // guess
};
static_assert(offsetof(ScriptLwsorientObjDef, kindRecRef) == 0x4);
static_assert(offsetof(ScriptLwsorientObjDef, ref08) == 0x8);
static_assert(offsetof(ScriptLwsorientObjDef, unused_0C) == 0xC);
static_assert(offsetof(ScriptLwsorientObjDef, nodesRef) == 0x10);
static_assert(offsetof(ScriptLwsorientObjDef, flags) == 0x14);
static_assert(sizeof(ScriptLwsorientObjDef) == 0x18);

}  // namespace manager
