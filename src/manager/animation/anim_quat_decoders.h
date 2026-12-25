#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/memory/ps2_memory.h"
#include "anim_track_desc_struct.h"

// ---- already-ported leaf callees ------------------------------------------
// decodeAnimKeyframeQuat (0x4022e1a0) — per-node compressed-quat keyframe decoder
//   (extern "C" inline, anim_keyframe_decode.h).
extern "C" std::int32_t decodeAnimKeyframeQuat(float* out, std::int32_t type, void* motionData, std::int32_t frameIdx);
inline void unpackPositionData(float* outPos, std::int32_t format, float* track,
                               std::int32_t frameIdx);  // 0x4022f850

namespace manager {
void interpAnimVec3(float t, float* outVec4, int format, void* posData, int keyframe0, int keyframe1);  // 0x40230528
}  // namespace manager

// UNRECOVERABLE: what the decoders store to a quaternion or scale channel whose data pointer is 0
// while the frame fraction is nonzero. The `beq aX,zero` at 0x40080b6c / 0x40080bf8 skips only
// the decode calls; the lerp at 0x40080b98 / 0x40080c24 still runs and stores, on stack slots
// (sp+0/16, sp+32/48) that nothing in the function writes on that path, so their contents come
// from earlier callees and the disassembly cannot decide them. CHOICE: skip the store and leave
// the channel as the caller left it, as every decoder in this file does; tie-breaker: a
// deterministic output, since a value made of stack residue cannot be reproduced on the host.

// Exact port of interpAnimKeyframeQuat (RETAIL MANAGER 0x40234340)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40230A78 -- a one-frame track wraps the time by its integer part
namespace manager {
void interpAnimKeyframeQuat(float time, std::uint32_t* out, int descriptor, short count) {
    if (static_cast<float>(count) < time) {
        const int m = count - 1;
        const int k =
            count == 1 ? ::vu0::ps2_cvt_w_s(time) : m * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(time, static_cast<float>(m)));
        time = ::vu0::ps2_fsub(time, static_cast<float>(k));
    }
    const int idx = ::vu0::ps2_cvt_w_s(time);                           // cvt.w.s
    const float frac = ::vu0::ps2_fsub(time, static_cast<float>(idx));  // sub.s f20
    int idx1 = idx + 1;

    const ::manager::AnimTrackDesc* d =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimTrackDesc>(static_cast<std::uint32_t>(descriptor));
    int posType = static_cast<int>(d->channelTypeHalves[1]) & kAnimChannelTypeMask;  // lh+2 &0xf
    std::int32_t posData = d->posData;                                               // lw 4
    std::int32_t w0 = static_cast<std::int32_t>(d->channelTypes);                    // lw 0
    std::int32_t quatData = d->quatData;                                             // lw 8 (s3+8)
    std::int32_t scaleData = d->scaleData;                                           // lw 0xc
    std::uint8_t quatType = static_cast<std::uint8_t>((w0 >> kAnimQuatTypeShift) & kAnimChannelTypeMask);  // sra 8 &0xf
    std::uint8_t scaleType = static_cast<std::uint8_t>(w0 & kAnimChannelTypeMask);                         // andi &0xf

    float* fout = reinterpret_cast<float*>(out);

    // --- position channel (out+0) ---
    interpAnimVec3(frac, fout, posType,
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(posData))), idx,
                   idx1);

    // --- quaternion channel (out+0x10) ---
    float* q = fout + 4;
    if (frac == 0.0f) {
        if (quatData != 0)
            decodeAnimKeyframeQuat(reinterpret_cast<float*>(q), quatType,
                                   ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx);
    } else if (quatData != 0) {
        float qa[4], qb[4];
        decodeAnimKeyframeQuat(reinterpret_cast<float*>(qa), quatType,
                               ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx);
        decodeAnimKeyframeQuat(reinterpret_cast<float*>(qb), quatType,
                               ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx1);
        ::vu0::store(
            q, ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(qb), ::vu0::qmtc2(frac)), ::vu0::load(qa),
                                ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac))));  // vsubbc.w.x; vmulabc.x; vmaddbc.w
    }

    // --- scale channel (out+0x20) ---
    if (scaleData != 0) {
        if (frac == 0.0f) {
            unpackPositionData(reinterpret_cast<float*>(fout + 8), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx);
        } else {
            alignas(16) float sa[4], sb[4];  // sp+32 / sp+48
            unpackPositionData(reinterpret_cast<float*>(sa), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx);
            unpackPositionData(reinterpret_cast<float*>(sb), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx1);
            ::vu0::store(fout + 8,
                         ::vu0::vmove_xyz(
                             ::vu0::load(sb),
                             ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(sb), ::vu0::qmtc2(frac)), ::vu0::load(sa),
                                              ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac)))));  // .xyz lanes
        }
    }
}
}  // namespace manager

// Exact port of interpAnimQuatWithOffset (RETAIL MANAGER 0x40234570)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40230C80 -- a one-frame track wraps the time by its integer part
namespace manager {
void interpAnimQuatWithOffset(float time, std::uint32_t* out, int descriptor, short count) {
    if (static_cast<float>(count) < time) {
        const int m = count - 1;
        const int k =
            count == 1 ? ::vu0::ps2_cvt_w_s(time) : m * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(time, static_cast<float>(m)));
        time = ::vu0::ps2_fsub(time, static_cast<float>(k));
    }
    const int idx = ::vu0::ps2_cvt_w_s(time);                           // cvt.w.s
    const float frac = ::vu0::ps2_fsub(time, static_cast<float>(idx));  // sub.s f20
    int idx1 = idx + 1;

    const ::manager::AnimTrackDesc* d =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimTrackDesc>(static_cast<std::uint32_t>(descriptor));
    int posType = static_cast<int>(d->channelTypeHalves[1]) & kAnimChannelTypeMask;
    std::int32_t posData = d->posData;
    std::int32_t w0 = static_cast<std::int32_t>(d->channelTypes);
    std::int32_t quatData = d->quatData;
    std::int32_t scaleData = d->scaleData;
    std::uint8_t quatType = static_cast<std::uint8_t>((w0 >> kAnimQuatTypeShift) & kAnimChannelTypeMask);
    std::uint8_t scaleType = static_cast<std::uint8_t>(w0 & kAnimChannelTypeMask);

    float* fout = reinterpret_cast<float*>(out);

    interpAnimVec3(frac, fout, posType,
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(posData))), idx,
                   idx1);

    float* q = fout + 4;
    if (frac == 0.0f) {
        if (quatData != 0)
            decodeAnimKeyframeQuat(reinterpret_cast<float*>(q), quatType,
                                   ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx);
    } else if (quatData != 0) {
        float qa[4], qb[4];
        decodeAnimKeyframeQuat(reinterpret_cast<float*>(qa), quatType,
                               ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx);
        decodeAnimKeyframeQuat(reinterpret_cast<float*>(qb), quatType,
                               ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx1);
        ::vu0::store(
            q, ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(qb), ::vu0::qmtc2(frac)), ::vu0::load(qa),
                                ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac))));  // vsubbc.w.x; vmulabc.x; vmaddbc.w
    }

    if (scaleData != 0) {
        if (frac == 0.0f) {
            unpackPositionData(reinterpret_cast<float*>(fout + 8), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx);
        } else {
            alignas(16) float sa[4], sb[4];  // sp+32 / sp+48
            unpackPositionData(reinterpret_cast<float*>(sa), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx);
            unpackPositionData(reinterpret_cast<float*>(sb), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx1);
            ::vu0::store(fout + 8,
                         ::vu0::vmove_xyz(
                             ::vu0::load(sb),
                             ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(sb), ::vu0::qmtc2(frac)), ::vu0::load(sa),
                                              ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac)))));  // .xyz lanes
        }
    }

    // --- extra trailing float (out+0x30) ---
    fout[12] = d->outRange.rateScale;  // lwc1 16(desc) ; swc1 48(out)
}
}  // namespace manager

// Exact port of interpAnimQuatBitfield (RETAIL MANAGER 0x402347A8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40230E90 -- a one-frame track wraps the time by its integer part
namespace manager {
void interpAnimQuatBitfield(float time, std::uint32_t* out, int descriptor, short count) {
    if (static_cast<float>(count) < time) {
        const int m = count - 1;
        const int k =
            count == 1 ? ::vu0::ps2_cvt_w_s(time) : m * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(time, static_cast<float>(m)));
        time = ::vu0::ps2_fsub(time, static_cast<float>(k));
    }
    const int idx = ::vu0::ps2_cvt_w_s(time);                           // cvt.w.s
    const float frac = ::vu0::ps2_fsub(time, static_cast<float>(idx));  // sub.s f20
    int idx1 = idx + 1;

    const ::manager::AnimTrackDesc* d =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimTrackDesc>(static_cast<std::uint32_t>(descriptor));
    int posType = static_cast<int>(d->channelTypeHalves[1]) & kAnimChannelTypeMask;
    std::int32_t posData = d->posData;
    std::int32_t w0 = static_cast<std::int32_t>(d->channelTypes);
    std::int32_t quatData = d->quatData;
    std::int32_t scaleData = d->scaleData;
    int quatType = (w0 >> kAnimQuatTypeShift) & kAnimChannelTypeMask;  // sra 8 &0xf
    std::uint8_t scaleType = static_cast<std::uint8_t>(w0 & kAnimChannelTypeMask);

    float* fout = reinterpret_cast<float*>(out);

    // --- position channel (out+0) ---
    interpAnimVec3(frac, fout, posType,
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(posData))), idx,
                   idx1);

    // --- quaternion channel (out+0x10): inline vec4 keyframe read ---
    float* q = fout + 4;
    if (frac == 0.0f) {
        if (quatData != 0)
            std::memcpy(q,
                        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)) +
                            (quatType != 0 ? idx * 16 : 0),
                        16);
    } else if (quatData != 0) {
        float qa[4], qb[4];
        std::memcpy(qa,
                    ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)) +
                        (quatType != 0 ? idx * 16 : 0),
                    16);
        std::memcpy(qb,
                    ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)) +
                        (quatType != 0 ? idx1 * 16 : 0),
                    16);
        ::vu0::store(
            q, ::vu0::vmove_xyz(::vu0::load(qb),
                                ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(qb), ::vu0::qmtc2(frac)), ::vu0::load(qa),
                                                 ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac)))));  // .xyz lanes
    }

    // --- scale channel (out+0x20) ---
    if (scaleData != 0) {
        if (frac == 0.0f) {
            unpackPositionData(reinterpret_cast<float*>(fout + 8), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx);
        } else {
            alignas(16) float sa[4], sb[4];  // sp+32 / sp+48
            unpackPositionData(reinterpret_cast<float*>(sa), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx);
            unpackPositionData(reinterpret_cast<float*>(sb), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx1);
            ::vu0::store(fout + 8,
                         ::vu0::vmove_xyz(
                             ::vu0::load(sb),
                             ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(sb), ::vu0::qmtc2(frac)), ::vu0::load(sa),
                                              ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac)))));  // .xyz lanes
        }
    }
}
}  // namespace manager

// Exact port of interpAnimQuatFormat21to23 (RETAIL MANAGER 0x40235C70)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40232090 -- a one-frame track wraps the time by its integer part
namespace manager {
void interpAnimQuatFormat21to23(float time, std::uint32_t* out, int descriptor, short count) {
    if (static_cast<float>(count) < time) {
        const int m = count - 1;
        const int k =
            count == 1 ? ::vu0::ps2_cvt_w_s(time) : m * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(time, static_cast<float>(m)));
        time = ::vu0::ps2_fsub(time, static_cast<float>(k));
    }
    const int idx = ::vu0::ps2_cvt_w_s(time);                           // cvt.w.s
    const float frac = ::vu0::ps2_fsub(time, static_cast<float>(idx));  // sub.s f20
    int idx1 = idx + 1;

    const ::manager::AnimTrackDesc* d =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimTrackDesc>(static_cast<std::uint32_t>(descriptor));
    int posType = static_cast<int>(d->channelTypeBytes[2]);  // lbu 2 (full byte)
    std::int32_t posData = d->posData;
    std::int32_t w0 = static_cast<std::int32_t>(d->channelTypes);
    std::int32_t quatData = d->quatData;
    std::int32_t scaleData = d->scaleData;
    std::uint8_t quatType = d->channelTypeBytes[1];                 // lbu 1 (full byte)
    std::uint8_t scaleType = static_cast<std::uint8_t>(w0 & 0xff);  // andi 0xff

    float* fout = reinterpret_cast<float*>(out);

    // --- position channel (out+0) ---
    interpAnimVec3(frac, fout, posType,
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(posData))), idx,
                   idx1);

    // --- quaternion channel (out+0x10): full-xyzw lerp via decodeAnimKeyframeQuat ---
    float* q = fout + 4;
    if (frac == 0.0f) {
        if (quatData != 0)
            decodeAnimKeyframeQuat(reinterpret_cast<float*>(q), quatType,
                                   ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx);
    } else if (quatData != 0) {
        float qa[4], qb[4];
        decodeAnimKeyframeQuat(reinterpret_cast<float*>(qa), quatType,
                               ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx);
        decodeAnimKeyframeQuat(reinterpret_cast<float*>(qb), quatType,
                               ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx1);
        ::vu0::store(
            q, ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(qb), ::vu0::qmtc2(frac)), ::vu0::load(qa),
                                ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac))));  // vsubbc.w.x; vmulabc.x; vmaddbc.w
    }

    // --- scale channel into stack scratch, then event-extension epilogue ---
    float scale[4] = {0.0f, 0.0f, 0.0f, 0.0f};  // sp+32 scratch (vec4)
    if (scaleData != 0) {
        if (frac == 0.0f) {
            unpackPositionData(reinterpret_cast<float*>(scale), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx);
        } else {
            alignas(16) float sa[4], sb[4];  // sp+32 / sp+48
            unpackPositionData(reinterpret_cast<float*>(sa), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx);
            unpackPositionData(reinterpret_cast<float*>(sb), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx1);
            ::vu0::store(scale,
                         ::vu0::vmove_xyz(
                             ::vu0::load(sb),
                             ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(sb), ::vu0::qmtc2(frac)), ::vu0::load(sa),
                                              ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac)))));  // .xyz lanes
        }
    }

    float sz = scale[2];  // lwc1 40(sp) = scale.z
    fout[8] = scale[0];   // swc1 32(out) = scale.x
    fout[9] = scale[1];   // swc1 36(out) = scale.y

    if (sz >= 0.0f) {  // c.ole.s 0.0,sz ; bc1f
        // float -> unsigned int (lui 0x4f00 = 2^31 bias idiom).
        std::uint32_t a = static_cast<std::uint32_t>(sz);
        fout[12] = static_cast<float>((a >> 16) & 0xff);              // swc1 48(out)
        fout[11] = static_cast<float>((a >> 8) & 0xff);               // swc1 44(out)
        fout[10] = static_cast<float>(a & 0xff);                      // swc1 40(out)
    } else {                                                          // 0x400822e8 branch
        fout[12] = static_cast<float>(d->clipGameLight.color.blue);   // lbu 0x1d -> 48(out)
        fout[11] = static_cast<float>(d->clipGameLight.color.green);  // lbu 0x1e -> 44(out)
        fout[10] = static_cast<float>(d->clipGameLight.color.red);    // lbu 0x1f -> 40(out)
    }

    // --- common epilogue (0x40082318): nibble pair + three trailing floats ---
    std::uint8_t* bout = reinterpret_cast<std::uint8_t*>(out);
    bout[0x34] = static_cast<std::uint8_t>(d->clipGameLight.color.flagNibbles >> 4);  // dsrl 4 ; sb 52(out)
    bout[0x35] =
        static_cast<std::uint8_t>((d->clipGameLight.color.flagNibblesWord) & 0xf);  // lw 0x1c &0xf ; sb 53(out)
    fout[14] = d->clipGameLight.coneOuterCos;                                       // lwc1 16(desc) -> 56(out)
    fout[15] = d->clipGameLight.coneInnerCos;                                       // lwc1 20(desc) -> 60(out)
    fout[16] = d->clipGameLight.clipRange;                                          // lwc1 24(desc) -> 64(out)
}
}  // namespace manager

#include <cstdint>
#include <cmath>

namespace manager {

// ---- already-ported leaf callees (canonical bodies live in the TU via the
//      runtime.h include chain; declared here with their REAL ABIs so the
//      symbols match the existing definitions exactly). ----

// interpAnimVec3 (0x40230528): vec3 keyframe interp into out[0..3] (out[3]=1.0).
//   (float t, float* out, int fmt, void* data, int kf0, int kf1).
void interpAnimVec3(float t, float* outVec4, int format, void* posData, int keyframe0, int keyframe1);
// decodeAnimKeyframeQuat (0x4022e1a0): quaternion at a single frame.
//   (float* out, int32_t type, void* data, int32_t frame).
extern "C" std::int32_t decodeAnimKeyframeQuat(float* out, std::int32_t type, void* motionData, std::int32_t frameIdx);

}  // namespace manager

inline void unpackPositionData(float* outPos, std::int32_t format, float* track,
                               std::int32_t frameIdx);  // 0x4022f850

namespace manager {
int32_t checkAnimationEventsInRange(float curFrame, float prevFrame, std::uint8_t* outFlags, std::int32_t format,
                                    void** rangeDataRef);
}  // namespace manager

namespace manager {}  // namespace manager

// Exact port of decodeAnimPosQuatEvent (RETAIL MANAGER 0x402340E8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40230848 -- a one-frame track wraps the time by its integer part
// UPGRADED: mods -- decodeAnimPosQuatEvent is hookable
extern "C" void decodeAnimPosQuatEvent(float* out, void* descriptor, int count, float curTime,
                                       float prevTime) {  // 0x40230848
    AOM_MOD_HOOK(decodeAnimPosQuatEvent, out, descriptor, count, curTime, prevTime);
    const ::manager::AnimTrackDesc* d = reinterpret_cast<const ::manager::AnimTrackDesc*>(descriptor);

    // 0x40080878: frame range-reduction when (float)count < curTime.
    float t = curTime;
    if (static_cast<float>(count) < t) {  // c.olt.s f0,f21
        const int countM1 = count - 1;
        const int k = count == 1 ? ::vu0::ps2_cvt_w_s(t)
                                 : countM1 * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(t, static_cast<float>(countM1)));
        t = t - static_cast<float>(k);
    }
    int idx = ::vu0::ps2_cvt_w_s(t);           // 0x400808d8 s1
    float frac = t - static_cast<float>(idx);  // 0x40080900/04 f20

    // Channel 1 — position into out[0..3] (a0 = out).
    std::uint8_t posType = d->channelTypeBytes[2];  // 0x400808dc
    int posData = d->posData;                       // 0x400808e0
    manager::interpAnimVec3(frac, out, posType,
                            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(posData))),
                            idx, idx + 1);

    // Channel 2 — quaternion into out[4..7] (out+16 bytes, s4).
    std::uint8_t quatType = d->channelTypeBytes[1];  // 0x40080920
    int quatData = d->quatData;                      // 0x40080924 / s3=d+8
    if (frac == 0.0f) {
        if (quatData != 0)
            decodeAnimKeyframeQuat(out + 4, quatType,
                                   ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx);
    } else if (quatData != 0) {
        alignas(16) float qa[4], qb[4];  // sp (idx) / sp+16 (idx+1)
        decodeAnimKeyframeQuat(qa, quatType,
                               ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx);
        decodeAnimKeyframeQuat(qb, quatType,
                               ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx + 1);
        ::vu0::store(
            out + 4,
            ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(qb), ::vu0::qmtc2(frac)), ::vu0::load(qa),
                             ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac))));  // vsubbc.w.x; vmulabc.x; vmaddbc.w
    }

    // Channel 3 — event flags into out+32 bytes (s0 = out+32).
    std::uint8_t eventType = d->channelTypeBytes[0];                                    // 0x400809a4 andi 0xff
    int eventDesc = static_cast<int>(reinterpret_cast<std::uintptr_t>(&d->scaleData));  // s2+=0xC
    {
        std::uint8_t* const ev = reinterpret_cast<std::uint8_t*>(out) + 32;
        if (prevTime <= curTime) {
            manager::checkAnimationEventsInRange(curTime, prevTime, ev, eventType,
                                                 reinterpret_cast<void**>(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                                                     static_cast<std::uint32_t>(eventDesc))));
        } else {  // the window wraps: two passes byte-ORed
            std::uint8_t wrap[4] = {0, 0, 0, 0};
            manager::checkAnimationEventsInRange(static_cast<float>(count - 1), prevTime, ev, eventType,
                                                 reinterpret_cast<void**>(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                                                     static_cast<std::uint32_t>(eventDesc))));
            manager::checkAnimationEventsInRange(curTime, 0.0f, wrap, eventType,
                                                 reinterpret_cast<void**>(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                                                     static_cast<std::uint32_t>(eventDesc))));
            ev[1] = static_cast<std::uint8_t>(ev[1] | wrap[1]);
            ev[0] = static_cast<std::uint8_t>(ev[0] | wrap[0]);
            ev[2] = static_cast<std::uint8_t>(ev[2] | wrap[0]);  // wrap[0], not wrap[2]: retail re-reads the same byte
        }
    }
}

// ----------------------------------------------------------------------------
// Exact port of interpAnimQuatScale (RETAIL MANAGER 0x40235378)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40231820 -- a one-frame track wraps the time by its integer part
// UNRECOVERABLE: PS2 EABI draws a0..a2 and f12/f13 from independent pools, so the
//   (time-first) parameter order is a CHOICE; tie-breaker: it matches the sibling
//   decoders and the dispatcher that calls them.
//   4-channel decoder: position -> out[0..3]; quaternion -> out[4..7];
//   scale (unpackPositionData + xyz lerp) -> out+32 bytes;
//   event flags (checkAnimationEventRange) -> out+48 bytes.
//   Channel types packed as NIBBLES in word[0]:
//     pos  = (w>>12)&0xf ; quat = (w>>8)&0xf ; scale = (w>>4)&0xf ; event = w&0xf
//   Data pointers: d[4]=posData, d[8]=quatData, d[0xC]=scaleData;
//   descriptor+0x10 for the event scan.
// ----------------------------------------------------------------------------
namespace manager {
void interpAnimQuatScale(float curTime, float prevTime, std::uint32_t* outWords, int dataPtr,
                         short countS) {                                                           // 0x40231820
    float* const out = reinterpret_cast<float*>(outWords);                                         // a0
    void* const descriptor = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(dataPtr));  // a1
    const int count = countS;                                                                      // a2
    const ::manager::AnimTrackDesc* d = reinterpret_cast<const ::manager::AnimTrackDesc*>(descriptor);

    // 0x40081850: frame range-reduction (curTime vs count).
    float t = curTime;
    if (static_cast<float>(count) < t) {
        const int countM1 = count - 1;
        const int k = count == 1 ? ::vu0::ps2_cvt_w_s(t)
                                 : countM1 * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(t, static_cast<float>(countM1)));
        t = t - static_cast<float>(k);
    }
    int idx = ::vu0::ps2_cvt_w_s(t);           // 0x400818b0 s2
    std::uint32_t word = d->channelTypes;      // 0x400818b4 lw 0(s4)
    int posData = d->posData;                  // 0x400818b8 lw 4(s4)
    float frac = t - static_cast<float>(idx);  // 0x400818e0 f20

    // Channel 1 — position into out[0..3].
    int posType =
        static_cast<int>((word >> kAnimEventPosTypeShift) & kAnimChannelTypeMask);  // 0x400818c0 srl 12, andi 0xf
    manager::interpAnimVec3(frac, out, posType,
                            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(posData))),
                            idx, idx + 1);

    // Channel 2 — quaternion into out[4..7] (out+16 bytes, s3).
    int quatType = static_cast<int>((word >> kAnimQuatTypeShift) & kAnimChannelTypeMask);  // 0x400818f8 srl 8, andi 0xf
    int quatData = d->quatData;                                                            // 0x40081908 lw 0(s1=d+8)
    if (frac == 0.0f) {
        if (quatData != 0)
            decodeAnimKeyframeQuat(out + 4, quatType,
                                   ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx);
    } else if (quatData != 0) {
        alignas(16) float qa[4], qb[4];  // sp (idx) / sp+16 (idx+1)
        decodeAnimKeyframeQuat(qa, quatType,
                               ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx);
        decodeAnimKeyframeQuat(qb, quatType,
                               ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx + 1);
        ::vu0::store(
            out + 4,
            ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(qb), ::vu0::qmtc2(frac)), ::vu0::load(qa),
                             ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac))));  // vsubbc.w.x; vmulabc.x; vmaddbc.w
    }

    // Channel 3 — scale into out+32 bytes (s3 = out+32) via unpackPositionData.
    int scaleType =
        static_cast<int>((word >> kAnimEventScaleTypeShift) & kAnimChannelTypeMask);  // 0x40081984 srl 4, andi 0xf
    int scaleData = d->scaleData;                                                     // 0x40081998 lw 12(s4)
    if (scaleData != 0) {
        if (frac == 0.0f) {
            unpackPositionData(reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(out) + 32),
                               static_cast<std::uint8_t>(scaleType),
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx);
        } else {
            alignas(16) float ua[4], ub[4];
            unpackPositionData(reinterpret_cast<float*>(ua), static_cast<std::uint8_t>(scaleType),
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx);
            unpackPositionData(reinterpret_cast<float*>(ub), static_cast<std::uint8_t>(scaleType),
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx + 1);
            ::vu0::store(reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(out) + 32),
                         ::vu0::vmove_xyz(
                             ::vu0::load(ub),
                             ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(ub), ::vu0::qmtc2(frac)), ::vu0::load(ua),
                                              ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac)))));  // .xyz lanes
        }
    }

    // Channel 4 — event flags into out+48 bytes (s0 = out+48).
    int eventType = static_cast<int>(word & kAnimChannelTypeMask);                       // 0x40081a1c andi 0xf
    int eventDesc = static_cast<int>(reinterpret_cast<std::uintptr_t>(&d->windEvents));  // s2=d+16
    {
        std::uint8_t* const ev = reinterpret_cast<std::uint8_t*>(out) + 48;
        if (prevTime <= curTime) {
            manager::checkAnimationEventsInRange(curTime, prevTime, ev, eventType,
                                                 reinterpret_cast<void**>(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                                                     static_cast<std::uint32_t>(eventDesc))));
        } else {  // the window wraps: two passes byte-ORed
            std::uint8_t wrap[4] = {0, 0, 0, 0};
            manager::checkAnimationEventsInRange(static_cast<float>(count - 1), prevTime, ev, eventType,
                                                 reinterpret_cast<void**>(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                                                     static_cast<std::uint32_t>(eventDesc))));
            manager::checkAnimationEventsInRange(curTime, 0.0f, wrap, eventType,
                                                 reinterpret_cast<void**>(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                                                     static_cast<std::uint32_t>(eventDesc))));
            ev[1] = static_cast<std::uint8_t>(ev[1] | wrap[1]);
            ev[0] = static_cast<std::uint8_t>(ev[0] | wrap[0]);
            ev[2] = static_cast<std::uint8_t>(ev[2] | wrap[0]);  // wrap[0], not wrap[2]: retail re-reads the same byte
        }
    }
}
}  // namespace manager

// ----------------------------------------------------------------------------
// Exact port of interpAnimQuatBitfieldExt (RETAIL MANAGER 0x40236438)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402327D0 -- a one-frame track wraps the time by its integer part
// UNRECOVERABLE: PS2 EABI draws a0..a2 and f12/f13 from independent pools, so the
//   (time-first) parameter order is a CHOICE; tie-breaker: it matches the sibling
//   decoders and the dispatcher that calls them.
//   4 vec channels + a stored hi-field, all keyed off word[0] in 5-bit groups:
//     pos   = (w>>15)&0x1f -> out[0..3]   (interpAnimVec3)
//     quat  = (w>>10)&0x1f -> out[4..7]   (decodeAnimKeyframeQuat + xyzw lerp)
//     scale = (w>>5)&0x1f  -> out+32      (unpackPositionData + xyz lerp)
//     chan4 = w&0x1f       -> out+48      (unpackPositionData + xyz lerp)
//     out+64 (word) = w>>20                (raw hi-field store, 0x40082a40)
//   Data pointers: d[4]=posData, d[8]=quatData, d[0xC]=scaleData, d[0x10]=chan4Data.
//   Single time (f12); no prevTime channel.
// ----------------------------------------------------------------------------
namespace manager {
void interpAnimQuatBitfieldExt(float curTime, std::uint32_t* outWords, int dataPtr,
                               short countS) {                                                     // 0x402327d0
    float* const out = reinterpret_cast<float*>(outWords);                                         // a0
    void* const descriptor = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(dataPtr));  // a1
    const int count = countS;                                                                      // a2
    const ::manager::AnimTrackDesc* d = reinterpret_cast<const ::manager::AnimTrackDesc*>(descriptor);

    // 0x400827f0: frame range-reduction ((float)count < curTime).
    float t = curTime;
    if (static_cast<float>(count) < t) {  // c.olt.s f0,f12
        const int countM1 = count - 1;
        const int k = count == 1 ? ::vu0::ps2_cvt_w_s(t)
                                 : countM1 * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(t, static_cast<float>(countM1)));
        t = t - static_cast<float>(k);
    }
    int idx = ::vu0::ps2_cvt_w_s(t);           // 0x40082848 s3
    std::uint32_t word = d->channelTypes;      // 0x4008284c lw 0(s4)
    int posData = d->posData;                  // 0x40082850 lw 4(s4)
    float frac = t - static_cast<float>(idx);  // 0x40082878 f20

    // Channel 1 — position into out[0..3].
    int posType =
        static_cast<int>((word >> kAnimWidePosTypeShift) & kAnimWideChannelTypeMask);  // 0x40082858 srl 15, andi 0x1f
    manager::interpAnimVec3(frac, out, posType,
                            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(posData))),
                            idx, idx + 1);

    // Channel 2 — quaternion into out[4..7] (out+16 bytes, s2).
    int quatType =
        static_cast<int>((word >> kAnimWideQuatTypeShift) & kAnimWideChannelTypeMask);  // 0x40082890 srl 10, andi 0x1f
    int quatData = d->quatData;                                                         // 0x400828a0 lw 0(s1=d+8)
    if (frac == 0.0f) {
        if (quatData != 0)
            decodeAnimKeyframeQuat(out + 4, quatType,
                                   ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx);
    } else if (quatData != 0) {
        alignas(16) float qa[4], qb[4];  // sp (idx) / sp+16 (idx+1)
        decodeAnimKeyframeQuat(qa, quatType,
                               ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx);
        decodeAnimKeyframeQuat(qb, quatType,
                               ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(quatData)), idx + 1);
        ::vu0::store(
            out + 4,
            ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(qb), ::vu0::qmtc2(frac)), ::vu0::load(qa),
                             ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac))));  // vsubbc.w.x; vmulabc.x; vmaddbc.w
    }

    // Channel 3 — scale into out+32 bytes (s2 = out+32).
    int scaleType =
        static_cast<int>((word >> kAnimWideScaleTypeShift) & kAnimWideChannelTypeMask);  // 0x4008292c srl 5, andi 0x1f
    int scaleData = d->scaleData;                                                        // 0x40082928 lw 12(s4)
    if (scaleData != 0) {
        if (frac == 0.0f) {
            unpackPositionData(reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(out) + 32),
                               static_cast<std::uint8_t>(scaleType),
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx);
        } else {
            alignas(16) float ua[4], ub[4];
            unpackPositionData(reinterpret_cast<float*>(ua), static_cast<std::uint8_t>(scaleType),
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx);
            unpackPositionData(reinterpret_cast<float*>(ub), static_cast<std::uint8_t>(scaleType),
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idx + 1);
            ::vu0::store(reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(out) + 32),
                         ::vu0::vmove_xyz(
                             ::vu0::load(ub),
                             ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(ub), ::vu0::qmtc2(frac)), ::vu0::load(ua),
                                              ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac)))));  // .xyz lanes
        }
    }

    // Channel 4 — fourth vec into out+48 bytes (s2 = out+48).
    int chan4Type = static_cast<int>(word & kAnimWideChannelTypeMask);  // 0x400829b4 andi 0x1f
    int chan4Data = d->channel4Keys;                                    // 0x400829c4 lw 16(s4)
    if (chan4Data != 0) {
        if (frac == 0.0f) {
            unpackPositionData(reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(out) + 48),
                               static_cast<std::uint8_t>(chan4Type),
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(chan4Data)), idx);
        } else {
            alignas(16) float ua[4], ub[4];
            unpackPositionData(reinterpret_cast<float*>(ua), static_cast<std::uint8_t>(chan4Type),
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(chan4Data)), idx);
            unpackPositionData(reinterpret_cast<float*>(ub), static_cast<std::uint8_t>(chan4Type),
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(chan4Data)), idx + 1);
            ::vu0::store(reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(out) + 48),
                         ::vu0::vmove_xyz(
                             ::vu0::load(ub),
                             ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(ub), ::vu0::qmtc2(frac)), ::vu0::load(ua),
                                              ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac)))));  // .xyz lanes
        }
    }

    // 0x40082a40: store the high field at out+64 bytes (word index 16).
    *reinterpret_cast<std::uint32_t*>(reinterpret_cast<std::uint8_t*>(out) + 64) = (word >> 20);
}
}  // namespace manager

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"

namespace manager {
int checkAnimationEventsInRange(float currentTime, float prevTime, uint8_t* flags, int format, void** rangeData);
}  // namespace manager

// decodeAnimKeyframeQuat (0x4022e1a0), extern "C" inline in anim_keyframe_decode.h.
// interpAnimQuatWithEvents ORs its return codes; the other two decoders discard them.
extern "C" std::int32_t decodeAnimKeyframeQuat(float* out, std::int32_t type, void* motionData, std::int32_t frameIdx);
inline void unpackPositionData(float* outPos, std::int32_t format, float* track,
                               std::int32_t frameIdx);  // 0x4022f850

namespace manager {

// Exact port of interpAnimQuatWithEvents (RETAIL MANAGER 0x40234DB0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402312B0 -- a one-frame track wraps the time by its integer part
// UPGRADED: mods -- interpAnimQuatWithEvents is hookable
std::uint64_t interpAnimQuatWithEvents(float curFrame, float prevFrame, std::uint32_t* out, int desc, short count) {
    AOM_MOD_HOOK(interpAnimQuatWithEvents, curFrame, prevFrame, out, desc, count);
    const float time = curFrame;
    const ::manager::AnimTrackDesc* d =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimTrackDesc>(static_cast<std::uint32_t>(desc));
    void** const eventData = reinterpret_cast<void**>(const_cast<std::int32_t*>(&d->scaleData));
    const int eventFmt = static_cast<int>(d->channelTypes << 24) >> 28;

    int frame;
    alignas(16) std::uint8_t flagsA[16];  // sp+0
    if (prevFrame <= time) {
        frame = manager::checkAnimationEventsInRange(time, prevFrame, flagsA, eventFmt, eventData);
    } else {
        alignas(16) std::uint8_t flagsB[16];  // sp+16
        const int first =
            manager::checkAnimationEventsInRange(static_cast<float>(count - 1), prevFrame, flagsA, eventFmt, eventData);
        const int second = manager::checkAnimationEventsInRange(time, 0.0f, flagsB, eventFmt, eventData);
        frame = static_cast<float>(second) < 0.0f ? ::vu0::ps2_cvt_w_s(static_cast<float>(first))
                                                  : ::vu0::ps2_cvt_w_s(static_cast<float>(second));
        flagsA[0] = static_cast<std::uint8_t>(flagsA[0] | flagsB[0]);
        flagsA[1] = static_cast<std::uint8_t>(flagsA[1] | flagsB[1]);
        flagsA[2] = static_cast<std::uint8_t>(flagsA[2] | flagsB[0]);
    }

    int idxA, idxB;
    float frac;
    if (frame >= 0) {
        idxA = frame;
        idxB = frame;
        frac = 0.0f;
    } else {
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
        idxA = ::vu0::ps2_cvt_w_s(t);
        idxB = idxA + 1;
        frac = t - static_cast<float>(idxA);
    }

    manager::interpAnimVec3(
        frac, reinterpret_cast<float*>(out), static_cast<int>(d->channelTypes << 16) >> 28,
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(d->posData))), idxA, idxB);
    manager::interpAnimVec3(
        frac, reinterpret_cast<float*>(out + 8), static_cast<int>(d->channelTypes << 28) >> 28,
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(d->scaleKeys))), idxA, idxB);

    const int quatType = static_cast<int>(d->channelTypes << 20) >> 28;
    const std::uint32_t quatData = static_cast<std::uint32_t>(d->quatData);
    float* qOut = reinterpret_cast<float*>(out + 4);
    if (frac == 0.0f) {
        if (quatData == 0)
            return 0;
        return static_cast<std::uint64_t>(static_cast<std::int64_t>(
            decodeAnimKeyframeQuat(qOut, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData), idxA)));
    }
    // UNRECOVERABLE: with quatData 0 the lerp reads unwritten sp+32/sp+48. CHOICE: store nothing.
    if (quatData == 0)
        return 0;
    alignas(16) float qA[4], qB[4];
    const std::int32_t r1 = decodeAnimKeyframeQuat(qA, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData), idxA);
    const std::int32_t r2 = decodeAnimKeyframeQuat(qB, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData), idxB);
    ::vu0::store(qOut, ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(qB), ::vu0::qmtc2(frac)), ::vu0::load(qA),
                                        ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac))));
    return static_cast<std::uint64_t>(static_cast<std::int64_t>(r1 | r2));
}

// Exact port of interpAnimQuatFormat6 (RETAIL MANAGER 0x40235680)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40231AF8 -- a one-frame track wraps the time by its integer part
// UPGRADED: mods -- interpAnimQuatFormat6 is hookable
void interpAnimQuatFormat6(float curFrame, std::uint32_t* out, int desc, short count) {
    AOM_MOD_HOOK(interpAnimQuatFormat6, curFrame, out, desc, count);
    float time = curFrame;
    const ::manager::AnimTrackDesc* d =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimTrackDesc>(static_cast<std::uint32_t>(desc));

    // Range-reduce time into [0,count-1).
    if (static_cast<float>(count) < time) {
        const int countM1 = count - 1;
        const int k = count == 1 ? ::vu0::ps2_cvt_w_s(time)
                                 : countM1 * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(time, static_cast<float>(countM1)));
        time = time - static_cast<float>(k);
    }
    int idxA = ::vu0::ps2_cvt_w_s(time);
    int idxB = idxA + 1;
    float frac = time - static_cast<float>(idxA);

    std::uint8_t posType = d->channelTypeBytes[2];  // *(desc+2)
    // Position channel -> out+0  (a0 = original out).
    manager::interpAnimVec3(frac, reinterpret_cast<float*>(out), static_cast<int>(static_cast<std::uint8_t>(posType)),
                            reinterpret_cast<void*>(static_cast<std::uintptr_t>(
                                static_cast<std::uint32_t>(static_cast<std::uint32_t>(d->posData)))),
                            idxA, idxB);

    std::uint32_t word0 = static_cast<std::uint32_t>(static_cast<int>(d->channelTypes));
    std::uint8_t quatType = d->channelTypeBytes[1];   // *(desc+1)
    int quatData = d->quatData;                       // *(desc+8)
    float* qOut = reinterpret_cast<float*>(out + 4);  // out+0x10
    if (frac == 0.0f) {
        if (quatData != 0)
            decodeAnimKeyframeQuat(reinterpret_cast<float*>(qOut), quatType,
                                   ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(quatData)), idxA);
    } else {
        float qA[4] = {0, 0, 0, 0};
        float qB[4] = {0, 0, 0, 0};
        if (quatData != 0)
            decodeAnimKeyframeQuat(reinterpret_cast<float*>(qA), quatType,
                                   ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(quatData)), idxA);
        if (quatData != 0)
            decodeAnimKeyframeQuat(reinterpret_cast<float*>(qB), quatType,
                                   ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(quatData)), idxB);
        vu0::vec4f vB{qB[0], qB[1], qB[2], qB[3]};
        vu0::vec4f vA{qA[0], qA[1], qA[2], qA[3]};
        vu0::vec4f vf7{frac, frac, frac, frac};
        vu0::vec4f vf0{0.0f, 0.0f, 0.0f, 1.0f};
        vu0::vec4f vf8 = vu0::vsubbc_x(vf0, vf7);
        vu0::vec4f acc = vu0::vmulabc_x(vB, vf7);
        vu0::vec4f vf9 = vu0::vmaddbc_w(acc, vA, vf8);
        qOut[0] = vf9.x;
        qOut[1] = vf9.y;
        qOut[2] = vf9.z;
        qOut[3] = vf9.w;
    }

    // Scale channel: type = word0 & 0xff, into a local scratch (sp+0x20).
    std::uint8_t scaleType = static_cast<std::uint8_t>(word0 & 0xff);
    int scaleData = d->scaleData;  // *(desc+0xc)
    float scaleBuf[4] = {0, 0, 0, 0};
    if (frac == 0.0f) {
        if (scaleData != 0)
            unpackPositionData(reinterpret_cast<float*>(scaleBuf), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idxA);
    } else {
        if (scaleData != 0) {
            std::uint8_t sA[16], sB[16];
            unpackPositionData(reinterpret_cast<float*>(sA), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idxA);
            unpackPositionData(reinterpret_cast<float*>(sB), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idxB);
            float* fA = reinterpret_cast<float*>(sA);
            float* fB = reinterpret_cast<float*>(sB);
            vu0::vec4f vB{fB[0], fB[1], fB[2], fB[3]};
            vu0::vec4f vA{fA[0], fA[1], fA[2], fA[3]};
            vu0::vec4f vf7{frac, frac, frac, frac};
            vu0::vec4f vf0{0.0f, 0.0f, 0.0f, 1.0f};
            vu0::vec4f vf8 = vu0::vsubbc_x(vf0, vf7);
            vu0::vec4f acc = vu0::vmulabc_x(vB, vf7);
            vu0::vec4f vf5 = vu0::vmaddbc_w(acc, vA, vf8);
            // .xyz only (w preserved from vA scratch in binary; xyz consumed below).
            scaleBuf[0] = vf5.x;
            scaleBuf[1] = vf5.y;
            scaleBuf[2] = vf5.z;
        }
    }

    // scale.x/.y -> out+0x20 / out+0x24
    float sx = scaleBuf[0];
    float sy = scaleBuf[1];
    float sz = scaleBuf[2];
    reinterpret_cast<float*>(out)[8] = sx;  // out+0x20
    reinterpret_cast<float*>(out)[9] = sy;  // out+0x24

    if (0.0f <= sz) {
        // Treat scale.z as a packed uint32; unpack 3 bytes.
        std::uint32_t packed = static_cast<std::uint32_t>(sz);  // float->uint32 conversion
        std::uint32_t b2 = (packed >> 16) & 0xff;
        std::uint32_t b1 = (packed >> 8) & 0xff;
        std::uint32_t b0 = packed & 0xff;
        reinterpret_cast<float*>(out)[12] = static_cast<float>(b2);  // out+0x30
        reinterpret_cast<float*>(out)[11] = static_cast<float>(b1);  // out+0x2c
        reinterpret_cast<float*>(out)[10] = static_cast<float>(b0);  // out+0x28
    } else {
        reinterpret_cast<float*>(out)[12] = static_cast<float>(d->gameLightColor.blue);   // out+0x30
        reinterpret_cast<float*>(out)[11] = static_cast<float>(d->gameLightColor.green);  // out+0x2c
        reinterpret_cast<float*>(out)[10] = static_cast<float>(d->gameLightColor.red);    // out+0x28
    }

    std::uint8_t flagByte = d->gameLightColor.flagNibbles;
    reinterpret_cast<std::uint8_t*>(out)[0x34] = static_cast<std::uint8_t>(flagByte >> 4);
    reinterpret_cast<std::uint8_t*>(out)[0x35] = static_cast<std::uint8_t>(flagByte & 0x0f);
}

// Exact port of interpAnimQuatWithMask (RETAIL MANAGER 0x402361D8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402325A8 -- a one-frame track wraps the time by its integer part
// UPGRADED: mods -- interpAnimQuatWithMask is hookable
void interpAnimQuatWithMask(float curFrame, float prevFrame, std::uint32_t* out, int desc, std::uint32_t maskVal,
                            short count) {
    AOM_MOD_HOOK(interpAnimQuatWithMask, curFrame, prevFrame, out, desc, maskVal, count);
    float time = curFrame;
    const ::manager::AnimTrackDesc* d =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimTrackDesc>(static_cast<std::uint32_t>(desc));

    if (static_cast<float>(count) < time) {
        const int countM1 = count - 1;
        const int k = count == 1 ? ::vu0::ps2_cvt_w_s(time)
                                 : countM1 * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(time, static_cast<float>(countM1)));
        time = time - static_cast<float>(k);
    }
    int idxA = ::vu0::ps2_cvt_w_s(time);
    int idxB = idxA + 1;
    float frac = time - static_cast<float>(idxA);

    std::uint32_t word0 = static_cast<std::uint32_t>(static_cast<int>(d->channelTypes));

    // Position channel -> out+0.
    manager::interpAnimVec3(frac, reinterpret_cast<float*>(out),
                            static_cast<int>(static_cast<std::uint8_t>(
                                static_cast<std::uint8_t>((word0 >> kAnimEventPosTypeShift) & kAnimChannelTypeMask))),
                            reinterpret_cast<void*>(static_cast<std::uintptr_t>(
                                static_cast<std::uint32_t>(static_cast<std::uint32_t>(d->posData)))),
                            idxA, idxB);

    std::uint8_t quatType = static_cast<std::uint8_t>((word0 >> kAnimQuatTypeShift) & kAnimChannelTypeMask);
    int quatData = d->quatData;                       // *(desc+8)
    float* qOut = reinterpret_cast<float*>(out + 4);  // out+0x10
    if (frac == 0.0f) {
        if (quatData != 0)
            decodeAnimKeyframeQuat(reinterpret_cast<float*>(qOut), quatType,
                                   ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(quatData)), idxA);
    } else {
        float qA[4] = {0, 0, 0, 0};
        float qB[4] = {0, 0, 0, 0};
        if (quatData != 0)
            decodeAnimKeyframeQuat(reinterpret_cast<float*>(qA), quatType,
                                   ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(quatData)), idxA);
        if (quatData != 0)
            decodeAnimKeyframeQuat(reinterpret_cast<float*>(qB), quatType,
                                   ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(quatData)), idxB);
        vu0::vec4f vB{qB[0], qB[1], qB[2], qB[3]};
        vu0::vec4f vA{qA[0], qA[1], qA[2], qA[3]};
        vu0::vec4f vf7{frac, frac, frac, frac};
        vu0::vec4f vf0{0.0f, 0.0f, 0.0f, 1.0f};
        vu0::vec4f vf8 = vu0::vsubbc_x(vf0, vf7);
        vu0::vec4f acc = vu0::vmulabc_x(vB, vf7);
        vu0::vec4f vf9 = vu0::vmaddbc_w(acc, vA, vf8);
        qOut[0] = vf9.x;
        qOut[1] = vf9.y;
        qOut[2] = vf9.z;
        qOut[3] = vf9.w;
    }

    std::uint8_t scaleType = static_cast<std::uint8_t>((word0 >> kAnimEventScaleTypeShift) & kAnimChannelTypeMask);
    int scaleData = d->scaleData;                     // *(desc+0xc)
    float* sOut = reinterpret_cast<float*>(out + 8);  // out+0x20
    if (frac == 0.0f) {
        if (scaleData != 0)
            unpackPositionData(reinterpret_cast<float*>(sOut), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idxA);
    } else {
        if (scaleData != 0) {
            std::uint8_t sA[16], sB[16];
            unpackPositionData(reinterpret_cast<float*>(sA), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idxA);
            unpackPositionData(reinterpret_cast<float*>(sB), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)), idxB);
            float* fA = reinterpret_cast<float*>(sA);
            float* fB = reinterpret_cast<float*>(sB);
            vu0::vec4f vB{fB[0], fB[1], fB[2], fB[3]};
            vu0::vec4f vA{fA[0], fA[1], fA[2], fA[3]};
            vu0::vec4f vf7{frac, frac, frac, frac};
            vu0::vec4f vf0{0.0f, 0.0f, 0.0f, 1.0f};
            vu0::vec4f vf8 = vu0::vsubbc_x(vf0, vf7);
            vu0::vec4f acc = vu0::vmulabc_x(vB, vf7);
            vu0::vec4f vf5 = vu0::vmaddbc_w(acc, vA, vf8);
            sOut[0] = vf5.x;
            sOut[1] = vf5.y;
            sOut[2] = vf5.z;  // .xyz only
        }
    }

    reinterpret_cast<std::uint32_t*>(out)[12] = maskVal;  // out+0x30
    reinterpret_cast<std::uint32_t*>(out)[13] = 0;        // out+0x34
    reinterpret_cast<std::uint32_t*>(out)[14] =
        static_cast<std::uint32_t>(d->channelTypeBytes[3]);  // out+0x38 = *(desc+3)
}

}  // namespace manager

#include <cstdint>
#include <cstring>
#include <cmath>

// ---- already-ported leaf callees ------------------------------------------
//   decodeAnimKeyframeQuat (0x4022e1a0): per-node compressed quaternion keyframe
//   decode (extern "C" inline, anim_keyframe_decode.h).
extern "C" std::int32_t decodeAnimKeyframeQuat(float* out, std::int32_t type, void* motionData, std::int32_t frameIdx);

namespace manager {

// checkAnimationEventsInRange (0x40230088): per-frame event-range channel
// decode; writes 3 flag bytes to out, returns the trigger frame or -1.
int checkAnimationEventsInRange(float currentTime, float prevTime, std::uint8_t* flags, int format, void** rangeData);

}  // namespace manager

inline void unpackPositionData(float* outPos, std::int32_t format, float* track,
                               std::int32_t frameIdx);  // 0x4022f850

// Exact port of interpAnimQuatEventExt (RETAIL MANAGER 0x40235F80)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40232378 -- a one-frame track wraps the time by its integer part
namespace manager {
void interpAnimQuatEventExt(float time, float prevTime, std::uint32_t* out, int dataPtr, short count) {
    using namespace manager;

    // 0x400823a8: range-reduce against count, frame idx + frac.
    float t = time;
    if (static_cast<float>(count) < time) {
        const int k = count == 1
                          ? ::vu0::ps2_cvt_w_s(time)
                          : (count - 1) * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(time, static_cast<float>(count - 1)));
        t = ::vu0::ps2_fsub(time, static_cast<float>(k));
    }
    int idx = ::vu0::ps2_cvt_w_s(t);  // 0x40082408 s1

    const ::manager::AnimTrackDesc* d =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimTrackDesc>(static_cast<std::uint32_t>(dataPtr));
    std::uint8_t typeVec = d->channelTypeBytes[2];                    // lbu 2(s2)
    std::uint32_t vec3Data = static_cast<std::uint32_t>(d->posData);  // lw 4(s2)

    float* qOut = reinterpret_cast<float*>(out + 4);  // s4 = out+0x10

    // 0x40082438: interpAnimVec3 writes the vec3 channel into out+0 (a0 == out,
    // unchanged from entry). frac = t - (int)t is computed for f12 and ALSO kept
    // in f20 (delay-slot mov.s f20,f0); the interpAnimVec3 return value is unused.
    float frac = t - static_cast<float>(idx);  // 0x40082430 f20
    interpAnimVec3(frac, reinterpret_cast<float*>(out), static_cast<int>(static_cast<std::uint8_t>(typeVec)),
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(vec3Data))), idx,
                   idx + 1);

    std::uint32_t hdr = d->channelTypes;                                // lw 0(s2)
    std::uint8_t quatType = d->channelTypeBytes[1];                     // lbu 1(s2)
    std::uint32_t quatData2 = static_cast<std::uint32_t>(d->quatData);  // lw 0(s3)=lw 8(s2)

    if (frac == 0.0f) {
        // 0x40082450: decode the single frame's quaternion straight into out+0x10.
        if (quatData2 != 0)
            decodeAnimKeyframeQuat(qOut, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData2), idx);
    } else {
        // 0x40082478: decode frames idx and idx+1 into stack, lerp into out+0x10.
        float qA[4] = {0, 0, 0, 0}, qB[4] = {0, 0, 0, 0};
        if (quatData2 != 0)
            decodeAnimKeyframeQuat(qA, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData2),
                                   idx);  // 0x40082488 -> stack@sp
        if (quatData2 != 0)
            decodeAnimKeyframeQuat(qB, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData2),
                                   idx + 1);  // 0x400824a0 -> stack@sp+0x10
        ::vu0::store(qOut, ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(qB), ::vu0::qmtc2(frac)), ::vu0::load(qA),
                                            ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac))));  // 0x400824ac VU0 block
    }

    // 0x400824d0: event-flag channel into out+0x20.
    std::uint8_t evFmt = static_cast<std::uint8_t>(hdr & 0xff);
    std::uint8_t* evOut = reinterpret_cast<std::uint8_t*>(out + 8);  // out+0x20
    // NOT a pointer-width site: 0x400824e0 is `addiu s2,s2,12`, address formation with no
    // load, and the callee reads it 4 bytes wide (0x40230088 opens `lw a2,0(a2)`).
    void** rangeData = reinterpret_cast<void**>(const_cast<std::int32_t*>(&d->scaleData));  // s2+0xc
    if (prevTime <= time) {
        checkAnimationEventsInRange(time, prevTime, evOut, evFmt, rangeData);
    } else {
        // Event window wraps the loop boundary: combine the two halves.
        std::uint8_t tmp[3] = {0, 0, 0};
        checkAnimationEventsInRange(static_cast<float>(count - 1), prevTime, evOut, evFmt, rangeData);
        checkAnimationEventsInRange(time, 0.0f, tmp, evFmt, rangeData);
        evOut[1] |= tmp[1];  // sb 1(s0) |= 33(sp)
        evOut[0] |= tmp[0];  // sb 0(s0) |= 32(sp)
        evOut[2] |= tmp[0];  // sb 2(s0) |= 32(sp)
    }
}
}  // namespace manager

// Exact port of interpAnimQuatDualFrame (RETAIL MANAGER 0x40235978)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40231DC8 -- a one-frame track wraps the time by its integer part
namespace manager {
void interpAnimQuatDualFrame(float time, std::uint32_t* out, int dataPtr, short count) {
    using namespace manager;

    // 0x40081de8: range-reduce against count.
    float t = time;
    if (static_cast<float>(count) < time) {
        const int k = count == 1
                          ? ::vu0::ps2_cvt_w_s(time)
                          : (count - 1) * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(time, static_cast<float>(count - 1)));
        t = ::vu0::ps2_fsub(time, static_cast<float>(k));
    }
    int idx = ::vu0::ps2_cvt_w_s(t);           // 0x40081e40 s4
    float frac = t - static_cast<float>(idx);  // 0x40081e60 f20

    const ::manager::AnimTrackDesc* d =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimTrackDesc>(static_cast<std::uint32_t>(dataPtr));
    std::uint32_t hdr = d->channelTypes;                               // lw 0(s3)
    std::uint8_t quatType = d->channelTypeBytes[1];                    // lbu 1(s3) s1
    std::uint32_t quatData = static_cast<std::uint32_t>(d->quatData);  // lw 0(s0)=lw 8(s3)

    float* qOut = reinterpret_cast<float*>(out);  // s2 = out+0
    if (frac == 0.0f) {
        // 0x40081e70: single-frame quaternion into out+0.
        if (quatData != 0)
            decodeAnimKeyframeQuat(qOut, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData), idx);
    } else {
        // 0x40081e90: two-frame quaternion lerp into out+0.
        float qA[4] = {0, 0, 0, 0}, qB[4] = {0, 0, 0, 0};
        if (quatData != 0)
            decodeAnimKeyframeQuat(qA, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData),
                                   idx);  // 0x40081ea0 -> sp+0x10
        if (quatData != 0)
            decodeAnimKeyframeQuat(qB, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData),
                                   idx + 1);  // 0x40081eb8 -> sp+0x20
        ::vu0::store(qOut, ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(qB), ::vu0::qmtc2(frac)), ::vu0::load(qA),
                                            ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac))));  // 0x40081ec4 VU0 block
    }

    // 0x40081eec: packed scale/position channel via unpackPositionData.
    std::uint8_t scaleType = static_cast<std::uint8_t>(hdr & 0xff);      // a1 & 0xff = s1
    std::uint32_t scaleData = static_cast<std::uint32_t>(d->scaleData);  // lw 12(s3) s0
    // Stack scratch: sp+0 (lerp result), sp+0x30 (idx), sp+0x40 (idx+1).
    float spbuf[6 * 4];
    std::memset(spbuf, 0, sizeof(spbuf));
    std::uint8_t* scaleOut = reinterpret_cast<std::uint8_t*>(&spbuf[0]);   // sp+0
    std::uint8_t* scaleKeyA = reinterpret_cast<std::uint8_t*>(&spbuf[4]);  // sp+0x30 (idx)
    std::uint8_t* scaleKeyB = reinterpret_cast<std::uint8_t*>(&spbuf[8]);  // sp+0x40 (idx+1)
    float* fSp = reinterpret_cast<float*>(scaleOut);

    if (frac == 0.0f) {
        // 0x40081f00: single-frame scale straight into sp+0.
        if (scaleData != 0) {
            unpackPositionData(reinterpret_cast<float*>(scaleOut), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(static_cast<int>(scaleData))),
                               idx);
        }
    } else {
        // 0x40081f28: two-frame scale lerp (xyz only) into sp+0.
        if (scaleData != 0) {
            unpackPositionData(reinterpret_cast<float*>(scaleKeyA), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(static_cast<int>(scaleData))),
                               idx);  // sp+0x30
            unpackPositionData(reinterpret_cast<float*>(scaleKeyB), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(static_cast<int>(scaleData))),
                               idx + 1);  // sp+0x40
            float* scaleA = reinterpret_cast<float*>(scaleKeyA);
            float* scaleB = reinterpret_cast<float*>(scaleKeyB);
            // VU0: vf5=scaleKeyB(b0), vf6=scaleKeyA(a0), vf7=f20(frac); vf8=1-frac;
            //   vf5 = a0*(1-frac) + b0*frac (xyz only). (vmaddbc.xyz.w)
            float w = frac;
            float omw = 1.0f - frac;
            fSp[0] = scaleB[0] * w + scaleA[0] * omw;
            fSp[1] = scaleB[1] * w + scaleA[1] * omw;
            fSp[2] = scaleB[2] * w + scaleA[2] * omw;
        }
    }

    // 0x40081f7c: write the scale/extra fields into the output struct.
    float keyX = fSp[0];
    float keyY = fSp[1];
    float colorKey = fSp[2];
    out[4] = *reinterpret_cast<std::uint32_t*>(&keyX);
    float fPlus = keyY + 0.5f;
    std::int32_t s5val = static_cast<std::int32_t>(fPlus);
    out[5] = static_cast<std::uint32_t>(s5val);             // out+0x14

    if (0.0f <= colorKey) {
        // 0x40081fb0: s8 >= 0: pack a float→u32 (with the >2^31 fixup) and split
        // into byte components scaled back to floats.
        std::uint32_t packedColor;
        if (colorKey < 2147483648.0f) {  // c.ole.s f0(2^31),f4: sub path iff 2^31<=s8v
            packedColor = static_cast<std::uint32_t>(static_cast<std::int32_t>(colorKey));
        } else {
            float adj = colorKey - 2147483648.0f;  // 0x4f000000
            packedColor = static_cast<std::uint32_t>(static_cast<std::int32_t>(adj)) | 0x80000000u;
        }
        std::uint32_t b2 = (packedColor >> 16) & 0xff;  // srl 16
        std::uint32_t b1 = (packedColor >> 8) & 0xff;   // srl 8
        std::uint32_t b0b = packedColor & 0xff;
        float blueF = static_cast<float>(b2);
        float greenF = static_cast<float>(b1);
        float redF = static_cast<float>(b0b);
        out[8] = *reinterpret_cast<std::uint32_t*>(&blueF);   // swc1 f1,32(s2) out+0x20
        out[7] = *reinterpret_cast<std::uint32_t*>(&greenF);  // swc1 f2,28(s2) out+0x1c
        out[6] = *reinterpret_cast<std::uint32_t*>(&redF);    // swc1 f0,24(s2) out+0x18
    } else {
        // 0x40082018: alt path — read the byte scale fields at +0x11/+0x12/+0x13.
        float blueF = static_cast<float>(d->distantLightColor.blue);    // lbu 17(s3)
        out[8] = *reinterpret_cast<std::uint32_t*>(&blueF);             // swc1 f0,32(s2) out+0x20
        float greenF = static_cast<float>(d->distantLightColor.green);  // lbu 18(s3)
        out[7] = *reinterpret_cast<std::uint32_t*>(&greenF);            // swc1 f0,28(s2) out+0x1c
        float redF = static_cast<float>(d->distantLightColor.red);      // lbu 19(s3)
        out[6] = *reinterpret_cast<std::uint32_t*>(&redF);              // swc1 f0,24(s2) out+0x18
    }

    // 0x40082048: packed mode nibbles at out+0x24/+0x25 (from descriptor +0x10).
    std::uint8_t pc = d->distantLightColor.flagNibbles;                                             // lbu 16(s3)
    reinterpret_cast<std::uint8_t*>(out)[0x24] = static_cast<std::uint8_t>(pc >> 4);                // dsrl 4
    std::uint32_t hdr10 = static_cast<std::uint32_t>(d->distantLightColor.flagNibblesWord) & 0x0f;  // lw 16(s3)&0xf
    reinterpret_cast<std::uint8_t*>(out)[0x25] = static_cast<std::uint8_t>(hdr10);
}
}  // namespace manager

// Exact port of interpAnimQuatWithEventExt (RETAIL MANAGER 0x40235090)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40231568 -- a one-frame track wraps the time by its integer part
namespace manager {
void interpAnimQuatWithEventExt(float time, float prevTime, std::uint32_t* out, int dataPtr, short count) {
    using namespace manager;

    // 0x40081598: range-reduce against count.
    float t = time;
    if (static_cast<float>(count) < time) {
        const int k = count == 1
                          ? ::vu0::ps2_cvt_w_s(time)
                          : (count - 1) * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(time, static_cast<float>(count - 1)));
        t = ::vu0::ps2_fsub(time, static_cast<float>(k));
    }
    int idx = ::vu0::ps2_cvt_w_s(t);  // 0x400815f8 s1

    const ::manager::AnimTrackDesc* d =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimTrackDesc>(static_cast<std::uint32_t>(dataPtr));
    std::uint32_t hdr = d->channelTypes;  // lw 0(s3)
    std::uint8_t vec3Type =
        static_cast<std::uint8_t>((hdr >> kAnimEventPosTypeShift) & kAnimChannelTypeMask);  // srl 12 & 0xf
    std::uint32_t vec3Data = static_cast<std::uint32_t>(d->posData);                        // lw 4(s3)

    float* qOut = reinterpret_cast<float*>(out + 4);  // s4 = out+0x10

    // 0x40081630: interpAnimVec3 writes the vec3 channel into out+0 (a0 == out,
    // unchanged from entry). frac = t - (int)t for f12, also kept in f20
    // (delay-slot mov.s f20,f0); the interpAnimVec3 return value is unused.
    float frac = t - static_cast<float>(idx);  // 0x40081628 f20
    interpAnimVec3(frac, reinterpret_cast<float*>(out), static_cast<int>(static_cast<std::uint8_t>(vec3Type)),
                   reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(vec3Data))), idx,
                   idx + 1);

    std::uint32_t hdr2 = d->channelTypes;  // lw 0(s3) (re-read)
    std::uint8_t quatType =
        static_cast<std::uint8_t>((hdr2 >> kAnimQuatTypeShift) & kAnimChannelTypeMask);  // srl 8 & 0xf = s0
    std::uint32_t quatData = static_cast<std::uint32_t>(d->quatData);                    // lw 0(s2)=lw 8(s3)

    if (frac == 0.0f) {
        // 0x40081650: single-frame quat into out+0x10.
        if (quatData != 0)
            decodeAnimKeyframeQuat(qOut, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData), idx);
    } else {
        // 0x40081670: two-frame quat lerp into out+0x10.
        float qA[4] = {0, 0, 0, 0}, qB[4] = {0, 0, 0, 0};
        if (quatData != 0)
            decodeAnimKeyframeQuat(qA, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData),
                                   idx);  // 0x40081680 -> sp
        if (quatData != 0)
            decodeAnimKeyframeQuat(qB, quatType, ::kernel::ps2mem::ps2ptr<void>(quatData),
                                   idx + 1);  // 0x40081698 -> sp+0x10
        ::vu0::store(qOut, ::vu0::vmaddbc_w(::vu0::vmulabc_x(::vu0::load(qB), ::vu0::qmtc2(frac)), ::vu0::load(qA),
                                            ::vu0::vsubbc_x(::vu0::VF00, ::vu0::qmtc2(frac))));  // 0x400816a4 VU0 block
    }

    // 0x400816c8: event/position channel via 0x230088 into out+0x20.
    std::uint32_t hdr3 = d->channelTypes;  // lw 0(s3)
    std::uint8_t posType =
        static_cast<std::uint8_t>((hdr3 >> kAnimEventScaleTypeShift) & kAnimChannelTypeMask);  // srl 4 & 0xf = s1
    std::uint8_t* posOut = reinterpret_cast<std::uint8_t*>(out + 8);                           // s0 = out+0x20
    // NOT a pointer-width site: 0x400816dc is `addiu s2,s3,12`, address formation with no
    // load, and the callee reads it 4 bytes wide (0x40230088 opens `lw a2,0(a2)`).
    void** posData = reinterpret_cast<void**>(const_cast<std::int32_t*>(&d->scaleData));  // s2 = s3+0xc

    if (prevTime <= time) {
        // 0x400816e0: single call.
        checkAnimationEventsInRange(time, prevTime, posOut, posType, posData);
    } else {
        // 0x40081700: wrap the loop boundary — two calls + OR-combine.
        std::uint8_t tmp[3] = {0, 0, 0};
        checkAnimationEventsInRange(static_cast<float>(count - 1), prevTime, posOut, posType, posData);
        checkAnimationEventsInRange(time, 0.0f, tmp, posType, posData);
        posOut[1] |= tmp[1];  // sb 1(s0) |= 33(sp)
        posOut[0] |= tmp[0];  // sb 0(s0) |= 32(sp)
        posOut[2] |= tmp[0];  // sb 2(s0) |= 32(sp)
    }

    // 0x40081768: normalized scale float into out+0x40 (s7+0x40).
    //   v0 = scaleTable[(int)reducedTime]; out+0x40 = (v0 * (1/(255/2))) * 2 - 1.0
    //   binary: f1 = 0x3b808080 (= 2/255), f0 = v0*f1; f0 += f0; f0 += -1.0.
    std::uint32_t scaleTbl = static_cast<std::uint32_t>(d->blendKeys);  // lw 16(s3)
    int sIdx = ::vu0::ps2_cvt_w_s(t);                                   // cvt.w.s f0,f21
    std::uint8_t sv = *::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(
        static_cast<std::uintptr_t>(scaleTbl) + static_cast<std::uint32_t>(sIdx)));  // lbu 0(v1)
    const float k = 0.003921568393707275f;                                           // 0x3b808080 (= 1/255)
    float fScale = static_cast<float>(sv) * k;
    fScale = fScale + fScale;
    fScale = fScale + (-1.0f);
    *reinterpret_cast<float*>(out + 16) = fScale;

    // 0x400817ac: mode word into out+0x30 from descriptor +3.
    std::uint8_t mb = d->channelTypeBytes[3];  // lbu 3(s3)
    std::uint32_t m6 = mb & 0x6;
    std::uint32_t mode = 2;
    if (m6 != 4) {
        std::uint32_t cmp = (m6 < 5) ? 2u : 6u;
        mode = (m6 < 5) ? 1u : 3u;
        if (m6 != cmp)
            mode = 0;
    }
    out[12] = mode;  // sw a2,48(s7) out+0x30
}
}  // namespace manager
