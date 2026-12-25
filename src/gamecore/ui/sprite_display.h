#pragma once
#include "../../manager/sprite/sprite_class_struct.h"
#include "../nico/nico_common_decls.h"
extern "C" void aomcc_spriteClass_execDisp(std::uint32_t ps2CodeWord, std::uint32_t self,
                                           std::int32_t layerFilter);  // link_bridges.h

namespace gamecore {

// Exact port of getNowExecEventScriptObj (PREVIEW GAMECORE 0x401A6DD8)
// UPGRADED: mods -- getNowExecEventScriptObj is hookable
inline uint32_t getNowExecEventScriptObj() {
    AOM_MOD_HOOK(getNowExecEventScriptObj);
    return g_nowExecEventScriptObj;
}

// Exact port of spritedisplay (RETAIL GAMECORE 0x401BB190)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A6F68 -- sprite class offsets; the DISP jalr no longer sets a1
// UPGRADED: mods -- spritedisplay is hookable
inline void spritedisplay(uint64_t spriteObj, int64_t show) {
    AOM_MOD_HOOK(spritedisplay, spriteObj, show);
    ::manager::SpriteClass* const iVar1Obj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteClass>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetSpriteClass(reinterpret_cast<void*>(static_cast<uintptr_t>(spriteObj))))));
    float currentAlpha = iVar1Obj->fade;
    float fadeTime = iVar1Obj->fadeStartTime;

    if (fadeTime != 0.0f) {
        float deltaTime = ::vu0::ps2_fsub(gcGlobal()->systemTime, fadeTime);
        float newAlpha;

        if (show == 0) {
            // Fade out
            float fadeOutStart = iVar1Obj->fadeOutStart;
            float fadeOutEnd = iVar1Obj->fadeOutEnd;
            newAlpha =
                ::vu0::ps2_fsub(currentAlpha, ::vu0::ps2_div(deltaTime, ::vu0::ps2_fsub(fadeOutEnd, fadeOutStart)));
            if (newAlpha <= 0.0f) {
                newAlpha = 0.0f;
            }
        } else {
            // Fade in
            float fadeInSpeed = iVar1Obj->fadeInEnd;
            newAlpha = ::vu0::ps2_fadd(currentAlpha, ::vu0::ps2_div(deltaTime, fadeInSpeed));
            if (newAlpha >= 1.0f) {
                newAlpha = 1.0f;
            }
        }
        currentAlpha = newAlpha;
    }

    // Update fade state based on alpha and direction
    if ((currentAlpha <= 0.0f) || (1.0f <= currentAlpha)) {
        if ((currentAlpha == 0.0f) && (show != 0)) {
            iVar1Obj->fadeStartTime = (gcGlobal()->systemTime);
        } else if (currentAlpha == 1.0f) {
            if (show == 0) {
                iVar1Obj->fadeStartTime = (gcGlobal()->systemTime);
            } else {
                iVar1Obj->fadeStartTime = 0.0f;
            }
        } else {
            iVar1Obj->fadeStartTime = 0.0f;
        }
    } else {
        iVar1Obj->fadeStartTime = (gcGlobal()->systemTime);
    }

    iVar1Obj->fade = currentAlpha;

    // Call display callback if visible
    if (currentAlpha != 0.0f) {
        // The class DISP word is a PS2 code word: it goes through the dispatcher.
        aomcc_spriteClass_execDisp(iVar1Obj->dispFunc, static_cast<std::uint32_t>(spriteObj), -1);
    }
}

}  // namespace gamecore
