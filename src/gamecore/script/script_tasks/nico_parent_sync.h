#pragma once

#include "../../../kernel/math/ios_math_constants.h"
#include "script_tasks_boss_decls.h"
#include "../../../manager/geometry/layout_class_struct.h"

namespace gamecore {
inline void SCRSimpleExecCharaGeometry(uint64_t charaObj);
// Exact port of nico_parentSync (PREVIEW GAMECORE 0x4010A588):
// UPGRADED: mods -- nico_parentSync is hookable
inline void nico_parentSync() {
    AOM_MOD_HOOK(nico_parentSync);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    void* objData = ::kernel::ps2mem::ps2ptr<void>(reinterpret_cast<uintptr_t>(  // 0x4010a5a0
        ::manager::GetLayoutClass(static_cast<uint8_t*>(obj))));
    ::manager::LayoutClass* const objDataObj = reinterpret_cast<::manager::LayoutClass*>(objData);
    uintptr_t geoParent =
        static_cast<uint32_t>(::manager::GetGeometryPointerObject(&objDataObj->geometryPointer));  // 0x4010a5ac
    if (geoParent != 0) {
        ::manager::SendCharaMotionSyncStartMsg(  // 0x4010a5c0 jal 0x4004d620
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)), static_cast<int32_t>(geoParent));
    }
    if (objDataObj->hasGeometryPointer != 0) {
        SCRSimpleExecCharaGeometry(reinterpret_cast<uintptr_t>(obj));
        SCRSimpleExecCharaGeometry(reinterpret_cast<uintptr_t>(obj));
    }
    do {
        ::gamecore::scrRun();
    } while (true);
}

// Exact port of nico_UnparentObject (PREVIEW GAMECORE 0x401113F8):
// UPGRADED: mods -- nico_UnparentObject is hookable
inline void nico_UnparentObject(uint32_t obj) {
    AOM_MOD_HOOK(nico_UnparentObject, obj);
    ::manager::ForceUnparentLayoutObj(static_cast<int32_t>(obj));
}

}  // namespace gamecore
