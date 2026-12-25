#include "../../manager/geometry/geometry_pointer_struct.h"
#include "../../debug/debug_hooks_backend.h"
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include "../../kernel/memory/ps2_memory.h"  // kernel::ps2mem::ps2ptr (low-RAM shadow)
#include "../../kernel/math/libm.h"          // kernel::atan2f (inline, defined here)

extern "C" {
std::int32_t aomcc_csub_evalCharaCtrlConditionRow(std::int32_t p1, std::int32_t p2, std::int32_t p3,
                                                  std::uint32_t childData);
void aomcc_csub_RequestCharacterClassMotionDirection(std::int32_t cc, const void* dir);
void aomcc_csub_RequestCharacterClassMotionDirectionByGPTop(std::int32_t cc);
void aomcc_csub_RequestCharacterClassMotionDirectionByGPTail(std::int32_t cc);
void aomcc_csub_RequestCharacterClassRootOffset(std::int32_t cc, const float* off);
void aomcc_csub_RequestCharacterClassMotionTurnLevel(float level, std::int32_t cc);
void aomcc_csub_RequestCharacterClassMotionPlaySpeedUp(std::int32_t cc);
void aomcc_csub_RequestCharacterClassMotionPlaySpeedDown(std::int32_t cc);
void aomcc_csub_RequestCharacterClassMotionPlaySpeedDown2(std::int32_t cc);
void aomcc_csub_RequestCharacterClassWindForceMove(std::int32_t cc);
void aomcc_csub_RequestCharacterClassSlip(std::int32_t cc);
void aomcc_csub_RequestCharacterClassNoClimbableSlip(std::int32_t cc);
void aomcc_csub_RequestCharacterClassMotionChangeWithParam(float f, std::int32_t cc, std::uint32_t handler,
                                                           std::uint32_t data);
// WALL-B host bridge: maps a bound node[i][1] handler PS2 address -> native port.
void aomcc_csub_callHandler(std::uint32_t fnAddr, std::int32_t obj);
// [csub-r29] diag: the faithful wire_evalCharaCtrlConditionRow row evaluator.
std::int32_t ccp_evalCharaCtrlConditionRow(std::int32_t obj, std::uint8_t* cc, std::int32_t def, std::uint32_t row);
}

extern "C" std::int32_t wire_evalCharaCtrlConditionRow(std::int32_t p1, std::int32_t p2, std::int32_t p3,
                                                       std::uint32_t childData) {
    return aomcc_csub_evalCharaCtrlConditionRow(p1, p2, p3, childData);
}

void RequestCharacterClassMotionDirection(std::int32_t cc, const void* dir) {
    aomcc_csub_RequestCharacterClassMotionDirection(cc, dir);
}
void RequestCharacterClassMotionDirectionByGPTop(std::int32_t cc) {
    aomcc_csub_RequestCharacterClassMotionDirectionByGPTop(cc);
}
void RequestCharacterClassMotionDirectionByGPTail(std::int32_t cc) {
    aomcc_csub_RequestCharacterClassMotionDirectionByGPTail(cc);
}
void RequestCharacterClassRootOffset(std::int32_t cc, const float* off) {
    aomcc_csub_RequestCharacterClassRootOffset(cc, off);
}
// ⚠ UNRECOVERABLE: PARAMETER ORDER.  The class object arrives in a0 (GPR) and the level in f12
// (FP), and PS2 EABI draws those from INDEPENDENT pools, so `(float, int32_t)` and
// `(int32_t, float)` compile to byte-identical PS2 code -- the binary cannot decide between them.
// The pools are NOT independent on x64, so the choice changes generated code and every call site
// must agree with the spelling it calls.  This forwarder keeps `(float level, int32_t cc)` to
// match its aomcc_csub_ bridge and its existing callers; the manager body keeps
// `(int32_t cc, float turnLevel)` to match ITS callers in collision_subtask.h.  Tie-breaker on
// both sides is call-site consistency, not a reading of the disassembly.
// (Address written WITHOUT the 0x prefix on purpose: the census reads a 0x4-prefixed eight-digit
// literal in the comment block above a definition as a banner, so spelling one in a decline note
// would attribute the very body it declines.)
void RequestCharacterClassMotionTurnLevel(float level, std::int32_t cc) {
    aomcc_csub_RequestCharacterClassMotionTurnLevel(level, cc);
}
void RequestCharacterClassMotionPlaySpeedUp(std::int32_t cc) {
    aomcc_csub_RequestCharacterClassMotionPlaySpeedUp(cc);
}
void RequestCharacterClassMotionPlaySpeedDown(std::int32_t cc) {
    aomcc_csub_RequestCharacterClassMotionPlaySpeedDown(cc);
}
void RequestCharacterClassMotionPlaySpeedDown2(std::int32_t cc) {
    aomcc_csub_RequestCharacterClassMotionPlaySpeedDown2(cc);
}
void RequestCharacterClassWindForceMove(std::int32_t cc) {
    aomcc_csub_RequestCharacterClassWindForceMove(cc);
}
void RequestCharacterClassSlip(std::int32_t cc) {
    aomcc_csub_RequestCharacterClassSlip(cc);
}
void RequestCharacterClassNoClimbableSlip(std::int32_t cc) {
    aomcc_csub_RequestCharacterClassNoClimbableSlip(cc);
}
void RequestCharacterClassMotionChangeWithParam(float f, std::int32_t cc, std::uint32_t handler, std::uint32_t data) {
    aomcc_csub_RequestCharacterClassMotionChangeWithParam(f, cc, handler, data);
}
void aom_csub_invokeHandler(std::uint32_t fnAddr, std::int32_t obj) {
    aomcc_csub_callHandler(fnAddr, obj);
}

// Now the faithful body compiles: every callee resolves to a forwarder above,
// the 24 MotOriKind_* markers resolve to the link_globals.cpp definitions, and
// the VU0 ops to vu0_intrinsics.h.
#include "../../manager/collision/collision_subtask.h"

namespace gamecore {
namespace collision_subtask_wire {
void ccp_collisionSubtaskDispatchTraced(std::int32_t ownerObj, std::uint8_t* charClass, std::int32_t collData,
                                        void* data, std::uint8_t flag) {
    const std::int32_t charClassAddr = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(charClass));
    static int s_csubDiag = 0;
    if (AOM_DBG_ON(DiagSchar) && s_csubDiag++ < 3) {
        auto rd = [](std::uint32_t va) -> std::uint32_t {
            if (va == 0 || (va >= 0x10000u && !::kernel::ps2mem::isMapped(va, 4)))
                return 0u;
            return *::kernel::ps2mem::ps2ptr<std::uint32_t>(va);
        };
        // mirror collision_subtask.h sentinel
        std::int32_t sentinel = ::manager::DldSysUndefSymbol;
        std::uint32_t cc = static_cast<std::uint32_t>(charClassAddr);
        std::uint32_t cc740node = rd(cc + 0x740);
        std::fprintf(stderr, "[csub-diag] cc=0x%08x *(cc+0x740)=0x%08x sentinel=0x%08x flag=%u\n", cc, cc740node,
                     (std::uint32_t)sentinel, flag);
        if (cc740node) {
            std::uint32_t headTag = rd(cc740node);
            std::uint32_t off = headTag & ::kernel::ps2mem::kBackRefOffsetMask;
            std::uint32_t modHead = off ? rd(cc740node - off) : 0;
            std::fprintf(stderr, "[csub-diag] e138node tag=0x%08x off=0x%x cindex=%u -> caModule=0x%08x\n", headTag,
                         off, (headTag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask,
                         modHead);
            if (modHead && modHead != (std::uint32_t)sentinel) {
                std::uint32_t cnt = rd(modHead + 0xc);
                std::uint32_t descA = rd(modHead + 8);
                std::uint32_t strideCA = descA ? rd(descA + 0xc) : 0;
                std::uint32_t caIndex =
                    (headTag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                std::uint32_t rowBase = rd(modHead + 0x10) + caIndex * strideCA;
                std::fprintf(stderr, "[csub-diag] caModule: *(+0xc)=cnt=%u desc=0x%08x strideCA=0x%x rowBase=0x%08x\n",
                             cnt, descA, strideCA, rowBase);
                // Dump the first rows + their handler-index, to see where real handlers (idx 1..25) sit
                for (std::uint32_t r = 0; r < 16 && r < cnt; ++r) {
                    std::uint32_t rowAddr = rowBase + r * strideCA;
                    std::uint32_t r0 = rd(rowAddr), r1 = rd(rowAddr + 4), r2 = rd(rowAddr + 8), r3 = rd(rowAddr + 12);
                    std::uint32_t hi =
                        (r2 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                    std::uint32_t ci =
                        (r0 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                    std::fprintf(
                        stderr,
                        "[csub-diag]   row%u @0x%08x [c=0x%08x f=0x%08x h=0x%08x d=0x%08x] condIdx=%u handIdx=%u\n", r,
                        rowAddr, r0, r1, r2, r3, ci, hi);
                }
                // ROW0 row[2] (handler) at rowBase+8
                std::uint32_t hTag = rd(rowBase + 8);
                std::uint32_t hOff = hTag & ::kernel::ps2mem::kBackRefOffsetMask;
                std::uint32_t hHead = hOff ? rd(rowBase + 8 - hOff) : 0;
                std::uint32_t hIdx =
                    (hTag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                std::fprintf(stderr, "[csub-diag] ROW0 row[2]=0x%08x hOff=0x%x hIdx=%u -> hModule=0x%08x\n", hTag, hOff,
                             hIdx, hHead);
                if (hHead && hHead != (std::uint32_t)sentinel) {
                    std::uint32_t hDesc = rd(hHead + 8);
                    std::uint32_t hStride = hDesc ? rd(hDesc + 0xc) : 0;
                    std::uint32_t hNodeBase = rd(hHead + 0x10);
                    std::uint32_t handlerNode = hNodeBase + hIdx * hStride;
                    std::fprintf(stderr,
                                 "[csub-diag] hModule: desc=0x%08x hStride=0x%x nodeBase=0x%08x s0(node[%u])=0x%08x\n",
                                 hDesc, hStride, hNodeBase, hIdx, handlerNode);
                    std::fprintf(stderr,
                                 "[csub-diag] s0[0]=0x%08x s0[1]=0x%08x s0[2]=0x%08x  (s0[1] is the jalr target)\n",
                                 rd(handlerNode), rd(handlerNode + 4), rd(handlerNode + 8));
                    // ROW0 row[0] (condition) at rowBase+0
                    std::uint32_t cTag = rd(rowBase + 0);
                    std::uint32_t cOff = cTag & ::kernel::ps2mem::kBackRefOffsetMask;
                    std::uint32_t cHead = cOff ? rd(rowBase - cOff) : 0;
                    std::uint32_t cIdx =
                        (cTag >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
                    std::uint32_t condNode = 0;
                    if (cHead && cHead != (std::uint32_t)sentinel) {
                        std::uint32_t cDesc = rd(cHead + 8);
                        std::uint32_t cStride = cDesc ? rd(cDesc + 0xc) : 0;
                        condNode = rd(cHead + 0x10) + cIdx * cStride;
                    }
                    std::fprintf(
                        stderr,
                        "[csub-diag] ROW0 row[0]cond=0x%08x cIdx=%u -> condModule=0x%08x condNode=0x%08x condNode[0]=0x%08x %s\n",
                        cTag, cIdx, cHead, condNode, rd(condNode),
                        rd(condNode) == 1 ? "(EMPTY-SENTINEL: unconditional pass)" : "(NON-EMPTY: eval runs)");
                }
                std::uint32_t reqRow = 0xffffffffu, reqHandler = 0;
                for (std::uint32_t r = 0; r < cnt; ++r) {
                    std::uint32_t rowAddr = rowBase + r * strideCA;
                    // condition node[0]
                    std::uint32_t cT = rd(rowAddr), cO = cT & ::kernel::ps2mem::kBackRefOffsetMask;
                    std::uint32_t cH = cO ? rd(rowAddr - cO) : 0;
                    std::uint32_t condN = 0;
                    if (cH && cH != (std::uint32_t)sentinel) {
                        std::uint32_t cD = rd(cH + 8), cS = cD ? rd(cD + 0xc) : 0;
                        condN =
                            rd(cH + 0x10) +
                            ((cT >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * cS;
                    }
                    bool condEmpty = (condN != 0 && rd(condN) == 1);
                    // handler node[2] -> handlerNode
                    std::uint32_t hT = rd(rowAddr + 8), hO = hT & ::kernel::ps2mem::kBackRefOffsetMask;
                    std::uint32_t hH = hO ? rd(rowAddr + 8 - hO) : 0;
                    std::uint32_t handlerNode = 0;
                    if (hH && hH != (std::uint32_t)sentinel) {
                        std::uint32_t hD = rd(hH + 8), hS = hD ? rd(hD + 0xc) : 0;
                        handlerNode =
                            rd(hH + 0x10) +
                            ((hT >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * hS;
                    }
                    std::uint32_t starS0 = handlerNode ? rd(handlerNode) : 0;
                    std::uint32_t node = handlerNode ? ((handlerNode - 0x01423218u) / 0xcu) : 0xffffffffu;
                    bool skipReq = (handlerNode != 0) && ((starS0 & 1u) != 0u);
                    // mark the first row that would issue the request (cond empty/pass +
                    // handler !marker + *handlerNode&1==0); we cannot cheaply re-run the full
                    // wire_evalCharaCtrlConditionRow cond eval here, so flag candidates by condEmpty.
                    if (condEmpty && !skipReq && reqRow == 0xffffffffu) {
                        reqRow = r;
                        reqHandler = handlerNode;
                    }
                    if (handlerNode == 0x014241a8u || (condEmpty && !skipReq) || r < 2) {
                        std::fprintf(
                            stderr,
                            "[csub-req] row%u s0(puVar11)=0x%08x node[%u] *s0=0x%08x &1=%d condEmpty=%d s0[1]=0x%08x\n",
                            r, handlerNode, node, starS0, (int)((starS0 & 1u) != 0u), (int)condEmpty,
                            handlerNode ? rd(handlerNode + 4) : 0);
                    }
                }
                std::fprintf(stderr,
                             "[csub-req] FIRST unconditional non-skip row=%d handler=0x%08x | live MCH_ID=0x%08x\n",
                             (int)(reqRow == 0xffffffffu ? -1 : (int)reqRow), reqHandler, rd(cc + 0xb94));
                for (std::uint32_t r = 0; r < cnt; ++r) {
                    std::uint32_t rowAddr = rowBase + r * strideCA;
                    std::uint32_t hT = rd(rowAddr + 8), hO = hT & ::kernel::ps2mem::kBackRefOffsetMask;
                    std::uint32_t hH = hO ? rd(rowAddr + 8 - hO) : 0;
                    std::uint32_t handlerNode = 0;
                    if (hH && hH != (std::uint32_t)sentinel) {
                        std::uint32_t hD = rd(hH + 8), hS = hD ? rd(hD + 0xc) : 0;
                        handlerNode =
                            rd(hH + 0x10) +
                            ((hT >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * hS;
                    }
                    if (handlerNode != 0x014241a8u)
                        continue;  // only the request-issuing row
                    // resolve node[0] -> childCondList (child-cond list head)
                    std::uint32_t c0T = rd(rowAddr), c0O = c0T & ::kernel::ps2mem::kBackRefOffsetMask;
                    std::uint32_t c0H = c0O ? rd(rowAddr - c0O) : 0;
                    std::uint32_t childCondList = 0;
                    if (c0H && c0H != (std::uint32_t)sentinel) {
                        std::uint32_t c0D = rd(c0H + 8), c0S = c0D ? rd(c0D + 0xc) : 0;
                        childCondList =
                            rd(c0H + 0x10) +
                            ((c0T >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) * c0S;
                    }
                    // def = collData = collWork (charClass+0x750). The kind-0x68 cond reads
                    // *(def+0xb4); kind-0x37 reads *(def+0x1c0) (64-bit) & (1<<*(aux+4)).
                    std::uint32_t defb = static_cast<std::uint32_t>(collData);
                    std::fprintf(
                        stderr,
                        "[csub-r29] def(collWork=cc+0x750)=0x%08x  *(def+0xb4)=0x%08x  *(def+0x1c0)=0x%08x_%08x  cc=0x%08x\n",
                        defb, rd(defb + 0xb4), rd(defb + 0x1c4), rd(defb + 0x1c0), cc);
                    std::fprintf(stderr, "[csub-r29] REQUEST ROW=%u node[332] piVar10=0x%08x firstChild=0x%08x\n", r,
                                 childCondList, childCondList ? rd(childCondList) : 0);
                    bool allPass = true;
                    if (childCondList && rd(childCondList) != 1) {
                        std::uint32_t cur = childCondList;
                        for (int g = 0; g < 16; ++g) {
                            std::int32_t res = ccp_evalCharaCtrlConditionRow(ownerObj, charClass, collData, cur);
                            std::uint32_t kind = rd(cur) & 0xff;
                            // resolve the child's aux ref (row+0x14) -> for kind 0x37 the
                            // bitn = *(aux+4); the cond passes iff (*(def+0x1c0) & (1<<bitn)).
                            std::uint32_t aop = rd(cur + 0x14), abk = aop & ::kernel::ps2mem::kBackRefOffsetMask;
                            std::uint32_t aux = 0;
                            if (abk) {
                                std::uint32_t aref = rd(cur + 0x14 - abk);
                                if (aref && aref != (std::uint32_t)sentinel) {
                                    std::uint32_t acl = rd(aref + 8), ast = acl ? rd(acl + 0xc) : 0;
                                    aux = rd(aref + 0x10) + ((aop >> ::kernel::ps2mem::kBackRefIndexShift) &
                                                             ::kernel::ps2mem::kBackRefIndexMask) *
                                                                ast;
                                }
                            }
                            std::int32_t bitn = aux ? rd(aux + 4) : -1;
                            std::fprintf(stderr,
                                         "[csub-r29]   child[%d] @0x%08x kind=0x%02x aux=0x%08x bitn=%d -> %d\n", g,
                                         cur, kind, aux, bitn, res);
                            allPass = false;
                            cur += 0x30;
                            if (res == 0)
                                break;
                            if (rd(cur) == 1) {
                                allPass = true;
                                break;
                            }
                        }
                    }
                    std::fprintf(stderr, "[csub-r29]   => bVar9(pass)=%d (pass -> MAIN request fires)\n", (int)allPass);
                    break;
                }
                // dump the bound markers (link_globals) so we can confirm match-set
                std::fprintf(
                    stderr,
                    "[csub-req] markers TURN=0x%08x GLXP=0x%08x SLOPEHEAD=0x%08x RADICON=0x%08x SLIP=0x%08x CTRLCHANGE=0x%08x CUROBJSEL=0x%08x\n",
                    MotOriKind_TURN, MotOriKind_GLOBAL_XP, MotOriKind_SLOPEHEAD_TURN, MotOriKind_RADICON_TURN,
                    MotOriKind_SLIP, MotOriKind_CTRLCHANGE, MotOriKind_CURRENTOBJECTSELECTOR);
            }
        }
    }
    ::collisionSubtaskDispatch(ownerObj, charClass, collData, data, flag);
}
}
}  // namespace gamecore::collision_subtask_wire
