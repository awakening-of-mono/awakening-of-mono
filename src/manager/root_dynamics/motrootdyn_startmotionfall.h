#include "../../kernel/math/ios_math_constants.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "charrootdyn_gp_plane_info_with_vplane.h"
#include "../character/character_class_struct.h"
#include "../motion/motion_ik_struct.h"

// Exact port of GetMotionNodePos (PREVIEW MANAGER 0x402375c0):
// UPGRADED: mods -- GetMotionNodePos is hookable
inline void GetMotionNodePos(float* outPos, int32_t nameOrId, int32_t nodeIdx, int32_t flags) {
    AOM_MOD_HOOK(GetMotionNodePos, outPos, nameOrId, nodeIdx, flags);
    float temp[4];                                              // sp scratch (400875e8)
    GetMotionNodeQuaternionPosWithFlags(temp, outPos, nullptr,  // 400875d4: a2 = 0
                                        nameOrId, nodeIdx, flags);
}

// Exact port of get_animation_designer_node_quater_motion_ik_base (PREVIEW MANAGER 0x4023A798)
// UPGRADED: mods -- get_animation_designer_node_quater_motion_ik_base is hookable
inline void get_animation_designer_node_quater_motion_ik_base(uint8_t* output, ::manager::MotionIkBase* ikBase) {
    AOM_MOD_HOOK(get_animation_designer_node_quater_motion_ik_base, output, ikBase);
    using ::kernel::ps2mem::ps2ptr;
    const ::manager::MotIkCtrlWork* obj = ps2ptr<const ::manager::MotIkCtrlWork>(ikBase->rec);  // 4023e874 lw a3,0(a1)
    const uint32_t list = obj->typeParameterRef;
    const uint32_t index = static_cast<uint32_t>(obj->nodeIndex);
    const uint32_t packed = *ps2ptr<uint32_t>(list);
    const uint32_t offset = packed & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t cls = offset != 0 ? *ps2ptr<uint32_t>(list - offset) : 0u;
    uint32_t entry = 0;
    if (cls != 0 && cls != static_cast<uint32_t>(DldSysUndefSymbol))
        entry = ps2ptr<::kernel::SheetHeader>(cls)->dataAdrs +
                ((packed >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    ps2ptr<::kernel::SheetHeader>(cls)->type->recordSize;

    // 0x4008a814 lw v0,16(v0) reads through a zero entry: page 0.
    if (ps2ptr<::manager::MotionIkTypeParameterSegment>(entry)->directQuat == 0) {
        const uint32_t src = obj->localQuats + (index << 4);
        const uint32_t dest = ps2ptr<::manager::SkeletonRec>(obj->skeleton)->nodes + (index << 6) +
                              static_cast<uint32_t>(offsetof(::manager::SkeletonNode, baseQuat));
        ::kernel::DivQuaternion(reinterpret_cast<float*>(output), ps2ptr<const float>(src), ps2ptr<const float>(dest));
        return;
    }

    std::memcpy(output, ::IdentityQuaternion, 16);
}

// Exact port of ForceAcceptMotion (RETAIL MANAGER 0x40252540)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024DC88 -- the frame step arrives in f12 (preview f13, after an unread f12); character class offsets
// UPGRADED: mods -- ForceAcceptMotion is hookable
inline int32_t ForceAcceptMotion(float dt, uint8_t* ccRaw, int32_t res) {
    AOM_MOD_HOOK(ForceAcceptMotion, dt, ccRaw, res);
    ::manager::CharacterClass* const cc = reinterpret_cast<::manager::CharacterClass*>(ccRaw);
    using ::kernel::ps2mem::ps2ptr;
    cc->animation.curAnimation.addr = res;

    int32_t ret;
    if (res == 0) {
        reinterpret_cast<uint32_t&>(cc->motInterpFrames) = 0;
        cc->animation.invMotionStretchRatio = 1.0f;
        cc->animation.motionStretchRatio = 1.0f;
        if (ps2ptr<const ::manager::CharacterClassDef>(static_cast<uint32_t>(cc->classDef))->motionBlendOutFrames ==
            0.0f)
            reinterpret_cast<uint32_t&>(cc->motionBlendOutFrames) = 0;
        ret = 0x50;
        reinterpret_cast<uint32_t&>(cc->motionChangeFade) = 0;
    } else {
        ret = res + 0x50;
        const int32_t frames = ::manager::GetMotionResourceFrames(ret);
        const float stretch = static_cast<float>(GetMotionStretchRatio(ret));
        const float len = ::vu0::ps2_fmul(dt, stretch);
        cc->animation.motionStretchRatio = stretch;
        cc->animation.invMotionStretchRatio = ::vu0::ps2_div(1.0f, stretch);
        const float framesF = static_cast<float>(frames);
        cc->motInterpFrames = (framesF <= len) ? framesF : len;
        if (ps2ptr<const ::manager::CharacterClassDef>(static_cast<uint32_t>(cc->classDef))->motionBlendOutFrames ==
            0.0f)
            cc->motionBlendOutFrames = len;
        reinterpret_cast<uint32_t&>(cc->motionChangeFade) = 0;
    }

    uint32_t recAddr = 0;
    if (res != 0) {
        const uint32_t ref = static_cast<uint32_t>(res) + 0x60u;
        const uint32_t tag = *ps2ptr<uint32_t>(ref);
        const uint32_t back = tag & ::kernel::ps2mem::kBackRefOffsetMask;
        const int32_t base = back != 0 ? *ps2ptr<int32_t>(ref - back) : 0;
        if (base != 0 && base != DldSysUndefSymbol) {
            const int32_t field8 =
                static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(base))->type.addr);
            const int32_t base16 =
                static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(base))->dataAdrs);
            const int32_t stride =
                static_cast<int32_t>(ps2ptr<::kernel::SheetType>(static_cast<uint32_t>(field8))->recordSize);
            recAddr =
                static_cast<uint32_t>(base16 + static_cast<int32_t>((tag >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                                    ::kernel::ps2mem::kBackRefIndexMask) *
                                                   stride);
        }
    }

    if (recAddr == 0) {
        *(reinterpret_cast<uint8_t*>(&cc->variablePlayback)) = 0;
    } else {
        const uint32_t* const rec = ps2ptr<uint32_t>(recAddr);
        *(reinterpret_cast<uint8_t*>(&cc->variablePlayback)) = 1;
        reinterpret_cast<uint32_t&>(cc->motionMaximumSpeed) = rec[3];
        reinterpret_cast<uint32_t&>(cc->motionMinimumSpeed) = rec[0];
        reinterpret_cast<uint32_t&>(cc->variablePlaybackAccelGradient) = rec[4];
        reinterpret_cast<uint32_t&>(cc->variablePlaybackGradient) = rec[5];
        reinterpret_cast<uint32_t&>(cc->variablePlaybackBrakeGradient) = rec[6];
        reinterpret_cast<uint32_t&>(cc->motionCurrentSpeed) = reinterpret_cast<uint32_t&>(cc->animation.motionSpeed);
        reinterpret_cast<uint32_t&>(cc->speedAtMaxThreshold) = rec[2];
        *(reinterpret_cast<uint8_t*>(&cc->speedAtMinArmed)) = 0;
        reinterpret_cast<uint32_t&>(cc->speedAtMinThreshold) = rec[1];
        *(reinterpret_cast<uint8_t*>(&cc->speedAtMaxArmed)) = 0;
    }

    cc->animation.motionSpeed = 1.0f;
    return ret;
}

inline void motrootdyn_freefallSlideCollision(int32_t obj_id, uint8_t* charClass);
int32_t GetMotionRootDirInfo(float* out, uint8_t* p1, float f12);

// Exact port of motrootdyn_startmotionfall (RETAIL MANAGER 0x402652E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40258C60 -- the slide collision moves into
// motrootdyn_freefallSlideCollision; class offsets
// UPGRADED: mods -- motrootdyn_startmotionfall is hookable
inline void motrootdyn_startmotionfall(int32_t obj_id, uint8_t* obj) {
    AOM_MOD_HOOK(motrootdyn_startmotionfall, obj_id, obj);
    ::manager::CharacterClass* const objObj = reinterpret_cast<::manager::CharacterClass*>(obj);
    using namespace vu0;

    static thread_local const std::uintptr_t s_stack = ::kernel::ps2mem::createPartition(0x20, 0x10);
    float* const dirInfo = reinterpret_cast<float*>(s_stack);
    float* const axisY = dirInfo + 4;

    motrootdyn_freefallSlideCollision(obj_id, obj);
    store(objObj->motionFallWork.velocity, load(objObj->layout.velocity));
    uint8_t* const parent = ::kernel::ps2mem::ps2ptr<uint8_t>(objObj->animation.curAnimation.addr);
    uint8_t* const rot = reinterpret_cast<uint8_t*>(&objObj->motionFallWork.rotation[0]);
    const uint8_t* const quat = ::kernel::ps2mem::ps2ptr<uint8_t>(objObj->layout.quatPtr.addr);
    if (GetMotionRootDirInfo(dirInfo, parent + 0x50, objObj->animation.animationFrame) != 0) {
        store(axisY, quat_axis_y(load(quat)));
        ::kernel::GetQuaternionByAxisDirZY(reinterpret_cast<float*>(rot), ::YUnitVector, axisY);
        store(dirInfo, vmulbc_xyz_x(load(dirInfo), vsubbc_w(VF00, VF00)));
        store(rot, quat_mul(load(dirInfo), load(rot)));
    } else {
        store(rot, load(quat));
        ::kernel::StabilizeToYRotQuaternion(reinterpret_cast<float*>(rot));
    }
}
