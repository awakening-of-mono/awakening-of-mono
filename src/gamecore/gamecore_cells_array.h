#pragma once

#include <cstdint>
#include "audio/bgm_channel_struct.h"
#include "audio/bgm_slot_struct.h"
#include "effects/glow_slot_struct.h"
#include "player/gauge_highlight_rec_struct.h"
#include "save/checkpoint_save_image_struct.h"
#include "debug/debug_motion_turn_text_struct.h"
#include "../manager/nico/script_intr_context_struct.h"
#include "ui/title_gallery_record_struct.h"
#include "../kernel/memory/ps2_memory.h"

inline std::uint32_t* optionSetterTable() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::optionSetterTable);
}

inline std::uint32_t* optionWorkCellTable() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::optionWorkCellTable);
}

inline std::uint32_t* optionButtonKeyCodes() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::optionButtonKeyCodes);
}

inline std::uint32_t* optionButtonNameTable() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::optionButtonNameTable);
}

inline std::uint32_t* optionButtonCellPtrs() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::optionButtonCellPtrs);
}

inline std::uint32_t* optionButtonAssign() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::optionButtonAssign);
}

inline std::int32_t* optionFlags() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::optionFlags);
}

inline std::uint32_t* vifUnpackBitsTableB() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::vifUnpackBitsTableB);
}

inline float* timeAttackBestTimes() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::timeAttackBestTimes);
}

inline float* fxPosCellDefault() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::fxPosCellDefault);
}

inline float* debugCamEyeScratch() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::debugCamEyeScratch);
}

inline float* debugCamTargetScratch() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::debugCamTargetScratch);
}

inline float* weaponMarkerPos() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::weaponMarkerPos);
}

inline float* weaponMarkerDir() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::weaponMarkerDir);
}

inline float* beardScratch() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::beardScratch);
}

inline float* gazeToolPos() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::gazeToolPos);
}

inline float* rayTriangleGcVec() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::rayTriangleGcVec);
}

inline float* hellDangerProbe() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::hellDangerProbe);
}

inline float* bridleTerminalPoint() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::bridleTerminalPoint);
}

inline float* commonDataOrigin() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::commonDataOrigin);
}

inline float* commonDataOriginW() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::commonDataOriginW);
}

inline float* nicoIkLegTargetPos() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::nicoIkLegTargetPos);
}

inline float* nicoIkLegPos() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::nicoIkLegPos);
}

inline float* nicoIkLegDir() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::nicoIkLegDir);
}

inline float* nicoIkLegMirror() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::nicoIkLegMirror);
}

inline float* nicoIkLegLowerQuat() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::nicoIkLegLowerQuat);
}

inline float* nicoIkLegParentRot() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::nicoIkLegParentRot);
}

inline float* dbgPursueTargetVelocity() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::dbgPursueTargetVelocity);
}

inline float* dbgPursueFollowPoint() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::dbgPursueFollowPoint);
}

inline float* dbgPursueSmoothedTarget() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::dbgPursueSmoothedTarget);
}

inline float* dbgPursueLastTargetPos() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::dbgPursueLastTargetPos);
}

inline float* dbgPursueLastEyePos() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::dbgPursueLastEyePos);
}

inline float* dbgPursueEye() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::dbgPursueEye);
}

inline std::uint8_t* fruitsFlags() {
    return ::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::gamecore::fruitsFlags);
}

inline std::uint8_t* tailsFlags() {
    return ::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::gamecore::tailsFlags);
}

inline std::uint8_t* gexsFlags() {
    return ::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::gamecore::gexsFlags);
}

inline std::uint8_t* gameFlags() {
    return ::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::gamecore::gameFlags);
}

inline std::uint8_t* omakeGetFlags() {
    return ::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::gamecore::omakeGetFlags);
}

inline std::uint8_t* omakeSelectFlags() {
    return ::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::gamecore::omakeSelectFlags);
}

inline std::int32_t* gameWork() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::gameWork);
}

inline std::int32_t* seamlessMapLayerTable() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::seamlessMapLayerTable);
}

inline std::int32_t* seamlessMapDirectionTable() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::gamecore::seamlessMapDirectionTable);
}

inline float* colCont2RayBase() {
    return ::kernel::ps2mem::ps2ptr<float>(cell::gamecore::colCont2RayBase);
}

inline std::uint32_t* collisionDispModeNameTable() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::collisionDispModeNameTable);
}

inline std::uint32_t* g_strReplayPauseLayerDef() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::gamecore::g_strReplayPauseLayerDef);
}

inline std::uint64_t* envBgmAttributeKeys() {
    return ::kernel::ps2mem::ps2ptr<std::uint64_t>(cell::gamecore::envBgmAttributeKeys);
}

namespace gamecore {
struct FadeParam;
}

inline ::gamecore::FadeParam* screenFadeParam() {
    return reinterpret_cast<::gamecore::FadeParam*>(static_cast<std::uintptr_t>(cell::gamecore::screenFadeParam));
}

inline ::gamecore::FadeParam* demoBarFadeParam() {
    return reinterpret_cast<::gamecore::FadeParam*>(static_cast<std::uintptr_t>(cell::gamecore::demoBarFadeParam));
}

inline ::gamecore::BgmSlot* bgmSlots() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::BgmSlot>(cell::gamecore::bgmSlots);
}

inline ::gamecore::BgmChannel* bgmChannels() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::BgmChannel>(cell::gamecore::bgmChannels);
}

inline ::gamecore::GlowSlot* glowSlots() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::GlowSlot>(cell::gamecore::glowSlots);
}

inline ::manager::ScriptIntrContext* timeAttackScrIntrContexts() {
    return ::kernel::ps2mem::ps2ptr<::manager::ScriptIntrContext>(cell::gamecore::timeAttackScrIntrContexts);
}

inline ::gamecore::DebugMotionTurnText* debugMotionTurnTextWork() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::DebugMotionTurnText>(cell::gamecore::debugMotionTurnTextWork);
}

inline ::gamecore::GaugeHighlightRec* gaugeHighlightWork() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::GaugeHighlightRec>(cell::gamecore::gaugeHighlightWork);
}

inline ::gamecore::CheckpointSaveImage* checkpointSaveImage() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::CheckpointSaveImage>(cell::gamecore::checkpointSaveImage);
}

inline ::gamecore::TitleGalleryRecord* titleGalleryRecords() {
    return ::kernel::ps2mem::ps2ptr<::gamecore::TitleGalleryRecord>(cell::gamecore::titleGalleryRecords);
}
