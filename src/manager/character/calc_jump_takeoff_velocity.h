#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "character_class_struct.h"

// Exact port of calcJumpTakeoffVelocity (RETAIL MANAGER 0x40253CD8)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024F460 -- descriptor speed fitting, NOT_ADD_FLOOR_SPEED, horse vertical clamp
// UPGRADED: mods -- calcJumpTakeoffVelocity is hookable
inline int32_t calcJumpTakeoffVelocity(float gravityScale, uint64_t charId, uint32_t* descRef, uint32_t* srcRef) {
    AOM_MOD_HOOK(calcJumpTakeoffVelocity, gravityScale, charId, descRef, srcRef);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    namespace xi = ::kernel::xff_import;
    extern int32_t DldSysUndefSymbol;
    const uint32_t undef = static_cast<uint32_t>(DldSysUndefSymbol);
    const auto resolve = [&](uint32_t* refPtr) -> uint32_t {
        const uint32_t ref = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(refPtr));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base == 0 || base == undef)
            return 0u;
        return ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    };
    // vmulbc.xz.x (keepY) or vmulbc.xyz.x on the takeoff velocity.
    const auto scaleVel = [](float* v, float s, bool keepY) {
        v[0] = ps2_fmul(v[0], s);
        if (!keepY)
            v[1] = ps2_fmul(v[1], s);
        v[2] = ps2_fmul(v[2], s);
    };

    const uint32_t desc = resolve(descRef);
    ::manager::CharacterClass* const cc = ::manager::GetCharacterClass(ps2ptr<uint8_t>(static_cast<uint32_t>(charId)));
    const uint32_t srcAddr = resolve(srcRef);

    bool valid = true;
    const bool ignore = desc == xi::rd32(xi::resolveImport("JumpVelocityDef_IGNORE_MOTION_VELOCITY")) ||
                        desc == xi::rd32(xi::resolveImport("JumpVelocityDef_NOT_ADD_FLOOR_SPEED"));
    bool haveSrc = true;
    alignas(16) float src[4] = {};
    const float* srcPtr = nullptr;
    if (srcAddr == 0 || ignore) {
        haveSrc = false;
    } else {
        const float* s = ps2ptr<float>(srcAddr);
        src[0] = s[0];
        src[1] = s[1];
        src[2] = s[2];
        src[3] = 0.0f;
        srcPtr = src;
    }

    const float* const d = desc != 0 ? ps2ptr<float>(desc) : nullptr;
    const uint8_t* const db = reinterpret_cast<const uint8_t*>(d);
    const auto flags = [&]() {
        uint32_t f;
        std::memcpy(&f, &d[4], 4);
        return f;
    };
    float* const rootQ = ps2ptr<float>(cc->layout.quatPtr.addr);
    alignas(16) float vel[4];
    if (desc != 0 && haveSrc) {
        const float forwardDist = d[1];
        const float flightTime = d[2];
        const float f20 = d[3];
        alignas(16) float local[4];
        std::memset(local, 0, 16);
        const float g = (flags() & 1u) != 0 ? ps2_fmul(gravityScale, -14.7f) : -14.7f;  // 0xC16B3332
        if (flightTime < 0.0f) {
            if (f20 < 0.0f) {
                local[1] = f20;
                local[2] = forwardDist;
            } else {
                const float up = ps2_sqrt(ps2_fmul(ps2_fmul(g, -2.0f), f20));
                local[1] = up;
                local[2] = ps2_div(forwardDist, ps2_div(ps2_fmul(up, -2.0f), g));
            }
        } else {
            local[1] = f20 < 0.0f ? ps2_fmul(ps2_fmul(g, -0.5f), flightTime) : 0.0f;
            local[2] = ps2_div(forwardDist, flightTime);
        }
        const int32_t yaw = ps2_cvt_w_s(ps2_div(ps2_fmul(d[0], 32768.0f), 180.0f));
        const int16_t angle = static_cast<int16_t>(static_cast<int32_t>(0u - (static_cast<uint32_t>(yaw) << 16)) >> 16);
        alignas(16) float qYaw[4];
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(qYaw, angle, ::YUnitVector);
        vec4f r0, r1, r2;
        quat_matrix_rows(quat_mul(load(qYaw), load(rootQ)), r0, r1, r2);
        store(vel, mat4_mul_vec4(r0, r1, r2, VF00, load(local)));
        if (((flags() >> 1) & 1u) != 0)
            valid = false;
    } else if (srcPtr != nullptr) {
        vec4f r0, r1, r2;
        quat_matrix_rows(load(rootQ), r0, r1, r2);
        store(vel, mat4_mul_vec4(r0, r1, r2, VF00, load(srcPtr)));
    } else {
        std::memcpy(vel, cc->layout.velocity, 16);
    }

    uint8_t* const out = reinterpret_cast<uint8_t*>(&cc->layout.velocity[0]);
    if (cc->addParentVelocityDisable != 0 || cc->layout.hasGeometryPointer == 0 ||
        cc->layout.geoDynamics->lastHasGeometryPointer == 0) {
        std::memcpy(out, vel, 16);
        return valid;
    }
    const float* floorVel = cc->layout.geoDynamics->lastGroundVelocity;
    if (desc != 0) {
        if (((flags() >> 2) & 1u) == 0)
            floorVel = ::ZeroVector;
        if (!ignore) {
            const float maxFloorSpeed = d[5];
            const float maxFloorSpeedSq = ps2_fmul(maxFloorSpeed, maxFloorSpeed);
            const float floorSpeedSq = dot3(load(floorVel), load(floorVel));
            if (0.0f <= maxFloorSpeed) {
                const float floorScale = d[6];
                const float invFloorScale = ps2_div(1.0f, floorScale);
                if (ps2_fmul(maxFloorSpeedSq, ps2_fmul(invFloorScale, invFloorScale)) < floorSpeedSq) {
                    scaleVel(vel, floorScale, db[28] != 0);
                } else {
                    const float minFloorSpeed = d[8];
                    float minSpeedScale = 1.0f;
                    if (0.0f <= minFloorSpeed) {
                        minSpeedScale = d[9];
                        if (ps2_fmul(minFloorSpeed, minFloorSpeed) < floorSpeedSq) {
                            const float t = ps2_div(ps2_fsub(ps2_sqrt(floorSpeedSq), minFloorSpeed),
                                                    ps2_fsub(maxFloorSpeed, minFloorSpeed));
                            const float s =
                                ps2_fadd(ps2_fmul(minSpeedScale, ps2_fsub(1.0f, t)), ps2_fmul(floorScale, t));
                            scaleVel(vel, s, db[40] != 0);
                        }
                    }
                    if (maxFloorSpeedSq < floorSpeedSq) {
                        const float t = ps2_div(ps2_fsub(ps2_sqrt(floorSpeedSq), maxFloorSpeed),
                                                ps2_fsub(ps2_fmul(maxFloorSpeed, invFloorScale), maxFloorSpeed));
                        const float s = ps2_fadd(ps2_fmul(minSpeedScale, ps2_fsub(1.0f, t)), ps2_fmul(d[6], t));
                        scaleVel(vel, s, db[28] != 0);
                    }
                }
            }
            const float cap = d[11];
            if (0.0f <= cap && ps2_fmul(cap, cap) < dot3(load(vel), load(vel)))
                store(vel, vmulbc_x(normalize3(load(vel)), qmtc2(cap)));
        }
    }

    const uint32_t uma = xi::resolveImport("JumpVelocityDef_PLAYER_VERTICAL_JUMP_UMA");
    if (uma != 0 && uma != undef && desc == xi::rd32(uma)) {
        const float fy = floorVel[1];
        if (fy < 0.0f ? fy < -5.0f : 5.0f < fy) {
            alignas(16) float clamped[4];
            std::memcpy(clamped, floorVel, 16);
            clamped[1] = clamped[1] < 0.0f ? -5.0f : 5.0f;
            store(out, vadd_xyz(load(clamped), load(vel)));
            return valid;
        }
    }
    store(out, vadd_xyz(load(floorVel), load(vel)));
    return valid;
}
