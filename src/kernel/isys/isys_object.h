#pragma once

#include "../kernel_decls.h"
#include "../platform/coop_context_backend.h"

namespace kernel {
// Exact port of _isysCreateObj (PREVIEW KERNEL 0x40019A08)
// UPGRADED: mods -- _isysCreateObj is hookable
// UNRECOVERABLE: `ra` (0x40019A18 daddu s3,ra) is the caller's PS2 return address, passed as the
// partition's pc and stored at obj+4. A host call has no PS2 code address; 0 is a choice, the
// value obj+4 held before. Tie-breaker: 0 is never a valid code address, so no reader can mistake it.
inline int32_t _isysCreateObj(int32_t partition, int32_t type, int32_t baseSize, int32_t dataSize, int32_t destructor,
                              int32_t alignment) {
    AOM_MOD_HOOK(_isysCreateObj, partition, type, baseSize, dataSize, destructor, alignment);
    const uint32_t callerPc = 0;
    const Partition ptn =
        iosCreatePartitionWithPc(partition, static_cast<size_t>(baseSize + dataSize + 36), callerPc);  // 40019a2c / a44
    if (ptn == 0)
        return 0;  // 40019a58
    auto* o = static_cast<IsysObj*>(iosMallocAlign(ptn, static_cast<size_t>(baseSize),
                                                   static_cast<size_t>(alignment)));  // 40019a60
    if (o == nullptr)
        return 0;                          // 40019a6c
    o->type = static_cast<uint8_t>(type);  // 40019a74
    o->groupIterCount = 0;
    o->partition = static_cast<uint32_t>(ptn);                         // 40019a7c
    const uint16_t typeHalf = static_cast<uint16_t>(o->typeAndState);  // 40019a80 lhu v1,8(a0)
    o->creatorPc = callerPc;
    o->destructor = static_cast<uint32_t>(destructor);
    o->immediateDeleteFunc = 0;
    o->typeAndState = typeHalf;  // 40019a90
    o->lastLink = 0;
    o->firstLink = 0;
    return static_cast<int32_t>(reinterpret_cast<uintptr_t>(o));
}

// Exact port of isysDeleteAllGroup (PREVIEW KERNEL 0x400194D0), full body traced (mutex/refcount preamble at
// UPGRADED: mods -- isysDeleteAllGroup is hookable
inline void isysDeleteAllGroup(int32_t objPtr, int32_t (*predicateFn)(int32_t)) {
    AOM_MOD_HOOK(isysDeleteAllGroup, objPtr, predicateFn);
    auto& mgr = getIsysManager();
    // The binary walks the OBJECT's own chain (obj+0x0C, node+0x12), which isysAddGroupWithLinkParam appends to
    // (retail 0x40019F10). The host pool keeps no such chain: addSeq gives the same nodes in the same order.
    const auto nextOfObj = [&mgr, objPtr](uint32_t afterSeq) {
        uint16_t best = 0;
        for (int i = 1; i < ISYS_MAX_NODES; ++i) {
            const IsysLinkNode& n = mgr.nodes[i];
            if (n.objDataPtr == objPtr && n.addSeq > afterSeq && (best == 0 || n.addSeq < mgr.nodes[best].addSeq))
                best = static_cast<uint16_t>(i);
        }
        return best;
    };
    uint16_t idx = objPtr != 0 ? nextOfObj(0) : 0;  // lhu v0,12(s3)
    while (idx != 0) {
        auto& node = mgr.nodes[idx];
        const bool shouldDelete = (predicateFn == nullptr) || (predicateFn(node.linkParam) != 0);
        if (shouldDelete && node.deleteFlag != 1) {
            node.deleteFlag = 1;                                                    // sb v1,12(s0)
            node.pendingDeletePrev = static_cast<uint16_t>(mgr.pendingDeleteHead);  // sh v0,22(s0)
            mgr.pendingDeleteHead = idx;                                            // sw s0,13508(v1)
        }
        idx = nextOfObj(node.addSeq);  // lhu v0,18(s0)
    }
}

// Exact port of isysDeleteGroupAllObj (PREVIEW KERNEL 0x40019338)
// Nothing is freed here: isysDeleteObjManager frees each flagged node once its object's refcount
// is 0.  The recursive-mutex pair is omitted, as in isysDeleteAllGroup.  groupSlot is node+4.
inline void isysDeleteGroupAllObj(int32_t groupId) {
    auto& mgr = getIsysManager();
    const int g = mgr.resolveGroupIndex(groupId);  // address- or index-keyed -> stable slot
    uint16_t idx = mgr.groups[g].firstLink;        // 400193a0
    while (idx != 0 && idx < ISYS_MAX_NODES) {
        IsysLinkNode& node = mgr.nodes[idx];
        if (node.deleteFlag != 1) {                                                 // 400193f8 beql
            node.deleteFlag = 1;                                                    // 40019400
            node.pendingDeletePrev = static_cast<uint16_t>(mgr.pendingDeleteHead);  // 40019420/2c
            mgr.pendingDeleteHead = idx;                                            // 40019430
        }
        node.groupSlot = 0;   // 4001943c sw zero,4(a0)
        idx = node.nextLink;  // 40019434 lhu v0,14(a0)
    }
    mgr.groups[g].firstLink = 0;  // 40019468
    mgr.groups[g].count = 0;      // 40019470
    if (static_cast<uint32_t>(groupId) >= 0x10000u)
        *ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(groupId)) = 0;
}

// Replaces isysDeleteGroupWithLinkParam (0x40019150):
//   Removes object from group's linked list.
// Exact port of isysDeleteGroupWithLinkParam (PREVIEW KERNEL 0x40019150)
inline void isysDeleteGroupWithLinkParam(int32_t objPtr, int32_t groupId, int /*linkParam*/, int32_t /*caller*/) {
    auto& mgr = getIsysManager();
    groupId = mgr.resolveGroupIndex(groupId);  // address- or index-keyed -> stable slot
    uint16_t idx = mgr.groups[groupId].firstLink;
    while (idx != 0 && idx < ISYS_MAX_NODES) {
        if (mgr.nodes[idx].objDataPtr == objPtr) {
            // Unlink
            uint16_t prev = static_cast<uint16_t>(mgr.nodes[idx].prevLink);
            uint16_t next = mgr.nodes[idx].nextLink;
            if (prev != 0)
                mgr.nodes[prev].nextLink = next;
            else
                mgr.groups[groupId].firstLink = next;
            if (next != 0)
                mgr.nodes[next].prevLink = static_cast<int16_t>(prev);
            mgr.freeNode(idx);
            if (mgr.groups[groupId].count > 0)
                mgr.groups[groupId].count--;
            return;
        }
        idx = mgr.nodes[idx].nextLink;
    }
}

// Exact port of isysDeleteObjManager (RETAIL KERNEL 0x40019758)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x400183E0 -- retail drops two side-effect-free list walks the host never had
// UPGRADED: coop -- a destroyed object's player tag is dropped
// UPGRADED: mods -- isysDeleteObjManager is hookable
inline void isysDeleteObjManager() {
    AOM_MOD_HOOK(isysDeleteObjManager);
    auto& mgr = getIsysManager();

    uint16_t keptLink = 0;                                        // 4001846c s1 = 0
    uint16_t cur = static_cast<uint16_t>(mgr.pendingDeleteHead);  // 40018464
    while (cur != 0 && cur < ISYS_MAX_NODES) {
        IsysLinkNode& n = mgr.nodes[cur];
        const uint16_t next = n.pendingDeletePrev;  // 40018480 lhu v0,22(a0)
        if (isysObjRefCount(n.objDataPtr) == 0) {   // 400184b0 lbu v1,9(v0)
            mgr.unlinkFreeNode(cur);                // 400184bc jal 0x40018988
        } else {
            n.pendingDeletePrev = keptLink;  // 400184e4 / 400184e8
            keptLink = cur;
        }
        cur = next;
    }
    mgr.pendingDeleteHead = keptLink;  // 40018500

    int32_t keptObj = 0;                  // 4001854c s4
    int32_t destroy = 0;                  // 40018558 s5
    int32_t obj = mgr.requestDeleteHead;  // 40018550
    while (obj != 0) {
        IsysObj* o = ps2mem::ps2ptr<IsysObj>(static_cast<uint32_t>(obj));
        const int32_t next = static_cast<int32_t>(o->nextDeleteRequest);             // 40018580 lw s3,16(s1)
        if ((o->typeAndState & ~(kIsysObjTypeMask | kIsysObjDeleteRequest)) != 0) {  // refcount or lock
            o->nextDeleteRequest = static_cast<uint32_t>(keptObj);                   // 40018600
            keptObj = obj;
        } else {
            for (int i = 1; i < ISYS_MAX_NODES; ++i)  // 400185b8 jal 0x40018988
                if (mgr.nodes[i].objDataPtr == obj)
                    mgr.unlinkFreeNode(static_cast<uint16_t>(i));
            o->nextDeleteRequest = static_cast<uint32_t>(destroy);  // 400185ec / 400185b0
            destroy = obj;
            o->firstLink = 0;  // 400185f8 sh zero,12(s1)
        }
        obj = next;
    }
    mgr.requestDeleteHead = keptObj;  // 40018620

    while (destroy != 0) {
        IsysObj* o = ps2mem::ps2ptr<IsysObj>(static_cast<uint32_t>(destroy));
        const int32_t next = static_cast<int32_t>(o->nextDeleteRequest);  // 4001862c lw s0,16(s1)
        const uint32_t fn = o->destructor;                                // 40018624 lw v0,20(s1)
        if (fn != 0)
            isysCallObjCodeAddr(fn, destroy);  // 40018630 jalr v0
        ::kernel::platform::coop::forgetObject(static_cast<std::uint32_t>(destroy));
        iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(o->partition)));  // 40018638/3c
        destroy = next;
    }
}

namespace platform {
// Exact port of isysGetLinkMax (RETAIL KERNEL 0x4001B230)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x40019F28 -- 14000 links (preview 15000)
// UPGRADED: mods -- isysGetLinkMax is hookable
inline int isysGetLinkMax() {
    AOM_MOD_HOOK(isysGetLinkMax);
    return 14000;
}
}  // namespace platform

// Exact port of isysGetLinkNum (RETAIL KERNEL 0x4001B1D0)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x40019EC8 -- 14000 minus the free count (preview 15000)
// UPGRADED: mods -- isysGetLinkNum is hookable
inline int32_t isysGetLinkNum() {
    AOM_MOD_HOOK(isysGetLinkNum);
    auto& mgr = getIsysManager();
    int32_t node = mgr.freeHead;
    int32_t count = 0;
    if (node != 0 && node < ISYS_MAX_NODES) {
        uint16_t next = mgr.nodes[node].nextLink;
        for (;;) {
            ++count;  // 40019eec addiu a0,a0,1
            if (next == 0 || next >= ISYS_MAX_NODES)
                break;                        // 40019ee8 beq v0,zero,40019f08
            node = next;                      // 40019ef0..f04 &nodes[idx]
            next = mgr.nodes[node].nextLink;  // 40019f14 lhu v0,14(v1)
        }
    }
    return static_cast<int32_t>(ISYS_MAX_NODES) - count;  // 40019f18/1c/20 subu v0,v0,a0
}

// Exact port of isysObjDeleteLock (PREVIEW KERNEL 0x40019C00)
// no frame
// UPGRADED: mods -- isysObjDeleteLock is hookable
inline void isysObjDeleteLock(int32_t objPtr) {
    AOM_MOD_HOOK(isysObjDeleteLock, objPtr);
    uint32_t& w = ps2mem::ps2ptr<IsysObj>(static_cast<uint32_t>(objPtr))->typeAndState;
    w = (w & (kIsysObjTypeMask | kIsysObjGroupIterMask | kIsysObjDeleteRequest)) |
        (((w >> kIsysObjDeleteLockShift) + 1u) << kIsysObjDeleteLockShift);
}

// Exact port of isysObjDeleteUnLock (PREVIEW KERNEL 0x40019C28)
// no frame
// isysObjDeleteLock above with `addiu v0,v0,-1` at 0x40019C3C.  Unguarded: the counter wraps
// inside its 15 bits rather than clamping at 0.
// UPGRADED: mods -- isysObjDeleteUnLock is hookable
inline void isysObjDeleteUnLock(int32_t objPtr) {
    AOM_MOD_HOOK(isysObjDeleteUnLock, objPtr);
    uint32_t& w = ps2mem::ps2ptr<IsysObj>(static_cast<uint32_t>(objPtr))->typeAndState;
    w = (w & (kIsysObjTypeMask | kIsysObjGroupIterMask | kIsysObjDeleteRequest)) |
        (((w >> kIsysObjDeleteLockShift) - 1u) << kIsysObjDeleteLockShift);
}

// Exact port of isysRequestDeleteObj (RETAIL KERNEL 0x4001ADD0)
// RETAIL-UPGRADE: replaces PREVIEW KERNEL 0x40019AC8 -- obj+4 gets the caller's ra (saved at entry), not the one
// UPGRADED: mods -- isysRequestDeleteObj is hookable
// WaitSema left
// The object is destroyed by the next isysDeleteObjManager; the recursive-mutex pair is omitted, as there.
// UNRECOVERABLE: obj+4 := the caller's ra (0x4001AE5C) -- the host call has no PS2 return address.  CHOICE:
// leave the word as it is; tie-breaker: host _isysCreateObj never wrote a creator ra there either.
// Host guard, rule 4 failure choice: a null object, or one already requested (obj+0x0A bit 0),
// is not queued.  The binary would self-link the second and loop its reaper for ever (the list
// has no end), which the shipped game therefore never does; only a host driver can reach it.
inline void isysRequestDeleteObj(int32_t objPtr) {
    AOM_MOD_HOOK(isysRequestDeleteObj, objPtr);
    if (objPtr == 0)
        return;
    IsysObj* o = ps2mem::ps2ptr<IsysObj>(static_cast<uint32_t>(objPtr));
    const uint32_t fn = o->immediateDeleteFunc;  // 40019ae4 lw v0,24(s0)
    if (fn != 0) {
        isysCallObjCodeAddr(fn, objPtr);  // 40019af0 jalr v0
        o->immediateDeleteFunc = 0;       // 40019af8
    }
    if (isysObjFlags(objPtr) & 1u) {
        static int reported = 0;
        if (reported < 8) {
            ++reported;
            std::fprintf(stderr,
                         "[isys] isysRequestDeleteObj(0x%08x) repeated before the reaper "
                         "-- not re-queued\n",
                         static_cast<unsigned>(objPtr));
        }
        return;
    }
    o->typeAndState |= kIsysObjDeleteRequest;  // 40019b5c/64 request bit
    auto& mgr = getIsysManager();
    o->nextDeleteRequest = static_cast<uint32_t>(mgr.requestDeleteHead);  // 40019b6c / 40019b70
    mgr.requestDeleteHead = objPtr;                                       // 40019b74
}

// Exact port of isysSetObjImmediateDeleteFunc (PREVIEW KERNEL 0x40019AC0)
// UPGRADED: mods -- isysSetObjImmediateDeleteFunc is hookable
inline void isysSetObjImmediateDeleteFunc(int32_t objPtr, void* callback) {
    AOM_MOD_HOOK(isysSetObjImmediateDeleteFunc, objPtr, callback);
    ps2mem::ps2ptr<IsysObj>(static_cast<uint32_t>(objPtr))->immediateDeleteFunc =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(callback));
}

}  // namespace kernel
