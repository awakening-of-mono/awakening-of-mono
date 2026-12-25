#pragma once

#include <cstring>

namespace gamecore {
extern std::uint32_t g_scrIntrDefGameLoadStart;           // link_globals.cpp
inline void* getOptionDataAdrsAndSize(int32_t* outSize);  // gameflow/gameflow_menu_scripts.h

// Exact port of opflowCompareOptionData (RETAIL GAMECORE 0x4011DCE0)
// UPGRADED: mods -- opflowCompareOptionData is hookable
// The title load's option check: nonzero while 0x4022CCC4 is set or the live option data differs from
// st_opflow's copy at 0x40238A5C.
inline int32_t opflowCompareOptionData() {
    AOM_MOD_HOOK(opflowCompareOptionData);
    int32_t size = 0;
    void* const options = getOptionDataAdrsAndSize(&size);
    if (opflowMcBootLoadedOptionData() != 0)
        return 1;
    return std::memcmp(::kernel::ps2mem::ps2ptr<void>(sceneOptBackup()), options,
                       static_cast<std::size_t>(static_cast<std::uint32_t>(size)));
}
}  // namespace gamecore

// Exact port of titleLoadFileDone (RETAIL GAMECORE 0x401CA3D8)
// Name invented: not in the binary
// title_loadfile's SPRITE_LOAD end callback: a loaded game raises GAME_LOADSTART, a cancel clears the title's
// load-busy cell.
inline void titleLoadFileDone(intptr_t loaded) {
    using ::kernel::ps2mem::ps2ptr;
    if (loaded == 0) {
        titleLoadBusy() = 0;
        return;
    }
    titleLoadFileDoneFlag() = 1;
    titleMenuOpen() = 0;
    ::manager::scriptIntrSignal(::gamecore::g_scrIntrDefGameLoadStart);
}

