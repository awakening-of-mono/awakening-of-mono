#pragma once

#include "../kernel_decls.h"
#include "../memory/ps2_memory.h"
#include "str_hash_key_struct.h"

// BODY FRAGMENT: expanded from kernel_decls.h INSIDE `namespace kernel`, after
// SearchStrHashKey/iosMallocAlign/iosFree are declared. Do NOT open a namespace here --
// that would nest kernel::kernel and make unqualified `kernel` ambiguous across gamecore.

// Exact port of relocWorkerModuleObj (PREVIEW KERNEL 0x40007988)
// Name invented: not in the binary
// the relocation worker (PREVIEW KERNEL 0x40007988), a0 = module obj.
// relocateFlag != 0 re-applies every record through the boot-ELF RelocateCode (400079bc);
// 0 re-applies only the records obj+0x30/+0x34 lists whose symbol isysResolve marked (+0x0D),
// through ResolveRelocation (40007a6c).  Both passes then clear the marks.
inline void relocWorkerModuleObj(int32_t obj, bool relocateFlag) {
    auto W = [](uint32_t a) -> uint32_t& { return *ps2mem::ps2ptr<uint32_t>(a); };
    const IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<const IsysModuleObj>(static_cast<uint32_t>(obj));
    if (mo->flags & kIsysModPrelinked)
        return;                         // 400079a8
    const uint32_t desc = mo->elfInfo;  // 400079b8
    const ElfInfoHeader* const hdr = ps2mem::ps2ptr<ElfInfoHeader>(desc);
    if (relocateFlag) {
        RelocateCode(static_cast<int32_t>(desc));                   // 400079bc
    } else if (hdr->importCount != 0) {                             // 40007a14
        const uint32_t tbl = mo->undefRelocs;                       // 40007a2c
        int32_t n = static_cast<int32_t>(mo->undefRelocCount) - 1;  // 40007a1c/24
        for (uint32_t e = tbl; n != -1; --n, e += 8) {
            const uint32_t relTab = W(e + 0), index = W(e + 4);  // 40007a38/40
            const ElfInfoRelocationElement* const rec =
                ps2mem::ps2ptr<ElfInfoRelocationElement>(ps2mem::ps2ptr<ElfInfoRelocation>(relTab)->elements) +
                index;  // 40007a44..4c
            const ElfInfoSymbol* const sym =
                ps2mem::ps2ptr<ElfInfoSymbol>(hdr->symbols) + (rec->info >> 8);  // 40007a50..5c
            if (sym->other != 0)                                                 // 40007a60
                ResolveRelocation(static_cast<int32_t>(desc), static_cast<int32_t>(relTab),
                                  static_cast<int32_t>(index));  // 40007a6c
        }
    }
    const uint32_t count = hdr->importCount;
    if (count == 0)
        return;  // 400079c8 / 40007a98
    ElfInfoSymbol* const symBase = ps2mem::ps2ptr<ElfInfoSymbol>(hdr->symbols);
    uint32_t idx = hdr->importTable;
    for (uint32_t i = 0; i < count; ++i, idx += 4)
        symBase[W(idx)].other = 0;  // 400079e8.. / 40007aa8..
}

// Exact port of isysResolveImports (PREVIEW KERNEL 0x40007F78)
// (95 of 95 instructions):
// Name invented: not in the binary
// UPGRADED: mods -- isysResolveImports is hookable
//   Parameters (UNRECOVERABLE: PS2 EABI independent pools):
//     a0 = module object pointer (has +40 offset to link array)
//     Chose (int32,int32,int32,int32) to match call sites.
//
//   Module descriptor layout (@a3, +28 of a0):
//     +0x1C (28): import count
//     +0x20 (32): import entry pointer array
//     +0x28 (40): symbol table base pointer
//
//   Per-import entry (stride 0x10):
//     +0x00: precomputed name hash
//     +0x04: symbol entry pointer
//     +0x0D: resolved flag (byte, set to 1 when resolved)
//
//   Link structure (stride 0x10, base at module+40):
//     +0x00: hash table pointer
//     +0x04: symbol entry pointer
//     +0x08: linked list link (high bit = flag, low 31 bits = pointer)
//     +0x0C: linked list next
//
//   SearchStrHashKey (0x4001e280) returns node with layout:
//     +0x04: user-list head
//     +0x08: pointer to symbol entry whose +0x04 is the resolved address
//
//   Symbol entry layout:
//     +0x04: resolved resident address (or DldSysUndefSymbol @0x40032f84)
//     +0x0D: resolved flag (byte)
//
inline std::int32_t isysResolveImports(std::int32_t module, std::int32_t a1_arg, std::int32_t a2_arg, std::int32_t a3) {
    AOM_MOD_HOOK(isysResolveImports, module, a1_arg, a2_arg, a3);
    std::uint32_t saved_a2 = 0;
    std::int32_t node = 0;
    // Register variables declared once at function scope
    std::int32_t v0, v1, a0, a1, tagMask;
    std::int32_t importRec, importsLeft, importIndexPtr, resolvedCount, resolvedValue, s6, hashKeyTag;
    ElfInfoSymbol* importSym = nullptr;
    const ElfInfoHeader* desc;
    const IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<const IsysModuleObj>(static_cast<std::uint32_t>(module));

    v1 = static_cast<std::int32_t>(mo->elfInfo);
    desc = ps2mem::ps2ptr<ElfInfoHeader>(static_cast<std::uint32_t>(v1));

    importsLeft = static_cast<std::int32_t>(desc->importCount);

    resolvedCount = 0;
    if (importsLeft == 0) {
        return resolvedCount;
    }

    a1 = static_cast<std::int32_t>(desc->symbols);

    importsLeft = importsLeft - 1;

    v0 = -1;

    std::int32_t sp_0 = a1;

    importRec = static_cast<std::int32_t>(mo->importRecords);

    if (importsLeft == v0) {
        return resolvedCount;
    }

    importIndexPtr = static_cast<std::int32_t>(desc->importTable);

    // 40007fd0-40007fe0: constants
    tagMask = 0x7FFFFFFF;
    hashKeyTag = static_cast<std::int32_t>(0x80000000);
    s6 = 1;

    std::int32_t* p_undefsym = &::gamecore::DldSysUndefSymbol;

    // LOOP: for each import
    while (true) {
        v0 = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<uint32_t>(importIndexPtr));

        v1 = sp_0;

        v0 = v0 << 4;

        a0 = *p_undefsym;

        importSym = ps2mem::ps2ptr<ElfInfoSymbol>(static_cast<std::uint32_t>(v1 + v0));

        v1 = static_cast<std::int32_t>(importSym->value);

        if (v1 == a0) {
            a1 = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(importRec + 0));

            a0 = static_cast<std::int32_t>(cell::kernel::symbolHash);  // gSymbolHash

            saved_a2 = static_cast<std::uint32_t>(tagMask);
            node = SearchStrHashKey(a0, static_cast<std::uint32_t>(a1));

            a1 = node;

            tagMask = static_cast<std::int32_t>(saved_a2);

            if (a1 != 0) {
                v0 = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<StrHashKey>(static_cast<std::uint32_t>(a1))->symbol);

                resolvedValue = static_cast<std::int32_t>(
                    ps2mem::ps2ptr<const ElfInfoSymbol>(static_cast<std::uint32_t>(v0))->value);

                a0 = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(importRec + 8));

                if (a0 != 0) {
                    v0 = a0 & hashKeyTag;

                    v1 = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(importRec + 12));

                    if (v0 != 0) {
                        v0 = a0 & tagMask;
                        *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(v0 + 4)) = v1;
                    } else {
                        *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<uint32_t>(a0 + 12)) = v1;
                    }

                    if (v1 != 0) {
                        *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<uint32_t>(v1 + 8)) = a0;
                    }

                    v1 = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(importRec + 4));

                    *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(importRec + 12)) = 0;

                    *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(importRec + 8)) = 0;

                    ElfInfoSymbol* const v1sym = ps2mem::ps2ptr<ElfInfoSymbol>(static_cast<std::uint32_t>(v1));

                    v1sym->other = static_cast<std::uint8_t>(s6);

                    v0 = *p_undefsym;

                    v1sym->value = static_cast<std::uint32_t>(v0);
                }

                v1 = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<StrHashKey>(static_cast<std::uint32_t>(a1))->firstImport);

                v0 = a1 | hashKeyTag;

                *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(importRec + 8)) = v0;

                *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(importRec + 12)) = v1;

                ::kernel::ps2mem::ps2ptr<StrHashKey>(static_cast<std::uint32_t>(a1))->firstImport =
                    static_cast<std::uint32_t>(importRec);

                if (v1 != 0) {
                    *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<uint32_t>(v1 + 8)) = importRec;
                }

                importSym->other = static_cast<std::uint8_t>(s6);

                importSym->value = static_cast<std::uint32_t>(resolvedValue);
            }
            v1 = importSym->other;

            v0 = resolvedCount + 1;

            if (v1 != 0) {
                resolvedCount = v0;
            }
        }
        importsLeft = importsLeft - 1;

        v1 = -1;

        importIndexPtr = importIndexPtr + 4;

        if (importsLeft == v1) {
            break;
        }

        importRec = importRec + 16;
    }

    return resolvedCount;
}

// Exact port of isysCollectUndefSymbols (PREVIEW KERNEL 0x400080F8)
// (98 of 98 instructions):
// Name invented: not in the binary
// UPGRADED: mods -- isysCollectUndefSymbols is hookable
inline void isysCollectUndefSymbols(std::int32_t outList, std::int32_t partition, std::int32_t modDesc) {
    AOM_MOD_HOOK(isysCollectUndefSymbols, outList, partition, modDesc);
    // Register variables
    std::int32_t v0, v1, a0, a1;
    std::int32_t s0, symbolTable;
    const ElfInfoHeader* s1;
    std::int32_t relocsLeft, t1, t2, t3, t4, t5;
    std::uint32_t a2, elementsLeft, relocAddr, outCursor;
    const ElfInfoRelocation* reloc;
    const ElfInfoRelocationElement* element;

    // Prologue: 32-byte stack frame
    // 400080f8-40008110: save registers

    s0 = outList;
    s1 = ps2mem::ps2ptr<const ElfInfoHeader>(static_cast<std::uint32_t>(modDesc));

    *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(s0 + 0)) = 0;

    *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(s0 + 4)) = 0;

    v0 = static_cast<std::int32_t>(s1->importCount);

    if (v0 == 0) {
        return;
    }

    a0 = partition;  // 40008124 daddu a0,a1,zero (delay slot)

    relocsLeft = static_cast<std::int32_t>(s1->relocCount);

    v0 = -1;

    symbolTable = static_cast<std::int32_t>(s1->symbols);

    relocsLeft = relocsLeft - 1;

    if (relocsLeft != v0) {
        reloc = ps2mem::ps2ptr<const ElfInfoRelocation>(s1->relocs);

        // 40008140-40008148: constants
        t4 = 4;
        t3 = 9;
        t2 = -1;

        // FIRST PASS: count matching entries
        while (true) {
            v0 = static_cast<std::int32_t>(reloc->type);

            if (v0 == t4 || v0 == t3) {
                a1 = static_cast<std::int32_t>(reloc->count);

                a1 = a1 - 1;

                if (static_cast<std::int32_t>(a1) != t2) {
                    a2 = reloc->elements;

                    t1 = -1;

                    // Inner loop: scan inner entries
                    while (true) {
                        v0 = static_cast<std::int32_t>(ps2mem::ps2ptr<const ElfInfoRelocationElement>(a2)->info);

                        v0 = static_cast<std::uint32_t>(v0) >> 8;

                        v0 = v0 << 4;

                        v0 = v0 + symbolTable;

                        v1 = ps2mem::ps2ptr<const ElfInfoSymbol>(static_cast<std::uint32_t>(v0))->sectionIndex;

                        if (v1 == 0) {
                            v0 = *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(s0 + 0));

                            v0 = v0 + 1;

                            *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(s0 + 0)) = v0;
                        }

                        a1 = a1 - 1;

                        if (static_cast<std::int32_t>(a1) == t1) {
                            break;
                        }

                        a2 = a2 + 8;
                    }
                }
            }
            relocsLeft = relocsLeft - 1;

            if (relocsLeft == t2) {
                break;
            }

            reloc = reloc + 1;
        }
    }
    a1 = static_cast<std::uint32_t>(*::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(s0 + 0)));

    a2 = 4;

    a1 = a1 << 3;
    v0 = static_cast<std::int32_t>(reinterpret_cast<uintptr_t>(
        iosMallocAlign(static_cast<Partition>(a0), static_cast<std::size_t>(a1), static_cast<std::size_t>(a2))));

    v1 = -1;

    *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(s0 + 4)) = v0;

    outCursor = static_cast<std::uint32_t>(v0);

    relocsLeft = static_cast<std::int32_t>(s1->relocCount);

    relocsLeft = relocsLeft - 1;

    if (relocsLeft == v1) {
        return;
    }

    relocAddr = s1->relocs;

    // 400081e8-400081f0: constants
    t5 = 4;
    t4 = 9;
    t3 = -1;

    // SECOND PASS: populate array
    while (true) {
        v0 = static_cast<std::int32_t>(ps2mem::ps2ptr<const ElfInfoRelocation>(relocAddr)->type);

        if (v0 == t5 || v0 == t4) {
            elementsLeft = ps2mem::ps2ptr<const ElfInfoRelocation>(relocAddr)->count;

            t1 = 0;

            elementsLeft = elementsLeft - 1;

            if (static_cast<std::int32_t>(elementsLeft) != t3) {
                element = ps2mem::ps2ptr<const ElfInfoRelocationElement>(
                    ps2mem::ps2ptr<const ElfInfoRelocation>(relocAddr)->elements);

                t2 = -1;

                // Inner loop: populate matching entries
                while (true) {
                    v0 = static_cast<std::int32_t>(element->info);

                    v0 = static_cast<std::uint32_t>(v0) >> 8;

                    v0 = v0 << 4;

                    v0 = v0 + symbolTable;

                    v1 = ps2mem::ps2ptr<const ElfInfoSymbol>(static_cast<std::uint32_t>(v0))->sectionIndex;

                    if (v1 == 0) {
                        *::kernel::ps2mem::ps2ptr<std::int32_t>(
                            static_cast<std::uint32_t>(static_cast<std::int32_t>(outCursor) + 4)) = t1;

                        *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(
                            static_cast<std::int32_t>(outCursor) + 0)) = static_cast<std::int32_t>(relocAddr);

                        outCursor = outCursor + 8;
                    }

                    elementsLeft = elementsLeft - 1;

                    if (static_cast<std::int32_t>(elementsLeft) == t2) {
                        break;
                    }

                    t1 = t1 + 1;

                    element = element + 1;
                }
            }
        }
        relocsLeft = relocsLeft - 1;

        if (relocsLeft == t3) {
            break;
        }

        relocAddr = relocAddr + 28;
    }
}

// Exact port of isysReleaseModuleSymbols (PREVIEW KERNEL 0x40008280)
// (110 of 110 instructions):
// Name invented: not in the binary
// UPGRADED: mods -- isysReleaseModuleSymbols is hookable
//   Cleanup/teardown function that deletes hash keys and frees memory associated
//   with module import structures. Processes two lists if a flag is negative.
//
//   Parameters (UNRECOVERABLE: PS2 EABI independent pools):
//     a0 = module object pointer
//
//   Module object layout (@a0):
//     +0x24 (36): first list pointer (stride 0x10)
//     +0x28 (40): second list pointer (stride 0x10)
//     +0x2C (44): flag/count (if negative, cleanup is triggered)
//
//   Module descriptor (accessed via a0+28):
//     +0x1C (28): entry count for second list processing
//
//   List entry structure (stride 0x10):
//     +0x04: symbol entry pointer
//     +0x08: linked list link
//     +0x0C: linked list next
//     +0x0D (byte): flag
//
//   Symbol entry structure:
//     +0x04: address value
//     +0x0D (byte): resolved flag
//
// ✅ DUPLICATE-PORT ADJUDICATION 2026-09-05 -- VERDICT: NOTE ON BOTH, NOTHING COLLAPSED.
// The other copy is below in this file, `inline void cleanupThreadLinkedList(uint8_t*)`,
// and it is a strict SUBSET: 55 of these 110 instructions, from 0x4000835C, which is an
// INTERIOR address (the importRecords null test, reached by fall-through and by `beq a0,zero,
// 0x4000835c` at 0x400082B4; 0 `jal` or `j` words in KERNEL_relocated.bin target it, 6 target
// 0x40008280).  Its name is the tree's documented reloc-trap mis-name for GAMEUTIL_get_dist_ratio,
// a sect=0 import in another module.
// THIS body is the anchored, complete one; nothing is deleted from either (rule 6).
//
inline void isysReleaseModuleSymbols(std::int32_t module) {
    AOM_MOD_HOOK(isysReleaseModuleSymbols, module);
    std::int32_t v0, v1, a0, a1, a2, nextRecord;
    std::int32_t symbolKey, keysLeft, s2, s3, s4, s5;
    std::int32_t t1;
    std::uint32_t importsLeft, a7, t8, t9, hashKeyTag;

    // Prologue: 64-byte stack frame
    // 40008280-400082a0: save registers
    s2 = module;
    IsysModuleObj* const mo = ::kernel::ps2mem::ps2ptr<IsysModuleObj>(static_cast<std::uint32_t>(s2));

    a1 = static_cast<std::int32_t>(mo->flags);

    if (a1 >= 0) {
        return;
    }

    a0 = static_cast<std::int32_t>(mo->symbolKeys);

    symbolKey = a0;
    if (a0 != 0) {
        v0 = static_cast<std::int32_t>(kIsysModSymbolCountMask);

        v1 = -1;

        keysLeft = a1 & v0;

        keysLeft = keysLeft - 1;

        if (keysLeft != v1) {
            s4 = -1;

            // First list loop: clean up symbol entries
            while (true) {
                v0 = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<StrHashKey>(static_cast<std::uint32_t>(symbolKey))->symbol);

                if (v0 != 0) {
                    a1 = static_cast<std::int32_t>(
                        ::kernel::ps2mem::ps2ptr<StrHashKey>(static_cast<std::uint32_t>(symbolKey))->firstImport);

                    ::kernel::ps2mem::ps2ptr<StrHashKey>(static_cast<std::uint32_t>(symbolKey))->firstImport = 0;

                    if (a1 != 0) {
                        a7 = 1;

                        // Walk the list
                        while (true) {
                            v0 = static_cast<std::int32_t>(
                                ::kernel::ps2mem::ps2ptr<IsysImportRecord>(static_cast<std::uint32_t>(a1))->symbol);

                            nextRecord = static_cast<std::int32_t>(
                                ::kernel::ps2mem::ps2ptr<IsysImportRecord>(static_cast<std::uint32_t>(a1))->next);

                            ::kernel::ps2mem::ps2ptr<ElfInfoSymbol>(static_cast<std::uint32_t>(v0))->other =
                                static_cast<std::uint8_t>(a7);

                            v1 = ::gamecore::DldSysUndefSymbol;

                            ::kernel::ps2mem::ps2ptr<ElfInfoSymbol>(static_cast<std::uint32_t>(v0))->value =
                                static_cast<std::uint32_t>(v1);

                            ::kernel::ps2mem::ps2ptr<IsysImportRecord>(static_cast<std::uint32_t>(a1))->prev = 0;

                            ::kernel::ps2mem::ps2ptr<IsysImportRecord>(static_cast<std::uint32_t>(a1))->next = 0;

                            a1 = nextRecord;

                            if (a1 == 0) {
                                break;
                            }
                        }
                    }

                    a0 = static_cast<std::int32_t>(cell::kernel::symbolHash);  // gSymbolHash
                    DeleteStrHashKey(a0, symbolKey);
                }
                keysLeft = keysLeft - 1;

                if (keysLeft == s4) {
                    break;
                }

                symbolKey = symbolKey + 16;
            }
        }
        a0 = static_cast<std::int32_t>(mo->symbolKeys);

        iosFree(reinterpret_cast<void*>(static_cast<uintptr_t>(a0)));

        mo->symbolKeys = 0;
    }
    a0 = static_cast<std::int32_t>(mo->importRecords);

    a1 = a0;
    if (a0 != 0) {
        v0 = static_cast<std::int32_t>(mo->elfInfo);

        v1 = -1;

        importsLeft = ps2mem::ps2ptr<const ElfInfoHeader>(static_cast<std::uint32_t>(v0))->importCount;

        importsLeft = importsLeft - 1;

        if (static_cast<std::int32_t>(importsLeft) != v1) {
            // 4000837c-40008398: constants
            a7 = 0x7FFFFFFF;
            hashKeyTag = 0x80000000;
            t9 = 1;
            t8 = static_cast<std::uint32_t>(-1);

            // Second list loop: unlink and reset entries
            while (true) {
                v1 = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<IsysImportRecord>(static_cast<std::uint32_t>(a1))->prev);

                nextRecord = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<IsysImportRecord>(static_cast<std::uint32_t>(a1))->next);

                if (v1 != 0) {
                    v0 = v1 & static_cast<std::int32_t>(hashKeyTag);

                    if (v0 != 0) {
                        v0 = v1 & static_cast<std::int32_t>(a7);

                        ::kernel::ps2mem::ps2ptr<StrHashKey>(static_cast<std::uint32_t>(v0))->firstImport =
                            static_cast<std::uint32_t>(nextRecord);
                    } else {
                        ::kernel::ps2mem::ps2ptr<IsysImportRecord>(static_cast<std::uint32_t>(v1))->next =
                            static_cast<std::uint32_t>(nextRecord);
                    }
                }

                if (nextRecord != 0) {
                    ::kernel::ps2mem::ps2ptr<IsysImportRecord>(static_cast<std::uint32_t>(nextRecord))->prev =
                        static_cast<std::uint32_t>(v1);
                }

                v1 = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<IsysImportRecord>(static_cast<std::uint32_t>(a1))->symbol);

                importsLeft = importsLeft - 1;

                ::kernel::ps2mem::ps2ptr<IsysImportRecord>(static_cast<std::uint32_t>(a1))->next = 0;

                ::kernel::ps2mem::ps2ptr<IsysImportRecord>(static_cast<std::uint32_t>(a1))->prev = 0;

                a1 = a1 + 16;

                ::kernel::ps2mem::ps2ptr<ElfInfoSymbol>(static_cast<std::uint32_t>(v1))->other =
                    static_cast<std::uint8_t>(t9);

                v0 = ::gamecore::DldSysUndefSymbol;

                ::kernel::ps2mem::ps2ptr<ElfInfoSymbol>(static_cast<std::uint32_t>(v1))->value =
                    static_cast<std::uint32_t>(v0);

                if (static_cast<std::int32_t>(importsLeft) == static_cast<std::int32_t>(t8)) {
                    break;
                }
            }
        }
        a0 = static_cast<std::int32_t>(mo->importRecords);

        iosFree(reinterpret_cast<void*>(static_cast<uintptr_t>(a0)));

        mo->importRecords = 0;
    }
    v1 = static_cast<std::int32_t>(mo->flags);

    v0 = static_cast<std::int32_t>(~kIsysModSymbolsRegistered);

    v1 = v1 & v0;

    mo->flags = static_cast<std::uint32_t>(v1);
}

// The TAIL of isysReleaseModuleSymbols (RETAIL KERNEL 0x400083AC..0x40008484, 55 of 110 instructions): the
// import-record walk from its importRecords null test on.
inline void cleanupThreadLinkedList(uint8_t* controlBlock) {
    IsysModuleObj* const mo = reinterpret_cast<IsysModuleObj*>(controlBlock);
    if (mo->importRecords != 0) {                                                     // 400083ac/b0
        IsysImportRecord* rec = ps2mem::ps2ptr<IsysImportRecord>(mo->importRecords);  // a1 (b4 delay slot)
        int32_t left = static_cast<int32_t>(ps2mem::ps2ptr<ElfInfoHeader>(mo->elfInfo)->importCount) - 1;  // b8..c4
        while (left != -1) {
            const uint32_t prev = rec->prev;  // 400083f0
            const uint32_t next = rec->next;  // 400083f4
            if (prev != 0) {
                if ((prev & 0x80000000u) != 0)
                    ps2mem::ps2ptr<StrHashKey>(prev & 0x7FFFFFFFu)->firstImport = next;  // 4000840c
                else
                    ps2mem::ps2ptr<IsysImportRecord>(prev)->next = next;  // 40008410
            }
            if (next != 0)
                ps2mem::ps2ptr<IsysImportRecord>(next)->prev = prev;                // 40008418 (bnel delay slot)
            ElfInfoSymbol* const sym = ps2mem::ps2ptr<ElfInfoSymbol>(rec->symbol);  // 4000841c
            --left;
            rec->next = 0u;
            rec->prev = 0u;
            ++rec;
            sym->other = 1;                                                     // 40008430
            sym->value = static_cast<uint32_t>(::gamecore::DldSysUndefSymbol);  // 40008434/3c
        }
        iosFree(reinterpret_cast<void*>(static_cast<uintptr_t>(mo->importRecords)));  // 40008440/44
        mo->importRecords = 0u;
    }
    mo->flags &= ~kIsysModSymbolsRegistered;  // 40008450..60
}

// end body fragment (namespace comes from the includer)
