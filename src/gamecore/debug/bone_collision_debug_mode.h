#pragma once

#include <cstdint>

namespace gamecore {

// Exact port of getBoneCollisionDebugMode (PREVIEW GAMECORE 0x4013E170)
// UPGRADED: mods -- getBoneCollisionDebugMode is hookable
inline void* getBoneCollisionDebugMode() {
    AOM_MOD_HOOK(getBoneCollisionDebugMode);
    return ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::boneCollisionDebugMode));
}

// Exact port of bootTexAlphaAnim (PREVIEW GAMECORE 0x4013E060):
// UPGRADED: mods -- bootTexAlphaAnim is hookable
// UNRECOVERABLE: whether the floats precede or follow the two GPR arguments.  Byte-
// identical either way on PS2.  CHOICE: keep them first, which is what the definition and
// all 60+ call sites already do; the tie-breaker is that no call site has to move.
inline void bootTexAlphaAnim(float goalAlpha, float step, uint64_t ownerThread, uint64_t animWork) {
    AOM_MOD_HOOK(bootTexAlphaAnim, goalAlpha, step, ownerThread, animWork);
    int* animWords = reinterpret_cast<int*>(animWork);
    reinterpret_cast<float*>(animWords)[3] = step;
    reinterpret_cast<float*>(animWords)[2] = goalAlpha;
    if (*animWords == 0) {  // 4013e078 bne v0,zero
        *animWords = 1;     // 4013e090 sw v0,0(v1), v0=1
        _gcCreateChildScriptObj(
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::gamecore::stepValueToGoal))),  // a0: child-task entry
            reinterpret_cast<void*>(animWork),                              // a1: context (the work block)
            ::kernel::rootPtn,  // a2: rootPtn -- script pool handle, NOT a size
            0x4000,             // a3: stack size (16384)
            0,                  // t0: flags
            4,                  // t1: priority
            ::kernel::ps2mem::ps2ptr<void>(
                static_cast<std::uint32_t>(cell::gamecore::strBootTexAlphaAnim)),  // t2: parent parameter
            static_cast<int>(ownerThread)                                          // t3: the caller's a0
        );
    }
}

}  // namespace gamecore
