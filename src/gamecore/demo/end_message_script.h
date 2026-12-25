#pragma once
#include <cstdint>
#include "demo_decls.h"
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr — null-able PS2 field reads
#include "../../manager/sprite/sprite_menu_class_struct.h"
#include "../ui/scr_sprite_param_struct.h"

namespace kernel {
int32_t isysGetThisSubThread();  // KERNEL retail 0x4001DC78
}

namespace manager {
void SpriteMenuSetDispFlagAll(int32_t menu,
                              int32_t param);          // MANAGER retail 0x402975D0
uint32_t SpriteMenuIsFadeCheckAllLayer(uint8_t* obj);  // MANAGER retail 0x40299220
}

// Both are defined `inline` inside the `extern "C"` block of manager/sprite/sprite_menu.h, at
// GLOBAL scope; declared here at namespace scope so the qualified calls below bind to them.
extern "C" ::manager::SpriteMenuClass*
GetSpriteMenuClass(uintptr_t ctx);                                      // MANAGER retail 0x402972F8, sprite_menu.h:102
extern "C" void SpriteMenuSetLayer(uintptr_t mgr, uintptr_t newLayer);  // MANAGER retail 0x40297780, sprite_menu.h:204
extern "C" void aomcc_spriteMenu_execPost(std::uint32_t ps2CodeWord, std::uint32_t self, std::uint32_t flags,
                                          std::uint32_t eventCb, std::uint32_t work,
                                          float deltaTime);  // link/bridges/aomcc_dispatch.h
extern "C" void aomcc_spriteMenu_execDraw(std::uint32_t ps2CodeWord, std::uint32_t self);

namespace gamecore {

extern void scrRun();
void ScrSpriteParamSetup(void* frame, void* work);                              // GAMECORE retail 0x401BB410
void ScrSpriteParamEnd(::gamecore::ScrSpriteParam* params, void* callbackArg);  // GAMECORE retail 0x401BB448

// Exact port of endMessagePadEvent (RETAIL GAMECORE 0x40150FF8)
// Name invented: not in the binary
inline void endMessagePadEvent(std::uintptr_t /*obj*/, std::uint32_t* work, std::uint64_t flags,
                               std::intptr_t /*idx*/) {
    if ((flags & (::manager::kMenuPadDecide | ::manager::kMenuPadCancel)) != 0)
        work[0] = 0;
}

// Exact port of EndMessageScript (RETAIL GAMECORE 0x40150E70)
// UPGRADED: mods -- EndMessageScript is hookable
// sp+0..15 is the 16-byte ScrSpriteParam frame; sp+16 is a SINGLE word -- the running flag --
// whose ADDRESS is a3 of the POST call (0x40150f44), which is how the callback ends the loop.
// The flag lives in the low-4GB arena so that address is a PS2 word.
inline void EndMessageScript(void* work) {
    AOM_MOD_HOOK(EndMessageScript, work);
    const std::uintptr_t self = static_cast<std::uintptr_t>(  // 40150e94
        static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::SpriteMenuClass* const cls = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::GetSpriteMenuClass(self))));  // 40150ea0

    ::gamecore::ScrSpriteParam frame = {};  // sp+0
    static thread_local const std::uintptr_t s_running = ::kernel::ps2mem::createPartition(0x10, 0x10);
    std::int32_t& running = *reinterpret_cast<std::int32_t*>(s_running);  // sp+16
    running = 1;                                                          // 40150ebc

    // 40150ec8 is the jal's DELAY SLOT: the clock is sampled BEFORE the copier runs.
    const float startClock = gcGlobal()->systemTime;
    ::gamecore::ScrSpriteParamSetup(&frame, work);  // 40150ec4 (a1 @40150ea8)

    // frame.argCell is _SCRStartSpriteMenuAnim's p6 slot; this script uses it as a pointer to the
    // hold duration.  f20 is callee-saved and never rewritten, so the value is loop-invariant.
    const float duration = *::kernel::ps2mem::ps2ptr<const float>(frame.argCell);  // 40150ecc/edc

    ::manager::SpriteMenuSetDispFlagAll(static_cast<std::int32_t>(self), 1);  // 40150ed8
    ::SpriteMenuSetLayer(self, 0);                                            // 40150ee4

    if (running != 0) {  // 40150eec/f0
        for (;;) {
            if (0.0f < duration &&  // 40150f08/0c
                duration <= gcGlobal()->systemTime - startClock) {
                running = 0;  // 40150f24 (bc1tl)
            }
            const bool skippable = duration <= 0.0f;  // 40150f28..38
            // 40150f34 is a PLAIN bc1t's delay slot, so this load runs on both paths.
            const float delta = gcGlobal()->systemDelta;

            ::aomcc_spriteMenu_execPost(  // 40150f3c: the class POST slot (+0x24)
                cls->postFunc, static_cast<std::uint32_t>(self), static_cast<std::uint32_t>(skippable),
                ::kernel::name_registry::handleOf(
                    ::kernel::name_registry::fn::gamecore::endMessagePadEvent),  // 40150f40
                static_cast<std::uint32_t>(s_running), delta);                   // 40150f44
            ::aomcc_spriteMenu_execDraw(cls->drawFunc,
                                        static_cast<std::uint32_t>(self));  // 40150f50

            ::gamecore::scrRun();  // 40150f5c
            if (running == 0) {    // 40150f64/68
                break;
            }
        }
    }

    ::manager::SpriteMenuSetDispFlagAll(static_cast<std::int32_t>(self), 0);  // 40150f70

    // Check-first: 40150f7c branches straight to the fade test, as the twin's fade-out loop does.
    while (::manager::SpriteMenuIsFadeCheckAllLayer(  // 40150fa8/bc
               reinterpret_cast<std::uint8_t*>(self)) != 0) {
        const float delta = gcGlobal()->systemDelta;                                                     // 40150f90
        ::aomcc_spriteMenu_execPost(cls->postFunc, static_cast<std::uint32_t>(self), 0, 0u, 0u, delta);  // 40150f88
        ::aomcc_spriteMenu_execDraw(cls->drawFunc,
                                    static_cast<std::uint32_t>(self));  // 40150f94
        ::gamecore::scrRun();                                           // 40150fa0
    }

    ::gamecore::ScrSpriteParamEnd(&frame,                                                    // 40150fc8
                                  reinterpret_cast<void*>(static_cast<std::uintptr_t>(1)));  // 40150fcc a1 = 1
}

// Exact port of QuitCaptionSubThreadAll (RETAIL GAMECORE 0x40112280), 13 instructions.
// UPGRADED: mods -- QuitCaptionSubThreadAll is hookable
inline void QuitCaptionSubThreadAll() {
    AOM_MOD_HOOK(QuitCaptionSubThreadAll);
    uint32_t* captionQuitFlag = &::captionQuitFlag();
    *captionQuitFlag = 1;  // 4011229c, scrRun's DELAY SLOT: lands before the callee runs
    ::gamecore::scrRun();  // 40112298
    *captionQuitFlag = 0;  // 401122a0
}
}  // namespace gamecore
