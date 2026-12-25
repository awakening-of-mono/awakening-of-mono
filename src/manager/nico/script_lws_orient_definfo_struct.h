#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"

// What GetScriptLwsOrientDefinfo returns (RETAIL) and ScriptLwsOriClass::definfo points at: the kind-0x17 object
// +0x20, to the end of the 0x80 object CreateScriptLwsOrientDefObj makes.
namespace manager {

// One entry of the array at ScriptLwsOrientDefinfo::optionNodes: `arr += 0xC`. initType17ResourceBindings fills it from
// the resource node rows: +4 the node type, +8 what the type's *ByName lookup returned, +0 set for a looping particle,
// an eternal wind or a camera region.
struct ScriptLwsOriOptionNode {  // guess
    std::int32_t persistent;     // guess
    std::int32_t type;           // guess
    std::uint32_t resource;      // guess
};
static_assert(offsetof(ScriptLwsOriOptionNode, persistent) == 0x0);
static_assert(offsetof(ScriptLwsOriOptionNode, type) == 0x4);
static_assert(offsetof(ScriptLwsOriOptionNode, resource) == 0x8);
static_assert(sizeof(ScriptLwsOriOptionNode) == 0xC);

struct ScriptLwsOrientDefinfo {
    float rootPosition[4];  // guess
    float unused_10[4];     // InitLwsOrientObj sets (0,0,0,1); never read
    float rootQuaternion[4];     // guess
    std::int32_t nodeCount;      // guess
    std::int32_t hasOptionNode;  // guess
    float unused_defFloat12C;    // InitLwsOrientObj copies the def +0x12C; never read
    std::uint8_t pad3C[0x18];
    std::uint32_t optionNodes;  // count x ScriptLwsOriOptionNode, allocated by the kind-0x17 init  // guess
    std::uint8_t pad58[0x08];
};
static_assert(offsetof(ScriptLwsOrientDefinfo, rootPosition) == 0x00);
static_assert(offsetof(ScriptLwsOrientDefinfo, unused_10) == 0x10);
static_assert(offsetof(ScriptLwsOrientDefinfo, rootQuaternion) == 0x20);
static_assert(offsetof(ScriptLwsOrientDefinfo, nodeCount) == 0x30);
static_assert(offsetof(ScriptLwsOrientDefinfo, hasOptionNode) == 0x34);
static_assert(offsetof(ScriptLwsOrientDefinfo, unused_defFloat12C) == 0x38);
static_assert(offsetof(ScriptLwsOrientDefinfo, pad3C) == 0x3C);
static_assert(offsetof(ScriptLwsOrientDefinfo, optionNodes) == 0x54);
static_assert(offsetof(ScriptLwsOrientDefinfo, pad58) == 0x58);
static_assert(sizeof(ScriptLwsOrientDefinfo) == 0x60);

// Kind 0x17: CreateScriptLwsOrientDefObj makes 0x80-byte objects; GetScriptLwsOrientDefinfo returns +0x20.
struct ScriptLwsOrientDefObj {
    ::kernel::IsysObj header;
    std::uint8_t pad1C[0x4];
    ScriptLwsOrientDefinfo definfo20;
};
static_assert(offsetof(ScriptLwsOrientDefObj, header) == 0x0);
static_assert(offsetof(ScriptLwsOrientDefObj, definfo20) == 0x20);
static_assert(sizeof(ScriptLwsOrientDefObj) == 0x80);

// The three words initLwsOriDefSegElement builds for CreateScriptLwsOrientDefObj (its a2): the AnimObjDef's resource
// object, the LwsOriDefSegNode and the ScriptLwsorientObjDef.
struct ScriptLwsOrientDefCreateArgs {  // guess
    std::uint32_t resourceObj;         // guess
    std::uint32_t segNode;             // guess
    std::uint32_t segDef;              // guess
};
static_assert(offsetof(ScriptLwsOrientDefCreateArgs, resourceObj) == 0x0);
static_assert(offsetof(ScriptLwsOrientDefCreateArgs, segNode) == 0x4);
static_assert(offsetof(ScriptLwsOrientDefCreateArgs, segDef) == 0x8);
static_assert(sizeof(ScriptLwsOrientDefCreateArgs) == 0xC);

}  // namespace manager
