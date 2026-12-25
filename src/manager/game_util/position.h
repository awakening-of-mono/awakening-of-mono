#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
// Name invented: not in the binary
inline void projectNormalizeClampVector(float* output, uint8_t* param1, uint8_t* param2) {
    using namespace vu0;

    // 0x400BBBE0 `addiu sp,sp,-160`.  Modelled as one frame so the 8-byte-granular
    // shuffle at 0x400BBC4C-0x400BBC64 keeps its exact offsets.
    alignas(16) uint8_t frame[160] = {};
    uint8_t* const sp = frame;
    uint8_t* const centerOffset = sp + 0x00;
    uint8_t* const absScale = sp + 0x10;  // 0x400BBBE8
    uint8_t* const invScale = sp + 0x20;  // 0x400BBC98 / 0x400BBCAC (both set it)
    uint8_t* const flatDir = sp + 0x30;
    uint8_t* const flatVec = sp + 0x40;

    uint8_t* const out = reinterpret_cast<uint8_t*>(output);  // 0x400BBBF0
    uint8_t* const s2 = param1;                               // 0x400BBBF8
    const JudgeVolumeInfo* const vi = reinterpret_cast<const JudgeVolumeInfo*>(s2);
    uint8_t* const s4 = param2;  // 0x400BBC00

    std::memset(absScale, 0, 16);

    // 0x400BBC2C-0x400BBC64: sp+0x00 = (0, 0, (param1[0x58] + 1.0f) * 0.5f, 0) built
    // out of the just-zeroed sp+0x10 quad by two ld/sd halves, with sp+0x18 patched
    // in between.  0x400BBC64 is the jal's delay slot, so it runs BEFORE the call.
    {
        const float scale = (vi->shapeParams[1] + 1.0f) * 0.5f;
        std::memcpy(centerOffset + 0, absScale + 0, 8);   // 0x400BBC4C/50
        *reinterpret_cast<float*>(absScale + 8) = scale;  // 0x400BBC58 swc1 f0,24(sp)
        std::memcpy(centerOffset + 8, absScale + 8, 8);   // 0x400BBC5C/64
    }

    ::kernel::iosAbsVector(reinterpret_cast<float*>(absScale), vi->scale);

    // 0x400BBC68-0x400BBC94: three plain (non-likely) COP1 branches; every delay
    // slot executes.  The near-zero arm is entered when ANY of |v|.x, |v|.z, |v|.y
    // is below the epsilon.  0x400BBC6C/70 at = 0x3A83126E.
    constexpr float kEps = 0x1.0624dcp-10f;                          // 0x3A83126E, 1 ULP under 0.001f
    const float ax = *reinterpret_cast<const float*>(absScale + 0);  // 0x400BBC68
    const float az = *reinterpret_cast<const float*>(absScale + 8);  // 0x400BBC80 (delay slot)
    const float ay = *reinterpret_cast<const float*>(absScale + 4);  // 0x400BBC8C (delay slot)
    if (ax < kEps || az < kEps || ay < kEps) {
        // 0x400BBC9C-0x400BBCA8.  NOT a return: 0x400BBCAC falls straight into
        // 0x400BBCB0, so this store is overwritten at 0x400BBCC8.  Kept because the
        // binary performs it.
        vec4f vf5 = load(centerOffset);
        const vec4f vf6 = load(absScale);
        vf5.x *= vf6.x;
        vf5.y *= vf6.y;
        vf5.z *= vf6.z;   // 0x400BBCA4 vmul.xyz
        store(out, vf5);  // 0x400BBCA8
    }

    ::kernel::iosGetScaleInverseVector(reinterpret_cast<float*>(invScale), reinterpret_cast<const float*>(absScale));

    {  // 0x400BBCBC-0x400BBCC8: out = param2 * (1/|v|), .xyz only
        vec4f vf5 = load(s4);
        const vec4f vf6 = load(invScale);
        vf5.x *= vf6.x;
        vf5.y *= vf6.y;
        vf5.z *= vf6.z;
        store(out, vf5);
    }
    {  // 0x400BBCCC-0x400BBCD8: out -= sp+0x00, .xyz only
        vec4f vf5 = load(out);
        const vec4f vf6 = load(centerOffset);
        vf5.x -= vf6.x;
        vf5.y -= vf6.y;
        vf5.z -= vf6.z;
        store(out, vf5);
    }

    // 0x400BBCE4-0x400BBD48: if |out.y| is above the epsilon and 1/|out.y| < 1, lerp
    // out toward ZeroVector by that ratio.  0x400BBCF0 is a `bc1tl`, so its delay
    // slot `neg.s f1,f1` runs ONLY on the taken (out.y < 0) arm.
    {
        float absY = *reinterpret_cast<const float*>(out + 4);  // 0x400BBCE4
        if (absY < 0.0f)
            absY = -absY;                                    // 0x400BBCEC/F0/F4
        if (kEps < absY) {                                   // 0x400BBD04/08
            const float ratio = ::vu0::ps2_div(1.0f, absY);  // 0x400BBD18 div.s f0,f2,f1
            if (ratio < 1.0f) {                              // 0x400BBD1C/20
                // 0x400BBD24/28 reloc name ZeroVector = (0,0,0,0)
                const vec4f vf7 = qmtc2(ratio);        // 0x400BBD30
                vec4f vf5 = load(out);                 // 0x400BBD34
                const vec4f vf6 = load(::ZeroVector);  // 0x400BBD38
                vec4f vf8{};
                vf8.w = VF00.w - vf7.x;  // 0x400BBD3C vsubbc.w.x
                vec4f acc;               // 0x400BBD40 vmulabc.xyz.x
                acc.x = vf5.x * vf7.x;
                acc.y = vf5.y * vf7.x;
                acc.z = vf5.z * vf7.x;
                vf5.x = acc.x + vf6.x * vf8.w;  // 0x400BBD44 vmaddbc.xyz.w
                vf5.y = acc.y + vf6.y * vf8.w;
                vf5.z = acc.z + vf6.z * vf8.w;
                store(out, vf5);  // 0x400BBD48
            }
        }
    }

    {  // 0x400BBD4C-0x400BBD58: out += sp+0x00, .xyz only
        vec4f vf5 = load(out);
        const vec4f vf6 = load(centerOffset);
        vf5.x += vf6.x;
        vf5.y += vf6.y;
        vf5.z += vf6.z;
        store(out, vf5);
    }

    // 0x400BBD5C-0x400BBD6C: sp+0x40 = the out quadword with lane .y forced to 0.
    std::memcpy(flatVec, out, 16);
    *reinterpret_cast<uint32_t*>(flatVec + 4) = 0u;

    {  // 0x400BBD70-0x400BBD90: sp+0x30 = normalize(sp+0x40) over .xyz
        vec4f vf5 = load(flatVec);
        vec4f vf7 = {vf5.x * vf5.x, vf5.y * vf5.y, vf5.z * vf5.z, 0.0f};
        float accw = VF00.w * vf7.x;            // 0x400BBD78 vmulabc.w.x
        accw = accw + VF00.w * vf7.y;           // 0x400BBD7C
        vf7.w = accw + VF00.w * vf7.z;          // 0x400BBD80
        const float Q = vrsqrt(VF00.w, vf7.w);  // 0x400BBD84
        vf5.x *= Q;
        vf5.y *= Q;
        vf5.z *= Q;           // 0x400BBD8C vmulq.xyz
        store(flatDir, vf5);  // 0x400BBD90
    }

    // 0x400BBD94-0x400BBDB4: f21 = the VU0 Q register after `vsqrt Q,vf7w`, i.e. the
    // LENGTH of sp+0x40 (read back with `cfc2 v0,vc22` — VU0 control register 22 is Q).
    float flatLen;
    {
        vec4f vf7 = load(flatVec);
        vf7 = vec4f{vf7.x * vf7.x, vf7.y * vf7.y, vf7.z * vf7.z, vf7.w};  // vmul.xyz
        float accw = VF00.w * vf7.x;
        accw = accw + VF00.w * vf7.y;
        vf7.w = accw + VF00.w * vf7.z;
        flatLen = vsqrt(vf7.w);  // 0x400BBDA8 vsqrt Q,vf7w
    }

    // 0x400BBDC8 sits in the 0x400BBDC4 `bc1f` delay slot (NOT likely), so param1[0x58]
    // is loaded on both arms.
    const float v58 = vi->shapeParams[1];
    if (1.0f < flatLen) {                   // 0x400BBDC0/C4
        flatLen = 1.0f;                     // 0x400BBDD0
        std::memcpy(flatVec, flatDir, 16);  // 0x400BBDCC/D8
    } else if (flatLen < v58) {             // 0x400BBDE0/E4 (bc1fl)
        vec4f vf5 = load(flatDir);          // 0x400BBDF0
        vf5 = vmulbc_x(vf5, qmtc2(v58));    // 0x400BBDF8 vmulbc.xyzw.x
        store(flatVec, vf5);                // 0x400BBDFC (v1 is still sp+0x40:
                                            //  the bc1fl delay `lui v1` is
                                            //  nullified on this arm)
        flatLen = v58;                      // 0x400BBE00
    }

    // 0x400BBE0C-0x400BBE2C: f20 = dot3(sp+0x30, ZUnitVector).  0x400BBE14
    // `vaddbc.x.w vf7,vf0,vf0` makes vf7.x = vf0.x + vf0.w = 1.0f, the multiplier the
    // two vmadd steps broadcast.
    float dotZ;
    {
        const vec4f vf5 = load(flatDir);
        const vec4f vf6in = load(::ZUnitVector);
        const float vf7x = VF00.x + VF00.w;  // 1.0f
        const vec4f vf6 = {vf5.x * vf6in.x, vf5.y * vf6in.y, vf5.z * vf6in.z, 0.0f};
        float accx = VF00.x + vf6.x;  // 0x400BBE1C vaddabc.x.x
        accx = accx + vf7x * vf6.y;   // 0x400BBE20 vmaddabc.x.y
        dotZ = accx + vf7x * vf6.z;   // 0x400BBE24 vmaddbc.x.z
    }

    const float halfAngle = vi->shapeParams[0] * 0.5f;      // 0x400BBE30-3C
    const float cosHalf = ::kernel::iosGetCosf(halfAngle);  // 0x400BBE40 jal iosGetCosf

    // 0x400BBE4C `c.olt.s f20,f23` sets the flag to (dot < cos); 0x400BBE50 `bc1fl`
    // branches when that flag is FALSE.  So the clamp arm runs when dot < cos.
    if (dotZ < cosHalf) {
        const float sinHalf = ::kernel::iosGetSinf(halfAngle);      // 0x400BBE58 jal iosGetSinf
        const float x0 = *reinterpret_cast<const float*>(flatVec);  // 0x400BBE68
        // 0x400BBE70 `bc1fl`: its delay slot `mul.s f1,f21,f2` runs ONLY when the
        // branch is taken, i.e. when x0 >= 0.
        const float xOut = (x0 < 0.0f) ? (-flatLen) * sinHalf : flatLen * sinHalf;  // 0x400BBE78/7C vs 0x400BBE74
        const float zOut = flatLen * cosHalf;                                       // 0x400BBE80
        *reinterpret_cast<float*>(flatVec + 0) = xOut;                              // 0x400BBE84
        *reinterpret_cast<float*>(flatVec + 8) = zOut;                              // 0x400BBE88
    }

    // 0x400BBE8C/90/94/98: out[0] and out[2] come from sp+0x40 lanes .x and .z; out[1]
    // and out[3] keep what the 0x400BBD58 store left there.
    output[0] = *reinterpret_cast<const float*>(flatVec + 0);
    output[2] = *reinterpret_cast<const float*>(flatVec + 8);

    {  // 0x400BBE9C-0x400BBEA8: out *= |v| (sp+0x10), .xyz only
        vec4f vf5 = load(out);
        const vec4f vf6 = load(absScale);
        vf5.x *= vf6.x;
        vf5.y *= vf6.y;
        vf5.z *= vf6.z;
        store(out, vf5);
    }
}

// Exact port of GAMEUTIL_get_except_axis_vector (PREVIEW MANAGER 0x40204D18)
// UPGRADED: mods -- GAMEUTIL_get_except_axis_vector is hookable
inline void GAMEUTIL_get_except_axis_vector(float* out, const float* in, const float* axisVec) {
    AOM_MOD_HOOK(GAMEUTIL_get_except_axis_vector, out, in, axisVec);
    ::kernel::iosGetExceptAxisVector(out, in, axisVec);  // 40054D24 j 0x40011b40
}

// Exact port of GAMEUTIL_get_rot_dir_for_near_to_aim_yaw_dir (RETAIL MANAGER 0x40203528)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40203428 -- the same body at the retail address
// UPGRADED: mods -- GAMEUTIL_get_rot_dir_for_near_to_aim_yaw_dir is hookable
// UNRECOVERABLE: the C ORDER of the integer and float slots.  PS2 EABI draws GPR and FP
// arguments from independent pools, so (a0,a1,a2,f12) compiles byte-identically for every
// interleaving of the three pointers and the float.  CHOICE: pointers first in register order,
// then the float — labelled AS a choice.  Tie-breaker: both existing call sites already write
// them that way, and the pitch twin GAMEUTIL_get_rot_dir_for_near_to_aim_pitch_dir
// (extend.h:143) records the same convention.
//
// SHAPE.
//   4005344C-40053464  cross(current, aim), w := 0, spilled to sp+0x00; only .y is read back
//   4005346C/70        0 < cross.y            -> dir = +1   (bc1tl, delay-slot-only assign)
//   40053478/7C        cross.y < 0            -> dir = -1
//   40053490-400534B8  collinear: dot3(current, aim) < 0 (i.e. 180 deg apart) -> dir = +1.
//                      `vaddbc.x.w vf7,vf0,vf0` puts 1.0 into vf7.x (the printed suffix is
//                      dest FIRST, broadcast second), so vaddabc.x.x / vmaddabc.x.y /
//                      vmaddbc.x.z accumulate x*x + y*y + z*z into vf6.x.
//   400534C0           out == 0 -> report the direction and touch nothing
//   400534C8           dir == 0 -> copy current through unrotated
//   400534D0/D4        BRANCH-LIKELY: `neg.s f12,f2` runs ONLY on the dir != 1 arm
//   400534D8-40053520  |yaw| <= 0x38D1B717 (= 1.0e-4f exactly) -> copy through instead of
//   40053550-40053590  rotating.  The dir == -1 arm tests the already-negated f12 and reaches
//                      the identical predicate; both are |yaw| <= eps.
//   4005352C/3C, 400535A8/B8  otherwise rotate current about Y by the signed yaw into out
inline int32_t GAMEUTIL_get_rot_dir_for_near_to_aim_yaw_dir(float* outDir, const float* currentDir, const float* aimDir,
                                                            float yaw) {
    AOM_MOD_HOOK(GAMEUTIL_get_rot_dir_for_near_to_aim_yaw_dir, outDir, currentDir, aimDir, yaw);
    using namespace vu0;

    const float angle = yaw;  // 4005342C mov.s f2,f12,f0
    int32_t rotDir = 0;       // 40053444 daddu s2,zero,zero

    const vec4f cur = load(currentDir);  // 4005344C lqc2 vf5,0(s0)
    const vec4f aim = load(aimDir);      // 40053450 lqc2 vf6,0(a2)

    alignas(16) float crossQuad[4];      // sp+0x00
    store(crossQuad, cross3(cur, aim));  // 40053454-40053460
    const float crossY = crossQuad[1];   // 40053464 lwc1 f0,4(sp)

    if (0.0f < crossY) {  // 4005346C/70 c.olt.s f1,f0
        rotDir = 1;
    } else if (crossY < 0.0f) {  // 40053478/7C c.olt.s f0,f1
        rotDir = -1;
    } else {
        // 40053490-400534B8: the two directions are collinear; dot3 separates 0 deg from
        // 180 deg.  Re-loads both quads in the binary — same values, same result.
        const float dot = dot3(cur, aim);
        if (dot < 0.0f)
            rotDir = 1;  // 400534B4/B8
    }

    if (outDir == nullptr)
        return rotDir;  // 400534C0/C4 beq s1,zero

    if (rotDir == 0) {       // 400534C8 beq s2,zero
        store(outDir, cur);  // 4005359C/A4 lq v0,0(s0)/sq
        return rotDir;       // 400535C0 daddu v0,s2,zero
    }

    // 400534D0/D4 — the branch-likely's nullified delay slot is the only difference between
    // the two arms: dir == 1 keeps +yaw, dir == -1 takes the negated f12.
    const float rotAngle = (rotDir == 1) ? angle : -angle;

    // 0x38D1B717 is 1.0e-4f exactly; spelled as a hex float so it round-trips.
    const float kNearZero = 0x1.a36e2ep-14f;  // 400534DC/E0, 40053550/54
    const bool alreadyAimed = (angle < 0.0f) ? (-angle <= kNearZero) : (angle <= kNearZero);
    if (alreadyAimed) {      // 40053524 / 40053594
        store(outDir, cur);  // 4005359C/A4
        return rotDir;       // 400535C0
    }

    alignas(16)::kernel::Mat4 rot;           // sp+0x10
    ::kernel::iosRotMatrixY(rot, rotAngle);  // 4005352C / 400535A8
    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(outDir), rot,
                                *reinterpret_cast<const ::kernel::Mat4*>(currentDir));  // 4005353C / 400535B8

    return rotDir;  // 400535C0 daddu v0,s2,zero
}

// Exact port of GAMEUTIL_act_pitch_rot (RETAIL MANAGER 0x40202E10)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40202D10 -- the 85-degree pitch limit is 0x3FBDE44E, not 0x3FBDE44C
//   in may alias out (GAMEUTIL_act_pitch_rot_limit_clip passes one vector as both), so the two
//   restore paths copy the sp+0 snapshot taken before the rotation, not in.
inline int GAMEUTIL_act_pitch_rot(float pitch, float maxPitch, float minPitch, float* out, const float* in,
                                  int clampCheck) {
    constexpr float kPitchLimit = 0x1.7bc89cp+0f;                     // 0x3FBDE44E
    if ((pitch < 0.0f) ? (-pitch <= 0.0001f) : (pitch <= 0.0001f)) {  // 40052d5c..94
        std::memcpy(out, in, 16);
        return 0;
    }

    if (kPitchLimit < maxPitch)  // 40052db4
        maxPitch = kPitchLimit;
    else if (minPitch < -kPitchLimit)  // 40052dd4
        minPitch = -kPitchLimit;

    alignas(16) float inDir[4];
    std::memcpy(inDir, in, 16);  // 40052de0
    float cur = ::kernel::iosGetACosfExact(inDir[2]);
    if (inDir[1] < 0.0f)
        cur = -cur;
    if (kPitchLimit < cur)
        cur = kPitchLimit;
    else if (cur < -kPitchLimit)
        cur = -kPitchLimit;

    alignas(16)::kernel::Mat4 rot;  // sp+0x10
    ::kernel::iosRotMatrixX(rot, -pitch);
    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(out), rot,
                                *reinterpret_cast<const ::kernel::Mat4*>(inDir));

    float limit;
    if (maxPitch < cur) {  // 40052e5c
        if (0.0f <= pitch) {
            std::memcpy(out, inDir, 16);  // 40052f2c
            return 0;
        }
        if (clampCheck == 0)
            return 1;
        float now = ::kernel::iosGetACosfExact(out[2]);
        if (out[1] < 0.0f)
            now = -now;
        if (kPitchLimit < now)
            now = kPitchLimit;
        else if (now < -kPitchLimit)
            now = -kPitchLimit;
        if (!(now < maxPitch))  // 40052ecc
            return 1;
        limit = maxPitch;
    } else if (cur < minPitch) {  // 40052f10
        if (pitch <= 0.0f) {
            std::memcpy(out, inDir, 16);
            return 0;
        }
        if (clampCheck == 0)
            return 1;
        float now = ::kernel::iosGetACosfExact(out[2]);
        if (out[1] < 0.0f)
            now = -now;
        if (kPitchLimit < now)
            now = kPitchLimit;
        else if (now < -kPitchLimit)
            now = -kPitchLimit;
        if (!(minPitch < now))  // 40052f8c
            return 1;
        limit = minPitch;
    } else {
        float now = ::kernel::iosGetACosfExact(out[2]);  // 40053020: no clampCheck test on this path
        if (out[1] < 0.0f)
            now = -now;
        if (kPitchLimit < now)
            now = kPitchLimit;
        else if (now < -kPitchLimit)
            now = -kPitchLimit;
        if (maxPitch < now)  // 40053070
            limit = maxPitch;
        else if (now < minPitch)  // 40053128
            limit = minPitch;
        else
            return 1;
    }

    if ((limit < 0.0f) ? (-limit <= 0.0001f) : (limit <= 0.0001f)) {
        std::memcpy(out, ::ZUnitVector, 16);  // 4005318c
        return 1;
    }
    if (kPitchLimit < limit)
        limit = kPitchLimit;
    else if (limit < -kPitchLimit)
        limit = -kPitchLimit;
    alignas(16)::kernel::Mat4 base;  // sp+0x50 / sp+0x90
    ::kernel::iosRotMatrixX(base, -limit);
    ::kernel::iosApplyRotMatrix(*reinterpret_cast<::kernel::Mat4*>(out), base,
                                *reinterpret_cast<const ::kernel::Mat4*>(::ZUnitVector));
    return 1;
}

// Exact port of GAMEUTIL_near_to_aim_pitch_dir (PREVIEW MANAGER 0x402035E0):
// UPGRADED: mods -- GAMEUTIL_near_to_aim_pitch_dir is hookable
inline int GAMEUTIL_near_to_aim_pitch_dir(uint8_t* outDir,          // s1
                                          const uint8_t* inputDir,  // sp+0
                                          float pitch,              // f22 (pitch)
                                          float maxPitch,           // f20
                                          float minPitch,           // f21
                                          const uint8_t* refVec,    // s2
                                          int clampCheck,           // s3
                                          int* outResult            // s4
) {
    AOM_MOD_HOOK(GAMEUTIL_near_to_aim_pitch_dir, outDir, inputDir, pitch, maxPitch, minPitch, refVec, clampCheck,
                 outResult);
    using namespace vu0;

    // Every horizontal vector here is {v.y, 0, v.z, 0} (0x40203740..0x4020374c).
    const auto horiz = [](const float* v) { return vec4f{v[1], 0.0f, v[2], 0.0f}; };
    alignas(16) float inF[4];  // sp+0: the entry copy is what every later read sees
    store(inF, load(inputDir));
    const float* const refF = reinterpret_cast<const float*>(refVec);
    alignas(16) float inH[4];
    alignas(16) float refH[4];
    store(inH, horiz(inF));
    store(refH, horiz(refF));

    // f12 is sp+0x34, a zero lane of the reference copy.
    const int rotDir = GAMEUTIL_get_rot_dir_for_near_to_aim_yaw_dir(nullptr, inH, refH, 0.0f);

    if (outDir != nullptr) {
        if (rotDir == 0) {
            store(outDir, load(inF));
        } else if (rotDir == 1) {
            GAMEUTIL_act_pitch_rot(pitch, maxPitch, minPitch, reinterpret_cast<float*>(outDir), inF, clampCheck);
        } else {
            GAMEUTIL_act_pitch_rot(-pitch, maxPitch, minPitch, reinterpret_cast<float*>(outDir), inF, clampCheck);
        }
    }
    if (outResult != nullptr) {
        *outResult = rotDir;
    }

    // 0x40203854 reads outDir+4/+8 even when outDir is null (page 0).
    const float* const outF = ::kernel::ps2mem::ps2ptr<const float>(reinterpret_cast<std::uintptr_t>(outDir));
    const vec4f refV = horiz(refF);
    const vec4f inV = horiz(inF);
    const vec4f outV = horiz(outF);
    const vec4f c1 = cross3(inV, refV);  // sp+0x80
    const vec4f c2 = cross3(inV, outV);  // sp+0x90
    bool snap = false;
    if (0.0f < c1.y * c2.y) {
        const vec4f c3 = cross3(refV, outV);  // sp+0xA0
        snap = 0.0f < c2.y * c3.y;
    }
    if (!snap) {
        return 0;
    }
    if (outDir != nullptr) {
        store(outDir, load(refVec));
    }
    return 1;
}

// Exact port of GAMEUTIL_get_parent_object (PREVIEW MANAGER 0x40203da0):
extern int GetLayoutParentObj(uint8_t* layoutClassPtr);

// Exact port of GAMEUTIL_get_parent_object (PREVIEW MANAGER 0x40203DA0):
// UPGRADED: mods -- GAMEUTIL_get_parent_object is hookable
inline int GAMEUTIL_get_parent_object(int32_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_get_parent_object, obj);
    uint8_t* layoutClass = reinterpret_cast<uint8_t*>(
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    if (layoutClass != 0) {
        return GetLayoutParentObj(layoutClass);
    }
    return 0;
}

// Exact port of GAMEUTIL_mul_ratio (PREVIEW MANAGER 0x40204B70)
// UPGRADED: mods -- GAMEUTIL_mul_ratio is hookable
// UNRECOVERABLE: the ARGUMENT ORDER. PS2 EABI draws GPR and FP argument registers from
//   independent pools, so `(int32_t, float, float)` and `(float, float, int32_t)` compile to
//   byte-identical PS2 code and the disassembly cannot separate them. The duplicate body for
//   this address, game_util/pitch.h:183 `mulRatio(float a, float b, int mode)`, made the other
//   choice. This spelling is KEPT AS A CHOICE, tie-broken on call-site consistency: the only
//   call site in the tree, `getDirectionalSpeed` in
//   gamecore/camera/cam_follow.h, passes `(1, value, ratio)` and now calls
//   this body `::manager::`-qualified.
inline float GAMEUTIL_mul_ratio(int32_t clampFlag, float value, float ratio) {
    AOM_MOD_HOOK(GAMEUTIL_mul_ratio, clampFlag, value, ratio);
    // 40204b70/74: flag zero -> the product, no clamping at all.
    if (clampFlag == 0) {
        return ratio * value;  // mul.s f0,f13,f12
    }

    // 40204b7c/80: ratio <= 0.0 -> 0.0, the value mtc1 zero left in f0.
    if (ratio <= 0.0f) {
        return 0.0f;
    }

    // 40204b90/94/98: 1.0 <= ratio -> f12 alone, via the always-executed delay slot.
    if (1.0f <= ratio) {
        return value;  // mov.s f0,f12
    }

    // 40204b9c: in range -> the product.
    return ratio * value;  // mul.s f0,f13,f12
}

// Forward declaration for cosine function

// Exact port of GAMEUTIL_convert_from_cos_to_linear_ratio (PREVIEW MANAGER 0x40204D30)
// UPGRADED: mods -- GAMEUTIL_convert_from_cos_to_linear_ratio is hookable
inline float GAMEUTIL_convert_from_cos_to_linear_ratio(float angle) {
    AOM_MOD_HOOK(GAMEUTIL_convert_from_cos_to_linear_ratio, angle);
    // Call cosine function
    float cosValue = kernel::iosGetACosfExact(angle);  // jal 0x00011bf0

    // Constant: 3.1415927 (PI with PS2 float precision)
    const float PI_APPROX = 0x1.921fb40000000p+1;  // 0x40490fda

    // Compute: 1.0 - (cos / PI)
    float ratio = ::vu0::ps2_div(cosValue, PI_APPROX);  // div.s f0,f0,f1
    return 1.0f - ratio;                                // sub.s f0,f2,f0
}

// isysGroupForFirst/Next/Exit — canonical extern "C" at lines 3686-3689 above

// Exact port of GetLayoutDispObjNum (PREVIEW MANAGER 0x4026F130):
// UPGRADED: mods -- countLayoutDisplayObjects is hookable
inline int countLayoutDisplayObjects() {
    AOM_MOD_HOOK(countLayoutDisplayObjects);
    int count = 0;
    int lastValue = 0;

    // Get global display object collection head
    int32_t collection =
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(GetLayoutDispObjGroup()));  // objectManagerResourceInfo + 0x10
    int32_t node = ::kernel::isysGroupForFirst(collection);

    // Traverse linked list
    while (node != 0) {
        lastValue = node;  // 400bf16c lw s0,0(v0) (delay slot): folded into the host iterator
        node = ::kernel::isysGroupForNext(node);
        count++;
    }

    // Clean up last node if non-zero
    if (lastValue != 0) {
        ::kernel::isysGroupForExit(lastValue);
    }

    return count;
}

// Forward declaration for script LWS initialization (complex switch/jump-table)
// Canonical: initType17ResourceBindings(uint8_t* createArgs, uint8_t* obj) — effects/type17_resource_bindings.h
extern void initType17ResourceBindings(uint8_t* createArgs, uint8_t* obj);

// _isysCreateObj — canonical extern "C" at line 3436 above (int allocator, int type, int size, void* initFn, void* vtable, int align)

// ExecEff's 3-quad staging block: MANAGER .bss 0x40332150 / 60 / 70 (section 13, which loads
// at 0x4031B200, + the relocation addends 0x16F50 / 60 / 70), the same cells ExecAnimeTableInfo
// writes and the event walker and the EFF descriptor build read.

// The five context cells, read by charaGeometryStepBridge (animation/anime_table_walker.h).
//   animeTableExecObj = objHandle    animeTableExecCharaClass = charClass (GetCharacterClass result)
//   animeTableExecGeometryPointer = flagE0/param5  animeTableExecParam3 = param3   animeTableExecParam4 = param4
extern std::uint32_t animeTableExecObj, animeTableExecCharaClass;
extern std::int32_t animeTableExecGeometryPointer;
extern std::uint32_t animeTableExecParam3, animeTableExecParam4;

// Forward declarations for effect execution
// GetLayoutClass/GetCharacterClass: C++ linkage, canonical at lines 3034/3033 above.
// Using int32_t params (PS2 32-bit pointers).
extern void GetGeometryPointerQuatPos(float* out, ::manager::GeometryPointer* geo);

// Exact port of ExecEff (PREVIEW MANAGER 0x402e1ae0):
// UPGRADED: mods -- ExecEff is hookable
inline int32_t ExecEff(uint64_t animeNode, int64_t obj, uint32_t parentObj, uint32_t linkGroup, uint64_t geoPtr) {
    AOM_MOD_HOOK(ExecEff, animeNode, obj, parentObj, linkGroup, geoPtr);
    if (obj == 0) {
        // Camera-based path: get transform from camera state
        alignas(16) uint8_t buffer[56];
        GetGeometryPointerQuatPos(reinterpret_cast<float*>(buffer),
                                  ::kernel::ps2mem::ps2ptr<::manager::GeometryPointer>(static_cast<uintptr_t>(geoPtr)));

        std::memcpy(animeTableExecQuat(), buffer, 16);
        std::memcpy(animeTableExecPos(), buffer + 16, 16);

        // All1Vector (reloc @0x402e1ba4/bac, image space)
        std::memcpy(animeTableExecScale(), ::All1Vector, 16);

        // Clear object pointers — 0x40131bf8 `sw zero,14808(t3)` / 0x40131bfc `sw zero,14812(t4)`
        animeTableExecObj = 0;
        animeTableExecCharaClass = 0;
    } else {
        // Object-based path: extract from layout object
        ::manager::LayoutClass* layoutPtr =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

        // Store object references — 0x40131b38 `sw s1,14808(v0)` (delay slot of the
        // GetCharacterClass jal) / 0x40131b44 `sw v0,14812(v1)` (its return value).
        animeTableExecObj = static_cast<uint32_t>(obj);
        animeTableExecCharaClass = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))));

        // Copy matrix at layoutPtr+0x134 (16 bytes)
        int32_t matrix1I = static_cast<int32_t>(layoutPtr->posPtr.addr);
        uint64_t* matrix1 = ::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(matrix1I));
        std::memcpy(animeTableExecPos(), matrix1, 16);

        // Copy matrix at layoutPtr+0x13c (16 bytes)
        int32_t matrix2I = static_cast<int32_t>(layoutPtr->quatPtr.addr);
        uint64_t* matrix2 = ::kernel::ps2mem::ps2ptr<uint64_t>(static_cast<std::uint32_t>(matrix2I));
        std::memcpy(animeTableExecQuat(), matrix2, 16);

        // Copy position from layoutPtr+0x90 and +0x98 (16 bytes total)
        std::memcpy(animeTableExecScale(), layoutPtr->scale, 16);
    }

    // Store common parameters — both paths: `sw s2,14816` / `sw s3,14820` / `sw s4,14824`
    // (0x40131b84/8c/94 and 0x40131bec/f0/f4). s2=t0_in(geoPtr), s3=a2_in, s4=a3_in.
    animeTableExecGeometryPointer = static_cast<std::int32_t>(geoPtr);
    animeTableExecParam3 = parentObj;
    animeTableExecParam4 = linkGroup;

    return ::charaGeometryStepBridge(static_cast<std::int64_t>(static_cast<std::uint32_t>(animeNode)), 0);
}

// Exact port of kickEffect (PREVIEW MANAGER 0x40288B18)
// UPGRADED: mods -- kickEffect is hookable
extern "C" inline std::int32_t kickEffect(std::int32_t animeNode, std::int32_t obj, std::int32_t parentObj,
                                          std::int32_t linkGroup, std::uint8_t* transform) {
    AOM_MOD_HOOK(kickEffect, animeNode, obj, parentObj, linkGroup, transform);
    return ExecEff(static_cast<std::uint64_t>(static_cast<std::uint32_t>(animeNode)), static_cast<std::int64_t>(obj),
                   static_cast<std::uint32_t>(parentObj), static_cast<std::uint32_t>(linkGroup),
                   static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(transform)));
}

// Exact port of GAMEUTIL_get_parent_plane (RETAIL MANAGER 0x40203ED8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40203DD8 -- character class offsets
// UPGRADED: mods -- GAMEUTIL_get_parent_plane is hookable
inline const float* GAMEUTIL_get_parent_plane(uint8_t* objPtr, int32_t returnCharOffset) {
    AOM_MOD_HOOK(GAMEUTIL_get_parent_plane, objPtr, returnCharOffset);
    ::manager::LayoutClass* layoutClass = GetLayoutClass(objPtr);

    if (!layoutClass) {
        return nullptr;
    }

    // Check if layout has geometry pointer at +0x124
    int32_t geoPtr = layoutClass->hasGeometryPointer;
    if (geoPtr == 0) {
        return nullptr;
    }

    // If returnCharOffset flag is set, return CharacterClass+0x690
    if (returnCharOffset != 0) {
        uint8_t* charClassInt =
            reinterpret_cast<uint8_t*>(::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(objPtr)));
        ::manager::CharacterClass* const charClassIntObj =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(reinterpret_cast<uintptr_t>(charClassInt));
        if (charClassInt) {
            return &charClassIntObj->parentPlane[0];
        }
    }

    return ::manager::GetGeometryPointerSurfacePlane(&layoutClass->geometryPointer);
}
}
namespace gamecore {
extern int DldSysUndefSymbol;

// Exact port of GAMEUTIL_get_obj_from_stagelayout_sheet (PREVIEW GAMECORE 0x40108688)
// UPGRADED: mods -- GAMEUTIL_get_obj_from_stagelayout_sheet is hookable
inline uint32_t GAMEUTIL_get_obj_from_stagelayout_sheet(uint32_t slotAddr) {
    AOM_MOD_HOOK(GAMEUTIL_get_obj_from_stagelayout_sheet, slotAddr);
    const uint32_t word = *::kernel::ps2mem::ps2ptr<const uint32_t>(slotAddr);  // 0x40108688
    const uint32_t back = word & ::kernel::ps2mem::kBackRefOffsetMask;          // 0x4010868c..0x40108694

    // 0x40108698..0x401086a8
    const uint32_t container = (back == 0u) ? 0u : *::kernel::ps2mem::ps2ptr<const uint32_t>(slotAddr - back);

    uint32_t entry = 0u;  // 0x401086b0 / 0x401086c0
    // 0x401086ac (null) and 0x401086b4..0x401086bc (sentinel)
    if (container != 0u && container != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol)) {
        const uint32_t modAddr =
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(container)->type.addr;  // 0x401086c4
        const uint32_t index = (word >> ::kernel::ps2mem::kBackRefIndexShift) &
                               ::kernel::ps2mem::kBackRefIndexMask;  // 0x401086c8..0x401086cc
        const uint32_t recordsBase =
            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(container)->dataAdrs;                    // 0x401086d0
        const uint32_t stride = ::kernel::ps2mem::ps2ptr<const ::kernel::SheetType>(modAddr)->recordSize;  // 0x401086d4
        entry = recordsBase + index * stride;
    }

    return ::kernel::ps2mem::ps2ptr<const ::gamecore::StageLayout>(entry)->loadedObj;  // 0x401086e4, jr-ra delay slot
}
}
namespace manager {
// ^ the reopen of the one-line scope switch above.  Everything from here on is `manager::`
// again, exactly as before -- only the one GAMECORE body above moved out.

// Exact port of GAMEUTIL_is_overtake_aim_position (PREVIEW GAMECORE 0x401088A8)
// UPGRADED: mods -- GAMEUTIL_is_overtake_aim_position is hookable
inline bool GAMEUTIL_is_overtake_aim_position(const float* current, const float* target, const float* aim,
                                              int32_t ignoreY) {
    AOM_MOD_HOOK(GAMEUTIL_is_overtake_aim_position, current, target, aim, ignoreY);
    vu0::vec4f vecToTarget = vu0::vsub(vu0::load(target), vu0::load(current));  // 401088b4
    vu0::vec4f vecToAim = vu0::vsub(vu0::load(aim), vu0::load(current));        // 401088c8

    if (ignoreY != 0) {        // 401088d4 beq a3,zero
        vecToTarget.y = 0.0f;  // 401088dc swc1 f0,4(sp)
        vecToAim.y = 0.0f;     // 401088e0 swc1 f0,20(sp)
    }

    float dotProduct = vu0::dot3(vecToTarget, vecToAim);
    return dotProduct <= 0.0f;
}

// Exact port of GAMEUTIL_is_advance_near_dir_to_aim_position (PREVIEW GAMECORE 0x40108928)
// UPGRADED: mods -- GAMEUTIL_is_advance_near_dir_to_aim_position is hookable
inline bool GAMEUTIL_is_advance_near_dir_to_aim_position(const float* current, const float* target, const float* aim,
                                                         int32_t ignoreY) {
    AOM_MOD_HOOK(GAMEUTIL_is_advance_near_dir_to_aim_position, current, target, aim, ignoreY);
    vu0::vec4f vecToTarget = vu0::vsub(vu0::load(target), vu0::load(current));
    vu0::vec4f targetToAim = vu0::vsub(vu0::load(aim), vu0::load(target));

    if (ignoreY != 0) {
        vecToTarget.y = 0.0f;
        targetToAim.y = 0.0f;
    }

    float dotProduct = vu0::dot3(vecToTarget, targetToAim);
    return dotProduct <= 0.0f;
}

// Exact port of GAMEUTIL_set_parameter_look_at_vs_offset (RETAIL GAMECORE 0x40109FF8)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40109538 -- degrees to radians is x * 0x3C8EFA35 (was x * pi / 180)
// UPGRADED: mods -- GAMEUTIL_set_parameter_look_at_vs_offset is hookable
// UNRECOVERABLE: the ORDER of the `work` pointer relative to the five floats.  PS2 EABI
// draws GPR and FP argument registers from INDEPENDENT pools, so `f(char*,5×float)` and
// `f(5×float,char*)` compile to BYTE-IDENTICAL PS2 code and no disassembly can separate
// them.  The pools are NOT independent on the x64 host, so the choice does change
// generated code and every call site must agree with it.
//   CHOICE, labelled as a choice: `work` LAST.
//   TIE-BREAKER — THIS function's own call site: its only in-tree caller,
//   gamecore/camera/camera_angles_from_offset.h:952 (the 0x401c044c site above),
//   already spells the call `(…+0x18, …+0x1C, …+0x20, …+0x24, 1.0f, s3)`.  Keeping `work`
//   last leaves that site correct and unedited.  (The neighbouring 0x40109598 puts its
//   pointer first, but that is a DIFFERENT function's call site and is not evidence here.)
inline void GAMEUTIL_set_parameter_look_at_vs_offset(float p1, float p2, float p3, float p4, float p5, char* work) {
    AOM_MOD_HOOK(GAMEUTIL_set_parameter_look_at_vs_offset, p1, p2, p3, p4, p5, work);
    // f12/f13/f14 — degrees -> radians.
    ::gamecore::LookAtVsOffset* const lookAt = reinterpret_cast<::gamecore::LookAtVsOffset*>(work);
    lookAt->sideChangeKeepAngle = p1 * 0x1.1df46ap-6f;  // 0x3C8EFA35
    lookAt->nearAngle = p2 * 0x1.1df46ap-6f;
    lookAt->angleRange = p3 * 0x1.1df46ap-6f;
    // f15/f16 — stored RAW, no scaling.
    lookAt->nearValue = p4;
    lookAt->farValue = p5;
}

// Exact port of GAMEUTIL_set_need_dir_ratio_flag_look_at_vs_offset (PREVIEW GAMECORE 0x40109598)
// UPGRADED: mods -- GAMEUTIL_set_need_dir_ratio_flag_look_at_vs_offset is hookable
inline void GAMEUTIL_set_need_dir_ratio_flag_look_at_vs_offset(char* work, int32_t flag) {
    AOM_MOD_HOOK(GAMEUTIL_set_need_dir_ratio_flag_look_at_vs_offset, work, flag);
    reinterpret_cast<::gamecore::LookAtVsOffset*>(work)->needDirRatioFlag = flag;
}

// Exact port of GAMEUTIL_set_enable_side_change_angle_look_at_vs_offset (PREVIEW GAMECORE 0x401095A0)
// UPGRADED: mods -- GAMEUTIL_set_enable_side_change_angle_look_at_vs_offset is hookable
// UNRECOVERABLE: the ORDER of `work` (a0, GPR pool) relative to `val` (f12, FP pool).  The
// two PS2 EABI argument pools are independent, so `f(float,char*)` and `f(char*,float)`
// emit byte-identical PS2 code and the disassembly cannot decide between them.  On the x64
// host the pools are NOT independent, so the choice is load-bearing at every call site.
//   CHOICE, labelled as a choice: `val` FIRST, `work` second — unchanged from the previous
//   body, so this edit changes the TYPE only, never the position.
//   TIE-BREAKER — THIS function's own call sites: all three in-tree callers
//   (gamecore/camera/camera_angles_from_offset.h:993, :1164, :1207) already read
//   `(f24, s3)`, `(f21, spWork)` and `(f24, s3)`, and f21/f24 are declared `float` there
//   (:868, :900).  Keeping this order means no call site needs editing and the silent
//   truncation simply stops.
inline void GAMEUTIL_set_enable_side_change_angle_look_at_vs_offset(float val, char* work) {
    AOM_MOD_HOOK(GAMEUTIL_set_enable_side_change_angle_look_at_vs_offset, val, work);
    reinterpret_cast<::gamecore::LookAtVsOffset*>(work)->enableSideChangeAngle = val;  // 0x401095a4 swc1 f12,80(a0)
}

// Exact port of GAMEUTIL_set_parameter_col_plane_info_filter (PREVIEW GAMECORE 0x40109758).
// UPGRADED: mods -- GAMEUTIL_set_parameter_col_plane_info_filter is hookable
// Both values arrive in the FP pool (f12, f13) and the work pointer in a0.  UNRECOVERABLE:
// argument ORDER -- the PS2 EABI draws GPR and FP arguments from independent pools, so
// (float,float,ptr) and (ptr,float,float) compile to byte-identical code here.  The choice
// stands as (p1, p2, work) with the tie-breaker being the call sites, which all already spell it
// that way; one call log independently records this entry as 0x40109758.  The float TYPES are not a choice -- swc1 fixes them.
inline void GAMEUTIL_set_parameter_col_plane_info_filter(float p1, float p2, char* work) {
    AOM_MOD_HOOK(GAMEUTIL_set_parameter_col_plane_info_filter, p1, p2, work);
    ::gamecore::ColPlaneInfoFilter* const filter = reinterpret_cast<::gamecore::ColPlaneInfoFilter*>(work);
    filter->updateDistance = p1;
    filter->eraseTime = p2;
}

// Exact port of GAMEUTIL_is_inside (PREVIEW MANAGER 0x40207738)
// UPGRADED: mods -- GAMEUTIL_is_inside is hookable
// UNRECOVERABLE: the SOURCE-LEVEL ARGUMENT ORDER. PS2 EABI draws GPR and FP arguments from
//   independent pools, so (cfg, posA, posB) in a0/a1/a2 and (rA, rB) in f12/f13 compile
//   identically no matter how the five are interleaved in the C declaration. CHOICE, labelled
//   as a choice: the three pointers first, then the two radii. Tie-breaker -- there is no call
//   site anywhere in src/ to be consistent with, and this is the order the sibling
//   GAMEUTIL_* predicates in this file use.
inline std::int32_t GAMEUTIL_is_inside(const std::uint8_t* cfg, const float* posA, const float* posB, float radiusA,
                                       float radiusB) {
    AOM_MOD_HOOK(GAMEUTIL_is_inside, cfg, posA, posB, radiusA, radiusB);
    const float rSum = radiusA + radiusB;  // 4005773c add.s
    const float rSumSq = rSum * rSum;      // 40057768 mul.s

    float a[4];
    float b[4];
    // cfg is the InsideCheckMethod GAMEUTIL_set_inside_check_method fills.
    const InsideCheckMethod* const method = reinterpret_cast<const InsideCheckMethod*>(cfg);
    if (method->type != 0) {                              // 4005776c/70
        const float* axis = method->refQuat;              // 40057754
        ::kernel::iosGetExceptAxisVector(a, posA, axis);  // 40057778
        ::kernel::iosGetExceptAxisVector(b, posB, axis);  // 4005778c
    } else {
        a[0] = posA[0];
        a[1] = posA[1];
        a[2] = posA[2];
        a[3] = posA[3];  // 400577a0/ac lq/sq
        b[0] = posB[0];
        b[1] = posB[1];
        b[2] = posB[2];
        b[3] = posB[3];  // 400577a8/b0 lq/sq
    }

    const float dx = a[0] - b[0];  // 400577bc vsub.xyzw
    const float dy = a[1] - b[1];
    const float dz = a[2] - b[2];
    const float distSq = dx * dx + dy * dy + dz * dz;  // 400577c0/c4/c8
    return (distSq <= rSumSq) ? 1 : 0;                 // 400577d4/d8/dc/e0
}
