#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"
#include "../../kernel/memory/ps2_field_backend.h"
#include "../character/script_class_header_struct.h"

// What GetSpriteClass returns: type-14 object +0x90, to the end of the 0xF0 object CreateScriptSpriteObj makes.
// +0 points at the array of Sprite part pointers; this is not a Sprite.
namespace manager {

struct SpriteClass {
    ::kernel::ps2mem::Ptr32<std::uint32_t> parts;  // guess
    std::int32_t partCount;                        // guess
    std::int32_t unused_08;  // the running max of the part records' +0x8, plus 1; never read otherwise
    float posX;           // guess
    float posY;           // guess
    float offsetX;        // guess
    float offsetY;        // guess
    std::uint32_t depth;  // guess
    float scaleX;         // guess
    float scaleY;         // guess
    float angle;          // guess
    std::uint32_t unused_2C;  // written, never read
    float fade;  // guess
    float fadeStartTime;  // guess
    std::uint8_t pad38[0x4];
    float fadeInEnd;           // guess
    float fadeOutStart;        // guess
    float fadeOutEnd;          // guess
    std::uint32_t layerIndex;  // guess
    std::int32_t visible;      // guess
    std::int32_t flushed;      // guess
    std::uint32_t dispFunc;  // guess
    std::uint8_t pad58[0x4];
    std::uint32_t deleteFunc;  // the create block's deleteFunc; DeleteScriptSpriteObj calls it  // guess
};
static_assert(offsetof(SpriteClass, parts) == 0x0);
static_assert(offsetof(SpriteClass, partCount) == 0x4);
static_assert(offsetof(SpriteClass, unused_08) == 0x8);
static_assert(offsetof(SpriteClass, posX) == 0xC);
static_assert(offsetof(SpriteClass, posY) == 0x10);
static_assert(offsetof(SpriteClass, offsetX) == 0x14);
static_assert(offsetof(SpriteClass, offsetY) == 0x18);
static_assert(offsetof(SpriteClass, depth) == 0x1C);
static_assert(offsetof(SpriteClass, scaleX) == 0x20);
static_assert(offsetof(SpriteClass, scaleY) == 0x24);
static_assert(offsetof(SpriteClass, angle) == 0x28);
static_assert(offsetof(SpriteClass, unused_2C) == 0x2C);
static_assert(offsetof(SpriteClass, fade) == 0x30);
static_assert(offsetof(SpriteClass, fadeStartTime) == 0x34);
static_assert(offsetof(SpriteClass, fadeInEnd) == 0x3C);
static_assert(offsetof(SpriteClass, fadeOutStart) == 0x40);
static_assert(offsetof(SpriteClass, fadeOutEnd) == 0x44);
static_assert(offsetof(SpriteClass, layerIndex) == 0x48);
static_assert(offsetof(SpriteClass, visible) == 0x4C);
static_assert(offsetof(SpriteClass, flushed) == 0x50);
static_assert(offsetof(SpriteClass, dispFunc) == 0x54);
static_assert(offsetof(SpriteClass, deleteFunc) == 0x5C);
static_assert(sizeof(SpriteClass) == 0x60);

// Kind 0xE: CreateScriptSpriteObj makes 0xF0 bytes. GetScriptSpriteClass returns +0x20, GetSpriteClass +0x90.
struct ScriptSpriteObj {
    ::kernel::IsysObj header;
    std::uint8_t pad1C[0x4];
    ScriptClassHeader scriptClassHeader20;
    SpriteClass sprite90;
};
static_assert(offsetof(ScriptSpriteObj, header) == 0x0);
static_assert(offsetof(ScriptSpriteObj, pad1C) == 0x1C);
static_assert(offsetof(ScriptSpriteObj, scriptClassHeader20) == 0x20);
static_assert(offsetof(ScriptSpriteObj, sprite90) == 0x90);
static_assert(sizeof(ScriptSpriteObj) == 0xF0);

}  // namespace manager
