float GetMotionStretchRatio(int32_t motionPtr);

void ResetAnimeFrameTableInfo(int32_t* slot, int32_t resA, int32_t resB);

// Exact port of InitAnimationClassWithFrame (RETAIL MANAGER 0x4023FAE8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023BAF0 -- the frame arrives in f12 (preview f13); the host passes it as `frame` and the first slot stays unused
// UPGRADED: mods -- InitAnimationClassWithFrame is hookable
inline void InitAnimationClassWithFrame(int unused, int frame, int* animClass, intptr_t motionRes) {
    AOM_MOD_HOOK(InitAnimationClassWithFrame, unused, frame, animClass, motionRes);
    float stretchRatio = 1.0f;
    animClass[3] = frame;
    animClass[0] = static_cast<int>(motionRes);
    animClass[1] = 0;
    animClass[2] = frame;
    animClass[6] = 0;
    animClass[7] = 0x3f800000;  // 1.0f
    animClass[8] = 0;
    animClass[9] = 0;
    if (motionRes != 0) {
        stretchRatio = GetMotionStretchRatio(static_cast<int32_t>(motionRes) + 0x50);  // 0x4008bb0c / 0x4008bb34
    }
    *reinterpret_cast<float*>(&animClass[10]) = stretchRatio;
    *reinterpret_cast<float*>(&animClass[11]) = ::vu0::ps2_div(1.0f, stretchRatio);
    ResetAnimeFrameTableInfo(
        reinterpret_cast<int32_t*>(&reinterpret_cast<::manager::AnimationClass*>(animClass)->animeFrameTableInfo), 0,
        0);
}
