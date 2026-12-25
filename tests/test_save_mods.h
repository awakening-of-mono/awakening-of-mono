// save_mods.txt (src/gamecore/ui/save_mods_file_backend.h). Included by test_kernel.cpp.
#include "../src/gamecore/ui/save_mods_file_backend.h"

#include <sstream>

namespace save_mods_test {

namespace sm = gamecore::saveMods;
using Entries = std::vector<std::string>;
using Names = std::map<std::string, std::string>;

static std::vector<sm::Line> readText(const std::string& text) {
    std::istringstream in(text);
    return sm::read(in, 10);
}
static std::string writeText(const std::vector<sm::Line>& lines) {
    std::ostringstream out;
    sm::write(out, lines);
    return out.str();
}
// The reader of a game that knows no names: its lines without the comments.
static std::string withoutComments(const std::string& text) {
    std::istringstream in(text);
    std::string out, line;
    while (std::getline(in, line))
        if (!line.empty() && line[0] != '#')
            out += line + "\n";
    return out;
}

static void run() {
    printf("\n[save_mods.txt]\n");
    bool ok = false;

    TEST("a file without names reads, CR LF and a bad slot aside");
    const auto old = readText("# comment\r\n0 4e0cca6b alpha_mod 1.0.0; beta_mod 2 b\r\n10 1 x 1\r\nnonsense\r\n");
    ok = old.size() == 10 && old[0].hash == 0x4e0cca6bu &&
         old[0].mods == Entries({"alpha_mod 1.0.0", "beta_mod 2 b"}) && old[0].names.empty() && old[1].mods.empty();
    CHECK(ok, "wrong entries");

    std::vector<sm::Line> lines(10);
    lines[2] = {0xabcdu, {"alpha_mod 1.0;b\n", "beta_mod 2"}, {{"alpha_mod", " A; {CROSS}\nmod "}, {"other", "x"}}};
    const std::string text = writeText(lines);

    TEST("names round-trip; ';' and line breaks do not split a line");
    const auto back = readText(text);
    ok = back[2].hash == 0xabcdu && back[2].mods == Entries({"alpha_mod 1.0,b", "beta_mod 2"}) &&
         back[2].names == Names{{"alpha_mod", "A; {CROSS} mod"}};
    CHECK(ok, text.c_str());

    TEST("an older game's reader sees the slot line alone");
    ok = withoutComments(text) == "2 0000abcd alpha_mod 1.0,b;beta_mod 2\n";
    CHECK(ok, text.c_str());

    TEST("a name bound to another save is dropped");
    ok = readText("#name 0 2 a Other\n0 1 a 1\n#name 0 1 b Bee\n")[0].names == Names{{"b", "Bee"}};
    CHECK(ok, "wrong names");

    TEST("missing: another version, and a ';' in the version in force");
    ok = sm::missing({"a 1", "b 1", "c 1,x"}, {"a 1", "b 2", "c 1;x"}) == Entries({"b 1"});
    CHECK(ok, "wrong list");

    TEST("rows: each state, and the installed, stored and id names");
    const sm::Line saved{1, {"a 1", "b 1", "c 1", "d 1", "e 1"}, {{"a", "Old A"}, {"d", "Dee"}}};
    const auto rows = sm::rows(saved, {{"a", "1", "New A", true}, {"b", "1", "Bee", false}, {"c", "2", "", true}});
    ok = rows.size() == 5 && rows[0].name == "New A" && rows[0].state == sm::State::On && rows[1].name == "Bee" &&
         rows[1].state == sm::State::TurnedOff && rows[2].name == "c" && rows[2].state == sm::State::DifferentVersion &&
         rows[2].version == "1" && rows[3].name == "Dee" && rows[3].state == sm::State::NotInstalled &&
         rows[4].name == "e";
    CHECK(ok, "wrong rows");

    TEST("drawable, shortened between UTF-8 characters");
    ok = sm::drawable("{CROSS}") == "(CROSS)" && sm::shortened("\xC3\xA9\xC3\xA9 x", 3) == "\xC3\xA9\xC3\xA9..." &&
         sm::shortened("ab", 2) == "ab" && sm::shortened("abc", 0) == "...";
    CHECK(ok, "wrong text");
}

}  // namespace save_mods_test
