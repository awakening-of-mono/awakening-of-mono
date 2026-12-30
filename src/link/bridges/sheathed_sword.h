// sheathed_sword (PC upgrade): the equipped sword rests in the hero's sheath while it is not in his hand. The game
// deletes the sword's object on every item switch and its sheath is always the empty model, so a second layout object
// with the same model and shadow hangs on the sheath: no script, no collision, none of the sword's light or hit cells.
// nico_sheathScript places it after the sheath; the clip callback decides at draw time whether it shows, from the
// weapon in the hand at that moment, so a switch gives neither two swords nor an empty frame.
#pragma once
#include <cstdint>
#include <cstring>
#include "../../gamecore/gameflow/gameflow_state.h"
#include "../../gamecore/player/weapon_list_struct.h"
#include "../../gamecore/script/character_work_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../../kernel/platform/coop_context_backend.h"
#include "../../kernel/platform/settings_backend.h"
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/layout_class_struct.h"

namespace gamecore {

extern "C" std::int64_t chkPossessWeapon(std::int32_t weaponId);  // player/weapon/weapon_selection.h
inline void nico_weaponUpdateGeometry(intptr_t objData);          // player/weapon/weapon_object.h

namespace sheathed_sword {

using ::kernel::ps2mem::ps2ptr;

inline ::manager::LayoutClass* layoutOf(std::uint32_t obj) {
    return ::manager::GetLayoutClass(ps2ptr<std::uint8_t>(obj));
}

inline std::uint32_t parentOf(::manager::LayoutClass* lc) {
    return static_cast<std::uint32_t>(::manager::GetLayoutParentObj(reinterpret_cast<std::uint8_t*>(lc)));
}

// The object's name, in game memory: its address tells the object from every other. 0 until the first one is made.
inline std::uint32_t& nameAddr() {
    static std::uint32_t s = 0;
    return s;
}

inline std::uint32_t resolveRef(std::uint32_t ref) {
    const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
    const std::uint32_t base = tag.back() != 0 ? *ps2ptr<std::uint32_t>(ref - tag.back()) : 0u;
    if (base == 0 || base == static_cast<std::uint32_t>(DldSysUndefSymbol))
        return 0;
    const ::kernel::SheetHeader* const sheet = ps2ptr<::kernel::SheetHeader>(base);
    return sheet->dataAdrs + tag.index() * sheet->type->recordSize;
}
inline std::uint32_t resourceOf(std::uint32_t ref) {
    const std::uint32_t rec = resolveRef(ref);
    return rec != 0 ? ps2ptr<::manager::LayoutObjSheetRec>(rec)->resource : 0u;
}

inline bool isSword(std::int32_t weapon) {
    return weapon == kWeaponSword || weapon == kWeaponSunSword || weapon == kWeaponIcoSword;
}

inline const PlayerWork* workOf(std::uint32_t player) {
    return player != 0 ? reinterpret_cast<const PlayerWork*>(CheckSCRCharaAIWorkPtr(ps2ptr<void>(player))) : nullptr;
}

inline std::uint32_t swordDef(std::int32_t weapon) {
    const std::uint32_t table = SH_WeaponListDEFAULT[4];
    if (weapon == 0 || table == 0)
        return 0;
    return resolveRef(table + static_cast<std::uint32_t>(weapon) * static_cast<std::uint32_t>(sizeof(WeaponList)) +
                      static_cast<std::uint32_t>(offsetof(WeaponList, scriptLayoutRef)));
}

struct SwordModel {
    std::uint32_t model = 0, shadow = 0;
};
inline SwordModel modelOf(std::int32_t weapon) {
    const std::uint32_t def = swordDef(weapon);
    if (def == 0)
        return {};
    return {resourceOf(def + static_cast<std::uint32_t>(offsetof(::manager::ScriptLayoutObjDef, modelRef))),
            resourceOf(def + static_cast<std::uint32_t>(offsetof(::manager::ScriptLayoutObjDef, shadowModelRef)))};
}

// The sword he has with him: the one in his hand, else the one already in the sheath (the Item menu can equip
// several), else the first one equipped.
inline SwordModel swordOf(const PlayerWork* work, std::uint32_t sheathedModel) {
    if (isSword(work->weaponType))
        return modelOf(work->weaponType);
    SwordModel first;
    for (const std::int32_t w : {kWeaponSword, kWeaponSunSword, kWeaponIcoSword}) {
        if (chkPossessWeapon(w) == 0)
            continue;
        const SwordModel m = modelOf(w);
        if (sheathedModel != 0 && m.model == sheathedModel)
            return m;
        if (first.model == 0)
            first = m;
    }
    return first;
}

inline bool isOurs(std::uint32_t obj, const ::manager::LayoutClass* lc) {
    return lc != nullptr && nameAddr() != 0 && lc->name.addr == nameAddr() &&
           ps2ptr<const ::kernel::IsysObj>(obj)->type == ::kernel::kLayoutObj;
}
inline bool dying(std::uint32_t obj) {
    return (::kernel::isysObjFlags(static_cast<std::int32_t>(obj)) & 1u) != 0;
}

inline std::uint32_t childOf(::manager::LayoutClass* sheath) {
    for (std::int32_t link = ::manager::GetTwoWayLinkNext(
             static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(sheath->childLinks)));
         link != 0; link = ::manager::GetTwoWayLinkNext(link)) {
        const std::uint32_t obj = static_cast<std::uint32_t>(::manager::GetTwoWayLinkData(link));
        if (isOurs(obj, layoutOf(obj)) && !dying(obj))
            return obj;
    }
    return 0;
}

// A deleted sheath unlinks its sword and leaves it, never drawn, until the next one is made.
inline void deleteOrphans(std::int32_t group) {
    std::int32_t last = 0;
    for (std::int32_t o = ::kernel::isysGroupForFirst(group); o != 0; o = ::kernel::isysGroupForNext(o)) {
        last = o;
        const std::uint32_t obj = static_cast<std::uint32_t>(o);
        const ::manager::LayoutClass* const lc = layoutOf(obj);
        if (isOurs(obj, lc) && lc->hasGeometryPointer == 0 && !dying(obj))
            ::kernel::isysRequestDeleteObj(o);
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
}

// The sword along the sheath's axis, which it shares without a turn, just before the opening's cutscene draws it: the
// guard on the mouth (z 0), the tip (z -0.58) inside the sheath's end (z -0.52).
constexpr float kRestZ = 0.063f;

inline std::uint32_t create(std::uint32_t sheath, const SwordModel& sword) {
    // The init block and the geometry pointer leave this frame as 32-bit addresses.
    static const std::uintptr_t s_block = ::kernel::ps2mem::createPartition(0x100, 0x40);
    static const std::uintptr_t s_node = ::kernel::ps2mem::createPartition(0x40, 0x10);
    static const std::uintptr_t s_vecs = ::kernel::ps2mem::createPartition(0x30, 0x10);
    float* const vecs = reinterpret_cast<float*>(s_vecs);
    std::memcpy(vecs, ::ZeroPoint, 16);
    std::memcpy(vecs + 4, ::IdentityQuaternion, 16);
    std::memcpy(vecs + 8, ::ZeroPoint, 16);
    vecs[10] = kRestZ;
    ::manager::SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(s_node),
                                              static_cast<std::int32_t>(sheath), 0, vecs + 4, vecs + 8);

    if (nameAddr() == 0) {
        const std::uintptr_t name = ::kernel::ps2mem::createPartition(0x10, 0x10);
        std::memcpy(reinterpret_cast<void*>(name), "sheathed_sword", 15);
        nameAddr() = static_cast<std::uint32_t>(name);
        // the bigger swords' blades are longer and thicker than the sheath
        ::manager::getGsMeshBackend().hiltOnlyName = nameAddr();
    }
    std::uint32_t info[10] = {nameAddr(), 1};
    ::manager::LayoutObjInitDef def = {};
    def.offsetPosPtr = static_cast<std::uint32_t>(s_vecs);
    def.quatPtr = static_cast<std::uint32_t>(s_vecs) + 0x10u;
    def.geometryPointer = static_cast<std::uint32_t>(s_node);
    def.useGeoDynamics = 1;
    std::memset(reinterpret_cast<void*>(s_block), 0, 0x100);
    ::manager::buildLayoutObjInitRec(reinterpret_cast<std::uint32_t*>(s_block), sword.model, sword.shadow, info,
                                     reinterpret_cast<const std::uint32_t*>(&def), 0, 0, 0, 0);
    const std::int32_t obj = static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(
        ::manager::CreateLayoutObj(ps2ptr<void>(::kernel::rootPtn), 0, reinterpret_cast<void*>(s_block))));
    if (obj != 0)
        ::kernel::isysAddGroupWithLinkParam(
            obj, static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->rootScriptGroup)), 0, 0);
    return static_cast<std::uint32_t>(obj);
}

}  // namespace sheathed_sword

// nico_sheathScript, once the sheath stands in its place for this frame.
inline void aom_sheathedSwordStep(std::uint32_t sheath) {
    namespace S = sheathed_sword;
    ::manager::LayoutClass* const lc = S::layoutOf(sheath);
    std::uint32_t sword = S::childOf(lc);
    const std::uint32_t player = S::parentOf(lc);
    const PlayerWork* const work = ::kernel::platform::sheathedSwordOn() ? S::workOf(player) : nullptr;
    const std::uint32_t sheathed = sword != 0 ? S::layoutOf(sword)->dispBlock->model.addr : 0u;
    S::SwordModel want;
    if (work != nullptr) {
        const ::kernel::platform::coop::Scope as(::kernel::platform::coop::playerOfObject(player));
        want = S::swordOf(work, sheathed);
    }
    if (sword != 0 && sheathed != want.model) {
        ::kernel::isysRequestDeleteObj(static_cast<std::int32_t>(sword));
        sword = 0;
    }
    if (want.model == 0)
        return;
    if (sword == 0) {
        S::deleteOrphans(static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->rootScriptGroup)));
        sword = S::create(sheath, want);
        if (sword == 0)
            return;
    }
    nico_weaponUpdateGeometry(static_cast<intptr_t>(reinterpret_cast<std::uintptr_t>(S::layoutOf(sword))));
}

// The clip callback: true for a sheathed sword that is not to be drawn now.
inline bool aom_sheathedSwordHides(std::uint32_t obj) {
    namespace S = sheathed_sword;
    ::manager::LayoutClass* const lc = S::layoutOf(obj);
    if (!S::isOurs(obj, lc))
        return false;
    if (!::kernel::platform::sheathedSwordOn() || lc->hasGeometryPointer == 0 || S::dying(obj))
        return true;
    ::manager::LayoutClass* const sheath =
        S::layoutOf(static_cast<std::uint32_t>(::manager::GetGeometryPointerObject(&lc->geometryPointer)));
    const std::uint32_t player = S::parentOf(sheath);
    const PlayerWork* const work = S::workOf(player);
    if (work == nullptr || sheath->collisionEnable == 0 || sheath->dispBlock.addr == 0)
        return true;
    const ::manager::LayoutClass* const hero = S::layoutOf(player);
    if (((sheath->dispBlock->dispFlags | hero->dispBlock->dispFlags) & ::manager::kDispModelAnyHide) != 0)
        return true;
    if (work->weaponObj.addr != 0 && S::isSword(work->weaponType))
        return true;
    // A cutscene and the ending put the sword where they want it, or have taken it from him.
    if (::manager::GetCharacterClass(S::ps2ptr<std::uint8_t>(player))->demoMotionMode == 1 ||
        ::gameflowState() == kGameflowEnding)
        return true;
    {
        // The cloak that hides him: each half of a split screen draws in its own player's context, not in the owner's.
        const ::kernel::platform::coop::Scope as(::kernel::platform::coop::playerOfObject(player));
        if (_omakeSelectFlagChk(7) != 0)
            return true;
    }
    lc->dispBlock->transparency = sheath->dispBlock->transparency;
    return false;
}

}  // namespace gamecore
