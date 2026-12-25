#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// _ColObjDef (sheet colobj_def, 0x50, no refs): the record LayoutClass::collisionEntry addresses (NICO.DAT
// SH_ColObjDefKITE: +0 -> "col/obj_bird_B_coli.clb", +0xC 100, +0x10 sixteen 0/1 words).
struct ColObjDef {
    std::uint32_t fileName;  // the .clb path  // guess
    std::uint8_t pad04[0x8];
    std::int16_t collisionDepth;  // EntryObjectManagerCollisionGroup's sort depth (lh)  // guess
    std::uint8_t pad0E[0x2];
    std::int32_t groupEnable[16];  // EntryObjectManagerCollisionGroup joins object-manager group i when set  // guess
};
static_assert(offsetof(ColObjDef, fileName) == 0x0);
static_assert(offsetof(ColObjDef, collisionDepth) == 0xC);
static_assert(offsetof(ColObjDef, groupEnable) == 0x10);
static_assert(sizeof(ColObjDef) == 0x50);

}  // namespace manager
