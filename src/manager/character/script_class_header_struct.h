#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"

namespace manager {

// initScriptObj (0x40287DC8) fills it for every script kind.
struct ScriptClassHeader {
    std::uint32_t subThread;  // flushScriptObj deletes the sub-thread when it is set  // guess
    std::uint8_t pad04[0x1C];
    std::int32_t priority;  // guess
    std::int32_t argument;  // guess
    std::uint8_t
        threadState;  // execScriptGroupThreads: 0 starts the sub-thread (then 1), 1 wakes it, other discards its letters // guess
    std::uint8_t keepAfterThreadEnd;  // guess
    std::uint8_t pad2A[0x2];
    std::int32_t parentObj;           // guess
    std::uint32_t childGroup;         // the group header children are added to  // guess
    std::uint32_t allocatedMem;       // guess
    std::uint32_t intrSignal;         // guess
    std::int32_t intrSignalParam;     // guess
    std::uint32_t editWorkDef;        // guess
    std::uint32_t moveCtrlParamRef;   // guess
    std::uint32_t scriptDataRef;      // guess
    std::uint32_t finishCallback;     // SetScriptObjFinishCallBackFunc  // guess
    std::uint32_t finishCallbackArg;  // guess
    std::uint32_t deleteCallback;     // guess
    std::int32_t deleteCallbackArg;   // guess
    std::uint32_t deleteCallback2;    // guess
    std::int32_t deleteCallback2Arg;  // guess
    std::uint8_t pad64[0xC];
};
static_assert(offsetof(ScriptClassHeader, subThread) == 0x0);
static_assert(offsetof(ScriptClassHeader, pad04) == 0x4);
static_assert(offsetof(ScriptClassHeader, priority) == 0x20);
static_assert(offsetof(ScriptClassHeader, argument) == 0x24);
static_assert(offsetof(ScriptClassHeader, threadState) == 0x28);
static_assert(offsetof(ScriptClassHeader, keepAfterThreadEnd) == 0x29);
static_assert(offsetof(ScriptClassHeader, pad2A) == 0x2A);
static_assert(offsetof(ScriptClassHeader, parentObj) == 0x2C);
static_assert(offsetof(ScriptClassHeader, childGroup) == 0x30);
static_assert(offsetof(ScriptClassHeader, allocatedMem) == 0x34);
static_assert(offsetof(ScriptClassHeader, intrSignal) == 0x38);
static_assert(offsetof(ScriptClassHeader, intrSignalParam) == 0x3C);
static_assert(offsetof(ScriptClassHeader, editWorkDef) == 0x40);
static_assert(offsetof(ScriptClassHeader, moveCtrlParamRef) == 0x44);
static_assert(offsetof(ScriptClassHeader, scriptDataRef) == 0x48);
static_assert(offsetof(ScriptClassHeader, finishCallback) == 0x4C);
static_assert(offsetof(ScriptClassHeader, finishCallbackArg) == 0x50);
static_assert(offsetof(ScriptClassHeader, deleteCallback) == 0x54);
static_assert(offsetof(ScriptClassHeader, deleteCallbackArg) == 0x58);
static_assert(offsetof(ScriptClassHeader, deleteCallback2) == 0x5C);
static_assert(offsetof(ScriptClassHeader, deleteCallback2Arg) == 0x60);
static_assert(offsetof(ScriptClassHeader, pad64) == 0x64);
static_assert(sizeof(ScriptClassHeader) == 0x70);

// Kind kScriptObj: createScriptObj makes 0x90 bytes plus its work; GetScriptClass returns +0x20.
struct ScriptObj {
    ::kernel::IsysObj header;
    std::uint32_t letterPost;
    ScriptClassHeader script20;
};
static_assert(offsetof(ScriptObj, header) == 0x0);
static_assert(offsetof(ScriptObj, letterPost) == 0x1C);
static_assert(offsetof(ScriptObj, script20) == 0x20);
static_assert(sizeof(ScriptObj) == 0x90);

}  // namespace manager
