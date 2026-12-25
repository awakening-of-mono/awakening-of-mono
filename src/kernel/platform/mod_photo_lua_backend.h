#pragma once
// The Lua `photo` table: photo mode's filters and presets added by mods, and
// whether photo mode is open. The Lua side lives in mod_photo_lua_backend.cpp (built with /EHs); the game side is
// gamecore/ui/mod_photo_backend.h in main.cpp's unity build, which registers its dispatch.
// Without one (test_kernel) add_filter and add_preset refuse with a log line and is_open is false.
#include <string>
#include <utility>
#include <vector>

struct lua_State;

namespace kernel {
namespace platform {

// One field of a definition table, as Lua held it.
struct PhotoField {
    enum Kind { Number, String, Boolean } kind = Number;
    std::string key;
    double num = 0;
    std::string str;
};

// One request from Lua to the game side.
struct PhotoCall {
    std::string op;     // "add_filter", "add_preset", "is_open", "forget"
    std::string owner;  // the mod's key
    std::vector<PhotoField> fields;
    // The display name: one text for every language (lang ""), or one per language code (en fr de it es ja).
    std::vector<std::pair<std::string, std::string>> names;
    bool out = false;
    std::string err;
};
using PhotoDispatch = bool (*)(PhotoCall& c);

void modPhotoSetDispatch(PhotoDispatch fn);
// Adds `photo` to a new mod state.
void modPhotoOpen(lua_State* L);
// Before a state closes: its filters and presets leave photo mode's lists.
void modPhotoForget(lua_State* L);

}  // namespace platform
}  // namespace kernel
