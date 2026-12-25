#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../character/script_class_struct.h"

namespace manager {

extern int32_t boot_camera_lws_animation(float, int32_t, int32_t, int32_t, int32_t, int32_t);  // 0x402DA680

extern int64_t CreateSubLinkObjByGeometryPointer(int64_t geoPtr, int32_t geoSize);  // 0x4028FD20

extern void SetSubLinkObjDeleteFuncInfo(uint8_t* obj, int32_t deleteFunc, const void* infoSrc,
                                        int64_t infoSize);  // 0x4028FCA8

// Exact port of getDamageEnableTargetLayoutClass (RETAIL MANAGER 0x402EE0C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DF920 -- the character class byte is at +0x532
// UPGRADED: mods -- getDamageEnableTargetLayoutClass is hookable
inline uint8_t* getDamageEnableTargetLayoutClass(uint8_t* obj) {
    AOM_MOD_HOOK(getDamageEnableTargetLayoutClass, obj);
    // 4012f92c; 4012f930 `daddu s0,a0` is the delay slot, so a0 reaches it untouched
    ::manager::CharacterClass* const ccObj = GetCharacterClass(obj);
    uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);
    uint8_t* result = nullptr;  // 4012f940 daddu s0,zero,zero
    if (cc != nullptr) {
        result = cc;  // 4012f948
        // `lb`, a SIGNED byte load
        if (ccObj->damageEnable == 0) {
            result = nullptr;  // 4012f94c movz
        }
    }
    if (result == nullptr) {                                                   // 4012f950 bne s0,zero
        uint8_t* slc = reinterpret_cast<uint8_t*>(GetScriptLayoutClass(obj));  // 4012f958, a0 staged at 4012f938
        ::manager::ScriptLayoutClass* const slcObj = reinterpret_cast<::manager::ScriptLayoutClass*>(slc);
        if (slc != nullptr && slcObj->letterProcMode != 0) {
            result = reinterpret_cast<uint8_t*>(&slcObj->layout70);  // 4012f964 / 4012f96c movn
        }
    }
    return result;
}

inline int64_t CreateSubLinkObjByGeometryPointer(int64_t geoPtr, int32_t geoSize);
inline void SetSubLinkObjDeleteFuncInfo(uint8_t* obj, int32_t deleteFunc, const void* infoSrc, int64_t infoSize);
// Exact port of SequenceKickCameraVibration (PREVIEW MANAGER 0x402E1C50):
// UPGRADED: mods -- SequenceKickCameraVibration is hookable
// UNRECOVERABLE: the SOURCE ORDER of boot_camera_lws_animation's float relative to its five
//   integers.  `mtc1 zero,f12` @0x402E1CC4 makes it a live 0.0f argument, but PS2 EABI draws
//   GPR and FP arguments from independent pools, so any interleaving compiles identically.
//   CHOICE: the five-int host declaration this tree already publishes
//   (manager::boot_camera_lws_animation, gamecore/demo/camera_lws_animation.h:399),
//   which drops the float.
inline int32_t SequenceKickCameraVibration(int32_t vibId, int32_t geoPtr) {
    AOM_MOD_HOOK(SequenceKickCameraVibration, vibId, geoPtr);
    // GetGeometryPointerObject is declared at manager:: scope elsewhere in the TU and is called
    // qualified below.

    int32_t subLink = static_cast<int32_t>(CreateSubLinkObjByGeometryPointer(geoPtr, 8));  // 402e1c7c
    // Walk up to find root parent
    int32_t rootObj = 0;                                                              // 402e1c80
    uint8_t* cur = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoPtr));  // 402e1c84
    while (true) {
        int32_t parent =
            ::manager::GetGeometryPointerObject(reinterpret_cast<::manager::GeometryPointer*>(cur));  // 402e1c90
        if (parent == 0)
            break;  // 402e1c9c
        ::manager::LayoutClass* layout =
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parent)));  // 402e1ca4
        cur = reinterpret_cast<uint8_t*>(&layout->geometryPointer);  // 402e1cb0 (delay, ALWAYS)
        if (layout == 0)
            break;         // 402e1cac
        rootObj = parent;  // 402e1cbc (delay, ALWAYS)
        int32_t parentLink;
        std::memcpy(&parentLink, &layout->hasGeometryPointer, 4);
        if (parentLink == 0)
            break;  // 402e1cb8
    }
    int32_t handle = boot_camera_lws_animation(
        0.0f, vibId, geoPtr,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::lwsFinishDeleteObj), subLink,
        rootObj);                                 // 402e1cd8
    if (handle < 0) {                             // 402e1cfc
        ::kernel::isysRequestDeleteObj(subLink);  // 402e1d08
        return 0;                                 // 402e1d0c
    }
    // sp+0, in the low-4GB arena.
    static thread_local const std::uintptr_t s_buf = ::kernel::ps2mem::createPartition(8, 0x10);
    int32_t* const buf = reinterpret_cast<int32_t*>(s_buf);
    buf[0] = handle;  // 402e1ce0/e4
    buf[1] = vibId;
    SetSubLinkObjDeleteFuncInfo(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subLink)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::subLinkDeleteCamVibration), buf,
        8);          // 402e1d24
    return subLink;  // 402e1d2c
}

inline int stop_camera_lws_animation_callback(int index);                    // 0x402DAF08
inline int32_t end_camera_lws_animation(int32_t slot);                       // 0x402DAF38
inline int stop_camera_lws_animation_geometry_pointer_reference(int index);  // 0x402DAED8
// Exact port of subLinkDeleteCamVibration (PREVIEW MANAGER 0x402E1D50)
// Name invented: not in the binary
// UPGRADED: mods -- subLinkDeleteCamVibration is hookable
// SequenceKickCameraVibration's sub-link delete function; info = {camera slot, vibration id}.
inline void subLinkDeleteCamVibration(int32_t a0 /*a0: not read*/, int32_t info) {
    AOM_MOD_HOOK(subLinkDeleteCamVibration, a0, info);
    const uint32_t i = static_cast<uint32_t>(info);
    stop_camera_lws_animation_callback(*::kernel::ps2mem::ps2ptr<int32_t>(i));
    end_camera_lws_animation(*::kernel::ps2mem::ps2ptr<int32_t>(i));
    stop_camera_lws_animation_geometry_pointer_reference(*::kernel::ps2mem::ps2ptr<int32_t>(i));
}

// Exact port of getSETriggerTestMode (PREVIEW MANAGER 0x402e1c30):
// UPGRADED: mods -- getSETriggerTestMode is hookable
inline int32_t* getSETriggerTestMode() {
    AOM_MOD_HOOK(getSETriggerTestMode);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::seTriggerTestMode));
}

// Exact port of AnimeTableInfoDebugMode (PREVIEW MANAGER 0x402E1C40):
// UPGRADED: mods -- AnimeTableInfoDebugMode is hookable
inline void AnimeTableInfoDebugMode(int32_t debugMode) {
    AOM_MOD_HOOK(AnimeTableInfoDebugMode, debugMode);
    // External global at 0x403139D0 (0x40320000 + 0x39D0)
    static int32_t* g_animeTableDebugMode = &animeTableDebugMode();
    *g_animeTableDebugMode = debugMode;
}

// Exact port of GetLetterKindVariableData (PREVIEW MANAGER 0x402DF918):
// UPGRADED: mods -- GetLetterKindVariableData is hookable
inline uint8_t* GetLetterKindVariableData(uint8_t* ptr) {
    AOM_MOD_HOOK(GetLetterKindVariableData, ptr);
    return ptr;
}

}  // namespace manager

#include "../collision/clip_finder.h"
#include "../geometry/geometry_pointer.h"
#include "clip_screen.h"

#include "../animation/animation.h"
#include "../collision/collision_db.h"
// === end transitional wrapper ===
