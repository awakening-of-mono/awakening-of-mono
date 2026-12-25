#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../render/vram_node_struct.h"
#include "nto_header_struct.h"
#include "tex_trans_request_struct.h"
#include "tex_trans_resolve_struct.h"

extern "C" float texLodScale;                             // 0x4030FD50, texInit / texReset
extern "C" void aom_texTransRequestHost(int32_t texObj);  // link_bridges.h

namespace manager {

// Exact port of texTransRequest (PREVIEW MANAGER 0x4022C7A8)
// UPGRADED: mods -- texTransRequest is hookable
inline void texTransRequest(int32_t texObj, int32_t flags, int32_t ctx) {
    AOM_MOD_HOOK(texTransRequest, texObj, flags, ctx);
    ::kernel::iosDlLockObj(texObj);                                                     // 4007c7c8
    const uint32_t node = static_cast<uint32_t>(::kernel::iosAllocPacketPtrPath1(32));  // 4007c7d0
    TexTransRequest* const req = ::kernel::ps2mem::ps2ptr<TexTransRequest>(node);
    req->kind = 0;                                                                     // 4007c7f8
    req->vramRequest = 0;                                                              // 4007c800
    req->texObjs[ctx] = static_cast<uint32_t>(texObj);                                 // 4007c804
    req->texObjs[ctx != 0 ? 0 : 1] = 0;                                                // 4007c80c (delay slot)
    const uint32_t pkt = static_cast<uint32_t>(::kernel::iosAllocPacketPtrPath1(32));  // 4007c808
    req->packet = pkt;                                                                 // 4007c810
    *::kernel::ps2mem::ps2ptr<uint64_t>(pkt + 0) = 0x60000000u;                        // 4007c820
    *::kernel::ps2mem::ps2ptr<uint64_t>(pkt + 16) = 0x60000000u;                       // 4007c824
    *::kernel::ps2mem::ps2ptr<int32_t>(pkt + 8) = 0;
    *::kernel::ps2mem::ps2ptr<int32_t>(pkt + 12) = 0;
    *::kernel::ps2mem::ps2ptr<int32_t>(pkt + 24) = 0;
    *::kernel::ps2mem::ps2ptr<int32_t>(pkt + 28) = 0;
    req->flags = flags;                                                  // 4007c840
    ::kernel::iosDlChainTailCurrent(static_cast<int32_t>(req->packet));  // 4007c844
    TexClutRecord* const rec = ::kernel::ps2mem::ps2ptr<TexClutRecord>(
        ::kernel::ps2mem::ps2ptr<NtoHeader>(
            ::kernel::ps2mem::ps2ptr<TexObject>(static_cast<uint32_t>(texObj))->ntoHeader)
            ->clutRecord);
    rec->pendingRequests += 1;                                                   // 4007c84c..60
    const uint32_t off = static_cast<uint32_t>(::kernel::iosDlGetLayer()) << 2;  // 4007c85c / 70
    req->next = 0;                                                               // 4007c868
    const uint32_t head = static_cast<uint32_t>(texSlotArrayACell()) + off;      // 4007c878
    if (*::kernel::ps2mem::ps2ptr<int32_t>(head) == 0)
        *::kernel::ps2mem::ps2ptr<int32_t>(head) = static_cast<int32_t>(node);                      // 4007c884 beql
    if (*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(texSlotArrayBCell()) + off) != 0)  // 4007c88c..98
        ::kernel::ps2mem::ps2ptr<TexTransRequest>(
            static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(texSlotArrayBCell()) + off)))
            ->next = node;
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(texSlotArrayBCell()) + off) =
        static_cast<int32_t>(node);   // 4007c8b0
    aom_texTransRequestHost(texObj);  // host: the layer's texture for the particle VU1 backend
}

// Exact port of texTransRequestMulti (PREVIEW MANAGER 0x4022C8D0)
// UPGRADED: mods -- texTransRequestMulti is hookable
inline void texTransRequestMulti(int32_t tex0, int32_t tex1, int32_t flags) {
    AOM_MOD_HOOK(texTransRequestMulti, tex0, tex1, flags);
    if (tex0 == 0)
        return;  // 4007c8f0
    if (tex1 == 0)
        return;                                                                         // 4007c8f8 beql
    ::kernel::iosDlLockObj(tex0);                                                       // 4007c900
    ::kernel::iosDlLockObj(tex1);                                                       // 4007c908
    const uint32_t node = static_cast<uint32_t>(::kernel::iosAllocPacketPtrPath1(32));  // 4007c910
    TexTransRequest* const req = ::kernel::ps2mem::ps2ptr<TexTransRequest>(node);
    req->kind = 0;
    req->vramRequest = 0;
    req->texObjs[0] = static_cast<uint32_t>(tex0);                                     // 4007c92c
    req->texObjs[1] = static_cast<uint32_t>(tex1);                                     // 4007c934 (delay slot)
    const uint32_t pkt = static_cast<uint32_t>(::kernel::iosAllocPacketPtrPath1(32));  // 4007c930
    req->packet = pkt;
    *::kernel::ps2mem::ps2ptr<uint64_t>(pkt + 0) = 0x60000000u;   // 4007c948
    *::kernel::ps2mem::ps2ptr<uint64_t>(pkt + 16) = 0x60000000u;  // 4007c94c
    *::kernel::ps2mem::ps2ptr<int32_t>(pkt + 8) = 0;
    *::kernel::ps2mem::ps2ptr<int32_t>(pkt + 12) = 0;
    *::kernel::ps2mem::ps2ptr<int32_t>(pkt + 24) = 0;
    *::kernel::ps2mem::ps2ptr<int32_t>(pkt + 28) = 0;
    req->flags = flags;                                                  // 4007c968
    ::kernel::iosDlChainTailCurrent(static_cast<int32_t>(req->packet));  // 4007c96c
    ::kernel::ps2mem::ps2ptr<TexClutRecord>(
        ::kernel::ps2mem::ps2ptr<NtoHeader>(::kernel::ps2mem::ps2ptr<TexObject>(static_cast<uint32_t>(tex0))->ntoHeader)
            ->clutRecord)
        ->pendingRequests += 1;
    ::kernel::ps2mem::ps2ptr<TexClutRecord>(
        ::kernel::ps2mem::ps2ptr<NtoHeader>(::kernel::ps2mem::ps2ptr<TexObject>(static_cast<uint32_t>(tex1))->ntoHeader)
            ->clutRecord)
        ->pendingRequests += 1;
    const uint32_t off = static_cast<uint32_t>(::kernel::iosDlGetLayer()) << 2;  // 4007c998
    req->next = 0;
    const uint32_t head = static_cast<uint32_t>(texSlotArrayACell()) + off;
    if (*::kernel::ps2mem::ps2ptr<int32_t>(head) == 0)
        *::kernel::ps2mem::ps2ptr<int32_t>(head) = static_cast<int32_t>(node);  // 4007c9c0 beql
    if (*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(texSlotArrayBCell()) + off) != 0)
        ::kernel::ps2mem::ps2ptr<TexTransRequest>(
            static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(texSlotArrayBCell()) + off)))
            ->next = node;
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(texSlotArrayBCell()) + off) =
        static_cast<int32_t>(node);  // 4007c9e8
}

// Exact port of texResetVRAMRequest (PREVIEW MANAGER 0x4022CA08)
// UPGRADED: mods -- texResetVRAMRequest is hookable
inline void texResetVRAMRequest(std::int32_t request) {
    AOM_MOD_HOOK(texResetVRAMRequest, request);
    const uint32_t node = static_cast<uint32_t>(::kernel::iosAllocPacketPtrPath1(32));  // 4007ca1c
    TexTransRequest* const req = ::kernel::ps2mem::ps2ptr<TexTransRequest>(node);
    req->vramRequest = request;                                                        // 4007ca30
    req->kind = 1;                                                                     // 4007ca34
    req->texObjs[1] = 0;                                                               // 4007ca3c
    req->texObjs[0] = 0;                                                               // 4007ca44 (delay slot)
    const uint32_t pkt = static_cast<uint32_t>(::kernel::iosAllocPacketPtrPath1(32));  // 4007ca40
    req->packet = pkt;
    *::kernel::ps2mem::ps2ptr<uint64_t>(pkt + 0) = 0x60000000u;   // 4007ca58
    *::kernel::ps2mem::ps2ptr<uint64_t>(pkt + 16) = 0x60000000u;  // 4007ca5c
    *::kernel::ps2mem::ps2ptr<int32_t>(pkt + 8) = 0;
    *::kernel::ps2mem::ps2ptr<int32_t>(pkt + 12) = 0;
    *::kernel::ps2mem::ps2ptr<int32_t>(pkt + 24) = 0;
    *::kernel::ps2mem::ps2ptr<int32_t>(pkt + 28) = 0;
    ::kernel::iosDlChainTailCurrent(static_cast<int32_t>(req->packet));          // 4007ca78
    const uint32_t off = static_cast<uint32_t>(::kernel::iosDlGetLayer()) << 2;  // 4007ca80
    req->next = 0;
    const uint32_t head = static_cast<uint32_t>(texSlotArrayACell()) + off;
    if (*::kernel::ps2mem::ps2ptr<int32_t>(head) == 0)
        *::kernel::ps2mem::ps2ptr<int32_t>(head) = static_cast<int32_t>(node);  // 4007caa8 beql
    if (*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(texSlotArrayBCell()) + off) != 0)
        ::kernel::ps2mem::ps2ptr<TexTransRequest>(
            static_cast<uint32_t>(*::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(texSlotArrayBCell()) + off)))
            ->next = node;
    *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(texSlotArrayBCell()) + off) =
        static_cast<int32_t>(node);  // 4007cad4
}

inline int32_t vramAlloc(int32_t block, int32_t format, int32_t width, int32_t height, int32_t mipLevels);
inline void vramReset();
inline void vramFree(uint8_t* block);
inline void texReleasePendingTransfers();

// Exact port of texTransResolve (RETAIL MANAGER 0x4022A498)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40227510 -- TEX1.K scaled only when rec+0x20 == 1; TEST ZTST from h+0x8C
// UPGRADED: mods -- texTransResolve is hookable
inline void texTransResolve() {
    AOM_MOD_HOOK(texTransResolve);
    // genv: +0 the texture block, +4 the CLUT block
    constexpr uint64_t kCall = 0x50000000u, kNext = 0x20000000u;

    const uint32_t packetAddr = static_cast<uint32_t>(::kernel::iosAllocPacketPtrPath1(256));  // 4007753c
    TexTransResolve* const work = ::kernel::ps2mem::ps2ptr<TexTransResolve>(packetAddr);
    ::kernel::isysObjWaitSema();  // 40077544

    // 4007766c..40077770: the descriptor of the texture whose header is h.
    auto describe = [&](TexTransResolveRec* const d, uint32_t h) {
        NtoHeader* const hdr = ::kernel::ps2mem::ps2ptr<NtoHeader>(h);
        const uint32_t rec = hdr->clutRecord;
        d->pixels = h + hdr->pixelOffset;
        d->clutPixels = ::kernel::ps2mem::ps2ptr<TexClutRecord>(rec)->clutPixels;
        d->psm = hdr->format & ::manager::kNtoFormatPsmMask;
        d->clutPsm = (hdr->format >> ::manager::kNtoFormatClutPsmShift) & ::manager::kNtoFormatClutPsmMask;
        d->log2Width = hdr->log2WidthBits & ::manager::kNtoFormatLog2SizeMask;
        d->log2Height = (hdr->format >> ::manager::kNtoFormatLog2HeightShift) & ::manager::kNtoFormatLog2SizeMask;
        d->width = 1u << (hdr->log2WidthBits & ::manager::kNtoFormatLog2SizeMask);
        d->height = 1u << ((hdr->format >> ::manager::kNtoFormatLog2HeightShift) & ::manager::kNtoFormatLog2SizeMask);
        d->mipLevels = (hdr->format >> ::manager::kNtoFormatMipLevelsShift) & ::manager::kNtoFormatMipLevelsMask;
        uint32_t bits = 6;  // table 0x403163F0, psm - 2 < 43
        switch (hdr->format & ::manager::kNtoFormatPsmMask) {
        case ::manager::kGsPsmCt16:
        case ::manager::kGsPsmCt16S:
            d->clutWidth = 0;
            bits = 7;
            d->clutHeight = 0;
            break;
        case ::manager::kGsPsmT8:
            bits = 8;
            d->clutHeight = 16;
            d->clutWidth = 16;
            break;
        case ::manager::kGsPsmT8H:
            d->clutHeight = 16;
            d->clutWidth = 16;
            break;
        case ::manager::kGsPsmT4:
            bits = 9;
            d->clutWidth = 8;
            d->clutHeight = 2;
            break;
        case ::manager::kGsPsmT4HL:
        case ::manager::kGsPsmT4HH:
            d->clutWidth = 8;
            d->clutHeight = 2;
            break;
        default:
            d->clutWidth = 0;
            d->clutHeight = 0;
            break;
        }
        d->psmBits = bits;
    };

    // 400778a8..400779b8: 0 allocated now, 1 resident without this context's packet, 2 resident
    // with it, 3 out of VRAM.
    auto residency = [&](TexTransResolveRec* const d, uint32_t h, uint32_t ctx) -> int32_t {
        NtoHeader* const hdr = ::kernel::ps2mem::ps2ptr<NtoHeader>(h);
        TexClutRecord* const rec = ::kernel::ps2mem::ps2ptr<TexClutRecord>(hdr->clutRecord);
        if (work->flags & 2) {
            rec->regPacket[1] = 0;
            rec->regPacket[0] = 0;
        }
        if (rec->regPacket[0] == 0 && rec->regPacket[1] == 0) {
            const uint32_t psm = d->psm;
            int32_t failed = -1;
            switch (psm) {  // table 0x40316550, psm - 19 < 26
            case ::manager::kGsPsmT8:
            case ::manager::kGsPsmT4:
            case ::manager::kGsPsmT8H:
            case ::manager::kGsPsmT4HL:
            case ::manager::kGsPsmT4HH: {
                const int32_t c = vramAlloc(::manager::genv()->clutBlock, static_cast<int32_t>(d->clutPsm),
                                            static_cast<int32_t>(d->clutWidth), static_cast<int32_t>(d->clutHeight), 1);
                rec->clutVram = c;
                if (c == 0)
                    break;
                const int32_t t = vramAlloc(::manager::genv()->imageBlock, static_cast<int32_t>(d->psm),
                                            static_cast<int32_t>(d->width), static_cast<int32_t>(d->height),
                                            static_cast<int32_t>(d->mipLevels));
                rec->texVram = t;
                if (t != 0)
                    failed = 0;
                break;
            }
            default: {
                const int32_t t = vramAlloc(::manager::genv()->imageBlock, static_cast<int32_t>(d->psm),
                                            static_cast<int32_t>(d->width), static_cast<int32_t>(d->height),
                                            static_cast<int32_t>(d->mipLevels));
                rec->texVram = t;
                if (t != 0)
                    failed = 0;
                break;
            }
            }
            return failed != 0 ? 3 : 0;
        }
        return rec->regPacket[ctx] != 0 ? 2 : 1;
    };

    // One 144-byte image-transfer packet: BITBLTBUF, TRXPOS 0, TRXREG, TRXDIR 0, then the pixels
    // by reference.
    auto transfer = [&](uint32_t p, uint64_t bitbltbuf, uint64_t trxreg, int32_t qwc, uint32_t src) {
        const uint64_t q = static_cast<uint64_t>(static_cast<int64_t>(qwc));
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x00) = 0x10000005u;            // cnt 5
        *::kernel::ps2mem::ps2ptr<uint32_t>(p + 0x08) = 0x11000000u;            // FLUSH
        *::kernel::ps2mem::ps2ptr<uint32_t>(p + 0x0C) = 0x50000005u;            // DIRECT 5
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x10) = 0x1000000000008004ull;  // GIFtag NLOOP 4 EOP, A+D
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x18) = 0x0E;
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x20) = bitbltbuf;
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x28) = 0x50;
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x30) = 0;
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x38) = 0x51;
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x40) = trxreg;
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x48) = 0x52;
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x50) = 0;
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x58) = 0x53;
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x60) = 0x10000001u;  // cnt 1
        *::kernel::ps2mem::ps2ptr<uint32_t>(p + 0x68) = 0;
        *::kernel::ps2mem::ps2ptr<uint32_t>(p + 0x6C) = 0x50000001u;  // DIRECT 1
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x70) =
            (q | ::kernel::gsp1::GIFTAG_EOP) | (static_cast<uint64_t>(::kernel::gsp1::FLG_IMAGE)
                                                << ::kernel::gsp1::GIFTAG_FLG_SHIFT);  // GIFtag IMAGE EOP NLOOP qwc
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x78) = 0;
        *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x80) =
            (q | (::kernel::gsp1::DMA_REF << ::kernel::gsp1::DMATAG_ID_SHIFT)) |
            (static_cast<uint64_t>(src) << ::kernel::gsp1::DMATAG_ADDR_SHIFT);  // ref qwc
        *::kernel::ps2mem::ps2ptr<uint32_t>(p + 0x88) = 0;
        *::kernel::ps2mem::ps2ptr<uint32_t>(p + 0x8C) =
            static_cast<uint32_t>(qwc) |
            (::kernel::gsp1::VIF_DIRECT << ::kernel::gsp1::VIFCODE_CMD_SHIFT);  // DIRECT qwc
    };

    // 40077b58..4007866c: the node-packet slot's tag for the texture of descriptor d.
    auto resolveOne = [&](TexTransResolveRec* const d, int32_t st, uint32_t h, uint32_t ctx, uint32_t slot,
                          uint64_t tag, const uint32_t row[4]) {
        NtoHeader* const hdr = ::kernel::ps2mem::ps2ptr<NtoHeader>(h);
        TexClutRecord* const rec = ::kernel::ps2mem::ps2ptr<TexClutRecord>(hdr->clutRecord);
        if (st == 0) {
            const uint32_t hw = hdr->format;
            const uint32_t n = ((hw >> ::manager::kNtoFormatMipLevelsShift) & ::manager::kNtoFormatMipLevelsMask) +
                               (((hw & ::manager::kNtoFormatPsmMask) - 19u) < 2u ? 1u : 0u);
            const uint32_t base =
                static_cast<uint32_t>(::kernel::iosAllocPacketPtrPath1(static_cast<int32_t>(n * 144 + 256)));
            uint32_t cur = base;
            const uint32_t clutRec = rec->clutVram;
            if (clutRec != 0) {
                const uint32_t cpsm = d->clutPsm;
                const int32_t cw = static_cast<int32_t>(d->clutWidth), ch = static_cast<int32_t>(d->clutHeight);
                const int32_t qwc =
                    ((cw * ch >> (static_cast<int32_t>(::texPsmInfoTable()[cpsm].pixelShift) & 31)) << 2) >> 4;
                const uint64_t bitbltbuf =
                    (static_cast<uint64_t>(
                         ::kernel::ps2mem::ps2ptr<::manager::VramNode>(clutRec)->area.pageSpanHalves[1] &
                         ::manager::kVramSpanFieldMask)
                     << 32) |
                    (static_cast<uint64_t>(static_cast<int64_t>(cw >> 6)) << 48) | (static_cast<uint64_t>(cpsm) << 56);
                const uint64_t trxreg = static_cast<uint64_t>(static_cast<int64_t>(cw)) |
                                        (static_cast<uint64_t>(static_cast<uint32_t>(ch)) << 32);
                transfer(cur, bitbltbuf, trxreg, qwc, d->clutPixels);
                cur = base + 144;
            }
            uint32_t tbp = ::kernel::ps2mem::ps2ptr<::manager::VramNode>(rec->texVram)->area.pageSpanHalves[1] &
                           ::manager::kVramSpanFieldMask;
            uint32_t level = 0;
            const uint32_t levels = d->mipLevels;
            int32_t w = static_cast<int32_t>(d->width), hh = static_cast<int32_t>(d->height);
            uint32_t src = d->pixels;
            if (levels != 0) {
                do {
                    const int32_t pixels = w * hh;
                    const uint32_t bytes = (static_cast<uint32_t>(pixels) >> (d->psmBits - 6)) << 2;
                    const uint32_t swizzled = (hdr->swizzledLevels >> level) & 1;
                    const uint32_t psm = d->psm;
                    int32_t nw, nh;
                    if (swizzled && psm == 0x13) {
                        // A pre-swizzled 8-bit level goes up as PSMCT32 at w/2 x h/2.
                        nw = static_cast<int32_t>(static_cast<uint32_t>(w) >> 1);
                        nh = static_cast<int32_t>(static_cast<uint32_t>(hh) >> 1);
                        const int32_t qwc =
                            ((nw * nh >> (static_cast<int32_t>(::texPsmInfoTable()[0].pixelShift) & 31)) << 2) >> 4;
                        transfer(cur,
                                 (static_cast<uint64_t>(tbp) << 32) |
                                     (static_cast<uint64_t>(static_cast<int64_t>(nw >> 6)) << 48),
                                 static_cast<uint64_t>(static_cast<int64_t>(nw)) |
                                     (static_cast<uint64_t>(static_cast<uint32_t>(nh)) << 32),
                                 qwc, src);
                    } else if (swizzled && psm == 0x14) {
                        // A pre-swizzled 4-bit level goes up as PSMCT32 at w/2 x h/4.
                        nw = static_cast<int32_t>(static_cast<uint32_t>(w) >> 1);
                        const int32_t rh = static_cast<int32_t>(static_cast<uint32_t>(hh) >> 2);
                        nh = static_cast<int32_t>(static_cast<uint32_t>(hh) >> 1);
                        const int32_t qwc =
                            ((nw * rh >> (static_cast<int32_t>(::texPsmInfoTable()[0].pixelShift) & 31)) << 2) >> 4;
                        transfer(cur,
                                 (static_cast<uint64_t>(tbp) << 32) |
                                     (static_cast<uint64_t>(static_cast<int64_t>(nw >> 6)) << 48),
                                 static_cast<uint64_t>(static_cast<int64_t>(nw)) |
                                     (static_cast<uint64_t>(static_cast<uint32_t>(rh)) << 32),
                                 qwc, src);
                    } else {
                        const int32_t qwc =
                            ((pixels >> (static_cast<int32_t>(::texPsmInfoTable()[psm].pixelShift) & 31)) << 2) >> 4;
                        transfer(cur,
                                 (static_cast<uint64_t>(tbp) << 32) |
                                     (static_cast<uint64_t>(static_cast<int64_t>(w >> 6)) << 48) |
                                     (static_cast<uint64_t>(psm) << 56),
                                 static_cast<uint64_t>(static_cast<int64_t>(w)) |
                                     (static_cast<uint64_t>(static_cast<uint32_t>(hh)) << 32),
                                 qwc, src);
                        nw = static_cast<int32_t>(static_cast<uint32_t>(w) >> 1);
                        nh = static_cast<int32_t>(static_cast<uint32_t>(hh) >> 1);
                    }
                    cur += 144;
                    const uint32_t tbw = static_cast<uint32_t>(w) >> 6;  // 4007811c..2c
                    d->mipTbp[level] = tbp;
                    d->mipTbw[level] = tbw != 0 ? tbw : 1;
                    const int32_t prev = w * hh;
                    w = nw;
                    ++level;
                    src += bytes;
                    hh = nh;
                    const int32_t pages =
                        prev >> ((static_cast<int32_t>(::texPsmInfoTable()[d->psm].pixelShift) + 6) & 31);
                    tbp += static_cast<uint32_t>(pages < 1 ? 1 : pages);
                } while (level < d->mipLevels);
            }

            // 40078190..40078510: the register packet.
            rec->regPacket[ctx] = static_cast<int32_t>(cur);
            const uint32_t rp = rec->regPacket[ctx];
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x00) = 0x6000000Cu;  // ret 12
            *::kernel::ps2mem::ps2ptr<uint32_t>(rp + 0x08) = 0x10000000u;  // FLUSHE
            *::kernel::ps2mem::ps2ptr<uint32_t>(rp + 0x14) = 0x30000000u;  // STROW
            *::kernel::ps2mem::ps2ptr<uint32_t>(rp + 0x0C) = 0;
            *::kernel::ps2mem::ps2ptr<uint32_t>(rp + 0x10) = 0;
            *::kernel::ps2mem::ps2ptr<uint32_t>(rp + 0x18) = row[0];
            *::kernel::ps2mem::ps2ptr<uint32_t>(rp + 0x1C) = row[1];
            *::kernel::ps2mem::ps2ptr<uint32_t>(rp + 0x20) = row[2];
            *::kernel::ps2mem::ps2ptr<uint32_t>(rp + 0x2C) = 0x50000007u;  // DIRECT 7
            *::kernel::ps2mem::ps2ptr<uint32_t>(rp + 0x24) = row[3];
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x30) = 0x1000000000008006ull;  // GIFtag NLOOP 6 EOP, A+D
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x38) = 0x0E;
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x40) = 1;
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x48) = 0x3F;              // TEXFLUSH
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x58) = ctx != 0 ? 7 : 6;  // TEX0_2 / TEX0_1
            *::kernel::ps2mem::ps2ptr<uint32_t>(rp + 0x28) = 0;
            const uint32_t psm = hdr->format & ::manager::kNtoFormatPsmMask;
            bool haveTex0 = true;
            uint64_t tex0 = 0;
            switch (psm) {  // table 0x40316630, psm < 45
            case ::manager::kGsPsmCt32:
            case ::manager::kGsPsmCt24:
            case ::manager::kGsPsmCt16:
            case ::manager::kGsPsmCt16S:
                tex0 = static_cast<uint64_t>(d->mipTbp[0]) | (static_cast<uint64_t>(hdr->tfx) << 35) |
                       (static_cast<uint64_t>(d->mipTbw[0]) << 14) | (static_cast<uint64_t>(d->log2Height) << 30) |
                       (static_cast<uint64_t>(d->log2Width) << 26) | (static_cast<uint64_t>(d->psm) << 20) |
                       (1ull << 34);
                break;
            case ::manager::kGsPsmT8:
            case ::manager::kGsPsmT4:
            case ::manager::kGsPsmT8H:
            case ::manager::kGsPsmT4HL:
            case ::manager::kGsPsmT4HH: {
                const uint32_t cbp =
                    ::kernel::ps2mem::ps2ptr<::manager::VramNode>(rec->clutVram)->area.pageSpanHalves[1] &
                    ::manager::kVramSpanFieldMask;
                tex0 = static_cast<uint64_t>(d->mipTbp[0]) | (static_cast<uint64_t>(cbp) << 37) |
                       (static_cast<uint64_t>(d->log2Width) << 26) | (1ull << 34) |
                       (static_cast<uint64_t>(d->psm) << 20) | (static_cast<uint64_t>(d->mipTbw[0]) << 14) |
                       (static_cast<uint64_t>(d->log2Height) << 30) | (static_cast<uint64_t>(hdr->tfx) << 35) |
                       (1ull << 61);
                break;
            }
            default:
                haveTex0 = false;  // both TEX0 slots keep what they held
                break;
            }
            if (haveTex0) {
                *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x50) = tex0;
                *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0xB8) = tex0;
            }
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x68) = ctx != 0 ? 0x15 : 0x14;  // TEX1
            const float lodK = static_cast<float>(hdr->lodK);
            const int32_t k = rec->scaleLod == 1 ? ::vu0::ps2_cvt_w_s(::vu0::ps2_fmul(lodK, ::texLodScale))
                                                 : ::vu0::ps2_cvt_w_s(lodK);  // 4022b2c8..b2fc
            const uint64_t mmin = (static_cast<uint64_t>(static_cast<int64_t>(hdr->mmin)) << 6) |
                                  (static_cast<uint64_t>(static_cast<int64_t>(hdr->mmag)) << 5);
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x78) = ctx != 0 ? 0x35 : 0x34;  // MIPTBP1
            const uint64_t mxl = static_cast<uint64_t>(static_cast<uint32_t>(static_cast<int32_t>(d->mipLevels) - 1))
                                 << 2;
            const uint64_t l = static_cast<uint64_t>(static_cast<int64_t>(hdr->lodL)) << 19;
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x60) =
                mxl | (static_cast<uint64_t>(static_cast<uint32_t>(k)) << 32) | mmin | l;
            if (d->mipLevels < 2) {
                *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x70) = 0;
            } else {
                *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x70) =
                    static_cast<uint64_t>(d->mipTbp[1]) | (static_cast<uint64_t>(d->mipTbw[3]) << 54) |
                    (static_cast<uint64_t>(d->mipTbw[2]) << 34) | (static_cast<uint64_t>(d->mipTbp[2]) << 20) |
                    (static_cast<uint64_t>(d->mipTbw[1]) << 14) | (static_cast<uint64_t>(d->mipTbp[3]) << 40);
            }
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x88) = ctx != 0 ? 0x37 : 0x36;  // MIPTBP2
            if (d->mipLevels < 5) {
                *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x80) = 0;
            } else {
                *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x80) =
                    static_cast<uint64_t>(d->mipTbp[4]) | (static_cast<uint64_t>(d->mipTbw[6]) << 54) |
                    (static_cast<uint64_t>(d->mipTbw[5]) << 34) | (static_cast<uint64_t>(d->mipTbp[5]) << 20) |
                    (static_cast<uint64_t>(d->mipTbw[4]) << 14) | (static_cast<uint64_t>(d->mipTbp[6]) << 40);
            }
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x98) = ctx != 0 ? 0x48 : 0x47;  // TEST
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0x90) =
                (static_cast<uint64_t>(hdr->alphaTest) << ::kernel::gsp1::TEST_ATST_SHIFT) |
                (static_cast<uint64_t>(hdr->alphaFail) << ::kernel::gsp1::TEST_AFAIL_SHIFT) | ::kernel::gsp1::TEST_ATE |
                (static_cast<uint64_t>(hdr->alphaRef) << ::kernel::gsp1::TEST_AREF_SHIFT) | ::kernel::gsp1::TEST_ZTE |
                (hdr->zTestAlways != 0
                     ? (::kernel::gsp1::ZTST_ALWAYS << ::kernel::gsp1::TEST_ZTST_SHIFT)
                     : (::kernel::gsp1::ZTST_GEQUAL << ::kernel::gsp1::TEST_ZTST_SHIFT));  // 4022b444..b45c ZTST
            *::kernel::ps2mem::ps2ptr<uint32_t>(rp + 0xA0) = 0x01000101u;                  // STCYCL 1,1
            *::kernel::ps2mem::ps2ptr<uint32_t>(rp + 0xA4) =
                ctx != 0 ? 0x6C0203F6u : 0x6C0203F4u;                                // UNPACK V4-32, 2 qw
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0xA8) = 0x1000000000008001ull;  // GIFtag NLOOP 1 EOP, A+D
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0xB0) = 0x0E;
            *::kernel::ps2mem::ps2ptr<uint64_t>(rp + 0xC0) = ctx != 0 ? 7 : 6;
            *::kernel::ps2mem::ps2ptr<uint32_t>(rp + 0xCC) = 0;
            *::kernel::ps2mem::ps2ptr<uint32_t>(rp + 0xC8) = 0;
            *::kernel::ps2mem::ps2ptr<uint64_t>(slot) = (static_cast<uint64_t>(base) << 32) | tag;
        } else if (st == 1) {
            // 40078518: the other context's register packet, re-addressed to this context.
            const uint32_t clone = static_cast<uint32_t>(::kernel::iosAllocPacketPtrPath1(208));
            const uint32_t from = rec->regPacket[ctx != 0 ? 0 : 1];
            for (uint32_t i = 0; i < 208; i += 8)
                *::kernel::ps2mem::ps2ptr<uint64_t>(clone + i) = *::kernel::ps2mem::ps2ptr<uint64_t>(from + i);
            *::kernel::ps2mem::ps2ptr<uint64_t>(clone + 0x68) = ctx != 0 ? 0x15 : 0x14;
            *::kernel::ps2mem::ps2ptr<uint64_t>(clone + 0x78) = ctx != 0 ? 0x35 : 0x34;
            *::kernel::ps2mem::ps2ptr<uint64_t>(clone + 0x88) = ctx != 0 ? 0x37 : 0x36;
            *::kernel::ps2mem::ps2ptr<uint64_t>(clone + 0x98) = ctx != 0 ? 0x48 : 0x47;
            *::kernel::ps2mem::ps2ptr<uint32_t>(clone + 0xA4) = ctx != 0 ? 0x6C0203F6u : 0x6C0203F4u;
            *::kernel::ps2mem::ps2ptr<uint64_t>(clone + 0xC0) = ctx != 0 ? 7 : 6;
            *::kernel::ps2mem::ps2ptr<uint64_t>(clone + 0x58) = ctx != 0 ? 7 : 6;
            rec->regPacket[ctx] = static_cast<int32_t>(clone);
            *::kernel::ps2mem::ps2ptr<uint64_t>(slot) = (static_cast<uint64_t>(clone) << 32) | tag;
        } else if (st == 2) {
            *::kernel::ps2mem::ps2ptr<uint64_t>(slot) =
                (static_cast<uint64_t>(rec->regPacket[ctx]) << 32) | tag;  // 40078628
        }
        rec->pendingRequests -= 1;  // 4007864c
    };

    // 4007918c / 4007ad6c: a texture with no request left gives its VRAM back.
    auto release = [&](uint32_t h) {
        NtoHeader* const hdr = ::kernel::ps2mem::ps2ptr<NtoHeader>(h);
        TexClutRecord* const rec = ::kernel::ps2mem::ps2ptr<TexClutRecord>(hdr->clutRecord);
        if (rec->pendingRequests != 0)
            return;
        if (rec->clutVram != 0) {
            vramFree(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(rec->clutVram)));
            rec->clutVram = 0;
        }
        if (rec->texVram != 0) {
            vramFree(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(rec->texVram)));
            rec->texVram = 0;
        }
    };

    auto outOfVram = [&]() {
        vramReset();
        texReleasePendingTransfers();
    };

    for (int32_t layer = 0; layer < texSlotCountCell(); ++layer) {  // 40077554 / 4007adcc
        uint32_t node = *::kernel::ps2mem::ps2ptr<uint32_t>(reinterpret_cast<uint32_t&>(texSlotArrayACell()) +
                                                            static_cast<uint32_t>(layer) * 4);  // 40077568..74
        while (node != 0) {
            TexTransRequest* const req = ::kernel::ps2mem::ps2ptr<TexTransRequest>(node);
            const int32_t kind = req->kind;
            if (kind == 1) {
                const uint32_t p = req->packet;
                *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x00) = 0x60000000u;
                *::kernel::ps2mem::ps2ptr<uint32_t>(p + 0x08) = 0;
                *::kernel::ps2mem::ps2ptr<uint32_t>(p + 0x0C) = 0;
                *::kernel::ps2mem::ps2ptr<uint64_t>(p + 0x10) = 0;
                *::kernel::ps2mem::ps2ptr<uint32_t>(p + 0x18) = 0;
                *::kernel::ps2mem::ps2ptr<uint32_t>(p + 0x1C) = 0;
                ::kernel::ps2mem::ps2ptr<VramBlock>(static_cast<uint32_t>(::manager::genv()->imageBlock))
                    ->reservedPages = req->vramRequest;
                vramReset();
                texReleasePendingTransfers();
            } else if (kind == 0 && req->texObjs[0] != 0 && req->texObjs[1] != 0) {
                // 4007760c: texture 0 on context 1, texture 1 on context 2.
                work->packet = req->packet;
                work->tex0 = req->texObjs[0];
                work->tex1 = req->texObjs[1];
                work->header0 = ::kernel::ps2mem::ps2ptr<TexObject>(req->texObjs[0])->ntoHeader;
                work->ctx0 = 0;
                work->header1 = ::kernel::ps2mem::ps2ptr<TexObject>(req->texObjs[1])->ntoHeader;
                work->ctx1 = 1;
                work->flags = req->flags;
                const uint32_t h0 = work->header0, h1 = work->header1;
                describe(&work->descs[0], h0);
                describe(&work->descs[1], h1);
                int32_t st0, st1;
                for (;;) {
                    st0 = residency(&work->descs[0], h0, work->ctx0);
                    if (st0 == 3) {
                        outOfVram();
                        continue;
                    }
                    st1 = residency(&work->descs[1], h1, work->ctx1);
                    if (st1 == 3) {
                        outOfVram();
                        continue;
                    }
                    break;
                }
                const uint32_t r0 = ::kernel::ps2mem::ps2ptr<NtoHeader>(h0)->clutRecord,
                               r1 = ::kernel::ps2mem::ps2ptr<NtoHeader>(h1)->clutRecord;
                const uint32_t row[4] = {::kernel::ps2mem::ps2ptr<TexClutRecord>(r0)->strowX,
                                         ::kernel::ps2mem::ps2ptr<TexClutRecord>(r0)->strowY,
                                         ::kernel::ps2mem::ps2ptr<TexClutRecord>(r1)->strowX,
                                         ::kernel::ps2mem::ps2ptr<TexClutRecord>(r1)->strowY};
                resolveOne(&work->descs[0], st0, h0, work->ctx0, work->packet, kCall, row);
                resolveOne(&work->descs[1], st1, h1, work->ctx1, work->packet + 16, kNext, row);
                release(work->header0);
                release(work->header1);
            } else if (kind == 0 && (req->texObjs[0] != 0 || req->texObjs[1] != 0)) {
                // 400791f8 (context 1 only) / 40079fa4 (context 2 only).
                const bool second = req->texObjs[0] == 0;
                const uint32_t tex = req->texObjs[second ? 1 : 0];
                work->packet = req->packet;
                work->tex1 = 0;
                work->tex0 = tex;
                work->header1 = 0;
                work->header0 = ::kernel::ps2mem::ps2ptr<TexObject>(tex)->ntoHeader;
                work->ctx0 = second ? 1u : 0u;
                work->flags = req->flags;
                const uint32_t h = work->header0;
                describe(&work->descs[0], h);
                int32_t st;
                for (;;) {
                    st = residency(&work->descs[0], h, work->ctx0);
                    if (st == 3) {
                        outOfVram();
                        continue;
                    }
                    break;
                }
                const uint32_t r = ::kernel::ps2mem::ps2ptr<NtoHeader>(h)->clutRecord;
                const uint32_t row[4] = {::kernel::ps2mem::ps2ptr<TexClutRecord>(r)->strowX,
                                         ::kernel::ps2mem::ps2ptr<TexClutRecord>(r)->strowY, 0, 0};
                resolveOne(&work->descs[0], st, h, work->ctx0, work->packet, kNext, row);
                release(work->header0);
            }
            node = req->next;  // 4007adb8
        }
    }
    ::kernel::isysObjSignalSema();  // 4007ade0
}

}  // namespace manager
