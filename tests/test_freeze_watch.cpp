// The freeze watchdog (src/kernel/debug/freeze_watch.h) in real time, one process a case, all at once: about 40 s.
// test_freeze_watch <empty folder>. A case is a process whose main thread stops its frames for a while; the parent reads
// whether it left a report. Not covered: a real window (minimise, drag) and the system's own sleep.
#include "../src/kernel/debug/crash_handler.h"
#include "../src/kernel/debug/crash_report_writer.h"
#include "../src/kernel/debug/freeze_watch.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace kernel::debug;
namespace fs = std::filesystem;

static void wait(double seconds) {
    std::this_thread::sleep_for(std::chrono::duration<double>(seconds));
}
static void frames(double seconds, bool minimised = false) {
    for (int i = 0; i < static_cast<int>(seconds * 10.0); ++i) {
        freezeBeat(minimised, true);
        wait(0.1);
    }
}

static int child(const std::string& what) {
    installCrashHandler();
    ReportSetup s;
    s.stateDir = "crash_reports";
    s.reportDir = "Reports";
    s.version = "v0.0.1";
    crashReportsBegin(s);
    freezeWatchStart();
    frames(1.0, what == "minimised");
    if (what == "pump") {
        const FreezePause pause;
        wait(20.0);
    } else if (what == "loading") {
        for (int i = 0; i < 40; ++i) {
            freezeProgress();
            wait(0.5);
        }
    } else if (what == "stopped") {
        wait(10.0);  // the parent stops the whole process for 20 s of it
    } else {
        wait(20.0);
    }
    frames(2.0);
    return 0;
}

struct Case {
    const char* name;
    bool report;
};
static const Case kCases[] = {{"stall", true},    {"pump", false},    {"minimised", false},
                              {"loading", false}, {"stopped", false}, {"debugged", false}};

#ifdef _WIN32
static void runCase(const std::string& exe, const fs::path& dir, const std::string& what, int& code) {
    STARTUPINFOA si = {};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi = {};
    std::string cmd = "\"" + exe + "\" --child " + what;
    if (!CreateProcessA(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW | (what == "debugged" ? DEBUG_ONLY_THIS_PROCESS : 0), nullptr,
                        dir.string().c_str(), &si, &pi))
        return;
    if (what == "debugged") {
        DEBUG_EVENT e;
        while (WaitForDebugEvent(&e, INFINITE)) {
            const bool ended = e.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT;
            if (e.dwDebugEventCode == CREATE_PROCESS_DEBUG_EVENT)
                CloseHandle(e.u.CreateProcessInfo.hFile);
            else if (e.dwDebugEventCode == LOAD_DLL_DEBUG_EVENT)
                CloseHandle(e.u.LoadDll.hFile);
            const bool start = e.dwDebugEventCode == EXCEPTION_DEBUG_EVENT &&
                               e.u.Exception.ExceptionRecord.ExceptionCode == EXCEPTION_BREAKPOINT;
            ContinueDebugEvent(e.dwProcessId, e.dwThreadId,
                               e.dwDebugEventCode != EXCEPTION_DEBUG_EVENT || start ? DBG_CONTINUE
                                                                                    : DBG_EXCEPTION_NOT_HANDLED);
            if (ended)
                break;
        }
    }
    if (what == "stopped") {
        using Fn = LONG(NTAPI*)(HANDLE);
        const HMODULE nt = GetModuleHandleA("ntdll.dll");
        wait(4.0);
        reinterpret_cast<Fn>(GetProcAddress(nt, "NtSuspendProcess"))(pi.hProcess);
        wait(20.0);
        reinterpret_cast<Fn>(GetProcAddress(nt, "NtResumeProcess"))(pi.hProcess);
    }
    WaitForSingleObject(pi.hProcess, 60000);
    DWORD rc = 1;
    GetExitCodeProcess(pi.hProcess, &rc);
    code = static_cast<int>(rc);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}
#else
static void runCase(const std::string& exe, const fs::path& dir, const std::string& what, int& code) {
    const pid_t pid = fork();
    if (pid == 0) {
        if (chdir(dir.c_str()) == 0)
            execl(exe.c_str(), exe.c_str(), "--child", what.c_str(), nullptr);
        _exit(127);
    }
    if (what == "stopped") {
        wait(4.0);
        kill(pid, SIGSTOP);
        wait(20.0);
        kill(pid, SIGCONT);
    }
    int st = 1;
    waitpid(pid, &st, 0);
    code = WIFEXITED(st) ? WEXITSTATUS(st) : 128;
}
#endif

int main(int argc, char** argv) {
    if (argc == 3 && std::strcmp(argv[1], "--child") == 0)
        return child(argv[2]);
    if (argc != 2) {
        std::printf("usage: test_freeze_watch <empty folder>\n");
        return 2;
    }
    const std::string exe = fs::absolute(argv[0]).string();
    const fs::path root = fs::absolute(argv[1]);
    constexpr int kCount = static_cast<int>(sizeof kCases / sizeof kCases[0]);
    int codes[kCount];
    std::vector<std::thread> runs;
    for (int i = 0; i < kCount; ++i) {
        codes[i] = -1;
#ifndef _WIN32
        if (std::strcmp(kCases[i].name, "debugged") == 0)
            continue;
#endif
        fs::create_directories(root / kCases[i].name);
        runs.emplace_back([&, i] { runCase(exe, root / kCases[i].name, kCases[i].name, codes[i]); });
    }
    for (std::thread& t : runs)
        t.join();
    int failed = 0;
    for (int i = 0; i < kCount; ++i) {
        if (codes[i] == -1) {
            std::printf("%-10s not run\n", kCases[i].name);
#ifdef _WIN32
            ++failed;
#endif
            continue;
        }
        std::string text;
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(root / kCases[i].name / "Reports", ec)) {
            std::stringstream b;
            b << std::ifstream(e.path()).rdbuf();
            text += b.str();
        }
        const bool recovered = text.find("\nState: freeze, recovered") != std::string::npos;
        const bool ok = codes[i] == 0 && (kCases[i].report ? recovered : text.empty());
        failed += ok ? 0 : 1;
        std::printf("%-10s exit %d, %s: %s\n", kCases[i].name, codes[i],
                    text.empty() ? "no report"
                    : recovered  ? "a recovered freeze"
                                 : "a freeze",
                    ok ? "ok" : "FAIL");
    }
    return failed ? 1 : 0;
}
