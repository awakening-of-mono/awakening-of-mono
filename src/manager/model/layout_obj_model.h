#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "nmo_model_header_struct.h"
#include "../../kernel/isys/isys_module_obj_struct.h"
#include "scenery_lod_backend.h"

namespace kernel::platform {
inline bool& lodCrossfadeOn();
inline void lodXfadeTier(std::uint32_t matBlock, std::int32_t from, std::int32_t to);
inline void lodXfadeViewEye(const float* p, const float* dir, float focal);
inline bool lodXfadeFirstClip(std::uint32_t modelClass);
}

namespace manager {

float modelClipSolid(uint8_t*, uint8_t*);
float modelClipSkin(int32_t, int32_t);

struct CameraContext;
CameraContext* iosgluGetCameraContext();
float getWideRatio();

// Exact port of ClipLayoutObjModel (RETAIL MANAGER 0x4027A130)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40271D90 -- no +0x260 LOD gate; a solid model's clip distance is scaled by the camera's projection over the wide ratio
// UPGRADED: lod_crossfade -- a solid model whose LOD tier changes cross-fades from the tier it drew, not after a camera cut or on its first clip
// UPGRADED: terrain_far, terrain_detail -- names the layout object to modelClipSolid, which holds field scenery at tier 0 in front of the haze
// UPGRADED: mods -- ClipLayoutObjModel is hookable
inline void ClipLayoutObjModel(int32_t obj) {
    AOM_MOD_HOOK(ClipLayoutObjModel, obj);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const int32_t modelWork = static_cast<int32_t>(lc->sortObj);
    ::manager::GeoDispClass* const gd = ps2ptr<::manager::GeoDispClass>(static_cast<uint32_t>(modelWork));
    gd->clipResult = -1.0f;

    const int32_t modelClass = static_cast<int32_t>(lc->dispBlock.addr);
    if (modelClass == 0)
        return;
    ::manager::DispModelClass* const modelClassObj =
        ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(modelClass));

    const float lodDistance = modelClassObj->transparency;
    gd->transparency = lodDistance;
    if (!(lodDistance < 1.0f))
        return;

    const int32_t modelResource =
        static_cast<int32_t>(ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(modelClassObj->model.addr))->entry);

    float clipResult;
    int32_t lastLevel = -1;
    if ((ps2ptr<::manager::NmoModelHeader>(static_cast<uint32_t>(modelResource))->flagsLo & 1) != 0) {
        modelClassObj->scale = lc->scale[3];
        clipResult = modelClipSkin(modelClass, static_cast<int32_t>(lc->nodeMatrices8.addr));
    } else {
        float scale = 1.0f;
        const int32_t modelDef =
            static_cast<int32_t>(ps2ptr<::manager::NmoModelHeader>(static_cast<uint32_t>(modelResource))->data);
        if (modelDef != 0 && ps2ptr<::manager::NmoModelData>(static_cast<uint32_t>(modelDef))->screenScaledClip != 0) {
            const CameraContext* const ctx = iosgluGetCameraContext();
            if (ctx != nullptr) {
                const float wide = getWideRatio() * 500.0f;
                scale = 1.0f / (ctx->distFromEyeToScreen / wide);
            }
        }
        modelClassObj->scale = lc->scale[3] * scale;
        if (::kernel::platform::lodCrossfadeOn()) {
            if (const CameraContext* const eye = iosgluGetCameraContext())
                ::kernel::platform::lodXfadeViewEye(eye->position, eye->direction, eye->distFromEyeToScreen);
            if (!::kernel::platform::lodXfadeFirstClip(static_cast<std::uint32_t>(modelClass)))
                lastLevel = (static_cast<int32_t>(modelClassObj->clipFlags) << 21) >> 29;
        }
        ::kernel::platform::sceneryLodObj() = obj;
        clipResult = modelClipSolid(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(modelClass))),
            reinterpret_cast<uint8_t*>(
                static_cast<std::uintptr_t>(static_cast<std::uint32_t>(static_cast<int32_t>(lc->nodeMatrices4.addr)))));
        ::kernel::platform::sceneryLodObj() = 0;
    }

    std::uint32_t* clipWord = &modelClassObj->clipFlags;
    *clipWord =
        (*clipWord & ~(::manager::kDispModelClipLevelMask << ::manager::kDispModelClipLevelShift)) |
        ((static_cast<std::uint32_t>(static_cast<std::int32_t>(clipResult)) & ::manager::kDispModelClipLevelMask)
         << ::manager::kDispModelClipLevelShift);
    const int32_t clipLevel = (static_cast<int32_t>(*clipWord) << 21) >> 29;
    gd->clipResult = static_cast<float>(clipLevel);
    if (lastLevel >= 0 && clipLevel >= 0 && lastLevel != clipLevel)
        ::kernel::platform::lodXfadeTier(static_cast<std::uint32_t>(modelClass), lastLevel, clipLevel);
    reinterpret_cast<int32_t&>(gd->viewZ) = reinterpret_cast<const int32_t&>(modelClassObj->lodDistances[0]);
    reinterpret_cast<int32_t&>(gd->unused_viewZ28) = reinterpret_cast<const int32_t&>(modelClassObj->lodDistances[2]);
    reinterpret_cast<int32_t&>(gd->unused_viewZ24) = reinterpret_cast<const int32_t&>(modelClassObj->lodDistances[1]);
}

void DispDispObjGroupModel(int32_t camObj);

extern "C" void layoutObjModelDrawType36(int64_t ctx, int64_t layout, int64_t charClass);
extern "C" void layoutObjModelDrawType10(int64_t ctx, int64_t layout, int64_t charClass);
extern "C" void dispSkinReflection(int64_t ctx, int64_t a1, int64_t a2);

// Exact port of DispLayoutObjModel (RETAIL MANAGER 0x4027B1C8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40272E88 -- the solid path is the retail layoutObjModelDrawType36; the camera-reset and sub-object switches are read where they are tested, from the retail cells
// UPGRADED: mods -- DispLayoutObjModel is hookable
inline void DispLayoutObjModel(int64_t camObj, int64_t obj) {
    AOM_MOD_HOOK(DispLayoutObjModel, camObj, obj);
    auto W = [](uint32_t a) -> uint32_t {
        return *::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(a));
    };

    const int64_t charClass = static_cast<int64_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    const uint32_t layout = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    ::manager::LayoutClass* const layoutObj = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(layout);

    if ((W(W(layoutObj->dispBlock->model.addr + 0x20) + 0x18) & 1) == 0) {
        layoutObjModelDrawType36(camObj, layout, charClass);
    } else {
        layoutObjModelDrawType10(camObj, layout, charClass);
        if (charClass != 0 && charClassObj->skinReflectionEnable != 0 &&
            reinterpret_cast<const volatile int32_t&>(::cameraResetSw()) == 0) {
            const uint32_t ctx = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(camObj)))));
            dispSkinReflection(ctx, charClass, layout);
        }
    }

    if (reinterpret_cast<const volatile int32_t&>(::subObjDispSw()) == 0)
        return;
    if (layoutObj->clothDefs.addr == 0)
        return;
    if ((layoutObj->dispBlock->dispFlags & ::manager::kDispModelHideCloth) != 0)
        return;
    DispCloth(::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(layoutObj->clothWork.addr)));
}

}  // namespace manager
