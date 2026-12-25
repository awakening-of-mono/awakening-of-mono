#pragma once

#include <cstdint>
#include "../ai/ai_util/animal_work_struct.h"

// Forward declarations for external dependencies

// Exact port of dispatchStateByTriggerConstant (RETAIL GAMECORE 0x401A9C50)
// Name invented: not in the binary
// UPGRADED: mods -- dispatchStateByTriggerConstant is hookable
inline void dispatchStateByTriggerConstant(void* obj) {
    AOM_MOD_HOOK(dispatchStateByTriggerConstant, obj);
    ::gamecore::KiteMinoWork* o = reinterpret_cast<::gamecore::KiteMinoWork*>(obj);

    ::kernel::isysGetThisSubThread();  // KERNEL 0x4001c5d8 reads no argument register

    int32_t state = o->prevRequestState;
    o->stateAccepted = 0;

    if (state < 7) {
        int32_t ctrlMode = o->controlMode;
        int32_t target = 0;
        int32_t field_25c_val = 0;
        bool valid = false;

        switch (state) {
        case ::gamecore::kMinoKiteStateWait:
            if (ctrlMode == ::gamecore::kMinoKiteCtrlDefault) {
                field_25c_val = ::gamecore::kMinoKiteStateWait;
                valid = true;
            }
            break;
        case ::gamecore::kMinoKiteStateTakeoff:
            if (ctrlMode == ::gamecore::kMinoKiteCtrlTakeoff) {
                field_25c_val = ::gamecore::kMinoKiteStateTakeoff;
                valid = true;
            }
            break;
        case ::gamecore::kMinoKiteStateFly:
            if (ctrlMode == ::gamecore::kMinoKiteCtrlFly) {
                field_25c_val = ::gamecore::kMinoKiteStateFly;
                valid = true;
            }
            break;
        case ::gamecore::kMinoKiteStateSurf:
            if (ctrlMode == ::gamecore::kMinoKiteCtrlSurfing) {
                field_25c_val = ::gamecore::kMinoKiteStateSurf;
                valid = true;
            }
            break;
        case ::gamecore::kMinoKiteStateRise:
            if (ctrlMode == ::gamecore::kMinoKiteCtrlSurfing) {
                field_25c_val = ::gamecore::kMinoKiteStateRise;
                valid = true;
            }
            break;
        case ::gamecore::kMinoKiteStateBossDeath:
            if (ctrlMode == ::gamecore::kMinoKiteCtrlFly) {
                field_25c_val = ::gamecore::kMinoKiteStateBossDeath;
                valid = true;
            }
            break;
        case ::gamecore::kMinoKiteStateBossDeathArrived:
            if (ctrlMode == ::gamecore::kMinoKiteCtrlFly) {
                field_25c_val = ::gamecore::kMinoKiteStateBossDeathArrived;
                valid = true;
            }
            break;
        }

        if (valid) {
            o->stateAccepted = 1;
            o->state = field_25c_val;
        }
    }
}
