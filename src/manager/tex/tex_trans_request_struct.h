#pragma once

#include <cstddef>
#include <cstdint>

// The 0x20 node texTransRequest, texTransRequestMulti and texResetVRAMRequest allocate and chain per layer.
namespace manager {

struct TexTransRequest {
    std::int32_t kind;         // guess
    std::int32_t vramRequest;  // guess
    std::int32_t flags;        // guess
    std::uint8_t pad0C[0x4];
    std::uint32_t texObjs[2];  // guess
    std::uint32_t packet;      // guess
    std::uint32_t next;        // guess
};
static_assert(offsetof(TexTransRequest, kind) == 0x0);
static_assert(offsetof(TexTransRequest, vramRequest) == 0x4);
static_assert(offsetof(TexTransRequest, flags) == 0x8);
static_assert(offsetof(TexTransRequest, pad0C) == 0xC);
static_assert(offsetof(TexTransRequest, texObjs) == 0x10);
static_assert(offsetof(TexTransRequest, packet) == 0x18);
static_assert(offsetof(TexTransRequest, next) == 0x1C);
static_assert(sizeof(TexTransRequest) == 0x20);

}  // namespace manager
