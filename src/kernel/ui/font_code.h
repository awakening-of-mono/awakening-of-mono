#pragma once

#include "../kernel_decls.h"

namespace kernel {
// Exact port of iosGet2ByteCharCode (PREVIEW KERNEL 0x4001BB30)
// UPGRADED: mods -- iosGet2ByteCharCode is hookable
// Not a hardware equivalent despite this file: a byte-faithful two-byte load.
// Both loads are `lbu` (zero-extending), which is why the host casts to int32_t rather than
// sign-extending: a byte >= 0x80 must not turn negative.
inline int32_t iosGet2ByteCharCode(const uint8_t* ptr) {
    AOM_MOD_HOOK(iosGet2ByteCharCode, ptr);
    return (static_cast<int32_t>(ptr[1]) << 8) | static_cast<int32_t>(ptr[0]);
}

// Exact port of iosGetFontIDWithJIS (PREVIEW KERNEL 0x4001B898).
// UPGRADED: mods -- iosGetFontIDWithJIS is hookable
// hi is a bare `sra` (0x4001B898): there is no mask on the high byte.
inline int32_t iosGetFontIDWithJIS(int32_t jisCode) {
    AOM_MOD_HOOK(iosGetFontIDWithJIS, jisCode);
    int32_t hi = jisCode >> 8;
    int32_t lo = jisCode & 0xFF;
    return 94 * hi + lo - 3135;
}

// Exact port of iosGetFontIDWithSJIS (PREVIEW KERNEL 0x4001B8C0)
// UPGRADED: mods -- iosGetFontIDWithSJIS is hookable
// Shift-JIS to JIS conversion, then JIS→ID.
// Agrees with the binary on every valid Shift-JIS input; on non-SJIS input it diverges (the binary's range tests are bounded, these are not).
inline int32_t iosGetFontIDWithSJIS(int32_t sjisCode) {
    AOM_MOD_HOOK(iosGetFontIDWithSJIS, sjisCode);
    int32_t hi = (sjisCode >> 8) & 0xFF;
    int32_t lo = sjisCode & 0xFF;
    // SJIS→JIS conversion (standard algorithm)
    if (hi >= 0xE0)
        hi -= 0x40;
    hi = (hi - 0x81) * 2 + 0x21;
    if (lo >= 0x80)
        lo--;
    if (lo >= 0x9E) {
        hi++;
        lo -= 0x7D;
    } else {
        lo -= 0x1F;
    }
    return iosGetFontIDWithJIS((hi << 8) | lo);
}

#include "sjis_encode.h"

// Exact port of iosGetFontIDWithEUC (PREVIEW KERNEL 0x4001B978)
// UPGRADED: mods -- iosGetFontIDWithEUC is hookable
// EUC -> Shift-JIS through sjisEncode, then Shift-JIS -> JIS -> ID inline.
inline int32_t iosGetFontIDWithEUC(int32_t eucCode) {
    AOM_MOD_HOOK(iosGetFontIDWithEUC, eucCode);
    const int32_t sj = sjisEncode(eucCode);  // 4001b980
    int32_t lo = sj & 0xFF;
    int32_t hi = (sj >> 8) & 0xFF;
    if (static_cast<uint32_t>(hi - 0xE0) < 16u)  // 4001b99c / 4001b9b0 movn
        hi -= 193;
    if (static_cast<uint32_t>(hi - 0x81) < 31u)  // 4001b9a4 / 4001b9bc movn
        hi -= 129;
    hi <<= 1;  // 4001b9c8
    if (static_cast<uint32_t>(lo - 0x40) < 63u) {
        lo -= 64;
    } else if (static_cast<uint32_t>(lo - 0x80) < 31u) {
        lo -= 65;
    } else if (static_cast<uint32_t>(lo - 0x9F) < 94u) {
        lo -= 159;
        hi += 1;
    }
    const int32_t jis =
        static_cast<int32_t>((static_cast<uint32_t>(hi + 1) << 8) + static_cast<uint32_t>(lo) + 0x2021u);
    return 94 * (jis >> 8) + (jis & 0xFF) - 3135;  // 4001ba18..38
}

// Exact port of iosGetDataSizeOfFont (PREVIEW KERNEL 0x4001B4F8)
// UPGRADED: mods -- iosGetDataSizeOfFont is hookable
// Unchecked index into the sect-5 table at 0x40033328; the address wraps mod 2^32 as on the console.
inline int32_t iosGetDataSizeOfFont(int32_t fontIndex) {
    AOM_MOD_HOOK(iosGetDataSizeOfFont, fontIndex);
    return fontDataSizeTable()[fontIndex];  // 4001b4f8..504
}

// --- Exact port of iosGetFontDataWithID (KERNEL 0x4001B510) ---
// UPGRADED: mods -- iosGetFontDataWithID is hookable
// From raw MIPS: offset = base + glyphID * glyphWidth * glyphHeight
// Copies glyph bitmap to output buffer. Returns pointer to data.
inline const uint8_t* iosGetFontDataWithID(uint8_t* outBuffer, int32_t glyphID, int32_t fontSlot) {
    AOM_MOD_HOOK(iosGetFontDataWithID, outBuffer, glyphID, fontSlot);
    auto& fs = getFontSystem();
    if (fontSlot < 0 || fontSlot >= FONT_MAX_SLOTS || !fs.slots[fontSlot].loaded)
        return nullptr;
    auto& slot = fs.slots[fontSlot];
    int32_t offset = glyphID * slot.glyphStride;
    if (offset < 0 || offset + slot.glyphStride > slot.dataSize)
        return nullptr;
    const uint8_t* src = slot.dataBase + offset;
    if (outBuffer) {
        std::memcpy(outBuffer, src, slot.glyphStride);
    }
    return src;
}

// --- Exact port of iosGetFontDataWithJIS (KERNEL 0x4001B588) ---
// UPGRADED: mods -- iosGetFontDataWithJIS is hookable
// Converts JIS code to glyph ID, then fetches data
inline const uint8_t* iosGetFontDataWithJIS(uint8_t* outBuffer, int32_t jisCode, int32_t fontSlot) {
    AOM_MOD_HOOK(iosGetFontDataWithJIS, outBuffer, jisCode, fontSlot);
    return iosGetFontDataWithID(outBuffer, iosGetFontIDWithJIS(jisCode), fontSlot);
}

// --- Exact port of iosGetFontDataWithSJIS (PREVIEW KERNEL 0x4001B620) ---
// UPGRADED: mods -- iosGetFontDataWithSJIS is hookable
inline const uint8_t* iosGetFontDataWithSJIS(uint8_t* outBuffer, int32_t sjisCode, int32_t fontSlot) {
    AOM_MOD_HOOK(iosGetFontDataWithSJIS, outBuffer, sjisCode, fontSlot);
    return iosGetFontDataWithID(outBuffer, iosGetFontIDWithSJIS(sjisCode), fontSlot);
}

// --- Exact port of iosGetFontDataWithEUC (KERNEL 0x4001B748) ---
// UPGRADED: mods -- iosGetFontDataWithEUC is hookable
inline const uint8_t* iosGetFontDataWithEUC(uint8_t* outBuffer, int32_t eucCode, int32_t fontSlot) {
    AOM_MOD_HOOK(iosGetFontDataWithEUC, outBuffer, eucCode, fontSlot);
    return iosGetFontDataWithID(outBuffer, iosGetFontIDWithEUC(eucCode), fontSlot);
}

// Exact port of iosGetFontInfo (PREVIEW KERNEL 0x4001BAA0), 35 instructions.
// UPGRADED: mods -- iosGetFontInfo is hookable
// No bounds check, no ready flag: the ldl/ldr + sdl/sdr quartet is an unaligned 32-byte block move.
// Record table at 0x400BD1F8 (sect-11 HI16 addend 0x80000 + LO 0x65B8), filled by iosEntryLocaleFontNoLoad.
// sotc_prev_01's table puts this at 0x4002E368: a whole-table +0x128C8 shift (a different build), not a different function.
inline void iosGetFontInfo(FontInfo* out, int32_t fontSlot) {
    AOM_MOD_HOOK(iosGetFontInfo, out, fontSlot);
    // The address is formed in THIRTY-TWO BITS and then widened, not the other way round: the
    // binary's `addu at,at,a1` wraps mod 2^32, so a negative fontSlot must index BELOW the table
    // exactly as it does on the console. Widening first would send it 4 GB above instead.
    const std::uint32_t addr = cell::kernel::fontInfoTable +                                // 4001baa4 + reloc
                               static_cast<std::uint32_t>(fontSlot) * 32u;  // 4001baa0 sll a1,a1,5
    const std::uint8_t* src =
        ::kernel::ps2mem::ps2ptr<const std::uint8_t>(static_cast<std::uint32_t>(addr));  // addu at,at,a1
    std::memcpy(out, src, 32);  // four ldl/ldr + four sdl/sdr, 4001baac..bb20
}

}  // namespace kernel
