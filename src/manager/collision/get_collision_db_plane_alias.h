#pragma once

namespace manager {
inline uint8_t* GetCollisionDBPlane(uint8_t* collResultPtr);
void* f10_GetCollisionDBPlane_voidp(unsigned char* collResultPtr) {
    return GetCollisionDBPlane(collResultPtr);
}
}  // namespace manager
#if defined(_MSC_VER)
#pragma comment(                                                                                                       \
    linker,                                                                                                            \
    "/alternatename:?GetCollisionDBPlane@manager@@YAPEAXPEAE@Z=?f10_GetCollisionDBPlane_voidp@manager@@YAPEAXPEAE@Z")
#endif
