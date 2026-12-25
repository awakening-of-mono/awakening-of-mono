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

// Exact port of nico_kirinBodyExpression (RETAIL GAMECORE 0x4015F8A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40158D58 -- the shoulder and thigh nodes get a third angle; character class offsets
// UPGRADED: mods -- nico_kirinBodyExpression is hookable
inline void nico_kirinBodyExpression(int32_t obj) {
    AOM_MOD_HOOK(nico_kirinBodyExpression, obj);
    using ::kernel::xff_import::importedRecordField;

    ::manager::CharacterClass* const cls =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // a0 forwarded
    const int32_t expr = cls->expressionDataPoints;
    const int32_t chain = cls->skeleton;
    const int32_t data = cls->fkNodeQuaternions;
    float* const baseQuat = &cls->rootQuaternion[0];

    // The double at 0x4022FB88 is 0x3FA9999999999999, one ULP below the nearest double to 0.05.
    // Each product goes through the EE soft-float runtime (fptodp / dpmul / dptofp).
    const double kScale = 0x1.9999999999999p-5;

    const float fr = getexpressiondatapoint(
        expr, static_cast<int>((importedRecordField("MotRootHeightAdjustNodeDef_KIRIN_FRONT_RIGHT",
                                                    offsetof(::manager::MotRootHeightAdjustNodeDef, outputFocus)) >>
                                18) &
                               0xFFFu));
    const float fl = getexpressiondatapoint(
        expr, static_cast<int>((importedRecordField("MotRootHeightAdjustNodeDef_KIRIN_FRONT_LEFT",
                                                    offsetof(::manager::MotRootHeightAdjustNodeDef, outputFocus)) >>
                                18) &
                               0xFFFu));
    const float rr = getexpressiondatapoint(
        expr, static_cast<int>((importedRecordField("MotRootHeightAdjustNodeDef_KIRIN_REAR_RIGHT",
                                                    offsetof(::manager::MotRootHeightAdjustNodeDef, outputFocus)) >>
                                18) &
                               0xFFFu));
    const float rl = getexpressiondatapoint(
        expr, static_cast<int>((importedRecordField("MotRootHeightAdjustNodeDef_KIRIN_REAR_LEFT",
                                                    offsetof(::manager::MotRootHeightAdjustNodeDef, outputFocus)) >>
                                18) &
                               0xFFFu));

    const float flMinusFr = fl - fr;
    const float sumRear = rl + rr;
    const float rrMinusRl = rr - rl;
    const float pitch = ((fl + fr) - rl) - rr;

    const float y = static_cast<float>(static_cast<double>((((sumRear + sumRear) - fl) - fr)) * kScale);
    const float x = static_cast<float>(static_cast<double>((((fr + rr * 5.0f) - fl) - rl * 5.0f)) * kScale);
    const float z = static_cast<float>(static_cast<double>(pitch) * kScale);
    _setRootXYZHPB(x, y, z, flMinusFr + rrMinusRl * 3.0f, pitch, -(((fl + rl) - fr) - rr),
                   reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(chain))),
                   reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(data))), baseQuat,
                   &cls->layout.rootPos[0], &cls->layout.scale[0]);

    // Each min is the binary's c.ole.s + bc1t, operand order included.
    const float minFront = (fl <= fr) ? fl : fr;
    const float minRear = (rl <= rr) ? rl : rr;
    const float frMinusFl = fr - fl;
    const float rlMinusRr = rl - rr;

    _setNodeHPBIllegal(0.0f, (minFront * -2.0f), flMinusFr,
                       static_cast<int>(importedRecordField("SkelFocusDef_BOSS_GENERALBone_HARA",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal((flMinusFr + flMinusFr), (minFront * -2.0f + sumRear), -(frMinusFl * 4.0f),
                       static_cast<int>(importedRecordField("SkelFocusDef_BOSS_GENERALBone_MUNE",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal((frMinusFl * 5.0f + (rlMinusRr + rlMinusRr)), (minFront + minFront), 0.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_BOSS_GENERALBone_KUBI",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal(0.0f, 0.0f, -(flMinusFr * 3.0f),
                       static_cast<int>(importedRecordField("SkelFocusDef_BOSS_GENERALBone_KUBI_B",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal(fl, (fl * -8.0f + fr * -3.0f), fl * 20.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_BOSS_GENERALBone_KATA_L",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal(-fr, (-(fr * 8.0f) - fl * 3.0f), fr * -20.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_BOSS_GENERALBone_KATA_R",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal(0.0f, (minRear * -4.0f), -(rlMinusRr * 5.0f),
                       static_cast<int>(importedRecordField("SkelFocusDef_BOSS_GENERALBone_KOSI",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal((rl * 5.0f), (rl * -10.0f), rl * -10.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_BOSS_GENERALBone_MATA_L",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal((rr * -5.0f), (rr * -10.0f), rr * 10.0f,
                       static_cast<int>(importedRecordField("SkelFocusDef_BOSS_GENERALBone_MATA_R",
                                                            offsetof(::manager::SkelFocusDef, focusNode))),
                       chain, data, baseQuat);
    _setNodeHPBIllegal(
        (rrMinusRl * 3.0f), minRear, 0.0f,
        static_cast<int>(importedRecordField("SkelFocusDef_BOSS_TAIL_A", offsetof(::manager::SkelFocusDef, focusNode))),
        chain, data, baseQuat);
}

}  // namespace gamecore
