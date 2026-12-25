#pragma once

#include <cstdint>
#include <cmath>
#include <cstring>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math_constants.h"  // ::YUnitVector {0,1,0,0}, ::IdentityQuaternion
#include "../path/user_path_work_struct.h"
// {0,0,0,1} — both reloc-NAMED below.
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/isys/xff_import_backend.h"  // importedRecordField
#include "../boot/gamecore_data.h"                 // chkTime2Int
#include "../motion/move_ctrl_work_struct.h"
#include "../../manager/character/character_class_struct.h"
#include "../script/scr_mode_status_struct.h"

inline uint32_t getRealColJudgeFunc(uint8_t* obj);  // game_util/col_judge_func_accessors.h
extern "C" std::int32_t (*aomcc_clip_ccdRecFn(std::uint32_t ps2CodeWord))(void*, void*);  // link_bridges.h

namespace manager {
int64_t ClipCollisionDirectCallBack(int32_t* out, float* pos, float* ray, int32_t params,
                                    int32_t (*filterCb)(void*, void*),
                                    int32_t (*preCb)(void*, void*, void*, void*, float),
                                    int32_t (*sweepCb)(void*, void*, void*), int32_t (*recCb)(void*, void*),
                                    void* userArg);
}  // namespace manager

// Exact port of iterativeCollisionStep (RETAIL GAMECORE 0x40211D88)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F25B8 -- the step probe is widePathCollisionDirect, and retail
// adds the move-type-2 obstacle and wall steering, the forward ray fan and the type-1 ground-plane turn
// UPGRADED: mods -- iterativeCollisionStep is hookable
inline void iterativeCollisionStep(uint8_t* attainPos, uint8_t* dir, int32_t a2_flag, uint8_t* tmpWork) {
    AOM_MOD_HOOK(iterativeCollisionStep, attainPos, dir, a2_flag, tmpWork);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    ::gamecore::WormTmpWork* const tmp = reinterpret_cast<::gamecore::WormTmpWork*>(tmpWork);  // s6
    ::gamecore::WormCtrlWork* const W = tmp->wormCtrlWork.get();                               // s7
    uint8_t* const UP = ps2ptr<uint8_t>(tmp->base.pathWork.addr);                              // s8
    ::gamecore::UserPathWork* const UPObj = reinterpret_cast<::gamecore::UserPathWork*>(UP);
    alignas(16) uint8_t frame[0x260];
    auto P = [&](int off) { return frame + off; };
    auto FL = [&](int off) -> float& { return *reinterpret_cast<float*>(frame + off); };
    auto word = [](const uint8_t* p, int off) { return *reinterpret_cast<const uint32_t*>(p + off); };
    auto chara = [&] { return ps2ptr<uint8_t>(tmp->base.characterClass.addr); };
    auto layoutPos = [&] { return ps2ptr<uint8_t>(word(ps2ptr<uint8_t>(tmp->base.layoutClass.addr), 308)); };
    auto layoutQuat = [&] { return ps2ptr<uint8_t>(word(ps2ptr<uint8_t>(tmp->base.layoutClass.addr), 316)); };
    const float* const gcDelta = &gcGlobal()->animeDelta;
    float chkTime2;
    std::memcpy(&chkTime2, &::chkTime2Int[0], 4);

    auto mulMV = [](const uint8_t* m, vec4f v) {
        vec4f acc = vmulabc_x(load(m + 0), v);
        acc = vmaddabc_y(acc, load(m + 16), v);
        acc = vmaddabc_z(acc, load(m + 32), v);
        return vmaddbc_w(acc, load(m + 48), v);
    };
    auto norm3 = [](void* p) {
        const vec4f v = load(p);
        store(p, vmove_xyz(v, vmulq(v, vrsqrt(1.0f, dot3(v, v)))));
    };
    auto norm4 = [](void* p) {
        const vec4f v = load(p);
        store(p, vmulq(v, vrsqrt(1.0f, dot4(v, v))));
    };
    auto cross = [](vec4f a, vec4f b) {
        vec4f r = vopmsub(vopmula(a, b), b, a);
        r.w = 0.0f;
        return r;
    };
    auto quatMatrix = [](vec4f q, uint8_t* m) {
        vec4f r0, r1, r2;
        quat_matrix_rows(q, r0, r1, r2);
        store(m + 0, r0);
        store(m + 16, r1);
        store(m + 32, r2);
        store(m + 48, VF00);
    };
    auto oneObj = [&](void* from, void* to) {
        return ::manager::ClipCollisionDirectCallBackOneObj(
            P(128), static_cast<const float*>(from), static_cast<float*>(to),
            static_cast<unsigned long long>(word(chara(), 1460)), 0, 0, 0, 0);
    };

    uint8_t* const m96 = reinterpret_cast<uint8_t*>(tmp->base.rotMatrix);     // sp+612
    uint8_t* const m32 = reinterpret_cast<uint8_t*>(tmp->base.invRotMatrix);  // sp+608
    uint8_t* const tgt = reinterpret_cast<uint8_t*>(tmp->localSelfPos);       // s4
    bool aimed = false;                                                       // sp+600

    if (a2_flag != 0 && static_cast<std::uint32_t>(UPObj->attainDirOn) != 0 && W->middleTarget != 0) {
        store(P(48), vsub(load(attainPos), load(tgt)));
        const vec4f d = load(P(48));
        const float len = vsqrt(dot3(d, d));                       // f23
        const float lenRatio = ::vu0::ps2_div(len, W->moveSpeed);  // f24
        norm3(P(48));
        const float facing = std::fabs(dot3(load(P(48)), load(dir)));
        std::memcpy(P(80), dir, 16);
        norm3(P(80));
        float reach = ps2_fmul(len, facing);  // f22
        store(P(64), vmulbc_xyz_x(load(P(80)), qmtc2(-reach)));
        reach = std::fabs(reach);
        std::memcpy(P(16), attainPos, 16);

        float step = 0.5f;
        for (;;) {
            const float probeDist = ps2_fmul(reach, step);
            const float r = ::vu0::ps2_div(probeDist, W->moveSpeed);
            if (!(r < 1.0f) && !(ps2_fsub(lenRatio, r) < 1.0f) && !(ps2_fsub(len, probeDist) < 1.0f)) {
                store(P(96), vmulbc_xyz_x(load(P(64)), qmtc2(step)));
                store(P(96), vadd(load(P(96)), load(attainPos)));
                store(P(112), mulMV(m96, load(P(96))));
                if (::gamecore::widePathCollisionDirect(
                        UPObj->pathRayWideDist, UP, layoutPos(), P(112),
                        static_cast<int32_t>(static_cast<std::uint32_t>(UPObj->pathRayWide)),
                        static_cast<int32_t>(word(UP, 240)), 0) == 0) {
                    std::memcpy(P(16), P(96), 16);
                    FL(28) = 1.0f;
                    break;
                }
            }
            step = ps2_fsub(step, 0x1.999998p-4f);  // 0x3DCCCCCC
            if (!(0x1.999998p-3f <= step))          // 0x3E4CCCCC
                break;
        }
    } else {
        std::memcpy(P(16), attainPos, 16);
    }

    store(P(32), vsub(load(P(16)), load(tgt)));
    norm3(P(32));

    bool stopping = false;  // sp+596
    if (a2_flag != 0 && word(UP, 224) == 0)
        stopping = W->attainReached != 0;

    if (!stopping) {
        const float speed = W->moveSpeed;
        if (speed <= W->maxAttainSpeed) {
            bool easeToZero = true;  // s0
            float attainSpeed = W->attainSpeed;
            if (0x1.999998p-3f < std::fabs(ps2_fsub(attainSpeed, speed))) {
                if (speed < attainSpeed || attainSpeed < speed) {
                    const bool up = speed < attainSpeed;
                    const float interpTime = W->decelInterp;
                    float projSpeed = speed;
                    const float simStep = ps2_fadd(chkTime2, chkTime2);
                    if (simStep <= interpTime) {
                        float simAccel = W->moveAccel;
                        if (0.5f < std::fabs(simAccel)) {
                            float speedStep = ps2_fmul(simAccel, simStep);
                            for (;;) {
                                const float r = ::manager::getRatioFromInterp(interpTime, simStep);
                                projSpeed = ps2_fadd(projSpeed, speedStep);
                                const float keepRatio = ps2_fsub(1.0f, r);
                                speedStep = ps2_fmul(r, 0.0f);
                                simAccel = ps2_fadd(speedStep, ps2_fmul(simAccel, keepRatio));
                                if (!(0.5f < std::fabs(simAccel)))
                                    break;
                                speedStep = ps2_fmul(simAccel, simStep);
                            }
                            attainSpeed = W->attainSpeed;
                        }
                    }
                    if (up ? (projSpeed < attainSpeed) : (attainSpeed < projSpeed)) {
                        const float r = ::manager::getRatioFromInterp(up ? W->acceleParam60 : W->decelInterp, *gcDelta);
                        easeToZero = false;
                        const float f21b = W->moveAccel;
                        const float f20b = up ? W->acceleParam5C : W->decelAccel;
                        W->moveAccel = ps2_fadd(ps2_fmul(f20b, r), ps2_fmul(f21b, ps2_fsub(1.0f, r)));
                    }
                }
            }
            if (easeToZero) {
                const float r = ::manager::getRatioFromInterp(W->decelInterp, *gcDelta);
                const float curAccel = W->moveAccel;
                W->moveAccel = ps2_fadd(ps2_fmul(r, 0.0f), ps2_fmul(curAccel, ps2_fsub(1.0f, r)));
            }
        } else {
            const float r = ::manager::getRatioFromInterp(W->decelInterp, *gcDelta);
            const float curAccel = W->moveAccel;
            const float decelAccel = W->decelAccel;
            W->moveAccel = ps2_fadd(ps2_fmul(decelAccel, r), ps2_fmul(curAccel, ps2_fsub(1.0f, r)));
        }
    } else {
        const float r = ::manager::getRatioFromInterp(W->decelInterp, *gcDelta);
        const float curAccel = W->moveAccel;
        const float decelStep = ps2_fmul(W->decelAccel, r);
        const float speed = W->moveSpeed;
        W->moveAccel = ps2_fadd(decelStep, ps2_fmul(curAccel, ps2_fsub(1.0f, r)));
        if (speed <= 0x1.999998p-3f)
            ::manager::CharaCtrlSetScriptCtrlStatus(
                ps2ptr<void>(tmp->base.object.addr),
                ::kernel::xff_import::importedRecordField("ScriptCtrlDef_SCRStop",
                                                          offsetof(::gamecore::ScriptCtrlDef, statusBit)));
    }

    // move type 2 against the character's obstacle object
    if (W->type == ::gamecore::kWormTypeUnagi && word(chara(), 1460) != 0) {
        store(P(96), mulMV(m96, load(P(16))));
        store(P(112), mulMV(m96, load(P(32))));
        store(P(224), vsub(load(P(96)), load(layoutPos())));
        norm3(P(224));
        store(P(208), cross(load(P(224)), load(&YUnitVector)));
        store(P(224),
              vmulbc_xyz_x(load(P(224)),
                           qmtc2(reinterpret_cast<::manager::CharacterClass*>(chara())->collisionSphereRadius)));
        norm3(P(208));
        store(P(208),
              vmulbc_xyz_x(load(P(208)),
                           qmtc2(ps2_fmul(reinterpret_cast<::manager::CharacterClass*>(chara())->collisionSphereRadius,
                                          0x1.666666p-1f))));
        std::memcpy(P(240), layoutPos(), 16);
        std::memcpy(P(288), P(96), 16);
        std::memcpy(P(272), P(96), 16);
        std::memcpy(P(256), layoutPos(), 16);
        store(P(240), vadd_xyz(load(P(240)), load(P(208))));
        store(P(272), vadd_xyz(load(P(272)), load(P(208))));
        store(P(256), vmove_xyz(load(P(256)), vsub(load(P(256)), load(P(208)))));
        store(P(288), vmove_xyz(load(P(288)), vsub(load(P(288)), load(P(208)))));
        FL(300) = FL(252) = FL(268) = FL(284) = 1.0f;

        bool blocked = oneObj(layoutPos(), P(96)) != 0;
        if (!blocked)
            blocked = oneObj(P(240), P(272)) != 0;
        if (!blocked)
            blocked = oneObj(P(256), P(288)) != 0;
        if (blocked) {
            std::memcpy(P(304), P(96), 16);
            FL(308) = *reinterpret_cast<float*>(layoutPos() + 4);
            W->burying = 1;
            if (oneObj(layoutPos(), P(304)) == 0) {
                FL(116) = 0.0f;
            } else if (W->selfEvasionUp == 0) {
                FL(116) = -2.0f;
            } else {
                std::memcpy(P(320), P(96), 16);
                FL(324) = ps2_fadd(FL(324), 15.0f);
                std::memcpy(P(336), layoutPos(), 16);
                FL(340) = ps2_fadd(FL(340), 10.0f);
                if (17.0f < *reinterpret_cast<float*>(layoutPos() + 4) || oneObj(layoutPos(), P(320)) != 0 ||
                    oneObj(layoutPos(), P(336)) != 0)
                    FL(116) = -1.0f;
                else
                    FL(116) = 1.0f;
            }
            norm3(P(112));
        }
        store(P(32), mulMV(m32, load(P(112))));
    }

    if (W->obstacle != 0) {
        if (W->type == ::gamecore::kWormTypeUnagi && word(chara(), 4080) != 0) {
            store(P(96), vsub(load(chara() + 4096), load(layoutPos())));
            if (FL(100) < 0.0f)
                FL(100) = 0.0f;
            norm3(P(96));
            store(P(96), mulMV(m32, load(P(96))));
            FL(96) = -FL(96);
            FL(100) = -FL(100);
            ::kernel::GetDifferencialQuaternionWithNoRegularize(
                reinterpret_cast<float*>(P(128)), reinterpret_cast<const float*>(P(96)), ::ZUnitVector, ::YUnitVector);
            norm4(P(128));
            ::gamecore::GetAdjustQuaternion(0x1.0c1522p+0f, reinterpret_cast<float*>(P(128)),  // 0x3F860A91
                                            reinterpret_cast<const float*>(P(128)));
            store(P(112), quat_axis_z(load(P(128))));
            const uint8_t* const attr =
                ps2ptr<const uint8_t>(static_cast<uint32_t>(::manager::GetCollisionDBAttributeAdr(chara() + 4088)));
            if ((*reinterpret_cast<const uint32_t*>(attr) & ::manager::kCollisionAttrActionMask) ==
                ::manager::kCollisionActGripWall) {
                store(P(32), vadd_xyz(load(P(32)), load(P(112))));
                norm3(P(32));
            } else {
                std::memcpy(P(32), P(112), 16);
            }
            aimed = true;
        } else {
            store(P(144), mulMV(m96, load(P(16))));
            store(P(160), vsub(load(P(144)), load(layoutPos())));
            norm3(P(160));
            FL(172) = 1.0f;
            std::memcpy(P(176), P(160), 16);
            FL(180) = 0.0f;
            std::memcpy(P(192), UPObj->frontDir, 16);
            FL(196) = 0.0f;
            norm3(P(176));
            norm3(P(192));
            if (0.5f < dot3(load(P(176)), load(P(192)))) {
                store(P(224), cross(load(P(160)), load(&YUnitVector)));
                norm3(P(224));
                FL(236) = 0.0f;
                store(P(208), mulMV(m32, load(P(224))));
                const intptr_t side = ::gamecore::widePathCollisionDirect(
                    UPObj->pathRayWideDist, UP, layoutPos(), P(144),
                    static_cast<int32_t>(static_cast<std::uint32_t>(UPObj->pathRayWide)), 1, 1);
                const uint32_t type = W->type;
                if (side == 2 || (type == ::gamecore::kWormTypeUnagi && side == 4)) {
                    store(P(32), vsub(load(P(32)), load(P(208))));
                    norm3(P(32));
                } else if (side == 3 || (type == ::gamecore::kWormTypeUnagi && side == 5)) {
                    store(P(32), vadd(load(P(32)), load(P(208))));
                    norm3(P(32));
                }
            }
        }
    }

    if (!aimed && 0.0f < W->rotColCheckWidth && W->rotColCheck != 0) {
        store(P(96), mulMV(m96, load(P(32))));
        std::memcpy(P(128), UPObj->frontDir, 16);
        std::memcpy(P(112), UPObj->frontDir, 16);
        if (W->type == ::gamecore::kWormTypeNarga) {
            ::kernel::iosGetStabXZVector(reinterpret_cast<float*>(P(112)), reinterpret_cast<const float*>(P(112)));
            ::kernel::iosGetStabXZVector(reinterpret_cast<float*>(P(96)), reinterpret_cast<const float*>(P(96)));
        }
        if (dot3(load(P(96)), load(P(112))) <= 0.0f) {
            ::kernel::GetDifferencialQuaternionWithNoRegularize(reinterpret_cast<float*>(P(144)),
                                                                reinterpret_cast<const float*>(P(96)),
                                                                reinterpret_cast<const float*>(P(112)), ::YUnitVector);
            norm4(P(144));
            ::kernel::GetLimitationQuaternion(reinterpret_cast<float*>(P(144)), reinterpret_cast<const float*>(P(144)),
                                              0x1.921fb4p+0f);  // 0x3FC90FDA
            quatMatrix(load(P(144)), P(432));
            store(P(160), mulMV(P(432), load(P(112))));
            store(P(160), vmulbc_xyz_x(load(P(160)), qmtc2(W->rotColCheckWidth)));
            store(P(176),
                  vmulbc_xyz_x(load(UPObj->frontDir),
                               qmtc2(reinterpret_cast<::manager::CharacterClass*>(chara())->collisionSphereRadius)));
            std::memcpy(P(192), layoutPos(), 16);
            store(P(208), vadd(load(layoutPos()), load(P(176))));
            std::memcpy(P(224), layoutPos(), 16);
            store(P(240), vadd(load(layoutPos()), load(P(176))));
            store(P(256), vadd_xyz(load(P(192)), load(P(160))));
            store(P(272), vadd_xyz(load(P(208)), load(P(160))));
            store(P(288), vmove_xyz(load(P(224)), vsub(load(P(224)), load(P(160)))));
            store(P(304), vmove_xyz(load(P(240)), vsub(load(P(240)), load(P(160)))));
            int32_t hit[4];  // sp+320
            for (int i = 0; i < 4; ++i) {
                FL(192 + i * 16 + 12) = 1.0f;
                FL(256 + i * 16 + 12) = 1.0f;
                const uint32_t group = ::gamecore::getColiGroupByUserPathWork(UP);
                const uint32_t judge = ::getRealColJudgeFunc(UP);
                hit[i] = static_cast<int32_t>(::manager::ClipCollisionDirectCallBack(
                    reinterpret_cast<int32_t*>(P(352)), reinterpret_cast<float*>(P(192 + i * 16)),
                    reinterpret_cast<float*>(P(256 + i * 16)), static_cast<int32_t>(group), nullptr, nullptr, nullptr,
                    aomcc_clip_ccdRecFn(judge), ps2ptr<std::uint8_t>(0u)));
            }
            if ((hit[0] != 0 || hit[1] != 0) && hit[2] == 0 && hit[3] == 0) {
                if (W->type == ::gamecore::kWormTypeNarga) {
                    const float x = FL(128);
                    const float z = FL(136);
                    const float scale = ps2_fadd(::vu0::ps2_sqrtf(ps2_fmul(x, x)), ps2_fmul(z, z));
                    ::kernel::iosRotMatrixY(*reinterpret_cast<::kernel::Mat4*>(P(496)),
                                            0.0f <= FL(32) ? 0x1.becde4p+0f : -0x1.becde4p+0f);  // 0x3FDF66F2
                    store(P(96), mulMV(P(496), load(P(112))));
                    store(P(96), vmulbc_x(load(P(96)), qmtc2(scale)));
                    FL(100) = FL(132);
                    norm3(P(96));
                    store(P(32), mulMV(m32, load(P(96))));
                } else {
                    FL(32) = -FL(32);
                    FL(36) = -FL(36);
                }
            }
        }
    }

    if (W->type == ::gamecore::kWormTypeNarga) {
        store(P(144), mulMV(m96, load(P(32))));
        ::kernel::iosGetStabXZVector(reinterpret_cast<float*>(P(160)), tmp->forwardDir);
        ::kernel::iosGetStabXZVector(reinterpret_cast<float*>(P(176)), reinterpret_cast<const float*>(P(144)));
        FL(188) = FL(172) = 1.0f;
        if (dot3(load(P(160)), load(P(176))) < 0.0f) {
            ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(P(192)), reinterpret_cast<const float*>(P(160)),
                                               ::YUnitVector);
            quatMatrix(load(P(192)), P(272));
            {
                // rigid inverse of sp+272 into sp+208
                uint8_t* const rotMat = P(272);
                vec4f vf24 = load(rotMat + 48);
                vec4f vf25;
                vf25.x = VF00.x - VF00.w;
                vec4f vf28 = vmulbc_xyz_x(vf24, vf25);
                vf28.w = vf28.w - vf28.w;
                vec4i t0 = load_i(rotMat + 0);
                vec4i t1 = load_i(rotMat + 16);
                vec4i t2 = load_i(rotMat + 32);
                vec4i t3;
                t3.x = 0;
                t3.y = 0;
                t3.z = 0;
                t3.w = 0x3f800000;
                const vec4i t4 = pextlw(t1, t0);
                const vec4i t5 = pextuw(t1, t0);
                const vec4i t6 = pextlw(t3, t2);
                const vec4i t7 = pextuw(t3, t2);
                t0 = pcpyld(t6, t4);
                t1 = pcpyud(t4, t6);
                t2 = pcpyld(t7, t5);
                vec4f vf26;
                std::memcpy(&vf24, &t0, 16);
                std::memcpy(&vf25, &t1, 16);
                std::memcpy(&vf26, &t2, 16);
                vec4f acc = vmulabc_x(vf24, vf28);
                acc = vmaddabc_y(acc, vf25, vf28);
                acc = vmaddabc_z(acc, vf26, vf28);
                vec4f vf29 = vmaddbc_w(acc, VF00, vf28);
                vf29.w = vf29.w - vf29.w;
                vf29.w = vf29.w + VF00.w;
                store(P(208), vf24);
                store(P(224), vf25);
                store(P(240), vf26);
                store(P(256), vf29);
            }
            store(P(336), mulMV(P(208), load(P(176))));
            store(P(352), mulMV(P(208), load(P(144))));
            ::gamecore::getTurnAndPitchFromDir(reinterpret_cast<const float*>(P(336)), &FL(560), &FL(564));
            ::gamecore::getTurnAndPitchFromDir(reinterpret_cast<const float*>(P(352)), &FL(568), &FL(572));
            if (0.0f < FL(560))
                FL(560) = tmp->rotAngleLimit;
            else if (FL(560) < 0.0f)
                FL(560) = -tmp->rotAngleLimit;
            if (FL(572) < 0.0f)
                FL(572) = 0.0f;
            ::kernel::GetQuaternionByEulerYXZ(reinterpret_cast<float*>(P(192)), FL(572), FL(560), 0.0f);
            store(P(336), quat_axis_z(load(P(192))));
            store(P(176), mulMV(P(272), load(P(336))));
            store(P(32), mulMV(m32, load(P(176))));
        }
    }

    store(P(192), mulMV(m96, load(P(32))));
    ::gamecore::getTurnAndPitchFromDir(reinterpret_cast<const float*>(P(192)), &FL(576), &FL(580));
    if (W->worldPitchLimitUpper < FL(580))
        FL(580) = W->worldPitchLimitUpper;
    else if (FL(580) < W->worldPitchLimitLower)
        FL(580) = W->worldPitchLimitLower;
    if (W->chkKeepHit != 0 && word(chara(), 4080) != 0) {
        FL(580) = tmp->rotAngleLimit;
        if (0x1.657184p+0f < FL(580))  // 0x3FB2B8C2
            FL(580) = 0x1.657184p+0f;
    }
    ::kernel::GetQuaternionByEulerYXZ(reinterpret_cast<float*>(P(208)), FL(580), FL(576), 0.0f);
    store(P(192), quat_axis_z(load(P(208))));
    store(P(32), mulMV(m32, load(P(192))));

    const float cosLimit = ::kernel::iosGetCosf(0x1.acee9ep-5f);  // 0x3D56774F
    ::gamecore::getTurnAndPitchFromDir(reinterpret_cast<const float*>(P(32)), &FL(584), &FL(588));
    FL(584) = ::gamecore::adjustAngleForLimit(FL(584), tmp->rotAngleLimit);
    FL(588) = ::gamecore::adjustAngleForLimit(FL(588), tmp->rotAngleLimit);
    ::kernel::GetQuaternionByEulerYXZ(reinterpret_cast<float*>(P(224)), FL(588), FL(584), 0.0f);

    float* const quat = W->rotRateQuat;  // s1
    if (dot4(load(::IdentityQuaternion), load(P(224))) < cosLimit) {
        ::gamecore::calcMoveQuaternion(W->rotParam6C, reinterpret_cast<float*>(P(240)),
                                       const_cast<float*>(::IdentityQuaternion), quat);
        if (cosLimit <= dot4(load(P(240)), load(P(224))))
            store(P(224), VF00);
        else
            ::gamecore::GetAdjustQuaternion(tmp->rotAngleLimit, reinterpret_cast<float*>(P(224)),
                                            reinterpret_cast<const float*>(P(224)));
    } else {
        store(P(224), VF00);
    }
    ::kernel::GetLimitationQuaternion(quat, quat, ps2_fadd(tmp->rotAngleLimit, tmp->rotAngleLimit));

    std::memcpy(P(256), quat, 16);
    const float blend = tmp->rotInterpRatio;
    {
        const float d = dot4(load(P(224)), load(P(256)));
        std::int32_t bits;
        std::memcpy(&bits, &d, 4);  // swc1 / lw: the sign test is on the word
        if (bits < 0)
            store(P(256), vmulbc_x(load(P(256)), qmtc2(-1.0f)));
    }
    const vec4f vf7 = qmtc2(blend);
    vec4f vf8 = {0.0f, 0.0f, 0.0f, 0.0f};
    vf8.w = vsubbc_x(VF00, vf7).w;
    store(quat, vmaddbc_w(vmulabc_x(load(P(224)), vf7), load(P(256)), vf8));
    norm4(quat);
}
