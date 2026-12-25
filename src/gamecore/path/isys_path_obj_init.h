#pragma once
#include "../stage/stage_manager_array_decls.h"
#include "../../manager/ai/path_data_struct.h"
#include "isys_path_obj_struct.h"

namespace gamecore {

// Exact port of initISysPathObj (RETAIL GAMECORE 0x401F3638)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401D55D8 -- ISys path object: no area word, the fields after it 4 lower
// UPGRADED: mods -- initISysPathObj is hookable
inline uint32_t initISysPathObj(ISysPathObj* obj, int* offsetRefs, int pathObjDef, uint32_t group) {
    AOM_MOD_HOOK(initISysPathObj, obj, offsetRefs, pathObjDef, group);
    using namespace vu0;

    if (*offsetRefs == 0) {
        obj->pathOffset[0] = 0.0f;
        obj->pathOffset[3] = 1.0f;
        obj->pathOffset[1] = 0.0f;
        obj->pathOffset[2] = 0.0f;
    } else {
        obj->pathOffset[0] = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(*offsetRefs));
        obj->pathOffset[1] = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(*offsetRefs + 4));
        const float z = *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(*offsetRefs + 8));
        obj->pathOffset[3] = 1.0f;
        obj->pathOffset[2] = z;
    }

    obj->group = group;

    if (offsetRefs[1] != 0) {
        obj->pathOffset[0] += *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(offsetRefs[1]));
        obj->pathOffset[1] += *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(offsetRefs[1] + 4));
        obj->pathOffset[2] += *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(offsetRefs[1] + 8));
    }

    const int pathObj =
        static_cast<int>(::kernel::ps2mem::ps2ptr<const PathObject>(static_cast<std::uint32_t>(pathObjDef))->pathData);
    PathAreaInfo& info = obj->pathInfo38;
    obj->pathObjDef = static_cast<uint32_t>(pathObjDef);
    info.pathData.addr = static_cast<uint32_t>(pathObj);

    if (pathObj == 0) {
        return 0;
    }
    if (static_cast<int32_t>(info.pathData->magic) != 0x68746171) {
        return 0;
    }

    auto* const pathData = reinterpret_cast<::manager::PathData*>(static_cast<uintptr_t>(info.pathData.addr));
    auto word = [](const void* header) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(header)); };
    info.pointDataHeader.addr = word(::manager::getPointDataHeader(pathData));
    info.lineDataHeader.addr = word(::manager::getLineDataHeader(pathData));
    info.rootDataHeader.addr = word(::manager::getRootDataHeader(pathData));
    info.goalDataHeader.addr = word(::manager::getGoalDataHeader(pathData));
    info.subDataHeader.addr = word(::manager::getSubDataHeader(pathData));
    info.interestDataHeader = static_cast<int32_t>(word(::manager::getInterestDataHeader(pathData)));
    info.deadDataHeader.addr = word(::manager::getDeadDataHeader(pathData));
    info.layoutDataHeader = static_cast<int32_t>(word(::manager::getLayoutDataHeader(pathData)));

    if (*offsetRefs == 0) {
        return 1;
    }

    auto header = [](uint32_t addr) { return reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(addr)); };
    auto offsetPoint = [obj](void* point) { store(point, vadd_xyz(load(point), load(obj->pathOffset))); };

    for (uint32_t index = 0; info.pointDataHeader.addr != 0 && index < *header(info.pointDataHeader.addr); ++index)
        offsetPoint(::manager::getPointData(reinterpret_cast<uint8_t*>(header(info.pointDataHeader.addr)),
                                            static_cast<int32_t>(index)));
    for (uint32_t index = 0; info.rootDataHeader.addr != 0 && index < *header(info.rootDataHeader.addr); ++index)
        offsetPoint(::manager::getRootPointData(reinterpret_cast<uint8_t*>(header(info.rootDataHeader.addr)),
                                                static_cast<int>(index)));
    for (uint32_t index = 0; info.goalDataHeader.addr != 0 && index < *header(info.goalDataHeader.addr); ++index)
        offsetPoint(::manager::getGoalPointData(reinterpret_cast<uint8_t*>(header(info.goalDataHeader.addr)),
                                                static_cast<int>(index)));
    for (uint32_t index = 0; info.subDataHeader.addr != 0 && index < *header(info.subDataHeader.addr); ++index)
        offsetPoint(::manager::getSubPointData(reinterpret_cast<uint8_t*>(header(info.subDataHeader.addr)),
                                               static_cast<int>(index)));
    for (uint32_t index = 0;
         info.interestDataHeader != 0 && index < *header(static_cast<uint32_t>(info.interestDataHeader)); ++index)
        offsetPoint(::manager::getInterestPointData(header(static_cast<uint32_t>(info.interestDataHeader)),
                                                    static_cast<int32_t>(index)));
    for (uint32_t index = 0; info.deadDataHeader.addr != 0 && index < *header(info.deadDataHeader.addr); ++index)
        offsetPoint(::manager::getDeadPointData(reinterpret_cast<uint8_t*>(header(info.deadDataHeader.addr)),
                                                static_cast<int>(index)));
    for (uint32_t index = 0;
         info.layoutDataHeader != 0 && index < *header(static_cast<uint32_t>(info.layoutDataHeader)); ++index)
        offsetPoint(::manager::getLayoutPointData(
            reinterpret_cast<uint8_t*>(header(static_cast<uint32_t>(info.layoutDataHeader))),
            static_cast<int32_t>(index)));

    return 1;
}
}  // namespace gamecore
