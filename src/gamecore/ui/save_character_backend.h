#pragma once
// The character of a single-player save (PC upgrade, setting player_character):
// the host file character.dat beside the card's main data file, one
// fixed record per slot. A record is bound to its save by a hash of the slot's image in the card file, so a save
// replaced outside the game has no character and is played as Wander. A co-op session keeps its own card and record.
// Beside it, save_mods.txt records the mods in force when each save was made,
// bound the same way, for the lists' marker and the load's warning.
#include <SDL.h>
#include "../../manager/save/mc_main_data_info_struct.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <system_error>
#include <vector>

#include "../../kernel/io/nico_overlay_backend.h"
#include "../../kernel/io/skins_backend.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/platform/mod_lua_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../kernel/save/mc_backend.h"
#include "achievements_backend.h"
#include "save_mods_file_backend.h"

namespace gamecore {

// Every list of characters: Wander, then each installed one (characters/<name>/overlay.txt), by name.
// Name invented: not in the binary
inline std::vector<std::string> characterChoices() {
    std::vector<std::string> c = {"wander"};
    const std::vector<std::string> installed = ::kernel::NicoOverlay::installedCharacters();
    c.insert(c.end(), installed.begin(), installed.end());
    return c;
}

namespace saveCharacter {

inline constexpr std::uint32_t kMagic = 0x48434F41u;  // "AOCH"
// 2: monoKills, in the last four bytes of version 1's name field; 3: riderLook, in the last four of version 2's.
inline constexpr std::uint32_t kVersion = 3;
inline constexpr int kSlots = 10;  // the main data file's slots
inline constexpr std::size_t kNameBytes = 44;
// riderLook: the skins rider look the save plays (0 Journey, 1 Untouched, 2 Possessed; kernel::kRiderLooks order).
inline constexpr std::uint32_t kLookStory = 0, kLookClean = 1, kLookCorrupted = 2;
// What gStatMcSave writes of a slot: slot * 0x5800 + 0xC00, 0x3C90 bytes.
inline constexpr std::streamoff kSlotPitch = 0x5800, kSlotBase = 0xC00;
inline constexpr std::size_t kImageBytes = 0x3C90;

struct Record {
    std::uint32_t magic, version, hash;
    char name[kNameBytes];
    std::uint32_t riderLook;  // version 3; name bytes in an older record
    std::uint32_t monoKills;  // achievements::monoKills() of this save (0 in a version 1 record)
};
static_assert(sizeof(Record) == 64, "character.dat record is 64 bytes");

inline std::uint32_t lookCode(const std::string& look) {
    return look == "clean" ? kLookClean : look == "corrupted" ? kLookCorrupted : kLookStory;
}
inline std::string lookName(std::uint32_t code) {
    return code == kLookClean ? "clean" : code == kLookCorrupted ? "corrupted" : "";
}

inline std::filesystem::path saveDir() {
    return ::kernel::mcHostRoot() / ::kernel::ps2mem::ps2ptr<const char>(cell::manager::mcSaveDirName);
}
inline std::filesystem::path recordPath() {
    return saveDir() / "character.dat";
}

// FNV-1a of the slot's image in the card file; 0 when it cannot be read.
inline std::uint32_t slotHash(int slot) {
    std::ifstream in(saveDir() / ::kernel::ps2mem::ps2ptr<const char>(cell::manager::mcSaveDirName), std::ios::binary);
    if (!in)
        return 0;
    in.seekg(kSlotBase + kSlotPitch * slot);
    std::vector<std::uint8_t> image(kImageBytes);
    if (!in.read(reinterpret_cast<char*>(image.data()), static_cast<std::streamsize>(image.size())))
        return 0;
    std::uint32_t h = 2166136261u;
    for (const std::uint8_t b : image)
        h = (h ^ b) * 16777619u;
    return h;
}

inline void readFile(std::vector<Record>& out) {
    out.assign(kSlots, Record{});
    std::ifstream in(recordPath(), std::ios::binary);
    if (in)
        in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(sizeof(Record) * out.size()));
}

inline bool writeFile(const std::vector<Record>& records) {
    const std::filesystem::path path = recordPath();
    std::filesystem::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(records.data()),
                  static_cast<std::streamsize>(sizeof(Record) * records.size()));
        if (!out)
            return false;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}

inline std::string inForce() {
    const std::string& c = ::kernel::nicoOverlay().character;
    return c.empty() ? std::string("wander") : c;
}

inline bool valid(int slot) {
    return slot >= 0 && slot < kSlots;
}

inline bool hasRecord(const std::vector<Record>& records, int slot) {
    return valid(slot) && records[static_cast<std::size_t>(slot)].magic == kMagic;
}

// The slot's character: no record (a save older than this file, which nothing says who played) is the character in
// force; a record bound to the save in the card file is its name; any other record is Wander.
inline std::string resolve(const std::vector<Record>& records, int slot) {
    if (!hasRecord(records, slot))
        return inForce();
    const Record& r = records[static_cast<std::size_t>(slot)];
    const std::uint32_t hash = slotHash(slot);
    if (r.version < 1 || r.version > kVersion || hash == 0 || r.hash != hash || r.name[0] == '\0' ||
        std::memchr(r.name, 0, kNameBytes) == nullptr)
        return "wander";
    return r.name;
}

// Sets the slot's record to `name`, bound to the slot's image now in the card file.
inline bool store(std::vector<Record>& records, int slot, const std::string& name) {
    Record& r = records[static_cast<std::size_t>(slot)];
    r = Record{};
    if (name.size() >= kNameBytes)
        return false;
    r.hash = slotHash(slot);
    if (r.hash == 0)
        return false;
    r.magic = kMagic;
    r.version = kVersion;
    std::memcpy(r.name, name.c_str(), name.size() + 1);
    r.riderLook = lookCode(::kernel::riderLookChoice());
    r.monoKills = achievements::monoKills();
    return writeFile(records);
}

// The slot's record's Mono kills when the record is bound to the save in the card file; else none.
inline std::uint32_t boundMonoKills(const std::vector<Record>& records, int slot) {
    if (!hasRecord(records, slot))
        return 0;
    const Record& r = records[static_cast<std::size_t>(slot)];
    return r.version >= 2 && r.version <= kVersion && r.hash != 0 && r.hash == slotHash(slot) ? r.monoKills : 0;
}

// The slot's rider look when its record is a version 3 one bound to the save in the card file; else Journey.
inline std::string boundRiderLook(const std::vector<Record>& records, int slot) {
    if (!hasRecord(records, slot))
        return {};
    const Record& r = records[static_cast<std::size_t>(slot)];
    return r.version == kVersion && r.hash != 0 && r.hash == slotHash(slot) ? lookName(r.riderLook) : std::string();
}

// ---- the mods a save was made with ----

inline std::filesystem::path modsPath() {
    return saveDir() / "save_mods.txt";
}

using ModsLine = saveMods::Line;  // bound to its save by the image hash
inline void readMods(std::vector<ModsLine>& out) {
    std::ifstream in(modsPath(), std::ios::binary);
    out = saveMods::read(in, kSlots);
}
inline bool writeMods(const std::vector<ModsLine>& lines) {
    const std::filesystem::path path = modsPath();
    std::filesystem::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        saveMods::write(out, lines);
        if (!out)
            return false;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}

// The slot's line when it is bound to the save in the card file; else an empty one.
inline ModsLine boundMods(const std::vector<ModsLine>& lines, int slot) {
    if (!valid(slot))
        return {};
    const ModsLine& l = lines[static_cast<std::size_t>(slot)];
    return l.hash != 0 && l.hash == slotHash(slot) ? l : ModsLine{};
}

inline std::vector<std::string> missingMods(const std::vector<std::string>& saved) {
    return saveMods::missing(saved, ::kernel::platform::modsInForceList());
}

// The mods of the save now in `slot`, as the player reads them.
inline std::vector<saveMods::Row> modRows(int slot) {
    std::vector<ModsLine> lines;
    readMods(lines);
    const ModsLine saved = boundMods(lines, slot);
    if (saved.mods.empty())
        return {};
    const std::vector<std::string> now = ::kernel::platform::modsInForceList();
    std::vector<saveMods::Installed> installed;
    for (const ::kernel::platform::ModStatus& m : ::kernel::platform::modsStatus())
        installed.push_back(
            {m.id, m.version, m.name, std::find(now.begin(), now.end(), m.id + " " + m.version) != now.end()});
    return saveMods::rows(saved, installed);
}

// ---- the mods' own saved state (mod.save_state) ----

// mod_state_<slot>.txt: the image hash it is bound to, then per mod its id, the JSON's length and the JSON.
inline std::filesystem::path statePath(int slot) {
    return saveDir() / ("mod_state_" + std::to_string(slot) + ".txt");
}
inline bool writeState(int slot, std::uint32_t hash, const std::map<std::string, std::string>& states) {
    const std::filesystem::path path = statePath(slot);
    std::error_code ec;
    if (states.empty() || hash == 0) {
        std::filesystem::remove(path, ec);
        return true;
    }
    std::filesystem::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        char head[32];
        std::snprintf(head, sizeof head, "aom-mod-state 1 %08x\n", hash);
        out << "# The mods' own saved state for save file " << slot + 1 << ", bound to that save.\n" << head;
        for (const auto& kv : states)
            out << kv.first << " " << kv.second.size() << "\n" << kv.second << "\n";
        if (!out)
            return false;
    }
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}
// The states bound to the save now in `slot`; false (none) when the file is missing, malformed or bound elsewhere.
inline bool readState(int slot, std::map<std::string, std::string>& out) {
    out.clear();
    std::ifstream in(statePath(slot), std::ios::binary);
    std::string line;
    unsigned hash = 0;
    while (std::getline(in, line) && !line.empty() && line[0] == '#') {
    }
    if (!in || std::sscanf(line.c_str(), "aom-mod-state 1 %x", &hash) != 1 || hash == 0 || hash != slotHash(slot))
        return false;
    while (std::getline(in, line)) {
        const std::size_t sp = line.rfind(' ');
        if (sp == std::string::npos || sp == 0)
            return false;
        const std::string id = line.substr(0, sp);
        const std::uint64_t n = std::strtoull(line.c_str() + sp + 1, nullptr, 10);
        if (n > (1u << 20))
            return false;
        std::string text(static_cast<std::size_t>(n), '\0');
        if (!in.read(text.data(), static_cast<std::streamsize>(n)))
            return false;
        in.ignore(1);
        out[id] = std::move(text);
    }
    return true;
}

}  // namespace saveCharacter

// The character a save on the current page belongs to (saveCharacter::resolve). Reads the host file, and the slot's
// image when it has a record.
// Name invented: not in the binary
inline std::string saveCharacterOf(int slot) {
    namespace D = saveCharacter;
    std::vector<D::Record> records;
    D::readFile(records);
    return D::resolve(records, slot);
}

// The load and save lists' characters, one per file (empty: no save there), read again when the ten file records
// change (the list refilled, a page switch, a delete). names: the list names them; never in a co-op session, with no
// character installed and no save of another character. show: it names them or marks a save.
struct SaveCharacterList {
    std::uint32_t key = 0;
    bool show = false;
    bool names = false;
    std::string name[saveCharacter::kSlots];
    int mods[saveCharacter::kSlots] = {};  // a save made with mods on: 1, 2 when one of them is not in force now
};
// Name invented: not in the binary
inline SaveCharacterList& saveCharacterList() {
    static SaveCharacterList l;
    return l;
}

// `work`: the card menus' work block, the ten 0x98-byte file records at +0x110.
// Name invented: not in the binary
inline void saveCharacterListUpdate(std::uint32_t work) {
    namespace D = saveCharacter;
    SaveCharacterList& l = saveCharacterList();
    const bool coop = ::kernel::platform::coopSession();
    const std::uint8_t* const files = reinterpret_cast<const std::uint8_t*>(
        ::kernel::ps2mem::ps2ptr<MemoryCardWork>(work)->mainDataInfo.mcGameDataD8);
    std::uint32_t key = 2166136261u ^ static_cast<std::uint32_t>(::kernel::mcHostPage()) ^ (coop ? 0x100u : 0u);
    for (std::size_t i = 0; i < D::kSlots * 0x98u; ++i)
        key = (key ^ files[i]) * 16777619u;
    for (const unsigned char c : D::inForce())
        key = (key ^ c) * 16777619u;
    for (const std::string& m : ::kernel::platform::modsInForceList())
        for (const unsigned char c : m)
            key = (key ^ c) * 16777619u;
    if (key == l.key)
        return;
    l.key = key;
    std::vector<D::Record> records;
    D::readFile(records);
    std::vector<D::ModsLine> mods;
    D::readMods(mods);
    bool other = false, missing = false;
    for (int i = 0; i < D::kSlots; ++i) {
        const std::uint32_t rec = work + 0x110u + static_cast<std::uint32_t>(i) * 0x98u;
        const bool used = ::kernel::ps2mem::ps2ptr<const ::manager::McGameData>(rec)->valid == 1;
        l.name[i] = used && !coop ? D::resolve(records, i) : std::string();
        other = other || (!l.name[i].empty() && l.name[i] != "wander");
        const std::vector<std::string> saved = used ? D::boundMods(mods, i).mods : std::vector<std::string>{};
        l.mods[i] = saved.empty() ? 0 : D::missingMods(saved).empty() ? 1 : 2;
        missing = missing || l.mods[i] == 2;
    }
    l.names = !coop && (other || characterChoices().size() > 1);
    l.show = l.names || missing;
    for (int i = 0; i < D::kSlots; ++i)
        if (l.mods[i] != 0)
            SDL_Log("[save-mods] list: file %d %s", i + 1, l.mods[i] == 1 ? "has its mods on" : "marked Mods missing");
}

// A load read `slot`: the character to play it as, for titleCharacterReloadPlayer. Empty while none is waiting.
// Name invented: not in the binary
inline std::string& saveCharacterPending() {
    static std::string s;
    return s;
}

// After gStatMcSave wrote `slot` (result 0): the character in force and the save's Mono kills, bound to the image the
// save just wrote. Written with no character installed too, or a Wander save made now would count as an older save
// and take whichever character is in force later. A co-op session writes it too, on its own card, for the Mono kills
// alone: nothing reads a name there.
// Name invented: not in the binary
inline void saveCharacterWrite(std::int32_t slot) {
    namespace D = saveCharacter;
    if (!D::valid(slot))
        return;
    const std::string name = D::inForce();
    std::vector<D::Record> records;
    D::readFile(records);
    const bool ok = D::store(records, slot, name);
    SDL_Log("[save-character] write slot=%d %s look=%u hash=0x%08x%s", static_cast<int>(slot), name.c_str(),
            records[static_cast<std::size_t>(slot)].riderLook, records[static_cast<std::size_t>(slot)].hash,
            ok ? "" : " (not written)");
    std::vector<D::ModsLine> mods;
    D::readMods(mods);
    D::ModsLine& line = mods[static_cast<std::size_t>(slot)];
    const bool had = !line.mods.empty();
    line.mods = ::kernel::platform::modsInForceList();
    line.names.clear();
    for (const ::kernel::platform::ModStatus& m : ::kernel::platform::modsStatus())
        line.names[m.id] = m.name;
    line.hash = line.mods.empty() ? 0 : D::slotHash(slot);
    if (had || !line.mods.empty()) {
        const bool wrote = D::writeMods(mods);
        SDL_Log("[save-mods] write slot=%d with %zu mod(s)%s", static_cast<int>(slot), line.mods.size(),
                wrote ? "" : " (not written)");
    }
    // Every state the game holds, a mod's that is off now included: what the load brought keeps going with the save.
    const std::map<std::string, std::string> states = ::kernel::platform::modStateAll();
    const std::uint32_t stateHash = states.empty() ? 0u : D::slotHash(slot);
    const bool stateOk = D::writeState(slot, stateHash, states);
    if (!states.empty())
        SDL_Log("[mod-state] write slot=%d with %zu mod state(s) hash=0x%08x%s", static_cast<int>(slot), states.size(),
                stateHash, stateOk ? "" : " (not written)");
}

// A delete of `slot` finished.
// Name invented: not in the binary
inline void saveCharacterClear(std::int32_t slot) {
    namespace D = saveCharacter;
    if (!D::valid(slot))
        return;
    D::writeState(slot, 0, {});
    std::error_code ec;
    if (!std::filesystem::is_regular_file(D::recordPath(), ec))
        return;
    std::vector<D::Record> records;
    D::readFile(records);
    records[static_cast<std::size_t>(slot)] = D::Record{};
    const bool ok = D::writeFile(records);
    SDL_Log("[save-character] cleared slot=%d%s", static_cast<int>(slot), ok ? "" : " (not written)");
    std::vector<D::ModsLine> mods;
    D::readMods(mods);
    if (!mods[static_cast<std::size_t>(slot)].mods.empty()) {
        mods[static_cast<std::size_t>(slot)] = D::ModsLine{};
        D::writeMods(mods);
    }
}

// After gStatMcLoad read `slot` (result 0): the save's Mono kills; outside a co-op session, the character the save
// belongs to waits for titleCharacterReloadPlayer. A save with no record is fixed to the character in force at this
// first load; with no character installed nothing is decided, so a save played as one that was removed keeps no
// record until it is back.
// Name invented: not in the binary
inline void saveCharacterLoaded(std::int32_t slot) {
    namespace D = saveCharacter;
    if (!D::valid(slot))
        return;
    std::vector<D::Record> records;
    D::readFile(records);
    {
        std::vector<D::ModsLine> mods;
        D::readMods(mods);
        const std::vector<std::string> saved = D::boundMods(mods, slot).mods;
        if (!saved.empty()) {
            std::string missing;
            for (const std::string& m : D::missingMods(saved))
                missing += (missing.empty() ? "" : ", ") + m;
            SDL_Log("[save-mods] load slot=%d was saved with %zu mod(s)%s%s", static_cast<int>(slot), saved.size(),
                    missing.empty() ? ", all in force" : "; not in force now: ", missing.c_str());
        }
    }
    {
        std::map<std::string, std::string> states;
        D::readState(slot, states);
        ::kernel::platform::modStateReplace(states, ("load slot=" + std::to_string(slot)).c_str());
    }
    achievements::monoKills() = D::boundMonoKills(records, slot);
    ::kernel::riderLookChoice() = D::boundRiderLook(records, slot);
    ::kernel::skinsCacheEnsure(::kernel::riderLook());
    if (::kernel::skinsOn() && !::kernel::riderLookChoice().empty())
        SDL_Log("[skins] load slot=%d plays the %s look", static_cast<int>(slot), ::kernel::riderLookChoice().c_str());
    if (::kernel::platform::coopSession())
        return;
    const std::string name = D::resolve(records, slot);
    saveCharacterPending() = name;
    const bool characters = characterChoices().size() > 1;
    const bool fix = characters && !D::hasRecord(records, slot);
    const bool ok = fix && D::store(records, slot, name);
    if (characters || name != "wander")
        SDL_Log("[save-character] load slot=%d plays as %s%s", static_cast<int>(slot), name.c_str(),
                !fix ? ""
                : ok ? " (no record: fixed now)"
                     : " (no record: not written)");
}

}  // namespace gamecore
