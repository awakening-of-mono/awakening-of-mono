#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// One row of ParamMenu::items: walked at stride 0x38 by createParamMenu and paramMenuWindowProc.
struct ParamMenuItem {         // guess
    std::int32_t name;         // guess
    std::int32_t getter;       // guess
    std::int32_t setter;       // guess
    std::int32_t focusFunc;    // guess
    std::int32_t valueCell;    // guess
    std::int32_t valueType;    // guess
    float minValue;            // guess
    float maxValue;            // guess
    float step;                // guess
    std::int32_t readOnly;     // guess
    std::int32_t colorRow;     // guess
    std::int32_t labelTable;   // guess
    std::int32_t labelOffset;  // guess
    std::int32_t labelStride;  // guess
};
static_assert(offsetof(ParamMenuItem, name) == 0x0);
static_assert(offsetof(ParamMenuItem, getter) == 0x4);
static_assert(offsetof(ParamMenuItem, setter) == 0x8);
static_assert(offsetof(ParamMenuItem, focusFunc) == 0xC);
static_assert(offsetof(ParamMenuItem, valueCell) == 0x10);
static_assert(offsetof(ParamMenuItem, valueType) == 0x14);
static_assert(offsetof(ParamMenuItem, minValue) == 0x18);
static_assert(offsetof(ParamMenuItem, maxValue) == 0x1C);
static_assert(offsetof(ParamMenuItem, step) == 0x20);
static_assert(offsetof(ParamMenuItem, readOnly) == 0x24);
static_assert(offsetof(ParamMenuItem, colorRow) == 0x28);
static_assert(offsetof(ParamMenuItem, labelTable) == 0x2C);
static_assert(offsetof(ParamMenuItem, labelOffset) == 0x30);
static_assert(offsetof(ParamMenuItem, labelStride) == 0x34);
static_assert(sizeof(ParamMenuItem) == 0x38);
// ParamMenuItem::valueType (copied to NumDialog::valueType) 2: a float, printed "%10.4f" and edited with a '.'; 0 and 1
// are integers.
inline constexpr std::int32_t kParamValueFloat = 2;

// The work createParamMenu takes (WindowClass::userData of the menu window). items is the row table, itemCount
// the row count, isOpen the already-open flag. No sizeof assert: the works are data cells.
struct ParamMenu {
    std::int32_t name;         // guess
    std::int32_t caption;      // guess
    std::int32_t updateFunc;   // guess
    std::int32_t unused_0C;    // 0 in the data works; never read
    float posX;                // guess
    float posY;                // guess
    std::int32_t widthChars;   // guess
    std::int32_t visibleRows;  // guess
    std::int32_t bgAlpha;      // guess
    std::int32_t items;        // guess
    std::int32_t itemCount;    // guess
    std::int32_t window;       // guess
    std::int32_t isOpen;       // guess
};
static_assert(offsetof(ParamMenu, name) == 0x0);
static_assert(offsetof(ParamMenu, caption) == 0x4);
static_assert(offsetof(ParamMenu, updateFunc) == 0x8);
static_assert(offsetof(ParamMenu, unused_0C) == 0xC);
static_assert(offsetof(ParamMenu, posX) == 0x10);
static_assert(offsetof(ParamMenu, posY) == 0x14);
static_assert(offsetof(ParamMenu, widthChars) == 0x18);
static_assert(offsetof(ParamMenu, visibleRows) == 0x1C);
static_assert(offsetof(ParamMenu, bgAlpha) == 0x20);
static_assert(offsetof(ParamMenu, items) == 0x24);
static_assert(offsetof(ParamMenu, itemCount) == 0x28);
static_assert(offsetof(ParamMenu, window) == 0x2C);
static_assert(offsetof(ParamMenu, isOpen) == 0x30);

// paramMenuScrollBlockAlloc: 12 bytes, WindowClass::initWork of the menu window.
struct ParamMenuScrollBlock {
    std::int32_t visibleRows;  // guess
    std::int32_t cursor;       // guess
    std::int32_t scrollTop;    // guess
};
static_assert(offsetof(ParamMenuScrollBlock, visibleRows) == 0x0);
static_assert(offsetof(ParamMenuScrollBlock, cursor) == 0x4);
static_assert(offsetof(ParamMenuScrollBlock, scrollTop) == 0x8);
static_assert(sizeof(ParamMenuScrollBlock) == 0xC);

// paramMenuWindowProc allocates 48 bytes and createNumDialog reads it back through WindowClass::userData.
struct NumDialog {
    std::int32_t caption;       // guess
    float posX;                 // guess
    float posY;                 // guess
    std::int32_t valueCell;     // guess
    std::int32_t minPtr;        // guess
    std::int32_t maxPtr;        // guess
    std::int32_t valueType;     // guess
    std::int32_t parentWindow;  // guess
    std::int32_t items;         // guess
    std::int32_t itemIndex;     // guess
    std::int32_t unused_28;     // only zeroed
    std::int32_t window;        // guess
};
static_assert(offsetof(NumDialog, caption) == 0x0);
static_assert(offsetof(NumDialog, posX) == 0x4);
static_assert(offsetof(NumDialog, posY) == 0x8);
static_assert(offsetof(NumDialog, valueCell) == 0xC);
static_assert(offsetof(NumDialog, minPtr) == 0x10);
static_assert(offsetof(NumDialog, maxPtr) == 0x14);
static_assert(offsetof(NumDialog, valueType) == 0x18);
static_assert(offsetof(NumDialog, parentWindow) == 0x1C);
static_assert(offsetof(NumDialog, items) == 0x20);
static_assert(offsetof(NumDialog, itemIndex) == 0x24);
static_assert(offsetof(NumDialog, unused_28) == 0x28);
static_assert(offsetof(NumDialog, window) == 0x2C);
static_assert(sizeof(NumDialog) == 0x30);

// The block createYesNoDialog hands createDialogButtons, which stores it in WindowClass::userData.
struct YesNoDialog {
    std::int32_t caption;    // the window name createDialogButtons copies  // guess
    std::int32_t message;    // guess
    std::int32_t yesLabel;   // createYesNoDialog's first button text  // guess
    std::int32_t noLabel;    // guess
    std::int32_t yesFunc;    // guess
    std::int32_t noFunc;     // guess
    float posX;              // guess
    float posY;              // guess
    std::int32_t selection;  // copied to yesNoDialogSelection on open  // guess
    std::int32_t isOpen;     // guess
    std::int32_t window;     // guess
};
static_assert(offsetof(YesNoDialog, caption) == 0x0);
static_assert(offsetof(YesNoDialog, message) == 0x4);
static_assert(offsetof(YesNoDialog, yesLabel) == 0x8);
static_assert(offsetof(YesNoDialog, noLabel) == 0xC);
static_assert(offsetof(YesNoDialog, yesFunc) == 0x10);
static_assert(offsetof(YesNoDialog, noFunc) == 0x14);
static_assert(offsetof(YesNoDialog, posX) == 0x18);
static_assert(offsetof(YesNoDialog, posY) == 0x1C);
static_assert(offsetof(YesNoDialog, selection) == 0x20);
static_assert(offsetof(YesNoDialog, isOpen) == 0x24);
static_assert(offsetof(YesNoDialog, window) == 0x28);

// One button of the list createDialogButtons walks (createYesNoDialog passes two on its stack).
struct DialogButtonDef {   // guess
    std::int32_t label;    // the button text, measured by strlen  // guess
    std::int32_t key;      // the control's key string  // guess
    std::int32_t offsetX;  // added to half the window width  // guess
    std::int32_t offsetY;  // subtracted from the window height  // guess
};
static_assert(offsetof(DialogButtonDef, label) == 0x0);
static_assert(offsetof(DialogButtonDef, key) == 0x4);
static_assert(offsetof(DialogButtonDef, offsetX) == 0x8);
static_assert(offsetof(DialogButtonDef, offsetY) == 0xC);
static_assert(sizeof(DialogButtonDef) == 0x10);

// The work createStringInputDialog takes: +4/+0xC/+0x10 go to the window params as the yes/no dialog's do; it
// stores the text buffer, the charset length and the window. Only the words it touches.
struct StringInputDialog {  // guess
    std::uint8_t pad00[0x4];
    std::int32_t caption;  // guess
    std::uint8_t pad08[0x4];
    std::int32_t posXBits;       // copied as raw bits (lwc1/swc1)  // guess
    std::int32_t posYBits;       // guess
    std::int32_t textBuffer;     // guess
    std::int32_t unused_18;      // only zeroed
    std::int32_t unused_1C;      // only zeroed
    std::int32_t charsetLength;  // strlen of stringInputCharsetTable  // guess
    std::int32_t unused_24;      // only zeroed
    std::uint8_t pad28[0x4];
    std::int32_t window;  // guess
};
static_assert(offsetof(StringInputDialog, caption) == 0x4);
static_assert(offsetof(StringInputDialog, posXBits) == 0xC);
static_assert(offsetof(StringInputDialog, posYBits) == 0x10);
static_assert(offsetof(StringInputDialog, textBuffer) == 0x14);
static_assert(offsetof(StringInputDialog, unused_18) == 0x18);
static_assert(offsetof(StringInputDialog, unused_1C) == 0x1C);
static_assert(offsetof(StringInputDialog, charsetLength) == 0x20);
static_assert(offsetof(StringInputDialog, unused_24) == 0x24);
static_assert(offsetof(StringInputDialog, window) == 0x2C);

}  // namespace manager
