#pragma once
#include "player_decls.h"
#include <cstdint>
#include "player_aiwork_offsets.h"  // gamecore::PlayerOffsets
#include "../script/character_work_struct.h"
#include "weapon_list_struct.h"

namespace gamecore {

// Exact port of playerWeaponChangeIconMax (PREVIEW GAMECORE 0x401711D0).
// UPGRADED: mods -- playerWeaponChangeIconMax is hookable
inline void playerWeaponChangeIconMax() {
    AOM_MOD_HOOK(playerWeaponChangeIconMax);
    std::int32_t playerObj = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));
    if (playerObj != 0) {  // 0x401711e4 beq v0,zero,0x401711fc
        ::gamecore::PlayerWork* aiWork = reinterpret_cast<::gamecore::PlayerWork*>(
            ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(playerObj))));
        aiWork->weaponChangeIconMax = 1;
    }
}

// Exact port of getTorchInfo (RETAIL GAMECORE 0x401797C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170CB0 -- 0 unless the weapon is the torch (9); character work offsets
// UPGRADED: mods -- getTorchInfo is hookable
inline uint8_t getTorchInfo(uint32_t obj) {
    AOM_MOD_HOOK(getTorchInfo, obj);
    const ::gamecore::PlayerWork* aiWork = reinterpret_cast<const ::gamecore::PlayerWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj)));
    if (aiWork->weaponType != ::gamecore::kWeaponTorch)
        return 0;
    return aiWork->torchLit != 0 ? 1 : 0;
}

// Exact port of getPlayerMVHIST (RETAIL GAMECORE 0x40179820)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170CF0 -- character work offsets
// UPGRADED: mods -- getPlayerMVHIST is hookable
inline uint8_t* getPlayerMVHIST(uint32_t obj) {
    AOM_MOD_HOOK(getPlayerMVHIST, obj);
    ::gamecore::PlayerWork* aiWork = reinterpret_cast<::gamecore::PlayerWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj)));  // 40170cf8, a0 forwarded
    return reinterpret_cast<uint8_t*>(&aiWork->mvhistE00);
}

// Exact port of getTorchObj (RETAIL GAMECORE 0x40179DC0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171148 -- character work offsets
// UPGRADED: mods -- getTorchObj is hookable
//   a0 is live-in and forwarded untouched (0x40171150 jal, NOP delay slot).  The one caller,
//   0x4015B060, sets it in its own delay slot from SCRGetFirstObj(0x40209268) -- a named
//   object, NOT the running sub-thread -- so the object has to arrive as a parameter.
inline uint32_t getTorchObj(uint32_t obj) {
    AOM_MOD_HOOK(getTorchObj, obj);
    ::gamecore::PlayerWork* aiWork = reinterpret_cast<::gamecore::PlayerWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj)));
    return aiWork->torchObj.addr;
}

// ============================================================================
// Expression (Facial Animation) Functions
// ============================================================================

extern void add_node_expression(void* expression, uint32_t value);
void constructor_expression_change(uint32_t* p);  // 0x4014C7D8

// Exact port of player_GetBoundDamageLevel (RETAIL GAMECORE 0x4017A210)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40171398 -- the bound-damage level is +0x54 of the player-data block (preview +0x50)
// UPGRADED: mods -- player_GetBoundDamageLevel is hookable
extern "C" inline float player_GetBoundDamageLevel(uint32_t obj) {
    AOM_MOD_HOOK(player_GetBoundDamageLevel, obj);
    ::gamecore::PlayerWork* aiWork = reinterpret_cast<::gamecore::PlayerWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj)));
    void* boundDamageWork = ::kernel::ps2mem::ps2ptr<void>(aiWork->editWorkInitData.addr);
    return *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(boundDamageWork) + PlayerOffsets::BOUND_DAMAGE_LEVEL);
}

// ============================================================================
// Player Movement Control Work Functions
// ============================================================================

// Global flag for life animation (at 0x40100000)
extern uint32_t g_lifeAnimFlag;

// Exact port of getPlayerColCont (RETAIL GAMECORE 0x40179AF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170FC8 -- character work offsets
// UPGRADED: mods -- getPlayerColCont is hookable
inline uint8_t* getPlayerColCont(uint32_t obj) {
    AOM_MOD_HOOK(getPlayerColCont, obj);
    ::gamecore::PlayerWork* aiWork = reinterpret_cast<::gamecore::PlayerWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(obj)));  // 40170fd0, a0 forwarded
    return reinterpret_cast<uint8_t*>(&aiWork->colContDC0);
}

// Exact port of getPlayerLastAttrStatus (PREVIEW GAMECORE 0x40171008)
// UPGRADED: mods -- getPlayerLastAttrStatus is hookable
inline uint64_t getPlayerLastAttrStatus() {
    AOM_MOD_HOOK(getPlayerLastAttrStatus);
    return playerLastAttrStatus();
}

// Forward declarations for dependencies

// Exact port of getPlayerPosAfterXSeconds (RETAIL GAMECORE 0x401799A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40170E78 -- character work offsets
// UPGRADED: mods -- getPlayerPosAfterXSeconds is hookable
inline void getPlayerPosAfterXSeconds(uint64_t scriptHandle, uint8_t* outPos, float seconds) {
    AOM_MOD_HOOK(getPlayerPosAfterXSeconds, scriptHandle, outPos, seconds);
    using namespace vu0;

    // Get player velocity (lines 40170e94-40170ea0)
    ::gamecore::PlayerWork* playerWork = reinterpret_cast<::gamecore::PlayerWork*>(
        ::gamecore::GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(scriptHandle))));
    uint8_t* velocityPtr = reinterpret_cast<uint8_t*>(&playerWork->mvhistE00.averageVelocity);

    // Calculate displacement = velocity * time (lines 40170ea0-40170eb0)
    vec4f velocity = load(velocityPtr);
    vec4f timeVec;
    timeVec.x = seconds;
    timeVec.y = seconds;
    timeVec.z = seconds;
    timeVec.w = seconds;
    vec4f displacement = vmul(velocity, timeVec);  // vmulbc.xyzw.x in original
    store(outPos, displacement);

    // Get current player position (lines 40170eb4-40170ec4)
    ::manager::LayoutClass* playerObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scriptHandle)));
    uint8_t* posPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(playerObj->posPtr.addr));  // 0x40170EBC lw v1,308(v0)
    vec4f currentPos = load(posPtr);

    // Add displacement to current position (lines 40170ec8-40170ed0)
    displacement = load(outPos);  // reload from temp storage
    vec4f futurePos = vadd_xyz(displacement, currentPos);
    futurePos.w = 1.0f;  // vmove.w vf6,vf0 (preserve w=1)
    store(outPos, futurePos);
}
}  // namespace gamecore
