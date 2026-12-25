#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include <cstring>
#include "../character/character_class_struct.h"
#include "../motion/anim_obj_def_struct.h"
#include "../motion/motion_kind_struct.h"
#include "../model/nmo_model_header_struct.h"
#include "../../kernel/isys/isys_module_obj_struct.h"
#include "../model/shadow_model_struct.h"
#include "../game_util/partition_conf_struct.h"

// 0x4021D080, defined at global scope in model/model.h, which the TU reaches after this file.
inline int modelGetWorkSize(int subGeoCount, int matrixCount);

namespace manager {

void renderAnimDispatch(int32_t lwsObj, int32_t cameraObj, float frame, float invFrame);

// ExecAnimeTableInfo (0x40241B00 or root_dynamics): exec animation table for object.
void ExecAnimeTableInfo(float time, int32_t* tableWork, int32_t objHandle);

// ExecChildGroupManagerObj (0x40269B98): exec child group manager callback.
void ExecChildGroupManagerObj(int32_t obj, void (*callback)(int32_t));

void* getAnimObjResource(uint32_t* chainPtr);  // 0x40238418

// Canonical cross-file symbols used by the CD loaders below (namespace-scope decls; their
// headers cannot be included here without cycle risk):
void sheetFileRead(uint32_t* handlePtr, uint64_t param2,
                   int32_t bytesToRead);                                                  // 0x402D5EE8
int sheetFileGetDataAdrs(int loadArg);                                                    // 0x402D5F58
inline bool IsClusterCollision(const int32_t* obj);                                       // 0x402A2C80
inline void garbageColResCallBack(int32_t obj, int32_t dst);                              // 0x4027F6C0
inline int32_t modelInitialize(uint32_t partition, int32_t modelData, int32_t dataAddr);  // 0x4021D0A8 — model/model.h
int shadowGetWorkSize();              // 0x40221008 (binary a0 ignored: jr ra / li v0,0x53)
int texGetWorkSize(uint8_t* texObj);  // 0x4022CAF8 (IN the TU)
struct TexObject;
struct NtoSheetData;
void texInitialize(TexObject* texObj,
                   NtoSheetData* mgrObj);  // 0x4022CB58 (IN the TU)
void shadowModelInit(::kernel::Partition partition, ShadowModel* shadowObj, float shadowLength);
uint64_t CreateAnimationDefObj(uint64_t partition, int32_t extraDataSize,
                               int32_t* animObjDef);  // 0x4023C458
extern int32_t DldSysUndefSymbol;                     // CONTENTS of the DldSysUndefSymbol cell 0x40032F94
// 0x403106B0, the object-manager group base: its one host storage (link_globals.cpp), written by
// InitObjectManagerResourceInfo.  The raw window word at that address has no writer.
extern int32_t objectManagerResourceInfo;
inline void sheetWait();

// Exact port of loadCdNmoFile (RETAIL MANAGER 0x402820A8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40279CC8 -- a failed gbPtn allocation forces next frame's collection and sleeps, then retries (64-byte aligned).
// UPGRADED: mods -- loadCdNmoFile is hookable
// Data cells are the PREVIEW counterparts: group base 0x403106B0, NMO byte total 0x4031D744.
inline int32_t loadCdNmoFile(int32_t sheetHandle, int32_t a1 /*param2: dead, a1 never read*/, int32_t size) {
    AOM_MOD_HOOK(loadCdNmoFile, sheetHandle, a1, size);
    // jal @0x40279cf4: da = sheetFileGetDataAdrs(sheetHandle), fetched FIRST.
    const int32_t da = sheetFileGetDataAdrs(sheetHandle);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t sentinel = static_cast<uint32_t>(DldSysUndefSymbol);
    const uint32_t rp = static_cast<uint32_t>(da + 0x10);
    const uint32_t hdr = *ps2ptr<uint32_t>(rp);
    const uint32_t back = hdr & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t c = back ? *ps2ptr<uint32_t>(rp - back) : 0u;
    uint32_t entry = 0;
    if (c != 0 && c != sentinel)
        entry = ps2ptr<::kernel::SheetHeader>(c)->dataAdrs +
                ((hdr >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    ps2ptr<::kernel::SheetHeader>(c)->type->recordSize;
    // 0x40282150 lw s1,8(a0) reads through a zero entry: page 0.
    const int32_t allocPtn = ps2ptr<::manager::PartitionConf>(entry)->partition;
    // sltu s3,zero,&garbageNmoCallBack @0x40282154: a linked local symbol's address is
    // never 0, so s3 == 1 always; both arms transcribed.
    const bool haveGarbageCb = true;
    int32_t buf;
    if (haveGarbageCb) {
        for (;;) {
            buf = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                ::kernel::iosMallocInGarbagePtn(static_cast<size_t>(size), 64)));  // 40282184
            if (buf != 0)
                break;                                   // 40282190
            ::kernel::vschedSetNextFrameForceGarbage();  // 40282170
            sheetWait();                                 // 40282178
        }
    } else {
        buf = static_cast<int32_t>(reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(
            static_cast<::kernel::Partition>(allocPtn), static_cast<size_t>(size), 0x10)));  // jal @0x402821a8
    }
    sheetFileRead(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(sheetHandle)),
                  static_cast<uint64_t>(static_cast<uint32_t>(buf)), size);  // jal @0x40279db8
    int32_t workSize = 0;
    const bool haveModelGetWorkSize = true;
    if (haveModelGetWorkSize) {
        const ::manager::NmoModelHeader* const nmoHdr = ::kernel::ps2mem::ps2ptr<const ::manager::NmoModelHeader>(
            static_cast<uint32_t>(::kernel::isysGetXffEntryPointPreRelocation(buf)));
        workSize = ::modelGetWorkSize(static_cast<int32_t>(nmoHdr->subGeometryCount),
                                      static_cast<int32_t>(nmoHdr->surfaceCount));
    }
    // jal @0x40279df8: isysCreateModuleObjExisted(buf, workSize, allocPtn, 1, 0, 1, t2);
    // movz @0x40279dec: t2 = haveGarbageCb ? 0 : allocPtn.
    const int32_t obj =
        ::kernel::isysCreateModuleObjExisted(buf, workSize, allocPtn, 1, 0, 1, haveGarbageCb ? 0 : allocPtn);
    if (obj != 0) {  // beq @0x40279e04 and @0x40279e20 (same condition, consecutive)
        // jal @0x40279e18: isysAddGroupWithLinkParam(obj, *(0x403106B0), 0, 0).
        ::kernel::isysAddGroupWithLinkParam(obj, ::manager::objectManagerResourceInfo, 0, 0);
        const uintptr_t o = static_cast<uintptr_t>(static_cast<uint32_t>(obj));
        const ::kernel::IsysModuleObj* const modObj =
            ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(obj));
        // lw s0,32(s1) @0x40279e28: NMO header captured BEFORE the resolve, used after.
        const int32_t nmoHdr2 = static_cast<int32_t>(modObj->entry);
        // sect13+0x2530 totals struct 0x4031D730: +0x14 = NMO byte total.
        binarySizeNmo() += size;
        ::kernel::isysResolveOneModuleObj(obj);  // jal @0x40279e3c
        // jal @0x40279e4c: modelInitialize(*(obj+0) partition, nmoHdr2, da).
        modelInitialize(modObj->header.partition, nmoHdr2, da);
        // jal @0x40279e68: isysAddGroupWithLinkParam(obj, *(0x403106B0)+4, 0, 0).
        ::kernel::isysAddGroupWithLinkParam(obj, ::manager::objectManagerResourceInfo + 4, 0, 0);
        // jal @0x40279e78
        ::kernel::iosMallocSetExecGarbageCallback(
            modObj->elfInfo,
            ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::garbageNmoCallBack) /* garbageNmoCallBack */,
            static_cast<uint32_t>(o));
    }
    return obj;
}

// Exact port of loadCdNsoFile (RETAIL MANAGER 0x402822B8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40279EB0 -- a failed gbPtn allocation forces next frame's collection and sleeps, then retries (64-byte aligned).
// UPGRADED: mods -- loadCdNsoFile is hookable
// Data cells are the PREVIEW counterparts: group base 0x403106B0, NSO byte total 0x4031D748.
inline int32_t loadCdNsoFile(int32_t sheetHandle, int32_t a1 /*param2: dead, a1 never read*/, int32_t size) {
    AOM_MOD_HOOK(loadCdNsoFile, sheetHandle, a1, size);
    // sltu s1,zero,&garbageNsoCallBack @0x402822d4: linked local, never 0; both arms kept.
    const bool haveGarbageCb = true;
    int32_t buf;
    if (haveGarbageCb) {
        for (;;) {
            buf = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                ::kernel::iosMallocInGarbagePtn(static_cast<size_t>(size), 64)));  // 4028232c
            if (buf != 0)
                break;                                   // 40282338
            ::kernel::vschedSetNextFrameForceGarbage();  // 40282318
            sheetWait();                                 // 40282320
        }
    } else {
        // jal @0x40279f20 — binary passes (&rootPtn, size, 0x10); cell 0x40032D38.
        buf = static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(size), 0x10)));
    }
    sheetFileRead(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(sheetHandle)),
                  static_cast<uint64_t>(static_cast<uint32_t>(buf)), size);  // jal @0x40279f38
    int32_t workSize = 0;
    const bool haveShadowGetWorkSize = true;
    if (haveShadowGetWorkSize) {
        (void)::kernel::isysGetXffEntryPointPreRelocation(buf);
        workSize = shadowGetWorkSize();
    }
    // jal @0x40279f78: isysCreateModuleObjExisted(buf, workSize, &rootPtn, 1, 0, 1, t2);
    // rootPtn true cell 0x40032D38 (reloc NAME authoritative; decoded 0x40032D48 is +0x10
    // stale). movz @0x40279f64: t2 = haveGarbageCb ? 0 : &rootPtn.
    const int32_t obj =
        ::kernel::isysCreateModuleObjExisted(buf, workSize, static_cast<int32_t>(::kernel::rootPtn), 1, 0, 1,
                                             haveGarbageCb ? 0 : static_cast<int32_t>(::kernel::rootPtn));
    if (obj != 0) {  // beq @0x40279f8c and @0x40279fa0 (same condition, consecutive)
        // jal @0x40279f98: isysAddGroupWithLinkParam(obj, *(0x403106B0), 0, 0).
        ::kernel::isysAddGroupWithLinkParam(obj, ::manager::objectManagerResourceInfo, 0, 0);
        const uintptr_t o = static_cast<uintptr_t>(static_cast<uint32_t>(obj));
        const ::kernel::IsysModuleObj* const modObj =
            ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(obj));
        // lw s1,32(s2) @0x40279fac (delay slot): shadow header captured with the
        // sheetFileGetDataAdrs call @0x40279fa8.
        const int32_t nsoHdr = static_cast<int32_t>(modObj->entry);
        const int32_t da = sheetFileGetDataAdrs(sheetHandle);
        // sect13+0x2530 totals struct 0x4031D730: +0x18 = NSO byte total.
        binarySizeNso() += size;
        ::kernel::isysResolveOneModuleObj(obj);  // jal @0x40279fc8
        shadowModelInit(static_cast<::kernel::Partition>(modObj->header.partition),
                        ::kernel::ps2mem::ps2ptr<ShadowModel>(static_cast<uint32_t>(nsoHdr)),
                        ::kernel::ps2mem::ps2ptr<const ShadowObjDef>(static_cast<std::uint32_t>(da))->shadowLength);
        // jal @0x40279fe8: iosMallocSetExecGarbageCallback(*(obj+0x1c),
        //   garbageNsoCallBack 0x4027F280, obj).
        ::kernel::iosMallocSetExecGarbageCallback(
            modObj->elfInfo,
            ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::garbageNsoCallBack) /* garbageNsoCallBack */,
            static_cast<uint32_t>(o));
    }
    return obj;
}

// Exact port of loadCdColResFile (RETAIL MANAGER 0x402825D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027A180 -- a failed gbPtn allocation forces next frame's collection and sleeps, then retries (64-byte aligned).
// UPGRADED: mods -- loadCdColResFile is hookable
// Data cells are the PREVIEW counterparts: group base 0x403106B0, totals 0x4031D734 / 0x4031D73C.
inline int32_t loadCdColResFile(int32_t sheetHandle, int32_t a1 /*param2: dead, a1 never read*/, int32_t size) {
    AOM_MOD_HOOK(loadCdColResFile, sheetHandle, a1, size);
    // sltu s2,zero,&garbageColResCallBack (sect1 reloc @0x402825e8): a linked local
    // symbol's address is never 0, so s2 == 1 always; both arms transcribed.
    const bool haveGarbageCb = true;
    int32_t buf;
    if (haveGarbageCb) {
        for (;;) {
            buf = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                ::kernel::iosMallocInGarbagePtn(static_cast<size_t>(size), 64)));  // 40282634
            if (buf != 0)
                break;                                   // 40282640
            ::kernel::vschedSetNextFrameForceGarbage();  // 40282620
            sheetWait();                                 // 40282628
        }
    } else {
        buf = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            ::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(size), 0x10)));  // jal @0x40282658
    }
    sheetFileRead(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(sheetHandle)),
                  static_cast<uint64_t>(static_cast<uint32_t>(buf)), size);  // jal @0x4027a1f4
    // jal @0x4027a218: isysCreateModuleObjExisted(buf, 0, &rootPtn, 1, 0, 1, t2);
    // rootPtn true cell 0x40032D38 (reloc NAME authoritative; decoded 0x40032D48 is +0x10
    // stale). movz @0x400ca20c: t2 = haveGarbageCb ? 0 : &rootPtn.
    int32_t obj = ::kernel::isysCreateModuleObjExisted(buf, 0, static_cast<int32_t>(::kernel::rootPtn), 1, 0, 1,
                                                       haveGarbageCb ? 0 : static_cast<int32_t>(::kernel::rootPtn));
    if (obj != 0) {
        // jal @0x4027a238: group = *(0x403106B0) (sect6+0x6c30); a2=0, a3=0.
        ::kernel::isysAddGroupWithLinkParam(obj, ::manager::objectManagerResourceInfo, 0, 0);
    }
    sheetFileGetDataAdrs(sheetHandle);  // jal @0x4027a240, result unused
    if (obj != 0) {
        const uintptr_t o = static_cast<uintptr_t>(static_cast<uint32_t>(obj));
        const ::kernel::IsysModuleObj* const modObj =
            ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(obj));
        // jal @0x4027a254
        ::kernel::iosMallocSetExecGarbageCallback(
            modObj->elfInfo,
            ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::garbageColResCallBack) /* garbageColResCallBack */,
            static_cast<uint32_t>(o));
        // jal @0x4027a25c: IsClusterCollision(*(obj+0x20)); size totals at the
        // sect13+0x2530 struct 0x4031D730: +4 cluster, +0xc normal.
        const int32_t* colRes = reinterpret_cast<const int32_t*>(static_cast<uintptr_t>(modObj->entry));
        if (IsClusterCollision(colRes)) {
            binarySizeColResCluster() += size;
        } else {
            binarySizeColResNormal() += size;
        }
    }
    return obj;
}

// Exact port of initAnimDefSegOneElement (PREVIEW MANAGER 0x4027A2C0)
// el comes from *(animDef+0xb8) on the CreateScriptAnimationObj path and may be 0; the binary reads
// low RAM there, so every access goes through ps2ptr.
// UPGRADED: mods -- initAnimDefSegOneElement is hookable
inline int32_t initAnimDefSegOneElement(int32_t el) {
    AOM_MOD_HOOK(initAnimDefSegOneElement, el);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t ew = static_cast<uint32_t>(el);
    ::manager::ScriptAnimationObjDef* const element = ps2ptr<::manager::ScriptAnimationObjDef>(ew);
    const int32_t cached = element->animDefObj;
    if (cached != 0)
        return cached;  // bnel @0x4027a2d8
    const int32_t sentinel = DldSysUndefSymbol;
    const uint32_t hdr = element->animObjDefRef;
    const uint32_t back = hdr & ::kernel::ps2mem::kBackRefOffsetMask;
    const int32_t c =
        back ? *ps2ptr<int32_t>(ew + offsetof(::manager::ScriptAnimationObjDef, animObjDefRef) - back) : 0;
    if (c != 0 && c != sentinel) {  // beq @0x4027a30c / @0x4027a33c
        const uint32_t cw = static_cast<uint32_t>(c);
        const int32_t stride = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(cw)->type->recordSize);
        const int32_t entry =
            static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(cw)->dataAdrs) +
            static_cast<int32_t>((hdr >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                stride;
        const int32_t segHdr =
            entry ? static_cast<int32_t>(ps2ptr<::manager::AnimObjDef>(static_cast<uint32_t>(entry))->resourceObj) : 0;
        if (segHdr != 0) {  // beq @0x4027a3a0
            int32_t pair[2] = {segHdr, el};
            // 0x4027a3ac LO16 names rootPtn; its true cell is 0x40032D38.
            const int32_t obj = static_cast<int32_t>(static_cast<uint32_t>(
                CreateAnimationDefObj(static_cast<uint64_t>(static_cast<uint32_t>(::kernel::rootPtn)), 0, pair)));
            element->animDefObj = obj;  // delay slot @0x4027a3c8, always
            if (obj != 0) {             // beq @0x4027a3c4
                ::kernel::isysAddGroupWithLinkParam(obj, ::manager::objectManagerResourceInfo + 8, 0,
                                                    0);  // 0x4027a3e0
                return obj;
            }
        }
    }
    element->animDefObj = 0;  // sw zero,108(s1) @0x4027a3f0
    return 0;
}

// Exact port of GetLwsOrientNodeNum (PREVIEW MANAGER 0x402796F8):
// UPGRADED: mods -- GetLwsOrientNodeNum is hookable
inline int32_t GetLwsOrientNodeNum(int32_t orient) {
    AOM_MOD_HOOK(GetLwsOrientNodeNum, orient);
    const ::manager::AnimObjResource* const resource =
        ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjResource>(static_cast<uint32_t>(orient));
    int count = resource->nodeCount;
    int sub = 0;
    if (count > 0) {
        // 0x400c9708 `lw a2,16(a0)`: a 4-byte PS2 pointer.
        const ::manager::AnimObjResourceNode* nodeArr =
            ::kernel::ps2mem::ps2ptr<const ::manager::AnimObjResourceNode>(resource->nodeRecs);
        if (nodeArr[0].nodeType == ::manager::kAnimObjNodeOption) {
            sub = 1;
        } else {
            for (int i = 1; i < count; i++) {
                if (nodeArr[i].nodeType == ::manager::kAnimObjNodeOption) {
                    sub = 1;
                    break;
                }
            }
        }
    }
    return count - sub;
}

// Exact port of loadCdNtoFile (RETAIL MANAGER 0x40282450)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027A020 -- a failed gbPtn allocation forces next frame's collection and sleeps, then retries (64-byte aligned).
// UPGRADED: mods -- loadCdNtoFile is hookable
// Data cells are the PREVIEW counterparts: group base 0x403106B0, NTO byte total 0x4031D74C. No
// isysResolveOneModuleObj: an NTO has no imports.
inline int32_t loadCdNtoFile(int32_t sheetHandle, int32_t a1 /*param2: dead, a1 never read*/, int32_t size) {
    AOM_MOD_HOOK(loadCdNtoFile, sheetHandle, a1, size);
    // jal @0x4027a050: da = sheetFileGetDataAdrs(sheetHandle), fetched FIRST -- a0 still holds
    // the incoming handle, which s1 only shadows at 0x4027a0ac.
    const int32_t da = sheetFileGetDataAdrs(sheetHandle);
    const bool haveGarbageCb = true;
    int32_t buf;
    if (haveGarbageCb) {
        for (;;) {
            buf = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                ::kernel::iosMallocInGarbagePtn(static_cast<size_t>(size), 64)));  // 402824cc
            if (buf != 0)
                break;                                   // 402824d8
            ::kernel::vschedSetNextFrameForceGarbage();  // 402824b8
            sheetWait();                                 // 402824c0
        }
    } else {
        // jal @0x402824f0 -- binary passes (&rootPtn, size, 16); cell 0x40032D38, same as
        // the sibling.
        buf = static_cast<int32_t>(
            reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(size), 0x10)));
    }
    // jal @0x4027a0b4: sheetFileRead(sheetHandle, buf, size).
    sheetFileRead(::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(sheetHandle)),
                  static_cast<uint64_t>(static_cast<uint32_t>(buf)), size);
    int32_t workSize = 0;
    const bool haveTexGetWorkSize = true;
    if (haveTexGetWorkSize) {
        const uint32_t ntoHdr = static_cast<uint32_t>(::kernel::isysGetXffEntryPointPreRelocation(buf));
        workSize = texGetWorkSize(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(ntoHdr)));
    }
    const int32_t obj =
        ::kernel::isysCreateModuleObjExisted(buf, workSize, static_cast<int32_t>(::kernel::rootPtn), 1, 0, 1,
                                             haveGarbageCb ? 0 : static_cast<int32_t>(::kernel::rootPtn));
    if (obj != 0) {  // beq @0x4027a108 and @0x4027a11c -- same condition, consecutive
        // jal @0x4027a114: isysAddGroupWithLinkParam(obj, *(0x403106B0), 0, 0). The LO16
        // @0x4027a118 is sect-6, symBase 0x40309A80 + addend 0x6C30 -> truetarget 0x403106B0
        // (the same group cell both siblings read).
        ::kernel::isysAddGroupWithLinkParam(obj, ::manager::objectManagerResourceInfo, 0, 0);
        const uintptr_t o = static_cast<uintptr_t>(static_cast<uint32_t>(obj));
        const ::kernel::IsysModuleObj* const modObj =
            ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(obj));
        binarySizeNto() += size;
        // jal @0x4027a138: texInitialize(obj, da) -- a0 = obj @0x4027a12c, a1 = da @0x4027a124.
        texInitialize(reinterpret_cast<TexObject*>(o),
                      reinterpret_cast<NtoSheetData*>(static_cast<uintptr_t>(static_cast<uint32_t>(da))));
        // jal @0x4027a148
        ::kernel::iosMallocSetExecGarbageCallback(
            modObj->elfInfo,
            ::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::garbageNtoCallBack) /* garbageNtoCallBack */,
            static_cast<uint32_t>(o));
    }
    return obj;  // daddu v0,s0,zero @0x4027a150
}

// Exact port of GetMotKToMotP (PREVIEW MANAGER 0x40279778):
// UPGRADED: mods -- GetMotKToMotP is hookable
inline int GetMotKToMotP(int motionKey) {
    AOM_MOD_HOOK(GetMotKToMotP, motionKey);
    if (motionKey == 0 || motionKey == -0x50)
        return 0;
    return static_cast<int>(reinterpret_cast<intptr_t>(getAnimObjResource(  // 400c9798 j 0x40238418
        reinterpret_cast<uint32_t*>(
            static_cast<uintptr_t>(static_cast<uint32_t>(motionKey + offsetof(::manager::MotionKind, ref50)))))));
}

// Exact port of ExecScriptLwsOrientClass (RETAIL MANAGER 0x40281B90)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402797B0 -- character class offsets
// UPGRADED: mods -- ExecScriptLwsOrientClass is hookable
inline int64_t ExecScriptLwsOrientClass(float frame, int32_t lwsObj, int32_t cameraObj, float invFrame,
                                        const float* orientVec) {
    AOM_MOD_HOOK(ExecScriptLwsOrientClass, frame, lwsObj, cameraObj, invFrame, orientVec);
    // Binary: jal 0x4023BA80 (GetAnimationClass) with a0=lwsObj
    const ::manager::AnimationClass* const animClass =
        GetAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lwsObj)));
    bool applied = false;
    if (animClass->animationStopped == 0) {
        ::manager::CharacterClass* charCls =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lwsObj)))));
        applied = false;
        if (*(reinterpret_cast<uint8_t*>(&charCls->freezeBossFlag)) == 0) {
            if (frame != 0.0f) {
                // jal 0x2784f8 @0x400c9820: a0=lwsObj, a1=cameraObj, f12=frame, f13=invFrame.
                renderAnimDispatch(lwsObj, cameraObj, frame, invFrame);
            }
            charCls = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lwsObj)))));
            float animTableDist =
                ::kernel::ps2mem::ps2ptr<const ::manager::CharacterClassDef>(charCls->classDef)->animeTableDistance;
            if (animTableDist >= 0.0f) {
                // VU0 distance check: (orientVec - class.targetPos).lengthSquared() < animTableDist^2
                const float* const targetPos = charCls->layout.posPtr.get();
                float dx = orientVec[0] - targetPos[0];
                float dy = orientVec[1] - targetPos[1];
                float dz = orientVec[2] - targetPos[2];
                float distSq = dx * dx + dy * dy + dz * dz;
                if (distSq < animTableDist * animTableDist) {
                    ::manager::CharacterClass* cls =
                        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lwsObj)));
                    // Binary: addiu a0,s0,496 → cls+0x1F0; cast to int32_t* for tableWork param
                    ExecAnimeTableInfo(cls->animation.animationFrame * cls->animation.invMotionStretchRatio,
                                       reinterpret_cast<int32_t*>(&cls->animation.animeFrameTableInfo.eventTableA),
                                       lwsObj);
                    int32_t additionCount = cls->additionMotionCount;
                    if (additionCount > 0) {
                        int32_t additionMotions = cls->additionMotions;
                        for (int32_t motionIndex = 0; motionIndex < additionCount; motionIndex++) {
                            int32_t recOffset = motionIndex * 0x80;
                            ::manager::AdditionMotion* const slot = ::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(
                                static_cast<uint32_t>(additionMotions + recOffset));
                            if (slot->state >= 0) {
                                ExecAnimeTableInfo(slot->animationFrame * slot->invMotionStretchRatio,
                                                   slot->animeFrameTableInfo, lwsObj);
                            }
                        }
                    }
                }
            }
            // Binary: j 0x40289d78 (PS2 addr) — callback for ExecChildGroupManagerObj.
            // Cast PS2 address to function pointer; actual dispatch needs platform wiring.
            ExecChildGroupManagerObj(
                lwsObj, reinterpret_cast<void (*)(int32_t)>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                            ::kernel::name_registry::fn::manager::ReparentChildObjects))));
            applied = true;
        }
    }
    return applied;
}

}  // namespace manager

#include "../motion/motion_includes.h"
// === end transitional wrapper ===
