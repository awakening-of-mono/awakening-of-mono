#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion / ::ZeroPoint — the two KERNEL
#include "layout_class_struct.h"
// .data constants the ForceUnparentLayoutObj relocs NAME.

// charrootdyn_slideExceptionJudgeCB: global-scope extern "C" decl (must NOT be namespaced —
// a namespaced extern-C decl aliases ::charrootdyn_slideExceptionJudgeCB and makes &it ambiguous).
extern "C" std::int64_t charrootdyn_slideExceptionJudgeCB(std::int32_t* entry, std::int32_t param);

namespace manager {

void SetGeometryPointerGlobalState(::manager::GeometryPointer* geoPtr, const std::uint32_t* quat,
                                   const std::uint32_t* pos);
std::int32_t DeleteTwoWayLink(std::int32_t ptr);

namespace {
inline std::uint8_t* epedge_arena(std::int32_t a) {
    return reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a)));
}
}  // anonymous namespace

// Exact port of ForceUnparentLayoutObj (PREVIEW MANAGER 0x4026F6D0)
// UPGRADED: mods -- ForceUnparentLayoutObj is hookable
void ForceUnparentLayoutObj(std::int32_t obj) {
    AOM_MOD_HOOK(ForceUnparentLayoutObj, obj);
    using namespace vu0;
    ::manager::LayoutClass* layoutClass =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (!layoutClass)
        return;

    if (layoutClass->hasGeometryPointer != 0) {
        // Copy 16 bytes from *(layoutClass+0x13c) to layoutClass+0x60; 0x400bf704 is a 4-byte `lw`.
        std::uint8_t* src = ::kernel::ps2mem::ps2ptr<std::uint8_t>(layoutClass->quatPtr.addr);
        vec4f q = load(src);
        store(layoutClass->parentLocalQuat, q);

        SetGeometryPointerGlobalState(&layoutClass->geometryPointer,
                                      reinterpret_cast<const std::uint32_t*>(::IdentityQuaternion),
                                      reinterpret_cast<const std::uint32_t*>(::ZeroPoint));
        DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(layoutClass->parentLink)));

        layoutClass->hasGeometryPointer = 0;
    }
}

}  // namespace manager
