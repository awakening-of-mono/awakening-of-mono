#pragma once

#include <cstdint>
#include <cstring>

namespace gamecore {

// Exact port of GAMEUTIL_init_record_info (PREVIEW GAMECORE 0x40109AC0).
// UPGRADED: mods -- GAMEUTIL_init_record_info is hookable
inline void GAMEUTIL_init_record_info(uint32_t* work, int32_t entrySize, int32_t maxEntries, ::kernel::Partition heap,
                                      int32_t freeFirst) {
    AOM_MOD_HOOK(GAMEUTIL_init_record_info, work, entrySize, maxEntries, heap, freeFirst);
    if (freeFirst == 1) {
        if (work[2] != 0) {
            ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(work[2])));
        }
        work[2] = 0;
        work[3] = 0;
        work[0] = 0;
        work[1] = 0;
    }
    work[0] = static_cast<uint32_t>(entrySize);
    work[1] = static_cast<uint32_t>(maxEntries);
    void* block = ::kernel::iosMallocAlign(heap, static_cast<std::size_t>(entrySize * maxEntries), 16);
    work[3] = 0;
    work[2] = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(block));
}

// Exact port of GAMEUTIL_reset_record_info (PREVIEW GAMECORE 0x40109B58).
// UPGRADED: mods -- GAMEUTIL_reset_record_info is hookable
inline void GAMEUTIL_reset_record_info(uint32_t* work) {
    AOM_MOD_HOOK(GAMEUTIL_reset_record_info, work);
    work[3] = 0;
}

// Exact port of GAMEUTIL_constructor_record_info (PREVIEW GAMECORE 0x40109A60).
// UPGRADED: mods -- GAMEUTIL_constructor_record_info is hookable
inline void GAMEUTIL_constructor_record_info(uint32_t* work) {
    AOM_MOD_HOOK(GAMEUTIL_constructor_record_info, work);
    work[3] = 0;
    work[0] = 0;
    work[1] = 0;
    work[2] = 0;
}

// Exact port of GAMEUTIL_add_data_record_info (PREVIEW GAMECORE 0x40109B60).
// UPGRADED: mods -- GAMEUTIL_add_data_record_info is hookable
inline void GAMEUTIL_add_data_record_info(uint32_t* work, const void* src) {
    AOM_MOD_HOOK(GAMEUTIL_add_data_record_info, work, src);
    const int32_t count = static_cast<int32_t>(work[3]);
    const int32_t maxEntries = static_cast<int32_t>(work[1]);
    const int32_t entrySize = static_cast<int32_t>(work[0]);
    uint8_t* const dataPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(work[2]));

    if (count < maxEntries) {
        work[3] = static_cast<uint32_t>(count + 1);
    } else {
        work[3] = static_cast<uint32_t>(maxEntries);
    }

    const int32_t n = static_cast<int32_t>(work[3]);  // 40109bb4: re-read, not reused
    const int32_t last = n - 1;
    if (last > 0) {
        uint8_t* dst = dataPtr + last * entrySize;
        uint8_t* row = dataPtr + (n - 2) * entrySize;
        int32_t counter = last - 1;  // 40109bdc
        for (;;) {
            std::memcpy(dst, row, static_cast<std::size_t>(entrySize));
            row -= entrySize;
            dst -= entrySize;
            if (counter <= 0)
                break;  // bgtz s0
            --counter;  // its delay slot
        }
    }

    std::memcpy(dataPtr, src, static_cast<std::size_t>(entrySize));
}

// Exact port of GAMEUTIL_get_data_record_info (PREVIEW GAMECORE 0x40109C38).
// UPGRADED: mods -- GAMEUTIL_get_data_record_info is hookable
inline void* GAMEUTIL_get_data_record_info(uint32_t* work, int32_t index) {
    AOM_MOD_HOOK(GAMEUTIL_get_data_record_info, work, index);
    if (index < 0) {
        return nullptr;  // 40109c38  bltz a1
    }
    if (index >= static_cast<int32_t>(work[3])) {
        return nullptr;  // 40109c44/48  slt + beq
    }
    const int32_t entrySize = static_cast<int32_t>(work[0]);                                    // 40109c50
    uint8_t* const dataPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(work[2]));  // 40109c54
    return dataPtr + index * entrySize;  // 40109c58/60  mult + addu
}

}  // namespace gamecore
