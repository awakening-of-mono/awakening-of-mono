#pragma once

// Exact port of collisionObjectNotEqual (PREVIEW MANAGER 0x402A3BE8)
// Name invented: not in the binary
// UPGRADED: mods -- collisionObjectNotEqual is hookable
//   Simple inequality comparator for collision object pointers.
//   Returns true if two object pointers are different.
inline bool collisionObjectNotEqual(int64_t obj1, int64_t obj2) {
    AOM_MOD_HOOK(collisionObjectNotEqual, obj1, obj2);
    return obj1 != obj2;
}
