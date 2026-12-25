#pragma once
#include "../nico/nico_script_funcs_decls.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "scr_data_ctrl_work_struct.h"

namespace gamecore {

// Exact port of SCRFuncSetAttainLostPlayerPosGlobalY (RETAIL GAMECORE 0x40216928)
// UPGRADED: mods -- SCRFuncSetAttainLostPlayerPosGlobalY is hookable
inline void SCRFuncSetAttainLostPlayerPosGlobalY(void* scriptContext, float globalY) {
    AOM_MOD_HOOK(SCRFuncSetAttainLostPlayerPosGlobalY, scriptContext, globalY);
    // Get script data control work
    void* dataCtrlWork = getSCRDataCtrlWork(scriptContext);  // jal 0x0021cdd0
    ::gamecore::SCRDataCtrlWork* const dataCtrlWorkObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(dataCtrlWork);

    __m128 playerLostPos = *reinterpret_cast<__m128*>(dataCtrlWorkObj->lastPlayerPos);  // lq v1,16432(v0)

    // Copy to stack and override Y component (offset +4) with globalY parameter
    alignas(16) float tempPos[4];
    _mm_store_ps(tempPos, playerLostPos);  // sq v1,0(sp)
    tempPos[1] = globalY;                  // swc1 f20,4(sp) — Y is at offset 4

    // Call setAttainmentPos with modified position
    setAttainmentPos(reinterpret_cast<intptr_t>(dataCtrlWork), tempPos);  // jal 0x001f8dc8
}

// Exact port of SCRFuncSetPlayerAttainDir (RETAIL GAMECORE 0x40219E90)
// UPGRADED: mods -- SCRFuncSetPlayerAttainDir is hookable
inline void SCRFuncSetPlayerAttainDir(void* scriptContext) {
    AOM_MOD_HOOK(SCRFuncSetPlayerAttainDir, scriptContext);
    // Get script object data
    ::manager::LayoutClass* scriptObjData =
        ::manager::GetLayoutClass(static_cast<uint8_t*>(scriptContext));  // jal 0x00076f48 = retail GetLayoutClass

    // Get script data control work
    void* dataCtrlWork = getSCRDataCtrlWork(scriptContext);  // jal 0x0021cdd0
    ::gamecore::SCRDataCtrlWork* const dataCtrlWorkObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(dataCtrlWork);

    // Load source position from offset 0x134 (308) of script object data
    void* srcPos =
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(scriptObjData->posPtr.addr));  // lw a1,308(s1)

    // Load object pointer from offset 0x407c (16508) of data control work
    ::manager::LayoutClass* obj = dataCtrlWorkObj->playerLayout.get();  // lw v1,16508(v0)

    // Load direction pointer from offset 0x134 (308) of obj
    void* srcDir = ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj->posPtr.addr));  // lw a2,308(v1)

    setAttainmentPosAndDirPos(reinterpret_cast<intptr_t>(dataCtrlWork), srcPos, srcDir);  // j 0x001f8f78
}

// Exact port of SCRFuncSetCreateTempAttain (RETAIL GAMECORE 0x40219ED8)
// UPGRADED: mods -- SCRFuncSetCreateTempAttain is hookable
inline void SCRFuncSetCreateTempAttain(void* scriptContext, void* param) {
    AOM_MOD_HOOK(SCRFuncSetCreateTempAttain, scriptContext, param);
    // Get script data control work
    void* dataCtrlWork = getSCRDataCtrlWork(scriptContext);  // jal 0x0021cdd0

    setCreateTempAttain(reinterpret_cast<intptr_t>(dataCtrlWork),
                        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(param)));  // j 0x001f8dc0
}

// Exact port of SCRConditionOverMyselfWeakLife (RETAIL GAMECORE 0x4021FC20)
// UPGRADED: mods -- SCRConditionOverMyselfWeakLife is hookable
inline int32_t SCRConditionOverMyselfWeakLife(int32_t bossId, uint64_t weakPointId, float threshold) {
    AOM_MOD_HOOK(SCRConditionOverMyselfWeakLife, bossId, weakPointId, threshold);
    float ratio = getBossWeakLifeRatio(bossId, weakPointId);
    float lifePercent = ratio * 100.0f;         // 4021fc40 mul.s f0,f0,100.0
    return (threshold <= lifePercent) ? 1 : 0;  // 4021fc44 c.ole.s f20,f0
}

// Exact port of SCRConditionLessMyselfWeakLife (RETAIL GAMECORE 0x4021FC68)
// UPGRADED: mods -- SCRConditionLessMyselfWeakLife is hookable
inline int32_t SCRConditionLessMyselfWeakLife(int32_t bossId, uint64_t weakPointId, float threshold) {
    AOM_MOD_HOOK(SCRConditionLessMyselfWeakLife, bossId, weakPointId, threshold);
    float ratio = getBossWeakLifeRatio(bossId, weakPointId);
    float lifePercent = ratio * 100.0f;         // 4021fc88 mul.s f0,f0,100.0
    return (lifePercent <= threshold) ? 1 : 0;  // 4021fc8c c.ole.s f0,f20
}

// Exact port of SCRConditionMyselfWeakDamaged (RETAIL GAMECORE 0x4021FCE0)
// UPGRADED: mods -- SCRConditionMyselfWeakDamaged is hookable
inline int32_t SCRConditionMyselfWeakDamaged(int32_t bossId, uint64_t weakPointId) {
    AOM_MOD_HOOK(SCRConditionMyselfWeakDamaged, bossId, weakPointId);
    float damage = getBossWeakCurDamage(bossId, weakPointId);
    return (damage != 0.0f) ? 1 : 0;  // 4021fcf4 c.eq.s + 4021fcf8 bc1f
}

// Exact port of SCRConditionReturnStartMyself (RETAIL GAMECORE 0x40220A20)
// UPGRADED: mods -- SCRConditionReturnStartMyself is hookable
inline uint32_t SCRConditionReturnStartMyself(void* ctx) {
    AOM_MOD_HOOK(SCRConditionReturnStartMyself, ctx);
    ::gamecore::SCRDataCtrlWork* work = getSCRDataCtrlWork(ctx);
    return static_cast<uint32_t>(work->returnStart);
}

}  // namespace gamecore
