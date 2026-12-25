#pragma once
#include <cstdint>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "window_class_struct.h"
extern "C" int32_t aomcc_ui_execCodeWord(const char* cell, uint32_t ps2CodeWord, int32_t a0, int32_t a1,
                                         int32_t a2);  // link_bridges.h

namespace manager {

// Exact port of RequestDeleteWindowObj (PREVIEW MANAGER 0x402CF670)
// UPGRADED: mods -- RequestDeleteWindowObj is hookable
inline void RequestDeleteWindowObj(uint8_t* obj) {
    AOM_MOD_HOOK(RequestDeleteWindowObj, obj);
    ::kernel::isysRequestDeleteObj(
        static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj))));  // 4011f67c j
}

}  // namespace manager

namespace {

// Entry 1: trampoline to flushScriptObj (0x402CF688)
inline void RequestDeleteWindowObj_entry1(uint8_t* obj) {
    ::manager::flushScriptObj(obj);
}

// Exact port of RequestDeleteWindowObj_entry2 (PREVIEW MANAGER 0x402CF6A0)
inline void RequestDeleteWindowObj_entry2(uint8_t*) {
    uint8_t* winClassBytes = nullptr;  // 4011f6b4 daddu s0,zero,zero
    uint8_t* const threadObj = reinterpret_cast<uint8_t*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));  // 4011f6b0 / 4011f6b8
    const uint8_t typeFlag = reinterpret_cast<const ::kernel::IsysObj*>(threadObj)->type;
    uint8_t* const classCandidate = threadObj + 0x20;
    if ((typeFlag ^ ::kernel::kWindowObj) == 0) {
        winClassBytes = classCandidate;
    }
    ::manager::WindowClass* const winClass = reinterpret_cast<::manager::WindowClass*>(winClassBytes);

    while (true) {
        // 4011f6cc on entry, 4011f6f0 in the back edge delay slot -- both `lw v0,1008(s0)`.
        const uint32_t cb = winClass->drawFunc;
        if (cb != 0) {  // 4011f6d0 beq v0,zero
            aomcc_ui_execCodeWord("window +0x3F0", cb, *reinterpret_cast<int32_t*>(threadObj),
                                  static_cast<int32_t>(reinterpret_cast<uintptr_t>(winClassBytes)),
                                  0);  // 4011f6d8/dc/e0
        }
        ::kernel::isysSleepSubThread();  // 4011f6e4
    }
}

// Entry 3: window delete + script flush (0x402CF6F8)
//   Calls windowDelete on field at +0xb4, then tail-jumps to flushScriptObjImmediate
inline void RequestDeleteWindowObj_entry3(uint8_t* obj) {
    void* windowPtr = ::kernel::ps2mem::ps2ptr<void>(  // 4011f70c lw a0,180(s0)
        reinterpret_cast<const ::manager::WindowObj*>(obj)->window20.handle);
    ::manager::windowDelete(windowPtr);
    ::manager::flushScriptObjImmediate(obj);
}

}
