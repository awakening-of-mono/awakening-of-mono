#pragma once

#include <cstdint>

namespace gamecore {

struct StatusManager {
    int32_t currentStatus;   // +0x00
    int32_t prevStatus;      // +0x04
    int32_t prevPrevStatus;  // +0x08
    float continueTime;      // +0x0c
};

// Exact port of GAMEUTIL_reset_status_manager (PREVIEW GAMECORE 0x40109C70)
// UPGRADED: mods -- GAMEUTIL_reset_status_manager is hookable
inline void GAMEUTIL_reset_status_manager(StatusManager& sm, int32_t initialStatus) {
    AOM_MOD_HOOK(GAMEUTIL_reset_status_manager, sm, initialStatus);
    sm.currentStatus = initialStatus;
    sm.prevStatus = initialStatus;
    sm.prevPrevStatus = initialStatus;
    sm.continueTime = 0;
}

// Exact port of GAMEUTIL_doit_status_manager (PREVIEW GAMECORE 0x40109C88)
// UPGRADED: mods -- GAMEUTIL_doit_status_manager is hookable
inline void GAMEUTIL_doit_status_manager(float dt, StatusManager& sm, int32_t newStatus, int forceReset) {
    AOM_MOD_HOOK(GAMEUTIL_doit_status_manager, dt, sm, newStatus, forceReset);
    if (forceReset == 1) {
        sm.currentStatus = newStatus;
        sm.prevStatus = newStatus;
        sm.prevPrevStatus = newStatus;
        sm.continueTime = 0;
        return;
    }
    int32_t oldStatus = sm.currentStatus;
    if (oldStatus == newStatus) {
        sm.continueTime += dt;
    } else {
        sm.continueTime = 0;
        sm.prevPrevStatus = oldStatus;
    }
    sm.currentStatus = newStatus;
    sm.prevStatus = oldStatus;
}

// Exact port of GAMEUTIL_is_status_change_status_manager (PREVIEW GAMECORE 0x40109CD0)
// UPGRADED: mods -- isStatusChange is hookable
//   return *(float*)(sm + 0x0c) <= 0.0;
// Returns true when status just changed (continueTime is 0 or negative).
inline bool isStatusChange(const StatusManager& sm) {
    AOM_MOD_HOOK(isStatusChange, sm);
    return sm.continueTime <= 0.0f;
}

// Exact port of GAMEUTIL_get_status_continue_time_status_manager (PREVIEW GAMECORE 0x40109CF0)
// UPGRADED: mods -- GAMEUTIL_get_status_continue_time_status_manager is hookable
//   return *(sm + 0x0c);
inline float GAMEUTIL_get_status_continue_time_status_manager(const StatusManager& sm) {
    AOM_MOD_HOOK(GAMEUTIL_get_status_continue_time_status_manager, sm);
    return sm.continueTime;
}

// Exact port of GAMEUTIL_reset_status_continue_time_status_manager (RETAIL GAMECORE 0x4010a760).
// UPGRADED: mods -- GAMEUTIL_reset_status_continue_time_status_manager is hookable
inline void GAMEUTIL_reset_status_continue_time_status_manager(StatusManager& sm) {
    AOM_MOD_HOOK(GAMEUTIL_reset_status_continue_time_status_manager, sm);
    sm.continueTime = 0;
}

// Exact port of GAMEUTIL_get_cur_status_status_manager (PREVIEW GAMECORE 0x40109CF8)
// UPGRADED: mods -- getCurStatus is hookable
//   return *sm;
inline int32_t getCurStatus(const StatusManager& sm) {
    AOM_MOD_HOOK(getCurStatus, sm);
    return sm.currentStatus;
}

// Exact port of GAMEUTIL_get_pre_status_status_manager (PREVIEW GAMECORE 0x40109D00)
// UPGRADED: mods -- GAMEUTIL_get_pre_status_status_manager is hookable
//   return *(sm + 4);
inline int32_t GAMEUTIL_get_pre_status_status_manager(const StatusManager& sm) {
    AOM_MOD_HOOK(GAMEUTIL_get_pre_status_status_manager, sm);
    return sm.prevStatus;
}

// Exact port of GAMEUTIL_get_pre_changed_status_status_manager (PREVIEW GAMECORE 0x40109D08)
// UPGRADED: mods -- GAMEUTIL_get_pre_changed_status_status_manager is hookable
//   return *(sm + 8);
inline int32_t GAMEUTIL_get_pre_changed_status_status_manager(const StatusManager& sm) {
    AOM_MOD_HOOK(GAMEUTIL_get_pre_changed_status_status_manager, sm);
    return sm.prevPrevStatus;
}

}  // namespace gamecore
