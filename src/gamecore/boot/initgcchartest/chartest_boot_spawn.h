#pragma once
#include "initgcchartest_decls.h"
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../stage/stage_layout_struct.h"

namespace manager {
inline int32_t CheckPositionInsideOfJudgeVolumeObjectByLabel(int32_t* resultBuf, int32_t objectWithLabel, int32_t label,
                                                             const float* position);
}

namespace gamecore {

// The task's fiber entry: link/bridges/host_entry_frame_loop_tasks.h.
inline void hostEntry_initializeGameSubsystems(void*);

// Exact port of initgcchartest (PREVIEW GAMECORE 0x4010AB38):
// UPGRADED: mods -- initgcchartest is hookable
inline void initgcchartest() {
    AOM_MOD_HOOK(initgcchartest);
    gcCreateScriptObj(
        reinterpret_cast<void*>(&hostEntry_initializeGameSubsystems), nullptr,
        static_cast<int>(gcGlobal()->rootPtn) /*a2 pool*/, 0x10000 /*a3 stack*/, 0 /*t0*/, 1 /*t1 priority*/,
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(cell::gamecore::strStInitgcchartest)) /*t2 name*/);
}

extern int32_t DldSysUndefSymbol;

inline int32_t GAMEUTIL_get_player_obj();
// Exact port of initgcchartest_check (RETAIL GAMECORE 0x4010B550), unnamed FUN_4010b550 -- retail-only
// Name invented: not in the binary
// UPGRADED: mods -- initgcchartest_check is hookable
// s0 / s1 are the ADDRESSES of the DATA imports GameObject_LAKE_ENV / SCRJudgeVolumeDef_PLAYER_WHISTLE_AREA
// (relocations 0x4010B558/64 and 0x4010B578/7C, sym.sect=0). The loader leaves an import it cannot bind
// at the DldSysUndefSymbol trap, which is what 0x4010B570 / 0x4010B580 test for; a resolver miss is spelled
// as that trap.
inline int32_t initgcchartest_check() {
    AOM_MOD_HOOK(initgcchartest_check);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);  // 4010b55c lw a0,0(v0)
    uint32_t lakeEnvObj = ::kernel::xff_import::resolveImport("GameObject_LAKE_ENV");
    if (lakeEnvObj == 0)
        lakeEnvObj = undef;
    if (undef == lakeEnvObj)  // 4010b570
        return 1;
    uint32_t whistleVolume = ::kernel::xff_import::resolveImport("SCRJudgeVolumeDef_PLAYER_WHISTLE_AREA");
    if (whistleVolume == 0)
        whistleVolume = undef;
    if (undef == whistleVolume)  // 4010b580
        return 1;
    if (static_cast<int32_t>(ps2ptr<::gamecore::GameObject>(*ps2ptr<uint32_t>(lakeEnvObj))->loadedObj) ==
        0)  // 4010b588/8c/90
        return 1;

    const int32_t player = GAMEUTIL_get_player_obj();  // 4010b598
    ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(player)));  // 4010b5a0, a0 = v0 (delay)
    const int32_t lakeLoadedObj = static_cast<int32_t>(
        ps2ptr<::gamecore::GameObject>(*ps2ptr<uint32_t>(lakeEnvObj))->loadedObj);  // 4010b5a8 / 4010b5b4
    const int32_t volumeLabel = *ps2ptr<int32_t>(whistleVolume);                    // 4010b5ac
    const uint32_t playerPosAddr = lc->posPtr.addr;                                 // 4010b5bc (delay)
    alignas(16) uint8_t frame[96];  // a0 = sp, below the s0 save at sp+96
    const int32_t result = ::manager::CheckPositionInsideOfJudgeVolumeObjectByLabel(
        reinterpret_cast<int32_t*>(frame), lakeLoadedObj, volumeLabel, ps2ptr<const float>(playerPosAddr));  // 4010b5b8
    return (result ^ 1) != 0 ? 1 : 0;  // xori v0,v0,1; sltu a1,zero,v0
}
}  // namespace gamecore
