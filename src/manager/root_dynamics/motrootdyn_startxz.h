#include "../../kernel/math/ios_math_constants.h"
#include "motrootdyn_startxzfit.h"
#include "../character/character_class_struct.h"

// Namespace-scope callee declarations, spelled to match their definitions (a block-scope
// copy binds to the GLOBAL namespace when the name is not already visible here -- MSVC,
// proved in commit 9516517ed).
inline int32_t charrootdyn_updateCharacterClassParentGeometry(::manager::CharacterClass*, const float*, const float*);
inline void charrootdyn_getCompleteFittingYQFromYDir(float*, const void*, const float*);
inline int charrootdyn_getLandingSurface(std::uint8_t*, std::int32_t*, const float*, const float*, float);
inline void charrootdyn_getLocalOffsetFromParentGP(float*, const float*, const float*, const float*);
void ForceUnparentLayoutObj(int32_t);
inline int32_t ParentLayoutObj(int32_t childObj, ::manager::GeometryPointer* parentGeoPtr);
inline void charrootdyn_parentpointxzfitstab(uint8_t*, uint8_t*, uint8_t*);

void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);
// Exact port of motrootdyn_startxz_from_pendulum (RETAIL MANAGER 0x4026D630)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40267A58 -- character class offsets
// UPGRADED: mods -- motrootdyn_startxz_from_pendulum is hookable
inline void motrootdyn_startxz_from_pendulum(int32_t obj_id, uint8_t* charClass, const float* params) {
    AOM_MOD_HOOK(motrootdyn_startxz_from_pendulum, obj_id, charClass, params);
    using namespace vu0;

    // Block-scope callee shapes for this routine's exact register conventions.

    uint8_t* s1 = charClass;
    ::manager::CharacterClass* const s1Obj = reinterpret_cast<::manager::CharacterClass*>(s1);
    const float* s0 = params;

    // sp+0 — the landing-surface OUT buffer only (a0 @400b7ac8, then a1 of
    // ParentLayoutObj @400b7adc).  It is NOT an operand of the quaternion call.
    // Low-4GB arena: sp goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_sp =
        ::kernel::ps2mem::createPartition(0x50, 0x10);  // sp+0..0x4F: the 80-byte hit record
    float* const sp = reinterpret_cast<float*>(s_sp);

    charrootdyn_updateCharacterClassParentGeometry(s1Obj,
                                                   ::ZeroPoint,  // a1 = &ZeroPoint
                                                   &s1Obj->parentLocalOffset[0]);

    uint8_t* quat_ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(s1Obj->layout.quatPtr.addr));
    charrootdyn_getCompleteFittingYQFromYDir(reinterpret_cast<float*>(quat_ptr), ::YUnitVector,
                                             reinterpret_cast<const float*>(quat_ptr));

    // 400b7aa0/7aa4/7aa8: a0=s1, a1=*(cc+0x13c) -> jal 0x0026f968 (re-loaded, as the binary does).
    SetLayoutClassRootQuaternion(s1, ::kernel::ps2mem::ps2ptr<const float>(s1Obj->layout.quatPtr.addr));

    uint8_t* pos_ptr = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(s1Obj->layout.posPtr.addr));
    float adjusted_height = -s0[1] - s1Obj->groundProbeDepth;

    // 400b7ac8: 5-arg call — a3 is a real operand (callee opens with `lq v0,0(a3)`).
    int32_t result = charrootdyn_getLandingSurface(reinterpret_cast<std::uint8_t*>(sp), &s1Obj->collisionFinderCount,
                                                   reinterpret_cast<const float*>(pos_ptr),
                                                   reinterpret_cast<const float*>(pos_ptr), adjusted_height);

    if (result != 0) {
        // 400b7ad4 `1040000a` = plain BEQ (opcode 0x04), so the delay slot always runs.
        (void)::manager::ParentLayoutObj(obj_id, reinterpret_cast<::manager::GeometryPointer*>(sp));  // 400b7adc
        charrootdyn_getLocalOffsetFromParentGP(  // 400b7ae4-400b7af4
            &s1Obj->motionInterpRootOfs[0],
            reinterpret_cast<const float*>(static_cast<uintptr_t>(s1Obj->layout.quatPtr.addr)),  // a1 = *(cc+0x13c)
            reinterpret_cast<const float*>(static_cast<uintptr_t>(s1Obj->layout.posPtr.addr)),   // a2 = *(cc+0x134)
            reinterpret_cast<const float*>(&s1Obj->layout.geometryPointer));                     // a3 = cc+192
    } else {
        ForceUnparentLayoutObj(obj_id);  // 400b7b00
    }

    reinterpret_cast<int32_t&>(s1Obj->xzWork.parentRiseVelocity) = 0;
    store(s1Obj->slideVector, load(::ZeroVector));
}

void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);
// Exact port of motrootdyn_startxz_from_edgepoint (RETAIL MANAGER 0x4026D710)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40267B38 -- character class offsets
// UPGRADED: mods -- motrootdyn_startxz_from_edgepoint is hookable
inline void motrootdyn_startxz_from_edgepoint(int32_t obj, uint8_t* charClass, uint8_t* edgeData) {
    AOM_MOD_HOOK(motrootdyn_startxz_from_edgepoint, obj, charClass, edgeData);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    using namespace vu0;

    // Block-scope callee shapes for this routine's exact register conventions.

    uint8_t* colBuffer = reinterpret_cast<uint8_t*>(&charClassObj->motionInterpRootOfs[0]);

    // 400b7b4c/60/64/6c/70: a0=charClass, a1=ZeroPoint, a2=colBuffer -> jal 0x0025ef98.
    charrootdyn_updateCharacterClassParentGeometry(charClassObj,
                                                   ::ZeroPoint,  // a1 = &ZeroPoint
                                                   reinterpret_cast<const float*>(colBuffer));

    // Load pointer from charClass+0x13c (316) — quaternion pointer
    uint8_t* quatPtr = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(charClassObj->layout.quatPtr.addr));

    charrootdyn_getCompleteFittingYQFromYDir(reinterpret_cast<float*>(quatPtr), ::YUnitVector,
                                             reinterpret_cast<const float*>(quatPtr));

    // Call SetLayoutClassRootQuaternion (0x0026f968)
    // a0=charClass, a1=quatPtr
    SetLayoutClassRootQuaternion(charClass, reinterpret_cast<const float*>(quatPtr));

    float edgeY = *reinterpret_cast<float*>(edgeData + 4);
    float charOffset = charClassObj->groundProbeDepth;
    float edgeDrop = -edgeY - charOffset;

    // Load pointers from charClass
    uint8_t* posPtr = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(charClassObj->layout.posPtr.addr));  // 308

    // Stack buffer for output (sp+0 in assembly)
    // Low-4GB arena: stackOutput goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_stackOutput =
        ::kernel::ps2mem::createPartition(0x50, 0x10);  // sp+0..0x4F: the 80-byte hit record
    float* const stackOutput = reinterpret_cast<float*>(s_stackOutput);

    uint8_t* stateData = charClassObj->collisionFinder;
    int32_t landingResult = charrootdyn_getLandingSurface(
        reinterpret_cast<std::uint8_t*>(stackOutput), reinterpret_cast<std::int32_t*>(stateData),
        reinterpret_cast<const float*>(posPtr), reinterpret_cast<const float*>(posPtr), edgeDrop);

    // Branch on landing result (lines 0x40267bbc-0x40267be4)
    if (landingResult != 0) {
        // Landing found — parent to layout object
        // Call ParentLayoutObj (0x0026f5f0) at 0x40267bc4
        (void)::manager::ParentLayoutObj(obj, reinterpret_cast<::manager::GeometryPointer*>(stackOutput));

        // Call charrootdyn_getLocalOffsetFromParentGP (0x0025ccf8) at 0x40267bd8
        // a0=colBuffer, a1=quatPtr, a2=posPtr, a3=charClass+0xc0
        uint8_t* layoutObj = reinterpret_cast<uint8_t*>(&charClassObj->layout.geometryPointer);  // 192
        charrootdyn_getLocalOffsetFromParentGP(
            reinterpret_cast<float*>(colBuffer), reinterpret_cast<const float*>(quatPtr),
            reinterpret_cast<const float*>(posPtr), reinterpret_cast<const float*>(layoutObj));
    } else {
        // No landing found — force unparent
        // Call ForceUnparentLayoutObj (0x0026f6d0) at 0x40267be8 (a0 only)
        ForceUnparentLayoutObj(obj);
    }

    vec4f global = load(::ZeroVector);
    store(charClassObj->slideVector, global);
    reinterpret_cast<int32_t&>(charClassObj->xzWork.parentRiseVelocity) = 0;
}

void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);
// Exact port of motrootdyn_startxz_from_parentpoint (RETAIL MANAGER 0x4026D7F8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40267C20 -- character class offsets
// UPGRADED: mods -- motrootdyn_startxz_from_parentpoint is hookable
inline void motrootdyn_startxz_from_parentpoint(int32_t obj_id, uint8_t* charClass, const float* params) {
    AOM_MOD_HOOK(motrootdyn_startxz_from_parentpoint, obj_id, charClass, params);
    using namespace vu0;

    // Block-scope callee shapes for this routine's exact register conventions.

    uint8_t* s1 = charClass;
    ::manager::CharacterClass* const s1Obj = reinterpret_cast<::manager::CharacterClass*>(s1);
    const float* s0 = params;

    // sp+0 — the landing-surface OUT buffer only (a0 @400b7c8c, then a1 of
    // ParentLayoutObj @400b7ca0).  It is NOT an operand of the quaternion call.
    // Low-4GB arena: sp goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_sp =
        ::kernel::ps2mem::createPartition(0x50, 0x10);  // sp+0..0x4F: the 80-byte hit record
    float* const sp = reinterpret_cast<float*>(s_sp);

    // 400b7c40/44/48/4c: a0=s1, a1=*(cc+0x1c4), a2=0 -> jal 0x00263d40 (0x400b3d40).
    int32_t lastMotionAddr = s1Obj->animation.lastMotion;
    charrootdyn_parentpointxzfitstab(s1, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lastMotionAddr)), 0);

    uint8_t* quat_ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(s1Obj->layout.quatPtr.addr));
    charrootdyn_getCompleteFittingYQFromYDir(reinterpret_cast<float*>(quat_ptr), ::YUnitVector,
                                             reinterpret_cast<const float*>(quat_ptr));

    // 400b7c64/68/6c: a0=s1, a1=*(cc+0x13c) -> jal 0x0026f968 (re-loaded, as the binary does).
    SetLayoutClassRootQuaternion(s1, ::kernel::ps2mem::ps2ptr<const float>(s1Obj->layout.quatPtr.addr));

    uint8_t* pos_ptr = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(s1Obj->layout.posPtr.addr));
    float adjusted_height = -s0[1] - s1Obj->groundProbeDepth;

    // 400b7c8c: 5-arg call — a3 is a real operand (callee opens with `lq v0,0(a3)`).
    int32_t result = charrootdyn_getLandingSurface(reinterpret_cast<std::uint8_t*>(sp), &s1Obj->collisionFinderCount,
                                                   reinterpret_cast<const float*>(pos_ptr),
                                                   reinterpret_cast<const float*>(pos_ptr), adjusted_height);

    if (result != 0) {
        (void)::manager::ParentLayoutObj(obj_id, reinterpret_cast<::manager::GeometryPointer*>(sp));  // 400b7ca0
        charrootdyn_getLocalOffsetFromParentGP(  // 400b7ca8-400b7cb8
            &s1Obj->motionInterpRootOfs[0],
            reinterpret_cast<const float*>(static_cast<uintptr_t>(s1Obj->layout.quatPtr.addr)),  // a1 = *(cc+0x13c)
            reinterpret_cast<const float*>(static_cast<uintptr_t>(s1Obj->layout.posPtr.addr)),   // a2 = *(cc+0x134)
            reinterpret_cast<const float*>(&s1Obj->layout.geometryPointer));                     // a3 = cc+192
    } else {
        ForceUnparentLayoutObj(obj_id);  // 400b7cc8
    }

    reinterpret_cast<int32_t&>(s1Obj->xzWork.parentRiseVelocity) = 0;
    store(s1Obj->slideVector, load(::ZeroVector));
}

void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);
// Exact port of motrootdyn_startxz_from_xzfit (RETAIL MANAGER 0x4026D8D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40267D00 -- character class offsets
// UPGRADED: mods -- motrootdyn_startxz_from_xzfit is hookable
inline void motrootdyn_startxz_from_xzfit(int32_t obj_id, uint8_t* charClass, const float* params) {
    AOM_MOD_HOOK(motrootdyn_startxz_from_xzfit, obj_id, charClass, params);
    using namespace vu0;

    // Block-scope callee shapes for this routine's exact register conventions.

    uint8_t* s1 = charClass;
    ::manager::CharacterClass* const s1Obj = reinterpret_cast<::manager::CharacterClass*>(s1);
    uint8_t* rootOfs = reinterpret_cast<uint8_t*>(&s1Obj->motionInterpRootOfs[0]);
    const float* s0 = params;

    // sp+0 — the landing-surface OUT buffer only (a0 @400b7d78, then a1 of
    // ParentLayoutObj @400b7d8c).  It is NOT an operand of the quaternion call.
    // Low-4GB arena: sp goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_sp =
        ::kernel::ps2mem::createPartition(0x50, 0x10);  // sp+0..0x4F: the 80-byte hit record
    float* const sp = reinterpret_cast<float*>(s_sp);

    // 400b7d14/28/2c/34/38: a0=s1, a1=ZeroPoint, a2=s3 -> jal 0x0025ef98.
    charrootdyn_updateCharacterClassParentGeometry(s1Obj,
                                                   ::ZeroPoint,  // a1 = &ZeroPoint
                                                   reinterpret_cast<const float*>(rootOfs));

    uint8_t* quat_ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(s1Obj->layout.quatPtr.addr));
    charrootdyn_getCompleteFittingYQFromYDir(reinterpret_cast<float*>(quat_ptr), ::YUnitVector,
                                             reinterpret_cast<const float*>(quat_ptr));

    // 400b7d50/54/58: a0=s1, a1=*(cc+0x13c) -> jal 0x0026f968 (re-loaded, as the binary does).
    SetLayoutClassRootQuaternion(s1, ::kernel::ps2mem::ps2ptr<const float>(s1Obj->layout.quatPtr.addr));

    uint8_t* pos_ptr = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(s1Obj->layout.posPtr.addr));
    float adjusted_height = -s0[1] - s1Obj->groundProbeDepth;

    // 400b7d78: 5-arg call — a3 is a real operand (callee opens with `lq v0,0(a3)`).
    int32_t result = charrootdyn_getLandingSurface(reinterpret_cast<std::uint8_t*>(sp), &s1Obj->collisionFinderCount,
                                                   reinterpret_cast<const float*>(pos_ptr),
                                                   reinterpret_cast<const float*>(pos_ptr), adjusted_height);

    if (result != 0) {
        (void)::manager::ParentLayoutObj(obj_id, reinterpret_cast<::manager::GeometryPointer*>(sp));  // 400b7d8c
        charrootdyn_getLocalOffsetFromParentGP(  // 400b7d94-400b7da4
            reinterpret_cast<float*>(rootOfs),
            reinterpret_cast<const float*>(static_cast<uintptr_t>(s1Obj->layout.quatPtr.addr)),  // a1 = *(cc+0x13c)
            reinterpret_cast<const float*>(static_cast<uintptr_t>(s1Obj->layout.posPtr.addr)),   // a2 = *(cc+0x134)
            reinterpret_cast<const float*>(&s1Obj->layout.geometryPointer));                     // a3 = cc+192
    } else {
        ForceUnparentLayoutObj(obj_id);  // 400b7db0
    }

    reinterpret_cast<int32_t&>(s1Obj->xzWork.parentRiseVelocity) = 0;
    store(s1Obj->slideVector, load(::ZeroVector));
}

// Exact port of motrootdyn_startxz (RETAIL MANAGER 0x4026D9C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40267DE8 -- character class offsets
// UPGRADED: mods -- motrootdyn_startxz is hookable
inline void motrootdyn_startxz(int32_t obj_id, uint8_t* charClassRaw) {
    AOM_MOD_HOOK(motrootdyn_startxz, obj_id, charClassRaw);
    ::manager::CharacterClass* const charClass = reinterpret_cast<::manager::CharacterClass*>(charClassRaw);
    using namespace vu0;

    int32_t flag_ea0 = charClass->hColFindInfo.linked;

    if (flag_ea0 != 0) {
        // Path 1: Geometry pointer active - compute position difference
        alignas(16) uint8_t stackBuf[16];

        GetGeometryPointerPosition(reinterpret_cast<float*>(stackBuf), &charClass->hColFindInfo.geometryPointer);

        // VU0: Load position from charClass+308 ptr, subtract stack position
        uint8_t* posPtr =
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(charClass->layout.posPtr.addr));  // +308
        vec4f vf5 = load(posPtr);
        vec4f vf6 = load(stackBuf);
        vec4f vf7 = vsub(vf5, vf6);

        store(charClass->motionInterpRootOfs, vf7);

        // Clear word at charClass+1728 and +1736
        reinterpret_cast<int32_t&>(charClass->motionInterpRootOfs[0]) = 0;
        reinterpret_cast<int32_t&>(charClass->motionInterpRootOfs[2]) = 0;

        // Call ParentLayoutObj (0x4026F5F0)
        (void)::manager::ParentLayoutObj(obj_id, &charClass->hColFindInfo.geometryPointer);

    } else {
        int32_t flag_124 = charClass->layout.hasGeometryPointer;  // +292

        if (flag_124 == 0) {
            int32_t flag_d80 = charClass->vColFindInfo.linked;
            if (flag_d80 == 0) {
                // Path 2c: Call ForceUnparentLayoutObj (0x4026F6D0)
                ForceUnparentLayoutObj(obj_id);
            } else {
                (void)::manager::ParentLayoutObj(obj_id, &charClass->vColFindInfo.geometryPointer);
            }
        } else {
            // Path 2a: Clear collision buffer fields
            reinterpret_cast<int32_t&>(charClass->motionInterpRootOfs[0]) = 0;
            reinterpret_cast<int32_t&>(charClass->motionInterpRootOfs[2]) = 0;
        }
    }

    vec4f upVec = load(::ZeroVector);
    store(charClass->slideVector, upVec);
}
