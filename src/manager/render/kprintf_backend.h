#pragma once

#include <cstdint>
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

extern std::int32_t& kPrintfFontSlot;
extern std::uint64_t& kPrintfFontRegPacket;
extern const std::uint16_t& kPrintfAsciiEuc;
inline int32_t* getFontBoard();
inline void renderScreenQuadSetup(float* pos, const char* text, const ::kernel::FontInfo* fontInfo);
inline int32_t drawTextCharacterSprite(uint8_t** packetCtx, uint8_t* spriteData, int32_t (*getCharCode)(int32_t),
                                       int32_t charArg, uint32_t renderMode);

// Exact port of kPrintfDrawText (RETAIL MANAGER 0x40215418)
// Name invented: not in the binary
// UPGRADED: mods -- kPrintfDrawText is hookable
// ctx: [0][1] pen, [2][3] line start, [4..7] clip rect, [8..11] colour, [15] scale.
inline void kPrintfDrawText(float* ctx, const char* text, int32_t (*euc2id)(int32_t)) {
    AOM_MOD_HOOK(kPrintfDrawText, ctx, text, euc2id);
    const uint8_t* s = reinterpret_cast<const uint8_t*>(text);  // s1
    int32_t glyphs = 0;                                         // s2
    ::kernel::FontInfo info;                                    // sp+0
    ::kernel::iosGetFontInfo(&info, kPrintfFontSlot);

    if (ctx[6] < ctx[0]) {  // 40215470: the pen is past the right edge; only line feeds move it
        const int32_t lineStep = info.glyphHeight - info.lineTrim;
        while (*s != 0) {
            if (static_cast<int8_t>(*s) < 0) {
                s += 2;  // 40215498 bltzl delay + 402154d0
                continue;
            }
            if (*s == 10) {
                ctx[0] = ctx[2];
                ctx[1] = ctx[1] + static_cast<float>(lineStep) * ctx[15];
            }
            ++s;
        }
    }
    if (ctx[7] < ctx[1])
        return;  // 402154ec

    if (*getFontBoard() != 0)
        renderScreenQuadSetup(ctx, reinterpret_cast<const char*>(s), &info);
    ::kernel::iosDlChainTailCurrent(
        static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&kPrintfFontRegPacket))));

    ::kernel::gsRegBegin();
    auto sx = [](float v) { return static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(v))); };
    const uint64_t b = sx(ctx[10] * 255.0f), g = sx(ctx[9] * 255.0f);
    const uint64_t r = sx(ctx[8] * 255.0f), a = sx(ctx[11] * 128.0f);
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ,
                    static_cast<int64_t>((r | (0x3F800000ull << ::kernel::gsp1::RGBAQ_Q_SHIFT)) |
                                         ((b << ::kernel::gsp1::RGBAQ_B_SHIFT) | (g << ::kernel::gsp1::RGBAQ_G_SHIFT)) |
                                         (a << ::kernel::gsp1::RGBAQ_A_SHIFT)));
    ::kernel::gsRegEnd();

    const int32_t base = ::kernel::iosGetPacketPtrPath1();                                                // s8
    uint8_t* cur = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(base + 32)));  // sp+32
    const uint16_t* const asciiEuc = &kPrintfAsciiEuc;
    while (*s != 0) {
        const uint8_t c = *s;
        if (c < 32) {
            if (c == 9) {
                ctx[0] = ctx[0] + static_cast<float>((info.glyphWidth * 2 - info.advanceTrim) >> 1) * ctx[15];
            } else if (c == 10) {
                ctx[0] = ctx[2];
                ctx[1] = ctx[1] + static_cast<float>(info.glyphHeight - info.lineTrim) * ctx[15];
            }
        } else if (static_cast<uint8_t>(c + 224) < 96) {
            if (c == 32) {
                ctx[0] = ctx[0] + static_cast<float>((info.glyphWidth * 2 - info.advanceTrim) >> 1) * ctx[15];
            } else {
                glyphs += drawTextCharacterSprite(&cur, reinterpret_cast<uint8_t*>(ctx), &::kernel::iosGetFontIDWithEUC,
                                                  asciiEuc[c], 1);
            }
        } else {
            const int32_t code = (static_cast<int32_t>(s[1]) << 8) | c;  // 402156a0..b4
            ++s;
            glyphs += drawTextCharacterSprite(&cur, reinterpret_cast<uint8_t*>(ctx), euc2id, code, 0);
        }
        ++s;
    }
    while ((reinterpret_cast<uintptr_t>(cur) & 0xF) != 0) {  // 402156e0: pad to a quadword
        *reinterpret_cast<uint64_t*>(cur) = 0;
        cur += 8;
    }
    const int32_t end = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cur)));
    ::kernel::iosSetPacketPtrPath1(end);
    if (glyphs <= 0)
        return;

    auto q = [](int32_t addr) {
        return reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(addr)));
    };
    auto w = [](int32_t addr) {
        return reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(addr)));
    };
    const uint32_t qwc = (static_cast<uint32_t>(end - base) >> 4) - 1;
    *q(base) = static_cast<uint64_t>(static_cast<int64_t>(
        static_cast<int32_t>(qwc | (::kernel::gsp1::DMA_RET << ::kernel::gsp1::DMATAG_ID_SHIFT))));  // DMAtag ret
    *w(base + 8) = 0x10000000u;                                                                      // FLUSH
    *w(base + 12) = qwc | (::kernel::gsp1::VIF_DIRECT << ::kernel::gsp1::VIFCODE_CMD_SHIFT);         // DIRECT
    q(base + 16)[0] = 0;
    q(base + 16)[1] = 0;
    // GIFtag: REGLIST, PRE off, EOP, NREG 6, NLOOP = glyphs; REGS PRIM TEX0_1 ST XYZF2 ST XYZF2.
    uint64_t* const tag = q(base + 16);
    tag[0] = (tag[0] & ~(::kernel::gsp1::GIFTAG_FLG_MASK << ::kernel::gsp1::GIFTAG_FLG_SHIFT)) |
             (static_cast<uint64_t>(::kernel::gsp1::FLG_REGLIST) << ::kernel::gsp1::GIFTAG_FLG_SHIFT);
    tag[0] &= ~::kernel::gsp1::GIFTAG_PRE;
    tag[0] |= ::kernel::gsp1::GIFTAG_EOP;
    tag[0] = (tag[0] & ~(::kernel::gsp1::GIFTAG_NREG_MASK << ::kernel::gsp1::GIFTAG_NREG_SHIFT)) |
             (6ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT);
    tag[0] = (tag[0] & ~::kernel::gsp1::GIFTAG_NLOOP_MASK) |
             static_cast<uint64_t>(glyphs & ::kernel::gsp1::GIFTAG_NLOOP_MASK);
    tag[1] &= ~::kernel::gsp1::GIFTAG_REGS_DESC_MASK;
    tag[1] = (tag[1] & ~(::kernel::gsp1::GIFTAG_REGS_DESC_MASK << 4)) | (::kernel::gsp1::R_TEX0_1 << 4);
    tag[1] = (tag[1] & ~(::kernel::gsp1::GIFTAG_REGS_DESC_MASK << 8)) | (::kernel::gsp1::R_ST << 8);
    tag[1] = (tag[1] & ~(::kernel::gsp1::GIFTAG_REGS_DESC_MASK << 12)) | (::kernel::gsp1::R_XYZF2 << 12);
    tag[1] = (tag[1] & ~(::kernel::gsp1::GIFTAG_REGS_DESC_MASK << 16)) | (::kernel::gsp1::R_ST << 16);
    tag[1] = (tag[1] & ~(::kernel::gsp1::GIFTAG_REGS_DESC_MASK << 20)) | (::kernel::gsp1::R_XYZF2 << 20);
    ::kernel::iosDlChainTailCurrent(base);
}

}  // namespace manager
