#pragma once

#include <cstdint>
#include <cstring>

namespace gamecore {

inline std::uint32_t& __gameMode =
    *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(cell::gamecore::__gameMode));
// GAMECORE .bss +0xD70: one reference count per __gameMode bit; the binary gives it no symbol.
inline std::int8_t (&gameModeRefCount)[32] =
    *reinterpret_cast<std::int8_t (*)[32]>(static_cast<std::uintptr_t>(cell::gamecore::gameModeRefCount));

// Exact port of gameModeSet (RETAIL GAMECORE 0x401190B8)
// UPGRADED: mods -- gameModeSet is hookable
inline void gameModeSet(int bits) {
    AOM_MOD_HOOK(gameModeSet, bits);
    __gameMode |= static_cast<std::uint32_t>(bits);
    std::uint32_t a = static_cast<std::uint32_t>(bits);
    int i = 0;
    while (a != 0) {
        if (a & 1u)
            gameModeRefCount[i]++;
        a >>= 1;
        ++i;
    }
}

// Exact port of gameModeCls (RETAIL GAMECORE 0x40119110)
// UPGRADED: mods -- gameModeCls is hookable
inline void gameModeCls(int bits) {
    AOM_MOD_HOOK(gameModeCls, bits);
    std::uint32_t a = static_cast<std::uint32_t>(bits);
    int i = 0;
    while (a != 0) {
        if (a & 1u) {
            const std::int8_t c = static_cast<std::int8_t>(gameModeRefCount[i] - 1);
            gameModeRefCount[i] = c;
            if (c == 0) {
                __gameMode &= ~(1u << i);
            } else if (c < 0) {
                gameModeRefCount[i] = 0;
            }
        }
        a >>= 1;
        ++i;
    }
}

// Exact port of gameModeInit (RETAIL GAMECORE 0x40119188)
// UPGRADED: mods -- gameModeInit is hookable
inline void gameModeInit() {
    AOM_MOD_HOOK(gameModeInit);
    __gameMode = 0;
    std::memset(gameModeRefCount, 0, sizeof(gameModeRefCount));
}

}  // namespace gamecore
