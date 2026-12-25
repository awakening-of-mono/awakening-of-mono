#include "../../gamecore/player/coop_player_backend.h"  // coopRunBeamRelease
namespace manager {
// Inline-latent fwd decls: must match the manager/unknown/func_0x402d8* definitions on signature and inline-ness.
inline void registerSheetTypeDescriptor(std::int32_t xffData, std::int32_t typeIndex);
inline void ensureSheetRegistry(std::int32_t xffData, std::int32_t typeIndex, std::int32_t maxType);
inline std::int32_t streamOneLayoutBindAsset(std::int32_t xffData, std::int32_t linkParam, std::int32_t typeIndex);
inline std::int32_t rootSegmentLoadCallback(std::int32_t xffData, std::int32_t linkParam, std::int32_t typeIndex);
inline std::int32_t nameTableLoadCallback(std::int32_t xffData, std::int32_t linkParam, std::int32_t typeIndex);
}  // namespace manager
extern "C" std::int32_t aomcc_sheet_execLoadCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1,
                                                     std::int32_t a2) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::registerSheetTypeDescriptor:  // .bss + A3E4, per-record registrar (void, 2 args)
        ::manager::registerSheetTypeDescriptor(a0, a1);
        return 0;
    case fn::manager::ensureSheetRegistry:  // .bss + A3E0, registry allocator (void, 3 args)
        ::manager::ensureSheetRegistry(a0, a1, a2);
        return 0;
    case fn::manager::streamOneLayoutBindAsset:  // .bss + A3CC, segment load callback
        return ::manager::streamOneLayoutBindAsset(a0, a1, a2);
    case fn::manager::rootSegmentLoadCallback:  // .bss + A3CC, root-segment load callback
        return ::manager::rootSegmentLoadCallback(a0, a1, a2);
    case fn::manager::nameTableLoadCallback:  // .bss + A3DC, name-table load callback
        return ::manager::nameTableLoadCallback(a0, a1, a2);
    default:
        ::kernel::name_registry::missingFunction("sheet load callback", ps2CodeWord, "(a0=0x%08x a1=0x%08x a2=0x%08x)",
                                                 static_cast<unsigned>(a0), static_cast<unsigned>(a1),
                                                 static_cast<unsigned>(a2));
        return 0;
    }
}

namespace manager {
// Inline-latent fwd decls, same rule as above.
inline void sheetFileMapLoadCallback(std::int32_t stream);
inline void sheetFileBootDataCallback(std::int32_t stream);
inline void sheetFsLoadSegmentIndexDone(std::int32_t stream);
inline void sheetFsLoadRootSegmentDone(std::int32_t stream);
inline void sheetFsLoadStageTexDone(std::int32_t stream);
}  // namespace manager
extern "C" void aomcc_sheet_execCompletionCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::sheetFileMapLoadCallback:  // sheetFsLoadMap completion (map-file load)
        ::manager::sheetFileMapLoadCallback(a0);
        return;
    case fn::manager::sheetFileBootDataCallback:  // sheetFsLoadBootData completion (boot-data reader)
        ::manager::sheetFileBootDataCallback(a0);
        return;
    case fn::manager::sheetFsLoadSegmentIndexDone:  // sheetFsLoadSegmentIndex completion (a1 = 1)
        ::manager::sheetFsLoadSegmentIndexDone(a0);
        return;
    case fn::manager::sheetFsLoadRootSegmentDone:  // sheetFsLoadRootSegment completion (a1 = 1)
        ::manager::sheetFsLoadRootSegmentDone(a0);
        return;
    case fn::manager::sheetFsLoadStageTexDone:  // sheetFsLoadStageTex completion (a1 = 0)
        ::manager::sheetFsLoadStageTexDone(a0);
        return;
    default:
        ::kernel::name_registry::missingFunction("sheet completion callback", ps2CodeWord, "(a0=0x%08x a1=0x%08x)",
                                                 static_cast<unsigned>(a0), static_cast<unsigned>(a1));
        return;
    }
}

namespace manager {
// Inline-latent fwd decls -- same rule as the sheet seams above.
inline std::int32_t initLoadObjEditWork(std::int32_t sheetHandle, std::int32_t, std::int32_t size);
inline std::int32_t loadCdWinTexFile(std::int32_t sheetHandle, std::int32_t, std::int32_t size);
inline std::int32_t loadCdNfbFile(std::int32_t sheetHandle, std::int32_t, std::int32_t size);
inline std::int32_t svdLoadFile(std::uint8_t* file, std::int32_t, std::int32_t size);
inline std::int32_t adpcmLoadStsFile(std::int32_t sheetEntry, std::int32_t, std::int32_t size);
inline void* seLoadHDFile(int32_t fileCtx, int32_t, int32_t hdSize);
inline ::kernel::SndVabSlot* seLoadBDFile(int32_t sheetFileId, int32_t, int32_t byteSize);
inline std::int32_t loadCdNtoFile(std::int32_t sheetHandle, std::int32_t, std::int32_t size);
inline int32_t loadCdNmoFile(int32_t sheetHandle, int32_t, int32_t size);
inline int32_t loadCdColResFile(int32_t sheetHandle, int32_t, int32_t size);
inline int32_t loadCdNsoFile(int32_t sheetHandle, int32_t, int32_t size);
inline int32_t loadCdXffFile(int32_t sheetHandle, int32_t, int32_t size);
inline int32_t loadCdMotionFile(int32_t sheetHandle, int32_t, int32_t size);
inline void initAnimDefSeg(int32_t seg);
inline int32_t load_npe_file_main(int32_t sheetHandle, int32_t, int32_t size);
inline int32_t load_npe_file_sub(int32_t sheetHandle, int32_t, int32_t size);
inline void add_particle_segment(int32_t descriptor);
inline void initmanagerPartitionConf(std::int32_t config);
inline void scriptIntrSegInit();
inline void skelSegInit(int skelSheet);
inline void setDefaultMenuControlButton();
inline void add_wind_segment();
inline void debugCreateAnimObjSegmentDisp();
inline void debugCreateAnimObjSegmentDefDisp();
inline void* loadPathData(void* source, int32_t param2, int32_t size);
inline void add_camera_lws_animation_segment();
inline void initFsEffect(std::uint8_t* effectDescriptor);
inline void initFogEffect(const ::kernel::SheetHeader* segment);
inline void initLwsOriDefSeg(int32_t segment);
inline void init_col_attr_table_segment(int32_t seg);
}  // namespace manager
namespace gamecore {
inline void initStageLayout();
inline void initStageAlignParam(void* stageDesc);
inline void initWorldLayout(uint32_t sheetSegHeader);
inline void initGameObject(int gameObjectSheet);
inline void initSavePoint(void);
inline void setDefaultPlayerControlButton(std::uint64_t buttonSheet);
inline void initAdpcmOrient();
inline void initAdpcmPackage(uint8_t* packageSheet);
inline void initSlowObject(int objSheet);
}  // namespace gamecore
// The three camera seg-init bodies are defined at global scope (gamecore_active.h includes their
// files outside any namespace).
inline void add_camera_mode_manager_segment(int32_t segmentPtr);
inline void add_camera_mode_common_param_segment(void* segment);
inline void add_camera_vs_ofst_cntrl_param_segment(int32_t segmentPtr);
extern "C" std::int32_t aomcc_sheet_execEntryLoadCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1,
                                                          std::int32_t a2) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::initLoadObjEditWork:  // _EditWorkDefaultFile / _SpecialEffect / _ScriptCharObjDef
        return ::manager::initLoadObjEditWork(a0, a1, a2);
    case fn::manager::loadCdWinTexFile:  // _FontTexDef entry 0
        return ::manager::loadCdWinTexFile(a0, a1, a2);
    case fn::manager::loadCdNfbFile:  // _FontTexDef entry 1
        return ::manager::loadCdNfbFile(a0, a1, a2);
    case fn::manager::svdLoadFile:  // _ShockFile
        return ::manager::svdLoadFile(
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))), a1, a2);
    case fn::manager::adpcmLoadStsFile:  // _AdpcmFile
        return ::manager::adpcmLoadStsFile(a0, a1, a2);
    case fn::manager::seLoadHDFile:  // _SeFile: the VAB slot (0x400BE158 table) is the word
        return static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::seLoadHDFile(a0, a1, a2)));
    case fn::manager::seLoadBDFile:  // _SeFile: the same slot, now holding the BD, or 0
        return static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::seLoadBDFile(a0, a1, a2)));
    case fn::manager::loadCdNtoFile:  // texture defs
        return ::manager::loadCdNtoFile(a0, a1, a2);
    case fn::manager::loadCdNmoFile:  // model defs
        return ::manager::loadCdNmoFile(a0, a1, a2);
    case fn::manager::loadCdColResFile:  // collision-resource defs
        return ::manager::loadCdColResFile(a0, a1, a2);
    case fn::manager::loadCdNsoFile:  // shadow defs (type 116)
        return ::manager::loadCdNsoFile(a0, a1, a2);
    case fn::manager::loadCdXffFile:  // skeleton defs (type 114)
        return ::manager::loadCdXffFile(a0, a1, a2);
    case fn::manager::loadCdMotionFile:  // motion defs
        return ::manager::loadCdMotionFile(a0, a1, a2);
    case fn::manager::load_npe_file_main:  // particle (NPE) defs, emitter +0x0C
        return ::manager::load_npe_file_main(a0, a1, a2);
    case fn::manager::load_npe_file_sub:  // particle (NPE) defs, emitter +0x1C
        return ::manager::load_npe_file_sub(a0, a1, a2);
    case fn::manager::loadPathData:  // path defs
        return static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(::manager::loadPathData(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))), a1, a2)));
    default:
        ::kernel::name_registry::missingFunction("sheet class load", ps2CodeWord, "(a0=0x%08x a2=0x%08x)",
                                                 static_cast<unsigned>(a0), static_cast<unsigned>(a2));
        return 0;
    }
}
extern "C" void aomcc_sheet_execSegInitCallback(std::uint32_t ps2CodeWord, std::int32_t a0) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::initmanagerPartitionConf:  // _PartitionConf (type 22)
        ::manager::initmanagerPartitionConf(a0);
        return;
    case fn::manager::scriptIntrSegInit:  // _ScrIntrDef (type 110)
        ::manager::scriptIntrSegInit();
        return;
    case fn::manager::skelSegInit:  // _SkelObjDef (type 114)
        ::manager::skelSegInit(a0);
        return;
    case fn::gamecore::initStageLayout:  // _EditWorkDefaultFile (type 167), _StageLayout
        ::gamecore::initStageLayout();
        return;
    case fn::gamecore::initWorldLayout:  // _WorldLayout (type 16)
        ::gamecore::initWorldLayout(static_cast<std::uint32_t>(a0));
        return;
    case fn::gamecore::initSlowObject:  // _SlowObjDef (type 20)
        ::gamecore::initSlowObject(a0);
        return;
    case fn::gamecore::initStageAlignParam:  // _StageAlignParam (type 5)
        ::gamecore::initStageAlignParam(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::initSavePoint:  // _SavePoint (type 232)
        ::gamecore::initSavePoint();
        return;
    case fn::gamecore::setDefaultPlayerControlButton:  // _PlayerControlButtonContext (type 236)
        ::gamecore::setDefaultPlayerControlButton(static_cast<std::uint64_t>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::manager::setDefaultMenuControlButton:  // _MenuControlButtonContext (type 237)
        ::manager::setDefaultMenuControlButton();
        return;
    case fn::gamecore::add_camera_mode_manager_segment:  // camera_mode_manager_def (type 140)
        ::add_camera_mode_manager_segment(a0);
        return;
    case fn::gamecore::add_camera_mode_common_param_segment:  // type 141, camera mode common param
        ::add_camera_mode_common_param_segment(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::add_camera_vs_ofst_cntrl_param_segment:  // camera_vs_ofst_cntrl_param_def (type 151)
        ::add_camera_vs_ofst_cntrl_param_segment(a0);
        return;
    case fn::gamecore::initGameObject:
        ::gamecore::initGameObject(a0);
        return;
    case fn::manager::add_wind_segment:  // `jr ra; nop`
        ::manager::add_wind_segment();
        return;
    case fn::manager::add_camera_lws_animation_segment:  // `jr ra; nop`
        ::manager::add_camera_lws_animation_segment();
        return;
    case fn::manager::initFsEffect:  // _FsEffect
        ::manager::initFsEffect(
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::manager::initFogEffect:  // _FogEffect
        ::manager::initFogEffect(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::manager::debugCreateAnimObjSegmentDisp:  // _AnimObjDef (118), `jr ra; nop`
        ::manager::debugCreateAnimObjSegmentDisp();
        return;
    case fn::manager::debugCreateAnimObjSegmentDefDisp:  // `jr ra; nop`
        ::manager::debugCreateAnimObjSegmentDefDisp();
        return;
    case fn::gamecore::initAdpcmOrient:  // `jr ra; nop`
        ::gamecore::initAdpcmOrient();
        return;
    case fn::gamecore::initAdpcmPackage:
        ::gamecore::initAdpcmPackage(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(a0)));
        return;
    case fn::manager::initAnimDefSeg:  // _ScriptAnimationObjDef (99)
        ::manager::initAnimDefSeg(a0);
        return;
    case fn::manager::add_particle_segment:  // particle segment: consumes the NPE slots
        ::manager::add_particle_segment(a0);
        return;
    case fn::manager::initLwsOriDefSeg:  // object_script_lwsorient (109)
        ::manager::initLwsOriDefSeg(a0);
        return;
    case fn::manager::init_col_attr_table_segment:  // collision_attribute_table_def (150), no delete word
        ::manager::init_col_attr_table_segment(a0);
        return;
    default:
        ::kernel::name_registry::missingFunction("sheet class seg-init", ps2CodeWord, "(a0=0x%08x)",
                                                 static_cast<unsigned>(a0));
        return;
    }
}
namespace gamecore {
inline void deleteStageLayout(void);
inline void deleteStageAlignParam();
inline void deleteWorldLayout();
inline void deleteGameObject(int sheetAddr);
inline void deleteSlowObject(int sheetAddr);
inline void deleteSavePoint(void);
}  // namespace gamecore
namespace manager {
inline void free_camera_lws_animation_segment(int32_t segment);
inline void debugDeleteAnimObjSegmentDisp();
inline void deleteFogEffect();
inline void deleteAnimDefSeg(int32_t segment);
inline void unloadCdMotionFile(uint32_t sheetHandle, uint32_t, uint32_t obj);
inline void unloadCdNmoFile(uint32_t sheetHandle, uint32_t, uint32_t obj);
inline void unloadCdNsoFile(uint32_t sheetHandle, uint32_t, uint32_t obj);
inline void unloadCdNtoFile(uint32_t sheetHandle, uint32_t, uint32_t obj);
inline void unloadCdXffFile(uint32_t sheetHandle, uint32_t, uint32_t obj);
inline void unloadCdColResFile(uint32_t sheetHandle, uint32_t, uint32_t obj);
inline void unloadCdWinTexFile(uint32_t sheetHandle, uint32_t, uint32_t obj);
inline void unloadCdNfbFile(int32_t, int32_t, void* buffer);
inline void unload_npe_file_main();
inline void unload_npe_file_sub();
inline void deleteFsEffect();
inline void skelSegDel();
inline void free_wind_segment(int32_t* windData);
inline void free_particle_segment(void* segmentPtr);
inline void deleteLwsOriDefSeg(int32_t segment);
inline void debugDeleteAnimObjSegmentDefDisp();                           // 0x4027F070, `jr ra; nop`
inline void delPathData(int32_t, int32_t, void* pathData);                // 0x402E3C30
inline void seUnloadBDFile(int32_t, int32_t, ::kernel::SndVabSlot* vab);  // 0x402D1AB8
}  // namespace manager
namespace gamecore {
inline void deleteAdpcmPackage(uint8_t* packageSheet);  // 0x4012C300, audio/audio.h
inline void deleteAdpcmOrient(uint8_t* orientSheet);    // 0x4012C970, audio/audio.h
}  // namespace gamecore
inline void free_camera_vs_ofst_cntrl_param_segment(int32_t segmentPtr);  // 0x401BAEF0
inline void free_camera_mode_manager_segment();                           // 0x401CE250
extern "C" void aomcc_sheet_execSegDeleteCallback(std::uint32_t ps2CodeWord, std::int32_t a0) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::deleteStageLayout:  // _StageLayout, `jr ra; nop`
        ::gamecore::deleteStageLayout();
        return;
    case fn::gamecore::deleteWorldLayout:  // _WorldLayout
        ::gamecore::deleteWorldLayout();
        return;
    case fn::gamecore::deleteSlowObject:  // _SlowObjDef (type 20)
        ::gamecore::deleteSlowObject(a0);
        return;
    case fn::gamecore::deleteStageAlignParam:  // _StageAlignParam (a0 unread)
        ::gamecore::deleteStageAlignParam();
        return;
    case fn::gamecore::deleteGameObject:  // _GameObject
        ::gamecore::deleteGameObject(a0);
        return;
    case fn::gamecore::deleteSavePoint:  // _SavePoint (type 232), `jr ra; nop`
        ::gamecore::deleteSavePoint();
        return;
    case fn::manager::free_camera_lws_animation_segment:  // camera LWS animation
        ::manager::free_camera_lws_animation_segment(a0);
        return;
    case fn::manager::debugDeleteAnimObjSegmentDisp:  // _AnimObjDef (118), `jr ra; nop`
        ::manager::debugDeleteAnimObjSegmentDisp();
        return;
    case fn::manager::deleteFogEffect:  // _FogEffect, `jr ra; nop`
        ::manager::deleteFogEffect();
        return;
    case fn::manager::deleteAnimDefSeg:  // _ScriptAnimationObjDef (99)
        ::manager::deleteAnimDefSeg(a0);
        return;
    case fn::manager::deleteFsEffect:  // _FsEffect, `jr ra; nop`
        ::manager::deleteFsEffect();
        return;
    case fn::manager::skelSegDel:  // _SkelObjDef, `jr ra; nop`
        ::manager::skelSegDel();
        return;
    case fn::manager::free_wind_segment:  // wind segment
        ::manager::free_wind_segment(
            reinterpret_cast<std::int32_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::manager::free_particle_segment:  // particle segment
        ::manager::free_particle_segment(
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::manager::deleteLwsOriDefSeg:  // object_script_lwsorient (109)
        ::manager::deleteLwsOriDefSeg(a0);
        return;
    case fn::manager::debugDeleteAnimObjSegmentDefDisp:  // `jr ra; nop`
        ::manager::debugDeleteAnimObjSegmentDefDisp();
        return;
    case fn::gamecore::free_camera_vs_ofst_cntrl_param_segment:  // camera_vs_ofst_cntrl_param_def (type 151)
        ::free_camera_vs_ofst_cntrl_param_segment(a0);
        return;
    case fn::gamecore::free_camera_mode_manager_segment:  // camera_mode_manager_def (type 140), `jr ra; nop`
        ::free_camera_mode_manager_segment();
        return;
    case fn::gamecore::deleteAdpcmPackage:  // clears the package's slot
        ::gamecore::deleteAdpcmPackage(
            reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a0))));
        return;
    case fn::gamecore::deleteAdpcmOrient:  // closes the records' BGM slots
        ::gamecore::deleteAdpcmOrient(::kernel::ps2mem::ps2ptr<std::uint8_t>(static_cast<std::uint32_t>(a0)));
        return;
    default:
        ::kernel::name_registry::missingFunction("sheet class delete", ps2CodeWord, "(a0=0x%08x)",
                                                 static_cast<unsigned>(a0));
        return;
    }
}
inline void releaseSharedResources(uint32_t* emitterSlot);  // GAMECORE 0x401AF2D0
namespace gamecore {
inline void clearSlotResetOwner(std::uint32_t slotAddr);
}  // GAMECORE 0x401480F8
namespace gamecore {
inline void clearWeakpointHitEffectSlot(std::uint32_t slotAddr);
}  // GAMECORE 0x401482D0
inline void clearBossSearchCollisionEffectWork(uint32_t workAddr);  // GAMECORE 0x401AF3D0
namespace manager {
inline void SequenceKickParticleRelease(int32_t subLink);
}  // MANAGER 0x402E1F40
extern "C" void aomcc_particle_execEmitterCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::clearSlotResetOwner:
        ::gamecore::clearSlotResetOwner(static_cast<std::uint32_t>(a0));
        return;
    case fn::gamecore::clearWeakpointHitEffectSlot:
        ::gamecore::clearWeakpointHitEffectSlot(static_cast<std::uint32_t>(a0));
        return;
    case fn::gamecore::releaseSharedResources:  // a0 = the beam emitter's slot
        ::gamecore::coopRunBeamRelease(static_cast<std::uint32_t>(a0), 0u, a1, [a0] {
            ::releaseSharedResources(::kernel::ps2mem::ps2ptr<std::uint32_t>(static_cast<std::uint32_t>(a0)));
        });
        return;
    case fn::gamecore::clearBossSearchCollisionEffectWork:  // a0 = the reaction work, emitter pairs at +0x60/+0x68
        ::gamecore::coopRunBeamRelease(static_cast<std::uint32_t>(a0) + 0x60u, static_cast<std::uint32_t>(a0) + 0x68u,
                                       a1,
                                       [a0] { ::clearBossSearchCollisionEffectWork(static_cast<std::uint32_t>(a0)); });
        return;
    case fn::manager::SequenceKickParticleRelease:
        ::manager::SequenceKickParticleRelease(a0);
        return;
    default:
        ::kernel::name_registry::missingFunction("particle emitter release", ps2CodeWord, "(a0=0x%08x a1=0x%08x)",
                                                 static_cast<unsigned>(a0), static_cast<unsigned>(a1));
        return;
    }
}

namespace manager {
inline int32_t kickParticle(int32_t particleId, int32_t, int32_t, int32_t, uint32_t* geoState);
inline uint64_t particleOnOff(intptr_t particleHandle, uint64_t unusedA1, uint64_t flag);
}
extern "C" inline std::int32_t kickEffect(std::int32_t animeNode, std::int32_t obj, std::int32_t parentObj,
                                          std::int32_t linkGroup, std::uint8_t* transform);
extern "C" void aomcc_particle_execGeoCallback(std::uint32_t ps2CodeWord, std::uint8_t* a0, std::int32_t a1,
                                               std::uint8_t* a2, std::int32_t a3, void* t0) {
    const std::int32_t a0w =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(a0)));
    const std::int32_t a2w =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(a2)));
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::kickParticle:
        ::manager::kickParticle(a0w, a1, a2w, a3, static_cast<std::uint32_t*>(t0));
        return;
    case fn::manager::kickEffect:
        ::kickEffect(a0w, a1, a2w, a3, static_cast<std::uint8_t*>(t0));
        return;
    default:
        ::kernel::name_registry::missingFunction("particle geo slot 11", ps2CodeWord);
        return;
    }
}
extern "C" void aomcc_particle_execEmitCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::uint8_t* a1,
                                                std::int32_t a2) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::manager::particleOnOff) {
        ::manager::particleOnOff(static_cast<intptr_t>(static_cast<std::uint32_t>(a0)),
                                 static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(a1)),
                                 static_cast<std::uint64_t>(static_cast<std::int64_t>(a2)));
        return;
    }
    ::kernel::name_registry::missingFunction("particle emit slot 12", ps2CodeWord);
}
namespace gamecore {
inline void unloadCdSeamlessStageFile(int stageIndex, int fileSlot);
}  // GAMECORE 0x401218E0
extern "C" void aomcc_sheet_execEntryUnloadCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1,
                                                    std::int32_t a2) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::unloadCdMotionFile:  // motion defs (a1 unread)
        ::manager::unloadCdMotionFile(static_cast<uint32_t>(a0), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2));
        return;
    case fn::manager::unloadCdNmoFile:  // model defs
        ::manager::unloadCdNmoFile(static_cast<uint32_t>(a0), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2));
        return;
    case fn::manager::unloadCdNsoFile:  // shadow-model defs
        ::manager::unloadCdNsoFile(static_cast<uint32_t>(a0), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2));
        return;
    case fn::manager::unloadCdNtoFile:  // texture defs
        ::manager::unloadCdNtoFile(static_cast<uint32_t>(a0), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2));
        return;
    case fn::manager::unloadCdXffFile:  // skeleton defs (type 114)
        ::manager::unloadCdXffFile(static_cast<uint32_t>(a0), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2));
        return;
    case fn::manager::unloadCdColResFile:  // collision-resource defs (type 117)
        ::manager::unloadCdColResFile(static_cast<uint32_t>(a0), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2));
        return;
    case fn::manager::unloadCdWinTexFile:  // _FontTexDef entry 0 (a1 unread)
        ::manager::unloadCdWinTexFile(static_cast<uint32_t>(a0), static_cast<uint32_t>(a1), static_cast<uint32_t>(a2));
        return;
    case fn::manager::unloadCdNfbFile:  // _FontTexDef entry 1: frees a2
        ::manager::unloadCdNfbFile(
            a0, a1, reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a2))));
        return;
    case fn::manager::unload_npe_file_main:  // particle (NPE) defs, `jr ra; nop`
        ::manager::unload_npe_file_main();
        return;
    case fn::manager::unload_npe_file_sub:  // particle (NPE) defs, `jr ra; nop`
        ::manager::unload_npe_file_sub();
        return;
    case fn::manager::delPathData:  // path/point defs: frees a2
        ::manager::delPathData(a0, a1,
                               reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a2))));
        return;
    case fn::manager::delLoadObjEditWork:  // edit-work defs: frees a2
        ::manager::delLoadObjEditWork(
            a0, a1, reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a2))));
        return;
    case fn::gamecore::unloadCdSeamlessStageFile:  // _StageSegDef: reads a0/a1 as (stageIndex, fileSlot)
        ::gamecore::unloadCdSeamlessStageFile(a0, a1);
        return;
    case fn::manager::seUnloadBDFile:  // _SeFile: a2 is the VAB slot seLoadBDFile filed
        ::manager::seUnloadBDFile(
            a0, a1,
            reinterpret_cast<::kernel::SndVabSlot*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a2))));
        return;
    default:
        ::kernel::name_registry::missingFunction("sheet class unload", ps2CodeWord, "(a1=0x%08x a2=0x%08x)",
                                                 static_cast<unsigned>(a1), static_cast<unsigned>(a2));
        return;
    }
}
namespace gamecore {
inline uint64_t loadCdSeamlessStageFile(uint32_t* sheetHandlePtr, void* fileHandle, uint32_t objHandleOrFlags,
                                        uint32_t fileSize, int stageIndex, int fileSlot, uint32_t loadMode);
inline void unloadCdSeamlessStageFile(int stageIndex, int fileSlot);
}  // namespace gamecore
extern "C" std::int32_t aomcc_sheet_execMapEntryLoadCallback(std::uint32_t ps2CodeWord, std::int32_t a0,
                                                             std::int32_t a1, std::int32_t a2, std::int32_t a3,
                                                             std::int32_t t0, std::int32_t t1, std::int32_t t2) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::loadCdSeamlessStageFile:  // _StageSegDef
        return static_cast<std::int32_t>(static_cast<std::uint32_t>(::gamecore::loadCdSeamlessStageFile(
            ::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(a0)),
            reinterpret_cast<void*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(a1))),
            static_cast<uint32_t>(a2), static_cast<uint32_t>(a3), t0, t1, static_cast<uint32_t>(t2))));
    default:
        ::kernel::name_registry::missingFunction("sheet map load", ps2CodeWord, "(a1=0x%08x t2=0x%08x)",
                                                 static_cast<unsigned>(a1), static_cast<unsigned>(t2));
        return 0;
    }
}
extern "C" void aomcc_sheet_execMapEntryUnloadCallback(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::unloadCdSeamlessStageFile:  // _StageSegDef
        ::gamecore::unloadCdSeamlessStageFile(a0, a1);
        return;
    default:
        ::kernel::name_registry::missingFunction("sheet map unload", ps2CodeWord, "(a0=0x%08x a1=0x%08x)",
                                                 static_cast<unsigned>(a0), static_cast<unsigned>(a1));
        return;
    }
}
