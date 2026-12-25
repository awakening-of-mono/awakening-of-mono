#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"  // ::kernel::ps2mem::ps2ptr
#include "cameraman_struct.h"
#include "camera_control_block_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

// fsEffectSetParamSheetSeg (MANAGER 0x4020D090) -- body manager/effects/fs_effect_param_sheet_seg.h,
// `namespace manager`, C++ linkage.  ONE argument: the reloc at 0x401D5514 names it, and the
// callee reads only a0 (0x4005D090..0x4005D118).
namespace manager {
inline void fsEffectSetParamSheetSeg(std::uint32_t packedRefPtr);
}
inline std::int32_t get_cutout_mode_manager_segment_camera_place_status(std::int32_t* numOut,
                                                                        std::int32_t* placeStatus);
inline std::int32_t is_reset_or_lws_movie_or_cutout_game_camera(char* gameCam);
namespace gamecore {
extern int DldSysUndefSymbol;
}

// Exact port of callObjectFromPackedRef (RETAIL GAMECORE 0x401F3500)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D54A0 -- work block 1's source word at +0x664; sheet segment at +0x190
// UPGRADED: mods -- callObjectFromPackedRef is hookable
//   Resolves the packed object reference at *(paramManagerBytes + 0x664)->0x14, then tail-calls
//   fsEffectSetParamSheetSeg with the resolved object + 0x190.
inline void callObjectFromPackedRef(std::uint8_t* paramManagerBytes) {
    AOM_MOD_HOOK(callObjectFromPackedRef, paramManagerBytes);
    // Every load below is a raw PS2 address with no null test in the binary, and the source word
    // is 0 while no camera mode is selected: page 0 via ps2ptr.
    using ::kernel::ps2mem::ps2ptr;
    const ::gamecore::GameCameraParamManager* const paramMgr =
        reinterpret_cast<const ::gamecore::GameCameraParamManager*>(paramManagerBytes);
    const std::uint32_t owner = static_cast<std::uint32_t>(paramMgr->curParam.baseModeManager);
    const std::uint32_t ref_addr = ps2ptr<const ::gamecore::SCameraModeManagerParam>(owner)->recordRefs[1];
    const std::uint32_t packed = *ps2ptr<std::uint32_t>(ref_addr);

    std::uint32_t obj = 0;
    const std::uint32_t low = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    if (low != 0)
        obj = *ps2ptr<std::uint32_t>(ref_addr - low);

    if ((obj != 0) && (obj != static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol))) {
        const std::uint32_t table = ps2ptr<::kernel::SheetHeader>(obj)->type.addr;
        const std::uint32_t stride = ps2ptr<::kernel::SheetType>(table)->recordSize;
        obj = static_cast<std::uint32_t>(
                  ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(obj))->dataAdrs) +
              ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride;
    } else {
        obj = 0;
    }

    ::manager::fsEffectSetParamSheetSeg(static_cast<std::uint32_t>(obj + 0x190));
}

// Exact port of release_resource (PREVIEW GAMECORE 0x401D5520)
// Name invented: not in the binary
// UPGRADED: mods -- release_resource is hookable
inline void release_resource(int32_t* resourceWords) {
    AOM_MOD_HOOK(release_resource, resourceWords);
    // Clear the first field
    resourceWords[0] = 0;

    // Free and clear the second field if allocated
    if (resourceWords[1] != 0) {
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(resourceWords[1])));
        resourceWords[1] = 0;
    }
}

// Exact port of checkCameraCutoutTransition (RETAIL GAMECORE 0x401F32E0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D5280 -- control-block place status +0x1290 -> +0x1270
// UPGRADED: mods -- checkCameraCutoutTransition is hookable
inline void checkCameraCutoutTransition(float delta, std::uintptr_t state, std::uint32_t targetA, std::uint32_t targetB,
                                        std::uintptr_t managerRaw, std::uint64_t param) {
    AOM_MOD_HOOK(checkCameraCutoutTransition, delta, state, targetA, targetB, managerRaw, param);
    ::gamecore::CameraControlBlock* const manager = reinterpret_cast<::gamecore::CameraControlBlock*>(managerRaw);
    ::gamecore::GameCameraParamManager* const stateObj = reinterpret_cast<::gamecore::GameCameraParamManager*>(state);
    std::int32_t count = 0;
    // a0 = &count (zeroed in the delay slot), a1 = the control block's place status; the return
    // is the segment array.
    std::uint32_t* places = reinterpret_cast<std::uint32_t*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(get_cutout_mode_manager_segment_camera_place_status(
            &count, reinterpret_cast<std::int32_t*>(&manager->placeStatus)))));

    stateObj->cameraCutoutFlag = 0;

    // `param` is the t0 game-camera pointer carried at PS2 register width; the cast recovers the same pointer value for the `char*`
    // the real body takes.
    if (places == nullptr ||
        is_reset_or_lws_movie_or_cutout_game_camera(reinterpret_cast<char*>(static_cast<std::uintptr_t>(param))) == 1) {
        stateObj->cutoutTimer = 0.0f;
        return;
    }

    float accumulated = stateObj->cutoutTimer + delta;
    stateObj->cutoutTimer = accumulated;

    if (!(1.0f <= accumulated) || targetA == targetB || count <= 0)
        return;

    do {
        std::uint32_t packed = *places;
        std::uint32_t low = packed & ::kernel::ps2mem::kBackRefOffsetMask;

        std::uint32_t base = 0;
        if (low != 0) {
            base = *reinterpret_cast<std::uint32_t*>(reinterpret_cast<std::uintptr_t>(places) - low);
        }

        std::uint32_t id = 0;
        if (base != 0 && base != static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol)) {
            std::uint32_t table = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type.addr;
            std::uint32_t stride = ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(table)->recordSize;
            id = static_cast<std::uint32_t>(
                     ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base))->dataAdrs) +
                 ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride;
        }

        if (targetA == id) {
            std::uint32_t* inner = places + 1;
            for (std::int32_t i = 1; i >= 0; i--) {
                packed = *inner;
                low = packed & ::kernel::ps2mem::kBackRefOffsetMask;

                base = 0;
                if (low != 0) {
                    base = *reinterpret_cast<std::uint32_t*>(reinterpret_cast<std::uintptr_t>(inner) - low);
                }

                std::uint32_t innerId = 0;
                if (base != 0 && base != static_cast<std::uint32_t>(::gamecore::DldSysUndefSymbol)) {
                    std::uint32_t tbl = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type.addr;
                    std::uint32_t str = ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(tbl)->recordSize;
                    innerId =
                        static_cast<std::uint32_t>(
                            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(base))
                                ->dataAdrs) +
                        ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * str;
                }

                if (targetB == innerId) {
                    stateObj->cameraCutoutFlag = 1;
                    stateObj->cutoutTimer = 0.0f;
                }

                inner++;
            }
        }

        count--;
        places += 3;
    } while (count != 0);
}

// Exact port of findMaxCameraWeight (RETAIL GAMECORE 0x401F34B0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D5450 -- 0x65C-byte entries (8-byte header + retail work block)
// UPGRADED: mods -- findMaxCameraWeight is hookable
inline void findMaxCameraWeight(std::int32_t* out1,      // a0
                                std::int32_t* out2,      // a1
                                std::int32_t* arrayDesc  // a2
) {
    AOM_MOD_HOOK(findMaxCameraWeight, out1, out2, arrayDesc);
    std::int32_t count = arrayDesc[0];

    std::int32_t winner_field4 = 0;
    std::int32_t winner_field8 = 0;

    float best = -0x1.0p+0f;  // hex-float for 0xBF800000 = -1.0f

    if (count > 0) {
        const ::gamecore::GameCameraParamUpdateData* entry =
            ::kernel::ps2mem::ps2ptr<const ::gamecore::GameCameraParamUpdateData>(
                static_cast<std::uint32_t>(arrayDesc[1]));

        do {
            float current = entry->weight;

            if (best < current) {
                winner_field4 = entry->alreadySet;
                best = current;
                winner_field8 = entry->param.baseModeManager;
            }

            count--;
            ++entry;
        } while (count != 0);
    }

    *out1 = winner_field4;
    *out2 = winner_field8;
}

// Exact port of compareCameraParamRegions (RETAIL GAMECORE 0x401F3240)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D51E0 -- retail mode-common fields +0x8C/+0x90/+0xA8
// UPGRADED: mods -- compareCameraParamRegions is hookable
inline std::int32_t compareCameraParamRegions(std::uint8_t* regionA,  // a0
                                              std::uint8_t* regionB   // a1
) {
    AOM_MOD_HOOK(compareCameraParamRegions, regionA, regionB);
    if (regionB == nullptr) {
        return 0;
    }

    const ::gamecore::GameCameraParam* const paramA = reinterpret_cast<const ::gamecore::GameCameraParam*>(regionA);
    const ::gamecore::GameCameraParam* const paramB = reinterpret_cast<const ::gamecore::GameCameraParam*>(regionB);

    std::int32_t field98_A = paramA->commonParam.baseDirectionKind;
    std::int32_t field98_B = paramB->commonParam.baseDirectionKind;

    if (field98_A != field98_B) {
        return 0;
    }

    std::int32_t fieldB4_A = paramA->commonParam.baseDirectionYawOnly;
    std::int32_t fieldB4_B = paramB->commonParam.baseDirectionYawOnly;

    if (fieldB4_A != fieldB4_B) {
        return 0;
    }

    if (field98_A == 1) {
        return 1;
    }

    std::int32_t field9C_A = paramA->commonParam.baseDirectionObj;
    std::int32_t field9C_B = paramB->commonParam.baseDirectionObj;

    if (field9C_A != field9C_B) {
        return 0;
    }

    std::uint32_t rangeCheck = static_cast<std::uint32_t>(field9C_A - 100);
    if (rangeCheck >= 3) {
        return 0;
    }

    if (field98_A == 0) {
        return 1;
    }
    if (field98_A == 4) {
        return 1;
    }
    if (field98_A == 5) {
        return 1;
    }
    if (field98_A != 6) {
        return 0;
    }

    return 1;
}
