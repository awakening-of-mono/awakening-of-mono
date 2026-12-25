#pragma once

#include <cstdint>
#include "../gamestat/game_flags.h"

namespace manager {
inline int spriteMenuObjPadChangeHorse();  // sprite/sprite_menu_obj_pad_change_horse.h
}
inline void scriptIntrEntryJump(std::uint32_t signalRec, std::int32_t objPtr,
                                std::int32_t linkParam);  // manager/nico/script_intr_signal.h (0x40280538)

// ---- canonical body decls (scopes verified against their definitions) ----
namespace gamecore {
void _gameFlagSet(int bit_index);  // gamecore/gamestat/game_flags.h gamecore:: (0x40112ee0)
// createScriptObj — gamecore:: body (link/bridges/gamecore_to_manager.h): the 8-arg createThread host-equiv.
std::int64_t createScriptObj(unsigned int base, unsigned int p1, unsigned int type, unsigned int flags, int priority,
                             int p5, std::uint64_t parent, int p7);
}
namespace nico {
int gcCreateChildScriptObj(void (*entry)(void*), void* parent, int stackSize, int workSize, int unused, int priority,
                           void* ctx, void* parentThread);  // 0x4010b790
}

namespace gamecore {

// Exact port of _omakeSelectFlagSet (PREVIEW GAMECORE 0x401126E8)
// UPGRADED: mods -- _omakeSelectFlagSet is hookable
inline void _omakeSelectFlagSet(int flagId) {
    AOM_MOD_HOOK(_omakeSelectFlagSet, flagId);
    static const std::uint8_t kGroup1to4[] = {1, 2, 3, 4, 0};                 // 0x402094F8
    static const std::uint8_t kGroup5to7[] = {5, 6, 7, 0};                    // 0x40209500
    static const std::uint8_t kGroup8to14[] = {8, 9, 10, 11, 12, 13, 14, 0};  // 0x40209508
    const std::uint8_t* const groups[4] = {kGroup1to4, kGroup5to7, kGroup8to14, nullptr};
    const std::uint8_t* found = nullptr;  // a3
    for (const std::uint8_t* grp : groups) {
        if (grp == nullptr)
            break;
        for (const std::uint8_t* q = grp; *q != 0; ++q) {
            if (flagId == *q) {
                found = grp;
                break;
            }
        }
        if (found != nullptr)
            break;
    }
    std::uint8_t* const bits = omakeSelectFlags();
    if (found != nullptr) {
        for (const std::uint8_t* q = found; *q != 0; ++q) {
            bits[*q >> 3] = static_cast<std::uint8_t>(bits[*q >> 3] & ~(1u << (*q & 7)));
        }
    }
    std::uint8_t* const p = bits + (((flagId < 0) ? flagId + 7 : flagId) >> 3);
    *p = static_cast<std::uint8_t>(*p | (1u << (flagId & 7)));
}

}  // namespace gamecore

namespace gamecore {

int _gcCreateChildScriptObj(std::uint32_t entry, void* parent, std::uint32_t pool, std::uint32_t stackSize,
                            int extraSize, int priority, std::uint32_t name,
                            void* parentThread);  // link/bridges/gamecore_to_manager.h (0x4010B790)

extern std::uint32_t g_scrIntrDefGameNewStart;   // = *(&ScrIntrDef_GAME_NEWSTART)  (link_globals.cpp)
extern std::uint32_t g_scrIntrDefGameLoadStart;  // = *(&ScrIntrDef_GAME_LOADSTART) (link_globals.cpp)
void scrInit(void* self);                        // gamecore:: (scr_condition.h:2557)
void scrRun();                                   // gamecore:: (scr_condition.h:2550)

inline void bgmPlay(float vol, char* bgmWork);  // audio/bgm_play.h

// Exact port of initScriptAndSetFlag (RETAIL GAMECORE 0x4011DD48)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4011A9A0 -- plays the PRESS_START BGM it moves to 0x4022CCCC, stores the horse choice
// UPGRADED: mods -- initScriptAndSetFlag is hookable
inline void initScriptAndSetFlag() {
    AOM_MOD_HOOK(initScriptAndSetFlag);
    using ::kernel::ps2mem::ps2ptr;
    scrInit(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    std::int32_t* const pressStartBgm = &buttonBgm();
    if (*pressStartBgm != 0) {
        bgmPlay(100.0f, ps2ptr<char>(static_cast<std::uint32_t>(*pressStartBgm)));
        const std::int32_t bgm = *pressStartBgm;
        *pressStartBgm = 0;
        buttonBgmPlay() = bgm;
    }
    opflowSelector() = 1;
    opflowHorseSelect() = ::manager::spriteMenuObjPadChangeHorse();
}
// Exact port of initScriptAndSetState2 (PREVIEW GAMECORE 0x4011A9D0), unnamed FUN_4011a9d0: scrInit(self); *selector = 2 (GAME_LOADSTART)
// Name invented: not in the binary
// UPGRADED: mods -- initScriptAndSetState2 is hookable
inline void initScriptAndSetState2() {
    AOM_MOD_HOOK(initScriptAndSetState2);
    void* context = ::kernel::ps2mem::ps2ptr<void>(
        static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));  // 0x4011a9d8 jal 0x4001c5d8
    scrInit(context);                                                   // 0x4011a9e0 jal 0x401874e8 (a0 = self)
    opflowSelector() = 2;                                               // 0x4011a9f4 sw v0(=2),0x49f0(sect11)
}
// Exact port of scriptMainThreadEntry (PREVIEW GAMECORE 0x4011AA00)
// Name invented: not in the binary
// UPGRADED: mods -- scriptMainThreadEntry is hookable
[[noreturn]] inline void scriptMainThreadEntry() {
    AOM_MOD_HOOK(scriptMainThreadEntry);
    void* self = reinterpret_cast<void*>(static_cast<std::uintptr_t>(
        static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));  // s0 — this sub-thread (a1)
    scrInit(self);
    const std::int32_t selfObj = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(self));
    ::scriptIntrEntryJump(
        g_scrIntrDefGameNewStart, selfObj,
        static_cast<int>(cell::gamecore::scrIntrNewStartContext));  // 0x4011aa24 lw a0,0(NEWSTART); 0x4011aa30 jal
    ::scriptIntrEntryJump(
        g_scrIntrDefGameLoadStart, selfObj,
        static_cast<int>(cell::gamecore::scrIntrLoadStartContext));  // 0x4011aa40 lw a0,0(LOADSTART); 0x4011aa48 jal
    for (;;)
        ::gamecore::scrRun();  // perpetual script loop
}

}  // namespace gamecore
