#pragma once
#include <cstdio>
#include "../kernel_decls.h"
#include "ios_letter_field_setters.h"

extern "C" int32_t aomcc_letter_execLetterTypeHook(uint32_t ps2CodeWord, int32_t a0, int32_t a1);

namespace kernel {

// ---------------------------------------------------------------------------------------------
// LetterType registration + type store (.bss cells 0x400BD198[20]: sect 11 + 0x86558)
// ---------------------------------------------------------------------------------------------

// Exact port of constructor_letter_type (PREVIEW KERNEL 0x4001AEF8)
// UPGRADED: mods -- constructor_letter_type is hookable
//   4001aef8 `addiu v0,zero,2` / 4001af00 `sw v0,0(a0)`; +4/+8/+0xC/+0x10/+0x14 zeroed.
//   A fresh type is kind 2 (full group walk); the registrant fills the other five cells.
inline void constructor_letter_type(LetterType* lt) {
    AOM_MOD_HOOK(constructor_letter_type, lt);
    lt->kind = 2;
    lt->headerSize = 0;
    lt->createHook = 0;
    lt->filterCb = 0;
    lt->contentsSize = 0;
    lt->contentsInitHook = 0;
}

// Exact port of init_letter_type_store (PREVIEW KERNEL 0x4001AF58):
// UPGRADED: mods -- init_letter_type_store is hookable
//   zeroes the 20 LetterType* words at 0x400BD198 DESCENDING (start +0x4C @4001af64,
//   `bgez v1` loop @4001af7c, delay `addiu v0,-4`).
inline void init_letter_type_store() {
    AOM_MOD_HOOK(init_letter_type_store);
    uint32_t* store = letterTypeStore();
    for (int32_t i = LETTER_MAX_TYPES - 1; i >= 0; --i)
        store[i] = 0;
}

// Exact port of entry_new_letter_type (PREVIEW KERNEL 0x4001AF18):
// UPGRADED: mods -- entry_new_letter_type is hookable
inline int32_t entry_new_letter_type(LetterType* lt) {
    AOM_MOD_HOOK(entry_new_letter_type, lt);
    uint32_t* slot = letterTypeStore();
    for (int32_t i = 0; i < LETTER_MAX_TYPES; ++i, ++slot) {                 // 4001af40 slti 20 / 4001af48 +4
        if (*slot == 0) {                                                    // 4001af28/4001af2c
            *slot = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lt));  // 4001af34
            return i;                                                        // 4001af3c
        }
    }
    return -1;  // 4001af50
}

// Exact port of get_letter_type (PREVIEW KERNEL 0x4001AF90):
// UPGRADED: mods -- get_letter_type is hookable
inline LetterType* get_letter_type(int32_t typeIdx) {
    AOM_MOD_HOOK(get_letter_type, typeIdx);
    if (static_cast<uint32_t>(typeIdx) >= static_cast<uint32_t>(LETTER_MAX_TYPES))
        return nullptr;
    const uint32_t w = letterTypeStore()[typeIdx];  // 4001afa8
    return reinterpret_cast<LetterType*>(static_cast<uintptr_t>(w));
}

// ---------------------------------------------------------------------------------------------
// Letter accessors + refcounts
// ---------------------------------------------------------------------------------------------

// Exact port of is_hope_letter_type (PREVIEW KERNEL 0x4001A900)
// UPGRADED: mods -- is_hope_letter_type is hookable
inline int32_t is_hope_letter_type(Letter* letter, int32_t typeId) {
    AOM_MOD_HOOK(is_hope_letter_type, letter, typeId);
    return (letter->typeId == typeId) ? 1 : 0;
}

// Exact port of get_letter_contents_data (PREVIEW KERNEL 0x4001A910): `jr ra; lw v0,28(a0)`.
// UPGRADED: mods -- get_letter_contents_data is hookable
//   Returns *(letter+0x1C) — region B (contents). No null guard in the binary.
inline int32_t* get_letter_contents_data(Letter* letter) {
    AOM_MOD_HOOK(get_letter_contents_data, letter);
    return reinterpret_cast<int32_t*>(static_cast<uintptr_t>(letter->contents));
}

// Exact port of increment_letter_refcount (PREVIEW KERNEL 0x4001A928)
// *(letter+0)++.
// UPGRADED: mods -- increment_letter_refcount is hookable
inline void increment_letter_refcount(Letter* letter) {
    AOM_MOD_HOOK(increment_letter_refcount, letter);
    letter->refcount += 1;
}

// Exact port of decrement_letter_refcount (PREVIEW KERNEL 0x4001A938):
// UPGRADED: mods -- decrement_letter_refcount is hookable
inline int32_t decrement_letter_refcount(int32_t* letterSlot) {
    AOM_MOD_HOOK(decrement_letter_refcount, letterSlot);
    Letter* l = reinterpret_cast<Letter*>(static_cast<uintptr_t>(static_cast<uint32_t>(*letterSlot)));  // 4001a948
    if (l == nullptr)
        return 0;            // 4001a94c (a1=0 in delay)
    l->refcount -= 1;        // 4001a954..4001a95c
    if (l->refcount != 0) {  // 4001a960/4001a964 reload; 4001a968 bnel
        *letterSlot = 0;     //   delay (taken-only)
        return 0;
    }
    iosFree(l);       // 4001a970 jal 0x40003b38
    *letterSlot = 0;  // 4001a97c
    return 1;         // 4001a978
}

// Exact port of is_letter_reach_time (PREVIEW KERNEL 0x4001A998)
// UPGRADED: mods -- is_letter_reach_time is hookable
inline int32_t is_letter_reach_time(Letter* letter, float dt) {
    AOM_MOD_HOOK(is_letter_reach_time, letter, dt);
    const float elapsed = letter->reachElapsed;  // lwc1 f1,8(a0)
    const float reach = letter->reachTime;       // lwc1 f0,4(a0)
    if (reach <= elapsed)
        return 1;                         // c.ole.s / bc1t
    letter->reachElapsed = elapsed + dt;  // add.s f0,f1,f12 ; swc1 f0,8(a0)
    return 0;
}

// Exact port of is_init_letter_called (PREVIEW KERNEL 0x4001A9C0)
// `jr ra; lw v0,32(a0)`.
// UPGRADED: mods -- is_init_letter_called is hookable
inline int32_t is_init_letter_called(Letter* letter) {
    AOM_MOD_HOOK(is_init_letter_called, letter);
    return letter->sendable;
}

// Exact port of get_reference_letter_type (PREVIEW KERNEL 0x4001A9C8)
// UPGRADED: mods -- get_reference_letter_type is hookable
inline LetterType* get_reference_letter_type(Letter* letter) {
    AOM_MOD_HOOK(get_reference_letter_type, letter);
    return reinterpret_cast<LetterType*>(static_cast<uintptr_t>(letter->lt));
}

// Exact port of get_letter_receiver_obj_group (PREVIEW KERNEL 0x4001A9D0)
// `jr ra; lw v0,20(a0)`.
// UPGRADED: mods -- get_letter_receiver_obj_group is hookable
//   +0x14 = receiver cell: an OBJECT when LT.kind==0, a GROUP when kind!=0 (the movn in the
//   local writer 0x4001A918, inlined in create_letter below).
inline int32_t get_letter_receiver_obj_group(Letter* letter) {
    AOM_MOD_HOOK(get_letter_receiver_obj_group, letter);
    return letter->receiver;  // lw v0,20(a0)
}

// Exact port of get_letter_receiver_data (PREVIEW KERNEL 0x4001A9D8)
// `jr ra; lw v0,24(a0)` = *(letter+0x18) — region A (the header block). This is the a1 the deliver jalr passes.
// UPGRADED: mods -- get_letter_receiver_data is hookable
inline int32_t get_letter_receiver_data(Letter* letter) {
    AOM_MOD_HOOK(get_letter_receiver_data, letter);
    return static_cast<int32_t>(letter->header);
}

// ---------------------------------------------------------------------------------------------
// Posts (raw 20-byte records; node chain on +4 head / +8 tail)
// ---------------------------------------------------------------------------------------------

// Exact port of create_letter_post (PREVIEW KERNEL 0x4001AC30):
// UPGRADED: mods -- create_letter_post is hookable
//   iosMallocAlign(*(g_pLetterMem 0x40033320), 0x14, 0x10) (4001ac48 jal 0x40003848), then
//   calls the symtab-absent 6-insn zeroer 0x4001AD70 (4001ac54 jal 0x4001ad70).
//   No null check in the binary.
inline LetterPost* create_letter_post() {
    AOM_MOD_HOOK(create_letter_post);
    LetterPost* post = reinterpret_cast<LetterPost*>(iosMallocAlign(static_cast<Partition>(g_pLetterMem()),  // 4001ac38
                                                                    20, 16));  // 4001ac3c/4001ac4c
    clearLetterPost(post);                                                     // 4001ac54 jal 0x4001ad70
    return post;
}

// Exact port of open_letter_post (PREVIEW KERNEL 0x4001AD28)
// UPGRADED: mods -- open_letter_post is hookable
//   *(post+0xC)=0; *(post+0x10)=*(post+4) — snapshots the chain head into the iter cursor.
inline void open_letter_post(LetterPost* post) {
    AOM_MOD_HOOK(open_letter_post, post);
    post->cur = 0;            // 4001ad2c
    post->iter = post->head;  // 4001ad28/4001ad34
}

// Exact port of get_next_letter_in_post (PREVIEW KERNEL 0x4001AD38) — the pump's iterator:
// UPGRADED: mods -- get_next_letter_in_post is hookable
inline Letter* get_next_letter_in_post(LetterPost* post) {
    AOM_MOD_HOOK(get_next_letter_in_post, post);
    const uint32_t n = post->iter;  // 4001ad38
    if (n == 0)
        return nullptr;  // 4001ad3c beql
    LetterNode* node = ::kernel::ps2mem::ps2ptr<LetterNode>(static_cast<std::uint32_t>(n));
    post->cur = n;                                                           // 4001ad44
    post->iter = node->next;                                                 // 4001ad48/4001ad50
    return reinterpret_cast<Letter*>(static_cast<uintptr_t>(node->letter));  // 4001ad4c
}

// Exact port of close_letter_post (PREVIEW KERNEL 0x4001AD60)
// iter=0; cur=0.
// UPGRADED: mods -- close_letter_post is hookable
inline void close_letter_post(LetterPost* post) {
    AOM_MOD_HOOK(close_letter_post, post);
    post->iter = 0;  // 4001ad60
    post->cur = 0;   // 4001ad68 (delay)
}

// Exact port of get_total_letter_in_post (PREVIEW KERNEL 0x4001AD20)
// UPGRADED: mods -- get_total_letter_in_post is hookable
inline int32_t get_total_letter_in_post(LetterPost* post) {
    AOM_MOD_HOOK(get_total_letter_in_post, post);
    return post->count;
}

// Exact port of push_back_letter_in_post (PREVIEW KERNEL 0x4001AD88):
// UPGRADED: mods -- push_back_letter_in_post is hookable
inline void push_back_letter_in_post(LetterPost* post, Letter* letter) {
    AOM_MOD_HOOK(push_back_letter_in_post, post, letter);
    LetterNode* node = reinterpret_cast<LetterNode*>(iosMallocAlign(static_cast<Partition>(g_pLetterMem()),  // 4001ad98
                                                                    12, 16));  // 4001adb4/4001ad9c
    const uint32_t n32 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node));
    node->letter = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(letter));  // 4001adc0
    node->next = 0;                                                             // 4001adc8 (delay)
    increment_letter_refcount(letter);                                          // 4001adc4
    if (post->count == 0) {                                                     // 4001adcc/4001add0 bnel
        node->prev = 0;                                                         // 4001add8
        post->tail = n32;                                                       // 4001addc
        post->head = n32;                                                       // 4001ade4 (delay)
    } else {
        node->prev = post->tail;  // 4001add4 (delay) / 4001ade8
        LetterNode* oldTail = ::kernel::ps2mem::ps2ptr<LetterNode>(static_cast<std::uint32_t>(post->tail));  // 4001adec
        oldTail->next = n32;                                                                                 // 4001adf0
        post->tail = n32;                                                                                    // 4001adf4
    }
    post->count += 1;  // 4001adf8/4001ae00/4001ae08
}

// Exact port of discard_all_letter_in_post (PREVIEW KERNEL 0x4001ACB0):
// UPGRADED: mods -- discard_all_letter_in_post is hookable
inline void discard_all_letter_in_post(LetterPost* post) {
    AOM_MOD_HOOK(discard_all_letter_in_post, post);
    uint32_t n = post->head;  // 4001acc8
    while (n != 0) {          // 4001accc beql / 4001acec bnel
        LetterNode* node = reinterpret_cast<LetterNode*>(static_cast<uintptr_t>(n));
        const uint32_t next = node->next;                             // 4001acd4 (saved BEFORE release)
        decrement_letter_refcount(reinterpret_cast<int32_t*>(node));  // 4001acd8 (node = slot)
        iosFree(node);                                                // 4001ace4
        n = next;
    }
    post->iter = 0;   // 4001acf4 / 4001acd0
    post->count = 0;  // 4001acf8
    post->head = 0;   // 4001acfc
    post->tail = 0;   // 4001ad00
    post->cur = 0;    // 4001ad04
}

// Exact port of discard_selecting_letter_in_post (PREVIEW KERNEL 0x4001AE20):
// UPGRADED: mods -- discard_selecting_letter_in_post is hookable
inline void discard_selecting_letter_in_post(LetterPost* post) {
    AOM_MOD_HOOK(discard_selecting_letter_in_post, post);
    const uint32_t cur32 = post->cur;  // 4001ae34
    if (cur32 == 0)
        return;  // 4001ae38
    LetterNode* cur = reinterpret_cast<LetterNode*>(static_cast<uintptr_t>(cur32));
    if (post->count == 1) {                                          // 4001ae40/4001ae44 bnel
        decrement_letter_refcount(reinterpret_cast<int32_t*>(cur));  // 4001ae4c
        iosFree(cur);                                                // 4001ae54
        post->count = 0;                                             // 4001ae5c
        post->iter = 0;                                              // 4001ae60
        post->head = 0;                                              // 4001ae64
        post->tail = 0;                                              // 4001ae68
        post->cur = 0;                                               // 4001ae70 (delay)
        return;                                                      // 4001ae6c b 4001aee0
    }
    if (cur32 == post->head) {            // 4001ae48 (delay) / 4001ae78 bnel
        const uint32_t next = cur->next;  // 4001ae80
        post->head = next;                // 4001ae84
        ::kernel::ps2mem::ps2ptr<LetterNode>(static_cast<std::uint32_t>(next))->prev = 0;  // 4001ae8c
    } else if (cur32 == post->tail) {     // 4001ae7c (delay) / 4001ae90 bnel
        const uint32_t prev = cur->prev;  // 4001ae98
        post->tail = prev;                // 4001ae9c
        ::kernel::ps2mem::ps2ptr<LetterNode>(static_cast<std::uint32_t>(prev))->next = 0;  // 4001aea4
    } else {                                                                               // middle
        reinterpret_cast<LetterNode*>(static_cast<uintptr_t>(cur->prev))->next =
            cur->next;  // 4001ae94 (delay) / 4001aea8/4001aeac
        reinterpret_cast<LetterNode*>(static_cast<uintptr_t>(cur->next))->prev = cur->prev;  // 4001aeb0..4001aeb8
    }
    cur = reinterpret_cast<LetterNode*>(static_cast<uintptr_t>(post->cur));  // 4001aebc reload
    decrement_letter_refcount(reinterpret_cast<int32_t*>(cur));              // 4001aec0
    iosFree(cur);                                                            // 4001aec8
    post->cur = 0;                                                           // 4001aed0
    post->count -= 1;                                                        // 4001aed4..4001aedc
}

// Exact port of check_free_letter_post (PREVIEW KERNEL 0x4001AC70):
// UPGRADED: mods -- check_free_letter_post is hookable
inline void check_free_letter_post(uint32_t* postSlot) {
    AOM_MOD_HOOK(check_free_letter_post, postSlot);
    const uint32_t p = *postSlot;  // 4001ac80
    if (p == 0)
        return;                                                                                       // 4001ac84
    discard_all_letter_in_post(::kernel::ps2mem::ps2ptr<LetterPost>(static_cast<std::uint32_t>(p)));  // 4001ac8c
    iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(*postSlot)));  // 4001ac94/4001ac98
    *postSlot = 0;                                                                   // 4001ac9c
}

// ---------------------------------------------------------------------------------------------
// Letter lifecycle: create / init / send
// ---------------------------------------------------------------------------------------------

// Exact port of create_letter (PREVIEW KERNEL 0x4001A7B0):
// UPGRADED: mods -- create_letter is hookable
inline Letter* create_letter(int32_t* headerOut, int32_t* contentsOut, int32_t typeIdx, int32_t recvObj,
                             int32_t recvGroup) {
    AOM_MOD_HOOK(create_letter, headerOut, contentsOut, typeIdx, recvObj, recvGroup);
    LetterType* lt = get_letter_type(typeIdx);  // 4001a7e8
    if (lt == nullptr)
        return nullptr;  // 4001a7f4
    Letter* l = reinterpret_cast<Letter*>(
        iosMallocAlign(static_cast<Partition>(g_pLetterMem()),                         // 4001a808
                       static_cast<size_t>(lt->headerSize + lt->contentsSize + 0x30),  // 4001a80c/4001a814
                       16));                                                           // 4001a7f8
    if (l == nullptr)
        return nullptr;                                                        // 4001a828
    l->typeId = typeIdx;                                                       // 4001a834
    l->refcount = 1;                                                           // 4001a830/4001a838
    l->reachTime = 0.0f;                                                       // 4001a83c
    l->reachElapsed = 0.0f;                                                    // 4001a840
    l->lt = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lt));            // 4001a848 (delay)
    setLetterReceiver(l, recvObj, recvGroup, lt);                              // 4001a844 jal 0x4001a918
    l->header = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(l)) + 0x30;  // 4001a84c/4001a850
    if (lt->createHook != 0) {                                                 // 4001a854..4001a85c beql
        aomcc_letter_execLetterTypeHook(lt->createHook, static_cast<int32_t>(l->header),
                                        0);  // 4001a864 jalr (a0=header)
    }
    LetterType* lt2 =
        ::kernel::ps2mem::ps2ptr<LetterType>(static_cast<std::uint32_t>(l->lt));  // 4001a854/4001a86c reload
    l->contents = l->header + static_cast<uint32_t>(lt2->headerSize);             // 4001a874..4001a87c
    if (lt2->contentsInitHook != 0) {                                             // 4001a884/4001a888 beql
        aomcc_letter_execLetterTypeHook(lt2->contentsInitHook, static_cast<int32_t>(l->contents),
                                        0);  // 4001a890 jalr (a0=contents)
    }
    l->sendable = 0;                                   // 4001a88c (delay) / 4001a89c
    *headerOut = static_cast<int32_t>(l->header);      // 4001a8a4
    *contentsOut = static_cast<int32_t>(l->contents);  // 4001a8a8/4001a8b0 (delay)
    return l;                                          // 4001a8a0
}

// Exact port of init_letter (PREVIEW KERNEL 0x4001A8E8)
// UPGRADED: mods -- init_letter is hookable
inline void init_letter(Letter* letter, int32_t* headerSlot, int32_t* contentsSlot) {
    AOM_MOD_HOOK(init_letter, letter, headerSlot, contentsSlot);
    *headerSlot = 0;       // 4001a8ec
    *contentsSlot = 0;     // 4001a8f0
    letter->sendable = 1;  // 4001a8e8/4001a8f8 (delay)
}

// Exact port of send_letter (PREVIEW KERNEL 0x4001AB78)
// UPGRADED: mods -- send_letter is hookable
//   a0 is the caller's LETTER SLOT (&letter): push_back_letter_in_post(*(0x400BD190) root post,
//   *(slot)) (4001ab8c/4001ab94/4001ab90); decrement_letter_refcount(slot) (4001ab98 — both
//   of its arms zero the slot); *(slot)=0 again (4001aba0).
inline void send_letter(int32_t* letterSlot) {
    AOM_MOD_HOOK(send_letter, letterSlot);
    LetterPost* root = reinterpret_cast<LetterPost*>(static_cast<uintptr_t>(letterRootPost()));  // 4001ab7c/4001ab8c
    push_back_letter_in_post(
        root,
        reinterpret_cast<Letter*>(static_cast<uintptr_t>(static_cast<uint32_t>(*letterSlot))));  // 4001ab90/4001ab94
    decrement_letter_refcount(letterSlot);                                                       // 4001ab98
    *letterSlot = 0;                                                                             // 4001aba0
}

// ---------------------------------------------------------------------------------------------
// Delivery: the callback jalr + the per-frame pump
// ---------------------------------------------------------------------------------------------

// Exact port of deliverLetter (PREVIEW KERNEL 0x4001ABB8)
// Name invented: not in the binary
// UPGRADED: mods -- deliverLetter is hookable
// the symtab-absent deliver routine at KERNEL 0x4001ABB8 (30 insns; the
inline int32_t deliverLetter(int32_t obj, Letter* letter, LetterType* lt) {
    AOM_MOD_HOOK(deliverLetter, obj, letter, lt);
    if (lt->filterCb != 0) {                                                            // 4001abd8/4001abdc
        const int32_t regionA = get_letter_receiver_data(letter);                       // 4001abe4
        const int32_t r = aomcc_letter_execLetterTypeHook(lt->filterCb, obj, regionA);  // 4001abec/4001abf4 jalr
        if (r != 1)
            return 0;  // 4001abfc/4001ac00
    }
    LetterPost* post = ::kernel::ps2mem::ps2ptr<LetterPost>(static_cast<std::uint32_t>(
        ::kernel::ps2mem::ps2ptr<IsysLetterObj>(static_cast<std::uint32_t>(obj))->letterPost));  // 4001ac08
    push_back_letter_in_post(post, letter);                                                      // 4001ac0c
    return 1;                                                                                    // 4001ac14
}

// Exact port of doit_letter_manager (PREVIEW KERNEL 0x4001A9E0)
// the per-frame pump.
// UPGRADED: mods -- doit_letter_manager is hookable
inline void doit_letter_manager() {
    AOM_MOD_HOOK(doit_letter_manager);
    open_letter_post(reinterpret_cast<LetterPost*>(static_cast<uintptr_t>(letterRootPost())));  // 4001a9ec/4001aa08
    for (;;) {
        Letter* letter = get_next_letter_in_post(  // 4001aafc (a0 reloaded 4001ab00)
            reinterpret_cast<LetterPost*>(static_cast<uintptr_t>(letterRootPost())));
        if (letter == nullptr)
            break;                                                                        // 4001ab08 bne
        LetterType* lt = get_reference_letter_type(letter);                               // 4001aa18
        if (lt->kind == 0) {                                                              // 4001aa24/4001aa28 bnel
            const int32_t obj = isysGetLetterObj(get_letter_receiver_obj_group(letter));  // 4001aa30/4001aa38
            if (obj != 0) {                                                               // 4001aa40
                deliverLetter(obj, letter, lt);                                           // 4001aa50
            } else {
                // PS2 `break` @4001aa60, then b 4001aafc — loud, then next letter.
                std::fprintf(stderr,
                             "[letter] doit_letter_manager: single receiver 0x%08x "
                             "rejected by isysGetLetterObj (PS2 `break` 0x4001aa60)\n",
                             static_cast<unsigned>(get_letter_receiver_obj_group(letter)));
            }
        } else {
            int32_t lastObj = 0;                                                        // 4001aa74 (s3)
            int32_t cursor = isysGroupForFirst(get_letter_receiver_obj_group(letter));  // 4001aa70/4001aa80
            while (cursor != 0) {                                                       // 4001aaa4
                lastObj = cursor;  // 4001aaac `lw s3,0(s0)` — HOST SEAM: cursor IS the object
                const int32_t obj = isysGetLetterObj(lastObj);  // 4001aab0
                if (obj == 0) {
                    // PS2 `break` @4001aa90, then falls into ForNext — loud, then continue.
                    std::fprintf(stderr,
                                 "[letter] doit_letter_manager: group node 0x%08x "
                                 "rejected by isysGetLetterObj (PS2 `break` 0x4001aa90)\n",
                                 static_cast<unsigned>(lastObj));
                } else {
                    const int32_t r = deliverLetter(obj, letter, lt);  // 4001aac8
                    if (r == 1 && lt->kind == 1)
                        break;  // 4001aad4/4001aadc/4001aae0
                }
                cursor = isysGroupForNext(cursor);  // 4001aa98
            }
            if (lastObj != 0)
                isysGroupForExit(lastObj);  // 4001aae8/4001aaf4
        }
    }
    discard_all_letter_in_post(
        reinterpret_cast<LetterPost*>(static_cast<uintptr_t>(letterRootPost())));                // 4001ab10/4001ab14
    close_letter_post(reinterpret_cast<LetterPost*>(static_cast<uintptr_t>(letterRootPost())));  // 4001ab18/4001ab38
}

// ---------------------------------------------------------------------------------------------
// Manager init + the isys object entry points
// ---------------------------------------------------------------------------------------------

// Exact port of init_letter_manager (PREVIEW KERNEL 0x4001AB40):
// UPGRADED: mods -- init_letter_manager is hookable
inline void init_letter_manager() {
    AOM_MOD_HOOK(init_letter_manager);
    init_letter_type_store();                                                                     // 4001ab48
    reinterpret_cast<uint32_t&>(g_pLetterMem()) = ::kernel::rootPtn;                              // 4001ab60
    letterRootPost() = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(create_letter_post()));  // 4001ab5c/4001ab6c
}

// Exact port of isysInitISYSLetterObj (PREVIEW KERNEL 0x4001A680)
// kernel_full line 496
// UPGRADED: mods -- isysInitISYSLetterObj is hookable
inline void isysInitISYSLetterObj(int32_t obj) {
    AOM_MOD_HOOK(isysInitISYSLetterObj, obj);
    ::kernel::ps2mem::ps2ptr<IsysLetterObj>(static_cast<std::uint32_t>(obj))->letterPost =
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(create_letter_post()));
}

// Exact port of isysFlushISYSLetterObj (PREVIEW KERNEL 0x4001A6A8)
// UPGRADED: mods -- isysFlushISYSLetterObj is hookable
inline void isysFlushISYSLetterObj(int32_t obj) {
    AOM_MOD_HOOK(isysFlushISYSLetterObj, obj);
    check_free_letter_post(
        &::kernel::ps2mem::ps2ptr<IsysLetterObj>(static_cast<std::uint32_t>(obj))->letterPost);  // 4001a6ac/4001a6b8
}

// Exact port of isysLetterObjDiscardLetterAll (PREVIEW KERNEL 0x4001A700):
// UPGRADED: mods -- isysLetterObjDiscardLetterAll is hookable
inline void isysLetterObjDiscardLetterAll(int32_t obj) {
    AOM_MOD_HOOK(isysLetterObjDiscardLetterAll, obj);
    // obj is 0 for any fiber with no published psObj; 4001a70c `lbu` then reads low RAM and
    // gets 0, so cls falls to the default arm and the body returns. A raw cast faults instead.
    const uint8_t cls = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->type;  // 4001a70c
    switch (cls) {
    case ::kernel::kScriptObj:
    case ::kernel::kScriptCharObj:
    case ::kernel::kScriptLayoutObj:
    case ::kernel::kScriptAnimationObj:
    case ::kernel::kScriptLwsOrientObj:
        break;  // 0x40035BF0 -> 4001a738 (v0=obj), proceed
    default:
        return;  // 0x40035BF0 -> 4001a740 (v0=0) -> 4001a7a0
    }
    LetterPost* post = ::kernel::ps2mem::ps2ptr<LetterPost>(static_cast<std::uint32_t>(
        ::kernel::ps2mem::ps2ptr<IsysLetterObj>(static_cast<uint32_t>(obj))->letterPost));  // 4001a774
    open_letter_post(post);                                                                 // 4001a778
    discard_all_letter_in_post(post);                                                       // 4001a780
    close_letter_post(post);                                                                // 4001a794 tail j
}

// Exact port of isysGetLetterObj (PREVIEW KERNEL 0x4001A6C0)
// UPGRADED: mods -- isysGetLetterObj is hookable
inline int32_t isysGetLetterObj(int32_t obj) {
    AOM_MOD_HOOK(isysGetLetterObj, obj);
    const uint8_t cls =
        ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->type;  // lbu @0x4001a6c0
    switch (cls) {
    case ::kernel::kScriptObj:
    case ::kernel::kScriptCharObj:
    case ::kernel::kScriptLayoutObj:
    case ::kernel::kScriptAnimationObj:
    case ::kernel::kScriptLwsOrientObj:
        return obj;  // table -> 0x4001A6F0
    default:
        return 0;  // table / range -> 0x4001A6F8
    }
}

}  // namespace kernel
