#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
#if defined(AOM_HAS_IMGUI)
// The debug windows on a small, dense touch screen (Android): the text is 13 dp (the display's density times the
// font's 13 px), less when the menu bar with its transport would not fit the display's width, and a row to tap is at
// least 22 dp. Only the debug windows' own drawing is scaled: the performance overlay and the Mods window keep theirs.
#include <imgui.h>

#include <algorithm>
#include <cmath>

#include "../../kernel/render/imgui_bgfx_backend.h"
#include "debug_menu_driver.h"

namespace aom::dbg {

// The menu bar's width at scale 1, the widest seen.
inline float& debugBarWidth() {
    static float w = 0.0f;
    return w;
}
inline void debugScaleNoteBar(float width) {
    debugBarWidth() = std::max(debugBarWidth(), width / ImGuiDrv::uiScale().text);
}

// A whole multiple of the font's 13 px draws its pixels sharp, so a scale just above one goes down to it.
inline float debugScale() {
    float s = ::manager::imguiBgfxDisplayDensity();
    if (debugBarWidth() > 0.0f)
        s = std::min(s, ImGui::GetIO().DisplaySize.x / debugBarWidth());
    if (s - std::floor(s) < 0.15f)
        s = std::floor(s);
    return std::max(s, 1.0f);
}

struct DebugScaleScope {
    ImGuiStyle saved;
    bool on = false;
    explicit DebugScaleScope(bool ui) {
        const float density = ::manager::imguiBgfxDisplayDensity();
        if (!ui || density <= 1.0f)
            return;
        const float s = debugScale();
        ImFont* const font = ::manager::imguiBgfxDebugFont(s);
        if (font == nullptr)
            return;
        on = true;
        ImGuiStyle& st = ImGui::GetStyle();
        saved = st;
        st.ScaleAllSizes(s);
        const float row = 22.0f * density, text = 13.0f * s;
        st.FramePadding.y = std::max(st.FramePadding.y, std::floor((row - text) * 0.5f));
        st.ScrollbarSize = std::max(st.ScrollbarSize, std::floor(16.0f * density));
        st.GrabMinSize = std::max(st.GrabMinSize, std::floor(14.0f * density));
        ImGuiDrv::uiScale() = {s, std::max(st.ItemSpacing.y, row - text), std::floor(5.0f * density)};
        ImGui::PushFont(font);
    }
    ~DebugScaleScope() {
        if (!on)
            return;
        ImGui::PopFont();
        ImGui::GetStyle() = saved;
        ImGuiDrv::uiScale() = {};
    }
    DebugScaleScope(const DebugScaleScope&) = delete;
    DebugScaleScope& operator=(const DebugScaleScope&) = delete;
};

}  // namespace aom::dbg

#endif  // AOM_HAS_IMGUI
#endif  // AOM_DEBUG_TOOLS
