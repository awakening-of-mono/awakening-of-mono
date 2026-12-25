#pragma once
#include "../manager_cells_scalar.h"

#include <cstdint>
#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/platform/coop_colossus_backend.h"
#include "character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "script_class_struct.h"
#include "chara_obj_mail_struct.h"
#include "../nico/script_lws_orient_definfo_struct.h"
#include "../../gamecore/script/scr_mode_status_struct.h"

namespace kernel {
int32_t _isysSendSubMsg(void* queue, const void* msg, int32_t size);
}

namespace manager {

// LayoutClass lookup (MANAGER 0x4026f1a0)
// GeometryPointerObject (MANAGER 0x402AC8C8; canonical in geometry_pointer.h)
// GetLayoutClass (0x4026f1a0) — also used by CheckParentCharOrLwsOrient
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);
void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* quat, void* vec);
void ForceParentLayoutObj(int32_t obj, void* geoPtr);

// Exact port of InitScriptControlButtonCallBack (PREVIEW MANAGER 0x4024D078)
// UPGRADED: mods -- InitScriptControlButtonCallBack is hookable
inline void InitScriptControlButtonCallBack(uint8_t* out) {
    AOM_MOD_HOOK(InitScriptControlButtonCallBack, out);
    // preview 0x40310578 (was 0x4032ff68 = retail 0x4031ff68 + a phantom 0x10000)
    const uint8_t* defaultData =
        ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(cell::manager::scriptControlButtonDefault));
    // ldl/ldr + sdl/sdr x3 = 24 unaligned bytes
    std::memcpy(out, defaultData, 24);
    // lw/sw at +0x18
    reinterpret_cast<::manager::ScriptControlButtonCallBack*>(out)->cancelArg =
        reinterpret_cast<const ::manager::ScriptControlButtonCallBack*>(defaultData)->cancelArg;
}

// Exact port of IsParentCharOrLwsOrient (RETAIL MANAGER 0x40251A50)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024D1B0 -- LWS class tail +0xE0
// UPGRADED: mods -- IsParentCharOrLwsOrient is hookable
inline uint8_t* IsParentCharOrLwsOrient(uint8_t* obj) {
    AOM_MOD_HOOK(IsParentCharOrLwsOrient, obj);
    // Both callees are FIXED jal targets, declared at :37 and :39 of this file; the two
    // function-pointer parameters were a host-side lift and are gone.
    ::manager::ScriptLwsOriClass* lwsClass =
        ::manager::GetScrLwsOriClass(obj);  // 4009d1bc jal 0x4028AC68, a0 forwarded
    if (lwsClass == nullptr) {
        ::manager::LayoutClass* const layoutObj = ::manager::GetLayoutClass(obj);  // 4009d228 jal 0x4026F1A0
        uint8_t* layout = reinterpret_cast<uint8_t*>(layoutObj);
        int32_t parentLink;
        std::memcpy(&parentLink, &layoutObj->hasGeometryPointer, 4);
        return (parentLink == 0) ? nullptr : layout;
    }

    // Search LWS orient entries for one with a valid parent link
    int32_t defInfo = lwsClass->definfo;
    int32_t* entryArray = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(lwsClass->nodeTrsArray));
    int32_t count =
        ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientDefinfo>(static_cast<std::uint32_t>(defInfo))->nodeCount;

    for (int32_t i = 0; i < count; i++) {
        int32_t entry = entryArray[i * 0x14];
        if (entry == 0)
            continue;
        int32_t parentFlag;
        std::memcpy(&parentFlag, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(entry)) + 0x144, 4);
        if (parentFlag != 0) {
            return ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entry)) + 0x20;
        }
    }
    return 0;
}

// Exact port of YattsukeSetPlayerR1ON (PREVIEW MANAGER 0x4024D300)
// UPGRADED: mods -- YattsukeSetPlayerR1ON is hookable
inline void YattsukeSetPlayerR1ON(int32_t value) {
    AOM_MOD_HOOK(YattsukeSetPlayerR1ON, value);
    yattsukePlayerR1On() = value;
}

// Exact port of SendCharaAttackMsg (PREVIEW MANAGER 0x4024d448):
// UPGRADED: mods -- SendCharaAttackMsg is hookable
// UNRECOVERABLE: the float's position among the four GPR arguments.  0x4024D448 reads a0-a3 and
//   f12 (4009d458/460/468/470 `daddu sN,aN`, 4009d478 `mov.s f20,f12`), and PS2 EABI draws GPR
//   and FP argument registers from independent pools, so every interleaving compiles to
//   byte-identical PS2 code.  CHOICE: float FIRST, tie-broken by the host call sites, which already
//   agree on it.
// UPGRADED: coop -- each colossus the letter reaches records which player sent it
inline int32_t SendCharaAttackMsg(float attackParam, int32_t attackObj, int32_t targetObj,
                                  ::manager::GeometryPointer* param4, int32_t param5) {
    AOM_MOD_HOOK(SendCharaAttackMsg, attackParam, attackObj, targetObj, param4, param5);
    int32_t cur = targetObj;  // s1 = a1
    while (true) {
        uint8_t* layout = reinterpret_cast<uint8_t*>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur))));  // 4009d47c
        ::manager::LayoutClass* const layoutObj =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(layout));
        uint8_t* damage = reinterpret_cast<uint8_t*>(
            ::manager::GetDamageClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(cur))));  // 4009d488
        if (damage != 0) {                                                                              // 4009d490
            ::kernel::platform::coop::noteColossusHit(attackObj, cur);
            ::manager::SendDirectDamageLetter(attackObj, cur, param4,  // 4009d4a4; a0=s4, a1=cur,
                                              param5, attackParam);    // a2=s3, a3=s2, f12=f20
        }
        if (layout == 0)
            return 0;                                        // 4009d4ac
        int32_t parentLink = layoutObj->hasGeometryPointer;  // 4009d4b4 lw v0,292(s0)
        if (parentLink == 0)
            return 0;                                                                       // 4009d4b8
        int32_t geoObj = ::manager::GetGeometryPointerObject(&layoutObj->geometryPointer);  // 4009d4c0
        if (geoObj == 0)
            break;  // 4009d4cc
        uint8_t objType = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(cur))
                              ->type;  // 4009d4d4, reads the OLD cur
        cur = geoObj;                  // 4009d504 / 4009d514
        // Valid parent types: 0x09(character), 0x0a, 0x0b, 0x0d, 0x16(script character)
        if (objType == 0x0d)
            continue;  // 4009d4d8
        if (objType >= 0x0a && objType <= 0x0b)
            continue;  // 4009d4e8 / 4009d4f4
        if (objType == 0x16)
            continue;  // 4009d508
        return 0;
    }
    return 0;
}

// Exact port of SendCharaControlChangeMsg (RETAIL MANAGER 0x40251DE0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024D540 -- character class offsets
// UPGRADED: mods -- SendCharaControlChangeMsg is hookable
inline int32_t SendCharaControlChangeMsg(int32_t obj, int32_t newControl) {
    AOM_MOD_HOOK(SendCharaControlChangeMsg, obj, newControl);
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4009d54c
    if (charClass == 0)
        return 0;  // 4009d560 -> v0 = 0
    uint8_t msgBuf[0x60] = {};
    reinterpret_cast<::manager::CharaObjMail*>(msgBuf)->target = newControl;  // 4009d56c  sw s0,0(sp)
    reinterpret_cast<::manager::CharaObjMail*>(msgBuf)->type =
        ::manager::kCharaMailControlChange;  // 4009d574  sw v0,80(sp), v0 = 1
    ::kernel::_isysSendSubMsg(reinterpret_cast<void*>(&charClass->mailQueue[0]), msgBuf, 0x60);
    return 1;  // 4009d578
}

// Exact port of SendCharaControlledChangeMsg (RETAIL MANAGER 0x40251E30)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024D590 -- character class offsets
// UPGRADED: mods -- SendCharaControlledChangeMsg is hookable
inline int32_t SendCharaControlledChangeMsg(int32_t obj, int32_t controller, ::manager::GeometryPointer* geoPtr) {
    AOM_MOD_HOOK(SendCharaControlledChangeMsg, obj, controller, geoPtr);
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4009d5ac -> s2
    ::manager::CharacterClass* controllerClass = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(controller)));  // 4009d5b8 -> s3
    if (charClass == 0)
        return 0;  // 4009d5cc, v0 = 0
    // Low-4GB arena: msgBuf goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_msgBuf = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 0x60, 0x10);
    uint8_t* const msgBuf = reinterpret_cast<uint8_t*>(s_msgBuf);
    std::memset(msgBuf, 0, sizeof(uint8_t) * 0x60);
    reinterpret_cast<::manager::CharaObjMail*>(msgBuf)->controller = controller;  // 4009d5d8
    reinterpret_cast<::manager::CharaObjMail*>(msgBuf)->type =
        ::manager::kCharaMailControlledChange;  // 4009d5e0 (v0 = 2)
    ::manager::CopyGeometryPointer(reinterpret_cast<::manager::GeometryPointer*>(msgBuf),
                                   geoPtr);  // 4009d5dc
    // 4009d5e4 `lw v0,1860(s3)` — no null test on s3 in the binary.
    reinterpret_cast<::manager::CharaObjMail*>(msgBuf)->controllerPrevMode =
        controllerClass->prevControlMode;  // 4009d5f8
    ::kernel::_isysSendSubMsg(reinterpret_cast<void*>(&charClass->mailQueue[0]), msgBuf, 0x60);
    return 1;  // 4009d5fc
}

// Exact port of SendCharaAddMotionSyncStartMsg (RETAIL MANAGER 0x40251F10)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024D670 -- character class offsets
// UPGRADED: mods -- SendCharaAddMotionSyncStartMsg is hookable
inline int32_t SendCharaAddMotionSyncStartMsg(int32_t obj, int32_t syncTarget) {
    AOM_MOD_HOOK(SendCharaAddMotionSyncStartMsg, obj, syncTarget);
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4009d67c
    if (charClass == 0)
        return 0;  // 4009d690 -> v0 = 0
    uint8_t msgBuf[0x60] = {};
    reinterpret_cast<::manager::CharaObjMail*>(msgBuf)->target = syncTarget;  // 4009d69c  sw s0,0(sp)
    reinterpret_cast<::manager::CharaObjMail*>(msgBuf)->type =
        ::manager::kCharaMailAddMotionSyncStart;  // 4009d6a4  sw v0,80(sp), v0 = 5
    ::kernel::_isysSendSubMsg(reinterpret_cast<void*>(&charClass->mailQueue[0]), msgBuf, 0x60);
    return 1;  // 4009d6a8
}

// Exact port of SendCharaMotionSyncStartMsg (RETAIL MANAGER 0x40251EC0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024D620 -- character class offsets
// UPGRADED: mods -- SendCharaMotionSyncStartMsg is hookable
inline int32_t SendCharaMotionSyncStartMsg(int32_t obj, int32_t syncTarget) {
    AOM_MOD_HOOK(SendCharaMotionSyncStartMsg, obj, syncTarget);
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4009d62c
    if (charClass == 0)
        return 0;  // 4009d640 -> v0 = 0
    uint8_t msgBuf[0x60] = {};
    reinterpret_cast<::manager::CharaObjMail*>(msgBuf)->target = syncTarget;  // 4009d64c  sw s0,0(sp)
    reinterpret_cast<::manager::CharaObjMail*>(msgBuf)->type =
        ::manager::kCharaMailMotionSyncStart;  // 4009d654  sw v0,80(sp), v0 = 3
    ::kernel::_isysSendSubMsg(reinterpret_cast<void*>(&charClass->mailQueue[0]), msgBuf, 0x60);
    return 1;  // 4009d658
}

// Exact port of SendCharaNodeParentSetMsg (PREVIEW MANAGER 0x4024d6c0):
// UPGRADED: mods -- SendCharaNodeParentSetMsg is hookable
inline int32_t SendCharaNodeParentSetMsg(int32_t obj, int32_t targetNode, int32_t geoParam) {
    AOM_MOD_HOOK(SendCharaNodeParentSetMsg, obj, targetNode, geoParam);
    uint8_t* charClass = reinterpret_cast<uint8_t*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));  // 4009d6e4
    if (charClass == 0)
        return 0;  // 4009d70c
    // Low-4GB arena: msgBuf goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_msgBuf = ::kernel::ps2mem::createPartition(sizeof(uint8_t) * 0x60, 0x10);
    uint8_t* const msgBuf = reinterpret_cast<uint8_t*>(s_msgBuf);
    std::memset(msgBuf, 0, sizeof(uint8_t) * 0x60);
    reinterpret_cast<::manager::CharaObjMail*>(msgBuf)->type = ::manager::kCharaMailNodeParentSet;  // 4009d71c (v0 = 4)
    ::manager::SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(msgBuf), targetNode,
                                              geoParam,
                                              const_cast<float*>(::IdentityQuaternion),  // a3 = s4
                                              const_cast<float*>(::ZeroPoint));          // t0 = s3
    ::manager::ForceParentLayoutObj(obj, msgBuf);                                        // 4009d724
    ::manager::LayoutClass* layout =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // 4009d72c
    std::memcpy(layout->parentLocalPos, ::ZeroPoint, 16);                                          // 4009d734/40
    std::memcpy(layout->parentLocalQuat, ::IdentityQuaternion,
                16);  // 4009d744/48
    return 1;         // 4009d73c
}

// Exact port of getLocalAccelDispFlag (PREVIEW MANAGER 0x4024D280)
// UPGRADED: mods -- getLocalAccelDispFlag is hookable
inline uintptr_t getLocalAccelDispFlag() {
    AOM_MOD_HOOK(getLocalAccelDispFlag);
    return cell::manager::localAccelDispFlag;
}

// Exact port of CharaCtrlResetCtrlStatus (RETAIL MANAGER 0x40251458)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024CBB8 -- character class offsets
// UPGRADED: mods -- CharaCtrlResetCtrlStatus is hookable
inline void CharaCtrlResetCtrlStatus(void* objOrLayoutPtr) {
    AOM_MOD_HOOK(CharaCtrlResetCtrlStatus, objOrLayoutPtr);
    int32_t obj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(objOrLayoutPtr));

    // Try to get CharacterClass directly
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    // If not found, try via LayoutClass
    if (!charClass) {
        uint8_t* layoutClass =
            reinterpret_cast<uint8_t*>(GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
        ::manager::LayoutClass* const layoutClassObj =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(layoutClass));
        if (!layoutClass)
            return;

        // Check if geometry pointer object exists at layoutClass+0x124
        int32_t geoPtr = layoutClassObj->hasGeometryPointer;
        if (geoPtr == 0)
            return;

        // Get geometry object via GetGeometryPointerObject (layoutClass+0xc0)
        int32_t geoObj = ::manager::GetGeometryPointerObject(&layoutClassObj->geometryPointer);

        // Check if geometry type at geoObj+8 == 0x16
        uint8_t geoType = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(geoObj))->type;
        if (geoType != ::kernel::kScriptLwsOrientObj)
            return;

        // Get CharacterClass via geometry object
        charClass = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoObj)));
        if (!charClass)
            return;
    }

    constexpr uintptr_t CTRL_STATUS_GLOBAL = cell::manager::ctrlStatusDefault;
    constexpr int CTRL_STATUS_SIZE = 0x1f0;
    std::memcpy(&charClass->controlDef, reinterpret_cast<void*>(CTRL_STATUS_GLOBAL), CTRL_STATUS_SIZE);
}

// Exact port of CharaCtrlResetAllScriptCtrlStatus (RETAIL MANAGER 0x40251528)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024CC88 -- character class offsets
// UPGRADED: mods -- CharaCtrlResetAllScriptCtrlStatus is hookable
inline void CharaCtrlResetAllScriptCtrlStatus(void* objOrLayoutPtr) {
    AOM_MOD_HOOK(CharaCtrlResetAllScriptCtrlStatus, objOrLayoutPtr);
    int32_t obj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(objOrLayoutPtr));

    // Try to get CharacterClass directly
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    // If not found, try via LayoutClass
    if (!charClass) {
        uint8_t* layoutClass =
            reinterpret_cast<uint8_t*>(GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
        ::manager::LayoutClass* const layoutClassObj =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(layoutClass));
        if (!layoutClass)
            return;

        // Check if geometry pointer exists
        int32_t geoPtr = layoutClassObj->hasGeometryPointer;
        if (geoPtr == 0)
            return;

        // Get geometry object
        int32_t geoObj = ::manager::GetGeometryPointerObject(&layoutClassObj->geometryPointer);

        // Check if geometry type == 0x16
        uint8_t geoType = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(geoObj))->type;
        if (geoType != ::kernel::kScriptLwsOrientObj)
            return;

        // Get CharacterClass via geometry object
        charClass = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoObj)));
        if (!charClass)
            return;
    }

    // Clear all script control status (8 bytes)
    charClass->controlDef.scriptCtrlStatus = 0;
}

// Exact port of CharaCtrlSetScriptCtrlStatus (RETAIL MANAGER 0x402515A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024CD00 -- character class offsets
// UPGRADED: mods -- CharaCtrlSetScriptCtrlStatus is hookable
inline void CharaCtrlSetScriptCtrlStatus(void* objPtr, std::uint32_t key) {
    AOM_MOD_HOOK(CharaCtrlSetScriptCtrlStatus, objPtr, key);
    const uint32_t obj = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(objPtr));
    // The binary null-tests neither the layout class nor the geometry object (0x4009CD24..0x4009CD44).
    ::manager::CharacterClass* ccObj =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    uint8_t* cc = reinterpret_cast<uint8_t*>(ccObj);
    ::manager::CharacterClass* ccClass = reinterpret_cast<::manager::CharacterClass*>(cc);
    if (cc == nullptr) {
        ::manager::LayoutClass* lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        if (static_cast<uint32_t>(lc->hasGeometryPointer) != 0) {
            const uint32_t geo = static_cast<uint32_t>(::manager::GetGeometryPointerObject(&lc->geometryPointer));
            if (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(geo)->type == ::kernel::kScriptLwsOrientObj) {
                cc = reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(geo)));
                ccClass = reinterpret_cast<::manager::CharacterClass*>(cc);
                ccObj = ccClass;
            }
        }
    }
    if (cc == nullptr)
        return;
    uint64_t status;
    std::memcpy(&status, &ccObj->controlDef.scriptCtrlStatus, 8);
    status |= (1ULL << (key & 63));
    std::memcpy(&ccObj->controlDef.scriptCtrlStatus, &status, 8);
#ifdef AOM_DIAG_ROW37
    {
        static int sn = 0;
        if (sn++ < 40 && AOM_DBG_ON(DiagSchar)) {
            AOM_DBG_ERR("[ctrlstatus-set] obj=0x%08x cc=0x%08x key=%u -> status=0x%016llx\n", obj,
                        static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(cc)), key, (unsigned long long)status);
            std::fflush(stderr);
        }
    }
#endif
}

// Exact port of CharaCtrlResetScriptCtrlStatus (RETAIL MANAGER 0x40251638)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024CD98 -- character class offsets
// UPGRADED: mods -- CharaCtrlResetScriptCtrlStatus is hookable
inline void CharaCtrlResetScriptCtrlStatus(void* objPtr, std::uint32_t key) {
    AOM_MOD_HOOK(CharaCtrlResetScriptCtrlStatus, objPtr, key);
    const uint32_t obj = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(objPtr));
    // The binary null-tests neither the layout class nor the geometry object (0x4009CDBC..0x4009CDDC).
    ::manager::CharacterClass* cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (cc == nullptr) {
        ::manager::LayoutClass* lc = ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
        if (static_cast<uint32_t>(lc->hasGeometryPointer) != 0) {
            const uint32_t geo = static_cast<uint32_t>(::manager::GetGeometryPointerObject(&lc->geometryPointer));
            if (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(geo)->type == ::kernel::kScriptLwsOrientObj)
                cc = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(geo));
        }
    }
    if (cc == nullptr)
        return;
    uint64_t status;
    std::memcpy(&status, &cc->controlDef.scriptCtrlStatus, 8);
    status &= ~(1ULL << (key & 63));
    std::memcpy(&cc->controlDef.scriptCtrlStatus, &status, 8);
}

// Exact port of CharaCtrlResetPlayableCtrlStatus (RETAIL MANAGER 0x402516D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024CE30 -- character class offsets
// UPGRADED: mods -- CharaCtrlResetPlayableCtrlStatus is hookable
inline void CharaCtrlResetPlayableCtrlStatus(int32_t objOrLayoutPtr) {
    AOM_MOD_HOOK(CharaCtrlResetPlayableCtrlStatus, objOrLayoutPtr);
    // Try to get CharacterClass directly
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objOrLayoutPtr)));

    // If not found, try via LayoutClass
    if (!charClass) {
        uint8_t* layoutClass = reinterpret_cast<uint8_t*>(
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objOrLayoutPtr))));
        ::manager::LayoutClass* const layoutClassObj =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(layoutClass));
        if (!layoutClass)
            return;

        // Check if geometry pointer exists
        int32_t geoPtr = layoutClassObj->hasGeometryPointer;
        if (geoPtr == 0)
            return;

        // Get geometry object
        int32_t geoObj = ::manager::GetGeometryPointerObject(&layoutClassObj->geometryPointer);

        // Check if geometry type == 0x16
        uint8_t geoType = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(geoObj))->type;
        if (geoType != ::kernel::kScriptLwsOrientObj)
            return;

        // Get CharacterClass via geometry object
        charClass = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoObj)));
        if (!charClass)
            return;
    }

    // Copy 128 bytes from global to CharacterClass+2000
    constexpr uintptr_t PLAYABLE_STATUS_GLOBAL = cell::manager::playableCtrlStatusDefault;
    constexpr int STATUS_SIZE = 0x80;  // 128 bytes
    std::memcpy(&charClass->controlDef.stickLengthSq, reinterpret_cast<void*>(PLAYABLE_STATUS_GLOBAL), STATUS_SIZE);
}

// Exact port of CharaCtrlSetScriptCtrlStatusCallBack (RETAIL MANAGER 0x40251830)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024CF90 -- character class offsets
// UPGRADED: mods -- CharaCtrlSetScriptCtrlStatusCallBack is hookable
inline void CharaCtrlSetScriptCtrlStatusCallBack(int32_t objOrLayoutPtr, uint32_t p2, uint32_t p3, uint32_t p4,
                                                 uint32_t p5, uint32_t p6, uint32_t p7, uint32_t p8) {
    AOM_MOD_HOOK(CharaCtrlSetScriptCtrlStatusCallBack, objOrLayoutPtr, p2, p3, p4, p5, p6, p7, p8);
    // Try to get CharacterClass directly
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objOrLayoutPtr)));

    // If not found, try via LayoutClass
    if (!charClass) {
        uint8_t* layoutClass = reinterpret_cast<uint8_t*>(
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objOrLayoutPtr))));
        ::manager::LayoutClass* const layoutClassObj =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(layoutClass));
        if (!layoutClass)
            return;

        // Check if geometry pointer exists
        int32_t geoPtr = layoutClassObj->hasGeometryPointer;
        if (geoPtr == 0)
            return;

        // Get geometry object
        int32_t geoObj = ::manager::GetGeometryPointerObject(&layoutClassObj->geometryPointer);

        // Check if geometry type == 0x16
        uint8_t geoType = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(geoObj))->type;
        if (geoType != ::kernel::kScriptLwsOrientObj)
            return;

        // Get CharacterClass via geometry object
        charClass = ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoObj)));
        if (!charClass)
            return;
    }

    // Set callback parameters
    charClass->controlDef.scriptCtrlStatusCallBack.statusBit = p2;
    charClass->controlDef.scriptCtrlStatusCallBack.enterFunc = p3;
    charClass->controlDef.scriptCtrlStatusCallBack.enterArg = p4;
    charClass->controlDef.scriptCtrlStatusCallBack.leaveFunc = p5;
    charClass->controlDef.scriptCtrlStatusCallBack.leaveArg = p6;
    charClass->controlDef.scriptCtrlStatusCallBack.cancelFunc = p7;
    charClass->controlDef.scriptCtrlStatusCallBack.cancelArg = p8;
}

// Exact port of resetOutsideScriptCtrlStatus (RETAIL MANAGER 0x40251B40)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024D2A0 -- character class offsets
// UPGRADED: mods -- resetOutsideScriptCtrlStatus is hookable
inline void resetOutsideScriptCtrlStatus(int32_t charClassRaw) {
    AOM_MOD_HOOK(resetOutsideScriptCtrlStatus, charClassRaw);
    ::manager::CharacterClass* const charClass =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(charClassRaw));
    charClass->controlDef.outsideScriptCtrlStatus = 0;
}

// Exact port of checkScriptControlDef (PREVIEW MANAGER 0x4024d2b8):
// UPGRADED: mods -- checkScriptControlDef is hookable
inline int checkScriptControlDef(uint64_t padState, int32_t controlDef, int defaultVal) {
    AOM_MOD_HOOK(checkScriptControlDef, padState, controlDef, defaultVal);
    if (controlDef == 0)
        return defaultVal;
    int bit = static_cast<int>(
        ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(static_cast<std::uint32_t>(controlDef))->statusBit);
    int mode = static_cast<int>(
        ::kernel::ps2mem::ps2ptr<::gamecore::ScriptCtrlDef>(static_cast<std::uint32_t>(controlDef))->statusBitMode);
    uint64_t mask = padState & (1ULL << bit);
    if (mode == ::gamecore::kScrCtrlStatusProhibit) {
        return (mask == 0) ? defaultVal : 0;
    }
    // Every mode but 2 falls into the mode-1 tail (0x4024d2ec `daddu v0,a3,zero` / `movz v0,a2,a0`).
    return (mask != 0) ? 1 : defaultVal;
}

// Exact port of CheckParentCharOrLwsOrient (RETAIL MANAGER 0x40251960)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024D0C0 -- LWS class tail +0xE0
// UPGRADED: mods -- CheckParentCharOrLwsOrient is hookable
inline bool CheckParentCharOrLwsOrient(int32_t scrLwsObj, int32_t obj) {
    AOM_MOD_HOOK(CheckParentCharOrLwsOrient, scrLwsObj, obj);
    uint8_t* layoutClass = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    ::manager::LayoutClass* const layoutClassObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(layoutClass));
    if (!layoutClass || layoutClassObj->hasGeometryPointer == 0) {
        return false;
    }

    ::manager::ScriptLwsOriClass* scrLwsClass =
        GetScrLwsOriClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scrLwsObj)));
    int32_t parentObj = ::manager::GetGeometryPointerObject(&layoutClassObj->geometryPointer);

    if (scrLwsClass == nullptr) {
        return parentObj == scrLwsObj;
    }

    uint8_t* parentLayoutClass = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parentObj))));
    uint8_t* entryPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(scrLwsClass->nodeTrsArray));
    int32_t* counterStruct = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<uint32_t>(scrLwsClass->definfo));
    int32_t count = reinterpret_cast<::manager::ScriptLwsOrientDefinfo*>(counterStruct)->nodeCount;

    if (count <= 0)
        return false;

    for (int32_t i = 0; i < count; i++) {
        int32_t entry = *reinterpret_cast<int32_t*>(entryPtr);
        if (entry != 0) {
            if (entry + 0x20 == static_cast<int32_t>(reinterpret_cast<uintptr_t>(parentLayoutClass))) {
                return true;
            }
        }
        entryPtr += 0x50;
    }

    return false;
}

}  // namespace manager

#include "character_class.h"
#include "../motion/motion_includes.h"
// === end transitional wrapper ===
