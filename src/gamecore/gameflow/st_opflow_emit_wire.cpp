#include "../../manager/geometry/geometry_pointer_struct.h"
#include "../../kernel/math/ios_math_constants.h"
#include <cstdint>
#include <cstring>
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace manager {
::manager::LayoutClass* GetLayoutClass(uint8_t* obj);
}  // 0x4026F1A0
#include "../../kernel/memory/ps2_memory.h"                 // kernel::ps2mem::ps2lowp
#include "../../manager/geometry/layout_obj_debug_reset.h"  // manager::CallLayoutObjDebugResetFunc

// ---- stagemanager_restartstagecore and its neighbours (resolve from main.obj; scopes verified) ----
namespace gamecore {
void initstage(std::uint64_t p1, std::uint64_t p2, std::uint64_t p3, std::uint64_t p4, std::uint64_t p5, int p6);

// Exact port of stagemanager_restartstagecore (PREVIEW GAMECORE 0x401292C0)
// UPGRADED: mods -- stagemanager_restartstagecore is hookable
void stagemanager_restartstagecore(void* def, std::int32_t id, std::int32_t flags, std::int32_t mode) {
    AOM_MOD_HOOK(stagemanager_restartstagecore, def, id, flags, mode);
    initstage(static_cast<std::uint64_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(def))),
              static_cast<std::uint64_t>(static_cast<std::int64_t>(id)),
              static_cast<std::uint64_t>(static_cast<std::int64_t>(flags)), ~std::uint64_t{0},  // a3 = -1
              static_cast<std::uint64_t>(static_cast<std::int64_t>(mode)), 1);
}
// nico_hydePlayerByMagireManteau -- the deferral above DOES hold for this one, unlike
void nico_hydePlayerByMagireManteau(void*, void*);
}  // namespace gamecore

namespace gamecore {}  // namespace gamecore

namespace manager {
void ForceUnparentLayoutObj(std::int32_t obj);               // 0x4026F6D0
::manager::CharacterClass* GetCharacterClass(uint8_t* obj);  // 0x402419E0
void UpdateCharacterClassGeometry(std::uint8_t* cc);         // 0x40242358
void charrootdyn_getRegularColFinderPosition(float* output, std::uint8_t* obj, const float* quat,
                                             const float* pos);              // 0x4025DF08
void SetCharacterObjDemoCutFinishFlag(std::int32_t obj, std::int32_t flag);  // 0x402535B8
void UpdateLayoutClassSimpleGeometry(uint8_t* lc, float timeScale);          // 0x4026CC98
std::int32_t GetClothDynamics(std::int32_t objHandle, float dt, float param2, std::int32_t targetParam,
                              std::int32_t flagParam);                 // 0x402B1928 cloth_dynamics.h:493
void UpdateLayoutClassPastSimpleGeometry(::manager::LayoutClass* lc);  // 0x4026FBE8
void SetLayoutClassRootQuaternion(uint8_t* lc, const float* quat);     // 0x4026F968 layout_obj_child_links.h:61
void UpdateLayoutClassPastGeometry(::manager::LayoutClass* lc);        // 0x40270260
// CallLayoutObjDebugResetFunc(int32_t) 0x40270690 comes from the header included at the top
// of this file -- see the note there; a bare declaration of it does NOT link.
// UpdateCharacterClassPastGeometry 0x40242460 has NO linkable body -- see its call site.
}
namespace gamecore {
void initLayoutCharObj(int* obj, std::int32_t flag);
}

namespace gamecore {
void aom_coopNoteObjectMoved(std::uint32_t obj);  // link/bridges/coop_second_pair.h
}

// Exact port of DebugSetObjectGeometry (RETAIL GAMECORE 0x40107318)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40106CB0 -- character class offsets
// UPGRADED: coop -- a held-game move of P1 or P1's horse is noted for P2's regroup
// UPGRADED: mods -- DebugSetObjectGeometry is hookable
extern "C" void DebugSetObjectGeometry(std::uint64_t obj, void* matrix, float* position) {
    AOM_MOD_HOOK(DebugSetObjectGeometry, obj, matrix, position);
    const std::int32_t objAddr = static_cast<std::int32_t>(static_cast<std::uint32_t>(obj));

    // 0x40106cd0-cd8: ForceUnparentLayoutObj(obj), CallLayoutObjDebugResetFunc(obj)
    ::manager::ForceUnparentLayoutObj(objAddr);
    ::manager::CallLayoutObjDebugResetFunc(objAddr);

    ::gamecore::initLayoutCharObj(reinterpret_cast<int*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj))),
                                  0);

    // 0x40106ce8: lc = GetLayoutClass(obj)
    ::manager::LayoutClass* const lcObj =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objAddr)));
    uint8_t* const lc = reinterpret_cast<uint8_t*>(lcObj);
    if (lc == 0)
        return;  // 0x40106cfc: beq s1,zero -> epilogue
    ::manager::LayoutClass* const lcBase = lcObj;

    const std::uint32_t posSlot = lcBase->posPtr.addr;
    std::memcpy(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(posSlot)), position, 16);

    // 0x40106d10-d14: *(lc+0x40) = position quad
    std::memcpy(lcBase->rootPos, position, 16);

    // 0x40106d18/d20: *(lc+0x30) = ::ZeroVector quad (lq 0(a2) / sq v1,48(s1))
    std::memcpy(lcBase->velocity, ::ZeroVector, 16);

    // 0x40106d1c: cc = GetCharacterClass(OBJ).  a0 was reloaded with s2 at 0x40106cf0 and nothing
    // between there and the jal writes a0 -- so the argument is the OBJECT, not the layout class.
    ::manager::CharacterClass* const ccObj =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(objAddr)));
    std::uint8_t* const cc = reinterpret_cast<uint8_t*>(ccObj);

    if (cc != nullptr) {
        // Character-class arm (fall-through of the 0x40106d30 beq; 0x40106d38..d68)
        // 0x40106d38: UpdateCharacterClassGeometry(cc)
        ::manager::UpdateCharacterClassGeometry(cc);

        // 0x40106d40-d50: charrootdyn_getRegularColFinderPosition(cc+p_4B0, cc,
        //                     *(lc+0x13c), *(lc+0x134))  -- both `lw`, four bytes each.
        const std::uint32_t quatPtr = lcBase->quatPtr.addr;
        const std::uint32_t posPtr = lcBase->posPtr.addr;
        ::manager::charrootdyn_getRegularColFinderPosition(&ccObj->collisionFinderPos[0], cc,
                                                           ::kernel::ps2mem::ps2ptr<const float>(quatPtr),
                                                           ::kernel::ps2mem::ps2ptr<const float>(posPtr));

        const std::uint32_t pastSrc = ccObj->layout.prevPosPtr.addr;
        std::memcpy(ccObj->prevPrevPos, ::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(pastSrc)), 16);
        ::manager::UpdateLayoutClassPastGeometry((&ccObj->layout));
        std::memcpy(ccObj->prevCollisionFinderPos, ccObj->collisionFinderPos, 16);

        // 0x40106d5c-d64: SetCharacterObjDemoCutFinishFlag(obj, 1)
        ::manager::SetCharacterObjDemoCutFinishFlag(objAddr, 1);
    } else {
        // No-character-class arm (0x40106d70..da4).  f12 = 100.0f was set at 0x40106d28 BEFORE
        // the branch, and the beq's delay slot (0x40106d34) put a0 = s1 = lc.
        // 0x40106d70: UpdateLayoutClassSimpleGeometry(lc, 100.0f)
        ::manager::UpdateLayoutClassSimpleGeometry(lc, 100.0f);

        // 0x40106d78-d98: GetClothDynamics(obj, 0.01f, 100.0f, 1, 0)
        //   f12 = 0x3c23d70a = 0.01f, f13 = 0x42c80000 = 100.0f, a1 = 1, a2 = 0 (delay slot).
        //   Its return value is discarded (nothing reads v0).
        (void)::manager::GetClothDynamics(objAddr, 0.01f, 100.0f, 1, 0);

        // 0x40106d9c: UpdateLayoutClassPastSimpleGeometry(lc)
        ::manager::UpdateLayoutClassPastSimpleGeometry(lcObj);
    }

    // 0x40106dc0: TAIL CALL SetLayoutClassRootQuaternion(a0 = lc, a1 = s3 = the incoming a1)
    ::manager::SetLayoutClassRootQuaternion(lc, reinterpret_cast<const float*>(matrix));
    ::gamecore::aom_coopNoteObjectMoved(static_cast<std::uint32_t>(objAddr));
}
