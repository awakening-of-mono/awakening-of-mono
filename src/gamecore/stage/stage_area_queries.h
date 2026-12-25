#pragma once
#include "../../manager/lighting/world_layout_struct.h"
#include "stage_camera_decls.h"
#include "stage_context_struct.h"
#include <cstring>
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroPoint {0,0,0,1} — the reloc-NAMED KERNEL
                                                   // constant GetStageContext's `lq` reads (0x40033070)

inline void activateGridTileIfState3or6(int layer, int chipX, int chipZ);  // stage/grid_object_spawn.h

namespace gamecore {
inline uint32_t GetStageContext(StageContext* outContext);  // 0x40127C40, defined below

// Exact port of GetStageAreaNumber (PREVIEW GAMECORE 0x40128B30)
// UPGRADED: mods -- GetStageAreaNumber is hookable

inline int32_t GetStageAreaNumber() {
    AOM_MOD_HOOK(GetStageAreaNumber);
    // 80-byte frame with ra at +64, so the context the callee fills is +0x00..+0x3F.
    // Zero-initialised for the same reason as the sibling: GetStageContext leaves +0x20
    // unwritten on both early-out paths, so an uninitialised buffer reads indeterminate.
    StageContext context = {};

    // 40128b48 `sw v0,4(sp)` -- the literal gcGlobalVar+0x340, where the sibling puts its
    // position pointer.
    context.pos.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraPos[0]));
    GetStageContext(&context);  // 40128b44, a0 = sp

    int32_t result = -1;                                         // 40128b58 addiu a0,zero,-1
    if (reinterpret_cast<int32_t&>(stageManagerState()) != 0 &&  // 40128b50
        reinterpret_cast<int32_t&>(stageLayoutData()) != 0) {    // 40128b60
        result = context.chipIndex;                              // 40128b68 lw a0,32(sp)
    }
    return result;  // 40128b70 daddu v0,a0,zero
}

// Exact port of GetStageAreaNumberByPos (PREVIEW GAMECORE 0x40128B80)
inline uint32_t GetStageContext(StageContext* outContext);  // 0x40127C40, defined below

// Exact port of GetStageAreaNumberByPos (PREVIEW GAMECORE 0x40128B80)
// derivation in the block above.
// UPGRADED: mods -- GetStageAreaNumberByPos is hookable
// Repeated adjacent to the body because the GetStageContext declaration between the two severs
// the comment walk, which left this address uncredited by every address census.
inline int32_t GetStageAreaNumberByPos(void* pos) {
    AOM_MOD_HOOK(GetStageAreaNumberByPos, pos);
    StageContext context = {};

    context.pos.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pos));  // 0x40128B84 sw a0,4(sp)
    GetStageContext(&context);                                                   // 0x40128B8C, a0 = sp

    int32_t result = -1;                                         // 0x40128BA0
    if (reinterpret_cast<int32_t&>(stageManagerState()) != 0 &&  // 0x40128B98
        reinterpret_cast<int32_t&>(stageLayoutData()) != 0) {    // 0x40128BA8
        result = context.chipIndex;                              // 0x40128BB0 lw v0,32(sp)
    }
    return result;
}

// Exact port of GetStageCenter (PREVIEW GAMECORE 0x40128AB8).
// UPGRADED: mods -- GetStageCenter is hookable
inline void GetStageCenter(uint32_t* out, uint32_t pos) {
    AOM_MOD_HOOK(GetStageCenter, out, pos);
    StageContext context;
    context.pos.addr = pos;     // 40128ad0 sw a1,4(sp)
    GetStageContext(&context);  // 40128acc jal 0x40127c40
    std::memcpy(out, context.chipCenter, 16);
}

// Exact port of GetStageContext (PREVIEW GAMECORE 0x40127C40)
// UPGRADED: mods -- GetStageContext is hookable
inline uint32_t GetStageContext(StageContext* outContext) {
    AOM_MOD_HOOK(GetStageContext, outContext);
    StageContext* const ctx = outContext;  // 40127c50 daddu t0,a0,zero

    ctx->name[2] = 0x00;
    ctx->name[0] = 0x2D;  // '-'
    ctx->name[1] = 0x2D;  // '-'

    std::memcpy(ctx->chipCenter, ::ZeroPoint, 16);

    int32_t* const infoCell = reinterpret_cast<int32_t*>(&stageManagerState());
    if (*infoCell == 0) {  // 40127c7c/80 lw a0 / beq
        return 0;          // 40127e50 daddu v0,zero,zero
    }
    if (reinterpret_cast<int32_t&>(stageLayoutData()) == 0) {  // 40127c88/8c
        return 0;
    }
    int32_t quadZ = 2;  // 40127c90 addiu t3,zero,2

    const StageManagerStateRec* info =
        ::kernel::ps2mem::ps2ptr<const StageManagerStateRec>(static_cast<uint32_t>(*infoCell));

    const float* const pos = ctx->pos.get();

    // 40127c94/98 f2 = (float)chipsX ; 40127c9c f0 = chipW ; 40127ca0/a4 f5 = 0.5f
    // 40127cac mul / 40127cb4 mul / 40127cb8 sub / 40127cbc cvt.w.s (R5900 chops)
    float chipW = info->chipWidth;
    float chipsXf = static_cast<float>(info->chipsX);
    const int32_t dx = static_cast<int32_t>((chipW * chipsXf) * 0.5f - pos[0]);
    ctx->gridX = dx;  // 40127cc4 sw a1,8(t0)

    info = ::kernel::ps2mem::ps2ptr<const StageManagerStateRec>(static_cast<uint32_t>(*infoCell));
    float chipH = info->chipHeight;
    float chipsYf = static_cast<float>(info->chipsY);
    const int32_t dz = static_cast<int32_t>(pos[2] + (chipH * chipsYf) * 0.5f);  // 40127ce4 add.s
    ctx->gridZ = dz;                                                             // 40127cf0 sw a2,12(t0)

    // 40127cf4/f8/fc/d00: a0 = (int)chipW  (lwc1 +0x14, cvt.w.s, mfc1)
    info = ::kernel::ps2mem::ps2ptr<const StageManagerStateRec>(static_cast<uint32_t>(*infoCell));
    const int32_t chipWi = static_cast<int32_t>(info->chipWidth);
    ctx->chipWidth = chipWi;  // 40127d08 sw a0,16(t0)

    // 40127d0c/10/14/18: v1 = (int)chipH
    info = ::kernel::ps2mem::ps2ptr<const StageManagerStateRec>(static_cast<uint32_t>(*infoCell));
    const int32_t chipHi = static_cast<int32_t>(info->chipHeight);
    ctx->chipHeight = chipHi;  // 40127d1c sw v1,20(t0)

    if (chipWi == 0 || chipHi == 0) {
        return 0;
    }

    int32_t chipX = dx / chipWi;
    ctx->chipX = chipX;  // 40127d34 sw a1,24(t0)
    if (chipX < 0) {     // 40127d30 slti / d38 movn
        chipX = 0;
    }
    ctx->chipX = chipX;  // 40127d3c sw a1,24(t0)

    int32_t chipY = dz / chipHi;
    if (chipY < 0) {  // 40127d44 slti / d48 movn
        chipY = 0;
    }
    ctx->chipY = chipY;  // 40127d4c sw a2,28(t0)

    // 40127d50..64: chipX = min(chipX, chipsX - 1)   (slt + movn)
    info = ::kernel::ps2mem::ps2ptr<const StageManagerStateRec>(static_cast<uint32_t>(*infoCell));
    int32_t limX = info->chipsX - 1;  // 40127d54/58
    if (chipX < limX) {               // 40127d5c/60
        limX = chipX;
    }
    chipX = limX;
    ctx->chipX = chipX;                              // 40127d64 sw a3,24(t0)
    const float chipXf = static_cast<float>(chipX);  // 40127d68/6c mtc1 + cvt.s.w

    // 40127d70..84: chipY = min(chipY, chipsY - 1)
    info = ::kernel::ps2mem::ps2ptr<const StageManagerStateRec>(static_cast<uint32_t>(*infoCell));
    int32_t limY = info->chipsY - 1;  // 40127d74/78
    if (chipY < limY) {               // 40127d7c/80
        limY = chipY;
    }
    chipY = limY;
    ctx->chipY = chipY;                              // 40127d84 sw a0,28(t0)
    const float chipYf = static_cast<float>(chipY);  // 40127d88/8c mtc1 + cvt.s.w

    // 40127d90..b8: centerX = chipW*chipsX*0.5 - (chipX*chipW + chipW*0.5)
    info = ::kernel::ps2mem::ps2ptr<const StageManagerStateRec>(static_cast<uint32_t>(*infoCell));
    chipW = info->chipWidth;                     // 40127d9c
    chipsXf = static_cast<float>(info->chipsX);  // 40127d94/98
    const float centerX = (chipW * chipsXf) * 0.5f - (chipXf * chipW + chipW * 0.5f);
    ctx->chipCenter[0] = centerX;  // 40127db8 swc1 f0,48(t0)

    // 40127dbc..e4: centerZ = (chipY*chipH + chipH*0.5) - chipH*chipsY*0.5
    info = ::kernel::ps2mem::ps2ptr<const StageManagerStateRec>(static_cast<uint32_t>(*infoCell));
    chipH = info->chipHeight;                    // 40127dc8
    chipsYf = static_cast<float>(info->chipsY);  // 40127dc0/c4
    const float centerZ = (chipYf * chipH + chipH * 0.5f) - (chipH * chipsYf) * 0.5f;
    ctx->chipCenter[2] = centerZ;  // 40127de4 swc1 f1,56(t0)

    // 40127de8..f8: linear chip index = chipY * chipsX + chipX.  0x40127df0 is the R5900
    // 3-operand `mult v0,a0,v1` (a0 = final chipY, v1 = chipsX), 40127df4 `addu a0,v0,a3`
    // (a3 = final chipX).  THIS is the +0x20 slot GetStageAreaNumberByPos reads.
    info = ::kernel::ps2mem::ps2ptr<const StageManagerStateRec>(static_cast<uint32_t>(*infoCell));
    const int32_t chipsX = info->chipsX;      // 40127dec
    ctx->chipIndex = chipY * chipsX + chipX;  // 40127df8 sw a0,32(t0)

    if (!(centerZ < pos[2])) {
        quadZ = 0;  // 40127e08 daddu t3,zero,zero
    }
    // 40127e0c/e10/e14 c.olt.s pos.x , *(t0+0x30) ; 40127e18 `bc1t` is a PLAIN branch, so
    // its delay slot 40127e1c `addiu v0,zero,1` runs on both arms and 40127e20 zeroes v0
    // only on the fall-through.
    const int32_t quad = (pos[0] < centerX) ? 1 : 0;
    ctx->quadrant = quad + quadZ;  // 40127e24/e2c sw v0,36(t0)

    // 40127e30..44: iosSPrintf(ctx, "%c%d" @0x4020B740, chipX + 'A', chipY).  Both
    // operands are re-read out of the context (lw a2,24(t0) / lw a3,28(a0)), and the
    // 'A' bias is the `addiu a2,a2,65` in the jal's delay slot.
    ::kernel::iosSPrintf(ctx->name, "%c%d", ctx->chipX + 0x41, ctx->chipY);

    return 1;  // 40127e4c addiu v0,zero,1
}

// Exact port of GetStageContextByPos (PREVIEW GAMECORE 0x401287E0)
// UPGRADED: mods -- GetStageContextByPos is hookable
inline int32_t GetStageContextByPos(StageContext* outContext, uint32_t position) {
    AOM_MOD_HOOK(GetStageContextByPos, outContext, position);
    outContext->pos.addr = position;  // 401287f4
    GetStageContext(outContext);
    int32_t result = -1;  // 40128804
    if (reinterpret_cast<int32_t&>(stageManagerState()) != 0 && reinterpret_cast<int32_t&>(stageLayoutData()) != 0) {
        result = outContext->chipIndex;
    }
    return result;
}

// Exact port of getStageChipID (PREVIEW GAMECORE 0x4011BA68):
// UPGRADED: mods -- getStageChipID is hookable
inline void getStageChipID(float* pos, int* outChipX, int* outChipZ) {
    AOM_MOD_HOOK(getStageChipID, pos, outChipX, outChipZ);
    // Calculate X grid coordinate
    float chipXf = ::vu0::ps2_div((-pos[0] - stageOriginWorldX), stageChipSizeX);
    int truncX = static_cast<int>(chipXf);
    int roundedX = truncX;
    // Custom rounding: if fractional part >= 0.5 and value >= 0.0, round up
    if ((0.5f <= chipXf - static_cast<float>(truncX)) && (roundedX = truncX + -1, 0.0f <= chipXf)) {
        roundedX = truncX + 1;
    }
    *outChipX = roundedX;

    // Calculate Z grid coordinate
    float chipZf = ::vu0::ps2_div((-pos[2] - stageOriginWorldZ), stageChipSizeZ);
    int truncZ = static_cast<int>(chipZf);
    int roundedZ = truncZ;
    // Same custom rounding for Z
    if ((0.5f <= chipZf - static_cast<float>(truncZ)) && (roundedZ = truncZ + -1, 0.0f <= chipZf)) {
        roundedZ = truncZ + 1;
    }
    *outChipZ = roundedZ;
}

inline int32_t unlinkSeamlessStageObject(uint32_t entryAddr);  // stage/seamless_stage_load.h

// Exact port of deleteStageAlignParam (RETAIL GAMECORE 0x40124ED0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40121AD0 -- its own copy of DeleteAllSeamlessStageObject's retail walk, not a jump to it
// UPGRADED: mods -- deleteStageAlignParam is hookable
// Never returns once the entry list is non-empty: `bne s0` (0x40124F18) tests a register loaded once.
// `volatile` keeps the host loop endless: C++ may assume a loop without side effects terminates.
inline void deleteStageAlignParam() {
    AOM_MOD_HOOK(deleteStageAlignParam);
    using ::kernel::ps2mem::ps2ptr;
    if (reinterpret_cast<uint32_t&>(::stageChipTable()) == 0u) {  // seamless env +0x08, the grid
        return;
    }
    const volatile uint32_t node = stageAlignParamListHead();  // seamless env +0x94, the entry list
    if (node == 0u) {
        return;
    }
    do {
        if (unlinkSeamlessStageObject(node) != 0) {
            const int32_t* const e = ps2ptr<int32_t>(node);
            ::activateGridTileIfState3or6(e[2], e[0], e[1]);  // objType, cellX, cellZ
        }
    } while (node != 0u);
}

// Exact port of getstagenumber (RETAIL GAMECORE 0x40126470)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40122978 -- the chip record is 0x9C bytes
// UPGRADED: mods -- getstagenumber is hookable
inline int getstagenumber(int packedStageId) {
    AOM_MOD_HOOK(getstagenumber, packedStageId);
    extern int DldSysUndefSymbol;
    const int32_t cellCE0 = reinterpret_cast<int32_t&>(segmentVariation());
    const int32_t cellCD8 = reinterpret_cast<int32_t&>(stageLayoutData());
    int32_t gridIdx = (packedStageId >> ::gamecore::kStageSegAreaShift) & ::gamecore::kStageSegAreaMask;

    uint32_t* entryPtr = ::kernel::ps2mem::ps2ptr<uint32_t>(
        static_cast<uint32_t>((cellCE0 << 2) + cellCD8 + gridIdx * 156 +
                              static_cast<int32_t>(offsetof(::manager::WorldLayout, seamlessLayoutRefs))));

    uint32_t resolved1U = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(static_cast<std::uintptr_t>(
            static_cast<uint32_t>((cellCE0 << 2) + cellCD8 + gridIdx * 156 +
                                  static_cast<int32_t>(offsetof(::manager::WorldLayout, seamlessLayoutRefs)))));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            resolved1U = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                         tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const int32_t resolved1 = static_cast<int32_t>(resolved1U);
    if (resolved1 == 0)
        return -1;

    // Sub-index: lower 5 bits of packedStageId, times 0x3C (60) for sub-entry stride
    int32_t subIdx = (packedStageId << 27) >> 27;  // = packedStageId & 0x1F
    uint32_t* subEntryPtr = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(resolved1 + subIdx * 0x3C));

    uint32_t resolved2U = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(static_cast<std::uintptr_t>(resolved1 + subIdx * 0x3C));
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            resolved2U = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                         tag.index() * ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    const int32_t resolved2 = static_cast<int32_t>(resolved2U);
    if (resolved2 == 0)
        return -1;

    // 40122A90..40122AC8: v1 = &SH_StageDataDEFAULT, zeroed when it equals the DldSysUndefSymbol
    // word (xor / movz); the record index is (resolved2 - *(v1+0x10)) / 20.
    extern uint32_t* g_stageDataBase;
    const uint32_t shBase = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g_stageDataBase));
    const uint32_t stageTable = (static_cast<uint32_t>(DldSysUndefSymbol) ^ shBase) == 0u ? 0u : shBase;
    const int32_t tableBase =
        stageTable ? static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(stageTable)->dataAdrs) : 0;
    return static_cast<int32_t>(static_cast<uint32_t>((resolved2 - tableBase) >> 2) * 0xCCCCCCCDu);
}

// Exact port of GetStageName (PREVIEW GAMECORE 0x40128AF0)
// UPGRADED: mods -- GetStageName is hookable
inline void GetStageName(void* outName) {
    AOM_MOD_HOOK(GetStageName, outName);
    StageContext context;
    context.pos.addr = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraPos[0]));  // 40128b10 sw v0,4(sp)
    GetStageContext(&context);                                         // 40128b0c jal 0x40127c40
    std::strcpy(static_cast<char*>(outName), context.name);
}

// Exact port of GetStageNumberByPos (PREVIEW GAMECORE 0x40128BC0)
// (retail twin 0x4012C608).
// UPGRADED: mods -- GetStageNumberByPos is hookable
inline uint64_t GetStageNumberByPos() {
    AOM_MOD_HOOK(GetStageNumberByPos);
    StageContext context;  // 40128bc0 addiu sp,sp,-80

    // 40128bd8, the jal's DELAY SLOT -- it executes before the callee runs.
    context.pos.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraPos[0]));
    GetStageContext(&context);  // 40128bd4

    // 40128be4 / 40128bf4 -- v0 was set to -1 in 40128be8's delay slot, so both exits give -1.
    if (reinterpret_cast<int32_t&>(stageManagerState()) == 0 || reinterpret_cast<int32_t&>(stageLayoutData()) == 0) {
        return static_cast<uint64_t>(static_cast<int64_t>(-1));
    }

    // 40128bfc/c00 -> 40128c04/08/10
    int32_t chipA = context.chipIndex;
    int32_t chipB = context.quadrant;
    const int32_t first = getstagenumber((chipA << ::gamecore::kStageSegAreaShift) |
                                         (chipB & ::gamecore::kStageSegSlotMask));  // 40128c0c

    // 40128c14/c1c re-load both cells rather than reusing the registers; reproduced.
    chipA = context.chipIndex;
    chipB = context.quadrant;
    const int32_t second = getstagenumber(
        (first << ::gamecore::kStageSegStageShift) |
        ((chipA << ::gamecore::kStageSegAreaShift) | (chipB & ::gamecore::kStageSegSlotMask)));  // 40128c2c

    return static_cast<uint64_t>(static_cast<int64_t>(second));
}

// Exact port of GetStageNumberNumber (PREVIEW GAMECORE 0x40129198)
// UPGRADED: mods -- GetStageNumberNumber is hookable
inline uint64_t GetStageNumberNumber() {
    AOM_MOD_HOOK(GetStageNumberNumber);
    StageContext context;
    context.pos.addr = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->cameraPos[0]));  // 401291b0 sw v0,4(sp)
    GetStageContext(&context);                                         // 401291ac jal 0x40127c40

    int32_t result = -1;                                         // 401291c0 addiu a0,zero,-1
    if (reinterpret_cast<int32_t&>(stageManagerState()) == 0 ||  // 401291bc
        reinterpret_cast<int32_t&>(stageLayoutData()) == 0) {    // 401291cc
        return static_cast<uint64_t>(static_cast<int64_t>(result));
    }

    // 401291d0/d4: load ctx[+0x20] and ctx[+0x24], pack into 10 bits
    int32_t chipA = context.chipIndex;
    int32_t chipB = context.quadrant;
    const int32_t first = getstagenumber((chipA << ::gamecore::kStageSegAreaShift) |
                                         (chipB & ::gamecore::kStageSegSlotMask));  // 401291e0

    // 401291e8/f0: re-load both cells, shift first result left 15, call getstagenumber again
    chipA = context.chipIndex;
    chipB = context.quadrant;
    const int32_t second = getstagenumber(
        (first << ::gamecore::kStageSegStageShift) |
        ((chipA << ::gamecore::kStageSegAreaShift) | (chipB & ::gamecore::kStageSegSlotMask)));  // 40129200

    return static_cast<uint64_t>(static_cast<int64_t>(second));  // 4012920c/10
}

}  // namespace gamecore
