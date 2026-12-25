#include "character_class_struct.h"
constexpr float ROOT_DYN_EPSILON = 0.01f;

// Negate scale used in memoryposition/restoreposition
// 0xbf800000 = -1.0f
constexpr float NEGATE_SCALE = -1.0f;

// Exact port of DisableCharacterObjAddParentVelocity (RETAIL MANAGER 0x402488A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40244170 -- character class offsets
// UPGRADED: mods -- DisableCharacterObjAddParentVelocity is hookable
inline void DisableCharacterObjAddParentVelocity(uint8_t* obj) {
    AOM_MOD_HOOK(DisableCharacterObjAddParentVelocity, obj);
    ::manager::CharacterClass* charClass = nullptr;
    if (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptCharObj ||
        reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptLwsOrientObj) {
        charClass = &reinterpret_cast<::manager::ScriptCharObj*>(obj)->scriptCharacter20.character70;
    }
    if (charClass) {
        charClass->addParentVelocityDisable = 1;
    }
}

inline int32_t DeleteTwoWayLink(int32_t nodeAddr);

inline int32_t UnlinkSecureParentInfo(int32_t info);  // collision/secure_parent_info_link.h

// Exact port of ResetCharacterClassPositionMemoryInfo (RETAIL MANAGER 0x402613D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025BDA0 -- the inline unlink is a tail call on the parent record at 0x1020
// UPGRADED: mods -- ResetCharacterClassPositionMemoryInfo is hookable
inline void ResetCharacterClassPositionMemoryInfo(uint8_t* charClassRaw) {
    AOM_MOD_HOOK(ResetCharacterClassPositionMemoryInfo, charClassRaw);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    UnlinkSecureParentInfo(static_cast<int32_t>(
        reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&charClass->positionMemoryInfo.geometryPointer))));
}

// Exact port of SetCharacterObjParentPlaneDiscontinuousJudgeFunc (RETAIL MANAGER 0x40247D58)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40243850 -- character class offsets
// UPGRADED: mods -- SetCharacterObjParentPlaneDiscontinuousJudgeFunc is hookable
// The binary has no null test: a type other than 9/22 selects base 0 and the delay-slot
// `sw a1,2944(a0)` at 0x40093878 still stores, into page 0.
inline void SetCharacterObjParentPlaneDiscontinuousJudgeFunc(uint32_t charObj, uint32_t func) {
    AOM_MOD_HOOK(SetCharacterObjParentPlaneDiscontinuousJudgeFunc, charObj, func);
    const uint8_t objType = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(charObj)->type;
    ::manager::CharacterClass* const base =
        (objType == ::kernel::kScriptCharObj || objType == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(charObj)->scriptCharacter20.character70
            : ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(0u);
    base->parentPlaneDiscontinuousJudgeFunc = func;
}

// Exact port of ResetCharacterClassWaterStatus (RETAIL MANAGER 0x402465D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242120 -- character class offsets; retail also clears the split hit depth p_FF0_hit
// UPGRADED: mods -- ResetCharacterClassWaterStatus is hookable
inline void ResetCharacterClassWaterStatus(uint8_t* charClassRaw) {
    AOM_MOD_HOOK(ResetCharacterClassWaterStatus, charClassRaw);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    reinterpret_cast<int32_t&>(charClass->waterIntrusion) = 0;
    charClass->hitWaterSurface = 0;
    charClass->waterIn = 0;
    reinterpret_cast<int32_t&>(charClass->waterSurfaceY) = 0;
    reinterpret_cast<int32_t&>(charClass->waterDepth) = 0;
}

// Exact port of ResetCharacterClassSyncMode (RETAIL MANAGER 0x40246AB8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242608 -- character class offsets; the mode is a byte and retail clears n_D91
// UPGRADED: mods -- ResetCharacterClassSyncMode is hookable
inline void ResetCharacterClassSyncMode(uint8_t* charClassRaw) {
    AOM_MOD_HOOK(ResetCharacterClassSyncMode, charClassRaw);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    if (charClass->syncPartner != 0) {
        DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(charClass->syncPartnerLink)));
        charClass->syncPartnerDemoMotionMode = 0;
        charClass->syncMode = ::manager::kSyncModeNone;
        charClass->syncPartner = 0;
    }
}

// Exact port of ResetCharacterClassMotInterpInfo (RETAIL MANAGER 0x40246BC8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402427D0 -- character class offsets
// UPGRADED: mods -- ResetCharacterClassMotInterpInfo is hookable
inline void ResetCharacterClassMotInterpInfo(::manager::CharacterClass* charClass) {
    AOM_MOD_HOOK(ResetCharacterClassMotInterpInfo, charClass);
    charClass->motInterpFrames = 0.0f;
    charClass->motInterpRatio = 1.0f;  // 0x3f800000
    charClass->turnSpeed = 0.0f;
    charClass->rotationLimit = 0.0f;
    charClass->motionChangeFade = 1.0f;
    float defaultFrame =
        ::kernel::ps2mem::ps2ptr<const ::manager::CharacterClassDef>(static_cast<std::uint32_t>(charClass->classDef))
            ->motionBlendOutFrames;
    charClass->motionBlendOutRatio = 1.0f;
    charClass->motionBlendOutFrames = defaultFrame;
}

// Exact port of SetCharacterObjScriptKeyEnableFlagOnDemoOrient (RETAIL MANAGER 0x40248000)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40243a98 -- character class offsets
// UPGRADED: mods -- SetCharacterObjScriptKeyEnableFlagOnDemoOrient is hookable
inline void SetCharacterObjScriptKeyEnableFlagOnDemoOrient(uint8_t* obj, uint8_t flag) {
    AOM_MOD_HOOK(SetCharacterObjScriptKeyEnableFlagOnDemoOrient, obj, flag);
    ::manager::CharacterClass* charClass = nullptr;
    if (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptCharObj ||
        reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptLwsOrientObj)
        charClass = &reinterpret_cast<::manager::ScriptCharObj*>(obj)->scriptCharacter20.character70;
    if (charClass)
        charClass->scriptKeyEnableFlagOnDemoOrient = flag;
}

// Exact port of SetCharacterObjControlCallBackFunc (PREVIEW MANAGER 0x40242D00)
// UPGRADED: mods -- SetCharacterObjControlCallBackFunc is hookable
inline void SetCharacterObjControlCallBackFunc(uint8_t* obj, uint32_t funcPtr) {
    AOM_MOD_HOOK(SetCharacterObjControlCallBackFunc, obj, funcPtr);
    ::manager::CharacterClass* charClass = nullptr;
    if (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptCharObj ||
        reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptLwsOrientObj)
        charClass = &reinterpret_cast<::manager::ScriptCharObj*>(obj)->scriptCharacter20.character70;
    if (charClass)
        reinterpret_cast<uint32_t&>(charClass->controlCallBackFunc) = funcPtr;
}

// Exact port of SetCharacterObjControlBypassFunc (PREVIEW MANAGER 0x40242d30):
// UPGRADED: mods -- SetCharacterObjControlBypassFunc is hookable
inline void SetCharacterObjControlBypassFunc(uint8_t* obj, uint32_t funcPtr) {
    AOM_MOD_HOOK(SetCharacterObjControlBypassFunc, obj, funcPtr);
    ::manager::CharacterClass* charClass = nullptr;
    if (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptCharObj ||
        reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptLwsOrientObj)
        charClass = &reinterpret_cast<::manager::ScriptCharObj*>(obj)->scriptCharacter20.character70;
    if (charClass)
        reinterpret_cast<uint32_t&>(charClass->controlBypassFunc) = funcPtr;
}

// Exact port of SetCharacterObjAfterMotOrientCallBackFunc (RETAIL MANAGER 0x40247150)
// UPGRADED: mods -- SetCharacterObjAfterMotOrientCallBackFunc is hookable
// Any other type stores through a null class, into low RAM 0x9BC.
inline void SetCharacterObjAfterMotOrientCallBackFunc(uint8_t* obj, uint32_t funcPtr) {
    AOM_MOD_HOOK(SetCharacterObjAfterMotOrientCallBackFunc, obj, funcPtr);
    const uint8_t type = reinterpret_cast<const ::kernel::IsysObj*>(obj)->type;
    ::manager::CharacterClass* const cc = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
        static_cast<std::uint32_t>((type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
                                       ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
                                             obj + offsetof(::manager::ScriptCharObj, scriptCharacter20.character70)))
                                       : 0u));
    cc->afterMotOrientCallBackFunc = funcPtr;
}

// Exact port of SetMotionMinimumSpeed (RETAIL MANAGER 0x402586B8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253AD0 -- character class offsets
// UPGRADED: mods -- SetMotionMinimumSpeed is hookable
// a0 is the character OBJECT: 0x40253AD8 `jal GetCharacterClass` resolves the class first.
inline void SetMotionMinimumSpeed(int32_t charObj) {
    AOM_MOD_HOOK(SetMotionMinimumSpeed, charObj);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj))));
    if (static_cast<int8_t>(charClass->variablePlayback) != 0) {
        const float minSpeed = charClass->motionMinimumSpeed;
        charClass->animation.motionSpeed = minSpeed + 0.01f;
    }
}

// Exact port of SetMotionMaximumSpeed (RETAIL MANAGER 0x402586F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253B10 -- character class offsets
// UPGRADED: mods -- SetMotionMaximumSpeed is hookable
// a0 is the character OBJECT: 0x40253B18 `jal GetCharacterClass` resolves the class first.
inline void SetMotionMaximumSpeed(int32_t charObj) {
    AOM_MOD_HOOK(SetMotionMaximumSpeed, charObj);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj))));
    if (static_cast<int8_t>(charClass->variablePlayback) != 0) {
        const float maxSpeed = charClass->motionMaximumSpeed;
        charClass->animation.motionSpeed = maxSpeed - 0.01f;
    }
}
