// Subtitle fonts from a file (src/manager/sprite/subtitle_font_install_backend.h). Included by test_kernel.cpp after
// test_texture_pack_install.h. Two folders stand for the Android app's own and shared ones.
#include "../src/manager/sprite/subtitle_font_install_backend.h"

namespace font_install_test {

namespace fs = std::filesystem;
namespace fi = manager::fontinstall;
namespace kp = kernel::platform;
using Bytes = std::vector<unsigned char>;

struct Bench {
    fs::path root = fs::temp_directory_path() / "aom_test_font_install";
    std::vector<std::string> folders;
    Bench() {
        fs::remove_all(root);
        fs::create_directories(root);
        folders = {kp::dataPathToUtf8(root / "own"), kp::dataPathToUtf8(root / "shared")};
    }
    ~Bench() {
        std::error_code ec;
        fs::remove_all(root, ec);
    }
    void put(const fs::path& p, const std::string& text) {
        fs::create_directories(p.parent_path());
        std::FILE* f = kp::dataOpen(p, "wb");
        std::fwrite(text.data(), 1, text.size(), f);
        std::fclose(f);
    }
    // A chosen file is a "font" here when it starts with F.
    std::shared_ptr<fi::Job> job(const std::string& name, const std::string& text) {
        put(root / "chosen", text);
        auto j = std::make_shared<fi::Job>();
        j->file = {kp::dataOpen(root / "chosen", "rb"), [](std::FILE* f) { std::fclose(f); }};
        j->fileName = name;
        j->folders = folders;
        j->loads = [](const Bytes& d) { return !d.empty() && d[0] == 'F'; };
        fi::check(*j);
        return j;
    }
    fi::Why add(const std::string& name, const std::string& text) {
        const auto j = job(name, text);
        if (j->why == fi::Why::None)
            fi::store(*j);
        return j->why;
    }
    // "own/<name>=<text> shared/<name>=<text>", by name.
    std::string list() const {
        std::vector<std::string> r;
        for (const char* d : {"own", "shared"}) {
            std::error_code ec;
            for (fs::directory_iterator it(root / d, ec), end; !ec && it != end; it.increment(ec)) {
                std::string text(static_cast<std::size_t>(fs::file_size(it->path())), 0);
                std::FILE* f = kp::dataOpen(it->path(), "rb");
                text.resize(std::fread(text.data(), 1, text.size(), f));
                std::fclose(f);
                r.push_back(std::string(d) + "/" + kp::dataPathToUtf8(it->path().filename()) + "=" + text);
            }
        }
        std::sort(r.begin(), r.end());
        std::string all;
        for (const std::string& s : r)
            all += (all.empty() ? "" : " ") + s;
        return all;
    }
};

static void run() {
    Bench b;
    TEST("font: the stored name keeps to the fonts folder, its letters and its extension");
    {
        const char* const kNames[][2] = {{"Papyrus.ttf", "Papyrus.ttf"},
                                         {"PAPYRUS (1).TTC", "PAPYRUS.TTC"},
                                         {"..\\..\\x/ev:il{CROSS}.otf", "ev_il_CROSS_.otf"},
                                         {"../.ttf", "Font.ttf"},
                                         {"con.ttf", "_con.ttf"},
                                         {".adding.ttf", "adding.ttf"},
                                         {"\xE7\x9F\xB3\xFF.ttf", "\xE7\x9F\xB3_.ttf"},
                                         {"", "Font.ttf"},
                                         {"readme.txt", ""},
                                         {"ttf", ""},
                                         {"font.ttf.zip", ""}};
        std::string wrong;
        for (const auto& n : kNames)
            if (fi::storedName(n[0]) != n[1])
                wrong += std::string(n[0]) + " -> " + fi::storedName(n[0]) + "; ";
        CHECK(wrong.empty() && fi::storedName(std::string(300, 'a') + ".ttf").size() == 52, wrong.c_str());
    }
    TEST("font: a file that is no font, too large or cancelled leaves nothing behind");
    {
        const fi::Why name = b.add("a.txt", "F1"), text = b.add("a.ttf", "hello"), empty = b.add("a.ttf", "");
        const fi::Why large = b.add("a.ttf", "F" + std::string(fi::kMaxMb * 1000 * 1000, 'x'));
        CHECK(name == fi::Why::NotFont && text == fi::Why::Damaged && empty == fi::Why::Damaged &&
                  large == fi::Why::TooLarge && !fs::exists(b.root / "own"),
              b.list().c_str());
    }
    TEST("font: added under a name that is not ASCII, and found again in another case");
    {
        const fi::Why w = b.add("\xC3\x89t\xC3\xA9.ttf", "F1");
        const auto j = b.job("\xC3\x89T\xC3\xA9.TTF", "F2");
        CHECK(w == fi::Why::None && b.list() == "own/\xC3\x89t\xC3\xA9.ttf=F1" &&
                  j->installed == "\xC3\x89t\xC3\xA9.ttf",
              b.list().c_str());
        fi::removeFont(b.folders, "\xC3\x89t\xC3\xA9.ttf");
    }
    TEST("font: replacing takes the old one's place in every folder, whatever its case, and a no keeps it");
    {
        b.add("Old.ttf", "F1");
        b.put(b.root / "shared" / "Two.ttf", "F2");
        b.put(b.root / "shared" / "keep.otf", "F3");
        const auto no = b.job("OLD.ttf", "F4");
        const bool asked =
            no->installed == "Old.ttf" && b.list() == "own/Old.ttf=F1 shared/Two.ttf=F2 shared/keep.otf=F3";
        const fi::Why one = b.add("OLD.ttf", "F4"), two = b.add("two.ttf", "F5");
        CHECK(asked && one == fi::Why::None && two == fi::Why::None &&
                  b.list() == "own/OLD.ttf=F4 own/two.ttf=F5 shared/keep.otf=F3",
              b.list().c_str());
    }
    TEST("font: a font that cannot be put in place leaves the folder as it was");
    {
        const std::string before = b.list();
        fs::create_directories(b.root / "own" / "dir.ttf" / "in");
        const fi::Why w = b.add("dir.ttf", "F6");
        fs::remove_all(b.root / "own" / "dir.ttf");
        CHECK(w == fi::Why::Store && b.list() == before, b.list().c_str());
    }
    TEST("font: remove takes every copy of the name, and only a font in the folders");
    {
        b.put(b.root / "shared" / "two.ttf", "F7");
        b.put(b.root / "out.ttf", "F8");
        bool refused = true;
        for (const char* n : {"macondo", "../out.ttf", "gone.ttf", "", ".adding"})
            refused = refused && !fi::removable(b.folders, n) && !fi::removeFont(b.folders, n);
        const bool ok = fi::removeFont(b.folders, "two.ttf");
        CHECK(refused && ok && fs::exists(b.root / "out.ttf") && b.list() == "own/OLD.ttf=F4 shared/keep.otf=F3",
              b.list().c_str());
    }
}

}  // namespace font_install_test
