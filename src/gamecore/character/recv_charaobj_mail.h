#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/chara_obj_mail_struct.h"

// ----------------------------------------------------------------------------
// Layer-1 leaf adapters (defined in link/bridges/charactrl_wire_adapters.h, emitted in main.cpp's TU).
// ----------------------------------------------------------------------------
extern "C" {
int32_t aomcc_DeleteTwoWayLink(int32_t nodeAddr);                                   // 0x402c1328
int32_t aomcc_AddTwoWayLinkNext(int32_t headAddr, int32_t nodeAddr);                // 0x402c1300
int32_t aomcc_RecvSubMsg(int32_t queue, void* buf, int32_t size);                   // 0x4001bb60 (host-equiv)
void aomcc_SetCharacterClassMotionAddSyncMode(uint8_t* charClass, uint8_t* param);  // 0x402426d8
}

namespace manager {
void ChangeCharacterObjControlTarget(int32_t obj, int32_t target);  // 0x4024C738
void ChangeCharacterObjControlledTarget(int32_t obj, int32_t target, uint8_t* geoPtr,
                                        int32_t flag);  // 0x4024C760
void ForceParentLayoutObj(int32_t obj, void* geoPtr);   // 0x4026F7D0
}

namespace manager {

// Exact port of SetCharacterClassMotionNormalSyncMode (RETAIL MANAGER 0x40246AF8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242648 -- character class offsets; the mode is a byte and retail adds the byte n_D91 (the target's p_FA0 byte)
// UPGRADED: mods -- SetCharacterClassMotionNormalSyncMode is hookable
inline void SetCharacterClassMotionNormalSyncMode(uint8_t* charClassRaw, uint8_t* syncTarget) {
    AOM_MOD_HOOK(SetCharacterClassMotionNormalSyncMode, charClassRaw, syncTarget);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    if (charClass->syncPartner != 0) {
        aomcc_DeleteTwoWayLink(static_cast<int32_t>(reinterpret_cast<uintptr_t>(charClass->syncPartnerLink)));
        charClass->syncMode = 0;
        charClass->syncPartner = 0;
        charClass->syncPartnerDemoMotionMode = 0;
    }
    uint8_t type = syncTarget[8];
    ::manager::CharacterClass* listSrc = reinterpret_cast<::manager::CharacterClass*>(
        (type == 9 || type == 22) ? (reinterpret_cast<uintptr_t>(syncTarget) + 0x90) : 0u);
    aomcc_AddTwoWayLinkNext(static_cast<int32_t>(reinterpret_cast<uintptr_t>(&listSrc->syncModeLinks)),
                            static_cast<int32_t>(reinterpret_cast<uintptr_t>(charClass->syncPartnerLink)));
    charClass->syncMode = 1;
    charClass->syncPartner = static_cast<int32_t>(reinterpret_cast<uintptr_t>(syncTarget));
    if (syncTarget != nullptr) {
        const uint8_t t = syncTarget[8];
        const uintptr_t tc = (t == 9 || t == 22) ? (reinterpret_cast<uintptr_t>(syncTarget) + 0x90) : 0u;
        charClass->syncPartnerDemoMotionMode = *::kernel::ps2mem::ps2ptr<uint8_t>(
            tc + static_cast<int>(offsetof(::manager::CharacterClass, demoMotionMode)));
    } else {
        charClass->syncPartnerDemoMotionMode = 0;
    }
}

}  // namespace manager

// Exact port of RecvCharacterObjMail (RETAIL MANAGER 0x40251BC8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024D328 -- character class offsets
// UPGRADED: mods -- RecvCharacterObjMail is hookable
extern "C" inline void RecvCharacterObjMail(int32_t obj) {
    AOM_MOD_HOOK(RecvCharacterObjMail, obj);
    uint8_t* charClass = ::kernel::ps2mem::ps2ptr<uint8_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    int32_t mailbox =
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&charClassObj->mailQueue)));
    // Low-4GB arena: case 4 hands msg to GetGeometryPointerObject as a 4-byte word.
    static thread_local const std::uintptr_t s_msg = ::kernel::ps2mem::createPartition(0x60, 0x10);
    uint8_t* const msg = reinterpret_cast<uint8_t*>(s_msg);
    const ::manager::CharaObjMail* const mail = reinterpret_cast<const ::manager::CharaObjMail*>(msg);

    while (aomcc_RecvSubMsg(mailbox, msg, 0x60) != 0) {
        int32_t type = mail->type;
        if (static_cast<uint32_t>(type) >= 6)
            continue;  // sltiu v1,6 gate
        switch (type) {
        case ::manager::kCharaMailNone:  // no-op
            break;
        case ::manager::kCharaMailControlChange:
            ::manager::ChangeCharacterObjControlTarget(obj, mail->target);
            break;
        case ::manager::kCharaMailControlledChange:
            ::manager::ChangeCharacterObjControlledTarget(obj, mail->controller, msg, mail->controllerPrevMode);
            break;
        case ::manager::kCharaMailMotionSyncStart:
            manager::SetCharacterClassMotionNormalSyncMode(
                charClass, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(mail->target)));
            break;
        case ::manager::kCharaMailNodeParentSet:
            ::manager::ForceParentLayoutObj(obj, msg);
            {
                ::manager::LayoutClass* lc =
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
                std::memcpy(lc->parentLocalPos, ::ZeroPoint, 16);  // ZeroPoint
                std::memcpy(lc->parentLocalQuat, ::IdentityQuaternion,
                            16);  // IdentityQuaternion
            }
            break;
        case ::manager::kCharaMailAddMotionSyncStart:
            aomcc_SetCharacterClassMotionAddSyncMode(
                charClass, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(mail->target)));
            break;
        default:
            break;
        }
    }
}
