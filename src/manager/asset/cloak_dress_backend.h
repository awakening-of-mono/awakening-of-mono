#pragma once
// PC mod, Play as Mono: her dress in the colours of the cloak she wears. Her cloak meshes are collapsed by the
// converter, and the dress is that cloak's whole effect on her look. A draw of a dress texture (exported name
// file named in the character folder's cloak_dress.bin, with that record's CLUT) by a player wearing the cloak's
// stage (203 Shaman, 204 Force) draws the record's NTO instead. An NTO's header names the disc file at every dirt
// level and each level has its own CLUT, so the CLUT picks the level; the LV16 CLUT has a record only in the
// Possessed rider look's folder (skins). Game memory and the game's textures are not touched:
// the cloth model, its CLUT, name sharing and the mesh cache are as for Wander.

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <system_error>
#include <vector>

#include <SDL.h>

#include "../../kernel/io/nico_overlay_backend.h"

inline bool aom_cloakDressAny();                                     // link/bridges/coop_second_pair.h
inline std::int32_t aom_cloakDressStageOf(std::uint32_t layoutObj);  // link/bridges/coop_second_pair.h

namespace manager {
namespace cloakdress {

struct Nto {
    const std::uint8_t* data = nullptr;
    std::size_t size = 0;
};

struct Table {
    std::vector<std::vector<std::uint8_t>> files;  // kept for the map's pointers
    std::map<std::string, Nto> map;                // key(): stage, part, CLUT
    Uint32 nextScan = 0;
    bool characters = false;                    // a character's file is read: no more scans
    std::filesystem::path skinRead;             // the rider look folder last looked at
    std::set<std::filesystem::path> skinFiles;  // rider look folders whose file is read
};
inline Table& table() {
    static Table t;
    return t;
}

inline std::uint32_t le32(const std::uint8_t* p) {
    return p[0] | static_cast<std::uint32_t>(p[1]) << 8 | static_cast<std::uint32_t>(p[2]) << 16 |
           static_cast<std::uint32_t>(p[3]) << 24;
}

inline std::string key(std::uint32_t stage, const std::string& part, const std::uint8_t* clut) {
    std::string k(reinterpret_cast<const char*>(&stage), 4);
    k.append(part);
    k.push_back(0);
    k.append(reinterpret_cast<const char*>(clut), 64);
    return k;
}

inline void readFile(Table& t, const std::filesystem::path& f) {
    std::ifstream in(f, std::ios::binary);
    std::vector<std::uint8_t> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (b.size() < 8 || std::memcmp(b.data(), "CDR1", 4) != 0)
        return;
    const std::uint32_t n = le32(b.data() + 4);
    if (8u + static_cast<std::size_t>(n) * 108u > b.size())
        return;
    t.files.push_back(std::move(b));
    const std::vector<std::uint8_t>& d = t.files.back();
    for (std::uint32_t i = 0; i < n; ++i) {
        const std::uint8_t* r = d.data() + 8 + 108 * static_cast<std::size_t>(i);
        const std::uint32_t off = le32(r + 100), size = le32(r + 104);
        if (static_cast<std::size_t>(off) + size > d.size())
            continue;
        const char* name = reinterpret_cast<const char*>(r + 4);
        t.map[key(le32(r), std::string(name, strnlen(name, 32)), r + 36)] = Nto{d.data() + off, size};
    }
    SDL_Log("[cloak-dress] %u records from %s", n, ::kernel::platform::dataPathToUtf8(f).c_str());
}

// Every converted character's cloak_dress.bin. A character can be installed while the game runs, so a table
// still empty is read again, at most every two seconds. The rider look in force (skins) can carry one too: its
// LV16 dresses, read once when it comes into force.
inline void load(Table& t) {
    std::filesystem::path skin;
    {
        ::kernel::NicoOverlay& o = ::kernel::nicoOverlay();
        std::lock_guard<std::recursive_mutex> lock(o.mu);
        skin = o.skinFolder;
    }
    if (skin != t.skinRead) {
        t.skinRead = skin;
        std::error_code fe;
        if (!skin.empty() && std::filesystem::is_regular_file(skin / "cloak_dress.bin", fe) &&
            t.skinFiles.insert(skin).second)
            readFile(t, skin / "cloak_dress.bin");
    }
    const Uint32 now = SDL_GetTicks();
    if (t.characters || (t.nextScan != 0 && static_cast<std::int32_t>(now - t.nextScan) < 0))
        return;
    t.nextScan = now + 2000u;
    std::error_code ec;
    const std::filesystem::path root = ::kernel::NicoOverlay::charactersDir();
    for (std::filesystem::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code fe;
        const std::filesystem::path f = it->path() / "cloak_dress.bin";
        if (!it->is_directory(fe) || !std::filesystem::is_regular_file(f, fe))
            continue;
        const std::size_t before = t.map.size();
        readFile(t, f);
        t.characters = t.characters || t.map.size() > before;
    }
}

// The NTO this draw's surface should show instead of the texture named `name` with CLUT `clut` (64 bytes, may be
// null), or none. `layoutObj` is the drawing object. The name is compared lower case and without an extension: the
// CLUT, not the spelling, tells the dirt levels apart.
inline Nto pick(std::uint32_t layoutObj, std::string name, const std::uint8_t* clut) {
    if (clut == nullptr || name.size() < 10)
        return {};
    for (char& c : name)
        c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
    if (name.size() > 4 && name.compare(name.size() - 4, 4, ".nto") == 0)
        name.resize(name.size() - 4);
    if (name.compare(0, 10, "mono_wear_") != 0)
        return {};
    Table& t = table();
    load(t);
    if (t.map.empty())
        return {};
    const std::int32_t stage = aom_cloakDressStageOf(layoutObj);
    if (stage <= 0)
        return {};
    const auto it = t.map.find(key(static_cast<std::uint32_t>(stage), name, clut));
    if (it == t.map.end())
        return {};
    static std::map<const std::uint8_t*, bool> s_seen;
    if (!s_seen[it->second.data]) {
        s_seen[it->second.data] = true;
        SDL_Log("[cloak-dress] stage %d draws %s", stage, name.c_str());
    }
    return it->second;
}

}  // namespace cloakdress
}  // namespace manager
