#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../motion/anim_obj_def_struct.h"

extern "C" void aomcc_lws_execFinishCallback(uint32_t ps2CodeWord, int32_t obj);  // link_bridges.h

// Exact port of count_active_camera_lws_animations (PREVIEW MANAGER 0x402DB598)
// Name invented: not in the binary
// UPGRADED: mods -- count_active_camera_lws_animations is hookable
inline int32_t count_active_camera_lws_animations() {
    AOM_MOD_HOOK(count_active_camera_lws_animations);
    int32_t count = 0;
    ::manager::CameraLwsSlot* slot = ::cameraLwsSlots();
    for (int32_t i = 9; i >= 0; i--) {
        if (slot->paramID != 0) {
            count++;
        }
        ++slot;
    }
    return count;
}

inline void DEBUG_disp_sphere_object(const float* pos, const float* quat, uint64_t color, uint64_t mode, float scaleX,
                                     float scaleY, float scaleZ);
inline void DEBUG_disp_box_object(const float* pos, const float* quat, uint64_t color, uint64_t mode, float sizeX,
                                  float sizeY, float sizeZ);

// Exact port of render_camera_lws_animation_debug_entry (RETAIL MANAGER 0x402E8298)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DA1C0 -- the LWS record's debug shape words are at +0x64..+0x7C
// UPGRADED: mods -- render_camera_lws_animation_debug_entry is hookable
inline void render_camera_lws_animation_debug_entry(::manager::CameraLwsSlot* slot) {
    AOM_MOD_HOOK(render_camera_lws_animation_debug_entry, slot);
    if (slot->paramID == 0)
        return;
    const ::manager::SCameraLwsAnimationParam* const animPtr =
        ::kernel::ps2mem::ps2ptr<const ::manager::SCameraLwsAnimationParam>(static_cast<uint32_t>(slot->paramID));

    int32_t renderMode = animPtr->falloffShape;
    if (renderMode == 0)
        return;

    float floatVal = animPtr->innerX;
    if (floatVal < 0.0f)
        return;

    // Stack-local geometry quaternion output (16 bytes)
    alignas(16) float quat[4];
    // a1 = `addiu a1,s0,80` at 0x4012A23C, i.e. slot + 0x50 bytes.
    GetGeometryPointerQuaternion(quat, &slot->geometryPointer);

    int32_t posData[4];
    std::memcpy(posData, slot->pos, 16);

    alignas(16) uint8_t segDataA[16];  // sp+0  <- cameraLwsSegColorA
    alignas(16) uint8_t segDataB[16];  // sp+16 <- cameraLwsSegColorB
    std::memcpy(segDataA, reinterpret_cast<const void*>(&cameraLwsSegColorA()), 16);
    std::memcpy(segDataB, reinterpret_cast<const void*>(&cameraLwsSegColorB()), 16);

    // 0x4012A25C/64/68 `addiu v1,zero,2` + `lw a0,120(s1)` + `beq a0,v1` dispatch on the mode.
    // In every arm a0 = s0 = the position quad and a1 = s2 = the quaternion; only a2 (which of
    // the two colour copies) and the three floats differ.
    if (renderMode == 2) {
        float innerX = animPtr->innerX;
        float innerY = animPtr->innerY;
        float innerZ = animPtr->innerZ;
        DEBUG_disp_sphere_object(reinterpret_cast<const float*>(posData), reinterpret_cast<const float*>(quat),
                                 reinterpret_cast<uint64_t>(segDataA), 1, innerX, innerY, innerZ);
        float outerX = animPtr->outerX;
        float outerY = animPtr->outerY;
        float outerZ = animPtr->outerZ;
        DEBUG_disp_sphere_object(reinterpret_cast<const float*>(posData), reinterpret_cast<const float*>(quat),
                                 reinterpret_cast<uint64_t>(segDataB), 1, outerX, outerY, outerZ);
    } else if (renderMode == 1) {
        // 4012a2a8/ac `mov.s f13,f12` / `mov.s f14,f12`: one value broadcast to all three.
        float innerX = animPtr->innerX;
        DEBUG_disp_sphere_object(reinterpret_cast<const float*>(posData), reinterpret_cast<const float*>(quat),
                                 reinterpret_cast<uint64_t>(segDataA), 1, innerX, innerX, innerX);
        float outerX = animPtr->outerX;
        DEBUG_disp_sphere_object(reinterpret_cast<const float*>(posData), reinterpret_cast<const float*>(quat),
                                 reinterpret_cast<uint64_t>(segDataB), 1, outerX, outerX, outerX);
    } else if (renderMode == 3) {
        float innerX = animPtr->innerX;
        float innerY = animPtr->innerY;
        float innerZ = animPtr->innerZ;
        DEBUG_disp_box_object(reinterpret_cast<const float*>(posData), reinterpret_cast<const float*>(quat),
                              reinterpret_cast<uint64_t>(segDataA), 1, innerX, innerY, innerZ);
        float outerX = animPtr->outerX;
        float outerY = animPtr->outerY;
        float outerZ = animPtr->outerZ;
        DEBUG_disp_box_object(reinterpret_cast<const float*>(posData), reinterpret_cast<const float*>(quat),
                              reinterpret_cast<uint64_t>(segDataB), 1, outerX, outerY, outerZ);
    }
}

// Exact port of disp_camera_lws_animation_debug_info (RETAIL MANAGER 0x402E8910)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DA810 -- draw-screen size; each live slot with a resolved row draws a sphere at +0x90
// UPGRADED: mods -- disp_camera_lws_animation_debug_info is hookable
inline void disp_camera_lws_animation_debug_info() {
    AOM_MOD_HOOK(disp_camera_lws_animation_debug_info);
    extern int DldSysUndefSymbol;
    const float x = static_cast<float>(::kernel::getDrawScreenWidth()) * -0x1.47ae14p-3f;  // 0xBE23D70A
    const float y = static_cast<float>(::kernel::getDrawScreenHeight()) * 0x1.47ae14p-2f;  // 0x3EA3D70A

    ::kernel::iosDlPushLayer(0x18);
    alignas(16) uint8_t textObj[64] = {};
    ::manager::iosInitKPrintfContext(x, y, 1.0f, 0x1.333332p-1f, 0x1.333332p-1f, 1.0f, textObj, 0, 1);
    const int activeCount = count_active_camera_lws_animations();
    ::manager::kprintfContext(
        textObj, ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::cameraLwsDebugFmt)),
        activeCount, 10);
    ::kernel::iosDlPopLayer();

    ::kernel::iosDlPushLayer(0x17);
    const uint8_t* const colour =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::manager::cameraLwsDebugTextColor));
    for (int32_t i = 9, n = 0; i >= 0; --i, ++n) {
        ::manager::CameraLwsSlot* const slot = &::cameraLwsSlots()[n];
        render_camera_lws_animation_debug_entry(slot);
        const uint32_t record = static_cast<uint32_t>(slot->paramID);
        if (record == 0) {
            continue;
        }
        const ::manager::SCameraLwsAnimationParam* const recordObj =
            ::kernel::ps2mem::ps2ptr<const ::manager::SCameraLwsAnimationParam>(static_cast<std::uint32_t>(record));
        const uint32_t* const ref = &recordObj->effectRef;
        const uint32_t packed = *ref;
        const uint32_t back = packed & ::kernel::ps2mem::kBackRefOffsetMask;
        const int32_t container = back ? *reinterpret_cast<const int32_t*>(reinterpret_cast<uintptr_t>(ref) - back) : 0;
        uint32_t row = 0;
        if (container != 0 && container != DldSysUndefSymbol) {
            const ::kernel::SheetHeader* const c =
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(container));
            const uint32_t stride = c->type->recordSize;
            row = c->dataAdrs +
                  ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * stride;
        }
        if (row == 0) {
            continue;
        }
        const float radius = recordObj->effectRadius;
        if (!(0.0f < radius)) {
            continue;
        }
        alignas(16) uint8_t col[16];
        std::memcpy(col, colour, 16);
        DEBUG_disp_sphere_object(slot->pos, ::IdentityQuaternion, reinterpret_cast<uint64_t>(col), 1, radius, radius,
                                 radius);
    }
    ::kernel::iosDlPopLayer();
}

// Exact port of get_camera_lws_animation_param (PREVIEW MANAGER 0x402DA990):
// UPGRADED: mods -- get_camera_lws_animation_param is hookable
//   jr ra; lw v0, 0(a0) (delay slot). Returns first word at *param.
inline int32_t get_camera_lws_animation_param(uint8_t* param) {
    AOM_MOD_HOOK(get_camera_lws_animation_param, param);
    return *::kernel::ps2mem::ps2ptr<const int32_t>(reinterpret_cast<std::uintptr_t>(param));
}

// Exact port of stop_camera_lws_animation_geometry_pointer_reference (PREVIEW MANAGER 0x402daed8):
// UPGRADED: mods -- stop_camera_lws_animation_geometry_pointer_reference is hookable
inline int stop_camera_lws_animation_geometry_pointer_reference(int index) {
    AOM_MOD_HOOK(stop_camera_lws_animation_geometry_pointer_reference, index);
    if (static_cast<uint32_t>(index) < 10u) {
        ::cameraLwsSlots()[index].geometryPointerReference = 0;
        return 1;
    }
    return 0;  // Not shown in disassembly but implied fallthrough
}

// Exact port of stop_camera_lws_animation_callback (PREVIEW MANAGER 0x402daf08):
// UPGRADED: mods -- stop_camera_lws_animation_callback is hookable
inline int stop_camera_lws_animation_callback(int index) {
    AOM_MOD_HOOK(stop_camera_lws_animation_callback, index);
    if (static_cast<uint32_t>(index) < 10u) {
        ::cameraLwsSlots()[index].callback = 0;
        return 1;
    }
    return 0;
}

void camera_lws_sample_eye(::gamecore::CameraLwsAnimeData* outObj, ::manager::CameraLwsSlot* slot, int32_t probeA,
                           int32_t probeB);
void camera_lws_sample_target(::gamecore::CameraLwsAnimeData* outObj, ::manager::CameraLwsSlot* slot, int32_t probe);
void camera_lws_finalize_rotquat(float* dst, const float* src, int32_t res, int32_t layoutIdx, int32_t refFlag,
                                 const float* refVec);

// Exact port of get_blend_sub_camera_lws_animation (RETAIL MANAGER 0x402E8460)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DA388 -- retail LWS record (type bits at +0x10, position +0xBC, nodes +0x3C/+0x4C)
// UPGRADED: mods -- get_blend_sub_camera_lws_animation is hookable
inline int get_blend_sub_camera_lws_animation(uint8_t* out, int32_t probeA, int32_t probeB, int32_t probeTarget) {
    AOM_MOD_HOOK(get_blend_sub_camera_lws_animation, out, probeA, probeB, probeTarget);
    ::gamecore::CameraLwsAnimeData* const outObj = reinterpret_cast<::gamecore::CameraLwsAnimeData*>(out);
    using namespace vu0;

    // Constants for zero and identity quaternion (from 0x40033040 and 0x40033080)
    constexpr vec4f ZERO_VEC = {0.0f, 0.0f, 0.0f, 0.0f};
    constexpr vec4f QUAT_IDENTITY = {0.0f, 0.0f, 0.0f, 1.0f};

    // Initialize output structure
    outObj->hasInterest = -1;
    outObj->baseSpaceParentObj0 = 0;
    outObj->baseSpaceNodeId0 = -1;

    store(outObj->sampledEyeEuler, ZERO_VEC);
    store(outObj->eyeEuler, ZERO_VEC);
    store(outObj->sampledEyePos, QUAT_IDENTITY);
    store(outObj->eyePos, QUAT_IDENTITY);
    outObj->baseSpaceParentObj1 = 0;
    outObj->baseSpaceNodeId1 = -1;
    store(outObj->sampledInterestPos, QUAT_IDENTITY);
    store(outObj->interestPos, QUAT_IDENTITY);
    outObj->hasViewAngle = 0;
    outObj->viewAngle = 0.0f;
    outObj->unused_88 = 0;
    outObj->timeScaleRatio = 1.0f;

    alignas(16)::gamecore::CameraLwsAnimeData stackBlend;
    alignas(16) float stackBlend90[4];

    bool processedAny = false;
    int layerIndex = 0;

    ::manager::CameraLwsSlot* animLayerBase = ::cameraLwsSlots();

    // The counter starts at 9 and the loop runs while it is >= 0 after the decrement: ten slots.
    for (int i = 9; i >= 0; i--, layerIndex++) {
        ::manager::CameraLwsSlot* layerData = &animLayerBase[layerIndex];
        const ::manager::SCameraLwsAnimationParam* animPtr =
            reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(
                static_cast<uintptr_t>(static_cast<uint32_t>(layerData->paramID)));

        // Skip if layer has no data
        if (animPtr == nullptr) {
            continue;
        }

        // Active when the type (bits 3..5 of +0x10) is 1.
        const uint32_t layerActive = (animPtr->flags >> 3) & 7u;
        if (layerActive != 1) {
            continue;
        }

        // Initialize stack blend structure (same as output init)
        stackBlend.hasInterest = -1;
        stackBlend.baseSpaceParentObj0 = 0;
        stackBlend.baseSpaceNodeId0 = -1;
        store(stackBlend.sampledEyeEuler, ZERO_VEC);
        store(stackBlend.eyeEuler, ZERO_VEC);
        store(stackBlend.sampledEyePos, QUAT_IDENTITY);
        store(stackBlend.eyePos, QUAT_IDENTITY);
        stackBlend.baseSpaceParentObj1 = 0;
        stackBlend.baseSpaceNodeId1 = -1;
        store(stackBlend.sampledInterestPos, QUAT_IDENTITY);
        store(stackBlend.interestPos, QUAT_IDENTITY);
        stackBlend.hasViewAngle = 0;
        stackBlend.viewAngle = 0.0f;
        stackBlend.unused_88 = 0.0f;
        stackBlend.timeScaleRatio = 1.0f;

        // Copy position data from animation frame
        vec4f animPos;
        animPos.x = animPtr->refPosX;
        animPos.y = animPtr->refPosY;
        animPos.z = animPtr->refPosZ;
        animPos.w = 0.0f;
        store(stackBlend90, animPos);

        stackBlend.baseSpaceParentObj0 = 0;
        stackBlend.baseSpaceParentObj1 = 0;

        const int32_t nodeCount =
            ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjResource>(static_cast<uint32_t>(layerData->motionData))
                ->nodeCount;
        stackBlend.hasInterest = (nodeCount != 1) ? 1 : 0;

        // 4012a550: sample the EYE keyframe into the blend accumulator.
        camera_lws_sample_eye(&stackBlend, layerData, probeA, probeB);

        // 4012a564/4012a56c: sample the TARGET keyframe too, when the flag says so.
        int32_t blendMode = stackBlend.hasInterest;
        if (blendMode == 1) {
            camera_lws_sample_target(&stackBlend, layerData, probeTarget);
        }

        // 4012a574 `lq v0,16(sp)` / 4012a584 `sq v0,32(sp)` — the branch-merge point.
        vec4f v16 = load(stackBlend.sampledEyeEuler);
        store(stackBlend.eyeEuler, v16);

        camera_lws_finalize_rotquat(stackBlend.eyePos,                                           // a0
                                    stackBlend.sampledEyePos,                                    // a1
                                    static_cast<int32_t>(reinterpret_cast<uintptr_t>(animPtr)),  // a2 = s0
                                    stackBlend.baseSpaceParentObj0,                              // a3
                                    animPtr->eyeBaseSpace,                                       // t0
                                    stackBlend90);                                               // t1

        camera_lws_finalize_rotquat(stackBlend.interestPos,                                      // a0
                                    stackBlend.sampledInterestPos,                               // a1
                                    static_cast<int32_t>(reinterpret_cast<uintptr_t>(animPtr)),  // a2 = s0
                                    stackBlend.baseSpaceParentObj1,                              // a3
                                    animPtr->interestBaseSpace,                                  // t0
                                    stackBlend90);                                               // t1

        // Accumulate 6 vec4 values using VU0 vadd
        vec4f v5, v6;

        v5 = load(outObj->sampledEyeEuler);
        v6 = load(stackBlend.sampledEyeEuler);
        v5 = vadd_xyz(v5, v6);
        store(outObj->sampledEyeEuler, v5);

        v5 = load(outObj->eyeEuler);
        v6 = load(stackBlend.eyeEuler);
        v5 = vadd_xyz(v5, v6);
        store(outObj->eyeEuler, v5);

        v5 = load(outObj->sampledEyePos);
        v6 = load(stackBlend.sampledEyePos);
        v5 = vadd_xyz(v5, v6);
        store(outObj->sampledEyePos, v5);

        v5 = load(outObj->eyePos);
        v6 = load(stackBlend.eyePos);
        v5 = vadd_xyz(v5, v6);
        store(outObj->eyePos, v5);

        v5 = load(outObj->sampledInterestPos);
        v6 = load(stackBlend.sampledInterestPos);
        v5 = vadd_xyz(v5, v6);
        store(outObj->sampledInterestPos, v5);

        v5 = load(outObj->interestPos);
        v6 = load(stackBlend.interestPos);
        v5 = vadd_xyz(v5, v6);
        store(outObj->interestPos, v5);

        processedAny = true;
    }

    return processedAny;
}

// Exact port of is_interest_type_camera_lws_animation (RETAIL MANAGER 0x402E8EC0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DACB8 -- the type is bits 3..5 of the word at +0x10
// UPGRADED: mods -- is_interest_type_camera_lws_animation is hookable
inline int32_t is_interest_type_camera_lws_animation(const uint8_t* lws_anim) {
    AOM_MOD_HOOK(is_interest_type_camera_lws_animation, lws_anim);
    return (((reinterpret_cast<const ::manager::SCameraLwsAnimationParam*>(lws_anim)->flags >> 3) & 7u) == 2) ? 1 : 0;
}

inline void* get_main_type_camera_lws_animation();

// Exact port of is_main_type_camera_lws_animation_update (RETAIL MANAGER 0x402E8EF0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DACD8 -- the update flag clears itself when no main-type slot is live
// UPGRADED: coop -- another player's look-at camera reads as no update and leaves the flag to its owner
// UPGRADED: mods -- is_main_type_camera_lws_animation_update is hookable
inline int32_t is_main_type_camera_lws_animation_update() {
    AOM_MOD_HOOK(is_main_type_camera_lws_animation_update);
    int32_t* const flag = &mainTypeCameraLwsAnimationUpdateFlag();
    if (get_main_type_camera_lws_animation() == nullptr) {
        if (::kernel::platform::coop::lookCamHiddenNow())
            return 0;
        *flag = 0;
    }
    return *flag;
}

// Exact port of reset_main_type_camera_lws_animation_update_flag (PREVIEW MANAGER 0x402dace8):
// UPGRADED: mods -- reset_main_type_camera_lws_animation_update_flag is hookable
//   *(global_0x403139a8) = 0;
inline void reset_main_type_camera_lws_animation_update_flag() {
    AOM_MOD_HOOK(reset_main_type_camera_lws_animation_update_flag);
    // 0x402DACF0 `sw zero,14760(v0)` -- the SAME cell is_main_type_..._update() reads above,
    // not a private static. See the storage note there.
    mainTypeCameraLwsAnimationUpdateFlag() = 0;
}

// Exact port of get_camera_lws_animation_by_type (RETAIL MANAGER 0x402E98F0), unnamed FUN_402db550
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DB550 -- the record type is bits 3..5 of +0x10
// UPGRADED: mods -- get_camera_lws_animation_by_type is hookable
inline void* get_camera_lws_animation_by_type(int32_t type) {
    AOM_MOD_HOOK(get_camera_lws_animation_by_type, type);
    ::manager::CameraLwsSlot* slot = ::cameraLwsSlots();
    for (int32_t i = 0; i < 10; i++, ++slot) {
        const int32_t obj = slot->paramID;
        if (obj == 0)
            continue;
        const uint32_t tag =
            (::kernel::ps2mem::ps2ptr<const ::manager::SCameraLwsAnimationParam>(static_cast<uint32_t>(obj))->flags >>
             3) &
            7u;
        if (tag == static_cast<uint32_t>(type))
            return slot;
    }
    return nullptr;
}

// Exact port of get_main_type_camera_lws_animation (PREVIEW MANAGER 0x402dae60):
// UPGRADED: mods -- get_main_type_camera_lws_animation is hookable
//   Calls get_camera_lws_animation_by_type(0)
// UPGRADED: coop -- another player's look-at camera is not this context's main-type slot
inline void* get_main_type_camera_lws_animation() {
    AOM_MOD_HOOK(get_main_type_camera_lws_animation);
    void* const slot = get_camera_lws_animation_by_type(0);
    return ::kernel::platform::coop::lookCamHidden(slot) ? nullptr : slot;
}

// Exact port of get_interest_type_camera_lws_animation (PREVIEW MANAGER 0x402dae78):
// UPGRADED: mods -- get_interest_type_camera_lws_animation is hookable
//   Calls get_camera_lws_animation_by_type(2)
inline void* get_interest_type_camera_lws_animation() {
    AOM_MOD_HOOK(get_interest_type_camera_lws_animation);
    return get_camera_lws_animation_by_type(2);
}

// Exact port of get_fixed_point_type_camera_lws_animation (PREVIEW MANAGER 0x402dae90):
// UPGRADED: mods -- get_fixed_point_type_camera_lws_animation is hookable
//   Calls get_camera_lws_animation_by_type(3)
inline void* get_fixed_point_type_camera_lws_animation() {
    AOM_MOD_HOOK(get_fixed_point_type_camera_lws_animation);
    return get_camera_lws_animation_by_type(3);
}

void camera_lws_sample_eye(::gamecore::CameraLwsAnimeData* outObj, ::manager::CameraLwsSlot* slot, int32_t probeA,
                           int32_t probeB);
void camera_lws_sample_target(::gamecore::CameraLwsAnimeData* outObj, ::manager::CameraLwsSlot* slot, int32_t probe);
void camera_lws_finalize_rotquat(float* dst, const float* src, int32_t res, int32_t layoutIdx, int32_t refFlag,
                                 const float* refVec);

// Exact port of get_camera_lws_animation_data (RETAIL MANAGER 0x402E8BA0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DA9A8 -- retail LWS record: position +0xBC, node words +0x3C/+0x4C
// UPGRADED: mods -- get_camera_lws_animation_data is hookable
inline int32_t get_camera_lws_animation_data(int32_t* out, int32_t animSlot, int32_t probeA, int32_t probeB,
                                             int32_t posIdx, int32_t refArg, int32_t rotIdx) {
    AOM_MOD_HOOK(get_camera_lws_animation_data, out, animSlot, probeA, probeB, posIdx, refArg, rotIdx);
    ::gamecore::CameraLwsAnimeData* const outObj = reinterpret_cast<::gamecore::CameraLwsAnimeData*>(out);
    const void* defPos = static_cast<const void*>(::ZeroVector);
    const void* defQuat = static_cast<const void*>(::ZeroPoint);
    outObj->hasInterest = -1;
    outObj->baseSpaceParentObj0 = 0;
    outObj->baseSpaceNodeId0 = -1;
    std::memcpy(outObj->sampledEyeEuler, defPos, 16);
    std::memcpy(outObj->eyeEuler, defPos, 16);
    std::memcpy(outObj->sampledEyePos, defQuat, 16);
    std::memcpy(outObj->eyePos, defQuat, 16);
    outObj->baseSpaceParentObj1 = 0;
    outObj->baseSpaceNodeId1 = -1;
    std::memcpy(outObj->sampledInterestPos, defQuat, 16);
    std::memcpy(outObj->interestPos, defQuat, 16);
    outObj->hasViewAngle = 0;
    outObj->viewAngle = 0.0f;
    outObj->unused_88 = 0;
    outObj->timeScaleRatio = 1.0f;

    ::manager::CameraLwsSlot* const slot =
        ::kernel::ps2mem::ps2ptr<::manager::CameraLwsSlot>(static_cast<uint32_t>(animSlot));
    const int32_t res = slot->paramID;  // s2 = *slot
    if (res == 0)
        return 0;
    const ::manager::SCameraLwsAnimationParam* const resObj =
        ::kernel::ps2mem::ps2ptr<const ::manager::SCameraLwsAnimationParam>(static_cast<uint32_t>(res));

    // reference position vec from res+0xbc..0xc4 (w forced 0).
    float refVec[4];
    refVec[0] = resObj->refPosX;
    refVec[1] = resObj->refPosY;
    refVec[2] = resObj->refPosZ;
    refVec[3] = 0.0f;

    outObj->baseSpaceParentObj0 = posIdx;  // sw t0,4(s1)
    outObj->baseSpaceParentObj1 = rotIdx;  // sw t2,80(s1)
    const int32_t nodeCount =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjResource>(static_cast<uint32_t>(slot->motionData))->nodeCount;
    outObj->hasInterest = (nodeCount != 1) ? 1 : 0;  // xor/sltu flag

    camera_lws_sample_eye(outObj, slot, probeA, probeB);
    if (outObj->hasInterest == 1) {
        camera_lws_sample_target(outObj, slot, refArg);
    }
    std::memcpy(outObj->eyeEuler, outObj->sampledEyeEuler, 16);  // eye -> past

    const int32_t res50 = resObj->eyeBaseSpace;
    const int32_t res60 = resObj->interestBaseSpace;
    camera_lws_finalize_rotquat(outObj->eyePos, outObj->sampledEyePos, res, outObj->baseSpaceParentObj0, res50, refVec);
    camera_lws_finalize_rotquat(outObj->interestPos, outObj->sampledInterestPos, res, outObj->baseSpaceParentObj1,
                                res60, refVec);
    return 1;
}

// Exact port of get_interest_type_camera_lws_animation_data (RETAIL MANAGER 0x402E8D20)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DAB28 -- the interest node word is at +0x4C; the type test is the retail call
// UPGRADED: mods -- get_interest_type_camera_lws_animation_data is hookable
inline int32_t get_interest_type_camera_lws_animation_data(int32_t* out, int32_t* animSlot, int32_t rotIdx) {
    AOM_MOD_HOOK(get_interest_type_camera_lws_animation_data, out, animSlot, rotIdx);
    ::gamecore::CameraLwsAnimeData* const outObj = reinterpret_cast<::gamecore::CameraLwsAnimeData*>(out);
    int32_t* slot = animSlot;
    const int32_t res = slot[0];
    const void* defPos = static_cast<const void*>(::ZeroVector);
    const void* defQuat = static_cast<const void*>(::ZeroPoint);
    outObj->hasInterest = -1;
    outObj->baseSpaceParentObj0 = 0;
    outObj->baseSpaceNodeId0 = -1;
    std::memcpy(outObj->sampledEyeEuler, defPos, 16);
    std::memcpy(outObj->eyeEuler, defPos, 16);
    std::memcpy(outObj->sampledEyePos, defQuat, 16);
    std::memcpy(outObj->eyePos, defQuat, 16);
    outObj->baseSpaceParentObj1 = 0;
    outObj->baseSpaceNodeId1 = -1;
    std::memcpy(outObj->sampledInterestPos, defQuat, 16);
    std::memcpy(outObj->interestPos, defQuat, 16);
    outObj->hasViewAngle = 0;
    outObj->viewAngle = 0.0f;
    outObj->unused_88 = 0;
    outObj->timeScaleRatio = 1.0f;
    if (res == 0)
        return 0;

    if (is_interest_type_camera_lws_animation(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(res))) ==
        1) {
        outObj->baseSpaceParentObj1 = rotIdx;  // outObj[0x14] = rotIdx
        // both branches of the *(slot[0x44]+0x14)==1 test set *outB=1 (the ==1 branch trap(0) is dead).
        outObj->hasInterest = 1;

        const float* zeroPoint = ::ZeroPoint;
        // a2 is the reloc-named KERNEL ZeroPoint cell (retail 0x40035160), passed as a PS2 address
        // because the callee's `probe` is int32_t.
        camera_lws_sample_target(outObj, reinterpret_cast<::manager::CameraLwsSlot*>(slot),
                                 static_cast<std::int32_t>(cell::kernel::ZeroPoint));
        const int32_t res60 =
            ::kernel::ps2mem::ps2ptr<const ::manager::SCameraLwsAnimationParam>(static_cast<uint32_t>(res))
                ->interestBaseSpace;
        camera_lws_finalize_rotquat(outObj->interestPos, outObj->sampledInterestPos, res, outObj->baseSpaceParentObj1,
                                    res60, zeroPoint);
        return 1;
    }
    return 0;
}

// Exact port of get_motion_data_camera_lws_animation (PREVIEW MANAGER 0x402DAC60):
// UPGRADED: mods -- get_motion_data_camera_lws_animation is hookable
inline int32_t get_motion_data_camera_lws_animation(int32_t animSlot) {
    AOM_MOD_HOOK(get_motion_data_camera_lws_animation, animSlot);
    return (animSlot == 0)
               ? 0
               : ::kernel::ps2mem::ps2ptr<::manager::CameraLwsSlot>(static_cast<std::uint32_t>(animSlot))->motionData;
}

inline int32_t boot_camera_lws_animation(float startFrame, int32_t resObj, int32_t geoSrc, int32_t cbPC, int32_t cbArg,
                                         int32_t cbX);

// Exact port of boot_camera_lws_animation_by_script (RETAIL MANAGER 0x402E90E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DAEA8 -- also stages f12 = 0.0, the start frame boot now reads
// UPGRADED: mods -- boot_camera_lws_animation_by_script is hookable
// UNRECOVERABLE: the RETURN TYPE.  The exit is a tail `j`, which forwards the callee's v0
// unconditionally, so a `void` source function and an `int32_t` one compile to BYTE-IDENTICAL
// PS2 code here -- the disassembly cannot separate them.  Kept `void`, AS A CHOICE, on two
// tie-breakers: the existing host declaration was void, and the only in-tree call site
// (initCameraFromHandle) discards the result -- as does the
// binary, where 0x401CFED4's `jal get_camera_obj` overwrites v0 before anything reads it.
// (The question exists at all only because the other two PS2 sites are themselves TAIL calls,
// so they would forward whatever this returns outward; neither of those bodies sets v0 on its
// plain `jr ra` path -- 0x401C6D60 -- which is weak evidence for void, not proof.)
inline void boot_camera_lws_animation_by_script(int32_t resObj) {
    AOM_MOD_HOOK(boot_camera_lws_animation_by_script, resObj);
    boot_camera_lws_animation(
        0.0f,                                                              // f12
        resObj,                                                            // a0 -- forwarded unchanged
        static_cast<std::int32_t>(cell::manager::InitialGeometryPointer),  // a1 -- &InitialGeometryPointer
        0,                                                                 // a2 -- finish-callback PC   (4012aebc)
        0,                                                                 // a3 -- finish-callback arg  (4012aec4)
        0);                                                                // t0 -- finish-callback word (4012aec8)
}

// Exact port of end_camera_lws_animation (RETAIL MANAGER 0x402E9170)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DAF38 -- the retail slot also clears +0xB4
// UPGRADED: mods -- end_camera_lws_animation is hookable
inline int32_t end_camera_lws_animation(int32_t slot) {
    AOM_MOD_HOOK(end_camera_lws_animation, slot);
    if (static_cast<uint32_t>(slot) >= 10u)
        return 0;

    ::manager::CameraLwsSlot* const base = &::cameraLwsSlots()[static_cast<uint32_t>(slot)];

    // 4012af64..4012af80: if (slot[+0xA0] != 0) { pc = slot[+0xA4]; if (pc != 0) pc(slot[+0xA8]); }
    if (base->callback != 0) {
        const uint32_t cbPC = static_cast<uint32_t>(base->finishCallback);
        if (cbPC != 0) {
            aomcc_lws_execFinishCallback(cbPC, base->finishCallbackArg);
        }
    }

    base->paramID = 0;
    InitAnimationClass(reinterpret_cast<int32_t*>(&base->animationClass), 0);
    base->motionData = 0;
    base->geometryPointerReference = 0;
    // 4012af9c/a0/a4/a8: CopyGeometryPointer(s0+0x50, InitialGeometryPointer 0x40310B00).
    CopyGeometryPointer(&base->geometryPointer,
                        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(cell::manager::InitialGeometryPointer));
    base->effectTriggered = 0;
    base->callback = 0;
    // 4012afb0/b8/bc/c8: lq from ZeroPoint -> sq to slot+0x90.  ZeroPoint = {0,0,0,1}.
    std::memcpy(base->pos, static_cast<const void*>(::ZeroPoint), 16);
    base->finishCallback = 0;
    base->finishCallbackArg = 0;
    base->bootObj = 0;
    base->animationEnded = 0;
    return 1;
}

// Exact port of end_camera_lws_animation_by_paramID (RETAIL MANAGER 0x402E9230)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DAFF8 -- the retail slot also clears +0xB4
// UPGRADED: mods -- end_camera_lws_animation_by_paramID is hookable
inline int32_t end_camera_lws_animation_by_paramID(int32_t paramID) {
    AOM_MOD_HOOK(end_camera_lws_animation_by_paramID, paramID);
    // 4012affc/4012b00c lui v1,0x0001 / addiu s0,v1,26368 -- R_MIPS_HI16+LO16 sym_idx=5 sect=13
    // (NOBITS), addends 0x00010000 + 0x00006700 = section offset 0x16700.
    ::manager::CameraLwsSlot* slot = ::cameraLwsSlots();

    for (int32_t i = 0; i < 10; ++i, ++slot) {
        if (slot->paramID != paramID)
            continue;

        // 4012b034..4012b050
        if (slot->callback != 0) {
            const uint32_t cbPC = static_cast<uint32_t>(slot->finishCallback);
            if (cbPC != 0) {
                aomcc_lws_execFinishCallback(cbPC, slot->finishCallbackArg);
            }
        }

        slot->paramID = 0;
        // 4012b054/58/5c/60: the mtc1 zero,f12 is dropped, as at end_camera_lws_animation.
        InitAnimationClass(reinterpret_cast<int32_t*>(&slot->animationClass), 0);
        slot->motionData = 0;
        slot->geometryPointerReference = 0;
        CopyGeometryPointer(&slot->geometryPointer, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                                        cell::manager::InitialGeometryPointer));
        slot->effectTriggered = 0;
        std::memcpy(slot->pos, static_cast<const void*>(::ZeroPoint), 16);
        slot->callback = 0;
        slot->finishCallback = 0;
        slot->finishCallbackArg = 0;
        slot->bootObj = 0;
        slot->animationEnded = 0;
        return 1;
    }
    return 0;
}

// Exact port of init_camera_lws_animation_manager (RETAIL MANAGER 0x402E9300)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DB0C8 -- the retail slot also clears +0xB4
// UPGRADED: mods -- init_camera_lws_animation_manager is hookable
inline void init_camera_lws_animation_manager() {
    AOM_MOD_HOOK(init_camera_lws_animation_manager);
    // 4012b0cc/dc lui v1,0x0001 / addiu s0,v1,26368 -- HI16+LO16 sym_idx=5 sect=13 (NOBITS),
    // addends 0x00010000 + 0x00006700 = section offset 0x16700.
    ::manager::CameraLwsSlot* slot = ::cameraLwsSlots();

    for (int32_t i = 9; i >= 0; --i, ++slot) {
        slot->paramID = 0;
        InitAnimationClass(reinterpret_cast<int32_t*>(&slot->animationClass), 0);
        slot->motionData = 0;
        slot->geometryPointerReference = 0;
        CopyGeometryPointer(&slot->geometryPointer, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                                        cell::manager::InitialGeometryPointer));
        slot->callback = 0;
        std::memcpy(slot->pos, static_cast<const void*>(::ZeroPoint), 16);
        slot->finishCallback = 0;
        slot->finishCallbackArg = 0;
        slot->bootObj = 0;
        slot->animationEnded = 0;
        slot->effectTriggered = 0;
    }
}

// UNRECOVERABLE: PS2 EABI draws GPR and FP argument registers from INDEPENDENT pools, so the
// float's position among the three is not decidable from the instructions -- `f(float,int,int)`
// and `f(int,int,float)` compile to byte-identical PS2 code. The pools are NOT independent on
// x64, so the choice changes generated code and every call site must agree. Kept as the
// survivor spells it (float FIRST), because runtime.h already calls it that way.

// Exact port of add_camera_lws_animation_segment (PREVIEW MANAGER 0x402DB1E0):
// UPGRADED: mods -- add_camera_lws_animation_segment is hookable
//   Empty stub - returns immediately.
inline void add_camera_lws_animation_segment() {
    AOM_MOD_HOOK(add_camera_lws_animation_segment);
    // Empty: jr ra; nop
}

// Exact port of free_camera_lws_animation_segment (RETAIL MANAGER 0x402E9420)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402DB1E8 -- the retail LWS animation record is 0xC8 bytes
// UPGRADED: mods -- free_camera_lws_animation_segment is hookable
inline void free_camera_lws_animation_segment(int32_t segment) {
    AOM_MOD_HOOK(free_camera_lws_animation_segment, segment);
    if (segment == 0)
        return;
    int32_t count = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(segment))->count);
    if (count <= 0)
        return;
    int32_t entry = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(segment))->dataAdrs);
    for (int32_t i = count; i != 0; --i) {
        end_camera_lws_animation_by_paramID(entry);
        entry += 0xc8;
    }
}

// Exact port of get_boot_obj_camera_lws_animation (PREVIEW MANAGER 0x402dac80):
// UPGRADED: mods -- get_boot_obj_camera_lws_animation is hookable
inline int get_boot_obj_camera_lws_animation(int animData) {
    AOM_MOD_HOOK(get_boot_obj_camera_lws_animation, animData);
    return ::kernel::ps2mem::ps2ptr<::manager::CameraLwsSlot>(static_cast<std::uint32_t>(animData))->bootObj;
}

// Exact port of is_same_camera_lws_animation (PREVIEW MANAGER 0x402dae20) -- ALL 14 instructions.
// UPGRADED: mods -- is_same_camera_lws_animation is hookable
inline int is_same_camera_lws_animation(int slotIndex, int animPtr) {
    AOM_MOD_HOOK(is_same_camera_lws_animation, slotIndex, animPtr);
    if (static_cast<uint32_t>(slotIndex) >= 10u)
        return 0;  // 4012ae20/24 sltiu + beql
    if (animPtr == 0)
        return 0;                                                         // 4012ae2c
    const int32_t slotFirstWord = ::cameraLwsSlots()[slotIndex].paramID;  // 4012ae44
    return (slotFirstWord == animPtr) ? 1 : 0;                            // 4012ae48/4c/50
}

// Exact port of get_animation_class_camera_lws_animation (PREVIEW MANAGER 0x402DAC78): return obj + 4
// UPGRADED: mods -- get_animation_class_camera_lws_animation is hookable
inline int32_t get_animation_class_camera_lws_animation(int32_t obj) {
    AOM_MOD_HOOK(get_animation_class_camera_lws_animation, obj);
    return obj + static_cast<int32_t>(offsetof(::manager::CameraLwsSlot, animationClass));
}
