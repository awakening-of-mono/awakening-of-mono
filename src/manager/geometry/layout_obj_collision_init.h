#include "../../kernel/math/ios_math_constants.h"
#include "../../debug/debug_hooks_backend.h"
#include "layout_class_struct.h"
#include "script_obj_def_struct.h"
#include "camera_target_params_struct.h"
#include "../particle/particle_effect_struct.h"
#include "../collision/collision_db_header_struct.h"
float GetShadowLength(const uint8_t* obj);

inline ::manager::CameraObj* dynamic_cast_to_camera_obj(uint8_t* objPtr);
::manager::LayoutClass* get_camera_obj_layout_class(::manager::CameraObj* cameraObj);

void GetGeometryPointerQuatPos(float* out, ::manager::GeometryPointer* geo);
inline void CreateClothChildLayoutObj(int32_t layoutObj, int32_t modelData, int32_t mode);
struct SortEntry;
void InitSortObj(SortEntry* entry, int32_t userData);
inline int32_t createScriptObj(int32_t p1, int32_t p2, int32_t pool, int32_t paramData, int32_t extraSize, int32_t p6,
                               int32_t p7, int32_t p8);
void* GetLayoutObjGroup();
void* GetLayoutDispObjGroup();

// Exact port of motrootdyn_common_setup (RETAIL MANAGER 0x40274E58)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026D870 -- setup block, layout class (display-group add in the init's callers), material block 0x290
// UPGRADED: mods -- motrootdyn_common_setup is hookable
inline void motrootdyn_common_setup(int32_t layoutObjAddr, int32_t createParam) {
    AOM_MOD_HOOK(motrootdyn_common_setup, layoutObjAddr, createParam);
    uint8_t* objp = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutObjAddr));
    uint8_t* lc = nullptr;
    ::manager::LayoutClass* lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(lc));
    switch (reinterpret_cast<const ::kernel::IsysObj*>(objp)->type) {
    case ::kernel::kScriptCharObj:
    case ::kernel::kScriptAnimationObj:
    case ::kernel::kScriptLwsOrientObj:
        lcObj = &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(layoutObjAddr))
                     ->scriptCharacter20.character70.layout;
        lc = reinterpret_cast<uint8_t*>(lcObj);
        break;
    case ::kernel::kLayoutObj:
        lcObj = &::kernel::ps2mem::ps2ptr<::manager::LayoutObj>(static_cast<uint32_t>(layoutObjAddr))->layout20;
        lc = reinterpret_cast<uint8_t*>(lcObj);
        break;
    case ::kernel::kScriptLayoutObj:
        lc = reinterpret_cast<uint8_t*>(
            &::manager::GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutObjAddr)))
                 ->layout70);
        lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(lc));
        break;
    case ::kernel::kSCameraObj: {
        ::manager::CameraObj* const camObj = ::manager::dynamic_cast_to_camera_obj(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutObjAddr)));
        lc = reinterpret_cast<uint8_t*>(::manager::get_camera_obj_layout_class(camObj));
        lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(lc));
        break;
    }
    // type 0x13 (light obj): 0x4026D8F8 jal GetLightClass (delay `daddu a0,s1,zero`),
    // then s0 = v0 (`daddu s0,v0,zero` at 0x4026D904).  Again no added offset.
    case ::kernel::kLightObj:
        lc = reinterpret_cast<uint8_t*>(
            ::manager::GetLightClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutObjAddr))));
        lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(lc));
        break;
    default:
        lc = nullptr;
        lcObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(lc));
        break;
    }
    uint32_t partition = *reinterpret_cast<uint32_t*>(
        ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(layoutObjAddr)));  // partition (= *obj)
    const ::manager::LayoutObjCreateParam* const layoutDef =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutObjCreateParam>(static_cast<uint32_t>(createParam));

    if (AOM_DBG_ON(DiagSchar)) {
        AOM_DBG_LOG(
            "[diag-mrdcs] motrootdyn_common_setup obj=0x%08x type=%u lc=0x%08x layoutDef=0x%08x layoutDef+8=0x%08x",
            static_cast<uint32_t>(layoutObjAddr), reinterpret_cast<const ::kernel::IsysObj*>(objp)->type,
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lc)), static_cast<uint32_t>(createParam),
            static_cast<uint32_t>(layoutDef->model));
    }

    // Gate: layoutDef+0x8 == 0 -> no mesh -> clear matBlock ptr and return.
    if (layoutDef->model == 0) {
        lcObj->dispBlock.addr = 0;
        return;
    }

    int32_t matBlock = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition), 0x290, 0x10))));
    lcObj->dispBlock.addr = static_cast<uint32_t>(matBlock);
    ::manager::DispModelClass* const matBlockObj =
        ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(matBlock));

    const uint8_t* const hasCharClass = reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutObjAddr))));  // 0x400bd958 jal GetCharacterClass
    int32_t nodeCount = layoutDef->nodeCount;

    // Per-node display-list buffer size: ((nodeCount*4 + nodeCount>>6) << 4) + 0x20, *2.
    int32_t perNode = (((nodeCount * 4) + (nodeCount >> 6)) << 4) + 0x20;
    int32_t dlBuf = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition), perNode * 2, 0x10))));

    // layoutSeqNo: monotonically-increasing 16-bit material-block id.
    extern int16_t& layoutSeqNo;
    reinterpret_cast<int16_t*>(&matBlockObj->dispFlags)[1] = layoutSeqNo;
    layoutSeqNo = static_cast<int16_t>(layoutSeqNo + 1);

    // Seed the two per-node display-list buffer head pointers (matBlock+0x110, +0x220).
    {
        int32_t buf = dlBuf;
        for (int i = 0; i < 2; i++) {
            matBlockObj->packet10[i].matrixPacket = static_cast<uint32_t>(buf);
            buf += perNode;
        }
    }
    // matBlock+0x114 (=+0xc of the GIF chain) = buffer + 0x10; build the GIFtag headers.
    {
        for (int i = 0; i < 2; i++) {
            int32_t buf = static_cast<int32_t>(matBlockObj->packet10[i].matrixPacket);
            matBlockObj->packet10[i].nodeMatrices = static_cast<uint32_t>(buf + 0x10);
            int16_t mbId = reinterpret_cast<const int16_t*>(&matBlockObj->dispFlags)[1];
            modelSetMatrixTransTag(mbId,
                                   reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(buf))),
                                   nodeCount, hasCharClass != nullptr);
        }
    }

    int32_t meshRes = layoutDef->model;
    int32_t meshSeg =
        static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(meshRes))
                                 ->entry);  // a3 = *(meshRes+0x20)
    modelInitDispModelClass(static_cast<int32_t>(partition), matBlock, meshRes, meshSeg,
                            static_cast<uint8_t>(layoutDef->nodeCount));
    if (AOM_DBG_ON(LightDiag)) {  // [matgate]: the CalcLightLayoutObj gate is matBlock+0x260 bit1
        const int32_t sc = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::NmoModelHeader>(static_cast<uint32_t>(meshSeg))->surfaceCount);
        const int32_t sb = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::NmoModelHeader>(static_cast<uint32_t>(meshSeg))->surfaces);
        const uint64_t surf0Flags =
            (sc > 0 && sb != 0) ? ::kernel::ps2mem::ps2ptr<::manager::NmoSurface>(static_cast<std::uint32_t>(sb))->flags
                                : 0;
        const uint64_t st = matBlockObj->dispFlags;
        SDL_Log("[matgate] matBlk=0x%08x meshSeg(nmoHdr)=0x%08x segCount=%d segBase=0x%08x "
                "seg0+0x18=0x%016llx (>>4)&1=%llu  matBlk+0x260=0x%016llx gate(b1)=%llu",
                static_cast<uint32_t>(matBlock), static_cast<uint32_t>(meshSeg), sc, static_cast<uint32_t>(sb),
                static_cast<unsigned long long>(surf0Flags), static_cast<unsigned long long>((surf0Flags >> 4) & 1),
                static_cast<unsigned long long>(st), static_cast<unsigned long long>((st >> 1) & 1));
    }

    // layoutDef+0x10 != 0 -> seed the secondary (segment) resource handle at matBlock+0x280.
    if (layoutDef->shadowModel != 0) {
        int32_t seg = layoutDef->shadowModel;
        matBlockObj->shadowModel.addr = static_cast<uint32_t>(seg);
        float h = GetShadowLength(::kernel::ps2mem::ps2ptr<const uint8_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(seg))->entry));
        matBlockObj->shadowLength = h;
    } else {
        matBlockObj->shadowModel.addr = 0;
        reinterpret_cast<uint32_t&>(matBlockObj->shadowLength) = 0;
    }
    reinterpret_cast<uint32_t&>(matBlockObj->shadowLengthScale) = 0x3f800000u;
}

int32_t GetCollisionWorkSize(const ::manager::CollisionDbHeader* collClass);

void CopyMultiMatrix(char* dst, const char* src, int count);

void GetGeometryPointerQuatPos(float* out, ::manager::GeometryPointer* geo);

inline void EntryObjectManagerCollisionGroup(int32_t objMgr, int32_t groupParams);
inline int32_t InitCollisionWork(int32_t partition, int32_t params, int32_t owner, int32_t garbage);

// Exact port of retryLayoutCollisionWork (RETAIL MANAGER 0x40275078)
// Name invented: not in the binary
// UPGRADED: mods -- retryLayoutCollisionWork is hookable
// RETAIL-ONLY: the script initLayoutCollisionWork leaves at +0x174 when the garbage partition is full.
inline void retryLayoutCollisionWork(int32_t obj) {
    AOM_MOD_HOOK(retryLayoutCollisionWork, obj);
    ::manager::LayoutClass* const lcObj = GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* const lc = reinterpret_cast<uint8_t*>(lcObj);
    while (static_cast<int32_t>(lcObj->collisionWork) < 0) {
        const int32_t work = InitCollisionWork(
            static_cast<int32_t>(::kernel::rootPtn),
            static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lcObj->collisionData.addr)->header20.addr),
            static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lc))), 1);
        if (work != 0) {
            ::manager::LayoutClass* const lc2 =
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
            lc2->collisionWork = work;
            lc2->collisionActive = 1;
            lc2->collisionWorkSize = GetCollisionWorkSize(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc2->collisionData.addr)->header20.get());
            EntryObjectManagerCollisionGroup(obj, static_cast<int32_t>(lc2->collisionEntry.addr));
            return;
        }
        ::kernel::isysSleepSubThread();
    }
}

// Exact port of initLayoutCollisionWork (RETAIL MANAGER 0x40275230)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026DAA8 -- layout class: entry/cloth/data at +0x17C/+0x180/+0x184, collision group entry, no layout group add
// UPGRADED: mods -- initLayoutCollisionWork is hookable
inline void initLayoutCollisionWork(int32_t obj, int32_t params, int applyGeometryPointer) {
    AOM_MOD_HOOK(initLayoutCollisionWork, obj, params, applyGeometryPointer);
    uint8_t* objp = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj));
    uint8_t* defp = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(params));
    ::manager::LayoutObjCreateParam* const defpObj = reinterpret_cast<::manager::LayoutObjCreateParam*>(defp);
    uint8_t type = reinterpret_cast<const ::kernel::IsysObj*>(objp)->type;
    // lc resolution: the jump table at 0x400bdb08 (0x403179D0), the same arms as InitLayoutObj's.
    // The default arm (400bdb60 `daddu s1,zero,zero`) falls through, so its stores land in PS2
    // low RAM.
    uint8_t* lc = nullptr;
    ::manager::LayoutClass* lcObj = reinterpret_cast<::manager::LayoutClass*>(lc);
    switch (type) {
    case ::kernel::kLayoutObj:
        lcObj = &::kernel::ps2mem::ps2ptr<::manager::LayoutObj>(static_cast<uint32_t>(obj))->layout20;
        lc = reinterpret_cast<uint8_t*>(lcObj);
        break;  // 400bdb18
    case ::kernel::kScriptLayoutObj:
        lc = reinterpret_cast<uint8_t*>(
            &::manager::GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->layout70);
        lcObj = reinterpret_cast<::manager::LayoutClass*>(lc);  // 400bdb20..2c
        break;
    case ::kernel::kSCameraObj:  // 400bdb30..44
        lc = reinterpret_cast<uint8_t*>(::manager::get_camera_obj_layout_class(
            ::manager::dynamic_cast_to_camera_obj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        lcObj = reinterpret_cast<::manager::LayoutClass*>(lc);
        break;
    case ::kernel::kLightObj:  // 400bdb48..54
        lc = reinterpret_cast<uint8_t*>(
            ::manager::GetLightClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
        lcObj = reinterpret_cast<::manager::LayoutClass*>(lc);
        break;
    case ::kernel::kScriptCharObj:
    case ::kernel::kScriptAnimationObj:
    case ::kernel::kScriptLwsOrientObj:
        lcObj = &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(obj))
                     ->scriptCharacter20.character70.layout;
        lc = reinterpret_cast<uint8_t*>(lcObj);
        break;  // 400bdb58
    default:
        lc = ::kernel::ps2mem::ps2lowp<uint8_t>(0);
        lcObj = reinterpret_cast<::manager::LayoutClass*>(lc);  // 400bdb60
        break;
    }

    (void)::kernel::iosGetTCount();

    {
        int32_t envParam = defpObj->useGeoDynamics;                          // lw v1,56(s7)
        int32_t modelData = static_cast<int32_t>(defpObj->clothModel.addr);  // lw v0,12(s6)
        if (envParam != 0 || modelData != 0) {
            uint32_t partition = static_cast<uint32_t>(
                static_cast<int32_t>(reinterpret_cast<const ::kernel::IsysObj*>(objp)->partition));
            int32_t cwAddr = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
                ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition), 0x90, 0x10))));
            lcObj->geoDynamics.addr = cwAddr;  // sw v0,412(s1)
        } else {
            lcObj->geoDynamics.addr = 0;  // sw zero,412(s1)
        }
    }

    {
        bool wantParamBlock = (defpObj->useCameraTarget != 0)         // lw v0,64(s7)
                              || (defpObj->cameraPlaceSegment != 0)   // lw v0,68(s7)
                              || (defpObj->obstacleAvoidParam != 0);  // lw v0,72(s7)
        if (wantParamBlock) {
            uint32_t partition = static_cast<uint32_t>(
                static_cast<int32_t>(reinterpret_cast<const ::kernel::IsysObj*>(objp)->partition));
            lcObj->cameraTargetParams.addr = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
                ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition), 0x10, 0x10))));  // sw v0,424(s1)
        } else {
            lcObj->cameraTargetParams.addr = 0;  // sw zero,424(s1)
        }
    }

    lcObj->name.addr = defpObj->name;  // 0x40275374, the delay slot
    motrootdyn_common_setup(obj, params);

    {
        int32_t d1f = defpObj->useSortObj;
        int32_t d03 = static_cast<int32_t>(defpObj->clothModel.addr);
        int32_t d05 = defpObj->shadowModel;
        int32_t d02 = defpObj->model;
        bool needsSortObj = (d1f != 0) || (d03 != 0) || (d05 != 0) || (d02 != 0);

        if (needsSortObj) {
            uint32_t partition = static_cast<uint32_t>(
                static_cast<int32_t>(reinterpret_cast<const ::kernel::IsysObj*>(objp)->partition));
            int32_t disp = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
                ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition), 0xf0, 0x10))));
            lcObj->sortObj = disp;
            uint8_t* dp = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(disp));
            InitSortObj(reinterpret_cast<SortEntry*>(dp), obj);
            ::manager::GeoDispClass* const dpObj = reinterpret_cast<::manager::GeoDispClass*>(dp);
            dpObj->dispFunc = static_cast<uint32_t>(defpObj->dispFunc);
            dpObj->preDispFunc = static_cast<uint32_t>(defpObj->preDispFunc);
            int32_t clipFn = defpObj->clipFunc;
            dpObj->visibilityFunc = 0;
            dpObj->clipFunc = static_cast<uint32_t>(clipFn);
            dpObj->calcLightFunc = static_cast<uint32_t>(defpObj->calcLightFunc);
        } else {
            lcObj->sortObj = static_cast<int32_t>(0xdeadface);
        }
    }

    {
        int32_t posSlot = static_cast<int32_t>(lcObj->posPtr.addr);
        int32_t quatSlot = static_cast<int32_t>(lcObj->quatPtr.addr);
        std::memcpy(lcObj->parentLocalPos, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(posSlot)),
                    16);                                 // sq v0,112(s1)
        std::memcpy(lcObj->velocity, ::ZeroVector, 16);  // sq v1,48(s1)
        std::memcpy(lcObj->parentLocalQuat, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quatSlot)),
                    16);  // sq v0,96(s1)
    }

    {
        int32_t scaleSrc = defpObj->scalePtr;  // lw v0,52(s7)
        if (scaleSrc != 0)
            std::memcpy(lcObj->scale, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scaleSrc)),
                        16);  // lq v0,0(v0); sq v0,144
        else
            std::memcpy(lcObj->scale, ::All1Vector, 16);
        const float sx = lcObj->scale[0];  // lwc1 f1,144(s1)
        const float sy = lcObj->scale[1];  // lwc1 f0,148(s1)
        const float sz = lcObj->scale[2];  // lwc1 f?,152(s1)
        float maxScale;
        if (sy < sx)
            maxScale = (sz < sx) ? sx : sz;  // c.olt.s f0,f1 TRUE
        else
            maxScale = (sz < sy) ? sy : sz;  // ... FALSE (bc1fl taken)
        lcObj->scale[3] = maxScale;          // swc1 f0,156(s1)
        ::kernel::iosGetScaleInverseVector(  // jal 0x40011990
            &lcObj->invScale[0], &lcObj->scale[0]);

        lcObj->collisionWorkSize = 0;
        lcObj->debugResetFunc = 0;
        lcObj->unused_groupSheetRec = defpObj->groupSheetRec;
        lcObj->collisionActive = 0;
        lcObj->collisionEntry.addr = defpObj->collisionEntry;
        lcObj->collisionWork = 0;
        lcObj->collisionData.addr = 0;  // 0x40275538, the delay slot of iosGetTCount
        (void)::kernel::iosGetTCount();

        const int32_t collEntry = defpObj->collisionEntry;
        if (collEntry != 0) {
            const int32_t collData = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutObjSheetRec>(static_cast<uint32_t>(collEntry))->resource);
            lcObj->collisionData.addr = collData;
            const int32_t collClass = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(static_cast<uint32_t>(collData))
                    ->header20.addr);
            const int32_t lcWord = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lc)));
            // Entry byte +0x0E set: the work comes from the garbage partition, and a full partition
            // leaves the retry script at +0x174 instead.
            const bool garbage =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutObjSheetRec>(static_cast<uint32_t>(collEntry))->garbageWork !=
                0;
            const int32_t collWork =
                InitCollisionWork(static_cast<int32_t>(::kernel::rootPtn), collClass, lcWord, garbage ? 1 : 0);
            ::manager::LayoutClass* const lc2 = GetLayoutClass(objp);
            if (collWork != 0) {
                lc2->collisionWork = collWork;
                lc2->collisionActive = 1;
                lc2->collisionWorkSize = GetCollisionWorkSize(
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(lc2->collisionData.addr)->header20.get());
                EntryObjectManagerCollisionGroup(obj, static_cast<int32_t>(lc2->collisionEntry.addr));
            } else if (garbage) {
                const int32_t retry =
                    createScriptObj(static_cast<int32_t>(::kernel::name_registry::handleOf(
                                        ::kernel::name_registry::fn::manager::retryLayoutCollisionWork)),
                                    obj, static_cast<int32_t>(::kernel::rootPtn), 0x1000, 0, 1, 0, 0);
                lc2->collisionWork =
                    static_cast<int32_t>(static_cast<uint32_t>(retry) | ::manager::kLayoutCollisionWorkPending);
            }
        }
    }

    {
        lcObj->flushed = 0;
        lcObj->hasGeometryPointer = 0;                                        // sw zero,292(s1)
        uint64_t* gp = reinterpret_cast<uint64_t*>(&lcObj->geometryPointer);  // jal 0x402ac7b0
        extern const std::uint32_t InitialGeometryPointer[16];
        std::memcpy(gp, InitialGeometryPointer, 0x40);
        std::uint8_t* const links[2] = {lcObj->parentLink, lcObj->childLinks};
        for (std::uint8_t* const link : links) {
            int32_t* const node = reinterpret_cast<int32_t*>(link);
            node[0] = 0;    // sw zero,0(a0)
            node[1] = 0;    // sw zero,4(a0)
            node[2] = obj;  // sw a1,8(a0)
        }
    }

    {
        int32_t srcGeoPtr = defpObj->geometryPointer;
        if (srcGeoPtr != 0) {
            ::manager::LayoutClass* const objLayout = ::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // jal 0x4026f1a0
            ::manager::LayoutClass* objLayoutP = objLayout;
            int32_t srcGeoObj =
                ::manager::GetGeometryPointerObject(::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                    static_cast<uint32_t>(srcGeoPtr)));  // jal 0x402ac8c8
            int32_t prevGeoObj = ::manager::GetGeometryPointerObject(&objLayoutP->geometryPointer);
            CopyGeometryPointer(&objLayoutP->geometryPointer,
                                ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                    static_cast<uint32_t>(srcGeoPtr)));  // jal 0x402ac6b8
            bool insert = true;
            if (objLayoutP->hasGeometryPointer == 0) {
                objLayoutP->hasGeometryPointer = 1;  // gate ON
            } else if (prevGeoObj == srcGeoObj) {
                insert = false;  // beql s7,s4 -> tail
            } else {
                DeleteTwoWayLink(
                    static_cast<int32_t>(reinterpret_cast<uintptr_t>(objLayout->parentLink)));  // jal 0x402c1328
            }
            if (insert && srcGeoObj != 0) {
                ::manager::LayoutClass* plc = ::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(srcGeoObj)));              // parent lc
                AddTwoWayLinkNext(static_cast<int32_t>(reinterpret_cast<uintptr_t>(plc->childLinks)),  // jal 0x402c1300
                                  static_cast<int32_t>(reinterpret_cast<uintptr_t>(objLayout->parentLink)));
            }
            {
                static const bool s_diag = AOM_DBG_ON(DiagSwordcase);
                static int s_n = 0;
                if (s_diag && s_n < 24) {
                    ++s_n;
                    AOM_DBG_ERR("[attach-s13] obj=0x%08x type=0x%02x geo=0x%08x "
                                "parent(new)=0x%08x parent(old)=0x%08x gate(lc+0x124)=%d "
                                "node={obj=0x%08x sel=0x%08x type=%d}\n",
                                static_cast<unsigned>(obj), type, static_cast<unsigned>(srcGeoPtr),
                                static_cast<unsigned>(srcGeoObj), static_cast<unsigned>(prevGeoObj),
                                objLayoutP->hasGeometryPointer,
                                static_cast<unsigned>(objLayoutP->geometryPointer.object),
                                static_cast<unsigned>(objLayoutP->geometryPointer.parentNodeId),
                                objLayoutP->geometryPointer.state);
                }
            }
        }
        // lc+0x118 link-node init — unconditional (jal 0x402c12f0).
        reinterpret_cast<int32_t&>(lcObj->vColLinks[0]) = 0;
        reinterpret_cast<int32_t&>(lcObj->vColLinks[4]) = 0;
        reinterpret_cast<int32_t&>(lcObj->vColLinks[8]) = obj;
    }

    {
        int32_t posSlot40 = static_cast<int32_t>(lcObj->posPtr.addr);
        int32_t quatSlot80 = static_cast<int32_t>(lcObj->quatPtr.addr);
        std::memcpy(lcObj->rootPos, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(posSlot40)), 16);
        lcObj->billboard = 0;
        std::memcpy(lcObj->rootQuat, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quatSlot80)), 16);
        lcObj->cameraAttachMode = 0;
        // The per-def init callback is a 4-byte PS2 code word called with a0 = obj; it goes
        // through the object code-word map like the lc+0x190 release word beside it.
        int32_t initFn = defpObj->initFunc;
        if (initFn != 0) {
            ::kernel::isysCallObjCodeAddr(static_cast<uint32_t>(initFn), obj);
        }
        lcObj->unused_188 = defpObj->unused_5C;
        lcObj->collisionEnable = 1;
        lcObj->parentFunc = defpObj->parentFunc;
        lcObj->nbNodes = *reinterpret_cast<uint16_t*>(&defpObj->nodeCount);
        const int32_t cwAddr = static_cast<int32_t>(lcObj->geoDynamics.addr);
        if (cwAddr != 0) {
            ::manager::GeoDynamics* cw =
                ::kernel::ps2mem::ps2ptr<::manager::GeoDynamics>(static_cast<uint32_t>(cwAddr));
            cw->unused_8D = 0;
            cw->lastHasGeometryPointer = 0;
            cw->groundVelocityDeltaLen = 0.0f;
            std::memcpy(cw->groundVelocity, ::ZeroVector, 16);
            std::memcpy(cw->lastGroundVelocity, ::ZeroVector, 16);
            std::memcpy(cw->geometryPointPos, ::ZeroPoint, 16);
            std::memcpy(cw->groundVelocityDelta, ::ZeroVector, 16);
            std::memcpy(cw->relativeWind, ::ZeroVector, 16);
            std::memcpy(cw->wind, ::ZeroVector, 16);
            cw->relativeWindSpeed = 0.0f;
            cw->windSpeedAgainstVelocity = 0.0f;
            cw->groundRotSpeed[0] = 0.0f;
            std::memcpy(cw->groundRotAxis, ::XUnitVector, 16);
            cw->warped = 0;
        }
    }

    {
        int32_t paramBlk = static_cast<int32_t>(lcObj->cameraTargetParams.addr);  // lw v1,424(s1)
        if (paramBlk != 0) {
            ::manager::CameraTargetParams* const pb =
                ::kernel::ps2mem::ps2ptr<::manager::CameraTargetParams>(static_cast<uint32_t>(paramBlk));
            pb->cameraPlaceSegment = defpObj->cameraPlaceSegment;
            pb->obstacleAvoidParam = defpObj->obstacleAvoidParam;
            pb->focusSkeleton = defpObj->focusSkeleton;
            pb->cameraEyeDistance = defpObj->cameraEyeDistance;
        }
    }

    lcObj->cameraCondMode = 0;

    if (applyGeometryPointer != 0 && lcObj->hasGeometryPointer != 0) {
        int32_t cwOwn = static_cast<int32_t>(lcObj->geoDynamics.addr);
        if (cwOwn != 0)
            ::kernel::ps2mem::ps2ptr<::manager::GeoDynamics>(static_cast<uint32_t>(cwOwn))->warped =
                0;  // sb zero,140(v1)
        // jal 0x402ac178 GetGeometryPointerQuatPos(sp, lc+0xc0): quat @sp+0, pos @sp+0x10
        // (the type-1 arm samples the parent obj's node in tool coords).
        // (GetGeometryPointerQuatPos is declared at namespace scope at the top of this fragment)
        alignas(16) float samp[8];  // quat @+0, pos @+0x10
        float* const sampQ = samp;
        float* const sampP = samp + 4;
        GetGeometryPointerQuatPos(samp, &lcObj->geometryPointer);
        // *(*(lc+0x134)) = sampled pos (sq v0,0(v1)), then += ZeroVector (vadd.xyz —
        // w untouched).
        float* posQ = reinterpret_cast<float*>(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(lcObj->posPtr.addr))));
        std::memcpy(posQ, sampP, 16);
        posQ[0] += ::ZeroVector[0];
        posQ[1] += ::ZeroVector[1];
        posQ[2] += ::ZeroVector[2];
        float* quatQ = reinterpret_cast<float*>(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(static_cast<int32_t>(lcObj->quatPtr.addr))));
        {
            const float* rq = &lcObj->parentLocalQuat[0];
            vu0::vec4f a = {rq[0], rq[1], rq[2], rq[3]};              // vf12 = lc+0x60
            vu0::vec4f b = {sampQ[0], sampQ[1], sampQ[2], sampQ[3]};  // vf11 = sampled
            vu0::vec4f r = vu0::quat_mul(a, b);
            quatQ[0] = r.x;
            quatQ[1] = r.y;
            quatQ[2] = r.z;
            quatQ[3] = r.w;
        }
        {
            const float x = quatQ[0], y = quatQ[1], z = quatQ[2], w = quatQ[3];
            const float vx = ::ZeroVector[0], vy = ::ZeroVector[1], vz = ::ZeroVector[2];
            float rot[3];
            rot[0] = (1.0f - 2.0f * (y * y + z * z)) * vx + 2.0f * (x * y - w * z) * vy + 2.0f * (x * z + w * y) * vz;
            rot[1] = 2.0f * (x * y + w * z) * vx + (1.0f - 2.0f * (x * x + z * z)) * vy + 2.0f * (y * z - w * x) * vz;
            rot[2] = 2.0f * (x * z - w * y) * vx + 2.0f * (y * z + w * x) * vy + (1.0f - 2.0f * (x * x + y * y)) * vz;
            posQ[0] += rot[0];
            posQ[1] += rot[1];
            posQ[2] += rot[2];  // vadd.xyz
        }
        // Moved-flag propagation (0x400be134-be198): if the PARENT has a cloth-env work
        // whose moved flag (+0x8c) is set, copy *(lc+0x134) -> *(lc+0x138) (prev-pos
        // quad) and raise our own env's moved flag.
        int32_t pObj = ::manager::GetGeometryPointerObject(&lcObj->geometryPointer);  // jal 0x402ac8c8
        bool a1flag = false;                                                          // daddu a1,zero
        if (pObj != 0) {
            ::manager::LayoutClass* plc = ::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(pObj)));  // jal 0x4026f1a0
            if (plc != 0) {
                int32_t pcw = static_cast<int32_t>(plc->geoDynamics.addr);
                if (pcw != 0 &&
                    ::kernel::ps2mem::ps2ptr<::manager::GeoDynamics>(static_cast<uint32_t>(pcw))->warped != 0) {
                    a1flag = true;  // addiu a1,zero,1
                    std::memcpy(::kernel::ps2mem::ps2ptr<uint8_t>(
                                    static_cast<uint32_t>(static_cast<int32_t>(lcObj->prevPosPtr.addr))),
                                ::kernel::ps2mem::ps2ptr<uint8_t>(
                                    static_cast<uint32_t>(static_cast<int32_t>(lcObj->posPtr.addr))),
                                16);
                }
            }
        }
        if (a1flag) {
            int32_t cw2 = static_cast<int32_t>(lcObj->geoDynamics.addr);
            if (cw2 != 0)
                ::kernel::ps2mem::ps2ptr<::manager::GeoDynamics>(static_cast<uint32_t>(cw2))->warped =
                    1;  // sb v0,140(v1)
        }
        {
            static const bool s_diag = AOM_DBG_ON(DiagSwordcase);
            static int s_n = 0;
            if (s_diag && s_n < 24) {
                ++s_n;
                AOM_DBG_ERR("[attach-s20] obj=0x%08x pose-snap: parent=0x%08x "
                            "sampP=(%.3f,%.3f,%.3f) sampQ=(%.3f,%.3f,%.3f,%.3f) -> pos-slot=(%.3f,"
                            "%.3f,%.3f) quat-slot=(%.3f,%.3f,%.3f,%.3f)\n",
                            static_cast<unsigned>(obj), static_cast<unsigned>(pObj), sampP[0], sampP[1], sampP[2],
                            sampQ[0], sampQ[1], sampQ[2], sampQ[3], posQ[0], posQ[1], posQ[2], quatQ[0], quatQ[1],
                            quatQ[2], quatQ[3]);
            }
        }
    }

    {
        {
            const int32_t lcPs2 = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lc)));
            // #1: create-time ULCSG(lc, 0.0) — builds lc+0x158[0] (bit-1) then lc+0x15c[0]
            //     (bit-2) from the anchor for the flags=7 LWS controllers.
            UpdateLayoutClassSimpleGeometry(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lcPs2)), 0.0f);
            // *(*(lc+0x138)) = *(*(lc+0x134))  (16-byte pos quad through the slot pointers).
            {
                int32_t posSlot = static_cast<int32_t>(lcObj->posPtr.addr);
                int32_t prevSlot = static_cast<int32_t>(lcObj->prevPosPtr.addr);
                if (posSlot != 0 && prevSlot != 0)
                    std::memcpy(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(prevSlot)),
                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(posSlot)), 16);
            }
            // *(lc+0xb0) = *(lc+0xa0)  (delay-slot store — unconditional in the binary).
            std::memcpy(lcObj->prevInvScale, lcObj->invScale, 16);
            if ((lcObj->matrixFlags & ::manager::kLayoutNodePastInverse) != 0) {
                char* cmmDst = reinterpret_cast<char*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                    static_cast<uint32_t>(static_cast<int32_t>(lcObj->nodeMatrices20.addr))));  // lw a0,360(s1)
                const char* cmmSrc = reinterpret_cast<const char*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                    static_cast<uint32_t>(static_cast<int32_t>(lcObj->nodeMatrices10.addr))));  // lw a1,356(s1)
                int cmmCount = lcObj->nbNodes;                                                  // lh a2,436(s1)
                CopyMultiMatrix(cmmDst, cmmSrc, cmmCount);                                      // jal 0x402acdd0
            }
            // #2: create-time ULCSG(lc, 0.0) again (0x400be1e4).
            UpdateLayoutClassSimpleGeometry(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lcPs2)), 0.0f);
            {
                static const bool s_diag = AOM_DBG_ON(DiagSwordcase);
                static int s_n = 0;
                if (s_diag && s_n < 24 && (type == 0x0d || type == 9 || type == 0x16)) {
                    ++s_n;
                    int32_t m15c = static_cast<int32_t>(lcObj->nodeMatrices4.addr);
                    const float* m = (m15c != 0) ? reinterpret_cast<const float*>(
                                                       ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(m15c)))
                                                 : nullptr;
                    AOM_DBG_ERR("[create-ulcsg] obj=0x%08x type=0x%02x lc+0x124=%d "
                                "flags(lc+0x1bc)=0x%02x m158=0x%08x m15c=0x%08x m15c[0].row3=(%.4f,%.4f,%.4f)\n",
                                static_cast<unsigned>(obj), type, lcObj->hasGeometryPointer, lcObj->matrixFlags,
                                static_cast<unsigned>(static_cast<int32_t>(lcObj->nodeMatrices2.addr)),
                                static_cast<unsigned>(m15c), m ? m[12] : 0.0f, m ? m[13] : 0.0f, m ? m[14] : 0.0f);
                }
            }
        }
    }

    {
        lcObj->clothDefs.addr = 0;
        const int32_t modelEntry = static_cast<int32_t>(defpObj->clothModel.addr);
        if (modelEntry != 0) {
            const int32_t modelData = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutObjSheetRec>(static_cast<uint32_t>(modelEntry))->resource);
            // lc+0x180 = the cloth def table (0x34-byte entries, negative-int16 term).
            lcObj->clothDefs.addr = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(modelData))->entry);
            if (static_cast<int32_t>(lcObj->aliasTarget.addr) != 0) {
                if (static_cast<int32_t>(lcObj->clothDefs.addr) != 0) {
                    int32_t aliasTarget = static_cast<int32_t>(lcObj->aliasTarget.addr);
                    // layoutClassOf(aliasTarget): the binary inlines the type switch a third
                    // time; GetLayoutClass (0x4026f1a0) IS that switch as a
                    // callable, and is already this function's spelling for it in Section 13.
                    ::manager::LayoutClass* plc = ::manager::GetLayoutClass(
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(aliasTarget)));
                    ::manager::GeoDynamics* ownEnv = lcObj->geoDynamics.get();
                    int32_t parentEnv = (plc != 0) ? static_cast<int32_t>(plc->geoDynamics.addr) : 0;
                    if (parentEnv != 0) {
                        ::manager::GeoDynamics* pe =
                            ::kernel::ps2mem::ps2ptr<::manager::GeoDynamics>(static_cast<uint32_t>(parentEnv));
                        ownEnv->relativeWindSpeed = pe->relativeWindSpeed;                // lwc1/swc1 128
                        ownEnv->windSpeedAgainstVelocity = pe->windSpeedAgainstVelocity;  // lwc1/swc1 132
                        std::memcpy(ownEnv->relativeWind, pe->relativeWind, 16);          // lq/sq 96
                        std::memcpy(ownEnv->wind, pe->wind, 16);                          // lq/sq 112
                    } else {
                        ownEnv->relativeWindSpeed = 0.0f;
                        ownEnv->windSpeedAgainstVelocity = 0.0f;
                        std::memcpy(ownEnv->relativeWind, ::ZeroVector, 16);
                        std::memcpy(ownEnv->wind, ::ZeroVector, 16);
                    }
                }
            }
            lcObj->clothWork.addr =
                InitClothWork(static_cast<int32_t>(reinterpret_cast<const ::kernel::IsysObj*>(objp)->partition), obj,
                              static_cast<int32_t>(defpObj->clothModel.addr));
            if (AOM_DBG_ON(DiagCloth)) {
                static int s_ct = 0;
                if (s_ct < 40) {
                    ++s_ct;
                    AOM_DBG_ERR("[cloth-create] obj=0x%08x type=0x%02x modelData=0x%08x "
                                "clothDefTbl(lc+0x180)=0x%08x cfg(def+0x0c)=0x%08x work(lc+0x178)=0x%08x\n",
                                static_cast<unsigned>(obj), type, static_cast<unsigned>(modelData),
                                static_cast<unsigned>(static_cast<int32_t>(lcObj->clothDefs.addr)),
                                static_cast<unsigned>(static_cast<int32_t>(defpObj->clothModel.addr)),
                                static_cast<unsigned>(static_cast<int32_t>(lcObj->clothWork.addr)));
                }
            }
        }
    }

    lcObj->ownerObj.addr = defpObj->ownerObj;
    lcObj->immediateFlushed = 0;
    lcObj->saveGeoFunc = defpObj->saveGeoFunc;
    lcObj->debugMoveMode = 0;
}

// Exact port of InitAliasLayoutObj (RETAIL MANAGER 0x40276050)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026E6B8 -- cloth children and the group adds follow the init; setup/material offsets
// UPGRADED: mods -- InitAliasLayoutObj is hookable
inline int32_t InitAliasLayoutObj(int64_t obj, int64_t params, int64_t alias) {
    AOM_MOD_HOOK(InitAliasLayoutObj, obj, params, alias);
    // --- targetLc: resolve the alias TARGET's layout class (switch on *(alias+8)) ----------
    int32_t aliasObj = static_cast<int32_t>(alias);
    ::manager::LayoutClass* targetLc = nullptr;
    switch (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(aliasObj))->type) {
    case ::kernel::kScriptCharObj:
    case ::kernel::kScriptAnimationObj:
    case ::kernel::kScriptLwsOrientObj:
        targetLc = &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(aliasObj))
                        ->scriptCharacter20.character70.layout;
        break;
    case ::kernel::kLayoutObj:
        targetLc = &::kernel::ps2mem::ps2ptr<::manager::LayoutObj>(static_cast<uint32_t>(aliasObj))->layout20;
        break;
    case ::kernel::kScriptLayoutObj:
        targetLc = &::manager::GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(aliasObj)))
                        ->layout70;
        break;
    case ::kernel::kSCameraObj:
        targetLc = ::manager::get_camera_obj_layout_class(
            ::manager::dynamic_cast_to_camera_obj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(aliasObj))));
        break;
    case ::kernel::kLightObj:
        targetLc = ::manager::GetLightClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(aliasObj)));
        break;
    default:
        targetLc = nullptr;
        break;
    }
    if (targetLc == nullptr)
        return 0;  // binary: `if (targetLc != 0)` gate — else return 0

    // --- lc: resolve the NEW obj's layout class (switch on *(obj+8)) -----------------
    int32_t iObj = static_cast<int32_t>(obj);
    ::manager::LayoutClass* lc = nullptr;
    switch (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(iObj))->type) {
    case ::kernel::kScriptCharObj:
    case ::kernel::kScriptAnimationObj:
    case ::kernel::kScriptLwsOrientObj:
        lc = &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(iObj))
                  ->scriptCharacter20.character70.layout;
        break;
    case ::kernel::kLayoutObj:
        lc = &::kernel::ps2mem::ps2ptr<::manager::LayoutObj>(static_cast<uint32_t>(iObj))->layout20;
        break;
    case ::kernel::kScriptLayoutObj:
        lc = reinterpret_cast<::manager::LayoutClass*>(reinterpret_cast<uint8_t*>(
            &::manager::GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(iObj)))
                 ->layout70));
        break;
    case ::kernel::kSCameraObj:
        lc = ::manager::get_camera_obj_layout_class(
            ::manager::dynamic_cast_to_camera_obj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(iObj))));
        break;
    case ::kernel::kLightObj:
        lc = ::manager::GetLightClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(iObj)));
        break;
    // 0xc/0xe/0xf/0x10/0x12/0x14/0x15 -> lc = 0 in the binary (would fault on host).
    default:
        return 0;
    }

    // Initial slot-pointer stores (lc words 0x4d/0x4e/0x4f = targetLc+0x10/0x20/0x50). These are
    // immediately overwritten below by the target's OWN slot-pointer VALUES; reproduced
    // verbatim (dead stores in the binary) for byte-faithfulness.
    const ::manager::LayoutClass* const target = targetLc;
    lc->posPtr.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&targetLc->pos));
    lc->prevPosPtr.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&targetLc->prevPos));
    lc->quatPtr.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&targetLc->quat));
    lc->aliasTarget.addr = aliasObj;  // alias target obj
    lc->matrixFlags = 0;
    // Share the target's transform-vector slot pointers + matrix/skeleton array pointers.
    lc->prevPosPtr.addr = target->prevPosPtr.addr;
    lc->posPtr.addr = target->posPtr.addr;
    lc->quatPtr.addr = target->quatPtr.addr;
    lc->nodeQuats.addr = target->nodeQuats.addr;
    lc->nodeMatrices2.addr = target->nodeMatrices2.addr;
    lc->nodeMatrices4.addr = target->nodeMatrices4.addr;
    lc->nodeMatrices10.addr = target->nodeMatrices10.addr;
    lc->nodeMatrices20.addr = target->nodeMatrices20.addr;
    lc->nodeMatrices8.addr = target->nodeMatrices8.addr;
    lc->nodeMatrices40.addr = target->nodeMatrices40.addr;
    lc->nodeMatrices80.addr = target->nodeMatrices80.addr;

    // Raw position lc+0x00 from *(params+0x28) target; default = KERNEL rodata 0x40033080
    // (identical source + host-1:1 read as the sibling InitLayoutObj port, line ~6918).
    // ZeroPoint = (0,0,0,1), TRUE slot 0x40033070; reloc-trap fix (H(0x40033080) reads All1, wrong slot), see op1-camera-up-reloc-trap
    const ::manager::LayoutObjCreateParam* const paramsObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutObjCreateParam>(static_cast<uint32_t>(params));
    int32_t posAddr = paramsObj->basePosPtr;
    std::memcpy(lc->basePos,
                posAddr ? ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(posAddr))
                        : ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cell::kernel::ZeroPoint)),
                16);

    initLayoutCollisionWork(static_cast<int32_t>(obj), static_cast<int32_t>(params), 0);
    CreateClothChildLayoutObj(static_cast<int32_t>(obj), static_cast<int32_t>(paramsObj->clothModel.addr), 0);
    {
        ::manager::LayoutClass* const lc2 =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(iObj)))));
        if (static_cast<int32_t>(lc2->dispBlock.addr) != 0) {
            ::kernel::isysAddGroupWithLinkParam(
                iObj, static_cast<int32_t>(reinterpret_cast<uintptr_t>(::manager::GetLayoutDispObjGroup())), 0, 0);
        }
        ::kernel::isysAddGroupWithLinkParam(
            iObj, static_cast<int32_t>(reinterpret_cast<uintptr_t>(::manager::GetLayoutObjGroup())), 0, 0);
    }

    int32_t matBlock = static_cast<int32_t>(lc->dispBlock.addr);
    if (matBlock != 0) {
        extern int16_t& layoutSeqNo;
        reinterpret_cast<int16_t*>(
            &::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(matBlock))->dispFlags)[1] =
            layoutSeqNo;
        layoutSeqNo = static_cast<int16_t>(layoutSeqNo + 1);
    }
    return 1;
}

// Exact port of SetLayoutObjCollisionEnableFlag (PREVIEW MANAGER 0x40270790):
// UPGRADED: mods -- SetLayoutObjCollisionEnableFlag is hookable
//   Type dispatch on obj[8]-9, resolves to layout class, then:
//   if (*(layoutClass + 0x174) != 0) *(byte*)(layoutClass + 0x1BB) = flag;
inline void SetLayoutObjCollisionEnableFlag(int32_t obj, int flag) {
    AOM_MOD_HOOK(SetLayoutObjCollisionEnableFlag, obj, flag);
    if (!obj)
        return;
    ::manager::LayoutClass* lc = GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (!lc)
        return;
    if (static_cast<int32_t>(lc->collisionWork) != 0) {
        lc->collisionActive = static_cast<int8_t>(flag);
    }
}

void GetGeometryPointerQuatPos(float* out, ::manager::GeometryPointer* geo);

inline void SetGeometryPointerGlobalState(::manager::GeometryPointer* dst, const uint32_t* quat, const uint32_t* pos);
// Exact port of UnparentLayoutObj (PREVIEW MANAGER 0x4026D230)
// UPGRADED: mods -- UnparentLayoutObj is hookable
inline int32_t UnparentLayoutObj(int32_t obj, int32_t posOffsetWorld, int32_t posOffsetLocal) {
    AOM_MOD_HOOK(UnparentLayoutObj, obj, posOffsetWorld, posOffsetLocal);
    // (GetGeometryPointerQuatPos, 0x402ac178, is declared at namespace scope at the top of this
    //  fragment -- a block-scope `extern` would not force its inline definition's COMDAT)

    ::manager::LayoutClass* const lc =
        GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 400bd24c jal 0x4026f1a0
    if (lc->hasGeometryPointer == 0) {                                                  // 400bd258/5c
        return 0;                                                                       // 400bd260 delay slot v0 = 0
    }
    const int32_t owner = static_cast<int32_t>(lc->geoDynamics.addr);  // 400bd264
    if (owner != 0) {
        ::kernel::ps2mem::ps2ptr<::manager::GeoDynamics>(static_cast<uint32_t>(owner))->warped =
            0;  // 400bd270 sb zero,140(v0)
    }
    const int32_t gate = lc->hasGeometryPointer;                  // 400bd274 -- RELOADED
    ::manager::GeometryPointer* const gp = &lc->geometryPointer;  // 400bd27c s3 (delay slot)

    if (gate != 0) {
        alignas(16) float samp[8];
        GetGeometryPointerQuatPos(samp, gp);

        const int32_t posCell = static_cast<int32_t>(lc->posPtr.addr);
        std::memcpy(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(posCell)), &samp[4], 16);

        if (posOffsetWorld != 0) {                                    // 400bd294
            const int32_t p = static_cast<int32_t>(lc->posPtr.addr);  // 400bd29c (reloaded)
            vu0::vec4f vf5 = vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(p)));  // 400bd2a0
            vu0::vec4f vf6 =
                vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(posOffsetWorld)));  // 400bd2a4
            vf5 = vu0::vadd_xyz(vf5, vf6);                                                 // 400bd2a8 vadd.xyz (W kept)
            vu0::store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(p)), vf5);  // 400bd2ac
        }

        // --- 400bd2b0..400bd2e8: quaternion product, sampled * local -----------------
        const int32_t quatCell = static_cast<int32_t>(lc->quatPtr.addr);  // 400bd2b0
        vu0::vec4f vf11 = vu0::load(&samp[0]);                            // 400bd2b8 lqc2 vf11,0(sp)
        vu0::vec4f vf12 = vu0::load(lc->parentLocalQuat);                 // 400bd2bc lqc2 vf12,0(v0)
        {
            vu0::vec4f vf13 = vu0::quat_mul(vf12, vf11);
            vu0::store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(quatCell)),
                       vf13);  // 400bd2e8 sqc2 vf13,0(v1)
        }

        if (posOffsetLocal != 0) {                                     // 400bd2ec
            alignas(16) float rotated[4];                              // sp+0x20 (v1 @400bd2f0)
            const int32_t q = static_cast<int32_t>(lc->quatPtr.addr);  // 400bd2f4
            vu0::vec4f vf8 = vu0::load(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(posOffsetLocal)));  // 400bd2f8 lqc2 vf8,0(s2)
            // 400bd2fc vaddbc.xyz.w vf12,vf0,vf0 -- dest .xyz only, so vf12.w keeps the
            // lc+0x60 quaternion's W.  It is never read again below (every consumer of
            // vf12 is .xyz-masked), so the surviving lane is unobservable.
            vf12.x = vu0::VF00.x + vu0::VF00.w;
            vf12.y = vu0::VF00.y + vu0::VF00.w;
            vf12.z = vu0::VF00.z + vu0::VF00.w;
            vf11 = vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(q)));  // 400bd300 lqc2 vf11,0(v0)
            // 400bd304/08/0c vmr32.w vfN,vf0 -- dest .w only: vmr32(vf0).w == vf0.x == 0.
            vu0::vec4f vf14{}, vf15{}, vf16{}, vf17{};
            vf14.w = vu0::vmr32(vu0::VF00).w;
            vf15.w = vu0::vmr32(vu0::VF00).w;
            vf16.w = vu0::vmr32(vu0::VF00).w;

            vu0::vec4f acc = vu0::vopmula(vf11, vf12);  // 400bd310
            {  // 400bd314 vmadd.xyz vf11,vf0,vf0 -- dest .xyz, vf11.w (= q.w) survives
                vu0::vec4f t = vu0::vmadd(acc, vu0::VF00, vu0::VF00);
                vf11.x = t.x;
                vf11.y = t.y;
                vf11.z = t.z;
            }
            vu0::vec4f vf10 = vu0::vmadd(acc, vf11, vf12);  // 400bd318 (ACC unchanged)
            vu0::vec4f vf13 = vu0::vmul(vf11, vf10);        // 400bd31c vmul.xyz
            acc = vu0::vopmula(vf11, vf10);                 // 400bd320
            vf15 = vu0::vmaddbc_w(acc, vf10, vf11);         // 400bd324 vmaddbc.xyz.w
            vf15.w = 0.0f;                                  //   (dest .xyz: W stays 0)
            vf16 = vu0::vmsubbc_w(acc, vf10, vf11);         // 400bd328 vmsubbc.xyz.w
            vf16.w = 0.0f;
            acc = vu0::vopmula(vf13, vf12);      // 400bd32c
            vf17 = vu0::vmadd(acc, vf13, vf12);  // 400bd330 vmadd.xyz
            acc = vu0::vopmula(vf15, vf12);      // 400bd334
            {                                    // 400bd338 vmadd.xyz vf15,vf0,vf0
                vu0::vec4f t = vu0::vmadd(acc, vu0::VF00, vu0::VF00);
                vf15.x = t.x;
                vf15.y = t.y;
                vf15.z = t.z;
            }
            {  // 400bd33c vsub.xyz vf14,vf12,vf17 -- vf14.w stays 0
                vf14.x = vf12.x - vf17.x;
                vf14.y = vf12.y - vf17.y;
                vf14.z = vf12.z - vf17.z;
            }
            vf17 = vu0::vmove_yz(vf17, vf14);  // 400bd340 vmove.yz vf17,vf14
            vf14 = vu0::vmove_y(vf14, vf16);   // 400bd344
            vf16 = vu0::vmove_y(vf16, vf15);   // 400bd348
            vf15 = vu0::vmove_y(vf15, vf17);   // 400bd34c
            vf14 = vu0::vmove_z(vf14, vf15);   // 400bd350
            vf15 = vu0::vmove_z(vf15, vf16);   // 400bd354
            vf16 = vu0::vmove_z(vf16, vf17);   // 400bd358

            acc = vu0::vmulabc_x(vf14, vf8);             // 400bd35c vmulabc.xyzw.x
            acc = vu0::vmaddabc_y(acc, vf15, vf8);       // 400bd360
            acc = vu0::vmaddabc_z(acc, vf16, vf8);       // 400bd364
            vf10 = vu0::vmaddbc_w(acc, vu0::VF00, vf8);  // 400bd368 (full xyzw dest)
            vu0::store(rotated, vf10);                   // 400bd36c sqc2 vf10,0(v1)

            // 400bd370..400bd384: add the rotated offset into the global position cell.
            const int32_t p = static_cast<int32_t>(lc->posPtr.addr);                                  // 400bd370
            vu0::vec4f vf5 = vu0::load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(p)));  // 400bd378
            vu0::vec4f vf6 = vu0::load(rotated);                                                      // 400bd37c
            vf5 = vu0::vadd_xyz(vf5, vf6);                                                 // 400bd380 vadd.xyz
            vu0::store(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(p)), vf5);  // 400bd384
        }

        bool restoreFlag = false;                                           // 400bd394 a1 = 0
        const int32_t parentObj = ::manager::GetGeometryPointerObject(gp);  // 400bd388
        if (parentObj != 0) {                                               // 400bd390
            ::manager::LayoutClass* const plc =
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj)));  // 400bd398
            // 400bd3a4 a1 = 0 (delay slot, always runs)
            if (plc != 0) {                                                          // 400bd3a0
                const int32_t powner = static_cast<int32_t>(plc->geoDynamics.addr);  // 400bd3a8
                if (powner != 0) {                                                   // 400bd3ac
                    const int8_t flag = ::kernel::ps2mem::ps2ptr<::manager::GeoDynamics>(static_cast<uint32_t>(powner))
                                            ->warped;  // 400bd3b4 lb
                    restoreFlag = true;                // 400bd3bc a1 = 1
                    if (flag != 0) {                   // 400bd3b8
                        // 400bd3c0..d0: lq *(lc+0x134) -> sq *(lc+0x138)
                        std::memcpy(::kernel::ps2mem::ps2ptr<uint8_t>(
                                        static_cast<uint32_t>(static_cast<int32_t>(lc->prevPosPtr.addr))),
                                    ::kernel::ps2mem::ps2ptr<uint8_t>(
                                        static_cast<uint32_t>(static_cast<int32_t>(lc->posPtr.addr))),
                                    16);
                    } else {
                        restoreFlag = false;  // 400bd3d8 a1 = 0
                    }
                }
            }
        }
        if (restoreFlag) {                                                 // 400bd3dc
            const int32_t q = static_cast<int32_t>(lc->geoDynamics.addr);  // 400bd3e4
            if (q != 0) {                                                  // 400bd3e8
                ::kernel::ps2mem::ps2ptr<::manager::GeoDynamics>(static_cast<uint32_t>(q))->warped =
                    1;  // 400bd3f4 (v0 = 1 @400bd3ec)
            }
        }
    }

    SetGeometryPointerGlobalState(
        gp,  // 400bd400
        ::kernel::ps2mem::ps2ptr<const uint32_t>(
            static_cast<std::uint32_t>(cell::kernel::IdentityQuaternion)),                               // 400bd404
        ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(cell::kernel::ZeroPoint)));  // 400bd40c
    lc->hasGeometryPointer = 0;                                                           // 400bd410 sw zero,292(s0)
    DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(lc->parentLink)));  // 400bd414 jal 0x402c1328
    return 1;                                                                             // 400bd41c
}
