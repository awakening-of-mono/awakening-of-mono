#pragma once
#include "../kernel_decls.h"
#include "sg2_iop_backend.h"
#include "sg2_mod_struct.h"
#include "sg2_sep_struct.h"
#include "sg2_smfp_struct.h"
#include "sg2_ex_st_adpcm_work_struct.h"
#include "../pad/shock_request_struct.h"
#include <cstring>         // strcat: the EE ELF import at 0x40128BB0 (reloc name), used by debug_sep_config
#include "../math/libm.h"  // kernel::sinf/cosf (0x4002fcd8 / 0x4002fbd8), called by IirCalcLowPass

namespace kernel {

// Exact port of IirInit (PREVIEW KERNEL 0x4002ee38):
// UPGRADED: mods -- IirInit is hookable
//   sw zero at six offsets (0x2c, 0x1c, 0x20, 0x24, 0x28, 0x30)
inline void IirInit(IirState* state) {
    AOM_MOD_HOOK(IirInit, state);
    state->q_factor = 0.0f;  // +0x2c
    state->inHist2 = 0.0f;   // +0x1c
    state->inHist1 = 0.0f;   // +0x20
    state->outHist2 = 0.0f;  // +0x24
    state->outHist1 = 0.0f;  // +0x28
    state->freq = 0.0f;      // +0x30
}

// The five mode helpers are unnamed statics -- 0x4002e780/880/980/aa8/c70 appear in no
// KERNEL symbol table, so they are spelled by ADDRESS (rule 3 forbids inventing a name).
// UNRECOVERABLE: an unnamed static's identifier is not in the binary. Spelling = address.
inline void IirCalcLowPass(IirState* state);    // DEFINED below
inline void IirCalcHighPass(IirState* state);   // DEFINED below
inline void IirCalcLowShelf(IirState* state);   // DEFINED below
inline void IirCalcHighShelf(IirState* state);  // DEFINED below
inline void IirCalcPeakingEq(IirState* state);  // DEFINED below

// Exact port of IirParam (PREVIEW KERNEL 0x4002ee58):
// UPGRADED: mods -- IirParam is hookable
//   a0=state, a1=mode (int), f12=freq, f13=q_factor. Jump table at 0x40036580.
inline void IirParam(IirState* state, int32_t mode, float freq, float q_factor) {
    AOM_MOD_HOOK(IirParam, state, mode, freq, q_factor);
    state->freq = freq;          // swc1 f12,48(s0)
    state->q_factor = q_factor;  // swc1 f13,44(s0)
    state->mode = mode;          // sw a1,0(s0)

    // Jump table READ FROM THE BINARY at 0x40036580 (5 words, indexed by mode-1). The
    // dispatch blocks do NOT appear in mode order in the fall-through code, so the source
    // ordering 0x4002ee98,eea8,eeb8,eec8,eed8 is NOT the mode ordering.
    static void (*const helpers[])(IirState*) = {
        IirCalcLowPass,    // mode 1
        IirCalcHighPass,   // mode 2
        IirCalcLowShelf,   // mode 3
        IirCalcHighShelf,  // mode 4
        IirCalcPeakingEq,  // mode 5
    };

    if (mode >= 1 && mode <= 5) {
        helpers[mode - 1](state);
    }

    float divisor = state->coefA0;
    state->coeff_norm0 = ::vu0::ps2_div(state->coefB0, divisor);
    state->coeff_norm4 = ::vu0::ps2_div(state->coefA2, divisor);
    state->coeff_norm1 = ::vu0::ps2_div(state->coefB1, divisor);
    state->coeff_norm2 = ::vu0::ps2_div(state->coefB2, divisor);
    state->coeff_norm3 = ::vu0::ps2_div(state->coefA1, divisor);
}

// Exact port of IirFilter (PREVIEW KERNEL 0x4002ef58):
// UPGRADED: mods -- IirFilter is hookable
inline void IirFilter(IirState* state, int32_t count, float* samples) {
    AOM_MOD_HOOK(IirFilter, state, count, samples);
    const float b0 = state->coeff_norm0;  // f13 = *(a0+0x34)
    const float b1 = state->coeff_norm1;  // f12 = *(a0+0x38)
    const float b2 = state->coeff_norm2;  // f11 = *(a0+0x3c)
    const float a1 = state->coeff_norm3;  // f10 = *(a0+0x40)
    const float a2 = state->coeff_norm4;  // f9  = *(a0+0x44)
    const float x1s = state->inHist1;     // f0 = *(a0+0x20)  x[-1]
    const float x2s = state->inHist2;     // f4 = *(a0+0x1c)  x[-2]
    const float y1s = state->outHist1;    // f5 = *(a0+0x28)  y[-1]
    const float y2s = state->outHist2;    // f2 = *(a0+0x24)  y[-2]

    // 4002ef70/efa4/efac load samples[0..2] unconditionally, before any count test, and
    // 4002efb4/efbc/efc0 spill all three to the frame. Reproduced as-is: the binary does
    // not guard these on count, and the buffer is the caller's.
    const float x0 = samples[0];  // f8
    const float x1 = samples[1];  // f7
    const float x2 = samples[2];  // f14
    // sp+8 is written (4002efc0, 4002f060) and never reloaded -- a dead slot with no
    // observable effect, so it is not modelled. Only sp+0/sp+4 are read back at 4002f064/f06c.
    float sp0 = x0, sp1 = x1;  // sp+0, sp+4

    // 4002ef98..efd0
    const float y0 = b0 * x0 + b1 * x1s + b2 * x2s - a1 * y1s - a2 * y2s;
    samples[0] = y0;
    // 4002efd4..eff8 -- note b2 multiplies x1s here (the shifted input) and a1 multiplies y0
    const float y1 = b0 * x1 + b1 * x0 + b2 * x1s - a1 * y0 - a2 * y1s;
    samples[1] = y1;

    if (count > 2) {             // 4002eff4 beq on (2 < a1)
        float xm2 = x0;          // f7  x[i-2]   (4002f000 mov.s f7,f8)
        float xm1 = x1;          // f5  x[i-1]   (4002effc mov.s f5,f7)
        float xi = x2;           // f6  x[i]     (4002f004 mov.s f6,f14)
        float* p = samples + 2;  // v1 = a2 + 8
        int32_t n = count - 2;   // v0 = a1 - 2
        do {
            const float ym1 = p[-1];  // f2 = *(v1-4)  previously written output
            const float ym2 = p[-2];  // f1 = *(v1-8)
            float acc = b0 * xi;      // f0
            acc += b1 * xm1;          // f3
            acc += b2 * xm2;          // f4
            acc -= a1 * ym1;
            acc -= a2 * ym2;
            xm2 = xm1;  // 4002f024 mov.s f7,f5
            xm1 = xi;   // 4002f034 mov.s f5,f6
            // 4002f03c reads ONE PAST on the final pass (p[1] == samples[count]); the value
            // reaches only the dead sp+8 spill, so it is loaded and never used. Faithful.
            xi = p[1];  // f6 = *(v1+4)
            *p = acc;   // 4002f04c swc1 f0,0(v1)
            ++p;        // 4002f054 addiu v1,v1,4
            --n;        // 4002f02c
        } while (n != 0);  // 4002f050 bne v0,zero
        sp0 = xm2;
        sp1 = xm1;  // 4002f058/f05c (f060 -> dead sp+8)
    }

    state->inHist2 = sp0;                  // 4002f074 -- last two INPUTS
    state->inHist1 = sp1;                  // 4002f078
    state->outHist2 = samples[count - 2];  // 4002f07c/f080 -- last two OUTPUTS
    state->outHist1 = samples[count - 1];  // 4002f084/f088
}

// Exact port of IirCalcLowPass (PREVIEW KERNEL 0x4002E780)
// Name invented: not in the binary
// UPGRADED: mods -- IirCalcLowPass is hookable
inline void IirCalcLowPass(IirState* state) {
    AOM_MOD_HOOK(IirCalcLowPass, state);
    float w = state->freq;
    w = w / 48000.0f;
    w = w + w;
    w = w * 0x1.921fb4p+1f;

    const float alpha = sinf(w) / 6.0f;  // 4002e7e0 jal sinf; 4002e7f8 div.s f22,f0,f1

    // Each store below sits in the DELAY SLOT of the NEXT `jal cosf`, so it commits the
    // value computed from the PREVIOUS call's result -- transcribed in that order.
    state->coefB0 = (1.0f - cosf(w)) * 0.5f;  // 4002e7fc call, 4002e804..e814 store
    state->coefB1 = 1.0f - cosf(w);           // 4002e810 call, 4002e81c..e824 store
    state->coefA0 = alpha + 1.0f;             // 4002e828 add.s f1,f22,f21; 4002e838 store
    state->coefB2 = (1.0f - cosf(w)) * 0.5f;  // 4002e820 call, 4002e82c..e844 store
    state->coefA2 = 1.0f - alpha;             // 4002e834 sub.s f21,f21,f22; 4002e850 store
    state->coefA1 = cosf(w) * -2.0f;          // 4002e840 call, 4002e854 mul, 4002e868 store
}

// Exact port of IirCalcHighPass (PREVIEW KERNEL 0x4002E880)
// Name invented: not in the binary
// UPGRADED: mods -- IirCalcHighPass is hookable
inline void IirCalcHighPass(IirState* state) {
    AOM_MOD_HOOK(IirCalcHighPass, state);
    float w = state->freq;
    w = w / 48000.0f;
    w = w + w;
    w = w * 0x1.921fb4p+1f;

    const float alpha = sinf(w) / 6.0f;  // 4002e8e0 jal sinf; 4002e8f8 div.s f22,f0,f1

    state->coefB0 = (cosf(w) + 1.0f) * 0.5f;  // 4002e8fc call, 4002e904..e914 store
    state->coefB1 = -(cosf(w) + 1.0f);        // 4002e910 call, 4002e91c/e920 neg.s, e928 store
    state->coefA0 = alpha + 1.0f;             // 4002e92c add.s f1,f22,f21; 4002e93c store
    state->coefB2 = (cosf(w) + 1.0f) * 0.5f;  // 4002e924 call, 4002e930..e948 store
    state->coefA2 = 1.0f - alpha;             // 4002e938 sub.s f21,f21,f22; 4002e954 store
    state->coefA1 = cosf(w) * -2.0f;          // 4002e944 call, 4002e958 mul, 4002e96c store
}

// Exact port of IirCalcPeakingEq (PREVIEW KERNEL 0x4002E980)
// Name invented: not in the binary
// UPGRADED: mods -- IirCalcPeakingEq is hookable
inline void IirCalcPeakingEq(IirState* state) {
    AOM_MOD_HOOK(IirCalcPeakingEq, state);
    const float a = powf(10.0f, state->q_factor / 40.0f);  // 4002e9b0..e9dc; f24 = A

    float w = state->freq;
    w = w / 48000.0f;
    w = w + w;
    w = w * 0x1.921fb4p+1f;

    const float alpha = sinf(w) / 6.0f;                   // 4002ea14 jal sinf; 4002ea30 div.s f22,f0,f1
    const float alpha_a = alpha * a;                      // 4002ea34 mul.s f21,f22,f24
    const float alpha_over_a = ::vu0::ps2_div(alpha, a);  // 4002ea40 div.s f22,f22,f24

    state->coefB0 = alpha_a + 1.0f;       // 4002ea44 add.s f0,f21,f23; 4002ea50 store
    state->coefB2 = 1.0f - alpha_a;       // 4002ea48 sub.s f21,f23,f21; 4002ea5c store
    state->coefA0 = alpha_over_a + 1.0f;  // 4002ea58 add.s f1,f22,f23; 4002ea68 store
    state->coefB1 = cosf(w) * -2.0f;      // 4002ea4c call, 4002ea60 mul, 4002ea70 store
    state->coefA2 = 1.0f - alpha_over_a;  // 4002ea64 sub.s f23,f23,f22; 4002ea74 store
    state->coefA1 = cosf(w) * -2.0f;      // 4002ea6c call, 4002ea78 mul, 4002ea8c store
}

// Exact port of IirCalcLowShelf (PREVIEW KERNEL 0x4002EAA8)
// Name invented: not in the binary
// UPGRADED: mods -- IirCalcLowShelf is hookable
inline void IirCalcLowShelf(IirState* state) {
    AOM_MOD_HOOK(IirCalcLowShelf, state);
    const float a = powf(10.0f, state->q_factor / 40.0f);  // 4002eae0..eafc

    float w = state->freq;
    w = w / 48000.0f;
    w = w + w;
    w = w * 0x1.921fb4p+1f;

    const float am1 = a - 1.0f;                                       // 4002eb18 sub.s f23,f22,f20
    const float ap1 = a + 1.0f;                                       // 4002eb38 add.s f24,f22,f20
    const float twoA = a + a;                                         // 4002eb44 add.s f25,f22,f22
    const float beta = static_cast<float>(                            // dptofp
        std::sqrt(static_cast<double>((a * a + 1.0f) - am1 * am1)));  // fptodp -> sqrt

    state->coefB0 = a * ((ap1 - am1 * cosf(w)) + beta * sinf(w));  // 4002eb9c store
    state->coefB1 = twoA * (am1 - ap1 * cosf(w));                  // 4002ebb4 store
    state->coefB2 = a * ((ap1 - am1 * cosf(w)) - beta * sinf(w));  // 4002ebdc store
    state->coefA0 = (ap1 + am1 * cosf(w)) + beta * sinf(w);        // 4002ec00 store
    state->coefA1 = (am1 + ap1 * cosf(w)) * -2.0f;                 // 4002ec20 store
    state->coefA2 = (ap1 + am1 * cosf(w)) - beta * sinf(w);        // 4002ec58 store
}

// Exact port of IirCalcHighShelf (PREVIEW KERNEL 0x4002EC70)
// Name invented: not in the binary
// UPGRADED: mods -- IirCalcHighShelf is hookable
inline void IirCalcHighShelf(IirState* state) {
    AOM_MOD_HOOK(IirCalcHighShelf, state);
    const float a = powf(10.0f, state->q_factor / 40.0f);  // 4002eca4..eccc

    float w = state->freq;
    w = w / 48000.0f;
    w = w + w;
    w = w * 0x1.921fb4p+1f;

    const float am1 = a - 1.0f;                                       // 4002ece8 sub.s f24,f23,f20
    const float ap1 = a + 1.0f;                                       // 4002ed08 add.s f25,f23,f20
    const float negTwoA = a * -2.0f;                                  // 4002ed14 mul.s f22,f23,f22 (f22 was 0xC0000000)
    const float beta = static_cast<float>(                            // dptofp
        std::sqrt(static_cast<double>((a * a + 1.0f) - am1 * am1)));  // fptodp -> sqrt

    state->coefB0 = a * ((ap1 + am1 * cosf(w)) + beta * sinf(w));  // 4002ed6c store
    state->coefB1 = negTwoA * (am1 + ap1 * cosf(w));               // 4002ed84 store
    state->coefB2 = a * ((ap1 + am1 * cosf(w)) - beta * sinf(w));  // 4002edac store
    state->coefA0 = (ap1 - am1 * cosf(w)) + beta * sinf(w);        // 4002edd0 store
    const float t = am1 - ap1 * cosf(w);                           // 4002edd8/eddc
    state->coefA1 = t + t;                                         // 4002ede0/ede8 store
    state->coefA2 = (ap1 - am1 * cosf(w)) - beta * sinf(w);        // 4002ee20 store
}

// Exact port of Sg2RemoteTickProc (PREVIEW KERNEL 0x400245F8)
// UPGRADED: mods -- Sg2RemoteTickProc is hookable
// Sg2CtrlTickProc id 4. The one sceSifCallRpc is the rule-4(a) boundary (sg2_iop_backend.h); the
// ring bookkeeping around it is EE code. 0x400D7CC0 is the 400-byte IOP reply, +0x184 its DMA
// busy word.
inline void Sg2RemoteTickProc() {
    AOM_MOD_HOOK(Sg2RemoteTickProc);
    auto cell = [](uint32_t a) { return reinterpret_cast<int32_t*>(static_cast<uintptr_t>(a)); };
    constexpr uint32_t kDmaRing = cell::kernel::sg2RemoteDmaRing, kDmaRd = cell::kernel::sg2RemoteDmaRead;
    constexpr uint32_t kRing = cell::kernel::sg2RemoteCmdRing, kWr = cell::kernel::sg2RemoteCmdWrite,
                       kRd = cell::kernel::sg2RemoteCmdRead;
    constexpr uint32_t kFlat = cell::kernel::sg2RemoteSendBuf, kReply = cell::kernel::sg2RemoteReply;

    int32_t* dma = cell(kDmaRing + static_cast<uint32_t>(*cell(kDmaRd)) * 20u);  // 40024608..40
    if (dma[4] == -1) {                                                          // 40024648 / 4c
        dma[4] = -2;                                                             // 4002465c
        *cell(kReply + 0x184u) = 1;                                              // 4002468c (jal delay slot)
        Sg2RemoteSend(dma[0], dma[1], dma[2], dma[3]);                           // 40024688
    }

    const int32_t rd = *cell(kRd);  // 400246a4
    const int32_t wr = *cell(kWr);  // 400246a8
    int32_t head = 0, tail;         // s2, s0
    if (wr < rd) {                  // 400246ac slt / beql
        head = wr;                  // 400246bc
        tail = 512 - rd;            // 400246c0
    } else {
        tail = wr - rd;  // 400246b4 (beql delay)
    }
    if (tail != 0) {  // 400246c4
        std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(kFlat)),
                    ::kernel::ps2mem::ps2ptr<const void>(
                        static_cast<std::uint32_t>(kRing + static_cast<uint32_t>(*cell(kRd)) * 16u)),
                    static_cast<size_t>(tail) * 16u);  // 400246e4
    }
    if (head != 0) {  // 400246fc
        std::memcpy(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(kFlat + static_cast<uint32_t>(tail) * 16u)),
            ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(kRing)),
            static_cast<size_t>(head) * 16u);  // 40024714
    }
    sceSifCallRpc(cell::kernel::sg2RemoteClient, 0, 1, kFlat, (tail + head) * 16, kReply, 400, 0u, 0u);  // 40024748
    *cell(kRd) = *cell(kWr);  // 40024750 / 64

    int32_t* const dmaRd = cell(kDmaRd);  // 40024754
    const int32_t d = *dmaRd;             // 4002475c
    dma = cell(kDmaRing + static_cast<uint32_t>(d) * 20u);
    if (dma[4] == -2 && *cell(kReply + 0x184u) == 0) {  // 40024780 / 8c
        dma[4] = 0;                                     // 400247a8
        *dmaRd = (d + 1) % 32;                          // 40024794..b8
    }
}

extern "C" void aomcc_shockDecodeHook(std::uint32_t ps2CodeWord, std::uint8_t* node, std::uint32_t data);

// Exact port of shockDecodeFlags (PREVIEW KERNEL 0x40006D10)
// Name invented: not in the binary
// UPGRADED: mods -- shockDecodeFlags is hookable
inline std::uint32_t shockDecodeFlags(ShockRequest* node, std::uint32_t hook) {
    AOM_MOD_HOOK(shockDecodeFlags, node, hook);
    auto at = [](std::uint32_t addr) -> const std::uint8_t* {
        return reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(addr));
    };
    bool motorOn = false;
    const std::uint8_t state = node->state;
    if ((state & kShockFlagsActive) == 0)
        return 0;
    std::uint32_t stream = node->flagsStream;
    if (stream == 0) {
        node->state = state & ~kShockFlagsActive;
        return 0;
    }

    std::uint32_t idx = node->flagsCursor;
    std::uint32_t delta = node->flagsSegLen;
    const std::uint8_t* p = at(stream + idx);
    std::uint8_t op = p[0];
    while ((delta & 0xFFFFu) == 0) {
        if (op == 0x80) {
            node->state &= ~kShockFlagsActive;
            return motorOn;
        }
        if ((op & 0x80) != 0) {
            std::uint32_t next = idx;
            switch (op & 0x3F) {
            case kShockFlagsOpJump:
                next = idx + static_cast<std::uint32_t>(static_cast<std::int8_t>(p[1]));
                node->flagsCursor = static_cast<std::uint16_t>(next);
                break;
            case kShockFlagsOpLoopStart:
                next = idx + 2;
                node->flagsCursor = static_cast<std::uint16_t>(next);
                node->flagsLoopCount = p[1];
                break;
            case kShockFlagsOpLoopEnd:
                if (node->flagsLoopCount == 0) {
                    next = idx + 2;
                } else {
                    node->flagsLoopCount = static_cast<std::uint8_t>(node->flagsLoopCount - 1);
                    next = idx + static_cast<std::uint32_t>(static_cast<std::int8_t>(p[1]));
                }
                node->flagsCursor = static_cast<std::uint16_t>(next);
                break;
            case kShockFlagsOpCallback:
                next = idx + static_cast<std::uint32_t>(static_cast<std::int8_t>(p[1])) + 2;
                node->flagsCursor = static_cast<std::uint16_t>(next);
                if (hook != 0) {
                    aomcc_shockDecodeHook(hook, reinterpret_cast<std::uint8_t*>(node),
                                          stream + (next & 0xFFFFu));  // 40006de0 jalr s1
                    stream = node->flagsStream;
                    next = node->flagsCursor;
                    delta = node->flagsSegLen;
                }
                break;
            default:
                break;  // decodes the same byte again
            }
            idx = next & 0xFFFFu;
        } else {
            const std::uint32_t pos = node->flagsPos + (op & 0x3Fu);
            const std::uint32_t prev = node->flagsTime;
            node->flagsPos = static_cast<std::uint16_t>(pos);
            node->flagsSegStart = static_cast<std::uint16_t>(prev);
            const std::int32_t target = static_cast<std::int32_t>(pos * node->timeScale) >> 6;
            const std::uint32_t step = static_cast<std::uint32_t>(target) - prev;
            node->flagsSegEnd = static_cast<std::uint16_t>(target);
            node->flagsSegLen = static_cast<std::uint16_t>(step);
            if (static_cast<std::int16_t>(step) > 0) {
                delta = step;
            } else {
                node->flagsSegEnd = static_cast<std::uint16_t>(prev + 1);
                node->flagsSegLen = 1;
                delta = 1;
            }
        }
        p = at(stream + idx);
        op = p[0];
    }

    const std::uint32_t count = node->flagsTime + 1u;
    node->flagsTime = static_cast<std::uint16_t>(count);
    if ((op & 0x40) != 0) {
        const std::uint32_t mode = node->intensity;
        const std::int32_t c = static_cast<std::int16_t>(count);
        if ((mode >> 7) != 0) {
            const std::int32_t rem = c % (static_cast<std::int32_t>(mode >> 4) - 5);
            motorOn = rem == 0 ? ((mode >> 4) ^ 0xFu) == 0 : true;
        } else {
            const std::int32_t rem = c % (9 - static_cast<std::int32_t>(mode >> 4));
            motorOn = rem == 0;
        }
    }
    if (static_cast<std::int16_t>(node->flagsTime) < static_cast<std::int32_t>(node->flagsSegEnd))
        return motorOn;

    node->flagsSegLen = 0;
    const std::uint32_t next = node->flagsCursor + 1u;
    node->flagsCursor = static_cast<std::uint16_t>(next);
    if (*at(stream + (next & 0xFFFFu)) == 0x80)
        node->state &= ~kShockFlagsActive;
    return motorOn;
}

// Exact port of shockDecodeLevel (PREVIEW KERNEL 0x40006FA0)
// Name invented: not in the binary
// UPGRADED: mods -- shockDecodeLevel is hookable
inline std::int32_t shockDecodeLevel(ShockRequest* node, std::uint32_t hook) {
    AOM_MOD_HOOK(shockDecodeLevel, node, hook);
    auto at = [](std::uint32_t addr) -> const std::uint8_t* {
        return reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(addr));
    };
    std::int32_t count = 0;
    std::int32_t sum = 0;
    const std::uint8_t state = node->state;
    if ((state & kShockLevelActive) == 0)
        return 0;
    std::uint32_t stream = node->levelStream;
    if (stream == 0) {
        node->state = state & ~kShockLevelActive;
        return 0;
    }

    std::uint32_t idx = node->levelCursor;
    std::uint32_t delta = node->levelSegLen;
    std::uint32_t ptr = stream + idx;
    std::uint8_t op = *at(ptr);
    while (static_cast<std::int16_t>(delta) == 0) {
        if (op == 0x80) {
            node->state &= ~kShockLevelActive;
            return 0;
        }
        if ((op & 0x80) != 0) {
            std::uint32_t next = idx;
            switch (op & 0x3F) {
            case kShockLevelOpJump:
                next = idx + static_cast<std::uint32_t>(static_cast<std::int8_t>(at(ptr)[1]));
                node->levelCursor = static_cast<std::uint16_t>(next);
                break;
            case kShockLevelOpLoopStart:
                next = idx + 2;
                node->levelCursor = static_cast<std::uint16_t>(next);
                node->levelLoopCount = at(ptr)[1];
                break;
            case kShockLevelOpLoopEnd:
                if (node->levelLoopCount == 0) {
                    next = idx + 2;
                } else {
                    node->levelLoopCount = static_cast<std::uint8_t>(node->levelLoopCount - 1);
                    next = idx + static_cast<std::uint32_t>(static_cast<std::int8_t>(at(ptr)[1]));
                }
                node->levelCursor = static_cast<std::uint16_t>(next);
                break;
            case kShockLevelOpCallback:
                // Advances the FLAGS stream's index (node+8), not node+0x18 (40007050/40007068).
                node->flagsCursor =
                    static_cast<std::uint16_t>(node->flagsCursor + static_cast<std::int8_t>(at(ptr)[1]) + 2);
                if (hook != 0) {
                    aomcc_shockDecodeHook(hook, reinterpret_cast<std::uint8_t*>(node), ptr);  // 4000706c jalr s3
                    stream = node->levelStream;
                    next = node->levelCursor;
                    delta = node->levelSegLen;
                }
                break;
            default:
                break;  // decodes the same byte again
            }
            idx = next & 0xFFFFu;
        } else {
            const std::uint32_t param = op & 0x3Fu;
            const std::uint32_t pos = node->levelPos + param;
            node->levelTo = at(ptr)[1];
            const std::uint32_t prev = node->levelTime;
            node->levelSegStart = static_cast<std::uint16_t>(prev);
            node->levelPos = static_cast<std::uint16_t>(pos);
            const std::int32_t target = static_cast<std::int32_t>(pos * node->timeScale) >> 6;
            const std::uint32_t step = static_cast<std::uint32_t>(target) - prev;
            node->levelSegEnd = static_cast<std::uint16_t>(target);
            node->levelSegLen = static_cast<std::uint16_t>(step);
            if (static_cast<std::int16_t>(step) > 0) {
                if (count == 0) {
                    delta = step;
                } else {
                    const std::int32_t avg = sum / count;
                    sum = 0;
                    node->levelCursor = static_cast<std::uint16_t>(idx + 0xFFFEu);
                    node->levelSegEnd = static_cast<std::uint16_t>(prev + 1);
                    count = 0;
                    node->levelSegLen = 1;
                    node->levelPos = static_cast<std::uint16_t>(pos - param);
                    idx = node->levelCursor;
                    node->levelTo = static_cast<std::uint8_t>(avg);
                    delta = 1;
                }
            } else {
                const std::uint32_t next = idx + 2;
                node->levelCursor = static_cast<std::uint16_t>(next);
                ++count;
                node->levelSegLen = 0;
                sum += node->levelTo;
                idx = next & 0xFFFFu;
                delta = 0;
            }
        }
        ptr = stream + idx;
        op = *at(ptr);
    }

    const std::int32_t divisor = static_cast<std::int16_t>(delta);
    const std::uint32_t pos32 = node->levelTime + 1u;
    const std::int32_t pos = static_cast<std::int16_t>(pos32);
    const std::int32_t end = node->levelSegEnd;
    const std::int32_t from = node->levelFrom;
    const std::uint8_t to = node->levelTo;
    const std::uint32_t mix = static_cast<std::uint32_t>(from * (end - pos)) +
                              static_cast<std::uint32_t>(to * (pos - static_cast<std::int32_t>(node->levelSegStart)));
    node->levelTime = static_cast<std::uint16_t>(pos32);
    const bool before = pos < end;
    std::int32_t level = static_cast<std::int32_t>(mix) / divisor;
    level = static_cast<std::int32_t>(static_cast<std::uint32_t>(level) * node->intensity) / 255;
    if (before)
        return level;

    const std::uint32_t next = idx + 2;
    node->levelFrom = to;
    node->levelCursor = static_cast<std::uint16_t>(next);
    node->levelSegLen = 0;
    if (*at(stream + (next & 0xFFFFu)) == 0x80)
        node->state &= ~kShockLevelActive;
    return level;
}

extern "C" void aomcc_shockListFree(std::uint32_t ps2CodeWord, std::uint8_t* node, std::uint32_t pool);

// Exact port of Shock_Decode (PREVIEW KERNEL 0x40007650)
// UPGRADED: mods -- Shock_Decode is hookable
inline void Shock_Decode(void* listHead, std::uint8_t* outOrFlags, std::uint8_t* outSum) {
    AOM_MOD_HOOK(Shock_Decode, listHead, outOrFlags, outSum);
    if (listHead == nullptr)
        return;
    auto word = [](std::uint32_t addr) -> std::uint32_t& {
        return *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(addr));
    };
    auto hook = [&word]() -> std::uint32_t {
        return ps2mem::ps2ptr<const ShockVoiceSetRegistry>(word(cell::kernel::shockVoiceSetRegistry))->decodeHook;
    };
    std::uint32_t* const list = static_cast<std::uint32_t*>(listHead);

    std::int32_t level = 0;
    std::uint32_t flags = 0;
    for (std::uint32_t node = list[0]; node != 0; node = ps2mem::ps2ptr<const ShockRequest>(node)->next) {
        ShockRequest* const p = ps2mem::ps2ptr<ShockRequest>(node);
        level += shockDecodeLevel(p, hook());
        flags |= shockDecodeFlags(p, hook());
    }
    if (level >= 256)
        level = 255;
    *outSum = static_cast<std::uint8_t>(level);
    *outOrFlags = static_cast<std::uint8_t>(flags);

    std::uint32_t node = list[0];
    while (node != 0) {
        ShockRequest* const p = ps2mem::ps2ptr<ShockRequest>(node);
        if (p->state != 0) {
            node = p->next;
            continue;
        }
        const std::uint32_t prev = p->prev;
        const std::uint32_t next = p->next;
        if (prev != 0)
            ps2mem::ps2ptr<ShockRequest>(prev)->next = next;
        else
            list[0] = next;
        if (next != 0)
            ps2mem::ps2ptr<ShockRequest>(next)->prev = p->prev;
        if (list[2] != 0)
            aomcc_shockListFree(list[2], reinterpret_cast<std::uint8_t*>(p), list[3]);  // 40007740 jalr v0
        node = next;
    }
}

// Exact port of Shock_SetShockVoiceSet (PREVIEW KERNEL 0x40007528). Fourteen instructions:
// UPGRADED: mods -- Shock_SetShockVoiceSet is hookable
inline std::int32_t Shock_SetShockVoiceSet(std::int32_t index, void* vset) {
    AOM_MOD_HOOK(Shock_SetShockVoiceSet, index, vset);
    const std::uint32_t regAddr = shockVoiceSetRegistry();
    std::int32_t ret = -1;  // addiu a3,zero,-1 (beq delay slot, always runs)
    if (regAddr == 0)
        return ret;
    const ShockVoiceSetRegistry* const reg = ::kernel::ps2mem::ps2ptr<const ShockVoiceSetRegistry>(regAddr);
    if (static_cast<std::uint32_t>(index) < static_cast<std::uint32_t>(reg->capacity)) {
        ret = index;
        *::kernel::ps2mem::ps2ptr<std::int32_t>(reg->slots + static_cast<std::uint32_t>(index) * 4u) =
            static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(vset)));
    }
    return ret;
}

// Exact port of ____VolPerBackup (PREVIEW KERNEL 0x4001F858). Twenty instructions, no calls, no globals
// UPGRADED: mods -- ____VolPerBackup is hookable
inline void ____VolPerBackup(void* obj, std::int32_t toBackup) {
    AOM_MOD_HOOK(____VolPerBackup, obj, toBackup);
    ::kernel::Sg2ExStAdpcmWork* const base = static_cast<::kernel::Sg2ExStAdpcmWork*>(obj);
    std::int32_t* dst;
    const std::int32_t* src;
    if (toBackup == 0) {  // beql taken
        dst = base->trkVolume;
        src = base->volPerBackup;
    } else {  // beql not taken (slot nullified)
        dst = base->volPerBackup;
        src = base->trkVolume;
    }
    for (int i = 0; i < 16; ++i) {  // 8 passes x 2 words
        dst[i] = src[i];
    }
}

// Exact port of ____VolReflection (PREVIEW KERNEL 0x4001F7C8)
// thirty-five instructions
// UPGRADED: mods -- ____VolReflection is hookable
inline void ____VolReflection(std::int32_t work) {
    AOM_MOD_HOOK(____VolReflection, work);
    const ::kernel::Sg2ExStAdpcmWork* const w =
        ::kernel::ps2mem::ps2ptr<const ::kernel::Sg2ExStAdpcmWork>(static_cast<std::uint32_t>(work));
    if (w->state < kExStAdpcmPlaying)
        return;                                    // slti 16 ; bnel
    std::int32_t ordinal = 0;                      // s2
    for (std::int32_t bit = 0; bit < 48; ++bit) {  // sltiu v0,s0,48 ; bne
        const std::uint64_t mask = w->voiceMask;   // ld v0,160(s1)
        if ((mask & (1ull << (bit & 63))) == 0)
            continue;                                      // dsllv ; and ; beq
        Sg2ExStAdpcmApplyTrackVolume(work, bit, ordinal);  // jal 0x4001F340
        ++ordinal;                                         // addiu s2,s2,1
    }
}

inline void all_keyoff(int32_t classIdx) {
    int32_t slots[48];  // the frame's output array
    const int32_t cls = sg2ModRecBase()[classIdx].slotClass;
    const int32_t n = Sg2SlotFindSlotClass(slots, cls);
    for (int32_t i = n - 1; i >= 0; --i) {  // backwards, as the binary does
        const int32_t slot = slots[i];
        const bool low = slot < 24;                          // slti v0,24
        Sg2SlotSetKeyOffBit(low ? 0 : 1,                     // xori: bank
                            1 << (low ? slot : slot - 24));  // sllv: bit within the bank
    }
}

inline void debug_mod_config(std::int32_t index, char* out, std::int32_t phase) {
    // The 208-byte frame: sp+0..3 hold the blink pair, sp+16 is the 128-byte staging
    // buffer every sprintf/strcat works in, sp+144.. are the saved registers.
    char frame[144];
    char* const buf = frame + 16;

    // 40021c8c..40021c9c  lwl a3,3(t2) / lwr a3,0(t2) then swl/swr to sp -- an unaligned
    //   4-byte copy of 0x400361A0 into the frame, giving "#" at +0 and "-" at +2.
    std::memcpy(frame, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::kernel::strVolMarkers)),
                4);

    if (index < 0)
        return;  // 40021cb8 bltz a0

    // 40021ca0..40021cb4 (the binary computes this before the guard; pure arithmetic)
    const ::kernel::Sg2Mod* const rec = &sg2ModRecBase()[index];

    const char reset = static_cast<char>(strVolEmpty());
    out[0] = reset;
    buf[0] = reset;

    std::sprintf(buf, ::kernel::ps2mem::ps2ptr<const char>(  // 40021ce4
                          static_cast<std::uint32_t>(cell::kernel::strVolMidiChHeader)));
    std::strcat(buf, ::kernel::ps2mem::ps2ptr<const char>(  // 40021cf4
                         static_cast<std::uint32_t>(cell::kernel::strVolIndent)));

    // 40021cfc..40021d14  srl/addu/sra/sll/subu is the compiler's signed `phase % 2`;
    //   doubling it selects frame+0 ("#") or frame+2 ("-") -- the marker blinks.
    const std::int32_t blink = (phase % 2) * 2;

    // 40021d18..40021d54  sixteen MIDI channels at rec+792, stride 112. The reload sits in
    //   a BRANCH-LIKELY delay slot (bgezl), so the final pass does not read a 17th entry.
    const ::kernel::Sg2ModMidiCh* chan = &rec->midiCh[0];
    std::int32_t entry = static_cast<std::int32_t>(chan->progChunk);
    for (std::int32_t n = 15; n >= 0; --n) {
        ++chan;  // 40021d24, always
        if (entry != 0)
            std::strcat(buf, frame + blink);  // 40021d2c
        else
            std::strcat(buf, ::kernel::ps2mem::ps2ptr<const char>(  // 40021d44 "_"
                                 static_cast<std::uint32_t>(cell::kernel::strVolChIdle)));
        if (n > 0)
            entry = static_cast<std::int32_t>(chan->progChunk);
    }

    std::strcat(buf, ::kernel::ps2mem::ps2ptr<const char>(  // 40021d60 "\n"
                         static_cast<std::uint32_t>(cell::kernel::strVolNewline)));
    std::strcat(out, buf);  // 40021d6c

    std::sprintf(buf,
                 ::kernel::ps2mem::ps2ptr<const char>(  // 40021d80
                     static_cast<std::uint32_t>(cell::kernel::strVolSlClsid)),
                 rec->slotClass);
    std::strcat(out, buf);  // 40021d8c

    // 40021d94..40021e0c  a bnel chain on rec+0x14; every arm reloads rec+0x268 into a3
    //   in its delay slot, which is why the sprintf below can read it on all four paths.
    const std::int32_t mode = rec->mode;
    std::uintptr_t modeStr;
    if (mode == kBgmPlayModule)
        modeStr = cell::kernel::strVolModeBgm;  // 40021db0
    else if (mode == kSePlayModule)
        modeStr = cell::kernel::strVolModeSe;  // 40021dd4
    else if (mode == kAdpcmStreamModule)
        modeStr = cell::kernel::strVolModeAdpcm;  // 40021df4
    else
        modeStr = cell::kernel::strVolModeUnknown;  // 40021e08
    std::strcat(out, reinterpret_cast<const char*>(modeStr));

    std::sprintf(buf,
                 ::kernel::ps2mem::ps2ptr<const char>(  // 40021e20
                     static_cast<std::uint32_t>(cell::kernel::strVolMidiBuf)),
                 512,  // 40021e18 immediate
                 rec->midiBufRd, rec->midiBufWr);
    std::strcat(out, buf);  // 40021e2c

    std::strcat(out, ::kernel::ps2mem::ps2ptr<const char>(  // 40021e3c
                         static_cast<std::uint32_t>(cell::kernel::strVolParamHeader)));

    std::sprintf(buf,
                 ::kernel::ps2mem::ps2ptr<const char>(  // 40021e58
                     static_cast<std::uint32_t>(cell::kernel::strVolMasterVol)),
                 rec->masVolL, rec->masVolR, rec->masPan);
    std::strcat(out, buf);  // 40021e64

    std::sprintf(buf,
                 ::kernel::ps2mem::ps2ptr<const char>(  // 40021e7c
                     static_cast<std::uint32_t>(cell::kernel::strVolNoteShift)),
                 rec->noteShift, rec->masTune);
    std::strcat(out, buf);  // 40021e88

    std::strcat(out, ::kernel::ps2mem::ps2ptr<const char>(  // 40021e98
                         static_cast<std::uint32_t>(cell::kernel::strVolTableHeader)));

    if (rec->velocityTable == 0)                                 // 40021ea4 bne
        std::sprintf(buf, ::kernel::ps2mem::ps2ptr<const char>(  // 40021eb4 "…:No"
                              static_cast<std::uint32_t>(cell::kernel::strVolVelocityNo)));
    else
        std::sprintf(buf, ::kernel::ps2mem::ps2ptr<const char>(  // 40021ecc "…:Have"
                              static_cast<std::uint32_t>(cell::kernel::strVolVelocityHave)));
    std::strcat(out, buf);  // 40021ed8

    // 40021ee4  DEAD IN THE ORIGINAL, and reproduced because rule 1 says match the binary:
    //   this sprintf writes the "Velocity Table:Have" string into the SAME staging buffer
    //   that the next sprintf immediately overwrites, and nothing reads it in between.
    std::sprintf(buf,
                 ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::kernel::strVolVelocityHave)));

    std::sprintf(buf,
                 ::kernel::ps2mem::ps2ptr<const char>(  // 40021efc
                     static_cast<std::uint32_t>(cell::kernel::strVolLfoWave)),
                 rec->lfoWaveTable + 1);  // addiu a2,a2,1
    std::strcat(out, buf);                // 40021f08
}

// Exact port of debug_sep_config (PREVIEW KERNEL 0x40025658).
// UPGRADED: mods -- debug_sep_config is hookable
inline void debug_sep_config(int32_t index, char* out) {
    AOM_MOD_HOOK(debug_sep_config, index, out);
    volatile int32_t* gCnt1 = &sepDebugPosMinutes();
    volatile int32_t* gCnt2 = &sepDebugPosSeconds();
    volatile int32_t* gCnt3 = &sepDebugPosMillis();
    uint8_t flags = strSepEmpty();
    out[0] = static_cast<char>(flags);

    if (index >= 0) {
        const ::kernel::Sg2Sep* const sep = &sg2SepRecBase()[index];
        // 400256ac `ld s0,40(v0)` -- an 8-byte load, so this cell holds a double.
        const double raw = sep->seqPosition;
        if (raw != 0.0) {  // 400256b8 dpcmp / beq
            // 400256c8/cc `ori a1,zero,0x80fc` + `dsll32 a1,a1,15` builds 0x407E000000000000
            // and 400256f4/f8 `ori 0x809c` builds 0x404E000000000000 -- the DOUBLES 480.0 and
            // 60.0, not integers. (dsll32 shifts by sa+32, i.e. 47.)
            double t = raw / 480.0;  // 400256d0 dpdiv
            if (t < 0.0)
                t = 0.0;  // 400256e0 dpcmp / bgez

            int32_t mins = static_cast<int32_t>(t / 60.0);  // 40025704 dpdiv / 40025714 dptoli
            if (mins < 0)
                mins = 0;   // 40025720 slti / movn
            *gCnt1 = mins;  // 40025730

            int32_t secs = static_cast<int32_t>(      // 40025738 litodp / 40025744 dpsub
                t - static_cast<double>(mins * 60));  //   a0 = ((mins<<4) - mins) << 2
            if (secs < 0)
                secs = 0;   // 40025758 slti / movn
            *gCnt2 = secs;  // 40025764, a delay slot

            const int32_t ms = static_cast<int32_t>(                                    // 4002578c dptoli
                (t - static_cast<double>(static_cast<int32_t>(t)))                      // 25760 dptoli / 25768 litodp
                * *::kernel::ps2mem::ps2ptr<const double>(                              // 25774 dpsub / 25784 dpmul
                      static_cast<std::uint32_t>(cell::kernel::sepDebugMsPerSecond)));  //   the double 1000.0
            *gCnt3 = (ms >= 0) ? ms : 0;                                                // 40025794 / 400257a0
        }
    }
    char buf[512];
    if (*gCnt3 >= 501)
        std::sprintf(buf,
                     ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::kernel::strSepPosition)),
                     *gCnt1, *gCnt2, *gCnt3);
    else
        std::sprintf(
            buf, ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::kernel::strSepPositionColon)),
            *gCnt1, *gCnt2, *gCnt3);
    std::strcat(out, buf);
}

// Exact port of debug_set_smfp_time_count_delta_per (PREVIEW KERNEL 0x4002B8F8).
// UPGRADED: mods -- debug_set_smfp_time_count_delta_per is hookable
inline void debug_set_smfp_time_count_delta_per(std::int32_t index, std::int32_t percent) {
    AOM_MOD_HOOK(debug_set_smfp_time_count_delta_per, index, percent);
    ::kernel::Sg2Smfp* const rec = &sg2SmfpRecBase()[index];  // 4002b8fc..0c

    if (rec->mod < 0)
        return;  // 4002b920 bltz

    rec->playerSpeed = static_cast<double>(percent);  // 4002b928 litodp / b93c sd

    // 4002b938 `ld v1,48(s1)` and its 4002b948 `sd v1,48(s1)` write the tempo cell back
    // unchanged -- a scheduling artifact with no observable effect, so nothing is emitted.
    double w = 60000000.0 / rec->bpm;  // 4002b944 dpdiv
    w = 1000000.0 / w;                 // 4002b954 dpdiv
    w = w * rec->division;             // 4002b960 dpmul

    // 4002b968 Sg2CtrlGetTickMode ; 4002b974 litodp ; 4002b988 dpadd 2^32 only when the
    //   result is NEGATIVE -- i.e. the tick mode is read as UNSIGNED.
    const double tm = static_cast<double>(static_cast<std::uint32_t>(Sg2CtrlGetTickMode()));

    double d = w / tm;          // 4002b994 dpdiv
    rec->tickStep = d;          // 4002b9a8, a delay slot
    d = d * rec->playerSpeed;   // 4002b9a4 dpmul
    rec->tickStep = d / 100.0;  // 4002b9b4 dpdiv / b9bc sd
}

inline void debug_smfp_mod_config(std::int32_t index, char* out) {
    char buf[512];  // frame -592; first saved register is at sp+512

    // 4002b610/18/5c  out[0] = *(uint8*)0x40036458 -- 0, i.e. truncate before appending.
    out[0] = static_cast<char>(strSmfpEmpty());

    const ::kernel::Sg2Smfp* const rec = &sg2SmfpRecBase()[index];  // 4002b638..48

    const std::int32_t beat = static_cast<std::int32_t>(rec->tickAccum);  // dptoli, ld a0,72(s1)
    const std::int32_t bar = static_cast<std::int32_t>(rec->division);    // dptoli, ld a0,56(s1)
    // UNRECOVERABLE: s2 is NEVER written when the `beq s0,zero` at 0x4002B674 is taken, yet
    //   0x4002B6B0 passes it to sprintf as t2. An uninitialised register has no value the
    //   binary can be asked for -- it is whatever the caller left in s2. Choice: 0, on the
    //   tie-breaker that it is the value the same C source would have shown had the
    //   compiler zeroed the slot, and the only in-image caller reaches here with a zeroed
    //   record (so `beat` is 0 and this path is the live one).
    std::int32_t position = 0;
    if (beat != 0)
        position = beat % bar;  // div s0,v0 ; mfhi

    std::sprintf(buf,
                 ::kernel::ps2mem::ps2ptr<const char>(  // 4002b6ac
                     static_cast<std::uint32_t>(cell::kernel::strSmfpBeatPosition)),
                 rec->beatsPerBar, rec->timeSigDenom, rec->barCount, rec->beatInBar, position);
    std::strcat(out, buf);  // 4002b6b8

    // The three timing cells are the LAST three words of KERNEL sect 5 (PROGBITS symbase
    // 0x40032BF0, size 0xECC -> ends 0x40033ABC), so the decoded operands are already true.
    std::int32_t* const gMin = ::kernel::ps2mem::ps2ptr<std::int32_t>(  // 0x40033AB0
        static_cast<std::uint32_t>(cell::kernel::smfpDebugTimeMinutes));
    std::int32_t* const gSec = ::kernel::ps2mem::ps2ptr<std::int32_t>(  // 0x40033AB4
        static_cast<std::uint32_t>(cell::kernel::smfpDebugTimeSeconds));
    std::int32_t* const gMs = ::kernel::ps2mem::ps2ptr<std::int32_t>(  // 0x40033AB8
        static_cast<std::uint32_t>(cell::kernel::smfpDebugTimeMillis));

    if (index >= 0 && rec->tickAccum != 0.0 && rec->playerSpeed != 0.0) {
        // 4002b6f4/f8  ori 0x809c + dsll32 15 builds the 64-bit constant
        // 0x404E000000000000 -- the IEEE-754 double 60.0, not an integer.
        double t = rec->nowTime / 60.0;  // 4002b700 dpdiv
        if (t < 0.0)
            t = 0.0;  // 4002b710 dpcmp / bgez

        std::int32_t mins = static_cast<std::int32_t>(t / 60.0);  // 4002b72c dpdiv / b738 dptoli
        if (mins < 0)
            mins = 0;  // 4002b748 slti / movn
        *gMin = mins;  // 4002b758

        std::int32_t secs = static_cast<std::int32_t>(  // 4002b764 litodp / b770 dpsub
            t - static_cast<double>(mins * 60));        //   (a0 = v0<<4 - v0, <<2)
        if (secs < 0)
            secs = 0;  // 4002b784 slti / movn
        *gSec = secs;  // 4002b790, a delay slot

        const std::int32_t ms = static_cast<std::int32_t>(                           // 4002b7b8 dptoli
            (t - static_cast<double>(static_cast<std::int32_t>(t)))                  // b78c dptoli / b794 litodp
            * *::kernel::ps2mem::ps2ptr<const double>(                               // b7a0 dpsub / b7b0 dpmul
                  static_cast<std::uint32_t>(cell::kernel::smfpDebugMsPerSecond)));  //   1000.0
        *gMs = (ms >= 0) ? ms : 0;                                                   // 4002b7c4 / 4002b7cc
    }

    // 4002b7d4/d8  Every path reaches this read: the two early exits jump to 0x4002B7D4 and
    //   0x4002B7D8, and the second one is covered by the SAME load already executed in the
    //   plain-beq delay slot at 0x4002B6F0 -- which is why that load is not dead.
    const std::int32_t msNow = *gMs;
    std::sprintf(buf,
                 reinterpret_cast<const char*>(static_cast<std::uintptr_t>(
                     msNow < 501 ? cell::kernel::strSmfpBpmTimeColon  // 4002b818, the ':' form (bnel TAKEN)
                                 : cell::kernel::strSmfpBpmTime)),    // 4002b7f0, the ' ' form (fall-through)
                 rec->bpm,                                            // ld a2,48(s1) -- %07.3f
                 *gMin, *gSec, msNow);
    std::strcat(out, buf);  // 4002b830

    std::sprintf(buf,
                 ::kernel::ps2mem::ps2ptr<const char>(  // 4002b844
                     static_cast<std::uint32_t>(cell::kernel::strSmfpPlayerSpeed)),
                 rec->playerSpeed);  // ld a2,120(s1)
    std::strcat(out, buf);           // 4002b850

    std::sprintf(buf,
                 ::kernel::ps2mem::ps2ptr<const char>(  // 4002b868
                     static_cast<std::uint32_t>(cell::kernel::strSmfpIds)),
                 index,  // a2 = s5
                 rec->mod);
    std::strcat(out, buf);  // 4002b874

    // 4002b884..98  the store sits in the ALWAYS-run delay slot of a plain beq, so the
    //   value is written first and then overwritten with 0 when rec+0x00 != 2.
    *gMin = rec->beatInBar;
    if (rec->status != kSg2SmfpPlaying)
        *gMin = 0;

    // 4002b8b0  jal debug_mod_config: a0 = rec+8, a1 = the staging buffer, a2 = *gMin.
    //   v0 is rebuilt as 0x400DB800 + index*128, i.e. the same record -- a cross-check on
    //   the base that costs nothing to state.
    debug_mod_config(rec->mod, buf, *gMin);
    std::strcat(out, buf);  // 4002b8bc
}

inline int32_t dldDescribeAddress(void* moduleNameOut, void* funcNameOut, void* moduleObj, uint32_t addr);

// Exact port of isysSearchCalledModuleFuncNameByAddr (RETAIL KERNEL 0x4000B300)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x4000B268 -- the retail body, identical words
// UPGRADED: mods -- isysSearchCalledModuleFuncNameByAddr is hookable
inline int32_t isysSearchCalledModuleFuncNameByAddr(char* moduleNameOut, char* funcNameOut, uintptr_t addr) {
    AOM_MOD_HOOK(isysSearchCalledModuleFuncNameByAddr, moduleNameOut, funcNameOut, addr);
    int32_t found = 0;  // s5
    int32_t last = 0;   // s1
    for (int32_t obj = isysGroupForFirst(static_cast<std::int32_t>(cell::kernel::executableModuleGroup)); obj != 0;
         obj = isysGroupForNext(obj)) {
        last = obj;
        found =
            dldDescribeAddress(moduleNameOut, funcNameOut, ::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(obj)),
                               static_cast<uint32_t>(addr));
        if (found != 0)
            break;
    }
    if (last != 0)
        isysGroupForExit(last);
    return found;
}

}  // namespace kernel

namespace kernel {
inline void* shockCreateNode(void* listHead, const std::uint8_t* entry, std::uint32_t word, std::uint32_t arg3,
                             std::uint32_t arg4);  // pad/shock_create_node.h
namespace ios {

// Exact port of Shock_Request (PREVIEW KERNEL 0x400075B0)
// UPGRADED: mods -- Shock_Request is hookable
inline std::int32_t Shock_Request(std::int32_t padData, std::int32_t seId, std::uint32_t patternWord, std::int32_t seq,
                                  std::int32_t flags) {
    AOM_MOD_HOOK(Shock_Request, padData, seId, patternWord, seq, flags);
    auto word = [](std::uint32_t addr) -> std::uint32_t { return *ps2mem::ps2ptr<const std::uint32_t>(addr); };
    const std::uint32_t reg = word(cell::kernel::shockVoiceSetRegistry);
    const std::uint32_t sel = patternWord & 0xFFu;
    std::uint32_t vset = 0;
    if (sel < word(reg))
        vset = word(word(reg + 4u) + sel * 4u);
    std::uint32_t entry = 0;
    if (vset != 0 &&
        static_cast<std::uint32_t>(seId) <
            ps2mem::ps2ptr<const ShockVoiceSetFile>(ps2mem::ps2ptr<const ShockVoiceSet>(vset)->file)->entryCount)
        entry = ps2mem::ps2ptr<const ShockVoiceSet>(vset)->entries + static_cast<std::uint32_t>(seId) * 4u;
    if (entry == 0)
        return 0;

    void* const node = ::kernel::shockCreateNode(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(padData))),
        ps2mem::ps2ptr<const std::uint8_t>(entry), patternWord, static_cast<std::uint32_t>(seq),
        static_cast<std::uint32_t>(flags));
    if (node != nullptr)
        static_cast<ShockRequest*>(node)->seEntry = entry;
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(node)));
}

// Exact port of Shock_SetMotor (PREVIEW KERNEL 0x40007780)
// UPGRADED: mods -- Shock_SetMotor is hookable
inline void Shock_SetMotor(int motorA, int motorB, uint8_t* rampingState) {
    AOM_MOD_HOOK(Shock_SetMotor, motorA, motorB, rampingState);
    std::uint16_t* const st = reinterpret_cast<std::uint16_t*>(rampingState);
    const std::int32_t cur = st[0];
    const std::int32_t want = motorB & 0xFF;
    const std::int32_t delta = want - cur;
    std::int32_t out = want;
    if (delta > 0) {
        const bool low = want < 61 && cur < 61;
        if (delta >= 41 || (low && cur < 51)) {
            out = 255;
        } else {
            const std::int32_t v = low ? (60 - want) * (60 - want) * 255 / 100 : delta * 255 / 40;
            out = cur < v ? v : want;
        }
    } else if (delta < 0) {
        if (delta < -30) {
            out = 0;
        } else {
            const std::int32_t v = delta * 255 / 30 + 255;
            out = v < cur ? v : want;
        }
    }

    const std::uint32_t outByte = static_cast<std::uint32_t>(out) & 0xFFu;
    st[1] = static_cast<std::uint16_t>(st[1] + outByte);
    const std::int16_t acc = static_cast<std::int16_t>(st[1]);
    if (acc >= 1035)
        st[1] = 1034;
    else if (acc < 0)
        st[1] = 0;
    const std::int32_t level = static_cast<std::int16_t>(st[1]);
    rampingState[4] = static_cast<std::uint8_t>(motorA);
    rampingState[5] = static_cast<std::uint8_t>(outByte);
    st[1] = static_cast<std::uint16_t>(static_cast<std::uint32_t>(level * 3) >> 2);
    st[0] = static_cast<std::uint16_t>(static_cast<std::uint32_t>(level << 8) / 1035u);
}

inline void all_soundmute(int32_t classIdx, int32_t muteFlag) {
    int32_t slots[48];  // the frame's output array
    const int32_t cls = sg2ModRecBase()[classIdx].slotClass;
    const int32_t n = Sg2SlotFindSlotClass(slots, cls);
    for (int32_t i = n - 1; i >= 0; --i) {  // backwards, as the binary does
        Sg2SlotSetMute(slots[i], muteFlag != 0);
    }
}

inline void all_soundoff(int32_t classIdx) {
    int32_t slots[48];  // the frame's output array
    const int32_t cls = sg2ModRecBase()[classIdx].slotClass;
    const int32_t n = Sg2SlotFindSlotClass(slots, cls);
    for (int32_t i = n - 1; i >= 0; --i) {  // backwards, as the binary does
        const int32_t slot = slots[i];
        Sg2SlotSetAdsr(slot, 0, 8);  // a1 = 0, a2 = 8
        const bool low = slot < 24;
        Sg2SlotSetKeyOffBit(low ? 0 : 1, 1 << (low ? slot : slot - 24));
    }
}

inline void all_soundpause(int32_t classIdx, int32_t pause) {
    int32_t slots[48];  // the frame's output array
    const int32_t cls = sg2ModRecBase()[classIdx].slotClass;
    const int32_t n = Sg2SlotFindSlotClass(slots, cls);
    for (int32_t i = n - 1; i >= 0; --i) {      // backwards, as the binary does
        Sg2SlotSetPause(slots[i], pause != 0);  // jal Sg2SlotSetPause(slot, s2)
    }
}

}  // namespace ios
}  // namespace kernel
