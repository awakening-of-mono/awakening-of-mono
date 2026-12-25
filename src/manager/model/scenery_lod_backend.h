#pragma once
// terrain_far / terrain_detail: field scenery keeps its most detailed LOD tier in front of the full haze, so no
// tier switch or LOD cull shows inside the widened view (playtest #2/#11).

#include <cstdint>

#include "../manager_cells_scalar.h"
#include "../geometry/layout_class_struct.h"
#include "disp_model_class_struct.h"
#include "nmo_model_header_struct.h"
#include "../../kernel/isys/isys_module_obj_struct.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../link/name_registry_backend.h"

namespace manager {
struct CharacterClass;
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);
::manager::CharacterClass* GetCharacterClass(std::uint8_t* obj);
inline int GetLayoutParentObj(uint8_t* layoutClassRaw);
}  // namespace manager

namespace kernel::platform {

// The layout object ClipLayoutObjModel is clipping a solid model of; 0 outside that call.
inline std::int32_t& sceneryLodObj() {
    static std::int32_t obj = 0;
    return obj;
}

// Field scenery: no object in obj's layout chain is a character (GetCharacterClass: Wander, Agro, a colossus, an
// animal), and the chain's root was placed by the stage layout (loadStageObjectVisible), so its save callback is
// backStageGobjSave. Effect debris and cutscene props hang from roots without that callback.
inline bool sceneryLodField(std::int32_t obj) {
    using ::kernel::ps2mem::ps2ptr;
    std::int32_t o = obj;
    for (int depth = 0; depth < 16; ++depth) {
        if (::manager::GetCharacterClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(o))) != nullptr)
            return false;
        ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(o)));
        const std::int32_t parent = ::manager::GetLayoutParentObj(reinterpret_cast<std::uint8_t*>(lc));
        if (parent == 0)
            return lc->saveGeoFunc ==
                   ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::backStageGobjSave);
        o = parent;
    }
    return false;
}

// modelClipSolid's tier for sceneryLodObj() becomes 0: terrain_far or terrain_detail is above 0, the zFog draws this
// frame (graphFrameFinish's gates), the model is field scenery, and the nearest point of its bound sphere lies in
// front of the full haze (zFogFar less its margin; past it the frame shows only bgEnd's background copy).
inline bool sceneryLodHold() {
    using ::kernel::ps2mem::ps2ptr;
    const std::int32_t obj = sceneryLodObj();
    if (obj == 0 || (terrainFarCells() <= 0 && terrainDetailShift() <= 0))
        return false;
    if (::fullScreenEffect() == 0 || ::fullScreenEffectLock() != 0 ||
        *ps2ptr<std::int32_t>(cell::manager::fogTargetParams) == 0)
        return false;
    ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)));
    const ::manager::DispModelClass* const model =
        ps2ptr<::manager::DispModelClass>(static_cast<std::uint32_t>(lc->dispBlock.addr));
    const ::manager::NmoModelHeader* const res = ps2ptr<::manager::NmoModelHeader>(static_cast<std::uint32_t>(
        ps2ptr<::kernel::IsysModuleObj>(static_cast<std::uint32_t>(model->model.addr))->entry));
    const float nearDepth = model->lodDistances[1] - res->boundSphere[3] * lc->scale[3];
    if (!(nearDepth < ::zFogFar() - ::zFogFarMargin()))
        return false;
    return sceneryLodField(obj);
}

}  // namespace kernel::platform
