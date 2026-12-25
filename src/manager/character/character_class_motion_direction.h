#include "character_class_struct.h"
// Exact port of GetCharacterClassMotionTopDirection (RETAIL MANAGER 0x40246118)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40241CC0 -- character class offsets
// UPGRADED: mods -- GetCharacterClassMotionTopDirection is hookable
inline void GetCharacterClassMotionTopDirection(float* out, int32_t ccRaw) {
    AOM_MOD_HOOK(GetCharacterClassMotionTopDirection, out, ccRaw);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    using namespace vu0;
    // 1. Get node quaternion (same pattern as FrontDirection)
    int32_t motData = cc->skeleton;
    int32_t nodeIdx = cc->baseNode;
    vec4f q1;
    if (motData == 0 ||
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
            static_cast<std::uint32_t>(
                static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<std::uint32_t>(motData))->nodes) +
                nodeIdx * 0x40))
                ->parent == -1) {
        q1 = load(::kernel::ps2mem::ps2ptr<void>(
            static_cast<std::uint32_t>(static_cast<int32_t>(cc->layout.nodeQuats.addr) + nodeIdx * 0x10)));
    } else {
        float tmp[4];
        int32_t quatBuf = static_cast<int32_t>(cc->layout.nodeQuats.addr);
        GetMotionNodeBaseQuaternion(tmp, ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(motData)),
                                    ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(quatBuf)),
                                    nodeIdx);
        q1 = load(tmp);
    }
    // 2. Reference direction quaternion at cc+0x370
    vec4f q2 = load(cc->baseNodeDiffQuat);
    // 3. Quaternion multiply: combined = q2 * q1
    const vec4f c = quat_mul(q2, q1);  // vf12 = cc+0x370, vf11 = node quaternion
    store(out, quat_axis_y(c));        // 0x40241D64..0x40241D94
}

// Exact port of GetCharacterClassMotionFrontDirection (RETAIL MANAGER 0x40246258)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40241E00 -- character class offsets
// UPGRADED: mods -- GetCharacterClassMotionFrontDirection is hookable
inline void GetCharacterClassMotionFrontDirection(float* out, int32_t ccRaw) {
    AOM_MOD_HOOK(GetCharacterClassMotionFrontDirection, out, ccRaw);
    ::manager::CharacterClass* const cc =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccRaw));
    using namespace vu0;
    // 1. Get node quaternion
    int32_t motData = cc->skeleton;
    int32_t nodeIdx = cc->baseNode;
    vec4f q1;
    if (motData == 0 ||
        ::kernel::ps2mem::ps2ptr<::manager::SkeletonNode>(
            static_cast<std::uint32_t>(
                static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::manager::SkeletonRec>(static_cast<std::uint32_t>(motData))->nodes) +
                nodeIdx * 0x40))
                ->parent == -1) {
        q1 = load(::kernel::ps2mem::ps2ptr<void>(
            static_cast<std::uint32_t>(static_cast<int32_t>(cc->layout.nodeQuats.addr) + nodeIdx * 0x10)));
    } else {
        float tmp[4];
        int32_t quatBuf = static_cast<int32_t>(cc->layout.nodeQuats.addr);
        GetMotionNodeBaseQuaternion(tmp, ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<std::uint32_t>(motData)),
                                    ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(quatBuf)),
                                    nodeIdx);
        q1 = load(tmp);
    }
    // 2. Reference direction quaternion at cc+0x370
    vec4f q2 = load(cc->baseNodeDiffQuat);
    // 3. Quaternion multiply: combined = q2 * q1 (VU0 order from assembly)
    const vec4f c = quat_mul(q2, q1);  // vf12 = cc+0x370, vf11 = node quaternion
    store(out, quat_axis_z(c));        // 0x40241EA8..0x40241ED8
}

// Exact port of RequestCharacterMotionShiftFunc (RETAIL MANAGER 0x40246948)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242498 -- character class offsets; the queue holds 8 entries, not 7
// UPGRADED: mods -- RequestCharacterMotionShiftFunc is hookable
inline void RequestCharacterMotionShiftFunc(void* obj, uint32_t callbackFunc) {
    AOM_MOD_HOOK(RequestCharacterMotionShiftFunc, obj, callbackFunc);
    const uint32_t o = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj));
    const uint8_t objType = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(o)->type;
    uint32_t charClass = o + 0x90u;
    ::manager::CharacterClass* charClassObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(charClass);
    if (objType != ::kernel::kScriptCharObj) {
        charClass = 0;
        charClassObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(charClass);
        if (objType == ::kernel::kScriptLwsOrientObj) {
            charClass = o + 0x90u;
            charClassObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(charClass);
        }
    }
    const int8_t count = charClassObj->motionShiftFuncCount;
    if (count < 8) {
        charClassObj->motionShiftFuncCount = static_cast<int8_t>(count + 1);
        charClassObj->motionShiftFuncs[count] = static_cast<std::int32_t>(callbackFunc);
    }
}

// Exact port of ResetCharacterClassMotionInterpRootOfs (RETAIL MANAGER 0x40246C10)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242818 -- character class offsets
// UPGRADED: mods -- ResetCharacterClassMotionInterpRootOfs is hookable
inline void ResetCharacterClassMotionInterpRootOfs(::manager::CharacterClass* character, uint8_t* unused) {
    AOM_MOD_HOOK(ResetCharacterClassMotionInterpRootOfs, character, unused);
    uint8_t* motionPtr = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(character->skeleton)));
    std::memcpy(character->motionInterpRootOfs, ::ZeroPoint, 16);
    if (motionPtr != nullptr) {
        character->motionInterpRootOfs[1] =
            reinterpret_cast<const ::manager::SkeletonRec*>(motionPtr)->rootOffset[1];  // lwc1 f0,20(a1)
    }
}

// Exact port of GetCharacterClassMotionInterpNodePosition (RETAIL MANAGER 0x40247820)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40243318 -- character class offsets
// UPGRADED: mods -- GetCharacterClassMotionInterpNodePosition is hookable
inline int32_t GetCharacterClassMotionInterpNodePosition(float* out, ::manager::CharacterClass* cc, int32_t nodeId) {
    AOM_MOD_HOOK(GetCharacterClassMotionInterpNodePosition, out, cc, nodeId);
    if (nodeId <= 0 || (nodeId & ::manager::kMotionOptionNode) == 0) {
        if (nodeId == -2) {
            std::memcpy(out, ::kernel::ps2mem::ps2ptr<const uint8_t>(cc->layout.posPtr.addr),
                        16);  // 0x40093450 lq / sq
        } else if (nodeId == -1) {
            std::memcpy(out, cc->rootBasePos, 16);
        } else {
            std::memcpy(out, cc->layout.nodeMatrices2.get()[nodeId].m[3], 16);
        }
        return 1;  // 0x40093478
    }

    const uint32_t id = static_cast<uint32_t>(nodeId) & ~::manager::kMotionOptionNode;
    const int32_t parentId =
        ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonOptionNode>(
            ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(static_cast<const uint32_t>(cc->skeleton))->ikNodes +
            (id << 6))
            ->parentId;
    const float* const p = reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<const uint8_t>(
        static_cast<const uint32_t>(cc->motionInterpNodePositions) + (id << 4)));

    if (parentId >= 0) {
        std::memcpy(out, p, 16);  // 0x40093410 lq / sq
    } else {
        const float* q = &cc->layout.rootQuat[0];
        const float x = q[0], y = q[1], z = q[2], w = q[3];
        const float xx = x * x, yy = y * y, zz = z * z;
        const float xy = x * y, yz = y * z, zx = z * x;
        const float xw = x * w, yw = y * w, zw = z * w;
        const float r0[3] = {1.0f - (2.0f * zz + 2.0f * yy), 2.0f * xy - 2.0f * zw, 2.0f * zx + 2.0f * yw};
        const float r1[3] = {2.0f * xy + 2.0f * zw, 1.0f - (2.0f * xx + 2.0f * zz), 2.0f * yz - 2.0f * xw};
        const float r2[3] = {2.0f * zx - 2.0f * yw, 2.0f * yz + 2.0f * xw, 1.0f - (2.0f * yy + 2.0f * xx)};
        const float* t = &cc->layout.rootPos[0];  // 0x40093384 vmove.w vf18,vf0
        float o[4];
        for (int i = 0; i < 3; ++i) {  // 0x400933E8..0x400933F4
            o[i] = ((r0[i] * p[0] + r1[i] * p[1]) + r2[i] * p[2]) + t[i] * p[3];
        }
        o[3] = p[3];  // row w lanes are 0, vf18.w = 1
        std::memcpy(out, o, 16);
    }
    return static_cast<int32_t>(*reinterpret_cast<const int8_t*>(::kernel::ps2mem::ps2ptr<const uint8_t>(
        static_cast<const uint32_t>(cc->optionNodeParentInfos) + id * 3 + 1)));  // 0x4009342C lb v0,1(v1)
}

// Exact port of GetCharacterClassMotionInterpNodeLastPosition (RETAIL MANAGER 0x402479A0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40243498 -- character class offsets
// UPGRADED: mods -- GetCharacterClassMotionInterpNodeLastPosition is hookable
inline void GetCharacterClassMotionInterpNodeLastPosition(float* out, ::manager::CharacterClass* cc, int32_t nodeId) {
    AOM_MOD_HOOK(GetCharacterClassMotionInterpNodeLastPosition, out, cc, nodeId);
    if (nodeId <= 0 || (nodeId & ::manager::kMotionOptionNode) == 0) {
        if (nodeId == -2) {
            std::memcpy(out, ::kernel::ps2mem::ps2ptr<const uint8_t>(cc->layout.prevPosPtr.addr),
                        16);  // 0x40093548 lq 0(v1)
        } else if (nodeId == -1) {
            std::memcpy(out, cc->rootBasePos, 16);
        } else {
            const float* m = &cc->layout.nodeMatrices20.get()[nodeId].m[0][0];
            const float nx = -m[12], ny = -m[13], nz = -m[14];  // 0x40093560 vmulbc by -1
            float o[4];
            for (int i = 0; i < 3; ++i) {  // 0x400935A4..0x400935B0
                o[i] = (m[i * 4 + 0] * nx + m[i * 4 + 1] * ny) + m[i * 4 + 2] * nz;
            }
            o[3] = 1.0f;  // 0x400935B4/B8
            std::memcpy(out, o, 16);
        }
        return;
    }

    const uint32_t id = static_cast<uint32_t>(nodeId) & ~::manager::kMotionOptionNode;
    const int32_t parentId =
        ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonOptionNode>(
            ::kernel::ps2mem::ps2ptr<const ::manager::SkeletonRec>(static_cast<const uint32_t>(cc->skeleton))->ikNodes +
            (id << 6))
            ->parentId;
    const float* const p = reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<const uint8_t>(
        static_cast<const uint32_t>(cc->motionInterpNodeLastPositions) + (id << 4)));

    if (parentId >= 0) {
        std::memcpy(out, p, 16);  // 0x40093518 lq / sq
        return;
    }
    const float* layout =
        reinterpret_cast<const float*>(::kernel::ps2mem::ps2ptr<const uint8_t>(cc->layout.prevPosPtr.addr));
    float o[4] = {layout[0] + p[0], layout[1] + p[1], layout[2] + p[2], layout[3]};  // vadd.xyz
    std::memcpy(out, o, 16);
}

// Exact port of GetCharacterObjMotionShiftCallBackMaxEntry (RETAIL MANAGER 0x40247C40)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40243738 -- character class offsets
// UPGRADED: mods -- GetCharacterObjMotionShiftCallBackMaxEntry is hookable
inline int32_t GetCharacterObjMotionShiftCallBackMaxEntry(int32_t obj) {
    AOM_MOD_HOOK(GetCharacterObjMotionShiftCallBackMaxEntry, obj);
    ::manager::CharacterClass* cc =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    if (!cc)
        return -1;
    return cc->motShiftCallBackMaxEntry;
}

// Exact port of EnableCharacterObjAdditionMotion (RETAIL MANAGER 0x40248840)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40244110 -- character class offsets
// UPGRADED: mods -- EnableCharacterObjAdditionMotion is hookable
inline void EnableCharacterObjAdditionMotion(int32_t charObj) {
    AOM_MOD_HOOK(EnableCharacterObjAdditionMotion, charObj);
    uint8_t type = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<std::uint32_t>(charObj))->type;
    int32_t classPtr = 0;
    ::manager::CharacterClass* classPtrObj =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(classPtr));
    if (type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj) {
        classPtr = charObj + 0x90;
        classPtrObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(classPtr));
    }
    if (classPtr) {
        classPtrObj->additionMotionEnable = 1;
    }
}
