#include "character_class_struct.h"
// Exact port of GetCharacterClassCurAnimationFrameRate (PREVIEW MANAGER 0x40242A28):
// UPGRADED: mods -- GetCharacterClassCurAnimationFrameRate is hookable
inline float GetCharacterClassCurAnimationFrameRate(const ::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(GetCharacterClassCurAnimationFrameRate, charClass);
    uint32_t animPtr;
    std::memcpy(&animPtr, &charClass->animation.curAnimation, 4);
    if (animPtr == 0)
        return 0.0f;
    float rate;
    std::memcpy(&rate, reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(animPtr)) + 0x5C, 4);
    return rate;
}

// Exact port of GetCharacterClassCurAnimationTotalFrame (PREVIEW MANAGER 0x40242A40):
// UPGRADED: mods -- GetCharacterClassCurAnimationTotalFrame is hookable
inline int GetCharacterClassCurAnimationTotalFrame(const ::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(GetCharacterClassCurAnimationTotalFrame, charClass);
    uint32_t animPtr;
    std::memcpy(&animPtr, &charClass->animation.curAnimation, 4);
    if (animPtr == 0)
        return 0;
    int frames = ::manager::GetMotionResourceFrames(static_cast<int32_t>(animPtr + 0x50));
    float invStretch;
    std::memcpy(&invStretch, &charClass->animation.invMotionStretchRatio, 4);
    return static_cast<int>(static_cast<float>(frames) * invStretch);
}
