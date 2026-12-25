#include "character_class_struct.h"
// Exact port of ForceAcceptMotionControlChange (RETAIL MANAGER 0x40251AF0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024D250 -- character class offsets
inline void forceAcceptMotionControlChange(::manager::CharacterClass* charClass, int32_t newCtrl) {
    int32_t current;
    std::memcpy(&current, &charClass->controlMode, sizeof(int32_t));
    if (current != newCtrl) {
        std::memcpy(&charClass->prevControlMode, &current, sizeof(int32_t));
        std::memcpy(&charClass->controlMode, &newCtrl, sizeof(int32_t));
    }
}
