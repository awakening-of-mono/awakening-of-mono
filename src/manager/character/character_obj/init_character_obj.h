#include "../character_class_struct.h"
#include "../../geometry/layout_class_struct.h"
#include "../../geometry/script_obj_def_struct.h"
extern int32_t CharacterClassMalloc(uint64_t partition, uint8_t* charClass, int32_t nodeCount, int32_t optionNodeCount);
void InitAnimationClass(int32_t* animSlotPtr, int32_t nextRes);
inline void GetInitialInverseMatrix(int32_t outMatrices, int32_t skeleton);
inline void InitGazeAddChannelDef(uint32_t* channelDef, intptr_t animObj);
extern std::uint32_t MotRootDyn_DIRECTPLAY;  // root_dynamics/char_root_dyn_slide_exit_check.h
inline int32_t InitCollisionFinderWithRelyNumber(int32_t finderPtr, int32_t partition, int32_t count,
                                                 int32_t relyNumber);
void* InitCollisionEdgeLinkDB(void* allocator, int32_t numEdges);
void InitTwoWayLink(uint8_t* link, uint8_t* owner);
void SetCharacterObjDemoCutFinishFlag(int obj, int flag);
inline void InitScriptControlButtonCallBack(uint8_t* out);
inline void resetExpressionLocalHeightDiff(uint8_t* charClass);
inline void InitDamageClass(void* damageClassPtr);
inline int32_t GetMotionResourceOriginalFrames(int32_t motionPtr);
inline void CharaCtrlResetCtrlStatus(void* objOrLayoutPtr);
inline int InitLayoutObj(int32_t obj, int32_t params);
inline void SetLayoutObjCollisionEnableFlag(int32_t obj, int flag);
void charrootdyn_getRegularColFinderPosition(float* output, uint8_t* obj, const float* quat, const float* pos);
inline void UpdateLayoutClassGeometry(::manager::LayoutClass* lc);
inline void InitViewIntervalClip(::manager::CharacterClass* charClass);
inline void InitMotionBoolInfo(uint8_t* dest);
inline void OptimizeMotionOrient(int32_t* listHead);
inline void InitJudgeVolumeClass(int32_t* classOut, const uint32_t* resource, int32_t partition);
inline void InitAnimationClassWithFrame(int unused, int frame, int* animClass, intptr_t motionRes);
extern "C" std::int32_t aomcc_chara_execWorkModuleGetSize(std::uint32_t ps2CodeWord,
                                                          std::int32_t params);  // link_bridges.h
extern "C" void aomcc_chara_execWorkModuleInit(std::uint32_t ps2CodeWord, std::int32_t obj, std::int32_t params,
                                               std::int32_t work);

// Exact port of InitCharacterObj (RETAIL MANAGER 0x40242EC8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4023EC40 -- retail layout, the finder takes a rely number, IK wobble time 100, slope by one pi/180 multiply
// UPGRADED: mods -- InitCharacterObj is hookable
inline int32_t InitCharacterObj(int64_t obj, int32_t def) {
    AOM_MOD_HOOK(InitCharacterObj, obj, def);
    using namespace vu0;
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t undef = static_cast<uint32_t>(::manager::DldSysUndefSymbol);

    // --- Locals mirroring the decompile -----------------------------------
    ::manager::CharacterObjDef* objDef =
        ::kernel::ps2mem::ps2ptr<::manager::CharacterObjDef>(static_cast<std::uint32_t>(def));
    int32_t charClassRec = objDef->charClassRec;  // line 58
    int32_t* objWords = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(static_cast<uint64_t>(obj)));
    uint32_t partitionHandle = static_cast<uint32_t>(*objWords);  // partition handle = *obj
    bool hasCharClass = (charClassRec != 0);

    int32_t nodeCount;
    if (charClassRec == 0) {
        nodeCount = objDef->layout.nodeCount;
    } else {
        nodeCount = ps2ptr<::manager::SkeletonRec>(
                        static_cast<uint32_t>(
                            ps2ptr<::manager::CharClassRecord>(static_cast<uint32_t>(charClassRec))->skeleton))
                        ->nodeCount;
    }
    int32_t ikCount = -1;
    int32_t interpBuf;
    int32_t colFinderPosX;
    if (charClassRec != 0) {
        ikCount = ps2ptr<::manager::SkeletonRec>(
                      static_cast<uint32_t>(
                          ps2ptr<::manager::CharClassRecord>(static_cast<uint32_t>(charClassRec))->skeleton))
                      ->ikCount;
    }

    // cls = obj + 0x90 (char/layout class). Type at obj+8 is 9 or 0x16 -> all the
    // conditional recomputations of cls equal obj+0x90 (spec).
    uint8_t* cls =
        ps2ptr<uint8_t>(static_cast<uint32_t>(obj) + offsetof(::manager::ScriptCharObj, scriptCharacter20.character70));
    ::manager::CharacterClass* const clsObj = reinterpret_cast<::manager::CharacterClass*>(cls);

    // def+0x2C / def+0x34 default to ZeroPoint / All1Vector (KERNEL imports) when null.
    const int32_t rootOfsDef = objDef->layout.offsetPosPtr;
    const float* rootOfs = rootOfsDef == 0 ? ::ZeroPoint : ps2ptr<float>(static_cast<uint32_t>(rootOfsDef));
    const int32_t scaleDef = objDef->layout.scalePtr;
    int32_t classDefAddr = objDef->classDef;  // line 82: layoutDef
    const ::manager::CharacterClassDef* const defRec118 =
        ps2ptr<const ::manager::CharacterClassDef>(static_cast<uint32_t>(classDefAddr));
    const float* scale = scaleDef == 0 ? ::All1Vector : ps2ptr<float>(static_cast<uint32_t>(scaleDef));

    clsObj->gazeAddChannelDefs = 0;
    clsObj->classDef = classDefAddr;

    // gazeChannelRef = layoutDef + 0x134 (used at lines 165/408)
    int32_t gazeChannelRef =
        classDefAddr + static_cast<int32_t>(offsetof(::manager::CharacterClassDef, gazeAddChannelDefs));

    if (objDef->charClassRec == 0) {
        // LAB_4023eec0
        // UNRECOVERABLE: with no charclass, CharacterClassMalloc (0x4023E020) is skipped, so the
        // node/option-node array words it owns are never written, yet retail 0x40243554 still reads
        // +0x2D8 (initialInverseMatrices) and tests it for zero.  On PS2 they hold whatever the
        // partition's heap block held before; that depends on the whole allocation history, which the
        // image does not fix.
        // CHOICE: zero them, the state every reader tests for "no array".  Tie-breaker: the other
        // value the console could hold is a stale non-pointer (measured: freed NPE file bytes).
        // Not for a type-0x16 object: InitLwsOrientObj ran CharacterClassMalloc (0x400C95A4,
        // option count 0) on this class just before calling here, so its node words are known.
        const bool lwsNodesSet =
            ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(static_cast<int32_t>(static_cast<uint32_t>(obj))))->type ==
            ::kernel::kScriptLwsOrientObj;
        for (int off : {static_cast<int>(offsetof(::manager::CharacterClass, motionFrameQuaternions)),
                        static_cast<int>(offsetof(::manager::CharacterClass, unused_nodeQuatBuffer)),
                        static_cast<int>(offsetof(::manager::CharacterClass, initialInverseMatrices)),
                        static_cast<int>(offsetof(::manager::CharacterClass, snapNodeQuaternions)),
                        static_cast<int>(offsetof(::manager::CharacterClass, interpNodeQuaternions)),
                        static_cast<int>(offsetof(::manager::CharacterClass, fkNodeQuaternions)),
                        static_cast<int>(offsetof(::manager::CharacterClass, defaultMotionNodeMatrices)),
                        static_cast<int>(offsetof(::manager::CharacterClass, defaultMotionNodeQuaternions)),
                        static_cast<int>(offsetof(::manager::CharacterClass, syncAddNodeQuaternions)),
                        static_cast<int>(offsetof(::manager::CharacterClass, ikNodeInterpWeights)),
                        static_cast<int>(offsetof(::manager::CharacterClass, ikNodeInterpFrames)),
                        static_cast<int>(offsetof(::manager::CharacterClass, ikNodeTargetQuaternions)),
                        static_cast<int>(offsetof(::manager::CharacterClass, curNodeQuaternions)),
                        static_cast<int>(offsetof(::manager::CharacterClass, motionNodeMatrices)),
                        static_cast<int>(offsetof(::manager::CharacterClass, motionNodeQuaternions))})
            if (!lwsNodesSet)
                *reinterpret_cast<int32_t*>(cls + off) = 0;
        for (int off : {static_cast<int>(offsetof(::manager::CharacterClass, optionNodeQuaternions)),
                        static_cast<int>(offsetof(::manager::CharacterClass, optionNodeLocalQuaternions)),
                        static_cast<int>(offsetof(::manager::CharacterClass, optionNodeLocalPositions)),
                        static_cast<int>(offsetof(::manager::CharacterClass, interpNodePositionsBuf0)),
                        static_cast<int>(offsetof(::manager::CharacterClass, interpNodePositionsBuf1)),
                        static_cast<int>(offsetof(::manager::CharacterClass, optionNodeParentInfos)),
                        static_cast<int>(offsetof(::manager::CharacterClass, ikInfos)),
                        static_cast<int>(offsetof(::manager::CharacterClass, legIkBlocks)),
                        static_cast<int>(offsetof(::manager::CharacterClass, legIkStates)),
                        static_cast<int>(offsetof(::manager::CharacterClass, expressionLocalHeightDiffs))})
            *reinterpret_cast<int32_t*>(cls + off) = 0;
        interpBuf = clsObj->interpNodePositionsBuf1;
    } else {
        int32_t mallocOk = CharacterClassMalloc(partitionHandle, cls, nodeCount, ikCount);
        if (mallocOk == 0)
            return 0;
        int32_t rec84 = objDef->charClassRec;
        int32_t gazeDefCount;
        clsObj->charClassRec = rec84;
        clsObj->skeleton = ps2ptr<::manager::CharClassRecord>(static_cast<uint32_t>(rec84))->skeleton;
        int32_t allocPtr =
            static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(
                static_cast<::kernel::Partition>(partitionHandle), static_cast<uint32_t>(nodeCount << 1), 2u))));
        clsObj->unused_nodeHalfBuffer = allocPtr;
        if (allocPtr == 0)
            return 0;

        GetInitialInverseMatrix(static_cast<int32_t>(clsObj->initialInverseMatrices.addr), clsObj->skeleton);

        {
            const uint32_t ref = static_cast<uint32_t>(classDefAddr) +
                                 static_cast<uint32_t>(offsetof(::manager::CharacterClassDef, gazeAddChannelDefs));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            gazeDefCount =
                (base != 0 && base != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count) : 0;
        }
        bool toEec0 = false;
        if (gazeDefCount == 0) {
            toEec0 = true;
        } else {
            int32_t finderArr =
                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(
                    static_cast<::kernel::Partition>(partitionHandle), static_cast<uint32_t>(gazeDefCount << 4), 4u))));
            clsObj->gazeAddChannelDefs = finderArr;
            const uint32_t ref = static_cast<uint32_t>(classDefAddr) +
                                 static_cast<uint32_t>(offsetof(::manager::CharacterClassDef, gazeAddChannelDefs));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            int32_t channelCount =
                (base != 0 && base != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count) : 0;
            if (channelCount == 0) {
                toEec0 = true;
            } else {
                base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
                int32_t channelDefEntry =
                    (base != 0 && base != undef)
                        ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                               tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize)
                        : 0;
                int32_t channelsLeft = channelCount - 1;
                int32_t ch = finderArr;
                do {
                    channelsLeft = channelsLeft - 1;
                    InitGazeAddChannelDef(ps2ptr<uint32_t>(static_cast<uint32_t>(ch)),
                                          static_cast<intptr_t>(channelDefEntry));
                    channelDefEntry = channelDefEntry + 0x14;
                    ch = ch + 0x10;
                } while (channelsLeft != -1);
                interpBuf = clsObj->interpNodePositionsBuf1;
            }
        }
        if (toEec0)
            interpBuf = clsObj->interpNodePositionsBuf1;  // LAB_4023eec0
    }

    gazeChannelRef = classDefAddr + static_cast<int32_t>(offsetof(::manager::CharacterClassDef,
                                                                  gazeAddChannelDefs));  // (re-set, line 165)
    clsObj->motionInterpNodePositions = interpBuf;
    clsObj->interpNodePositionsParity = 1;
    clsObj->motionInterpNodeLastPositions = clsObj->interpNodePositionsBuf0;

    // Resolve 4 control-callback slots (def+0x120 + i*4 + 0x13c). Lines 171-210.
    {
        int32_t slotIndex = 0;
        do {
            const uint32_t ref = static_cast<uint32_t>(objDef->classDef) + static_cast<uint32_t>(slotIndex) * 4u +
                                 static_cast<uint32_t>(offsetof(::manager::CharacterClassDef, workModuleDefs));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            const int32_t entry =
                (base != 0 && base != undef)
                    ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                           tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize)
                    : 0;
            clsObj->workModuleDefs[slotIndex] = entry;
            if (entry == 0) {
                clsObj->workModules[slotIndex] = 0;
            } else {
                int32_t* entryWords = ps2ptr<int32_t>(static_cast<uint32_t>(entry));
                int32_t firstFn = entryWords[0];  // *entryWords
                int32_t secondFn = entryWords[1];
                int64_t workBuf = 0;
                if (firstFn == 0) {
                    workBuf = 0;
                    clsObj->workModules[slotIndex] = 0;
                } else {
                    uint32_t sz = static_cast<uint32_t>(
                        aomcc_chara_execWorkModuleGetSize(static_cast<uint32_t>(firstFn), static_cast<int32_t>(def)));
                    int32_t alloc = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
                        ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partitionHandle),
                                                 static_cast<uint32_t>(static_cast<int32_t>(sz)), 0x10u))));
                    workBuf = static_cast<int64_t>(static_cast<uint32_t>(alloc));
                    clsObj->workModules[slotIndex] = static_cast<uint32_t>(alloc);
                }
                if (secondFn != 0) {
                    aomcc_chara_execWorkModuleInit(static_cast<uint32_t>(secondFn), static_cast<int32_t>(obj),
                                                   static_cast<int32_t>(def), static_cast<int32_t>(workBuf));
                }
            }
            slotIndex = slotIndex + 1;
        } while (slotIndex < 4);
    }

    for (int k = 0; k < 4; ++k)
        clsObj->collisionObjs[k] = 0;
    clsObj->motionMatrixValid = 0;

    if (hasCharClass) {
        int32_t q = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(
            static_cast<::kernel::Partition>(partitionHandle), 0x300u, 4u))));  // sub-message-queue buffer
        ::kernel::_isysCreateSubMsgQueue(clsObj->mailQueue, ps2ptr<uint8_t>(static_cast<uint32_t>(q)), 0x60, 8);
    }

    {
        uint32_t defFlags =
            ps2ptr<const ::manager::CharacterClassDef>(static_cast<uint32_t>(objDef->classDef))->collisionFlags;
        int32_t defCapacity = objDef->collisionFinderCapacity;
        clsObj->collisionRadius = objDef->collisionRadius * scale[2];
        clsObj->collisionFinderCapacity = defCapacity;
        const bool doubled = (defFlags & 1) != 0;
        const int32_t finderCapacity = doubled ? defCapacity << 2 : defCapacity;
        const int32_t relyNumber = doubled ? defCapacity << 1 : -1;  // 40243314..20
        int32_t r = InitCollisionFinderWithRelyNumber(
            static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(clsObj->collisionFinder))),
            *objWords, finderCapacity, relyNumber);
        if (r == 0) {
            ::kernel::iosJumpRecoverPoint(::kernel::ps2mem::ps2ptr<const char>(
                                              static_cast<std::uint32_t>(cell::manager::errInitCharacterObjFinder)),
                                          std::uintptr_t{0});
            defFlags = defRec118->collisionFlags;
        } else {
            defFlags = defRec118->collisionFlags;
        }
        if ((defFlags & 2) == 0) {
            clsObj->collisionEdgeLinkDB = 0;
        } else {
            int32_t edb =
                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(InitCollisionEdgeLinkDB(
                    ps2ptr<uint8_t>(static_cast<uint32_t>(*objWords)), objDef->collisionFinderCapacity))));
            clsObj->collisionEdgeLinkDB = edb;
        }
    }

    clsObj->motionChangeRequest = 0;
    clsObj->lastRequestedMotion = 0;
    reinterpret_cast<int32_t&>(clsObj->lastRequestedMotionPlay) = 0;
    reinterpret_cast<int32_t&>(clsObj->motionInterpRootOfs[0]) = 0;
    reinterpret_cast<int32_t&>(clsObj->motionInterpRootOfs[1]) = 0;
    reinterpret_cast<int32_t&>(clsObj->motionInterpRootOfs[2]) = 0;
    reinterpret_cast<int32_t&>(clsObj->motionInterpRootOfs[3]) = 0x3f800000;  // 1.0f
    if (clsObj->skeleton != 0) {
        reinterpret_cast<int32_t&>(clsObj->motionInterpRootOfs[1]) = reinterpret_cast<const int32_t&>(
            ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(clsObj->skeleton))->rootOffset[1]);
    }
    // ZeroPoint = (0,0,0,1); reloc-trap fix (decoded 0x40033080 = wrong slot), see op1-camera-up-reloc-trap
    reinterpret_cast<int32_t&>(clsObj->memoryPosition[0]) = 0;
    reinterpret_cast<int32_t&>(clsObj->memoryPosition[1]) = 0;
    reinterpret_cast<int32_t&>(clsObj->memoryPosition[2]) = 0;
    reinterpret_cast<int32_t&>(clsObj->memoryPosition[3]) = 0x3f800000;  // 1.0f
    reinterpret_cast<int32_t&>(clsObj->rootGlobalXZOffset[0]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootGlobalXZOffset[1]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootGlobalXZOffset[2]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootGlobalXZOffset[3]) = 0x3f800000;  // 1.0f
    reinterpret_cast<int32_t&>(clsObj->relativeWindOnPlane) = 0;
    // ZeroVector=(0,0,0,0); reloc-trap fix (decoded 0x40033040 = XUnitVector; true slot 0x40033030, arena unwired), see op1-camera-up-reloc-trap
    reinterpret_cast<int32_t&>(clsObj->rootDynLocalMove[0]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootDynLocalMove[1]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootDynLocalMove[2]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootDynLocalMove[3]) = 0;
    reinterpret_cast<int32_t&>(clsObj->windOnPlaneSq) = 0;
    reinterpret_cast<int32_t&>(clsObj->unused_730) = reinterpret_cast<int32_t&>(objDef->unused_BC);
    InitTwoWayLink(clsObj->syncModeLinks, nullptr);
    InitTwoWayLink(clsObj->syncPartnerLink,
                   reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint64_t>(obj))));
    clsObj->syncMode = ::manager::kSyncModeNone;
    clsObj->syncPartnerDemoMotionMode = 0;
    clsObj->syncPartner = 0;
    reinterpret_cast<int32_t&>(clsObj->motInterpFrames) = 0;
    reinterpret_cast<int32_t&>(clsObj->motInterpRatio) = 0x3f800000;
    reinterpret_cast<int32_t&>(clsObj->turnSpeed) = 0;
    reinterpret_cast<int32_t&>(clsObj->rotationLimit) = 0;
    reinterpret_cast<int32_t&>(clsObj->motionChangeFade) = 0x3f800000;
    {
        const float v =
            ps2ptr<const ::manager::CharacterClassDef>(static_cast<uint32_t>(clsObj->classDef))->motionBlendOutFrames;
        reinterpret_cast<int32_t&>(clsObj->rootTurnScaleRatio) = 0x3f800000;
        clsObj->motionBlendOutFrames = v;
    }
    clsObj->pendulumStepDone = 1;
    reinterpret_cast<int32_t&>(clsObj->motionBlendOutRatio) = 0x3f800000;
    clsObj->motionShifted = 0;
    clsObj->motionChangeRequest = 0;
    clsObj->motionChangeHasParam = 0;
    clsObj->motionChangeParam = 0;
    clsObj->slipRequest = 0;
    clsObj->slipEnded = 0;
    clsObj->slipStarted = 0;
    clsObj->slipApplied = 0;
    clsObj->prevSlipApplied = 0;
    clsObj->landingCancelled = 0;
    clsObj->addParentVelocityDisable = 0;
    reinterpret_cast<int32_t&>(clsObj->rootScaleRatio) = 0x3f800000;
    clsObj->hSlideMode = 0;
    clsObj->parentPlaneDiscontinuousJudgeFunc = 0;
    SetCharacterObjDemoCutFinishFlag(static_cast<int32_t>(static_cast<uint32_t>(obj)), 0);
    clsObj->colSphereOverrideArg = 0;
    clsObj->colSphereOverrideFunc = 0;
    clsObj->keepPrevPosOnSlide = 0;
    clsObj->xzFitSecureParent.linked = 0;
    InitTwoWayLink(clsObj->xzFitSecureParent.link, reinterpret_cast<uint8_t*>(&clsObj->xzFitSecureParent.linked));
    clsObj->areaExist = 1;
    clsObj->xzVWallFinderEnable = 0;
    clsObj->xzFitVWallFinderEnable = 0;
    clsObj->xzFitVWallDirEnable = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(classDefAddr) +
                             static_cast<uint32_t>(offsetof(::manager::CharacterClassDef, skinReflectionRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        const int32_t sheetCount =
            (base != 0 && base != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count) : 0;
        clsObj->skinReflectionEnable = (sheetCount != 0) ? 1 : 0;
    }
    reinterpret_cast<int32_t&>(clsObj->motionPlaySpeedRatio) = 0x3f800000;
    clsObj->collisionProcFlag = 1;
    clsObj->motionInterpEnable = 1;
    clsObj->ikEnable = 1;
    clsObj->fallRootFitEnable = 1;
    clsObj->motionChangeFadeByFrames = 0;
    clsObj->additionMotionChangeRequestCount = 0;
    clsObj->motionDirRequest = 0;
    clsObj->motionPlaySpeedRequest = 0;
    clsObj->clothResetSteps = 0;
    clsObj->latestMotion = 0;
    {
        uint32_t flags38 = defRec118->charFlags;
        clsObj->slideBlocked = 0;
        clsObj->scriptKeyEnableFlagOnDemoOrient = 0;
        clsObj->isFar = 0;
        clsObj->damageEnable = static_cast<uint8_t>((flags38 >> 1) & 1);
        clsObj->screenSmall = 0;
        clsObj->clothUpdateDisable = 0;
    }
    clsObj->characterTypeGroups = objDef->characterTypeGroups;
    int32_t baseNode = objDef->baseNode;
    clsObj->baseNode = baseNode;
    clsObj->characterType = static_cast<uint16_t>(objDef->characterType);
    clsObj->placeCharacterType = defRec118->placeCharacterType;

    // ===================== BLOCK 1: bind-pose mat4*vec4 ====================
    if (static_cast<int32_t>(clsObj->initialInverseMatrices.addr) == 0) {
        // store identity {0,0,0,1} to cls+0xdc (sqc2 vf0)
        store(clsObj->baseNodeDiffQuat, VF00);
        colFinderPosX = defRec118->regularColFinderPosX;
    } else {
        // 0x402435B8..0x402435DC: initialInverseMatrices[baseNode] * YUnitVector goes to sp+0; nothing reads it.
        uint8_t* pm2 = ps2ptr<uint8_t>(
            static_cast<uint32_t>(clsObj->baseNode * 0x40 + static_cast<int32_t>(clsObj->initialInverseMatrices.addr)));
        vec4f vf36b = load(::ZUnitVector);
        vec4f s0 = load(pm2 + 0);
        vec4f s1 = load(pm2 + 16);
        vec4f s2 = load(pm2 + 32);
        vec4f s3 = load(pm2 + 48);
        vec4f acc2 = vmulabc_x(s0, vf36b);
        acc2 = vmaddabc_y(acc2, s1, vf36b);
        acc2 = vmaddabc_z(acc2, s2, vf36b);
        vec4f res2 = vmaddbc_w(acc2, s3, vf36b);
        vec4f tmp1;
        store(&tmp1, res2);  // 2nd product -> stack temp (sqc2 vf10,0(a2=sp+16))
        ::kernel::GetDifferencialQuaternionWithNoRegularize(
            &clsObj->baseNodeDiffQuat[0],
            reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(::ZUnitVector)),
            reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(&tmp1)),
            reinterpret_cast<const float*>(reinterpret_cast<const uint8_t*>(::YUnitVector)));
        colFinderPosX = defRec118->regularColFinderPosX;
    }
    reinterpret_cast<int32_t&>(clsObj->regularColFinderPos[0]) = colFinderPosX;
    reinterpret_cast<int32_t&>(clsObj->regularColFinderPos[1]) = defRec118->regularColFinderPosY;
    reinterpret_cast<int32_t&>(clsObj->regularColFinderPos[2]) = defRec118->regularColFinderPosZ;
    reinterpret_cast<int32_t&>(clsObj->regularColFinderPos[3]) = 0x3f800000;

    {
        const uint32_t ref = static_cast<uint32_t>(gazeChannelRef);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        clsObj->gazeAddChannelCount =
            (base != 0 && base != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count) : 0;
    }
    {
        const uint32_t ref = static_cast<uint32_t>(classDefAddr) +
                             static_cast<uint32_t>(offsetof(::manager::CharacterClassDef, expressionDataPointsRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        clsObj->expressionDataPointCount =
            (base != 0 && base != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count) : 0;
    }

    clsObj->additionMotionCount = objDef->additionMotionCount;
    clsObj->vColProbeHeight = objDef->vColProbeHeight * scale[1];
    reinterpret_cast<int32_t&>(clsObj->turnSpeedScale) = reinterpret_cast<int32_t&>(objDef->turnSpeedScale);
    clsObj->groundProbeDepth = objDef->groundProbeDepth * scale[1];
    reinterpret_cast<int32_t&>(clsObj->motionSpeedScale) = reinterpret_cast<int32_t&>(objDef->motionSpeedScale);
    reinterpret_cast<int32_t&>(clsObj->airDragTime) = reinterpret_cast<int32_t&>(objDef->airDragTime);
    reinterpret_cast<int32_t&>(clsObj->windMoveScale) = reinterpret_cast<int32_t&>(objDef->windMoveScale);
    reinterpret_cast<int32_t&>(clsObj->windScale) = reinterpret_cast<int32_t&>(objDef->windScale);
    {
        float rootOfsY;
        if (hasCharClass) {
            rootOfsY = objDef->rootHeight;
            if (rootOfsY < 0.0f) {
                rootOfsY = ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(clsObj->skeleton))->rootOffset[1];
            }
        } else {
            rootOfsY = objDef->rootHeight;
        }
        clsObj->rootHeight = rootOfsY;
    }
    reinterpret_cast<int32_t&>(clsObj->landingProbeOffsetY) = reinterpret_cast<int32_t&>(objDef->landingProbeOffsetY);
    clsObj->slopeLimitAngle = objDef->slopeLimitDegree * 0x1.1df46ap-6f;  // 0x3C8EFA35
    reinterpret_cast<int32_t&>(clsObj->turnSpeedInterpTime) = reinterpret_cast<int32_t&>(objDef->turnSpeedInterpTime);
    {
        const uint32_t ref = static_cast<uint32_t>(objDef->defaultParentFitParamsRef);
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        clsObj->defaultParentFitParams =
            (base != 0 && base != undef)
                ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize)
                : 0;
    }
    float angleScale = 32768.0f;
    clsObj->scriptKeyEnableFlag = objDef->scriptKeyEnableFlag;
    reinterpret_cast<int32_t&>(clsObj->fitSlopeLimit) = reinterpret_cast<int32_t&>(objDef->fitSlopeLimit);
    clsObj->averageAdditionMotions = objDef->averageAdditionMotions;
    reinterpret_cast<int32_t&>(clsObj->climbWallSearchDistance) =
        reinterpret_cast<int32_t&>(objDef->climbWallSearchDistance);
    float sphereRadius = objDef->collisionSphereRadius * scale[1];
    clsObj->collisionSphereRadius = sphereRadius;
    reinterpret_cast<int32_t&>(clsObj->collisionSphereLocal[0]) = defRec118->collisionSphereX;
    reinterpret_cast<int32_t&>(clsObj->collisionSphereLocal[1]) = defRec118->collisionSphereY;
    {
        int32_t sphereZ = defRec118->collisionSphereZ;
        clsObj->collisionSphereLocal[3] = sphereRadius;
        reinterpret_cast<int32_t&>(clsObj->collisionSphereLocal[2]) = sphereZ;
    }
    clsObj->collFilterDownMoveCos = ::kernel::iosGetTableCos(
        static_cast<int16_t>(static_cast<int>((defRec118->collFilterDownMoveDegree * 32768.0f) / 180.0f)));
    clsObj->collFilterNormalYCos = ::kernel::iosGetTableCos(
        static_cast<int16_t>(static_cast<int>((defRec118->collFilterNormalYDegree * angleScale) / 180.0f)));
    {
        float v = ::kernel::iosGetTableCos(
            static_cast<int16_t>(static_cast<int>((defRec118->collFilterFacingDegree * angleScale) / 180.0f)));
        reinterpret_cast<int32_t&>(clsObj->pendulumWork.gpFollowRatio) = 0;
        clsObj->collFilterFacingCos = v;
    }
    reinterpret_cast<int32_t&>(clsObj->motionFrameStep) = 0x3f800000;
    clsObj->visible = 1;

    // ===================== BLOCK 2: quaternion-decompose chain =============
    {
        vec4f vf8 = load(clsObj->collisionSphereLocal);
        vec4f vf11 =
            load(::kernel::ps2mem::ps2ptr<const void>(static_cast<std::uint32_t>(cell::kernel::IdentityQuaternion)));
        const vec4f vf0 = VF00;  // {0,0,0,1}
        // asm662: vf12.xyz = vaddbc.w(vf0,vf0); vf12.w left as-is (becomes vf0.w via init)
        vec4f vf12 = vaddbc_w(vf0, vf0);  // {1,1,1,2} -> xyz used = {1,1,1}
        // asm664-666: vf14/15/16 .w = vmr32(vf0).w = vf0.x = 0
        vec4f vf14{}, vf15{}, vf16{};
        vf14.w = vmr32(vf0).w;
        vf15.w = vmr32(vf0).w;
        vf16.w = vmr32(vf0).w;
        // asm667: acc = vopmula(vf11, vf12)
        vec4f acc = vopmula(vf11, vf12);
        // asm668: vmadd.xyz vf11,vf0,vf0 — XYZ-ONLY; preserve vf11.w (= word[3] of IdentityQuaternion@0x40032FF0 = 1.0f),
        // which is the .w-broadcast multiplier consumed below at vf15/vf16.
        {
            vec4f t = vmadd(acc, vf0, vf0);
            vf11.x = t.x;
            vf11.y = t.y;
            vf11.z = t.z;
        }
        // asm669: vf10 = vmadd(acc, vf11, vf12)
        vec4f vf10 = vmadd(acc, vf11, vf12);
        // asm670: vf13 = vmul(vf11, vf10) (xyz)
        vec4f vf13 = vmul(vf11, vf10);
        // asm671: acc = vopmula(vf11, vf10)
        acc = vopmula(vf11, vf10);
        // asm672: vf15.xyz = acc.xyz + vf10.xyz*vf11.w  (vmaddbc.xyz.w) — preserve vf15.w
        vf15.x = acc.x + vf10.x * vf11.w;
        vf15.y = acc.y + vf10.y * vf11.w;
        vf15.z = acc.z + vf10.z * vf11.w;
        // asm673: vf16.xyz = acc.xyz - vf10.xyz*vf11.w  (vmsubbc.xyz.w) — preserve vf16.w
        vf16.x = acc.x - vf10.x * vf11.w;
        vf16.y = acc.y - vf10.y * vf11.w;
        vf16.z = acc.z - vf10.z * vf11.w;
        // asm674: acc = vopmula(vf13, vf12)
        acc = vopmula(vf13, vf12);
        // asm675: vf17 = vmadd(acc, vf13, vf12)
        vec4f vf17 = vmadd(acc, vf13, vf12);
        // asm676: acc = vopmula(vf15, vf12)
        acc = vopmula(vf15, vf12);
        // asm677: vmadd.xyz vf15,vf0,vf0 — XYZ-ONLY; preserve vf15.w (stays 0 from vmr32.w init),
        // consumed at the final vmaddabc.xyzw.y into the stored quaternion .w lane.
        {
            vec4f t = vmadd(acc, vf0, vf0);
            vf15.x = t.x;
            vf15.y = t.y;
            vf15.z = t.z;
        }
        // asm678: vf14.xyz = vsub(vf12, vf17) (xyz) — preserve vf14.w
        {
            vec4f d = vsub(vf12, vf17);
            vf14.x = d.x;
            vf14.y = d.y;
            vf14.z = d.z;
        }
        // asm679: vf17.yz = vf14.yz
        vf17 = vmove_yz(vf17, vf14);
        // asm680: vf14.y = vf16.y
        vf14 = vmove_y(vf14, vf16);
        // asm681: vf16.y = vf15.y
        vf16 = vmove_y(vf16, vf15);
        // asm682: vf15.y = vf17.y
        vf15 = vmove_y(vf15, vf17);
        // asm683: vf14.z = vf15.z
        vf14 = vmove_z(vf14, vf15);
        // asm684: vf15.z = vf16.z
        vf15 = vmove_z(vf15, vf16);
        // asm685: vf16.z = vf17.z
        vf16 = vmove_z(vf16, vf17);
        // asm686-689: mat4(vf14,vf15,vf16,vf0) * vf8  (vmaddbc.w uses vf0)
        acc = vmulabc_x(vf14, vf8);
        acc = vmaddabc_y(acc, vf15, vf8);
        acc = vmaddabc_z(acc, vf16, vf8);
        vf10 = vmaddbc_w(acc, vf0, vf8);
        store(clsObj->blendedCollisionSphere, vf10);
    }
    clsObj->blendedCollisionSphere[3] = clsObj->blendedCollisionSphere[3] * 0.099999994f;
    reinterpret_cast<int32_t&>(clsObj->collisionSphere[0]) =
        reinterpret_cast<int32_t&>(clsObj->blendedCollisionSphere[0]);
    reinterpret_cast<int32_t&>(clsObj->collisionSphere[1]) =
        reinterpret_cast<int32_t&>(clsObj->blendedCollisionSphere[1]);
    reinterpret_cast<int32_t&>(clsObj->collisionSphere[2]) =
        reinterpret_cast<int32_t&>(clsObj->blendedCollisionSphere[2]);
    reinterpret_cast<int32_t&>(clsObj->collisionSphere[3]) =
        reinterpret_cast<int32_t&>(clsObj->blendedCollisionSphere[3]);

    // ZeroVector=(0,0,0,0); reloc-trap fix (decoded 0x40033040 = XUnitVector; true slot 0x40033030, arena unwired), see op1-camera-up-reloc-trap
    reinterpret_cast<int32_t&>(clsObj->slideVector[0]) = 0;
    reinterpret_cast<int32_t&>(clsObj->slideVector[1]) = 0;
    reinterpret_cast<int32_t&>(clsObj->slideVector[2]) = 0;
    reinterpret_cast<int32_t&>(clsObj->slideVector[3]) = 0;

    // ===================== BLOCK 3: vec mul ===============================
    {
        vec4f a, b;
        if (hasCharClass) {
            a = load(ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(clsObj->skeleton))->rootOffset);
        } else {
            a = load(rootOfs);
        }
        b = load(scale);
        store(clsObj->scaledRootOffset, vmove_xyz(a, vmul(a, b)));  // vmul.xyz vf5,vf5,vf6 ; sqc2: .w is a.w
        clsObj->charaDefRef = objDef->charaDefRef;
    }

    // zero quadwords cls+0x274..0x27b and cls+0x270..0x273 (lines 561-574)
    reinterpret_cast<int32_t&>(clsObj->motionBasicVelocity[0]) = 0;
    reinterpret_cast<int32_t&>(clsObj->motionBasicVelocity[1]) = 0;
    reinterpret_cast<int32_t&>(clsObj->motionBasicVelocity[2]) = 0;
    reinterpret_cast<int32_t&>(clsObj->motionBasicVelocity[3]) = 0;
    reinterpret_cast<int32_t&>(clsObj->additionMotionVelocity[0]) = 0;
    reinterpret_cast<int32_t&>(clsObj->additionMotionVelocity[1]) = 0;
    reinterpret_cast<int32_t&>(clsObj->additionMotionVelocity[2]) = 0;
    reinterpret_cast<int32_t&>(clsObj->additionMotionVelocity[3]) = 0;
    reinterpret_cast<int32_t&>(clsObj->relativeSpeed) = 0;
    clsObj->windForceMoveRequest = 0;
    reinterpret_cast<int32_t&>(clsObj->windVelocity[0]) = 0;
    reinterpret_cast<int32_t&>(clsObj->windVelocity[1]) = 0;
    reinterpret_cast<int32_t&>(clsObj->windVelocity[2]) = 0;
    reinterpret_cast<int32_t&>(clsObj->windVelocity[3]) = 0;
    clsObj->motRootDyn = 0;
    clsObj->edgeLost = 1;
    reinterpret_cast<int32_t&>(clsObj->targetTurnSpeed) = 0;
    reinterpret_cast<int32_t&>(clsObj->stabXAngle) = 0;
    clsObj->rootRotDynamicsEnable = 0;
    clsObj->lostParent = 0;
    clsObj->hasParentGeometry = 0;
    clsObj->hideFunc = 0;
    clsObj->parentPointXZFitGpChangeJudgeFunc = 0;
    clsObj->parentPointXZFitGpChangeFlag = 0;
    // ZeroPoint = (0,0,0,1); reloc-trap fix (decoded 0x40033080 = wrong slot). Only x,y,z read here (0x29f set =0 above), see op1-camera-up-reloc-trap
    clsObj->fallDownLandingOffset[0] = 0.0f;
    clsObj->fallDownLandingOffset[1] = 0.0f;
    clsObj->fallDownLandingOffset[2] = 0.0f;
    store(clsObj->prevRootNodeQuat, VF00);  // sqc2 vf0
    clsObj->rootRotStatusValid = 0;
    clsObj->inertiaRotInterpMode = 0;
    clsObj->motionShiftFuncCount = 0;
    for (int k = 0; k < 8; ++k)
        clsObj->motionShiftFuncs[k] = 0;
    clsObj->positionMemoryInfo.linked = 0;
    clsObj->animSequenceThreadEntry = objDef->animSequenceThreadEntry;
    InitTwoWayLink(clsObj->positionMemoryInfo.link, reinterpret_cast<uint8_t*>(&clsObj->positionMemoryInfo.linked));
    clsObj->hitWaterSurface = 0;
    clsObj->waterIn = 0;
    reinterpret_cast<int32_t&>(clsObj->waterSurfaceY) = 0;
    reinterpret_cast<int32_t&>(clsObj->waterIntrusion) = 0;
    reinterpret_cast<int32_t&>(clsObj->waterDepth) = 0;
    store(clsObj->parentGeometryQuat, VF00);  // sqc2 vf0
    // IdentityQuaternion=(0,0,0,1); reloc-trap fix (decoded 0x40033000 = NaN garbage; true slot 0x40032ff0, arena unwired), see op1-camera-up-reloc-trap
    reinterpret_cast<int32_t&>(clsObj->rootRotDynamicsQuat[0]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootRotDynamicsQuat[1]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootRotDynamicsQuat[2]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootRotDynamicsQuat[3]) = 0x3f800000;  // 1.0f (w)
    // ZeroVector=(0,0,0,0); reloc-trap fix (decoded 0x40033040 = XUnitVector; true slot 0x40033030, arena unwired), see op1-camera-up-reloc-trap
    reinterpret_cast<int32_t&>(clsObj->requestedRootOffset[0]) = 0;
    reinterpret_cast<int32_t&>(clsObj->requestedRootOffset[1]) = 0;
    reinterpret_cast<int32_t&>(clsObj->requestedRootOffset[2]) = 0;
    reinterpret_cast<int32_t&>(clsObj->requestedRootOffset[3]) = 0;
    // ZeroVector=(0,0,0,0); reloc-trap fix (decoded 0x40033040 = XUnitVector; true slot 0x40033030, arena unwired), see op1-camera-up-reloc-trap
    reinterpret_cast<int32_t&>(clsObj->rootBasePos[0]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootBasePos[1]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootBasePos[2]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootBasePos[3]) = 0;
    // IdentityQuaternion=(0,0,0,1); reloc-trap fix (decoded 0x40033000 = NaN garbage; true slot 0x40032ff0, arena unwired), see op1-camera-up-reloc-trap
    reinterpret_cast<int32_t&>(clsObj->node0Quat[0]) = 0;
    reinterpret_cast<int32_t&>(clsObj->node0Quat[1]) = 0;
    reinterpret_cast<int32_t&>(clsObj->node0Quat[2]) = 0;
    reinterpret_cast<int32_t&>(clsObj->node0Quat[3]) = 0x3f800000;  // 1.0f (w)
    reinterpret_cast<int32_t&>(clsObj->radiconDeadZone) = 0;
    InitScriptControlButtonCallBack(reinterpret_cast<uint8_t*>(&clsObj->stagedScriptControlButton));
    InitScriptControlButtonCallBack(reinterpret_cast<uint8_t*>(&clsObj->scriptControlButton));
    clsObj->controlCallBackFunc = 0;
    clsObj->controlBypassFunc = 0;
    clsObj->afterMotOrientCallBackFunc = 0;
    reinterpret_cast<int32_t&>(clsObj->parentPlaneSlopeDegree) = 0;
    reinterpret_cast<int32_t&>(clsObj->parentPlaneSlopeAverage) = 0;
    clsObj->parentColAttr = 0;
    clsObj->lastParentColAttr = 0;
    reinterpret_cast<int32_t&>(clsObj->parentPlane[0]) = 0x00000000;  // YUnitVector.x = 0.0f
    reinterpret_cast<int32_t&>(clsObj->parentPlane[1]) = 0x3f800000;  // YUnitVector.y = 1.0f
    reinterpret_cast<int32_t&>(clsObj->parentPlane[2]) = 0x00000000;  // YUnitVector.z = 0.0f
    reinterpret_cast<int32_t&>(clsObj->parentPlane[3]) = 0x00000000;  // YUnitVector.w = 0.0f
    resetExpressionLocalHeightDiff(cls);

    // Retail copies the template as one 0x110-byte block at p_DE0 (0xE50): the image of preview
    // 0xD80..0xE8F under the reordered layout, with identities at +0x00/+0x10/+0x40/+0x50/+0xA0/+0xB0
    // (retail MANAGER 0x40243BFC, template 0x4031FAA0).
    {
        static const uint8_t charClassInitD80[0x110] = {
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0x3f,  // +000
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0x3f,  // +010
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +020
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +030
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0x3f,  // +040
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0x3f,  // +050
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +060
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +070
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +080
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +090
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0x3f,  // +0a0
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0x3f,  // +0b0
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +0c0
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +0d0
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +0e0
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +0f0
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +100
        };
        std::memcpy(reinterpret_cast<uint8_t*>(&clsObj->vColEdgeSearch), charClassInitD80, 0x110);
    }
    // The owner is the flag word (a1 from 0x4008F924 / 0x4008F990): a layout delete's
    // DeleteAllTwoWayLink clears it through 0x40270D70, retiring the ground reference.
    InitTwoWayLink(clsObj->vColFindInfo.link, reinterpret_cast<uint8_t*>(&clsObj->vColFindInfo.linked));
    InitTwoWayLink(clsObj->vColEdgeFindLink, reinterpret_cast<uint8_t*>(&clsObj->vColEdgeSearch.found));
    // The 0x60-byte template spans hColFindInfo (0x50) and hColDistance plus its pad (0x10).
    {
        static const uint8_t charClassInitEA0[0x60] = {
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0x3f,  // +000
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0x3f,  // +010
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +020
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +030
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +040
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +050
        };
        std::memcpy(&clsObj->hColFindInfo, charClassInitEA0, 0x60);
    }
    InitTwoWayLink(clsObj->hColFindInfo.link, reinterpret_cast<uint8_t*>(&clsObj->hColFindInfo.linked));
    // --- charClassInitF00 copy: cls+0xF00, 0x20 bytes ---
    {
        static const uint8_t charClassInitF00[0x20] = {
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0,     // +000
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0x3f,  // +010 {0,0,0,1}
        };
        std::memcpy(clsObj->nipPlaneStatus, charClassInitF00, 0x20);
    }
    clsObj->slideCornerHit = 0;
    clsObj->keepColHit = 0;  // 0x4008fa10, the jal's delay slot
    clsObj->keepColHitFromRecord = 0;
    InitTwoWayLink(reinterpret_cast<uint8_t*>(&clsObj->keepColHitLink),
                   reinterpret_cast<uint8_t*>(&clsObj->keepColHit));
    clsObj->chainFindInfo.linked = 0;
    clsObj->chainGroup = objDef->chainGroup;
    InitTwoWayLink(clsObj->chainFindInfo.link, reinterpret_cast<uint8_t*>(&clsObj->chainFindInfo.linked));
    clsObj->padControlEnable = 1;
    clsObj->additionMotionEnable = 1;
    {
        int32_t v = objDef->defaultControlMode;
        clsObj->prevControlMode = v;
        clsObj->controlMode = v;
    }
    reinterpret_cast<int32_t&>(clsObj->variablePlaybackRate) = 0x3f800000;  // the layout-class +0x174 field (gate)
    clsObj->controlTarget = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(objWords)));
    clsObj->controlledTarget = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(objWords)));
    clsObj->hasControlledTarget = 0;
    clsObj->slopeLimitEnable = 0;
    clsObj->variablePlayback = 0;
    clsObj->forceNoExpressionInterp = 0;
    InitDamageClass(&clsObj->damageClass);
    {
        int32_t motionKind = objDef->initialMotion;
        int32_t startTime = objDef->initialMotionStartTime;
        float frameF;
        if (motionKind == 0 || startTime == 0) {
            frameF = 0.0f;
        } else {
            int32_t frameRate = ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(motionKind))->frameRate;
            int32_t frames = GetMotionResourceOriginalFrames(
                motionKind + static_cast<int32_t>(offsetof(::manager::MotionKind, resource50)));
            // iosFloatModulo (fmod) returns a FRACTIONAL float in f0 — must NOT be int-truncated.
            frameF = ::kernel::iosFloatModulo(static_cast<float>(startTime * frameRate * 3) * 0.03333333f,
                                              static_cast<float>(frames));
            motionKind = objDef->initialMotion;
        }
        int32_t frameBits;
        std::memcpy(&frameBits, &frameF, sizeof(float));
        // The preview passed the setup block's I[9] float (+0x80) here; retail removed that field and
        // the callee never reads the argument (retail 0x40243DC4 passes the frame in f12 instead).
        InitAnimationClassWithFrame(0, frameBits, reinterpret_cast<int*>(&clsObj->animation.curAnimation),
                                    static_cast<intptr_t>(motionKind));
    }
    {
        int32_t curAnim = static_cast<int32_t>(clsObj->animation.curAnimation.addr);
        int32_t result = 0;
        if (curAnim != 0) {
            const uint32_t ref = static_cast<uint32_t>(curAnim) + 8u;
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            if (base != 0 && base != undef)
                result = static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                              tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize);
        }
        clsObj->curMotionRootDyn = result;
    }
    clsObj->rootDynKindReset = 0;
    CharaCtrlResetCtrlStatus(
        ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(static_cast<int32_t>(static_cast<uint32_t>(obj)))));
    InitAnimationClass(reinterpret_cast<int32_t*>(&clsObj->syncAddAnimation.curAnimation), 0);
    clsObj->syncMotionShifted = 0;
    reinterpret_cast<int32_t&>(clsObj->subGeometryScale) = 0x3f800000;
    if (clsObj->additionMotionCount != 0) {
        int32_t motionIndex = 0;
        int32_t changeRequests = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
            ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partitionHandle),
                                     static_cast<uint32_t>(clsObj->additionMotionCount << 3), 4u))));
        clsObj->additionMotionChangeRequests = changeRequests;
        clsObj->additionMotionNodeBuffers = changeRequests + clsObj->additionMotionCount * 4;
        int32_t motionBuf =
            static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(
                static_cast<::kernel::Partition>(partitionHandle),
                static_cast<uint32_t>((nodeCount * 0x10 + 0x80) * clsObj->additionMotionCount), 0x10u))));
        clsObj->additionMotions = motionBuf;
        motionBuf = motionBuf + clsObj->additionMotionCount * 0x80;
        if (0 < clsObj->additionMotionCount) {
            int32_t motionsBase = clsObj->additionMotions;
            while (true) {
                int32_t recOffset = motionIndex * 0x80;
                InitAnimationClass(
                    &ps2ptr<::manager::AdditionMotion>(static_cast<uint32_t>(motionsBase + recOffset))->curAnimation,
                    0);
                int32_t slotOffset = motionIndex * 4;
                motionIndex = motionIndex + 1;
                ps2ptr<::manager::AdditionMotion>(static_cast<uint32_t>(recOffset + clsObj->additionMotions))->state =
                    -2;
                *ps2ptr<int32_t>(static_cast<uint32_t>(
                    slotOffset + static_cast<int32_t>(clsObj->additionMotionNodeBuffers))) = motionBuf;
                motionBuf = motionBuf + nodeCount * 0x10;
                ::kernel::isysInitGroup(clsObj->additionMotions + recOffset);
                if (clsObj->additionMotionCount <= motionIndex)
                    break;
                motionsBase = clsObj->additionMotions;
            }
        }
    }
    if (hasCharClass) {
        objDef->layout.nodeCount = nodeCount;
    }
    InitLayoutObj(static_cast<int32_t>(static_cast<uint32_t>(obj)), def);
    // The HI16/LO16 pair at 0x40243F48 is the import MotRootDyn_DIRECTPLAY (decoded as page 0).
    if (static_cast<uint32_t>(clsObj->curMotionRootDyn) == MotRootDyn_DIRECTPLAY) {
        SetLayoutObjCollisionEnableFlag(static_cast<int32_t>(static_cast<uint32_t>(obj)), 0);
    }
    // copy cls+0xe0 vec4 -> cls+0x134
    reinterpret_cast<int32_t&>(clsObj->rootOffset[0]) = reinterpret_cast<int32_t&>(clsObj->scaledRootOffset[0]);
    reinterpret_cast<int32_t&>(clsObj->rootOffset[1]) = reinterpret_cast<int32_t&>(clsObj->scaledRootOffset[1]);
    reinterpret_cast<int32_t&>(clsObj->rootOffset[2]) = reinterpret_cast<int32_t&>(clsObj->scaledRootOffset[2]);
    reinterpret_cast<int32_t&>(clsObj->rootOffset[3]) = reinterpret_cast<int32_t&>(clsObj->scaledRootOffset[3]);
    // ZeroVector=(0,0,0,0); reloc-trap fix (decoded 0x40033040 = XUnitVector; true slot 0x40033030, arena unwired), see op1-camera-up-reloc-trap
    reinterpret_cast<int32_t&>(clsObj->rootDynamicsMove[0]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootDynamicsMove[1]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootDynamicsMove[2]) = 0;
    reinterpret_cast<int32_t&>(clsObj->rootDynamicsMove[3]) = 0;
    {
        ::manager::LayoutClass* lc = GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        charrootdyn_getRegularColFinderPosition(
            &clsObj->collisionFinderPos[0], cls,
            ps2ptr<const float>(static_cast<uint32_t>(static_cast<int32_t>(lc->quatPtr.addr))),
            ps2ptr<const float>(static_cast<uint32_t>(static_cast<int32_t>(lc->posPtr.addr))));
        // Note: decompile passes the *values* at lc+0x13c and lc+0x134 directly as args 3/4.
        int32_t* prevPosWords = ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(lc->prevPosPtr.addr)));
        int32_t* posWords = ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(clsObj->layout.posPtr.addr)));
        clsObj->rootFitApplied = 0;
        reinterpret_cast<int32_t&>(clsObj->prevPrevPos[0]) = prevPosWords[0];
        reinterpret_cast<int32_t&>(clsObj->prevPrevPos[1]) = prevPosWords[1];
        reinterpret_cast<int32_t&>(clsObj->prevPrevPos[2]) = prevPosWords[2];
        reinterpret_cast<int32_t&>(clsObj->prevPrevPos[3]) = prevPosWords[3];
        clsObj->suspensionVelocity = 0.0f;
        reinterpret_cast<int32_t&>(clsObj->suspensionRootDelta) = 0;
        reinterpret_cast<int32_t&>(clsObj->suspensionRootPos[0]) = posWords[0];
        reinterpret_cast<int32_t&>(clsObj->suspensionRootPos[1]) = posWords[1];
        reinterpret_cast<int32_t&>(clsObj->suspensionRootPos[2]) = posWords[2];
        reinterpret_cast<int32_t&>(clsObj->suspensionRootPos[3]) = posWords[3];
    }
    if (objDef->charClassRec != 0) {
        clsObj->suspensionRootPos[1] =
            clsObj->suspensionRootPos[1] -
            ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(clsObj->skeleton))->rootOffset[1];
        int32_t entryCount;
        {
            const uint32_t ref = static_cast<uint32_t>(classDefAddr) +
                                 static_cast<uint32_t>(offsetof(::manager::CharacterClassDef, expressionDataPointsRef));
            const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
            const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
            entryCount =
                (base != 0 && base != undef) ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->count) : 0;
        }
        if (entryCount != 0) {
            int32_t* dstWords = ps2ptr<int32_t>(
                static_cast<uint32_t>(static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
                    ::kernel::iosMallocAlign(static_cast<::kernel::Partition>(partitionHandle),
                                             static_cast<uint32_t>(entryCount << 4), 0x10u))))));
            int32_t* posWords =
                ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(clsObj->layout.posPtr.addr)));
            clsObj->expressionDataPoints =
                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(dstWords)));
            int32_t a = posWords[0], c = posWords[2], d = posWords[3];
            while (entryCount = entryCount - 1, entryCount != -1) {
                dstWords[0] = a;
                dstWords[1] = 0;
                dstWords[2] = c;
                dstWords[3] = d;
                dstWords = dstWords + 4;
            }
        }
    }
    {
        int32_t nodeIdx = 1;
        if (1 < nodeCount) {
            int32_t nodeMatrices = static_cast<int32_t>(clsObj->layout.nodeMatrices2.addr);
            while (true) {
                int32_t matrixOfs = nodeIdx * 0x40;
                nodeIdx = nodeIdx + 1;
                ::kernel::iosCopyMatrix(
                    *ps2ptr<::kernel::Mat4>(static_cast<uint32_t>(nodeMatrices + matrixOfs)),
                    *ps2ptr<const ::kernel::Mat4>(static_cast<uint32_t>(
                        nodeMatrices)));  // iosCopyMatrix: broadcast node[0] matrix (src=*reinterpret_cast<int32_t*>(cls + 0x158))
                if (nodeCount <= nodeIdx)
                    break;
                nodeMatrices = static_cast<int32_t>(clsObj->layout.nodeMatrices2.addr);
            }
        }
    }
    UpdateLayoutClassGeometry((&clsObj->layout));

    // ===================== BLOCK 4: per-node mat4*mat4 =====================
    // Inlined twice in the binary (0x4008FDF0, 0x4008FEF0): node[n] = node57[n] * inv[n].
    if ((clsObj->layout.matrixFlags & ::manager::kLayoutNodeSkin) != 0) {
        for (int32_t n = 0; n < clsObj->layout.nbNodes; ++n) {
            const int32_t o = n * 0x40;
            uint8_t* dst =
                ps2ptr<uint8_t>(static_cast<uint32_t>(o + static_cast<int32_t>(clsObj->layout.nodeMatrices8.addr)));
            const uint8_t* A =
                ps2ptr<uint8_t>(static_cast<uint32_t>(o + static_cast<int32_t>(clsObj->layout.nodeMatrices4.addr)));
            const uint8_t* B =
                ps2ptr<uint8_t>(static_cast<uint32_t>(o + static_cast<int32_t>(clsObj->initialInverseMatrices.addr)));
            const vec4f r0 = load(A + 0), r1 = load(A + 16), r2 = load(A + 32), r3 = load(A + 48);
            vec4f b0 = load(B + 0), b1 = load(B + 16), b2 = load(B + 32), b3 = load(B + 48);
            b0 = vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(r0, b0), r1, b0), r2, b0), r3, b0);
            b1 = vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(r0, b1), r1, b1), r2, b1), r3, b1);
            b2 = vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(r0, b2), r1, b2), r2, b2), r3, b2);
            b3 = vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(r0, b3), r1, b3), r2, b3), r3, b3);
            store(dst + 0, b0);
            store(dst + 16, b1);
            store(dst + 32, b2);
            store(dst + 48, b3);
        }
    }

    {
        uint8_t matrixFlags = clsObj->layout.matrixFlags;
        int32_t* prevPosWords;
        if ((matrixFlags & ::manager::kLayoutNodeQuats) == 0) {
            prevPosWords = ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(clsObj->layout.prevPosPtr.addr)));
        } else {
            int32_t* src = ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(clsObj->layout.nodeQuats.addr)));
            reinterpret_cast<int32_t&>(clsObj->node0Quat[0]) = src[0];
            reinterpret_cast<int32_t&>(clsObj->node0Quat[1]) = src[1];
            reinterpret_cast<int32_t&>(clsObj->node0Quat[2]) = src[2];
            reinterpret_cast<int32_t&>(clsObj->node0Quat[3]) = src[3];
            prevPosWords = ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(clsObj->layout.prevPosPtr.addr)));
        }
        reinterpret_cast<int32_t&>(clsObj->prevPrevPos[0]) = prevPosWords[0];
        reinterpret_cast<int32_t&>(clsObj->prevPrevPos[1]) = prevPosWords[1];
        reinterpret_cast<int32_t&>(clsObj->prevPrevPos[2]) = prevPosWords[2];
        reinterpret_cast<int32_t&>(clsObj->prevPrevPos[3]) = prevPosWords[3];
    }
    UpdateLayoutClassPastGeometry((&clsObj->layout));
    // copy cls+300 vec4 -> cls+0x130 (low 2 ints from +300, high from cls+0x12e/0x12f)
    reinterpret_cast<int32_t&>(clsObj->prevCollisionFinderPos[0]) =
        reinterpret_cast<int32_t&>(clsObj->collisionFinderPos[0]);
    reinterpret_cast<int32_t&>(clsObj->prevCollisionFinderPos[1]) =
        reinterpret_cast<int32_t&>(clsObj->collisionFinderPos[1]);
    reinterpret_cast<int32_t&>(clsObj->prevCollisionFinderPos[2]) =
        reinterpret_cast<int32_t&>(clsObj->collisionFinderPos[2]);
    reinterpret_cast<int32_t&>(clsObj->prevCollisionFinderPos[3]) =
        reinterpret_cast<int32_t&>(clsObj->collisionFinderPos[3]);
    UpdateLayoutClassGeometry((&clsObj->layout));

    // ===================== BLOCK 5: per-node mat4*mat4 (again) =============
    if ((clsObj->layout.matrixFlags & ::manager::kLayoutNodeSkin) != 0) {
        for (int32_t n = 0; n < clsObj->layout.nbNodes; ++n) {
            const int32_t o = n * 0x40;
            uint8_t* dst =
                ps2ptr<uint8_t>(static_cast<uint32_t>(o + static_cast<int32_t>(clsObj->layout.nodeMatrices8.addr)));
            const uint8_t* A =
                ps2ptr<uint8_t>(static_cast<uint32_t>(o + static_cast<int32_t>(clsObj->layout.nodeMatrices4.addr)));
            const uint8_t* B =
                ps2ptr<uint8_t>(static_cast<uint32_t>(o + static_cast<int32_t>(clsObj->initialInverseMatrices.addr)));
            const vec4f r0 = load(A + 0), r1 = load(A + 16), r2 = load(A + 32), r3 = load(A + 48);
            vec4f b0 = load(B + 0), b1 = load(B + 16), b2 = load(B + 32), b3 = load(B + 48);
            b0 = vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(r0, b0), r1, b0), r2, b0), r3, b0);
            b1 = vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(r0, b1), r1, b1), r2, b1), r3, b1);
            b2 = vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(r0, b2), r1, b2), r2, b2), r3, b2);
            b3 = vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(r0, b3), r1, b3), r2, b3), r3, b3);
            store(dst + 0, b0);
            store(dst + 16, b1);
            store(dst + 32, b2);
            store(dst + 48, b3);
        }
    }

    {
        uint8_t matrixFlags = clsObj->layout.matrixFlags;
        int32_t* quatWords;
        if ((matrixFlags & ::manager::kLayoutNodeQuats) == 0) {
            quatWords = ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(clsObj->layout.quatPtr.addr)));
        } else {
            int32_t* src = ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(clsObj->layout.nodeQuats.addr)));
            reinterpret_cast<int32_t&>(clsObj->node0Quat[0]) = src[0];
            reinterpret_cast<int32_t&>(clsObj->node0Quat[1]) = src[1];
            reinterpret_cast<int32_t&>(clsObj->node0Quat[2]) = src[2];
            reinterpret_cast<int32_t&>(clsObj->node0Quat[3]) = src[3];
            quatWords = ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(clsObj->layout.quatPtr.addr)));
        }
        reinterpret_cast<int32_t&>(clsObj->rootQuaternion[0]) = quatWords[0];
        reinterpret_cast<int32_t&>(clsObj->rootQuaternion[1]) = quatWords[1];
        reinterpret_cast<int32_t&>(clsObj->rootQuaternion[2]) = quatWords[2];
        reinterpret_cast<int32_t&>(clsObj->rootQuaternion[3]) = quatWords[3];
        reinterpret_cast<int32_t&>(clsObj->interpRootQuat[0]) = quatWords[0];
        reinterpret_cast<int32_t&>(clsObj->interpRootQuat[1]) = quatWords[1];
        reinterpret_cast<int32_t&>(clsObj->interpRootQuat[2]) = quatWords[2];
        reinterpret_cast<int32_t&>(clsObj->interpRootQuat[3]) = quatWords[3];
        reinterpret_cast<int32_t&>(clsObj->gazeRootQuat[0]) = quatWords[0];
        reinterpret_cast<int32_t&>(clsObj->gazeRootQuat[1]) = quatWords[1];
        reinterpret_cast<int32_t&>(clsObj->gazeRootQuat[2]) = quatWords[2];
        reinterpret_cast<int32_t&>(clsObj->gazeRootQuat[3]) = quatWords[3];
    }
    store(clsObj->rootQuatOffset, VF00);
    store(clsObj->unused_4A0, VF00);
    store(clsObj->blendedGazeQuat, VF00);
    clsObj->hasMotionRootDir = 0;
    store(clsObj->rootShiftBlendQuat, VF00);
    {
        int32_t* posWords = ps2ptr<int32_t>(static_cast<uint32_t>(static_cast<int32_t>(clsObj->layout.posPtr.addr)));
        clsObj->hitGround = 0;
        clsObj->lostGround = 0;
        clsObj->inFreeFall = 0;
        reinterpret_cast<int32_t&>(clsObj->fallDownDamage) = 0;
        int32_t a = posWords[0], b = posWords[1], c = posWords[2], d = posWords[3];
        reinterpret_cast<int32_t&>(clsObj->fallDistance) = 0;
        reinterpret_cast<int32_t&>(clsObj->fallDownTopPos[0]) = a;
        reinterpret_cast<int32_t&>(clsObj->fallDownTopPos[1]) = b;
        reinterpret_cast<int32_t&>(clsObj->fallDownTopPos[2]) = c;
        reinterpret_cast<int32_t&>(clsObj->fallDownTopPos[3]) = d;
    }
    ::kernel::isysInitGroup((static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cls))) +
                             static_cast<int>(offsetof(::manager::CharacterClass, ctrlRelationInfos))));
    ::kernel::isysInitGroup((static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cls))) +
                             static_cast<int>(offsetof(::manager::CharacterClass, motSyncAnimGroup))));
    ::kernel::isysInitGroup((static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cls))) +
                             static_cast<int>(offsetof(::manager::CharacterClass, motChangeSyncAnimGroup))));
    // Retail calls no SetCharacterObjDemoMotionMode here (preview 0x40090050 did), only its demo-motion
    // reset, inline (retail 0x40244324..0x4024436C): the motion fields the call reads are not set yet.
    {
        const uint32_t o = static_cast<uint32_t>(obj);
        const uint8_t t = ps2ptr<::kernel::IsysObj>(o)->type;
        if (t == ::kernel::kScriptCharObj || t == ::kernel::kScriptLwsOrientObj) {
            ::manager::CharacterClass* const c2 = ps2ptr<::manager::CharacterClass>(
                o + offsetof(::manager::ScriptCharObj, scriptCharacter20.character70));
            c2->demoMotionMode = 0;
            const uint32_t skel = static_cast<uint32_t>(c2->skeleton);
            std::memcpy(c2->motionInterpRootOfs, ::ZeroPoint, 16);
            if (skel)
                std::memcpy(&c2->motionInterpRootOfs[1], &ps2ptr<::manager::SkeletonRec>(skel)->rootOffset[1], 4);
        }
    }
    clsObj->crossfadeMotionListRef = objDef->crossfadeMotionListRef;
    clsObj->subAnimationListRef = objDef->subAnimationListRef;
    clsObj->motionShiftListRef = objDef->motionShiftListRef;
    clsObj->initialMotionRef = objDef->initialMotionRef;
    clsObj->syncMotionListRef = objDef->syncMotionListRef;
    InitViewIntervalClip(clsObj);
    // the binary zeroes these from the last down (count 4..-1)
    for (int k = 0; k < 5; ++k)
        clsObj->scriptSwitches[k] = 0;
    {
        const uint32_t ref = static_cast<uint32_t>(classDefAddr) +
                             static_cast<uint32_t>(offsetof(::manager::CharacterClassDef, defaultControlModeRef));
        const ::kernel::ps2mem::BackRef<void> tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t base = tag.back() != 0 ? *ps2ptr<uint32_t>(ref - tag.back()) : 0u;
        int32_t controlModeRec =
            (base != 0 && base != undef)
                ? static_cast<int32_t>(ps2ptr<::kernel::SheetHeader>(base)->dataAdrs +
                                       tag.index() * ps2ptr<::kernel::SheetHeader>(base)->type->recordSize)
                : 0;
        if (controlModeRec == 0) {
            controlModeRec = objDef->defaultControlMode;
        }
        clsObj->defaultControlMode = controlModeRec;
    }
    clsObj->defaultMotion = objDef->defaultMotion;
    clsObj->freezeBossFlag = 0;
    clsObj->unused_2B8 = 0;
    clsObj->unused_2BC = 0;
    clsObj->unused_2C4 = 0;
    clsObj->unused_2C0 = 0;

    int32_t skeletonRec = clsObj->skeleton;
    if (objDef->charClassRec != 0) {
        if (skeletonRec != 0) {
            int32_t skelNodeCount = ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(skeletonRec))->nodeCount;
            int32_t nodeIdx = 0;
            if (0 < skelNodeCount) {
                do {
                    int32_t wordOfs = nodeIdx * 4;
                    nodeIdx = nodeIdx + 1;
                    *ps2ptr<int32_t>(static_cast<uint32_t>(wordOfs + clsObj->ikNodeInterpWeights)) = 0;
                    *ps2ptr<int32_t>(static_cast<uint32_t>(wordOfs + clsObj->ikNodeInterpFrames)) = 0;
                } while (nodeIdx < skelNodeCount);
                skeletonRec = clsObj->skeleton;
            }
            if (skeletonRec != 0) {
                int32_t ikLeft = ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(skeletonRec))->ikCount - 1;
                int32_t ikAddr = clsObj->ikInfos;
                if (ikLeft != -1) {
                    do {
                        ikLeft = ikLeft - 1;
                        ::manager::MotionIkInfo* const ik =
                            ps2ptr<::manager::MotionIkInfo>(static_cast<uint32_t>(ikAddr));
                        ik->settled = 0;
                        ik->settleTime = 0;
                        ik->settleTimeRate = 0x3f800000;
                        ik->angleFadeTime = 0;
                        ik->grounded = 0;
                        ik->landingWobbleTime = 0x42c80000;  // 100.0f
                        ik->angle = 0;
                        ikAddr = ikAddr + 0xd0;
                    } while (ikLeft != -1);
                    skeletonRec = clsObj->skeleton;
                }
                if (skeletonRec != 0) {
                    int32_t cnt = ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(skeletonRec))->ikCount;
                    int32_t nodeIdx = 0;
                    if (0 < cnt) {
                        do {
                            int32_t quadOfs = nodeIdx * 0x10;
                            store(ps2ptr<uint8_t>(static_cast<uint32_t>(quadOfs + clsObj->optionNodeQuaternions)),
                                  VF00);  // sqc2 vf0
                            nodeIdx = nodeIdx + 1;
                            int32_t* p =
                                ps2ptr<int32_t>(static_cast<uint32_t>(quadOfs + clsObj->motionInterpNodePositions));
                            // ZeroPoint = (0,0,0,1); reloc-trap fix (decoded 0x40033080 = wrong slot), see op1-camera-up-reloc-trap
                            p[0] = 0;
                            p[1] = 0;
                            p[2] = 0;
                            p[3] = 0x3f800000;  // 1.0f
                        } while (nodeIdx < cnt);
                    }
                }
            }
        }
        // LAB_40240228: second geometry loop (cls is the type-resolved class = cls)
        int32_t ikLeft = ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(clsObj->skeleton))->ikCount;
        if (ikLeft < 1) {
            skeletonRec = clsObj->skeleton;
        } else {
            int32_t ikOfs = 0;
            do {
                ikLeft = ikLeft - 1;
                int32_t a = reinterpret_cast<int32_t&>(clsObj->rootBasePos[0]),
                        b = reinterpret_cast<int32_t&>(clsObj->rootBasePos[1]),
                        c = reinterpret_cast<int32_t&>(clsObj->rootBasePos[2]),
                        d = reinterpret_cast<int32_t&>(clsObj->rootBasePos[3]);
                int32_t ikAddr = clsObj->ikInfos + ikOfs;
                ikOfs = ikOfs + 0xd0;
                ::manager::MotionIkInfo* const ik = ps2ptr<::manager::MotionIkInfo>(static_cast<uint32_t>(ikAddr));
                ik->easedHitPos[0] = a;
                ik->easedHitPos[1] = b;
                ik->easedHitPos[2] = c;
                ik->easedHitPos[3] = d;
                // IdentityQuaternion=(0,0,0,1); reloc-trap fix (decoded 0x40033000 = NaN garbage; true slot 0x40032ff0, arena unwired), see op1-camera-up-reloc-trap
                ik->currentQuat[0] = 0;
                ik->currentQuat[1] = 0;
                ik->currentQuat[2] = 0;
                ik->currentQuat[3] = 0x3f800000;  // 1.0f (w)
            } while (ikLeft != 0);
            skeletonRec = clsObj->skeleton;
        }
        // RETAIL: the per-leg 0x50 blocks (p_328, absent unless the class def asks for them) and their
        // state bytes (p_32C, -1 = not seeded). The block pointer is never advanced, so only block 0 is set.
        const int32_t optionNodeCount = ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(skeletonRec))->ikCount;
        const uint32_t legBlk = static_cast<uint32_t>(clsObj->legIkBlocks);
        if (legBlk != 0 && 0 < optionNodeCount) {
            ::manager::LegIkBlock* const blk = ps2ptr<::manager::LegIkBlock>(legBlk);
            for (int32_t i = optionNodeCount; i != 0; --i) {
                std::memcpy(blk->legPos, ::ZeroPoint, 16);
                std::memcpy(blk->curveCtrlStart, ::ZeroVector, 16);
                std::memcpy(blk->curveCtrlEnd, ::ZeroVector, 16);
                blk->lift = -1.0f;
                std::memcpy(blk->groundHit, ::ZeroPoint, 16);
            }
        }
        for (int32_t i = 0; i < optionNodeCount; ++i)
            *ps2ptr<int8_t>(clsObj->legIkStates + static_cast<uint32_t>(i)) = -1;
    }

    {
        uint8_t frameParity =
            static_cast<uint8_t>((static_cast<std::uint8_t>(clsObj->interpNodePositionsParity) + 1u) & 1);
        clsObj->interpNodePositionsParity = frameParity;
        int32_t curPositions, lastPositions;
        if (frameParity == 0) {
            curPositions = clsObj->interpNodePositionsBuf0;
            lastPositions = clsObj->interpNodePositionsBuf1;
        } else {
            curPositions = clsObj->interpNodePositionsBuf1;
            lastPositions = clsObj->interpNodePositionsBuf0;
        }
        clsObj->motionInterpNodePositions = curPositions;
        clsObj->motionInterpNodeLastPositions = lastPositions;
    }
    int32_t finalSel = 0;
    if (objDef->charClassRec != 0 && skeletonRec != 0) {
        int32_t cnt = ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(skeletonRec))->ikCount;
        int32_t nodeIdx = 0;
        if (0 < cnt) {
            do {
                int32_t quadOfs = nodeIdx * 0x10;
                store(ps2ptr<uint8_t>(static_cast<uint32_t>(quadOfs + clsObj->optionNodeQuaternions)),
                      VF00);  // sqc2 vf0
                nodeIdx = nodeIdx + 1;
                int32_t* p = ps2ptr<int32_t>(static_cast<uint32_t>(quadOfs + clsObj->motionInterpNodePositions));
                // ZeroPoint = (0,0,0,1); reloc-trap fix (decoded 0x40033080 = wrong slot), see op1-camera-up-reloc-trap
                p[0] = 0;
                p[1] = 0;
                p[2] = 0;
                p[3] = 0x3f800000;  // 1.0f
            } while (nodeIdx < cnt);
            skeletonRec = clsObj->skeleton;
        }
    }
    if (skeletonRec == 0) {
        finalSel = clsObj->subAnimationListRef;
    } else {
        int32_t cnt = ps2ptr<::manager::SkeletonRec>(static_cast<uint32_t>(skeletonRec))->ikCount;
        if (cnt < 1) {
            finalSel = clsObj->subAnimationListRef;
        } else {
            int32_t boolOfs = 0;
            int32_t boolInfo = clsObj->optionNodeParentInfos;
            while (true) {
                cnt = cnt - 1;
                boolInfo = boolInfo + boolOfs;
                boolOfs = boolOfs + 3;
                InitMotionBoolInfo(ps2ptr<uint8_t>(static_cast<uint32_t>(boolInfo)));
                if (cnt == 0)
                    break;
                boolInfo = clsObj->optionNodeParentInfos;
            }
            finalSel = clsObj->subAnimationListRef;
        }
    }
    OptimizeMotionOrient(ps2ptr<int32_t>(static_cast<uint32_t>(finalSel)));
    OptimizeMotionOrient(ps2ptr<int32_t>(static_cast<uint32_t>(clsObj->motionShiftListRef)));
    {
        int32_t entryCount = defRec118->motShiftCallBackMaxEntry;
        clsObj->motShiftCallBackMaxEntry = entryCount;
        if (entryCount == 0) {
            clsObj->motShiftCallBackEntries = 0;
        } else {
            int32_t* entryWords = ps2ptr<int32_t>(static_cast<uint32_t>(
                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(
                    static_cast<::kernel::Partition>(partitionHandle), static_cast<uint32_t>(entryCount << 4), 4u))))));
            entryCount = clsObj->motShiftCallBackMaxEntry;
            clsObj->motShiftCallBackEntries =
                static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(entryWords)));
            int32_t entryIdx = 0;
            if (0 < entryCount) {
                do {
                    entryIdx = entryIdx + 1;
                    entryWords[0] = 0;
                    entryWords[1] = 0;
                    entryWords[2] = 0;
                    entryWords[3] = 0;
                    entryWords = entryWords + 4;
                } while (entryIdx < entryCount);
            }
        }
    }
    // InitJudgeVolumeClass: a2 IS the partition (binary alloc a0 = incoming a2).
    InitJudgeVolumeClass(reinterpret_cast<int32_t*>(&clsObj->judgeVolumeClass[0]), &defRec118->judgeVolumeResource,
                         static_cast<int32_t>(partitionHandle));
    clsObj->preprocessDone = 0;
    clsObj->checkAreaExist = 1;
    return 1;
}
