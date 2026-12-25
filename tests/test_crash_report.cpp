// The crash report rules and files (src/kernel/debug/crash_report_writer.h): the plan's worked signatures, function
// names, scrubbing and the state of the last run. test_crash_report <folder> [step]: a step is one process's run.
#include "../src/kernel/debug/crash_report_writer.h"
#include "../src/kernel/debug/crash_reports.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>

using namespace kernel::debug;

static int g_failed = 0, g_checks = 0;

static void same(const char* what, const std::string& got, const std::string& want) {
    ++g_checks;
    if (got == want)
        return;
    ++g_failed;
    std::printf("FAIL %s\n  got:  %s\n  want: %s\n", what, got.c_str(), want.c_str());
}

static ReportStack stackOf(std::initializer_list<const char*> names) {
    static ReportStack s;
    s = ReportStack();
    for (const char* n : names) {
        ReportFrame& f = s.frame[s.count++];
        f.ours = n[0] != '!';
        std::snprintf(f.name, sizeof f.name, "%s", f.ours ? n : n + 1);
        std::snprintf(f.module, sizeof f.module, "%s", f.ours ? "awakening_of_mono" : "ntdll.dll");
        f.offset = 0x1000u + static_cast<unsigned>(s.count);
    }
    return s;
}

static std::string signature(const ReportStack& s, bool modded, bool debugUsed, std::string* canon = nullptr) {
    char c[2048], top[256], sig[9];
    const std::size_t n =
        canonicalString("EXCEPTION_ACCESS_VIOLATION", s, modded, debugUsed, c, sizeof c, top, sizeof top);
    sha1Hex8(c, n, sig);
    if (canon)
        *canon = c;
    return sig;
}

static std::string bare(const char* n) {
    char b[256];
    bareFunctionName(n, b, sizeof b);
    return b;
}

static void rules() {
    const ReportStack plan = stackOf({"!RtlFoo", "gamecore::bossClimbUpdate", "playerGripMove", "!Sleep",
                                      "gamecore::player::playerUpdate<int>", "gameObjExec", "stageMain", "main"});
    same("signature", signature(plan, false, false), "6582d9b9");
    same("signature modded", signature(plan, true, false), "f0f46bfa");
    same("signature debug", signature(plan, false, true), "5ef3c3b5");
    same("signature both", signature(plan, true, true), "bb2dab35");
    std::string canon;
    signature(stackOf({"!RtlFoo"}), false, false, &canon);
    same("no frames", canon, "EXCEPTION_ACCESS_VIOLATION|none");
    signature(stackOf({"", "!x", ""}), false, false, &canon);
    same("no names", canon, "EXCEPTION_ACCESS_VIOLATION|+0x1001|+0x1003");

    same("template", bare("manager::Foo::bar<std::vector<int> >"), "bar");
    same("arguments", bare("gamecore::f(int, Foo<int>)"), "f");
    same("lambda", bare("gamecore::update::<lambda_0123456789abcdef>::operator()"), "update");
    same("msvc local", bare("`gamecore::tick'::`2'::<lambda_1>::operator()"), "tick");
    same("anonymous", bare("kernel::debug::`anonymous namespace'::filter"), "filter");
    same("operator", bare("Foo::operator<<"), "operator<<");
    same("itanium plain", bare("_Z9stageMainv"), "stageMain");
    same("itanium nested", bare("_ZN8gamecore6player12playerUpdateEif"), "playerUpdate");
    same("itanium template", bare("_ZN7manager3Foo3barIiSt6vectorIiSaIiEEEEvT_"), "bar");
    same("itanium anonymous", bare("_ZN6kernel12_GLOBAL__N_16filterEv"), "filter");
    same("itanium lambda", bare("_ZZN8gamecore4tickEvENKUlvE_clEv"), "tick");
    same("itanium const", bare("_ZNK3Foo3getEv"), "get");
}

static void scrub() {
    addScrubName("Jane Roe");
    addScrubName("jroe-pc");
    same("windows path", scrubText("open C:\\Users\\Jane Roe\\My Games\\card.bin"), "open card.bin");
    same("quoted path", scrubText("open \"C:\\Users\\x y\\a b.txt\" failed"), "open \"a b.txt\" failed");
    same("posix path", scrubText("read /home/jroe/games/NICO.DAT"), "read NICO.DAT");
    same("profile folder", scrubText("dir=C:\\Users\\Someone"), "dir=<name>");
    same("home folder", scrubText("dir=/home/someone"), "dir=<name>");
    same("names", scrubText("host JROE-PC user jane roe, janeroe"), "host <name> user <name>, janeroe");
    same("unc", scrubText("\\\\server\\share\\f.iso"), "f.iso");
    same("ratio", scrubText("fps 30/60, 1/2"), "fps 30/60, 1/2");
    same("heading", scrubText("### Stack trace\n```"), " ### Stack trace\n ```");
    same("bad utf-8",
         scrubText("a\xFF"
                   "b \xC3\xA9"),
         "a?b \xC3\xA9");
}

static ReportSetup setupOf(const std::filesystem::path& dir) {
    ReportSetup s;
    s.stateDir = dir / "crash_reports";
    s.reportDir = dir / "Reports";
    s.displayDir = "Game/Reports";
    s.version = "v0.1.0-dev.42+abc1234";
    return s;
}

// Each step is a process of its own: a state file is released when its process ends.
static int step(const std::filesystem::path& dir, const std::string& what) {
    crashReportsPeek(setupOf(dir));
    const LastRun peek = lastRun();
    crashReportsBegin(setupOf(dir));
    const LastRun& last = lastRun();
    static const char* const kEnds[] = {"none", "clean", "crash", "freeze", "noreport"};
    const char* const end = kEnds[static_cast<int>(last.end)];
    same("a peek sees what the run sees", kEnds[static_cast<int>(peek.end)], end);
    std::printf("%s%s", end, last.inBackground ? " background" : "");
    if (last.report) {
        const CrashReport& r = *last.report;
        same("place", r.place, "Gaius, Hard");
        same("place key", r.placeKind + "|" + r.placeName + "|" + r.placeMode, "colossus|Gaius|hard");
        same("the stage stays with the developer", r.fields.at("game_state").substr(0, 22), "Where: stage 3, area 4");
        std::printf(" %s|%s|%s|%s|%s", r.displayPath.c_str(), r.problem.c_str(), r.signature.c_str(), r.place.c_str(),
                    last.reachedFirstScreen ? "screen" : "early");
        std::printf("|%s", r.fields.at("log_tail").c_str());
    }
    std::printf("\n");
    setReportField(ReportField::Hardware, "OS: test\nGPU: test\n");
    setReportField(ReportField::GameState, "Where: stage 3, area 45\nMode: Normal\n");
    setReportField(ReportField::Place, "Gaius, Hard\nPlace key: colossus|Gaius|hard\n");
    if (what == "crash" || what == "restart_crash") {
        setReportField(ReportField::ModList, "fox 1.0\n");
        noteDebugOption("Infinite HP##x");
        noteDebugOption("Infinite HP");
        for (int i = 0; i < 60; ++i)
            noteLogLine(("line " + std::to_string(i)).c_str());
        noteLogLine("last C:\\Users\\Jane\\x\\y.txt");
        markFirstScreenReached();
        if (claimCrash()) {
            crashStack() = stackOf({"bossClimbUpdate", "main"});
            writeCrashReport("EXCEPTION_ACCESS_VIOLATION");
            writeCrashReport("EXCEPTION_ACCESS_VIOLATION");
        }
    } else if (what == "freeze" || what == "recover") {
        int n = 0;
        ReportStack* const s = freezeSamples(n);
        s[0] = stackOf({"a", "loop", "main"});
        writeFreezeReport(1);
        if (what == "recover")
            markFreezeRecovered();
    } else if (what == "background" || what == "foreground") {
        noteRunBackground(true);
        if (what == "foreground")
            noteRunBackground(false);
    } else if (what == "restart") {
        noteRunRestarting();
    }
    std::fflush(stdout);
    if (what != "clean" && what != "restart")
        std::_Exit(g_failed ? 1 : 0);
    return g_failed ? 1 : 0;
}

int main(int argc, char** argv) {
    if (argc > 2)
        return step(argv[1], argv[2]);
    rules();
    scrub();
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
