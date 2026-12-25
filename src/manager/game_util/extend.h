#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../geometry/script_obj_def_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
// Exact port of GAMEUTIL_get_node_quaternion_posi_by_id_extend (RETAIL MANAGER 0x402044E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40204448 -- the character class quaternion is at +0x470
// UPGRADED: mods -- GAMEUTIL_get_node_quaternion_posi_by_id_extend is hookable
inline int32_t GAMEUTIL_get_node_quaternion_posi_by_id_extend(float* outQuat, float* outPos, int32_t obj,
                                                              int64_t nodeId, int64_t toolCoord, int64_t param6) {
    AOM_MOD_HOOK(GAMEUTIL_get_node_quaternion_posi_by_id_extend, outQuat, outPos, obj, nodeId, toolCoord, param6);
    if (obj == 0)
        return 0;

    if (static_cast<uint64_t>(nodeId) == 0xFFFFFFFFFFFFFFFFULL) {
        ::manager::CharacterClass* charClass =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        if (charClass != 0) {
            std::memcpy(outQuat, charClass->rootQuaternion, 16);
        } else {
            // No character class: LayoutClass+0x13C is a POINTER to the quaternion vec4
            ::manager::LayoutClass* layoutClass =
                GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
            const float* quatPtr = ::kernel::ps2mem::ps2ptr<const float>(layoutClass->quatPtr.addr);
            std::memcpy(outQuat, quatPtr, 16);
        }
        // Position from LayoutClass+0x134 (pointer to position vec4) -- an UNCONDITIONAL second
        // GetLayoutClass call at 0x400544B4, on both arms above.
        ::manager::LayoutClass* layoutClass =
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        const float* posPtr = ::kernel::ps2mem::ps2ptr<const float>(layoutClass->posPtr.addr);
        std::memcpy(outPos, posPtr, 16);
        return 1;
    }

    // Normal node: get motion node quaternion and position by bone ID
    if (nodeId > 0 && (static_cast<uint64_t>(nodeId) & ::manager::kMotionOptionNode) != 0) {
        if (param6 == 1) {
            GetMotionNodeQuaternionPosToolCoord(outQuat, outPos, obj, static_cast<int32_t>(nodeId), 1);
        } else {
            GetMotionNodeQuaternionPos(outQuat, outPos, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj)),
                                       static_cast<int32_t>(nodeId), 1);
        }
        return 1;
    }
    if (toolCoord == 1) {
        GetMotionNodeQuaternionPosToolCoord(outQuat, outPos, obj, static_cast<int32_t>(nodeId), 1);
    } else {
        GetMotionNodeQuaternionPos(outQuat, outPos, reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(obj)),
                                   static_cast<int32_t>(nodeId), 1);
    }
    return 1;
}

extern int DldSysUndefSymbol;

// Exact port of GAMEUTIL_get_segment_num_and_data (PREVIEW MANAGER 0x40203CB0):
// UPGRADED: mods -- GAMEUTIL_get_segment_num_and_data is hookable
inline int32_t GAMEUTIL_get_segment_num_and_data(int64_t numOutAddr, const uint32_t* segRef) {
    AOM_MOD_HOOK(GAMEUTIL_get_segment_num_and_data, numOutAddr, segRef);
    const uint8_t* const ref = reinterpret_cast<const uint8_t*>(segRef);

    if (numOutAddr != 0) {                                            // 40053cb0 beq a0,zero
        const uint32_t lowA = *segRef & ::kernel::ps2mem::kBackRefOffsetMask;  // 40053cb8 / 40053cc0
        int32_t recordA = 0;                                          // 40053cd8 daddu a2,zero,zero
        if (lowA != 0) {                                              // 40053cc4 beq v1,zero
            recordA = *reinterpret_cast<const int32_t*>(ref - lowA);  // 40053cc8 subu / 40053cd0 lw
        }
        int32_t segNum = 0;                                             // 40053cec / 40053cf8
        if (recordA != 0 && recordA != ::manager::DldSysUndefSymbol) {  // 40053cdc beq / 40053ce8 beql
            segNum = static_cast<int32_t>(
                ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(recordA))
                    ->count);  // 40053cf4 lw v0,12
        }
        *reinterpret_cast<int32_t*>(static_cast<uintptr_t>(numOutAddr)) = segNum;  // 40053cfc sw
    }

    const uint32_t lowB = *segRef & ::kernel::ps2mem::kBackRefOffsetMask;  // 40053d00 / 40053d0c
    int32_t recordB = 0;                                          // 40053d20 daddu a1,zero,zero
    if (lowB != 0) {                                              // 40053d10 beq v0,zero
        recordB = *reinterpret_cast<const int32_t*>(ref - lowB);  // 40053d14 subu / 40053d1c lw
    }
    if (recordB == 0 || recordB == ::manager::DldSysUndefSymbol) {  // 40053d24 beq / 40053d34 beq
        return 0;                                                   // 40053d48 jr ra / 40053d4c
    }
    return static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<std::uint32_t>(recordB))
            ->dataAdrs);  // 40053d40 lw v0,16(a1)
}

// and one float.  UNRECOVERABLE: their relative C order (PS2 EABI draws GPR and FP arguments
// from independent pools); CHOICE, kept from the old declaration so both call sites stay
// consistent — pointers first in register order, then the float.
extern int32_t GAMEUTIL_get_rot_dir_for_near_to_aim_yaw_dir(float* outDir, const float* currentDir, const float* aimDir,
                                                            float yaw);

// Exact port of GAMEUTIL_get_rot_dir_for_near_to_aim_pitch_dir (PREVIEW MANAGER 0x40207230)
// UPGRADED: mods -- GAMEUTIL_get_rot_dir_for_near_to_aim_pitch_dir is hookable
// UNRECOVERABLE: PS2 EABI draws GPR and FP arguments from independent pools, so the relative
// order of the four integer slots (a0..a3) and the three float slots (f12..f14) in the C
// signature is not decidable from the binary — this code is byte-identical for any interleaving.
// CHOICE: integers first, then floats, in register order, matching the yaw twin declared above
// (0, stack1, stack2, f12, f13, f14).  Tie-breaker: there are no call sites to keep consistent
// (the previous 7-argument shape bound nothing), so the twin's convention wins.
inline int32_t GAMEUTIL_get_rot_dir_for_near_to_aim_pitch_dir(float* outDir, const float* currentDir,
                                                              const float* aimDir, int32_t clampCheck, float pitch,
                                                              float maxPitch, float minPitch) {
    AOM_MOD_HOOK(GAMEUTIL_get_rot_dir_for_near_to_aim_pitch_dir, outDir, currentDir, aimDir, clampCheck, pitch,
                 maxPitch, minPitch);
    // sp+0x00 and sp+0x10 — the two flattened directions handed to the yaw solver.
    alignas(16) float curFlat[4] = {currentDir[1], 0.0f, currentDir[2], 0.0f};
    alignas(16) float aimFlat[4] = {aimDir[1], 0.0f, aimDir[2], 0.0f};

    // 400572CC — f12 is the zeroed sp+0x24 word, NOT the incoming pitch (which is parked in f22).
    const int32_t rotDir = GAMEUTIL_get_rot_dir_for_near_to_aim_yaw_dir(nullptr, curFlat, aimFlat, 0.0f);

    // 400572D4 — no output vector: report the direction and do no rotation.
    if (outDir == nullptr)
        return rotDir;

    // 400572DC/E4/EC — already aimed: pass the current direction through untouched.
    if (rotDir == 0) {
        std::memcpy(outDir, currentDir, 16);
        return rotDir;
    }

    // 400572F0 — the branch-likely's nullified delay slot is the ONLY difference between the
    // two arms: rotDir == 1 keeps +pitch, anything else takes the negated f12.
    const float rotPitch = (rotDir == 1) ? pitch : -pitch;
    GAMEUTIL_act_pitch_rot(rotPitch, maxPitch, minPitch, outDir, currentDir, clampCheck);
    return rotDir;
}

// Exact port of GAMEUTIL_get_move_radi_from_yaw1_to_yaw2_extend (RETAIL MANAGER 0x40202000)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40201EF8 -- the arc-overflow test uses PI 0x40490FDA and 2*PI 0x40C90FDA
// UPGRADED: mods -- GAMEUTIL_get_move_radi_from_yaw1_to_yaw2_extend is hookable
inline float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2_extend(float yaw1, float yaw2, float extend, int* outFlag,
                                                             int extendMode) {
    AOM_MOD_HOOK(GAMEUTIL_get_move_radi_from_yaw1_to_yaw2_extend, yaw1, yaw2, extend, outFlag, extendMode);
    bool stackFlag = true;  // mem[sp+0], sw v0(=1) @0x40051f50

    // --- base signed move-radian (yaw1 -> yaw2) ---
    float diff = yaw2 - yaw1;  // f2 = f23 - f21
    float absDiff = (diff < 0.0f) ? -diff : diff;
    bool positive = !(yaw2 < yaw1);       // v0 = (yaw1 <= yaw2)
    if (3.1415925f < absDiff) {           // c.olt.s f0(=PI),f1 @0x40051f74
        positive = !positive;             // sltiu v0,v0,1
        absDiff = 6.28318501f - absDiff;  // sub.s f1,f0(=2*PI),f1
    }
    float result = positive ? absDiff : -absDiff;  // f22 @0x40051f98/f9c

    if (extendMode == 1) {    // bne a1,1 @0x40051fa4
        bool arcFlag = true;  // addiu s1,zero,1 @0x40051fbc

        // wrapped angular distance between yaw1 and yaw2 (f20)
        float d12 = (diff < 0.0f) ? -diff : diff;
        if (3.1415925f < d12) {       // c.olt.s f25(=PI),f1 @0x40051fd0
            d12 = 6.28318501f - d12;  // sub.s f1,f0(=2*PI),f1
        }

        // jal 0x40205840 : is 'extend' inside the [yaw1,yaw2] arc?
        if (!GAMEUTIL_is_between_yaw_and_yaw(extend, yaw1, yaw2)) {  // bne v0,0 @0x40051ffc
            // wrapped angular distance yaw1 -> extend (f12)
            float dExt1 = extend - yaw1;              // sub.s f12,f24,f21 @0x40052004
            dExt1 = (dExt1 < 0.0f) ? -dExt1 : dExt1;  // BC1TL abs @0x4005200c
            if (3.1415925f < dExt1) {                 // c.olt.s f25(=PI),f12 @0x40052014
                dExt1 = 6.28318501f - dExt1;          // sub.s f12,f0(=2*PI),f12
            }
            // wrapped angular distance yaw2 -> extend (f13)
            float dExt2 = extend - yaw2;              // sub.s f13,f24,f23 @0x4005201c
            dExt2 = (dExt2 < 0.0f) ? -dExt2 : dExt2;  // BC1TL abs @0x40052034
            if (3.1415925f < dExt2) {                 // c.olt.s f25(=PI),f13 @0x4005203c
                dExt2 = 6.28318501f - dExt2;          // sub.s f13,f0(=2*PI),f13
            }
            float minExt = (dExt2 < dExt1) ? dExt2 : dExt1;  // BC1TL min @0x4005205c

            if (3.1415925f < d12 + minExt) {  // c.olt.s f25(=PI),f0
                arcFlag = false;
                d12 = 6.28318501f - d12;
            }
        }

        stackFlag = arcFlag;  // BNEL sw s1,0(sp) @0x40052094 (sp!=0)
        if (!stackFlag) {     // bne v0,0 @0x400520a0
            // BC1FL @0x400520b0 : result = (result < 0) ? d12 : -d12
            result = (result < 0.0f) ? d12 : -d12;
        }
    }

    if (outFlag != nullptr) {  // beq s0,zero @0x400520bc
        *outFlag = stackFlag;  // sw v0,0(s0)
    }
    return result;  // mov.s f0,f22
}

// Exact port of GAMEUTIL_is_pitch_dir_inside_of_region (RETAIL MANAGER 0x40206EB8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40206E28 -- the 85-degree pitch limit is 0x3FBDE44E, not 0x3FBDE44C
// UPGRADED: mods -- GAMEUTIL_is_pitch_dir_inside_of_region is hookable
inline int32_t GAMEUTIL_is_pitch_dir_inside_of_region(float pitch_angle, uint8_t* out_vec1, uint8_t* out_vec2,
                                                      const uint8_t* ref_dir_ptr, const uint8_t* axis_ptr) {
    AOM_MOD_HOOK(GAMEUTIL_is_pitch_dir_inside_of_region, pitch_angle, out_vec1, out_vec2, ref_dir_ptr, axis_ptr);
    using namespace vu0;

    constexpr float HALF = 0.5f;                  // 0x3f000000
    constexpr float PITCH_MAX = 0x1.7bc89cp+0f;   // 0x3FBDE44E -> f13 = maxPitch
    constexpr float PITCH_MIN = -0x1.7bc89cp+0f;  // 0xBFBDE44E -> f14 = minPitch

    const float half_angle = pitch_angle * HALF;  // 40056e38 mul.s f20,f12,f0

    // The two cone edges: in2 pitched by +half and -half. clampCheck (a2) = 0 at both sites.
    alignas(16) float rot1[4];  // sp+0x00
    alignas(16) float rot2[4];  // sp+0x10
    const float* in2 = reinterpret_cast<const float*>(axis_ptr);
    GAMEUTIL_act_pitch_rot(half_angle, PITCH_MAX, PITCH_MIN, rot1, in2, 0);   // 40056e94
    GAMEUTIL_act_pitch_rot(-half_angle, PITCH_MAX, PITCH_MIN, rot2, in2, 0);  // 40056eb0

    if (out_vec1)
        store(out_vec1, load(rot1));  // 40056eb8/40056ec0  lq sp+0x00 -> sq 0(s1)
    if (out_vec2)
        store(out_vec2, load(rot2));  // 40056ec4/40056ed0  lq sp+0x10 -> sq 0(s2)

    // Repack each direction's (y,z) into the x/z lanes: {v.y, 0, v.z, 0}.
    const float* in1 = reinterpret_cast<const float*>(ref_dir_ptr);
    const vec4f A = {in1[1], 0.0f, in1[2], 0.0f};    // sp+0x20  from in1
    const vec4f B = {rot1[1], 0.0f, rot1[2], 0.0f};  // sp+0x30  from rot1
    const vec4f C = {rot2[1], 0.0f, rot2[2], 0.0f};  // sp+0x40  from rot2

    // vopmula.xyz ACC,vf5,vf6 ; vopmsub.xyz vf7,vf6,vf5 ; vsub.w vf7,vf7,vf7 == cross3(vf5, vf6).
    const vec4f cross1 = cross3(B, A);  // 40056f5c -> sp+0x60 : rot1 x in1
    const vec4f cross2 = cross3(B, C);  // 40056f78 -> sp+0x70 : rot1 x rot2

    // Both sign tests read the .Y lane (lwc1 at sp+100 / +116 / +132, i.e. each quad's base + 4).
    if (!(0.0f < cross1.y * cross2.y))
        return 0;  // 40056fa0 c.olt.s f2,f0 ; bc1f

    const vec4f cross3v = cross3(A, C);  // 40056fac -> sp+0x80 : in1 x rot2

    return (0.0f < cross2.y * cross3v.y) ? 1 : 0;  // 40056fd0 c.olt.s f2,f0 ; bc1t
}

// Exact port of GAMEUTIL_get_local_directionX (RETAIL MANAGER 0x40203FB8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40203EB8 -- character class offsets
// UPGRADED: mods -- GAMEUTIL_get_local_directionX is hookable
inline void GAMEUTIL_get_local_directionX(float* outDir, int32_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_get_local_directionX, outDir, obj);
    // Get quaternion pointer via type dispatch
    const float* quat = nullptr;
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (charClass) {
        // Character object: quaternion at +1120 (0x460)
        quat = &charClass->rootQuaternion[0];
    } else {
        // Layout object: quaternion pointer at +316 (0x13C)
        ::manager::LayoutClass* layoutClass =
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        if (layoutClass) {
            int32_t* quatPtr = reinterpret_cast<int32_t*>(&layoutClass->quatPtr);
            quat = reinterpret_cast<const float*>(static_cast<uintptr_t>(*quatPtr));
        }
    }

    if (!quat) {
        // Host equivalent, proof above: q=(0,0,0,0) through the row below is (1,0,0,0).
        outDir[0] = 1.0f;
        outDir[1] = 0.0f;
        outDir[2] = 0.0f;
        outDir[3] = 0.0f;
        return;
    }

    // Extract quaternion components (SotC uses I,J,K,S order = x,y,z,w)
    const float qx = quat[0], qy = quat[1], qz = quat[2], qw = quat[3];

    // vf5 lanes used: y², z².  vf7 lanes used: .x = yx, .z = wz.  vf8: .z = xz, .w = yw.
    const float sy = qy * qy;  // vf5.y
    const float sz = qz * qz;  // vf5.z
    const float yx = qy * qx;  // vf7.x
    const float wz = qw * qz;  // vf7.z
    const float xz = qz * qx;  // vf8.z  (vmr32 twice: lane z of (z,w,x,y) * lane z of q)
    const float yw = qy * qw;  // vf8.w

    // ROW 0 of R.  Association kept as the VU0 writes it (subtract, subtract, ×2, +1).
    outDir[1] = (yx - wz) * 2.0f;                  // 40053f14 vsubbc.x.z / f18 vaddbc.y.x
    outDir[0] = ((0.0f - sy) - sz) * 2.0f + 1.0f;  // 40053f1c/f20 vsubbc.x.{y,z}, f34, f38
    outDir[2] = (xz + yw) * 2.0f;                  // 40053f24 vaddbc.z.w vf6,vf8,vf8
    outDir[3] = 0.0f;                              // 40053f2c vsub.w vf6,vf0,vf0 (w := 1-1)
}

// Exact port of GAMEUTIL_get_local_directionY (RETAIL MANAGER 0x40204058)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40203F58 -- character class offsets
// UPGRADED: mods -- GAMEUTIL_get_local_directionY is hookable
inline void GAMEUTIL_get_local_directionY(float* outDir, int32_t obj) {
    AOM_MOD_HOOK(GAMEUTIL_get_local_directionY, outDir, obj);
    const float* quat = nullptr;
    ::manager::CharacterClass* charClass =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (charClass) {
        quat = &charClass->rootQuaternion[0];
    } else {
        ::manager::LayoutClass* layoutClass =
            GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        if (layoutClass) {
            int32_t* quatPtr = reinterpret_cast<int32_t*>(&layoutClass->quatPtr);
            quat = reinterpret_cast<const float*>(static_cast<uintptr_t>(*quatPtr));
        }
    }

    if (!quat) {
        // Host equivalent, proof in the block comment above: q=(0,0,0,0) -> (0,1,0,0).
        outDir[0] = 0.0f;
        outDir[1] = 1.0f;
        outDir[2] = 0.0f;
        outDir[3] = 0.0f;
        return;
    }

    const float qx = quat[0], qy = quat[1], qz = quat[2], qw = quat[3];

    const float sx = qx * qx;  // vf5.x
    const float sz = qz * qz;  // vf5.z
    const float yx = qy * qx;  // vf7.x
    const float zy = qz * qy;  // vf7.y
    const float wz = qw * qz;  // vf7.z
    const float xw = qx * qw;  // vf7.w

    outDir[2] = (zy - xw) * 2.0f;                  // 40053fac/fb0
    outDir[1] = ((0.0f - sx) - sz) * 2.0f + 1.0f;  // 40053fb4/fb8 + fc8 + fcc
    outDir[0] = (yx + wz) * 2.0f;                  // 40053fbc
    outDir[3] = 0.0f;                              // 40053fc0 vsub.w vf6,vf0,vf0
}

// Exact port of GAMEUTIL_get_direction_by_yaw_pitch (PREVIEW MANAGER 0x402061E0):
// UPGRADED: mods -- GAMEUTIL_get_direction_by_yaw_pitch is hookable
// UNRECOVERABLE: the POSITION of the out-pointer among the three parameters.  0x400561E0 reads
// one GPR argument (a0, 400561e8 `daddu s1,a0,zero`) and two FP arguments (f12 -> iosRotMatrixY,
// f13 -> 40056200 `mov.s f20,f13`), and PS2 EABI draws the two pools INDEPENDENTLY -- so
// (out, yaw, pitch) and (yaw, pitch, out) compile to byte-identical PS2 code and the
// disassembly cannot decide between them.  CHOSEN: out FIRST.  Tie-breaker: every one of the
// other call sites in this tree already spells it that way, and the x64 pools are NOT
// independent, so the choice has to be the same at every site.  Same reasoning, same
// disposition as the GetCollisionDBRegion note in
// camera/camera_collision/warp_collision_update.h.
inline void GAMEUTIL_get_direction_by_yaw_pitch(vu0::vec4f* out, float yaw, float pitch) {
    AOM_MOD_HOOK(GAMEUTIL_get_direction_by_yaw_pitch, out, yaw, pitch);
    using namespace vu0;

    alignas(16) kernel::Mat4 yawRot;     // sp+0x40
    kernel::iosRotMatrixY(yawRot, yaw);  // 0x400561FC
    kernel::iosApplyRotMatrix(*reinterpret_cast<kernel::Mat4*>(out), yawRot,
                              *reinterpret_cast<const kernel::Mat4*>(::ZUnitVector));  // 0x40056210

    // --- Step 3 (40056228-4005623c): axis = cross(YUnitVector, *out), w := 0.
    // vopmula.xyz ACC,vf5,vf6 ; vopmsub.xyz vf7,vf6,vf5 ; vsub.w vf7,vf7,vf7 == cross3(vf5, vf6).
    const vec4f yUnit = {0.0f, 1.0f, 0.0f, 0.0f};  // YUnitVector @0x40033050
    alignas(16) float rotationAxis[4];             // sp+0x80
    store(rotationAxis, cross3(yUnit, *out));

    // --- Step 4 (40056240-40056278): radians -> PS2 fixed-point rotation units.
    // 0x47000000 = 32768.0f ; 0x40490FDA = 3.1415925f ; cvt.w.s then sll/sra 16 = int16 truncate.
    const int32_t rot32 = static_cast<int32_t>(pitch * 32768.0f / 3.1415925f);
    const int16_t pitchFixed = static_cast<int16_t>(rot32);

    // --- Step 5 (40056274): KERNEL SetQuaternionByAxisRotateVWithNoRegularize @0x4000F9D8
    // (a0 = sp+0x90 quat, a1 = int16 angle, a2 = sp+0x80 axis).
    alignas(16) float quatBuffer[4];  // sp+0x90
    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(quatBuffer, pitchFixed, rotationAxis);

    const vec4f q = load(quatBuffer);
    const float qx = q.x, qy = q.y, qz = q.z, qw = q.w;
    const vec4f row0 = {1.0f - 2.0f * (qy * qy + qz * qz), 2.0f * (qx * qy - qz * qw), 2.0f * (qz * qx + qy * qw),
                        0.0f};
    const vec4f row1 = {2.0f * (qx * qy + qz * qw), 1.0f - 2.0f * (qx * qx + qz * qz), 2.0f * (qy * qz - qx * qw),
                        0.0f};
    const vec4f row2 = {2.0f * (qz * qx - qy * qw), 2.0f * (qy * qz + qx * qw), 1.0f - 2.0f * (qx * qx + qy * qy),
                        0.0f};

    // 0x400562FC: iosApplyRotMatrix(out, sp, out), in place; the leaf reads the vector before its sqc2.
    alignas(16) kernel::Mat4 pitchRot = {};  // sp+0x00
    std::memcpy(&pitchRot.m[0][0], &row0, sizeof(float) * 4);
    std::memcpy(&pitchRot.m[1][0], &row1, sizeof(float) * 4);
    std::memcpy(&pitchRot.m[2][0], &row2, sizeof(float) * 4);
    kernel::iosApplyRotMatrix(*reinterpret_cast<kernel::Mat4*>(out), pitchRot,
                              *reinterpret_cast<const kernel::Mat4*>(out));
}

// ==========================================
// Getter / Init / Request Functions (batch 3)
// ==========================================

extern int32_t objectManagerResourceInfo;
// Exact port of GetModelObjGroup (PREVIEW MANAGER 0x4027EF98)
// UPGRADED: mods -- GetModelObjGroup is hookable
inline int32_t* GetModelObjGroup() {
    AOM_MOD_HOOK(GetModelObjGroup);
    int32_t baseI = ::manager::objectManagerResourceInfo;
    int32_t* base = ::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(baseI));
    return base + 1;  // addiu v0,v0,4 — int32_t* + 1 == +4 bytes
}

// --- Boss death effect ---

// --- Reflection system ---

// --- Skeleton segment system ---

// --- Debug animation segment display ---

// --- Fade system ---

// --- Debug printing ---

// --- Light management ---

// --- Collision attribute queries ---

// ============================================================================
// FUN_402X Unnamed Helper Functions
// ============================================================================

// Identified as: normalizeAngle (wrap to [-PI, PI])
// Exact port of normalizeAngle (PREVIEW MANAGER 0x40207880)
// Name invented: not in the binary
// UPGRADED: mods -- normalizeAngle is hookable
//   Normalizes an angle to the range [-PI, PI].
//   If angle is outside [-PI, PI], uses fmod to reduce then adjusts.
inline float normalizeAngle(float angle) {
    AOM_MOD_HOOK(normalizeAngle, angle);
    if ((3.1415925f < angle) || (angle < -3.1415925f)) {
        // Reduce via integer division: angle - (int)(angle / TWO_PI) * TWO_PI
        angle = angle - static_cast<float>(static_cast<int>(angle / 6.283185f)) * 6.283185f;
        if (3.1415925f < angle) {
            angle = angle - 6.283185f;
        } else if (angle < -3.1415925f) {
            angle = angle + 6.283185f;
        }
    }
    return angle;
}

// Exact port of clampToOneIfNearZero (PREVIEW MANAGER 0x40207920)
// Name invented: not in the binary
// UPGRADED: mods -- clampToOneIfNearZero is hookable
inline float clampToOneIfNearZero(float value) {
    AOM_MOD_HOOK(clampToOneIfNearZero, value);
    bool nearZero;
    if (value < 0.0f) {
        nearZero = (-value <= 0.0001f);
    } else {
        nearZero = (value <= 0.0001f);
    }
    return nearZero ? 1.0f : value;
}

// Exact port of selectByNearZeroCheck (PREVIEW MANAGER 0x40207980)
// Name invented: not in the binary
// UPGRADED: mods -- selectByNearZeroCheck is hookable
inline float selectByNearZeroCheck(float valueIfNonZero, float valueIfNearZero, float test) {
    AOM_MOD_HOOK(selectByNearZeroCheck, valueIfNonZero, valueIfNearZero, test);
    bool nearZero;
    if (test < 0.0f) {
        nearZero = (-test <= 0.0001f);
    } else {
        nearZero = (test <= 0.0001f);
    }
    return nearZero ? valueIfNearZero : valueIfNonZero;
}

// Exact port of GAMEUTIL_get_move_radi_from_yaw1_to_yaw2 (PREVIEW MANAGER 0x402057D0):
// UPGRADED: mods -- GAMEUTIL_get_move_radi_from_yaw1_to_yaw2 is hookable
inline float GAMEUTIL_get_move_radi_from_yaw1_to_yaw2(float yaw1, float yaw2) {
    AOM_MOD_HOOK(GAMEUTIL_get_move_radi_from_yaw1_to_yaw2, yaw1, yaw2);
    float diff = yaw2 - yaw1;
    if (diff < 0.0f) {
        diff = -diff;
    }
    bool positive = (yaw1 <= yaw2);
    if (3.1415925f < diff) {
        positive = !positive;
        diff = 6.283185f - diff;
    }
    if (!positive) {
        diff = -diff;
    }
    return diff;
}

// Exact port of GAMEUTIL_inc_or_dec_for_near_to_aim_yaw (PREVIEW MANAGER 0x40202480):
// UPGRADED: mods -- GAMEUTIL_inc_or_dec_for_near_to_aim_yaw is hookable
inline int32_t GAMEUTIL_inc_or_dec_for_near_to_aim_yaw(float currentYaw, float speed, float targetYaw, float* outYaw) {
    AOM_MOD_HOOK(GAMEUTIL_inc_or_dec_for_near_to_aim_yaw, currentYaw, speed, targetYaw, outYaw);
    int32_t result = 0;
    if (currentYaw != targetYaw) {
        // Get actual speed (clamp to 1 if near zero)
        float actualSpeed = clampToOneIfNearZero(speed);

        // Check if actualSpeed is near zero
        bool speedNearZero;
        if (actualSpeed < 0.0f) {
            speedNearZero = (-actualSpeed <= 0.0001f);
        } else {
            speedNearZero = (actualSpeed <= 0.0001f);
        }

        // Calculate positive increment direction
        float negSpeed = -actualSpeed;
        float posYaw = currentYaw;
        if (!speedNearZero) {
            posYaw = normalizeAngle(currentYaw + actualSpeed);
        }

        // Check if negSpeed is near zero
        bool negSpeedNearZero;
        if (negSpeed < 0.0f) {
            negSpeedNearZero = (actualSpeed <= 0.0001f);
        } else {
            negSpeedNearZero = (negSpeed <= 0.0001f);
        }

        // Calculate negative increment direction
        float negYaw = currentYaw;
        if (!negSpeedNearZero) {
            negYaw = normalizeAngle(currentYaw + negSpeed);
        }

        // Calculate distances to target
        float posDist = targetYaw - posYaw;
        if (posDist < 0.0f) {
            posDist = -posDist;
        }
        if (3.1415925f < posDist) {
            posDist = 6.283185f - posDist;
        }

        float negDist = targetYaw - negYaw;
        if (negDist < 0.0f) {
            negDist = -negDist;
        }
        if (3.1415925f < negDist) {
            negDist = 6.283185f - negDist;
        }

        // Select direction that gets closer to target
        float selectedYaw;
        if (posDist < negDist) {
            result = 1;
            selectedYaw = posYaw;
        } else {
            result = -1;
            selectedYaw = negYaw;
        }

        // Update current yaw based on speed (select if speed is non-zero)
        currentYaw = selectByNearZeroCheck(selectedYaw, currentYaw, speed);
    }

    if (outYaw != nullptr) {
        *outYaw = currentYaw;
    }
    return result;
}

// Exact port of GAMEUTIL_increase_yaw_limit_extend (PREVIEW MANAGER 0x40201b90):
// UPGRADED: mods -- GAMEUTIL_increase_yaw_limit_extend is hookable
inline float GAMEUTIL_increase_yaw_limit_extend(float currentYaw, float increment, float boundA, float boundB,
                                                uint32_t* outMoved, int32_t clipToA, int32_t clipToB,
                                                int32_t allowCross) {
    AOM_MOD_HOOK(GAMEUTIL_increase_yaw_limit_extend, currentYaw, increment, boundA, boundB, outMoved, clipToA, clipToB,
                 allowCross);
    bool moved = false;

    // Check if increment is near zero
    bool incrementNearZero;
    if (increment < 0.0f) {
        incrementNearZero = (-increment <= 0.0001f);
    } else {
        incrementNearZero = (increment <= 0.0001f);
    }

    float resultYaw = currentYaw;
    if (!incrementNearZero) {
        resultYaw = normalizeAngle(currentYaw + increment);
    }

    // Set moved flag (if increment non-zero)
    moved = !incrementNearZero;

    float finalYaw = resultYaw;

    if (moved) {
        // Check if current yaw was inside the region [boundA, boundB]
        bool wasInRange = GAMEUTIL_is_between_yaw_and_yaw(currentYaw, boundA, boundB);

        if (wasInRange) {
            // Was inside — check if we left the region
            bool nowInRange = GAMEUTIL_is_between_yaw_and_yaw(finalYaw, boundA, boundB);
            if (!nowInRange) {
                // Left the region — find which bound is closer and optionally clip
                float distA = GAMEUTIL_get_difference_yaw_and_yaw(finalYaw, boundA);
                float distB = GAMEUTIL_get_difference_yaw_and_yaw(finalYaw, boundB);

                if (distA <= distB) {
                    // Closer to bound A
                    if (clipToA == 1) {
                        finalYaw = boundA;
                    }
                } else {
                    // Closer to bound B
                    if (clipToB == 1) {
                        finalYaw = boundB;
                    }
                }
            }
        } else {
            // Was outside — find which bound is closer
            float distA = GAMEUTIL_get_difference_yaw_and_yaw(currentYaw, boundA);
            float distB = GAMEUTIL_get_difference_yaw_and_yaw(currentYaw, boundB);

            int32_t clipFlag;
            float clipBound;
            if (distA <= distB) {
                clipFlag = clipToA;
                clipBound = boundA;
            } else {
                clipFlag = clipToB;
                clipBound = boundB;
            }

            if (clipFlag == 1) {
                // Check rotation direction
                int32_t rotDir = GAMEUTIL_inc_or_dec_for_near_to_aim_yaw(currentYaw, 1.0f, clipBound, nullptr);

                // If moving away from target bound, stop
                if ((rotDir == 1 && increment < 0.0f) || (rotDir == -1 && 0.0f < increment)) {
                    moved = false;
                    finalYaw = currentYaw;
                } else if (allowCross == 1) {
                    // Allow crossing — check if we crossed the bound
                    bool crossed = GAMEUTIL_is_between_yaw_and_yaw(clipBound, currentYaw, resultYaw);
                    if (crossed) {
                        finalYaw = clipBound;
                    }
                }
            }
        }
    }

    if (outMoved != nullptr) {
        *outMoved = moved;
    }
    return finalYaw;
}

// Exact port of GetLayoutClass (PREVIEW MANAGER 0x4026F1A0)
// UPGRADED: mods -- GetLayoutClass is hookable
::manager::LayoutClass* GetLayoutClass(uint8_t* obj) {
    AOM_MOD_HOOK(GetLayoutClass, obj);
    switch (reinterpret_cast<const ::kernel::IsysObj*>(obj)->type) {
    case ::kernel::kScriptCharObj:
    case ::kernel::kScriptAnimationObj:
    case ::kernel::kScriptLwsOrientObj:
        return &reinterpret_cast<::manager::ScriptCharObj*>(obj)->scriptCharacter20.character70.layout;
    case ::kernel::kLayoutObj:
        return &reinterpret_cast<::manager::LayoutObj*>(obj)->layout20;
    case ::kernel::kScriptLayoutObj:
        return reinterpret_cast<::manager::LayoutClass*>(::kernel::ps2mem::ps2ptr<uint8_t>(
            reinterpret_cast<uintptr_t>(&::manager::GetScriptLayoutClass(obj)->layout70)));
    case ::kernel::kWindowObj:
    case ::kernel::kScriptSpriteObj:
    case ::kernel::kSWaySegment:
    case ::kernel::kIsysLetterObj:
    case ::kernel::kAnimationDefObj:
    case ::kernel::kAmbientLightObj:
    case ::kernel::kSubLinkObj:
        return nullptr;
    case ::kernel::kSCameraObj:
        return get_camera_obj_layout_class(dynamic_cast_to_camera_obj(obj));
    case ::kernel::kLightObj:
        return GetLightClass(obj);
    default:
        return nullptr;
    }
}

void SetLayoutClassRootQuaternion(uint8_t* layoutClass, const float* quat);
// Exact port of setRootQuaternionDispatcher (PREVIEW MANAGER 0x40207800)
// Name invented: not in the binary
// UPGRADED: mods -- setRootQuaternionDispatcher is hookable
inline void setRootQuaternionDispatcher(int32_t obj, const float* quat) {
    AOM_MOD_HOOK(setRootQuaternionDispatcher, obj, quat);
    uint8_t* charClass = reinterpret_cast<uint8_t*>(
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    if (charClass != nullptr) {
        SetCharacterClassRootQuaternionWithInterpolationGeometry(charClass, quat);
        return;
    }
    uint8_t* layoutClass =
        reinterpret_cast<uint8_t*>(GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    if (layoutClass != 0) {
        SetLayoutClassRootQuaternion(layoutClass, quat);
        return;
    }
}

// Exact port of getArrayElementWithClampToLast (PREVIEW MANAGER 0x402BF4E8)
// Name invented: not in the binary
// UPGRADED: mods -- getArrayElementWithClampToLast is hookable
inline int32_t getArrayElementWithClampToLast(int64_t unused, int32_t arrayObj, int64_t unused2, int32_t index) {
    AOM_MOD_HOOK(getArrayElementWithClampToLast, unused, arrayObj, unused2, index);
    ParticleEffectLod* const obj = ::kernel::ps2mem::ps2ptr<ParticleEffectLod>(static_cast<std::uint32_t>(arrayObj));
    int32_t count = obj->effectCount;
    int32_t arrayBase = static_cast<int32_t>(obj->effects.addr);

    if (count - 1 < index) {
        // Out of bounds — clamp to last element
        return arrayBase + (count * 0x1bc) - 0x1bc;
    }
    return arrayBase + (index * 0x1bc);
}

// Exact port of checkHasExtraData (RETAIL MANAGER 0x40278998)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40270B80 -- retail setup block offsets (+0x40/+0x44/+0x48)
// UPGRADED: mods -- checkHasExtraData is hookable
inline int32_t checkHasExtraData(int32_t createParamAddr) {
    AOM_MOD_HOOK(checkHasExtraData, createParamAddr);
    ::manager::LayoutObjCreateParam* const createParam =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutObjCreateParam>(static_cast<std::uint32_t>(createParamAddr));
    bool hasExtra = true;
    if (createParam->useCameraTarget == 0) {
        hasExtra = true;
        if (createParam->cameraPlaceSegment == 0) {
            hasExtra = false;
            if (createParam->obstacleAvoidParam != 0) {
                hasExtra = true;
            }
        }
    }
    return hasExtra;
}

// Exact port of ModelDispGetWorkSize (RETAIL MANAGER 0x4021E970)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4021D390 -- material block 0x290 (+0x33)
// UPGRADED: mods -- ModelDispGetWorkSize is hookable
inline int32_t ModelDispGetWorkSize(int32_t modelData) {
    AOM_MOD_HOOK(ModelDispGetWorkSize, modelData);
    return 0x2c3;
}

// Identified as: calculateSkeletonBufferSize