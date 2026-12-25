#pragma once

#include <cstdint>
#include <cstring>
#include "anim_keyframe_decode.h"
#include "anim_track_desc_struct.h"
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

// Exact port of interpAnimVec3 (PREVIEW MANAGER 0x40230528)
// Name invented: not in the binary
// UPGRADED: mods -- interpAnimVec3 is hookable
// UNRECOVERABLE: the POSITION of the float among the five GPR parameters is not decidable
// from the binary.  PS2 EABI draws GPR and FP argument registers from INDEPENDENT pools, and
// both pools are non-empty here, FP {f12} and GPR {a0,a1,a2,a3,t0},
// so (float, out, format, data, kf0, kf1) and
// (out, format, data, kf0, kf1, float) compile to byte-identical PS2 code.  What IS decidable
// is the pool split (5 GPR + 1 FP) and the order WITHIN the GPR pool.
// The pools are NOT independent on the x64 host, so the choice DOES change generated code and
// every call site must agree.  CHOICE, per CLAUDE.md rule 8's tie-breaker ("prefer whatever
// keeps existing call sites consistent"): FLOAT-FIRST, which every body and every call site in
// the tree already uses (anim_quat_decoders.h).
// ---------------------------------------------------------------------------
void interpAnimVec3(float t, float* out, int format, void* dataPtr, int frameA, int frameB) {
    AOM_MOD_HOOK(interpAnimVec3, t, out, format, dataPtr, frameA, frameB);
    using ::vu0::ps2_fadd;
    using ::vu0::ps2_fmul;
    const float* const keyData = static_cast<const float*>(dataPtr);
    const float k = __builtin_bit_cast(float, 0x38000100u);
    if (t == 0.0f) {  // c.eq.s f12,f0
        if (keyData == nullptr)
            return;  // beq a2,zero
        out[3] = 1.0f;
        if (format == 0) {
            out[0] = keyData[0];
            out[1] = keyData[1];
            out[2] = keyData[2];
        } else if (format == 2) {  // int16 triples at *(a2+0x18), scale/offset pairs at a2[0..5]
            const std::int16_t* const tbl = ::kernel::ps2mem::ps2ptr<std::int16_t>(
                *reinterpret_cast<const std::uint32_t*>(keyData + 6) + static_cast<std::uint32_t>(frameA) * 6u);
            out[0] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(tbl[0]), keyData[1]), k),
                              keyData[0]);  // cvt.s.w; mul.s; mul.s; add.s
            out[1] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(tbl[1]), keyData[3]), k), keyData[2]);
            out[2] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(tbl[2]), keyData[5]), k), keyData[4]);
        } else {
            const float* const v =
                ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(keyData)) +
                                                static_cast<std::uint32_t>(frameA) * 12u);
            out[0] = v[0];
            out[1] = v[1];
            out[2] = v[2];
        }
        return;
    }
    // UNRECOVERABLE: the result when a2 is 0 and t is not. 0x40080638 `beq a2,zero,0x4008081c` jumps
    // straight to the lerp, which stores to out from sp+0 / sp+16, slots nothing on that path writes;
    // their contents are earlier callees' stack residue, so the disassembly cannot decide them.
    // CHOICE: store nothing; tie-breaker: a deterministic output (same choice as anim_quat_decoders.h).
    if (keyData == nullptr)
        return;
    // The EE forms each row address in 32 bits (sll/addu), so an out-of-range frame wraps inside
    // the PS2 space; host pointer arithmetic would carry it past 4 GB (0xffffffff........ reads).
    alignas(16) float fa[4], fb[4];  // sp+0 (frameA) / sp+16 (frameB)
    fa[3] = 1.0f;                    // swc1 1.0,12(sp)
    if (format == 0) {
        fa[0] = keyData[0];
        fa[1] = keyData[1];
        fa[2] = keyData[2];
    } else if (format == 2) {  // int16 triples at *(a2+0x18), scale/offset pairs at a2[0..5]
        const std::int16_t* const tbl = ::kernel::ps2mem::ps2ptr<std::int16_t>(
            *reinterpret_cast<const std::uint32_t*>(keyData + 6) + static_cast<std::uint32_t>(frameA) * 6u);
        fa[0] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(tbl[0]), keyData[1]), k),
                         keyData[0]);  // cvt.s.w; mul.s; mul.s; add.s
        fa[1] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(tbl[1]), keyData[3]), k), keyData[2]);
        fa[2] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(tbl[2]), keyData[5]), k), keyData[4]);
    } else {
        const float* const v =
            ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(keyData)) +
                                            static_cast<std::uint32_t>(frameA) * 12u);
        fa[0] = v[0];
        fa[1] = v[1];
        fa[2] = v[2];
    }
    fb[3] = 1.0f;  // swc1 1.0,28(sp)
    if (format == 0) {
        fb[0] = keyData[0];
        fb[1] = keyData[1];
        fb[2] = keyData[2];
    } else if (format == 2) {  // int16 triples at *(a2+0x18), scale/offset pairs at a2[0..5]
        const std::int16_t* const tbl = ::kernel::ps2mem::ps2ptr<std::int16_t>(
            *reinterpret_cast<const std::uint32_t*>(keyData + 6) + static_cast<std::uint32_t>(frameB) * 6u);
        fb[0] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(tbl[0]), keyData[1]), k),
                         keyData[0]);  // cvt.s.w; mul.s; mul.s; add.s
        fb[1] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(tbl[1]), keyData[3]), k), keyData[2]);
        fb[2] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(tbl[2]), keyData[5]), k), keyData[4]);
    } else {
        const float* const v =
            ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(keyData)) +
                                            static_cast<std::uint32_t>(frameB) * 12u);
        fb[0] = v[0];
        fb[1] = v[1];
        fb[2] = v[2];
    }
    // 0x4008081c..0x40080838: vsubbc.w.x vf8 = 1 - t; vmulabc.xyz.x ACC = B * t; vmaddbc.xyz.w vf5 += A * (1 - t).
    ::vu0::store(out,
                 ::vu0::vmove_xyz(::vu0::load(fb),
                                  ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(fb), ::vu0::qmtc2(t)), ::vu0::load(fa),
                                                   ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(t)))));
}

// Exact port of interpAnimPosKeyframeQuat (RETAIL MANAGER 0x40234A90), unnamed FUN_40234a90
// Name invented: not in the binary
// UPGRADED: mods -- interpAnimPosKeyframeQuat is hookable
// The retail dispatcher's types 0x1E/0x1F, which preview decoded inline.
void interpAnimPosKeyframeQuat(float time, std::uint32_t* out, int dataPtr, short count) {
    AOM_MOD_HOOK(interpAnimPosKeyframeQuat, time, out, dataPtr, count);
    float t = time;
    if (static_cast<float>(count) < t) {
        int m;
        if (count == 1) {
            m = ::vu0::ps2_cvt_w_s(t);
        } else {
            const int countM1 = count - 1;
            m = countM1 * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(t, static_cast<float>(countM1)));
        }
        t = t - static_cast<float>(m);
    }
    const int idx = ::vu0::ps2_cvt_w_s(t);
    const float frac = t - static_cast<float>(idx);
    const ::manager::AnimTrackDesc* d =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimTrackDesc>(static_cast<std::uint32_t>(dataPtr));
    interpAnimVec3(frac, reinterpret_cast<float*>(out), static_cast<std::int8_t>(d->channelTypeBytes[2]),
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(d->posData))), idx,
                   idx + 1);

    const int quatType = static_cast<std::int8_t>(d->channelTypeBytes[1]);
    const std::uint32_t quatData = static_cast<std::uint32_t>(d->quatData);
    float* qOut = reinterpret_cast<float*>(out + 4);
    if (frac == 0.0f) {
        if (quatData != 0)
            decodeAnimKeyframeQuat(qOut, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData), idx);
        return;
    }
    // UNRECOVERABLE: the lerp when quatData is 0 reads sp+0/sp+16, which nothing on that path writes.
    // CHOICE: store nothing, as interpAnimVec3 does for its own null data.
    if (quatData == 0)
        return;
    alignas(16) float qA[4], qB[4];
    decodeAnimKeyframeQuat(qA, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData), idx);
    decodeAnimKeyframeQuat(qB, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData), idx + 1);
    ::vu0::store(qOut, ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(qB), ::vu0::qmtc2(frac)), ::vu0::load(qA),
                                        ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac))));
}

// Exact port of interpAnimQuatSmallFrames (RETAIL MANAGER 0x40234C08)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40231130 -- a one-frame track wraps by the integer part
// UPGRADED: mods -- interpAnimQuatSmallFrames is hookable
void interpAnimQuatSmallFrames(float time, std::uint32_t* out, int dataPtr, short count) {
    AOM_MOD_HOOK(interpAnimQuatSmallFrames, time, out, dataPtr, count);
    float t = time;
    if (static_cast<float>(count) < t) {
        int m;
        if (count == 1) {
            m = ::vu0::ps2_cvt_w_s(t);
        } else {
            const int countM1 = count - 1;
            m = countM1 * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(t, static_cast<float>(countM1)));
        }
        t = t - static_cast<float>(m);
    }
    const int idx = ::vu0::ps2_cvt_w_s(t);
    const float frac = t - static_cast<float>(idx);
    const ::manager::AnimTrackDesc* d =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimTrackDesc>(static_cast<std::uint32_t>(dataPtr));
    interpAnimVec3(frac, reinterpret_cast<float*>(out), static_cast<std::int8_t>(d->channelTypeBytes[2]),
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(d->posData))), idx,
                   idx + 1);

    const int quatType = static_cast<std::int8_t>(d->channelTypeBytes[1]);
    const std::uint32_t quatData = static_cast<std::uint32_t>(d->quatData);
    float* qOut = reinterpret_cast<float*>(out + 4);
    if (frac == 0.0f) {
        if (quatData != 0)
            decodeAnimKeyframeQuat(qOut, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData), idx);
    } else if (quatData != 0) {
        // UNRECOVERABLE: with quatData 0 the lerp reads unwritten sp+0/sp+16. CHOICE: store nothing.
        alignas(16) float qA[4], qB[4];
        decodeAnimKeyframeQuat(qA, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData), idx);
        decodeAnimKeyframeQuat(qB, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData), idx + 1);
        ::vu0::store(qOut, ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(qB), ::vu0::qmtc2(frac)), ::vu0::load(qA),
                                            ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac))));
    }

    interpAnimVec3(frac, reinterpret_cast<float*>(out + 8), static_cast<std::int8_t>(d->channelTypeBytes[0]),
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(d->scaleData))), idx,
                   idx + 1);
}

}  // namespace manager
