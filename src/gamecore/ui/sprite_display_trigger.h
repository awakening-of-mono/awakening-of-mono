#pragma once
#include "../../manager/sprite/sprite_class_struct.h"
#include "../../manager/sprite/sprite_menu_class_struct.h"

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../player/sprite_bar_work_struct.h"
extern "C" void aomcc_spriteClass_execDisp(std::uint32_t ps2CodeWord, std::uint32_t self,
                                           std::int32_t layerFilter);  // link_bridges.h

extern "C" ::manager::SpriteMenuClass* GetSpriteMenuClass(uintptr_t work);  // Initialize sprite manager
namespace manager {
SpriteClass* GetSpriteClass(void* obj);  // manager/sprite/sprite.h
}
extern void scrRun();  // Script scheduler tick

extern SpriteGlobalData* g_spriteData;

// Exact port of spritedisplaytrigger (RETAIL GAMECORE 0x401BB048)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A6E18 -- sprite class offsets; the DISP jalr no longer sets a1
inline void spritedisplaytrigger(void** triggerWork) {
    uint64_t work = ::kernel::isysGetThisSubThread();
    ::manager::SpriteClass* const spriteWorkObj =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteClass>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetSpriteClass(reinterpret_cast<void*>(static_cast<std::uintptr_t>(work))))));
    float initialTime = gcGlobal()->systemTime;  // gcGlobalVar+0x168

    do {  // scrRun precedes the first test
        ::gamecore::scrRun();
    } while (
        !(*::kernel::ps2mem::ps2ptr<float>(reinterpret_cast<const std::uint32_t*>(triggerWork)[2]) <=  // lw v0,8(s2)
          ::vu0::ps2_fsub(gcGlobal()->systemTime, initialTime)));

    spriteWorkObj->fadeStartTime = gcGlobal()->systemTime;

    while (true) {
        float fadeTime = spriteWorkObj->fadeStartTime;
        float elapsed = ::vu0::ps2_fsub(gcGlobal()->systemTime, fadeTime);
        float fadeInDuration = spriteWorkObj->fadeInEnd;

        if (elapsed <= fadeInDuration) {
            spriteWorkObj->fade =
                ::vu0::ps2_fsub(1.0f, ::vu0::ps2_div(::vu0::ps2_fsub(fadeInDuration, elapsed), fadeInDuration));
        } else {
            float fadeOutStart = spriteWorkObj->fadeOutStart;
            if (fadeOutStart < elapsed) {
                float fadeOutEnd = spriteWorkObj->fadeOutEnd;
                if (fadeOutEnd < elapsed) {
                    const std::uint32_t flag = reinterpret_cast<const std::uint32_t*>(triggerWork)[0];  // lw v1,0(s2)
                    if (flag != 0) {
                        *::kernel::ps2mem::ps2ptr<std::int32_t>(flag) = 1;
                    }
                    ::kernel::iosFree(triggerWork);
                    return;
                }
                spriteWorkObj->fade =
                    ::vu0::ps2_div(::vu0::ps2_fsub(fadeOutEnd, elapsed), ::vu0::ps2_fsub(fadeOutEnd, fadeOutStart));
            } else {
                spriteWorkObj->fade = 1.0f;
            }
        }

        // The class DISP word is a PS2 code word: it goes through the dispatcher.
        aomcc_spriteClass_execDisp(spriteWorkObj->dispFunc, static_cast<std::uint32_t>(work), -1);
        ::gamecore::scrRun();
    }
}

#include "../nico/nico_common.h"
#include "../player/player_status_sprites.h"
// === end transitional wrapper ===
