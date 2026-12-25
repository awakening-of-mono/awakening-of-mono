#pragma once

#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/kernel_decls.h"
#include "../../manager/ai/point_data.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../../manager/geometry/layout_class_struct.h"
#include "../ai/small_manager_work_struct.h"
#include "stage_layout_struct.h"

extern uint8_t* getSmallAnimalTypeField(uint8_t* param);

extern uint32_t moveActiveNodeToFreeList(::gamecore::SmallManager* mgr, ::gamecore::SmallManagerNodeList* list,
                                         intptr_t loadedOnly, intptr_t includeLocked);

extern "C" std::uint32_t aomcc_smallAnimal_execInitFunc(std::uint32_t ps2CodeWord, float* pos, float* quat,
                                                        std::uint8_t* geoOut, std::uint32_t pointRec,
                                                        std::int32_t flag);  // link_bridges.h

namespace gamecore {

inline int64_t bossStatGetDeadBossNum();
void getStageLayoutGeometryPointer(uint32_t outPs2, uint32_t geoId, uint32_t configPs2);
inline uint16_t stagemanager_checkstageAlreadyLoadedByStrptr(const uint32_t* strPtr);
inline void stagemanager_loadstage_nowait_norefcount(unsigned long long segmentIndex);

// 0x401a2068: smallManagerListHasId — src/gamecore/character/chara_action_side_limit.h.
bool smallManagerListHasId(uint8_t* a0, uint32_t a1);

// loadObj (0x40117DA8) is a rule-4b XFF-link skip; its host equivalent is
// gamecore::loadObj_linkimpl, src/link/bridges/script_load_obj.h, non-inline, same six-argument
// EE-ABI shape (a0 packed-ref ptr, a1 arg block, a2 pool, a3 mode, t0 geo, t1 mode).
int32_t loadObj_linkimpl(uint32_t objRefPtr, uint32_t* charDefPtr, uint32_t pool, uint32_t linkGroup, uint32_t geo,
                         uint32_t mode);

// GAMECORE 0x40128B80 -- body in stage_area_queries.h.
// SIGNED: the -1 parked in v0 at 0x40128BA0 reaches the caller sign-extended.
int32_t GetStageAreaNumberByPos(void* pos);

extern int32_t DldSysUndefSymbol;

// Exact port of countLockedRecordNodes (RETAIL GAMECORE 0x401B6018)
// Name invented: not in the binary
// UPGRADED: mods -- countLockedRecordNodes is hookable
inline int32_t countLockedRecordNodes(uint32_t record) {
    AOM_MOD_HOOK(countLockedRecordNodes, record);
    namespace pm = ::kernel::ps2mem;
    int32_t locked = 0;
    uint32_t node = pm::ps2ptr<SmallManagerCandidate>(record)->list10.head;
    for (int32_t n = pm::ps2ptr<SmallManagerCandidate>(record)->list10.count; n > 0; --n) {
        if (pm::ps2ptr<SmallManagerNode>(node)->locked != 0) {
            ++locked;
        }
        node = pm::ps2ptr<SmallManagerNode>(node)->next;
    }
    return locked;
}

// Exact port of countLockedListNodes (RETAIL GAMECORE 0x401B6058)
// Name invented: not in the binary
// UPGRADED: mods -- countLockedListNodes is hookable
inline int32_t countLockedListNodes(uint32_t list) {
    AOM_MOD_HOOK(countLockedListNodes, list);
    namespace pm = ::kernel::ps2mem;
    int32_t locked = 0;
    const int32_t records = pm::ps2ptr<SmallManagerCandidateList>(list)->count;
    for (int32_t r = 0; r < records; ++r) {
        const SmallManagerCandidate* const record = &pm::ps2ptr<SmallManagerCandidateList>(list)->entries04[r];
        if (record->list10.count <= 0) {
            continue;
        }
        uint32_t node = record->list10.head;
        for (int32_t n = record->list10.count; n != 0; --n) {
            if (pm::ps2ptr<SmallManagerNode>(node)->locked != 0) {
                ++locked;
            }
            node = pm::ps2ptr<SmallManagerNode>(node)->next;
        }
    }
    return locked;
}

// Exact port of findFreeNodeById (RETAIL GAMECORE 0x401B60C8)
// Name invented: not in the binary
// UPGRADED: mods -- findFreeNodeById is hookable
inline uint32_t findFreeNodeById(uint32_t manager, int32_t id) {
    AOM_MOD_HOOK(findFreeNodeById, manager, id);
    namespace pm = ::kernel::ps2mem;
    if (id == -1) {
        return 0;
    }
    for (uint32_t node = pm::ps2ptr<SmallManager>(manager)->list238.head; node != 0;
         node = pm::ps2ptr<SmallManagerNode>(node)->next) {
        if (pm::ps2ptr<SmallManagerNode>(node)->flagId == id) {
            return node;
        }
    }
    return 0;
}

// Exact port of findFreeNodeByRecord (RETAIL GAMECORE 0x401B6118)
// Name invented: not in the binary
// UPGRADED: mods -- findFreeNodeByRecord is hookable
inline uint32_t findFreeNodeByRecord(uint32_t manager, int32_t pointIndex, int32_t area) {
    AOM_MOD_HOOK(findFreeNodeByRecord, manager, pointIndex, area);
    namespace pm = ::kernel::ps2mem;
    if (pointIndex == -1 || area == -1) {
        return 0;
    }
    const uint32_t head = pm::ps2ptr<SmallManager>(manager)->list238.head;
    for (uint32_t node = head; node != 0; node = pm::ps2ptr<SmallManagerNode>(node)->next) {
        if (pm::ps2ptr<SmallManagerNode>(node)->obj != 0 &&
            pm::ps2ptr<SmallManagerNode>(node)->pointIndex == pointIndex &&
            pm::ps2ptr<SmallManagerNode>(node)->area == area) {
            return node;
        }
    }
    for (uint32_t node = head; node != 0; node = pm::ps2ptr<SmallManagerNode>(node)->next) {
        if (pm::ps2ptr<SmallManagerNode>(node)->pointIndex == pointIndex &&
            pm::ps2ptr<SmallManagerNode>(node)->area == area) {
            return node;
        }
    }
    return 0;
}

// Exact port of searchObjectsInRangeVU0 (RETAIL GAMECORE 0x401B4018)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401A0718 -- locked nodes survive a dropped record, free-list nodes are reused, parts validated before loadObj
// UPGRADED: mods -- searchObjectsInRangeVU0 is hookable
inline void searchObjectsInRangeVU0(int32_t* smallManager, int32_t centerLayoutAddr) {
    AOM_MOD_HOOK(searchObjectsInRangeVU0, smallManager, centerLayoutAddr);
    ::manager::LayoutClass* const centerLayout =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(centerLayoutAddr));
    namespace pm = ::kernel::ps2mem;
    auto U32 = [](uint32_t a) -> uint32_t& { return *pm::ps2ptr<uint32_t>(a); };
    auto nodeAt = [](uint32_t a) { return pm::ps2ptr<SmallManagerNode>(a); };
    auto pointAt = [](uint32_t a) { return pm::ps2ptr<LayoutPoint>(a); };

    int32_t* const flagLoadDone = &proximityLoadDone();
    int32_t* const flagGeoDone = &proximityGeoDone();
    int32_t* const flagAccept = &proximityAccept();
    int32_t* const flagTerminated = &smallManagerSystemLock();

    static thread_local std::uintptr_t s_stageGeoScr = ::kernel::ps2mem::createPartition(0x40, 0x10);
    static thread_local std::uintptr_t s_initScr = ::kernel::ps2mem::createPartition(0x20, 0x10);
    static thread_local std::uintptr_t s_srtScr = ::kernel::ps2mem::createPartition(0x30, 0x10);

    const uint32_t mgr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(smallManager));
    SmallManager* const work = pm::ps2ptr<SmallManager>(mgr);
    SmallManagerCandidateList* const oldList = &work->list00;
    SmallManagerCandidateList* const newList = &work->list11C;
    SmallManagerNodeList* const freeList = &work->list238;
    SmallManagerNodeList* const poolList = &work->list244;
    const uint32_t typeTable =
        pm::ps2ptr<::kernel::SheetHeader>(::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))->dataAdrs;
    auto typeEntry = [typeTable](int16_t type) {
        return pm::ps2ptr<SmallAnimalType>(typeTable + static_cast<uint32_t>(type) *
                                                           static_cast<uint32_t>(sizeof(SmallAnimalType)));
    };

    auto distSq = [&](uint32_t point) -> float {
        const float* const p = pointAt(point)->pos;
        const float* const c = pm::ps2ptr<float>(centerLayout->posPtr.addr);
        const float dx = p[0] - c[0];
        const float dy = p[1] - c[1];
        const float dz = p[2] - c[2];
        return (dx * dx + dy * dy) + dz * dz;
    };
    auto unlink = [&](SmallManagerNodeList* list, uint32_t node) -> bool {
        uint32_t prev = 0;
        for (uint32_t cur = list->head; cur != 0; cur = nodeAt(cur)->next) {
            if (cur == node) {
                if (prev != 0) {
                    nodeAt(prev)->next = nodeAt(node)->next;
                }
                if (list->head == node) {
                    list->head = nodeAt(node)->next;
                }
                if (list->tail == node) {
                    list->tail = prev;
                }
                list->count -= 1;
                return true;
            }
            prev = cur;
        }
        return false;
    };
    auto append = [&](SmallManagerNodeList* list, uint32_t node) {
        if (list->tail == 0) {
            list->head = node;
        } else {
            nodeAt(list->tail)->next = node;
        }
        nodeAt(node)->next = 0;
        list->tail = node;
        list->count += 1;
    };
    auto symbolOf = [&](uint32_t cell) -> uint32_t {
        const uint32_t off = pm::ps2ptr<pm::BackRef<void>>(cell)->back();
        return off != 0 ? U32(cell - off) : 0u;
    };
    auto isLive = [](uint32_t sym) { return sym != 0 && sym != static_cast<uint32_t>(DldSysUndefSymbol); };
    auto element = [&](uint32_t cell) -> uint32_t {
        const uint32_t sym = symbolOf(cell);
        if (!isLive(sym)) {
            return 0;
        }
        const ::kernel::SheetHeader* const header = pm::ps2ptr<::kernel::SheetHeader>(sym);
        return header->dataAdrs + pm::ps2ptr<pm::BackRef<void>>(cell)->index() * header->type->recordSize;
    };

    const float initDist = proximitySearchInitDist();
    work->lowMemory = 0;
    newList->count = 0;
    for (uint32_t k = 0; k < 10; ++k) {
        SmallManagerCandidate* const rec = &newList->entries04[k];
        rec->area = -1;
        rec->pointIndex = -1;
        rec->distSq = initDist;
        rec->point = 0;
        rec->list10.count = 0;
        rec->list10.head = 0;
        rec->list10.tail = 0;
    }

    int32_t pathObj = 0;
    int64_t group = ::kernel::isysGroupForFirst(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->pathObjGroup2)));
    while (group != 0) {
        // The host isysGroupForFirst/Next return the object data (the binary's `lw s3,0(s5)`).
        pathObj = static_cast<int32_t>(group);
        const SmallManagerObj* const obj = pm::ps2ptr<SmallManagerObj>(static_cast<uint32_t>(pathObj));
        const uint32_t layout = obj->layoutPointData.addr;
        if (layout != 0 && U32(layout) != 0) {
            for (uint32_t i = 0; i < U32(layout); ++i) {
                const uint32_t point = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
                    ::manager::getLayoutPointData(pm::ps2ptr<uint8_t>(layout), static_cast<int32_t>(i))));
                const float dist = distSq(point);
                if (typeEntry(pointAt(point)->animalType)->poolIndex != work->poolIndex) {
                    continue;
                }
                float limit = 22500.0f;
                const float radius = pointAt(point)->loadRadius;
                if (0.0f < radius) {
                    limit = radius * radius;
                }
                if (!(dist < limit)) {
                    continue;
                }
                int32_t count = newList->count;
                if (count == 0) {
                    SmallManagerCandidate* const rec = &newList->entries04[0];
                    rec->distSq = dist;
                    rec->area = obj->areaRec->area;
                    rec->point = point;
                    rec->pointIndex = static_cast<int32_t>(i);
                    newList->count += 1;
                    continue;
                }
                if (count == 10) {
                    if (newList->entries04[9].distSq < dist) {
                        continue;
                    }
                    count = 9;
                    newList->count = 9;
                }
                if (count < 0) {
                    continue;
                }
                int32_t insertIdx = 0;
                while (!(dist < newList->entries04[insertIdx].distSq) && insertIdx != count) {
                    ++insertIdx;
                }
                for (int32_t from = count - 1; insertIdx <= from; --from) {
                    std::memcpy(&newList->entries04[from + 1], &newList->entries04[from],
                                sizeof(SmallManagerCandidate));
                }
                SmallManagerCandidate* const rec = &newList->entries04[insertIdx];
                rec->area = obj->areaRec->area;
                rec->point = point;
                rec->distSq = dist;
                rec->pointIndex = static_cast<int32_t>(i);
                newList->count += 1;
            }
        }
        group = ::kernel::isysGroupForNext(group);
    }
    if (pathObj != 0) {
        ::kernel::isysGroupForExit(pathObj);
    }

    for (int32_t s = 0; s < oldList->count; ++s) {
        SmallManagerCandidate* const old = &oldList->entries04[s];
        bool kept = false;
        const int32_t newCount = newList->count;
        for (int32_t j = 0; j < newCount; ++j) {
            SmallManagerCandidate* const rec = &newList->entries04[j];
            if (rec->area == old->area && rec->pointIndex == old->pointIndex) {
                std::memcpy(&rec->list10, &old->list10, sizeof(SmallManagerNodeList));
                kept = true;
                break;
            }
        }
        if (kept) {
            continue;
        }
        const int32_t nodes = old->list10.count;
        if (nodes > 0) {
            uint32_t node = old->list10.head;
            for (int32_t t = nodes; t != 0; --t) {
                const uint32_t next = nodeAt(node)->next;
                if (nodeAt(node)->locked == 0 && node != 0 && unlink(&old->list10, node)) {
                    append(freeList, node);
                }
                node = next;
            }
        }
        if (old->list10.count <= 0) {
            continue;
        }
        SmallManagerCandidate* target = nullptr;
        int32_t count = newList->count;
        if (count < 10) {
            newList->count = count + 1;
            target = &newList->entries04[count];
        } else {
            SmallManagerCandidate* rec = &newList->entries04[0];
            for (int32_t j = 0; j < count;) {
                ++j;
                if (::gamecore::countLockedRecordNodes(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rec))) == 0) {
                    target = rec;
                    break;
                }
                count = newList->count;
                ++rec;
            }
        }
        if (target == 0) {
            continue;
        }
        std::memcpy(target, old, sizeof(SmallManagerCandidate));
        const uint32_t point = target->list10.head + static_cast<uint32_t>(offsetof(SmallManagerNode, point20));
        target->point = point;
        target->distSq = distSq(point);
    }

    const int32_t lockedTotal =
        ::gamecore::countLockedListNodes(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(newList)));
    for (int32_t pass = 0; pass < 2; ++pass) {
        int32_t running = lockedTotal;
        for (int32_t k = 0; k < newList->count; ++k) {
            SmallManagerCandidate* const rec = &newList->entries04[k];
            uint8_t* const recHost = reinterpret_cast<uint8_t*>(rec);
            const uint32_t point = rec->point;
            float limit = 22500.0f;
            const float radius = pointAt(point)->loadRadius;
            if (0.0f < radius) {
                limit = radius * radius;
            }

            int32_t want = 0;
            if (typeEntry(pointAt(point)->animalType)->spawnById == 0) {
                want = pointAt(point)->maxCount;
            } else {
                for (int32_t s = 0; s < pointAt(point)->idCount; ++s) {
                    const int32_t id = pointAt(point)->firstId + s;
                    if (id < 0x40 && (::gamecore::gexsFlagChk(rec->area, id) == 0 ||
                                      ::gamecore::smallManagerListHasId(
                                          recHost, static_cast<uint32_t>(pointAt(point)->firstId + s)) != 0)) {
                        want += (want < pointAt(point)->maxCount) ? 1 : 0;
                    }
                }
            }
            if (typeEntry(pointAt(point)->animalType)->limitByDeadBosses != 0 &&
                ::gamecore::bossStatGetDeadBossNum() < want) {
                want = static_cast<int32_t>(::gamecore::bossStatGetDeadBossNum());
            }
            const int32_t maxNodes = work->nodeCount;
            if (maxNodes < want + running) {
                want = maxNodes - running;
            }

            if (pass == 0) {
                int32_t count = rec->list10.count;
                if (want < count) {
                    const int32_t original = count;
                    const uint32_t head = rec->list10.head;
                    bool trimmed = false;
                    if (head != 0 && 1 < count) {
                        uint32_t node = nodeAt(head)->next;
                        for (int32_t t = 1;;) {
                            const uint32_t next = nodeAt(node)->next;
                            if (nodeAt(node)->locked == 0 && node != 0 && unlink(&rec->list10, node)) {
                                append(freeList, node);
                            }
                            count = rec->list10.count;
                            if (!(want < count)) {
                                want = count;
                                trimmed = true;
                                break;
                            }
                            if (!(++t < original)) {
                                break;
                            }
                            node = next;
                        }
                    }
                    if (!trimmed) {
                        const bool more = want < count;
                        want = count;
                        if (more) {
                            const uint32_t first = rec->list10.head;
                            if (nodeAt(first)->locked == 0 && first != 0) {
                                if (unlink(&rec->list10, first)) {
                                    append(freeList, first);
                                }
                                want = rec->list10.count;
                            }
                        }
                    }
                }
            } else if (*flagTerminated == 0 && rec->list10.count < want && *flagLoadDone == 0 && rec->distSq < limit) {
                uint32_t node = 0;
                int32_t id = -1;
                bool fromPool = false;
                if (typeEntry(pointAt(point)->animalType)->spawnById == 0) {
                    node = ::gamecore::findFreeNodeByRecord(mgr, rec->pointIndex, rec->area);
                    fromPool = node == 0;
                } else {
                    for (int32_t s = 0; s < pointAt(point)->idCount; ++s) {
                        const int32_t cand = pointAt(point)->firstId + s;
                        if (cand < 0x40 && ::gamecore::gexsFlagChk(rec->area, cand) == 0 &&
                            ::gamecore::smallManagerListHasId(
                                recHost, static_cast<uint32_t>(pointAt(point)->firstId + s)) == 0) {
                            id = pointAt(point)->firstId + s;
                            break;
                        }
                    }
                    if (id != -1) {
                        node = ::gamecore::findFreeNodeById(mgr, id);
                        fromPool = node == 0;
                    }
                }
                if (fromPool) {
                    const uint32_t taken = poolList->head;
                    node = 0;
                    if (taken != 0 && unlink(poolList, taken)) {
                        append(&rec->list10, taken);
                        node = taken;
                    }
                } else if (node != 0) {
                    unlink(freeList, node);
                    append(&rec->list10, node);
                }
                if (node != 0) {
                    std::memcpy(&nodeAt(node)->point20, pointAt(point), sizeof(LayoutPoint));
                    const int16_t area = static_cast<int16_t>(rec->area);
                    nodeAt(node)->area = area;
                    nodeAt(node)->flagId = id;
                    nodeAt(node)->pointIndex = static_cast<int16_t>(rec->pointIndex);
                    if (typeEntry(nodeAt(node)->point20.animalType)->spawnById != 0 &&
                        ::gamecore::tailsFlagChk(area, id) != 0) {
                        nodeAt(node)->tailsFlagSet = 1;
                    }
                    if (nodeAt(node)->stageLoadRequested == 0) {
                        nodeAt(node)->stageLoadRequested = 1;
                        int32_t& loadCount = typeEntry(nodeAt(node)->point20.animalType)->loadCount;
                        if (loadCount == 0) {
                            stagemanager_loadstage_nowait_norefcount(static_cast<unsigned long long>(
                                stagemanager_getStageNumberWithStageDataStrptr(reinterpret_cast<const uint32_t*>(
                                    ::getSmallAnimalTypeField(pm::ps2ptr<uint8_t>(node))))));
                        }
                        loadCount += 1;
                    }
                    *flagLoadDone = 1;
                }
            }
            running += want;
            running -= ::gamecore::countLockedRecordNodes(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rec)));
        }
        if (*flagAccept == 0 && pass == 1 && freeList->head != 0) {
            *flagAccept = static_cast<int32_t>(::moveActiveNodeToFreeList(work, freeList, 0, 1));
        }
    }

    if (*flagTerminated == 0) {
        for (int32_t k = 0; k < newList->count; ++k) {
            SmallManagerCandidate* const rec = &newList->entries04[k];
            const uint32_t head = rec->list10.head;
            const uint32_t point = rec->point;
            if (head == 0) {
                continue;
            }
            int32_t loaded = 0;
            for (uint32_t n = head; n != 0; n = nodeAt(n)->next) {
                if (nodeAt(n)->obj != 0) {
                    ++loaded;
                }
            }
            bool reachedEnd = false;
            bool failed = false;
            for (uint32_t node = head; node != 0; node = nodeAt(node)->next) {
                failed = false;
                if (*flagGeoDone != 0 || nodeAt(node)->obj != 0) {
                    continue;
                }
                if (stagemanager_checkstageAlreadyLoadedByStrptr(
                        reinterpret_cast<const uint32_t*>(::getSmallAnimalTypeField(pm::ps2ptr<uint8_t>(node)))) == 0) {
                    continue;
                }
                reachedEnd = true;
                const float remain =
                    static_cast<float>(static_cast<uint32_t>(::kernel::iosGetMallocRootPtnRemainSize()));
                if (!(1258291.1f < remain)) {
                    work->lowMemory = 1;
                    break;
                }
                const uint32_t field = static_cast<uint32_t>(
                    reinterpret_cast<uintptr_t>(::getSmallAnimalTypeField(pm::ps2ptr<uint8_t>(node))));
                const uint32_t def = element(field);
                const uint32_t partSym = symbolOf(def + 4u);
                const uint32_t table = isLive(partSym) ? pm::ps2ptr<::kernel::SheetHeader>(partSym)->dataAdrs : 0u;
                if (table == 0) {
                    break;
                }
                const uint32_t tableSym = symbolOf(table);
                if (!isLive(tableSym) || pm::ps2ptr<::kernel::SheetHeader>(tableSym)->dataAdrs == 0) {
                    break;
                }
                const ::kernel::SheetHeader* const tableHeader = pm::ps2ptr<::kernel::SheetHeader>(tableSym);
                const uint32_t parts0 = tableHeader->dataAdrs;
                int32_t parts = static_cast<int32_t>(tableHeader->count);
                if (!(parts < 3)) {
                    parts = 2;
                }
                bool valid = true;
                for (int32_t p = 0; p < parts; ++p) {
                    if (element(parts0 + static_cast<uint32_t>(sizeof(StageLayout)) * static_cast<uint32_t>(p) +
                                static_cast<uint32_t>(offsetof(StageLayout, gameObjectRef))) == 0) {
                        valid = false;
                        break;
                    }
                }
                if (!valid || parts <= 0) {
                    break;
                }
                float* const initPos = reinterpret_cast<float*>(s_initScr);
                float* const initQuat = reinterpret_cast<float*>(s_initScr + 0x10);
                float* const ofsV = reinterpret_cast<float*>(s_srtScr);
                float* const quatV = reinterpret_cast<float*>(s_srtScr + 0x10);
                float* const sclV = reinterpret_cast<float*>(s_srtScr + 0x20);
                for (int32_t p = 0; p < parts; ++p) {
                    const uint32_t part =
                        parts0 + static_cast<uint32_t>(sizeof(StageLayout)) * static_cast<uint32_t>(p);
                    const StageLayout* const partObj = pm::ps2ptr<StageLayout>(part);
                    const uint32_t objRef = element(part + static_cast<uint32_t>(offsetof(StageLayout, gameObjectRef)));
                    std::memcpy(initPos, pointAt(point)->pos, 16);
                    initQuat[0] = 0.0f;
                    initQuat[1] = 0.0f;
                    initQuat[2] = 0.0f;
                    initQuat[3] = 1.0f;
                    uint32_t geo = 0;
                    if (nodeAt(node)->obj != 0) {
                        getStageLayoutGeometryPointer(
                            static_cast<uint32_t>(s_stageGeoScr), static_cast<uint32_t>(nodeAt(node)->obj),
                            part + static_cast<uint32_t>(offsetof(StageLayout, parentAttachRef)));
                        geo = static_cast<uint32_t>(s_stageGeoScr);
                    } else {
                        const uint32_t initWord = typeEntry(pointAt(point)->animalType)->initFunc;
                        if (initWord != 0) {
                            geo = aomcc_smallAnimal_execInitFunc(
                                initWord, initPos, initQuat, reinterpret_cast<uint8_t*>(s_stageGeoScr), point, loaded);
                            if (typeEntry(pointAt(point)->animalType)->requireInitGeometry != 0 && geo == 0) {
                                failed = true;
                                break;
                            }
                        }
                    }
                    sclV[0] = partObj->scaleX;
                    sclV[1] = partObj->scaleY;
                    sclV[2] = partObj->scaleZ;
                    sclV[3] = 1.0f;
                    ofsV[0] = -partObj->posX;
                    std::memcpy(&ofsV[1], &partObj->posY, 4);
                    ofsV[2] = -partObj->posZ;
                    ofsV[3] = 1.0f;
                    ::kernel::GetQuaternionByDegEulerYXZ(quatV, partObj->rotXDeg, -partObj->rotYDeg, partObj->rotZDeg);

                    uint32_t block[15] = {};
                    block[1] = static_cast<uint32_t>(s_srtScr);
                    block[2] = static_cast<uint32_t>(s_srtScr + 0x10);
                    block[3] = static_cast<uint32_t>(s_srtScr + 0x20);
                    block[4] = partObj->useCameraTarget;
                    block[5] = element(part + static_cast<uint32_t>(offsetof(StageLayout, focusSkeletonRef)));
                    block[6] = reinterpret_cast<const uint32_t&>(partObj->cameraEyeDistance);
                    block[7] = partObj->unused_44;
                    block[8] = geo;
                    block[11] = 1;
                    block[12] = partObj->initialMotionStartTime;
                    if (p == 0) {
                        block[0] = cell::kernel::ZeroPoint;  // ZeroPoint
                        block[1] = static_cast<uint32_t>(s_initScr);
                        block[2] = static_cast<uint32_t>(s_initScr + 0x10);
                    }
                    const int32_t obj = loadObj_linkimpl(
                        objRef, block, ::kernel::rootPtn,
                        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->rootScriptGroup)), 0u,
                        4u);
                    if (p != 0) {
                        nodeAt(node)->secondPartObj = obj;
                    } else {
                        nodeAt(node)->obj = obj;
                        if (obj == 0) {
                            break;
                        }
                    }
                }
                break;
            }
            if (reachedEnd && !failed) {
                *flagGeoDone = 1;
            }
        }
    }

    std::memcpy(oldList, newList, sizeof(SmallManagerCandidateList));
}

}  // namespace gamecore
