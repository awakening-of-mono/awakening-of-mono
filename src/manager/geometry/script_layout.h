#pragma once

#include <cstdint>
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../character/character_class_struct.h"
#include "../character/script_class_struct.h"
#include "script_obj_def_struct.h"
#include "../nico/script_lws_orient_definfo_struct.h"
#include "../motion/anim_obj_def_struct.h"
#include "../character/control_def_rec_struct.h"

// Forward declarations for functions not yet in scope when this header is pulled in.
namespace manager {
void FlushLayoutObjImmediate(int32_t obj);                // 0x4026E9D0
inline void FlushCharacterObjImmediate(int32_t charObj);  // character_obj/character_class_motion.h
void flushScriptObjImmediate(uint8_t* scriptObj);         // nico/exec_script.h 0x40280090
int64_t FlushLayoutObj(int32_t obj);                      // 0x4026E8C8
void flushScriptObj(uint8_t* scriptObj);                  // 0x4027FFE0
// The two InitScriptLwsOrientObj callees (0x4028AD4C / 0x4028AD64 named relocations).
// Declared here rather than included: their headers come AFTER this one on every inclusion
// path, same reason as the four above.
int32_t InitLwsOrientObj(intptr_t obj, uint64_t definfo);                   // 0x40279460
void InitChildGroupManagerObj(char* obj);                                   // 0x40269A58
inline int GetMotKToMotP(int motionKey);                                    // 0x40279778
inline bool IsNonISysObjTypeRes(int32_t type);                              // collision.h 0x40288E30
inline void SubCallDeleteFuncNonISysObjTypeRes(int32_t obj, int32_t type);  // 0x40288E70
inline int32_t delete_object_animation_camera_region(int32_t targetObj);    // 0x402DC750
}

void* ResetDamageClass(void* obj);                      // :: 0x402df678
void CheckLetter(void* obj, void (*cb)(void*, void*));  // :: 0x402df430

namespace manager {

// Exact port of SetScriptLayoutObjLetterProcMode (PREVIEW MANAGER 0x4028a4a0):
inline void SetScriptLayoutObjLetterProcMode(int32_t obj, int32_t mode) {
    uint8_t objType = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type;
    if (objType == ::kernel::kScriptLayoutObj) {
        ::kernel::ps2mem::ps2ptr<ScriptLayoutObj>(static_cast<std::uint32_t>(obj))->scriptLayout20.letterProcMode =
            mode;
    } else if (objType == ::kernel::kScriptAnimationObj) {
        ScriptAnimationClass* const animClass =
            GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        animClass->scriptLayout.letterProcMode = mode;
    }
}

// Exact port of InitScriptLayoutObj (RETAIL MANAGER 0x40292AB8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028A530 -- retail setup block offsets (script sub-block at +0x7C)
// UPGRADED: mods -- InitScriptLayoutObj is hookable
inline int32_t InitScriptLayoutObj(int32_t obj, int32_t setupData) {
    AOM_MOD_HOOK(InitScriptLayoutObj, obj, setupData);
    ::manager::ScriptLayoutObjCreateParam* const setupDataObj =
        ::kernel::ps2mem::ps2ptr<::manager::ScriptLayoutObjCreateParam>(static_cast<std::uint32_t>(setupData));
    InitLayoutObj(obj, setupData);
    int32_t allocator = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(obj));
    initScriptObj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(obj)),
                  reinterpret_cast<int*>(&setupDataObj->script), static_cast<uint32_t>(allocator));

    // Get script class based on object type
    uint8_t objType = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type;
    ::manager::ScriptLayoutClass* const scriptClassObj =
        (objType == ::kernel::kScriptLayoutObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptLayoutObj>(static_cast<std::uint32_t>(obj))->scriptLayout20
        : (objType == ::kernel::kScriptAnimationObj)
            ? &GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->scriptLayout
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptLayoutClass>(0u);
    scriptClassObj->workPartition = 0;
    std::memcpy(&scriptClassObj->paramRef, &setupDataObj->paramRef, 4);

    // Clear another field
    ::manager::ScriptLayoutClass* const scriptClass2 =
        (objType == ::kernel::kScriptLayoutObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptLayoutObj>(static_cast<std::uint32_t>(obj))->scriptLayout20
        : (objType == ::kernel::kScriptAnimationObj)
            ? &GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->scriptLayout
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptLayoutClass>(0u);
    scriptClass2->letterProcMode = 0;

    InitDamageClass(reinterpret_cast<int32_t*>(scriptClassObj->damageClass));
    return 1;
}

// Exact port of InitAliasScriptLayoutObj (RETAIL MANAGER 0x40292C50)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028A6C8 -- retail setup block offsets (script sub-block at +0x7C)
// UPGRADED: mods -- InitAliasScriptLayoutObj is hookable
inline int32_t InitAliasScriptLayoutObj(int32_t obj, int32_t setupData, int32_t alias) {
    AOM_MOD_HOOK(InitAliasScriptLayoutObj, obj, setupData, alias);
    ::manager::ScriptLayoutObjCreateParam* const setupDataObj =
        ::kernel::ps2mem::ps2ptr<::manager::ScriptLayoutObjCreateParam>(static_cast<std::uint32_t>(setupData));
    InitAliasLayoutObj(obj, setupData, alias);
    int32_t allocator = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(obj));
    initScriptObj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(obj)),
                  reinterpret_cast<int*>(&setupDataObj->script), static_cast<uint32_t>(allocator));

    uint8_t objType = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type;
    ::manager::ScriptLayoutClass* const scriptClassObj =
        (objType == ::kernel::kScriptLayoutObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptLayoutObj>(static_cast<std::uint32_t>(obj))->scriptLayout20
        : (objType == ::kernel::kScriptAnimationObj)
            ? &GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->scriptLayout
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptLayoutClass>(0u);
    scriptClassObj->workPartition = 0;
    std::memcpy(&scriptClassObj->paramRef, &setupDataObj->paramRef, 4);

    ::manager::ScriptLayoutClass* const scriptClass2 =
        (objType == ::kernel::kScriptLayoutObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptLayoutObj>(static_cast<std::uint32_t>(obj))->scriptLayout20
        : (objType == ::kernel::kScriptAnimationObj)
            ? &GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))->scriptLayout
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptLayoutClass>(0u);
    scriptClass2->letterProcMode = 0;

    InitDamageClass(reinterpret_cast<int32_t*>(scriptClassObj->damageClass));
    return 1;
}

// Exact port of InitScriptLwsOrientObj (RETAIL MANAGER 0x402932C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028AD38 -- setup block offsets, LWS class tail +0xE0
// UPGRADED: mods -- InitScriptLwsOrientObj is hookable
inline void InitScriptLwsOrientObj(int32_t obj, int32_t setupData) {
    AOM_MOD_HOOK(InitScriptLwsOrientObj, obj, setupData);
    InitLwsOrientObj(obj, setupData);
    int32_t allocator = *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(obj));
    initScriptObj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(obj)),
                  ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(
                      setupData + static_cast<std::int32_t>(offsetof(::manager::LwsOrientDef, script)))),
                  static_cast<uint32_t>(allocator));
    InitChildGroupManagerObj(::kernel::ps2mem::ps2ptr<char>(static_cast<std::uint32_t>(obj)));

    // Get script class for type 0x16
    ::manager::ScriptLwsOriClass* classBase =
        &::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientObj>(static_cast<std::uint32_t>(obj))->scriptLwsOri20;
    if (::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(obj))->type !=
        ::kernel::kScriptLwsOrientObj) {
        classBase = ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOriClass>(static_cast<std::uint32_t>(0));
    }

    classBase->ownedMemory = 0;
    classBase->unused_1208 = 0;
    classBase->motionPassCount = 0;
    classBase->releaseCallbackArg = 0;
    classBase->releaseCallback = 0;
}

// Exact port of GetScriptCharObjWorkSize (RETAIL MANAGER 0x402926D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028A150 -- retail character setup block (script sub-block at +0x11C)
// UPGRADED: mods -- GetScriptCharObjWorkSize is hookable
inline int32_t GetScriptCharObjWorkSize(int32_t p) {
    AOM_MOD_HOOK(GetScriptCharObjWorkSize, p);
    int32_t charSize = GetCharacterObjWorkSize(p);
    int32_t scriptSize = GetScriptObjWorkSize(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
        p + static_cast<std::int32_t>(offsetof(::manager::ScriptCharObjCreateParam, script)))));
    return charSize + scriptSize;
}

// Exact port of FlushScriptLayoutObj (PREVIEW MANAGER 0x4028A408)
// UPGRADED: mods -- FlushScriptLayoutObj is hookable
inline void FlushScriptLayoutObj(int32_t obj) {
    AOM_MOD_HOOK(FlushScriptLayoutObj, obj);
    FlushLayoutObj(obj);                        // jal 0x4026e8c8 (v0 discarded)
    flushScriptObj(reinterpret_cast<uint8_t*>(  // jal 0x4027ffe0
        static_cast<uintptr_t>(obj)));
    ::manager::ScriptLayoutClass* cls =
        GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // jal 0x4028a458 -> v0
    int32_t resource = cls->workPartition;                                                    // lw v1,0x2d4(v0)
    if (resource != 0) {                                                                      // beq v1,zero
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<void>(  // tail j 0x40003b38, a0=v1
            static_cast<uint32_t>(resource)));
    }
}

// Exact port of scriptLayoutObjDestructor (PREVIEW MANAGER 0x4028A650)
// Name invented: not in the binary
// The destructor CreateScriptLayoutObj hands _isysCreateObj; isysDeleteObjManager runs it.
inline void scriptLayoutObjDestructor(int32_t obj) {
    FlushLayoutObj(obj);                                                            // 400da65c
    flushScriptObj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 400da664
    uint8_t* const cls = reinterpret_cast<uint8_t*>(
        GetScriptLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));  // 400da66c
    const uint32_t resource =
        static_cast<uint32_t>(reinterpret_cast<::manager::ScriptLayoutClass*>(cls)->workPartition);  // 400da674
    if (resource != 0) {
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<uint8_t>(resource));  // 400da680
    }
    ::kernel::isysFlushISYSLetterObj(obj);  // 400da694 (tail)
}

// Exact port of scriptLayoutObjImmediateDelete (PREVIEW MANAGER 0x4028A6A0)
// Name invented: not in the binary
// The immediate-delete function CreateScriptLayoutObj installs; isysRequestDeleteObj runs it.
inline void scriptLayoutObjImmediateDelete(int32_t obj) {
    FlushLayoutObjImmediate(obj);                                                            // 400da6ac
    flushScriptObjImmediate(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 400da6c0 (tail)
}

// Exact port of scriptAnimationObjDestructor (PREVIEW MANAGER 0x40289830)
// Name invented: not in the binary
// UPGRADED: mods -- scriptAnimationObjDestructor is hookable
// the destructor CreateScriptAnimationObj hands _isysCreateObj; isysDeleteObjManager runs it.
inline void scriptAnimationObjDestructor(int32_t obj) {
    AOM_MOD_HOOK(scriptAnimationObjDestructor, obj);
    // 400d9858 `movz s1,v1,v0` sits in FlushScriptLayoutObj's delay slot: the type byte is read
    // before the call.
    ::manager::ScriptAnimationClass* const cls =
        (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->type == ::kernel::kScriptAnimationObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationObj>(static_cast<uint32_t>(obj))->scriptAnimation20
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptAnimationClass>(0u);
    FlushScriptLayoutObj(obj);                 // 400d9854
    uint32_t* jv = &cls->judgeVolume33C.addr;  // 400d985c
    if (*jv != 0) {
        FlushJudgeVolumeClass(static_cast<int32_t>(*jv));  // 400d9868
        *jv = 0;                                           // 400d9870
    }
    ::kernel::isysFlushISYSLetterObj(obj);  // 400d9884 (tail)
}

// Exact port of GetScriptLayoutObjWorkSize (RETAIL MANAGER 0x40292B70)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028A5E8 -- retail setup block offsets (script sub-block at +0x7C)
// UPGRADED: mods -- GetScriptLayoutObjWorkSize is hookable
inline int32_t GetScriptLayoutObjWorkSize(int32_t p) {
    AOM_MOD_HOOK(GetScriptLayoutObjWorkSize, p);
    int32_t layoutSize = GetLayoutObjWorkSize(p);
    int32_t scriptSize = GetScriptObjWorkSize(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
        p + static_cast<std::int32_t>(offsetof(::manager::ScriptLayoutObjCreateParam, script)))));
    return layoutSize + scriptSize;
}

// Exact port of GetScrLwsOriClass (PREVIEW MANAGER 0x4028AC68):
// UPGRADED: mods -- GetScrLwsOriClass is hookable
inline ScriptLwsOriClass* GetScrLwsOriClass(uint8_t* obj) {
    AOM_MOD_HOOK(GetScrLwsOriClass, obj);
    uint8_t* const o = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<uintptr_t>(obj));
    return reinterpret_cast<const ::kernel::IsysObj*>(o)->type == ::kernel::kScriptLwsOrientObj
               ? &reinterpret_cast<ScriptLwsOrientObj*>(o)->scriptLwsOri20
               : nullptr;  // 400dac78 xor / movn v0,zero,v1
}

void FlushCharacterObj(uint8_t* obj);         // 0x40241A10
void FlushChildGroupManagerObj(int32_t obj);  // 0x40269B30

extern "C" void aomcc_scrLwsOri_execReleaseCallback(uint32_t ps2CodeWord, int32_t a0);  // link_bridges.h

// Exact port of FlushScriptLwsOri (RETAIL MANAGER 0x40293210)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028AC88 -- LWS class tail +0xE0
// UPGRADED: mods -- FlushScriptLwsOri is hookable
inline void FlushScriptLwsOri(char* obj) {
    AOM_MOD_HOOK(FlushScriptLwsOri, obj);
    const uint32_t objAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj));
    ::manager::ScriptLwsOriClass* const cc =
        (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(objAddr)->type == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientObj>(objAddr)->scriptLwsOri20
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOriClass>(0u);

    const uint32_t releaseFn = static_cast<uint32_t>(cc->releaseCallback);
    if (releaseFn != 0) {
        aomcc_scrLwsOri_execReleaseCallback(releaseFn, cc->releaseCallbackArg);
    }

    flushScriptObj(::kernel::ps2mem::ps2ptr<uint8_t>(objAddr));     // 400dacc8/cc
    FlushCharacterObj(::kernel::ps2mem::ps2ptr<uint8_t>(objAddr));  // 400dacd0/d4
    FlushChildGroupManagerObj(static_cast<int32_t>(objAddr));       // 400dacd8/dc

    const uint32_t resource = static_cast<uint32_t>(cc->ownedMemory);
    if (resource != 0) {
        ::kernel::iosFree(::kernel::ps2mem::ps2ptr<uint8_t>(resource));
    }
}

// Exact port of scriptLwsOriImmediateDelete (RETAIL MANAGER 0x40292D08)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028A780 -- LWS class tail +0xE0, tail call FlushCharacterObjImmediate
// the immediate-delete function CreateScriptLwsOri installs; isysRequestDeleteObj runs it.
// UPGRADED: mods -- scriptLwsOriImmediateDelete is hookable
// The second loop deletes the layout sub-objects; without it they outlive the collision
// resource the stream unloads.
inline void scriptLwsOriImmediateDelete(int32_t obj) {
    AOM_MOD_HOOK(scriptLwsOriImmediateDelete, obj);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t o = static_cast<uint32_t>(obj);
    ::manager::ScriptLwsOriClass* const cls =
        (ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientObj>(o)->scriptLwsOri20
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOriClass>(0u);          // 400da7b0..b8
    uint32_t el = ps2ptr<::manager::ScriptLwsOrientDefinfo>(static_cast<uint32_t>(cls->definfo))
                      ->optionNodes;                                               // 400da7c8 (delay)
    uint32_t slot = static_cast<uint32_t>(cls->nodeTrsArray);                      // 400da7c0
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));  // 400da7c4
    const int motP = GetMotKToMotP(static_cast<int32_t>(cc->animation.curAnimation.addr));       // 400da7cc
    uint32_t res = ps2ptr<::manager::AnimObjResource>(static_cast<uint32_t>(motP))->nodeRecs;    // 400da7d8
    if (ps2ptr<::manager::ScriptLwsOrientDefinfo>(static_cast<uint32_t>(cls->definfo))->nodeCount >
        0) {  // 400da7e0 blezl
        for (int32_t i = 0;;) {
            const bool nonIsys = IsNonISysObjTypeRes(ps2ptr<::manager::ScriptLwsOriOptionNode>(el)->type);  // 400da7ec
            el += static_cast<uint32_t>(sizeof(::manager::ScriptLwsOriOptionNode));
            if (nonIsys) {
                const int32_t sub = ps2ptr<::manager::ScriptLwsOriNodeTrs>(slot)->nonIsysObj;  // 400da7fc
                if (sub != 0)
                    SubCallDeleteFuncNonISysObjTypeRes(
                        sub, static_cast<int32_t>(ps2ptr<::manager::AnimObjResourceNode>(res)->nodeType));  // 400da808
            }
            ++i;
            slot += 80u;
            res += 12u;
            if (!(i < ps2ptr<::manager::ScriptLwsOrientDefinfo>(static_cast<uint32_t>(cls->definfo))->nodeCount))
                break;  // 400da81c
        }
    }

    ::manager::ScriptLwsOriClass* const cls2 =
        (ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientObj>(o)->scriptLwsOri20
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOriClass>(0u);  // 400da82c..40
    uint32_t def = static_cast<uint32_t>(cls2->definfo);                   // 400da844
    slot = static_cast<uint32_t>(cls2->nodeTrsArray);                      // 400da848
    el = ps2ptr<::manager::ScriptLwsOrientDefinfo>(def)->optionNodes;      // 400da854 (delay)
    if (ps2ptr<::manager::ScriptLwsOrientDefinfo>(def)->nodeCount > 0) {   // 400da850 blez
        for (int32_t i = 0;;) {
            int32_t* const sub = ps2ptr<int32_t>(slot);
            if (*sub != 0) {                                            // 400da85c beql
                if (!IsNonISysObjTypeRes(ps2ptr<::manager::ScriptLwsOriOptionNode>(el)->type) &&  // 400da864
                    ps2ptr<::manager::ScriptLwsOriOptionNode>(el)->persistent != 0) {
                    const int32_t type = ps2ptr<::manager::ScriptLwsOriOptionNode>(el)->type;
                    if (type < 43 && !(type < 39))                    // 400da884..94
                        delete_object_animation_camera_region(*sub);  // 400da89c
                }
                ::kernel::isysRequestDeleteObj(*sub);        // 400da8a4
                FlushLayoutObj(*sub);                        // 400da8ac
                *sub = 0;                                    // 400da8b4
                def = static_cast<uint32_t>(cls2->definfo);  // 400da8b8
            }
            ++i;
            slot += 80u;
            el += static_cast<uint32_t>(sizeof(::manager::ScriptLwsOriOptionNode));
            if (!(i < ps2ptr<::manager::ScriptLwsOrientDefinfo>(def)->nodeCount))
                break;  // 400da8bc / 8c0
        }
    }
    flushScriptObjImmediate(ps2ptr<uint8_t>(o));  // 400da8d4
    FlushCharacterObjImmediate(obj);              // 40292e84 (tail)
}

// Exact port of scriptLwsOriDestructor (RETAIL MANAGER 0x40293438)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028AEB0 -- LWS class tail +0xE0
// The destructor CreateScriptLwsOri hands _isysCreateObj; isysDeleteObjManager runs it.
// FlushScriptLwsOri's body with iosFree as a call and isysFlushISYSLetterObj as the tail.
inline void scriptLwsOriDestructor(int32_t obj) {
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t o = static_cast<uint32_t>(obj);
    ::manager::ScriptLwsOriClass* const cls =
        (ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientObj>(o)->scriptLwsOri20
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOriClass>(0u);    // 400daecc..d4
    const uint32_t releaseFn = static_cast<uint32_t>(cls->releaseCallback);  // 400daedc
    if (releaseFn != 0)
        aomcc_scrLwsOri_execReleaseCallback(releaseFn, cls->releaseCallbackArg);  // 400daee8
    flushScriptObj(ps2ptr<uint8_t>(o));                                           // 400daef0
    FlushCharacterObj(ps2ptr<uint8_t>(o));                                        // 400daef8
    FlushChildGroupManagerObj(obj);                                               // 400daf00
    const uint32_t resource = static_cast<uint32_t>(cls->ownedMemory);            // 400daf08
    if (resource != 0)
        ::kernel::iosFree(ps2ptr<uint8_t>(resource));  // 400daf14
    ::kernel::isysFlushISYSLetterObj(obj);             // 400daf2c (tail)
}

// Exact port of GetScriptLwsOrientObjWorkSize (RETAIL MANAGER 0x40293338)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028ADB0 -- the script sub-block is at +0x134
// UPGRADED: mods -- GetScriptLwsOrientObjWorkSize is hookable
inline int32_t GetScriptLwsOrientObjWorkSize(int32_t p) {
    AOM_MOD_HOOK(GetScriptLwsOrientObjWorkSize, p);
    int32_t lwsSize = GetLwsOrientWorkSize(static_cast<uintptr_t>(p));
    int32_t scriptSize = GetScriptObjWorkSize(::kernel::ps2mem::ps2ptr<std::uint8_t>(
        static_cast<std::uint32_t>(p + static_cast<std::int32_t>(offsetof(::manager::LwsOrientDef, script)))));
    return lwsSize + scriptSize;
}

// Exact port of GetScriptLayoutClass (PREVIEW MANAGER 0x4028A458)
// UPGRADED: mods -- GetScriptLayoutClass is hookable
inline ScriptLayoutClass* GetScriptLayoutClass(uint8_t* obj) {
    AOM_MOD_HOOK(GetScriptLayoutClass, obj);
    uint8_t* const o = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<uintptr_t>(obj));
    const uint8_t type = reinterpret_cast<const ::kernel::IsysObj*>(o)->type;
    if (type == ::kernel::kScriptLayoutObj)
        return &reinterpret_cast<ScriptLayoutObj*>(o)->scriptLayout20;
    if (type == ::kernel::kScriptAnimationObj)
        return &GetScriptAnimationClass(o)->scriptLayout;
    return nullptr;
}

// Exact port of SetScrLwsOriObjReleaseCallBackFunc (RETAIL MANAGER 0x402932A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028AD18 -- LWS class tail +0xE0
// UPGRADED: mods -- SetScrLwsOriObjReleaseCallBackFunc is hookable
inline void SetScrLwsOriObjReleaseCallBackFunc(int objPtr, uint32_t func, uint32_t param) {
    AOM_MOD_HOOK(SetScrLwsOriObjReleaseCallBackFunc, objPtr, func, param);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t o = static_cast<uint32_t>(objPtr);
    // movn: any type but 0x16 leaves the base 0, so the two stores land in page 0.
    ::manager::ScriptLwsOriClass* const classPtr =
        (ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptLwsOrientObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientObj>(o)->scriptLwsOri20
            : ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOriClass>(0u);
    classPtr->releaseCallbackArg = param;
    classPtr->releaseCallback = func;
}

// Exact port of CreateScriptLayoutObj (RETAIL MANAGER 0x40292718)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028A190 -- retail setup block offsets (script sub-block at +0x7C)
// UPGRADED: mods -- CreateScriptLayoutObj is hookable
inline void* CreateScriptLayoutObj(int32_t groupId, int32_t extraSize, int32_t defPtr) {
    AOM_MOD_HOOK(CreateScriptLayoutObj, groupId, extraSize, defPtr);
    ::manager::ScriptLayoutObjCreateParam* const defPtrObj =
        ::kernel::ps2mem::ps2ptr<::manager::ScriptLayoutObjCreateParam>(static_cast<std::uint32_t>(defPtr));
    int32_t scriptOffset = defPtr + static_cast<std::int32_t>(offsetof(::manager::ScriptLayoutObjCreateParam, script));
    int32_t layoutWork = GetLayoutObjWorkSize(defPtr);
    int32_t scriptWork =
        GetScriptObjWorkSize(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(scriptOffset)));
    int32_t totalWork = extraSize + layoutWork + scriptWork + 0x33;

    // allocateObject: KERNEL-only symbol (preview 0x40019A08), called through ::kernel::
    void* obj = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::_isysCreateObj(
        groupId, ::kernel::kScriptLayoutObj, 0x300, totalWork,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::scriptLayoutObjDestructor), 0x10))));
    if (obj == nullptr)
        return nullptr;

    ::kernel::isysInitISYSLetterObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)));

    // InitLayoutObj(obj, defPtr)
    InitLayoutObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)), defPtr);

    // initScriptObj: canonical (uint8_t*, int*, void*)
    // a0=obj, a1=ptr(scriptOffset), a2=first word at obj
    initScriptObj(reinterpret_cast<uint8_t*>(obj),
                  ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(scriptOffset)),
                  static_cast<uint32_t>(*reinterpret_cast<int32_t*>(obj)));

    uint8_t* objBytes = reinterpret_cast<uint8_t*>(obj);
    char objType = static_cast<char>(reinterpret_cast<const ::kernel::IsysObj*>(objBytes)->type);

    int32_t* animClassA = nullptr;
    if (objType == ::kernel::kScriptLayoutObj) {
        animClassA = reinterpret_cast<int32_t*>(&reinterpret_cast<ScriptLayoutObj*>(objBytes)->scriptLayout20);
    } else if (objType == ::kernel::kScriptAnimationObj) {
        animClassA = reinterpret_cast<int32_t*>(GetScriptAnimationClass(objBytes));
    }

    int32_t* animClassB = nullptr;
    if (objType == ::kernel::kScriptLayoutObj) {
        animClassB = reinterpret_cast<int32_t*>(&reinterpret_cast<ScriptLayoutObj*>(objBytes)->scriptLayout20);
    } else if (objType == ::kernel::kScriptAnimationObj) {
        animClassB = reinterpret_cast<int32_t*>(GetScriptAnimationClass(objBytes));
    }

    if (animClassA != nullptr) {
        animClassA[0xB5] = 0;
        animClassA[0xB7] = defPtrObj->paramRef;
        animClassB[0xB4] = 0;
        InitDamageClass(animClassA + 0x8C);
    }

    ::kernel::isysSetObjImmediateDeleteFunc(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::scriptLayoutObjImmediateDelete))));

    return obj;
}

// Exact port of ExecScriptLayoutObj (PREVIEW MANAGER 0x4028A4F8)
// UPGRADED: mods -- ExecScriptLayoutObj is hookable
inline void ExecScriptLayoutObj(int32_t layoutObj) {
    AOM_MOD_HOOK(ExecScriptLayoutObj, layoutObj);
    void* objPtr = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(layoutObj)));
    uint8_t* dmg = reinterpret_cast<uint8_t*>(::manager::GetDamageClass(static_cast<uint8_t*>(objPtr)));  // 0x402df4a0
    ::ResetDamageClass(dmg);                                                                              // 0x402df678
    ::CheckLetter(objPtr,
                  reinterpret_cast<void (*)(void*, void*)>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                      ::kernel::name_registry::fn::manager::CheckDamageLetter))));  // tail 0x402df430
}

// Exact port of FlushScriptLayoutObjImmediate (PREVIEW MANAGER 0x4028A628):
// UPGRADED: mods -- FlushScriptLayoutObjImmediate is hookable
inline void FlushScriptLayoutObjImmediate(int32_t layoutObj) {
    AOM_MOD_HOOK(FlushScriptLayoutObjImmediate, layoutObj);
    // canonical FlushLayoutObjImmediate(int32_t obj)
    FlushLayoutObjImmediate(layoutObj);
    // canonical flushScriptObjImmediate(uint8_t*) from nico/exec_script.h
    flushScriptObjImmediate(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(layoutObj)));
}

}  // namespace manager
