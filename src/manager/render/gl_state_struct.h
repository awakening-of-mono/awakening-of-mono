#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_field_backend.h"

namespace manager {

// One of GlState::vertices: glEmitVertex indexes +0x1F0 by n << 6, n up to 256, and +0x1F0 + 0x4000 is +0x41F0.
struct GlVertex {
    float clipPos[4];   // guess
    float pos[4];       // guess
    float texCoord[4];  // guess
    float color[4];     // guess
};
static_assert(offsetof(GlVertex, clipPos) == 0x0);
static_assert(offsetof(GlVertex, pos) == 0x10);
static_assert(offsetof(GlVertex, texCoord) == 0x20);
static_assert(offsetof(GlVertex, color) == 0x30);
static_assert(sizeof(GlVertex) == 0x40);

// glFlushPrimitive fills the rows and the count at +0x780. Stride 0x790: +0x4300, +0x4A90, then +0x5220.
struct GlClipBuffer {
    float clipPos[24][4];   // guess
    float pos[48][4];       // guess
    float texCoord[24][4];  // guess
    float color[24][4];     // guess
    std::int32_t count;     // guess
    std::uint8_t pad784[0xC];
};
static_assert(offsetof(GlClipBuffer, clipPos) == 0x0);
static_assert(offsetof(GlClipBuffer, pos) == 0x180);
static_assert(offsetof(GlClipBuffer, texCoord) == 0x480);
static_assert(offsetof(GlClipBuffer, color) == 0x600);
static_assert(offsetof(GlClipBuffer, count) == 0x780);
static_assert(sizeof(GlClipBuffer) == 0x790);

// One of the 32 glMatrixStack entries: glPushMatrix scales by sll 6 and bounds the index with slti 32.
struct GlMatrixEntry {
    float row[4][4];
};
static_assert(offsetof(GlMatrixEntry, row) == 0x0);
static_assert(sizeof(GlMatrixEntry) == 0x40);

// GlState::gsPrim: the GS PRIM register's primitive type field.
enum GsPrimType : std::int32_t {
    kGsPrimPoint = 0,
    kGsPrimLine = 1,
    kGsPrimLineStrip = 2,
    kGsPrimTriangle = 3,
    kGsPrimTriangleStrip = 4,
    kGsPrimTriangleFan = 5,
    kGsPrimSprite = 6,
};

// The cell glState, formed by glSetFogFactor, glColor3f and glTexCoord2f. Not allocated, so no sizeof: +0x5220 is the highest field read.
// +0x1B0 is read 64-bit (ld/sd) and +0x1B4 as a word, so those sites read 64 bits through &modeFlags.
struct GlState {
    template <class T> using Ptr32 = ::kernel::ps2mem::Ptr32<T>;

    Ptr32<void> cameraContext;
    std::uint32_t packetCursor;
    std::uint32_t packetStart;  // guess
    std::int32_t primType;      // guess
    std::int32_t gsPrim;        // GsPrimType; guess
    std::int32_t gouraud;       // guess
    std::int32_t texture;       // guess
    std::int32_t blend;         // guess
    std::int32_t lineSmooth;
    std::int32_t polygonSmooth;  // guess
    std::int32_t fog;            // guess
    std::int32_t fixedTexCoord;  // guess
    std::int32_t context2;       // guess
    std::int32_t zTest;
    std::int32_t zWrite;
    std::uint8_t pad3C[0x20];
    std::int32_t perspectiveDivide;  // guess
    std::uint32_t fogFactor;
    std::uint8_t pad64[0x1C];
    float normal[4];
    float color[4];
    float texCoord[4];
    std::uint8_t padB0[0x80];
    float lightVectorMatrix[16];
    float lightColorMatrix[16];
    std::uint32_t modeFlags;   // guess
    std::int32_t noKickCount;  // guess
    std::int32_t unused_1B8;   // only zeroed (glBeginWithDlLayerNo)
    std::uint8_t pad1BC[0x34];
    GlVertex vertices[256];
    std::int32_t vertexCount;
    float zOffset;
    std::int8_t vertexClip[264];  // guess
    GlClipBuffer clipIn;
    GlClipBuffer clipOut;
    std::int32_t noPacket;  // guess
};
static_assert(offsetof(GlState, cameraContext) == 0x0);
static_assert(offsetof(GlState, packetCursor) == 0x4);
static_assert(offsetof(GlState, packetStart) == 0x8);
static_assert(offsetof(GlState, primType) == 0xC);
static_assert(offsetof(GlState, gsPrim) == 0x10);
static_assert(offsetof(GlState, gouraud) == 0x14);
static_assert(offsetof(GlState, texture) == 0x18);
static_assert(offsetof(GlState, blend) == 0x1C);
static_assert(offsetof(GlState, lineSmooth) == 0x20);
static_assert(offsetof(GlState, polygonSmooth) == 0x24);
static_assert(offsetof(GlState, fog) == 0x28);
static_assert(offsetof(GlState, fixedTexCoord) == 0x2C);
static_assert(offsetof(GlState, context2) == 0x30);
static_assert(offsetof(GlState, zTest) == 0x34);
static_assert(offsetof(GlState, zWrite) == 0x38);
static_assert(offsetof(GlState, perspectiveDivide) == 0x5C);
static_assert(offsetof(GlState, fogFactor) == 0x60);
static_assert(offsetof(GlState, normal) == 0x80);
static_assert(offsetof(GlState, color) == 0x90);
static_assert(offsetof(GlState, texCoord) == 0xA0);
static_assert(offsetof(GlState, lightVectorMatrix) == 0x130);
static_assert(offsetof(GlState, lightColorMatrix) == 0x170);
static_assert(offsetof(GlState, modeFlags) == 0x1B0);
static_assert(offsetof(GlState, noKickCount) == 0x1B4);
static_assert(offsetof(GlState, unused_1B8) == 0x1B8);
static_assert(offsetof(GlState, vertices) == 0x1F0);
static_assert(offsetof(GlState, vertexCount) == 0x41F0);
static_assert(offsetof(GlState, zOffset) == 0x41F4);
static_assert(offsetof(GlState, vertexClip) == 0x41F8);
static_assert(offsetof(GlState, clipIn) == 0x4300);
static_assert(offsetof(GlState, clipOut) == 0x4A90);
static_assert(offsetof(GlState, noPacket) == 0x5220);

// GlState::modeFlags bit 4: glEmitVertex sets it when a triangle fan's first vertex is outside the clip volume; the
// begin clears it, and the fan's later triangles are clipped while it is set.
inline constexpr std::uint64_t kGlModeFanCentreOutside = 0x10;

}  // namespace manager

inline ::manager::GlMatrixEntry* glMatrixStack() {
    return ::kernel::ps2mem::ps2ptr<::manager::GlMatrixEntry>(cell::manager::glMatrixStack);
}

inline ::manager::GlState* glState() {
    return ::kernel::ps2mem::ps2ptr<::manager::GlState>(cell::manager::glState);
}
