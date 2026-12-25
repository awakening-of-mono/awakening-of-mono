#pragma once
#include "../../manager/character/script_class_header_struct.h"
#include "../../kernel/math/ios_math_constants.h"

#include <cstddef>
#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/memory/ps2_memory.h"     // ::kernel::ps2mem::createPartition
#include "../../kernel/isys/xff_import_backend.h"
#include "../script/character_work_retail_layout.h"
#include "../../manager/character/script_class_struct.h"

namespace manager {
extern void CharaCtrlResetCtrlStatus(void* scriptContext);  // MANAGER 0x4024CBB8
}

inline void setRealColJudgeFunc(::gamecore::UserPathWork* obj,
                                std::uint32_t funcPtr);  // game_util/col_judge_func_accessors.h

namespace gamecore {

// Forward declarations for KERNEL/GAMECORE functions used in nico_BossMinotaurStart
// Canonical: isysGetThisSubThread returns void* (PS2 int-as-pointer, cast at call site)
// Canonical: GetLayoutClass is int32_t(int32_t)
extern void scrRun();  // yield to scheduler

extern float& gcGameInvDelta;  // link/link_globals.cpp

// External GAMECORE function declarations for nico_BossMinotaurStart
// These are C++ functions declared without extern "C" to match canonical linkage
extern int SCRGetSizeOfBossWork(void* scriptContext);                                     // Boss work size query
extern void* _SCRMallocAlign(void* context, int size, int align);                         // Aligned alloc
extern void* SCRCharaInitBossWork(void* ptr, void* scriptContext);                        // Boss work init
extern void SetScriptCharacterObjReleaseCallBackFunc(void* ctx, void* data, void* work);  // Boss data setup
extern void initScriptDataSystem(void* ctx, uint32_t dataPtr);                            // Script data init

// Exact port of nico_BossMinotaurStart (RETAIL GAMECORE 0x401686C0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40160A58 -- character work 0x41F0; the path work gets the wall-through judge (0x40168D80) and the wall-break count +0x41E0 starts at 0
// UPGRADED: mods -- nico_BossMinotaurStart is hookable
inline void nico_BossMinotaurStart() {
    AOM_MOD_HOOK(nico_BossMinotaurStart);
    void* scriptContext = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));

    int bossWorkSize = SCRGetSizeOfBossWork(scriptContext);
    void* bossMemory =
        reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(
            ::kernel::rootPtn, static_cast<size_t>(bossWorkSize + sizeof(::gamecore::MinotaurBWork) + 0x33)))));

    ::manager::ScriptCharacterClass* workPtr1 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    workPtr1->ownedMemory = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bossMemory));

    ::manager::CharaCtrlResetCtrlStatus(scriptContext);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(scriptContext);

    ::manager::ScriptCharacterClass* workPtr2 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(scriptContext));
    void* characterWork = _SCRMallocAlign(bossMemory, sizeof(::gamecore::MinotaurBWork), 0x10);
    workPtr2->aiWork.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(characterWork));

    void* bossWork = SCRCharaInitBossWork(bossMemory, scriptContext);
    ::gamecore::MinotaurBWork* const work = static_cast<::gamecore::MinotaurBWork*>(characterWork);
    work->hdr.charaDef.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bossWork));

    SetScriptCharacterObjReleaseCallBackFunc(
        scriptContext,
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::SCRReleaseBossWork))),
        bossWork);

    void* dataPtr = reinterpret_cast<void*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(scriptContext)));
    uint32_t scriptData = reinterpret_cast<const ::manager::ScriptClassHeader*>(dataPtr)->scriptDataRef;
    initScriptDataSystem(scriptContext, scriptData);

    ::setRealColJudgeFunc(
        reinterpret_cast<::gamecore::UserPathWork*>(&work->scrDataCtrlWork10),
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::minoBRealColJudgeFunc));
    work->canossaWallBreak = 0;

    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::taskMinotaurBossScriptLoop))),  // 401687a0
                                characterWork);
}

// Exact port of SCRMinotourCFallWeapon (RETAIL GAMECORE 0x4016A088)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40161938 -- the motion-shift target is 0x4016A2E8 (raise +0x4200 for the script loop), not the preview's in-place weapon swap 0x40161BA0
// UPGRADED: mods -- SCRMinotourCFallWeapon is hookable
inline void SCRMinotourCFallWeapon(void* selfObj) {
    AOM_MOD_HOOK(SCRMinotourCFallWeapon, selfObj);
    ::manager::RequestCharacterMotionShiftFunc(
        selfObj, ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::minoCRequestWeaponDrop));
}

}  // namespace gamecore

namespace manager {
void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* quat,
                                    void* vec);  // 0x402ACB68
void GetMotionNodeQuaternionPosToolCoord(float* outQuat, float* outPos, int obj, int32_t nodeSel,
                                         int flags);  // 0x40237548
}
// GetLayoutClass: both call sites in this file are ::manager::-qualified; the global-scope
// re-declaration that stood here named ::GetLayoutClass(int32_t), which nothing defines.
namespace gamecore {}
namespace kernel {
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, int16_t angle, const float* axis);
using Partition = int32_t;
void* iosMallocAlign(Partition partition, std::size_t size, std::size_t alignment);
}
// True lanes (0x401611c4): a0 = layout class, f12 = time-scale float — the old
// (float, intptr) decl was backwards.
namespace manager {
void UpdateLayoutClassSimpleGeometry(uint8_t* lc, float timeScale);  // MANAGER 0x4026CC98
int32_t UpdateLayoutClassParentGeometry(::manager::LayoutClass* lc, const float* posOffset, const float* localOffset);
}
namespace gamecore {
std::int32_t getGameHardMode();
}  // gamecore/save/save_data.h
namespace gamecore {
void MotSpdCtrl_Init(char* motWork, int32_t configPtr);
}  // link/bridges/gamecore_to_manager.h
namespace gamecore {
int backStageGetBossSaveArea();
}
namespace gamecore {
bool backStageGobjCheckEntry(int32_t objPtr, int32_t checkBoss);
}
namespace gamecore {
struct FadeParam;
void initFadeParam(FadeParam& fp, float initialValue);
}  // fade/fade.h:1717
namespace gamecore {
int effect_blood_init(int partition, int particleCount, float f12, float f13, float f14, float f15, float f16,
                      float f17);
inline void effectClearDamageWork();  // 0x40148010
void init_weakpoint_effect();         // link/bridges/gamecore_to_manager.h
struct BossWork;
}
extern void calculateEntryWeights(::gamecore::BossWork* bossWork, int64_t hasEntry);

#include "../nico/nico_common.h"

#include "../player/player_common.h"
// === end transitional wrapper ===

// Exact port of SCRSetupWeaponMinotaur (RETAIL GAMECORE 0x40168F18)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40161000 -- seven-argument initScriptLayoutObj with a 15-word layout record at sp+0x70; the group is gcGlobalVar+0x280
// UPGRADED: mods -- SCRSetupWeaponMinotaur is hookable
inline void* SCRSetupWeaponMinotaur(uint8_t* obj) {
    AOM_MOD_HOOK(SCRSetupWeaponMinotaur, obj);
    using namespace vu0;

    // The 240-byte frame, in the low-4GB arena: the record's +0x20 word holds the frame address sp+0x20.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(240, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_frame);
    float* const toolPos = reinterpret_cast<float*>(sp + 0x10);
    std::uint8_t* const sp20 = sp + 0x20;
    float* const halfTurnQuat = reinterpret_cast<float*>(sp + 0x60);
    std::uint8_t* const sp70 = sp + 0x70;
    uint8_t* const nodeState = sp20;

    // KERNEL exports, which the import table does not carry (resolveImport answers 0 for them).
    const uint32_t identityQuaternion = cell::kernel::IdentityQuaternion;  // IdentityQuaternion
    const uint32_t zeroPoint = cell::kernel::ZeroPoint;                    // ZeroPoint
    const int32_t objWord = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj)));
    ::manager::SetGeometryPointerNodePosState(
        reinterpret_cast<::manager::GeometryPointer*>(nodeState), objWord, 0x10000,
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(identityQuaternion)),
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(zeroPoint)));
    ::manager::GetMotionNodeQuaternionPosToolCoord(reinterpret_cast<float*>(sp), toolPos, objWord, 0x10000, 0);
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(halfTurnQuat, static_cast<int16_t>(-32768), ::XUnitVector);

    // The product is stored to sp+0 and never read again.
    const vec4f vf11 = load(sp);
    const vec4f vf12 = load(halfTurnQuat);
    vec4f vf13 = vmul(vf11, vf12);
    vf13.x = detail_vu0::vuAdd(vf13.x, vf13.y);
    vf13.x = detail_vu0::vuAdd(vf13.x, vf13.z);
    vf13.w = detail_vu0::vuSub(vf13.w, vf13.x);
    const vec4f vf14 = vmulbc_w(vf12, vf11);
    const vec4f vf15 = vmulbc_w(vf11, vf12);
    const vec4f vf16 = cross3(vf12, vf11);
    vf13 = vmove_w(vadd(vf14, vf15), vf13);
    vf13 = vadd_xyz(vf13, vf16);
    store(sp, vf13);

    const uint32_t weaponDef =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptLayoutObjDef_MINOTAUR_WEAPON"));
    uint32_t* const record = reinterpret_cast<uint32_t*>(sp70);
    record[0] = 0;
    record[1] = zeroPoint;
    record[2] = identityQuaternion;
    record[3] = 0;
    record[4] = 0;
    record[5] = 0;
    record[6] = 0;
    record[7] = 1;
    record[8] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nodeState));
    record[9] = 0;
    record[10] = 0;
    record[11] = 1;
    record[12] = 0;
    record[13] = 0;
    record[14] = 0;

    const std::int32_t weaponObj =
        ::manager::initScriptLayoutObj(reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(::kernel::rootPtn)),
                                       reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(weaponDef)), record,
                                       0, 4, static_cast<std::uint32_t>(objWord), 0);
    if (weaponObj != 0) {
        ::kernel::isysAddGroupWithLinkParam(
            static_cast<int32_t>(weaponObj),
            static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->rootScriptGroup)), 0,
            0);  // gcGlobalVar+0x280
    }
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(weaponObj)));
}

// Exact port of nico_minotaur_weaponstart (PREVIEW GAMECORE 0x40161178):
// UPGRADED: mods -- nico_minotaur_weaponstart is hookable
inline void nico_minotaur_weaponstart() {
    AOM_MOD_HOOK(nico_minotaur_weaponstart);
    intptr_t obj = static_cast<intptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread()));
    ::manager::LayoutClass* const objDataObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* objData = reinterpret_cast<uint8_t*>(objDataObj);
    do {
        ::manager::UpdateLayoutClassPastSimpleGeometry(objDataObj);
        ::manager::UpdateLayoutClassParentGeometry(objDataObj, 0, 0);
        // 0x401611c4/c8: a0 = objData, f12 = *(gcGlobalVar+0x184) (the 1/game-dt cell;
        // the old call had the lanes BACKWARDS and read the phantom gcGameInvDelta).
        ::manager::UpdateLayoutClassSimpleGeometry(objData, gcGlobal()->gameDeltaInv);
        ::gamecore::scrRun();
    } while (true);
}

#include "minotaur_a.h"
#include "minotaur_c.h"
// === end transitional wrapper ===
