#pragma once
#include "../../manager/motion/anim_obj_def_struct.h"
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // SetGeometryPointerNodePosState, CreateScriptAnimationSequence, ::_SCRStartLWS
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion -- KERNEL 0x40032FF0
#include "../../kernel/isys/sheet_header_struct.h"
#include "play_lws_work_struct.h"

namespace manager {
bool GetAnimationDefObjLeaveType(int leaveType);
std::int32_t GetSkeletonFocusNode(std::uint32_t* refAddr);  // 0x4027E438
}

namespace gamecore {

// Exact port of resolveLinkedObjGeometry (RETAIL GAMECORE 0x4013CA38)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40137860 -- script-anim sequence block offsets
// UPGRADED: mods -- resolveLinkedObjGeometry is hookable
inline std::int32_t resolveLinkedObjGeometry(std::int32_t subThread, std::int32_t lwsEntry) {
    AOM_MOD_HOOK(resolveLinkedObjGeometry, subThread, lwsEntry);
    // 0x40137878..0x401378E4: resolve the packed XFF link at record+0x20.
    const PlayLwsEntry* const rec = ::kernel::ps2mem::ps2ptr<PlayLwsEntry>(static_cast<std::uint32_t>(lwsEntry));
    const std::uint32_t word = rec->spawnRef;
    const std::uint32_t lo = word & ::kernel::ps2mem::kBackRefOffsetMask;
    std::int32_t linkedObj = 0;
    if (lo != 0) {
        linkedObj = *reinterpret_cast<const std::int32_t*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(
            static_cast<std::uint32_t>(lwsEntry + static_cast<std::int32_t>(offsetof(PlayLwsEntry, spawnRef)) -
                                       static_cast<std::int32_t>(lo))));
    }
    extern std::int32_t DldSysUndefSymbol;
    const std::int32_t undefSentinel = DldSysUndefSymbol;
    std::int32_t geo = 0;
    if (linkedObj != 0 && linkedObj != undefSentinel) {
        const ::kernel::SheetHeader* const sheet =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(linkedObj));
        const std::int32_t desc = static_cast<std::int32_t>(sheet->type.addr);
        geo = static_cast<std::int32_t>(sheet->dataAdrs) +
              static_cast<std::int32_t>((word >> ::kernel::ps2mem::kBackRefIndexShift) &
                                        ::kernel::ps2mem::kBackRefIndexMask) *
                  static_cast<std::int32_t>(
                      ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(desc))->recordSize);
    }

    // 0x401378e4/e8: v0 is zeroed unconditionally in the branch delay slot, then only
    // overwritten if geo != 0 -- so an unresolved link returns 0 here.
    if (geo == 0)
        return 0;

    const std::uint32_t r3 =
        static_cast<std::uint32_t>(::manager::GetSkeletonFocusNode(::kernel::ps2mem::ps2ptr<std::uint32_t>(
            static_cast<std::uint32_t>(lwsEntry + static_cast<std::int32_t>(offsetof(PlayLwsEntry, nodeRef))))));

    // 0x4013790C..0x40137940: Vector4 {record.x, record.y, record.z, 1.0f}.
    float vec4[4];
    vec4[0] = rec->offsetX;
    vec4[1] = rec->offsetY;
    vec4[2] = rec->offsetZ;
    vec4[3] = 1.0f;

    // Low-4GB arena: geoPointer goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_geoPointer =
        ::kernel::ps2mem::createPartition(sizeof(std::uint8_t) * 64, 0x10);
    std::uint8_t* const geoPointer = reinterpret_cast<std::uint8_t*>(s_geoPointer);
    ::manager::SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(geoPointer),
                                              static_cast<std::int32_t>(subThread), static_cast<std::int32_t>(r3),
                                              const_cast<float*>(::IdentityQuaternion), vec4);

    std::uint32_t block[11];
    block[0] = static_cast<std::uint32_t>(geo);
    block[1] = ::kernel::rootPtn;
    block[2] = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(geoPointer));
    block[3] = 0;
    block[4] = 0;
    block[5] = 0;
    block[6] = static_cast<std::uint32_t>(subThread);
    block[7] = 0;
    block[8] = 0;
    block[9] = 1;
    block[10] = 0xFFFFFFFFu;

    std::int32_t lwsHandle = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::CreateScriptAnimationSequence(reinterpret_cast<std::uint8_t*>(block))));

    // 0x40137998..0x401379A8: _SCRStartLWS(lwsHandle, -1, *(geo+0x1C), 0).
    const std::int32_t mode =
        ::kernel::ps2mem::ps2ptr<const ::manager::ScriptAnimationObjDef>(static_cast<std::uint32_t>(geo))->lwsLeaveType;
    ::_SCRStartLWS(static_cast<std::uint64_t>(static_cast<std::uint32_t>(lwsHandle)), -1, mode, 0);

    // 0x401379AC..0x401379B8: if (GetAnimationDefObjLeaveType(*(geo+0x1C)) == 0) lwsHandle = 0.
    const bool check = ::manager::GetAnimationDefObjLeaveType(
        ::kernel::ps2mem::ps2ptr<const ::manager::ScriptAnimationObjDef>(static_cast<std::uint32_t>(geo))
            ->lwsLeaveType);
    if (!check) {
        lwsHandle = 0;
    }
    return lwsHandle;
}

}  // namespace gamecore
