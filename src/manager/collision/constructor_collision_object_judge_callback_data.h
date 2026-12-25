#pragma once

// Exact port of ConstructorCollisionObjectJudgeCallbackData (PREVIEW MANAGER 0x402A3228):
// UPGRADED: mods -- ConstructorCollisionObjectJudgeCallbackData is hookable
inline void ConstructorCollisionObjectJudgeCallbackData(uint32_t* data) {
    AOM_MOD_HOOK(ConstructorCollisionObjectJudgeCallbackData, data);
    for (int i = 0; i < 6; i++)
        data[i] = 0;
}
