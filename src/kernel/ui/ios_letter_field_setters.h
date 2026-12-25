#pragma once
#include "../kernel_decls.h"

namespace kernel {

// Exact port of setLetterReceiver (PREVIEW KERNEL 0x4001A918)
// Name invented: not in the binary
// UPGRADED: mods -- setLetterReceiver is hookable
inline void setLetterReceiver(Letter* letter, int32_t recvObj, int32_t recvGroup, LetterType* lt) {
    AOM_MOD_HOOK(setLetterReceiver, letter, recvObj, recvGroup, lt);
    const int32_t kind = lt->kind;                               // 4001a918 lw v0,0(a3)
    const int32_t receiver = (kind != 0) ? recvGroup : recvObj;  // 4001a91c movn a1,a2,v0
    letter->receiver = receiver;                                 // 4001a924 sw a1,20(a0)
}

// Exact port of clearLetterPost (PREVIEW KERNEL 0x4001AD70)
// Name invented: not in the binary
// UPGRADED: mods -- clearLetterPost is hookable
inline void clearLetterPost(LetterPost* post) {
    AOM_MOD_HOOK(clearLetterPost, post);
    post->iter = 0;
    post->count = 0;
    post->head = 0;
    post->tail = 0;
    post->cur = 0;
}

}  // namespace kernel
