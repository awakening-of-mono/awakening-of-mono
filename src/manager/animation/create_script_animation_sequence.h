#pragma once

#include "../geometry/script_obj_def_struct.h"
#include "script_animation_sequence_rec_struct.h"

namespace manager {
// CreateScriptAnimationObj (0x40283E20) — decl VERBATIM manager/animation/create_script_animation_obj.h
// (the faithful link-closure body; in TU).
int64_t CreateScriptAnimationObj(uint64_t partition, int extraDataSize, uint64_t createParam);
// isysAddGroupWithLinkParam (KERNEL 0x40018AD0) — decl VERBATIM
// ring2_misc:166 (link_bridges.h decl, isys_backend body; in TU).
void isysAddGroupWithLinkParam(int32_t obj, int32_t groupId, int param3, int param4);
}  // namespace manager

// Exact port of CreateScriptAnimationSequence (RETAIL MANAGER 0x4028C340)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40283F88 -- script-anim sequence block offsets
namespace manager {
void* CreateScriptAnimationSequence(std::uint8_t* structPtr) {
    const ScriptAnimationSequenceRec* const seq = reinterpret_cast<const ScriptAnimationSequenceRec*>(structPtr);
    alignas(16) std::uint8_t stage[0xC0] = {};
    ScriptAnimationObjCreateParam* const def = reinterpret_cast<ScriptAnimationObjCreateParam*>(stage);
    std::memset(stage, 0, 0x7C);
    const std::uint32_t animDefSeg = seq->animDefSegElement;
    def->scriptLayout.layout.name = static_cast<std::int32_t>(*::kernel::ps2mem::ps2ptr<std::uint32_t>(animDefSeg));
    def->scriptLayout.layout.nodeCount = 1;
    def->scriptLayout.layout.geometryPointer = static_cast<std::int32_t>(seq->geometryPointer);
    def->scriptLayout.layout.offsetPosPtr = static_cast<std::int32_t>(seq->offsetPosPtr);
    def->scriptLayout.layout.quatPtr = static_cast<std::int32_t>(seq->quatPtr);
    def->scriptLayout.layout.scalePtr = static_cast<std::int32_t>(seq->scalePtr);
    def->scriptLayout.layout.matrixFlags = 7;
    std::uint32_t threadEntry = seq->threadEntry;
    if (threadEntry == 0)
        threadEntry = static_cast<std::uint32_t>(::info()->defaultThreadEntry);
    std::int32_t stackSize = seq->stackSize;
    if (stackSize < 0)
        stackSize = 0x800;
    def->scriptLayout.script.threadEntry = static_cast<std::int32_t>(threadEntry);
    def->scriptLayout.script.argument = 0;
    def->scriptLayout.script.stackSize = stackSize;
    def->scriptLayout.script.priority = static_cast<std::int32_t>(::info()->priority);
    def->scriptLayout.script.parentObj = static_cast<std::int32_t>(seq->parentObj);
    // sw at +0x90: a full word over the byte the readers take.
    *reinterpret_cast<std::uint32_t*>(&def->scriptLayout.script.keepAfterThreadEnd) = 0u;
    def->scriptLayout.script.editWorkDef = 0;
    def->scriptLayout.script.moveCtrlParamRef = 0;
    def->scriptLayout.script.scriptDataRef = 0;
    def->scriptLayout.paramRef = 0;
    def->childGroup = static_cast<std::uint32_t>(::info()->childGroup);
    def->damageRecvGroup = static_cast<std::uint32_t>(::info()->damageRecvGroup);
    def->animDefSegElement = animDefSeg;
    def->playOnCreate = 0u;
    def->cleanupObj = 0u;
    def->useAltPlayMode = 0u;
    // sw at +0xBC: a full word over the byte the readers take.
    *reinterpret_cast<std::uint32_t*>(&def->followCollisionSurface) = seq->followCollisionSurface;

    // Stage-2 copy target: the callee re-reads the descriptor through a
    // 32-bit PS2 handle, so back it with a ps2mem partition.
    static thread_local std::uintptr_t s_descScratch = ::kernel::ps2mem::createPartition(0xC0 + 0x40, 0x40);
    std::uint8_t* desc = reinterpret_cast<std::uint8_t*>(s_descScratch);
    std::memcpy(desc, stage, 0xC0);

    const std::int64_t created = ::manager::CreateScriptAnimationObj(static_cast<std::uint64_t>(seq->partition), 0,
                                                                     static_cast<std::uint64_t>(s_descScratch));
    if (created != 0) {
        const std::int32_t obj = static_cast<std::int32_t>(created);
        ::manager::isysAddGroupWithLinkParam(obj, ::info()->childGroup, 0, 0);
        ::manager::isysAddGroupWithLinkParam(obj, ::info()->activeAnimGroup, 0, 0);
        return reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(obj)));
    }
    return nullptr;
}
}  // namespace manager
