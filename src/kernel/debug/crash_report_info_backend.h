#pragma once
// What the game tells the crash reports before anything goes wrong: folders, version, hardware, place, mods, debug
// options and log lines. Included by main.cpp only, after the game's
// headers. Reads game memory, never writes it.
#include <SDL.h>
#include <bgfx/bgfx.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

#include "crash_handler.h"
#include "crash_report_writer.h"
#include "crash_reports.h"
#include "freeze_watch.h"
#include "../platform/data_location_backend.h"
#include "../platform/frame_rate_backend.h"
#include "../platform/mod_lua_backend.h"
#include "../platform/renderer_backend.h"
#include "../platform/settings_backend.h"
#include "../platform/version_backend.h"
#include "../save/mc_backend.h"

#if defined(_WIN32)
#include <intrin.h>
#include <windows.h>
#else
#include <sys/mman.h>
#include <sys/utsname.h>
#include <unistd.h>
#if defined(__ANDROID__)
#include <sys/system_properties.h>
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#endif
#endif

#if defined(_MSC_VER)
#define AOM_REPORT_NOINLINE __declspec(noinline)
#else
#define AOM_REPORT_NOINLINE __attribute__((noinline))
#endif

namespace kernel {
namespace debug {
namespace report_info {

inline bool automatedRun() {
    return std::getenv("AOM_HEADLESS") != nullptr || std::getenv("AOM_HIDDEN_WINDOW") != nullptr;
}

// Reports beside the saves and Screenshots (photo_index_backend.h folder()); AOM_REPORTS_DIR in its place. An automated
// run without that variable keeps its reports with the run states, out of the player's folder.
inline ReportSetup setup() {
    namespace fs = std::filesystem;
    ReportSetup s;
    std::error_code ec;
    s.stateDir = fs::absolute(::kernel::platform::dataRoot() / "crash_reports", ec);
    s.automated = automatedRun();
    if (const char* d = std::getenv("AOM_REPORTS_DIR"); d && *d) {
        s.reportDir = ::kernel::platform::dataPathFromUtf8(d);
    } else if (s.automated) {
        s.reportDir = s.stateDir;
    } else {
        const fs::path saves = ::kernel::mcHostBase();
        s.reportDir = (saves.has_parent_path() ? saves.parent_path() : fs::path()) / "Reports";
    }
    s.reportDir = fs::absolute(s.reportDir, ec);
#if defined(__ANDROID__) && AOM_ANDROID_APK
    s.displayDir = "Download/Awakening of Mono";
#else
    // The folder and the one it is in, unless that one could be the player's own.
    const fs::path parent = s.reportDir.parent_path(), above = parent.parent_path();
    const std::string dir = ::kernel::platform::dataPathToUtf8(s.reportDir.filename());
    const std::string in = ::kernel::platform::dataPathToUtf8(parent.filename());
    const std::string aboveName = ::kernel::platform::dataPathToUtf8(above.filename());
    s.displayDir = in.empty() || aboveName == "Users" || aboveName == "home" ? dir : in + "/" + dir;
#endif
    const std::string v = AOM_VERSION_STRING;
    const std::size_t at = v.rfind(" v");
    s.version = at == std::string::npos ? "v0.0.0" : v.substr(at + 1);
    return s;
}

#ifdef _WIN32
inline std::string registryText(HKEY root, const char* key, const char* name) {
    char b[256] = {};
    DWORD n = sizeof b - 1;
    return RegGetValueA(root, key, name, RRF_RT_REG_SZ, nullptr, b, &n) == ERROR_SUCCESS ? std::string(b)
                                                                                         : std::string();
}
#else
// The rest of the first line of a small system file that starts with key.
inline std::string systemLine(const char* path, const char* key) {
    std::string out;
    if (std::FILE* f = std::fopen(path, "r")) {
        char line[512];
        while (out.empty() && std::fgets(line, sizeof line, f))
            if (std::strncmp(line, key, std::strlen(key)) == 0)
                out = line + std::strlen(key);
        std::fclose(f);
    }
    const std::size_t a = out.find_first_not_of(" \t:=\""), b = out.find_last_not_of(" \t\r\n\"");
    return a == std::string::npos ? std::string() : out.substr(a, b - a + 1);
}
#endif

#ifdef __APPLE__
inline std::string sysctlText(const char* name) {
    char text[256] = {};
    std::size_t n = sizeof text - 1;
    return sysctlbyname(name, text, &n, nullptr, 0) == 0 ? std::string(text) : std::string();
}
#endif

inline std::string osText() {
#if defined(_WIN32)
    const char* const key = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    const std::string build = registryText(HKEY_LOCAL_MACHINE, key, "CurrentBuild");
    DWORD ubr = 0, n = sizeof ubr;
    RegGetValueA(HKEY_LOCAL_MACHINE, key, "UBR", RRF_RT_REG_DWORD, nullptr, &ubr, &n);
    return std::string(std::atoi(build.c_str()) >= 22000 ? "Windows 11" : "Windows 10") + " (build " + build + "." +
           std::to_string(ubr) + ")";
#elif defined(__ANDROID__)
    char release[PROP_VALUE_MAX] = {}, model[PROP_VALUE_MAX] = {};
    __system_property_get("ro.build.version.release", release);
    __system_property_get("ro.product.model", model);
    return std::string("Android ") + release + " (" + model + ")";
#elif defined(__APPLE__)
    return "macOS " + sysctlText("kern.osproductversion") + " (build " + sysctlText("kern.osversion") + ")";
#else
    const std::string name = systemLine("/etc/os-release", "PRETTY_NAME=");
    utsname u{};
    uname(&u);
    return (name.empty() ? std::string("Linux") : name) + " (" + u.release + ")";
#endif
}

inline std::string cpuText() {
    std::string s;
#if defined(_WIN32) && defined(_M_X64)
    int r[12] = {};
    __cpuid(r, 0x80000000);
    if (static_cast<unsigned>(r[0]) >= 0x80000004u) {
        __cpuid(r, 0x80000002);
        __cpuid(r + 4, 0x80000003);
        __cpuid(r + 8, 0x80000004);
        char b[49] = {};
        std::memcpy(b, r, 48);
        s = b;
    }
#elif defined(__ANDROID__)
    char soc[PROP_VALUE_MAX] = {};
    __system_property_get("ro.soc.model", soc);
    s = soc;
#elif defined(__APPLE__)
    s = sysctlText("machdep.cpu.brand_string");
#elif !defined(_WIN32)
    s = systemLine("/proc/cpuinfo", "model name");
#endif
    const std::size_t a = s.find_first_not_of(' ');
    s = a == std::string::npos ? "unknown" : s.substr(a);
    return s + ", " + std::to_string(SDL_GetCPUCount()) + " threads";
}

inline const char* vendorText(std::uint16_t id) {
    switch (id) {
    case BGFX_PCI_ID_NVIDIA:
        return "NVIDIA";
    case BGFX_PCI_ID_AMD:
        return "AMD";
    case BGFX_PCI_ID_INTEL:
        return "Intel";
    case BGFX_PCI_ID_ARM:
        return "Arm Mali";
    case BGFX_PCI_ID_APPLE:
        return "Apple";
    case 0x5143:
        return "Qualcomm Adreno";
    default:
        return "";
    }
}

// The name and driver version of the adapter bgfx runs on; by its ids alone where the system names none.
inline void gpuText(std::string& name, std::string& driver) {
    const bgfx::Caps* const caps = bgfx::getCaps();
    if (caps == nullptr || bgfx::getRendererType() == bgfx::RendererType::Noop) {
        name = "none (no rendering)";
        return;
    }
    char ids[64];
#ifdef _WIN32
    std::snprintf(ids, sizeof ids, "ven_%04x&dev_%04x", static_cast<unsigned>(caps->vendorId),
                  static_cast<unsigned>(caps->deviceId));
    for (int i = 0; i < 32; ++i) {
        char key[128];
        std::snprintf(key, sizeof key,
                      "SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\%04d", i);
        std::string match = registryText(HKEY_LOCAL_MACHINE, key, "MatchingDeviceId");
        for (char& c : match)
            c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
        // OpenGL gives a vendor at most: then the first adapter of that vendor.
        const std::string want = caps->deviceId != 0 ? std::string(ids) : std::string(ids, 8);
        if (match.empty() || (caps->vendorId != 0 && match.find(want) == std::string::npos))
            continue;
        name = registryText(HKEY_LOCAL_MACHINE, key, "DriverDesc");
        driver = registryText(HKEY_LOCAL_MACHINE, key, "DriverVersion");
        // NVIDIA's own number is the last five digits: 32.0.15.6094 is 560.94.
        if (match.find("ven_10de") != std::string::npos) {
            std::string d;
            for (char c : driver)
                if (c >= '0' && c <= '9')
                    d += c;
            if (d.size() > 5)
                driver = d.substr(d.size() - 5, 3) + "." + d.substr(d.size() - 2);
        }
        break;
    }
#elif defined(__ANDROID__)
    name = systemLine("/sys/class/kgsl/kgsl-3d0/gpu_model", "");
#else
    driver = systemLine("/sys/module/nvidia/version", "");
    if (caps->vendorId != BGFX_PCI_ID_NVIDIA)
        driver.clear();
#endif
    if (name.empty()) {
        std::snprintf(ids, sizeof ids, " %04x:%04x", static_cast<unsigned>(caps->vendorId),
                      static_cast<unsigned>(caps->deviceId));
        name = std::string(vendorText(caps->vendorId)) + ids;
    }
}

inline std::string rendererText() {
    namespace r = ::kernel::platform::renderer;
    auto name = [](bgfx::RendererType::Enum t) -> std::string {
        return t == bgfx::RendererType::Direct3D11 ? "D3D11" : bgfx::getRendererName(t);
    };
    const bgfx::RendererType::Enum now = bgfx::getRendererType(), failed = r::failedBefore(),
                                   asked = r::typeOf(r::saved());
    const bgfx::RendererType::Enum from = failed != bgfx::RendererType::Count ? failed : asked;
    std::string s = name(now);
    if (now != bgfx::RendererType::Noop && from != bgfx::RendererType::Count && from != now)
        s += " (fallback from " + name(from) + ")";
    return s;
}

inline std::string hardwareText(SDL_Window* window) {
    static const std::string s_os = osText(), s_cpu = cpuText();
    static std::string s_gpu, s_driver;
    if (s_gpu.empty())
        gpuText(s_gpu, s_driver);
    std::string s = "OS: " + s_os + "\nCPU: " + s_cpu + "\nRAM: " + std::to_string(SDL_GetSystemRAM()) +
                    " MB\nGPU: " + s_gpu + "\nDriver: " + (s_driver.empty() ? "unknown" : s_driver) +
                    "\nRenderer: " + rendererText();
    int w = 0, h = 0;
    if (window)
        SDL_GetWindowSize(window, &w, &h);
    const char* const render = ::kernel::platform::setting("AOM_RENDER_RES");
    s += "\nResolution: " + std::to_string(w) + "x" + std::to_string(h);
    if (render && *render)
        s += std::string(" (render ") + render + ")";
    s += "\nRefresh: " + std::to_string(::runtime::hostDisplayRefreshHz()) + " Hz\nFrame limit: ";
    using ::kernel::platform::FrameRateLimit;
    const FrameRateLimit l = ::kernel::platform::frameRateLimit();
    s += l == FrameRateLimit::Fps30         ? "30"
         : l == FrameRateLimit::Fps60       ? "60"
         : l == FrameRateLimit::MatchScreen ? "match screen"
                                            : "unlimited";
    const char* const pack = ::kernel::platform::setting("AOM_TEXTURE_PACK");
    return s + "\nTexture packs: " + (pack && *pack ? pack : "none") +
           "\nControllers: " + ::kernel::pad_devices::reportText() + "\n";
}

// YattsukeGetSeamlessAreaCenter's 600-unit grid, by the camera.
inline int placeArea() {
    const float x = ::gcGlobal()->cameraPos[0], z = ::gcGlobal()->cameraPos[2];
    auto cell = [](float v) { return v >= 0.0f && v < 10.0f ? static_cast<int>(v) : v >= 10.0f ? 9 : 0; };
    return cell((z + 3000.0f) / 600.0f) * 10 + cell((3000.0f - x) / 600.0f);
}

// The row the story is at: the colossus being sought or fought.
inline const char* placeColossus() {
    static const char* const kNames[16] = {"Valus",   "Quadratus", "Gaius",   "Phaedra", "Avion",   "Barba",
                                           "Hydrus",  "Kuromori",  "Basaran", "Dirge",   "Celosia", "Pelagia",
                                           "Phalanx", "Cenobia",   "Argus",   "Malus"};
    const int row = activeBossCachedIdx();
    return row >= 0 && row < 16 ? kNames[row] : "";
}

inline const char* placeKind() {
    constexpr int kShrineArea = 45;
    if (::gcGlobal()->curStage < 0)
        return "starting";
    if (::titleMenuOpen() != 0 && gstatTimeAttackMode() == 0)
        return "title";
    if ((::__gameMode() & 1) != 0)  // the opening, the ending and every cutscene between
        return "cutscene";
    return *placeColossus() ? "colossus" : placeArea() == kShrineArea ? "shrine" : "land";
}

// For the developer: the report's "Where in the game".
inline std::string whereText() {
    const std::string kind = placeKind();
    if (kind == "starting")
        return kind;
    std::string s = "stage " + std::to_string(::gcGlobal()->curStage);
    if (kind == "title" || kind == "cutscene")
        return s + ", " + kind;
    s += ", area " + std::to_string(placeArea());
    if (kind == "colossus")
        s += ", colossus " + std::to_string(activeBossCachedIdx() + 1) + " (" + placeColossus() + ")";
    return s;
}

// For the player: ReportField::Place.
inline std::string placeField() {
    const std::string kind = placeKind();
    if (kind == "starting")
        return std::string();
    const bool playing = kind != "title" && kind != "cutscene", hard = gameHardMode() != 0;
    const std::string name = kind == "colossus" ? placeColossus() : "";
    const std::string text = kind == "title"      ? "Title screen"
                             : kind == "cutscene" ? "Cutscene"
                             : kind == "shrine"   ? "Shrine of Worship"
                             : kind == "land"     ? "Forbidden Lands"
                                                  : name;
    return text +
           (!playing ? ""
            : hard   ? ", Hard"
                     : ", Normal") +
           "\nPlace key: " + kind + "|" + name + "|" +
           (!playing ? ""
            : hard   ? "hard"
                     : "normal") +
           "\n";
}

inline std::string modeText() {
    std::string s = gameHardMode() != 0 ? "Hard" : "Normal";
    if (::gamecore::aom_bossRushRunning())
        s += ", Boss Rush";
    else if (gstatTimeAttackMode() != 0)
        s += ", Time Attack";
    if (::kernel::platform::coopOn())
        s += ", co-op";
    return s;
}

inline SDL_LogOutputFunction& chainedLog() {
    static SDL_LogOutputFunction f = nullptr;
    return f;
}
inline void* g_chainedLogUser = nullptr;
inline void SDLCALL logHook(void*, int category, SDL_LogPriority priority, const char* message) {
    noteLogLine(message);
    chainedLog()(g_chainedLogUser, category, priority, message);
}

inline void debugOptionsFrame() {
#if AOM_DEBUG_TOOLS
    // The ones a key turns on; every other goes through debug_menu_driver.h.
    const struct {
        bool on;
        const char* id;
    } kOpen[] = {{::manager::debugUI().showCollisionViz, "collision_view"}, {::aom::freeCam().enabled, "free_camera"}};
    static bool s_seen[sizeof kOpen / sizeof kOpen[0]] = {};
    for (std::size_t i = 0; i < sizeof kOpen / sizeof kOpen[0]; ++i)
        if (kOpen[i].on && !s_seen[i]) {
            s_seen[i] = true;
            noteDebugOption(kOpen[i].id);
        }
#endif
}

#if AOM_DEBUG_TOOLS
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4717)
#endif
// AOM_CRASH_TEST=<kind>[@<frame>] stops the game for real, to prove the reports.
struct CrashTest {
    static inline volatile int s_sink = 0;
    AOM_REPORT_NOINLINE static void nullWrite() {
        *reinterpret_cast<volatile int*>(static_cast<std::uintptr_t>(s_sink)) = 1;
    }
    AOM_REPORT_NOINLINE static int overflow(int n) {
        volatile char pad[2048];
        pad[n & 2047] = static_cast<char>(n);
        return overflow(n + 1) + pad[(n + 1) & 2047];
    }
    AOM_REPORT_NOINLINE static void hang(double seconds) {
        const std::uint64_t end = SDL_GetTicks64() + static_cast<std::uint64_t>(seconds * 1000.0);
        while (SDL_GetTicks64() < end)
            SDL_Delay(1);
    }
    template <void (*Fn)()> static void onFiber() {
#ifdef _WIN32
        const LPVOID back = IsThreadAFiber() ? GetCurrentFiber() : ConvertThreadToFiber(nullptr);
        (void)back;
        SwitchToFiber(CreateFiberEx(
            0, 0x100000, 0,
            [](LPVOID) {
                fiberStackGuarantee();
                Fn();
            },
            nullptr));
#else
        ::kernel::platform::hostFiberThreadInit();
        ::kernel::platform::hostFiberSwitch(
            ::kernel::platform::hostFiberCreate(0x100000, [](void*) { Fn(); }, nullptr));
#endif
    }
    // The game's own code then stops, on its own stack, at its next display list call.
    static void closeDrawState() {
        const std::uintptr_t at = static_cast<std::uint32_t>(cell::kernel::dlState);
#ifdef _WIN32
        DWORD was = 0;
        VirtualProtect(reinterpret_cast<void*>(at), 1, PAGE_NOACCESS, &was);
#else
        const std::uintptr_t page = static_cast<std::uintptr_t>(sysconf(_SC_PAGESIZE));
        mprotect(reinterpret_cast<void*>(at & ~(page - 1)), page, PROT_NONE);
#endif
    }
    static void overflowNow() { s_sink = overflow(0); }

    static void run(const std::string& kind) {
        if (kind == "null")
            nullWrite();
        else if (kind == "abort")
            std::abort();
        else if (kind == "overflow")
            overflowNow();
        else if (kind == "fiber")
            onFiber<&nullWrite>();
        else if (kind == "fiber_overflow")
            onFiber<&overflowNow>();
        else if (kind == "thread")
            std::thread(&nullWrite).join();
        else if (kind == "oom")
            s_sink = static_cast<int>(reinterpret_cast<std::uintptr_t>(::operator new(~std::size_t{0} >> 1)));
        else if (kind == "game")
            closeDrawState();
        else if (kind == "hang")
            hang(1e6);
        else if (kind == "hang_recover")
            hang(25.0);
#ifdef _WIN32
        else if (kind == "param")
            std::printf(reinterpret_cast<const char*>(static_cast<std::uintptr_t>(s_sink)));
#endif
        else
            SDL_Log("[crash-test] no such kind: %s", kind.c_str());
    }
    static void frame() {
        static const char* const spec = std::getenv("AOM_CRASH_TEST");
        static long s_frame = -1;  // the first call is crashReportsStart's, frame 0
        if (spec == nullptr)
            return;
        if (s_frame < 0) {
            const LastRun& l = lastRun();
            static const char* const kEnds[] = {"none", "clean", "crash", "freeze", "no report"};
            SDL_Log("[crash-test] last run: %s; %s; %s; %s", kEnds[static_cast<int>(l.end)],
                    l.report ? l.report->displayPath.c_str() : "-", l.report ? l.report->canonical.c_str() : "-",
                    l.report && l.report->modded ? "modded" : "not modded");
        }
        const char* const at = std::strchr(spec, '@');
        if (++s_frame == (at ? std::strtol(at + 1, nullptr, 10) : 300)) {
            SDL_Log("[crash-test] %s", spec);
            run(at ? std::string(spec, at) : std::string(spec));
        }
    }
};
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
#endif

}  // namespace report_info

// lastRun() before this process is the run, for the startup window.
inline void crashReportsPeekLastRun() {
    crashReportsPeek(report_info::setup());
}

// From here on this process is a run. After installCrashHandler, before the PS2 memory.
inline void crashReportsStart() {
    crashReportsBegin(report_info::setup());
    SDL_LogGetOutputFunction(&report_info::chainedLog(), &report_info::g_chainedLogUser);
    SDL_LogSetOutputFunction(&report_info::logHook, nullptr);
    setReportField(ReportField::Hardware,
                   "OS: " + report_info::osText() + "\nCPU: " + report_info::cpuText() + "\nRenderer: not started\n");
    setReportField(ReportField::GameState, "Where: starting\nMode: none\n");
    for (const char* v : {"AOM_BOSS", "AOM_WARP", "AOM_START_STAGE"})
        if (std::getenv(v))
            noteDebugOption("warp");
#if AOM_DEBUG_TOOLS
    report_info::CrashTest::frame();
#endif
}

inline void crashReportsRefresh(SDL_Window* window) {
    setReportField(ReportField::Hardware, report_info::hardwareText(window));
    std::string mods;
    for (const std::string& m : ::kernel::platform::modsInForceList())
        mods += m + "\n";
    setReportField(ReportField::ModList, mods);
}

// Top of the display loop: the frame before it is complete.
inline void crashReportsFrame(SDL_Window* window) {
    const std::uint32_t flags = SDL_GetWindowFlags(window);
    freezeBeat((flags & SDL_WINDOW_MINIMIZED) != 0, (flags & SDL_WINDOW_INPUT_FOCUS) != 0);
    report_info::debugOptionsFrame();
    static std::uint64_t s_next = 0;
    if (const std::uint64_t now = SDL_GetTicks64(); now >= s_next) {
        s_next = now + 1000;
        crashReportsRefresh(window);
        setReportField(ReportField::GameState,
                       "Where: " + report_info::whereText() + "\nMode: " + report_info::modeText() + "\n");
        setReportField(ReportField::Place, report_info::placeField());
    }
#if AOM_DEBUG_TOOLS
    report_info::CrashTest::frame();
#endif
}

inline std::map<std::string, std::string> currentSystemFields() {
    std::map<std::string, std::string> f;
    f["version"] = reportVersion();
    f["hardware"] = reportFieldText(ReportField::Hardware);
    f["mod_list"] = reportFieldText(ReportField::ModList);
    f["mod_api_version"] = std::to_string(::kernel::platform::kModApiVersion);
    std::string s;
    for (const auto& [key, value] : ::kernel::platform::SettingsBackend::get().values)
        if (!value.empty())
            s += key + " = " + value + "\n";
    f["settings"] = scrubText(s);
    return f;
}

}  // namespace debug
}  // namespace kernel
