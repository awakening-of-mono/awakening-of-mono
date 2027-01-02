#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <istream>
#include <memory>
#include <mutex>
#include <streambuf>
#include <string>
#include <system_error>
#include <vector>

#include "../platform/data_location_backend.h"
#include "../platform/settings_backend.h"
#include "../debug/freeze_watch.h"
#include "disc_path_case_backend.h"
#include "mod_groups_backend.h"

namespace kernel {

inline void nicoSeek(std::FILE* fp, uint64_t pos) {
#ifdef _WIN32
    _fseeki64(fp, static_cast<int64_t>(pos), SEEK_SET);
#else
    fseeko(fp, static_cast<off_t>(pos), SEEK_SET);
#endif
}

// A UTF-8 path opened for reading: the narrow fopen takes the ANSI code page on Windows, and the import's
// folder can be anywhere under the user's name.
inline std::FILE* nicoOpenRead(const std::string& utf8) {
#ifdef _WIN32
    const std::filesystem::path p(std::u8string(utf8.begin(), utf8.end()));
    return _wfopen(p.c_str(), L"rb");
#else
    return std::fopen(utf8.c_str(), "rb");
#endif
}

inline uint64_t nicoFileSize(std::FILE* fp) {
#ifdef _WIN32
    _fseeki64(fp, 0, SEEK_END);
    return static_cast<uint64_t>(_ftelli64(fp));
#else
    fseeko(fp, 0, SEEK_END);
    return static_cast<uint64_t>(ftello(fp));
#endif
}

// The disc's NICO.DAT as the one span the game reads by LSN. The retail disc stores it as NICO.DAT,
// XAB, XAC, ... on consecutive LSNs (an ISO9660 file stops at 4 GB).
// Each part starts on the sector after the last.
struct NicoDisc {
    struct Part {
        std::string path;
        uint64_t start = 0, size = 0;
        std::FILE* fp = nullptr;
    };
    std::vector<Part> parts;
    std::string path;
    std::string bootElf;  // SYSTEM.CNF BOOT2, e.g. SCES_533.26 (retail PAL) or SCPS_150.97 (preview)
    uint64_t total = 0;
    std::mutex mu;

    void close() {
        for (auto& p : parts)
            if (p.fp)
                std::fclose(p.fp);
        parts.clear();
        path.clear();
        bootElf.clear();
        total = 0;
    }

    bool open(const std::string& nico) {
        std::lock_guard<std::mutex> lock(mu);
        close();
        std::FILE* fp = nicoOpenRead(nico);
        if (!fp)
            return false;
        path = nico;
        const size_t cut = nico.find_last_of("/\\");
        const std::string dir = cut == std::string::npos ? std::string() : nico.substr(0, cut + 1);
        parts.push_back({nico, 0, nicoFileSize(fp), fp});
        for (char c = 'B'; c <= 'Z'; ++c) {
            const std::string next = discHostPath(dir + "XA" + c);
            std::FILE* f = nicoOpenRead(next);
            if (!f)
                break;
            const uint64_t start = (parts.back().start + parts.back().size + 2047) / 2048 * 2048;
            parts.push_back({next, start, nicoFileSize(f), f});
        }
        total = parts.back().start + parts.back().size;
        readBootElf(discHostPath(dir + "SYSTEM.CNF"));
        const char* build = bootElf == "SCES_533.26" ? "retail PAL" : bootElf == "SCPS_150.97" ? "preview" : "unknown";
        std::fprintf(stderr, "[disc] %s (%s): %s in %zu part(s), %llu bytes\n",
                     bootElf.empty() ? "no SYSTEM.CNF" : bootElf.c_str(), build, nico.c_str(), parts.size(),
                     static_cast<unsigned long long>(total));
        std::fflush(stderr);
        return true;
    }

    void readBootElf(const std::string& cnf) {
        std::ifstream f(std::filesystem::path(std::u8string(cnf.begin(), cnf.end())), std::ios::binary);
        std::string line;
        while (std::getline(f, line)) {
            if (line.compare(0, 5, "BOOT2") != 0)
                continue;
            const size_t a = line.find_last_of("\\:");
            const size_t b = line.find(';', a == std::string::npos ? 0 : a);
            if (a != std::string::npos)
                bootElf = line.substr(a + 1, b == std::string::npos ? std::string::npos : b - a - 1);
            while (!bootElf.empty() && (bootElf.back() == '\r' || bootElf.back() == ' '))
                bootElf.pop_back();
            return;
        }
    }

    bool covers(const std::string& p) const {
        if (path.empty())
            return false;
        if (p == path)
            return true;
        std::error_code ec;
        return std::filesystem::equivalent(p, path, ec) && !ec;
    }

    uint64_t size() const { return total; }

    // Bytes [off, off+n) of the span; returns the count read (short only at its end).
    size_t read(uint64_t off, void* dst, size_t n) {
        std::lock_guard<std::mutex> lock(mu);
        uint8_t* d = static_cast<uint8_t*>(dst);
        size_t done = 0;
        size_t i = 0;
        while (done < n) {
            const uint64_t p = off + done;
            if (p >= total)
                break;
            while (i + 1 < parts.size() && parts[i + 1].start <= p)
                ++i;
            const Part& part = parts[i];
            const uint64_t end = part.start + part.size;
            size_t chunk;
            if (p < part.start || p >= end) {
                const uint64_t gapEnd = i + 1 < parts.size() ? parts[i + 1].start : total;
                chunk = static_cast<size_t>(std::min<uint64_t>(n - done, gapEnd - p));
                std::memset(d + done, 0, chunk);
            } else {
                chunk = static_cast<size_t>(std::min<uint64_t>(n - done, end - p));
                nicoSeek(part.fp, p - part.start);
                const size_t got = std::fread(d + done, 1, chunk, part.fp);
                ::kernel::debug::freezeProgress();
                if (got < chunk) {
                    done += got;
                    break;
                }
            }
            done += chunk;
        }
        return done;
    }
};

inline NicoDisc& nicoDisc() {
    static NicoDisc d;
    return d;
}

// The virtual disc with some groups' (sector, size) pairs repointed at host blobs appended past the
// disc's end, one per slot. Inactive, it is the disc itself. A slot is a normal group of the "stage"
// record (0..grpCnt-1, the players' 99-115 among them) or a tex group (0..texGrpCnt-1, the altar's
// 114), whose row holds one pair per disc language. Slots come from --stage-file and player_character.
struct NicoOverlay {
    // sheetFsLoadSegmentIndex reads a tex segment's pair from a 40-byte row at the language code in
    // force, which the first-start screen can still change after configure(). The five copies differ
    // (tex 114: localised menu text), so a slot names one language or repoints all five.
    static constexpr uint32_t kTexLanguages = 5;
    struct Slot {
        bool tex = false;
        int group = 0;
        std::string blobPath;
        std::FILE* fp = nullptr;
        uint64_t blobSize = 0;
        uint32_t sector = 0;
        std::vector<uint32_t> pairOffsets;  // byte offsets of the slot's (sector, size) pairs in the header
        uint8_t pair[8] = {};
        int lang = 0;  // a tex slot's disc language, 1..5; 0: all five
        std::string label() const {
            return (tex ? "tex " : "group ") + std::to_string(group) + (lang ? "." + std::to_string(lang) : "");
        }
        bool character = false;  // from player_character's folder (switchCharacter replaces these)
        bool coopPack = false;   // co-op P2's character pack (setCoopPack replaces it)
        bool skin = false;       // the rider look's player groups (setSkin replaces these)
        std::shared_ptr<const std::vector<std::uint8_t>> mem;  // a blob built in memory (mod groups, the root)
        // A mod's replacement: the disc's own pair for the group (one language's, for a tex group), and whether the
        // load in progress reads the disc's group instead (mod_group_fit_backend.h refused the replacement).
        bool modReplacement = false;
        std::string mod;
        uint32_t discPair[2] = {};
        bool fallback = false;
        uint64_t base() const { return static_cast<uint64_t>(sector) * 2048; }
        uint64_t end() const { return base() + blobSize; }
    };
    bool active = false;
    bool haveHeader = false;
    uint64_t nicoSize = 0;
    std::vector<Slot> slots;  // ascending sector order, each blob on the sector after the last
    uint32_t count = 0, grpCnt = 0, texGrpCnt = 0;
    // Mod asset groups (mod_groups_backend.h): new groups grpCnt.. on new stage segments count.., which the virtual
    // header lists; the root group's SH_StageDataDEFAULT gains a row for each. The disc's own groups are untouched.
    struct ModGroup {
        std::string mod, name, source;
        int segment = -1, group = -1;
        std::shared_ptr<const std::vector<std::uint8_t>> blob;
        bool tex = false;    // a replacement of language texture group `group`
        unsigned langs = 0;  // tex: the disc languages it takes, bit l-1 for language l
    };
    std::vector<ModGroup> modGroups;
    // Mods' replacements of disc groups (mod.json "replace_groups"), `group` the disc group: a slot each, placed before
    // a character's, so a character's slot on the same group wins.
    std::vector<ModGroup> modReplacements;
    std::vector<std::pair<std::string, std::string>> modProblems;  // (mod, why its replacement is not in place)
    std::uint32_t extraGroups = 0;                                 // mod groups the virtual header adds
    std::uint32_t rawCount = 0, rawGrpCnt = 0;                     // the disc header's own counts
    std::vector<std::uint8_t> vheader;  // the virtual header, served in place of the disc's first bytes
    std::string character;              // the character whose slots are in force; empty: Wander
    std::filesystem::path skinFolder;   // the rider look whose slots are in force; empty: the story's
    mutable std::recursive_mutex mu;

    uint64_t size() const {
        std::lock_guard<std::recursive_mutex> lock(mu);
        return active ? slots.back().end() : nicoDisc().size();
    }

    // The character whose slots are in force; empty: Wander.
    std::string characterName() const {
        std::lock_guard<std::recursive_mutex> lock(mu);
        return character;
    }

    // Player 1 is a converted character (Wander's sessions keep the disc's Mono, on the altar, as she is).
    bool characterInForce() const {
        std::lock_guard<std::recursive_mutex> lock(mu);
        return !character.empty();
    }

    // A converted character plays: the one in force, or co-op P2's from the P2 pack (a co-op session only).
    bool convertedCharacterInPlay() const {
        std::lock_guard<std::recursive_mutex> lock(mu);
        if (!character.empty())
            return true;
        for (const Slot& s : slots)
            if (s.coopPack)
                return true;
        return false;
    }

    static std::FILE* openPath(const std::filesystem::path& p) {
#ifdef _WIN32
        return _wfopen(p.c_str(), L"rb");
#else
        return std::fopen(p.c_str(), "rb");
#endif
    }
    static std::filesystem::path u8p(const std::string& s) {
        return std::filesystem::path(std::u8string(s.begin(), s.end()));
    }
    static std::string u8s(const std::filesystem::path& p) {
        const std::u8string s = p.u8string();
        return std::string(s.begin(), s.end());
    }

    // Header layout as patch_nico_overlay.py's pair_offset: u32 count @0x2E, int16 table[count] @0x32,
    // then u32 grpCnt, u32 texGrpCnt, the pairs.
    bool readHeader() {
        NicoDisc& disc = nicoDisc();
        uint8_t header[0x32] = {};
        if (disc.read(0, header, sizeof header) != sizeof header)
            return false;
        std::memcpy(&rawCount, header + 0x2E, 4);
        uint32_t cnt[2] = {};
        if (disc.read(0x32 + 2ull * rawCount, cnt, sizeof cnt) != sizeof cnt)
            return false;
        rawGrpCnt = cnt[0];
        count = rawCount + extraGroups;
        grpCnt = rawGrpCnt + extraGroups;
        texGrpCnt = cnt[1];
        return true;
    }

    // The slot for normal group `group` (tex group with `tex`, language `lang` or all five at 0), or an
    // empty string when added; else why it cannot be one.
    std::string checkSlot(bool tex, int group, int lang, const std::filesystem::path& blob, std::vector<Slot>& into,
                          uint64_t& next) {
        const uint32_t limit = tex ? texGrpCnt : grpCnt;
        Slot s;
        s.tex = tex;
        s.group = group;
        s.lang = lang;
        if (group < 0 || static_cast<uint32_t>(group) >= limit)
            return s.label() + " is past the record (" + std::to_string(limit) + ")";
        if (lang < 0 || lang > static_cast<int>(kTexLanguages) || (lang && !tex))
            return s.label() + " names no disc language";
        for (const Slot& o : into)
            if (o.tex == tex && o.group == group && (!o.lang || !lang || o.lang == lang))
                return s.label() + " overlaps " + o.label();
        std::FILE* fp = openPath(blob);
        if (!fp)
            return "cannot open " + u8s(blob);
        s.blobPath = u8s(blob);
        s.fp = fp;
        s.blobSize = nicoFileSize(fp);
        if (s.blobSize == 0 || s.blobSize > 0xFFFFFFFFull) {
            std::fclose(fp);
            return s.blobPath + " is empty or past 4 GB";
        }
        s.sector = static_cast<uint32_t>((next + 2047) / 2048);
        const uint32_t pairs = 0x32 + 2 * count + 8;
        if (!tex)
            s.pairOffsets.push_back(pairs + 8 * static_cast<uint32_t>(group));
        else
            for (uint32_t k = 0; k < kTexLanguages; ++k)
                if (!lang || k + 1 == static_cast<uint32_t>(lang))
                    s.pairOffsets.push_back(pairs + 8 * grpCnt + 8 * kTexLanguages * static_cast<uint32_t>(group) +
                                            8 * k);
        const uint32_t sz = static_cast<uint32_t>(s.blobSize);
        std::memcpy(s.pair, &s.sector, 4);
        std::memcpy(s.pair + 4, &sz, 4);
        next = s.end();
        into.push_back(std::move(s));
        return {};
    }

    // AOM_CHARACTERS_DIR (the environment only) names another folder: the gates point it at none.
    static std::filesystem::path charactersDir() {
        const char* env = std::getenv("AOM_CHARACTERS_DIR");
        if (env && *env)
            return u8p(env);
        return ::kernel::platform::dataRoot() / "characters";
    }

    // A character's folder, or empty for wander: a name in the data location's characters, or a path.
    static std::filesystem::path characterFolder(const std::string& name) {
        if (name.empty() || name == "wander")
            return {};
        const std::filesystem::path p = u8p(name);
        return p.is_absolute() ? p : charactersDir() / p;
    }
    static std::string characterSetting() {
        const char* v = ::kernel::platform::setting("AOM_PLAYER_CHARACTER");
        return (v && std::strcmp(v, "wander") != 0) ? std::string(v) : std::string();
    }

    // The folders in the data location's characters that hold an overlay.txt, by name. Read anew on every call:
    // a character can be installed while the game runs.
    static std::vector<std::string> installedCharacters() {
        std::vector<std::string> out;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(charactersDir(), ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code fe;
            if (it->is_directory(fe) && std::filesystem::is_regular_file(it->path() / "overlay.txt", fe)) {
                const std::string name = u8s(it->path().filename());
                if (name != "wander")
                    out.push_back(name);
            }
        }
        std::sort(out.begin(), out.end());
        return out;
    }

    // <folder>/overlay.txt: one "group = blob", "tex group = blob" or "tex group.language = blob" per
    // line, the blob relative to the folder; "#" starts a comment. Every slot is taken or none: a
    // character half applied is not one the converter made.
    bool addCharacter(const std::filesystem::path& folder, uint64_t& next, bool skin = false) {
        const std::filesystem::path manifest = folder / "overlay.txt";
        std::ifstream in(manifest, std::ios::binary);
        if (!in) {
            std::fprintf(stderr, "[character] no %s: the original character\n", u8s(manifest).c_str());
            return false;
        }
        std::vector<Slot> taken;
        std::string line, why;
        uint64_t at = next;
        for (int n = 1; why.empty() && std::getline(in, line); ++n) {
            std::string blob;
            const std::string key = ::kernel::platform::SettingsBackend::lineKey(line, &blob);
            if (key.empty())
                continue;
            const bool tex = key.compare(0, 4, "tex ") == 0;
            const char* num = key.c_str() + (tex ? 4 : 0);
            while (*num == ' ')
                ++num;
            char* stop = nullptr;
            const std::int32_t group = static_cast<std::int32_t>(std::strtol(num, &stop, 10));
            std::int32_t lang = 0;
            if (tex && stop != num && *stop == '.') {
                const char* l = stop + 1;
                lang = static_cast<std::int32_t>(std::strtol(l, &stop, 10));
                if (stop == l)
                    lang = -1;
            }
            if (stop == num || *stop || blob.empty() || lang < 0)
                why = "line " + std::to_string(n) + " is not \"group = blob\" or \"tex group[.language] = blob\"";
            else
                why = checkSlot(tex, static_cast<int>(group), static_cast<int>(lang), folder / u8p(blob), taken, at);
        }
        if (why.empty() && taken.empty())
            why = "it lists no group";
        if (!why.empty()) {
            for (Slot& s : taken)
                std::fclose(s.fp);
            std::fprintf(stderr, "[character] %s: %s; the original character\n", u8s(manifest).c_str(), why.c_str());
            return false;
        }
        for (Slot& s : taken) {
            s.character = !skin;
            s.skin = skin;
            slots.push_back(std::move(s));
        }
        next = at;
        std::fprintf(stderr, "[character] %s: %zu group(s)\n", u8s(manifest).c_str(), taken.size());
        return true;
    }

    void logSlots() const {
        for (const Slot& s : slots)
            std::fprintf(stderr, "[overlay] %s -> %s at sector %u size %llu (%zu pair(s) from @0x%x)\n",
                         s.blobPath.c_str(), s.label().c_str(), s.sector, static_cast<unsigned long long>(s.blobSize),
                         s.pairOffsets.size(), s.pairOffsets.front());
        std::fflush(stderr);
    }

    // Puts `name`'s slots (empty or "wander": none) in place of the character slots in force, at once: a
    // read after this returns the new character's bytes and pairs. Returns the header offsets of every
    // (sector, size) pair the switch changed, old and new, for the copies of the header already in memory.
    std::vector<uint32_t> switchCharacter(const std::string& name) {
        std::lock_guard<std::recursive_mutex> lock(mu);
        std::vector<uint32_t> changed;
        const std::string want = name == "wander" ? std::string() : name;
        if (want == character || nicoDisc().path.empty())
            return changed;
        if (!haveHeader) {
            haveHeader = readHeader();
            nicoSize = nicoDisc().size();
        }
        if (!haveHeader)
            return changed;
        // A rider look's slots are the old character's and lie on the groups a character takes.
        for (auto it = slots.begin(); it != slots.end();) {
            if (!it->character && !it->skin) {
                ++it;
                continue;
            }
            changed.insert(changed.end(), it->pairOffsets.begin(), it->pairOffsets.end());
            std::fclose(it->fp);
            it = slots.erase(it);
        }
        skinFolder.clear();
        character.clear();
        uint64_t next = slots.empty() ? nicoSize : slots.back().end();
        if (!want.empty() && addCharacter(characterFolder(want), next)) {
            character = want;
            for (const Slot& s : slots)
                if (s.character)
                    changed.insert(changed.end(), s.pairOffsets.begin(), s.pairOffsets.end());
        }
        active = !slots.empty();
        std::sort(changed.begin(), changed.end());
        changed.erase(std::unique(changed.begin(), changed.end()), changed.end());
        std::fprintf(stderr, "[character] now %s\n", character.empty() ? "wander" : character.c_str());
        logSlots();
        return changed;
    }

    // skins: puts the rider look in `folder` (its overlay.txt, as a character's; made for the character in force) in
    // place of the one in force, or takes it away with an empty path, at once. Its slots lie over the character's
    // slots on the same groups, which stay; switchCharacter takes them away with the character. Returns the header
    // offsets of the pairs it changed, as switchCharacter does.
    std::vector<uint32_t> setSkin(const std::filesystem::path& folder) {
        std::lock_guard<std::recursive_mutex> lock(mu);
        std::vector<uint32_t> changed;
        const std::filesystem::path& want = folder;
        if (want == skinFolder || nicoDisc().path.empty())
            return changed;
        if (!haveHeader) {
            haveHeader = readHeader();
            nicoSize = nicoDisc().size();
        }
        if (!haveHeader)
            return changed;
        for (auto it = slots.begin(); it != slots.end();) {
            if (!it->skin) {
                ++it;
                continue;
            }
            changed.insert(changed.end(), it->pairOffsets.begin(), it->pairOffsets.end());
            std::fclose(it->fp);
            it = slots.erase(it);
        }
        skinFolder.clear();
        uint64_t next = slots.empty() ? nicoSize : slots.back().end();
        if (!want.empty() && addCharacter(want, next, true)) {
            skinFolder = want;
            for (const Slot& s : slots)
                if (s.skin)
                    changed.insert(changed.end(), s.pairOffsets.begin(), s.pairOffsets.end());
        }
        active = !slots.empty();
        std::sort(changed.begin(), changed.end());
        changed.erase(std::unique(changed.begin(), changed.end()), changed.end());
        std::fprintf(stderr, "[skins] rider look now %s\n", skinFolder.empty() ? "story" : u8s(skinFolder).c_str());
        logSlots();
        return changed;
    }

    // Co-op (setting coop): puts the P2 character pack `blob` in normal group `group` (the borrowed stage's), or
    // takes it away with an empty path, at once; the packs of other groups stay (skins: the parts pack's group).
    // Returns the header offsets of the pairs it changed, as switchCharacter does.
    std::vector<uint32_t> setCoopPack(int group, const std::filesystem::path& blob) {
        std::lock_guard<std::recursive_mutex> lock(mu);
        std::vector<uint32_t> changed;
        if (nicoDisc().path.empty())
            return changed;
        if (!haveHeader) {
            haveHeader = readHeader();
            nicoSize = nicoDisc().size();
        }
        if (!haveHeader)
            return changed;
        for (auto it = slots.begin(); it != slots.end();) {
            if (!it->coopPack || it->group != group) {
                ++it;
                continue;
            }
            changed.insert(changed.end(), it->pairOffsets.begin(), it->pairOffsets.end());
            std::fclose(it->fp);
            it = slots.erase(it);
        }
        if (!blob.empty()) {
            std::vector<Slot> taken;
            uint64_t next = slots.empty() ? nicoSize : slots.back().end();
            std::string why;
            for (const Slot& s : slots)
                if (!s.tex && s.group == group)
                    why = "group " + std::to_string(group) + " is " + s.blobPath + "'s";
            if (why.empty())
                why = checkSlot(false, group, 0, blob, taken, next);
            if (why.empty()) {
                taken.front().coopPack = true;
                changed.insert(changed.end(), taken.front().pairOffsets.begin(), taken.front().pairOffsets.end());
                slots.push_back(std::move(taken.front()));
            } else {
                std::fprintf(stderr, "[coop-pack] %s not in place: %s\n", u8s(blob).c_str(), why.c_str());
            }
        }
        active = !slots.empty();
        std::sort(changed.begin(), changed.end());
        changed.erase(std::unique(changed.begin(), changed.end()), changed.end());
        logSlots();
        return changed;
    }

    // The header's (sector, size) pairs: those of the normal groups, then a 40-byte row per tex group.
    uint32_t pairsOffset() const { return 0x32 + 2 * count + 8; }
    // The same on the disc's own header, for a read that bypasses the overlay.
    uint32_t discPairsOffset() const { return 0x32 + 2 * rawCount + 8; }

    // A slot over a blob in memory, as checkSlot's over a file.
    std::string checkMemSlot(int group, std::vector<uint32_t> pairOffsets,
                             std::shared_ptr<const std::vector<std::uint8_t>> blob, const std::string& label,
                             uint64_t& next) {
        if (!blob || blob->empty() || blob->size() > 0xFFFFFFFFull)
            return label + " is empty or past 4 GB";
        Slot s;
        s.group = group;
        s.blobPath = label;
        s.mem = std::move(blob);
        s.blobSize = s.mem->size();
        s.sector = static_cast<uint32_t>((next + 2047) / 2048);
        s.pairOffsets = std::move(pairOffsets);
        const uint32_t sz = static_cast<uint32_t>(s.blobSize);
        std::memcpy(s.pair, &s.sector, 4);
        std::memcpy(s.pair + 4, &sz, 4);
        next = s.end();
        slots.push_back(std::move(s));
        return {};
    }

    // Mods, before configure: the asset groups to add, each a packed group blob. Applied at startup only.
    void setModGroups(std::vector<ModGroup> groups) {
        std::lock_guard<std::recursive_mutex> lock(mu);
        if (!active)
            modGroups = std::move(groups);
    }

    // Mods, before configure: the disc groups to replace, one per group. Applied at startup only.
    void setModReplacements(std::vector<ModGroup> groups) {
        std::lock_guard<std::recursive_mutex> lock(mu);
        if (!active)
            modReplacements = std::move(groups);
    }

    // A replacement's name for the log and the Mods window: "group 102", "language texture group 114 (languages 1,2)".
    static std::string modReplacementWhat(const ModGroup& g) {
        if (!g.tex)
            return "group " + std::to_string(g.group);
        std::string l;
        for (uint32_t k = 0; k < kTexLanguages; ++k)
            if (g.langs & (1u << k))
                l += (l.empty() ? "" : ",") + std::to_string(k + 1);
        return "language texture group " + std::to_string(g.group) + " (language" + (l.size() > 1 ? "s " : " ") + l +
               ")";
    }

    // One slot per mod replacement whose group the disc has; the rest are logged and dropped.
    void placeModReplacements(uint64_t& next) {
        std::vector<ModGroup> placed;
        const uint32_t pairs = pairsOffset();
        for (ModGroup& g : modReplacements) {
            const std::string what = modReplacementWhat(g);
            const std::string label = "mod group " + g.mod + "/" + g.name + " (" + what + ")";
            uint32_t disc[2] = {};
            std::vector<uint32_t> at;
            uint32_t firstLang = 0;
            std::string why;
            const uint32_t limit = g.tex ? texGrpCnt : rawGrpCnt;
            if (g.group < 0 || static_cast<uint32_t>(g.group) >= limit) {
                why = std::string("the disc has ") + (g.tex ? "language texture groups 0.." : "groups 0..") +
                      std::to_string(limit - 1);
            } else if (!g.tex) {
                at.push_back(pairs + 8 * static_cast<uint32_t>(g.group));
                if (nicoDisc().read(discPairsOffset() + 8ull * static_cast<uint32_t>(g.group), disc, sizeof disc) !=
                    sizeof disc)
                    why = "its pair cannot be read";
            } else {
                for (uint32_t k = 0; k < kTexLanguages; ++k)
                    if (g.langs & (1u << k)) {
                        if (at.empty())
                            firstLang = k;
                        at.push_back(pairs + 8 * grpCnt + 8 * kTexLanguages * static_cast<uint32_t>(g.group) + 8 * k);
                    }
                if (at.empty())
                    why = "it names no language";
                else if (nicoDisc().read(discPairsOffset() + 8ull * rawGrpCnt +
                                             8ull * kTexLanguages * static_cast<uint32_t>(g.group) + 8ull * firstLang,
                                         disc, sizeof disc) != sizeof disc)
                    why = "its pair cannot be read";
            }
            if (why.empty())
                why = checkMemSlot(g.group, at, g.blob, label, next);
            if (!why.empty()) {
                std::fprintf(stderr, "[mod-groups] %s/%s does not replace %s: %s\n", g.mod.c_str(), g.name.c_str(),
                             what.c_str(), why.c_str());
                modProblems.emplace_back(g.mod, "Does not replace " + what + ": " + why);
                continue;
            }
            Slot& s = slots.back();
            s.tex = g.tex;
            s.lang = g.tex && at.size() == 1 ? static_cast<int>(firstLang + 1) : 0;
            s.modReplacement = true;
            s.mod = g.mod;
            s.discPair[0] = disc[0];
            s.discPair[1] = disc[1];
            std::fprintf(stderr, "[mod-groups] %s replaced by %s/%s: %zu bytes (the disc's %u), from %s\n",
                         what.c_str(), g.mod.c_str(), g.name.c_str(), g.blob->size(), disc[1], g.source.c_str());
            placed.push_back(std::move(g));
        }
        modReplacements = std::move(placed);
        std::fflush(stderr);
    }

    // The mod replacement slot a load of stage segment `segment` reads in language `lang` (1..5), or nullptr: the
    // stage record's table names a normal group, or a language texture group with its high bit.
    Slot* modReplacementForSegment(int segment, int lang) {
        if (!active || segment < 0 || static_cast<uint32_t>(segment) >= count)
            return nullptr;
        uint8_t h2[2] = {};
        if (read(0x32 + 2ull * static_cast<uint32_t>(segment), h2, 2) != 2)
            return nullptr;
        const uint16_t h = static_cast<uint16_t>(h2[0] | (h2[1] << 8));
        const bool tex = (h & 0x8000u) != 0;
        const int group = h & 0x7FFF;
        for (Slot& s : slots)
            if (s.modReplacement && s.tex == tex && s.group == group) {
                if (!tex || s.lang == 0 || s.lang == lang)
                    return &s;
                const uint32_t want = pairsOffset() + 8 * grpCnt + 8 * kTexLanguages * static_cast<uint32_t>(group) +
                                      8 * static_cast<uint32_t>(lang - 1);
                for (uint32_t o : s.pairOffsets)
                    if (o == want)
                        return &s;
            }
        return nullptr;
    }

    // The workbench's hot reload: `blob` in place of mod group mod/name's bytes,
    // at once. The group's slot moves past the last one (a slot's size is its own) and its pair in the virtual header
    // follows; the old place reads as zeros. Returns the header offsets of the pair it changed, for the copies of the
    // header already in memory; empty with `err` set when the group is not in place.
    std::vector<uint32_t> replaceModGroup(const std::string& mod, const std::string& name,
                                          std::shared_ptr<const std::vector<std::uint8_t>> blob, std::string& err) {
        std::lock_guard<std::recursive_mutex> lock(mu);
        ModGroup* g = nullptr;
        for (ModGroup& x : modGroups)
            if (x.mod == mod && x.name == name && x.segment >= 0 && !x.tex)
                g = &x;
        if (g == nullptr) {
            err = "no asset group " + mod + "/" + name + " is in place";
            return {};
        }
        const std::vector<uint32_t> at = {pairsOffset() + 8u * static_cast<uint32_t>(g->group)};
        const auto old = std::find_if(slots.begin(), slots.end(), [&](const Slot& s) {
            return s.mem != nullptr && s.mem == g->blob && s.pairOffsets == at;
        });
        if (old == slots.end()) {
            err = "the group's slot is not in the virtual disc";
            return {};
        }
        Slot keep = *old;
        slots.erase(old);
        uint64_t next = slots.empty() ? nicoSize : slots.back().end();
        err = checkMemSlot(g->group, at, blob, keep.blobPath, next);
        if (!err.empty()) {
            slots.push_back(keep);
            std::sort(slots.begin(), slots.end(), [](const Slot& a, const Slot& b) { return a.sector < b.sector; });
            return {};
        }
        g->blob = std::move(blob);
        active = true;
        std::fprintf(stderr, "[mod-groups] %s/%s: reloaded, %zu bytes at sector %u (was %llu bytes at %u)\n",
                     mod.c_str(), name.c_str(), g->blob->size(), slots.back().sector,
                     static_cast<unsigned long long>(keep.blobSize), keep.sector);
        std::fflush(stderr);
        return at;
    }

    // The stage segment of a mod's asset group, or -1.
    int modGroupSegment(const std::string& mod, const std::string& name, ModGroup* out = nullptr) const {
        std::lock_guard<std::recursive_mutex> lock(mu);
        for (const ModGroup& g : modGroups)
            if (g.mod == mod && g.name == name && g.segment >= 0) {
                if (out)
                    *out = g;
                return g.segment;
            }
        return -1;
    }

    // The virtual header: the "stage" record's segment table and normal pairs each gain one entry per mod group (the
    // new table entries name the new groups), and what follows moves up into the zero bytes before the boot data's
    // sector. Then the root group, rebuilt with SH_StageDataDEFAULT grown, and the groups themselves, as slots.
    bool placeModGroups(uint64_t& next) {
        NicoDisc& disc = nicoDisc();
        const uint32_t k = static_cast<uint32_t>(modGroups.size());
        auto fail = [&](const std::string& why) {
            std::fprintf(stderr, "[mod-groups] FAILED: %s; no mod group is loaded\n", why.c_str());
            std::fflush(stderr);
            extraGroups = 0;
            vheader.clear();
            readHeader();
            return false;
        };
        uint32_t boot[4] = {};
        if (disc.read(0, boot, sizeof boot) != sizeof boot || boot[0] == 0 || boot[0] > 0x100)
            return fail("the disc header has no boot data pair");
        const uint32_t span = boot[0] * 2048;
        std::vector<std::uint8_t> raw(span);
        if (disc.read(0, raw.data(), span) != span)
            return fail("the disc header cannot be read");
        if (rawGrpCnt + k > 0x7FFF)
            return fail("too many groups");
        const uint32_t tableEnd = 0x32 + 2 * rawCount;
        const uint32_t normalEnd = tableEnd + 8 + 8 * rawGrpCnt;
        const uint32_t grow = 10 * k;
        if (normalEnd + grow > span)
            return fail("the disc header is too short");
        for (uint32_t i = span - grow; i < span; ++i)
            if (raw[i] != 0)
                return fail("the disc header has no room for " + std::to_string(k) + " more groups");
        std::vector<std::uint8_t> v;
        v.reserve(span);
        v.insert(v.end(), raw.begin(), raw.begin() + tableEnd);
        for (uint32_t i = 0; i < k; ++i) {
            const uint16_t h = static_cast<uint16_t>(rawGrpCnt + i);
            v.push_back(static_cast<std::uint8_t>(h));
            v.push_back(static_cast<std::uint8_t>(h >> 8));
        }
        v.insert(v.end(), raw.begin() + tableEnd, raw.begin() + normalEnd);
        v.insert(v.end(), 8 * k, 0);
        v.insert(v.end(), raw.begin() + normalEnd, raw.begin() + (span - grow));
        const uint32_t newCount = rawCount + k, newGrp = rawGrpCnt + k;
        std::memcpy(&v[0x2E], &newCount, 4);
        std::memcpy(&v[tableEnd + 2 * k], &newGrp, 4);

        std::vector<std::uint8_t> rootRaw(boot[3]);
        if (disc.read(static_cast<uint64_t>(boot[2]) * 2048, rootRaw.data(), rootRaw.size()) != rootRaw.size())
            return fail("the root group cannot be read");
        std::vector<modgroups::Entry> root;
        if (!modgroups::decodeGroup(rootRaw, root) || modgroups::encodeGroup(root) != rootRaw)
            return fail("the root group does not rebuild byte-identical");
        static const char kSh[] = "SH_StageDataDEFAULT";
        modgroups::Entry* sd = nullptr;
        for (modgroups::Entry& e : root)
            if (std::search(e.xff.begin(), e.xff.end(), kSh, kSh + sizeof kSh) != e.xff.end())
                sd = &e;
        if (sd == nullptr)
            return fail("the root group has no SH_StageDataDEFAULT");
        std::string why;
        std::vector<std::uint8_t> grown = modgroups::growStageData(sd->xff, k, why);
        if (grown.empty())
            return fail(why);
        sd->xff = std::move(grown);
        auto rootBlob = std::make_shared<const std::vector<std::uint8_t>>(modgroups::encodeGroup(root));

        extraGroups = k;
        readHeader();
        vheader = std::move(v);
        std::string err = checkMemSlot(-1, {8}, rootBlob, "root group, stage table +" + std::to_string(k), next);
        for (uint32_t i = 0; err.empty() && i < k; ++i) {
            ModGroup& g = modGroups[i];
            g.group = static_cast<int>(rawGrpCnt + i);
            g.segment = static_cast<int>(rawCount + i);
            err = checkMemSlot(g.group, {pairsOffset() + 8 * static_cast<uint32_t>(g.group)}, g.blob,
                               "mod group " + g.mod + "/" + g.name, next);
        }
        if (!err.empty()) {
            slots.clear();
            return fail(err);
        }
        for (const ModGroup& g : modGroups)
            std::fprintf(stderr, "[mod-groups] %s/%s: segment %d, group %d, %zu bytes, from %s\n", g.mod.c_str(),
                         g.name.c_str(), g.segment, g.group, g.blob->size(), g.source.c_str());
        std::fprintf(stderr, "[mod-groups] stage table %u -> %u rows, root group %zu bytes\n", rawCount, count,
                     rootBlob->size());
        std::fflush(stderr);
        return true;
    }

    // AOM_STAGE_FILE / AOM_STAGE_SLOT (--stage-file), then player_character. Neither set: nothing is
    // read and the overlay stays inactive.
    void configure() {
        const char* file = std::getenv("AOM_STAGE_FILE");
        const bool stage = file && *file;
        NicoDisc& disc = nicoDisc();
        std::lock_guard<std::recursive_mutex> lock(mu);
        if (active || disc.path.empty())
            return;
        const std::string name = characterSetting();
        const std::filesystem::path folder = characterFolder(name);
        if (!stage && folder.empty() && modGroups.empty() && modReplacements.empty())
            return;
        extraGroups = 0;
        const bool header = readHeader();
        haveHeader = header;
        nicoSize = disc.size();
        uint64_t next = nicoSize;
        if (!modGroups.empty() && !(header && placeModGroups(next)))
            modGroups.clear();
        if (!modReplacements.empty()) {
            if (header) {
                placeModReplacements(next);
            } else {
                for (const ModGroup& g : modReplacements)
                    modProblems.emplace_back(g.mod, "Does not replace group " + std::to_string(g.group) +
                                                        ": the disc header cannot be read");
                modReplacements.clear();
            }
        }
        if (stage) {
            const char* slotEnv = std::getenv("AOM_STAGE_SLOT");
            const int slot = (slotEnv && *slotEnv) ? std::atoi(slotEnv) : 1;
            const std::string why = header ? checkSlot(false, slot, 0, u8p(file), slots, next) : "no header";
            if (!why.empty()) {
                std::fprintf(stderr, "[stage-file] FATAL: cannot overlay %s on %s (slot %d, grpCnt %u): %s\n", file,
                             disc.path.c_str(), slot, grpCnt, why.c_str());
                std::fflush(stderr);
                std::exit(3);
            }
        }
        if (!folder.empty()) {
            if (!header)
                std::fprintf(stderr, "[character] cannot read the header of %s: the original character\n",
                             disc.path.c_str());
            else if (addCharacter(folder, next))
                character = name;
        }
        logSlots();
        active = !slots.empty();
    }

    bool covers(const std::string& path) const { return nicoDisc().covers(path); }

    // Whether read() gives [off, off+n) as the disc holds it: no slot's blob, no header a slot's pair is put into.
    bool plainDisc(uint64_t off, uint64_t n) const {
        std::lock_guard<std::recursive_mutex> lock(mu);
        if (!active)
            return off + n <= nicoDisc().size();
        uint64_t header = vheader.size();
        for (const Slot& s : slots)
            for (const uint32_t at : s.pairOffsets)
                header = std::max<uint64_t>(header, at + 8ull);
        return off >= header && off + n <= nicoSize;
    }

    // Bytes [off, off+n) of the virtual disc; returns the count read (short only at its end).
    size_t read(uint64_t off, void* dst, size_t n) {
        std::lock_guard<std::recursive_mutex> lock(mu);
        if (!active)
            return nicoDisc().read(off, dst, n);
        uint8_t* d = static_cast<uint8_t*>(dst);
        size_t done = 0;
        size_t i = 0;
        while (done < n) {
            const uint64_t p = off + done;
            if (p >= size())
                break;
            size_t chunk;
            if (p < vheader.size()) {
                chunk = static_cast<size_t>(std::min<uint64_t>(n - done, vheader.size() - p));
                std::memcpy(d + done, vheader.data() + p, chunk);
            } else if (p < nicoSize) {
                chunk = static_cast<size_t>(std::min<uint64_t>(n - done, nicoSize - p));
                const size_t got = nicoDisc().read(p, d + done, chunk);
                if (got < chunk) {
                    done += got;
                    break;
                }
            } else {
                while (i + 1 < slots.size() && slots[i].end() <= p)
                    ++i;
                Slot& s = slots[i];
                if (p < s.base()) {
                    chunk = static_cast<size_t>(std::min<uint64_t>(n - done, s.base() - p));
                    std::memset(d + done, 0, chunk);
                } else {
                    chunk = static_cast<size_t>(std::min<uint64_t>(n - done, s.end() - p));
                    if (p == s.base()) {
                        std::fprintf(stderr, "[overlay] %s read from %s\n", s.label().c_str(),
                                     s.fallback ? "the disc (the mod's replacement was refused)" : s.blobPath.c_str());
                        std::fflush(stderr);
                    }
                    if (s.fallback) {
                        // The disc's own group in place of a refused replacement; past its end, zeros.
                        const uint64_t rel = p - s.base();
                        const uint64_t have = rel < s.discPair[1] ? s.discPair[1] - rel : 0;
                        const size_t take = static_cast<size_t>(std::min<uint64_t>(chunk, have));
                        if (take != 0 &&
                            nicoDisc().read(static_cast<uint64_t>(s.discPair[0]) * 2048 + rel, d + done, take) != take)
                            std::memset(d + done, 0, take);
                        std::memset(d + done + take, 0, chunk - take);
                    } else if (s.mem) {
                        std::memcpy(d + done, s.mem->data() + (p - s.base()), chunk);
                    } else {
                        nicoSeek(s.fp, p - s.base());
                        const size_t got = std::fread(d + done, 1, chunk, s.fp);
                        ::kernel::debug::freezeProgress();
                        if (got < chunk) {
                            done += got;
                            break;
                        }
                    }
                }
            }
            done += chunk;
        }
        // A rider look's pair wins over the character's on the same group.
        for (const bool skin : {false, true})
            for (const Slot& s : slots)
                if (s.skin == skin)
                    for (const uint32_t at : s.pairOffsets)
                        for (uint32_t k = 0; k < 8; ++k) {
                            const uint64_t q = at + k;
                            if (q >= off && q < off + done)
                                d[q - off] = s.pair[k];
                        }
        return done;
    }
};

inline NicoOverlay& nicoOverlay() {
    static NicoOverlay o;
    return o;
}

// std::streambuf over the virtual disc, so an istream walk (seekg / read / gcount) behaves as it
// would on one file.
class NicoOverlayBuf : public std::streambuf {
    char buf_[1 << 16];
    uint64_t next_ = 0;  // virtual offset of egptr()
public:
    NicoOverlayBuf() { setg(buf_, buf_, buf_); }

protected:
    int_type underflow() override {
        if (gptr() < egptr())
            return traits_type::to_int_type(*gptr());
        const size_t got = nicoOverlay().read(next_, buf_, sizeof buf_);
        if (got == 0)
            return traits_type::eof();
        setg(buf_, buf_, buf_ + got);
        next_ += got;
        return traits_type::to_int_type(*gptr());
    }
    pos_type seekoff(off_type off, std::ios_base::seekdir dir, std::ios_base::openmode) override {
        const int64_t cur = static_cast<int64_t>(next_) - (egptr() - gptr());
        int64_t target = off;
        if (dir == std::ios_base::cur)
            target = cur + off;
        else if (dir == std::ios_base::end)
            target = static_cast<int64_t>(nicoOverlay().size()) + off;
        if (target < 0)
            return pos_type(off_type(-1));
        setg(buf_, buf_, buf_);
        next_ = static_cast<uint64_t>(target);
        return pos_type(static_cast<off_type>(target));
    }
    pos_type seekpos(pos_type pos, std::ios_base::openmode which) override {
        return seekoff(off_type(pos), std::ios_base::beg, which);
    }
};

// The one way the host opens NICO.DAT for a direct read: the virtual disc when the path is the
// disc's NICO.DAT, an ifstream otherwise.
class NicoDiscStream : public std::istream {
    std::filebuf file_;
    std::unique_ptr<NicoOverlayBuf> overlay_;
    bool open_ = false;

public:
    explicit NicoDiscStream(const std::string& path) : std::istream(nullptr) {
        if (nicoOverlay().covers(path)) {
            overlay_ = std::make_unique<NicoOverlayBuf>();
            rdbuf(overlay_.get());
            open_ = true;
        } else {
            open_ = file_.open(path, std::ios::in | std::ios::binary) != nullptr;
            rdbuf(&file_);
            if (!open_)
                setstate(std::ios::failbit);
        }
    }
    bool is_open() const { return open_; }
};

}  // namespace kernel
