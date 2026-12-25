inline KbWork* const kbWork = ::kernel::ps2mem::ps2ptr<KbWork>(static_cast<std::uint32_t>(cell::manager::kbWork));

// Exact port of kbGetStatus (RETAIL MANAGER 0x402CED80)
// UPGRADED: mods -- kbGetStatus is hookable
inline int32_t kbGetStatus(int32_t* deviceTable, int32_t* modifierOut) {
    AOM_MOD_HOOK(kbGetStatus, deviceTable, modifierOut);
    auto curBank = [](std::uint32_t key) -> std::uint32_t { return kbWork->history[kbWork->bank][key].flags & 1u; };
    auto prevBank = [](std::uint32_t key) -> std::uint32_t {
        return kbWork->history[kbWork->bank != 0 ? 0 : 1][key].flags & 1u;
    };

    *modifierOut = static_cast<int32_t>(kbWork->latchedModifier);

    std::uint32_t* dev = reinterpret_cast<std::uint32_t*>(deviceTable);
    for (std::uint32_t key = 0; key < 256u; ++key, dev += 3) {
        dev[0] = (dev[0] & ~1u) | curBank(key);
        const std::uint32_t pressed = prevBank(key) != 0 ? 0u : curBank(key);
        dev[0] = (dev[0] & ~2u) | (pressed << 1);
        const std::uint32_t released = curBank(key) != 0 ? 0u : prevBank(key);
        dev[0] = (dev[0] & ~4u) | (released << 2);
    }

    kbWork->bank ^= 1u;
    for (std::uint32_t key = 0; key < 256u; ++key) {
        std::uint32_t& dst = kbWork->history[kbWork->bank][key].flags;
        dst = (dst & ~1u) | (kbWork->keys[key].flags & 1u);
    }

    const std::uint32_t modifier = kbWork->modifier;
    kbWork->latchedModifier = modifier;
    return static_cast<int32_t>(modifier);
}
