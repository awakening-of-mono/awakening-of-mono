#pragma once
// Crash and freeze reports, write side: the prepared fields, the log
// ring and the files. Everything marked "crash path" allocates nothing and takes no lock.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

namespace kernel {
namespace debug {

struct ReportSetup {
    std::filesystem::path stateDir;   // run_*.txt, minidumps.txt
    std::filesystem::path reportDir;  // crash_*.txt, freeze_*.txt; made when a report is written
    std::string displayDir;           // what a player is shown for reportDir, UTF-8
    std::string version;              // "v0.1.0-dev.42+abc1234"
    bool automated = false;           // headless or hidden window: its own last run
};

// lastRun() before anything has started, for the window after a failed start: removes and starts nothing.
// crashReportsBegin reads it again.
void crashReportsPeek(const ReportSetup& setup);

// Once a run, before anything can crash: reads and clears the last run's state, then starts this run's.
void crashReportsBegin(const ReportSetup& setup);

// Place is "<English text>\nPlace key: <kind>|<name>|<mode>\n" (crash_reports.h).
enum class ReportField { Hardware, GameState, Place, ModList, DebugUsed, Count };

// Main thread. The text is scrubbed here; a crash reads the last whole one.
void setReportField(ReportField field, const std::string& text);
std::string reportFieldText(ReportField field);
std::string reportVersion();

// Main thread. A debug option was used in this run: its label becomes an id, listed once.
void noteDebugOption(const char* label);

// Any thread; copies the line into the ring of the last 50.
void noteLogLine(const char* line);

// This run ends by itself. Also called at exit; calls after a crash do nothing.
void noteRunEnded();

// Main thread. Android: the app went to the background, or came back.
void noteRunBackground(bool on);

// This process starts the game again before it got anywhere: the next start is told of the run before this one.
void noteRunRestarting();

// The dump the crash handler just wrote (its file name), so the next start can delete old ones. Crash path.
void noteMinidump(const char* fileName);

// What an abort was about, when the code that calls it knows.
enum class StopCause { None, OutOfMemory, Graphics, StackOverflow };
void noteStopCause(StopCause cause);

// Takes paths down to their file name and the player's and the machine's names out.
std::string scrubText(const std::string& text);
void addScrubName(const std::string& name);

struct ReportFrame {
    std::uintptr_t pc = 0;
    std::uintptr_t start = 0;  // the function's first address, 0: unknown
    std::uint32_t offset = 0;  // from its module's base
    bool ours = false;         // in the game's executable
    bool varies = false;       // freeze: not in every sample
    char module[48] = {};
    char name[256] = {};  // as the platform gives it (qualified or mangled); empty: unknown
};
struct ReportStack {
    static constexpr int kMax = 64;
    ReportFrame frame[kMax];
    int count = 0;
};

// Crash path, called in this order by the platform's handler. claimCrash is true for the first caller only.
bool claimCrash();
ReportStack& crashStack();
// Writes the crash's report, or writes the same file again: first with offsets only, then with names.
void writeCrashReport(const char* type);

// Watchdog thread.
ReportStack* freezeSamples(int& count);
void writeFreezeReport(int samples);
void markFreezeRecovered();

// The rules themselves, for the handler and the tests. Crash path.
void sha1Hex8(const char* text, std::size_t n, char out[9]);
// "manager::Foo::bar<int>" or "_ZN7manager3Foo3barIiEEvT_" -> "bar"; a lambda gives the function around it.
void bareFunctionName(const char* name, char* out, std::size_t cap);
// type|frame|...[|modded][|debug]; topFrame: the first named frame of the game, or empty.
std::size_t canonicalString(const char* type, const ReportStack& stack, bool modded, bool debugUsed, char* out,
                            std::size_t cap, char* topFrame, std::size_t topCap);
// "memory" ... "unknown" (crash_reports.h problemKind).
const char* problemKindOf(const char* type, const ReportStack& stack, StopCause cause);

}  // namespace debug
}  // namespace kernel
