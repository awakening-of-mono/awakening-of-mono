#pragma once
#include <cstdint>
#include "../../kernel/memory/ps2_memory.h"

namespace gamecore {

// Exact port of nico_soundScriptStart (PREVIEW GAMECORE 0x401A6D60):
// UPGRADED: mods -- nico_soundScriptStart is hookable
// Sound/script subsystem initialization coordinator. Called during boot.
// UNRECOVERABLE: scrInit signature discrepancy. The binary passes a0 (thread handle from
// isysGetThisSubThread) to both scrInit and initSScriptSystem, but the ported inline
// versions (::gamecore::scrInit in scr_condition.h:45, ::manager::initSScriptSystem in
// scr_chara_cmds.h) take void* and no args respectively. The PS2 calling convention passes
// the thread handle in a0 but the functions ignore it (scrInit is empty, initSScriptSystem
// calls scrRunM(1) with no reference to the parameter). Choosing to call the inline
// versions as they are ported (scrInit with cast void*, initSScriptSystem with no args).
inline void nico_soundScriptStart() {
    AOM_MOD_HOOK(nico_soundScriptStart);
    std::int32_t thread = ::kernel::isysGetThisSubThread();

    ::gamecore::scrInit(reinterpret_cast<void*>(static_cast<std::uintptr_t>(thread)));

    ::gamecore::initSScriptSystem();

    ::gamecore::initSmallManager();

    // 0x401A6E00 is the reloc truetarget (HI16 addend 0xA0000); 0x40106E00 was the dropped-addend read.
    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(thread))),
        ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::gamecore::callTerminateSmallManager),  // unnamed helper (reloc name='')
        0u);                                                                    // a2 = 0

    ::nico::scrRunM(1);

    // sect=5 base 0x40208DF0 + 0x15c0 / 0x15c4: the check-function parameter, then the function pointer.
    ::loadingCheckParam() = 0;  // param
    ::loadingCheckFunc() = 0;   // func

    // 0x401A6BF8 is the reloc truetarget (HI16 addend 0xA0000), a file-static continuation.
    ::kernel::isysJumpSubThread(
        ::kernel::ps2mem::ps2ptr<void>(::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::gamecore::execCallbackLoop)),  // unnamed helper (reloc name='')
        nullptr);                                                       // a1 = 0
}

}  // namespace gamecore
