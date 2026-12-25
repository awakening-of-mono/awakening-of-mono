#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of walkPackedBlockHeaders (PREVIEW GAMECORE 0x40145FB8)
// Name invented: not in the binary
// UPGRADED: mods -- walkPackedBlockHeaders is hookable
// v0 is an INPUT: the caller sets v0 = its 16-byte result block before the jal (0x4014651C).
// Each header is the first word whose top byte has bits 0x60 set; its payload is
// ((table[top & 3] * (((top & 0xF) >> 2) + 1)) >> 5) * ((word >> 16) & 0xFF) words.
inline uint8_t* walkPackedBlockHeaders(uint8_t* arg_output, uint8_t* arg_data, uint8_t* arg_flags,
                                       uint8_t* arg_result) {
    AOM_MOD_HOOK(walkPackedBlockHeaders, arg_output, arg_data, arg_flags, arg_result);
    uint8_t* const resultPtr = arg_result;            // t0
    *reinterpret_cast<uint32_t*>(resultPtr + 0) = 0;  // 0x40145FC8
    *reinterpret_cast<uint32_t*>(resultPtr + 4) = 0;  // 0x40145FD0
    const uint8_t* const tableBase =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::gamecore::vifUnpackBitsTable));
    uint8_t* cursor = arg_data;  // a3
    int32_t words = 0;           // sp+4

    {  // scan to the next header, set `words`, step past the header
        uint32_t word = *reinterpret_cast<uint32_t*>(cursor);
        while (((word >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) & ::kernel::gsp1::VIF_UNPACK) !=
               ::kernel::gsp1::VIF_UNPACK) {
            cursor += 4;
            word = *reinterpret_cast<uint32_t*>(cursor);
        }
        const uint32_t top = word >> ::kernel::gsp1::VIFCODE_CMD_SHIFT;
        const int32_t tableVal = *reinterpret_cast<const int32_t*>(tableBase + ((top & 3) << 2));
        words = ((tableVal *
                  static_cast<int32_t>(
                      ((top & ::kernel::gsp1::VIF_UNPACK_FORMAT_MASK) >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) + 1)) >>
                 5) *
                static_cast<int32_t>((word >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) & ::kernel::gsp1::VIFCODE_NUM_MASK);
        cursor = cursor + 4;  // 0x40145FD8..48
    }
    *reinterpret_cast<uint32_t*>(arg_output) = *reinterpret_cast<uint32_t*>(cursor) & 0x7fff;  // 0x4014606C
    cursor += words << 2;

    {  // scan to the next header, set `words`, step past the header
        uint32_t word = *reinterpret_cast<uint32_t*>(cursor);
        while (((word >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) & ::kernel::gsp1::VIF_UNPACK) !=
               ::kernel::gsp1::VIF_UNPACK) {
            cursor += 4;
            word = *reinterpret_cast<uint32_t*>(cursor);
        }
        const uint32_t top = word >> ::kernel::gsp1::VIFCODE_CMD_SHIFT;
        const int32_t tableVal = *reinterpret_cast<const int32_t*>(tableBase + ((top & 3) << 2));
        words = ((tableVal *
                  static_cast<int32_t>(
                      ((top & ::kernel::gsp1::VIF_UNPACK_FORMAT_MASK) >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) + 1)) >>
                 5) *
                static_cast<int32_t>((word >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) & ::kernel::gsp1::VIFCODE_NUM_MASK);
        cursor = cursor + 4;  // 0x40146074..D8
    }
    *reinterpret_cast<uint32_t*>(resultPtr + 8) =  // 0x401460EC
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cursor));
    const uint64_t flags64 = *reinterpret_cast<uint64_t*>(arg_flags + 24);  // 0x401460F4 ld t1,24(a2)
    cursor += words << 2;

    if ((flags64 & 0x30) != 0) {  // 0x40146100
        {                         // scan to the next header, set `words`, step past the header
            uint32_t word = *reinterpret_cast<uint32_t*>(cursor);
            while (((word >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) & ::kernel::gsp1::VIF_UNPACK) !=
                   ::kernel::gsp1::VIF_UNPACK) {
                cursor += 4;
                word = *reinterpret_cast<uint32_t*>(cursor);
            }
            const uint32_t top = word >> ::kernel::gsp1::VIFCODE_CMD_SHIFT;
            const int32_t tableVal = *reinterpret_cast<const int32_t*>(tableBase + ((top & 3) << 2));
            words =
                ((tableVal *
                  static_cast<int32_t>(
                      ((top & ::kernel::gsp1::VIF_UNPACK_FORMAT_MASK) >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) + 1)) >>
                 5) *
                static_cast<int32_t>((word >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) & ::kernel::gsp1::VIFCODE_NUM_MASK);
            cursor = cursor + 4;
        }
        cursor += words << 2;
    }
    if (*reinterpret_cast<uint32_t*>(arg_flags + 28) != 0) {  // 0x40146194
        {  // scan to the next header, set `words`, step past the header
            uint32_t word = *reinterpret_cast<uint32_t*>(cursor);
            while (((word >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) & ::kernel::gsp1::VIF_UNPACK) !=
                   ::kernel::gsp1::VIF_UNPACK) {
                cursor += 4;
                word = *reinterpret_cast<uint32_t*>(cursor);
            }
            const uint32_t top = word >> ::kernel::gsp1::VIFCODE_CMD_SHIFT;
            const int32_t tableVal = *reinterpret_cast<const int32_t*>(tableBase + ((top & 3) << 2));
            words =
                ((tableVal *
                  static_cast<int32_t>(
                      ((top & ::kernel::gsp1::VIF_UNPACK_FORMAT_MASK) >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) + 1)) >>
                 5) *
                static_cast<int32_t>((word >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) & ::kernel::gsp1::VIFCODE_NUM_MASK);
            cursor = cursor + 4;
        }
        cursor += words << 2;
    }
    if (((flags64 >> 2) & 1) != 0) {  // 0x40146220 dsll 30 / dsra32
        {                             // scan to the next header, set `words`, step past the header
            uint32_t word = *reinterpret_cast<uint32_t*>(cursor);
            while (((word >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) & ::kernel::gsp1::VIF_UNPACK) !=
                   ::kernel::gsp1::VIF_UNPACK) {
                cursor += 4;
                word = *reinterpret_cast<uint32_t*>(cursor);
            }
            const uint32_t top = word >> ::kernel::gsp1::VIFCODE_CMD_SHIFT;
            const int32_t tableVal = *reinterpret_cast<const int32_t*>(tableBase + ((top & 3) << 2));
            words =
                ((tableVal *
                  static_cast<int32_t>(
                      ((top & ::kernel::gsp1::VIF_UNPACK_FORMAT_MASK) >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) + 1)) >>
                 5) *
                static_cast<int32_t>((word >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) & ::kernel::gsp1::VIFCODE_NUM_MASK);
            cursor = cursor + 4;
        }
        *reinterpret_cast<uint32_t*>(resultPtr + 0) =  // 0x401462AC
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cursor));
        cursor += words << 2;
    }
    const uint32_t sub = *reinterpret_cast<uint32_t*>(resultPtr + 12);  // 0x401462BC
    if ((*::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(static_cast<uintptr_t>(sub) + 24)) & 1) != 0) {
        {  // scan to the next header, set `words`, step past the header
            uint32_t word = *reinterpret_cast<uint32_t*>(cursor);
            while (((word >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) & ::kernel::gsp1::VIF_UNPACK) !=
                   ::kernel::gsp1::VIF_UNPACK) {
                cursor += 4;
                word = *reinterpret_cast<uint32_t*>(cursor);
            }
            const uint32_t top = word >> ::kernel::gsp1::VIFCODE_CMD_SHIFT;
            const int32_t tableVal = *reinterpret_cast<const int32_t*>(tableBase + ((top & 3) << 2));
            words =
                ((tableVal *
                  static_cast<int32_t>(
                      ((top & ::kernel::gsp1::VIF_UNPACK_FORMAT_MASK) >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) + 1)) >>
                 5) *
                static_cast<int32_t>((word >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) & ::kernel::gsp1::VIFCODE_NUM_MASK);
            cursor = cursor + 4;
        }
        *reinterpret_cast<uint32_t*>(resultPtr + 4) =  // 0x4014634C
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cursor));
        cursor += words << 2;
    }
    if (*reinterpret_cast<uint32_t*>(arg_flags + 28) >= 2 ||               // 0x4014635C
        ((*reinterpret_cast<uint64_t*>(arg_flags + 24) >> 5) & 1) != 0) {  // 0x4014636C dsll 27 / dsra32
        {  // scan to the next header, set `words`, step past the header
            uint32_t word = *reinterpret_cast<uint32_t*>(cursor);
            while (((word >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) & ::kernel::gsp1::VIF_UNPACK) !=
                   ::kernel::gsp1::VIF_UNPACK) {
                cursor += 4;
                word = *reinterpret_cast<uint32_t*>(cursor);
            }
            const uint32_t top = word >> ::kernel::gsp1::VIFCODE_CMD_SHIFT;
            const int32_t tableVal = *reinterpret_cast<const int32_t*>(tableBase + ((top & 3) << 2));
            words =
                ((tableVal *
                  static_cast<int32_t>(
                      ((top & ::kernel::gsp1::VIF_UNPACK_FORMAT_MASK) >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) + 1)) >>
                 5) *
                static_cast<int32_t>((word >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) & ::kernel::gsp1::VIFCODE_NUM_MASK);
            cursor = cursor + 4;
        }
        cursor += words << 2;
    }
    return cursor;  // 0x40146410
}

}  // namespace gamecore
