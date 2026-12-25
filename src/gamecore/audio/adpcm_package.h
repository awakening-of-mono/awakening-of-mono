#pragma once

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "adpcm_orient_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "bgm_channel_struct.h"

extern "C" void aomcc_bgm_execSlotHook(std::uint32_t ps2CodeWord, std::int32_t slot);  // link_bridges.h

namespace manager {
inline void adpcmDeleteAdpcmSeq(int32_t index);  // audio/adpcm_channel_control.h
}

namespace gamecore {

// Exact port of initAdpcmPackage (PREVIEW GAMECORE 0x4012C1C8).
// UPGRADED: mods -- initAdpcmPackage is hookable
inline void initAdpcmPackage(uint8_t* packageSheet) {
    AOM_MOD_HOOK(initAdpcmPackage, packageSheet);
    // 4012c1c8 `lw a3,16(a0)` -- PS2 4-byte field; the 8-byte T** read absorbed
    // packageSheet+0x14 as the pointer's high word.
    uint8_t* pkg = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(reinterpret_cast<::kernel::SheetHeader*>(packageSheet)->dataAdrs));  // 4012c1c8
    const int32_t kind = *reinterpret_cast<int32_t*>(pkg);                                          // 4012c1d0
    const uint32_t slotVal = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pkg));

    if (kind == 1) {  // 4012c1d4
        uint32_t* single = &adpcmPackageSingle();
        if (*single == 0) {     // 4012c25c beql
            *single = slotVal;  // 4012c260 (delay)
        }
        // 4012c264 `break` when occupied; continuation is 4012c268, reached either way.
        reinterpret_cast<uint32_t&>(soundSignalMask()) = 0;  // 4012c270
        return;
    }

    uintptr_t base;
    int slots;
    if (kind == 0) {  // 4012c1e4
        base = cell::gamecore::adpcmPackageSlots0;
        slots = 4;           // 4012c214
    } else if (kind == 2) {  // 4012c1f8
        base = cell::gamecore::adpcmPackageSlots2;
        slots = 4;           // 4012c280
    } else if (kind == 3) {  // 4012c200
        base = cell::gamecore::adpcmPackageSlots3;
        slots = 5;  // 4012c2c4
    } else {
        return;  // 4012c1ec / 4012c208
    }

    uint32_t* arr = reinterpret_cast<uint32_t*>(base);
    for (int i = 0; i < slots; ++i) {
        if (arr[i] == 0) {     // 4012c228 / 90 / d4
            arr[i] = slotVal;  // 4012c2b8 sw a3,0(a1)
            return;
        }
    }
    // 4012c244 / 4012c2ac / 4012c2f4 `break` -- overflow; the stream continues to `jr ra`.
}

// Exact port of deleteAdpcmPackage (PREVIEW GAMECORE 0x4012C300).
// UPGRADED: mods -- deleteAdpcmPackage is hookable
inline void deleteAdpcmPackage(uint8_t* packageSheet) {
    AOM_MOD_HOOK(deleteAdpcmPackage, packageSheet);
    // 4012c300 `lw a3,16(a0)` -- same field/defect as initAdpcmPackage above.
    uint8_t* pkg = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(reinterpret_cast<::kernel::SheetHeader*>(packageSheet)->dataAdrs));  // 4012c300
    const int32_t kind = *reinterpret_cast<int32_t*>(pkg);                                          // 4012c308
    const uint32_t slotVal = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pkg));

    if (kind == 1) {  // 4012c30c
        uint32_t* single = &adpcmPackageSingle();
        if (*single == slotVal) {  // 4012c394
            *single = 0;           // 4012c3ec
        }
        // 4012c39c `break` when it does not match; continuation 4012c3a0 `jr ra`.
        return;
    }

    uintptr_t base;
    int slots;
    if (kind == 0) {  // 4012c31c
        base = cell::gamecore::adpcmPackageSlots0;
        slots = 4;           // 4012c34c
    } else if (kind == 2) {  // 4012c330
        base = cell::gamecore::adpcmPackageSlots2;
        slots = 4;           // 4012c3b0
    } else if (kind == 3) {  // 4012c338
        base = cell::gamecore::adpcmPackageSlots3;
        slots = 5;  // 4012c3fc
    } else {
        return;  // 4012c324 / 4012c340
    }

    uint32_t* arr = reinterpret_cast<uint32_t*>(base);
    for (int i = 0; i < slots; ++i) {
        if (arr[i] == slotVal) {  // 4012c360 / c0 / 40c
            arr[i] = 0;           // 4012c3f4 sw zero,0(a1)
            return;
        }
    }
    // 4012c37c / 4012c3dc / 4012c42c `break` -- not found; the stream continues to `jr ra`.
}

// Exact port of deleteAdpcmOrient (RETAIL GAMECORE 0x40130980)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4012C970 -- 0x50-byte records; each playing record's ADPCM
// UPGRADED: mods -- deleteAdpcmOrient is hookable
// sequence is flagged for deletion before its channel stops
inline void deleteAdpcmOrient(uint8_t* orientSheet) {
    AOM_MOD_HOOK(deleteAdpcmOrient, orientSheet);
    using ::kernel::ps2mem::ps2ptr;
    int32_t count = static_cast<int32_t>(reinterpret_cast<::kernel::SheetHeader*>(orientSheet)->count);
    if (count <= 0)
        return;
    uint32_t rec = reinterpret_cast<::kernel::SheetHeader*>(orientSheet)->dataAdrs;
    for (; count != 0; --count, rec += sizeof(AdpcmOrient)) {
        if (ps2ptr<AdpcmOrient>(rec)->channel == 0)
            continue;
        ::manager::adpcmDeleteAdpcmSeq(*ps2ptr<int32_t>(ps2ptr<BgmChannel>(ps2ptr<AdpcmOrient>(rec)->channel)->slot));
        const uint32_t chan = ps2ptr<AdpcmOrient>(rec)->channel;
        if (static_cast<uint32_t>(ps2ptr<BgmChannel>(chan)->state - ::gamecore::kBgmChannelStop) >= 2u) {
            ps2ptr<AdpcmOrient>(ps2ptr<BgmChannel>(chan)->attr)->retryFlags &= ~3u;
            ps2ptr<BgmChannel>(chan)->state = ::gamecore::kBgmChannelStop;
            ps2ptr<AdpcmOrient>(ps2ptr<BgmChannel>(chan)->attr)->channel = 0;
        }
        const uint32_t hook = ps2ptr<BgmChannel>(chan)->callback;
        if (hook != 0)
            aomcc_bgm_execSlotHook(hook, static_cast<int32_t>(chan));
    }
}

extern void scrInit(void*);                                     // GAMECORE 0x401874E8
extern int32_t sePlayStageEnv(int32_t seId, int32_t envParam);  // MANAGER

// Stage 3 (st03) environment sound list symbols from MANAGER

}  // namespace gamecore
