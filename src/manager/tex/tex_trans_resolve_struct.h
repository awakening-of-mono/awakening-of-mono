#pragma once

#include <cstddef>
#include <cstdint>

// The 0x100 packet block texTransResolve allocates once per call, one 0x70 record per context.
namespace manager {

struct TexTransResolveRec {
    std::uint32_t pixels;      // guess
    std::uint32_t clutPixels;  // guess
    std::uint32_t psm;         // guess
    std::uint32_t clutPsm;     // guess
    std::uint32_t psmBits;     // guess
    std::uint32_t mipLevels;   // guess
    std::uint32_t width;       // guess
    std::uint32_t height;      // guess
    std::uint32_t clutWidth;   // guess
    std::uint32_t clutHeight;  // guess
    std::uint32_t log2Width;   // guess
    std::uint32_t log2Height;  // guess
    std::uint32_t mipTbp[8];   // guess
    std::uint32_t mipTbw[8];   // guess
};
static_assert(offsetof(TexTransResolveRec, pixels) == 0x0);
static_assert(offsetof(TexTransResolveRec, clutPixels) == 0x4);
static_assert(offsetof(TexTransResolveRec, psm) == 0x8);
static_assert(offsetof(TexTransResolveRec, clutPsm) == 0xC);
static_assert(offsetof(TexTransResolveRec, psmBits) == 0x10);
static_assert(offsetof(TexTransResolveRec, mipLevels) == 0x14);
static_assert(offsetof(TexTransResolveRec, width) == 0x18);
static_assert(offsetof(TexTransResolveRec, height) == 0x1C);
static_assert(offsetof(TexTransResolveRec, clutWidth) == 0x20);
static_assert(offsetof(TexTransResolveRec, clutHeight) == 0x24);
static_assert(offsetof(TexTransResolveRec, log2Width) == 0x28);
static_assert(offsetof(TexTransResolveRec, log2Height) == 0x2C);
static_assert(offsetof(TexTransResolveRec, mipTbp) == 0x30);
static_assert(offsetof(TexTransResolveRec, mipTbw) == 0x50);
static_assert(sizeof(TexTransResolveRec) == 0x70);

struct TexTransResolve {
    TexTransResolveRec descs[2];  // guess
    std::uint32_t packet;         // guess
    std::uint32_t tex0;           // guess
    std::uint32_t tex1;           // guess
    std::uint32_t header0;        // guess
    std::uint32_t header1;        // guess
    std::uint32_t ctx0;           // guess
    std::uint32_t ctx1;           // guess
    std::uint32_t flags;          // guess
};
static_assert(offsetof(TexTransResolve, descs) == 0x0);
static_assert(offsetof(TexTransResolve, packet) == 0xE0);
static_assert(offsetof(TexTransResolve, tex0) == 0xE4);
static_assert(offsetof(TexTransResolve, tex1) == 0xE8);
static_assert(offsetof(TexTransResolve, header0) == 0xEC);
static_assert(offsetof(TexTransResolve, header1) == 0xF0);
static_assert(offsetof(TexTransResolve, ctx0) == 0xF4);
static_assert(offsetof(TexTransResolve, ctx1) == 0xF8);
static_assert(offsetof(TexTransResolve, flags) == 0xFC);
static_assert(sizeof(TexTransResolve) == 0x100);

}  // namespace manager
