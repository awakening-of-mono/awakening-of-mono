// Co-op at a shrine (PC upgrade, setting coop; no PS2 equivalent): either player's pray opens the save menu,
// which that player's pad drives, and a player may change character there.
// - Player 2: the change applies when the save menu closes. P2 and horse 2 go (coop_detail::despawn), the P2
//   pack for the new pair is put in place, and they come back (aom_coopSpawnSecondPair), P2 where it prayed.
// - Player 1: P1's character is the resident player stages (182-185), loaded again only on the way into play
//   (titleCharacterReloadPlayer at st_opflow's main_switch). The change applies through a save and a load
//   of that save: once the menu has saved, the game leaves as Quit Game does with the pause's Load armed on that
//   file (pause_save_ui_backend.h), and the load plays as the new pick.
#pragma once
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>
#include <SDL.h>
#include "../../kernel/platform/coop_colossus_backend.h"
#include "../../kernel/platform/coop_hint_backend.h"
#include "coop_character.h"
#include "../../manager/geometry/layout_class_struct.h"

extern "C" void DebugSetObjectGeometry(std::uint64_t obj, void* matrix, float* position);

namespace gamecore {

namespace coop_shrine_detail {

struct State {
    std::string inPlay[2];    // each player's character when the menu opened
    bool p1Reload = false;    // player 1's pick applies through the save's load
    std::int32_t saved = -1;  // the file the menu saved, -1 none
};
inline State& state() {
    static State s;
    return s;
}

// The prays that asked for a save menu while one was up: they opened none and end with it.
struct Asked {
    bool waits[::kernel::platform::coop::kLocalPlayers] = {};
    bool pending = false;  // a menu was asked for and has not started yet, since `at`
    std::int32_t at = 0;
};
inline Asked& asked() {
    static Asked a;
    return a;
}

// Frames in which a menu that was asked for starts; past them it never will.
inline constexpr std::int32_t kMenuStartFrames = 30;

inline bool menuUp() {
    const Asked& a = asked();
    return ::kernel::platform::coop::state().saveMenu != 0 || (a.pending && ::vIntrCount() - a.at < kMenuStartFrames);
}

// The save menu is over: every other player who prayed for it gets up too. SCRPlayerPrayEnd lasts one frame and a
// pray still in its first motion passes it over, so the reviver's tick raises it until the pray is over.
inline void endPrays(int saver) {
    namespace coop = ::kernel::platform::coop;
    Asked& a = asked();
    for (int p = 0; p < coop::kLocalPlayers; ++p) {
        const bool waits = a.waits[p];
        a.waits[p] = false;
        const std::uint32_t obj = p == 0 ? coop::groupFirst(coop::kPlayerGroup) : coop::playerObject(p);
        const ::manager::CharacterClass* const cc =
            obj != 0 ? ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj)) : nullptr;
        if (cc == nullptr || !coopDown::modeIs(reinterpret_cast<const std::uint8_t*>(cc), "ControlMode_PLAYER_PRAY") ||
            !(waits || (p != saver && coopDown::motionIs(cc, "_pray_loop."))))
            continue;
        coopDown::Reviver& r = coopDown::reviver(p);
        r.obj = obj;
        r.praying = false;
        r.ending = true;
        SDL_Log("[coop-shrine] player %d's pray ends with the save menu", p + 1);
    }
}

// Player 2 back where it prayed, its orientation kept, its camera reset behind it.
inline void putP2(const float* pos, const float* q) {
    namespace coop = ::kernel::platform::coop;
    const std::uint32_t p2 = coop::playerObject(1);
    if (p2 == 0)
        return;
    alignas(16) float quat[4], p[4] = {pos[0], pos[1], pos[2], 1.0f};
    std::memcpy(quat, q, sizeof quat);
    const coop::Scope scope(1);
    ::manager::ForceUnparentLayoutObj(static_cast<std::int32_t>(p2));
    DebugSetObjectGeometry(p2, quat, p);
    ::reset_game_camera(static_cast<char*>(::get_game_camera(::gamecore::get_main_cameraman())));
}

inline void applyP2() {
    namespace coop = ::kernel::platform::coop;
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t p2 = coop::playerObject(1);
    float pos[3] = {};
    alignas(16) float q[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    bool here = coopObjPos(p2, pos);
    if (here) {
        const std::uint32_t lc = static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<std::uint8_t>(p2))));
        ::manager::LayoutClass* const lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(lc);
        here = lc != 0 && lcObj->quatPtr.addr != 0;
        if (here)
            std::memcpy(q, ps2ptr<float>(lcObj->quatPtr.addr), sizeof q);
    }
    coop_detail::despawn("character change");
    aom_coopPacksPut();
    aom_coopSpawnSecondPair();
    if (here)
        putP2(pos, q);
    SDL_Log("[coop-shrine] player 2 plays as %s%s; P2=0x%08x at (%.2f %.2f %.2f)", coopCharacter(1).c_str(),
            coopMixedCharacters() ? " (P2 pack)" : "", static_cast<unsigned>(coop::playerObject(1)), pos[0], pos[1],
            pos[2]);
}

// The save's load, as the pause's Load leaves the game: the file armed, Quit Game's GAME_CANCEL. The session
// plays as the new pick from the load (the virtual disc switched now: nothing of the character loads before
// the title's main_switch reloads the player stages).
inline void applyP1(std::int32_t file) {
    const std::string name = coopCharacter(0);
    aom_coopCharacterStart();
    pauseLoadArm(0, file);
    ::manager::scriptIntrSignal(
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScrIntrDef_GAME_CANCEL")));
    SDL_Log("[coop-shrine] player 1 plays as %s: the game loads save file %d", name.c_str(), static_cast<int>(file));
}

}  // namespace coop_shrine_detail

// The characters `player` may change to: Wander and the installed ones, beside any partner pick (a pair's P2 pack
// is built when the change comes into force, aom_coopPacksPut).
inline std::vector<std::string> aom_coopShrineChoices(int) {
    return coopCharacterChoices();
}

inline std::string aom_coopShrineCurrent(int player) {
    return coopCharacter(player);
}

// The save menu's choice: the pick (and its setting) at once, so a save the menu then makes records it; player 2's
// character changes when the menu closes, player 1's through that save's load.
inline void aom_coopShrinePick(int player, const std::string& name) {
    coop_shrine_detail::State& s = coop_shrine_detail::state();
    coopSetCharacter(player, name);
    if (player == 0)
        s.p1Reload = name != s.inPlay[0];
    SDL_Log("[coop-shrine] player %d chooses %s%s", player + 1, name.c_str(),
            name == s.inPlay[player] ? " (in play already)"
            : player == 0            ? " (applies through the save's load)"
                                     : " (applies when the menu closes)");
}

// mc_save_scr_begin (the check object's CHECK_NML row, run in player 1's context whoever prayed): the save
// menu belongs to the player in PRAY, player 1 when both or neither are. False while a save menu is up: a second one
// would share its work block, and its card requests would find mcMsgQueue's one place taken and stop the game (a lone
// sender iosSendMsg blocks is never woken).
inline bool aom_coopNoteSaver(std::uint32_t checkObj) {
    namespace coop = ::kernel::platform::coop;
    namespace D = coop_shrine_detail;
    if (coop::playerObject(1) == 0)
        return true;
    auto praying = [](std::uint32_t obj) {
        const std::uint8_t* const cc =
            obj != 0
                ? reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(obj)))
                : nullptr;
        return cc != nullptr && coopDown::modeIs(cc, "ControlMode_PLAYER_PRAY");
    };
    const bool p1 = praying(coop::groupFirst(coop::kPlayerGroup)), p2 = praying(coop::playerObject(1));
    if (D::menuUp()) {
        D::asked().waits[0] = D::asked().waits[0] || p1;
        D::asked().waits[1] = D::asked().waits[1] || p2;
        SDL_Log("[coop-shrine] check object 0x%08x: a save menu is up already", static_cast<unsigned>(checkObj));
        return false;
    }
    D::asked() = D::Asked{};
    D::asked().pending = true;
    D::asked().at = ::vIntrCount();
    coop::hints().saver = (p2 && !p1) ? 1 : 0;
    SDL_Log("[coop-shrine] check object 0x%08x opens the save menu: player 1 %s, player 2 %s -> player %d's",
            static_cast<unsigned>(checkObj), p1 ? "prays" : "does not pray", p2 ? "prays" : "does not pray",
            coop::hints().saver + 1);
    return true;
}

// aom_coopSaveRecordWrite: the menu saved file `slot`.
inline void aom_coopShrineSaved(std::int32_t slot) {
    coop_shrine_detail::state().saved = slot;
}

// memoryCardSaveScript, as it starts: the player whose pray opened it drives it with that player's pad.
// Name invented: not in the binary
inline int coopSaveMenuBegin(std::uint32_t self) {
    namespace coop = ::kernel::platform::coop;
    coop_shrine_detail::state() = coop_shrine_detail::State{};
    coop_shrine_detail::asked().pending = false;
    coop::state().saveMenu = self;
    for (int p = 0; p < 2; ++p)
        coop_shrine_detail::state().inPlay[p] = coopCharacter(p);
    const int saver = coop::playerObject(1) != 0 ? coop::hints().saver : -1;
    if (saver == 1)
        coop::padTagObject(self, 1);
    if (saver >= 0)
        SDL_Log("[coop-shrine] save menu 0x%08x opened by player %d's pray: pad %d drives it",
                static_cast<unsigned>(self), saver + 1, saver + 1);
    return saver;
}

inline void aom_statsSaveMenuEnd(int saver);  // gamecore/ui/stats_triggers_backend.h

// memoryCardSaveScript, after its loop: the character changes chosen in it.
// Name invented: not in the binary
inline void coopSaveMenuEnd(std::uint32_t self, int saver) {
    namespace coop = ::kernel::platform::coop;
    namespace D = coop_shrine_detail;
    coop::padUntagObject(self);
    coop::state().saveMenu = 0;
    if (coop::playerObject(1) != 0)
        D::endPrays(saver);
    coop::hints().saver = -1;
    D::State s = D::state();
    D::state() = D::State{};
    aom_statsSaveMenuEnd(saver);
    if (saver < 0)
        return;
    if (s.p1Reload) {
        if (s.saved >= 0) {
            D::applyP1(s.saved);
        } else {
            SDL_Log("[coop-shrine] player 1 chose %s but the menu saved nothing: player 1 stays %s",
                    coopCharacter(0).c_str(), s.inPlay[0].c_str());
            coopSetCharacter(0, s.inPlay[0]);
        }
    }
    if (coopCharacter(1) != s.inPlay[1] && !(s.p1Reload && s.saved >= 0))
        D::applyP2();
}

}  // namespace gamecore
