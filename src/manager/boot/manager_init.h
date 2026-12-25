#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "../asset/sheet_backend.h"
#include "../audio/se_request.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace manager {

// MANAGER cells initmanager and its callees write; the binary names none of them.
inline constexpr std::uint32_t fastGetMallocPartition = cell::manager::fastGetMallocPartition;  // .data sect 6 +0x568
inline constexpr std::uint32_t binarySizeTable = cell::manager::binarySizeTable;  // .bss +0x25D0, 12 words
inline constexpr std::uint32_t damageLetterTypeA = cell::manager::damageLetterTypeA;
inline constexpr std::uint32_t damageLetterTypeB = cell::manager::damageLetterTypeB;
inline constexpr std::uint32_t damageLetterTypeRecA =
    cell::manager::damageLetterTypeRecA;  // LetterType record, 24 bytes
inline constexpr std::uint32_t damageLetterTypeRecB = cell::manager::damageLetterTypeRecB;

constexpr int ROOT_PARTITION_ID =
    ::kernel::rootPtn;  // &rootPtn -- unused

// Exact port of dsysFileInit (PREVIEW MANAGER 0x402D3008)
// UPGRADED: mods -- dsysFileInit is hookable
inline void dsysFileInit() {
    AOM_MOD_HOOK(dsysFileInit);
    int32_t& freeList = reinterpret_cast<int32_t&>(dsysFreeList());
    int32_t& activeList = reinterpret_cast<int32_t&>(dsysOpenList());
    activeList = 0;                                    // sw zero @0x40123018
    freeList = 0;                                      // sw zero @0x40123020
    const int32_t pool = cell::manager::dsysFileList;  // sect6+0x9E60
    int32_t prev = 0;                                  // a2
    for (int32_t i = 0; i < 8; ++i) {                  // a1
        *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(pool + i * 0x10 + 0xc)) = prev;
        prev = pool + i * 0x10;  // delay @0x40123050
    }
    freeList = prev;  // jr-ra delay @0x40123058
}

constexpr int NICO_DISPATCHER_COUNT = 3;
constexpr int NICO_DISPATCHER_STRIDE = 0x40;
constexpr int NICO_DISPATCHER_BASE = 0x9298;

inline void nicosysdRebootRequest();  // defined in nico/nicosysd_device_comm.h

// Exact port of nicosysdInit (PREVIEW MANAGER 0x402D3C10)
// UPGRADED: mods -- nicosysdInit is hookable
inline void nicosysdInit() {
    AOM_MOD_HOOK(nicosysdInit);
    if (nicosysdEnable() == 0) {
        return;
    }
    const char* const fmt =
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::nicosysdFifoPathFmt));
    const char* const prefix =
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::nicosysdFifoPrefix));
    ::kernel::iosSPrintf(
        ::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(cell::manager::nicosysdFifoBootPath)), fmt, prefix,
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::nicosysdFifoSuffixBoot)));
    ::kernel::iosSPrintf(
        ::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(cell::manager::nicosysdFifoServerPath)), fmt, prefix,
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::nicosysdFifoSuffixServer)));
    ::kernel::iosSPrintf(
        ::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(cell::manager::nicosysdFifoClientPath)), fmt, prefix,
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::nicosysdFifoSuffixClient)));
    nicosysdRebootRequest();
    nicosysdBooted() = 1;  // boot gate
    nicosysdSema() = ::kernel::iosCreateSema(1, 1);
}

constexpr int SHEET_ENTRY_COUNT = 320;  // 0x140
constexpr int SHEET_ENTRY_LINK = 0x2C;  // link word within each entry (NOT +0)
constexpr int SHEET_ENTRY_SIZE = 0x30;  // 48 bytes per entry
constexpr int SHEET_ENTRY_BASE = 0xa418;

// Exact port of InitDamageLetter (RETAIL MANAGER 0x402EDEE8)
// UPGRADED: mods -- InitDamageLetter is hookable
inline void InitDamageLetter() {
    AOM_MOD_HOOK(InitDamageLetter);
    *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(damageLetterTypeA)) =
        static_cast<int32_t>(::kernel::entry_new_letter_type(
            reinterpret_cast<::kernel::LetterType*>(static_cast<uintptr_t>(damageLetterTypeRecA))));
    *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(damageLetterTypeB)) =
        static_cast<int32_t>(::kernel::entry_new_letter_type(
            reinterpret_cast<::kernel::LetterType*>(static_cast<uintptr_t>(damageLetterTypeRecB))));
}

// Exact port of InitBinarySize (RETAIL MANAGER 0x40286F28)
// UPGRADED: mods -- InitBinarySize is hookable
inline void InitBinarySize() {
    AOM_MOD_HOOK(InitBinarySize);
    int32_t* sizeCell = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(binarySizeTable + 0x2c));
    int32_t remaining = 0xb;
    do {
        remaining -= 1;
        *sizeCell = 0;
        sizeCell -= 1;  // delay slot
    } while (remaining >= 0);
}

inline void init_camera_context_manager();  // asset/sheet_fs/sheet_fs_load_root_segment.h

inline void init_particle_manager();  // 0x402B3D60  particle/particle.h

// --- Wind manager (from init_wind_manager) ---
// Wind system: effect data at 0x26f0 (0x140 bytes), extra at 0x2830 (200 bytes)
// 50 emitter slots (at 0x7648..0x7714), each initialized to point to base 0x7648

// Exact port of init_wind_manager (PREVIEW MANAGER 0x402BFAA8)
// UPGRADED: mods -- init_wind_manager is hookable
inline void init_wind_manager() {
    AOM_MOD_HOOK(init_wind_manager);
    std::memset(reinterpret_cast<void*>(&windEmitterPool()), 0, 0x140);  // 402BFABC
    std::memset(reinterpret_cast<void*>(&::windEffectArray()), 0, 200);  // 402BFAD0

    int32_t* slot =
        ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::g_asWindEffectDataName + 196));
    int32_t i = 49;  // 402BFAEC
    do {
        --i;                                                           // 402BFAF0 (loop top)
        *slot = static_cast<int32_t>(cell::manager::strUnregistered);  // 402BFAF4
        --slot;                                                        // 402BFB08 (delay slot, always)
    } while (i >= 0);  // 402BFB04 bgez
}

inline void dsysInit();  // audio/se_bd_file.h

// Exact port of initmanager (RETAIL MANAGER 0x40207A68)
inline void initmanager() {
    dsysInit();
    InitBinarySize();
    sheetMgrInit();
    initSoundManager();
    adpcmMgrInit();
    *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(fastGetMallocPartition)) =
        ::kernel::iosCreatePartition(static_cast<::kernel::Partition>(::kernel::rootPtn),
                                     0x19999);  // stored in the next jal's delay slot, 0x40207ab4
    init_camera_context_manager();
    init_wind_manager();
    init_particle_manager();
    InitDamageLetter();
}

}  // namespace manager

#include "../game_util.h"
#include "../audio/se_bd_file.h"
// === end transitional wrapper ===
