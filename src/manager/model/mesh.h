// Exact port of meshCreate (RETAIL MANAGER 0x4021F4E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021DF10 -- a sixth argument sets the PRIM fog bit (FGE) of both strip GIFtags; preview always set it
// UPGRADED: mods -- meshCreate is hookable
inline int32_t meshCreate(int32_t partition, int32_t rows, int32_t cols, int32_t textured, int32_t mscalSel,
                          int32_t fog) {
    AOM_MOD_HOOK(meshCreate, partition, rows, cols, textured, mscalSel, fog);
    const int32_t bufBytes = (cols * 0x40 + 0x10) * rows + 0xB0;
    const uint64_t fge = static_cast<uint64_t>(static_cast<int64_t>(fog)) << 5;  // dsll s4,t1,5

    int32_t obj = kernel::_isysCreateObj(
        partition, ::kernel::kMeshObject, 0x90, bufBytes * 2 + 0x66,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::meshInitNop), 0x10);
    kernel::isysSetObjImmediateDeleteFunc(
        obj, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
                 ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::meshDeleteNop))));

    uint8_t* objP = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj)));
    // work = (obj type byte == '#') ? obj+0x20 : 0 — the movz idiom the binary re-derives
    // per use; obj[8] never changes inside this function, so one derivation is identical.
    ::manager::MeshWork* work = (reinterpret_cast<const ::kernel::IsysObj*>(objP)->type == ::kernel::kMeshObject)
                                    ? &reinterpret_cast<::manager::MeshObject*>(objP)->mesh20
                                    : nullptr;

    // iosSPrintf(work+0x30, <the format string>, rows, cols) — debug name. The format string is
    // EUC-JP "ポリゴンメッシュ %d×%d" (bytes hex-verified at relocated 0x401660a8).
    static const char kMeshNameFmt[] = "\xa5\xdd\xa5\xea\xa5\xb4\xa5\xf3\xa5\xe1\xa5\xc3\xa5\xb7\xa5\xe5 %d\xa1\xdf%d";
    kernel::iosSPrintf(work->name, kMeshNameFmt, rows, cols);

    const int32_t heap = *reinterpret_cast<int32_t*>(objP);  // obj[0] = owning heap partition
    work->stripNloop = static_cast<uint32_t>(cols * 2);      // GIF NLOOP per strip
    work->rows = static_cast<uint32_t>(rows);
    work->cols = static_cast<uint32_t>(cols);
    work->dmaQwc = static_cast<uint32_t>((bufBytes >> 4) - 1);  // DMA QWC
    work->bufferIndex = 0;                                      // flip index
    work->buffers[0] =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(kernel::iosMallocAlign(heap, bufBytes, 16)));  // bufA
    work->buffers[1] =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(kernel::iosMallocAlign(heap, bufBytes, 16)));  // bufB

    const uint32_t unpackRow = (static_cast<uint32_t>(cols) << 18) |
                               (::kernel::gsp1::VIF_UNPACK_V4_32 << ::kernel::gsp1::VIFCODE_CMD_SHIFT) |
                               ::kernel::gsp1::VIF_UNPACK_FLG | 5u;  // V4-32 num=cols*4 addr=5|flg
    const int32_t rowStride = cols * 0x40 + 0x10;

    for (int32_t b = 0; b < 2; b++) {  // both display-list buffers
        uint8_t* buf = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(work->buffers[b]));

        // --- 0xB0-byte header: DMA ret-tag + VIF/GIF preamble (constants byte-faithful) ---
        *reinterpret_cast<uint64_t*>(buf + 0x00) =
            static_cast<uint64_t>(work->dmaQwc) | (::kernel::gsp1::DMA_RET << ::kernel::gsp1::DMATAG_ID_SHIFT);
        *reinterpret_cast<uint32_t*>(buf + 0x08) = 0x11000000u;  // VIF FLUSH
        *reinterpret_cast<uint32_t*>(buf + 0x0C) = 0x01000101u;  // VIF STCYCL cl=1 wl=1
        *reinterpret_cast<uint32_t*>(buf + 0x10) = 0x03000000u;  // VIF BASE 0
        *reinterpret_cast<uint32_t*>(buf + 0x14) = 0x020001a6u;  // VIF OFFSET 0x1a6
        *reinterpret_cast<uint32_t*>(buf + 0x18) = 0;
        *reinterpret_cast<uint32_t*>(buf + 0x1C) = 0x6c0103a0u;  // UNPACK V4-32 num=1 addr=0x3a0
        if (textured != 0) {                                     // per-strip GIFtag prototype + reg descriptor
            *reinterpret_cast<uint64_t*>(buf + 0x20) = ((fge | ::kernel::gsp1::P_TRIFAN | ::kernel::gsp1::PRIM_IIP |
                                                         ::kernel::gsp1::PRIM_TME | ::kernel::gsp1::PRIM_ABE)
                                                        << ::kernel::gsp1::GIFTAG_PRIM_SHIFT) |
                                                       (3ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) |
                                                       ::kernel::gsp1::GIFTAG_PRE | ::kernel::gsp1::GIFTAG_EOP;
            *reinterpret_cast<uint64_t*>(buf + 0x28) = 0x412ull;  // regs {ST, RGBAQ, XYZ2}
        } else {
            *reinterpret_cast<uint64_t*>(buf + 0x20) =
                ((fge | ::kernel::gsp1::P_TRIFAN | ::kernel::gsp1::PRIM_IIP | ::kernel::gsp1::PRIM_ABE)
                 << ::kernel::gsp1::GIFTAG_PRIM_SHIFT) |
                (2ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) | ::kernel::gsp1::GIFTAG_PRE | ::kernel::gsp1::GIFTAG_EOP;
            *reinterpret_cast<uint64_t*>(buf + 0x28) = 0x41ull;  // regs {RGBAQ, XYZ2}
        }
        *reinterpret_cast<uint32_t*>(buf + 0x38) = 0x10000000u;  // VIF FLUSHE
        *reinterpret_cast<uint32_t*>(buf + 0x3C) = 0x6c048000u;  // UNPACK V4-32 num=4 → the 4x4 matrix below
        *reinterpret_cast<uint32_t*>(buf + 0x30) = 0;
        *reinterpret_cast<uint32_t*>(buf + 0x34) = 0;
        kernel::iosUnitMatrix(*reinterpret_cast<kernel::Mat4*>(buf + 0x40));
        *reinterpret_cast<uint32_t*>(buf + 0x80) = 0x14000006u;  // VIF MSCAL 6 (setup microprogram)
        *reinterpret_cast<uint32_t*>(buf + 0x8C) = 0x6c010000u;  // UNPACK V4-32 num=1 addr=0
        *reinterpret_cast<uint32_t*>(buf + 0x84) = 0;
        *reinterpret_cast<uint32_t*>(buf + 0x88) = 0x10000000u;  // VIF FLUSHE
        if (textured != 0) {                                     // main strip GIFtag: NLOOP=cols*2, EOP, PRIM strip
            *reinterpret_cast<uint64_t*>(buf + 0x90) =
                static_cast<uint64_t>(work->stripNloop) | ::kernel::gsp1::GIFTAG_EOP |
                ((fge | ::kernel::gsp1::P_TRISTRIP | ::kernel::gsp1::PRIM_IIP | ::kernel::gsp1::PRIM_TME |
                  ::kernel::gsp1::PRIM_ABE)
                 << ::kernel::gsp1::GIFTAG_PRIM_SHIFT) |
                (3ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) | ::kernel::gsp1::GIFTAG_PRE;
            *reinterpret_cast<uint64_t*>(buf + 0x98) = 0x412ull;
        } else {
            *reinterpret_cast<uint64_t*>(buf + 0x90) =
                static_cast<uint64_t>(work->stripNloop) | ::kernel::gsp1::GIFTAG_EOP |
                ((fge | ::kernel::gsp1::P_TRISTRIP | ::kernel::gsp1::PRIM_IIP | ::kernel::gsp1::PRIM_ABE)
                 << ::kernel::gsp1::GIFTAG_PRIM_SHIFT) |
                (2ull << ::kernel::gsp1::GIFTAG_NREG_SHIFT) | ::kernel::gsp1::GIFTAG_PRE;
            *reinterpret_cast<uint64_t*>(buf + 0x98) = 0x41ull;
        }
        *reinterpret_cast<uint32_t*>(buf + 0xA0) = 0x03000000u;  // VIF BASE 0
        *reinterpret_cast<uint32_t*>(buf + 0xA4) = 0x020001a6u;  // VIF OFFSET 0x1a6
        *reinterpret_cast<uint32_t*>(buf + 0xA8) = 0x01000408u;  // VIF STCYCL cl=4 wl=8
        *reinterpret_cast<uint32_t*>(buf + 0xAC) = unpackRow;    // UNPACK V4-32 num=cols*4 (first row block)

        // --- row-block trailers (each at buf + 0xB0 + r*rowStride + cols*0x40) ---
        // Row 0: kick the strip microprogram — MSCAL 0x14000010|(mscalSel*2|textured)*2.
        {
            uint8_t* tailTag = buf + cols * 0x40 + 0xB0;
            *reinterpret_cast<uint32_t*>(tailTag + 0x0) =
                (::kernel::gsp1::VIF_MSCAL << ::kernel::gsp1::VIFCODE_CMD_SHIFT) | 0x10u |
                static_cast<uint32_t>(((mscalSel << 1) | textured) << 1);
            *reinterpret_cast<uint32_t*>(tailTag + 0x4) = 0;
            *reinterpret_cast<uint32_t*>(tailTag + 0x8) = 0x10000000u;  // FLUSHE
            *reinterpret_cast<uint32_t*>(tailTag + 0xC) = unpackRow;    // next row UNPACK
        }
        // Middle rows 1..rows-2: MSCNT continue.
        for (int32_t r = 1; r < rows - 1; r++) {
            uint8_t* t = buf + cols * 0x40 + r * rowStride + 0xB0;
            *reinterpret_cast<uint32_t*>(t + 0xC) = unpackRow;
            *reinterpret_cast<uint32_t*>(t + 0x0) = 0x17000000u;  // MSCNT
            *reinterpret_cast<uint32_t*>(t + 0x4) = 0;
            *reinterpret_cast<uint32_t*>(t + 0x8) = 0x10000000u;  // FLUSHE
        }
        // Last row (rows-1): MSCNT + final FLUSH. (For rows==1 this overwrites the row-0
        // trailer — exactly the binary's store order.)
        {
            uint8_t* tl = buf + cols * 0x40 + (rows - 1) * rowStride + 0xB0;
            *reinterpret_cast<uint32_t*>(tl + 0x0) = 0x17000000u;  // MSCNT
            *reinterpret_cast<uint32_t*>(tl + 0x4) = 0;
            *reinterpret_cast<uint32_t*>(tl + 0x8) = 0;
            *reinterpret_cast<uint32_t*>(tl + 0xC) = 0x11000000u;  // FLUSH
        }
    }
    return obj;
}

// Exact port of meshInitNop (RETAIL MANAGER 0x4021FCA0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021E698 -- same `jr ra; nop`; takes the object as meshCreate's isys code word
inline void meshInitNop(int32_t /*obj*/) {}
// Exact port of meshDeleteNop (RETAIL MANAGER 0x4021FCA8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021E6A0 -- same `jr ra; nop`; takes the object as meshCreate's isys code word
inline void meshDeleteNop(int32_t /*obj*/) {}

// Exact port of CreateMeshObj (PREVIEW MANAGER 0x4021E6A8)
// UPGRADED: mods -- CreateMeshObj is hookable
inline int64_t CreateMeshObj(int64_t partition, int64_t unused, int64_t extra) {
    AOM_MOD_HOOK(CreateMeshObj, partition, unused, extra);
    // The two callback words the binary stores are PS2 addresses (obj+0x14 and obj+0x18);
    // spell them as such, exactly as meshCreate above and every other caller in the tree do.
    int32_t obj = ::kernel::_isysCreateObj(
        static_cast<int32_t>(partition), ::kernel::kMeshObject, 0x90, static_cast<int32_t>(extra),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::meshInitNop), 0x10);
    ::kernel::isysSetObjImmediateDeleteFunc(
        obj, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
                 ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::meshDeleteNop))));
    return static_cast<int64_t>(static_cast<uint32_t>(obj));
}

// Exact port of meshGetWorkSize (PREVIEW MANAGER 0x4021e668):
// UPGRADED: mods -- meshGetWorkSize is hookable
inline int meshGetWorkSize(int numParts, int numBuffers) {
    AOM_MOD_HOOK(meshGetWorkSize, numParts, numBuffers);
    return (numBuffers * 0x40 + 0x10) * numParts * 2 + 0x289;
}

// Exact port of meshDispInstance (PREVIEW MANAGER 0x4021DE78)
// UPGRADED: mods -- meshDispInstance is hookable
inline int32_t meshDispInstance(int32_t instanceObj) {
    AOM_MOD_HOOK(meshDispInstance, instanceObj);
    const uint8_t* mesh = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(
        ::kernel::ps2mem::ps2ptr<const ::manager::MeshInstance>(static_cast<std::uint32_t>(instanceObj))->mesh));

    const ::manager::MeshWork* work =
        (mesh[8] == 0x23) ? &reinterpret_cast<const ::manager::MeshObject*>(mesh)->mesh20 : nullptr;
    ::kernel::iosDlLockObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(mesh)));  // 0x400130D8

    ::kernel::iosDlChainTailCurrent(  // 0x40012E98
        instanceObj + static_cast<int32_t>(work->bufferIndex) * 96);

    work = (mesh[8] == 0x23) ? &reinterpret_cast<const ::manager::MeshObject*>(mesh)->mesh20
                             : nullptr;      // 4006ded4 re-read
    return ::kernel::iosDlChainTailCurrent(  // 0x40012E98, tail call
        static_cast<int32_t>(work->buffers[work->bufferIndex]));
}
