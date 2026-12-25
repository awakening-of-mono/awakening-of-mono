#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include "../../kernel/pad/ios_pad_data_struct.h"
#include "../animation/anime_table_sheet_struct.h"
#include "../character/control_def_rec_struct.h"
#include "../util/two_way_link_struct.h"
#include "../../kernel/platform/coop_options_backend.h"

// ---------------------------------------------------------------------------
// Emitted-target decls (exact-match precedents; see each adapter's note).
// ---------------------------------------------------------------------------
namespace manager {
// se_request.h — sePlay3D (0x402D12F0).
std::int32_t sePlay3D(std::int32_t soundHandle, std::uint32_t tickParamSrc, std::uint32_t deleteHookArg,
                      std::uint32_t deleteHook);
std::int64_t CreateSubLinkObjByGeometryPointer(std::int64_t geoPtr, std::int32_t geoSize);
}  // namespace manager

int32_t kickLWS(uint8_t* layoutClass, int32_t a1, int32_t gp, int32_t targetObj, int32_t a4, int32_t triggerObj);

// iosCopyMatrix (KERNEL 0x4000C918) — extern "C" body at link/bridges/render_chain.h.

// testGetCamPos (GAMECORE 0x4010A500), the sect=0 import shockRequestCalcVol jals (reloc
// @0x402c49f4) -- body in gamecore/debug/camdebug_monitor_test.h.
namespace gamecore {
inline void* testGetCamPos(void* outQuad, std::uint8_t* matDst);
}

namespace kernel {
namespace ios {
inline std::int32_t Shock_Request(std::int32_t padData, std::int32_t seId, std::uint32_t patternWord, std::int32_t seq,
                                  std::int32_t flags);
}
}

namespace manager {
extern int32_t DldSysUndefSymbol;
}  // DldSysUndefSymbol sentinel VALUE

namespace {

// Exact port of checkControlDefRowByStatus (RETAIL MANAGER 0x4024EC80), unnamed FUN_4024a4a8, the per-row condition evaluator
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024A4A8 -- the ranged-float row kind is 81 (preview 80)
inline bool checkControlDefRowByStatus(const std::uint8_t* statusRaw, const std::uint8_t* rowRaw) {
    const ::manager::ControlCheckStatus* const status =
        reinterpret_cast<const ::manager::ControlCheckStatus*>(statusRaw);
    const ::manager::ControlDef* const row = reinterpret_cast<const ::manager::ControlDef*>(rowRaw);
    const std::int32_t kind = row->conditionKind;
    const std::int64_t mask = row->mask;
    const std::int64_t cmp64 = row->compareValue;
    const float fLo = row->lowerLimit;
    const float fHi = row->upperLimit;
    const std::int32_t invert = row->invert;

    bool matched = false;
    if (kind == 4) {  // beq v1,4 -> 0x4009a500
        if (status->surfaceValid != 0) {
            const std::int64_t v = status->surfaceAttribute & mask;
            if (cmp64 < 0) {       // bgez t0 inverse
                matched = v != 0;  // bnel v0,zero -> a3=1
            } else {
                matched = v == cmp64;  // beql v0,t0 -> a3=1
            }
        }
    } else if (kind == 2) {  // beq v1,2 -> 0x4009a538
        if (status->surfaceValid != 0) {
            const float slopeDeg = status->surfaceSlopeDegree;
            const bool loOk = fLo < -180.0f || fLo <= slopeDeg;  // c.olt/c.ole + bc1fl
            const bool hiOk = fHi < -180.0f || slopeDeg <= fHi;
            matched = loOk && hiOk;  // beq v1,0 / bnel v0,0
        }
    } else if (kind == 81) {  // 4024ecb0 addiu v0,zero,81 / 4024ecc8 beq v1,v0
        if (status->groundValid != 0) {
            const float s20 = status->heightAboveGround;
            const bool loOk = fLo < -10000.0f || fLo <= s20;
            const bool hiOk = fHi < -10000.0f || s20 <= fHi;
            matched = loOk ? hiOk : false;  // movn a3,v0,v1
        }
    }
    // sltiu v0,a3,1 ; movn v0,a3,a1  ->  invert ? a3 : !a3
    return (invert != 0) ? matched : !matched;
}

}  // namespace (file-local helpers)

namespace manager {

// Exact port of InitTwoWayLink (PREVIEW MANAGER 0x402C12F0)
// UPGRADED: mods -- InitTwoWayLink is hookable
void InitTwoWayLink(std::uint8_t* link, std::uint8_t* owner) {
    AOM_MOD_HOOK(InitTwoWayLink, link, owner);
    ::manager::TwoWayLinkNode* const node = reinterpret_cast<::manager::TwoWayLinkNode*>(link);
    node->data =  // sw a1,8(a0)
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(owner)));
    node->next = 0;  // sw zero,4(a0)
    node->prev = 0;  // sw zero,0(a0)
}

// Exact port of AddLayoutObjSubLink (PREVIEW MANAGER 0x4026F888)
// UPGRADED: mods -- AddLayoutObjSubLink is hookable
void AddLayoutObjSubLink(std::int32_t slot, std::int64_t obj) {
    AOM_MOD_HOOK(AddLayoutObjSubLink, slot, obj);
    uint8_t* const lc = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(slot))));  // jal 0x26f1a0
    ::manager::AddTwoWayLinkNext(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(lc + offsetof(::manager::LayoutClass, childLinks))),
        static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(GetSubLinkClass(static_cast<int>(obj)))));  // jal 0x28fb98; j 0x2c1300
}

void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* quat, void* vec);

}  // namespace manager

extern "C" {

// Exact port of shockRequestCalcVol (RETAIL MANAGER 0x402D25F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C4978 -- no request while the word at 0x40322B54 is set
// UPGRADED: coop -- in player 2's context the request tests its Vibration and goes to port 1's pad
// UPGRADED: mods -- shockRequestCalcVol is hookable
void shockRequestCalcVol(std::int32_t node, std::uint8_t* vec) {
    AOM_MOD_HOOK(shockRequestCalcVol, node, vec);
    const ::manager::ShockList* const n =
        ::kernel::ps2mem::ps2ptr<::manager::ShockList>(static_cast<std::uint32_t>(node));

    std::uint8_t tmpl[4];  // sp+0..3
    std::memcpy(tmpl, ::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::manager::shockRequestTemplate),
                4);  // lwl/lwr/swl/swr

    const std::int16_t seId = n->shockId;  // lh s2,4(a3) (delay)

    if ((n->flags & 1u) == 1u) {                              // lhu/andi/bne
        const float inner = n->innerRadius;
        const float outer = n->outerRadius;
        const float innerSq = ::vu0::ps2_fmul(inner, inner);
        const float outerSq = ::vu0::ps2_fmul(outer, outer);

        alignas(16) std::uint8_t camPos[16];                  // sp+16
        alignas(16) std::uint8_t camScratch[64];              // sp+32 (Mat4)
        (void)::gamecore::testGetCamPos(camPos, camScratch);  // jal import

        // vsub.xyz; vmul.xyz vf7,vf7,vf7; vaddbc.x.y; vaddbc.x.z; qmfc2 (X lane)
        const ::vu0::vec4f d = ::vu0::vsub(::vu0::load(vec), ::vu0::load(camPos));
        const float dist2 = ::vu0::dot3(d, d);

        if (!(dist2 < innerSq)) {  // c.olt.s/bc1t
            if (!(dist2 < outerSq))
                return;                                              // c.olt.s/bc1f -> v0=0
            const float bandSq = ::vu0::ps2_fsub(outerSq, innerSq);  // sub.s f3,f21,f20
            float fadeT = ::vu0::ps2_fsub(dist2, innerSq);           // sub.s f0,f0,f20
            fadeT = ::vu0::ps2_div(fadeT, bandSq);                   // div.s
            float fadeAlpha = ::vu0::ps2_fsub(1.0f, fadeT);          // sub.s (0x3f800000)
            fadeAlpha = ::vu0::ps2_fmul(fadeAlpha, 255.0f);          // mul.s (0x437f0000)
            tmpl[2] = static_cast<std::uint8_t>(                     // cvt.w.s; sb v0,2(sp)
                static_cast<std::int32_t>(fadeAlpha));               // EE cvt = truncate
        }
        // dist2 < f20 falls through with the template byte unmodified.
    }

    // --- request section (0x40114a78) ---
    const std::int32_t p = reinterpret_cast<std::int32_t&>(vibrationEnableWorkAdrs());  // lw v0,12576(0x4032)
    if (p == 0)
        return;  // beql -> ret s3(0)
    if (::kernel::platform::coop::vibrationOn(*::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(p))) ==
        0)
        return;  // lw v0,0(v0); beq
    if (*::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::shockManagerVibePause) != 0)
        return;          // 402d270c lw / 402d2710 bne
    std::uint32_t word;  // lw a3,0(sp)
    std::memcpy(&word, tmpl, 4);
    const std::int32_t cnt = shockRequestCount();  // lw v0,(0x40313128)
    *reinterpret_cast<std::int32_t*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(cell::manager::shockRequestCount)) =
        cnt + 1;  // sw v0+1
    (void)::kernel::ios::Shock_Request(
        ::kernel::platform::coop::shockPadData(
            static_cast<std::int32_t>(cell::kernel::iosDefaultPadData + offsetof(::kernel::IosPadData, shockList))),
        seId, word, cnt, 0);
}

// Exact port of CheckControlDefByStatus (PREVIEW MANAGER 0x4024C9B8)
// UPGRADED: mods -- CheckControlDefByStatus is hookable
std::int32_t CheckControlDefByStatus(std::uint8_t* status, std::int32_t def) {
    AOM_MOD_HOOK(CheckControlDefByStatus, status, def);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t ref = static_cast<std::uint32_t>(def);
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
    std::uint32_t row = (base != 0 && base != static_cast<std::uint32_t>(::manager::DldSysUndefSymbol))
                            ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                            : 0u;
    while (*ps2ptr<std::int32_t>(row) != 1) {
        if (checkControlDefRowByStatus(status, ps2ptr<std::uint8_t>(row)) == 0)  // jal 0x4024A4A8
            return 0;
        row += 0x30u;
    }
    return 1;
}

}  // extern "C"
