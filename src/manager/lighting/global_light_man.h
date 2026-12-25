#pragma once

#include <cstdint>
#include "light_col_man_struct.h"

namespace manager {

inline int32_t GetLightColMan();
// Exact port of AddGlLightMan (RETAIL MANAGER 0x4027D648)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402752F0 -- a light taken from the free pool is created available (+0x144 = 1)
// UPGRADED: mods -- AddGlLightMan is hookable
inline int32_t AddGlLightMan(int32_t* param1, uint8_t* lightData) {
    AOM_MOD_HOOK(AddGlLightMan, param1, lightData);
    // Hardcoded callees (from disassembly jal targets)
    extern int32_t managerToKernelBridge(int32_t, int32_t*, uint8_t*);  // matchLight at 0x40274e68

    // KERNEL imports (jal targets in 0x4001xxxx range)
    // Note: isysGroupFor* on host return the object pointer directly (PS2's lw at +0 already applied)

    // 0x400c5328-30: Get light manager singleton
    int32_t mgr = GetLightColMan();
    ::manager::LightColMan* const mgrObj =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(mgr));

    // 0x400c5334-40: Two-pass search (active list, then free pool)
    bool found = false;      // s6 tracks if found
    int32_t foundClass = 0;  // Result to return

    for (int32_t pass = 0; pass < 2; pass++) {
        if (found)
            break;

        // 0x400c5350-64: Select list offset based on pass
        int32_t listOffset =
            (pass == 0) ? static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&mgrObj->globalLightGroup518))
                        : static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&mgrObj->globalLightFreeGroup));

        // 0x400c5360-68: Get first link in list
        int32_t link = static_cast<int32_t>(::kernel::isysGroupForFirst(listOffset));
        if (link == 0) {
            continue;  // Empty list, try next pass
        }

        // 0x400c5378-7c: s3 = object pointer from link
        int32_t obj = link;  // Host isysGroupForFirst already returns objDataPtr

        while (true) {
            // 0x400c5388-94: Check if object type is 0x19 (global light)
            const bool isGlobalLight =
                ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type ==
                ::kernel::kGlobalLightObj;
            ::manager::GlobalLightClass* const glc =
                isGlobalLight ? &::kernel::ps2mem::ps2ptr<::manager::GlobalLightObj>(static_cast<std::uint32_t>(obj))
                                     ->globalLight20
                              : ::kernel::ps2mem::ps2ptr<::manager::GlobalLightClass>(0u);
            const int32_t lightClass = isGlobalLight ? static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(glc)) : 0;

            // 0x400c5394-a0: Get mgr again for pass 1 initialization
            int32_t mgrCheck = GetLightColMan();
            ::manager::LightColMan* const mgrCheckObj =
                ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(mgrCheck));

            // 0x400c539c-40c: Pass 1 - initialize light slots
            if (pass == 1) {
                // 0x400c53a4-c8: Initialize 3 light slots (loop i=2..0)
                for (int32_t i = 2; i >= 0; i--) {
                    glc->slots[i].flags = 0;
                    glc->slots[i].slotId = 3;
                }

                // 0x400c53cc-f0: Initialize light class fields
                glc->flags = 0;
                glc->name.addr = static_cast<std::uint32_t>(param1[1]);  // Name pointer
                glc->lightNum = 0;
                glc->distantLightNum = 0;
                glc->available = 1;  // 4027d74c, the jal's delay slot

                // 0x400c53ec-400: Move to active and add to free lists
                ::kernel::isysAddGroupWithLinkParam(
                    obj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&mgrCheckObj->globalLightGroup518)), 0,
                    0);
                ::kernel::_isysDeleteGroup(
                    obj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&mgrCheckObj->globalLightFreeGroup)), 0);

                // 0x400c5404-c: Set enable flag
                glc->flags |= kGlobalLightInUse;
            }

            // 0x400c5410-1c: Compare light names using strcmp
            extern int32_t strcmp(const char*, const char*);
            int32_t namePtr1 = static_cast<int32_t>(glc->name.addr);
            int32_t namePtr2 = param1[1];
            int32_t cmpResult = strcmp(::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(namePtr1)),
                                       ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(namePtr2)));

            // 0x400c541c-38: If names match, call matchLight
            if (cmpResult == 0) {
                int32_t matched = managerToKernelBridge(lightClass, param1, lightData);
                if (matched != 0) {
                    found = true;
                    foundClass = lightClass;
                    break;
                }
            }

            // 0x400c5450-60: Get next link in list
            link = static_cast<int32_t>(::kernel::isysGroupForNext(link));
            if (link == 0)
                break;
            obj = link;
        }

        // 0x400c5464-74: If we had an object, exit the group
        if (obj != 0) {
            ::kernel::isysGroupForExit(obj);
        }
    }

    // 0x400c5484-98: Set dirty flag and return result
    int32_t result = found ? foundClass : 0;
    mgrObj->dirtyFlags |= ::manager::kLightColGlobalAdded;
    return result;
}

// Exact port of DeleteGlobalLight (PREVIEW MANAGER 0x402754C8):
// UPGRADED: mods -- DeleteGlobalLight is hookable
inline void DeleteGlobalLight(int32_t lightObjAddr) {
    AOM_MOD_HOOK(DeleteGlobalLight, lightObjAddr);
    int32_t baseAddr = GetLightColMan();
    ::manager::LightColMan* const baseAddrObj =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(baseAddr));
    std::int32_t listNode = ::kernel::isysGroupForFirst(
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&baseAddrObj->globalLightActiveGroup)));
    int32_t nodeAddr = 0;

    if (listNode != 0) {
        nodeAddr = listNode;

        while (true) {
            ::manager::GlobalLightClass* const glc =
                (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(nodeAddr))->type ==
                 ::kernel::kGlobalLightObj)
                    ? &::kernel::ps2mem::ps2ptr<::manager::GlobalLightObj>(static_cast<std::uint32_t>(nodeAddr))
                           ->globalLight20
                    : nullptr;

            // Found the matching light object
            if ((glc != nullptr) && (lightObjAddr == static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(glc)))) {
                // Clear the light enable flag at +0x110
                glc->flags = 0;

                // Remove from both linked lists
                isysAddGroupWithLinkParam(
                    nodeAddr,
                    static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&baseAddrObj->globalLightFreeGroup)), 0, 0);
                ::kernel::_isysDeleteGroup(
                    nodeAddr,
                    static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&baseAddrObj->globalLightActiveGroup)), 0);

                // Clear light slots, going backwards
                int32_t slotIndex = 2;
                ::manager::GlobalLightSlot* slotPtr = &glc->slots[2];
                do {
                    slotIndex = slotIndex - 1;
                    slotPtr->flags = 0;
                    slotPtr = slotPtr - 1;
                } while (-1 < slotIndex);

                break;
            }

            // Move to next node in list
            listNode = ::kernel::isysGroupForNext(listNode);
            if (listNode == 0)
                break;
            nodeAddr = listNode;  // Host returns objDataPtr directly
        }
    }

    if (nodeAddr != 0) {                       // 400c55ac beq s1,zero
        ::kernel::isysGroupForExit(nodeAddr);  // 400c55b4
    }

    // Set dirty flag (bit 2) at base+0x52c
    baseAddrObj->dirtyFlags |= ::manager::kLightColDeleted;
}

// Exact port of InitGameLightClass (PREVIEW MANAGER 0x40274E20)
// UPGRADED: mods -- InitGameLightClass is hookable
// UNRECOVERABLE: the ARITY. The body touches no argument register, and a scan of every `j`/`jal`
// in MANAGER and GAMECORE (both the direct 0x40274E20 encoding and the -0x200000 cross-module
// form) finds ZERO call sites, so nothing constrains it. Declared with no parameters, and the
// tie-breaker is exactly that: no caller exists to disagree, and adding invented parameters
// would be a guess that a future caller would then be written against. If a call site turns up,
// its argument setup decides this -- take it over this declaration.
inline void InitGameLightClass() {
    AOM_MOD_HOOK(InitGameLightClass);
    // 400C4E20 `jr ra` / 400C4E24 `nop` -- intentionally empty.
}

// Exact port of ForceGameLightFlagEnvelope (PREVIEW MANAGER 0x40274BC0)
// UPGRADED: mods -- ForceGameLightFlagEnvelope is hookable
inline void ForceGameLightFlagEnvelope(uint8_t* gameLight) {
    AOM_MOD_HOOK(ForceGameLightFlagEnvelope, gameLight);
    ::manager::GameLightClass* const gl = reinterpret_cast<::manager::GameLightClass*>(gameLight);
    uint32_t flags = gl->flags;   // 400C4BC0
    flags |= kGameLightEnvelope;  // 400C4BD0
    flags &= ~kGameLightFixed;    // 400C4BD4
    gl->flags = flags;            // 400C4BDC
}

// Exact port of ForceGlobalLightFlagEnvelope (PREVIEW MANAGER 0x402761E0)
// UPGRADED: mods -- ForceGlobalLightFlagEnvelope is hookable
inline void ForceGlobalLightFlagEnvelope(uint8_t* globalLight) {
    AOM_MOD_HOOK(ForceGlobalLightFlagEnvelope, globalLight);
    ::manager::GlobalLightClass* const glc = reinterpret_cast<::manager::GlobalLightClass*>(globalLight);
    uint32_t flags = glc->flags;    // 400C61E0
    flags |= kGlobalLightEnvelope;  // 400C61F0
    flags &= ~kGlobalLightFixed;    // 400C61F4
    glc->flags = flags;             // 400C61FC
}

}  // namespace manager
