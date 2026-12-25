#pragma once

#include <cstdint>
#include <cstddef>

namespace manager {

int32_t sheetFsFindDescriptorByKey(int32_t tablePtr, std::uint8_t* key);

}  // namespace manager
