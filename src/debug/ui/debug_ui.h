#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
// Debug UI — ImGui-based debug overlay for Awakening of Mono.
// When ImGui is not available (HAS_IMGUI=0), all functions are safe no-ops
// except debugLog() which writes to stdout.

#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <vector>
#include <SDL.h>

// ImGui is optional — detect at compile time
#ifdef AOM_HAS_IMGUI
#define HAS_IMGUI 1
#include "../../kernel/render/bgfx_debug_backend.h"
#include "../../kernel/render/imgui_bgfx_backend.h"
#include <imgui.h>
#include "debug_menu_driver.h"
#include "debug_scale.h"
#else
#define HAS_IMGUI 0
#endif

#include "../frame_timing.h"                      // aom::dbg::frameTiming() / drawCounter() — Render Stats history
#include "debug_bindings.h"                       // manager::dbg:: guarded ImGui binding helpers (safeDeref gate)
#include "../../manager/debug/loaded_models.h"    // manager::loadedModels() — terrain inspector registry
#include "../../manager/debug/loaded_textures.h"  // manager::loadedTextures() — texture inspector registry
#include "../debug_hooks_backend.h"               // manager::debugLog()
#include "../../kernel/platform/perf_overlay_backend.h"
#if HAS_IMGUI
#include "model_preview_backend.h"  // host: offscreen orbiting model preview (GS mesh backend)
#include "debug_icons.h"
#endif

namespace aom::dbg {
inline void debugPadFocus();  // debug_pad.h
}

namespace manager {

// =====================================================
// Debug Overlay — screen-space text entries
// =====================================================
struct DebugOverlayEntry {
    float screenX, screenY;
    char text[256];
};

struct DebugOverlay {
    static constexpr int MAX_ENTRIES = 128;
    DebugOverlayEntry entries[MAX_ENTRIES];
    int count = 0;

    void clear() { count = 0; }

    void addScreenText(float x, float y, const char* fmt, ...) {
        if (count >= MAX_ENTRIES)
            return;
        auto& e = entries[count++];
        e.screenX = x;
        e.screenY = y;
        va_list args;
        va_start(args, fmt);
        vsnprintf(e.text, sizeof(e.text), fmt, args);
        va_end(args);
    }

    void draw() {
#if HAS_IMGUI
        if (count == 0)
            return;
        ImDrawList* dl = ImGui::GetForegroundDrawList();
        for (int i = 0; i < count; i++) {
            dl->AddText(ImVec2(entries[i].screenX, entries[i].screenY), IM_COL32(255, 255, 255, 255), entries[i].text);
        }
#endif
    }
};

// =====================================================
// Debug UI Manager
// =====================================================
struct DebugUI {
    DebugOverlay overlay;

    bool showDebugMenu = false;
    bool showCollisionViz = false;
    float collVizRadius = 40.0f;  // updateVuColiDispWork gathers at 10.0f
    bool showCharStatus = false;
    // [imgui] terrain/stage model inspector (F2); AOM_PREVIEW_MODEL opens it to preselect a model.
    bool showLoadedModels = std::getenv("AOM_PREVIEW_MODEL") != nullptr;
    bool showTextureInspector = false;  // [imgui] loaded-texture thumbnail browser
    bool showObjectInspector = false;   // [imgui] live game-object group inspector
    bool showObjectDetail = false;      // [imgui] selected-object field/hex detail
    uint32_t selectedObj = 0;           // object handle selected in the Object Inspector
    bool showRenderStats = false;       // [imgui] bgfx render stats (draw calls / timings / memory)
    bool showPadVisualizer = false;     // [imgui] live controller input visualizer
    bool showAnimEditor = false;        // [imgui] animation editor (bone tree + channel tracks + playhead)
    bool showCutsceneDirector = false;  // [imgui] OP1 cinematic transport: play/pause/speed/step + cut readout
    bool showRenderOptions = false;     // [imgui] Render options window (F5)
    bool showWarpBoss = false;          // [imgui] Warp / Boss window (warp_boss_ui.h)
    bool showPlayerCheats = false;      // [imgui] player HP/grip/weapon cheats (player_cheats.h)
    bool showEquipment = false;         // [imgui] weapons / omake items (equipment_panel.h)
    bool showBossPanel = false;         // [imgui] Boss panel (boss_panel.h)
    bool showSceneSelector = false;     // [imgui] Scene selector (scene_selector.h)
    bool showLightSource = false;       // light_source_ui.h
    bool showGlobalLight = false;       // global_light_ui.h
    bool showSwordGlow = false;         // sword_glow_ui.h
    bool showEyeGlow = false;           // eye_glow_ui.h
    bool showCameraMode = false;        // camera_mode_ui.h
    bool showMemoryMonitor = false;     // memory_monitor_ui.h
    bool showSeTest = false;            // se_test_ui.h
    bool showCheckpointLoad = false;    // checkpoint_load_ui.h
    bool showOrigDebugParams = false;   // DEBUGPARAM table (debug_menu_bar.h)
    bool showFsEffectTool = false;      // FSEFFECTTOOL table (debug_menu_bar.h)
    bool mcSaveConfirm = false;         // Save > Memory card save: open the confirm popup
    bool mcReadConfirm = false;         // Save > Memory card read: open the confirm popup
    bool toolsWarningOpen = false;      // first debug key press: the risk popup is up
    SDL_Event toolsWarningKey{};        // the key that opened it, sent again on OK
    bool toolsWarningDismiss = false;   // the controller goes back from it
    bool padOpened = false;             // the controller opened the bar or the popup (debug_pad.h)
    bool cheatInfiniteGrip = false;
    bool cheatInfiniteHp = false;
    // [imgui] orbiting model preview — click a Loaded-Models row to open a little window with a
    // 3D orbit-view of that mesh (rendered offscreen via model_preview_backend.h, view 200).
    bool showModelPreview = false;
    int selectedModelRow = -1;  // storage index into loadedModels() (-1 = none)
    uint32_t selectedLc = 0;    // layout-class instance of the selected model
    std::string selectedStem;   // selected model name (window title)
    bool initialized = false;

    void init(float fontSize = 18.0f) {
#if HAS_IMGUI
        imguiBgfxCreate(fontSize);
#endif
        initialized = true;
        (void)fontSize;
        logAccessorLiveness();  // one-time: report which debug accessors are live (AOM_SHOW_DEBUG)
    }

    void shutdown() {
#if HAS_IMGUI
        if (initialized)
            imguiBgfxDestroy();
#endif
        initialized = false;
    }

    void beginFrame(SDL_Window* win) {
        overlay.clear();
#if HAS_IMGUI
        if (initialized) {
            imguiBgfxBeginFrame(win);
            ImGuiDrv::frameBegin();
        }
#endif
        (void)win;
    }

    bool processEvent(const SDL_Event& event) {
        if (::aom::dbg::gameTransportKey(event))
            return true;
        // F1 toggles debug menu
        if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_F1) {
            showDebugMenu = !showDebugMenu;
            return true;
        }
        // F2 toggles the loaded-models inspector
        if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_F2) {
            showLoadedModels = !showLoadedModels;
            return true;
        }
        // F3 toggles the texture inspector
        if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_F3) {
            showTextureInspector = !showTextureInspector;
            return true;
        }
        // F4 toggles the Cutscene Director
        if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_F4) {
            showCutsceneDirector = !showCutsceneDirector;
            return true;
        }
        if (event.type == SDL_KEYDOWN && !event.key.repeat) {
            switch (event.key.keysym.sym) {
            case SDLK_F5:
                showRenderOptions = !showRenderOptions;
                return true;
            case SDLK_F7:
                ::kernel::platform::perfOverlay::saveEnabled(!::kernel::platform::perfOverlay::enabled());
                return true;
            case SDLK_F9:
                showWarpBoss = !showWarpBoss;
                return true;
            case SDLK_F10:
                showPlayerCheats = !showPlayerCheats;
                return true;
            default:
                break;
            }
        }
#if HAS_IMGUI
        return imguiBgfxProcessEvent(event);
#else
        return false;
#endif
    }

    void draw() {
#if HAS_IMGUI
        const ::aom::dbg::DebugScaleScope scaled(initialized);
#endif
        tickPlayerCheats();
        tickEquipment();
        tickBossPanel();
        drawSceneSelector();
#if HAS_IMGUI
        if (!initialized)
            return;
        if (ImGuiDrv::shown(showDebugMenu)) {
            ::aom::dbg::debugPadFocus();
            drawMainMenuBar();
        }
        drawLoadedModels();
        drawTextureInspector();
        drawObjectInspector();
        drawObjectDetail();
        drawRenderStats();
        drawPadVisualizer();
        drawCutsceneDirector();
        drawRenderOptions();
        drawWarpBoss();
        drawPlayerCheats();
        drawEquipment();
        drawBossPanel();
        drawLightSource();
        drawGlobalLight();
        drawSwordGlow();
        drawEyeGlow();
        drawCameraMode();
        drawMemoryMonitor();
        drawSeTest();
        drawCheckpointLoad();
        drawOrigDebugParams();
        drawFsEffectTool();
        drawModelPreview();
        drawSurfaceViz();
        drawToolsWarning();
        overlay.draw();
#endif
    }

    void drawMainMenuBar();      // debug_menu_bar.h
    void drawOrigDebugParams();  // debug_menu_bar.h
    void drawFsEffectTool();     // debug_menu_bar.h
    void drawFreeCamEntry();     // debug_menu_impl.h
    void drawPcCameraOptions();  // debug_menu_impl.h
    void drawRenderOptions();    // debug_menu_impl.h
    void drawWarpBoss();         // warp_boss_ui.h

    // debug_tools_warning_accepted: the risk popup was accepted once and never shows again.
    static bool& toolsWarningAccepted() {
        static bool on = [] {
            const char* v = ::kernel::platform::setting("AOM_DEBUG_TOOLS_WARNING_ACCEPTED");
            return v && std::strcmp(v, "1") == 0;
        }();
        return on;
    }

    // Hidden and headless runs never see the popup.
    bool toolsWarningNeeded() const {
        return initialized && !toolsWarningAccepted() && std::getenv("AOM_HIDDEN_WINDOW") == nullptr &&
               std::getenv("AOM_HEADLESS") == nullptr;
    }

    // Ahead of every debug key handler: the first press of a debug key opens the risk popup instead,
    // and OK sends the key again. Returns true when consumed.
    bool toolsWarningGate(const SDL_Event& e, bool modsKey) {
        if (e.type != SDL_KEYDOWN || e.key.repeat || !toolsWarningNeeded())
            return false;
        const SDL_Keycode k = e.key.keysym.sym;
        const bool debugKey = (k >= SDLK_F1 && k <= SDLK_F10) || (k == SDLK_F12 && modsKey);
        if (!debugKey)
            return false;
        if (!toolsWarningOpen) {
            toolsWarningOpen = true;
            toolsWarningKey = e;
        }
        return true;
    }

    void drawToolsWarning() {
#if HAS_IMGUI
        static const char* const kTitle = "Before you open the debug tools##toolswarning";
        if (!toolsWarningOpen)
            return;
        if (!ImGui::IsPopupOpen(kTitle))
            ImGui::OpenPopup(kTitle);
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if (!ImGui::BeginPopupModal(kTitle, nullptr,
                                    ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar |
                                        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
            return;
        {
            const float h = ImGuiDrv::px(8.0f);
            const ImVec2 p0 = ImGui::GetWindowPos();
            const ImVec2 p1(p0.x + ImGui::GetWindowWidth(), p0.y + h);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->PushClipRect(p0, p1, true);
            dl->AddRectFilled(p0, p1, IM_COL32(20, 20, 20, 255));
            for (float x = p0.x - h; x < p1.x; x += 2.0f * h)
                dl->AddQuadFilled(ImVec2(x, p1.y), ImVec2(x + h, p0.y), ImVec2(x + 2.0f * h, p0.y), ImVec2(x + h, p1.y),
                                  IM_COL32(245, 170, 30, 255));
            dl->PopClipRect();
            ImGui::Dummy(ImVec2(0.0f, h));
        }
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGuiDrv::px(440.0f));
        ImGui::TextColored(ImVec4(0.96f, 0.67f, 0.12f, 1.0f), "Before you open the debug tools");
        ImGui::Spacing();
        ImGui::TextUnformatted("These tools change the game while it runs. Warping, cheats, stage reloads and the "
                               "PS2 debug options can break a scene, softlock the game or corrupt a save.");
        ImGui::Spacing();
        ImGui::TextUnformatted("Bugs found while using them may not be bugs in the game.");
        ImGui::Spacing();
        ImGui::TextDisabled("Back up your saves and settings first, just in case.");
        ImGui::PopTextWrapPos();
        ImGui::Spacing();
        ImGui::Spacing();
        if (ImGui::Button("OK, I understand the risks")) {
            toolsWarningAccepted() = true;
            ::kernel::platform::SettingsBackend::get().saveFlag("debug_tools_warning_accepted", true);
            toolsWarningOpen = false;
            ImGui::CloseCurrentPopup();
            if (padOpened)
                showDebugMenu = true;
            else
                SDL_PushEvent(&toolsWarningKey);
        }
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.70f, 0.16f, 0.16f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.84f, 0.22f, 0.22f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.58f, 0.12f, 0.12f, 1.0f));
        if (ImGui::Button("Go back") || toolsWarningDismiss) {
            toolsWarningOpen = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::PopStyleColor(3);
        toolsWarningDismiss = false;
        ImGui::EndPopup();
#endif
    }

    // One-time boot diagnostic: per wired accessor, logs whether its address
    // sits in a committed ps2mem region and its current value. Defined in
    // debug_menu_impl.h; no-ops unless AOM_SHOW_DEBUG is set.
    void logAccessorLiveness();

    // [imgui] Character Status window (gated on showCharStatus) plus the AOM_ORIG_MENU_SET /
    // FS-lock ticks. Defined in char_status.h; called once per frame from frameOverlays().
    void drawCharStatusOverlay();

    void drawObjectInspector();

    void drawObjectDetail();

    // [imgui] Pad / Input visualizer: live controller state (kernel::getPadSystem()) — button
    // grid + L/R analog-stick dot widgets. Defined in debug_menu_impl.h (needs kernel pad API).
    void drawPadVisualizer();

    void drawCutsceneDirector();

    // [imgui] Player cheats + their per-frame re-assert hook. Defined in player_cheats.h.
    void drawPlayerCheats();
    void tickPlayerCheats();
    void drawEquipment();  // equipment_panel.h
    void tickEquipment();
    void drawBossPanel();       // boss_panel.h
    void drawLightSource();     // light_source_ui.h
    void drawGlobalLight();     // global_light_ui.h
    void drawSwordGlow();       // sword_glow_ui.h
    void drawEyeGlow();         // eye_glow_ui.h
    void drawCameraMode();      // camera_mode_ui.h
    void drawMemoryMonitor();   // memory_monitor_ui.h
    void drawSeTest();          // se_test_ui.h
    void drawCheckpointLoad();  // checkpoint_load_ui.h
    void drawSurfaceViz();      // surface_viz.h
    void tickBossPanel();
    void drawSceneSelector();  // scene_selector.h

    // [imgui] Loaded-Models inspector: every object in the live display-object group
    // (refreshLoadedModelsFromDispGroup, model_preview_backend.h). Host debug aid only.
    void drawLoadedModels() {
#if HAS_IMGUI
        if (!ImGuiDrv::shown(showLoadedModels))
            return;
        ImGuiDrv::SetNextWindowSize(ImVec2(720, 460), ImGuiCond_FirstUseEver);
        if (!ImGuiDrv::Begin("Loaded Models (F2)", &showLoadedModels)) {
            ImGuiDrv::End();
            return;
        }

        refreshLoadedModelsFromDispGroup();
        revalidateModelSelection();
        const auto& models = loadedModels();
        if (selectedModelRow < 0) {
            static const char* s_envPick = std::getenv("AOM_PREVIEW_MODEL");
            for (size_t i = 0; s_envPick && i < models.size(); ++i) {
                if (!models[i].model || !aomStrCaseStr(models[i].stem.c_str(), s_envPick))
                    continue;
                selectedModelRow = static_cast<int>(i);
                selectedLc = models[i].lc;
                selectedStem = models[i].stem;
                showModelPreview = true;
                if (const char* yaw = std::getenv("AOM_PREVIEW_YAW")) {  // fixed view for screenshots
                    getModelPreview().yaw = static_cast<float>(std::atof(yaw));
                    getModelPreview().autoOrbit = false;
                }
                break;
            }
        }
        int withModel = 0;
        for (const auto& m : models)
            if (m.model)
                ++withModel;
        ImGui::Text("%zu display objects  |  %d with a model", models.size(), withModel);

        static char filter[64] = "";
        ImGuiDrv::SetNextItemWidth(220.0f);
        ImGuiDrv::InputTextWithHint("##modelfilter", "filter by name...", filter, sizeof(filter));
        ImGui::SameLine();
        static bool modelOnly = true;
        ImGuiDrv::Checkbox("with model only", &modelOnly);
        ImGui::Separator();

        const ImGuiTableFlags tf = ImGuiTableFlags_Resizable | ImGuiTableFlags_Sortable | ImGuiTableFlags_RowBg |
                                   ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV;
        if (ImGui::BeginTable("models", 7, tf)) {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("name");
            ImGui::TableSetupColumn("type");
            ImGui::TableSetupColumn("model");
            ImGui::TableSetupColumn("X");
            ImGui::TableSetupColumn("Y");
            ImGui::TableSetupColumn("Z");
            ImGui::TableSetupColumn("lc");
            ImGui::TableHeadersRow();
            int rowIdx = -1;
            for (const auto& m : models) {
                ++rowIdx;  // storage index (stable across filtering, used as selection id)
                if (modelOnly && !m.model)
                    continue;
                if (filter[0]) {
                    const char* nm = m.stem.empty() ? "" : m.stem.c_str();
                    if (!aomStrCaseStr(nm, filter))
                        continue;
                }
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                // Whole-row selectable: clicking opens (or retargets) the orbit preview window.
                ImGui::PushID(rowIdx);
                const bool selected = (selectedModelRow == rowIdx);
                const char* nm = m.stem.empty() ? "(unnamed)" : m.stem.c_str();
                if (ImGuiDrv::Selectable(nm, selected, ImGuiSelectableFlags_SpanAllColumns)) {
                    selectedModelRow = rowIdx;
                    selectedLc = m.lc;
                    selectedStem = m.stem;
                    showModelPreview = true;
                }
                ImGui::PopID();
                ImGui::TableNextColumn();
                ImGui::Text("%d", m.type);
                ImGui::TableNextColumn();
                ImGui::Text("0x%08x", m.model);
                ImGui::TableNextColumn();
                ImGui::Text("%.1f", m.x);
                ImGui::TableNextColumn();
                ImGui::Text("%.1f", m.y);
                ImGui::TableNextColumn();
                ImGui::Text("%.1f", m.z);
                ImGui::TableNextColumn();
                ImGui::Text("0x%08x", m.lc);
            }
            ImGui::EndTable();
        }
        ImGuiDrv::End();
#endif
    }

    static void texChecker(float side) {
#if HAS_IMGUI
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float cs = 8.0f;
        for (float y = 0.0f; y < side; y += cs)
            for (float x = 0.0f; x < side; x += cs) {
                const bool d = (static_cast<int>(x / cs) + static_cast<int>(y / cs)) & 1;
                dl->AddRectFilled(
                    ImVec2(p0.x + x, p0.y + y),
                    ImVec2(p0.x + (x + cs > side ? side : x + cs), p0.y + (y + cs > side ? side : y + cs)),
                    d ? IM_COL32(70, 70, 70, 255) : IM_COL32(120, 120, 120, 255));
            }
#else
        (void)side;
#endif
    }

    void drawTextureInspector() {
#if HAS_IMGUI
        if (!ImGuiDrv::shown(showTextureInspector))
            return;
        ImGuiDrv::SetNextWindowSize(ImVec2(720, 520), ImGuiCond_FirstUseEver);
        if (!ImGuiDrv::Begin("Texture Inspector", &showTextureInspector)) {
            ImGuiDrv::End();
            return;
        }

        const auto& texs = loadedTextures();
        ImGui::Text("%zu textures loaded", texs.size());
        static char filter[64] = "";
        ImGuiDrv::SetNextItemWidth(220.0f);
        ImGuiDrv::InputTextWithHint("##texfilter", "filter by name...", filter, sizeof(filter));
        ImGui::SameLine();
        static float thumb = 96.0f;
        ImGuiDrv::SetNextItemWidth(160.0f);
        ImGuiDrv::SliderFloat("thumb", &thumb, 32.0f, 256.0f, "%.0f px");
        ImGui::Separator();

        const bgfx::Caps* caps = bgfx::getCaps();
        const float availW = ImGui::GetContentRegionAvail().x;
        int cols = static_cast<int>(availW / (thumb + 12.0f));
        if (cols < 1)
            cols = 1;

        ImGui::BeginChild("texgrid");
        const float cellH = thumb + ImGui::GetTextLineHeightWithSpacing();  // image + 1 label line
        const int maxc = static_cast<int>(thumb / 7.0f);                    // label chars that fit the width
        int shown = 0;
        for (const auto& t : texs) {
            if (!bgfx::isValid(t.handle))
                continue;
            if (filter[0] && !aomStrCaseStr(t.name.empty() ? "" : t.name.c_str(), filter))
                continue;
            if (shown % cols != 0)
                ImGui::SameLine();
            ++shown;
            ImGui::BeginGroup();
            if (ImGui::IsRectVisible(ImVec2(thumb, cellH))) {
                // Render targets need the V flip; plain NTO2 uploads are top-left.
                const bool flip = t.isRenderTarget && caps && caps->originBottomLeft;
                const ImVec2 uv0 = flip ? ImVec2(0, 1) : ImVec2(0, 0);
                const ImVec2 uv1 = flip ? ImVec2(1, 0) : ImVec2(1, 1);
                texChecker(thumb);  // backdrop so alpha (transparent vs black) is visible
                ImGui::Image(ImTextureID(uintptr_t(t.handle.idx)), ImVec2(thumb, thumb), uv0, uv1);
                if (ImGui::IsItemHovered()) {
                    ImGui::BeginTooltip();
                    ImGui::TextUnformatted(t.name.empty() ? "(unnamed)" : t.name.c_str());
                    ImGui::Text("%ux%u  [%s]  handle=%u", t.w, t.h, t.source, t.handle.idx);
                    texChecker(256.0f);
                    ImGui::Image(ImTextureID(uintptr_t(t.handle.idx)), ImVec2(256, 256), uv0, uv1);
                    ImGui::EndTooltip();
                }
                // one-line label, truncated to the thumbnail width
                const char* nm = t.name.empty() ? "(unnamed)" : t.name.c_str();
                char lbl[48];
                if (maxc > 1 && maxc < 46 && static_cast<int>(std::strlen(nm)) > maxc) {
                    std::snprintf(lbl, sizeof(lbl), "%.*s~", maxc - 1, nm);
                    nm = lbl;
                }
                ImGui::TextUnformatted(nm);
            } else {
                ImGui::Dummy(ImVec2(thumb, cellH));
            }
            ImGui::EndGroup();
        }
        ImGui::EndChild();
        ImGuiDrv::End();
#endif
    }

    void drawRenderStats() {
#if HAS_IMGUI
        static bool s_profiler = false;
        if (showRenderStats != s_profiler) {
            s_profiler = showRenderStats;
            kernel::setBgfxDebug(BGFX_DEBUG_TEXT | (s_profiler ? BGFX_DEBUG_PROFILER : 0));
        }
        if (!ImGuiDrv::shown(showRenderStats))
            return;
        ImGuiDrv::SetNextWindowSize(ImVec2(560, 720), ImGuiCond_FirstUseEver);
        if (!ImGuiDrv::Begin("Render Stats", &showRenderStats)) {
            ImGuiDrv::End();
            return;
        }
        const bgfx::Stats* s = bgfx::getStats();
        if (!s) {
            ImGui::TextDisabled("(no stats)");
            ImGuiDrv::End();
            return;
        }
        const double cpuFreq = double(s->cpuTimerFreq ? s->cpuTimerFreq : 1);
        const double gpuFreq = double(s->gpuTimerFreq ? s->gpuTimerFreq : 1);
        const double apiMs = double(s->cpuTimeFrame) * 1000.0 / cpuFreq;
        const double renderMs = double(s->cpuTimeEnd - s->cpuTimeBegin) * 1000.0 / cpuFreq;
        const double gpuMs = double(s->gpuTimeEnd - s->gpuTimeBegin) * 1000.0 / gpuFreq;

        // Host loop phases (frame_timing.h): one row per frame, oldest first.
        using FT = ::aom::dbg::FrameTimingState;
        using P = ::aom::dbg::FramePhase;
        const FT& ft = ::aom::dbg::frameTiming();
        enum { kInput, kTick, kSubmit, kPace, kSwap, kCats };
        static const char* const kCatName[kCats] = {"input + frame begin", "game tick (logic + draw build)",
                                                    "render submit (host GS replay)", "pacing wait",
                                                    "bgfx::frame (render-thread sync)"};
        static const ImU32 kCatCol[kCats] = {IM_COL32(150, 150, 150, 255), IM_COL32(90, 170, 255, 255),
                                             IM_COL32(255, 170, 60, 255), IM_COL32(80, 80, 80, 255),
                                             IM_COL32(220, 90, 200, 255)};
        auto cat = [](const FT::Row& r, int c) -> float {
            switch (c) {
            case kInput:
                return r.ph[int(P::Events)] + r.ph[int(P::Pad)] + r.ph[int(P::Begin)];
            case kTick:
                return r.ph[int(P::Tick)];
            case kSubmit:
                return r.ph[int(P::End)] + r.ph[int(P::PrePace)];
            case kPace:
                return r.ph[int(P::Paced)];
            default:
                return r.ph[int(P::Swapped)];
            }
        };
        const int n = ft.historyCount;
        auto row = [&](int i) -> const FT::Row& {  // i = 0 oldest .. n-1 newest
            return ft.history[(ft.historyHead - n + i + FT::kHistory) % FT::kHistory];
        };

        double avgFrame = 0.0, maxFrame = 0.0;
        double avgCat[kCats] = {}, maxCat[kCats] = {};
        for (int i = 0; i < n; ++i) {
            const FT::Row& r = row(i);
            avgFrame += r.frameMs;
            if (r.frameMs > maxFrame)
                maxFrame = r.frameMs;
            for (int c = 0; c < kCats; ++c) {
                const float v = cat(r, c);
                avgCat[c] += v;
                if (v > maxCat[c])
                    maxCat[c] = v;
            }
        }
        if (n > 0) {
            avgFrame /= n;
            for (double& a : avgCat)
                a /= n;
        }

        ImGui::Text("%s  %ux%u   %.1f fps (avg %.2f ms, max %.2f ms over %d frames)",
                    bgfx::getRendererName(bgfx::getRendererType()), (unsigned)s->width, (unsigned)s->height,
                    avgFrame > 0.0 ? 1000.0 / avgFrame : 0.0, avgFrame, maxFrame, n);

        // Stacked frame-time graph, one column per frame; the line is the 60 Hz budget.
        {
            const float graphH = 110.0f, scaleMs = 33.4f;
            const ImVec2 p0 = ImGui::GetCursorScreenPos();
            const float w = ImGui::GetContentRegionAvail().x;
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(p0, ImVec2(p0.x + w, p0.y + graphH), IM_COL32(25, 25, 30, 255));
            const float colW = w / float(FT::kHistory);
            for (int i = 0; i < n; ++i) {
                const FT::Row& r = row(i);
                const float x0 = p0.x + float(FT::kHistory - n + i) * colW,
                            x1 = x0 + (colW > 1.5f ? colW - 0.5f : colW);
                float y = p0.y + graphH;
                for (int c = 0; c < kCats; ++c) {
                    const float h = cat(r, c) / scaleMs * graphH;
                    const float yTop = (y - h < p0.y) ? p0.y : y - h;
                    if (yTop < y)
                        dl->AddRectFilled(ImVec2(x0, yTop), ImVec2(x1, y), kCatCol[c]);
                    y = yTop;
                }
            }
            const float yBudget = p0.y + graphH - (16.667f / scaleMs) * graphH;
            dl->AddLine(ImVec2(p0.x, yBudget), ImVec2(p0.x + w, yBudget), IM_COL32(120, 255, 120, 160));
            dl->AddText(ImVec2(p0.x + 3, yBudget - ImGui::GetTextLineHeight()), IM_COL32(120, 255, 120, 200),
                        "16.7 ms");
            dl->AddText(ImVec2(p0.x + 3, p0.y + 1), IM_COL32(200, 200, 200, 200), "33.4 ms");
            ImGui::Dummy(ImVec2(w, graphH));
        }

        // Host frame split (main loop phases) next to bgfx's own timers for the previous frame.
        if (ImGui::BeginTable("split", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
            ImGui::TableSetupColumn("host frame (CPU, main thread)", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("last", ImGuiTableColumnFlags_WidthFixed, ImGuiDrv::px(60.0f));
            ImGui::TableSetupColumn("avg", ImGuiTableColumnFlags_WidthFixed, ImGuiDrv::px(60.0f));
            ImGui::TableSetupColumn("max", ImGuiTableColumnFlags_WidthFixed, ImGuiDrv::px(60.0f));
            ImGui::TableHeadersRow();
            const FT::Row* last = n > 0 ? &row(n - 1) : nullptr;
            for (int c = 0; c < kCats; ++c) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGuiDrv::ColorButton("##c", ImGui::ColorConvertU32ToFloat4(kCatCol[c]), ImGuiColorEditFlags_NoTooltip,
                                      ImGuiDrv::px(10, 10));
                ImGui::SameLine();
                ImGui::TextUnformatted(kCatName[c]);
                ImGui::TableNextColumn();
                ImGui::Text("%.2f", last ? cat(*last, c) : 0.0f);
                ImGui::TableNextColumn();
                ImGui::Text("%.2f", avgCat[c]);
                ImGui::TableNextColumn();
                ImGui::Text("%.2f", maxCat[c]);
            }
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted("whole frame");
            ImGui::TableNextColumn();
            ImGui::Text("%.2f", last ? last->frameMs : 0.0f);
            ImGui::TableNextColumn();
            ImGui::Text("%.2f", avgFrame);
            ImGui::TableNextColumn();
            ImGui::Text("%.2f", maxFrame);
            ImGui::EndTable();
        }
        ImGui::Text("bgfx: API frame %.2f ms   render thread %.2f ms   GPU %.2f ms", apiMs, renderMs, gpuMs);
        ImGui::Text("      wait render %.2f ms   wait submit %.2f ms", double(s->waitRender) * 1000.0 / cpuFreq,
                    double(s->waitSubmit) * 1000.0 / cpuFreq);
        ImGui::Text("draws %u  (compute %u, blit %u)   tris %u  strip %u  lines %u  points %u", (unsigned)s->numDraw,
                    (unsigned)s->numCompute, (unsigned)s->numBlit, (unsigned)s->numPrims[bgfx::Topology::TriList],
                    (unsigned)s->numPrims[bgfx::Topology::TriStrip],
                    (unsigned)(s->numPrims[bgfx::Topology::LineList] + s->numPrims[bgfx::Topology::LineStrip]),
                    (unsigned)s->numPrims[bgfx::Topology::PointList]);

        // Per view: draws / prims counted at the host submit sites (AOM_DBG_DRAW), CPU = bgfx
        // render-thread time spent on the view, GPU = its timer query.
        ImGui::Separator();
        const ::aom::dbg::ViewDrawCounts& dc = ::aom::dbg::drawCounter().last;
        const bgfx::ViewStats* vs[::aom::dbg::ViewDrawCounts::kViews] = {};
        for (uint16_t i = 0; i < s->numViews; ++i)
            if (s->viewStats[i].view < ::aom::dbg::ViewDrawCounts::kViews)
                vs[s->viewStats[i].view] = &s->viewStats[i];
        if (s->numViews == 0)
            ImGui::TextDisabled("no bgfx per-view timings yet (profiler starts on the next frame)");
        if (ImGui::BeginTable("views", 6,
                              ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV |
                                  ImGuiTableFlags_Resizable)) {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("view");
            ImGui::TableSetupColumn("name");
            ImGui::TableSetupColumn("draws");
            ImGui::TableSetupColumn("prims");
            ImGui::TableSetupColumn("cpu ms");
            ImGui::TableSetupColumn("gpu ms");
            ImGui::TableHeadersRow();
            unsigned totDraws = 0;
            unsigned long long totPrims = 0;
            double totCpu = 0.0, totGpu = 0.0;
            for (unsigned v = 0; v < ::aom::dbg::ViewDrawCounts::kViews; ++v) {
                if (!vs[v] && dc.draws[v] == 0)
                    continue;
                const double vc = vs[v] ? double(vs[v]->cpuTimeEnd - vs[v]->cpuTimeBegin) * 1000.0 / cpuFreq : 0.0;
                const double vg = vs[v] ? double(vs[v]->gpuTimeEnd - vs[v]->gpuTimeBegin) * 1000.0 / gpuFreq : 0.0;
                totDraws += dc.draws[v];
                totPrims += dc.prims[v];
                totCpu += vc;
                totGpu += vg;
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("%u", v);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(vs[v] && vs[v]->name[0] ? vs[v]->name : "-");
                ImGui::TableNextColumn();
                ImGui::Text("%u", dc.draws[v]);
                ImGui::TableNextColumn();
                ImGui::Text("%llu", dc.prims[v]);
                ImGui::TableNextColumn();
                if (vs[v])
                    ImGui::Text("%.3f", vc);
                else
                    ImGui::TextDisabled("-");
                ImGui::TableNextColumn();
                if (vs[v])
                    ImGui::Text("%.3f", vg);
                else
                    ImGui::TextDisabled("-");
            }
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted("all");
            ImGui::TableNextColumn();
            ImGui::TableNextColumn();
            ImGui::Text("%u", totDraws);
            ImGui::TableNextColumn();
            ImGui::Text("%llu", totPrims);
            ImGui::TableNextColumn();
            ImGui::Text("%.3f", totCpu);
            ImGui::TableNextColumn();
            ImGui::Text("%.3f", totGpu);
            ImGui::EndTable();
        }

        if (ImGuiDrv::CollapsingHeader("Resources")) {
            ImGui::Text("textures   : %u  (%llu KB)", (unsigned)s->numTextures,
                        (unsigned long long)(s->textureMemoryUsed >> 10));
            ImGui::Text("RT memory  : %llu KB", (unsigned long long)(s->rtMemoryUsed >> 10));
            ImGui::Text("vtx / idx buffers : %u / %u", (unsigned)s->numVertexBuffers, (unsigned)s->numIndexBuffers);
            ImGui::Text("transient  : VB %llu KB  IB %llu KB", (unsigned long long)(s->transientVbUsed >> 10),
                        (unsigned long long)(s->transientIbUsed >> 10));
            ImGui::Text("shaders/programs : %u / %u", (unsigned)s->numShaders, (unsigned)s->numPrograms);
            ImGui::Text("uniforms/framebuf: %u / %u", (unsigned)s->numUniforms, (unsigned)s->numFrameBuffers);
        }
        ImGuiDrv::End();
#endif
    }

    // [imgui] Model viewer for the row selected in Loaded Models. The mesh is rendered offscreen
    // (model_preview_backend.h, view 200) and shown as an image. Left-drag orbits, right- or
    // middle-drag pans, the wheel zooms, double-click frames the model. Host debug aid only.
    void drawModelPreview() {
#if HAS_IMGUI
        if (!ImGuiDrv::shown(showModelPreview))
            return;
        ImGuiDrv::SetNextWindowSize(ImVec2(460, 560), ImGuiCond_FirstUseEver);
        char title[160];
        std::snprintf(title, sizeof(title), "Model Viewer: %s###modelpreview",
                      selectedStem.empty() ? "(unnamed)" : selectedStem.c_str());
        if (!ImGuiDrv::Begin(title, &showModelPreview)) {
            ImGuiDrv::End();
            return;
        }
        auto& pv = getModelPreview();
        ImGuiIO& io = ImGui::GetIO();
        if (!showLoadedModels) {  // the list is refreshed only while its panel draws
            refreshLoadedModelsFromDispGroup();
            revalidateModelSelection();
        }

        ImGuiDrv::Checkbox("auto-orbit", &pv.autoOrbit);
        ImGui::SameLine();
        ImGuiDrv::Checkbox("bounds", &pv.showBounds);
        ImGui::SameLine();
        ImGuiDrv::Checkbox("axes", &pv.showAxes);
        ImGui::SameLine();
        ImGuiDrv::Checkbox("ground", &pv.showGround);
        ImGui::SameLine();
        if (ImGuiDrv::Button("frame"))
            pv.resetView();

        if (pv.autoOrbit)
            pv.yaw += io.DeltaTime * 0.6f;

        // Square viewport: the largest square that fits the remaining content area above the
        // two stats lines.
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const float statsH = ImGui::GetTextLineHeightWithSpacing() * 2.0f;
        float side = avail.x < avail.y - statsH ? avail.x : avail.y - statsH;
        if (side < 64.0f)
            side = 64.0f;
        if (side > 2048.0f)
            side = 2048.0f;
        const uint16_t dim = static_cast<uint16_t>(side);

        const uint16_t texIdx = pv.render(selectedLc, dim);
        if (texIdx != 0xFFFF) {
            const ImVec2 p0 = ImGui::GetCursorScreenPos();
            ImGuiDrv::InvisibleButton("##viewport", ImVec2(side, side),
                                      ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight |
                                          ImGuiButtonFlags_MouseButtonMiddle);
            const bool active = ImGui::IsItemActive();
            const bool hovered = ImGui::IsItemHovered();
            // Render-target V orientation differs by backend (GL = bottom-left origin).
            const bgfx::Caps* caps = bgfx::getCaps();
            const ImVec2 uv0 = caps->originBottomLeft ? ImVec2(0, 1) : ImVec2(0, 0);
            const ImVec2 uv1 = caps->originBottomLeft ? ImVec2(1, 0) : ImVec2(1, 1);
            ImGui::GetWindowDrawList()->AddImage(ImTextureID(uintptr_t(texIdx)), p0, ImVec2(p0.x + side, p0.y + side),
                                                 uv0, uv1);
            if (active) {
                if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                    pv.orbit(-io.MouseDelta.x * 0.01f, io.MouseDelta.y * 0.01f);
                    if (io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)
                        pv.autoOrbit = false;
                } else if (ImGui::IsMouseDown(ImGuiMouseButton_Right) || ImGui::IsMouseDown(ImGuiMouseButton_Middle)) {
                    pv.pan(io.MouseDelta.x, io.MouseDelta.y, side);
                }
            }
            if (hovered) {
                if (io.MouseWheel != 0.0f)
                    pv.zoom(io.MouseWheel);
                if (ImGuiDrv::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                    pv.resetView();
            }
            if (pv.haveMesh) {
                ImGui::Text("%zu surfaces  size %.1f x %.1f x %.1f  r=%.1f  dist=%.2fr", pv.surfaces,
                            pv.boundsMax[0] - pv.boundsMin[0], pv.boundsMax[1] - pv.boundsMin[1],
                            pv.boundsMax[2] - pv.boundsMin[2], pv.radius, pv.dist);
            } else {
                ImGui::TextDisabled("(no mesh resolved for lc=0x%08x)", selectedLc);
            }
        } else {
            ImGui::TextDisabled("(mesh backend not ready)");
        }
        ImGui::TextDisabled("L-drag orbit | R/M-drag pan | wheel zoom | dbl-click frame");

        ImGuiDrv::End();
#endif
    }

    // Keep the viewer's selection on a live object: the selected lc is freed and its memory reused
    // when the stage changes, so re-find the row by lc, then by name, else drop the selection.
    void revalidateModelSelection() {
        if (selectedLc == 0)
            return;
        const auto& models = loadedModels();
        int byName = -1;
        for (size_t i = 0; i < models.size(); ++i) {
            if (!models[i].model)
                continue;
            if (models[i].lc == selectedLc && models[i].stem == selectedStem) {
                selectedModelRow = static_cast<int>(i);
                return;
            }
            if (byName < 0 && models[i].stem == selectedStem)
                byName = static_cast<int>(i);
        }
        selectedModelRow = byName;
        selectedLc = byName >= 0 ? models[static_cast<size_t>(byName)].lc : 0;
    }

    // Case-insensitive substring search (host helper for the model filter).
    static const char* aomStrCaseStr(const char* hay, const char* needle) {
        if (!needle[0])
            return hay;
        for (; *hay; ++hay) {
            const char* h = hay;
            const char* n = needle;
            while (*h && *n && (*h | 0x20) == (*n | 0x20)) {
                ++h;
                ++n;
            }
            if (!*n)
                return hay;
        }
        return nullptr;
    }

    void endFrame() {
#if HAS_IMGUI
        if (initialized) {
            ImGuiDrv::frameEnd();
            imguiBgfxEndFrame();
        }
#endif
    }
};

// Global instances
inline DebugUI& debugUI() {
    static DebugUI instance;
    return instance;
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
