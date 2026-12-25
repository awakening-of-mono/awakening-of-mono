#pragma once

// Exact port of CopyMultiQuaternionFromMotionRotElem (PREVIEW MANAGER 0x40239F50):
// UPGRADED: mods -- CopyMultiQuaternionFromMotionRotElem is hookable
//   Normalizes an array of quaternions (count elements, stride 16 bytes).
//   For each: dot4(q,q) → length² → 1/sqrt → scale.
inline void CopyMultiQuaternionFromMotionRotElem(float* dst, const float* src, int32_t count) {
    AOM_MOD_HOOK(CopyMultiQuaternionFromMotionRotElem, dst, src, count);
    for (int32_t i = 0; i < count; i++) {
        const float* s = &src[i * 4];
        float* d = &dst[i * 4];
        float lenSq = s[0] * s[0] + s[1] * s[1] + s[2] * s[2] + s[3] * s[3];
        float inv = (lenSq > 0.0f) ? ::vu0::vrsqrt(1.0f, lenSq) : 0.0f;
        d[0] = s[0] * inv;
        d[1] = s[1] * inv;
        d[2] = s[2] * inv;
        d[3] = s[3] * inv;
    }
}
