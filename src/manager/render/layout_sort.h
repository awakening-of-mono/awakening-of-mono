#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../geometry/layout_class_struct.h"
#include "../lighting/light_col_man_struct.h"

namespace kernel {
int32_t isysGroupForFirst(int32_t groupId);                  // 0x40019690
int32_t isysGroupForNext(int32_t prevObjPtr);                // 0x40019c50
void isysGroupForExit(int32_t objPtr);                       // 0x40019d38
inline float iosCalcFColorToBrightness(const float* color);  // 0x40011B98
}

namespace manager {

// Exact port of InitLayoutObjMatrix (RETAIL MANAGER 0x4027B0C8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40272D88 -- material block flags +0x280 -> +0x260
// UPGRADED: mods -- InitLayoutObjMatrix is hookable
inline void InitLayoutObjMatrix(void* a0 /*a0 — set up by the caller, never read by 0x40272d88*/) {
    AOM_MOD_HOOK(InitLayoutObjMatrix, a0);
    extern int32_t objectManagerResourceInfo;
    const int32_t group = objectManagerResourceInfo + 0x10;

    int32_t lastNodeObj = 0;  // s1, zeroed at 400c2da0

    // 400c2da8: s0 = isysGroupForFirst(group, 0)  (KERNEL 0x40019690)
    int32_t node = ::kernel::isysGroupForFirst(group);  // s0

    if (node != 0) {                      // 400c2db4
        const int64_t kClearBit9 = -513;  // 400c2db8: s2 = ~0x200
        // 400c2dbc `lw s1,0(s0)` is node->obj, already folded: the host iterators return the object.
        lastNodeObj = node;

        for (;;) {
            // 400c2dc0: a3 = GetLayoutClass(s1)  (0x4026f1a0)
            ::manager::LayoutClass* const layoutClass =
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lastNodeObj)));
            if (layoutClass != 0) {  // 400c2dd0
                // 400c2dd8: a2 = *(int32_t*)(lc + 0x144)
                int32_t matBlk = static_cast<int32_t>(layoutClass->dispBlock.addr);
                if (matBlk != 0) {  // 400c2ddc
                    auto* const flagsPtr = reinterpret_cast<int64_t*>(
                        &::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(matBlk))->dispFlags);
                    int64_t flags = *flagsPtr;  // 400c2de4: ld v1,608(a2)
                    // 400c2de8-400c2e00: bit 9 := !bit 9
                    const int64_t oldBit9 = (flags >> 9) & 0xffff;  // dsrl 9 ; andi 0xffff
                    const int64_t newBit9 = (~oldBit9) & 1;         // nor zero ; andi 1
                    flags = (flags & kClearBit9) | (newBit9 << 9);  // and s2 ; dsll 9 ; or
                    *flagsPtr = flags;                              // 400c2e04: sd v1,608(a2)

                    // 400c2e08: a2 reloaded from *(lc + 0x144)
                    matBlk = static_cast<int32_t>(layoutClass->dispBlock.addr);
                    // 400c2e0c-400c2e1c: v1 = (*(int64_t*)(a2 + 0x260) >> 9) & 1
                    const int32_t bit9 =
                        static_cast<int32_t>((static_cast<int64_t>(::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(
                                                                       static_cast<uint32_t>(matBlk))
                                                                       ->dispFlags) >>
                                              9) &
                                             1);
                    // 400c2e20-400c2e34: *(a2 + 0x0c) = a2 + bit9 * 0x110 + 0x10
                    //   (sll 4 -> *16, addu -> *17, sll 4 -> *272 == 0x110)
                    ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(matBlk))
                        ->currentPacket.addr = static_cast<uint32_t>(matBlk + (((bit9 << 4) + bit9) << 4) + 0x10);
                }
            }

            // 400c2e38: s0 = isysGroupForNext(node, 0)  (KERNEL 0x40019c50)
            node = ::kernel::isysGroupForNext(node);
            if (node == 0)
                break;           // 400c2e44 bnel (branch-likely)
            lastNodeObj = node;  // 400c2e48 delay slot
        }
    }

    if (lastNodeObj != 0) {  // 400c2e4c
        ::kernel::isysGroupForExit(lastNodeObj);
    }
}

void* CreateSortList(int32_t size, int32_t param, float divisor);

// Exact port of initSortDisplayObj (PREVIEW MANAGER 0x40272F98)
// UPGRADED: mods -- initSortDisplayObj is hookable
inline void initSortDisplayObj() {
    AOM_MOD_HOOK(initSortDisplayObj);
    int32_t* const sortList1 = &sortDisplayList1();
    int32_t* const sortList2 = &sortDisplayList2();
    if (*sortList1 == 0)
        *sortList1 = static_cast<int32_t>(reinterpret_cast<uintptr_t>(CreateSortList(10, 1, 200.0f)));
    if (*sortList2 == 0)
        *sortList2 = static_cast<int32_t>(reinterpret_cast<uintptr_t>(CreateSortList(10, 1, 200.0f)));
}

void DeleteSortList(uint8_t** obj);

// Exact port of deleteSortLayoutObj (PREVIEW MANAGER 0x40273010)
// UPGRADED: mods -- deleteSortLayoutObj is hookable
inline void deleteSortLayoutObj() {
    AOM_MOD_HOOK(deleteSortLayoutObj);
    const uint32_t sortList1 = reinterpret_cast<uint32_t&>(sortDisplayList1());
    if (sortList1 != 0)
        DeleteSortList(::kernel::ps2mem::ps2ptr<uint8_t*>(sortList1));
    const uint32_t sortList2 = reinterpret_cast<uint32_t&>(sortDisplayList2());
    if (sortList2 != 0)
        DeleteSortList(::kernel::ps2mem::ps2ptr<uint8_t*>(sortList2));
}

::manager::GlobalLightClass* GetGlobalLightClass(int objPtr);  // 0x40276080
::manager::GameLightClass* GetGameLightClass(int objPtr);      // 0x40274a58
void ForceDelGameLighObj(uint8_t* obj);                        // 0x40274da8

// Exact port of LoopExecPreLightColMan (PREVIEW MANAGER 0x402732c8):
// UPGRADED: mods -- LoopExecPreLightColMan is hookable
inline void LoopExecPreLightColMan() {
    AOM_MOD_HOOK(LoopExecPreLightColMan);
    ::kernel::iosMemToSprDmaAdrCopy(::manager::lightColManWork(), 0xbdu, 0x70000000u);
    ::manager::LightColMan* const sprBase =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(0x70000000u));
    const int32_t sprActiveGroup =
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&sprBase->globalLightActiveGroup));
    const int32_t sprGameGroup = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&sprBase->gameLightActiveGroup));
    reinterpret_cast<int32_t&>(::lightColMan()) = 0x70000000;
    ::kernel::iosSrpWaitDMA();

    uint32_t& dirty = sprBase->dirtyFlags;
    if ((dirty & ::manager::kLightColDirtyMask) != 0) {
        if ((dirty & (::manager::kLightColDeleted | ::manager::kLightColGameDeleted)) != 0) {
            if ((dirty & ::manager::kLightColDeleted) != 0) {  // 400c3328: global lights
                int32_t last = 0;
                for (int32_t o = ::kernel::isysGroupForFirst(sprActiveGroup); o != 0;
                     o = ::kernel::isysGroupForNext(o)) {
                    last = o;
                    if ((::kernel::ps2mem::ps2ptr<::manager::GlobalLightClass>(
                             static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetGlobalLightClass(o))))
                             ->flags &
                         0x80000) != 0)
                        ForceDelGlobalLighObj(
                            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(o))));
                }
                if (last)
                    ::kernel::isysGroupForExit(last);
            }
            if ((dirty & ::manager::kLightColGameDeleted) != 0) {  // 400c33ac: game lights
                int32_t last = 0;
                for (int32_t o = ::kernel::isysGroupForFirst(sprGameGroup); o != 0; o = ::kernel::isysGroupForNext(o)) {
                    last = o;
                    if ((::kernel::ps2mem::ps2ptr<::manager::GameLightClass>(
                             static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetGameLightClass(o))))
                             ->flags &
                         0x80000) != 0)
                        ForceDelGameLighObj(
                            reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(o))));
                }
                if (last)
                    ::kernel::isysGroupForExit(last);
            }
        }
        {
            int32_t cnt = 0, last = 0;
            for (int32_t o = ::kernel::isysGroupForFirst(sprActiveGroup); o != 0; o = ::kernel::isysGroupForNext(o)) {
                last = o;
                sprBase->globalLights[cnt++].addr =
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetGlobalLightClass(o)));
            }
            if (last)
                ::kernel::isysGroupForExit(last);
            sprBase->globalLightCount = cnt;
        }
        {
            int32_t cnt = 0, last = 0;
            for (int32_t o = ::kernel::isysGroupForFirst(sprGameGroup); o != 0; o = ::kernel::isysGroupForNext(o)) {
                last = o;
                sprBase->gameLights[cnt++].addr =
                    static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(GetGameLightClass(o)));
            }
            if (last)
                ::kernel::isysGroupForExit(last);
            sprBase->gameLightCount = cnt;
        }
    }
    dirty &= ~::manager::kLightColDirtyMask;
}

// Exact port of getSubObjDispSw (PREVIEW MANAGER 0x40273070)
// UPGRADED: mods -- getSubObjDispSw is hookable
inline int* getSubObjDispSw() {
    AOM_MOD_HOOK(getSubObjDispSw);
    return &::subObjDispSw();
}

// Exact port of motionBlurTestType (PREVIEW MANAGER 0x40273090)
// UPGRADED: mods -- motionBlurTestType is hookable
inline int32_t* motionBlurTestType() {
    AOM_MOD_HOOK(motionBlurTestType);
    return ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::motionBlurTestType));
}

// Exact port of GetAmbientBrightnessOfLayoutObject (RETAIL MANAGER 0x4027B430)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40273148 -- material block flags +0x260; a hidden (bit 4) object reads 0; no null test
// UPGRADED: mods -- GetAmbientBrightnessOfLayoutObject is hookable
// The binary tests neither GetLayoutClass's result nor +0x144; a 0 reads from page 0.
inline float GetAmbientBrightnessOfLayoutObject(int32_t objId) {
    AOM_MOD_HOOK(GetAmbientBrightnessOfLayoutObject, objId);
    const ::manager::LayoutClass* layout = ::kernel::ps2mem::ps2ptr<const ::manager::LayoutClass>(static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objId))))));
    const uint32_t sub = layout->dispBlock.addr;  // 4027b440
    const ::manager::DispModelClass* subP = ::kernel::ps2mem::ps2ptr<const ::manager::DispModelClass>(sub);
    const uint64_t flags = subP->dispFlags;
    if ((flags & ::manager::kDispModelHidden) != 0 || (flags & ::manager::kDispModelLightCalc) == 0)
        return 0.0f;
    const uint32_t color = subP->currentPacket.addr + 0x80u;
    return ::kernel::iosCalcFColorToBrightness(::kernel::ps2mem::ps2ptr<const float>(color));
}

}  // namespace manager

#include "../model/shadow_model_init.h"
#include "../tex/tex_set_model_name.h"
#include "../model/layout_obj_model.h"
#include "../model/set_display_model_near_clipping_switch.h"
#include "../model/model_clip_project_and_distance.h"
#include "../model/reflection_gs_blit_setup.h"
#include "../motion/motion_includes.h"
// === end transitional wrapper ===
