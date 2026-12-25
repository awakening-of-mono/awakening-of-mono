#pragma once

#include <cstdint>
#include <cmath>
#include <malloc.h>  // alloca (MSVC)
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // YUnitVector (KERNEL constant symbol)
#include "../../kernel/kernel.h"
#include "../ios/isys_accessors.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"

namespace manager {
inline void GetMotionNodeQuaternionPos(float* outQuat, float* outPos, uint8_t* obj, int32_t nodeId, int32_t flags);
}  // namespace manager

namespace gamecore {

// Kernel math helpers (used unqualified inside namespace gamecore)
using ::kernel::iosGetACosfExact;
using ::kernel::iosGetStabXZVector;

// Exact port of SCRGetCharNodePos (PREVIEW GAMECORE 0x4013C940):
// UPGRADED: mods -- SCRGetCharNodePos is hookable
inline void SCRGetCharNodePos(void* outPos, uint64_t charaObj, void* focusDef) {
    AOM_MOD_HOOK(SCRGetCharNodePos, outPos, charaObj, focusDef);
    alignas(16) float nodeQuat[4];
    ::manager::GetMotionNodeQuaternionPos(nodeQuat, reinterpret_cast<float*>(outPos),
                                          reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(charaObj)),
                                          static_cast<const ::manager::SkelFocusDef*>(focusDef)->focusNode, 1);
}

// Exact port of SCRGetRoot (PREVIEW GAMECORE 0x4013C970):
// UPGRADED: mods -- SCRGetRoot is hookable
inline void SCRGetRoot(void* outRoot, void* charaObj) {
    AOM_MOD_HOOK(SCRGetRoot, outRoot, charaObj);
    ::manager::LayoutClass* layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(charaObj));
    void* posCell = reinterpret_cast<void*>(static_cast<uintptr_t>(  // 4013c988 lw v1,308(v0)
        layout->posPtr.addr));
    uint32_t* dst = reinterpret_cast<uint32_t*>(outRoot);
    uint32_t* src = reinterpret_cast<uint32_t*>(posCell);
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
}

// Exact port of SCRGetAngle (PREVIEW GAMECORE 0x4013CA10):
// UPGRADED: mods -- SCRGetAngle is hookable
inline float SCRGetAngle(void* fromPos, void* refDir, void* toPos) {
    AOM_MOD_HOOK(SCRGetAngle, fromPos, refDir, toPos);
    using namespace vu0;
    unsigned char dirXZ[16];
    unsigned char crossOut[16];

    vec4f vf_p3 = load(toPos);
    vec4f vf_p1 = load(fromPos);
    vec4f vf_dir = vsub(vf_p3, vf_p1);
    store(dirXZ, vf_dir);

    iosGetStabXZVector(reinterpret_cast<float*>(dirXZ), reinterpret_cast<const float*>(dirXZ));  // normalize

    vec4f vf_norm = load(dirXZ);
    vec4f vf_p2 = load(refDir);

    // Dot product for angle
    vec4f vf_dot = vmul(vf_norm, vf_p2);
    float dot = vf_dot.x + vf_dot.y + vf_dot.z;

    // Cross product for sign
    vec4f vf_cross = cross3(vf_norm, vf_p2);
    store(crossOut, vf_cross);

    float signedAngle = (static_cast<float (*)(float)>(::kernel::iosGetACosfExact))(dot);  // acos or atan2
    if (*reinterpret_cast<float*>(crossOut + 4) >= 0.0f) {
        signedAngle = -signedAngle;
    }
    return signedAngle;
}

// Exact port of SCRGetPlayerTiredParam (PREVIEW GAMECORE 0x40185C90):
// UPGRADED: mods -- SCRGetPlayerTiredParam is hookable
inline uint32_t SCRGetPlayerTiredParam(uint32_t obj) {
    AOM_MOD_HOOK(SCRGetPlayerTiredParam, obj);
    intptr_t charaAddr = static_cast<intptr_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));  // 40185c98
    ::manager::CharacterClass* const chara = reinterpret_cast<::manager::CharacterClass*>(charaAddr);
    if (charaAddr == 0 || chara->layout.hasGeometryPointer == 0) {
        return 0;
    }

    ::manager::GeoDynamics* dynamics = chara->layout.geoDynamics.get();
    float groundDelta = dynamics->groundVelocityDeltaLen;

    // Check absolute value ranges
    if (groundDelta < 0.0f) {
        if (groundDelta < -10.0f) {
            return 0x3dcccccc;  // 0.1f
        }
    } else {
        if (10.0f < groundDelta) {
            return 0x3dcccccc;  // 0.1f
        }
        groundDelta = dynamics->groundVelocityDeltaLen;
    }

    if (groundDelta < 0.0f) {
        if (groundDelta < -3.0f) {
            return 0x3cf5c28f;  // 0.03f
        }
        groundDelta = dynamics->groundVelocityDeltaLen;
    } else {
        if (3.0f < groundDelta) {
            return 0x3cf5c28f;  // 0.03f
        }
        groundDelta = dynamics->groundVelocityDeltaLen;
    }

    if (groundDelta < 0.0f) {
        if (groundDelta < -1.0f) {
            return 0x3c23d70a;  // 0.01f
        }
    } else if (1.0f < groundDelta) {
        return 0x3c23d70a;  // 0.01f
    }

    return 0;
}
}  // namespace gamecore
