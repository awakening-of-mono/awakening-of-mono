#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

namespace manager {

// genv, the 0x28-byte MANAGER global (retail XFF symbol, sized by its own symbol).
struct Genv {
    std::int32_t imageBlock;   // guess
    std::int32_t clutBlock;    // guess
    std::int32_t effectBlock;  // guess
    std::int32_t fogColorR;    // guess
    std::int32_t fogColorG;    // guess
    std::int32_t fogColorB;    // guess
    float fogParamA;           // guess
    float fogParamB;           // guess
    std::int32_t fogOffset;    // guess
    float elapsedTime;         // guess
};
static_assert(offsetof(Genv, imageBlock) == 0x00);
static_assert(offsetof(Genv, clutBlock) == 0x04);
static_assert(offsetof(Genv, effectBlock) == 0x08);
static_assert(offsetof(Genv, fogColorR) == 0x0C);
static_assert(offsetof(Genv, fogColorG) == 0x10);
static_assert(offsetof(Genv, fogColorB) == 0x14);
static_assert(offsetof(Genv, fogParamA) == 0x18);
static_assert(offsetof(Genv, fogParamB) == 0x1C);
static_assert(offsetof(Genv, fogOffset) == 0x20);
static_assert(offsetof(Genv, elapsedTime) == 0x24);
static_assert(sizeof(Genv) == 0x28);

// Namespaced because manager_data.h keeps a global array named genv.
inline Genv* genv() {
    return ::kernel::ps2mem::ps2ptr<Genv>(cell::manager::genv);
}

}  // namespace manager

// The four words of the 0x10-byte FBOfs symbol.
inline std::int32_t* FBOfs() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::manager::FBOfs);
}
