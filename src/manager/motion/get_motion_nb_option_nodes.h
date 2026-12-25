#pragma once

#include "anim_obj_def_struct.h"

namespace manager {

inline unsigned int getBlendLastMotion(const unsigned int*);
// Exact port of GetMotionNbOptionNodes (PREVIEW MANAGER 0x40234AA8)
// UPGRADED: mods -- GetMotionNbOptionNodes is hookable
unsigned int GetMotionNbOptionNodes(unsigned int* motionRef) {
    AOM_MOD_HOOK(GetMotionNbOptionNodes, motionRef);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);
    while (true) {
        const std::uint32_t ref = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(motionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base == undef)
            base = 0;
        // 0x40084AF4 lw v1,8(a2): a2 = 0 for a null or undefined base, no guard.
        if (ps2ptr<::kernel::SheetHeader>(base)->type.addr == ::kernel::xff_import::resolveImport("_AnimObjDef")) {
            std::uint32_t objDefAddr = 0;
            if (base != 0)
                objDefAddr = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                             tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            AnimObjDef* const objDef = ps2ptr<AnimObjDef>(objDefAddr);
            if (objDef->moduleObj == 0)  // 0x40084B60
                ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                                  static_cast<std::uint32_t>(cell::manager::errMotionAddressNull)),
                                              objDef->name);
            return static_cast<std::uint32_t>(
                ps2ptr<::manager::AnimObjResource>(ps2ptr<::manager::AnimObjModule>(objDef->moduleObj)->resource)
                    ->optionNodeCount);
        }
        if (ps2ptr<::kernel::SheetHeader>(base)->type.addr != ::kernel::xff_import::resolveImport("_BlendMotionDef"))
            return 0xffffffffu;  // 0x40084BC8
        motionRef = reinterpret_cast<unsigned int*>(
            static_cast<std::uintptr_t>(getBlendLastMotion(motionRef)));  // jal 0x40233CF0
    }
}

}  // namespace manager
