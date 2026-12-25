#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls

namespace manager {
extern void CharaCtrlResetCtrlStatus(void* scriptContext);  // MANAGER 0x4024CBB8
}

namespace gamecore {

extern int SCRGetSizeOfBossWork(void* scriptContext);
extern void* _SCRMallocAlign(void* context, int size, int align);
extern void* SCRCharaInitBossWork(void* ptr, void* scriptContext);
extern void SetScriptCharacterObjReleaseCallBackFunc(void* ctx, void* data, void* work);
extern uintptr_t getEditWorkInitData(uint32_t param);  // canonical: gamecore.h:1976
extern void initScriptDataSystem(void* ctx, uint32_t dataPtr);
extern void bootTexAlphaAnim(float goalAlpha, float step, uint64_t ownerThread, uint64_t animWork);

// Exact port of nico_poseidonToothTexAnimInit (RETAIL GAMECORE 0x40193058):
// Exact port of nico_poseidonToothTexAnimInit (RETAIL GAMECORE 0x40193058)
// UPGRADED: mods -- nico_poseidonToothTexAnimInit is hookable
inline void nico_poseidonToothTexAnimInit() {
    AOM_MOD_HOOK(nico_poseidonToothTexAnimInit);
    const std::uintptr_t poseidonWork =
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));

    // f12 = 0.0f (`mtc1 zero,f21` 0x40193070); f13 = -0.05f = 0xBD4CCCCC
    // (`lui at,0xbd4c / ori at,at,0xcccc` 0x40193078/7C — NOT 0xBD4CCCCD).
    const float f12bits = 0.0f;             // 0x00000000
    const float f13bits = -0x1.999998p-5f;  // 0xBD4CCCCC -- NOT -0.05f, which is 0xBD4CCCCD
    const std::uintptr_t work = poseidonWork;

    bootTexAlphaAnim(f12bits, f13bits, work, cell::gamecore::poseidonToothRTexAnim);  // 0x40193094
    bootTexAlphaAnim(f12bits, f13bits, work, cell::gamecore::poseidonToothLTexAnim);  // 0x401930AC
    bootTexAlphaAnim(f12bits, f13bits, work, cell::gamecore::poseidonToothFTexAnim);  // tail j @0x401930D8
}

inline int AI_CheckDamage_Impact(int a0, void* a1);

// Exact port of poseidonTailCallWrapper (PREVIEW GAMECORE 0x4010AB78)
// Name invented: not in the binary
// UPGRADED: mods -- poseidonTailCallWrapper is hookable
inline void poseidonTailCallWrapper(std::int32_t obj) {
    AOM_MOD_HOOK(poseidonTailCallWrapper, obj);
    ::kernel::isysRequestDeleteObj(obj);
}

}  // namespace gamecore

#include "boss_common.h"

#include "poseidon.h"
// === end transitional wrapper ===
