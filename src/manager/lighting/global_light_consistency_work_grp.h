#pragma once

#include <cstdint>
#include <cstring>
#include "light_col_man_struct.h"

// Exact port of initGlobalLightConsistencyWork (PREVIEW MANAGER 0x402755F0)
// Name invented: not in the binary
// UPGRADED: mods -- initGlobalLightConsistencyWork is hookable
extern "C" inline void initGlobalLightConsistencyWork(int32_t lightClass) {
    AOM_MOD_HOOK(initGlobalLightConsistencyWork, lightClass);
    ::manager::GlobalLightClass* const base =
        ::kernel::ps2mem::ps2ptr<::manager::GlobalLightClass>(static_cast<std::uint32_t>(lightClass));
    if (base->distantLightNum <= 1)
        return;                                                       // 400c5600
    for (int32_t i = 1; i < base->distantLightNum; i++) {             // t8; re-read 400c5738
        ::manager::GlobalLightSlot key;                               // sp+0..0x3f
        std::memcpy(&key, &base->slots[i], 0x40);                     // 400c5610..400c5654
        float keyF = key.brightnessWeight;                            // 400c565c
        int32_t j = i - 1;                                            // t4
        while (j >= 0 &&                                              // 400c5650/400c56c8 bltz
               base->slots[j].brightnessWeight < keyF) {              // 400c5668/400c56d4 c.olt.s
            std::memcpy(&base->slots[j + 1], &base->slots[j], 0x40);  // 400c567c..400c56c4 shift
            j--;
        }
        std::memcpy(&base->slots[j + 1], &key, 0x40);  // 400c56f0..400c5734 insert
    }
}

namespace manager {

// Exact port of GlobalLightConsistencyWorkGrp (PREVIEW MANAGER 0x40275750)
// UPGRADED: mods -- GlobalLightConsistencyWorkGrp is hookable
inline void GlobalLightConsistencyWorkGrp() {
    AOM_MOD_HOOK(GlobalLightConsistencyWorkGrp);
    bool anyMoved = false;           // s5
    int32_t mgr = GetLightColMan();  // 400c5780  s3
    ::manager::LightColMan* const mgrObj =
        ::kernel::ps2mem::ps2ptr<::manager::LightColMan>(static_cast<std::uint32_t>(mgr));
    int32_t node = ::kernel::isysGroupForFirst(
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&mgrObj->globalLightGroup518)));  // 400c5794  s1
    int32_t obj = 0;                                                                            // s2
    if (node != 0) {
        do {
            obj = node;                               // 400c57b4 (identity)
            ::manager::GlobalLightClass* const glc =  // s0
                (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type ==
                 ::kernel::kGlobalLightObj)
                    ? &::kernel::ps2mem::ps2ptr<::manager::GlobalLightObj>(static_cast<std::uint32_t>(obj))
                           ->globalLight20
                    : nullptr;  // 400c57c8 movz
            const int32_t lightClass = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(glc));
            uint32_t flags = (glc != nullptr) ? glc->flags  // 400c57cc
                                              : 0;          // (boundary guard, see banner)
            bool moved = false;                             // a1
            if ((flags & kGlobalLightVolumeReady) == kGlobalLightVolumeReady &&
                (flags & kGlobalLightAllLights) != 0) {  // 400c57d8/57e0
                isysAddGroupWithLinkParam(
                    obj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&mgrObj->globalLightActiveGroup)), 0,
                    0);  // 400c57f0
                ::kernel::_isysDeleteGroup(
                    obj, static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&mgrObj->globalLightGroup518)),
                    0);        // 400c5800
                moved = true;  // 400c5808
            }
            if (moved) {                                             // 400c580c
                anyMoved = true;                                     // 400c5824 (delay, always)
                uint32_t f = glc->flags;                             // 400c5814
                if ((f & kGlobalLightEnvelope) == 0) {               // 400c5820
                    glc->flags = f | kGlobalLightFixed;              // 400c5834 (delay, always)
                    if (glc->distantLightNum >= 2) {                 // 400c582c
                        initGlobalLightConsistencyWork(lightClass);  // 400c5838
                    }
                } else if (glc->distantLightNum >= 2) {          // 400c584c
                    initGlobalLightConsistencyWork(lightClass);  // 400c5858
                }
            }
            node = ::kernel::isysGroupForNext(node);  // 400c5864
        } while (node != 0);  // 400c5870 bnel
    }
    if (obj != 0) {
        ::kernel::isysGroupForExit(obj);  // 400c5880
    }
    if (anyMoved) {
        mgrObj->dirtyFlags |= ::manager::kLightColGlobalAdded;  // 400c5890
    }
}

}  // namespace manager
