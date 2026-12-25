#pragma once
#include "script_lws_orient_definfo_struct.h"
#include "../motion/anim_obj_def_struct.h"

// SetViewContext — canonical in src/manager/asset/sheet_fs.h

// Forward declaration for tail-call

// Forward declarations for unported KERNEL and MANAGER functions
// isysGroup* use C linkage; others are C++.
extern uint8_t* GetDemoOrientNext(uint8_t* iter);
extern void InitLwsDemoOrient(int group, int node, int field90, int demoObj, int playMode);

extern int32_t GetLwsOrientNodeNum(int32_t orient);
extern void initType17ResourceBindings(uint8_t* createArgs, uint8_t* obj);

// Exact port of scriptLwsOrientDefObjDestructorNop (PREVIEW MANAGER 0x4028B018)
// Name invented: not in the binary
// The type-0x17 object destructor CreateScriptLwsOrientDefObj passes as t0.
inline void scriptLwsOrientDefObjDestructorNop(int32_t) {}

// Exact port of CreateScriptLwsOrientDefObj (PREVIEW MANAGER 0x4028AE00)
// UPGRADED: mods -- CreateScriptLwsOrientDefObj is hookable
//   extent 0x4028AE00..0x4028AE88, 35 instructions, bounded by GetScriptLwsOrientDefinfo at
//   image 0x400DAE90.  Creates a script LWS orient definition object (type 0x17, base 0x80).
//   a0 = partition -> s2, a1 = extraSize -> s0, a2 = defPtr -> s1.
inline int32_t CreateScriptLwsOrientDefObj(int32_t partition, int32_t extraSize, int32_t defPtr) {
    AOM_MOD_HOOK(CreateScriptLwsOrientDefObj, partition, extraSize, defPtr);
    int32_t defInfo = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientDefCreateArgs>(static_cast<uint32_t>(defPtr))->resourceObj);
    int32_t infoPtr = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::AnimObjModule>(static_cast<std::uint32_t>(defInfo))->resource);

    int32_t nodeNum = GetLwsOrientNodeNum(infoPtr);

    int32_t dataSize = extraSize + nodeNum * 12 + 0x33;

    int32_t obj = ::kernel::_isysCreateObj(
        partition, ::kernel::kScriptLwsOrientDefObj, 0x80, dataSize,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::scriptLwsOrientDefObjDestructorNop),
        0x10);

    initType17ResourceBindings(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(defPtr))),
                               reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))));

    return obj;  // 4028ae70 daddu v0,s0,zero
}
