#pragma once
#include "gcmaingp_task_decl.h"

namespace gamecore {
// The fiber entries of the tasks created below: link/bridges/host_entry_frame_loop_tasks.h.
inline void hostEntry_gameLoopCollisionUpdate(void*);
inline void hostEntry_gameLoopRenderAndPath(void*);
inline void hostEntry_gameLoopFadeControl(void*);
inline void hostEntry_gameLoopFrameTiming(void*);
inline void hostEntry_gameLoopObjectUpdate(void*);

// Exact port of initgcmain (RETAIL GAMECORE 0x4010C6C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010BE08 -- a 0x1000 stack (preview 0x4000); the context is the retail sect 8 cell
// UPGRADED: mods -- initgcmain is hookable
inline void initgcmain() {
    AOM_MOD_HOOK(initgcmain);
    gcCreateScriptObj(reinterpret_cast<void*>(&hostEntry_gameLoopCollisionUpdate), nullptr, ::kernel::rootPtn, 0x1000,
                      0, 1, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStMainloop)));
}

// Exact port of initgcmaingp (RETAIL GAMECORE 0x4010C368)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4010BAD8 -- the object-update task gets a 0x1000 stack (preview 0x4000); the contexts are the retail sect 8 cells
// UPGRADED: mods -- initgcmaingp is hookable
// The four task entries are rule-4(b) fiber-scheduler host equivalents for the four PS2
// raw entry addresses. All operands come from GAMECORE.XFF relocations.
inline void initgcmaingp() {
    AOM_MOD_HOOK(initgcmaingp);
    gcCreateScriptObj(reinterpret_cast<void*>(&hostEntry_gameLoopRenderAndPath), nullptr, ::kernel::rootPtn, 0x1000, 0,
                      1, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStGpframeinit)));
    gcCreateScriptObj(reinterpret_cast<void*>(&hostEntry_gameLoopFrameTiming), nullptr, ::kernel::rootPtn, 0x2000, 0,
                      10, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStWindowdraw)));
    gcCreateScriptObj(reinterpret_cast<void*>(&hostEntry_gameLoopFadeControl), nullptr, ::kernel::rootPtn, 0x1000, 0,
                      11,
                      ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStGpframefinish)));
    gcCreateScriptObj(reinterpret_cast<void*>(&hostEntry_gameLoopObjectUpdate), nullptr, ::kernel::rootPtn, 0x1000, 0,
                      2, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStLightcolman)));
}

// Exact port of gamecore (PREVIEW GAMECORE 0x40109E30)
// UPGRADED: mods -- gamecore is hookable
inline int gamecore() {
    AOM_MOD_HOOK(gamecore);
    initgc();
    initgcmain();
    initgcmaingp();
    initgcchartest();
    return 0;
}
}  // namespace gamecore
