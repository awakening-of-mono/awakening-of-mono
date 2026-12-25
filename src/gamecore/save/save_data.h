#pragma once
#include "../gamecore_cells_scalar.h"

#include <cstdint>
#include <cstring>
#include "../boot/game_object_status_struct.h"

extern int getGameClearCnt();  // C++ linkage (matches the other callers)
namespace manager {
inline int32_t SetDamageClassDamageTableType(int32_t type);
}

namespace gamecore {

// Exact port of getSavedGameTime (PREVIEW GAMECORE 0x40113220)
// UPGRADED: mods -- getSavedGameTime is hookable
inline int32_t getSavedGameTime() {
    AOM_MOD_HOOK(getSavedGameTime);
    return *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::gamecore::savedGameTime));
}

// Exact port of setSavedGameTime (PREVIEW GAMECORE 0x40113230)
// UPGRADED: mods -- setSavedGameTime is hookable
inline void setSavedGameTime(int32_t time) {
    AOM_MOD_HOOK(setSavedGameTime, time);
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::gamecore::savedGameTime)) = time;
}

// Exact port of getSavedClock (PREVIEW GAMECORE 0x40113240)
// UPGRADED: mods -- getSavedClock is hookable
inline void getSavedClock(uint64_t* out) {
    AOM_MOD_HOOK(getSavedClock, out);
    *out = savedClock();
}

// Exact port of setSavedClock (PREVIEW GAMECORE 0x40113250)
// UPGRADED: mods -- setSavedClock is hookable
inline void setSavedClock(const uint64_t* clock) {
    AOM_MOD_HOOK(setSavedClock, clock);
    savedClock() = *clock;
}

// Exact port of setSavedPlaceId (PREVIEW GAMECORE 0x40113270)
// UPGRADED: mods -- setSavedPlaceId is hookable
inline void setSavedPlaceId(int32_t placeId) {
    AOM_MOD_HOOK(setSavedPlaceId, placeId);
    // omakeStat stays raw: four dwords copied by ld/sd whose bytes are also read and written singly.
    *::kernel::ps2mem::ps2ptr<int8_t>(static_cast<std::uint32_t>(cell::gamecore::omakeStat)) =
        static_cast<int8_t>(placeId);
}

// getSavedPlaceId (0x40113260) is defined in save/save_point_place_id.h.
inline int getSavedPlaceId();

// Exact port of getSprLogWorkSize (PREVIEW GAMECORE 0x4016BF38):
// UPGRADED: mods -- getSprLogWorkSize is hookable
//   Decompiled: return 0x2d00;
//   Returns the size of sprite log work buffer (11520 bytes).
inline uint32_t getSprLogWorkSize() {
    AOM_MOD_HOOK(getSprLogWorkSize);
    return 0x2d00;
}

// Exact port of getSprLogStatusSize (PREVIEW GAMECORE 0x4016BF50) -- the cited 0x4016bf40 was wrong: that is
// UPGRADED: mods -- getSprLogStatusSize is hookable
inline uint32_t getSprLogStatusSize() {
    AOM_MOD_HOOK(getSprLogStatusSize);
    return 0xc;
}

// --- Memory Card Load/Save Script Wrappers ---

extern uint32_t g_memoryCardScriptLock;  // Global lock flag at 0x40100000
extern uint32_t g_spriteMenuAnimTarget;  // uRam00000000

extern void _SCRStartSpriteMenuAnim(uint32_t p1, int p2, void* p3, void* p4, void* p5, void* p6);

// scrRunM: C++ linkage (extern void scrRunM(int count))
extern void scrRunM(int frames);

// Global state referenced by st_mcBootChk

// Exact port of gStatSetGObjAdrs (PREVIEW GAMECORE 0x40116D18)
// UPGRADED: mods -- gStatSetGObjAdrs is hookable
inline void gStatSetGObjAdrs(void* checkpointData, void* gobjAddress) {
    AOM_MOD_HOOK(gStatSetGObjAdrs, checkpointData, gobjAddress);
    static_cast<GameObjectStatus*>(checkpointData)->gobjAdrs =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gobjAddress));
}

// Exact port of gstatBootMcSetExistIcoData (PREVIEW GAMECORE 0x401174B0)
// UPGRADED: mods -- gstatBootMcSetExistIcoData is hookable
//   lui v0,0x4021 / jr ra / sw a0,-26780(v0) -> 0x40209764 (gcGlobalVar+0x764), the word
//   time_attack.h reads at 0x40116878 and st_opflow passes to omakeStatInit.
inline void gstatBootMcSetExistIcoData(uint32_t exists) {
    AOM_MOD_HOOK(gstatBootMcSetExistIcoData, exists);
    mcExistIcoData() = exists;
}

// Exact port of gstatBootMcChkExistIcoData (PREVIEW GAMECORE 0x401174C0)
// UPGRADED: mods -- gstatBootMcChkExistIcoData is hookable
//   lui v1,0x4021 / jr ra / lw v0,-26780(v1) -> 0x40209764, the setter's cell.
//   Returns uint32_t although `lw` is signed: st_opflow.h declares
//   `extern uint32_t gstatBootMcChkExistIcoData()` and casts at its use.
inline uint32_t gstatBootMcChkExistIcoData() {
    AOM_MOD_HOOK(gstatBootMcChkExistIcoData);
    return mcExistIcoData();
}

// Exact port of gstatBootMcSetExistNicoData (PREVIEW GAMECORE 0x40117398)
// UPGRADED: mods -- gstatBootMcSetExistNicoData is hookable
inline void gstatBootMcSetExistNicoData(uint32_t existsNico, uint32_t omakeStat) {
    AOM_MOD_HOOK(gstatBootMcSetExistNicoData, existsNico, omakeStat);
    static uint32_t* g_mcNicoDataExists = reinterpret_cast<uint32_t*>(&mcBootState());
    static uint32_t* g_mcOmakeStatCell = &mcLastSaveOmakeStat();
    *g_mcNicoDataExists = existsNico;  // 401173a0 sw a0,-26792(v0)
    *g_mcOmakeStatCell = omakeStat;    // 401173a8 sw a1,-26788(v1)  (delay slot, always runs)
}

// Forward declaration: bit flag check at 0x40115e18
// Checks if bit `index` is set in global flag array at offset 0xc62
extern std::int32_t _omakeSelectFlagChk(int32_t index);  // C++ linkage

// gcGlobalVar+0x754 (0x40209754), bound in link_globals.cpp
extern int32_t& g_currentHorseCharaId;

// Exact port of gStatMcLoad (PREVIEW GAMECORE 0x40116B90)
// UPGRADED: mods -- gStatMcLoad is hookable
inline int32_t gStatMcLoad(int32_t mcWork) {
    AOM_MOD_HOOK(gStatMcLoad, mcWork);
    CheckpointSaveImage* const image = ::checkpointSaveImage();

    // a1 = s0, the 32-bit arena address, exactly as the binary passes it (0x40116BB0
    // `daddu a1,s0,zero` in the jal's delay slot); a2 = 0x3c90 (0x40116BA0).
    int32_t result = ::manager::mcRead(mcWork, static_cast<int32_t>(cell::gamecore::checkpointSaveImage),
                                       0x3c90);  // 40116bac jal mcRead

    if (result == 0) {  // 40116bb8 bne s1,zero
        // 40116bcc: the vschedGameTime store is setSavedClock's delay slot, so it lands first.
        vschedGameTime() = image->omakeStat.savedGameTime;  // 40116bc0 / 40116bcc
        setSavedClock(&image->omakeStat.savedClock);        // 40116bc8, a0 = s0+0x3C48
    }

    return result;
}

// Exact port of setGmaeClearCnt (PREVIEW GAMECORE 0x401131C8) — the game's own spelling, typo included.
// UPGRADED: mods -- setGmaeClearCnt is hookable
inline void setGmaeClearCnt(int32_t count) {
    AOM_MOD_HOOK(setGmaeClearCnt, count);
    // sect11 base 0x4020FA00 + addend 0xB9C.
    gameClearCnt() = count;
}

// Exact port of getGameClearCntAdrs (PREVIEW GAMECORE 0x401131B8).
// UPGRADED: mods -- getGameClearCntAdrs is hookable
inline int32_t* getGameClearCntAdrs() {
    AOM_MOD_HOOK(getGameClearCntAdrs);
    // sect11 base 0x4020FA00 + addend 0xB9C.
    return &gameClearCnt();
}

// Exact port of getGameDataExistIcoDataAdrs (PREVIEW GAMECORE 0x40113158).
// UPGRADED: mods -- getGameDataExistIcoDataAdrs is hookable
inline int32_t* getGameDataExistIcoDataAdrs() {
    AOM_MOD_HOOK(getGameDataExistIcoDataAdrs);
    // sect11 base 0x4020FA00 + addend 0xBA0.
    return &gameDataExistIcoData();
}

// Exact port of getGameHardMode (PREVIEW GAMECORE 0x401131D8)
// UPGRADED: mods -- getGameHardMode is hookable
std::int32_t getGameHardMode() {
    AOM_MOD_HOOK(getGameHardMode);
    return (gameHardMode() != 0) ? 1L : 0L;
}

// Exact port of getGameHardModeAdrs (PREVIEW GAMECORE 0x401131E8).
// UPGRADED: mods -- getGameHardModeAdrs is hookable
inline int32_t* getGameHardModeAdrs() {
    AOM_MOD_HOOK(getGameHardModeAdrs);
    // sect11 base 0x4020FA00 + addend 0xBA4.
    return &gameHardMode();
}

// Exact port of setGameHardMode (PREVIEW GAMECORE 0x401131F8)
// 40113208 `sltu a0,zero,v0` then 40113214 `j SetDamageClassDamageTableType` (MANAGER import):
// the damage table is chosen by the flag normalised to 0/1, and v0 is the callee's.
// UPGRADED: mods -- setGameHardMode is hookable
inline int32_t setGameHardMode(int32_t hardMode) {
    AOM_MOD_HOOK(setGameHardMode, hardMode);
    gameHardMode() = hardMode;  // 4011320c
    return ::manager::SetDamageClassDamageTableType(hardMode != 0 ? 1 : 0);
}

}  // namespace gamecore

#include "../fade/fade.h"
#include "../stage/back_stage.h"
#include "../gamestat/game_f_work.h"
#include "../boot/set_clear_game_hot_start_flag.h"
#include "../boot/boot_memory_card_load_script.h"
#include "../boot/st_mc_boot_chk.h"
#include "../ui/map_menu.h"

#include "../boss/boss_common.h"
#include "../horse/horse_common.h"
#include "../nico/nico_script_funcs.h"
#include "gstat_save.h"
// === end transitional wrapper ===
