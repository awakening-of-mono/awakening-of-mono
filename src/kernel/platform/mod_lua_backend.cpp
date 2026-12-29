#include "mod_lua_backend.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <future>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <intrin.h>
#else
#include "host_fiber_backend.h"
#endif

#include <SDL.h>
#include <imgui.h>
// Add from file's inflate: stb_image's zlib decoder, as static functions of this file only (bimg links two miniz copies
// that clash once anything else calls one).
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4505)
#endif
#include <stb/stb_image.h>
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#include <imgui_internal.h>
#include "mod_lua_include_backend.h"
#include <sol/sol.hpp>

#include "../render/imgui_bgfx_backend.h"
#include "../io/mod_groups_backend.h"
#include "data_location_backend.h"
#include "mod_arena_lua_backend.h"
#include "mod_ambient_lua_backend.h"
#include "mod_ball_lua_backend.h"
#include "mod_water_lua_backend.h"
#include "mod_photo_lua_backend.h"
#include "mod_player_lua_backend.h"
#include "mod_colossus_lua_backend.h"
#include "mod_cutscene_lua_backend.h"
#include "mod_data_lua_backend.h"
#include "mod_hook_lua_backend.h"
#include "mod_interface_lua_backend.h"
#include "mod_wildlife_lua_backend.h"
#include "settings_backend.h"
#include "version_backend.h"

namespace kernel {
namespace platform {

namespace {

bool probeArmed() {
    static const bool armed = [] {
        const char* v = std::getenv("AOM_MOD_LUA_PROBE");
        return v && *v && std::strcmp(v, "0") != 0;
    }();
    return armed;
}

const char* const kProbeScript = R"lua(
function trivial(x)
    return x + 1
end

pcall_levels = 0
function pcall_deep(n)
    pcall_levels = n
    local ok, err = pcall(pcall_deep, n + 1)
    if not ok then error(err, 0) end
    return n
end

reenter_levels = 0
function reenter_deep(n)
    reenter_levels = n
    local ok, err = reenter(reenter_deep, n + 1)
    if not ok then error(err, 0) end
    return n
end
)lua";

#ifdef _WIN32
constexpr unsigned char kPaint = 0xA5;
constexpr std::uintptr_t kPage = 0x1000;
// Left uncommitted below the painted region, for the guard page and the thread's stack guarantee.
constexpr std::uintptr_t kKeepFree = 128 * 1024;
// Unpainted room under the painter's return address for its own frame.
constexpr std::uintptr_t kGap = 512;

struct Bounds {
    std::uintptr_t reserveLow, base, limit;
};

Bounds bounds() {
    ULONG_PTR low = 0, high = 0;
    GetCurrentThreadStackLimits(&low, &high);
    const NT_TIB* tib = reinterpret_cast<const NT_TIB*>(NtCurrentTeb());
    return {static_cast<std::uintptr_t>(low), static_cast<std::uintptr_t>(high),
            reinterpret_cast<std::uintptr_t>(tib->StackLimit)};
}

struct Painted {
    std::uintptr_t sp0, lo;
};

// Commits the stack page by page down to kKeepFree above the reservation's floor, then fills it from kGap under
// this frame's return address. The fill is a plain loop so no callee frame lands inside it. A measured peak of
// exactly kGap means "at most kGap".
__declspec(noinline) Painted paintBelow() {
    const std::uintptr_t sp0 = reinterpret_cast<std::uintptr_t>(_AddressOfReturnAddress());
    const Bounds b = bounds();
    const std::uintptr_t floor = (b.reserveLow + kKeepFree + kPage - 1) & ~(kPage - 1);
    for (std::uintptr_t a = (b.limit & ~(kPage - 1)) - kPage; a >= floor; a -= kPage)
        *reinterpret_cast<volatile unsigned char*>(a) = 0;
    const std::uintptr_t lo = bounds().limit;
    for (volatile unsigned char* p = reinterpret_cast<unsigned char*>(lo);
         p < reinterpret_cast<unsigned char*>(sp0 - kGap); ++p)
        *p = kPaint;
    return {sp0, lo};
}

std::uintptr_t lowestTouched(const Painted& p) {
    const std::uintptr_t limitNow = bounds().limit;
    if (limitNow < p.lo)
        return limitNow;
    const unsigned char* q = reinterpret_cast<const unsigned char*>(p.lo);
    while (reinterpret_cast<std::uintptr_t>(q) < p.sp0 && *q == kPaint)
        ++q;
    return reinterpret_cast<std::uintptr_t>(q);
}

struct Use {
    std::size_t peak;   // below the measured call site
    std::size_t fiber;  // below the fiber's stack base
    std::size_t free;   // reservation left under the deepest byte touched
};

template <class F> __declspec(noinline) Use measure(F&& run) {
    const Painted p = paintBelow();
    run();
    const std::uintptr_t low = lowestTouched(p);
    const Bounds b = bounds();
    return {static_cast<std::size_t>(p.sp0 - low), static_cast<std::size_t>(b.base - low),
            static_cast<std::size_t>(low - b.reserveLow)};
}

void runProbe(int threadId) {
    const Bounds b = bounds();
    const std::uintptr_t sp = reinterpret_cast<std::uintptr_t>(_AddressOfReturnAddress());
    std::fprintf(stderr,
                 "[mod-lua] probe thread=%d %s LUAI_MAXCCALLS=%d reserve=%zu committed=%zu depth_at_probe=%zu\n",
                 threadId, LUA_RELEASE, AOM_LUAI_MAXCCALLS, static_cast<std::size_t>(b.base - b.reserveLow),
                 static_cast<std::size_t>(b.base - b.limit), static_cast<std::size_t>(b.base - sp));

    sol::state lua;
    lua.open_libraries(sol::lib::base, sol::lib::coroutine, sol::lib::string, sol::lib::table, sol::lib::math,
                       sol::lib::utf8);
    lua["dofile"] = sol::lua_nil;
    lua["loadfile"] = sol::lua_nil;
    lua.set_function("reenter", [](sol::protected_function fn, int n) {
        sol::protected_function_result r = fn(n);
        if (r.valid())
            return std::make_tuple(true, std::string());
        sol::error e = r;
        return std::make_tuple(false, std::string(e.what()));
    });
    sol::protected_function_result loaded = lua.safe_script(kProbeScript, sol::script_pass_on_error);
    if (!loaded.valid()) {
        sol::error e = loaded;
        std::fprintf(stderr, "[mod-lua] probe script failed: %s\n", e.what());
        return;
    }

    sol::protected_function trivial = lua["trivial"];
    int value = 0;
    const Use trivialUse = measure([&] {
        sol::protected_function_result r = trivial(41);
        value = r.valid() ? r.get<int>() : -1;
    });
    std::fprintf(stderr, "[mod-lua] case=trivial peak=%zu fiber=%zu free=%zu result=%d\n", trivialUse.peak,
                 trivialUse.fiber, trivialUse.free, value);

    for (const char* name : {"pcall_deep", "reenter_deep"}) {
        sol::protected_function deep = lua[name];
        bool ok = true;
        std::string err;
        const Use use = measure([&] {
            sol::protected_function_result r = deep(1);
            ok = r.valid();
            if (!ok) {
                sol::error e = r;
                err = e.what();
                err = err.substr(0, err.find('\n'));
            }
        });
        const std::string levelsName = std::string(name, std::strlen(name) - 5) + "_levels";
        const int levels = lua[levelsName].get_or(0);
        std::fprintf(stderr, "[mod-lua] case=%s peak=%zu fiber=%zu free=%zu levels=%d ok=%d err=\"%s\"\n", name,
                     use.peak, use.fiber, use.free, levels, ok ? 1 : 0, err.c_str());
    }
    std::fprintf(stderr, "[mod-lua] probe done\n");
}
#endif

}  // namespace

void modLuaFiberProbe(int threadId) {
    if (!probeArmed())
        return;
    static bool done = false;
    if (done)
        return;
    done = true;
#ifdef _WIN32
    try {
        runProbe(threadId);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[mod-lua] probe threw: %s\n", e.what());
    }
#else
    std::fprintf(stderr, "[mod-lua] probe thread=%d: the stack measurement is Windows-only\n", threadId);
#endif
    std::fflush(stderr);
}

// ===========================================================================================================
// Step 2: loader, sandbox, callbacks, Mods window
// ===========================================================================================================

namespace {

namespace fs = std::filesystem;

constexpr int kJsonMaxDepth = 64;
constexpr std::size_t kMaxFileBytes = 16u << 20;
constexpr int kHookEvery = 1000;
constexpr long long kInstructionBudget = 20000000;
constexpr std::size_t kMaxErrors = 100;
constexpr std::size_t kMaxLogLines = 500;
constexpr unsigned kFileCheckTicks = 30;
// A start with mods that runs this many ticks without reaching the title (a run that skips it) also counts as good.
constexpr unsigned kSettledTicks = 1800;
// The disc header has room for 39 more groups (mod_groups_backend.h); a mod takes at most 8.
constexpr std::size_t kMaxModGroups = 8;
// A replacement takes no header room; this only bounds a mod.json.
constexpr std::size_t kMaxReplacedGroups = 64;
constexpr std::size_t kMaxModSettings = 32;
constexpr std::size_t kMaxSettingChoices = 16;

// ---------------------------------------------------------------- JSON

struct Json {
    enum Type { Null, Bool, Int, Num, Str, Arr, Obj } type = Null;
    bool b = false;
    long long i = 0;
    double n = 0.0;
    std::string s;
    std::vector<Json> a;
    std::vector<std::pair<std::string, Json>> o;
    Json();
    Json(const Json&);
    Json(Json&&) noexcept;
    Json& operator=(const Json&);
    Json& operator=(Json&&) noexcept;
    ~Json();
};
// Out of line: libstdc++ needs Json complete before it instantiates the member vectors' special members.
Json::Json() = default;
Json::Json(const Json&) = default;
Json::Json(Json&&) noexcept = default;
Json& Json::operator=(const Json&) = default;
Json& Json::operator=(Json&&) noexcept = default;
Json::~Json() = default;

class JsonReader {
public:
    explicit JsonReader(const std::string& text) : t_(text) {}

    bool parse(Json& out, std::string& err) {
        if (t_.compare(0, 3, "\xEF\xBB\xBF") == 0)
            p_ = 3;
        skipSpace();
        bool ok = value(out, 0);
        if (ok) {
            skipSpace();
            if (p_ != t_.size())
                ok = fail("text after the value");
        }
        if (!ok)
            err = err_;
        return ok;
    }

private:
    const std::string& t_;
    std::size_t p_ = 0;
    std::string err_;

    bool fail(const char* what) {
        if (err_.empty()) {
            int line = 1, col = 1;
            for (std::size_t k = 0; k < p_ && k < t_.size(); ++k) {
                if (t_[k] == '\n') {
                    ++line;
                    col = 1;
                } else {
                    ++col;
                }
            }
            err_ = std::string(what) + " at line " + std::to_string(line) + ", column " + std::to_string(col);
        }
        return false;
    }
    char peek() const { return p_ < t_.size() ? t_[p_] : '\0'; }
    void skipSpace() {
        while (p_ < t_.size() && (t_[p_] == ' ' || t_[p_] == '\t' || t_[p_] == '\n' || t_[p_] == '\r'))
            ++p_;
    }
    bool literal(const char* w) {
        const std::size_t n = std::strlen(w);
        if (t_.compare(p_, n, w) != 0)
            return false;
        p_ += n;
        return true;
    }

    bool value(Json& v, int depth) {
        if (depth > kJsonMaxDepth)
            return fail("nested too deep");
        if (p_ >= t_.size())
            return fail("unexpected end of the text");
        const char c = t_[p_];
        if (c == '{')
            return object(v, depth);
        if (c == '[')
            return array(v, depth);
        if (c == '"') {
            v.type = Json::Str;
            return string(v.s);
        }
        if (literal("true")) {
            v.type = Json::Bool;
            v.b = true;
            return true;
        }
        if (literal("false")) {
            v.type = Json::Bool;
            return true;
        }
        if (literal("null"))
            return true;
        if (c == '-' || (c >= '0' && c <= '9'))
            return number(v);
        return fail("unexpected character");
    }

    bool object(Json& v, int depth) {
        ++p_;
        v.type = Json::Obj;
        skipSpace();
        if (peek() == '}') {
            ++p_;
            return true;
        }
        for (;;) {
            skipSpace();
            if (peek() != '"')
                return fail("expected a key in quotes");
            std::string key;
            if (!string(key))
                return false;
            for (const auto& kv : v.o)
                if (kv.first == key)
                    return fail(("duplicate key '" + key + "'").c_str());
            skipSpace();
            if (peek() != ':')
                return fail("expected ':'");
            ++p_;
            skipSpace();
            v.o.emplace_back(key, Json{});
            if (!value(v.o.back().second, depth + 1))
                return false;
            skipSpace();
            if (peek() == ',') {
                ++p_;
                continue;
            }
            if (peek() == '}') {
                ++p_;
                return true;
            }
            return fail("expected ',' or '}'");
        }
    }

    bool array(Json& v, int depth) {
        ++p_;
        v.type = Json::Arr;
        skipSpace();
        if (peek() == ']') {
            ++p_;
            return true;
        }
        for (;;) {
            skipSpace();
            v.a.emplace_back();
            if (!value(v.a.back(), depth + 1))
                return false;
            skipSpace();
            if (peek() == ',') {
                ++p_;
                continue;
            }
            if (peek() == ']') {
                ++p_;
                return true;
            }
            return fail("expected ',' or ']'");
        }
    }

    bool hex4(unsigned& out) {
        out = 0;
        for (int k = 0; k < 4; ++k) {
            const char c = peek();
            unsigned d;
            if (c >= '0' && c <= '9')
                d = static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f')
                d = static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F')
                d = static_cast<unsigned>(c - 'A' + 10);
            else
                return fail("bad \\u escape");
            out = out * 16 + d;
            ++p_;
        }
        return true;
    }

    static void utf8(std::string& s, unsigned cp) {
        if (cp < 0x80) {
            s += static_cast<char>(cp);
        } else if (cp < 0x800) {
            s += static_cast<char>(0xC0 | (cp >> 6));
            s += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            s += static_cast<char>(0xE0 | (cp >> 12));
            s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            s += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            s += static_cast<char>(0xF0 | (cp >> 18));
            s += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            s += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    bool string(std::string& s) {
        ++p_;
        for (;;) {
            if (p_ >= t_.size())
                return fail("unterminated string");
            const char c = t_[p_++];
            if (c == '"')
                return true;
            if (static_cast<unsigned char>(c) < 0x20)
                return fail("control character in a string");
            if (c != '\\') {
                s += c;
                continue;
            }
            const char e = peek();
            ++p_;
            switch (e) {
            case '"':
            case '\\':
            case '/':
                s += e;
                break;
            case 'b':
                s += '\b';
                break;
            case 'f':
                s += '\f';
                break;
            case 'n':
                s += '\n';
                break;
            case 'r':
                s += '\r';
                break;
            case 't':
                s += '\t';
                break;
            case 'u': {
                unsigned cp;
                if (!hex4(cp))
                    return false;
                if (cp >= 0xD800 && cp <= 0xDBFF) {
                    unsigned lo;
                    if (!literal("\\u") || !hex4(lo) || lo < 0xDC00 || lo > 0xDFFF)
                        return fail("unpaired surrogate in a \\u escape");
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                    return fail("unpaired surrogate in a \\u escape");
                }
                utf8(s, cp);
                break;
            }
            default:
                --p_;
                return fail("bad escape");
            }
        }
    }

    bool number(Json& v) {
        const std::size_t start = p_;
        bool integral = true;
        if (peek() == '-')
            ++p_;
        if (peek() == '0') {
            ++p_;
        } else if (peek() >= '1' && peek() <= '9') {
            while (peek() >= '0' && peek() <= '9')
                ++p_;
        } else {
            return fail("bad number");
        }
        if (peek() == '.') {
            integral = false;
            ++p_;
            if (!(peek() >= '0' && peek() <= '9'))
                return fail("bad number");
            while (peek() >= '0' && peek() <= '9')
                ++p_;
        }
        if (peek() == 'e' || peek() == 'E') {
            integral = false;
            ++p_;
            if (peek() == '+' || peek() == '-')
                ++p_;
            if (!(peek() >= '0' && peek() <= '9'))
                return fail("bad number");
            while (peek() >= '0' && peek() <= '9')
                ++p_;
        }
        const char* first = t_.data() + start;
        const char* last = t_.data() + p_;
        if (integral) {
            long long i = 0;
            const auto r = std::from_chars(first, last, i);
            if (r.ec == std::errc() && r.ptr == last) {
                v.type = Json::Int;
                v.i = i;
                return true;
            }
        }
        double d = 0.0;
        const auto r = std::from_chars(first, last, d);
        if (r.ec != std::errc() || r.ptr != last || !std::isfinite(d))
            return fail("number out of range");
        v.type = Json::Num;
        v.n = d;
        return true;
    }
};

void jsonQuote(std::string& out, const char* s, std::size_t n) {
    out += '"';
    for (std::size_t k = 0; k < n; ++k) {
        const unsigned char c = static_cast<unsigned char>(s[k]);
        switch (c) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (c < 0x20) {
                char buf[8];
                std::snprintf(buf, sizeof buf, "\\u%04x", c);
                out += buf;
            } else {
                out += static_cast<char>(c);
            }
        }
    }
    out += '"';
}

bool readWholeFile(const fs::path& p, std::string& text, std::string& err) {
    std::FILE* f = dataOpen(p, "rb");
    if (!f) {
        err = "cannot be read";
        return false;
    }
    text.clear();
    char buf[16384];
    std::size_t got;
    while ((got = std::fread(buf, 1, sizeof buf, f)) > 0) {
        text.append(buf, got);
        if (text.size() > kMaxFileBytes) {
            std::fclose(f);
            err = "larger than 16 MB";
            return false;
        }
    }
    std::fclose(f);
    return true;
}

// ---------------------------------------------------------------- mods

enum CallbackKind { kOnTick, kOnDrawUi, kOnSaveConfig, kOnUnload, kOnStateLoaded, kKindCount };
const char* const kKindNames[kKindCount] = {"on_tick", "on_draw_ui", "on_save_config", "on_unload", "on_state_loaded"};

struct Callback {
    int ref = LUA_NOREF;
    bool enabled = true;
};

struct Mod {
    std::string dirName;
    fs::path folder;
    bool manifestOk = false;
    std::string id, name, version, author, description, minGameVersion;
    int api = 0;
    std::vector<std::string> deps;
    std::vector<std::string> groups;                         // asset groups, groups/<name>/
    std::vector<std::pair<int, std::string>> replaceGroups;  // disc group, groups/<name>/
    struct TexReplace {
        int group = 0;
        int lang = 0;  // 1..5, the disc's language; 0: all five
        std::string name;
    };
    std::vector<TexReplace> replaceTex;  // "replace_tex_groups": a language texture group, groups/<name>/
    std::vector<ModSetting> settings;    // "settings"; their values live in mod_settings.txt (settingValue)
    std::string refusal;                 // mod.json, or the API version
    std::string unbuilt;                 // the first file of a listed asset group that is missing
    std::string blocked;                 // a dependency that is not loaded
    std::string loadError;
    // The player's text for refusal and blocked: a string key (options_ui_strings.h) and its {arg}.
    std::string refusalKey, refusalArg, blockedKey, blockedArg;
    bool enabled = false;
    std::unique_ptr<sol::state> lua;
    std::vector<Callback> callbacks[kKindCount];
    std::vector<std::string> errors;
    std::deque<std::string> log;
    std::map<fs::path, fs::file_time_type> files;
    std::future<std::map<fs::path, fs::file_time_type>> filesScan;  // snapshotFilesLater's walk, until taken
    long long budgetUsed = 0;
    int depth = 0;          // protected calls open on the state
    void* fiber = nullptr;  // the fiber the outermost one runs on
    bool inDrawUi = false;
    int loads = 0;

    const std::string& key() const { return manifestOk ? id : dirName; }
    bool usable() const { return manifestOk && unbuilt.empty(); }
};

struct Host {
    bool started = false;
    bool fromSettings = false;
    bool developer = false;
    fs::path dir;
    std::vector<std::unique_ptr<Mod>> mods;  // in the Mods page's load order (sortLoadOrder)
    std::vector<Mod*> order;                 // loaded, in load order
    unsigned tick = 0;
    std::uint32_t settingsSeen = 0;
    unsigned stateSeen = 0;  // StateStore::gen at the last on_state_loaded
    bool windowOpen = false;
    bool surfaceOverlay = false;                                       // debug/ui/surface_viz.h
    ModWorkbenchFn workbenchFrame = nullptr, workbenchDraw = nullptr;  // gamecore/boss/mod_workbench_backend.h
    bool workbenchOpen = false;
    bool ownContext = false;
    bool ownFrame = false;
    std::string selected;
    // Step 11: the asset mods in force at this start (a change to them restarts), the boot marker this start wrote,
    // and a restart asked for by the Mods page.
    std::string bootAssets;
    bool markerWritten = false;
    int unexplainedEnds = 0;  // of starts with mods before the title, in a row, up to this start
    bool restartRequested = false;
    // mod_settings.txt, read once per place: "mod setting" -> its saved text.
    std::map<std::string, std::string> savedSettings;
    fs::path settingsBase;
    bool settingsRead = false;
    // Developer mode's file check in flight: each enabled mod's key and the .lua files found in its folder.
    std::future<std::vector<std::pair<std::string, std::map<fs::path, fs::file_time_type>>>> fileScan;
    bool savePending = false;  // modsSetEnabled's mods_enabled, written at the next frame's start
    std::string loadNext;      // a mod the Mods window turns on that has not loaded in this start (modsUiDraw)
    int loadNextFrames = 0;
};

Host& host() {
    static Host h;
    return h;
}

bool developerMode() {
    const Host& h = host();
    if (!h.fromSettings)
        return h.developer;
    const char* v = setting("AOM_DEVELOPER_MODE");
    return v && std::strcmp(v, "1") == 0;
}

Mod* modOf(lua_State* L) {
    return *static_cast<Mod**>(lua_getextraspace(L));
}

Mod* findMod(const std::string& key) {
    for (auto& m : host().mods)
        if (m->key() == key)
            return m.get();
    return nullptr;
}

bool loaded(const Mod& m) {
    return m.lua != nullptr;
}

void addLog(Mod& m, const char* level, const char* text) {
    std::fprintf(stderr, "[mod %s] %s: %s\n", m.key().c_str(), level, text);
    std::fflush(stderr);
#if AOM_DEBUG_TOOLS
    // AOM_EXIT_ON_LOG (debug/frame_timing.h) watches SDL's log: a mod line holding its text goes there too.
    static const char* const s_exitOn = std::getenv("AOM_EXIT_ON_LOG");
    if (s_exitOn != nullptr && *s_exitOn != 0 && std::strstr(text, s_exitOn) != nullptr)
        SDL_Log("[mod %s] %s: %s", m.key().c_str(), level, text);
#endif
    m.log.push_back(std::string(level) + ": " + text);
    while (m.log.size() > kMaxLogLines)
        m.log.pop_front();
}

void recordError(Mod& m, const std::string& where, const std::string& err) {
    const std::string first = err.substr(0, err.find('\n'));
    std::fprintf(stderr, "[mod %s] error: %s: %s\n", m.key().c_str(), where.c_str(), first.c_str());
    std::fflush(stderr);
    if (m.errors.size() < kMaxErrors)
        m.errors.push_back(where + ": " + err);
    m.log.push_back("error: " + where + ": " + first);
    while (m.log.size() > kMaxLogLines)
        m.log.pop_front();
}

// ------------------------------------------------ Lua side: instruction limit, protected calls

void countHook(lua_State* L, lua_Debug*) {
    Mod* m = modOf(L);
    const int every = lua_gethookcount(L);
    m->budgetUsed += every;
    if (m->budgetUsed > kInstructionBudget) {
        // Every instruction from here on raises, so a pcall inside the loop cannot swallow the stop.
        if (every != 1)
            lua_sethook(L, countHook, LUA_MASKCOUNT, 1);
        luaL_error(L, "instruction limit reached (%d million instructions in one call)",
                   static_cast<int>(kInstructionBudget / 1000000));
    } else if (every != kHookEvery) {
        lua_sethook(L, countHook, LUA_MASKCOUNT, kHookEvery);
    }
}

int messageHandler(lua_State* L) {
    const char* msg = lua_tostring(L, 1);
    if (!msg) {
        if (luaL_callmeta(L, 1, "__tostring") && lua_type(L, -1) == LUA_TSTRING)
            return 1;
        msg = lua_pushfstring(L, "(error object is a %s value)", luaL_typename(L, 1));
    }
    luaL_traceback(L, L, msg, 1);
    return 1;
}

void* currentFiber() {
#ifdef _WIN32
    return GetCurrentFiber();
#else
    return ::kernel::platform::hostFiberCurrent();
#endif
}

// Calls the function under its nargs arguments on the stack top. The outermost call on a state gets a fresh
// instruction budget; one nested in it (a hook fired by a game.call) shares the budget.
bool protectedCall(Mod& m, int nargs, int nresults, std::string& err) {
    lua_State* L = m.lua->lua_state();
    const int base = lua_gettop(L) - nargs;
    lua_pushcfunction(L, messageHandler);
    lua_insert(L, base);
    if (m.depth == 0) {
        m.budgetUsed = 0;
        m.fiber = currentFiber();
        lua_sethook(L, countHook, LUA_MASKCOUNT, kHookEvery);
    }
    ++m.depth;
    const int rc = lua_pcall(L, nargs, nresults, base);
    --m.depth;
    if (rc != LUA_OK) {
        const char* s = lua_tostring(L, -1);
        err = s ? s : "(error without a message)";
        lua_pop(L, 1);
    }
    lua_remove(L, base);
    return rc == LUA_OK;
}

bool protectedCall(Mod& m, int nargs, std::string& err) {
    return protectedCall(m, nargs, 0, err);
}

void runCallbacks(Mod& m, CallbackKind kind) {
    for (std::size_t k = 0; k < m.callbacks[kind].size(); ++k) {
        if (!m.lua || !m.callbacks[kind][k].enabled)
            continue;
        lua_rawgeti(m.lua->lua_state(), LUA_REGISTRYINDEX, m.callbacks[kind][k].ref);
        std::string err;
        const bool isGame = kind == kOnTick || kind == kOnStateLoaded;
        g_modGameContext += isGame;
        const bool ok = protectedCall(m, 0, err);
        g_modGameContext -= isGame;
        if (!ok) {
            m.callbacks[kind][k].enabled = false;
            recordError(m, std::string(kKindNames[kind]) + " #" + std::to_string(k + 1) + " (now off)", err);
        }
    }
}

// ------------------------------------------------ Lua side: the API

int luaOnCallback(lua_State* L) {
    const int kind = static_cast<int>(lua_tointeger(L, lua_upvalueindex(1)));
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_settop(L, 1);
    const int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    modOf(L)->callbacks[kind].push_back(Callback{ref, true});
    return 0;
}

int luaLog(lua_State* L) {
    const char* level = lua_tostring(L, lua_upvalueindex(1));
    const int n = lua_gettop(L);
    luaL_Buffer b;
    luaL_buffinit(L, &b);
    for (int k = 1; k <= n; ++k) {
        if (k > 1)
            luaL_addchar(&b, ' ');
        luaL_tolstring(L, k, nullptr);
        luaL_addvalue(&b);
    }
    luaL_pushresult(&b);
    addLog(*modOf(L), level, lua_tostring(L, -1));
    return 0;
}

bool moduleName(const char* s) {
    bool partStart = true;
    for (; *s; ++s) {
        const char c = *s;
        if (c == '.') {
            if (partStart)
                return false;
            partStart = true;
        } else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') {
            partStart = false;
        } else {
            return false;
        }
    }
    return !partStart;
}

// Upvalue 1: the table of modules already loaded.
int luaRequire(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    if (std::strlen(name) > 128 || !moduleName(name))
        return luaL_error(L, "require: '%s' is not a module name (letters, digits and _ in parts joined by '.')", name);
    lua_getfield(L, lua_upvalueindex(1), name);
    if (!lua_isnil(L, -1))
        return 1;
    lua_pop(L, 1);
    bool ok = false;
    {
        std::string rel = name;
        std::replace(rel.begin(), rel.end(), '.', '/');
        rel += ".lua";
        const Mod* m = modOf(L);
        std::string text, err;
        if (!readWholeFile(m->folder / fs::path(rel), text, err)) {
            lua_pushfstring(L, "require: module '%s' not found in the mod (%s %s)", name, rel.c_str(), err.c_str());
        } else {
            const std::string chunk = "@" + m->key() + "/" + rel;
            ok = luaL_loadbufferx(L, text.data(), text.size(), chunk.c_str(), "t") == LUA_OK;
        }
    }
    if (!ok)
        return lua_error(L);
    lua_pushstring(L, name);
    lua_call(L, 1, 1);
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        lua_pushboolean(L, 1);
    }
    lua_pushvalue(L, -1);
    lua_setfield(L, lua_upvalueindex(1), name);
    return 1;
}

bool dataPath(const Mod& m, const char* rel, fs::path& out, std::string& err) {
    const std::string r = rel;
    if (r.empty() || r.size() > 200) {
        err = "the path must be 1 to 200 characters";
        return false;
    }
    std::size_t start = 0;
    for (;;) {
        const std::size_t slash = r.find('/', start);
        const std::string part = r.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        if (part.empty() || part == "." || part == "..") {
            err = "'" + r + "' is not a path inside data/ (parts of letters, digits, '_', '-' and '.')";
            return false;
        }
        for (const char c : part) {
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
                  c == '.')) {
                err = "'" + r + "' is not a path inside data/ (parts of letters, digits, '_', '-' and '.')";
                return false;
            }
        }
        if (slash == std::string::npos)
            break;
        start = slash + 1;
    }
    const fs::path dataDir = m.folder / "data";
    out = dataDir / fs::path(r);
    std::error_code e1, e2;
    const fs::path resolved = fs::weakly_canonical(out, e1);
    const fs::path base = fs::weakly_canonical(dataDir, e2);
    const fs::path inside = resolved.lexically_relative(base);
    if (e1 || e2 || inside.empty() || *inside.begin() == "..") {
        err = "'" + r + "' leads outside data/";
        return false;
    }
    return true;
}

void pushJson(lua_State* L, const Json& v) {
    lua_checkstack(L, 4);
    switch (v.type) {
    case Json::Null:
        lua_pushnil(L);
        break;
    case Json::Bool:
        lua_pushboolean(L, v.b);
        break;
    case Json::Int:
        lua_pushinteger(L, static_cast<lua_Integer>(v.i));
        break;
    case Json::Num:
        lua_pushnumber(L, v.n);
        break;
    case Json::Str:
        lua_pushlstring(L, v.s.data(), v.s.size());
        break;
    case Json::Arr:
        lua_createtable(L, static_cast<int>(v.a.size()), 0);
        for (std::size_t k = 0; k < v.a.size(); ++k) {
            if (v.a[k].type == Json::Null)
                continue;
            pushJson(L, v.a[k]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(k + 1));
        }
        break;
    case Json::Obj:
        lua_createtable(L, 0, static_cast<int>(v.o.size()));
        for (const auto& kv : v.o) {
            if (kv.second.type == Json::Null)
                continue;
            lua_pushlstring(L, kv.first.data(), kv.first.size());
            pushJson(L, kv.second);
            lua_rawset(L, -3);
        }
        break;
    }
}

// Raw access only, so no metamethod runs while C++ objects are live.
bool saveJson(lua_State* L, int idx, int depth, std::string& out, std::string& err) {
    idx = lua_absindex(L, idx);
    const std::string pad(static_cast<std::size_t>(depth + 1) * 2, ' ');
    const std::string padEnd(static_cast<std::size_t>(depth) * 2, ' ');
    switch (lua_type(L, idx)) {
    case LUA_TNIL:
        out += "null";
        return true;
    case LUA_TBOOLEAN:
        out += lua_toboolean(L, idx) ? "true" : "false";
        return true;
    case LUA_TNUMBER: {
        char buf[64];
        if (lua_isinteger(L, idx)) {
            const auto r = std::to_chars(buf, buf + sizeof buf, static_cast<long long>(lua_tointeger(L, idx)));
            out.append(buf, r.ptr);
            return true;
        }
        const double d = lua_tonumber(L, idx);
        if (!std::isfinite(d)) {
            err = "cannot save an infinite or NaN number";
            return false;
        }
        const auto r = std::to_chars(buf, buf + sizeof buf, d);
        out.append(buf, r.ptr);
        return true;
    }
    case LUA_TSTRING: {
        std::size_t n = 0;
        const char* s = lua_tolstring(L, idx, &n);
        jsonQuote(out, s, n);
        return true;
    }
    case LUA_TTABLE:
        break;
    default:
        err = std::string("cannot save a ") + luaL_typename(L, idx);
        return false;
    }
    if (depth >= kJsonMaxDepth) {
        err = "tables nested too deep (or a table holds itself)";
        return false;
    }
    if (!lua_checkstack(L, 6)) {
        err = "out of stack";
        return false;
    }
    std::vector<std::string> keys;
    lua_Integer count = 0, maxInt = 0;
    bool anyString = false, anyOther = false;
    lua_pushnil(L);
    while (lua_next(L, idx) != 0) {
        lua_pop(L, 1);
        ++count;
        if (lua_type(L, -1) == LUA_TSTRING) {
            anyString = true;
            std::size_t n = 0;
            const char* s = lua_tolstring(L, -1, &n);
            keys.emplace_back(s, n);
        } else if (lua_isinteger(L, -1) && lua_tointeger(L, -1) >= 1) {
            maxInt = std::max(maxInt, lua_tointeger(L, -1));
        } else {
            anyOther = true;
        }
    }
    if (anyOther || (anyString && keys.size() != static_cast<std::size_t>(count)) ||
        (!anyString && count > 0 && maxInt != count)) {
        err = "a table to save needs string keys only, or the keys 1..n only";
        return false;
    }
    if (count == 0) {
        out += "{}";
        return true;
    }
    if (!anyString) {
        out += "[\n";
        for (lua_Integer k = 1; k <= count; ++k) {
            out += pad;
            lua_rawgeti(L, idx, k);
            const bool ok = saveJson(L, -1, depth + 1, out, err);
            lua_pop(L, 1);
            if (!ok)
                return false;
            out += k < count ? ",\n" : "\n";
        }
        out += padEnd + "]";
        return true;
    }
    std::sort(keys.begin(), keys.end());
    out += "{\n";
    for (std::size_t k = 0; k < keys.size(); ++k) {
        out += pad;
        jsonQuote(out, keys[k].data(), keys[k].size());
        out += ": ";
        lua_pushlstring(L, keys[k].data(), keys[k].size());
        lua_rawget(L, idx);
        const bool ok = saveJson(L, -1, depth + 1, out, err);
        lua_pop(L, 1);
        if (!ok)
            return false;
        out += k + 1 < keys.size() ? ",\n" : "\n";
    }
    out += padEnd + "}";
    return true;
}

// json.load(path): the value, or nil and a message when the file does not exist. Anything else raises.
int luaJsonLoad(lua_State* L) {
    const char* rel = luaL_checkstring(L, 1);
    int result = 2;  // 0 value, 1 nil + message, 2 error message
    {
        const Mod* m = modOf(L);
        fs::path p;
        std::string err, text;
        std::error_code ec;
        if (!dataPath(*m, rel, p, err)) {
            lua_pushfstring(L, "json.load: %s", err.c_str());
        } else if (!fs::is_regular_file(p, ec)) {
            lua_pushnil(L);
            lua_pushfstring(L, "json.load: data/%s does not exist", rel);
            result = 1;
        } else if (!readWholeFile(p, text, err)) {
            lua_pushfstring(L, "json.load: data/%s %s", rel, err.c_str());
        } else {
            Json j;
            if (!JsonReader(text).parse(j, err)) {
                lua_pushfstring(L, "json.load: data/%s: %s", rel, err.c_str());
            } else {
                pushJson(L, j);
                result = 0;
            }
        }
    }
    if (result == 2)
        return lua_error(L);
    return result == 1 ? 2 : 1;
}

// json.save(path, value): writes the value as JSON, through a temporary file. Raises on failure.
int luaJsonSave(lua_State* L) {
    const char* rel = luaL_checkstring(L, 1);
    luaL_checkany(L, 2);
    bool ok = false;
    {
        const Mod* m = modOf(L);
        fs::path p;
        std::string err, text;
        if (!dataPath(*m, rel, p, err)) {
            lua_pushfstring(L, "json.save: %s", err.c_str());
        } else if (!saveJson(L, 2, 0, text, err)) {
            lua_pushfstring(L, "json.save: data/%s: %s", rel, err.c_str());
        } else {
            text += "\n";
            std::error_code ec;
            fs::create_directories(p.parent_path(), ec);
            fs::path tmp = p;
            tmp += ".tmp";
            std::FILE* f = dataOpen(tmp, "wb");
            const bool wrote = f && std::fwrite(text.data(), 1, text.size(), f) == text.size();
            if (f)
                std::fclose(f);
            if (wrote)
                fs::rename(tmp, p, ec);
            if (!wrote || ec) {
                fs::remove(tmp, ec);
                lua_pushfstring(L, "json.save: data/%s cannot be written", rel);
            } else {
                ok = true;
            }
        }
    }
    if (!ok)
        return lua_error(L);
    return 0;
}

// ---- the mods' saved state: the current game's, JSON text by mod id (modStateAll / modStateReplace)

constexpr std::size_t kStateMaxBytes = 64 * 1024;
struct StateStore {
    std::mutex mu;
    std::map<std::string, std::string> byMod;
    unsigned gen = 0;  // a load or New Game replaced them
};
StateStore& stateStore() {
    static StateStore s;
    return s;
}

// mod.save_state(value): the value, as JSON, becomes this mod's state in the current game; nil drops it.
int luaSaveState(lua_State* L) {
    luaL_checkany(L, 1);
    bool ok = false;
    {
        const std::string id = modOf(L)->key();
        std::string text, err;
        if (lua_isnil(L, 1)) {
            std::lock_guard<std::mutex> lock(stateStore().mu);
            stateStore().byMod.erase(id);
            ok = true;
        } else if (!saveJson(L, 1, 0, text, err)) {
            lua_pushfstring(L, "mod.save_state: %s", err.c_str());
        } else if (text.size() > kStateMaxBytes) {
            lua_pushfstring(L, "mod.save_state: %d bytes as JSON; the limit is %d", static_cast<int>(text.size()),
                            static_cast<int>(kStateMaxBytes));
        } else {
            std::lock_guard<std::mutex> lock(stateStore().mu);
            const auto it = stateStore().byMod.find(id);
            if (it == stateStore().byMod.end() || it->second != text)
                std::fprintf(stderr, "[mod-state] %s: state set (%d bytes), written with the next save\n", id.c_str(),
                             static_cast<int>(text.size()));
            stateStore().byMod[id] = std::move(text);
            ok = true;
        }
    }
    if (!ok)
        return lua_error(L);
    return 0;
}

// mod.enabled(id): true when mod `id` is enabled and its script loaded (not off, missing, blocked or failed).
int luaEnabled(lua_State* L) {
    const char* const id = luaL_checkstring(L, 1);
    bool on = false;
    {
        const Mod* const m = findMod(id);
        on = m != nullptr && m->enabled && loaded(*m);
    }
    lua_pushboolean(L, on ? 1 : 0);
    return 1;
}

// mod.load_state(): a fresh copy of this mod's state in the current game, or nil.
int luaLoadState(lua_State* L) {
    int result = 0;  // 0 nil, 1 value, 2 error
    {
        std::string text;
        {
            std::lock_guard<std::mutex> lock(stateStore().mu);
            const auto it = stateStore().byMod.find(modOf(L)->key());
            if (it != stateStore().byMod.end())
                text = it->second;
        }
        if (!text.empty()) {
            Json j;
            std::string err;
            if (!JsonReader(text).parse(j, err)) {
                lua_pushfstring(L, "mod.load_state: the saved state does not read: %s", err.c_str());
                result = 2;
            } else {
                pushJson(L, j);
                result = 1;
            }
        }
    }
    if (result == 2)
        return lua_error(L);
    if (result == 0)
        lua_pushnil(L);
    return 1;
}

int imguiOutside(lua_State* L, const char* fn) {
    return luaL_error(L, "imgui.%s works only inside on_draw_ui", fn);
}

#define AOM_IMGUI_GUARD(fn)                                                                                            \
    if (!modOf(L)->inDrawUi)                                                                                           \
        return imguiOutside(L, fn);

int luaImText(lua_State* L) {
    AOM_IMGUI_GUARD("text")
    ImGui::TextUnformatted(luaL_checkstring(L, 1));
    return 0;
}
int luaImButton(lua_State* L) {
    AOM_IMGUI_GUARD("button")
    lua_pushboolean(L, ImGui::Button(luaL_checkstring(L, 1)));
    return 1;
}
int luaImCheckbox(lua_State* L) {
    AOM_IMGUI_GUARD("checkbox")
    const char* label = luaL_checkstring(L, 1);
    bool v = lua_toboolean(L, 2) != 0;
    const bool changed = ImGui::Checkbox(label, &v);
    lua_pushboolean(L, changed);
    lua_pushboolean(L, v);
    return 2;
}
int luaImSliderFloat(lua_State* L) {
    AOM_IMGUI_GUARD("slider_float")
    const char* label = luaL_checkstring(L, 1);
    float v = static_cast<float>(luaL_checknumber(L, 2));
    const float lo = static_cast<float>(luaL_checknumber(L, 3));
    const float hi = static_cast<float>(luaL_checknumber(L, 4));
    const bool changed = ImGui::SliderFloat(label, &v, lo, hi);
    lua_pushboolean(L, changed);
    lua_pushnumber(L, v);
    return 2;
}
int luaImSliderInt(lua_State* L) {
    AOM_IMGUI_GUARD("slider_int")
    const char* label = luaL_checkstring(L, 1);
    auto toInt = [](lua_Integer x) { return static_cast<int>(std::clamp<lua_Integer>(x, INT32_MIN, INT32_MAX)); };
    int v = toInt(luaL_checkinteger(L, 2));
    const int lo = toInt(luaL_checkinteger(L, 3));
    const int hi = toInt(luaL_checkinteger(L, 4));
    const bool changed = ImGui::SliderInt(label, &v, lo, hi);
    lua_pushboolean(L, changed);
    lua_pushinteger(L, v);
    return 2;
}
int luaImSeparator(lua_State* L) {
    AOM_IMGUI_GUARD("separator")
    ImGui::Separator();
    return 0;
}
int luaImSameLine(lua_State* L) {
    AOM_IMGUI_GUARD("same_line")
    ImGui::SameLine();
    return 0;
}
#undef AOM_IMGUI_GUARD

// dev.show_surfaces(on) -> whether the overlay draws: it needs developer mode.
int luaDevShowSurfaces(lua_State* L) {
    luaL_checktype(L, 1, LUA_TBOOLEAN);
    host().surfaceOverlay = lua_toboolean(L, 1) != 0;
    lua_pushboolean(L, host().surfaceOverlay && developerMode());
    return 1;
}

double settingValue(const Mod& m, const ModSetting& s);

// settings.get(id): this mod's setting from mod.json "settings", as the Mods page holds it.
int luaSettingsGet(lua_State* L) {
    const char* id = luaL_checkstring(L, 1);
    const Mod* m = modOf(L);
    const ModSetting* s = nullptr;
    for (const ModSetting& d : m->settings)
        if (d.id == id)
            s = &d;
    if (!s)
        return luaL_error(L, "settings.get: '%s' is not in this mod's mod.json \"settings\"", id);
    const double v = settingValue(*m, *s);
    if (s->type == "toggle")
        lua_pushboolean(L, v >= 0.5);
    else if (s->type == "choice")
        lua_pushstring(L, s->choices[static_cast<std::size_t>(v)].c_str());
    else
        lua_pushnumber(L, v);
    return 1;
}

// load(chunk, name, mode, env) with the mode forced to text; select is captured before the mod runs.
const char* const kSandboxLoad = R"lua(
local base_load, select = load, select
return function(chunk, name, mode, ...)
    if select('#', ...) > 0 then
        return base_load(chunk, name, "t", (...))
    end
    return base_load(chunk, name, "t")
end
)lua";

// Runs as a protected call on a new state whose extra space already points at its Mod.
int setupState(lua_State* L) {
    lua_pushnil(L);
    lua_setglobal(L, "dofile");
    lua_pushnil(L);
    lua_setglobal(L, "loadfile");

    lua_getglobal(L, "os");
    const int os = lua_gettop(L);
    lua_createtable(L, 0, 3);
    for (const char* keep : {"clock", "time", "date"}) {
        lua_getfield(L, os, keep);
        lua_setfield(L, -2, keep);
    }
    lua_setglobal(L, "os");
    lua_settop(L, 0);

    if (luaL_loadbufferx(L, kSandboxLoad, std::strlen(kSandboxLoad), "=sandbox", "t") != LUA_OK)
        return lua_error(L);
    lua_call(L, 0, 1);
    lua_setglobal(L, "load");

    lua_pushstring(L, "info");
    lua_pushcclosure(L, luaLog, 1);
    lua_setglobal(L, "print");

    lua_newtable(L);
    lua_pushcclosure(L, luaRequire, 1);
    lua_setglobal(L, "require");

    lua_createtable(L, 0, kKindCount);
    for (int k = 0; k < kKindCount; ++k) {
        lua_pushinteger(L, k);
        lua_pushcclosure(L, luaOnCallback, 1);
        lua_setfield(L, -2, kKindNames[k]);
    }
    lua_pushstring(L, modOf(L)->key().c_str());
    lua_setfield(L, -2, "id");
    lua_pushcfunction(L, luaSaveState);
    lua_setfield(L, -2, "save_state");
    lua_pushcfunction(L, luaLoadState);
    lua_setfield(L, -2, "load_state");
    lua_pushcfunction(L, luaEnabled);
    lua_setfield(L, -2, "enabled");
    lua_setglobal(L, "mod");

    lua_createtable(L, 0, 3);
    for (const char* level : {"info", "warn", "error"}) {
        lua_pushstring(L, level);
        lua_pushcclosure(L, luaLog, 1);
        lua_setfield(L, -2, level);
    }
    lua_setglobal(L, "log");

    lua_createtable(L, 0, 2);
    lua_pushcfunction(L, luaJsonLoad);
    lua_setfield(L, -2, "load");
    lua_pushcfunction(L, luaJsonSave);
    lua_setfield(L, -2, "save");
    lua_setglobal(L, "json");

    static const luaL_Reg kImgui[] = {{"text", luaImText},
                                      {"button", luaImButton},
                                      {"checkbox", luaImCheckbox},
                                      {"slider_float", luaImSliderFloat},
                                      {"slider_int", luaImSliderInt},
                                      {"separator", luaImSeparator},
                                      {"same_line", luaImSameLine},
                                      {nullptr, nullptr}};
    luaL_newlib(L, kImgui);
    lua_setglobal(L, "imgui");

    lua_createtable(L, 0, 1);
    lua_pushcfunction(L, luaSettingsGet);
    lua_setfield(L, -2, "get");
    lua_setglobal(L, "settings");

    static const luaL_Reg kDev[] = {{"show_surfaces", luaDevShowSurfaces}, {nullptr, nullptr}};
    luaL_newlib(L, kDev);
    lua_setglobal(L, "dev");

    modDataOpen(L);
    modHooksOpen(L);
    modColossusOpen(L);
    modArenaOpen(L);
    modAmbientOpen(L);
    modWaterOpen(L);
    modPlayerOpen(L);
    modPhotoOpen(L);
    modInterfaceOpen(L);
    modCutsceneOpen(L);
    modWildlifeOpen(L);
    modBallOpen(L);
    return 0;
}

// ------------------------------------------------ host side: manifest, load, unload

// major.minor.patch with an optional -pre.release (semver.org 2.0.0, without +build).
struct SemVer {
    unsigned long long part[3] = {};
    std::vector<std::string> pre;
};

bool semverNumber(const std::string& s, unsigned long long& out) {
    if (s.empty() || s.size() > 18 || (s.size() > 1 && s[0] == '0'))
        return false;
    for (const char c : s)
        if (c < '0' || c > '9')
            return false;
    out = std::stoull(s);
    return true;
}

bool parseSemVer(const std::string& s, SemVer& v) {
    if (s.empty() || s.size() > 64)
        return false;
    const std::size_t dash = s.find('-');
    const std::string core = s.substr(0, dash);
    std::size_t start = 0;
    for (int k = 0; k < 3; ++k) {
        const std::size_t dot = core.find('.', start);
        if ((k < 2) == (dot == std::string::npos))
            return false;
        if (!semverNumber(core.substr(start, dot == std::string::npos ? std::string::npos : dot - start), v.part[k]))
            return false;
        start = dot + 1;
    }
    v.pre.clear();
    if (dash == std::string::npos)
        return true;
    const std::string pre = s.substr(dash + 1);
    start = 0;
    for (;;) {
        const std::size_t dot = pre.find('.', start);
        const std::string id = pre.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
        if (id.empty())
            return false;
        bool numeric = true;
        for (const char c : id) {
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-'))
                return false;
            numeric = numeric && c >= '0' && c <= '9';
        }
        unsigned long long unused;
        if (numeric && !semverNumber(id, unused))
            return false;
        v.pre.push_back(id);
        if (dot == std::string::npos)
            return true;
        start = dot + 1;
    }
}

int compareSemVer(const SemVer& a, const SemVer& b) {
    for (int k = 0; k < 3; ++k)
        if (a.part[k] != b.part[k])
            return a.part[k] < b.part[k] ? -1 : 1;
    if (a.pre.empty() || b.pre.empty())
        return a.pre.empty() == b.pre.empty() ? 0 : (a.pre.empty() ? 1 : -1);
    for (std::size_t k = 0; k < a.pre.size() && k < b.pre.size(); ++k) {
        const std::string &x = a.pre[k], &y = b.pre[k];
        unsigned long long nx, ny;
        const bool xn = semverNumber(x, nx), yn = semverNumber(y, ny);
        if (xn && yn && nx != ny)
            return nx < ny ? -1 : 1;
        if (xn != yn)
            return xn ? -1 : 1;
        if (!xn && x != y)
            return x < y ? -1 : 1;
    }
    return a.pre.size() == b.pre.size() ? 0 : (a.pre.size() < b.pre.size() ? -1 : 1);
}

bool validId(const std::string& s) {
    if (s.empty() || s.size() > 64)
        return false;
    for (const char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
            return false;
    return true;
}

using FileStamps = std::map<fs::path, fs::file_time_type>;

// Touches no mod state, so developer mode's periodic check runs it on a worker thread.
FileStamps scanFiles(const fs::path& folder) {
    FileStamps files;
    std::error_code ec;
    if (fs::is_regular_file(folder / "mod.json", ec))
        files[folder / "mod.json"] = fs::last_write_time(folder / "mod.json", ec);
    fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec), end;
    for (; !ec && it != end && files.size() < 512; it.increment(ec)) {
        std::error_code e;
        if (it.depth() == 0 && it->is_directory(e) && it->path().filename() == "data") {
            it.disable_recursion_pending();
            continue;
        }
        if (it->is_regular_file(e) && it->path().extension() == ".lua")
            files[it->path()] = it->last_write_time(e);
    }
    return files;
}

void snapshotFiles(Mod& m) {
    if (m.filesScan.valid())
        m.filesScan.get();
    m.files = scanFiles(m.folder);
}

// The same walk on a worker: a mod's generated groups/ can hold hundreds of folders, a frame's worth on the main thread.
void snapshotFilesLater(Mod& m) {
    if (!m.filesScan.valid())
        m.filesScan = std::async(std::launch::async, scanFiles, m.folder);
}

// Takes the stamps snapshotFilesLater's walk found once it has finished, or waits for it with `wait`; false while it
// runs.
bool takeSnapshot(Mod& m, bool wait) {
    if (m.filesScan.valid() && (wait || m.filesScan.wait_for(std::chrono::seconds(0)) == std::future_status::ready))
        m.files = m.filesScan.get();
    return !m.filesScan.valid();
}

// Each still-enabled mod whose .lua files differ from those it last loaded or scanned takes the new scan and reloads.
void reloadChangedMods(std::vector<std::pair<std::string, FileStamps>>& scans) {
    std::vector<std::string> changed;
    for (auto& [key, files] : scans) {
        Mod* m = findMod(key);
        if (m == nullptr || !m->enabled || !takeSnapshot(*m, false) || m->files == files)
            continue;
        m->files = std::move(files);
        changed.push_back(key);
    }
    for (const std::string& key : changed) {
        if (Mod* m = findMod(key)) {
            addLog(*m, "info", "a file changed: reloading");
            modsReload(key);
        }
    }
}

bool settingNumber(const Json* j, double& out) {
    if (!j)
        return true;
    if (j->type == Json::Int)
        out = static_cast<double>(j->i);
    else if (j->type == Json::Num)
        out = j->n;
    else
        return false;
    return std::isfinite(out);
}

// One entry of mod.json "settings".
bool parseSetting(const Json& o, ModSetting& s, std::string& why) {
    if (o.type != Json::Obj) {
        why = "each setting must be an object";
        return false;
    }
    const Json *def = nullptr, *lo = nullptr, *hi = nullptr, *step = nullptr, *choices = nullptr;
    for (const auto& kv : o.o) {
        const std::string& k = kv.first;
        const Json& v = kv.second;
        if (k == "id") {
            if (v.type != Json::Str || !validId(v.s)) {
                why = "'id' must be 1 to 64 of a-z, 0-9 and _";
                return false;
            }
            s.id = v.s;
        } else if (k == "type") {
            if (v.type != Json::Str || (v.s != "toggle" && v.s != "slider" && v.s != "choice")) {
                why = "'type' must be \"toggle\", \"slider\" or \"choice\"";
                return false;
            }
            s.type = v.s;
        } else if (k == "label") {
            if (v.type != Json::Str || v.s.empty() || v.s.size() > 64) {
                why = "'label' must be a string of 1 to 64 bytes";
                return false;
            }
            s.label = v.s;
        } else if (k == "default") {
            def = &v;
        } else if (k == "min") {
            lo = &v;
        } else if (k == "max") {
            hi = &v;
        } else if (k == "step") {
            step = &v;
        } else if (k == "choices") {
            choices = &v;
        } else {
            why = "unknown key '" + k + "'";
            return false;
        }
    }
    if (s.id.empty() || s.type.empty() || s.label.empty()) {
        why = "each setting needs \"id\", \"type\" and \"label\"";
        return false;
    }
    if (s.type == "toggle") {
        if (lo || hi || step || choices || (def && def->type != Json::Bool)) {
            why = s.id + ": a toggle takes only a \"default\" of true or false";
            return false;
        }
        s.min = 0.0;
        s.max = 1.0;
        s.step = 1.0;
        s.def = def && def->b ? 1.0 : 0.0;
    } else if (s.type == "slider") {
        if (choices || !lo || !hi || !settingNumber(lo, s.min) || !settingNumber(hi, s.max) || !(s.min < s.max)) {
            why = s.id + ": a slider needs a number \"min\" below a number \"max\"";
            return false;
        }
        s.step = (s.max - s.min) / 20.0;
        if (step && (!settingNumber(step, s.step) || !(s.step > 0.0) || s.step > s.max - s.min)) {
            why = s.id + ": a slider's \"step\" must be a number above 0 and at most max - min";
            return false;
        }
        s.def = s.min;
        if (def && (!settingNumber(def, s.def) || s.def < s.min || s.def > s.max)) {
            why = s.id + ": a slider's \"default\" must be a number from min to max";
            return false;
        }
    } else {
        if (lo || hi || step || !choices || choices->type != Json::Arr || choices->a.size() < 2 ||
            choices->a.size() > kMaxSettingChoices) {
            why = s.id + ": a choice needs \"choices\", a list of 2 to " + std::to_string(kMaxSettingChoices) +
                  " strings";
            return false;
        }
        for (const Json& c : choices->a) {
            if (c.type != Json::Str || c.s.empty() || c.s.size() > 64 || c.s.front() == ' ' || c.s.back() == ' ' ||
                std::find(s.choices.begin(), s.choices.end(), c.s) != s.choices.end()) {
                why = s.id + ": \"choices\" must be different strings of 1 to 64 bytes";
                return false;
            }
            s.choices.push_back(c.s);
        }
        s.min = 0.0;
        s.max = static_cast<double>(s.choices.size() - 1);
        s.step = 1.0;
        s.def = 0.0;
        if (def) {
            const auto it =
                def->type == Json::Str ? std::find(s.choices.begin(), s.choices.end(), def->s) : s.choices.end();
            if (it == s.choices.end()) {
                why = s.id + ": a choice's \"default\" must be one of its choices";
                return false;
            }
            s.def = static_cast<double>(it - s.choices.begin());
        }
    }
    s.value = s.def;
    return true;
}

void parseManifestFields(Mod& m) {
    m.manifestOk = false;
    m.settings.clear();
    m.id.clear();
    m.name.clear();
    m.version.clear();
    m.author.clear();
    m.api = 0;
    m.deps.clear();
    m.groups.clear();
    m.replaceGroups.clear();
    m.replaceTex.clear();
    m.description.clear();
    m.minGameVersion.clear();
    m.refusal.clear();
    std::string text, err;
    std::error_code ec;
    const fs::path p = m.folder / "mod.json";
    if (!fs::is_regular_file(p, ec)) {
        m.refusal = "it has no mod.json";
        m.refusalKey = "mods_why_no_json";
        return;
    }
    if (!readWholeFile(p, text, err)) {
        m.refusal = "mod.json " + err;
        m.refusalKey = "mods_why_unreadable";
        return;
    }
    Json j;
    if (!JsonReader(text).parse(j, err)) {
        m.refusal = "mod.json: " + err;
        return;
    }
    if (j.type != Json::Obj) {
        m.refusal = "mod.json: not an object";
        return;
    }
    auto str = [&](const Json& v, const char* key, std::string& out, std::size_t lo, std::size_t hi) {
        if (v.type != Json::Str || v.s.size() < lo || v.s.size() > hi) {
            m.refusal = "mod.json: '" + std::string(key) + "' must be a string of " + std::to_string(lo) + " to " +
                        std::to_string(hi) + " bytes";
            return false;
        }
        out = v.s;
        return true;
    };
    bool have[5] = {};
    for (const auto& kv : j.o) {
        const std::string& k = kv.first;
        const Json& v = kv.second;
        if (k == "id") {
            if (!str(v, "id", m.id, 1, 64))
                return;
            have[0] = true;
        } else if (k == "name") {
            if (!str(v, "name", m.name, 1, 128))
                return;
            have[1] = true;
        } else if (k == "version") {
            if (!str(v, "version", m.version, 1, 64))
                return;
            have[2] = true;
        } else if (k == "author") {
            if (!str(v, "author", m.author, 0, 128))
                return;
            have[3] = true;
        } else if (k == "api") {
            if (v.type != Json::Int || v.i < 1 || v.i > 1000000) {
                m.refusal = "mod.json: 'api' must be a whole number from 1";
                return;
            }
            m.api = static_cast<int>(v.i);
            have[4] = true;
        } else if (k == "dependencies") {
            if (v.type != Json::Arr) {
                m.refusal = "mod.json: 'dependencies' must be a list of mod ids";
                return;
            }
            for (const Json& d : v.a) {
                if (d.type != Json::Str || !validId(d.s) ||
                    std::find(m.deps.begin(), m.deps.end(), d.s) != m.deps.end()) {
                    m.refusal = "mod.json: 'dependencies' must be a list of different mod ids";
                    return;
                }
                m.deps.push_back(d.s);
            }
        } else if (k == "groups") {
            if (v.type != Json::Arr || v.a.size() > kMaxModGroups) {
                m.refusal = "mod.json: 'groups' must be a list of at most " + std::to_string(kMaxModGroups) +
                            " asset group names";
                return;
            }
            for (const Json& g : v.a) {
                if (g.type != Json::Str || !validId(g.s) ||
                    std::find(m.groups.begin(), m.groups.end(), g.s) != m.groups.end()) {
                    m.refusal = "mod.json: 'groups' must be different names of a-z, 0-9 and _";
                    return;
                }
                m.groups.push_back(g.s);
            }
        } else if (k == "replace_groups") {
            const std::string bad = "mod.json: 'replace_groups' must map at most " +
                                    std::to_string(kMaxReplacedGroups) +
                                    " disc group numbers (\"102\") to different asset group names";
            if (v.type != Json::Obj || v.o.size() > kMaxReplacedGroups) {
                m.refusal = bad;
                return;
            }
            for (const auto& gv : v.o) {
                const std::string& num = gv.first;
                int g = -1;
                const bool numOk =
                    !num.empty() && num.size() <= 5 && (num == "0" || num[0] != '0') &&
                    std::from_chars(num.data(), num.data() + num.size(), g).ptr == num.data() + num.size() && g >= 0 &&
                    g <= 0x7FFF;
                if (!numOk || gv.second.type != Json::Str || !validId(gv.second.s)) {
                    m.refusal = bad;
                    return;
                }
                for (const auto& r : m.replaceGroups)
                    if (r.second == gv.second.s) {
                        m.refusal = bad;
                        return;
                    }
                m.replaceGroups.emplace_back(g, gv.second.s);
            }
        } else if (k == "replace_tex_groups") {
            const std::string bad = "mod.json: 'replace_tex_groups' must map at most " +
                                    std::to_string(kMaxReplacedGroups) +
                                    " language texture groups (\"114\", or \"114.2\" for one language, 1 to 5) to "
                                    "different asset group names";
            if (v.type != Json::Obj || v.o.size() > kMaxReplacedGroups) {
                m.refusal = bad;
                return;
            }
            for (const auto& gv : v.o) {
                const std::string& key = gv.first;
                const std::size_t dot = key.find('.');
                const std::string num = key.substr(0, dot);
                int g = -1, lang = 0;
                bool ok = !num.empty() && num.size() <= 5 && (num == "0" || num[0] != '0') &&
                          std::from_chars(num.data(), num.data() + num.size(), g).ptr == num.data() + num.size() &&
                          g >= 0 && g <= 0x7FFF;
                if (ok && dot != std::string::npos) {
                    const std::string l = key.substr(dot + 1);
                    ok = l.size() == 1 && l[0] >= '1' && l[0] <= '5';
                    lang = ok ? l[0] - '0' : 0;
                }
                if (!ok || gv.second.type != Json::Str || !validId(gv.second.s)) {
                    m.refusal = bad;
                    return;
                }
                for (const Mod::TexReplace& r : m.replaceTex)
                    if (r.name == gv.second.s || (r.group == g && (r.lang == 0 || lang == 0 || r.lang == lang))) {
                        m.refusal = bad;
                        return;
                    }
                m.replaceTex.push_back({g, lang, gv.second.s});
            }
        } else if (k == "settings") {
            if (v.type != Json::Arr || v.a.size() > kMaxModSettings) {
                m.refusal =
                    "mod.json: 'settings' must be a list of at most " + std::to_string(kMaxModSettings) + " settings";
                return;
            }
            for (const Json& sj : v.a) {
                ModSetting s;
                std::string why;
                if (!parseSetting(sj, s, why)) {
                    m.refusal = "mod.json: 'settings': " + why;
                    return;
                }
                for (const ModSetting& d : m.settings)
                    if (d.id == s.id) {
                        m.refusal = "mod.json: 'settings': two settings are called '" + s.id + "'";
                        return;
                    }
                m.settings.push_back(std::move(s));
            }
        } else if (k == "description") {
            if (!str(v, "description", m.description, 0, 1024))
                return;
        } else if (k == "min_game_version") {
            SemVer unused;
            if (v.type != Json::Str || !parseSemVer(v.s, unused)) {
                m.refusal = "mod.json: 'min_game_version' must be a version like \"0.1.0\" or \"0.2.0-beta.1\"";
                return;
            }
            m.minGameVersion = v.s;
        } else {
            m.refusal = "mod.json: unknown key '" + k + "'";
            return;
        }
    }
    static const char* const kRequired[5] = {"id", "name", "version", "author", "api"};
    for (int k = 0; k < 5; ++k) {
        if (!have[k]) {
            m.refusal = std::string("mod.json: '") + kRequired[k] + "' is missing";
            return;
        }
    }
    if (!validId(m.id)) {
        m.refusal = "mod.json: 'id' must be 1 to 64 of a-z, 0-9 and _";
        return;
    }
    if (m.id != m.dirName) {
        m.refusal = "mod.json: id '" + m.id + "' differs from the mod's folder name '" + m.dirName + "'";
        m.refusalKey = "mods_why_id_differs";
        return;
    }
    if (std::find(m.deps.begin(), m.deps.end(), m.id) != m.deps.end()) {
        m.refusal = "mod.json: a mod cannot depend on itself";
        return;
    }
    if (m.api > kModApiVersion) {
        m.refusal = m.name + " needs mod API " + std::to_string(m.api) + ", and this game provides " +
                    std::to_string(kModApiVersion);
        m.refusalKey = "mods_why_api";
        m.refusalArg = std::to_string(m.api);
        return;
    }
    if (!m.minGameVersion.empty()) {
        SemVer need, have;
        parseSemVer(m.minGameVersion, need);
        if (!parseSemVer(modsGameVersion(), have)) {
            m.refusal = m.name + " needs game version " + m.minGameVersion + ", and this game's version (" +
                        modsGameVersion() + ") cannot be compared";
            m.refusalKey = "mods_why_game";
            m.refusalArg = m.minGameVersion;
            return;
        }
        if (compareSemVer(have, need) < 0) {
            m.refusal =
                m.name + " needs game version " + m.minGameVersion + " or later, and this game is " + modsGameVersion();
            m.refusalKey = "mods_why_game";
            m.refusalArg = m.minGameVersion;
            return;
        }
    }
    m.manifestOk = true;
}

// An asset group's files are made on the player's side from their own copy of the game, so a mod can be installed without
// them. A group made only in part is found by its first entry: tools write every def of a group together.
std::string missingGroupFile(const Mod& m) {
    std::vector<std::string> names = m.groups;
    for (const auto& r : m.replaceGroups)
        names.push_back(r.second);
    for (const Mod::TexReplace& r : m.replaceTex)
        names.push_back(r.name);
    std::error_code ec;
    for (const std::string& name : names) {
        const fs::path dir = m.folder / "groups" / fs::u8path(name);
        if (!fs::is_regular_file(dir / "group.json", ec))
            return "groups/" + name + "/group.json";
        if (fs::is_directory(dir / "defs", ec))
            continue;
        std::string text, err;
        Json j;
        if (!readWholeFile(dir / "group.json", text, err) || !JsonReader(text).parse(j, err) || j.type != Json::Obj)
            continue;  // packAssetGroup says what is wrong with it
        const auto entries = std::find_if(j.o.begin(), j.o.end(), [](const auto& kv) { return kv.first == "entries"; });
        if (entries == j.o.end() || entries->second.a.empty())
            continue;
        for (const auto& [key, def] : entries->second.a[0].o)
            if (key == "def" && def.type == Json::Str && !fs::is_regular_file(dir / fs::u8path(def.s), ec))
                return "groups/" + name + "/" + def.s;
    }
    return {};
}

std::string unbuiltReason(const Mod& m) {
    return "it has to be built first: it has no " + m.unbuilt;
}

// Any mod.json mistake without a key of its own reads to the player as one its author must fix.
void parseManifest(Mod& m) {
    m.refusalKey.clear();
    m.refusalArg.clear();
    parseManifestFields(m);
    if (!m.manifestOk && m.refusalKey.empty())
        m.refusalKey = "mods_why_mistake";
    m.unbuilt = m.manifestOk ? missingGroupFile(m) : std::string();
}

void dropState(Mod& m) {
    if (m.lua) {
        modInterfaceForget(m.lua->lua_state());
        modArenaForget(m.lua->lua_state());
        modAmbientForget(m.lua->lua_state());
        modWaterForget(m.lua->lua_state());
        modPlayerForget(m.lua->lua_state());
        modPhotoForget(m.lua->lua_state());
        modCutsceneForget(m.lua->lua_state());
        modWildlifeForget(m.lua->lua_state());
        modBallForget(m.lua->lua_state());
        modColossusForget(m.lua->lua_state());
        modHooksForget(m.lua->lua_state());
    }
    m.lua.reset();
    for (auto& list : m.callbacks)
        list.clear();
    auto& order = host().order;
    order.erase(std::remove(order.begin(), order.end(), &m), order.end());
}

void unloadMod(Mod& m) {
    if (!loaded(m))
        return;
    runCallbacks(m, kOnSaveConfig);
    runCallbacks(m, kOnUnload);
    dropState(m);
}

bool loadMod(Mod& m) {
    m.loadError.clear();
    m.blocked.clear();
    m.lua = std::make_unique<sol::state>();
    lua_State* L = m.lua->lua_state();
    *static_cast<Mod**>(lua_getextraspace(L)) = &m;
    m.lua->open_libraries(sol::lib::base, sol::lib::coroutine, sol::lib::string, sol::lib::table, sol::lib::math,
                          sol::lib::utf8, sol::lib::os);
    lua_settop(L, 0);
    host().order.push_back(&m);
    std::string err;
    lua_pushcfunction(L, setupState);
    if (!protectedCall(m, 0, err)) {
        m.loadError = "setting up its Lua state failed: " + err;
        recordError(m, "load", err);
        dropState(m);
        return false;
    }
    ++m.loads;
    const fs::path mainLua = m.folder / "main.lua";
    std::error_code ec;
    if (!fs::is_regular_file(mainLua, ec))
        return true;
    std::string text;
    if (!readWholeFile(mainLua, text, err)) {
        m.loadError = "main.lua " + err;
        recordError(m, "load", m.loadError);
        dropState(m);
        return false;
    }
    const std::string chunk = "@" + m.key() + "/main.lua";
    if (luaL_loadbufferx(L, text.data(), text.size(), chunk.c_str(), "t") != LUA_OK) {
        const char* s = lua_tostring(L, -1);
        m.loadError = s ? s : "main.lua does not load";
        lua_pop(L, 1);
    } else if (!protectedCall(m, 0, err)) {
        m.loadError = err;
    }
    if (!m.loadError.empty()) {
        recordError(m, "main.lua", m.loadError);
        dropState(m);
        return false;
    }
    return true;
}

// Loads every enabled mod whose dependencies are loaded, until no more can; the rest are blocked by name.
void loadEnabled() {
    Host& h = host();
    for (bool progress = true; progress;) {
        progress = false;
        for (auto& mp : h.mods) {
            Mod& m = *mp;
            if (!m.enabled || !m.usable() || loaded(m) || !m.loadError.empty())
                continue;
            bool ready = true;
            for (const std::string& d : m.deps) {
                const Mod* dep = findMod(d);
                ready = ready && dep && loaded(*dep);
            }
            if (!ready)
                continue;
            loadMod(m);
            progress = true;
        }
    }
    for (auto& mp : h.mods) {
        Mod& m = *mp;
        m.blocked.clear();
        m.blockedKey.clear();
        m.blockedArg.clear();
        if (!m.enabled || !m.usable() || loaded(m) || !m.loadError.empty())
            continue;
        for (const std::string& d : m.deps) {
            const Mod* dep = findMod(d);
            if (dep && loaded(*dep))
                continue;
            m.blocked = "needs '" + d + "', which " +
                        (!dep            ? std::string("is not installed")
                         : !dep->enabled ? std::string("is not enabled")
                                         : std::string("did not load"));
            m.blockedKey = !dep ? "mods_why_dep_missing" : !dep->enabled ? "mods_why_dep_off" : "mods_why_dep_failed";
            m.blockedArg = dep && !dep->name.empty() ? dep->name : d;
            std::fprintf(stderr, "[mods] %s not loaded: %s\n", m.key().c_str(), m.blocked.c_str());
            break;
        }
    }
}

// Unloads m and, first, every loaded mod that depends on it, newest first.
void unloadWithDependents(Mod& m) {
    Host& h = host();
    for (auto it = h.order.rbegin(); it != h.order.rend(); ++it) {
        Mod& other = **it;
        if (&other != &m && std::find(other.deps.begin(), other.deps.end(), m.key()) != other.deps.end()) {
            unloadWithDependents(other);
            unloadWithDependents(m);
            return;
        }
    }
    unloadMod(m);
}

void saveEnabledSetting() {
    Host& h = host();
    if (!h.fromSettings)
        return;
    std::string ids;
    for (const auto& m : h.mods) {
        if (!m->enabled)
            continue;
        if (!ids.empty())
            ids += ",";
        ids += m->key();
    }
    SettingsBackend::get().save("mods_enabled", ids);
    h.settingsSeen = settingsGeneration();
}

void savePendingEnabledSetting() {
    Host& h = host();
    if (!h.savePending)
        return;
    h.savePending = false;
    saveEnabledSetting();
}

// ------------------------------------------------ step 11: the host files beside mods/

// mod_state.txt: the Mods page's load order, whether the first-use notice was shown, and the mods a start that did not
// reach the title turned off. Not the settings file, which holds only mods_enabled.
struct PageState {
    std::vector<std::string> order, turnedOff;
    bool noticeSeen = false, recoveryNotice = false;
};

fs::path stateFile(const fs::path& base) {
    return base / "mod_state.txt";
}
fs::path bootMarker(const fs::path& base) {
    return base / "mod_boot_marker.txt";
}
// Where the host files go: beside the mods folder in use, else beside the data location's.
fs::path baseDir() {
    const Host& h = host();
    return h.dir.empty() ? dataRoot() : h.dir.parent_path();
}

std::vector<std::string> textLines(const std::string& text) {
    std::vector<std::string> out;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t nl = text.find('\n', at);
        std::string line = text.substr(at, nl == std::string::npos ? std::string::npos : nl - at);
        at = nl == std::string::npos ? text.size() : nl + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        if (!line.empty() && line[0] != '#')
            out.push_back(line);
    }
    return out;
}

PageState readPageState(const fs::path& base) {
    PageState s;
    std::string text, err;
    if (!readWholeFile(stateFile(base), text, err))
        return s;
    for (const std::string& line : textLines(text)) {
        const std::size_t sp = line.find(' ');
        const std::string k = line.substr(0, sp), v = sp == std::string::npos ? std::string() : line.substr(sp + 1);
        if (k == "order" && validId(v) && std::find(s.order.begin(), s.order.end(), v) == s.order.end())
            s.order.push_back(v);
        else if (k == "turned_off" && validId(v))
            s.turnedOff.push_back(v);
        else if (k == "notice_seen")
            s.noticeSeen = true;
        else if (k == "recovery_notice")
            s.recoveryNotice = true;
    }
    return s;
}

bool writeTextFile(const fs::path& p, const std::string& text) {
    fs::path tmp = p;
    tmp += ".tmp";
    std::FILE* f = dataOpen(tmp, "wb");
    if (!f)
        return false;
    const bool wrote = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    const bool closed = std::fclose(f) == 0;
    std::error_code ec;
    if (wrote && closed)
        fs::rename(tmp, p, ec);
    if (!wrote || !closed || ec) {
        fs::remove(tmp, ec);
        std::fprintf(stderr, "[mods] cannot write %s\n", dataPathToUtf8(p).c_str());
        return false;
    }
    return true;
}

// mod_boot_marker.txt: an id per line. The count is a comment line, which an older game skips.
struct BootMarker {
    std::vector<std::string> ids;
    int unexplainedEnds = 0;
};
constexpr char kUnexplainedEnds[] = "# unexplained_ends ";

BootMarker readBootMarker(const fs::path& p) {
    BootMarker m;
    std::string text, err;
    if (!readWholeFile(p, text, err))
        return m;
    m.ids = textLines(text);
    if (const std::size_t at = text.find(kUnexplainedEnds); at != std::string::npos)
        m.unexplainedEnds = std::atoi(text.c_str() + at + sizeof kUnexplainedEnds - 1);
    return m;
}

bool writeBootMarker(const fs::path& p, const BootMarker& m) {
    std::string text;
    if (m.unexplainedEnds > 0)
        text = kUnexplainedEnds + std::to_string(m.unexplainedEnds) + "\n";
    for (const std::string& id : m.ids)
        text += id + "\n";
    return writeTextFile(p, text);
}

bool writePageState(const fs::path& base, const PageState& s) {
    std::string out = "# Mods page state, written by the game: the load order, the first-use notice, and the mods\n"
                      "# turned off because the last start with them did not reach the title.\n";
    for (const std::string& id : s.order)
        out += "order " + id + "\n";
    if (s.noticeSeen)
        out += "notice_seen\n";
    for (const std::string& id : s.turnedOff)
        out += "turned_off " + id + "\n";
    if (s.recoveryNotice)
        out += "recovery_notice\n";
    return writeTextFile(stateFile(base), out);
}

// mod_settings.txt: a line per setting changed on the Mods page, "<mod> <setting> <value>"; a toggle is on or off, a
// choice its text (so a mod may reorder its choices), a slider its number.
fs::path settingsFile(const fs::path& base) {
    return base / "mod_settings.txt";
}

std::map<std::string, std::string>& savedSettings() {
    Host& h = host();
    const fs::path base = baseDir();
    if (!h.settingsRead || h.settingsBase != base) {
        h.settingsRead = true;
        h.settingsBase = base;
        h.savedSettings.clear();
        std::string text, err;
        if (readWholeFile(settingsFile(base), text, err)) {
            for (const std::string& line : textLines(text)) {
                const std::size_t a = line.find(' ');
                const std::size_t b = a == std::string::npos ? a : line.find(' ', a + 1);
                if (b != std::string::npos)
                    h.savedSettings[line.substr(0, b)] = line.substr(b + 1);
            }
        }
    }
    return h.savedSettings;
}

double settingValue(const Mod& m, const ModSetting& s) {
    const auto& saved = savedSettings();
    const auto it = saved.find(m.key() + " " + s.id);
    if (it == saved.end())
        return s.def;
    const std::string& t = it->second;
    if (s.type == "toggle")
        return t == "on" ? 1.0 : t == "off" ? 0.0 : s.def;
    if (s.type == "choice") {
        const auto c = std::find(s.choices.begin(), s.choices.end(), t);
        return c == s.choices.end() ? s.def : static_cast<double>(c - s.choices.begin());
    }
    char* end = nullptr;
    const double v = std::strtod(t.c_str(), &end);
    if (end == t.c_str() || !std::isfinite(v))
        return s.def;
    return std::clamp(v, s.min, s.max);
}

// The page's load order on mods already in folder-name order: the saved order first, any other mod after it, then
// each mod moved after the last of its dependencies, so a dependency always loads first.
void sortLoadOrder(std::vector<std::unique_ptr<Mod>>& mods, const std::vector<std::string>& order) {
    auto rank = [&](const Mod& m) {
        const auto it = std::find(order.begin(), order.end(), m.key());
        return static_cast<std::size_t>(it - order.begin());
    };
    std::stable_sort(mods.begin(), mods.end(), [&](const auto& a, const auto& b) { return rank(*a) < rank(*b); });
    for (std::size_t pass = 0; pass < mods.size() * mods.size() + 1; ++pass) {
        bool moved = false;
        for (std::size_t i = 0; i < mods.size() && !moved; ++i) {
            std::size_t last = i;
            for (const std::string& d : mods[i]->deps)
                for (std::size_t j = i + 1; j < mods.size(); ++j)
                    if (mods[j]->key() == d)
                        last = std::max(last, j);
            if (last == i)
                continue;
            auto m = std::move(mods[i]);
            mods.erase(mods.begin() + static_cast<std::ptrdiff_t>(i));
            mods.insert(mods.begin() + static_cast<std::ptrdiff_t>(last), std::move(m));
            moved = true;
        }
        if (!moved)
            break;
    }
}

bool hasAssets(const Mod& m) {
    std::error_code ec;
    return !m.groups.empty() || !m.replaceGroups.empty() || !m.replaceTex.empty() ||
           fs::is_directory(m.folder / "textures", ec);
}

// The enabled mods whose assets apply at startup, in load order: a change to it needs a restart.
std::string assetSignature() {
    std::string s;
    for (const auto& m : host().mods)
        if (m->enabled && m->usable() && hasAssets(*m))
            s += m->key() + ";";
    return s;
}

void saveLoadOrder() {
    const fs::path base = baseDir();
    PageState st = readPageState(base);
    st.order.clear();
    for (const auto& m : host().mods)
        st.order.push_back(m->key());
    writePageState(base, st);
}

void scanAndLoad(const std::vector<std::string>& enabledIds) {
    Host& h = host();
    std::error_code ec;
    std::vector<fs::path> dirs;
    for (fs::directory_iterator it(h.dir, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_directory(ec))
            dirs.push_back(it->path());
    std::sort(dirs.begin(), dirs.end());
    for (const fs::path& d : dirs) {
        auto m = std::make_unique<Mod>();
        m->folder = d;
        m->dirName = dataPathToUtf8(d.filename());
        parseManifest(*m);
        m->enabled = std::find(enabledIds.begin(), enabledIds.end(), m->key()) != enabledIds.end();
        if (m->enabled)
            snapshotFiles(*m);
        h.mods.push_back(std::move(m));
    }
    sortLoadOrder(h.mods, readPageState(h.dir.parent_path()).order);
    h.bootAssets = assetSignature();
    int enabled = 0;
    for (const auto& m : h.mods) {
        if (!m->enabled)
            continue;
        ++enabled;
        if (!m->manifestOk)
            std::fprintf(stderr, "[mods] %s refused: %s\n", m->key().c_str(), m->refusal.c_str());
        else if (!m->unbuilt.empty())
            std::fprintf(stderr, "[mods] %s not loaded: %s\n", m->key().c_str(), unbuiltReason(*m).c_str());
    }
    if (enabled == 0)
        return;
    std::fprintf(stderr, "[mods] %zu found in %s, %d enabled\n", h.mods.size(), dataPathToUtf8(h.dir).c_str(), enabled);
    loadEnabled();
    std::fprintf(stderr, "[mods] %zu loaded\n", h.order.size());
    std::fflush(stderr);
}

std::string stateOf(const Mod& m, std::string* reason, std::string* key = nullptr, std::string* arg = nullptr) {
    std::string r, s, k, a;
    if (!m.manifestOk) {
        s = "refused";
        r = m.refusal;
        k = m.refusalKey;
        a = m.refusalArg;
    } else if (!m.unbuilt.empty()) {
        s = "refused";
        r = unbuiltReason(m);
        k = "mods_why_build";
    } else if (!m.enabled) {
        s = "disabled";
    } else if (loaded(m)) {
        s = "running";
    } else if (!m.loadError.empty()) {
        s = "errored";
        r = m.loadError.substr(0, m.loadError.find('\n'));
        k = "mods_why_load_error";
    } else if (!m.blocked.empty()) {
        s = "refused";
        r = m.blocked;
        k = m.blockedKey;
        a = m.blockedArg;
    } else {
        s = "disabled";
    }
    if (reason)
        *reason = r;
    if (key)
        *key = k;
    if (arg)
        *arg = a;
    return s;
}

// What each mod's assets did at startup (modsAssets, modsSetTextureReport); kept across modsStart.
struct AssetReport {
    std::vector<std::string> lines, conflicts, problems;
};
enum AssetLine { kAssetDone, kAssetConflict, kAssetProblem };
std::mutex& assetReportMutex() {
    static std::mutex m;
    return m;
}
std::map<std::string, AssetReport>& assetReports() {
    static std::map<std::string, AssetReport> r;
    return r;
}
void reportLine(const std::string& mod, const std::string& line, AssetLine kind) {
    std::fprintf(stderr, "[mod-assets] %s%s: %s\n", mod.c_str(),
                 kind == kAssetConflict  ? " conflict"
                 : kind == kAssetProblem ? " problem"
                                         : "",
                 line.c_str());
    std::lock_guard<std::mutex> lock(assetReportMutex());
    AssetReport& r = assetReports()[mod];
    (kind == kAssetConflict ? r.conflicts : kind == kAssetProblem ? r.problems : r.lines).push_back(line);
}

// ------------------------------------------------ the Mods window

void drawModWindows() {
    Host& h = host();
    std::string toEnable, toDisable, toReload;
    ImGui::SetNextWindowSize(ImVec2(760, 520), ImGuiCond_FirstUseEver);
    bool open = true;
    if (ImGui::Begin("Mods", &open)) {
        ImGui::TextWrapped("Mods run inside the game with its own access to it. They can change it, break it or "
                           "stop it, and nothing here makes them safe.");
        ImGui::TextDisabled("Game version %s, mod API %d. Location: %s", modsGameVersion().c_str(), kModApiVersion,
                            dataPathToUtf8(h.dir).c_str());
        if (const Mod* m = h.loadNext.empty() ? nullptr : findMod(h.loadNext))
            ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.35f, 1.0f), "Turning on %s...",
                               m->manifestOk ? m->name.c_str() : m->dirName.c_str());
        ImGui::Checkbox("Show colossus surfaces", &h.surfaceOverlay);
        if (h.workbenchDraw != nullptr) {
            ImGui::SameLine();
            ImGui::Checkbox("Colossus workbench", &h.workbenchOpen);
        }
        ImGui::Separator();
        const bool tabs = ImGui::BeginTabBar("mods_tabs");
        if (tabs && ImGui::BeginTabItem("Mods")) {
            if (h.mods.empty())
                ImGui::TextUnformatted("No mods found.");
            if (ImGui::BeginChild("list", ImVec2(280, 0), ImGuiChildFlags_Borders)) {
                for (const auto& mp : h.mods) {
                    const Mod& m = *mp;
                    ImGui::PushID(m.key().c_str());
                    bool en = m.enabled;
                    if (ImGui::Checkbox("##enabled", &en))
                        (en ? toEnable : toDisable) = m.key();
                    ImGui::SameLine();
                    std::string label = (m.manifestOk ? m.name : m.dirName) + "  [" + stateOf(m, nullptr) + "]";
                    {
                        std::lock_guard<std::mutex> lock(assetReportMutex());
                        const auto r = assetReports().find(m.key());
                        if (r != assetReports().end() && !r->second.conflicts.empty())
                            label += "  [" + std::to_string(r->second.conflicts.size()) + " conflict" +
                                     (r->second.conflicts.size() == 1 ? "]" : "s]");
                    }
                    if (ImGui::Selectable(label.c_str(), h.selected == m.key()))
                        h.selected = m.key();
                    ImGui::PopID();
                }
            }
            ImGui::EndChild();
            ImGui::SameLine();
            if (ImGui::BeginChild("detail", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
                if (Mod* m = findMod(h.selected)) {
                    std::string reason;
                    const std::string state = stateOf(*m, &reason);
                    ImGui::Text("%s", m->manifestOk ? m->name.c_str() : m->dirName.c_str());
                    if (m->manifestOk) {
                        ImGui::TextDisabled("id %s, version %s, by %s, API %d", m->id.c_str(), m->version.c_str(),
                                            m->author.c_str(), m->api);
                        if (!m->deps.empty()) {
                            std::string deps;
                            for (const std::string& d : m->deps)
                                deps += (deps.empty() ? "" : ", ") + d;
                            ImGui::TextDisabled("needs %s", deps.c_str());
                        }
                        if (!m->minGameVersion.empty())
                            ImGui::TextDisabled("needs game version %s or later", m->minGameVersion.c_str());
                        if (!m->description.empty())
                            ImGui::TextWrapped("%s", m->description.c_str());
                    }
                    const ImVec4 colour = state == "running"    ? ImVec4(0.5f, 0.9f, 0.5f, 1.0f)
                                          : state == "disabled" ? ImVec4(0.7f, 0.7f, 0.7f, 1.0f)
                                                                : ImVec4(1.0f, 0.5f, 0.4f, 1.0f);
                    ImGui::TextColored(colour, "%s", state.c_str());
                    if (!reason.empty()) {
                        ImGui::SameLine();
                        ImGui::TextWrapped("%s", reason.c_str());
                    }
                    if (ImGui::Button(m->enabled ? "Disable" : "Enable"))
                        (m->enabled ? toDisable : toEnable) = m->key();
                    if (m->enabled) {
                        ImGui::SameLine();
                        if (ImGui::Button("Reload"))
                            toReload = m->key();
                    }
                    modInterfaceDrawInput(m->key());
                    AssetReport assets;
                    {
                        std::lock_guard<std::mutex> lock(assetReportMutex());
                        const auto r = assetReports().find(m->key());
                        if (r != assetReports().end())
                            assets = r->second;
                    }
                    if (!assets.lines.empty() || !assets.conflicts.empty() || !assets.problems.empty()) {
                        const std::string head = assets.conflicts.empty()
                                                     ? std::string("Assets###assets")
                                                     : "Assets (" + std::to_string(assets.conflicts.size()) +
                                                           " conflict" + (assets.conflicts.size() == 1 ? ")" : "s)") +
                                                           "###assets";
                        if (ImGui::CollapsingHeader(head.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
                            ImGui::TextDisabled("Applied when the game started; a change applies at the next start.");
                            for (const std::string& line : assets.lines)
                                ImGui::TextUnformatted(line.c_str());
                            for (const std::string& line : assets.problems)
                                ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "%s", line.c_str());
                            for (const std::string& line : assets.conflicts)
                                ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.35f, 1.0f), "%s", line.c_str());
                        }
                    }
                    if (ImGui::CollapsingHeader(("Errors (" + std::to_string(m->errors.size()) + ")###errors").c_str(),
                                                ImGuiTreeNodeFlags_DefaultOpen)) {
                        if (!m->errors.empty() && ImGui::SmallButton("Clear"))
                            m->errors.clear();
                        for (const std::string& e : m->errors)
                            ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.45f, 1.0f), "%s", e.c_str());
                    }
                    if (ImGui::CollapsingHeader("Log", ImGuiTreeNodeFlags_DefaultOpen)) {
                        if (ImGui::BeginChild("log", ImVec2(0, 0), ImGuiChildFlags_Borders,
                                              ImGuiWindowFlags_HorizontalScrollbar)) {
                            for (const std::string& line : m->log)
                                ImGui::TextUnformatted(line.c_str());
                            if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
                                ImGui::SetScrollHereY(1.0f);
                        }
                        ImGui::EndChild();
                    }
                } else {
                    ImGui::TextDisabled("Select a mod.");
                }
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (tabs) {
            modDataDrawExplorerTabs();
            modHooksDrawTab();
            ImGui::EndTabBar();
        }
    }
    ImGui::End();

    for (Mod* m : std::vector<Mod*>(h.order)) {
        if (!loaded(*m) || m->callbacks[kOnDrawUi].empty())
            continue;
        ImGui::SetNextWindowSize(ImVec2(360, 240), ImGuiCond_FirstUseEver);
        const std::string title = m->name + "###mod_ui_" + m->key();
        ImGui::Begin(title.c_str());
        ImGui::PushID(m->key().c_str());
        m->inDrawUi = true;
        runCallbacks(*m, kOnDrawUi);
        m->inDrawUi = false;
        ImGui::PopID();
        ImGui::End();
    }

    if (h.workbenchOpen && h.workbenchDraw != nullptr)
        h.workbenchDraw();

    h.windowOpen = open;
    if (!h.loadNext.empty())
        return;
    if (const Mod* m = toEnable.empty() ? nullptr : findMod(toEnable); m != nullptr && m->loads == 0) {
        h.loadNext = toEnable;
        h.loadNextFrames = 0;
        return;
    }
    if (!toEnable.empty())
        modsSetEnabled(toEnable, true);
    if (!toDisable.empty())
        modsSetEnabled(toDisable, false);
    if (!toReload.empty())
        modsReload(toReload);
}

}  // namespace

int g_modGameContext = 0;

bool modCallProtected(lua_State* L, int nargs, int nresults, std::string& err) {
    return protectedCall(*modOf(L), nargs, nresults, err);
}

void modReportError(lua_State* L, const std::string& where, const std::string& err) {
    recordError(*modOf(L), where, err);
}

void modWriteLog(lua_State* L, const char* level, const std::string& text) {
    addLog(*modOf(L), level, text.c_str());
}

const std::string& modKeyOf(lua_State* L) {
    return modOf(L)->key();
}

std::filesystem::path modFolderOf(lua_State* L) {
    return modOf(L)->folder;
}

std::filesystem::path modFolderOfKey(const std::string& key) {
    Mod* const m = findMod(key);
    return m != nullptr && m->enabled ? m->folder : std::filesystem::path();
}

lua_State* modStateOf(const std::string& key) {
    Mod* const m = findMod(key);
    return m != nullptr && m->enabled && m->lua ? m->lua->lua_state() : nullptr;
}

bool modStateBusyElsewhere(lua_State* L) {
    const Mod& m = *modOf(L);
    return m.depth > 0 && m.fiber != currentFiber();
}

// The build's v* tag without the "v": a development build after v0.1.0 counts as 0.1.0.
std::string modsGameVersion() {
    const char* tag = AOM_VERSION_TAG;
    return tag[0] == 'v' ? tag + 1 : tag;
}

void modsStart(const std::filesystem::path& modsDir, const std::vector<std::string>& enabledIds, bool developer) {
    Host& h = host();
    modsShutdown();
    h.mods.clear();
    h.dir = modsDir;
    modInterfaceSetBindingsFile(modsDir.parent_path() / "mod_input.txt");
    h.developer = developer;
    h.tick = 0;
    std::error_code ec;
    h.started = fs::is_directory(modsDir, ec);
    if (h.started)
        scanAndLoad(enabledIds);
}

static std::vector<std::string> enabledIdsSetting() {
    std::vector<std::string> ids;
    if (const char* v = setting("AOM_MODS_ENABLED")) {
        std::string s = v;
        std::size_t start = 0;
        while (start <= s.size()) {
            const std::size_t comma = s.find(',', start);
            std::string id =
                SettingsBackend::trim(s.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
            if (!id.empty())
                ids.push_back(id);
            if (comma == std::string::npos)
                break;
            start = comma + 1;
        }
    }
    return ids;
}

// The marker, before any mod does anything: from here on an end before the title can be a mod's doing. A run with no
// settings file (a gate, a headless check) neither writes the marker nor reads it.
static void markModStart() {
    const std::vector<std::string> ids = enabledIdsSetting();
    if (!ids.empty() && !SettingsBackend::get().path.empty())
        writeBootMarker(bootMarker(dataRoot()), {ids, host().unexplainedEnds});
}

static const Json* jsonField(const Json& o, const char* key) {
    for (const auto& kv : o.o)
        if (kv.first == key)
            return &kv.second;
    return nullptr;
}

static bool hexBytes(const std::string& s, std::vector<std::uint8_t>& out) {
    if (s.size() % 2)
        return false;
    out.clear();
    for (std::size_t i = 0; i < s.size(); i += 2) {
        unsigned v = 0;
        if (std::from_chars(s.data() + i, s.data() + i + 2, v, 16).ptr != s.data() + i + 2)
            return false;
        out.push_back(static_cast<std::uint8_t>(v));
    }
    return true;
}

// A path inside the group folder: relative, '/'-separated, no "..", no drive.
static bool groupPath(const std::string& rel) {
    if (rel.empty() || rel.size() > 260 || rel.front() == '/' || rel.find('\\') != std::string::npos ||
        rel.find(':') != std::string::npos)
        return false;
    std::size_t start = 0;
    while (start <= rel.size()) {
        const std::size_t slash = rel.find('/', start);
        const std::string part = rel.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        if (part.empty() || part == "." || part == "..")
            return false;
        if (slash == std::string::npos)
            break;
        start = slash + 1;
    }
    return true;
}

// groups/<name>/group.json (tools/extract_mod_assets.py writes it) and the files it names, packed.
static bool packAssetGroup(const fs::path& dir, ModAssetGroup& g) {
    std::string text, err;
    if (!readWholeFile(dir / "group.json", text, err)) {
        g.error = "group.json " + err;
        return false;
    }
    Json j;
    if (!JsonReader(text).parse(j, err)) {
        g.error = "group.json: " + err;
        return false;
    }
    const Json* fmt = j.type == Json::Obj ? jsonField(j, "format") : nullptr;
    const Json* list = j.type == Json::Obj ? jsonField(j, "entries") : nullptr;
    if (fmt == nullptr || fmt->type != Json::Int || fmt->i != 1 || list == nullptr || list->type != Json::Arr ||
        list->a.empty()) {
        g.error = "group.json: needs \"format\": 1 and a non-empty \"entries\" list";
        return false;
    }
    auto readBytes = [&](const std::string& rel, std::vector<std::uint8_t>& out) {
        std::string data, why;
        if (!groupPath(rel)) {
            g.error = "group.json: '" + rel + "' is not a path inside the group's folder";
            return false;
        }
        if (!readWholeFile(dir / fs::u8path(rel), data, why)) {
            g.error = rel + " " + why;
            return false;
        }
        out.assign(data.begin(), data.end());
        return true;
    };
    auto nameBytes = [&](const Json& o, const char* key, const char* rawKey, std::vector<std::uint8_t>& out) {
        if (const Json* raw = jsonField(o, rawKey))
            return raw->type == Json::Str && hexBytes(raw->s, out);
        const Json* s = jsonField(o, key);
        if (s == nullptr || s->type != Json::Str)
            return false;
        out.assign(s->s.begin(), s->s.end());
        out.push_back(0);
        return true;
    };
    std::vector<::kernel::modgroups::Entry> ents;
    for (const Json& e : list->a) {
        ::kernel::modgroups::Entry ent;
        const Json* type = e.type == Json::Obj ? jsonField(e, "type") : nullptr;
        const Json* hash = e.type == Json::Obj ? jsonField(e, "hash") : nullptr;
        const Json* def = e.type == Json::Obj ? jsonField(e, "def") : nullptr;
        unsigned long long hv = 0;
        if (type == nullptr || type->type != Json::Int || type->i < 0 || type->i > 0xFFFFFFFFll || hash == nullptr ||
            hash->type != Json::Str || hash->s.size() < 3 || hash->s.compare(0, 2, "0x") != 0 ||
            std::from_chars(hash->s.data() + 2, hash->s.data() + hash->s.size(), hv, 16).ptr !=
                hash->s.data() + hash->s.size() ||
            def == nullptr || def->type != Json::Str || !nameBytes(e, "name", "name_raw", ent.name)) {
            g.error =
                "group.json: entry " + std::to_string(ents.size()) + " needs type, name, hash (\"0x...\") and def";
            return false;
        }
        ent.type = static_cast<std::uint32_t>(type->i);
        ent.hash = static_cast<std::uint32_t>(hv);
        if (!readBytes(def->s, ent.xff))
            return false;
        if (const Json* pl = jsonField(e, "payload")) {
            const Json* files = pl->type == Json::Obj ? jsonField(*pl, "files") : nullptr;
            if (files == nullptr || files->type != Json::Arr || !nameBytes(*pl, "name", "name_raw", ent.payloadName)) {
                g.error = "group.json: entry " + std::to_string(ents.size()) + "'s payload needs a name and files";
                return false;
            }
            ent.payload = true;
            for (const Json& f : files->a) {
                ::kernel::modgroups::Sub sub;
                const Json* path = f.type == Json::Obj ? jsonField(f, "path") : nullptr;
                const Json* elem = f.type == Json::Obj ? jsonField(f, "elem") : nullptr;
                const Json* field = f.type == Json::Obj ? jsonField(f, "field") : nullptr;
                if (path == nullptr || path->type != Json::Str || elem == nullptr || elem->type != Json::Int ||
                    field == nullptr || field->type != Json::Int || !nameBytes(f, "path", "path_raw", sub.path)) {
                    g.error = "group.json: entry " + std::to_string(ents.size()) + ": a file needs path, elem, field";
                    return false;
                }
                sub.elem = static_cast<std::uint32_t>(elem->i);
                sub.field = static_cast<std::uint32_t>(field->i);
                if (!readBytes("files/" + path->s, sub.data))
                    return false;
                ent.subs.push_back(std::move(sub));
            }
        }
        ents.push_back(std::move(ent));
    }
    // "motion_options" (tools/import_gltf.py): {game object: {motion: {loop, rate, blend_in, blend_out, look}}}
    if (const Json* mo = jsonField(j, "motion_options")) {
        if (mo->type != Json::Obj) {
            g.error = "group.json: \"motion_options\" is an object";
            return false;
        }
        for (const auto& objKv : mo->o) {
            if (objKv.second.type != Json::Obj) {
                g.error = "group.json: motion_options." + objKv.first + " is an object";
                return false;
            }
            for (const auto& motKv : objKv.second.o) {
                ModMotionDefaults d;
                const Json& o = motKv.second;
                auto number = [&](const char* key, bool& has, float& v) {
                    const Json* f = o.type == Json::Obj ? jsonField(o, key) : nullptr;
                    if (f == nullptr)
                        return true;
                    if (f->type != Json::Int && f->type != Json::Num)
                        return false;
                    has = true;
                    v = static_cast<float>(f->type == Json::Int ? static_cast<double>(f->i) : f->n);
                    return true;
                };
                const Json* loop = o.type == Json::Obj ? jsonField(o, "loop") : nullptr;
                const Json* look = o.type == Json::Obj ? jsonField(o, "look") : nullptr;
                if (o.type != Json::Obj || (loop != nullptr && loop->type != Json::Bool) ||
                    (look != nullptr && look->type != Json::Bool) || !number("rate", d.hasRate, d.rate) ||
                    !number("blend_in", d.hasBlendIn, d.blendIn) || !number("blend_out", d.hasBlendOut, d.blendOut)) {
                    g.error = "group.json: motion_options." + objKv.first + "." + motKv.first +
                              ": loop and look are true or false, rate and blends are numbers";
                    return false;
                }
                if (loop != nullptr) {
                    d.hasLoop = true;
                    d.loop = loop->b;
                }
                if (look != nullptr) {
                    d.hasLook = true;
                    d.look = look->b;
                }
                modMotionDefaultsSet(objKv.first, motKv.first, d);
            }
        }
    }
    // "chains" (tools/import_gltf.py): {game object: [{from, to, nodes, pull, gravity, damping, stiffness, wind,
    // colliders: [{from, to, radius}]}]}
    if (const Json* ch = jsonField(j, "chains")) {
        const char* const bad = "group.json: chains is {object: [{from, to, nodes, pull, gravity, damping, stiffness, "
                                "wind, colliders: [{from, to, radius}]}]} with numbers";
        if (ch->type != Json::Obj) {
            g.error = bad;
            return false;
        }
        auto number = [](const Json& o, const char* key, double& v) {
            const Json* f = jsonField(o, key);
            if (f == nullptr)
                return true;
            if (f->type != Json::Int && f->type != Json::Num)
                return false;
            v = f->type == Json::Int ? static_cast<double>(f->i) : f->n;
            return true;
        };
        for (const auto& objKv : ch->o) {
            if (objKv.second.type != Json::Arr) {
                g.error = bad;
                return false;
            }
            std::vector<ModChainSpec> specs;
            for (const Json& o : objKv.second.a) {
                ModChainSpec sp;
                double from = -1, to = -1, nodes = 0;
                const char* const keys[5] = {"pull", "gravity", "damping", "stiffness", "wind"};
                bool ok =
                    o.type == Json::Obj && number(o, "from", from) && number(o, "to", to) && number(o, "nodes", nodes);
                for (int k = 0; k < 5 && ok; ++k) {
                    double v = std::numeric_limits<double>::quiet_NaN();
                    ok = number(o, keys[k], v);
                    sp.v[k] = static_cast<float>(v);
                }
                const Json* cols = ok ? jsonField(o, "colliders") : nullptr;
                if (cols != nullptr && cols->type != Json::Arr)
                    ok = false;
                for (std::size_t k = 0; ok && cols != nullptr && k < cols->a.size(); ++k) {
                    double cf = -1, ct = -1, cr = 0;
                    ok = cols->a[k].type == Json::Obj && number(cols->a[k], "from", cf) &&
                         number(cols->a[k], "to", ct) && number(cols->a[k], "radius", cr);
                    sp.colliders.push_back({static_cast<int>(cf), static_cast<int>(ct), static_cast<float>(cr)});
                }
                if (!ok) {
                    g.error = bad;
                    return false;
                }
                sp.from = static_cast<int>(from);
                sp.to = static_cast<int>(to);
                sp.nodes = static_cast<int>(nodes);
                specs.push_back(sp);
            }
            modGroupChainsSet(objKv.first, specs);
        }
    }
    // "weak_textures" (tools/import_gltf.py): {game object: {point: [texture, ...]}}, points 1..12, up to 4 names
    if (const Json* wt = jsonField(j, "weak_textures")) {
        const char* const bad = "group.json: weak_textures is {object: {point 1..12: [up to 4 texture names]}}";
        if (wt->type != Json::Obj) {
            g.error = bad;
            return false;
        }
        for (const auto& objKv : wt->o) {
            if (objKv.second.type != Json::Obj) {
                g.error = bad;
                return false;
            }
            std::vector<std::vector<std::string>> points;
            for (const auto& ptKv : objKv.second.o) {
                const std::string& key = ptKv.first;
                const int pt = key.size() == 1 || key.size() == 2 ? std::atoi(key.c_str()) : 0;
                if (pt < 1 || pt > 12 || std::to_string(pt) != key || ptKv.second.type != Json::Arr ||
                    ptKv.second.a.size() > 4) {
                    g.error = bad;
                    return false;
                }
                std::vector<std::string> names;
                for (const Json& n : ptKv.second.a) {
                    if (n.type != Json::Str || n.s.empty() || n.s.size() > 63) {
                        g.error = bad;
                        return false;
                    }
                    names.push_back(n.s);
                }
                if (points.size() < static_cast<std::size_t>(pt))
                    points.resize(static_cast<std::size_t>(pt));
                points[static_cast<std::size_t>(pt) - 1] = names;
            }
            modGroupWeakTexturesSet(objKv.first, points);
        }
    }
    // "imported" (tools/import_gltf.py): the group's colossus model is an import
    const Json* const imported = jsonField(j, "imported");
    if (imported != nullptr && imported->type != Json::Bool) {
        g.error = "group.json: \"imported\" is true or false";
        return false;
    }
    modGroupImportedSet(g.mod, g.name, imported != nullptr && imported->b);
    g.entries = ents.size();
    g.blob = ::kernel::modgroups::encodeGroup(ents);
    return true;
}

// The mods whose assets apply: the enabled ones with a mod.json the game accepts whose dependencies apply, in the
// order loadEnabled loads them (the Mods page's load order, a mod once its dependencies are in).
static std::vector<std::unique_ptr<Mod>> assetLoadOrder() {
    std::vector<std::unique_ptr<Mod>> all, order;
    std::vector<std::string> ids = enabledIdsSetting();
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    std::error_code ec;
    for (const std::string& id : ids) {
        auto m = std::make_unique<Mod>();
        m->dirName = id;
        m->folder = dataRoot() / "mods" / fs::u8path(id);
        if (!fs::is_directory(m->folder, ec))
            continue;
        parseManifest(*m);
        if (m->usable())
            all.push_back(std::move(m));
    }
    sortLoadOrder(all, readPageState(dataRoot()).order);
    for (bool progress = true; progress;) {
        progress = false;
        for (auto& m : all) {
            if (!m)
                continue;
            bool ready = true;
            for (const std::string& d : m->deps)
                ready = ready && std::any_of(order.begin(), order.end(), [&](const auto& o) { return o->id == d; });
            if (ready) {
                order.push_back(std::move(m));
                progress = true;
            }
        }
    }
    return order;
}

ModAssets modsAssets() {
    markModStart();
    ModAssets out;
    {
        std::lock_guard<std::mutex> lock(assetReportMutex());
        assetReports().clear();
    }
    modMotionDefaultsClear();
    modGroupChainsClear();
    modGroupWeakTexturesClear();
    modGroupImportedClear();
    auto pack = [](const Mod& m, const std::string& name, ModAssetGroup& g) {
        g.mod = m.id;
        g.name = name;
        g.source = "mods/" + m.id + "/groups/" + name;
        if (!packAssetGroup(m.folder / "groups" / fs::u8path(name), g))
            g.blob.clear();
        std::fprintf(stderr, "[mod-groups] %s/%s: %s\n", m.id.c_str(), name.c_str(),
                     g.error.empty() ? ("packed " + std::to_string(g.entries) + " entries, " +
                                        std::to_string(g.blob.size()) + " bytes")
                                           .c_str()
                                     : g.error.c_str());
        return g.error.empty();
    };
    std::map<int, std::size_t> byGroup;    // disc group -> its entry in out.replacements
    std::vector<ModAssetGroup> texPacked;  // every packed "replace_tex_groups" entry, in load order
    std::vector<int> texPackedGroup;
    std::map<std::pair<int, int>, std::size_t> texByLang;  // (tex group, language) -> its entry in texPacked
    std::error_code ec;
    for (const auto& mp : assetLoadOrder()) {
        const Mod& m = *mp;
        for (const std::string& name : m.groups) {
            ModAssetGroup g;
            if (pack(m, name, g))
                reportLine(m.id, "Adds group " + name + " (" + std::to_string(g.entries) + " entries)", kAssetDone);
            else
                reportLine(m.id, "Group " + name + " not added: " + g.error, kAssetProblem);
            out.groups.push_back(std::move(g));
        }
        for (const auto& [group, name] : m.replaceGroups) {
            ModAssetGroup g;
            const std::string what = "group " + std::to_string(group);
            if (!pack(m, name, g)) {
                reportLine(m.id, "Does not replace " + what + ": " + g.error, kAssetProblem);
                continue;
            }
            reportLine(m.id,
                       "Replaces " + what + " with groups/" + name + " (" + std::to_string(g.entries) + " entries)",
                       kAssetDone);
            const auto it = byGroup.find(group);
            if (it == byGroup.end()) {
                byGroup[group] = out.replacements.size();
                out.replacements.push_back(std::move(g));
                out.replacedGroups.push_back(group);
                continue;
            }
            ModAssetGroup& old = out.replacements[it->second];
            std::fprintf(stderr, "[mod-groups] %s: %s/%s replaces %s/%s, later in the load order\n", what.c_str(),
                         m.id.c_str(), name.c_str(), old.mod.c_str(), old.name.c_str());
            reportLine(m.id,
                       what + ": also replaced by " + old.mod + "; this mod loads later and its replacement is used",
                       kAssetConflict);
            reportLine(old.mod,
                       what + ": also replaced by " + m.id + ", which loads later; " + m.id + "'s replacement is used",
                       kAssetConflict);
            old = std::move(g);
        }
        for (const Mod::TexReplace& r : m.replaceTex) {
            ModAssetGroup g;
            const std::string what = "language texture group " + std::to_string(r.group) +
                                     (r.lang ? " (language " + std::to_string(r.lang) + ")" : " (all languages)");
            if (!pack(m, r.name, g)) {
                reportLine(m.id, "Does not replace " + what + ": " + g.error, kAssetProblem);
                continue;
            }
            reportLine(m.id,
                       "Replaces " + what + " with groups/" + r.name + " (" + std::to_string(g.entries) + " entries)",
                       kAssetDone);
            const std::size_t idx = texPacked.size();
            std::map<std::size_t, std::string> lost;  // the earlier pack -> the languages this one takes from it
            for (int l = 1; l <= 5; ++l) {
                if (r.lang && l != r.lang)
                    continue;
                const auto it = texByLang.find({r.group, l});
                if (it != texByLang.end())
                    lost[it->second] += (lost[it->second].empty() ? "" : ",") + std::to_string(l);
                texByLang[{r.group, l}] = idx;
            }
            for (const auto& [old, langs] : lost) {
                const ModAssetGroup& o = texPacked[old];
                const std::string at =
                    "language texture group " + std::to_string(r.group) + " (language " + langs + ")";
                std::fprintf(stderr, "[mod-groups] %s: %s/%s replaces %s/%s, later in the load order\n", at.c_str(),
                             m.id.c_str(), r.name.c_str(), o.mod.c_str(), o.name.c_str());
                reportLine(m.id,
                           at + ": also replaced by " + o.mod + "; this mod loads later and its replacement is used",
                           kAssetConflict);
                reportLine(o.mod,
                           at + ": also replaced by " + m.id + ", which loads later; " + m.id +
                               "'s replacement is used",
                           kAssetConflict);
            }
            texPacked.push_back(std::move(g));
            texPackedGroup.push_back(r.group);
        }
        const fs::path tex = m.folder / "textures";
        if (fs::is_directory(tex, ec))
            out.textures.push_back({m.id, tex});
    }
    for (std::size_t i = 0; i < texPacked.size(); ++i) {
        unsigned langs = 0;
        for (int l = 1; l <= 5; ++l) {
            const auto it = texByLang.find({texPackedGroup[i], l});
            if (it != texByLang.end() && it->second == i)
                langs |= 1u << (l - 1);
        }
        if (langs == 0)
            continue;
        out.texReplacements.push_back(std::move(texPacked[i]));
        out.texGroups.push_back(texPackedGroup[i]);
        out.texLanguages.push_back(langs);
    }
    std::fflush(stderr);
    return out;
}

namespace {
void flattenJson(const Json& j, const std::string& path, std::map<std::string, ModJsonLeaf>& out) {
    ModJsonLeaf leaf;
    switch (j.type) {
    case Json::Bool:
        leaf.isBool = true;
        leaf.num = j.b ? 1.0 : 0.0;
        out[path] = leaf;
        break;
    case Json::Int:
        leaf.num = static_cast<double>(j.i);
        out[path] = leaf;
        break;
    case Json::Num:
        leaf.num = j.n;
        out[path] = leaf;
        break;
    case Json::Str:
        leaf.isStr = true;
        leaf.text = j.s;
        out[path] = leaf;
        break;
    case Json::Arr:
        for (std::size_t k = 0; k < j.a.size(); ++k)
            flattenJson(j.a[k], (path.empty() ? "" : path + ".") + std::to_string(k + 1), out);
        break;
    case Json::Obj:
        for (const auto& kv : j.o)
            flattenJson(kv.second, (path.empty() ? "" : path + ".") + kv.first, out);
        break;
    default:
        break;
    }
}
}  // namespace

bool modsDataFile(const std::string& mod, const std::string& rel, fs::path& out, std::string& err) {
    Mod* const m = findMod(mod);
    if (m == nullptr) {
        err = "no mod " + mod + " is loaded";
        return false;
    }
    return dataPath(*m, rel.c_str(), out, err);
}

bool modsReadDataJson(const std::string& mod, const std::string& rel, std::map<std::string, ModJsonLeaf>& out,
                      std::string& err) {
    out.clear();
    fs::path p;
    if (!modsDataFile(mod, rel, p, err))
        return false;
    std::error_code ec;
    if (!fs::is_regular_file(p, ec)) {
        err = "data/" + rel + " does not exist";
        return false;
    }
    std::string text;
    if (!readWholeFile(p, text, err)) {
        err = "data/" + rel + " " + err;
        return false;
    }
    Json j;
    if (!JsonReader(text).parse(j, err)) {
        err = "data/" + rel + ": " + err;
        return false;
    }
    flattenJson(j, "", out);
    return true;
}

bool modsWriteDataText(const std::string& mod, const std::string& rel, const std::string& text, std::string& err) {
    fs::path p;
    if (!modsDataFile(mod, rel, p, err))
        return false;
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    fs::path tmp = p;
    tmp += ".tmp";
    std::FILE* f = dataOpen(tmp, "wb");
    const bool wrote = f && std::fwrite(text.data(), 1, text.size(), f) == text.size();
    if (f)
        std::fclose(f);
    if (wrote)
        fs::rename(tmp, p, ec);
    if (!wrote || ec) {
        fs::remove(tmp, ec);
        err = "data/" + rel + " cannot be written";
        return false;
    }
    return true;
}

fs::path modsGroupFolder(const std::string& mod, const std::string& name) {
    return dataRoot() / "mods" / fs::u8path(mod) / "groups" / fs::u8path(name);
}

bool modsPackGroupFolder(const fs::path& dir, std::vector<std::uint8_t>& blob, std::size_t& entries, std::string& err) {
    ModAssetGroup g;
    try {
        if (!packAssetGroup(dir, g)) {
            err = g.error;
            return false;
        }
    } catch (const std::exception& e) {
        err = std::string("the pack stopped: ") + e.what();
        return false;
    }
    blob = std::move(g.blob);
    entries = g.entries;
    return true;
}

// The leading group number of a check_climb group label ("12 Bone_KOSI").
static int climbGroupOf(const Json& g) {
    const Json* label = g.type == Json::Obj ? jsonField(g, "group") : nullptr;
    if (label == nullptr)
        return -1;
    if (label->type == Json::Int)
        return static_cast<int>(label->i);
    if (label->type != Json::Str)
        return -1;
    int v = -1;
    const char* s = label->s.c_str();
    std::from_chars(s, s + label->s.size(), v);
    return v;
}

bool modsReadClimbCheck(const fs::path& p, std::vector<ModClimbItem>& out, std::string& err) {
    std::string text;
    if (!readWholeFile(p, text, err))
        return false;
    Json j;
    if (!JsonReader(text).parse(j, err))
        return false;
    const Json* poses = j.type == Json::Obj ? jsonField(j, "poses") : nullptr;
    if (poses == nullptr || poses->type != Json::Arr) {
        err = "not a climb checker report (no \"poses\")";
        return false;
    }
    out.clear();
    for (const auto& [key, kind] :
         {std::pair<const char*, int>{"findings", kClimbFinding}, {"warnings", kClimbWarning}})
        if (const Json* l = jsonField(j, key); l != nullptr && l->type == Json::Arr)
            for (const Json& s : l->a)
                if (s.type == Json::Str)
                    out.push_back({kind, s.s, {}});
    if (poses->a.empty() || poses->a[0].type != Json::Obj)
        return true;
    const Json& pose = poses->a[0];
    const Json* name = jsonField(pose, "pose");
    const std::string at = name != nullptr && name->type == Json::Str ? name->s : "rest";
    auto list = [&](const Json* parent, const char* key) -> const Json* {
        const Json* l = parent != nullptr && parent->type == Json::Obj ? jsonField(*parent, key) : nullptr;
        return l != nullptr && l->type == Json::Arr ? l : nullptr;
    };
    auto layer = [&](int kind, const std::string& what, std::initializer_list<const Json*> lists) {
        ModClimbItem it;
        it.kind = kind;
        for (const Json* l : lists)
            if (l != nullptr)
                for (const Json& g : l->a)
                    if (const int gi = climbGroupOf(g); gi >= 0)
                        it.groups.push_back(gi);
        std::sort(it.groups.begin(), it.groups.end());
        it.groups.erase(std::unique(it.groups.begin(), it.groups.end()), it.groups.end());
        if (it.groups.empty())
            return;
        it.text = at + ": " + what + " (" + std::to_string(it.groups.size()) + " group" +
                  (it.groups.size() == 1 ? ")" : "s)");
        out.push_back(std::move(it));
    };
    const Json* stand = jsonField(pose, "stand");
    layer(kClimbSteep, "tops too steep to stand on", {list(stand, "too_steep"), list(stand, "slippery_too_steep")});
    layer(kClimbOverhang, "climbable surfaces the player hangs from", {list(jsonField(pose, "climb"), "overhang")});
    layer(kClimbLedge, "ledges no hold finds", {list(jsonField(pose, "ledges"), "never_found_by_group")});
    if (const Json* pts = list(jsonField(pose, "path"), "points")) {
        Json stops;
        stops.type = Json::Arr;
        for (const Json& q : pts->a) {
            const Json* reached = q.type == Json::Obj ? jsonField(q, "reached") : nullptr;
            const Json* nearest = q.type == Json::Obj ? jsonField(q, "nearest_reached") : nullptr;
            if (reached != nullptr && reached->type == Json::Bool && !reached->b && nearest != nullptr)
                stops.a.push_back(*nearest);
        }
        layer(kClimbPathStop, "where the climb to an unreached weak point stops", {&stops});
    }
    return true;
}

void modsNoteAssetProblem(const std::string& mod, const std::string& line) {
    reportLine(mod, line, kAssetProblem);
}

void modsSetTextureReport(const std::vector<ModTextureFolder>& folders, const std::vector<std::size_t>& files,
                          const std::vector<ModTextureConflict>& conflicts) {
    for (std::size_t i = 0; i < folders.size() && i < files.size(); ++i)
        reportLine(folders[i].mod, "Replaces " + std::to_string(files[i]) + " texture(s)", kAssetDone);
    for (const ModTextureConflict& c : conflicts) {
        reportLine(c.winner,
                   "texture " + c.key + ": also replaced by " + c.loser +
                       "; this mod loads later and its replacement is used",
                   kAssetConflict);
        reportLine(c.loser,
                   "texture " + c.key + ": also replaced by " + c.winner + ", which loads later; " + c.winner +
                       "'s replacement is used",
                   kAssetConflict);
    }
}

void modsBoot() {
    Host& h = host();
    markModStart();
    modsStart(dataRoot() / "mods", enabledIdsSetting(), false);
    h.fromSettings = true;
    h.settingsSeen = settingsGeneration();
    if (SettingsBackend::get().path.empty())
        return;
    std::error_code ec;
    const fs::path marker = bootMarker(dataRoot());
    if (std::any_of(h.mods.begin(), h.mods.end(), [](const auto& m) { return m->enabled; }))
        h.markerWritten = fs::is_regular_file(marker, ec);
    else
        fs::remove(marker, ec);
}

static void turnAllModsOff(const std::vector<std::string>& markerIds) {
    const fs::path base = dataRoot();
    std::error_code ec;
    fs::remove(bootMarker(base), ec);
    std::vector<std::string> ids = enabledIdsSetting();
    if (ids.empty())
        ids = markerIds;
    if (ids.empty())
        return;
    PageState st = readPageState(base);
    st.turnedOff.clear();
    for (const std::string& id : ids)
        if (validId(id) && std::find(st.turnedOff.begin(), st.turnedOff.end(), id) == st.turnedOff.end())
            st.turnedOff.push_back(id);
    st.recoveryNotice = !st.turnedOff.empty();
    writePageState(base, st);
    SettingsBackend::get().save("mods_enabled", "");
    std::string list;
    for (const std::string& id : st.turnedOff)
        list += (list.empty() ? "" : ", ") + id;
    std::fprintf(stderr, "[mods] the last start with mods did not reach the title: all mods are off (%s)\n",
                 list.c_str());
    std::fflush(stderr);
}

void modsForgetFailedStart() {
    std::error_code ec;
    if (!SettingsBackend::get().path.empty())
        fs::remove(bootMarker(dataRoot()), ec);
}

void modsTurnOffForStart() {
    if (!SettingsBackend::get().path.empty())
        turnAllModsOff(readBootMarker(bootMarker(dataRoot())).ids);
}

int modsEndsAfterStart(::kernel::debug::LastRun::End end, bool inBackground, int before) {
    using End = ::kernel::debug::LastRun::End;
    if (end == End::Clean)
        return 0;
    if (end == End::Crash || end == End::Freeze)
        return kModsTurnOff;
    if (inBackground)
        return before;
    return before > 0 ? kModsTurnOff : 1;
}

void modsRecoverAfterCrash() {
    if (SettingsBackend::get().path.empty())
        return;
    const fs::path marker = bootMarker(dataRoot());
    std::error_code ec;
    if (!fs::is_regular_file(marker, ec))
        return;
    const BootMarker left = readBootMarker(marker);
    int& ends = host().unexplainedEnds;
    ends = left.unexplainedEnds;
    if (left.ids.empty())  // only the count: the starts since then ended before any mod did anything
        return;
    const ::kernel::debug::LastRun& last = ::kernel::debug::lastRun();
    ends = modsEndsAfterStart(last.end, last.inBackground, left.unexplainedEnds);
    if (ends == kModsTurnOff) {
        ends = 0;
        turnAllModsOff(left.ids);
        return;
    }
    if (ends == 0)
        fs::remove(marker, ec);
    else
        writeBootMarker(marker, {{}, ends});
    std::fprintf(stderr,
                 "[mods] the last start with mods ended before the title without a crash: the mods stay on "
                 "(unexplained ends in a row: %d)\n",
                 ends);
    std::fflush(stderr);
}

void modsBootSettled() {
    Host& h = host();
    if (!h.markerWritten)
        return;
    h.markerWritten = false;
    std::error_code ec;
    fs::remove(bootMarker(baseDir()), ec);
    std::fprintf(stderr, "[mods] this start with mods counts as good (tick %u)\n", h.tick);
    std::fflush(stderr);
}

bool modsInForce() {
    for (const auto& m : host().mods)
        if (m->enabled && m->usable())
            return true;
    return false;
}

std::vector<std::string> modsInForceList() {
    std::vector<std::string> out;
    for (const auto& m : host().mods)
        if (m->enabled && m->usable())
            out.push_back(m->id + " " + m->version);
    return out;
}

std::map<std::string, std::string> modStateAll() {
    std::lock_guard<std::mutex> lock(stateStore().mu);
    return stateStore().byMod;
}

void modStateReplace(const std::map<std::string, std::string>& states, const char* why) {
    std::lock_guard<std::mutex> lock(stateStore().mu);
    const bool hadAny = !stateStore().byMod.empty();
    stateStore().byMod = states;
    ++stateStore().gen;
    if (!hadAny && states.empty())
        return;
    std::string ids;
    for (const auto& kv : states)
        ids += (ids.empty() ? "" : ", ") + kv.first;
    std::fprintf(stderr, "[mod-state] %s: %zu mod state(s)%s%s\n", why, states.size(), ids.empty() ? "" : ": ",
                 ids.c_str());
}

bool modsToggle(const std::string& id, bool on) {
    Mod* m = findMod(id);
    if (!m)
        return false;
    if (on) {
        const fs::path base = baseDir();
        PageState st = readPageState(base);
        const auto it = std::find(st.turnedOff.begin(), st.turnedOff.end(), id);
        if (it != st.turnedOff.end()) {
            st.turnedOff.erase(it);
            writePageState(base, st);
        }
    }
    return modsSetEnabled(id, on);
}

int modsMove(const std::string& id, int dir) {
    Host& h = host();
    auto& v = h.mods;
    std::size_t i = 0;
    while (i < v.size() && v[i]->key() != id)
        ++i;
    if (i == v.size() || (dir < 0 && i == 0) || (dir > 0 && i + 1 >= v.size()))
        return 0;
    const std::size_t j = dir < 0 ? i - 1 : i + 1;
    const Mod& later = dir < 0 ? *v[i] : *v[j];
    const Mod& earlier = dir < 0 ? *v[j] : *v[i];
    if (std::find(later.deps.begin(), later.deps.end(), earlier.key()) != later.deps.end())
        return -1;
    std::swap(v[i], v[j]);
    auto index = [&](const Mod* m) {
        std::size_t k = 0;
        while (k < v.size() && v[k].get() != m)
            ++k;
        return k;
    };
    std::stable_sort(h.order.begin(), h.order.end(), [&](Mod* a, Mod* b) { return index(a) < index(b); });
    saveLoadOrder();
    std::fprintf(stderr, "[mods] load order: %s moved %s (now %zu of %zu)\n", id.c_str(), dir < 0 ? "up" : "down",
                 j + 1, v.size());
    std::fflush(stderr);
    return 1;
}

bool modsRestartNeeded() {
    return assetSignature() != host().bootAssets;
}

void modsRequestRestart() {
    savePendingEnabledSetting();
    host().restartRequested = true;
    std::fprintf(stderr, "[mods] restart asked for by the Mods page\n");
    std::fflush(stderr);
}

bool modsRestartRequested() {
    return host().restartRequested;
}

bool modsNoticeSeen() {
    return readPageState(baseDir()).noticeSeen;
}

void modsSetNoticeSeen() {
    const fs::path base = baseDir();
    PageState st = readPageState(base);
    if (st.noticeSeen)
        return;
    st.noticeSeen = true;
    writePageState(base, st);
}

std::vector<std::string> modsTurnedOffAtStart() {
    return readPageState(baseDir()).turnedOff;
}

bool modsTakeRecoveryNotice() {
    if (SettingsBackend::get().path.empty())
        return false;
    const fs::path base = baseDir();
    PageState st = readPageState(base);
    if (!st.recoveryNotice)
        return false;
    st.recoveryNotice = false;
    writePageState(base, st);
    return true;
}

void modsTick() {
    Host& h = host();
    if (!h.started)
        return;
    bool anyEnabled = false;
    for (const auto& m : h.mods)
        anyEnabled = anyEnabled || m->enabled;
    if (!anyEnabled)
        return;
    ++h.tick;
    if (h.fromSettings && settingsGeneration() != h.settingsSeen) {
        h.settingsSeen = settingsGeneration();
        for (Mod* m : std::vector<Mod*>(h.order))
            runCallbacks(*m, kOnSaveConfig);
    }
    modHooksTick();
    modColossusTick();
    modCutsceneTick();
    modInterfaceTick();
    unsigned stateGen = 0;
    {
        std::lock_guard<std::mutex> lock(stateStore().mu);
        stateGen = stateStore().gen;
    }
    if (stateGen != h.stateSeen) {
        h.stateSeen = stateGen;
        modPlayerStoryChanged();
        for (Mod* m : std::vector<Mod*>(h.order))
            runCallbacks(*m, kOnStateLoaded);
    }
    modPlayerTick();
    for (Mod* m : std::vector<Mod*>(h.order))
        runCallbacks(*m, kOnTick);
    modInterfaceAfterTick();
    if (h.markerWritten && h.tick >= kSettledTicks)
        modsBootSettled();
    // On a worker: a mod's generated groups/ can hold hundreds of folders.
    if (h.fileScan.valid()) {
        if (h.fileScan.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            auto scans = h.fileScan.get();
            reloadChangedMods(scans);
        }
    } else if (h.tick % kFileCheckTicks == 0 && developerMode()) {
        std::vector<std::pair<std::string, fs::path>> folders;
        for (const auto& mp : h.mods)
            if (mp->enabled)
                folders.emplace_back(mp->key(), mp->folder);
        h.fileScan = std::async(std::launch::async, [folders = std::move(folders)] {
            std::vector<std::pair<std::string, FileStamps>> scans;
            for (const auto& [key, folder] : folders)
                scans.emplace_back(key, scanFiles(folder));
            return scans;
        });
    }
}

void modsCheckFileChanges() {
    std::vector<std::pair<std::string, FileStamps>> scans;
    for (const auto& mp : host().mods)
        if (mp->enabled) {
            takeSnapshot(*mp, true);
            scans.emplace_back(mp->key(), scanFiles(mp->folder));
        }
    reloadChangedMods(scans);
}

void modsShutdown() {
    Host& h = host();
    savePendingEnabledSetting();
    while (!h.order.empty())
        unloadMod(*h.order.back());
    modsBootSettled();
}

bool modsSetEnabled(const std::string& id, bool on) {
    Mod* m = findMod(id);
    if (!m)
        return false;
    if (m->enabled == on)
        return true;
    m->enabled = on;
    if (on) {
        m->loadError.clear();
        snapshotFilesLater(*m);
        loadEnabled();
    } else {
        unloadWithDependents(*m);
        loadEnabled();
    }
    std::fprintf(stderr, "[mods] %s %s\n", id.c_str(), on ? "enabled" : "disabled");
    // The settings file is read and written whole: the next frame's start writes it (modsUiBeginFrame), off this one.
    host().savePending = true;
    return true;
}

bool modsReload(const std::string& id) {
    Mod* m = findMod(id);
    if (!m || !m->enabled)
        return false;
    unloadWithDependents(*m);
    const std::string before = m->key();
    parseManifest(*m);
    if (m->key() != before)
        m->enabled = false;
    m->loadError.clear();
    snapshotFiles(*m);
    loadEnabled();
    std::fprintf(stderr, "[mods] %s reloaded: %s\n", id.c_str(), stateOf(*m, nullptr).c_str());
    std::fflush(stderr);
    return true;
}

bool modsSetSetting(const std::string& id, const std::string& setting, double value) {
    Mod* m = findMod(id);
    if (!m || !m->manifestOk || !std::isfinite(value))
        return false;
    const auto it =
        std::find_if(m->settings.begin(), m->settings.end(), [&](const ModSetting& s) { return s.id == setting; });
    if (it == m->settings.end())
        return false;
    const ModSetting& s = *it;
    std::string text;
    if (s.type == "toggle") {
        text = value >= 0.5 ? "on" : "off";
    } else if (s.type == "choice") {
        const long long last = static_cast<long long>(s.choices.size()) - 1;
        text = s.choices[static_cast<std::size_t>(std::clamp(std::llround(value), 0LL, last))];
    } else {
        double v = std::clamp(value, s.min, s.max);
        v = std::min(s.max, s.min + std::round((v - s.min) / s.step) * s.step);
        char buf[64];
        std::snprintf(buf, sizeof buf, "%.6g", v);
        text = buf;
    }
    auto& saved = savedSettings();
    saved[m->key() + " " + s.id] = text;
    std::string out = "# Mod settings, written by the game from the Mods page: mod, setting, value.\n";
    for (const auto& kv : saved)
        out += kv.first + " " + kv.second + "\n";
    writeTextFile(settingsFile(baseDir()), out);
    std::fprintf(stderr, "[mods] setting %s.%s = %s\n", m->key().c_str(), s.id.c_str(), text.c_str());
    std::fflush(stderr);
    return true;
}

std::vector<ModStatus> modsStatus() {
    std::vector<ModStatus> out;
    for (const auto& mp : host().mods) {
        const Mod& m = *mp;
        ModStatus s;
        s.id = m.key();
        s.name = m.name;
        s.version = m.version;
        s.author = m.author;
        s.description = m.description;
        s.minGameVersion = m.minGameVersion;
        s.folder = dataPathToUtf8(m.folder);
        s.api = m.api;
        s.dependencies = m.deps;
        s.state = stateOf(m, &s.reason, &s.reasonKey, &s.reasonArg);
        s.errors = m.errors;
        s.log.assign(m.log.begin(), m.log.end());
        s.enabled = m.enabled;
        s.hasState = loaded(m);
        for (const auto& list : m.callbacks) {
            for (const Callback& c : list) {
                ++s.callbacks;
                s.disabledCallbacks += c.enabled ? 0 : 1;
            }
        }
        s.loads = m.loads;
        s.hasAssets = hasAssets(m);
        if (m.manifestOk)
            s.settings = m.settings;
        for (ModSetting& set : s.settings)
            set.value = settingValue(m, set);
        {
            std::lock_guard<std::mutex> lock(assetReportMutex());
            const auto r = assetReports().find(m.key());
            if (r != assetReports().end()) {
                s.assets = r->second.lines;
                s.assets.insert(s.assets.end(), r->second.problems.begin(), r->second.problems.end());
                s.conflicts = r->second.conflicts;
            }
        }
        out.push_back(std::move(s));
    }
    return out;
}

int modsLiveStates() {
    return static_cast<int>(host().order.size());
}

bool modsHandleEvent(const SDL_Event& e) {
    Host& h = host();
    if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F12 && !e.key.repeat && developerMode()) {
        h.windowOpen = !h.windowOpen;
        return true;
    }
    if (h.ownContext && h.windowOpen && ImGui::GetCurrentContext())
        return manager::imguiBgfxProcessEvent(e);
    return false;
}

void modsUiBeginFrame(SDL_Window* window) {
    Host& h = host();
    savePendingEnabledSetting();
    if (h.windowOpen && !developerMode())
        h.windowOpen = false;
    if (!h.windowOpen)
        return;
    // The context can be the performance overlay's; whoever made it, no frame open here means no debug UI drives one.
    if (!ImGui::GetCurrentContext())
        manager::imguiBgfxCreate();
    h.ownContext = !ImGui::GetCurrentContext()->WithinFrameScope;
    if (h.ownContext) {
        manager::imguiBgfxBeginFrame(window);
        h.ownFrame = true;
    }
}

void modsUiDraw() {
    Host& h = host();
    // A mod's first load in this start can hold the frame (a music track read back or converted): the window has said
    // so for a frame before it runs, and takes no other switch meanwhile.
    if (!h.loadNext.empty() && h.loadNextFrames++ > 0) {
        const std::string id = h.loadNext;
        h.loadNext.clear();
        modsSetEnabled(id, true);
    }
    if (h.workbenchFrame != nullptr && developerMode())
        h.workbenchFrame();
    ImGuiContext* c = ImGui::GetCurrentContext();
    if (h.windowOpen && c && c->WithinFrameScope)
        drawModWindows();
    if (h.ownFrame) {
        manager::imguiBgfxEndFrame();
        h.ownFrame = false;
    }
}

bool modsDeveloperMode() {
    return developerMode();
}

bool modsSurfaceOverlay() {
    return host().surfaceOverlay;
}

void modsSetSurfaceOverlay(bool on) {
    host().surfaceOverlay = on;
}

bool modsWindowOpen() {
    return host().windowOpen;
}

void modsSetWorkbench(ModWorkbenchFn frame, ModWorkbenchFn draw) {
    host().workbenchFrame = frame;
    host().workbenchDraw = draw;
}

bool modsWorkbenchOpen() {
    return host().workbenchOpen && host().windowOpen && developerMode();
}

void modsSetWorkbenchOpen(bool open) {
    host().workbenchOpen = open;
    if (open && developerMode())
        host().windowOpen = true;
}

void modsSetWindowOpen(bool open) {
    host().windowOpen = open;
}

namespace {

constexpr std::size_t kMaxInstallFiles = 20000;

// A zip entry's name as a path inside the mod: relative, '/'-separated, no "." or ".." part, no drive.
bool installPath(std::string& rel) {
    std::replace(rel.begin(), rel.end(), '\\', '/');
    if (rel.empty() || rel.front() == '/' || rel.find(':') != std::string::npos || rel.size() > 1024)
        return false;
    std::size_t start = 0;
    while (start < rel.size()) {
        const std::size_t slash = rel.find('/', start);
        const std::string part = rel.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        if ((part.empty() && slash != std::string::npos) || part == "." || part == "..")
            return false;
        if (slash == std::string::npos)
            break;
        start = slash + 1;
    }
    return true;
}

std::uint32_t zipCrc32(const unsigned char* d, std::size_t n) {
    static const auto table = [] {
        std::vector<std::uint32_t> t(256);
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k)
                c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    std::uint32_t c = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < n; ++i)
        c = table[(c ^ d[i]) & 0xFFu] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

// A zip's stored and deflated files (no zip64, no encryption), each checked against its CRC-32.
bool unzipTo(const fs::path& zip, const fs::path& dest, std::string& why, std::string& key) {
    std::vector<unsigned char> data;
    {
        std::FILE* f = dataOpen(zip, "rb");
        if (!f) {
            why = "the file cannot be read";
            key = "mods_why_unreadable";
            return false;
        }
        unsigned char buf[65536];
        std::size_t got;
        while ((got = std::fread(buf, 1, sizeof buf, f)) > 0 && data.size() <= kModInstallMaxBytes)
            data.insert(data.end(), buf, buf + got);
        std::fclose(f);
        if (data.size() > kModInstallMaxBytes) {
            why = "the file is larger than 1 GB";
            key = "mods_why_too_large";
            return false;
        }
    }
    const std::size_t size = data.size();
    auto u16 = [&](std::size_t at) { return static_cast<std::uint32_t>(data[at] | (data[at + 1] << 8)); };
    auto u32 = [&](std::size_t at) { return u16(at) | (u16(at + 2) << 16); };
    std::size_t eocd = std::string::npos;
    for (std::size_t back = 22; back <= size && back <= 22 + 0xFFFF; ++back)
        if (u32(size - back) == 0x06054B50u) {
            eocd = size - back;
            break;
        }
    if (eocd == std::string::npos) {
        why = "the file is not a zip archive";
        key = "mods_why_damaged";
        return false;
    }
    const std::uint32_t count = u16(eocd + 10), cdSize = u32(eocd + 12), cdAt = u32(eocd + 16);
    if (count == 0xFFFFu || cdAt == 0xFFFFFFFFu || static_cast<std::uint64_t>(cdAt) + cdSize > size) {
        why = "the archive is damaged, or a zip64 archive the game does not read";
        key = "mods_why_damaged";
        return false;
    }
    if (count > kMaxInstallFiles) {
        why = "the archive holds more than 20000 files";
        key = "mods_why_not_allowed";
        return false;
    }
    std::uint64_t total = 0;
    std::size_t at = cdAt;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (at + 46 > size || u32(at) != 0x02014B50u) {
            why = "the archive is damaged";
            key = "mods_why_damaged";
            return false;
        }
        const std::uint32_t flags = u16(at + 8), method = u16(at + 10), crc = u32(at + 16);
        const std::uint32_t packed = u32(at + 20), unpacked = u32(at + 24);
        const std::uint32_t nameLen = u16(at + 28), extraLen = u16(at + 30), commentLen = u16(at + 32);
        const std::uint32_t local = u32(at + 42);
        if (at + 46 + nameLen > size) {
            why = "the archive is damaged";
            key = "mods_why_damaged";
            return false;
        }
        std::string name(reinterpret_cast<const char*>(&data[at + 46]), nameLen);
        at += 46 + nameLen + extraLen + commentLen;
        if ((!name.empty() && name.back() == '/') || name.rfind("__MACOSX/", 0) == 0)
            continue;
        const std::string shown = name;
        if (!installPath(name)) {
            why = "the archive holds a file outside its own place ('" + shown + "')";
            key = "mods_why_not_allowed";
            return false;
        }
        if ((flags & 1u) != 0 || (method != 0 && method != 8)) {
            why = "a file in the archive is encrypted or packed in a way the game does not read ('" + shown + "')";
            key = "mods_why_not_allowed";
            return false;
        }
        total += unpacked;
        if (total > kModInstallMaxBytes) {
            why = "the archive unpacks to more than 1 GB";
            key = "mods_why_too_large";
            return false;
        }
        if (static_cast<std::uint64_t>(local) + 30 > size || u32(local) != 0x04034B50u) {
            why = "the archive is damaged";
            key = "mods_why_damaged";
            return false;
        }
        const std::uint64_t body = static_cast<std::uint64_t>(local) + 30 + u16(local + 26) + u16(local + 28);
        if (body + packed > size) {
            why = "the archive is damaged";
            key = "mods_why_damaged";
            return false;
        }
        std::vector<unsigned char> out(unpacked);
        const char* const in = reinterpret_cast<const char*>(&data[static_cast<std::size_t>(body)]);
        bool good = false;
        if (method == 0) {
            good = packed == unpacked;
            if (good && unpacked != 0)
                std::memcpy(out.data(), in, unpacked);
        } else {
            good = unpacked == 0 ||
                   stbi_zlib_decode_noheader_buffer(reinterpret_cast<char*>(out.data()), static_cast<int>(unpacked), in,
                                                    static_cast<int>(packed)) == static_cast<int>(unpacked);
        }
        if (!good || zipCrc32(out.data(), out.size()) != crc) {
            why = "a file in the archive is damaged ('" + shown + "')";
            key = "mods_why_damaged";
            return false;
        }
        const fs::path file = dest / fs::u8path(name);
        std::error_code ec;
        fs::create_directories(file.parent_path(), ec);
        std::FILE* f = dataOpen(file, "wb");
        const bool wrote = f && std::fwrite(out.data(), 1, out.size(), f) == out.size();
        if (f)
            std::fclose(f);
        if (!wrote) {
            why = "a file could not be written ('" + shown + "')";
            key = "mods_why_store";
            return false;
        }
    }
    return true;
}

// The unpacked mod: mod.json at the top, or in its one folder.
bool findModRoot(const fs::path& top, fs::path& root) {
    std::error_code ec;
    if (fs::is_regular_file(top / "mod.json", ec)) {
        root = top;
        return true;
    }
    std::vector<fs::path> dirs;
    bool files = false;
    for (fs::directory_iterator it(top, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->is_directory(ec))
            dirs.push_back(it->path());
        else
            files = true;
    }
    if (dirs.size() == 1 && !files && fs::is_regular_file(dirs[0] / "mod.json", ec)) {
        root = dirs[0];
        return true;
    }
    return false;
}

}  // namespace

ModInstall modsInstall(const std::filesystem::path& from) {
    ModInstall r;
    Host& h = host();
    if (h.dir.empty())
        h.dir = dataRoot() / "mods";
    std::error_code ec;
    fs::create_directories(h.dir, ec);
    const fs::path tmp = h.dir.parent_path() / "mod_install_tmp";
    fs::remove_all(tmp, ec);
    fs::create_directories(tmp, ec);
    const fs::path top = tmp / "new";
    auto fail = [&](const std::string& why, const std::string& key, const std::string& arg = std::string()) {
        r.why = why;
        r.reasonKey = key;
        r.reasonArg = arg;
        std::error_code e;
        fs::remove_all(tmp, e);
        std::fprintf(stderr, "[mods] add from %s refused: %s\n", dataPathToUtf8(from).c_str(), why.c_str());
        std::fflush(stderr);
        return r;
    };
    std::string ext = dataPathToUtf8(from.extension());
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (fs::is_directory(from, ec) || from.filename() == "mod.json") {
        const fs::path src = fs::is_directory(from, ec) ? from : from.parent_path();
        fs::create_directories(top, ec);
        fs::copy(src, top, fs::copy_options::recursive, ec);
        if (ec)
            return fail("its files could not be copied", "mods_why_store");
    } else if (ext == ".zip") {
        std::string why, key;
        if (!unzipTo(from, top, why, key))
            return fail(why, key);
    } else {
        return fail("it is not a mod: choose a .zip archive or a mod.json", "mods_why_not_mod");
    }
    fs::path root;
    if (!findModRoot(top, root))
        return fail("it has no mod.json at its top", "mods_why_no_json");
    Mod m;
    m.folder = root;
    m.dirName = dataPathToUtf8(root.filename());
    parseManifest(m);
    if (!m.manifestOk && validId(m.id) && m.id != m.dirName) {
        m.dirName = m.id;
        parseManifest(m);
    }
    if (!m.manifestOk)
        return fail(m.refusal, m.refusalKey, m.refusalArg);
    r.id = m.id;
    r.name = m.name;
    Mod* old = findMod(m.id);
    if (old && loaded(*old))
        return fail(m.name + " is running: turn it off first", "mods_why_running", m.name);
    const fs::path target = h.dir / fs::u8path(m.id);
    const fs::path aside = tmp / "old";
    if (fs::exists(target, ec)) {
        fs::rename(target, aside, ec);
        if (ec)
            return fail("the installed copy could not be replaced", "mods_why_store");
        r.replaced = true;
    }
    fs::rename(root, target, ec);
    if (ec) {
        std::error_code e;
        if (r.replaced)
            fs::rename(aside, target, e);
        return fail("it could not be moved into place", "mods_why_store");
    }
    fs::remove_all(tmp, ec);
    if (old) {
        old->folder = target;
        old->dirName = m.id;
        parseManifest(*old);
    } else {
        auto added = std::make_unique<Mod>();
        added->folder = target;
        added->dirName = m.id;
        parseManifest(*added);
        h.mods.push_back(std::move(added));
    }
    h.started = true;
    saveLoadOrder();
    r.ok = true;
    std::fprintf(stderr, "[mods] added %s (%s %s) from %s%s; it starts off\n", m.id.c_str(), m.name.c_str(),
                 m.version.c_str(), dataPathToUtf8(from).c_str(), r.replaced ? ", replacing the installed copy" : "");
    std::fflush(stderr);
    return r;
}

}  // namespace platform
}  // namespace kernel
