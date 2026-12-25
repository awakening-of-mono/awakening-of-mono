#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
#if defined(AOM_HAS_IMGUI)
#include <imgui.h>
#include "debug_menu_driver.h"

namespace aom::dbg {

// Icon buttons for the debug tools: shapes drawn with ImDrawList (the default font has no media
// glyphs). The tooltip names the action and its hotkey.
enum class Icon { Play, Pause, Stop, StepFwd, StepBack, Slower, Faster, Next, Copy, Paste, Warp, Kill, Fight, Here };

inline void drawIcon(ImDrawList* dl, Icon ic, ImVec2 a, ImVec2 b, ImU32 col) {
    const ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
    const float r = (b.y - a.y) * 0.30f;
    const float th = r * 0.28f < 1.5f ? 1.5f : r * 0.28f;
    auto tri = [&](float x0, float x1) {  // filled triangle pointing from x0 to x1
        dl->AddTriangleFilled(ImVec2(x0, c.y - r), ImVec2(x0, c.y + r), ImVec2(x1, c.y), col);
    };
    auto bar = [&](float x, float w) { dl->AddRectFilled(ImVec2(x, c.y - r), ImVec2(x + w, c.y + r), col); };
    switch (ic) {
    case Icon::Play:
        tri(c.x - r * 0.8f, c.x + r);
        break;
    case Icon::Pause:
        bar(c.x - r * 0.75f, r * 0.5f);
        bar(c.x + r * 0.25f, r * 0.5f);
        break;
    case Icon::Stop:
        dl->AddRectFilled(ImVec2(c.x - r * 0.85f, c.y - r * 0.85f), ImVec2(c.x + r * 0.85f, c.y + r * 0.85f), col);
        break;
    case Icon::StepFwd:
        tri(c.x - r, c.x + r * 0.5f);
        bar(c.x + r * 0.55f, r * 0.4f);
        break;
    case Icon::StepBack:
        bar(c.x - r * 0.95f, r * 0.4f);
        tri(c.x + r, c.x - r * 0.5f);
        break;
    case Icon::Slower:
        tri(c.x, c.x - r);
        tri(c.x + r, c.x);
        break;
    case Icon::Faster:
        tri(c.x - r, c.x);
        tri(c.x, c.x + r);
        break;
    case Icon::Next:
        tri(c.x - r * 1.3f, c.x - r * 0.15f);
        tri(c.x - r * 0.25f, c.x + r * 0.9f);
        bar(c.x + r * 0.95f, r * 0.35f);
        break;
    case Icon::Copy:
        dl->AddRect(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r * 0.4f, c.y + r * 0.4f), col, 0.0f, 0, th);
        dl->AddRectFilled(ImVec2(c.x - r * 0.4f, c.y - r * 0.4f), ImVec2(c.x + r, c.y + r), col);
        break;
    case Icon::Paste:
        dl->AddRect(ImVec2(c.x - r * 0.8f, c.y - r * 0.8f), ImVec2(c.x + r * 0.8f, c.y + r), col, 0.0f, 0, th);
        dl->AddRectFilled(ImVec2(c.x - r * 0.4f, c.y - r * 1.05f), ImVec2(c.x + r * 0.4f, c.y - r * 0.55f), col);
        dl->AddLine(ImVec2(c.x - r * 0.4f, c.y), ImVec2(c.x + r * 0.4f, c.y), col, th);
        dl->AddLine(ImVec2(c.x - r * 0.4f, c.y + r * 0.45f), ImVec2(c.x + r * 0.4f, c.y + r * 0.45f), col, th);
        break;
    case Icon::Warp:
        dl->AddLine(ImVec2(c.x - r * 1.2f, c.y), ImVec2(c.x + r * 0.1f, c.y), col, th);
        dl->AddTriangleFilled(ImVec2(c.x - r * 0.1f, c.y - r * 0.55f), ImVec2(c.x - r * 0.1f, c.y + r * 0.55f),
                              ImVec2(c.x + r * 0.5f, c.y), col);
        dl->AddCircle(ImVec2(c.x + r * 0.75f, c.y), r * 0.55f, col, 0, th);
        break;
    case Icon::Kill:
        dl->AddLine(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), col, th * 1.4f);
        dl->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x + r, c.y - r), col, th * 1.4f);
        break;
    case Icon::Fight:  // a sword, point up-right
        dl->AddLine(ImVec2(c.x - r * 0.55f, c.y + r * 0.55f), ImVec2(c.x + r, c.y - r), col, th * 1.3f);
        dl->AddLine(ImVec2(c.x - r * 0.9f, c.y + r * 0.1f), ImVec2(c.x - r * 0.1f, c.y + r * 0.9f), col, th);
        dl->AddLine(ImVec2(c.x - r * 0.55f, c.y + r * 0.55f), ImVec2(c.x - r, c.y + r), col, th * 1.3f);
        break;
    case Icon::Here:  // crosshair
        dl->AddCircle(c, r * 0.7f, col, 0, th);
        dl->AddLine(ImVec2(c.x - r * 1.15f, c.y), ImVec2(c.x - r * 0.35f, c.y), col, th);
        dl->AddLine(ImVec2(c.x + r * 0.35f, c.y), ImVec2(c.x + r * 1.15f, c.y), col, th);
        dl->AddLine(ImVec2(c.x, c.y - r * 1.15f), ImVec2(c.x, c.y - r * 0.35f), col, th);
        dl->AddLine(ImVec2(c.x, c.y + r * 0.35f), ImVec2(c.x, c.y + r * 1.15f), col, th);
        break;
    }
}

// `id` is the ImGui id ("##name"); `tip` may be null when the caller sets its own tooltip.
// `small` matches SmallButton's height (a row's on a touch screen), otherwise Button's.
inline bool iconButton(const char* id, Icon ic, const char* tip, bool small = true) {
    const ImGuiStyle& st = ImGui::GetStyle();
    const bool low = small && !ImGuiDrv::touch();
    const float line = ImGui::GetTextLineHeight(), h = low ? line : ImGui::GetFrameHeight();
    if (low)
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(st.FramePadding.x, 0.0f));
    const bool pressed = ImGuiDrv::Button(id, ImVec2((small ? line : h) * 1.6f, h));
    if (low)
        ImGui::PopStyleVar();
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    const float inset = small && !low ? (h - line) * 0.5f : (b.y - a.y) * 0.08f;
    drawIcon(ImGui::GetWindowDrawList(), ic, ImVec2(a.x, a.y + inset), ImVec2(b.x, b.y - inset),
             ImGui::GetColorU32(ImGuiCol_Text));
    if (tip && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", tip);
    return pressed;
}

// An ASCII "icon" (for actions with no drawn shape), with a tooltip.
inline bool textIconButton(const char* label, const char* tip, bool small = true) {
    const bool pressed = small ? ImGuiDrv::SmallButton(label) : ImGuiDrv::Button(label);
    if (tip && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", tip);
    return pressed;
}

}  // namespace aom::dbg

#endif  // AOM_HAS_IMGUI
#endif  // AOM_DEBUG_TOOLS
