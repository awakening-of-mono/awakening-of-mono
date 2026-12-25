#include "../../debug/debug_hooks_backend.h"
#include "layout_class_struct.h"
// ISys object-creation + work-size helpers —
// Create*Obj (layout/light/geo-disp/fog/anim-def/cloth) + GetCalcNumObjWorkSize.
// Pure body fragment; not standalone.

extern "C" int64_t SearchLayoutObjDefByName(int32_t param1, uint32_t param2);  // 0x4027e4c0
int32_t calculateSkeletonBufferSize(int32_t createParam);

// Exact port of CreateAliasLayoutObj (RETAIL MANAGER 0x40277188)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4026F380 -- retail setup block (the model entry at +0x0C)
// UPGRADED: mods -- CreateAliasLayoutObj is hookable
inline void* CreateAliasLayoutObj(void* partition, int32_t extra, int64_t params, int64_t alias) {
    AOM_MOD_HOOK(CreateAliasLayoutObj, partition, extra, params, alias);
    int32_t clothWorkSize = 0;
    int32_t modelEntry =
        static_cast<int32_t>(reinterpret_cast<::manager::LayoutObjCreateParam*>(params)->clothModel.addr);
    if (modelEntry != 0) {
        int32_t modelData = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutObjSheetRec>(static_cast<std::uint32_t>(modelEntry))->resource);
        int32_t modelRes = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<std::uint32_t>(modelData))->entry);
        clothWorkSize = GetClothWorkSize(::kernel::ps2mem::ps2ptr<const void>(static_cast<uint32_t>(modelRes)));
    }

    void* obj = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::_isysCreateObj(
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(partition)), ::kernel::kLayoutObj, 0x1E0,
        extra + clothWorkSize,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::layoutObjDestructorType10), 0x10))));

    if (obj != nullptr) {
        InitAliasLayoutObj(reinterpret_cast<int64_t>(obj), params, alias);
        ::kernel::isysSetObjImmediateDeleteFunc(
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::layoutObjImmediateDeleteType10))));
    }

    return obj;
}

// Exact port of CreateAliasScriptLayoutObj (RETAIL MANAGER 0x40292850)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028A2C8 -- retail setup block offsets (script sub-block at +0x7C)
// UPGRADED: mods -- CreateAliasScriptLayoutObj is hookable
inline int64_t CreateAliasScriptLayoutObj(int64_t partition, int32_t extra, int64_t params, int64_t alias) {
    AOM_MOD_HOOK(CreateAliasScriptLayoutObj, partition, extra, params, alias);
    uint8_t* layoutDef = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(params));
    int scriptDefAddr = static_cast<int32_t>(params) + 0x7c;
    int layoutWorkSize = GetLayoutObjWorkSize(static_cast<int32_t>(params));
    int scriptWorkSize =
        GetScriptObjWorkSize(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(scriptDefAddr)));

    // Allocate: type 0x0b, base 0x300, dataSize = extra + layoutWorkSize + scriptWorkSize (NO +0x33).
    void* newObj = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::_isysCreateObj(
        static_cast<int32_t>(static_cast<uint32_t>(partition)), ::kernel::kScriptLayoutObj, 0x300,
        extra + layoutWorkSize + scriptWorkSize,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::scriptLayoutObjDestructor), 0x10))));

    if (newObj != nullptr) {
        uint32_t* objWords = static_cast<uint32_t*>(newObj);
        uint32_t* scriptClass = objWords + 8;  // default script class = obj+0x20

        ::kernel::isysInitISYSLetterObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(newObj)));
        // InitAliasLayoutObj(obj, params, alias).
        InitAliasLayoutObj(reinterpret_cast<int64_t>(newObj), params, alias);
        // initScriptObj(obj, params+0x7C, *obj).
        initScriptObj(static_cast<uint8_t*>(newObj),
                      ::kernel::ps2mem::ps2ptr<int>(static_cast<std::uint32_t>(scriptDefAddr)),
                      static_cast<uint32_t>(*objWords));

        // getScriptClass dispatch on the obj type: 0x0b -> obj+0x20 (default), 0x0d ->
        // getScriptClass(0x0d)=obj+0x20, else 0.
        char objType = static_cast<char>(reinterpret_cast<const ::kernel::IsysObj*>(objWords)->type);
        if (objType != 0x0b) {
            if (objType == 0x0d) {
                scriptClass = reinterpret_cast<uint32_t*>(GetScriptAnimationClass(static_cast<uint8_t*>(newObj)));
            } else {
                scriptClass = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(0));
            }
        }
        scriptClass[0xb5] = 0;  // +0x2d4 = 0
        scriptClass[0xb7] = static_cast<uint32_t>(
            reinterpret_cast<::manager::ScriptLayoutObjCreateParam*>(layoutDef)->paramRef);  // +0x2dc

        uint32_t* scriptClassAgain = objWords + 8;
        if (objType != 0x0b) {
            if (objType == 0x0d) {
                scriptClassAgain = reinterpret_cast<uint32_t*>(GetScriptAnimationClass(static_cast<uint8_t*>(newObj)));
            } else {
                scriptClassAgain = ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(0));
            }
        }
        scriptClassAgain[0xb4] = 0;  // +0x2d0 = 0

        InitDamageClass(scriptClass + 0x8c);  // +0x230
        ::kernel::isysSetObjImmediateDeleteFunc(
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(newObj)),
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::scriptLayoutObjImmediateDelete))));
    }

    return reinterpret_cast<int64_t>(newObj);
}

int32_t initLayoutObj(int32_t word0, int32_t partition, int32_t defRefs, const uint32_t* layoutDef);
int32_t initLayoutObjVU0Secure(int32_t word0, int32_t partition, int32_t defRefs, const uint32_t* layoutDef);
inline int initLayoutObjCore(int32_t objAddr, int32_t paramsAddr);

// Exact port of CreateClothChildLayoutObj (RETAIL MANAGER 0x402BFA58)
// UPGRADED: mods -- CreateClothChildLayoutObj is hookable
inline void CreateClothChildLayoutObj(int32_t layoutObj, int32_t modelData, int32_t mode) {
    AOM_MOD_HOOK(CreateClothChildLayoutObj, layoutObj, modelData, mode);
    ::manager::LayoutClass* const layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutObj)))));  // 402bfa88

    int32_t entry = static_cast<int32_t>(layoutClass->clothDefs.addr);  // 402bfa94
    if (entry == 0)
        return;  // 402bfa98

    // 402bfaa0-402bfac8.  The `lhu` at 402bfaac is the bltz delay slot, so it runs either way and
    // the first tag it reads is what the loop head below consumes on the first pass.
    uint16_t tagRaw = static_cast<uint16_t>(
        ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(entry))->chainType);  // 402bfaac
    int32_t count = 0;                                                                                 // s7
    if (::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(entry))->chainType >=
        0) {                   // 402bfaa0/a8
        int32_t scan = entry;  // v1, 402bfa9c
        do {
            scan += 0x34;  // 402bfab0
            ++count;       // 402bfac8, delay slot
        } while (::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(scan))->chainType >=
                 0);  // 402bfab4/c4
    }
    if (count <= 0)
        return;  // 402bfad4

    // 402bfad8, the blez delay slot: the parallel per-entry array, one indirection off +0x178.
    int32_t parent = static_cast<int32_t>(layoutClass->clothWork->chains.addr);  // s5, 402bfacc

    for (int32_t index = 0;;) {                            // s8
        const int32_t tag = static_cast<int16_t>(tagRaw);  // 402bfae0/ec + af4
        if (tag == 1) {                                    // 402bfaf8
            uint32_t layoutDef[15] = {0};                  // 402bfb04-402bfb38
            layoutDef[7] = static_cast<uint32_t>(tag);     // 402bfb00

            const int32_t name = ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(entry))
                                     ->childName;  // 402bfb40
            uint32_t* const defRefs =
                reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(SearchLayoutObjDefByName(
                    static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                        &::kernel::ps2mem::ps2ptr<::manager::LayoutObjSheetRec>(static_cast<uint32_t>(modelData))
                             ->clothChildDefsRef)),  // 402bfb44/48, a0
                    static_cast<uint32_t>(name)))));
            if (defRefs != nullptr) {  // 402bfb50
                const int32_t total = ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(entry))
                                          ->nodeCount;  // 402bfb58
                const int32_t refs = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(defRefs)));
                if (mode != 0) {                           // 402bfb5c
                    int32_t remaining = total - 2;         // 402bfb64
                    if (remaining != -1) {                 // 402bfb6c
                        const int32_t group = parent + 8;  // 402bfb78, s1
                        do {
                            const int32_t child = ::manager::initLayoutObjVU0Secure(
                                ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(entry))
                                    ->childName,                  // 402bfb80 / 402bfbb4
                                ::kernel::rootPtn,                // 402bfb94, rootPtn
                                refs, layoutDef);                 // 402bfb90
                            --remaining;                          // 402bfb9c
                            ::kernel::isysAddGroupWithLinkParam(  // 402bfba8
                                child, group, 0, 0);
                        } while (remaining != -1);  // 402bfbb0
                    }
                } else {
                    int32_t remaining = (total - 1) - 1;   // 402bfb60 + 402bfbc0
                    if (remaining != -1) {                 // 402bfbc8
                        const int32_t group = parent + 8;  // 402bfbd4, s1
                        do {
                            const int32_t child = ::manager::initLayoutObj(
                                ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(entry))
                                    ->childName,                  // 402bfbdc / 402bfc0c
                                ::kernel::rootPtn,                // 402bfbec, rootPtn
                                refs, layoutDef);                 // 402bfbe8
                            --remaining;                          // 402bfbf4
                            ::kernel::isysAddGroupWithLinkParam(  // 402bfc00
                                child, group, 0, 0);
                        } while (remaining != -1);  // 402bfc08
                    }
                }
            }
        }

        ++index;         // 402bfafc/b70/bbc/bcc/c10 — once on every path
        entry += 0x34;   // 402bfc14
        parent += 0x90;  // 402bfc20 is a NON-likely delay slot: it runs taken or not
        if (index >= count)
            return;  // 402bfc18/1c
        tagRaw = static_cast<uint16_t>(
            ::kernel::ps2mem::ps2ptr<::manager::ClothChainDef>(static_cast<uint32_t>(entry))->chainType);  // 402bfae8
    }
}

// Exact port of CreateLayoutObjVU0Secure (RETAIL MANAGER 0x40276CD8)
// UPGRADED: mods -- CreateLayoutObjVU0Secure is hookable
inline int32_t CreateLayoutObjVU0Secure(int32_t objGroup, int32_t extraSize, int32_t params) {
    AOM_MOD_HOOK(CreateLayoutObjVU0Secure, objGroup, extraSize, params);
    int32_t clothSize = 0;  // s0 = 0 @0x40276CE0
    const int32_t modelData = static_cast<int32_t>(
        ::kernel::ps2mem::ps2ptr<::manager::LayoutObjCreateParam>(static_cast<std::uint32_t>(params))
            ->clothModel.addr);  // lw v0,12(s1)
    if (modelData != 0) {        // beq @0x40276D00
        const int32_t defs = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutObjSheetRec>(static_cast<std::uint32_t>(modelData))
                ->resource);                                                // lw v0,8(v0)
        clothSize = GetClothWorkSize(::kernel::ps2mem::ps2ptr<const void>(  // jal @0x40276D0C,
            static_cast<uint32_t>(                                          //   a0 = lw 32(v0) in the delay slot
                static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<std::uint32_t>(defs))->entry))));
    }
    const int32_t skelSize =  // jal @0x40276D18
        calculateSkeletonBufferSize(params);
    // addu v0,s0,v0 @0x40276D24 then addu a3,s2,v0 @0x40276D2C.
    const int32_t totalExtra = extraSize + (clothSize + skelSize);

    // RETAIL forms the same two thunks here as in CreateAliasLayoutObj, whose PREVIEW twins these are.
    const int32_t obj = ::kernel::_isysCreateObj(objGroup, ::kernel::kLayoutObj, 480, totalExtra,
                                                 static_cast<int32_t>(::kernel::name_registry::handleOf(
                                                     ::kernel::name_registry::fn::manager::layoutObjDestructorType10)),
                                                 16);  // jal @0x40276D3C, t1 = 16
    if (obj == 0)
        return 0;  // beql s0,zero @0x40276D48

    alignas(16) uint8_t vu0Work[1024];              // sp+0..1023 (frame 1072,
                                                    //   s0..s3/ra at sp+1024..)
    ::kernel::iosPushVu0RegistersToWork(vu0Work);   // jal @0x40276D50
    initLayoutObjCore(obj, params);                 // jal @0x40276D5C
    ::kernel::iosPopVu0RegistersFromWork(vu0Work);  // jal @0x40276D64
    CreateClothChildLayoutObj(obj,                  // jal @0x40276D74, a2 = 1
                              static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::manager::LayoutObjCreateParam>(
                                                       static_cast<std::uint32_t>(params))
                                                       ->clothModel.addr),
                              1);

    // lbu v0,8(s0) / addiu v0,v0,-9 / sltiu v1,v0,14 (UNSIGNED) -> jump table
    // 0x403279F0 (sect10 base 0x40323800 + 0x41F0), 14 entries.  Two arms (17 and 19) jump
    // PAST the shared `lw v0,324(v0)` at 0x40276DF4 because they already did that load.
    const uint8_t objType = ::kernel::ps2mem::ps2ptr<const ::kernel::IsysObj>(static_cast<uint32_t>(obj))->type;
    int32_t callback;
    if (objType == ::kernel::kSCameraObj) {  // table -> 0x40276DC0
        ::manager::CameraObj* const camObj =
            dynamic_cast_to_camera_obj(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        callback = static_cast<int32_t>(  // lw v0,324(v0) @0x40276DD4
            ::manager::get_camera_obj_layout_class(camObj)->dispBlock.addr);
    } else if (objType == ::kernel::kLightObj) {  // table -> 0x40276DD8
        callback = static_cast<int32_t>(GetLightClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)))
                                            ->dispBlock.addr);  // lw v0,324(v0) @0x40276DE4
    } else {
        uint8_t* const objp = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj));
        uint8_t* base;
        switch (objType) {
        case ::kernel::kLayoutObj:
            base = objp + 0x20;
            break;  // 0x40276DA8
        case ::kernel::kScriptLayoutObj:
            base = reinterpret_cast<uint8_t*>(&GetScriptLayoutClass(objp)->layout70);
            break;                      // 0x40276DB0
        case ::kernel::kScriptCharObj:  // 0x40276DE8
        case ::kernel::kScriptAnimationObj:
        case ::kernel::kScriptLwsOrientObj:
            base = objp + 0x90;
            break;
        default:
            base = nullptr;
            break;  // 0x40276DF0, and the
        }  //   sltiu out-of-range arm
        // lw v0,324(v0) @0x40276DF4 — with base 0 this reads PS2 low RAM, which is zero.
        callback = static_cast<int32_t>(
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<uintptr_t>(base))->dispBlock.addr);
    }

    if (callback != 0) {  // beq v0,zero @0x40276DF8
        ::kernel::isysAddGroupWithLinkParam(
            obj,  // jal @0x40276E14
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(::manager::GetLayoutDispObjGroup())), 0,
            0);  // jal @0x40276E00, no args
    }
    ::kernel::isysAddGroupWithLinkParam(
        obj,  // jal @0x40276E30
        static_cast<int32_t>(reinterpret_cast<uintptr_t>(::manager::GetLayoutObjGroup())), 0,
        0);  // jal @0x40276E1C, no args
    ::kernel::isysSetObjImmediateDeleteFunc(
        obj,  // jal @0x40276E40
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::layoutObjImmediateDeleteType10))));
    return obj;  // daddu v0,s0 @0x40276E48
}

// Exact port of CreateLightObj (RETAIL MANAGER 0x4027EBF8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40276888 -- retail light setup block (tail at +0x7C, vectors at +0x80/+0x90)
// UPGRADED: mods -- CreateLightObj is hookable
inline int64_t CreateLightObj(int64_t partition, int32_t extra, int64_t params) {
    AOM_MOD_HOOK(CreateLightObj, partition, extra, params);
    const uint8_t* src = ::kernel::ps2mem::ps2ptr<const uint8_t>(static_cast<uint32_t>(params));

    const int32_t layoutWorkSize = GetLayoutObjWorkSize(static_cast<int32_t>(params));

    void* obj = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::_isysCreateObj(
        static_cast<int32_t>(static_cast<uint32_t>(partition)), ::kernel::kLightObj, 0x220, extra + layoutWorkSize,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::lightObjDestructor), 0x10))));

    if (obj != nullptr) {
        InitLayoutObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)), static_cast<int32_t>(params));

        uint8_t* lightClass = reinterpret_cast<uint8_t*>(obj) + 0x20;
        if ((*(reinterpret_cast<const uint8_t*>(obj) + 8) ^ ::kernel::kLightObj) != 0)
            lightClass = nullptr;

        const LightObjCreateParam* const setup = reinterpret_cast<const LightObjCreateParam*>(src);
        LightObjParams* const lp = reinterpret_cast<LightObjParams*>(lightClass + sizeof(LayoutClass));
        lp->unused_00 = setup->unused_7C;
        std::memcpy(lp->unused_10, setup->unused_80, 16);
        std::memcpy(lp->unused_20, setup->unused_90, 16);
        lp->unused_30 = setup->unused_A0;
        lp->unused_34 = setup->unused_A4;
    }

    return static_cast<int64_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj)));
}

int32_t SetDemoMotionOrientInfo(int32_t* out, int32_t geoHandle, const int32_t* geoData);
void InitLwsDemoOrient(int group, int node, int field90, int demoObj, int playMode);
extern int DldSysUndefSymbol;

// Exact port of InitLwsDemoOrientManagerObj (RETAIL MANAGER 0x4027F2E0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40276F10 -- passes the play mode (5 before a -2 entry, else 4)
// UPGRADED: mods -- InitLwsDemoOrientManagerObj is hookable
inline void InitLwsDemoOrientManagerObj(void* managerObj, void* scriptDef) {
    AOM_MOD_HOOK(InitLwsDemoOrientManagerObj, managerObj, scriptDef);
    uint8_t* obj = static_cast<uint8_t*>(managerObj);
    uint8_t* ctx = static_cast<uint8_t*>(scriptDef);
    ::manager::LwsDemoOrientManagerObj* const mgr = reinterpret_cast<::manager::LwsDemoOrientManagerObj*>(obj);

    // 0x400c6f44: initScriptObj(obj, params, *(obj+0x00))
    initScriptObj(obj, reinterpret_cast<int*>(ctx), static_cast<uint32_t>(*reinterpret_cast<int32_t*>(obj)));

    // 0x400c6f50/0x400c6f58: a1 = *(params+0x24), a2 = *(params+0x28)
    const int32_t geoHandle = reinterpret_cast<::manager::LwsDemoOrientManagerCreateParam*>(ctx)->geoHandle;
    const int32_t geoDataPtr = reinterpret_cast<::manager::LwsDemoOrientManagerCreateParam*>(ctx)->geoData;

    const int32_t motion =
        SetDemoMotionOrientInfo(reinterpret_cast<int32_t*>(mgr->origin), geoHandle,
                                ::kernel::ps2mem::ps2ptr<const int32_t>(static_cast<uint32_t>(geoDataPtr)));

    // 0x400c6f5c: *(obj+0xB0) = 0
    mgr->cutFinishFlag = 0;

    // 0x400c6f6c/0x400c6f70: lq/sq — 16 bytes from *(params+0x28) into obj+0x90
    std::memcpy(mgr->origin, ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(geoDataPtr)), 16);

    // 0x400c6f78: *(obj+0xB4) = 0   (delay slot of the isysInitGroup call, so it lands first)
    mgr->elapsedTime = 0;

    // 0x400c6f74: isysInitGroup(obj+0xB8)
    isysInitGroup(mgr->groupB8);

    // Tail call, with no test of the SetDemoMotionOrientInfo result.
    const uint32_t curEntry = mgr->currentEntry;
    const float entryTime = ::kernel::ps2mem::ps2ptr<::manager::DemoMotionOrient>(curEntry)->duration;
    InitLwsDemoOrient(static_cast<int>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(mgr->groupB8))), motion,
                      static_cast<int>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(mgr->origin))),
                      static_cast<int>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj))),
                      entryTime < -2.0f ? 5 : 4);
}

// Exact port of CreateLwsDemoOrientManagerObj (PREVIEW MANAGER 0x40276FB8):
// UPGRADED: mods -- CreateLwsDemoOrientManagerObj is hookable
inline int32_t CreateLwsDemoOrientManagerObj(int32_t partition, int32_t extra, int32_t params) {
    AOM_MOD_HOOK(CreateLwsDemoOrientManagerObj, partition, extra, params);
    int scriptWork = GetScriptObjWorkSize(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(params)));
    // 0x400c6fe4 + 0x400c6fec: a3 = extra + scriptWork + 0x33
    int dataSize = extra + scriptWork + 0x33;

    // 0x400c6ffc: _isysCreateObj(partition, 0x1d, 0xc0, dataSize, 0x40277100, 0x10)
    void* obj = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::_isysCreateObj(
        static_cast<int32_t>(static_cast<uint32_t>(partition)), ::kernel::kLwsDemoOrientManagerObj, 0xc0, dataSize,
        ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::lwsDemoOrientMgrDestructor), 0x10))));

    // 0x400c7008: if (obj != 0)
    if (obj != nullptr) {
        // 0x400c7010: isysInitISYSLetterObj(obj) -> *(obj+0x1c) = create_letter_post()
        ::kernel::isysInitISYSLetterObj(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)));

        // 0x400c701c: InitLwsDemoOrientManagerObj(obj, params)   [a0 = s0, a1 = s2]
        InitLwsDemoOrientManagerObj(obj,
                                    reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(params))));

        // 0x400c702c: isysSetObjImmediateDeleteFunc(obj, 0x40277070)
        ::kernel::isysSetObjImmediateDeleteFunc(
            static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
            ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
                ::kernel::name_registry::fn::manager::lwsDemoOrientMgrImmediateDelete))));
    }

    // 0x400c7034: return obj
    return static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj)));
}

// Exact port of CreateFogColMan (PREVIEW MANAGER 0x4026B378):
// UPGRADED: mods -- CreateFogColMan is hookable
//   Creates 128 fog color manager objects via KERNEL _isysCreateObj.
//   Type 0x18, base size 0xB0, extra 0xB0. Zeros 0x90 bytes at +0x20.
//   Sets index at +0x6C (obj+0x20+0x4C) as short. Registers via isysAddGroupWithLinkParam.
inline void CreateFogColMan(int64_t partition) {
    AOM_MOD_HOOK(CreateFogColMan, partition);
    for (int i = 0; i < 0x80; i++) {
        void* obj = reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(::kernel::_isysCreateObj(
            static_cast<int32_t>(partition), ::kernel::kFogColObj, 0xb0, 0xb0,
            ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::geoDispObjNopDestructor2), 0x10))));
        if (obj != nullptr) {
            const uint32_t o = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(obj));
            const bool isFogCol = ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kFogColObj;
            ::manager::FogColClass* const fogCol = isFogCol
                                                       ? &::kernel::ps2mem::ps2ptr<::manager::FogColObj>(o)->fogCol20
                                                       : ::kernel::ps2mem::ps2ptr<::manager::FogColClass>(0u);
            if (isFogCol) {
                std::memset(fogCol, 0, sizeof(::manager::FogColClass));
            }
            fogCol->poolIndex = static_cast<int16_t>(i);
            // 0x400BB408 a1 = s6 + 0x98, s6 = sect13 0x4031B200 + 0x16B0: the pool group
            // AddCollMan walks, not the bare addend 0x1748.
            isysAddGroupWithLinkParam(static_cast<int32_t>(reinterpret_cast<uintptr_t>(obj)),
                                      static_cast<int32_t>(cell::manager::fogColGroupPool), 0, 0);
        }
    }
}
