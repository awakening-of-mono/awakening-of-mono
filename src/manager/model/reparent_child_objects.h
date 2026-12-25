#pragma once
#include "../manager_cells_scalar.h"
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cstdio>                              // [leg4] diag logging in CreateScriptCharObj
#include <cstdlib>                             // [leg4] std::getenv gate
#include <cstring>                             // std::memcpy (InitScriptCharObj, UpdateGlobalLightOutRange quad copies)
#include <cmath>                               // std::sqrt (UpdateGlobalLightOutRange length, FPU sqrt.s)
#include "../../kernel/math/vu0_intrinsics.h"  // vu0::vec4f + VU0 ops (UpdateOutRangeLightGeo / UpdateGlobalLightOutRange)
#include "../lighting/light_col_man_struct.h"
#include "../animation/object_animation_frame_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../character/script_class_struct.h"
#include "../geometry/script_obj_def_struct.h"

namespace manager {

inline int ReparentCharacterObj(uint8_t* char_obj);

// Exact port of ReparentChildObjects (RETAIL MANAGER 0x40292300)
// UPGRADED: mods -- ReparentChildObjects is hookable
// The ExecChildGroupManagerObj callback: re-seat a CHARACTER child onto its LWS orient node.
inline void ReparentChildObjects(int32_t obj) {
    AOM_MOD_HOOK(ReparentChildObjects, obj);
    if (::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))) == 0)
        return;
    if (::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))) == 0)
        return;
    ReparentCharacterObj(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))));
}

inline int32_t InitCharacterObj(int64_t obj, int32_t def);

inline int32_t InitCharacterObj(int64_t obj, int32_t def);
inline void initScriptObj(uint8_t* obj, int* scriptDef, uint32_t partition);
// Exact port of InitScriptCharObj (RETAIL MANAGER 0x40292538)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40289FB0 -- setup block offsets, script class tail +0xE0
// UPGRADED: mods -- InitScriptCharObj is hookable
inline void InitScriptCharObj(int32_t obj, int32_t setupData) {
    AOM_MOD_HOOK(InitScriptCharObj, obj, setupData);
    // Both deltas are measured against the SAME t0 (400d9fec and 400da00c both `dsubu a0,v0,s2`),
    // not incrementally; s2 is set in 400d9fdc, the delay slot BEFORE the InitCharacterObj call.
    const int64_t startTicks = ::kernel::iosGetTCount();                            // 400d9fc8
    InitCharacterObj(static_cast<int64_t>(static_cast<uint32_t>(obj)), setupData);  // 400d9fd8
    ::kernel::iosGetSecondFromTCount(::kernel::iosGetTCount() - startTicks);        // 400d9fe0 / 400d9fe8

    initScriptObj(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)),
        reinterpret_cast<int*>(
            &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObjCreateParam>(static_cast<uint32_t>(setupData))->script),
        static_cast<uint32_t>(*reinterpret_cast<int32_t*>(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));  // 400d9ff4 lw a2,0(s0)
    ::kernel::iosGetSecondFromTCount(::kernel::iosGetTCount() - startTicks);   // 400da000 / 400da008

    ::manager::ScriptCharacterClass* classBase =
        &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(obj))
             ->scriptCharacter20;  // 400da018
    if (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->type != ::kernel::kScriptCharObj)
        classBase = ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(
            static_cast<std::uint32_t>(0));  // 400da01c xori / 400da024 movn
    ::manager::ScriptCharacterClass* const cb = classBase;
    const ::manager::ScriptCharObjCreateParam* const sd =
        ::kernel::ps2mem::ps2ptr<const ::manager::ScriptCharObjCreateParam>(static_cast<uint32_t>(setupData));
    cb->cameraTargetLookAtNodeId = sd->cameraTargetLookAtNodeId;
    cb->subjectiveCameraLwsAnimationParam = sd->subjectiveCameraLwsAnimationParam;
    cb->releaseCallbackArg = 0;
    cb->objectCallback = sd->objectCallback;
    cb->externalControl = 0;
    cb->aiWork.addr = 0;
    cb->ownedMemory = 0;
    cb->releaseCallback = 0;
}

// Exact port of getLWSDebugMode2 (PREVIEW MANAGER 0x40289698):
// UPGRADED: mods -- getLWSDebugMode2 is hookable
inline int* getLWSDebugMode2() {
    AOM_MOD_HOOK(getLWSDebugMode2);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::lwsDebugMode2));
}

// Exact port of getExternalLWSFlag (PREVIEW MANAGER 0x402896A8):
// UPGRADED: mods -- getExternalLWSFlag is hookable
inline int* getExternalLWSFlag() {
    AOM_MOD_HOOK(getExternalLWSFlag);
    return ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(cell::manager::externalLwsFlag));
}

// Exact port of isysAddGroupWithLinkParamThunk (RETAIL MANAGER 0x40291D88)
// Name invented: not in the binary
inline void isysAddGroupWithLinkParamThunk(int32_t obj, int32_t groupId) {
    ::kernel::isysAddGroupWithLinkParam(obj, groupId, 0, 0);  // 400d98a4 j 0x40018ad0
}

// Exact port of UpdateGlobalLightOutRange (PREVIEW MANAGER 0x402762B0)
// UPGRADED: mods -- UpdateGlobalLightOutRange is hookable
inline void UpdateGlobalLightOutRange(uint8_t* out /*a0*/, uint8_t* src /*a1*/) {
    AOM_MOD_HOOK(UpdateGlobalLightOutRange, out, src);
    ::manager::GlobalLightClass* const glc = reinterpret_cast<::manager::GlobalLightClass*>(out);
    using namespace vu0;

    uint8_t* srcPose = src + 16;  // addiu a3,a1,16
    uint8_t* srcHalf = src + 48;  // addiu a1,a1,48

    // lq/sq — raw 128-bit integer quad copies (1:1-arena memcpy):
    std::memcpy(glc->position, srcPose, 16);
    std::memcpy(glc->quaternion, srcPose + 16, 16);

    // vf6.x = 0.5f (lui 0x3f00 -> mfc1 f0 -> qmtc2 vf6); only lane x is consumed below.
    // vmulbc.xyzw.x vf5,vf5,vf6 : ALL FOUR lanes of vf5 = *(src+48) scaled by vf6.x (=0.5).
    vec4f vf5 = vmulbc_x(load(srcHalf), vec4f{0.5f, 0.5f, 0.5f, 0.5f});
    store(glc->outRange, vf5);  // sqc2 vf5,0(a0+240)

    float f1 = vf5.x;  // lwc1 f1,0(a0+240)
    {
        float laneVal = vf5.y;
        f1 = (f1 < laneVal) ? laneVal : f1;
    }  // 244(a0): max
    {
        float laneVal = vf5.z;
        f1 = (f1 < laneVal) ? laneVal : f1;
    }  // 248(a0): max
    float f1peak = f1;  // stack slots sp[0..2] keep this triple

    // sp scratch quad (32 bytes). w lanes are stack garbage in the original and are never
    // read into any output; zero-initialising them is a benign host-equivalent.
    alignas(16) float sp0[4] = {};
    alignas(16) float sp10[4] = {};
    sp0[2] = f1peak;  // swc1 f1,8(sp)
    sp0[0] = f1peak;  // swc1 f1,0(sp)
    sp0[1] = f1peak;  // swc1 f1,4(sp)

    // vf7 = {f1peak,f1peak,f1peak,0}; vmul.xyz squares xyz; two vaddbc.x (dest-mask = x ONLY)
    // fold y and z into x  =>  vf7.x = 3*f1peak*f1peak.
    vec4f vf7 = load(sp0);                                       // lqc2 vf7,0(sp)
    vf7 = {vf7.x * vf7.x, vf7.y * vf7.y, vf7.z * vf7.z, vf7.w};  // vmul.xyz vf7,vf7,vf7
    vf7.x = vf7.x + vf7.y;                                       // vaddbc.x.y vf7,vf7,vf7
    vf7.x = vf7.x + vf7.z;                                       // vaddbc.x.z vf7,vf7,vf7
    f1 = vf7.x;                                                  // qmfc2 v0 -> mtc1 f1  (=3*f1peak^2)

    // Dead-but-faithful scratch chain: results land only in sp[] (never read afterward),
    // exactly as the binary writes them to its stack frame.
    vf5 = load(glc->outRange);
    vec4f vf6 = load(glc->inRange);
    vf5 = {vf5.x - vf6.x, vf5.y - vf6.y, vf5.z - vf6.z, vf5.w};
    store(sp10, vf5);
    vf5 = load(sp0);  // {f1peak,f1peak,f1peak,0}
    vf6 = load(sp10);
    vf5 = {vf5.x - vf6.x, vf5.y - vf6.y, vf5.z - vf6.z, vf5.w};
    store(sp0, vf5);  // dead store

    // |*(a0+240).xyz|^2 -> sqrt = length.
    vf7 = load(glc->outRange);                                   // lqc2 vf7,0(a0+240)
    vf7 = {vf7.x * vf7.x, vf7.y * vf7.y, vf7.z * vf7.z, vf7.w};  // vmul.xyz vf7,vf7,vf7
    vf7.x = vf7.x + vf7.y;                                       // vaddbc.x.y vf7,vf7,vf7
    vf7.x = vf7.x + vf7.z;                                       // vaddbc.x.z vf7,vf7,vf7
    float f0 = ::vu0::ps2_sqrt(vf7.x);                           // qmfc2 -> mtc1 f0 -> sqrt.s f0

    glc->rangeLength = f0;  // swc1 f0,308(a0)  (length)
    glc->rangeSq = f1;      // swc1 f1,280(a0)  (3*f1peak^2)
    f0 =
        reinterpret_cast<const ::manager::ObjectAnimationFrame*>(src)->globalLightOutRange.rateScale;  // lwc1 f0,48(a3)
    glc->rateScale = f0;  // swc1 f0,316(a0)
}

// Exact port of UpdateOutRangeLightGeo (PREVIEW MANAGER 0x40289C78):
// UPGRADED: mods -- UpdateOutRangeLightGeo is hookable
inline void UpdateOutRangeLightGeo(::manager::LayoutClass* layoutClass, uint8_t* lightData, void* globalLight) {
    AOM_MOD_HOOK(UpdateOutRangeLightGeo, layoutClass, lightData, globalLight);
    using namespace vu0;

    if (globalLight == nullptr)
        return;

    // Load quaternions (layoutClass+0x13c points to layout quat, lightData+0x20 is object quat)
    const int32_t layoutQuatPtr = static_cast<int32_t>(layoutClass->quatPtr.addr);
    vec4f vf11 = load(::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(layoutQuatPtr)));
    vec4f vf12 = load(lightData + 0x20);

    vec4f vf13 = quat_mul(vf12, vf11);

    store(lightData + 0x20, vf13);  // sqc2 vf13,0(v0) — write back to lightData+0x20

    // Load position vector and transform matrix
    const int32_t matPtr = static_cast<int32_t>(layoutClass->nodeMatrices2.addr);
    vec4f vf8 = load(lightData + 0x10);                                                        // lqc2 vf8,0(v1)
    vec4f vf14 = load(reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(matPtr)) + 0);   // row 0
    vec4f vf15 = load(reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(matPtr)) + 16);  // row 1
    vec4f vf16 = load(reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(matPtr)) + 32);  // row 2
    vec4f vf17 = load(reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(matPtr)) + 48);  // row 3

    // Mat4 * Vec4 using accumulator
    vec4f acc = vmulabc_x(vf14, vf8);        // vmulabc.xyzw.x ACC,vf14,vf8
    acc = vmaddabc_y(acc, vf15, vf8);        // vmaddabc.xyzw.y ACC,vf15,vf8
    acc = vmaddabc_z(acc, vf16, vf8);        // vmaddabc.xyzw.z ACC,vf16,vf8
    vec4f vf10 = vmaddbc_w(acc, vf17, vf8);  // vmaddbc.xyzw.w vf10,vf17,vf8

    store(lightData + 0x10, vf10);  // sqc2 vf10,0(v1)

    // Tail-call (0x400d9d00: j 0x2762b0): a0 = a2 = globalLight (OUT), a1 = lightData (SRC,
    // untouched since being copied to v1). Signature is (out, src) — defined inline above.
    UpdateGlobalLightOutRange(reinterpret_cast<uint8_t*>(globalLight), lightData);
}

int GetScriptObjWorkSize(void* obj);

inline int32_t GetCharacterObjWorkSize(int32_t params);

inline int32_t GetCharacterObjWorkSize(int32_t params);
inline int GetScriptObjWorkSize(void* obj);
inline int32_t InitCharacterObj(int64_t obj, int32_t def);
inline void initScriptObj(uint8_t* obj, int* scriptDef, uint32_t partition);
// Exact port of CreateScriptCharObj (RETAIL MANAGER 0x40292348)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40289DC0 -- base size 0x1230, setup block offsets, script class tail +0xE0
// UPGRADED: mods -- CreateScriptCharObj is hookable
inline int64_t CreateScriptCharObj(int32_t groupId, int32_t extraSize, int32_t defPtr) {
    AOM_MOD_HOOK(CreateScriptCharObj, groupId, extraSize, defPtr);
    ::manager::ScriptCharObjCreateParam* const defPtrObj =
        ::kernel::ps2mem::ps2ptr<::manager::ScriptCharObjCreateParam>(static_cast<std::uint32_t>(defPtr));
    extern int DldSysUndefSymbol;
    // SetScriptCharDefaultScriptFunc's cell, the default motion-data fallback.
    const int32_t& scriptCharDefaultScriptFunc = ::scriptCharDefaultScriptFunc();

    int32_t* scriptDef = reinterpret_cast<int32_t*>(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(
        defPtr +
        static_cast<std::int32_t>(offsetof(::manager::ScriptCharObjCreateParam, script)))));  // script-obj setup params
    int32_t charWorkSize = GetCharacterObjWorkSize(defPtr);
    int32_t scriptWorkSize = GetScriptObjWorkSize(scriptDef);

    // Motion-data fallback: if the first script-param word is the null sentinel, use the
    // default-motion-data global; if that is also 0, abort (no resource available).
    // [leg4] diag: which of the two 0-paths fires (sentinel/no-default vs alloc fail).
    if (AOM_DBG_ON(DiagSchar)) {
        AOM_DBG_ERR("[leg4][CreateScriptCharObj] def=0x%08x *(def+0x11c)=0x%08x sentinel=0x%08x "
                    "DAT_40310910=0x%08x charWork=0x%x scriptWork=0x%x\n",
                    static_cast<uint32_t>(defPtr), static_cast<uint32_t>(*scriptDef),
                    static_cast<uint32_t>(DldSysUndefSymbol), static_cast<uint32_t>(scriptCharDefaultScriptFunc),
                    static_cast<uint32_t>(charWorkSize), static_cast<uint32_t>(scriptWorkSize));
    }
    if (*scriptDef == DldSysUndefSymbol) {
        if (scriptCharDefaultScriptFunc == 0) {
            if (AOM_DBG_ON(DiagSchar))
                AOM_DBG_ERR(
                    "[leg4][CreateScriptCharObj] RETURN 0: *(def+0x11c)==sentinel and DAT_40310910==0 (no motion data)\n");
            return 0;
        }
        *scriptDef = scriptCharDefaultScriptFunc;
    }

    int64_t newObj = static_cast<int64_t>(static_cast<uint32_t>(::kernel::_isysCreateObj(
        groupId, ::kernel::kScriptCharObj, 0x1230, extraSize + charWorkSize + scriptWorkSize + 0x33,
        static_cast<int32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::scriptCharObjDestructor)),
        0x10)));
    if (newObj == 0 && AOM_DBG_ON(DiagSchar))
        AOM_DBG_ERR("[leg4][CreateScriptCharObj] RETURN 0: _isysCreateObj alloc failed (group=%d work=0x%x)\n", groupId,
                    static_cast<uint32_t>(extraSize + charWorkSize + scriptWorkSize + 0x33));
    if (newObj != 0) {
        ::kernel::isysInitISYSLetterObj(static_cast<int32_t>(newObj));
        const int64_t startTicks = ::kernel::iosGetTCount();
        InitCharacterObj(newObj, defPtr);
        ::kernel::iosGetSecondFromTCount(::kernel::iosGetTCount() - startTicks);

        int32_t* objWords = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint64_t>(newObj)));
        // initScriptObj(newObj, scriptDef, *objWords)  (*objWords = partition handle = *obj)
        initScriptObj(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint64_t>(newObj))), scriptDef,
                      static_cast<uint32_t>(objWords[0]));
        ::kernel::iosGetSecondFromTCount(::kernel::iosGetTCount() - startTicks);

        // scriptChar = (obj type 9) ? obj+8*4(=obj+0x20 layout) : 0; copy child-group params.
        ::manager::ScriptCharacterClass* scriptChar =
            &reinterpret_cast<::manager::ScriptCharObj*>(objWords)->scriptCharacter20;
        if (reinterpret_cast<const ::kernel::IsysObj*>(objWords)->type != ::kernel::kScriptCharObj) {
            scriptChar = reinterpret_cast<::manager::ScriptCharacterClass*>(::kernel::ps2mem::ps2lowp<int32_t>(0));
        }
        ::manager::ScriptCharacterClass* const cb = scriptChar;
        cb->cameraTargetLookAtNodeId = defPtrObj->cameraTargetLookAtNodeId;
        cb->subjectiveCameraLwsAnimationParam = defPtrObj->subjectiveCameraLwsAnimationParam;
        int32_t defWord148 = defPtrObj->objectCallback;
        cb->releaseCallbackArg = 0;
        cb->objectCallback = defWord148;
        cb->externalControl = 0;
        cb->aiWork.addr = 0;
        cb->ownedMemory = 0;
        cb->releaseCallback = 0;
        ::kernel::isysSetObjImmediateDeleteFunc(
            static_cast<int32_t>(newObj),
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::scriptCharObjImmediateDelete))));
    }
    return newObj;
}

void flushScriptObj(uint8_t* scriptObj);  // 0x4027FFE0
void FlushCharacterObj(uint8_t* obj);     // 0x40241A10

// Exact port of FlushScriptCharObj (RETAIL MANAGER 0x402924D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40289F48 -- script class tail +0xE0
// UPGRADED: mods -- FlushScriptCharObj is hookable
inline void FlushScriptCharObj(int32_t charObj) {
    AOM_MOD_HOOK(FlushScriptCharObj, charObj);
    ::manager::ScriptCharacterClass* const scriptClass =
        (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(charObj))->type == ::kernel::kScriptCharObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(charObj))->scriptCharacter20
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(0u);  // 400d9f58/60/64/6c

    flushScriptObj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)));     // 400d9f68, a0 forwarded
    FlushCharacterObj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)));  // 400d9f70/74

    const uint32_t resource = static_cast<uint32_t>(scriptClass->ownedMemory);
    if (resource != 0) {                                                 // 400d9f7c
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<uint8_t>(resource));  // 400d9f90 (tail call)
    }
}

inline void flushScriptObjImmediate(uint8_t* scriptObj);  // nico/exec_script.h 0x40280090
inline void FlushCharacterObjImmediate(int32_t charObj);  // 0x402405B0
extern "C" void aomcc_scriptChar_execReleaseCallback(std::uint32_t ps2CodeWord, std::int32_t a0);

// Exact port of scriptCharObjImmediateDelete (RETAIL MANAGER 0x40292620)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028A098 -- script class tail +0xE0
// The immediate-delete function CreateScriptCharObj installs; isysRequestDeleteObj runs it.
// The release callback is the code word SetScriptCharacterObjReleaseCallBackFunc stores at
// cls+p_1128, called with a0 = cls+p_112C only.
inline void scriptCharObjImmediateDelete(int32_t obj) {
    ::manager::ScriptCharacterClass* const cls =
        (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->type == ::kernel::kScriptCharObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(obj))->scriptCharacter20
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(0u);  // 400da0a8..b4
    const uint32_t cb = static_cast<uint32_t>(cls->releaseCallback);
    if (cb != 0) {
        aomcc_scriptChar_execReleaseCallback(cb, cls->releaseCallbackArg);
    }
    flushScriptObjImmediate(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 400da0d0
    FlushCharacterObjImmediate(obj);                                                         // 400da0e4 (tail)
}

// Exact port of scriptCharObjDestructor (RETAIL MANAGER 0x40292678)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028A0F0 -- script class tail +0xE0
// The destructor CreateScriptCharObj hands _isysCreateObj; isysDeleteObjManager runs it.
inline void scriptCharObjDestructor(int32_t obj) {
    ::manager::ScriptCharacterClass* const cls =
        (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->type == ::kernel::kScriptCharObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(obj))->scriptCharacter20
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptCharacterClass>(0u);           // 400da104..114
    flushScriptObj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));     // 400da110
    FlushCharacterObj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 400da118
    const uint32_t resource = static_cast<uint32_t>(cls->ownedMemory);
    if (resource != 0) {
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<uint8_t>(resource));  // 400da12c
    }
    ::kernel::isysFlushISYSLetterObj(obj);  // 400da144 (tail)
}

}  // namespace manager

#include "../animation/animation.h"
#include "../character/character_class.h"
// === end transitional wrapper ===
