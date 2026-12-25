#pragma once
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <SDL.h>
#include "../../kernel/memory/ps2_memory.h"  // ps2mem::createPartition/mallocAlign (PS2-addressable def scratch)
#include "../character/character_class_struct.h"
#include "layout_class_struct.h"
#include "script_obj_def_struct.h"
#include "../animation/script_lwsorient_obj_def_struct.h"
#include "object_manager_resource_info_struct.h"

namespace manager {

// Forward declarations for symbols used in this TU.
// These are defined in sibling headers.
// Forward-declared here to avoid cyclic includes.

extern int32_t DldSysUndefSymbol;
extern int32_t objectManagerResourceInfo;
extern uint32_t CalcLightLayoutObj;

// ClipLayoutObjModel (0x40271D90 ghidra = 0x400C1D90 image) — 1 arg (calls GetLayoutClass)
void ClipLayoutObjModel(int32_t obj);

// CheckLayoutObjChainExist (0x4027xxxx)
int8_t CheckLayoutObjChainExist(int32_t obj);

void* CreateScriptLayoutObj(int32_t groupId, int32_t extraSize, int32_t defPtr);

void* CreateLayoutObj(void* partition, int extraDataSize, void* createParam);

// CreateAliasScriptLayoutObj defined in create_layout_obj_variants.h
int64_t CreateAliasScriptLayoutObj(int64_t partition, int32_t extra, int64_t params, int64_t alias);

// CreateScriptCharObj defined in model/reparent_child_objects.h
int64_t CreateScriptCharObj(int32_t groupId, int32_t extraSize, int32_t defPtr);

intptr_t CreateScriptLwsOri(uint64_t partition, int extraDataSize, uint64_t orientDef);

// GetSkeletonFocusNodeDirect defined in skeleton_focus_node_direct.h
int32_t GetSkeletonFocusNodeDirect(int32_t ptr);

// GetLayoutObjCollisionEnableFlag defined in root_dynamics/charrootdyn_collision_db.h
int32_t GetLayoutObjCollisionEnableFlag(int32_t obj);

void SetLayoutObjCollisionEnableFlag(int32_t obj, int flag);

void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* quat,
                                    void* vec);  // motion/motion_frame_limit_calibration.h

// isysAddGroupWithLinkParam defined in kernel/isys/isys_backend.h
void isysAddGroupWithLinkParam(int32_t objPtr, int32_t groupId, int linkParam, int32_t caller);

// Exact port of setLayoutClassInitParam (RETAIL MANAGER 0x40282BA0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027A8E0 -- retail block layout; flags test the e2/e4 entries
// UPGRADED: mods -- setLayoutClassInitParam is hookable
inline void setLayoutClassInitParam(uint64_t* outInit, uint32_t objName, const uint32_t* objDef,
                                    const uint32_t* initDef) {
    AOM_MOD_HOOK(setLayoutClassInitParam, outInit, objName, objDef, initDef);
    uint64_t stackBuffer[32];  // sp+0x80 block, then copied 0x7C bytes to sp+0 and on to outInit
    ::manager::LayoutObjInitRec* const buf32 = reinterpret_cast<::manager::LayoutObjInitRec*>(stackBuffer);
    std::memset(stackBuffer, 0, 256);

    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    uint32_t e[6] = {};
    uint32_t word0 = objName;
    if (objDef != nullptr) {
        word0 = reinterpret_cast<const ::manager::LayoutObjDef*>(objDef)->name;
        for (int k = 1; k <= 5; ++k) {
            const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(objDef)) +
                                 static_cast<uint32_t>(offsetof(::manager::LayoutObjDef, modelRef)) +
                                 static_cast<uint32_t>(k - 1) * 4u;
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != undef)
                e[k] = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
    }
    const uint32_t w08 = e[1] != 0 ? ps2ptr<::manager::LayoutObjSheetRec>(e[1])->resource : 0u;
    const uint32_t w10 = e[3] != 0 ? ps2ptr<::manager::LayoutObjSheetRec>(e[3])->resource : 0u;

    buf32->name = word0;
    buf32->nodeCount = 1;
    buf32->model = w08;
    buf32->clothModel = e[2];
    buf32->shadowModel = w10;
    buf32->collisionEntry = e[4];
    buf32->groupSheetRec = e[5];

    // The def is read unconditionally (no null test in the binary), through the low-RAM shadow.
    // t2 can be a host pointer (64-bit), so only a null one goes through the shadow.
    const ::manager::LayoutObjInitDef* const d =
        reinterpret_cast<const ::manager::LayoutObjInitDef*>(initDef != nullptr ? initDef : ps2ptr<const uint32_t>(0u));
    buf32->geometryPointer = d->geometryPointer;
    buf32->basePosPtr = d->basePosPtr;      // BASE  -> InitLayoutObj pos (lc+0x00)
    buf32->offsetPosPtr = d->offsetPosPtr;  // POS   -> InitLayoutObj offset (lc+0x10), += pos
    buf32->quatPtr = d->quatPtr;            // QUAT  -> InitLayoutObj quat (lc+0x50)
    buf32->scalePtr = d->scalePtr;          // SCALE -> InitLayoutObj column scale
    buf32->useGeoDynamics = d->useGeoDynamics;
    uint32_t flags = 0xffffffffu;
    if (e[4] == 0) {
        flags = d->matrixFlags;
        if (w08 != 0 || e[2] != 0)
            flags |= 6;
    }
    buf32->matrixFlags = flags;
    buf32->useCameraTarget = d->useCameraTarget;
    buf32->focusSkeleton = d->focusSkeleton;
    buf32->cameraEyeDistance = d->cameraEyeDistance;
    buf32->ownerObj = d->ownerObj;
    buf32->saveGeoFunc = d->saveGeoFunc;

    // draw vtable template (initLayoutCollisionWork copies these into the disp class).
    buf32->dispFunc = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::DispLayoutObjModel);
    buf32->clipFunc = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::ClipLayoutObjModel);
    buf32->calcLightFunc = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::CalcLightLayoutObj);

    std::memcpy(outInit, stackBuffer, 0x7C);
}

int32_t CreateLayoutObjVU0Secure(int32_t partition, int32_t extraSize, int32_t params);

// Exact port of initLayoutObjVU0Secure (RETAIL MANAGER 0x402831F8)
// UPGRADED: mods -- initLayoutObjVU0Secure is hookable
// UNRECOVERABLE: whether each of the four 32-bit words is a PS2 ADDRESS or a host pointer.  The
// PS2 stores all four in plain GPRs and the disassembly cannot distinguish them; on the host the
// two spellings are different types.  CHOICE: a2 (defRefs) stays an int32_t PS2 address and a3
// (layoutDef) becomes a host `const uint32_t*` -- tie-breaker: that is exactly the split
// the preview initLayoutObj already makes for the same two roles
// (`uint32_t t0_def` vs `const uint32_t* t1_charDef`), and it is what the host
// setLayoutClassInitParam's own parameters expect.  There is no in-tree call site to constrain
// it: this function is retail-only and its would-be caller is still a skeleton.
inline int32_t initLayoutObjVU0Secure(int32_t word0, int32_t partition, int32_t defRefs, const uint32_t* layoutDef) {
    AOM_MOD_HOOK(initLayoutObjVU0Secure, word0, partition, defRefs, layoutDef);
    static thread_local std::uintptr_t s_vu0SecureSetup = kernel::ps2mem::createPartition(0x100, 0x40);
    uint64_t* setupBuf = reinterpret_cast<uint64_t*>(s_vu0SecureSetup);
    const uint32_t setupPs2 = static_cast<uint32_t>(static_cast<uintptr_t>(s_vu0SecureSetup) & 0xffffffffu);
    std::memset(setupBuf, 0, 0x100);

    // 40283228: (out = sp, word0 = a0, dead = a1, refs = a2, def = a3-through-t0).
    setLayoutClassInitParam(setupBuf, static_cast<uint32_t>(word0),
                            reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(defRefs))),
                            layoutDef);

    // 40283238: CreateLayoutObjVU0Secure(partition, extraSize = 0, params = the setup block).
    const int32_t obj = CreateLayoutObjVU0Secure(partition, 0, static_cast<int32_t>(setupPs2));
    if (obj == 0)
        return 0;  // 40283244

    // 40283248-40283278: the chain-exist gate, on setupBuf+0x0c (the same word initLayoutObj
    // tests at link_bridges.h).
    const ::manager::LayoutObjInitRec* const setupRec = reinterpret_cast<const ::manager::LayoutObjInitRec*>(setupBuf);
    if (static_cast<int32_t>(setupRec->clothModel) != 0 && CheckLayoutObjChainExist(obj) != 0) {
        isysAddGroupWithLinkParam(obj,
                                  objectManagerResourceInfo +
                                      static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo, chainGroup)),
                                  0, 0);  // 40283274
    }

    if (defRefs == 0)
        return obj;  // 4028327c

    // 40283284-402832E4 (and the byte-identical repeat at 402832EC-40283354): the standard ISys
    // packed back-reference decode on the node at defRefs+0x14.
    const uint32_t node = static_cast<uint32_t>(defRefs) + 0x14u;
    const ::kernel::ps2mem::BackRef<void> w0 = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(node);
    const uint32_t n0 = w0.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(node - w0.back()) : 0u;
    const uint32_t first = (n0 != 0 && n0 != static_cast<uint32_t>(DldSysUndefSymbol))
                               ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n0)->dataAdrs +
                                     w0.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n0)->type->recordSize
                               : 0u;
    if (first == 0)
        return obj;  // 402832e4
    const ::kernel::ps2mem::BackRef<void> w1 = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(node);
    const uint32_t n1 = w1.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(node - w1.back()) : 0u;
    const uint32_t entry = (n1 != 0 && n1 != static_cast<uint32_t>(DldSysUndefSymbol))
                               ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n1)->dataAdrs +
                                     w1.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n1)->type->recordSize
                               : 0u;
    const int32_t groupBase =
        objectManagerResourceInfo +
        static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo, flagGroups));  // 40283304
    const int32_t* const flags =
        ::kernel::ps2mem::ps2ptr<const ::manager::LayoutObjSheetRec>(entry)->groupFlags;  // 40283358

    // 4028335C-40283388: s2 counts 15 down to -1, i.e. SIXTEEN slots.
    for (int32_t i = 0; i < 16; ++i) {
        if (flags[i] != 0) {                                              // 40283364
            isysAddGroupWithLinkParam(obj, groupBase + 4 + i * 4, 0, 0);  // 40283378
        }
    }

    return obj;  // 4028338c
}

// Exact port of initLayoutObj (RETAIL MANAGER 0x40283040)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027AD70 -- no EntryCollisionGroup call after CreateLayoutObj
// UPGRADED: mods -- initLayoutObj is hookable
// UNRECOVERABLE: whether each 32-bit argument is a PS2 ADDRESS or a host pointer.  The PS2 keeps
// all four in plain GPRs and the disassembly cannot distinguish them; on the host they are
// different types.  CHOICE: a2 (defRefs) stays an int32_t PS2 address and a3 (layoutDef) becomes a
// host `const uint32_t*`.  Tie-breaker: the sole caller, CreateClothChildLayoutObj (0x402BFA58),
// feeds this function and initLayoutObjVU0Secure from the SAME registers, so the two host
// signatures must agree, and the twin already made that split.
inline int32_t initLayoutObj(int32_t word0, int32_t partition, int32_t defRefs, const uint32_t* layoutDef) {
    AOM_MOD_HOOK(initLayoutObj, word0, partition, defRefs, layoutDef);
    // The 0xb0 setup block, PS2-addressable for the same reason the twin's is: CreateLayoutObj
    // hands it on as an int32_t to calculateSkeletonBufferSize and InitLayoutObj.  setLayoutClassInitParam copies
    // 0x80 bytes in and the host port over-copies its full 0x100 scratch, so the buffer is 0x100.
    static thread_local std::uintptr_t s_initLayoutSetup = kernel::ps2mem::createPartition(0x100, 0x40);
    uint64_t* setupBuf = reinterpret_cast<uint64_t*>(s_initLayoutSetup);
    std::memset(setupBuf, 0, 0x100);

    // 40283070: (out = sp, word0 = a0, dead = a1, refs = a2-through-a3, def = a3-through-t0).
    setLayoutClassInitParam(setupBuf, static_cast<uint32_t>(word0),
                            reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(defRefs))),
                            layoutDef);

    // 40283080: CreateLayoutObj(partition, extraSize = 0, params = the setup block).
    const int32_t obj = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(CreateLayoutObj(
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(partition))), 0, setupBuf))));
    if (obj == 0)
        return 0;  // 4028308c

    // 40283090-402830C0: the chain-exist gate, on the setup block's +0x0c.
    const ::manager::LayoutObjInitRec* const setupRec = reinterpret_cast<const ::manager::LayoutObjInitRec*>(setupBuf);
    if (static_cast<int32_t>(setupRec->clothModel) != 0 && CheckLayoutObjChainExist(obj) != 0) {
        isysAddGroupWithLinkParam(obj,
                                  objectManagerResourceInfo +
                                      static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo, chainGroup)),
                                  0, 0);  // 402830bc
    }

    if (defRefs == 0)
        return obj;  // 402830c4

    // 402830C8-4028312C (and the byte-identical repeat at 40283134-40283198): the standard ISys
    // packed back-reference decode on the node at defRefs+0x14.  Both read the same node and
    // produce the same value; the second exists only because a2 was clobbered by the first.
    const uint32_t node = static_cast<uint32_t>(defRefs) + 0x14u;
    const ::kernel::ps2mem::BackRef<void> w0 = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(node);
    const uint32_t n0 = w0.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(node - w0.back()) : 0u;
    const uint32_t first = (n0 != 0 && n0 != static_cast<uint32_t>(DldSysUndefSymbol))
                               ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n0)->dataAdrs +
                                     w0.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n0)->type->recordSize
                               : 0u;
    if (first == 0)
        return obj;  // 4028312c
    const ::kernel::ps2mem::BackRef<void> w1 = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(node);
    const uint32_t n1 = w1.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(node - w1.back()) : 0u;
    const uint32_t entry = (n1 != 0 && n1 != static_cast<uint32_t>(DldSysUndefSymbol))
                               ? ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n1)->dataAdrs +
                                     w1.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(n1)->type->recordSize
                               : 0u;
    const int32_t groupBase =
        objectManagerResourceInfo +
        static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo, flagGroups));  // 4028314c
    const int32_t* const flags =
        ::kernel::ps2mem::ps2ptr<const ::manager::LayoutObjSheetRec>(entry)->groupFlags;  // 402831a0

    // 402831A4-402831D0: s2 counts 15 down to -1, i.e. SIXTEEN slots.
    for (int32_t i = 0; i < 16; ++i) {
        if (flags[i] != 0) {                                              // 402831ac
            isysAddGroupWithLinkParam(obj, groupBase + 4 + i * 4, 0, 0);  // 402831c0
        }
    }

    return obj;  // 402831d4
}

// Exact port of buildLayoutObjInitRec (RETAIL MANAGER 0x402833B0)
// Name invented: not in the binary
// UPGRADED: mods -- buildLayoutObjInitRec is hookable
// The callers stage their pool in a3; this body overwrites a3 at 0x40283480 without reading it.
inline void buildLayoutObjInitRec(uint32_t* out, uint32_t child2, uint32_t child4, const uint32_t* info,
                                  const uint32_t* layoutDef, uint32_t param4, uint32_t param5, uint32_t param6,
                                  uint32_t param7) {
    AOM_MOD_HOOK(buildLayoutObjInitRec, out, child2, child4, info, layoutDef, param4, param5, param6, param7);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::LayoutObjInitRec b = {};
    b.name = info[0];
    b.nodeCount = info[1];
    b.model = child2;
    b.clothModel = info[2];
    b.shadowModel = child4;
    b.collisionEntry = info[3];

    uint32_t ext = 0;
    if (info[4] != 0) {
        const uint32_t ref = info[4];
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            ext = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  ((*ps2ptr<uint32_t>(ref) >> ::kernel::ps2mem::kBackRefIndexShift) &
                   ::kernel::ps2mem::kBackRefIndexMask) *
                      ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    b.groupSheetRec = ext;
    const ::manager::LayoutObjInitDef* const layoutDefRec =
        reinterpret_cast<const ::manager::LayoutObjInitDef*>(layoutDef);
    b.geometryPointer = layoutDefRec->geometryPointer;
    b.basePosPtr = layoutDefRec->basePosPtr;
    b.offsetPosPtr = layoutDefRec->offsetPosPtr;
    b.quatPtr = layoutDefRec->quatPtr;
    b.scalePtr = layoutDefRec->scalePtr;
    b.useGeoDynamics = layoutDefRec->useGeoDynamics;

    uint32_t flags;
    if (info[3] != 0)
        flags = 0xffffffffu;
    else if (child2 != 0 || info[2] != 0)
        flags = (info[9] == 0) ? (layoutDefRec->matrixFlags | 6u) : 0xffffffffu;
    else
        flags = layoutDefRec->matrixFlags;
    b.matrixFlags = flags;
    b.useCameraTarget = layoutDefRec->useCameraTarget;
    b.focusSkeleton = layoutDefRec->focusSkeleton;
    b.cameraEyeDistance = layoutDefRec->cameraEyeDistance;  // lwc1/swc1: float bits
    b.ownerObj = layoutDefRec->ownerObj;
    b.dispFunc = info[9] != 0
                     ? info[9]
                     : ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::DispLayoutObjModel);
    b.clipFunc = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::ClipLayoutObjModel);
    b.calcLightFunc = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::CalcLightLayoutObj);
    b.parentFunc = info[5];
    b.saveGeoFunc = layoutDefRec->saveGeoFunc;
    b.scriptThreadEntry = info[6];
    b.scriptArgument = param4;
    b.scriptStackSize = info[7];
    b.scriptPriority = param5;
    b.scriptParentObj = param6;
    b.scriptKeepAfterThreadEnd = param7;
    b.paramRef = info[8];
    std::memcpy(out, &b, sizeof(b));
}

// Exact port of initScriptLayoutObj (RETAIL MANAGER 0x40283698)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027AF48 -- seven arguments (pool first); buildLayoutObjInitRec builds the block; the gates read the [3] and [5] entries, not their +8 words
// UPGRADED: mods -- initScriptLayoutObj is hookable
inline std::int32_t initScriptLayoutObj(uint8_t* pool, uint32_t* scriptDef, uint32_t* layoutDef, uint32_t param4,
                                        uint32_t param5, uint32_t param6, uint32_t param7) {
    AOM_MOD_HOOK(initScriptLayoutObj, pool, scriptDef, layoutDef, param4, param5, param6, param7);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    const uint32_t def = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(scriptDef));
    const ::manager::ScriptLayoutObjDef* const defRec =
        reinterpret_cast<const ::manager::ScriptLayoutObjDef*>(scriptDef);
    using DefR = ::manager::ScriptLayoutObjDef;
    auto resolve = [undef](uint32_t ref) -> uint32_t {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base == 0 || base == undef)
            return 0;
        return ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    };

    const uint32_t e2 = resolve(def + static_cast<uint32_t>(offsetof(DefR, modelRef)));
    const uint32_t child2 = e2 != 0 ? ps2ptr<::manager::LayoutObjSheetRec>(e2)->resource : 0u;
    const uint32_t e4 = resolve(def + static_cast<uint32_t>(offsetof(DefR, shadowModelRef)));
    const uint32_t child4 = e4 != 0 ? ps2ptr<::manager::LayoutObjSheetRec>(e4)->resource : 0u;

    uint32_t info[10];
    info[0] = defRec->name;
    info[1] = 1;
    info[2] = resolve(def + static_cast<uint32_t>(offsetof(DefR, clothModelRef)));
    info[3] = resolve(def + static_cast<uint32_t>(offsetof(DefR, collisionEntryRef)));
    const uint32_t ref2C = def + static_cast<uint32_t>(offsetof(DefR, groupSheetRecRef));
    info[4] = resolve(ref2C) != 0 ? ref2C : 0u;
    info[5] = defRec->parentFunc;
    info[6] = defRec->scriptThreadEntry;
    info[7] = defRec->scriptStackSize;
    info[8] = def + static_cast<uint32_t>(offsetof(DefR, paramRef));
    info[9] = defRec->dispFunc;

    static thread_local std::uintptr_t s_slScratch = kernel::ps2mem::createPartition(0xb0, 0x40);
    uint32_t* const sd = reinterpret_cast<uint32_t*>(s_slScratch);
    std::memset(sd, 0, 0xb0);
    buildLayoutObjInitRec(sd, child2, child4, info, layoutDef, param4, param5, param6, param7);

    const std::int32_t obj = reinterpret_cast<intptr_t>(
        CreateScriptLayoutObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(pool)), 0,
                              static_cast<int32_t>(static_cast<uint32_t>(s_slScratch & 0xffffffffu))));
    if (obj == 0)
        return 0;

    if (info[2] != 0 && CheckLayoutObjChainExist(static_cast<int32_t>(obj)) != 0)
        isysAddGroupWithLinkParam(static_cast<int32_t>(obj),
                                  objectManagerResourceInfo +
                                      static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo, chainGroup)),
                                  0, 0);

    if (resolve(ref2C) == 0)
        return obj;
    const int32_t groupBase =
        objectManagerResourceInfo + static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo, flagGroups));
    const uint32_t ext = resolve(ref2C);
    for (int i = 0; i < 16; i++) {
        if (ps2ptr<::manager::LayoutObjSheetRec>(ext)->groupFlags[i] != 0)
            isysAddGroupWithLinkParam(static_cast<int32_t>(obj), groupBase + 4 + i * 4, 0, 0);
    }
    return obj;
}

// Exact port of initAliasLayoutObj (RETAIL MANAGER 0x40283B18)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027B690 -- seven arguments (pool first); buildLayoutObjInitRec builds the block
// UPGRADED: mods -- initAliasLayoutObj is hookable
inline void* initAliasLayoutObj(uint32_t pool, uint32_t* aliasDef, uint32_t* layoutDef, uint32_t param4,
                                uint32_t aliasTarget, uint32_t param5, uint32_t param7) {
    AOM_MOD_HOOK(initAliasLayoutObj, pool, aliasDef, layoutDef, param4, aliasTarget, param5, param7);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    const uint32_t def = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(aliasDef));
    const ::manager::AliasLayoutObjDef* const defRec = reinterpret_cast<const ::manager::AliasLayoutObjDef*>(aliasDef);
    using DefR = ::manager::AliasLayoutObjDef;
    auto resolve = [undef](uint32_t ref) -> uint32_t {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base == 0 || base == undef)
            return 0;
        return ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    };

    const uint32_t e1 = resolve(def + static_cast<uint32_t>(offsetof(DefR, modelRef)));
    const uint32_t child1 = e1 != 0 ? ps2ptr<::manager::LayoutObjSheetRec>(e1)->resource : 0u;  // s7
    const uint32_t e3 = resolve(def + static_cast<uint32_t>(offsetof(DefR, shadowModelRef)));
    const uint32_t child3 = e3 != 0 ? ps2ptr<::manager::LayoutObjSheetRec>(e3)->resource : 0u;         // s3
    ::manager::LayoutClass* const targetLc = ::manager::GetLayoutClass(ps2ptr<uint8_t>(aliasTarget));  // 40283c40

    uint32_t info[10];  // sp+64, copied to sp+16 for the call
    info[0] = defRec->name;
    info[1] = static_cast<uint32_t>(static_cast<int32_t>(targetLc->nbNodes));  // lh 436
    info[2] = resolve(def + static_cast<uint32_t>(offsetof(DefR, clothModelRef)));
    info[3] = resolve(def + static_cast<uint32_t>(offsetof(DefR, collisionEntryRef)));
    info[4] = 0;
    info[5] = 0;
    info[6] = param4;
    info[7] = 0x1000u;
    info[8] = 0;
    info[9] = 0;

    static thread_local std::uintptr_t s_aliasDefScratch = kernel::ps2mem::createPartition(0xb0, 0x40);
    uint32_t* const sd = reinterpret_cast<uint32_t*>(s_aliasDefScratch);
    std::memset(sd, 0, 0xb0);
    buildLayoutObjInitRec(sd, child1, child3, info, layoutDef, 0u, param5, 0u, param7);  // 40283dc0

    void* const obj = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(CreateAliasScriptLayoutObj(
        static_cast<int64_t>(pool), 0, static_cast<int64_t>(static_cast<uint32_t>(s_aliasDefScratch & 0xffffffffu)),
        static_cast<int64_t>(aliasTarget)))));  // 40283dd4
    if (obj != nullptr && info[2] != 0 &&
        CheckLayoutObjChainExist(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj))) != 0)  // 40283de4..f8
        isysAddGroupWithLinkParam(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
                                  objectManagerResourceInfo +
                                      static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo, chainGroup)),
                                  0, 0);  // 40283e10
    return obj;
}

// Exact port of initScriptCharObj (RETAIL MANAGER 0x40283E50)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027BC90 -- eight arguments, three create gates, each child alias gets a node matrix
// UPGRADED: mods -- initScriptCharObj is hookable
inline void* initScriptCharObj(uint32_t param3, uint32_t* scriptDef, uint32_t* charDef, int param6, void* param7,
                               uint32_t param8, uint32_t param9, uint32_t param10) {
    AOM_MOD_HOOK(initScriptCharObj, param3, scriptDef, charDef, param6, param7, param8, param9, param10);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    const uint32_t sd = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(scriptDef));
    ::manager::ScriptCharObjDef* const sdRec = reinterpret_cast<::manager::ScriptCharObjDef*>(scriptDef);
    using SdR = ::manager::ScriptCharObjDef;

    // 0x4027bd44 lw t6,8(v0) reads through a zero entry: page 0.
    uint32_t charcls = 0;
    if (sd + offsetof(SdR, charClassRef) != 0) {
        const ::kernel::ps2mem::BackRef<void> tag1 =
            *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, charClassRef));
        const uint32_t cls1 = tag1.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, charClassRef) - tag1.back()) : 0u;
        const uint32_t ent1 = (cls1 == 0 || cls1 == undef)
                                  ? 0u
                                  : ps2ptr<::kernel::SheetHeader>(cls1)->dataAdrs +
                                        tag1.index() * ps2ptr<::kernel::SheetHeader>(cls1)->type->recordSize;
        charcls = ps2ptr<::manager::LayoutObjSheetRec>(ent1)->resource;
    }
    const ::kernel::ps2mem::BackRef<void> tag2 = *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, modelRef));
    const uint32_t cls2 = tag2.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, modelRef) - tag2.back()) : 0u;
    const uint32_t ent2 = (cls2 == 0 || cls2 == undef)
                              ? 0u
                              : ps2ptr<::kernel::SheetHeader>(cls2)->dataAdrs +
                                    tag2.index() * ps2ptr<::kernel::SheetHeader>(cls2)->type->recordSize;
    const uint32_t mesh = ent2 != 0 ? ps2ptr<::manager::LayoutObjSheetRec>(ent2)->resource : 0u;
    const ::kernel::ps2mem::BackRef<void> tag3 =
        *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, clothModelRef));
    const uint32_t cls3 = tag3.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, clothModelRef) - tag3.back()) : 0u;
    const uint32_t ent3 = (cls3 == 0 || cls3 == undef)
                              ? 0u
                              : ps2ptr<::kernel::SheetHeader>(cls3)->dataAdrs +
                                    tag3.index() * ps2ptr<::kernel::SheetHeader>(cls3)->type->recordSize;
    const ::kernel::ps2mem::BackRef<void> tag4 =
        *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, shadowModelRef));
    const uint32_t cls4 = tag4.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, shadowModelRef) - tag4.back()) : 0u;
    const uint32_t ent4 = (cls4 == 0 || cls4 == undef)
                              ? 0u
                              : ps2ptr<::kernel::SheetHeader>(cls4)->dataAdrs +
                                    tag4.index() * ps2ptr<::kernel::SheetHeader>(cls4)->type->recordSize;
    const uint32_t sd7Value = ent4 != 0 ? ps2ptr<::manager::LayoutObjSheetRec>(ent4)->resource : 0u;
    const ::kernel::ps2mem::BackRef<void> tag5 =
        *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, collisionRef));
    const uint32_t cls5 = tag5.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, collisionRef) - tag5.back()) : 0u;
    const uint32_t ent5 = (cls5 == 0 || cls5 == undef)
                              ? 0u
                              : ps2ptr<::kernel::SheetHeader>(cls5)->dataAdrs +
                                    tag5.index() * ps2ptr<::kernel::SheetHeader>(cls5)->type->recordSize;

    if (AOM_DBG_ON(DiagSchar)) {
        AOM_DBG_LOG("[diag-schar2] scriptDef=0x%08x | refs[3]=0x%08x [5]=0x%08x [6]=0x%08x [7]=0x%08x [8]=0x%08x "
                    "| resolved sd3=0x%08x sd5=0x%08x sd6=0x%08x sd7=0x%08x sd8=0x%08x",
                    sd, sdRec->charClassRef, sdRec->modelRef, sdRec->clothModelRef, sdRec->shadowModelRef,
                    sdRec->collisionRef, charcls, mesh, ent3, sd7Value, ent5);
    }

    if (charcls == 0) {
        const ::kernel::ps2mem::BackRef<void> tag6 =
            *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, charClassRef));
        const uint32_t cls6 = tag6.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, charClassRef) - tag6.back()) : 0u;
        const uint32_t ent6 = (cls6 == 0 || cls6 == undef)
                                  ? 0u
                                  : ps2ptr<::kernel::SheetHeader>(cls6)->dataAdrs +
                                        tag6.index() * ps2ptr<::kernel::SheetHeader>(cls6)->type->recordSize;
        if (ent6 != 0)
            return nullptr;
    }
    if (mesh == 0) {
        const ::kernel::ps2mem::BackRef<void> tag7 =
            *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, modelRef));
        const uint32_t cls7 = tag7.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, modelRef) - tag7.back()) : 0u;
        const uint32_t ent7 = (cls7 == 0 || cls7 == undef)
                                  ? 0u
                                  : ps2ptr<::kernel::SheetHeader>(cls7)->dataAdrs +
                                        tag7.index() * ps2ptr<::kernel::SheetHeader>(cls7)->type->recordSize;
        if (ent7 != 0)
            return nullptr;
    }
    if (sd7Value == 0) {
        const ::kernel::ps2mem::BackRef<void> tag8 =
            *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, shadowModelRef));
        const uint32_t cls8 =
            tag8.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, shadowModelRef) - tag8.back()) : 0u;
        const uint32_t ent8 = (cls8 == 0 || cls8 == undef)
                                  ? 0u
                                  : ps2ptr<::kernel::SheetHeader>(cls8)->dataAdrs +
                                        tag8.index() * ps2ptr<::kernel::SheetHeader>(cls8)->type->recordSize;
        if (ent8 != 0)
            return nullptr;
    }

    static thread_local std::uintptr_t s_defScratch = kernel::ps2mem::createPartition(0x330 + 0x40, 0x40);
    uint8_t* frameSp = reinterpret_cast<uint8_t*>(s_defScratch);
    uint8_t* stackDef = frameSp + 0x160;
    const ::manager::LayoutObjInitDef* const charDefRec = reinterpret_cast<const ::manager::LayoutObjInitDef*>(charDef);
    ::manager::ScriptCharObjCreateParam* const scriptCharDef =
        reinterpret_cast<::manager::ScriptCharObjCreateParam*>(stackDef);
    ::manager::CharacterObjDef& chara = scriptCharDef->chara;
    ::manager::LayoutObjCreateParam& layout = chara.layout;

    // 0x4027c5cc: a non-zero entry at sdRec->defaultMotionRef is used, else sdRec->initialMotionRef's.
    const ::kernel::ps2mem::BackRef<void> tag11 =
        *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, initialMotionRef));
    const uint32_t cls11 =
        tag11.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, initialMotionRef) - tag11.back()) : 0u;
    const uint32_t sd37Entry = (cls11 == 0 || cls11 == undef)
                                   ? 0u
                                   : ps2ptr<::kernel::SheetHeader>(cls11)->dataAdrs +
                                         tag11.index() * ps2ptr<::kernel::SheetHeader>(cls11)->type->recordSize;
    const ::kernel::ps2mem::BackRef<void> tag12 =
        *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, defaultMotionRef));
    const uint32_t cls12 =
        tag12.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, defaultMotionRef) - tag12.back()) : 0u;
    const uint32_t sd3aEntry = (cls12 == 0 || cls12 == undef)
                                   ? 0u
                                   : ps2ptr<::kernel::SheetHeader>(cls12)->dataAdrs +
                                         tag12.index() * ps2ptr<::kernel::SheetHeader>(cls12)->type->recordSize;

    // The retail base block keeps the resource entries of scriptDef+0x18 (+0x0C) and scriptDef+0x20
    // (+0x14) themselves; the readers take their +8 words.
    layout.name = sdRec->name;
    layout.nodeCount = 0;
    layout.model = mesh;
    const ::kernel::ps2mem::BackRef<void> tag13 =
        *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, clothModelRef));
    const uint32_t cls13 = tag13.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, clothModelRef) - tag13.back()) : 0u;
    const uint32_t ent13 = (cls13 == 0 || cls13 == undef)
                               ? 0u
                               : ps2ptr<::kernel::SheetHeader>(cls13)->dataAdrs +
                                     tag13.index() * ps2ptr<::kernel::SheetHeader>(cls13)->type->recordSize;
    layout.clothModel.addr = ent13;
    layout.shadowModel = sd7Value;
    layout.collisionEntry = ent5;
    layout.unused_18 = 0;
    layout.unused_1C = 0;
    const ::kernel::ps2mem::BackRef<void> tag14 =
        *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, groupSheetRecRef));
    const uint32_t cls14 =
        tag14.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, groupSheetRecRef) - tag14.back()) : 0u;
    const uint32_t ent14 = (cls14 == 0 || cls14 == undef)
                               ? 0u
                               : ps2ptr<::kernel::SheetHeader>(cls14)->dataAdrs +
                                     tag14.index() * ps2ptr<::kernel::SheetHeader>(cls14)->type->recordSize;
    layout.groupSheetRec = ent14;
    layout.geometryPointer = charDefRec->geometryPointer;
    layout.basePosPtr = charDefRec->basePosPtr;
    layout.offsetPosPtr = charDefRec->offsetPosPtr;
    layout.quatPtr = charDefRec->quatPtr;
    layout.scalePtr = charDefRec->scalePtr;
    layout.useGeoDynamics = charDefRec->useGeoDynamics;
    layout.matrixFlags = 0xffffffff;
    layout.useCameraTarget = charDefRec->useCameraTarget;
    const ::kernel::ps2mem::BackRef<void> tag15 =
        *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, cameraPlaceSegmentRef));
    const uint32_t cls15 =
        tag15.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, cameraPlaceSegmentRef) - tag15.back()) : 0u;
    const uint32_t ent15 = (cls15 == 0 || cls15 == undef)
                               ? 0u
                               : ps2ptr<::kernel::SheetHeader>(cls15)->dataAdrs +
                                     tag15.index() * ps2ptr<::kernel::SheetHeader>(cls15)->type->recordSize;
    layout.cameraPlaceSegment = ent15;
    const ::kernel::ps2mem::BackRef<void> tag16 =
        *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, obstacleAvoidParamRef));
    const uint32_t cls16 =
        tag16.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, obstacleAvoidParamRef) - tag16.back()) : 0u;
    const uint32_t ent16 = (cls16 == 0 || cls16 == undef)
                               ? 0u
                               : ps2ptr<::kernel::SheetHeader>(cls16)->dataAdrs +
                                     tag16.index() * ps2ptr<::kernel::SheetHeader>(cls16)->type->recordSize;
    layout.obstacleAvoidParam = ent16;
    layout.focusSkeleton = charDefRec->focusSkeleton;
    reinterpret_cast<uint32_t&>(layout.cameraEyeDistance) = charDefRec->cameraEyeDistance;
    layout.ownerObj = charDefRec->ownerObj;
    layout.initFunc = 0;
    layout.unused_5C = 0;
    layout.dispFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::DispLayoutObjModel);  // DispLayoutObjModel
    layout.preDispFunc = 0;
    layout.clipFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::ClipLayoutObjModel);  // ClipLayoutObjModel
    layout.calcLightFunc = ::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::CalcLightLayoutObj);  // CalcLightLayoutObj
    layout.parentFunc = sdRec->parentFunc;
    layout.saveGeoFunc = charDefRec->saveGeoFunc;
    layout.useSortObj = 0;
    chara.initialMotion = sd37Entry;
    *reinterpret_cast<int32_t*>(&chara.characterType) = (int)(short)sdRec->characterType;
    chara.charClassRec = charcls;
    const ::kernel::ps2mem::BackRef<void> tag17 =
        *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, defaultControlModeRef));
    const uint32_t cls17 =
        tag17.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, defaultControlModeRef) - tag17.back()) : 0u;
    const uint32_t ent17 = (cls17 == 0 || cls17 == undef)
                               ? 0u
                               : ps2ptr<::kernel::SheetHeader>(cls17)->dataAdrs +
                                     tag17.index() * ps2ptr<::kernel::SheetHeader>(cls17)->type->recordSize;
    chara.defaultControlMode = ent17;
    chara.baseNode = sdRec->baseNode;
    chara.characterTypeGroups = static_cast<uint32_t>(
        objectManagerResourceInfo + static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo,
                                                                  characterTypeGroups)));  // the collision groups
    chara.collisionFinderCapacity = sdRec->collisionFinderCapacity;
    chara.additionMotionCount = sdRec->additionMotionCount;
    chara.motionSpeedScale = sdRec->motionSpeedScale;
    chara.collisionRadius = sdRec->collisionRadius;
    chara.collisionSphereRadius = sdRec->collisionSphereRadius;
    chara.vColProbeHeight = sdRec->vColProbeHeight;
    chara.groundProbeDepth = sdRec->groundProbeDepth;
    chara.rootHeight = sdRec->rootHeight;
    chara.landingProbeOffsetY = sdRec->landingProbeOffsetY;
    chara.turnSpeedScale = sdRec->turnSpeedScale;
    chara.unused_BC = sdRec->unused_AC;
    chara.airDragTime = sdRec->airDragTime;
    chara.windMoveScale = sdRec->windMoveScale;
    chara.windScale = sdRec->windScale;
    chara.slopeLimitDegree = sdRec->slopeLimitDegree;  // slope limit, degrees
    chara.turnSpeedInterpTime = sdRec->turnSpeedInterpTime;
    chara.averageAdditionMotions = sdRec->averageAdditionMotions;
    chara.defaultParentFitParamsRef = sd + offsetof(SdR, defaultParentFitParamsRef);
    chara.fitSlopeLimit = sdRec->fitSlopeLimit;
    chara.climbWallSearchDistance = sdRec->climbWallSearchDistance;
    chara.charaDefRef = sd + offsetof(SdR, charaDefRef);
    chara.scriptKeyEnableFlag = sdRec->scriptKeyEnableFlag;
    chara.initialMotionStartTime = charDefRec->initialMotionStartTime;
    chara.unused_F0 = 0;
    chara.crossfadeMotionListRef = sd + offsetof(SdR, crossfadeMotionListRef);
    chara.subAnimationListRef = sd + offsetof(SdR, subAnimationListRef);
    chara.motionShiftListRef = sd + offsetof(SdR, motionShiftListRef);
    chara.initialMotionRef = sd + offsetof(SdR, initialMotionRef);
    chara.syncMotionListRef = sd + offsetof(SdR, syncMotionListRef);
    chara.chainGroup = static_cast<uint32_t>(
        objectManagerResourceInfo + static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo, chainGroup)));
    chara.animSequenceThreadEntry = param9;
    chara.defaultMotion = sd3aEntry != 0 ? sd3aEntry : sd37Entry;
    chara.unused_114 = sd + offsetof(SdR, unused_B0);
    chara.classDef = sd;  // 0x4027c690 sw s3,640(sp)
    scriptCharDef->script.threadEntry = sdRec->scriptThreadEntry;
    scriptCharDef->script.argument = 0;
    scriptCharDef->script.stackSize = sdRec->scriptStackSize;
    scriptCharDef->script.priority = static_cast<uint32_t>(param6);  // 0x4027c680 lw v1,712(sp)
    scriptCharDef->script.parentObj = 0;
    *reinterpret_cast<uint32_t*>(&scriptCharDef->script.keepAfterThreadEnd) = param10;
    scriptCharDef->script.editWorkDef = sdRec->scriptEditWorkDef;
    scriptCharDef->script.moveCtrlParamRef = sd + offsetof(SdR, moveCtrlParamRef);
    scriptCharDef->script.scriptDataRef = sd + offsetof(SdR, scriptDataRef);
    const ::kernel::ps2mem::BackRef<void> tag18 =
        *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, lookAtSkeletonRef));
    const uint32_t cls18 =
        tag18.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, lookAtSkeletonRef) - tag18.back()) : 0u;
    const uint32_t ent18 = (cls18 == 0 || cls18 == undef)
                               ? 0u
                               : ps2ptr<::kernel::SheetHeader>(cls18)->dataAdrs +
                                     tag18.index() * ps2ptr<::kernel::SheetHeader>(cls18)->type->recordSize;
    scriptCharDef->cameraTargetLookAtNodeId =
        static_cast<uint32_t>(GetSkeletonFocusNodeDirect(static_cast<int32_t>(ent18)));
    const ::kernel::ps2mem::BackRef<void> tag19 =
        *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, subjectiveCameraParamRef));
    const uint32_t cls19 =
        tag19.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, subjectiveCameraParamRef) - tag19.back()) : 0u;
    const uint32_t ent19 = (cls19 == 0 || cls19 == undef)
                               ? 0u
                               : ps2ptr<::kernel::SheetHeader>(cls19)->dataAdrs +
                                     tag19.index() * ps2ptr<::kernel::SheetHeader>(cls19)->type->recordSize;
    scriptCharDef->subjectiveCameraLwsAnimationParam = ent19;
    scriptCharDef->objectCallback = sdRec->objectCallback;

    std::memcpy(frameSp, stackDef, 0x14C);

    if (AOM_DBG_ON(DiagSchar)) {
        AOM_DBG_LOG("[diag-schar] scriptDef=0x%08x sd[3]=0x%08x sd[5]=0x%08x "
                    "| charDef+8(mesh,sd5res)=0x%08x +0x8c(charcls,sd3res)=0x%08x +0x120(=scriptDef)=0x%08x",
                    sd, sdRec->charClassRef, sdRec->modelRef, mesh, charcls, sd);
    }
    void* newObj = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(CreateScriptCharObj(
        static_cast<int32_t>(param3), 0, static_cast<int32_t>(reinterpret_cast<uintptr_t>(frameSp))))));
    if (newObj == nullptr)
        return nullptr;
    const int32_t obj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(newObj));

    if (ent3 != 0 && CheckLayoutObjChainExist(obj) != 0)  // 40284848: the sd+24 entry itself
        isysAddGroupWithLinkParam(obj,
                                  objectManagerResourceInfo +
                                      static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo, chainGroup)),
                                  0, 0);

    const ::kernel::ps2mem::BackRef<void> tag20 =
        *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, groupSheetRecRef));
    const uint32_t cls20 =
        tag20.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, groupSheetRecRef) - tag20.back()) : 0u;
    const uint32_t ent20 = (cls20 == 0 || cls20 == undef)
                               ? 0u
                               : ps2ptr<::kernel::SheetHeader>(cls20)->dataAdrs +
                                     tag20.index() * ps2ptr<::kernel::SheetHeader>(cls20)->type->recordSize;
    if (ent20 != 0) {
        const ::kernel::ps2mem::BackRef<void> tag21 =
            *ps2ptr<::kernel::ps2mem::BackRef<void>>(sd + offsetof(SdR, groupSheetRecRef));
        const uint32_t cls21 =
            tag21.back() != 0 ? *ps2ptr<uint32_t>(sd + offsetof(SdR, groupSheetRecRef) - tag21.back()) : 0u;
        const uint32_t ent21 = (cls21 == 0 || cls21 == undef)
                                   ? 0u
                                   : ps2ptr<::kernel::SheetHeader>(cls21)->dataAdrs +
                                         tag21.index() * ps2ptr<::kernel::SheetHeader>(cls21)->type->recordSize;
        const int32_t* flag = ps2ptr<const ::manager::LayoutObjSheetRec>(ent21)->groupFlags;
        int32_t group = objectManagerResourceInfo +
                        static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo, flagGroups));
        for (int i = 0xf; i >= 0; i--) {
            if (*flag != 0)
                isysAddGroupWithLinkParam(obj, group, 0, 0);
            ++flag;
            group += 4;
        }
    }

    uint32_t* pChild = &sdRec->collisionObjRefs;
    ::manager::CharacterClass* const charClass =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    uint32_t* collisionObjCursor = reinterpret_cast<uint32_t*>(charClass->collisionObjs);
    for (int childIdx = 3; childIdx >= 0; childIdx--) {
        const ::kernel::ps2mem::BackRef<void> tag22 =
            *ps2ptr<::kernel::ps2mem::BackRef<void>>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pChild)));
        const uint32_t cls22 =
            tag22.back() != 0
                ? *ps2ptr<uint32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pChild)) - tag22.back())
                : 0u;
        const uint32_t ent22 = (cls22 == 0 || cls22 == undef)
                                   ? 0u
                                   : ps2ptr<::kernel::SheetHeader>(cls22)->dataAdrs +
                                         tag22.index() * ps2ptr<::kernel::SheetHeader>(cls22)->type->recordSize;
        if (ent22 != 0) {
            std::memset(stackDef, 0, 0xa4);
            ::manager::LayoutObjInitRec* const aliasRec = reinterpret_cast<::manager::LayoutObjInitRec*>(stackDef);
            aliasRec->scriptThreadEntry = param8;
            aliasRec->scriptPriority = param6;
            aliasRec->scriptParentObj = static_cast<uint32_t>(obj);
            aliasRec->scriptKeepAfterThreadEnd = param10;
            aliasRec->scriptStackSize = 0x1000;
            std::memcpy(stackDef, frameSp, 0x7c);
            uint8_t* const nodeState = stackDef + 0xb0;  // sp+512
            SetGeometryPointerNodePosState(
                reinterpret_cast<::manager::GeometryPointer*>(nodeState), obj, 0,
                ::kernel::ps2mem::ps2ptr<void>(
                    static_cast<std::uint32_t>(cell::kernel::IdentityQuaternion)),  // IdentityQuaternion
                ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::kernel::ZeroPoint)));  // ZeroPoint
            aliasRec->geometryPointer = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nodeState));
            aliasRec->dispFunc = ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::DispLayoutObjModel);  // DispLayoutObjModel
            aliasRec->clipFunc = ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::ClipLayoutObjModel);  // ClipLayoutObjModel
            aliasRec->collisionEntry = ent22;                               // the child's collision resource entry
            aliasRec->name =
                cell::manager::objNameCollisionAlias;  // reloc truetarget; the image's carry reads 0x403086F8
            aliasRec->model = 0;
            aliasRec->clothModel = 0;
            aliasRec->shadowModel = 0;
            aliasRec->ownerObj = 0;
            aliasRec->saveGeoFunc = 0;

            void* lVar6b =
                reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(CreateAliasScriptLayoutObj(
                    static_cast<int64_t>(param3), 0, static_cast<int64_t>(reinterpret_cast<uintptr_t>(stackDef)),
                    static_cast<int64_t>(obj)))));
            if (lVar6b != nullptr) {
                const int32_t alias = static_cast<int32_t>(reinterpret_cast<uintptr_t>(lVar6b));
                SetLayoutObjCollisionEnableFlag(alias, static_cast<uint8_t>(GetLayoutObjCollisionEnableFlag(obj)));
                if (param7 != nullptr)
                    isysAddGroupWithLinkParam(alias, static_cast<int32_t>(reinterpret_cast<uintptr_t>(param7)), 0, 0);
                *collisionObjCursor = static_cast<uint32_t>(alias);
            }
        }
        collisionObjCursor++;
        pChild++;
    }
    return newObj;
}

// Exact port of initScriptLwsorientObj (RETAIL MANAGER 0x40284B98)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027CB28 -- nine arguments (a0..t3 + one stack word), setup block and init info offsets
// UPGRADED: mods -- initScriptLwsorientObj is hookable
inline int32_t initScriptLwsorientObj(uint32_t arg3,   // s1 = a0 -> block +0x120
                                      uint32_t arg4,   // s6 = a1, the pool
                                      uint32_t arg5,   // s0 = a2
                                      uint32_t arg6,   // t8 = a3
                                      uint32_t arg7,   // s3 = t0
                                      uint32_t arg8,   // s2 = t1
                                      uint32_t arg9,   // s4 = t2
                                      uint32_t arg10,  // s5 = t3
                                      uint32_t arg11)  // caller 0(sp), read at 0x402852FC `lw v0,768(sp)`
{
    AOM_MOD_HOOK(initScriptLwsorientObj, arg3, arg4, arg5, arg6, arg7, arg8, arg9, arg10, arg11);
    static thread_local std::uintptr_t s_lwsOriDescScratch = kernel::ps2mem::createPartition(0x300, 0x40);
    uint8_t* desc = reinterpret_cast<uint8_t*>(s_lwsOriDescScratch);
    std::memset(desc, 0, 0x300);
    const uint32_t descPs2 = static_cast<uint32_t>(s_lwsOriDescScratch & 0xffffffffu);

    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);

    // No null test on t6 anywhere in the body: a failed arg5+4 decode reads page 0.
    uint32_t charDefWord = 0;
    {
        const uint32_t ref = arg5 + 4u;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            charDefWord = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                          tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const int32_t charDefAddr = static_cast<int32_t>(charDefWord);  // 0x400CCB64-0x400CCBC4
    const ::manager::ScriptCharObjDef* const charDef =
        ps2ptr<const ::manager::ScriptCharObjDef>(static_cast<uint32_t>(charDefAddr));
    using T6R = ::manager::ScriptCharObjDef;
    uint32_t e14 = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(charDefAddr) + offsetof(T6R, modelRef);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            e14 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    uint32_t e18 = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(charDefAddr) + offsetof(T6R, clothModelRef);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            e18 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    uint32_t e20 = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(charDefAddr) + offsetof(T6R, collisionRef);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            e20 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    // 0x400CCC24/C94/D04: lw tX,8(element) behind the binary's own beq v0,zero.
    const int32_t t2_child = e14 != 0 ? static_cast<int32_t>(ps2ptr<::manager::LayoutObjSheetRec>(e14)->resource) : 0;
    const int32_t t3_child = e18 != 0 ? static_cast<int32_t>(ps2ptr<::manager::LayoutObjSheetRec>(e18)->resource) : 0;
    const int32_t t1_child = e20 != 0 ? static_cast<int32_t>(ps2ptr<::manager::LayoutObjSheetRec>(e20)->resource) : 0;

    // Three gates (0x400CCD10 / 0x400CCD7C / 0x400CCDE4): a reference that resolves to an element
    // whose object is not created yet returns 0; an empty reference passes. Each re-decodes.
    if (t2_child == 0) {
        uint32_t check = 0;
        {
            const uint32_t ref = static_cast<uint32_t>(charDefAddr) + offsetof(T6R, modelRef);
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != undef)
                check = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (check != 0)
            return 0;
    }
    if (t1_child == 0) {
        uint32_t check = 0;
        {
            const uint32_t ref = static_cast<uint32_t>(charDefAddr) + offsetof(T6R, collisionRef);
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != undef)
                check = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (check != 0)
            return 0;
    }
    if (t3_child == 0) {
        uint32_t check = 0;
        {
            const uint32_t ref = static_cast<uint32_t>(charDefAddr) + offsetof(T6R, clothModelRef);
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != undef)
                check = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                        tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (check != 0)
            return 0;
    }

    uint32_t groupRecWord = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(charDefAddr) + offsetof(T6R, groupSheetRecRef);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            groupRecWord = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const int32_t groupRec = static_cast<int32_t>(groupRecWord);  // 0x400CCED8
    uint32_t dcu = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(charDefAddr) + offsetof(T6R, initialMotionRef);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            dcu = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const int32_t lwsOri_dc = static_cast<int32_t>(dcu);  // 0x400CCF88-0x400CCFDC
    uint32_t e4u = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(charDefAddr) + offsetof(T6R, defaultControlModeRef);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            e4u = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const int32_t lwsOri_e4 = static_cast<int32_t>(e4u);  // 0x400CCFE4-0x400CD048

    ::manager::LwsOrientDef* const def = reinterpret_cast<::manager::LwsOrientDef*>(desc + 368);
    ::manager::CharacterObjDef& chara = def->chara;
    ::manager::LayoutObjCreateParam& layout = chara.layout;

    layout.name = static_cast<std::int32_t>(charDef->name);
    layout.nodeCount = 1;
    layout.model = 0;
    layout.clothModel.addr = 0;
    layout.shadowModel = 0;
    layout.collisionEntry = 0;
    layout.unused_18 = 0;
    layout.unused_1C = 0;

    const ::manager::LayoutObjInitDef* const argDef =
        ::kernel::ps2mem::ps2ptr<const ::manager::LayoutObjInitDef>(static_cast<std::uint32_t>(arg6));
    const uint32_t t8_34 = argDef->matrixFlags;
    layout.matrixFlags = static_cast<std::int32_t>(t8_34 | 7u);
    layout.useGeoDynamics = static_cast<std::int32_t>(argDef->useGeoDynamics);
    layout.cameraEyeDistance = *reinterpret_cast<const float*>(&argDef->cameraEyeDistance);
    layout.groupSheetRec = groupRec;
    layout.geometryPointer = static_cast<std::int32_t>(argDef->geometryPointer);
    layout.basePosPtr = static_cast<std::int32_t>(argDef->basePosPtr);
    layout.offsetPosPtr = static_cast<std::int32_t>(argDef->offsetPosPtr);
    layout.quatPtr = static_cast<std::int32_t>(argDef->quatPtr);
    layout.scalePtr = static_cast<std::int32_t>(argDef->scalePtr);
    layout.useCameraTarget = static_cast<std::int32_t>(argDef->useCameraTarget);
    layout.focusSkeleton = static_cast<std::int32_t>(argDef->focusSkeleton);
    layout.ownerObj = static_cast<std::int32_t>(argDef->ownerObj);
    layout.cameraPlaceSegment = 0;
    layout.obstacleAvoidParam = 0;
    layout.initFunc = 0;
    layout.unused_5C = 0;
    layout.dispFunc = 0;
    layout.preDispFunc = 0;
    layout.clipFunc = 0;
    layout.calcLightFunc = 0;
    layout.parentFunc = 0;
    layout.saveGeoFunc = static_cast<std::int32_t>(argDef->saveGeoFunc);
    layout.useSortObj = 0;

    chara.initialMotion = lwsOri_dc;
    chara.charClassRec = 0;
    // A word store of the sign-extended halfword (`lh v1,8(t6)` / `sw v1,480(sp)` at 0x4028505C).
    *reinterpret_cast<std::int32_t*>(&chara.characterType) =
        static_cast<std::int32_t>(static_cast<int16_t>(charDef->characterType));
    chara.defaultControlMode = lwsOri_e4;

    chara.characterTypeGroups =
        objectManagerResourceInfo +
        static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo, characterTypeGroups));
    chara.baseNode = charDef->baseNode;
    chara.collisionFinderCapacity = charDef->collisionFinderCapacity;
    chara.additionMotionCount = charDef->additionMotionCount;

    chara.motionSpeedScale = charDef->motionSpeedScale;
    chara.collisionRadius = charDef->collisionRadius;
    chara.collisionSphereRadius = charDef->collisionSphereRadius;
    chara.vColProbeHeight = charDef->vColProbeHeight;
    chara.groundProbeDepth = charDef->groundProbeDepth;
    chara.rootHeight = charDef->rootHeight;
    chara.landingProbeOffsetY = charDef->landingProbeOffsetY;
    chara.turnSpeedScale = charDef->turnSpeedScale;
    chara.unused_BC = charDef->unused_AC;
    chara.airDragTime = charDef->airDragTime;
    chara.windMoveScale = charDef->windMoveScale;
    chara.windScale = charDef->windScale;
    chara.slopeLimitDegree = charDef->slopeLimitDegree;
    chara.turnSpeedInterpTime = charDef->turnSpeedInterpTime;

    chara.averageAdditionMotions = charDef->averageAdditionMotions;
    chara.fitSlopeLimit = charDef->fitSlopeLimit;
    chara.climbWallSearchDistance = charDef->climbWallSearchDistance;
    chara.scriptKeyEnableFlag = charDef->scriptKeyEnableFlag;

    chara.chainGroup =
        objectManagerResourceInfo + static_cast<int32_t>(offsetof(::manager::ObjectManagerResourceInfo, chainGroup));

    chara.initialMotionStartTime = static_cast<std::int32_t>(argDef->initialMotionStartTime);

    chara.defaultParentFitParamsRef =
        static_cast<std::int32_t>(charDefAddr + static_cast<int32_t>(offsetof(T6R, defaultParentFitParamsRef)));
    chara.charaDefRef = static_cast<std::int32_t>(charDefAddr + static_cast<int32_t>(offsetof(T6R, charaDefRef)));
    chara.crossfadeMotionListRef =
        static_cast<std::int32_t>(charDefAddr + static_cast<int32_t>(offsetof(T6R, crossfadeMotionListRef)));
    chara.subAnimationListRef =
        static_cast<std::int32_t>(charDefAddr + static_cast<int32_t>(offsetof(T6R, subAnimationListRef)));
    chara.motionShiftListRef =
        static_cast<std::int32_t>(charDefAddr + static_cast<int32_t>(offsetof(T6R, motionShiftListRef)));
    chara.syncMotionListRef =
        static_cast<std::int32_t>(charDefAddr + static_cast<int32_t>(offsetof(T6R, syncMotionListRef)));

    chara.unused_F0 = 0;
    chara.initialMotionRef =
        static_cast<std::int32_t>(charDefAddr + static_cast<int32_t>(offsetof(T6R, initialMotionRef)));
    chara.animSequenceThreadEntry = 0;

    // word110 = the t6+0xE8 element, else the t6+0xDC element.
    uint32_t e8u = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(charDefAddr) + offsetof(T6R, defaultMotionRef);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            e8u = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    int32_t lwsOri_e8 = static_cast<int32_t>(e8u);
    if (lwsOri_e8 == 0)
        lwsOri_e8 = lwsOri_dc;
    chara.defaultMotion = lwsOri_e8;

    const float arg5_c = ps2ptr<const ::manager::ScriptLwsorientObjDef>(arg5)->unused_0C;
    def->unused_12C = arg5_c * 0.5f;

    chara.unused_114 = static_cast<std::int32_t>(charDefAddr + static_cast<int32_t>(offsetof(T6R, unused_B0)));

    def->script.threadEntry = static_cast<std::int32_t>(arg9);

    def->objGroup = static_cast<std::int32_t>(arg3);
    def->childGroup = static_cast<std::int32_t>(arg8);
    chara.classDef = charDefAddr;
    def->lwsDef = static_cast<std::int32_t>(arg5);

    def->nodeCount = 0;
    def->hasOptionNode = 0;
    def->script.argument = 0;
    def->script.editWorkDef = 0;
    def->script.moveCtrlParamRef = 0;

    def->script.stackSize = charDef->scriptStackSize;
    def->script.scriptDataRef =
        static_cast<std::int32_t>(charDefAddr + static_cast<int32_t>(offsetof(T6R, scriptDataRef)));
    def->script.priority = static_cast<std::int32_t>(arg7);
    def->script.parentObj = static_cast<std::int32_t>(arg10);
    // A word store (`sw v0,680(sp)` at 0x40285304) over the byte field and its padding.
    *reinterpret_cast<uint32_t*>(&def->script.keepAfterThreadEnd) = arg11;

    // 40285314..40285384 copy the 0x158-byte record at sp+352 to sp+0 and pass sp.
    const intptr_t result = CreateScriptLwsOri(static_cast<uint64_t>(arg4), 0, static_cast<uint64_t>(descPs2 + 368u));

    return static_cast<int32_t>(result);
}

}  // namespace manager
