#include "../geometry/geometry_pointer_struct.h"
#include "../../debug/debug_hooks_backend.h"
#include <cstdint>
#include "../../kernel/isys/sheet_header_struct.h"
#include <cstdio>
#include <cstdlib>
#include "init_lws_demo_orient.h"
#include "demo_lws_cut_def_struct.h"
#include "../animation/skel_focus_def_struct.h"
#include "../../gamecore/stage/stage_layout_struct.h"
#include "../../kernel/memory/ps2_memory.h"  // ps2mem::createPartition (arena-backed node block)

namespace manager {
void SetGeometryPointerNodePosState(::manager::GeometryPointer* out, std::int32_t obj, std::int32_t zero, void* quat,
                                    void* vec);  // 0x402ACB68
}
#include "../../kernel/math/ios_math_constants.h"

namespace manager {

extern int DldSysUndefSymbol;

std::int32_t PlayScriptAnimationSequence(std::int32_t animContext, std::int32_t cleanupObj, std::int32_t startFrame,
                                         std::int32_t mode);   // 0x40281240
void* CreateScriptAnimationSequence(std::uint8_t* seqParams);  // 0x40283f88
// KERNEL isysAddGroupWithLinkParam 0x40018AD0: the out-of-line manager:: binding in
// link/bridges/render_chain.h, since the kernel body is inline in kernel_decls.h.
void isysAddGroupWithLinkParam(int obj, int groupId, int p3, int p4);

}  // namespace manager

extern "C" void aomcc_ExecScriptAnimationObjClothGeometry(std::int32_t obj, float f12, float f13);  // 0x40291780

namespace manager {

// Exact port of InitLwsDemoOrient (RETAIL MANAGER 0x4027EE20)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40276AB0 -- script-anim sequence block offsets, 9 records, play mode argument, cloth pre-roll
// UPGRADED: mods -- InitLwsDemoOrient is hookable
void InitLwsDemoOrient(int group, int node, int field90, int demoObj, int playMode) {
    AOM_MOD_HOOK(InitLwsDemoOrient, group, node, field90, demoObj, playMode);
    using ::kernel::ps2mem::ps2ptr;
    // a0 -> sp+112 (the isysAddGroupWithLinkParam link target); a2 -> sp+116; a3 -> s8.

    // ---- prologue: resolve the sub-records table subRecords from *(node) ----
    // 0x400c6ae8..6b50
    const bool dbg = AOM_DBG_ON(DiagDemoop1);
    std::uint32_t nodeWord = *ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(node));  // lw t0,0(a1)
    std::int32_t subRecords = 0;
    {
        const std::uint32_t ref = static_cast<std::uint32_t>(node);
        const std::uint32_t back = nodeWord & ::kernel::ps2mem::kBackRefOffsetMask;
        const std::uint32_t module = back != 0 ? *ps2ptr<std::uint32_t>(ref - back) : 0u;
        if (module != 0 && module != static_cast<std::uint32_t>(DldSysUndefSymbol))
            subRecords = static_cast<std::int32_t>(
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(module)->dataAdrs +
                ((nodeWord >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(module)->type->recordSize);
    }
    if (dbg)
        std::fprintf(stderr, "[initlws] node=0x%08x *(node)=0x%08x puVar6(sub-records table)=0x%08x %s\n",
                     static_cast<std::uint32_t>(node), nodeWord, static_cast<std::uint32_t>(subRecords),
                     subRecords ? "" : "-> EMPTY (sub-table unresolved, no orient objects built)");
    if (subRecords == 0)
        return;  // beq a0,zero -> exit

    std::int32_t cut = subRecords;
    for (int cutsLeft = 8; cutsLeft != -1; --cutsLeft, cut += sizeof(::manager::DemoLWSCut)) {
        // a2 = *(s3+0)   (subRecords[0])   -> sequenceObj (s2), resolved twice in binary (identical)
        std::uint32_t w0 =
            ps2ptr<::manager::DemoLWSCut>(static_cast<std::uint32_t>(cut))->sequence;  // 0x400c6b60 lw a2,0(s3)
        std::int32_t sequenceObj = 0;
        {
            const std::uint32_t ref = static_cast<std::uint32_t>(cut);
            const std::uint32_t back = w0 & ::kernel::ps2mem::kBackRefOffsetMask;
            const std::uint32_t module = back != 0 ? *ps2ptr<std::uint32_t>(ref - back) : 0u;
            if (module != 0 && module != static_cast<std::uint32_t>(DldSysUndefSymbol))
                sequenceObj = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(module)->dataAdrs +
                    ((w0 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(module)->type->recordSize);
        }

        if (dbg) {
            std::uint32_t back = w0 & ::kernel::ps2mem::kBackRefOffsetMask;
            std::int32_t slotBack = cut + 0 - static_cast<std::int32_t>(back);
            std::int32_t module = back ? *ps2ptr<std::int32_t>(static_cast<std::uint32_t>(slotBack)) : 0;
            // module header dump: after streaming (kDemoTypes 99u) + insertObject, *(module+8)
            // should be the class descriptor (whose +0xc = node stride), NOT the on-disc hash.
            // This confirms the type-99 stream+insert took and the decoded stride is valid.
            std::int32_t mCls = 0, mStride = 0, mArr = 0, mCnt = 0;
            if (module >= 0x100000 && ::kernel::ps2mem::isEeResident(static_cast<std::uint32_t>(module))) {
                mCls = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(module))->type.addr);
                mArr = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(module))->dataAdrs);
                mCnt = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(module))->count);
                if (mCls >= 0x100000 && ::kernel::ps2mem::isEeResident(static_cast<std::uint32_t>(mCls)))
                    mStride = static_cast<std::int32_t>(
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetType>(static_cast<std::uint32_t>(mCls))->recordSize);
            }
            std::fprintf(stderr,
                         "[initlws]   sub[%d] @0x%08x: w0=0x%08x back=0x%x slotBack=0x%08x "
                         "module=0x%08x [+8=0x%08x +0xc(cnt)=%d +0x10(arr)=0x%08x stride=%d] -> s2=0x%08x %s\n",
                         8 - cutsLeft, static_cast<std::uint32_t>(cut), w0, back, static_cast<std::uint32_t>(slotBack),
                         static_cast<std::uint32_t>(module), static_cast<std::uint32_t>(mCls), mCnt,
                         static_cast<std::uint32_t>(mArr), mStride, static_cast<std::uint32_t>(sequenceObj),
                         sequenceObj ? "OK -> creates orient obj" : "SKIP (first ref unresolved)");
        }

        if (sequenceObj == 0)
            continue;  // beq v0,zero -> next (0x400c6bac->6d44)

        // (the binary re-resolves subRecords[0] again into v0 at 0x400c6bb0..6bf8; same value -> s2-equivalent)
        // s2 already holds it; the second resolve is dead-identical.

        // a1 = *(s3+4)   (subRecords[1])   -> nodeObjAddr (s1)
        std::uint32_t w1 = ps2ptr<::manager::DemoLWSCut>(static_cast<std::uint32_t>(cut))
                               ->nodeObj;  // 0x400c6bfc..6c00 (a0=s3+4; lw v1,0)
        std::int32_t nodeObjAddr = 0;
        {
            const std::uint32_t ref = static_cast<std::uint32_t>(cut) + offsetof(::manager::DemoLWSCut, nodeObj);
            const std::uint32_t back = w1 & ::kernel::ps2mem::kBackRefOffsetMask;
            const std::uint32_t module = back != 0 ? *ps2ptr<std::uint32_t>(ref - back) : 0u;
            if (module != 0 && module != static_cast<std::uint32_t>(DldSysUndefSymbol))
                nodeObjAddr = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(module)->dataAdrs +
                    ((w1 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(module)->type->recordSize);
        }

        // v0 = *(s3+8)   (subRecords[2])   -> v0node (v0)
        std::uint32_t w2 = ps2ptr<::manager::DemoLWSCut>(static_cast<std::uint32_t>(cut))->nodeSel;  // 0x400c6c4c..6c50
        std::int32_t v0node = 0;
        {
            const std::uint32_t ref = static_cast<std::uint32_t>(cut) + offsetof(::manager::DemoLWSCut, nodeSel);
            const std::uint32_t back = w2 & ::kernel::ps2mem::kBackRefOffsetMask;
            const std::uint32_t module = back != 0 ? *ps2ptr<std::uint32_t>(ref - back) : 0u;
            if (module != 0 && module != static_cast<std::uint32_t>(DldSysUndefSymbol))
                v0node = static_cast<std::int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(module)->dataAdrs +
                    ((w2 >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                        ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(module)->type->recordSize);
        }

        if (dbg) {
            std::fprintf(stderr,
                         "[initlws]   entry s6=%d s3=0x%08x s2(*s3+0)=0x%08x "
                         "s1(*s3+4)=0x%08x v0node(*s3+8)=0x%08x\n",
                         cutsLeft, static_cast<std::uint32_t>(cut), static_cast<std::uint32_t>(sequenceObj),
                         static_cast<std::uint32_t>(nodeObjAddr), static_cast<std::uint32_t>(v0node));
            // ref[1]/ref[2] IMPORT-SLOT dump (st[2]-drop RE): each packed ref's back-slot
            // is a [word0, hash, type] import triple bindDemoRecordGraph should have bound.
            // When s1/v0node read 0, this prints WHICH hash/type module is missing.
            for (int rj = 1; rj <= 2; ++rj) {
                std::int32_t a = cut + rj * 4;
                std::uint32_t w = static_cast<std::uint32_t>(*ps2ptr<std::int32_t>(static_cast<std::uint32_t>(a)));
                std::uint32_t back = w & ::kernel::ps2mem::kBackRefOffsetMask;
                std::int32_t slot = a - static_cast<std::int32_t>(back);
                std::fprintf(
                    stderr,
                    "[initlws]     ref[%d] w=0x%08x back=0x%x slot=0x%08x "
                    "triple=[w0=0x%08x hash=0x%08x type=0x%08x]\n",
                    rj, w, back, static_cast<std::uint32_t>(slot),
                    back ? static_cast<std::uint32_t>(*ps2ptr<std::int32_t>(static_cast<std::uint32_t>(slot))) : 0u,
                    back ? static_cast<std::uint32_t>(*ps2ptr<std::int32_t>(static_cast<std::uint32_t>(slot + 4))) : 0u,
                    back ? static_cast<std::uint32_t>(*ps2ptr<std::int32_t>(static_cast<std::uint32_t>(slot + 8)))
                         : 0u);
            }
        }

        std::int32_t s0obj = 0;  // created object (s0)

        static thread_local std::uintptr_t s_nodeBlkScratch = ::kernel::ps2mem::createPartition(0x40, 0x10);
        const std::int32_t nodeBlk = static_cast<std::int32_t>(s_nodeBlkScratch);
        if (nodeObjAddr != 0) {
            ::manager::SetGeometryPointerNodePosState(
                reinterpret_cast<::manager::GeometryPointer*>(
                    ::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(nodeBlk))),
                static_cast<std::int32_t>(
                    ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(nodeObjAddr))->loadedObj),
                ps2ptr<::manager::SkelFocusDef>(static_cast<std::uint32_t>(v0node))->focusNode,
                const_cast<float*>(::IdentityQuaternion), const_cast<float*>(::ZeroPoint));
            if (dbg)
                std::fprintf(stderr,
                             "[initlws]   nodeBlk=0x%08x {obj=0x%08x sel=0x%08x "
                             "quat=ident point=zero type=1}\n",
                             static_cast<std::uint32_t>(nodeBlk),
                             ps2ptr<::gamecore::GameObject>(static_cast<std::uint32_t>(nodeObjAddr))->loadedObj,
                             static_cast<std::uint32_t>(
                                 ps2ptr<::manager::SkelFocusDef>(static_cast<std::uint32_t>(v0node))->focusNode));
        }

        std::int32_t st[11];
        st[0] = sequenceObj;
        st[1] = ::kernel::rootPtn;
        st[2] = (nodeObjAddr != 0) ? nodeBlk : 0;
        st[3] = (nodeObjAddr != 0) ? 0 : field90;
        st[4] =
            (nodeObjAddr != 0) ? 0 : static_cast<std::int32_t>(cell::kernel::IdentityQuaternion);  // IdentityQuaternion
        if (nodeObjAddr == 0 && dbg)
            std::fprintf(stderr, "[initlws]   WARN: s1==0 fallback lane (st[3]=field90 "
                                 "st[4]=IdentityQuaternion) -- transform record unresolved\n");
        st[5] = 0;
        st[6] = demoObj;
        st[7] = 0;
        st[8] = 0;
        st[9] = 1;
        st[10] = -1;

        s0obj = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
            ::manager::CreateScriptAnimationSequence(reinterpret_cast<std::uint8_t*>(st))));

        if (s0obj != 0) {
            PlayScriptAnimationSequence(s0obj, 0, -1, playMode);
            for (int i = 9; i >= 0; --i)
                aomcc_ExecScriptAnimationObjClothGeometry(s0obj, 1.0f / 30.0f, 30.0f);
        }

        ::manager::isysAddGroupWithLinkParam(s0obj, group, 0, 0);
        if (dbg)
            std::fprintf(stderr, "[initlws]   -> CreateScriptAnimationObj=0x%08x %s\n",
                         static_cast<std::uint32_t>(s0obj),
                         s0obj ? "CREATED + linked to group" : "(create returned 0)");
    }
}

}  // namespace manager
