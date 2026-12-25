// The GitHub addresses the game opens (src/kernel/platform/issue_url_backend.h): encoding, the length limit, the order
// of cutting and its marks, for all five forms.
//   test_issue_url          exit 0 ok / 1 failed
//   test_issue_url --urls   prints one address a line for tests/issue_url_roundtrip.test.js
#include <cstdio>
#include <cstring>

#include "../src/kernel/platform/issue_url_backend.h"

using namespace kernel::platform::issue_url;

static int failed = 0;
static void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL %s\n", what);
        ++failed;
    }
}

static std::string value(const std::string& url, const char* id) {
    const std::string key = std::string("&") + id + "=";
    const std::size_t at = url.find(key);
    if (at == std::string::npos)
        return "<absent>";
    const std::size_t from = at + key.size();
    const std::string raw = url.substr(from, url.find('&', from) - from);
    std::string out;
    for (std::size_t i = 0; i < raw.size(); ++i)
        if (raw[i] == '%') {
            out += static_cast<char>(std::stoi(raw.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else {
            out += raw[i];
        }
    return out;
}

static std::string repeat(const char* stem, int n, int pad) {
    std::string out;
    for (int i = 0; i < n; ++i)
        out +=
            (i ? "\n" : "") + std::string(stem) + std::to_string(i) + " " + std::string(static_cast<size_t>(pad), 'x');
    return out;
}
static bool endsWith(const std::string& s, const std::string& e) {
    return s.size() >= e.size() && s.compare(s.size() - e.size(), e.size(), e) == 0;
}

static const char* const kCanonical =
    "EXCEPTION_ACCESS_VIOLATION|bossClimbUpdate|playerGripMove|playerUpdate|gameObjExec|stageMain|modded|debug";

static Fields crashFields() {
    return {{"version", "v0.1.0-dev.42+abc1234"},
            {"signature", std::string("bb2dab35 modded debug\n") + kCanonical},
            {"hardware", "OS: Windows 11\nCPU: 8 cores, 16 threads\nRAM: 32 GB\nGPU: NVIDIA GeForce RTX 3060\n"
                         "Driver: 566.36\nRenderer: Vulkan (fallback from D3D11)\nResolution: 1920x1080"},
            {"game_state", "Where: Valus\nMode: Normal\nSession: 0:42:10"},
            {"mod_list", "fox_colossus 1.2.0\nbeach_episode 0.3"},
            {"debug_used", "warp\nfree_camera"},
            {"stack",
             "ntdll RtlUserThreadStart\nbossClimbUpdate\nplayerGripMove\nplayerUpdate\ngameObjExec\nstageMain\n"
             "schedulerRun\nmain"},
            {"log_tail", "[stage] loaded: Valus & \"#1\" 100%\n ### heading\n\xE5\xB7\xA8\xE5\x83\x8F"}};
}
static Fields bigFields() {
    Fields f = crashFields();
    f["log_tail"] = repeat("log", 50, 300);
    return f;
}

int main(int argc, char** argv) {
    const Fields f = crashFields();
    if (argc > 1 && std::strcmp(argv[1], "--urls") == 0) {
        Fields all = f;
        all["settings"] = "Resolution: 1920x1080\nVSync: on";
        all["mod_api_version"] = "2";
        std::printf("%s\n%s\n", crash(f, kCanonical, "bb2dab35").c_str(),
                    crash(bigFields(), kCanonical, "bb2dab35").c_str());
        for (Form k : {Form::Bug, Form::Ps2Difference, Form::Performance, Form::Mods})
            std::printf("%s\n", report(k, all).c_str());
        return 0;
    }

    check(encode("a b\r\n&=%#+/~-_.") == "a%20b%0A%26%3D%25%23%2B%2F~-_.", "encode reserved characters");
    check(encode("\xC3\xA9") == "%C3%A9", "encode UTF-8");
    check(encode("a\xFF\xC3") == "a%3F%3F", "encode a broken sequence");

    std::string u = crash(f, kCanonical, "bb2dab35");
    check(u.rfind("https://github.com/awakening-of-mono/awakening-of-mono/issues/new?template=crash.yml&title=", 0) == 0, "base");
    check(value(u, "title") == "[Crash] EXCEPTION_ACCESS_VIOLATION in bossClimbUpdate [sig:bb2dab35]", "title");
    for (const auto& [id, text] : f)
        check(value(u, id.c_str()) == text, id.c_str());
    check(u.find("lines cut") == std::string::npos, "nothing cut when it fits");
    check(crashTitle("abort|none|modded", "00000000") == "[Crash] abort [sig:00000000]", "title without a frame");

    Fields heading = f;
    heading["log_tail"] = "a\n### Stack trace\nb";
    check(value(crash(heading, kCanonical, "bb2dab35"), "log_tail") == "a\n ### Stack trace\nb", "heading in a log");

    // 1. The log alone, oldest lines first.
    u = crash(bigFields(), kCanonical, "bb2dab35");
    const std::string log = value(u, "log_tail");
    check(u.size() < kMaxUrl && u.size() > kMaxUrl - 400, "log cut no more than needed");
    check(log.find("log0 ") == std::string::npos && log.find("log49 ") != std::string::npos, "oldest log lines go");
    check(endsWith(log, " lines cut]") && log.find("\n[... ") != std::string::npos, "log mark");
    check(value(u, "stack") == f.at("stack"), "stack whole while the log can be cut");

    // 2. The log gone, then the stack from the bottom.
    Fields b = f;
    b["log_tail"] = repeat("log", 50, 100);
    b["stack"] = f.at("stack") + "\n" + repeat("deep", 100, 150);
    u = crash(b, kCanonical, "bb2dab35");
    check(u.size() < kMaxUrl, "stack cut fits");
    check(value(u, "log_tail") == "[... 50 lines cut]", "log cut to nothing");
    check(value(u, "stack").find("deep0 ") != std::string::npos &&
              value(u, "stack").find("deep99 ") == std::string::npos,
          "bottom frames go first");
    check(value(u, "game_state") == f.at("game_state"), "place whole while the stack can be cut");

    // 3. The stack down to its signature frames, then the place, the mods and the debug options.
    b["game_state"] = "Where: Valus\n" + repeat("place", 40, 60);
    b["mod_list"] = repeat("mod", 200, 60);
    b["debug_used"] = repeat("option", 200, 60);
    u = crash(b, kCanonical, "bb2dab35");
    check(u.size() < kMaxUrl, "everything cut fits");
    const std::string stack = value(u, "stack");
    check(stack.find("stageMain") != std::string::npos && stack.find("schedulerRun") == std::string::npos,
          "stack keeps its signature frames");
    check(value(u, "game_state") == "Where: Valus\n[... 40 lines cut]", "place cut to its first line");
    check(value(u, "mod_list").rfind("mod0 ", 0) == 0 && endsWith(value(u, "mod_list"), "[... 199 lines cut]"),
          "mods cut to the first line before the debug options are touched");
    check(value(u, "debug_used").find("option1 ") != std::string::npos, "debug options cut last, only as needed");
    check(value(u, "signature") == f.at("signature") && value(u, "hardware") == f.at("hardware"), "never cut");

    // A single line longer than the limit.
    b["game_state"] = std::string(20000, 'y');
    u = crash(b, kCanonical, "bb2dab35");
    check(u.size() < kMaxUrl && value(u, "signature") == f.at("signature"), "one huge line");

    // The short address for a system that takes no more.
    u = crash(bigFields(), kCanonical, "bb2dab35", 2048);
    check(u.size() < 2048 && value(u, "signature") == f.at("signature") && value(u, "stack") != "<absent>", "short");

    Fields hand = f;
    hand["settings"] = repeat("setting", 300, 40);
    hand["mod_api_version"] = "2";
    u = report(Form::Bug, hand);
    check(u.find("template=bug.yml&version=") != std::string::npos && value(u, "hardware") == f.at("hardware"), "bug");
    check(u.find("signature") == std::string::npos && u.find("log_tail") == std::string::npos,
          "bug has no crash fields");
    check(report(Form::Ps2Difference, hand).find("template=ps2-difference.yml&version=") != std::string::npos, "ps2");
    u = report(Form::Performance, hand);
    check(u.size() < kMaxUrl && endsWith(value(u, "settings"), " lines cut]"), "performance settings cut");
    check(value(u, "hardware") == f.at("hardware"), "performance hardware whole");
    u = report(Form::Mods, hand);
    check(value(u, "mod_api_version") == "2" && value(u, "mod_list") == f.at("mod_list") &&
              value(u, "hardware") == "<absent>",
          "mods");

    check(search("6582d9b9") == "https://github.com/awakening-of-mono/awakening-of-mono/issues?q=is%3Aissue%206582d9b9", "search");
    check(search("6582d9b9&x").empty() && search("").empty(), "search refuses anything but a signature");

    std::printf(failed ? "%d failed\n" : "ok\n", failed);
    return failed ? 1 : 0;
}
