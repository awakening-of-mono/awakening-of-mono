#pragma once
#include "gcmaingp_task_decl.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace manager {
inline int32_t GetGeometryPointerObject(::manager::GeometryPointer* geo);
}

namespace gamecore {

// Global path info table (relocated address unknown — stored at RAM offset from GAMECORE base)
struct PathInfoEntry {
    int32_t fields[9];  // 0x3c-0x5c from source object (9 words = 0x24 bytes)
};

struct PathInfoTable {
    int32_t count;              // +0x90: number of entries
    int32_t total;              // +0x94: accumulated sum from field[1] of all entries
    PathInfoEntry entries[10];  // Variable-length array (max size unknown)
};

// Exact port of linkObjectHierarchy (RETAIL GAMECORE 0x4010AA00)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40109F68 -- an object whose geometry parent is a type-4 character also counts as the player's mount
// UPGRADED: mods -- linkObjectHierarchy is hookable
inline void linkObjectHierarchy(intptr_t groupArg) {
    AOM_MOD_HOOK(linkObjectHierarchy, groupArg);
    const int32_t group = static_cast<int32_t>(groupArg);  // a0 -> s5
    bool linkedPlayer = false;                             // s7 = 0

    int32_t currentObj = ::kernel::isysGroupForFirst(group);  // lw s5,0(s2) folded into the host iterator
    if (currentObj == 0)
        return;  // no Exit

    do {
        ::manager::LayoutClass* const layoutClass =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(currentObj)));
        const bool hasGeometry = layoutClass != 0 && layoutClass->hasGeometryPointer != 0;

        if (hasGeometry) {
            // Move this object after its legal geometry parent.
            const int32_t parentObj = SCRGetGetGeometryPointerLegalParentObj(&layoutClass->geometryPointer);
            if (parentObj != 0) {
                int32_t scanObj = currentObj;  // s0 = s2
                while (scanObj != parentObj) {
                    scanObj = ::kernel::isysGetGroupSrhNext(scanObj);
                    if (scanObj == 0)
                        break;
                }
                if (scanObj != 0) {
                    ::kernel::_isysDeleteGroup(currentObj, group, 0);
                    ::kernel::isysAddGroupRelativeWithLinkParam(currentObj, group, scanObj, 1, 0, 0);
                }
            }
        } else if (!linkedPlayer) {
            // No geometry -> pair the player with its mount/boss, once per call.
            ::manager::CharacterClass* const charClass =
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(currentObj)));
            if (charClass != 0 && charClass->characterType == ::manager::kCharacterTypePlayer) {
                int32_t targetObj = 0;         // s3 (the node, s4, is the host object)
                int32_t scanObj = currentObj;  // s0 = s2
                while (scanObj != 0) {
                    ::manager::CharacterClass* const scanClass =
                        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scanObj)));
                    bool match = false;
                    if (scanClass != 0) {
                        const uint16_t type = static_cast<uint16_t>(scanClass->characterType);  // lhu
                        match = static_cast<uint32_t>(type - 3u) < 2u;                          // addiu -3; sltiu 2
                    }
                    if (!match) {
                        ::manager::LayoutClass* const scanLayout = ::manager::GetLayoutClass(
                            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scanObj)));
                        if (scanLayout != 0 && scanLayout->hasGeometryPointer != 0) {
                            const int32_t geoObj = ::manager::GetGeometryPointerObject(&scanLayout->geometryPointer);
                            ::manager::CharacterClass* const geoClass = ::manager::GetCharacterClass(
                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoObj)));
                            match = geoClass != 0 && geoClass->characterType == ::manager::kCharacterTypeColossus;
                        }
                    }
                    if (match)
                        targetObj = scanObj;  // keeps the LAST match
                    scanObj = ::kernel::isysGetGroupSrhNext(scanObj);
                }
                if (targetObj != 0) {
                    linkedPlayer = true;  // s8 = 1
                    ::kernel::_isysDeleteGroup(currentObj, group, 0);
                    ::kernel::isysAddGroupRelativeWithLinkParam(currentObj, group, targetObj, 1, 0, 0);
                }
            }
        }

        const int32_t nextObj = ::kernel::isysGroupForNext(currentObj);
        if (nextObj == 0)
            break;
        currentObj = nextObj;
    } while (true);

    if (currentObj != 0) {
        ::kernel::isysGroupForExit(currentObj);  // tail call
    }
}

}  // namespace gamecore
