#pragma once

#include <cstdint>

#include "../../kernel/memory/ps2_memory.h"
#include "../video/mpeg_backend.h"  // _sceMpegError1
#include "../video/play_pss.h"      // mpegSetupBlockDescriptors
#include "mpeg_picture_start_decode.h"

namespace manager {

// Exact port of mpegSliceDecodeLoop (RETAIL MANAGER 0x402F90A8)
// Name invented: not in the binary
// UPGRADED: mods -- mpegSliceDecodeLoop is hookable
inline void mpegSliceDecodeLoop(uint8_t* arg_a0, int32_t arg_a1, int32_t arg_a2, int32_t arg_a3, int32_t arg_t0,
                                const int32_t* arg_t1, const int32_t* arg_t2, const int32_t* arg_t3) {
    AOM_MOD_HOOK(mpegSliceDecodeLoop, arg_a0, arg_a1, arg_a2, arg_a3, arg_t0, arg_t1, arg_t2, arg_t3);
    uint8_t* const s1 = arg_a0;
    const int32_t s5 = arg_a1;
    const int32_t s6 = arg_a2;
    const int32_t sp64 = arg_a3;  // 0x4013BDCC `sw a3,64(sp)`
    const int32_t s4 = arg_t0;
    const int32_t* const s2 = arg_t1;
    const int32_t* const s8 = arg_t2;
    const int32_t* const t3In = arg_t3;

    int32_t s3 = 1;
    int32_t s7 = 0;
    // s0 is the 0/1 result flag AND, between 0x4013C0C0/0x4013C1A8 and the `addiu s0,zero,1`
    // that follows every path out, the sp+48 frame pointer.  One register, both roles.
    std::uintptr_t s0 = 0;

    int32_t frame32[4];  // sp+32..+44, written by mpegPictureStartDecode
    int32_t frame48[4];  // sp+48..+60

    int32_t v0 = 0, v1 = 0, a1 = 0, a2 = 0, a3 = 0, t0 = 0, t1 = 0, t2 = 0, t3 = 0, t4 = 0;
    uint8_t* a0 = nullptr;
    int32_t sp0 = 0, sp8 = 0, sp16 = 0, sp24 = 0;

    v0 = *reinterpret_cast<int32_t*>(s1 + 2080);
    t4 = sp64 & 0x0008;
    *reinterpret_cast<int32_t*>(s1 + v0 * 320 + 1740) = 0;

    // The shared tails the first half ends in.
    enum class Tail {
        done,    // L_c25c
        args16,  // L_c22c: t0 = 0, t1 = 16, t2 = s5, then L_c238
        setup,   // L_c238: the last mpegSetupBlockDescriptors, then s0 = 1
    };
    const Tail tail = [&]() {
        if (t4 == 0) {
            v1 = *reinterpret_cast<int32_t*>(s1 + 352);
            if (v1 != 2)
                return Tail::done;  // L_c260
        }

        // 0x4013BDF4
        v1 = *reinterpret_cast<int32_t*>(s1 + 388);
        v0 = v1 ^ 0x0002;
        if (v1 == 3) {
            if (s4 == 2 || t4 == 0) {
                v0 = s2[0];
                a0 = s1;
                v1 = s2[1];
                a2 = 0;
                a1 = *reinterpret_cast<int32_t*>(s1 + 456);
                a3 = 0;
                sp0 = v0;
                t0 = 0;
                sp8 = v1;
                t1 = 16;
                sp16 = 0;
                t2 = s5;
                sp24 = 0;
                return Tail::setup;
            }

            // L_be50
            if (s4 == s3) {
                // 0x4013BE54..0x4013BE90
                a0 = s1;
                v0 = s2[1] >> 1;
                v1 = s2[0];
                a3 = 0;
                a1 = *reinterpret_cast<int32_t*>(s1 + 456);
                a2 = s8[0];
                t0 = 0;
                sp0 = v1;
                t1 = 8;
                sp8 = v0;
                t2 = s5;
                sp16 = s4;
                t3 = s6;
                sp24 = 0;
                mpegSetupBlockDescriptors(a0, ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(a1)),
                                          a2, a3, t0, t1, t2, t3, sp0, sp8, sp16, sp24);

                // 0x4013BE94..0x4013BED0
                v0 = s2[5] >> 1;
                a0 = s1;
                v1 = s2[4];
                a3 = 1;
                a1 = *reinterpret_cast<int32_t*>(s1 + 456);
                a2 = s8[2];
                t0 = 0;
                sp0 = v1;
                t1 = 8;
                sp8 = v0;
                t2 = s5;
                sp16 = s4;
                t3 = s6;
                sp24 = 0;
                mpegSetupBlockDescriptors(a0, ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(a1)),
                                          a2, a3, t0, t1, t2, t3, sp0, sp8, sp16, sp24);

                s0 = 1;
                return Tail::done;
            }
            if (s4 == v1) {
                // 0x4013BEE4..0x4013BEFC
                t0 = s2[1] >> 1;
                a3 = s2[0];
                a0 = s1;
                mpegPictureStartDecode(a0, frame32, t3In, a3, t0);

                // 0x4013BF00..0x4013BF3C
                v0 = s2[1] >> 1;
                a0 = s1;
                v1 = s2[0];
                a2 = 0;
                a1 = *reinterpret_cast<int32_t*>(s1 + 456);
                sp0 = v1;
                a3 = 0;
                sp8 = v0;
                t0 = 0;
                sp16 = s3;
                t1 = 8;
                sp24 = 0;
                t2 = s5;
                t3 = s6;
                mpegSetupBlockDescriptors(a0, ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(a1)),
                                          a2, a3, t0, t1, t2, t3, sp0, sp8, sp16, sp24);

                // 0x4013BF40..0x4013BF78
                v0 = frame32[0];
                a0 = s1;
                v1 = frame32[1];
                a2 = 1;
                a1 = *reinterpret_cast<int32_t*>(s1 + 456);
                a3 = 0;
                sp0 = v0;
                t0 = 0;
                sp8 = v1;
                t1 = 8;
                sp16 = s3;
                t2 = s5;
                sp24 = s3;
                t3 = s6;
                mpegSetupBlockDescriptors(a0, ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(a1)),
                                          a2, a3, t0, t1, t2, t3, sp0, sp8, sp16, sp24);

                // 0x4013BF7C..0x4013BFB8
                v0 = s2[1] >> 1;
                a0 = s1;
                v1 = s2[0];
                a2 = 1;
                a1 = *reinterpret_cast<int32_t*>(s1 + 456);
                sp0 = v1;
                a3 = 1;
                sp8 = v0;
                t0 = 0;
                sp16 = s3;
                t1 = 8;
                sp24 = 0;
                t2 = s5;
                t3 = s6;
                mpegSetupBlockDescriptors(a0, ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(a1)),
                                          a2, a3, t0, t1, t2, t3, sp0, sp8, sp16, sp24);

                // 0x4013BFBC..0x4013BFF0
                v0 = frame32[2];
                a0 = s1;
                v1 = frame32[3];
                a2 = 0;
                a1 = *reinterpret_cast<int32_t*>(s1 + 456);
                a3 = 1;
                sp0 = v0;
                t0 = 0;
                sp8 = v1;
                t1 = 8;
                sp24 = s3;
                t2 = s5;
                sp16 = s3;
                return Tail::setup;
            }
            _sceMpegError1(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(s1)),
                           static_cast<std::int32_t>(cell::manager::mpegErrMotionTypeA), s4);
            s0 = 1;
            return Tail::done;
        }
        a3 = *reinterpret_cast<int32_t*>(s1 + 472);
        a1 = *reinterpret_cast<int32_t*>(s1 + 488);
        s7 = (static_cast<std::uint32_t>(v0) < 1u) ? 1 : 0;  // sltiu s7,v0,1
        v1 = *reinterpret_cast<int32_t*>(s1 + 476);
        a2 = 2;
        t0 = *reinterpret_cast<int32_t*>(s1 + 492);
        s3 = 0;
        v0 = *reinterpret_cast<int32_t*>(s1 + 352);
        frame48[0] = a3;
        frame48[1] = a1;
        frame48[2] = v1;
        frame48[3] = t0;

        if (v0 == a2) {
            v0 = *reinterpret_cast<int32_t*>(s1 + 304);
            if (v0 != 0) {
                v0 = s7 ^ s8[0];
                s3 = (v0 != 0) ? 1 : 0;  // sltu s3,zero,v0
            }
        }
        v0 = 1;

        // 0x4013C05C
        bool toC0ac = false;
        if (s4 != v0) {
            v0 = 2;
            toC0ac = (t4 != 0);
        }
        if (!toC0ac) {
            v0 = s8[0];
            v1 = s3 << 3;
            a2 = s2[0];
            a0 = s1;
            a1 = s2[1];
            v0 = v0 << 2;
            sp0 = a2;
            v0 = v0 + v1;
            sp8 = a1;
            a1 = frame48[static_cast<std::uint32_t>(v0) >> 2];  // `addu v1,sp,v0` + `lw a1,48(v1)`
            a2 = 0;
            sp16 = 0;
            a3 = 0;
            sp24 = 0;
            return Tail::args16;
        }

        // L_c0ac
        if (s4 == v0) {
            // 0x4013C0B4..0x4013C104
            v0 = s8[0];
            a1 = s3 << 3;
            t0 = s2[1];
            s0 = reinterpret_cast<std::uintptr_t>(&frame48[0]);
            v1 = s2[0];
            v0 = v0 << 2;
            v0 = v0 + a1;
            sp8 = t0;
            sp0 = v1;
            a0 = s1;
            a2 = 0;
            a1 = *reinterpret_cast<const int32_t*>(s0 + static_cast<std::uintptr_t>(static_cast<std::uint32_t>(v0)));
            a3 = 0;
            sp16 = 0;
            t0 = 0;
            sp24 = 0;
            t1 = 8;
            t2 = s5;
            t3 = s6;
            mpegSetupBlockDescriptors(a0, ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(a1)), a2,
                                      a3, t0, t1, t2, t3, sp0, sp8, sp16, sp24);

            // 0x4013C108..0x4013C130
            v0 = *reinterpret_cast<int32_t*>(s1 + 352);
            s3 = 0;
            if (v0 == s4) {
                v0 = *reinterpret_cast<int32_t*>(s1 + 304);
                v1 = s8[2];
                if (v0 != 0) {
                    s3 = 1;
                    v0 = s7 ^ v1;
                    if (v0 == 0)
                        s3 = 0;  // movz s3,zero,v0
                }
            } else {
                v1 = s8[2];
            }

            // 0x4013C134
            v0 = v1 << 2;
            a2 = s2[4];
            v1 = s3 << 3;
            a0 = s1;
            v0 = v0 + v1;
            a3 = 0;
            v1 = s2[5];
            a1 = *reinterpret_cast<const int32_t*>(s0 + static_cast<std::uintptr_t>(static_cast<std::uint32_t>(v0)));
            t0 = 8;
            sp0 = a2;
            t1 = 8;
            a2 = 0;
            sp8 = v1;
            sp16 = 0;
            t2 = s5;
            sp24 = 0;
            return Tail::setup;
        }
        v0 = 3;
        if (s4 != v0) {
            // L_c248
            _sceMpegError1(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(s1)),
                           static_cast<std::int32_t>(cell::manager::mpegErrMotionTypeB), s4);
            s0 = 1;
            return Tail::done;
        }

        // 0x4013C184..0x4013C1A4
        v0 = *reinterpret_cast<int32_t*>(s1 + 304);
        s3 = 1;
        a3 = s2[0];
        t0 = s2[1];
        if (v0 == 0)
            s3 = 0;  // movz s3,zero,v0
        a0 = s1;
        mpegPictureStartDecode(a0, frame32, t3In, a3, t0);

        // 0x4013C1A8..0x4013C1EC
        s0 = reinterpret_cast<std::uintptr_t>(&frame48[0]);
        v0 = s7 << 2;
        t0 = s2[1];
        v1 = s2[0];
        a0 = s1;
        a1 = *reinterpret_cast<const int32_t*>(s0 + static_cast<std::uintptr_t>(static_cast<std::uint32_t>(v0)));
        a2 = 0;
        sp8 = t0;
        a3 = 0;
        sp0 = v1;
        t0 = 0;
        sp16 = 0;
        t1 = 16;
        sp24 = 0;
        t2 = s5;
        t3 = s6;
        mpegSetupBlockDescriptors(a0, ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(a1)), a2, a3,
                                  t0, t1, t2, t3, sp0, sp8, sp16, sp24);

        // 0x4013C1F0..0x4013C228
        v1 = s3 << 3;
        sp0 = frame32[0];
        v0 = v1 + 4;
        sp8 = frame32[1];
        if (s7 != 0)
            v0 = v1;  // movn v0,v1,s7
        s0 = s0 + static_cast<std::uintptr_t>(static_cast<std::uint32_t>(v0));
        a1 = *reinterpret_cast<const int32_t*>(s0);
        v1 = 1;
        a0 = s1;
        sp24 = v1;
        a2 = 0;
        sp16 = 0;
        a3 = 0;
        return Tail::args16;
    }();

    if (tail == Tail::args16) {
        t0 = 0;
        t1 = 16;
        t2 = s5;
    }
    if (tail != Tail::done) {
        t3 = s6;
        mpegSetupBlockDescriptors(a0, ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(a1)), a2, a3,
                                  t0, t1, t2, t3, sp0, sp8, sp16, sp24);
        s0 = 1;
    }

    // L_c25c
    v0 = sp64 & 0x0004;
    if (v0 == 0)
        return;

    v1 = *reinterpret_cast<int32_t*>(s1 + 388);
    v0 = 1;
    if (v1 == 3) {
        v0 = 2;
        s3 = 1;
        if (s4 == v0) {
            // 0x4013C284..0x4013C2B8
            v0 = s2[3];
            a0 = s1;
            v1 = s2[2];
            t2 = s5;
            sp8 = v0;
            t3 = s6;
            sp0 = v1;
            a2 = 0;
            sp24 = static_cast<int32_t>(s0);
            a3 = 0;
            sp16 = 0;
            t0 = 0;
            t1 = 16;
        } else {
            v0 = s2[3] >> 1;
            a0 = s1;
            v1 = s2[2];
            a3 = 0;
            a1 = *reinterpret_cast<int32_t*>(s1 + 460);
            a2 = s8[1];
            t0 = 0;
            sp0 = v1;
            t1 = 8;
            sp8 = v0;
            t2 = s5;
            sp16 = s3;
            t3 = s6;
            sp24 = static_cast<int32_t>(s0);
            mpegSetupBlockDescriptors(a0, ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(a1)), a2,
                                      a3, t0, t1, t2, t3, sp0, sp8, sp16, sp24);

            // 0x4013C2FC..0x4013C330
            v0 = s2[7] >> 1;
            a0 = s1;
            v1 = s2[6];
            t2 = s5;
            sp16 = s3;
            sp0 = v1;
            t3 = s6;
            sp8 = v0;
            a3 = 1;
            sp24 = static_cast<int32_t>(s0);
            t0 = 0;
            t1 = 8;
            a2 = s8[3];
        }
        a1 = *reinterpret_cast<int32_t*>(a0 + 460);
        mpegSetupBlockDescriptors(a0, ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(a1)), a2, a3,
                                  t0, t1, t2, t3, sp0, sp8, sp16, sp24);
        return;
    }
    // 0x4013C344 compares against v0 == 1 (0x4013C274's delay slot); its own delay slot then
    // loads the 2 that 0x4013C39C compares against.
    v0 = 2;
    if (s4 == 1) {
        a1 = (s8[1] == 0) ? *reinterpret_cast<int32_t*>(s1 + 476) : *reinterpret_cast<int32_t*>(s1 + 492);
        v0 = s2[3];
        a0 = s1;
        v1 = s2[2];
        t2 = s5;
        sp8 = v0;
        t3 = s6;
        sp0 = v1;
        a2 = 0;
        sp24 = static_cast<int32_t>(s0);
        a3 = 0;
        sp16 = 0;
        t0 = 0;
        t1 = 16;
        mpegSetupBlockDescriptors(a0, ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(a1)), a2, a3,
                                  t0, t1, t2, t3, sp0, sp8, sp16, sp24);
        return;
    }
    if (s4 == v0) {
        a1 = (s8[1] == 0) ? *reinterpret_cast<int32_t*>(s1 + 476) : *reinterpret_cast<int32_t*>(s1 + 492);
        v0 = s2[2];
        a0 = s1;
        v1 = s2[3];
        a2 = 0;
        sp0 = v0;
        a3 = 0;
        sp8 = v1;
        t0 = 0;
        sp16 = 0;
        t1 = 8;
        sp24 = static_cast<int32_t>(s0);
        t2 = s5;
        t3 = s6;
        mpegSetupBlockDescriptors(a0, ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(a1)), a2, a3,
                                  t0, t1, t2, t3, sp0, sp8, sp16, sp24);

        a1 = (s8[3] == 0) ? *reinterpret_cast<int32_t*>(s1 + 476) : *reinterpret_cast<int32_t*>(s1 + 492);
        v0 = s2[7];
        a0 = s1;
        v1 = s2[6];
        t2 = s5;
        sp8 = v0;
        t3 = s6;
        sp0 = v1;
        a2 = 0;
        sp24 = static_cast<int32_t>(s0);
        a3 = 0;
        sp16 = 0;
        t0 = 8;
        t1 = 8;
        mpegSetupBlockDescriptors(a0, ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(a1)), a2, a3,
                                  t0, t1, t2, t3, sp0, sp8, sp16, sp24);
        return;
    }
    _sceMpegError1(static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(s1)),
                   static_cast<std::int32_t>(cell::manager::mpegErrMotionTypeC), s4);
}

}  // namespace manager
