#pragma once
#include "../game_util/game_util_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "entity_transform_state_machine.h"
#include "ai_util/animal_work_struct.h"
#include "../path/user_path_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "small_manager_work_struct.h"

void* entityTransformStateMachine(::gamecore::KitePathWork* entity, int32_t state);  // GAMECORE 0x4019B658

namespace gamecore {

void* getPointDataByAreaIdx(::gamecore::UserPathWork* obj, uint32_t idx,
                            int32_t areaType);  // GAMECORE

void Kite_SetKiteObj(::gamecore::KitePathWork* kiteWork, std::int32_t obj);

// --- Kite_InitKitePathWork (eagle path initialization) ---

extern "C" std::int32_t* getSObjNode(std::int32_t obj);

inline void Kite_InitSpecialPathWork(float* layout);  // wildlife/small_kite_special_path.h

// Exact port of Kite_InitKitePathWork (RETAIL GAMECORE 0x401AB690)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019B0B0 -- no +0x08 store; tail-calls Kite_InitSpecialPathWork on +0x1F0
// UPGRADED: mods -- Kite_InitKitePathWork is hookable
inline void Kite_InitKitePathWork(float radius, float height, std::int32_t* workRaw, std::int32_t obj) {
    AOM_MOD_HOOK(Kite_InitKitePathWork, radius, height, workRaw, obj);
    ::gamecore::KitePathWork* const work = reinterpret_cast<::gamecore::KitePathWork*>(workRaw);
    KitePathWork* const pw = work;
    const std::int32_t* const node = getSObjNode(obj);
    pw->animalId = -1;
    pw->userPathId = -1;
    if (node != nullptr) {
        const std::uint32_t tableBase = ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(
                                            ::kernel::xff_import::resolveImport("SH_SmallAnimalTypeDEFAULT"))
                                            ->dataAdrs;
        if (tableBase != 0u) {
            const std::int32_t typeIdx = reinterpret_cast<const SmallManagerNode*>(node)->point20.animalType;
            const std::uint32_t rec = tableBase + static_cast<std::uint32_t>(typeIdx) * 0x34u;
            pw->userPathId = ::kernel::ps2mem::ps2ptr<const SmallAnimalType>(rec)->userPathId;
        }
    }

    // Kite_InitKitePathPoint inlined; vf0 is (0,0,0,1).
    for (int i = 0; i < 6; ++i) {
        KitePathPoint* const p = &pw->childPoints[i];
        p->pos[0] = 0.0f;
        p->pos[1] = 0.0f;
        p->pos[2] = 0.0f;
        p->pos[3] = 1.0f;
        p->action = 0;
        p->areaType = -1;
        p->pointIdx = -1;
    }
    pw->childOfs[0] = 0.0f;
    pw->childOfs[1] = 0.0f;
    pw->childOfs[2] = 0.0f;
    pw->childOfs[3] = 1.0f;
    pw->childRadius = radius;
    pw->childHeight = height;
    pw->childArrived = 0;
    pw->pointArrived = 0;
    pw->childObj = obj;
    pw->leaderObj = obj;
    for (int i = 0; i < 4; ++i) {
        KitePathPoint* const p = &pw->leaderPoints[i];
        p->pos[0] = 0.0f;
        p->pos[1] = 0.0f;
        p->pos[2] = 0.0f;
        p->pos[3] = 1.0f;
        p->pointIdx = -1;
        p->action = 0;
        p->areaType = -1;
    }
    pw->gridCell = 4;
    pw->leaderRadius = radius;
    pw->leaderHeight = height;
    pw->leaderArrived = 0;
    pw->leaderOfs[0] = 0.0f;
    pw->leaderOfs[1] = 0.0f;
    pw->leaderOfs[2] = 0.0f;
    pw->leaderOfs[3] = 1.0f;
    // Ten words cleared downward from +0x1E0.
    for (int i = 9; i >= 0; --i)
        pw->eventIds[i] = 0;
    Kite_InitSpecialPathWork(pw->specialLayout.pos);
}

inline ::gamecore::PassageWork* getPassageWork(void* pathWork, uint32_t index);
// Exact port of Kite_GetPassageWork (RETAIL GAMECORE 0x401AC028)
// UPGRADED: mods -- Kite_GetPassageWork is hookable
inline void Kite_GetPassageWork(int32_t obj, uint8_t* pathWork, ::gamecore::KitePathWork* kiteWork,
                                ::gamecore::KitePathWork* dest, bool flag) {
    AOM_MOD_HOOK(Kite_GetPassageWork, obj, pathWork, kiteWork, dest, flag);
    ::gamecore::UserPathWork* const pathWorkObj = reinterpret_cast<::gamecore::UserPathWork*>(pathWork);
    // `obj` is the isysGetThisSubThread handle the callers place in a0.  The binary overwrites a0
    // because the call sites fill the slot.  See the ARITY note above.
    const KitePathWork* const src = kiteWork;
    KitePathWork* const d = dest;

    ::gamecore::PassageWork* pw0 = nullptr;
    ::gamecore::PassageWork* pw1 = nullptr;
    if (pathWork != nullptr) {
        pw0 = getPassageWork(pathWork, 0);
        pw1 = getPassageWork(pathWork, 1);
    }

    // sp+0x00..0x3F: the two candidate path points.  (sp+0x40..0x77 is the register save area.)
    // UNRECOVERABLE: on the getPointDataByAreaIdx path the binary never writes sp+0x1C / sp+0x3C
    // (the candidates' +0x1C), yet copies them out with the rest; they hold whatever an earlier call
    // left on the PS2 stack. CHOICE: zero. Tie-breaker: the value a fresh frame holds, and it keeps
    // the host deterministic (an uninitialised host frame changed with every stack-layout change).
    alignas(16) KitePathPoint cand[2] = {};

    for (KitePathPoint& c : cand) {
        c.pos[0] = 0.0f;
        c.pos[1] = 0.0f;
        c.pos[2] = 0.0f;
        c.pos[3] = 1.0f;
        c.pointIdx = -1;
        c.action = 0;
        c.areaType = -1;
    }

    if (pw0 != nullptr && d->userPathId >= 0) {
        void* const pt = getPointDataByAreaIdx(pathWorkObj, static_cast<uint32_t>(pw0->pointIdx), pw0->areaIdx);
        if (pt == nullptr)
            return;
        std::memcpy(cand[0].pos, pt, 16);
        cand[0].pointIdx = pw0->pointIdx;
        cand[0].areaType = pw0->areaIdx;
        if (src->animalId == ::gamecore::kAnimalKiteAdvertise) {
            cand[0].action = 0;
        } else {
            cand[0].action = static_cast<const ::gamecore::UserPathPointData*>(pt)->eventId;
        }
    } else {
        if (src->animalId == ::gamecore::kAnimalKiteAdvertise)
            return;
        const uint8_t* s;
        if (flag) {
            s = reinterpret_cast<uint8_t*>(::entityTransformStateMachine(kiteWork, 0));
        } else {
            s = reinterpret_cast<const uint8_t*>(&src->leaderPoints[0]);
        }
        if (s != nullptr)
            std::memcpy(&cand[0], s, sizeof(KitePathPoint));
    }

    if (pw1 != nullptr && d->userPathId >= 0) {
        void* const pt = getPointDataByAreaIdx(pathWorkObj, static_cast<uint32_t>(pw1->pointIdx), pw1->areaIdx);
        if (pt == nullptr)
            return;
        std::memcpy(cand[1].pos, pt, 16);
        cand[1].pointIdx = pw1->pointIdx;
        cand[1].areaType = pw1->areaIdx;
        if (src->animalId == ::gamecore::kAnimalKiteAdvertise) {
            cand[1].action = 0;
        } else {
            cand[1].action = static_cast<const ::gamecore::UserPathPointData*>(pt)->eventId;
        }
    } else {
        const uint8_t* s;
        if (flag) {
            s = reinterpret_cast<uint8_t*>(::entityTransformStateMachine(kiteWork, 1));
        } else {
            s = reinterpret_cast<const uint8_t*>(&src->leaderPoints[1]);
        }
        if (s != nullptr)
            std::memcpy(&cand[1], s, sizeof(KitePathPoint));
    }

    const int32_t destSlot50Lo = d->childPoints[2].pointIdx;

    const KitePathPoint a = cand[0];
    const KitePathPoint b = cand[1];

    if (destSlot50Lo == -1)
        d->childPoints[2] = a;
    if (d->childPoints[3].pointIdx == -1)
        d->childPoints[3] = b;
    if (d->childPoints[0].pointIdx == -1)
        d->childPoints[0] = a;
    if (d->childPoints[1].pointIdx == -1)
        d->childPoints[1] = b;

    if (flag) {
        d->childPoints[0] = a;
        d->childPoints[1] = b;
        d->childPoints[2] = a;
        d->childPoints[3] = b;
        d->leaderArrived = 0;
        d->childArrived = 0;
        return;
    }

    // Every test below is the same two-word shape: a destination slot "names" the candidate when
    const int32_t aHi = a.areaType, aLo = a.pointIdx;
    const int32_t bHi = b.areaType, bLo = b.pointIdx;

    if (!(aHi == d->childPoints[2].areaType && aLo == d->childPoints[2].pointIdx)) {
        if (aHi == d->childPoints[0].areaType && aLo == d->childPoints[0].pointIdx)
            d->childPoints[1] = b;
    }

    if (d->childArrived != 0) {
        if (aHi == d->childPoints[0].areaType && aLo == d->childPoints[0].pointIdx) {
            d->childPoints[0] = b;
        } else if (d->childPoints[1].areaType == aHi && d->childPoints[1].pointIdx == aLo) {
            if (!(d->childPoints[0].areaType == d->childPoints[1].areaType &&
                  d->childPoints[1].pointIdx == d->childPoints[0].pointIdx)) {
                d->childPoints[0] = a;
                d->childPoints[1] = b;
            }
        }
    }

    if (d->childPoints[0].areaType == aHi && d->childPoints[0].pointIdx == aLo) {
        d->childPoints[2] = a;
        d->childPoints[3] = b;
        d->leaderArrived = 0;
        d->childArrived = 0;
        return;
    }
    if (d->childPoints[0].areaType == bHi && d->childPoints[0].pointIdx == bLo) {
        d->childPoints[2] = a;
        d->childPoints[3] = b;
        d->leaderArrived = 0;
        d->childArrived = 0;
        return;
    }
    if (d->childPoints[1].areaType == aHi && d->childPoints[1].pointIdx == aLo) {
        d->childPoints[2] = a;
        d->childPoints[3] = b;
        d->leaderArrived = 0;
        d->childArrived = 0;
        return;
    }
    if (d->childPoints[4].pointIdx == -1 || d->childPoints[5].pointIdx == -1) {
        d->childPoints[0] = a;
        d->childPoints[1] = b;
        d->childPoints[2] = a;
        d->childPoints[3] = b;
        d->leaderArrived = 0;
        d->childArrived = 0;
        return;
    }
    // eight `ld` before all eight `sd`; source and destination are disjoint, so the order is
    // unobservable.
    d->childPoints[0] = d->childPoints[4];
    d->childPoints[1] = d->childPoints[5];
    d->childPoints[2] = a;
    d->childPoints[3] = b;
    d->leaderArrived = 0;
    d->childArrived = 0;
}

inline int32_t Kite_CmpPathPoint(const int32_t* a, const int32_t* b);
}  // namespace gamecore
