#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"  // vu0::vec4f + the COP2 macro-mode helpers used by zFog
#include "vram_node_struct.h"
#include "../../kernel/render/gs_hw_fields.h"

namespace manager {

// Exact port of zFogInit (PREVIEW MANAGER 0x4022DF48)
// UPGRADED: mods -- zFogInit is hookable
inline void zFogInit() {
    AOM_MOD_HOOK(zFogInit);
}

// Forward declaration for bgDraw (defined in bg_draw.h)
void bgDraw();

// Exact port of zFog (RETAIL MANAGER 0x40231378)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022DB90 -- draw-size getters, FRAME_1 on the draw buffer, retail camera offsets
// UPGRADED: mods -- zFog is hookable
inline void zFog() {
    AOM_MOD_HOOK(zFog);
    using ::kernel::getDrawScreenWidth;
    using ::kernel::getDrawScreenHeight;
    using ::kernel::gsReg;
    using ::kernel::gsRegBegin;
    using ::kernel::gsRegEnd;
    using ::kernel::iosDlPushLayer;
    using ::kernel::iosDlPopLayer;
    using ::kernel::iosSetRootDC;
    using ::kernel::spriteNoTexFast;
    using ::kernel::iosCopyMatrix;

    // Stack frame (sp-240)
    float fpRegs[2];  // f20, f21 saved at sp+224, sp+232
    int32_t sp[60];   // 240 bytes / 4

    int32_t s3 = 0;  // 4007dba4 daddu s3,zero,zero

    // 4007dbc8-4007dbd8: Screen dimensions
    int32_t s0 = getDrawScreenWidth();   // s0
    int32_t s1 = getDrawScreenHeight();  // s1

    // 4007dbdc-4007dc14: Calculate centered/scaled coordinates
    int32_t v2_half = s0 >> 1;
    int32_t v3_half = s1 >> 1;
    v2_half <<= 4;
    v3_half <<= 4;
    int32_t widthFix = s0 << 4;
    int32_t heightFix = s1 << 4;
    v3_half = -v3_half;
    v2_half = -v2_half;

    sp[1] = v3_half;
    sp[2] = widthFix;
    sp[3] = heightFix;
    sp[0] = v2_half;

    // 4007dc18: memset(sp+16, 0, 16)
    std::memset(&sp[4], 0, 16);  // jal 0x401283d0

    // 4007dc20: iosDlPushLayer(4)
    iosDlPushLayer(4);  // 4007dc20 jal 0x40013220, a4=4

    // 4007dc28-4007dc98: gsRegBegin + multiple gsReg calls
    gsRegBegin();  // 4007dc28 jal 0x40015fc8

    int32_t a5_calc = s0 >> 6;                             // 4007dc30 sra a5,s0,6
    a5_calc &= 0x3F;                                       // 4007dc38 andi a5,a5,0x003f
    int64_t a5_reg = static_cast<int64_t>(a5_calc) << 16;  // dsll a5,a5,16
    gsReg(::kernel::gsp1::R_FRAME_1, static_cast<int64_t>(::kernel::getDrawBufferAddressFBP()) | a5_reg);

    // 4007dc44-4007dc8c: Centered coordinate calculations
    int32_t v3 = static_cast<uint32_t>(s0) >> 31;                                 // 4007dc44 srl v1,s0,31
    int32_t a5 = static_cast<uint32_t>(s1) >> 31;                                 // 4007dc48 srl a5,s1,31
    v3 = (s0 + v3) >> 1;                                                          // 4007dc4c/60: addu + sra
    a5 = (s1 + a5) >> 1;                                                          // 4007dc50/5c
    s1 -= 1;                                                                      // 4007dc54 addiu s1,s1,-1
    a5 = 2048 - a5;                                                               // 4007dc64 subu a1,v0,a1
    a5 <<= 4;                                                                     // 4007dc68 sll a5,a5,4
    int32_t v2 = 2048 - v3;                                                       // 4007dc6c subu v0,v0,v1
    v2 <<= 4;                                                                     // 4007dc70 sll v0,v0,4
    s0 -= 1;                                                                      // 4007dc78 addiu s0,s0,-1
    int64_t a5_centered = (static_cast<int64_t>(a5) << 32) | (v2 & 0xFFFFFFFFu);  // 4007dc74/7c
    gsReg(::kernel::gsp1::R_XYOFFSET_1, a5_centered);                             // 4007dc80 jal, a4=0x18

    int64_t bounds = (static_cast<int64_t>(s0) << 16) | (static_cast<int64_t>(s1) << 48);  // 4007dc84/8c
    gsReg(::kernel::gsp1::R_SCISSOR_1, bounds);                                            // 4007dc88 jal, a4=0x40

    // 4007dc9c-4007dcb0: Camera context + matrix copy
    ::manager::CameraContext* camCtxObj = iosgluGetCameraContext();  // 4007dc9c jal 0x40213570
    iosCopyMatrix(*reinterpret_cast<::kernel::Mat4*>(&sp[8]),        // 4007dcac jal 0x4000c918
                  *reinterpret_cast<const ::kernel::Mat4*>(camCtxObj->matrix4A0));

    // 4007dcb4-4007dd1c: Multiple gsReg calls + sprite draw setup
    gsReg(::kernel::gsp1::R_TEST_1, 0x00051001);  // 4007dcbc jal
    gsReg(::kernel::gsp1::R_TEST_2, 0x00051001);  // 4007dccc jal
    gsReg(::kernel::gsp1::R_ALPHA_1, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                         (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                         (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // 4007dce0 jal
    gsReg(::kernel::gsp1::R_ALPHA_2, (static_cast<int64_t>(128) << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                         (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                         (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                         (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));  // 4007dcf4 jal

    // 4007dcfc-4007dd1c: spriteNoTexFast call
    const int32_t a4_sp = sp[0];
    const int32_t a5_sp = sp[1];
    const int32_t a6_sp = sp[2];
    const int32_t a7_sp = sp[3];
    const int32_t color_z = 0x00FFFFFF;  // 4007dcfc lui + 4007dd0c ori
    spriteNoTexFast(a4_sp, a5_sp, a6_sp, a7_sp, color_z, reinterpret_cast<const int32_t*>(&sp[4]), 1);  // 4007dd18 jal

    // 4007dd20-4007de78: Fog calculation loop with VU0 matrix multiply
    int32_t* fogCountPtr = &zFogDivide();  // lui s4,0x4031 + offset 0x24
    int32_t fogCount = *fogCountPtr;       // 4007dd20 lw v0,36(s4)

    if (fogCount >= 0) {                  // 4007dd24 bltz v0 -> skip loop if negative
        constexpr float f20 = 0x1.0p31f;  // 0x4F000000 = 2^31
        constexpr float f21 = 1.0f;       // 4007dd38 lui at,0x3f80 / mtc1 -> 1.0

        fpRegs[0] = f20;
        fpRegs[1] = f21;

        const float* f3_ptr = &::zFogWidth();      // 4007dd80 lwc1 f3,40(s6)
        const float* f1_ptr = &::zFogFarMargin();  // 4007dd94 lwc1 f1,44(s7)
        const float* f0_ptr = &::zFogFar();        // 4007dd8c lwc1 f0,56(s8)

        const float f3_val = *f3_ptr;
        const float f1_val = *f1_ptr;
        const float f0_val = *f0_ptr;

        int32_t* s0_buf = &sp[28];  // sp+112, used for VU0 operations
        int32_t* s1_mat = &sp[8];   // sp+32, matrix from iosCopyMatrix

        int32_t i = 0;  // s3
        do {
            // 4007dd5c: memset(sp+112, 0, 16)
            std::memset(s0_buf, 0, 16);

            // 4007dd64-4007dd74: Fog depth calculation
            int32_t v3_scaled = i << 7;  // 4007dd64 sll v1,s3,7
            const int32_t n = *fogCountPtr;
            int32_t quotient = v3_scaled / n;

            float f2 = static_cast<float>(i);         // 4007dd6c mtc1 s3,f2 / cvt.s.w
            float fogCountF = static_cast<float>(n);  // 4007dd84 mtc1 v0,f4 / cvt.s.w

            f2 = f3_val * f2;
            float f0_calc = f0_val - f1_val;
            f2 = ::vu0::ps2_div(f2, fogCountF);
            f0_calc = f0_calc - f3_val;
            f0_calc = f0_calc + f2;

            // 4007dd98 ld v0,112(sp) / 4007dda4 sd v0,96(sp): the low 8 bytes of the quad the
            // memset above just zeroed are copied down to sp+96, the first half of the t1 quad
            // handed to the second spriteNoTexFast below.
            uint64_t tmp0;
            std::memcpy(&tmp0, &sp[28], 8);
            std::memcpy(&sp[24], &tmp0, 8);

            sp[32] = 0;                                            // 4007dda0 sw zero,128(sp)
            sp[33] = 0;                                            // 4007ddb4 sw zero,132(sp)
            sp[34] = *reinterpret_cast<const int32_t*>(&f0_calc);  // stored as bits
            sp[35] = *reinterpret_cast<const int32_t*>(&f21);      // 4007ddb8 swc1 f21,140(sp)
            sp[31] = quotient;                                     // 4007ddcc sw v1,124(sp)

            // Swap data between stack locations (4007ddd0-4007dde4)
            uint64_t tmp1, tmp2, tmp3;
            std::memcpy(&tmp1, &sp[34], 8);
            std::memcpy(&tmp2, &sp[30], 8);
            std::memcpy(&sp[30], &tmp1, 8);
            std::memcpy(&sp[26], &tmp2, 8);
            std::memcpy(&tmp3, &sp[32], 8);
            std::memcpy(&sp[28], &tmp3, 8);

            const vu0::vec4f vf8 = vu0::load(s0_buf);
            const vu0::vec4f vf14 = vu0::load(s1_mat);
            const vu0::vec4f vf15 = vu0::load(s1_mat + 4);
            const vu0::vec4f vf16 = vu0::load(s1_mat + 8);
            const vu0::vec4f vf17 = vu0::load(s1_mat + 12);
            vu0::vec4f acc = vu0::vmulabc_x(vf14, vf8);              // ACC  = vf14 * vf8.x
            acc = vu0::vmaddabc_y(acc, vf15, vf8);                   // ACC += vf15 * vf8.y
            acc = vu0::vmaddabc_z(acc, vf16, vf8);                   // ACC += vf16 * vf8.z
            const vu0::vec4f vf10 = vu0::vmaddbc_w(acc, vf17, vf8);  // vf10 = ACC + vf17 * vf8.w
            vu0::store(s0_buf, vf10);

            // 4007de10-4007de64: Convert and clamp result
            float f1_res = *reinterpret_cast<const float*>(&sp[30]);  // lwc1 f1,120(sp)
            float f0_div = *reinterpret_cast<const float*>(&sp[31]);  // lwc1 f0,124(sp)
            f0_div = ::vu0::ps2_div(f1_res, f0_div);                  // 4007de2c div.s f0,f1,f0

            // 4007de40 c.ole.s f20,f0 sets cc = (f20 <= f0), and 4007de4c bc1f jumps past the
            // fixup when cc is CLEAR, i.e. when f20 > f0.  So the plain conversion is the
            // f0 < f20 case, and equality takes the subtract-and-set-sign-bit path.
            int32_t t8_int;
            if (!(f20 <= f0_div)) {
                t8_int = static_cast<int32_t>(f0_div);  // 4007de44 cvt.w.s / mfc1
            } else {
                float f0_clamped = f0_div - f20;  // 4007de54 sub.s f0,f0,f20
                t8_int = static_cast<int32_t>(f0_clamped);
                t8_int |= 0x80000000;  // 4007de60 or t0,t0,s2
            }
            sp[30] = *reinterpret_cast<const int32_t*>(&f0_div);  // 4007de50 swc1

            // 4007de64: Another spriteNoTexFast call with calculated coordinates
            const int32_t prim_loop = 1;  // 4007de1c addiu t2,zero,1
            spriteNoTexFast(sp[0], sp[1], sp[2], sp[3], t8_int, reinterpret_cast<const int32_t*>(&sp[24]),
                            prim_loop);  // 4007de64 jal

            ++i;  // 4007de20 addiu s3,s3,1
        } while (!(*fogCountPtr < i));  // 4007de6c-4007de74
    }

    // 4007de7c-4007de98: Cleanup calls
    gsRegEnd();
    bgDraw();
    iosSetRootDC();
    iosDlPopLayer();
}

// Exact port of vramFree (PREVIEW MANAGER 0x4022d980):
// UPGRADED: mods -- vramFree is hookable
inline void vramFree(uint8_t* block) {
    AOM_MOD_HOOK(vramFree, block);
    VramNode* const blockObj = reinterpret_cast<VramNode*>(block);
    int32_t type = blockObj->area.state;
    if (type != ::manager::kVramAreaAllocated) {
        return;  // Not an allocated block
    }

    int32_t flags = static_cast<int32_t>(blockObj->area.pageSpan);
    if ((flags & ::manager::kVramSpanNeverFreed) != 0) {
        return;  // Marked no-free
    }

    removeNodeFromActiveList(reinterpret_cast<int32_t*>(block));
}

// Exact port of getZFogDivide (PREVIEW MANAGER 0x4022DED8)
// UPGRADED: mods -- getZFogDivide is hookable
inline int* getZFogDivide() {
    AOM_MOD_HOOK(getZFogDivide);
    return &zFogDivide();
}

// Exact port of getZFogWidth (PREVIEW MANAGER 0x4022DEE8)
// UPGRADED: mods -- getZFogWidth is hookable
inline int* getZFogWidth() {
    AOM_MOD_HOOK(getZFogWidth);
    return reinterpret_cast<int*>(&::zFogWidth());
}

// Exact port of getZFogFarMargin (PREVIEW MANAGER 0x4022DEF8)
// UPGRADED: mods -- getZFogFarMargin is hookable
inline int* getZFogFarMargin() {
    AOM_MOD_HOOK(getZFogFarMargin);
    return reinterpret_cast<int*>(&::zFogFarMargin());
}

// Exact port of getZFogFar (PREVIEW MANAGER 0x4022DF08)
// UPGRADED: mods -- getZFogFar is hookable
inline int* getZFogFar() {
    AOM_MOD_HOOK(getZFogFar);
    return reinterpret_cast<int*>(&::zFogFar());
}

// Exact port of getZFogScissorMargin (PREVIEW MANAGER 0x4022DF18)
// UPGRADED: mods -- getZFogScissorMargin is hookable
inline int* getZFogScissorMargin() {
    AOM_MOD_HOOK(getZFogScissorMargin);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::zFogScissorMargin));
}

// Exact port of getBgFogOffset (PREVIEW MANAGER 0x4022DF28)
// UPGRADED: mods -- getBgFogOffset is hookable
inline int* getBgFogOffset() {
    AOM_MOD_HOOK(getBgFogOffset);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::bgFogOffset));
}

// Exact port of setZFogFar (PREVIEW MANAGER 0x4022DF38): the cell zFog reads at 0x4007DD8C.
// UPGRADED: mods -- setZFogFar is hookable
inline void setZFogFar(float value) {
    AOM_MOD_HOOK(setZFogFar, value);
    ::zFogFar() = value;
}

// Exact port of getZFogNear (PREVIEW MANAGER 0x4022DF50)
// UPGRADED: mods -- getZFogNear is hookable
inline float getZFogNear() {
    AOM_MOD_HOOK(getZFogNear);
    float zFogFar = ::zFogFar();
    float zFogFarMargin = ::zFogFarMargin();
    float zFogWidth = ::zFogWidth();
    return (zFogFar - zFogFarMargin) - zFogWidth;
}

inline int32_t vramPoolNodeToBlockList(int32_t block, int32_t listSel);
inline void vramNodeSplitOrMerge(int32_t newNode, int32_t freeNode);
inline int32_t vramAllocPages(int32_t block, int32_t pages);
// Exact port of vramReset (RETAIL MANAGER 0x402311F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022D548 -- the block list is the retail cell 0x4031F9F8 and the re-reservation is vramAllocPages
// UPGRADED: mods -- vramReset is hookable
inline void vramReset() {
    AOM_MOD_HOOK(vramReset);
    using ::kernel::ps2mem::ps2ptr;
    int32_t block = reinterpret_cast<int32_t&>(vramBlockListHead());
    while (block != 0) {
        VramBlock* const blockObj = ps2ptr<VramBlock>(static_cast<uint32_t>(block));
        int32_t node = static_cast<int32_t>(blockObj->usedList.head.addr);
        while (node != 0) {
            VramNode* const nodeObj = ps2ptr<VramNode>(static_cast<uint32_t>(node));
            const int32_t next = static_cast<int32_t>(nodeObj->next.addr);
            if ((static_cast<int32_t>(nodeObj->area.pageSpan) & ::manager::kVramSpanNeverFreed) == 0 &&
                nodeObj->area.state == ::manager::kVramAreaAllocated)
                removeNodeFromActiveList(
                    reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(node))));
            node = next;
        }
        vramAllocPages(block, blockObj->reservedPages);
        block = static_cast<int32_t>(blockObj->nextBlock.addr);
    }
}

// Forward declaration: texGetTexTBPSize is defined in manager/tex/tex_object.h,
// which graph_frame.h includes AFTER this file, so the definition is not yet visible here.
int texGetTexTBPSize(int width, int height, int format);

// Exact port of vramPoolNodeToBlockList (PREVIEW MANAGER 0x4022D060)
// Name invented: not in the binary
// UPGRADED: mods -- vramPoolNodeToBlockList is hookable
// the file-local static at 0x4022D060 (relocated2 0x4007D060, 45 insns).
inline int32_t vramPoolNodeToBlockList(int32_t block, int32_t listSel) {
    AOM_MOD_HOOK(vramPoolNodeToBlockList, block, listSel);
    int32_t* const pool =
        ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(cell::manager::vramPoolNodeCell));
    const int32_t node = pool[0];  // 4007d070 lw a2,12(a3)
    if (listSel != 1 && listSel != 2)
        return node;  // 4007d074/80/88

    VramBlock* const blockObj = ::kernel::ps2mem::ps2ptr<VramBlock>(static_cast<uint32_t>(block));
    VramNodeList* const dest = listSel == 1 ? &blockObj->freeList : &blockObj->usedList;  // 4007d098 / 4007d0a4
    VramNode* const nodeObj = ::kernel::ps2mem::ps2ptr<VramNode>(static_cast<uint32_t>(node));

    if (pool[0] == node)
        pool[0] = static_cast<int32_t>(nodeObj->next.addr);  // 4007d0ac..b8 pop the head
    if (nodeObj->prev.addr != 0)
        nodeObj->prev->next.addr = nodeObj->next.addr;  // 4007d0c0..cc prev->next
    if (nodeObj->next.addr != 0)
        nodeObj->next->prev.addr = nodeObj->prev.addr;  // 4007d0d4..e0 next->prev
    pool[1] -= 1;                                       // 4007d0e8/ec

    if (dest->head.addr != 0)
        dest->head->prev.addr = static_cast<uint32_t>(node);  // 4007d0f0..f8
    nodeObj->prev.addr = 0;                                   // 4007d0fc
    nodeObj->next.addr = dest->head.addr;                     // 4007d100/04
    dest->head.addr = static_cast<uint32_t>(node);            // 4007d108
    dest->count += 1;                                         // 4007d10c..14
    return node;                                              // 4007d118
}

// Exact port of vramNodeSplitOrMerge (RETAIL MANAGER 0x402309A0), unnamed FUN_402309a0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022D128 -- the node pool is the retail cell 0x4031FA04
// UPGRADED: mods -- vramNodeSplitOrMerge is hookable
inline void vramNodeSplitOrMerge(int32_t newNode, int32_t freeNode) {
    AOM_MOD_HOOK(vramNodeSplitOrMerge, newNode, freeNode);
    const uint32_t nn = static_cast<uint32_t>(newNode), fn = static_cast<uint32_t>(freeNode);
    VramNode* const nnObj = ::kernel::ps2mem::ps2ptr<VramNode>(nn);
    VramNode* const fnObj = ::kernel::ps2mem::ps2ptr<VramNode>(fn);
    VramArea* const nwObj = &nnObj->area;  // a3
    VramArea* const frObj = &fnObj->area;  // t0
    const uint32_t nw = nn + 8, fr = fn + 8;
    VramBlock* const blockObj = nwObj->block.get();  // 4007d154 (delay slot)
    if (((nwObj->pageSpan >> ::manager::kVramSpanCountShift) & ::manager::kVramSpanFieldMask) ==
        ((frObj->pageSpan >> ::manager::kVramSpanCountShift) & ::manager::kVramSpanFieldMask)) {  // 4007d150
        if (frObj->prev.addr != 0)
            frObj->prev->next.addr = nw;  // 4007d15c bnel
        if (frObj->next.addr != 0)
            frObj->next->prev.addr = nw;  // 4007d168 bnel
        nwObj->prev.addr = frObj->prev.addr;
        nwObj->next.addr = frObj->next.addr;
        frObj->state = ::manager::kVramAreaUnused;  // 4007d188
        VramNodeList* const list = &blockObj->freeList;
        if (list->head.addr == fn)
            list->head.addr = fnObj->next.addr;
        if (fnObj->prev.addr != 0)
            fnObj->prev->next.addr = fnObj->next.addr;
        if (fnObj->next.addr != 0)
            fnObj->next->prev.addr = fnObj->prev.addr;
        list->count -= 1;
        if (vramFreeNodeHead() != 0)
            ::kernel::ps2mem::ps2ptr<VramNode>(vramFreeNodeHead())->prev.addr = fn;  // 4007d1d8 bnel
        fnObj->prev.addr = 0;
        fnObj->next.addr = vramFreeNodeHead();
        vramFreeNodeHead() = fn;
        vramFreeNodeCount() += 1;
    } else {
        if (frObj->prev.addr != 0)
            frObj->prev->next.addr = nw;  // 4007d204 beql
        nwObj->prev.addr = frObj->prev.addr;
        nwObj->next.addr = fr;  // 4007d21c
        frObj->prev.addr = nw;  // 4007d224
        uint32_t w = frObj->pageSpan;
        w = (w & ~(::manager::kVramSpanFieldMask << ::manager::kVramSpanCountShift)) |
            (((((w >> ::manager::kVramSpanCountShift) & ::manager::kVramSpanFieldMask) -
               ((nwObj->pageSpan >> ::manager::kVramSpanCountShift) & ::manager::kVramSpanFieldMask)) &
              ::manager::kVramSpanFieldMask)
             << ::manager::kVramSpanCountShift);
        frObj->pageSpan = w;  // 4007d25c
        w = (w & ~(::manager::kVramSpanFieldMask << ::manager::kVramSpanFirstShift)) |
            (((((w >> ::manager::kVramSpanFirstShift) & ::manager::kVramSpanFieldMask) +
               ((nwObj->pageSpan >> ::manager::kVramSpanCountShift) & ::manager::kVramSpanFieldMask)) &
              ::manager::kVramSpanFieldMask)
             << ::manager::kVramSpanFirstShift);
        frObj->pageSpan = w;  // 4007d288
    }
    if (blockObj->freeCursor.addr == fn)
        blockObj->freeCursor.addr = nn;  // 4007d28c beql
}

// Exact port of vramBlockFirstFreeNode (RETAIL MANAGER 0x40230F18), unnamed FUN_40230f18
// Name invented: not in the binary
// UPGRADED: mods -- vramBlockFirstFreeNode is hookable
// THERE IS NO PREVIEW COPY: preview vramCreateBlock inlined it
inline void vramBlockFirstFreeNode(int32_t block) {
    AOM_MOD_HOOK(vramBlockFirstFreeNode, block);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t b = static_cast<uint32_t>(block);
    VramBlock* const blockObj = ps2ptr<VramBlock>(b);
    const uint32_t node = vramFreeNodeHead();
    const uint32_t base = static_cast<uint32_t>(blockObj->basePage) & ::manager::kVramSpanFieldMask;
    const uint32_t size = static_cast<uint32_t>(blockObj->pageCount);
    VramNode* const n = ps2ptr<VramNode>(node);
    VramNodeList* const list = &blockObj->freeList;
    vramFreeNodeHead() = n->next.addr;
    if (n->prev.addr != 0)
        n->prev->next.addr = n->next.addr;
    if (n->next.addr != 0)
        n->next->prev.addr = n->prev.addr;
    vramFreeNodeCount() -= 1;
    if (list->head.addr != 0)
        list->head->prev.addr = node;
    n->prev.addr = 0;
    n->next.addr = list->head.addr;
    list->head.addr = node;
    list->count += 1;
    VramArea* const p = &n->area;
    p->state = ::manager::kVramAreaFree;
    uint32_t w = p->pageSpan;
    p->next.addr = 0;
    w &= ~::manager::kVramSpanNeverFreed;
    p->node.addr = node;
    w &= ~(::manager::kVramSpanFieldMask << ::manager::kVramSpanFirstShift);
    p->block.addr = b;
    w |= base << ::manager::kVramSpanFirstShift;
    p->prev.addr = 0;
    w &= ~(::manager::kVramSpanFieldMask << ::manager::kVramSpanCountShift);
    w |= (size & ::manager::kVramSpanFieldMask) << ::manager::kVramSpanCountShift;
    p->pageSpan = w;
    blockObj->freeCursor.addr = node;
}

// Exact port of vramCreateBlock (RETAIL MANAGER 0x402310A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022D6B8 -- the block list is the retail cell 0x4031F9F8 and the first free node comes from vramBlockFirstFreeNode
// UPGRADED: mods -- vramCreateBlock is hookable
inline int32_t vramCreateBlock(int32_t idArg, int32_t type, int32_t base, int32_t size) {
    AOM_MOD_HOOK(vramCreateBlock, idArg, type, base, size);
    const int32_t block =
        static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(::kernel::iosMallocAlign(::kernel::rootPtn, 104, 4)));
    VramBlock* const B = ::kernel::ps2mem::ps2ptr<VramBlock>(static_cast<uint32_t>(block));

    int32_t* const blockListHead = reinterpret_cast<int32_t*>(&vramBlockListHead());
    B->nextBlock.addr = static_cast<uint32_t>(blockListHead[0]);
    blockListHead[0] = block;

    if (static_cast<uint32_t>(type) < 5u) {
        int32_t mode;
        switch (type) {
        case ::manager::kVramBlockImage:
        case ::manager::kVramBlockClut:
            mode = 0;
            break;
        case 2:
            mode = 1;
            break;
        case 3:
            mode = 2;
            break;
        default:
            mode = 3;
            break;
        }
        B->basePage = base;
        B->unused_typeClass = mode;
        B->pageCount = size;
        B->reservedPages = 0;
    }
    B->freeList.count = 0;
    B->freeList.head.addr = 0;
    B->usedList.count = 0;
    B->usedList.head.addr = 0;
    vramBlockFirstFreeNode(block);
    return block;
}

// Exact port of vramAllocPages (RETAIL MANAGER 0x40230B18), unnamed FUN_40230b18
// Name invented: not in the binary
// UPGRADED: mods -- vramAllocPages is hookable
// THERE IS NO PREVIEW COPY: preview vramAlloc and vramAllocByTBPSize each inlined it
inline int32_t vramAllocPages(int32_t block, int32_t pages) {
    AOM_MOD_HOOK(vramAllocPages, block, pages);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t b = static_cast<uint32_t>(block);
    VramBlock* const blockObj = ps2ptr<VramBlock>(b);
    const uint32_t sizeField = (static_cast<uint32_t>(pages) & ::manager::kVramSpanFieldMask)
                               << ::manager::kVramSpanCountShift;
    for (uint32_t freeNode = blockObj->freeList.head.addr; freeNode != 0;
         freeNode = ps2ptr<VramNode>(freeNode)->next.addr) {
        const uint32_t w = ps2ptr<VramNode>(freeNode)->area.pageSpan;
        if (static_cast<int32_t>((w >> ::manager::kVramSpanCountShift) & ::manager::kVramSpanFieldMask) < pages)
            continue;

        const uint32_t node = vramFreeNodeHead();
        const uint32_t start = (w >> ::manager::kVramSpanFirstShift) & ::manager::kVramSpanFieldMask;
        VramNode* const n = ps2ptr<VramNode>(node);
        VramNodeList* const list = &blockObj->usedList;
        vramFreeNodeHead() = n->next.addr;
        if (n->prev.addr != 0)
            n->prev->next.addr = n->next.addr;
        if (n->next.addr != 0)
            n->next->prev.addr = n->prev.addr;
        vramFreeNodeCount() -= 1;
        if (list->head.addr != 0)
            list->head->prev.addr = node;
        n->prev.addr = 0;
        n->next.addr = list->head.addr;
        list->head.addr = node;
        list->count += 1;
        VramArea* const p = &n->area;
        p->state = ::manager::kVramAreaAllocated;
        uint32_t nw = p->pageSpan;
        p->block.addr = b;
        nw &= ~::manager::kVramSpanNeverFreed;
        p->next.addr = 0;
        nw &= ~(::manager::kVramSpanFieldMask << ::manager::kVramSpanFirstShift);
        p->node.addr = node;
        nw |= start << ::manager::kVramSpanFirstShift;
        p->prev.addr = 0;
        nw &= ~(::manager::kVramSpanFieldMask << ::manager::kVramSpanCountShift);
        nw |= sizeField;
        p->pageSpan = nw;
        vramNodeSplitOrMerge(static_cast<int32_t>(node), static_cast<int32_t>(freeNode));
        return static_cast<int32_t>(node);
    }
    return 0;
}

// Exact port of vramAlloc (RETAIL MANAGER 0x40231008)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022D820 -- the reservation is a tail call to vramAllocPages
// UPGRADED: mods -- vramAlloc is hookable
inline int32_t vramAlloc(int32_t block, int32_t format, int32_t width, int32_t height, int32_t mipLevels) {
    AOM_MOD_HOOK(vramAlloc, block, format, width, height, mipLevels);
    int32_t pages = 0;
    for (int32_t i = 0; i < mipLevels; ++i)
        pages += texGetTexTBPSize(width >> i, height >> i, format);
    return vramAllocPages(block, pages);
}

// Exact port of vramAllocByTBPSize (RETAIL MANAGER 0x40231360)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022DA70 -- a tail call to vramAllocPages
// UPGRADED: mods -- vramAllocByTBPSize is hookable
inline int32_t vramAllocByTBPSize(int32_t block, int32_t pages) {
    AOM_MOD_HOOK(vramAllocByTBPSize, block, pages);
    return vramAllocPages(block, pages);
}

// Exact port of getTexTransEnableFlag (PREVIEW MANAGER 0x4022D040)
// UPGRADED: mods -- getTexTransEnableFlag is hookable
inline uint8_t* getTexTransEnableFlag() {
    AOM_MOD_HOOK(getTexTransEnableFlag);
    return ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::manager::texTransEnableFlag));
}

}  // namespace manager

#include "../model/shadow_model_init.h"
#include "../tex/tex_set_model_name.h"
#include "../model/layout_obj_model.h"
#include "../model/set_display_model_near_clipping_switch.h"
#include "../model/model_clip_project_and_distance.h"
#include "../model/reflection_gs_blit_setup.h"
#include "../motion/motion_includes.h"
// === end transitional wrapper ===
