#include "../character/character_class_struct.h"
#include "../lighting/ambient_light_struct.h"
#include "../motion/anim_obj_def_struct.h"
void ResetAnimeFrameTableInfo(int32_t* slot, int32_t resA, int32_t resB);

void* getAnimObjResource(uint32_t* chainPtr);  // 0x40238418

// Exact port of InitGazeAddChannelDef (PREVIEW MANAGER 0x40247978):
// UPGRADED: mods -- InitGazeAddChannelDef is hookable
inline void InitGazeAddChannelDef(uint32_t* channelDef, intptr_t animObj) {
    AOM_MOD_HOOK(InitGazeAddChannelDef, channelDef, animObj);
    const uint32_t resource = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(getAnimObjResource(
        reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(animObj))))));  // jal @0x40247990
    channelDef[3] = static_cast<uint32_t>(animObj);
    channelDef[2] = resource;
    channelDef[0] = 0;
    channelDef[1] = 0;
}

// Exact port of SetAnimationClassLastInfoDirectResource (PREVIEW MANAGER 0x4023bd58):
// UPGRADED: mods -- SetAnimationClassLastInfoDirectResource is hookable
inline int SetAnimationClassLastInfoDirectResource(uint32_t* animClass, uint8_t* resource) {
    AOM_MOD_HOOK(SetAnimationClassLastInfoDirectResource, animClass, resource);
    int16_t totalFrames = reinterpret_cast<const ::manager::AnimObjResource*>(resource)->frameCount;
    animClass[0xb] = 0x3f800000;  // 1.0f inverse stretch
    animClass[7] = 0x3f800000;    // 1.0f speed
    float lastFrame = static_cast<float>(totalFrames - 1);
    animClass[10] = 0x3f800000;  // 1.0f stretch ratio
    animClass[0] = 0;
    animClass[1] = 0;
    animClass[6] = 0;
    *reinterpret_cast<float*>(&animClass[3]) = lastFrame;
    *reinterpret_cast<float*>(&animClass[2]) = lastFrame;
    animClass[8] = 0;
    animClass[9] = 0;
    ResetAnimeFrameTableInfo(
        reinterpret_cast<int32_t*>(&reinterpret_cast<::manager::AnimationClass*>(animClass)->animeFrameTableInfo), 0,
        0);
    return 1;
}

// Exact port of InitAmbientLightObj (PREVIEW MANAGER 0x40276a80):
// UPGRADED: mods -- InitAmbientLightObj is hookable
inline int InitAmbientLightObj(uint8_t* obj, uint32_t* lightParams) {
    AOM_MOD_HOOK(InitAmbientLightObj, obj, lightParams);
    ::manager::AmbientLightClass* lightData = &reinterpret_cast<::manager::AmbientLightObj*>(obj)->ambientLight1C;
    // Only valid for object type 0x14 (ambient light)
    if (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type != ::kernel::kAmbientLightObj)
        lightData = nullptr;
    lightData->texObject = lightParams[0];
    lightData->tileX = static_cast<int32_t>(lightParams[1]);
    lightData->tileY = static_cast<int32_t>(lightParams[2]);
    return 1;
}

// Exact port of ResetCharacterObjMotionShiftCallBackEntryAll (RETAIL MANAGER 0x40247C70)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40243768 -- character class offsets
// UPGRADED: mods -- ResetCharacterObjMotionShiftCallBackEntryAll is hookable
//   a0 is the OBJECT: 0x40243770 `jal GetCharacterClass` resolves the class first.
inline int ResetCharacterObjMotionShiftCallBackEntryAll(uint8_t* obj) {
    AOM_MOD_HOOK(ResetCharacterObjMotionShiftCallBackEntryAll, obj);
    ::manager::CharacterClass* const charClass = GetCharacterClass(reinterpret_cast<uint8_t*>(obj));
    if (charClass == nullptr)
        return -1;
    int count = charClass->motShiftCallBackMaxEntry;
    uint32_t* entries = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(  // 40093788 lw v0,4(v0)
        static_cast<uint32_t>(charClass->motShiftCallBackEntries)));
    for (int i = count; i > 0; i--) {
        entries[0] = 0;
        entries[1] = 0;
        entries[2] = 0;
        entries[3] = 0;
        entries += 4;
    }
    return 0;
}
