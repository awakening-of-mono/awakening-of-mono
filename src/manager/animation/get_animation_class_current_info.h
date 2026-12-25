#pragma once
#include <cstdint>

extern "C" {

// Exact port of GetAnimationClassCurrentInfo (PREVIEW MANAGER 0x4023BC00)
// UPGRADED: mods -- GetAnimationClassCurrentInfo is hookable
int32_t GetAnimationClassCurrentInfo(int32_t animClass, int32_t resPlus50, float frames, float deltaTime) {
    AOM_MOD_HOOK(GetAnimationClassCurrentInfo, animClass, resPlus50, frames, deltaTime);
    ::manager::AnimationClass* const ac =
        reinterpret_cast<::manager::AnimationClass*>(static_cast<uintptr_t>(static_cast<uint32_t>(animClass)));
    float scaled = frames * ac->motionSpeed * ac->motionStretchRatio;
    int r = ::manager::GetMotionFrame(scaled, deltaTime, &ac->animationFrame, &ac->play, resPlus50);
    ac->motionEnd = r;
    return r;
}

}  // extern "C"
