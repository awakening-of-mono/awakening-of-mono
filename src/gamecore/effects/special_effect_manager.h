#pragma once

#include <cstdint>
#include "../../kernel/kernel.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../manager/geometry/script_obj_def_struct.h"
#include "discharge_work_struct.h"
#include "../stage/slow_obj_def_struct.h"

// rule 4(b) seams for the effect template's code words; defined in link/link_bridges.h.
extern "C" void aomcc_specialEffect_execUpdate(std::uint32_t ps2CodeWord, std::int32_t obj);
extern "C" std::uint32_t aomcc_specialEffect_execSizeWord(std::uint32_t ps2CodeWord, std::int32_t tmpl);
extern "C" void aomcc_specialEffect_execInitWord(std::uint32_t ps2CodeWord, std::int32_t obj);

namespace kernel::platform {
inline bool& lodCrossfadeOn();
inline void lodXfadeArrive(std::uint32_t matBlock);
}

namespace gamecore {

// Forward declarations for initSlowObject / createSpecialEffectObj dependencies
extern int32_t DldSysUndefSymbol;
extern void isysAddGroupWithLinkParam(uint64_t obj, uint32_t linkParam, int p3, int p4);

// Exact port of updateSpecialEffectManager (RETAIL GAMECORE 0x40125480)
// UPGRADED: mods -- updateSpecialEffectManager is hookable
inline void updateSpecialEffectManager() {
    AOM_MOD_HOOK(updateSpecialEffectManager);
    // 0x40125480/8C: the group is gcGlobalVar + 0x300 = 0x4022C7F0.
    void* node = reinterpret_cast<void*>(static_cast<intptr_t>(::kernel::isysGroupForFirst(
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->specialEffectGroup)))));  // 0x40209300
    void* lastObj = nullptr;

    while (node != nullptr) {
        int* obj = reinterpret_cast<int*>(node);  // 40122040 lw s1,0(s0): folded into the host iterator
        lastObj = obj;

        // 40122048..50: jalr *(*(obj+0x1c)+0x10), a0 = obj.  The word is a PS2 code address.
        const std::uint32_t tmpl = static_cast<std::uint32_t>(obj[7]);
        aomcc_specialEffect_execUpdate(::kernel::ps2mem::ps2ptr<SpecialEffectDef>(tmpl)->updateFunc,
                                       static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(obj)));

        node = reinterpret_cast<void*>(
            static_cast<intptr_t>(::kernel::isysGroupForNext(static_cast<int32_t>(reinterpret_cast<uintptr_t>(node)))));
    }

    // If final object exists, call cleanup function (tail call in original)
    if (lastObj != nullptr) {
        ::kernel::isysGroupForExit(static_cast<int32_t>(reinterpret_cast<uintptr_t>(lastObj)));
    }
}

// Exact port of initSlowObject (RETAIL GAMECORE 0x40124FC8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40121B70 -- a 0x7C setup block (mode +0x3C, callbacks +0x60/+0x68/+0x6C) to CreateLayoutObjVU0Secure
// UPGRADED: lod_crossfade -- a far stand-in streamed in during play dithers in
// UPGRADED: mods -- initSlowObject is hookable
inline void initSlowObject(int objSheet) {
    AOM_MOD_HOOK(initSlowObject, objSheet);
    int remaining =
        static_cast<int>(::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(objSheet))->count);
    int slowDef = static_cast<int>(
        ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(objSheet))->dataAdrs);

    if (remaining <= 0) {
        return;
    }

    // Process each slow object in the list
    for (; remaining > 0; remaining--, slowDef += 0xc) {
        // Resolve first reference (object descriptor)
        uint32_t objRefWord = ::kernel::ps2mem::ps2ptr<SlowObjDef>(static_cast<uint32_t>(slowDef))->objRef.word;
        uint32_t objRelOffset = objRefWord & ::kernel::ps2mem::kBackRefOffsetMask;
        int defSheet = 0;

        if (objRelOffset != 0) {
            defSheet = *::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(slowDef + offsetof(SlowObjDef, objRef)) -
                                                      objRelOffset);
        }

        int layoutDef;
        if (defSheet != 0 && defSheet != DldSysUndefSymbol) {
            layoutDef = static_cast<int>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(defSheet))->dataAdrs +
                (objRefWord >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(defSheet))
                        ->type->recordSize);
        } else {
            layoutDef = 0;
        }

        // Resolve second reference (nested object)
        uint32_t modelRefWord =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutObjDef>(static_cast<uint32_t>(layoutDef))->modelRef;
        uint32_t modelRelOffset = modelRefWord & ::kernel::ps2mem::kBackRefOffsetMask;

        int modelSheet;
        if (modelRelOffset != 0) {
            modelSheet = *::kernel::ps2mem::ps2ptr<int>(
                static_cast<uint32_t>(layoutDef + static_cast<int>(offsetof(::manager::LayoutObjDef, modelRef))) -
                modelRelOffset);
        } else {
            modelSheet = 0;
        }

        int modelRecord;
        if (modelSheet != 0 && modelSheet != DldSysUndefSymbol) {
            modelRecord = static_cast<int>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(modelSheet))->dataAdrs +
                (modelRefWord >> ::kernel::ps2mem::kBackRefIndexShift & ::kernel::ps2mem::kBackRefIndexMask) *
                    ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(modelSheet))
                        ->type->recordSize);
        } else {
            modelRecord = 0;
        }

        // Get object data pointer at +0x08
        int modelResource = static_cast<int>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutObjSheetRec>(static_cast<uint32_t>(modelRecord))->resource);
        if (modelResource == 0) {
            continue;
        }

        static thread_local const std::uintptr_t s_taskData = ::kernel::ps2mem::createPartition(0x80, 0x10);
        ::manager::LayoutObjCreateParam* const taskData =
            reinterpret_cast<::manager::LayoutObjCreateParam*>(s_taskData);
        std::memset(taskData, 0, 0x7C);
        taskData->matrixFlags = 6;
        taskData->name = static_cast<std::int32_t>(cell::gamecore::strSlowmodelLayout);  // "SLOWMODEL layout"
        taskData->nodeCount = 1;
        taskData->model = modelResource;
        taskData->dispFunc = static_cast<std::int32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::DispLayoutObjModel));
        taskData->clipFunc = static_cast<std::int32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::ClipLayoutObjModel));
        taskData->calcLightFunc = static_cast<std::int32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::CalcLightLayoutObj));

        const int32_t taskHandle = ::manager::CreateLayoutObjVU0Secure(static_cast<int32_t>(::kernel::rootPtn), 0,
                                                                       static_cast<int32_t>(s_taskData));
        if (taskHandle != 0) {
            isysAddGroupWithLinkParam(static_cast<uint32_t>(taskHandle),
                                      static_cast<int>(cell::gamecore::slowObjectGroup), 0, 0);
            if (::kernel::platform::lodCrossfadeOn())
                ::kernel::platform::lodXfadeArrive(
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(taskHandle)))
                        ->dispBlock.addr);
        }
    }
}

// Exact port of createSpecialEffectObj (RETAIL GAMECORE 0x40125350)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40121EF8 -- a null base vector copies the offset vector whole (0x40125448 lq/sq)
// UPGRADED: mods -- createSpecialEffectObj is hookable
// charDef is loadObj's host init block: words 0/1 are the PS2 addresses of the base and offset vectors.
inline std::uintptr_t createSpecialEffectObj(std::uintptr_t obj, std::uintptr_t effectTemplate,
                                             const std::uint32_t* charDef) {
    AOM_MOD_HOOK(createSpecialEffectObj, obj, effectTemplate, charDef);
    int32_t templatePtr = static_cast<int32_t>(effectTemplate);

    // 40121f24..30: jalr the template's 4-byte size word, a0 = template, when it is non-zero.
    uint32_t subAllocSize = 0;
    const std::uint32_t sizeWord =
        ::kernel::ps2mem::ps2ptr<SpecialEffectDef>(static_cast<std::uint32_t>(templatePtr))->workSizeFunc;
    if (sizeWord != 0) {
        subAllocSize = aomcc_specialEffect_execSizeWord(sizeWord, templatePtr);
    }

    // Allocate main effect object: type 0x22, flags 0x40, size 0x33 + subAllocSize
    // 40121f4c `daddu t0,zero,zero` -- the fifth argument is a literal 0, not a callback.
    std::uintptr_t effectObj = static_cast<std::uintptr_t>(::kernel::_isysCreateObj(
        static_cast<int32_t>(obj), 0x22, 0x40, static_cast<int32_t>(subAllocSize) + 0x33, 0, 0x10));
    if (effectObj == 0) {
        return 0;
    }

    auto* objFields = reinterpret_cast<uint32_t*>(effectObj);

    // Store template pointer at +0x1c (field 7)
    objFields[7] = static_cast<uint32_t>(templatePtr);

    // Optional sub-allocation callback at template+0xc (init callback)
    if (subAllocSize == 0) {
        objFields[0xc] = 0;  // No sub-allocation
    } else {
        uint32_t subAlloc = static_cast<uint32_t>(
            reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(objFields[0], subAllocSize, 0x10u)));
        objFields[0xc] = subAlloc;
    }

    auto* objFloats = reinterpret_cast<float*>(effectObj);
    if (charDef[0] != 0) {  // 0x401253E8 beql v1,zero
        const float* pos0 = ::kernel::ps2mem::ps2ptr<const float>(charDef[0]);
        const float* pos1 = ::kernel::ps2mem::ps2ptr<const float>(charDef[1]);
        objFloats[8] = pos0[0] + pos1[0];
        objFloats[9] = pos0[1] + pos1[1];
        objFloats[10] = pos0[2] + pos1[2];
        objFloats[0xb] = 1.0f;
    } else {
        std::memcpy(&objFloats[8], ::kernel::ps2mem::ps2ptr<const float>(charDef[1]), 16);  // 0x40125448 lq / sq
    }

    // 40121f64 / 40121fe0: the template's 4-byte init word, jalr'd with a0 = the new object and
    // no null test.
    aomcc_specialEffect_execInitWord(
        ::kernel::ps2mem::ps2ptr<SpecialEffectDef>(static_cast<std::uint32_t>(templatePtr))->initFunc,
        static_cast<std::int32_t>(effectObj));

    return effectObj;
}

// Exact port of getSpecialEffectObjWork (PREVIEW GAMECORE 0x401220A8):
// UPGRADED: mods -- getSpecialEffectObjWork is hookable
static int getSpecialEffectObjWork(int objHandle) {
    AOM_MOD_HOOK(getSpecialEffectObjWork, objHandle);
    return ::kernel::ps2mem::ps2ptr<SpecialEffectObj>(static_cast<std::uint32_t>(objHandle))->work;
}

}  // namespace gamecore
