#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <unordered_map>
#include "strhash_resolve.h"
#include "elf_info_header_struct.h"
#include "../memory/ps2_memory.h"

namespace kernel {

typedef bool (*Xff2ExternalResolver)(const char* symName, uint32_t symAddr, uint32_t& outResolved);

inline bool xff2DefaultExternalResolver(const char* symName, uint32_t /*symAddr*/, uint32_t& outResolved) {
    if (symName == nullptr)
        return false;
    uint32_t hash = ::kernel::MakeStrHashValue(symName);
    return kernel::xff2sym::resolveExternal(hash, outResolved);
}

struct Xff2RelocCounts {
    int type2 = 0;  // R_MIPS_32
    int type4 = 0;  // R_MIPS_26
    int type5 = 0;  // R_MIPS_HI16
    int type6 = 0;  // R_MIPS_LO16
    int applied = 0;
    int failed = 0;
    int skipped = 0;  // records in non-loadable sections
    int total() const { return type2 + type4 + type5 + type6; }
};

inline Xff2RelocCounts xff2RelocateInPlace(uint8_t* data, size_t len, uint32_t base,
                                           Xff2ExternalResolver resolver = nullptr) {
    Xff2RelocCounts c;
    if (data == nullptr || len < 0x68)
        return c;
    if (!(data[0] == 'x' && data[1] == 'f' && data[2] == 'f' && data[3] == '2'))
        return c;

    auto rd32 = [&](size_t off) -> uint32_t {
        uint32_t v;
        std::memcpy(&v, data + off, 4);
        return v;
    };
    auto wr32 = [&](size_t off, uint32_t v) { std::memcpy(data + off, &v, 4); };
    auto rd16 = [&](size_t off) -> uint16_t {
        uint16_t v;
        std::memcpy(&v, data + off, 2);
        return v;
    };

    const uint32_t sym_count = rd32(0x24);
    const uint32_t reloc_count = rd32(0x38);
    const uint32_t sect_count = rd32(0x40);
    const uint32_t sym_off = rd32(0x54);
    const uint32_t symstr_off = rd32(0x58);  // symbol name string table (for external resolve)
    const uint32_t sect_off = rd32(0x5c);
    const uint32_t reloc_off = rd32(0x64);

    // --- Parse the section table (stride 0x20) ---
    struct Sect {
        uint32_t idx, size, type, file_off, align;
    };
    std::vector<Sect> sections;
    for (uint32_t i = 0; i < sect_count; i++) {
        size_t off = sect_off + i * 0x20;
        if (off + 0x20 > len)
            break;
        uint32_t size = rd32(off + 0x08);
        uint32_t align = rd32(off + 0x0c);
        uint32_t stype = rd32(off + 0x10);
        uint32_t file_off = rd32(off + 0x1c);
        sections.push_back(Sect{i, size, stype, file_off, align ? align : 1});
    }

    // --- Build the virtual-address layout (matches extract_xff2.py exactly) ---
    // Loadable code sections (type==1, size>0, file_off>0) placed contiguously
    // from base with align>=16; then non-loadable type==1 sections get vaddrs.
    std::unordered_map<uint32_t, uint32_t> sect_vaddr;  // idx -> vaddr
    uint32_t vaddr_cursor = 0;
    std::vector<const Sect*> code_sections;
    for (auto& s : sections) {
        if (s.type == 1 && s.size > 0 && s.file_off > 0)
            code_sections.push_back(&s);
    }
    for (auto* s : code_sections) {
        uint32_t align = s->align < 16 ? 16 : s->align;
        vaddr_cursor = (vaddr_cursor + align - 1) & ~(align - 1);
        sect_vaddr[s->idx] = base + vaddr_cursor;
        vaddr_cursor += s->size;
    }
    for (auto& s : sections) {
        if (s.type == 1 && s.size > 0 && sect_vaddr.find(s.idx) == sect_vaddr.end()) {
            uint32_t align = s.align < 16 ? 16 : s.align;
            vaddr_cursor = (vaddr_cursor + align - 1) & ~(align - 1);
            sect_vaddr[s.idx] = base + vaddr_cursor;
            vaddr_cursor += s.size;
        }
    }

    // --- Read symbols (stride 0x10): name_off, addr, size, _, sect(u16 @ +0xe) ---
    struct Sym {
        uint32_t name_off;
        uint32_t addr;
        uint16_t sect;
    };
    std::vector<Sym> symbols;
    symbols.reserve(sym_count);
    for (uint32_t i = 0; i < sym_count; i++) {
        size_t entry = sym_off + i * 0x10;
        if (entry + 0x10 > len)
            break;
        uint32_t name_off = rd32(entry + 0);
        uint32_t addr = rd32(entry + 4);
        uint16_t sect = rd16(entry + 0xe);
        symbols.push_back(Sym{name_off, addr, sect});
    }

    // Resolve a symbol's name string from the symbol-name string table.
    auto sym_name = [&](const Sym& s) -> const char* {
        size_t off = (size_t)symstr_off + s.name_off;
        if (symstr_off == 0 || off >= len)
            return nullptr;
        return reinterpret_cast<const char*>(data + off);
    };

    // LEGITIMATE BY CONSTRUCTION: this IS the XFF external-relocation base -- the value an
    // unresolved sect=0 import is deliberately given so the offline extract_xff2.py byte-match
    // holds.  It is the one place in the tree where 0x40000000 is supposed to be a bare base.
    const uint32_t EXTERNAL_BASE = 0x40000000;
    auto get_sym_addr = [&](uint32_t idx, bool& ok) -> uint32_t {
        ok = false;
        if (idx >= symbols.size())
            return 0;
        const Sym& s = symbols[idx];
        auto it = sect_vaddr.find(s.sect);
        if (it != sect_vaddr.end()) {
            ok = true;
            return it->second + s.addr;
        }
        if (s.sect == 0 && s.addr != 0) {
            if (resolver != nullptr) {
                uint32_t resolved = 0;
                if (resolver(sym_name(s), s.addr, resolved)) {
                    ok = true;
                    return resolved;
                }
                // Unresolved import: leave it at the base-relative placeholder
                // (PS2 leaves an unresolved import un-patched; this keeps the
                // word deterministic rather than failing the whole pass).
            }
            ok = true;
            return EXTERNAL_BASE + s.addr;
        }
        if (s.addr != 0) {
            ok = true;
            return s.addr;
        }
        return 0;
    };

    // --- Apply relocations (reloc table stride 0x1c, records stride 0x08) ---
    for (uint32_t ri = 0; ri < reloc_count; ri++) {
        size_t rt_off = reloc_off + ri * 0x1c;
        if (rt_off + 0x1c > len)
            break;
        uint32_t nrent = rd32(rt_off + 0x04);
        uint32_t sect = rd32(rt_off + 0x08);
        uint32_t addr_rel = rd32(rt_off + 0x14);

        if (sect_vaddr.find(sect) == sect_vaddr.end()) {
            c.skipped += nrent;
            continue;
        }

        uint32_t sect_file_off = 0;
        bool found = false;
        for (auto& s : sections) {
            if (s.idx == sect) {
                sect_file_off = s.file_off;
                found = true;
                break;
            }
        }
        if (!found || sect_file_off == 0) {
            c.skipped += nrent;
            continue;
        }

        for (uint32_t i = 0; i < nrent; i++) {
            size_t ae_off = addr_rel + (size_t)i * 8;
            if (ae_off + 8 > len)
                break;
            uint32_t r_addr = rd32(ae_off);
            uint32_t r_tyix = rd32(ae_off + 4);
            uint32_t rtype_val = r_tyix & 0xFF;
            uint32_t sym_idx = (r_tyix >> 8) & 0xFFFFFF;

            size_t patch_off = (size_t)sect_file_off + r_addr;
            if (patch_off + 4 > len) {
                c.failed++;
                continue;
            }

            bool ok = false;
            uint32_t target = get_sym_addr(sym_idx, ok);
            if (!ok) {
                c.failed++;
                continue;
            }

            uint32_t instr = rd32(patch_off);
            switch (rtype_val) {
            case ::kernel::kRMips26: {
                uint32_t existing = (instr & 0x03FFFFFF) << 2;
                uint32_t new_target = existing + target;
                wr32(patch_off, (instr & 0xFC000000) | ((new_target >> 2) & 0x03FFFFFF));
                c.type4++;
                c.applied++;
                break;
            }
            case ::kernel::kRMipsHi16: {
                uint32_t existing_hi = instr & 0xFFFF;
                uint32_t full = target + (existing_hi << 16);
                uint32_t hi = (full >> 16) & 0xFFFF;
                if (full & 0x8000)
                    hi = (hi + 1) & 0xFFFF;
                wr32(patch_off, (instr & 0xFFFF0000) | hi);
                c.type5++;
                c.applied++;
                break;
            }
            case ::kernel::kRMipsLo16: {
                int32_t existing_lo = (int32_t)(instr & 0xFFFF);
                if (existing_lo & 0x8000)
                    existing_lo -= 0x10000;
                uint32_t lo = (uint32_t)((int64_t)target + existing_lo) & 0xFFFF;
                wr32(patch_off, (instr & 0xFFFF0000) | lo);
                c.type6++;
                c.applied++;
                break;
            }
            case ::kernel::kRMips32: {
                wr32(patch_off, instr + target);
                c.type2++;
                c.applied++;
                break;
            }
            default:
                c.failed++;
                break;
            }
        }
    }
    return c;
}

inline Xff2RelocCounts xff2LayoutAndRelocate(const uint8_t* data, size_t len, uint32_t base, std::vector<uint8_t>& out,
                                             std::unordered_map<uint32_t, uint32_t>& outSectVaddr,
                                             Xff2ExternalResolver resolver = nullptr) {
    Xff2RelocCounts c;
    out.clear();
    outSectVaddr.clear();
    if (data == nullptr || len < 0x68)
        return c;
    if (!(data[0] == 'x' && data[1] == 'f' && data[2] == 'f' && data[3] == '2'))
        return c;

    auto rd32 = [&](size_t off) -> uint32_t {
        uint32_t v;
        std::memcpy(&v, data + off, 4);
        return v;
    };
    auto rd16 = [&](size_t off) -> uint16_t {
        uint16_t v;
        std::memcpy(&v, data + off, 2);
        return v;
    };

    const uint32_t sym_count = rd32(0x24);
    const uint32_t reloc_count = rd32(0x38);
    const uint32_t sect_count = rd32(0x40);
    const uint32_t sym_off = rd32(0x54);
    const uint32_t symstr_off = rd32(0x58);
    const uint32_t sect_off = rd32(0x5c);
    const uint32_t reloc_off = rd32(0x64);

    struct Sect {
        uint32_t idx, size, type, file_off, align;
    };
    std::vector<Sect> sections;
    for (uint32_t i = 0; i < sect_count; i++) {
        size_t off = sect_off + i * 0x20;
        if (off + 0x20 > len)
            break;
        uint32_t size = rd32(off + 0x08);
        uint32_t align = rd32(off + 0x0c);
        uint32_t stype = rd32(off + 0x10);
        uint32_t file_off = rd32(off + 0x1c);
        sections.push_back(Sect{i, size, stype, file_off, align ? align : 1});
    }

    // --- Compacted vaddr layout (offset within the compacted blob) ---
    std::unordered_map<uint32_t, uint32_t> sect_voff;  // idx -> offset within out
    uint32_t cursor = 0;
    std::vector<const Sect*> code_sections;
    for (auto& s : sections)
        if (s.type == 1 && s.size > 0 && s.file_off > 0)
            code_sections.push_back(&s);
    for (auto* s : code_sections) {
        uint32_t align = s->align < 16 ? 16 : s->align;
        cursor = (cursor + align - 1) & ~(align - 1);
        sect_voff[s->idx] = cursor;
        outSectVaddr[s->idx] = base + cursor;
        cursor += s->size;
    }
    for (auto& s : sections) {
        if (s.type == 1 && s.size > 0 && sect_voff.find(s.idx) == sect_voff.end()) {
            uint32_t align = s.align < 16 ? 16 : s.align;
            cursor = (cursor + align - 1) & ~(align - 1);
            sect_voff[s.idx] = cursor;
            outSectVaddr[s.idx] = base + cursor;
            cursor += s.size;
        }
    }

    // --- Copy each placed section's file bytes to its vaddr offset ---
    out.assign(cursor, 0);
    for (auto& s : sections) {
        auto it = sect_voff.find(s.idx);
        if (it == sect_voff.end())
            continue;
        if (s.file_off == 0 || (size_t)s.file_off + s.size > len)
            continue;
        std::memcpy(out.data() + it->second, data + s.file_off, s.size);
    }

    // --- Symbols (stride 0x10) ---
    struct Sym {
        uint32_t name_off;
        uint32_t addr;
        uint16_t sect;
    };
    std::vector<Sym> symbols;
    symbols.reserve(sym_count);
    for (uint32_t i = 0; i < sym_count; i++) {
        size_t entry = sym_off + i * 0x10;
        if (entry + 0x10 > len)
            break;
        symbols.push_back(Sym{rd32(entry + 0), rd32(entry + 4), rd16(entry + 0xe)});
    }
    auto sym_name = [&](const Sym& s) -> const char* {
        size_t off = (size_t)symstr_off + s.name_off;
        if (symstr_off == 0 || off >= len)
            return nullptr;
        return reinterpret_cast<const char*>(data + off);
    };

    // LEGITIMATE BY CONSTRUCTION: this IS the XFF external-relocation base -- the value an
    // unresolved sect=0 import is deliberately given so the offline extract_xff2.py byte-match
    // holds.  It is the one place in the tree where 0x40000000 is supposed to be a bare base.
    const uint32_t EXTERNAL_BASE = 0x40000000;
    auto get_sym_addr = [&](uint32_t idx, bool& ok) -> uint32_t {
        ok = false;
        if (idx >= symbols.size())
            return 0;
        const Sym& s = symbols[idx];
        auto it = outSectVaddr.find(s.sect);
        if (it != outSectVaddr.end()) {
            ok = true;
            return it->second + s.addr;
        }
        if (s.sect == 0 && s.addr != 0) {
            if (resolver != nullptr) {
                uint32_t resolved = 0;
                if (resolver(sym_name(s), s.addr, resolved)) {
                    ok = true;
                    return resolved;
                }
            }
            ok = true;
            return EXTERNAL_BASE + s.addr;
        }
        if (s.addr != 0) {
            ok = true;
            return s.addr;
        }
        return 0;
    };

    auto ord32 = [&](size_t off) -> uint32_t {
        uint32_t v;
        std::memcpy(&v, out.data() + off, 4);
        return v;
    };
    auto owr32 = [&](size_t off, uint32_t v) { std::memcpy(out.data() + off, &v, 4); };

    // --- Apply relocations, patching at VADDR offsets in the compacted blob ---
    for (uint32_t ri = 0; ri < reloc_count; ri++) {
        size_t rt_off = reloc_off + ri * 0x1c;
        if (rt_off + 0x1c > len)
            break;
        uint32_t nrent = rd32(rt_off + 0x04);
        uint32_t sect = rd32(rt_off + 0x08);
        uint32_t addr_rel = rd32(rt_off + 0x14);

        auto sv = sect_voff.find(sect);
        if (sv == sect_voff.end()) {
            c.skipped += nrent;
            continue;
        }
        uint32_t sect_base_off = sv->second;

        for (uint32_t i = 0; i < nrent; i++) {
            size_t ae_off = addr_rel + (size_t)i * 8;
            if (ae_off + 8 > len)
                break;
            uint32_t r_addr = rd32(ae_off);
            uint32_t r_tyix = rd32(ae_off + 4);
            uint32_t rtype_val = r_tyix & 0xFF;
            uint32_t sym_idx = (r_tyix >> 8) & 0xFFFFFF;

            size_t patch_off = (size_t)sect_base_off + r_addr;
            if (patch_off + 4 > out.size()) {
                c.failed++;
                continue;
            }

            bool ok = false;
            uint32_t target = get_sym_addr(sym_idx, ok);
            if (!ok) {
                c.failed++;
                continue;
            }

            uint32_t instr = ord32(patch_off);
            switch (rtype_val) {
            case ::kernel::kRMips26: {
                uint32_t existing = (instr & 0x03FFFFFF) << 2;
                uint32_t new_target = existing + target;
                owr32(patch_off, (instr & 0xFC000000) | ((new_target >> 2) & 0x03FFFFFF));
                c.type4++;
                c.applied++;
                break;
            }
            case ::kernel::kRMipsHi16: {
                uint32_t existing_hi = instr & 0xFFFF;
                uint32_t full = target + (existing_hi << 16);
                uint32_t hi = (full >> 16) & 0xFFFF;
                if (full & 0x8000)
                    hi = (hi + 1) & 0xFFFF;
                owr32(patch_off, (instr & 0xFFFF0000) | hi);
                c.type5++;
                c.applied++;
                break;
            }
            case ::kernel::kRMipsLo16: {
                int32_t existing_lo = (int32_t)(instr & 0xFFFF);
                if (existing_lo & 0x8000)
                    existing_lo -= 0x10000;
                uint32_t lo = (uint32_t)((int64_t)target + existing_lo) & 0xFFFF;
                owr32(patch_off, (instr & 0xFFFF0000) | lo);
                c.type6++;
                c.applied++;
                break;
            }
            case ::kernel::kRMips32: {
                owr32(patch_off, instr + target);
                c.type2++;
                c.applied++;
                break;
            }
            default:
                c.failed++;
                break;
            }
        }
    }
    return c;
}

template <typename RegisterFn>
inline int xff2RegisterExportsLayout(const uint8_t* data, size_t len, uint32_t base,
                                     const std::unordered_map<uint32_t, uint32_t>& sectVaddr, RegisterFn reg) {
    if (data == nullptr || len < 0x68)
        return 0;
    if (!(data[0] == 'x' && data[1] == 'f' && data[2] == 'f' && data[3] == '2'))
        return 0;
    auto rd32 = [&](size_t off) -> uint32_t {
        uint32_t v;
        std::memcpy(&v, data + off, 4);
        return v;
    };
    auto rd16 = [&](size_t off) -> uint16_t {
        uint16_t v;
        std::memcpy(&v, data + off, 2);
        return v;
    };
    const uint32_t sym_count = rd32(0x24);
    const uint32_t sym_off = rd32(0x54);
    const uint32_t symstr_off = rd32(0x58);
    int registered = 0;
    for (uint32_t i = 0; i < sym_count; i++) {
        size_t entry = sym_off + i * 0x10;
        if (entry + 0x10 > len)
            break;
        uint32_t name_off = rd32(entry + 0x00);
        uint32_t addr = rd32(entry + 0x04);
        uint16_t sect = rd16(entry + 0x0e);
        if (sect == 0)
            continue;
        if (name_off == 0)
            continue;
        size_t noff = (size_t)symstr_off + name_off;
        if (symstr_off == 0 || noff >= len)
            continue;
        const char* name = reinterpret_cast<const char*>(data + noff);
        if (name[0] == '\0')
            continue;
        auto it = sectVaddr.find(sect);
        uint32_t residentAddr = (it != sectVaddr.end()) ? (it->second + addr) : (base + addr);
        reg(name, residentAddr);
        registered++;
    }
    return registered;
}

template <typename RegisterFn>
inline int xff2RegisterExports(const uint8_t* data, size_t len, uint32_t base, RegisterFn reg) {
    if (data == nullptr || len < 0x68)
        return 0;
    if (!(data[0] == 'x' && data[1] == 'f' && data[2] == 'f' && data[3] == '2'))
        return 0;

    auto rd32 = [&](size_t off) -> uint32_t {
        uint32_t v;
        std::memcpy(&v, data + off, 4);
        return v;
    };
    auto rd16 = [&](size_t off) -> uint16_t {
        uint16_t v;
        std::memcpy(&v, data + off, 2);
        return v;
    };

    const uint32_t sym_count = rd32(0x24);
    const uint32_t sect_count = rd32(0x40);
    const uint32_t sym_off = rd32(0x54);
    const uint32_t symstr_off = rd32(0x58);
    const uint32_t sect_off = rd32(0x5c);

    // --- Section-vaddr layout: IDENTICAL to xff2RelocateInPlace so an
    // export's resident address matches the intra-module relocation target.
    struct Sect {
        uint32_t idx, size, type, file_off, align;
    };
    std::vector<Sect> sections;
    for (uint32_t i = 0; i < sect_count; i++) {
        size_t off = sect_off + i * 0x20;
        if (off + 0x20 > len)
            break;
        uint32_t size = rd32(off + 0x08);
        uint32_t align = rd32(off + 0x0c);
        uint32_t stype = rd32(off + 0x10);
        uint32_t file_off = rd32(off + 0x1c);
        sections.push_back(Sect{i, size, stype, file_off, align ? align : 1});
    }
    std::unordered_map<uint32_t, uint32_t> sect_vaddr;
    uint32_t vaddr_cursor = 0;
    std::vector<const Sect*> code_sections;
    for (auto& s : sections)
        if (s.type == 1 && s.size > 0 && s.file_off > 0)
            code_sections.push_back(&s);
    for (auto* s : code_sections) {
        uint32_t align = s->align < 16 ? 16 : s->align;
        vaddr_cursor = (vaddr_cursor + align - 1) & ~(align - 1);
        sect_vaddr[s->idx] = base + vaddr_cursor;
        vaddr_cursor += s->size;
    }
    for (auto& s : sections) {
        if (s.type == 1 && s.size > 0 && sect_vaddr.find(s.idx) == sect_vaddr.end()) {
            uint32_t align = s.align < 16 ? 16 : s.align;
            vaddr_cursor = (vaddr_cursor + align - 1) & ~(align - 1);
            sect_vaddr[s.idx] = base + vaddr_cursor;
            vaddr_cursor += s.size;
        }
    }

    // --- Export pass: each DEFINED, NAMED symbol (sect != 0) is published.
    int registered = 0;
    for (uint32_t i = 0; i < sym_count; i++) {
        size_t entry = sym_off + i * 0x10;
        if (entry + 0x10 > len)
            break;
        uint32_t name_off = rd32(entry + 0x00);
        uint32_t addr = rd32(entry + 0x04);
        uint16_t sect = rd16(entry + 0x0e);
        if (sect == 0)
            continue;  // undefined import, not an export
        if (name_off == 0)
            continue;  // anonymous (self-text) symbol
        size_t noff = (size_t)symstr_off + name_off;
        if (symstr_off == 0 || noff >= len)
            continue;
        const char* name = reinterpret_cast<const char*>(data + noff);
        if (name[0] == '\0')
            continue;
        auto it = sect_vaddr.find(sect);
        // Resident address: relocated section base + section-relative addr.
        // For a section not in the loadable-vaddr map (rare non-type-1 export)
        // fall back to base + addr, matching get_sym_addr's last branch.
        uint32_t residentAddr = (it != sect_vaddr.end()) ? (it->second + addr) : (base + addr);
        reg(name, residentAddr);
        registered++;
    }
    return registered;
}

// Exact port of RelocateElfInfoHeader (PREVIEW BOOT-ELF 0x001004B8)
inline void RelocateElfInfoHeader(int32_t elfInfo, int32_t /*a1*/, int32_t /*a2*/, int32_t /*a3*/) {
    const uint32_t e = static_cast<uint32_t>(elfInfo);
    ElfInfoHeader* const h = ps2mem::ps2ptr<ElfInfoHeader>(e);
    const uint32_t sect = e + h->sectionsOffset;
    const int32_t nSect = static_cast<int32_t>(h->sectionCount);
    h->sections = sect;
    ElfInfoSection* const sects = ps2mem::ps2ptr<ElfInfoSection>(sect);
    for (int32_t i = 0; i < nSect; ++i) {
        ElfInfoSection* const s = sects + i;
        s->fileData = e + s->fileOffset;
    }
    const int32_t nRel = static_cast<int32_t>(h->relocCount);
    const uint32_t rel = e + h->relocsOffset;
    h->symbols = e + h->symbolsOffset;
    h->symbolValues = e + h->symbolValuesOffset;
    h->symbolNames = e + h->symbolNamesOffset;
    h->importTable = e + h->importTableOffset;
    h->sectionNames = e + h->sectionNamesOffset;
    h->sectionNameIndex = e + h->sectionNameIndexOffset;
    h->relocs = rel;
    ElfInfoRelocation* const rels = ps2mem::ps2ptr<ElfInfoRelocation>(rel);
    for (int32_t i = 0; i < nRel; ++i) {
        ElfInfoRelocation* const r = rels + i;
        r->elements = e + r->elementsOffset;
        r->addends = e + r->addendsOffset;
    }
    h->unused_moduleEnd = e + h->moduleSize;
}

extern "C" int32_t LoaderSysPrintf(const char* fmt, ...);

// Exact port of ResolveRelocation (PREVIEW BOOT-ELF 0x001000D0)
// The addend A comes from the reloc table's pristine word array (+0x10), never from the patched
// word, and HI16 rounds on S + the paired LO16. Neither matches xff2RelocateInPlace.
inline int32_t ResolveRelocation(int32_t elfInfo, int32_t relTable, int32_t index) {
    auto W = [](uint32_t a) -> uint32_t& { return *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(a)); };
    const ElfInfoHeader* const h = ps2mem::ps2ptr<ElfInfoHeader>(static_cast<uint32_t>(elfInfo));
    const ElfInfoRelocation* const t = ps2mem::ps2ptr<ElfInfoRelocation>(static_cast<uint32_t>(relTable));
    const uint32_t i = static_cast<uint32_t>(index);
    const ElfInfoRelocationElement* const recs = ps2mem::ps2ptr<ElfInfoRelocationElement>(t->elements);
    const uint32_t words = t->addends;
    const ElfInfoRelocationElement* const rec = recs + i;
    const uint32_t tyix = rec->info;
    const uint32_t type = tyix & 0xFFu;
    const uint32_t rAddr = rec->offset;
    const uint32_t P = (ps2mem::ps2ptr<ElfInfoSection>(h->sections) + t->sectionIndex)->addr + rAddr;
    const uint32_t S = (ps2mem::ps2ptr<ElfInfoSymbol>(h->symbols) + (tyix >> 8))->value;
    const uint32_t A = W(words + i * 8u);
    switch (type) {  // jump table 0x001361B0
    case ::kernel::kRMipsNone:
        return 1;
    case ::kernel::kRMips32:
        W(P) = A + S;
        return 1;
    case ::kernel::kRMips26:
        W(P) = A + ((S >> 2) & 0x03FFFFFFu);
        return 1;
    case ::kernel::kRMipsHi16: {
        uint32_t j = i + 1;
        uint32_t lt;
        do {
            lt = recs[j].type;
            ++j;
        } while (lt == ::kernel::kRMipsHi16);
        uint32_t lo = 0;
        if (lt != ::kernel::kRMipsLo16) {
            LoaderSysPrintf("ld:\t\x1b[31mWarning! Can't find low16 for hi16(relid:%d).\x1b[m\n",
                            index);  // 0x00136120
        } else {
            lo = W(words + (j - 1) * 8u);
        }
        int32_t v =
            static_cast<int32_t>(S + (A << 16) + static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(lo))));
        v >>= 15;
        v = static_cast<int32_t>(static_cast<uint32_t>(v) + 1u);
        v >>= 1;
        W(P) = (A & 0xFFFF0000u) | (static_cast<uint32_t>(v) & 0xFFFFu);
        return 1;
    }
    case ::kernel::kRMipsLo16:
        W(P) = (A & 0xFFFF0000u) | ((S + A) & 0xFFFFu);
        return 1;
    default:
        LoaderSysPrintf("ld:\tFatal error!! unknown relocation type(%d) appeared. (ofs:%x)\n",
                        static_cast<int32_t>(type), rAddr);  // 0x00136160
        return 0;
    }
}

// rule 4(b) seam, defined in isys_backend.h: the callbacks are KERNEL code words.
inline uint32_t isysCallLoaderAllocCodeAddr(uint32_t fn, uint32_t size, uint32_t align);
using IsysLoaderPrintFn = int32_t (*)(const char*, ...);
inline IsysLoaderPrintFn isysLoaderPrintCodeAddr(uint32_t fn);

// Exact port of DecodeSection (PREVIEW BOOT-ELF 0x00100278)
// Places every section and sets elf+0x10 = first placed address + [elf+0x4C], the module
// descriptor isysInitModuleObjExisted copies to obj+0x20.
inline void DecodeSection(int32_t elfInfo, int32_t alignAlloc, int32_t flagAlloc, int32_t print) {
    auto W = [](uint32_t a) -> uint32_t& { return *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(a)); };
    auto P = [](uint32_t a) -> void* { return ps2mem::ps2ptr<uint8_t>(a); };
    static const char* const kMode[] = {// 0x00131CC0
                                        "normal use", "\x1b[36mout of align(alloc)\x1b[m", "alloc flag(alloc)"};
    const uint32_t e = static_cast<uint32_t>(elfInfo);
    const uint32_t fnAlign = static_cast<uint32_t>(alignAlloc);
    const uint32_t fnFlag = static_cast<uint32_t>(flagAlloc);
    const uint32_t fnPrint = static_cast<uint32_t>(print);
    const IsysLoaderPrintFn pr = (fnPrint != 0) ? isysLoaderPrintCodeAddr(fnPrint) : nullptr;

    ElfInfoHeader* const h = ps2mem::ps2ptr<ElfInfoHeader>(e);
    uint32_t first = 0;  // 0(sp)
    ElfInfoSection* s = ps2mem::ps2ptr<ElfInfoSection>(h->sections) + 1;
    int32_t n = static_cast<int32_t>(h->sectionCount);
    uint32_t names = h->sectionNameIndex;
    if (pr != nullptr)
        pr("ld:\t\tdecode section\n");  // 0x00136218
    for (n -= 2; n != -1; --n, ++s, names += 4) {
        const uint32_t size = s->size;
        s->placement = 0;
        if (size == 0) {
            s->addr = 0;
        } else {
            const uint32_t type = s->type;
            const char* fmt = nullptr;
            if (type == 1 || type == 0x7FFFF420u) {
                if (s->allocFlag != 0) {
                    // a1 is not set on this path; no callee the binary passes here reads it.
                    s->addr = isysCallLoaderAllocCodeAddr(fnFlag, size, 0);
                    std::memcpy(P(s->addr), P(s->fileData), s->size);
                    s->placement = 2;
                } else {
                    const uint32_t align = s->align;
                    const uint32_t file = s->fileData;
                    if ((file & (align - 1)) == 0) {
                        s->addr = file;
                    } else {
                        s->addr = isysCallLoaderAllocCodeAddr(fnAlign, size, align);
                        std::memcpy(P(s->addr), P(s->fileData), s->size);
                        s->placement = 1;
                    }
                }
                if (fnPrint != 0)
                    fmt = (type == 1) ? "ld:\t%15s(progbit): 0x%08x(0x%08x) %s\n"       // 0x00136230
                                      : "ld:\t%15s(overlaydata): 0x%08x(0x%08x) %s\n";  // 0x00136258
            } else if (type == 8) {                                                     // SHT_NOBITS
                uint32_t p;
                if (s->allocFlag != 0) {
                    p = isysCallLoaderAllocCodeAddr(fnFlag, size, 0);
                    s->placement = 2;
                } else {
                    p = isysCallLoaderAllocCodeAddr(fnAlign, size, s->align);
                    s->placement = 1;
                }
                s->addr = p;
                std::memset(P(s->addr), 0, s->size);
                if (fnPrint != 0)
                    fmt = "ld:\t%15s(nobit)  : 0x%08x(0x%08x) %s\n";  // 0x00136288
            }
            if (fmt != nullptr && pr != nullptr)
                pr(fmt, reinterpret_cast<const char*>(static_cast<uintptr_t>(h->sectionNames + W(names))), s->addr,
                   s->size, kMode[s->placement]);
        }
        if (first == 0)
            first = s->addr;
    }
    h->entry = first + h->entryOffset;
}

// Exact port of RelocateSelfSymbol (PREVIEW BOOT-ELF 0x001018B8)
inline int32_t RelocateSelfSymbol(int32_t elfInfo, int32_t undefValue) {
    auto W = [](uint32_t a) -> uint32_t& { return *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(a)); };
    const ElfInfoHeader* const h = ps2mem::ps2ptr<ElfInfoHeader>(static_cast<uint32_t>(elfInfo));
    int32_t n = static_cast<int32_t>(h->symbolCount) - 1;
    const ElfInfoSection* const sect = ps2mem::ps2ptr<ElfInfoSection>(h->sections);
    ElfInfoSymbol* sym = ps2mem::ps2ptr<ElfInfoSymbol>(h->symbols);
    uint32_t word = h->symbolValues;
    for (; n != -1; --n, ++sym, word += 4) {
        const uint32_t shndx = sym->sectionIndex;
        if (shndx == 0) {
            sym->value = static_cast<uint32_t>(undefValue);
        } else if (shndx == 0xFFF1u) {  // SHN_ABS
            sym->value = W(word);
        } else if (shndx <= 0xFEFFu) {
            const int32_t type = sym->info & 0xF;
            if (type < 4)
                sym->value = W(word) + sect[shndx].addr;
        }
    }
    return 1;
}

// Exact port of RelocateCode (PREVIEW BOOT-ELF 0x001016E8)
inline int32_t RelocateCode(int32_t elfInfo) {
    uint32_t e = static_cast<uint32_t>(elfInfo);
    while (e != 0) {
        const ElfInfoHeader* const h = ps2mem::ps2ptr<ElfInfoHeader>(e);
        int32_t n = static_cast<int32_t>(h->relocCount) - 1;
        for (uint32_t tab = h->relocs; n != -1; --n, tab += 28) {
            const ElfInfoRelocation* const t = ps2mem::ps2ptr<ElfInfoRelocation>(tab);
            const uint32_t type = t->type;
            if (type != 4 && type != 9)
                continue;  // SHT_RELA / SHT_REL
            const int32_t count = static_cast<int32_t>(t->count);
            for (int32_t i = 0; i < count; ++i)
                ResolveRelocation(static_cast<int32_t>(e), static_cast<int32_t>(tab), i);
        }
        const uint32_t next = h->nextHeader;
        if (next == 0) {
            e = 0;
        } else {
            std::printf("ld:\t\x1b[34mnext header: %p\x1b[m\n",
                        reinterpret_cast<void*>(static_cast<uintptr_t>(e + next)));  // 0x00136100
            e += h->nextHeader;
        }
    }
    return 1;
}

// Exact port of LoaderSysRelocateOnlineElfInfo (PREVIEW BOOT-ELF 0x00101518)
// The symbol pass and the chain walk are inlined in the binary (it calls only
// RelocateElfInfoHeader, DecodeSection and ResolveRelocation), so they are inlined here too.
inline int32_t LoaderSysRelocateOnlineElfInfo(int32_t elfInfo, int32_t alignAlloc, int32_t flagAlloc,
                                              int32_t undefValue, int32_t print) {
    auto W = [](uint32_t a) -> uint32_t& { return *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(a)); };
    RelocateElfInfoHeader(elfInfo, alignAlloc, flagAlloc, undefValue);
    DecodeSection(elfInfo, alignAlloc, flagAlloc, print);

    uint32_t e = static_cast<uint32_t>(elfInfo);
    {
        const ElfInfoHeader* const h = ps2mem::ps2ptr<ElfInfoHeader>(e);
        int32_t n = static_cast<int32_t>(h->symbolCount) - 1;
        ElfInfoSymbol* sym = ps2mem::ps2ptr<ElfInfoSymbol>(h->symbols);
        uint32_t word = h->symbolValues;
        const ElfInfoSection* const sect = ps2mem::ps2ptr<ElfInfoSection>(h->sections);
        for (; n != -1; --n, ++sym, word += 4) {
            const uint32_t shndx = sym->sectionIndex;
            if (shndx == 0) {
                sym->value = static_cast<uint32_t>(undefValue);
            } else if (shndx == 0xFFF1u) {  // SHN_ABS
                sym->value = W(word);
            } else if (shndx <= 0xFEFFu) {
                const int32_t type = sym->info & 0xF;
                if (type < 4)
                    sym->value = W(word) + sect[shndx].addr;
            }
        }
    }
    while (e != 0) {
        const ElfInfoHeader* const h = ps2mem::ps2ptr<ElfInfoHeader>(e);
        int32_t n = static_cast<int32_t>(h->relocCount) - 1;
        for (uint32_t tab = h->relocs; n != -1; --n, tab += 28) {
            const ElfInfoRelocation* const t = ps2mem::ps2ptr<ElfInfoRelocation>(tab);
            const uint32_t type = t->type;
            if (type != 4 && type != 9)
                continue;  // SHT_RELA / SHT_REL
            const int32_t count = static_cast<int32_t>(t->count);
            for (int32_t i = 0; i < count; ++i)
                ResolveRelocation(static_cast<int32_t>(e), static_cast<int32_t>(tab), i);
        }
        const uint32_t next = h->nextHeader;
        if (next == 0) {
            e = 0;
        } else {
            std::printf("ld:\t\x1b[34mnext header: %p\x1b[m\n",
                        reinterpret_cast<void*>(static_cast<uintptr_t>(e + next)));  // 0x00136100
            e += h->nextHeader;
        }
    }
    return 1;
}

}  // namespace kernel
