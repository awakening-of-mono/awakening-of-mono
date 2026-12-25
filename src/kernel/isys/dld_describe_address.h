#pragma once

#include "../kernel_decls.h"
#include "elf_info_header_struct.h"

namespace kernel {

extern "C" char* strcpy(char* dest, const char* src);  // KERNEL import at 0x40128FB0

// Exact port of dldDescribeAddress (PREVIEW KERNEL 0x4000AD60)
// (129 instructions):
// Name invented: not in the binary
// UPGRADED: mods -- dldDescribeAddress is hookable
inline int32_t dldDescribeAddress(void* moduleNameOut, void* funcNameOut, void* moduleObj, uint32_t addr) {
    AOM_MOD_HOOK(dldDescribeAddress, moduleNameOut, funcNameOut, moduleObj, addr);
    IsysModuleObj* const module = static_cast<IsysModuleObj*>(moduleObj);

    // 0x4000AD80-0x4000AD94: check if link_record and section_count are non-zero
    if (module->elfInfo == 0)
        return 0;
    ElfInfoHeader* const link_record = ps2mem::ps2ptr<ElfInfoHeader>(module->elfInfo);
    int32_t section_count = static_cast<int32_t>(link_record->sectionCount);
    if (section_count <= 0)
        return 0;

    // 0x4000AD98-0x4000AF3C: scan sections to find one containing a3
    ElfInfoSection* section_table = ps2mem::ps2ptr<ElfInfoSection>(link_record->sections);
    for (int32_t i = 0; i < section_count; i++, section_table++) {
        uint32_t sect_addr = section_table->addr;
        if (sect_addr == 0)
            continue;  // skip empty sections
        if (addr < sect_addr)
            continue;  // query before section start

        uint32_t sect_size = section_table->size;
        uint32_t sect_end = sect_addr + sect_size;
        if (addr >= sect_end)
            continue;  // query beyond section end

        // Found the section containing a3
        if (moduleNameOut) {
            strcpy(reinterpret_cast<char*>(moduleNameOut), ps2mem::ps2ptr<char>(module->name));
        }

        // 0x4000ADD8-0x4000AE9C: scan relocation sections for symbol
        if (!funcNameOut) {
            // a1 is null: return status 1 without symbol lookup
            return 1;
        }

        int32_t reloc_section_count = static_cast<int32_t>(link_record->relocCount);
        if (reloc_section_count <= 0) {
            // No reloc sections: copy from static data at 0x400347C0 and return 2
            const uint8_t* static_data =
                ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::kernel::strDldCantSearch));
            // 0x4000AEC8-0x4000AF24: unaligned 37-byte copy using ldl/ldr/sdl/sdr
            uint8_t* dest = reinterpret_cast<uint8_t*>(funcNameOut);
            for (int j = 0; j < 37; j++) {
                dest[j] = static_data[j];
            }
            return 2;
        }

        ElfInfoRelocation* reloc_table = ps2mem::ps2ptr<ElfInfoRelocation>(link_record->relocs);
        for (int32_t ri = 0; ri < reloc_section_count; ri++, reloc_table++) {
            int32_t sh_type = static_cast<int32_t>(reloc_table->type);
            if (sh_type != 4 && sh_type != 9)
                continue;  // only RELA(4) and REL(9)

            int32_t reloc_count = static_cast<int32_t>(reloc_table->count);
            if (reloc_count == 0)
                continue;

            ElfInfoSymbol* const sym_table = ps2mem::ps2ptr<ElfInfoSymbol>(link_record->symbols);

            for (int32_t ei = 0; ei < reloc_count; ei++) {
                ElfInfoRelocationElement* const target_sect_ptr =
                    ps2mem::ps2ptr<ElfInfoRelocationElement>(reloc_table->elements) + ei;

                uint32_t r_info = target_sect_ptr->info;
                uint32_t sym_idx = r_info >> 8;
                uint32_t sect_idx = reloc_table->sectionIndex;

                ElfInfoSection* const target_sect = ps2mem::ps2ptr<ElfInfoSection>(link_record->sections) + sect_idx;

                uint16_t sym_shndx = sym_table[sym_idx].sectionIndex;
                if (sym_shndx == 0)
                    continue;  // undefined symbol

                uint32_t r_offset = target_sect_ptr->offset;
                uint32_t abs_addr = target_sect->addr + r_offset;

                if (abs_addr == addr) {
                    // Found the symbol: copy name from string table
                    uint32_t st_name = sym_table[sym_idx].name;
                    strcpy(reinterpret_cast<char*>(funcNameOut),
                           ps2mem::ps2ptr<char>(link_record->symbolNames + st_name));
                    return 1;
                }
            }
        }

        // No matching relocation found: copy static data and return 2
        const uint8_t* static_data =
            ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::kernel::strDldCantSearch));
        uint8_t* dest = reinterpret_cast<uint8_t*>(funcNameOut);
        for (int j = 0; j < 37; j++) {
            dest[j] = static_data[j];
        }
        return 2;
    }

    return 0;  // No section found containing a3
}

}  // namespace kernel
