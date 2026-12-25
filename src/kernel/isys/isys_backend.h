#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdlib>  // std::getenv (AOM_DIAG_ISYSWALK gate)
#include "../kernel_decls.h"
#include "elf_info_header_struct.h"
#include "../sound/sg2_iop_backend.h"  // IosLoadIrxSimulation loads SG2IOPM1

// The program-module import rebind (defined in link/link_bridges.h): GAMECORE's DATA imports
// of disc-module exports are host cells, the one part of that binding static linking cannot do.
extern "C" void aomcc_isys_resolveProgramDataImports();

namespace kernel {
// Host equivalent of DldExceptionByOriginAdr (PREVIEW KERNEL 0x4000B210)
inline void DldExceptionByOriginAdr(intptr_t /*addr*/) { /* statically linked — cannot arise; see above */ }

// Host equivalent of IosLoadIrxSimulation (PREVIEW KERNEL 0x40009680)
// It loads LIBSD.IRX, SG2IOPM1.IRX and MC2_D.IRX through iosLoadIrx (0x4001D928). SG2IOPM1 is the
// ported driver (sound/iop/), laid into the host IOP RAM; LIBSD is the host mixer (spu2_backend.h)
// and MC2_D the host memory card, neither of which has a module image.
inline void IosLoadIrxSimulation() {
    iop::loadSg2Iopm1();  // 400096b8
}

// Host equivalent of isysAddGroupRelativeWithLinkParam (PREVIEW KERNEL 0x40018D30)
inline int32_t isysAddGroupRelativeWithLinkParam(int32_t objPtr, int32_t groupId, int32_t relObjPtr, int32_t mode,
                                                 int32_t /*t0 - never read by 0x40018D30*/, int32_t linkParam) {
    auto& mgr = getIsysManager();
    const int g = mgr.resolveGroupIndex(groupId);  // address- or index-keyed -> stable slot
    uint16_t idx = mgr.allocNode();
    if (idx == 0)
        return 0;                        // pool exhausted -> sltu v0,zero,0 = 0
    mgr.nodes[idx].objDataPtr = objPtr;  // sw s1,0(s0)
    mgr.nodes[idx].groupSlot = static_cast<int16_t>(g + 1);
    mgr.nodes[idx].linkParam = linkParam;  // sw s4,8(s0)

    uint16_t rel = 0;
    if (relObjPtr != 0) {  // a2 is a node: linkObjectHierarchy passes the one its scan stopped on (0x4010AAAC)
        const int last = mgr.lastNodeOf(relObjPtr);
        if (last != 0 && mgr.nodes[last].groupSlot == g + 1)
            rel = static_cast<uint16_t>(last);
    }
    if (relObjPtr != 0 && rel == 0) {
        for (uint16_t i = mgr.groups[g].firstLink; i != 0 && i < ISYS_MAX_NODES; i = mgr.nodes[i].nextLink) {
            if (mgr.nodes[i].objDataPtr == relObjPtr) {
                rel = i;
                break;
            }
        }
    }

    if (relObjPtr == 0) {  // 0x4001870C: the node becomes the list
        mgr.nodes[idx].prevLink = 0;
        mgr.nodes[idx].nextLink = 0;
        mgr.groups[g].firstLink = idx;
        mgr.groups[g].count = 1;
    } else if (rel == 0) {
        // HOST-only case: the objDataPtr fold lost the node and it is not in this group.
        // Splicing into an unknown chain would corrupt it, so append as
        // isysAddGroupWithLinkParam does.
        uint16_t last = 0;
        for (uint16_t i = mgr.groups[g].firstLink; i != 0 && i < ISYS_MAX_NODES; i = mgr.nodes[i].nextLink)
            last = i;
        mgr.nodes[idx].nextLink = 0;
        mgr.nodes[idx].prevLink = static_cast<int16_t>(last);
        if (last != 0)
            mgr.nodes[last].nextLink = idx;
        else
            mgr.groups[g].firstLink = idx;
        mgr.groups[g].count++;
    } else if (mode == 0) {  // 0x40018790: insert BEFORE rel
        uint16_t prev = static_cast<uint16_t>(mgr.nodes[rel].prevLink);
        mgr.nodes[idx].prevLink = static_cast<int16_t>(prev);
        mgr.nodes[idx].nextLink = rel;
        mgr.nodes[rel].prevLink = static_cast<int16_t>(idx);
        if (prev != 0)
            mgr.nodes[prev].nextLink = idx;
        else
            mgr.groups[g].firstLink = idx;
        mgr.groups[g].count++;
    } else {  // 0x400188A0: insert AFTER rel (a3==1)
        uint16_t next = mgr.nodes[rel].nextLink;
        mgr.nodes[idx].prevLink = static_cast<int16_t>(rel);
        mgr.nodes[idx].nextLink = next;
        mgr.nodes[rel].nextLink = idx;
        if (next != 0)
            mgr.nodes[next].prevLink = static_cast<int16_t>(idx);
        mgr.groups[g].count++;
    }
    return 1;
}

inline std::unordered_map<int32_t, void (*)(int32_t)>& isysHostObjFuncs() {
    static std::unordered_map<int32_t, void (*)(int32_t)> fns;
    return fns;
}
inline void isysCallObjCodeAddr(uint32_t fn, int32_t obj) {
    auto& fns = isysHostObjFuncs();
    const auto it = fns.find(::kernel::name_registry::functionOf(fn));
    if (it != fns.end()) {
        it->second(obj);
        return;
    }
    ::kernel::name_registry::missingFunction(
        "isys object code address", fn, "(obj 0x%08x type %u)", static_cast<unsigned>(obj),
        static_cast<unsigned>(ps2mem::ps2ptr<IsysObj>(static_cast<uint32_t>(obj))->type));
}

inline void* iosMallocAlignFromGlobal(std::size_t size, std::size_t alignment);  // 0x4000A1A8
inline void* iosMallocAlign16FromGlobal(std::size_t size);                       // 0x4000A1D0
inline void* allocVarSize(std::uint32_t size, std::uint32_t align);
inline void* alloc64Bytes(std::uint32_t size);
inline void* destroyAndReturnZero();
inline std::int32_t printfNoop(const char* fmt, ...);
using IsysLoaderPrintFn = int32_t (*)(const char*, ...);
inline uint32_t isysCallLoaderAllocCodeAddr(uint32_t word, uint32_t size, uint32_t align) {
    namespace fn = ::kernel::name_registry::fn;
    void* p = nullptr;
    switch (::kernel::name_registry::functionOf(word)) {
    case fn::kernel::iosMallocAlignFromGlobalPtn:
        p = iosMallocAlignFromGlobal(size, align);
        break;
    case fn::kernel::iosMallocAlign16FromGlobalPtn:
        p = iosMallocAlign16FromGlobal(size);
        break;
    case fn::kernel::allocVarSize:
        p = allocVarSize(size, align);
        break;
    case fn::kernel::alloc64Bytes:
        p = alloc64Bytes(size);
        break;
    case fn::kernel::destroyAndReturnZero:
        p = destroyAndReturnZero();
        break;
    default:
        ::kernel::name_registry::missingFunction("loader alloc", word, "(a0=0x%08x a1=0x%08x)",
                                                 static_cast<unsigned>(size), static_cast<unsigned>(align));
        break;
    }
    return static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(p));
}
inline IsysLoaderPrintFn isysLoaderPrintCodeAddr(uint32_t word) {
    if (::kernel::name_registry::functionOf(word) == ::kernel::name_registry::fn::kernel::printfNoop)
        return &printfNoop;
    ::kernel::name_registry::missingFunction("loader print", word);
    return nullptr;
}

// Host equivalent of isysDisposeModuleObjRelocationElement (PREVIEW KERNEL 0x4000A090)
inline void isysDisposeModuleObjRelocationElement(int32_t obj) {
    // PS2: processes relocation table entries and frees reloc data
    // PC: data modules are position-independent, no relocs to dispose
    if (obj == 0)
        return; /* suppress unused warning */
}

// Host equivalent of isysGetGroupSrhNext (PREVIEW KERNEL 0x40019F60) -- a leaf with no frame (entry
inline int32_t isysGetGroupSrhNext(int32_t objPtr) {
    auto& mgr = getIsysManager();
    int& cursor = mgr.lastNode;
    if (objPtr == 0)
        return 0;  // PS2 takes a node pointer; 0 = no node
    int at = 0;
    if (cursor > 0 && cursor < ISYS_MAX_NODES && mgr.nodes[cursor].objDataPtr == objPtr) {
        at = cursor;
    } else {
        const int w = mgr.walkFind(objPtr);
        if (w >= 0)
            at = mgr.walks[w].node;
        for (int i = 1; at == 0 && i < ISYS_MAX_NODES; i++) {
            if (mgr.nodes[i].objDataPtr == objPtr) {
                at = i;
                break;
            }
        }
    }
    uint16_t next = (at != 0) ? mgr.nodes[at].nextLink : static_cast<uint16_t>(0);
    if (next == 0 || next >= ISYS_MAX_NODES) {
        cursor = 0;
        return 0;
    }
    cursor = next;
    return mgr.nodes[next].objDataPtr;
}

inline bool isysWalkDiagOn() {
    static const bool on = AOM_DBG_ON(DiagIsyswalk);
    return on;
}

// The group a walker under test is iterating; 0 = none.  Set by that walker, read here only.
inline int32_t& isysWalkDiagWatchKey() {
    static int32_t key = 0;
    return key;
}

// The watched group's own node for `objPtr` (0 = the object is not in it), and membership of a
// node index.  Non-mutating (no resolveGroupIndex insert) and bounded by that one chain, so both
// are cheap enough to run on every step.
inline int isysWalkDiagWatchedNodeOf(int32_t objPtr) {
    auto& mgr = getIsysManager();
    const int32_t key = isysWalkDiagWatchKey();
    if (key == 0)
        return 0;
    auto it = mgr.groupKeyMap.find(key);
    if (it == mgr.groupKeyMap.end())
        return 0;
    for (uint16_t i = mgr.groups[it->second].firstLink, guard = 0;
         i != 0 && i < ISYS_MAX_NODES && guard < ISYS_MAX_NODES; i = mgr.nodes[i].nextLink, ++guard) {
        if (mgr.nodes[i].objDataPtr == objPtr)
            return static_cast<int>(i);
    }
    return 0;
}

inline bool isysWalkDiagInWatched(int node) {
    auto& mgr = getIsysManager();
    const int32_t key = isysWalkDiagWatchKey();
    if (key == 0 || node == 0)
        return true;
    auto it = mgr.groupKeyMap.find(key);
    if (it == mgr.groupKeyMap.end())
        return true;
    for (uint16_t i = mgr.groups[it->second].firstLink, guard = 0;
         i != 0 && i < ISYS_MAX_NODES && guard < ISYS_MAX_NODES; i = mgr.nodes[i].nextLink, ++guard) {
        if (static_cast<int>(i) == node)
            return true;
    }
    return false;
}

// Group slot whose chain contains node `node`, or -1 (the host node carries no group field).
inline int isysWalkDiagGroupOf(int node) {
    auto& mgr = getIsysManager();
    for (int g = 0; g < mgr.nextGroupIdx && g < ISYS_MAX_GROUPS; ++g) {
        for (uint16_t i = mgr.groups[g].firstLink, guard = 0; i != 0 && i < ISYS_MAX_NODES && guard < ISYS_MAX_NODES;
             i = mgr.nodes[i].nextLink, ++guard) {
            if (static_cast<int>(i) == node)
                return g;
        }
    }
    return -1;
}

// Every node holding `objPtr`, rendered as "n<idx>/g<slot>/rc<n>/del<n>/nx<idx>".  Returns the count.
inline int isysWalkDiagNodesOf(int32_t objPtr, char* out, size_t cap) {
    auto& mgr = getIsysManager();
    size_t w = 0;
    int n = 0;
    if (cap)
        out[0] = '\0';
    for (int i = 1; i < ISYS_MAX_NODES; ++i) {
        if (mgr.nodes[i].objDataPtr != objPtr)
            continue;
        ++n;
        if (w + 64 < cap) {
            // rc is the OBJECT's counter, so it reads the same on every node listed here --
            // that sameness is the point (one counter per object, shared by every group).
            int k = std::snprintf(out + w, cap - w, "%sn%d/g%d/rc%d/del%d/nx%d", n > 1 ? " " : "", i,
                                  isysWalkDiagGroupOf(i), static_cast<int>(isysObjRefCount(objPtr)),
                                  static_cast<int>(mgr.nodes[i].deleteFlag), static_cast<int>(mgr.nodes[i].nextLink));
            if (k > 0)
                w += static_cast<size_t>(k);
        }
    }
    return n;
}

// Whole chain of the group `groupKey` keys, in link order.
inline void isysWalkDiagDumpGroup(const char* what, int32_t groupKey) {
    auto& mgr = getIsysManager();
    const int g = mgr.resolveGroupIndex(groupKey);
    std::fprintf(stderr, "[isys-walk] %s key=0x%08x slot=%d first=%d count=%d\n", what, static_cast<unsigned>(groupKey),
                 g, static_cast<int>(mgr.groups[g].firstLink), static_cast<int>(mgr.groups[g].count));
    int pos = 0;
    for (uint16_t i = mgr.groups[g].firstLink; i != 0 && i < ISYS_MAX_NODES && pos < 64;
         i = mgr.nodes[i].nextLink, ++pos) {
        const int32_t obj = mgr.nodes[i].objDataPtr;
        unsigned type = 0xffu;
        if (obj != 0)
            type = reinterpret_cast<IsysObj*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj)))->type;
        std::fprintf(stderr, "[isys-walk]   [%d] n%d obj=0x%08x type=%u rc=%d del=%d prev=%d next=%d\n", pos,
                     static_cast<int>(i), static_cast<unsigned>(obj), type, static_cast<int>(isysObjRefCount(obj)),
                     static_cast<int>(mgr.nodes[i].deleteFlag), static_cast<int>(mgr.nodes[i].prevLink),
                     static_cast<int>(mgr.nodes[i].nextLink));
    }
}

// Host equivalent of isysGroupForExit (PREVIEW KERNEL 0x40019D38)
void isysGroupForExit(int32_t objPtr) {
    getIsysManager().walkClose(objPtr);
    --isysObjRefCount(objPtr);  // 40019da4/ac/b0
}

// Host equivalent of isysGroupForFirst (PREVIEW KERNEL 0x40019690)
// A member whose object is 0 (isysAddGroupWithLinkParam takes one: demo_op1 adds SCRGetFirstObj's
// 0 for a class with no object) is stepped over here and in isysGroupForNext: the binary returns
// its node and the caller reads object 0 in low RAM, but a host 0 return ends the walk.
int32_t isysGroupForFirst(int32_t groupId) {
    auto& mgr = getIsysManager();
    const int32_t diagKey = groupId;           // AOM_DIAG_ISYSWALK
    groupId = mgr.resolveGroupIndex(groupId);  // address- or index-keyed -> stable slot
    uint16_t idx = mgr.groups[groupId].firstLink;
    while (idx != 0 && idx < ISYS_MAX_NODES) {
        auto& node = mgr.nodes[idx];
        if (node.objDataPtr != 0 && node.deleteFlag == 0 && (isysObjFlags(node.objDataPtr) & 1) == 0) {
            ++isysObjRefCount(node.objDataPtr);  // 40019788/8c/90
            // PS2 returns the node here (400197bc `daddu v0,s0,zero`); the host returns the
            // object, so the node is handed to the walk table instead.
            mgr.walkOpen(groupId, node.objDataPtr, static_cast<int>(idx));
            mgr.lastNode = idx;
            if (isysWalkDiagOn() && diagKey == isysWalkDiagWatchKey()) {
                static int budget = 8;
                char nodes[512];
                const int dup = isysWalkDiagNodesOf(node.objDataPtr, nodes, sizeof nodes);
                if (budget > 0 || dup > 1) {
                    if (budget > 0)
                        --budget;
                    std::fprintf(stderr,
                                 "[isys-walk] FIRST key=0x%08x slot=%d -> n%d obj=0x%08x "
                                 "rc=%d dup=%d | %s\n",
                                 static_cast<unsigned>(diagKey), groupId, static_cast<int>(idx),
                                 static_cast<unsigned>(node.objDataPtr),
                                 static_cast<int>(isysObjRefCount(node.objDataPtr)), dup, nodes);
                }
            }
            return node.objDataPtr;
        }
        idx = node.nextLink;
    }
    return 0;
}

// Host equivalent of isysGroupForFirstForce (PREVIEW KERNEL 0x400197E0), rule 4(b) isys plumbing: returns
// the object where the binary returns the node, like isysGroupForFirst.  Unlike ForFirst it tests
// NO flag: 40019848 `lhu v0,0(s2)` takes the group's first link and 40019884..90 bump that object's
// refcount whatever its node deleteFlag or request bit, so iosDlSwap unlocks pending-delete objects.
inline int32_t isysGroupForFirstForce(int32_t groupId) {
    auto& mgr = getIsysManager();
    const int g = mgr.resolveGroupIndex(groupId);
    const uint16_t idx = mgr.groups[g].firstLink;  // 40019848
    if (idx == 0 || idx >= ISYS_MAX_NODES)
        return 0;  // 4001984c / 4001987c
    const int32_t obj = mgr.nodes[idx].objDataPtr;
    ++isysObjRefCount(obj);  // 40019884..90
    mgr.walkOpen(g, obj, static_cast<int>(idx));
    mgr.lastNode = idx;
    return obj;
}

// Host equivalent of isysGroupForNext (PREVIEW KERNEL 0x40019C50)
int32_t isysGroupForNext(int32_t prevObjPtr) {
    auto& mgr = getIsysManager();
    const int w = mgr.walkFind(prevObjPtr);
    int cur = (w >= 0) ? mgr.walks[w].node : 0;
    // A node freed under an open walk is zeroed and its
    // nextLink re-points into the free list, so re-check it still holds the object before
    // stepping through it.
    if (cur != 0 && mgr.nodes[cur].objDataPtr != prevObjPtr)
        cur = 0;
    if (cur == 0 && prevObjPtr != 0) {
        for (int i = 1; i < ISYS_MAX_NODES; i++)
            if (mgr.nodes[i].objDataPtr == prevObjPtr) {
                cur = i;
                break;
            }
    }
    // AOM_DIAG_ISYSWALK: read-only replay, for objects in the watched group -- which node the
    // step resolved to, whether it came from the walk table or the fallback scan, and whether
    // the successor is still in the watched chain.
    if (isysWalkDiagOn()) {
        const int own = isysWalkDiagWatchedNodeOf(prevObjPtr);
        if (own != 0) {
            int nxt = 0;
            for (uint16_t n = cur ? mgr.nodes[cur].nextLink : uint16_t(0); n != 0 && n < ISYS_MAX_NODES;
                 n = mgr.nodes[n].nextLink) {
                if (mgr.nodes[n].deleteFlag == 0 && (isysObjFlags(mgr.nodes[n].objDataPtr) & 1) == 0) {
                    nxt = n;
                    break;
                }
            }
            const int wgrp = (w >= 0) ? mgr.walks[w].group : -1;
            const bool watched = (wgrp >= 0) && isysWalkDiagInWatched(cur);
            const bool anomaly =
                (w < 0) || (watched && cur != own) || (watched && nxt != 0 && !isysWalkDiagInWatched(nxt));
            static int budget = 24;
            if (anomaly || budget > 0) {
                if (!anomaly && budget > 0)
                    --budget;
                char nodes[512];
                isysWalkDiagNodesOf(prevObjPtr, nodes, sizeof nodes);
                std::fprintf(
                    stderr,
                    "[isys-walk] NEXT prev=0x%08x own=n%d cur=n%d(g%d) src=%s -> n%d(g%d,in%d) "
                    "obj=0x%08x%s | %s\n",
                    static_cast<unsigned>(prevObjPtr), own, cur, isysWalkDiagGroupOf(cur), w >= 0 ? "walk" : "scan",
                    nxt, isysWalkDiagGroupOf(nxt), isysWalkDiagInWatched(nxt) ? 1 : 0,
                    static_cast<unsigned>(nxt ? mgr.nodes[nxt].objDataPtr : 0), anomaly ? "  <== ANOMALY" : "", nodes);
            }
        }
    }
    if (cur == 0)
        return 0;
    uint16_t next = mgr.nodes[cur].nextLink;  // 40019c60 lhu v0,14(a1)
    while (next != 0 && next < ISYS_MAX_NODES) {
        auto& node = mgr.nodes[next];
        if (node.objDataPtr != 0 && node.deleteFlag == 0 && (isysObjFlags(node.objDataPtr) & 1) == 0) {  // 40019c94/ca4
            --isysObjRefCount(prevObjPtr);       // 40019cb4/b8/bc
            ++isysObjRefCount(node.objDataPtr);  // 40019cc0..cc
            if (w >= 0) {
                mgr.walks[w].obj = node.objDataPtr;
                mgr.walks[w].node = next;
            }
            mgr.lastNode = next;
            return node.objDataPtr;
        }
        next = node.nextLink;
    }
    return 0;  // 40019c8c -> 40019cd0: v0 = 0, refCounts untouched
}

// Host equivalent of isysGroupForNextForce (PREVIEW KERNEL 0x40019CD8), rule 4(b) isys plumbing.
inline int32_t isysGroupForNextForce(int32_t prevObjPtr) {
    auto& mgr = getIsysManager();
    const int w = mgr.walkFind(prevObjPtr);
    int cur = (w >= 0) ? mgr.walks[w].node : 0;
    if (cur != 0 && mgr.nodes[cur].objDataPtr != prevObjPtr)
        cur = 0;
    if (cur == 0 && prevObjPtr != 0) {
        for (int i = 1; i < ISYS_MAX_NODES; i++)
            if (mgr.nodes[i].objDataPtr == prevObjPtr) {
                cur = i;
                break;
            }
    }
    if (cur == 0)
        return 0;
    const uint16_t next = mgr.nodes[cur].nextLink;  // 40019cdc
    if (next == 0 || next >= ISYS_MAX_NODES)
        return 0;  // 40019ce0 / 40019d08
    const int32_t obj = mgr.nodes[next].objDataPtr;
    --isysObjRefCount(prevObjPtr);  // 40019d10..18
    ++isysObjRefCount(obj);         // 40019d1c..28
    if (w >= 0) {
        mgr.walks[w].obj = obj;
        mgr.walks[w].node = next;
    }
    mgr.lastNode = next;
    return obj;
}

inline int32_t isysWalkLinkParam(int32_t objPtr) {
    auto& mgr = getIsysManager();
    const int w = mgr.walkFind(objPtr);
    if (w >= 0)
        return mgr.nodes[mgr.walks[w].node].linkParam;
    for (int i = 1; i < ISYS_MAX_NODES; i++) {
        if (mgr.nodes[i].objDataPtr == objPtr)
            return mgr.nodes[i].linkParam;
    }
    return 0;
}

// Host equivalent of isysGroupGetObjNumForce (PREVIEW KERNEL 0x400198E0)
inline int32_t isysGroupGetObjNumForce(int32_t groupId) {
    auto& mgr = getIsysManager();
    return mgr.groups[mgr.resolveGroupIndex(groupId)].count;  // address- or index-keyed -> stable slot
}

// Host equivalent of isysInitGroup (PREVIEW KERNEL 0x40019BD8)
inline void isysInitGroup(int32_t groupId) {
    auto& mgr = getIsysManager();
    auto& g = mgr.groups[mgr.resolveGroupIndex(groupId)];  // address- or index-keyed -> stable slot
    g.firstLink = 0;
    g.count = 0;
    // The two halfword stores themselves.
    if (static_cast<uint32_t>(groupId) >= 0x10000u)
        *ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(groupId)) = 0;
}

// Defined in isys/isys_module_obj_place.h, which kernel.h includes after this file.
inline void* isysPlaceModuleObj(std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t,
                                std::int32_t, std::int32_t);
inline void registerModuleExportSymbols(std::int32_t obj, std::int32_t partition);

// Host equivalent of isysInitObjSystem (RETAIL KERNEL 0x4001B118)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x40019E10 -- a 0x52080-byte pool, 14000 nodes (preview 15000)
// The pool is the host IsysObjManager, not PS2 memory; the iosCreateSema(1, 1, 0) at 4001b1b0 is its
// std::mutex.
inline void isysInitObjSystem() {
    getIsysManager().init();
}

// Host equivalent of isysLaunchExecModule (PREVIEW KERNEL 0x40009C70) -- 19 instructions.
// Rule 4(b), XFF-link plumbing: isysLaunchModule, FlushCache(0) and FlushCache(2), then a jalr to the
// module's own entry point; the host links the modules statically.
inline void isysLaunchExecModule(int32_t /*moduleObjPtr*/) {
    /* static linking -- module entry points called directly */
}

// Host equivalent of isysLaunchModule (PREVIEW KERNEL 0x40008FC8)
// Rule 4(b), XFF-link plumbing: resolves and relocates every module of the load group at run time; the
// host links the modules statically.
inline void isysLaunchModule(int32_t /*moduleObjPtr*/) {
    /* static linking — no runtime relocation needed */
}

#include "isys_move_module_obj.h"

// Host equivalent of isysResolveAllProgramModule (PREVIEW KERNEL 0x40009B78)
inline void isysResolveAllProgramModule() {
    aomcc_isys_resolveProgramDataImports();
}

// Host equivalent of isysSearchModuleFuncNameByAddr (PREVIEW KERNEL 0x40009750)
inline std::int32_t isysSearchModuleFuncNameByAddr(char* /*moduleNameOut*/, char* /*funcNameOut*/,
                                                   std::intptr_t /*addr*/) {
    return 0;  // no runtime-loaded modules on the host -> never found
}

// Host equivalent of isysSearchModuleSymbolByGroup (PREVIEW KERNEL 0x40009908)
inline int32_t isysSearchModuleSymbolByGroup(const char* name, int32_t /*grp*/) {
    if (!name)
        return 0;
    int32_t result = 0;
    // Search global symbol table, ignoring the group parameter (no runtime modules)
    if (kernel::isysSearchSymbol(&result, ::kernel::MakeStrHashValue(name)) == 1) {
        return result;
    }
    return 0;
}

// Host equivalent of isysWriteLinkerScriptFile (PREVIEW KERNEL 0x4000A828)
inline void isysWriteLinkerScriptFile() { /* loader dev tool — statically linked; see above */ }

// Host equivalent of readEModule (PREVIEW KERNEL 0x4000A760) -- 50 instructions.
inline void readEModule(int32_t /*obj*/) { /* rule 4(a): CD/loader file lookup, see above */ }

}  // namespace kernel

#include "isys_object.h"
#include "isys_module.h"
