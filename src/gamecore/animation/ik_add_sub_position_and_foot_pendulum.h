#pragma once
#include "character_ikcolattrfilter.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/motion/motion_ik_struct.h"

namespace manager {
void GetCharacterClassOptionNodeLocalQuaternionPos(void* quatOut, void* posOut, ::manager::CharacterClass* cc,
                                                   std::int32_t idx, std::int32_t flag);
}

namespace gamecore {

// Exact port of nico_player_pendulum_FootEffector (RETAIL GAMECORE 0x40191C20):
// UPGRADED: mods -- nico_player_pendulum_FootEffector is hookable
inline void nico_player_pendulum_FootEffector(uint8_t* ikParam) {
    AOM_MOD_HOOK(nico_player_pendulum_FootEffector, ikParam);
    using namespace vu0;
    extern uint32_t gPlayerColfitBlock[];  // retail sect 11 +0x7C90
    uint8_t* const bss = reinterpret_cast<uint8_t*>(gPlayerColfitBlock);
    constexpr int kBlockBase = 0x7C90;
    uint8_t* const g7c90 = bss + (0x7C90 - kBlockBase);
    uint8_t* const g7cb0 = bss + (0x7CB0 - kBlockBase);

    uint8_t* char_ptr = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikParam)->characterObj));
    uint8_t* work_ptr1 = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikParam)->skeleton));
    uint32_t bone_idx_masked =
        (static_cast<uint32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikParam)->nodeIndex)) &
        ~::manager::kMotionOptionNode;

    // @0x40191c54 jal GetLayoutClass, a0 = s3 = char_ptr
    ::manager::LayoutClass* state = ::manager::GetLayoutClass(char_ptr);

    // Get bone matrix base from work
    const ::manager::SkeletonOptionNode* bone_matrices = ::kernel::ps2mem::ps2ptr<::manager::SkeletonOptionNode>(
        reinterpret_cast<const ::manager::SkeletonRec*>(work_ptr1)->ikNodes);
    const float* bone_dir = bone_matrices[bone_idx_masked].localOffset;

    // Load direction and character scale, multiply xyz components
    vec4f vf5 = load(bone_dir);
    vec4f vf6 = load(state->scale);  // Character scale vector
    vf5.x *= vf6.x;
    vf5.y *= vf6.y;
    vf5.z *= vf6.z;
    store(g7cb0, vf5);

    // Setup offset vector on stack with small Y offset
    vec4f offset_vec;
    std::memset(&offset_vec, 0, 16);
    float neg_offset = -0x1.333332p-3f;  // 0xbe199999 = -0.15f
    offset_vec.y = neg_offset;

    // Transform offset through parent bone matrix
    const ::kernel::Mat4* parent_matrices = reinterpret_cast<const ::kernel::Mat4*>(
        static_cast<uintptr_t>(::manager::GetLayoutClass(char_ptr)->nodeMatrices2.addr));  // @0x40191ca8
    uint32_t parent_bone = static_cast<uint32_t>(bone_matrices[bone_idx_masked].parentId);
    const ::kernel::Mat4* parent_matrix = &parent_matrices[parent_bone];

    vec4f row0 = load(parent_matrix->m[0]);
    vec4f row1 = load(parent_matrix->m[1]);
    vec4f row2 = load(parent_matrix->m[2]);
    vec4f row3 = load(parent_matrix->m[3]);
    vec4f vf10 = mat4_mul_vec4(row0, row1, row2, row3, offset_vec);

    // Add transformed offset to previous result
    vf5 = load(g7cb0);
    vf5.x += vf10.x;
    vf5.y += vf10.y;
    vf5.z += vf10.z;
    store(g7cb0, vf5);

    // Transform accumulated result through parent bone matrix again (final position)
    state = ::manager::GetLayoutClass(char_ptr);  // @0x40191d04
    parent_matrices =
        ::kernel::ps2mem::ps2ptr<const ::kernel::Mat4>(static_cast<std::uint32_t>(state->nodeMatrices2.addr));
    parent_bone = static_cast<uint32_t>(bone_matrices[bone_idx_masked].parentId);
    parent_matrix = &parent_matrices[parent_bone];

    vec4f vf8 = load(g7cb0);
    row0 = load(parent_matrix->m[0]);
    row1 = load(parent_matrix->m[1]);
    row2 = load(parent_matrix->m[2]);
    row3 = load(parent_matrix->m[3]);
    vf10 = mat4_mul_vec4(row0, row1, row2, row3, vf8);

    store(g7c90, vf10);  // Final result stored to hand buffer (0x7c90)
}

// Exact port of nico_IK_getAddSubPosition (RETAIL GAMECORE 0x4013B930)
// UPGRADED: mods -- nico_IK_getAddSubPosition is hookable
inline void nico_IK_getAddSubPosition(uint8_t* out, uint8_t* ikParam, uint8_t* matrix) {
    AOM_MOD_HOOK(nico_IK_getAddSubPosition, out, ikParam, matrix);
    using namespace vu0;

    alignas(16) uint8_t optionQuat[16];
    alignas(16) uint8_t scaledBonePos[16];

    uint8_t* const charPtr = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikParam)->characterObj));
    const float* const posBase = ::manager::GetLayoutClass(charPtr)->scale;
    const int32_t mode = reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikParam)->nodeIndex;

    if (mode > 0 && (mode & ::manager::kMotionOptionNode) != 0) {
        ::manager::CharacterClass* const charClass = ::manager::GetCharacterClass(charPtr);
        ::manager::GetCharacterClassOptionNodeLocalQuaternionPos(
            optionQuat, out, charClass, static_cast<int32_t>(mode & ~::manager::kMotionOptionNode), 0);
        return;
    }
    uint8_t* const boneTable = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(
        *reinterpret_cast<const uint32_t*>(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(
                                               reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikParam)->skeleton)) +
                                           8)));
    vec4f vf5 = load(boneTable + (static_cast<uint32_t>(mode) << 6) + 0x10);
    vf5 = vmove_xyz(vf5, vmul(vf5, load(posBase)));
    store(scaledBonePos, vf5);
    uint8_t* const quatArray = ::kernel::ps2mem::ps2ptr<uint8_t>(
        static_cast<std::uint32_t>(reinterpret_cast<const ::manager::MotIkCtrlWork*>(ikParam)->localQuats));
    const vec4f vf8 = load(matrix);
    const vec4f vf18 = vmove_w(load(scaledBonePos), VF00);
    vec4f r0, r1, r2;
    quat_matrix_rows(load(quatArray + (static_cast<uint32_t>(mode) << 4)), r0, r1, r2);
    store(out, mat4_mul_vec4(r0, r1, r2, vf18, vf8));
}

}  // namespace gamecore
