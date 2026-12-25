// Exact port of sheetMgrAddSegLoadList (PREVIEW MANAGER 0x402D7EC8):
// UPGRADED: mods -- sheetMgrAddSegLoadList is hookable
inline void sheetMgrAddSegLoadList(int32_t entry) {
    AOM_MOD_HOOK(sheetMgrAddSegLoadList, entry);
    ::kernel::ps2mem::ps2ptr<SheetModule>(static_cast<std::uint32_t>(entry))->nextLoad =
        sheetListState::segLoadListHead;
    sheetListState::segLoadListHead = entry;
}

// sheetMgrCheckSegInitList: int32_t(int32_t) — defined in asset/sheet_fs/sheet_mgr.h (same body, avoids duplicate inline)

// Exact port of spriteInitObject (RETAIL MANAGER 0x40226CF8), by binding onto the one host home
// UPGRADED: mods -- spriteInitObject is hookable
inline void spriteInitObject(uint8_t* spriteObjRaw, int32_t texRef, int texWidthBits, int texHeightBits) {
    AOM_MOD_HOOK(spriteInitObject, spriteObjRaw, texRef, texWidthBits, texHeightBits);
    ::manager::Sprite* const spriteObj = reinterpret_cast<::manager::Sprite*>(spriteObjRaw);
    spriteObj->init(texRef, texWidthBits, texHeightBits);
}

// Exact port of buildTextureClutRecord (RETAIL MANAGER 0x4022DE60)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022AE18 -- +0x20 starts at 1; the "nn_fog_fractal_mip" texture clears it and sets hdr+0x90 to -124
// UPGRADED: mods -- buildTextureClutRecord is hookable
inline int32_t buildTextureClutRecord(TexObject* mod) {
    AOM_MOD_HOOK(buildTextureClutRecord, mod);
    NtoHeader* const hdr = ::kernel::ps2mem::ps2ptr<NtoHeader>(mod->ntoHeader);  // 4007AE38 lw s3,32(s4)

    int32_t clutBytes = 0;                                 // 4007AE50 daddu a2,zero,zero
    switch (hdr->format & ::manager::kNtoFormatPsmMask) {  // 4007AE3C/40/44/48
    case ::manager::kGsPsmT8:
    case ::manager::kGsPsmT8H:
        clutBytes = 0x400;
        break;  // 4007AE74 addiu a2,zero,1024
    case ::manager::kGsPsmT4:
    case ::manager::kGsPsmT4HL:
    case ::manager::kGsPsmT4HH:
        clutBytes = 0x40;
        break;  // 4007AE78 addiu a2,zero,64
    default:
        break;
    }
    // 4007AE7C..4007AE8C: strchr(hdr + *(int32_t*)(hdr+0x18) + clutBytes, '.')
    char* const dot = std::strchr(reinterpret_cast<char*>(hdr) + hdr->clutOffset + clutBytes,
                                  '.');  // 4007AE88 jal strchr
    if (dot != nullptr) {                // 4007AE90 beql v0,zero,4007AEF8
        // The header pointer and the format switch are RE-DERIVED here (identical values) before
        // the second strchr; kept 1:1 with the binary rather than reusing hdr/clutBytes.
        NtoHeader* const hdr2 = ::kernel::ps2mem::ps2ptr<NtoHeader>(mod->ntoHeader);  // 4007AE98 lw a2,32(s4)
        int32_t clutBytes2 = 0;                                                       // 4007AEB0 daddu a3,zero,zero
        switch (hdr2->format & ::manager::kNtoFormatPsmMask) {                        // 4007AE9C/A0/A4/A8
        case ::manager::kGsPsmT8:
        case ::manager::kGsPsmT8H:
            clutBytes2 = 0x400;
            break;  // 4007AED4
        case ::manager::kGsPsmT4:
        case ::manager::kGsPsmT4HL:
        case ::manager::kGsPsmT4HH:
            clutBytes2 = 0x40;
            break;  // 4007AED8
        default:
            break;
        }
        *std::strchr(reinterpret_cast<char*>(hdr2) + hdr2->clutOffset + clutBytes2, '.') = '\0';
    }

    TexClutRecord* const rec = static_cast<TexClutRecord*>(::kernel::iosMallocAlign(
        static_cast<::kernel::Partition>(mod->partition), 0x4c, 0x10));  // 4007AEF4/F8/FC/4007AF00
    rec->scaleLod = 1;                                                   // 4022df54
    rec->texObject = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(mod));
    rec->regPacket[1] = 0;
    rec->regPacket[0] = 0;
    rec->clutVram = 0;
    rec->texVram = 0;
    rec->pendingRequests = 0;
    {
        // 4022df70..4022dffc: the texture's name (the '.' already cut above).
        NtoHeader* const hdr3 = ::kernel::ps2mem::ps2ptr<NtoHeader>(mod->ntoHeader);
        int32_t nameOff = 0;
        switch (hdr3->format & ::manager::kNtoFormatPsmMask) {
        case ::manager::kGsPsmT8:
        case ::manager::kGsPsmT8H:
            nameOff = 0x400;
            break;
        case ::manager::kGsPsmT4:
        case ::manager::kGsPsmT4HL:
        case ::manager::kGsPsmT4HH:
            nameOff = 0x40;
            break;
        default:
            break;
        }
        const char* const texName = reinterpret_cast<const char*>(hdr3) + hdr3->clutOffset + nameOff;
        if (texName != nullptr && texName[0] == 'n' && texName[1] == 'n' &&
            std::strcmp(texName, "nn_fog_fractal_mip") == 0) {  // RETAIL .rodata 0x40326538
            rec->scaleLod = 0;
            hdr->lodK = -124;  // 4022dffc sw v0,144(s3)
        }
    }
    rec->strowY = 0;       // 4007AF24
    rec->strowX = 0;       // 4007AF28
    rec->unused_06 = 0;    // 4007AF2C
    rec->unused_02 = 0;    // 4007AF30
    rec->scrollIndex = 0;  // 4007AF34
    rec->scrollPhase = 0;  // 4007AF38

    uint32_t firstClut;                                    // v1
    switch (hdr->format & ::manager::kNtoFormatPsmMask) {  // 4007AF3C/40/44/48
    case ::manager::kGsPsmT8:
    case ::manager::kGsPsmT8H: {
        // 4007AF70..4007AFE4: three 0x400-byte CLUT copies into rec+0x40/0x44/0x48.
        uint8_t* buf = static_cast<uint8_t*>(::kernel::iosMallocAlign(static_cast<::kernel::Partition>(mod->partition),
                                                                      0x400, 0x10));    // 4007AF70..4007AF7C
        int32_t i = 0;                                                                  // 4007AF80 daddu s1,zero,zero
        rec->clutBuffers[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf));  // 4007AF88 sw v0,64(s0)
        uint32_t* slot = &rec->clutBuffers[1];                                          // 4007AF90 addiu s2,s0,68
        std::memcpy(buf, reinterpret_cast<uint8_t*>(hdr) + hdr->clutOffset, 0x400);     // 4007AF94/98/9C
        do {
            buf =
                static_cast<uint8_t*>(::kernel::iosMallocAlign(static_cast<::kernel::Partition>(mod->partition), 0x400,
                                                               0x10));                   // 4007AFA0..4007AFB0
            ++i;                                                                         // 4007AFB4 addiu s1,s1,1
            *slot = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf));             // 4007AFBC sw v0,0(s2)
            ++slot;                                                                      // 4007AFC0 addiu s2,s2,4
            std::memcpy(buf, reinterpret_cast<uint8_t*>(hdr) + hdr->clutOffset, 0x400);  // 4007AFC8/CC/D0
        } while (i < 2);  // 4007AFD4 slti / 4007AFD8 bnel
        firstClut = rec->clutBuffers[0];  // 4007AFE4 lw v1,64(s0)
        break;
    }
    case ::manager::kGsPsmT4:
    case ::manager::kGsPsmT4HL:
    case ::manager::kGsPsmT4HH: {
        // 4007AFE8..4007B05C: identical shape with 0x40-byte CLUTs.
        uint8_t* buf = static_cast<uint8_t*>(::kernel::iosMallocAlign(static_cast<::kernel::Partition>(mod->partition),
                                                                      0x40, 0x10));     // 4007AFE8..4007AFF4
        int32_t i = 0;                                                                  // 4007AFF8 daddu s1,zero,zero
        rec->clutBuffers[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf));  // 4007B000 sw v0,64(s0)
        uint32_t* slot = &rec->clutBuffers[1];                                          // 4007B008 addiu s2,s0,68
        std::memcpy(buf, reinterpret_cast<uint8_t*>(hdr) + hdr->clutOffset, 0x40);      // 4007B00C/10/14
        do {
            buf = static_cast<uint8_t*>(::kernel::iosMallocAlign(static_cast<::kernel::Partition>(mod->partition), 0x40,
                                                                 0x10));                // 4007B018..4007B028
            ++i;                                                                        // 4007B02C addiu s1,s1,1
            *slot = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buf));            // 4007B034 sw v0,0(s2)
            ++slot;                                                                     // 4007B038 addiu s2,s2,4
            std::memcpy(buf, reinterpret_cast<uint8_t*>(hdr) + hdr->clutOffset, 0x40);  // 4007B040/44/48
        } while (i < 2);  // 4007B04C slti / 4007B050 bnel
        firstClut = rec->clutBuffers[0];  // 4007B05C lw v1,64(s0)
        break;
    }
    default: {
        int32_t i = 1;                          // 4007B060 addiu s1,zero,1
        uint32_t* slot = &rec->clutBuffers[2];  // 4007B064 addiu v0,s0,72
        do {
            --i;
            *slot = 0;
            --slot;
        } while (i >= 0);
        firstClut = rec->clutBuffers[0];
        break;
    }
    }

    rec->clutPixels = firstClut;                                                // 4007B090 sw v1,12(s0)
    hdr->clutRecord = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rec));  // 4007B09C sw s0,12(s3)
    return static_cast<int32_t>(reinterpret_cast<uintptr_t>(hdr));              // 4007B088 daddu v0,s3,zero
}
// The texture-list head is sect 6 0x40309A80 + LO16 -684 = 0x4030FD54 (addiu sign-extends);
// its one host storage is link/link_globals.cpp texObjListHead, which the tex_init.h walk reads.
extern "C" int32_t texObjListHead;

// Exact port of texInitialize (PREVIEW MANAGER 0x4022CB58)
// UPGRADED: mods -- texInitialize is hookable
inline void texInitialize(TexObject* tex_obj, NtoSheetData* mgr_obj) {
    AOM_MOD_HOOK(texInitialize, tex_obj, mgr_obj);
    buildTextureClutRecord(tex_obj);  // 4007CB6C jal -- ONE argument (see the port above); result unused here

    NtoHeader* base = ::kernel::ps2mem::ps2ptr<NtoHeader>(tex_obj->ntoHeader);             // 4007CB74
    TexClutRecord* node_base = ::kernel::ps2mem::ps2ptr<TexClutRecord>(base->clutRecord);  // 4007CB84
    node_base->node30.clutRecord = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node_base));
    TexListNode* node = &node_base->node30;

    // Initialize node
    node->unused_linked = 1;
    node->prev = 0;
    const std::uint32_t list_head = static_cast<std::uint32_t>(texObjListHead);  // 4007cba4
    node->next = list_head;
    if (list_head != 0) {
        ::kernel::ps2mem::ps2ptr<TexListNode>(list_head)->prev =
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(node));
    }
    texObjListHead = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(node));  // 4007cbc0

    constexpr int32_t texModuleGroup = static_cast<int32_t>(cell::manager::texModuleGroup);  // sect13 + 0x1660
    ::kernel::isysAddGroupWithLinkParam(static_cast<int32_t>(reinterpret_cast<uintptr_t>(tex_obj)), texModuleGroup, 0,
                                        0);

    if (mgr_obj) {
        mgr_obj->texObj = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(tex_obj));
        uint32_t count = mgr_obj->loadCount;
        mgr_obj->loadCount = count + 1;
    }
}

// Forward declarations for USB device frame processing
