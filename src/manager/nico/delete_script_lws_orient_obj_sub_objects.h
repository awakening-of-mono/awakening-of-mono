#pragma once

#include "../character/script_class_struct.h"
#include "script_lws_orient_definfo_struct.h"

// Exact port of DeleteScriptLwsOrientObjSubObjects (RETAIL MANAGER 0x402934C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028AF38 -- LWS class tail +0xE0
// UPGRADED: mods -- DeleteScriptLwsOrientObjSubObjects is hookable
inline void DeleteScriptLwsOrientObjSubObjects(uint8_t* obj) {
    AOM_MOD_HOOK(DeleteScriptLwsOrientObjSubObjects, obj);
    ::manager::ScriptLwsOriClass* lwsData = nullptr;                                       // 400daf40 s2 = 0
    if (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type == ::kernel::kScriptLwsOrientObj) {  // 400daf58/60/64
        lwsData = &reinterpret_cast<::manager::ScriptLwsOrientObj*>(obj)->scriptLwsOri20;  // 400daf5c
    }
    if (lwsData == nullptr)
        return;  // host guard, see banner

    uint8_t* const metaArray0 = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lwsData->definfo));  // 400daf68
    uint8_t* subObjEntry =
        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(lwsData->nodeTrsArray)));  // 400daf6c
    if (reinterpret_cast<const ::manager::ScriptLwsOrientDefinfo*>(metaArray0)->nodeCount <= 0)
        return;  // 400daf70/74
    uint8_t* metaEntry = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
        reinterpret_cast<const ::manager::ScriptLwsOrientDefinfo*>(metaArray0)->optionNodes));  // 400daf78

    for (int32_t i = 0;;) {
        int32_t* const slot = reinterpret_cast<int32_t*>(subObjEntry);            // 400daf80
        if (*slot != 0) {                                                         // 400daf84
            const int32_t metaType =
                reinterpret_cast<const ::manager::ScriptLwsOriOptionNode*>(metaEntry)->type;  // 400daf90
            if (IsNonISysObjTypeRes(metaType) == 0) {                             // 400daf8c/94
                if (reinterpret_cast<const ::manager::ScriptLwsOriOptionNode*>(metaEntry)->persistent !=
                    0) {  // 400daf9c/a0
                    // 400dafac/b0/b4/bc: `slti v1,v0,39` and `slti v0,v0,43`, taken together as
                    // 39 <= type < 43.  Note v1 is CLOBBERED here -- that is why the meta array
                    // pointer is reloaded at 0x400dafe0.
                    const int32_t t =
                        reinterpret_cast<const ::manager::ScriptLwsOriOptionNode*>(metaEntry)->type;  // 400dafa8
                    if (t < 43 && t >= 39) {
                        delete_object_animation_camera_region(*slot);  // 400dafc4/c8
                    }
                }
            }
            ::kernel::isysRequestDeleteObj(*slot);  // 400dafcc/d0
            FlushLayoutObj(*slot);                  // 400dafd4/d8
            *slot = 0;                              // 400dafdc
        }
        // 400dafe0/e4 (and 400daf88 on the skip path): the meta array pointer AND the count are
        // re-read every iteration.  Not hoisted -- see defect (3) in the banner.
        const int32_t count = reinterpret_cast<const ::manager::ScriptLwsOrientDefinfo*>(
                                  static_cast<uintptr_t>(static_cast<uint32_t>(lwsData->definfo)))
                                  ->nodeCount;
        ++i;                // 400dafe8
        subObjEntry += 80;  // 400dafec
        metaEntry += 12;    // 400daff8
        if (!(i < count))
            break;  // 400daff0/f4
    }
}
