#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The script sprite definition read by initScriptSpriteObj. No sizeof assert: the routine fixes members up to +0x40 only.
struct ScriptSpriteObjDef {
    std::uint32_t
        unused_label;  // an EUC-JP description string, copied to ScriptSpriteObjCreateParam::unused_label; never read
    std::uint32_t partDefsRef;  // guess
    std::uint32_t scriptThreadEntry;  // guess
    std::uint32_t scriptStackSize;    // guess
    std::uint32_t extraWorkSize;      // guess
    std::uint32_t deleteFunc;         // guess
    std::uint32_t posX;    // guess
    std::uint32_t posY;    // guess
    std::uint32_t scaleX;  // guess
    std::uint32_t scaleY;  // guess
    std::uint32_t angle;   // guess
    std::uint32_t unused_2C;  // copied on to SpriteClass::unused_2C; never read
    std::uint32_t fade;  // guess
    std::uint32_t fadeInTime;   // guess
    std::uint32_t holdTime;     // guess
    std::uint32_t fadeOutTime;  // guess
    std::uint32_t layerIndex;  // guess
};
static_assert(offsetof(ScriptSpriteObjDef, unused_label) == 0x0);
static_assert(offsetof(ScriptSpriteObjDef, partDefsRef) == 0x4);
static_assert(offsetof(ScriptSpriteObjDef, scriptThreadEntry) == 0x8);
static_assert(offsetof(ScriptSpriteObjDef, scriptStackSize) == 0xC);
static_assert(offsetof(ScriptSpriteObjDef, extraWorkSize) == 0x10);
static_assert(offsetof(ScriptSpriteObjDef, deleteFunc) == 0x14);
static_assert(offsetof(ScriptSpriteObjDef, posX) == 0x18);
static_assert(offsetof(ScriptSpriteObjDef, posY) == 0x1C);
static_assert(offsetof(ScriptSpriteObjDef, scaleX) == 0x20);
static_assert(offsetof(ScriptSpriteObjDef, scaleY) == 0x24);
static_assert(offsetof(ScriptSpriteObjDef, angle) == 0x28);
static_assert(offsetof(ScriptSpriteObjDef, unused_2C) == 0x2C);
static_assert(offsetof(ScriptSpriteObjDef, fade) == 0x30);
static_assert(offsetof(ScriptSpriteObjDef, fadeInTime) == 0x34);
static_assert(offsetof(ScriptSpriteObjDef, holdTime) == 0x38);
static_assert(offsetof(ScriptSpriteObjDef, fadeOutTime) == 0x3C);
static_assert(offsetof(ScriptSpriteObjDef, layerIndex) == 0x40);

// The block initScriptSpriteObj builds at sp+0x60 and copies to sp+0, 96 bytes, for CreateScriptSpriteObj.
struct ScriptSpriteObjCreateParam {  // guess
    std::uint32_t unused_label;  // copied from ScriptSpriteObjDef::unused_label; never read
    std::uint32_t partDefsRef;  // guess
    std::int32_t partCount;     // guess
    std::uint32_t posX;         // guess
    std::uint32_t posY;         // guess
    std::uint32_t scaleX;       // guess
    std::uint32_t scaleY;       // guess
    std::uint32_t angle;        // guess
    std::uint32_t unused_20;    // copied on to SpriteClass::unused_2C; never read
    std::uint32_t fade;  // guess
    std::uint32_t fadeInTime;   // guess
    std::uint32_t holdTime;     // guess
    std::uint32_t fadeOutTime;  // guess
    std::uint32_t layerIndex;  // guess
    std::uint32_t deleteFunc;  // DeleteScriptSpriteObj calls it  // guess
    std::uint32_t scriptThreadEntry;  // guess
    std::uint32_t scriptArgument;     // guess
    std::uint32_t scriptStackSize;    // guess
    std::uint32_t scriptPriority;     // guess
    std::uint32_t scriptParentObj;    // guess
    std::uint32_t scriptKeepAfterThreadEnd;  // ScriptObjDef::keepAfterThreadEnd  // guess
    std::uint32_t scriptEditWorkDef;  // guess
    std::uint32_t scriptMoveCtrlParamRef;  // ScriptObjDef::moveCtrlParamRef  // guess
    std::uint32_t scriptDataRef;           // ScriptObjDef::scriptDataRef  // guess
};
static_assert(offsetof(ScriptSpriteObjCreateParam, unused_label) == 0x0);
static_assert(offsetof(ScriptSpriteObjCreateParam, partDefsRef) == 0x4);
static_assert(offsetof(ScriptSpriteObjCreateParam, partCount) == 0x8);
static_assert(offsetof(ScriptSpriteObjCreateParam, posX) == 0xC);
static_assert(offsetof(ScriptSpriteObjCreateParam, posY) == 0x10);
static_assert(offsetof(ScriptSpriteObjCreateParam, scaleX) == 0x14);
static_assert(offsetof(ScriptSpriteObjCreateParam, scaleY) == 0x18);
static_assert(offsetof(ScriptSpriteObjCreateParam, angle) == 0x1C);
static_assert(offsetof(ScriptSpriteObjCreateParam, unused_20) == 0x20);
static_assert(offsetof(ScriptSpriteObjCreateParam, fade) == 0x24);
static_assert(offsetof(ScriptSpriteObjCreateParam, fadeInTime) == 0x28);
static_assert(offsetof(ScriptSpriteObjCreateParam, holdTime) == 0x2C);
static_assert(offsetof(ScriptSpriteObjCreateParam, fadeOutTime) == 0x30);
static_assert(offsetof(ScriptSpriteObjCreateParam, layerIndex) == 0x34);
static_assert(offsetof(ScriptSpriteObjCreateParam, deleteFunc) == 0x38);
static_assert(offsetof(ScriptSpriteObjCreateParam, scriptThreadEntry) == 0x3C);
static_assert(offsetof(ScriptSpriteObjCreateParam, scriptArgument) == 0x40);
static_assert(offsetof(ScriptSpriteObjCreateParam, scriptStackSize) == 0x44);
static_assert(offsetof(ScriptSpriteObjCreateParam, scriptPriority) == 0x48);
static_assert(offsetof(ScriptSpriteObjCreateParam, scriptParentObj) == 0x4C);
static_assert(offsetof(ScriptSpriteObjCreateParam, scriptKeepAfterThreadEnd) == 0x50);
static_assert(offsetof(ScriptSpriteObjCreateParam, scriptEditWorkDef) == 0x54);
static_assert(offsetof(ScriptSpriteObjCreateParam, scriptMoveCtrlParamRef) == 0x58);
static_assert(offsetof(ScriptSpriteObjCreateParam, scriptDataRef) == 0x5C);
static_assert(sizeof(ScriptSpriteObjCreateParam) == 0x60);

// The script menu definition read by initScriptSpriteMenuObj: language references first, then fields from +0x18. No sizeof
// assert: the routine fixes members up to +0x40 only.
struct ScriptSpriteMenuObjDef {
    std::uint8_t pad00[0x18];
    std::uint32_t scriptThreadEntry;  // guess
    std::uint32_t scriptStackSize;    // guess
    std::uint32_t extraWorkSize;      // guess
    std::uint32_t deleteFunc;         // guess
    std::uint32_t posX;               // guess
    std::uint32_t posY;               // guess
    std::uint32_t scaleX;             // guess
    std::uint32_t scaleY;             // guess
    std::uint32_t angle;              // guess
    std::uint32_t fade;               // guess
    std::uint32_t layerIndex;         // guess
};
static_assert(offsetof(ScriptSpriteMenuObjDef, scriptThreadEntry) == 0x18);
static_assert(offsetof(ScriptSpriteMenuObjDef, scriptStackSize) == 0x1C);
static_assert(offsetof(ScriptSpriteMenuObjDef, extraWorkSize) == 0x20);
static_assert(offsetof(ScriptSpriteMenuObjDef, deleteFunc) == 0x24);
static_assert(offsetof(ScriptSpriteMenuObjDef, posX) == 0x28);
static_assert(offsetof(ScriptSpriteMenuObjDef, posY) == 0x2C);
static_assert(offsetof(ScriptSpriteMenuObjDef, scaleX) == 0x30);
static_assert(offsetof(ScriptSpriteMenuObjDef, scaleY) == 0x34);
static_assert(offsetof(ScriptSpriteMenuObjDef, angle) == 0x38);
static_assert(offsetof(ScriptSpriteMenuObjDef, fade) == 0x3C);
static_assert(offsetof(ScriptSpriteMenuObjDef, layerIndex) == 0x40);

// One part record of a script sprite: renderExtrasSprite steps its list by 0x54.
struct SpriteTexDef {
    std::uint32_t langTableRef;  // guess
    std::uint32_t unused_name;   // the part's name string (BOW_SIGHT, SWORD_S); never read
    std::uint32_t unused_08;  // only feeds the running max in SpriteClass::unused_08
    float posX;               // guess
    float posY;               // guess
    float scaleX;             // guess
    float scaleY;             // guess
    float u0;                 // guess
    float v0;                 // guess
    float uvWidth;            // guess
    float uvHeight;           // guess
    float colorR;             // guess
    float colorG;             // guess
    float colorB;             // guess
    float colorA;             // guess
    float rotation;           // guess
    std::uint32_t blendMode;  // guess
    std::uint32_t blendSrc;   // guess
    std::uint32_t blendDst;   // guess
    std::uint8_t pad4C[0x4];
    std::uint32_t sprite;  // guess
};
static_assert(offsetof(SpriteTexDef, langTableRef) == 0x0);
static_assert(offsetof(SpriteTexDef, unused_name) == 0x4);
static_assert(offsetof(SpriteTexDef, unused_08) == 0x8);
static_assert(offsetof(SpriteTexDef, posX) == 0xC);
static_assert(offsetof(SpriteTexDef, posY) == 0x10);
static_assert(offsetof(SpriteTexDef, scaleX) == 0x14);
static_assert(offsetof(SpriteTexDef, scaleY) == 0x18);
static_assert(offsetof(SpriteTexDef, u0) == 0x1C);
static_assert(offsetof(SpriteTexDef, v0) == 0x20);
static_assert(offsetof(SpriteTexDef, uvWidth) == 0x24);
static_assert(offsetof(SpriteTexDef, uvHeight) == 0x28);
static_assert(offsetof(SpriteTexDef, colorR) == 0x2C);
static_assert(offsetof(SpriteTexDef, colorG) == 0x30);
static_assert(offsetof(SpriteTexDef, colorB) == 0x34);
static_assert(offsetof(SpriteTexDef, colorA) == 0x38);
static_assert(offsetof(SpriteTexDef, rotation) == 0x3C);
static_assert(offsetof(SpriteTexDef, blendMode) == 0x40);
static_assert(offsetof(SpriteTexDef, blendSrc) == 0x44);
static_assert(offsetof(SpriteTexDef, blendDst) == 0x48);
static_assert(offsetof(SpriteTexDef, sprite) == 0x50);
static_assert(sizeof(SpriteTexDef) == 0x54);

// The setup block InitSpriteObj reads, with the float members ScriptSpriteObjCreateParam carries as words.
struct SpriteSetupRec {
    std::uint8_t pad00[0x4];
    std::uint32_t partDefsRef;  // guess
    std::uint32_t partCount;    // guess
    float posX;                 // guess
    float posY;                 // guess
    float scaleX;               // guess
    float scaleY;               // guess
    float angle;                // guess
    std::uint32_t unused_20;    // copied only to SpriteClass::unused_2C
    float fade;  // guess
    float fadeInTime;          // guess
    float holdTime;            // guess
    float fadeOutTime;         // guess
    std::uint32_t layerIndex;  // guess
};
static_assert(offsetof(SpriteSetupRec, partDefsRef) == 0x4);
static_assert(offsetof(SpriteSetupRec, partCount) == 0x8);
static_assert(offsetof(SpriteSetupRec, posX) == 0xC);
static_assert(offsetof(SpriteSetupRec, posY) == 0x10);
static_assert(offsetof(SpriteSetupRec, scaleX) == 0x14);
static_assert(offsetof(SpriteSetupRec, scaleY) == 0x18);
static_assert(offsetof(SpriteSetupRec, angle) == 0x1C);
static_assert(offsetof(SpriteSetupRec, unused_20) == 0x20);
static_assert(offsetof(SpriteSetupRec, fade) == 0x24);
static_assert(offsetof(SpriteSetupRec, fadeInTime) == 0x28);
static_assert(offsetof(SpriteSetupRec, holdTime) == 0x2C);
static_assert(offsetof(SpriteSetupRec, fadeOutTime) == 0x30);
static_assert(offsetof(SpriteSetupRec, layerIndex) == 0x34);

}  // namespace manager
