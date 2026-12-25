#pragma once
#include "animal_ai_decls.h"
#include <cstring>
#include "../../manager/character/character_class_struct.h"
#include "../../manager/geometry/script_obj_def_struct.h"
#include "ai_util/animal_work_struct.h"
#include "kite_data_struct.h"
#include "gex_data_struct.h"

inline void AI_SetAnimalLayout(float radius, float halfHeight, float* layout,
                               const float* pos);  // ai/ai_util/animal_ai_setup.h
namespace gamecore {
inline void Kite_SetAnimalLayout(float radius, float halfHeight, float distParam, float* outWork, const float* posVec);
inline int32_t AI_GetCurMotionKind(int32_t objHandle);  // ai/ai_util/damage_checks.h
}

// Exact port of resolveSetupRecordScale (RETAIL GAMECORE 0x401A8698)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x40198338 -- 0x920 kite work; stores the record's sight range at +0x7C4 and, for type 8, its layout
// UPGRADED: mods -- resolveSetupRecordScale is hookable
inline std::uint32_t resolveSetupRecordScale(std::uintptr_t kiteAddr) {
    AOM_MOD_HOOK(resolveSetupRecordScale, kiteAddr);
    ::gamecore::KiteWork* const kite = reinterpret_cast<::gamecore::KiteWork*>(kiteAddr);
    std::uintptr_t current = ::kernel::isysGetThisSubThread();
    const ::manager::ScriptClassHeader* const obj_state = reinterpret_cast<const ::manager::ScriptClassHeader*>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current))));

    std::uintptr_t link = obj_state->scriptDataRef;
    std::uint32_t back_ofs = *reinterpret_cast<const std::uint32_t*>(link) & ::kernel::ps2mem::kBackRefOffsetMask;
    std::uintptr_t container = 0;
    if (back_ofs != 0) {
        container = *reinterpret_cast<std::uint32_t*>(link - back_ofs);
    }

    std::uint32_t* child = nullptr;
    if (container != 0 && container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
        child = reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->dataAdrs));
    }

    if (child == nullptr) {
        return 0;
    }

    back_ofs = child[0] & ::kernel::ps2mem::kBackRefOffsetMask;
    container = 0;
    if (back_ofs != 0) {
        container = *reinterpret_cast<std::uint32_t*>(reinterpret_cast<std::uintptr_t>(child) - back_ofs);
    }

    std::uint32_t* record = nullptr;
    if (container != 0 && container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
        std::uintptr_t record_base =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->dataAdrs;
        std::uint32_t index = (child[0] >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        std::uint32_t stride =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->type->recordSize;
        record = reinterpret_cast<std::uint32_t*>(record_base + index * stride);
    }

    reinterpret_cast<std::uint32_t&>(kite->optimize.distance) = child[1];
    if (record == nullptr) {
        return 0;
    }

    back_ofs = record[0] & ::kernel::ps2mem::kBackRefOffsetMask;
    container = 0;
    if (back_ofs != 0) {
        container = *reinterpret_cast<std::uint32_t*>(reinterpret_cast<std::uintptr_t>(record) - back_ofs);
    }

    std::uintptr_t resolved = 0;
    if (container != 0 && container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
        std::uintptr_t record_base =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->dataAdrs;
        std::uint32_t index = (record[0] >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        std::uint32_t stride =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->type->recordSize;
        resolved = record_base + index * stride;
    }

    const ::gamecore::KiteData* const kiteData = reinterpret_cast<const ::gamecore::KiteData*>(record);
    ::AI_SetSurprisedArea(kiteData->surprisedArea, reinterpret_cast<std::int32_t*>(kite->surprisedArea));
    kite->sightRadius = kiteData->sightRadius;
    if (kite->animal.type == ::gamecore::kAnimalKiteSpecial) {
        const float radius = kiteData->layoutRadius;
        float halfHeight = kiteData->layoutHalfHeight;
        alignas(16) float pos[4];
        std::memcpy(pos, kite->homePos, 16);
        ::AI_SetAnimalLayout(radius, halfHeight, &kite->layout810.pos[0], pos);
        halfHeight = halfHeight * 0.5f;
        pos[1] = pos[1] + halfHeight * 0.5f;
        ::gamecore::Kite_SetAnimalLayout(radius, halfHeight, kite->editWorkInitData->groupArea,
                                         &kite->kitePathWork.layout.pos[0], pos);
    }
    if (resolved == 0) {
        return 0;
    }

    ::manager::CharacterClass* obj_work =
        ::manager::GetCharacterClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current)));
    float base_height = ::kernel::ps2mem::ps2ptr<::manager::CharacterClassDef>(obj_work->classDef)->speedRate;
    std::uintptr_t text = ::manager::GetMotionResourceFrames(resolved + offsetof(::manager::MotionKind, resource50));
    float factor = kite->editWorkInitData->landMotTimeScale;
    if (1.0f < factor) {
        factor = 1.0f;
    }
    kite->landMotionTime = (::vu0::ps2_div((static_cast<float>(static_cast<std::int32_t>(text)) *
                                            obj_work->animation.invMotionStretchRatio),
                                           (static_cast<float>(::kernel::ps2mem::ps2ptr<const ::manager::MotionKind>(
                                                                   static_cast<std::uint32_t>(resolved))
                                                                   ->frameRate) *
                                            base_height))) *
                           factor;
    return 1;
}

// Exact port of matchLinkedRecord (RETAIL GAMECORE 0x401AD050), unnamed FUN_401ad050
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019C120 -- compares with AI_GetCurMotionKind, not work +0x1c0
// UPGRADED: mods -- matchLinkedRecord is hookable
//   Resolves the current object's setup chain and returns whether the linked
//   record at +0x10 is the object's current motion kind.
inline std::uint32_t matchLinkedRecord() {
    AOM_MOD_HOOK(matchLinkedRecord);
    std::uintptr_t current = ::kernel::isysGetThisSubThread();
    const ::manager::ScriptClassHeader* const obj_state = reinterpret_cast<const ::manager::ScriptClassHeader*>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current))));

    std::uintptr_t link = obj_state->scriptDataRef;
    std::uint32_t back_ofs = *reinterpret_cast<std::uint32_t*>(link) & ::kernel::ps2mem::kBackRefOffsetMask;
    std::uintptr_t container = 0;
    if (back_ofs != 0) {
        container = *reinterpret_cast<std::uint32_t*>(link - back_ofs);
    }

    std::uint32_t* child = nullptr;
    if (container != 0 && container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
        child = reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->dataAdrs));
    }

    std::uintptr_t record = 0;
    if (child != nullptr) {
        back_ofs = child[0] & ::kernel::ps2mem::kBackRefOffsetMask;
        container = 0;
        if (back_ofs != 0) {
            container = *reinterpret_cast<std::uint32_t*>(reinterpret_cast<std::uintptr_t>(child) - back_ofs);
        }
        if (container != 0 && container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
            std::uintptr_t record_base =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->dataAdrs;
            std::uint32_t index =
                (child[0] >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            std::uint32_t stride =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))
                    ->type->recordSize;
            record = record_base + static_cast<std::uintptr_t>(index) * stride;
        }
    }

    if (record == 0) {
        return 0;
    }

    std::uint32_t word = reinterpret_cast<const ::gamecore::GexData*>(record)->motionKindRef10;
    back_ofs = word & ::kernel::ps2mem::kBackRefOffsetMask;
    container = 0;
    if (back_ofs != 0) {
        container =
            *reinterpret_cast<std::uint32_t*>((record + offsetof(::gamecore::GexData, motionKindRef10)) - back_ofs);
    }

    std::uintptr_t linked = 0;
    if (container != 0 && container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
        std::uintptr_t record_base =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->dataAdrs;
        std::uint32_t index = (word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        std::uint32_t stride =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->type->recordSize;
        linked = record_base + static_cast<std::uintptr_t>(index) * stride;
    }

    std::uintptr_t target = static_cast<std::uint32_t>(::gamecore::AI_GetCurMotionKind(static_cast<int32_t>(current)));
    if (linked == 0 || target == 0 || linked != target) {  // 401ad18c..401ad1a4
        return 0;
    }
    return 1;
}

// Exact port of checkLinkedRecordMismatch (RETAIL GAMECORE 0x401AD1C0), unnamed FUN_401ad1c0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019C290 -- compares with AI_GetCurMotionKind, not work +0x1c0
// UPGRADED: mods -- checkLinkedRecordMismatch is hookable
//   Resolves the current setup chain and returns one unless record +0x14 links
//   exactly to the current object's motion kind.
inline std::uint32_t checkLinkedRecordMismatch() {
    AOM_MOD_HOOK(checkLinkedRecordMismatch);
    std::uintptr_t current = ::kernel::isysGetThisSubThread();
    const ::manager::ScriptClassHeader* const obj_state = reinterpret_cast<const ::manager::ScriptClassHeader*>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current))));

    std::uintptr_t link = obj_state->scriptDataRef;
    std::uint32_t back_ofs = *reinterpret_cast<std::uint32_t*>(link) & ::kernel::ps2mem::kBackRefOffsetMask;
    std::uintptr_t container = 0;
    if (back_ofs != 0) {
        container = *reinterpret_cast<std::uint32_t*>(link - back_ofs);
    }

    std::uint32_t* child = nullptr;
    if (container != 0 && container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
        child = reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->dataAdrs));
    }

    std::uintptr_t record = 0;
    if (child != nullptr) {
        back_ofs = child[0] & ::kernel::ps2mem::kBackRefOffsetMask;
        container = 0;
        if (back_ofs != 0) {
            container = *reinterpret_cast<std::uint32_t*>(reinterpret_cast<std::uintptr_t>(child) - back_ofs);
        }
        if (container != 0 && container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
            std::uintptr_t record_base =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->dataAdrs;
            std::uint32_t index =
                (child[0] >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            std::uint32_t stride =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))
                    ->type->recordSize;
            record = record_base + static_cast<std::uintptr_t>(index) * stride;
        }
    }

    if (record == 0) {
        return 1;
    }

    std::uint32_t word = reinterpret_cast<const ::gamecore::GexData*>(record)->motionKindRef14;
    back_ofs = word & ::kernel::ps2mem::kBackRefOffsetMask;
    container = 0;
    if (back_ofs != 0) {
        container =
            *reinterpret_cast<std::uint32_t*>((record + offsetof(::gamecore::GexData, motionKindRef14)) - back_ofs);
    }

    std::uintptr_t linked = 0;
    if (container != 0 && container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
        std::uintptr_t record_base =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->dataAdrs;
        std::uint32_t index = (word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        std::uint32_t stride =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->type->recordSize;
        linked = record_base + static_cast<std::uintptr_t>(index) * stride;
    }

    const std::uintptr_t kind =
        static_cast<std::uint32_t>(::gamecore::AI_GetCurMotionKind(static_cast<int32_t>(current)));
    if (linked == 0 || linked != kind) {
        return 1;
    }
    return 0;
}

namespace gamecore {
inline int32_t AI_GetCurMotionKind(int32_t objHandle);  // ai/ai_util/damage_checks.h
}

// Exact port of matchDualLinkedRecords (RETAIL GAMECORE 0x401AD328)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4019C3F8 -- the motion kind comes from AI_GetCurMotionKind, not GetCharacterClass + 0x1C0
// UPGRADED: mods -- matchDualLinkedRecords is hookable
//   Resolves two links from the current setup record (+0x4 and +0x8) and
//   returns whether either one matches the current motion kind.
inline std::uint32_t matchDualLinkedRecords() {
    AOM_MOD_HOOK(matchDualLinkedRecords);
    std::uintptr_t current = ::kernel::isysGetThisSubThread();
    const ::manager::ScriptClassHeader* const obj_state = reinterpret_cast<const ::manager::ScriptClassHeader*>(
        ::manager::GetScriptClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(current))));

    std::uintptr_t link = obj_state->scriptDataRef;
    std::uint32_t back_ofs = *reinterpret_cast<std::uint32_t*>(link) & ::kernel::ps2mem::kBackRefOffsetMask;
    std::uintptr_t container = 0;
    if (back_ofs != 0) {
        container = *reinterpret_cast<std::uint32_t*>(link - back_ofs);
    }

    std::uint32_t* child = nullptr;
    if (container != 0 && container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
        child = reinterpret_cast<std::uint32_t*>(static_cast<std::uintptr_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->dataAdrs));
    }

    std::uintptr_t record = 0;
    if (child != nullptr) {
        back_ofs = child[0] & ::kernel::ps2mem::kBackRefOffsetMask;
        container = 0;
        if (back_ofs != 0) {
            container = *reinterpret_cast<std::uint32_t*>(reinterpret_cast<std::uintptr_t>(child) - back_ofs);
        }
        if (container != 0 && container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
            std::uintptr_t record_base =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->dataAdrs;
            std::uint32_t index =
                (child[0] >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            std::uint32_t stride =
                ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))
                    ->type->recordSize;
            record = record_base + static_cast<std::uintptr_t>(index) * stride;
        }
    }

    if (record == 0) {
        return 0;
    }

    std::uint32_t word = reinterpret_cast<const ::gamecore::GexData*>(record)->motionKindRef04;
    back_ofs = word & ::kernel::ps2mem::kBackRefOffsetMask;
    container = 0;
    if (back_ofs != 0) {
        container =
            *reinterpret_cast<std::uint32_t*>((record + offsetof(::gamecore::GexData, motionKindRef04)) - back_ofs);
    }

    std::uintptr_t linked_a = 0;
    if (container != 0 && container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
        std::uintptr_t record_base =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->dataAdrs;
        std::uint32_t index = (word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        std::uint32_t stride =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->type->recordSize;
        linked_a = record_base + static_cast<std::uintptr_t>(index) * stride;
    }

    word = reinterpret_cast<const ::gamecore::GexData*>(record)->motionKindRef08;
    back_ofs = word & ::kernel::ps2mem::kBackRefOffsetMask;
    container = 0;
    if (back_ofs != 0) {
        container =
            *reinterpret_cast<std::uint32_t*>((record + offsetof(::gamecore::GexData, motionKindRef08)) - back_ofs);
    }

    std::uintptr_t linked_b = 0;
    if (container != 0 && container != static_cast<std::uintptr_t>(gamecore::DldSysUndefSymbol)) {
        std::uintptr_t record_base =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->dataAdrs;
        std::uint32_t index = (word >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        std::uint32_t stride =
            ::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(container))->type->recordSize;
        linked_b = record_base + static_cast<std::uintptr_t>(index) * stride;
    }

    std::uintptr_t target = static_cast<std::uint32_t>(::gamecore::AI_GetCurMotionKind(static_cast<int32_t>(current)));
    if (linked_a != 0 && target != 0 && linked_a == target) {
        return 1;
    }
    if (linked_b != 0 && target != 0 && linked_b == target) {
        return 1;
    }
    return 0;
}
