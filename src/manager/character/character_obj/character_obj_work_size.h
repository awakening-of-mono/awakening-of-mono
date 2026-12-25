#include "../character_class_struct.h"
#include "../../geometry/script_obj_def_struct.h"
#include "../../motion/motion_ik_struct.h"
#include "../../../kernel/isys/isys_module_obj_struct.h"
extern "C" std::int32_t aomcc_chara_execWorkModuleGetSize(std::uint32_t ps2CodeWord,
                                                          std::int32_t params);  // link_bridges.h
extern "C" void aomcc_big_head_apply(std::uint8_t* cc, int step);                // link_bridges.h

inline int32_t GetLayoutObjWorkSize(int32_t params);  // 0x4026F428 geometry/layout_obj_work_size.h

inline int GetCollisionFinderWorkSize(int numEntries);         // 0x402A4AE0 collision/collision_finder_edge_link.h
inline int32_t GetCollisionEdgeLinkDBWorkSize(int64_t count);  // 0x402A4410 collision/damage_class_init.h

// Exact port of GetCharacterObjWorkSize (RETAIL MANAGER 0x402423C0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023E1F0 -- setup block offsets, option-node work 0x17A/0x12A by the class-def flag
// UPGRADED: mods -- GetCharacterObjWorkSize is hookable
inline int32_t GetCharacterObjWorkSize(int32_t params) {
    AOM_MOD_HOOK(GetCharacterObjWorkSize, params);
    using ::kernel::ps2mem::ps2ptr;
    ::manager::CharacterObjDef* const s1 =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterObjDef>(static_cast<std::uint32_t>(params));
    const uint32_t undef = static_cast<uint32_t>(::manager::DldSysUndefSymbol);

    const uint32_t resource = static_cast<uint32_t>(s1->charClassRec);
    int32_t nodeCount;
    int32_t optionNodeCount = -1;
    if (resource == 0) {
        nodeCount = s1->layout.nodeCount;
    } else {
        nodeCount = ps2ptr<::manager::SkeletonRec>(ps2ptr<::kernel::IsysModuleObj>(resource)->entry)->nodeCount;
        optionNodeCount = ps2ptr<::manager::SkeletonRec>(ps2ptr<::kernel::IsysModuleObj>(resource)->entry)->ikCount;
    }
    s1->layout.nodeCount = nodeCount;

    const int32_t layoutWorkSize = GetLayoutObjWorkSize(params);
    int32_t finderCount;
    if ((::kernel::ps2mem::ps2ptr<::manager::CharacterClassDef>(static_cast<uint32_t>(s1->classDef))->collisionFlags &
         1u) != 0) {
        const int32_t n = s1->collisionFinderCapacity;
        finderCount = n != 0 ? n << 2 : 0;  // 0x4008E264 movn
    } else {
        finderCount = s1->collisionFinderCapacity;
    }

    int32_t size = nodeCount * 0x108 + 0x33;
    const int32_t motionCount = s1->additionMotionCount;
    if (motionCount != 0)
        size = size + motionCount * 8 + (nodeCount * 0x10 + 0x80) * motionCount + 0x66;
    const bool wideOptionNodes =
        ((::kernel::ps2mem::ps2ptr<::manager::CharacterClassDef>(static_cast<uint32_t>(s1->classDef))->charFlags >> 6) &
         1u) != 0;
    if (optionNodeCount != 0)
        size = size + optionNodeCount * (wideOptionNodes ? 0x17A : 0x12A) + 0x33;
    size += 0x333;
    size += GetCollisionFinderWorkSize(finderCount);
    size = layoutWorkSize + size;
    size = size + nodeCount * 2 + 0x33;

    uint32_t cls = static_cast<uint32_t>(s1->classDef);
    {
        const uint32_t ref = cls + offsetof(::manager::CharacterClassDef, gazeAddChannelDefs);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        const int32_t count =
            (base != 0 && base != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count) : 0;
        size = size + count * 0x10 + 0x33;
    }
    {
        const uint32_t ref = cls + offsetof(::manager::CharacterClassDef, expressionDataPointsRef);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        const int32_t count =
            (base != 0 && base != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count) : 0;
        size = size + count * 0x10 + 0x33;
    }

    for (int32_t i = 0; i < 4; ++i) {
        const uint32_t ref =
            cls + static_cast<uint32_t>(i) * 4u + offsetof(::manager::CharacterClassDef, workModuleDefs);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        uint32_t entry = 0;
        if (base != 0 && base != undef)
            entry = ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                    tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize;
        if (entry == 0)
            continue;
        const uint32_t callback = *ps2ptr<uint32_t>(entry);
        if (callback == 0)
            continue;
        size += aomcc_chara_execWorkModuleGetSize(callback, params);  // 0x4008E410 jalr v0, a0=params
        cls = static_cast<uint32_t>(s1->classDef);
    }

    size +=
        GetJudgeVolumeClassWorkSize(&::kernel::ps2mem::ps2ptr<::manager::CharacterClassDef>(cls)->judgeVolumeResource);

    cls = static_cast<uint32_t>(s1->classDef);
    const int32_t jointCount = ::kernel::ps2mem::ps2ptr<::manager::CharacterClassDef>(cls)->motShiftCallBackMaxEntry;
    size += jointCount != 0 ? jointCount * 0x10 + 0x33 : 0;
    const int32_t jointCount2 = ::kernel::ps2mem::ps2ptr<::manager::CharacterClassDef>(cls)->motShiftCallBackMaxEntry;
    size += jointCount2 != 0 ? jointCount2 * 0x10 + 0x33 : 0;
    if ((::kernel::ps2mem::ps2ptr<::manager::CharacterClassDef>(cls)->collisionFlags & 2u) != 0)
        size += GetCollisionEdgeLinkDBWorkSize(s1->collisionFinderCapacity);

    return size;
}

// Exact port of ReleaseCharacterClassMotSyncAnim (RETAIL MANAGER 0x402447D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40240478 -- character class offsets
// UPGRADED: mods -- ReleaseCharacterClassMotSyncAnim is hookable
inline void ReleaseCharacterClassMotSyncAnim(char* characterClass) {
    AOM_MOD_HOOK(ReleaseCharacterClassMotSyncAnim, characterClass);
    const uint32_t obj = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(characterClass));
    for (const uint32_t off : {static_cast<int>(offsetof(::manager::CharacterClass, motSyncAnimGroup)),
                               static_cast<int>(offsetof(::manager::CharacterClass, motChangeSyncAnimGroup))}) {
        const uint8_t type = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type;  // 40090498 / 4009051c
        const int32_t group = static_cast<int32_t>(
            ((type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj) ? obj + 0x90u : 0u) + off);
        int32_t last = 0;
        for (int32_t o = ::kernel::isysGroupForFirst(group); o != 0; o = ::kernel::isysGroupForNext(o)) {
            last = o;
            ::kernel::isysRequestDeleteObj(o);
        }
        if (last != 0)
            ::kernel::isysGroupForExit(last);
        ::kernel::isysDeleteGroupAllObj(group);
    }
}

// Exact port of ReleaseCharacterClassMotSyncAnimForceDeleteGroupWithMotChange (RETAIL MANAGER 0x402465E8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242138 -- character class offsets
// UPGRADED: mods -- ReleaseCharacterClassMotSyncAnimForceDeleteGroupWithMotChange is hookable
inline void ReleaseCharacterClassMotSyncAnimForceDeleteGroupWithMotChange(char* cc) {
    AOM_MOD_HOOK(ReleaseCharacterClassMotSyncAnimForceDeleteGroupWithMotChange, cc);
    const uint32_t obj = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cc));
    const uint8_t type = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(obj)->type;  // 40092150
    const int32_t group = static_cast<int32_t>(
        ((type == ::kernel::kScriptCharObj || type == ::kernel::kScriptLwsOrientObj) ? obj + 0x90u : 0u) +
        static_cast<int>(offsetof(::manager::CharacterClass, motChangeSyncAnimGroup)));  // 40092168
    int32_t last = 0;
    for (int32_t o = ::kernel::isysGroupForFirst(group); o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        ::kernel::isysRequestDeleteObj(o);
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
    ::kernel::isysDeleteGroupAllObj(group);  // 400921d4 j
}

// Exact port of UpdateCharacterClassGeometry (RETAIL MANAGER 0x40246808)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242358 -- character class offsets
// UPGRADED: big_head -- scales the head's palette entry while the cheat is on
// UPGRADED: mods -- UpdateCharacterClassGeometry is hookable
void UpdateCharacterClassGeometry(uint8_t* cc) {
    AOM_MOD_HOOK(UpdateCharacterClassGeometry, cc);
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);
    UpdateLayoutClassGeometry((&ccObj->layout));

    uint8_t flags = ccObj->layout.matrixFlags;
    if (flags & ::manager::kLayoutNodeSkin) {
        if (ccObj->layout.nbNodes > 0) {
            for (int32_t i = 0; i < ccObj->layout.nbNodes; i++) {
                const ::kernel::Mat4* a = &ccObj->layout.nodeMatrices4.get()[i];
                const ::kernel::Mat4* b = &ccObj->initialInverseMatrices.get()[i];
                ::kernel::Mat4* d = &ccObj->layout.nodeMatrices8.get()[i];
                const ::vu0::vec4f vf14 = ::vu0::load(a->m[0]);
                const ::vu0::vec4f vf15 = ::vu0::load(a->m[1]);
                const ::vu0::vec4f vf16 = ::vu0::load(a->m[2]);
                const ::vu0::vec4f vf17 = ::vu0::load(a->m[3]);
                ::vu0::vec4f vf[4] = {::vu0::load(b->m[0]), ::vu0::load(b->m[1]), ::vu0::load(b->m[2]),
                                      ::vu0::load(b->m[3])};
                for (::vu0::vec4f& r : vf) {
                    ::vu0::vec4f acc = ::vu0::vmulabc_x(vf14, r);
                    acc = ::vu0::vmaddabc_y(acc, vf15, r);
                    acc = ::vu0::vmaddabc_z(acc, vf16, r);
                    r = ::vu0::vmaddbc_w(acc, vf17, r);
                }
                ::vu0::store(d->m[0], vf[0]);
                ::vu0::store(d->m[1], vf[1]);
                ::vu0::store(d->m[2], vf[2]);
                ::vu0::store(d->m[3], vf[3]);
            }
            flags = ccObj->layout.matrixFlags;
        }
    }
    if (flags & ::manager::kLayoutNodeQuats) {
        const float* rootPos = ::kernel::ps2mem::ps2ptr<const float>(
            static_cast<std::uint32_t>(static_cast<int32_t>(ccObj->layout.nodeQuats.addr)));
        std::memcpy(ccObj->node0Quat, rootPos, 16);
    }
    aomcc_big_head_apply(cc, 0);
}

// Exact port of ResetCharacterClassSlideStatus (RETAIL MANAGER 0x40246BF8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40242800 -- character class offsets (the slide vector, not the pendulum work)
// UPGRADED: mods -- ResetCharacterClassSlideStatus is hookable
inline void ResetCharacterClassSlideStatus(::manager::CharacterClass* character) {
    AOM_MOD_HOOK(ResetCharacterClassSlideStatus, character);
    std::memcpy(character->slideVector, ::ZeroVector, 16);
}

// Forward decl of SetCharacterObjDemoMotionMode (0x4023E9F8) — defined in character_class_motion.h,
// which character_obj.h includes AFTER init_character_obj.h.
inline int32_t SetCharacterObjDemoMotionMode(float scale, int32_t obj, int32_t demoMotionEntry, int32_t quatPtr);
// Leaves of SetCharacterObjDemoMotionMode, forward-declared here for visibility.
inline int32_t SetDemoMotionOrientInfo(int32_t* out, int32_t geoHandle, const int32_t* geoData);
inline void ReleaseCharacterClassMotSyncAnim(char* characterClass);

// ===========================================================================