#pragma once

#include <cstdint>

namespace gamecore {

namespace player_addmotion {

// MANAGER addresses (base 0x40200000)
constexpr uint32_t kSendCharaAddMotionSyncStartMsg = ::kernel::name_registry::handleOf(
    ::kernel::name_registry::fn::manager::SendCharaAddMotionSyncStartMsg);  // export (riding sync only)
constexpr uint32_t kRequestCharacterClassAdditionMotionChange = ::kernel::name_registry::handleOf(
    ::kernel::name_registry::fn::manager::RequestCharacterClassAdditionMotionChange);  // enqueue geoPtr
constexpr uint32_t kGetSubAnimation =
    ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::GetSubAnimation);  // drain cc+0x304
constexpr uint32_t kCharaCtrlAIControl =
    ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::CharaCtrlAIControl);
constexpr uint32_t kRecvCharacterObjMail =
    ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::RecvCharacterObjMail);
constexpr uint32_t kEnableCharacterObjAdditionMotion = ::kernel::name_registry::handleOf(
    ::kernel::name_registry::fn::manager::EnableCharacterObjAdditionMotion);  // sets cc+0x51B
constexpr uint32_t kAddOptionNodeSubGeometries = ::kernel::name_registry::handleOf(
    ::kernel::name_registry::fn::manager::AddCharacterClassOptionNodeSubGeometries);  // per-frame draw
constexpr uint32_t kGetCharacterClassOptionNodeGeo = ::kernel::name_registry::handleOf(
    ::kernel::name_registry::fn::manager::GetCharacterClassOptionNodeGeo);  // option-node reader (ported)
constexpr uint32_t kInitCharacterObj = ::kernel::name_registry::handleOf(
    ::kernel::name_registry::fn::manager::InitCharacterObj);  // binds cc+0x1014 from initParam+0x100
constexpr uint32_t kSetCharacterObjControlCallBackFunc_REAL = ::kernel::name_registry::handleOf(
    ::kernel::name_registry::fn::manager::SetCharacterObjControlCallBackFunc);  // the fn the in-tree misport really is

// charClass field offsets (cc = charObj + 0x90 for obj type 9 / 22)
constexpr uint32_t kCC_optNodeBaseArr = 0x01C0;   // option-node array base (stride 0x40 by node id)
constexpr uint32_t kCC_optNodeGeoTable = 0x02E0;  // stride 0x10 by node id
constexpr uint32_t kCC_optNodePosTable = 0x02E8;
constexpr uint32_t kCC_optNodeQuatTable = 0x02EC;
constexpr uint32_t kCC_subAnimReqQueue = 0x0304;   // request ring (holds resolved geo ptrs)
constexpr uint32_t kCC_subAnimWorkArray = 0x0308;  // 12 slots, stride 0x80; slot+0x44 status, slot+0x04 subRef
constexpr uint32_t kCC_optCnt = 0x03EC;            // = 12 for player; req queue / slot capacity
constexpr uint32_t kCC_optComputedFlag = 0x0520;   // byte
constexpr uint32_t kCC_addMotionGate = 0x051B;     // byte; 1 = sub-geom pass runs (EnableCharacterObjAdditionMotion)
constexpr uint32_t kCC_reqCount = 0x0BE4;          // (s8) request count; GetSubAnimation resets to 0
constexpr uint32_t kCC_subResList = 0x1014;        // option-node resource list  (<- initParam+0x100)
constexpr uint32_t kCC_mailQueue = 0x0FF8;         // SendCharaAddMotionSyncStartMsg posts type-5 mail here

// init-param (resource descriptor) fields copied into the charClass by InitCharacterObj
constexpr uint32_t kInitParam_subResList = 0x0100;  // -> cc+0x1014

// SendCharaAddMotionSyncStartMsg mail layout (96 bytes, _isysSendSubMsg)
constexpr uint32_t kMail_payloadWord0 = 0x00;  // msgPayload pointer
constexpr uint32_t kMail_typeWord = 0x50;      // = 5
constexpr uint32_t kMail_size = 0x60;          // 96

constexpr uint32_t kPackedRef_nodeIdShift = 18;
constexpr uint32_t kPackedRef_nodeIdMask = 0x0FFF;
constexpr uint32_t kPackedRef_baseMask = ::kernel::ps2mem::kBackRefOffsetMask;

}  // namespace player_addmotion
}  // namespace gamecore
