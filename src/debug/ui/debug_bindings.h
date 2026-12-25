#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)

#include <cstdint>
#include <cstdio>
#include "../../kernel/memory/ps2_memory.h"

#if defined(AOM_HAS_IMGUI)
#include <imgui.h>
#include "debug_menu_driver.h"
#define AOM_DBG_HAS_IMGUI 1
#else
#define AOM_DBG_HAS_IMGUI 0
#endif

namespace manager {
namespace dbg {

// True iff *p is safe to read/write. Genuine 64-bit host pointers (>=4GB) are always
// accepted; any low address must lie inside a committed ps2mem region.
inline bool ptrReadable(const void* p) {
    const std::uintptr_t a = reinterpret_cast<std::uintptr_t>(p);
    if (a == 0)
        return false;
    if (a >= 0x100000000ULL)
        return true;                                            // real 64-bit host pointer (C++ global/heap)
    return kernel::ps2mem::isMapped(a, sizeof(std::uint32_t));  // low addr -> must be a PS2 region
}

#if AOM_DBG_HAS_IMGUI

// Greyed, disabled row for an accessor whose pointer is not safe to dereference.
inline void unmappedRow(const char* label) {
    ImGui::TextDisabled("%s  (unmapped)", label);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("accessor returned an address outside any committed ps2mem region\n"
                          "(unported / mis-resolved / not yet initialised) — not bound");
}

// Checkbox bound to an int flag treated as 0/1. Returns true on change.
inline bool checkbox(const char* label, int* p) {
    if (!ptrReadable(p)) {
        unmappedRow(label);
        return false;
    }
    bool v = (*p != 0);
    if (ImGuiDrv::Checkbox(label, &v)) {
        *p = v ? 1 : 0;
        return true;
    }
    return false;
}

// Integer slider bound to *p, clamped to [lo,hi].
inline bool sliderInt(const char* label, int* p, int lo, int hi) {
    if (!ptrReadable(p)) {
        unmappedRow(label);
        return false;
    }
    return ImGuiDrv::SliderInt(label, p, lo, hi);
}

// Float slider bound to *p, clamped to [lo,hi].
inline bool sliderFloat(const char* label, float* p, float lo, float hi, const char* fmt = "%.3f") {
    if (!ptrReadable(p)) {
        unmappedRow(label);
        return false;
    }
    return ImGuiDrv::SliderFloat(label, p, lo, hi, fmt);
}

// Raw integer field (for selectors whose value set is unknown — refine to combo later).
inline bool intField(const char* label, int* p) {
    if (!ptrReadable(p)) {
        unmappedRow(label);
        return false;
    }
    return ImGuiDrv::InputInt(label, p);
}

// Combo over a fixed item list, bound to an int mode selector. An out-of-range live
// value is shown as "(N)" without being clobbered until the user picks an item.
inline bool combo(const char* label, int* p, const char* const items[], int count) {
    if (!ptrReadable(p)) {
        unmappedRow(label);
        return false;
    }
    const int v = *p;
    char fallback[24];
    const char* preview;
    if (v >= 0 && v < count) {
        preview = items[v];
    } else {
        std::snprintf(fallback, sizeof(fallback), "(%d)", v);
        preview = fallback;
    }
    bool changed = false;
    if (ImGuiDrv::BeginCombo(label, preview)) {
        for (int i = 0; i < count; ++i) {
            const bool sel = (v == i);
            if (ImGuiDrv::Selectable(items[i], sel)) {
                *p = i;
                changed = true;
            }
            if (sel)
                ImGui::SetItemDefaultFocus();
        }
        ImGuiDrv::EndCombo();
    }
    return changed;
}

#else  // !AOM_DBG_HAS_IMGUI — no-op stubs so debug_ui.h compiles without ImGui

inline void unmappedRow(const char*) {}
inline bool checkbox(const char*, int*) {
    return false;
}
inline bool sliderInt(const char*, int*, int, int) {
    return false;
}
inline bool sliderFloat(const char*, float*, float, float, const char* = "%.3f") {
    return false;
}
inline bool intField(const char*, int*) {
    return false;
}
inline bool combo(const char*, int*, const char* const[], int) {
    return false;
}

#endif  // AOM_DBG_HAS_IMGUI

}  // namespace dbg
}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
