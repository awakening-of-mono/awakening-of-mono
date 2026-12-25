#pragma once
#include "bird_decls.h"
#include "../../path/path_info_struct.h"
#include "../../path/user_path_work_struct.h"
#include "../../../manager/character/script_class_header_struct.h"
#include <cstdint>
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../script/character_work_retail_layout.h"
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "../../script/scr_data_ctrl_work_struct.h"
#include "../../../manager/character/script_class_struct.h"

inline void setReductionCosUserPathWork(::gamecore::UserPathWork* pathWork,
                                        float angle);  // gamecore/path/user_path_reduction_cos.h
namespace gamecore {

inline void analyzeMotionProperty(uint8_t* obj, uint8_t* motionKind, float* out_magnitude, float* out_ratio,
                                  float* out_angle, float playbackRate, float startFrame);

// Exact port of nico_birdBossStart (RETAIL GAMECORE 0x40134D58)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40130100 -- sets the user path reduction angle to 0x40060A91 first
// UPGRADED: mods -- nico_birdBossStart is hookable
inline void nico_birdBossStart() {
    AOM_MOD_HOOK(nico_birdBossStart);
    int32_t obj = kernel::isysGetThisSubThread();

    uint32_t bossWorkSize = static_cast<uint32_t>(
        SCRGetSizeOfBossWork(reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj)))));
    int32_t memory =
        kernel::iosCreatePartition(::kernel::rootPtn,  // 40130134
                                   static_cast<size_t>(bossWorkSize + sizeof(::gamecore::BirdWork) + 0x33));

    // GetScriptCharacterClass: boss_extras returns void*; cast to uintptr_t (PS2: ptr→int32)
    ::manager::ScriptCharacterClass* objWork =
        ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    objWork->ownedMemory = static_cast<uint32_t>(memory);

    ::manager::CharaCtrlResetCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)));
    ::manager::CharaCtrlResetAllScriptCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<uintptr_t>(obj))));

    objWork = ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    // _SCRMallocAlign: boss_extras takes (void*, int, int), returns void*
    std::uintptr_t characterWork = reinterpret_cast<uintptr_t>(
        _SCRMallocAlign(reinterpret_cast<void*>(static_cast<uintptr_t>(memory)), sizeof(::gamecore::BirdWork), 0x10));
    objWork->aiWork.addr =  // 40130180 sw, 4 bytes
        static_cast<std::uint32_t>(characterWork);
    ::gamecore::BirdWork* const work = reinterpret_cast<::gamecore::BirdWork*>(characterWork);

    void* bossWork = SCRCharaInitBossWork(reinterpret_cast<void*>(static_cast<uintptr_t>(memory)),
                                          reinterpret_cast<void*>(static_cast<uintptr_t>(obj)));
    work->hdr.charaDef.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bossWork));

    SetScriptCharacterObjReleaseCallBackFunc(
        reinterpret_cast<void*>(static_cast<uintptr_t>(obj)),
        reinterpret_cast<void*>(static_cast<uintptr_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::SCRReleaseBossWork))),
        reinterpret_cast<void*>(bossWork));
    ::manager::CharaCtrlResetCtrlStatus(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(obj)));

    // GetScriptClass: boss_extras returns int; cast to uintptr_t for PS2 addr arithmetic
    std::uintptr_t data = reinterpret_cast<std::uintptr_t>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj))));
    initScriptDataSystem(reinterpret_cast<void*>(static_cast<uintptr_t>(obj)),
                         reinterpret_cast<const ::manager::ScriptClassHeader*>(data)->scriptDataRef);

    ::setReductionCosUserPathWork(reinterpret_cast<::gamecore::UserPathWork*>(&work->scrDataCtrlWork10),
                                  0x1.0c1522p+1f);  // 0x40060A91, 40134e24
    work->unused_41B4 = 0;
    work->unused_41B8 = 0;
    float* vf0Store = work->unused_41C0;
    vf0Store[0] = 0.0f;
    vf0Store[1] = 0.0f;
    vf0Store[2] = 0.0f;
    vf0Store[3] = 1.0f;
    work->playerDistXZ = 0.0f;
    work->prevPlayerDistXZ = 0.0f;

    kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                  ::kernel::name_registry::fn::gamecore::continuousDistanceTracker))),
                              reinterpret_cast<void*>(characterWork));
}

// Exact port of SCRFuncBirdSetAttainPosForPathData (RETAIL GAMECORE 0x40134E70)
// UPGRADED: mods -- SCRFuncBirdSetAttainPosForPathData is hookable
inline void SCRFuncBirdSetAttainPosForPathData(intptr_t obj, intptr_t event1, intptr_t event2) {
    AOM_MOD_HOOK(SCRFuncBirdSetAttainPosForPathData, obj, event1, event2);
    using namespace vu0;

    intptr_t aiWork = reinterpret_cast<intptr_t>(GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(obj)));
    intptr_t pathInfo = aiWork + 0x10;
    ::manager::LayoutClass* objData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));

    // Get path info and points
    intptr_t pathDataPtr = ::getPathInfo(reinterpret_cast<void*>(pathInfo));
    intptr_t pathCount = pathDataPtr;

    vec4f pointData1, pointData2;
    intptr_t point1Index =
        getPointDataFromEvent(pathInfo, static_cast<int32_t>(event1), reinterpret_cast<int32_t*>(&pointData1));
    intptr_t point2Index =
        getPointDataFromEvent(pathInfo, static_cast<int32_t>(event2), reinterpret_cast<int32_t*>(&pointData2));

    // 0x40130284 `beq a1,zero,0x401303d0` -- 0x401303d0 is the register-restore epilogue, so a
    // null FIRST record returns without calling setAttainmentPos at all.
    if (point1Index == 0) {
        return;
    }
    // 0x4013028c `beq v0,zero,0x401303b4` -- a1 is still the first record at that jal.
    if (point2Index == 0) {
        setAttainmentPos(pathInfo, reinterpret_cast<const void*>(point1Index));
        return;
    }

    // Get path segments for both points
    vec4f dirs[2];  // Normalized direction vectors
    float dots[2];  // Dot products with reference direction

    for (int i = 0; i < 2; i++) {
        intptr_t pointIndex = (i == 0) ? point1Index : point2Index;
        vec4f* pointData = (i == 0) ? &pointData1 : &pointData2;

        // Get segment start/end indices
        intptr_t segmentPtr = reinterpret_cast<intptr_t>(::manager::getConnectLineArray(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(
                reinterpret_cast<const ::gamecore::PathInfo*>(pathCount)->rec00[0].pointDataHeader.addr)),
            (*reinterpret_cast<int*>(pointData))));
        intptr_t endNode = static_cast<intptr_t>(reinterpret_cast<std::uintptr_t>(::manager::getLineData(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(
                reinterpret_cast<const ::gamecore::PathInfo*>(pathCount)->rec00[0].lineDataHeader.addr)),
            *reinterpret_cast<int16_t*>(segmentPtr))));

        // 0x401302cc `beql v1,zero,0x401303d4` -- 0x401303d4 is the register-restore epilogue,
        // so a null line record RETURNS; it does not fall through to the setAttainmentPos below.
        if (endNode == 0)
            return;

        // 0x401302dc `beql v0,a1,0x401302e4` with `lh a1,2(v1)` in the branch-likely delay
        // slot: the +2 node is taken when the two are EQUAL, and the slot is nullified when
        // they are not.
        int16_t nodeId = reinterpret_cast<const ::gamecore::UserPathLineData*>(endNode)->pointA;
        int startIdx = (*reinterpret_cast<int*>(pointData));
        if (startIdx == nodeId) {
            nodeId = reinterpret_cast<const ::gamecore::UserPathLineData*>(endNode)->pointB;
        }

        // 0x401302e4 is the function's ONLY jal to getPointData.
        vec4f segPos = load(::manager::getPointData(
            reinterpret_cast<uint8_t*>(static_cast<std::uintptr_t>(
                reinterpret_cast<const ::gamecore::PathInfo*>(pathCount)->rec00[0].pointDataHeader.addr)),
            nodeId));

        // 0x401302f0 / 0x40130308 `lw a0,0(s4)` / `lw v1,0(s4)`, s4 stepping by 4 each
        // iteration (0x40130398): the point record getPointDataFromEvent already returned.
        vec4f recPos = load(reinterpret_cast<const uint8_t*>(pointIndex));

        // Get current object position
        // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
        // would carry the neighbouring field in its upper word.
        vec4f objPos = load(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<std::uint32_t>(objData->posPtr.addr)));

        vec4f dir1 = vsub(recPos, objPos);

        vec4f dir2 = vsub(segPos, recPos);

        vec4f dir1Normalized = normalize3(dir1);

        // VU0: Normalize dir2
        vec4f dir2Normalized = normalize3(dir2);

        dirs[i] = dir1Normalized;
        dots[i] = dot3(dir1Normalized, dir2Normalized);
    }

    // 0x401303a4 `c.olt.s f0,f1` compares dots[1] against dots[0]; the `bc1f` at 0x401303a8
    // carries a1 = the SECOND record out of its delay slot and only falls through to
    // 0x401303b0 `lw a1,0(sp)` -- the first record -- when that compare holds.
    intptr_t chosenPoint = (dots[1] < dots[0]) ? point1Index : point2Index;
    setAttainmentPos(pathInfo, reinterpret_cast<const void*>(chosenPoint));
}

// Exact port of SCRFuncBirdSetLandingPos (RETAIL GAMECORE 0x40135120)
// UPGRADED: mods -- SCRFuncBirdSetLandingPos is hookable
inline void SCRFuncBirdSetLandingPos(void* selfObj, void* startEventId, void* endEventId) {
    AOM_MOD_HOOK(SCRFuncBirdSetLandingPos, selfObj, startEventId, endEventId);
    int aiWorkAddr = static_cast<int>(reinterpret_cast<intptr_t>(GetSCRCharaAIWorkPtr(selfObj)));  // PS2: ptr→int32
    int pathWorkAddr = aiWorkAddr + 0x10;

    unsigned char startPos[16];
    unsigned char endPos[16];
    unsigned char landDir[16];

    std::int32_t found =
        getPointPosFromEvent(pathWorkAddr, static_cast<int16_t>(reinterpret_cast<intptr_t>(startEventId)), startPos);
    if (found != 0) {
        found =
            getPointPosFromEvent(pathWorkAddr, static_cast<int16_t>(reinterpret_cast<intptr_t>(endEventId)), endPos);
        if (found != 0) {
            // VU0: direction = start - end
            using namespace vu0;
            vec4f vf_start = load(startPos);
            vec4f vf_end = load(endPos);
            vec4f vf_dir = vsub(vf_start, vf_end);
            store(landDir, vf_dir);

            // Zero out Y component (horizontal direction only)
            *reinterpret_cast<uint32_t*>(landDir + 4) = 0;

            // Normalize the direction vector
            vec4f vf = load(landDir);
            vec4f vf_sq = vmul(vf, vf);
            // Dot product for length^2
            float dot = vf_sq.x + vf_sq.y + vf_sq.z;
            float Q = vrsqrt(VF00.w, dot);  // 1/sqrt(length^2)
            vec4f vf_norm = vmulq(vf, Q);
            store(landDir, vf_norm);

            // Set W component to 1.0 (0x3f800000)
            *reinterpret_cast<uint32_t*>(landDir + 12) = 0x3f800000;

            setAttainmentPosAndDir(static_cast<intptr_t>(pathWorkAddr), startPos, landDir);
        }
    }
}

// Exact port of SCRFuncBirdInitRotMode (RETAIL GAMECORE 0x401351E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40130570 -- character work offsets
// UPGRADED: mods -- SCRFuncBirdInitRotMode is hookable
inline void SCRFuncBirdInitRotMode(void* obj) {
    AOM_MOD_HOOK(SCRFuncBirdInitRotMode, obj);
    static_cast<::gamecore::BirdWork*>(GetSCRCharaAIWorkPtr(obj))->rotMode = 1;  // 401351e8: a0 forwarded
}

// Exact port of SCRFuncBirdInputRotateMotionKey (RETAIL GAMECORE 0x40135208)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40130598 -- the target is the control work's own position (+0x4030); one multiply by pi/180
// UPGRADED: mods -- SCRFuncBirdInputRotateMotionKey is hookable
// RETAIL-LAYOUT: character class offsets, script control work offsets, character work offsets
inline void SCRFuncBirdInputRotateMotionKey(void* obj, float angleDeg) {
    AOM_MOD_HOOK(SCRFuncBirdInputRotateMotionKey, obj, angleDeg);
    // 0x401305c0-0x401305ec (s0/s4/s3/s2 — delay-slot capture note above)
    ::gamecore::BirdWork* const aiWork =
        static_cast<::gamecore::BirdWork*>(GetSCRCharaAIWorkPtr(::kernel::ps2mem::ps2ptr<void>(
            static_cast<std::uint32_t>(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj))))));
    ::gamecore::SCRDataCtrlWork* ctrl = ::gamecore::getSCRDataCtrlWork(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(obj))));
    ::manager::LayoutClass* layout = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));
    ::manager::CharacterClass* chara = ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));

    int32_t* counter = &aiWork->rotMode;
    float motionOut = 0.0f;  // 0x40130604 swc1 f20,80(sp)

    if (chara->motionShifted != 0) {  // 0x401305f0 lb / beq
        uint8_t* animCls = ::kernel::ps2mem::ps2ptr<uint8_t>(
            reinterpret_cast<std::uintptr_t>(::manager::GetAnimationClass(reinterpret_cast<uint8_t*>(obj))));
        uint8_t* motionBase =
            ::kernel::ps2mem::ps2ptr<uint8_t>(*reinterpret_cast<uint32_t*>(animCls));  // 0x40130608 lw a1,0(v0)
        // 0x40130624: a2=a3=0 (null outs), t0=&motionOut, f12=1.0f, f13=0.0f
        analyzeMotionProperty(reinterpret_cast<uint8_t*>(obj), motionBase, nullptr, nullptr, &motionOut, 1.0f, 0.0f);
        // 0x4013062c-0x4013067c: hysteresis on *counter: out>0 → −1, out<0 → +1,
        // then clamp (bgez → <0 stores 0; slti/bne → ≥3 stores 2)
        if (motionOut > 0.0f)
            *counter = *counter - 1;
        else if (motionOut < 0.0f)
            *counter = *counter + 1;
        int32_t c = *counter;
        if (c < 0)
            *counter = 0;  // 0x4013066c sw zero
        else if (c >= 3)
            *counter = 2;  // 0x4013067c sw 2
    }
    // 0x40130688 sw v1,(counter): v1 == 1 on EVERY path into the join (0x40130674 delay slot /
    // 0x40130680) — the binary overwrites the hysteresis result unconditionally, which makes both
    // counter gates below trivially true.  Ported as-is (dead stores preserved above).
    *counter = 1;

    // 0x40130694-0x40130708: quat at chara+0x460 → basis rows (vopmula/vmadd R-build; algebra
    // derived per-instruction — note the off-diagonal signs are the TRANSPOSE of the textbook
    // form).  Row w-lanes 0 (vmr32.w of vf0); row3 = *(*(layout+0x134)) with w=1 (vmove.w vf4,vf0).
    float rows[16];
    {
        const float* q = &chara->rootQuaternion[0];  // lqc2 vf11
        const float qx = q[0], qy = q[1], qz = q[2], qw = q[3];
        rows[0] = 1.0f - 2.0f * (qy * qy + qz * qz);
        rows[1] = 2.0f * (qx * qy - qz * qw);
        rows[2] = 2.0f * (qx * qz + qy * qw);
        rows[3] = 0.0f;
        rows[4] = 2.0f * (qx * qy + qz * qw);
        rows[5] = 1.0f - 2.0f * (qx * qx + qz * qz);
        rows[6] = 2.0f * (qy * qz - qx * qw);
        rows[7] = 0.0f;
        rows[8] = 2.0f * (qx * qz - qy * qw);
        rows[9] = 2.0f * (qy * qz + qx * qw);
        rows[10] = 1.0f - 2.0f * (qx * qx + qy * qy);
        rows[11] = 0.0f;
        const float* pos = ::kernel::ps2mem::ps2ptr<const float>(  // 40130690 lw v1,308(s3)
            layout->posPtr.addr);
        rows[12] = pos[0];
        rows[13] = pos[1];
        rows[14] = pos[2];
        rows[15] = 1.0f;  // vmove.w vf4,vf0
    }

    // 0x4013070c-0x40130718: vf28 = −row3 (vsubbc.x.w vf25 → −1 broadcast), w = 0
    const float nx = -rows[12], ny = -rows[13], nz = -rows[14];
    float inv[16];
    inv[0] = rows[0];
    inv[1] = rows[4];
    inv[2] = rows[8];
    inv[3] = 0.0f;
    inv[4] = rows[1];
    inv[5] = rows[5];
    inv[6] = rows[9];
    inv[7] = 0.0f;
    inv[8] = rows[2];
    inv[9] = rows[6];
    inv[10] = rows[10];
    inv[11] = 0.0f;
    inv[12] = rows[0] * nx + rows[1] * ny + rows[2] * nz;
    inv[13] = rows[4] * nx + rows[5] * ny + rows[6] * nz;
    inv[14] = rows[8] * nx + rows[9] * ny + rows[10] * nz;
    inv[15] = 1.0f;

    // 401353f0: the position cell in the control work itself, not the target object's.
    const float* p2 = &ctrl->lastPlayerPos[0];
    const float px = p2[0], py = p2[1], pz = p2[2], pw = p2[3];
    float local[4];
    local[0] = inv[0] * px + inv[4] * py + inv[8] * pz + inv[12] * pw;
    local[1] = inv[1] * px + inv[5] * py + inv[9] * pz + inv[13] * pw;
    local[2] = inv[2] * px + inv[6] * py + inv[10] * pz + inv[14] * pw;
    local[3] = inv[3] * px + inv[7] * py + inv[11] * pz + inv[15] * pw;

    local[1] = 0.0f;  // 0x401307b4 sw zero,68(sp)
    // 0x401307b8-0x401307d8: normalize xyz — len² = x²+y²+z² via vf0.w=1 broadcasts, vrsqrt Q
    {
        const float len2 = local[0] * local[0] + local[1] * local[1] + local[2] * local[2];
        const float q = vu0::vrsqrt(1.0f, len2);
        local[0] *= q;
        local[1] *= q;
        local[2] *= q;
    }

    // 0x401307dc: f12 = sp+0x40 (local x), f13 = sp+0x48 (local z)
    const float angle = kernel::iosGetATan2fExact(local[0], local[2]);
    const float threshold = angleDeg * 0x1.1df46ap-6f;  // 0x3C8EFA35, 40135464

    if (threshold < angle && *counter != 0) {
        // 0x40130824/2c name=ScriptCtrlDef_SCRStopR; a1 = rec[1] (lw a1,4(v0))
        uint32_t* rec = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRStopR"))));
        if (rec != nullptr) {  // host low-memory boundary
            ::manager::CharaCtrlSetScriptCtrlStatus(obj, rec[1]);
        }
        return;
    }
    // 0x40130840-0x40130868: −threshold recomputed then c.olt.s f2,f0 (angle < −threshold),
    // gated on counter != 2 (0x4013087c beq v1,2).
    if (angle < -threshold && *counter != 2) {
        // 0x40130880/88 name=ScriptCtrlDef_SCRStopL
        uint32_t* rec = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(
            ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRStopL"))));
        if (rec != nullptr) {
            ::manager::CharaCtrlSetScriptCtrlStatus(obj, rec[1]);
        }
    }
    // epilogue 0x40130894-0x401308b8: restores only — no v0 write on any path (void return).
}

// Exact port of SCRFuncBirdSetAttainNearPosForPathData (RETAIL GAMECORE 0x40135500)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40130920 -- identical code; the port measured XYZ where the binary measures XZ
// UPGRADED: mods -- SCRFuncBirdSetAttainNearPosForPathData is hookable
inline void SCRFuncBirdSetAttainNearPosForPathData(intptr_t obj, intptr_t event1, intptr_t event2) {
    AOM_MOD_HOOK(SCRFuncBirdSetAttainNearPosForPathData, obj, event1, event2);
    intptr_t aiWork = reinterpret_cast<intptr_t>(GetSCRCharaAIWorkPtr(reinterpret_cast<void*>(obj)));
    ::manager::LayoutClass* objData =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    intptr_t pathInfo = aiWork + 0x10;

    float pointData1[4];
    float pointData2[4];

    intptr_t point1 =
        getPointDataFromEvent(pathInfo, static_cast<int32_t>(event1), reinterpret_cast<int32_t*>(pointData1));
    intptr_t point2 =
        getPointDataFromEvent(pathInfo, static_cast<int32_t>(event2), reinterpret_cast<int32_t*>(pointData2));

    if (point1 == 0) {
        return;
    }

    if (point2 == 0) {
        setAttainmentPos(pathInfo, reinterpret_cast<const void*>(point1));
        return;
    }

    // Get current position
    // +0x134/+0x138 are 4-byte PS2 pointer fields (`lw`): a host 8-byte read
    // would carry the neighbouring field in its upper word.
    float* currentPos = ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(objData->posPtr.addr));

    // 40135594 vmul.xz / vaddbc.x.z: the distances are in the XZ plane only.
    float* p1 = reinterpret_cast<float*>(point1);
    float dx1 = p1[0] - currentPos[0];
    float dz1 = p1[2] - currentPos[2];
    float distSq1 = dx1 * dx1 + dz1 * dz1;

    float* p2 = reinterpret_cast<float*>(point2);
    float dx2 = p2[0] - currentPos[0];
    float dz2 = p2[2] - currentPos[2];
    float distSq2 = dx2 * dx2 + dz2 * dz2;

    if (distSq1 < distSq2) {
        setAttainmentPos(pathInfo, reinterpret_cast<const void*>(point1));
    } else {
        setAttainmentPos(pathInfo, reinterpret_cast<const void*>(point2));
    }
}

}  // namespace gamecore
