#pragma once

#include <cstdint>
#include "../character/script_class_struct.h"
#include "../motion/anim_obj_def_struct.h"

namespace manager {

int GetTwoWayLinkNext(int linkNode);  // 0x402C1420 == *(node+4)
int GetTwoWayLinkData(int linkNode);  // 0x402C1440 == *(node+8)
uint8_t* SetLayoutObjAccessSwitchThisObjOnly(uint8_t* obj, int flag);  // 0x402702B8
void SetFogColAvailableFlag(uint8_t* obj, uint32_t flag);  // 0x4026B618 == *(obj+0x80)=flag

// SetLayoutObjAccessSwitch (0x4026EE30)
int32_t SetLayoutObjAccessSwitch(int32_t obj, int32_t flag);
void SetScriptAnimationObjAccessSwitch(int32_t obj, int32_t flag);

// Exact port of SetScriptAnimationObjAccessSwitch (RETAIL MANAGER 0x40288C10)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40280A90 -- script-anim class offsets
// UPGRADED: mods -- SetScriptAnimationObjAccessSwitch is hookable
inline void SetScriptAnimationObjAccessSwitch(int32_t obj, int32_t flag) {
    AOM_MOD_HOOK(SetScriptAnimationObjAccessSwitch, obj, flag);
    // base = movz(obj+0x20, type^0x0d): obj+0x20 when type==0x0d else 0.
    uint8_t type = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type;
    int32_t base = (type == ::kernel::kScriptAnimationObj) ? (obj + 0x20) : 0;

    // Play-state gate: 1 (stopped) jumps straight to the child pass.
    bool doChannels = true;
    int8_t mode = ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationClass>(static_cast<std::uint32_t>(base))->playMode;
    if (mode == 1) {
        doChannels = false;
    } else {
        // 0x400d0ae0/ae8: ThisObjOnly applies the flag to obj's own layout class; if it
        // reports "no change" (return 0) the channel loop is skipped.
        if (SetLayoutObjAccessSwitchThisObjOnly(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)), flag) ==
            0) {
            doChannels = false;
        }
    }

    if (doChannels) {
        // 0x400d0b00..b80: per-channel sub-object pass.
        int32_t ch =
            ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationClass>(static_cast<std::uint32_t>(base))->animDefClass;
        int32_t n = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(ch));
        if (n > 0) {
            int32_t typeArr = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<::manager::AnimationDefClass>(static_cast<std::uint32_t>(ch))
                    ->elements);  // s4+0x18
            int32_t entryBase =
                ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationClass>(static_cast<std::uint32_t>(base))->entryObjs;
            for (int32_t i = 0, t = 0; i < n; ++i, t += 12) {
                int32_t entry = entryBase + i * 8;
                int32_t sub0 = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(entry));
                if (sub0 != 0) {
                    SetLayoutObjAccessSwitchThisObjOnly(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(sub0)),
                                                        flag);
                } else {
                    int32_t kind = *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(typeArr) + t);
                    if (kind == 0x11) {
                        int32_t sub1 =
                            static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationChildEntry>(
                                                     static_cast<std::uint32_t>(entry))
                                                     ->partObj);
                        if (sub1 != 0) {
                            SetFogColAvailableFlag(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(sub1)),
                                                   static_cast<uint32_t>(flag));
                        }
                    }
                }
                // n is re-read from *(ch) at the loop tail in the binary; ch is invariant so the
                // value is identical — the loop bound stays `n`.
                n = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(ch));
            }
        }
    }

    // childPass (0x400d0b84..0c10): walk each channel's layout-class child tree.
    int32_t ch2 =
        ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationClass>(static_cast<std::uint32_t>(base))->animDefClass;
    int32_t m = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(ch2));
    if (m > 0) {
        for (int32_t j = 0; j < m; ++j) {
            int32_t arrBase =
                ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationClass>(static_cast<std::uint32_t>(base))->entryObjs;
            int32_t co =
                *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(static_cast<uintptr_t>(arrBase) + j * 8));
            if (co == 0) {
                continue;
            }
            uint8_t* lc = reinterpret_cast<uint8_t*>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(co))));
            int node = GetTwoWayLinkNext(
                static_cast<int32_t>(reinterpret_cast<uintptr_t>(lc + offsetof(::manager::LayoutClass, childLinks))));
            while (node != 0) {
                int child = GetTwoWayLinkData(node);
                uint8_t childType =
                    ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(child))->type;
                if (childType != ::kernel::kScriptCharObj) {
                    SetLayoutObjAccessSwitch(child, flag);
                }
                node = GetTwoWayLinkNext(node);
            }
        }
    }
}

}  // namespace manager
