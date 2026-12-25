#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/math/quaternion.h"  // kernel::GetStabYRotQuaternion (0x4000e200) — integration fix
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../character/character_class_struct.h"

// ===========================================================================
// Real-body decls (provided by their own headers in the integrated TU).
// ===========================================================================
namespace manager {

// GetCharaRootDynamics (0x4025a0b8): real body in get_chara_root_dynamics_subtree.h.
void GetCharaRootDynamics(std::uint32_t f12bits, std::uint32_t f13bits, std::uint32_t f14bits, std::uint32_t f15bits,
                          std::int64_t charObjArg, std::int32_t tagParam, std::int32_t useCollFinder,
                          std::int32_t windFlag, void* srcVecPtr_in, std::uint8_t* rootDynMove);

void GetCharaRootDynamicsAfter(std::uint8_t* cc, std::int32_t parentTypeTag, float dt, float blendFactor);

}  // namespace manager

// KERNEL leaf callees for the (3) fresh RE — real ported bodies:
//   0x400117A0 iosGetStabXZVector(out, in)     — copy, zero Y, normalize XZ
//   0x4000E200 GetStabYRotQuaternion(out, q)   — Y-stabilized rotation quaternion
namespace kernel {
void iosGetStabXZVector(float* out, const float* in);
void GetStabYRotQuaternion(float* out, const float* q);
}

// DldSysUndefSymbol sentinel (*(0x40032f94); 0 in the unwired preview). The
// option-node back-ref decode compares the resolved parent against it.
namespace manager {
extern std::int32_t DldSysUndefSymbol;
}

namespace manager {

// Exact port of charrootdyn_acceptMotionRootOffset (RETAIL MANAGER 0x40259198)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402545D8 -- character class offsets
// UPGRADED: mods -- charrootdyn_acceptMotionRootOffset is hookable
inline void charrootdyn_acceptMotionRootOffset(float* outOffset, ::manager::CharacterClass* charClass,
                                               float deltaTime) {
    AOM_MOD_HOOK(charrootdyn_acceptMotionRootOffset, outOffset, charClass, deltaTime);
    using namespace vu0;

    using ::kernel::ps2mem::ps2ptr;

    ::manager::CharacterClass* const cc = charClass;
    float* const outV = outOffset;

    // ----- 1. read + consume the motion-root-offset quad -----
    float* offSrc = &cc->requestedRootOffset[0];
    vec4f off = {offSrc[0], offSrc[1], offSrc[2], offSrc[3]};
    offSrc[0] = 0.0f;
    offSrc[1] = 0.0f;
    offSrc[2] = 0.0f;
    offSrc[3] = 0.0f;
    const float lenSq = dot3(off, off);  // vmul.xyz; vaddbc.x.y; vaddbc.x.z
    if (!(lenSq > 0.0f)) {               // c.olt.s f0(0),f1(lenSq); bc1f -> zero
        outV[0] = 0.0f;
        outV[1] = 0.0f;
        outV[2] = 0.0f;
        outV[3] = 0.0f;  // sq zero,0(s2)
        return;
    }

    // ----- 2. resolve resource entry s1 (option-node back-ref decode) -----
    std::int32_t resEntry = 0;
    {
        const std::int32_t base = static_cast<std::int32_t>(cc->animation.curAnimation.addr);  // 400a4634 lw v0,448(a3)
        if (base != 0) {  // 400a4638 beq v0,zero -> branch B
            // 400a463c addiu v1,v0,32
            {
                const std::uint32_t ref = static_cast<std::uint32_t>(base) + 0x20u;
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
                    resEntry =
                        static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
            }
        }
        if (resEntry == 0) {  // 400a469c beq s1,zero -> branch B
            const std::int32_t baseB = static_cast<std::int32_t>(cc->classDef) + 0xB0;
            // 400a484c addiu v1,v1,176
            {
                const std::uint32_t ref = static_cast<std::uint32_t>(baseB);
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
                    resEntry =
                        static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
            }
            if (resEntry == 0) {  // 400a48a4 beq s1,zero,0x400a4a78
                outV[0] = 0.0f;
                outV[1] = 0.0f;
                outV[2] = 0.0f;
                outV[3] = 0.0f;  // sq zero,0(s2)
                return;
            }
        }
    }

    // ----- 3. transform -----
    // v = stabXZ(offset)
    float stab[4];
    const float offArr[4] = {off.x, off.y, off.z, off.w};
    ::kernel::iosGetStabXZVector(stab, offArr);  // jal 0x400117a0
    // q = Y-stabilized rotation quaternion of the character quaternion *(cc+0x13C)
    float yq[4];
    ::kernel::GetStabYRotQuaternion(
        yq, reinterpret_cast<const float*>(ps2ptr<std::uint8_t>(cc->layout.quatPtr.addr)));  // jal 0x4000e200
    // M = rows of yq with vf0 as row 3 (sp+32..sp+80); inv = its rigid inverse (sp+96..sp+144).
    vec4f r0, r1, r2;
    quat_matrix_rows(load(yq), r0, r1, r2);
    vec4f vf28 = vmulbc_xyz_x(VF00, vsubbc_w(VF00, VF00));
    vf28.w = vsub(vf28, vf28).w;
    const vec4f c0 = {r0.x, r1.x, r2.x, VF00.x};  // pextlw/pextuw/pcpyld/pcpyud with vf0 as row 3
    const vec4f c1 = {r0.y, r1.y, r2.y, VF00.y};
    const vec4f c2 = {r0.z, r1.z, r2.z, VF00.z};
    vec4f it = mat4_mul_vec4(c0, c1, c2, VF00, vf28);
    it.w = vsub(it, it).w;
    it.w = vadd(it, VF00).w;

    const float* const s1f = reinterpret_cast<const float*>(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(resEntry)));
    const vec4f v = vmulbc_xyz_x(load(stab), qmtc2(ps2_fmul(s1f[0], deltaTime)));  // mul.s; vmulbc.xyz.x

    vec4f t = mat4_mul_vec4(c0, c1, c2, it, v);
    t.z = ps2_fmul(t.z, (0.0f <= t.z) ? s1f[1] : s1f[2]);
    // Same shape at 400a4828/400a482c (raw 0x45020084, also BC1FL): taken (t.x < 0) runs
    // 400a4830 `lwc1 f0,16(s1)`; not taken falls into 400a4834 `beq zero,zero` whose
    // ALWAYS-RUN delay slot 400a4838 is `lwc1 f0,12(s1)`.
    t.x = ps2_fmul(t.x, (0.0f <= t.x) ? s1f[3] : s1f[4]);

    store(outV, mat4_mul_vec4(r0, r1, r2, VF00, t));  // sqc2 vf10,0(s2)
}

}  // namespace manager
