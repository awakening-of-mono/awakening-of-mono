#pragma once
#include "../../manager/character/script_class_header_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"

#include <cstdint>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../script/scr_data_ctrl_work_struct.h"
#include "worm/worm_move_data_struct.h"

// Targets of the two address-spelled aliases retired below.  Namespace scope, not block
// scope: a block-scope extern is a different entity from the inline definition and does not
// bind to it.
namespace manager {
uint8_t* GetScriptClass(uint8_t* obj);     // preview 0x4027FB00 / retail 0x40287D10
uint8_t* getPointData(uint8_t*, int32_t);  // preview 0x402E3C80 / retail 0x402F0D68
}  // namespace manager

namespace gamecore {

extern SCRDataCtrlWork* getSCRDataCtrlWork(void* obj);
inline uint32_t setAttainSpeedWormCtrlWork(float attainSpeed, intptr_t wormWorkAddr);
inline void setAcceleParamWormCtrlWork(float param1, float param2, intptr_t work);

// Exact port of SCRFuncSetAcceleParamWormCtrlParam (RETAIL GAMECORE 0x40219230)
// UPGRADED: mods -- SCRFuncSetAcceleParamWormCtrlParam is hookable
inline void SCRFuncSetAcceleParamWormCtrlParam(void* obj, float param1, float param2, float param3) {
    AOM_MOD_HOOK(SCRFuncSetAcceleParamWormCtrlParam, obj, param1, param2, param3);
    ::gamecore::SCRDataCtrlWork* nargaWork = ::gamecore::getSCRDataCtrlWork(obj);
    void* workPtr = nargaWork->moveCtrlWork;

    int mode = nargaWork->ctrlType;

    if (mode == 3) {
        ::gamecore::setAttainSpeedWormCtrlWork(param1, reinterpret_cast<std::intptr_t>(workPtr));  // 40219270
        ::gamecore::setAcceleParamWormCtrlWork(param2, param3, reinterpret_cast<std::intptr_t>(workPtr));
    }
}

// Exact port of SCRFuncResetAcceleParamWormCtrlParam (RETAIL GAMECORE 0x402192C0)
// UPGRADED: mods -- SCRFuncResetAcceleParamWormCtrlParam is hookable
inline void SCRFuncResetAcceleParamWormCtrlParam(void* obj) {
    AOM_MOD_HOOK(SCRFuncResetAcceleParamWormCtrlParam, obj);
    ::gamecore::SCRDataCtrlWork* nargaWork = ::gamecore::getSCRDataCtrlWork(obj);
    void* workPtr = nargaWork->moveCtrlWork;

    int mode = nargaWork->ctrlType;

    if (mode != 3) {
        return;
    }

    // Get player object and extract params
    void* playerObj = reinterpret_cast<std::uint8_t*>(::manager::GetScriptClass(reinterpret_cast<uint8_t*>(obj)));
    // 402192f8 `lw a1,68(v0)` -- 4 bytes, not a host-width pointer load.
    void* someData = reinterpret_cast<void*>(
        static_cast<uintptr_t>(reinterpret_cast<::manager::ScriptClassHeader*>(playerObj)->moveCtrlParamRef));

    // Navigate linked structure (PS2 pointer chain)
    uint32_t ptr = *reinterpret_cast<uint32_t*>(someData);         // 40219308 lw
    uint32_t offset = ptr & ::kernel::ps2mem::kBackRefOffsetMask;  // 40219310 and
    void* target = nullptr;                                        // 4021930c a2=0

    if (offset != 0) {  // 40219314 beq
        // 40219318 `subu a1,a1,v0` runs in the (plain, always-executed) delay slot;
        // 4021931c `lw a2,0(a1)` is again a 4-byte load.
        uint8_t* linked = reinterpret_cast<uint8_t*>(someData) - offset;
        target = reinterpret_cast<void*>(static_cast<uintptr_t>(*reinterpret_cast<uint32_t*>(linked)));
    }

    // Get params from target structure if valid
    void* paramSrc = nullptr;  // a3 = 0
    if (target != nullptr) {   // 40219320 beq
        // 40219328 `lw v1,20628(v0)` reads the WORD AT DldSysUndefSymbol (reloc-named), which
        // this tree spells DldSysUndefSymbol -- NOT the address of an invented global.
        extern std::int32_t DldSysUndefSymbol;
        if (reinterpret_cast<uintptr_t>(target) !=
            static_cast<uintptr_t>(static_cast<uint32_t>(DldSysUndefSymbol))) {  // 4021932c bnel
            // 40219330 `lw a3,16(a2)` -- a LOAD through target+0x10, in the branch-likely
            // delay slot, so it happens only on the mismatch arm.
            paramSrc = reinterpret_cast<void*>(
                static_cast<uintptr_t>(reinterpret_cast<::kernel::SheetHeader*>(target)->dataAdrs));
        }
    }

    const ::gamecore::WormMoveData* const src = ::kernel::ps2mem::ps2ptr<::gamecore::WormMoveData>(
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(paramSrc)));
    float param2 = src->accel2;
    float param3 = src->accel1;

    ::gamecore::setAcceleParamWormCtrlWork(param3, param2, reinterpret_cast<std::intptr_t>(workPtr));
}

}  // namespace gamecore
