#pragma once

#include <cstdint>
#include <cstring>

#include "../memory/ps2_memory.h"

// EE Core (R5900) and MMI instructions, one definition each, per the EE Core Instruction Set
// manual.  A 64-bit GPR is a std::uint64_t; a 128-bit GPR is Reg128.  An address operand is the
// register value plus offset at host pointer width, read through ps2mem (page 0 is the shadow).
namespace ee {

union Reg128 {
    std::uint64_t ud[2];
    std::uint32_t uw[4];
    std::int32_t sw[4];
    std::uint16_t uh[8];
    std::int16_t sh[8];
    std::uint8_t ub[16];
};

namespace detail_ee {
// [0x20000000,0x30000000) is the uncached mirror of EE RAM; the host keeps nothing there, so it
// resolves to the cached address (a host arena address above 128 MB keeps its 0x30000000 bits).
inline std::uint8_t* mem(std::uint64_t addr) {
    if ((addr & ~std::uint64_t{0x0FFFFFFF}) == 0x20000000u) {
        const std::uint64_t p = addr & 0x0FFFFFFFu;
        if (::kernel::ps2mem::HOST_REBASE != 0)
            addr = ::kernel::ps2mem::fromMasked(static_cast<std::uint32_t>(p));
        else
            addr = p >= 0x08000000u ? (p | 0x30000000u) : p;
    }
    return ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uintptr_t>(addr));
}
inline std::uint64_t sext32(std::uint32_t w) {
    return static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(w)));
}
}  // namespace detail_ee

// ==========================================
// 32-bit ALU: the result word is sign-extended into the 64-bit register
// ==========================================

inline std::uint64_t addu(std::uint64_t rs, std::uint64_t rt) {
    return detail_ee::sext32(static_cast<std::uint32_t>(rs + rt));
}
inline std::uint64_t addiu(std::uint64_t rs, std::int16_t imm) {
    return detail_ee::sext32(
        static_cast<std::uint32_t>(rs + static_cast<std::uint64_t>(static_cast<std::int64_t>(imm))));
}
inline std::uint64_t subu(std::uint64_t rs, std::uint64_t rt) {
    return detail_ee::sext32(static_cast<std::uint32_t>(rs - rt));
}
inline std::uint64_t sll(std::uint64_t rt, unsigned sa) {
    return detail_ee::sext32(static_cast<std::uint32_t>(rt) << (sa & 31u));
}
inline std::uint64_t srl(std::uint64_t rt, unsigned sa) {
    return detail_ee::sext32(static_cast<std::uint32_t>(rt) >> (sa & 31u));
}
inline std::uint64_t sra(std::uint64_t rt, unsigned sa) {
    return detail_ee::sext32(
        static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::uint32_t>(rt)) >> (sa & 31u)));
}

// ==========================================
// Loads and stores
// ==========================================

inline std::uint64_t lbu(std::uint64_t addr) {
    return *detail_ee::mem(addr);
}
inline std::uint64_t lw(std::uint64_t addr) {
    std::uint32_t w;
    std::memcpy(&w, detail_ee::mem(addr), 4);
    return detail_ee::sext32(w);
}
inline std::uint64_t ld(std::uint64_t addr) {
    std::uint64_t d;
    std::memcpy(&d, detail_ee::mem(addr), 8);
    return d;
}
inline void sw(std::uint64_t addr, std::uint64_t rt) {
    const std::uint32_t w = static_cast<std::uint32_t>(rt);
    std::memcpy(detail_ee::mem(addr), &w, 4);
}
inline void sd(std::uint64_t addr, std::uint64_t rt) {
    std::memcpy(detail_ee::mem(addr), &rt, 8);
}

// Unaligned doubleword, little-endian: LDL/SDL move the bytes of the aligned doubleword at or
// below addr into/out of the HIGH end of rt, LDR/SDR those at or above addr into/out of the LOW end.
inline std::uint64_t ldl(std::uint64_t rt, std::uint64_t addr) {
    const unsigned sh = 8u * static_cast<unsigned>(addr & 7u);
    const std::uint64_t m = ld(addr & ~std::uint64_t{7});
    return (rt & (0x00FFFFFFFFFFFFFFull >> sh)) | (m << (56u - sh));
}
inline std::uint64_t ldr(std::uint64_t rt, std::uint64_t addr) {
    const unsigned sh = 8u * static_cast<unsigned>(addr & 7u);
    const std::uint64_t m = ld(addr & ~std::uint64_t{7});
    return (rt & (0xFFFFFFFFFFFFFF00ull << (56u - sh))) | (m >> sh);
}
inline void sdl(std::uint64_t addr, std::uint64_t rt) {
    const unsigned sh = 8u * static_cast<unsigned>(addr & 7u);
    const std::uint64_t al = addr & ~std::uint64_t{7};
    sd(al, (ld(al) & (0xFFFFFFFFFFFFFF00ull << sh)) | (rt >> (56u - sh)));
}
inline void sdr(std::uint64_t addr, std::uint64_t rt) {
    const unsigned sh = 8u * static_cast<unsigned>(addr & 7u);
    const std::uint64_t al = addr & ~std::uint64_t{7};
    sd(al, (ld(al) & (0x00FFFFFFFFFFFFFFull >> (56u - sh))) | (rt << sh));
}

// LQ/SQ ignore the low four address bits; LD/SD do not.
inline Reg128 lq(std::uint64_t addr) {
    Reg128 r;
    std::memcpy(r.ub, detail_ee::mem(addr & ~std::uint64_t{0xF}), 16);
    return r;
}
inline void sq(std::uint64_t addr, const Reg128& rt) {
    std::memcpy(detail_ee::mem(addr & ~std::uint64_t{0xF}), rt.ub, 16);
}

// ==========================================
// Funnel shift
// ==========================================

// MTSAB rs,imm: the SA register, held here in BITS (the byte count times 8).
inline unsigned mtsab(std::uint64_t rs, std::uint32_t imm) {
    return ((static_cast<unsigned>(rs) & 0xFu) ^ (imm & 0xFu)) << 3;
}
// QFSRV rd,rs,rt: the 256-bit rs:rt (rt low) shifted right by SA bits; rd is the low 128.
inline Reg128 qfsrv(const Reg128& rs, const Reg128& rt, unsigned sa) {
    Reg128 d;
    if (sa == 0) {
        d = rt;
    } else if (sa < 64) {
        d.ud[0] = (rt.ud[0] >> sa) | (rt.ud[1] << (64 - sa));
        d.ud[1] = (rt.ud[1] >> sa) | (rs.ud[0] << (64 - sa));
    } else if (sa == 64) {
        d.ud[0] = rt.ud[1];
        d.ud[1] = rs.ud[0];
    } else {
        d.ud[0] = (rt.ud[1] >> (sa - 64)) | (rs.ud[0] << (128 - sa));
        d.ud[1] = (rs.ud[0] >> (sa - 64)) | (rs.ud[1] << (128 - sa));
    }
    return d;
}

// ==========================================
// MMI: interleave, copy, pack
// ==========================================

inline Reg128 pextlb(const Reg128& rs, const Reg128& rt) {
    Reg128 d;
    for (int i = 0; i < 8; ++i) {
        d.ub[2 * i] = rt.ub[i];
        d.ub[2 * i + 1] = rs.ub[i];
    }
    return d;
}
inline Reg128 pextub(const Reg128& rs, const Reg128& rt) {
    Reg128 d;
    for (int i = 0; i < 8; ++i) {
        d.ub[2 * i] = rt.ub[i + 8];
        d.ub[2 * i + 1] = rs.ub[i + 8];
    }
    return d;
}
inline Reg128 pextlw(const Reg128& rs, const Reg128& rt) {
    Reg128 d;
    d.uw[0] = rt.uw[0];
    d.uw[1] = rs.uw[0];
    d.uw[2] = rt.uw[1];
    d.uw[3] = rs.uw[1];
    return d;
}
inline Reg128 pextuw(const Reg128& rs, const Reg128& rt) {
    Reg128 d;
    d.uw[0] = rt.uw[2];
    d.uw[1] = rs.uw[2];
    d.uw[2] = rt.uw[3];
    d.uw[3] = rs.uw[3];
    return d;
}
inline Reg128 pcpyld(const Reg128& rs, const Reg128& rt) {
    Reg128 d;
    d.ud[0] = rt.ud[0];
    d.ud[1] = rs.ud[0];
    return d;
}
inline Reg128 pcpyud(const Reg128& rs, const Reg128& rt) {
    Reg128 d;
    d.ud[0] = rs.ud[1];
    d.ud[1] = rt.ud[1];
    return d;
}
inline Reg128 ppacb(const Reg128& rs, const Reg128& rt) {
    Reg128 d;
    for (int i = 0; i < 8; ++i) {
        d.ub[i] = rt.ub[2 * i];
        d.ub[i + 8] = rs.ub[2 * i];
    }
    return d;
}

// ==========================================
// MMI: halfword arithmetic, shifts, compares (no saturation unless the name says so)
// ==========================================

inline Reg128 paddh(const Reg128& rs, const Reg128& rt) {
    Reg128 d;
    for (int i = 0; i < 8; ++i)
        d.uh[i] = static_cast<std::uint16_t>(rs.uh[i] + rt.uh[i]);
    return d;
}
inline Reg128 psllh(const Reg128& rt, unsigned sa) {
    Reg128 d;
    for (int i = 0; i < 8; ++i)
        d.uh[i] = static_cast<std::uint16_t>(rt.uh[i] << (sa & 15u));
    return d;
}
inline Reg128 psrlh(const Reg128& rt, unsigned sa) {
    Reg128 d;
    for (int i = 0; i < 8; ++i)
        d.uh[i] = static_cast<std::uint16_t>(rt.uh[i] >> (sa & 15u));
    return d;
}
inline Reg128 psrah(const Reg128& rt, unsigned sa) {
    Reg128 d;
    for (int i = 0; i < 8; ++i)
        d.uh[i] = static_cast<std::uint16_t>(rt.sh[i] >> (sa & 15u));
    return d;
}
inline Reg128 pcgth(const Reg128& rs, const Reg128& rt) {
    Reg128 d;
    for (int i = 0; i < 8; ++i)
        d.uh[i] = (rs.sh[i] > rt.sh[i]) ? 0xFFFFu : 0u;
    return d;
}
inline Reg128 pmaxh(const Reg128& rs, const Reg128& rt) {
    Reg128 d;
    for (int i = 0; i < 8; ++i)
        d.sh[i] = (rs.sh[i] > rt.sh[i]) ? rs.sh[i] : rt.sh[i];
    return d;
}
inline Reg128 pminh(const Reg128& rs, const Reg128& rt) {
    Reg128 d;
    for (int i = 0; i < 8; ++i)
        d.sh[i] = (rs.sh[i] < rt.sh[i]) ? rs.sh[i] : rt.sh[i];
    return d;
}

// ==========================================
// MMI: logical
// ==========================================

inline Reg128 pnor(const Reg128& rs, const Reg128& rt) {
    Reg128 d;
    d.ud[0] = ~(rs.ud[0] | rt.ud[0]);
    d.ud[1] = ~(rs.ud[1] | rt.ud[1]);
    return d;
}

}  // namespace ee
