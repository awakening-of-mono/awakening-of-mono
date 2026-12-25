#pragma once
#include <cstdint>
#include <cstring>

namespace manager {

// Forward declarations
void nicosysdSendDataStart(int32_t* buffer, int32_t scriptId, void* partition, int32_t dataSize);
void nicosysdSendDataWrite(int32_t* buffer, const void* src, int32_t byteCount);
void nicosysdExec(int32_t* buffer, int32_t* outResult, void* callback);

}  // namespace manager
