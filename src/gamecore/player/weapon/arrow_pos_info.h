#pragma once

#include <cstdint>

#include "../../../kernel/memory/ps2_memory.h"
#include "../../script/character_work_struct.h"
#include "../weapon_list_struct.h"

// Forward declarations for external dependencies
namespace kernel {
int32_t isysGetThisSubThread();  // KERNEL 0x4001C5D8
}
namespace manager {
struct ScriptAnimationClass;
inline ScriptAnimationClass* GetScriptAnimationClass(uint8_t* obj);
}
extern "C" void _SCRStartLWS(std::uint64_t handle, std::int32_t dur, std::int32_t mode, std::int32_t flags);

namespace gamecore {

void* GetSCRCharaAIWorkPtr(void* obj);  // Returns AIWork pointer for character

// Exact port of sendArrowPos (PREVIEW GAMECORE 0x40171C58):
// UPGRADED: mods -- sendArrowPos is hookable
inline void sendArrowPos(uint32_t* outArrowPos, uint64_t playerObj) {
    AOM_MOD_HOOK(sendArrowPos, outArrowPos, playerObj);
    ::gamecore::PlayerWork* aiWork =
        reinterpret_cast<::gamecore::PlayerWork*>(::gamecore::GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(playerObj)));
    uint32_t arrowY = reinterpret_cast<uint32_t&>(aiWork->arrowPos[1]);
    uint32_t arrowZ = reinterpret_cast<uint32_t&>(aiWork->arrowPos[2]);
    uint32_t arrowW = reinterpret_cast<uint32_t&>(aiWork->arrowPos[3]);
    outArrowPos[0] = reinterpret_cast<uint32_t&>(aiWork->arrowPos[0]);
    outArrowPos[1] = arrowY;
    outArrowPos[2] = arrowZ;
    outArrowPos[3] = arrowW;
}

// Exact port of sendArrowInfo (PREVIEW GAMECORE 0x40171c88):
// UPGRADED: mods -- sendArrowInfo is hookable
inline uint32_t sendArrowInfo(uint64_t playerObj) {
    AOM_MOD_HOOK(sendArrowInfo, playerObj);
    ::gamecore::PlayerWork* aiWork =
        reinterpret_cast<::gamecore::PlayerWork*>(::gamecore::GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(playerObj)));
    return aiWork->arrowInfo;
}

// Exact port of torchAttached (RETAIL GAMECORE 0x4017ACF0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171C10 -- clears a finished out-torch state first and restarts a held TORCH_LOOP LWS in mode 5; character work offsets
// UPGRADED: mods -- torchAttached is hookable
// UNRECOVERABLE: obj's ORDER relative to the float -- the GPR and FP argument pools
// are independent on PS2, so either interleaving compiles byte-identically.
// CHOICE: obj first, the shape boss/leo.h already declares.
inline void torchAttached(uint64_t obj, float torchDuration) {
    AOM_MOD_HOOK(torchAttached, obj, torchDuration);
    ::gamecore::PlayerWork* aiWork =
        reinterpret_cast<::gamecore::PlayerWork*>(::gamecore::GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(obj)));

    if (aiWork->torchExtinguished != 0 && aiWork->torchLwsEnd != 0) {
        reinterpret_cast<uint32_t&>(aiWork->torchStartTime) = 0;
        aiWork->torchExtinguished = 0;
        aiWork->torchLwsHandle = 0;
        aiWork->torchLwsEnd = 0;
        aiWork->torchLit = 0;
    }
    if (aiWork->weaponType != ::gamecore::kWeaponTorch)
        return;
    aiWork->torchDuration = torchDuration;
    aiWork->torchExtinguished = 0;
    aiWork->torchStartTime = gcGlobal()->gameDelta;
    if (aiWork->torchLwsEnd != 0)
        return;
    const uint32_t lws = aiWork->torchLwsHandle;
    if (lws == 0)
        return;
    const ::manager::ScriptAnimationClass* const sac =
        ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(lws));
    if (sac->playMode != 3)
        return;
    ::_SCRStartLWS(lws, -1, 5, 0);
}

}  // namespace gamecore

// Exact port of playerSubDispHook (PREVIEW GAMECORE 0x40171C08), unnamed FUN_40171c08
// Name invented: not in the binary
// UPGRADED: mods -- playerSubDispHook is hookable
// The whole body is `jr ra / nop`. nico_playerstart installs it as PLAYER_A's layout sub-disp
// hook; the parameters are the display loop's (ctx, obj, *(gd+0xE4)) call, and none is read.
extern "C" inline void playerSubDispHook(int32_t ctx, int32_t obj, uint32_t node) {
    AOM_MOD_HOOK(playerSubDispHook, ctx, obj, node);
}
