#pragma once

#include <cstdint>
#include "../stage/stage_layout_struct.h"
#include "../stage/seamless_stage_env_struct.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../script/scr_param_struct.h"
#include <cstring>
#include <cmath>
#include "../../link/canonical_decls.h"            // ::manager::GetScriptCharacterClass, ::_SCRStartLWS
#include "../../kernel/math/ios_math_constants.h"  // ZUnitVector (KERNEL constant symbol)
#include "../script/character_work_retail_layout.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/character/script_class_header_struct.h"

// Forward declarations for kernel and manager functions
namespace kernel {
void isysSleepSubThread();
void isysJumpSubThread(void* func, void* param);
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, std::int16_t angle, const float* axis);  // KERNEL 0x4000F9D8
}

namespace manager {
extern void CharaCtrlResetCtrlStatus(void* scriptContext);  // MANAGER 0x4024CBB8
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel,
                                         int flags);  // MANAGER 0x40237548
}

void bossControlThread(uint32_t* param1);

namespace gamecore {

// Forward declarations required by leo.h functions
// --- nico_leoBossStart (0x4015b2c8) callees. Every one reloc-named in GAMECORE.XFF and
//     resolved against the preview symbol tables; same shapes cerberus.h already uses. ---
extern int SCRGetSizeOfBossWork(void* obj);                        // 0x40137288
extern void* SCRCharaInitBossWork(void* mem, void* ctx);           // 0x401373C8
extern void* _SCRMallocAlign(void* context, int size, int align);  // 0x4013C388
extern "C" std::int64_t _SCRSetupLWSWithTargetNodeParent(std::uint32_t animDef, std::uint64_t ctx,
                                                         std::uint32_t skelFocus);
extern void scrRunM(int count);                                                           // 0x40187220
extern void SCRGetDir(void* outDir, uint32_t charId);                                     // 0x4013C9A8
extern float SCRGetAngle(void* posA, void* dir, void* posB);                              // 0x4013CA10
extern void SetScriptCharacterObjReleaseCallBackFunc(void* ctx, void* data, void* work);  // MANAGER 0x4028A078
extern void initScriptDataSystem(void* ctx, uint32_t dataPtr);                            // 0x401F80D0
extern std::int32_t _gameFlagChk(uint32_t val);                                           // 0x40112F60
extern int32_t gLeoTorchScriptCtrlState;  // link_globals.cpp, GAMECORE .bss+0x7460
extern std::int32_t& stageChipTable;      // GAMECORE 0x402097F0 (stage-grid data base)
extern void setWallStopHorseCtrlWork(void* work, int32_t mode);
extern void torchAttached(uint64_t obj, float value);
inline void forceLoadSeamlessStage();

// Exact port of removeGridTileObject (PREVIEW GAMECORE 0x4011C8F0)
// Name invented: not in the binary
// UPGRADED: mods -- removeGridTileObject is hookable
inline void removeGridTileObject(uint64_t tileWork) {
    AOM_MOD_HOOK(removeGridTileObject, tileWork);
    int32_t* params = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(tileWork));
    // sp+0 goes out as a 4-byte word that MANAGER writes 0xDEAD/0xDEAF through (0x402D8204), so
    // it is a low-4GB arena block, one per call, as in the load task 0x4011C568.
    int32_t* const status_buffer = static_cast<int32_t*>(::kernel::ps2mem::mallocAlign(0, 16, 16));

    int layer = params[0];
    int tile_index = params[1];
    uint32_t new_state = static_cast<uint32_t>(params[2]);
    int trigger_flag = params[3];

    int32_t layer_offset = layer * 4;

    // Get object pointer from tile
    int32_t tile_addr = tile_index * 0x18 + stageChipTable + layer_offset;
    int32_t obj_ptr = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(tile_addr));

    // Get animation/effect param if object exists
    uint32_t effect_param = 0;
    if (obj_ptr != 0) {
        effect_param = *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(obj_ptr + 0x10));
    }

    uint32_t mapHandle = *::kernel::ps2mem::ps2ptr<const uint32_t>(
        static_cast<std::uint32_t>(cell::gamecore::seamlessMapLayerTable + static_cast<uint32_t>(layer_offset)));
    ::manager::sheetMgrMapDataUnloadOneBlock(  // 0x4011C970
        static_cast<int32_t>(mapHandle), tile_index, static_cast<int32_t>(effect_param),
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(status_buffer)));

    // Wait for completion
    while (static_cast<uint32_t>(status_buffer[0] - 0xDEAF) > 1) {
        ::kernel::isysSleepSubThread();
    }

    tile_addr = tile_index * 0x18 + stageChipTable + layer_offset;
    int32_t* const tileObj = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(tile_addr));
    int32_t tileObjPtr = *tileObj;
    if (tileObjPtr != 0) {
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(static_cast<uint32_t>(tileObjPtr)));  // 0x4011C9D8
    }

    // Clear object pointer in tile
    *tileObj = 0;

    // Set new tile state (low 4 bits)
    uint32_t* tile_flags = reinterpret_cast<uint32_t*>(
        &::kernel::ps2mem::ps2ptr<SeamlessStageChip>(static_cast<uint32_t>(tile_index * 0x18 + stageChipTable))
             ->objState[layer]);
    *tile_flags = (*tile_flags & ~::gamecore::kStageChipStatMask) | (new_state & ::gamecore::kStageChipStatMask);

    // Clear high bits of state
    *tile_flags = *tile_flags & ::gamecore::kStageChipStatMask;

    if (trigger_flag != 0) {
        forceLoadSeamlessStage();  // 0x4011CA30 jal 0x40121298
    }

    // Free parameter block
    ::kernel::iosFree(reinterpret_cast<void*>(static_cast<uintptr_t>(tileWork)));
}

// Exact port of leoTorch (PREVIEW GAMECORE 0x4015AD40):
// UPGRADED: mods -- leoTorch is hookable
inline void leoTorch() {
    AOM_MOD_HOOK(leoTorch);
    using namespace vu0;

    uint64_t thisThread = static_cast<uint64_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    float torchRange = 2.0f;
    // reloc @0x4015ad90 -> gcGlobalVar+0x268 (player group).
    uint64_t playerObj = static_cast<uint64_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))));
    ::manager::LayoutClass* leoLayout =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisThread))))));
    ::manager::LayoutClass* playerLayout =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj))))));

    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    alignas(16) uint8_t leoPos[16];  // sp+0: copied ONCE, before the loop (0x4015adf0/f4)
    std::memcpy(leoPos, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(leoLayout->posPtr.addr)), 16);

    while (true) {
        alignas(16) uint8_t playerPos[16];  // sp+16
        std::memcpy(playerPos, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(playerLayout->posPtr.addr)),
                    16);
        vec4f vf7 = vsub(load(leoPos), load(playerPos));
        vf7 = vmove_xyz(vf7, vmul(vf7, vf7));
        vec4f acc = vmulabc_x(VF00, vf7);
        acc = vmaddabc_y(acc, VF00, vf7);
        vf7.w = vmaddbc_z(acc, VF00, vf7).w;

        if (vsqrt(vf7.w) < torchRange) {  // 0x4015ae28 vsqrt; c.olt.s f0,f21
            alignas(16) uint8_t handQuat[16], handPos[16], flipQuat[16], torchTip[16];

            ::manager::GetMotionNodeQuaternionPosToolCoord(reinterpret_cast<float*>(handQuat),
                                                           reinterpret_cast<float*>(handPos),
                                                           static_cast<int>(playerObj), 0x10000, 1);
            ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(reinterpret_cast<float*>(flipQuat),
                                                                 static_cast<int16_t>(0x8000), ::YUnitVector);
            store(handQuat, quat_mul(load(flipQuat), load(handQuat)));  // 0x4015ae70..aea0

            store(torchTip, vmulbc_xyz_x(load(&ZUnitVector), qmtc2(0x1.4cccccp-1f)));  // 0x3F266666
            *reinterpret_cast<float*>(torchTip + 12) = 1.0f;                           // 0x4015aeb4

            // 0x4015aebc..af38: the node rotation rows, then the node POSITION (sp+0x20, w = 1) as row 3.
            const vec4f vf8 = load(torchTip);
            const vec4f vf18 = vmove_w(load(handPos), VF00);
            vec4f vf14, vf15, vf16;
            quat_matrix_rows(load(handQuat), vf14, vf15, vf16);
            acc = vmulabc_x(vf14, vf8);
            acc = vmaddabc_y(acc, vf15, vf8);
            acc = vmaddabc_z(acc, vf16, vf8);
            store(torchTip, vmaddbc_w(acc, vf18, vf8));

            vf7 = vsub(load(leoPos), load(torchTip));
            vf7 = vmove_xyz(vf7, vmul(vf7, vf7));
            acc = vmulabc_x(VF00, vf7);
            acc = vmaddabc_y(acc, VF00, vf7);
            vf7.w = vmaddbc_z(acc, VF00, vf7).w;

            if (vsqrt(vf7.w) < 1.0f) {  // 0x4015af5c vsqrt; c.olt.s f0,f20
                torchAttached(playerObj, ::kernel::ps2mem::ps2ptr<::gamecore::ScrParam>(
                                             ::kernel::xff_import::rd32(
                                                 ::kernel::xff_import::resolveImport("ScrParam_leoTorchLimit")))
                                             ->value);
            }
        }

        scrRunM(1);  // Yield script execution
    }
}

// Exact port of nico_leoBossStart (RETAIL GAMECORE 0x40161FE8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B2C8 -- four armour LWS and no DAMAGE0 pair, game flag 293; character work size and tail; container tail offsets
// UPGRADED: mods -- nico_leoBossStart is hookable
inline void nico_leoBossStart() {
    AOM_MOD_HOOK(nico_leoBossStart);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    int bossWorkSize = SCRGetSizeOfBossWork(obj);

    void* bossMemory =
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::iosCreatePartition(
            ::kernel::rootPtn,
            static_cast<std::size_t>(static_cast<std::uint32_t>(bossWorkSize + sizeof(::gamecore::LeoWork) + 0x33))))));

    ::manager::ScriptCharacterClass* charClass1 = ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(obj));
    charClass1->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossMemory));

    ::manager::CharaCtrlResetCtrlStatus(obj);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(obj);

    ::manager::ScriptCharacterClass* charClass2 = ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(obj));
    void* characterWork = _SCRMallocAlign(bossMemory, sizeof(::gamecore::LeoWork), 0x10);
    charClass2->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(characterWork));

    void* bossWork = SCRCharaInitBossWork(bossMemory, obj);
    static_cast<::gamecore::LeoWork*>(characterWork)->hdr.charaDef.addr =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(bossWork));

    SetScriptCharacterObjReleaseCallBackFunc(
        obj,
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::SCRReleaseBossWork))),
        bossWork);

    scrRunM(1);
    ::manager::CharaCtrlResetCtrlStatus(obj);

    void* scriptClass = reinterpret_cast<void*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(obj)));
    initScriptDataSystem(obj, reinterpret_cast<const ::manager::ScriptClassHeader*>(scriptClass)->scriptDataRef);

    ::gamecore::LeoWork* const charWork = static_cast<::gamecore::LeoWork*>(characterWork);

    if (_gameFlagChk(293) != 0) {
        charWork->armorBroken = 2;
    } else {
        const struct {
            const char* def;
            const char* focus;
        } lws[4] = {
            {"ScriptAnimationObjDef_LEO_ARMER0", "SkelFocusDef_LEO_NECK_A"},
            {"ScriptAnimationObjDef_LEO_ARMER1", "SkelFocusDef_LEO_CHEST"},
            {"ScriptAnimationObjDef_LEO_ARMER2", "SkelFocusDef_LEO_WAIST"},
            {"ScriptAnimationObjDef_LEO_ARMER3", "SkelFocusDef_LEO_TAIL_A"},
        };
        for (int i = 0; i < 4; ++i) {
            const auto& e = lws[i];
            std::int64_t h = _SCRSetupLWSWithTargetNodeParent(
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(e.def)),
                static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(obj)),
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(e.focus)));
            charWork->armerLws[i] = static_cast<std::uint32_t>(h);
            ::_SCRStartLWS(static_cast<std::uint64_t>(h), -1, 2, 0);
        }
        charWork->armorBroken = 0;
    }

    gLeoTorchScriptCtrlState = 0;

    ::manager::SetLayoutObjAccessSwitch(
        ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH0")))
            ->loadedObj,
        static_cast<char>(0));
    ::manager::SetLayoutObjAccessSwitch(
        ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH1")))
            ->loadedObj,
        static_cast<char>(0));
    ::manager::SetLayoutObjAccessSwitch(
        ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH2")))
            ->loadedObj,
        static_cast<char>(0));
    ::manager::SetLayoutObjAccessSwitch(
        ::kernel::ps2mem::ps2ptr<::gamecore::StageLayout>(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("StageLayout_LEO_TORCH3")))
            ->loadedObj,
        static_cast<char>(0));

    ::manager::SetScriptObjDeleteCallBackFunc(
        reinterpret_cast<uint8_t*>(obj),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::releasePlayerTorch), 0u);

    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&::bossControlThread), characterWork);
}

inline void torchObjRelease(void* obj);

// Exact port of releasePlayerTorch (RETAIL GAMECORE 0x40162220)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B610 -- the same nine instructions at the retail address
// UPGRADED: mods -- releasePlayerTorch is hookable
inline void releasePlayerTorch() {
    AOM_MOD_HOOK(releasePlayerTorch);
    torchObjRelease(
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))))));
}

// Exact port of SCRConditionLeoCheckArmorBroken (RETAIL GAMECORE 0x401622C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4015B6B8 -- character work offsets
// UPGRADED: mods -- SCRConditionLeoCheckArmorBroken is hookable
inline bool SCRConditionLeoCheckArmorBroken(void* obj) {
    AOM_MOD_HOOK(SCRConditionLeoCheckArmorBroken, obj);
    ::gamecore::LeoWork* const aiWork = static_cast<::gamecore::LeoWork*>(GetSCRCharaAIWorkPtr(obj));
    return aiWork->armorBroken != 0;
}

// Exact port of IsTouchableObj (PREVIEW GAMECORE 0x40163090)
// UPGRADED: mods -- IsTouchableObj is hookable
// UNRECOVERABLE: the SOURCE ORDER of the two handle parameters relative to the three float
// parameters.  PS2 EABI draws GPRs (a0, a1) and FP registers (f12, f13, f14) from independent
// pools, so IsTouchableObj(objA, objB, minDist, maxDist, maxAngle) and every interleaving of
// those five compile to byte-identical PS2 code, and preview GAMECORE contains no `jal
// 0x40163090` (scanned every 4-byte-aligned word of GAMECORE_relocated.bin for 0x0C058C24 --
// zero hits), so no call site constrains it either.  CHOICE, with its tie-breaker: handles
// first, then the floats in f12/f13/f14 order, because that is the order the register numbers
// give within each pool and it keeps the name reading as "is objB touchable from objA".
// Nothing in src/ calls this name today, so the choice binds no existing call site.
//
// SCRGetDir and SCRGetAngle are declared at the top of this file rather than included: the only
// definition of SCRGetDir in the tree is script/scr_get_dir_angle.h:118, and that header is NOT in
// gamecore_active.h (recorded blocked there with C2556 on a GetLayoutClass overload), so pulling
// it into this live header would be an activation, not a port.  SCRGetAngle's definition is
// script/scr_get.h:45, which IS active.
inline int32_t IsTouchableObj(int32_t objA, int32_t objB, float minDist, float maxDist, float maxAngle) {
    AOM_MOD_HOOK(IsTouchableObj, objA, objB, minDist, maxDist, maxAngle);
    using namespace vu0;

    // 401630c0 / 401630cc -- the delay slot at 401630d0 captures the FIRST call's v0.
    ::manager::LayoutClass* const layoutB =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objB))))));
    ::manager::LayoutClass* const layoutA =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objA))))));

    // 401630d4 / 401630dc -- +0x134 holds a 4-byte PS2 pointer to a 16-byte position.
    const int32_t posBPtr = static_cast<int32_t>(layoutB->posPtr.addr);
    const int32_t posAPtr = static_cast<int32_t>(layoutA->posPtr.addr);

    const vec4f vf4 = load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(posAPtr)));
    const vec4f vf5 = load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(posBPtr)));
    vec4f vf6 = vsub(vf4, vf5);  // 401630e8 vsub.xyzw
    vf6 = vmul(vf6, vf6);        // 401630ec vmul.xyz -- .w unread either way
    const float distXZSq = vf6.x + vf6.z;

    // 401630fc..40163108 -- strict lower bound; bc1f leaves with v0 = 0 from the delay slot.
    if (!(minDist * minDist < distXZSq)) {
        return 0;
    }
    // 4016310c..40163118 -- strict upper bound; bc1fl leaves with the same v0 = 0.
    if (!(distXZSq < maxDist * maxDist)) {
        return 0;
    }

    // 4016311c -- SCRGetDir writes objA's facing direction into the 16-byte local at sp+0.
    alignas(16) float dir[4];
    SCRGetDir(dir, static_cast<uint32_t>(objA));

    // 40163128 -- signed angle from that direction to the objA -> objB direction.
    const float angle = SCRGetAngle(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(posAPtr)), dir,
                                    ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(posBPtr)));

    // 40163138..40163148 -- abs.s clears the sign bit; c.olt.s f0,f22 then bc1t keeps v0 = 1.
    return (std::fabs(angle) < maxAngle) ? 1 : 0;
}

// Exact port of AI_GetRandomCircleOfsXZ (PREVIEW GAMECORE 0x4018BFB0)
// UPGRADED: mods -- AI_GetRandomCircleOfsXZ is hookable
inline void AI_GetRandomCircleOfsXZ(float minRadius, float maxRadius, float* out) {
    AOM_MOD_HOOK(AI_GetRandomCircleOfsXZ, minRadius, maxRadius, out);
    const float kPi = 0x1.921fb4p+1f;                                 // 4018bfe8/ec  0x40490FDA
    const float rnd1 = ::kernel::iosGetRandom();                      // 4018bfd8
    const float rnd2 = ::kernel::iosGetRandom();                      // 4018bfe0
    float ang = rnd1 + rnd1;                                          // 4018bfe4  add.s f20,f0,f0
    ang = ang * kPi;                                                  // 4018c000
    ang = ang * 32768.0f;                                             // 4018c008  0x47000000
    const float radius = minRadius + (maxRadius - minRadius) * rnd2;  // 4018bff4/c004/c00c
    ang = ::vu0::ps2_div(ang, kPi);                                   // 4018c018
    const std::int16_t angle16 = static_cast<std::int16_t>(static_cast<std::int32_t>(ang));  // 4018c01c..28
    out[1] = 0.0f;                                                                           // 4018c034  sw zero,4(s1)
    out[0] = ::kernel::iosGetTableSin(angle16) * radius;                                     // 4018c02c / c038 / c044
    out[3] = 0.0f;                                                                           // 4018c048  sw zero,12(s1)
    out[2] = ::kernel::iosGetTableCos(angle16) * radius;                                     // 4018c040 / c04c / c060
}

}  // namespace gamecore
