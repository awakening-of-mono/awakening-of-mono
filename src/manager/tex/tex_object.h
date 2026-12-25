#pragma once

#include <cstdint>
#include "nto_header_struct.h"

extern "C" int32_t texObjListHead;

namespace manager {
int32_t strcmp(const char* a, const char* b);  // boot ELF strcmp; host body link/bridges/manager_to_kernel.h

// Exact port of texGetSize (PREVIEW MANAGER 0x4022c750):
// UPGRADED: mods -- texGetSize is hookable
inline void texGetSize(int texPtr, int* outWidth, int* outHeight) {
    AOM_MOD_HOOK(texGetSize, texPtr, outWidth, outHeight);
    // 4007c750 `lw a3,32(a0)` then `beq a3,zero` -- 4 bytes, and NULL-TESTED.
    const uint32_t header =
        ::kernel::ps2mem::ps2ptr<::manager::TexObject>(static_cast<std::uint32_t>(texPtr))->ntoHeader;
    if (header == 0) {
        *outWidth = 0;
        *outHeight = 0;
    } else if (*::kernel::ps2mem::ps2ptr<int32_t>(header) == 0x324f544e) {  // "NTO2" magic
        const ::manager::NtoHeader* const nto = ::kernel::ps2mem::ps2ptr<::manager::NtoHeader>(header);
        *outWidth = 1 << (nto->log2WidthBits & ::manager::kNtoFormatLog2SizeMask);
        *outHeight = 1 << ((static_cast<int32_t>(nto->format) >> ::manager::kNtoFormatLog2HeightShift) &
                           ::manager::kNtoFormatLog2SizeMask);
    }
}

// Exact port of texDelete (PREVIEW MANAGER 0x4022CBF0)
// UPGRADED: mods -- texDelete is hookable
inline void texDelete(void* texObj) {
    AOM_MOD_HOOK(texDelete, texObj);
    if (texObj == nullptr)
        return;  // 4022cbf0 beq a0,zero

    const int32_t texResource = static_cast<int32_t>(static_cast<::manager::TexObject*>(texObj)->ntoHeader);

    const int32_t node =
        static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::NtoHeader>(static_cast<std::uint32_t>(texResource))->clutRecord) +
        0x30;
    int32_t* const nodeP = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(node));

    int32_t& listHead = texObjListHead;

    const int32_t next = nodeP[3];                                                         // 4022cc10 lw a0,12(v1)
    if (listHead == node) {                                                                // 4022cc0c bne v0,v1
        if (next != 0) {                                                                   // 4022cc14 beql a0,zero
            ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(next))[2] = nodeP[2];  // 4022cc20
        }
        listHead = next;  // 4022cc18 / 4022cc2c sw a0,0(a1)
    } else {
        const int32_t prev = nodeP[2];                                                 // 4022cc34/38 lw a0,8(v1)
        if (next != 0) {                                                               // 4022cc30 beql a0,zero
            ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(next))[2] = prev;  // 4022cc3c
        }
        if (prev != 0) {                                                                   // 4022cc44 beql a0,zero
            ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(prev))[3] = nodeP[3];  // 4022cc50
        }
    }
    nodeP[0] = 0;  // 4022cc48 / 4022cc54 sw zero,0(v1)
}

// Exact port of texName (PREVIEW MANAGER 0x4022C680)
// UPGRADED: mods -- texName is hookable
inline char* texName(uint8_t* texObj) {
    AOM_MOD_HOOK(texName, texObj);
    const uint32_t header = reinterpret_cast<const ::manager::TexObject*>(texObj)->ntoHeader;
    const ::manager::NtoHeader* const nto = ::kernel::ps2mem::ps2ptr<::manager::NtoHeader>(header);
    uint32_t format = nto->format & ::manager::kNtoFormatPsmMask;
    uint32_t nameBaseOffset = static_cast<uint32_t>(nto->clutOffset);

    uint32_t formatOffset = 0;  // daddu a1,zero,zero (delay slot)
    if (format - 19u < 26u) {   // sltiu v1,v0,26
        switch (format) {
        case ::manager::kGsPsmT8:
        case ::manager::kGsPsmT8H:  // table -> 0x4022c6b8
            formatOffset = 1024;
            break;
        case ::manager::kGsPsmT4:
        case ::manager::kGsPsmT4HL:
        case ::manager::kGsPsmT4HH:  // table -> 0x4022c6c0
            formatOffset = 64;
            break;
        default:  // table -> 0x4022c6c4
            break;
        }
    }

    return ::kernel::ps2mem::ps2ptr<char>(header + nameBaseOffset + formatOffset);
}

// Exact port of texGetCSM1Idx (PREVIEW MANAGER 0x4022C6D8)
// UPGRADED: mods -- texGetCSM1Idx is hookable
inline uint8_t texGetCSM1Idx(int index) {
    AOM_MOD_HOOK(texGetCSM1Idx, index);
    static const uint8_t csm1IdxTable[256] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x08, 0x09,
        0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23,
        0x24, 0x25, 0x26, 0x27, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d,
        0x2e, 0x2f, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47,
        0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f, 0x58, 0x59,
        0x5a, 0x5b, 0x5c, 0x5d, 0x5e, 0x5f, 0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x70, 0x71, 0x72, 0x73,
        0x74, 0x75, 0x76, 0x77, 0x68, 0x69, 0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f, 0x78, 0x79, 0x7a, 0x7b, 0x7c, 0x7d,
        0x7e, 0x7f, 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x90, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97,
        0x88, 0x89, 0x8a, 0x8b, 0x8c, 0x8d, 0x8e, 0x8f, 0x98, 0x99, 0x9a, 0x9b, 0x9c, 0x9d, 0x9e, 0x9f, 0xa0, 0xa1,
        0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xb0, 0xb1, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xa8, 0xa9, 0xaa, 0xab,
        0xac, 0xad, 0xae, 0xaf, 0xb8, 0xb9, 0xba, 0xbb, 0xbc, 0xbd, 0xbe, 0xbf, 0xc0, 0xc1, 0xc2, 0xc3, 0xc4, 0xc5,
        0xc6, 0xc7, 0xd0, 0xd1, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xc8, 0xc9, 0xca, 0xcb, 0xcc, 0xcd, 0xce, 0xcf,
        0xd8, 0xd9, 0xda, 0xdb, 0xdc, 0xdd, 0xde, 0xdf, 0xe0, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xf0, 0xf1,
        0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xe8, 0xe9, 0xea, 0xeb, 0xec, 0xed, 0xee, 0xef, 0xf8, 0xf9, 0xfa, 0xfb,
        0xfc, 0xfd, 0xfe, 0xff,
    };
    return csm1IdxTable[static_cast<uint8_t>(index)];
}

// Exact port of texGetTexTBPSize (PREVIEW MANAGER 0x4022C718)
// UPGRADED: mods -- texGetTexTBPSize is hookable
// The PSM table at 0x4030FD60 is 12-byte records read unbounded; its last word is PSM 0x3A's
// shift (0x40310018), so PSMs 0x3B..0x3F read the texTrans / zfog cells that follow it.
inline int texGetTexTBPSize(int width, int height, int format) {
    AOM_MOD_HOOK(texGetTexTBPSize, width, height, format);
    const int shift =
        static_cast<int32_t>(::texPsmInfoTable()[static_cast<uint32_t>(format)].pixelShift) + 6;  // 4022c734/38
    const int result = (width * height) >> (shift & 0x1f);  // 4022c71c / 4022c73c srav
    return result > 0 ? result : 1;                         // 4022c740/48 slti + movz
}

// Exact port of texGetTextureModuleGroup (PREVIEW MANAGER 0x4022cae8), 3 insns:
// UPGRADED: mods -- texGetTextureModuleGroup is hookable
inline int texGetTextureModuleGroup() {
    AOM_MOD_HOOK(texGetTextureModuleGroup);
    return cell::manager::texModuleGroup;
}

// Exact port of texGetWorkSize (PREVIEW MANAGER 0x4022CAF8)
// UPGRADED: mods -- texGetWorkSize is hookable
inline int texGetWorkSize(uint8_t* texObj) {
    AOM_MOD_HOOK(texGetWorkSize, texObj);
    if (!texObj)
        return 0;  // beq a0,zero + daddu v0,zero,zero

    uint32_t format = reinterpret_cast<const ::manager::NtoHeader*>(texObj)->format & ::manager::kNtoFormatPsmMask;
    int extraSize = 0;  // daddu v1,zero,zero (delay slot)

    if (format - 19u < 26u) {  // sltiu v1,v0,26
        switch (format) {
        case ::manager::kGsPsmT8:
        case ::manager::kGsPsmT8H:  // table -> 0x4022cb30
            extraSize = 1024;
            break;
        case ::manager::kGsPsmT4:
        case ::manager::kGsPsmT4HL:
        case ::manager::kGsPsmT4HH:  // table -> 0x4022cb38
            extraSize = 64;
            break;
        default:  // table -> 0x4022cb40
            break;
        }
    }

    return extraSize * 3 + 280;  // sll/addu/addiu 0x118
}

// Exact port of texSearchMopByName (PREVIEW MANAGER 0x4022CD88)
// UPGRADED: mods -- texSearchMopByName is hookable
inline void* texSearchMopByName(const char* name) {
    AOM_MOD_HOOK(texSearchMopByName, name);
    uint32_t listHead = static_cast<uint32_t>(::texObjListHead);  // 4007cd94 `lw s0,-684(v0)`
    void* result = nullptr;

    while (listHead != 0) {
        const int* const listNode = ::kernel::ps2mem::ps2ptr<int>(listHead);
        int* mopData = ::kernel::ps2mem::ps2ptr<int>(static_cast<uint32_t>(listNode[1]));  // 4007cdb4 `lw v0,4(s0)`
        ::manager::TexObject* const texResource = ::kernel::ps2mem::ps2ptr<::manager::TexObject>(
            static_cast<uint32_t>(mopData[10]));                                 // 4007cdb8 `lw s1,40(v0)`
        int* texHeader = ::kernel::ps2mem::ps2ptr<int>(texResource->ntoHeader);  // 4007cdbc `lw a2,32(s1)`

        int formatFlags = texHeader[7] & ::manager::kNtoFormatPsmMask;  // +0x1c
        int nameOffset = 0;
        switch (formatFlags) {
        case ::manager::kGsPsmT8:
        case ::manager::kGsPsmT8H:
            nameOffset = 0x400;
            break;
        case ::manager::kGsPsmT4:
        case ::manager::kGsPsmT4HL:
        case ::manager::kGsPsmT4HH:
            nameOffset = 0x40;
            break;
        }

        char* texName = reinterpret_cast<char*>(texHeader) + texHeader[6] + nameOffset;  // +0x18
        int cmpResult = static_cast<int>(::manager::strcmp(name, texName));              // 4007ce08 jal strcmp
        if (cmpResult == 0) {
            result = texResource;
            break;
        }
        listHead = static_cast<uint32_t>(listNode[3]);  // 4007ce14 `lw s0,12(s0)`
    }
    return result;
}

}  // namespace manager
