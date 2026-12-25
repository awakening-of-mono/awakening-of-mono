#pragma once

// Exact port of interpAnimKeyframe (RETAIL MANAGER 0x402333F8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022FB70 -- a one-frame track wraps by the integer part of time instead of dividing by count-1 = 0
// UPGRADED: mods -- interpAnimKeyframe is hookable
// UNRECOVERABLE: the POSITION of the float among the five GPR parameters is not decidable from
//   the binary.  PS2 EABI draws GPR and FP argument registers from INDEPENDENT pools, and both
//   pools are non-empty here — FP {f12} (4007fb94 `c.olt.s f0,f12`), GPR {a0,a1,a2,a3,t0}
//   (4007fb90/8c/a0/80 daddu into s3/s2/s5/s0, 4007fb70 `mtc1 t0,f0`) — so (time, out1, out2,
//   out3, dataPtr, count) and (out1, out2, out3, dataPtr, count, time) compile to byte-identical
//   PS2 code.  What IS decidable is the pool split (5 GPR + 1 FP) and the order WITHIN the GPR
//   pool.  The pools are NOT independent on the x64 host, so the choice DOES change generated
//   code and every call site must agree.  CHOICE, per CLAUDE.md rule 8's tie-breaker ("prefer
//   whatever keeps existing call sites consistent"): FLOAT-FIRST, which both bodies and every
//   call site already use.
inline void interpAnimKeyframe(float time, uint32_t* out1, uint32_t* out2, uint32_t* out3, int dataPtr, short count) {
    AOM_MOD_HOOK(interpAnimKeyframe, time, out1, out2, out3, dataPtr, count);
    using namespace ::vu0;
    using ::kernel::ps2mem::ps2ptr;
    // 0x4007fb94: frame range-reduction when count_float < time.
    if (static_cast<float>(count) < time) {
        int wrap;
        if (count == 1) {
            wrap = ps2_cvt_w_s(time);
        } else {
            const int countM1 = count - 1;
            wrap = countM1 * ps2_cvt_w_s(ps2_div(time, static_cast<float>(countM1)));
        }
        time = ps2_fsub(time, static_cast<float>(wrap));
    }
    const int idx = ps2_cvt_w_s(time);                           // 0x4007fbe8 s1
    const float frac = ps2_fsub(time, static_cast<float>(idx));  // 0x4007fbf8 f20

    const ::manager::AnimTrackDesc* d = ps2ptr<const ::manager::AnimTrackDesc>(static_cast<uint32_t>(dataPtr));
    const int posData = d->posData;
    const int quatData = d->quatData;
    const int scaleData = d->scaleData;
    const uint8_t scaleType = d->channelTypeBytes[0];
    const uint8_t quatType = d->channelTypeBytes[1];
    const uint8_t posType = d->channelTypeBytes[2];

    float* qOut = reinterpret_cast<float*>(out1);
    float* pOut = reinterpret_cast<float*>(out2);
    uint8_t* sOut = reinterpret_cast<uint8_t*>(out3);

    // frac == 0 (0x4007fc08): frame idx straight into the outputs.  Otherwise (0x4007fd30) frames
    // idx and idx+1 into sp+0/32/64 and sp+16/48/80 (quat/pos/scale), in that order.
    alignas(16) float qA[4], qB[4], pA[4], pB[4];
    alignas(16) uint8_t sA[16], sB[16];
    const int passes = (frac == 0.0f) ? 1 : 2;
    for (int k = 0; k < passes; ++k) {
        const int f = static_cast<int>(static_cast<uint32_t>(idx) + static_cast<uint32_t>(k));  // addiu s4,s1,1
        float* const pDst = (passes == 1) ? pOut : (k == 0 ? pA : pB);
        float* const qDst = (passes == 1) ? qOut : (k == 0 ? qA : qB);
        uint8_t* const sDst = (passes == 1) ? sOut : (k == 0 ? sA : sB);
        // The EE forms each row address with addu (0x402334dc / 0x40233514), so an out-of-range
        // frame wraps inside the 32-bit PS2 space instead of leaving it.
        if (posData != 0) {
            const float* posSrc = ps2ptr<const float>(static_cast<uint32_t>(posData));
            pDst[3] = 1.0f;      // swc1 1.0,12(dst)
            if (posType == 0) {  // direct float copy (+0/+4/+8)
                pDst[0] = posSrc[0];
                pDst[1] = posSrc[1];
                pDst[2] = posSrc[2];
            } else if (posType == 2) {  // int16-packed: base + e * delta * 0x38000100
                const ::manager::AnimKeyTrack* const trk = reinterpret_cast<const ::manager::AnimKeyTrack*>(posSrc);
                const uint32_t p32 = trk->scaled.keys;  // lw v1,24(a0)
                const int16_t* e = ps2ptr<const int16_t>(p32 + static_cast<uint32_t>(f) * 6u);
                const float k15 = 3.0518509447574615e-05f;  // 0x38000100
                pDst[0] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(e[0]), trk->scaled.range[0].scale), k15),
                                   trk->scaled.range[0].offset);
                pDst[1] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(e[1]), trk->scaled.range[1].scale), k15),
                                   trk->scaled.range[1].offset);
                pDst[2] = ps2_fadd(ps2_fmul(ps2_fmul(static_cast<float>(e[2]), trk->scaled.range[2].scale), k15),
                                   trk->scaled.range[2].offset);
            } else {
                const float* e = ps2ptr<const float>(static_cast<uint32_t>(posData) + static_cast<uint32_t>(f) * 12u);
                pDst[0] = e[0];
                pDst[1] = e[1];
                pDst[2] = e[2];
            }
        }
        if (quatData != 0)
            decodeAnimKeyframeQuat(qDst, quatType, ps2ptr<void>(static_cast<uint32_t>(quatData)), f);  // 0x4022e1a0
        if (scaleData != 0)
            unpackPositionData(reinterpret_cast<float*>(sDst), scaleType,
                               ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(scaleData)),
                               f);  // 0x4022f850
    }
    if (passes == 1)
        return;

    // 0x4007ff70..ffc8: dot = ((x + y) + z) + w of qB * qA; a negative dot (sign bit, so -0.0
    // too) negates qA.
    vec4f vqA = load(qA);
    const vec4f vqB = load(qB);
    vec4f dot = vmul(vqB, vqA);
    dot.x = vaddbc_y(dot, dot).x;
    dot.x = vaddbc_z(dot, dot).x;
    dot.x = vaddbc_w(dot, dot).x;
    uint32_t dotBits;
    std::memcpy(&dotBits, &dot.x, 4);
    if (static_cast<int32_t>(dotBits) < 0)
        vqA = vmulbc_x(vqA, qmtc2(-1.0f));

    // 0x4007ffcc..4008000c: q = B*t + A*(1-t), then q * (1 / sqrt(((x2 + y2) + z2) + w2)).
    const vec4f t = qmtc2(frac);
    const vec4f mt = vsubbc_x(VF00, t);  // .w = 1 - t
    const vec4f q = vmaddbc_w(vmulabc_x(vqB, t), vqA, mt);
    vec4f n = vmul(q, q);
    n.x = vaddbc_y(n, n).x;
    n.x = vaddbc_z(n, n).x;
    n.x = vaddbc_w(n, n).x;
    store(qOut, vmulq(q, vrsqrt(VF00.w, n.x)));

    // 0x40080010..5c: xyz = B*t + A*(1-t); .w keeps frame idx+1's lane (the lqc2 of vf5).
    const vec4f vpB = load(pB);
    const vec4f pl = vmaddbc_w(vmulabc_x(vpB, t), load(pA), mt);
    store(pOut, vec4f{pl.x, pl.y, pl.z, vpB.w});
    const vec4f vsB = load(sB);
    const vec4f sl = vmaddbc_w(vmulabc_x(vsB, t), load(sA), mt);
    store(sOut, vec4f{sl.x, sl.y, sl.z, vsB.w});
}
