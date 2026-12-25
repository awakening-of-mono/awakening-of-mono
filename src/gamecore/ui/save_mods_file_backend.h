#pragma once
// save_mods.txt (PC upgrade: mods): the mods in force when each save was made. One line per slot: the slot, the hash of
// the save's image it is bound to, then "id version" of each mod, a ";" between two. Each mod's name of that time is in
// a line of its own, "#name slot hash id name": a game that knows no names skips it as a comment.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <istream>
#include <map>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace gamecore {
namespace saveMods {

struct Line {
    std::uint32_t hash = 0;
    std::vector<std::string> mods;             // "id version"
    std::map<std::string, std::string> names;  // by id
};

// A mod's own text (its version, its name) as one line of the file holds it: no control characters, no blank ends.
inline std::string oneLine(std::string s) {
    for (char& c : s)
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F)
            c = ' ';
    const std::size_t a = s.find_first_not_of(' ');
    return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(' ') - a + 1);
}
// "id version" as the file holds it: also no ";", which ends an entry.
inline std::string entryText(std::string s) {
    std::replace(s.begin(), s.end(), ';', ',');
    return oneLine(std::move(s));
}
inline std::pair<std::string, std::string> idAndVersion(const std::string& entry) {
    const std::size_t sp = entry.find(' ');
    return sp == std::string::npos ? std::make_pair(entry, std::string())
                                   : std::make_pair(entry.substr(0, sp), entry.substr(sp + 1));
}

inline std::vector<Line> read(std::istream& in, int slots) {
    struct Name {
        int slot;
        std::uint32_t hash;
        std::string id, name;
    };
    std::vector<Line> out(static_cast<std::size_t>(slots));
    std::vector<Name> names;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        int slot = -1, used = 0;
        unsigned hash = 0;
        const bool name = line.compare(0, 6, "#name ") == 0;
        const char* const at = line.c_str() + (name ? 6 : 0);
        if (line.empty() || (line[0] == '#' && !name) || std::sscanf(at, "%d %x%n", &slot, &hash, &used) != 2 ||
            slot < 0 || slot >= slots)
            continue;
        std::string rest = oneLine(at + used);
        if (name) {
            const auto [id, text] = idAndVersion(rest);
            if (!text.empty())
                names.push_back({slot, hash, id, text});
            continue;
        }
        Line& l = out[static_cast<std::size_t>(slot)];
        l.hash = hash;
        l.mods.clear();
        for (std::size_t a = 0; a < rest.size();) {
            const std::size_t semi = std::min(rest.find(';', a), rest.size());
            const std::string m = oneLine(rest.substr(a, semi - a));
            a = semi + 1;
            if (!m.empty())
                l.mods.push_back(m);
        }
    }
    for (const Name& n : names) {
        Line& l = out[static_cast<std::size_t>(n.slot)];
        if (l.hash == n.hash)
            l.names[n.id] = n.name;
    }
    return out;
}

inline void write(std::ostream& out, const std::vector<Line>& lines) {
    out << "# The mods in force when each save was made: slot, the save's image hash, then \"id version\" each.\n";
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const Line& l = lines[i];
        if (l.hash == 0 || l.mods.empty())
            continue;
        char head[32];
        std::snprintf(head, sizeof head, "%d %08x ", static_cast<int>(i), l.hash);
        out << head;
        for (std::size_t k = 0; k < l.mods.size(); ++k)
            out << (k ? ";" : "") << entryText(l.mods[k]);
        out << "\n";
        for (const std::string& m : l.mods) {
            const std::string id = idAndVersion(entryText(m)).first;
            const auto n = l.names.find(id);
            const std::string name = n != l.names.end() ? oneLine(n->second) : std::string();
            if (!name.empty())
                out << "#name " << head << id << " " << name << "\n";
        }
    }
}

// Of a save's mods, those not in force now (another version counts as missing).
inline std::vector<std::string> missing(const std::vector<std::string>& saved, const std::vector<std::string>& now) {
    std::vector<std::string> out;
    for (const std::string& m : saved)
        if (std::none_of(now.begin(), now.end(), [&](const std::string& n) { return entryText(n) == entryText(m); }))
            out.push_back(m);
    return out;
}

enum class State { On, TurnedOff, NotInstalled, DifferentVersion };

struct Installed {
    std::string id, version, name;
    bool inForce = false;
};
struct Row {
    std::string id, name, version;
    State state = State::On;
};

// A save's mods as the player reads them: each one's name now, else the one stored with the save, else its id.
inline std::vector<Row> rows(const Line& saved, const std::vector<Installed>& installed) {
    std::vector<Row> out;
    for (const std::string& m : saved.mods) {
        const auto [id, version] = idAndVersion(entryText(m));
        const auto at =
            std::find_if(installed.begin(), installed.end(), [&id = id](const Installed& i) { return i.id == id; });
        const auto stored = saved.names.find(id);
        Row r{id, at != installed.end() ? oneLine(at->name) : std::string(), version};
        if (r.name.empty() && stored != saved.names.end())
            r.name = oneLine(stored->second);
        if (r.name.empty())
            r.name = id;
        r.state = at == installed.end()                                   ? State::NotInstalled
                  : entryText(at->id + " " + at->version) != entryText(m) ? State::DifferentVersion
                  : at->inForce                                           ? State::On
                                                                          : State::TurnedOff;
        out.push_back(r);
    }
    return out;
}

// A mod's text as the menus draw it: a {TOKEN} would be read as a button's picture.
inline std::string drawable(std::string s) {
    std::replace(s.begin(), s.end(), '{', '(');
    std::replace(s.begin(), s.end(), '}', ')');
    return s;
}

// s cut to `keep` characters of UTF-8 and "..." after them; s itself when it has no more than that.
inline std::string shortened(const std::string& s, std::size_t keep) {
    std::size_t at = 0;
    for (std::size_t n = 0; at < s.size() && n < keep; ++n)
        for (++at; at < s.size() && (static_cast<unsigned char>(s[at]) & 0xC0) == 0x80;)
            ++at;
    if (at >= s.size())
        return s;
    while (at > 0 && s[at - 1] == ' ')
        --at;
    return s.substr(0, at) + "...";
}

}  // namespace saveMods
}  // namespace gamecore
