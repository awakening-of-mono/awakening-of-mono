#pragma once
#include "small_animal_ai_param.h"                    // gamecore::AI_GetSmallAnimalAIParam + ::ZUnitVector
#include "../../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../script/scr_get_obj_and_geo.h"         // gamecore::SCRGetFirstObj(uint32_t)

#include <cstring>
#include "../../../manager/character/character_class_struct.h"
#include "../../../manager/geometry/layout_class_struct.h"
#include "animal_work_struct.h"
#include "../../../manager/character/script_class_struct.h"

namespace gamecore {

// Exact port of kiteUpdateAIParamBlocks (RETAIL GAMECORE 0x401AA858)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019A2B0 -- the boss block raises the boss position by 20 while it is in ControlMode_MINOTOUR_STANDBY
// UPGRADED: mods -- kiteUpdateAIParamBlocks is hookable
inline void kiteUpdateAIParamBlocks(::gamecore::KiteMinoWork* work) {
    AOM_MOD_HOOK(kiteUpdateAIParamBlocks, work);
    using namespace vu0;

    const std::int32_t thisSubThread = ::kernel::isysGetThisSubThread();
    ::manager::LayoutClass* const layoutOfOwner =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(work->playerObj)));
    ::manager::LayoutClass* const layoutOfSelf =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(thisSubThread)));

    // 4019a2fc / 4019a304
    work->partnerObj = 0;
    work->isLeader = 1;

    std::int32_t foundObj = 0;                                                                // s2
    std::int32_t cursor = ::kernel::isysGroupForFirst(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->animalGroup)));  // s0
    for (;;) {
        if (cursor == 0)
            break;  // 4019a32c

        foundObj = cursor;

        ::manager::ScriptCharacterClass* scriptClass =
            ::manager::GetScriptCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(foundObj)));

        const std::uint32_t aiWork = scriptClass->aiWork.addr;
        if (aiWork == 0) {                                // 4019a348
            cursor = ::kernel::isysGroupForNext(cursor);  // 4019a320
            continue;
        }
        // 4019a350/354: only a block whose word 0 is zero is accepted.
        if (*::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(aiWork)) != 0) {
            cursor = ::kernel::isysGroupForNext(cursor);
            continue;
        }
        work->partnerObj = foundObj;  // 4019a35c
        break;
    }
    // 4019a360-36c: released with the OBJECT, not the cursor (they are the same on the host).
    if (foundObj != 0) {
        ::kernel::isysGroupForExit(foundObj);
    }

    // 4019a370-384: the `bnel` nullifies its delay-slot store when NOT taken, so work+0x2c is
    // cleared only when a partner was found AND it is not this sub-thread.
    {
        const std::int32_t partner = work->partnerObj;
        if (partner != 0 && partner != thisSubThread) {
            work->isLeader = 0;
        }
    }

    // 4019a388/38c: SCRGetFirstObj(gcGlobalVar+0x270 = 0x40209270, the boss group).  One
    // argument: every path into 0x4019a388 sets only a0.  The store at 0x4019a394 is a plain
    // `beq` delay slot, so it happens on both arms.
    const std::int32_t bossObj = static_cast<std::int32_t>(static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->bossGroup)))));
    work->bossObj = bossObj;                 // 4019a394
    work->hasBoss = (bossObj != 0) ? 1 : 0;  // 4019a398-3a8

    // 4019a3ac/3b4/3c0: GetCharacterClass(isysGetThisSubThread()) then +0x740 = control mode.
    ::manager::CharacterClass* const charClass = ::manager::GetCharacterClass(
        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(::kernel::isysGetThisSubThread())));
    const std::int32_t curCtrlMode = static_cast<std::int32_t>(charClass->controlMode);

    // 4019a3c4-434: control mode -> motion kind.  Each `beq` carries its kind in the delay
    // slot (always executed), and the tail is `xor`+`movn`: kind = 15 when the mode equals
    // ControlMode_MINOTOUR_KITE_FLY, 13 otherwise.
    std::int32_t motionKind;
    if (curCtrlMode ==
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_KITE_DEFAULT"))) {  // 4019a3c8
        motionKind = kMinoKiteCtrlDefault;
    } else if (curCtrlMode == ::kernel::xff_import::rd32(
                                  ::kernel::xff_import::resolveImport("ControlMode_KITE_TAKEOFF"))) {  // 4019a3d8
        motionKind = kMinoKiteCtrlTakeoff;
    } else if (curCtrlMode ==
               ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_KITE_FLY"))) {  // 4019a3e8
        motionKind = kMinoKiteCtrlFly;
    } else if (curCtrlMode == ::kernel::xff_import::rd32(
                                  ::kernel::xff_import::resolveImport("ControlMode_KITE_SURFING"))) {  // 4019a3f8
        motionKind = kMinoKiteCtrlSurfing;
    } else if (curCtrlMode == ::kernel::xff_import::rd32(
                                  ::kernel::xff_import::resolveImport("ControlMode_KITE_LANDING"))) {  // 4019a408
        motionKind = kMinoKiteCtrlLanding;
    } else if (curCtrlMode == ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                                  "ControlMode_MINOTOUR_KITE_SURFING"))) {  // 4019a418
        motionKind = kMinoKiteCtrlSurfing;
    } else {
        motionKind = kMinoKiteCtrlFly;  // 4019a42c
        if ((curCtrlMode ^ ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport(
                               "ControlMode_MINOTOUR_KITE_FLY"))) != 0) {  // 4019a430/434
            motionKind = kMinoKiteCtrlDefault;                             // 4019a424 (a0)
        }
    }
    work->controlMode = motionKind;  // 4019a43c

    vec4f vf5{}, vf7{}, vf8{}, vf10{}, vf11{}, vf12{}, vf13{}, vf14{}, vf15{}, vf16{}, vf17{};
    vec4f ACC{};

    vf8 = load(::ZUnitVector);  // 4019a44c
    {                           // 4019a450 vaddbc.xyz.w vf12,vf0,vf0 -> vf12.xyz = vf0.xyz + vf0.w = (1,1,1)
        const vec4f t = vaddbc_w(VF00, VF00);
        vf12.x = t.x;
        vf12.y = t.y;
        vf12.z = t.z;
    }
    vf11 = load(work->quat);  // 4019a454
    vf14.w = vmr32(VF00).w;   // 4019a458 (.w)
    vf15.w = vmr32(VF00).w;   // 4019a45c (.w)
    vf16.w = vmr32(VF00).w;   // 4019a460 (.w)

    ACC = vopmula(vf11, vf12);  // 4019a464
    {                           // 4019a468 vmadd.xyz vf11,vf0,vf0 -- vf11.w (the quaternion w) stays put
        const vec4f t = vmadd(ACC, VF00, VF00);
        vf11.x = t.x;
        vf11.y = t.y;
        vf11.z = t.z;
    }
    {  // 4019a46c vmadd.xyz vf10,vf11,vf12
        const vec4f t = vmadd(ACC, vf11, vf12);
        vf10.x = t.x;
        vf10.y = t.y;
        vf10.z = t.z;
    }
    {  // 4019a470 vmul.xyz vf13,vf11,vf10
        const vec4f t = vmul(vf11, vf10);
        vf13.x = t.x;
        vf13.y = t.y;
        vf13.z = t.z;
    }
    ACC = vopmula(vf11, vf10);  // 4019a474
    {                           // 4019a478 vmaddbc.xyz.w vf15,vf10,vf11
        const vec4f t = vmaddbc_w(ACC, vf10, vf11);
        vf15.x = t.x;
        vf15.y = t.y;
        vf15.z = t.z;
    }
    {  // 4019a47c vmsubbc.xyz.w vf16,vf10,vf11
        const vec4f t = vmsubbc_w(ACC, vf10, vf11);
        vf16.x = t.x;
        vf16.y = t.y;
        vf16.z = t.z;
    }
    ACC = vopmula(vf13, vf12);  // 4019a480
    {                           // 4019a484 vmadd.xyz vf17,vf13,vf12
        const vec4f t = vmadd(ACC, vf13, vf12);
        vf17.x = t.x;
        vf17.y = t.y;
        vf17.z = t.z;
    }
    ACC = vopmula(vf15, vf12);  // 4019a488
    {                           // 4019a48c vmadd.xyz vf15,vf0,vf0
        const vec4f t = vmadd(ACC, VF00, VF00);
        vf15.x = t.x;
        vf15.y = t.y;
        vf15.z = t.z;
    }
    {  // 4019a490 vsub.xyz vf14,vf12,vf17
        const vec4f t = vsub(vf12, vf17);
        vf14.x = t.x;
        vf14.y = t.y;
        vf14.z = t.z;
    }
    vf17 = vmove_yz(vf17, vf14);  // 4019a494
    vf14 = vmove_y(vf14, vf16);   // 4019a498
    vf16 = vmove_y(vf16, vf15);   // 4019a49c
    vf15 = vmove_y(vf15, vf17);   // 4019a4a0
    vf14 = vmove_z(vf14, vf15);   // 4019a4a4
    vf15 = vmove_z(vf15, vf16);   // 4019a4a8
    vf16 = vmove_z(vf16, vf17);   // 4019a4ac

    ACC = vmulabc_x(vf14, vf8);        // 4019a4b0 (.xyzw)
    ACC = vmaddabc_y(ACC, vf15, vf8);  // 4019a4b4 (.xyzw)
    ACC = vmaddabc_z(ACC, vf16, vf8);  // 4019a4b8 (.xyzw)
    vf10 = vmaddbc_w(ACC, VF00, vf8);  // 4019a4bc (.xyzw)
    store(work->forwardAxis, vf10);    // 4019a4c0

    // 4019a4c4/4cc: `lq`/`sq` -- a 16-byte copy of the rotated axis to work+0x240, then
    // 4019a4d0 forces its y lane to 0, giving the XZ-plane facing.
    std::memcpy(work->forwardFlat, work->forwardAxis, 16);
    reinterpret_cast<std::int32_t&>(work->forwardFlat[1]) = 0;

    // 4019a4d4-4f4: normalise that XZ facing in place.
    vf5 = load(work->forwardFlat);  // 4019a4d4
    {                               // 4019a4d8 vmul.xyz vf7,vf5,vf5
        const vec4f t = vmul(vf5, vf5);
        vf7.x = t.x;
        vf7.y = t.y;
        vf7.z = t.z;
    }
    ACC = vmulabc_x(VF00, vf7);             // 4019a4dc
    ACC = vmaddabc_y(ACC, VF00, vf7);       // 4019a4e0
    vf7.w = vmaddbc_z(ACC, VF00, vf7).w;    // 4019a4e4
    const float Q = vrsqrt(VF00.w, vf7.w);  // 4019a4e8 (+4ec vwaitq)
    {  // 4019a4f0 vmulq.xyz vf5,vf5,Q -- .w keeps the loaded value across the store
        const vec4f t = vmulq(vf5, Q);
        vf5.x = t.x;
        vf5.y = t.y;
        vf5.z = t.z;
    }
    store(work->forwardFlat, vf5);  // 4019a4f4

    vf11 = load(work->quat);         // 4019a500
    vf5.x = vsubbc_w(VF00, VF00).x;  // 4019a504
    {
        const vec4f t = vmulbc_x(vf11, vf5);
        vf11.x = t.x;
        vf11.y = t.y;
        vf11.z = t.z;
    }
    store(work->invQuat, vf11);  // 4019a50c

    // The three trailing arguments are identical for all four calls (registers s3/s4/s2 are
    // re-pointed at 0x4019a4f8/0x4019a514/0x4019a4c8 and never move again).
    const float* const conjQuat = &work->invQuat[0];
    const float* const refAxis = &work->forwardAxis[0];
    const float* const refFace = &work->forwardFlat[0];

    // 4019a510: `lw a1,308(s4)` still reads the OLD s4 (the owner's layout); s4 is only
    // re-pointed at work+0x230 on the next instruction.
    const float* const ownerPos =
        reinterpret_cast<const float*>(static_cast<std::uintptr_t>(layoutOfOwner->posPtr.addr));
    const float* const selfPos = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(layoutOfSelf->posPtr.addr));

    // 4019a520-530: block #1 -> work+0x40.
    ::AI_GetSmallAnimalAIParam(&work->playerAIParam, ownerPos, selfPos, conjQuat, refAxis, refFace);

    // 4019a534/538: `beql` -- when work+0x30 is 0 the delay slot runs and everything up to
    // the tail is skipped; when it is non-zero the delay slot is nullified.
    if (work->hasBoss == 0) {
        // 4019a53c (delay slot, taken only)
        work->targetAIParam.addr = static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(reinterpret_cast<std::uint8_t*>(&work->playerAIParam.pos[0])));
    } else {
        // Block #2 -> work+0x100, sourced from a stack copy of the boss position, raised 20 while
        // the boss's control mode is ControlMode_MINOTOUR_STANDBY.
        ::manager::LayoutClass* const layoutOfBoss =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(work->bossObj)));
        ::manager::CharacterClass* const bossClass =
            ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(work->bossObj)));
        alignas(16) float bossPos[4];  // sp+0
        std::memcpy(bossPos,
                    ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(layoutOfBoss->posPtr.addr)), 16);
        if (static_cast<std::int32_t>(bossClass->controlMode) ==
            static_cast<std::int32_t>(
                ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ControlMode_MINOTOUR_STANDBY"))))
            bossPos[1] = bossPos[1] + 20.0f;  // 0x41A00000
        ::AI_GetSmallAnimalAIParam(&work->bossAIParam, bossPos, selfPos, conjQuat, refAxis, refFace);
        work->targetAIParam.addr =  // 4019a568
            static_cast<std::uint32_t>(
                reinterpret_cast<std::uintptr_t>(reinterpret_cast<std::uint8_t*>(&work->bossAIParam.pos[0])));

        // 4019a56c-5ec: block #3 -> work+0x1c0, only for record states 5 and 6.
        const std::int32_t state = work->prevState;
        alignas(16) float pickedPos[4];  // the `sq v0,0(sp)` scratch quad
        const float* thirdPos = nullptr;
        bool runThird = false;

        if (state == 5) {  // 4019a574
            // 4019a57c/590: a1 = *(work+0x34) + 0x70
            thirdPos = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(work->editWorkInitData.addr) +
                                                      offsetof(::gamecore::KiteEditWorkInitData, landForce));
            runThird = true;
        } else if (state == 6) {  // 4019a598
            // 4019a5a0-5cc: pick one of three quads out of *(work+0x34) by work+0x320,
            // copy it to the stack quad, and pass its address.
            const std::int32_t sel = work->deathPointSel;            // 4019a5a0
            const std::uintptr_t src = static_cast<std::uintptr_t>(  // 4019a5ac/5bc
                work->editWorkInitData.addr);
            std::uintptr_t quad;
            if (sel == 0) {
                quad = src + 0x80;  // 4019a5b4
            } else if (sel == 1) {
                quad = src + 0x90;  // 4019a5c4
            } else {
                quad = src + 0xa0;  // 4019a5c8
            }
            std::memcpy(pickedPos, reinterpret_cast<const void*>(quad), 16);  // 4019a5cc
            thirdPos = pickedPos;
            runThird = true;
        }

        if (runThird) {
            ::AI_GetSmallAnimalAIParam(&work->aiParam1C0, thirdPos,
                                       selfPos,  // 4019a5e8
                                       conjQuat, refAxis, refFace);
            work->targetAIParam.addr =  // 4019a5f0
                static_cast<std::uint32_t>(
                    reinterpret_cast<std::uintptr_t>(reinterpret_cast<std::uint8_t*>(&work->aiParam1C0.pos[0])));
        }
    }

    if (work->isLeader == 0) {
        ::manager::LayoutClass* const layoutOfPartner =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(work->partnerObj)));
        const float* const partnerPos =
            reinterpret_cast<const float*>(static_cast<std::uintptr_t>(layoutOfPartner->posPtr.addr));
        ::AI_GetSmallAnimalAIParam(&work->partnerAIParam, partnerPos, selfPos, conjQuat, refAxis, refFace);
    }
    // 4019a624-644: epilogue (register restores + `jr ra`).
}

}  // namespace gamecore
