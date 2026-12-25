#pragma once
#include "../../kernel/math/ios_math_constants.h"
#include "../character/character_class_struct.h"
#include "../geometry/layout_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../character/script_class_struct.h"
#include "../geometry/script_obj_def_struct.h"
#include "../nico/script_lws_orient_definfo_struct.h"
#include "../motion/motion_kind_struct.h"

// Forward declarations and implementation for InitLwsOrientObj and its unnamed helper

inline void geometryUpdateDispatcher(void* objS2, void* lwsObj, void* kf, void* cameraObj, void* s8loop, void* s2loop,
                                     void* decodeRef, void* lwsDef, float frame, float invFrame);

namespace {
/// Exact port of lwsOrientProcessFrameData (RETAIL MANAGER 0x402813D8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40278FB8 -- packed reference at def+0xC8, sub-object handle stored
static void lwsOrientProcessFrameData(uint8_t* basePtr,       // a0 -> s3
                                      uint8_t* definfoRaw,    // a1 -> s7
                                      uint8_t* classBaseRaw,  // a2 -> s8
                                      uint8_t*,               // a3: overwritten at 0x402813E8 before any read
                                      ::manager::ScriptLwsOrientDefinfo* animClass,  // t0 -> s2 (read once)
                                      uint8_t* definfo2Raw, ::manager::CharacterClass* workBase,  // t2 -> s1
                                      int32_t nodeCount                                           // t3 -> sp+0xE0
) {
    ::manager::LwsOrientDef* const definfo = reinterpret_cast<::manager::LwsOrientDef*>(definfoRaw);
    ::manager::LayoutObjCreateParam* const definfo2 = reinterpret_cast<::manager::LayoutObjCreateParam*>(definfo2Raw);
    ::manager::ScriptLwsOriClass* const classBase = reinterpret_cast<::manager::ScriptLwsOriClass*>(classBaseRaw);
    using ::kernel::ps2mem::ps2ptr;

    constexpr uint32_t kRootPtn = ::kernel::rootPtn;

    // initLayoutObj a0 name constants (MANAGER .rodata).
    constexpr uint32_t kNameSubobj = cell::manager::lwsOriSubobjName;                  // "lwsori_subobj"
    constexpr uint32_t kNameSprit = cell::manager::lwsOriSubobjSpritName;              // "lwsori_subobj_sprit"
    constexpr uint32_t kNameDamage = cell::manager::lwsOriSubobjDamageName;            // "lwsori_subobj_damage"
    constexpr uint32_t kNameDamBox = cell::manager::lwsOriSubobjDamBoxName;            // "lwsori_subobj_dam_box"
    constexpr uint32_t kNameDamCylinder = cell::manager::lwsOriSubobjDamCylinderName;  // "lwsori_subobj_dam_cylinder"
    constexpr uint32_t kNameLwsTrigger = cell::manager::lwsOriSubobjLwsTriggerName;    // "lwsori_subobj_lws_trigger"
    constexpr uint32_t kNameLight = cell::manager::lwsOriSubobjLightName;              // "lwsori_subobj_light"
    constexpr uint32_t kNameEffect = cell::manager::lwsOriSubobjEffectName;            // "lwsori_subobj_effect"
    constexpr uint32_t kNameSe = cell::manager::lwsOriSubobjSeName;                    // "lwsori_subobj_se"
    constexpr uint32_t kNameWindPartCam = cell::manager::lwsOriSubobjWindPartCamName;  // "lwsori_subobj_wind/part/cam"

    // The 320-byte frame lives in the low-4GB arena: `sw sp,192(sp)` stores sp as a 4-byte word,
    // and geometryUpdateDispatcher gets frame slots the same way.
    static thread_local const std::uintptr_t s_sp = ::kernel::ps2mem::createPartition(320, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_sp);
    std::uint8_t* const animFrame = sp + 0x40;
    int32_t* const layoutInitParams = reinterpret_cast<int32_t*>(sp + 0xa0);
    int32_t& savedNodeCount = *reinterpret_cast<int32_t*>(sp + 0xe0);
    uint32_t& savedLwsDef = *reinterpret_cast<uint32_t*>(sp + 0xe4);
    uint32_t& savedAnimRes = *reinterpret_cast<uint32_t*>(sp + 0xe8);
    const int32_t baseW = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(basePtr)));

    savedNodeCount = nodeCount;
    ::manager::SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(sp), baseW, 0,
                                              const_cast<float*>(::IdentityQuaternion),
                                              const_cast<float*>(::ZeroPoint));

    const uint32_t lwsDef = static_cast<uint32_t>(definfo->chara.initialMotion);
    savedLwsDef = lwsDef;
    uint8_t* const animRes = reinterpret_cast<uint8_t*>(::manager::getAnimObjResource(
        reinterpret_cast<uint32_t*>(ps2ptr<uint8_t>(lwsDef + offsetof(::manager::MotionKind, ref50)))));
    savedAnimRes = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(animRes));
    ::manager::LayoutClass* const s6 = ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(baseW)));

    layoutInitParams[7] = 1;
    layoutInitParams[9] = definfo2->ownerObj;
    layoutInitParams[13] = 2;
    layoutInitParams[0] = 0;
    layoutInitParams[1] = 0;
    layoutInitParams[2] = 0;
    layoutInitParams[3] = 0;
    layoutInitParams[8] = static_cast<int32_t>(static_cast<uint32_t>(s_sp));
    layoutInitParams[4] = 0;
    layoutInitParams[5] = 0;
    layoutInitParams[6] = 0;
    layoutInitParams[10] = 0;
    layoutInitParams[11] = 0;
    layoutInitParams[12] = 0;
    layoutInitParams[14] = 0;

    // +0x134 of the layout class is a POINTER field; the quad is read through it.
    std::memcpy(ps2ptr<::manager::ScriptLwsOrientDefinfo>(static_cast<uint32_t>(classBase->definfo))->rootPosition,
                ps2ptr<uint8_t>(s6->posPtr.addr), 16);
    std::memcpy(ps2ptr<::manager::ScriptLwsOrientDefinfo>(static_cast<uint32_t>(classBase->definfo))->rootQuaternion,
                workBase->rootQuaternion, 16);

    ::manager::ScriptLwsOriOptionNode* optionNode = ps2ptr<::manager::ScriptLwsOriOptionNode>(animClass->optionNodes);
    if (savedNodeCount <= 0) {
        return;
    }
    ::manager::ScriptLwsOriNodeTrs* nodeTrs =
        ps2ptr<::manager::ScriptLwsOriNodeTrs>(static_cast<uint32_t>(classBase->nodeTrsArray));
    uint8_t* const s4 = animFrame;
    const int32_t s4W = static_cast<int32_t>(static_cast<uint32_t>(s_sp + 64));

    for (int32_t i = 0; i < savedNodeCount; ++i, ++nodeTrs, ++optionNode) {
        nodeTrs->nonIsysObj = 0;
        uint8_t* const s2 =
            ps2ptr<uint8_t>(ps2ptr<::manager::AnimObjResource>(savedAnimRes)->nodeRecs + static_cast<uint32_t>(i) * 12);
        uint8_t* const frameRes =
            reinterpret_cast<uint8_t*>(::manager::getAnimObjResource(reinterpret_cast<uint32_t*>(ps2ptr<uint8_t>(
                static_cast<uint32_t>(definfo->chara.initialMotion) + offsetof(::manager::MotionKind, ref50)))));
        ::manager::GetObjectAnimationFloatFrame(0.0f, 0.0f, reinterpret_cast<::manager::ObjectAnimationFrame*>(s4),
                                                reinterpret_cast<const ::manager::AnimObjResource*>(ps2ptr<short>(
                                                    static_cast<uint32_t>(reinterpret_cast<uintptr_t>(frameRes)))),
                                                i);

        const int32_t frameType =
            static_cast<int32_t>(reinterpret_cast<const ::manager::AnimObjResourceNode*>(s2)->nodeType);
        optionNode->type = frameType;

        auto createGated = [&](uint32_t name) {
            if (optionNode->resource != 0) {
                nodeTrs->object = ::manager::initLayoutObj(static_cast<int32_t>(name), static_cast<int32_t>(kRootPtn),
                                                           0, reinterpret_cast<const uint32_t*>(layoutInitParams));
            }
        };
        // Jump table 0x403282A0 (48 entries), mapped from its R_MIPS_32 relocations.
        switch (frameType) {
        case ::manager::kAnimTrackLayoutObj:
        case ::manager::kAnimTrackLayoutObjDissolve: {
            const int32_t res = static_cast<int32_t>(optionNode->resource);
            if (res == 0) {
                break;
            }
            const int32_t child =
                ::manager::initLayoutObj(static_cast<int32_t>(kNameSubobj), static_cast<int32_t>(kRootPtn), res,
                                         reinterpret_cast<const uint32_t*>(layoutInitParams));
            nodeTrs->object = child;
            ::manager::LayoutClass* const cls =
                ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(child)));
            ::manager::updateLayoutGeo(cls, baseW, 0, s4, 0.0f);
            break;
        }
        case ::manager::kAnimTrackSubobjSprit:
            nodeTrs->object = ::manager::initLayoutObj(static_cast<int32_t>(kNameSprit), static_cast<int32_t>(kRootPtn),
                                                       0, reinterpret_cast<const uint32_t*>(layoutInitParams));
            break;
        case ::manager::kAnimTrackDamage:
            createGated(kNameDamage);
            break;
        case ::manager::kAnimTrackDamageBox:
            createGated(kNameDamBox);
            break;
        case ::manager::kAnimTrackDamageCylinder:
            createGated(kNameDamCylinder);
            break;
        case ::manager::kAnimTrackLwsTrigger: {
            if (optionNode->resource == 0) {
                break;
            }
            const int32_t child =
                ::manager::initLayoutObj(static_cast<int32_t>(kNameLwsTrigger), static_cast<int32_t>(kRootPtn), 0,
                                         reinterpret_cast<const uint32_t*>(layoutInitParams));
            nodeTrs->object = child;
            ::manager::LayoutClass* const cls =
                ::manager::GetLayoutClass(ps2ptr<uint8_t>(static_cast<uint32_t>(child)));
            std::memcpy(cls->scale, s6->scale, 16);
            break;
        }
        case ::manager::kAnimTrackLight:
            createGated(kNameLight);
            break;
        case ::manager::kAnimTrackEffectParticle:
            createGated(kNameEffect);
            break;
        case ::manager::kAnimTrackEffectSe:
            createGated(kNameSe);
            break;
        case ::manager::kAnimTrackParticle:
        case ::manager::kAnimTrackWind:
        case ::manager::kAnimTrackCameraVibration:
        case ::manager::kAnimTrackCameraRegionSphere:
        case ::manager::kAnimTrackCameraRegionBox:
        case ::manager::kAnimTrackCameraRegionCylinder:
        case ::manager::kAnimTrackCameraRegionEllipsoid:
        case ::manager::kAnimTrackParticleDissolve:
        case ::manager::kAnimTrackWindVolumeShape:
        case ::manager::kAnimTrackWindBox: {
            if (optionNode->resource == 0) {
                break;
            }
            const int32_t child =
                ::manager::initLayoutObj(static_cast<int32_t>(kNameWindPartCam), static_cast<int32_t>(kRootPtn), 0,
                                         reinterpret_cast<const uint32_t*>(layoutInitParams));
            nodeTrs->object = child;
            if (optionNode->persistent != 0) {
                nodeTrs->nonIsysObj = ::manager::StartAnimationSubObjInfinitePart(
                    0, child, 0, baseW, 0, optionNode->type, s4W, static_cast<int32_t>(optionNode->resource));
            }
            break;
        }
        case ::manager::kAnimTrackGameLightFlag2:
        case ::manager::kAnimTrackGameLightFlag1:
        case ::manager::kAnimTrackClipGameLightDirectional:
        case ::manager::kAnimTrackClipGameLightFlag8:
        case ::manager::kAnimTrackClipGameLightFlag10: {
            // a2 = *(s1+8) is staged too, but AddGaLightMan reads only a0/a1.
            const int32_t light = ::manager::AddGaLightMan(
                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(s2))), s4W);
            nodeTrs->nonIsysObj = light;
            if (s6->hasGeometryPointer != 0 && light != 0) {
                ::manager::ForceGameLightFlagEnvelope(ps2ptr<uint8_t>(static_cast<uint32_t>(light)));
            }
            break;
        }
        default:
            break;
        }

        const uint32_t child = static_cast<uint32_t>(nodeTrs->object);
        if (child == 0) {
            continue;
        }

        uint8_t* const link = ps2ptr<uint8_t>(savedLwsDef + offsetof(::manager::MotionKind, refC8));
        const uint32_t packedRef = *reinterpret_cast<uint32_t*>(link + 0);
        const uint32_t backOfs = packedRef & ::kernel::ps2mem::kBackRefOffsetMask;
        uint32_t container = 0;
        if (backOfs != 0) {
            container = *reinterpret_cast<uint32_t*>(link - backOfs);
        }
        uint8_t* decodeRef = nullptr;
        if (container != 0 && container != static_cast<uint32_t>(::gamecore::DldSysUndefSymbol)) {
            const uint32_t index =
                (packedRef >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
            const uint32_t sub = ps2ptr<::kernel::SheetHeader>(container)->type.addr;
            const uint32_t base = ps2ptr<::kernel::SheetHeader>(container)->dataAdrs;
            const uint32_t stride = ps2ptr<::kernel::SheetType>(sub)->recordSize;
            decodeRef = ps2ptr<uint8_t>(base + index * stride);
        }

        geometryUpdateDispatcher(ps2ptr<uint8_t>(child), basePtr, s4, nullptr, optionNode, nodeTrs, decodeRef,
                                 ps2ptr<uint8_t>(static_cast<uint32_t>(classBase->lwsDef)), 1.0f, 1.0f);
        ::manager::isysAddGroupWithLinkParam(nodeTrs->object, definfo->childGroup, 0, 0);
        ::manager::GetTRS_Onake_From_ObjectAnimation(
            s4W, static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nodeTrs->pos))),
            static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nodeTrs->quat))),
            static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nodeTrs->scale))),
            static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nodeTrs->dissolve))));
    }
}
}  // anonymous namespace

extern int32_t CharacterClassMalloc(uint64_t partition, uint8_t* charClass, int32_t nodeCount,
                                    int32_t optionNodeCount);  // 0x4023e020
extern int32_t InitCharacterObj(int64_t obj, int32_t def);     // 0x4023ec40
}
namespace manager {

inline int GetScriptLwsOrientDefinfo(int objPtr);  // 0x4028AE90

// Exact port of InitLwsOrientObj (RETAIL MANAGER 0x40281840)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40279460 -- setup block offsets, character class offsets, LWS class tail +0xE0
// UPGRADED: mods -- InitLwsOrientObj is hookable
inline int32_t InitLwsOrientObj(intptr_t obj, uint64_t definfo) {
    AOM_MOD_HOOK(InitLwsOrientObj, obj, definfo);
    using ::kernel::ps2mem::ps2ptr;
    uint8_t* defi = ps2ptr<uint8_t>(static_cast<uint32_t>(definfo));
    ::manager::LwsOrientDef* const defiObj = reinterpret_cast<::manager::LwsOrientDef*>(defi);
    uint8_t* objPtr = ps2ptr<uint8_t>(static_cast<uint32_t>(obj));

    // Load definfo fields (400C9494-400C94A0)
    uint32_t linkedStruct = static_cast<const std::uint32_t>(defiObj->lwsDef);
    uint32_t partition = *reinterpret_cast<uint32_t*>(objPtr);                     // s8 = obj[0]
    ::manager::ScriptLwsOriClass* const classBaseObj = GetScrLwsOriClass(objPtr);  // 400C949C jal, s1
    int32_t nodeCount = defiObj->nodeCount;

    // Navigate linked structure (400C94A4-400C94D4)
    linkedStruct += static_cast<uint32_t>(offsetof(::manager::ScriptLwsorientObjDef, nodesRef));  // s0 += 16

    uint32_t linkField = *ps2ptr<uint32_t>(linkedStruct);
    uint32_t linkMask = linkField & ::kernel::ps2mem::kBackRefOffsetMask;
    int32_t targetNode;
    if (linkMask != 0) {
        targetNode = *ps2ptr<int32_t>(linkedStruct - linkMask);
    } else {
        targetNode = 0;
    }

    // Check for null or sentinel (400C94D4-400C94F4)
    int32_t resolvedObj;
    if (targetNode == 0 || targetNode == ::gamecore::DldSysUndefSymbol) {
        resolvedObj = 0;
    } else {
        resolvedObj = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(targetNode))->dataAdrs);
    }

    // GetScriptLwsOrientDefinfo equivalent (400C94F4-400C9500)
    int32_t animObjPtr = 0;
    if (resolvedObj != 0) {
        animObjPtr = ps2ptr<::manager::LwsOriDefSegNode>(static_cast<uint32_t>(resolvedObj))->defObj;
    }
    int32_t classObjPlus32 = GetScriptLwsOrientDefinfo(animObjPtr);  // 400C94F4 jal 0x4028ae90

    // Compute allocation size and allocate (400C94FC-400C9520)
    uint8_t* workBase = reinterpret_cast<uint8_t*>(&classBaseObj->character70);  // s4 = s1 + 112
    ::manager::CharacterClass* const workBaseObj = reinterpret_cast<::manager::CharacterClass*>(workBase);

    int32_t allocSize = (nodeCount * 4 + nodeCount) * 16;  // (nodeCount*5)*16
    classBaseObj->definfo = classObjPlus32;

    // Store definfo+60 to sp+0 (DELAY SLOT of iosMallocAlign — stores PREVIOUS v0, not malloc result)
    uint8_t* definfoPlus60 = ps2ptr<uint8_t>(static_cast<uint32_t>(classObjPlus32) +
                                             static_cast<uint32_t>(offsetof(::manager::ScriptLwsOrientDefinfo, pad3C)));

    uint8_t* allocBuf = reinterpret_cast<uint8_t*>(::kernel::iosMallocAlign(
        static_cast<::kernel::Partition>(partition), allocSize, 16));  // 400C951C jal iosMallocAlign
    // sp+0 receives definfoPlus60 (stored in delay slot 400C9520)

    // Store allocation result and initialize fields (400C9524-400C9554)
    ::manager::ScriptLwsOrientDefinfo* const s7 =
        ps2ptr<::manager::ScriptLwsOrientDefinfo>(static_cast<uint32_t>(classObjPlus32));
    classBaseObj->nodeTrsArray = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(allocBuf));
    uint8_t* nodeArray = allocBuf;  // s2 = allocBuf

    s7->nodeCount = nodeCount;
    classBaseObj->quatBlend = 1.0f;

    int32_t extraField = defiObj->hasOptionNode;
    s7->hasOptionNode = extraField;

    float floatField = defiObj->unused_12C;
    s7->unused_defFloat12C = floatField;

    // Store VF00 (0,0,0,1) to three quadwords (400C955C-400C9574)
    alignas(16) float vf0[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    std::memcpy(s7->rootPosition, vf0, 16);    // sqc2 vf0,0(s7)
    std::memcpy(s7->unused_10, vf0, 16);       // sqc2 vf0,16(s7+16)
    std::memcpy(s7->rootQuaternion, vf0, 16);  // sqc2 vf0,32(s7+32)

    // Call CharacterClassMalloc (400C9578-400C95A8)
    classBaseObj->lwsDef = static_cast<const std::uint32_t>(defiObj->lwsDef);
    workBaseObj->charClassRec = 0;
    workBaseObj->skeleton = 0;

    int32_t optionNodeCount = s7->hasOptionNode != 0 ? 1 : 0;
    int32_t totalNodeArg = nodeCount + optionNodeCount;

    CharacterClassMalloc(static_cast<uint64_t>(partition), workBase, totalNodeArg,
                         0);  // 400C95A4 jal 0x4023e020

    // Loop: initialize nodeCount entries (400C95AC-400C95D0)
    workBaseObj->unused_nodeHalfBuffer = 0;  // Initialize or skip based on nodeCount
    if (nodeCount > 0) {
        for (int32_t i = 0; i < nodeCount; ++i) {
            uint32_t* nodeSlot = ps2ptr<uint32_t>(workBaseObj->initialInverseMatrices.addr);
            ::kernel::iosUnitMatrix(*reinterpret_cast<::kernel::Mat4*>(nodeSlot));  // Initialize matrix to identity
            *reinterpret_cast<int32_t*>(nodeArray) = 0;                             // Clear first field
            nodeArray += 80;                                                        // Stride 80 bytes (0x50)
        }
        workBaseObj->unused_nodeHalfBuffer = 0;  // Clear at end
    } else {
        workBaseObj->unused_nodeHalfBuffer = 0;  // Clear if nodeCount <= 0
    }

    // Allocate and initialize message queue buffer (400C95D4-400C95F4)
    uint8_t* queueBuf = reinterpret_cast<uint8_t*>(
        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partition), 768, 4));  // Allocate 768 bytes, align 4
    ::kernel::_isysCreateSubMsgQueue(reinterpret_cast<uint8_t*>(&workBaseObj->mailQueue), queueBuf, 96, 8);

    // Conditional field store (400C95F8-400C960C)
    if (defiObj->chara.additionMotionCount != 0) {
        defiObj->chara.layout.nodeCount = nodeCount;
    } else {
        defiObj->chara.layout.nodeCount = 1;
    }

    // Call InitCharacterObj (400C960C-400C9614)
    InitCharacterObj(static_cast<int64_t>(obj), static_cast<int32_t>(reinterpret_cast<uintptr_t>(defi)));

    // Store various fields (400C9618-400C9654)
    if (s7->hasOptionNode != 0) {
        int32_t nodeVal = s7->nodeCount;
        workBaseObj->baseNode = nodeVal;
    }

    classBaseObj->treeId = -1;
    classBaseObj->unused_1220 = -1;
    classBaseObj->fruitId = -1;

    // Call lwsOrientProcessFrameData (400C9658-400C9660)
    lwsOrientProcessFrameData(objPtr,                                    // a0 = obj
                              defi,                                      // a1 = definfo (also t1)
                              reinterpret_cast<uint8_t*>(classBaseObj),  // a2 = s1
                              definfoPlus60,                             // a3 = sp+0 (definfo+60)
                              s7,                                        // t0 = s7
                              defi,                                      // t1 = definfo (same as a1)
                              workBaseObj,                               // t2 = s4
                              nodeCount                                  // t3 = nodeCount
    );

    // Return 1 (400C9664)
    return 1;
}
