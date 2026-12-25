#pragma once
#include <cstdint>
#include "../../kernel/isys/isys_module_obj_struct.h"
#include <cstdio>                               // sscanf  (was hand-declared block-scope)
#include <cstring>                              // strlen  (was hand-declared block-scope, and as `int`)
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/geometry/script_obj_def_struct.h"
#include "../gameflow/staff_roll_text.h"
#include "../../kernel/render/gs_hw_fields.h"

// Unknown GAMECORE functions in 0x40120xxx-0x40121xxx range
// These functions handle object creation, async operations, and list iteration

namespace kernel::platform {
inline bool& lodCrossfadeOn();
inline void lodXfadeUnregister(std::uint32_t matBlock);
inline void terrainBandForget(std::uint32_t matBlock);
}

// Globals (retail base: 0x4023CD28)
namespace gamecore {
extern std::int32_t& stageOriginCellX;  // 0x40209810  map X scale
extern std::int32_t& stageOriginCellZ;  // 0x40209814  map Z scale
extern float& stageOriginWorldX;        // 0x40209838  map X divisor
extern float& stageOriginWorldZ;        // 0x4020983C  map Z divisor
}

// EntrySeamlessStageObject (0x4011cc68) is defined in
// seamless_stage_load.h; forward-declare it locally
// rather than pull that subsystem in (see spawnObjectWithCallback below).
namespace gamecore {
void EntrySeamlessStageObject(int32_t objHandle, int32_t loadState, int32_t cellX, int32_t cellZ, int32_t objType,
                              int32_t slotStateHi);
}

// Exact port of spawnObjectWithCallback (RETAIL GAMECORE 0x40123848)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40120600 -- resolves the chip module's imports after CreateLayoutObj; the garbage count drops through schedDecGabageDisableCnt
// UPGRADED: mods -- spawnObjectWithCallback is hookable
inline void spawnObjectWithCallback(uint64_t paramsAddr) {
    AOM_MOD_HOOK(spawnObjectWithCallback, paramsAddr);
    int32_t* const params = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(paramsAddr));
    const uint32_t module = static_cast<uint32_t>(params[0]);  // 0x40123884 s4
    const uint32_t* const mod = ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(module));
    const uint32_t modelData = mod[8];  // 0x4012388c s2 (delay)

    // 0x40123888 memset(sp, 0, 124), then the setup block CreateLayoutObj reads.  PS2-addressable
    // (the initLayoutObj precedent): CreateLayoutObj hands it on as an int32_t.
    static thread_local std::uintptr_t s_setup = ::kernel::ps2mem::createPartition(0x100, 0x40);
    uint8_t* const setup = reinterpret_cast<uint8_t*>(s_setup);
    ::manager::LayoutObjCreateParam* const def = reinterpret_cast<::manager::LayoutObjCreateParam*>(setup);
    std::memset(setup, 0, 0x7C);
    def->name = static_cast<std::int32_t>(cell::gamecore::strStagechip);  // "STAGECHIP"  0x401238bc
    def->nodeCount = 1;                                                   //              0x401238c0
    def->matrixFlags = 6;                                                 //              0x401238c4
    def->dispFunc = static_cast<std::int32_t>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::DispLayoutObjModel));  // 0x401238c8
    def->clipFunc = static_cast<std::int32_t>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::ClipLayoutObjModel));  // 0x401238cc
    def->calcLightFunc = static_cast<std::int32_t>(
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::CalcLightLayoutObj));  // 0x401238d0
    def->model = static_cast<std::int32_t>(module);  // 0x401238d8 (delay)

    // 0x401238d4: a0 = rootPtn, a1 = 0, a2 = sp.
    const uint32_t obj = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ::manager::CreateLayoutObj(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::rootPtn)), 0, setup)));

    ::kernel::isysResolveOneModuleObj(static_cast<int32_t>(module));  // 0x401238e0, a0 = s4

    // 0x401238f4: the relocation names MANAGER modelInitialize; a2 = 0x4022CDC0.
    ::manager::modelInitialize(mod[0], static_cast<int32_t>(modelData),
                               static_cast<int32_t>(cell::gamecore::seamlessObjModelInitWork));

    if (obj != 0) {  // 0x401238fc
        // 0x40123914: a0 = obj, a1 = p[2], a2 = p[4], a3 = p[5], t0 = p[6], t1 = p[3].
        gamecore::EntrySeamlessStageObject(static_cast<int32_t>(obj), params[2], params[4], params[5], params[6],
                                           params[3]);
    }

    // 0x40123928: a0 = module+0x1C, a1 = garbageNmoCallBack, a2 = module.
    ::kernel::iosMallocSetExecGarbageCallback(
        mod[7], ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::garbageNmoCallBack), module);

    ::kernel::iosFree(reinterpret_cast<void*>(static_cast<uintptr_t>(paramsAddr)));  // 0x40123930
    ::kernel::schedDecGabageDisableCnt();                                            // 0x40123938
}

// Identified as: Async operation wrapper (type 1)
// Exact port of stageTexLoadTask (PREVIEW GAMECORE 0x40121698)
// Name invented: not in the binary
// UPGRADED: mods -- stageTexLoadTask is hookable
//   Starts an async operation via sheetMgrStageTexLoad and waits for completion.
//   Uses status magic value 0xDEAF+2 as completion marker.
inline void stageTexLoadTask(uint64_t paramsAddr) {
    AOM_MOD_HOOK(stageTexLoadTask, paramsAddr);
    // sp+0 is handed on as a 4-byte word, so it is a low-4GB arena block, one
    // per call (several may wait at once; the arena has no free): the loader writes it through that word across the sleeps.
    int32_t* const status = static_cast<int32_t*>(::kernel::ps2mem::mallocAlign(0, 16, 16));
    uint32_t* params = reinterpret_cast<uint32_t*>(paramsAddr);

    // Start async operation
    ::manager::sheetMgrStageTexLoad(seamlessSheetMgr(),                                          // a0, 401216b4
                                    static_cast<int32_t>(params[0]),                             // a1, 401216b8
                                    static_cast<int32_t>(params[1]),                             // a2, 401216c0
                                    static_cast<int32_t>(reinterpret_cast<uintptr_t>(status)));  // a3 = sp, 401216ac

    // Wait for completion (status >= 0xDEAF + 2)
    while (static_cast<uint32_t>(status[0] - 0xDEAF) > 1) {
        ::kernel::isysSleepSubThread();  // 0x401216e8, reloc-named
    }

    // Free parameter block
    ::kernel::iosFree(reinterpret_cast<void*>(paramsAddr));
}

// Identified as: Async operation wrapper (type 2)
// Exact port of stageTexUnloadTask (PREVIEW GAMECORE 0x40121720)
// Name invented: not in the binary
// UPGRADED: mods -- stageTexUnloadTask is hookable
//   Starts an async operation via sheetMgrStageTexUnload and waits for completion.
//   Similar to stageTexLoadTask but uses different operation function.
inline void stageTexUnloadTask(uint64_t paramsAddr) {
    AOM_MOD_HOOK(stageTexUnloadTask, paramsAddr);
    // sp+0 is handed on as a 4-byte word, so it is a low-4GB arena block, one
    // per call (several may wait at once; the arena has no free): the loader writes it through that word across the sleeps.
    int32_t* const status = static_cast<int32_t*>(::kernel::ps2mem::mallocAlign(0, 16, 16));
    uint32_t* params = reinterpret_cast<uint32_t*>(paramsAddr);

    // Start async operation
    ::manager::sheetMgrStageTexUnload(seamlessSheetMgr(),                                          // a0, 4012173c
                                      static_cast<int32_t>(params[0]),                             // a1
                                      static_cast<int32_t>(params[1]),                             // a2
                                      static_cast<int32_t>(reinterpret_cast<uintptr_t>(status)));  // a3 = sp

    // Wait for completion
    while (static_cast<uint32_t>(status[0] - 0xDEAF) > 1) {
        ::kernel::isysSleepSubThread();  // 0x40121770, reloc-named
    }

    // Free parameter block
    ::kernel::iosFree(reinterpret_cast<void*>(paramsAddr));
}

namespace gamecore {
// Exact port of initSeamlessStageObj (RETAIL GAMECORE 0x40124B20)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40121848 -- the 0x7C-byte retail setup block
// UPGRADED: mods -- initSeamlessStageObj is hookable
// UNRECOVERABLE: whether the return type is void. CreateLayoutObj's v0 survives the epilogue
// untouched, so `return CreateLayoutObj(...)` and a void body compile identically, and the
// preview image holds no caller to read v0. Choice: return it (a void caller loses nothing).
inline void* initSeamlessStageObj(void* partition, uint32_t model) {
    AOM_MOD_HOOK(initSeamlessStageObj, partition, model);
    // The setup block is handed on as a 4-byte word: low-4GB arena, as spawnObjectWithCallback.
    static thread_local std::uintptr_t s_setup = ::kernel::ps2mem::createPartition(0x100, 0x40);
    uint8_t* const setup = reinterpret_cast<uint8_t*>(s_setup);
    ::manager::LayoutObjCreateParam* const def = reinterpret_cast<::manager::LayoutObjCreateParam*>(setup);
    std::memset(setup, 0, 0x7C);
    def->name = static_cast<std::int32_t>(cell::gamecore::strStagechip);  // "STAGECHIP" (sect 8 +0xB08)
    def->model = static_cast<std::int32_t>(model);
    def->nodeCount = 1;
    def->matrixFlags = 6;
    def->dispFunc = static_cast<std::int32_t>(::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::DispLayoutObjModel));  // DispLayoutObjModel
    def->clipFunc = static_cast<std::int32_t>(::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::ClipLayoutObjModel));  // ClipLayoutObjModel
    def->calcLightFunc = static_cast<std::int32_t>(::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::CalcLightLayoutObj));  // CalcLightLayoutObj
    return ::manager::CreateLayoutObj(partition, 0, setup);
}
}  // namespace gamecore

// Exact port of getPosOnMap (PREVIEW GAMECORE 0x40121450)
// UPGRADED: mods -- getPosOnMap is hookable
inline void getPosOnMap(float* pos, float* outMapX, float* outMapZ) {
    AOM_MOD_HOOK(getPosOnMap, pos, outMapX, outMapZ);
    *outMapX = ::vu0::ps2_div((-pos[0] * static_cast<float>(gamecore::stageOriginCellX)), gamecore::stageOriginWorldX);
    *outMapZ = ::vu0::ps2_div((-pos[2] * static_cast<float>(gamecore::stageOriginCellZ)), gamecore::stageOriginWorldZ);
}

// Exact port of unregisterDisplayObject (RETAIL GAMECORE 0x40124F30)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40121AE8 -- takes unloadCdSeamlessStageFile's 16-byte node, skips a layout class with no owner, frees the node
// UPGRADED: lod_crossfade -- a drawn chip deactivateStaleSeamlessStageEntries dropped dithers out
// UPGRADED: terrain_detail -- the chip leaves its pair in the detailed zone's band
// UPGRADED: mods -- unregisterDisplayObject is hookable
inline void unregisterDisplayObject(int nodeAddr) {
    AOM_MOD_HOOK(unregisterDisplayObject, nodeAddr);
    int32_t* const node = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(nodeAddr));  // s2
    ::manager::LayoutClass* const context =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(node[0])));  // 40124f48
    if (static_cast<int32_t>(context->dispBlock.addr) != 0) {                                          // 40124f5c/60
        const int32_t obj = static_cast<int32_t>(context->dispBlock->model.addr);                      // 40124f68
        ::kernel::_isysDeleteGroup(obj, cell::gamecore::seamlessStageObjectGroup, 0);                  // 40124f6c
        ::manager::DispModelClass* const owner = context->dispBlock.get();                             // 40124f74
        if (::kernel::platform::lodCrossfadeOn() && (owner->dispFlags & ::manager::kDispModelHidden) == 0)
            ::kernel::platform::lodXfadeUnregister(context->dispBlock.addr);
        ::kernel::platform::terrainBandForget(context->dispBlock.addr);
        owner->dispFlags |= ::manager::kDispModelHidden;  // 40124f80..8c
        ::kernel::iosMallocSetExecGarbageCallback(
            ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<uint32_t>(obj))->elfInfo, 0xffffffffu,
            0u);                              // 40124f90
        ::kernel::isysRequestDeleteObj(obj);  // 40124f98
    }
    ::kernel::isysRequestDeleteObj(node[0]);                                             // 40124fa0
    ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(nodeAddr)));  // 40124fbc j
}

// Exact port of initSlowManager (PREVIEW GAMECORE 0x40121EB8)
// UPGRADED: mods -- initSlowManager is hookable
inline void initSlowManager() {
    AOM_MOD_HOOK(initSlowManager);
    static bool initFlag = false;  // PREVIEW cell 0x402098B8 (retail 0x4023CE00)
    if (!initFlag) {
        ::kernel::isysInitGroup(cell::gamecore::slowObjectGroup);  // symBase 0x4020FA00 + addend 0x4A08
        initFlag = true;
    }
}

// The staff-roll cells are read at their RETAIL PS2 addresses: .data (sect 5) is seeded by
// kernel/memory/module_data_backend.h; the .bss rows at 0x40238A80/90/A0 are written by the staff-roll
// script (runFadeTransitionLoop, staffRollProcessText).
namespace gamecore {
inline int32_t* const staffRollCharWidthTable =
    ::kernel::ps2mem::ps2ptr<int32_t>(cell::gamecore::staffRollCharWidthTable);  // [256]
}

// Exact port of renderCharacterSprite (RETAIL GAMECORE 0x40125520)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401220B0 -- the character is a2 (preview a3), glyph cell size at 0x4022D214/18
// UPGRADED: mods -- renderCharacterSprite is hookable
// The two `mult` are the R5900 three-operand form: rd = rs * rt, so a3 and t0 become the cell u/v.
inline int32_t renderCharacterSprite(int32_t x, int32_t y, int32_t ch) {
    AOM_MOD_HOOK(renderCharacterSprite, x, y, ch);
    const int32_t c = ch & 0xFF;
    const int32_t cellV = staffRollGlyphHeight();
    const int32_t cellU = staffRollGlyphWidth();
    const int32_t u0 = (c & 0xF) * cellU;
    const int32_t v0 = (c >> 4) * cellV;
    const int32_t width = gamecore::staffRollCharWidthTable[c];
    const int32_t v1 = v0 + cellV;
    const int32_t u1 = u0 + width;
    const int32_t yEnd = y + ((cellV + 2048) << 4);
    const int32_t xEnd = x + ((width + 2048) << 4);

    if (static_cast<uint32_t>((c + 223) & 0xFF) < 90u) {
        const int64_t clamp = (static_cast<int64_t>(u1) << 14) | 10 | (static_cast<int64_t>(u0) << 4) |
                              (static_cast<int64_t>(v1) << 34) | (static_cast<int64_t>(v0) << 24);
        ::kernel::gsReg(::kernel::gsp1::R_CLAMP_1, clamp);
        ::kernel::gsReg(::kernel::gsp1::R_UV, static_cast<int64_t>((u0 << 4) + 8) |
                                                  (static_cast<int64_t>((v0 << 4) + 8) << ::kernel::gsp1::UV_V_SHIFT));
        const int64_t z = static_cast<int64_t>(0xFFFE524F00000000ull);
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2, static_cast<int64_t>(x + 0x8000) |
                                                     (static_cast<int64_t>(y + 0x8000) << ::kernel::gsp1::XYZ_Y_SHIFT) |
                                                     z);
        ::kernel::gsReg(::kernel::gsp1::R_UV, static_cast<int64_t>((u1 << 4) + 8) |
                                                  (static_cast<int64_t>((v1 << 4) + 8) << ::kernel::gsp1::UV_V_SHIFT));
        ::kernel::gsReg(::kernel::gsp1::R_XYZF2,
                        static_cast<int64_t>(xEnd) | (static_cast<int64_t>(yEnd) << ::kernel::gsp1::XYZ_Y_SHIFT) | z);
    }
    return x + (width << 4);
}

// Exact port of renderTextWithAlignment (RETAIL GAMECORE 0x401256C8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40122258 -- six modes, edge fades from the clip rows, optional shadow pass, alpha from 0x4022D238
// UPGRADED: mods -- renderTextWithAlignment is hookable
inline void renderTextWithAlignment(int32_t y, const char* text, int32_t mode) {
    AOM_MOD_HOOK(renderTextWithAlignment, y, text, mode);
    using ::kernel::ps2mem::ps2ptr;
    const int32_t* const line = &staffRollLine();
    const int32_t* const clip = &staffRollClip();
    const int32_t* const rgba = &staffRollRgba();
    const unsigned char* const str = reinterpret_cast<const unsigned char*>(text);

    int32_t alpha = static_cast<int32_t>(staffRollAlpha() * 128.0f);
    int32_t x = 0;
    const int32_t w = ::kernel::getDrawScreenWidth();
    const int32_t h = ::kernel::getDrawScreenHeight();
    const int32_t row = y >> 4;
    auto textWidth = [str]() {
        int32_t sum = 0;
        for (const unsigned char* p = str; *p != 0; ++p)
            sum += gamecore::staffRollCharWidthTable[*p];
        return sum;
    };
    switch (static_cast<uint32_t>(mode)) {
    case ::gamecore::kStaffRollTextCenter:
    case ::gamecore::kStaffRollTextCenterNewline:
        x = ((line[0] + line[1] - textWidth()) >> 1) << 4;
        break;
    case ::gamecore::kStaffRollTextRight:
    case ::gamecore::kStaffRollTextRightNewline:
        x = (line[1] - textWidth()) << 4;
        break;
    case ::gamecore::kStaffRollTextLeft:
    case ::gamecore::kStaffRollTextLeftNewline:
        x = line[0] << 4;
        break;
    default:
        break;
    }

    auto fade = [&](int32_t edge, int32_t span) {
        const int32_t half = staffRollLineHeight() >> 1;
        const uint32_t num = static_cast<uint32_t>(rgba[3]) * static_cast<uint32_t>(row + half - edge);
        return static_cast<int32_t>(num) / span;
    };
    if (row < clip[1] && clip[1] != clip[0])
        alpha = fade(clip[0], clip[1] - clip[0]);
    else if (clip[2] < row && clip[2] != clip[3])
        alpha = fade(clip[3], clip[2] - clip[3]);
    if (alpha < 0)
        alpha = 0;
    else if (alpha > 128)
        alpha = 128;

    y -= (h >> 1) << 4;
    x -= (w >> 1) << 4;
    ::kernel::gsRegBegin();
    ::kernel::gsReg(::kernel::gsp1::R_RGBAQ, static_cast<int64_t>(rgba[0]) |
                                                 (0x3F800000LL << ::kernel::gsp1::RGBAQ_Q_SHIFT) |
                                                 (static_cast<int64_t>(rgba[2]) << ::kernel::gsp1::RGBAQ_B_SHIFT) |
                                                 (static_cast<int64_t>(rgba[1]) << ::kernel::gsp1::RGBAQ_G_SHIFT) |
                                                 (static_cast<int64_t>(alpha) << ::kernel::gsp1::RGBAQ_A_SHIFT));
    if (staffRollShadowEnable() != 0) {
        const int32_t dx = staffRollShadowDx();
        const int32_t dy = staffRollShadowDy();
        ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (0x80LL << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_ZERO << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                       (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
        int32_t sx = x + dx;
        for (const unsigned char* p = str; *p != 0; ++p)
            sx = renderCharacterSprite(sx, y + dy, *p);
    }
    ::kernel::gsReg(::kernel::gsp1::R_ALPHA_1, (0x80LL << ::kernel::gsp1::ALPHA_FIX_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CS << ::kernel::gsp1::ALPHA_A_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_B_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_AS << ::kernel::gsp1::ALPHA_C_SHIFT) |
                                                   (::kernel::gsp1::ALPHA_CD << ::kernel::gsp1::ALPHA_D_SHIFT));
    int32_t cx = x;
    for (const unsigned char* p = str; *p != 0; ++p)
        cx = renderCharacterSprite(cx, y, *p);
    ::kernel::gsRegEnd();
}

namespace gamecore {
inline int32_t& staffRollScrollY = *::kernel::ps2mem::ps2ptr<int32_t>(cell::gamecore::staffRollScrollY);
}
