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

// Exact port of nico_horseBodyExpression (RETAIL GAMECORE 0x40156850)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40150A00 -- character class offsets
// UPGRADED: mods -- nico_horseBodyExpression is hookable
inline void nico_horseBodyExpression(int32_t obj) {
    AOM_MOD_HOOK(nico_horseBodyExpression, obj);
    using ::kernel::xff_import::importedRecordField;

    ::manager::CharacterClass* const cls =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const int32_t expr = cls->expressionDataPoints;
    const int32_t chain = cls->skeleton;
    const int32_t data = cls->fkNodeQuaternions;
    float* const baseQuat = &cls->rootQuaternion[0];

    const float fr = getexpressiondatapoint(
        expr, static_cast<int>((importedRecordField("MotRootHeightAdjustNodeDef_HORSE_FRONT_RIGHT",
                                                    offsetof(::manager::MotRootHeightAdjustNodeDef, outputFocus)) >>
                                18) &
                               0xFFFu));
    const float fl = getexpressiondatapoint(
        expr, static_cast<int>((importedRecordField("MotRootHeightAdjustNodeDef_HORSE_FRONT_LEFT",
                                                    offsetof(::manager::MotRootHeightAdjustNodeDef, outputFocus)) >>
                                18) &
                               0xFFFu));
    const float rr = getexpressiondatapoint(
        expr, static_cast<int>((importedRecordField("MotRootHeightAdjustNodeDef_HORSE_REAR_RIGHT",
                                                    offsetof(::manager::MotRootHeightAdjustNodeDef, outputFocus)) >>
                                18) &
                               0xFFFu));
    const float rl = getexpressiondatapoint(
        expr, static_cast<int>((importedRecordField("MotRootHeightAdjustNodeDef_HORSE_REAR_LEFT",
                                                    offsetof(::manager::MotRootHeightAdjustNodeDef, outputFocus)) >>
                                18) &
                               0xFFFu));

    // Each select is the binary's own c.ole.s + bc1t, operand order included: only KOSI's
    // (0x40150C08) tests FR <= FL, so on a tie it keeps FR where the others keep FL.
    const float minFront = (fl <= fr) ? fl : fr;
    const float minFrontKosi = (fr <= fl) ? fr : fl;
    const float maxFront = (fr <= fl) ? fl : fr;
    const float minRear = (rr <= rl) ? rr : rl;
    const float maxRear = (rl <= rr) ? rr : rl;
    const float sumFront = fr + fl;
    const float sumRear = rr + rl;

    _setRootXYZHPB(((fr + rr) - (fl + rl)) / 10.0f, ((minFront * 4.0f + rr) + rl) / 6.0f,
                   (minFront - minRear) * 0.25f + (maxFront * 0.5f - maxRear) / 12.0f, ((fl + rr) - (fr + rl)) * 10.0f,
                   (sumFront - sumRear) * 11.0f, 0.0f,
                   reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(chain))),
                   reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(data))), baseQuat,
                   &cls->layout.rootPos[0], &cls->layout.scale[0]);

    const float flMinusFr = fl - fr;
    const float frMinusFl = fr - fl;
    const float rrMinusRl = rr - rl;

    // 0x40150C6C..C8C: fptodp / dpmul(0.5) / dptofp -- the one double-precision product.
    _setNodeHPBIllegal(0.0f, (minRear * -40.0f + minFrontKosi * 40.0f),
                       static_cast<float>(static_cast<double>((rl - rr) * 20.0f - flMinusFr * 5.0f) * 0.5),
                       static_cast<int>(importedRecordField("SkelFocusDef_HORSEBone_KOSI",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal((rr * -5.0f), 0.0f, 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_HORSEBone_B_HIP_A_L",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal(0.0f, (((rr * 30.0f - rl * 40.0f) + fr * 15.0f) + minFront * 30.0f), 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_HORSEBone_B_HIP_B_L",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal((rl * 5.0f), 0.0f, 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_HORSEBone_B_HIP_A_R",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal(0.0f, (((rl * 30.0f - rr * 40.0f) + fl * 15.0f) + minFront * 30.0f), 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_HORSEBone_B_HIP_B_R",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal((frMinusFl * -2.0f), ((sumFront - sumRear) * 10.0f), (frMinusFl * 10.0f - rrMinusRl * 5.0f),
                       static_cast<int>(importedRecordField("SkelFocusDef_HORSEBone_MUNE",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal((frMinusFl * 5.0f), ((fl - fr * 0.5f) * 20.0f + minRear * 10.0f), 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_HORSEBone_F_KATA_L",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal(0.0f, (((fr - fl * 3.0f) * 10.0f + rr * 10.0f) + rl * 7.0f), 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_HORSEBone_F_JOWAN_L",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal((frMinusFl * 5.0f), ((fr - fl * 0.5f) * 20.0f + minRear * 10.0f), 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_HORSEBone_F_KATA_R",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal(0.0f, (((fl - fr * 3.0f) * 10.0f + rl * 10.0f) + rr * 7.0f), 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_HORSEBone_F_JOWAN_R",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal((rrMinusRl * 20.0f), ((sumRear - sumFront) * 20.0f), 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_HORSEBone_KUBI_A",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal((flMinusFr * 20.0f), (rrMinusRl * 5.0f), 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_HORSEBone_KUBI_B",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
}

}  // namespace gamecore
