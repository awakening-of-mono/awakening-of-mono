#pragma once
#include "../../debug/debug_hooks_backend.h"
#include <cstdint>
// sheetFsLanguageCode (RETAIL MANAGER sect6 0x40323138, reloc-NAMED): ONE storage,
// defined in link_globals.cpp with the .data seed 1.
extern "C" int32_t sheetFsLanguageCode;
namespace manager {
extern int DldSysUndefSymbol;
}  // DldSysUndefSymbol sentinel (link_globals.cpp)

#include <cstdint>
#include <cstring>
#include <cctype>
#include <intrin.h>  // __debugbreak() -- the MIPS `break` traps in sheetLoadObjAndLinkLoadedList
#include <cstdlib>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <fstream>
#include <functional>
#include <filesystem>

#include "../../kernel/memory/ps2_memory.h"  // ps2mem::createPartition/mallocAlign/writeRegion/readRegion32
#include "../../kernel/memory/ps2_heap_backend.h"  // GAP-1 DEFORM P1/P2: faithful KERNEL size-class heap + partition (AOM_PLAYER_LV16_ANIM)
#include "../../kernel/isys/xff2_reloc.h"    // kernel::xff2RelocateInPlace + xff2DefaultExternalResolver
#include "xff_link_backend.h"                // xff v1 ASSET-module in-place link (LEG 11)
#include "../../kernel/isys/isys_backend.h"  // kernel::registerExportedSymbol
#include "../debug/loaded_models.h"          // manager::loadedModels() — F2 inspector registry (loader-place)

#include "../../kernel/kernel.h"  // kernel::isysGroupForFirst/Next/Exit + isysAddGroupWithLinkParam (sheetMgrResolve)
#include "../../kernel/sound/ios_sound.h"  // kernel::isysSearchSymbol(int32_t*,uint32_t) / isysResolveOneModuleObj
#include "stage_data_binder.h"             // manager::bindStageDataReferences (layout name-hash binder, PASS-3)
#include "../../kernel/io/nico_overlay_backend.h"  // kernel::NicoDiscStream (every NICO.DAT read)
#include "../../link/name_registry_backend.h"      // kernel::name_registry::shadowNote (shadow mode)

// LEG 11c deps: the model load-time init (model.h, same TU) + the arena
// allocator bridge (link_bridges.h).

namespace manager {

int32_t modelInitialize(uint32_t partition, int32_t modelData, int32_t dataAddr);  // model/model.h
inline void skelSegInit(int skelSheet);                                            // skelSegInit

constexpr uint32_t SHEET_LOAD_PENDING = 0xDEAD;
constexpr uint32_t SHEET_LOAD_COMPLETE = 0xDEAF;
constexpr uint32_t SHEET_LOAD_COMPLETE2 = 0xDEB0;
constexpr uint32_t SHEET_LOAD_ERROR = 0xFFFF;

struct SheetBackend {
    uint32_t stageDataDefaultAddr = 0;

    uint32_t scrIntrDefGameNewStartAddr = 0;
    uint32_t scrIntrDefGameLoadStartAddr = 0;
    uint32_t adpcmSeqOpeningAddr = 0;
    uint32_t adpcmSeqSavePointAddr = 0;
    uint32_t adpcmSeqMountLakeAmb13Addr = 0;

    uint32_t scrIntrDefTimeAttackMenuStartAddr = 0;

    uint32_t bossStatusDefaultAddr = 0;

    uint32_t horseTypeDefaultAddr = 0;

    // The resident address of one NICO root-segment export (0 if unresolved). The 27
    // <Class>DEFAULT modules are placed and their exports registered by the servicer prologue's
    // sheetFileLoadRootSegment (sheetFileLoadStream -> 0x402D8B28 -> sheetLoadObjAndLinkLoadedList).
    uint32_t rootSegmentExport(const char* name) {
        uint32_t resolved = 0;
        if (!kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(name), resolved))
            return 0;
        return resolved;
    }

    bool loadStageDataRootModule() {
        if (stageDataDefaultAddr != 0)
            return true;  // already loaded

        const uint32_t resolved = rootSegmentExport("SH_StageDataDEFAULT");
        if (!kernel::ps2mem::isEeResident(resolved))
            return false;  // must be in-window
        stageDataDefaultAddr = resolved;
        return true;
    }

    bool loadScriptIntrDefRootModule() {
        if (scrIntrDefGameNewStartAddr != 0)
            return true;  // already loaded
        uint32_t newStart = rootSegmentExport("ScrIntrDef_GAME_NEWSTART");
        if (newStart == 0)
            return false;
        uint32_t loadStart = 0;
        kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("ScrIntrDef_GAME_LOADSTART"), loadStart);
        // ScrIntrDef_TIMEATTACK_MENU_START is exported by THIS module too (sym#10,
        // sect4+0x58) — one more resolve off the exports this call already published.
        uint32_t timeAttackMenu = 0;
        kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("ScrIntrDef_TIMEATTACK_MENU_START"),
                                         timeAttackMenu);
        scrIntrDefGameNewStartAddr = newStart;
        scrIntrDefGameLoadStartAddr = loadStart;
        scrIntrDefTimeAttackMenuStartAddr = timeAttackMenu;
        return true;
    }

    // AdpcmSeq_opening is exported by the AdpcmSeq DEFAULT module, not the AdpcmFile one. Idempotent.
    bool loadAdpcmSeqRootModule() {
        if (adpcmSeqOpeningAddr != 0)
            return true;  // already loaded
        uint32_t opening = rootSegmentExport("AdpcmSeq_opening");
        if (opening == 0)
            return false;
        // The title gallery's BGM and the title BGM it restarts: exports of the same module.
        kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("AdpcmSeq_save_point"), adpcmSeqSavePointAddr);
        kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue("AdpcmSeq_Mount_lake_amb13"),
                                         adpcmSeqMountLakeAmb13Addr);
        adpcmSeqOpeningAddr = opening;
        return true;
    }

    bool loadBossStatusRootModule() {
        if (bossStatusDefaultAddr != 0)
            return true;  // already loaded
        uint32_t sh = rootSegmentExport("SH_BossStatusDEFAULT");
        if (sh == 0)
            return false;
        bossStatusDefaultAddr = sh;
        return true;
    }

    bool loadHorseTypeRootModule() {
        if (horseTypeDefaultAddr != 0)
            return true;  // already loaded
        uint32_t sh = rootSegmentExport("SH_HorseTypeDEFAULT");
        if (sh == 0)
            return false;
        horseTypeDefaultAddr = sh;
        return true;
    }

    // Read a NUL-terminated ASCII string from the 1:1 EE-RAM window.
    std::string readPs2CString(uint32_t addr) const {
        std::string s;
        for (uint32_t a = addr; a < addr + 256u && kernel::ps2mem::isEeResident(a); ++a) {
            uint8_t c = static_cast<uint8_t>(kernel::ps2mem::readRegion32(a & ~3u) >> ((a & 3u) * 8));
            if (c == 0)
                break;
            s.push_back(static_cast<char>(c));
        }
        return s;
    }

    int readActiveCutNumber(uint32_t orientNode) const {
        if (!kernel::ps2mem::isEeResident(orientNode))
            return -1;
        auto rd = [](uint32_t a) -> uint32_t { return kernel::ps2mem::readRegion32(a); };
        // Decode orientNode+8 packed-ref -> type-118 name-table entry.
        const uint32_t refAddr = orientNode + 8;
        const uint32_t v = rd(refAddr);
        const uint32_t back = v & ::kernel::ps2mem::kBackRefOffsetMask;
        if (back == 0)
            return -1;
        const uint32_t cont = rd(refAddr - back);
        const uint32_t undefMarker = static_cast<uint32_t>(::manager::DldSysUndefSymbol);
        if (cont == 0 || cont == undefMarker || !kernel::ps2mem::isEeResident(cont))
            return -1;
        const uint32_t tbl = rd(cont + 0x10);
        const uint32_t cls = rd(cont + 8);
        if (!kernel::ps2mem::isEeResident(tbl))
            return -1;
        uint32_t stride = (kernel::ps2mem::isEeResident(cls)) ? rd(cls + 0xc) : 0x10u;
        if (stride == 0 || stride > 0x40)
            stride = 0x10u;
        const uint32_t idx = (v >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        const uint32_t entry = tbl + idx * stride;
        if (!kernel::ps2mem::isEeResident(entry))
            return -1;
        const uint32_t pathPtr = rd(entry + 0);
        if (!kernel::ps2mem::isEeResident(pathPtr))
            return -1;
        std::string path = readPs2CString(pathPtr);
        if (path.empty())
            return -1;
        // Parse the trailing "_cutNN" cut number (e.g. "anim/camera_demo01_cut05.anb" -> 5).
        size_t p = path.rfind("_cut");
        if (p == std::string::npos)
            return -1;
        p += 4;
        int num = 0;
        bool sawDigit = false;
        while (p < path.size() && path[p] >= '0' && path[p] <= '9') {
            num = num * 10 + (path[p] - '0');
            ++p;
            sawDigit = true;
        }
        return sawDigit ? num : -1;
    }

    // The disc MANAGER.XFF / GAMECORE.XFF export pass, read only with AOM_REGISTRY_SHADOW=1 to check
    // the registry that serves isysSearchSymbol (name_registry::registerBootExports). Registers nothing.
    void shadowModuleExports(const std::string& discRoot) {
        const char* env = std::getenv("AOM_REGISTRY_SHADOW");
        if (env == nullptr || std::strcmp(env, "1") != 0)
            return;
        static kernel::name_registry::Module current;
        static const struct {
            const char* file;
            uint32_t base;
            kernel::name_registry::Module module;
        } kXffs[] = {{"/MANAGER.XFF", 0x40200000u, kernel::name_registry::Module::Manager},
                     {"/GAMECORE.XFF", 0x40100000u, kernel::name_registry::Module::Gamecore}};
        for (const auto& x : kXffs) {
            current = x.module;
            const std::string path = discRoot + x.file;
            const std::vector<uint8_t> xff = readFileRaw(path);
            const int n =
                kernel::xff2RegisterExports(xff.data(), xff.size(), x.base, [](const char* name, uint32_t addr) {
                    kernel::name_registry::shadowNote(current, name, addr);
                });
            SDL_Log("[name-registry] shadow read %s: %d exports", path.c_str(), n);
        }
        kernel::name_registry::shadowCompare();
    }

private:
    // Read a raw file from disk
    std::vector<uint8_t> readFileRaw(const std::string& path) {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file.is_open())
            return {};
        auto size = file.tellg();
        if (size <= 0)
            return {};
        std::vector<uint8_t> data(static_cast<size_t>(size));
        file.seekg(0);
        file.read(reinterpret_cast<char*>(data.data()), size);
        return data;
    }
};

// Global sheet backend instance
inline SheetBackend& getSheetBackend() {
    static SheetBackend instance;
    return instance;
}

}  // namespace manager

#include "../manager_cells_scalar.h"
#include "sheet_request_struct.h"
#include "../../kernel/platform/settings_backend.h"

namespace manager {

// Request records beyond sheetMgrInit's 320, for the ground Terrain Distance and Terrain Detail stream past the PS2's
// reach: a far jump lets go of every streamed piece at once, one map-unload request each, and terrain_far 4 asks for
// more than 320 at Gaius's arena.
inline constexpr int kSheetReqTerrainRecords = 704;

// Links the records onto the free list once either setting is above 0; they stay if it drops back.
// No sheetMgrSema: every user of the free list runs on the main thread's fibers and none yields while holding it,
// so none is mid-link here. A WaitSema from the debug menu (the host main context) would stall the frame loop if
// the semaphore were ever held, as it is for good after `req over`.
// Name invented: not in the binary
inline void sheetReqPoolForTerrain() {
    static bool linked = false;
    if (linked || (::kernel::platform::terrainFarCells() <= 0 && ::kernel::platform::terrainDetailShift() <= 0))
        return;
    linked = true;
    constexpr std::uint32_t kStride = sizeof(SheetRequest);
    const std::uint32_t base = static_cast<std::uint32_t>(
        ::kernel::ps2mem::createPartition(static_cast<std::size_t>(kSheetReqTerrainRecords) * kStride, 16));
    SheetRequest* const records = ::kernel::ps2mem::ps2ptr<SheetRequest>(base);
    std::memset(records, 0, static_cast<std::size_t>(kSheetReqTerrainRecords) * kStride);
    for (int i = 0; i + 1 < kSheetReqTerrainRecords; ++i)
        records[i].next = static_cast<std::int32_t>(base + static_cast<std::uint32_t>(i + 1) * kStride);
    const std::uint32_t last = base + static_cast<std::uint32_t>(kSheetReqTerrainRecords - 1) * kStride;
    if (sheetReqFreeTail() == 0)
        sheetReqFreeHead() = base;
    else
        ::kernel::ps2mem::ps2ptr<SheetRequest>(sheetReqFreeTail())->next = static_cast<std::int32_t>(base);
    sheetReqFreeTail() = last;
}

}  // namespace manager

#include "sheet_mgr_requests.h"

#include "../asset/sheet_fs.h"

#include "sheet_fs_init.h"
// === end transitional wrapper ===
