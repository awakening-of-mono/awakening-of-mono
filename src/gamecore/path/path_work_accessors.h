#pragma once

#include <cstdint>
#include <cstring>  // std::memcmp -- setAttainmentPosAndLock (RETAIL 0x401F8EE8) calls the real
#include "../../manager/geometry/layout_class_struct.h"
#include "isys_path_obj_struct.h"
#include "path_info_struct.h"
#include "coop_path_backend.h"
#include "user_path_work_struct.h"
// EE-ELF import; the R_MIPS_26 at 0x401F8F0C is name='memcmp'.
#include "../../kernel/math/vu0_intrinsics.h"
#include "point_data_from_event.h"

namespace gamecore {

inline uint64_t SCRGetFirstObj(uint32_t listAddr);
inline bool bridgeArchesPath(const ISysPathObj* obj);  // stage/bridge_arches_backend.h

// Exact port of updatePathInfo (RETAIL GAMECORE 0x401F66F8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D8310 -- first caches the player object and its character class in .bss +0x21F28 / +0x21F2C
// UPGRADED: terrain_far -- the shrine square's path objects are left out while only the bridge's arches keep the square
// UPGRADED: coop -- one table per player, each from the squares of that player's own near list
// UPGRADED: mods -- updatePathInfo is hookable
inline void updatePathInfo() {
    AOM_MOD_HOOK(updatePathInfo);
    const uint32_t player = static_cast<uint32_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup))));  // gcGlobalVar+0x2B0
    pathInfoPlayerObj() = player;
    pathInfoPlayerCharaClass() = player != 0
                                     ? static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(
                                           ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(player))))
                                     : 0u;
    const int tables = coopPathBegin();
    for (int row = 0; row < 4 * tables; ++row) {
        const int owner = row / 4, listIdx = row % 4;
        ::gamecore::PathInfo* const table = &coopPathTable(owner)[listIdx];  // s1
        int32_t& count = table->entryCount;
        int32_t& total = table->pointTotal;
        count = 0;
        total = 0;

        intptr_t listHead = static_cast<intptr_t>(
            static_cast<int>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->pathObjGroup0)) + (listIdx * 4));
        int32_t node = ::kernel::isysGroupForFirst(static_cast<int32_t>(listHead));
        int lastObj = 0;

        while (node != 0) {
            int obj = node;  // lw s0,0(a2): folded into the host iterator
            lastObj = obj;
            const ISysPathObj* const pathObj =
                ::kernel::ps2mem::ps2ptr<const ISysPathObj>(static_cast<std::uint32_t>(obj));
            if (bridgeArchesPath(pathObj) || coopPathLeavesOut(owner, listIdx, pathObj, count)) {
                node = ::kernel::isysGroupForNext(node);
                continue;
            }

            int32_t* const entry = reinterpret_cast<int32_t*>(&table->rec00[count]);
            for (int k = 0; k < 9; ++k)
                entry[k] = *::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(obj + 0x38 + 4 * k));

            if (entry[1] != 0) {
                total += *reinterpret_cast<int*>(static_cast<intptr_t>(entry[1]));
            }

            count = count + 1;
            node = ::kernel::isysGroupForNext(node);
        }

        if (lastObj != 0) {
            ::kernel::isysGroupForExit(static_cast<int32_t>(lastObj));
        }
    }
}

// Exact port of setStabilizeYPathWork (PREVIEW GAMECORE 0x401D9CB8):
// UPGRADED: mods -- setStabilizeYPathWork is hookable
inline void setStabilizeYPathWork(int pathWorkRaw, int stabilizeY) {
    AOM_MOD_HOOK(setStabilizeYPathWork, pathWorkRaw, stabilizeY);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkRaw));
    pathWork->stabilizeY = stabilizeY;
}

// Exact port of setExecRayChkPathWork (PREVIEW GAMECORE 0x401D9CD8):
// UPGRADED: mods -- setExecRayChkPathWork is hookable
inline void setExecRayChkPathWork(int pathWorkRaw, int exec) {
    AOM_MOD_HOOK(setExecRayChkPathWork, pathWorkRaw, exec);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkRaw));
    pathWork->execRayChk = exec;
}

// Exact port of setPassageCallBack (RETAIL GAMECORE 0x401F8CE0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9D48 -- user path work offsets
// UPGRADED: mods -- setPassageCallBack is hookable
inline void setPassageCallBack(int workRaw, int callbackParam, int callbackFn) {
    AOM_MOD_HOOK(setPassageCallBack, workRaw, callbackParam, callbackFn);
    ::gamecore::UserPathWork* const work =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(workRaw));
    work->passageCallBackParam = callbackParam;
    work->passageCallBack = callbackFn;
}

// Exact port of setTmpBasePos (PREVIEW GAMECORE 0x401D9DF0):
// UPGRADED: mods -- setTmpBasePos is hookable
inline void setTmpBasePos(int32_t obj, int pathWorkRaw) {
    AOM_MOD_HOOK(setTmpBasePos, obj, pathWorkRaw);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkRaw));
    ::manager::LayoutClass* objData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    int* srcVec4 = ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(static_cast<int>(objData->posPtr.addr)));
    pathWork->attainSweepIdx = -1;
    reinterpret_cast<int&>(pathWork->tmpBasePos[0]) = srcVec4[0];
    reinterpret_cast<int&>(pathWork->tmpBasePos[1]) = srcVec4[1];
    reinterpret_cast<int&>(pathWork->tmpBasePos[2]) = srcVec4[2];
    reinterpret_cast<int&>(pathWork->tmpBasePos[3]) = srcVec4[3];
}

// Exact port of setAttainRadPathWork (PREVIEW GAMECORE 0x401DA250):
// UPGRADED: mods -- setAttainRadPathWork is hookable
inline void setAttainRadPathWork(uint32_t radius, int pathWorkRaw) {
    AOM_MOD_HOOK(setAttainRadPathWork, radius, pathWorkRaw);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkRaw));
    reinterpret_cast<uint32_t&>(pathWork->attainRad) = radius;
}

// Exact port of setRouteMinAngle (RETAIL GAMECORE 0x401F9538)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA370 -- user path work offsets
// UPGRADED: mods -- setRouteMinAngle is hookable
inline void setRouteMinAngle(int pathWorkRaw, float angle) {
    AOM_MOD_HOOK(setRouteMinAngle, pathWorkRaw, angle);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkRaw));
    pathWork->routeMinCos = ::kernel::iosGetCosf(angle);
}

// Exact port of setCreateTempAttain (RETAIL GAMECORE 0x401F8DC0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9E28 -- user path work offsets
// UPGRADED: mods -- setCreateTempAttain is hookable
inline void setCreateTempAttain(intptr_t pathInfoRaw, uint32_t attain) {
    AOM_MOD_HOOK(setCreateTempAttain, pathInfoRaw, attain);
    ::gamecore::UserPathWork* const pathInfo = reinterpret_cast<::gamecore::UserPathWork*>(pathInfoRaw);
    pathInfo->createTempAttain = attain;
}

// Exact port of setAttainmentPos (RETAIL GAMECORE 0x401F8DC8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9E30 -- user path work offsets; the position
// and its update flag are written only when the position changes (memcmp)
inline void setAttainmentPos(intptr_t pathInfoRaw, const void* pos) {
    ::gamecore::UserPathWork* const pathInfo = reinterpret_cast<::gamecore::UserPathWork*>(pathInfoRaw);
    if (std::memcmp(reinterpret_cast<const void*>(&pathInfo->attainPos[0]), pos, 16) != 0) {
        vu0::store(pathInfo->attainPos, vu0::load(pos));
        reinterpret_cast<uint32_t&>(pathInfo->attainPos[3]) = 0x3f800000;
        pathInfo->attainUpdate = 1;
    }
    if (pathInfo->attainLinked != 0) {
        pathInfo->attainLinked = 0;
        ::manager::DeleteTwoWayLink(static_cast<std::int32_t>(reinterpret_cast<int64_t>(&pathInfo->attainLink)));
    }
    pathInfo->attainLock = 0;
    pathInfo->attainObj = 0;
    pathInfo->tempAttain = 0;
    pathInfo->attainDirOn = 0;
}

// Exact port of setAttainmentPosAndLock (RETAIL GAMECORE 0x401F8EE8)
// UPGRADED: mods -- setAttainmentPosAndLock is hookable
inline void setAttainmentPosAndLock(intptr_t pathInfoRaw, const void* pos) {
    AOM_MOD_HOOK(setAttainmentPosAndLock, pathInfoRaw, pos);
    ::gamecore::UserPathWork* const pathInfo = reinterpret_cast<::gamecore::UserPathWork*>(pathInfoRaw);
    if (std::memcmp(reinterpret_cast<const void*>(&pathInfo->attainPos[0]), pos, 16) != 0) {
        vu0::store(pathInfo->attainPos, vu0::load(pos));
        reinterpret_cast<uint32_t&>(pathInfo->attainPos[3]) = 0x3f800000;
        pathInfo->attainUpdate = 1;
    }
    if (pathInfo->attainLinked != 0) {
        pathInfo->attainLinked = 0;
        ::manager::DeleteTwoWayLink(static_cast<std::int32_t>(reinterpret_cast<int64_t>(&pathInfo->attainLink)));
    }
    pathInfo->attainObj = 0;
    pathInfo->tempAttain = 0;
    pathInfo->attainDirOn = 0;
    pathInfo->attainLock = 1;
}

// Exact port of setAttainmentPosAndDirPos (RETAIL GAMECORE 0x401F8F78)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9F18 -- user path work offsets; the position
// and its update flag are written only when the position changes (memcmp)
inline void setAttainmentPosAndDirPos(intptr_t pathInfoRaw, const void* pos, const void* dirPos) {
    ::gamecore::UserPathWork* const pathInfo = reinterpret_cast<::gamecore::UserPathWork*>(pathInfoRaw);
    if (std::memcmp(reinterpret_cast<const void*>(&pathInfo->attainPos[0]), pos, 16) != 0) {
        vu0::store(pathInfo->attainPos, vu0::load(pos));
        reinterpret_cast<uint32_t&>(pathInfo->attainPos[3]) = 0x3f800000;
        pathInfo->attainUpdate = 1;
    }
    if (pathInfo->attainLinked != 0) {
        pathInfo->attainLinked = 0;
        ::manager::DeleteTwoWayLink(static_cast<std::int32_t>(reinterpret_cast<int64_t>(&pathInfo->attainLink)));
    }
    const vu0::vec4f prevDir = vu0::load(pathInfo->attainDir);
    pathInfo->attainObj = 0;
    pathInfo->tempAttain = 0;
    pathInfo->attainLock = 0;
    pathInfo->attainDirOn = 1;
    vu0::store(pathInfo->prevAttainDir, prevDir);

    vu0::vec4f dir = vu0::vsub(vu0::load(dirPos), vu0::load(pos));
    float lenSq = dir.x * dir.x + dir.y * dir.y + dir.z * dir.z;
    dir = vu0::vmulq(dir, vu0::vrsqrt(vu0::VF00.w, lenSq));
    vu0::store(pathInfo->attainDir, dir);
    reinterpret_cast<uint32_t&>(pathInfo->attainDir[3]) = 0x3f800000;
}

// Exact port of setAttainmentPosAndDir (RETAIL GAMECORE 0x401F9158)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9FE8 -- user path work offsets; the position
// and its update flag are written only when the position changes (memcmp)
// UPGRADED: mods -- setAttainmentPosAndDir is hookable
inline void setAttainmentPosAndDir(intptr_t pathInfoRaw, const void* pos, const void* dir) {
    AOM_MOD_HOOK(setAttainmentPosAndDir, pathInfoRaw, pos, dir);
    ::gamecore::UserPathWork* const pathInfo = reinterpret_cast<::gamecore::UserPathWork*>(pathInfoRaw);
    if (std::memcmp(reinterpret_cast<const void*>(&pathInfo->attainPos[0]), pos, 16) != 0) {
        vu0::store(pathInfo->attainPos, vu0::load(pos));
        reinterpret_cast<uint32_t&>(pathInfo->attainPos[3]) = 0x3f800000;
        pathInfo->attainUpdate = 1;
    }
    if (pathInfo->attainLinked != 0) {
        pathInfo->attainLinked = 0;
        ::manager::DeleteTwoWayLink(static_cast<std::int32_t>(reinterpret_cast<int64_t>(&pathInfo->attainLink)));
    }
    vu0::vec4f prevDir = vu0::load(pathInfo->attainDir);
    pathInfo->attainDirOn = 0;
    pathInfo->attainObj = 0;
    pathInfo->tempAttain = 0;
    pathInfo->attainLock = 0;
    vu0::store(pathInfo->prevAttainDir, prevDir);
    vu0::vec4f newDir = vu0::load(dir);
    pathInfo->attainDirOn = 1;
    vu0::store(pathInfo->attainDir, newDir);
}

// Exact port of setAttainmentPosAndDirAndLock (RETAIL GAMECORE 0x401F9208)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA070 -- user path work offsets; the position
// and its update flag are written only when the position changes (memcmp)
// UPGRADED: mods -- setAttainmentPosAndDirAndLock is hookable
inline void setAttainmentPosAndDirAndLock(intptr_t pathInfoRaw, const void* pos, const void* dir) {
    AOM_MOD_HOOK(setAttainmentPosAndDirAndLock, pathInfoRaw, pos, dir);
    ::gamecore::UserPathWork* const pathInfo = reinterpret_cast<::gamecore::UserPathWork*>(pathInfoRaw);
    if (std::memcmp(reinterpret_cast<const void*>(&pathInfo->attainPos[0]), pos, 16) != 0) {
        vu0::store(pathInfo->attainPos, vu0::load(pos));
        reinterpret_cast<uint32_t&>(pathInfo->attainPos[3]) = 0x3f800000;
        pathInfo->attainUpdate = 1;
    }
    if (pathInfo->attainLinked != 0) {
        pathInfo->attainLinked = 0;
        ::manager::DeleteTwoWayLink(static_cast<std::int32_t>(reinterpret_cast<int64_t>(&pathInfo->attainLink)));
    }
    vu0::vec4f prevDir = vu0::load(pathInfo->attainDir);
    pathInfo->attainDirOn = 0;
    pathInfo->attainLock = 0;
    pathInfo->attainObj = 0;
    pathInfo->tempAttain = 0;
    vu0::store(pathInfo->prevAttainDir, prevDir);
    vu0::vec4f newDir = vu0::load(dir);
    pathInfo->attainLock = 1;
    vu0::store(pathInfo->attainDir, newDir);
    pathInfo->attainDirOn = 1;
}

// Exact port of setEventLineAttr (PREVIEW GAMECORE 0x401DA3F0):
// UPGRADED: mods -- setEventLineAttr is hookable
inline void setEventLineAttr(uint64_t scrWork, int16_t lineId, uint32_t attrBits) {
    AOM_MOD_HOOK(setEventLineAttr, scrWork, lineId, attrBits);
    int globalStruct = static_cast<int>(::getPathInfo(reinterpret_cast<void*>(scrWork)));
    int groupCount =
        ::kernel::ps2mem::ps2ptr<::gamecore::PathInfo>(static_cast<std::uint32_t>(globalStruct))->entryCount;

    for (int groupIdx = 0; groupIdx < groupCount; groupIdx++) {
        uint32_t* lineArray = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::PathInfo>(static_cast<std::uint32_t>(globalStruct))
                ->rec00[groupIdx]
                .lineDataHeader.addr));

        if (lineArray != nullptr && lineArray[0] != 0) {
            uint32_t lineCount = lineArray[0];

            for (uint32_t lineIdx = 0; lineIdx < lineCount; lineIdx++) {
                uint8_t* lineData =
                    ::manager::getLineData(reinterpret_cast<uint8_t*>(lineArray), static_cast<int32_t>(lineIdx));
                int16_t lineIdA = reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->eventLineIdA;
                int16_t lineIdB = reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->eventLineIdB;

                if (lineId == lineIdA || lineId == lineIdB) {
                    uint32_t currentFlags = reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->attrFlags;
                    reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->attrFlags = currentFlags | attrBits;
                }
            }
        }
    }
}

// Exact port of unsetEventLineAttr (PREVIEW GAMECORE 0x401DA4D8):
// UPGRADED: mods -- unsetEventLineAttr is hookable
inline void unsetEventLineAttr(uint64_t scrWork, int16_t lineId, uint32_t attrBits) {
    AOM_MOD_HOOK(unsetEventLineAttr, scrWork, lineId, attrBits);
    int globalStruct = static_cast<int>(::getPathInfo(reinterpret_cast<void*>(scrWork)));
    int groupCount =
        ::kernel::ps2mem::ps2ptr<::gamecore::PathInfo>(static_cast<std::uint32_t>(globalStruct))->entryCount;

    for (int groupIdx = 0; groupIdx < groupCount; groupIdx++) {
        uint32_t* lineArray = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::PathInfo>(static_cast<std::uint32_t>(globalStruct))
                ->rec00[groupIdx]
                .lineDataHeader.addr));

        if (lineArray != nullptr && lineArray[0] != 0) {
            uint32_t lineCount = lineArray[0];

            for (uint32_t lineIdx = 0; lineIdx < lineCount; lineIdx++) {
                uint8_t* lineData =
                    ::manager::getLineData(reinterpret_cast<uint8_t*>(lineArray), static_cast<int32_t>(lineIdx));
                int16_t lineIdA = reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->eventLineIdA;
                int16_t lineIdB = reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->eventLineIdB;

                if (lineId == lineIdA || lineId == lineIdB) {
                    uint32_t currentFlags = reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->attrFlags;
                    reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->attrFlags = currentFlags & ~attrBits;
                }
            }
        }
    }
}

// Exact port of setEventLinePrio (PREVIEW GAMECORE 0x401DA760):
// UPGRADED: mods -- setEventLinePrio is hookable
inline void setEventLinePrio(uint64_t scrWork, int16_t lineId, int16_t priority) {
    AOM_MOD_HOOK(setEventLinePrio, scrWork, lineId, priority);
    int globalStruct = static_cast<int>(::getPathInfo(reinterpret_cast<void*>(scrWork)));
    int groupCount =
        ::kernel::ps2mem::ps2ptr<::gamecore::PathInfo>(static_cast<std::uint32_t>(globalStruct))->entryCount;

    for (int groupIdx = 0; groupIdx < groupCount; groupIdx++) {
        uint32_t* lineArray = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::PathInfo>(static_cast<std::uint32_t>(globalStruct))
                ->rec00[groupIdx]
                .lineDataHeader.addr));

        if (lineArray != nullptr && lineArray[0] != 0) {
            uint32_t lineCount = lineArray[0];

            for (uint32_t lineIdx = 0; lineIdx < lineCount; lineIdx++) {
                uint8_t* lineData =
                    ::manager::getLineData(reinterpret_cast<uint8_t*>(lineArray), static_cast<int32_t>(lineIdx));
                int16_t lineIdA = reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->eventLineIdA;
                int16_t lineIdB = reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->eventLineIdB;

                if (lineId == lineIdA || lineId == lineIdB) {
                    reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->priority =
                        static_cast<std::uint16_t>(priority);
                }
            }
        }
    }
}

// Exact port of setEventLineDir (PREVIEW GAMECORE 0x401DA840):
// UPGRADED: mods -- setEventLineDir is hookable
inline void setEventLineDir(uint64_t scrWork, int16_t lineId, int64_t dir) {
    AOM_MOD_HOOK(setEventLineDir, scrWork, lineId, dir);
    int globalStruct = static_cast<int>(::getPathInfo(reinterpret_cast<void*>(scrWork)));
    int groupCount =
        ::kernel::ps2mem::ps2ptr<::gamecore::PathInfo>(static_cast<std::uint32_t>(globalStruct))->entryCount;

    for (int groupIdx = 0; groupIdx < groupCount; groupIdx++) {
        uint32_t* lineArray = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(
            ::kernel::ps2mem::ps2ptr<::gamecore::PathInfo>(static_cast<std::uint32_t>(globalStruct))
                ->rec00[groupIdx]
                .lineDataHeader.addr));

        if (lineArray != nullptr && lineArray[0] != 0) {
            uint32_t lineCount = lineArray[0];

            for (uint32_t lineIdx = 0; lineIdx < lineCount; lineIdx++) {
                uint8_t* lineData =
                    ::manager::getLineData(reinterpret_cast<uint8_t*>(lineArray), static_cast<int32_t>(lineIdx));
                int16_t lineIdA = reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->eventLineIdA;
                int16_t lineIdB = reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->eventLineIdB;

                if (lineId == lineIdA || lineId == lineIdB) {
                    uint32_t flags = reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->attrFlags;
                    flags &= ~::gamecore::kPathLineDirMask;

                    if (dir == 1) {
                        flags |= ::gamecore::kPathLineDirAToB;
                    } else if (dir == 0) {
                        flags |= ::gamecore::kPathLineDirBoth;
                    } else if (dir == 2) {
                        flags |= ::gamecore::kPathLineDirBToA;
                    }

                    reinterpret_cast<::gamecore::UserPathLineData*>(lineData)->attrFlags = flags;
                }
            }
        }
    }
}

// Exact port of setRouteColCheckPathWork (PREVIEW GAMECORE 0x401D9D30):
// UPGRADED: mods -- setRouteColCheckPathWork is hookable
inline void setRouteColCheckPathWork(int pathWorkRaw, uint32_t routeColCheck) {
    AOM_MOD_HOOK(setRouteColCheckPathWork, pathWorkRaw, routeColCheck);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkRaw));
    pathWork->routeColCheck = routeColCheck;
}

// Exact port of setUserPathMode (RETAIL GAMECORE 0x401F8D28)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9D90 -- user path work offsets
// UPGRADED: mods -- setUserPathMode is hookable
inline void setUserPathMode(int userPathWorkRaw, uint32_t mode) {
    AOM_MOD_HOOK(setUserPathMode, userPathWorkRaw, mode);
    ::gamecore::UserPathWork* const userPathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(userPathWorkRaw));
    userPathWork->userPathMode = mode;
}

// Exact port of getLastAttainUpdate (RETAIL GAMECORE 0x401F9510)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA348 -- user path work offsets
// UPGRADED: mods -- getLastAttainUpdate is hookable
inline uint32_t getLastAttainUpdate(int pathWorkAddr) {
    AOM_MOD_HOOK(getLastAttainUpdate, pathWorkAddr);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkAddr));
    return pathWork->attainUpdate;
}

// Exact port of setSearchRadius (RETAIL GAMECORE 0x401F95B8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA3C0 -- user path work offsets
// UPGRADED: mods -- setSearchRadius is hookable
inline void setSearchRadius(float radius, int pathWorkAddr) {
    AOM_MOD_HOOK(setSearchRadius, radius, pathWorkAddr);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkAddr));
    if (0.0f <= radius) {
        pathWork->searchRadius = radius;
    } else {
        pathWork->searchRadius = ::vu0::ps2_sqrt(3.4028235e38f);
    }
}

// Exact port of getPassageWork (PREVIEW GAMECORE 0x401D9B08):
// UPGRADED: mods -- getPassageWork is hookable
inline ::gamecore::PassageWork* getPassageWork(void* pathWorkBytes, uint32_t passageIndex) {
    AOM_MOD_HOOK(getPassageWork, pathWorkBytes, passageIndex);
    ::gamecore::UserPathWork* const baseObj = reinterpret_cast<::gamecore::UserPathWork*>(pathWorkBytes);
    if (passageIndex >= 0x14) {
        return nullptr;
    }
    if (passageIndex >= static_cast<uint32_t>(baseObj->passageCount)) {
        return nullptr;
    }
    return &baseObj->passages[passageIndex];
}

// Exact port of setLockPassageWork (PREVIEW GAMECORE 0x401D9C70):
// UPGRADED: mods -- setLockPassageWork is hookable
inline bool setLockPassageWork(int pathWorkAddr, uint16_t lock) {
    AOM_MOD_HOOK(setLockPassageWork, pathWorkAddr, lock);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkAddr));
    bool has_passage = (pathWork->passageCount != 0);
    if (has_passage) {
        // 0x401d9c8c R_MIPS_26 addend 0x000d9b08 -> 0x401D9B08 = getPassageWork; a0 is
        // this function's own a0 and a1 is zeroed in the delay slot at 0x401d9c88.
        // Bound to gamecore::getPassageWork, body at line 423 of this file.
        ::gamecore::PassageWork* const passage_entry =
            getPassageWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(pathWorkAddr)), 0u);
        passage_entry->lock = static_cast<std::int16_t>(lock);
    }
    return has_passage;
}

// Exact port of getNowPassagePointIdx (RETAIL GAMECORE 0x401F9528)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA360 -- user path work offsets
// UPGRADED: mods -- getNowPassagePointIdx is hookable
inline uint32_t getNowPassagePointIdx(::gamecore::UserPathWork* pathWork) {
    AOM_MOD_HOOK(getNowPassagePointIdx, pathWork);
    return static_cast<uint32_t>(pathWork->nowPassagePointIdx);
}

// Exact port of getNowPassageAreaIdx (RETAIL GAMECORE 0x401F9530)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA368 -- user path work offsets
// UPGRADED: mods -- getNowPassageAreaIdx is hookable
inline uint32_t getNowPassageAreaIdx(::gamecore::UserPathWork* pathWork) {
    AOM_MOD_HOOK(getNowPassageAreaIdx, pathWork);
    return static_cast<uint32_t>(pathWork->nowPassageAreaIdx);
}

// Exact port of setRayByRealColPathWork (PREVIEW GAMECORE 0x401D9CC8):
// UPGRADED: mods -- setRayByRealColPathWork is hookable
inline void setRayByRealColPathWork(uint8_t* workRaw, int value) {
    AOM_MOD_HOOK(setRayByRealColPathWork, workRaw, value);
    ::gamecore::UserPathWork* const work = reinterpret_cast<::gamecore::UserPathWork*>(workRaw);
    work->rayByRealCol = value;
}

// Exact port of setPassageWideRayPathWork (PREVIEW GAMECORE 0x401D9CD0):
// UPGRADED: mods -- setPassageWideRayPathWork is hookable
inline void setPassageWideRayPathWork(uint8_t* workRaw, int value) {
    AOM_MOD_HOOK(setPassageWideRayPathWork, workRaw, value);
    ::gamecore::UserPathWork* const work = reinterpret_cast<::gamecore::UserPathWork*>(workRaw);
    work->passageWideRay = value;
}

// Exact port of setForceRouteAttrPathWork (PREVIEW GAMECORE 0x401D9D28):
// UPGRADED: mods -- setForceRouteAttrPathWork is hookable
inline void setForceRouteAttrPathWork(uint8_t* workRaw, int value) {
    AOM_MOD_HOOK(setForceRouteAttrPathWork, workRaw, value);
    ::gamecore::UserPathWork* const work = reinterpret_cast<::gamecore::UserPathWork*>(workRaw);
    work->forceRouteAttr = value;
}

// Exact port of setRouteLockPathWork (PREVIEW GAMECORE 0x401D9D38):
// UPGRADED: mods -- setRouteLockPathWork is hookable
inline void setRouteLockPathWork(::gamecore::UserPathWork* work, int value) {
    AOM_MOD_HOOK(setRouteLockPathWork, work, value);
    work->routeLock = value;
}

// Exact port of setFollowModePathWork (RETAIL GAMECORE 0x401F8CD8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9D40 -- user path work offsets
// UPGRADED: mods -- setFollowModePathWork is hookable
inline void setFollowModePathWork(::gamecore::UserPathWork* work, int value) {
    AOM_MOD_HOOK(setFollowModePathWork, work, value);
    work->followMode = value;
}

// Exact port of setPassageRangeData (RETAIL GAMECORE 0x401F8D30)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9D98 -- user path work offsets
// UPGRADED: mods -- setPassageRangeData is hookable
// f13 (the second float) is stored to the higher field, f12 to the lower.
inline void setPassageRangeData(float min, float max, ::gamecore::UserPathWork* pathWork) {
    AOM_MOD_HOOK(setPassageRangeData, min, max, pathWork);
    pathWork->passageRangeMax = max;
    pathWork->passageRange = min;
}

// Exact port of setSearchRouteMaxAngle (RETAIL GAMECORE 0x401F9560)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA398 -- user path work offsets; an angle of
// exactly pi (bits 0x40490FDA) stores -1.0 without calling iosGetCosf
// UPGRADED: mods -- setSearchRouteMaxAngle is hookable
inline void setSearchRouteMaxAngle(uint8_t* workRaw, float angle) {
    AOM_MOD_HOOK(setSearchRouteMaxAngle, workRaw, angle);
    ::gamecore::UserPathWork* const work = reinterpret_cast<::gamecore::UserPathWork*>(workRaw);
    constexpr uint32_t kPiBits = 0x40490fdau;
    float pi;
    std::memcpy(&pi, &kPiBits, 4);
    if (angle == pi) {
        work->searchRouteMaxCos = -1.0f;
    } else {
        work->searchRouteMaxCos = ::kernel::iosGetCosf(angle);
    }
}

// Exact port of setRayCutPassageWork (PREVIEW GAMECORE 0x401D9CE0):
// UPGRADED: mods -- setRayCutPassageWork is hookable
inline bool setRayCutPassageWork(int passageWork, uint32_t index, uint16_t rayCutFlag) {
    AOM_MOD_HOOK(setRayCutPassageWork, passageWork, index, rayCutFlag);
    ::gamecore::UserPathWork* const passageWorkObj =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(passageWork));
    uint32_t maxCount = static_cast<uint32_t>(passageWorkObj->passageCount);
    bool valid = (index < maxCount);
    if (valid) {
        // 0x401d9cfc R_MIPS_26 addend 0x000d9b08 -> 0x401D9B08 = getPassageWork; a0/a1
        // are this function's own a0/a1, untouched (only a2 moves, into s0).
        // Bound to gamecore::getPassageWork, body at line 423 of this file.
        ::gamecore::PassageWork* const element =
            getPassageWork(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(passageWork)), index);
        element->rayCut = static_cast<std::int16_t>(rayCutFlag);
    }
    return valid;
}

// Exact port of setAttainRangeStruct (RETAIL GAMECORE 0x401F8D60)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D9DC8 -- user path work offsets
// UPGRADED: mods -- setAttainRangeStruct is hookable
inline void setAttainRangeStruct(int pathWorkAddr, uint64_t* attainRange) {
    AOM_MOD_HOOK(setAttainRangeStruct, pathWorkAddr, attainRange);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkAddr));
    reinterpret_cast<uint64_t&>(pathWork->attainRange[0]) = attainRange[0];
    reinterpret_cast<uint64_t&>(pathWork->attainRange[2]) = attainRange[1];
    reinterpret_cast<uint64_t&>(pathWork->attainRange[4]) = attainRange[2];
    reinterpret_cast<uint64_t&>(pathWork->attainRange[6]) = attainRange[3];
}

// Exact port of useTempAttain (RETAIL GAMECORE 0x401F94E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401DA318 -- user path work offsets
// UPGRADED: mods -- useTempAttain is hookable
inline uint32_t useTempAttain(int pathWorkRaw) {
    AOM_MOD_HOOK(useTempAttain, pathWorkRaw);
    ::gamecore::UserPathWork* const pathWork =
        ::kernel::ps2mem::ps2ptr<::gamecore::UserPathWork>(static_cast<std::uint32_t>(pathWorkRaw));
    if (pathWork->userPathMode == kUserPathModeAttain) {
        if (pathWork->tempAttain != 0) {
            return 1;
        }
    }
    return 0;
}

}  // namespace gamecore

#include "../horse/horse_common.h"
// === end transitional wrapper ===
