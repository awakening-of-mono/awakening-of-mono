#include "character_class_struct.h"
#include "../motion/motion_ik_struct.h"
int32_t GetMotionVersion(uint32_t* refAddr);

// Exact port of GetCharacterClass (RETAIL MANAGER 0x40245E38)
// `lbu a0,8(v0)` has no null test: a 0 handle reads page 0 and returns 0.
// UPGRADED: mods -- GetCharacterClass is hookable
::manager::CharacterClass* GetCharacterClass(std::uint8_t* obj) {
    AOM_MOD_HOOK(GetCharacterClass, obj);
    std::uint8_t* const o = ::kernel::ps2mem::ps2ptr<std::uint8_t>(reinterpret_cast<std::uintptr_t>(obj));
    const std::uint8_t type = reinterpret_cast<const ::kernel::IsysObj*>(o)->type;
    if (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj)
        return &reinterpret_cast<::manager::ScriptCharObj*>(o)->scriptCharacter20.character70;
    return nullptr;
}

// Exact port of GetCharacterClassInitParamNbNodes (RETAIL MANAGER 0x40246020)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40241BC8 -- the init-param pointer is at +0x84 (preview +0x8C)
// UPGRADED: mods -- GetCharacterClassInitParamNbNodes is hookable
inline int32_t GetCharacterClassInitParamNbNodes(const ::manager::CharacterObjDef* def) {
    AOM_MOD_HOOK(GetCharacterClassInitParamNbNodes, def);
    using ::kernel::ps2mem::ps2ptr;
    if (def->charClassRec != 0) {
        const int32_t skeleton =
            ps2ptr<const ::manager::CharClassRecord>(static_cast<uint32_t>(def->charClassRec))->skeleton;
        return ps2ptr<const ::manager::SkeletonRec>(static_cast<uint32_t>(skeleton))->nodeCount;
    }
    return def->layout.nodeCount;
}

// Exact port of GetCharacterClassControlFrontDirection (RETAIL MANAGER 0x40246210)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40241DB8 -- character class offsets
// UPGRADED: mods -- GetCharacterClassControlFrontDirection is hookable
//   The quaternion is at cc+0x460 (retail moved it to 0x470).  Front = (2(xz-yw), 2(yz+xw),
//   1-2(x^2+y^2), 0): 0x40241DE0 `vsubbc.x.y vf6,vf8,vf8` subtracts yw, 0x40241DDC adds xw.
inline void GetCharacterClassControlFrontDirection(float* outDir, const ::manager::CharacterClass* cc) {
    AOM_MOD_HOOK(GetCharacterClassControlFrontDirection, outDir, cc);
    if (!outDir || !cc)
        return;
    const float* q = &cc->rootQuaternion[0];
    float qi = q[0], qj = q[1], qk = q[2], qs = q[3];
    outDir[0] = 2.0f * (qk * qi - qs * qj);
    outDir[1] = 2.0f * (qj * qk + qi * qs);
    outDir[2] = ((0.0f - qi * qi) - qj * qj) * 2.0f + 1.0f;
    outDir[3] = 0.0f;
}

// Exact port of GetCharacterClassIKNodeBooleanInfo (RETAIL MANAGER 0x402463E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40241F88 -- character class offsets
// UPGRADED: mods -- GetCharacterClassIKNodeBooleanInfo is hookable
inline int32_t GetCharacterClassIKNodeBooleanInfo(uint8_t* outInfo, const ::manager::CharacterClass* charClass,
                                                  int32_t nodeIndex) {
    AOM_MOD_HOOK(GetCharacterClassIKNodeBooleanInfo, outInfo, charClass, nodeIndex);
    // Initialize output to zeros
    outInfo[0] = 0;
    outInfo[1] = 0;
    outInfo[2] = 0;

    // Get motion resource from charClass+448 (0x1c0)
    int32_t motionResPtr = static_cast<const int32_t>(charClass->animation.curAnimation.addr);
    // Get skeleton pointer from charClass+852 (0x354)
    int32_t skeletonPtr = charClass->skeleton;

    // Check if motion resource exists (motionResPtr+80 if non-zero)
    int32_t motionData = 0;
    if (motionResPtr != 0) {
        motionData = motionResPtr + 80;
    }
    if (motionData == 0)
        return -1;

    // Check if skeleton has valid version (40091fd4 lw v0,0(a1) ; 40091fd8 blezl)
    int32_t skelVersion = *::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<std::uint32_t>(skeletonPtr));
    if (skelVersion <= 0)
        return -1;

    const int32_t version = GetMotionVersion(reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(motionData)));
    if (version < 5)
        return -1;

    // Get physical node ID (40092000 jal 0x40234bf0, a0 = motionData (s0), a1 = nodeIndex (s3);
    // 40092018 `bltz v1` -> -1).
    const int32_t physicalId = GetMotionOptionNodePhysicalId(
        reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(motionData))),
        static_cast<uint64_t>(static_cast<uint32_t>(nodeIndex)));
    if (physicalId < 0)
        return -1;

    // Get frame times from charClass+456 (0x1c8) and +460 (0x1cc)
    float frameStart = charClass->animation.animationFrame;
    float frameEnd = charClass->animation.pastAnimationFrame;

    // Get boolean info at frame. The body is GetMotionOptionNodeBooleanInfoFloatFrame (0x402348e8); no definition of the
    // descriptive spelling exists anywhere. Argument order here was already correct —
    // a0=outInfo, a1=motionData, a2=physicalId, f12=frameStart, f13=frameEnd.
    GetMotionOptionNodeBooleanInfoFloatFrame(outInfo, motionData, physicalId, frameStart, frameEnd);
    return 0;
}

// Exact port of GetCharacterClassMotionBaseQ (RETAIL MANAGER 0x40248318)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40243B38 -- character class offsets
// UPGRADED: mods -- GetCharacterClassMotionBaseQ is hookable
inline void GetCharacterClassMotionBaseQ(float* outQuat, const ::manager::CharacterClass* cc, int32_t nodeData) {
    AOM_MOD_HOOK(GetCharacterClassMotionBaseQ, outQuat, cc, nodeData);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t motData = static_cast<const uint32_t>(cc->skeleton);
    const uint32_t nodeIdx = static_cast<const uint32_t>(cc->baseNode);
    const uint32_t quatBuf = cc->layout.nodeQuats.addr;  // 40243b60 lw a2,340(s1)
    vec4f q1;
    if (motData == 0 ||
        ps2ptr<::manager::SkeletonNode>(ps2ptr<::manager::SkeletonRec>(motData)->nodes + (nodeIdx << 6))->parent ==
            -1) {
        q1 = load(ps2ptr<uint8_t>(quatBuf + (nodeIdx << 4)));  // 40243b80/88
    } else {
        alignas(16) float tmp[4];
        GetMotionNodeBaseQuaternion(tmp, ps2ptr<const uint8_t>(motData), ps2ptr<const float>(quatBuf),
                                    static_cast<int32_t>(nodeIdx));
        q1 = load(tmp);
    }
    const vec4f q2 = load(cc->baseNodeDiffQuat);
    store(outQuat, quat_mul(q2, q1));  // 0x40243bc0: vf12 = cc+0x370, vf11 = node quaternion
}
