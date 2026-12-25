#include "layout_class_struct.h"
#include "../lighting/fog_col_man_struct.h"
#include "script_obj_def_struct.h"
struct SortEntry;

void InitSortObj(SortEntry* entry, int32_t userData);
inline int initLayoutObjCore(int32_t objAddr, int32_t paramsAddr);
inline void CreateClothChildLayoutObj(int32_t layoutObj, int32_t modelData, int32_t mode);
void* GetLayoutObjGroup();

// Exact port of ForceFogColFlagEnvelope (PREVIEW MANAGER 0x4026B660)
// UPGRADED: mods -- ForceFogColFlagEnvelope is hookable
inline void ForceFogColFlagEnvelope(FogColClass* param) {
    AOM_MOD_HOOK(ForceFogColFlagEnvelope, param);
    param->flags = (param->flags & ~::manager::kFogColFixed) | ::manager::kFogColEnvelope;
}

// Exact port of CreateGeoDispObj (PREVIEW MANAGER 0x4026b7a0):
// UPGRADED: mods -- CreateGeoDispObj is hookable
//   Creates object via _isysCreateObj (0x40019a08), adds to group with isysAddGroupWithLinkParam,
//   copies 6 dwords from dispDef to object fields at +0xec/+0xd0-0xe8,
//   calls InitSortObj, then isysSetObjImmediateDeleteFunc (sets field at +24).
inline void* CreateGeoDispObj(void* partition, int32_t extraDataSize, uint32_t* dispDef) {
    AOM_MOD_HOOK(CreateGeoDispObj, partition, extraDataSize, dispDef);
    void* obj = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::_isysCreateObj(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(partition)), ::kernel::kGeoDispObj, 0x110,
        extraDataSize + 0x1000,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::geoDispObjDestructorNop), 0x10))));

    if (obj == nullptr) {
        return obj;
    }

    const uint32_t o = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj));
    ::manager::GeoDispClass* const geoDisp =
        ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kGeoDispObj
            ? &::kernel::ps2mem::ps2ptr<::manager::GeoDispObj>(o)->geoDisp20
            : ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(0u);

    void* dispGroup = GetLayoutDispObjGroup();
    isysAddGroupWithLinkParam(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
                              static_cast<int32_t>(reinterpret_cast<uintptr_t>(dispGroup)), 0, 0);

    geoDisp->name = static_cast<int32_t>(dispDef[0]);
    geoDisp->dispFunc = dispDef[1];
    geoDisp->preDispFunc = dispDef[2];
    geoDisp->clipFunc = dispDef[3];
    geoDisp->calcLightFunc = dispDef[4];
    geoDisp->emitterList = static_cast<int32_t>(dispDef[5]);

    InitSortObj(reinterpret_cast<SortEntry*>(geoDisp), static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)));
    ::kernel::isysSetObjImmediateDeleteFunc(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::geoDispObjImmediateDelete))));

    return obj;
}

// Exact port of geoDispObjDestructorNop (PREVIEW MANAGER 0x4026B870)
// Name invented: not in the binary
// CreateGeoDispObj's destructor for the type-36 object. The whole function is `jr ra` / `nop`.
inline void geoDispObjDestructorNop(int32_t /*obj*/) {}

// Exact port of geoDispObjImmediateDelete (PREVIEW MANAGER 0x4026B878)
// Name invented: not in the binary
// CreateGeoDispObj's immediate-delete function for the type-36 object.
inline void geoDispObjImmediateDelete(int32_t obj) {
    void* const group = GetLayoutDispObjGroup();  // 400bb884
    ::kernel::_isysDeleteGroup(obj, static_cast<int32_t>(reinterpret_cast<uintptr_t>(group)),
                               0);  // 400bb8a0 (tail call)
}

// updateGameLightGeo (0x40288c60): defined in camera/update_geo_cam_vib_light_trigger.h (included below)

// Exact port of CreateLayoutObj (RETAIL MANAGER 0x40276B58)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026F2D0 -- layout class: init core, cloth children, group adds
// UPGRADED: mods -- CreateLayoutObj is hookable
inline void* CreateLayoutObj(void* partition, int extraDataSize, void* createParam) {
    AOM_MOD_HOOK(CreateLayoutObj, partition, extraDataSize, createParam);
    LayoutObjCreateParam* const def = static_cast<LayoutObjCreateParam*>(createParam);
    int sizeAccum = 0;

    // The model data is the +8 word of the resource entry at setup block +0x0C.
    void* clothModelRec = reinterpret_cast<void*>(static_cast<uintptr_t>(def->clothModel.addr));
    if (clothModelRec != nullptr) {
        const uint32_t modelData = reinterpret_cast<LayoutObjSheetRec*>(clothModelRec)->resource;
        uint32_t moduleEntry = reinterpret_cast<::kernel::IsysModuleObj*>(static_cast<uintptr_t>(modelData))->entry;
        sizeAccum = GetClothWorkSize(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(moduleEntry)));
    }

    sizeAccum += calculateSkeletonBufferSize(static_cast<int32_t>(reinterpret_cast<uintptr_t>(createParam)));

    // Create object: class=10, size=480, total_size=(extraDataSize+sizeAccum+calculateSkeletonBufferSize),
    // callback=0x40270eb8, stride=16
    void* obj = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::_isysCreateObj(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(partition)), ::kernel::kLayoutObj, 480,
        extraDataSize + sizeAccum,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::layoutObjDestructorType10), 16))));

    if (obj != nullptr) {
        const int32_t objWord = static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj));
        initLayoutObjCore(objWord, static_cast<int32_t>(reinterpret_cast<uintptr_t>(createParam)));
        CreateClothChildLayoutObj(objWord, static_cast<int32_t>(def->clothModel.addr), 0);
        ::manager::LayoutClass* const lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(
            reinterpret_cast<std::uintptr_t>(GetLayoutClass(static_cast<uint8_t*>(obj))));
        if (static_cast<int32_t>(lc->dispBlock.addr) != 0) {
            ::kernel::isysAddGroupWithLinkParam(
                objWord, static_cast<int32_t>(reinterpret_cast<uintptr_t>(GetLayoutDispObjGroup())), 0, 0);
        }
        ::kernel::isysAddGroupWithLinkParam(
            objWord, static_cast<int32_t>(reinterpret_cast<uintptr_t>(GetLayoutObjGroup())), 0, 0);

        ::kernel::isysSetObjImmediateDeleteFunc(
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::layoutObjImmediateDeleteType10))));
    }

    return obj;
}
