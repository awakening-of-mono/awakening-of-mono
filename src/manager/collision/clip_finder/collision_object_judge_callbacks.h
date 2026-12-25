#include "../../geometry/layout_class_struct.h"
// Exact port of CollisionObjectJudgeCallbackExceptPluralObj (PREVIEW MANAGER 0x402A3260):
// UPGRADED: mods -- CollisionObjectJudgeCallbackExceptPluralObj is hookable
inline int32_t CollisionObjectJudgeCallbackExceptPluralObj(void* objPtr, void* exceptListPtr) {
    AOM_MOD_HOOK(CollisionObjectJudgeCallbackExceptPluralObj, objPtr, exceptListPtr);
    const int32_t obj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(objPtr));
    const int32_t* exceptList = reinterpret_cast<const int32_t*>(exceptListPtr);
    int32_t count = exceptList[0];
    for (int32_t i = 0; i < count; i++) {
        if (obj == exceptList[1 + i])
            return 0;  // reject
    }
    return 1;  // allow
}

// Exact port of CollisionObjectJudgeCallbackExceptDescendPluralObj (PREVIEW MANAGER 0x402A32A8)
// UPGRADED: mods -- CollisionObjectJudgeCallbackExceptDescendPluralObj is hookable
inline int32_t CollisionObjectJudgeCallbackExceptDescendPluralObj(void* objPtr, void* exceptListPtr) {
    AOM_MOD_HOOK(CollisionObjectJudgeCallbackExceptDescendPluralObj, objPtr, exceptListPtr);
    const int32_t obj = static_cast<int32_t>(reinterpret_cast<uintptr_t>(objPtr));
    const int32_t* exceptList = reinterpret_cast<const int32_t*>(exceptListPtr);
    int32_t count = exceptList[0];
    for (int32_t i = 0; i < count; i++) {
        int32_t exceptObj = exceptList[1 + i];
        if (exceptObj == 0)
            continue;
        int32_t current = obj;
        while (current != 0) {
            if (current == exceptObj)
                return 0;  // is descendant — reject
            ::manager::LayoutClass* const lcObj = ::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current)));  // 0x402A3300
            uint8_t* lc = reinterpret_cast<uint8_t*>(lcObj);
            current = 0;
            if (lc != 0) {
                current = static_cast<int32_t>(lcObj->aliasTarget.addr);  // 0x402A3314
                if (current == 0)
                    current = ::manager::GetLayoutParentObj(lc);  // 0x402A3320
            }
        }
    }
    return 1;
}

int64_t collisionEdgeIntersectionTest(float* workPt, const float* p2, const float* startBlk, int32_t edge,
                                      const float* ctl);

inline int64_t collisionEdgeIntersectionTest(float* workPt, const float* p2, const float* startBlk, int32_t edge,
                                             const float* ctl);
// Exact port of ClipEdgeLinkDBFinder (PREVIEW MANAGER 0x4029EAF8)
// UPGRADED: mods -- ClipEdgeLinkDBFinder is hookable
// UNRECOVERABLE: f12's position among the GPR args (cross-pool); placed LAST.  p2 (a1)
// is forwarded verbatim to the edge test's a1.
inline bool ClipEdgeLinkDBFinder(float* workPt, int32_t p2, const float* start, int32_t edgeLinkDB, float f12) {
    AOM_MOD_HOOK(ClipEdgeLinkDBFinder, workPt, p2, start, edgeLinkDB, f12);
    // Block-scope extern kept to dodge the cross-fragment C2556; types now match the
    // faithful definition (0x4029A3B0): a0=workPt OUT (2 quads on hit),
    // a1=p2, a2=startBlk quad, a3=edge record arena addr, t0=ctl quad {0,f12,0,0}.

    int32_t hits = 0;  // s3
    const ::manager::CollisionEdgeLinkDB* const edgeLinkDBObj =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionEdgeLinkDB>(static_cast<uint32_t>(edgeLinkDB));
    const int32_t count = edgeLinkDBObj->entryCount;                    // @0x400eeb34
    int32_t entry = static_cast<int32_t>(edgeLinkDBObj->entries.addr);  // @0x400eeb3c
    if (count == 0)
        return false;  // beq @0x400eeb38

    alignas(16) float ctl[4];          // sp+0x10 (s5)
    std::memset(ctl, 0, 16);           // jal memset @0x400eeb4c
    alignas(16) float startBlk[4];     // sp+0
    std::memcpy(startBlk, start, 16);  // lq/sq @0x400eeb54/60
    ctl[1] = f12;                      // swc1 f20,20(sp) @0x400eeb58
    if (count <= 0)
        return false;  // blez (SIGNED) @0x400eeb5c

    for (int32_t i = 0; i < count; ++i, entry += 0x14) {  // bne/delay @0x400eeb94/98
        const int64_t r = collisionEdgeIntersectionTest(
            workPt, ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(p2)), startBlk, entry,
            ctl);                               // jal @0x400eeb78
        if (r != 0) {                           // beq @0x400eeb80
            ++hits;                             // @0x400eeb8c
            std::memcpy(startBlk, workPt, 16);  // lq/sq @0x400eeb88/90
        }
    }
    return hits != 0;  // sltu @0x400eeb9c
}

// Exact port of GetCollisionDBLastPointOnCurrentPlane (PREVIEW MANAGER 0x402A30F0)
// UPGRADED: mods -- GetCollisionDBLastPointOnCurrentPlane is hookable
inline void GetCollisionDBLastPointOnCurrentPlane(float* outPoint, uint8_t* collisionDB, const float* refPoint) {
    AOM_MOD_HOOK(GetCollisionDBLastPointOnCurrentPlane, outPoint, collisionDB, refPoint);
    transformCollisionPoint(outPoint, reinterpret_cast<const int32_t*>(collisionDB), refPoint,
                            /*useCurrent=*/1);
}

}  // namespace manager
