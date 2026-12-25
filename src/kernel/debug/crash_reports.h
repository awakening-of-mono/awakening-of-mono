#pragma once
// Crash and freeze reports, read side: what became of the last run, and the
// report it left. Main thread only. crash_report_writer.h is the side that writes them.
#include <map>
#include <optional>
#include <string>

namespace kernel {
namespace debug {

struct CrashReport {
    enum class Kind { Crash, Freeze };
    Kind kind = Kind::Crash;
    std::string filePath;     // UTF-8, the whole path: to open the file, never to show
    std::string displayPath;  // "<folder>/Reports/crash_2026-12-22.txt"; Android: "Download/Awakening of Mono/..."
    std::string signature;    // 8 hex digits
    std::string canonical;
    std::string problem;      // the summary's Problem line, English: "Memory error in playerUpdate"
    std::string problemKind;  // the same as a key for the text pack: memory, stack_overflow, corruption, out_of_memory,
                              // check, graphics, freeze, unknown
    std::string problemFrame;  // the function after "in", or empty
    std::string problemCode;   // unknown only: "0xC0000096" or a signal's name
    std::string place;         // the summary's Place line, English: "Valus, Normal", "Title screen"
    std::string placeKind;     // the same as a key: starting, title, cutscene, colossus, shrine, land
    std::string placeName;     // colossus only: "Valus"
    std::string placeMode;     // colossus, shrine and land: normal or hard
    std::string played;        // "1:02:03" (h:mm:ss)
    std::string version;
    bool modded = false;
    bool debugUsed = false;
    std::map<std::string, std::string> fields;  // the crash form's field ids -> text, as they go in the issue
};

struct LastRun {
    // NoReport: the run ended without a word (killed, power loss, or a stop Windows does not show to the program).
    enum class End { None, Clean, Crash, Freeze, NoReport };
    End end = End::None;
    bool reachedFirstScreen = false;
    bool inBackground = false;          // Android: it ended while the app was in the background
    std::optional<CrashReport> report;  // with Crash and Freeze, unless its file is gone
};

// The run before this one, read once by crashReportsStart (crash_report_info_backend.h). Before that, End::None until
// crashReportsPeekLastRun() of the same header, which removes nothing and does not make this process a run. A freeze that recovered counts as what came after it. A
// headless or hidden-window run sees only runs of that sort, and a visible run only visible ones.
const LastRun& lastRun();

// The first screen that can offer the last run's report can draw. Any later call does nothing.
void markFirstScreenReached();

// version, hardware, settings, mod_list and mod_api_version as they are now, for "Report a Problem". Paths and names
// are taken out as in a report. Defined in crash_report_info_backend.h, which main.cpp includes.
inline std::map<std::string, std::string> currentSystemFields();

}  // namespace debug
}  // namespace kernel
