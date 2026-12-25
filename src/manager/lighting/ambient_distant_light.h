#pragma once
#include "../geometry/layout_class_struct.h"
#include "light_col_man_struct.h"
#include "../animation/object_animation_frame_struct.h"
#include "ambient_light_struct.h"

#include <cstdint>
#include "../../kernel/kernel.h"  // iosCalcFColorToBrightness (KERNEL 0x40011B98)

extern "C" inline void initGlobalLightConsistencyWork(int32_t lightClass);

namespace manager {

// Exact port of SetColorParamAmbientLight (PREVIEW MANAGER 0x40276218):
// UPGRADED: mods -- SetColorParamAmbientLight is hookable
inline void SetColorParamAmbientLight(uint8_t* lightObj, const float* colorParams) {
    AOM_MOD_HOOK(SetColorParamAmbientLight, lightObj, colorParams);
    ::manager::GlobalLightClass* const glc = reinterpret_cast<::manager::GlobalLightClass*>(lightObj);
    // Copy vec4 color to offset 0x100
    std::memcpy(glc->ambientColor, colorParams, 16);
    // Copy single param from colorParams[9] to offset 0x12c
    float param9;
    std::memcpy(&param9, &colorParams[9], 4);
    std::memcpy(reinterpret_cast<uint8_t*>(&glc->ambientIntensity), &param9, 4);
    float len = ::kernel::iosCalcFColorToBrightness(glc->ambientColor);
    std::memcpy(reinterpret_cast<uint8_t*>(&glc->ambientBrightness), &len, 4);
    // Scaled value = abs(param9) * length
    float absParam9 = param9 < 0.0f ? -param9 : param9;
    float scaled = absParam9 * len;
    std::memcpy(reinterpret_cast<uint8_t*>(&glc->ambientBrightnessWeight), &scaled, 4);
}

// Exact port of UpdateGlobalLightAmbient (PREVIEW MANAGER 0x40276390):
// UPGRADED: mods -- UpdateGlobalLightAmbient is hookable
inline void UpdateGlobalLightAmbient(uint8_t* lightObj, const uint8_t* animData) {
    AOM_MOD_HOOK(UpdateGlobalLightAmbient, lightObj, animData);
    ::manager::GlobalLightClass* const glc = reinterpret_cast<::manager::GlobalLightClass*>(lightObj);
    const auto& key = reinterpret_cast<const ::manager::ObjectAnimationFrame*>(animData)->globalLightAmbient;
    std::memcpy(glc->ambientColor, key.color, 16);
    std::memcpy(reinterpret_cast<uint8_t*>(&glc->ambientIntensity), &key.intensity, 4);
    float len = ::kernel::iosCalcFColorToBrightness(glc->ambientColor);
    std::memcpy(reinterpret_cast<uint8_t*>(&glc->ambientBrightness), &len, 4);
    float param;
    std::memcpy(&param, reinterpret_cast<uint8_t*>(&glc->ambientIntensity), 4);
    float absParam = param < 0.0f ? -param : param;
    float scaled = absParam * len;
    std::memcpy(reinterpret_cast<uint8_t*>(&glc->ambientBrightnessWeight), &scaled, 4);
}

// Exact port of UpdateGlobalLightDistant (PREVIEW MANAGER 0x402763f8):
// UPGRADED: mods -- UpdateGlobalLightDistant is hookable
inline void UpdateGlobalLightDistant(int32_t* lightArray, const uint8_t* animData) {
    AOM_MOD_HOOK(UpdateGlobalLightDistant, lightArray, animData);
    ::manager::GlobalLightClass* const glc = reinterpret_cast<::manager::GlobalLightClass*>(lightArray);
    const auto& key = reinterpret_cast<const ::manager::ObjectAnimationFrame*>(animData)->globalLightDistant;
    const int32_t targetIdx = key.slotId;
    ::manager::GlobalLightSlot* slot = &glc->slots[0];
    if (static_cast<int32_t>(slot->slotId) != targetIdx) {
        slot = nullptr;
        for (int32_t i = 1; i < 3; i++) {
            if (static_cast<int32_t>(glc->slots[i].slotId) == targetIdx) {
                slot = &glc->slots[i];
                break;
            }
        }
    }
    // With no match the binary writes these fields at PS2 address 0 (s0 = 0) and still takes the
    // tail call; the host keeps page 0 zero, so it skips the writes only.
    if (slot == nullptr) {
        ::initGlobalLightConsistencyWork(static_cast<int32_t>(reinterpret_cast<uintptr_t>(lightArray)));
        return;
    }

    std::memcpy(slot->quaternion, key.quaternion, 16);
    slot->intensity = 1.0f;

    const float intensity = key.intensity;
    slot->color[0] = key.color[0] * intensity;
    slot->color[1] = key.color[1] * intensity;
    slot->color[2] = key.color[2] * intensity;

    float len = ::kernel::iosCalcFColorToBrightness(slot->color);
    slot->brightness = len;
    float scale = slot->intensity;
    float scaled = len * scale;
    if (scaled < 0.0f)
        scaled = -scaled;
    slot->brightnessWeight = scaled;

    // 400c64d8 j (tail call), R_MIPS_26 sect=1 truetarget=0x402755F0 -- symtab-absent,
    // ported as initGlobalLightConsistencyWork.  a0 is the ORIGINAL lightArray (400c64c8 daddu a0,s1,zero),
    // not the matched slot.
    ::initGlobalLightConsistencyWork(static_cast<int32_t>(reinterpret_cast<uintptr_t>(lightArray)));
}

// Exact port of IsEnvelopeGlobalLightType (PREVIEW MANAGER 0x40276200)
// UPGRADED: mods -- IsEnvelopeGlobalLightType is hookable
inline bool IsEnvelopeGlobalLightType(uint8_t* lightClass) {
    AOM_MOD_HOOK(IsEnvelopeGlobalLightType, lightClass);
    ::manager::GlobalLightClass* const glc = reinterpret_cast<::manager::GlobalLightClass*>(lightClass);
    return (glc->flags & kGlobalLightEnvelope) != 0;
}

// Exact port of IsEnvelopeDistantLightType (PREVIEW MANAGER 0x402764E0)
// UPGRADED: mods -- IsEnvelopeDistantLightType is hookable
//   The slot whose signed byte at +0x30 equals *(anim+0x24); with no match t0 stays 0 and the
//   flag word is read from PS2 address 0x2C (400c652c `lw v0,44(t0)`).
inline bool IsEnvelopeDistantLightType(uint8_t* lightClass, const uint8_t* animData) {
    AOM_MOD_HOOK(IsEnvelopeDistantLightType, lightClass, animData);
    ::manager::GlobalLightClass* const glc = reinterpret_cast<::manager::GlobalLightClass*>(lightClass);
    const int32_t want = reinterpret_cast<const ::manager::ObjectAnimationFrame*>(animData)->globalLightDistant.slotId;
    uint32_t slot = 0;
    for (int32_t i = 0; i < 3; ++i) {
        if (static_cast<int32_t>(glc->slots[i].slotId) == want) {
            slot = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&glc->slots[i]));
            break;
        }
    }
    return (::kernel::ps2mem::ps2ptr<::manager::GlobalLightSlot>(slot)->flags & kGlobalLightSlotEnvelope) != 0;
}

// Exact port of globalLightCalcLightNum (PREVIEW MANAGER 0x40276540):
// UPGRADED: mods -- globalLightCalcLightNum is hookable
inline int32_t globalLightCalcLightNum(uint8_t* param1, int32_t stageId) {
    AOM_MOD_HOOK(globalLightCalcLightNum, param1, stageId);
    ::manager::GlobalLightClass* const glc = reinterpret_cast<::manager::GlobalLightClass*>(param1);
    int32_t category = 4;

    if (stageId == 0x19) {
        category = 3;
        int32_t counter = glc->distantLightNum;  // lw v0,288(a0): not +0x124, which it overwrites
        glc->flags |= kGlobalLightAmbient;
        glc->lightNum = counter + 1;
        return category;
    }

    if (stageId != 0x1a) {
        return 4;
    }

    int32_t lightIndex = glc->distantLightNum;

    if (lightIndex == 1) {
        category = 1;
        glc->flags |= kGlobalLightDistant1;
    } else if (lightIndex < 2) {
        if (lightIndex == 0) {
            category = 0;
            glc->flags |= kGlobalLightDistant0;
        }
    } else if (lightIndex == 2) {
        category = 2;
        glc->flags |= kGlobalLightDistant2;
    }

    if (category == 4) {
        return 4;
    }

    int32_t counter = glc->lightNum;
    glc->distantLightNum = lightIndex + 1;
    glc->lightNum = counter + 1;

    return category;
}

// Exact port of CalcColorParamDistantLight (PREVIEW MANAGER 0x40276618):
// UPGRADED: mods -- CalcColorParamDistantLight is hookable
inline void CalcColorParamDistantLight(uint8_t* lightWork) {
    AOM_MOD_HOOK(CalcColorParamDistantLight, lightWork);
    ::manager::GlobalLightSlot* const slot = reinterpret_cast<::manager::GlobalLightSlot*>(lightWork);
    const float* color = reinterpret_cast<const float*>(&slot->color);
    float brightness = ::kernel::iosCalcFColorToBrightness(color);
    slot->brightness = brightness;
    float coeff = slot->intensity;
    float result = coeff * brightness;
    if (result < 0.0f)
        result = -result;
    slot->brightnessWeight = result;
}

// Exact port of CalcColorParamAmbientLight (PREVIEW MANAGER 0x40276660):
// UPGRADED: mods -- CalcColorParamAmbientLight is hookable
inline void CalcColorParamAmbientLight(uint8_t* lightWork) {
    AOM_MOD_HOOK(CalcColorParamAmbientLight, lightWork);
    ::manager::GlobalLightClass* const glc = reinterpret_cast<::manager::GlobalLightClass*>(lightWork);
    const float* color = reinterpret_cast<const float*>(&glc->ambientColor);
    float brightness = ::kernel::iosCalcFColorToBrightness(color);
    glc->ambientBrightness = brightness;
    float coeff = glc->ambientIntensity;
    if (coeff < 0.0f) {
        coeff = -coeff;
    }
    glc->ambientBrightnessWeight = coeff * brightness;
}

// Exact port of GlobalLightCalcOutSideParam (PREVIEW MANAGER 0x40276130):
// UPGRADED: mods -- GlobalLightCalcOutSideParam is hookable
inline void GlobalLightCalcOutSideParam(int32_t light) {
    AOM_MOD_HOOK(GlobalLightCalcOutSideParam, light);
    ::manager::GlobalLightClass* const lp =
        ::kernel::ps2mem::ps2ptr<::manager::GlobalLightClass>(static_cast<std::uint32_t>(light));
    // Find max of range bounds at +0xF0, +0xF4, +0xF8
    float r0 = lp->outRange[0], r1 = lp->outRange[1], r2 = lp->outRange[2];
    float maxR = r0;
    if (r1 > maxR)
        maxR = r1;
    if (r2 > maxR)
        maxR = r2;

    // Distance = sqrt(dot3(range, range))
    float distSq =
        lp->outRange[0] * lp->outRange[0] + lp->outRange[1] * lp->outRange[1] + lp->outRange[2] * lp->outRange[2];
    lp->rangeLength = ::vu0::ps2_sqrt(distSq);
    lp->rangeSq = maxR * maxR * 3.0f;  // maxR squared * 3 (from dot3 of {maxR,maxR,maxR})
}

int InitLayoutObj(int32_t obj, int32_t params);  // 0x4026e3f0

// Exact port of InitLightObj (RETAIL MANAGER 0x4027ED58)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402769E8 -- retail light setup block (tail at +0x7C, vectors at +0x80/+0x90)
// UPGRADED: mods -- InitLightObj is hookable
inline int InitLightObj(uint8_t* obj, uint8_t* lightParams) {
    AOM_MOD_HOOK(InitLightObj, obj, lightParams);
    InitLayoutObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
                  static_cast<int32_t>(reinterpret_cast<uintptr_t>(lightParams)));

    uint8_t objType = reinterpret_cast<const ::kernel::IsysObj*>(obj)->type;
    uint8_t* target = obj + 0x20;

    // If object type is not 0x13, null the target pointer
    if (objType != ::kernel::kLightObj) {
        target = nullptr;
    }

    if (target != nullptr) {
        const LightObjCreateParam* const setup = reinterpret_cast<const LightObjCreateParam*>(lightParams);
        LightObjParams* const lp = &reinterpret_cast<LightObj*>(obj)->params1E0;
        lp->unused_00 = setup->unused_7C;
        std::memcpy(lp->unused_10, setup->unused_80, 16);  // lq/sq vec4
        std::memcpy(lp->unused_20, setup->unused_90, 16);  // lq/sq vec4
        lp->unused_30 = setup->unused_A0;
        lp->unused_34 = setup->unused_A4;
    }

    return 1;  // Always returns 1
}

// Exact port of GetGlobalLightClass (PREVIEW MANAGER 0x40276080):
// UPGRADED: mods -- GetGlobalLightClass is hookable
inline GlobalLightClass* GetGlobalLightClass(int objPtr) {
    AOM_MOD_HOOK(GetGlobalLightClass, objPtr);
    const uint32_t o = static_cast<uint32_t>(objPtr);
    return ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kGlobalLightObj
               ? &::kernel::ps2mem::ps2ptr<GlobalLightObj>(o)->globalLight20
               : nullptr;
}

// Exact port of deleteGlobalLightObj (PREVIEW MANAGER 0x402760A0): FAITHFUL EMPTY — the binary is
// UPGRADED: mods -- deleteGlobalLightObj is hookable
inline void deleteGlobalLightObj() {
    AOM_MOD_HOOK(deleteGlobalLightObj);
}

// Exact port of GetLightClass (PREVIEW MANAGER 0x40276940):
// UPGRADED: mods -- GetLightClass is hookable
inline ::manager::LayoutClass* GetLightClass(uint8_t* obj) {
    AOM_MOD_HOOK(GetLightClass, obj);
    uint8_t* const o = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<uintptr_t>(obj));
    return reinterpret_cast<const ::kernel::IsysObj*>(o)->type == ::kernel::kLightObj
               ? &reinterpret_cast<::manager::LightObj*>(o)->layout20
               : nullptr;  // 40276950 xor / movn v0,zero,v1
}

// Exact port of GetAmbientLightClass (PREVIEW MANAGER 0x40276A58)
// UPGRADED: mods -- GetAmbientLightClass is hookable
int GetAmbientLightClass(int objPtr) {
    AOM_MOD_HOOK(GetAmbientLightClass, objPtr);
    // `lbu v1,8(v0)` is unconditional and runs for objPtr == 0 too, where the PS2 reads mapped
    // low RAM.  Spelled through ps2ptr so the host does the same: a RAW *(char*)8 would still
    // fault -- only ps2ptr routes [0,0x10000) into the zero-filled shadow.
    if (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(objPtr))->type !=
        ::kernel::kAmbientLightObj)
        return 0;
    return objPtr + static_cast<int>(offsetof(::manager::AmbientLightObj, ambientLight1C));
}

// Exact port of UpdateGlobalLightInRange (PREVIEW MANAGER 0x40276280):
// UPGRADED: mods -- UpdateGlobalLightInRange is hookable
inline void UpdateGlobalLightInRange(uint8_t* lightObj, const uint8_t* animData) {
    AOM_MOD_HOOK(UpdateGlobalLightInRange, lightObj, animData);
    ::manager::GlobalLightClass* const glc = reinterpret_cast<::manager::GlobalLightClass*>(lightObj);
    const float* src = reinterpret_cast<const ::manager::ObjectAnimationFrame*>(animData)->globalLightInRange.inRange;
    float* dst = reinterpret_cast<float*>(&glc->inRange);
    dst[0] = src[0] * 0.5f;
    dst[1] = src[1] * 0.5f;
    dst[2] = src[2] * 0.5f;
    dst[3] = src[3] * 0.5f;
}

}  // namespace manager

#include "../geometry/geometry_pointer.h"
// === end transitional wrapper ===
