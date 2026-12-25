#pragma once

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport: the runtime-linked kind / condition imports
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "collision_db_header_struct.h"
#include "collision_point_struct.h"
#include "../animation/anime_table_sheet_struct.h"
#include "../effects/wind_emitter_struct.h"
#include "../particle/shot_flash_backend.h"

namespace kernel {}  // namespace kernel

namespace manager {
extern int DldSysUndefSymbol;                                     // 'DldSysUndefSymbol' slot *(0x40032f94) (:256)
extern std::uint32_t animeTableExecObj;                           // ExecAnimeTableInfo objHandle (:376)
extern std::uint32_t animeTableExecParam3, animeTableExecParam4;  // ctx objHandle2 / flagE8 (:378)

std::int32_t SequenceKickSE(std::int32_t node, std::int32_t geoPtr);  // 0x402e1f58

std::int32_t GetCollisionDBAttributeAdr(const std::uint8_t* collResult);  // 0x402A0860
}  // namespace manager

extern "C" {

std::int32_t testVariableXZSurfaceHit(std::uint8_t* out, std::uint8_t* pos, std::uint8_t* testPos, std::int32_t obj);

float windEmitterSphereRate(std::uint8_t* outA, std::uint8_t* outB, std::int32_t windGeo, std::int32_t zone);
float windEmitterBoxRate(std::uint8_t* outA, std::uint8_t* outB, std::int32_t windGeo, std::int32_t zone);
float windEmitterJudgeVolumeRate(std::uint8_t* outA, std::uint8_t* outB, std::int32_t windGeo, std::int32_t zone);

void effectParticleKickSpawn(::manager::GeometryPointer* descOut, std::int32_t obj);

std::int32_t boot_particle_emitter(std::int32_t node, std::int32_t geoPtr, std::int32_t delFn, std::int32_t subLink);

std::int32_t AW_CreateSubLinkObjByGeometryPointer(std::int32_t geoPtr,
                                                  std::int32_t slot);  // 0x4028fd20
}  // extern "C"
std::int32_t kickLWS(std::uint8_t* layoutClass, std::int32_t a1, std::int32_t gp, std::int32_t targetObj,
                     std::int32_t a4, std::int32_t triggerObj);  // 0x40284118
namespace manager {
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);  // 0x402abc88
std::int32_t* ClipCollisionFinderCallBack(std::uint8_t* rayCtx, const float* rayParams, const std::int32_t* raySegment,
                                          std::int32_t* collDB, void* filterCB,
                                          std::int32_t filterParam);  // 0x402a09f0
}

// Exact port of CheckUnderVariableXZSurface (RETAIL MANAGER 0x402AE610)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402A1E58 -- layout class: collision data +0x17C -> +0x184
// UPGRADED: mods -- CheckUnderVariableXZSurface is hookable
extern "C" std::int64_t CheckUnderVariableXZSurface(std::uint8_t* out, const std::uint8_t* p1, const std::uint8_t* p2,
                                                    const std::uint8_t* worldP) {
    AOM_MOD_HOOK(CheckUnderVariableXZSurface, out, p1, p2, worldP);
    std::uint8_t* const pos = const_cast<std::uint8_t*>(p1);
    std::uint8_t* const test_pos = const_cast<std::uint8_t*>(p2);
    const std::uint8_t* const surface_data = worldP;
    alignas(16) std::uint8_t hitq[16];  // sp+0x00 (s7) hit point

    std::int32_t found = 0;    // s8
    std::int32_t lastObj = 0;  // s1
    std::int32_t obj = ::kernel::isysGroupForFirst(
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(surface_data))));  // s0

    while (obj != 0) {
        lastObj = obj;  // PS2: lw s1,0(s0) (host identity)
        ::manager::LayoutClass* lay = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // jal 0x4026f1a0 (#1)
        if (lay->collisionEnable != 0) {                                     // lb v1,440(v0)
            lay = ::manager::GetLayoutClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // jal 0x4026f1a0 (#2)
            ::manager::CollisionDbHeader* const rec = ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(
                ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                    static_cast<std::uint32_t>(lay->collisionData.addr))
                    ->header20.addr);
            bool hit = false;                                             // v1
            if (!(rec->version < 2)) {                                    // slti v0,v0,2 ; bnel -> v1=0
                if (static_cast<std::int32_t>(rec->polygonCount) != 0) {  // lw v0,56(v1) ; beq
                    hit = ::testVariableXZSurfaceHit(hitq, pos, test_pos, obj) != 0;
                }
            }
            if (hit) {                 // beq v1,zero -> next
                if (out != nullptr) {  // beq s2,zero,0x400f1fe4
                    ::manager::CollisionPoint* const point = reinterpret_cast<::manager::CollisionPoint*>(out);
                    std::memcpy(point->hitPoint, hitq, 16);  // lq v0,0(sp); sq v0,64(s2)
                    ::manager::LayoutClass* const lay3 = ::manager::GetLayoutClass(
                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // (#3)
                    point->geometryPointer00.object = obj;                               // sw s1,0(s2)
                    const ::kernel::Mat4* const m = lay3->nodeMatrices2.get();           // lw v1,344(v0)
                    const float* r0 = m->m[0];
                    const float* r1 = m->m[1];
                    const float* r2 = m->m[2];
                    const float* tr = m->m[3];
                    // vf25.x = vf0.x - vf0.w = -1 ; vf28.xyz = tr.xyz * -1 ; vf28.w = 0
                    const float nx = -tr[0], ny = -tr[1], nz = -tr[2];
                    // pextlw/pextuw/pcpyld/pcpyud word shuffle == 3x3 transpose
                    // (4th input row = vf0 = {0,0,0,1}, so each t*r.w lane = 0):
                    const float invRow0[4] = {r0[0], r1[0], r2[0], 0.0f};
                    const float invRow1[4] = {r0[1], r1[1], r2[1], 0.0f};
                    const float invRow2[4] = {r0[2], r1[2], r2[2], 0.0f};
                    float invRow3[4];
                    for (int l = 0; l < 4; ++l)
                        invRow3[l] = invRow0[l] * nx + invRow1[l] * ny + invRow2[l] * nz;
                    invRow3[3] = 1.0f;
                    // vf10 = [t0r t1r t2r t3r] * hitq  (the second vmula chain)
                    const float* h = reinterpret_cast<const float*>(hitq);
                    float local[4];
                    for (int l = 0; l < 4; ++l)
                        local[l] = invRow0[l] * h[0] + invRow1[l] * h[1] + invRow2[l] * h[2] + invRow3[l] * h[3];
                    std::memcpy(point->geometryPointer00.position, local, 16);          // sqc2 vf10,0(s5)
                    point->geometryPointer00.state = ::manager::kGeoPtrVariableXzSurf;  // sw 10,48(s2)
                }
                found = obj;  // delay slot: daddu s8,s1
                break;        // -> 0x400f2008
            }
        }
        obj = ::kernel::isysGroupForNext(obj);  // jal 0x40019c50
    }
    if (lastObj != 0)
        ::kernel::isysGroupForExit(lastObj);  // jal 0x40019d38 (s1)
    return static_cast<std::int64_t>(found);  // daddu v0,s8 (sign-extend)
}

// Exact port of collectWindZones (PREVIEW MANAGER 0x402BF7F0)
// Name invented: not in the binary
// UPGRADED: mods -- collectWindZones is hookable
// raw MIPS reloc2 0x4010f7f0..0x4010fa34.
extern "C" std::int32_t collectWindZones(std::int32_t windGeoPtr) {
    AOM_MOD_HOOK(collectWindZones, windGeoPtr);
    std::uint8_t* const bss =
        ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(cell::manager::bossDeathEffectPos));
    std::uint8_t* const slotTable = bss + 10176;   // s6
    std::uint8_t* const resultBase = bss + 10704;  // s3

    std::int32_t inserted = 0;                                                                  // s1
    for (std::int32_t slot = 0; slot < 80; ++slot) {                                            // s2/s5
        const std::int32_t obj = *reinterpret_cast<const std::int32_t*>(slotTable + slot * 4);  // lw s0,0(s5)
        if (obj == 0)
            continue;  // beq s0,zero
        const ::manager::WindEmitter* const emitter =
            ::kernel::ps2mem::ps2ptr<::manager::WindEmitter>(static_cast<std::uint32_t>(obj));
        if (emitter->active != 1)
            continue;  // bnel *(s0+0xa0),1

        const std::int32_t mode = emitter->type;  // lw v0,0(s0)
        alignas(16) std::uint8_t outA[16];        // sp+0x10 (a0)
        alignas(16) std::uint8_t outB[16];        // sp+0x00 (a1)
        float intensity;                          // f1
        if (mode == 0) {
            intensity = ::windEmitterSphereRate(outA, outB, windGeoPtr, obj);  // jal 0x2c0730
        } else if (mode == 1) {                                                // v1 = *(s0+0xa0) = 1
            intensity = ::windEmitterBoxRate(outA, outB, windGeoPtr, obj);     // jal 0x2c0830
        } else {
            intensity = ::windEmitterJudgeVolumeRate(outA, outB, windGeoPtr, obj);  // jal 0x2c08e8
        }

        // c.olt.s f0(=0),f1 ; bc1fl 0x4010f9fc — not-kept path only
        if (!(0.0f < intensity))
            continue;

        const std::int32_t kindRec = static_cast<std::int32_t>(emitter->windResource.addr);  // lw v1,4(s0)
        const std::int32_t key =
            ::kernel::ps2mem::ps2ptr<::manager::SWindEffectData>(static_cast<std::uint32_t>(kindRec))
                ->priority;  // a3 = *(v1+0)

        // sentinel 0xfffe7960 (lui 0xfffe; ori 0x7960): head write, return 1
        if (key == static_cast<std::int32_t>(0xfffe7960u)) {
            ::manager::WindZoneHit* const head = reinterpret_cast<::manager::WindZoneHit*>(resultBase);
            head->slot = slot;                                 // sw s2,0(s3)
            std::memcpy(head->direction, outB, 16);            // sq *(sp),16(s3)
            head->intensity = intensity;                       // swc1 f1,4(s3)
            head->lengthSq = *reinterpret_cast<float*>(outA);  // swc1 f0(=sp+16w),8(s3)
            return 1;                                          // s1 = 1
        }

        // insert-position search (0x4010f8f8..0x4010f964): first t0 with
        // existingKey < key -> t1 = t0; none -> t1 = -1 (append).
        std::int32_t insertAt = -1;  // t1
        for (std::int32_t recIdx = 0; recIdx < inserted; ++recIdx) {
            const std::int32_t recZone =
                reinterpret_cast<::manager::WindZoneHit*>(resultBase + recIdx * 32)->slot;              // *(s3+t0*32)
            const std::int32_t zObj = *reinterpret_cast<const std::int32_t*>(slotTable + recZone * 4);  // *(s6+zone*4)
            const std::int32_t eKey =
                ::kernel::ps2mem::ps2ptr<::manager::SWindEffectData>(
                    ::kernel::ps2mem::ps2ptr<::manager::WindEmitter>(static_cast<std::uint32_t>(zObj))
                        ->windResource.addr)
                    ->priority;  // *(*(zObj+4)+0)
            if (eKey < key) {
                insertAt = recIdx;
                break;
            }  // slt; beql/t1=t0
        }

        std::int32_t pos;
        if (insertAt == -1) {  // beq t1,-1 (append)
            pos = inserted;
        } else {
            // shift records [t1 .. inserted-1] DOWN one 32-byte slot
            // (0x4010f990..0x4010f9c4, 4x ld/sd per record, high-to-low).
            for (std::int32_t k = inserted - 1; k >= insertAt; --k)
                std::memmove(resultBase + (k + 1) * 32, resultBase + k * 32, 32);
            pos = insertAt;
        }
        ++inserted;  // addiu s1,s1,1

        ::manager::WindZoneHit* const rec =
            reinterpret_cast<::manager::WindZoneHit*>(resultBase + pos * 32);  // 0x4010f9d8..
        rec->intensity = intensity;                                            // swc1 f1,4(v0)
        std::memcpy(rec->direction, outB, 16);                                 // sq *(sp),16(v0)
        rec->lengthSq = *reinterpret_cast<float*>(outA);                       // swc1 f0,8(v0)
        rec->slot = slot;                                                      // sw s2,0(v0)
    }
    return inserted;  // daddu v0,s1
}

namespace manager {
namespace dyncoll_b31 {

// Exact port of evalWindZoneElementVector (PREVIEW MANAGER 0x402C0620)
// Name invented: not in the binary
// UPGRADED: mods -- evalWindZoneElementVector is hookable
// raw MIPS reloc2 0x40110620..0x4011072c — TRUE 5-operand ABI,
inline void evalWindZoneElementVector(void* out, std::int32_t entry, std::int32_t vsrc, float strength,
                                      float lengthSq) {
    AOM_MOD_HOOK(evalWindZoneElementVector, out, entry, vsrc, strength, lengthSq);
    const ::manager::WindEmitter* const emitter =
        ::kernel::ps2mem::ps2ptr<::manager::WindEmitter>(static_cast<std::uint32_t>(entry));
    const std::int32_t kind = static_cast<std::int32_t>(emitter->windResource.addr);  // lw v0,4(a1)
    const std::int32_t mode = ::kernel::ps2mem::ps2ptr<::manager::SWindEffectData>(static_cast<std::uint32_t>(kind))
                                  ->velocityMode;  // lw v1,4(v0)

    if (mode == 0) {                              // bne v1,zero,0x40110640
        std::memcpy(out, emitter->velocity, 16);  // lq v0,224(a1); sq v0,0(a0)
        return;
    }
    if (mode == 4) {  // bnel v1,4 (likely)
        // lq ZeroVector (reloc sym_idx=2739)
        std::memcpy(out, ::ZeroVector, 16);
        return;
    }
    // lwc1 f0,208(a1) in the bnel taken-delay; mul.s f12,f12,f0 in the bne
    // delay @0x40110664 (non-likely -> executes for modes 1/2/default).
    const float scale = emitter->speed;
    strength = strength * scale;

    if (mode == 1) {  // bne v1,a3(=1)
        // vf5 = *(entry+0xc0); vf5.xyz *= f12 (vmulbc.xyz.x — w PRESERVED)
        const float* v = emitter->direction;
        float o[4] = {v[0] * strength, v[1] * strength, v[2] * strength, v[3]};
        std::memcpy(out, o, 16);
        return;
    }
    if (mode == 2) {  // bnel v1,2 (likely)
        // sqrt.s f0,f13 (EE FPU sqrt of |x|); div.s f0,f12,f0;
        // vf5 = *(a2); vf5.xyz *= f0 (w preserved).
        const float denom = vu0::vsqrt(lengthSq);
        const float s = ::vu0::ps2_div(strength, denom);
        const float* v =
            reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vsrc)));
        float o[4] = {v[0] * s, v[1] * s, v[2] * s, v[3]};
        std::memcpy(out, o, 16);
        return;
    }
    const float ax =
        *reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vsrc)) + 0);
    const float az =
        *reinterpret_cast<float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(vsrc)) + 8);
    const float len = vu0::vsqrt(ax * ax + az * az);  // dir.y = 0
    const float s = ::vu0::ps2_div(strength, len);
    float o[4] = {ax * s, 0.0f, az * s, 0.0f};
    std::memcpy(out, o, 16);
}

}  // namespace dyncoll_b31
}  // namespace manager

// Exact port of charrootdyn_slideExceptionJudgeCB (RETAIL MANAGER 0x40261CE8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025C618 -- a1 is now the PS2 address of the two flag
// words charrootdyn_getSlideCollisionJudgeCBArg fills, or 0
// UPGRADED: mods -- charrootdyn_slideExceptionJudgeCB is hookable
extern "C" std::int64_t charrootdyn_slideExceptionJudgeCB(std::int32_t* entry, std::int32_t param) {
    AOM_MOD_HOOK(charrootdyn_slideExceptionJudgeCB, entry, param);
    const std::int32_t attr = ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(entry));
    const std::uint64_t val = *::kernel::ps2mem::ps2ptr<std::uint64_t>(static_cast<std::uint32_t>(attr));
    const bool kind9 = (val & ::manager::kCollisionAttrEtcMask) ==
                       ::manager::kCollisionEtcEdgepointOnlyCol;  // (0xF800 << 20), (0x9000 << 19)
    if (param == 0) {
        if (kind9)
            return 0;
    } else {
        const std::int32_t* const flags = ::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(param));
        if (flags[1] == 0 && kind9)
            return 0;
        if (flags[0] != 0)
            return 1;
    }
    return (val & ::manager::kCollisionAttrActionMask) != ::manager::kCollisionActOnehandEdge;
}

// Exact port of collisionSurfTypeExclude30CB (PREVIEW MANAGER 0x4025F688)
//   raw MIPS reloc2 0x400af688 (13 insns).  Byte-for-byte the
extern "C" std::int64_t collisionSurfTypeExclude30CB(std::int32_t* entry, std::int32_t unusedFilterArg) {
    const std::int32_t attr =
        ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(entry));             // jal 0x2a0860
    const std::int64_t val = *::kernel::ps2mem::ps2ptr<std::int64_t>(static_cast<std::uint32_t>(attr));  // ld v0,0(v0)
    return ((val & ::manager::kCollisionAttrActionMask) ^ ::manager::kCollisionActGripWall) !=
           0;  // and v1; xor a0; sltu
}

// Exact port of collisionSurfTypeStateFilterCB (RETAIL MANAGER 0x40265138), unnamed FUN_40265138
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025FED8 -- five state bytes: state[1] gates the kind-9 reject, the flag goes to state[4], bit 62 decides a flagged hit
// UPGRADED: mods -- collisionSurfTypeStateFilterCB is hookable
extern "C" std::int64_t collisionSurfTypeStateFilterCB(std::int32_t* entry, std::int8_t* state) {
    AOM_MOD_HOOK(collisionSurfTypeStateFilterCB, entry, state);
    const std::int32_t attr = ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(entry));
    const std::uint64_t val = *::kernel::ps2mem::ps2ptr<std::uint64_t>(static_cast<std::uint32_t>(attr));

    const std::uint32_t masked = static_cast<std::uint32_t>(val) & ::manager::kCollisionAttrActionMask;
    if (state[0] != 0 && masked == ::manager::kCollisionActOnehandEdge)
        return 0;
    if (state[1] == 0 && (val & ::manager::kCollisionAttrEtcMask) ==
                             ::manager::kCollisionEtcEdgepointOnlyCol)  // (0xF800 << 20), (0x9000 << 19)
        return 0;

    const bool flag = masked == ::manager::kCollisionActJumpWall || masked == ::manager::kCollisionActFallWall ||
                      masked == ::manager::kCollisionActFlyWall;
    state[4] = static_cast<std::int8_t>(flag);
    if (state[2] == 0 || !flag)
        return 1;
    return (val & (1ULL << 62)) != 0 ? 1 : 0;
}

// Exact port of collisionStateLatchCB (RETAIL MANAGER 0x402651F8), unnamed FUN_402651f8
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4025FF80 -- state bytes one up: reads state[4], latches state[3] / state[2]
// UPGRADED: mods -- collisionStateLatchCB is hookable
extern "C" std::int64_t collisionStateLatchCB(std::int32_t record, std::int32_t result, std::int8_t* state) {
    AOM_MOD_HOOK(collisionStateLatchCB, record, result, state);
    if (state[4] != 0) {
        state[3] = 1;
        return 1;
    }
    if (result == 1)
        state[2] = static_cast<std::int8_t>(result);
    return 1;
}

// Exact port of hslideHitPairSurfaceJudge (RETAIL MANAGER 0x40265228), unnamed FUN_40265228
// Name invented: not in the binary
// UPGRADED: mods -- hslideHitPairSurfaceJudge is hookable
extern "C" std::int64_t hslideHitPairSurfaceJudge(std::int32_t* entryA, std::int32_t* entryB) {
    AOM_MOD_HOOK(hslideHitPairSurfaceJudge, entryA, entryB);
    const auto surfType = [](std::int32_t* entry) -> std::uint32_t {
        const std::int32_t attr = ::manager::GetCollisionDBAttributeAdr(reinterpret_cast<const std::uint8_t*>(entry));
        return static_cast<std::uint32_t>(*::kernel::ps2mem::ps2ptr<std::uint64_t>(static_cast<std::uint32_t>(attr))) &
               ::manager::kCollisionAttrActionMask;
    };
    const std::uint32_t a = surfType(entryA);
    if (a == ::manager::kCollisionActJumpWall || a == ::manager::kCollisionActFallWall ||
        a == ::manager::kCollisionActFlyWall)
        return 1;
    const std::uint32_t b = surfType(entryB);
    return (b == ::manager::kCollisionActJumpWall || b == ::manager::kCollisionActFallWall ||
            b == ::manager::kCollisionActFlyWall)
               ? 1
               : 0;
}

// Exact port of charrootdyn_checkUnderWater (PREVIEW MANAGER 0x4025C650)
// UPGRADED: mods -- charrootdyn_checkUnderWater is hookable
extern "C" std::int32_t charrootdyn_checkUnderWater(std::uint8_t* outPos, std::uint8_t* posPtr, std::int32_t surfDB,
                                                    std::int32_t clipDB, float hOff) {
    AOM_MOD_HOOK(charrootdyn_checkUnderWater, outPos, posPtr, surfDB, clipDB, hOff);
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(0xF0, 0x10);
    std::uint8_t* const surfRes = reinterpret_cast<std::uint8_t*>(s_frame + 0x10);  // sp+0x10..0x5f
    std::uint8_t* const tp = reinterpret_cast<std::uint8_t*>(s_frame);              // sp+0x00
    std::memcpy(tp, posPtr, 16);                                                    // lq v0,0(s1); sq v0,0(sp)
    *reinterpret_cast<float*>(tp + 4) += hOff;                                      // add.s f0,f0,f20

    if (::CheckUnderVariableXZSurface(surfRes, posPtr, tp,
                                      reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(
                                          static_cast<std::uint32_t>(surfDB)))) == 0)  // jal 0x2a1e58
        return 0;                                                                      // beq v0,zero (t1=0 delay)

    std::uint8_t* const clipRes = reinterpret_cast<std::uint8_t*>(s_frame + 0x60);  // sp+0x60..0xaf
    std::uint8_t* const tp2 = reinterpret_cast<std::uint8_t*>(s_frame + 0xb0);      // sp+0xb0
    std::memcpy(tp2, posPtr, 16);                                                   // lq v0,0(s1)
    *reinterpret_cast<float*>(tp2 + 4) += hOff;
    // ClipCollisionFinderCallBack reads its a1 as the ray start itself (0x4025C6A4 `daddu a1,s1,zero`).
    const std::int32_t* hc = ::manager::ClipCollisionFinderCallBack(
        clipRes, reinterpret_cast<const float*>(posPtr), reinterpret_cast<const std::int32_t*>(tp2),
        reinterpret_cast<std::int32_t*>(
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(clipDB)))),
        reinterpret_cast<void*>(&charrootdyn_slideExceptionJudgeCB),
        0);               // t0=0x4025C618 cb, t1=0
    if (hc != nullptr) {  // beq v0,zero,0x400ac6ec
        const float surfY = reinterpret_cast<::manager::CollisionPoint*>(surfRes)->hitPoint[1];  // lwc1 f0,84(sp)
        const float clipY = reinterpret_cast<::manager::CollisionPoint*>(clipRes)->hitPoint[1];  // lwc1 f1,164(sp)
        if (surfY < clipY)
            return 0;  // c.olt.s f0,f1; bc1t (v0=0)
    }
    std::memcpy(outPos, surfRes + 0x40, 16);  // lq v1,80(sp); sq v1,0(s2)
    return 1;                                 // addiu v0,zero,1
}

extern "C" void shockRequestCalcVol(std::int32_t node, std::uint8_t* vec);  // geometry/add_layout_obj_sub_link.h

// Exact port of animeTableKickEffKind (RETAIL MANAGER 0x402EEFA8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x402E07B0 -- a _ShockList entry kicks shockRequestCalcVol at the geometry position
// UPGRADED: shot_flash -- the last colossus's charge and muzzle effects kick in front of the shot's palm, on its line
// UPGRADED: mods -- animeTableKickEffKind is hookable
extern "C" std::int32_t animeTableKickEffKind(std::int32_t node, std::int32_t mode /*mode: not read*/) {
    AOM_MOD_HOOK(animeTableKickEffKind, node, mode);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t undef = static_cast<std::uint32_t>(::manager::DldSysUndefSymbol);
    const std::int32_t s0 = node;
    const std::uint32_t childRefAddr =
        static_cast<std::uint32_t>(s0) +
        static_cast<std::uint32_t>(offsetof(::manager::EffKind, childRef));  // addiu s3,s0,4

    {
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(childRefAddr);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(childRefAddr - tag.back()) : 0u;
        if (base == 0 || base == undef ||
            ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize ==
                0)
            return 0;  // beq v0,zero -> 0x40130b28
    }

    // sp+0x00..0x3f descriptor and sp+0x40 gpPos, in the low-4GB arena: the descriptor's address
    // is the PS2 a1/t1 word below.
    static thread_local const std::uintptr_t s_desc = ::kernel::ps2mem::createPartition(0x70, 0x10);
    ::manager::GeometryPointer* const desc = reinterpret_cast<::manager::GeometryPointer*>(s_desc);
    const std::int32_t descAddr = static_cast<std::int32_t>(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(desc)));  // the PS2 a1/t1 slot value
    ::effectParticleKickSpawn(desc,
                              s0);  // jal 0x2e0440 (a0=sp,a1=s0)

    bool ok;  // v1
    std::uint32_t a28 = 0;
    {
        const std::uint32_t ref =
            static_cast<std::uint32_t>(s0) + static_cast<std::uint32_t>(offsetof(::manager::EffKind, conditionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != undef)
            a28 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    if (a28 == 0) {
        ok = true;                                 // beq a0,zero -> v1=1
    } else if (a28 != ::kernel::xff_import::rd32(  // lui/lw 0x402e08a4/a8
                          ::kernel::xff_import::resolveImport("GPConditionCheckType_UNDERWATER"))) {
        ok = false;  // bnel a0,v1 -> v1=0
    } else {
        std::uint8_t* const gpPos = reinterpret_cast<std::uint8_t*>(s_desc + 0x40);  // sp+0x40
        ::manager::GetGeometryPointerPosition(reinterpret_cast<float*>(gpPos),
                                              desc);  // jal 0x2abc88 (a0=sp+0x40,a1=sp)
        ::manager::CharacterClass* const cc1 = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::manager::animeTableExecObj))))));  // -> s2
        ::manager::CharacterClass* const cc2 = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::manager::animeTableExecObj))))));
        std::int32_t surfDB = cc1->characterTypeGroups;
        const std::int16_t idx = cc2->characterType;
        surfDB += static_cast<std::int32_t>(idx) * 4;  // sll 2; addu s1,s1,v1
        const std::int32_t cc3 =
            static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::manager::animeTableExecObj)))));
        alignas(16) std::uint8_t surfPos[16];  // sp+0x50
        const std::int32_t r = ::charrootdyn_checkUnderWater(
            surfPos, gpPos, surfDB, cc3 + static_cast<int>(offsetof(::manager::CharacterClass, collisionFinderCount)),
            0.0f);    // jal 0x25c650, f12=0
        ok = r != 0;  // bne v0,zero -> v1=1
    }
    if (!ok)
        return 0;  // beq v1,zero -> 0x40130b2c

    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(childRefAddr);
    std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(childRefAddr - tag.back()) : 0u;
    if (base == undef)
        base = 0;
    // 0x40130960 lw v1,8(a1): a1 = 0 for a null or undefined base, no guard.
    const std::uint32_t k = ps2ptr<::kernel::SheetHeader>(base)->type.addr;
    const std::int32_t s3node =
        static_cast<std::int32_t>(base != 0 ? ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize
                                            : 0u);

    if (k == ::kernel::xff_import::resolveImport("_SeList"))                   // lui/addiu 0x402e095c/64
        return ::manager::SequenceKickSE(s3node, descAddr);                    // jal 0x2e1f58
    if (k == ::kernel::xff_import::resolveImport("_ScriptAnimationObjDef")) {  // lui/addiu 0x402e0a1c/24
        return ::kickLWS(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(s3node)),  // jal 0x284118
                         static_cast<std::int32_t>(::manager::animeTableExecObj),
                         static_cast<std::int32_t>(::manager::animeTableExecParam3), 0,
                         static_cast<std::int32_t>(::manager::animeTableExecParam4), descAddr);
    }
    if (k == ::kernel::xff_import::resolveImport("_ShockList")) {                       // 402ef2ec..f8
        std::uint8_t* const shockPos = reinterpret_cast<std::uint8_t*>(s_desc + 0x60);  // sp+96
        ::manager::GetGeometryPointerPosition(reinterpret_cast<float*>(shockPos),
                                              desc);  // 402ef308
        ::shockRequestCalcVol(s3node, shockPos);      // 402ef36c
        return 0;                                     // 402ef378
    }
    ::manager::shot_flash::alignToShot(desc, s3node);
    return ::manager::SequenceKickParticle(s3node, descAddr);  // jal 0x2e1e00
}
