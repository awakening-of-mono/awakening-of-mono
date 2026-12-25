#pragma once

// Exact port of ExchangeLWVector (PREVIEW MANAGER 0x402afaf0):
// UPGRADED: mods -- ExchangeLWVector is hookable
inline void ExchangeLWVector(float* out, const float* in) {
    AOM_MOD_HOOK(ExchangeLWVector, out, in);
    out[0] = -in[0];  // negate X
    out[1] = in[1];   // keep Y (negated then negated again)
    out[2] = -in[2];  // negate Z
    out[3] = in[3];
}

// Exact port of IsOppositePlaneLine (PREVIEW MANAGER 0x402AE910):
// UPGRADED: mods -- IsOppositePlaneLine is hookable
inline bool IsOppositePlaneLine(const float* plane, const float* p2, const float* p3) {
    AOM_MOD_HOOK(IsOppositePlaneLine, plane, p2, p3);
    float dx = p3[0] - p2[0], dy = p3[1] - p2[1], dz = p3[2] - p2[2];
    float dot = plane[0] * dx + plane[1] * dy + plane[2] * dz;
    return dot < 0.0f;
}
