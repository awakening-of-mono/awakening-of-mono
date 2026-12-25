#pragma once

#include "../nico/nico_common_decls.h"
#include "../../kernel/isys/xff_import_backend.h"

namespace gamecore {

// Exact port of optionMenuParamSetLoadData (RETAIL GAMECORE 0x401709D0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40166820 -- camera 18..22, ten button words, setAspect and the key setters
// UPGRADED: mods -- optionMenuParamSetLoadData is hookable
inline void optionMenuParamSetLoadData() {
    AOM_MOD_HOOK(optionMenuParamSetLoadData);
    using ::kernel::ps2mem::ps2ptr;
    *reinterpret_cast<int32_t*>(::manager::getBrightness()) = _optionWorkChk(1);
    ::kernel::getScreenOffsetX() = _optionWorkChk(4);
    ::kernel::getScreenOffsetY() = _optionWorkChk(5);
    ::setAspect();
    ::kernel::iosGsChangeScreenOffset();
    ::kernel::setSoundMode(_optionWorkChk(3));
    *reinterpret_cast<int32_t*>(getFreeModeRevControlUD()) = _optionWorkChk(18);
    *reinterpret_cast<int32_t*>(getFreeModeRevControlLR()) = _optionWorkChk(19);
    *reinterpret_cast<int32_t*>(getFreeModeRevAngleVelRatio()) = _optionWorkChk(20);
    *reinterpret_cast<int32_t*>(getSightOnRevCntrlUD()) = _optionWorkChk(21);
    *reinterpret_cast<int32_t*>(getSightOnRevCntrlLR()) = _optionWorkChk(22);
    gcGlobal()->playerControlButtonContext[6] = _optionWorkChk(7);
    gcGlobal()->playerControlButtonContext[2] = _optionWorkChk(8);
    gcGlobal()->playerControlButtonContext[4] = _optionWorkChk(9);
    gcGlobal()->playerControlButtonContext[3] = _optionWorkChk(10);
    gcGlobal()->playerControlButtonContext[5] = _optionWorkChk(11);
    gcGlobal()->playerControlButtonContext[7] = _optionWorkChk(12);
    gcGlobal()->playerControlButtonContext[8] = _optionWorkChk(13);
    gcGlobal()->playerControlButtonContext[9] = _optionWorkChk(14);
    gcGlobal()->playerControlButtonContext[0] = _optionWorkChk(15);
    gcGlobal()->playerControlButtonContext[1] = _optionWorkChk(16);
    ::setZoomKey(static_cast<std::uint32_t>(_optionWorkChk(13)));
    ::setInterestKey(_optionWorkChk(14));
    ::setBossInterestKey(_optionWorkChk(12));
}

}  // namespace gamecore
