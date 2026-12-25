#pragma once

// Exact port of collisionObjectJudgeExceptOneObj (PREVIEW GAMECORE 0x401AF3D8), unnamed FUN_401af3d8
// Name invented: not in the binary
// ClipCollisionDirectCallBack's object filter from computeScalarLerpNormalizeChain (t0 at
// 0x401ACE14): `xor v0,a0,a1 ; jr ra ; sltu v0,zero,v0`.
inline uint32_t collisionObjectJudgeExceptOneObj(uint32_t obj, uint32_t userArg) {
    return (obj ^ userArg) != 0 ? 1u : 0u;
}
