#pragma once
#include "../kernel_decls.h"

namespace kernel {
// Exact port of addAdpcmTickProcFunc (PREVIEW KERNEL 0x4001D7C8)
// UPGRADED: mods -- addAdpcmTickProcFunc is hookable
// THREE instructions, and it does
inline void addAdpcmTickProcFunc(void* func) {
    AOM_MOD_HOOK(addAdpcmTickProcFunc, func);
    adpcmTickProcFunc() =  // sw a0,30536(v0)
        static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(func)));
}

}  // namespace kernel

// aggregate the remaining sound home files
#include "sg2_dsp.h"
#include "sg2_vab.h"
#include "sg2_voice.h"
#include "sg2_seq.h"
#include "sg2_stream.h"
#include "sg2_remote.h"
