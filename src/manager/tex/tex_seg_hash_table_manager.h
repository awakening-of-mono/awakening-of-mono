#pragma once
#include <cstdint>
#include <cstring>
#include "../debug/dsys_file_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

namespace manager {

// Exact port of texSegHashTableManager (PREVIEW MANAGER 0x402D7240)
// Name invented: not in the binary
// UPGRADED: mods -- texSegHashTableManager is hookable
// Texture segment object hash table manager.
// Extent: 0x40127240..0x401273B4 (93 instructions)
inline void texSegHashTableManager(uint32_t arg) {
    AOM_MOD_HOOK(texSegHashTableManager, arg);
    // Forward declarations
    uint32_t sheetFsGetStageTexSegTexSegDef(int index);
    void sheetFsSetStageTexSegTexSegDef(int index, uint32_t value);
    void sheetMgrReleaseCollected();

    // Allocate 4160-byte stack frame (4096 for hash table + 64 for saved registers)
    // Low-4GB arena: hash_table goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_hash_table =
        ::kernel::ps2mem::createPartition(sizeof(uint32_t) * 1025, 0x10);
    uint32_t* const hash_table = reinterpret_cast<uint32_t*>(s_hash_table);

    const uint32_t s4 = arg;

    // 0x40127268: Call sheetFsGetStageTexSegTexSegDef
    const uint32_t texSegDef = sheetFsGetStageTexSegTexSegDef(static_cast<int>(arg));

    // 0x40127274..0x40127294: Clear 4 global variables (NOBITS base 0x4031B200 + offsets)
    reinterpret_cast<uint32_t&>(segLoadListTail()) = 0;    // +0xa400
    ::segLoadListHead() = 0;                               // +0xa3fc
    ::segInitListHead() = 0;                               // +0xa404
    reinterpret_cast<uint32_t&>(::segInitListTail()) = 0;  // +0xa408

    // 0x40127290: memset(hash_table, 0, 4096)
    std::memset(hash_table, 0, 4096);

    // 0x40127298..0x401272A8: Extract object and check flag
    const uint32_t descSheet =
        static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::SheetModule>(texSegDef)->desc);
    const uint32_t module = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(descSheet)->owner;
    const uint32_t flags = static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::SheetModule>(module)->flags);

    int32_t status;  // a5 in assembly

    if ((flags >> 19) & 1) {
        // 0x401272B4: Object has special flag set
        status = -2;
    } else {
        // 0x401272C8..0x40127320: Hash table insertion with linear probing
        const uint32_t tableBase = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(hash_table));
        uint32_t hash_idx = (module >> 4) & 0x3FFu;  // a1/a5
        uint32_t offset = hash_idx << 2;             // a0

        // 0x401272D4: Jump to 0x401272FC (delay slot sets v1)
        uint32_t slot_ptr = tableBase + offset;  // v1

        // 0x401272FC: Check if slot is empty
        uint32_t slot_val = *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(slot_ptr));
        bool found_flag = false;  // a2 reused as flag

        while (slot_val != 0) {
            // 0x40127300: Slot occupied, check if it matches (delay slot: a2 = offset)
            // 0x401272E0: Reload slot and check match
            const uint32_t check_ptr = offset + tableBase;
            const uint32_t check_val = *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(check_ptr));

            if (check_val == module) {
                // 0x401272C0: Found match
                found_flag = true;
                break;
            }

            // 0x401272EC..0x401272F8: Try next slot (linear probing with wraparound)
            hash_idx = (hash_idx + 1) & 0x3FFu;
            offset = hash_idx << 2;
            slot_ptr = tableBase + offset;
            slot_val = *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(slot_ptr));
        }

        if (!found_flag) {
            // 0x40127308..0x40127320: Found empty slot - insert object and link into global list
            *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(slot_ptr)) = module;

            const uint32_t list_head_ptr = cell::manager::segLoadListHead;
            const uint32_t old_head =
                *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(list_head_ptr));
            ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(module)->nextLoad = static_cast<int32_t>(old_head);
            *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(list_head_ptr)) = module;

            // 0x4012732C: Store object at sp+0x1000 (hash_table[1024])
            hash_table[1024] = module;
            status = 1;
        } else {
            // 0x40127328: Object already exists
            status = -1;
        }
    }

    // 0x40127334..0x4012737C: If status == 1, add to secondary linked list and call sheetCollectImportsRecursive
    if (status == 1) {
        const uint32_t obj = hash_table[1024];

        // 0x40127344: Clear obj+0x50
        ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(obj)->nextInit = 0;

        // 0x40127348..0x4012736C: Link into list at 0x40325604/0x40325608
        const uint32_t list_ptr = cell::manager::segInitListHead;
        const uint32_t list_head = *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(list_ptr));

        if (list_head == 0) {
            // Empty list - set as head
            *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(list_ptr)) = obj;
        } else {
            // Non-empty list - append to tail
            const uint32_t tail = reinterpret_cast<const uint32_t&>(::segInitListTail());
            ::kernel::ps2mem::ps2ptr<::manager::SheetModule>(tail)->nextInit = static_cast<int32_t>(obj);
        }
        reinterpret_cast<uint32_t&>(::segInitListTail()) = obj;  // Update tail

        // 0x40127378: Call sheetCollectImportsRecursive
        const uint32_t obj_root =
            static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<const ::manager::SheetModule>(texSegDef)->desc);
        sheetCollectImportsRecursive(static_cast<int32_t>(obj_root), 0, hash_table);
    }

    // 0x40127380: Call sheetMgrReleaseCollected
    sheetMgrReleaseCollected();

    // 0x4012738C: Call sheetFsSetStageTexSegTexSegDef(s4, 0)
    sheetFsSetStageTexSegTexSegDef(static_cast<int>(s4), 0);
}

}  // namespace manager
