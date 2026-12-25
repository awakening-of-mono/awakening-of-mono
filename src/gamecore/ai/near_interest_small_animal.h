#pragma once

#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../link/extern_c_forward_decls.h"     // canonical unresolved helper decls
#include "../../kernel/math/ios_math.h"            // ::kernel::iosGetRandom (KERNEL 0x400117F8)
#include "../../kernel/math/ios_math_constants.h"  // ::IdentityQuaternion, ::ZDirVector
#include <cstring>
#include "../script/scr_data_ctrl_work_struct.h"
#include <cstddef>
#include "small_manager_work_struct.h"

namespace gamecore {
extern void* GetSCRCharaAIWorkPtr(void* obj);
}

namespace gamecore {
inline int GetDebugDispType();
extern void DebugDispRadiusIndicator(const void* pos, float f12, float f13, float f14, float f15);
}

namespace kernel {
struct Mat4;
void iosRotMatrixY(Mat4& out, float angle);
}  // KERNEL 0x4000D018
namespace kernel {
void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);
}  // KERNEL 0x4000DC80

// Forward declarations for gamecore namespace functions
namespace gamecore {
void SCRGetCharNodePos(void* out, uint64_t obj, void* nodeStructPtr);
void SCRSetupMissile1(uint64_t obj, float* pos, float* orient, int32_t type);
}

namespace gamecore {
extern bool nico_GetCharacterAttackedFlag(void* param);                     // 0x40111558
extern uint64_t nico_GetCharacterAttackedGPAttr(void* obj, uint64_t mask);  // 0x40111580
}

namespace gamecore {
// Exact port of getNearInterestSmallAnimal (RETAIL GAMECORE 0x401B5C88)
// UPGRADED: mods -- getNearInterestSmallAnimal is hookable
inline uint8_t* getNearInterestSmallAnimal(uint8_t* searchParam1, uint8_t* searchParam2) {
    AOM_MOD_HOOK(getNearInterestSmallAnimal, searchParam1, searchParam2);
    // 0x401B5C8C/94: GAMECORE sect-11 (NOBITS) offset 0x17D50 -- see the block above.
    uint8_t* listBase = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(cell::gamecore::smallObjPoolA));
    int32_t count = reinterpret_cast<const SmallManager*>(listBase)->list00.count;

    if (count <= 0) {
        return nullptr;
    }

    for (int32_t i = 0; i < count; ++i) {
        // 0x401B5CC8 lw s0,0(s1); 0x401B5CD4 beq s0,zero tests the raw word, so no ps2ptr here.
        uint8_t* entry = reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(
            reinterpret_cast<const SmallManager*>(listBase)->list00.entries04[i].list10.head));

        if (entry == nullptr) {
            continue;
        }

        // FOUR arguments, staged at 0x401B5CD8..0x401B5CE8 (retail): a3 = entry+0x20 in the
        // `beq s0,zero` delay slot, a0 = s5, a1 = s4, a2 = sp in the jal's own delay slot.
        // 0x401B5CE4's target is retail perceptionExec (0x402232A8).
        alignas(16) uint8_t outBuf[16];  // sp+0x00 of the 0x50-byte frame
        const std::int32_t match = ::gamecore::perceptionExec(reinterpret_cast<uint64_t>(searchParam1), searchParam2,
                                                              outBuf, entry + offsetof(SmallManagerNode, point20));
        if (match != 0) {  // 0x401B5CEC beql v0,zero -> next entry
            return entry;
        }
    }

    return nullptr;
}
}  // namespace gamecore

// Exact port of computeAimDirectionAndFireMissile (RETAIL GAMECORE 0x401D2D10)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B58A8 -- both aim paths share one vsqrt/vdiv normalise with w = 0; character work offsets
// UPGRADED: mods -- computeAimDirectionAndFireMissile is hookable
inline void computeAimDirectionAndFireMissile(uint64_t charaObj, uint8_t* aimDir, uint64_t nodeRef) {
    AOM_MOD_HOOK(computeAimDirectionAndFireMissile, charaObj, aimDir, nodeRef);
    using namespace vu0;

    const ::gamecore::Yamori2Work* const aiWork = static_cast<const ::gamecore::Yamori2Work*>(
        ::gamecore::GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(static_cast<uintptr_t>(charaObj))));

    // Get character node position
    // Low-4GB arena: nodePos goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_nodePos = ::kernel::ps2mem::createPartition(sizeof(float) * 4, 0x10);
    float* const nodePos = reinterpret_cast<float*>(s_nodePos);
    gamecore::SCRGetCharNodePos(reinterpret_cast<void*>(nodePos), charaObj,
                                reinterpret_cast<void*>(static_cast<uintptr_t>(nodeRef)));

    // Get aim range from AI work (0 = no random offset)
    float aimRange = 0.0f;
    if (aiWork->randomOn != 0) {
        if (aiWork->useRandomRadius2 == 0) {
            aimRange = aiWork->randomRadius[0];
        } else {
            aimRange = aiWork->randomRadius[1];
        }
    }

    // sp+0: the aim point -- the target, or the target plus a random offset in [-range, +range].
    vec4f aim;
    if (aimRange == 0.0f) {
        aim = load(aimDir);
    } else {
        const float doubleRange = aimRange + aimRange;
        aim.x = doubleRange * ::kernel::iosGetRandom() - aimRange;
        aim.y = doubleRange * ::kernel::iosGetRandom() - aimRange;
        aim.z = doubleRange * ::kernel::iosGetRandom() - aimRange;
        aim.w = 1.0f;
        aim = vadd_xyz(aim, load(aimDir));
    }

    // vsub.xyzw, then vsqrt / vdiv: xyz scaled by 1/|xyz| into a zeroed vf7, so w = 0.
    const vec4f d = vsub(aim, load(nodePos));
    const float len = vsqrt((d.x * d.x + d.y * d.y) + d.z * d.z);
    const float inv = ::vu0::ps2_div(1.0f, len);
    float direction[4] = {d.x * inv, d.y * inv, d.z * inv, 0.0f};

    static thread_local const std::uintptr_t s_transformedDir =
        ::kernel::ps2mem::createPartition(sizeof(float) * 4, 0x10);
    float* const transformedDir = reinterpret_cast<float*>(s_transformedDir);
    ::kernel::GetQuaternionByAxisDirZY(transformedDir, direction, direction);
    gamecore::SCRSetupMissile1(charaObj, nodePos, transformedDir, 4);
}

// Exact port of computeBillboardRotation (RETAIL GAMECORE 0x401D2358)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B5208 -- radians scale by 0x42652EE0 and 0x3C8EFA35; no sector or no height band returns without writing
// UPGRADED: mods -- computeBillboardRotation is hookable
// The miss sentinel 0x40233570 holds 0xFFFFFFFF, a number on the R5900 and a NaN here, so the c.eq.s
// tests at 401d2674 / 401d26f4 compare bit patterns.
inline void computeBillboardRotation(void* selfObj, float* outPos, int32_t remapSector, int32_t useLastPlayerPos) {
    AOM_MOD_HOOK(computeBillboardRotation, selfObj, outPos, remapSector, useLastPlayerPos);
    using namespace vu0;
    auto bits = [](float f) {
        uint32_t u;
        std::memcpy(&u, &f, 4);
        return u;
    };
    auto sectorDeg = [](int32_t s) {  // 401d25f8-401d2634: odd sectors sit 18 deg past the even ones
        const float base = static_cast<float>((s + static_cast<int32_t>(static_cast<uint32_t>(s) >> 31)) >> 1) * 45.0f;
        return (s & 1) != 0 ? base + 32.0f : base + 14.0f;
    };

    const ::gamecore::Yamori2Work* const aiWork =
        static_cast<const ::gamecore::Yamori2Work*>(::gamecore::GetSCRCharaAIWorkPtr(selfObj));
    ::gamecore::SCRDataCtrlWork* const ctrl = ::gamecore::getSCRDataCtrlWork(selfObj);
    const float* const center =
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(cell::gamecore::yamoriBillboardCenter));
    const float sentinel = yamoriBillboardSentinel();
    constexpr float kBand = 7.5f;  // 0x40F00000
    constexpr float kLift = 1.4f;  // 0x3FB33333

    // 401d23f0..4dc: the inverse of (IdentityQuaternion rows, center with w = 1).
    vec4f r0, r1, r2;
    quat_matrix_rows(load(::IdentityQuaternion), r0, r1, r2);
    const vec4f p = vmove_w(load(center), VF00);
    vec4f negP = vmulbc_xyz_x(p, vsubbc_w(VF00, VF00));
    negP.w = vsub(negP, negP).w;
    const vec4f col0 = {r0.x, r1.x, r2.x, VF00.x};
    const vec4f col1 = {r0.y, r1.y, r2.y, VF00.y};
    const vec4f col2 = {r0.z, r1.z, r2.z, VF00.z};
    vec4f col3 = mat4_mul_vec4(col0, col1, col2, VF00, negP);
    col3.w = vsub(col3, col3).w;
    col3.w = vadd(col3, VF00).w;

    const vec4f src = useLastPlayerPos != 0 ? load(ctrl->lastPlayerPos)
                                            : load(::kernel::ps2mem::ps2ptr<uint8_t>(ctrl->playerLayout->posPtr.addr));
    const vec4f local = mat4_mul_vec4(col0, col1, col2, col3, src);  // sp+16
    vec4f dir = local;
    dir.y = 0.0f;  // 401d2560
    dir = vmove_xyz(dir, vmulq(dir, vrsqrt(VF00.w, dot3(dir, dir))));

    const float deg = 180.0f - ::kernel::iosGetATan2fExact(dir.x, dir.z) * 0x1.ca5dc0p+5f;  // 0x42652EE0

    // 401d25e0..66c: 22.5-degree sectors starting [0, 23].
    int32_t sector = 0;      // s0
    float angle = sentinel;  // f20
    float lo = 0.0f;
    float hi = 23.0f;
    for (;;) {
        const float prevHi = hi;
        if (lo <= deg && deg <= hi) {
            angle = sectorDeg(sector);
            break;
        }
        lo = prevHi;
        hi = prevHi + 22.5f;
        if (355.0f < hi) {
            hi = 360.0f;
        }
        ++sector;
        if (!(lo <= 355.0f)) {
            break;
        }
    }
    if (bits(angle) == bits(sentinel)) {
        return;  // 401d2678
    }

    // 401d2680..6e8: the height band, -1 below the ground.
    int32_t band = -1;       // s1
    float bandY = sentinel;  // sp+100
    const float y = local.y;
    if (y <= 0.0f) {
        bandY = -6.1f;  // 0xC0C33333
    } else {
        band = 0;
        while (band < 5) {
            if (y <= static_cast<float>(band + 1) * kBand) {
                bandY = static_cast<float>(band) * kBand + kLift;
                break;
            }
            ++band;
        }
    }
    if (bits(bandY) == bits(sentinel)) {
        return;  // 401d26f8
    }

    if (band == -1) {
        // 401d2708..820: below ground, the midpoint of the pair of sectors listed with this one.
        const int32_t* e = ::kernel::ps2mem::ps2ptr<const int32_t>(
            static_cast<std::uint32_t>(cell::gamecore::smallAnimalUndergroundSectors));
        for (int32_t i = 0; i < 4; ++i, e += 6) {
            if (e[0] == sector || e[1] == sector || e[2] == sector || e[3] == sector) {
                angle = (sectorDeg(e[4]) + sectorDeg(e[5])) * 0.5f;  // 401d2808
                break;
            }
        }
    } else if (remapSector != 0) {
        // 401d2830..8bc: per band and sector, a replacement sector.
        const int32_t* e = &smallAnimalSectorRemap();
        for (int32_t i = 0; i < 22; ++i, e += 4) {
            if (e[0] == band && e[1] == sector) {
                angle = sectorDeg(e[3]);
                break;
            }
        }
    }

    alignas(16) float rot[16];
    ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(rot), -angle * 0x1.1df46ap-6f);  // 401d28e0

    const float reach = -(aiWork->calcPosOffset + 19.5f);  // 0x419C0000
    vec4f off = vmove_xyz(load(::ZDirVector), vmulbc_x(load(::ZDirVector), qmtc2(reach)));
    off.w = 1.0f;  // 401d2920
    off = mat4_mul_vec4(load(rot + 0), load(rot + 4), load(rot + 8), load(rot + 12), off);
    off.y = static_cast<float>(band) * kBand + kLift;  // 401d295c
    store(outPos, vmove_xyz(off, vadd(off, load(center))));
    outPos[3] = 1.0f;  // 401d2974

    if (::gamecore::GetDebugDispType() == 3) {
        glColor4f(1.0f, 0.0f, 0.0f, 1.0f);
        ::gamecore::DebugDispRadiusIndicator(outPos, 2.5f, 0.0f, 0.0f, 0.0f);
    }
}

#include "../nico/nico_script_funcs.h"
// === end transitional wrapper ===
