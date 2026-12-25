#pragma once

#include <cstdint>
#include <cmath>
#include <cstdio>

#include "../../kernel/memory/ps2_memory.h"
#include "../../kernel/kernel.h"               // kernel::iosGetScaleMatrixV (float*,const float*) + letter API
#include "../../kernel/math/vu0_intrinsics.h"  // vu0 column-combine for the 4x4 concat
#include "../../kernel/math/ios_math.h"        // kernel::iosGetScaleInverseVector (float*,const float*)
#include "../../manager/geometry/layout_obj_child_links.h"  // manager::SetLayoutObjAccessSwitchThisObjOnly
#include "../../manager/collision/damage_class_struct.h"
#include "../../manager/character/script_class_struct.h"
#include "../../manager/motion/anim_obj_def_struct.h"
// (letter-post API / CheckLetter comes via kernel/kernel.h above)

// Exact port of ResetDamageClass (RETAIL MANAGER 0x402EDE08)
// UPGRADED: mods -- ResetDamageClass is hookable
//   v0 is the -1 loaded for the two -1 stores; no caller reads it.
inline void* ResetDamageClass(void* obj) {
    AOM_MOD_HOOK(ResetDamageClass, obj);
    ::manager::DamageClass* const damage = static_cast<::manager::DamageClass*>(obj);
    damage->lastSheetDamage = 0.0f;
    damage->weaponType = -1;
    damage->damageLock = -1;
    damage->damageLockTime = 0.0f;
    damage->damageType = 0;
    damage->attackParam = 0.0f;
    damage->damageAmount = 0.0f;
    return reinterpret_cast<void*>(static_cast<std::intptr_t>(-1));
}

inline void CheckLetter(void* obj, void (*callback)(void*, void*)) {
    std::uint32_t postAddr = static_cast<::kernel::IsysLetterObj*>(obj)->letterPost;
    ::kernel::LetterPost* post = ::kernel::ps2mem::ps2ptr<::kernel::LetterPost>(static_cast<std::uint32_t>(postAddr));
    ::kernel::open_letter_post(post);

    const std::uintptr_t cbAddr = reinterpret_cast<std::uintptr_t>(callback);
    const bool cbIsPs2Word = cbAddr >= 0x40000000u && cbAddr < 0x40400000u;
    const bool cbIsCheckDamageLetter =
        cbIsPs2Word && ::kernel::name_registry::functionOf(static_cast<std::uint32_t>(cbAddr)) ==
                           ::kernel::name_registry::fn::manager::CheckDamageLetter;
    bool cbSkip = false;
    if (!cbIsCheckDamageLetter && cbIsPs2Word) {
        cbSkip = true;
        ::kernel::name_registry::missingFunction("CheckLetter callback", static_cast<std::uint32_t>(cbAddr));
    }

    ::kernel::Letter* letter;
    while ((letter = ::kernel::get_next_letter_in_post(post)) != nullptr) {
        void* data = reinterpret_cast<void*>(::kernel::get_letter_contents_data(letter));
        if (cbIsCheckDamageLetter) {
            // a0/a1 exactly as the binary passes them; v0 is discarded at 0x4012F46C.
            ::manager::CheckDamageLetter(
                static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(obj))),
                reinterpret_cast<std::int32_t*>(data));
        } else if (!cbSkip) {
            callback(obj, data);
        }
    }
    ::kernel::close_letter_post(post);
}

// ============================================================================
// (8) InitScriptAnimationObjAccessSwitchAllChildOff and its leaf SetFogColAvailableFlag.
// ============================================================================
namespace manager {
void SetFogColAvailableFlag(std::uint8_t* fogCol, std::uint32_t flag);  // 0x4026B618
}  // namespace manager

namespace manager {

// Exact port of InitScriptAnimationObjAccessSwitchAllChildOff (RETAIL MANAGER 0x40288DC0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40280C40 -- script-anim class offsets
// UPGRADED: mods -- InitScriptAnimationObjAccessSwitchAllChildOff is hookable
// The kind table is read through the group pointer loaded at 0x40280CB4 (s3) for the whole loop;
// the count is re-read through a2, which only the two callee paths reload.
inline void InitScriptAnimationObjAccessSwitchAllChildOff(std::int32_t obj) {
    AOM_MOD_HOOK(InitScriptAnimationObjAccessSwitchAllChildOff, obj);
    using ::kernel::ps2mem::ps2ptr;
    const std::uint32_t o = static_cast<std::uint32_t>(obj);
    ::manager::ScriptAnimationClass* const geo = (ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptAnimationObj)
                                                     ? &ps2ptr<::manager::ScriptAnimationObj>(o)->scriptAnimation20
                                                     : ps2ptr<::manager::ScriptAnimationClass>(0u);  // movz v0,s2,v1
    geo->startFrame = -1;
    geo->playMode = 1;  // jal delay slot
    if (::manager::SetLayoutObjAccessSwitchThisObjOnly(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)),
                                                       0) == 0)
        return;
    ::manager::ScriptAnimationClass* const base = (ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptAnimationObj)
                                                      ? &ps2ptr<::manager::ScriptAnimationObj>(o)->scriptAnimation20
                                                      : ps2ptr<::manager::ScriptAnimationClass>(0u);  // s0
    std::uint32_t grp = static_cast<std::uint32_t>(base->animDefClass);                               // a2
    const std::uint32_t grp0 = grp;                                                                   // s3
    if (*ps2ptr<std::int32_t>(grp) <= 0)
        return;             // blez
    std::int32_t i = 0;     // s1
    std::uint32_t off = 0;  // s2
    do {
        const std::uint32_t entry =
            static_cast<std::uint32_t>(i) * static_cast<std::uint32_t>(sizeof(::manager::ScriptAnimationEntry)) +
            static_cast<std::uint32_t>(base->entryObjs);  // a1
        ++i;
        const std::int32_t child = ps2ptr<::manager::ScriptAnimationEntry>(entry)->nodeObj;
        if (child != 0) {
            ::manager::SetLayoutObjAccessSwitchThisObjOnly(
                ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(child)), 0);
            grp = static_cast<std::uint32_t>(base->animDefClass);  // 0x40280CE8
        } else if (*ps2ptr<std::int32_t>(ps2ptr<const ::manager::AnimationDefClass>(grp0)->elements + off) == 0x11) {
            const std::uint32_t leaf = ps2ptr<::manager::ScriptAnimationEntry>(entry)->resource;
            if (leaf != 0) {
                ::manager::SetFogColAvailableFlag(
                    ::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(leaf)), 0);
                grp = static_cast<std::uint32_t>(base->animDefClass);  // 0x40280D18
            }
        }
        off += 0xc;
    } while (i < *ps2ptr<std::int32_t>(grp));
}

}  // namespace manager

namespace {
typedef void (*aom_slws_c40_fn)(std::int32_t);
static aom_slws_c40_fn volatile s_force_emit_un_InitScriptAnimationObjAccessSwitchAllChildOff =
    &::manager::InitScriptAnimationObjAccessSwitchAllChildOff;
}

#include <cstdint>

#include "../../manager/animation/exec_object_animation.h"  // manager::ExecObjectAnimation (4-arg, f13-fixed)

namespace manager {
int32_t PlayScriptAnimationSequence(int32_t animContext, int32_t cleanupObj, int32_t startFrame, int32_t mode);
}  // namespace manager

// Exact port of _SCRStartLWS (RETAIL GAMECORE 0x40142A08)
// RETAIL-UPGRADE: replaces PREVIEW GAMECORE 0x4013CD98 -- script-anim class offsets
// UPGRADED: mods -- _SCRStartLWS is hookable
extern "C" inline void _SCRStartLWS(std::uint64_t handle,  // a0, kept in s1
                                    std::int32_t frame,    // a1 (frame/dur)
                                    std::int32_t mode,     // a2
                                    std::int32_t flags) {  // a3, kept in s0
    AOM_MOD_HOOK(_SCRStartLWS, handle, frame, mode, flags);
    if (handle == 0)
        return;

    const std::int32_t h = static_cast<std::int32_t>(static_cast<std::uint32_t>(handle));

    ::manager::PlayScriptAnimationSequence(h, 0, frame, mode);

    if (flags != 0) {
        ::manager::ScriptAnimationClass* const animClass =
            ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(h)));
        animClass->notifyPtr = flags;
        *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(flags)) = 0;
    }

    void* cam = ::gamecore::get_main_cameraman_camera_obj();

    const float delta = gcGlobal()->gameDelta;
    const float deltaInv = gcGlobal()->gameDeltaInv;

    const std::uint32_t camArg = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cam));
    ::manager::ExecObjectAnimation(static_cast<std::int64_t>(static_cast<std::uint32_t>(handle)), camArg, delta,
                                   deltaInv);
}

// Exact port of _SCRStartLWSIgnorePause (RETAIL GAMECORE 0x40142AA0)
// UPGRADED: mods -- _SCRStartLWSIgnorePause is hookable
// Differs from _SCRStartLWS only in the animation delta field pair (+0x170/+0x174 vs +0x180/+0x184):
// the real-time delta instead of the pause-scaled one.
extern "C" inline void _SCRStartLWSIgnorePause(std::uint64_t handle,  // a0 = s1
                                               std::int32_t frame,    // a1 -> a2
                                               std::int32_t mode,     // a2 -> a3
                                               std::int32_t flags) {  // a3 = s0
    AOM_MOD_HOOK(_SCRStartLWSIgnorePause, handle, frame, mode, flags);
    if (handle == 0)
        return;

    const std::int32_t h = static_cast<std::int32_t>(static_cast<std::uint32_t>(handle));

    ::manager::PlayScriptAnimationSequence(h, 0, frame, mode);

    if (flags != 0) {
        ::manager::ScriptAnimationClass* const animClass =
            ::manager::GetScriptAnimationClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(h)));
        animClass->notifyPtr = flags;
        *::kernel::ps2mem::ps2ptr<std::int32_t>(static_cast<std::uint32_t>(flags)) = 0;
    }

    void* cam = ::gamecore::get_main_cameraman_camera_obj();

    const float delta = gcGlobal()->systemDelta;
    const float deltaInv = gcGlobal()->systemDeltaInv;

    const std::uint32_t camArg = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(cam));
    ::manager::ExecObjectAnimation(static_cast<std::int64_t>(static_cast<std::uint32_t>(handle)), camArg, delta,
                                   deltaInv);
}
