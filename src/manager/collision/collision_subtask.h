#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "../../debug/debug_hooks_backend.h"

#include <cstdint>
#include <cmath>
#include <cstdio>   // [csub-body] one-shot row-eval diagnostic (env AOM_DIAG_SCHAR)
#include <cstdlib>  // getenv
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/math/ios_math.h"         // kernel::iosGetRotYVector (0x4000c130)
#include "../../link/extern_c_forward_decls.h"  // canonical unresolved helper decls
#include "../character/character_class_struct.h"
#include "../../gamecore/script/scr_mode_status_struct.h"

// ==========================================
// Unported externs — called by this function
// ==========================================
namespace manager {
extern int32_t DldSysUndefSymbol;
}

extern "C" {

extern uint32_t MotOriKind_TURN;                        // s4+0x100 check → RCMotionDirection(s1, s4+0x90)
extern uint32_t MotOriKind_GLOBAL_XP;                   // RCMotionDirection(s1, XUnitVectorInv cached 0x330a0)
extern uint32_t MotOriKind_GLOBAL_XM;                   // RCMotionDirection(s1, XUnitVector cached 0x33050)
extern uint32_t MotOriKind_GLOBAL_ZP;                   // RCMotionDirection(s1, ZUnitVectorInv cached 0x330c0)
extern uint32_t MotOriKind_GLOBAL_ZM;                   // RCMotionDirection(s1, ZUnitVector cached 0x33070)
extern uint32_t MotOriKind_SLOPEHEAD_TURN;              // RCMotionDirectionByGPTop(s1)
extern uint32_t MotOriKind_WINDDIR;                     // RCMotionDirection(s1, s4+0x190)
extern uint32_t MotOriKind_WINDINVDIR;                  // VU0 normalize of -(s4+0x190) → RCMotionDirection
extern uint32_t MotOriKind_WINDINVDIR_NATIVESPEED;      // VU0 normalize of -(s4+0x160) → RCMotionDirection
extern uint32_t MotOriKind_ADD_ROOTPOS_OFFSET;          // VU0 sqrt(*(s4+0x80))*s4+0x90 → RCRootOffset
extern uint32_t MotOriKind_SLOPETAIL_TURN;              // RCMotionDirectionByGPTail(s1)
extern uint32_t MotOriKind_RADICON_TURN;                // RCMotionTurnLevel(-*(s4+0x88), s1)
extern uint32_t MotOriKind_FORCE_RADICON_MAXLEFTTURN;   // RCMotionTurnLevel(-1.0f, s1)
extern uint32_t MotOriKind_FORCE_RADICON_MAXRIGHTTURN;  // RCMotionTurnLevel(1.0f, s1)
extern uint32_t MotOriKind_RADICON_TURN_INVERSE;        // RCMotionTurnLevel(*(s4+0x88), s1)
extern uint32_t MotOriKind_MOTPLAYSPEEDUP;              // RCMotionPlaySpeedUp(s1)
extern uint32_t MotOriKind_MOTPLAYSPEEDDOWN;            // RCMotionPlaySpeedDown(s1)
extern uint32_t MotOriKind_MOTPLAYSPEEDDOWN2;           // RCMotionPlaySpeedDown2(s1)
extern uint32_t MotOriKind_AIRRESIST_MOVE;              // RCWindForceMove(s1)
extern uint32_t MotOriKind_SLIP;                        // RCSlip(s1)
extern uint32_t MotOriKind_NOCLIMBABLESLIP;             // RCNoClimbableSlip(s1)
extern uint32_t MotOriKind_CTRLCHANGE;                  // link list head swap (restarts traversal)
extern uint32_t MotOriKind_WALLAVOIDTURN;               // quat-to-matrix, angle=clamp(*(s1+0xd8c))
extern uint32_t MotOriKind_WALLATTACKTURN;              // quat-to-matrix, angle=*(s1+0xd8c)
extern uint32_t MotOriKind_CURRENTOBJECTSELECTOR;       // final comparison: callback only (bit 1 set)
}

// Exact port of collisionSubtaskDispatch (RETAIL MANAGER 0x4024F628)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4024AE40 -- WINDINVDIR_NATIVESPEED kind, a cc+0x9B0 dead zone on the radicon turns, one deg-to-rad constant on the wall turns
// UPGRADED: mods -- collisionSubtaskDispatch is hookable
//   Traverses ISys linked list from controlMode, processes child collision data through
//   wire_evalCharaCtrlConditionRow, dispatches to type-specific handlers, and updates final state at stagedScriptControlButton.
inline void collisionSubtaskDispatch(int32_t obj, uint8_t* charClass, int32_t collData, void* data, uint8_t flag) {
    AOM_MOD_HOOK(collisionSubtaskDispatch, obj, charClass, collData, data, flag);
    ::manager::CharacterClass* const charClassObj = reinterpret_cast<::manager::CharacterClass*>(charClass);
    using namespace vu0;
    const int32_t ccw = static_cast<int32_t>(reinterpret_cast<uintptr_t>(charClass));  // for the int32_t callees
    const ::manager::CharaControlInput* const input =
        ::kernel::ps2mem::ps2ptr<::manager::CharaControlInput>(static_cast<uint32_t>(collData));

    namespace pm = ::kernel::ps2mem;
    int32_t sentinel = ::manager::DldSysUndefSymbol;
    uint32_t headRec = charClassObj->controlMode;  // a1
    int32_t passedFlagBit = -1;

    bool restart = true;
    while (restart && headRec != 0) {
        restart = false;
        {
            // ---- Decode linked list head to get child count from offset +0x0c ----
            uint32_t headTag = pm::ps2ptr<::manager::ControlModeDef>(headRec)->rowsRef;
            int32_t count = 0;
            {
                int32_t headId = 0;
                uint32_t off = headTag & ::kernel::ps2mem::kBackRefOffsetMask;
                if (off != 0) {
                    headId = *pm::ps2ptr<int32_t>(headRec - off);
                }
                if (headId != 0 && headId != sentinel) {
                    count =
                        static_cast<int32_t>(pm::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(headId))->count);
                }
            }

            // ---- Decode again (same tag) for the row-base pointer (s3, SEPARATE from a1) ----
            uint32_t rowCursor = 0;
            {
                int32_t headId = 0;
                uint32_t off = headTag & ::kernel::ps2mem::kBackRefOffsetMask;
                if (off != 0) {
                    headId = *pm::ps2ptr<int32_t>(headRec - off);
                }
                if (headId == 0 || headId == sentinel) {
                    rowCursor = 0;
                } else {
                    uint32_t index =
                        (headTag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                    const ::kernel::SheetHeader* const header =
                        pm::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(headId));
                    rowCursor = header->dataAdrs + index * header->type->recordSize;
                }
            }

            // ---- [csub-head] one-shot diag (env AOM_DIAG_SCHAR): why the row loop
            // (and thus the main-motion default branch) is/ISN'T entered.  Captures the
            // controlMode head resolution + the row COUNT (*(headId+0xc)).  Read-only. ----
            {
                static int s_csubHeadBudget = 6;
                if (s_csubHeadBudget > 0 && AOM_DBG_ON(DiagSchar)) {
                    --s_csubHeadBudget;
                    int32_t hId = 0;
                    uint32_t hOff = headTag & ::kernel::ps2mem::kBackRefOffsetMask;
                    if (hOff != 0)
                        hId = *pm::ps2ptr<int32_t>(charClassObj->controlMode - hOff);
                    AOM_DBG_ERR(
                        "[csub-head] controlMode=0x%08x headTag=0x%08x off=0x%05x headId=0x%08x rowCount=%d puVar1=0x%08x\n",
                        (unsigned)*reinterpret_cast<int32_t*>(&charClassObj->controlMode), headTag,
                        headTag & ::kernel::ps2mem::kBackRefOffsetMask, (unsigned)hId, count, (unsigned)rowCursor);
                }
            }

            if (rowCursor == 0 || count < 1)
                break;  // 0x4009af40 blez s8 -> post-loop

            int32_t rowIndex = 0;
            uint64_t activeFlagBits =
                static_cast<uint64_t>(input->scriptCtrlStatus) | static_cast<uint64_t>(input->outsideScriptCtrlStatus);

            // ---- Inner loop: process each child entry (16 bytes per entry = 4 dwords) ----
            while (true) {
                // Resolve child data pointer from current position
                const uint32_t* const row = pm::ps2ptr<uint32_t>(rowCursor);
                uint32_t childTag = row[0];
                int32_t childHeadId = 0;
                uint32_t childOff = childTag & ::kernel::ps2mem::kBackRefOffsetMask;
                if (childOff != 0) {
                    childHeadId = *pm::ps2ptr<int32_t>(rowCursor - childOff);
                }
                uint32_t condRow = 0;
                if (childHeadId != 0 && childHeadId != sentinel) {
                    uint32_t index =
                        (childTag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                    const ::kernel::SheetHeader* const childHeader =
                        pm::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(childHeadId));
                    condRow = childHeader->dataAdrs + index * childHeader->type->recordSize;
                }

                // Process child chain via wire_evalCharaCtrlConditionRow until sentinel (value == 1)
                bool rowPasses = true;
                static int s_csubBodyBudget = 8;
                const bool diagRow = (s_csubBodyBudget > 0) && AOM_DBG_ON(DiagSchar);
                if (diagRow) {
                    --s_csubBodyBudget;
                    AOM_DBG_ERR(
                        "[csub-body] row#%d puVar1=0x%08x [0]=0x%08x piVar10=0x%08x firstKind=0x%08x handlerRef[2]=0x%08x\n",
                        rowIndex, (unsigned)rowCursor, row[0], (unsigned)condRow,
                        condRow ? *pm::ps2ptr<uint32_t>(condRow) : 0xFFFFFFFFu, row[2]);
                }
                if (condRow != 0 && pm::ps2ptr<::manager::ControlDef>(condRow)->conditionKind != 1) {
                    do {
                        int32_t result = wire_evalCharaCtrlConditionRow(obj, ccw, collData, condRow);
                        if (diagRow) {
                            AOM_DBG_ERR("[csub-body]   FUN_40248830(kind=0x%08x) -> %d\n",
                                        (unsigned)pm::ps2ptr<::manager::ControlDef>(condRow)->conditionKind, result);
                        }
                        rowPasses = false;
                        condRow += sizeof(::manager::ControlDef);
                        if (result == 0)
                            break;
                        rowPasses = true;
                    } while (pm::ps2ptr<::manager::ControlDef>(condRow)->conditionKind != 1);
                }
                if (diagRow) {
                    AOM_DBG_ERR("[csub-body]   row#%d bVar9=%d flag=%u\n", rowIndex, (int)rowPasses, flag);
                }

                // ---- Collision flag filtering (only if flag != 0) ----
                if (flag != 0) {
                    uint32_t sibTag = row[1];
                    int32_t sibHeadId = 0;
                    uint32_t sibOff = sibTag & ::kernel::ps2mem::kBackRefOffsetMask;
                    if (sibOff != 0) {
                        sibHeadId = *pm::ps2ptr<int32_t>(rowCursor + 4u - sibOff);
                    }
                    int32_t resolvedFlag = 0;
                    if (sibHeadId != 0 && sibHeadId != sentinel) {
                        uint32_t sibIndex =
                            (sibTag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                        const ::kernel::SheetHeader* const sibHeader =
                            pm::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(sibHeadId));
                        resolvedFlag =
                            static_cast<int32_t>(sibHeader->dataAdrs + sibIndex * sibHeader->type->recordSize);
                    }

                    if (resolvedFlag != 0) {
                        const ::gamecore::ScriptCtrlDef* const flagDef =
                            pm::ps2ptr<::gamecore::ScriptCtrlDef>(static_cast<uint32_t>(resolvedFlag));
                        int32_t bitIndex = static_cast<int32_t>(flagDef->statusBit);
                        int32_t flagType = static_cast<int32_t>(flagDef->statusBitMode);
                        uint64_t bitmask = activeFlagBits & (1ULL << bitIndex);

                        {
                            static int s_flagBudget = 24;
                            if (s_flagBudget > 0 && AOM_DBG_ON(DiagSchar)) {
                                --s_flagBudget;
                                AOM_DBG_ERR("[csub-flag] row#%d resolvedFlag=0x%08x bitIndex=%d flagType=%d "
                                            "uStack_60=0x%016llx bit_active=%d bVar9_pre=%d\n",
                                            rowIndex, (unsigned)resolvedFlag, bitIndex, flagType,
                                            (unsigned long long)activeFlagBits, (int)(bitmask != 0), (int)rowPasses);
                            }
                        }

                        if (flagType == ::gamecore::kScrCtrlStatusRequire ||
                            flagType != ::gamecore::kScrCtrlStatusProhibit) {
                            if (bitmask != 0)
                                rowPasses = true;
                        } else {
                            if (bitmask != 0)
                                rowPasses = false;
                        }
                    }

                    if (rowPasses && resolvedFlag != 0) {
                        passedFlagBit = static_cast<int32_t>(
                            pm::ps2ptr<::gamecore::ScriptCtrlDef>(static_cast<uint32_t>(resolvedFlag))->statusBit);
                    }
                }

                if (rowPasses) {
                    // ---- Resolve the motion kind from row[2] ----
                    {
                        uint32_t hTag = row[2];
                        int32_t hHeadId = 0;
                        uint32_t hOff = hTag & ::kernel::ps2mem::kBackRefOffsetMask;
                        if (hOff != 0) {
                            hHeadId = *pm::ps2ptr<int32_t>(rowCursor + 8u - hOff);
                        }
                        uint32_t motionKind = 0;
                        if (hHeadId != 0 && hHeadId != sentinel) {
                            uint32_t hIndex =
                                (hTag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                            const ::kernel::SheetHeader* const kindHeader =
                                pm::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(hHeadId));
                            motionKind = kindHeader->dataAdrs + hIndex * kindHeader->type->recordSize;
                        }

                        uint32_t handlerCode = 0;
                        if (AOM_DBG_ON(DiagWalk)) {
                            static int s_dh = 0;
                            if (s_dh < 8) {
                                ++s_dh;
                                AOM_DBG_ERR("[dispatch] cc=0x%08x row#%d puVar11=0x%08x *puVar11=0x%08x "
                                            "motionChangeRequest=%d requestedMotion=0x%08x animationClass=0x%08x\n",
                                            (unsigned)ccw, rowIndex, (unsigned)motionKind,
                                            motionKind ? *pm::ps2ptr<uint32_t>(motionKind) : 0u,
                                            (int)*&charClassObj->motionChangeRequest,
                                            (unsigned)*&charClassObj->requestedMotion,
                                            (unsigned)*(int32_t*)(charClassObj->animationClass));
                            }
                        }

                        if (motionKind == MotOriKind_TURN) {
                            if (input->turnYAngleValid == 0) {
                                handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                            } else {
                                RequestCharacterClassMotionDirection(
                                    ccw, pm::ps2ptr<void>(static_cast<uint32_t>(collData) + 0x90u));
                                handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                            }
                        } else if (motionKind == MotOriKind_GLOBAL_XP) {
                            RequestCharacterClassMotionDirection(ccw, (void*)::XUnitVectorInv);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_GLOBAL_XM) {
                            RequestCharacterClassMotionDirection(ccw, (void*)::XUnitVector);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_GLOBAL_ZP) {
                            RequestCharacterClassMotionDirection(ccw, (void*)::ZUnitVectorInv);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_GLOBAL_ZM) {
                            RequestCharacterClassMotionDirection(ccw, (void*)::ZUnitVector);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_SLOPEHEAD_TURN) {
                            RequestCharacterClassMotionDirectionByGPTop(ccw);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_WINDDIR) {
                            RequestCharacterClassMotionDirection(
                                ccw, pm::ps2ptr<void>(static_cast<uint32_t>(collData) + 0x190u));
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_WINDINVDIR) {
                            // VU0: load vector at collData+0x190, negate, normalize via vrsqrt/vmulq, call RequestCharacterClassMotionDirection
                            vec4f vf5 = load(pm::ps2ptr<void>(static_cast<uint32_t>(collData) + 0x190u));
                            vec4f minusOne = {-1.0f, -1.0f, -1.0f, -1.0f};
                            vf5 = vmulbc_xyz_x(vf5, minusOne);

                            vec4f vf7 = vmove_xyz(vf5, vmul(vf5, vf5));
                            vec4f acc = vmulabc_x(VF00, vf7);
                            acc = vmaddabc_y(acc, VF00, vf7);
                            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
                            vf5 = vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w)));  // 0x4024b238 / b240 vmulq.xyz

                            float stackVec[4];
                            store(stackVec, vf5);
                            RequestCharacterClassMotionDirection(ccw, stackVec);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_WINDINVDIR_NATIVESPEED) {
                            vec4f vf5 = load(pm::ps2ptr<void>(static_cast<uint32_t>(collData) + 0x160u));
                            vec4f minusOne = {-1.0f, -1.0f, -1.0f, -1.0f};
                            vf5 = vmulbc_xyz_x(vf5, minusOne);

                            vec4f vf7 = vmove_xyz(vf5, vmul(vf5, vf5));
                            vec4f acc = vmulabc_x(VF00, vf7);
                            acc = vmaddabc_y(acc, VF00, vf7);
                            vf7.w = vmaddbc_z(acc, VF00, vf7).w;
                            vf5 = vmove_xyz(vf5, vmulq(vf5, vrsqrt(VF00.w, vf7.w)));

                            float stackVec[4];
                            store(stackVec, vf5);
                            RequestCharacterClassMotionDirection(ccw, stackVec);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_ADD_ROOTPOS_OFFSET) {
                            // VU0: sqrt(*(collData+0x80)), scale vector at collData+0x90, call RequestCharacterClassRootOffset
                            float f0 = input->stickLengthSq;
                            f0 = ::vu0::ps2_sqrt(f0);
                            vec4f vf5 = load(pm::ps2ptr<void>(static_cast<uint32_t>(collData) + 0x90u));
                            vec4f vf6 = qmtc2(f0);
                            vf5 = vmulbc_x(vf5, vf6);

                            float stackVec[4];
                            store(stackVec, vf5);
                            RequestCharacterClassRootOffset(ccw, stackVec);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_SLOPETAIL_TURN) {
                            RequestCharacterClassMotionDirectionByGPTail(ccw);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_RADICON_TURN) {
                            const float x = input->stickX;
                            const float dead = charClassObj->radiconDeadZone;
                            const float sign = (x < 0.0f) ? 1.0f : -1.0f;
                            const float mag = (x < 0.0f) ? (-x - dead) : (x - dead);
                            RequestCharacterClassMotionTurnLevel((sign * mag) / (1.0f - dead), ccw);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_FORCE_RADICON_MAXLEFTTURN) {
                            RequestCharacterClassMotionTurnLevel(-1.0f, ccw);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_FORCE_RADICON_MAXRIGHTTURN) {
                            RequestCharacterClassMotionTurnLevel(1.0f, ccw);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_RADICON_TURN_INVERSE) {
                            const float x = input->stickX;
                            const float dead = charClassObj->radiconDeadZone;
                            const float sign = (x < 0.0f) ? -1.0f : 1.0f;
                            const float mag = (x < 0.0f) ? (-x - dead) : (x - dead);
                            RequestCharacterClassMotionTurnLevel((sign * mag) / (1.0f - dead), ccw);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_MOTPLAYSPEEDUP) {
                            RequestCharacterClassMotionPlaySpeedUp(ccw);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_MOTPLAYSPEEDDOWN) {
                            RequestCharacterClassMotionPlaySpeedDown(ccw);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_MOTPLAYSPEEDDOWN2) {
                            RequestCharacterClassMotionPlaySpeedDown2(ccw);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_AIRRESIST_MOVE) {
                            RequestCharacterClassWindForceMove(ccw);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_SLIP) {
                            RequestCharacterClassSlip(ccw);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_NOCLIMBABLESLIP) {
                            RequestCharacterClassNoClimbableSlip(ccw);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_CTRLCHANGE) {
                            // Resolve row[3] to the new control mode, swap if different, restart traversal
                            uint32_t t3Tag = row[3];
                            int32_t t3HeadId = 0;
                            uint32_t t3Off = t3Tag & ::kernel::ps2mem::kBackRefOffsetMask;
                            if (t3Off != 0) {
                                t3HeadId = *pm::ps2ptr<int32_t>(rowCursor + 12u - t3Off);
                            }
                            uint32_t newHead = 0;
                            if (t3HeadId != 0 && t3HeadId != sentinel) {
                                uint32_t t3Index = (t3Tag >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                   ::kernel::ps2mem::kBackRefIndexMask;
                                const ::kernel::SheetHeader* const modeHeader =
                                    pm::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(t3HeadId));
                                newHead = modeHeader->dataAdrs + t3Index * modeHeader->type->recordSize;
                            }

                            uint32_t curHead = charClassObj->controlMode;
                            if (curHead != newHead) {
                                charClassObj->prevControlMode = static_cast<int32_t>(curHead);
                                charClassObj->controlMode = newHead;
                            }
                            // 0x4009b458/0x4009b468: set a1 = newHead (== curHead in the equal case),
                            // reset passedFlagBit = -1 (0x4009ae88), and re-decode the (swapped) head —
                            // the ONLY path that re-enters the head decode.
                            headRec = newHead;
                            passedFlagBit = -1;
                            restart = true;
                            break;
                        } else if (motionKind == MotOriKind_WALLAVOIDTURN) {
                            // VU0: quaternion at **(charClass+0x13c) → quat-to-matrix axis extraction
                            // Angle = clamp(*(charClass+0xd8c)) → iosGetRotYVector → RequestCharacterClassMotionDirection
                            float wallAngle = charClassObj->vColTurnYAngle;
                            if (wallAngle < 0.0f) {
                                wallAngle = -(wallAngle + 90.0f);
                            } else {
                                wallAngle = 90.0f - wallAngle;
                            }

                            vec4f quat = load(charClassObj->layout.quatPtr.get());
                            vec4f vf5a = vmul(quat, quat);  // vf5 = quat²
                            vec4f vf6a = vmr32(quat);       // {qy, qz, qw, qx}
                            vec4f vf7a = vmul(vf6a, quat);  // {qy*qx, qz*qy, qw*qz, qx*qw}
                            vec4f vf6b = vmr32(vf6a);       // {qz, qw, qx, qy}
                            vec4f vf8a = vmul(vf6b, quat);  // {qz*qx, qw*qy, qx*qz, qy*qw}

                            vec4f vf6c;
                            vf6c = vf6b;               // start with {qz, qw, qx, qy}
                            vf6c.z = 0.0f - vf5a.x;    // vsubbc.z.x
                            vf6c.z = vf6c.z - vf5a.y;  // vsubbc.z.y: -qx² - qy²
                            vf6c.y = vf7a.y + vf7a.w;  // vaddbc.y.w: qz·qy + qx·qw
                            vf6c.x = vf8a.x - vf8a.y;  // vsubbc.x.y: qz·qx - qw·qy
                            vf6c.w = 0.0f;             // vsub.w
                            vf6c.x *= 2.0f;            // vmulbc.xyz.w
                            vf6c.y *= 2.0f;
                            vf6c.z *= 2.0f;
                            vf6c.z += 1.0f;  // vaddbc.z.w

                            float stackBuf[4];
                            store(stackBuf, vf6c);
                            ::kernel::iosGetRotYVector(stackBuf, stackBuf, 0.0174532924f * wallAngle);  // 0x3C8EFA35
                            RequestCharacterClassMotionDirection(ccw, stackBuf);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_WALLATTACKTURN) {
                            // VU0: quaternion at **(charClass+0x13c) → same quat-to-matrix
                            // Angle = *(charClass+0xd8c) (no clamp) → iosGetRotYVector → RequestCharacterClassMotionDirection
                            float wallAttackAngle = charClassObj->vColTurnYAngle;

                            vec4f quat = load(charClassObj->layout.quatPtr.get());
                            vec4f vf5a = vmul(quat, quat);
                            vec4f vf6a = vmr32(quat);
                            vec4f vf7a = vmul(vf6a, quat);
                            vec4f vf6b = vmr32(vf6a);
                            vec4f vf8a = vmul(vf6b, quat);

                            // Same eight words as the WALLAVOIDTURN block above (image
                            // 4009b534..4009b550); see that block's note for the raw-word decode.
                            vec4f vf6c;
                            vf6c = vf6b;
                            vf6c.z = 0.0f - vf5a.x;    // vsubbc.z.x
                            vf6c.z = vf6c.z - vf5a.y;  // vsubbc.z.y
                            vf6c.y = vf7a.y + vf7a.w;  // vaddbc.y.w
                            vf6c.x = vf8a.x - vf8a.y;  // vsubbc.x.y
                            vf6c.w = 0.0f;             // vsub.w
                            vf6c.x *= 2.0f;            // vmulbc.xyz.w
                            vf6c.y *= 2.0f;
                            vf6c.z *= 2.0f;
                            vf6c.z += 1.0f;  // vaddbc.z.w

                            float stackBuf[4];
                            store(stackBuf, vf6c);
                            ::kernel::iosGetRotYVector(stackBuf, stackBuf, wallAttackAngle * 0.0174532924f);
                            RequestCharacterClassMotionDirection(ccw, stackBuf);
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else if (motionKind == MotOriKind_CURRENTOBJECTSELECTOR) {
                            handlerCode = pm::ps2ptr<uint32_t>(motionKind)[1];
                        } else {
                            const bool proceed =
                                (motionKind != 0) ? ((*pm::ps2ptr<uint32_t>(motionKind) & 1) == 0) : true;
                            if (proceed) {
                                uint32_t d3Tag = row[3];
                                int32_t d3HeadId = 0;
                                uint32_t d3Off = d3Tag & ::kernel::ps2mem::kBackRefOffsetMask;
                                if (d3Off != 0) {
                                    d3HeadId = *pm::ps2ptr<int32_t>(rowCursor + 12u - d3Off);
                                }
                                uint32_t dataForHandler = 0;
                                if (d3HeadId != 0 && d3HeadId != sentinel) {
                                    uint32_t d3Index = (d3Tag >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                       ::kernel::ps2mem::kBackRefIndexMask;
                                    const ::kernel::SheetHeader* const dataHeader =
                                        pm::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(d3HeadId));
                                    dataForHandler = dataHeader->dataAdrs + d3Index * dataHeader->type->recordSize;
                                }
                                RequestCharacterClassMotionChangeWithParam(0.0f, ccw, motionKind, dataForHandler);
                                if (AOM_DBG_ON(DiagWalk)) {
                                    static int s_dm = 0;
                                    if (s_dm < 8) {
                                        ++s_dm;
                                        AOM_DBG_ERR(
                                            "[dispatch-DEFAULT] row#%d motionId=0x%08x -> motionChangeRequest=%d "
                                            "requestedMotion=0x%08x\n",
                                            rowIndex, (unsigned)motionKind, (int)*&charClassObj->motionChangeRequest,
                                            (unsigned)*&charClassObj->requestedMotion);
                                    }
                                }
                            }
                            handlerCode = (motionKind != 0) ? pm::ps2ptr<uint32_t>(motionKind)[1] : 0u;
                        }

                        if (handlerCode != 0) {
                            aom_csub_invokeHandler(handlerCode, obj);
                        }
                    }
                }
                rowCursor += 0x10u;
                rowIndex++;
                if (count <= rowIndex)
                    break;  // 0x4009b640: rows exhausted -> fall to post-loop
            }  // end inner row loop
        }  // end head_decode block
    }
    // ---- [csub-post] diag (AOM_DIAG_SCHAR): the stagedScriptControlButton staging gate.  It is
    // staged (= scriptCtrlStatusCallBack) ONLY if a passing row's flag bitIndex (passedFlagBit)
    // matches scriptCtrlStatusCallBack.  Read-only; localizes the deform's next gap. ----
    {
        static int s_plBudget = 8;
        if (s_plBudget > 0 && AOM_DBG_ON(DiagSchar)) {
            --s_plBudget;
            int32_t want = charClassObj->controlDef.scriptCtrlStatusCallBack.statusBit;
            AOM_DBG_ERR(
                "[csub-post] iStack_68=%d scriptCtrlStatusCallBack(want)=%d match=%d stagedButtonCallBackFlag(pre)=0x%08x\n",
                passedFlagBit, want, (int)(passedFlagBit >= 0 && passedFlagBit == want),
                (unsigned)charClassObj->stagedScriptControlButton.statusBit);
        }
    }
    // ---- Post-loop: update stagedScriptControlButton (0x4009b648) ----
    if (passedFlagBit < 0 || passedFlagBit != charClassObj->controlDef.scriptCtrlStatusCallBack.statusBit) {
        charClassObj->stagedScriptControlButton.statusBit = -1;
        charClassObj->hasControlledTarget = 0;
    } else {
        ::manager::ScriptControlButtonCallBack& staged = charClassObj->stagedScriptControlButton;
        ::manager::ScriptControlButtonCallBack& src = charClassObj->controlDef.scriptCtrlStatusCallBack;
        reinterpret_cast<uint64_t&>(staged.statusBit) = reinterpret_cast<uint64_t&>(src.statusBit);
        reinterpret_cast<uint64_t&>(staged.enterArg) = reinterpret_cast<uint64_t&>(src.enterArg);
        reinterpret_cast<uint64_t&>(staged.leaveArg) = reinterpret_cast<uint64_t&>(src.leaveArg);
        staged.cancelArg = src.cancelArg;
        charClassObj->hasControlledTarget = 0;
    }
}
