#pragma once
#include "../../kernel/memory/ps2_memory.h"
#include "../ios/isys_accessors.h"
#include "../../kernel/isys/xff_import_backend.h"  // importedRecordField
#include "../../kernel/math/ios_math_constants.h"
#include "geometry_work_block_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"
#include "../effects/discharge_work_struct.h"

#include <cstdint>
#include <cstring>

namespace gamecore {

extern std::uintptr_t getEditWorkInitData(std::uint32_t obj);

inline int32_t AI_UpdateVelocity(float target, float rate, float* current);  // ai/ai_acceleration_direction.h

// Exact port of updateTimedWorkBlock (RETAIL GAMECORE 0x40152090)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014D230 -- fields +0x114/+0x48.., timer at +0x30, +0x2C eased by AI_UpdateVelocity
// UPGRADED: mods -- updateTimedWorkBlock is hookable
inline void updateTimedWorkBlock(uint8_t* nodeCountField, uint8_t* node) {
    AOM_MOD_HOOK(updateTimedWorkBlock, nodeCountField, node);
    // Both callers pass &sys->nodeCount.
    SpecialEffectSysWork* const sys =
        reinterpret_cast<SpecialEffectSysWork*>(nodeCountField - offsetof(SpecialEffectSysWork, nodeCount));
    SpecialEffectNode* const rec = reinterpret_cast<SpecialEffectNode*>(node);
    if (rec->active == 0) {
        return;
    }

    const SpecialEffectParticle* const state =
        ::kernel::ps2mem::ps2ptr<SpecialEffectParticle>(static_cast<std::uint32_t>(rec->particle));
    auto geomOf = [state]() { return ::kernel::ps2mem::ps2ptr<SpecialEffectEditData>(state->owner->editData.addr); };
    SpecialEffectEditData* geom = geomOf();
    float* const dt = &gcGlobal()->animeDelta;  // gcGlobalVar+0x190

    const float zero = 0.0f;
    const float one = 1.0f;
    const float invHalf = ::vu0::ps2_div(0.5f, geom->nodeLifetime);
    const float firstSample = AI_GetInterRatio(state->randomFactor, zero, one, one - invHalf, one + invHalf);

    geom = geomOf();
    const float current = rec->age;
    const float scale48 = geom->nodeLifetime * firstSample;
    const float scale4c = geom->nodeFadeInTime * firstSample;
    const float scale50 = geom->nodeFadeOutTime * firstSample;

    if (scale48 < current) {
        ::vu0::store(rec->pos, ::vu0::VF00);
        rec->next = 0;
        rec->scaleSpeed = zero;
        rec->active = 0;
        rec->alpha = zero;
        rec->scale = zero;
        rec->age = zero;
        rec->next = sys->freeNode;
        sys->freeNode = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(node));
    } else {
        const float low = scale48 - scale50;
        if (low < current) {
            rec->alpha = AI_GetInterRatio(current, low, scale48, geom->nodePeakAlpha, zero);
        } else if (scale4c < current) {
            rec->alpha = geom->nodePeakAlpha;
        } else {
            rec->alpha = AI_GetInterRatio(current, zero, scale4c, zero, geom->nodePeakAlpha);
        }
    }

    if (rec->active != 0) {
        geom = geomOf();
        float* const speed = &rec->scaleSpeed;
        AI_UpdateVelocity(geom->nodeScaleSpeed, geom->nodeScaleAccel, speed);
        rec->scale = rec->scale + *speed * *dt;
    }

    rec->age = rec->age + *dt;
}

// Exact port of initGeometryWorkBlock (RETAIL GAMECORE 0x40152220)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014D3C0 -- seven records, fields +0x40, new +0x130 quad and +0x150
// UPGRADED: mods -- initGeometryWorkBlock is hookable
inline void initGeometryWorkBlock(uint32_t* sysWords, std::uintptr_t effectObjAddr) {
    AOM_MOD_HOOK(initGeometryWorkBlock, sysWords, effectObjAddr);
    using ::kernel::ps2mem::ps2ptr;
    const SpecialEffectObj* const obj = reinterpret_cast<const SpecialEffectObj*>(effectObjAddr);
    auto* src = reinterpret_cast<SpecialEffectDef*>(static_cast<std::uintptr_t>(obj->def.addr));
    uint32_t resolvedAddr = 0;
    {
        const uint32_t ref = obj->def.addr + static_cast<uint32_t>(offsetof(SpecialEffectDef, groupRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            resolvedAddr = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    uint32_t* const resolved = ps2ptr<uint32_t>(resolvedAddr);
    uint32_t aux = static_cast<uint32_t>(getEditWorkInitData(src->editWorkDef));

    SpecialEffectSysWork* const sys = reinterpret_cast<SpecialEffectSysWork*>(sysWords);
    sys->entryCount = 0;
    for (int i = 0; i < 7; ++i) {  // sqc2 vf0 (0,0,0,1), then +16/+20 zeroed
        GeometryWorkSample* const rec = &sys->entries10[i];
        rec->pos[0] = 0.0f;
        rec->pos[1] = 0.0f;
        rec->pos[2] = 0.0f;
        rec->pos[3] = 1.0f;
        rec->strength = 0.0f;
        rec->radius = 0.0f;
    }
    uint32_t count = src->circleMode == 0
                         ? static_cast<uint32_t>(src->gridColumns) * static_cast<uint32_t>(src->gridRows)
                         : static_cast<uint32_t>(src->circleCount);
    sys->particleCount = static_cast<int32_t>(count);
    uint32_t countHeader = 0;
    {
        const uint32_t ref = resolvedAddr;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            countHeader = ps2ptr<::kernel::SheetHeader>(base)->count;
    }
    sys->groupCount = static_cast<int32_t>(countHeader);
    sys->sizeMax = 1.5f;
    sys->sizeMin = 0.5f;
    std::memcpy(&sys->leashRadius, &resolved[4], 4);
    sys->jitterStrength = 0x1.999998p-4f;  // 0x3DCCCCCC, not 0.1f
    sys->drag = 0.5f;
    sys->forceScale = 1.0f;
    sys->unused_130[0] = 0.0f;
    sys->unused_130[1] = 0.0f;
    sys->unused_130[2] = 0.0f;
    sys->unused_130[3] = 1.0f;  // sqc2 vf0 at +0x130
    sys->editData.addr = aux;
    sys->nodeCount = 0;
    sys->freeNode = 0;
    sys->nodeCount = static_cast<int32_t>(resolved[2]);
    sys->probeCursor = 0;
}

// Exact port of sampleGeometryPositions (RETAIL GAMECORE 0x401523D0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014D560 -- up to seven samples (slti 7)
// UPGRADED: mods -- sampleGeometryPositions is hookable
inline void sampleGeometryPositions(std::uintptr_t effectObjAddr, int32_t* outBuf, std::uintptr_t particleAddr) {
    AOM_MOD_HOOK(sampleGeometryPositions, effectObjAddr, outBuf, particleAddr);
    using ::kernel::ps2mem::ps2ptr;
    uint32_t geom = 0;
    {
        const uint32_t ref = reinterpret_cast<const SpecialEffectObj*>(effectObjAddr)->def.addr +
                             static_cast<uint32_t>(offsetof(SpecialEffectDef, groupRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            geom = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                   tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    uint32_t listAddr = 0;
    {
        const uint32_t ref = geom + 0xcu;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            listAddr = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int32_t count = 0;
    if (listAddr != 0u) {
        uint32_t listCount = 0;
        {
            const uint32_t ref = geom + 0xcu;
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                listCount = ps2ptr<::kernel::SheetHeader>(base)->count;
        }
        count = static_cast<int32_t>(listCount);
    }
    uint32_t* list = ps2ptr<uint32_t>(listAddr);

    int32_t found = 0;
    int32_t* out = outBuf + 4;
    if (count < 1) {
        *outBuf = 0;
        return;
    }

    while (count-- != 0) {
        uint32_t target = 0;
        {
            const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(list));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                target = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                         tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        // 0x401525A0: gcGlobalVar+0x2A8, the BASE of the 4-byte-stride group table this indexes.
        std::uintptr_t obj = ::gamecore::SCRGetFirstObj(
            list[1] * 4 + static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->charClassGroup0)));
        uint8_t tmp[16]{};
        int32_t sample[4] = {};
        if (obj != 0 && target != 0 && found < 7) {
            ::manager::GetMotionNodeQuaternionPos(reinterpret_cast<float*>(tmp), reinterpret_cast<float*>(sample),
                                                  reinterpret_cast<uint8_t*>(obj),
                                                  ps2ptr<::manager::SkelFocusDef>(target)->focusNode, 1);
            if (list[4] != 0 ||
                *reinterpret_cast<float*>(&sample[1]) <=
                    reinterpret_cast<const ::gamecore::SpecialEffectParticle*>(particleAddr)->pos[1] + 0.049999997f) {
                ++found;
                out[0] = sample[0];
                out[1] = sample[1];
                out[2] = sample[2];
                out[3] = sample[3];
                out[4] = list[2];
                out[5] = list[3];
                out += 8;
            }
        }
        list += 5;
    }
    *outBuf = found;
}

}  // namespace gamecore
