#pragma once

#include <cstddef>
#include <cstdint>
#include "../../kernel/isys/isys_obj_struct.h"

namespace manager {

// What GetSubLinkClass returns: object +0x1C for type 0x15.
struct SubLinkClass {
    std::uint8_t pad00[0xC];
    std::uint32_t deleteFunc;
    std::uint32_t deleteFuncInfo;
};
static_assert(offsetof(SubLinkClass, deleteFunc) == 0xC);
static_assert(offsetof(SubLinkClass, deleteFuncInfo) == 0x10);

// Kind 0x15: CreateSubLinkObj makes 0x30 bytes; GetSubLinkClass returns +0x1C (retail 0x40299E74).
struct SubLinkObj {
    ::kernel::IsysObj header;
    SubLinkClass subLink1C;
};
static_assert(offsetof(SubLinkObj, header) == 0x0);
static_assert(offsetof(SubLinkObj, subLink1C) == 0x1C);
static_assert(sizeof(SubLinkObj) == 0x30);

}  // namespace manager
