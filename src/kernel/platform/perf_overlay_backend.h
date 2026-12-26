#pragma once
// Performance overlay (PC extra, settings perf_overlay / perf_overlay_scale): a compact block of rows in the
// top-left corner, after RivaTuner's on-screen display. Only what the host reads without admin rights or a
// vendor SDK: frames a second and frame time, the renderer, the GPU's frame time and video memory (bgfx's
// stats on every renderer: on Vulkan the game's use and budget from VK_EXT_memory_budget; on D3D11 the game's
// own use from DXGI; OpenGL gives no memory figure, which shows as n/a), and the CPU and RAM use of the game
// and of the whole system (Windows, and Linux/Android through /proc; a row the platform cannot fill is left
// out). Temperatures, clocks, load and power need the vendors' libraries (NVAPI, ADL) or WMI, so they are
// not shown.
// Every metric but the frame count is sampled twice a second, and only while the overlay is on.
#include <SDL.h>
#include <bgfx/bgfx.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <cfloat>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "../render/imgui_bgfx_backend.h"
#include "frame_counter_backend.h"
#include "settings_backend.h"
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
// The COM headers spell pointers with the legacy near/far macros, which kernel_decls.h undefines.
#ifndef near
#define near
#endif
#ifndef far
#define far
#endif
#include <d3d11.h>
#include <dxgi1_4.h>
#undef near
#undef far
#elif defined(__APPLE__)
#include <mach/mach.h>
#include <sys/resource.h>
#include <sys/sysctl.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

namespace kernel {
namespace platform {
namespace perfOverlay {

inline constexpr float kScaleMin = 0.5f, kScaleMax = 4.0f;

// perf_overlay: 1 shows the overlay. Re-read after each save.
inline bool enabled() {
    static bool on = false;
    static std::uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_PERF_OVERLAY");
        on = v && std::atoi(v) != 0;
    }
    return on;
}

// perf_overlay_scale: the overlay's size, kScaleMin..kScaleMax (1: 16-pixel rows).
inline float scale() {
    static float sc = 1.0f;
    static std::uint32_t seen = ~0u;
    if (seen != settingsGeneration()) {
        seen = settingsGeneration();
        const char* v = setting("AOM_PERF_OVERLAY_SCALE");
        sc = (v && *v) ? static_cast<float>(std::atof(v)) : 1.0f;
        sc = !(sc >= kScaleMin) ? (sc > 0.0f ? kScaleMin : 1.0f) : sc > kScaleMax ? kScaleMax : sc;
    }
    return sc;
}

inline void saveEnabled(bool on) {
    SettingsBackend::get().saveFlag("perf_overlay", on);
}
inline void saveScale(float sc) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%.2f", static_cast<double>(sc));
    SettingsBackend::get().save("perf_overlay_scale", buf);
}

struct Metrics {
    std::uint64_t lastSample = 0;
    // -1: not available on this platform or renderer.
    double gpuMs = -1.0;
    std::int64_t vramUsedMb = -1, vramMaxMb = -1;
    double cpuGame = -1.0, cpuAll = -1.0;  // percent of all cores
    // The game's resident memory and (Windows) its private commit, which keeps growing with a leak even when
    // the system pages the working set out.
    std::int64_t ramGameMb = -1, ramCommitMb = -1, ramAllMb = -1, ramTotalMb = -1;
    // The previous CPU readings the next sample's percentages are taken against.
    std::uint64_t prevWall = 0, prevGameCpu = 0, prevBusy = 0, prevTotal = 0;
    bool havePrev = false;
};
inline Metrics& metrics() {
    static Metrics m;
    return m;
}

// The process's CPU time and the system's busy and total time, each in its own unit; false: unavailable.
inline bool readCpuTimes(std::uint64_t& game, std::uint64_t& busy, std::uint64_t& total) {
#ifdef _WIN32
    FILETIME c, e, k, u, idle, sk, su;
    if (!GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u) || !GetSystemTimes(&idle, &sk, &su))
        return false;
    auto q = [](const FILETIME& f) { return (std::uint64_t(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    game = q(k) + q(u);
    total = q(sk) + q(su);  // the system's kernel time includes its idle time
    busy = total - q(idle);
    return true;
#elif defined(__linux__)
    game = busy = total = 0;
    if (std::FILE* f = std::fopen("/proc/self/stat", "r")) {
        char buf[1024];
        const size_t n = std::fread(buf, 1, sizeof(buf) - 1, f);
        std::fclose(f);
        buf[n] = 0;
        const char* p = std::strrchr(buf, ')');  // the command name may hold spaces
        unsigned long long ut = 0, st = 0;
        if (!p || std::sscanf(p + 2, "%*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %llu %llu", &ut, &st) != 2)
            return false;
        game = ut + st;  // clock ticks, as /proc/stat
    } else {
        return false;
    }
    std::FILE* f = std::fopen("/proc/stat", "r");  // not readable by Android apps since Android 8
    if (!f)
        return false;
    unsigned long long v[8] = {};
    const int got = std::fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", &v[0], &v[1], &v[2], &v[3], &v[4],
                                &v[5], &v[6], &v[7]);
    std::fclose(f);
    if (got < 4)
        return false;
    for (unsigned long long x : v)
        total += x;
    busy = total - v[3] - v[4];  // idle and iowait
    return true;
#elif defined(__APPLE__)
    rusage use{};
    host_cpu_load_info_data_t load{};
    mach_msg_type_number_t n = HOST_CPU_LOAD_INFO_COUNT;
    if (getrusage(RUSAGE_SELF, &use) != 0 ||
        host_statistics(mach_host_self(), HOST_CPU_LOAD_INFO, reinterpret_cast<host_info_t>(&load), &n) != KERN_SUCCESS)
        return false;
    const auto ticks = [](const timeval& t) {
        return std::uint64_t(t.tv_sec) * 100 + std::uint64_t(t.tv_usec) / 10000;
    };
    game = ticks(use.ru_utime) + ticks(use.ru_stime);  // hundredths of a second, as the system's counts
    total = 0;
    for (const natural_t t : load.cpu_ticks)
        total += t;
    busy = total - load.cpu_ticks[CPU_STATE_IDLE];
    return true;
#else
    (void)game, (void)busy, (void)total;
    return false;
#endif
}

inline void sampleMemory(Metrics& m) {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
        m.ramGameMb = std::int64_t(pmc.WorkingSetSize >> 20);
        m.ramCommitMb = std::int64_t(pmc.PrivateUsage >> 20);
    }
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        m.ramTotalMb = std::int64_t(ms.ullTotalPhys >> 20);
        m.ramAllMb = std::int64_t((ms.ullTotalPhys - ms.ullAvailPhys) >> 20);
    }
#elif defined(__linux__)
    const long page = sysconf(_SC_PAGESIZE);
    if (std::FILE* f = std::fopen("/proc/self/statm", "r")) {
        unsigned long long size = 0, resident = 0;
        if (std::fscanf(f, "%llu %llu", &size, &resident) == 2 && page > 0)
            m.ramGameMb = std::int64_t((resident * static_cast<unsigned long long>(page)) >> 20);
        std::fclose(f);
    }
    if (std::FILE* f = std::fopen("/proc/meminfo", "r")) {
        char line[256];
        long long totalKb = -1, availKb = -1;
        while (std::fgets(line, sizeof(line), f)) {
            std::sscanf(line, "MemTotal: %lld kB", &totalKb);
            std::sscanf(line, "MemAvailable: %lld kB", &availKb);
        }
        std::fclose(f);
        if (totalKb > 0 && availKb >= 0) {
            m.ramTotalMb = totalKb >> 10;
            m.ramAllMb = (totalKb - availKb) >> 10;
        }
    }
#elif defined(__APPLE__)
    task_vm_info_data_t task{};
    mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&task), &n) == KERN_SUCCESS)
        m.ramGameMb = std::int64_t(task.phys_footprint >> 20);
    std::uint64_t installed = 0;
    std::size_t size = sizeof installed;
    vm_statistics64_data_t vm{};
    n = HOST_VM_INFO64_COUNT;
    if (sysctlbyname("hw.memsize", &installed, &size, nullptr, 0) == 0 &&
        host_statistics64(mach_host_self(), HOST_VM_INFO64, reinterpret_cast<host_info64_t>(&vm), &n) == KERN_SUCCESS) {
        const std::uint64_t available = (std::uint64_t(vm.free_count) + vm.inactive_count) * vm_kernel_page_size;
        m.ramTotalMb = std::int64_t(installed >> 20);
        m.ramAllMb = std::int64_t((installed - available) >> 20);
    }
#else
    (void)m;
#endif
}

// D3D11: the game's own video memory from DXGI (bgfx reports it there only through NVAPI). false: unavailable.
inline bool dxgiVideoMemory(std::int64_t& usedMb, std::int64_t& budgetMb) {
#ifdef _WIN32
    if (bgfx::getRendererType() != bgfx::RendererType::Direct3D11)
        return false;
    static IDXGIAdapter3* s_adapter = nullptr;
    static bool s_tried = false;
    if (!s_tried) {
        s_tried = true;
        const bgfx::InternalData* id = bgfx::getInternalData();
        auto* device = id ? static_cast<IUnknown*>(id->context) : nullptr;
        IDXGIDevice* dxgi = nullptr;
        if (device && SUCCEEDED(device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi)))) {
            IDXGIAdapter* adapter = nullptr;
            if (SUCCEEDED(dxgi->GetAdapter(&adapter))) {
                adapter->QueryInterface(__uuidof(IDXGIAdapter3), reinterpret_cast<void**>(&s_adapter));
                adapter->Release();
            }
            dxgi->Release();
        }
    }
    DXGI_QUERY_VIDEO_MEMORY_INFO info{};
    if (!s_adapter || FAILED(s_adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info)))
        return false;
    usedMb = std::int64_t(info.CurrentUsage >> 20);
    budgetMb = std::int64_t(info.Budget >> 20);
    return true;
#else
    (void)usedMb, (void)budgetMb;
    return false;
#endif
}

inline void sample() {
    Metrics& m = metrics();
    const std::uint64_t now = SDL_GetPerformanceCounter(), freq = SDL_GetPerformanceFrequency();
    if (m.lastSample != 0 && now - m.lastSample < freq / 2)
        return;
    m.lastSample = now;

    if (const bgfx::Stats* st = bgfx::getStats()) {
        m.gpuMs = (st->gpuTimerFreq > 0 && st->gpuTimeEnd > st->gpuTimeBegin)
                      ? double(st->gpuTimeEnd - st->gpuTimeBegin) * 1000.0 / double(st->gpuTimerFreq)
                      : -1.0;
        m.vramUsedMb = st->gpuMemoryUsed > 0 ? st->gpuMemoryUsed >> 20 : -1;
        m.vramMaxMb = st->gpuMemoryMax > 0 ? st->gpuMemoryMax >> 20 : -1;
    }
    dxgiVideoMemory(m.vramUsedMb, m.vramMaxMb);

    std::uint64_t game = 0, busy = 0, total = 0;
    if (readCpuTimes(game, busy, total)) {
        if (m.havePrev && total > m.prevTotal) {
            const double dTotal = double(total - m.prevTotal);
            m.cpuAll = 100.0 * double(busy - m.prevBusy) / dTotal;
            // The system's figures sum every core, in the process time's unit.
            m.cpuGame = 100.0 * double(game - m.prevGameCpu) / dTotal;
            if (m.cpuGame > 100.0)
                m.cpuGame = 100.0;
        }
        m.prevGameCpu = game;
        m.prevBusy = busy;
        m.prevTotal = total;
        m.havePrev = true;
    }
    sampleMemory(m);
}

inline const char* vendorName(std::uint16_t id) {
    switch (id) {
    case BGFX_PCI_ID_NVIDIA:
        return "NVIDIA";
    case BGFX_PCI_ID_AMD:
        return "AMD";
    case BGFX_PCI_ID_INTEL:
        return "Intel";
    case BGFX_PCI_ID_APPLE:
        return "Apple";
    case BGFX_PCI_ID_ARM:
        return "Arm";
    case BGFX_PCI_ID_MICROSOFT:
        return "Microsoft";
    default:
        return nullptr;
    }
}

// One row: the coloured label, then value/unit pairs (an empty value ends the row).
struct Row {
    const char* label;
    ImU32 colour;
    char value[4][24];
    char unit[4][24];
};

inline void drawRows(const Row* rows, int count) {
    const float sc = scale();
    ImFont* font = ::manager::imguiBgfxOverlayFont();
    if (!font)
        font = ImGui::GetFont();
    const float big = 16.0f * sc, small = 11.0f * sc, pad = 6.0f * sc, gap = 8.0f * sc, rowH = 18.0f * sc;
    const ImU32 kValue = IM_COL32(255, 160, 40, 255), kUnit = IM_COL32(235, 235, 235, 255),
                kShadow = IM_COL32(0, 0, 0, 200);
    ImDrawList* dl = ImGui::GetForegroundDrawList();

    float x0 = 4.0f * sc, y0 = 4.0f * sc;
    if (ImGuiWindow* bar = ImGui::FindWindowByName("##MainMenuBar"); bar && bar->WasActive)
        y0 += bar->Size.y;

    float labelW = 0.0f;
    for (int r = 0; r < count; ++r)
        labelW = ImMax(labelW, font->CalcTextSizeA(big, FLT_MAX, 0.0f, rows[r].label).x);
    float width = 0.0f;
    for (int r = 0; r < count; ++r) {
        float w = labelW;
        for (int i = 0; i < 4 && rows[r].value[i][0]; ++i)
            w += gap + font->CalcTextSizeA(big, FLT_MAX, 0.0f, rows[r].value[i]).x + 2.0f * sc +
                 font->CalcTextSizeA(small, FLT_MAX, 0.0f, rows[r].unit[i]).x;
        width = ImMax(width, w);
    }
    dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + width + 2.0f * pad, y0 + count * rowH + 2.0f * pad),
                      IM_COL32(0, 0, 0, 110), 3.0f * sc);

    auto text = [&](float size, float x, float y, ImU32 col, const char* s) {
        const float o = ImMax(1.0f, sc);
        dl->AddText(font, size, ImVec2(x + o, y + o), kShadow, s);
        dl->AddText(font, size, ImVec2(x, y), col, s);
        return font->CalcTextSizeA(size, FLT_MAX, 0.0f, s).x;
    };
    for (int r = 0; r < count; ++r) {
        const float y = y0 + pad + r * rowH;
        float x = x0 + pad;
        text(big, x, y, rows[r].colour, rows[r].label);
        x += labelW;
        for (int i = 0; i < 4 && rows[r].value[i][0]; ++i) {
            x += gap;
            x += text(big, x, y, kValue, rows[r].value[i]) + 2.0f * sc;
            // The unit sits on the value's baseline.
            x += text(small, x, y + (big - small) * 0.78f, kUnit, rows[r].unit[i]);
        }
    }
}

inline void setPair(Row& row, int i, const char* unit, const char* fmt, double v) {
    std::snprintf(row.value[i], sizeof(row.value[i]), fmt, v);
    std::snprintf(row.unit[i], sizeof(row.unit[i]), "%s", unit);
}

// A figure this renderer does not give.
inline void setNa(Row& row, int i, const char* unit) {
    std::snprintf(row.value[i], sizeof(row.value[i]), "n/a");
    std::snprintf(row.unit[i], sizeof(row.unit[i]), "%s", unit);
}

// Builds the rows from the latest sample and draws them into the open ImGui frame.
inline void drawOverlay() {
    const Metrics& m = metrics();
    const FrameCounter& fc = frameCounter();
    Row rows[5] = {};
    int n = 0;

    {
        Row& r = rows[n];
        r.label = "GPU";
        r.colour = IM_COL32(110, 230, 80, 255);
        int i = 0;
        if (m.gpuMs >= 0.0)
            setPair(r, i++, "ms", "%.1f", m.gpuMs);
        else
            setNa(r, i++, "ms");
        if (const char* v = bgfx::getCaps() ? vendorName(bgfx::getCaps()->vendorId) : nullptr) {
            std::snprintf(r.value[i], sizeof(r.value[i]), "%s", v);
            r.unit[i][0] = 0;
            ++i;
        }
        ++n;
    }
    {
        Row& r = rows[n++];
        r.label = "MEM";
        r.colour = IM_COL32(60, 210, 190, 255);
        if (m.vramUsedMb >= 0)
            setPair(r, 0, "MB", "%.0f", double(m.vramUsedMb));
        else
            setNa(r, 0, "MB");
        if (m.vramMaxMb > 0)
            setPair(r, 1, "MB budget", "%.0f", double(m.vramMaxMb));
    }
    if (m.cpuGame >= 0.0 || m.cpuAll >= 0.0) {
        Row& r = rows[n++];
        r.label = "CPU";
        r.colour = IM_COL32(80, 150, 255, 255);
        int i = 0;
        if (m.cpuGame >= 0.0)
            setPair(r, i++, "% game", "%.0f", m.cpuGame);
        if (m.cpuAll >= 0.0)
            setPair(r, i++, "% all", "%.0f", m.cpuAll);
    }
    if (m.ramGameMb >= 0 || m.ramAllMb >= 0) {
        Row& r = rows[n++];
        r.label = "RAM";
        r.colour = IM_COL32(150, 200, 255, 255);
        int i = 0;
        if (m.ramGameMb >= 0)
            setPair(r, i++, "MB game", "%.0f", double(m.ramGameMb));
        if (m.ramCommitMb >= 0)
            setPair(r, i++, "MB private", "%.0f", double(m.ramCommitMb));
        if (m.ramAllMb >= 0)
            setPair(r, i++, "MB all", "%.0f", double(m.ramAllMb));
    }
    {
        Row& r = rows[n++];
        r.label = bgfx::getRendererName(bgfx::getRendererType());
        r.colour = IM_COL32(255, 110, 200, 255);
        setPair(r, 0, "FPS", "%.0f", double(fc.fps));
        setPair(r, 1, "ms", "%.1f", double(fc.avgMs));
        setPair(r, 2, "ms max", "%.1f", double(fc.worstMs));
    }
    drawRows(rows, n);
}

// Once per GP pass, inside the ImGui frame the debug menu or the Mods window has open, else in a frame of its
// own (a build without the debug tools). Nothing at all while the overlay is off.
inline void frame(SDL_Window* window) {
    if (!enabled() || !window || bgfx::getRendererType() == bgfx::RendererType::Noop)
        return;
    sample();
    if (!ImGui::GetCurrentContext())
        ::manager::imguiBgfxCreate();
    const bool own = !ImGui::GetCurrentContext()->WithinFrameScope;
    if (own)
        ::manager::imguiBgfxBeginFrame(window);
    drawOverlay();
    if (own)
        ::manager::imguiBgfxEndFrame();
}

}  // namespace perfOverlay
}  // namespace platform
}  // namespace kernel
