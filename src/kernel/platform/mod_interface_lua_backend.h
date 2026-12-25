#pragma once
// Mods step 10: the Lua `input`, `screen`, `sound` and `text` tables.
// The Lua side lives in mod_interface_lua_backend.cpp (built with /EHs); the game side is
// kernel/platform/mod_interface_backend.h in main.cpp's unity build, which registers its host.
// Without one (test_kernel) input reads the keyboard alone, and screen, sound and text raise.
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

struct lua_State;

namespace kernel {
namespace platform {

// One thing a mod draws this tick, in screen units: 720 tall, 720 x the display's aspect wide, (0, 0) top left.
struct ModScreenItem {
    enum Kind : std::uint8_t { Text, Rect, Line } kind = Text;
    float x = 0, y = 0, x2 = 0, y2 = 0;  // Text: x, y; Rect: x, y, w, h; Line: x, y to x2, y2
    float size = 24;                     // Text: the line height
    float width = 2;                     // Line, and an unfilled Rect: the stroke
    std::uint32_t rgb = 0xFFFFFF;
    float alpha = 1;
    int align = 0;  // Text: 0 left, 1 centre, 2 right of x; the line is centred on y
    bool fill = true;
    std::string text;
};

struct ModInterfaceHost {
    // PadButton bits (pad.h) held on a port now, as the game's pad driver reads them (AOM_PAD_SCRIPT included).
    std::uint16_t (*padDown)(int port) = nullptr;
    // The screen's width in screen units (its height is 720); false while there is no display to draw on.
    bool (*screenWidth)(float& w) = nullptr;
    // Every mod's items, once per tick after on_tick; they show until the next call replaces them.
    void (*screenSet)(std::vector<ModScreenItem>&& items) = nullptr;
    // A game sound effect by its SeList name ("SeList_decide"); false with why.
    bool (*playSe)(const std::string& name, std::string& err) = nullptr;
    // A WAV or OGG file through the host mixer: a handle above 0, or 0 with why.
    int (*playFile)(const std::filesystem::path& file, float volume, bool loop, std::string& err) = nullptr;
    void (*stopSound)(int handle) = nullptr;
    bool (*soundPlaying)(int handle) = nullptr;
    // Game text: a string by key in a language (en fr de it es ja); text == nullptr puts the game's own back.
    bool (*textGet)(const std::string& lang, const std::string& key, std::string& out) = nullptr;
    void (*textSet)(const std::string& lang, const std::string& key, const std::string* text) = nullptr;
    std::string (*textLanguage)() = nullptr;
    // Up to max (key, text) pairs of lang whose text holds needle (any case), in key order.
    void (*textFind)(const std::string& lang, const std::string& needle, std::size_t max,
                     std::vector<std::pair<std::string, std::string>>& out) = nullptr;
};

void modInterfaceSetHost(const ModInterfaceHost* host);
// Adds input, screen, sound and text to a new mod state, and reads the mod's text/<lang>.txt files.
void modInterfaceOpen(lua_State* L);
// Before a state closes: its draw list, sounds and text go; its actions stay for the Mods window.
void modInterfaceForget(lua_State* L);
// modsTick, before on_tick: the actions' state for this tick, and every draw list emptied.
void modInterfaceTick();
// modsTick, after on_tick: the draw lists to the game.
void modInterfaceAfterTick();
// The player's bindings file (mod_input.txt beside mods/); modsStart sets it.
void modInterfaceSetBindingsFile(const std::filesystem::path& file);
// The Mods window's Input section for a mod: each action, its binding, and buttons to change it.
void modInterfaceDrawInput(const std::string& modKey);
// The mod's folder, for sounds/ and text/ (mod_lua_backend.cpp).
std::filesystem::path modFolderOf(lua_State* L);

}  // namespace platform
}  // namespace kernel
