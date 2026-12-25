#pragma once
#include "../math/geom_vu0_decls.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace gamecore {
extern int DldSysUndefSymbol;  // link/link_globals.cpp

inline uint64_t nico_GetGeometryPointerAttr(void*);
// Exact port of filterGeometryAndDispatch (RETAIL GAMECORE 0x4013FF58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013AB70 -- degrees to radians by the 0x3C8EFA35 multiply; retail character work
// UPGRADED: mods -- filterGeometryAndDispatch is hookable
inline int32_t filterGeometryAndDispatch(float angleDeg, void* charaObj, ::manager::GeometryPointer* geometry,
                                         uint64_t attrMask, uint64_t attrValue, void* listRef) {
    AOM_MOD_HOOK(filterGeometryAndDispatch, angleDeg, charaObj, geometry, attrMask, attrValue, listRef);
    using namespace vu0;

    static const uint64_t INVALID_MASK = 0xffffffffffffffffULL;
    static const uint32_t HANDLE_MASK = ::kernel::ps2mem::kBackRefOffsetMask;

    void* scrCharaWork = ::gamecore::GetSCRCharaAIWorkPtr(charaObj);

    // Phase 1: Attribute filter
    uint64_t attr = nico_GetGeometryPointerAttr(geometry);
    bool attrMatch = true;
    if (attrMask != INVALID_MASK) {
        if (attrValue == INVALID_MASK) {
            attrMatch = (attr & attrMask) != 0;
        } else {
            attrMatch = (attr & attrMask) == attrValue;
        }
    }
    if (!attrMatch) {
        return 0;
    }

    ::manager::LayoutClass* resolvedObj = ::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj));
    const float* geoPtr = ::manager::GetGeometryPointerSurfacePlane(geometry);

    // sp+16: the surface normal with y = 0, normalised (vrsqrt over the xyz dot), negated, w = -1.
    alignas(16) float stackBuf[4];
    std::memcpy(stackBuf, geoPtr, 16);
    stackBuf[1] = 0.0f;
    {
        const vec4f v = load(stackBuf);
        store(stackBuf, vmove_xyz(v, vmulq(v, vrsqrt(VF00.w, dot3(v, v)))));
    }
    const float negOne = -1.0f;
    store(stackBuf, vmulbc_xyz_x(load(stackBuf), vec4f{negOne, negOne, negOne, negOne}));
    stackBuf[3] = negOne;

    // sp+0: the object's facing (the quaternion's z axis).
    ::manager::LayoutClass* obj8 = resolvedObj;
    const vec4f facing =
        quat_axis_z(load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj8->quatPtr.addr))));

    // 0x401400A4: degrees to radians by one multiply with 0x3C8EFA35.
    const float cosVal = ::kernel::iosGetCosf(ps2_fmul(angleDeg, __builtin_bit_cast(float, 0x3C8EFA35u)));
    const float dotVal = dot3(facing, load(stackBuf));
    if (!(cosVal < dotVal)) {
        return 0;
    }

    // Phase 5: Iterate handle-based data entries
    uint64_t s4_val = ::manager::GetGeometryPointerObject(geometry);

    uint32_t* s3ptr = reinterpret_cast<uint32_t*>(listRef);

    // Resolve entry list pointer from listRef tag
    uint32_t tag = *s3ptr & HANDLE_MASK;
    void* entryBase = (tag != 0) ? reinterpret_cast<void*>(static_cast<uintptr_t>(
                                       *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(s3ptr) - tag)))
                                 : nullptr;
    void* entryList = nullptr;
    if (entryBase != nullptr &&
        entryBase != reinterpret_cast<void*>(static_cast<uintptr_t>(::gamecore::DldSysUndefSymbol))) {
        entryList = reinterpret_cast<void*>(
            static_cast<uintptr_t>(reinterpret_cast<const ::kernel::SheetHeader*>(entryBase)->dataAdrs));
    }
    if (entryList == nullptr) {
        return 0;
    }

    // Resolve count from listRef tag
    tag = *s3ptr & HANDLE_MASK;
    void* countBase = (tag != 0) ? reinterpret_cast<void*>(static_cast<uintptr_t>(
                                       *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(s3ptr) - tag)))
                                 : nullptr;
    int32_t entryCount = 0;
    if (countBase != nullptr &&
        countBase != reinterpret_cast<void*>(static_cast<uintptr_t>(::gamecore::DldSysUndefSymbol))) {
        entryCount = static_cast<int32_t>(reinterpret_cast<const ::kernel::SheetHeader*>(countBase)->count);
    }

    uint32_t* entries = reinterpret_cast<uint32_t*>(entryList);

    for (int32_t i = 0; i < entryCount; i++) {
        uint32_t e0_raw = entries[0];
        uint32_t e1_raw = entries[1];

        // Resolve first entry (e0) → s1_resolved
        tag = e0_raw & HANDLE_MASK;
        void* e0Resolved = (tag != 0) ? reinterpret_cast<void*>(static_cast<uintptr_t>(
                                            *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(entries) - tag)))
                                      : nullptr;
        if (e0Resolved == nullptr ||
            e0Resolved == reinterpret_cast<void*>(static_cast<uintptr_t>(::gamecore::DldSysUndefSymbol))) {
            e0Resolved = nullptr;
        }

        intptr_t s1_resolved = 0;
        if (e0Resolved != nullptr) {
            uint32_t e0_idx = (e0_raw >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            void* e0_data8 = reinterpret_cast<void*>(
                static_cast<uintptr_t>(reinterpret_cast<const ::kernel::SheetHeader*>(e0Resolved)->type.addr));
            int32_t e0_stride =
                static_cast<int32_t>(reinterpret_cast<const ::kernel::SheetType*>(e0_data8)->recordSize);
            void* e0_base10 = ::kernel::ps2mem::ps2ptr<void>(
                static_cast<std::uint32_t>(reinterpret_cast<const ::kernel::SheetHeader*>(e0Resolved)->dataAdrs));
            s1_resolved =
                static_cast<std::uintptr_t>(reinterpret_cast<const ::kernel::SheetHeader*>(e0Resolved)->dataAdrs) +
                static_cast<intptr_t>(e0_idx) * e0_stride;
        }

        // Resolve second entry (e1) → s0_resolved
        tag = e1_raw & HANDLE_MASK;
        void* e1Resolved = (tag != 0) ? reinterpret_cast<void*>(static_cast<uintptr_t>(*reinterpret_cast<uint32_t*>(
                                            reinterpret_cast<uint8_t*>(entries + 1) - tag)))
                                      : nullptr;
        if (e1Resolved == nullptr ||
            e1Resolved == reinterpret_cast<void*>(static_cast<uintptr_t>(::gamecore::DldSysUndefSymbol))) {
            e1Resolved = nullptr;
        }

        intptr_t s0_resolved = 0;
        if (e1Resolved != nullptr) {
            uint32_t e1_idx = (e1_raw >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            void* e1_data8 = reinterpret_cast<void*>(
                static_cast<uintptr_t>(reinterpret_cast<const ::kernel::SheetHeader*>(e1Resolved)->type.addr));
            int32_t e1_stride =
                static_cast<int32_t>(reinterpret_cast<const ::kernel::SheetType*>(e1_data8)->recordSize);
            void* e1_base10 = ::kernel::ps2mem::ps2ptr<void>(
                static_cast<std::uint32_t>(reinterpret_cast<const ::kernel::SheetHeader*>(e1Resolved)->dataAdrs));
            s0_resolved =
                static_cast<std::uintptr_t>(reinterpret_cast<const ::kernel::SheetHeader*>(e1Resolved)->dataAdrs) +
                static_cast<intptr_t>(e1_idx) * e1_stride;
        }

        if (s1_resolved == 0 || s0_resolved == 0) {
            entries += 3;
            continue;
        }

        // Check s4 object: resolvedObj(s4) non-null, +0x1a4 == s0_resolved
        // GetLayoutClass runs twice per object, once for the test and once for the read (0x4013ae84/94).
        uint8_t* const s4Obj = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s4_val));
        if (::manager::GetLayoutClass(s4Obj) == nullptr) {
            entries += 3;
            continue;
        }
        if (static_cast<int32_t>(::manager::GetLayoutClass(s4Obj)->ownerObj.addr) !=
            static_cast<int32_t>(s0_resolved)) {
            entries += 3;
            continue;
        }

        // Check player object: the cerberus tail word non-null, +0x1a4 == s1_resolved
        const uint32_t* const playerCell = &static_cast<const ::gamecore::CerberusWork*>(scrCharaWork)->playerParentObj;
        if (::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(*playerCell))) ==
            nullptr) {
            entries += 3;
            continue;
        }
        if (static_cast<int32_t>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(*playerCell)))
                    ->ownerObj.addr) != static_cast<int32_t>(s1_resolved)) {
            entries += 3;
            continue;
        }

        if (execCondition(reinterpret_cast<uintptr_t>(charaObj), reinterpret_cast<uintptr_t>(entries + 2)) != 0) {
            ::manager::SendCharaAttackMsg(0.0f, static_cast<int32_t>(reinterpret_cast<uintptr_t>(charaObj)),
                                          static_cast<int32_t>(s4_val), geometry, ::manager::kDamageWeaponNone);
            return 1;
        }

        entries += 3;
    }

    return 0;
}
}  // namespace gamecore
