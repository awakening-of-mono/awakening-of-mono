#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/kernel_decls.h"
#include "nto_header_struct.h"
#include "../../kernel/render/gs_psm.h"

namespace manager {

// Exact port of texNameRes (RETAIL MANAGER 0x4022FEF8)
// UPGRADED: mods -- texNameRes is hookable
inline intptr_t texNameRes(const NtoHeader* header) {
    AOM_MOD_HOOK(texNameRes, header);
    uint32_t psm = header->format & ::manager::kNtoFormatPsmMask;
    int32_t sw = static_cast<int32_t>(psm) - static_cast<int32_t>(::kernel::gslm::PSMT8);

    int32_t clutBytes = 0;                  // 4022ff0c delay slot: the default
    if (static_cast<uint32_t>(sw) < 26u) {  // 4022ff04 sltiu
        switch (sw) {
        case ::kernel::gslm::PSMT8 - ::kernel::gslm::PSMT8:   // 403268d0 -> 4022ff28
        case ::kernel::gslm::PSMT8H - ::kernel::gslm::PSMT8:  // 403268f0 -> 4022ff28
            clutBytes = 1024;
            break;
        case ::kernel::gslm::PSMT4 - ::kernel::gslm::PSMT8:    // 403268d4 -> 4022ff30
        case ::kernel::gslm::PSMT4HL - ::kernel::gslm::PSMT8:  // 40326914 -> 4022ff30
        case ::kernel::gslm::PSMT4HH - ::kernel::gslm::PSMT8:  // 40326934 -> 4022ff30
            clutBytes = 64;
            break;
        default:  // every other slot -> 4022ff34
            break;
        }
    }
    return reinterpret_cast<intptr_t>(header) + header->clutOffset + clutBytes;
}

// Exact port of texNameResErrorCheck (RETAIL MANAGER 0x40230930)
// UPGRADED: mods -- texNameResErrorCheck is hookable
inline intptr_t texNameResErrorCheck(const NtoHeader* header) {
    AOM_MOD_HOOK(texNameResErrorCheck, header);
    uint32_t psm = header->format & ::manager::kNtoFormatPsmMask;
    int32_t sw = static_cast<int32_t>(psm) - static_cast<int32_t>(::kernel::gslm::PSMT8);

    int32_t clutBytes = 0;                  // 40230944 delay slot of a PLAIN beq: always runs
    if (static_cast<uint32_t>(sw) < 26u) {  // 4023093c sltiu
        switch (sw) {
        case ::kernel::gslm::PSMT8 - ::kernel::gslm::PSMT8:   // 40326b00 -> 40230960
        case ::kernel::gslm::PSMT8H - ::kernel::gslm::PSMT8:  // 40326b20 -> 40230960
            clutBytes = 1024;
            break;
        case ::kernel::gslm::PSMT4 - ::kernel::gslm::PSMT8:    // 40326b04 -> 40230968
        case ::kernel::gslm::PSMT4HL - ::kernel::gslm::PSMT8:  // 40326b44 -> 40230968
        case ::kernel::gslm::PSMT4HH - ::kernel::gslm::PSMT8:  // 40326b64 -> 40230968
            clutBytes = 64;
            break;
        default:  // every other slot -> 4023096c
            break;
        }
    }
    return reinterpret_cast<intptr_t>(header) + header->clutOffset + clutBytes;
}

}  // namespace manager
