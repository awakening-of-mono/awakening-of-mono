#pragma once

#include "../nico/nico_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion / ::ZeroPoint -- the two KERNEL

namespace gamecore {
// Exact port of nico_CreatePlayerGetItemObject (RETAIL GAMECORE 0x4017A158)
// UPGRADED: mods -- nico_CreatePlayerGetItemObject is hookable
inline int32_t nico_CreatePlayerGetItemObject(uint32_t playerObj, uint32_t objRef) {
    AOM_MOD_HOOK(nico_CreatePlayerGetItemObject, playerObj, objRef);
    extern int32_t loadObj_linkimpl(uint32_t objRefPtr, uint32_t* charDefPtr, uint32_t pool, uint32_t linkGroup,
                                    uint32_t geo, uint32_t mode);

    static thread_local std::uintptr_t s_getItemGeoScr = ::kernel::ps2mem::createPartition(0x40, 0x10);

    // 4017a170..4017a188: SetGeometryPointerNodePosState(geoBlock, playerObj, 0x10000,
    //                                                    IdentityQuaternion, ZeroPoint)
    ::manager::SetGeometryPointerNodePosState(
        reinterpret_cast<::manager::GeometryPointer*>(s_getItemGeoScr), static_cast<std::int32_t>(playerObj),
        0x00010000, const_cast<float*>(::IdentityQuaternion), const_cast<float*>(::ZeroPoint));

    // The loadObj descriptor at sp+0x40, indexed in PS2 32-bit words (index = byte offset / 4),
    // exactly as loadStageObjectVisible builds its own (gamecore/stage/stage_layout_load.h).
    // params[15] (+0x3C) is deliberately NOT assigned -- see the banner.
    uint32_t params[16];
    params[0] = 0;                                                     // 4017a1b4  +0x00
    params[1] = 0;                                                     // 4017a1b8  +0x04
    params[2] = 0;                                                     // 4017a1bc  +0x08
    params[3] = 0;                                                     // 4017a1c0  +0x0c
    params[4] = 0;                                                     // 4017a1c8  +0x10
    params[5] = 0;                                                     // 4017a1cc  +0x14
    params[6] = 0;                                                     // 4017a1d0  +0x18
    params[7] = 1;                                                     // 4017a1d4  +0x1c
    params[8] = static_cast<uint32_t>(s_getItemGeoScr & 0xffffffffu);  // 4017a1c4  +0x20 = sp
    params[9] = 0;                                                     // 4017a1d8  +0x24
    params[10] = 0;                                                    // 4017a1dc  +0x28
    params[11] = 1;                                                    // 4017a1b0  +0x2c
    params[12] = 0;                                                    // 4017a1e0  +0x30
    params[13] = 0;                                                    // 4017a1e4  +0x34
    params[14] = 0;                                                    // 4017a1ec  +0x38 (delay)

    return loadObj_linkimpl(objRef, params,
                            ::kernel::rootPtn,  // a2 = rootPtn
                            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
                                &gcGlobal()->rootScriptGroup)),  // a3 = gcGlobalVar + 0x280 (retail)
                            0u,                                  // t0 = 0   (4017a1a8 daddu t0,zero,zero)
                            4u);                                 // t1 = 4   (4017a1ac addiu t1,zero,4)
}

}  // namespace gamecore
