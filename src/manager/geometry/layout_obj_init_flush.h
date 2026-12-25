#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include "../../kernel/memory/ps2_memory.h"  // ::kernel::ps2mem::ps2ptr — PS2 page-0 shadow
#include "layout_class_struct.h"
#include "../../gamecore/stage/stage_layout_struct.h"
#include "../camera/camera_obj_struct.h"
#include "script_obj_def_struct.h"
#include "../model/nmo_model_header_struct.h"
#include "../../kernel/isys/isys_module_obj_struct.h"

namespace manager {

// Forward declarations for symbols used by functions in this file.
// These are defined in sibling headers (collision.h, game_util.h, geometry/).
// Declared here to avoid cyclic includes.
::manager::CameraObj* dynamic_cast_to_camera_obj(uint8_t* obj);
::manager::LayoutClass* get_camera_obj_layout_class(::manager::CameraObj* cameraObj);
int32_t GetTwoWayLinkNext(int32_t listNode);
int32_t GetTwoWayLinkData(int32_t listNode);
inline int32_t allocInitTransformMatrices(::kernel::Partition partition, uint8_t* layoutClass, const uint8_t* srcMatrix,
                                          uint8_t* scratchMat, int32_t count, uint32_t flags);
inline void initLayoutCollisionWork(int32_t obj, int32_t params, int applyGeometryPointer);

void* GetLayoutDispObjGroup();  // 0x4027E110
void* GetLayoutObjGroup();
inline void CreateClothChildLayoutObj(int32_t layoutObj, int32_t modelData, int32_t mode);
void FlushClothWork(int32_t layoutObj);                                 // 0x402B2EB0
void FlushCollisionWorkImmediate(uint8_t* work);                        // 0x4029F380
int32_t DeleteAllTwoWayLink(uint8_t* head, void (*callback)(int32_t));  // 0x402C1360
void layoutObjChildUnparentOrDelete(int32_t child);                     // 0x40270D78
void layoutObjLinkOwnerClear(int32_t owner);                            // 0x40270D70

// Exact port of modelDeleteDispModelClass (PREVIEW MANAGER 0x4021CFB8)
// UPGRADED: mods -- modelDeleteDispModelClass is hookable
// Decrements the 15-bit link count at bits 9..23 of the model header's flags doubleword.  The
// mask is 0xFFFFFFFFFF0001FF: 4006cfbc `lui a0,0xff00` sign-extends, so bits 24..63 survive.
inline void modelDeleteDispModelClass(::manager::DispModelClass* dispModel) {
    AOM_MOD_HOOK(modelDeleteDispModelClass, dispModel);
    const uint32_t model = dispModel->model.addr;                                                 // 4006cfb8
    const uint32_t header = ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(model)->entry;      // 4006cfc4
    uint64_t* const flags = &::kernel::ps2mem::ps2ptr<::manager::NmoModelHeader>(header)->flags;  // 4006cfc8
    const uint64_t f = *flags;
    const uint64_t count =
        ((static_cast<uint64_t>(static_cast<int64_t>(f << 23) >> 32) & ::manager::kNmoModelLinkCountMask) - 1u) &
        ::manager::kNmoModelLinkCountMask;
    *flags = (f & ~(static_cast<uint64_t>(::manager::kNmoModelLinkCountMask) << ::manager::kNmoModelLinkCountShift)) |
             (count << ::manager::kNmoModelLinkCountShift);  // 4006cff0
}

// Exact port of GetLayoutObjChildWithName (PREVIEW MANAGER 0x4026EBA0):
// UPGRADED: mods -- GetLayoutObjChildWithName is hookable
inline uint64_t GetLayoutObjChildWithName(int32_t obj, const char* name) {
    AOM_MOD_HOOK(GetLayoutObjChildWithName, obj, name);
    // Get child list offset based on parent type
    int32_t childList = 0;
    uint8_t objType = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type;

    switch (objType) {
    case ::kernel::kScriptCharObj:
    case ::kernel::kScriptAnimationObj:
    case ::kernel::kScriptLwsOrientObj:
        childList = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(obj))
                 ->scriptCharacter20.character70.layout.childLinks));
        break;
    case ::kernel::kLayoutObj:  // objType 10 -> 0x4026EBE0 `addiu v0,a0,32` (was wrongly 0x10)
        childList = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            &::kernel::ps2mem::ps2ptr<::manager::LayoutObj>(static_cast<std::uint32_t>(obj))->layout20.childLinks));
        break;
    case ::kernel::kScriptLayoutObj:
        childList = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            reinterpret_cast<uint8_t*>(
                &::manager::GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))
                     ->layout70) +
            offsetof(::manager::LayoutClass, childLinks)));
        break;
    case ::kernel::kSCameraObj: {
        ::manager::CameraObj* const tmp =
            dynamic_cast_to_camera_obj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        childList = static_cast<int32_t>(
            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(get_camera_obj_layout_class(tmp)->childLinks)));
        break;
    }
    case ::kernel::kLightObj:
        childList = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
            reinterpret_cast<uint8_t*>(GetLightClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))) +
            offsetof(::manager::LayoutClass, childLinks)));
        break;
    default:
        return 0;
    }

    // Iterate through child list
    while ((childList = GetTwoWayLinkNext(childList)) != 0) {
        int32_t childObj = GetTwoWayLinkData(childList);
        if (childObj == 0)
            continue;

        // Get name offset based on child type
        int32_t namePtr = 0;
        uint8_t childType =
            ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(childObj))->type;

        switch (childType) {
        case ::kernel::kScriptCharObj:
        case ::kernel::kScriptAnimationObj:
        case ::kernel::kScriptLwsOrientObj:
            namePtr = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(childObj))
                    ->scriptCharacter20.character70.layout.name.addr);
            break;
        case ::kernel::kLayoutObj:  // objType 10 -> 0x4026EC80 `addiu v0,a0,32` (was wrongly 0x10)
            namePtr = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutObj>(static_cast<std::uint32_t>(childObj))
                    ->layout20.name.addr);
            break;
        case ::kernel::kScriptLayoutObj:
            namePtr = static_cast<int32_t>(
                ::manager::GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(childObj)))
                    ->layout70.name.addr);
            break;
        case ::kernel::kSCameraObj: {
            ::manager::CameraObj* const tmp =
                dynamic_cast_to_camera_obj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(childObj)));
            namePtr = static_cast<int32_t>(get_camera_obj_layout_class(tmp)->name.addr);
            break;
        }
        case ::kernel::kLightObj:
            namePtr = static_cast<int32_t>(
                GetLightClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(childObj)))->name.addr);
            break;
        default:
            continue;
        }

        // Compare names using strcmp (original calls string comparison routine)
        const char* objName = reinterpret_cast<const char*>(static_cast<uintptr_t>(namePtr));
        if (std::strcmp(objName, name) == 0) {
            return static_cast<uint64_t>(static_cast<uint32_t>(GetTwoWayLinkData(childList)));
        }
    }

    return 0;
}

void ReleaseCollisionWork(int32_t* work_ptr);

inline void SetGeometryPointerGlobalState(::manager::GeometryPointer* dst, const uint32_t* quat, const uint32_t* point);
inline int32_t DeleteTwoWayLink(int32_t nodeAddr);
inline void ReleaseCollisionWork(int32_t* work_ptr);
// Exact port of FlushLayoutObj (RETAIL MANAGER 0x40276330)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026E8C8 -- layout class: the release tests the collision work +0x174
// UPGRADED: mods -- FlushLayoutObj is hookable
inline int64_t FlushLayoutObj(int32_t obj) {
    AOM_MOD_HOOK(FlushLayoutObj, obj);
    // 400be8dc/e0/e4: unsigned byte, biased by 9, unsigned range test.
    uint32_t idx =
        static_cast<uint32_t>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type) - 9u;

    uint8_t* const objp = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj));
    ::manager::LayoutClass* layout = nullptr;  // 400be8ec / 400be950
    if (idx < 14u) {
        switch (idx) {
        case ::kernel::kScriptCharObj - 9:       // 400be948
        case ::kernel::kScriptAnimationObj - 9:  // 400be948
        case ::kernel::kScriptLwsOrientObj - 9:  // 400be948
            layout = &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(obj))
                          ->scriptCharacter20.character70.layout;
            break;
        case ::kernel::kLayoutObj - 9:  // 400be908
            layout = &::kernel::ps2mem::ps2ptr<::manager::LayoutObj>(static_cast<uint32_t>(obj))->layout20;
            break;
        case ::kernel::kScriptLayoutObj - 9:  // 400be910/91c
            layout = &::manager::GetScriptLayoutClass(objp)->layout70;
            break;
        case ::kernel::kSCameraObj - 9:  // 400be920/928/934
            layout = get_camera_obj_layout_class(dynamic_cast_to_camera_obj(objp));
            break;
        case ::kernel::kLightObj - 9:  // 400be938/944
            layout = GetLightClass(objp);
            break;
        default:  // objType 12,14,15,16,18,20,21 -> 400be950
            layout = nullptr;
            break;
        }
    }

    // HOST EQUIVALENT (see (E) above): PS2 falls through to `lb 442(0)` here and would also
    // WRITE `sb 442(0)`; on the host that faults, so the tail is skipped for a null sub-class.
    if (layout == nullptr) {
        return 0;
    }

    if (layout->flushed == 0) {
        ::manager::LayoutClass* lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 400be960
        if (static_cast<uint32_t>(lc->hasGeometryPointer) != 0) {                                      // 400be96c/70
            std::memcpy(lc->parentLocalQuat,
                        ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(lc->quatPtr.addr)), 16);
            // 400be990: a0 = lc+0xC0, a1 = IdentityQuaternion, a2 = ZeroPoint (reloc NAMES;
            // true cells 0x40032FF0 / 0x40033070 -- the decoded operands are +0x10 stale).
            SetGeometryPointerGlobalState(
                &lc->geometryPointer,
                ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(cell::kernel::IdentityQuaternion)),
                ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(cell::kernel::ZeroPoint)));
            DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(lc->parentLink)));  // 400be998/99c
            lc->hasGeometryPointer = 0;                                                           // 400be9a0
        }
        if (layout->collisionWork != 0) {
            ReleaseCollisionWork(reinterpret_cast<int32_t*>(&layout->collisionWork));  // 400be9b0/b4
        }
        layout->flushed = 1;  // 400be9bc
    }

    return 0;  // 400be9c4
}

// Exact port of FlushLayoutObjImmediate (RETAIL MANAGER 0x40276440)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026E9D8 -- layout class: cloth at +0x180, collision data at +0x184, a pending retry at +0x174
// UPGRADED: mods -- FlushLayoutObjImmediate is hookable
inline void FlushLayoutObjImmediate(int32_t obj) {
    AOM_MOD_HOOK(FlushLayoutObjImmediate, obj);
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));  // 400be9ec-400bea60

    uint32_t* const releaseFn = &lc->saveGeoFunc;
    // lc+0x190 is a PS2 code word (InitLayoutObj copies it from setup+0x74), so the jalr goes
    // through the object code-word map.
    if (*releaseFn != 0) {  // 400bea64/68
        ::kernel::isysCallObjCodeAddr(*releaseFn,
                                      static_cast<int32_t>(lc->ownerObj.addr));  // 400bea70/74
        *releaseFn = 0;                                                          // 400bea80
    }

    const uint32_t dispModel = lc->dispBlock.addr;                                                     // 400bea84
    if (dispModel != 0) {                                                                              // 400bea88
        modelDeleteDispModelClass(lc->dispBlock.get());                                                // 400bea90
        void* const group = GetLayoutDispObjGroup();                                                   // 400bea98
        ::kernel::_isysDeleteGroup(obj, static_cast<int32_t>(reinterpret_cast<uintptr_t>(group)), 0);  // 400beaa8
    }

    if (lc->clothDefs.addr != 0) {
        FlushClothWork(obj);
    }

    if (lc->collisionData.addr != 0) {
        int32_t* const work = reinterpret_cast<int32_t*>(&lc->collisionWork);
        if (*work < 0) {
            ::kernel::isysRequestDeleteObj(*work & 0x7fffffff);  // the pending retry script
            *work = 0;
        } else if (*work != 0) {
            FlushCollisionWorkImmediate(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(*work)));
        }
    }

    ::manager::LayoutClass* const lc2 =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));  // 400bead8-400beb50
    DeleteAllTwoWayLink(lc2->childLinks,
                        &layoutObjChildUnparentOrDelete);  // 400beb5c, a1 = 0x40270D78
    DeleteAllTwoWayLink(lc->vColLinks,
                        &layoutObjLinkOwnerClear);  // 400beb6c, a1 = 0x40270D70

    const uint32_t owner = lc->ownerObj.addr;                                    // 400beb78
    lc->immediateFlushed = 1;                                                    // 400beb80 (delay slot)
    if (owner != 0) {                                                            // 400beb7c
        ::kernel::ps2mem::ps2ptr<::gamecore::GameObject>(owner)->loadedObj = 0;  // 400beb84
    }
}

// Exact port of initLayoutObjCore (RETAIL MANAGER 0x40275D88)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026E3F0 -- preview InitLayoutObj's body; retail InitLayoutObj wraps it
inline int initLayoutObjCore(int32_t objAddr, int32_t paramsAddr) {
    using namespace vu0;

    uint8_t* const obj = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(objAddr)));
    uint8_t* const initParams = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(paramsAddr));

    // Both null arguments below land on mapped PS2 low RAM, which the host's page zero is not.
    uint8_t* const params =
        ((static_cast<uint32_t>(paramsAddr)) != 0) ? initParams : ::kernel::ps2mem::ps2lowp<uint8_t>(0);
    ::manager::LayoutObjCreateParam* const paramsObj = reinterpret_cast<::manager::LayoutObjCreateParam*>(params);

    // 400be428 `lw s5,0(s0)` is the switch branch's delay slot, so it runs on every arm.
    const ::kernel::Partition partition =
        static_cast<::kernel::Partition>(reinterpret_cast<const ::kernel::IsysObj*>(obj)->partition);

    // 400be418..be43c: index = *(obj+8) - 9, valid while unsigned < 14; table at 0x40317ad0
    // (verified entry by entry out of the image -- 0x0c/0x0e..0x10/0x12/0x14/0x15 all point at
    // the lc = 0 arm, which is what `default` covers here alongside the out-of-range case).
    uint8_t* layout;
    ::manager::LayoutClass* layoutObj = nullptr;
    switch (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type) {
    case ::kernel::kScriptCharObj:
    case ::kernel::kScriptAnimationObj:
    case ::kernel::kScriptLwsOrientObj:
        layoutObj = &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(objAddr))
                         ->scriptCharacter20.character70.layout;
        layout = reinterpret_cast<uint8_t*>(layoutObj);  // 400be48c
        break;
    case ::kernel::kLayoutObj:
        layoutObj = &::kernel::ps2mem::ps2ptr<::manager::LayoutObj>(static_cast<uint32_t>(objAddr))->layout20;
        layout = reinterpret_cast<uint8_t*>(layoutObj);  // 400be44c
        break;
    case ::kernel::kScriptLayoutObj:
        layout = reinterpret_cast<uint8_t*>(&::manager::GetScriptLayoutClass(obj)->layout70);
        layoutObj = reinterpret_cast<::manager::LayoutClass*>(layout);
        break;
    case ::kernel::kSCameraObj:
        layout = reinterpret_cast<uint8_t*>(
            ::manager::get_camera_obj_layout_class(::manager::dynamic_cast_to_camera_obj(obj)));
        layoutObj = reinterpret_cast<::manager::LayoutClass*>(layout);
        break;
    case ::kernel::kLightObj:
        layout = reinterpret_cast<uint8_t*>(::manager::GetLightClass(obj));
        layoutObj = reinterpret_cast<::manager::LayoutClass*>(layout);
        break;
    default:
        // 400be490 `daddu s1,zero,zero` FALLS THROUGH into the call at 400be494 -- there is
        // no early return, and every store below lands in PS2 low RAM.
        layout = ::kernel::ps2mem::ps2lowp<uint8_t>(0);
        layoutObj = reinterpret_cast<::manager::LayoutClass*>(layout);
        break;
    }

    // 400be494.  The result reaches only $10 (400be5f4 `sltu t2,zero,s4`), a seventh EABI
    // argument slot that 0x4026D5A0 never reads, so discarding it here is faithful.
    ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));

    layoutObj->aliasTarget.addr = 0;  // 400be49c
    uint8_t* const posPtr = reinterpret_cast<uint8_t*>(layoutObj->pos);
    uint8_t* const prevPosPtr = reinterpret_cast<uint8_t*>(layoutObj->prevPos);
    uint8_t* const quatPtr = reinterpret_cast<uint8_t*>(layoutObj->quat);
    layoutObj->posPtr.addr =  // 400be4b0
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(posPtr));
    layoutObj->prevPosPtr.addr =  // 400be4b4
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(prevPosPtr));
    layoutObj->quatPtr.addr =  // 400be4b8
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(quatPtr));

    // The three defaults are KERNEL data imports whose decoded operand is 0x10 ABOVE the
    // constant it names, and the addresses overlap, so only the relocation's symbol name
    // decides them.
    const ::vu0::vec4f kZeroPoint = ::vu0::load(::ZeroPoint);
    const ::vu0::vec4f kIdentityQuaternion = ::vu0::load(::IdentityQuaternion);

    store(layout,  // 400be4bc..be4d4
          static_cast<const uint32_t>(paramsObj->basePosPtr) != 0
              ? load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<const uint32_t>(paramsObj->basePosPtr)))
              : kZeroPoint);
    store(quatPtr,  // 400be4d8..be4f0
          static_cast<const uint32_t>(paramsObj->quatPtr) != 0
              ? load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<const uint32_t>(paramsObj->quatPtr)))
              : kIdentityQuaternion);
    // 400be4f4..be50c: the quad is STORED to *(lc+0x134) BEFORE anything is added to it, and
    // the add that follows is masked, so lc+0x10's w survives from the stored value.
    store(posPtr,  // 400be508/0c
          static_cast<const uint32_t>(paramsObj->offsetPosPtr) != 0
              ? load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<const uint32_t>(paramsObj->offsetPosPtr)))
              : kZeroPoint);
    store(posPtr, vadd_xyz(load(posPtr), load(layout)));  // 400be51c/20 vadd.xyz
    store(prevPosPtr, load(posPtr));                      // 400be530/34 full quad

    alignas(16) float stackMat[16];
    vec4f vf0 = VF00;                       // (0,0,0,1)
    vec4f vf12 = {1.0f, 1.0f, 1.0f, 0.0f};  // 400be540 vaddbc.xyz.w
    vec4f vf11 = load(quatPtr);             // 400be544
    // 400be548/4c/50 `vmr32.w` writes .w only; the planted .w is what the sqc2 triple stores.
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(vf0).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(vf0).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(vf0).w};

    vec4f acc = vopmula(vf11, vf12);                                          // 400be554
    vf11 = {acc.x, acc.y, acc.z, vf11.w};                                     // 400be558 (w = the quat's)
    vec4f vf10 = vmadd_xyz(acc, vf11, vf12);                                  // 400be55c
    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, acc.w};  // 400be560 vmul.xyz
    acc = vopmula(vf11, vf10);                                                // 400be564
    // 400be568/6c: the surviving .w is the DESTINATION's (the 0 planted by vmr32.w).
    vf15 = {acc.x + vf10.x * vf11.w, acc.y + vf10.y * vf11.w, acc.z + vf10.z * vf11.w, vf15.w};
    vf16 = {acc.x - vf10.x * vf11.w, acc.y - vf10.y * vf11.w, acc.z - vf10.z * vf11.w, vf16.w};
    acc = vopmula(vf13, vf12);                                           // 400be570
    vec4f vf17 = vmadd_xyz(acc, vf13, vf12);                             // 400be574
    acc = vopmula(vf15, vf12);                                           // 400be578
    vf15 = {acc.x, acc.y, acc.z, vf15.w};                                // 400be57c
    vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};  // 400be580 vsub.xyz

    vf17 = vmove_yz(vf17, vf14);  // 400be584
    vf14 = vmove_y(vf14, vf16);   // 400be588
    vf16 = vmove_y(vf16, vf15);   // 400be58c
    vf15 = vmove_y(vf15, vf17);   // 400be590
    vf14 = vmove_z(vf14, vf15);   // 400be594
    vf15 = vmove_z(vf15, vf16);   // 400be598
    vf16 = vmove_z(vf16, vf17);   // 400be59c

    store(stackMat, vf14);      // 400be5a0
    store(stackMat + 4, vf15);  // 400be5a4
    store(stackMat + 8, vf16);  // 400be5a8
    vec4f vf4 = load(posPtr);   // 400be5ac
    vf4 = vmove_w(vf4, vf0);    // 400be5b0
    store(stackMat + 12, vf4);  // 400be5b4

    // 400be5b8..be5d4: iosScaleMatrixV(sp+0x40, sp, *(params+0x34) or All1Vector) -- three
    // arguments, a per-axis ROW scale of the quaternion matrix.
    const float* const scaleVec = static_cast<const uint32_t>(paramsObj->scalePtr) != 0
                                      ? reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<uint8_t>(
                                            static_cast<const uint32_t>(paramsObj->scalePtr)))
                                      : ::All1Vector;
    ::kernel::Mat4 scaledMat;
    ::kernel::iosScaleMatrixV(scaledMat, *reinterpret_cast<const ::kernel::Mat4*>(stackMat), scaleVec);

    // 400be5d8..be5f4: a0=s5 partition, a1=lc, a2=sp (the UNSCALED quaternion matrix),
    // a3=sp+0x40, t0=*(params+4), t1=*(params+0x3c).  $10 is set too (see GetCharacterClass
    // above) but 0x4026D5A0 never reads it, so the ported callee takes six.
    ::manager::allocInitTransformMatrices(partition, layout, reinterpret_cast<const uint8_t*>(stackMat),
                                          reinterpret_cast<uint8_t*>(&scaledMat), paramsObj->nodeCount,
                                          static_cast<const uint32_t>(paramsObj->matrixFlags));

    ::manager::initLayoutCollisionWork(  // 400be5f8..be604
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(params)), 1);

    // 400be608..be68c: two passes over the collision node blocks at *(lc+0x144) + n*0x110,
    // broadcasting the *(lc+0x15c) matrix array into each.  The count at lc+0x1b4 is read as
    // a SIGNED 16-bit value (400be620 `sll v0,v1,16` + `blez`, 400be66c/70 `sll`+`sra`).
    if (layoutObj->dispBlock.addr != 0) {
        for (int32_t pass = 0, rowBase = 0; pass < 2; ++pass, rowBase += 0x110) {
            const int32_t count = static_cast<int16_t>(static_cast<const uint16_t>(layoutObj->nbNodes));
            uint8_t* src = ::kernel::ps2mem::ps2ptr<uint8_t>(layoutObj->nodeMatrices4.addr);  // 400be624, per pass
            for (int32_t i = 0; i < count; ++i, src += 64) {
                // 400be644/4c: the +0x114 word is LOADED, not addressed.
                uint8_t* const nodeBlock =
                    ::kernel::ps2mem::ps2ptr<uint8_t>(layoutObj->dispBlock->packet10[pass].nodeMatrices);
                // 400be63c..be660: (i*4 + ((i+1) >> 6)) << 4 -- the (i+1) is the binary's.
                const int32_t off = (i * 4 + ((i + 1) >> 6)) << 4;
                ::kernel::iosCopyMatrix(  // a0 = dst, a1 = src
                    *reinterpret_cast<::kernel::Mat4*>(nodeBlock + off), *reinterpret_cast<const ::kernel::Mat4*>(src));
            }
        }
    }

    return 1;  // 400be694
}

// Exact port of InitLayoutObj (RETAIL MANAGER 0x40277078)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026E3F0 -- the body is initLayoutObjCore; cloth children and group adds follow it
// UPGRADED: mods -- InitLayoutObj is hookable
inline int InitLayoutObj(int32_t objAddr, int32_t paramsAddr) {
    AOM_MOD_HOOK(InitLayoutObj, objAddr, paramsAddr);
    ::manager::LayoutObjCreateParam* const paramsAddrObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutObjCreateParam>(static_cast<std::uint32_t>(paramsAddr));
    const int result = initLayoutObjCore(objAddr, paramsAddr);
    CreateClothChildLayoutObj(objAddr, static_cast<int32_t>(paramsAddrObj->clothModel.addr), 0);
    ::manager::LayoutClass* const lc =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objAddr)))));
    if (static_cast<int32_t>(lc->dispBlock.addr) != 0) {
        ::kernel::isysAddGroupWithLinkParam(
            objAddr, static_cast<int32_t>(reinterpret_cast<uintptr_t>(GetLayoutDispObjGroup())), 0, 0);
    }
    ::kernel::isysAddGroupWithLinkParam(objAddr, static_cast<int32_t>(reinterpret_cast<uintptr_t>(GetLayoutObjGroup())),
                                        0, 0);
    return result;
}

// Exact port of SaveLayoutObjGroupAllGeo (PREVIEW MANAGER 0x4026ED10)
void* GetLayoutObjGroup();  // 0x4027E100

// Exact port of SaveLayoutObjGroupAllGeo (PREVIEW MANAGER 0x4026ED10)
// UPGRADED: mods -- SaveLayoutObjGroupAllGeo is hookable
inline void SaveLayoutObjGroupAllGeo() {
    AOM_MOD_HOOK(SaveLayoutObjGroupAllGeo);
    const int32_t group = static_cast<int32_t>(reinterpret_cast<uintptr_t>(GetLayoutObjGroup()));
    int32_t lastObj = 0;                                  // 400bed24 s0 = 0
    int32_t cursor = ::kernel::isysGroupForFirst(group);  // 400bed2c
    if (cursor == 0) {                                    // 400bed38
        return;                                           // s0 still 0 -> 400bee18 plain ret
    }
    do {
        const int32_t obj = cursor;  // 400bed40 lw s0,0(s1) (host identity)
        lastObj = obj;

        uint8_t* const objp = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj));
        ::manager::LayoutClass* lc;  // 400bed48..400bedc0 jump table
        switch (reinterpret_cast<const ::kernel::IsysObj*>(objp)->type) {
        case ::kernel::kScriptCharObj:
        case ::kernel::kScriptAnimationObj:
        case ::kernel::kScriptLwsOrientObj:
            lc = &reinterpret_cast<::manager::ScriptCharObj*>(objp)
                      ->scriptCharacter20.character70.layout;  // 400bedb8/bc
            break;
        case ::kernel::kLayoutObj:
            lc = &reinterpret_cast<::manager::LayoutObj*>(objp)->layout20;  // 400bed78/7c
            break;
        case ::kernel::kScriptLayoutObj:
            lc = reinterpret_cast<::manager::LayoutClass*>(
                reinterpret_cast<uint8_t*>(&GetScriptLayoutClass(objp)->layout70));  // 400bed80..8c
            break;
        case ::kernel::kSCameraObj:  // 400bed90..9c
            lc = get_camera_obj_layout_class(dynamic_cast_to_camera_obj(objp));
            break;
        case ::kernel::kLightObj:
            lc = GetLightClass(objp);  // 400beda8/ac
            break;
        default:
            lc = nullptr;  // 400bedc0
            break;
        }

        if (lc != nullptr) {  // 400bedc4
            const int32_t cb = static_cast<int32_t>(lc->saveGeoFunc);
            if (cb != 0) {  // 400bedd0
                const int32_t cbArg = static_cast<int32_t>(lc->ownerObj.addr);
                ::kernel::isysCallObjCodeAddr(static_cast<uint32_t>(cb), cbArg);
            }
        }

        cursor = ::kernel::isysGroupForNext(cursor);  // 400bede4
    } while (cursor != 0);  // 400bedf0 (branch-likely)

    if (lastObj != 0) {                       // 400bedf8
        ::kernel::isysGroupForExit(lastObj);  // 400bee10 tail call
    }
}

}  // namespace manager
