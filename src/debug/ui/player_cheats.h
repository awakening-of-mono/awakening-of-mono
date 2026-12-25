#pragma once
#if AOM_DEBUG_TOOLS

#include <cstdint>
#include "../../manager/input/pad_manager_data.h"
#include <cstdio>
#include <cstdlib>
#include <SDL.h>
#include "debug_ui.h"
#include "../harness/pad_script.h"
#include "../player_cheats_backend.h"

namespace manager {
namespace player_cheats_detail {

inline std::uint32_t rd32(std::uint32_t a) {
    return *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(a));
}
// The player's max HP is zero until initializePlayerState fills FWork; g_playerScharObj_host
// cannot be the test, because only the host boot bridge sets it, not nico_playerstart.
inline bool playerPresent() {
    return rd32(cell::gamecore::gameFWorkTable) != 0 && ::gamecore::getPlayerMaxHp() > 0.0f;
}

// gcGlobalVar+0x314 / +0x310: the pad bit indices handleWeaponSelectionChange tests.
constexpr std::uint32_t kWeaponNextKey =
    (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, playerControlButtonContext) + 4);
constexpr std::uint32_t kWeaponPrevKey =
    (cell::gamecore::gcGlobalVar + offsetof(::gamecore::GcGlobalVar, playerControlButtonContext));
constexpr std::uint32_t kMutekiCell = cell::gamecore::mutekiMode;

// padManagerData's words hold pad 0's buttons byte-swapped against kernel::PadButton: injecting
// PadButton::CIRCLE (0x2000) shows up as 0x0020 at +8. So history bit 13 is d-pad Right.
inline const char* padBitName(std::uint32_t bit) {
    static const char* const kNames[16] = {"L2",     "R2", "L1", "R1",    "Triangle", "Circle", "Cross", "Square",
                                           "Select", "L3", "R3", "Start", "Up",       "Right",  "Down",  "Left"};
    return bit < 16 ? kNames[bit] : "?";
}

// IDs index SH_WeaponListDEFAULT; names are the table's own EUC-JP strings.
inline const char* weaponLabel(int id) {
    static const char* const kNames[10] = {"-",       "sword",         "sun sword",     "Ico sword",  "bow",
                                           "harpoon", "whistling bow", "explosive bow", "bare hands", "torch"};
    return (id >= 0 && id <= 9) ? kNames[id] : "none";
}

inline void pressWeaponKey(bool next) {
    const std::uint32_t bit = rd32(next ? kWeaponNextKey : kWeaponPrevKey);
    if (bit >= 16)
        return;
    const std::uint32_t historyBit = 1u << bit;
    ::aom::dbg::padInjectBits() = static_cast<std::uint16_t>((historyBit >> 8) | (historyBit << 8));
    ::aom::dbg::padInjectTicks() = 4;
}

inline void logState(const char* tag) {
    SDL_Log("[player-cheats] %s hp=%.2f maxHp=%.2f grip=%.2f maxGrip=%.2f "
            "weapon=%d prev=%d muteki=%d keyNext=%u keyPrev=%u pressed=0x%08x",
            tag, ::gamecore::getPlayerHp(), ::gamecore::getPlayerMaxHp(), ::gamecore::getPlayerGrip(),
            ::gamecore::getPlayerMaxGrip(), ::gamecore::getSelectWeapon(),
            static_cast<int>(rd32(cell::gamecore::selectWeaponPrev)), static_cast<int>(rd32(kMutekiCell)),
            rd32(kWeaponNextKey), rd32(kWeaponPrevKey), ::manager::padManagerData()->state.pressed);
}

// The AOM_PLAYER_CHEATS_TEST pass: each step logs the field before and after its write.
inline void selfTest(long frame) {
    static const long start = [] {
        const char* e = std::getenv("AOM_PLAYER_CHEATS_TEST");
        return e ? std::strtol(e, nullptr, 10) : -1L;
    }();
    if (start < 0 || frame < start)
        return;
    const long step = frame - start;
    static int lastWeapon = -2;
    switch (step) {
    case 0:
        logState("initial");
        for (int id = 1; id <= 9; ++id) {
            const std::uint32_t name = ::gamecore::getWeaponName(id);
            const char* str = (name >= 0x10000u && name < ::kernel::ps2mem::HOST_REGIONS_END)
                                  ? reinterpret_cast<const char*>(static_cast<std::uintptr_t>(name))
                                  : "";
            SDL_Log("[player-cheats] weapon %d name=0x%08x '%.24s' possessed=%lld", id, name, str,
                    static_cast<long long>(chkPossessWeapon(id)));
        }
        break;
    case 1:
        ::gamecore::setPlayerHp(::gamecore::getPlayerMaxHp() * 0.5f);
        logState("setHp(max/2)");
        break;
    case 2:
        ::gamecore::setPlayerHp(::gamecore::getPlayerMaxHp());
        logState("refillHp");
        break;
    case 3:
        ::gamecore::setPlayerMaxHp(::gamecore::_gameFWorkChk(0x0b) + 50.0f);
        logState("setMaxHp(+50)");
        break;
    case 4:
        ::gamecore::setPlayerMaxGrip(::gamecore::getPlayerMaxGrip() + 50.0f);
        logState("setMaxGrip(+50)");
        break;
    case 5:
        ::gamecore::setPlayerGrip(0.0f);
        logState("setGrip(0)");
        break;
    case 6:
        ::manager::debugUI().cheatInfiniteGrip = true;
        break;
    case 8:
        logState("infiniteGrip");
        ::manager::debugUI().cheatInfiniteGrip = false;
        break;
    case 10:
        lastWeapon = ::gamecore::getSelectWeapon();
        pressWeaponKey(true);
        logState("pressNext");
        break;
    case 20:
        ::gamecore::setPlayerHp(10.0f);
        ::manager::debugUI().cheatInfiniteHp = true;
        logState("setHp(10)+infiniteHp");
        break;
    case 22:
        logState("infiniteHp");
        ::manager::debugUI().cheatInfiniteHp = false;
        break;
    case 400:
        pressWeaponKey(::gamecore::getSelectWeapon() == 1);
        logState("toggleSwordBow");
        break;
    default:
        break;
    }
    if (step > 10 && step < 800) {
        if (::manager::padManagerData()->state.pressed != 0 && step < 20)
            logState("pressed");
        if (::gamecore::getSelectWeapon() != lastWeapon) {
            lastWeapon = ::gamecore::getSelectWeapon();
            logState("weaponChanged");
        }
    }
}

}  // namespace player_cheats_detail

inline void DebugUI::tickPlayerCheats() {
    namespace D = player_cheats_detail;
    static long presentFrames = 0;
    static long frame = 0;
    ++frame;
    if (!D::playerPresent()) {
        presentFrames = 0;
        return;
    }
    if (cheatInfiniteGrip)
        ::gamecore::setPlayerGrip(::gamecore::getPlayerMaxGrip());
    if (cheatInfiniteHp)
        ::gamecore::setPlayerHp(::gamecore::getPlayerMaxHp());
    D::selfTest(presentFrames++);
    ::aom::dbg::player_cheats::tick(frame);
}

inline void DebugUI::drawPlayerCheats() {
#if HAS_IMGUI
    namespace D = player_cheats_detail;
    if (!ImGuiDrv::shown(showPlayerCheats))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(380, 400), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Player cheats", &showPlayerCheats)) {
        ImGuiDrv::End();
        return;
    }
    if (!D::playerPresent()) {
        ImGui::TextDisabled("Player state not initialised yet (max HP is 0).");
        ImGuiDrv::End();
        return;
    }

    ImGui::SeparatorText("Health");
    float hp = ::gamecore::getPlayerHp();
    const float maxHp = ::gamecore::getPlayerMaxHp();
    if (ImGuiDrv::SliderFloat("HP", &hp, 0.0f, maxHp, "%.1f"))
        ::gamecore::setPlayerHp(hp);
    if (ImGuiDrv::Button("Refill HP"))
        ::gamecore::setPlayerHp(maxHp);
    ImGui::SameLine();
    ImGuiDrv::Checkbox("Infinite health", &cheatInfiniteHp);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Re-asserts setPlayerHp(getPlayerMaxHp()) every frame. It cannot stop\n"
                          "a lethal hit or fall: the game over runs in the frame of the hit.");
    float maxHpWork = maxHp;
    if (ImGuiDrv::InputFloat("Max HP", &maxHpWork, 10.0f, 100.0f, "%.1f"))
        ::gamecore::setPlayerMaxHp(maxHpWork);

    ImGui::SeparatorText("Grip");
    float grip = ::gamecore::getPlayerGrip();
    const float maxGrip = ::gamecore::getPlayerMaxGrip();
    if (ImGuiDrv::SliderFloat("Grip", &grip, 0.0f, maxGrip, "%.1f"))
        ::gamecore::setPlayerGrip(grip);
    if (ImGuiDrv::Button("Refill grip"))
        ::gamecore::setPlayerGrip(maxGrip);
    ImGui::SameLine();
    ImGuiDrv::Checkbox("Infinite grip", &cheatInfiniteGrip);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Re-asserts setPlayerGrip(getPlayerMaxGrip()) every frame.\n"
                          "getGripCalcCancelMode's flag has no reader in the game.");
    float vitality = maxGrip;
    if (ImGuiDrv::InputFloat("Max grip", &vitality, 10.0f, 100.0f, "%.1f"))
        ::gamecore::setPlayerMaxGrip(vitality);

    ImGui::SeparatorText("Weapon");
    const int weapon = ::gamecore::getSelectWeapon();
    ImGui::Text("Selected weapon %d (%s), previous %d", weapon, D::weaponLabel(weapon),
                static_cast<int>(D::rd32(cell::gamecore::selectWeaponPrev)));
    // The table cycles 1 sword -> 4 bow -> 8 bare hands with the starting kit; one press of the
    // right key moves between sword and bow from any of the three.
    if (ImGuiDrv::Button("Toggle sword / bow"))
        D::pressWeaponKey(weapon == 1);
    char label[64];
    std::snprintf(label, sizeof label, "Next weapon (%s)", D::padBitName(D::rd32(D::kWeaponNextKey)));
    if (ImGuiDrv::Button(label))
        D::pressWeaponKey(true);
    ImGui::SameLine();
    std::snprintf(label, sizeof label, "Previous weapon (%s)", D::padBitName(D::rd32(D::kWeaponPrevKey)));
    if (ImGuiDrv::Button(label))
        D::pressWeaponKey(false);
    ImGui::TextDisabled("Presses the game's own weapon key for 4 pad ticks.");

    namespace B = ::aom::dbg::player_cheats;
    ImGui::SeparatorText("Invincibility");
    ImGuiDrv::Checkbox("Invincible", &B::invincible().on);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Clears the player's damage-target byte (character class +0x532), which\n"
                          "the game's damage filters test: colossus attacks no longer land.\n"
                          "Falls and other self-damage still hurt; use Cannot die for those.");
    ImGui::SameLine();
    ImGuiDrv::Checkbox("Cannot die", &B::cannotDie().on);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The Start pause is unavailable while this is on.\n"
                          "Clears playerEnableDeath, the guard the game clears while a colossus\n"
                          "dies: lethal damage leaves 0.01 HP instead of a game over.");
    ImGui::TextDisabled("Original menu muteki flag = %d (no code in the game reads it).",
                        static_cast<int>(D::rd32(D::kMutekiCell)));

    ImGui::SeparatorText("Speed");
    const auto speedRow = [](const char* label, const char* reset, B::MotionSpeed& s) {
        ImGuiDrv::SliderFloat(label, &s.ratio, 0.25f, 4.0f, "%.2fx", ImGuiSliderFlags_Logarithmic);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Scales the character's motion play ratio (character class +0x524)\n"
                              "through SCRSetCharaMotionPlaySpeedRatioDirect. Movement is root\n"
                              "motion, so ground speed follows the animation rate.");
        ImGui::SameLine();
        if (ImGuiDrv::Button(reset))
            s.ratio = 1.0f;
    };
    speedRow("Wander", "1x##wander", B::playerSpeed());
    speedRow("Agro", "1x##agro", B::horseSpeed());
    ImGuiDrv::End();
#endif
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
