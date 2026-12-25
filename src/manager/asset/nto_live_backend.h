#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/math/vu0_intrinsics.h"
#include "../tex/nto_header_struct.h"

extern "C" float texLodScale;  // 0x4031F720, texInit / texReset

namespace manager {
namespace ntolive {

inline uint32_t rd32(uint32_t a) {
    uint32_t v = 0;
    std::memcpy(&v, ::kernel::ps2mem::ps2ptr<uint8_t>(a), 4);
    return v;
}

// The animation record of the NTO2 header at PS2 address `nto`, or 0.
inline uint32_t record(uint32_t nto) {
    if (nto < 0x100000u || !::kernel::ps2mem::isMapped(nto, 0x20))
        return 0;
    if (std::memcmp(::kernel::ps2mem::ps2ptr<uint8_t>(nto), "NTO2", 4) != 0)
        return 0;
    const uint32_t rec = rd32(nto + 0x0C);
    return (rec >= 0x100000u && ::kernel::ps2mem::isMapped(rec, 0x10)) ? rec : 0;
}

// The CLUT the upload chain transfers (0x40077680: the descriptor's +4 = rec+0x0C), `bytes` long;
// nullptr when the header has no record or the pointer is not mapped.
inline const uint8_t* clut(uint32_t nto, size_t bytes) {
    const uint32_t rec = record(nto);
    if (!rec || bytes == 0)
        return nullptr;
    const uint32_t c = rd32(rec + 0x0C);
    if (c < 0x100000u || !::kernel::ps2mem::isMapped(c, static_cast<uint32_t>(bytes)))
        return nullptr;
    return ::kernel::ps2mem::ps2ptr<uint8_t>(c);
}

// The two halfwords of the VIF row the register packet's STROW loads for this texture
// (0x40077B0C..0x40077B2C: H16(rec), H16(rec+4)), as ST units: 4096 = one repeat.
inline void row(uint32_t nto, float& s, float& t) {
    s = t = 0.0f;
    const uint32_t rec = record(nto);
    if (!rec)
        return;
    uint16_t u = 0, v = 0;
    const ::manager::TexClutRecord* const cr = ::kernel::ps2mem::ps2ptr<const ::manager::TexClutRecord>(rec);
    std::memcpy(&u, &cr->strowX, 2);
    std::memcpy(&v, &cr->strowY, 2);
    s = static_cast<float>(u) / 4096.0f;
    t = static_cast<float>(v) / 4096.0f;
}

// The NTO2 header and its size of a texture object (texObj+0x20, and its XFF's +0x14 through
// texObj+0x1C), as the request reads it.
struct Tex {
    uint32_t nto = 0, size = 0;
};
inline Tex texObject(uint32_t texObj) {
    Tex t;
    if (texObj < 0x100000u || !::kernel::ps2mem::isMapped(texObj + 0x1Cu, 8))
        return t;
    const uint32_t nto = rd32(texObj + 0x20u), xff = rd32(texObj + 0x1Cu);
    if (nto < 0x100000u || xff < 0x100000u || !::kernel::ps2mem::isMapped(xff + 0x14u, 4))
        return t;
    t.nto = nto;
    t.size = rd32(xff + 0x14u);
    return t;
}

// The texture object modelSetSurface (0x4006D20C..0x4006D264) requests for surface record `surf`
// of the NMO at `nmo`: *(*(nmo+0x40) + *(surf+field) * 32 + 0x10), field 0x2C (context 1) or
// 0x3C (context 2).
inline Tex surfaceTexture(uint32_t nmo, uint32_t surf, uint32_t field) {
    if (nmo < 0x100000u || surf < 0x100000u || !::kernel::ps2mem::isMapped(nmo + 0x40u, 8) ||
        !::kernel::ps2mem::isMapped(surf + field, 4))
        return Tex{};
    const uint32_t base = rd32(nmo + 0x40u), count = rd32(nmo + 0x44u), idx = rd32(surf + field);
    if (idx >= count || !::kernel::ps2mem::isMapped(base + idx * 32u + 0x10u, 4))
        return Tex{};
    return texObject(rd32(base + idx * 32u + 0x10u));
}

// `tex1` with the K texTransResolve writes for the NTO2 header `nto` (0x4022B2C8..B2FC):
// cvt.w.s(+0x90), times texLodScale when the header's record has +0x20 == 1. Unchanged when the
// header has no record.
inline uint64_t tex1K(uint64_t tex1, uint32_t nto) {
    const uint32_t rec = record(nto);
    if (!rec || !::kernel::ps2mem::isMapped(rec + 0x20u, 4) || !::kernel::ps2mem::isMapped(nto + 0x90u, 4))
        return tex1;
    const float lodK = static_cast<float>(static_cast<int32_t>(rd32(nto + 0x90u)));
    const int32_t k = static_cast<int32_t>(rd32(rec + 0x20u)) == 1
                          ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fmul(lodK, ::texLodScale))
                          : ::vu0::ps2_cvt_w_s(lodK);
    return (tex1 & ~(0xFFFull << 32)) | (static_cast<uint64_t>(static_cast<uint32_t>(k)) & 0xFFF) << 32;
}

// Bytes of the CLUT an NTO2 of this PSM indexes (PSMT4 16 entries, PSMT8 256), 0 otherwise.
inline size_t clutBytes(uint32_t psm) {
    return psm == 0x14 ? 64u : (psm == 0x13 ? 1024u : 0u);
}

}  // namespace ntolive
}  // namespace manager
