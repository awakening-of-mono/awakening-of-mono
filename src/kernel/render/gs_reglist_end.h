#pragma once

#include "../kernel_decls.h"

namespace kernel {

// Exact port of gsRegEnd (PREVIEW KERNEL 0x400160B0) — display list GIF packet end
// UPGRADED: mods -- gsRegEnd is hookable
inline void gsRegEnd() {
    AOM_MOD_HOOK(gsRegEnd);
    // Declare all MIPS registers once at function scope
    uint32_t v0, v1, a0, a1, gifEopBit, a3, gifRegAD, vifDirectCmd, vifFlusheCmd;
    uint64_t v0_64, v1_64, a0_64, a1_64, t0_64, t1_64, t3_64, a3_64;
    uint8_t* sp = nullptr;  // Stack pointer placeholder
    std::uint32_t* t6_ptr;
    std::uint32_t* s0_ptr;
    GsReglist* rec;

    t6_ptr = &gsRegListState();

    // 400160bc-400160c0: sd s0,0(sp) / sd ra,8(sp)
    // (Register saves - not modeled)

    rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

    v0 = rec->dropWrites;

    s0_ptr = &gsRegListState();
    if (v0 == 0) {
        v1 = rec->gifTagAddr;

        v0 = rec->packetPtr;

        v0 = v0 - v1;

        v0 = v0 >> 4;

        rec->directQwc = v0;

        rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

        v0 = rec->directQwc;

        v0 = v0 + static_cast<uint32_t>(-1);

        rec->nloop = v0;

        rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

        v0 = rec->nloop;

        // 40016100: blezl v0,0x40016218 (branch likely)
        if (static_cast<int32_t>(v0) <= 0) {
            v0 = rec->listStart;
            rec->packetPtr = v0;
            s0_ptr = &gsRegListState();
        } else {
            // Delay slot nullified when not taken

            v0 = rec->gifTagAddr;

            v1_64 = 0xFFFFFFFFF3FF0000ull;

            v1_64 |= 0xFFFF;  // 0xFFFFFFFFF3FFFFFF

            v1_64 = v1_64 << 16;  // 0xFFFFF3FFFFFF0000

            v1_64 |= 0xFFFF;  // 0xFFFFF3FFFFFFFFFF

            v1_64 = v1_64 << 16;  // 0xF3FFFFFFFFFF0000

            v1_64 |= 0xFFFF;  // 0xF3FFFFFFFFFFFFFF

            // 40016124: por a0,zero,zero
            a0_64 = 0;

            a1 = static_cast<uint32_t>(-16385);  // 0xFFFFBFFF

            a1_64 = static_cast<uint64_t>(a1) << 16;

            a1_64 |= 0xFFFF;

            a1_64 = a1_64 << 16;

            a1_64 |= 0xFFFF;

            *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(static_cast<uintptr_t>(v0) + 0)) = a0_64;
            *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(static_cast<uintptr_t>(v0) + 8)) = a0_64;

            gifEopBit = 0x8000;

            t0_64 = 0xFFFFFFFFFFFFFFFFull;

            t0_64 = t0_64 >> 4;  // 0x0FFFFFFFFFFFFFFF — clears NREG, bits 60..63

            a3 = 0x8000;

            a3_64 = static_cast<uint64_t>(a3) << (32 + 13);

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            // 40016158: addiu t1,zero,-16       word 2409fff0
            // Sign-extended in the GPR; consumed by the 64-bit `and` at 400161c8 (word 00491024,
            // SPECIAL func 0x24 = AND — not `andi`, which would zero-extend a 16-bit immediate).
            t1_64 = 0xFFFFFFFFFFFFFFF0ull;  // clears REGS[0], bits 0..3

            gifRegAD = 14;

            t3_64 = 0xFFFFFFFFFFFF8000ull;  // clears NLOOP, bits 0..14

            a0 = rec->gifTagAddr;

            vifDirectCmd = 0x5000;

            vifFlusheCmd = 0x1000;

            // Series of 64-bit read-modify-write operations on GIF tag fields

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0);

            v0_64 = v0_64 & v1_64;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            a0 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0);

            v0_64 = v0_64 & a1_64;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            a0 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0);

            v0_64 = v0_64 | gifEopBit;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            a0 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0);

            v0_64 = v0_64 & t0_64;

            v0_64 = v0_64 | a3_64;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            a1 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a1) + 8);

            v0_64 = v0_64 & t1_64;

            v0_64 = v0_64 | gifRegAD;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a1) + 8) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            a1 = rec->gifTagAddr;

            v1 = rec->nloop;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a1) + 0);

            v1 = v1 & 0x7FFF;

            v0_64 = v0_64 & t3_64;

            v0_64 = v0_64 | v1;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a1) + 0) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            v0 = rec->directQwc;

            a0 = rec->gifTagAddr;

            v0 = v0 | (vifDirectCmd << 16);

            *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(a0) - 4) = v0;

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            v0 = rec->gifTagAddr;

            *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(static_cast<uintptr_t>(v0) - 8)) =
                (vifFlusheCmd << 16);
        }
    }
    rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

    v0 = rec->dropWrites;

    if (v0 != 0) {
        rec->packetPtr = 0;
        return;
    }
    // Delay slot nullified when not taken

    v1 = rec->dmaTagAddr;

    v0 = rec->packetPtr;

    v0 = v0 - v1;

    v0 = v0 >> 4;

    v0 = v0 + static_cast<uint32_t>(-1);

    rec->dmaQwc = v0;

    rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

    v1 = rec->dmaQwc;

    v0 = (static_cast<int32_t>(v1) < 2) ? 1 : 0;

    if (v0 != 0) {
        rec->packetPtr = 0;
        return;
    }
    // Delay slot nullified when not taken

    a0 = rec->dmaTagAddr;

    v0 = 0x6000;

    v0 = v1 | (v0 << 16);

    *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0) = v0;

    rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

    a0 = rec->packetPtr;
    iosSetPacketPtrPath1(static_cast<int32_t>(a0));

    rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

    a0 = rec->dmaTagAddr;
    iosDlChainTailCurrent(static_cast<int32_t>(a0));

    rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

    rec->packetPtr = 0;
}

// Exact port of gsRegEndWithPtr (PREVIEW KERNEL 0x400162A0)
// UPGRADED: mods -- gsRegEndWithPtr is hookable
// Coverage: 127 of 127 instructions.
inline uint32_t gsRegEndWithPtr() {
    AOM_MOD_HOOK(gsRegEndWithPtr);
    // Declare all MIPS registers once at function scope
    uint32_t v0, v1, a0, a1, gifEopBit, a3, gifRegAD, vifDirectCmd, vifFlusheCmd;
    uint64_t v0_64, v1_64, a0_64, a1_64, t0_64, t1_64, t3_64, a3_64;
    uint8_t* sp = nullptr;  // Stack pointer placeholder
    std::uint32_t* t6_ptr;
    std::uint32_t* s0_ptr;
    GsReglist* rec;

    t6_ptr = &gsRegListState();

    // 400162ac-400162b0: sd s0,0(sp) / sd ra,8(sp)
    // (Register saves - not modeled)

    rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

    v0 = rec->dropWrites;

    s0_ptr = &gsRegListState();
    if (v0 == 0) {
        v1 = rec->gifTagAddr;

        v0 = rec->packetPtr;

        v0 = v0 - v1;

        v0 = v0 >> 4;

        rec->directQwc = v0;

        rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

        v0 = rec->directQwc;

        v0 = v0 + static_cast<uint32_t>(-1);

        rec->nloop = v0;

        rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

        v0 = rec->nloop;

        // 400162f0: blezl v0,0x40016408 (branch likely)
        if (static_cast<int32_t>(v0) <= 0) {
            v0 = rec->listStart;
            rec->packetPtr = v0;
            s0_ptr = &gsRegListState();
        } else {
            // Delay slot nullified when not taken

            v0 = rec->gifTagAddr;

            v1_64 = 0xFFFFFFFFF3FF0000ull;

            v1_64 |= 0xFFFF;  // 0xFFFFFFFFF3FFFFFF

            v1_64 = v1_64 << 16;  // 0xFFFFF3FFFFFF0000

            v1_64 |= 0xFFFF;  // 0xFFFFF3FFFFFFFFFF

            v1_64 = v1_64 << 16;  // 0xF3FFFFFFFFFF0000

            v1_64 |= 0xFFFF;  // 0xF3FFFFFFFFFFFFFF

            // 40016314: por a0,zero,zero
            a0_64 = 0;

            a1 = static_cast<uint32_t>(-16385);  // 0xFFFFBFFF

            a1_64 = static_cast<uint64_t>(a1) << 16;

            a1_64 |= 0xFFFF;

            a1_64 = a1_64 << 16;

            a1_64 |= 0xFFFF;

            *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(static_cast<uintptr_t>(v0) + 0)) = a0_64;
            *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(static_cast<uintptr_t>(v0) + 8)) = a0_64;

            gifEopBit = 0x8000;

            t0_64 = 0xFFFFFFFFFFFFFFFFull;

            t0_64 = t0_64 >> 4;  // 0x0FFFFFFFFFFFFFFF — clears NREG, bits 60..63

            a3 = 0x8000;

            a3_64 = static_cast<uint64_t>(a3) << (32 + 13);

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            // 40016348: addiu t1,zero,-16       word 2409fff0
            // Sign-extended in the GPR; consumed by the 64-bit `and` at 400163b8 (word 00491024,
            // SPECIAL func 0x24 = AND — not `andi`, which would zero-extend a 16-bit immediate).
            t1_64 = 0xFFFFFFFFFFFFFFF0ull;  // clears REGS[0], bits 0..3

            gifRegAD = 14;

            t3_64 = 0xFFFFFFFFFFFF8000ull;  // clears NLOOP, bits 0..14

            a0 = rec->gifTagAddr;

            vifDirectCmd = 0x5000;

            vifFlusheCmd = 0x1000;

            // Series of 64-bit read-modify-write operations on GIF tag fields

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0);

            v0_64 = v0_64 & v1_64;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            a0 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0);

            v0_64 = v0_64 & a1_64;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            a0 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0);

            v0_64 = v0_64 | gifEopBit;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            a0 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0);

            v0_64 = v0_64 & t0_64;

            v0_64 = v0_64 | a3_64;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            a1 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a1) + 8);

            v0_64 = v0_64 & t1_64;

            v0_64 = v0_64 | gifRegAD;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a1) + 8) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            a1 = rec->gifTagAddr;

            v1 = rec->nloop;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a1) + 0);

            v1 = v1 & 0x7FFF;

            v0_64 = v0_64 & t3_64;

            v0_64 = v0_64 | v1;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a1) + 0) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            v0 = rec->directQwc;

            a0 = rec->gifTagAddr;

            v0 = v0 | (vifDirectCmd << 16);

            *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(a0) - 4) = v0;

            rec = ps2mem::ps2ptr<GsReglist>(*t6_ptr);

            v0 = rec->gifTagAddr;

            *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(static_cast<uintptr_t>(v0) - 8)) =
                (vifFlusheCmd << 16);
        }
    }
    rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

    v0 = rec->dropWrites;

    if (v0 != 0) {
        rec->packetPtr = 0;
    } else {
        // Delay slot nullified when not taken

        v1 = rec->dmaTagAddr;

        v0 = rec->packetPtr;

        v0 = v0 - v1;

        v0 = v0 >> 4;

        v0 = v0 + static_cast<uint32_t>(-1);

        rec->dmaQwc = v0;

        rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

        v1 = rec->dmaQwc;

        v0 = (static_cast<int32_t>(v1) < 2) ? 1 : 0;

        if (v0 != 0) {
            rec->packetPtr = 0;
        } else {
            // Delay slot nullified when not taken

            a0 = rec->dmaTagAddr;

            v0 = 0x6000;

            v0 = v1 | (v0 << 16);

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0) = v0;

            rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

            a0 = rec->packetPtr;
            iosSetPacketPtrPath1(static_cast<int32_t>(a0));

            rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

            a0 = rec->dmaTagAddr;
            iosDlChainTailCurrent(static_cast<int32_t>(a0));

            rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

            rec->packetPtr = 0;

            rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

            v0 = rec->dmaTagAddr;
            return v0;
        }
    }
    v0 = 0;

    return v0;
}

// Exact port of gsReglistEnd (PREVIEW KERNEL 0x40016588)
// UPGRADED: mods -- gsReglistEnd is hookable
// Coverage: 153 of 153 instructions.
inline void gsReglistEnd(int32_t prim) {
    AOM_MOD_HOOK(gsReglistEnd, prim);
    // One declaration per MIPS register, at function scope.
    // `_64` names hold the 64-bit view of a register the binary uses 64 bits wide at that point.
    uint32_t v0 = 0, v1 = 0, a0 = 0, a1 = 0;
    uint64_t v0_64 = 0, v1_64 = 0, a0_64 = 0, a1_64 = 0, a2_64 = 0, a3_64 = 0;
    uint64_t t0_64 = 0, t1_64 = 0, t2_64 = 0, t3_64 = 0, t4_64 = 0;
    uint64_t t5_64 = 0, t6_64 = 0, t7_64 = 0, s0mask = 0, s1_64 = 0;
    std::uint32_t* t8_ptr = nullptr;
    std::uint32_t* s0_ptr = nullptr;
    GsReglist* rec = nullptr;

    t8_ptr = &gsRegListState();

    // 40016594-4001659c: sd s0,0(sp) / sd s1,8(sp) / sd ra,16(sp)   (saves - not modeled)

    rec = ps2mem::ps2ptr<GsReglist>(*t8_ptr);

    v0 = rec->dropWrites;

    a2_64 = static_cast<uint64_t>(static_cast<int64_t>(prim));
    bool dropWrites = true;
    if (v0 == 0) {
        v1 = rec->gifTagAddr;

        a0 = 3u;

        v0 = rec->packetPtr;

        v0 = v0 - v1;

        v0 = v0 >> 4;

        rec->directQwc = v0;

        rec = ps2mem::ps2ptr<GsReglist>(*t8_ptr);

        v0 = rec->directQwc;

        v0 = v0 + static_cast<uint32_t>(-1);

        v0 = static_cast<uint32_t>(static_cast<int32_t>(v0) / static_cast<int32_t>(a0));

        rec->nloop = v0;

        rec = ps2mem::ps2ptr<GsReglist>(*t8_ptr);

        v0 = rec->nloop;

        // 400165f0: blezl v0,0x40016758      (branch likely)
        if (static_cast<int32_t>(v0) <= 0) {
            v0 = rec->listStart;
            rec->packetPtr = v0;
        } else {
            // delay slot nullified when not taken

            v0 = rec->gifTagAddr;

            // 400165fc: por v1,zero,zero         MMI 128-bit: v1[127:0] = 0
            v1_64 = 0;

            // 40016600-40016614: lui a0,0xf3ff / ori 0xffff / dsll 16 / ori 0xffff / dsll 16 / ori 0xffff
            a0_64 = 0xF3FFFFFFFFFFFFFFull;  // clears GIFtag FLG (bits 58..59)

            a1_64 = 0x0000400000000000ull;  // GIFtag PRE (bit 46)

            *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(static_cast<uintptr_t>(v0) + 0)) = v1_64;
            *::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(static_cast<uintptr_t>(v0) + 8)) = v1_64;

            a3_64 = 0x8000ull;  // GIFtag EOP (bit 15)

            t1_64 = 0x0FFFFFFFFFFFFFFFull;  // clears GIFtag NREG (bits 60..63)

            t0_64 = 0x3000000000000000ull;  // NREG = 3

            rec = ps2mem::ps2ptr<GsReglist>(*t8_ptr);

            t2_64 = 0xFFFFFFFFFFFFFFF0ull;

            t3_64 = 2ull;

            t4_64 = 0xFFFFFFFFFFFFFF0Full;

            v1 = rec->gifTagAddr;

            t5_64 = 16ull;

            t7_64 = 0xFFFFFFFFFFFFF0FFull;

            t6_64 = 1024ull;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(v1) + 0);

            s0mask = 0xFFFFFFFFFFFF8000ull;

            a2_64 = a2_64 & 0x7FFull;

            // 40016664-40016678: lui s1,0xfc00 / ori 0x7fff / dsll 16 / ori 0xffff / dsll 16 / ori 0xffff
            s1_64 = 0xFC007FFFFFFFFFFFull;  // clears GIFtag PRIM (bits 47..57)

            v0_64 = v0_64 & a0_64;

            a2_64 = a2_64 << 47;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(v1) + 0) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t8_ptr);

            a0 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0);

            v0_64 = v0_64 | a1_64;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t8_ptr);

            a0 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0);

            v0_64 = v0_64 | a3_64;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t8_ptr);

            a0 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0);

            v0_64 = v0_64 & t1_64;

            v0_64 = v0_64 | t0_64;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t8_ptr);

            a0 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 8);

            v0_64 = v0_64 & t2_64;

            v0_64 = v0_64 | t3_64;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 8) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t8_ptr);

            a0 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 8);

            v0_64 = v0_64 & t4_64;

            v0_64 = v0_64 | t5_64;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 8) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t8_ptr);

            a0 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 8);

            v0_64 = v0_64 & t7_64;

            v0_64 = v0_64 | t6_64;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 8) = v0_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t8_ptr);

            a0 = rec->nloop;

            a1 = rec->gifTagAddr;

            v0 = a0 << 1;

            v1_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a1) + 0);

            v0 = v0 + a0;

            v0 = v0 & 0x7FFFu;

            v1_64 = v1_64 & s0mask;

            v1_64 = v1_64 | static_cast<uint64_t>(v0);

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a1) + 0) = v1_64;

            rec = ps2mem::ps2ptr<GsReglist>(*t8_ptr);

            v1 = rec->gifTagAddr;

            v0_64 = *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(v1) + 0);

            v0_64 = v0_64 & s1_64;

            v0_64 = v0_64 | a2_64;

            *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(v1) + 0) = v0_64;
        }
        s0_ptr = &gsRegListState();

        rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

        v0 = rec->dropWrites;

        if (v0 == 0) {
            v1 = rec->dmaTagAddr;
            dropWrites = false;
        }
        // delay slot nullified when not taken -> falls into 40016770
    }
    if (dropWrites) {
        rec = ps2mem::ps2ptr<GsReglist>(gsRegListState());

        rec->packetPtr = 0;
        return;
    }

    // 40016780
    v0 = rec->packetPtr;

    v0 = v0 - v1;

    v0 = v0 >> 4;

    v0 = v0 + static_cast<uint32_t>(-1);

    rec->dmaQwc = v0;

    rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

    v1 = rec->dmaQwc;

    v0 = (static_cast<int32_t>(v1) < 2) ? 1u : 0u;

    if (v0 != 0) {
        rec->packetPtr = 0;
        return;
    }
    // delay slot nullified when not taken

    a0 = rec->dmaTagAddr;

    v0_64 = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(v1))) | 0x60000000ull;

    *reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(a0) + 0) = v0_64;

    rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

    a0 = rec->packetPtr;
    iosSetPacketPtrPath1(static_cast<int32_t>(a0));

    rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

    a0 = rec->dmaTagAddr;
    iosDlChainTailCurrent(static_cast<int32_t>(a0));

    rec = ps2mem::ps2ptr<GsReglist>(*s0_ptr);

    rec->packetPtr = 0;
}

}  // namespace kernel
