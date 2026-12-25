#pragma once

#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"
#include "../animation/expression_data_point.h"
#include "../animation/root_xyzhpb.h"
#include "../animation/node_hpb.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/root_dynamics/root_fit_node_param_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"

namespace gamecore {

// Exact port of nico_leoBodyExpression (RETAIL GAMECORE 0x401407C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013B3F0 -- character class offsets
// UPGRADED: mods -- nico_leoBodyExpression is hookable
inline void nico_leoBodyExpression(int32_t obj) {
    AOM_MOD_HOOK(nico_leoBodyExpression, obj);
    using ::kernel::xff_import::importedRecordField;

    ::manager::CharacterClass* const cls =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // a0 forwarded
    const int32_t expr = cls->expressionDataPoints;
    const int32_t chain = cls->skeleton;
    const int32_t data = cls->fkNodeQuaternions;
    float* const baseQuat = &cls->rootQuaternion[0];

    const float fr = getexpressiondatapoint(
        expr, static_cast<int>((importedRecordField("MotRootHeightAdjustNodeDef_LEO_FRONT_RIGHT",
                                                    offsetof(::manager::MotRootHeightAdjustNodeDef, outputFocus)) >>
                                18) &
                               0xFFFu));
    const float fl = getexpressiondatapoint(
        expr, static_cast<int>((importedRecordField("MotRootHeightAdjustNodeDef_LEO_FRONT_LEFT",
                                                    offsetof(::manager::MotRootHeightAdjustNodeDef, outputFocus)) >>
                                18) &
                               0xFFFu));
    const float sumFront = fr + fl;
    const float rr = getexpressiondatapoint(
        expr, static_cast<int>((importedRecordField("MotRootHeightAdjustNodeDef_LEO_REAR_RIGHT",
                                                    offsetof(::manager::MotRootHeightAdjustNodeDef, outputFocus)) >>
                                18) &
                               0xFFFu));
    const float rl = getexpressiondatapoint(
        expr, static_cast<int>((importedRecordField("MotRootHeightAdjustNodeDef_LEO_REAR_LEFT",
                                                    offsetof(::manager::MotRootHeightAdjustNodeDef, outputFocus)) >>
                                18) &
                               0xFFFu));

    const float lateral = ((fl + rl) - fr) - rr;
    const float pitch = (sumFront - rr) - rl;
    _setRootXYZHPB(lateral * -0x1.999998p-4f,                 // 0xBDCCCCCC
                   (((fl + rl) + fr) + rr) * 0x1.999998p-3f,  // 0x3E4CCCCC
                   pitch * 0x1.999998p-2f,                    // 0x3ECCCCCC
                   0.0f, pitch * 12.0f, lateral * -3.0f,
                   reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(chain))),
                   reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(data))), baseQuat,
                   &cls->layout.rootPos[0], &cls->layout.scale[0]);

    const float hip = sumFront * 12.0f;
    _setNodeHPBIllegal(0.0f, hip, 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_LEOBone_B_HIP_B_L",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal(0.0f, hip, 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_LEOBone_B_HIP_B_R",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    const float jowan = sumFront * 5.0f;
    _setNodeHPBIllegal(0.0f, jowan, 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_LEOBone_F_JOWAN_L",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal(0.0f, jowan, 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_LEOBone_F_JOWAN_R",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
}

}  // namespace gamecore
