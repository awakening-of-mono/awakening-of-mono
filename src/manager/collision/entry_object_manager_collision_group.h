#pragma once

#include "../geometry/layout_class_struct.h"
#include "col_obj_def_struct.h"

// Exact port of EntryObjectManagerCollisionGroup (RETAIL MANAGER 0x40287A78)
// UPGRADED: mods -- EntryObjectManagerCollisionGroup is hookable
// RETAIL-ONLY
inline void EntryObjectManagerCollisionGroup(int32_t objMgr, int32_t groupParams) {
    AOM_MOD_HOOK(EntryObjectManagerCollisionGroup, objMgr, groupParams);
    extern int32_t objectManagerResourceInfo;
    int32_t collisionMgr = objectManagerResourceInfo + 0x60;  // s3; the cell is the preview-counterpart host storage
    int32_t groupArray = groupParams + static_cast<int32_t>(offsetof(::manager::ColObjDef, groupEnable));  // s4

    // 0x40287AC0..0x40287AD0: publish the requested depth into the object manager's own slot.
    {
        ::manager::LayoutClass* const lc = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objMgr)));  // a0 forwarded
        const int32_t mgr = static_cast<int32_t>(lc->collisionWork);            // lw v1,372(v0)
        const int32_t depth = ::kernel::ps2mem::ps2ptr<::manager::ColObjDef>(static_cast<std::uint32_t>(groupParams))
                                  ->collisionDepth;  // lh v0,12(s6)
        ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(static_cast<std::uint32_t>(mgr))->collisionDepth =
            depth;  // sw v0,32(v1)
    }

    for (int32_t i = 0; i < 16; ++i) {                                       // s8, `slti v0,s8,16` at 0x40287B90
        const int32_t groupEntry =
            *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(groupArray));  // lw v0,0(s4)
        const int32_t listHead = collisionMgr + 4;                                       // addiu s2,s3,4
        if (groupEntry != 0) {                                                           // beq v0,zero
            bool inserted = false;                                                       // s5, 0x40287AF0
            int32_t obj = 0;                                                             // s1, 0x40287AF8
            int32_t node = ::kernel::isysGroupForFirst(listHead);                        // 0x40287AEC
            while (node != 0) {                                              // beq s0,zero
                // PS2 reloads the object with `lw s1,0(s0)`; on the host isysGroupFor* already
                // return node.objDataPtr, so the cursor IS the object and the load is identity --
                // exactly as GetCollisionDB documents for the same seam.
                obj = node;  // lw s1,0(s0)
                ::manager::LayoutClass* const lc2 = ::manager::GetLayoutClass(
                    ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));     // 0x40287B18
                const int32_t nodeMgr = static_cast<int32_t>(lc2->collisionWork);       // lw a2,372(v0)
                const int32_t depth =
                    ::kernel::ps2mem::ps2ptr<::manager::ColObjDef>(static_cast<std::uint32_t>(groupParams))
                        ->collisionDepth;  // lh v1,12(s6)
                const int32_t nodeDepth =
                    ::kernel::ps2mem::ps2ptr<::manager::LayoutCollisionWork>(static_cast<std::uint32_t>(nodeMgr))
                        ->collisionDepth;                                               // lw v0,32(a2)
                if (nodeDepth < depth) {                                                // slt + bne = CONTINUE
                    node = ::kernel::isysGroupForNext(node);                            // 0x40287B00
                    continue;
                }
                // 0x40287B50: a0=objMgr, a1=listHead, a2=node, a3=0, t0=0, t1=0 -> insert BEFORE.
                ::kernel::isysAddGroupRelativeWithLinkParam(objMgr, listHead, node, 0, 0, 0);
                inserted = true;  // 0x40287B58
                break;
            }
            // 0x40287B5C: the iterator teardown, reached from BOTH the node==0 exit and the
            // insert above.  s1 is the last object the loop loaded, 0 if it never ran.
            if (obj != 0) {
                ::kernel::isysGroupForExit(obj);  // 0x40287B64
            }
            if (!inserted) {
                ::kernel::isysAddGroupWithLinkParam(objMgr, listHead, 0, 0);  // 0x40287B80
            }
        }
        groupArray += 4;    // addiu s4,s4,4   @0x40287B8C
        collisionMgr += 4;  // addiu s3,s3,4   @0x40287B98 (delay slot)
    }
}
