#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"        // createPartition (the sp+0 geo staging block), ps2ptr
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport: the runtime-linked kind tags
#include "../../kernel/sound/snd_sep_player_struct.h"
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "anime_table_sheet_struct.h"

namespace manager {

extern int DldSysUndefSymbol;

extern std::uint32_t animeTableExecObj, animeTableExecCharaClass;
extern std::int32_t animeTableExecGeometryPointer;
extern std::uint32_t animeTableExecParam3, animeTableExecParam4;

}  // namespace manager

namespace gamecore {
std::int32_t execCondition(std::uint64_t ctx, std::uint64_t entryLink);  // GAMECORE 0x401FA890
}

extern "C" const float IdentityQuaternion[4];
extern "C" const float ZeroPoint[4];

extern "C" std::int32_t charaGeometryStepBridge(std::int64_t node, std::int32_t mode);  // 0x402e1000

namespace manager {
inline void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);  // 0x402ac6b8
inline void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);                // 0x402abc88
inline int64_t CreateSubLinkObjByGeometryPointer(int64_t geoPtr, int32_t geoSize);                  // 0x4028fd20
inline int32_t sePlay3D(int32_t soundHandle, uint32_t tickParamSrc, uint32_t deleteHookArg,
                        uint32_t deleteHook);                           // 0x402d12f0
inline void GetControlCheckStatusFromGP(int32_t* out, int32_t geoPtr);  // 0x4024a618
}  // namespace manager
int32_t kickLWS(uint8_t* layoutClass, int32_t a1, int32_t gp, int32_t targetObj, int32_t a4,
                int32_t triggerObj);  // 0x40284118

extern "C" {
// shockRequestCalcVol (0x402c4978): a0=node, a1=stackVec.  (geometry/add_layout_obj_sub_link.h)
void shockRequestCalcVol(std::int32_t node, std::uint8_t* vec);  // 0x402c4978

// Cond-filter leaf callees (all ported):
std::int32_t CheckControlDef(std::int32_t obj, std::int32_t cc, std::int32_t def,
                             std::int32_t childRef);                           // 0x4024c8c8
std::int32_t CheckControlDefByStatus(std::uint8_t* status, std::int32_t def);  // 0x4024c9b8

}  // extern "C"

namespace manager {
inline void SetSubLinkObjDeleteFuncInfo(uint8_t* obj, int32_t deleteFunc, const void* infoSrc,
                                        int64_t infoSize);  // 0x4028FCA8

void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, std::int32_t obj, std::int32_t zero, void* quat,
                                    void* vec);  // 0x402acb68
unsigned int rand(void);                         // 0x402e6330

// Exact port of SequenceKickSE (PREVIEW MANAGER 0x402E1F58)
// UPGRADED: mods -- SequenceKickSE is hookable
inline std::int32_t SequenceKickSE(std::int32_t node, std::int32_t geoPtr) {  // 0x402e1f58
    AOM_MOD_HOOK(SequenceKickSE, node, geoPtr);
    std::int32_t subLink = static_cast<std::int32_t>(CreateSubLinkObjByGeometryPointer(
        static_cast<std::int64_t>(static_cast<std::uint32_t>(geoPtr)), 4));  // jal 0x28fd20
    std::int32_t seHandle =
        sePlay3D(node, static_cast<std::uint32_t>(geoPtr), static_cast<std::uint32_t>(subLink),
                 ::kernel::name_registry::handleOf(
                     ::kernel::name_registry::fn::manager::seqKickSEDeleteSubLink));  // jal 0x2d12f0, a3=&delFn
    if (seHandle != 0) {
        std::int32_t buf[1] = {seHandle};  // sw v0,0(sp)
        SetSubLinkObjDeleteFuncInfo(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subLink)),
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::subLinkDeleteSound), buf,
            4);  // jal 0x28fca8
        return subLink;
    }
    ::kernel::isysRequestDeleteObj(subLink);  // jal 0x19ac8
    return 0;
}

// Exact port of seqKickSEDeleteSubLink (PREVIEW MANAGER 0x402E2048), unnamed FUN_402e2048
// Name invented: not in the binary
// UPGRADED: mods -- seqKickSEDeleteSubLink is hookable
// The delete hook SequenceKickSE hands sePlay3D: a tail jump to isysRequestDeleteObj (R_MIPS_26
// name at 0x402E2054), a0 = the sub-link object.
inline void seqKickSEDeleteSubLink(std::int32_t subLink) {
    AOM_MOD_HOOK(seqKickSEDeleteSubLink, subLink);
    ::kernel::isysRequestDeleteObj(subLink);  // j 0x19ac8
}

inline void seStopLoopType(::kernel::SndSepPlayer* soundHandle);  // 0x402D1728
// Exact port of subLinkDeleteSound (PREVIEW MANAGER 0x402E2030), unnamed FUN_402e2030
// Name invented: not in the binary
// UPGRADED: mods -- subLinkDeleteSound is hookable
// SequenceKickSE's sub-link delete function; info = {SE handle}.
inline void subLinkDeleteSound(std::int32_t a0 /*a0: not read*/, std::int32_t info) {
    AOM_MOD_HOOK(subLinkDeleteSound, a0, info);
    seStopLoopType(::kernel::ps2mem::ps2ptr<::kernel::SndSepPlayer>(
        static_cast<std::uint32_t>(*::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(info)))));
}

// Exact port of animeTableKickRandomSE (PREVIEW MANAGER 0x402DFF20)
// Name invented: not in the binary
// UPGRADED: mods -- animeTableKickRandomSE is hookable
inline std::int32_t animeTableKickRandomSE(std::int32_t node, std::int32_t mode) {
    AOM_MOD_HOOK(animeTableKickRandomSE, node, mode);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);
    std::uint32_t listStart = 0;
    {
        const std::uint32_t ref = static_cast<std::uint32_t>(node);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            listStart = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }

    float total = 100.0f;
    std::int32_t defCount = 0;
    std::int32_t count = 0;
    for (std::uint32_t row = listStart;; row += 8, ++count) {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(row);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(row - tag.back()) : 0u;
        std::uint32_t child = 0;
        if (base != 0 && base != undef)
            child = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        if (child == 0)
            break;
        const float w = ps2ptr<RandomSE>(row)->weight;
        // bc1fl at 0x4012FFCC: w == 0 subtracts zero and is NOT a default child.
        if (w < 0.0f)
            ++defCount;
        else
            total -= w;
    }
    const float roll = static_cast<float>(::manager::rand() & 0xffff) * (1.0f / 65536.0f);
    float defaultWeight = 0.0f;
    if (0.0f <= total && defCount != 0 && !(total < 0.0f))
        defaultWeight = ::vu0::ps2_div(total, static_cast<float>(defCount));
    float cumulative = 0.0f;
    std::uint32_t pickRow = listStart;
    for (std::int32_t i = 0; i < count; ++i, pickRow += 8) {
        const float w = ps2ptr<RandomSE>(pickRow)->weight;
        cumulative += ((w < 0.0f) ? defaultWeight : w) * 1e-2f;
        if (roll < cumulative) {
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(pickRow);
            const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(pickRow - tag.back()) : 0u;
            std::uint32_t child = 0;
            if (base != 0 && base != undef)
                child = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            if (child == listStart)
                ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                    static_cast<std::uint32_t>(cell::manager::errAnimSelfReference)));
            return ::charaGeometryStepBridge(static_cast<std::int64_t>(pickRow), mode);
        }
    }
    return ::charaGeometryStepBridge(static_cast<std::int64_t>(listStart), mode);
}

// Exact port of animeTablePickRandomEffKind (PREVIEW MANAGER 0x402E0DA8)
// Name invented: not in the binary
// UPGRADED: mods -- animeTablePickRandomEffKind is hookable
inline std::int32_t animeTablePickRandomEffKind(std::int32_t node) {
    AOM_MOD_HOOK(animeTablePickRandomEffKind, node);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);
    std::uint32_t listStart = 0;
    {
        const std::uint32_t ref = static_cast<std::uint32_t>(node);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            listStart = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }

    float total = 100.0f;
    std::int32_t defCount = 0;
    std::int32_t count = 0;
    for (std::uint32_t row = listStart;; row += 8, ++count) {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(row);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(row - tag.back()) : 0u;
        std::uint32_t child = 0;
        if (base != 0 && base != undef)
            child = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        if (child == 0)
            break;
        const float w = ps2ptr<RandomEffKind>(row)->weight;
        // bc1fl at 0x40130E4C: w == 0 subtracts zero and is NOT a default child.
        if (w < 0.0f)
            ++defCount;
        else
            total -= w;
    }
    const float roll = static_cast<float>(::manager::rand() & 0xffff) * (1.0f / 65536.0f);
    float defaultWeight = 0.0f;
    if (0.0f <= total && defCount != 0 && !(total < 0.0f))
        defaultWeight = ::vu0::ps2_div(total, static_cast<float>(defCount));
    float cumulative = 0.0f;
    std::uint32_t pickRow = listStart;
    for (std::int32_t i = 0; i < count; ++i, pickRow += 8) {
        const float w = ps2ptr<RandomEffKind>(pickRow)->weight;
        cumulative += ((w < 0.0f) ? defaultWeight : w) * 1e-2f;
        if (roll < cumulative) {
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(pickRow);
            const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(pickRow - tag.back()) : 0u;
            std::uint32_t child = 0;
            if (base != 0 && base != undef)
                child = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            if (child == listStart)
                ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                    static_cast<std::uint32_t>(cell::manager::errAnimSelfReference)));
            return static_cast<std::int32_t>(pickRow);
        }
    }
    return static_cast<std::int32_t>(listStart);
}

// Exact port of animeTableKickSECondKind (RETAIL MANAGER 0x402EE948)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402E01A8 -- with a chara class, a row whose def is not a _ControlDef is judged by execCondition
// UPGRADED: mods -- animeTableKickSECondKind is hookable
inline std::int32_t animeTableKickSECondKind(std::int32_t node, std::int32_t mode) {
    AOM_MOD_HOOK(animeTableKickSECondKind, node, mode);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);
    std::uint32_t listStart = 0;
    {
        const std::uint32_t ref = static_cast<std::uint32_t>(node);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            listStart = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }

    // 0x402E0238/0x402E0244: lw s4 through the ControlDef_ELSE_ALWAYS import (HI16/LO16, sect 0).
    const std::uint32_t elseAlways =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlDef_ELSE_ALWAYS"));
    if (animeTableExecCharaClass != 0) {
        for (std::uint32_t row = listStart;; row += 8) {
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(row);
            const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(row - tag.back()) : 0u;
            std::uint32_t child = 0;
            if (base != 0 && base != undef)
                child = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            if (child == 0)
                return 0;
            if (child != elseAlways) {  // 402eea08
                // 402eea10..40: the row's container base (not the element) names its def type.
                const std::uint32_t defBase = (base != undef) ? base : 0u;
                bool pass;
                if (::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(defBase)->type.addr ==
                    ::kernel::xff_import::resolveImport("_ControlDef")) {
                    pass = CheckControlDef(animeTableExecObj, animeTableExecCharaClass,
                                           animeTableExecCharaClass +
                                               static_cast<int>(offsetof(::manager::CharacterClass, controlDef)),
                                           static_cast<std::int32_t>(row)) > 0;  // 402eea58
                } else {
                    pass = ::gamecore::execCondition(animeTableExecObj, row) != 0;  // 402eea70
                }
                if (!pass)
                    continue;
            }
            const std::int32_t r = ::charaGeometryStepBridge(
                static_cast<std::int64_t>(row + static_cast<std::uint32_t>(offsetof(SECondKind, childRef))),
                mode);  // 402eea84
            if (r != 0)
                return r;
        }
    }

    std::int32_t ownGeoPtr = 0;
    if (animeTableExecObj != 0) {
        uint8_t* const lc = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(animeTableExecObj))));  // jal 0x4026F1A0
        ::manager::LayoutClass* const lcObj =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(lc));
        if (lc != 0 && lcObj->hasGeometryPointer != 0)
            ownGeoPtr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&lcObj->geometryPointer));  // movn s0,v0,v1
    }
    const std::int32_t geoPtr = (ownGeoPtr != 0) ? ownGeoPtr : animeTableExecGeometryPointer;
    std::uint8_t statusBuf[0x70];
    if (geoPtr != 0)
        GetControlCheckStatusFromGP(reinterpret_cast<std::int32_t*>(statusBuf), geoPtr);  // jal 0x4024A618
    for (std::uint32_t row = listStart;; row += 8) {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(row);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(row - tag.back()) : 0u;
        std::uint32_t child = 0;
        if (base != 0 && base != undef)
            child = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        if (child == 0)
            return 0;
        if (child != elseAlways) {
            if (geoPtr == 0)
                continue;
            if (CheckControlDefByStatus(statusBuf, static_cast<std::int32_t>(row)) <= 0)  // jal 0x4024C9B8
                continue;
        }
        const std::int32_t r = ::charaGeometryStepBridge(
            static_cast<std::int64_t>(row + static_cast<std::uint32_t>(offsetof(SECondKind, childRef))),
            mode);  // jal 0x402E1000
        if (r != 0)
            return r;
    }
}

// Exact port of animeTablePickEffCondKind (RETAIL MANAGER 0x402EF410)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402E0B48 -- character class offsets
// UPGRADED: mods -- animeTablePickEffCondKind is hookable
inline std::int32_t animeTablePickEffCondKind(std::int32_t node) {
    AOM_MOD_HOOK(animeTablePickEffCondKind, node);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);
    std::uint32_t listStart = 0;
    {
        const std::uint32_t ref = static_cast<std::uint32_t>(node);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            listStart = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }

    // 0x402E0BD0/0x402E0BDC: lw s4 through the ControlDef_ELSE_ALWAYS import (HI16/LO16, sect 0).
    const std::uint32_t elseAlways =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlDef_ELSE_ALWAYS"));
    if (animeTableExecCharaClass != 0) {
        for (std::uint32_t row = listStart;; row += 8) {
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(row);
            const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(row - tag.back()) : 0u;
            std::uint32_t child = 0;
            if (base != 0 && base != undef)
                child = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            if (child == 0)
                return 0;
            if (child == elseAlways)
                return static_cast<std::int32_t>(row + static_cast<std::uint32_t>(offsetof(EffCondKind, childRef)));
            if (CheckControlDef(animeTableExecObj, animeTableExecCharaClass,
                                animeTableExecCharaClass +
                                    static_cast<int>(offsetof(::manager::CharacterClass, controlDef)),
                                static_cast<std::int32_t>(row)) > 0)  // jal 0x4024C8C8
                return static_cast<std::int32_t>(row + static_cast<std::uint32_t>(offsetof(EffCondKind, childRef)));
        }
    }

    std::int32_t ownGeoPtr = 0;
    if (animeTableExecObj != 0) {
        uint8_t* const lc = reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(animeTableExecObj))));  // jal 0x4026F1A0
        ::manager::LayoutClass* const lcObj =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(lc));
        if (lc != 0 && lcObj->hasGeometryPointer != 0)
            ownGeoPtr = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&lcObj->geometryPointer));  // movn s0,v0,v1
    }
    const std::int32_t geoPtr = (ownGeoPtr != 0) ? ownGeoPtr : animeTableExecGeometryPointer;
    std::uint8_t statusBuf[0x60];
    if (geoPtr != 0)
        GetControlCheckStatusFromGP(reinterpret_cast<std::int32_t*>(statusBuf), geoPtr);  // jal 0x4024A618
    for (std::uint32_t row = listStart;; row += 8) {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(row);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(row - tag.back()) : 0u;
        std::uint32_t child = 0;
        if (base != 0 && base != undef)
            child = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        if (child == 0)
            return 0;
        if (child == elseAlways)
            return static_cast<std::int32_t>(row + static_cast<std::uint32_t>(offsetof(EffCondKind, childRef)));
        if (geoPtr == 0)
            continue;
        if (CheckControlDefByStatus(statusBuf, static_cast<std::int32_t>(row)) > 0)  // jal 0x4024C9B8
            return static_cast<std::int32_t>(row + static_cast<std::uint32_t>(offsetof(EffCondKind, childRef)));
    }
}

}  // namespace manager

// animeTableKickEffKind — the _EffKind arm (no gate).
extern "C" std::int32_t animeTableKickEffKind(std::int32_t node, std::int32_t mode);  // 0x402e07b0

// Exact port of charaGeometryStepBridge (PREVIEW MANAGER 0x402E1000)
// Name invented: not in the binary
// UPGRADED: mods -- charaGeometryStepBridge is hookable
extern "C" std::int32_t charaGeometryStepBridge(std::int64_t nodeArg, std::int32_t mode) {
    AOM_MOD_HOOK(charaGeometryStepBridge, nodeArg, mode);
    using namespace manager;
    using ::kernel::ps2mem::ps2ptr;
    using ::kernel::xff_import::resolveImport;
    std::int32_t node = static_cast<std::int32_t>(static_cast<std::uint32_t>(nodeArg));
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);

    // An _EffCondKind / _RandomEffKind pick that matched nothing arrives here as 0
    // (0x40131590 / the 0x40131410 join): no null test, so the console reads page 0.
    const std::uint32_t nodeAddr = static_cast<std::uint32_t>(node);
    const ::kernel::ps2mem::BackRef<void> op = *ps2ptr<::kernel::ps2mem::BackRef<void>>(nodeAddr);
    std::uint32_t base = op.back() != 0 ? *ps2ptr<std::uint32_t>(nodeAddr - op.back()) : 0u;
    const std::uint32_t tag = ps2ptr<const ::kernel::SheetHeader>(base != 0 && base != undef ? base : 0u)->type.addr;
    if (base == undef)
        base = 0;
    const std::int32_t cur =
        static_cast<std::int32_t>(base != 0 ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                  op.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                            : 0u);

    // --- arm: _SeList (and SeList_dummy) ---
    if (tag == resolveImport("_SeList")) {
        if (cur == static_cast<std::int32_t>(::kernel::xff_import::rd32(
                       ::kernel::xff_import::resolveImport("SeList_dummy"))))  // beq s0,v0 -> 0x40131130
            return 0;                                                          // delay slot a0=0 @0x401310d8
        static thread_local std::uintptr_t s_geoStage = ::kernel::ps2mem::createPartition(0x40, 0x10);
        std::uint8_t* const sv = reinterpret_cast<std::uint8_t*>(s_geoStage);
        const std::int32_t svPtr = static_cast<std::int32_t>(static_cast<std::uint32_t>(s_geoStage));
        if (animeTableExecGeometryPointer == 0) {  // bne a1,zero -> 0x40131118
            SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(sv),
                                           static_cast<std::int32_t>(animeTableExecObj), 0,
                                           const_cast<float*>(IdentityQuaternion),
                                           const_cast<float*>(ZeroPoint));  // jal 0x402acb68
        } else {
            // a1 still holds *(0x403139e0) from the `bne` test -- it is the copy SOURCE.
            CopyGeometryPointer(reinterpret_cast<::manager::GeometryPointer*>(sv),
                                ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                    static_cast<std::uint32_t>(animeTableExecGeometryPointer)));  // jal 0x402ac6b8
        }
        return SequenceKickSE(cur, svPtr);  // jal 0x402e1f58 (a0=s0,a1=sp)
    }

    // --- arm: _RandomSE ---
    if (tag == resolveImport("_RandomSE")) {
        return animeTableKickRandomSE(node, mode);  // jal 0x402dff20
    }

    // --- arm: _SECondKind ---
    if (tag == resolveImport("_SECondKind")) {
        return animeTableKickSECondKind(node, mode);  // jal 0x402e01a8
    }

    // --- arm: _PackageSE (self-recurse over child list, site 0x401312ac) ---
    if (tag == resolveImport("_PackageSE")) {
        // 0x401312a8..0x40131304: s0 walks the list of packed refs; each pass decodes *s0 and
        // stops on 0, else hands the REF ADDRESS s0 (not the decode) to the walker.
        for (std::uint32_t refAddr = static_cast<std::uint32_t>(cur);;) {
            const ::kernel::ps2mem::BackRef<void> refTag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(refAddr);
            const std::uint32_t b0 = refTag.back() != 0 ? *ps2ptr<std::uint32_t>(refAddr - refTag.back()) : 0u;
            if (b0 == 0 || b0 == undef ||
                ps2ptr<::kernel::SheetHeader>(b0)->dataAdrs +
                        refTag.index() * ps2ptr<::kernel::SheetHeader>(b0)->type->recordSize ==
                    0)
                break;
            charaGeometryStepBridge(static_cast<std::int64_t>(static_cast<std::uint32_t>(refAddr)),
                                    mode);  // jal 0x2e1000
            refAddr += 4;                   // addiu s0,s0,4
        }
        return 0;  // 0x4013130c
    }

    // --- arm: _EffKind (NEXT LAYER) ---
    if (tag == resolveImport("_EffKind")) {
        return animeTableKickEffKind(cur, mode);  // jal 0x402e07b0
    }

    // --- arm: _RandomEffKind (pick then tail-recurse, site 0x401314cc) ---
    if (tag == resolveImport("_RandomEffKind")) {
        std::int32_t pick = animeTablePickRandomEffKind(node);  // jal 0x402e0da8 (a0 only)
        return charaGeometryStepBridge(static_cast<std::int64_t>(static_cast<std::uint32_t>(pick)), mode);
    }

    // --- arm: _PackageEFF (self-recurse over child list, same as PackageSE) ---
    if (tag == resolveImport("_PackageEFF")) {
        // 0x401314c8..0x40131524: the same ref walk as _PackageSE.
        for (std::uint32_t refAddr = static_cast<std::uint32_t>(cur);;) {
            const ::kernel::ps2mem::BackRef<void> refTag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(refAddr);
            const std::uint32_t b0 = refTag.back() != 0 ? *ps2ptr<std::uint32_t>(refAddr - refTag.back()) : 0u;
            if (b0 == 0 || b0 == undef ||
                ps2ptr<::kernel::SheetHeader>(b0)->dataAdrs +
                        refTag.index() * ps2ptr<::kernel::SheetHeader>(b0)->type->recordSize ==
                    0)
                break;
            charaGeometryStepBridge(static_cast<std::int64_t>(static_cast<std::uint32_t>(refAddr)), mode);
            refAddr += 4;
        }
        return 0;  // 0x4013152c
    }

    // --- arm: _EffCondKind (pick then tail-recurse, site 0x4013158c) ---
    if (tag == resolveImport("_EffCondKind")) {
        std::int32_t pick = animeTablePickEffCondKind(node);  // jal 0x402e0b48
        return charaGeometryStepBridge(static_cast<std::int64_t>(static_cast<std::uint32_t>(pick)), mode);
    }

    // --- arm: _ShockList ---
    if (tag == resolveImport("_ShockList")) {
        // Every store the callee makes to `out` lands in bytes 0..15 (0x400FBCD8 / D88 / E48 /
        // F2C `sq`, 0x400FBF80 `swc1 f0,12(s3)`), so unlike the _SeList arm's 64-byte block this
        // one does NOT need a ps2mem partition.
        std::uint8_t sv[16];
        if (animeTableExecGeometryPointer != 0) {  // beql a1,zero -> const block
            // a1 still holds *(0x403139e0) from the `beql` test and the jal does not rewrite it:
            // the callee dereferences it at +0x30/+0x10 (0x400FBCA4/D0), so it is the GEO-POINTER,
            // not the object handle.
            GetGeometryPointerPosition(reinterpret_cast<float*>(sv),
                                       ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(  // jal 0x402abc88
                                           static_cast<std::uint32_t>(animeTableExecGeometryPointer)));
        } else {
            std::memcpy(sv, animeTableExecPos(),
                        16);  // sq v1,0(sp)
        }
        shockRequestCalcVol(cur, sv);  // jal 0x402c4978 (a0=node,a1=&sv)
        return 0;                      // 0x40131674
    }

    // --- arm: _ScriptAnimationObjDef ---
    if (tag == resolveImport("_ScriptAnimationObjDef")) {
        // jal 0x40284118 @0x402E1744: a0..t1 = (cur, obj, param3, 0, param4, gp).
        return ::kickLWS(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cur)),
                         static_cast<std::int32_t>(animeTableExecObj), static_cast<std::int32_t>(animeTableExecParam3),
                         0, static_cast<std::int32_t>(animeTableExecParam4), animeTableExecGeometryPointer);
    }

    return 0;  // 0x401316c0 tag miss
}
