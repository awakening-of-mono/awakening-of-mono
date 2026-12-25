#pragma once
#include "demo_common_decls.h"
#include "demo_camera_orient_work_struct.h"

namespace gamecore {

// Exact port of PlayDemoCameraOrient (RETAIL GAMECORE 0x401113A0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40110808 -- f12 is the playback speed (work+0x44); the task stack is 0x1800
// UPGRADED: mods -- PlayDemoCameraOrient is hookable
inline void* PlayDemoCameraOrient(float speed, void* cameraObj, int32_t motoriRec, int32_t quatSrcPtr,
                                  void* subThreadCtx, int32_t demoWork) {
    AOM_MOD_HOOK(PlayDemoCameraOrient, speed, cameraObj, motoriRec, quatSrcPtr, subThreadCtx, demoWork);
    const int child = _gcCreateChildScriptObj(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::aom_cameraOrientTask), nullptr,
        static_cast<uint32_t>(::kernel::rootPtn), 0x1800u, 0x50, 1, cell::gamecore::strStCamorientcontroller, subThreadCtx);
    uint8_t* const childP = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(child));

    void* work = kernel::iosMallocAlign(*reinterpret_cast<const ::kernel::Partition*>(childP), 0x50, 0x10);
    ::gamecore::DemoCameraOrientWork* const w = static_cast<::gamecore::DemoCameraOrientWork*>(work);
    const int32_t workWord = static_cast<int32_t>(reinterpret_cast<uintptr_t>(work));

    w->scriptObj = child;
    const int32_t* q = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(quatSrcPtr));
    w->cameraObj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(cameraObj));
    w->quat[0] = q[0];
    w->quat[1] = q[1];
    w->quat[2] = q[2];
    w->quat[3] = q[3];
    w->motoriRec = motoriRec;
    ::kernel::isysInitGroup(workWord);

    ::manager::SetScriptObjDeleteCallBackFunc(
        childP, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::cleanupDisplayList),
        static_cast<uint32_t>(workWord));
    ::manager::setScriptObjArgument(childP, workWord);

    w->demoWork = static_cast<uint32_t>(demoWork);
    w->speed = speed;
    w->cutCount = -1;
    w->lwsSlot = -1;
    w->forwardPending = 0;
    w->finished = 0;
    w->clock = 0.0f;
    return work;
}

// Exact port of FinishDemoCameraOrient (RETAIL GAMECORE 0x401114A8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40110900 -- the group walk deletes no member
// UPGRADED: mods -- FinishDemoCameraOrient is hookable
inline void FinishDemoCameraOrient(void* obj) {
    AOM_MOD_HOOK(FinishDemoCameraOrient, obj);
    // The host isysGroupForFirst/Next return the member object (the binary's `lw s0,0(v0)`).
    int32_t lastItem = 0;
    for (int32_t item = ::kernel::isysGroupForFirst(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(obj)));
         item != 0; item = ::kernel::isysGroupForNext(item))
        lastItem = item;
    if (lastItem != 0)
        ::kernel::isysGroupForExit(lastItem);
    ::kernel::isysRequestDeleteObj(static_cast<const ::gamecore::DemoCameraOrientWork*>(obj)->scriptObj);
}

// Exact port of SkipCutDemoCameraOrient (PREVIEW GAMECORE 0x401109B0)
// UPGRADED: mods -- SkipCutDemoCameraOrient is hookable
inline void SkipCutDemoCameraOrient(char* demoWork) {
    AOM_MOD_HOOK(SkipCutDemoCameraOrient, demoWork);
    reinterpret_cast<::gamecore::DemoCameraOrientWork*>(demoWork)->forwardPending = 1;
}

// Exact port of CheckDemoCameraOrientFinished (PREVIEW GAMECORE 0x401109C0): `jr ra` + `lw v0,56(a0)` in the delay
// UPGRADED: mods -- CheckDemoCameraOrientFinished is hookable
inline int32_t CheckDemoCameraOrientFinished(const char* demoWork) {
    AOM_MOD_HOOK(CheckDemoCameraOrientFinished, demoWork);
    return reinterpret_cast<const ::gamecore::DemoCameraOrientWork*>(demoWork)->finished;
}
}  // namespace gamecore
