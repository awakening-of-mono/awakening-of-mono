#include "../character/character_class_struct.h"
#include "../collision/collision_finder_hit_struct.h"
inline void updateWindGeo(int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t);  // 0x402824E8
inline void updateVolumeShapePQSGeo(int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t,
                                    void (*callbackFnPtr)(int32_t, int32_t));                       // 0x40285CA8
inline void updateCamVibGeo(uint8_t*, uint8_t*, int32_t, uint8_t*, uint8_t*, int32_t);              // 0x40288140
inline void updateSEGeo(int32_t, int32_t, int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t);   // 0x40282C00
inline void update_camera_region_geometry(void*, void*, int32_t, void*, int32_t);                   // 0x402888B8
inline int32_t add_object_animation_camera_region(int32_t param1, int32_t param2, int32_t param3);  // 0x402DC6D0
void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, int32_t obj, int32_t zero, void* quat,
                                    void* vec);                              // 0x402ACB68
inline int32_t SequenceKickWind(int32_t windId, int32_t geoPtr);             // 0x402E2060
inline int32_t SequenceKickWindBox(int32_t windId, int32_t geoPtr);          // 0x402E2110
inline int32_t SequenceKickWindVolumeShape(int32_t windId, int32_t geoPtr);  // 0x402E21C0
inline int32_t updateParticleGeoAndKick(int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
inline int32_t updateParticleDissolveGeoAndKick(int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
inline int32_t kickCameraVibrationAtGeo(uint8_t* quatPtr, int32_t obj, int32_t zero);
inline int32_t callWithAxisRotatedGeoState(int32_t (*callback)(int32_t, int32_t, int32_t, int32_t, uint8_t*), int32_t,
                                           int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t);
// Manager scope on purpose: the body is `extern "C" inline` inside namespace manager
// (game_util/position.h), see the note at animation/update_object_geo.h.
extern "C" inline std::int32_t kickEffect(std::int32_t animeNode, std::int32_t obj, std::int32_t parentObj,
                                          std::int32_t linkGroup, std::uint8_t* transform);  // 0x40288B18

// Exact port of StartAnimationSubObjInfinitePart (PREVIEW MANAGER 0x40280D50)
// UPGRADED: mods -- StartAnimationSubObjInfinitePart is hookable
// t0 is never read.  kf is the caller's frame (a PS2 word), so it stays int32_t.
inline int32_t StartAnimationSubObjInfinitePart(int32_t childEntryGroup, int32_t subObj, int32_t cleanupObj,
                                                int32_t lwsObj, int32_t t0, int32_t type, int32_t kf,
                                                int32_t resource) {
    AOM_MOD_HOOK(StartAnimationSubObjInfinitePart, childEntryGroup, subObj, cleanupObj, lwsObj, t0, type, kf, resource);
    // sp+0x10..sp+0x5F: SequenceKickWind* take sp+0x10 as a 4-byte word.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0x60, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_frame);
    const int32_t spW = static_cast<int32_t>(static_cast<uint32_t>(s_frame));

    // Types 4, 48 and 47 each inline this block byte-identically (0x40280DC8, 0x40280E40, 0x40280EBC).
    auto kickBlock = [&]() {
        ::manager::LayoutClass* const lc =
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subObj)));
        int32_t* const info = reinterpret_cast<int32_t*>(sp + 0x10);
        info[0] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&lc->collisionEnable));
        info[1] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&lc->rootPos[2]));
        info[2] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&lc->rootPos[0]));
        info[3] = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&lc->rootPos[1]));
        SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(sp + 0x20), subObj, 0,
                                       const_cast<float*>(::IdentityQuaternion), const_cast<float*>(::ZeroPoint));
    };

    int32_t result = 0;
    switch (type) {
    case ::manager::kAnimTrackParticle:
        result = updateParticleGeoAndKick(subObj, lwsObj, lwsObj, kf + 16, resource, cleanupObj);
        break;
    case ::manager::kAnimTrackWind:
        updateWindGeo(subObj, lwsObj, 0, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(kf)), resource, 1);
        kickBlock();
        result = SequenceKickWind(resource, spW + 0x10);
        break;
    case ::manager::kAnimTrackCameraVibration:
        updateCamVibGeo(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subObj)),
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lwsObj)), 0,
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(kf + 16)),
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(resource)), 1);
        result =
            kickCameraVibrationAtGeo(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(resource)), subObj, 0);
        break;
    case ::manager::kAnimTrackEffectSe:
        updateSEGeo(0, subObj, lwsObj, lwsObj, 0, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(kf + 16)),
                    resource, 1);
        // Reloc-named operands: &kickEffect 0x40288B18, IdentityQuaternion 0x40032FF0, ZeroPoint
        // 0x40033070 (the ninth argument, at the callee's sp+192).
        result = callWithAxisRotatedGeoState(&kickEffect, resource, subObj, lwsObj, childEntryGroup, subObj, 0,
                                             static_cast<std::int32_t>(cell::kernel::IdentityQuaternion),
                                             static_cast<std::int32_t>(cell::kernel::ZeroPoint));
        break;
    case ::manager::kAnimTrackCameraRegionSphere:
    case ::manager::kAnimTrackCameraRegionBox:
    case ::manager::kAnimTrackCameraRegionCylinder:
    case ::manager::kAnimTrackCameraRegionEllipsoid:
        update_camera_region_geometry(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(subObj)),
                                      ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lwsObj)), 0,
                                      ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(kf)), type);
        add_object_animation_camera_region(subObj, resource, type);
        break;
    case ::manager::kAnimTrackParticleDissolve:
        result = updateParticleDissolveGeoAndKick(subObj, lwsObj, lwsObj, kf + 16, resource, cleanupObj);
        break;
    case ::manager::kAnimTrackWindVolumeShape:
        updateVolumeShapePQSGeo(subObj, lwsObj, 0, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(kf)),
                                resource, 1, nullptr);
        kickBlock();
        result = SequenceKickWindVolumeShape(resource, spW + 0x10);
        break;
    case ::manager::kAnimTrackWindBox:
        updateWindGeo(subObj, lwsObj, 0, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(kf)), resource, 1);
        kickBlock();
        result = SequenceKickWindBox(resource, spW + 0x10);
        break;
    default:
        break;
    }
    return result;
}

inline void charrootdyn_getLocalOffsetFromParentGP(float* outputVec, const float* quatPtr, const float* inputVec,
                                                   const float* helperParam);  // 0x4025CCF8
int32_t GetGeometryPointerObject(::manager::GeometryPointer* geom);
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);
int32_t charrootdyn_getNipPlaneStatus(float* out, ::manager::CharacterClass* charClass,
                                      ::manager::GeometryPointer* geoPtr);
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
// GetGeometryPointerObject (uint8_t* param) declared below at namespace scope
inline int32_t GetCollisionDBCurrentPointOnLastPlane(float* outPoint, const int32_t* collisionDB,
                                                     const float* currentPoint);
// ParentLayoutObj declared below (0x4026f5f0) with (int32_t, void*) — PS2 int-as-pointer
void GetGeometryPointerSurfaceAttribute(uint64_t* out, const ::manager::GeometryPointer* geo);
// GetGeometryPointerSurfaceSlopeDegree (0x402AC700): ONE argument, returns a FLOAT in f0
// (it tail-calls `j 0x402ae3c8` GetPlaneSlopeDegree, whose result is the degrees value).
// The `ref` parameter and the void return both had no source in the binary.
float GetGeometryPointerSurfaceSlopeDegree(::manager::GeometryPointer* geo);
void GetPlaneZTopYPlaneCoordQuaternion(float* out, const float* plane);
float GetTurnYAngleFromGlobalDir(const float* quat, const float* refDir);
void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);

// UNRECOVERABLE: the POSITION of the float parameter in this parameter list is not decidable
//   from the binary: five GPR arguments (a0..a3, t0) and one FP argument (f12) come from
//   independent EABI pools, so every interleaving compiles identically on the PS2.
//   CHOICE, tie-breaker "keep existing call sites consistent": scale LAST, as the preview
//   signature had it. The pools are NOT independent on x64, so every call site must agree.
// Exact port of charrootdyn_setkeepcolhitstatus (RETAIL MANAGER 0x4025C050)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025BF78 -- keepRec (t0) overrides entry and hit when its +0x30 flag is set
// UPGRADED: mods -- charrootdyn_setkeepcolhitstatus is hookable
inline void charrootdyn_setkeepcolhitstatus(uint8_t* charClassRaw, const int32_t* parentObjPtr, const float* basePos,
                                            const float* hitVec, const uint8_t* keepRec, float scale) {
    AOM_MOD_HOOK(charrootdyn_setkeepcolhitstatus, charClassRaw, parentObjPtr, basePos, hitVec, keepRec, scale);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    using namespace vu0;

    if (charClass->keepColHit != 0) {
        charClass->keepColHit = 0;
        DeleteTwoWayLink(
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&charClass->keepColHitLink))));
    }
    charClass->keepColHitFromRecord = 0;
    const ::manager::BossDBInfo* const keep = reinterpret_cast<const ::manager::BossDBInfo*>(keepRec);
    charClass->keepColHitFromRecord = keep->found;

    const bool kept = keep->found != 0;
    const int32_t* const entry = kept ? keep->hit.collResult : parentObjPtr;
    const float* const hit = kept ? keep->hit.plane : hitVec;

    uint8_t* const layoutClass =
        reinterpret_cast<uint8_t*>(GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(entry[0]))));
    AddTwoWayLinkNext(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(layoutClass + offsetof(::manager::LayoutClass, vColLinks))),
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(&charClass->keepColHitLink))));
    charClass->keepColHit = 1;
    charClass->keepColHitObject = entry[0];
    charClass->keepColHitSurface = entry[1];

    // vmul.xyz then vaddbc.x.y / vaddbc.x.z: the sum lands in .x only, no W term.
    const vec4f h = load(hit);
    const float lenSq = (h.x * h.x + h.y * h.y) + h.z * h.z;
    const float delta = lenSq - 1.0f;
    float finalScale = scale;
    const bool normalize = (delta < 0.0f) ? !(-0.01f < delta) : !(delta < 0.01f);
    if (normalize) {
        finalScale = scale * (::vu0::ps2_div(1.0f, ::vu0::ps2_sqrt(lenSq)));
    }

    const vec4f scaled = vmulbc_xyz_x(h, qmtc2(finalScale));
    const vec4f base = load(basePos);
    vec4f fallOffset = base;
    fallOffset.x = base.x - scaled.x;
    fallOffset.y = base.y - scaled.y;
    fallOffset.z = base.z - scaled.z;
    store(charClass->keepColHitPos, fallOffset);
}
