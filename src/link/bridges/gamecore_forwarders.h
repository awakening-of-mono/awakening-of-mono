#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace manager {
inline void ResetCharacterClassMotionShiftInfo(float dt, uint8_t* cc,
                                               int32_t np);  // character/character_class_motion_request.h
}

#include "../../gamecore/camera/end_stream_lws_movie_playing_game_camera.h"

namespace gamecore {

void isysAddGroupWithLinkParam(uint64_t obj, uint32_t groupId, int p3, int p4) {
    ::kernel::isysAddGroupWithLinkParam(static_cast<int32_t>(static_cast<uint32_t>(obj)), static_cast<int32_t>(groupId),
                                        p3, p4);
}

void SetCharacterObjDemoMotionMode(uint32_t scaleBits, uint64_t obj, uint32_t demoMotionEntry, uint32_t quatPtr) {
    float scale;
    std::memcpy(&scale, &scaleBits, sizeof(float));
    ::manager::SetCharacterObjDemoMotionMode(scale, static_cast<int32_t>(static_cast<uint32_t>(obj)),
                                             static_cast<int32_t>(demoMotionEntry), static_cast<int32_t>(quatPtr));
}

// gamecore's (dt bits, cc, np) word spelling of ResetCharacterClassMotionShiftInfo.
void ResetCharacterClassMotionShiftInfo(uint32_t dtBits, uint8_t* cc, uint32_t np) {
    float dt;
    std::memcpy(&dt, &dtBits, sizeof(float));
    ::manager::ResetCharacterClassMotionShiftInfo(
        dt, ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<std::uintptr_t>(cc)), static_cast<int32_t>(np));
}

void ForceAcceptMotionControlChange(uint8_t* ccRaw, uint32_t newCtrl) {
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(ccRaw));
    ::manager::forceAcceptMotionControlChange(cc, static_cast<int32_t>(newCtrl));
}

// gamecore::sheetMgrLoadSegmentIndex(int,int,int*) -> the faithful enqueuer in
// manager/asset/sheet_backend.h: a0 is the SH_StageDataDEFAULT import, a2 the caller's low-4GB status slot.
extern uint32_t* g_stageDataBase;  // link_globals.cpp (= &SH_StageDataDEFAULT)
void sheetMgrLoadSegmentIndex(int /*p1*/, int idx, int* status) {
    ::manager::sheetMgrLoadSegmentIndex(static_cast<int32_t>(reinterpret_cast<uintptr_t>(g_stageDataBase)),
                                        static_cast<int32_t>(idx),
                                        static_cast<int32_t>(reinterpret_cast<uintptr_t>(status)));
}

// gamecore::sheetMgrUnloadSegmentIndex(int,int,int*) -> the faithful enqueuer, forwarded as the
// load form directly above.
void sheetMgrUnloadSegmentIndex(int /*p1*/, int idx, int* status) {
    ::manager::sheetMgrUnloadSegmentIndex(static_cast<int32_t>(reinterpret_cast<uintptr_t>(g_stageDataBase)),
                                          static_cast<int32_t>(idx),
                                          static_cast<int32_t>(reinterpret_cast<uintptr_t>(status)));
}

// gamecore::iosCreatePartition(parent, size) -> kernel::iosCreatePartition(parent, size): a0 is
// the parent partition, a1 the size (the callers pass rootPtn, then the size).
void* iosCreatePartition(int parent, int size) {
    return reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(
        static_cast<::kernel::Partition>(parent), static_cast<size_t>(static_cast<uint32_t>(size))))));
}

void SetScriptLayoutObjLetterProcMode(uint64_t obj, int mode) {
    ::manager::SetScriptLayoutObjLetterProcMode(static_cast<int32_t>(static_cast<uint32_t>(obj)), mode);
}

}  // namespace gamecore

extern "C" void aom_ly_constructor_motion_ik_base(std::uintptr_t obj) {
    // 0x4023A4B0 = sw zero,0(a0).
    ::manager::constructor_motion_ik_base(reinterpret_cast<::manager::MotionIkBase*>(static_cast<std::uintptr_t>(obj)));
}

extern "C" void aom_ly_constructor_double_spring_interp_cntrl3D(float threshold, float param2, std::uintptr_t ctrlRaw) {
    ::manager::DoubleSpringInterpCntrl3D* const ctrl = reinterpret_cast<::manager::DoubleSpringInterpCntrl3D*>(ctrlRaw);
    // Canonical body: (float,float,DoubleSpringInterpCntrl3D&); ctrl = obj+0x10.
    ::manager::constructor_double_spring_interp_cntrl3D(threshold, param2, *ctrl);
}
