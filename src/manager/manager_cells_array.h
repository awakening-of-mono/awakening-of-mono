#pragma once

#include <cstdint>
#include "../kernel/memory/ps2_memory.h"
#include "particle/ain_particle_segment_struct.h"
#include "particle/ain_particle_texture_struct.h"
#include "tex/tex_psm_info_struct.h"
#include "render/fog_cell_params_struct.h"
#include "ui/param_menu_state_struct.h"

namespace kernel {
struct Mat4;
}

inline ::kernel::Mat4* glLightColorMatrix() {
    return ::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(cell::manager::glLightColorMatrix));
}

inline ::kernel::Mat4* glLightVectorMatrix() {
    return ::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(cell::manager::glLightVectorMatrix));
}

inline ::kernel::Mat4* motionRootMatrix() {
    return ::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(cell::manager::motionRootMatrix));
}

inline ::manager::TexPsmInfo* texPsmInfoTable() {
    return ::kernel::ps2mem::ps2ptr<::manager::TexPsmInfo>(cell::manager::texPsmInfoTable);
}

inline ::manager::AinParticleTexture* g_ainParticleTextureStore() {
    return ::kernel::ps2mem::ps2ptr<::manager::AinParticleTexture>(cell::manager::g_ainParticleTextureStore);
}

inline std::uint32_t* lineObjectTypeTable() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::lineObjectTypeTable);
}

inline std::uint32_t* glClipPlaneBitTable() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::glClipPlaneBitTable);
}

inline float* glClipPlaneSignTable() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::glClipPlaneSignTable);
}

inline std::int32_t* glPrimVertexCount() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::glPrimVertexCount);
}

inline float* windowPrintfModeScaleTable() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::windowPrintfModeScaleTable);
}

inline float* lightAmb() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::lightAmb);
}

inline float* lightCol0() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::lightCol0);
}

inline float* lightCol1() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::lightCol1);
}

inline float* lightCol2() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::lightCol2);
}

inline float* lightSrcCol0() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::lightSrcCol0);
}

inline float* lightSrcCol1() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::lightSrcCol1);
}

inline float* lightSrcCol2() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::lightSrcCol2);
}

inline float* cameraBlurSavedLookAt() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::cameraBlurSavedLookAt);
}

inline float* globalXformMatrix() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::globalXformMatrix);
}

inline float* avgNormalProbeAxisX() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::avgNormalProbeAxisX);
}

inline float* fittingYqAxisOffsetX() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::fittingYqAxisOffsetX);
}

inline float* iyPlaneScratch() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::iyPlaneScratch);
}

inline float* offsetGlobalPosScratch() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::offsetGlobalPosScratch);
}

inline float* xzFitStabScratch() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::xzFitStabScratch);
}

inline float* pendulumSwing() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::pendulumSwing);
}

inline float* ellipsoidClipLocalPos() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::ellipsoidClipLocalPos);
}

inline float* charaOptionNodeDefaultVec() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::charaOptionNodeDefaultVec);
}

inline float* glCurrentColor() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::glCurrentColor);
}

inline float* animeTableExecPos() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::animeTableExecPos);
}

inline float* animeTableExecQuat() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::animeTableExecQuat);
}

inline float* animeTableExecScale() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::animeTableExecScale);
}

inline std::uint32_t* memInfoPartitionNames() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::memInfoPartitionNames);
}

inline std::uint32_t* memInfoPartitionShortNames() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::memInfoPartitionShortNames);
}

inline std::uint32_t* lineObjectCreateTable() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::manager::lineObjectCreateTable);
}

inline std::int32_t* glPrimTypeToGsPrim() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::glPrimTypeToGsPrim);
}

inline float* windowSemiTransScaleTable() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::manager::windowSemiTransScaleTable);
}

inline std::int32_t* sheetReqQueues() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::sheetReqQueues);
}

inline ::manager::FogCellParams* fogCurrentParams() {
    return ::kernel::ps2mem::ps2ptr<::manager::FogCellParams>(cell::manager::fogCurrentParams);
}

inline ::manager::ParamMenuState* paramMenuState() {
    return ::kernel::ps2mem::ps2ptr<::manager::ParamMenuState>(cell::manager::paramMenuState);
}

inline ::manager::FogCellParams* fogTargetParams() {
    return ::kernel::ps2mem::ps2ptr<::manager::FogCellParams>(cell::manager::fogTargetParams);
}

inline ::manager::AinParticleSegment* g_ainParticleSegment() {
    return ::kernel::ps2mem::ps2ptr<::manager::AinParticleSegment>(cell::manager::g_ainParticleSegment);
}
