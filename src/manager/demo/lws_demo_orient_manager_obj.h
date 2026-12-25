#pragma once

#include <cstdint>
#include <cstring>
#include "lws_demo_orient_manager_obj_struct.h"
#include "demo_orient_info_struct.h"

namespace manager {

// Forward declarations for symbols used in this TU.
// These are defined in sibling headers.
// Forward-declared here to avoid cyclic includes.

// GetLayoutObjWorkSize
int32_t GetLayoutObjWorkSize(int32_t params);

// GetCalcNumObjWorkSize (defined in asset/sheet_id_to_name.h)
int32_t GetCalcNumObjWorkSize(int32_t numBones, int32_t motionCount, int32_t ikCount, int32_t collParam,
                              int32_t wideMotion);

// GetDemoOrientNext (defined in demo/demo_motion_orient.h)
uint8_t* GetDemoOrientNext(uint8_t* iter);

void InitLwsDemoOrient(int group, int node, int field90, int demoObj,
                       int playMode);  // demo/init_lws_demo_orient.cpp

void flushScriptObj(uint8_t* param);

inline int GetScriptObjWorkSize(void* obj);  // 0x40280158, nico/exec_script.h

// Exact port of FlushLwsDemoOrientManagerObj (PREVIEW MANAGER 0x40277058)
// UPGRADED: mods -- FlushLwsDemoOrientManagerObj is hookable
inline void FlushLwsDemoOrientManagerObj(uint8_t* param) {
    AOM_MOD_HOOK(FlushLwsDemoOrientManagerObj, param);
    flushScriptObj(param);  // 400c7064  j 0x4027ffe0 -- tail call, a0 forwarded
}

// Exact port of lwsDemoOrientMgrDestructor (PREVIEW MANAGER 0x40277100)
// Name invented: not in the binary
// UPGRADED: mods -- lwsDemoOrientMgrDestructor is hookable
// the destructor CreateLwsDemoOrientManagerObj hands _isysCreateObj; isysDeleteObjManager runs it.
inline void lwsDemoOrientMgrDestructor(int32_t obj) {
    AOM_MOD_HOOK(lwsDemoOrientMgrDestructor, obj);
    flushScriptObj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 400c710c
    ::kernel::isysFlushISYSLetterObj(obj);                                          // 400c7120 (tail)
}

inline void flushScriptObjImmediate(uint8_t* scriptObj);  // nico/exec_script.h 0x40280090

// Exact port of lwsDemoOrientMgrImmediateDelete (PREVIEW MANAGER 0x40277070)
// Name invented: not in the binary
// The immediate-delete function CreateLwsDemoOrientManagerObj installs; isysRequestDeleteObj runs it.
// obj+0xB8 is the LWS object group InitLwsDemoOrientManagerObj builds.  Host ForFirst/ForNext
// return the object, where the binary returns the node and loads node+0 (400c70ac `lw s1,0(s0)`).
inline void lwsDemoOrientMgrImmediateDelete(int32_t obj) {
    LwsDemoOrientManagerObj* const self = ::kernel::ps2mem::ps2ptr<LwsDemoOrientManagerObj>(static_cast<uint32_t>(obj));
    const int32_t group =
        static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self->groupB8)));  // 400c7080
    flushScriptObjImmediate(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));       // 400c708c
    int32_t last = 0;                                                                             // 400c7090
    for (int32_t child = ::kernel::isysGroupForFirst(group); child != 0;                          // 400c7098
         child = ::kernel::isysGroupForNext(child)) {                                             // 400c70bc
        last = child;
        ::kernel::isysRequestDeleteObj(child);  // 400c70b0
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);    // 400c70d8
    ::kernel::isysDeleteGroupAllObj(group);  // 400c70f4 (tail)
}

// Exact port of ExecLwsDemoOrientManagerObj (RETAIL MANAGER 0x4027F138)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40276D88 -- passes the play mode (5 before a -2 entry, else 4)
// UPGRADED: mods -- ExecLwsDemoOrientManagerObj is hookable
// f12 is parked in f21 (400c6da4) only to reach InitLwsDemoOrient (400c6ed4), which never reads it.
inline void ExecLwsDemoOrientManagerObj(float deltaTime, int objPtr) {
    AOM_MOD_HOOK(ExecLwsDemoOrientManagerObj, deltaTime, objPtr);
    LwsDemoOrientManagerObj* const self =
        ::kernel::ps2mem::ps2ptr<LwsDemoOrientManagerObj>(static_cast<uint32_t>(objPtr));
    bool flushGroup = false;
    float currentTime = self->elapsedTime + deltaTime;
    int motionPtr = static_cast<int>(self->currentEntry);
    self->elapsedTime = currentTime;

    int motionDataPtr = 0;

    if (self->cutFinishFlag == 0) {
        // Normal progression: check if time exceeded motion duration
        // 400c6e30: no null test on s1 before `lwc1 f1,4(s1)`.
        const float dur = ::kernel::ps2mem::ps2ptr<DemoMotionOrient>(static_cast<uint32_t>(motionPtr))->duration;
        if (0.0f < dur && dur < currentTime) {
            // Time exceeded, get next motion
            motionDataPtr =
                static_cast<int>(reinterpret_cast<uintptr_t>(GetDemoOrientNext(::kernel::ps2mem::ps2ptr<uint8_t>(
                    static_cast<uint32_t>(objPtr) + offsetof(LwsDemoOrientManagerObj, origin)))));
            flushGroup = true;
        }
    } else {
        // Cut finish flag set, find next valid motion (skip -2.0 entries)
        self->cutFinishFlag = 0;
        if (motionPtr != 0) {
            float duration =
                ::kernel::ps2mem::ps2ptr<DemoMotionOrient>(static_cast<std::uint32_t>(motionPtr))->duration;
            uint8_t* nextMotion;
            while ((duration != -2.0f) &&
                   ((nextMotion = GetDemoOrientNext(::kernel::ps2mem::ps2ptr<uint8_t>(
                         static_cast<uint32_t>(objPtr) + offsetof(LwsDemoOrientManagerObj, origin)))) != nullptr)) {
                duration = reinterpret_cast<DemoMotionOrient*>(nextMotion)->duration;
            }
        }
        motionDataPtr =
            static_cast<int>(reinterpret_cast<uintptr_t>(GetDemoOrientNext(::kernel::ps2mem::ps2ptr<uint8_t>(
                static_cast<uint32_t>(objPtr) + offsetof(LwsDemoOrientManagerObj, origin)))));
        flushGroup = true;
    }

    int listHead = static_cast<int>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self->groupB8)));

    if (flushGroup) {
        int itemPtr = 0;
        int groupIter = ::kernel::isysGroupForFirst(listHead);
        if (groupIter != 0) {
            itemPtr = groupIter;
            while (true) {
                ::kernel::isysRequestDeleteObj(itemPtr);
                groupIter = ::kernel::isysGroupForNext(groupIter);
                if (groupIter == 0)
                    break;
                itemPtr = groupIter;
            }
        }

        if (itemPtr != 0) {
            ::kernel::isysGroupForExit(itemPtr);
        }

        ::kernel::isysDeleteGroupAllObj(listHead);

        if (motionDataPtr != 0) {
            const float entryTime =
                ::kernel::ps2mem::ps2ptr<DemoMotionOrient>(static_cast<uint32_t>(motionDataPtr))->duration;
            InitLwsDemoOrient(listHead, motionDataPtr,
                              objPtr + static_cast<int>(offsetof(LwsDemoOrientManagerObj, origin)), objPtr,
                              entryTime < -2.0f ? 5 : 4);
            self->elapsedTime = 0.0f;  // Reset time
        }
    }
}

// Exact port of SetLwoDemoOrientManagerObjCutFinishFlag (PREVIEW MANAGER 0x40277050):
// UPGRADED: mods -- SetLwoDemoOrientManagerObjCutFinishFlag is hookable
inline void SetLwoDemoOrientManagerObjCutFinishFlag(int objPtr, int flag) {
    AOM_MOD_HOOK(SetLwoDemoOrientManagerObjCutFinishFlag, objPtr, flag);
    ::kernel::ps2mem::ps2ptr<LwsDemoOrientManagerObj>(static_cast<uint32_t>(objPtr))->cutFinishFlag = flag;
}

// Exact port of GetLwsDemoOrientManagerObjWorkSize (PREVIEW MANAGER 0x40277128):
// UPGRADED: mods -- GetLwsDemoOrientManagerObjWorkSize is hookable
inline int GetLwsDemoOrientManagerObjWorkSize(uint32_t scriptData) {
    AOM_MOD_HOOK(GetLwsDemoOrientManagerObjWorkSize, scriptData);
    return GetScriptObjWorkSize(::kernel::ps2mem::ps2ptr<std::uint8_t>(scriptData));
}

}  // namespace manager
