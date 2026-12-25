#include "character_class_struct.h"
// Exact port of RequestCharacterClassMotionChange (RETAIL MANAGER 0x40257F28)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402533A0 -- character class offsets
// UPGRADED: mods -- RequestCharacterClassMotionChange is hookable
inline void RequestCharacterClassMotionChange(int32_t ccRaw, int32_t motionId, int32_t param) {
    AOM_MOD_HOOK(RequestCharacterClassMotionChange, ccRaw, motionId, param);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    cc->requestedMotion = motionId;
    cc->requestedMotionParam = param;
    int8_t* counter = &cc->motionChangeRequest;
    if (*counter < 1)
        (*counter)++;
    cc->motionChangeParam = 0;
    cc->motionChangeHasParam = 0;
}

// Exact port of RequestCharacterClassAdditionMotionChange (RETAIL MANAGER 0x40257F58)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402533D0 -- character class offsets
// UPGRADED: mods -- RequestCharacterClassAdditionMotionChange is hookable
inline void RequestCharacterClassAdditionMotionChange(uint8_t* charClassRaw, int motionId) {
    AOM_MOD_HOOK(RequestCharacterClassAdditionMotionChange, charClassRaw, motionId);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    int8_t count = charClass->additionMotionChangeRequestCount;
    int maxCount = charClass->additionMotionCount;
    if (count < maxCount) {
        int* requestArray = ::kernel::ps2mem::ps2ptr<int>(  // 400a33e8 lw v0,772(a0)
            charClass->additionMotionChangeRequests);
        requestArray[count] = motionId;
        charClass->additionMotionChangeRequestCount = static_cast<uint8_t>(count + 1);
    }
}

// Exact port of RequestCharacterClassMotionChangeWithParam (RETAIL MANAGER 0x40257F90)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253408 -- character class offsets
inline void RequestCharacterClassMotionChangeWithParam(int32_t ccRaw, int32_t motionId, int32_t param,
                                                       float extraParam) {
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    cc->requestedMotion = motionId;
    cc->requestedMotionParam = param;
    int8_t* counter = &cc->motionChangeRequest;
    if (*counter < 1)
        (*counter)++;
    cc->motionChangeParam = extraParam;
    cc->motionChangeHasParam = 1;
}

// Exact port of RequestCharacterClassMotionDirection (RETAIL MANAGER 0x40257FC0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253438 -- character class offsets
inline void RequestCharacterClassMotionDirection(int32_t ccRaw, const float* dir) {
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    cc->motionDirRequest = 1;
    std::memcpy(cc->requestedMotionDirection, dir, 16);
}

// Exact port of RequestCharacterClassMotionDirectionByGPTop (RETAIL MANAGER 0x40257FD8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253450 -- character class offsets
inline void RequestCharacterClassMotionDirectionByGPTop(int32_t ccRaw) {
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    cc->motionDirRequest = 3;
}

// Exact port of RequestCharacterClassMotionDirectionByGPTail (RETAIL MANAGER 0x40257FE8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253460 -- character class offsets
inline void RequestCharacterClassMotionDirectionByGPTail(int32_t ccRaw) {
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    cc->motionDirRequest = 4;
}

// Exact port of RequestCharacterClassMotionDirectionByGPAirBalanceDir (RETAIL MANAGER 0x40257FF8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253470 -- character class offsets
// UPGRADED: mods -- RequestCharacterClassMotionDirectionByGPAirBalanceDir is hookable
inline void RequestCharacterClassMotionDirectionByGPAirBalanceDir(int32_t ccRaw) {
    AOM_MOD_HOOK(RequestCharacterClassMotionDirectionByGPAirBalanceDir, ccRaw);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    cc->motionDirRequest = 5;
}

// Exact port of RequestCharacterClassMotionTurnLevel (RETAIL MANAGER 0x40258008)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40253480 -- character class offsets
// UNRECOVERABLE: PARAMETER ORDER.  cc arrives in a0 (GPR) and the level in f12 (FP), and
//   the PS2 EABI draws those from independent pools, so (int32_t, float) and (float,
//   int32_t) assemble to byte-identical words.  CHOSEN: (cc, level) -- the spelling every
//   caller of this manager body already uses.  The x64 pools are NOT independent, so any
//   new call site must match it.
inline void RequestCharacterClassMotionTurnLevel(int32_t ccRaw, float turnLevel) {
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    cc->requestedMotionTurnLevel = turnLevel;
    cc->motionDirRequest = 2;
}

// Exact port of RequestCharacterClassMotionPlaySpeedUp (RETAIL MANAGER 0x40258028)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402534A0 -- character class offsets
inline void RequestCharacterClassMotionPlaySpeedUp(int32_t ccRaw) {
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    cc->motionPlaySpeedRequest = 1;
}

// Exact port of RequestCharacterClassMotionPlaySpeedDown (RETAIL MANAGER 0x40258038)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402534B0 -- character class offsets
inline void RequestCharacterClassMotionPlaySpeedDown(int32_t ccRaw) {
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    cc->motionPlaySpeedRequest = -1;
}

// Exact port of RequestCharacterClassMotionPlaySpeedDown2 (RETAIL MANAGER 0x40258048)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402534C0 -- character class offsets
inline void RequestCharacterClassMotionPlaySpeedDown2(int32_t ccRaw) {
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    cc->motionPlaySpeedRequest = -2;
}

// Exact port of ResetCharacterClassMotionShiftInfo (RETAIL MANAGER 0x40258068)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402534E0 -- the time step arrives in f12 and is forwarded to ForceAcceptMotion (preview forwarded f13)
inline void ResetCharacterClassMotionShiftInfo(float dt, uint8_t* cc, int32_t np) {
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    ForceAcceptMotion(dt, cc, np);
    InitAnimationClass(reinterpret_cast<int32_t*>(&ccObj->animation.curAnimation), np);
    ResetCharacterClassAnimeFrameTableInfo(ccObj);
}

extern "C" void aomcc_motion_execCallback(uint32_t ps2CodeWord, uint64_t a0, int32_t a1);  // link_bridges.h

// Exact port of FinishCharacterObjAllAdditionMotion (RETAIL MANAGER 0x40258328)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402537B8 -- character class offsets and the animation callbacks at +0xA8
// UPGRADED: mods -- FinishCharacterObjAllAdditionMotion is hookable
inline void FinishCharacterObjAllAdditionMotion(int32_t charObj) {
    AOM_MOD_HOOK(FinishCharacterObjAllAdditionMotion, charObj);
    ::manager::CharacterClass* cc =
        GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)));
    int32_t count = cc->additionMotionCount;
    if (count <= 0)
        return;
    for (int32_t i = 0; i < count; i++) {
        int32_t slot = cc->additionMotions + i * 0x80;
        if (::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(static_cast<std::uint32_t>(slot))->state == 0) {
            ::manager::CharacterClass* cc2 =
                GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)));
            int32_t animPtr =
                ::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(static_cast<std::uint32_t>(slot))->curAnimation;
            ::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(static_cast<std::uint32_t>(slot))->state =
                ::manager::kAdditionMotionFree;
            int32_t cbBase = animPtr + 0xa8;
            for (int32_t k = 0; k <= 1; k++) {
                uint32_t cb = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cbBase + k * 4));
                if (cb)
                    aomcc_motion_execCallback(cb, static_cast<uint32_t>(charObj), 0);
            }
            CallMotShiftCallBackElemLeaveFunc(&cc2->motShiftCallBackMaxEntry, animPtr, charObj);
            CallMotShiftCallBackElemLeaveFunc(&cc2->motShiftCallBackMaxEntry, animPtr, charObj);
            ReleaseCharacterClassAddMotSyncAnim(static_cast<uint64_t>(slot));
            count = cc->additionMotionCount;
        }
    }
}
