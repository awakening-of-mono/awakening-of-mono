#pragma once

#include <cstdint>
#include <cstring>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "character_class_struct.h"

namespace manager {

inline int32_t GetMotionVersion(uint32_t* refAddr);                              // 0x40234D90
inline int GetMotionOptionNodePhysicalId(uint32_t* motionRef, uint64_t nodeId);  // 0x40234BF0, model/model.h
unsigned int GetMotionNbOptionNodes(unsigned int* motionRef);                    // 0x40234AA8

// Exact port of GetOptionNodePhysicalNodeId (PREVIEW MANAGER 0x402473A0)
// UPGRADED: mods -- GetOptionNodePhysicalNodeId is hookable
inline int32_t GetOptionNodePhysicalNodeId(int32_t skelPtr, int32_t motionResPtr, int32_t nodeParam) {
    AOM_MOD_HOOK(GetOptionNodePhysicalNodeId, skelPtr, motionResPtr, nodeParam);
    uint32_t* const chain = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(motionResPtr)));
    if (*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(skelPtr)) > 0 && GetMotionVersion(chain) >= 5) {
        return GetMotionOptionNodePhysicalId(chain, static_cast<uint64_t>(static_cast<int64_t>(nodeParam)));
    }
    if (nodeParam < static_cast<int32_t>(GetMotionNbOptionNodes(chain)))
        return nodeParam;
    return -1;
}

std::int64_t ClipCollisionDirectCallBackOneObj(unsigned char* outResult, float const* dirVec, float* rayStruct,
                                               unsigned long long layoutHandle, int cb1, int cb2, int cb3, int cbParam);

inline bool CheckLegalCollisionGP(const ::manager::GeometryPointer* collDB);
inline float GetGeometryPointerSurfaceSlopeDegree(::manager::GeometryPointer* gp);
inline void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* gp);
// Exact port of GetControlCheckStatusFromGP (PREVIEW MANAGER 0x4024A618):
// UPGRADED: mods -- GetControlCheckStatusFromGP is hookable
inline void GetControlCheckStatusFromGP(int32_t* out, int32_t geoPtr) {
    AOM_MOD_HOOK(GetControlCheckStatusFromGP, out, geoPtr);
    extern void GetGeometryPointerSurfaceAttribute(uint64_t* out, const ::manager::GeometryPointer* geo);  // 0x402AC9F8
    // GetGeometryPointerObject is declared at manager:: scope elsewhere in the TU; the one call
    // below (:100) is qualified, so no block-scope declaration is needed here.

    out[0] = 0;
    out[4] = 0;

    if (geoPtr == 0)
        return;

    if (CheckLegalCollisionGP(
            ::kernel::ps2mem::ps2ptr<const ::manager::GeometryPointer>(static_cast<uint32_t>(geoPtr)))) {
        alignas(16) uint64_t surfaceAttribute[2];  // sp+0x70: the callee can sq a whole quadword here
        GetGeometryPointerSurfaceAttribute(
            surfaceAttribute, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoPtr)));
        out[0] = 1;
        *reinterpret_cast<uint64_t*>(&out[2]) = surfaceAttribute[0];  // 4024a668 ld 112(sp) / 4024a678 sd 8(s1)
        float slopeDeg = GetGeometryPointerSurfaceSlopeDegree(
            ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoPtr)));
        std::memcpy(&out[1], &slopeDeg, sizeof(float));
    }

    if (::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoPtr))->state ==
        ::manager::kGeoPtrVariableXzSurf) {
        alignas(16) float startPos[4];  // sp+0x00
        GetGeometryPointerPosition(startPos,
                                   ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoPtr)));
        out[4] = 1;

        alignas(16) float rayStart[4];  // sp+0x60: the ray END (4009a6bc..c8)
        rayStart[0] = startPos[0];
        rayStart[1] = startPos[1] - 1000.0f;  // Start 1000 units below
        rayStart[2] = startPos[2];
        rayStart[3] = startPos[3];

        // GetGeometryPointerObject returns int32_t (PS2 int-as-pointer); widen to uint64_t for raycast flags.
        int32_t geoObjHandle = ::manager::GetGeometryPointerObject(
            ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoPtr)));
        alignas(16) uint8_t rayBuf[0x50];  // sp+0x10: the 80-byte hit record
        int64_t hitResult = ClipCollisionDirectCallBackOneObj(
            rayBuf, startPos, rayStart, static_cast<uint64_t>(static_cast<uint32_t>(geoObjHandle)), 0, 0, 0, 0);

        float groundHeight = rayStart[1];  // 4009a708 lwc1 100(sp)
        if (hitResult != 0) {
            std::memcpy(&groundHeight, rayBuf + 0x44, sizeof(float));  // 4009a700 lwc1 84(sp)
        }

        // Store float difference to temp to allow bit-cast to int32_t (PS2 float-as-int pattern).
        float heightDiff = startPos[1] - groundHeight;
        out[5] = *reinterpret_cast<int32_t*>(&heightDiff);
    }
}

// Exact port of CharaCtrlSearchControlChange (PREVIEW MANAGER 0x4024C7D8)
// UPGRADED: mods -- CharaCtrlSearchControlChange is hookable
inline int32_t CharaCtrlSearchControlChange(int32_t characterObj, int32_t controlTable) {
    AOM_MOD_HOOK(CharaCtrlSearchControlChange, characterObj, controlTable);
    using ::kernel::ps2mem::ps2ptr;
    extern int32_t DldSysUndefSymbol;
    if (controlTable == 0)
        return 0;  // 4009c7d8 beq a1,zero
    const ::kernel::SheetHeader* const table = ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(controlTable));
    const int32_t count = static_cast<int32_t>(table->count);
    if (count <= 0)
        return 0;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    uint32_t row = table->dataAdrs;
    for (int32_t i = 0; i < count; ++i, row += 0x10) {
        {
            const uint32_t ref = row + 8u;
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            uint32_t rowChara = 0;
            if (base != 0 && base != undef)
                rowChara = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            if (rowChara != static_cast<uint32_t>(characterObj))
                continue;  // bnel v0,t4
        }
        const uint32_t ref = row + 0x0Cu;  // 0x4009c85c..0x4009c8ac
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base == 0 || base == undef)
            return 0;
        return static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
    }
    return 0;  // 4009c8bc jr ra ; v0 = 0
}

inline void processCharaCtrlMailAndMotion(int32_t, int32_t, int32_t, int32_t, float);

// Exact port of CharaCtrlPlayableControl (RETAIL MANAGER 0x40251318)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024CA88 -- one time step in f12 (preview tested and forwarded f13)
// UPGRADED: mods -- CharaCtrlPlayableControl is hookable
void CharaCtrlPlayableControl(int32_t obj, int32_t camObj, int32_t mode, float dt) {
    AOM_MOD_HOOK(CharaCtrlPlayableControl, obj, camObj, mode, dt);
    if (dt == 0.0f)
        return;
    processCharaCtrlMailAndMotion(obj, camObj, mode, 0, dt);
}

// Exact port of CharaCtrlPlayableControlExt (RETAIL MANAGER 0x40251350)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024CAC0 -- one time step in f12 (preview tested and forwarded f13)
// UPGRADED: mods -- CharaCtrlPlayableControlExt is hookable
void CharaCtrlPlayableControlExt(int32_t obj, int32_t camObj, int32_t mode, float dt) {
    AOM_MOD_HOOK(CharaCtrlPlayableControlExt, obj, camObj, mode, dt);
    if (dt == 0.0f)
        return;
    processCharaCtrlMailAndMotion(obj, camObj, mode, 1, dt);
}

inline float ViewIntervalClip(uint32_t, int32_t, float);
// Exact port of CharaCtrlAIControl (RETAIL MANAGER 0x40251388)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024CAF8 -- a negative clip keeps the caller's step; only the step is forwarded
// UPGRADED: mods -- CharaCtrlAIControl is hookable
void CharaCtrlAIControl(uint32_t controlId, int32_t viewArg, float controlValue, float controlScale) {
    AOM_MOD_HOOK(CharaCtrlAIControl, controlId, viewArg, controlValue, controlScale);
    if (controlScale == 0.0f) {
        return;
    }

    ::manager::CharacterClass* const charClass =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(controlId)))));
    const float clippedScale = ViewIntervalClip(controlId, viewArg, controlValue);
    if (charClass->demoMotionMode != 1 && 0.0f <= clippedScale) {
        controlScale = clippedScale;
    }

    processCharaCtrlMailAndMotion(static_cast<int32_t>(controlId), 0, 0, 0, controlScale);
}

}  // namespace manager

#include "../geometry/geometry_pointer.h"

#include "character_class.h"
#include "../geometry/layout_class_geometry_includes.h"
#include "../motion/motion_includes.h"
// === end transitional wrapper ===
