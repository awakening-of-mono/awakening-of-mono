#pragma once
#include "../script/scr_mode_status_struct.h"
#include "../gamecore_cells_scalar.h"

#include "../nico/nico_script_funcs_decls.h"
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "../../kernel/kernel.h"                   // ::kernel::iosCreatePartition(Partition parent, size_t size)
#include "../player/player_start.h"
#include "../../manager/geometry/script_layout_obj_init.h"
#include "../../manager/geometry/layout_class_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "guard_work_struct.h"
#include "../stage/stage_layout_struct.h"
#include "../script/scr_mode_status_struct.h"

namespace gamecore {
// Exact port of nico_guardBStart (RETAIL GAMECORE 0x40155808)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014FB28 -- guard work sized for the retail path work;
// the two damage control defs are stored beside the turn angle
// UPGRADED: mods -- nico_guardBStart is hookable
inline void nico_guardBStart() {
    AOM_MOD_HOOK(nico_guardBStart);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    void* partition = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x3cf3))));
    ::manager::ScriptCharacterClass* aiwork = ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(obj));
    aiwork->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(partition));
    ::manager::CharaCtrlResetCtrlStatus(obj);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(obj);
    aiwork = ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(obj));
    void* work = _SCRMallocAlign(partition, 0x3cc0, 0x10);
    aiwork->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(work));
    ::manager::CharaCtrlResetCtrlStatus(obj);
    setupPathControlWork(reinterpret_cast<std::uintptr_t>(work));
    std::uint8_t* const w = reinterpret_cast<std::uint8_t*>(work);
    reinterpret_cast<uint32_t&>(reinterpret_cast<::gamecore::GuardBDWork*>(w)->turnAngle) = 0x3f860a91u;
    reinterpret_cast<::gamecore::GuardBDWork*>(w)->damageFrontCtrl =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRGuardBDamageFront"));
    reinterpret_cast<::gamecore::GuardBDWork*>(w)->damageBackCtrl =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRGuardBDamageBack"));
    scrRunM(1);
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::taskGuardMainLoop))),
                                work);
}

// Exact port of nico_guardDStart (RETAIL GAMECORE 0x401558E0)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4014FBE8 -- guard work sized for the retail path work;
// the two damage control defs are stored beside the turn angle
// UPGRADED: mods -- nico_guardDStart is hookable
inline void nico_guardDStart() {
    AOM_MOD_HOOK(nico_guardDStart);
    void* obj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));
    void* partition = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x3cf3))));
    ::manager::ScriptCharacterClass* aiwork = ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(obj));
    aiwork->ownedMemory = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(partition));
    ::manager::CharaCtrlResetCtrlStatus(obj);
    ::manager::CharaCtrlResetAllScriptCtrlStatus(obj);
    aiwork = ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(obj));
    void* work = _SCRMallocAlign(partition, 0x3cc0, 0x10);
    aiwork->aiWork.addr = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(work));
    ::manager::CharaCtrlResetCtrlStatus(obj);
    setupPathControlWork(reinterpret_cast<std::uintptr_t>(work));
    std::uint8_t* const w = reinterpret_cast<std::uint8_t*>(work);
    reinterpret_cast<uint32_t&>(reinterpret_cast<::gamecore::GuardBDWork*>(w)->turnAngle) = 0xbf860a91u;
    reinterpret_cast<::gamecore::GuardBDWork*>(w)->damageFrontCtrl =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRGuardDDamageFront"));
    reinterpret_cast<::gamecore::GuardBDWork*>(w)->damageBackCtrl =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRGuardDDamageBack"));
    scrRunM(1);
    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(static_cast<uintptr_t>(::kernel::name_registry::handleOf(
                                    ::kernel::name_registry::fn::gamecore::taskGuardMainLoop))),
                                work);
}

// Exact port of guardDamageMain (RETAIL GAMECORE 0x40154628)
// 42 COP2
// UPGRADED: mods -- guardDamageMain is hookable
inline void guardDamageMain(void* obj, uint32_t frontCtrlDef, uint32_t backCtrlDef) {
    AOM_MOD_HOOK(guardDamageMain, obj, frontCtrlDef, backCtrlDef);
    using namespace vu0;

    // Frame: `addiu sp,sp,-144`; callee saves occupy sp+0x60..0x8F (s0..s4, ra), so the locals
    // are sp+0x00..0x5F exactly.
    alignas(16) float geoPos[4];         // sp+0x00  damage-source position, then its local-space image
    alignas(16) float dirXZ[4];          // sp+0x10  flattened / normalized direction
    alignas(16) float layoutMatrix[16];  // sp+0x20..0x5F  4x4 matrix, rows at +0x20/+0x30/+0x40/+0x50

    ::manager::DamageClass* const damageClass = ::manager::GetDamageClass(static_cast<uint8_t*>(obj));
    if (static_cast<int32_t>(damageClass->damageType) != ::manager::kDamageTypeSheet) {
        return;
    }

    if (::manager::GetDamagerClassDamageSheetType(reinterpret_cast<uint8_t*>(damageClass)) != 9) {
        return;
    }

    // 4015467c jal GetLayoutClass (a0 = obj, set in the 40154678 delay slot -- that slot runs
    // whether or not the preceding `bne` is taken).  Its v0 is latched at 40154690, i.e. in the
    // NEXT jal's delay slot, so s0 is assigned BEFORE GetGeometryPointerPosition runs.
    ::manager::LayoutClass* const layoutClass = ::manager::GetLayoutClass(static_cast<uint8_t*>(obj));

    ::manager::GetGeometryPointerPosition(geoPos, &damageClass->hitGeometryPointer);

    // 40154694/98: both are `lw` -- 4-byte PS2 pointer fields.
    ::manager::LayoutClass* const lc = layoutClass;
    const float* const quat =  // v1 = *(lc+0x13C)
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(lc->quatPtr.addr));
    const float* const worldPos =  // a0 = *(lc+0x134)
        ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(lc->posPtr.addr));

    const vec4f vf0 = VF00;   // vf00 is (0,0,0,1)
    vec4f vf11 = load(quat);  // 401546a4 lqc2 vf11,0(v1)
    vec4f vf12 = {1.0f, 1.0f, 1.0f, 0.0f};
    // 401546a8/ac/b0 vmr32.w -- mask 0b0001, so only .w is written and it takes vf0.x = 0.
    // x/y/z are rewritten in full below before the three stores.
    vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(vf0).w};
    vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(vf0).w};
    vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(vf0).w};

    vec4f acc = vopmula(vf11, vf12);  // 401546b4 vopmula.xyz ACC,vf11,vf12
    vf11 = {acc.x, acc.y, acc.z, vf11.w};
    vec4f vf10 = vmadd_xyz(acc, vf11, vf12);                                  // 401546bc vmadd.xyz vf10,vf11,vf12
    vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, acc.w};  // 401546c0 vmul.xyz (.w dead)
    acc = vopmula(vf11, vf10);                                                // 401546c4 vopmula.xyz ACC,vf11,vf10
    // 401546c8/cc vmaddbc.xyz.w / vmsubbc.xyz.w -- the .w that survives is the DESTINATION's
    // (the 0 planted by vmr32.w), not the accumulator's, so they are written out by lane.
    vf15 = {acc.x + vf10.x * vf11.w, acc.y + vf10.y * vf11.w, acc.z + vf10.z * vf11.w, vf15.w};
    vf16 = {acc.x - vf10.x * vf11.w, acc.y - vf10.y * vf11.w, acc.z - vf10.z * vf11.w, vf16.w};
    acc = vopmula(vf13, vf12);                                           // 401546d0
    vec4f vf17 = vmadd_xyz(acc, vf13, vf12);                             // 401546d4 vmadd.xyz vf17,vf13,vf12
    acc = vopmula(vf15, vf12);                                           // 401546d8
    vf15 = {acc.x, acc.y, acc.z, vf15.w};                                // 401546dc vmadd.xyz vf15,vf0,vf0
    vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};  // 401546e0 vsub.xyz vf14,vf12,vf17

    vf17 = vmove_yz(vf17, vf14);
    vf14 = vmove_y(vf14, vf16);
    vf16 = vmove_y(vf16, vf15);
    vf15 = vmove_y(vf15, vf17);
    vf14 = vmove_z(vf14, vf15);
    vf15 = vmove_z(vf15, vf16);
    vf16 = vmove_z(vf16, vf17);

    store(layoutMatrix + 0, vf14);  // 40154700 sqc2 vf14,0(v0)
    store(layoutMatrix + 4, vf15);  // 40154704 sqc2 vf15,16(v0)
    store(layoutMatrix + 8, vf16);  // 40154708 sqc2 vf16,32(v0)

    // 4015470c/10/14 row 3 = *(lc+0x134) with .w := vf0.w = 1.  `vmove.w` writes ONLY .w, so
    // the position the lqc2 loaded survives -- a whole-register `vf4 = VF00` throws it away.
    vec4f vf4 = load(worldPos);     // 4015470c lqc2 vf4,0(a0)
    vf4 = vmove_w(vf4, vf0);        // 40154710 vmove.w vf4,vf0
    store(layoutMatrix + 12, vf4);  // 40154714 sqc2 vf4,48(v0)

    ::iosInverseMatrix(reinterpret_cast<uint8_t*>(layoutMatrix), reinterpret_cast<const uint8_t*>(layoutMatrix));

    // === 40154728..4015474C  mat4 x vec4, all four masks 0b1111 ========================
    vec4f vf8 = load(geoPos);                  // 40154728 lqc2 vf8,0(sp)
    vec4f row0 = load(layoutMatrix + 0);       // 4015472c
    vec4f row1 = load(layoutMatrix + 4);       // 40154730
    vec4f row2 = load(layoutMatrix + 8);       // 40154734
    vec4f row3 = load(layoutMatrix + 12);      // 40154738
    acc = vmulabc_x(row0, vf8);                // 4015473c vmulabc.xyzw.x
    acc = vmaddabc_y(acc, row1, vf8);          // 40154740 vmaddabc.xyzw.y
    acc = vmaddabc_z(acc, row2, vf8);          // 40154744 vmaddabc.xyzw.z
    store(geoPos, vmaddbc_w(acc, row3, vf8));  // 40154748/4c vmaddbc.xyzw.w + sqc2

    // === 40154754..40154774  normalize pass 1 (xyz only; .w untouched) =================
    vec4f vf5 = load(geoPos);                                         // 40154754 lqc2 vf5,0(sp)
    vec4f vf7 = {vf5.x * vf5.x, vf5.y * vf5.y, vf5.z * vf5.z, 0.0f};  // 40154758 vmul.xyz (.w dead)
    float accw = vf0.w * vf7.x;                                       // 4015475c vmulabc.w.x  ACC,vf0,vf7
    accw += vf0.w * vf7.y;                                            // 40154760 vmaddabc.w.y ACC,vf0,vf7
    vf7.w = accw + vf0.w * vf7.z;                                     // 40154764 vmaddbc.w.z  vf7,vf0,vf7
    float q = vrsqrt(vf0.w, vf7.w);                                   // 40154768 vrsqrt Q,vf0w,vf7w (+vwaitq)
    vf5 = {vf5.x * q, vf5.y * q, vf5.z * q, vf5.w};                   // 40154770 vmulq.xyz vf5,vf5,Q
    store(dirXZ, vf5);                                                // 40154774 sqc2 vf5,0(v0)

    dirXZ[1] = 0.0f;

    // === 4015477C..4015479C  normalize pass 2, same idiom on the flattened vector ======
    vf5 = load(dirXZ);                                          // 4015477c lqc2 vf5,0(v0)
    vf7 = {vf5.x * vf5.x, vf5.y * vf5.y, vf5.z * vf5.z, 0.0f};  // 40154780 vmul.xyz
    accw = vf0.w * vf7.x;                                       // 40154784 vmulabc.w.x
    accw += vf0.w * vf7.y;                                      // 40154788 vmaddabc.w.y
    vf7.w = accw + vf0.w * vf7.z;                               // 4015478c vmaddbc.w.z
    q = vrsqrt(vf0.w, vf7.w);                                   // 40154790 vrsqrt (+40154794 vwaitq)
    vf5 = {vf5.x * q, vf5.y * q, vf5.z * q, vf5.w};             // 40154798 vmulq.xyz
    store(dirXZ, vf5);                                          // 4015479c sqc2 vf5,0(v0)

    // 401547a0/a4/a8 iosGetATan2fExact(f12 = sp+0x10 = .x, f13 = sp+0x18 = .z); 401547ac f1 = f0.
    const float heading = ::kernel::iosGetATan2fExact(dirXZ[0], dirXZ[2]);

    if (-3.1415927410125732f <= heading && heading <= 3.1415927410125732f) {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            obj, ::kernel::ps2mem::ps2ptr<const ScriptCtrlDef>(static_cast<std::uint32_t>(frontCtrlDef))->statusBit);
    } else {
        ::manager::CharaCtrlSetScriptCtrlStatus(
            obj, ::kernel::ps2mem::ps2ptr<const ScriptCtrlDef>(static_cast<std::uint32_t>(backCtrlDef))->statusBit);
    }
}

void updateUserPathWork(std::uintptr_t ownerObj, std::uintptr_t pathWorkAddr);  // 0x401F3BA8
void updateHumanCtrlWork(uint8_t* arg0, uint8_t* arg1, uint8_t* arg2);          // 0x4020B560
void updateGazeIKWork(::manager::CharacterClass* aiWork, const float* src);     // 0x402286B8
extern void setAttainRangeData(float p1, float p2, float p3, float p4, std::intptr_t path, const void* range);
// Spelled exactly as its one definition, gamecore::_setExecBaseMoveWork(void*, std::uint32_t)
// (0x401DF3E0: `jr ra` / `sw a1,4(a0)`).
void _setExecBaseMoveWork(void* baseMoveWork, std::uint32_t value);

bool getWayFinish(int scrWork);

inline bool getWayFinish(int scrWork);
// Exact port of guardCEMain (RETAIL GAMECORE 0x40154818)
// Name invented: not in the binary
// UPGRADED: mods -- guardCEMain is hookable
//   BUILD: RETAIL, base 0x40100000 (ghidra == image, `jal` needs no shift).  The address has no
inline void guardCEMain(void* guardWork) {
    AOM_MOD_HOOK(guardCEMain, guardWork);
    const std::uintptr_t work = reinterpret_cast<std::uintptr_t>(guardWork);          // s2, 0x40154820
    const std::uintptr_t path = work + offsetof(::gamecore::GuardCEWork, path);       // s3 / s5, 0x40154828/38
    const std::uintptr_t ctrl = work + offsetof(::gamecore::GuardCEWork, humanCtrl);  // s4, 0x40154830

    // 0x40154818 opens a 128-byte frame; the two 16-byte scratch buffers it uses are sp+0x00 and
    // sp+0x10 (s7, latched at 0x4015486C).  Everything else in the frame is saved registers.
    alignas(16) uint8_t buf00[16]{};  // sp+0x00
    alignas(16) uint8_t buf10[16]{};  // sp+0x10 == s7

    const float f20 = 1.0f;  // 0x40154860/64 lui at,0x3f80 / mtc1 at,f20
    const uint32_t s8 = 1;   // 0x4015485c addiu s8,zero,1 (delay slot)

    // s6 -- the sub-thread this body drives, taken ONCE outside the loop.
    void* const mainObj = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));  // 0x40154858

    for (;;) {  // 0x40154870 .. 0x40154a0c `beq zero,zero,0x40154870`
        // s0 -- re-read every frame, NOT reused from s6 above.
        void* const obj = reinterpret_cast<void*>(
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));  // 0x40154870

        // 0x40154878/80 `lw v0,0(&GameObject_DORMIN_P)`, then 0x4015488C `lw s1,8(v0)` in the
        // NEXT call's delay slot -- so the handle is loaded before the reset runs.
        const int32_t dorminObj = static_cast<int32_t>(::kernel::xff_import::importedRecordField(
            "GameObject_DORMIN_P", offsetof(::gamecore::GameObject, loadedObj)));  // s1

        ::manager::CharaCtrlResetAllScriptCtrlStatus(obj);  // 0x40154888

        updateUserPathWork(reinterpret_cast<std::uintptr_t>(obj), path);  // 0x40154894
        updateHumanCtrlWork(reinterpret_cast<uint8_t*>(obj), reinterpret_cast<uint8_t*>(ctrl),
                            reinterpret_cast<uint8_t*>(path));  // 0x401548a4

        // 0x401548AC GetCharacterClass(obj) -> v0, latched into s0 by the 0x401548BC delay slot
        // WHILE 0x401548B8 GetLayoutClass(dorminObj) is running; 0x401548C0 then reads the
        // LAYOUT class's v0, not the character class's.
        ::manager::CharacterClass* const charClass =
            ::manager::GetCharacterClass(reinterpret_cast<uint8_t*>(obj));  // 0x401548ac
        ::manager::LayoutClass* const layoutClass = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(dorminObj)));  // 0x401548b8
        updateGazeIKWork(
            charClass,
            ::kernel::ps2mem::ps2ptr<const float>(static_cast<std::uint32_t>(layoutClass->posPtr.addr)));  // 0x401548c4

        // 0x401548D0 / 0x401548D8 read the two ScriptCtrlDef words nico_guardCStart and
        // nico_guardEStart seed into +0x3CB0 / +0x3CB4 -- which pair decides guard C from guard E.
        guardDamageMain(mainObj, reinterpret_cast<::gamecore::GuardCEWork*>(work)->damageFrontCtrl,
                        reinterpret_cast<::gamecore::GuardCEWork*>(work)->damageBackCtrl);  // 0x401548d4

        // 0x401548DC/E4/F0 set a0 = buf10, a2 = 16, a1 = 0 for the 0x401549A0 memset; they run
        // unconditionally and are simply overwritten on the other arm.
        if (guardSwordPickedUp() != 0) {
            // 0x401549A0 arm -- re-aim the path work at the next path event and resume base move.
            std::memset(buf10, 0, 16);                                                     // 0x401549a0
            *reinterpret_cast<float*>(buf10 + 12) = f20;                                   // 0x401549d0 (delay)
            setAttainRangeData(0.0f, 1.0f, 3.1415925f, 10.0f, path, buf10);                // 0x401549cc
            getPointPosFromEvent(static_cast<int>(path), static_cast<int16_t>(0), buf00);  // 0x401549dc
            setAttainmentPos(static_cast<std::intptr_t>(path), buf00);                     // 0x401549e8
            _setExecBaseMoveWork(reinterpret_cast<void*>(ctrl), 1u);                       // 0x401549f4
        } else {
            uint32_t* const pickupLatch = &guardSwordPickupLatch();                            // s0, 0x401548f4/f8
            if (*pickupLatch == 0) {                                                           // 0x401548fc/40154900
                if (getWayFinish(static_cast<int>(path)) != 0 &&                               // 0x40154908/40154910
                    reinterpret_cast<::gamecore::GuardCEWork*>(work)->swordPickupSent == 0) {  // 0x40154918/4015491c
                    // 0x40154920/28 `lw v0,0(&ScriptCtrlDef_SCRGuardSwordPickup)`, then
                    // 0x40154930 `lw a1,4(v0)` -- the record's key, +4 into the ctrl-def.
                    ::manager::CharaCtrlSetScriptCtrlStatus(
                        mainObj, ::kernel::xff_import::importedRecordField(
                                     "ScriptCtrlDef_SCRGuardSwordPickup",
                                     offsetof(::gamecore::ScriptCtrlDef, statusBit)));       // 0x4015492c
                    reinterpret_cast<::gamecore::GuardCEWork*>(work)->swordPickupSent = s8;  // 0x40154934
                    *pickupLatch = s8;                                                       // 0x4015493c (delay)
                }
            } else if (reinterpret_cast<::gamecore::GuardCEWork*>(work)->swordPickupSent != 0) {  // 0x40154904/40154940
                // 0x40154948 arm -- pickup already signalled for this guard: stop the base move.
                _setExecBaseMoveWork(reinterpret_cast<void*>(ctrl), 0u);  // 0x40154948
            } else {
                // 0x40154958 arm -- widen the attain range instead (f13 = 2.0f here, not 1.0f).
                std::memset(buf00, 0, 16);                                       // 0x40154960
                *reinterpret_cast<float*>(buf00 + 12) = f20;                     // 0x40154994 (delay)
                setAttainRangeData(0.0f, 2.0f, 3.1415925f, 10.0f, path, buf00);  // 0x40154990
            }
        }

        // 0x401549FC calls isysGetThisSubThread and DISCARDS v0 -- 0x40154A08 overwrites a0 with
        // the literal 1 in the scrRunM delay slot.  Kept because the call is in the binary.
        (void)::kernel::isysGetThisSubThread();  // 0x401549fc
        scrRunM(1);                              // 0x40154a04
    }
}

inline void initGuardCEWork(void* guardWork);

// Exact port of nico_guardCStart (RETAIL GAMECORE 0x40154BB8)
// UPGRADED: mods -- nico_guardCStart is hookable
inline void nico_guardCStart() {
    AOM_MOD_HOOK(nico_guardCStart);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));  // 0x40154bcc

    void* partition = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x3cf3))));

    // 0x40154bec/bf0/bf4
    ::manager::ScriptCharacterClass* charClass =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(thisThread));
    // RETAIL 40154bf4 / 40154cb4 `sw s0,4604(v0)` -- 4 bytes.
    charClass->ownedMemory = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(partition));

    ::manager::CharaCtrlResetCtrlStatus(thisThread);           // 0x40154bf8
    ::manager::CharaCtrlResetAllScriptCtrlStatus(thisThread);  // 0x40154c00

    ::manager::ScriptCharacterClass* charClass2 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(thisThread));  // 0x40154c08
    void* work = _SCRMallocAlign(partition, 0x3cc0, 0x10);                           // 0x40154c1c (a1 = 15552, a2 = 16)
    // RETAIL 40154c30 `sw s0,4608(s2)` -- 4 bytes.  Delay slot, runs FIRST.
    charClass2->aiWork.addr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(work));
    ::manager::CharaCtrlResetCtrlStatus(thisThread);  // 0x40154c2c

    initGuardCEWork(work);  // 0x40154c34

    static_cast<::gamecore::GuardCEWork*>(work)->damageFrontCtrl =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRGuardCDamageFront"));
    static_cast<::gamecore::GuardCEWork*>(work)->damageBackCtrl =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRGuardCDamageBack"));

    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&guardCEMain), work);
}

// Exact port of nico_guardEStart (RETAIL GAMECORE 0x40154C78)
// UPGRADED: mods -- nico_guardEStart is hookable
inline void nico_guardEStart() {
    AOM_MOD_HOOK(nico_guardEStart);
    void* thisThread = reinterpret_cast<void*>(
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(::kernel::isysGetThisSubThread())));  // 0x40154c8c

    void* partition = reinterpret_cast<void*>(
        static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::iosCreatePartition(::kernel::rootPtn, 0x3cf3))));

    // 0x40154cac/cb0/cb4
    ::manager::ScriptCharacterClass* charClass =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(thisThread));
    // RETAIL 40154bf4 / 40154cb4 `sw s0,4604(v0)` -- 4 bytes.
    charClass->ownedMemory = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(partition));

    ::manager::CharaCtrlResetCtrlStatus(thisThread);           // 0x40154cb8
    ::manager::CharaCtrlResetAllScriptCtrlStatus(thisThread);  // 0x40154cc0

    ::manager::ScriptCharacterClass* charClass2 =
        ::manager::GetScriptCharacterClass(reinterpret_cast<uint8_t*>(thisThread));  // 0x40154cc8
    void* work = _SCRMallocAlign(partition, 0x3cc0, 0x10);                           // 0x40154cdc (a1 = 15552, a2 = 16)
    // RETAIL 40154cf0 `sw s0,4608(s2)` -- 4 bytes.  Delay slot, runs FIRST.
    charClass2->aiWork.addr = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(work));
    ::manager::CharaCtrlResetCtrlStatus(thisThread);  // 0x40154cec

    initGuardCEWork(work);  // 0x40154cf4

    static_cast<::gamecore::GuardCEWork*>(work)->damageFrontCtrl =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRGuardEDamageFront"));
    static_cast<::gamecore::GuardCEWork*>(work)->damageBackCtrl =
        ::kernel::xff_import::rd32(::kernel::xff_import::resolveImport("ScriptCtrlDef_SCRGuardEDamageBack"));

    ::kernel::isysJumpSubThread(reinterpret_cast<void*>(&guardCEMain), work);
}

}  // namespace gamecore
