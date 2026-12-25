#include "crash_report_writer.h"
#include "crash_reports.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <system_error>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace kernel {
namespace debug {
namespace {

namespace fs = std::filesystem;

constexpr int kLogLines = 50;
constexpr std::size_t kLogLine = 400;
constexpr std::size_t kFieldBytes = 4096;
constexpr std::size_t kStateBytes = 1024;
constexpr int kReportsKept = 20;
constexpr int kDumpsKept = 3;
constexpr int kSamples = 5;
constexpr char kHead[] = "Awakening of Mono crash report";
constexpr char kStateTag[] = "State: ";
constexpr std::size_t kStateWidth = 24;

// --- Text without the C library's formatting ---------------------------------------------------------------------

struct Text {
    char* p;
    std::size_t cap, n = 0;
    Text(char* buf, std::size_t size) : p(buf), cap(size) { p[0] = 0; }
    void ch(char c) {
        if (n + 1 < cap) {
            p[n++] = c;
            p[n] = 0;
        }
    }
    void bytes(const char* s, std::size_t len) {
        for (std::size_t i = 0; i < len; ++i)
            ch(s[i]);
    }
    Text& str(const char* s) {
        bytes(s, std::strlen(s));
        return *this;
    }
    Text& num(std::uint64_t v, int width = 0) {
        char d[24];
        int k = 0;
        do {
            d[k++] = static_cast<char>('0' + v % 10);
            v /= 10;
        } while (v != 0);
        for (int i = k; i < width; ++i)
            ch('0');
        while (k > 0)
            ch(d[--k]);
        return *this;
    }
    Text& hex(std::uint64_t v) {
        char d[16];
        int k = 0;
        do {
            d[k++] = "0123456789abcdef"[v & 15];
            v >>= 4;
        } while (v != 0);
        while (k > 0)
            ch(d[--k]);
        return *this;
    }
};

void copyText(char* out, std::size_t cap, const char* s) {
    Text t(out, cap);
    t.str(s);
}

// --- Scrubbing ---------------------------------------------------------------------------------------------------

constexpr int kNames = 12;
char g_names[kNames][96];
std::atomic<int> g_nameCount{0};

bool wordChar(char c) {
    const unsigned char u = static_cast<unsigned char>(c);
    return (u >= '0' && u <= '9') || (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z') || u == '_' || u >= 0x80;
}
char lower(char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
}
bool sameNoCase(const char* a, const char* b, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i)
        if (lower(a[i]) != lower(b[i]))
            return false;
    return true;
}
bool isSep(char c) {
    return c == '/' || c == '\\';
}

// Whether a path starts at i. A relative one counts only through ".." (".\saves" names nobody).
bool pathStarts(const char* s, std::size_t n, std::size_t i) {
    const bool edge = i == 0 || !wordChar(s[i - 1]);
    if (!edge)
        return false;
    if (i + 2 < n && std::isalpha(static_cast<unsigned char>(s[i])) && s[i + 1] == ':' && isSep(s[i + 2]))
        return true;
    if (i + 2 < n && s[i] == '\\' && s[i + 1] == '\\')
        return true;
    if (i + 2 < n && s[i] == '.' && s[i + 1] == '.' && isSep(s[i + 2]))
        return true;
    if (i + 1 < n && s[i] == '~' && isSep(s[i + 1]))
        return true;
    if (s[i] != '/' || i + 1 >= n || !(wordChar(s[i + 1]) || s[i + 1] == '.') || (i > 0 && isSep(s[i - 1])))
        return false;
    for (std::size_t k = i + 1; k < n; ++k)
        if (s[k] == '/')
            return true;
    return false;
}

// One line. A path goes down to what follows its last separator: folder names may hold spaces, so everything up to the
// line's last separator (or a closing ") goes. A path that ends in the folder of a user keeps nothing.
void scrubLine(const char* s, std::size_t n, Text& out) {
    if (n > 0 && (s[0] == '#' || s[0] == '`' || s[0] == '~'))
        out.ch(' ');  // a heading or a fence would split the issue's body
    std::size_t i = 0;
    const int names = g_nameCount.load(std::memory_order_acquire);
    while (i < n) {
        if (pathStarts(s, n, i)) {
            std::size_t end = n;
            if (i > 0 && s[i - 1] == '"')
                for (std::size_t k = i; k < n; ++k)
                    if (s[k] == '"') {
                        end = k;
                        break;
                    }
            std::size_t last = i, before = i;
            for (std::size_t k = i; k < end; ++k)
                if (isSep(s[k])) {
                    before = last;
                    last = k;
                }
            const std::size_t from = isSep(s[before]) ? before + 1 : before;
            const std::size_t len = last > from ? last - from : 0;
            if ((len == 5 && sameNoCase(s + from, "Users", 5)) || (len == 4 && sameNoCase(s + from, "home", 4))) {
                out.str("<name>");
                i = end;
            } else {
                i = last + 1;
            }
            continue;
        }
        bool named = false;
        if (i == 0 || !wordChar(s[i - 1]))
            for (int k = 0; k < names && !named; ++k) {
                const std::size_t len = std::strlen(g_names[k]);
                if (len <= n - i && sameNoCase(s + i, g_names[k], len) && (i + len == n || !wordChar(s[i + len]))) {
                    out.str("<name>");
                    i += len;
                    named = true;
                }
            }
        if (named)
            continue;
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            if (c >= 0x20 || c == '\t')
                out.ch(s[i]);
            ++i;
            continue;
        }
        // Whole UTF-8 sequences only: a line in the system's own encoding would make the file unreadable.
        const std::size_t len = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
        bool good = c >= 0xC2 && c <= 0xF4 && i + len <= n && out.n + len < out.cap;
        for (std::size_t k = 1; good && k < len; ++k)
            good = (static_cast<unsigned char>(s[i + k]) & 0xC0) == 0x80;
        if (good) {
            out.bytes(s + i, len);
            i += len;
        } else {
            out.ch('?');
            ++i;
        }
    }
}

void scrubLines(const char* s, Text& out) {
    while (*s) {
        const char* nl = std::strchr(s, '\n');
        const std::size_t n = nl ? static_cast<std::size_t>(nl - s) : std::strlen(s);
        scrubLine(s, n, out);
        out.ch('\n');
        s += n + (nl ? 1 : 0);
    }
}

// --- The run -----------------------------------------------------------------------------------------------------

struct Field {
    char text[2][kFieldBytes];
    std::atomic<int> live{0};
};
Field g_fields[static_cast<int>(ReportField::Count)];
const char* fieldNow(ReportField f) {
    const Field& x = g_fields[static_cast<int>(f)];
    return x.text[x.live.load(std::memory_order_acquire)];
}

struct LogSlot {
    std::atomic<std::uint32_t> seq{0};  // 0: empty or being written, else the line's number + 1
    char text[kLogLine];
};
LogSlot g_log[kLogLines];
std::atomic<std::uint32_t> g_logNext{0};

std::atomic<bool> g_begun{false};
char g_version[96];
std::int64_t g_utcOffset = 0;
std::uint64_t g_startMs = 0;
std::atomic<bool> g_firstScreen{false};
std::atomic<bool> g_background{false};
std::atomic<bool> g_crashed{false};
std::atomic<bool> g_ended{false};
std::atomic<int> g_cause{0};
bool g_automated = false;
LastRun g_last;
std::string g_lastState;  // its state file

ReportStack g_crashStack;
ReportStack g_samples[kSamples];

enum class RunState { Running, Clean, Crash, Freeze };
std::atomic<int> g_runState{0};
char g_stateReport[64];
char g_stateDump[96];

#ifdef _WIN32
using PathChar = wchar_t;
using File = HANDLE;
const File kNoFile = INVALID_HANDLE_VALUE;
#else
using PathChar = char;
using File = int;
const File kNoFile = -1;
#endif
PathChar g_reportDir[1024];
std::size_t g_reportDirLen = 0;
File g_stateFile = kNoFile;

struct ReportFile {
    File file = kNoFile;
    char name[64] = {};
};
ReportFile g_crashFile, g_freezeFile;

std::int64_t nowUtc() {
#ifdef _WIN32
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    const std::uint64_t t = (std::uint64_t(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
    return static_cast<std::int64_t>(t / 10000000ull) - 11644473600ll;
#else
    timespec ts{};
    clock_gettime(CLOCK_REALTIME, &ts);
    return ts.tv_sec;
#endif
}
std::uint64_t nowMs() {
#ifdef _WIN32
    return GetTickCount64();
#else
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<std::uint64_t>(ts.tv_sec) * 1000u + static_cast<std::uint64_t>(ts.tv_nsec) / 1000000u;
#endif
}

struct Date {
    int y, mo, d, h, mi, s;
};
// Local time by the offset read at the start: localtime takes a lock.
Date localNow() {
    const std::int64_t t = nowUtc() + g_utcOffset;
    std::int64_t days = t / 86400;
    const int sec = static_cast<int>(t - days * 86400);
    days += 719468;
    const std::int64_t era = days / 146097;
    const std::int64_t doe = days - era * 146097;
    const std::int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const std::int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const std::int64_t mp = (5 * doy + 2) / 153;
    Date r;
    r.d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    r.mo = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    r.y = static_cast<int>(yoe + era * 400 + (r.mo <= 2 ? 1 : 0));
    r.h = sec / 3600;
    r.mi = sec / 60 % 60;
    r.s = sec % 60;
    return r;
}
std::int64_t readUtcOffset() {
    const std::time_t t = std::time(nullptr);
    std::tm l{}, g{};
#ifdef _WIN32
    localtime_s(&l, &t);
    gmtime_s(&g, &t);
#else
    localtime_r(&t, &l);
    gmtime_r(&t, &g);
#endif
    std::int64_t days = l.tm_yday - g.tm_yday;
    if (l.tm_year != g.tm_year)
        days = l.tm_year > g.tm_year ? 1 : -1;
    return days * 86400 + (l.tm_hour - g.tm_hour) * 3600 + (l.tm_min - g.tm_min) * 60;
}
void putDate(Text& t, const Date& d) {
    t.num(static_cast<std::uint64_t>(d.y), 4).str("-").num(static_cast<std::uint64_t>(d.mo), 2).str("-");
    t.num(static_cast<std::uint64_t>(d.d), 2);
}

bool writeAll(File f, const char* p, std::size_t n, std::uint64_t at, bool cut) {
#ifdef _WIN32
    LARGE_INTEGER pos;
    pos.QuadPart = static_cast<LONGLONG>(at);
    DWORD done = 0;
    if (!SetFilePointerEx(f, pos, nullptr, FILE_BEGIN) || !WriteFile(f, p, static_cast<DWORD>(n), &done, nullptr))
        return false;
    if (cut)
        SetEndOfFile(f);
    return done == n;
#else
    std::size_t done = 0;
    while (done < n) {
        const ssize_t w = pwrite(f, p + done, n - done, static_cast<off_t>(at + done));
        if (w < 0 && errno == EINTR)
            continue;
        if (w <= 0)
            return false;
        done += static_cast<std::size_t>(w);
    }
    if (cut && ftruncate(f, static_cast<off_t>(at + n)) != 0)
        return false;
    return true;
#endif
}

// <kind>_<date>.txt, or the first free <kind>_<date>_<n>.txt.
bool openReport(ReportFile& r, const char* kind) {
    if (r.file != kNoFile)
        return true;
    static PathChar s_path[2][1200];
    PathChar* const path = s_path[&r == &g_crashFile ? 0 : 1];
    std::memcpy(path, g_reportDir, g_reportDirLen * sizeof(PathChar));
#ifdef _WIN32
    path[g_reportDirLen - 1] = 0;
    CreateDirectoryW(path, nullptr);
#else
    path[g_reportDirLen - 1] = 0;
    mkdir(path, 0777);
#endif
    path[g_reportDirLen - 1] = g_reportDir[g_reportDirLen - 1];
    const Date now = localNow();
    for (unsigned k = 1; k < 1000; ++k) {
        Text t(r.name, sizeof r.name);
        t.str(kind).str("_");
        putDate(t, now);
        if (k > 1)
            t.str("_").num(k);
        t.str(".txt");
        for (std::size_t i = 0; i <= t.n; ++i)
            path[g_reportDirLen + i] = static_cast<PathChar>(r.name[i]);
#ifdef _WIN32
        r.file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (r.file != kNoFile)
            return true;
        if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_ALREADY_EXISTS)
            break;
#else
        r.file = open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
        if (r.file != kNoFile)
            return true;
        if (errno != EEXIST)
            break;
#endif
    }
    r.name[0] = 0;
    return false;
}
void closeFile(File& f) {
    if (f == kNoFile)
        return;
#ifdef _WIN32
    CloseHandle(f);
#else
    close(f);
#endif
    f = kNoFile;
}

void writeState() {
    if (g_stateFile == kNoFile)
        return;
    static std::atomic_flag s_busy = ATOMIC_FLAG_INIT;
    for (int i = 0; i < 100000 && s_busy.test_and_set(std::memory_order_acquire); ++i) {
    }
    static char s_buf[kStateBytes + 1];
    static const char* const kNamesOf[] = {"running", "clean", "crash", "freeze"};
    Text t(s_buf, sizeof s_buf);
    t.str("aom-run 1\nstate=").str(kNamesOf[g_runState.load()]);
    t.str("\nfirst_screen=").num(g_firstScreen.load() ? 1 : 0);
    t.str("\nbackground=").num(g_background.load() ? 1 : 0);
    t.str("\nversion=").str(g_version);
    t.str("\nreport=").str(g_stateReport);
    t.str("\ndump=").str(g_stateDump).str("\n");
    while (t.n < kStateBytes - 1)
        t.ch(' ');
    t.ch('\n');
    writeAll(g_stateFile, s_buf, t.n, 0, false);
    s_busy.clear(std::memory_order_release);
}

// --- Composing a report ------------------------------------------------------------------------------------------

struct Report {
    char buf[96 * 1024];
    std::size_t size = 0, stateAt = 0;
};
Report g_crashReport, g_freezeReport;

void putHeading(Text& t, const char* label) {
    t.str("\n### ").str(label).str("\n\n");
}
void putFenced(Text& t, const char* label, const char* body) {
    putHeading(t, label);
    if (body[0] == 0) {
        t.str("_No response_\n");
        return;
    }
    t.str("```text\n").str(body);
    if (t.n > 0 && t.p[t.n - 1] != '\n')
        t.ch('\n');
    t.str("```\n");
}
void putState(Text& t, const char* state) {
    const std::size_t at = t.n;
    t.str(state);
    while (t.n < at + kStateWidth)
        t.ch(' ');
}

void putLog(Text& t) {
    const std::uint32_t next = g_logNext.load(std::memory_order_acquire);
    const std::uint32_t first = next > static_cast<std::uint32_t>(kLogLines) ? next - kLogLines : 0;
    for (std::uint32_t i = first; i < next; ++i) {
        const LogSlot& s = g_log[i % kLogLines];
        if (s.seq.load(std::memory_order_acquire) != i + 1)
            continue;
        scrubLines(s.text, t);
    }
}

void compose(Report& r, const char* type, const ReportStack& stack, StopCause cause, const char* state) {
    const bool modded = fieldNow(ReportField::ModList)[0] != 0, debugUsed = fieldNow(ReportField::DebugUsed)[0] != 0;
    static char s_canon[2][2048], s_top[2][256];
    const int which = &r == &g_crashReport ? 0 : 1;
    char* const canon = s_canon[which];
    char* const top = s_top[which];
    const std::size_t cn = canonicalString(type, stack, modded, debugUsed, canon, 2048, top, 256);
    char sig[9];
    sha1Hex8(canon, cn, sig);
    const char* const kind = problemKindOf(type, stack, cause);
    const bool named = top[0] != 0 && std::strcmp(kind, "corruption") != 0 && std::strcmp(kind, "out_of_memory") != 0 &&
                       std::strcmp(kind, "graphics") != 0;
    const bool unknown = std::strcmp(kind, "unknown") == 0;
    const char* code = std::strncmp(type, "EXCEPTION_0x", 12) == 0 ? type + 10 : type;

    Text t(r.buf, sizeof r.buf);
    t.str(kHead).str("\nTitle: [Crash] ").str(type);
    if (top[0])
        t.str(" in ").str(top);
    t.str(" [sig:").str(sig).str("]\nProblem: ");
    static const struct {
        const char *kind, *text;
    } kProblems[] = {{"memory", "Memory error"},          {"stack_overflow", "Stack overflow"},
                     {"corruption", "Memory corruption"}, {"out_of_memory", "Out of memory"},
                     {"check", "Failed check"},           {"graphics", "Graphics driver error"},
                     {"freeze", "Stopped responding"},    {"unknown", "Unknown error"}};
    for (const auto& p : kProblems)
        if (std::strcmp(p.kind, kind) == 0)
            t.str(p.text);
    if (unknown)
        t.str(" (").str(code).str(")");
    if (named)
        t.str(" in ").str(top);
    t.str("\nProblem key: ").str(kind).str("|").str(named ? top : "").str("|").str(unknown ? code : "");
    const char* const place = fieldNow(ReportField::Place);
    t.str("\nPlace: ").str(place[0] ? place : "Starting the game\nPlace key: starting||\n");
    const Date d = localNow();
    t.str("Time: ");
    putDate(t, d);
    t.str(" ").num(static_cast<std::uint64_t>(d.h), 2).str(":").num(static_cast<std::uint64_t>(d.mi), 2).str(":");
    t.num(static_cast<std::uint64_t>(d.s), 2).str("\n").str(kStateTag);
    r.stateAt = t.n;
    putState(t, state);
    t.str("\nReached the first screen: ").str(g_firstScreen.load() ? "yes" : "no").str("\n");

    putHeading(t, "What were you doing?");
    t.str("_No response_\n");
    putHeading(t, "How often does this happen?");
    t.str("_No response_\n");
    putFenced(t, "Game version", g_version);
    putHeading(t, "Crash signature");
    t.str(sig).str(modded ? " modded" : "").str(debugUsed ? " debug" : "").str("\n").str(canon).str("\n");
    putFenced(t, "System", fieldNow(ReportField::Hardware));
    putHeading(t, "Where in the game");
    t.str("```text\n").str(fieldNow(ReportField::GameState)).str("Session: ");
    const std::uint64_t sec = (nowMs() - g_startMs) / 1000u;
    t.num(sec / 3600).str(":").num(sec / 60 % 60, 2).str(":").num(sec % 60, 2).str("\n```\n");
    putFenced(t, "Mods loaded", fieldNow(ReportField::ModList));
    putFenced(t, "Debug options used", fieldNow(ReportField::DebugUsed));
    putHeading(t, "Stack trace");
    t.str("```text\n");
    for (int i = 0; i < stack.count; ++i) {
        const ReportFrame& f = stack.frame[i];
        t.str(f.module[0] ? f.module : "?");
        if (f.name[0])
            t.str("!").str(f.name);
        t.str(" +0x").hex(f.offset).str(f.varies ? "  (varies)\n" : "\n");
    }
    if (stack.count == 0)
        t.str("(no stack)\n");
    t.str("```\n");
    putHeading(t, "Last log lines");
    t.str("```text\n");
    putLog(t);
    t.str("```\n");
    r.size = t.n;
}

// --- Reading back ------------------------------------------------------------------------------------------------

std::string readFile(const fs::path& p) {
    std::string out;
#ifdef _WIN32
    std::FILE* f = _wfsopen(p.c_str(), L"rb", _SH_DENYNO);
#else
    std::FILE* f = std::fopen(p.c_str(), "rb");
#endif
    if (!f)
        return out;
    char buf[4096];
    for (std::size_t n; out.size() < 1u << 20 && (n = std::fread(buf, 1, sizeof buf, f)) > 0;)
        out.append(buf, n);
    std::fclose(f);
    return out;
}
std::string trimmed(const std::string& s) {
    const std::size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}
// The rest of the first line that starts with key.
std::string lineAfter(const std::string& text, const std::string& key) {
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t nl = text.find('\n', at);
        if (nl == std::string::npos)
            nl = text.size();
        if (text.compare(at, key.size(), key) == 0)
            return trimmed(text.substr(at + key.size(), nl - at - key.size()));
        at = nl + 1;
    }
    return {};
}
std::string utf8Of(const fs::path& p) {
    const auto u = p.u8string();
    return std::string(u.begin(), u.end());
}

// The fields as parseIssueForm (.github/scripts/issue_reports.js) reads them.
std::map<std::string, std::string> readSections(const std::string& text) {
    static const struct {
        const char *label, *id;
    } kLabels[] = {{"What were you doing?", "description"},
                   {"How often does this happen?", "frequency"},
                   {"Game version", "version"},
                   {"Crash signature", "signature"},
                   {"System", "hardware"},
                   {"Where in the game", "game_state"},
                   {"Mods loaded", "mod_list"},
                   {"Debug options used", "debug_used"},
                   {"Stack trace", "stack"},
                   {"Last log lines", "log_tail"}};
    std::map<std::string, std::string> out;
    std::size_t at = text.find("\n### ");
    while (at != std::string::npos) {
        const std::size_t nl = text.find('\n', at + 1);
        if (nl == std::string::npos)
            break;
        const std::string label = trimmed(text.substr(at + 5, nl - at - 5));
        const std::size_t next = text.find("\n### ", nl);
        std::string v = trimmed(text.substr(nl, next == std::string::npos ? std::string::npos : next - nl));
        if (v == "_No response_")
            v.clear();
        if (v.compare(0, 8, "```text\n") == 0 && v.size() >= 11)
            v = trimmed(v.substr(8, v.size() - 11));
        for (const auto& l : kLabels)
            if (label == l.label)
                out[l.id] = v;
        at = next;
    }
    return out;
}

std::optional<CrashReport> readReport(const fs::path& path, const std::string& displayDir) {
    const std::string text = readFile(path);
    if (text.compare(0, sizeof kHead - 1, kHead) != 0)
        return std::nullopt;
    CrashReport r;
    const std::string file = utf8Of(path.filename());
    r.kind = file.compare(0, 6, "freeze") == 0 ? CrashReport::Kind::Freeze : CrashReport::Kind::Crash;
    r.filePath = utf8Of(path);
    r.displayPath = displayDir.empty() ? file : displayDir + "/" + file;
    r.problem = lineAfter(text, "Problem: ");
    const std::string key = lineAfter(text, "Problem key: ");
    const std::size_t a = key.find('|'), b = a == std::string::npos ? a : key.find('|', a + 1);
    if (b != std::string::npos) {
        r.problemKind = key.substr(0, a);
        r.problemFrame = key.substr(a + 1, b - a - 1);
        r.problemCode = key.substr(b + 1);
    }
    r.place = lineAfter(text, "Place: ");
    const std::string where = lineAfter(text, "Place key: ");
    const std::size_t c = where.find('|'), d = c == std::string::npos ? c : where.find('|', c + 1);
    if (d != std::string::npos) {
        r.placeKind = where.substr(0, c);
        r.placeName = where.substr(c + 1, d - c - 1);
        r.placeMode = where.substr(d + 1);
    }
    r.fields = readSections(text);
    r.version = r.fields["version"];
    const std::string& sig = r.fields["signature"];
    const std::size_t nl = sig.find('\n');
    const std::string first = sig.substr(0, nl);
    r.signature = first.substr(0, 8);
    r.canonical = nl == std::string::npos ? std::string() : trimmed(sig.substr(nl));
    r.modded = first.find(" modded") != std::string::npos;
    r.debugUsed = first.find(" debug") != std::string::npos;
    r.played = lineAfter(r.fields["game_state"], "Session: ");
    return r;
}

// An ended run's state file, read and (take) removed; false while its run is still going.
bool readState(const fs::path& p, std::string& text, bool take) {
#ifdef _WIN32
    const HANDLE h = CreateFileW(p.c_str(), GENERIC_READ | (take ? DELETE : 0), 0, nullptr, OPEN_EXISTING,
                                 take ? FILE_FLAG_DELETE_ON_CLOSE : FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    char buf[kStateBytes];
    DWORD n = 0;
    ReadFile(h, buf, sizeof buf, &n, nullptr);
    CloseHandle(h);
    text.assign(buf, n);
#else
    const int fd = open(p.c_str(), O_RDWR | O_CLOEXEC);
    if (fd < 0)
        return false;
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
        close(fd);
        return false;
    }
    char buf[kStateBytes];
    const ssize_t n = pread(fd, buf, sizeof buf, 0);
    text.assign(buf, n > 0 ? static_cast<std::size_t>(n) : 0u);
    std::error_code ec;
    if (take)
        fs::remove(p, ec);
    close(fd);
#endif
    return true;
}

long long writeTime(const fs::path& p) {
    std::error_code ec;
    const auto t = fs::last_write_time(p, ec);
    return ec ? 0 : static_cast<long long>(t.time_since_epoch().count());
}

// minidumps.txt: "<file>\t<write time>", oldest first. Only a dump listed here with its time unchanged is deleted: the
// folder and the names are shared with Windows Error Reporting and with other copies of the game.
void keepDumps(const fs::path& stateDir, const std::vector<std::string>& added) {
#ifdef _WIN32
    const fs::path list = stateDir / "minidumps.txt";
    wchar_t local[MAX_PATH] = {};
    const DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAX_PATH);
    if (n == 0 || n >= MAX_PATH)
        return;
    const fs::path dir = fs::path(local) / "CrashDumps";
    std::vector<std::pair<std::string, long long>> dumps;
    const std::string text = readFile(list);
    for (std::size_t at = 0; at < text.size();) {
        std::size_t nl = text.find('\n', at);
        if (nl == std::string::npos)
            nl = text.size();
        const std::string line = text.substr(at, nl - at);
        const std::size_t tab = line.find('\t');
        if (tab != std::string::npos)
            dumps.emplace_back(line.substr(0, tab), std::strtoll(line.c_str() + tab + 1, nullptr, 10));
        at = nl + 1;
    }
    if (added.empty() && dumps.size() <= kDumpsKept)
        return;
    for (const std::string& a : added)
        if (a.find_first_of("/\\") == std::string::npos)
            dumps.emplace_back(a, writeTime(dir / a));
    dumps.erase(std::remove_if(dumps.begin(), dumps.end(),
                               [&](const auto& d) { return d.second == 0 || writeTime(dir / d.first) != d.second; }),
                dumps.end());
    std::sort(dumps.begin(), dumps.end(), [](const auto& x, const auto& y) { return x.second < y.second; });
    while (dumps.size() > kDumpsKept) {
        std::error_code ec;
        fs::remove(dir / dumps.front().first, ec);
        dumps.erase(dumps.begin());
    }
    if (std::FILE* f = _wfopen(list.c_str(), L"wb")) {
        for (const auto& d : dumps)
            std::fprintf(f, "%s\t%lld\n", d.first.c_str(), d.second);
        std::fclose(f);
    }
#else
    (void)stateDir, (void)added;
#endif
}

// crash_YYYY-MM-DD.txt, freeze_YYYY-MM-DD_2.txt, ...
bool reportName(const std::string& f) {
    const std::size_t at = f.compare(0, 6, "crash_") == 0 ? 6 : f.compare(0, 7, "freeze_") == 0 ? 7 : 0;
    if (at == 0 || f.size() < at + 14 || f.compare(f.size() - 4, 4, ".txt") != 0)
        return false;
    for (std::size_t i = at; i + 4 < f.size(); ++i)
        if (!std::isdigit(static_cast<unsigned char>(f[i])) && f[i] != '-' && f[i] != '_')
            return false;
    return true;
}

void pruneReports(const fs::path& dir) {
    std::vector<std::pair<long long, fs::path>> found;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (reportName(utf8Of(it->path().filename())))
            found.emplace_back(writeTime(it->path()), it->path());
    std::sort(found.begin(), found.end());
    for (std::size_t i = 0; i + kReportsKept < found.size(); ++i)
        if (readFile(found[i].second).compare(0, sizeof kHead - 1, kHead) == 0)
            fs::remove(found[i].second, ec);
}

void readLastRun(const ReportSetup& s, bool take) {
    const std::string prefix = s.automated ? "auto_run_" : "run_";
    g_last = LastRun();
    std::vector<fs::path> runs;
    std::error_code ec;
    for (fs::directory_iterator it(s.stateDir, ec), end; !ec && it != end; it.increment(ec))
        if (utf8Of(it->path().filename()).compare(0, prefix.size(), prefix) == 0)
            runs.push_back(it->path());
    std::sort(runs.begin(), runs.end());
    std::vector<std::string> dumps;
    std::string last;
    for (const fs::path& p : runs) {
        std::string text;
        if (!readState(p, text, take))
            continue;
        if (const std::string d = lineAfter(text, "dump="); !d.empty())
            dumps.push_back(d);
        last = text;
    }
    if (take)
        keepDumps(s.stateDir, dumps);
    g_lastState = last;
    if (last.empty())
        return;
    const std::string state = lineAfter(last, "state="), file = lineAfter(last, "report=");
    g_last.end = state == "clean"    ? LastRun::End::Clean
                 : state == "crash"  ? LastRun::End::Crash
                 : state == "freeze" ? LastRun::End::Freeze
                                     : LastRun::End::NoReport;
    g_last.reachedFirstScreen = lineAfter(last, "first_screen=") == "1";
    g_last.inBackground = lineAfter(last, "background=") == "1";
    if ((g_last.end == LastRun::End::Crash || g_last.end == LastRun::End::Freeze) && reportName(file))
        g_last.report = readReport(s.reportDir / file, s.displayDir);
}

void readScrubNames() {
#ifdef _WIN32
    auto add = [](const wchar_t* w) {
        for (const UINT cp : {static_cast<UINT>(CP_UTF8), static_cast<UINT>(CP_ACP)}) {
            char b[256] = {};
            if (WideCharToMultiByte(cp, 0, w, -1, b, sizeof b - 1, nullptr, nullptr) > 0)
                addScrubName(b);
        }
    };
    wchar_t buf[512];
    for (const wchar_t* var : {L"USERNAME", L"COMPUTERNAME", L"USERPROFILE"}) {
        const DWORD n = GetEnvironmentVariableW(var, buf, 512);
        if (n == 0 || n >= 512)
            continue;
        const wchar_t* slash = std::wcsrchr(buf, L'\\');
        add(slash ? slash + 1 : buf);
    }
    DWORD n = 512;
    if (GetComputerNameExW(ComputerNameDnsHostname, buf, &n))
        add(buf);
#else
    for (const char* var : {"USER", "LOGNAME", "HOME"})
        if (const char* v = std::getenv(var)) {
            const char* slash = std::strrchr(v, '/');
            addScrubName(slash ? slash + 1 : v);
        }
    char host[256] = {};
    if (gethostname(host, sizeof host - 1) == 0)
        addScrubName(host);
#endif
}

}  // namespace

// --- Rules -------------------------------------------------------------------------------------------------------

void sha1Hex8(const char* text, std::size_t n, char out[9]) {
    std::uint32_t h[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
    auto rol = [](std::uint32_t v, int s) { return (v << s) | (v >> (32 - s)); };
    const std::size_t blocks = (n + 8) / 64 + 1;
    for (std::size_t b = 0; b < blocks; ++b) {
        std::uint32_t w[80];
        for (std::size_t i = 0; i < 16; ++i) {
            w[i] = 0;
            for (std::size_t k = 0; k < 4; ++k) {
                const std::size_t at = b * 64 + i * 4 + k;
                const std::uint32_t c = at < n ? static_cast<unsigned char>(text[at]) : at == n ? 0x80u : 0u;
                w[i] = (w[i] << 8) | c;
            }
        }
        if (b + 1 == blocks) {
            w[14] = static_cast<std::uint32_t>(static_cast<std::uint64_t>(n) >> 29);
            w[15] = static_cast<std::uint32_t>(n << 3);
        }
        for (int i = 16; i < 80; ++i)
            w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        std::uint32_t a = h[0], bb = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; ++i) {
            const std::uint32_t f = i < 20   ? (bb & c) | (~bb & d)
                                    : i < 40 ? bb ^ c ^ d
                                    : i < 60 ? (bb & c) | (bb & d) | (c & d)
                                             : bb ^ c ^ d;
            const std::uint32_t k = i < 20 ? 0x5A827999u : i < 40 ? 0x6ED9EBA1u : i < 60 ? 0x8F1BBCDCu : 0xCA62C1D6u;
            const std::uint32_t t = rol(a, 5) + f + e + k + w[i];
            e = d;
            d = c;
            c = rol(bb, 30);
            bb = a;
            a = t;
        }
        h[0] += a;
        h[1] += bb;
        h[2] += c;
        h[3] += d;
        h[4] += e;
    }
    for (int i = 0; i < 8; ++i)
        out[i] = "0123456789abcdef"[(h[0] >> (28 - 4 * i)) & 15u];
    out[8] = 0;
}

namespace {

bool digit(char c) {
    return c >= '0' && c <= '9';
}

// An Itanium-mangled name's innermost plain identifier; false: not understood.
bool bareMangled(const char* p, char* out, std::size_t cap) {
    out[0] = 0;
    const char* const end = p + std::strlen(p);
    auto ident = [&](bool keep) {
        std::size_t n = 0;
        while (p < end && digit(*p))
            n = n * 10 + static_cast<std::size_t>(*p++ - '0');
        if (n == 0 || n > static_cast<std::size_t>(end - p))
            return false;
        if (keep && std::strncmp(p, "_GLOBAL__N", 10) != 0) {
            Text t(out, cap);
            t.bytes(p, n);
        }
        p += n;
        return true;
    };
    auto substitution = [&] {  // at 'S'
        ++p;
        if (p < end && (*p == '_' || digit(*p) || (*p >= 'A' && *p <= 'Z'))) {
            while (p < end && *p != '_')
                ++p;
        }
        if (p < end)
            ++p;
    };
    auto arguments = [&] {  // at 'I': the template arguments, whatever they hold
        int depth = 0;
        do {
            const char c = *p;
            if (digit(c)) {
                if (!ident(false))
                    return false;
            } else if (c == 'S') {
                substitution();
            } else if (c == 'T') {
                while (p < end && *p != '_')
                    ++p;
                if (p < end)
                    ++p;
            } else if (c == 'L' && p + 1 < end && p[1] != '_' && !digit(p[1])) {
                while (p < end && *p != 'E')
                    ++p;
                if (p < end)
                    ++p;
            } else {
                depth += c == 'I' || c == 'N' || c == 'X' || c == 'J' || c == 'F' ? 1 : c == 'E' ? -1 : 0;
                ++p;
            }
        } while (p < end && depth > 0);
        return depth == 0;
    };
    while (p < end && *p == 'Z')  // a local entity: the function it is in names it
        ++p;
    const bool nested = p < end && *p == 'N';
    if (nested)
        ++p;
    while (p < end) {
        const char c = *p;
        if (nested && c == 'E')
            break;
        if (digit(c)) {
            if (!ident(true))
                return false;
        } else if (c == 'I') {
            if (!arguments())
                return false;
        } else if (c == 'S') {
            const bool std_ = p + 1 < end && p[1] == 't';
            substitution();
            if (!nested && !std_)
                break;
            continue;
        } else if (nested && (c == 'r' || c == 'V' || c == 'K' || c == 'R' || c == 'O') &&
                   !(p[1] >= 'a' && p[1] <= 'z')) {
            ++p;
            continue;
        } else if (c == 'L') {
            ++p;
            continue;
        } else if (c == 'B') {
            ++p;
            if (!ident(false))
                return false;
            continue;
        } else if (nested && c == 'U') {  // lambda or unnamed type
            while (p < end && *p != '_')
                ++p;
            if (p < end)
                ++p;
            continue;
        } else if (nested && ((c == 'C' || c == 'D') || (c >= 'a' && c <= 'z'))) {
            p += p + 1 < end ? 2 : 1;  // constructor, destructor, operator: the class names it
            continue;
        } else {
            break;
        }
        if (!nested && !(p < end && *p == 'I'))
            break;
    }
    return out[0] != 0;
}

void bareQualified(const char* s, std::size_t n, char* out, std::size_t cap) {
    static thread_local int t_depth = 0;
    char comp[256];
    Text c(comp, sizeof comp);
    auto take = [&] {
        const bool number = c.n > 0 && std::strspn(comp, "0123456789") == c.n;
        if (c.n > 0 && !number && std::strcmp(comp, "operator()") != 0) {
            const char* from = std::strstr(comp, "operator") ? comp : std::strrchr(comp, ' ');
            copyText(out, cap, from == nullptr ? comp : from == comp ? comp : from + 1);
        }
        c = Text(comp, sizeof comp);
    };
    auto isOperator = [&] { return c.n >= 8 && std::strcmp(comp + c.n - 8, "operator") == 0; };
    std::size_t i = 0;
    while (i < n) {
        if (s[i] == '`') {
            int depth = 0;
            std::size_t k = i;
            for (; k < n; ++k) {
                depth += s[k] == '`' ? 1 : s[k] == '\'' ? -1 : 0;
                if (depth == 0)
                    break;
            }
            const char* const in = s + i + 1;
            const std::size_t len = k > i ? k - i - 1 : 0;
            if (std::strncmp(in, "anonymous", 9) != 0 && t_depth < 4) {
                ++t_depth;
                bareQualified(in, len, out, cap);
                --t_depth;
            }
            i = k + 1;
        } else if (isOperator() && !wordChar(s[i]) && s[i] != ' ') {
            if (s[i] == '(') {
                c.str("()");
                i += 2;
            } else {
                while (i < n && std::strchr("<>=!+-*/%&|^~[],", s[i]) != nullptr)
                    c.ch(s[i++]);
            }
        } else if (s[i] == '<') {
            int depth = 0;
            for (; i < n; ++i) {
                depth += s[i] == '<' ? 1 : s[i] == '>' && s[i - 1] != '-' ? -1 : 0;
                if (depth == 0)
                    break;
            }
            ++i;
        } else if (s[i] == '(') {
            if (n - i >= 21 && std::strncmp(s + i, "(anonymous namespace)", 21) == 0) {
                i += 21;
                continue;
            }
            break;
        } else if (s[i] == ':' && i + 1 < n && s[i + 1] == ':') {
            take();
            i += 2;
        } else {
            c.ch(s[i++]);
        }
    }
    take();
}

// Frames of the game's executable that are the C runtime's, or this file's and the handler's own.
bool runtimeFrame(const char* bare) {
    static const char* const kSkip[] = {"abort",
                                        "raise",
                                        "terminate",
                                        "invoke_main",
                                        "__scrt_common_main_seh",
                                        "_start",
                                        "__scrt_common_main",
                                        "mainCRTStartup",
                                        "WinMainCRTStartup",
                                        "_purecall",
                                        "reportStop",
                                        "onAbort",
                                        "rtcErrorFunc",
                                        "invalidParamHandler",
                                        "handler",
                                        "sampleHandler",
                                        "captureStack",
                                        "_RTC_StackFailure",
                                        "_RTC_CheckStackVars",
                                        "_RTC_Failure",
                                        "failwithmessage",
                                        "__report_gsfailure",
                                        "__GSHandlerCheck",
                                        "_CxxThrowException",
                                        "onTerminate",
                                        "_RTC_CheckEsp",
                                        "_RTC_UninitUse",
                                        "__abort_message",
                                        "__cxa_throw",
                                        "hostFiberEntry",
                                        "make_fcontext",
                                        "main_getcmdline",
                                        "__scrt_throw_std_bad_alloc",
                                        "operator new"};
    for (const char* k : kSkip)
        if (std::strcmp(k, bare) == 0)
            return true;
    return false;
}

}  // namespace

void bareFunctionName(const char* name, char* out, std::size_t cap) {
    out[0] = 0;
    if (name[0] == '_' && name[1] == 'Z') {
        if (!bareMangled(name + 2, out, cap))
            copyText(out, cap, name);
        return;
    }
    bareQualified(name, std::strlen(name), out, cap);
    if (out[0] == 0)
        copyText(out, cap, name);
}

std::size_t canonicalString(const char* type, const ReportStack& stack, bool modded, bool debugUsed, char* out,
                            std::size_t cap, char* topFrame, std::size_t topCap) {
    Text t(out, cap);
    topFrame[0] = 0;
    t.str(type);
    char bare[256];
    int kept = 0;
    for (int i = 0; i < stack.count && kept < 5; ++i) {
        const ReportFrame& f = stack.frame[i];
        if (!f.ours || f.varies || f.name[0] == 0)
            continue;
        bareFunctionName(f.name, bare, sizeof bare);
        if (runtimeFrame(bare))
            continue;
        if (kept++ == 0)
            copyText(topFrame, topCap, bare);
        t.str("|").str(bare);
    }
    if (kept == 0)
        for (int i = 0; i < stack.count && kept < 5; ++i) {
            const ReportFrame& f = stack.frame[i];
            if (!f.ours || f.varies || f.name[0] != 0)
                continue;
            t.str("|+0x").hex(f.offset);
            ++kept;
        }
    if (kept == 0)
        t.str("|none");
    if (modded)
        t.str("|modded");
    if (debugUsed)
        t.str("|debug");
    return t.n;
}

const char* problemKindOf(const char* type, const ReportStack& stack, StopCause cause) {
    auto is = [&](const char* s) { return std::strcmp(type, s) == 0; };
    if (is("freeze"))
        return "freeze";
    if (cause == StopCause::OutOfMemory || is("EXCEPTION_0xc0000017"))
        return "out_of_memory";
    if (cause == StopCause::Graphics)
        return "graphics";
    if (is("EXCEPTION_HEAP_CORRUPTION") || is("EXCEPTION_STACK_BUFFER_OVERRUN"))
        return "corruption";
    if (cause == StopCause::StackOverflow || is("EXCEPTION_STACK_OVERFLOW"))
        return "stack_overflow";
    // User-mode driver modules: NVIDIA, AMD, Intel, Qualcomm, Arm, Mesa.
    static const char* const kDrivers[] = {
        "nvwgf2",         "nvoglv",  "nvd3d",      "nvgpucomp", "libnvidia", "libGLX_nvidia", "atidxx",
        "atio6axx",       "amdxx64", "amdvlk",     "atig6",     "amdxc",     "igd",           "igc64",
        "igxelp",         "ig9icd",  "ig11icd",    "igvk",      "vulkan.",   "libvulkan_",    "libGLES",
        "libllvm-glnext", "libgsl",  "libgallium", "iris_dri",  "radeonsi",  "swrast_dri"};
    if (stack.count > 0 && !stack.frame[0].ours)
        for (const char* d : kDrivers)
            if (sameNoCase(stack.frame[0].module, d, std::strlen(d)))
                return "graphics";
    if (is("EXCEPTION_ACCESS_VIOLATION") || is("SIGSEGV") || is("SIGBUS"))
        return "memory";
    if (is("abort") || is("assert") || is("SIGABRT"))
        return "check";
    return "unknown";
}

// --- The interface -----------------------------------------------------------------------------------------------

void addScrubName(const std::string& name) {
    const int n = g_nameCount.load();
    if (name.size() < 2 || name.size() >= sizeof g_names[0] || n >= kNames)
        return;
    for (int i = 0; i < n; ++i)
        if (name == g_names[i])
            return;
    copyText(g_names[n], sizeof g_names[n], name.c_str());
    g_nameCount.store(n + 1, std::memory_order_release);
}

std::string scrubText(const std::string& text) {
    std::vector<char> buf(text.size() * 4 + 64);
    Text t(buf.data(), buf.size());
    scrubLines(text.c_str(), t);
    if (t.n > 0 && (text.empty() || text.back() != '\n'))
        --t.n;
    return std::string(t.p, t.n);
}

void setReportField(ReportField field, const std::string& text) {
    Field& f = g_fields[static_cast<int>(field)];
    std::string s = scrubText(text);
    if (s.size() >= kFieldBytes)
        s.resize(kFieldBytes - 1);
    const int live = f.live.load(std::memory_order_relaxed);
    if (s == f.text[live])
        return;
    std::memcpy(f.text[1 - live], s.c_str(), s.size() + 1);
    f.live.store(1 - live, std::memory_order_release);
}
std::string reportFieldText(ReportField field) {
    return fieldNow(field);
}
std::string reportVersion() {
    return g_version;
}

void noteDebugOption(const char* label) {
    std::string id;
    for (const char* c = label; *c && !(c[0] == '#' && c[1] == '#') && id.size() < 60; ++c) {
        if (std::isalnum(static_cast<unsigned char>(*c)))
            id += static_cast<char>(std::tolower(static_cast<unsigned char>(*c)));
        else if (!id.empty() && id.back() != '_')
            id += '_';
    }
    while (!id.empty() && id.back() == '_')
        id.pop_back();
    const std::string all = "\n" + reportFieldText(ReportField::DebugUsed);
    if (id.empty() || all.find("\n" + id + "\n") != std::string::npos || all.size() + id.size() > kFieldBytes - 16)
        return;
    setReportField(ReportField::DebugUsed, all.substr(1) + id + "\n");
}

void noteLogLine(const char* line) {
    const std::uint32_t i = g_logNext.fetch_add(1, std::memory_order_acq_rel);
    LogSlot& s = g_log[i % kLogLines];
    s.seq.store(0, std::memory_order_release);
    std::size_t n = std::strlen(line);
    if (n >= kLogLine)
        n = kLogLine - 1;
    std::memcpy(s.text, line, n);
    s.text[n] = 0;
    s.seq.store(i + 1, std::memory_order_release);
}

void crashReportsPeek(const ReportSetup& setup) {
    if (!g_begun.load())
        readLastRun(setup, false);
}

void crashReportsBegin(const ReportSetup& setup) {
    if (g_begun.exchange(true))
        return;
    g_utcOffset = readUtcOffset();
    g_startMs = nowMs();
    g_automated = setup.automated;
    copyText(g_version, sizeof g_version, setup.version.c_str());
    readScrubNames();

    std::error_code ec;
    fs::create_directories(setup.stateDir, ec);
    const fs::path dir = fs::absolute(setup.reportDir, ec) / "";
    const auto& native = dir.native();
    if (native.size() + 64 < sizeof g_reportDir / sizeof g_reportDir[0]) {
        std::memcpy(g_reportDir, native.c_str(), (native.size() + 1) * sizeof(PathChar));
        g_reportDirLen = native.size();
    }
    // The folder's parent must be there when a crash makes the folder itself.
    fs::create_directories(dir.parent_path().parent_path(), ec);

    ReportSetup s = setup;
    s.reportDir = dir;
    const std::string prefix = g_automated ? "auto_run_" : "run_";
    readLastRun(s, true);
    pruneReports(dir);

    const Date d = localNow();
    char name[96];
    std::snprintf(name, sizeof name, "%s%04d-%02d-%02d_%02d-%02d-%02d_%lu.txt", prefix.c_str(), d.y, d.mo, d.d, d.h,
                  d.mi, d.s,
#ifdef _WIN32
                  static_cast<unsigned long>(GetCurrentProcessId()));
    g_stateFile = CreateFileW((setup.stateDir / name).c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
#else
                  static_cast<unsigned long>(getpid()));
    g_stateFile = open((setup.stateDir / name).c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666);
    if (g_stateFile != kNoFile)
        flock(g_stateFile, LOCK_EX | LOCK_NB);
#endif
    writeState();
    std::atexit(noteRunEnded);
}

const LastRun& lastRun() {
    return g_last;
}

void markFirstScreenReached() {
    if (!g_firstScreen.exchange(true))
        writeState();
}

void noteRunBackground(bool on) {
    if (g_background.exchange(on) != on)
        writeState();
}

void noteRunEnded() {
    if (g_crashed.load() || g_ended.exchange(true))
        return;
    g_runState = static_cast<int>(RunState::Clean);
    writeState();
}

void noteRunRestarting() {
    noteRunEnded();
    if (g_stateFile != kNoFile && !g_lastState.empty() && !g_crashed.load())
        writeAll(g_stateFile, g_lastState.data(), g_lastState.size(), 0, false);
}

void noteMinidump(const char* fileName) {
    copyText(g_stateDump, sizeof g_stateDump, fileName);
    writeState();
}

void noteStopCause(StopCause cause) {
    g_cause = static_cast<int>(cause);
}

bool claimCrash() {
    return g_begun.load() && g_reportDirLen > 0 && !g_crashed.exchange(true);
}
ReportStack& crashStack() {
    return g_crashStack;
}

void writeCrashReport(const char* type) {
    compose(g_crashReport, type, g_crashStack, static_cast<StopCause>(g_cause.load()), "crash");
    if (openReport(g_crashFile, "crash")) {
        writeAll(g_crashFile.file, g_crashReport.buf, g_crashReport.size, 0, true);
        copyText(g_stateReport, sizeof g_stateReport, g_crashFile.name);
    }
    g_runState = static_cast<int>(RunState::Crash);
    writeState();
}

ReportStack* freezeSamples(int& count) {
    count = kSamples;
    return g_samples;
}

void writeFreezeReport(int samples) {
    if (samples <= 0 || g_crashed.load() || g_reportDirLen == 0)
        return;
    // The part all samples share, counted from the bottom: the same function (its start), else the same address.
    ReportStack& s = g_samples[0];
    int shared = s.count;
    for (int k = 1; k < samples; ++k) {
        const ReportStack& o = g_samples[k];
        int same = 0;
        while (same < s.count && same < o.count) {
            const ReportFrame &a = s.frame[s.count - 1 - same], &b = o.frame[o.count - 1 - same];
            if (a.start != 0 && b.start != 0 ? a.start != b.start : a.pc != b.pc)
                break;
            ++same;
        }
        shared = std::min(shared, same);
    }
    for (int i = 0; i < s.count; ++i)
        s.frame[i].varies = shared > 0 && i < s.count - shared;
    compose(g_freezeReport, "freeze", s, StopCause::None, "freeze");
    closeFile(g_freezeFile.file);
    if (!openReport(g_freezeFile, "freeze"))
        return;
    writeAll(g_freezeFile.file, g_freezeReport.buf, g_freezeReport.size, 0, true);
    if (g_crashed.load())
        return;
    copyText(g_stateReport, sizeof g_stateReport, g_freezeFile.name);
    g_runState = static_cast<int>(RunState::Freeze);
    writeState();
}

void markFreezeRecovered() {
    if (g_freezeFile.file == kNoFile || g_crashed.load())
        return;
    char buf[kStateWidth + 1];
    Text t(buf, sizeof buf);
    putState(t, "freeze, recovered");
    writeAll(g_freezeFile.file, buf, t.n, g_freezeReport.stateAt, false);
    closeFile(g_freezeFile.file);
    int freeze = static_cast<int>(RunState::Freeze);
    if (g_runState.compare_exchange_strong(freeze, static_cast<int>(RunState::Running))) {
        g_stateReport[0] = 0;
        writeState();
    }
}

}  // namespace debug
}  // namespace kernel
