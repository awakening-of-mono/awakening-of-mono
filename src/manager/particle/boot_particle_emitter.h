#pragma once
#include "../../kernel/math/ios_math_constants.h"

#include <cstdint>
#include <cstring>
#include <cmath>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../collision/collision_db_header_struct.h"
#include "../animation/anime_table_sheet_struct.h"
#include "../animation/skel_focus_def_struct.h"

namespace kernel {
void SetQuaternionByAxisRotateVWithNoRegularize(float* q, std::int16_t angle,
                                                const float* axis);             // 0x4000F9D8
void GetQuaternionByAxisDirZY(float* q, const float* zDir, const float* yDir);  // 0x4000DC80
}  // namespace kernel

// ---------------------------------------------------------------------------
// manager:: in-TU callee decls (copied VERBATIM from the cited precedent).
// ---------------------------------------------------------------------------
namespace manager {
std::int64_t ClipCollisionDirectCallBackOneObj(unsigned char* outResult, float const* dirVec, float* rayStruct,
                                               unsigned long long layoutHandle, int cb1, int cb2, int cb3, int cbParam);
uint8_t* GetGeometryPointerCollisionDB(::manager::GeometryPointer* geo);
namespace dynclose_repro_testtri_detail {
inline int32_t resolveTriangleId(const std::uint8_t* entry);
}  // namespace dynclose_repro_testtri_detail
// GetGeometryPointerQuaternion (0x402ABFA0)
void GetGeometryPointerQuaternion(float* out, ::manager::GeometryPointer* geo);
const float* GetGeometryPointerSurfacePlane(::manager::GeometryPointer* geo);
int32_t get_top_emitter_list_from_particle_geodisp(int64_t geodispPtr);
int32_t PlayScriptAnimationSequence(int32_t animContext, int32_t cleanupObj, int32_t startFrame, int32_t mode);
void isysAddGroupWithLinkParam(int32_t obj, int32_t groupId, int param3, int param4);

extern std::uint32_t animeTableExecObj;
extern int animeTableExecGeometryPointer;

extern std::uint8_t (&animeTableExecEffectQuat)[16];
}  // namespace manager

namespace manager {
void* CreateScriptAnimationSequence(std::uint8_t* seqParams);
}  // 0x40283f88
extern "C" {

void finalDyncloseHandler(std::int32_t lwsObj, std::int32_t target, std::int32_t nodeSlot, float f12, float f13);

std::int32_t tryJoinNearbyParticleGeodisp(std::int32_t listSlot, std::uint8_t* pos, std::int32_t node,
                                          std::int32_t geoPtr, std::int32_t delFn, std::int32_t subLink,
                                          std::int32_t axisMode);

std::int32_t create_and_boot_particle_geodisp(std::int32_t node, std::int32_t geoPtr, std::int32_t deleteFunc,
                                              std::int32_t subLink, std::int32_t axisMode);
}  // extern "C"

int32_t kickLWS(uint8_t* layoutClass, int32_t a1, int32_t gp, int32_t targetObj, int32_t a4, int32_t triggerObj);

namespace manager {
bool CheckLegalCollisionGP(const ::manager::GeometryPointer* collDB);
unsigned int rand(void);                                                                     // 0x402e6330
void GetGeometryPointerPosition(float* out, ::manager::GeometryPointer* geo);                // 0x402abc88
void CopyGeometryPointer(::manager::GeometryPointer* dst, ::manager::GeometryPointer* src);  // 0x402ac6b8
inline std::int32_t GetGeometryPointerObject(::manager::GeometryPointer* geo);               // 0x402ac8c8
void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, std::int32_t obj, std::int32_t zero, void* quat,
                                    void* vec);  // 0x402acb68
}  // namespace manager

namespace manager {
extern int32_t DldSysUndefSymbol;
}  // DldSysUndefSymbol sentinel VALUE
namespace manager {
inline void SetGeometryPointerNodePosStateGlobalRot(::manager::GeometryPointer* geoPtr, uint32_t nodeId,
                                                    uint32_t boneId, uint32_t* rotVec, uint32_t* posVec);
}

// Exact port of testVariableXZSurfaceHit (RETAIL MANAGER 0x4029D880)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40293498 -- layout class: collision data +0x17C -> +0x184
// raw MIPS reloc2 0x400e3498..0x400e3930 (294 insns).
// UPGRADED: mods -- testVariableXZSurfaceHit is hookable
extern "C" std::int32_t testVariableXZSurfaceHit(std::uint8_t* out, std::uint8_t* pos, std::uint8_t* testPos,
                                                 std::int32_t obj) {
    AOM_MOD_HOOK(testVariableXZSurfaceHit, out, pos, testPos, obj);
    using namespace vu0;

    ::manager::LayoutClass* const lay =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));  // jal 0x26f1a0
    ::manager::CollisionDbHeader* const rec =
        ::kernel::ps2mem::ps2ptr<::manager::CollisionDbHeader>(static_cast<std::uint32_t>(static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionData>(
                static_cast<std::uint32_t>(static_cast<const std::int32_t>(lay->collisionData.addr)))
                ->header20.addr)));                                    // s3
    std::int32_t ent = static_cast<std::int32_t>(rec->polygons.addr);  // s1
    const float* mFwd = reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(
        static_cast<std::uint32_t>(static_cast<const std::int32_t>(lay->nodeMatrices10.addr))));

    alignas(16) float localPos[4];   // sp+0
    alignas(16) float localTest[4];  // sp+16
    store(localPos,
          mat4_mul_vec4(load(mFwd), load(mFwd + 4), load(mFwd + 8), load(mFwd + 12), load(pos)));  // sqc2 vf10,0(sp)
    store(localTest, mat4_mul_vec4(load(mFwd), load(mFwd + 4), load(mFwd + 8), load(mFwd + 12),
                                   load(testPos)));  // sqc2 vf10,0(v1)

    if (static_cast<std::int32_t>(rec->polygonCount) <= 0)
        return 0;  // blez v0

    const float NEG_EPS = __builtin_bit_cast(float, 0xb7a7c5acu);     // f21
    const float POS_EPS = __builtin_bit_cast(float, 0x37a7c5acu);     // mtc1 at 0x400e3710
    const float MINUS_1000 = __builtin_bit_cast(float, 0xc47a0000u);  // f20
    const int JUDGE_PTR = static_cast<int>(::kernel::name_registry::handleOf(
        ::kernel::name_registry::fn::manager::collisionJudgeAttrCheck));  // t2 = s7+15032

    for (std::int32_t i = 0;;) {  // s0
        const float* T =
            reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(ent)));
        const float x0 = T[2], z0 = T[3];  // +8 / +12
        const float x1 = T[4], z1 = T[5];  // +16 / +20
        const float x2 = T[6], z2 = T[7];  // +24 / +28
        const float ey = T[1];             // +4

        const vec4f A = {x1 - x0, 0.0f, z1 - z0, 0.0f};                      // sp+32 quad
        const vec4f B = {x2 - x0, 0.0f, z2 - z0, 0.0f};                      // sp+48 quad
        const vec4f C = {localTest[0] - x0, 0.0f, localTest[2] - z0, 0.0f};  // sp+64 quad (s8)

        // vf8 = AxB (vopmula/vopmsub; the vsub.w only zeroes .w — already 0)
        vec4f acc = vopmula(A, B);
        const vec4f vf8 = vopmsub(acc, B, A);
        // vf9 = vf8 x B ; u = dot3(vf9,C) / dot3(vf9,A)
        acc = vopmula(vf8, B);
        vec4f vf9 = vopmsub(acc, B, vf8);
        vec4f t = vmul(vf9, C);
        const float numU = t.x + t.y + t.z;  // vaddbc.x chain
        t = vmul(vf9, A);
        const float denU = t.x + t.y + t.z;
        const float u = ::vu0::ps2_div(numU, denU);  // div.s f0,f2,f3
        // vf9 = vf8 x A ; v = dot3(vf9,C) / dot3(vf9,B)
        acc = vopmula(vf8, A);
        vf9 = vopmsub(acc, A, vf8);
        t = vmul(vf9, C);
        const float numV = t.x + t.y + t.z;
        t = vmul(vf9, B);
        const float denV = t.x + t.y + t.z;
        const float v = ::vu0::ps2_div(numV, denV);  // div.s f1,f2,f3

        bool reject = false;
        if (u < NEG_EPS)
            reject = true;
        else if (v < NEG_EPS)
            reject = true;
        else if (POS_EPS < (u + v) - 1.0f)
            reject = true;  // sub.s f0,f0,f22

        if (!reject) {
            bool accepted = false;  // a2
            float hitX = 0.0f, hitZ = 0.0f;
            bool tryBranch2 = true;

            if (localTest[1] < ey) {
                // branch-1 validation (0x400e3738..0x400e37cc)
                alignas(16) std::uint8_t ray[16];                // sp+176
                std::memcpy(ray, pos, 16);                       // lq/sq *pos
                reinterpret_cast<float*>(ray)[1] += MINUS_1000;  // add.s f0,f0,f20
                // sp+96 (80-byte block)
                alignas(16) std::uint8_t res[0x50] = {};
                const std::int64_t hc = ::manager::ClipCollisionDirectCallBackOneObj(
                    res, reinterpret_cast<const float*>(pos), reinterpret_cast<float*>(ray),
                    static_cast<unsigned long long>(static_cast<std::uint32_t>(obj)), 0, 0, JUDGE_PTR,
                    0);  // jal 0x2a7330
                if (hc != 0) {
                    std::uint8_t* const db = ::manager::GetGeometryPointerCollisionDB(
                        reinterpret_cast<::manager::GeometryPointer*>(res));  // jal 0x2acbd0
                    const std::int32_t id =
                        ::manager::dynclose_repro_testtri_detail::resolveTriangleId(db);  // jal 0x2a3af8
                    if (rec->version < 4) {                                               // slti v0,v0,4
                        accepted = id == *reinterpret_cast<std::uint16_t*>(
                                             ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(ent)));
                    } else {
                        const std::int32_t tab = static_cast<std::int32_t>(rec->polygonIdTable.addr);  // lw a0,64(s3)
                        const std::int16_t cv = *reinterpret_cast<std::int16_t*>(
                            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(tab + id * 2)));
                        accepted = cv == static_cast<std::int16_t>(
                                             ::kernel::ps2mem::ps2ptr<const ::manager::CollisionDbPolygon>(
                                                 static_cast<std::uint32_t>(ent))
                                                 ->mappedId);
                    }
                }
                if (accepted) {           // beql a2,zero -> b2 y-test
                    hitX = localTest[0];  // lwc1 f0,16(sp)
                    hitZ = localTest[2];  // lwc1 f2,24(sp)
                    tryBranch2 = false;
                }
            }

            if (!accepted && tryBranch2) {
                if (localPos[1] < ey) {
                    // branch-2 validation (0x400e37f0..0x400e3884) — identical
                    alignas(16) std::uint8_t ray[16];  // sp+160
                    std::memcpy(ray, pos, 16);
                    reinterpret_cast<float*>(ray)[1] += MINUS_1000;
                    // sp+80
                    alignas(16) std::uint8_t res[0x50] = {};
                    const std::int64_t hc = ::manager::ClipCollisionDirectCallBackOneObj(
                        res, reinterpret_cast<const float*>(pos), reinterpret_cast<float*>(ray),
                        static_cast<unsigned long long>(static_cast<std::uint32_t>(obj)), 0, 0, JUDGE_PTR, 0);
                    if (hc != 0) {
                        std::uint8_t* const db = ::manager::GetGeometryPointerCollisionDB(
                            reinterpret_cast<::manager::GeometryPointer*>(res));
                        const std::int32_t id = ::manager::dynclose_repro_testtri_detail::resolveTriangleId(db);
                        if (rec->version < 4) {
                            accepted = id == *reinterpret_cast<std::uint16_t*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(
                                                 static_cast<std::uint32_t>(ent)));
                        } else {
                            const std::int32_t tab = static_cast<std::int32_t>(rec->polygonIdTable.addr);
                            const std::int16_t cv = *reinterpret_cast<std::int16_t*>(
                                ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(tab + id * 2)));
                            accepted = cv == static_cast<std::int16_t>(
                                                 ::kernel::ps2mem::ps2ptr<const ::manager::CollisionDbPolygon>(
                                                     static_cast<std::uint32_t>(ent))
                                                     ->mappedId);
                        }
                    }
                    if (accepted) {          // 0x400e388c/0x3890
                        hitX = localPos[0];  // lwc1 f0,0(sp)
                        hitZ = localPos[2];  // lwc1 f2,8(sp)
                    }
                }
            }

            if (accepted) {
                // write-out (0x400e3894..0x400e38d0)
                float* o = reinterpret_cast<float*>(out);
                o[0] = hitX;  // swc1 f0,0(s2)
                o[2] = hitZ;  // swc1 f2,8(s2)
                o[1] = *(reinterpret_cast<const float*>(
                             ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(ent))) +
                         1);  // lwc1 f1,4(s1)
                o[3] = 1.0f;  // swc1 f22,12(s2)
                const float* mInv =
                    reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                        static_cast<const std::int32_t>(lay->nodeMatrices2.addr))));  // lw v0,344(s6)
                store(out, mat4_mul_vec4(load(mInv), load(mInv + 4), load(mInv + 8), load(mInv + 12),
                                         load(out)));  // sqc2 vf10,0(s2)
                return 1;                              // v0 = 1
            }
        }

        // loop tail (0x400e38e4): count re-read EVERY iteration (binary).
        ++i;  // addiu s0,s0,1
        if (!(i < static_cast<std::int32_t>(rec->polygonCount)))
            break;  // slt/bne
        ent += 32;  // addiu s1,s1,32
    }
    return 0;  // 0x400e38f4
}

// Exact port of effectParticleKickSpawn (PREVIEW MANAGER 0x402E0440)
// Name invented: not in the binary
// UPGRADED: mods -- effectParticleKickSpawn is hookable
extern "C" void effectParticleKickSpawn(::manager::GeometryPointer* descOut, std::int32_t obj) {
    AOM_MOD_HOOK(effectParticleKickSpawn, descOut, obj);
    using namespace vu0;

    // position quad (sp+16 staging -> sp+0): {-x, y, -z, 1.0}
    const ::manager::EffKind* const eff = ::kernel::ps2mem::ps2ptr<::manager::EffKind>(static_cast<std::uint32_t>(obj));
    alignas(16) float posq[4];  // sp+0
    posq[0] = -eff->pos[0];     // neg.s f1
    posq[1] = eff->pos[1];      // f2
    posq[2] = -eff->pos[2];     // neg.s f0
    posq[3] = 1.0f;             // f3 = 0x3f800000

    if (::manager::animeTableExecGeometryPointer != 0) {  // bne a1,zero
        ::manager::CopyGeometryPointer(descOut,
                                       ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(
                                           ::manager::animeTableExecGeometryPointer)));  // jal 0x2ac6b8
        return;
    }

    std::int32_t focusDef = 0;
    {
        using ::kernel::ps2mem::ps2ptr;
        const std::uint32_t ref =
            static_cast<std::uint32_t>(obj) + static_cast<std::uint32_t>(offsetof(::manager::EffKind, focusRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<std::uint32_t>(::manager::DldSysUndefSymbol))
            focusDef = static_cast<std::int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                                 tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
    }
    if (focusDef == 0) {  // bnel s4,zero
        ::manager::SetGeometryPointerNodePosState(
            descOut,
            static_cast<std::int32_t>(::manager::animeTableExecObj),  // lw a1,(0x403139d8)
            -2,                                                       // addiu a2,zero,-2
            const_cast<float*>(::IdentityQuaternion),  // a3: decoded 0x40033000 -> true 0x40032ff0 = identity
            const_cast<float*>(posq));                 // t0 = sp
        return;                                        // jal 0x2acb68
    }

    const float MUL_32768 = __builtin_bit_cast(float, 0x47000000u);  // f20
    const float DIV_180 = __builtin_bit_cast(float, 0x43340000u);    // f21

    // the three Euler folds (0x40130540..0x401306a8)
    alignas(16) float q[4];    // sp+16 (s2)
    alignas(16) float rot[4];  // sp+32/48/64
    const struct {
        const float* angle;
        const float* axis;
    } folds[3] = {
        {&eff->rotY, ::YUnitVector},  // YUnitVector {0,1,0,0}
        {&eff->rotX, ::XUnitVector},  // XUnitVector {1,0,0,0}
        {&eff->rotZ, ::ZUnitVector},  // ZUnitVector {0,0,1,0}
    };
    for (int k = 0; k < 3; ++k) {
        const float ang = *folds[k].angle;
        float angleScaled = ang * MUL_32768;                             // mul.s f0,f0,f20
        angleScaled = ::vu0::ps2_div(angleScaled, DIV_180);              // div.s f0,f0,f21
        const std::int32_t iv = static_cast<std::int32_t>(angleScaled);  // cvt.w.s (truncate)
        // the Z fold has no subu (0x40130668 sll, 0x40130670 sra): its angle is not negated
        const std::int16_t angle16 = static_cast<std::int16_t>(k == 2 ? iv : -iv);
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(  // jal 0xf9d8
            rot, angle16, folds[k].axis);
        // vf11 = *(s0) [k==0: 0x40033000 identity slot; else sp+16 acc],
        // vf12 = rot buffer; sqc2 vf13 -> sp+16.
        const float* accSrc =
            (k == 0) ? ::IdentityQuaternion  // decoded 0x40033000 -> true 0x40032ff0 = identity (qm seed => q=rot0)
                     : q;
        store(q, quat_mul(load(rot), load(accSrc)));  // qm(vf12, vf11)
    }

    const std::int32_t focusNodeId =
        ::kernel::ps2mem::ps2ptr<::manager::SkelFocusDef>(static_cast<std::uint32_t>(focusDef))
            ->focusNode;        // lw a2,8(s4) (delay)
    if (eff->globalRot != 0) {  // lw v1,36(s3)
        // MANAGER .bss 0x40332170 (sect 13 + 0x16F70, not low RAM): ExecAnimeTableInfo's third
        // staging quad.
        store(q, quat_mul(load(q), load(animeTableExecQuat())));
        ::manager::SetGeometryPointerNodePosStateGlobalRot(
            reinterpret_cast<::manager::GeometryPointer*>(  // jal 0x2acb90
                reinterpret_cast<std::uint32_t*>(
                    ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(static_cast<std::int32_t>(
                        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(descOut))))))),
            static_cast<std::uint32_t>(::manager::animeTableExecObj), static_cast<std::uint32_t>(focusNodeId),
            reinterpret_cast<std::uint32_t*>(const_cast<float*>(q)),
            reinterpret_cast<std::uint32_t*>(const_cast<float*>(posq)));
    } else {
        // q = qm(q, *(0x403139f0)) — ctx default quat (named model).
        store(q, quat_mul(load(q), load(reinterpret_cast<const float*>(::manager::animeTableExecEffectQuat))));
        ::manager::SetGeometryPointerNodePosState(descOut,  // jal 0x2acb68
                                                  static_cast<std::int32_t>(::manager::animeTableExecObj), focusNodeId,
                                                  q, const_cast<float*>(posq));
    }
}

// ---------------------------------------------------------------------------
// named-global definitions for [2] (single-TU lane convention; see decls).
// ---------------------------------------------------------------------------
namespace manager {
// MANAGER .data 0x403139F0 (sect 6, LO16 0x402E071C); the image holds {0, 1, 0, 0}.
std::uint8_t (&animeTableExecEffectQuat)[16] =
    *reinterpret_cast<std::uint8_t (*)[16]>(static_cast<std::uintptr_t>(cell::manager::animeTableExecEffectQuat));
}  // namespace manager

namespace {

// Name invented: not in the binary
inline std::int32_t findOrCreateParticleEmitterList(std::int32_t node, std::int32_t geoPtr, std::int32_t delFn,
                                                    std::int32_t subLink, std::int32_t t0in) {
    std::int32_t emitterList = 0;   // daddu s1,zero
    std::int32_t lastGroupObj = 0;  // daddu s2,zero (delay)

    if (::kernel::ps2mem::ps2ptr<const ::manager::SParticleSheetData>(static_cast<std::uint32_t>(node))->joinGroup !=
        0) {                                // lw v0,44(s3)
        alignas(16) std::uint8_t posq[16];  // sp+0
        ::manager::GetGeometryPointerPosition(
            reinterpret_cast<float*>(posq),
            ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(geoPtr)));  // jal 0x2abc88
        std::int32_t obj = ::kernel::isysGroupForFirst(
            static_cast<std::int32_t>(cell::manager::particleGeodispGroup));  // jal 0x19690, sect13+0x2630
        while (obj != 0) {                                                    // beq s0,zero
            lastGroupObj = obj;                                               // lw s2,0(s0) (host identity)
            const std::int32_t lst = ::manager::get_top_emitter_list_from_particle_geodisp(
                static_cast<std::int64_t>(static_cast<std::uint32_t>(lastGroupObj)));  // jal 0x2b8c78
            emitterList = ::tryJoinNearbyParticleGeodisp(lst, posq, node, geoPtr,      // jal 0x2ba2a8
                                                         delFn, subLink, t0in);
            if (emitterList != 0)
                break;                              // beq s1,zero -> next
            obj = ::kernel::isysGroupForNext(obj);  // jal 0x19c50
        }
        if (lastGroupObj != 0)
            ::kernel::isysGroupForExit(lastGroupObj);  // jal 0x19d38
    }

    if (emitterList != 0)
        return emitterList;  // bne s1,zero

    const std::int32_t ng = ::create_and_boot_particle_geodisp(node, geoPtr,  // jal 0x2b8ca8
                                                               delFn, subLink, t0in);
    if (ng == 0)
        return emitterList;  // beq s0,zero -> 0
    ::manager::isysAddGroupWithLinkParam(ng, static_cast<std::int32_t>(cell::manager::particleGeodispGroup), 0,
                                         0);  // jal 0x18ad0, sect13+0x2630
    const std::int32_t lst = ::manager::get_top_emitter_list_from_particle_geodisp(
        static_cast<std::int64_t>(static_cast<std::uint32_t>(ng)));  // jal 0x2b8c78
    // lst is &GeoDispClass::emitterList.
    return *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(lst));  // lw s1,0(v0)
}

}  // anonymous namespace — CLOSED HERE ON PURPOSE (2026-08-28)

namespace manager {

// [3b] boot_particle_emitter_extend (0x402B9060) — exact port (see flow above).
// Exact port of boot_particle_emitter_extend (PREVIEW MANAGER 0x402B9060)
// UPGRADED: mods -- boot_particle_emitter_extend is hookable
inline std::int32_t boot_particle_emitter_extend(std::int32_t node, std::int32_t geoPtr, std::int32_t delFn,
                                                 std::int32_t subLink, std::int32_t t0in) {
    AOM_MOD_HOOK(boot_particle_emitter_extend, node, geoPtr, delFn, subLink, t0in);
    if (node == 0)
        return 0;                  // beq a0,zero
    const std::int32_t v0 = node;  // [3c] 0x402ba040 identity
    const std::int32_t r = findOrCreateParticleEmitterList(v0, geoPtr, delFn, subLink, t0in);  // jal 0x2ba048
    return (r == 0) ? -1 : r;                                                                  // movz v0,-1,v0
}

}  // namespace manager

extern "C" std::int32_t boot_particle_emitter(std::int32_t node, std::int32_t geoPtr, std::int32_t delFn,
                                              std::int32_t subLink) {
    return ::manager::boot_particle_emitter_extend(node, geoPtr, delFn, subLink, /*t0*/ 0);
}

// Exact port of kickLWS (RETAIL MANAGER 0x4028C4D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40284118 -- the layout flags moved up 8 bits; no finalDyncloseHandler
// UPGRADED: mods -- kickLWS is hookable
// a1 is overwritten unread by the memset argument setup at 0x4028411C.
int32_t kickLWS(uint8_t* layoutClass, int32_t a1, int32_t gp, int32_t targetObj, int32_t a4, int32_t triggerObj) {
    AOM_MOD_HOOK(kickLWS, layoutClass, a1, gp, targetObj, a4, triggerObj);
    ::manager::LayoutClass* const layoutClassObj =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(static_cast<std::uint32_t>(
            static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(layoutClass)))));
    using namespace vu0;

    std::int32_t s2 = triggerObj;       // t1 -> s2
    const std::int32_t s5 = gp;         // a2 -> s5
    const std::int32_t s6 = targetObj;  // a3 -> s6
    const std::int32_t s8 = a4;         // t0 -> s8
    std::int32_t parentScale = 0;       // daddu s7,zero,zero

    // sp+0x00, sp+0x50 and sp+0x60 in the low-4GB arena: the LWS create descriptors carry their
    // addresses as 4-byte words (desc[3], desc[4]).
    static thread_local const std::uintptr_t s_quats = ::kernel::ps2mem::createPartition(0x30, 0x10);
    float* const spQuat = reinterpret_cast<float*>(s_quats);                      // sp+0x00
    std::memset(spQuat, 0, 16);                                                   // jal 0x1283d0 memset
    std::uint32_t fl = reinterpret_cast<std::uint32_t&>(layoutClassObj->pos[1]);  // lw v0,20(s4)
    spQuat[3] = 1.0f;                                                             // swc1 f0,12(sp) (delay)

    if ((fl >> 10) & 1u) {  // 4028c534
        if (!::manager::CheckLegalCollisionGP(::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                static_cast<std::uint32_t>(s2)))) {  // jal 0x2acc60
            // 0x2ac8c8 GetGeometryPointerObject
            const std::int32_t gpo = ::manager::GetGeometryPointerObject(
                ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(s2)));  // jal 0x2ac8c8
            if (gpo != 0) {                                                                             // beql v0,zero
                parentScale = static_cast<int32_t>(
                    reinterpret_cast<uintptr_t>(reinterpret_cast<uint8_t*>(::manager::GetLayoutClass(
                                                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(gpo)))) +
                                                offsetof(::manager::LayoutClass, scale)));  // jal 0x26f1a0
            }
        }
    }

    fl = reinterpret_cast<std::uint32_t&>(layoutClassObj->pos[1]);                          // 0x400d41b8
    if ((fl >> 14) & 1u) {                                                                  // 4028c574, random spin
        const std::uint32_t r = ::manager::rand();                                          // jal 0x2e6330
        const std::int16_t ang = static_cast<std::int16_t>(-static_cast<std::int32_t>(r));  // sll16/subu/sra16
        alignas(16) float rot[4];                                                           // sp+0x10
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(rot, ang,
                                                             ::YUnitVector);  // jal 0xf9d8
        store(spQuat, quat_mul(load(rot), load(spQuat)));                     // qm(vf12,vf11)
    }

    fl = reinterpret_cast<std::uint32_t&>(layoutClassObj->pos[1]);  // 0x400d4230
    std::int32_t lwsObj;                                            // created LWS object
    if ((fl >> 9) & 1u) {                                           // 4028c5ec, fast create
        std::int32_t desc[11];
        desc[0] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(layoutClass)));
        desc[1] = static_cast<std::int32_t>(::kernel::rootPtn);
        desc[2] = s2;
        desc[3] = 0;
        desc[4] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(spQuat)));
        desc[5] = parentScale;
        desc[6] = s5;
        desc[7] = 0;
        desc[8] = 0;
        desc[9] = 1;
        desc[10] = -1;
        alignas(8) std::uint8_t descCopy[44];
        std::memcpy(descCopy, desc, 44);
        lwsObj = static_cast<std::int32_t>(
            reinterpret_cast<std::uintptr_t>(::manager::CreateScriptAnimationSequence(descCopy)));  // jal 0x283f88
    } else {
        bool hasYDir = false;                                  // delay (always)
        alignas(16) float yDir[4] = {0.0f, 0.0f, 0.0f, 0.0f};  // sp+0x80
        if ((fl >> 13) & 1u) {                                 // 4028c6a0
            if (::manager::CheckLegalCollisionGP(::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                    static_cast<std::uint32_t>(s2)))) {  // jal 0x2acc60
                hasYDir = true;                          // addiu s3,1
                std::memcpy(yDir, ::ZUnitVector, 16);    // lq 0x40033070
            } else {
                // 0x2ac8c8 GetGeometryPointerObject
                const std::int32_t gpo =
                    ::manager::GetGeometryPointerObject(::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                        static_cast<std::uint32_t>(s2)));  // jal 0x2ac8c8
                ::manager::LayoutClass* const lay = ::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(gpo)));  // jal 0x26f1a0
                if (lay->hasGeometryPointer != 0) {                                  // lw v0,292(s0)
                    const std::int32_t gpAddr = static_cast<std::int32_t>(static_cast<std::uint32_t>(
                        reinterpret_cast<std::uintptr_t>(&lay->geometryPointer)));  // addiu (delay)
                    if (::manager::CheckLegalCollisionGP(::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                            static_cast<std::uint32_t>(gpAddr)))) {  // 0x2acc60
                        s2 = gpAddr;                                 // daddu s2,s1
                        const float* q = reinterpret_cast<const float*>(
                            ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(
                                static_cast<const std::int32_t>(lay->quatPtr.addr))));  // lw v1,316(s0)
                        // lane-exact field-masked block 0x400d4348..0x400d437c
                        // (vf7 = vmr32(q)*q = {xy,yz,zw,wx}; vf5.w = 1+1 = 2):
                        const float qx = q[0], qy = q[1], qz = q[2], qw = q[3];
                        yDir[0] = 2.0f * (qx * qy + qz * qw);         // (vf7.x+vf7.z)*2
                        yDir[1] = 1.0f - 2.0f * (qx * qx + qz * qz);  // -2(x²+z²)+vf0.w
                        yDir[2] = 2.0f * (qy * qz - qw * qx);         // (vf7.y-vf7.w)*2
                        yDir[3] = 0.0f;                               // vsub.w
                        hasYDir = true;                               // addiu s3,1
                    }
                }
            }
        }

        float* const qBuf = reinterpret_cast<float*>(s_quats + 0x10);  // sp+0x50 (s1)
        if (hasYDir) {                                                 // beq s3,zero,0x400d43b0
            const float* const plane = ::manager::GetGeometryPointerSurfacePlane(
                ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<std::uint32_t>(s2)));  // jal 0x2ac758
            ::kernel::GetQuaternionByAxisDirZY(qBuf, yDir, plane);  // jal 0xdc80, a2 = v0
        } else {
            ::manager::GetGeometryPointerQuaternion(qBuf, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                                              static_cast<std::uint32_t>(s2)));  // jal 0x2abfa0
        }
        store(qBuf, quat_mul(load(spQuat), load(qBuf)));

        float* const posBuf = reinterpret_cast<float*>(s_quats + 0x20);  // sp+0x60 (s0)
        ::manager::GetGeometryPointerPosition(posBuf, ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(
                                                          static_cast<std::uint32_t>(s2)));  // jal 0x2abc88

        std::int32_t desc[11];
        desc[0] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(layoutClass)));
        desc[1] = static_cast<std::int32_t>(::kernel::rootPtn);
        desc[2] = 0;
        desc[3] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(posBuf)));
        desc[4] = static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(qBuf)));
        desc[5] = parentScale;
        desc[6] = s5;
        desc[7] = 0;
        desc[8] = 0;
        desc[9] = 1;
        desc[10] = -1;
        alignas(8) std::uint8_t descCopy[44];
        std::memcpy(descCopy, desc, 44);
        lwsObj = static_cast<std::int32_t>(
            reinterpret_cast<std::uintptr_t>(::manager::CreateScriptAnimationSequence(descCopy)));  // jal 0x283f88
    }

    // 0x400d4490
    if (lwsObj == 0)
        return lwsObj;  // beq s0,zero (v0=s0)

    fl = reinterpret_cast<std::uint32_t&>(layoutClassObj->pos[1]);  // lw v0,20(s4)
    bool syncedToChara = false;                                     // daddu s2,zero (delay)
    bool addToGroup = false;                                        // daddu s1,zero (delay)
    if ((fl >> 12) & 1u) {                                          // 4028c878
        const std::int32_t cc = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::GetCharacterClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s5)))));  // jal 0x2419e0
        if (cc != 0) {                                                        // beq s1,zero
            ::manager::PlayScriptAnimationSequence(lwsObj, s6, -1, 4);        // jal 0x281240
            std::uint8_t* const ac1 = ::kernel::ps2mem::ps2ptr<std::uint8_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(s5)))));
            std::uint8_t* const ac2 = ::kernel::ps2mem::ps2ptr<std::uint8_t>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(lwsObj)))));
            const float frame =
                reinterpret_cast<const ::manager::AnimationClass*>(ac1)->animationFrame;  // lwc1 f20,8(v0) [delay
                                                                                          //  slot of the 2nd jal —
                                                                                          //  reads the 1st result]
            reinterpret_cast<::manager::AnimationClass*>(ac2)->animationFrame = frame;    // swc1 f20,8(v0)
            ::manager::isysAddGroupWithLinkParam(
                lwsObj, cc + static_cast<int>(offsetof(::manager::CharacterClass, motChangeSyncAnimGroup)), 0,
                0);                // jal 0x18ad0
            syncedToChara = true;  // addiu s2,zero,1 (delay)
        }
    }
    if (s8 != 0) {  // beq s8,zero,0x400d4518
        fl = reinterpret_cast<std::uint32_t&>(layoutClassObj->pos[1]);
        addToGroup = ((fl >> 11) & 1u) != 0;  // 4028c8e8 / 4028c8f0 sltu
    }
    if (!syncedToChara) {                                                                   // bnel s2,zero (likely)
        const std::int32_t mode = reinterpret_cast<std::int32_t&>(layoutClassObj->pos[3]);  // lw a3,28(s4)
        ::manager::PlayScriptAnimationSequence(lwsObj, s6, -1, mode);                       // jal 0x281240
    }
    if (syncedToChara) {                                             // beq s2,zero -> ret s0
        if (addToGroup) {                                            // beq s1,zero -> ret s0
            ::manager::isysAddGroupWithLinkParam(lwsObj, s8, 0, 0);  // jal 0x18ad0
        }
    }
    return lwsObj;  // daddu v0,s0
}
