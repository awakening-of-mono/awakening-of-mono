#pragma once
#include "scr_func_decls.h"
#include <cstdint>
#include "set_scr_gaze_status.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../scr_data_ctrl_work_struct.h"
#include "../scr_parent_relate_struct.h"
#include "../../../kernel/isys/sheet_header_struct.h"
#include "../../stage/stage_layout_struct.h"

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

namespace gamecore {

// Canonical spelling of the body at script/event_script.h (GAMECORE 0x40111700).
uint64_t nico_GetGeometryPointerAttr(void* geo);
inline void gStatGobjDispGflagSet(int statRecord);

// Exact port of SCRFuncSetGameFlagByGameObj (PREVIEW GAMECORE 0x401F6A78):
// UPGRADED: mods -- SCRFuncSetGameFlagByGameObj is hookable
inline void SCRFuncSetGameFlagByGameObj(uint32_t* handlePtr) {
    AOM_MOD_HOOK(SCRFuncSetGameFlagByGameObj, handlePtr);
    // First pointer resolution from handlePtr
    uint32_t offset1 = (*handlePtr) & ::kernel::ps2mem::kBackRefOffsetMask;
    intptr_t basePtr1 = 0;
    if (offset1 != 0) {
        basePtr1 = *reinterpret_cast<int*>(reinterpret_cast<intptr_t>(handlePtr) - offset1);
    }

    intptr_t resolvedPtr1 = 0;
    if (basePtr1 != 0) {
        if (static_cast<uint32_t>(basePtr1) == DldSysUndefSymbol) {
            resolvedPtr1 = 0;
        } else {
            resolvedPtr1 = static_cast<int>(reinterpret_cast<const ::kernel::SheetHeader*>(basePtr1)->dataAdrs);
        }
    }

    // Check if resolved pointer is valid and has data at +8
    if (resolvedPtr1 == 0)
        return;
    ::gamecore::GameObject* const gameObj = reinterpret_cast<::gamecore::GameObject*>(resolvedPtr1);
    if (gameObj->loadedObj == 0)
        return;

    uint32_t* dataPtr = reinterpret_cast<uint32_t*>(&gameObj->gobjStatRef);

    // Second pointer resolution from dataPtr
    uint32_t offset2 = (*dataPtr) & ::kernel::ps2mem::kBackRefOffsetMask;
    intptr_t basePtr2 = 0;
    if (offset2 != 0) {
        basePtr2 = *reinterpret_cast<int*>(reinterpret_cast<intptr_t>(dataPtr) - offset2);
    }

    intptr_t flagObjPtr = 0;
    if (basePtr2 != 0 && static_cast<uint32_t>(basePtr2) != DldSysUndefSymbol) {
        flagObjPtr = static_cast<int>(reinterpret_cast<const ::kernel::SheetHeader*>(basePtr2)->dataAdrs) +
                     (((*dataPtr) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                         static_cast<int>(reinterpret_cast<const ::kernel::SheetHeader*>(basePtr2)->type->recordSize);
    }

    if (flagObjPtr == 0)
        return;

    offset2 = (*dataPtr) & ::kernel::ps2mem::kBackRefOffsetMask;
    basePtr2 = 0;
    if (offset2 != 0) {
        basePtr2 = *reinterpret_cast<int*>(reinterpret_cast<intptr_t>(dataPtr) - offset2);
    }

    intptr_t gobjStatus = 0;
    if (basePtr2 != 0 && static_cast<uint32_t>(basePtr2) != DldSysUndefSymbol) {
        gobjStatus = static_cast<int>(reinterpret_cast<const ::kernel::SheetHeader*>(basePtr2)->dataAdrs) +
                     (((*dataPtr) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                         static_cast<int>(reinterpret_cast<const ::kernel::SheetHeader*>(basePtr2)->type->recordSize);
    }

    gStatGobjDispGflagSet(static_cast<int>(gobjStatus));  // 40218518 j gStatGobjDispGflagSet (tail)
}

// Exact port of SCRFuncParentRelateInit (RETAIL GAMECORE 0x40218630)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F6CB0 -- script control work offsets
// UPGRADED: mods -- SCRFuncParentRelateInit is hookable
inline void SCRFuncParentRelateInit(void* ctx) {
    AOM_MOD_HOOK(SCRFuncParentRelateInit, ctx);
    ::gamecore::SCRDataCtrlWork* ctrl = getSCRDataCtrlWork(ctx);
    ctrl->parentRelateEntry = 0;
    reinterpret_cast<uint32_t&>(ctrl->parentRelateTime) = 0;
}

inline int getPlayerColCont2(uint32_t param);
// Exact port of SCRFuncParentRelateMain (RETAIL GAMECORE 0x40218658)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F6CD8 -- script control work offsets
// UPGRADED: mods -- SCRFuncParentRelateMain is hookable
inline void SCRFuncParentRelateMain(uint64_t selfObj, uint32_t* parentRelateRef) {
    AOM_MOD_HOOK(SCRFuncParentRelateMain, selfObj, parentRelateRef);
    uintptr_t ctrlWork = reinterpret_cast<uintptr_t>(
        getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(selfObj))));
    ::gamecore::SCRDataCtrlWork* const ctrl = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(ctrlWork);
    float* relateTimer = &ctrl->parentRelateTime;
    float elapsed = *relateTimer + (gcGlobal()->animeDelta);
    *relateTimer = elapsed;

    if ((ctrl->parentRelateEntry == 0) ||
        (::kernel::ps2mem::ps2ptr<::gamecore::SCRParentRelate>(static_cast<std::uint32_t>(ctrl->parentRelateEntry))
             ->relateTime <= elapsed)) {
        uint32_t relOffset = *parentRelateRef & ::kernel::ps2mem::kBackRefOffsetMask;
        intptr_t sheet =
            (relOffset == 0) ? 0 : *reinterpret_cast<int*>(reinterpret_cast<char*>(parentRelateRef) - relOffset);
        intptr_t entryAddr;
        if ((sheet == 0) || (static_cast<uint32_t>(sheet) == DldSysUndefSymbol)) {
            entryAddr = 0;
        } else {
            entryAddr = static_cast<int>(reinterpret_cast<::kernel::SheetHeader*>(sheet)->dataAdrs);
        }

        relOffset = *parentRelateRef & ::kernel::ps2mem::kBackRefOffsetMask;
        intptr_t sheetAgain =
            (relOffset == 0) ? 0 : *reinterpret_cast<int*>(reinterpret_cast<char*>(parentRelateRef) - relOffset);
        intptr_t entryCount;
        if ((sheetAgain == 0) || (static_cast<uint32_t>(sheetAgain) == DldSysUndefSymbol)) {
            entryCount = 0;
        } else {
            entryCount = static_cast<int>(reinterpret_cast<::kernel::SheetHeader*>(sheetAgain)->count);
        }

        intptr_t matched = 0;  // 401f6d98 s4 = 0
        for (intptr_t i = 0; i < entryCount; i++, entryAddr += 0x20) {
            const ::gamecore::SCRParentRelate* const relate = reinterpret_cast<::gamecore::SCRParentRelate*>(entryAddr);
            if ((static_cast<int64_t>(relate->colStatus0) == -1) && (static_cast<int64_t>(relate->colStatus1) == -1)) {
                matched = entryAddr;  // 401f6df8
                break;
            }
            int32_t colCont = getPlayerColCont2(ctrl->playerObj.addr);
            std::int32_t colStatus = ColCont2_IsColStatus(colCont, relate->colStatus0, relate->colStatus1);
            if (colStatus != 0) {
                matched = entryAddr;  // 401f6e1c
                break;
            }
        }

        if ((matched != 0) && (matched != ctrl->parentRelateEntry)) {
            *relateTimer = 0.0f;
            ctrl->parentRelateEntry = static_cast<int>(matched);
            setSCRGazeStatus(selfObj, static_cast<int>(ctrlWork),
                             static_cast<int>(matched) +
                                 static_cast<int>(offsetof(::gamecore::SCRParentRelate, gazeStatus)));
        }
    }
}

// Exact port of SCRFuncCheckColAndSendKey (PREVIEW GAMECORE 0x401F6FD0):
// UPGRADED: mods -- SCRFuncCheckColAndSendKey is hookable
// UNRECOVERABLE: the PS2 EABI draws GPR and FP argument registers from INDEPENDENT pools, so the
// position of `distThreshold` among the integer parameters is not decidable from the disassembly.
// The CHOICE below keeps it third, as the previous signature had it; there are no call sites in
// this tree (grep over src/ finds only this definition), so nothing depends on the choice yet.
inline void SCRFuncCheckColAndSendKey(uint32_t obj, uint32_t rangeMin, float distThreshold, uint64_t colAttrMask,
                                      uint64_t rangeBaseAttr, uint8_t* keyTableRef) {
    AOM_MOD_HOOK(SCRFuncCheckColAndSendKey, obj, rangeMin, distThreshold, colAttrMask, rangeBaseAttr, keyTableRef);
#include "../../../kernel/math/vu0_intrinsics.h"
    using namespace vu0;

    // Stack frame (224 bytes)
    // In a ps2mem partition: sp+48 reaches nico_GetGeometryPointerAttr as a 32-bit word.
    static thread_local const std::uintptr_t s_sp = ::kernel::ps2mem::createPartition(224, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_sp);
    uint8_t* sp_16 = sp + 16;
    uint8_t* sp_32 = sp + 32;
    uint8_t* sp_48 = sp + 48;
    uint8_t* sp_112 = sp + 112;
    uint8_t* sp_128 = sp + 128;

    void* workBase = getSCRDataCtrlWork(::kernel::ps2mem::ps2ptr<void>(obj));
    uint8_t* work = static_cast<uint8_t*>(workBase);
    uint8_t* s0_colObj = reinterpret_cast<uint8_t*>(getPassageWork(workBase, 0));
    if (s0_colObj == nullptr) {
        return;
    }

    // Get object position
    ::manager::LayoutClass* geom =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    vec4f objPos = load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(geom->posPtr.addr)));
    store(sp_16, objPos);

    // Load collision object position
    vec4f colPos = load(s0_colObj);
    store(sp_32, colPos);

    *reinterpret_cast<uint64_t*>(sp_128) = colAttrMask;
    *reinterpret_cast<uint64_t*>(sp_128 + 8) = rangeBaseAttr;

    uint8_t* worldParams = reinterpret_cast<uint8_t*>(&gcGlobal()->bossColiGroup);

    int colResult = static_cast<int>(::manager::ClipCollisionDirectCallBack(
        reinterpret_cast<int32_t*>(sp_48), reinterpret_cast<float*>(sp_16), reinterpret_cast<float*>(sp_32),
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(worldParams)), nullptr, nullptr, nullptr, nullptr, sp_128));
    if (colResult == 0) {
        return;
    }

    // VU0: Compute 3D distance between positions
    vec4f vf5 = load(sp_16);
    vec4f vf6 = load(sp_112);
    vec4f vf7 = vsub(vf5, vf6);  // vf7 = vf5 - vf6
    vf7 = vmul(vf7, vf7);        // vf7 = vf7Â² (square components)

    // Dot product: sum all three components
    vec4f ACC = vmulabc_x(VF00, vf7);  // ACC = vf7.x
    ACC = vmaddabc_y(ACC, VF00, vf7);  // ACC += vf7.y
    vf7 = vmaddbc_z(ACC, VF00, vf7);   // vf7 = ACC + vf7.z

    float distance = vsqrt(vf7.w);  // 0x401f70b0 vsqrt Q,vf7w

    // Check if distance exceeds threshold
    if (distThreshold < distance) {
        return;
    }

    // Extract object reference from parameter (offset masking pattern).
    // 0x401f70cc `lw a2,0(s4)` -- s4 is the NINTH incoming slot, not t0.
    uint32_t paramVal = *reinterpret_cast<uint32_t*>(keyTableRef);
    uint32_t mask = ::kernel::ps2mem::kBackRefOffsetMask;
    uint32_t offset = paramVal & mask;
    uint8_t* objRef = nullptr;
    if (offset != 0) {
        objRef = reinterpret_cast<uint8_t*>(
            static_cast<uintptr_t>(*reinterpret_cast<const uint32_t*>(keyTableRef - offset)));  // 401f70e8 lw
    }

    uint8_t* s0_objData = nullptr;
    if (objRef != nullptr) {
        if (objRef != reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(DldSysUndefSymbol))) {
            // Extract index from high bits
            uint32_t index = (paramVal >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            const ::kernel::SheetHeader* const sheet = reinterpret_cast<const ::kernel::SheetHeader*>(objRef);
            const ::kernel::SheetType* geomPtr = sheet->type.get();  // 401f7108 lw
            uint32_t geomCount = geomPtr->recordSize;
            uint8_t* dataBase = ::kernel::ps2mem::ps2ptr<uint8_t>(sheet->dataAdrs);  // 401f7110 lw
            s0_objData = dataBase + (index * geomCount);
        }
    }

    // Get collision result. 0x401f712c `jal 0x40111700`, delay slot `daddu a0,s5,zero` (sp+48).
    uint64_t colData = nico_GetGeometryPointerAttr(sp_48);

    int64_t range1 = static_cast<int64_t>(rangeBaseAttr) >> 47;
    int64_t range2 = static_cast<int64_t>((colData & colAttrMask) >> 47);
    int64_t rangeDiff = range2 - range1;  // 0x401f7144 dsubu v1,v0,v1

    if (s0_objData == nullptr) {  // 0x401f7140 beq s0,zero
        return;
    }

    if (rangeDiff < 0) {  // 0x401f7148 bltz v1
        return;
    }

    if (rangeDiff >= static_cast<int64_t>(rangeMin)) {  // 0x401f714c slt v0,v1,s6 (SIGNED)
        return;
    }

    // Send key event.  0x401f7158 `dsll32 v1,v1,0` + 0x401f715c `dsra32 v1,v1,0` RE-SIGN-EXTEND
    // the low word of the difference before 0x401f7164-6c multiply it by 12 (sll 1 / addu / sll 2)
    // -- the two range tests above use the un-re-extended value, the index does not.
    int64_t keyIndex = static_cast<int32_t>(rangeDiff);
    uint32_t* dataPtr = reinterpret_cast<uint32_t*>(s0_objData + (keyIndex * 12));
    uint32_t key = dataPtr[1];
    ::manager::CharaCtrlSetScriptCtrlStatus(::kernel::ps2mem::ps2ptr<void>(obj), key);
}
}  // namespace gamecore
