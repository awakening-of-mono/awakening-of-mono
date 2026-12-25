#pragma once

// Exact port of UpdateAnimationClassPastSimpleInfo (PREVIEW MANAGER 0x4023BCB0):
// UPGRADED: mods -- UpdateAnimationClassPastSimpleInfo is hookable
inline void UpdateAnimationClassPastSimpleInfo(int32_t* anim) {
    AOM_MOD_HOOK(UpdateAnimationClassPastSimpleInfo, anim);
    anim[3] = anim[2];
}
