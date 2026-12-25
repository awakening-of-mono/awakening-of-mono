#pragma once
// Pure body fragment - namespace / includes provided by collision_and_character/character_collision.h.

// Exact port of CollisionObjectJudgeCallbackExceptPluralObj (PREVIEW MANAGER 0x402a3260):
//   Searches for value in int32_t array. Array format: [count, val1, val2, ...].
//   Returns 1 if value not found or count <= 0, returns 0 if found.
int32_t CollisionObjectJudgeCallbackExceptPluralObj(
    void* objPtr,
    void*
        exceptListPtr);
