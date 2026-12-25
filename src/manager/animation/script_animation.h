#include "../geometry/layout_class_struct.h"
#include "../geometry/skel_obj_def_struct.h"
#include "../motion/anim_obj_def_struct.h"
void* CreateScriptAnimationSequence(uint8_t* seqParams);  // 0x40283f88

float rintf(float);

// Exact port of SetScriptAnimationGlobalBaseInfo (PREVIEW MANAGER 0x40287C88)
// UPGRADED: mods -- SetScriptAnimationGlobalBaseInfo is hookable
inline void SetScriptAnimationGlobalBaseInfo(const uint8_t* src) {
    AOM_MOD_HOOK(SetScriptAnimationGlobalBaseInfo, src);
    std::memcpy(reinterpret_cast<uint8_t*>(::info()), src, 44);
}

// Exact port of GetScriptAnimationGlobalBaseInfo (PREVIEW MANAGER 0x40287CF0).
// UPGRADED: mods -- GetScriptAnimationGlobalBaseInfo is hookable
inline int32_t GetScriptAnimationGlobalBaseInfo() {
    AOM_MOD_HOOK(GetScriptAnimationGlobalBaseInfo);
    // sect6 (.data) base 0x40309A80 + addend 0x6DD0.
    return cell::manager::info;
}

// Exact port of GetScriptAnimationWindParam (PREVIEW MANAGER 0x40287D00)
// UPGRADED: mods -- GetScriptAnimationWindParam is hookable
inline int32_t GetScriptAnimationWindParam(::manager::ScriptAnimationWindParam* outParams,
                                           const ::manager::ScriptAnimationWindGeometryPointer* subObjData) {
    AOM_MOD_HOOK(GetScriptAnimationWindParam, outParams, subObjData);
    namespace pm = ::kernel::ps2mem;
    outParams->unused_00 = static_cast<int32_t>(*pm::ps2ptr<int8_t>(subObjData->unused_00.addr));
    reinterpret_cast<int32_t&>(outParams->strength) = *pm::ps2ptr<int32_t>(subObjData->strengthPtr.addr);  // float bits
    outParams->innerRadius = *pm::ps2ptr<float>(subObjData->innerSizePtr.addr) * 0.5f;
    outParams->outerRadius = *pm::ps2ptr<float>(subObjData->outerSizePtr.addr) * 0.5f;
    ::manager::GeometryPointer* const geoPtr = const_cast<::manager::GeometryPointer*>(&subObjData->geometryPointer);
    GetGeometryPointerQuaternion(outParams->quaternion, geoPtr);
    GetGeometryPointerPosition(outParams->position, geoPtr);
    int32_t objHandle = ::manager::GetGeometryPointerObject(geoPtr);
    ::manager::LayoutClass* const layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objHandle)))));
    std::memcpy(outParams->scale, layoutClass->scale,
                16);  // lq/sq
    return outParams->unused_00;
}

// Exact port of CopyScriptAnimationWindGeometryPointer (PREVIEW MANAGER 0x40287DF0):
// UPGRADED: mods -- CopyScriptAnimationWindGeometryPointer is hookable
inline void CopyScriptAnimationWindGeometryPointer(void* dst, const void* src) {
    AOM_MOD_HOOK(CopyScriptAnimationWindGeometryPointer, dst, src);
    std::memcpy(dst, src, 80);
}

// Exact port of GetScriptAnimationClass (PREVIEW MANAGER 0x40287E50):
// UPGRADED: mods -- GetScriptAnimationClass is hookable
inline ScriptAnimationClass* GetScriptAnimationClass(uint8_t* obj) {
    AOM_MOD_HOOK(GetScriptAnimationClass, obj);
    uint8_t* const o = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<uintptr_t>(obj));
    if (reinterpret_cast<const ::kernel::IsysObj*>(o)->type != ::kernel::kScriptAnimationObj)
        return nullptr;
    return &reinterpret_cast<ScriptAnimationObj*>(o)->scriptAnimation20;
}

// Exact port of SetScriptAnimationSinglePlay (RETAIL MANAGER 0x40290138)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40287E70 -- script-anim sequence block offsets
// UPGRADED: mods -- SetScriptAnimationSinglePlay is hookable
inline int32_t SetScriptAnimationSinglePlay(int32_t sequenceRec) {
    AOM_MOD_HOOK(SetScriptAnimationSinglePlay, sequenceRec);
    extern int32_t PlayScriptAnimationSequence(int32_t animObj, int32_t workArg, int32_t startFrame, int32_t mode);

    int32_t animObj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
        CreateScriptAnimationSequence(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(sequenceRec)))));
    if (animObj != 0) {
        int32_t workArg =
            ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationSequenceRec>(static_cast<std::uint32_t>(sequenceRec))
                ->playWorkArg;
        PlayScriptAnimationSequence(animObj, workArg, -1, 3);
    }
    return animObj;
}

// Exact port of SetScriptAnimationObjGeometryOverrideCallBackFunc (RETAIL MANAGER 0x40290188)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40287EC0 -- script-anim class offsets
// UPGRADED: mods -- SetScriptAnimationObjGeometryOverrideCallBackFunc is hookable
inline int32_t SetScriptAnimationObjGeometryOverrideCallBackFunc(int32_t obj, int32_t func, int32_t arg) {
    AOM_MOD_HOOK(SetScriptAnimationObjGeometryOverrideCallBackFunc, obj, func, arg);
    int32_t classBase = obj + 0x20;
    if (::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type !=
        ::kernel::kScriptAnimationObj) {
        classBase = 0;
    }
    ScriptAnimationClass* const cls =
        ::kernel::ps2mem::ps2ptr<ScriptAnimationClass>(static_cast<std::uint32_t>(classBase));
    if (cls->geometryOverrideCallBackFunc == 0) {
        cls->geometryOverrideCallBackArg = arg;
        cls->geometryOverrideCallBackFunc = func;
        return 1;
    }
    return 0;
}

// Exact port of SetScriptAnimationObjChildEntryGroup (RETAIL MANAGER 0x402901C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40287EF8 -- script-anim class offsets
inline void SetScriptAnimationObjChildEntryGroup(int objPtr, int group) {
    const std::uint32_t o = static_cast<std::uint32_t>(objPtr);
    if (::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(o)->type == ::kernel::kScriptAnimationObj)
        ::kernel::ps2mem::ps2ptr<ScriptAnimationObj>(o)->scriptAnimation20.childEntryGroup = group;
}

// Exact port of GetScriptAnimationObjChildObjWithName (RETAIL MANAGER 0x40290E70)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40288BA8 -- same code; the name is the node record +4 pointer
// UPGRADED: mods -- GetScriptAnimationObjChildObjWithName is hookable
inline int32_t GetScriptAnimationObjChildObjWithName(int32_t obj, const char* name) {
    AOM_MOD_HOOK(GetScriptAnimationObjChildObjWithName, obj, name);
    const std::uint32_t o = static_cast<std::uint32_t>(obj);
    if (::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(o)->type != ::kernel::kScriptAnimationObj)
        return 0;
    const ::manager::ScriptAnimationClass* const animClassObj =
        &::kernel::ps2mem::ps2ptr<const ::manager::ScriptAnimationObj>(o)->scriptAnimation20;
    const ::manager::AnimationDefClass* const subHeader = ::kernel::ps2mem::ps2ptr<const ::manager::AnimationDefClass>(
        static_cast<std::uint32_t>(animClassObj->animDefClass));  // 400d8bf0 lw s2,808(s3)
    for (int i = 0; i < static_cast<int32_t>(subHeader->elementCount); i++) {
        const ::manager::AnimObjResource* const resource = ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjResource>(
            static_cast<std::uint32_t>(animClassObj->resource));
        const ::manager::AnimObjResourceNode* const node =
            ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjResourceNode>(resource->nodeRecs) + i;
        if (std::strcmp(::kernel::ps2mem::ps2ptr<const char>(node->name), name) == 0) {
            return ::kernel::ps2mem::ps2ptr<const ::manager::ScriptAnimationChildEntry>(
                       static_cast<std::uint32_t>(animClassObj->entryObjs))[i]
                .childObj;
        }
    }
    return 0;
}

bool EntryJudgeVolumeClassObjectGroup(uint8_t* volClass, int32_t groupId, int64_t obj);

inline bool EntryJudgeVolumeClassObjectGroup(uint8_t* volClass, int32_t groupId, int64_t obj);
// Exact port of EntryScriptAnimationObjJudgeVolumeGroup (RETAIL MANAGER 0x402911A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40288ED8 -- same code; reads go through ps2ptr
// UPGRADED: mods -- EntryScriptAnimationObjJudgeVolumeGroup is hookable
// The binary tests neither the work block nor its animation class: an object whose class failed to
// build (cc+0x328 = 0) reads its entry count from low RAM, which is 0.
inline void EntryScriptAnimationObjJudgeVolumeGroup(int32_t obj, uint8_t* volumeGroup) {
    AOM_MOD_HOOK(EntryScriptAnimationObjJudgeVolumeGroup, obj, volumeGroup);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t objW = static_cast<uint32_t>(obj);
    const ::manager::ScriptAnimationClass* const cls =
        ps2ptr<::kernel::IsysObj>(objW)->type == ::kernel::kScriptAnimationObj
            ? &ps2ptr<const ::manager::ScriptAnimationObj>(objW)->scriptAnimation20
            : ps2ptr<const ::manager::ScriptAnimationClass>(0u);
    const ::manager::AnimationDefClass* const animClass =
        ps2ptr<const ::manager::AnimationDefClass>(static_cast<uint32_t>(cls->animDefClass));
    const int32_t entryCount = static_cast<int32_t>(animClass->elementCount);
    uint32_t entry = animClass->elements;
    for (int32_t i = 0; i < entryCount; ++i, entry += 0xcu) {
        const int32_t active = ps2ptr<const ::manager::ScriptAnimationChildEntry>(
                                   static_cast<uint32_t>(cls->entryObjs) + static_cast<uint32_t>(i) * 8u)
                                   ->childObj;
        if (active == 0)
            continue;
        const ::manager::AnimationDefElement* const rec = ps2ptr<const ::manager::AnimationDefElement>(entry);
        const int32_t type = rec->trackType;
        if (type == 0x2c || type == 0x2e)
            EntryJudgeVolumeClassObjectGroup(volumeGroup, rec->param - 1, active);
    }
}

void SetJudgeVolumeInfo(int32_t* volumeInfo, int32_t type, const uint32_t* posQ, const uint32_t* dirQ,
                        const uint32_t* dimQ, const uint32_t* q20, const uint32_t* q30, float shapeParam0,
                        float shapeParam1, float shapeParam2);

int32_t CheckPositionInsideOfJudgeVolumeInfo(uint8_t* volumeInfo, const float* position);

// Exact port of ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject (PREVIEW MANAGER 0x40288FA0)
// UPGRADED: mods -- ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject is hookable
inline int32_t ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject(int32_t* resultBuf, int32_t obj,
                                                                        const float* position) {
    AOM_MOD_HOOK(ScriptAnimationObjCheckPositionInsideOfJudgeVolumeObject, resultBuf, obj, position);
    uint8_t* const lcRaw = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));  // jal @0x400D8FB8

    // 0x400D8FC4 `movz s0,sp,s0` -- a null out-buffer is replaced by this frame's own
    // 96-byte local region (sp+0..95), so the callee below always has somewhere to write.
    alignas(16) uint8_t localBuf[96];
    if (resultBuf == nullptr)
        resultBuf = reinterpret_cast<int32_t*>(localBuf);

    if (lcRaw == 0)
        return 0;  // beq v1,zero @0x400D8FD4
    ::manager::LayoutClass* const lc = reinterpret_cast<::manager::LayoutClass*>(reinterpret_cast<uintptr_t>(lcRaw));

    SetJudgeVolumeInfo(  // jal @0x400D8FF4
        resultBuf,       // a0
        // +0x134/+0x138/+0x13c are 4-byte PS2 pointer fields (`lw`); a zero one reads the
        // low-RAM shadow, as the PS2 reads page 0.
        *::kernel::ps2mem::ps2ptr<int32_t>(lc->prevPosPtr.addr),     // a1 = **(lc+0x138)
        ::kernel::ps2mem::ps2ptr<const uint32_t>(lc->posPtr.addr),   // a2
        ::kernel::ps2mem::ps2ptr<const uint32_t>(lc->quatPtr.addr),  // a3
        reinterpret_cast<const uint32_t*>(&lc->scale[0]),            // t0
        reinterpret_cast<const uint32_t*>(&lc->parentLocalPos[0]),   // t1
        reinterpret_cast<const uint32_t*>(&lc->parentLocalQuat[0]),  // t2
        lc->rootPos[1],                                              // f12, lwc1 @0x400D8FF0
        lc->rootPos[0],                                              // f13, lwc1 @0x400D8FF8
        lc->rootPos[2]);                                             // f14, lwc1 @0x400D8FE0

    return CheckPositionInsideOfJudgeVolumeInfo(  // jal @0x400D9000, v0 returned
        reinterpret_cast<uint8_t*>(resultBuf), position);
}

// Exact port of ScriptAnimationObjOfJudgeVolumeObject (PREVIEW MANAGER 0x40289020)
// UPGRADED: mods -- ScriptAnimationObjOfJudgeVolumeObject is hookable
inline int32_t ScriptAnimationObjOfJudgeVolumeObject(int32_t* volumeOut, int32_t obj) {
    AOM_MOD_HOOK(ScriptAnimationObjOfJudgeVolumeObject, volumeOut, obj);
    uint8_t* const lcRaw = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));  // jal @0x40289030
    if (lcRaw == 0)
        return 0;  // beq @0x40289048
    ::manager::LayoutClass* const lc = reinterpret_cast<::manager::LayoutClass*>(reinterpret_cast<uintptr_t>(lcRaw));
    // 0x400D9058 `lw a1,0(v0)` is unguarded: a zero +0x138 reads page 0, as in the sibling above.
    SetJudgeVolumeInfo(  // jal @0x40289068
        volumeOut,
        *::kernel::ps2mem::ps2ptr<int32_t>(lc->prevPosPtr.addr),     // a1 = **(lc+0x138)
        ::kernel::ps2mem::ps2ptr<const uint32_t>(lc->posPtr.addr),   // a2
        ::kernel::ps2mem::ps2ptr<const uint32_t>(lc->quatPtr.addr),  // a3
        reinterpret_cast<const uint32_t*>(&lc->scale[0]),            // t0
        reinterpret_cast<const uint32_t*>(&lc->parentLocalPos[0]),   // t1
        reinterpret_cast<const uint32_t*>(&lc->parentLocalQuat[0]),  // t2
        lc->rootPos[1],                                              // f12
        lc->rootPos[0],                                              // f13
        lc->rootPos[2]);                                             // f14
    return 1;                                                        // li v0,1 @0x40289070
}

extern "C" void aomcc_scriptAnim_execSubObjCallback(std::uint32_t ps2CodeWord, std::int32_t subObj,
                                                    std::int32_t param);  // link_bridges.h

// Exact port of GetScriptAnimationSubObjectWithTypeFiltering (PREVIEW MANAGER 0x40289088):
// UPGRADED: mods -- GetScriptAnimationSubObjectWithTypeFiltering is hookable
inline void GetScriptAnimationSubObjectWithTypeFiltering(int32_t obj, int32_t filterType, uint32_t callbackWord,
                                                         int32_t callbackParam) {
    AOM_MOD_HOOK(GetScriptAnimationSubObjectWithTypeFiltering, obj, filterType, callbackWord, callbackParam);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t o = static_cast<uint32_t>(obj);
    const ::manager::ScriptAnimationClass* const cls =
        (ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptAnimationObj)
            ? &ps2ptr<::manager::ScriptAnimationObj>(o)->scriptAnimation20
            : ps2ptr<const ::manager::ScriptAnimationClass>(0u);
    const ::manager::AnimationDefClass* const subHeader =
        ps2ptr<const ::manager::AnimationDefClass>(static_cast<uint32_t>(cls->animDefClass));  // 400d90cc
    uint32_t subObjCursor = static_cast<uint32_t>(cls->entryObjs);                             // s2
    int32_t n = static_cast<int32_t>(subHeader->elementCount) - 1;                             // s0
    uint32_t typeCursor = subHeader->elements;                                                 // s1
    while (n != -1) {
        if (filterType < 0 || ps2ptr<const ::manager::AnimationDefElement>(typeCursor)->trackType == filterType) {
            const int32_t subObj = ps2ptr<const ::manager::ScriptAnimationChildEntry>(subObjCursor)->childObj;
            if (subObj != 0) {
                aomcc_scriptAnim_execSubObjCallback(callbackWord, subObj, callbackParam);
            }
        }
        --n;
        typeCursor += 12u;
        subObjCursor += 8u;
    }
}

// Exact port of SetScariptAnimationObjMotSyncSlotId (RETAIL MANAGER 0x40291410)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40289148 -- script-anim class offsets
inline void SetScariptAnimationObjMotSyncSlotId(int objPtr, int slotId) {
    uint32_t classAddr = static_cast<uint32_t>(objPtr);
    const uint8_t tag = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(classAddr)->type;  // lbu v0,8(a0)
    classAddr += 0x20;
    if ((tag ^ ::kernel::kScriptAnimationObj) != 0)
        classAddr = 0;  // movn a0,zero,v0
    ::kernel::ps2mem::ps2ptr<ScriptAnimationClass>(classAddr)->motSyncSlotId = slotId;
}

// Exact port of DeleteAllActiveScriptAnimationObj (RETAIL MANAGER 0x402915D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40289320 -- script-anim class offsets; deletes only when the def's +0x16 bit 0 is set
// UPGRADED: mods -- DeleteAllActiveScriptAnimationObj is hookable
inline void DeleteAllActiveScriptAnimationObj() {
    AOM_MOD_HOOK(DeleteAllActiveScriptAnimationObj);
    const int32_t activeAnimGroup = *reinterpret_cast<const volatile int32_t*>(&::info()->activeAnimGroup);
    // Host isys seam: ForFirst/ForNext return the object, so `lw s1,0(s0)` is an identity.
    int32_t obj = ::kernel::isysGroupForFirst(activeAnimGroup);
    int32_t last = 0;  // s1
    while (obj != 0) {
        last = obj;
        // movz picks obj+0x20 for a type-0x0D object, else 0 -- the reads below then go through
        // page 0, as on the console.
        const ::manager::ScriptAnimationClass* const cls =
            (::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<uint32_t>(obj))->type ==
             ::kernel::kScriptAnimationObj)
                ? &::kernel::ps2mem::ps2ptr<const ::manager::ScriptAnimationObj>(static_cast<uint32_t>(obj))
                       ->scriptAnimation20
                : ::kernel::ps2mem::ps2ptr<const ::manager::ScriptAnimationClass>(0u);
        const int8_t animState = cls->playMode;
        if (animState >= 3 && (animState < 5 || animState == 6) &&
            (::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationObjDef>(static_cast<uint32_t>(cls->animDefSegElement))
                 ->segFlagsHi &
             1) != 0) {
            const uint32_t flagPtr = static_cast<uint32_t>(cls->notifyPtr);
            if (flagPtr != 0) {
                *::kernel::ps2mem::ps2ptr<uint32_t>(flagPtr) = 1;
            }
            ::kernel::isysRequestDeleteObj(last);
        }
        obj = ::kernel::isysGroupForNext(obj);
    }
    // The walk is closed on the last object visited.
    if (last != 0) {
        ::kernel::isysGroupForExit(last);
    }
}

// Exact port of init_texture_animation_parameter (PREVIEW MANAGER 0x402b9dc0):
// UPGRADED: mods -- init_texture_animation_parameter is hookable
inline void init_texture_animation_parameter(int32_t work) {
    AOM_MOD_HOOK(init_texture_animation_parameter, work);
    ::manager::ParticleEffectLod* const lod =
        ::kernel::ps2mem::ps2ptr<::manager::ParticleEffectLod>(static_cast<std::uint32_t>(work));
    int32_t total = lod->cellColumns * lod->cellRows;
    lod->cellTotal = total;
    if (total < 2) {
        reinterpret_cast<int32_t&>(lod->cellHeightUV) = 0x3f800000;
        reinterpret_cast<int32_t&>(lod->cellTotalF) = 0x3f800000;
        reinterpret_cast<int32_t&>(lod->cellColumnsF) = 0x3f800000;
        reinterpret_cast<int32_t&>(lod->cellWidthUV) = 0x3f800000;
        return;
    }
    float cols = static_cast<float>(lod->cellColumns);
    lod->cellColumnsF = cols;
    lod->cellTotalF = static_cast<float>(total);
    lod->cellWidthUV = ::vu0::ps2_div(1.0f, cols);
    lod->cellHeightUV = ::vu0::ps2_div(1.0f, static_cast<float>(lod->cellRows));
}

extern "C" uint32_t* GetAnimationEffectDefByName(int32_t param1, uint32_t param2);  // 0x402DFC30

// Exact port of GetAnimationFogDefByName (PREVIEW MANAGER 0x402DFE20):
// UPGRADED: mods -- GetAnimationFogDefByName is hookable
inline int32_t GetAnimationFogDefByName(const uint32_t* nmoPtr, const char* name) {
    AOM_MOD_HOOK(GetAnimationFogDefByName, nmoPtr, name);
    uint32_t entry = *nmoPtr;
    uint32_t nmoOffset = entry & ::kernel::ps2mem::kBackRefOffsetMask;
    uintptr_t nmoBase =
        (nmoOffset != 0)
            ? static_cast<uintptr_t>(*reinterpret_cast<const int32_t*>(reinterpret_cast<uintptr_t>(nmoPtr) - nmoOffset))
            : 0;
    if (nmoBase == 0)
        return 0;
    const ::kernel::SheetHeader* const sheet = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(nmoBase);
    int32_t count = static_cast<int32_t>(sheet->count);
    const int32_t* dataBase = ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(sheet->dataAdrs));
    for (int i = 0; i < count; i++) {
        if (std::strcmp(::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(dataBase[i * 2])), name) == 0)
            return static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&dataBase[i * 2]));
    }
    return 0;
}

// Exact port of GetScriptAnimationObjResourcePlayTime (RETAIL MANAGER 0x402916E0)
// UPGRADED: mods -- GetScriptAnimationObjResourcePlayTime is hookable
inline float GetScriptAnimationObjResourcePlayTime(void* obj) {
    AOM_MOD_HOOK(GetScriptAnimationObjResourcePlayTime, obj);
    // Check object type at +0x08
    uint8_t objType = reinterpret_cast<const ::kernel::IsysObj*>(reinterpret_cast<uintptr_t>(obj))->type;

    // Get script animation class at +0x20 if type is 0x0d (13)
    ::manager::ScriptAnimationClass* animClass = nullptr;
    if (objType == ::kernel::kScriptAnimationObj) {
        animClass =
            &reinterpret_cast<::manager::ScriptAnimationObj*>(reinterpret_cast<uintptr_t>(obj))->scriptAnimation20;
    }

    if (animClass == nullptr) {
        return 1.0f;  // default
    }

    // 402916f8 `lw a0,820(a0)` -- 4 bytes.
    const ::manager::AnimObjResource* const resource =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjResource>(static_cast<uint32_t>(animClass->resource));

    uint32_t flags = resource->stretchRatioBits;

    // Extract bits 20-31 (top 12 bits)
    uint32_t topBits = flags >> 20;

    float frameRate = 1.0f;  // default

    if (topBits != 0) {
        // Convert to signed int (sign extend if negative)
        int32_t signedBits = static_cast<int32_t>(topBits << 20) >> 20;  // sign extend

        if (signedBits < 0) {
            // Handle negative case: shift right by 1, preserve low bit
            uint32_t shifted = (topBits >> 1) | (topBits & 1);
            frameRate = static_cast<float>(shifted) * 2.0f;
        } else {
            frameRate = static_cast<float>(signedBits);
        }

        // Multiply by constant 0x3980 = 0.00006103515625 (1/16384)
        frameRate *= 0.00006103515625f;
    }

    int16_t frameCount = resource->frameCount;

    // Calculate duration: (frameCount - 1) * (1/60) / frameRate
    // 0x3d088888 ≈ 0.0333333 (1/30)
    float duration = ::vu0::ps2_div(static_cast<float>(frameCount - 1) * 0.033333335f, frameRate);

    return duration;
}

// Exact port of ExecScriptAnimationObjClothGeometry (RETAIL MANAGER 0x40291780)
// UPGRADED: mods -- ExecScriptAnimationObjClothGeometry is hookable
inline void ExecScriptAnimationObjClothGeometry(void* obj, float param1, float param2) {
    AOM_MOD_HOOK(ExecScriptAnimationObjClothGeometry, obj, param1, param2);
    // Check object type at +0x08
    uint8_t objType = reinterpret_cast<const ::kernel::IsysObj*>(reinterpret_cast<uintptr_t>(obj))->type;

    // Get script animation class at +0x20 if type is 0x0d (13)
    const ::manager::ScriptAnimationClass* animClass = nullptr;
    if (objType == ::kernel::kScriptAnimationObj) {
        animClass = &reinterpret_cast<const ::manager::ScriptAnimationObj*>(reinterpret_cast<uintptr_t>(obj))
                         ->scriptAnimation20;
    }

    if (animClass == nullptr) {
        return;
    }

    int count = animClass->clothCount;

    if (count == 0) {
        return;
    }

    // 402917c4 `lw s2,852(s0)` -- 4 bytes, and the array it points at is stepped by
    // `addiu s2,s2,4` (0x402917D8) with `lw s0,0(s2)` (0x402917D4), so its ELEMENTS are
    // 4 bytes too.  A host `void**` was 8 wide on both counts.
    uint32_t clothArray = static_cast<uint32_t>(animClass->clothWork);

    if (count == 0) {
        return;
    }

    // Loop over cloth objects
    for (int i = 0; i < count; i++) {
        void* clothObj = reinterpret_cast<void*>(static_cast<uintptr_t>(*::kernel::ps2mem::ps2ptr<uint32_t>(
            static_cast<std::uint32_t>(static_cast<uintptr_t>(clothArray) + i * 4))));

        // Get object data
        int32_t clothObjInt = static_cast<int32_t>(reinterpret_cast<uintptr_t>(clothObj));
        ::manager::LayoutClass* objData =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(clothObjInt)));

        // Process object at +0x30
        float windVec[4];
        std::memcpy(windVec, objData->velocity, 16);
        GetLayoutClassWindGeometry(objData, windVec);

        // Execute cloth simulation
        GetClothDynamics(clothObjInt, param1, param2, 1, 0);
    }
}

// Exact port of checkAnimationEventsInRange (RETAIL MANAGER 0x40233928)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40230088 -- the three overlap tests include their start frame
// UPGRADED: mods -- checkAnimationEventsInRange is hookable
inline int32_t checkAnimationEventsInRange(float curFrame, float prevFrame, uint8_t* outFlags, int32_t format,
                                           void** rangeDataRef) {
    AOM_MOD_HOOK(checkAnimationEventsInRange, curFrame, prevFrame, outFlags, format, rangeDataRef);
    uint32_t* rangeData =
        reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(*reinterpret_cast<const uint32_t*>(rangeDataRef)));
    if (rangeData == nullptr) {
        return -1;
    }

    if (format == 1) {
        // ushort format
        outFlags[2] = 0;
        outFlags[1] = 0;
        outFlags[0] = 0;
        int32_t hitFrame = -1;

        uint16_t* data = reinterpret_cast<uint16_t*>(rangeData);
        uint16_t length = data[1];  // at offset +2

        if (length == 0) {
            return -1;
        }

        uint16_t start = data[0];
        while (true) {
            float fStart = static_cast<float>(start);
            int32_t end = static_cast<int32_t>(start) + static_cast<int32_t>(length);

            // Check if start is in range
            if (fStart < curFrame && prevFrame <= fStart) {
                outFlags[0] = 1;
            }

            float fEnd = static_cast<float>(end);
            if (fEnd < curFrame) {
                if (prevFrame <= fEnd) {
                    outFlags[2] = 1;
                }
                start = data[0];
            } else {
                start = data[0];
            }

            fStart = static_cast<float>(start);
            if (prevFrame <= fStart && fEnd <= curFrame) {
                outFlags[1] = 1;
                start = data[0];
                fStart = static_cast<float>(start);
                hitFrame = end;
            }

            if (fStart <= prevFrame && prevFrame <= fEnd) {
                outFlags[1] = 1;
                hitFrame = static_cast<int32_t>(prevFrame);
                start = data[0];
            }

            fStart = static_cast<float>(start);
            if (fStart <= curFrame && curFrame <= fEnd) {
                outFlags[1] = 1;
                hitFrame = static_cast<int32_t>(curFrame);
                fStart = static_cast<float>(data[0]);
            }

            if (curFrame < fStart || data[3] == 0) {
                break;
            }
            start = data[2];
            data += 2;  // advance to next pair
            length = data[1];
        }
        return hitFrame;
    } else if (format < 2) {
        if (format == 0) {
            // byte format
            outFlags[2] = 0;
            outFlags[1] = 0;
            outFlags[0] = 0;
            int32_t hitFrame = -1;

            uint8_t* bdata = reinterpret_cast<uint8_t*>(rangeData);
            uint8_t length = bdata[1];

            if (length == 0) {
                return -1;
            }

            uint8_t start = bdata[0];
            while (true) {
                float fStart = static_cast<float>(start);
                int32_t end = static_cast<int32_t>(start) + static_cast<int32_t>(length);

                if (fStart < curFrame && prevFrame <= fStart) {
                    outFlags[0] = 1;
                }

                float fEnd = static_cast<float>(end);
                if (fEnd < curFrame) {
                    if (prevFrame <= fEnd) {
                        outFlags[2] = 1;
                    }
                    start = bdata[0];
                } else {
                    start = bdata[0];
                }

                fStart = static_cast<float>(start);
                if (prevFrame <= fStart && fEnd <= curFrame) {
                    outFlags[1] = 1;
                    start = bdata[0];
                    fStart = static_cast<float>(start);
                    hitFrame = end;
                }

                if (fStart <= prevFrame && prevFrame <= fEnd) {
                    outFlags[1] = 1;
                    hitFrame = static_cast<int32_t>(prevFrame);
                    start = bdata[0];
                }

                fStart = static_cast<float>(start);
                if (fStart <= curFrame && curFrame <= fEnd) {
                    outFlags[1] = 1;
                    hitFrame = static_cast<int32_t>(curFrame);
                    fStart = static_cast<float>(bdata[0]);
                }

                if (curFrame < fStart) {
                    break;
                }
                if (bdata[3] == 0) {
                    return hitFrame;
                }
                start = bdata[2];
                bdata += 2;  // advance to next pair
                length = bdata[1];
            }
            return hitFrame;
        }
    } else if (format == 2) {
        // uint format
        outFlags[2] = 0;
        outFlags[1] = 0;
        outFlags[0] = 0;
        uint32_t length = rangeData[1];
        int32_t hitFrame = -1;

        while (true) {
            if (length == 0) {
                return hitFrame;
            }
            uint32_t start = rangeData[0];
            if (static_cast<float>(start) < curFrame && prevFrame <= static_cast<float>(start)) {
                outFlags[0] = 1;
            }

            float fEnd = static_cast<float>(static_cast<int32_t>(start + length));
            uint32_t startVal;
            if (fEnd < curFrame) {
                if (prevFrame <= fEnd) {
                    outFlags[2] = 1;
                }
                startVal = rangeData[0];
            } else {
                startVal = rangeData[0];
            }

            if (prevFrame <= static_cast<float>(startVal) && fEnd <= curFrame) {
                outFlags[1] = 1;
                startVal = rangeData[0];
                hitFrame = static_cast<int32_t>(start + length);
            }

            if (static_cast<float>(startVal) <= prevFrame && prevFrame <= fEnd) {
                outFlags[1] = 1;
                hitFrame = static_cast<int32_t>(prevFrame);
                startVal = rangeData[0];
            }

            if (static_cast<float>(startVal) <= curFrame && curFrame <= fEnd) {
                outFlags[1] = 1;
                hitFrame = static_cast<int32_t>(curFrame);
                startVal = rangeData[0];
            }

            if (curFrame < static_cast<float>(startVal)) {
                break;
            }
            length = rangeData[3];
            rangeData += 2;  // advance to next pair
        }
        return hitFrame;
    }

    return -1;
}

void buildAnimBindingTable(int32_t*, uint32_t*);

inline void buildAnimBindingTable(int32_t*, uint32_t*);
// Exact port of CreateAnimationDefObj (PREVIEW MANAGER 0x4023c458):
// UPGRADED: mods -- CreateAnimationDefObj is hookable
inline uint64_t CreateAnimationDefObj(uint64_t partition, int32_t extraDataSize, int32_t* animObjDef) {
    AOM_MOD_HOOK(CreateAnimationDefObj, partition, extraDataSize, animObjDef);
    // animObjDef[0]: AnimObjDef::resourceObj (initAnimDefSegOneElement's pair)
    int32_t temp =
        ::kernel::ps2mem::ps2ptr<::manager::AnimObjResource>(
            ::kernel::ps2mem::ps2ptr<::manager::AnimObjModule>(static_cast<std::uint32_t>(*animObjDef))->resource)
            ->nodeCount;
    int32_t groupId = (temp * 3) * 4 + extraDataSize + 67;  // temp*3*4 = temp*12

    uint64_t createdObj = static_cast<uint64_t>(static_cast<uint32_t>(::kernel::_isysCreateObj(
        static_cast<int32_t>(partition), ::kernel::kAnimationDefObj, 0x38, groupId,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::animationDefObjDestructorNop), 0x10)));
    buildAnimBindingTable(animObjDef, reinterpret_cast<uint32_t*>(createdObj));
    return createdObj;
}

// Exact port of animationDefObjDestructorNop (PREVIEW MANAGER 0x4023C4E0)
// Name invented: not in the binary
// The destructor CreateAnimationDefObj hands _isysCreateObj.
inline void animationDefObjDestructorNop(int32_t /*obj*/) {}

// Exact port of initSkelObjResource (PREVIEW MANAGER 0x4027e198)
// UPGRADED: mods -- initSkelObjResource is hookable
inline int32_t initSkelObjResource(uint32_t* refAddr) {
    AOM_MOD_HOOK(initSkelObjResource, refAddr);
    if (refAddr == nullptr) {  // 400ce198
        return 0;
    }
    const uint32_t packedRef = *refAddr;  // 400ce1a0
    const uint32_t offset = packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
    uint32_t obj = 0;
    if (offset != 0) {
        obj = *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(refAddr) - offset);  // 400ce1bc lw a0,0(a0)
    }
    extern int32_t DldSysUndefSymbol;  // the DldSysUndefSymbol word (400ce1d0 lw v1,12180(v0))
    uint32_t element = 0;
    if (obj != 0 && obj != static_cast<uint32_t>(DldSysUndefSymbol)) {  // 400ce1c4 / 400ce1d4
        const ::kernel::SheetHeader* const sheet = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(obj);
        element = sheet->dataAdrs +
                  ((packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                      sheet->type->recordSize;
    }
    return static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<const ::manager::SkelObjDef>(element)->skeletonResource);  // 400ce1f8
}

// Exact port of GetSkeletonFocusNode (PREVIEW MANAGER 0x4027e438):
// UPGRADED: mods -- GetSkeletonFocusNode is hookable
inline int32_t GetSkeletonFocusNode(uint32_t* refAddr) {
    AOM_MOD_HOOK(GetSkeletonFocusNode, refAddr);
    uint32_t packedRef = *refAddr;
    uint32_t offset = packedRef & ::kernel::ps2mem::kBackRefOffsetMask;

    uint32_t objAddr = 0;
    if (offset != 0) {
        objAddr =
            *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(refAddr) - offset);  // DEREF: *(refAddr - offset)
    }

    // Null / sentinel guard: 0x400ce46c `lw v1,12180(v0)`, the DldSysUndefSymbol word.
    int32_t dataPtr = 0;
    extern int32_t DldSysUndefSymbol;
    uint32_t sentinel = static_cast<uint32_t>(DldSysUndefSymbol);
    if (objAddr != 0 && objAddr != sentinel) {
        // Extract index from bits 18-29
        uint32_t index = (packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;

        const ::kernel::SheetHeader* const sheet = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(objAddr);

        // Calculate indexed data pointer
        dataPtr = static_cast<int32_t>(sheet->dataAdrs) +
                  static_cast<int32_t>(index) * static_cast<int32_t>(sheet->type->recordSize);
    }

    // Tail call to GetSkeletonFocusNodeDirect: returns *(dataPtr+8), or -1 if dataPtr==0
    return GetSkeletonFocusNodeDirect(dataPtr);
}

// Exact port of initDispObjResource (PREVIEW MANAGER 0x4027E208)
// UPGRADED: mods -- initDispObjResource is hookable
inline int32_t initDispObjResource(uint32_t* refAddr) {
    AOM_MOD_HOOK(initDispObjResource, refAddr);
    uint32_t packedRef = *refAddr;                                       // 400ce208
    uint32_t offset = packedRef & ::kernel::ps2mem::kBackRefOffsetMask;  // 400ce214

    uint32_t objAddr = 0;
    if (offset != 0) {                                                                         // 400ce218
        objAddr = *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(refAddr) - offset);  // 400ce224 DEREF
    }

    int32_t dataPtr = 0;
    extern int32_t DldSysUndefSymbol;
    uint32_t sentinel = static_cast<uint32_t>(DldSysUndefSymbol);
    if (objAddr != 0 && objAddr != sentinel) {  // 400ce22c / 400ce238
        uint32_t index =
            (packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;  // 400ce23c/244
        const ::kernel::SheetHeader* const sheet = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(objAddr);
        dataPtr = static_cast<int32_t>(sheet->dataAdrs) +
                  static_cast<int32_t>(index) * static_cast<int32_t>(sheet->type->recordSize);
    }

    if (dataPtr == 0)
        return 0;  // 400ce264/268
    return ::kernel::ps2mem::ps2ptr<::kernel::SheetEntryLoadSlot>(static_cast<std::uint32_t>(dataPtr))
        ->result;  // 400ce26c: dispobj_def's load slot is at +0
}

// Exact port of initScriptAnimationObj (RETAIL MANAGER 0x40286848)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027e7c0 -- nine arguments (a0..t3 + one stack word), setup block and init info offsets
// UPGRADED: mods -- initScriptAnimationObj is hookable
inline int64_t initScriptAnimationObj(uint32_t linkGroup, uint32_t group, uint32_t entryFunc, int64_t partition,
                                      const uint32_t* scriptDef, uint32_t geo, const uint32_t* charDef,
                                      uint32_t loadMode, uint32_t keepAfterThreadEnd) {
    AOM_MOD_HOOK(initScriptAnimationObj, linkGroup, group, entryFunc, partition, scriptDef, geo, charDef, loadMode,
                 keepAfterThreadEnd);
    static thread_local std::uintptr_t s_defScratch = kernel::ps2mem::createPartition(0x1d0 + 0x40, 0x40);
    uint32_t* buf = reinterpret_cast<uint32_t*>(s_defScratch);
    std::memset(buf, 0, 0x1d0);
    uint32_t* p = buf;

    p[0x00 / 4] = scriptDef[0];  // uStack_100.0 = *scriptDef
    p[0x04 / 4] = 1;             // uStack_100.4 = 1
    // 0x08..0x20 = uStack_f8..uStack_dc = 0 (already memset 0)
    p[0x24 / 4] = charDef[8];  // uStack_d8
    p[0x28 / 4] = charDef[0];  // uStack_d4 = *charDef
    p[0x2c / 4] = charDef[1];  // uStack_d0
    p[0x30 / 4] = charDef[2];  // uStack_cc
    p[0x34 / 4] = charDef[3];  // uStack_c8
    p[0x38 / 4] = charDef[0xb];
    p[0x3c / 4] = charDef[0xd] | 7;
    p[0x40 / 4] = charDef[4];  // uStack_bc
    // 0x44 = uStack_b8 = 0 ; 0x48 = uStack_b4 = 0
    p[0x4c / 4] = charDef[5];  // uStack_b0
    p[0x50 / 4] = charDef[6];  // uStack_ac
    p[0x54 / 4] = charDef[9];
    // 0x58..0x70 = uStack_a4..uStack_8c = 0
    p[0x74 / 4] = charDef[0xa];
    // 0x78 = uStack_84 = 0
    p[0x7c / 4] = entryFunc;  // uStack_80
    // 0x80 = uStack_7c = 0
    p[0x84 / 4] = 0x1000;    // uStack_78
    p[0x88 / 4] = loadMode;  // uStack_74
    // 0x8c = uStack_70 = 0
    p[0x90 / 4] = keepAfterThreadEnd;  // uStack_6c
    p[0xa4 / 4] = linkGroup;
    p[0xa8 / 4] = group;
    p[0xac / 4] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(scriptDef));  // the def's dataPtr
    p[0xb0 / 4] = 1;
    p[0xb8 / 4] = geo;
    p[0xbc / 4] = 1;

    // 402869bc: CreateScriptAnimationObj(a3, 0, block); its v0 is returned unchanged.
    return CreateScriptAnimationObj(static_cast<uint64_t>(partition), 0,
                                    static_cast<uint64_t>(reinterpret_cast<uintptr_t>(buf)));
}
