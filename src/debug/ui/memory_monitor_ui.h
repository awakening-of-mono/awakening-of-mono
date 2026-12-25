#pragma once
#if AOM_DEBUG_TOOLS

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <SDL.h>
#include "../../kernel/memory/heap_link.h"
#include "debug_ui.h"
#include "../../kernel/platform/platform_backend.h"
#include "../../kernel/memory/malloc_alloc_struct.h"

// MEMORYMON (e3demo DBGCORE 0x4E38..0x7368) and ROOTMENU "Memory dump" (0x45F8). The window reads the
// partition chains in the layout partitionDumpRecursive walks; the dump is iosDebugPartitionFileDump.
// iosFollowAllLink is not offered: it BREAKs on any block above 0x02000000 (the PS2's 32 MB), and the
// host heap window runs to 0x08000000.
namespace manager {
namespace memmon_detail {

struct Ptn {
    std::uint32_t addr = 0;
    int depth = 0;
    std::uint32_t used = 0, free = 0, largestFree = 0;
    int usedBlocks = 0, freeBlocks = 0;
    std::uint32_t owner = 0;  // the USE block holding a child partition
};

inline std::uint32_t rd(std::uint32_t a) {
    return *reinterpret_cast<const std::uint32_t*>(static_cast<std::uintptr_t>(a));
}

inline bool inRam(std::uint32_t a, std::size_t n) {
    return a != 0 && ::kernel::ps2mem::isMapped(a, n);
}

inline void walk(std::uint32_t ptn, int depth, std::vector<Ptn>& out, std::uint32_t owner) {
    if (!inRam(ptn, 12) || depth > 8 || out.size() >= 16384)
        return;
    const std::size_t me = out.size();
    out.push_back(Ptn{ptn, depth, 0, 0, 0, 0, 0, owner});
    std::uint32_t block =
        ::kernel::heaplink::lnkAddr(::kernel::ps2mem::ps2ptr<const ::kernel::MallocPtn>(ptn)->firstBlock);
    std::uint32_t prev = 0;
    int guard = 0;
    while (block != 0 && block > prev && inRam(block, 16) && ++guard < 200000) {
        const ::kernel::MallocAlloc* const alloc = ::kernel::ps2mem::ps2ptr<const ::kernel::MallocAlloc>(block);
        const std::uint32_t size = ::kernel::heaplink::lnkAddr(alloc->size);
        const std::uint32_t hdr12 = alloc->prevAllocAndFlags;
        if (((hdr12 >> 24) & 1u) != 0) {
            out[me].used += size;
            ++out[me].usedBlocks;
            if (((hdr12 >> 25) & 1u) != 0)
                walk(block + 36u, depth + 1, out, block);
        } else {
            out[me].free += size;
            ++out[me].freeBlocks;
            if (size > out[me].largestFree)
                out[me].largestFree = size;
        }
        prev = block;
        block = ::kernel::heaplink::lnkAddr(alloc->nextAlloc);
    }
}

inline std::vector<Ptn> snapshot() {
    std::vector<Ptn> v;
    walk(::kernel::rootPtn, 0, v, 0);
    return v;
}

// The lock iosDebugPartitionFileDump takes; called from the host frame, they may
// only run while it is free, or WaitSema would park the host thread.
inline bool mallocLockFree() {
    const std::int32_t id = mallocSema();
    auto& ts = ::kernel::getThreadSystem();
    return id >= 0 && id < ::kernel::SEMA_MAX && ts.semas[id].active && ts.semas[id].count > 0;
}

inline std::string dumpPath() {
    char* pref = SDL_GetPrefPath("AwakeningOfMono", "debug");
    std::string dir = pref ? pref : "";
    SDL_free(pref);
    char name[64];
    std::snprintf(name, sizeof name, "memory_dump_%u.txt", static_cast<unsigned>(SDL_GetTicks()));
    return dir + name;
}

struct State {
    std::string lastDump;
    long lastDumpBytes = -1;
};
inline State& state() {
    static State s;
    return s;
}

inline bool dumpToFile() {
    if (!mallocLockFree())
        return false;
    const std::string path = dumpPath();
    const std::int32_t fd = LoaderSysFOpen(path.c_str(), 0x602, 0);
    if (fd < 0)
        return false;
    ::kernel::iosDebugPartitionFileDump(::kernel::rootPtn, 0, fd);
    LoaderSysFClose(fd);
    state().lastDump = path;
    state().lastDumpBytes = -1;
    if (FILE* f = std::fopen(path.c_str(), "rb")) {
        std::fseek(f, 0, SEEK_END);
        state().lastDumpBytes = std::ftell(f);
        std::fclose(f);
    }
    return true;
}

// AOM_MEMMON_TEST=<render frame>.
inline void selfTest() {
    static const long start = [] {
        const char* e = std::getenv("AOM_MEMMON_TEST");
        return e ? std::strtol(e, nullptr, 10) : -1L;
    }();
    static long frame = 0;
    if (start < 0 || frame++ != start)
        return;
    const std::vector<Ptn> v = snapshot();
    SDL_Log("[memmon] partitions=%d", static_cast<int>(v.size()));
    for (std::size_t i = 0; i < v.size() && i < 24; ++i)
        SDL_Log("[memmon] %*s0x%08x used=0x%x (%d) free=0x%x (%d) largest=0x%x", v[i].depth * 2, "", v[i].addr,
                v[i].used, v[i].usedBlocks, v[i].free, v[i].freeBlocks, v[i].largestFree);
    const bool lockFree = mallocLockFree();
    SDL_Log("[memmon] malloc lock free=%d", lockFree ? 1 : 0);
    if (dumpToFile())
        SDL_Log("[memmon] iosDebugPartitionFileDump -> %s (%ld bytes)", state().lastDump.c_str(),
                state().lastDumpBytes);
    else
        SDL_Log("[memmon] dump not written");
}

}  // namespace memmon_detail

inline void DebugUI::drawMemoryMonitor() {
    namespace D = memmon_detail;
    D::selfTest();
#if HAS_IMGUI
    if (!ImGuiDrv::shown(showMemoryMonitor))
        return;
    ImGuiDrv::SetNextWindowSize(ImVec2(560, 420), ImGuiCond_FirstUseEver);
    if (!ImGuiDrv::Begin("Memory monitor", &showMemoryMonitor)) {
        ImGuiDrv::End();
        return;
    }
    const std::vector<D::Ptn> v = D::snapshot();
    const bool lockFree = D::mallocLockFree();
    ImGui::BeginDisabled(!lockFree);
    if (ImGuiDrv::Button("Memory dump"))
        D::dumpToFile();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("iosDebugPartitionFileDump(rootPtn) to a file in the user data folder");
    ImGui::EndDisabled();
    if (!D::state().lastDump.empty())
        ImGui::TextWrapped("Last dump: %s (%ld bytes)", D::state().lastDump.c_str(), D::state().lastDumpBytes);
    ImGui::Text("%d partitions", static_cast<int>(v.size()));
    ImGui::Separator();
    if (ImGui::BeginTable("ptn", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable)) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Partition");
        ImGui::TableSetupColumn("Used", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Used KB");
        ImGui::TableSetupColumn("Free KB");
        ImGui::TableSetupColumn("Largest free KB");
        ImGui::TableHeadersRow();
        ImGuiListClipper clip;
        clip.Begin(static_cast<int>(v.size()));
        while (clip.Step())
            for (int row = clip.DisplayStart; row < clip.DisplayEnd; ++row) {
                const D::Ptn& p = v[static_cast<std::size_t>(row)];
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Indent(static_cast<float>(p.depth) * 10.0f);
                if (p.depth == 0)
                    ImGui::Text("Root Partition");
                else
                    ImGui::Text("0x%08X", p.addr);
                ImGui::Unindent(static_cast<float>(p.depth) * 10.0f);
                ImGui::TableNextColumn();
                const std::uint32_t total = p.used + p.free;
                ImGui::ProgressBar(total ? static_cast<float>(p.used) / static_cast<float>(total) : 0.0f,
                                   ImVec2(-1, 0));
                ImGui::TableNextColumn();
                ImGui::Text("%u (%d)", p.used / 1024u, p.usedBlocks);
                ImGui::TableNextColumn();
                ImGui::Text("%u (%d)", p.free / 1024u, p.freeBlocks);
                ImGui::TableNextColumn();
                ImGui::Text("%u", p.largestFree / 1024u);
            }
        ImGui::EndTable();
    }
    ImGuiDrv::End();
#endif
}

}  // namespace manager
#endif  // AOM_DEBUG_TOOLS
