#pragma once

#include <cstddef>
#include <cstdint>
#include "../character/script_class_struct.h"
#include "../motion/anim_obj_def_struct.h"
#include "object_animation_frame_struct.h"

namespace manager {

inline bool IsNonISysObjTypeRes(int32_t type);                            // 0x40288E30
inline int32_t delete_object_animation_camera_region(int32_t targetObj);  // 0x402DC750
inline int64_t FlushLayoutObj(int32_t obj);                               // 0x4026E8C8
inline int DeleteCollMan(int32_t collManPtr);                             // 0x4026B290
inline void DeleteGlobalLight(int32_t lightObjAddr);                      // 0x402754C8
inline void DeleteGameLight(int32_t lightClass);                          // 0x40273ED0
inline void FlushJudgeVolumeClassImmediate(int32_t* classData);           // 0x4026C648
inline void FlushScriptLayoutObjImmediate(int32_t layoutObj);             // 0x4028A628
inline void FlushChildGroupManagerObj(int32_t obj);                       // 0x40269B30
inline void SetGlobalLightAvailable(uint8_t* globalLight, int32_t available);
struct GameLightClass;
inline void SetGameLightAvailable(GameLightClass* gl, uint8_t value);

// Exact port of releaseScriptAnimEntryObjs (RETAIL MANAGER 0x402889A8)
// Name invented: not in the binary
// UPGRADED: mods -- releaseScriptAnimEntryObjs is hookable
// The switch is the jump table at 0x403286F0 (type-24 over 12 entries).
inline void releaseScriptAnimEntryObjs(int32_t obj) {
    AOM_MOD_HOOK(releaseScriptAnimEntryObjs, obj);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t o = static_cast<uint32_t>(obj);
    ::manager::ScriptAnimationClass* const cls = (ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptAnimationObj)
                                                     ? &ps2ptr<::manager::ScriptAnimationObj>(o)->scriptAnimation20
                                                     : ps2ptr<::manager::ScriptAnimationClass>(0u);
    const uint32_t def = static_cast<uint32_t>(cls->animDefClass);
    uint32_t slot = static_cast<uint32_t>(cls->entryObjs);
    int32_t n = static_cast<int32_t>(ps2ptr<::manager::AnimationDefClass>(def)->elementCount) - 1;
    uint32_t elem = ps2ptr<::manager::AnimationDefClass>(def)->elements;
    while (n != -1) {
        if (IsNonISysObjTypeRes(ps2ptr<::manager::AnimationDefElement>(elem)->trackType)) {
            const uint32_t sub = ps2ptr<::manager::ScriptAnimationChildEntry>(slot)->partObj;
            switch (ps2ptr<::manager::AnimationDefElement>(elem)->trackType) {
            case ::manager::kAnimTrackGlobalLightOutRange:
                if (sub != 0)
                    SetGlobalLightAvailable(ps2ptr<uint8_t>(sub), 0);
                break;
            case ::manager::kAnimTrackGameLightFlag2:
            case ::manager::kAnimTrackGameLightFlag1:
            case ::manager::kAnimTrackClipGameLightDirectional:
            case ::manager::kAnimTrackClipGameLightFlag8:
            case ::manager::kAnimTrackClipGameLightFlag10:
                if (sub != 0)
                    SetGameLightAvailable(reinterpret_cast<::manager::GameLightClass*>(ps2ptr<uint8_t>(sub)), 0);
                break;
            default:
                break;
            }
        } else if (ps2ptr<::manager::AnimationDefElement>(elem)->infinitePart != 0) {
            const int32_t type = ps2ptr<::manager::AnimationDefElement>(elem)->trackType;
            if (type < 43 && type >= 39)
                delete_object_animation_camera_region(ps2ptr<::manager::ScriptAnimationChildEntry>(slot)->childObj);
            int32_t* const sub = ps2ptr<int32_t>(slot + offsetof(::manager::ScriptAnimationChildEntry, partObj));
            if (*sub != 0) {
                ::kernel::isysRequestDeleteObj(*sub);
                *sub = 0;
            }
        }
        --n;
        elem += 12u;
        slot += 8u;
    }
}

// Exact port of deleteScriptSegObj (RETAIL MANAGER 0x40288AD0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40280818 -- script-anim class offsets; takes the judge-volume, layout and child-group flushes, and counts the def's live objects down
// UPGRADED: mods -- deleteScriptSegObj is hookable
inline void deleteScriptSegObj(int32_t obj) {
    AOM_MOD_HOOK(deleteScriptSegObj, obj);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t o = static_cast<uint32_t>(obj);
    ::manager::ScriptAnimationClass* const cls0 = (ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptAnimationObj)
                                                      ? &ps2ptr<::manager::ScriptAnimationObj>(o)->scriptAnimation20
                                                      : ps2ptr<::manager::ScriptAnimationClass>(0u);  // s5
    releaseScriptAnimEntryObjs(obj);

    ::manager::ScriptAnimationClass* const cls = (ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptAnimationObj)
                                                     ? &ps2ptr<::manager::ScriptAnimationObj>(o)->scriptAnimation20
                                                     : ps2ptr<::manager::ScriptAnimationClass>(0u);  // s1
    const uint32_t def = static_cast<uint32_t>(cls->animDefClass);
    int32_t count = *ps2ptr<int32_t>(def);
    for (int32_t i = 0; i < count;) {
        const uint32_t at = static_cast<uint32_t>(i) * 8u;
        ++i;
        const int32_t child = *ps2ptr<int32_t>(static_cast<uint32_t>(cls->entryObjs) + at);
        if (child != 0) {
            ::kernel::isysRequestDeleteObj(child);
            FlushLayoutObj(*ps2ptr<int32_t>(static_cast<uint32_t>(cls->entryObjs) + at));
            count = *ps2ptr<int32_t>(def);
        }
    }

    std::int32_t& cloth = cls->clothWork;
    if (cloth != 0) {
        ::kernel::iosFree(ps2ptr<void>(static_cast<uint32_t>(cloth)));
        cloth = 0;
        cls->clothCount = 0;
    }
    const uint32_t jv = cls0->judgeVolume33C.addr;
    if (jv != 0)
        FlushJudgeVolumeClassImmediate(ps2ptr<int32_t>(jv));
    FlushScriptLayoutObjImmediate(obj);
    FlushChildGroupManagerObj(obj);

    uint32_t* const flags =
        &ps2ptr<::manager::ScriptAnimationObjDef>(static_cast<uint32_t>(cls0->animDefSegElement))->segFlags;
    const uint32_t f = *flags;
    if ((f & ::manager::kScriptAnimDefCapMask) != 0)
        *flags = (f & ~(::manager::kScriptAnimDefLiveMask << ::manager::kScriptAnimDefLiveShift)) |
                 ((((f >> ::manager::kScriptAnimDefLiveShift) & ::manager::kScriptAnimDefLiveMask) - 1u) &
                  ::manager::kScriptAnimDefLiveMask)
                     << ::manager::kScriptAnimDefLiveShift;
}

// Exact port of scriptAnimationObjImmediateDelete (RETAIL MANAGER 0x40291CB0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40280978 -- the seg-object delete runs first and now does the flushes
// UPGRADED: mods -- scriptAnimationObjImmediateDelete is hookable
// The immediate-delete function CreateScriptAnimationObj installs; isysRequestDeleteObj runs it. The
// switch is the jump table at 0x40328B20, indexed by type-15 over 21 entries; out-of-range and
// unlisted types only clear the slot.
inline void scriptAnimationObjImmediateDelete(int32_t obj) {
    AOM_MOD_HOOK(scriptAnimationObjImmediateDelete, obj);
    using ::kernel::ps2mem::ps2ptr;
    deleteScriptSegObj(obj);
    const uint32_t o = static_cast<uint32_t>(obj);
    ::manager::ScriptAnimationClass* const cls = (ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptAnimationObj)
                                                     ? &ps2ptr<::manager::ScriptAnimationObj>(o)->scriptAnimation20
                                                     : ps2ptr<::manager::ScriptAnimationClass>(0u);
    const uint32_t def = static_cast<uint32_t>(cls->animDefClass);
    uint32_t slot = static_cast<uint32_t>(cls->entryObjs);
    int32_t n = static_cast<int32_t>(ps2ptr<::manager::AnimationDefClass>(def)->elementCount) - 1;
    uint32_t elem = ps2ptr<::manager::AnimationDefClass>(def)->elements;
    while (n != -1) {
        int32_t* const sub = ps2ptr<int32_t>(slot + offsetof(::manager::ScriptAnimationChildEntry, partObj));
        const int32_t res = *sub;
        if (res != 0) {
            switch (ps2ptr<::manager::AnimationDefElement>(elem)->trackType) {
            case ::manager::kAnimTrackFogAnim:
                DeleteCollMan(res);
                break;
            case ::manager::kAnimTrackGlobalLightOutRange:
                DeleteGlobalLight(res);
                break;
            case ::manager::kAnimTrackGameLightFlag2:
            case ::manager::kAnimTrackGameLightFlag1:
            case ::manager::kAnimTrackClipGameLightDirectional:
            case ::manager::kAnimTrackClipGameLightFlag8:
            case ::manager::kAnimTrackClipGameLightFlag10:
                DeleteGameLight(res);
                break;
            default:
                break;
            }
            *sub = 0;
        }
        --n;
        elem += 12u;
        slot += 8u;
    }
}

}  // namespace manager
