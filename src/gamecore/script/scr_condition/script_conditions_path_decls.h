#pragma once
#include "script_conditions_decls.h"

extern uint32_t changedAPIndex(void* charaObj, void* scrWork);
extern int32_t changedGPIndex(void* obj, void* scrDataCtrlWork, uint32_t targetObj);

namespace gamecore {

// --- SCR Character state setters ---

// --- Yamori B (colossus VIII, Kuromori) damage check conditions ---

// --- SCRFunc boss field operations ---

// --- More SCRFunc field setters ---

// --- Path/Action Point (AP) Conditions ---
// AP = action point, used for boss movement paths and state transitions.

extern int32_t getPathExFinish(void* scrDataCtrlWork, int32_t which);
extern int getDPGroupID(void* selfObj, void* dpRelateRef);
extern uint32_t changedDPGroupID(const void* selfObj, const void* scrWork, uint32_t groupID, uint32_t mask);

extern uint64_t nico_GetCharacterAttackedGPAttr(void* charaObj, uint64_t attrMask);
extern void SCRGetTargetPosXZDirOnMyCtrlGeo(float* out, uint64_t charObj, const float* pos);
inline uint64_t SCRGetFirstObj(uint32_t listAddr);
extern int DldSysUndefSymbol;
}  // namespace gamecore
