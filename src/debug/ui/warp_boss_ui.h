#pragma once
#include <imgui.h>
#include "debug_ui.h"
#include "boss_panel.h"
#include "../warp_boss_backend.h"

inline void manager::DebugUI::drawWarpBoss() {
#if HAS_IMGUI
    if (!ImGuiDrv::shown(showWarpBoss))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(440, 560), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Warp / Boss", &showWarpBoss)) {
        ImGuiDrv::End();
        return;
    }
    namespace d = ::aom::dbg;
    namespace B = boss_panel_detail;
    const bool idle = d::reloadIdle() && d::playerObj() != 0 && !d::variationWarp().running && d::warpInGameplay();
    float p[3] = {0, 0, 0};
    if (d::playerPos(p))
        ImGui::Text("Player (%.1f, %.1f, %.1f)  area %d", p[0], p[1], p[2], d::areaOfWorld(p[0], p[2]));
    else
        ImGui::TextDisabled("No player object");
    {
        char line[192];
        const bool have = d::formatPosLine(line, sizeof line);
        ImGui::BeginDisabled(!have);
        if (d::iconButton("##copypos", d::Icon::Copy, "Copy position"))
            ImGui::SetClipboardText(line);
        ImGui::EndDisabled();
        if (have && ImGui::IsItemHovered())
            ImGui::SetTooltip("Copy position\n%s", line);
    }
    if (!idle)
        ImGui::TextColored(ImVec4(1, 0.7f, 0.3f, 1), "Busy: a stage request, a demo or a camera cut, or no player");

    const B::State boss = B::read();
    if (ImGuiDrv::CollapsingHeader("Colossi", ImGuiTreeNodeFlags_DefaultOpen)) {
        const ImGuiTableFlags tf = ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit;
        if (ImGui::BeginTable("colossi", 5, tf)) {
            ImGui::TableSetupColumn("Colossus", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("Fight");
            ImGui::TableSetupColumn("Warp");
            ImGui::TableSetupColumn("Kill");
            ImGui::TableSetupColumn("Restart point");
            ImGui::TableHeadersRow();
            for (int n = 1; n <= 16; ++n) {
                const int32_t row = d::bossRowIndex(n);
                d::WarpTarget t;
                const bool warpOk = d::resolveWarp(d::bossNames()[n - 1].shortName, t);
                const bool active = boss.fan == n;
                ImGui::PushID(n);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                if (active)
                    ImGui::TextColored(ImVec4(1, 0.85f, 0.3f, 1), "%s", d::bossNames()[n - 1].fanName);
                else
                    ImGui::TextUnformatted(d::bossNames()[n - 1].fanName);
                ImGui::TableNextColumn();
                ImGui::BeginDisabled(!idle || row < 0);
                if (d::iconButton("##fight", d::Icon::Fight, nullptr))
                    d::requestBoss(n);
                ImGui::EndDisabled();
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                    ImGui::SetTooltip(
                        "Fight\nbossStatTimeAttackJumpSekiban(row %d): earlier colossi dead, this one active", row);
                ImGui::TableNextColumn();
                ImGui::BeginDisabled(!idle || !warpOk);
                if (d::iconButton("##warp", d::Icon::Warp, nullptr))
                    d::requestWarpBoss(n);
                ImGui::EndDisabled();
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                    const unsigned now = ::gamecore::stagemanager_getSegmentVariation();
                    if (active)
                        ImGui::SetTooltip("Warp\nScrIntrDef_JUMP_SEKIBAN: the game's own jump to this colossus's\n"
                                          "restart point, which boots its intro (boss state unchanged)");
                    else if (warpOk && t.variation >= 0 && static_cast<unsigned>(t.variation) != now)
                        ImGui::SetTooltip("Warp\nStage reload into variation %d (the world is in %u), then this\n"
                                          "colossus's restart point (boss state unchanged)",
                                          t.variation, now);
                    else
                        ImGui::SetTooltip("Warp\nTeleport to this colossus's restart point (boss state unchanged)");
                }
                ImGui::TableNextColumn();
                if (active) {
                    ImGui::BeginDisabled(!B::canKill(boss));
                    if (d::iconButton("##kill", d::Icon::Kill, nullptr))
                        B::kill(boss);
                    ImGui::EndDisabled();
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                        ImGui::SetTooltip("Kill\nSCRBossDebugDeath(obj): at the colossus's next motion shift it\n"
                                          "zeroes life and raises ScrIntrDef_DEAD_BOSS, as a killing stab does");
                }
                ImGui::TableNextColumn();
                if (warpOk)
                    ImGui::TextDisabled("area %d (%.0f, %.0f, %.0f)", t.area, t.off[0], t.off[1], t.off[2]);
                else
                    ImGui::TextDisabled("no row");
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }
    if (ImGuiDrv::CollapsingHeader("Other warps", ImGuiTreeNodeFlags_DefaultOpen)) {
        d::WarpTarget shrine;
        const bool shrineOk = d::resolveWarp("shrine", shrine);
        ImGui::BeginDisabled(!idle || !shrineOk);
        if (ImGuiDrv::SmallButton("Shrine"))
            d::requestWarpArea(shrine);
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::TextDisabled("Shrine of Worship, area %d", shrine.area);
        static float xyz[3] = {0, 0, 0};
        ImGuiDrv::SetNextItemWidth(220);
        ImGuiDrv::InputFloat3("##xyz", xyz, "%.1f");
        ImGui::SameLine();
        if (d::iconButton("##here", d::Icon::Here, "Here: the player's position")) {
            xyz[0] = p[0];
            xyz[1] = p[1];
            xyz[2] = p[2];
        }
        ImGui::SameLine();
        if (d::iconButton("##paste", d::Icon::Paste, "Paste a copied position"))
            d::parsePosLine(ImGui::GetClipboardText(), xyz);
        ImGui::SameLine();
        ImGui::BeginDisabled(!idle);
        if (d::iconButton("##teleport", d::Icon::Warp, "Teleport to x, y, z"))
            d::requestWarpWorld(xyz[0], xyz[1], xyz[2]);
        ImGui::EndDisabled();
    }
    ImGuiDrv::End();
#endif
}
