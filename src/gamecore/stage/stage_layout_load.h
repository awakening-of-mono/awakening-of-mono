#pragma once
#include <cstdint>
#include <cstring>
#include "../../manager/geometry/layout_class_struct.h"
#include "../gamecore_cells_scalar.h"
#include "stage_layout_struct.h"

namespace kernel::platform {
inline void sceneryFadeArm();  // settings_backend.h
}  // namespace kernel::platform

inline void setTreeId(uint32_t treeId);    // gamecore/fade/fade.h, 0x40112548
inline void resetTreeId(uint32_t treeId);  // gamecore/fade/fade.h, 0x40112560

namespace gamecore {

inline std::int32_t gStatGObjDispChk(int32_t obj);  // gamecore/gamestat/game_mode.h, 0x40116C20

// Exact port of loadStageObjectVisible (RETAIL GAMECORE 0x401265D0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40122AD8 -- init info offsets; backStageGobjCheckEntry(obj, 0); the loadObj block has no float at +0x24
// UPGRADED: scenery_fade -- an element created on the field in play (no reload, not paused, screen not faded) arms the fade-in
// UPGRADED: mods -- loadStageObjectVisible is hookable
// The vectors live in the ps2mem arena because InitLayoutObj derefs 32-bit pointers.
uint32_t loadStageObjectVisible(uint32_t pool, uint32_t element, uint32_t pos, uint32_t dependencyPass,
                                uint32_t visFlag) {
    AOM_MOD_HOOK(loadStageObjectVisible, pool, element, pos, dependencyPass, visFlag);
    extern int DldSysUndefSymbol;
    const int32_t sentinel = DldSysUndefSymbol;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t s2 = element;  // element record (stride 0x4c)
    StageLayout* const el = ps2ptr<StageLayout>(s2);
    const uint32_t gameObjRefAddr = s2 + offsetof(StageLayout, gameObjectRef);  // object packed-ref ptr

    // [AOM_DIAG_LOADELEM] logs each gate decision for the first 24 calls.
    static const bool s_ldDiag = AOM_DBG_ON(DiagLoadelem);
    static int s_ldN = 0;
    const bool ldLog = s_ldDiag && (s_ldN++ < 24);

    // Gate A: require *(decode(element+4)+8) == _GameObject.
    uint32_t a1objAddr = 0;
    {
        const uint32_t ref = gameObjRefAddr;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(sentinel))
            a1objAddr = base;
    }
    const int32_t a1obj = static_cast<int32_t>(a1objAddr);
    const int32_t a1cls = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(a1objAddr)->type.addr);  // no null test
    int32_t gameObjVal = loadObjClassValue("_GameObject");
    if (ldLog)
        SDL_Log("[load-elem] elem=0x%08x a3=%u a1obj=0x%08x a1cls=0x%08x (need 0x%08x) elem0=0x%08x", s2,
                dependencyPass, static_cast<uint32_t>(a1obj), static_cast<uint32_t>(a1cls),
                static_cast<uint32_t>(gameObjVal), el->loadEnable);
    if (a1cls != gameObjVal)
        return 0;  // bne

    uint32_t gameObjAddr = 0;
    {
        const uint32_t ref = gameObjRefAddr;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(sentinel))
            gameObjAddr = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs;
    }
    const int32_t gameObj = static_cast<int32_t>(gameObjAddr);

    uint32_t obj12u = 0;
    {
        const uint32_t ref = s2 + offsetof(StageLayout, dependencyRef);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(sentinel))
            obj12u = base;
    }
    const int32_t obj12 = static_cast<int32_t>(obj12u);
    const int32_t v1_geo = obj12 ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(obj12u)->dataAdrs) : 0;
    int32_t s1geo = v1_geo ? static_cast<int32_t>(ps2ptr<GameObject>(static_cast<uint32_t>(v1_geo))->loadedObj) : 0;
    el->loadedObj = 0;  // clear +0x48 flag
    if (ldLog)
        SDL_Log("[load-elem] elem=0x%08x dep: obj12=0x%08x v1_geo=0x%08x s1geo=0x%08x -> %s", s2,
                static_cast<uint32_t>(obj12), static_cast<uint32_t>(v1_geo), static_cast<uint32_t>(s1geo),
                (v1_geo != 0 && s1geo == 0)            ? "RETURN1 dep-not-resident"
                : (dependencyPass == 0 && v1_geo != 0) ? "REJECT pass1-has-dep"
                : (dependencyPass != 0 && v1_geo == 0) ? "REJECT pass2-no-dep"
                                                       : "mode-gate pass");
    if (v1_geo != 0 && s1geo == 0)
        return 1;  // v0=1 (not yet resident)

    if (dependencyPass == 0) {
        if (v1_geo != 0)
            return 0;
    } else {
        if (v1_geo == 0)
            return 0;
    }

    uint32_t gobjStatAddr = 0;
    {
        const uint32_t ref = gameObjAddr + offsetof(GameObject, gobjStatRef);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(sentinel))
            gobjStatAddr = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const int32_t gobjStat = static_cast<int32_t>(gobjStatAddr);

    bool s0cont = false;
    if (gobjStat == 0)
        s0cont = true;
    else if (gStatGObjDispChk(gobjStat) != 0)
        s0cont = true;
    if (ldLog)
        SDL_Log("[load-elem] elem=0x%08x obj12=0x%08x v1_geo=0x%08x s1geo=0x%08x s5=0x%08x s4=0x%08x "
                "s0cont=%d -> %s",
                s2, static_cast<uint32_t>(obj12), static_cast<uint32_t>(v1_geo), static_cast<uint32_t>(s1geo),
                static_cast<uint32_t>(gameObj), static_cast<uint32_t>(gobjStat), s0cont ? 1 : 0,
                (el->loadEnable == 0) ? "REJECT elem0==0"
                : (!s0cont)           ? "REJECT dispChk"
                                      : "proceed to create");
    if (el->loadEnable == 0)
        return 0;  // *(element+0)==0 -> v0=0
    if (!s0cont)
        return 0;

    // s7: the geometry-pointer buffer is a persistent ps2mem partition so its 32-bit address round-trips.
    uint32_t geoPtrBuf = 0;
    if (s1geo != 0) {
        static thread_local std::uintptr_t s_geoScr = ::kernel::ps2mem::createPartition(0x40, 0x10);
        const uint32_t geoPs2 = static_cast<uint32_t>(s_geoScr & 0xffffffffu);
        getStageLayoutGeometryPointer(geoPs2, static_cast<uint32_t>(s1geo),
                                      s2 + offsetof(StageLayout, parentAttachRef));
        geoPtrBuf = geoPs2;
    }

    // With a backStage entry the record becomes sp+128 whatever
    // backStageGobjLoad returns (the merge is both the branch target and the fall-through).
    static thread_local const std::uintptr_t s_bsRec = ::kernel::ps2mem::createPartition(0x4C, 0x10);
    int32_t s1rec = static_cast<int32_t>(s2);
    if (backStageGobjCheckEntry(static_cast<int32_t>(gameObj), 0)) {
        void* const rec = reinterpret_cast<void*>(s_bsRec);
        if (backStageGobjLoad(rec, static_cast<int32_t>(gameObj),
                              ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(s2))) != 0) {
            StageLayout* const r = reinterpret_cast<StageLayout*>(s_bsRec);
            const float* const posIn = ps2ptr<float>(pos);
            r->posX += posIn[0];  // add.s
            r->posY -= posIn[1];  // sub.s
            r->posZ += posIn[2];  // add.s
        }
        s1rec = static_cast<int32_t>(static_cast<uint32_t>(s_bsRec));
    }

    const StageLayout* const rec1 = ps2ptr<StageLayout>(static_cast<uint32_t>(s1rec));

    static thread_local std::uintptr_t s_posScr = ::kernel::ps2mem::createPartition(0x10, 0x10);
    static thread_local std::uintptr_t s_quatScr = ::kernel::ps2mem::createPartition(0x10, 0x10);
    static thread_local std::uintptr_t s_sclScr = ::kernel::ps2mem::createPartition(0x10, 0x10);
    // The arena sits above writeRegion's EE window, so the partitions are written via their host pointer (== the 32-bit address).
    const uint32_t posPs2 = static_cast<uint32_t>(s_posScr & 0xffffffffu);
    const uint32_t quatPs2 = static_cast<uint32_t>(s_quatScr & 0xffffffffu);
    const uint32_t sclPs2 = static_cast<uint32_t>(s_sclScr & 0xffffffffu);
    const float posV[4] = {-rec1->posX, rec1->posY, -rec1->posZ, 1.0f};
    std::memcpy(reinterpret_cast<void*>(s_posScr), posV, 16);
    float quatV[4];
    ::kernel::GetQuaternionByDegEulerYXZ(quatV, rec1->rotXDeg, -rec1->rotYDeg, rec1->rotZDeg);
    std::memcpy(reinterpret_cast<void*>(s_quatScr), quatV, 16);
    const float sclV[4] = {rec1->scaleX, rec1->scaleY, rec1->scaleZ, 1.0f};
    std::memcpy(reinterpret_cast<void*>(s_sclScr), sclV, 16);

    // arg block: words [0..3]/[8] are 32-bit ps2 addresses InitLayoutObj derefs.
    uint32_t block[15] = {0};
    block[0] = pos;                    // +0x00 base ptr (driver ps2 addr) -> InitLayoutObj lc+0x00
    block[1] = posPs2;                 // +0x04 &pos{-recX,recY,-recZ,1}   -> lc+0x10 offset (+= base)
    block[2] = quatPs2;                // +0x08 &quat                       -> lc+0x50
    block[3] = sclPs2;                 // +0x0c &scale{sx,sy,sz,1}          -> column scale
    block[4] = rec1->useCameraTarget;  // +0x10 *(rec+8)
    uint32_t block5 = 0;
    {
        const uint32_t ref = s2 + offsetof(StageLayout, focusSkeletonRef);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(sentinel))
            block5 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                     tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    block[5] = block5;
    block[6] = reinterpret_cast<const uint32_t&>(rec1->cameraEyeDistance);  // +0x18 *(rec+0x40)
    block[7] = rec1->unused_44;                                             // +0x1c *(rec+0x44)
    block[8] = geoPtrBuf;                                                   // +0x20 geometry ptr (0 first-pass)
    uint32_t block10 = 0;
    {
        const uint32_t ref = gameObjRefAddr;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(sentinel))
            block10 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    block[9] = block10;
    block[10] = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::backStageGobjSave);
    block[11] = 1;
    block[12] = rec1->initialMotionStartTime;

    // `lh a0,12(s5)`: s5 is not null-tested, so a page-0 read when unresolved.
    {
        const int16_t treeId = ps2ptr<GameObject>(gameObjAddr)->treeId;
        if (treeId >= 0)
            ::setTreeId(static_cast<uint32_t>(static_cast<int32_t>(treeId)));
    }

    // loadObj's layout(95) branch skips the create when t0_geo != 0.
    uint32_t t0_geo = (gobjStat != 0) ? static_cast<uint32_t>(::gamecore::gStatGobjDispGflagChk(gobjStat)) : 0;

    uint32_t loadA3 =
        visFlag ? static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->rootScriptGroup)) : 0;
    int32_t result = loadObj_linkimpl(gameObjRefAddr, block, pool, loadA3, t0_geo, 4);
    el->loadedObj = static_cast<uint32_t>(result);
    if (result != 0 && gcGlobal()->curStage == 1 && stageReloadRequest() == -1 && gcGlobal()->pauseGame == 0 &&
        screenFadeValue() == 0.0f)
        ::kernel::platform::sceneryFadeArm();
    {
        const int16_t treeId = ps2ptr<GameObject>(gameObjAddr)->treeId;
        if (treeId >= 0)
            ::resetTreeId(static_cast<uint32_t>(static_cast<int32_t>(treeId)));
    }

    static int s_lsovDiag = 0;
    if (s_lsovDiag < 8) {
        ++s_lsovDiag;
        uint32_t innerVal = a1obj ? ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(a1obj))->dataAdrs : 0;
        SDL_Log("[loadStageObjectVisible] elem@0x%08x gobjDef=0x%08x inner=0x%08x s4=0x%08x "
                "t0_geo=0x%08x pos=(%.2f,%.2f,%.2f) -> loadObj=0x%08x",
                s2, static_cast<uint32_t>(a1obj), innerVal, static_cast<uint32_t>(gobjStat), t0_geo, posV[0], posV[1],
                posV[2], static_cast<uint32_t>(result));
    }
    return 0;
}

// Exact port of processStructArrayWithDependencies (RETAIL GAMECORE 0x4011BF18)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40118BA8 -- the init block has no gcGlobalVar+0x178 word at +0x24; the flag and element +0x14 move to +0x2C/+0x30
// UPGRADED: mods -- processStructArrayWithDependencies is hookable
// Phase 3's outer repeat is bounded (4 passes): its PS2 exit depends on an async create the host scheduler does not drive (rule 4(b)).
void processStructArrayWithDependencies(uint32_t layoutData, uint32_t pool, uint32_t loadMode, uint32_t mode) {
    AOM_MOD_HOOK(processStructArrayWithDependencies, layoutData, pool, loadMode, mode);
    extern int DldSysUndefSymbol;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t sentinel = static_cast<uint32_t>(DldSysUndefSymbol);

    uint32_t countU = 0;
    {
        const uint32_t ref = layoutData;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(sentinel))
            countU = ps2ptr<::kernel::SheetHeader>(base)->count;
    }
    const int32_t count = static_cast<int32_t>(countU);
    uint32_t arr = 0;
    {
        const uint32_t ref = layoutData;
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(sentinel))
            arr = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (count <= 0) {
        SDL_Log("[scene-build/create] processStructArray(layoutData=0x%08x): count=%d arr=0x%08x — nothing to create",
                layoutData, count, arr);
        return;
    }

    // Transform buffers live in the ps2mem arena: block[1..3]/[8] are 32-bit slots.
    static thread_local std::uintptr_t s_posScr = ::kernel::ps2mem::createPartition(0x10, 0x10);
    static thread_local std::uintptr_t s_quatScr = ::kernel::ps2mem::createPartition(0x10, 0x10);
    static thread_local std::uintptr_t s_sclScr = ::kernel::ps2mem::createPartition(0x10, 0x10);
    static thread_local std::uintptr_t s_geoScr = ::kernel::ps2mem::createPartition(0x40, 0x10);

    // Phases 2 and 3 assemble the same 15-word block; they differ only at +0x20.

    StageLayout* const arrObj = ps2ptr<StageLayout>(arr);

    // Phase 1: clear +0x48 for all elements.
    for (int i = 0; i < count; ++i)
        arrObj[i].loadedObj = 0;

    // element[0]!=0 marks layout auto-create; the rest are spawned by their NICO scripts.
    int autoCreate = 0;
    for (int i = 0; i < count; ++i)
        if (arrObj[i].loadEnable != 0)
            ++autoCreate;
    SDL_Log("[scene-build/create] processStructArray: %d/%d elements are layout-auto-create "
            "(element[0]!=0); the rest are script-spawned (element[0]==0)",
            autoCreate, count);

    int created = 0;
    for (int i = 0; i < count; ++i) {
        uint32_t element = arr + i * 0x4c;
        StageLayout* const el = &arrObj[i];
        uint32_t dep = 0;
        {
            const uint32_t ref = element + offsetof(StageLayout, dependencyRef);
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(sentinel))
                dep = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (dep != 0)
            continue;
        if (el->loadEnable == 0)
            continue;
        int32_t r = 0;
        {
            const float posV[4] = {-el->posX, el->posY, -el->posZ, 1.0f};
            std::memcpy(reinterpret_cast<void*>(s_posScr), posV, 16);
            float quatV[4];
            ::kernel::GetQuaternionByDegEulerYXZ(quatV, el->rotXDeg, -el->rotYDeg, el->rotZDeg);
            std::memcpy(reinterpret_cast<void*>(s_quatScr), quatV, 16);
            const float sclV[4] = {el->scaleX, el->scaleY, el->scaleZ, 1.0f};
            std::memcpy(reinterpret_cast<void*>(s_sclScr), sclV, 16);

            uint32_t block[15] = {0};
            block[1] = static_cast<uint32_t>(s_posScr & 0xffffffffu);   // +0x04
            block[2] = static_cast<uint32_t>(s_quatScr & 0xffffffffu);  // +0x08
            block[3] = static_cast<uint32_t>(s_sclScr & 0xffffffffu);   // +0x0c
            block[4] = el->useCameraTarget;                             // +0x10
            uint32_t block5 = 0;
            {
                const uint32_t ref = element + offsetof(StageLayout, focusSkeletonRef);
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<uint32_t>(sentinel))
                    block5 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                             tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            block[5] = block5;
            block[6] = reinterpret_cast<const uint32_t&>(el->cameraEyeDistance);  // +0x18
            block[7] = el->unused_44;                                             // +0x1c
            block[8] = 0u;                                                        // +0x20
            block[11] = 1;
            block[12] = el->initialMotionStartTime;
            r = loadObj_linkimpl(element + offsetof(StageLayout, gameObjectRef), block, pool, loadMode, 0, mode);
        }
        el->loadedObj = static_cast<uint32_t>(r);
        if (r != 0)
            ++created;
    }

    bool deferred = true;
    for (int pass = 0; pass < 4 && deferred; ++pass) {
        deferred = false;
        for (int i = 0; i < count; ++i) {
            uint32_t element = arr + i * 0x4c;
            StageLayout* const el = &arrObj[i];
            uint32_t depU = 0;
            {
                const uint32_t ref = element + offsetof(StageLayout, dependencyRef);
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<uint32_t>(sentinel))
                    depU = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            const int32_t dep = static_cast<int32_t>(depU);
            if (dep == 0)
                continue;
            if (el->loadEnable == 0)
                continue;
            int32_t geoId = static_cast<int32_t>(ps2ptr<StageLayout>(static_cast<uint32_t>(dep))->loadedObj);
            if (geoId == 0) {
                deferred = true;
                continue;
            }
            // getStageLayoutGeometryPointer inlined.
            const uint32_t geoPs2 = static_cast<uint32_t>(s_geoScr & 0xffffffffu);
            int32_t scratch = 0;
            uint64_t obj =
                ::resolvePackedObjectReference(&scratch, static_cast<uint64_t>(static_cast<uint32_t>(geoId)),
                                               ps2ptr<uint32_t>(element + offsetof(StageLayout, parentAttachRef)));
            ::manager::SetGeometryPointerNodePosState(
                reinterpret_cast<::manager::GeometryPointer*>(::kernel::ps2mem::ps2ptr<float>(geoPs2)),
                static_cast<int32_t>(obj), static_cast<std::int32_t>(scratch), const_cast<float*>(::IdentityQuaternion),
                const_cast<float*>(::ZeroPoint));
            int32_t r = 0;
            {
                const float posV[4] = {-el->posX, el->posY, -el->posZ, 1.0f};
                std::memcpy(reinterpret_cast<void*>(s_posScr), posV, 16);
                float quatV[4];
                ::kernel::GetQuaternionByDegEulerYXZ(quatV, el->rotXDeg, -el->rotYDeg, el->rotZDeg);
                std::memcpy(reinterpret_cast<void*>(s_quatScr), quatV, 16);
                const float sclV[4] = {el->scaleX, el->scaleY, el->scaleZ, 1.0f};
                std::memcpy(reinterpret_cast<void*>(s_sclScr), sclV, 16);

                uint32_t block[15] = {0};
                block[1] = static_cast<uint32_t>(s_posScr & 0xffffffffu);   // +0x04
                block[2] = static_cast<uint32_t>(s_quatScr & 0xffffffffu);  // +0x08
                block[3] = static_cast<uint32_t>(s_sclScr & 0xffffffffu);   // +0x0c
                block[4] = el->useCameraTarget;                             // +0x10
                uint32_t block5 = 0;
                {
                    const uint32_t ref = element + offsetof(StageLayout, focusSkeletonRef);
                    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                    const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                    if (base != 0 && base != static_cast<uint32_t>(sentinel))
                        block5 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                 tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                }
                block[5] = block5;
                block[6] = reinterpret_cast<const uint32_t&>(el->cameraEyeDistance);  // +0x18
                block[7] = el->unused_44;                                             // +0x1c
                block[8] = geoPs2;                                                    // +0x20
                block[11] = 1;
                block[12] = el->initialMotionStartTime;
                r = loadObj_linkimpl(element + offsetof(StageLayout, gameObjectRef), block, pool, loadMode, 0, mode);
            }
            el->loadedObj = static_cast<uint32_t>(r);
            if (r != 0)
                ++created;
        }
    }
    SDL_Log("[scene-build/create] processStructArray(layoutData=0x%08x): count=%d arr=0x%08x -> "
            "%d elements created a node via loadObj",
            layoutData, count, arr, created);
}

// Exact port of initlayout (PREVIEW GAMECORE 0x40122F80). Resolves the layout-element table from the
// packed reference, computes per-element grid positions (config struct = *(0x40209CD4)),
// tears down stale object loads (unloadObj/gStatSetGObjAdrs/GetLayoutClass), then drives the
// per-element loader (loadStageObjectVisible) in a busy-wait retry loop until none reports busy.
// UPGRADED: mods -- initlayout is hookable
void initlayout(int pool, int layoutData, int areaIndex, uint64_t unusedArg4, int visFlag,
                int teardown) {  // 0x40122F80
    AOM_MOD_HOOK(initlayout, pool, layoutData, areaIndex, unusedArg4, visFlag, teardown);
    extern int DldSysUndefSymbol;  // link_globals.cpp
    using ::kernel::ps2mem::ps2ptr;

    // A non-resident layout segment reads 0 here and the layoutCount==0 guard returns, as on PS2.
    const uint32_t packed = *ps2ptr<uint32_t>(static_cast<uint32_t>(layoutData));  // 0x40122fb4, held in a3
    uint32_t node =
        (packed & ::kernel::ps2mem::kBackRefOffsetMask) != 0
            ? *ps2ptr<uint32_t>(static_cast<uint32_t>(layoutData) - (packed & ::kernel::ps2mem::kBackRefOffsetMask))
            : 0u;
    if (node == static_cast<uint32_t>(DldSysUndefSymbol))
        node = 0;
    const int layoutCount = node ? static_cast<int>(ps2ptr<::kernel::SheetHeader>(node)->count) : 0;  // 0x40122ff4
    AOM_DBG_LOG("[initlayout] param_2(layoutData)=0x%08x packed=0x%08x node=0x%08x layoutCount=%d",
                (uint32_t)layoutData, packed, (uint32_t)node, layoutCount);
    if (layoutCount == 0)
        return;

    int layoutEntry = 0;  // sp+24
    {
        const uint32_t base =  // 0x40123000
            (packed & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                ? *ps2ptr<uint32_t>(static_cast<uint32_t>(layoutData) - (packed & ::kernel::ps2mem::kBackRefOffsetMask))
                : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            layoutEntry = static_cast<int>(
                ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
    }

    // Position descriptor: [0]=X, [1]=Y, [2]=Z, [3]=W.
    union {
        float f;
        uint32_t u;
    } pos[4];
    if (areaIndex < 0) {  // 0x4012305c bltz a2 -> 0x401230f8
        // Reloc 0x401230f8/fc names ZeroPoint (decoded 0x40033080 is the stale +0x10 import read); lq/sq moves all four lanes.
        const uint32_t* zp = reinterpret_cast<const uint32_t*>(ZeroPoint);
        pos[0].u = zp[0];
        pos[1].u = zp[1];
        pos[2].u = zp[2];
        pos[3].u = zp[3];
    } else {  // computed grid position
        const StageLayoutInfo* const layoutInfo = ::kernel::ps2mem::ps2ptr<StageLayoutInfo>(stageManagerState());
        int gridW = layoutInfo->areasPerRow;
        pos[1].u = 0;
        if (gridW != 0) {
            float cellW = layoutInfo->cellW;
            float cellH = layoutInfo->cellH;
            int gridH = layoutInfo->totalRows;
            pos[0].f =
                -(((static_cast<float>(areaIndex % gridW) - static_cast<float>(gridW) * 0.5f) * cellW) + cellW * 0.5f);
            pos[3].u = 0x3f800000;
            pos[2].f =
                ((static_cast<float>(areaIndex / gridW) - static_cast<float>(gridH) * 0.5f) * cellH) + cellH * 0.5f;
        } else {
            pos[0].f = 0.0f;
            pos[2].f = 0.0f;
            pos[3].u = 0x3f800000;
        }
    }
    int localP1 = pool, localP5 = visFlag;

    if (teardown != 0 && layoutCount > 0) {  // teardown pass
        int remaining = layoutCount, entry = layoutEntry;
        do {
            uint32_t objectListU = 0;
            {
                const uint32_t ref = static_cast<uint32_t>(entry) + offsetof(StageLayout, gameObjectRef);  // 0x40123128
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                    objectListU = base;
            }
            int objectList = static_cast<int>(objectListU);
            // 0x40123164..70: `lw v1,8(a0)` against the _GameObject import (relocs 0x40123168/6C),
            // bnel past the element otherwise.  An unresolved element leaves a0 = 0: a page-0 read.
            if (ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(objectList))->type.addr ==
                static_cast<uint32_t>(loadObjClassValue("_GameObject"))) {
                uint32_t objectListU2 = 0;
                {
                    const uint32_t ref =
                        static_cast<uint32_t>(entry) + offsetof(StageLayout, gameObjectRef);  // 0x40123178
                    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                    const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                    if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                        objectListU2 = base;
                }
                objectList = static_cast<int>(objectListU2);
                int objCount =
                    static_cast<int>(ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(objectList))->count);
                if (objCount > 0) {  // clear GObj +0x190 fields
                    int objId = static_cast<int>(
                        ps2ptr<GameObject>(ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(objectList))->dataAdrs)
                            ->loadedObj);
                    int objEntry =
                        static_cast<int>(ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(objectList))->dataAdrs);
                    int clearCount = objCount;
                    while (true) {
                        if (objId != 0) {
                            ::manager::LayoutClass* lc = ::manager::GetLayoutClass(
                                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId)));
                            if (lc != 0)
                                lc->saveGeoFunc = 0;
                        }
                        if (--clearCount == 0)
                            break;
                        objId = static_cast<int>(ps2ptr<GameObject>(static_cast<uint32_t>(objEntry))[1].loadedObj);
                        objEntry += 0x14;
                    }
                    objCount =
                        static_cast<int>(ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(objectList))->count);
                }
                int slot = static_cast<int>(ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(objectList))->dataAdrs);
                while (objCount > 0) {  // unload each stale object
                    uint32_t objDataU = 0;
                    {
                        const uint32_t ref =
                            static_cast<uint32_t>(slot) + offsetof(GameObject, gobjStatRef);  // 0x40123208
                        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                            objDataU = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                    }
                    const int objData = static_cast<int>(objDataU);
                    int handle = static_cast<int>(ps2ptr<GameObject>(static_cast<uint32_t>(slot))->loadedObj);
                    if (handle != 0) {  // jal 0x119868 (a0 = *(slot+8))
                        unloadObj(handle);
                        ps2ptr<GameObject>(static_cast<uint32_t>(slot))->loadedObj = 0;
                    }
                    if (objData != 0)  // 0x40123274 beq s0,zero
                        gStatSetGObjAdrs(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(objData)),
                                         nullptr);  // 0x4012327C, a1 = 0
                    --objCount;
                    slot += 0x14;
                }
            }
            --remaining;
            ps2ptr<StageLayout>(static_cast<uint32_t>(entry))->loadedObj = 0;
            entry += 0x4c;
        } while (remaining != 0);
    }

    // [scene-build diag] report each layout element's def class and the loadObj branch it takes.
    if (layoutCount > 0 && layoutEntry != 0) {
        // loadObj dispatches on the def object's class *(objBase+8), a runtime-linked _XxxDef import.
        struct DefName {
            const char* sym;
            const char* label;
        };
        static const DefName kDefs[] = {
            {"_GameObject", "gameobject(17)"},
            {"_ScriptLayoutObjDef", "script_layout(94)"},
            {"_LayoutObjDef", "layout(95)"},
            {"_ScriptCharObjDef", "script_char(98)"},
            {"_ScriptAnimationObjDef", "script_animation(99)"},
            {"_ScriptSpriteObjDef", "script_sprite(100)"},
            {"_ScriptSpriteMenuObjDef", "script_spritemenu(102)"},
            {"_ScriptLwsorientObjDef", "script_lwsorient(109)"},
            {"_AliasLayoutObjDef", "alias_layout"},
            {"_LightObjDef", "light"},
            {"_SlowGroupNameDef", "slow_group_name"},
            {"_AmbientTextureDef", "ambient_light"},
            {"_SCameraLwsAnimationParam", "camera_lws(148)"},
        };
        int diagN = layoutCount, diagEntry = layoutEntry, idx = 0, resolved = 0;
        while (diagN > 0 && idx < 8) {
            uint32_t op = ps2ptr<StageLayout>(static_cast<uint32_t>(diagEntry))->gameObjectRef.word;
            const uint32_t diagRef = static_cast<uint32_t>(diagEntry) + offsetof(StageLayout, gameObjectRef);
            uint32_t objBaseU = (op & ::kernel::ps2mem::kBackRefOffsetMask) != 0
                                    ? *ps2ptr<uint32_t>(diagRef - (op & ::kernel::ps2mem::kBackRefOffsetMask))
                                    : 0u;
            if (objBaseU == static_cast<uint32_t>(DldSysUndefSymbol))
                objBaseU = 0;
            const int objBase = static_cast<int>(objBaseU);
            int dispClass = 0;  // *(objBase+8) — loadObj's dispatch key
            const char* branch = "(unresolved)";
            if (objBase != 0) {
                dispClass = static_cast<int>(ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(objBase))->type.addr);
                ++resolved;
                branch = "(class not a known _XxxDef)";
                for (const auto& d : kDefs) {
                    int32_t v = 0;
                    if (::kernel::isysSearchSymbol(&v, ::kernel::MakeStrHashValue(d.sym)) == 1 && v != 0 &&
                        v == dispClass) {
                        branch = d.label;
                        break;
                    }
                }
            }
            uint32_t back = op & ::kernel::ps2mem::kBackRefOffsetMask;
            uint32_t slotAddr = diagRef - back;
            uint32_t slotVal = *::kernel::ps2mem::ps2ptr<uint32_t>(slotAddr);
            AOM_DBG_LOG("[scene-build]   elem[%d] @0x%08x packed=0x%08x slot@0x%08x=0x%08x "
                        "objBase=0x%08x dispClass(*+8)=0x%08x -> %s",
                        idx, (uint32_t)diagEntry, op, slotAddr, slotVal, (uint32_t)objBase, (uint32_t)dispClass,
                        branch);
            --diagN;
            diagEntry += 0x4c;
            ++idx;
        }
        AOM_DBG_LOG("[scene-build] %d/%d elements resolved an object base (showing first 8). "
                    "Each branch is the init*Obj loadObj would dispatch to.",
                    resolved, layoutCount);
    }

    // first create sweep (0x401232ac-cc): loadStageObjectVisible (0x40122AD8) per element, in layout order.
    int created = 0;
    int initRemaining = layoutCount, initEntry = layoutEntry;
    // 0x401232bc `daddu a2,sp,zero`: the pos block lives in the low-4GB arena because the slot is 32-bit.
    const std::uintptr_t posBlk = ::kernel::ps2mem::createPartition(0x10, 0x10);
    std::memcpy(reinterpret_cast<void*>(posBlk), pos, 16);
    while (initRemaining > 0) {
        --initRemaining;
        loadStageObjectVisible(static_cast<uint32_t>(localP1), static_cast<uint32_t>(initEntry),
                               static_cast<uint32_t>(posBlk & 0xffffffffu), 0, static_cast<uint32_t>(localP5));
        ++created;
        initEntry += 0x4c;
    }
    // 0x401232dc..0x40123324: repeat the deferred sweep until no call reports a non-resident dependency.
    uint32_t busy = 0;
    do {
        busy = 0;  // 0x401232e0, re-run on every pass
        int remaining = layoutCount, entry = layoutEntry;
        while (remaining > 0) {
            if (ps2ptr<StageLayout>(static_cast<uint32_t>(entry))->loadedObj == 0) {
                busy |=
                    loadStageObjectVisible(static_cast<uint32_t>(localP1), static_cast<uint32_t>(entry),
                                           cell::kernel::ZeroPoint /* ZeroPoint */, 1, static_cast<uint32_t>(localP5));
            }
            --remaining;
            entry += 0x4c;
        }
    } while (busy != 0);
    AOM_DBG_LOG("[initlayout] %d-element layout entered; loadStageObjectVisible ran %d create-sweep "
                "calls; busy=%d. (Layout elements are script_char/anim, not GameObject -> gated out of "
                "this sweep; their nodes come from the NICO script's direct loadObj — see handoff.)",
                layoutCount, created, busy ? 1 : 0);
}

}  // namespace gamecore
