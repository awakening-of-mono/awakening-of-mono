#pragma once

#include "../scr_functions_decls.h"
#include <cstdint>
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../scr_condition/exec_condition.h"
#include "../../../manager/geometry/layout_class_struct.h"

namespace gamecore {
// Exact port of SCRSetLWSGeometry (PREVIEW GAMECORE 0x4013CEB8):
// UPGRADED: mods -- SCRSetLWSGeometry is hookable
inline uint32_t SCRSetLWSGeometry(uint64_t obj, std::int32_t parentObj, uint64_t* pos, uint64_t* quat) {
    AOM_MOD_HOOK(SCRSetLWSGeometry, obj, parentObj, pos, quat);
    if (parentObj != 0) {
        ::manager::ForceParentLayoutObj(static_cast<int32_t>(obj), reinterpret_cast<void*>(static_cast<uintptr_t>(
                                                                       static_cast<uint32_t>(parentObj))));
    }

    // 4013cee4: a0 at this jal is `daddu a0,s0,zero` (delay slot), s0 = the incoming a0 =
    // obj, saved unmodified at the prologue (dump_xff_reloc.py confirms the reloc-named
    // callee).
    ::manager::LayoutClass* const layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* layoutBytes = reinterpret_cast<uint8_t*>(layout);

    uint64_t xy = *pos;
    uint32_t z = *reinterpret_cast<uint32_t*>(pos + 1);
    uint32_t w = *reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(pos) + 0xc);
    uint32_t* dst = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(layout->posPtr.addr));
    dst[0] = static_cast<int>(xy);
    dst[1] = static_cast<int>(xy >> 32);
    dst[2] = z;
    dst[3] = w;

    xy = *quat;
    z = *reinterpret_cast<uint32_t*>(quat + 1);
    w = *reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(quat) + 0xc);
    dst = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(layout->quatPtr.addr));
    dst[0] = static_cast<int>(xy);
    dst[1] = static_cast<int>(xy >> 32);
    dst[2] = z;
    dst[3] = w;

    if (layout->hasGeometryPointer != 0) {
        xy = *quat;
        z = *reinterpret_cast<uint32_t*>(quat + 1);
        w = *reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(quat) + 0xc);
        reinterpret_cast<int&>(layout->parentLocalQuat[0]) = static_cast<int>(xy);
        reinterpret_cast<int&>(layout->parentLocalQuat[1]) = static_cast<int>(xy >> 32);
        reinterpret_cast<uint32_t&>(layout->parentLocalQuat[2]) = z;
        reinterpret_cast<uint32_t&>(layout->parentLocalQuat[3]) = w;

        xy = *pos;
        z = *reinterpret_cast<uint32_t*>(pos + 1);
        w = *reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(pos) + 0xc);
        reinterpret_cast<int&>(layout->parentLocalPos[0]) = static_cast<int>(xy);
        reinterpret_cast<int&>(layout->parentLocalPos[1]) = static_cast<int>(xy >> 32);
        reinterpret_cast<uint32_t&>(layout->parentLocalPos[2]) = z;
        reinterpret_cast<uint32_t&>(layout->parentLocalPos[3]) = w;

        ::manager::UpdateLayoutClassParentSimpleGeometry(layout);
    }

    ::manager::UpdateLayoutClassSimpleGeometry(layoutBytes, 0.0f);
    return 1;
}

}  // namespace gamecore
