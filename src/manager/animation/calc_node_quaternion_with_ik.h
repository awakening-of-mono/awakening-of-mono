#pragma once
#include "../../debug/debug_hooks_backend.h"
#include "../../kernel/memory/ps2_memory.h"  // createPartition (the 384-byte frame)

#include <cstdint>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../../kernel/math/vu0_intrinsics.h"
#include "../../kernel/isys/strhash_resolve.h"  // kernel::isysSearchSymbol (neck-fit IK-work resolve)
#include "../debug/dsys_file_struct.h"
#include "../character/character_class_struct.h"
#include "../motion/motion_ik_struct.h"

extern "C" int aomcc_ik_execNodeCallback(std::uint32_t fnAddr, std::uint8_t* work);

namespace manager {

void GetMotionMatrix(std::int32_t qdata, std::int32_t pdata, std::int32_t motion, std::int32_t param, std::uint8_t* pos,
                     std::uint8_t* rot);  // 0x402333e8
std::int32_t
GetSkeletonFocusNode(std::uint32_t* refAddr);  // 0x4027e438 (disasm-faithful: packed-ref DEREF -> *(entry+8))
void callObjectCallback(std::intptr_t obj);    // 0x40243f50
std::int32_t GetMotionColSphereInfoIntFrame(float* out, const std::int16_t* header, std::int32_t frame);  // 0x4022fa08
void interpAnimVec3(float t, float* outVec4, int format, void* posData, int kf0, int kf1);                // 0x40230528
int checkAnimationEventsInRange(float cur, float prev, std::uint8_t* flags, int format,
                                void** rangeData);  // 0x40230088

// Exact port of CalcNodeQuaternionWithIK (RETAIL MANAGER 0x40240D30)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023CD38 -- IK gate byte, per-node record defaults, zero-rate skip
// UPGRADED: mods -- CalcNodeQuaternionWithIK is hookable
inline void CalcNodeQuaternionWithIK(std::int32_t charObj, std::uint32_t a1Param, std::uint8_t* a2Param,
                                     std::int32_t a3Param, float ikBlend) {
    AOM_MOD_HOOK(CalcNodeQuaternionWithIK, charObj, a1Param, a2Param, a3Param, ikBlend);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;

    // Low-4GB arena: the IK-node exec gets sp as a0, and doit_motion_ik_base stores it as a word.
    static thread_local const std::uintptr_t s_frame = ::kernel::ps2mem::createPartition(384, 0x10);
    std::uint8_t* const sp = reinterpret_cast<std::uint8_t*>(s_frame);  // addiu sp,sp,-384
    std::memset(sp, 0, 384);
    std::int32_t& workCharObj = *reinterpret_cast<std::int32_t*>(sp);
    std::int32_t& sp4 = *reinterpret_cast<std::int32_t*>(sp + 0x4);
    std::int32_t& workNodeMatrices = *reinterpret_cast<std::int32_t*>(sp + 0x8);
    std::int32_t& workNodeQuats = *reinterpret_cast<std::int32_t*>(sp + 0xc);
    std::int32_t& skeleton = *reinterpret_cast<std::int32_t*>(sp + 0x10);
    std::int32_t& workFocusNode = *reinterpret_cast<std::int32_t*>(sp + 0x14);
    std::int32_t& sp18 = *reinterpret_cast<std::int32_t*>(sp + 0x18);
    float* const yAxis = reinterpret_cast<float*>(sp + 0x20);
    float* const rootMtx0 = reinterpret_cast<float*>(sp + 0x30);
    float* const rootMtx1 = reinterpret_cast<float*>(sp + 0x40);
    float* const rootMtx2 = reinterpret_cast<float*>(sp + 0x50);
    float* const rootMtx3 = reinterpret_cast<float*>(sp + 0x60);
    float* const invRootMtx0 = reinterpret_cast<float*>(sp + 0x70);
    float* const invRootMtx1 = reinterpret_cast<float*>(sp + 0x80);
    float* const invRootMtx2 = reinterpret_cast<float*>(sp + 0x90);
    float* const invRootMtx3 = reinterpret_cast<float*>(sp + 0xa0);
    std::int32_t& workIkTarget = *reinterpret_cast<std::int32_t*>(sp + 0xb0);
    std::int32_t& workPos = *reinterpret_cast<std::int32_t*>(sp + 0xb4);
    std::int32_t& workScale = *reinterpret_cast<std::int32_t*>(sp + 0xb8);
    float* const negIkTarget = reinterpret_cast<float*>(sp + 0xc0);
    float* const curQuat = reinterpret_cast<float*>(sp + 0xd0);
    std::int32_t& savedCharObj = *reinterpret_cast<std::int32_t*>(sp + 0xe0);
    std::int32_t& savedNodeCount = *reinterpret_cast<std::int32_t*>(sp + 0xe4);
    std::int32_t& savedVisitedMarks = *reinterpret_cast<std::int32_t*>(sp + 0xec);
    std::uint8_t* const quatDot = sp + 0xf0;

    const float f20 = ikBlend;  // mov.s f20,f12 (ikBlend)

    savedCharObj = charObj;  // sw a0,224(s8)

    // ----- layout class pointer s1 = charObj+0x90 iff type in {9,0x16} (else 0) -----
    const std::uint8_t type0 = ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(charObj))->type;
    std::int32_t ccAddr = 0;
    ::manager::CharacterClass* charaClass =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccAddr));
    if (type0 == ::kernel::kScriptCharObj || type0 == ::kernel::kScriptLwsOrientObj) {
        ccAddr = charObj + 0x90;
        charaClass = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(ccAddr));
    }

    ::manager::MotionKind* const animNode = ps2ptr<::manager::MotionKind>(a1Param);
    // a1 = the isys-node reference field
    std::int32_t ikChainRef = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&animNode->ikChain));

    extern std::int32_t DldSysUndefSymbol;
    std::int32_t ikSheet = 0;
    {
        const std::uint32_t ref = static_cast<std::uint32_t>(ikChainRef);
        const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const std::uint32_t base = tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
        if (base != static_cast<std::uint32_t>(DldSysUndefSymbol))
            ikSheet = static_cast<std::int32_t>(base);
    }
    std::int32_t ikRec =
        (ikSheet != 0)
            ? static_cast<std::int32_t>(
                  ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(ikSheet))->dataAdrs)
            : 0;

    if (AOM_DBG_ON(DiagIkexec)) {
        const std::int16_t nbE = (ccAddr != 0) ? charaClass->layout.nbNodes : -1;
        {  // landscape: first N entries of ANY char, to confirm the function runs at all
            static int s_anylog = 20;
            if (s_anylog > 0) {
                --s_anylog;
                AOM_DBG_ERR("[ikexec] any-enter charObj=0x%08x type=%d nb=%d s3=0x%08x\n",
                            static_cast<unsigned>(static_cast<std::uint32_t>(charObj)), (int)type0, (int)nbE,
                            static_cast<unsigned>(static_cast<std::uint32_t>(ikRec)));
                std::fflush(stderr);
            }
        }
        if (nbE == 36) {  // the head — the char under investigation
            static int s_elog = 12;
            if (s_elog > 0) {
                --s_elog;
                const std::int32_t anchorCnt =
                    (ikSheet != 0) ? static_cast<std::int32_t>(
                                         ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(ikSheet))->count)
                                   : 0;
                AOM_DBG_ERR("[ikexec] ENTER CalcNodeQuaternionWithIK head: charObj=0x%08x type=%d nb=%d a1Param=0x%08x "
                            "a1ref=0x%08x anchor=0x%08x anchor[12]=%d s3(anchor[16])=0x%08x\n",
                            static_cast<unsigned>(static_cast<std::uint32_t>(charObj)), (int)type0, (int)nbE,
                            static_cast<unsigned>(a1Param),
                            static_cast<unsigned>(static_cast<std::uint32_t>(ikChainRef)),
                            static_cast<unsigned>(static_cast<std::uint32_t>(ikSheet)), (int)anchorCnt,
                            static_cast<unsigned>(static_cast<std::uint32_t>(ikRec)));
                std::fflush(stderr);
            }
        }
    }

    const std::int32_t s2 = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(a2Param));  // ikTarget
    const std::int32_t s6flag = a3Param;                                                           // ikFlag

    if (ikRec != 0 && charaClass->ikEnable != 0) {
        std::int32_t ikNodeCount = 0;
        {
            const std::uint32_t ref = static_cast<std::uint32_t>(ikChainRef);
            const ::kernel::ps2mem::BackRef<void> tag = *::kernel::ps2mem::ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const std::uint32_t base =
                tag.back() != 0 ? *::kernel::ps2mem::ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != static_cast<std::uint32_t>(DldSysUndefSymbol))
                ikNodeCount = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(base)->count);  // 0x4008CE34
        }

        {
            ::manager::MotionIkChainNode* const execRec =
                ps2ptr<::manager::MotionIkChainNode>(static_cast<std::uint32_t>(ikRec));
            const std::uint32_t exec = static_cast<std::uint32_t>(execRec->exec);
            if (exec != 0 && exec < 0x10000u) {  // record exec is an unresolved placeholder
                // (1) EXEC: in-place fn-name-hash slot at rec-0x4 (= anchor-0x14); searchSymbol -> addr.
                const std::uint32_t execHash =
                    static_cast<std::uint32_t>(*ps2ptr<std::int32_t>(static_cast<std::uint32_t>(ikRec) - 4));
                std::int32_t execAddr = 0;
                if (::kernel::isysSearchSymbol(&execAddr, execHash) == 1 && execAddr != 0) {
                    execRec->exec = execAddr;  // record.exec  (the jalr work->exec target)
                    *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(ikRec - 4)) =
                        execAddr;  // in-place slot (PS2 stores it in both)
                    // (2) FOCUS BASE: the record's f0 packed-ref back-derefs to rec-(f0&0x3ffff)
                    // = the PLAYER_NECK import cell; resolve its sheet by hash.
                    const std::uint32_t focusRef = execRec->focusNodeRef;
                    const std::int32_t ib =
                        ikRec - static_cast<std::int32_t>(focusRef & ::kernel::ps2mem::kBackRefOffsetMask);
                    ::manager::SheetModuleEntry* const importCell =
                        ps2ptr<::manager::SheetModuleEntry>(static_cast<std::uint32_t>(ib));
                    if ((focusRef & ::kernel::ps2mem::kBackRefOffsetMask) != 0 && importCell->sheet == 0) {
                        const std::uint32_t neckHash = static_cast<std::uint32_t>(importCell->nameHash);
                        std::int32_t neckObj = 0;
                        if (::kernel::isysSearchSymbol(&neckObj, neckHash) == 1 && neckObj != 0) {
                            importCell->sheet = neckObj;  // PLAYER_NECK resource obj
                        }
                    }
                    if (AOM_DBG_ON(DiagIkexec))
                        AOM_DBG_ERR("[ikexec] RESOLVED neck-fit rec=0x%08x: exec=0x%08x "
                                    "focusBaseWord0=0x%08x focusIdx=%d\n",
                                    static_cast<unsigned>(static_cast<std::uint32_t>(ikRec)),
                                    static_cast<unsigned>(static_cast<std::uint32_t>(execRec->exec)),
                                    static_cast<unsigned>(static_cast<std::uint32_t>(importCell->sheet)),
                                    (int)::manager::GetSkeletonFocusNode(
                                        ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(ikRec))));
                }
            }
        }

        const std::int32_t rootPosAddr = ccAddr + offsetof(::manager::CharacterClass, layout.rootPos);
        const std::int32_t scaleAddr = ccAddr + offsetof(::manager::CharacterClass, layout.scale);

        // GetMotionMatrix6(*(s1+0x158), *(s1+0x154), *(s1+0x354), *(s1+0x2e4), s0, s5)
        // GetMotionMatrix 6-arg form (qdata,pdata,motion,param,pos,rot); the binary
        // passes t0=s0,t1=s5 as the last two real args (prologue 0x400833e8 reads them).
        ::manager::GetMotionMatrix(static_cast<std::int32_t>(charaClass->layout.nodeMatrices2.addr),
                                   static_cast<std::int32_t>(charaClass->layout.nodeQuats.addr), charaClass->skeleton,
                                   charaClass->fkNodeQuaternions,
                                   ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(rootPosAddr)),
                                   ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(scaleAddr)));

        // ----- ikFlag handling (ce60) -----
        if (s6flag != 0) {
            charaClass->motionNodeMatrices = charaClass->defaultMotionNodeMatrices;
            charaClass->motionNodeQuaternions = charaClass->defaultMotionNodeQuaternions;
            charaClass->motionMatrixValid = 0;
        } else {
            charaClass->motionNodeMatrices = static_cast<std::int32_t>(charaClass->layout.nodeMatrices2.addr);
            charaClass->motionNodeQuaternions = static_cast<std::int32_t>(charaClass->layout.nodeQuats.addr);
            charaClass->motionMatrixValid = 1;
        }

        // ----- per-node scratch arrays (ce94-cf38) -----
        const ::manager::SkeletonRec* const motion =
            ps2ptr<const ::manager::SkeletonRec>(static_cast<std::uint32_t>(charaClass->skeleton));
        const std::int32_t count1 = motion->nodeCount;
        const std::int32_t count2 = motion->ikCount;
        savedNodeCount = count1;
        // The binary carves both arrays off its stack, ptr2 (s7) below ptr1, each rounded to 16 bytes.
        const std::size_t bytes1 = (static_cast<std::uint32_t>(count1) * 4u + 15u) & ~15u;
        const std::size_t bytes2 = (static_cast<std::uint32_t>(count2) * 4u + 15u) & ~15u;
        std::vector<std::uint8_t> frameArrays(bytes1 + bytes2, 0);
        std::uint8_t* const arrBase = frameArrays.data();
        std::uint8_t* ptr1 = arrBase + bytes2;
        std::uint8_t* optionMarks = arrBase;
        savedVisitedMarks = static_cast<std::int32_t>(
            reinterpret_cast<std::uintptr_t>(ptr1));  // vestigial (binary stores it; port uses the local)

        // ----- build the GetMotionMatrix call-struct at sp+0 (cf38) -----
        workCharObj = charObj;
        sp4 = charaClass->fkNodeQuaternions;
        workNodeMatrices = static_cast<std::int32_t>(charaClass->layout.nodeMatrices2.addr);
        workNodeQuats = static_cast<std::int32_t>(charaClass->layout.nodeQuats.addr);
        skeleton = charaClass->skeleton;
        workScale = scaleAddr;
        workPos = rootPosAddr;
        workIkTarget = s2;

        // ----- quaternion->axis vector at sp+0x20 (cf6c) — q from *(s1+0x13c) -----
        {
            const std::int32_t qp = static_cast<std::int32_t>(charaClass->layout.quatPtr.addr);
            vec4f q = load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(qp)));  // vf4 = q
            vec4f sq = vmul(q, q);                                                 // vf5 = q*q
            vec4f rot = vmr32(q);                                                  // vf6 = {y,z,w,x}
            vec4f cr = vmul(rot, q);                                               // vf7 = {y*x, z*y, w*z, x*w}
            vec4f vf6 = rot;
            vf6.z = VF00.z + cr.y;    // vaddbc.z.y vf6,vf0,vf7
            vf6.z = vf6.z - cr.w;     // vsubbc.z.w vf6,vf6,vf7
            vf6.y = VF00.y - sq.x;    // vsubbc.y.x vf6,vf0,vf5
            vf6.y = vf6.y - sq.z;     // vsubbc.y.z vf6,vf6,vf5
            vf6.x = cr.x + cr.z;      // vaddbc.x.z vf6,vf7,vf7
            vf6.w = VF00.w - VF00.w;  // vsub.w vf6,vf0,vf0  -> 0
            vec4f vf5w = sq;
            vf5w.w = VF00.w + VF00.w;  // vadd.w vf5,vf0,vf0 (only .w used) -> 2
            vf6.x = vf6.x * vf5w.w;    // vmulbc.xyz.w vf6,vf6,vf5  (.x)
            vf6.y = vf6.y * vf5w.w;    //                          (.y)
            vf6.z = vf6.z * vf5w.w;    //                          (.z)
            vf6.y = vf6.y + VF00.w;    // vaddbc.y.w vf6,vf6,vf0  -> +1
            store(yAxis, vf6);         // sqc2 vf6,0(a1=sp+0x20)
        }

        // ----- negate ikTarget xyz into sp+0xc0 (cfa8) -----
        {
            vec4f neg = qmtc2(-1.0f);  // vf6 = {-1,-1,-1,-1}
            vec4f t = load(a2Param);   // vf5 = *ikTarget
            t.x = t.x * neg.x;
            t.y = t.y * neg.x;
            t.z = t.z * neg.x;  // vmulbc.xyz.x (w preserved)
            store(negIkTarget, t);
        }

        // ----- quaternion->3x3 matrix at sp+0x30 (cfcc) — q from *(s1+0x460) -----
        {
            vec4f vf12 = vaddbc_w(VF00, VF00);
            vec4f vf11 = load(charaClass->rootQuaternion);  // 8cfd8 lqc2 vf11,0(v0)
            // 8cfdc/e0/e4 vmr32.w vf14/vf15/vf16,vf0 -- ONLY lane .w written (= vf0.x = 0).
            // The previous body omitted these entirely and let each row's .w fall out of a
            // whole-vector op instead.
            vec4f vf14 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
            vec4f vf15 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};
            vec4f vf16 = {0.0f, 0.0f, 0.0f, vmr32(VF00).w};

            vec4f ACC = vopmula(vf11, vf12);  // 8cfe8 4bcc5afe vopmula.xyz ACC,vf11,vf12
            // 8cfec 4bc002e9 vmadd.xyz vf11,vf0,vf0 -- vf11.w keeps the quaternion's w from
            //   the lqc2; broadcast at 8cffc/d000, so LIVE.
            vf11 = {ACC.x, ACC.y, ACC.z, vf11.w};
            // 8cff0 4bcc5aa9 vmadd.xyz vf10,vf11,vf12 -- vf10.w unwritten; never read
            vec4f vf10 = vmadd_xyz(ACC, vf11, vf12);
            // 8cff4 4bca5b6a vmul.xyz vf13,vf11,vf10 -- vf13.w unwritten; never read
            vec4f vf13 = {vf11.x * vf10.x, vf11.y * vf10.y, vf11.z * vf10.z, 0.0f};
            ACC = vopmula(vf11, vf10);  // 8cff8 4bca5afe vopmula.xyz ACC,vf11,vf10
            // 8cffc 4bcb53cb vmaddbc.xyz.w vf15,vf10,vf11 -- vf15.w kept (0), LIVE at 8d038
            vf15 = {ACC.x + vf10.x * vf11.w, ACC.y + vf10.y * vf11.w, ACC.z + vf10.z * vf11.w, vf15.w};
            // 8d000 4bcb540f vmsubbc.xyz.w vf16,vf10,vf11 -- vf16.w kept (0), LIVE at 8d03c
            vf16 = {ACC.x - vf10.x * vf11.w, ACC.y - vf10.y * vf11.w, ACC.z - vf10.z * vf11.w, vf16.w};
            ACC = vopmula(vf13, vf12);  // 8d004 4bcc6afe vopmula.xyz ACC,vf13,vf12
            // 8d008 4bcc6c69 vmadd.xyz vf17,vf13,vf12 -- vf17.w unwritten; never read
            vec4f vf17 = vmadd_xyz(ACC, vf13, vf12);
            ACC = vopmula(vf15, vf12);  // 8d00c 4bcc7afe vopmula.xyz ACC,vf15,vf12
            // 8d010 4bc003e9 vmadd.xyz vf15,vf0,vf0 -- vf15.w kept (0), LIVE at 8d038
            vf15 = {ACC.x, ACC.y, ACC.z, vf15.w};
            // 8d014 4bd163ac vsub.xyz vf14,vf12,vf17 -- vf14.w kept (0), LIVE at 8d034
            vf14 = {vf12.x - vf17.x, vf12.y - vf17.y, vf12.z - vf17.z, vf14.w};
            vf17 = vmove_yz(vf17, vf14);
            vf14 = vmove_y(vf14, vf16);
            vf16 = vmove_y(vf16, vf15);
            vf15 = vmove_y(vf15, vf17);
            vf14 = vmove_z(vf14, vf15);
            vf15 = vmove_z(vf15, vf16);
            vf16 = vmove_z(vf16, vf17);
            store(rootMtx0, vf14);
            store(rootMtx1, vf15);
            store(rootMtx2, vf16);
            vec4f vf4 = load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(rootPosAddr)));  // lqc2 vf4,0(v1=s0)
            vf4.w = VF00.w;                                                                   // vmove.w vf4,vf0  -> w=1
            store(rootMtx3, vf4);
        }

        // ----- M * (-ikTarget) at sp+0x60 (d04c) -----
        {
            vec4f r0 = load(rootMtx0), r1 = load(rootMtx1), r2 = load(rootMtx2), r3 = load(rootMtx3);
            vec4f v8 = load(negIkTarget);
            vec4f ACC = vmulabc_x(r0, v8);
            ACC = vmaddabc_y(ACC, r1, v8);
            ACC = vmaddabc_z(ACC, r2, v8);
            vec4f v10 = vmaddbc_w(ACC, r3, v8);
            store(rootMtx3, v10);
        }

        // ----- inverse(transpose) matrix + transformed point at sp+0x70 (d07c) -----
        {
            vec4f vf24 = load(rootMtx3);  // lqc2 vf24,48(a0)
            vec4f vf25 = VF00;
            vf25.x = VF00.x - VF00.w;  // vsubbc.x.w vf25,vf0,vf0 -> -1
            vec4f vf28 = vf24;
            vf28.x = vf24.x * vf25.x;
            vf28.y = vf24.y * vf25.x;
            vf28.z = vf24.z * vf25.x;  // vmulbc.xyz.x
            vf28.w = vf28.w - vf28.w;  // vsub.w -> 0
            // transpose the 3x3 of the matrix at sp+0x30 (MMI pack ops): rows -> columns
            vec4f m0 = load(rootMtx0), m1 = load(rootMtx1), m2 = load(rootMtx2);
            vf24 = {m0.x, m1.x, m2.x, 0.0f};        // column 0
            vf25 = {m0.y, m1.y, m2.y, 0.0f};        // column 1
            vec4f vf26 = {m0.z, m1.z, m2.z, 0.0f};  // column 2
            // ACC = transpose * vf28
            vec4f ACC = vmulabc_x(vf24, vf28);
            ACC = vmaddabc_y(ACC, vf25, vf28);
            ACC = vmaddabc_z(ACC, vf26, vf28);
            vec4f vf29 = vmaddbc_w(ACC, VF00, vf28);
            vf29.w = vf29.w - vf29.w;  // vsub.w -> 0
            vf29.w = vf29.w + VF00.w;  // vadd.w -> 1
            store(invRootMtx0, vf24);
            store(invRootMtx1, vf25);
            store(invRootMtx2, vf26);
            store(invRootMtx3, vf29);
        }

        // ----- IK chain walk: per-bone callbacks (d0f4) -----
        if (ikNodeCount != 0) {
            if (AOM_DBG_ON(DiagIkexec)) {
                static int s_dlog = 12;
                if (s_dlog > 0) {
                    --s_dlog;
                    const std::uint8_t ty = ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(charObj))->type;
                    const std::int16_t nb = (ccAddr != 0) ? charaClass->layout.nbNodes : -1;
                    AOM_DBG_ERR(
                        "[ikexec] CalcNodeQuaternionWithIK IK-walk: charObj=0x%08x type=%d nb=%d s3=0x%08x s4=%d\n",
                        static_cast<unsigned>(static_cast<std::uint32_t>(charObj)), (int)ty, (int)nb,
                        static_cast<unsigned>(static_cast<std::uint32_t>(ikRec)), (int)ikNodeCount);
                    std::fflush(stderr);
                }
            }
            for (std::int32_t bi = 0; bi < ikNodeCount; ++bi) {
                ::manager::MotionIkChainNode* const node =
                    ps2ptr<::manager::MotionIkChainNode>(static_cast<std::uint32_t>(ikRec));
                const std::int32_t focus = ::manager::GetSkeletonFocusNode(&node->focusNodeRef);
                const std::int32_t boneFn = node->exec;  // s0 = *(s3+4) (IK-work exec ptr)
                workFocusNode = focus;                   // sw v0,20(s8)
                sp18 = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&node->args));  // sw v1,24(s8)
                if (AOM_DBG_ON(DiagIkexec)) {
                    static int s_blog = 8;
                    if (s_blog > 0) {
                        --s_blog;
                        auto RW = [&](std::int32_t a) -> std::uint32_t {
                            return (static_cast<std::uint32_t>(a) >= 0x10000u)
                                       ? *ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(a))
                                       : 0u;
                        };
                        // exec is the record's +4 field (the `jalr work->exec` target); on the head
                        // it reads 1 (unresolved), not the neck-fit 0x40136760 -> the option-node
                        // exec is not resolved/installed on the host (see agent report).
                        AOM_DBG_ERR("[ikexec]   node bi=%d focus=%d exec=0x%08x | rec[0..8]=%08x %08x %08x\n", (int)bi,
                                    (int)focus, static_cast<unsigned>(static_cast<std::uint32_t>(boneFn)), RW(ikRec),
                                    RW(ikRec + 4), RW(ikRec + 8));
                        std::fflush(stderr);
                    }
                }
                ::aomcc_ik_execNodeCallback(static_cast<std::uint32_t>(boneFn), sp);
                ikRec += 12;  // addiu s3,s3,12
                const std::int32_t focusNode = workFocusNode;
                // Out-of-range marks are dropped: below the arrays is dead stack under sp; above them
                // the binary would hit its own frame, which the host keeps elsewhere.
                if (focusNode <= 0 || (focusNode & ::manager::kMotionOptionNode) == 0) {
                    const std::ptrdiff_t markOfs = (ptr1 - arrBase) + static_cast<std::ptrdiff_t>(focusNode) * 4;
                    if (markOfs >= 0 && focusNode < count1)
                        *reinterpret_cast<std::int32_t*>(arrBase + markOfs) = 1;
                } else {
                    const std::int32_t j = focusNode & ~::manager::kMotionOptionNode;
                    if (j < count2)
                        *reinterpret_cast<std::int32_t*>(optionMarks + j * 4) = 1;
                }
            }
        }

        if (count2 > 0) {
            const std::int32_t base = charaClass->ikInfos;
            for (std::int32_t i = 0; i < count2; ++i) {
                if (*reinterpret_cast<std::int32_t*>(optionMarks + i * 4) == 0) {
                    ::manager::MotionIkInfo* const rec =
                        ps2ptr<::manager::MotionIkInfo>(static_cast<std::uint32_t>(base + i * 0xd0));
                    store(rec->easedHitPos, load(charaClass->rootBasePos));
                    store(rec->currentQuat, load(::IdentityQuaternion));
                    rec->angle = 0;
                    rec->settled = 0;
                    rec->settleTime = 0;
                    reinterpret_cast<float&>(rec->settleTimeRate) = 1.0f;
                    rec->angleFadeTime = 0;
                    rec->grounded = 0;
                    reinterpret_cast<float&>(rec->landingWobbleTime) = 100.0f;
                }
            }
        }

        // ----- main IK NLERP loop over count1 nodes (d1c4) -----
        if (count1 > 0) {
            for (std::int32_t i = 0; i < count1; ++i) {
                if (*reinterpret_cast<std::int32_t*>(ptr1 + i * 4) != 0)
                    continue;  // visited
                float* wptr =
                    ps2ptr<float>(static_cast<std::uint32_t>(charaClass->ikNodeInterpWeights)) + i;  // blend weight
                const float w = *wptr;
                if (!(0.0f < w))
                    continue;  // c.olt.s 0,f0
                if (ps2ptr<float>(static_cast<std::uint32_t>(charaClass->ikNodeInterpFrames))[i] == 0.0f)
                    continue;

                const std::int32_t curQ = charaClass->fkNodeQuaternions + i * 16;                  // current quat
                const std::int32_t tgtQ = charaClass->ikNodeTargetQuaternions + i * 16;            // target quat
                std::memcpy(curQuat, ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(curQ)), 16);  // stash current

                // dot(target, current)
                vec4f vt = load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(tgtQ)));
                vec4f vc = load(curQuat);
                vec4f pr = vmul(vt, vc);
                float dot = pr.x + pr.y + pr.z + pr.w;
                *reinterpret_cast<float*>(quatDot) = dot;

                if (*reinterpret_cast<std::int32_t*>(quatDot) < 0) {  // bgez test on bits
                    vec4f cc = load(curQuat);
                    vec4f neg = qmtc2(-1.0f);
                    cc.x *= neg.x;
                    cc.y *= neg.x;
                    cc.z *= neg.x;
                    cc.w *= neg.x;  // vmulbc.xyzw.x
                    store(curQuat, cc);
                }

                // NLERP: result = target*w + current*(1-w)
                vec4f vf7 = qmtc2(w);
                vec4f tq = load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(tgtQ)));
                vec4f cq = load(curQuat);
                vec4f vf8 = VF00;
                vf8.w = VF00.w - vf7.x;  // vsubbc.w.x -> 1-w
                vec4f ACC = vmulabc_x(tq, vf7);
                vec4f vf9 = vmaddbc_w(ACC, cq, vf8);
                store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(curQ)), vf9);

                // normalize blended quat in place
                vec4f vb = load(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(curQ)));
                vec4f sqr = vmul(vb, vb);
                float lensq = sqr.x + sqr.y + sqr.z + sqr.w;
                float Q = vrsqrt(VF00.w, lensq);  // vrsqrt Q,vf0.w,vf15.x
                store(ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(curQ)), vmulq(vb, Q));

                // decay weight: w = max(0, w - ikBlend / *(s1+0x320)[i])
                const float denom = ps2ptr<float>(static_cast<std::uint32_t>(charaClass->ikNodeInterpFrames))[i];
                float dec = ::vu0::ps2_div(f20, denom);
                float nw = w - dec;
                *wptr = nw;
                if (!(0.0f <= nw))
                    nw = 0.0f;  // c.ole.s 0,f0
                *wptr = nw;
            }
        }
    } else {
        // ===== chain anchor absent: reset all per-node IK records (d308) =====
        const std::int32_t motion = charaClass->skeleton;
        const ::manager::SkeletonRec* const motionRec =
            ps2ptr<const ::manager::SkeletonRec>(static_cast<std::uint32_t>(motion));
        if (motion != 0) {
            const std::int32_t n = motionRec->ikCount - 1;  // *(motion+0x20)-1
            if (n != -1) {
                ::manager::MotionIkInfo* ikInfo =
                    ps2ptr<::manager::MotionIkInfo>(static_cast<std::uint32_t>(charaClass->ikInfos));
                for (std::int32_t k = n; k != -1; --k) {
                    ikInfo->settled = 0;
                    ikInfo->settleTime = 0;
                    reinterpret_cast<float&>(ikInfo->settleTimeRate) = 1.0f;
                    ikInfo->angleFadeTime = 0;
                    ikInfo->grounded = 0;
                    reinterpret_cast<float&>(ikInfo->landingWobbleTime) = 100.0f;
                    ikInfo->angle = 0;
                    ++ikInfo;
                }
            }
        }

        // re-resolve lc (a2 = charObj+0x90 iff type in {9,22}) (d364)
        const std::uint8_t type1 = ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(charObj))->type;
        ::manager::CharacterClass* lc2 =
            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(0));
        if (type1 == ::kernel::kScriptCharObj || type1 == ::kernel::kScriptLwsOrientObj)
            lc2 = &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<std::uint32_t>(charObj))
                       ->scriptCharacter20.character70;
        const std::int32_t cnt =
            ps2ptr<const ::manager::SkeletonRec>(static_cast<std::uint32_t>(lc2->skeleton))->ikCount;

        if (cnt > 0) {  // blezl skips when <=0
            const std::int32_t base = lc2->ikInfos;
            for (std::int32_t i = 0; i < cnt; ++i) {
                ::manager::MotionIkInfo* const rec =
                    ps2ptr<::manager::MotionIkInfo>(static_cast<std::uint32_t>(base + i * 0xd0));
                store(rec->easedHitPos, load(lc2->rootBasePos));
                store(rec->currentQuat, load(::IdentityQuaternion));
            }
        }
        if (motion != 0) {
            const std::int32_t nodes = motionRec->nodeCount;
            for (std::int32_t i = 0; i < nodes; ++i) {
                ps2ptr<std::int32_t>(static_cast<std::uint32_t>(charaClass->ikNodeInterpWeights))[i] = 0;
                ps2ptr<std::int32_t>(static_cast<std::uint32_t>(charaClass->ikNodeInterpFrames))[i] = 0;
            }
        }
    }

    // ----- epilogue: notify trampoline (d410 -> callObjectCallback 0x40243f50) -----
    ::manager::callObjectCallback(static_cast<std::intptr_t>(charObj));
}

// Exact port of sampleKeyframedQuaternion (RETAIL MANAGER 0x40232CE0), unnamed FUN_4022f488
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4022F488 -- a one-frame motion wraps to the fraction instead of dividing by zero
// UPGRADED: mods -- sampleKeyframedQuaternion is hookable
inline std::uint64_t sampleKeyframedQuaternion(unsigned char* outQuat, unsigned char* entry, float frame) {
    AOM_MOD_HOOK(sampleKeyframedQuaternion, outQuat, entry, frame);
    using namespace vu0;

    const std::int16_t* e16 = reinterpret_cast<const std::int16_t*>(entry);
    if (e16[0] < 8)
        return 0;  // slti v1,*(short)s1,8 ; bne -> return 0

    // wrap frame into [0, frameCount-1]
    float wrappedFrame = frame;
    {
        int whole;
        if (e16[2] == 1) {                      // 40232d20 bne v1,v0(=1)
            whole = ::vu0::ps2_cvt_w_s(frame);  // 40232d28 cvt.w.s / 40232d2c mfc1
        } else {
            const int span = e16[2] - 1;                                                         // 40232d38
            whole = span * ::vu0::ps2_cvt_w_s(::vu0::ps2_div(frame, static_cast<float>(span)));  // 40232d4c..58
        }
        wrappedFrame = frame - static_cast<float>(whole);   // 40232d5c..64
        if (wrappedFrame == 0.0f && 0.0f < frame)           // 40232d6c c.eq.s ; 40232d78 c.olt.s 0,frame
            wrappedFrame = static_cast<float>(e16[2] - 1);  // 40232d80..90
    }

    const int baseFrame = static_cast<int>(wrappedFrame);             // cvt.w.s f0,f12
    const float frac = wrappedFrame - static_cast<float>(baseFrame);  // f20 = f12 - baseFrame

    if (frac == 0.0f) {
        // exact keyframe — sample into outQuat directly
        ::manager::GetMotionColSphereInfoIntFrame(reinterpret_cast<float*>(outQuat), e16, baseFrame);
        return 0;  // v0 stays 0 on this path
    }

    float qA[4], qB[4];
    if (frac < 0.5f) {
        if (::manager::GetMotionColSphereInfoIntFrame(qA, e16, baseFrame) == 0)
            return 0;
        ::manager::GetMotionColSphereInfoIntFrame(qB, e16, baseFrame + 1);
        // out = qA*(1-frac) + qB*frac
        vec4f vf7 = qmtc2(1.0f - frac);
        vec4f vf5 = load(qA), vf6 = load(qB);
        vec4f vf8 = VF00;
        vf8.w = VF00.w - vf7.x;                // vsubbc.w.x -> 1-(1-frac)=frac
        vec4f ACC = vmulabc_x(vf5, vf7);       // qA*(1-frac)
        vec4f vf9 = vmaddbc_w(ACC, vf6, vf8);  // + qB*frac
        store(outQuat, vf9);
    } else {
        if (::manager::GetMotionColSphereInfoIntFrame(qA, e16, baseFrame) == 0)
            return 0;
        ::manager::GetMotionColSphereInfoIntFrame(qB, e16, baseFrame + 1);
        // out = qB*frac + qA*(1-frac)  (same lerp, registers swapped)
        vec4f vf7 = qmtc2(frac);
        vec4f vf5 = load(qB), vf6 = load(qA);
        vec4f vf8 = VF00;
        vf8.w = VF00.w - vf7.x;                // 1-frac
        vec4f ACC = vmulabc_x(vf5, vf7);       // qB*frac
        vec4f vf9 = vmaddbc_w(ACC, vf6, vf8);  // + qA*(1-frac)
        store(outQuat, vf9);
    }
    return 1;
}

void skelBoneHierarchyTransform(float, float, float, std::uint8_t*, std::uint8_t*, std::uint8_t*, std::uint8_t*,
                                std::uint8_t*, std::uint8_t*, std::uint8_t**, std::uint8_t*, std::uint8_t*,
                                std::uint8_t*, std::int32_t);

}  // namespace manager
