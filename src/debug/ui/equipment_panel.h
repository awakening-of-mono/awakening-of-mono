#pragma once
#if AOM_DEBUG_TOOLS

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <SDL.h>
#include "debug_ui.h"
#include "../../gamecore/ui/achievements_backend.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../gamecore/script/character_work_struct.h"

namespace manager {
namespace equipment_detail {

enum class Kind { Weapon, Accessory, Horse, Feature };

struct Item {
    int omake;  // GET / SELECT bit id
    Kind kind;
    int weapon;  // SH_WeaponListDEFAULT row, weapons only
    const char* label;
    const char* detail;
};

// Order: the weapon table, then the item-menu-only ids, then the horse group.
inline const Item* items(int& n) {
    static const Item kItems[] = {
        {21, Kind::Weapon, 1, "sword", "starting kit"},
        {22, Kind::Weapon, 2, "sun sword", "item menu"},
        {23, Kind::Weapon, 3, "Ico's sword", "item menu"},
        {17, Kind::Weapon, 4, "bow", "starting kit"},
        {20, Kind::Weapon, 5, "harpoon", "item menu"},
        {19, Kind::Weapon, 6, "whistling-arrow bow", "item menu"},
        {18, Kind::Weapon, 7, "explosive-arrow bow", "item menu"},
        {15, Kind::Weapon, 8, "bare hands", "starting kit"},
        {16, Kind::Weapon, 9, "torch", "SCRPlayerPickUp; dropped when another weapon is set up"},
        {1, Kind::Accessory, 0, "accessory A1", "chara 0xB5, damage taken x0.8"},
        {2, Kind::Accessory, 0, "accessory A2", "chara 0xB6, damage to boss x1.2"},
        {3, Kind::Accessory, 0, "accessory A3", "chara 0xB7, damage to boss x1.2"},
        {4, Kind::Accessory, 0, "accessory A4", "chara 0xB8, damage to boss x1.2"},
        {5, Kind::Accessory, 0, "accessory B5", "chara 0xB9, damage taken x0.8"},
        {6, Kind::Accessory, 0, "accessory B6", "chara 0xBA, damage to boss x1.2"},
        {7, Kind::Accessory, 0, "invisibility (B7)", "equipmentInvisibilityCloak, nico_hydePlayer"},
        {24, Kind::Feature, 0, "parachute", "SCRPlayerParachute, read every frame"},
        {26, Kind::Feature, 0, "boss subjective camera", "read at stage start"},
        {27, Kind::Feature, 0, "map: fruit markers", "pause map, after one clear"},
        {28, Kind::Feature, 0, "map: lizard markers", "pause map, after one clear"},
        {8, Kind::Horse, 0, "horse WHITE", "gStatReloadHorseChara swaps the horse chara"},
        {9, Kind::Horse, 0, "horse BROWN", "gStatReloadHorseChara swaps the horse chara"},
        {10, Kind::Horse, 0, "horse ICO", "gStatReloadHorseChara swaps the horse chara"},
    };
    n = static_cast<int>(sizeof kItems / sizeof kItems[0]);
    return kItems;
}

inline std::uint32_t rd32(std::uint32_t a) {
    return *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(a));
}

inline bool owned(int id) {
    return ::gamecore::_omakeGetFlagChk(static_cast<std::uint32_t>(id)) != 0;
}
inline bool selected(int id) {
    return ::gamecore::_omakeSelectFlagChk(id) != 0;
}

inline std::uint32_t playerObj() {
    return static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))));
}

// SCRPlayerGetWeapon spins on scrRun until the player's script character class +0x1200 (its AIWork) is
// set; the host frame is no fiber, so it is only called once that cell is non-zero.
inline bool playerReady() {
    const std::uint32_t obj = playerObj();
    if (obj == 0 || ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type != ::kernel::kScriptCharObj)
        return false;
    return ::kernel::ps2mem::ps2ptr<const ::manager::ScriptCharObj>(obj)->scriptCharacter20.aiWork.addr != 0 &&
           rd32(cell::gamecore::gameFWorkTable) != 0 && ::gamecore::getPlayerMaxHp() > 0.0f;
}

inline void give(const Item& it) {
    ::gamecore::achievements::taint("equipment panel");
    ::gamecore::_omakeGetFlagSet(it.omake);
}

inline std::int32_t horseChara() {
    return static_cast<std::int32_t>(rd32(cell::gamecore::currentHorseCharaId));
}

// The first object of a group and its layout position (GetLayoutClass(obj)+0x134).
inline std::uint32_t groupPos(std::uint32_t group, float out[3]) {
    const std::uint32_t obj = static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(group));
    const std::int32_t lc = obj ? static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
                                      ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))))
                                : 0;
    ::manager::LayoutClass* const lcObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(lc));
    const std::uint32_t pp = lc ? lcObj->posPtr.addr : 0u;
    const float* p = pp ? reinterpret_cast<const float*>(static_cast<std::uintptr_t>(pp)) : nullptr;
    for (int i = 0; i < 3; ++i)
        out[i] = p ? p[i] : 0.0f;
    return obj;
}

inline void logHorseObj(const char* tag) {
    float h[3], pl[3];
    const std::uint32_t obj =
        groupPos(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->horseGroup)), h);
    groupPos(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)), pl);
    SDL_Log("[equip] %s: horse chara 0x%x, horse group obj 0x%08x at (%.2f, %.2f, %.2f), player at "
            "(%.2f, %.2f, %.2f)",
            tag, horseChara(), obj, h[0], h[1], h[2], pl[0], pl[1], pl[2]);
}

inline bool riding() {
    const std::uint32_t obj = playerObj();
    return obj && ::gamecore::nico_GetPlayerCharacterRidingHorseObject(obj) != 0;
}

inline bool& horseReloadBusy() {
    static bool busy = false;
    return busy;
}

inline void reloadHorseEntry(void*) {
    logHorseObj("before gStatReloadHorseChara");
    ::gamecore::gStatReloadHorseChara();
    logHorseObj("after  gStatReloadHorseChara");
    horseReloadBusy() = false;
}

inline bool canReloadHorse() {
    return horseChara() != 0 && !horseReloadBusy() && !riding();
}

inline void select(const Item& it, bool on) {
    if (on)
        ::gamecore::_omakeSelectFlagSet(it.omake);
    else
        ::gamecore::_omakeSelectFlagCls(it.omake);
    if (it.kind == Kind::Accessory)
        ::gamecore::gcCreateScriptObj(
            ::kernel::ps2mem::ps2ptr<void>(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::st_pausemenu_load_omake_chara)),
            reinterpret_cast<void*>(&loadOmakeReloadDone()), static_cast<int>(::kernel::rootPtn), 0x1000, 0, 8,
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(cell::gamecore::strStLoadOmake)));
    if (it.kind == Kind::Horse && canReloadHorse()) {
        horseReloadBusy() = true;
        ::gamecore::gcCreateScriptObj(reinterpret_cast<void*>(&reloadHorseEntry), nullptr,
                                      static_cast<int>(::kernel::rootPtn), 0x1000, 0, 8, nullptr);
    }
}

inline void hold(const Item& it) {
    if (it.kind == Kind::Weapon && playerReady())
        ::gamecore::SCRPlayerGetWeapon(it.weapon);
}

inline void giveAll() {
    int n = 0;
    const Item* list = items(n);
    for (int i = 0; i < n; ++i) {
        if (list[i].kind == Kind::Horse)
            continue;  // a radio group, not an unlock list
        give(list[i]);
        // Weapons are possessed by their SELECT bit (chkPossessWeapon); no radio group holds them.
        if (list[i].kind == Kind::Weapon && list[i].weapon != 9)
            ::gamecore::_omakeSelectFlagSet(list[i].omake);
    }
}

inline std::uint32_t aiWork() {
    const std::uint32_t obj = playerObj();
    return obj ? ::kernel::ps2mem::ps2ptr<const ::manager::ScriptCharObj>(obj)->scriptCharacter20.aiWork.addr : 0u;
}

inline void logState(const char* tag) {
    char get[48], sel[48];
    for (int b = 0; b < 4; ++b) {
        std::snprintf(get + b * 3, 4, "%02x ",
                      *::kernel::ps2mem::ps2ptr<const std::uint8_t>(cell::gamecore::omakeGetFlags + b));
        std::snprintf(sel + b * 3, 4, "%02x ",
                      *::kernel::ps2mem::ps2ptr<const std::uint8_t>(cell::gamecore::omakeSelectFlags + b));
    }
    const std::uint32_t ai = aiWork();
    ::gamecore::PlayerWork* const aiObj = ::kernel::ps2mem::ps2ptr<::gamecore::PlayerWork>(ai);
    const std::uint32_t curA = rd32(cell::gamecore::playerAccessoryCurA),
                        curB = rd32(cell::gamecore::playerAccessoryCurB);
    SDL_Log("[equip] %s get=[%s] select=[%s] horse=0x%x weapon=%d prev=%d ai70=%d ai7c=%d "
            "accA=0x%08x(chara 0x%x) accB=0x%08x(chara 0x%x) invis=%ld dmgToPlayer=%.2f dmgToBoss=%.2f",
            tag, get, sel, horseChara(), ::gamecore::getSelectWeapon(),
            static_cast<int>(rd32(cell::gamecore::selectWeaponPrev)),
            ai ? static_cast<int>(static_cast<const std::uint32_t>(aiObj->weaponType)) : -99,
            ai ? static_cast<int>(aiObj->weaponSet) : -99, curA, curA ? rd32(curA + 4u) : 0u, curB,
            curB ? rd32(curB + 4u) : 0u, static_cast<long>(::gamecore::_omakeSelectFlagChk(7)),
            ::gamecore::gStatGetPlayerAccessoriesDamgeRaitoToPlayer(),
            ::gamecore::gStatGetPlayerAccessoriesDamgeRaitoToBoss());
}

inline void logHorseTable() {
    const std::uint32_t n = ::gamecore::SH_HorseTypeDEFAULT[3], base = ::gamecore::SH_HorseTypeDEFAULT[4];
    for (std::uint32_t i = 0; i < n && base != 0; ++i)
        SDL_Log("[equip] SH_HorseTypeDEFAULT[%u] chara 0x%x omake %d", i, rd32(base + 20u * i),
                static_cast<int>(rd32(base + 20u * i + 4u)));
}

inline const Item& byOmake(int id) {
    int n = 0;
    const Item* list = items(n);
    for (int i = 0; i < n; ++i)
        if (list[i].omake == id)
            return list[i];
    return list[0];
}

// AOM_EQUIP_CLOAKS=<frame>: the Shaman cloak, the Force cloak, then neither, 900 frames apart; the state is logged
// halfway through each.
inline void cloakCycle(long frame) {
    static const long start = [] {
        const char* e = std::getenv("AOM_EQUIP_CLOAKS");
        return e ? std::strtol(e, nullptr, 10) : -1L;
    }();
    if (start < 0 || frame < start)
        return;
    const long step = frame - start;
    if (step == 0) {
        give(byOmake(5));
        give(byOmake(6));
        select(byOmake(5), true);
    } else if (step == 900) {
        ::gamecore::_omakeSelectFlagCls(5);
        select(byOmake(6), true);
    } else if (step == 1800) {
        select(byOmake(6), false);
    } else if (step == 450 || step == 1350 || step == 2250) {
        logState("cloak cycle");
        SDL_Log("[equip] cloak cycle step %ld frame %ld", step, frame);
        if (const char* shot = std::getenv("AOM_EQUIP_SHOT")) {
            char path[512];
            std::snprintf(path, sizeof path, "%s_cloak_%ld.png", shot, step);
            bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path);
        }
    }
}

// The AOM_EQUIP_TEST pass. Weapon holds are spaced so the model swap shows in a screenshot.
inline void selfTest(long frame) {
    static const long start = [] {
        const char* e = std::getenv("AOM_EQUIP_TEST");
        return e ? std::strtol(e, nullptr, 10) : -1L;
    }();
    // AOM_EQUIP_TEST_STOP=<step>: no step after it (0: every item owned, nothing worn).
    static const long stop = [] {
        const char* e = std::getenv("AOM_EQUIP_TEST_STOP");
        return e ? std::strtol(e, nullptr, 10) : -1L;
    }();
    if (start < 0 || frame < start || (stop >= 0 && frame - start > stop))
        return;
    const long step = frame - start;
    auto act = [](const char* what, auto fn) {
        char b[96];
        std::snprintf(b, sizeof b, "before %s", what);
        logState(b);
        fn();
        std::snprintf(b, sizeof b, "after  %s", what);
        logState(b);
    };
    // AOM_EQUIP_SHOT=<prefix>: a backbuffer PNG before the horse steps and after each reload.
    if (step == 690 || step == 815 || step == 935 || step == 1055) {
        logHorseObj("shot");
        if (const char* shot = std::getenv("AOM_EQUIP_SHOT")) {
            char path[512];
            std::snprintf(path, sizeof path, "%s_%ld.png", shot, step);
            bgfx::requestScreenShot(BGFX_INVALID_HANDLE, path);
        }
    }
    switch (step) {
    case 0:
        act("giveAll", [] { giveAll(); });
        break;
    case 30:
        act("hold bow(4)", [] { hold(byOmake(17)); });
        break;
    case 150:
        act("hold sun sword(2)", [] { hold(byOmake(22)); });
        break;
    case 270:
        act("hold harpoon(5)", [] { hold(byOmake(20)); });
        break;
    case 390:
        act("select accessory A1", [] { select(byOmake(1), true); });
        break;
    case 450:
        act("select accessory B6", [] { select(byOmake(6), true); });
        break;
    case 510:
        act("select invisibility B7", [] { select(byOmake(7), true); });
        break;
    case 570:
        act("deselect invisibility B7", [] { select(byOmake(7), false); });
        break;
    case 630:
        act("hold sword(1)", [] { hold(byOmake(21)); });
        break;
    case 699:
        logHorseTable();
        break;
    case 700:
        act("select horse WHITE(8)", [] { select(byOmake(8), true); });
        break;
    case 820:
        act("select horse ICO(10)", [] { select(byOmake(10), true); });
        break;
    case 940:
        act("deselect horse ICO(10)", [] { select(byOmake(10), false); });
        break;
    case 1060:
        logState("final");
        break;
    default:
        break;
    }
}

}  // namespace equipment_detail

inline void DebugUI::tickEquipment() {
    namespace D = equipment_detail;
    // The OP1 attract has its own player object; New Game creates another, which restarts the count.
    static long readyFrames = 0;
    static std::uint32_t lastObj = 0;
    if (!D::playerReady()) {
        readyFrames = 0;
        return;
    }
    if (D::playerObj() != lastObj) {
        lastObj = D::playerObj();
        readyFrames = 0;
    }
    D::cloakCycle(readyFrames);
    D::selfTest(readyFrames++);
}

inline void DebugUI::drawEquipment() {
#if HAS_IMGUI
    namespace D = equipment_detail;
    if (!ImGuiDrv::shown(showEquipment))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(560, 600), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Equipment", &showEquipment)) {
        ImGuiDrv::End();
        return;
    }
    const bool ready = D::playerReady();
    if (!ready)
        ImGui::TextColored(ImVec4(1, 0.7f, 0.3f, 1), "No player AIWork yet: Hold is disabled");
    ImGui::Text("Held weapon %d (previous %d)", ::gamecore::getSelectWeapon(),
                static_cast<int>(D::rd32(cell::gamecore::selectWeaponPrev)));
    if (ImGuiDrv::Button("Give all##equip"))
        D::giveAll();
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Sets every item's GET bit (horses excepted) and every weapon's\n"
                          "SELECT bit, which is what the weapon cycle tests for possession.");
    ImGui::TextDisabled("Owned = GET bit. Selected = SELECT bit (item menu tick). Fruit, lizard\n"
                        "tails and pickup spawning have no object-free game path: see the doc.");

    int n = 0;
    const D::Item* list = D::items(n);
    const char* const kHeads[] = {"Weapons", "Accessories (item menu)", "Item-menu features",
                                  "Horse coat (radio 8..14)"};
    const D::Kind kKinds[] = {D::Kind::Weapon, D::Kind::Accessory, D::Kind::Feature, D::Kind::Horse};
    for (int g = 0; g < 4; ++g) {
        ImGui::PushID(g);
        if (ImGuiDrv::CollapsingHeader(kHeads[g], ImGuiTreeNodeFlags_DefaultOpen)) {
            if (kKinds[g] == D::Kind::Horse) {
                ImGui::Text("Loaded horse chara 0x%x", D::horseChara());
                if (D::horseChara() == 0)
                    ImGui::TextDisabled("No horse loaded: the coat applies at the next stage load.");
                else if (D::riding())
                    ImGui::TextColored(ImVec4(1, 0.7f, 0.3f, 1), "Riding: dismount, then Select again "
                                                                 "(or the coat applies at the next stage load).");
                else if (D::horseReloadBusy())
                    ImGui::TextDisabled("gStatReloadHorseChara running...");
                else
                    ImGui::TextDisabled("Select swaps the horse now (gStatReloadHorseChara); it respawns\n"
                                        "at its stagecore spawn point.");
            }
            for (int i = 0; i < n; ++i) {
                const D::Item& it = list[i];
                if (it.kind != kKinds[g])
                    continue;
                ImGui::PushID(it.omake);
                const bool own = D::owned(it.omake), sel = D::selected(it.omake);
                ImGui::BeginDisabled(own);
                if (ImGuiDrv::SmallButton("Give"))
                    D::give(it);
                ImGui::EndDisabled();
                ImGui::SameLine();
                if (ImGuiDrv::SmallButton(sel ? "Deselect" : "Select"))
                    D::select(it, !sel);
                if (it.kind == D::Kind::Weapon) {
                    ImGui::SameLine();
                    ImGui::BeginDisabled(!ready);
                    if (ImGuiDrv::SmallButton("Hold"))
                        D::hold(it);
                    ImGui::EndDisabled();
                }
                ImGui::SameLine();
                const bool held = it.kind == D::Kind::Weapon && ::gamecore::getSelectWeapon() == it.weapon;
                ImGui::Text("%2d %-22s %s %s%s", it.omake, it.label, own ? "owned" : "-----",
                            sel ? "selected" : "--------", held ? "  HELD" : "");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s", it.detail);
                ImGui::PopID();
            }
        }
        ImGui::PopID();
    }
    ImGuiDrv::End();
#endif
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
