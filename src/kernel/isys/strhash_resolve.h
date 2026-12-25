#pragma once
// MakeStrHashValue — exact port (KERNEL 0x4001E1C8)
// searchSymbol — exact port of isysSearchSymbol (KERNEL 0x400096F8)

#include <cstdint>
#include <cstring>
#include "../memory/ps2_memory.h"  // ps2mem::mallocAlign -- the rootPtn arena
#include "str_hash_key_struct.h"
#include "elf_info_header_struct.h"

namespace kernel {

// Exact port of AddStrHashKey (PREVIEW KERNEL 0x4001E180):
// UPGRADED: mods -- AddStrHashKey is hookable
extern "C" inline void AddStrHashKey(std::int32_t table_ptr, std::int32_t entry_ptr) {
    AOM_MOD_HOOK(AddStrHashKey, table_ptr, entry_ptr);
    std::uint32_t table = static_cast<std::uint32_t>(table_ptr);
    std::uint32_t entry = static_cast<std::uint32_t>(entry_ptr);

    // Load table fields
    std::uint32_t size = ::kernel::ps2mem::ps2ptr<StrHashRoot>(table)->bucketCount;
    std::uint32_t buckets = ::kernel::ps2mem::ps2ptr<StrHashRoot>(table)->buckets;

    StrHashKey* const key = ::kernel::ps2mem::ps2ptr<StrHashKey>(entry);
    std::uint32_t hash = key->strHashValue;

    // Compute bucket index: hash & (size - 1)
    std::uint32_t mask = size - 1;
    std::uint32_t index = hash & mask;
    std::uint32_t bucket_addr = buckets + (index * 4);

    // Load old head of chain
    std::uint32_t old_head = *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(bucket_addr));

    // Link entry into chain: entry->next = old_head
    key->next = old_head;

    // Update bucket head: buckets[index] = entry
    *::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(bucket_addr)) = entry;
}

// Exact port of SearchStrHashKey (PREVIEW KERNEL 0x4001E280):
// UPGRADED: mods -- SearchStrHashKey is hookable
inline int32_t SearchStrHashKey(int32_t hashTablePtr, uint32_t hashKey) {
    AOM_MOD_HOOK(SearchStrHashKey, hashTablePtr, hashKey);
    if (hashTablePtr == 0)
        return 0;
    auto* table = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(hashTablePtr));
    int32_t bucketCount = table[0];  // 4001e280 lw v0,0(a0) -- the bucket COUNT
    int32_t bucketsPtr = table[1];   // 4001e284 lw v1,4(a0)
    if (bucketCount <= 0 || bucketsPtr == 0)
        return 0;

    int32_t index = static_cast<int32_t>(hashKey & static_cast<uint32_t>(bucketCount - 1));
    int32_t entryPtr = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(bucketsPtr + index * 4));

    while (entryPtr != 0) {
        const StrHashKey* const entry = ::kernel::ps2mem::ps2ptr<const StrHashKey>(static_cast<uint32_t>(entryPtr));
        if (entry->strHashValue == hashKey)
            return entryPtr;
        entryPtr = static_cast<int32_t>(entry->next);  // next in chain
    }
    return 0;
}

// Exact port of MakeStrHashValue (PREVIEW KERNEL 0x4001E1C8)
// UPGRADED: mods -- MakeStrHashValue is hookable
inline uint32_t MakeStrHashValue(const char* str) {
    AOM_MOD_HOOK(MakeStrHashValue, str);
    if (str == nullptr)
        return 0;  // 0x4001E1E8
    if (std::strcmp("NULL", str) == 0)
        return 0;                                                           // 0x4001E1FC..0x4001E20C
    uint32_t hash = 0;                                                      // s3
    const uint32_t k = 77;                                                  // s4 = 0x4D
    const size_t n = std::strlen(str);                                      // strlen (0x4001E22C)
    for (int outer = 0; outer < 2; ++outer) {                               // slti s2,2 (two passes)
        size_t i = static_cast<size_t>(outer);                              // s0 = s2
        while (i < n) {                                                     // sltu s0, strlen
            uint32_t prod = hash * k;                                       // mult a0, s3, s4 (low 32)
            int32_t c = static_cast<int32_t>(static_cast<int8_t>(str[i]));  // lb (sign-extended)
            hash = prod + static_cast<uint32_t>(c - 45);                    // s3 = a0 + (char - 0x2D)
            i += 2;                                                         // addiu s0,s0,2
        }
    }
    return hash;
}

namespace xff2sym {

// gSymbolHash: KERNEL .bss (0x40036C40) + 0xDE58 -- InitDld 40009618/24, the import pass
// 4000800c/10 and registerModuleExportSymbols all spell it `lui 0x0001 / addiu -8616` against section 11.
constexpr uint32_t kSymbolHash = cell::kernel::symbolHash;

// Rule 4(b) host glue: the node registerModuleExportSymbols builds for one export, {hash, 0, symEntry,
// next} with symEntry+4 = the resident address, for an export the host placed itself.
// Inserted with AddStrHashKey, which PREPENDS, so the newest registration of a name wins.
// UNRECOVERABLE: the partition. The binary allocates a module's node array from that module's
// own partition (registerModuleExportSymbols a1), and these host placements have none. Choice: rootPtn
// (0x40032D38), the partition InitDld builds the table from.
inline void registerResolvedSymbol(uint32_t hash, uint32_t residentAddr) {
    if (hash == 0)
        return;  // hash 0 = the NULL sentinel
    auto* rec = static_cast<uint32_t*>(ps2mem::mallocAlign(::kernel::rootPtn, 0x20, 0x10));
    if (rec == nullptr)
        return;
    const uint32_t node = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rec));
    rec[0] = hash;         // node+0x0 key
    rec[1] = 0;            // node+0x4 user-list head
    rec[2] = node + 0x10;  // node+0x8 symEntry
    rec[3] = 0;            // node+0xC next (set by the insert)
    rec[4] = 0;
    rec[5] = residentAddr;  // symEntry+0x4 resident address
    rec[6] = 0;
    rec[7] = 0;
    AddStrHashKey(static_cast<int32_t>(kSymbolHash), static_cast<int32_t>(node));
}

inline void registerResolvedSymbolByName(const char* name, uint32_t residentAddr) {
    registerResolvedSymbol(::kernel::MakeStrHashValue(name), residentAddr);
}

// Same insert: with the prepend there is no first-wins registration left to override.
inline void registerResolvedSymbolOverwrite(uint32_t hash, uint32_t residentAddr) {
    registerResolvedSymbol(hash, residentAddr);
}

inline void registerResolvedSymbolByNameOverwrite(const char* name, uint32_t residentAddr) {
    registerResolvedSymbol(::kernel::MakeStrHashValue(name), residentAddr);
}

}  // namespace xff2sym

// Exact port of isysSearchSymbol (PREVIEW KERNEL 0x400096F8). Returns 1 if resolved
// UPGRADED: mods -- isysSearchSymbol is hookable
inline int32_t isysSearchSymbol(int32_t* out, uint32_t hash) {
    AOM_MOD_HOOK(isysSearchSymbol, out, hash);
    if (hash == 0) {  // 0x40009704 bne a1,zero (fall-through)
        if (out)
            *out = 0;  // 0x4000970c sw zero,0(s0)
        return 1;      // 0x40009714 addiu v0,zero,1
    }
    const int32_t node = SearchStrHashKey(static_cast<int32_t>(xff2sym::kSymbolHash), hash);  // 0x4000971c
    if (node == 0)
        return 0;  // 0x40009728 node == 0 -> sltu v0,zero,0 = 0
    const uint32_t symEntry =
        ::kernel::ps2mem::ps2ptr<const StrHashKey>(static_cast<std::uint32_t>(node))->symbol;  // 0x40009730 lw v0,8(a0)
    if (out)
        *out = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<const ElfInfoSymbol>(symEntry)->value);  // 0x40009734/38 lw v1,4(v0) / sw v1,0(s0)
    return 1;                                       // 0x4000973c sltu v0,zero,node
}

namespace xff2sym {

inline bool resolveExternal(uint32_t nameHash, uint32_t& resolvedAddr) {
    int32_t v = 0;
    if (::kernel::isysSearchSymbol(&v, nameHash) == 1 && nameHash != 0) {
        resolvedAddr = static_cast<uint32_t>(v);
        return true;
    }
    return false;
}

}  // namespace xff2sym
}  // namespace kernel
