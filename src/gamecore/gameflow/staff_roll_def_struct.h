#pragma once

#include <cstddef>
#include <cstdint>

namespace gamecore {

enum StaffRollCommand : std::uint32_t {  // guess
    kStaffRollTextCenter = 0,            // guess
    kStaffRollTextCenterNewline = 1,     // guess
    kStaffRollTextRight = 2,             // guess
    kStaffRollTextRightNewline = 3,      // guess
    kStaffRollTextLeft = 4,              // guess
    kStaffRollTextLeftNewline = 5,       // guess
    kStaffRollSkipLines = 6,             // guess
    kStaffRollSkipPixels = 7,            // guess
    kStaffRollSkipScreens = 8,           // guess
    kStaffRollSkipHalfScreens = 9,       // guess
    kStaffRollMargins = 10,              // guess
    kStaffRollClip = 11,                 // guess
    kStaffRollLineHeight = 13,           // guess
    kStaffRollColor = 14,                // guess
    kStaffRollScrollRate = 15,           // guess
    kStaffRollFadeTime = 16,             // guess
    kStaffRollTimer = 17,                // guess
    kStaffRollShadowOffset = 18,         // guess
};

// A row of the staff_roll sheet (_StaffRollDef, 0x8): one credits line, its layout kind (kStaffRollText*) and text.
struct StaffRollDef {
    std::uint32_t lineKind;  // guess
    std::uint32_t text;      // guess
};
static_assert(offsetof(StaffRollDef, lineKind) == 0x0);
static_assert(offsetof(StaffRollDef, text) == 0x4);
static_assert(sizeof(StaffRollDef) == 0x8);

// An entry of cell::gamecore::staffRollTextTable: a word in a credits line and the glyph it collapses to.
struct StaffRollTextSubst {  // guess
    std::uint32_t word;      // guess
    std::uint8_t glyph;      // guess
    std::uint8_t pad05[0x3];
};
static_assert(offsetof(StaffRollTextSubst, word) == 0x0);
static_assert(offsetof(StaffRollTextSubst, glyph) == 0x4);
static_assert(sizeof(StaffRollTextSubst) == 0x8);

}  // namespace gamecore
