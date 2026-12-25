#pragma once
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include <cstring>
#include "../ios/isys_accessors.h"
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../camera/camera_control_block_struct.h"
#include "../../manager/motion/motion_ik_struct.h"
#include "../motion/move_ctrl_work_struct.h"

// Player Collision Detection Functions

namespace manager {
// 0x400419E0 is MANAGER's import OFFSET 0x419e0 over the wrong base; true entry 0x400919E0.
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);
int64_t ClipCollisionDirect(int32_t* out, float* pos, float* ray, int32_t params);
int32_t charrootdyn_detectCharClimbableWall(std::uint32_t edgeDistance, std::uint32_t edgeHeight,
                                            std::uint32_t minNormalYBits, std::uint32_t minPlaneDistBits,
                                            std::uint8_t* outResult, const void* surface, int pointCount,
                                            const void* posStart, const void* posEnd, std::int32_t* collisionDB);
}  // namespace manager

inline uint32_t CAM_get_target_riding_obj(const void* obj);  // 0x401C26A8

namespace gamecore {

uint64_t nico_GetGeometryPointerAttr(void* geo);

std::int32_t SCRGetCollision(::manager::GeometryPointer* outGeometry, void* startPos, void* endPos, void* colGroup);

bool GAMEUTIL_is_boss_obj(std::int32_t charaObj, std::int32_t followParents);  // 0x40109170
void CAM_add_plane_offset_in_position(float scalar, float* offsetOut, const float* position,
                                      const float* planeOffset);  // 0x401C2098
int32_t CAM_get_warp_position(float* posOut, void* colDynOut, const void* srcPos, void* posA, void* posB,
                              void* cameraman, void* exceptionObj, void* colData, int32_t enableFloatCheck, float p1,
                              float p2);  // 0x401BE6D8

// Exact port of adjustPositionWithCollision (RETAIL GAMECORE 0x401D6668)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401B8B10 -- control block: CAM target +0x240 -> +0x23C, second collision finder +0x17D0 -> +0x1814
// UPGRADED: mods -- adjustPositionWithCollision is hookable
//   VU0-accelerated position adjustment with clamping and collision.
//   Computes delta vector, checks length against radius, clamps to sphere,
//   then passes adjusted position to collision system.
inline int32_t adjustPositionWithCollision(uint8_t* obj, ::gamecore::CameraControlBlock* player_obj,
                                           uint8_t* target_pos, float radius, float planeOffset, float bossPlaneOffset,
                                           uint32_t warpPosB, uint32_t cameraman) {
    AOM_MOD_HOOK(adjustPositionWithCollision, obj, player_obj, target_pos, radius, planeOffset, bossPlaneOffset,
                 warpPosB, cameraman);
    using namespace vu0;

    vec4f stack_data[3];  // 144-byte frame: stack+16, stack+32
    ::gamecore::CameraCollisionData* const objData = reinterpret_cast<::gamecore::CameraCollisionData*>(obj);
    uint8_t* obj_16 = reinterpret_cast<uint8_t*>(objData->clipPos);

    bool isBoss = GAMEUTIL_is_boss_obj(static_cast<std::int32_t>(objData->clipObj), 1);

    // Select angle based on state
    float angle = isBoss ? bossPlaneOffset : planeOffset;
    angle = -angle;

    // Scale angle
    constexpr float multiplier = 0x1.0041880000000p+0f;  // 0x3F8020C4
    angle = ::vu0::ps2_fmul(angle, multiplier);

    CAM_add_plane_offset_in_position(angle, reinterpret_cast<float*>(stack_data),
                                     reinterpret_cast<const float*>(obj_16), objData->clipPlane);

    // Every VU0 op here is .xyz- or .x-masked, so each stored w is its first operand's.
    vec4f pos_a = load(stack_data);  // lqc2 vf5, 0(s1) [stack+16]
    vec4f pos_b = load(target_pos);  // lqc2 vf6, 0(s2)
    vec4f delta = {detail_vu0::vuSub(pos_a.x, pos_b.x), detail_vu0::vuSub(pos_a.y, pos_b.y),
                   detail_vu0::vuSub(pos_a.z, pos_b.z), pos_a.w};  // vsub.xyz vf5, vf5, vf6
    store(&stack_data[1], delta);                                  // sqc2 vf5, 0(v1) [stack+32]

    vec4f vf7 = load(&stack_data[1]);         // lqc2 vf7, 0(v1)
    vf7 = vmul(vf7, vf7);                     // vmul.xyz vf7, vf7, vf7
    vf7.x = detail_vu0::vuAdd(vf7.x, vf7.y);  // vaddbc.x.y vf7, vf7, vf7
    vf7.x = detail_vu0::vuAdd(vf7.x, vf7.z);  // vaddbc.x.z vf7, vf7, vf7
    const float len_sq = vf7.x;               // qmfc2 v0,vf7 / mtc1 v0,f1

    float radius_sq = ::vu0::ps2_fmul(radius, radius);
    if (radius_sq < len_sq) {  // c.olt.s f0,f1
        float length = ::vu0::ps2_sqrtf(len_sq);
        float scale = ::vu0::ps2_div(radius, length);

        store(&stack_data[1], vmulbc_xyz_x(load(&stack_data[1]), qmtc2(scale)));  // 0x401b8c04
        store(stack_data, vadd_xyz(load(target_pos), load(&stack_data[1])));      // 0x401b8c14
    }

    // Its v0 is NOT discarded: it is the warp call's 7th register argument (t2).
    int32_t ridingObj = CAM_get_target_riding_obj(reinterpret_cast<const char*>(&player_obj->camTarget));

    CAM_get_warp_position(reinterpret_cast<float*>(obj_16), obj_16, stack_data, target_pos,
                          reinterpret_cast<void*>(static_cast<uintptr_t>(warpPosB)),
                          reinterpret_cast<void*>(static_cast<uintptr_t>(cameraman)),
                          reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(ridingObj))),
                          player_obj->collisionFinder1814, 1, planeOffset, bossPlaneOffset);

    // Set output flags
    reinterpret_cast<::gamecore::CameraCollisionData*>(obj)->pathCrossed = 1;
    reinterpret_cast<::gamecore::CameraCollisionData*>(obj)->warped = 1;

    return 1;
}

// Exact port of setCurveCollisionFastLegCtrlWork (PREVIEW GAMECORE 0x401E8980):
// UPGRADED: mods -- setCurveCollisionFastLegCtrlWork is hookable
//   Sets curve collision work field at offset 0x48.
inline void setCurveCollisionFastLegCtrlWork(uint8_t* work, int32_t value) {
    AOM_MOD_HOOK(setCurveCollisionFastLegCtrlWork, work, value);
    reinterpret_cast<::gamecore::FastLegCtrlWork*>(work)->curveCollision = static_cast<std::uint32_t>(value);
}

// Exact port of checkReadyPlayerCollision (RETAIL GAMECORE 0x4011C440)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401190F0 -- character class offsets
// UPGRADED: mods -- checkReadyPlayerCollision is hookable
inline uint64_t checkReadyPlayerCollision() {
    AOM_MOD_HOOK(checkReadyPlayerCollision);
    // 0x40209770 = gcGlobalVar+0x770: { -1.0f, +1.0f } (read from the image, not assumed).
    const float* const probeOffsets = &playerCollisionProbeOffsets();

    int64_t playerObj = ::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)));
    if (playerObj == 0) {
        return 0;  // 0x40119130 beq s2,zero -> epilogue, v0 = 0
    }

    static thread_local const std::uintptr_t s_collisionResult = ::kernel::ps2mem::createPartition(80, 0x10);
    uint8_t* const collisionResult = reinterpret_cast<uint8_t*>(s_collisionResult);

    const float* outerPtr = probeOffsets;      // s4, advanced once per outer iteration
    for (int outer = 0; outer < 2; outer++) {  // s5 < 2   (0x40119228 slti / 0x4011922c bne)
        const float* innerPtr = probeOffsets;  // s1, RE-SEEDED at the outer head 0x4011915c

        for (int inner = 0; inner < 2; inner++) {  // s3 < 2   (0x40119218 slti / 0x4011921c bne)
            ::manager::LayoutClass* const layoutClass =
                ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(
                    ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj))))));
            const float* pos =
                ::kernel::ps2mem::ps2ptr<const float>(layoutClass->posPtr.addr);  // 0x40119174 lw v1,308(v0)

            const float dx = *outerPtr;  // 0x40119170 lwc1 f4,0(s4)
            const float dz = *innerPtr;  // 0x4011917c lwc1 f3,0(s1)
            const float baseX = pos[0];
            const float baseY = pos[1];
            const float baseZ = pos[2];
            const float baseW = pos[3];

            // 0x40119184..0x401191b4: the quad is copied, X/Z are bumped, then the copy to the
            // second vector is taken BEFORE the Y store (lq at 0x401191ac precedes swc1 at
            // 0x401191b0), which is why the ray END keeps the ORIGINAL Y and then subtracts 1000.
            float rayStart[4] = {baseX + dx, baseY + 1000.0f, baseZ + dz, baseW};
            float rayEnd[4] = {baseX + dx, baseY - 1000.0f, baseZ + dz, baseW};

            ++innerPtr;  // 0x40119180 addiu s1,s1,4

            // 0x401191c0 / 0x401191cc: GetCharacterClass(playerObj) called TWICE with the same arg.
            ::manager::CharacterClass* const charClass1 =
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));
            ::manager::CharacterClass* const charClass2 =
                ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));
            const uint32_t collisionFlags =
                static_cast<uint32_t>(charClass1->characterTypeGroups + (charClass2->characterType * 4));

            // 0x401191ec: a0 = sp (the out-buffer), a1 = s8 = sp+0x50, a2 = s7 = sp+0x60,
            // a3 = collisionFlags (built in the delay slot 0x401191f0 `addu a3,v1,a3`).
            int64_t hitResult = ::manager::ClipCollisionDirect(reinterpret_cast<int32_t*>(collisionResult), rayStart,
                                                               rayEnd, static_cast<int32_t>(collisionFlags));
            if (hitResult == 0) {
                return 0;  // 0x401191f4 -> 0x40119210
            }

            uint64_t geomAttr =  // 0x401191fc
                ::gamecore::nico_GetGeometryPointerAttr(collisionResult);
            if ((geomAttr & 0x02000000) != 0) {  // 0x40119204 and v0,v0,s6
                return 0;                        // 0x40119210, v0 = 0
            }
        }

        ++outerPtr;  // 0x40119230 addiu s4,s4,4
    }

    {
        ::manager::LayoutClass* const layoutClass =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj))))));
        const uint8_t* pos =
            ::kernel::ps2mem::ps2ptr<const uint8_t>(layoutClass->posPtr.addr);  // 0x40119240 lw v1,308(v0)
        float deadQuad[4];
        std::memcpy(deadQuad, pos, 16);  // 0x40119244 lq / 0x4011924c sq

        ::manager::CharacterClass* const charClass =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(playerObj)));
        const ::manager::SkeletonRec* work = ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(
            static_cast<const uint32_t>(charClass->skeleton));  // 0x40119250 lw v1,852(v0)
        float scratch;
        std::memcpy(&scratch, collisionResult + 0x44, sizeof(float));
        deadQuad[1] = scratch + work->rootOffset[1];  // 0x40119264 -> sp+0x74
    }

    return 1;  // 0x40119254 addiu v0,zero,1
}

#include "../../kernel/math/vu0_intrinsics.h"

// Exact port of testCollisionPathMultiStep (PREVIEW GAMECORE 0x401B8CA0)
// Name invented: not in the binary
// UPGRADED: mods -- testCollisionPathMultiStep is hookable
//   param2 (a1) receives the crossing point; sourceVec+0x10 is the hit plane; the segment is
//   param4 (a3) -> param5 (t0).  Returns 1 with *flagOut = 1 when the segment crosses the plane,
//   else 1 when the segment to param5's mirror image crosses it too, else 0.
inline int32_t testCollisionPathMultiStep(int32_t* flagOut, uint8_t* param2, uint8_t* sourceVec, uint8_t* param4,
                                          uint8_t* param5) {
    AOM_MOD_HOOK(testCollisionPathMultiStep, flagOut, param2, sourceVec, param4, param5);
    using namespace vu0;

    *flagOut = 0;  // 0x401B8CF4

    // sp+0: the hit plane at sourceVec+0x10, pulled 0.01 (0x3C23D70A) towards its front side.
    vec4f plane = load(sourceVec + 0x10);
    plane.w = ::vu0::ps2_fsub(plane.w, 0x1.47ae14p-7f);  // 0x401B8D08..14
    alignas(16) uint8_t foot[16];                        // sp+16
    alignas(16) uint8_t probe[16];                       // sp+32
    alignas(16) uint8_t mirror[16];                      // sp+48

    const vec4f& start = *reinterpret_cast<const vec4f*>(param4);  // s7
    const vec4f& end = *reinterpret_cast<const vec4f*>(param5);    // s2

    // 0x401B8D10: the segment param4 -> param5 against the plane.
    if (::manager::GetCrossPositionPlaneLine(reinterpret_cast<vec4f*>(param2), plane, start, end) == 1) {
        *flagOut = 1;  // 0x401B8D2C
        return 1;
    }

    // 0x401B8D38..58: probe = param5 + plane.xyz * 10000 (vmulbc.xyz keeps plane.w; vadd.xyz
    // keeps param5's own w, loaded into vf5).
    vec4f scaled = vmulbc_xyz_x(plane, qmtc2(10000.0f));
    store(probe, vadd_xyz(load(param5), scaled));

    // 0x401B8D6C: param5 -> probe gives param5's foot on the plane in sp+16.
    const int32_t footHit = ::manager::GetCrossPositionPlaneLine(reinterpret_cast<vec4f*>(foot), plane, end,
                                                                 *reinterpret_cast<const vec4f*>(probe));
    if (footHit != 1) {  // 0x401B8D78 bnel
        return 0;
    }

    // 0x401B8D80..A0: mirror = foot + (foot - param5), xyz; w from the foot.
    vec4f toFoot = vsub(load(foot), load(param5));
    toFoot.w = load(foot).w;  // vsub.xyz
    store(probe, toFoot);
    store(mirror, vadd_xyz(load(foot), load(probe)));

    // 0x401B8DAC: param4 -> mirror; 0x401B8DB4..B8 return (v0 ^ s3) == 0.
    const int32_t mirrorHit = ::manager::GetCrossPositionPlaneLine(reinterpret_cast<vec4f*>(param2), plane, start,
                                                                   *reinterpret_cast<const vec4f*>(mirror));
    return (mirrorHit == footHit) ? 1 : 0;
}

}  // namespace gamecore

// Exact port of tryToCheckCollision6Dir (RETAIL GAMECORE 0x4018E6C8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40183170 -- character class offsets
// UPGRADED: mods -- tryToCheckCollision6Dir is hookable
inline uint32_t
tryToCheckCollision6Dir(float yOffset,           // f12
                        void* collisionContext,  // a0  SCRGetCollision output record / geometry pointer
                        float* outHitPos,        // a1  vec4 out (lq/sq, 16 bytes)
                        float* startPos,
                        ::manager::CharacterClass* param5,  // a3  character class; +0xD60 and +0xD70 are read
                        const float* param6,                // t0  vec4 INPUT, read whole by `lq v0,0(t0)`
                        float* testPoints,                  // t1  6 x vec4 test points
                        void* param8)                       // t2  forwarded to SCRGetCollision
{
    AOM_MOD_HOOK(tryToCheckCollision6Dir, yOffset, collisionContext, outHitPos, startPos, param5, param6, testPoints,
                 param8);
    // Low-4GB arena: wallSearch goes out as a 4-byte word.
    static thread_local const std::uintptr_t s_wallSearch =
        ::kernel::ps2mem::createPartition(sizeof(std::uint8_t) * 160, 0x10);
    std::uint8_t* const wallSearch = reinterpret_cast<std::uint8_t*>(s_wallSearch);
    float rayStart[4];    // sp+0xA0
    float hitScratch[4];  // sp+0xB0

    // 0x40183174/0x401831C4  lwc1 f20,%lo(0x4020DF70) = 0x7F7FFFFF (FLT_MAX)
    float best;  // f20
    {
        const std::uint32_t seed = 0x7F7FFFFFu;
        std::memcpy(&best, &seed, sizeof best);
    }
    const float bestInit = best;  // 0x401831CC  mov.s f21,f20

    // 0x401831C8/D0  lq v0,0(t0) / sq v0,0(s1) — 16 bytes, then 0x401831D4..DC  Y += yOffset
    std::memcpy(startPos, param6, 16);
    startPos[1] += yOffset;

    // 0x401831E0..0x401831F8  the adjusted Y into the Y lane of all six test points, in the
    // binary's own store order (+0x54 first, +0x44 last in the jal's delay slot).
    testPoints[21] = startPos[1];  // +0x54
    testPoints[1] = startPos[1];   // +0x04
    testPoints[5] = startPos[1];   // +0x14
    testPoints[9] = startPos[1];   // +0x24
    testPoints[13] = startPos[1];  // +0x34
    testPoints[17] = startPos[1];  // +0x44

    {  // probe 0x50
        bool hit = false;
        do {
            float* testPoint = testPoints + (0x50 / 4);

            if (::gamecore::SCRGetCollision(reinterpret_cast<::manager::GeometryPointer*>(collisionContext), startPos,
                                            testPoint, param8) == 0) {
                break;  // 0x401831FC  beq v0,zero
            }

            // 0x40183204  GetGeometryPointerPosition(outHitPos, ctx)
            // Same disclosed host seam as the charrootdyn_detectCharClimbableWall call below: the
            // canonical a1 is a 32-bit PS2 arena address, and `collisionContext` is a host pointer here.
            ::manager::GetGeometryPointerPosition(outHitPos,
                                                  reinterpret_cast<::manager::GeometryPointer*>(collisionContext));
            std::memcpy(rayStart, outHitPos, 16);

            std::uint32_t f13bits;
            std::memcpy(&f13bits, &param5->collisionRadius, 4);

            const std::int32_t rayResult = ::manager::charrootdyn_detectCharClimbableWall(
                0x42C80000u, f13bits, 0x3F000000u, 0x00000000u, reinterpret_cast<std::uint8_t*>(&wallSearch[0]),
                collisionContext, 1, rayStart, startPos, &param5->collisionFinderCount);

            bool blocked = true;
            if (rayResult == 0) {
                // 0x40183250..0x401832B4  three separate nico_GetGeometryPointerAttr reads
                blocked = false;
                if ((::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 4) != 0) {
                    blocked = true;
                } else if ((::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 1) != 0 &&
                           (::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 2) == 0) {
                    blocked = true;
                }
            }
            if (!blocked)
                break;  // 0x401832B8  beq v1,zero

            // 0x401832C0  GetGeometryPointerPosition(sp+0xB0, ctx);  0x401832C8  lwc1 f0,180(sp)
            ::manager::GetGeometryPointerPosition(hitScratch,
                                                  reinterpret_cast<::manager::GeometryPointer*>(collisionContext));
            const float negY = -hitScratch[1];  // 0x401832CC  neg.s f0,f0
            // 0x401832D0/D4  c.olt.s + bc1fl: v0 = 1 and f20 = f0 only when f0 < bestInit.
            if (negY < bestInit) {
                best = negY;  // 0x401832DC  mov.s f20,f0
                hit = true;
                break;  // 0x401832EC  b 0x40183844
            }
            break;  // 0x401832E4  beq v0,zero
        } while (false);
        if (hit)
            return ::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerBackDirectionHang"));
    }  // 0x401831F4
    {  // probe 0x40
        bool hit = false;
        do {
            float* testPoint = testPoints + (0x40 / 4);

            if (::gamecore::SCRGetCollision(reinterpret_cast<::manager::GeometryPointer*>(collisionContext), startPos,
                                            testPoint, param8) == 0) {
                break;
            }

            ::manager::GetGeometryPointerPosition(outHitPos,
                                                  reinterpret_cast<::manager::GeometryPointer*>(collisionContext));
            std::memcpy(rayStart, outHitPos, 16);

            std::uint32_t f13bits;
            std::memcpy(&f13bits, &param5->collisionRadius, 4);

            const std::int32_t rayResult = ::manager::charrootdyn_detectCharClimbableWall(
                0x42C80000u, f13bits, 0x3F000000u, 0x00000000u, reinterpret_cast<std::uint8_t*>(&wallSearch[0]),
                collisionContext, 1, rayStart, startPos, &param5->collisionFinderCount);

            bool blocked = true;
            if (rayResult == 0) {
                blocked = false;
                if ((::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 4) != 0) {
                    blocked = true;
                } else if ((::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 1) != 0 &&
                           (::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 2) == 0) {
                    blocked = true;
                }
            }
            if (!blocked)
                break;

            ::manager::GetGeometryPointerPosition(hitScratch,
                                                  reinterpret_cast<::manager::GeometryPointer*>(collisionContext));
            const float negY = -hitScratch[1];
            if (negY < best) {
                best = negY;
                hit = true;
                break;
            }
            break;
        } while (false);
        if (hit)
            return ::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerFrontDirectionHang"));
    }  // 0x40183304
    {  // probe 0x30
        bool hit = false;
        do {
            float* testPoint = testPoints + (0x30 / 4);

            if (::gamecore::SCRGetCollision(reinterpret_cast<::manager::GeometryPointer*>(collisionContext), startPos,
                                            testPoint, param8) == 0) {
                break;
            }

            ::manager::GetGeometryPointerPosition(outHitPos,
                                                  reinterpret_cast<::manager::GeometryPointer*>(collisionContext));
            std::memcpy(rayStart, outHitPos, 16);

            std::uint32_t f13bits;
            std::memcpy(&f13bits, &param5->collisionRadius, 4);

            const std::int32_t rayResult = ::manager::charrootdyn_detectCharClimbableWall(
                0x42C80000u, f13bits, 0x3F000000u, 0x00000000u, reinterpret_cast<std::uint8_t*>(&wallSearch[0]),
                collisionContext, 1, rayStart, startPos, &param5->collisionFinderCount);

            bool blocked = true;
            if (rayResult == 0) {
                blocked = false;
                if ((::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 4) != 0) {
                    blocked = true;
                } else if ((::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 1) != 0 &&
                           (::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 2) == 0) {
                    blocked = true;
                }
            }
            if (!blocked)
                break;

            ::manager::GetGeometryPointerPosition(hitScratch,
                                                  reinterpret_cast<::manager::GeometryPointer*>(collisionContext));
            const float negY = -hitScratch[1];
            if (negY < best) {
                best = negY;
                hit = true;
                break;
            }
            break;
        } while (false);
        if (hit)
            return ::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerRightDirectionHang"));
    }  // 0x40183414
    {  // probe 0x20
        bool hit = false;
        do {
            float* testPoint = testPoints + (0x20 / 4);

            if (::gamecore::SCRGetCollision(reinterpret_cast<::manager::GeometryPointer*>(collisionContext), startPos,
                                            testPoint, param8) == 0) {
                break;
            }

            ::manager::GetGeometryPointerPosition(outHitPos,
                                                  reinterpret_cast<::manager::GeometryPointer*>(collisionContext));
            std::memcpy(rayStart, outHitPos, 16);

            std::uint32_t f13bits;
            std::memcpy(&f13bits, &param5->collisionRadius, 4);

            const std::int32_t rayResult = ::manager::charrootdyn_detectCharClimbableWall(
                0x42C80000u, f13bits, 0x3F000000u, 0x00000000u, reinterpret_cast<std::uint8_t*>(&wallSearch[0]),
                collisionContext, 1, rayStart, startPos, &param5->collisionFinderCount);

            bool blocked = true;
            if (rayResult == 0) {
                blocked = false;
                if ((::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 4) != 0) {
                    blocked = true;
                } else if ((::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 1) != 0 &&
                           (::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 2) == 0) {
                    blocked = true;
                }
            }
            if (!blocked)
                break;

            ::manager::GetGeometryPointerPosition(hitScratch,
                                                  reinterpret_cast<::manager::GeometryPointer*>(collisionContext));
            const float negY = -hitScratch[1];
            if (negY < best) {
                best = negY;
                hit = true;
                break;
            }
            break;
        } while (false);
        if (hit)
            return ::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerLeftDirectionHang"));
    }  // 0x40183524
    {  // probe 0x10
        bool hit = false;
        do {
            float* testPoint = testPoints + (0x10 / 4);

            if (::gamecore::SCRGetCollision(reinterpret_cast<::manager::GeometryPointer*>(collisionContext), startPos,
                                            testPoint, param8) == 0) {
                break;
            }

            ::manager::GetGeometryPointerPosition(outHitPos,
                                                  reinterpret_cast<::manager::GeometryPointer*>(collisionContext));
            std::memcpy(rayStart, outHitPos, 16);

            std::uint32_t f13bits;
            std::memcpy(&f13bits, &param5->collisionRadius, 4);

            const std::int32_t rayResult = ::manager::charrootdyn_detectCharClimbableWall(
                0x42C80000u, f13bits, 0x3F000000u, 0x00000000u, reinterpret_cast<std::uint8_t*>(&wallSearch[0]),
                collisionContext, 1, rayStart, startPos, &param5->collisionFinderCount);

            bool blocked = true;
            if (rayResult == 0) {
                blocked = false;
                if ((::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 4) != 0) {
                    blocked = true;
                } else if ((::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 1) != 0 &&
                           (::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 2) == 0) {
                    blocked = true;
                }
            }
            if (!blocked)
                break;

            ::manager::GetGeometryPointerPosition(hitScratch,
                                                  reinterpret_cast<::manager::GeometryPointer*>(collisionContext));
            const float negY = -hitScratch[1];
            if (negY < best) {
                best = negY;
                hit = true;
                break;
            }
            break;
        } while (false);
        if (hit)
            return ::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerDownDirectionHang"));
    }  // 0x40183634
    {  // probe 0x00
        bool hit = false;
        do {
            float* testPoint = testPoints + (0x00 / 4);

            if (::gamecore::SCRGetCollision(reinterpret_cast<::manager::GeometryPointer*>(collisionContext), startPos,
                                            testPoint, param8) == 0) {
                break;
            }

            ::manager::GetGeometryPointerPosition(outHitPos,
                                                  reinterpret_cast<::manager::GeometryPointer*>(collisionContext));
            std::memcpy(rayStart, outHitPos, 16);

            std::uint32_t f13bits;
            std::memcpy(&f13bits, &param5->collisionRadius, 4);

            const std::int32_t rayResult = ::manager::charrootdyn_detectCharClimbableWall(
                0x42C80000u, f13bits, 0x3F000000u, 0x00000000u, reinterpret_cast<std::uint8_t*>(&wallSearch[0]),
                collisionContext, 1, rayStart, startPos, &param5->collisionFinderCount);

            bool blocked = true;
            if (rayResult == 0) {
                blocked = false;
                if ((::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 4) != 0) {
                    blocked = true;
                } else if ((::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 1) != 0 &&
                           (::gamecore::nico_GetGeometryPointerAttr(collisionContext) & 2) == 0) {
                    blocked = true;
                }
            }
            if (!blocked)
                break;

            ::manager::GetGeometryPointerPosition(hitScratch,
                                                  reinterpret_cast<::manager::GeometryPointer*>(collisionContext));
            const float negY = -hitScratch[1];
            if (negY < best) {
                best = negY;
                hit = true;
                break;
            }
            break;
        } while (false);
        if (hit)
            return ::kernel::xff_import::rd32(
                ::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRPlayerUpDirectionHang"));
    }  // 0x40183744

    return 0;  // 0x40183840  daddu v0,zero,zero
}
