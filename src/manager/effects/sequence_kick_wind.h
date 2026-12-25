#pragma once
#include <cstdint>

namespace manager {

inline void SetSubLinkObjDeleteFuncInfo(uint8_t* obj, int32_t deleteFunc, const void* infoSrc,
                                        int64_t infoSize);  // 0x4028FCA8

// INLINE-matching fwd decls; definitions geometry/update_layout_class_geometry.h and
// effects/wind_emitter.h, which may come later in the TU.
inline int64_t CreateSubLinkObjByGeometryPointer(int64_t geoPtr, int32_t geoSize);  // 0x4028FD20
inline int32_t boot_wind_emitter(int32_t windResource, int32_t geoPtr, int32_t deleteCallback,
                                 int32_t subLink);  // 0x402BFD58
inline int32_t boot_wind_emitter_by_box(int32_t windResource, int32_t geoPtr, int32_t deleteCallback,
                                        int32_t subLink);  // 0x402BFEE0
inline int32_t boot_wind_emitter_by_judge_volume(int32_t windResource, int32_t volumeObj, int32_t deleteCallback,
                                                 int32_t subLink);  // 0x402C0090

// Exact port of SequenceKickWind (PREVIEW MANAGER 0x402E2060):
// UPGRADED: mods -- SequenceKickWind is hookable
//   Creates sub-link for wind emitter at offset+0x10 of geo pointer.
//   TRUE ARITY: 2 args (windId, geoPtr).  0x402E22B0 and 0x402E2278 are PS2 code words
//   handed on as data (section-relative relocs at 0x40132094 / 0x401320B4).
inline int32_t SequenceKickWind(int32_t windId, int32_t geoPtr) {
    AOM_MOD_HOOK(SequenceKickWind, windId, geoPtr);
    const int32_t subLink = static_cast<int32_t>(CreateSubLinkObjByGeometryPointer(
        static_cast<int64_t>(static_cast<uint32_t>(geoPtr + 0x10)), 8));  // 0x40132080
    const int32_t handle = boot_wind_emitter(
        windId, geoPtr, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::windStopDeleteObj),
        subLink);  // 0x4013209C

    if (handle < 0) {
        ::kernel::isysRequestDeleteObj(subLink);  // 0x401320D8
        return 0;
    }

    int32_t buf[2] = {handle, windId};
    SetSubLinkObjDeleteFuncInfo(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subLink)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::subLinkDeleteWind), buf,
        8);  // 0x401320E8

    return subLink;
}

// Exact port of SequenceKickWindBox (PREVIEW MANAGER 0x402E2110):
// UPGRADED: mods -- SequenceKickWindBox is hookable
//   Creates sub-link for box-shaped wind emitter.
//   TRUE ARITY: 2 args (windId, geoPtr).
//   The 7-parameter version was a fabrication.
inline int32_t SequenceKickWindBox(int32_t windId, int32_t geoPtr) {
    AOM_MOD_HOOK(SequenceKickWindBox, windId, geoPtr);
    const int32_t subLink = static_cast<int32_t>(CreateSubLinkObjByGeometryPointer(
        static_cast<int64_t>(static_cast<uint32_t>(geoPtr + 0x10)), 8));  // 0x40132130
    const int32_t handle = boot_wind_emitter_by_box(
        windId, geoPtr, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::windStopDeleteObj),
        subLink);  // 0x4013214C

    if (handle < 0) {
        ::kernel::isysRequestDeleteObj(subLink);  // 0x40132188
        return 0;
    }

    int32_t buf[2] = {handle, windId};
    SetSubLinkObjDeleteFuncInfo(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subLink)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::subLinkDeleteWind), buf,
        8);  // 0x40132198

    return subLink;
}

// Exact port of SequenceKickWindVolumeShape (PREVIEW MANAGER 0x402E21C0):
// UPGRADED: mods -- SequenceKickWindVolumeShape is hookable
//   Creates sub-link for volume-shaped wind emitter, resolves geometry object.
//   TRUE ARITY: 2 args (windId, geoPtr).
//   The 8-parameter version was a fabrication.
inline int32_t SequenceKickWindVolumeShape(int32_t windId, int32_t geoPtr) {
    AOM_MOD_HOOK(SequenceKickWindVolumeShape, windId, geoPtr);
    const int32_t subLink = static_cast<int32_t>(CreateSubLinkObjByGeometryPointer(
        static_cast<int64_t>(static_cast<uint32_t>(geoPtr + 0x10)), 8));  // 0x401321E0
    const int32_t geoObj = GetGeometryPointerObject(
        ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uint32_t>(geoPtr + 0x10)));  // 0x401321EC
    const int32_t handle = boot_wind_emitter_by_judge_volume(
        windId, geoObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::windStopDeleteObj),
        subLink);  // 0x40132204

    if (handle < 0) {
        ::kernel::isysRequestDeleteObj(subLink);  // 0x40132240
        return 0;
    }

    int32_t buf[2] = {handle, windId};
    SetSubLinkObjDeleteFuncInfo(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subLink)),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::subLinkDeleteWind), buf,
        8);  // 0x40132250

    return subLink;
}

inline int stop_wind_emitter_callback(int index);                    // 0x402C0248
inline int32_t end_wind_emitter(int32_t slot);                       // 0x402C0288
inline int stop_wind_emitter_geometry_pointer_reference(int index);  // 0x402C01F8
// Exact port of subLinkDeleteWind (PREVIEW MANAGER 0x402E2278)
// Name invented: not in the binary
// UPGRADED: mods -- subLinkDeleteWind is hookable
// SequenceKickWind / Box / VolumeShape's sub-link delete function; info = {emitter slot, wind id}.
inline void subLinkDeleteWind(int32_t a0 /*a0: not read*/, int32_t info) {
    AOM_MOD_HOOK(subLinkDeleteWind, a0, info);
    const uint32_t i = static_cast<uint32_t>(info);
    stop_wind_emitter_callback(*::kernel::ps2mem::ps2ptr<int32_t>(i));
    end_wind_emitter(*::kernel::ps2mem::ps2ptr<int32_t>(i));
    stop_wind_emitter_geometry_pointer_reference(*::kernel::ps2mem::ps2ptr<int32_t>(i));
}

}  // namespace manager
