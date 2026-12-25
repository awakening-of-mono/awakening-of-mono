// The Lua `input`, `screen`, `sound` and `text` tables. Built with /EHs
// like mod_lua_backend.cpp. A C function reads and checks its arguments into plain values first and raises only
// after the C++ objects of its work are gone, so a Lua error never leaves through a frame holding one.
#include "mod_interface_lua_backend.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#include <SDL.h>
#include <imgui.h>

#include "mod_lua_include_backend.h"

#include "mod_hook_lua_backend.h"

namespace kernel {
namespace platform {

namespace {

namespace fs = std::filesystem;

const ModInterfaceHost* g_host = nullptr;

constexpr int kMaxActions = 64;
constexpr std::size_t kMaxItems = 512;  // per mod per tick
constexpr std::size_t kMaxTextLen = 4096;
const char* const kLanguages[] = {"en", "fr", "de", "it", "es", "ja"};

// The PadButton bits (kernel/pad/pad.h) by the names AOM_PAD_SCRIPT uses.
struct PadName {
    const char* name;
    std::uint16_t bit;
};
const PadName kPadNames[] = {{"select", 0x0001},   {"l3", 0x0002},     {"r3", 0x0004},    {"start", 0x0008},
                             {"up", 0x0010},       {"right", 0x0020},  {"down", 0x0040},  {"left", 0x0080},
                             {"l2", 0x0100},       {"r2", 0x0200},     {"l1", 0x0400},    {"r1", 0x0800},
                             {"triangle", 0x1000}, {"circle", 0x2000}, {"cross", 0x4000}, {"square", 0x8000}};

std::uint16_t padBit(const std::string& name) {
    for (const PadName& p : kPadNames)
        if (name == p.name)
            return p.bit;
    return 0;
}
const char* padNameOf(std::uint16_t bit) {
    for (const PadName& p : kPadNames)
        if (p.bit == bit)
            return p.name;
    return "";
}
// A key by its SDL name ("F", "Space", "Left Shift"), any case; SDL_SCANCODE_UNKNOWN when there is none.
SDL_Scancode keyCode(const std::string& name) {
    return name.empty() ? SDL_SCANCODE_UNKNOWN : SDL_GetScancodeFromName(name.c_str());
}

// ------------------------------------------------ input

struct Action {
    std::string name;
    std::string defPad, defKey;  // the mod's defaults
    std::string pad, key;        // in force: the player's binding, else the default
    bool down = false, prev = false;
};
struct ModActions {
    std::vector<Action> actions;
};
struct Input {
    std::map<std::string, ModActions> mods;  // by mod key; kept across reloads for the Mods window
    // The player's bindings: (mod, action) -> (pad, key); "-" for none.
    std::map<std::pair<std::string, std::string>, std::pair<std::string, std::string>> player;
    fs::path file;
    // The Mods window's rebinding: which action waits for a press, of which kind.
    std::string capMod, capAction;
    bool capPad = false;
    std::uint16_t capPadStart = 0;
    std::vector<std::uint8_t> capKeysStart;
    unsigned ticks = 0;
};
Input& input() {
    static Input in;
    return in;
}

void applyPlayer(const std::string& mod, Action& a) {
    a.pad = a.defPad;
    a.key = a.defKey;
    const auto it = input().player.find({mod, a.name});
    if (it == input().player.end())
        return;
    a.pad = it->second.first == "-" ? std::string() : it->second.first;
    a.key = it->second.second == "-" ? std::string() : it->second.second;
}

void loadBindings() {
    Input& in = input();
    in.player.clear();
    std::ifstream f(in.file, std::ios::binary);
    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> part;
        std::stringstream ss(line);
        std::string p;
        while (std::getline(ss, p, '\t'))
            part.push_back(p);
        if (part.size() == 4)
            in.player[{part[0], part[1]}] = {part[2], part[3]};
    }
}

void saveBindings() {
    Input& in = input();
    if (in.file.empty())
        return;
    const fs::path tmp = in.file.string() + ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        f << "# Mods' input actions as the player bound them: mod, action, pad button, key (- for none).\n";
        for (const auto& [k, v] : in.player)
            f << k.first << '\t' << k.second << '\t' << v.first << '\t' << v.second << '\n';
    }
    std::error_code ec;
    fs::rename(tmp, in.file, ec);
    if (ec)
        std::fprintf(stderr, "[mod-input] cannot write %s: %s\n", in.file.string().c_str(), ec.message().c_str());
}

Action* findAction(const std::string& mod, const std::string& name) {
    auto it = input().mods.find(mod);
    if (it == input().mods.end())
        return nullptr;
    for (Action& a : it->second.actions)
        if (a.name == name)
            return &a;
    return nullptr;
}

bool keyDown(const std::string& key) {
    const SDL_Scancode sc = keyCode(key);
    if (sc == SDL_SCANCODE_UNKNOWN)
        return false;
    int n = 0;
    const Uint8* ks = SDL_GetKeyboardState(&n);
    return ks != nullptr && sc < n && ks[sc] != 0;
}

// input.action(name, {pad = "l3", key = "F"})
int luaInputAction(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua_getfield(L, 2, "pad");
    const char* pad = lua_isnil(L, -1) ? "" : lua_tostring(L, -1);
    lua_getfield(L, 2, "key");
    const char* key = lua_isnil(L, -1) ? "" : lua_tostring(L, -1);
    if (pad == nullptr || key == nullptr)
        return luaL_error(L, "input.action: 'pad' and 'key' must be names");
    const std::size_t nameLen = std::strlen(name);
    if (nameLen == 0 || nameLen > 64)
        return luaL_error(L, "input.action: the name must be 1 to 64 characters");
    if (*pad != '\0' && padBit(pad) == 0)
        return luaL_error(L,
                          "input.action: no pad button '%s' (cross circle square triangle l1 r1 l2 r2 l3 r3 start "
                          "select up down left right)",
                          pad);
    if (*key != '\0' && SDL_GetScancodeFromName(key) == SDL_SCANCODE_UNKNOWN)
        return luaL_error(L, "input.action: no key '%s' (a key's name, such as \"F\", \"Space\" or \"Left Shift\")",
                          key);
    bool full = false;
    {
        const std::string mod = modKeyOf(L);
        ModActions& m = input().mods[mod];
        Action* a = findAction(mod, name);
        if (a == nullptr && m.actions.size() >= kMaxActions) {
            full = true;
        } else {
            if (a == nullptr) {
                m.actions.push_back(Action{});
                a = &m.actions.back();
                a->name = name;
            }
            a->defPad = pad;
            a->defKey = key;
            applyPlayer(mod, *a);
        }
    }
    if (full)
        return luaL_error(L, "input.action: a mod has at most %d actions", kMaxActions);
    return 0;
}

int actionState(lua_State* L, int which) {
    const char* name = luaL_checkstring(L, 1);
    int r = -1;
    {
        const Action* a = findAction(modKeyOf(L), name);
        if (a != nullptr)
            r = which == 0 ? (a->down && !a->prev) : which == 1 ? a->down : (!a->down && a->prev);
    }
    if (r < 0)
        return luaL_error(L, "input: no action '%s' (input.action declares it)", name);
    lua_pushboolean(L, r);
    return 1;
}
int luaInputPressed(lua_State* L) {
    return actionState(L, 0);
}
int luaInputHeld(lua_State* L) {
    return actionState(L, 1);
}
int luaInputReleased(lua_State* L) {
    return actionState(L, 2);
}

int luaInputBinding(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    char pad[32] = {}, key[64] = {};
    bool found = false;
    {
        const Action* a = findAction(modKeyOf(L), name);
        if (a != nullptr) {
            found = true;
            std::snprintf(pad, sizeof pad, "%s", a->pad.c_str());
            std::snprintf(key, sizeof key, "%s", a->key.c_str());
        }
    }
    if (!found)
        return luaL_error(L, "input.binding: no action '%s' (input.action declares it)", name);
    if (pad[0])
        lua_pushstring(L, pad);
    else
        lua_pushnil(L);
    if (key[0])
        lua_pushstring(L, key);
    else
        lua_pushnil(L);
    return 2;
}

// ------------------------------------------------ screen

std::map<lua_State*, std::vector<ModScreenItem>>& drawLists() {
    static std::map<lua_State*, std::vector<ModScreenItem>> d;
    return d;
}

struct Style {
    std::uint32_t rgb = 0xFFFFFF;
    float alpha = 1, size = 24, width = 2;
    int align = 0;
    bool fill = true;
};

double optField(lua_State* L, int t, const char* name, double def, const char* fn) {
    lua_getfield(L, t, name);
    double v = def;
    if (!lua_isnil(L, -1)) {
        if (!lua_isnumber(L, -1))
            luaL_error(L, "%s: '%s' must be a number", fn, name);
        v = lua_tonumber(L, -1);
    }
    lua_pop(L, 1);
    return v;
}

Style readStyle(lua_State* L, int t, const char* fn) {
    Style s;
    if (lua_isnoneornil(L, t))
        return s;
    luaL_checktype(L, t, LUA_TTABLE);
    const double c = optField(L, t, "color", 0xFFFFFF, fn);
    if (c < 0 || c > 0xFFFFFF)
        luaL_error(L, "%s: 'color' must be 0xRRGGBB", fn);
    s.rgb = static_cast<std::uint32_t>(c);
    s.alpha = static_cast<float>(std::clamp(optField(L, t, "alpha", 1, fn), 0.0, 1.0));
    s.size = static_cast<float>(optField(L, t, "size", 24, fn));
    s.width = static_cast<float>(optField(L, t, "width", 2, fn));
    if (!(s.size > 0 && s.size <= 720) || !(s.width > 0 && s.width <= 720))
        luaL_error(L, "%s: 'size' and 'width' must be above 0 and at most 720", fn);
    lua_getfield(L, t, "align");
    if (!lua_isnil(L, -1)) {
        const char* a = lua_tostring(L, -1);
        s.align = a == nullptr                    ? -1
                  : std::strcmp(a, "left") == 0   ? 0
                  : std::strcmp(a, "center") == 0 ? 1
                  : std::strcmp(a, "right") == 0  ? 2
                                                  : -1;
        if (s.align < 0)
            luaL_error(L, "%s: 'align' must be \"left\", \"center\" or \"right\"", fn);
    }
    lua_pop(L, 1);
    lua_getfield(L, t, "fill");
    if (!lua_isnil(L, -1))
        s.fill = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    return s;
}

void needTick(lua_State* L, const char* fn) {
    if (g_modGameContext <= 0)
        luaL_error(L, "%s: only from on_tick, an observer or a hook (what it draws shows until the next tick)", fn);
    if (g_host == nullptr || g_host->screenSet == nullptr)
        luaL_error(L, "%s: this exe cannot draw for mods", fn);
}

// Adds one item; false when the mod's list is full this tick.
bool addItem(lua_State* L, ModScreenItem::Kind kind, const Style& s, const float* v, const char* text) {
    std::vector<ModScreenItem>& list = drawLists()[L];
    if (list.size() >= kMaxItems)
        return false;
    ModScreenItem it;
    it.kind = kind;
    it.x = v[0];
    it.y = v[1];
    it.x2 = v[2];
    it.y2 = v[3];
    it.rgb = s.rgb;
    it.alpha = s.alpha;
    it.size = s.size;
    it.width = s.width;
    it.align = s.align;
    it.fill = s.fill;
    if (text != nullptr)
        it.text = text;
    list.push_back(std::move(it));
    return true;
}

// screen.text(x, y, text, {size=, color=, alpha=, align=})
int luaScreenText(lua_State* L) {
    needTick(L, "screen.text");
    const float v[4] = {static_cast<float>(luaL_checknumber(L, 1)), static_cast<float>(luaL_checknumber(L, 2)), 0, 0};
    std::size_t n = 0;
    const char* text = luaL_checklstring(L, 3, &n);
    const Style s = readStyle(L, 4, "screen.text");
    if (n > kMaxTextLen)
        return luaL_error(L, "screen.text: at most %d bytes of text", static_cast<int>(kMaxTextLen));
    if (!addItem(L, ModScreenItem::Text, s, v, text))
        return luaL_error(L, "screen.text: a mod draws at most %d things a tick", static_cast<int>(kMaxItems));
    return 0;
}

// screen.rect(x, y, w, h, {color=, alpha=, fill=, width=})
int luaScreenRect(lua_State* L) {
    needTick(L, "screen.rect");
    const float v[4] = {static_cast<float>(luaL_checknumber(L, 1)), static_cast<float>(luaL_checknumber(L, 2)),
                        static_cast<float>(luaL_checknumber(L, 3)), static_cast<float>(luaL_checknumber(L, 4))};
    const Style s = readStyle(L, 5, "screen.rect");
    if (!addItem(L, ModScreenItem::Rect, s, v, nullptr))
        return luaL_error(L, "screen.rect: a mod draws at most %d things a tick", static_cast<int>(kMaxItems));
    return 0;
}

// screen.line(x1, y1, x2, y2, {color=, alpha=, width=})
int luaScreenLine(lua_State* L) {
    needTick(L, "screen.line");
    const float v[4] = {static_cast<float>(luaL_checknumber(L, 1)), static_cast<float>(luaL_checknumber(L, 2)),
                        static_cast<float>(luaL_checknumber(L, 3)), static_cast<float>(luaL_checknumber(L, 4))};
    const Style s = readStyle(L, 5, "screen.line");
    if (!addItem(L, ModScreenItem::Line, s, v, nullptr))
        return luaL_error(L, "screen.line: a mod draws at most %d things a tick", static_cast<int>(kMaxItems));
    return 0;
}

int luaScreenSize(lua_State* L) {
    float w = 960;
    if (g_host == nullptr || g_host->screenWidth == nullptr || !g_host->screenWidth(w))
        w = 960;
    lua_pushnumber(L, w);
    lua_pushnumber(L, 720);
    return 2;
}

// ------------------------------------------------ sound

std::map<lua_State*, std::vector<int>>& sounds() {
    static std::map<lua_State*, std::vector<int>> s;
    return s;
}

// A path under the mod's sounds/: parts of letters, digits, '_', '-' and '.', no "." or "..".
bool soundPath(lua_State* L, const char* rel, fs::path& out, char* err, std::size_t errSize) {
    std::string r = rel;
    std::size_t start = 0;
    for (;;) {
        const std::size_t slash = r.find('/', start);
        const std::string part = r.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        bool ok = !part.empty() && part != "." && part != "..";
        for (const char c : part)
            ok = ok && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
                        c == '-' || c == '.');
        if (!ok) {
            std::snprintf(err, errSize,
                          "'%s' is not a path inside sounds/ (parts of letters, digits, '_', '-' and '.')", rel);
            return false;
        }
        if (slash == std::string::npos)
            break;
        start = slash + 1;
    }
    out = modFolderOf(L) / "sounds" / fs::u8path(r);
    return true;
}

// sound.play(file, {volume=, loop=})
int luaSoundPlay(lua_State* L) {
    const char* file = luaL_checkstring(L, 1);
    double volume = 1;
    bool loop = false;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        volume = std::clamp(optField(L, 2, "volume", 1, "sound.play"), 0.0, 1.0);
        lua_getfield(L, 2, "loop");
        loop = lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
    }
    if (g_host == nullptr || g_host->playFile == nullptr)
        return luaL_error(L, "sound.play: this exe has no mod sound");
    char err[320] = {};
    int handle = 0;
    {
        fs::path p;
        if (soundPath(L, file, p, err, sizeof err)) {
            std::string why;
            handle = g_host->playFile(p, static_cast<float>(volume), loop, why);
            if (handle <= 0)
                std::snprintf(err, sizeof err, "sound.play: %s: %s", file, why.c_str());
            else
                sounds()[L].push_back(handle);
        }
    }
    if (handle <= 0)
        return luaL_error(L, "%s", err);
    lua_pushinteger(L, handle);
    return 1;
}

int luaSoundStop(lua_State* L) {
    const lua_Integer h = luaL_checkinteger(L, 1);
    if (g_host != nullptr && g_host->stopSound != nullptr) {
        std::vector<int>& mine = sounds()[L];
        if (std::find(mine.begin(), mine.end(), static_cast<int>(h)) != mine.end())
            g_host->stopSound(static_cast<int>(h));
    }
    return 0;
}

int luaSoundPlaying(lua_State* L) {
    const lua_Integer h = luaL_checkinteger(L, 1);
    bool on = false;
    if (g_host != nullptr && g_host->soundPlaying != nullptr) {
        std::vector<int>& mine = sounds()[L];
        on = std::find(mine.begin(), mine.end(), static_cast<int>(h)) != mine.end() &&
             g_host->soundPlaying(static_cast<int>(h));
    }
    lua_pushboolean(L, on);
    return 1;
}

// sound.play_se(name): the game has no sound effect numbers to offer, as each effect is a record in game memory that
// its SeList symbol points at.
int luaSoundPlaySe(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    if (g_modGameContext <= 0)
        return luaL_error(L, "sound.play_se: only from on_tick, an observer or a hook");
    if (g_host == nullptr || g_host->playSe == nullptr)
        return luaL_error(L, "sound.play_se: this exe has no mod sound");
    char err[256] = {};
    {
        std::string why;
        if (!g_host->playSe(name, why))
            std::snprintf(err, sizeof err, "sound.play_se: %s", why.c_str());
    }
    if (err[0])
        return luaL_error(L, "%s", err);
    return 0;
}

// ------------------------------------------------ text

// What each state set, per (language, key), in the order they set it; the last one is in force.
std::map<std::pair<std::string, std::string>, std::vector<std::pair<lua_State*, std::string>>>& textSets() {
    static std::map<std::pair<std::string, std::string>, std::vector<std::pair<lua_State*, std::string>>> t;
    return t;
}

bool validLang(const char* l) {
    for (const char* k : kLanguages)
        if (std::strcmp(k, l) == 0)
            return true;
    return false;
}

void setText(lua_State* L, const std::string& lang, const std::string& key, const std::string& text) {
    auto& v = textSets()[{lang, key}];
    v.erase(std::remove_if(v.begin(), v.end(), [&](const auto& e) { return e.first == L; }), v.end());
    v.emplace_back(L, text);
    g_host->textSet(lang, key, &text);
}

bool needText(lua_State* L, const char* fn, char* err, std::size_t n) {
    (void)L;
    if (g_host == nullptr || g_host->textSet == nullptr) {
        std::snprintf(err, n, "%s: this exe has no game text for mods", fn);
        return false;
    }
    return true;
}

// text.get(id, lang)
int luaTextGet(lua_State* L) {
    const char* key = luaL_checkstring(L, 1);
    const char* lang = luaL_optstring(L, 2, "");
    char err[200] = {};
    bool found = false;
    if (needText(L, "text.get", err, sizeof err)) {
        std::string out;
        const std::string l = *lang ? std::string(lang) : g_host->textLanguage();
        if (!validLang(l.c_str())) {
            std::snprintf(err, sizeof err, "text.get: no language '%s' (en fr de it es ja)", l.c_str());
        } else if (g_host->textGet(l, key, out)) {
            found = true;
            lua_pushlstring(L, out.data(), out.size());
        }
    }
    if (err[0])
        return luaL_error(L, "%s", err);
    if (!found)
        lua_pushnil(L);
    return 1;
}

// text.set(id, text, lang)
int luaTextSet(lua_State* L) {
    std::size_t kn = 0, tn = 0;
    const char* key = luaL_checklstring(L, 1, &kn);
    const char* text = luaL_checklstring(L, 2, &tn);
    const char* lang = luaL_optstring(L, 3, "");
    char err[200] = {};
    if (kn == 0 || kn > 128 || tn > kMaxTextLen)
        std::snprintf(err, sizeof err, "text.set: the id must be 1 to 128 bytes and the text at most %d",
                      static_cast<int>(kMaxTextLen));
    else if (*lang && !validLang(lang))
        std::snprintf(err, sizeof err, "text.set: no language '%s' (en fr de it es ja)", lang);
    else if (needText(L, "text.set", err, sizeof err)) {
        const std::string k(key, kn), t(text, tn);
        for (const char* l : kLanguages)
            if (!*lang || std::strcmp(l, lang) == 0)
                setText(L, l, k, t);
    }
    if (err[0])
        return luaL_error(L, "%s", err);
    return 0;
}

int luaTextLanguage(lua_State* L) {
    char lang[8] = "en";
    if (g_host != nullptr && g_host->textLanguage != nullptr)
        std::snprintf(lang, sizeof lang, "%s", g_host->textLanguage().c_str());
    lua_pushstring(L, lang);
    return 1;
}

// text.find(needle, lang)
int luaTextFind(lua_State* L) {
    const char* needle = luaL_checkstring(L, 1);
    const char* lang = luaL_optstring(L, 2, "");
    char err[200] = {};
    if (needText(L, "text.find", err, sizeof err)) {
        std::vector<std::pair<std::string, std::string>> out;
        const std::string l = *lang ? std::string(lang) : g_host->textLanguage();
        if (!validLang(l.c_str()))
            std::snprintf(err, sizeof err, "text.find: no language '%s' (en fr de it es ja)", l.c_str());
        else if (*needle == '\0')
            std::snprintf(err, sizeof err, "text.find: the text to find is empty");
        else
            g_host->textFind(l, needle, 50, out);
        if (!err[0]) {
            lua_createtable(L, static_cast<int>(out.size()), 0);
            for (std::size_t i = 0; i < out.size(); ++i) {
                lua_createtable(L, 0, 2);
                lua_pushlstring(L, out[i].first.data(), out[i].first.size());
                lua_setfield(L, -2, "id");
                lua_pushlstring(L, out[i].second.data(), out[i].second.size());
                lua_setfield(L, -2, "text");
                lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
            }
        }
    }
    if (err[0])
        return luaL_error(L, "%s", err);
    return 1;
}

// text/<lang>.txt: "id<TAB>text" per line, '#' a comment, "\n" a line break.
void loadTextFolder(lua_State* L) {
    if (g_host == nullptr || g_host->textSet == nullptr)
        return;
    const fs::path dir = modFolderOf(L) / "text";
    std::error_code ec;
    if (!fs::is_directory(dir, ec))
        return;
    for (const char* lang : kLanguages) {
        std::ifstream f(dir / (std::string(lang) + ".txt"), std::ios::binary);
        if (!f)
            continue;
        std::string line;
        int n = 0, bad = 0;
        while (std::getline(f, line)) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (n == 0 && bad == 0 && line.compare(0, 3, "\xEF\xBB\xBF") == 0)
                line.erase(0, 3);
            if (line.empty() || line[0] == '#')
                continue;
            const std::size_t tab = line.find('\t');
            if (tab == 0 || tab == std::string::npos || tab > 128 || line.size() - tab - 1 > kMaxTextLen) {
                ++bad;
                continue;
            }
            std::string text;
            for (std::size_t i = tab + 1; i < line.size(); ++i) {
                if (line[i] == '\\' && i + 1 < line.size() && line[i + 1] == 'n') {
                    text += '\n';
                    ++i;
                } else {
                    text += line[i];
                }
            }
            setText(L, lang, line.substr(0, tab), text);
            ++n;
        }
        std::string msg = "text/" + std::string(lang) + ".txt: " + std::to_string(n) + " string(s)";
        if (bad)
            msg += ", " + std::to_string(bad) + " line(s) not \"id<TAB>text\" skipped";
        modWriteLog(L, bad ? "warn" : "info", msg);
    }
}

}  // namespace

void modInterfaceSetHost(const ModInterfaceHost* host) {
    g_host = host;
}

void modInterfaceOpen(lua_State* L) {
    static const luaL_Reg kInput[] = {{"action", luaInputAction},   {"pressed", luaInputPressed},
                                      {"held", luaInputHeld},       {"released", luaInputReleased},
                                      {"binding", luaInputBinding}, {nullptr, nullptr}};
    luaL_newlib(L, kInput);
    lua_setglobal(L, "input");
    static const luaL_Reg kScreen[] = {{"text", luaScreenText},
                                       {"rect", luaScreenRect},
                                       {"line", luaScreenLine},
                                       {"size", luaScreenSize},
                                       {nullptr, nullptr}};
    luaL_newlib(L, kScreen);
    lua_setglobal(L, "screen");
    static const luaL_Reg kSound[] = {{"play", luaSoundPlay},
                                      {"stop", luaSoundStop},
                                      {"playing", luaSoundPlaying},
                                      {"play_se", luaSoundPlaySe},
                                      {nullptr, nullptr}};
    luaL_newlib(L, kSound);
    lua_setglobal(L, "sound");
    static const luaL_Reg kText[] = {{"get", luaTextGet},
                                     {"set", luaTextSet},
                                     {"language", luaTextLanguage},
                                     {"find", luaTextFind},
                                     {nullptr, nullptr}};
    luaL_newlib(L, kText);
    lua_setglobal(L, "text");
    loadTextFolder(L);
}

void modInterfaceForget(lua_State* L) {
    drawLists().erase(L);
    const auto s = sounds().find(L);
    if (s != sounds().end()) {
        if (g_host != nullptr && g_host->stopSound != nullptr)
            for (int h : s->second)
                g_host->stopSound(h);
        sounds().erase(s);
    }
    for (auto it = textSets().begin(); it != textSets().end();) {
        auto& v = it->second;
        const bool top = !v.empty() && v.back().first == L;
        v.erase(std::remove_if(v.begin(), v.end(), [&](const auto& e) { return e.first == L; }), v.end());
        if (top && g_host != nullptr && g_host->textSet != nullptr)
            g_host->textSet(it->first.first, it->first.second, v.empty() ? nullptr : &v.back().second);
        it = v.empty() ? textSets().erase(it) : std::next(it);
    }
}

void modInterfaceTick() {
    Input& in = input();
    ++in.ticks;
    const std::uint16_t pad = (g_host != nullptr && g_host->padDown != nullptr) ? g_host->padDown(0) : 0;
    for (auto& [mod, m] : in.mods)
        for (Action& a : m.actions) {
            a.prev = a.down;
            const std::uint16_t bit = padBit(a.pad);
            a.down = (bit != 0 && (pad & bit) != 0) || keyDown(a.key);
            if (a.down != a.prev)
                std::fprintf(stderr, "[mod-input] %s.%s %s (tick %u, pad %s, key %s)\n", mod.c_str(), a.name.c_str(),
                             a.down ? "pressed" : "released", in.ticks, a.pad.empty() ? "-" : a.pad.c_str(),
                             a.key.empty() ? "-" : a.key.c_str());
        }
    for (auto& [L, list] : drawLists())
        list.clear();
}

void modInterfaceAfterTick() {
    if (g_host == nullptr || g_host->screenSet == nullptr)
        return;
    std::vector<ModScreenItem> all;
    for (auto& [L, list] : drawLists())
        for (ModScreenItem& it : list)
            all.push_back(it);
    g_host->screenSet(std::move(all));
}

void modInterfaceSetBindingsFile(const std::filesystem::path& file) {
    input().file = file;
    loadBindings();
    for (auto& [mod, m] : input().mods)
        for (Action& a : m.actions)
            applyPlayer(mod, a);
}

void modInterfaceDrawInput(const std::string& modKey) {
    Input& in = input();
    const auto it = in.mods.find(modKey);
    if (it == in.mods.end() || it->second.actions.empty())
        return;
    if (!ImGui::CollapsingHeader("Input", ImGuiTreeNodeFlags_DefaultOpen))
        return;
    // A capture in progress takes the next pad button or key pressed after it began; Escape cancels it.
    if (in.capMod == modKey) {
        int n = 0;
        const Uint8* ks = SDL_GetKeyboardState(&n);
        Action* a = findAction(in.capMod, in.capAction);
        bool done = a == nullptr || (ks != nullptr && n > SDL_SCANCODE_ESCAPE && ks[SDL_SCANCODE_ESCAPE]);
        if (!done && in.capPad) {
            const std::uint16_t pad = (g_host != nullptr && g_host->padDown != nullptr) ? g_host->padDown(0) : 0;
            const std::uint16_t fresh = static_cast<std::uint16_t>(pad & ~in.capPadStart);
            in.capPadStart &= pad;
            for (const PadName& p : kPadNames)
                if (!done && (fresh & p.bit)) {
                    a->pad = p.name;
                    done = true;
                }
        } else if (!done && ks != nullptr) {
            for (int sc = SDL_SCANCODE_A; sc < n && sc < static_cast<int>(in.capKeysStart.size()) && !done; ++sc) {
                if (ks[sc] && !in.capKeysStart[static_cast<std::size_t>(sc)] && sc != SDL_SCANCODE_ESCAPE) {
                    a->key = SDL_GetScancodeName(static_cast<SDL_Scancode>(sc));
                    done = true;
                }
                if (!ks[sc])
                    in.capKeysStart[static_cast<std::size_t>(sc)] = 0;
            }
        }
        if (done) {
            if (a != nullptr) {
                in.player[{modKey, a->name}] = {a->pad.empty() ? "-" : a->pad, a->key.empty() ? "-" : a->key};
                saveBindings();
            }
            in.capMod.clear();
            in.capAction.clear();
        }
    }
    ImGui::TextDisabled("The game reads these buttons too; a binding is kept for the next start.");
    for (Action& a : it->second.actions) {
        ImGui::PushID(a.name.c_str());
        ImGui::Text("%s: pad %s, key %s%s", a.name.c_str(), a.pad.empty() ? "none" : a.pad.c_str(),
                    a.key.empty() ? "none" : a.key.c_str(), a.down ? " (held)" : "");
        const bool waiting = in.capMod == modKey && in.capAction == a.name;
        ImGui::SameLine();
        if (ImGui::SmallButton(waiting && in.capPad ? "Press a button..." : "Pad")) {
            in.capMod = modKey;
            in.capAction = a.name;
            in.capPad = true;
            in.capPadStart = (g_host != nullptr && g_host->padDown != nullptr) ? g_host->padDown(0) : 0;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(waiting && !in.capPad ? "Press a key..." : "Key")) {
            int n = 0;
            const Uint8* ks = SDL_GetKeyboardState(&n);
            in.capMod = modKey;
            in.capAction = a.name;
            in.capPad = false;
            in.capKeysStart.assign(ks != nullptr ? ks : nullptr, ks != nullptr ? ks + n : nullptr);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Default")) {
            in.player.erase({modKey, a.name});
            applyPlayer(modKey, a);
            saveBindings();
        }
        ImGui::PopID();
    }
}

}  // namespace platform
}  // namespace kernel
