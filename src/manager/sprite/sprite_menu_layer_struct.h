#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

// One element of SpriteMenuClass::layers: spriteMenuSetupLayers allocates layerCount * 0x44.
namespace manager {

enum SpriteMenuPartAnimState : std::uint32_t {
    kPartAnimRestart = 0x08000000u,   // guess
    kPartAnimApproach = 0x10000000u,  // guess
    kPartAnimPlayA = 0x18000000u,     // guess
    kPartAnimPlayB = 0x20000000u,     // keyTrackB, from state bits 9..17; guess
    kPartAnimStepMask = 0x78000000u,  // guess
    kPartAnimLoop = 0x80000000u,      // guess
};
// The step as SpriteMenuSetAnimParam packs it: (state >> 27) & 0xF, the loop flag at bit 31.
inline constexpr int kPartAnimStepShift = 27;
inline constexpr std::uint32_t kPartAnimStepValueMask = 0xFu;
inline constexpr int kPartAnimLoopShift = 31;
// Below the step, as spriteMenuCreatePartAnim packs it: bits 0..8 keyTrackA's key count, 9..17 keyTrackB's, 18..26
// the part's select id.
inline constexpr std::uint32_t kPartAnimKeyCountMask = 0x1FFu;
inline constexpr int kPartAnimKeyCountBShift = 9;
inline constexpr std::uint32_t kPartAnimSelectIdMask = 0x1FFu;
inline constexpr int kPartAnimSelectIdShift = 18;

// What SpriteMenuPartsParam::anim points at: spriteMenuCreatePartAnim allocates 0x18 and chains it
// through +0x14 from the layer's animList.
struct SpriteMenuPartAnim {   // guess
    std::uint32_t keyTrackA;  // guess
    std::uint32_t keyTrackB;  // guess
    std::uint32_t state;      // guess
    float time;               // guess
    float value;              // guess
    std::uint32_t next;       // guess
};
static_assert(offsetof(SpriteMenuPartAnim, keyTrackA) == 0x0);
static_assert(offsetof(SpriteMenuPartAnim, keyTrackB) == 0x4);
static_assert(offsetof(SpriteMenuPartAnim, state) == 0x8);
static_assert(offsetof(SpriteMenuPartAnim, time) == 0xC);
static_assert(offsetof(SpriteMenuPartAnim, value) == 0x10);
static_assert(offsetof(SpriteMenuPartAnim, next) == 0x14);
static_assert(sizeof(SpriteMenuPartAnim) == 0x18);

// One element of a layer's parts array (layer +8 bits 4..13 of them, 0x1C apart): what
// SpriteMenuGetPartsParamByHash returns. +0 is what SpriteMenuGetPartsDefByHash returns.
struct SpriteMenuPartsParam {
    std::uint32_t partsDef;
    std::uint32_t anim;         // guess
    std::uint32_t texture;      // guess
    std::uint32_t sliderValue;  // guess
    float fade;                 // guess
    float alpha;                // guess
    std::uint32_t menuFlags;    // guess
};
static_assert(offsetof(SpriteMenuPartsParam, partsDef) == 0x0);
static_assert(offsetof(SpriteMenuPartsParam, anim) == 0x4);
static_assert(offsetof(SpriteMenuPartsParam, texture) == 0x8);
static_assert(offsetof(SpriteMenuPartsParam, sliderValue) == 0xC);
static_assert(offsetof(SpriteMenuPartsParam, fade) == 0x10);
static_assert(offsetof(SpriteMenuPartsParam, alpha) == 0x14);
static_assert(offsetof(SpriteMenuPartsParam, menuFlags) == 0x18);
static_assert(sizeof(SpriteMenuPartsParam) == 0x1C);

enum SpriteMenuPartsParamFlags : std::uint32_t {
    kMenuPartSubMenu = 0x3FFu,           // guess
    kMenuPartSoundOn = 0x40000000u,      // guess
    kMenuPartSoundSwitch = 0xC0000000u,  // guess
};
// menuFlags bits 20..27: the number format SpriteMenuSetNumPartsFormatByHash stores.
inline constexpr int kMenuPartNumFormatShift = 20;
inline constexpr std::uint32_t kMenuPartNumFormatMask = 0xFFu;

enum SpriteMenuLayerState : std::uint32_t {  // guess
    kSpriteLayerHidden = 0,                  // guess
    kSpriteLayerFadeInRequest = 1,           // guess
    kSpriteLayerFadingIn = 2,                // guess
    kSpriteLayerShown = 3,                   // guess
    kSpriteLayerFadeOutRequest = 4,          // guess
    kSpriteLayerFadingOut = 5,               // guess
};

// SpriteMenuLayer::state: bits 0..3 the SpriteMenuLayerState, 4..13 the part count (spriteMenuSetupLayers), 14..17
// the priority (SpriteMenuSetLayerPriority), bit 20 set on the menu's select layer (SpriteMenuSetLayer).
enum SpriteMenuLayerStateBits : std::uint32_t {
    kSpriteLayerStateMask = 0xFu,
    kSpriteLayerPartCountMask = 0x3FFu,
    kSpriteLayerPriorityMask = 0xFu,
    kSpriteLayerSelectLayer = 0x00100000u,
};
inline constexpr int kSpriteLayerPartCountShift = 4;
inline constexpr int kSpriteLayerPriorityShift = 14;
inline constexpr int kSpriteLayerSelectLayerShift = 20;

enum SpriteMenuSelectMode : std::uint32_t {
    kSpriteSelectModeSub = 0x200u,   // guess
    kSpriteSelectModeMask = 0x600u,  // guess
};

// SpriteMenuLayer::selectFlags: bits 0..8 the count of selectable ids (spriteMenuInitPartAnims stores maxId + 1),
// 9..10 the SpriteMenuSelectMode, 11..20 the select menu id (SpriteMenuGetSelectMenuId, read signed as
// `(f << 11) >> 22`), 21..30 the select sub menu id (SpriteMenuSetSelectSubMenuId).
enum SpriteMenuSelectFlags : std::uint32_t {
    kSpriteSelectCountMask = 0x1FFu,
    kSpriteSelectIdMask = 0x3FFu,
    kSpriteSelectSubIdMask = 0x3FFu,
};
inline constexpr int kSpriteSelectIdShift = 11;
inline constexpr int kSpriteSelectSubIdShift = 21;

struct SpriteMenuLayer {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    std::uint32_t layerDef;             // guess
    Ptr32<SpriteMenuPartsParam> parts;  // guess
    std::uint32_t state;                // guess
    float fade;                         // guess
    float fadeTarget;                   // guess
    float fadeSpeed;                    // guess
    float fadeDelay;                    // guess
    float posX;                         // guess
    float posY;                         // guess
    std::uint32_t depth;                // guess
    float scaleX;                       // guess
    float scaleY;                       // guess
    float angle;                        // guess
    std::uint32_t animList;             // guess
    std::uint32_t selectFlags;          // guess
    std::uint32_t padEventCallback;
    std::uint32_t subMenuPadEventCallback;  // guess
};
static_assert(offsetof(SpriteMenuLayer, layerDef) == 0x0);
static_assert(offsetof(SpriteMenuLayer, parts) == 0x4);
static_assert(offsetof(SpriteMenuLayer, state) == 0x8);
static_assert(offsetof(SpriteMenuLayer, fade) == 0xC);
static_assert(offsetof(SpriteMenuLayer, fadeTarget) == 0x10);
static_assert(offsetof(SpriteMenuLayer, fadeSpeed) == 0x14);
static_assert(offsetof(SpriteMenuLayer, fadeDelay) == 0x18);
static_assert(offsetof(SpriteMenuLayer, posX) == 0x1C);
static_assert(offsetof(SpriteMenuLayer, posY) == 0x20);
static_assert(offsetof(SpriteMenuLayer, depth) == 0x24);
static_assert(offsetof(SpriteMenuLayer, scaleX) == 0x28);
static_assert(offsetof(SpriteMenuLayer, scaleY) == 0x2C);
static_assert(offsetof(SpriteMenuLayer, angle) == 0x30);
static_assert(offsetof(SpriteMenuLayer, animList) == 0x34);
static_assert(offsetof(SpriteMenuLayer, selectFlags) == 0x38);
static_assert(offsetof(SpriteMenuLayer, padEventCallback) == 0x3C);
static_assert(offsetof(SpriteMenuLayer, subMenuPadEventCallback) == 0x40);
static_assert(sizeof(SpriteMenuLayer) == 0x44);

// One layer record of the sprite menu definition, 24 bytes apart (spriteMenuSetupLayers steps layerRec by 24).
// SpriteMenuLayer::layerDef points at one.
struct SpriteMenuLayerDef {
    std::uint32_t partsRef;  // guess
    std::uint32_t hash;      // guess
    std::uint32_t yOffset;   // guess
    std::uint32_t animType;  // guess
    float fadeTime;          // guess
    float fadeDelay;         // guess
};
static_assert(offsetof(SpriteMenuLayerDef, partsRef) == 0x00);
static_assert(offsetof(SpriteMenuLayerDef, hash) == 0x04);
static_assert(offsetof(SpriteMenuLayerDef, yOffset) == 0x08);
static_assert(offsetof(SpriteMenuLayerDef, animType) == 0x0C);
static_assert(offsetof(SpriteMenuLayerDef, fadeTime) == 0x10);
static_assert(offsetof(SpriteMenuLayerDef, fadeDelay) == 0x14);
static_assert(sizeof(SpriteMenuLayerDef) == 0x18);

// One key of a part animation track (time, value), 8 apart: spriteMenuEvalKeyTrack steps by 8.
struct SpriteMenuKey {  // guess
    float time;         // guess
    float value;        // guess
};
static_assert(offsetof(SpriteMenuKey, time) == 0x0);
static_assert(offsetof(SpriteMenuKey, value) == 0x4);
static_assert(sizeof(SpriteMenuKey) == 0x8);

enum SpriteMenuPartsFlags : std::uint32_t {
    kMenuPartSelectable = 0x2u,  // guess
    kMenuPartCursor = 0x4u,      // guess
    kMenuPartLinked = 0x10u,     // guess
    kMenuPartNumeric = 0x40u,    // guess
    kMenuPartValue = 0x100u,     // guess
    kMenuPartGauge = 0x200u,     // guess
    kMenuPartDisabled = 0x400u,  // the pad and mouse skip it like a hidden part; guess
    kMenuPartHidden = 0x800u,    // guess
    kMenuPartNumber = 0x2000u,   // guess
    kMenuPartTime = 0xC000u,     // guess
};

// One part record of the sprite menu definition, 128 bytes apart (spriteMenuSetupLayers indexes parts by 128):
// what SpriteMenuGetPartsDefByHash returns and SpriteMenuPartsParam::partsDef points at. keyTrackA and keyTrackB are
// the BackRefs of the two key tracks.
struct SpriteMenuPartsDef {
    std::uint32_t backRef;    // low 18 bits: offset back to the owner (SpriteMenuSetSpriteObjectParam)  // guess
    std::uint32_t hash;       // guess
    std::uint32_t unused_08;  // file data, never read
    std::uint32_t value;
    std::uint32_t flags;           // guess
    std::uint32_t selectId;        // guess
    std::uint32_t subSelectId;     // guess
    float posX;                    // guess
    float posY;                    // guess
    float scaleX;                  // guess
    float scaleY;                  // guess
    float uv[4];                   // guess
    float colorR;                  // guess
    float colorG;                  // guess
    float colorB;                  // guess
    float colorA;                  // guess
    float rotation;                // guess
    std::int32_t blendMode;        // guess
    std::int32_t blendSrc;         // guess
    std::int32_t blendDst;         // guess
    std::uint32_t decideCallback;  // guess
    std::uint8_t pad60[0x4];
    std::uint32_t animCallback;    // guess
    std::uint32_t keyTrackA;       // guess
    std::uint32_t keyTrackB;       // guess
    std::uint32_t cornerSelector;  // guess
    std::uint32_t cursorGroup;     // guess
    std::uint32_t cursorSide;      // guess
    std::uint8_t pad7C[0x4];
};
static_assert(offsetof(SpriteMenuPartsDef, value) == 0x0C);
static_assert(offsetof(SpriteMenuPartsDef, flags) == 0x10);
static_assert(offsetof(SpriteMenuPartsDef, selectId) == 0x14);
static_assert(offsetof(SpriteMenuPartsDef, subSelectId) == 0x18);
static_assert(offsetof(SpriteMenuPartsDef, posX) == 0x1C);
static_assert(offsetof(SpriteMenuPartsDef, posY) == 0x20);
static_assert(offsetof(SpriteMenuPartsDef, scaleX) == 0x24);
static_assert(offsetof(SpriteMenuPartsDef, scaleY) == 0x28);
static_assert(offsetof(SpriteMenuPartsDef, uv) == 0x2C);
static_assert(offsetof(SpriteMenuPartsDef, colorR) == 0x3C);
static_assert(offsetof(SpriteMenuPartsDef, colorG) == 0x40);
static_assert(offsetof(SpriteMenuPartsDef, colorB) == 0x44);
static_assert(offsetof(SpriteMenuPartsDef, colorA) == 0x48);
static_assert(offsetof(SpriteMenuPartsDef, rotation) == 0x4C);
static_assert(offsetof(SpriteMenuPartsDef, blendMode) == 0x50);
static_assert(offsetof(SpriteMenuPartsDef, blendSrc) == 0x54);
static_assert(offsetof(SpriteMenuPartsDef, blendDst) == 0x58);
static_assert(offsetof(SpriteMenuPartsDef, decideCallback) == 0x5C);
static_assert(offsetof(SpriteMenuPartsDef, pad60) == 0x60);
static_assert(offsetof(SpriteMenuPartsDef, animCallback) == 0x64);
static_assert(offsetof(SpriteMenuPartsDef, keyTrackA) == 0x68);
static_assert(offsetof(SpriteMenuPartsDef, keyTrackB) == 0x6C);
static_assert(offsetof(SpriteMenuPartsDef, cornerSelector) == 0x70);
static_assert(offsetof(SpriteMenuPartsDef, cursorGroup) == 0x74);
static_assert(offsetof(SpriteMenuPartsDef, cursorSide) == 0x78);
static_assert(offsetof(SpriteMenuPartsDef, pad7C) == 0x7C);
static_assert(sizeof(SpriteMenuPartsDef) == 0x80);

}  // namespace manager
