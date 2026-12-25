#pragma once
#include <cstddef>
#include <cstring>
#include <cstdint>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/math/ios_math_constants.h"  // ::ZeroVector (KERNEL 0x40033030)
#include "../../manager/geometry/layout_class_struct.h"
#include "scr_data_ctrl_work_struct.h"
#include "scr_attack_data_struct.h"
#include "../../manager/animation/skel_focus_def_struct.h"
#include "scr_mode_status_struct.h"
#include "../../manager/collision/judge_volume_info_struct.h"

namespace manager {
int32_t GetJudgeVolumeClass(int32_t obj);  // 0x4026C510 (jal @0x401F36D0) — collision/get_judge_volume_class.h:30
int32_t GetJudgeVolumeClassObjectGroup(int32_t vol, const uint32_t* packed);     // 0x4026C8A0 (jal @0x401F39A0)
int32_t ScriptAnimationObjOfJudgeVolumeObject(int32_t* volumeOut, int32_t obj);  // 0x40289020 (jal @0x401F39DC)
void ExchangeLWQuaternion(uint8_t* output,
                          const uint8_t* quatInput);  // 0x402AF6D0 (jal @0x401F3A44)
int SetCharacterObjMotionShiftCallBackEntry(uint8_t* charClass, int index, uint32_t func, uint32_t param1,
                                            uint32_t param2, uint32_t param3);

int32_t CheckPositionInsideOfJudgeVolumeObject(int32_t* resultBuf, int32_t obj, const uint32_t* resource,
                                               const float* posParam);
}

namespace kernel {
int32_t isysGroupForFirst(int32_t groupId);    // 0x40019690 (jal @0x401F39AC)
int32_t isysGroupForNext(int32_t prevObjPtr);  // 0x40019C50 (jal @0x401F39C0)
void isysGroupForExit(int32_t objPtr);         // 0x40019D38 (jal @0x401F39FC)
}

bool check_scrdata_pair_condition(void* charaObj, ::gamecore::SCRAttackData* attackData);          // 0x401F49F8
bool current_obj_in_ref_list(void* charaObj, const uint32_t* packedRef);                           // 0x401F4380
uint32_t get_scrdata_ctrl_field_by_type(void* charaObj, const void* attackData);                   // 0x401F4980
uint32_t* select_scrdata_ref_by_condition(void* charaObj, ::gamecore::SCRAttackData* attackData);  // 0x401F4B00
void resetAttackWork(uint64_t charaObj);                                                           // 0x401F4518
void processScrDataCtrlEntry(void* obj, void* targetObj);                                          // 0x401F4070

namespace gamecore {

// Forward declarations for gamecore callees
SCRDataCtrlWork*
getSCRDataCtrlWork(void* obj);  // link/bridges/gamecore_to_manager.h — ONE param (a0 forwarded from 0x401F34B0)
std::int32_t equipmentInvisibilityCloak();  // returns long
std::int32_t execCondition(uint64_t obj, uint64_t param);
void setSCRAttainRange(uint64_t pathWorkAddr, uint32_t* rangeRef);  // attain_range_and_facing_damage_send.h:13
void setTmpBasePos(int32_t obj, int pathWork);
void setAttainRangeData(float p1, float p2, float p3, float p4, std::intptr_t pathWork, const void* rangeData);
bool getWayFinish(int pathWorkRaw);  // way_finish_flags_and_fall_rock_counter.h:67
void SCRSetCharacterObjPinAttackIKTargetInfo(uint64_t charaObj, uint32_t ikIndex, uint64_t* targetPos,
                                             void* judgeVolumeRef,
                                             uint32_t clipToCollision);  // 0x40136010

// Exact port of updateAttackWork (RETAIL GAMECORE 0x40214150)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x401F3480 -- script control work offsets
// UPGRADED: mods -- updateAttackWork is hookable
//   a0 = object (s2), a1 = target object (sp+0xA0). The attack table at the attack work
//   holds 0x54-byte entries; an entry is live while its +0x24 ref resolves.
inline void updateAttackWork(uint64_t ownerObj, uint32_t targetObj) {
    AOM_MOD_HOOK(updateAttackWork, ownerObj, targetObj);
    using namespace vu0;
    extern int DldSysUndefSymbol;            // KERNEL 0x40032F94, storage link/link_globals.cpp
    extern std::uint8_t* const gcGlobalVar;  // 0x40209000

    using ::kernel::ps2mem::ps2ptr;

    // sp+0..0x5F judge-volume info (filled by the judge-volume calls), sp+0x60..0x9F matrix.
    alignas(16)::manager::JudgeVolumeInfo volumeRec;
    alignas(16) float rotRow0[4];
    alignas(16) float rotRow1[4];
    alignas(16) float rotRow2[4];
    alignas(16) float rotRow3[4];
    void* const obj = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(ownerObj)));
    const int32_t obj32 = static_cast<int32_t>(static_cast<uint32_t>(ownerObj));

    uint8_t* const dc = reinterpret_cast<uint8_t*>(::gamecore::getSCRDataCtrlWork(obj));  // sp+0xA4
    ::gamecore::SCRDataCtrlWork* const dcObj = reinterpret_cast<::gamecore::SCRDataCtrlWork*>(dc);
    const uint32_t dcAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(dc));
    ::gamecore::SCRDataCtrlWork* const dcAddrObj = ::kernel::ps2mem::ps2ptr<::gamecore::SCRDataCtrlWork>(dcAddr);
    uint32_t modeRec = 0;
    {
        const uint32_t ref = dcAddrObj->nowMode.addr;  // sp+0xA8
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
            modeRec = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
    }
    ::manager::LayoutClass* const target =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(targetObj)))));  // sp+0xB0

    const float dt = gcGlobal()->animeDelta;
    dcObj->attackPassageTime = dcObj->attackPassageTime + dt;
    dcObj->attackEntryTime = dcObj->attackEntryTime + dt;
    if (0.0f < dcObj->attackCooldown) {
        const float left = dcObj->attackCooldown - dt;
        dcObj->attackCooldown = (left <= 0.0f) ? 0.0f : left;
    }

    if (dcObj->attackEntry.addr != 0u)
        ::check_scrdata_pair_condition(obj,
                                       ::kernel::ps2mem::ps2ptr<::gamecore::SCRAttackData>(dcObj->attackEntry.addr));
    const uint32_t root = dcObj->attackTable.addr;  // sp+0xAC
    if (root == 0u)
        return;

    {  // 0x401F35C8: enter at the +0x24 test
        uint32_t e = root;
        for (int idx = 0;; ++idx, e += sizeof(::gamecore::SCRAttackData)) {
            uint32_t live = 0;
            {
                const uint32_t ref = e + offsetof(::gamecore::SCRAttackData, defaultJudgeVolume);
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                    live = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            if (live == 0u)
                break;
            uint32_t shift = 0;
            {
                const uint32_t ref = e + offsetof(::gamecore::SCRAttackData, shiftCallbackMotion);
                const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                    shift = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                            tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
            }
            ::manager::SetCharacterObjMotionShiftCallBackEntry(
                static_cast<uint8_t*>(obj), idx, shift,
                ::kernel::name_registry::handleOf(::kernel::name_registry::fn::gamecore::maybe_select_scrdata_ctrl_ref),
                ::kernel::name_registry::handleOf(
                    ::kernel::name_registry::fn::gamecore::clear_and_increment_scrdata_ctrl),
                e);
        }
    }

    uint32_t cur = 0u;  // a1 at 0x401F3B64
    if (equipmentInvisibilityCloak() != 0) {
        dcObj->attackEntry.addr = 0u;
    } else {
        cur = dcObj->attackEntry.addr;
        if (cur == 0u || ps2ptr<::gamecore::SCRAttackData>(cur)->reselectTime < dcObj->attackEntryTime) {
            const int32_t judgeClass = ::manager::GetJudgeVolumeClass(obj32);  // sp+0xB4
            // An entry passes when its condition holds, the object is in its ref list, the target lies
            // inside its judge volume, and its ctrl field is set; each test short-circuits.
            int32_t pick = -1;      // s4
            int32_t fallback = -1;  // s7
            {                       // 0x401F36F0 enters at the +0x24 test
                uint32_t e = root;
                for (int32_t n = 0;; ++n, e += sizeof(::gamecore::SCRAttackData)) {
                    uint32_t live = 0;
                    {
                        const uint32_t ref = e + offsetof(::gamecore::SCRAttackData, defaultJudgeVolume);
                        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                            live = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                   tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                    }
                    if (live == 0u)
                        break;
                    uint32_t vol = 0;
                    {
                        const uint32_t ref = e + offsetof(::gamecore::SCRAttackData, firstPassJudgeVolume);
                        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                            vol = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                  tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                    }
                    if (vol != 0u &&
                        ::gamecore::execCondition(ownerObj, e + offsetof(::gamecore::SCRAttackData, condition)) != 0 &&
                        ::current_obj_in_ref_list(
                            obj, ps2ptr<const uint32_t>(e + offsetof(::gamecore::SCRAttackData, objList))) != 0u &&
                        ::manager::CheckPositionInsideOfJudgeVolumeObject(
                            reinterpret_cast<int32_t*>(&volumeRec), obj32,
                            ps2ptr<const uint32_t>(e + offsetof(::gamecore::SCRAttackData, firstPassJudgeVolume)),
                            ps2ptr<const float>(target->posPtr.addr)) != 0 &&
                        ::get_scrdata_ctrl_field_by_type(obj, ps2ptr<const uint8_t>(e)) != 0u) {
                        pick = n;
                        break;
                    }
                    if (fallback == -1 && ps2ptr<::gamecore::SCRAttackData>(e)->fallbackFlag == 1u)
                        fallback = n;
                }
            }
            if (pick == -1) {  // 0x401F3820
                uint32_t e = root;
                for (int32_t n = 0;; ++n, e += sizeof(::gamecore::SCRAttackData)) {
                    uint32_t live = 0;
                    {
                        const uint32_t ref = e + offsetof(::gamecore::SCRAttackData, defaultJudgeVolume);
                        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
                        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                        if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                            live = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                   tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
                    }
                    if (live == 0u)
                        break;
                    if (::gamecore::execCondition(ownerObj, e + offsetof(::gamecore::SCRAttackData, condition)) != 0 &&
                        ::current_obj_in_ref_list(
                            obj, ps2ptr<const uint32_t>(e + offsetof(::gamecore::SCRAttackData, objList))) != 0u &&
                        ::manager::CheckPositionInsideOfJudgeVolumeObject(
                            reinterpret_cast<int32_t*>(&volumeRec), obj32,
                            static_cast<const uint32_t*>(static_cast<const void*>(
                                ::select_scrdata_ref_by_condition(obj, ps2ptr<::gamecore::SCRAttackData>(e)))),
                            ps2ptr<const float>(target->posPtr.addr)) != 0 &&
                        ::get_scrdata_ctrl_field_by_type(obj, ps2ptr<const uint8_t>(e)) != 0u) {
                        pick = n;
                        break;
                    }
                }
            }
            if (pick == -1) {
                if (fallback == -1) {  // 0x401F3958
                    ::gamecore::setSCRAttainRange(dcAddr,
                                                  ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(
                                                      modeRec + offsetof(::gamecore::SCRFixStatus, attainRange))));
                    ::resetAttackWork(ownerObj);
                    return;
                }
                pick = fallback;
            }

            const uint32_t entry = root + static_cast<uint32_t>(pick) * sizeof(::gamecore::SCRAttackData);
            const int32_t group = ::manager::GetJudgeVolumeClassObjectGroup(
                judgeClass, ::kernel::ps2mem::ps2ptr<const uint32_t>(static_cast<std::uint32_t>(
                                entry + offsetof(::gamecore::SCRAttackData, judgeVolumeGroup))));
            bool found = false;
            int32_t member = 0;  // s1
            for (int32_t it = ::kernel::isysGroupForFirst(group); it != 0; it = ::kernel::isysGroupForNext(it)) {
                member = it;  // 0x401F39D4 `lw s1,0(s0)`: the host walk already yields the object
                if (::manager::ScriptAnimationObjOfJudgeVolumeObject(reinterpret_cast<int32_t*>(&volumeRec), member) !=
                    0) {
                    found = true;
                    break;
                }
            }
            if (member != 0)
                ::kernel::isysGroupForExit(member);
            if (!found)
                return;

            if (dcObj->attackEntry.addr != entry) {
                dcObj->attackEntryTime = 0.0f;
                ::gamecore::setTmpBasePos(obj32, static_cast<int>(dcAddr));
            }
            dcObj->attackEntry.addr = entry;

            // 0x401F3A44: the volume's quaternion (sp+0x30) to a matrix, then sp+0x20 through it.
            ::manager::ExchangeLWQuaternion(reinterpret_cast<uint8_t*>(volumeRec.parentLocalQuat),
                                            reinterpret_cast<const uint8_t*>(volumeRec.parentLocalQuat));
            {
                const vec4f vf12 = {1.0f, 1.0f, 1.0f, 0.0f};
                const vec4f q = load(volumeRec.parentLocalQuat);
                const vec4f vf11 = {q.y, q.z, q.x, q.w};
                const vec4f vf10 = {q.y + vf11.x * vf12.x, q.z + vf11.y * vf12.y, q.x + vf11.z * vf12.z, 0.0f};
                const vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
                const vec4f acc = {vf11.y * vf10.z, vf11.z * vf10.x, vf11.x * vf10.y, 0.0f};
                vec4f vf15 = {acc.x + vf10.x * vf11.w, acc.y + vf10.y * vf11.w, acc.z + vf10.z * vf11.w, 0.0f};
                vec4f vf16 = {acc.x - vf10.x * vf11.w, acc.y - vf10.y * vf11.w, acc.z - vf10.z * vf11.w, 0.0f};
                vec4f vf17 = {vf13.y + vf13.x, vf13.z + vf13.y, vf13.x + vf13.z, 0.0f};
                vf15 = {vf15.y, vf15.z, vf15.x, 0.0f};
                vec4f vf14 = {1.0f - vf17.x, 1.0f - vf17.y, 1.0f - vf17.z, 0.0f};
                vf17 = vmove_yz(vf17, vf14);
                vf14 = vmove_y(vf14, vf16);
                vf16 = vmove_y(vf16, vf15);
                vf15 = vmove_y(vf15, vf17);
                vf14 = vmove_z(vf14, vf15);
                vf15 = vmove_z(vf15, vf16);
                vf16 = vmove_z(vf16, vf17);
                store(rotRow0, vf14);
                store(rotRow1, vf15);
                store(rotRow2, vf16);
                store(rotRow3, VF00);
            }
            store(volumeRec.parentLocalPos, mat4_mul_vec4(load(rotRow0), load(rotRow1), load(rotRow2), load(rotRow3),
                                                          load(volumeRec.parentLocalPos)));

            if (volumeRec.type == 0) {
                const float arcAngle = volumeRec.shapeParams[0];
                const float f0 = volumeRec.shapeParams[1];
                const float f13 = volumeRec.scale[2];
                const float f15 = volumeRec.scale[1];
                float f12;
                float halfArcAngle;
                if (0x1.7e0484p+2f < arcAngle && f0 == 0.0f) {  // 0x40BF0242
                    f12 = 0.0f;
                    halfArcAngle = 0x1.921fb4p+1f;  // 0x40490FDA
                } else {
                    f12 = f13 * f0;
                    halfArcAngle = arcAngle * 0.5f;
                }
                ::gamecore::setAttainRangeData(f12, f13, halfArcAngle, f15, static_cast<std::intptr_t>(dcAddr),
                                               reinterpret_cast<uint8_t*>(volumeRec.parentLocalPos));
            }
            cur = dcObj->attackEntry.addr;
        }
    }

    if (cur == 0u)
        return;  // 0x401F3B64
    if (!(dcObj->attackCooldown <= 0.0f)) {
        if (ps2ptr<::gamecore::SCRAttackData>(cur)->waitWayFinish == 0u)
            return;
        if (!getWayFinish(static_cast<int>(dcAddr)))
            return;
        cur = dcObj->attackEntry.addr;
    }
    const void* res = ::select_scrdata_ref_by_condition(obj, ps2ptr<::gamecore::SCRAttackData>(cur));
    const bool inside = ::manager::CheckPositionInsideOfJudgeVolumeObject(
                            reinterpret_cast<int32_t*>(&volumeRec), obj32, static_cast<const uint32_t*>(res),
                            ps2ptr<const float>(target->posPtr.addr)) != 0;
    if (inside && ::get_scrdata_ctrl_field_by_type(obj, ps2ptr<const uint8_t>(dcObj->attackEntry.addr)) != 0u) {
        const uint32_t e = dcObj->attackEntry.addr;
        uint32_t key1 = 0;
        {
            const uint32_t ref = e + offsetof(::gamecore::SCRAttackData, scriptCtrlStatusA);
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                key1 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        uint32_t key2 = 0;
        {
            const uint32_t ref = e + offsetof(::gamecore::SCRAttackData, scriptCtrlStatusB);
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                key2 = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (key1 != 0u)
            ::manager::CharaCtrlSetScriptCtrlStatus(obj, ps2ptr<::gamecore::ScriptCtrlDef>(key1)->statusBit);
        if (key2 != 0u)
            ::manager::CharaCtrlSetScriptCtrlStatus(obj, ps2ptr<::gamecore::ScriptCtrlDef>(key2)->statusBit);
        const uint32_t attackEntryAddr = dcObj->attackEntry.addr;
        uint32_t pin = 0;
        {
            const uint32_t ref = attackEntryAddr + offsetof(::gamecore::SCRAttackData, pinAttackIkTarget);
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<uint32_t>(DldSysUndefSymbol))
                pin = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                      tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        }
        if (pin == 0u)
            return;
        ::gamecore::SCRSetCharacterObjPinAttackIKTargetInfo(
            ownerObj, static_cast<uint32_t>(ps2ptr<::manager::SkelFocusDef>(pin)->focusNode),
            reinterpret_cast<uint64_t*>(static_cast<uintptr_t>(target->posPtr.addr)),
            reinterpret_cast<void*>(
                static_cast<uintptr_t>(attackEntryAddr + offsetof(::gamecore::SCRAttackData, pinAttackJudgeVolume))),
            ps2ptr<::gamecore::SCRAttackData>(attackEntryAddr)->pinAttackIkParam);
        return;
    }
    if (static_cast<uint32_t>(dcAddrObj->ctrlType) == 1u) {
        ::processScrDataCtrlEntry(obj, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(targetObj)));
    }
}

}  // namespace gamecore
