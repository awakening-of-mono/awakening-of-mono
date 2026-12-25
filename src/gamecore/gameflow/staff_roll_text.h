#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "staff_roll_def_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../kernel/render/gs_hw_fields.h"

namespace gamecore {
extern int32_t DldSysUndefSymbol;
}  // DldSysUndefSymbol sentinel VALUE

inline void renderTextWithAlignment(int32_t y, const char* text, int32_t mode);

// Exact port of staffRollProcessText (RETAIL GAMECORE 0x40125A08)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401224E8 -- the font mop is a0, 19 entry types, clip/colour/shadow rows set by the script
// UPGRADED: mods -- staffRollProcessText is hookable
inline uint32_t staffRollProcessText(uint32_t mop) {
    AOM_MOD_HOOK(staffRollProcessText, mop);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);
    uint32_t def = ::kernel::xff_import::resolveImport("SH_StaffRollDefDEFAULT");
    uint32_t texList = ::kernel::xff_import::resolveImport("SH_TexListDeftex_staffroll_font_256");
    if (def == undef)
        def = 0;
    if (texList == undef)
        texList = 0;
    int32_t& lineH = staffRollLineHeight();
    int32_t* const cellU = &staffRollGlyphWidth();
    int32_t* const cellV = &staffRollGlyphHeight();
    int32_t* const line = &staffRollLine();
    int32_t* const clip = &staffRollClip();
    int32_t* const rgba = &staffRollRgba();

    const int32_t shift = staffRollScrollAlignShift() & 31;
    const int32_t count = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(def)->count);
    const int32_t top = (::staffRollScrollY() >> shift) << shift;
    uint32_t entry = ps2ptr<::kernel::SheetHeader>(def)->dataAdrs;
    int32_t n = 0;
    if (texList == 0) {
        staffRollActive() = 0;
        return 1;
    }

    char* const buf = static_cast<char*>(::kernel::iosMallocAlign(::kernel::rootPtn, 1024, 16));
    ::manager::texGetSize(static_cast<int>(mop), cellU, cellV);
    *cellU >>= 4;
    *cellV >>= 4;
    int32_t y = top;
    int32_t row = y >> 4;
    ::kernel::iosDlPushLayer(28);
    ::manager::texTransRequest(static_cast<int32_t>(mop), 0, 0);
    ::kernel::gsRegBegin();
    ::kernel::gsReg(::kernel::gsp1::R_TEX1_1, 96);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x31001);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (0x80LL << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsReg(::kernel::gsp1::R_PRIM, 342);
    ::kernel::gsRegEnd();

    for (int32_t i = 0; i < count; ++i, entry += 8u) {
        ::kernel::iosSPrintf(buf, "%s", ps2ptr<const char>(ps2ptr<::gamecore::StaffRollDef>(entry)->text));
        for (std::size_t k = 0; k < std::strlen(buf); ++k) {
            if (buf[k] == '_')
                buf[k] = ' ';
        }
        switch (ps2ptr<::gamecore::StaffRollDef>(entry)->lineKind) {
        case ::gamecore::kStaffRollTextCenter:
        case ::gamecore::kStaffRollTextCenterNewline:
        case ::gamecore::kStaffRollTextRight:
        case ::gamecore::kStaffRollTextRightNewline:
        case ::gamecore::kStaffRollTextLeft:
        case ::gamecore::kStaffRollTextLeftNewline: {
            const int32_t mid = row + (lineH >> 1);
            if (clip[0] < mid && mid < clip[3]) {
                // {"copyright", '@'}, {"camma", ','}: each match collapses to its one glyph.
                const uint32_t table = cell::gamecore::staffRollTextTable;
                for (uint32_t t = 0; t < 2; ++t) {
                    const ::gamecore::StaffRollTextSubst* const subst = ps2ptr<::gamecore::StaffRollTextSubst>(
                        table + t * static_cast<uint32_t>(sizeof(::gamecore::StaffRollTextSubst)));
                    const char* const word = ps2ptr<const char>(subst->word);
                    for (char* p = std::strstr(buf, word); p != nullptr; p = std::strstr(buf, word)) {
                        *p = static_cast<char>(subst->glyph);
                        char c;
                        do {
                            ++p;
                            c = p[std::strlen(word) - 1];
                            *p = c;
                        } while (c != 0);
                    }
                }
                renderTextWithAlignment(y, buf,
                                        static_cast<int32_t>(ps2ptr<::gamecore::StaffRollDef>(entry)->lineKind));
            }
            const uint32_t type = ps2ptr<::gamecore::StaffRollDef>(entry)->lineKind;
            if (type == ::gamecore::kStaffRollTextCenterNewline || type == ::gamecore::kStaffRollTextRightNewline ||
                type == ::gamecore::kStaffRollTextLeftNewline) {
                row += lineH;
                y += lineH << 4;
            }
            break;
        }
        case ::gamecore::kStaffRollSkipLines: {
            std::sscanf(buf, "%d", &n);
            const int32_t rows = lineH * n;
            row += rows;
            y += rows << 4;
            break;
        }
        case ::gamecore::kStaffRollSkipPixels:
            std::sscanf(buf, "%d", &n);
            row += n;
            y += n << 4;
            break;
        case ::gamecore::kStaffRollSkipScreens:
            std::sscanf(buf, "%d", &n);
            y += (::kernel::getDrawScreenHeight() << 4) * n;
            row += ::kernel::getDrawScreenHeight() * n;
            break;
        case ::gamecore::kStaffRollSkipHalfScreens:
            std::sscanf(buf, "%d", &n);
            y += (::kernel::getDrawScreenHeight() << 3) * n;
            row += (::kernel::getDrawScreenHeight() >> 1) * n;
            break;
        case ::gamecore::kStaffRollMargins:
            std::sscanf(buf, "%d %d", &line[0], &line[1]);
            break;
        case ::gamecore::kStaffRollClip:
            std::sscanf(buf, "%d %d %d %d", &clip[0], &clip[1], &clip[2], &clip[3]);
            break;
        case ::gamecore::kStaffRollLineHeight:
            std::sscanf(buf, "%d", &lineH);
            break;
        case ::gamecore::kStaffRollColor:
            std::sscanf(buf, "%d %d %d %d", &rgba[0], &rgba[1], &rgba[2], &rgba[3]);
            break;
        case ::gamecore::kStaffRollShadowOffset:
            std::sscanf(buf, "%d %d", &staffRollShadowDx(), &staffRollShadowDy());
            break;
        default:
            break;
        }
    }

    ::kernel::gsRegBegin();
    ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, 0);
    ::kernel::gsReg(::kernel::gsp1::R_TEST_1, 0x5100D);
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (0x80LL << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    ::kernel::gsRegEnd();
    ::kernel::iosDlPopLayer();
    ::kernel::iosFree(buf);
    const int32_t h = ::kernel::getDrawScreenHeight();
    return row < h - lineH ? 1u : 0u;
}

// Exact port of staffRollMeasureHeight (RETAIL GAMECORE 0x40125F40), unnamed FUN_40125f40
// Name invented: not in the binary
// UPGRADED: mods -- staffRollMeasureHeight is hookable
// Returns the script's height in 1/16 pixels and applies its line-height and timing rows (13, 15..17).
inline int32_t staffRollMeasureHeight() {
    AOM_MOD_HOOK(staffRollMeasureHeight);
    using ::kernel::ps2mem::ps2ptr;
    uint32_t def = ::kernel::xff_import::resolveImport("SH_StaffRollDefDEFAULT");
    if (def == static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
        def = 0;
    int32_t& lineH = staffRollLineHeight();
    int32_t total = 0;
    uint32_t entry = ps2ptr<::kernel::SheetHeader>(def)->dataAdrs;
    int32_t n = 0;
    const int32_t count = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(def)->count);
    char* const buf = static_cast<char*>(::kernel::iosMallocAlign(::kernel::rootPtn, 1024, 16));

    for (int32_t i = 0; i < count; ++i, entry += 8u) {
        ::kernel::iosSPrintf(buf, "%s", ps2ptr<const char>(ps2ptr<::gamecore::StaffRollDef>(entry)->text));
        for (std::size_t k = 0; k < std::strlen(buf); ++k) {
            if (buf[k] == '_')
                buf[k] = ' ';
        }
        switch (ps2ptr<::gamecore::StaffRollDef>(entry)->lineKind) {
        case ::gamecore::kStaffRollTextCenterNewline:
        case ::gamecore::kStaffRollTextRightNewline:
        case ::gamecore::kStaffRollTextLeftNewline:
            total += lineH << 4;
            break;
        case ::gamecore::kStaffRollSkipLines:
            std::sscanf(buf, "%d", &n);
            total += (lineH * n) << 4;
            break;
        case ::gamecore::kStaffRollSkipPixels:
            std::sscanf(buf, "%d", &n);
            total += n << 4;
            break;
        case ::gamecore::kStaffRollSkipScreens:
            std::sscanf(buf, "%d", &n);
            total += (::kernel::getDrawScreenHeight() << 4) * n;
            break;
        case ::gamecore::kStaffRollSkipHalfScreens:
            std::sscanf(buf, "%d", &n);
            total += (::kernel::getDrawScreenHeight() << 3) * n;
            break;
        case ::gamecore::kStaffRollLineHeight:
            std::sscanf(buf, "%d", &lineH);
            break;
        case ::gamecore::kStaffRollScrollRate:
            std::sscanf(buf, "%f", &staffRollScrollRate());
            break;
        case ::gamecore::kStaffRollFadeTime:
            std::sscanf(buf, "%f", &staffRollFadeTime());
            break;
        case ::gamecore::kStaffRollTimer:
            std::sscanf(buf, "%f", &staffRollTimer());
            break;
        default:
            break;
        }
    }
    ::kernel::iosFree(buf);
    return total;
}
