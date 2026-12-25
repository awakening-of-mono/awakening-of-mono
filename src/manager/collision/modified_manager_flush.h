int32_t SetLayoutObjAccessSwitch(int32_t obj, int32_t flag);

// Exact port of GetSizeOfModifiedManagerWork (PREVIEW MANAGER 0x402C12A0) -- address corrected 2026-08-04.
// UPGRADED: mods -- GetSizeOfModifiedManagerWork is hookable
inline int32_t GetSizeOfModifiedManagerWork(int32_t count) {
    AOM_MOD_HOOK(GetSizeOfModifiedManagerWork, count);
    if (count == 0)
        return 0;
    int32_t indexSize;
    if (count < 0x10000) {
        indexSize = (count < 0x100) ? 1 : 2;
    } else {
        indexSize = 4;
    }
    return ((count + 0xF) & ~0xF) + ((indexSize * count + 0xF) & ~0xF);
}

// Exact port of FlushModifiedManagerCB (PREVIEW MANAGER 0x402C0DA8):
// UPGRADED: mods -- FlushModifiedManagerCB is hookable
inline void FlushModifiedManagerCB(int32_t* cb, uintptr_t callback_data, void (*callback)(uintptr_t, uint32_t)) {
    AOM_MOD_HOOK(FlushModifiedManagerCB, cb, callback_data, callback);
    int32_t count = cb[0];
    if (count == 0)
        return;

    uint8_t* base = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cb[2]));
    int32_t index_size = cb[3];

    if (callback == nullptr || callback_data == 0) {
        // Fast path: no callback
        if (index_size == 2) {
            uint16_t* indices = ::kernel::ps2mem::ps2ptr<uint16_t>(static_cast<std::uint32_t>(cb[4]));
            for (int32_t i = 0; i < count; i++) {
                base[indices[i]] = 0;
            }
        } else if (index_size == 1) {
            uint8_t* indices = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cb[4]));
            for (int32_t i = 0; i < count; i++) {
                base[indices[i]] = 0;
            }
        } else if (index_size == 4) {
            int32_t* indices = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cb[4]));
            for (int32_t i = 0; i < count; i++) {
                base[indices[i]] = 0;
            }
        } else {
            // Invalid index size.  NOT 0x40309680 (VU microcode blob): the
            // `addiu a0,a0,0x9680` @0x402C0FE4 relocates against sect10 symBase
            // 0x40314740 + addend 0x4F40 = 0x40319680 = "modman:\tclear error:%d\n".
            ::kernel::iosJumpRecoverPoint(
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errModmanClear)));
        }
    } else {
        // Slow path: with callback
        if (index_size == 2) {
            uint16_t* indices = ::kernel::ps2mem::ps2ptr<uint16_t>(static_cast<std::uint32_t>(cb[4]));
            for (int32_t i = 0; i < count; i++) {
                uint16_t idx = indices[i];
                base[idx] = 0;
                callback(callback_data, idx);
            }
        } else if (index_size == 1) {
            uint8_t* indices = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cb[4]));
            for (int32_t i = 0; i < count; i++) {
                uint8_t idx = indices[i];
                base[idx] = 0;
                callback(callback_data, idx);
            }
        } else if (index_size == 4) {
            int32_t* indices = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cb[4]));
            for (int32_t i = 0; i < count; i++) {
                int32_t idx = indices[i];
                base[idx] = 0;
                callback(callback_data, idx);
            }
        } else {
            // Invalid index size.  NOT 0x40309680 (VU microcode blob): the
            // `addiu a0,a0,0x9680` @0x402C0FE4 relocates against sect10 symBase
            // 0x40314740 + addend 0x4F40 = 0x40319680 = "modman:\tclear error:%d\n".
            ::kernel::iosJumpRecoverPoint(
                ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::manager::errModmanClear)));
        }
    }

    cb[0] = 0;  // Reset count
}
