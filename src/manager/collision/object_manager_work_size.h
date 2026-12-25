#pragma once

// Exact port of AddObjectManagerCollisionWorkSizeBoss (PREVIEW MANAGER 0x4027EF00):
// UPGRADED: mods -- AddObjectManagerCollisionWorkSizeBoss is hookable
inline int32_t AddObjectManagerCollisionWorkSizeBoss(int32_t sizeToAdd) {
    AOM_MOD_HOOK(AddObjectManagerCollisionWorkSizeBoss, sizeToAdd);
    int32_t* const workPtr = &binarySizeCollisionWorkBoss();
    const int32_t newValue = *workPtr + sizeToAdd;
    *workPtr = newValue;
    return newValue;
}

// Exact port of AddObjectManagerCollisionWorkSizeStage (PREVIEW MANAGER 0x4027EF18):
// UPGRADED: mods -- AddObjectManagerCollisionWorkSizeStage is hookable
inline int32_t AddObjectManagerCollisionWorkSizeStage(int32_t sizeToAdd) {
    AOM_MOD_HOOK(AddObjectManagerCollisionWorkSizeStage, sizeToAdd);
    int32_t* const workPtr = &binarySizeCollisionWorkStage();
    const int32_t newValue = *workPtr + sizeToAdd;
    *workPtr = newValue;
    return newValue;
}

// Exact port of AddObjectManagerSheetWorkSize (PREVIEW MANAGER 0x4027EF30)
// UPGRADED: mods -- AddObjectManagerSheetWorkSize is hookable
inline int32_t AddObjectManagerSheetWorkSize(int32_t sizeToAdd) {
    AOM_MOD_HOOK(AddObjectManagerSheetWorkSize, sizeToAdd);
    int32_t* const workPtr = &binarySizeSheetWork();
    const int32_t newValue = *workPtr + sizeToAdd;
    *workPtr = newValue;
    return newValue;
}

// Exact port of AddObjectManagerGameObjectSize (PREVIEW MANAGER 0x4027EF48):
// UPGRADED: mods -- AddObjectManagerGameObjectSize is hookable
inline int32_t AddObjectManagerGameObjectSize(int32_t sizeToAdd) {
    AOM_MOD_HOOK(AddObjectManagerGameObjectSize, sizeToAdd);
    int32_t* const workPtr = &binarySizeGameObject();
    const int32_t newValue = *workPtr + sizeToAdd;
    *workPtr = newValue;
    return newValue;
}

// Exact port of AddObjectManagerSeamlessWorkSize (PREVIEW MANAGER 0x4027EF60)
// UPGRADED: mods -- AddObjectManagerSeamlessWorkSize is hookable
inline int32_t AddObjectManagerSeamlessWorkSize(int32_t sizeToAdd) {
    AOM_MOD_HOOK(AddObjectManagerSeamlessWorkSize, sizeToAdd);
    int32_t* const workPtr = &binarySizeSeamlessWork();
    const int32_t newValue = *workPtr + sizeToAdd;
    *workPtr = newValue;
    return newValue;
}
