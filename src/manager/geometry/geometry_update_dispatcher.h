#pragma once

// Exact port of GetJudgeVolumeClassObjectGroup (PREVIEW MANAGER 0x4026c8a0):
//   Accesses array element from camera data structure.
//   If vol+4 != 0, returns *(vol+4) + ((*packed >> 18) & 0xfff) * 4.
int32_t GetJudgeVolumeClassObjectGroup(int vol, uint32_t* packed);

int32_t updateDamageGeo(int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t);

inline void updateCamVibGeo(uint8_t*, uint8_t*, int32_t, uint8_t*, uint8_t*, int32_t);
inline void updateClipGameLightGeo(::manager::LayoutClass* charClass, uint8_t* lightGeo, uint8_t* gameObj);
inline void updateGameLightGeo(::manager::LayoutClass* charClass, uint8_t* lightGeo, uint8_t* gameObj);
inline void updateLWSTriggerGeo(uint8_t*, int32_t, int32_t, uint8_t*, int32_t, int32_t, int32_t, int32_t);
inline void updateLightGeo(uint8_t*, uint8_t*, int32_t, uint8_t*);
inline void updateSEGeo(int32_t, int32_t, int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t);
inline void updateVolumeShapePQSGeo(int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t,
                                    void (*callbackFnPtr)(int32_t, int32_t));
inline void updateWindBoxGeo(int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t);
inline void updateWindGeo(int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t);
inline void update_camera_region_geometry(void*, void*, int32_t, void*, int32_t);

inline void updateObjectGeo(int32_t, int32_t, int32_t, uint8_t*, float, int32_t);
inline int32_t updateDamageGeo(int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t);
inline void updateWindGeo(int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t);
inline void updateWindBoxGeo(int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t);
inline void updateSEGeo(int32_t, int32_t, int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t);
inline void updateParticleGeo(int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t, uint8_t*, int32_t, uint8_t*,
                              int32_t, uint32_t, uint32_t);
inline void updateParticleDissolveGeo(int32_t, int32_t, int32_t, uint8_t*, int32_t, int32_t, uint8_t*, int32_t,
                                      uint8_t*, int32_t, uint32_t, uint32_t);
inline void updateLWSTriggerGeo(uint8_t*, int32_t, int32_t, uint8_t*, int32_t, int32_t, int32_t, int32_t);
inline void updateLightGeo(uint8_t*, uint8_t*, int32_t, uint8_t*);
inline void updateGameLightGeo(::manager::LayoutClass* charClass, uint8_t* lightGeo, uint8_t* gameObj);
inline void updateClipGameLightGeo(::manager::LayoutClass* charClass, uint8_t* lightGeo, uint8_t* gameObj);
inline void updateCamVibGeo(uint8_t*, uint8_t*, int32_t, uint8_t*, uint8_t*, int32_t);
// Exact port of geometryUpdateDispatcher (RETAIL MANAGER 0x40280118)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40277D28 -- t3 LWS def argument feeding updateObjectGeo's t2
// UPGRADED: mods -- geometryUpdateDispatcher is hookable
inline void geometryUpdateDispatcher(void* objS2,      // a0 -> s3
                                     void* lwsObj,     // a1 -> s1
                                     void* kf,         // a2 -> s2
                                     void* cameraObj,  // a3 -> t6
                                     void* s8loop,     // t0 -> s0
                                     void* s2loop,     // t1 -> s4
                                     void* decodeRef,  // t2, forwarded untouched by case 38
                                     void* lwsDef,     // t3
                                     float frame,      // f12
                                     float invFrame    // f13
) {
    AOM_MOD_HOOK(geometryUpdateDispatcher, objS2, lwsObj, kf, cameraObj, s8loop, s2loop, decodeRef, lwsDef, frame,
                 invFrame);
    // UNRECOVERABLE: whether the source prototype has the t0/t1 the case 1/5 arm stages; updateObjectGeo
    //   never reads them, and an ignored argument compiles identically. CHOSEN: omitted, matching the body.
    // UNRECOVERABLE: the CALLER below loads t0 and the callee never reads it. A callee that
    // ignores a trailing argument is byte-identical on PS2 to one that lacks it, so the source
    // prototype may have had five. Choosing FOUR -- as a choice, not a derivation -- because the
    // definition we now have reads four and this is the only call site, so the two agree.
    // Binary-verified signatures (camera/update_geo_cam_vib_light_trigger.h):
    // updateGameLightGeo: 3 args (a0,a1,a2 read), updateClipGameLightGeo: 3 args (a0,a1,a2 read)
    extern void update_camera_region_geometry(void*, void*, int32_t, void*, int32_t);

    // @0x400c7d5c: load selector from *(a2)
    int selector = *static_cast<int32_t*>(kf);

    frame = invFrame;

    if (static_cast<unsigned int>(selector - 1) >= 48u) {
        return;
    }

    // @0x400c7d70-80: jump table dispatch on (selector - 1)

    switch (selector) {
    // --- Path 1: updateObjectGeo @0x400c7d88 (cases 1, 5) ---
    case ::manager::kAnimTrackLayoutObj:
    case ::manager::kAnimTrackLayoutObjDissolve: {
        const uint32_t defFlags = static_cast<::manager::ScriptLwsorientObjDef*>(lwsDef)->flags;
        updateObjectGeo(static_cast<int32_t>(reinterpret_cast<uintptr_t>(objS2)),
                        static_cast<int32_t>(reinterpret_cast<uintptr_t>(lwsObj)), 0, static_cast<uint8_t*>(kf), frame,
                        static_cast<int32_t>((defFlags >> 1) & 1u));
        return;
    }

    // --- Path 2: updateDamageGeo @0x400c7dc0 (cases 3, 10, 13) ---
    case ::manager::kAnimTrackDamage:
    case ::manager::kAnimTrackDamageCylinder:
    case ::manager::kAnimTrackDamageBox: {
        const int32_t t0_val = static_cast<int32_t>(static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->resource);
        updateDamageGeo(static_cast<int32_t>(reinterpret_cast<uintptr_t>(objS2)),
                        static_cast<int32_t>(reinterpret_cast<uintptr_t>(lwsObj)), 0, static_cast<uint8_t*>(kf), t0_val,
                        selector);
        return;
    }

    // --- Path 3: updateWindGeo @0x400c7df8 (case 4) ---
    case ::manager::kAnimTrackWind: {
        const int32_t t0_val = static_cast<int32_t>(static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->resource);
        const int32_t t1_val = static_cast<int32_t>(
            static_cast<uint32_t>(static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->persistent));
        updateWindGeo(static_cast<int32_t>(reinterpret_cast<uintptr_t>(objS2)),
                      static_cast<int32_t>(reinterpret_cast<uintptr_t>(lwsObj)), 0, static_cast<uint8_t*>(kf), t0_val,
                      t1_val);
        return;
    }

    // --- Path 4: updateWindBoxGeo @0x400c7e30 (case 48) ---
    case ::manager::kAnimTrackWindBox: {
        // @0x400c7e30-7e64: instruction-for-instruction the same as path 3, tail-calling
        // updateWindBoxGeo (0x40282860) at 0x400c7e60.
        const int32_t t0_val = static_cast<int32_t>(static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->resource);
        const int32_t t1_val = static_cast<int32_t>(
            static_cast<uint32_t>(static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->persistent));
        updateWindBoxGeo(static_cast<int32_t>(reinterpret_cast<uintptr_t>(objS2)),
                         static_cast<int32_t>(reinterpret_cast<uintptr_t>(lwsObj)), 0, static_cast<uint8_t*>(kf),
                         t0_val, t1_val);
        return;
    }

    // --- Path 5: updateVolumeShapePQSGeo @0x400c7e68 (case 47) ---
    case ::manager::kAnimTrackWindVolumeShape: {
        uint32_t t0_val = static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->resource;
        uint32_t t1_val = static_cast<uint32_t>(static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->persistent);
        updateVolumeShapePQSGeo(static_cast<int32_t>(reinterpret_cast<uintptr_t>(objS2)),
                                static_cast<int32_t>(reinterpret_cast<uintptr_t>(lwsObj)), 0, static_cast<uint8_t*>(kf),
                                static_cast<int32_t>(t0_val), static_cast<int32_t>(t1_val), nullptr);
    }
        [[fallthrough]];

    // --- Path 6: updateSEGeo @0x400c7e88 (case 12; case 47 falls into it) ---
    case ::manager::kAnimTrackEffectSe: {
        // @0x400c7e88-7ec4: setup for updateSEGeo tail call
        void* a2_val = lwsObj;  // @0x400c7e8c: daddu a2,s1,zero
        void* t3_val = static_cast<uint8_t*>(kf) +
                       offsetof(::manager::ObjectAnimationFrame, translate);  // @0x400c7e9c: addiu t1,s2,16
        uint32_t t2_val = static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->resource;
        uint32_t t1_val = static_cast<uint32_t>(static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->persistent);
        // Args: (0, objS2, lwsObj, lwsObj, 0, kf+16, *(s8loop+8), *s8loop)
        updateSEGeo(0, static_cast<int32_t>(reinterpret_cast<uintptr_t>(objS2)),
                    static_cast<int32_t>(reinterpret_cast<uintptr_t>(lwsObj)),
                    static_cast<int32_t>(reinterpret_cast<uintptr_t>(lwsObj)), 0,
                    reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(
                        reinterpret_cast<uintptr_t>(kf) + offsetof(::manager::ObjectAnimationFrame, translate)))),
                    static_cast<int32_t>(t2_val), static_cast<int32_t>(t1_val));
        return;
    }

    // --- Path 7: updateParticleGeo @0x400c7ec8 (case 2) ---
    case ::manager::kAnimTrackParticle: {
        uint32_t t3_val =
            static_cast<uint32_t>(static_cast<::manager::ScriptLwsOriNodeTrs*>(s2loop)->nonIsysObj);  // lw t3,4(s4)
        uint32_t t5_val =
            static_cast<uint32_t>(static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->persistent);  // lw t5,0(s0)
        uint32_t t4_val = static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->resource;             // lw t4,8(s0)
        void* t1_val =
            static_cast<uint8_t*>(kf) + offsetof(::manager::ObjectAnimationFrame, translate);  // addiu t1,s2,16
        void* t2_val = cameraObj;                                                              // daddu t2,t6,zero
        const uint32_t stack16 = ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::kickParticle);  // lui+addiu @0x400c7ed4-7ee0
        const uint32_t stack24 = ::kernel::name_registry::handleOf(
            ::kernel::name_registry::fn::manager::particleOnOff);  // lui+addiu @0x400c7edc-7ee4
        // jal 0x40281940 @0x400c7f0c
        updateParticleGeo(0, static_cast<int32_t>(reinterpret_cast<uintptr_t>(objS2)),
                          static_cast<int32_t>(reinterpret_cast<uintptr_t>(lwsObj)), static_cast<uint8_t*>(lwsObj), 0,
                          static_cast<int32_t>(reinterpret_cast<uintptr_t>(t1_val)), reinterpret_cast<uint8_t*>(t2_val),
                          static_cast<int32_t>(t3_val), reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(t4_val)),
                          static_cast<int32_t>(t5_val), stack16, stack24);
        return;
    }

    // --- Path 8: updateParticleDissolveGeo @0x400c7f20 (case 45) ---
    case ::manager::kAnimTrackParticleDissolve: {
        uint32_t t3_val =
            static_cast<uint32_t>(static_cast<::manager::ScriptLwsOriNodeTrs*>(s2loop)->nonIsysObj);  // lw t3,4(s4)
        uint32_t t5_val =
            static_cast<uint32_t>(static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->persistent);  // lw t5,0(s0)
        uint32_t t4_val = static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->resource;             // lw t4,8(s0)
        void* t1_val =
            static_cast<uint8_t*>(kf) + offsetof(::manager::ObjectAnimationFrame, translate);  // addiu t1,s2,16
        void* t2_val = cameraObj;                                                              // daddu t2,t6,zero
        // 0x400c7f2c/38 R_MIPS_HI16/LO16 name kickParticle (0x40288B30); 0x400c7f34/3c name
        // particleOnOff (0x40288B48).  Both sect=1, addend 0.
        const uint32_t stack16 = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::kickParticle);
        const uint32_t stack24 = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::particleOnOff);
        // jal 0x40288828 @0x400c7f64
        updateParticleDissolveGeo(
            0, static_cast<int32_t>(reinterpret_cast<uintptr_t>(objS2)),
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(lwsObj)), static_cast<uint8_t*>(lwsObj), 0,
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(t1_val)), reinterpret_cast<uint8_t*>(t2_val),
            static_cast<int32_t>(t3_val), reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(t4_val)),
            static_cast<int32_t>(t5_val), stack16, stack24);
        return;
    }

    // --- Path 9: updateParticleGeo again @0x400c7f78 (case 11) ---
    case ::manager::kAnimTrackEffectParticle: {
        uint32_t t3_val =
            static_cast<uint32_t>(static_cast<::manager::ScriptLwsOriNodeTrs*>(s2loop)->nonIsysObj);  // lw t3,4(s4)
        uint32_t t4_val =
            static_cast<uint32_t>(static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->persistent);  // lw t4,0(s0)
        uint32_t v1_val = static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->resource;             // lw v1,8(s0)
        void* t1_val = static_cast<uint8_t*>(kf) + offsetof(::manager::ObjectAnimationFrame, translate);
        const uint32_t stack16 =
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::kickEffect);  // kickEffect
        // jal 0x40281940 @0x400c7fb4
        updateParticleGeo(0, static_cast<int32_t>(reinterpret_cast<uintptr_t>(objS2)),
                          static_cast<int32_t>(reinterpret_cast<uintptr_t>(lwsObj)), static_cast<uint8_t*>(lwsObj), 0,
                          static_cast<int32_t>(reinterpret_cast<uintptr_t>(t1_val)), static_cast<uint8_t*>(cameraObj),
                          static_cast<int32_t>(t3_val), reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(v1_val)),
                          static_cast<int32_t>(t4_val), stack16, 0u);
        return;
    }

    // --- Path 10: updateLWSTriggerGeo @0x400c7fc8 (case 38) ---
    case ::manager::kAnimTrackSubobjSprit: {
        // @0x400c7fc8-8004: setup; j updateLWSTriggerGeo
        void* t1_val = kf;
        void* t3_val = cameraObj;
        // a3 = lwsObj: 0x400c7fc8 `daddu a2,s1` then 0x400c7ff4 `daddu a3,a2` (s1 = a1).
        // t2 is not written on this arm: the dispatcher's own t2 (decodeRef) goes through.
        updateLWSTriggerGeo(nullptr, static_cast<int32_t>(reinterpret_cast<uintptr_t>(objS2)),
                            static_cast<int32_t>(reinterpret_cast<uintptr_t>(lwsObj)), static_cast<uint8_t*>(lwsObj), 0,
                            static_cast<int32_t>(reinterpret_cast<uintptr_t>(t1_val)),
                            static_cast<int32_t>(reinterpret_cast<uintptr_t>(decodeRef)),
                            static_cast<int32_t>(reinterpret_cast<uintptr_t>(t3_val)));
        return;
    }

    // --- Path 11: updateLWSTriggerGeo again @0x400c8008 (case 9) ---
    case ::manager::kAnimTrackLwsTrigger: {
        // @0x400c8008-8044: similar to path 10 but loads t2 from s0+8
        uint32_t t2_val = static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->resource;
        void* t1_val = kf;
        void* t3_val = cameraObj;
        // a3 = lwsObj, as in case 38 (0x400c8008 / 0x400c8034).
        updateLWSTriggerGeo(nullptr, static_cast<int32_t>(reinterpret_cast<uintptr_t>(objS2)),
                            static_cast<int32_t>(reinterpret_cast<uintptr_t>(lwsObj)), static_cast<uint8_t*>(lwsObj), 0,
                            static_cast<int32_t>(reinterpret_cast<uintptr_t>(t1_val)), static_cast<int32_t>(t2_val),
                            static_cast<int32_t>(reinterpret_cast<uintptr_t>(t3_val)));
        return;
    }

    // --- Path 12: updateLightGeo @0x400c8048 (case 6) ---
    case ::manager::kAnimTrackLight: {
        updateLightGeo(static_cast<uint8_t*>(objS2), static_cast<uint8_t*>(lwsObj), 0, static_cast<uint8_t*>(kf));
        return;
    }

    // --- Path 13: GetLayoutClass + updateGameLightGeo @0x400c8080 (cases 27, 28) ---
    case ::manager::kAnimTrackGameLightFlag2:
    case ::manager::kAnimTrackGameLightFlag1: {
        // @0x400c8080-80b4: jal GetLayoutClass(lwsObj); then j updateGameLightGeo
        ::manager::LayoutClass* layoutClass = ::manager::GetLayoutClass(static_cast<uint8_t*>(lwsObj));
        void* a2_val = kf;  // daddu a1,s2,zero @0x400c8088
        uint32_t a3_val =
            static_cast<uint32_t>(static_cast<::manager::ScriptLwsOriNodeTrs*>(s2loop)->nonIsysObj);  // lw a2,4(s4)
        // Binary: 3 args (a0=layoutClass, a1=kf, a2=s2loop+4), NOT 4
        updateGameLightGeo(layoutClass, reinterpret_cast<uint8_t*>(a2_val),
                           reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(a3_val)));
        return;
    }

    // --- Path 14: GetLayoutClass + updateClipGameLightGeo @0x400c80b8 (cases 33, 34, 35) ---
    case ::manager::kAnimTrackClipGameLightDirectional:
    case ::manager::kAnimTrackClipGameLightFlag8:
    case ::manager::kAnimTrackClipGameLightFlag10: {
        // @0x400c80b8-80ec: jal GetLayoutClass(lwsObj); then j updateClipGameLightGeo
        ::manager::LayoutClass* layoutClass = ::manager::GetLayoutClass(static_cast<uint8_t*>(lwsObj));
        void* a2_val = kf;
        uint32_t a3_val = static_cast<uint32_t>(static_cast<::manager::ScriptLwsOriNodeTrs*>(s2loop)->nonIsysObj);
        // Binary: 3 args (a0=layoutClass, a1=kf, a2=s2loop+4), NOT 4
        updateClipGameLightGeo(layoutClass, reinterpret_cast<uint8_t*>(a2_val),
                               reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(a3_val)));
        return;
    }

    // --- Path 15: updateCamVibGeo @0x400c80f0 (case 7) ---
    case ::manager::kAnimTrackCameraVibration: {
        uint32_t t1_val = static_cast<uint32_t>(static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->persistent);
        uint32_t t0_val = static_cast<::manager::ScriptLwsOriOptionNode*>(s8loop)->resource;
        uint8_t* a3_val = static_cast<uint8_t*>(kf) + offsetof(::manager::ObjectAnimationFrame, translate);
        updateCamVibGeo(static_cast<uint8_t*>(objS2), static_cast<uint8_t*>(lwsObj), 0, a3_val,
                        reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(t0_val)), static_cast<int32_t>(t1_val));
        return;
    }

    // --- Path 16: update_camera_region_geometry @0x400c8128 (cases 39-42) ---
    case ::manager::kAnimTrackCameraRegionSphere:
    case ::manager::kAnimTrackCameraRegionBox:
    case ::manager::kAnimTrackCameraRegionCylinder:
    case ::manager::kAnimTrackCameraRegionEllipsoid: {
        update_camera_region_geometry(objS2, lwsObj, 0, kf, selector);
        return;
    }

    // --- Path 17: default/no-op @0x400c8140 (cases 8, 14-26, 29-32, 36, 37, 43, 44, 46) ---
    default:
        return;
    }
}
