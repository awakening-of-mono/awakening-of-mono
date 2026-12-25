#pragma once
#if AOM_DEBUG_TOOLS  // whole file: host debug tools (CMake AOM_DEBUG_TOOLS)
#if defined(AOM_HAS_IMGUI)
// Headless driver for the F1 debug UI. The debug
// UI calls these instead of the ImGui widgets; with no action due this frame each one is the ImGui
// call itself. AOM_DBG_SET / AOM_DBG_CLICK / AOM_DBG_DCLICK act on a widget by its label path and
// return "changed" from it, so the caller's own change branch runs; AOM_DBG_LIST logs every widget.
#include <imgui.h>
#include <imgui_internal.h>
#include <SDL.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include "../../kernel/debug/crash_report_writer.h"

namespace ImGuiDrv {
namespace detail {

enum Kind { kSet, kClick, kDClick };

struct Action {
    long frame;
    std::string path;
    std::string value;
    Kind kind;
    bool done;
    std::string comboOld;
};

struct Scope {
    std::string path;
    std::string header;
    bool fake;
};

struct State {
    bool parsed = false;
    std::vector<Action> actions;
    std::vector<long> listFrames;
    long frame = 0;
    bool active = false;
    bool listing = false;
    std::vector<Scope> stack;
    std::vector<char> skipped;
    std::unordered_map<std::string, int> seen;
    bool lastActioned = false;
    bool lastDouble = false;
    int listed = 0;
};

inline State& st() {
    static State s;
    return s;
}

inline void parse(const char* env, Kind kind) {
    const char* spec = std::getenv(env);
    if (!spec)
        return;
    std::string all(spec);
    size_t pos = 0;
    while (pos < all.size()) {
        size_t semi = all.find(';', pos);
        if (semi == std::string::npos)
            semi = all.size();
        const std::string item = all.substr(pos, semi - pos);
        pos = semi + 1;
        const size_t colon = item.find(':');
        if (colon == std::string::npos)
            continue;
        Action a{std::strtol(item.c_str(), nullptr, 10), item.substr(colon + 1), "", kind, false, ""};
        if (kind == kSet) {
            const size_t eq = a.path.rfind('=');
            if (eq == std::string::npos)
                continue;
            a.value = a.path.substr(eq + 1);
            a.path.resize(eq);
        }
        st().actions.push_back(a);
    }
}

inline void ensureParsed() {
    State& s = st();
    if (s.parsed)
        return;
    s.parsed = true;
    parse("AOM_DBG_SET", kSet);
    parse("AOM_DBG_CLICK", kClick);
    parse("AOM_DBG_DCLICK", kDClick);
    for (const char* l = std::getenv("AOM_DBG_LIST"); l && *l;) {
        char* e = nullptr;
        const long f = std::strtol(l, &e, 10);
        if (e == l)
            break;
        s.listFrames.push_back(f);
        l = *e ? e + 1 : e;
    }
}

inline std::string leaf(const char* label) {
    const char* h = std::strstr(label, "##");
    return (h && h != label) ? std::string(label, static_cast<size_t>(h - label)) : std::string(label);
}

inline std::string itemPath(const char* label) {
    State& s = st();
    std::string p;
    if (!s.stack.empty()) {
        const Scope& top = s.stack.back();
        p = top.header.empty() ? top.path : top.header;
        p += '/';
    }
    p += leaf(label);
    const int n = ++s.seen[p];
    if (n > 1)
        p += "#" + std::to_string(n);
    return p;
}

// '*' in an action path matches any run of characters (labels may hold '/'). Returns true when
// the pattern matches all of `str`, or with `prefix`, when it matches `str` followed by '/'.
inline bool glob(const char* p, const char* str, bool prefix) {
    if (!*str)
        return prefix ? (*p == '/' || (*p == '*' && glob(p + 1, str, prefix)))
                      : (*p == 0 || (*p == '*' && glob(p + 1, str, prefix)));
    if (*p == '*')
        return glob(p + 1, str, prefix) || glob(p, str + 1, prefix);
    return *p == *str && glob(p + 1, str + 1, prefix);
}

inline bool onPath(const std::string& path) {
    State& s = st();
    if (s.listing)
        return true;
    for (const Action& a : s.actions)
        if (!a.done && a.frame == s.frame && glob(a.path.c_str(), path.c_str(), true))
            return true;
    return false;
}

inline Action* hit(const std::string& path) {
    State& s = st();
    for (Action& a : s.actions)
        if (!a.done && a.frame == s.frame && glob(a.path.c_str(), path.c_str(), false))
            return &a;
    return nullptr;
}

inline bool disabled() {
    return (GImGui->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0;
}

inline void list(const char* type, const std::string& path, const std::string& value) {
    State& s = st();
    if (!s.listing)
        return;
    ++s.listed;
    SDL_Log("[dbg-list] %-14s %s = %s%s", type, path.c_str(), value.c_str(), disabled() ? "  (disabled)" : "");
}

inline std::string fmt(double v) {
    char b[48];
    std::snprintf(b, sizeof b, "%g", v);
    return b;
}

// Returns the action due on this item, or nullptr; a due action on a disabled item is logged and
// dropped, as a click there does nothing.
inline Action* take(const std::string& path, bool enabled = true) {
    State& s = st();
    s.lastActioned = false;
    s.lastDouble = false;
    Action* a = hit(path);
    if (!a)
        return nullptr;
    a->done = true;
    if (!enabled || disabled()) {
        SDL_Log("[dbg-set] frame %ld %s disabled, not applied", s.frame, path.c_str());
        return nullptr;
    }
    s.lastActioned = true;
    s.lastDouble = a->kind == kDClick;
    return a;
}

inline void logChange(const std::string& path, const std::string& from, const std::string& to) {
    SDL_Log("[dbg-set] frame %ld %s %s -> %s", st().frame, path.c_str(), from.c_str(), to.c_str());
}

inline bool parseBool(const Action& a, bool cur) {
    if (a.kind != kSet)
        return !cur;
    return a.value == "1" || a.value == "true" || a.value == "on";
}

inline bool setBool(const std::string& path, Action* a, bool* v) {
    const bool cur = *v, nv = parseBool(*a, cur);
    logChange(path, cur ? "1" : "0", nv ? "1" : "0");
    if (nv == cur)
        return false;
    *v = nv;
    return true;
}

template <typename T> inline bool setScalar(const std::string& path, Action* a, T* v) {
    if (a->kind != kSet) {
        SDL_Log("[dbg-set] frame %ld %s needs a value (AOM_DBG_SET)", st().frame, path.c_str());
        return false;
    }
    const T nv = static_cast<T>(std::strtod(a->value.c_str(), nullptr));
    logChange(path, fmt(static_cast<double>(*v)), fmt(static_cast<double>(nv)));
    *v = nv;
    return true;
}

inline bool click(const std::string& path, Action* a, const char* what = "click") {
    if (!a->comboOld.empty())
        logChange(path.substr(0, path.rfind('/')), a->comboOld, path.substr(path.rfind('/') + 1));
    else
        logChange(path, "-", a->kind == kDClick ? "double-click" : what);
    return true;
}

inline bool beginScope(const std::string& path, bool real, bool enabled) {
    State& s = st();
    if (real) {
        s.stack.push_back({path, "", false});
        return true;
    }
    if (enabled && !disabled() && onPath(path)) {
        s.stack.push_back({path, "", true});
        return true;
    }
    return false;
}

inline bool endScope() {
    State& s = st();
    if (s.stack.empty())
        return true;
    const bool fake = s.stack.back().fake;
    s.stack.pop_back();
    return !fake;
}

}  // namespace detail

// Once per UI frame, after ImGui::NewFrame / before ImGui::Render.
inline void frameBegin() {
    using namespace detail;
    ensureParsed();
    State& s = st();
    ++s.frame;
    s.listing = false;
    for (const long f : s.listFrames)
        s.listing = s.listing || f == s.frame;
    s.active = s.listing;
    for (const Action& a : s.actions)
        if (!a.done && a.frame == s.frame)
            s.active = true;
    s.stack.clear();
    s.skipped.clear();
    s.seen.clear();
    s.listed = 0;
    if (s.listing)
        SDL_Log("[dbg-list] frame %ld begin", s.frame);
}

inline void frameEnd() {
    using namespace detail;
    State& s = st();
    if (!s.active)
        return;
    for (Action& a : s.actions)
        if (!a.done && a.frame == s.frame) {
            a.done = true;
            SDL_Log("[dbg-set] frame %ld %s NOT FOUND", s.frame, a.path.c_str());
        }
    if (s.listing)
        SDL_Log("[dbg-list] frame %ld end: %d widgets", s.frame, s.listed);
    s.active = false;
    s.listing = false;
}

// A tool window's visibility test: on an action or list frame every window draws, so a closed one
// can be reached; Begin below then drops the ones the action does not need.
inline bool shown(bool flag) {
    return flag || detail::st().active;
}

// The debug windows' size: 1, or on a dense touch screen the scale DebugScale (debug_scale.h) draws them at.
struct UiScale {
    float text = 1.0f;
    float menuSpacing = 0.0f;  // a menu's row spacing; 0: the style's
    float titleTouch = 0.0f;   // how far around a title bar's buttons a tap still counts
};
inline UiScale& uiScale() {
    static UiScale s;
    return s;
}
inline bool touch() {
    return uiScale().titleTouch > 0.0f;
}
inline float px(float v) {
    return v * uiScale().text;
}
inline ImVec2 px(float x, float y) {
    return ImVec2(px(x), px(y));
}
inline void SetNextItemWidth(float width) {
    ImGui::SetNextItemWidth(px(width));
}
inline void SetNextWindowSize(const ImVec2& size, ImGuiCond cond = 0) {
    ImVec2 s = px(size.x, size.y);
    if (uiScale().text != 1.0f) {
        const ImVec2 room = ImGui::GetMainViewport()->WorkSize;
        s = ImVec2(std::min(s.x, room.x * 0.95f), std::min(s.y, room.y * 0.95f));
    }
    ImGui::SetNextWindowSize(s, cond);
}

namespace detail {
inline bool begin(const char* name, bool* p_open, ImGuiWindowFlags flags) {
    ImVec2& pad = ImGui::GetStyle().TouchExtraPadding;
    const ImVec2 was = pad;
    if (uiScale().titleTouch > 0.0f)
        pad = ImVec2(uiScale().titleTouch, uiScale().titleTouch);
    const bool r = ImGui::Begin(name, p_open, flags);
    pad = was;
    return r;
}
// Crash reports say which debug options a run used. A popup's own buttons are not one.
inline bool used(const char* label, bool changed) {
    if (changed && (GImGui->CurrentWindow->Flags & ImGuiWindowFlags_Modal) == 0)
        ::kernel::debug::noteDebugOption(label);
    return changed;
}

// As tall as a row where a finger presses it.
inline bool smallButton(const char* label) {
    return touch() ? ImGui::Button(label) : ImGui::SmallButton(label);
}
inline bool beginMenu(const char* label, bool enabled) {
    const bool r = ImGui::BeginMenu(label, enabled);
    if (r && uiScale().menuSpacing > 0.0f)
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, uiScale().menuSpacing));
    return r;
}
}  // namespace detail

inline bool Begin(const char* name, bool* p_open = nullptr, ImGuiWindowFlags flags = 0) {
    using namespace detail;
    State& s = st();
    if (!s.active)
        return begin(name, p_open, flags);
    const std::string path = itemPath(name);
    if (p_open && !*p_open && !onPath(path)) {
        GImGui->NextWindowData.ClearFlags();
        s.skipped.push_back(1);
        s.stack.push_back({path, "", false});
        return false;
    }
    s.skipped.push_back(0);
    list("window", path, p_open && !*p_open ? "closed" : "open");
    const bool r = begin(name, p_open, flags);
    s.stack.push_back({path, "", false});
    return r;
}

inline void End() {
    using namespace detail;
    State& s = st();
    if (!s.active || s.skipped.empty()) {
        ImGui::End();
        return;
    }
    const bool skip = s.skipped.back() != 0;
    s.skipped.pop_back();
    if (!s.stack.empty())
        s.stack.pop_back();
    if (!skip)
        ImGui::End();
}

inline bool BeginMenu(const char* label, bool enabled = true) {
    using namespace detail;
    if (!st().active)
        return beginMenu(label, enabled);
    const std::string path = itemPath(label);
    list("menu", path, "");
    return beginScope(path, beginMenu(label, enabled), enabled);
}

inline void EndMenu() {
    if (!detail::st().active || detail::endScope()) {
        if (uiScale().menuSpacing > 0.0f)
            ImGui::PopStyleVar();
        ImGui::EndMenu();
    }
}

inline bool BeginCombo(const char* label, const char* preview, ImGuiComboFlags flags = 0) {
    using namespace detail;
    State& s = st();
    if (!s.active)
        return ImGui::BeginCombo(label, preview, flags);
    const std::string path = itemPath(label);
    list("combo", path, preview ? preview : "");
    if (Action* a = hit(path)) {
        a->done = true;
        if (disabled())
            SDL_Log("[dbg-set] frame %ld %s disabled, not applied", s.frame, path.c_str());
        else
            s.actions.push_back({s.frame, path + "/" + a->value, "", kClick, false, preview ? preview : ""});
    }
    return beginScope(path, ImGui::BeginCombo(label, preview, flags), true);
}

inline void EndCombo() {
    if (!detail::st().active || detail::endScope())
        ImGui::EndCombo();
}

inline bool BeginPopupModal(const char* name, bool* p_open = nullptr, ImGuiWindowFlags flags = 0) {
    using namespace detail;
    if (!st().active)
        return ImGui::BeginPopupModal(name, p_open, flags);
    const std::string path = itemPath(name);
    list("popup", path, "");
    return beginScope(path, ImGui::BeginPopupModal(name, p_open, flags), true);
}

inline void EndPopup() {
    if (!detail::st().active || detail::endScope())
        ImGui::EndPopup();
}

inline bool CollapsingHeader(const char* label, ImGuiTreeNodeFlags flags = 0) {
    using namespace detail;
    State& s = st();
    if (!s.active)
        return ImGui::CollapsingHeader(label, flags);
    if (!s.stack.empty())
        s.stack.back().header.clear();
    const std::string path = itemPath(label);
    const bool real = ImGui::CollapsingHeader(label, flags);
    list("header", path, real ? "open" : "closed");
    if (!s.stack.empty())
        s.stack.back().header = path;
    return real || onPath(path);
}

// A tab not selected is entered without drawing it when an action's path goes through it.
inline bool BeginTabItem(const char* label, bool* p_open = nullptr, ImGuiTabItemFlags flags = 0) {
    using namespace detail;
    if (!st().active)
        return ImGui::BeginTabItem(label, p_open, flags);
    const std::string path = itemPath(label);
    const bool real = ImGui::BeginTabItem(label, p_open, flags);
    list("tab", path, real ? "open" : "closed");
    return beginScope(path, real, true);
}

inline void EndTabItem() {
    if (!detail::st().active || detail::endScope())
        ImGui::EndTabItem();
}

inline bool Checkbox(const char* label, bool* v) {
    using namespace detail;
    if (!st().active)
        return used(label, ImGui::Checkbox(label, v));
    const std::string path = itemPath(label);
    const bool r = ImGui::Checkbox(label, v);
    list("checkbox", path, *v ? "1" : "0");
    Action* a = take(path);
    return used(label, a ? setBool(path, a, v) : r);
}

inline bool MenuItem(const char* label, const char* shortcut, bool* p_selected, bool enabled = true) {
    using namespace detail;
    if (!st().active)
        return used(label, ImGui::MenuItem(label, shortcut, p_selected, enabled));
    const std::string path = itemPath(label);
    const bool r = ImGui::MenuItem(label, shortcut, p_selected, enabled);
    list("menu_toggle", path, p_selected ? (*p_selected ? "1" : "0") : "");
    Action* a = take(path, enabled);
    if (!a)
        return used(label, r);
    if (!p_selected)
        return used(label, click(path, a));
    return used(label, setBool(path, a, p_selected));
}

inline bool MenuItem(const char* label, const char* shortcut = nullptr, bool selected = false, bool enabled = true) {
    using namespace detail;
    if (!st().active)
        return used(label, ImGui::MenuItem(label, shortcut, selected, enabled));
    const std::string path = itemPath(label);
    const bool r = ImGui::MenuItem(label, shortcut, selected, enabled);
    list("menu_item", path, selected ? "selected" : "");
    Action* a = take(path, enabled);
    return used(label, a ? click(path, a) : r);
}

inline bool SliderInt(const char* label, int* v, int v_min, int v_max, const char* format = "%d",
                      ImGuiSliderFlags flags = 0) {
    using namespace detail;
    if (!st().active)
        return used(label, ImGui::SliderInt(label, v, v_min, v_max, format, flags));
    const std::string path = itemPath(label);
    const bool r = ImGui::SliderInt(label, v, v_min, v_max, format, flags);
    list("slider_int", path, std::to_string(*v) + "  [" + std::to_string(v_min) + ".." + std::to_string(v_max) + "]");
    Action* a = take(path);
    return used(label, a ? setScalar(path, a, v) : r);
}

inline bool SliderFloat(const char* label, float* v, float v_min, float v_max, const char* format = "%.3f",
                        ImGuiSliderFlags flags = 0) {
    using namespace detail;
    if (!st().active)
        return used(label, ImGui::SliderFloat(label, v, v_min, v_max, format, flags));
    const std::string path = itemPath(label);
    const bool r = ImGui::SliderFloat(label, v, v_min, v_max, format, flags);
    list("slider_float", path, fmt(*v) + "  [" + fmt(v_min) + ".." + fmt(v_max) + "]");
    Action* a = take(path);
    return used(label, a ? setScalar(path, a, v) : r);
}

inline bool DragFloat(const char* label, float* v, float v_speed = 1.0f, float v_min = 0.0f, float v_max = 0.0f,
                      const char* format = "%.3f", ImGuiSliderFlags flags = 0) {
    using namespace detail;
    if (!st().active)
        return used(label, ImGui::DragFloat(label, v, v_speed, v_min, v_max, format, flags));
    const std::string path = itemPath(label);
    const bool r = ImGui::DragFloat(label, v, v_speed, v_min, v_max, format, flags);
    list("drag_float", path, fmt(*v) + "  [" + fmt(v_min) + ".." + fmt(v_max) + "]");
    Action* a = take(path);
    return used(label, a ? setScalar(path, a, v) : r);
}

inline bool InputFloat(const char* label, float* v, float step = 0.0f, float step_fast = 0.0f,
                       const char* format = "%.3f", ImGuiInputTextFlags flags = 0) {
    using namespace detail;
    if (!st().active)
        return used(label, ImGui::InputFloat(label, v, step, step_fast, format, flags));
    const std::string path = itemPath(label);
    const bool r = ImGui::InputFloat(label, v, step, step_fast, format, flags);
    list("input_float", path, fmt(*v));
    Action* a = take(path);
    return used(label, a ? setScalar(path, a, v) : r);
}

inline bool InputInt(const char* label, int* v, int step = 1, int step_fast = 100, ImGuiInputTextFlags flags = 0) {
    using namespace detail;
    if (!st().active)
        return used(label, ImGui::InputInt(label, v, step, step_fast, flags));
    const std::string path = itemPath(label);
    const bool r = ImGui::InputInt(label, v, step, step_fast, flags);
    list("input_int", path, std::to_string(*v));
    Action* a = take(path);
    return used(label, a ? setScalar(path, a, v) : r);
}

inline bool InputFloat3(const char* label, float v[3], const char* format = "%.3f", ImGuiInputTextFlags flags = 0) {
    using namespace detail;
    if (!st().active)
        return used(label, ImGui::InputFloat3(label, v, format, flags));
    const std::string path = itemPath(label);
    const bool r = ImGui::InputFloat3(label, v, format, flags);
    const std::string cur = fmt(v[0]) + "," + fmt(v[1]) + "," + fmt(v[2]);
    list("input_float3", path, cur);
    Action* a = take(path);
    if (!a)
        return used(label, r);
    float nv[3] = {v[0], v[1], v[2]};
    if (std::sscanf(a->value.c_str(), "%f,%f,%f", &nv[0], &nv[1], &nv[2]) != 3) {
        SDL_Log("[dbg-set] frame %ld %s needs x,y,z", st().frame, path.c_str());
        return false;
    }
    logChange(path, cur, fmt(nv[0]) + "," + fmt(nv[1]) + "," + fmt(nv[2]));
    std::memcpy(v, nv, sizeof nv);
    return used(label, true);
}

inline bool InputTextWithHint(const char* label, const char* hint, char* buf, size_t buf_size,
                              ImGuiInputTextFlags flags = 0, ImGuiInputTextCallback callback = nullptr,
                              void* user_data = nullptr) {
    using namespace detail;
    if (!st().active)
        return ImGui::InputTextWithHint(label, hint, buf, buf_size, flags, callback, user_data);
    const std::string path = itemPath(label);
    const bool r = ImGui::InputTextWithHint(label, hint, buf, buf_size, flags, callback, user_data);
    list("input_text", path, std::string("\"") + buf + "\"");
    Action* a = take(path);
    if (!a)
        return r;
    logChange(path, std::string("\"") + buf + "\"", "\"" + a->value + "\"");
    std::snprintf(buf, buf_size, "%s", a->value.c_str());
    return true;
}

inline bool Combo(const char* label, int* current_item, const char* const items[], int items_count,
                  int popup_max_height_in_items = -1) {
    using namespace detail;
    if (!st().active)
        return used(label, ImGui::Combo(label, current_item, items, items_count, popup_max_height_in_items));
    const std::string path = itemPath(label);
    const bool r = ImGui::Combo(label, current_item, items, items_count, popup_max_height_in_items);
    std::string opts;
    for (int i = 0; i < items_count; ++i)
        opts += std::string(i ? "|" : "") + items[i];
    list("combo_list", path, std::to_string(*current_item) + "  {" + opts + "}");
    Action* a = take(path);
    if (!a)
        return used(label, r);
    int nv = -1;
    for (int i = 0; i < items_count; ++i)
        if (a->value == items[i])
            nv = i;
    if (nv < 0) {
        char* e = nullptr;
        nv = static_cast<int>(std::strtol(a->value.c_str(), &e, 10));
        if (e == a->value.c_str() || nv < 0 || nv >= items_count) {
            SDL_Log("[dbg-set] frame %ld %s no item '%s'", st().frame, path.c_str(), a->value.c_str());
            return false;
        }
    }
    logChange(path, std::to_string(*current_item), std::to_string(nv));
    *current_item = nv;
    return used(label, true);
}

inline bool Button(const char* label, const ImVec2& size = ImVec2(0, 0)) {
    using namespace detail;
    if (!st().active)
        return used(label, ImGui::Button(label, size));
    const std::string path = itemPath(label);
    const bool r = ImGui::Button(label, size);
    list("button", path, "");
    Action* a = take(path);
    return used(label, a ? click(path, a) : r);
}

inline bool SmallButton(const char* label) {
    using namespace detail;
    if (!st().active)
        return used(label, smallButton(label));
    const std::string path = itemPath(label);
    const bool r = smallButton(label);
    list("button", path, "");
    Action* a = take(path);
    return used(label, a ? click(path, a) : r);
}

inline bool InvisibleButton(const char* str_id, const ImVec2& size, ImGuiButtonFlags flags = 0) {
    using namespace detail;
    if (!st().active)
        return ImGui::InvisibleButton(str_id, size, flags);
    const std::string path = itemPath(str_id);
    const bool r = ImGui::InvisibleButton(str_id, size, flags);
    list("invisible_btn", path, "");
    Action* a = take(path);
    return a ? click(path, a) : r;
}

inline bool ColorButton(const char* desc_id, const ImVec4& col, ImGuiColorEditFlags flags = 0,
                        const ImVec2& size = ImVec2(0, 0)) {
    using namespace detail;
    if (!st().active)
        return ImGui::ColorButton(desc_id, col, flags, size);
    const std::string path = itemPath(desc_id);
    const bool r = ImGui::ColorButton(desc_id, col, flags, size);
    list("color_button", path, "");
    Action* a = take(path);
    return a ? click(path, a) : r;
}

inline bool Selectable(const char* label, bool selected = false, ImGuiSelectableFlags flags = 0,
                       const ImVec2& size = ImVec2(0, 0)) {
    using namespace detail;
    if (!st().active)
        return used(label, ImGui::Selectable(label, selected, flags, size));
    const std::string path = itemPath(label);
    const bool r = ImGui::Selectable(label, selected, flags, size);
    list("selectable", path, selected ? "selected" : "");
    Action* a = take(path, (flags & ImGuiSelectableFlags_Disabled) == 0);
    return used(label, a ? click(path, a, "select") : r);
}

inline bool IsItemDeactivatedAfterEdit() {
    return (detail::st().active && detail::st().lastActioned) || ImGui::IsItemDeactivatedAfterEdit();
}

inline bool IsMouseDoubleClicked(ImGuiMouseButton button) {
    return (detail::st().active && detail::st().lastDouble) || ImGui::IsMouseDoubleClicked(button);
}

}  // namespace ImGuiDrv

#endif  // AOM_HAS_IMGUI
#endif  // AOM_DEBUG_TOOLS
