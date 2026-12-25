#pragma once

#include "../../debug/debug_hooks_backend.h"
#include "../kernel_decls.h"
#include "../render/render_backend.h"
#include <bgfx/bgfx.h>
#include <algorithm>
#include <cstdlib>

namespace kernel {

// Exact port of getSlotInfo (PREVIEW KERNEL 0x4001D840)
// UPGRADED: mods -- getSlotInfo is hookable
// A pure TAIL-CALL THUNK with no `jr ra` of
inline char* getSlotInfo(int32_t group, char* out) {
    AOM_MOD_HOOK(getSlotInfo, group, out);
    return Sg2SlotTbl(group, out);  // j 0x4002A410
}

// Exact port of get_vabid (PREVIEW KERNEL 0x4002C2D8)
// UPGRADED: mods -- get_vabid is hookable
// Not a constant: it SCANS a table for the
inline int32_t get_vabid() {
    AOM_MOD_HOOK(get_vabid);
    const Sg2Vab* rec = ::sg2VabTable();  // sect11 +0xA6000
    int32_t slotType = rec->type;         // lw v1,0(a2) before the loop
    for (int32_t i = 0;;) {
        ++rec;                     // addiu a2,a2,44
        const int32_t result = i;  // daddu v0,a1,zero
        ++i;                       // addiu a1,a1,1
        if (slotType == 0)
            return result;  // beq v1,zero
        if (!(i < 8))
            return -1;         // slti a0,a1,8 / bnel
        slotType = rec->type;  // the bnel delay slot
    }
}

// Exact port of initSound (PREVIEW KERNEL 0x4001D5D0): straight-line, no branches, 26 calls + a tail jump.
// UPGRADED: mods -- initSound is hookable
// UNRECOVERABLE: whether initSound returns a value. It ends `j Sg2SlotSetOutputMode` (a tail call),
//   and a void function tail-calling an int function compiles identically to an int function
//   returning that call -- v0 simply carries the callee's result either way. Undecidable from the
//   disassembly. CHOSEN void, tie-breaker: it keeps the existing host declaration and call sites.
inline void initSound() {
    AOM_MOD_HOOK(initSound);
    sg2NicoReverbMode() = 0;
    adpcmTickProcFunc() = 0;
    Sg2CtrlInit();
    Sg2RemoteInit();
    Sg2ChipInit();
    Sg2CtrlSetTickMode(60);
    Sg2ExStAdpcmInit();
    Sg2DspInit();
    Sg2ModInit();
    Sg2SepInit();
    Sg2SmfpInit();
    Sg2SlotInit();
    Sg2DmaInit();
    Sg2VabInit();
    Sg2ExPcmInit();
    Sg2ChipSetDigitalOutputMode(0x880);
    Sg2DspEffectSetEndAdr(0, 0x001FFFFF);  // lui 0x001f / ori 0xffff
    Sg2DspEffectSetEndAdr(1, 0x001DFFFF);  // lui 0x001d / ori 0xffff
    Sg2DspEffectSetType(0, 260);
    Sg2DspEffectSetType(1, 260);
    Sg2DspEffectSetDepth(0, 60);
    Sg2DspEffectSetDepth(1, 60);
    Sg2DspEffectChange(0);
    Sg2DspEffectChange(1);
    Sg2DspSetMasterVolumeMax();
    sndVabInit();
    sndSepInit();
    Sg2SlotSetOutputMode(soundOutputMode);
}

}  // namespace kernel
