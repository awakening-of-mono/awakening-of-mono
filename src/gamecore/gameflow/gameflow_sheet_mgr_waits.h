#pragma once
#include <cstdint>

namespace gamecore {
// Exact port of gameflowSheetMgrAllReqWait (PREVIEW GAMECORE 0x401157F0)
// UPGRADED: mods -- gameflowSheetMgrAllReqWait is hookable
// sp+0 is kept by the sheet servicer as a 32-bit word, so it lives in the ps2mem arena.
inline void gameflowSheetMgrAllReqWait() {
    AOM_MOD_HOOK(gameflowSheetMgrAllReqWait);
    static const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(0x10, 0x10);
    const std::int32_t& status = *reinterpret_cast<const std::int32_t*>(s_status);

    ::gamecore::scrRun();
    ::manager::sheetMgrAllReqWait(static_cast<std::int32_t>(s_status));

    while (static_cast<uint32_t>(status - 0xdeaf) > 1) {
        ::gamecore::scrRun();
    }
}

// Exact port of gameflowSheetMgrSplFsStart (PREVIEW GAMECORE 0x40115860):
// UPGRADED: mods -- gameflowSheetMgrSplFsStart is hookable
inline void gameflowSheetMgrSplFsStart(uint64_t param) {
    AOM_MOD_HOOK(gameflowSheetMgrSplFsStart, param);
    static const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(0x10, 0x10);
    const std::int32_t& status = *reinterpret_cast<const std::int32_t*>(s_status);

    ::gamecore::scrRun();
    ::manager::sheetMgrSpecialFsStart(static_cast<std::uint32_t>(param), 1, static_cast<std::int32_t>(s_status));

    while (static_cast<uint32_t>(status - 0xdeaf) > 1) {
        ::gamecore::scrRun();
    }
}

// Exact port of gameflowSheetMgrSplFsEnd (PREVIEW GAMECORE 0x401158D8):
// UPGRADED: mods -- gameflowSheetMgrSplFsEnd is hookable
inline void gameflowSheetMgrSplFsEnd(uint64_t param) {
    AOM_MOD_HOOK(gameflowSheetMgrSplFsEnd, param);
    static const std::uintptr_t s_status = ::kernel::ps2mem::createPartition(0x10, 0x10);
    const std::int32_t& status = *reinterpret_cast<const std::int32_t*>(s_status);

    ::gamecore::scrRun();
    ::manager::sheetMgrSpecialFsEnd(static_cast<std::uint32_t>(param), static_cast<std::int32_t>(s_status));

    while (static_cast<uint32_t>(status - 0xdeaf) > 1) {
        ::gamecore::scrRun();
    }
}

}  // namespace gamecore
