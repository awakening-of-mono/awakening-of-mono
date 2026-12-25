#pragma once
#include "slip_effect_work_struct.h"

#include "player_decls.h"
#include <cstddef>
#include "../../kernel/isys/xff_import_backend.h"
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion (0x40032FF0) / ::ZeroPoint
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {
// Exact port of player_updateSlipEffect (RETAIL GAMECORE 0x40191FF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401859E0 -- character class offsets; the four-argument retail initLayoutObj (name, rootPtn, 0, work)
// UPGRADED: mods -- player_updateSlipEffect is hookable
inline void player_updateSlipEffect(uint8_t* playerObj, uint8_t* slipWorkPtr) {
    AOM_MOD_HOOK(player_updateSlipEffect, playerObj, slipWorkPtr);
    using namespace vu0;

    uint32_t* const slipWork = reinterpret_cast<uint32_t*>(slipWorkPtr);
    bool endSlip = false;

    ::manager::CharacterClass* const s0chr = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(playerObj));

    if (s0chr->layout.hasGeometryPointer == 0) {
        endSlip = true;
    } else if (s0chr->slipApplied == 0) {
        endSlip = true;
    } else if (s0chr->controlMode !=
               ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_PLAYER_DEFAULT"))) {
        endSlip = true;
    } else {
        ::manager::GeometryPointer* const geoPtr = &s0chr->layout.geometryPointer;
        uint8_t* const collDB = ::manager::GetGeometryPointerCollisionDB(geoPtr);
        if (collDB == nullptr) {
            endSlip = true;
        } else {
            const int32_t attrAdr = ::manager::GetCollisionDBAttributeAdr(collDB);
            const uint64_t groundAttr = *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<uint32_t>(attrAdr));
            const float* const surfacePlane = ::manager::GetGeometryPointerSurfacePlane(geoPtr);

            static thread_local std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x70, 0x10);
            uint8_t* const sp = reinterpret_cast<uint8_t*>(s_frame);
            std::uint8_t* const slipQuat = sp + 0x10;
            float* const zAxis = reinterpret_cast<float*>(sp + 0x20);
            std::uint8_t* const geomPtr = sp + 0x30;
            uint8_t* const s5 = slipQuat;

            uint8_t* const layoutQuat =
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(s0chr->layout.quatPtr.addr));
            vec4f vf4 = load(layoutQuat);
            vec4f vf5 = vmul(vf4, vf4);
            vec4f vf6 = vmr32(vf4);
            vec4f vf7 = vmul(vf6, vf4);
            vf6 = vmr32(vf6);
            vec4f vf8 = vmul(vf6, vf4);

            vf6.z = VF00.z - vf5.x;
            vf6.z = vf6.z - vf5.y;
            vf6.y = vf7.y + vf7.w;
            vf6.x = vf8.x - vf8.y;
            vf6.w = VF00.w - VF00.w;
            vf5.w = VF00.w + VF00.w;
            vf6.x *= vf5.w;
            vf6.y *= vf5.w;
            vf6.z *= vf5.w;
            vf6.z += VF00.w;
            store(zAxis, vf6);

            bool s0flag = false;
            ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(s5), surfacePlane, zAxis);
            ::manager::GetGeometryPointerPosition(reinterpret_cast<float*>(sp), geoPtr);

            const uint32_t slipObj = slipWork[0];
            if (slipObj == 0) {
                s0flag = true;
            } else {
                ::manager::LayoutClass* const lcObj =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(slipObj)));
                uint8_t* const lc = reinterpret_cast<uint8_t*>(lcObj);
                uint8_t* const posPtr =
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(lcObj->posPtr.addr));
                store(posPtr, load(sp));
                uint8_t* const quatPtr =
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(lcObj->quatPtr.addr));
                store(quatPtr, load(s5));
                ::manager::UpdateLayoutClassSimpleGeometry(lc, 0.0f);

                if (reinterpret_cast<::gamecore::SlipEffectWork*>(slipWorkPtr)->groundAttr != groundAttr) {
                    ::kernel::isysRequestDeleteObj(static_cast<int32_t>(slipWork[0]));
                    s0flag = true;
                    slipWork[0] = 0;
                }
            }

            if (s0flag) {
                gPlayerSlipEffectWork[1] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sp) & 0xffffffffu);
                gPlayerSlipEffectWork[2] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(s5) & 0xffffffffu);
                // a0 = 0x40231CE8, the sect-8 name string "SLIPEFFNULL"; a1 = &rootPtn (reloc NAME).
                const int32_t created = ::manager::initLayoutObj(static_cast<int32_t>(cell::gamecore::strSlipEffNull),
                                                                 static_cast<int32_t>(::kernel::rootPtn),
                                                                 static_cast<int32_t>(0u), gPlayerSlipEffectWork);
                ::manager::SetGeometryPointerNodePosState(
                    reinterpret_cast<::manager::GeometryPointer*>(geomPtr), static_cast<std::int32_t>(created), 0,
                    const_cast<float*>(::IdentityQuaternion), const_cast<float*>(::ZeroPoint));
                ::manager::ExecEff(
                    static_cast<uint64_t>(::kernel::xff_import::rd32(
                        ::kernel::xff_import::resolveImport("ScriptRequestEffectDef_PLA_SLIP"))),
                    static_cast<int64_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(playerObj))),
                    static_cast<uint32_t>(reinterpret_cast<uintptr_t>(playerObj)), 0u,
                    static_cast<uint64_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(geomPtr) & 0xffffffffu)));
                slipWork[0] = static_cast<uint32_t>(created);
                reinterpret_cast<::gamecore::SlipEffectWork*>(slipWorkPtr)->groundAttr = groundAttr;
            }
        }
    }

    if (endSlip) {
        const uint32_t obj = slipWork[0];
        if (obj != 0) {
            ::kernel::isysRequestDeleteObj(static_cast<int32_t>(obj));
            slipWork[0] = 0;
        }
    }
}

}  // namespace gamecore
