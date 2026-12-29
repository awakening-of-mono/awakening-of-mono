// The updater (src/kernel/platform/update_*_backend.*): signature, versions, manifest, archives, swap and recovery.
//   test_update FOLDER       the checks, in a new folder under FOLDER; exit 0 ok / 1 failed
//   test_update --game ...   stands in for the game in the packages tests/update_test.py makes: a whole update
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <string>
#include <thread>
#include <vector>

#include <monocypher-ed25519.h>

#include "../src/kernel/platform/detached_worker_backend.h"
#include "../src/kernel/platform/update_backend.h"
#include "../src/kernel/platform/update_http_backend.h"
#include "../src/kernel/platform/data_location_backend.h"

#ifdef _WIN32
#include <windows.h>
#include <process.h>
#else
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;
using namespace kernel::platform::update;

static int failed = 0;
static void check(bool ok, const std::string& what) {
    if (!ok) {
        std::printf("FAIL %s\n", what.c_str());
        ++failed;
    }
}

static std::string readFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
static void writeFile(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}
static std::string hex(const std::string& h) {
    std::string out;
    for (std::size_t i = 0; i + 1 < h.size(); i += 2)
        out += static_cast<char>(std::stoi(h.substr(i, 2), nullptr, 16));
    return out;
}

// --- Signature ---

static void testSignature() {
    const auto key = [](const std::string& bytes) {
        PublicKey k{};
        std::memcpy(k.data(), bytes.data(), k.size());
        return k;
    };
    // RFC 8032, 7.1, TEST 3: what any Ed25519 tool makes, not only the one under test.
    const PublicKey rfc = key(hex("fc51cd8e6218a1a38da47ed00230f0580816ed13ba3303ac5deb911548908025"));
    const std::string message = hex("af82"),
                      good = hex("6291d657deec24024827e69c3abe01a30ce548a284743a445e3680d7db5ac3ac"
                                 "18ff9b538d16f290ae67f760984dc6594a7c15e9716ed28dc027beceea1ec40a");
    const PublicKey zero{};
    std::uint8_t secret[64], seed[32] = {7};
    PublicKey other{};
    crypto_ed25519_key_pair(secret, other.data(), seed);
    check(signatureValid({rfc}, message, good), "RFC 8032 signature");
    check(signatureValid({other, rfc}, message, good), "the second key of two");
    check(signatureValid({rfc, other}, message, good), "the first key of two");
    check(signatureValid({zero, rfc}, message, good), "a placeholder beside the key");
    check(!signatureValid({other}, message, good), "another key");
    check(!signatureValid({}, message, good), "no key");
    check(!signatureValid({rfc}, message + " ", good), "a longer message");
    check(!signatureValid({rfc}, message, good.substr(0, 63)) && !signatureValid({rfc}, message, good + "x"),
          "a signature of another length");
    for (std::size_t i = 0; i < good.size(); i += 9) {
        std::string bad = good;
        bad[i] = static_cast<char>(bad[i] ^ 1);
        check(!signatureValid({rfc}, message, bad), "a changed signature");
    }
    // With A = 0 and S = 0 the equation holds for R = -h*A, one of the four multiples of A: some message passes at once.
    std::string forged(64, '\0');
    int raw = 0, passed = 0;
    for (int i = 0; i < 64; ++i) {
        const std::string text = "forged " + std::to_string(i);
        raw += crypto_ed25519_check(reinterpret_cast<const std::uint8_t*>(forged.data()), zero.data(),
                                    reinterpret_cast<const std::uint8_t*>(text.data()), text.size()) == 0;
        passed += signatureValid({zero}, text, forged) || signatureValid({zero, zero}, text, forged);
    }
    check(raw > 0, "the all-zero key can be forged for (or this test shows nothing)");
    check(passed == 0, "all-zero keys refuse everything");
    check(!anyKeyUsable({zero, zero}) && !anyKeyUsable({}) && anyKeyUsable({zero, rfc}), "usable keys");
    check(!releaseKeys().empty(), "update_public_keys.inc lists a key");
}

// --- Versions and the manifest ---

static void testVersions() {
    // The order of semver.org's own example, and the shapes this project uses.
    const char* const order[] = {
        "0.9.9",         "1.0.0-alpha",     "1.0.0-alpha.1", "1.0.0-alpha.beta", "1.0.0-beta",  "1.0.0-beta.2",
        "1.0.0-beta.11", "1.0.0-dev.57+ab", "1.0.0-rc.1",    "1.0.0-rc.2",       "1.0.0-rc.10", "1.0.0",
        "1.0.1",         "1.1.0-rc.1",      "1.1.0",         "1.10.0",           "2.0.0-0",     "2.0.0"};
    const int n = static_cast<int>(std::size(order));
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            Version a, b;
            check(parseVersion(order[i], a) && parseVersion(std::string("v") + order[j], b), order[i]);
            check(compareVersions(a, b) == (i < j ? -1 : i > j ? 1 : 0), std::string(order[i]) + " <> " + order[j]);
        }
    Version a, b;
    check(parseVersion("1.0.0+1", a) && parseVersion("1.0.0+2", b) && compareVersions(a, b) == 0, "build metadata");
    for (const char* bad : {"", "v", "1", "1.0", "1.0.0.0", "01.0.0", "1.0.0-", "1.0.0-01", "1.0.0-a..b", "1.0.0-a_b",
                            "1.0.0/..", "1.0.0 ", "-1.0.0", "1.0.99999999999999999999", "1.0.0+"})
        check(!parseVersion(bad, a), std::string("not a version: ") + bad);
}

static std::string manifestText(const std::string& version, const std::string& extra = "") {
    return "{\"format\": 1, \"version\": \"" + version + "\", \"tag\": \"v" + version +
           "\", \"prerelease\": false, \"date\": \"2027-01-02\", \"page\": \"https://example.org/r\","
           " \"notes\": \"One \\u00e9 \\ud83d\\ude00\\n\\\"two\\\"\", \"unknown\": [1, {\"a\": null}, -2.5e3, true]," +
           extra +
           " \"files\": {\"windows-x86_64-zip\": {\"name\": \"a.zip\", \"url\": \"https://example.org/a.zip\", \"size\": 5, "
           "\"sha256\": \"" +
           std::string(64, 'a') + "\"}}}\n";
}

static void testManifest() {
    Manifest m;
    check(parseManifest(manifestText("1.1.0"), m) == ManifestResult::Ok && m.version == "1.1.0" && m.tag == "v1.1.0" &&
              m.date == "2027-01-02" && m.notes == "One \xC3\xA9 \xF0\x9F\x98\x80\n\"two\"" && !m.prerelease &&
              m.files.size() == 1 && m.files["windows-x86_64-zip"].size == 5,
          "a manifest");
    check(parseManifest(manifestText("1.1.0-rc.1"), m) == ManifestResult::Ok && m.prerelease,
          "a pre-release by its version alone");
    check(parseManifest("{\"format\": 2, \"other\": 1}", m) == ManifestResult::NewerFormat, "a newer format");
    const std::string good = manifestText("1.1.0");
    for (std::size_t n = 0; n + 2 < good.size(); n += 7)
        check(parseManifest(good.substr(0, n), m) == ManifestResult::Bad, "a manifest cut short");
    const auto with = [&](const std::string& from, const std::string& to) {
        std::string s = good;
        s.replace(s.find(from), from.size(), to);
        return parseManifest(s, m) == ManifestResult::Bad;
    };
    check(with("\"size\": 5", "\"size\": -5") && with("\"size\": 5", "\"size\": \"5\"") &&
              with("\"size\": 5", "\"size\": 0"),
          "a bad size");
    check(with(std::string(64, 'a'), std::string(63, 'a')) && with(std::string(64, 'a'), std::string(64, 'A')),
          "a bad hash");
    check(with("\"version\": \"1.1.0\"", "\"version\": \"1.1\"") && with("\"format\": 1,", ""), "a missing field");
    check(with("\"unknown\"", "\"version\""), "a name twice");
    check(with("\"tag\": \"v1.1.0\"", "\"tag\": \"v1.0.9\"") && with("\"tag\": \"v1.1.0\"", "\"tag\": \"1.1.0\""),
          "a tag that is not the version's");
    check(parseManifest(std::string(100000, '['), m) == ManifestResult::Bad, "deep nesting");

    std::vector<std::string> tags;
    std::string many = "[{\"tag_name\": \"v1.0.0\"";
    for (int i = 0; i < 200000; ++i)
        many += ", \"" + std::to_string(i) + "\": 0";
    const auto start = std::chrono::steady_clock::now();
    check(parseReleaseTags(many + "}]", tags) && std::chrono::steady_clock::now() - start < std::chrono::seconds(5),
          "an object with 200000 names, in a moment");
    check(parseReleaseTags(
              "[{\"tag_name\": \"v1.0.0\"}, {\"tag_name\": \"v1.2.0-rc.1\", \"prerelease\": true},"
              "{\"tag_name\": \"v9.0.0\", \"draft\": true}, {\"tag_name\": \"../../evil\"}, {\"tag_name\": 3},"
              "{\"tag_name\": \"v1.10.0\"}, 7]",
              tags) &&
              tags == std::vector<std::string>({"v1.10.0", "v1.2.0-rc.1", "v1.0.0"}),
          "the list of releases");
    check(!parseReleaseTags("{\"message\": \"rate limit\"}", tags), "an answer that is no list");
}

static void testUrls() {
    check(urlAllowed("https://github.com/a?b=c", false) && urlAllowed("http://127.0.0.1:80/a", true), "good addresses");
    for (const char* bad : {"http://github.com/a", "http://127.0.0.1.evil.org/", "ftp://a/", "https://", "https://a b/",
                            "https://user@host/", "https://a:x/", "file:///etc/passwd", "https://a/\r\nX: y"})
        check(!urlAllowed(bad, true), std::string("a bad address: ") + bad);
    check(!urlAllowed("http://127.0.0.1/a", false), "http to this machine outside a test");
}

// --- Archives ---

struct Item {
    std::string name, data;
    char type = '0';  // of a tar; '2' is a link to `data`
    unsigned mode = 0644;
    int method = 0;  // of a .zip, with the bytes `packed`
    std::string packed;
};

static void put(std::string& s, std::uint64_t v, int n) {
    for (int i = 0; i < n; ++i)
        s += static_cast<char>(v >> (8 * i));
}
static std::uint32_t crc32(const std::string& s) {
    std::uint32_t c = ~0u;
    for (const char ch : s) {
        c ^= static_cast<unsigned char>(ch);
        for (int k = 0; k < 8; ++k)
            c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    }
    return ~c;
}
static std::string makeZip(const std::vector<Item>& items) {
    std::string z, dir;
    for (const Item& i : items) {
        const std::size_t at = z.size();
        const std::string data = i.method != 0 ? i.packed : i.data;
        std::string common;
        put(common, 20, 2);
        put(common, 0, 2);
        put(common, i.method, 2);
        put(common, 0, 4);
        put(common, crc32(i.data), 4);
        put(common, data.size(), 4);
        put(common, i.data.size(), 4);
        put(common, i.name.size(), 2);
        put(common, 0, 2);
        put(z, 0x04034B50u, 4);
        z += common + i.name + data;
        put(dir, 0x02014B50u, 4);
        put(dir, 3 << 8 | 20, 2);
        dir += common;
        put(dir, 0, 6);
        put(dir, (i.type == '2' ? 0120777u : 0100644u) << 16, 4);
        put(dir, at, 4);
        dir += i.name;
    }
    const std::size_t at = z.size();
    z += dir;
    put(z, 0x06054B50u, 4);
    put(z, 0, 4);
    put(z, items.size(), 2);
    put(z, items.size(), 2);
    put(z, dir.size(), 4);
    put(z, at, 4);
    put(z, 0, 2);
    return z;
}
static std::string tarHeader(const std::string& name, const std::string& link, std::size_t size, char type,
                             unsigned mode) {
    std::string h(512, '\0');
    const auto text = [&](std::size_t at, const std::string& s) { h.replace(at, s.size(), s); };
    char number[16];
    text(0, name.substr(0, 100));
    std::snprintf(number, sizeof number, "%07o", mode);
    text(100, number);
    std::snprintf(number, sizeof number, "%011llo", static_cast<unsigned long long>(size));
    text(124, number);
    text(148, "        ");
    h[156] = type;
    text(157, link.substr(0, 100));
    text(257, "ustar  ");
    unsigned sum = 0;
    for (const char c : h)
        sum += static_cast<unsigned char>(c);
    std::snprintf(number, sizeof number, "%06o", sum);
    text(148, number);
    h[154] = '\0';
    return h;
}
static std::string makeTar(const std::vector<Item>& items) {
    std::string t;
    const auto body = [&](const std::string& data) {
        t += data;
        t.resize((t.size() + 511) / 512 * 512);
    };
    for (const Item& i : items) {
        if (i.name.size() > 100) {
            t += tarHeader("././@LongLink", "", i.name.size() + 1, 'L', 0644);
            body(i.name + '\0');
        }
        const bool file = i.type == '0';
        t += tarHeader(i.name, file ? "" : i.data, file ? i.data.size() : 0, i.type, i.mode);
        if (file)
            body(i.data);
    }
    t.resize(t.size() + 1024);
    std::string gz("\x1f\x8b\x08\0\0\0\0\0\0\x03", 10);
    for (std::size_t at = 0; at < t.size(); at += 65535) {
        const std::size_t n = std::min<std::size_t>(65535, t.size() - at);
        gz += at + n == t.size() ? '\1' : '\0';
        put(gz, n, 2);
        put(gz, ~n, 2);
        gz.append(t, at, n);
    }
    put(gz, crc32(t), 4);
    put(gz, t.size(), 4);
    return gz;
}

struct Kind {
    Layout layout;
    const char* name;
    std::string program;
    std::string (*make)(const std::vector<Item>&);
};
static const Kind kKinds[] = {
    {Layout::WindowsZip, "zip", "awakening_of_mono.exe", &makeZip},
#ifndef _WIN32  // Windows makes no links without a right of its own
    {Layout::LinuxTree, "tar", "usr/bin/awakening_of_mono", &makeTar},
#endif
};

static std::vector<Item> goodItems(const Kind& k) {
    std::vector<Item> v = {{"top/" + k.program, "new program", '0', 0755},
                           {"top/README.txt", "new readme"},
                           {"top/assets/text/en.bin", "new text"},
                           {"top/assets/added.bin", std::string(200000, 'n')}};
    if (k.layout == Layout::LinuxTree) {
        v.push_back({"top/AppRun", "new apprun", '0', 0755});
        v.push_back({"top/usr/", "", '5', 0755});
        v.push_back({"top/.DirIcon", "README.txt", '2'});
        v.push_back({"top/usr/share/" + std::string(120, 'l') + "/x", "long name"});
    }
    return v;
}
using Tree = std::map<std::string, std::string>;
static Tree treeOf(const fs::path& root) {
    Tree t;
    for (const auto& e : fs::recursive_directory_iterator(root)) {
        const std::string name = e.path().lexically_relative(root).generic_string();
        if (name.find(".aom_update/") == std::string::npos && name != ".aom_files" &&
            !fs::is_directory(e.symlink_status()))
            t[name] = e.is_symlink() ? "-> " + fs::read_symlink(e.path()).string() : readFile(e.path());
    }
    return t;
}
// The old version with a player's files among its own.
static Place install(const fs::path& root, const Kind& k) {
    fs::remove_all(root);
    const std::string data = k.layout == Layout::LinuxTree ? "usr/bin/" : "";
    writeFile(root / k.program, "old program");
    writeFile(root / "README.txt", "old readme");
    writeFile(root / "assets/text/en.bin", "old text");
    writeFile(root / "assets/gone.bin", "of the old version only");
    if (k.layout == Layout::LinuxTree) {
        writeFile(root / "AppRun", "old apprun");
#ifndef _WIN32
        fs::create_symlink("assets/gone.bin", root / ".DirIcon");
#endif
    }
    for (const char* p : {"saves/page01/save.dat", "game_data/NICO.DAT", "characters/mono/a.bin", "mods/m/mod",
                          "texture_packs/p/t.dds", "Screenshots/1.png", "aom_settings.ini", "assets/mine.txt"})
        writeFile(root / (data + p), std::string("player's ") + p);
    Place place;
    place.layout = k.layout;
    place.root = root;
    fs::create_directories(place.staging());
    return place;
}
static std::atomic<bool> never{false};

static InstallResult unpackOf(const Place& place, const Kind& k, const std::vector<Item>& items) {
    writeFile(place.package(), k.make(items));
    return unpackPackage(place, never);
}

static void testArchives(const fs::path& dir) {
    for (const Kind& k : kKinds) {
        const std::string kind = std::string(k.name) + ": ";
        const Place place = install(dir / "root", k);
        const Tree before = treeOf(dir);
        const auto refused = [&](const std::string& what, const Item& extra) {
            std::vector<Item> items = goodItems(k);
            items.insert(items.begin() + 1, extra);
            check(unpackOf(place, k, items) == InstallResult::BadPackage, kind + what);
            check(!fs::exists(place.staging() / "files"), kind + what + " leaves nothing to install");
            check(treeOf(dir) == before, kind + what + " writes nothing outside");
        };
        for (const char* name :
             {"top/../../evil", "top/a/../../../evil", "../evil", "/evil", "C:/evil", "top/C:/evil",
              "top\\..\\..\\evil", "other/file", "file", "top//x", "top/./x", "top/a:stream", "top/nul", "top/TEXTUR~1",
              "top/com1.txt", "top/dot.", "top/README.TXT", "top/\x01", "top/\xC3\xA9"})
            refused(std::string("the name ") + name, {name, "x"});
        const std::string data = k.layout == Layout::LinuxTree ? "top/usr/bin/" : "top/";
        for (const char* name : {"saves/a", "SAVES/a", "game_data/a", "characters/a", "mods/a", "texture_packs/a",
                                 "screenshots/a", "aom_settings.ini", ".aom_update/plan"})
            refused(std::string("the player's ") + name, {data + name, "x"});
        for (const char* target : {"/etc", "..", "../..", "assets/../../x"})
            refused(std::string("a link to ") + target, {"top/link", target, '2'});
        if (k.layout == Layout::LinuxTree) {
            refused("a hard link", {"top/hard", "top/README.txt", '1'});
            refused("a device", {"top/device", "", '3'});
            std::vector<Item> items = goodItems(k);
            items.push_back({"top/way", "assets", '2'});
            items.push_back({"top/way/x", "x"});
            check(unpackOf(place, k, items) == InstallResult::BadPackage, kind + "a file through a link");
        }
        std::vector<Item> items = goodItems(k);
        items.erase(items.begin());
        check(unpackOf(place, k, items) == InstallResult::BadPackage, kind + "no program");
        const std::string whole = k.make(goodItems(k));
        for (std::size_t n = 0; n < whole.size(); n += whole.size() / 23) {
            writeFile(place.package(), whole.substr(0, n));
            check(unpackPackage(place, never) != InstallResult::Ok, kind + "cut short");
        }
        if (k.layout == Layout::WindowsZip) {
            std::vector<Item> items = goodItems(k);
            items[1].method = 12;
            const char* const hex =
                "425a6839314159265359cf15d97a0000039180400026031080200022069a7a10c08391e0cc82ee48a70a1219e2bb2f40";
            for (const char* p = hex; *p != 0; p += 2)
                items[1].packed += static_cast<char>(std::stoi(std::string(p, 2), nullptr, 16));
            check(unpackOf(place, k, items) == InstallResult::BadPackage, kind + "a file packed with BZip2");
        }
        std::string flipped = whole;
        flipped[whole.find("new text")] ^= 1;
        writeFile(place.package(), flipped);
        check(unpackPackage(place, never) == InstallResult::BadPackage, kind + "one bit changed");
        std::atomic<bool> stop{true};
        writeFile(place.package(), whole);
        check(unpackPackage(place, stop) == InstallResult::Cancelled || k.layout == Layout::LinuxTree,
              kind + "cancelled");
        check(treeOf(dir) == before, kind + "the old version is untouched");
    }
}

// --- The swap ---

static void expectNew(const fs::path& root, const Kind& k, Tree before, const std::string& what) {
    for (const Item& i : goodItems(k))
        if (i.type != '5')
            before[i.name.substr(4)] = i.type == '2' ? "-> " + i.data : i.data;
    check(treeOf(root) == before, what + ": the new version, and every other file as it was");
#ifndef _WIN32
    struct stat s;
    check(stat((root / k.program).c_str(), &s) != 0 || k.layout == Layout::WindowsZip || (s.st_mode & 0777) == 0755,
          what + ": the program can be run");
    check(stat((root / "README.txt").c_str(), &s) == 0 && (s.st_mode & 0111) == 0, what + ": a text cannot");
#endif
}

static int runSelf(const std::vector<std::string>& args);
static fs::path self;

// `program --wait`, until this ends.
struct Background {
#ifdef _WIN32
    HANDLE process;
    explicit Background(const fs::path& program)
        : process(reinterpret_cast<HANDLE>(
              _wspawnl(_P_NOWAIT, program.c_str(), (L"\"" + program.wstring() + L"\"").c_str(), L"--wait", nullptr))) {
        Sleep(300);
    }
    ~Background() {
        TerminateProcess(process, 0);
        WaitForSingleObject(process, INFINITE);
        CloseHandle(process);
    }
#else
    pid_t process;
    explicit Background(const fs::path& program) : process(fork()) {
        if (process == 0) {
            execl(program.c_str(), program.c_str(), "--wait", nullptr);
            _exit(127);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }
    ~Background() {
        kill(process, SIGKILL);
        waitpid(process, nullptr, 0);
    }
#endif
};

static void testSwap(const fs::path& dir) {
    for (const Kind& k : kKinds) {
        const std::string kind = std::string(k.name) + ": ";
        const fs::path root = dir / "swap";
        Place place = install(root, k);
        const Tree before = treeOf(root);
        check(unpackOf(place, k, goodItems(k)) == InstallResult::Ok, kind + "unpack");
        int files = 0;
        check(swapFiles(place, "", [&](int) { ++files; }) == InstallResult::Ok, kind + "swap");
        expectNew(root, k, before, kind + "swap");
        check(recoverInstall(place) && !fs::exists(place.staging()), kind + "the next start cleans up");
        expectNew(root, k, before, kind + "after the next start");

        // A folder where a file has to go cannot be replaced: everything before it goes back.
        place = install(root, k);
        fs::create_directories(root / "assets/added.bin/full");
        const Tree blocked = treeOf(root);
        check(unpackOf(place, k, goodItems(k)) == InstallResult::Ok, kind + "unpack");
        check(swapFiles(place, "") == InstallResult::Failed && treeOf(root) == blocked,
              kind + "a failure is taken back");
        check(!recoverInstall(place) && treeOf(root) == blocked, kind + "the next start says so");
        check(recoverInstall(place) && !fs::exists(place.staging()), kind + "once");
#ifdef _WIN32
        // A file another program holds open.
        place = install(root, k);
        check(unpackOf(place, k, goodItems(k)) == InstallResult::Ok, kind + "unpack");
        const HANDLE h = CreateFileW((root / "README.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                     OPEN_EXISTING, 0, nullptr);
        check(swapFiles(place, "") == InstallResult::Failed && treeOf(root) == before,
              kind + "a locked file is taken back");
        CloseHandle(h);

        // Open in a way that lets it be renamed but not replaced, as every file is on some disks.
        place = install(root, k);
        check(unpackOf(place, k, goodItems(k)) == InstallResult::Ok, kind + "unpack");
        const HANDLE open =
            CreateFileW((root / "README.txt").c_str(), GENERIC_READ,
                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        check(swapFiles(place, "") == InstallResult::Ok, kind + "a file that can only be moved away");
        expectNew(root, k, before, kind + "a file that can only be moved away");
        CloseHandle(open);

        // The same on the way back.
        place = install(root, k);
        fs::create_directories(root / "assets/added.bin/full");
        const Tree full = treeOf(root);
        check(unpackOf(place, k, goodItems(k)) == InstallResult::Ok, kind + "unpack");
        HANDLE fresh = INVALID_HANDLE_VALUE;
        const auto hold = [&](int i) {
            if (i == 0)
                fresh = CreateFileW((root / "README.txt").c_str(), GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0,
                                    nullptr);
        };
        check(swapFiles(place, "", hold) == InstallResult::Failed && fresh != INVALID_HANDLE_VALUE &&
                  treeOf(root) == full,
              kind + "and back again");
        CloseHandle(fresh);

        // The new program cannot be moved for a while, and the old one runs: its name is there all the time.
        for (const bool link : {true, false}) {
            const std::string what = kind + (link ? "" : "without hard links: ");
            place = install(root, k);
            fs::copy_file(self, root / k.program, fs::copy_options::overwrite_existing);
            if (!link)
                SetFileAttributesW((root / k.program).c_str(), FILE_ATTRIBUTE_READONLY);
            const Tree running = treeOf(root);
            const Background old(root / k.program);
            check(unpackOf(place, k, goodItems(k)) == InstallResult::Ok, what + "unpack");
            const HANDLE fresh = CreateFileW((place.staging() / "new" / k.program).c_str(), GENERIC_READ,
                                             FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            std::atomic<bool> over{false};
            int missing = 0;
            std::thread watch([&] {
                for (; !over; Sleep(1))
                    missing += !fs::exists(root / k.program);
            });
            check(swapFiles(place, "") == InstallResult::Failed && treeOf(root) == running,
                  what + "a program that cannot be replaced is as it was");
            over = true;
            watch.join();
            check(!link || missing == 0, what + "the program is there while it is replaced");
            CloseHandle(fresh);
            check(!recoverInstall(place) && openStaging(place) &&
                      unpackOf(place, k, goodItems(k)) == InstallResult::Ok &&
                      swapFiles(place, "") == InstallResult::Ok && readFile(root / k.program) == "new program",
                  what + "a running program is replaced");
        }
#endif

        // The process ends without a word after each file in turn.
        for (int at = 0; at < files; ++at) {
            const std::string what = kind + "killed after file " + std::to_string(at + 1);
            place = install(root, k);
            check(unpackOf(place, k, goodItems(k)) == InstallResult::Ok, what);
            check(runSelf({"--kill-swap", root.string(), k.name, std::to_string(at)}) == 9, what + " (the kill)");
            check(readFile(root / k.program) == (at + 1 < files ? "old program" : "new program"),
                  what + ": the program changes last");
            const bool last = at + 1 == files;
            check(recoverInstall(place) == last, what + ": what the next start says");
            if (last)
                expectNew(root, k, before, what);
            else
                check(treeOf(root) == before, what + ": the old version is back");
            check(!fs::exists(place.staging()), what + ": nothing is left over");
        }
        // Between the two moves of one file, forwards or backwards: the old one is out, the new one not in.
        place = install(root, k);
        check(unpackOf(place, k, goodItems(k)) == InstallResult::Ok, kind + "unpack");
        fs::rename(place.staging() / "files", place.staging() / "plan");
        fs::create_directories(place.staging() / "old/assets/text");
        fs::rename(root / "assets/text/en.bin", place.staging() / "old/assets/text/en.bin");
        check(!recoverInstall(place) && treeOf(root) == before, kind + "killed between two moves");

        // A list that cannot be used.
        place = install(root, k);
        check(unpackOf(place, k, goodItems(k)) == InstallResult::Ok, kind + "unpack");
        writeFile(place.staging() / "files", "../evil\n");
        check(swapFiles(place, "") == InstallResult::Failed && treeOf(root) == before, kind + "no plan, no swap");
        check(!recoverInstall(place) && recoverInstall(place), kind + "and the next start says so, once");

        // Unpacked, never swapped.
        place = install(root, k);
        check(unpackOf(place, k, goodItems(k)) == InstallResult::Ok, kind + "unpack");
        {
            const StagingLock lock(place);
            check(lock.held() && !StagingLock(place).held(), kind + "one process at a time");
            check(recoverInstall(place) && fs::exists(place.staging() / "files"),
                  kind + "another copy's update is left alone");
        }
        check(recoverInstall(place) && treeOf(root) == before && !fs::exists(place.staging()),
              kind + "an unused download");
    }
}

// Two updates while a copy of the first version still runs, as the one does that waits for the restarted game.
static void testSecondUpdate(const fs::path& dir) {
    for (const Kind& k : kKinds) {
        const std::string kind = std::string(k.name) + ": ";
        const fs::path root = dir / "second";
        const Place place = install(root, k);
        fs::copy_file(self, root / k.program, fs::copy_options::overwrite_existing);
        const Background first(root / k.program);
        const auto update = [&](const std::string& version, const std::function<void()>& before) {
            std::vector<Item> items = goodItems(k);
            for (Item& i : items)
                if (i.type == '0')
                    i.data += version;
            writeFile(place.package(), "");
            check(prepareStaging(place, 1000) == InstallResult::Ok && unpackOf(place, k, items) == InstallResult::Ok,
                  kind + "a second update can be prepared");
            before();
            return swapFiles(place, "");
        };
        check(update("2", [] {}) == InstallResult::Ok && readFile(root / k.program) == "new program2",
              kind + "an update while the old version runs");
        const Tree second = treeOf(root);
        check(update("3",
                     [&] {
                         fs::remove(root / "assets/added.bin");
                         fs::create_directories(root / "assets/added.bin/full");
                     }) == InstallResult::Failed,
              kind + "the second update is stopped");
        fs::remove_all(root / "assets/added.bin");
        writeFile(root / "assets/added.bin", second.at("assets/added.bin"));
        check(treeOf(root) == second,
              kind + "a second update is taken back to the first one, not to the version before");
        check(update("3", [] {}) == InstallResult::Ok && readFile(root / k.program) == "new program3" &&
                  readFile(root / "README.txt") == "new readme3",
              kind + "a second update");
        check(recoverInstall(place) && readFile(root / k.program) == "new program3", kind + "the start after it");
    }
}

// Files the new version no longer has.
static void testDropped(const fs::path& dir) {
    for (const Kind& k : kKinds) {
        const std::string kind = std::string(k.name) + ": ";
        const fs::path root = dir / "dropped";
        Place place;
        const auto update = [&](const std::vector<Item>& items, const std::function<void(int)>& moved) {
            check(openStaging(place) && unpackOf(place, k, items) == InstallResult::Ok, kind + "unpack");
            return swapFiles(place, "", moved);
        };
        const auto first = [&] {
            place = install(root, k);
            std::vector<Item> items = goodItems(k);
            items.push_back({"top/assets/licenses/deep/old.txt", "dropped"});
            items.push_back({"top/assets/text/xx.bin", "dropped"});
            items.push_back({"top/assets/TEXT2/other.bin", "dropped"});
            check(update(items, {}) == InstallResult::Ok && recoverInstall(place), kind + "the version before");
            writeFile(root / "assets/TEXT2/mine.txt", "player's");
        };
        first();
        const Tree before = treeOf(root);
        Tree after = before;
        for (const char* name : {"assets/licenses/deep/old.txt", "assets/text/xx.bin", "assets/TEXT2/other.bin"})
            check(after.erase(name) == 1, kind + name + std::string(" was installed"));
        int files = 0;
        check(update(goodItems(k), [&](int) { ++files; }) == InstallResult::Ok && treeOf(root) == after,
              kind + "a dropped file goes, and no other");
        check(!fs::exists(root / "assets/licenses"), kind + "with the folders it leaves empty");
        check(recoverInstall(place) && treeOf(root) == after, kind + "after the next start");
        check(files == static_cast<int>(goodItems(k).size()) + 3 - (k.layout == Layout::LinuxTree ? 1 : 0),
              kind + "each is one step of the swap");
        for (int at = 0; at < files; ++at) {
            const std::string what = kind + "with dropped files, killed after file " + std::to_string(at + 1);
            first();
            check(openStaging(place) && unpackOf(place, k, goodItems(k)) == InstallResult::Ok, what);
            check(runSelf({"--kill-swap", root.string(), k.name, std::to_string(at)}) == 9, what + " (the kill)");
            const bool last = at + 1 == files;
            check(recoverInstall(place) == last && treeOf(root) == (last ? after : before), what);
            check(fs::exists(root / "assets/licenses") != last, what + ": the folders");
        }
        first();
        fs::remove(root / "assets/added.bin");
        fs::create_directories(root / "assets/added.bin/full");
        const Tree blocked = treeOf(root);
        check(update(goodItems(k), {}) == InstallResult::Failed && treeOf(root) == blocked,
              kind + "a dropped file comes back when the swap is taken back");

        // The list is only a file in the game's folder.
        const std::string data = k.layout == Layout::LinuxTree ? "usr/bin/" : "";
        for (const std::string& line :
             {std::string("../victim.txt"), data + "saves/page01/save.dat", data + "aom_settings.ini",
              std::string("assets"), std::string("*assets/licenses/deep/old.txt"), data + "TEXTUR~1/p/t.dds",
              data + "disc.iso", std::string("other/disc.iso"), std::string("disc.iso"), std::string("no newline")}) {
            first();
            writeFile(dir / "victim.txt", "keep");
            for (const std::string& disc : {std::string("disc.iso"), std::string("other/disc.iso"), data + "disc.iso"})
                writeFile(root / disc, "player's");
            const Tree beside = treeOf(root);
            writeFile(root / ".aom_files",
                      line == "no newline" ? "assets/licenses/deep/old.txt\nassets/mi" : line + "\n");
            check(update(goodItems(k), {}) == InstallResult::Ok && treeOf(root) == beside &&
                      readFile(dir / "victim.txt") == "keep",
                  kind + "a list that names " + line);
        }
    }
}

// What somebody else has put where the staging folder goes.
static void testPlanted(const fs::path& dir) {
    const fs::path root = dir / "planted";
    fs::remove_all(root);
    writeFile(dir / "victim/kept/a", "keep");
    writeFile(root / "README.txt", "old readme");
    Place place;
    place.root = root;
    place.layout = Layout::WindowsZip;
#ifdef _WIN32
    const std::wstring link =
        L"mklink /J \"" + place.staging().wstring() + L"\" \"" + (dir / "victim").wstring() + L"\" >nul";
    _wsystem(link.c_str());
#else
    fs::create_directory_symlink("../victim", place.staging());
#endif
    check(fs::exists(place.staging() / "kept/a"), "the link is there");
    check(!openStaging(place), "a link is no staging folder");
    check(recoverInstall(place) && readFile(dir / "victim/kept/a") == "keep", "what a link leads to is left alone");
    fs::remove(place.staging());
    check(openStaging(place) && openStaging(place), "a folder of its own is");
    fs::remove_all(place.staging());
#ifndef _WIN32
    const auto plant = [&](const char* name) {
        writeFile(place.staging() / "old" / name, "HOSTILE");
        writeFile(place.staging() / "new" / name, "x");
        writeFile(place.staging() / "plan", std::string(name) + "\n");
    };
    struct stat s;
    check(openStaging(place) && stat(place.staging().c_str(), &s) == 0 && (s.st_mode & 0777) == 0700,
          "nobody else can look into the staging folder");
    chmod(root.c_str(), 0755);
    plant("README.txt");
    chmod(place.staging().c_str(), 0777);
    check(!openStaging(place), "a staging folder everybody can write to is not used");
    check(recoverInstall(place) && readFile(root / "README.txt") == "old readme", "nor is a plan in it");
    // As on a disk without modes, where everybody can change the game itself too.
    chmod(root.c_str(), 0777);
    check(openStaging(place), "a staging folder as open as the game's own");
    chmod(root.c_str(), 01777);
    check(!openStaging(place), "a folder in which each may only change what is his own");
    chmod(root.c_str(), 0755);
    fs::remove_all(place.staging());

    place.layout = Layout::AppImage;
    place.appImage = root / "Game.AppImage";
    writeFile(place.appImage, "genuine");
    check(openStaging(place), "the AppImage's staging folder");
    plant("Game.AppImage");
    check(recoverInstall(place) && readFile(place.appImage) == "genuine" && !fs::exists(place.staging()),
          "an AppImage is replaced by no plan");
    check(openStaging(place), "the AppImage's staging folder");
    writeFile(place.package(), "new image");
    const std::string sha256 = fileSha256(place.package(), never);
    writeFile(place.package(), "bad image");
    check(swapFiles(place, sha256) == InstallResult::Failed && readFile(place.appImage) == "genuine",
          "an AppImage changed after it was checked");
    check(!recoverInstall(place) && recoverInstall(place), "the next start says so, once");
    check(openStaging(place), "the AppImage's staging folder");
    writeFile(place.package(), "new image");
    check(swapFiles(place, sha256) == InstallResult::Ok && readFile(place.appImage) == "new image",
          "an AppImage as it was checked");
#endif
}

// A new version is run before it goes in.
static void testTry(const fs::path& dir) {
    const auto say = [](const char* how) {
#ifdef _WIN32
        _putenv_s("AOM_TEST_LIST", how);
#else
        setenv("AOM_TEST_LIST", how, 1);
#endif
    };
#ifdef _WIN32
    const Kind& k = kKinds[0];
    const fs::path program = k.program;
#else
    const Kind& k = kKinds[1];
    const fs::path program = "AppRun";
#endif
    const Place place = install(dir / "try", k);
    const fs::path fresh = place.staging() / "new" / program;
    check(tryProgram(place, never) == InstallResult::Failed, "no program at all");
    writeFile(fresh, "no program");
    fs::permissions(fresh, fs::perms(0755));
    check(tryProgram(place, never) == InstallResult::Failed, "a file that is no program");
    fs::copy_file(self, fresh, fs::copy_options::overwrite_existing);
    check(tryProgram(place, never) == InstallResult::Ok, "a program that runs");
    say("fail");
    check(tryProgram(place, never) == InstallResult::Failed, "a program that ends with an error");
    say("hang");
    const auto start = std::chrono::steady_clock::now();
    check(tryProgram(place, never, 1000) == InstallResult::Failed, "a program that does not end");
    std::atomic<bool> stop{false};
    std::thread later([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        stop = true;
    });
    check(tryProgram(place, stop) == InstallResult::Cancelled, "cancelled while it runs");
    later.join();
    check(std::chrono::steady_clock::now() - start < std::chrono::seconds(8), "neither is waited for");
    std::error_code ec;
    check(fs::remove(fresh, ec), "nor left running");
    say("");
}

// Copies that start (and clean up) and copies that update, all at once: an updating one is alone in the staging folder.
static void testLock(const fs::path& dir) {
    Place place;
    place.layout = Layout::WindowsZip;
    place.root = dir / "lock";
    fs::create_directories(place.root);
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    std::atomic<int> inside{0}, updates{0}, together{0};
    std::vector<std::thread> copies;
    for (int i = 0; i < 8; ++i)
        copies.emplace_back([&, i] {
            while (std::chrono::steady_clock::now() < until) {
                if (i % 2 == 0) {
                    recoverInstall(place);
                    continue;
                }
                if (!openStaging(place))
                    continue;
                const StagingLock lock(place);
                if (!lock.held())
                    continue;
                together += inside++ != 0;
                ++updates;
                std::this_thread::sleep_for(std::chrono::microseconds(50));
                --inside;
            }
        });
    for (std::thread& t : copies)
        t.join();
    check(updates > 0 && together == 0,
          "one update at a time: " + std::to_string(together) + " of " + std::to_string(updates) + " were not alone");
}

// --- A whole update, as the game ---

static int startProgram(const fs::path& program, const std::vector<std::string>& args) {
#ifdef _WIN32
    std::vector<std::wstring> wide = {L"\"" + program.wstring() + L"\""};
    for (const std::string& a : args)
        wide.push_back(L"\"" + fs::path(a).wstring() + L"\"");
    std::vector<const wchar_t*> argv;
    for (const std::wstring& w : wide)
        argv.push_back(w.c_str());
    argv.push_back(nullptr);
    return static_cast<int>(_wspawnv(_P_WAIT, program.c_str(), argv.data()));
#else
    const pid_t child = fork();
    if (child == 0) {
        std::vector<char*> argv = {const_cast<char*>(program.c_str())};
        for (const std::string& a : args)
            argv.push_back(const_cast<char*>(a.c_str()));
        argv.push_back(nullptr);
        execv(program.c_str(), argv.data());
        _exit(127);
    }
    int status = 0;
    waitpid(child, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
}
static int runSelf(const std::vector<std::string>& args) {
    return startProgram(self, args);
}

// --game [quit MS]: goes as far as AOM_UPDATE_AUTORUN says, or leaves after MS milliseconds, whatever is under way.
static int game(int argc, char** argv) {
    const std::string upTo = std::getenv("AOM_UPDATE_AUTORUN") ? std::getenv("AOM_UPDATE_AUTORUN") : "";
    boot();
    const int quit = argc > 3 && std::strcmp(argv[2], "quit") == 0 ? std::atoi(argv[3]) : 0;
    const auto start = std::chrono::steady_clock::now();
    const auto ms = [&] {
        return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    };
    if (std::getenv("AOM_TEST_SECOND_RUN")) {
        std::printf("second run: enabled %d state %d extracted %d\n", enabled(), static_cast<int>(status().state),
                    std::getenv("APPIMAGE_EXTRACT_AND_RUN") != nullptr);
        return 0;
    }
    Status s;
    for (;; std::this_thread::sleep_for(std::chrono::milliseconds(5))) {
        s = status();
        if (restartRequested() || !enabled() || (quit ? ms() >= quit : ms() > 60000))
            break;
        if (!quit && (s.state == State::UpToDate || s.state == State::Failed ||
                      (s.state == State::Available && (upTo == "check" || !s.release->inGame)) ||
                      (s.state == State::Ready && upTo == "download")))
            break;
    }
    const auto leaving = ms();
    shutdown();
    std::printf(
        "first run: enabled %d state %d fail %d version %s ingame %d why %d done %llu of %llu, left in %lld ms\n",
        enabled(), static_cast<int>(s.state), static_cast<int>(s.fail), s.release ? s.release->version.c_str() : "-",
        s.release ? s.release->inGame : 0, s.release ? static_cast<int>(s.release->why) : 0,
        static_cast<unsigned long long>(s.done), static_cast<unsigned long long>(s.total),
        static_cast<long long>(ms() - leaving));
    std::fflush(stdout);
    if (!restartRequested() && s.state == State::Ready) {
        const Place place = findPlace();
        const bool kept = fs::exists(place.package());
        std::printf("package kept %d, free for another run %d\n", kept,
                    openStaging(place) && StagingLock(place).held());
        std::fflush(stdout);
    }
    if (!restartRequested())
        std::_Exit(0);
    std::printf("swapped: %d\n", swapNow());
    std::fflush(stdout);
#ifdef _WIN32
    _putenv_s("AOM_TEST_SECOND_RUN", "1");
#else
    setenv("AOM_TEST_SECOND_RUN", "1", 1);
#endif
    std::_Exit(startProgram(programToStart(), {"--game"}));
}

int main(int argc, char** argv) {
    self = fs::absolute(argv[0]);
#ifdef _WIN32
    if (!self.has_extension())
        self += ".exe";
#endif
    if (argc > 1 && std::strcmp(argv[1], "--game") == 0)
        return game(argc, argv);
    if (argc > 1 && std::strcmp(argv[1], "--list") == 0) {  // what the updater asks a new version
        const std::string how = std::getenv("AOM_TEST_LIST") ? std::getenv("AOM_TEST_LIST") : "";
        if (how == "hang")
            std::this_thread::sleep_for(std::chrono::seconds(20));
        if (how == "extracted")  // an AppImage on a system that cannot mount it
            return std::getenv("APPIMAGE_EXTRACT_AND_RUN") ? 0 : 127;
        return how == "fail" ? 3 : 0;
    }
    if (argc > 1 && std::strcmp(argv[1], "--wait") == 0) {
        std::this_thread::sleep_for(std::chrono::seconds(60));
        return 0;
    }
    if (argc > 1 && std::strcmp(argv[1], "--verify") == 0) {  // --verify JSON SIGNATURE KEY(hex): another tool's files
        PublicKey key{};
        std::memcpy(key.data(), hex(argv[4]).data(), key.size());
        const std::string json = readFile(argv[2]);
        Manifest m;
        const bool ok = signatureValid({key}, json, readFile(argv[3])) && parseManifest(json, m) == ManifestResult::Ok;
        std::printf("%s %s, %zu files, notes %zu bytes\n", ok ? "ok" : "refused", m.version.c_str(), m.files.size(),
                    m.notes.size());
        return ok ? 0 : 1;
    }
    if (argc > 2 && std::strcmp(argv[1], "--get") == 0) {  // --get URL [MS]: a server and its certificate, MS for all
        std::uint64_t size = 0;
        HttpRequest r;
        r.url = argv[2];
        r.maxBytes = 1u << 30;
        r.totalMs = argc > 3 ? std::atoi(argv[3]) : 0;
        r.loopbackHttp = true;
        r.write = [&size](const void*, std::size_t n) {
            size += n;
            return true;
        };
        int code = 0;
        const HttpResult result = httpGet(r, never, code);
        std::printf("result %d, status %d, %llu bytes\n", static_cast<int>(result), code,
                    static_cast<unsigned long long>(size));
        return static_cast<int>(result);
    }
    if (argc > 4 && std::strcmp(argv[1], "--kill-swap") == 0) {
        Place place;
        place.root = argv[2];
        place.layout = std::strcmp(argv[3], "zip") == 0 ? Layout::WindowsZip : Layout::LinuxTree;
        const int at = std::atoi(argv[4]);
        swapFiles(place, "", [at](int i) {
            if (i == at)
                std::_Exit(9);
        });
        return 0;
    }
    if (argc < 2) {
        std::printf("usage: test_update FOLDER\n");
        return 2;
    }
    const fs::path dir = fs::absolute(argv[1]) / "aom_test_update";
    fs::remove_all(dir);
    testSignature();
    testVersions();
    testManifest();
    testUrls();
    testArchives(dir);
    testSwap(dir);
    testSecondUpdate(dir);
    testDropped(dir);
    testPlanted(dir);
    testLock(dir);
    testTry(dir);
    boot();
#if AOM_OFFICIAL_RELEASE
    // Whatever tests/update_test.py puts into the environment.
    check(enabled() == anyKeyUsable(releaseKeys()), "an official release listens to its own keys only");
#else
    check(enabled() == (std::getenv("AOM_UPDATE_URL") != nullptr), "a developer's build updates only when told to");
    check(enabled() || (!startCheck(true, Channel::Stable) && !startCheck(false, Channel::Stable)),
          "and sends nothing");
#endif
    Config zeros;
    zeros.on = zeros.automatic = true;
    zeros.keys = {PublicKey{}, PublicKey{}};
    zeros.version = "1.0.0";
    bootWith(zeros);
    check(!enabled() && !startCheck(false, Channel::Stable), "only all-zero keys: no updates at all");
    fs::remove_all(dir);
    std::printf(failed ? "%d checks failed\n" : "test_update: ok\n", failed);
    return failed ? 1 : 0;
}
