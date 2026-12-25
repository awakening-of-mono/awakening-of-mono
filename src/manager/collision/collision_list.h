#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace manager {

// Forward declarations for collision helper functions

// Collision list structures (inferred from usage)
struct CollisionListEntry {
    void* collisionObj;        // +0x00
    uint32_t triangleIdFlags;  // +0x04
};

struct CollisionListNode {
    CollisionListNode* next;   // +0x00
    CollisionListNode* prev;   // +0x04
    CollisionListEntry* data;  // +0x08
};

struct CollisionList {
    int32_t count;                // +0x00
    int32_t capacity;             // +0x04
    CollisionListEntry* entries;  // +0x08
    CollisionListNode* nodes;     // +0x0c
};

// Forward declaration for KERNEL free function


}  // namespace manager
