#pragma once
#if AOM_DEBUG_TOOLS
#include <cstdio>
#include <imgui.h>
#include "debug_ui.h"
#include "../scene_select_backend.h"
#include "../post_game_unlocks.h"

inline void manager::DebugUI::drawSceneSelector() {
    namespace d = ::aom::dbg;
    d::sceneSelectTick();
#if HAS_IMGUI
    if (!initialized || !ImGuiDrv::shown(showSceneSelector))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(560, 600), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Scene selector", &showSceneSelector)) {
        ImGuiDrv::End();
        return;
    }
    const bool ready = d::sceneStartable() && d::sceneRequest().phase == 0;
    ImGui::Text("st_gameflow state %d   stage %d", d::sceneGameflowState(), d::sceneCurrentStage());
    if (d::sceneRequest().phase != 0)
        ImGui::TextColored(ImVec4(1, 0.7f, 0.3f, 1), "Pending: %s row %d%s", d::sceneKindName(d::sceneRequest().kind),
                           d::sceneRequest().row,
                           d::sceneRequest().phase == 2 ? " (waiting for the colossus to run)" : "");
    else if (!ready)
        ImGui::TextColored(ImVec4(1, 0.7f, 0.3f, 1), "Busy: scenes start from gameplay (no flow or load running)");

    auto stageText = [](std::int32_t stage, char* out, int n) {
        char utf8[128];
        const char* nm = d::sceneStageName(stage);
        std::snprintf(out, static_cast<std::size_t>(n), "%d %s", stage,
                      nm ? orig::eucJpToUtf8(nm, utf8, sizeof utf8) : "");
        return out;
    };

    ImGui::SeparatorText("Game flow");
    ImGui::BeginDisabled(!ready);
    if (ImGuiDrv::SmallButton("Opening"))
        d::sceneQueue(d::SceneKind::Opening, -1);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextUnformatted("OP1, through the return to the title (ScrIntrDef_GAME_CANCEL)");
    ImGui::BeginDisabled(!ready);
    if (ImGuiDrv::SmallButton("Ending"))
        d::sceneQueue(d::SceneKind::Ending, -1);
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("ScrIntrDef_GAME_ENDING: st_gameflow's ending arm. After the ending it\n"
                          "returns to the title. Progress is snapshotted and restored there, and\n"
                          "the save prompt is declined.");
    ImGui::SameLine();
    ImGui::TextUnformatted("ending demos (ScrIntrDef_GAME_ENDING)");

    ImGui::SeparatorText("Colossi (SH_BossStatusDEFAULT rows)");
    const std::int32_t count = d::bossSheetCount();
    if (count <= 0)
        ImGui::TextDisabled("The boss sheet is not loaded yet.");
    if (count > 0 && ImGui::BeginTable("scenes", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("row");
        ImGui::TableSetupColumn("colossus");
        ImGui::TableSetupColumn("intro");
        ImGui::TableSetupColumn("death");
        ImGui::TableSetupColumn("shrine demo");
        ImGui::TableHeadersRow();
        for (std::int32_t row = 0; row < count; ++row) {
            ImGui::PushID(row);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("%d", row);
            ImGui::TableNextColumn();
            const int boss = d::sceneBossOfRow(row);
            ImGui::TextUnformatted(boss ? d::bossNames()[boss - 1].fanName : "?");
            char buf[192];
            ImGui::TableNextColumn();
            ImGui::BeginDisabled(!ready);
            if (d::iconButton("##intro", d::Icon::Play, nullptr))
                d::sceneQueue(d::SceneKind::Intro, row);
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("Play the intro\nbossStatTimeAttackJumpSekiban(%d): the jump to this colossus;\n"
                                  "its script plays the boot demo when it starts.",
                                  row);
            ImGui::TableNextColumn();
            ImGui::BeginDisabled(!ready);
            if (d::iconButton("##death", d::Icon::Play, nullptr))
                d::sceneQueue(d::SceneKind::Death, row);
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("Play the death\nThe jump, then SCRBossDebugDeath once the colossus runs:\n"
                                  "st_boss_dead, death stage %s, then the shrine demo.",
                                  stageText(d::sceneDeathStage(row), buf, sizeof buf));
            ImGui::TableNextColumn();
            ImGui::BeginDisabled(!ready);
            if (d::iconButton("##shrine", d::Icon::Play, "Play the shrine demo"))
                d::sceneQueue(d::SceneKind::Shrine, row);
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::TextUnformatted(stageText(d::sceneShrineStage(row), buf, sizeof buf));
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("bossStatSetDeadBoss + ScrIntrDef_JUMP_HOKORA: st_jumphokoraflow.\n"
                                  "Progress is snapshotted and restored, and the save prompt is declined.");
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGuiDrv::End();
#endif
}
#endif  // AOM_DEBUG_TOOLS
