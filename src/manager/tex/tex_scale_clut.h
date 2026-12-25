#pragma once

#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"
#include "nto_header_struct.h"

// texScaleClut canonically in tex.h as a 2-arg void function.
extern "C" void texScaleClut(uint8_t* texObj, const float rgbaScale[4]);

namespace manager {

// Exact port of texScaleClutAlphaByName (PREVIEW MANAGER 0x4022C350)
// UPGRADED: mods -- texScaleClutAlphaByName is hookable
inline void texScaleClutAlphaByName(const char* name, float scale) {
    AOM_MOD_HOOK(texScaleClutAlphaByName, name, scale);
    using ::kernel::ps2mem::ps2ptr;
    int32_t node = ::texObjListHead;   // 4007c354/5c lw s0,-684(v0)
    const TexObject* match = nullptr;  // 4007c364 daddu s2,zero,zero

    while (node != 0) {  // 4007c37c beq / 4007c3ec bnel
        const TexListNode* const link = ps2ptr<const TexListNode>(static_cast<uint32_t>(node));
        const TexClutRecord* const entry = ps2ptr<const TexClutRecord>(link->clutRecord);  // 4007c384/f0 lw v0,4(s0)
        const TexObject* const cand = ps2ptr<const TexObject>(entry->texObject);           // 4007c388 lw s1,40(v0)
        const NtoHeader* const hdr = ps2ptr<const NtoHeader>(cand->ntoHeader);             // 4007c38c lw a2,32(s1)

        uint32_t format = hdr->format & ::manager::kNtoFormatPsmMask;  // 4007c390/94
        int32_t clutBytes = 0;                                         // 4007c3a4 daddu a3,zero,zero
        if (format - 19u < 26u) {                                      // 4007c398/9c/a0
            switch (format) {
            case ::manager::kGsPsmT8:
            case ::manager::kGsPsmT8H:
                clutBytes = 1024;  // 4007c3c4 addiu a3,zero,1024
                break;
            case ::manager::kGsPsmT4:
            case ::manager::kGsPsmT4HL:
            case ::manager::kGsPsmT4HH:
                clutBytes = 64;  // 4007c3c8 addiu a3,zero,64
                break;
            default:
                clutBytes = 0;  // 4007c3cc (table default arm)
                break;
            }
        }

        const char* candName = reinterpret_cast<const char*>(hdr) + hdr->clutOffset + clutBytes;
        if (::manager::strcmp(name, candName) == 0) {  // 4007c3d8 jal strcmp
            match = cand;                              // 4007c3e4 daddu s2,s1,zero
            break;                                     // 4007c3e0 beql
        }
        node = static_cast<int32_t>(link->next);  // 4007c3e8 lw s0,12(s0)
    }

    if (match == nullptr) {  // 4007c3f4 beql s2,zero
        return;
    }

    const NtoHeader* const hdr = ps2ptr<const NtoHeader>(match->ntoHeader);  // 4007c3fc lw v1,32(s2)
    uint32_t format = hdr->format & ::manager::kNtoFormatPsmMask;            // 4007c404/0c
    const uint8_t* srcClut = reinterpret_cast<const uint8_t*>(hdr) + hdr->clutOffset;
    // 4007c410/24 addu t0,v1,a1
    uint8_t* dstClut = ps2ptr<uint8_t>(ps2ptr<const TexClutRecord>(hdr->clutRecord)->clutBuffers[0]);
    // 4007c408/18 lw t1,64(a0)

    int32_t entryCount = 0;    // 4007c400 daddu a3,zero,zero
    if (format - 19u < 26u) {  // 4007c414/1c/20
        switch (format) {
        case ::manager::kGsPsmT8:
        case ::manager::kGsPsmT8H:
            entryCount = 256;  // 4007c444 addiu a3,zero,256
            break;
        case ::manager::kGsPsmT4:
        case ::manager::kGsPsmT4HL:
        case ::manager::kGsPsmT4HH:
            entryCount = 16;  // 4007c448 addiu a3,zero,16
            break;
        default:
            entryCount = 0;  // 4007c44c (table default arm)
            break;
        }
    }
    if (entryCount == 0) {  // 4007c44c / 4007c454
        return;
    }

    for (int32_t i = 0; i < entryCount; ++i) {  // 4007c4a0/a4/a8
        const uint8_t* src = srcClut + i * 4;   // 4007c468 addu a0,v1,t0
        uint8_t* dst = dstClut + i * 4;         // 4007c46c addu a1,v1,t1

        // 4007c470..4007c480: lbu +3, cvt.s.w, mul.s by f20, cvt.w.s -> truncate toward zero.
        int32_t v = (int32_t)::vu0::ps2_fmul((float)src[3], scale);
        if (v >= 256) {     // 4007c488 slti / 4007c48c beql
            dst[3] = 0xff;  // 4007c490 sb t2(-1),3(a1)
        } else {
            if (v < 0) {  // 4007c494/98 slti + movn
                v = 0;
            }
            dst[3] = (uint8_t)v;  // 4007c49c sb v1,3(a1)
        }
    }
}

// Exact port of texScaleClutAlpha (PREVIEW MANAGER 0x4022ce48):
// UPGRADED: mods -- texScaleClutAlpha is hookable
inline void texScaleClutAlpha(uint8_t* texObj, float scale) {
    AOM_MOD_HOOK(texScaleClutAlpha, texObj, scale);
    using ::kernel::ps2mem::ps2ptr;
    const TexObject* const obj = reinterpret_cast<const TexObject*>(texObj);
    NtoHeader* const nto = ps2ptr<NtoHeader>(obj->ntoHeader);
    uint32_t format = (nto->format & ::manager::kNtoFormatPsmMask);
    uint8_t* srcClut = reinterpret_cast<uint8_t*>(nto) + static_cast<uint32_t>(nto->clutOffset);
    uint8_t* dstClut = ps2ptr<uint8_t>(ps2ptr<const TexClutRecord>(nto->clutRecord)->clutBuffers[0]);

    int entryCount = 0;
    uint32_t formatIndex = format - 0x13;
    if (formatIndex < 26) {
        // Jump table 0x40317050 (image 0x40167050): 0x13/0x1b -> 256 entries, 0x14/0x24/0x2c -> 16.
        switch (format) {
        case ::manager::kGsPsmT8:
        case ::manager::kGsPsmT8H:
            entryCount = 256;
            break;
        case ::manager::kGsPsmT4:
        case ::manager::kGsPsmT4HL:
        case ::manager::kGsPsmT4HH:
            entryCount = 16;
            break;
        }
    }

    if (entryCount == 0)
        return;

    for (int i = 0; i < entryCount; i++) {
        uint8_t alpha = srcClut[i * 4 + 3];
        float scaled = ::vu0::ps2_fmul((float)alpha, scale);
        int result = (int)scaled;
        if (result >= 256)
            result = 255;
        if (result < 0)
            result = 0;
        dstClut[i * 4 + 3] = (uint8_t)result;
    }
}

// Exact port of texScaleClutByName (PREVIEW MANAGER 0x4022CF08)
inline void texScaleClutByName(const char* name, const float rgbaScale[4]) {
    using ::kernel::ps2mem::ps2ptr;
    int node = ::texObjListHead;
    TexObject* found = nullptr;

    if (node == 0)
        return;

    while (node != 0) {
        const TexListNode* const link = ps2ptr<const TexListNode>(static_cast<uint32_t>(node));
        const TexClutRecord* const clutRec = ps2ptr<const TexClutRecord>(link->clutRecord);
        TexObject* const texObj = ps2ptr<TexObject>(clutRec->texObject);
        const NtoHeader* const ntoHdr = ps2ptr<const NtoHeader>(texObj->ntoHeader);
        uint32_t format = ntoHdr->format & ::manager::kNtoFormatPsmMask;

        int paletteBytes = 0;
        uint32_t formatIndex = format - 0x13;
        if (formatIndex < 26) {
            // Jump table at 0x403170c0
            switch (format) {
            case ::manager::kGsPsmT8:
            case ::manager::kGsPsmT8H:
                paletteBytes = 0x400;
                break;
            case ::manager::kGsPsmT4:
            case ::manager::kGsPsmT4HL:
            case ::manager::kGsPsmT4HH:
                paletteBytes = 0x40;
                break;
            }
        }

        int clutOfs = ntoHdr->clutOffset;
        const char* namePtr = reinterpret_cast<const char*>(ntoHdr) + clutOfs + paletteBytes;
        std::int32_t cmpResult = ::manager::strcmp(name, namePtr);

        if (cmpResult == 0) {
            found = texObj;
            break;
        }

        node = static_cast<int>(link->next);
    }

    if (found != nullptr) {
        texScaleClut(reinterpret_cast<uint8_t*>(found), rgbaScale);
    }
}

}  // namespace manager

// Exact port of texScaleClut (PREVIEW MANAGER 0x4022C4D0)
extern "C" inline void texScaleClut(uint8_t* texObj, const float rgbaScale[4]) {
    using ::kernel::ps2mem::ps2ptr;
    const ::manager::TexObject* const obj = reinterpret_cast<const ::manager::TexObject*>(texObj);
    const ::manager::NtoHeader* const hdr =
        ps2ptr<const ::manager::NtoHeader>(obj->ntoHeader);  // 4007c4d0 `lw v1,32(a0)`
    const uint32_t format = hdr->format & ::manager::kNtoFormatPsmMask;
    const uint8_t* srcClut = reinterpret_cast<const uint8_t*>(hdr) + static_cast<uint32_t>(hdr->clutOffset);
    uint8_t* dstClut =
        ps2ptr<uint8_t>(ps2ptr<const ::manager::TexClutRecord>(hdr->clutRecord)->clutBuffers[0]);  // 4007c4e4/f4 `lw`

    int32_t entryCount = 0;                    // 4007c4dc daddu t2,zero,zero
    const uint32_t tableIndex = format - 19u;  // 4007c4f0
    if (tableIndex < 26u) {                    // 4007c4f8/fc
        switch (format) {
        case ::manager::kGsPsmT8:
        case ::manager::kGsPsmT8H:
            entryCount = 256;
            break;  // 4007c520/24
        case ::manager::kGsPsmT4:
        case ::manager::kGsPsmT4HL:
        case ::manager::kGsPsmT4HH:
            entryCount = 16;
            break;  // 4007c528
        default:
            entryCount = 0;
            break;  // 4007c52c
        }
    }
    if (entryCount == 0) {  // 4007c52c / 4007c534
        return;
    }

    for (int32_t i = 0; i < entryCount; ++i) {  // 4007c664/6c/70
        const uint8_t* src = srcClut + i * 4;   // 4007c544 addu a0,a1,t3
        uint8_t* dst = dstClut + i * 4;         // 4007c550 addu a2,a1,a3

        // 4007c54c..4007c5c4: all four products are computed FIRST, into sp+0x10..0x1C,
        // then shuffled down to sp+0..0xC by the ld/sd pairs before any store.  Each is
        // cvt.s.w -> mul.s -> cvt.w.s, i.e. an int32 TRUNCATED toward zero.
        int32_t scaled[4];
        for (int c = 0; c < 4; ++c) {
            scaled[c] = static_cast<int32_t>(::vu0::ps2_fmul(static_cast<float>(src[c]), rgbaScale[c]));
        }

        // 4007c5b8..4007c668: clamp and store.  `slti v1,a0,256` failing loads -1, and the
        // sb writes its low byte = 255; otherwise `movn a0,zero,(a0<0)` floors at 0 and the
        // sb writes the value's low byte, which for 0..255 is the value.
        for (int c = 0; c < 4; ++c) {
            int32_t v = scaled[c];
            if (v >= 256) {
                v = 255;
            } else if (v < 0) {
                v = 0;
            }
            dst[c] = static_cast<uint8_t>(v);
        }
    }
}

#include "../animation/animation.h"
