#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace manager {

// A row of an animation effect group (GetAnimationEffectDefByName, stride 8): a named effect. The track keeps the
// row and kickEffect -> ExecEff -> charaGeometryStepBridge resolves effectRef to the effect node it runs.
struct AnimationEffectDef {                     // guess
    ::kernel::ps2mem::BackRef<void> effectRef;  // guess
    std::uint32_t name;
};
static_assert(offsetof(AnimationEffectDef, effectRef) == 0x0);
static_assert(offsetof(AnimationEffectDef, name) == 0x4);
static_assert(sizeof(AnimationEffectDef) == 0x8);

// A row of an attribute-relation effect group (GetAttributeRelationEffectDefByName, stride 8): the anim resource
// node named nodeName is bound to the AnimationEffectDef that effectDefRef packs.
struct AttributeRelationEffectDef {                // guess
    std::uint32_t nodeName;                        // guess
    ::kernel::ps2mem::BackRef<void> effectDefRef;  // guess
};
static_assert(offsetof(AttributeRelationEffectDef, nodeName) == 0x0);
static_assert(offsetof(AttributeRelationEffectDef, effectDefRef) == 0x4);
static_assert(sizeof(AttributeRelationEffectDef) == 0x8);

}  // namespace manager
