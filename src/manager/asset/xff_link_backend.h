#pragma once

#include <cstdint>
#include <cstring>
#include <unordered_map>
#include "../../kernel/isys/strhash_resolve.h"  // faithful gSymbolHash model

namespace manager {
namespace xff_link {

inline uint32_t rdU32(uint32_t addr) {
    return *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(addr));
}
inline uint16_t rdU16(uint32_t addr) {
    return *reinterpret_cast<const uint16_t*>(static_cast<uintptr_t>(addr));
}
inline void wrU32(uint32_t addr, uint32_t v) {
    *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(addr)) = v;
}

struct LinkStats {
    int applied = 0;     // relocs applied (locals + resolved imports)
    int unresolved = 0;  // import sites left at raw value (PS2 runtime-link)
    int exported = 0;    // named symbols registered
};

// Once-only guard: R_MIPS_32 is `word += target`, so linking the same image
// twice corrupts it. Keyed by blob EE address.
inline std::unordered_map<uint32_t, bool>& linkedSet() {
    static std::unordered_map<uint32_t, bool> s;
    return s;
}

inline void unmarkLinked(uint32_t blobAddr) {
    linkedSet().erase(blobAddr);
}

inline bool linkModuleInPlace(uint32_t blobAddr, LinkStats* statsOut = nullptr) {
    LinkStats st;
    if (rdU32(blobAddr) != 0x00666678u) {  // 'xff\0'
        return false;
    }
    if (linkedSet()[blobAddr]) {  // already linked in place
        if (statsOut)
            *statsOut = st;
        return true;
    }
    linkedSet()[blobAddr] = true;

    const uint32_t symCount = rdU32(blobAddr + 0x24);
    const uint32_t relTabCnt = rdU32(blobAddr + 0x38);
    const uint32_t sectCount = rdU32(blobAddr + 0x40);
    const uint32_t symOff = rdU32(blobAddr + 0x54);
    const uint32_t symStrOff = rdU32(blobAddr + 0x58);
    const uint32_t sectOff = rdU32(blobAddr + 0x5c);
    const uint32_t relocOff = rdU32(blobAddr + 0x64);

    // Section vaddrs (in-place: blob + file_off; type!=1 or no data -> 0)
    uint32_t secVaddr[32] = {0};
    for (uint32_t i = 0; i < sectCount && i < 32; i++) {
        const uint32_t e = blobAddr + sectOff + i * 0x20;
        const uint32_t stype = rdU32(e + 0x10);
        const uint32_t size = rdU32(e + 0x08);
        const uint32_t foff = rdU32(e + 0x1c);
        if (stype == 1 && size != 0 && foff != 0)
            secVaddr[i] = blobAddr + foff;
    }

    // Resolve a symbol index to its absolute address (0 = unresolved import).
    auto symTarget = [&](uint32_t idx) -> uint32_t {
        if (idx >= symCount)
            return 0;
        const uint32_t e = blobAddr + symOff + idx * 0x10;
        const uint32_t nameOff = rdU32(e);
        const uint32_t addr = rdU32(e + 4);
        const uint16_t sect = rdU16(e + 0x0e);
        if (sect != 0 && sect < 32 && secVaddr[sect] != 0)
            return secVaddr[sect] + addr;
        if (sect == 0 && nameOff != 0) {
            const char* name = reinterpret_cast<const char*>(static_cast<uintptr_t>(blobAddr + symStrOff + nameOff));
            if (name[0] != '\0') {
                // PS2 import fix-up (KERNEL 0x40007F78): hash + gSymbolHash lookup
                uint32_t resolved = 0;
                if (kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(name), resolved))
                    return resolved;
            }
        }
        return 0;
    };

    // Apply relocations (R_MIPS_32 only — the only type in the asset corpus).
    for (uint32_t t = 0; t < relTabCnt; t++) {
        const uint32_t te = blobAddr + relocOff + t * 0x1c;
        const uint32_t nEnt = rdU32(te + 0x04);
        const uint32_t sect = rdU32(te + 0x08);
        const uint32_t entOff = rdU32(te + 0x14);
        if (sect >= 32 || secVaddr[sect] == 0)
            continue;
        for (uint32_t i = 0; i < nEnt; i++) {
            const uint32_t re = blobAddr + entOff + i * 8;
            const uint32_t rAddr = rdU32(re);
            const uint32_t tyix = rdU32(re + 4);
            const uint32_t rtype = tyix & 0xff;
            const uint32_t symIdx = tyix >> 8;
            if (rtype != 2) {
                st.unresolved++;
                continue;
            }  // corpus: never happens
            const uint32_t target = symTarget(symIdx);
            if (target == 0) {
                st.unresolved++;
                continue;
            }  // runtime-linked later
            const uint32_t site = secVaddr[sect] + rAddr;
            wrU32(site, rdU32(site) + target);
            st.applied++;
        }
    }

    // Export pass (KERNEL 0x40007AE0 model): register named symbols (sect != 0)
    // as hash -> resident address in the gSymbolHash table.
    for (uint32_t i = 0; i < symCount; i++) {
        const uint32_t e = blobAddr + symOff + i * 0x10;
        const uint32_t nameOff = rdU32(e);
        const uint32_t addr = rdU32(e + 4);
        const uint16_t sect = rdU16(e + 0x0e);
        if (nameOff == 0 || sect == 0 || sect >= 32 || secVaddr[sect] == 0)
            continue;
        const char* name = reinterpret_cast<const char*>(static_cast<uintptr_t>(blobAddr + symStrOff + nameOff));
        if (name[0] == '\0')
            continue;
        kernel::xff2sym::registerResolvedSymbolByName(name, secVaddr[sect] + addr);
        st.exported++;
    }

    if (statsOut)
        *statsOut = st;
    return true;
}

template <typename Fn> inline void forEachImport(uint32_t blobAddr, Fn&& fn) {
    if (rdU32(blobAddr) != 0x00666678u)
        return;  // 'xff\0'
    const uint32_t symCount = rdU32(blobAddr + 0x24);
    const uint32_t symOff = rdU32(blobAddr + 0x54);
    const uint32_t symStrOff = rdU32(blobAddr + 0x58);
    for (uint32_t i = 0; i < symCount; i++) {
        const uint32_t e = blobAddr + symOff + i * 0x10;
        const uint32_t nameOff = rdU32(e);
        const uint16_t sect = rdU16(e + 0x0e);
        if (sect != 0 || nameOff == 0)
            continue;
        const char* name = reinterpret_cast<const char*>(static_cast<uintptr_t>(blobAddr + symStrOff + nameOff));
        if (name[0] != '\0')
            fn(name);
    }
}

}  // namespace xff_link
}  // namespace manager
