#pragma once

#include <cstdint>
#include "memory/ps2_memory.h"
#include "sound/sg2_dsp_core_params_struct.h"
#include "thread/intc_handler_entry_struct.h"

inline ::kernel::Sg2DspCoreParams* sg2DspCoreParams() {
    return ::kernel::ps2mem::ps2ptr<::kernel::Sg2DspCoreParams>(cell::kernel::sg2DspCoreParams);
}

inline std::int32_t* sg2SlotKeyOnBits() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotKeyOnBits);
}

inline std::int32_t* sg2SlotKeyOffBits() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotKeyOffBits);
}

inline std::int32_t* sg2SlotNoiseBits() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotNoiseBits);
}

inline std::int32_t* sg2SlotReverbBits() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::sg2SlotReverbBits);
}

inline std::uint32_t* letterTypeStore() {
    return ::kernel::ps2mem::ps2ptr<std::uint32_t>(cell::kernel::letterTypeStore);
}

inline std::int32_t* dcStack() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::dcStack);
}

inline std::int32_t* dcStackPopBase() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::dcStackPopBase);
}

inline std::int32_t* fontDataSizeTable() {
    return ::kernel::ps2mem::ps2ptr<std::int32_t>(cell::kernel::fontDataSizeTable);
}

inline ::kernel::IntcHandlerEntry* intcHandlerTable() {
    return ::kernel::ps2mem::ps2ptr<::kernel::IntcHandlerEntry>(cell::kernel::intcHandlerTable);
}
