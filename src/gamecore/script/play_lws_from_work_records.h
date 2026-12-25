#pragma once
#include <cstdint>

#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion (KERNEL 0x40032FF0)
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_matrix.h"  // ::kernel::Mat4, ::kernel::iosApplyRotMatrix (KERNEL 0x4000C940)
#include "../../manager/character/character_class_struct.h"
#include "play_lws_work_struct.h"

namespace manager {
void SetGeometryPointerGlobalState(::manager::GeometryPointer* dst, const uint32_t* src1, const uint32_t* src2);
std::int32_t
GetSkeletonFocusNode(std::uint32_t* refAddr);  // MANAGER 0x4027E438  manager/animation/script_animation.h:1138
std::int32_t boot_camera_lws_animation(float startFrame, std::int32_t resObj, std::int32_t geoSrc, std::int32_t cbPC,
                                       std::int32_t cbArg, std::int32_t cbX);  // MANAGER 0x402DA680
}  // namespace manager

namespace gamecore {

std::int32_t resolveLinkedObjGeometry(std::int32_t subThread,
                                      std::int32_t record);  // GAMECORE 0x40137860
std::uint32_t _SCRPlayLWS(std::uint32_t scriptObj, std::uint32_t posQuad, std::uint32_t quat,
                          std::uint32_t subThread);  // GAMECORE 0x4013CB98  script/scr_play_lws.h:13

// UNRECOVERABLE: boot_camera_lws_animation's (MANAGER 0x402DA680) f12 parameter type
// -- float vs int32_t.  The binary passes f12 and no callee consumes it, so the FP and GPR
// argument pools cannot be told apart here.  CHOICE: drop it and use the 5-int signature;
// tie-breaker is that all four other call sites in the tree are already written for that shape.

// Exact port of playLwsFromWorkRecords (PREVIEW GAMECORE 0x401379D8)
// Name invented: not in the binary
// UPGRADED: mods -- playLwsFromWorkRecords is hookable
inline std::int32_t playLwsFromWorkRecords(std::int32_t a0 /*a0 -- dead EABI slot, see banner*/, std::int32_t work,
                                           std::int32_t a2 /*a2 -- dead EABI slot*/) {
    AOM_MOD_HOOK(playLwsFromWorkRecords, a0, work, a2);
    using namespace vu0;

    using ::kernel::ps2mem::ps2ptr;
    extern std::int32_t DldSysUndefSymbol;
    const std::uint32_t undef = static_cast<std::uint32_t>(DldSysUndefSymbol);

    // 0x40137A04..0x40137A20.
    const std::int32_t subThread = ::kernel::isysGetThisSubThread();  // spilled at sp+0x70
    ::manager::CharacterClass* const charClass =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subThread)))));  // s8

    PlayLwsWork* const workObj = ps2ptr<PlayLwsWork>(static_cast<std::uint32_t>(work));
    std::int32_t count = workObj->recordCount;  // a2 -- see the reload
    std::int32_t rec = workObj->records;        // s2
    // 0x40137A24 `blez a2` -- an empty or negative count skips everything and still returns -1.
    if (count <= 0)
        return -1;

    // sp+0x00..0x3F in the low-4GB arena: _SCRPlayLWS and boot_camera_lws_animation
    // take sp+0x20 / sp+0x30 as 4-byte words.
    static thread_local const std::uintptr_t s_sp = ::kernel::ps2mem::createPartition(0x40, 0x10);
    std::uint8_t* const worldPoint = reinterpret_cast<std::uint8_t*>(s_sp);  // sp+0x00: the world point
    std::uint8_t* const nodeOffset =
        reinterpret_cast<std::uint8_t*>(s_sp + 0x10);  // sp+0x10 (s7): the record's offset, then the rotated
    std::uint8_t* const recOffset = reinterpret_cast<std::uint8_t*>(s_sp + 0x20);  // sp+0x20: the same offset
    std::uint8_t* const lwsPos = reinterpret_cast<std::uint8_t*>(s_sp + 0x20);     // sp+0x20: the world point
    std::uint8_t* const geomPtr = reinterpret_cast<std::uint8_t*>(s_sp + 0x30);    // sp+0x30 (s1 in the fourth block)

    std::int32_t slotOfs = 0;  // s5, +4 per record
    std::int32_t i = 0;        // the sp+0x74 counter

    for (;;) {
        const PlayLwsEntry* const recObj = ps2ptr<PlayLwsEntry>(static_cast<std::uint32_t>(rec));
        // 0x40137A48..0x40137AA8: the record's owning script object must be the caller's.
        std::uint32_t owner = 0;
        {
            const std::uint32_t ref = static_cast<std::uint32_t>(rec + offsetof(PlayLwsEntry, ownerRef));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != undef)
                owner = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (static_cast<std::int32_t>(owner) == workObj->owner) {
            // 0x40137AB0..0x40137AE4: the offset quad, with w := 1.0f, into BOTH sp+0x10 and
            // sp+0x20 (the two `sd` pairs copy the sp+0x20 image down to sp+0x10).
            {
                float* const a = reinterpret_cast<float*>(recOffset);
                a[0] = recObj->offsetX;
                a[1] = recObj->offsetY;
                a[2] = recObj->offsetZ;
                a[3] = 1.0f;  // 0x40137AB8/BC/D4
                float* const b = reinterpret_cast<float*>(nodeOffset);
                b[0] = a[0];
                b[1] = a[1];
                b[2] = a[2];
                b[3] = a[3];
            }

            // 0x40137AE8: a0 = rec+8 -- the node spec, NOT the offset that starts at rec+0xC.
            // The body takes the ADDRESS of the packed-ref word, which is what a0 holds.
            const std::int32_t node = ::manager::GetSkeletonFocusNode(
                ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(rec + offsetof(PlayLwsEntry, nodeRef))));  // s4

            // 0x40137AF4..0x40137B28: matrix = *(charClass+0x15C) + node*64; the world point is
            // that matrix's translation row (+0x30) plus the offset rotated by it.  `vadd.xyz`
            // leaves W as the translation row's own.
            const ::kernel::Mat4* const mat = &charClass->layout.nodeMatrices4.get()[node];
            store(worldPoint, load(mat->m[3]));
            ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(nodeOffset), *mat,
                                        *reinterpret_cast<const ::kernel::Mat4*>(nodeOffset));
            {
                const vec4f a = load(worldPoint);
                const vec4f b = load(nodeOffset);
                vec4f s = vadd_xyz(a, b);
                s.w = a.w;
                store(worldPoint, s);
            }

            // ---- window 1, threshold rec+0x18 (0x40137B2C..0x40137B88) --------------------
            if (workObj->prevFrame <= recObj->spawnFrame && recObj->spawnFrame < workObj->curFrame) {
                const std::int32_t spawned = ::gamecore::resolveLinkedObjGeometry(subThread, rec);  // s1
                std::int32_t table = workObj->spawnedObjs;
                if (spawned != 0) {  // 0x40137B60
                    const std::int32_t old = *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(table + slotOfs));
                    if (old != 0) {                           // 0x40137B70 beql
                        ::kernel::isysRequestDeleteObj(old);  // 0x40137B78
                        table = workObj->spawnedObjs;         // 0x40137B80, re-read
                    }
                }
                *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(table + slotOfs)) = spawned;  // 0x40137B88
            }

            // ---- window 2, threshold rec+0x1C (0x40137B8C..0x40137BD4) --------------------
            if (workObj->prevFrame <= recObj->deleteFrame && recObj->deleteFrame < workObj->curFrame) {
                const std::int32_t table = workObj->spawnedObjs;
                const std::int32_t old = *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(table + slotOfs));
                if (old != 0) {                           // 0x40137BBC beql
                    ::kernel::isysRequestDeleteObj(old);  // 0x40137BC4
                    *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(workObj->spawnedObjs + slotOfs)) =
                        0;  // 0x40137BCC..D4
                }
            }

            // ---- window 3, threshold rec+0x24 (0x40137BD8..0x40137C74) --------------------
            if (workObj->prevFrame <= recObj->lwsFrame && recObj->lwsFrame < workObj->curFrame) {
                // 0x40137C74 is the jal's DELAY SLOT: the world point overwrites sp+0x20 BEFORE
                // the call, so a1 is the world point, not the record offset that was there.
                std::uint32_t lwsObj = 0;
                {
                    const std::uint32_t ref = static_cast<std::uint32_t>(rec + offsetof(PlayLwsEntry, lwsRef));
                    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                    const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
                    if (base != 0 && base != undef)
                        lwsObj = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                 tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                }
                store(lwsPos, load(worldPoint));
                ::gamecore::_SCRPlayLWS(
                    lwsObj, static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(lwsPos)),
                    cell::kernel::IdentityQuaternion,  // 0x40137C6C LO16 'IdentityQuaternion': its preview KERNEL cell
                    static_cast<std::uint32_t>(subThread));
            }

            // ---- window 4, threshold rec+0x2C (0x40137C78..0x40137D2C) --------------------
            if (workObj->prevFrame <= recObj->cameraLwsFrame && recObj->cameraLwsFrame < workObj->curFrame) {
                ::manager::SetGeometryPointerGlobalState(
                    reinterpret_cast<::manager::GeometryPointer*>(geomPtr),
                    ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(
                        static_cast<std::int32_t>(charClass->layout.nodeQuats.addr) + (node << 4))),
                    reinterpret_cast<const uint32_t*>(worldPoint));  // 0x40137CB0
                // 0x40137D14..0x40137D28: dead f12=0.0f dropped; a2/a3/t0 (cbPC/cbArg/cbX) are zero.
                std::uint32_t camObj = 0;
                {
                    const std::uint32_t ref = static_cast<std::uint32_t>(rec + offsetof(PlayLwsEntry, cameraLwsRef));
                    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                    const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
                    if (base != 0 && base != undef)
                        camObj = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                 tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                }
                ::manager::boot_camera_lws_animation(
                    0.0f, static_cast<std::int32_t>(camObj),
                    static_cast<int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(geomPtr))), 0, 0,
                    0);
            }

            count = workObj->recordCount;
        }

        // 0x40137D30..0x40137D48.
        slotOfs += 4;
        rec += 52;
        ++i;
        if (i >= count)
            break;  // 0x40137D44 slt
    }

    // 0x40137D54 -- inside the epilogue, on the only exit path.
    return -1;
}

}  // namespace gamecore
