#pragma once
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

// Exact port of walkPackedBlocksVariant (PREVIEW GAMECORE 0x40146F20), unnamed FUN_40146f20
// Name invented: not in the binary
// UPGRADED: mods -- walkPackedBlocksVariant is hookable
inline std::uint32_t walkPackedBlocksVariant(std::uint32_t* out, std::uint32_t* countOut, std::uint32_t cursor,
                                             std::uint32_t layout) {
    AOM_MOD_HOOK(walkPackedBlocksVariant, out, countOut, cursor, layout);
    out[0] = 0;  // 40146f30
    out[2] = 0;  // 40146f38
    out[1] = 0;  // 40146f40

    std::uint32_t payload1;
    {  // one unpack block: scan to its header, take the payload address, advance past it
        while (((*::kernel::ps2mem::ps2ptr<std::uint32_t>(cursor) >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) &
                ::kernel::gsp1::VIF_UNPACK) != ::kernel::gsp1::VIF_UNPACK)
            cursor += 4u;
        const std::uint32_t hdr = *::kernel::ps2mem::ps2ptr<std::uint32_t>(cursor);
        const std::uint32_t top = hdr >> ::kernel::gsp1::VIFCODE_CMD_SHIFT;
        const std::int32_t bits =
            static_cast<std::int32_t>(vifUnpackBitsTableB()[top & ::kernel::gsp1::VIF_UNPACK_VNVL_MASK]);
        const std::int32_t words =
            ((bits *
              static_cast<std::int32_t>(
                  ((top & ::kernel::gsp1::VIF_UNPACK_FORMAT_MASK) >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) + 1u)) >>
             5) *
            static_cast<std::int32_t>((hdr >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) & ::kernel::gsp1::VIFCODE_NUM_MASK);
        payload1 = cursor + 4u;
        cursor = payload1 + (static_cast<std::uint32_t>(words) << 2);
    }
    const std::uint32_t first = payload1;
    *countOut = *::kernel::ps2mem::ps2ptr<std::uint32_t>(first) & 0x7FFFu;  // 40146fd4
    std::uint32_t payload2;
    {
        while (((*::kernel::ps2mem::ps2ptr<std::uint32_t>(cursor) >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) &
                ::kernel::gsp1::VIF_UNPACK) != ::kernel::gsp1::VIF_UNPACK)
            cursor += 4u;
        const std::uint32_t hdr = *::kernel::ps2mem::ps2ptr<std::uint32_t>(cursor);
        const std::uint32_t top = hdr >> ::kernel::gsp1::VIFCODE_CMD_SHIFT;
        const std::int32_t bits =
            static_cast<std::int32_t>(vifUnpackBitsTableB()[top & ::kernel::gsp1::VIF_UNPACK_VNVL_MASK]);
        const std::int32_t words =
            ((bits *
              static_cast<std::int32_t>(
                  ((top & ::kernel::gsp1::VIF_UNPACK_FORMAT_MASK) >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) + 1u)) >>
             5) *
            static_cast<std::int32_t>((hdr >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) & ::kernel::gsp1::VIFCODE_NUM_MASK);
        payload2 = cursor + 4u;
        cursor = payload2 + (static_cast<std::uint32_t>(words) << 2);
    }
    out[3] = payload2;                                                                     // 40147054
    const std::uint64_t flags = *::kernel::ps2mem::ps2ptr<std::uint64_t>(layout + 0x18u);  // 4014705c
    if ((flags & 0x30u) != 0) {
        std::uint32_t payload6;
        {
            while (((*::kernel::ps2mem::ps2ptr<std::uint32_t>(cursor) >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) &
                    ::kernel::gsp1::VIF_UNPACK) != ::kernel::gsp1::VIF_UNPACK)
                cursor += 4u;
            const std::uint32_t hdr = *::kernel::ps2mem::ps2ptr<std::uint32_t>(cursor);
            const std::uint32_t top = hdr >> ::kernel::gsp1::VIFCODE_CMD_SHIFT;
            const std::int32_t bits =
                static_cast<std::int32_t>(vifUnpackBitsTableB()[top & ::kernel::gsp1::VIF_UNPACK_VNVL_MASK]);
            const std::int32_t words =
                ((bits *
                  static_cast<std::int32_t>(
                      ((top & ::kernel::gsp1::VIF_UNPACK_FORMAT_MASK) >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) + 1u)) >>
                 5) *
                static_cast<std::int32_t>((hdr >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) &
                                          ::kernel::gsp1::VIFCODE_NUM_MASK);
            payload6 = cursor + 4u;
            cursor = payload6 + (static_cast<std::uint32_t>(words) << 2);
        }
        // 40147068
    }
    if (*::kernel::ps2mem::ps2ptr<std::uint32_t>(layout + 0x1Cu) != 0) {
        std::uint32_t payload3;
        {
            while (((*::kernel::ps2mem::ps2ptr<std::uint32_t>(cursor) >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) &
                    ::kernel::gsp1::VIF_UNPACK) != ::kernel::gsp1::VIF_UNPACK)
                cursor += 4u;
            const std::uint32_t hdr = *::kernel::ps2mem::ps2ptr<std::uint32_t>(cursor);
            const std::uint32_t top = hdr >> ::kernel::gsp1::VIFCODE_CMD_SHIFT;
            const std::int32_t bits =
                static_cast<std::int32_t>(vifUnpackBitsTableB()[top & ::kernel::gsp1::VIF_UNPACK_VNVL_MASK]);
            const std::int32_t words =
                ((bits *
                  static_cast<std::int32_t>(
                      ((top & ::kernel::gsp1::VIF_UNPACK_FORMAT_MASK) >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) + 1u)) >>
                 5) *
                static_cast<std::int32_t>((hdr >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) &
                                          ::kernel::gsp1::VIFCODE_NUM_MASK);
            payload3 = cursor + 4u;
            cursor = payload3 + (static_cast<std::uint32_t>(words) << 2);
        }
        out[2] = payload3;  // 401470fc / 4014717c
    }
    if (((flags >> 2) & 1u) != 0) {
        std::uint32_t payload4;
        {
            while (((*::kernel::ps2mem::ps2ptr<std::uint32_t>(cursor) >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) &
                    ::kernel::gsp1::VIF_UNPACK) != ::kernel::gsp1::VIF_UNPACK)
                cursor += 4u;
            const std::uint32_t hdr = *::kernel::ps2mem::ps2ptr<std::uint32_t>(cursor);
            const std::uint32_t top = hdr >> ::kernel::gsp1::VIFCODE_CMD_SHIFT;
            const std::int32_t bits =
                static_cast<std::int32_t>(vifUnpackBitsTableB()[top & ::kernel::gsp1::VIF_UNPACK_VNVL_MASK]);
            const std::int32_t words =
                ((bits *
                  static_cast<std::int32_t>(
                      ((top & ::kernel::gsp1::VIF_UNPACK_FORMAT_MASK) >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) + 1u)) >>
                 5) *
                static_cast<std::int32_t>((hdr >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) &
                                          ::kernel::gsp1::VIFCODE_NUM_MASK);
            payload4 = cursor + 4u;
            cursor = payload4 + (static_cast<std::uint32_t>(words) << 2);
        }
        out[1] = payload4;  // 40147190 / 4014721c
    }
    if ((*::kernel::ps2mem::ps2ptr<std::uint32_t>(out[4] + 0x18u) & 1u) != 0) {
        std::uint32_t payload5;
        {
            while (((*::kernel::ps2mem::ps2ptr<std::uint32_t>(cursor) >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) &
                    ::kernel::gsp1::VIF_UNPACK) != ::kernel::gsp1::VIF_UNPACK)
                cursor += 4u;
            const std::uint32_t hdr = *::kernel::ps2mem::ps2ptr<std::uint32_t>(cursor);
            const std::uint32_t top = hdr >> ::kernel::gsp1::VIFCODE_CMD_SHIFT;
            const std::int32_t bits =
                static_cast<std::int32_t>(vifUnpackBitsTableB()[top & ::kernel::gsp1::VIF_UNPACK_VNVL_MASK]);
            const std::int32_t words =
                ((bits *
                  static_cast<std::int32_t>(
                      ((top & ::kernel::gsp1::VIF_UNPACK_FORMAT_MASK) >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) + 1u)) >>
                 5) *
                static_cast<std::int32_t>((hdr >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) &
                                          ::kernel::gsp1::VIFCODE_NUM_MASK);
            payload5 = cursor + 4u;
            cursor = payload5 + (static_cast<std::uint32_t>(words) << 2);
        }
        out[0] = payload5;  // 4014722c / 401472bc
    }
    if (*::kernel::ps2mem::ps2ptr<std::uint32_t>(layout + 0x1Cu) >= 2u ||
        ((flags >> 5) & 1u) != 0) {  // 401472cc..401472ec
        std::uint32_t payload7;
        {
            while (((*::kernel::ps2mem::ps2ptr<std::uint32_t>(cursor) >> ::kernel::gsp1::VIFCODE_CMD_SHIFT) &
                    ::kernel::gsp1::VIF_UNPACK) != ::kernel::gsp1::VIF_UNPACK)
                cursor += 4u;
            const std::uint32_t hdr = *::kernel::ps2mem::ps2ptr<std::uint32_t>(cursor);
            const std::uint32_t top = hdr >> ::kernel::gsp1::VIFCODE_CMD_SHIFT;
            const std::int32_t bits =
                static_cast<std::int32_t>(vifUnpackBitsTableB()[top & ::kernel::gsp1::VIF_UNPACK_VNVL_MASK]);
            const std::int32_t words =
                ((bits *
                  static_cast<std::int32_t>(
                      ((top & ::kernel::gsp1::VIF_UNPACK_FORMAT_MASK) >> ::kernel::gsp1::VIF_UNPACK_VN_SHIFT) + 1u)) >>
                 5) *
                static_cast<std::int32_t>((hdr >> ::kernel::gsp1::VIFCODE_NUM_SHIFT) &
                                          ::kernel::gsp1::VIFCODE_NUM_MASK);
            payload7 = cursor + 4u;
            cursor = payload7 + (static_cast<std::uint32_t>(words) << 2);
        }
    }
    return cursor;  // 40147380
}
