#include "../../manager/geometry/geometry_pointer_struct.h"
#include "../../debug/debug_hooks_backend.h"
#include <cstdint>
#include <cstdio>
#include "../../manager/character/character_class_struct.h"

// Host glue split out of gamecore/character/debug_control.cpp: the manager::ccp_* forwarders that
// processCharaCtrlMailAndMotion calls.

// Layer-1 adapter symbols (defined in charactrl_wire_adapters.h, emitted in main.cpp's TU).
extern "C" {
void aomcc_ResetCharacterClassMailRelationalTriggerFlags(float lockDelta, uint8_t* cc);
void aomcc_CheckLetter(int32_t obj, int32_t letterPtr);
void aomcc_iosPadGetXZInputL(float* out, const void* padData);
void aomcc_GetDifferencialQuaternionWithNoRegularize(void* out, const void* a1, const void* a2, const void* a3);
void aomcc_GetMainAnimation(int32_t obj, float dt);
void aomcc_GetSubAnimation(int32_t obj, float dt);
void aomcc_ResetCharacterClassCtrlRelationInfos(uint8_t* charClass);
void aomcc_computeSecureParentLinkInfo(uint8_t* output, uint8_t* charClass, const float* param3);
}

#include "../../manager/character/charactrl_proc.h"

#include "../../manager/character/charactrl_enqueue.h"

#include "../../gamecore/character/sub_animation_slots.h"

#include "../../gamecore/character/recv_charaobj_mail.h"

// The faithful collisionSubtaskDispatch body lives in its own isolated TU
// (link/bridges/collision_subtask_wire.cpp).
namespace gamecore {
namespace collision_subtask_wire {
void ccp_collisionSubtaskDispatchTraced(int32_t ownerObj, uint8_t* charClass, int32_t collData, void* data,
                                        uint8_t flag);
}
}

namespace manager {

void ccp_ResetCharacterClassMailRelationalTriggerFlags(float lockDelta, uint8_t* cc) {
    aomcc_ResetCharacterClassMailRelationalTriggerFlags(lockDelta, cc);
}
void ccp_CheckLetter(int32_t obj, int32_t letterPtr) {
    aomcc_CheckLetter(obj, letterPtr);
}
void ccp_iosPadGetXZInputL(float* out, const void* padData) {
    aomcc_iosPadGetXZInputL(out, padData);
}
void ccp_GetDifferencialQuaternionWithNoRegularize(void* out, const void* a1, const void* a2, const void* a3) {
    aomcc_GetDifferencialQuaternionWithNoRegularize(out, a1, a2, a3);
}
void ccp_GetMainAnimation(int32_t obj, float dt) {
    aomcc_GetMainAnimation(obj, dt);
}
// LEG-9 GAP-c: route to the faithful drain (sub_animation_slots.h).  The temp [drain-probe]
// in aomcc_GetSubAnimation still fires (AOM_DIAG_SCHAR) for the speed/reqCount observation.
void ccp_GetSubAnimation(int32_t obj, float dt) {
    aomcc_GetSubAnimation(obj, dt);                       // diag probe (no-op body otherwise)
    ::gamecore::subanim_drain::GetSubAnimation(obj, dt);  // the real drain
}
void ccp_ResetCharacterClassCtrlRelationInfos(uint8_t* charClass) {
    aomcc_ResetCharacterClassCtrlRelationInfos(charClass);
}

// UN-BANKED: route to the faithful RecvCharacterObjMail.
// It drains the character-class mailbox (cc+0xff8) and dispatches each 0x60-byte
// sub-message by type (msg+0x50); type 3 = SetCharacterClassMotionNormalSyncMode.
void ccp_RecvCharacterObjMail(int32_t obj) {
    ::RecvCharacterObjMail(obj);
}
void ccp_computeSecureParentLinkInfo(uint8_t* output, uint8_t* charClass, const float* param3) {
    aomcc_computeSecureParentLinkInfo(output, charClass, param3);
}
void ccp_requestChildConditionAdditionMotions(int32_t p1, uint8_t* cc, int32_t p3, void* data, uint8_t flag) {
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    (void)p3;
    ::manager::requestChildConditionAdditionMotions(p1, cc, static_cast<int32_t>(reinterpret_cast<intptr_t>(data)),
                                                    flag);
    if (AOM_DBG_ON(DiagSchar)) {
        static int s_calls = 0;
        if (s_calls++ < 4)
            std::fprintf(stderr,
                         "[controltarget] ENQUEUE FUN_4024a730 RAN obj(cc)=0x%08x "
                         "controlMode=0x%08x flag=%d (un-banked)\n",
                         static_cast<unsigned>(reinterpret_cast<uintptr_t>(cc)),
                         static_cast<unsigned>(ccObj->controlMode), static_cast<int>(flag));
    }
}
void ccp_collisionSubtaskDispatch(int32_t ownerObj, uint8_t* charClass, int32_t collData, void* data, uint8_t flag) {
    ::gamecore::collision_subtask_wire::ccp_collisionSubtaskDispatchTraced(ownerObj, charClass, collData, data, flag);
    if (AOM_DBG_ON(DiagSchar)) {
        static int s_calls = 0;
        if (s_calls++ < 4) {
            uint32_t cc = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(charClass));
            ::manager::CharacterClass* const ccObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(cc);
            std::fprintf(stderr,
                         "[controltarget] FUN_4024ae40 RAN (un-banked) obj=0x%08x cc=0x%08x "
                         "flag=%d controlMode=0x%08x scriptCtrlStatusCallBack=0x%08x stagedButtonCallBackFlag=0x%08x\n",
                         static_cast<unsigned>(ownerObj), cc, static_cast<int>(flag),
                         static_cast<unsigned>(ccObj->controlMode),
                         static_cast<unsigned>(ccObj->controlDef.scriptCtrlStatusCallBack.statusBit),
                         static_cast<unsigned>(ccObj->stagedScriptControlButton.statusBit));
        }
    }
}

}  // namespace manager

// Online co-op: starts `motion` in place `at` of what the colossus's body adds to its motion, as startNewSubAnimSlot does
// for a free one (link/bridges/net_colossus.h).
// Name invented: not in the binary
void aom_netStartAddedMotion(std::int32_t obj, std::int32_t at, std::int32_t motion, float dt) {
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(obj)))));
    ::gamecore::subanim_drain::advanceSubAnimDrain(dt, obj, cc, at, motion);
    ::manager::AdditionMotion* const place =
        ::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(static_cast<std::uint32_t>(cc->additionMotions)) + at;
    place->blendLength = 0.0f;
    place->blendRatio = 1.0f;
}
