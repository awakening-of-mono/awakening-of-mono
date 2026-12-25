#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../window/window_class_struct.h"
#include "../asset/sheet_stream_desc_struct.h"
#include "shock_file_struct.h"

namespace manager {

// Exact port of usbdevKeybdGetStatus (PREVIEW MANAGER 0x402C4C68)
// (relocated2 0x40114C68).
// UPGRADED: mods -- usbdevKeybdGetStatus is hookable
inline int32_t usbdevKeybdGetStatus(int32_t index, int32_t requireMask, int32_t stateMask) {
    AOM_MOD_HOOK(usbdevKeybdGetStatus, index, requireMask, stateMask);
    const int32_t* const table = ::kernel::ps2mem::ps2ptr<const int32_t>(
        static_cast<std::uint32_t>(cell::manager::usbdevKeybdStatus));  // sect13 +0x68B0
    bool match = false;                                                 // daddu a0,zero,zero
    if ((table[index * 3] & requireMask) != 0) {                        // lw / and / beq
        const int32_t state = usbdevKeybdState();                       // lw v1,-4(a3)
        match = ((state & stateMask) ^ state) == 0;                     // and/xor/sltiu
    }
    return match;
}

inline int sheetFileGetDataAdrs(int sheetEntry);                                // 0x402D5F58
void sheetFileRead(uint32_t* handlePtr, uint64_t param2, int32_t bytesToRead);  // 0x402D5EE8
// Exact port of svdLoadFile (PREVIEW MANAGER 0x402C4B98)
// UPGRADED: mods -- svdLoadFile is hookable
inline int32_t svdLoadFile(uint8_t* file, int32_t a1 /*a1 -- never read; see ARITY above*/, int32_t size) {
    AOM_MOD_HOOK(svdLoadFile, file, a1, size);
    // iosMallocAlign and the sheet entry are ps2mem-arena pointers, inside the mapped low 4GB, so
    // their 32-bit PS2 addresses are the low words.
    using ::kernel::ps2mem::ps2ptr;
    const int32_t buf = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::kernel::iosMallocAlign(::kernel::rootPtn, static_cast<size_t>(static_cast<uint32_t>(size)), 16))));
    const int32_t vset = static_cast<int32_t>(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, 16, 16))));

    const int32_t voiceIndex = reinterpret_cast<const SheetFileLoadArg*>(file)->index;

    const int32_t ent =
        sheetFileGetDataAdrs(static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(file))));

    sheetFileRead(reinterpret_cast<uint32_t*>(file), static_cast<uint64_t>(static_cast<uint32_t>(buf)), size);

    ::kernel::Init_ShockVoiceSet(ps2ptr<void>(static_cast<uint32_t>(vset)), ps2ptr<void>(static_cast<uint32_t>(buf)));
    ::kernel::Shock_SetShockVoiceSet(voiceIndex,
                                     reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(vset))));

    ps2ptr<ShockFile>(static_cast<uint32_t>(ent))->voiceSet = vset;

    return 0;
}

inline void usbdevAddCallbackFunc(void* callback, int32_t type) {
    // Truncate the arena pointer to its 32-bit PS2 address: the list cells are 4 bytes wide and
    // sit 4 bytes apart from the keyboard state word, so a 64-bit store would clobber it.
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t node = static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, 8, 16)));  // (&rootPtn, 8, 16)
    ps2ptr<int32_t>(node)[0] =
        static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(callback)));  // sw s0,0(a1)
    ps2ptr<int32_t>(node)[1] = 0;                                                            // sw zero,4(a1)

    int32_t* head = nullptr;
    if (type == 0) {
        head = reinterpret_cast<int32_t*>(&usbdevCallbackList());  // sect13 +0x6850
    } else if (type == 1) {
        head = reinterpret_cast<int32_t*>(&usbdevKeybdCallbackList());  // sect13 +0x68A8
    } else {
        return;  // 40114cf0 b epilogue
    }

    if (*head == 0) {                        // lw v1,0(v0); beq
        *head = static_cast<int32_t>(node);  // sw a1,0(v0)
        return;
    }
    int32_t* cur = ps2ptr<int32_t>(static_cast<uint32_t>(*head));  // daddu a0,v1,zero
    while (cur[1] != 0)
        cur = ps2ptr<int32_t>(static_cast<uint32_t>(cur[1]));  // lw v0,4(a0); bne
    cur[1] = static_cast<int32_t>(node);                       // sw a1,4(a0)
}

// Exact port of mouseInit (RETAIL MANAGER 0x402D1FB8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402C4340 -- the screen size comes from getDrawScreenWidth/Height (retail KERNEL has no getScreenWidth/Height)
// UPGRADED: mods -- mouseInit is hookable
inline void mouseInit() {
    AOM_MOD_HOOK(mouseInit);
    usbdevAddCallbackFunc(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
                              ::kernel::name_registry::fn::manager::usbMouseEventCallback))),
                          0);

    USBMouseState* const st =
        ::kernel::ps2mem::ps2ptr<USBMouseState>(static_cast<std::uint32_t>(cell::manager::usbMouseState));

    const int32_t cx = 8 - (static_cast<int32_t>(::kernel::getDrawScreenWidth()) >> 1);   // 402C4370/74
    st->cursor_x = static_cast<float>(cx);                                                // 402C4384
    const int32_t cy = 8 - (static_cast<int32_t>(::kernel::getDrawScreenHeight()) >> 1);  // 402C438C/94
    st->cursor_y = static_cast<float>(cy);                                                // 402C43B4

    st->delta_x = 0.0f;            // 402C4398
    st->delta_y = 0.0f;            // 402C43DC
    st->delta_wheel = 0.0f;        // 402C43D8
    for (int i = 0; i < 3; ++i) {  // 402C4390..D4
        st->held[i] = 0;
        st->pressed[i] = 0;
        st->doubleClicked[i] = 0;
        st->released[i] = 0;
    }
}

}  // namespace manager
extern "C" int32_t aomcc_usbdev_execMouseCallback(uint32_t ps2CodeWord, const uint8_t* ev);  // link_bridges.h
namespace manager {

// Exact port of usbdevDispatchMouseCallbacks (RETAIL MANAGER 0x402D2AC8)
// Name invented: not in the binary
// The IOP mouse driver's callback: each node of the list at sect13 + 0x6850 gets the report.
inline int32_t usbdevDispatchMouseCallbacks(const uint8_t* ev) {
    using ::kernel::ps2mem::ps2ptr;
    uint32_t node = usbdevCallbackList();
    while (node != 0) {
        aomcc_usbdev_execMouseCallback(ps2ptr<uint32_t>(node)[0], ev);  // 402d2af0 jalr v0
        node = ps2ptr<uint32_t>(node)[1];
    }
    return 1;
}

inline void kbInit();                                                    // 0x402C1700
inline void mouseGetStatus(uint8_t* outState);                           // window/window_system.h
inline int32_t kbGetStatus(int32_t* deviceTable, int32_t* modifierOut);

// Exact port of usbdevInit (RETAIL MANAGER 0x402D2A28)
// UPGRADED: mods -- usbdevInit is hookable
// UNRECOVERABLE: the RETURN TYPE.  `j kbGetStatus` leaves the callee's v0 in v0, but a `void`
// function whose last statement is a call compiles to the identical tail jump, so the binary
// cannot distinguish `void` from `int32_t`.  CHOICE: `void` -- tie-breakers are the signature that
// already stood here and its sibling usbdevFrameInit, which faced the identical tail call and
// chose `void`.
inline void usbdevInit() {
    AOM_MOD_HOOK(usbdevInit);
    const uintptr_t g = cell::manager::usbdevCallbackList;  // sect13 + 0x6920

    *reinterpret_cast<int32_t*>(g + 0) = 0;   // 40114da8 sw zero,0(s0)
    *reinterpret_cast<int32_t*>(g + 88) = 0;  // 40114db4 sw zero,88(s0)

    ::kernel::iosMouseSetCallBackFunc(  // 40114db0
        reinterpret_cast<void*>(static_cast<uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::usbdevDispatchMouseCallbacks))));
    ::kernel::iosKeybdSetCallBackFunc(  // 40114dbc
        reinterpret_cast<void*>(static_cast<uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::usbdevDispatchKeybdCallbacks))));

    mouseInit();  // 40114dc4
    kbInit();     // 40114dcc

    mouseGetStatus(reinterpret_cast<uint8_t*>(g + 4));  // 40114dd4, a0 = s0+4
    kbGetStatus(reinterpret_cast<int32_t*>(g + 96),     // 40114ddc, a0 = s0+96
                reinterpret_cast<int32_t*>(g + 92));    // 40114de0, a1 = s0+92
}

// Exact port of usbdevFrameInit (PREVIEW MANAGER 0x402C4DF8)
// UNRECOVERABLE: the RETURN TYPE.  `j kbGetStatus` leaves the callee's v0 in v0, but a `void`
// function whose last statement is a call compiles to the identical tail jump, so the binary
// cannot distinguish `void` from `int32_t` here.  CHOICE: `void` -- tie-breaker is the existing
// call site, gamecore/boot/gamecore_extern_decls.h:208 declares it `void`
// and gamecore/boot/game_loop.h discards the value.
inline void mouseGetStatus(uint8_t* outState);  // window/window_system.h  (see the re-point note above)
inline int32_t kbGetStatus(int32_t* deviceTable, int32_t* modifierOut);
// Exact port of usbdevFrameInit (PREVIEW MANAGER 0x402C4DF8)
// UPGRADED: mods -- usbdevFrameInit is hookable
inline void usbdevFrameInit() {
    AOM_MOD_HOOK(usbdevFrameInit);
    const uintptr_t g = cell::manager::usbdevMouseStatus;                  // sect13 + 0x6854
    mouseGetStatus(reinterpret_cast<uint8_t*>(g));    // 40114e0c, a0 = g
    kbGetStatus(reinterpret_cast<int32_t*>(g + 92),   // 40114e14, a0 = g+92
                reinterpret_cast<int32_t*>(g + 88));  // 40114e18, a1 = g+88
}

}  // namespace manager
