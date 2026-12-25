#include "../../manager/render/particle_sprite_includes.h"  // manager:: render/camera helpers visible

// --- bodies-exist-but-not-in-TU / signature-mismatch forwarders ---

namespace manager {

void isysAddGroupWithLinkParam(int obj, int groupId, int p3, int p4) {  // 0x40018ad0
    ::kernel::isysAddGroupWithLinkParam(obj, groupId, p3, p4);
}

}  // namespace manager

#include "../../manager/character/set_character_obj_demo_cut_finish_flag.h"

// --- E) Force-emit InitCharacterObj-subtree helpers whose COMDAT block-scope externs suppress: address-of forces emission. ---
//
// It must go through an external-linkage function with a volatile sink; MSVC discards an anonymous-namespace array with its initializers.
namespace manager {
void _drawDispatchForceEmit();  // defined in the DRAW-DISPATCH ACTIVATION block below
volatile const void* _chartest_force_emit_sink = nullptr;
void _chartestForceEmit() {
    static const void* const tbl[] = {
        reinterpret_cast<const void*>(&CharacterClassMalloc),
        reinterpret_cast<const void*>(&InitScriptControlButtonCallBack),
        reinterpret_cast<const void*>(&CharaCtrlResetCtrlStatus),
        reinterpret_cast<const void*>(&InitMotionBoolInfo),
        reinterpret_cast<const void*>(&OptimizeMotionOrient),
        reinterpret_cast<const void*>(&resetExpressionLocalHeightDiff),
        reinterpret_cast<const void*>(&GetScriptObjWorkSize),             // exec_script.h
        reinterpret_cast<const void*>(&InitCollisionFinder),
        // InitCollisionEdgeLinkDB is bridged below (collision.h is not includable); ForceAcceptMotion's cast pins the surviving body.
        reinterpret_cast<const void*>(
            static_cast<int32_t (*)(float, uint8_t*, int32_t)>(&ForceAcceptMotion)),
    };
    for (const void* p : tbl) {
        _chartest_force_emit_sink = p;
    }
    _drawDispatchForceEmit();  // keep the draw-subtree leaf COMDATs alive too
    _dyncloseForceEmit();      // dyn-closure: force the GetWindVector/GetPlaneFittingPoint/
                               // interpCharacterMotionQuat COMDATs (gated; sole call site)
    // Collision-core COMDAT force-emit.
    {
        const void* coll_tbl[] = {
            reinterpret_cast<const void*>(
                static_cast<std::int32_t (*)(std::uint8_t*, const float*, const float*, std::int32_t*)>(
                    &manager::ClipCollisionDB)),
            reinterpret_cast<const void*>(
                static_cast<std::int32_t (*)(float*, const std::int32_t*, const float*, std::int32_t)>(
                    &manager::transformCollisionPoint)),
            reinterpret_cast<const void*>(
                static_cast<std::uint32_t (*)(float, std::uint8_t*, std::uint8_t*, std::uint8_t*, std::uint8_t*,
                                              std::uint8_t*, std::uint8_t*)>(&manager::collisionMultiDepSurfBoundary)),
            reinterpret_cast<const void*>(
                static_cast<std::uint64_t (*)(float, std::int32_t*, std::int32_t*, const float*, const float*,
                                              std::uint64_t)>(&manager::testSegmentGeometryIntersection)),
            reinterpret_cast<const void*>(
                static_cast<std::int64_t (*)(unsigned char*, const float*, float*, unsigned long long, int, int, int,
                                             int)>(&manager::ClipCollisionDirectCallBackOneObj)),
            // Accessor-layer bodies odr-used only from discarded inline code.
            reinterpret_cast<const void*>(
                static_cast<std::uint32_t (*)(float, std::uint32_t*, std::uint32_t*, const float*, std::uint32_t*,
                                              std::uint64_t)>(&manager::collConstraintSolver)),
        };
        for (const void* p : coll_tbl) {
            _chartest_force_emit_sink = p;
        }
    }
}
}  // namespace manager
