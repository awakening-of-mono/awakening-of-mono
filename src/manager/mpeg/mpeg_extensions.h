#pragma once

#include <cstdint>

#include "../video/mpeg_backend.h"  // _sceMpegError
#include "mpeg_next_bit.h"          // _sceMpegNextBit (0x402EE268)

namespace manager {

// Exact port of mpegSequenceExtension (RETAIL MANAGER 0x402FD2B8)
// Name invented: not in the binary
// UPGRADED: mods -- mpegSequenceExtension is hookable
inline void mpegSequenceExtension(std::uint8_t* mpegObj) {
    AOM_MOD_HOOK(mpegSequenceExtension, mpegObj);
    const std::int32_t objAddr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(mpegObj));

    *reinterpret_cast<std::int32_t*>(mpegObj + 2136) = 1;                                           // 402EFFC4
    ::kernel::ipu::mmioWrite32(0x10002010u, ::kernel::ipu::mmioRead32(0x10002010u) & 0xFF7FFFFFu);  // MP1 off

    const std::int32_t ext = _sceMpegNextBit(mpegObj, 28);  // 402EFFD0/C0
    const std::int32_t bitRateExt = (ext >> 1) & 0x0FFF;    // 402EFFDC/E4  s5
    const std::int32_t chromaFmt = (ext >> 17) & 3;         // 402EFFE0/E8
    const std::int32_t vertExt = (ext >> 13) & 3;           // 402EFFEC/F4  s4
    const std::int32_t horizExt = (ext >> 15) & 3;          // 402EFFF0/F8  s3

    *reinterpret_cast<std::int32_t*>(mpegObj + 336) = chromaFmt;  // 402F0000, delay slot
    if (chromaFmt != 1) {                                         // 402EFFFC
        _sceMpegError(objAddr, static_cast<std::int32_t>(cell::manager::mpegErrChromaFormat));  // 402F0004..0010
    }

    *reinterpret_cast<std::int32_t*>(mpegObj + 332) = (ext >> 19) & 1;  // 402F0014/1C/24
    const std::int32_t profileLevel = ext >> 20;                        // 402F002C, delay slot
    const std::int32_t vbvExt = _sceMpegNextBit(mpegObj, 16) >> 8;      // 402F0028/20, 402F0030

    if (profileLevel != 72 && profileLevel != 88 && profileLevel != 68) {
        // 402F0034..0048
        _sceMpegError(objAddr, static_cast<std::int32_t>(cell::manager::mpegErrProfileLevel));  // 402F004C..0058
    }

    // 402F005C..0090: the extension bits are merged into the four sequence-header fields, the
    // first two replacing their top bits and the second two adding into them.
    *reinterpret_cast<std::int32_t*>(mpegObj + 328) += vbvExt << 10;  // 402F0074/68/90/94
    *reinterpret_cast<std::int32_t*>(mpegObj + 308) =
        (horizExt << 12) | (*reinterpret_cast<std::int32_t*>(mpegObj + 308) & 0x0FFF);  // 402F005C/70/7C/84/98
    *reinterpret_cast<std::int32_t*>(mpegObj + 312) =
        (vertExt << 12) | (*reinterpret_cast<std::int32_t*>(mpegObj + 312) & 0x0FFF);  // 402F0064/78/80/88/9C
    *reinterpret_cast<std::int32_t*>(mpegObj + 324) += bitRateExt << 18;
    // 402F006C/60/8C/A0
}

// Exact port of mpegQuantMatrixExtension (RETAIL MANAGER 0x402FD3F8)
// Name invented: not in the binary
// UPGRADED: mods -- mpegQuantMatrixExtension is hookable
inline void mpegQuantMatrixExtension(std::uint8_t* mpegObj) {
    AOM_MOD_HOOK(mpegQuantMatrixExtension, mpegObj);
    const std::int32_t objAddr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(mpegObj));

    const std::int32_t loadIntra = _sceMpegNextBit(mpegObj, 1);    // 402F00D8/CC
    *reinterpret_cast<std::int32_t*>(mpegObj + 2128) = loadIntra;  // 402F00E4, delay slot
    if (loadIntra != 0) {                                          // 402F00E0
        ipuCheckDecodeReady(mpegObj);
        ::kernel::ipu::mmioWrite32(0x10002000u, 0x50000000u);  // SETIQ intra
        *reinterpret_cast<std::int32_t*>(mpegObj + 2092) = static_cast<std::int32_t>(0x50000000u);
        *reinterpret_cast<std::int32_t*>(mpegObj + 2088) = 1;  // 402F0110, delay slot
        ipuCheckDecodeReady(mpegObj);                       // 402F010C
    }

    const std::int32_t loadNonIntra = _sceMpegNextBit(mpegObj, 1);    // 402F0118/11C
    *reinterpret_cast<std::int32_t*>(mpegObj + 2132) = loadNonIntra;  // 402F0124, delay slot
    if (loadNonIntra != 0) {                                          // 402F0120
        ipuCheckDecodeReady(mpegObj);
        ::kernel::ipu::mmioWrite32(0x10002000u, 0x58000000u);  // SETIQ non-intra
        *reinterpret_cast<std::int32_t*>(mpegObj + 2092) = static_cast<std::int32_t>(0x50000000u);
        *reinterpret_cast<std::int32_t*>(mpegObj + 2088) = 1;  // 402F0154, delay slot
        ipuCheckDecodeReady(mpegObj);                       // 402F0150
    }

    if (_sceMpegNextBit(mpegObj, 1) != 0) {  // 402F015C/0164
        _sceMpegError(objAddr, static_cast<std::int32_t>(cell::manager::mpegErrChromaIntraQuant));  // 402F0170/0174
    }
    if (_sceMpegNextBit(mpegObj, 1) != 0) {  // 402F017C/0184
        _sceMpegError(objAddr,
                      static_cast<std::int32_t>(cell::manager::mpegErrChromaNonIntraQuant));  // 402F019C, tail call
    }
}

// Exact port of mpegSeqScalableNotImpl (RETAIL MANAGER 0x402FD4E0)
// Name invented: not in the binary
// UPGRADED: mods -- mpegSeqScalableNotImpl is hookable
inline void mpegSeqScalableNotImpl(std::uint8_t* mpegObj) {
    AOM_MOD_HOOK(mpegSeqScalableNotImpl, mpegObj);
    _sceMpegError(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(mpegObj)),
                  static_cast<std::int32_t>(cell::manager::mpegErrSeqScalableExt));
}

// Exact port of mpegExtensionUnknown (RETAIL MANAGER 0x402FD4F0)
// Name invented: not in the binary
// UPGRADED: mods -- mpegExtensionUnknown is hookable
// 3 words + a pad -- the RESERVED identifiers, table indices 0 AND 6 (the only address the table names twice).
// Same three-instruction tail-call shape as 0x402F01B0 above, with a1 from the LO16 at
// 0x402F01C8 (addend 0x69F0) -> truetarget 0x4031B130, where the bytes read "Unknown Extension".
inline void mpegExtensionUnknown(std::uint8_t* mpegObj) {
    AOM_MOD_HOOK(mpegExtensionUnknown, mpegObj);
    _sceMpegError(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(mpegObj)),
                  static_cast<std::int32_t>(cell::manager::mpegErrUnknownExtension));
}

// Exact port of mpegPicSpatialScalableNotImpl (RETAIL MANAGER 0x402FD6E8)
// Name invented: not in the binary
// UPGRADED: mods -- mpegPicSpatialScalableNotImpl is hookable
// 3 words + a pad -- picture_spatial_scalable_extension, table index 9. Same tail-call shape; LO16 at
// 0x402F03C0 (addend 0x6A08) -> truetarget 0x4031B148, where the bytes read
// "_pictureSpatialScalableExtension is not supported".
inline void mpegPicSpatialScalableNotImpl(std::uint8_t* mpegObj) {
    AOM_MOD_HOOK(mpegPicSpatialScalableNotImpl, mpegObj);
    _sceMpegError(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(mpegObj)),
                  static_cast<std::int32_t>(cell::manager::mpegErrSpatialScalableExt));
}

// Exact port of mpegPicTemporalScalableNotImpl (RETAIL MANAGER 0x402FD6F8)
// Name invented: not in the binary
// UPGRADED: mods -- mpegPicTemporalScalableNotImpl is hookable
// 3 words + a pad -- picture_temporal_scalable_extension, table index 10. Same tail-call shape; LO16 at
// 0x402F03D0 (addend 0x6A40) -> truetarget 0x4031B180, where the bytes read
// "_pictureTemporalScalableExtension is not supported".
inline void mpegPicTemporalScalableNotImpl(std::uint8_t* mpegObj) {
    AOM_MOD_HOOK(mpegPicTemporalScalableNotImpl, mpegObj);
    _sceMpegError(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(mpegObj)),
                  static_cast<std::int32_t>(cell::manager::mpegErrTemporalScalableExt));
}

// Exact port of mpegPictureCodingExtension (RETAIL MANAGER 0x402FD500)
// Name invented: not in the binary
// UPGRADED: mods -- mpegPictureCodingExtension is hookable
inline void mpegPictureCodingExtension(std::uint8_t* mpegObj) {
    AOM_MOD_HOOK(mpegPictureCodingExtension, mpegObj);
    *reinterpret_cast<std::int32_t*>(mpegObj + 372) = _sceMpegNextBit(mpegObj, 4);  // 402F01E0/E8
    *reinterpret_cast<std::int32_t*>(mpegObj + 376) = _sceMpegNextBit(mpegObj, 4);  // 402F01F0/F8
    *reinterpret_cast<std::int32_t*>(mpegObj + 380) = _sceMpegNextBit(mpegObj, 4);  // 402F0200/08
    *reinterpret_cast<std::int32_t*>(mpegObj + 384) = _sceMpegNextBit(mpegObj, 4);  // 402F0210/18

    const std::uint32_t intraDcPrecision = static_cast<std::uint32_t>(_sceMpegNextBit(mpegObj, 2));
    ::kernel::ipu::mmioWrite32(0x10002010u,
                               (::kernel::ipu::mmioRead32(0x10002010u) & 0xFFFCFFFFu) | (intraDcPrecision << 16));

    const std::int32_t pictureStructure = _sceMpegNextBit(mpegObj, 2);       // 402F0250/58
    *reinterpret_cast<std::int32_t*>(mpegObj + 388) = pictureStructure;      // 402F0264
    if (*reinterpret_cast<std::int32_t*>(mpegObj + 232) == 0) {              // 402F025C/60
        *reinterpret_cast<std::int32_t*>(mpegObj + 232) = pictureStructure;  // 402F0268
    }

    *reinterpret_cast<std::int32_t*>(mpegObj + 392) = _sceMpegNextBit(mpegObj, 1);  // 402F0270/78
    *reinterpret_cast<std::int32_t*>(mpegObj + 396) = _sceMpegNextBit(mpegObj, 1);  // 402F0280/88
    *reinterpret_cast<std::int32_t*>(mpegObj + 400) = _sceMpegNextBit(mpegObj, 1);  // 402F0290/98

    const std::uint32_t qScaleType = static_cast<std::uint32_t>(_sceMpegNextBit(mpegObj, 1));
    ::kernel::ipu::mmioWrite32(0x10002010u,
                               (::kernel::ipu::mmioRead32(0x10002010u) & 0xFFBFFFFFu) | (qScaleType << 22));
    const std::uint32_t intraVlcFormat = static_cast<std::uint32_t>(_sceMpegNextBit(mpegObj, 1));
    ::kernel::ipu::mmioWrite32(0x10002010u,
                               (::kernel::ipu::mmioRead32(0x10002010u) & 0xFFDFFFFFu) | (intraVlcFormat << 21));
    const std::uint32_t alternateScan = static_cast<std::uint32_t>(_sceMpegNextBit(mpegObj, 1));
    ::kernel::ipu::mmioWrite32(0x10002010u,
                               (::kernel::ipu::mmioRead32(0x10002010u) & 0xFFEFFFFFu) | (alternateScan << 20));

    *reinterpret_cast<std::int32_t*>(mpegObj + 404) = _sceMpegNextBit(mpegObj, 1);  // 402F0330/38
    _sceMpegNextBit(mpegObj, 1);                                                    // 402F0340
    *reinterpret_cast<std::int32_t*>(mpegObj + 408) = _sceMpegNextBit(mpegObj, 1);  // 402F034C/54

    if (_sceMpegNextBit(mpegObj, 1) != 0) {  // 402F035C/64
        _sceMpegNextBit(mpegObj, 1);         // 402F036C
        _sceMpegNextBit(mpegObj, 3);         // 402F0378
        _sceMpegNextBit(mpegObj, 1);         // 402F0384
        _sceMpegNextBit(mpegObj, 7);         // 402F0390
        _sceMpegNextBit(mpegObj, 8);         // 402F039C
    }
}

// Exact port of mpegSequenceDisplayExtension (PREVIEW MANAGER 0x402F0798)
// Name invented: not in the binary
// UPGRADED: mods -- mpegSequenceDisplayExtension is hookable
inline void mpegSequenceDisplayExtension(std::uint8_t* mpegObj) {
    AOM_MOD_HOOK(mpegSequenceDisplayExtension, mpegObj);
    _sceMpegNextBit(mpegObj, 3);                                                        // 402F07A8
    if (_sceMpegNextBit(mpegObj, 1) != 0) {                                             // 402F07B4/BC
        _sceMpegNextBit(mpegObj, 8);                                                    // 402F07C4
        _sceMpegNextBit(mpegObj, 8);                                                    // 402F07D0
        *reinterpret_cast<std::int32_t*>(mpegObj + 340) = _sceMpegNextBit(mpegObj, 8);  // 402F07DC/E4
    }
    *reinterpret_cast<std::int32_t*>(mpegObj + 344) = _sceMpegNextBit(mpegObj, 14);  // 402F07EC/F4
    _sceMpegNextBit(mpegObj, 1);                                                     // 402F07FC
    *reinterpret_cast<std::int32_t*>(mpegObj + 348) = _sceMpegNextBit(mpegObj, 14);  // 402F0808/10
}

// Exact port of mpegCopyrightExtension (PREVIEW MANAGER 0x402F0828)
// Name invented: not in the binary
// UPGRADED: mods -- mpegCopyrightExtension is hookable
inline void mpegCopyrightExtension(std::uint8_t* mpegObj) {
    AOM_MOD_HOOK(mpegCopyrightExtension, mpegObj);
    _sceMpegNextBit(mpegObj, 1);   // 402F0838
    _sceMpegNextBit(mpegObj, 8);   // 402F0844
    _sceMpegNextBit(mpegObj, 1);   // 402F0850
    _sceMpegNextBit(mpegObj, 7);   // 402F085C
    _sceMpegNextBit(mpegObj, 1);   // 402F0868
    _sceMpegNextBit(mpegObj, 20);  // 402F0874
    _sceMpegNextBit(mpegObj, 1);   // 402F0880
    _sceMpegNextBit(mpegObj, 22);  // 402F088C
    _sceMpegNextBit(mpegObj, 1);   // 402F0898
    _sceMpegNextBit(mpegObj, 22);  // 402F08A4
}

// Exact port of mpegPictureDisplayExtension (PREVIEW MANAGER 0x402F08C0)
// Name invented: not in the binary
// UPGRADED: mods -- mpegPictureDisplayExtension is hookable
inline void mpegPictureDisplayExtension(std::uint8_t* mpegObj) {
    AOM_MOD_HOOK(mpegPictureDisplayExtension, mpegObj);
    std::int32_t count;
    if (*reinterpret_cast<std::int32_t*>(mpegObj + 332) != 0) {      // 402F08E4/E8
        if (*reinterpret_cast<std::int32_t*>(mpegObj + 404) != 0) {  // 402F08F0/F4
            count = (*reinterpret_cast<std::int32_t*>(mpegObj + 392) != 0) ? 3 : 2;
            // 402F08F8/FC/0900/0908
        } else {
            count = 1;  // 402F091C
        }
    } else {
        const std::int32_t pictureStructure = *reinterpret_cast<std::int32_t*>(mpegObj + 388);  // 402F08EC, likely-slot
        if (pictureStructure == 3) {                                                            // 402F0910
            // 402F0924 `movn s3,v1,v0` -- s3 takes pictureStructure, which is 3 on this arm.
            count =
                (*reinterpret_cast<std::int32_t*>(mpegObj + 404) != 0) ? pictureStructure : 2;  // 402F0914/0920/0924
        } else {
            count = 1;  // 402F091C
        }
    }

    if (count > 0) {         // 402F0928 blez, SIGNED
        std::int32_t i = 0;  // 402F092C
        do {
            *reinterpret_cast<std::int32_t*>(mpegObj + 412 + i * 4) =
                _sceMpegNextBit(mpegObj, 16);  // 402F0930/0940/094C/0954
            _sceMpegNextBit(mpegObj, 1);       // 402F0958
            *reinterpret_cast<std::int32_t*>(mpegObj + 424 + i * 4) =
                _sceMpegNextBit(mpegObj, 16);  // 402F0934/0968/0970/0978
            _sceMpegNextBit(mpegObj, 1);       // 402F097C
            ++i;                               // 402F0960
        } while (i < count);  // 402F0984/0988
    }
}

}  // namespace manager
