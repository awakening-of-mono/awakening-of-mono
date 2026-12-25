#pragma once

// Exact port of GetGeometryPointerSurfaceAttribute (PREVIEW MANAGER 0x402ac9f8):
void GetGeometryPointerSurfaceAttribute(uint64_t* out, const ::manager::GeometryPointer* geo);

// Exact port of initColObjResource (PREVIEW MANAGER 0x4027e2e8):
// UPGRADED: mods -- initColObjResource is hookable
//   Complex collision data structure lookup.
//   Extracts index from packed data, navigates through pointer chains,
//   and returns pointer to data field at offset +8 or nullptr.
inline void* initColObjResource(uint8_t* base) {
    AOM_MOD_HOOK(initColObjResource, base);
    // Load packed data from base
    uint32_t packed = *reinterpret_cast<uint32_t*>(base);

    // Extract lower 18 bits as mask (0x3ffff)
    uint32_t mask = packed & ::kernel::ps2mem::kBackRefOffsetMask;

    uint8_t* node = nullptr;
    if (mask != 0) {
        node = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(*reinterpret_cast<const uint32_t*>(base - mask)));  // 400ce304 lw a0,0(a0)
    }

    if (node == nullptr || reinterpret_cast<uintptr_t>(node) ==
                               static_cast<uintptr_t>(static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))) {
        return nullptr;
    }

    // Extract index from bits 18-29 (shift right 18, mask 0xfff)
    uint32_t index = (packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;

    // Load structure fields
    uint8_t* struct1 = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 400ce320 lw
        reinterpret_cast<const ::kernel::SheetHeader*>(node)->type.addr));
    uint8_t* dataBase = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(  // 400ce328 lw
        reinterpret_cast<const ::kernel::SheetHeader*>(node)->dataAdrs));
    uint32_t stride = reinterpret_cast<const ::kernel::SheetType*>(struct1)->recordSize;

    // Compute element pointer: dataBase + index * stride
    uint8_t* element = dataBase + (index * stride);

    // colobj_def's load slot is at +0 (descriptor entry 0), so +8 is the loaded resource.
    if (element == nullptr) {
        return nullptr;
    }
    return reinterpret_cast<void*>(static_cast<uintptr_t>(  // 400ce34c lw
        static_cast<uint32_t>(reinterpret_cast<const ::kernel::SheetEntryLoadSlot*>(element)->result)));
}
