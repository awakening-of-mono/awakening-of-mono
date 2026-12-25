#pragma once
#include <cstdint>

namespace gamecore {
struct ExpressionWork;
}

void buildPlayerExpressionType25(float yaw, float pitch, float yawScale, float pitchScale,
                                 ::gamecore::ExpressionWork* base);

namespace gamecore {

// Exact port of mainThreadDispatchTrampoline (PREVIEW GAMECORE 0x401827D0)
// Name invented: not in the binary
// UPGRADED: mods -- mainThreadDispatchTrampoline is hookable

inline void mainThreadDispatchTrampoline(float yaw, float pitch, float yawScale, float pitchScale,
                                         ::gamecore::ExpressionWork* expressionWork) {
    AOM_MOD_HOOK(mainThreadDispatchTrampoline, yaw, pitch, yawScale, pitchScale, expressionWork);
    ::buildPlayerExpressionType25(yaw, pitch, yawScale, pitchScale,
                                  expressionWork);  // 401827dc: j 0x40181190 (tail call)
}

}  // namespace gamecore
