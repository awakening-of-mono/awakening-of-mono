#pragma once

#include <cstdint>
#include <cstring>
#include "../../kernel/kernel_decls.h"

extern "C" void aomcc_graphFrame_execReInitCallback(std::uint32_t ps2CodeWord);  // link/bridges/raw_code_word_seams.h

namespace manager {

inline void windowReInit();
inline void vramInit();  // render/graph_frame_init.h

// graphFrameBufferReInitialize -- RETAIL MANAGER 0x40214850, 70 instructions

// Exact port of graphFrameBufferReInitialize (RETAIL MANAGER 0x40214850)
// UPGRADED: mods -- graphFrameBufferReInitialize is hookable
inline void graphFrameBufferReInitialize() {
    AOM_MOD_HOOK(graphFrameBufferReInitialize);
    int32_t* const requestFlag = &frameBufferReInitRequest();  // 40214854/5c s2
    if (*requestFlag == 0)
        return;                   // 40214860/6c ->
                                  //  40214950 epilogue
    ::kernel::iosSetScreenEnv();  // 40214874

    int32_t* const blocks = &::manager::genv()->imageBlock;  // 40214878/7c s0
    vramDeleteBlock(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(blocks[0])));       // 40214880/84
    vramDeleteBlock(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(blocks[1])));       // 40214888/8c
    vramDeleteBlock(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(blocks[2])));       // 40214890/94
    vramEnd();                                                                                  // 40214898
    vramInit();                                                                                 // 402148a0

    // 402148a8 jal (delay slot nop), then 402148b0 jal whose delay slot `daddu s1,v0,zero` at
    // 402148b4 captures the FIRST call's v0 -- a delay slot executes before the jump takes
    // effect, so s1 holds the first result and the second call's v0 is what 402148c0 subtracts.
    const int32_t fbSizeTBP0 = ::kernel::getFrameBufferSizeTBP();  // 402148a8 -> s1
    const int32_t fbSizeTBP1 = ::kernel::getFrameBufferSizeTBP();  // 402148b0 -> v0

    blocks[0] = vramCreateBlock(static_cast<int32_t>(cell::manager::vramBlockNameImage),  // "image"// 402148bc/c4
                                ::manager::kVramBlockImage,                               // 402148d0 delay
                                fbSizeTBP0,                                               // 402148c8 a2=s1
                                16187 - fbSizeTBP1);                                      // 402148b8/c0
                                                                                          // 402148d8 sw 0(s0)
    blocks[1] = vramCreateBlock(static_cast<int32_t>(cell::manager::vramBlockNameClut),   // "clut" // 402148d4/dc
                                ::manager::kVramBlockClut,                                // 402148e0
                                16187,                                                    // 402148e4
                                125);                                                     // 402148ec delay
                                                                                          // 402148f4 sw 4(s0)
    blocks[2] =
        vramCreateBlock(static_cast<int32_t>(cell::manager::vramBlockNameEffect),  // "effect"// 402148f0/908 delay
                        ::manager::kVramBlockImage,                                // 402148f8
                        16320,                                                     // 402148fc
                        64);                                                       // 40214900
                                                                                   // 40214910 sw 8(s0)
    shadowReInit();                                                // 4021490c
    windowReInit();                                                // 40214914
    inWaterEffectInit(0);                                          // 4021491c/20
    ::kernel::iosGsChangeScreenOffset();                           // 40214924

    int32_t* const callbackCell = &frameBufferReInitCallback();                  // 4021492c/30 s0
    if (*callbackCell != 0)                                                         // 40214934/38
        aomcc_graphFrame_execReInitCallback(static_cast<uint32_t>(*callbackCell));  // 40214940 jalr
    *callbackCell = 0;                                                              // 4021493c / 48
    *requestFlag = 0;                                                               // 4021494c sw 0(s2)
}

}  // namespace manager
