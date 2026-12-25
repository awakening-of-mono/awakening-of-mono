#pragma once

#include <cstdint>
#include "../../manager/input/pad_manager_data.h"
#include <cstdio>

#include "player_start.h"  // re::resolveImport / re::rd32 (PS2 import + EE-window)

namespace gamecore {
namespace player_input_leaves_re {

namespace re = ::gamecore::player_start_re;

// Exact port of GAMEUTIL_get_1p_left_analog_input_extend (PREVIEW GAMECORE 0x401087F0)
// UPGRADED: mods -- GAMEUTIL_get_1p_left_analog_input_extend is hookable
// f12 = thresh is forwarded untouched; a2 == 1 picks the radial deadzone, anything else the
// per-axis one.  The scratch is a vec4 and 0x40108838 `lwc1 f1,8(sp)` takes Z from lane 2.
inline void GAMEUTIL_get_1p_left_analog_input_extend(float* outX, float* outZ, float thresh, std::int32_t mode) {
    AOM_MOD_HOOK(GAMEUTIL_get_1p_left_analog_input_extend, outX, outZ, thresh, mode);
    // a1 = padManagerData, 0x40108814/1c and 0x40108828/30.
    const ::kernel::IosPadData* pad = &::manager::padManagerData()->state;

    alignas(16) float scratch[4];  // sp+0
    if (mode == 1) {
        ::kernel::iosPadGetXZInputLwithThreshold(scratch, pad, thresh);  // 40108818
    } else {
        ::kernel::iosPadGetXZInputLwithThresholdIndepAxis(scratch, pad, thresh);  // 4010882c
    }
    *outX = scratch[0];  // 40108840
    *outZ = scratch[2];  // 40108844
}

// Exact port of GAMEUTIL_get_1p_left_analog_input (PREVIEW GAMECORE 0x401087C8)
// UPGRADED: mods -- GAMEUTIL_get_1p_left_analog_input is hookable
inline void GAMEUTIL_get_1p_left_analog_input(float* outX, float* outZ) {
    AOM_MOD_HOOK(GAMEUTIL_get_1p_left_analog_input, outX, outZ);
    GAMEUTIL_get_1p_left_analog_input_extend(outX, outZ, 0.39999998f /*0x3ecccccc*/, 1);
}

// Exact port of GAMEUTIL_is_push_or_down_1p_button (PREVIEW GAMECORE 0x40108740)
// UPGRADED: mods -- GAMEUTIL_is_push_or_down_1p_button is hookable
inline std::int32_t GAMEUTIL_is_push_or_down_1p_button(std::int32_t mode, std::int32_t bit) {
    AOM_MOD_HOOK(GAMEUTIL_is_push_or_down_1p_button, mode, bit);
    decltype(&::kernel::IosPadData::held) field;
    switch (mode) {
    case ::kernel::kIosPadWordPressed:
        field = &::kernel::IosPadData::pressed;
        break;  // 0x40108758 LO16 addend 8
    case ::kernel::kIosPadWordReleased:
        field = &::kernel::IosPadData::released;
        break;  // 0x40108774 addend 0xc
    case ::kernel::kIosPadWordRepeat:
        field = &::kernel::IosPadData::repeat;
        break;  // 0x40108788 addend 0x10
    default:
        field = &::kernel::IosPadData::held;
        break;  // 0x401087a4 addend 0
    }
    const std::uint32_t mask = 1u << bit;  // sllv a0,1,a1

    const std::uint32_t sel = ::manager::padManagerData()->state.*field;

    return ((sel & mask) != 0) ? 1 : 0;
}

// Exact port of GetPlayerControlButtonContext (PREVIEW GAMECORE 0x4010b818)
// UPGRADED: mods -- GetPlayerControlButtonContext is hookable
inline std::uintptr_t GetPlayerControlButtonContext() {
    AOM_MOD_HOOK(GetPlayerControlButtonContext);
    return static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerControlButtonContext[0]));  // gcGlobalVar + 0x314
}

// Exact port of GAMEUTIL_get_sight_on_reverse_cntrlLR_bool (PREVIEW GAMECORE 0x40108388)
// UPGRADED: mods -- GAMEUTIL_get_sight_on_reverse_cntrlLR_bool is hookable
inline std::int32_t GAMEUTIL_get_sight_on_reverse_cntrlLR_bool() {
    AOM_MOD_HOOK(GAMEUTIL_get_sight_on_reverse_cntrlLR_bool);
    std::uint32_t v = reinterpret_cast<std::uint32_t&>(sightOnReverseCntrlLR());
    return (v != 0) ? 1 : 0;  // sltu zero,v0
}

// Exact port of GAMEUTIL_get_sight_on_reverse_cntrlUD_bool (RETAIL GAMECORE 0x40108CB0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401083b8 -- the test is inverted: `sltu v0,zero,v0` (cell != 0)
// UPGRADED: mods -- GAMEUTIL_get_sight_on_reverse_cntrlUD_bool is hookable
inline std::int32_t GAMEUTIL_get_sight_on_reverse_cntrlUD_bool() {
    AOM_MOD_HOOK(GAMEUTIL_get_sight_on_reverse_cntrlUD_bool);
    std::uint32_t v = reinterpret_cast<std::uint32_t&>(sightOnReverseCntrlUD());
    return (v != 0) ? 1 : 0;
}

}  // namespace player_input_leaves_re
}  // namespace gamecore
