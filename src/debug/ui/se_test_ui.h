#pragma once
#if AOM_DEBUG_TOOLS

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <SDL.h>
#include "debug_ui.h"
#include "player_cheats.h"

// SETEST (e3demo DBGCORE 0x3A48, pick callback 0x3F40), play only: the sheet menu lists
// SH_SeListDEFAULT and a pick plays the row with sePlay3D at a geometry node on the player.
namespace manager {
namespace se_test_detail {

constexpr std::uint32_t kPlayerGroup =
    (cell::gamecore::gcGlobalVar +
     offsetof(::gamecore::GcGlobalVar, playerGroup));  // gcGlobalVar+0x2B0 (e3demo +0x260)

inline std::uint32_t rd(std::uint32_t a) {
    return *::kernel::ps2mem::ps2ptr<std::uint32_t>(a);
}

// 0x3A48: the sheet is the import itself, unless it is the loader's undefined-symbol value.
inline std::uint32_t sheet() {
    const std::uint32_t s = ::kernel::xff_import::resolveImport("SH_SeListDEFAULT");
    if (s == 0 || s == static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol))
        return 0;
    return s;
}
inline int count() {
    const std::uint32_t s = sheet();
    return s ? static_cast<int>(rd(s + 12u)) : 0;
}
inline std::uint32_t record(int i) {
    return rd(sheet() + 16u) + static_cast<std::uint32_t>(i) * 16u;
}
inline const char* name(int i, char* out, int n) {
    const std::uint32_t p = rd(record(i));
    if (p == 0 || !::kernel::ps2mem::isMapped(p))
        return "?";
    return ::manager::orig::eucJpToUtf8(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(p)), out, n);
}

// DBGCORE .bss 0x690: the geometry node the callback fills; sePlay3D keeps its 32-bit address.
inline std::uint32_t node() {
    static const std::uint32_t n =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::kernel::ps2mem::mallocAlign(0, 0x40, 16)));
    return n;
}

// 0x3F40, minus the edit-work hooks (getEditWorkInitData / setStartEditWorkTool are not in retail).
inline std::int32_t play(int i) {
    if (i < 0 || i >= count() || node() == 0)
        return 0;
    const std::int64_t obj = ::gamecore::SCRGetFirstObj(kPlayerGroup);
    ::manager::SetGeometryPointerNodePosState(
        reinterpret_cast<::manager::GeometryPointer*>(static_cast<std::uintptr_t>(node())),
        static_cast<std::int32_t>(obj), 0, const_cast<float*>(&::IdentityQuaternion[0]),
        const_cast<float*>(&::ZeroPoint[0]));
    const std::int32_t voice = ::manager::sePlay3D(static_cast<std::int32_t>(record(i)), node(), 0u, 0u);
    char buf[128];
    SDL_Log("[se-test] play row %d '%s' -> sePlay3D voice 0x%08x", i, name(i, buf, sizeof buf),
            static_cast<unsigned>(voice));
    return voice;
}

inline int& selected() {
    static int s = 0;
    return s;
}

// AOM_SE_TEST_PLAY=<frames after the player appears>[,row].
inline void selfTest() {
    static long start = -1;
    static int row = 0;
    static const bool parsed = [] {
        if (const char* e = std::getenv("AOM_SE_TEST_PLAY")) {
            char* end = nullptr;
            start = std::strtol(e, &end, 10);
            if (end && *end == ',')
                row = static_cast<int>(std::strtol(end + 1, nullptr, 10));
        }
        return true;
    }();
    (void)parsed;
    static long present = 0;
    if (start < 0 || !::manager::player_cheats_detail::playerPresent())
        return;
    if (present++ != start)
        return;
    char buf[128];
    SDL_Log("[se-test] sheet=0x%08x count=%d node=0x%08x", sheet(), count(), node());
    for (int i = 0; i < count() && i < 8; ++i)
        SDL_Log("[se-test] row %d record=0x%08x flags=0x%08x '%s'", i, record(i), rd(record(i) + 8u),
                name(i, buf, sizeof buf));
    const std::int32_t voice = play(row);
    SDL_Log("[se-test] sePlay3D(row %d '%s') -> voice 0x%08x; node obj=0x%08x", row,
            row < count() ? name(row, buf, sizeof buf) : "", static_cast<unsigned>(voice), node() ? rd(node()) : 0u);
}

}  // namespace se_test_detail

inline void DebugUI::drawSeTest() {
    namespace D = se_test_detail;
    D::selfTest();
#if HAS_IMGUI
    if (!ImGuiDrv::shown(showSeTest))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(380, 460), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("SE test", &showSeTest)) {
        ImGuiDrv::End();
        return;
    }
    const int n = D::count();
    if (n <= 0) {
        ImGui::TextDisabled("SH_SeListDEFAULT is not loaded.");
        ImGuiDrv::End();
        return;
    }
    const bool canPlay = ::manager::player_cheats_detail::playerPresent();
    ImGui::BeginDisabled(!canPlay);
    if (ImGuiDrv::Button(">"))
        D::play(D::selected());
    ImGui::EndDisabled();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("Play the selected SE at the player (sePlay3D). Double-click a row also plays.");
    ImGui::SameLine();
    ImGui::Text("%d sounds", n);
    char buf[128];
    char label[160];
    if (ImGui::BeginChild("se_list")) {
        for (int i = 0; i < n; ++i) {
            std::snprintf(label, sizeof label, "%3d  %s", i, D::name(i, buf, sizeof buf));
            if (ImGuiDrv::Selectable(label, D::selected() == i, ImGuiSelectableFlags_AllowDoubleClick)) {
                D::selected() = i;
                if (canPlay && ImGuiDrv::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                    D::play(i);
            }
        }
    }
    ImGui::EndChild();
    ImGuiDrv::End();
#endif
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
