#pragma once
#include "../camera/camera_context_struct.h"
#include <cstdint>
// sheetFsLanguageCode (RETAIL MANAGER sect6 0x40323138, reloc-NAMED): ONE storage,
// defined in link_globals.cpp with the .data seed 1.
extern "C" int32_t sheetFsLanguageCode;

#include <cstdint>
#include <cstring>

#include "../../kernel/kernel.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "sheet_backend.h"
#include "../debug/dsys_file_struct.h"
#include "sheet_stream_desc_struct.h"
#include "sheet_fs_desc_struct.h"
#include "sheet_file_index_struct.h"
#include "../camera/s_camera_lws_animation_param_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../gamecore/camera/lws_anime_mode_base_struct.h"  // camera/camera_lws_animation.h, included in namespace manager
#include "../camera/camera_lws_slot_struct.h"            // camera/camera_lws_animation.h, included in namespace manager
#include "../../kernel/platform/coop_lookcam_backend.h"  // camera/camera_lws_animation.h, included in namespace manager
#include "../camera/setup_view_screen_matrix.h"  // SetVSMatrix's tail call; camera_context_stack.h lands in namespace manager

namespace manager {
struct SheetBackend;
}

// get_camera_lws_animation_by_type: forward declaration (defined in camera_context.h)
namespace manager {
void* get_camera_lws_animation_by_type(int32_t type);
}

// SetVSMatrix_variant tail-call helper (defined in MANAGER binary at 0x402d90c0)
extern "C" void setupViewScreenMatrix(uint8_t* ctx);

#ifndef SHEET_LIST_STATE_DEFINED
#define SHEET_LIST_STATE_DEFINED
namespace sheetListState {
inline int32_t& segLoadListHead =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::segLoadListHead));
inline int32_t& segInitListHead =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::segInitListHead));
inline int32_t& segInitListTail =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::segInitListTail));
inline int32_t& waitSemaphore =
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::waitSemaphore));
}
#endif  // SHEET_LIST_STATE_DEFINED

namespace manager {

#ifndef CAMERA_CONTEXT_DEFINED
#define CAMERA_CONTEXT_DEFINED
inline int32_t* g_currentCameraContextIndex =
    ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::currentCameraContextIndex));
inline uint32_t* g_cameraContextArray =
    ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(cell::manager::cameraContextArray));
#endif  // CAMERA_CONTEXT_DEFINED

// SetVSMatrix forward-declaration for uint8_t* overload (defined later in this file).
// push/pop_camera_context cast CameraContext* to uint8_t* before calling it.
inline void SetVSMatrix(uint8_t* ctx);

void kprintfContext(void* ctx, const char* fmt, ...);

// Debug PC window state globals — defined as static in debug/edit_work_pool.h.
// Fallback definitions here (guarded) in case edit_work_pool.h is not included first.
// The 'static' means each TU gets its own copy (PS2 equivalent: single process globals).
#ifndef DEBUG_PC_WIN_GLOBALS_DEFINED
#define DEBUG_PC_WIN_GLOBALS_DEFINED
static int32_t g_debugPcWinType = 0;      // PS2 global at 0x4031399c
static int32_t g_debugPcWinCategory = 0;  // PS2 global at 0x403139a0
#endif                                    // DEBUG_PC_WIN_GLOBALS_DEFINED

// Exact port of sheetFsFindDescriptorByKey (RETAIL MANAGER 0x402E2B30)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402D5288 -- type 3/4 (language) descriptors are 48 bytes, the rest 16
// UPGRADED: mods -- sheetFsFindDescriptorByKey is hookable
inline int32_t sheetFsFindDescriptorByKey(int32_t tablePtr, std::uint8_t* key) {
    AOM_MOD_HOOK(sheetFsFindDescriptorByKey, tablePtr, key);
    auto* table = ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(tablePtr));

    const ::manager::SheetFsKey* const k = reinterpret_cast<const ::manager::SheetFsKey*>(key);
    const std::int32_t count =
        reinterpret_cast<const ::manager::SheetFsDescTable*>(table)->count;  // 401252ac lw a0,4(s2)
    if (count <= 0)
        return -1;  // 401252b0 blez

    auto* e = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(
        static_cast<std::uint32_t>(reinterpret_cast<const ::manager::SheetFsDescTable*>(table)->descriptors)));

    for (std::int32_t i = 0; i < count; ++i) {
        const ::manager::SheetFsDescriptor* const d = reinterpret_cast<const ::manager::SheetFsDescriptor*>(e);
        const std::int8_t etype = d->key.type;  // 402e2b68 lb s1,0(s0)
        // 402e2bf8..2c10: the next descriptor is 48 bytes for types 3 and 4, else 16 (from the entry type).
        std::uint8_t* const next = e + ((static_cast<std::uint32_t>(etype) - 3u < 2u) ? 48 : 16);
        const std::int8_t ktype = k->type;  // 401252bc lb v1,0(s1)
        if (ktype != etype) {
            e = next;
            continue;  // 402e2b70 bne
        }
        if (static_cast<std::uint32_t>(ktype) >= 5) {
            e = next;
            continue;  // 402e2b78 sltiu / beq
        }

        switch (ktype) {  // 401252e4 jr v1
        case ::manager::kSheetFsKeyStageSegment:
        case ::manager::kSheetFsKeySegment:  // 401252f0
            if (k->segIndex == d->key.segIndex)
                return d->sectors[0].sector;  // 40125304 lw v0,8(s0)
            break;
        case 3:
        case 4:  // 40125308
            if (k->segIndex == d->key.segIndex) {
                const std::int32_t idx = ::sheetFsLanguageCode;
                return d->sectors[idx].sector;  // 4012536c lw v0,8(v1)
            }
            break;
        case ::manager::kSheetFsKeyMap:                                   // 40125320
            reinterpret_cast<::manager::SheetFsKey*>(key)->segIndex = 0;  // 40125320 sh zero,4(s1)
            if (std::memcmp(key, e, 8) == 0)                              // 402e2bdc jal memcmp, a2=8
                return d->sectors[0].sector;                              // 402e2be8 lw v0,8(s0)
            break;
        }
        e = next;
    }
    return -1;  // 40125350 addiu v0,zero,-1
}

// TU restructure: bodies split into 4 files (included in original order).
#include "sheet_fs/sheet_fs_file.h"
#include "sheet_fs/sheet_mgr.h"
#include "sheet_fs/sheet_exec.h"
#include "../camera/camera_lws_animation.h"
#include "../camera/camera_context_stack.h"
#include "sheet_fs/sheet_fs_load_root_segment.h"
