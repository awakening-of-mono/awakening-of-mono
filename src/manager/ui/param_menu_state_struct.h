#pragma once

#include <cstddef>
#include <cstdint>

namespace manager {

// The cell paramMenuState: the num-dialog procs address all four words from one base (+0x00/+0x04 the
// cursor cell, +0x08 tested and set by createNumDialog and cleared by numDialogCommitOnDestroy, +0x0C set
// on the first draw).
struct ParamMenuState {
    std::int32_t cursorCol;  // guess
    std::int32_t cursorRow;  // guess
    std::int32_t isOpen;     // guess
    std::int32_t drawn;      // guess
};

static_assert(offsetof(ParamMenuState, cursorCol) == 0x00);
static_assert(offsetof(ParamMenuState, cursorRow) == 0x04);
static_assert(offsetof(ParamMenuState, isOpen) == 0x08);
static_assert(offsetof(ParamMenuState, drawn) == 0x0C);

}  // namespace manager
