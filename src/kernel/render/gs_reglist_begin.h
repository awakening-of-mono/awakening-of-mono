#pragma once

#include "../kernel_decls.h"

namespace kernel {

// Exact port of gsRegBegin (PREVIEW KERNEL 0x40015FC8), 58 instructions:
// UPGRADED: mods -- gsRegBegin is hookable
inline int32_t gsRegBegin() {
    AOM_MOD_HOOK(gsRegBegin);
    std::uint32_t* const stateCell = &gsRegListState();
    std::uint32_t* const s0 = stateCell;

    // 0x40015fdc-0x40015fe8: lw v0,0(s0) / sw zero,28(v0)
    GsReglist* const v0_base = ps2mem::ps2ptr<GsReglist>(*s0);
    v0_base->dropWrites = 0;

    int32_t packet = iosGetPacketPtrPath1();

    // 0x40015fec-0x40015ff0: lw v1,0(s0) / sw v0,12(v1)
    GsReglist* rec = ps2mem::ps2ptr<GsReglist>(*s0);
    rec->packetPtr = packet;

    // 0x40015ff4-0x40015ff8: lw v1,0(s0) / lw v0,12(v1)
    rec = ps2mem::ps2ptr<GsReglist>(*s0);
    packet = rec->packetPtr;

    // 0x40015ffc-0x40016020: test the packet pointer
    if (packet == 0) {
        // Branch taken: no packet
        // 0x40016004-0x4001600c: set flag to 1 and jump to 0x40016024
        rec->dropWrites = 1;
    } else {
        // Branch not taken
        // 0x40016010-0x40016020: chain the packet
        rec->dmaTagAddr = packet;
        rec = ps2mem::ps2ptr<GsReglist>(*s0);
        packet = rec->packetPtr;
        packet = packet + 8;
        rec->packetPtr = packet;
    }

    // 0x40016024-0x40016030: load a1 and test flag
    std::uint32_t* const a1 = s0;  // 0x40016000: daddu a1,s0,zero
    rec = ps2mem::ps2ptr<GsReglist>(*a1);
    int32_t flag = rec->dropWrites;

    if (flag != 0) {
        // Jump to 0x40016098
        rec = ps2mem::ps2ptr<GsReglist>(*stateCell);  // 0x40016030: lw v1,12828(s1)
        packet = rec->packetPtr;
        return packet;  // 0x4001609C reached via the bnel; same return value as the fall-through
    }

    // 0x40016034-0x40016090: flag was zero, do the full packet setup
    packet = rec->packetPtr;
    rec->listStart = packet;

    // 0x4001603c-0x40016050: write zero qword and advance pointer
    rec = ps2mem::ps2ptr<GsReglist>(*a1);
    std::uint32_t* cur = &rec->packetPtr;
    packet = *cur;
    *::kernel::ps2mem::ps2ptr<int64_t>(static_cast<std::uint32_t>(packet)) = 0;  // sd zero,0(v0)
    packet = packet + 8;
    *cur = packet;

    // 0x40016054-0x40016078: alignment check and conditional second zero qword
    rec = ps2mem::ps2ptr<GsReglist>(*a1);
    packet = rec->packetPtr;
    int32_t aligned = packet & 0x0003;

    if (aligned != 0) {
        // 0x40016064-0x40016078: write another zero qword
        std::uint32_t* const a0 = &rec->packetPtr;
        packet = *a0;
        *::kernel::ps2mem::ps2ptr<int64_t>(static_cast<std::uint32_t>(packet)) = 0;
        packet = packet + 8;
        *a0 = packet;
        rec = ps2mem::ps2ptr<GsReglist>(*a1);
    }

    // 0x4001607c-0x40016094: finalize packet state
    packet = rec->packetPtr;
    rec->gifTagAddr = packet;
    rec = ps2mem::ps2ptr<GsReglist>(*a1);
    packet = rec->packetPtr;
    packet = packet + 16;
    rec->packetPtr = packet;
    rec = ps2mem::ps2ptr<GsReglist>(*stateCell);  // 0x40016094: lw v1,12828(s1)

    return rec->packetPtr;
}

// Exact port of gsReg (PREVIEW KERNEL 0x400180E0)
// UPGRADED: mods -- gsReg is hookable
// Coverage: 18 of 18 instructions.
inline void gsReg(int32_t regAddr, int64_t regData) {
    AOM_MOD_HOOK(gsReg, regAddr, regData);
    // 400180e0/e4: lui v0,0x4003 / addiu a3,v0,12828
    std::uint32_t* const stateCell = &gsRegListState();

    GsReglist* rec = ps2mem::ps2ptr<GsReglist>(*stateCell);

    uint32_t v0 = rec->dropWrites;

    std::uint32_t* const packetCell = &rec->packetPtr;
    if (v0 != 0)
        return;

    v0 = *packetCell;

    *::kernel::ps2mem::ps2ptr<int64_t>(static_cast<std::uint32_t>(v0)) = regData;

    // 40018100/04: addiu v0,v0,8 / sw v0,0(a2)
    v0 = v0 + 8;
    *packetCell = v0;

    rec = ps2mem::ps2ptr<GsReglist>(*stateCell);

    std::uint32_t* const cur = &rec->packetPtr;

    v0 = *cur;

    *::kernel::ps2mem::ps2ptr<int64_t>(static_cast<std::uint32_t>(v0)) = static_cast<int64_t>(regAddr);

    // 40018118/1c: addiu v0,v0,8 / sw v0,0(v1)
    v0 = v0 + 8;
    *cur = v0;

    // 40018120/24: jr ra / nop
}

// Exact port of gsReglistBegin (PREVIEW KERNEL 0x400164A0)
// UPGRADED: mods -- gsReglistBegin is hookable
// Coverage: 57 of 57 instructions.
inline void gsReglistBegin() {
    AOM_MOD_HOOK(gsReglistBegin);
    std::uint32_t* const stateCell = &gsRegListState();

    GsReglist* const v0_cell = ps2mem::ps2ptr<GsReglist>(*stateCell);

    std::uint32_t* const s0 = stateCell;

    v0_cell->dropWrites = 0;

    int32_t packet = iosGetPacketPtrPath1();

    // 400164c8/cc: lw v1,0(s1) / sw v0,12(v1)
    GsReglist* rec = ps2mem::ps2ptr<GsReglist>(*stateCell);
    rec->packetPtr = packet;

    // 400164d0/d4: lw v1,0(s1) / lw v0,12(v1)
    rec = ps2mem::ps2ptr<GsReglist>(*stateCell);
    packet = rec->packetPtr;

    if (packet != 0) {
        rec->dmaTagAddr = packet;

        rec = ps2mem::ps2ptr<GsReglist>(*stateCell);
        packet = rec->packetPtr;
        packet = packet + 8;
        rec->packetPtr = packet;
    } else {
        rec->dropWrites = 1;
    }

    // 40016500/04: lw v1,0(s0) / lw v0,28(v1)
    rec = ps2mem::ps2ptr<GsReglist>(*s0);
    const int32_t flag = rec->dropWrites;

    if (flag != 0)
        return;

    // 40016510/14: lw v0,12(v1) / sw v0,4(v1)
    packet = rec->packetPtr;
    rec->listStart = packet;

    rec = ps2mem::ps2ptr<GsReglist>(*s0);
    std::uint32_t* const cur = &rec->packetPtr;
    packet = *cur;
    *::kernel::ps2mem::ps2ptr<int64_t>(static_cast<std::uint32_t>(packet)) = 0;
    packet = packet + 8;
    *cur = packet;

    // 40016530/34/38: lw v1,0(s0) / lw v0,12(v1) / andi v0,v0,0x0003
    rec = ps2mem::ps2ptr<GsReglist>(*s0);
    packet = rec->packetPtr;
    const int32_t aligned = packet & 0x0003;

    std::uint32_t* const packetCell = &rec->packetPtr;
    if (aligned != 0) {
        packet = *packetCell;
        *::kernel::ps2mem::ps2ptr<int64_t>(static_cast<std::uint32_t>(packet)) = 0;
        packet = packet + 8;
        *packetCell = packet;

        rec = ps2mem::ps2ptr<GsReglist>(*s0);
    }

    // 40016558/5c: lw v0,12(v1) / sw v0,8(v1)   -- DLS->[0x08] = the GIFtag address
    packet = rec->packetPtr;
    rec->gifTagAddr = packet;

    rec = ps2mem::ps2ptr<GsReglist>(*s0);
    packet = rec->packetPtr;
    packet = packet + 16;
    rec->packetPtr = packet;

    // 40016570..40016580: ld s0 / ld s1 / ld ra / jr ra / addiu sp,sp,32
}

}  // namespace kernel
