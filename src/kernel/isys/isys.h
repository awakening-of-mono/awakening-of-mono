#pragma once

#include "../kernel_decls.h"
#include <intrin.h>
#include "elf_info_header_struct.h"

namespace kernel {

// Exact port of _isysCreateSubMsgQueue (PREVIEW KERNEL 0x4001BB48). Six instructions, no relocations,
// UPGRADED: mods -- _isysCreateSubMsgQueue is hookable
inline void _isysCreateSubMsgQueue(void* queue, void* buf, std::uint32_t msgSize, std::uint32_t msgCount) {
    AOM_MOD_HOOK(_isysCreateSubMsgQueue, queue, buf, msgSize, msgCount);
    std::int32_t* rec = static_cast<std::int32_t*>(queue);
    rec[1] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(buf)));
    rec[0] = static_cast<std::int32_t>(msgSize);
    rec[2] = static_cast<std::int32_t>(msgCount);
    rec[3] = 0;
    rec[4] = 0;
}

// Exact port of isysCreateExceptionThread (PREVIEW KERNEL 0x4000B328)
// UPGRADED: mods -- isysCreateExceptionThread is hookable
inline void isysCreateExceptionThread() {
    AOM_MOD_HOOK(isysCreateExceptionThread);
    /* faithful empty: 0x4000B328 is `jr ra` + `nop` */
}

// Exact port of isysGetObjIdentifierByObj (PREVIEW KERNEL 0x40019F30): 12 instructions, FRAMELESS leaf,
// UPGRADED: mods -- isysGetObjIdentifierByObj is hookable
inline const char* isysGetObjIdentifierByObj(const IsysObj* obj) {
    AOM_MOD_HOOK(isysGetObjIdentifierByObj, obj);
    static const char* const kIsysObjIdentifiers[37] = {
        "Unknown ISYSObj", "ISYSModuleObj",   "ISYSEModuleObj",     "ISYSSubThreadObj",      "SheetHeaderObj",
        "SheetDataObj",    "ScriptObj",       "TextureObj",         "HinagataObj",           "ScriptCharObj",
        "LayoutObj",       "ScriptLayoutObj", "WindowObj",          "ScriptAnimationObj",    "ScriptSpriteObj",
        "SWaySegment",     "ISYSLetterObj",   "SCameraObj",         "AnimationDefObj",       "LightObj",
        "AmbientLightObj", "SubLinkObj",      "ScriptLwsOrientObj", "ScriptLwsOrientDefObj", "FogColObj",
        "GlobalLightObj",  "GameLightObj",    "DebugLineObject",    "ISysPathObj",           "LwsDemoOrientManagerObj",
        "SlowGroupObj",    "DrawContextObj",  "EventScriptObj",     "ScriptSpriteMenuObj",   "SpecialEffectObj",
        "MeshObject",      "GeoDispObj",
    };
    const std::uint8_t classByte = obj->type;
    return (classByte < 37) ? kIsysObjIdentifiers[classByte] : kIsysObjIdentifiers[0];
}

// Exact port of isysObjWaitSema (PREVIEW KERNEL 0x40019F98) / isysObjSignalSema (0x4001A010) — together they are
// UPGRADED: mods -- isysObjWaitSema is hookable
// UNRECOVERABLE: the concrete thread-id value stored in `owner`. The binary stores whatever
// GetThreadId returned; with a single host thread the value is never compared against anything but
// itself and -1, so it is unobservable. Choice: a fixed nonzero token, so that `owner != -1` means
// held and re-entry is detected exactly as the binary detects it. Tie-breaker: -1 is the only
// value the binary itself writes as a sentinel (0x4001A040 `addiu v1,zero,-1`), so keeping -1 for
// "free" and any nonzero for "held" preserves every comparison the tree actually performs.
inline void isysObjWaitSema() {
    AOM_MOD_HOOK(isysObjWaitSema);
    std::int32_t* const owner = &isysObjSemaOwner();
    std::int32_t* const count = &isysObjSemaCount();
    constexpr std::int32_t kHostThreadId = 1;  // see UNRECOVERABLE note above

    if (*owner == kHostThreadId) {
        *count = *count + 1;  // 40019fd0..dc: re-entry
        return;
    }
    *owner = kHostThreadId;  // 40019ff0 sw s0,0(s1)
    *count = 1;              // 40019ff4 sw v0,13048(v1)
}

// Exact port of isysObjSignalSema (PREVIEW KERNEL 0x4001A010)
// UPGRADED: mods -- isysObjSignalSema is hookable
inline void isysObjSignalSema() {
    AOM_MOD_HOOK(isysObjSignalSema);
    std::int32_t* const owner = &isysObjSemaOwner();
    std::int32_t* const count = &isysObjSemaCount();

    const std::int32_t remaining = *count - 1;  // 4001a020/24
    *count = remaining;                         // 4001a02c: delay slot, ALWAYS stored
    if (remaining != 0) {
        return;  // 4001a028 bne -> 4001a050
    }
    *owner = -1;  // 4001a044 sw v1,13044(a1)
}

// Exact port of isysAddGroupWithLinkParamNoWait (PREVIEW KERNEL 0x40019BE8): FIVE instructions, and four
// UPGRADED: mods -- isysAddGroupWithLinkParamNoWait is hookable
inline void isysAddGroupWithLinkParamNoWait(std::int32_t objPtr, std::int32_t groupId, int caller,
                                            std::int32_t linkParam) {
    AOM_MOD_HOOK(isysAddGroupWithLinkParamNoWait, objPtr, groupId, caller, linkParam);
    isysAddGroupWithLinkParam(objPtr, groupId, caller, linkParam);  // j 0x40018AD0
}

void iosLoaderReadFile(void*, const char*, int32_t);
std::int32_t isysInitModuleObj(std::int32_t, std::int32_t, std::int32_t);

// Exact port of isysCreateModuleObjFromFile (PREVIEW KERNEL 0x40008CE0)
// Name invented: not in the binary
// UPGRADED: mods -- isysCreateModuleObjFromFile is hookable
// isys object creator with buffer allocation, 76 instructions
// Creates and initializes an isys object with calculated buffer sizes
inline uint32_t isysCreateModuleObjFromFile(uint8_t* src, int32_t size, int32_t partition) {
    AOM_MOD_HOOK(isysCreateModuleObjFromFile, src, size, partition);
    std::int32_t* allocCounter = &execModuleSize();

    int32_t savedCounter = *allocCounter;  // 40008d24

    void* buf = iosMallocAlign(static_cast<Partition>(::kernel::rootPtn), static_cast<std::size_t>(size), 64);

    // Initialize buffer
    iosLoaderReadFile(buf, reinterpret_cast<const char*>(src), size);

    // Calculate size based on buffer contents
    const ElfInfoHeader* const hdr = static_cast<const ElfInfoHeader*>(buf);
    int32_t mode = hdr->lastLocalSymbol;
    int32_t count1 = static_cast<int32_t>(hdr->importCount);
    int32_t count2 = static_cast<int32_t>(hdr->symbolCount);

    int32_t increment = (mode == 0) ? 2 : (mode + 1);
    int32_t remaining = count2 - count1 - increment;

    int32_t size1 = (remaining != 0) ? ((remaining << 4) + 51) : 0;
    int32_t size2 = (count1 != 0) ? ((count1 << 4) + 51) : 0;

    int32_t baseSize = static_cast<int32_t>(strlen(reinterpret_cast<const char*>(src)));
    int32_t totalSize = baseSize + (size2 + size1) + 1;

    const uint32_t obj = static_cast<uint32_t>(
        _isysCreateObj(partition, ::kernel::kIsysEModuleObj, 64, totalSize,
                       ::kernel::name_registry::handleOf(::kernel::name_registry::fn::kernel::teardownWithFlags), 4));

    // Initialize object.  ps2mem keeps every host address this code handles below 4 GB
    // (ARENA_BASE 0x38000000 + 64 MB, module bases 0x40xxxxxx), so the narrowing is lossless.
    isysInitModuleObj(static_cast<std::int32_t>(obj), static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(src)),
                      static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(buf)));

    *allocCounter += size;
    int32_t delta = *allocCounter - savedCounter;
    ::kernel::ps2mem::ps2ptr<IsysModuleObj>(obj)->allocSize = static_cast<uint32_t>(delta);

    return obj;
}

// symbolDefModuleGroup global (KERNEL sect 5 NOBITS + 0x390 = 0x40032f80)
// Used by module/symbol lookup functions.
inline int32_t* symbolDefModuleGroup() {
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::kernel::symbolDefModuleGroup));
}

// Exact port of dldFindRelocSymbolName (PREVIEW KERNEL 0x4000B0A8)
// Name invented: not in the binary
// UPGRADED: mods -- dldFindRelocSymbolName is hookable
// KERNEL_relocated.bin 0x4000B0A8
//   88 instructions. Searches module groups for an address, returns associated pointer or 0.
//   Iterates through groups using isysGroupForFirst/Next/Exit, searching for address match.
inline void* dldFindRelocSymbolName(uint32_t targetAddr) {
    AOM_MOD_HOOK(dldFindRelocSymbolName, targetAddr);
    uint32_t s0, s1, s2, s3, heldGroup;
    uint32_t v0, v1, a0, a1, a4, elementOffset, element, symbol;
    uint32_t reloc, elementCount, symbolTable, group, relocOffset, relocsBase, relocAddr, elfInfoAddr, elementIndex,
        relocTotal;

    s1 = targetAddr;
    a1 = 0;
    a4 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(symbolDefModuleGroup()));
    s0 = 0;
    heldGroup = 0;

    // Get first group
    group = static_cast<uint32_t>(isysGroupForFirst(static_cast<int32_t>(a4)));

    if (group != 0) {
        for (;;) {  // 4000b0f0
            heldGroup = group;
            elfInfoAddr = ::kernel::ps2mem::ps2ptr<IsysModuleObj>(heldGroup)->elfInfo;
            v0 = static_cast<int32_t>(::kernel::ps2mem::ps2ptr<const ElfInfoHeader>(elfInfoAddr)->relocCount);

            [&]() {
                if (!(static_cast<int32_t>(v0) <= 0)) {
                    s0 = 0;  // Reset s0 for this outer loop iteration
                    relocAddr = ::kernel::ps2mem::ps2ptr<const ElfInfoHeader>(elfInfoAddr)->relocs;
                    relocTotal = v0;
                    s3 = 4;
                    s2 = 9;
                    relocOffset = 0;
                    relocsBase = relocAddr;

                    for (;;) {  // 4000b118
                        v0 = ::kernel::ps2mem::ps2ptr<const ElfInfoRelocation>(relocAddr)->type;

                        if (v0 == s3 || v0 == s2) {
                            v0 = ::kernel::ps2mem::ps2ptr<const ElfInfoRelocation>(relocAddr)->count;
                            if (v0 != 0) {
                                elementIndex = 0;
                                reloc = relocsBase + relocOffset;
                                symbolTable = ::kernel::ps2mem::ps2ptr<const ElfInfoHeader>(elfInfoAddr)->symbols;
                                elementCount = ::kernel::ps2mem::ps2ptr<ElfInfoRelocation>(reloc)->count;
                                element = ::kernel::ps2mem::ps2ptr<ElfInfoRelocation>(reloc)->elements;

                                for (;;) {  // 4000b148
                                    v0 = ::kernel::ps2mem::ps2ptr<const ElfInfoRelocationElement>(element)->info;
                                    v0 = (v0 >> 8) & 0xFF;
                                    v0 = v0 << 4;
                                    symbol = symbolTable + v0;

                                    v1 = ::kernel::ps2mem::ps2ptr<const ElfInfoSymbol>(symbol)->sectionIndex;
                                    if (v1 == 0) {
                                        v1 = ::kernel::ps2mem::ps2ptr<ElfInfoRelocation>(reloc)->sectionIndex;
                                        a4 = ::kernel::ps2mem::ps2ptr<const ElfInfoHeader>(elfInfoAddr)->sections;
                                        v1 = v1 << 5;
                                        elementOffset =
                                            ::kernel::ps2mem::ps2ptr<const ElfInfoRelocationElement>(element)->offset;
                                        v1 = v1 + a4;
                                        v0 = ::kernel::ps2mem::ps2ptr<const ElfInfoSection>(v1)->addr;
                                        v0 = v0 + elementOffset;

                                        if (v0 == s1) {
                                            // Found match!
                                            v1 =
                                                ::kernel::ps2mem::ps2ptr<const ElfInfoHeader>(elfInfoAddr)->symbolNames;
                                            v0 = ::kernel::ps2mem::ps2ptr<const ElfInfoSymbol>(symbol)->name;
                                            s0 = v1 + v0;
                                            return;
                                        }
                                    }
                                    elementIndex = elementIndex + 1;
                                    if (elementIndex >= elementCount)
                                        break;
                                    element = element + 0x8;
                                }
                            }
                        }
                        // 4000b1a4
                        s0 = s0 + 1;
                        relocOffset = relocOffset + 0x1C;
                        if (s0 >= relocTotal)
                            break;
                        relocAddr = relocAddr + 0x1C;
                    }
                }
                s0 = 0;
            }();

            // 4000b1bc
            if (s0 == 0) {
                a0 = group;
                a1 = 0;
                group = static_cast<uint32_t>(isysGroupForNext(static_cast<int32_t>(a0)));

                if (group != 0)
                    continue;
            }
            break;
        }
    }
    if (heldGroup != 0) {
        a0 = heldGroup;
        a1 = 0;
        isysGroupForExit(static_cast<int32_t>(a0));
    }
    v0 = s0;
    return reinterpret_cast<void*>(static_cast<uintptr_t>(v0));
}

}  // namespace kernel
