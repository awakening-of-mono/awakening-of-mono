#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)

#include "debug_ui.h"
#include "debug_icons.h"
#include "../mc_read_backend.h"
#include "../../kernel/platform/mod_lua_backend.h"
#include <initializer_list>

namespace aom::dbg {
inline void drawPostGameUnlockMenu();  // post_game_unlocks.h
}

namespace manager {

#if HAS_IMGUI
namespace menu_bar {

constexpr int kDebugParamRows = static_cast<int>(sizeof(orig::kDebugParam) / sizeof(orig::kDebugParam[0]));

// AOM_DEBUG_MENU_OPEN="<menu>[/<submenu>]" holds that dropdown open, for --screenshot runs.
inline void envOpen(const char* label, int level) {
    static const char* const spec = std::getenv("AOM_DEBUG_MENU_OPEN");
    if (!spec)
        return;
    const char* part = spec;
    for (int l = 0; l < level && part; ++l) {
        part = std::strchr(part, '/');
        if (part)
            ++part;
    }
    if (!part)
        return;
    const char* end = std::strchr(part, '/');
    const size_t n = end ? static_cast<size_t>(end - part) : std::strlen(part);
    if (std::strlen(label) == n && std::strncmp(label, part, n) == 0 && !ImGui::IsPopupOpen(label))
        ImGui::OpenPopup(label);
}

inline bool beginMenu(const char* label, int level) {
    envOpen(label, level);
    return ImGuiDrv::BeginMenu(label);
}

// Marks an entry of the binary's own debug menu (DBGCORE ROOTMENU and its submenus).
inline void ps2Tag() {
    ImGui::TextColored(ImVec4(0.95f, 0.65f, 0.25f, 1.0f), "PS2");
    ImGui::SameLine(0.0f, ImGuiDrv::px(6.0f));
}

inline bool ps2MenuItem(const char* label, const char* shortcut = nullptr, bool* selected = nullptr,
                        bool enabled = true) {
    ps2Tag();
    return selected ? ImGuiDrv::MenuItem(label, shortcut, selected, enabled)
                    : ImGuiDrv::MenuItem(label, shortcut, false, enabled);
}

inline bool ps2BeginMenu(const char* label) {
    ps2Tag();
    return beginMenu(label, 1);
}

inline int debugParamIndex(const char* label) {
    for (int i = 0; i < kDebugParamRows; ++i)
        if (std::strcmp(orig::kDebugParam[i].label, label) == 0)
            return i;
    return -1;
}

inline bool ps2ParamShown(const char* label) {
    const int i = debugParamIndex(label);
    return i >= 0 && !(hideUnusedPs2() && origRowGreyed(orig::kDebugParam[i]));
}

inline bool anyPs2ParamShown(std::initializer_list<const char*> labels) {
    for (const char* l : labels)
        if (ps2ParamShown(l))
            return true;
    return false;
}

// One DEBUGPARAM row by its label, PS2-tagged; a row without a retail cell shows greyed, its reason
// in the tooltip, or is left out under hideUnusedPs2. Returns whether it drew.
inline bool ps2Param(const char* label) {
    if (!ps2ParamShown(label))
        return false;
    const int i = debugParamIndex(label);
    ps2Tag();
    drawOrigParamRow(orig::kDebugParam[i], i);
    return true;
}

// [0] STAGESELECT: 99 items, i = 1..99 (DBGCORE 0x2038), label = word 0 of gcGetStageData(i).
inline void stageSelectMenu() {
    const int32_t cur = orig::currentStage();
    for (int i = 1; i < 100; ++i) {
        const uint32_t* sd = ::gamecore::gcGetStageData(i);
        if (!dbg::ptrReadable(sd))
            continue;
        const char* name = reinterpret_cast<const char*>(static_cast<uintptr_t>(sd[0]));
        char utf8[192], label[224];
        std::snprintf(label, sizeof label, "STG%03d %s", i,
                      dbg::ptrReadable(name) ? orig::eucJpToUtf8(name, utf8, sizeof utf8) : "");
        // Seamless test (0x2108..0x2124): p = sd+8; off = *p & 0x3ffff; seamless when *(p-off) != 0.
        const uint32_t* p = sd + 2;
        const uint32_t off = *p & ::kernel::ps2mem::kBackRefOffsetMask;
        bool seamless = false;
        if (off) {
            const uint32_t* q = reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(p) - off);
            seamless = dbg::ptrReadable(q) && *q != 0;
        }
        if (!seamless) {
            // 0x3e00: stage = i, area = -1
            if (ImGuiDrv::MenuItem(label, nullptr, i == cur)) {
                orig::reqStage() = i;
                orig::reqArea() = -1;
                orig::stLoadStage(false);
            }
        } else if (ImGuiDrv::BeginMenu(label)) {
            // SEAMLESSPOSSELECTU: columns A..J (0x3eb8), rows 0..9 (0x3ec8); area = row*10 + column.
            ImGui::TextDisabled("Area: column A..J, row 0..9");
            bool ground = ::aom::dbg::stageSelectGround();
            if (ImGuiDrv::Checkbox("Land on the ground (PC)", &ground))
                ::kernel::platform::SettingsBackend::get().saveFlag("stage_select_ground", ground);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("On: Wander lands on the ground of the picked area. Off: he starts at the\n"
                                  "area origin's height 0, as the original debug menu does, and on most\n"
                                  "areas falls. Saved as stage_select_ground in aom_settings.ini.");
            for (int row = 0; row < 10; ++row) {
                for (int col = 0; col < 10; ++col) {
                    char b[8];
                    std::snprintf(b, sizeof b, "%c%d##%d", 'A' + col, row, i);
                    if (col)
                        ImGui::SameLine();
                    if (ImGuiDrv::SmallButton(b)) {
                        orig::reqStage() = i;
                        orig::reqArea() = row * 10 + col;
                        orig::stLoadStage(true);
                        ImGui::CloseCurrentPopup();
                    }
                }
            }
            ImGuiDrv::EndMenu();
        }
    }
}

}  // namespace menu_bar
#endif

// DEBUGPARAM, the whole table: the rows the topic menus surface plus the rest.
inline void DebugUI::drawOrigDebugParams() {
#if HAS_IMGUI
    if (!ImGuiDrv::shown(showOrigDebugParams))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(440, 560), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Debug parameters (PS2)", &showOrigDebugParams)) {
        ImGuiDrv::End();
        return;
    }
    static bool showUnavailable = false;
    ImGuiDrv::Checkbox("show unavailable rows", &showUnavailable);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Rows with no retail cell: their getter is absent, local to a module retail\n"
                          "does not ship, or nothing reads the cell. Hover a row for the reason.");
    ImGui::Separator();
    ImGui::BeginChild("##params");
    for (int i = 0; i < menu_bar::kDebugParamRows; ++i)
        if (showUnavailable || orig::kDebugParam[i].cell)
            drawOrigParamRow(orig::kDebugParam[i], i, showUnavailable || !hideUnusedPs2());
    ImGui::EndChild();
    ImGuiDrv::End();
#endif
}

// DEBUGTOOL > TOOL_FSEFFECT (FSEFFECTTOOL).
inline void DebugUI::drawFsEffectTool() {
#if HAS_IMGUI
    if (!ImGuiDrv::shown(showFsEffectTool))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(420, 560), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Full-screen effect tool (PS2)", &showFsEffectTool)) {
        ImGuiDrv::End();
        return;
    }
    bool lock = orig::fsLock().on;
    if (ImGuiDrv::Checkbox("Lock", &lock))
        orig::fsLockSet(lock);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Host aid: edited rows hold. The game re-applies the area's effect settings every\n"
                          "frame; with Lock on, the edited fields are left out of them until it is off.");
    ImGui::Separator();
    ImGui::BeginChild("##fsrows");
    for (int i = 0; i < orig::kFsRows; ++i)
        if (drawOrigParamRow(orig::kFsEffect[i], 1000 + i))
            orig::fsLockRecord(i);
    ImGui::EndChild();
    ImGuiDrv::End();
#endif
}

// F1: the debug main menu bar. Each topic menu opens tool windows or holds small settings; the
// game transport sits at the right end.
inline void DebugUI::drawMainMenuBar() {
#if HAS_IMGUI
    using namespace menu_bar;
    {  // AOM_MC_READ_AT=<pad tick>: Memory card read without the popup, for a scripted run
        static const char* const at = std::getenv("AOM_MC_READ_AT");
        static bool fired = false;
        if (at && !fired && ::kernel::pad_backend_detail::tickCount() >= std::strtoul(at, nullptr, 10)) {
            fired = true;
            ::aom::dbg::mcReadStart();
        }
    }
    if (!ImGui::BeginMainMenuBar())
        return;
    if (beginMenu("Game", 0)) {
        ::aom::dbg::drawGameTransportControls();
        if (anyPs2ParamShown({"Frame rate", "# Hard mode", "# NumGameClears", "#ICO hasSave",
                              "# Data read force cancel", "Vibr on"})) {
            ImGui::Separator();
            ps2Param("Frame rate");
            ps2Param("# Hard mode");
            ps2Param("# NumGameClears");
            ps2Param("#ICO hasSave");
            ps2Param("# Data read force cancel");
            ps2Param("Vibr on");
        }
        ImGui::Separator();
        ::aom::dbg::drawPostGameUnlockMenu();
        ImGui::Separator();
        ps2MenuItem("Debug parameters", nullptr, &showOrigDebugParams);
        ImGuiDrv::EndMenu();
    }
    if (beginMenu("World", 0)) {
        ImGuiDrv::MenuItem("Scene selector", nullptr, &showSceneSelector);
        ImGuiDrv::MenuItem("Warp / Boss", "F9", &showWarpBoss);
        ImGui::Separator();
        if (ps2BeginMenu("Stage select")) {
            stageSelectMenu();
            ImGuiDrv::EndMenu();
        }
        // [1] RELOADUPDATE (0x3e58): reload the current stage with the last area word.
        if (ps2MenuItem("Data reload")) {
            orig::reqStage() = orig::currentStage();
            orig::stLoadStage(false);
        }
        ps2Param("Seamless stage High");
        ps2Param("Seamless stage Middle");
        ImGuiDrv::EndMenu();
    }
    if (beginMenu("Player", 0)) {
        ImGuiDrv::MenuItem("Player cheats", "F10", &showPlayerCheats);
        ImGuiDrv::MenuItem("Equipment", nullptr, &showEquipment);
        ImGuiDrv::MenuItem("Character status", nullptr, &showCharStatus);
        ImGui::Separator();
        if (ps2MenuItem("Gaze tool"))
            ::gamecore::initGazeTool();
        ps2Param("RouteUpDownMKyoka");
        ps2Param("IK Expression");
        ImGuiDrv::EndMenu();
    }
    if (beginMenu("Bosses", 0)) {
        ImGuiDrv::MenuItem("Boss", nullptr, &showBossPanel);
        ImGuiDrv::MenuItem("Warp / Boss", "F9", &showWarpBoss);
        ImGuiDrv::MenuItem("Freeze / eye glow", nullptr, &showEyeGlow);
        ImGui::Separator();
        if (ps2MenuItem("Boss blood tool"))
            ::gamecore::createBossBloodParamMenu();
        ps2Param("Boss freeze");
        ps2Param("# Boss PAD2 Control");
        ps2Param("Force control target AI Permit");
        ImGuiDrv::EndMenu();
    }
    if (beginMenu("Cutscenes", 0)) {
        ImGuiDrv::MenuItem("Cutscene Director", "F4", &showCutsceneDirector);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("OP1 cinematic transport: Play/Pause, playback speed, single-frame\n"
                              "Step + live cut number. Needs the OP1 attract path.");
        ImGuiDrv::MenuItem("Scene selector", nullptr, &showSceneSelector);
        if (ps2ParamShown("DemoAct")) {
            ImGui::Separator();
            ps2Param("DemoAct");
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("st_gameflow reads it once, at the first boot pass (0x40116F5C):\n"
                                  "off there skips the title and opening (st_opflow). Later changes do nothing.");
        }
        ImGuiDrv::EndMenu();
    }
    if (beginMenu("Audio", 0)) {
        ps2MenuItem("SE test", nullptr, &showSeTest);
        ImGuiDrv::EndMenu();
    }
    if (beginMenu("Camera", 0)) {
        ps2MenuItem("Camera mode", nullptr, &showCameraMode);
        drawFreeCamEntry();
        ImGui::Separator();
        drawPcCameraOptions();
        if (anyPs2ParamShown({"Camera target GPS Marker disp", "GPSMarkrSpacing"})) {
            ImGui::Separator();
            ps2Param("Camera target GPS Marker disp");
            ps2Param("GPSMarkrSpacing");
        }
        ImGuiDrv::EndMenu();
    }
    if (beginMenu("Render", 0)) {
        ps2MenuItem("Light source", nullptr, &showLightSource);
        ps2MenuItem("Global light", nullptr, &showGlobalLight);
        ps2MenuItem("Sword / weak-point glow", nullptr, &showSwordGlow);
        ImGuiDrv::MenuItem("Eye glow tuning", nullptr, &showEyeGlow);
        ps2MenuItem("Full-screen effect tool", nullptr, &showFsEffectTool);
        if (anyPs2ParamShown({"Shadow disp", "Sprite display", "Particle display", "FullScreenEffect",
                              "Object display type 2", "CRTC FlickerSuppress", "Font background", "Window transp",
                              "PlayerLight DetailView"}) &&
            ps2BeginMenu("Display toggles")) {
            ps2Param("Shadow disp");
            ps2Param("Sprite display");
            ps2Param("Particle display");
            ps2Param("FullScreenEffect");
            ps2Param("Object display type 2");
            ps2Param("CRTC FlickerSuppress");
            ps2Param("Font background");
            ps2Param("Window transp");
            ps2Param("PlayerLight DetailView");
            ImGuiDrv::EndMenu();
        }
        ImGui::Separator();
        ImGuiDrv::MenuItem("Render options...", "F5", &showRenderOptions);
        ImGuiDrv::EndMenu();
    }
    if (beginMenu("Save", 0)) {
        // [16] MEMORYCARD -> MCMENU (DBGCORE 0x4620)
        ps2MenuItem("Checkpoint load", nullptr, &showCheckpointLoad);
        if (ps2MenuItem("Checkpoint save"))
            ::gamecore::gStatCheckPointSave();
        const bool mcReadOk = ::aom::dbg::mcReadAvailable();
        ImGui::BeginDisabled(!mcReadOk);
        if (ps2MenuItem("Memory card read..."))
            mcReadConfirm = true;
        ImGui::EndDisabled();
        if (!mcReadOk && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip(::aom::dbg::mcReadOnTitle()
                                  ? "The title's Load menu is already open."
                                  : "Works from the title screen: the game only has the load menu there.");
        else if (ImGui::IsItemHovered())
            ImGui::SetTooltip("MCLOAD (0x4658): the title's Load route (title_loadfile), the game's load menu.\n"
                              "A loaded game then starts, as from the title's Load item.");
        if (ps2MenuItem("Memory card save..."))
            mcSaveConfirm = true;
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("MCSAVE (0x4670): bootMemoryCardSaveScriptNoBlock(0), the game's save menu.\n"
                              "Writes the memory card in saves/.");
        ImGuiDrv::EndMenu();
    }
    if (beginMenu("Inspect", 0)) {
        ImGuiDrv::MenuItem("Loaded Models", "F2", &showLoadedModels);
        ImGuiDrv::MenuItem("Model viewer", nullptr, &showModelPreview);
        ImGuiDrv::MenuItem("Texture Inspector", "F3", &showTextureInspector);
        ImGuiDrv::MenuItem("Object Inspector", nullptr, &showObjectInspector);
        ImGuiDrv::MenuItem("Object Detail", nullptr, &showObjectDetail);
        ImGui::Separator();
        ImGuiDrv::MenuItem("Render Stats", nullptr, &showRenderStats);
        ImGuiDrv::MenuItem("Pad / Input", nullptr, &showPadVisualizer);
        ps2MenuItem("Memory monitor", nullptr, &showMemoryMonitor);
        ImGui::Separator();
        ImGuiDrv::MenuItem("Collision visualization", nullptr, &showCollisionViz);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Collision surfaces GetCollisionDB finds around the camera target in the\n"
                              "16 collision groups (objectManagerResourceInfo+0x64..), drawn green, fading to 10%%\n"
                              "with distance from Wander at the radius (or the BG fog far point if nearer).\n"
                              "AOM_COLL_VIZ=1 enables at boot.");
        if (showCollisionViz) {
            ImGuiDrv::SetNextItemWidth(120.0f);
            ImGuiDrv::SliderFloat("radius", &collVizRadius, 5.0f, 200.0f, "%.0f");
        }
        {
            bool surfaces = ::kernel::platform::modsSurfaceOverlay();
            const bool developer = ::kernel::platform::modsDeveloperMode();
            if (ImGuiDrv::MenuItem("Colossus surfaces", nullptr, &surfaces, developer))
                ::kernel::platform::modsSetSurfaceOverlay(surfaces);
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip(developer ? "The live colossi's collision, coloured by what each surface does:\n"
                                              "climbable, slippery, weak points, triggers, push walls."
                                            : "Needs developer mode (developer_mode = 1).");
        }
        ps2Param("Collision disp");
        ps2Param("Status display of target object");
        ps2Param("Debug object info disp");
        ps2Param("Memory warn window");
        ps2Param("Memory warn win simple disp");
        ps2Param("Snapshot size");
        ps2Param("Snapshot format");
        ImGuiDrv::EndMenu();
    }
    if (beginMenu("Other", 0)) {
        bool hide = hideUnusedPs2();
        if (ImGuiDrv::Checkbox("Hide unused PS2 debug features", &hide)) {
            hideUnusedPs2() = hide;
            ::kernel::platform::SettingsBackend::get().saveFlag("debug_hide_unused_ps2", hide);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Leaves out the PS2 rows shown greyed: no retail cell, or a cell not mapped.\n"
                              "Saved as debug_hide_unused_ps2 in aom_settings.ini (AOM_DEBUG_HIDE_UNUSED_PS2).");
        ImGuiDrv::EndMenu();
    }
    ::aom::dbg::drawGameTransportBar();
    ImGui::EndMainMenuBar();

    if (mcReadConfirm) {
        ImGui::OpenPopup("Memory card read");
        mcReadConfirm = false;
    }
    if (ImGuiDrv::BeginPopupModal("Memory card read", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("Open the game's load menu (title_loadfile)?\n"
                               "Loading a game there starts it from the title.");
        if (ImGuiDrv::Button("Open load menu")) {
            ::aom::dbg::mcReadStart();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGuiDrv::Button("Cancel"))
            ImGui::CloseCurrentPopup();
        ImGuiDrv::EndPopup();
    }

    if (mcSaveConfirm) {
        ImGui::OpenPopup("Memory card save");
        mcSaveConfirm = false;
    }
    if (ImGuiDrv::BeginPopupModal("Memory card save", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("Open the game's save menu (bootMemoryCardSaveScriptNoBlock)?\n"
                               "Saving there writes your real memory card in saves/.");
        if (ImGuiDrv::Button("Open save menu")) {
            ::gamecore::bootMemoryCardSaveScriptNoBlock(nullptr);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGuiDrv::Button("Cancel"))
            ImGui::CloseCurrentPopup();
        ImGuiDrv::EndPopup();
    }
#endif
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
