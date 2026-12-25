namespace manager {
// Inline-latent fwd decl: must agree with video/movie_init.h on namespace, signature and inline-ness.
inline std::int32_t moviePcmSignalThunk(std::int32_t sel, std::int32_t eeAddr, std::int32_t iopAddr, std::int32_t size);
}  // namespace manager

extern "C" void aomcc_pcmSignalCallback(std::uint32_t ps2CodeWord, std::int32_t sel, std::int32_t eeAddr,
                                        std::int32_t iopAddr, std::int32_t size) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::manager::moviePcmSignalThunk) {
        ::manager::moviePcmSignalThunk(sel, eeAddr, iopAddr, size);  // MovieInit's IOP PCM-transfer thunk
        return;
    }
    ::kernel::name_registry::missingFunction("PCM signal", ps2CodeWord, "(a0=0x%08x a1=0x%08x a2=0x%08x a3=0x%08x)",
                                             static_cast<unsigned>(sel), static_cast<unsigned>(eeAddr),
                                             static_cast<unsigned>(iopAddr), static_cast<unsigned>(size));
}

namespace manager {}  // namespace manager

extern "C" void aomcc_adpcmTickProc(std::uint32_t ps2CodeWord) {
    ::kernel::name_registry::missingFunction("ADPCM tick", ps2CodeWord);
}

// KERNEL PCM-tick seam -- the 0x400BE38C cell tickProcSound `jalr`s with no argument. Its one
// writer is setPcmTickProcFunc, whose host callers are audioDecCreate (0x402E48B8) and
// audioDecReset (0).
namespace manager {
inline void pcm_tickprocsub();
}  // namespace manager

extern "C" void aomcc_pcmTickProc(std::uint32_t ps2CodeWord) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::manager::pcm_tickprocsub) {
        ::manager::pcm_tickprocsub();  // audioDecCreate's
        return;
    }
    ::kernel::name_registry::missingFunction("PCM tick", ps2CodeWord);
}

namespace manager {
inline int32_t vif1DmaKickAndWait(int32_t channel, int32_t* ctx);      // MANAGER 0x402F5CF8
inline int32_t vif1ChainTransferStart(int32_t channel, int32_t* ctx);  // MANAGER 0x402F5E40
}  // namespace manager
// DMAC interrupt handlers registered with AddDmacHandler2 (kernel/ipu/ipu_backend.h).
extern "C" int32_t aomcc_dmacHandler(std::uint32_t ps2CodeWord, std::int32_t channel, std::uintptr_t arg) {
    namespace fn = ::kernel::name_registry::fn;
    std::int32_t* const ctx = reinterpret_cast<std::int32_t*>(arg);
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::vif1DmaKickAndWait:
        return ::manager::vif1DmaKickAndWait(channel, ctx);  // mpegCscStoreChunked's fromIPU
    case fn::manager::vif1ChainTransferStart:
        return ::manager::vif1ChainTransferStart(channel, ctx);  // _sceMpegCscStoreRefImage's toIPU
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("DMAC handler", ps2CodeWord, "(ch=%d)", channel);
    return 0;
}

namespace manager {
inline int32_t seBDFeedSheetFile();
inline int32_t seBDFeedDirectFile();
}  // namespace manager
namespace gamecore {
inline void scrRun();
}  // namespace gamecore

extern "C" std::int32_t aomcc_sndBDOpenFeed(std::uint32_t ps2CodeWord) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::seBDFeedSheetFile:
        return ::manager::seBDFeedSheetFile();  // the BD is part of a sheet file
    case fn::manager::seBDFeedDirectFile:
        return ::manager::seBDFeedDirectFile();  // the BD is a direct file
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("sndBDOpen feed", ps2CodeWord);
    return 0;
}

extern "C" void aomcc_sndBDOpenPump(std::uint32_t ps2CodeWord) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::gamecore::scrRun) {
        ::gamecore::scrRun();
        return;
    }
    ::kernel::name_registry::missingFunction("sndBDOpen pump", ps2CodeWord);
}

// seLoadHDFile's async-arm wait call. The binary's word is a relocation-free 0, so no word has a
// case and every call is a registry miss (a stop, as the jump to 0 faults on the EE).
// UNRECOVERABLE: what the wait would do once the miss is skipped (AOM_REGISTRY_MISS=skip) -- the
//   binary has no target. CHOICE: yield the fiber, so the servicer can post 0xDEAF instead of the
//   caller spinning. Tie-breaker: the twin loop in seBDFeedDirectFile pumps another task here.
extern "C" void aomcc_seLoadHDFile_execWait(std::uint32_t ps2CodeWord) {
    ::kernel::name_registry::missingFunction("seLoadHDFile async wait", ps2CodeWord);
    ::kernel::platform::getKernelPlatform().threading.yieldThread();
}

namespace kernel {
struct SndSepPlayer;
}
namespace manager {
inline int32_t seHandlerNodeLink(::kernel::SndSepPlayer* rec);
inline int32_t seTickStageEnv(::kernel::SndSepPlayer* rec);
inline void se3DInitBuffer(::kernel::SndSepPlayer* rec);
inline void se3DDeleteHook(::kernel::SndSepPlayer* rec);
inline void seqKickSEDeleteSubLink(std::int32_t subLink);
}  // namespace manager

extern "C" void aomcc_sndSep_execInit(std::uint32_t ps2CodeWord, std::uint8_t* rec) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::manager::se3DInitBuffer) {
        ::manager::se3DInitBuffer(reinterpret_cast<::kernel::SndSepPlayer*>(rec));  // sePlay3D
        return;
    }
    ::kernel::name_registry::missingFunction("SE record init", ps2CodeWord);
}

extern "C" std::int32_t aomcc_sndSep_execHandler(std::uint32_t ps2CodeWord, std::uint8_t* rec) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::seHandlerNodeLink:
        return ::manager::seHandlerNodeLink(
            reinterpret_cast<::kernel::SndSepPlayer*>(rec));  // link from the node's emitter
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("SE record handler", ps2CodeWord);
    return -1;
}

extern "C" std::int32_t aomcc_sndSep_execTick(std::uint32_t ps2CodeWord, std::uint8_t* rec) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::se3DTickOneShot:
        return ::manager::se_callbacks::se3DTickOneShot(rec);
    case fn::manager::se3DTickTrack:
        return ::manager::se_callbacks::se3DTickTrack(rec);
    case fn::manager::se3DTickTrackOnce:
        return ::manager::se_callbacks::se3DTickTrackOnce(rec);
    case fn::manager::seTickStageEnv:
        return ::manager::seTickStageEnv(reinterpret_cast<::kernel::SndSepPlayer*>(rec));  // sePlayStageEnv
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("SE record tick", ps2CodeWord);
    return -1;
}

extern "C" void aomcc_sndSep_execDelete(std::uint32_t ps2CodeWord, std::uint8_t* rec) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::manager::se3DDeleteHook) {
        ::manager::se3DDeleteHook(reinterpret_cast<::kernel::SndSepPlayer*>(rec));  // sePlay3D
        return;
    }
    ::kernel::name_registry::missingFunction("SE record delete", ps2CodeWord);
}

// rec+0x3C, run by 0x402D1F70; sePlayStageEnv's only callers (GAMECORE 0x401501FC/0x40150218)
// store 0 there, so no word is mapped.
extern "C" void aomcc_sndSep_execEnvHook(std::uint32_t ps2CodeWord, std::uint8_t*) {
    ::kernel::name_registry::missingFunction("SE stage-env hook", ps2CodeWord);
}

// sePlay3D's a3, run by 0x402D2028 with its a2; SequenceKickSE passes 0x402E2048.
extern "C" void aomcc_sndSep_execDeleteHook(std::uint32_t ps2CodeWord, std::int32_t subLink) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::manager::seqKickSEDeleteSubLink) {
        ::manager::seqKickSEDeleteSubLink(subLink);
        return;
    }
    ::kernel::name_registry::missingFunction("SE delete hook", ps2CodeWord);
}

// sceSifAllocSysMemory (boot ELF 0x0010DDE0): SIF RPC to the IOP's SYSMEM AllocSysMemory(type,
// size, addr), whose reply lands at 0x00147200. The host IOP heap answers it; adpcmFileInit, the only
// caller, passes type 0 (FIRST fit), the mode sceSifAllocIopHeap uses, so both draw on one heap.
extern "C" std::uint32_t sceSifAllocSysMemory(std::int32_t type, std::uint32_t size, std::uint32_t /*addr*/) {
    return type == 0 ? ::kernel::sg2iop::allocSysMemoryFirst(size) : 0u;
}

namespace manager {
inline int32_t adpcmStreamSignal(int32_t work, int32_t kind, int32_t v1, int32_t v2);
}  // namespace manager

extern "C" std::int32_t aomcc_adpcmStreamSignal(std::uint32_t ps2CodeWord, std::int32_t work, std::int32_t kind,
                                                std::int32_t v1, std::int32_t v2) {
    namespace fn = ::kernel::name_registry::fn;
    const std::int32_t f = ::kernel::name_registry::functionOf(ps2CodeWord);
    if (f == fn::manager::adpcmStreamSignal)
        return ::manager::adpcmStreamSignal(work, kind, v1, v2);  // adpcmMgrInit's stream signal
    ::kernel::name_registry::missingFunction("ADPCM stream signal", ps2CodeWord, "(kind %d)", static_cast<int>(kind));
    return -2;
}

namespace gamecore {
inline void bossNormalHook(std::int32_t hookArg);            // 0x401308D0
inline void scriptNormalHook(std::int32_t hookArg);          // 0x40130950
inline void demoNormalHook(std::int32_t hookArg);            // 0x40130968
inline std::int32_t opflowBgmEndHook(std::int32_t hookArg);  // 0x4011DE50
inline void opflowStopPressStartBgm();                       // 0x4011DD20
inline void endingAdpcmLoopHook(uint32_t slotAddr);          // audio/ending_adpcm.h
}  // namespace gamecore
// Defined at global scope (motion/motion_list_load_request.h); t0 is the ScrEventDemoManager bgmStandby recorded.
inline uint64_t loadMotionRequestList(::gamecore::ScrEventDemoManager* slot);  // 0x401FF240
// The word an ADPCM pool record holds at +0x7C, called by adpcmGetNextReadChunk with a0 = the pool
// index, a1 = the data size, a2 = the record's voice block, a3 = a selector cell, t0 = the hook argument.
// The caller reads neither v0 nor the selector.
extern "C" std::int32_t aomcc_adpcmNextVoice(std::uint32_t ps2CodeWord, std::int32_t a0, std::int32_t a1,
                                             std::int32_t a2, std::int32_t* outVoice, std::int32_t t0) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::gamecore::bossNormalHook:
        ::gamecore::bossNormalHook(t0);
        return 0;
    case fn::gamecore::scriptNormalHook:
        ::gamecore::scriptNormalHook(t0);
        return 0;
    case fn::gamecore::demoNormalHook:
        ::gamecore::demoNormalHook(t0);
        return 0;
    case fn::gamecore::opflowBgmEndHook:  // st_opflow's bgmAutoStart: the BGM-end flag
        return ::gamecore::opflowBgmEndHook(t0);
    case fn::gamecore::opflowStopPressStartBgm:  // st_opflow's PRESS_START standby
        ::gamecore::opflowStopPressStartBgm();
        return 0;
    case fn::gamecore::endingAdpcmLoopHook:  // the ending ADPCM sequencer's records
        ::gamecore::endingAdpcmLoopHook(static_cast<std::uint32_t>(t0));
        return 0;
    case fn::gamecore::loadMotionRequestList:
        return static_cast<std::int32_t>(::loadMotionRequestList(reinterpret_cast<::gamecore::ScrEventDemoManager*>(
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(t0)))));
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("ADPCM next-voice hook", ps2CodeWord);
    *outVoice = -1;
    return 0;
}

namespace manager {
inline void adpcmSchedulerTask();
inline void adpcmVolumePitchTick();
}  // namespace manager
namespace gamecore {
inline void bgmScriptThreadEntry();
}  // namespace gamecore

// RETAIL KERNEL schedAdpcmFunc (0x400354C4): the GP loop calls it with a0 = 0 (0x4001B474).
extern "C" void aomcc_schedAdpcmFunc(std::uint32_t ps2CodeWord) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::manager::adpcmSchedulerTask) {
        ::manager::adpcmSchedulerTask();  // adpcmMgrInit's
        return;
    }
    ::kernel::name_registry::missingFunction("schedAdpcmFunc", ps2CodeWord);
}

// RETAIL KERNEL schedAdpcmTickProc (0x400354AC): the vscheduler thread calls it after tickProcSound.
extern "C" void aomcc_schedAdpcmTickProc(std::uint32_t ps2CodeWord) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::manager::adpcmVolumePitchTick) {
        ::manager::adpcmVolumePitchTick();  // adpcmMgrInit's
        return;
    }
    ::kernel::name_registry::missingFunction("schedAdpcmTickProc", ps2CodeWord);
}

// MANAGER adpcmScriptTickProc (0x40323098): the ADPCM task calls it with a0 = 0 (0x402DE4C0).
extern "C" void aomcc_adpcmScriptTickProc(std::uint32_t ps2CodeWord) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::gamecore::bgmScriptThreadEntry) {
        ::gamecore::bgmScriptThreadEntry();  // CreateBgmThread's
        return;
    }
    ::kernel::name_registry::missingFunction("adpcmScriptTickProc", ps2CodeWord);
}

namespace kernel {
inline void Sg2SmfpTickProc();
inline void Sg2SepTickProc();
inline void Sg2ModTickProc();
inline void Sg2SlotTickProc();
inline void Sg2RemoteTickProc();
}  // namespace kernel

extern "C" void aomcc_sg2CtrlTickProc(std::uint32_t ps2CodeWord) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::kernel::nopFileCallback:
        return;  // the empty proc
    case fn::kernel::Sg2SmfpTickProc:
        ::kernel::Sg2SmfpTickProc();
        return;  // id 0, Sg2SmfpInit
    case fn::kernel::Sg2SepTickProc:
        ::kernel::Sg2SepTickProc();
        return;  // id 1, Sg2SepInit
    case fn::kernel::Sg2ModTickProc:
        ::kernel::Sg2ModTickProc();
        return;  // id 2, Sg2ModInit
    case fn::kernel::Sg2SlotTickProc:
        ::kernel::Sg2SlotTickProc();
        return;  // id 3, Sg2SlotInit
    case fn::kernel::Sg2RemoteTickProc:
        ::kernel::Sg2RemoteTickProc();
        return;  // id 4, Sg2RemoteInit
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("Sg2Ctrl tick proc", ps2CodeWord);
}

namespace manager {
inline void sheetServicerSchedulerTask();
inline void adpcmSchedulerTask();
}  // namespace manager

extern "C" void aomcc_ischedulerTask(std::uint32_t ps2CodeWord, std::int32_t /*a0*/) {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2CodeWord)) {
    case fn::manager::sheetServicerSchedulerTask:  // sheet servicer waker
        ::manager::sheetServicerSchedulerTask();
        return;
    case fn::manager::adpcmSchedulerTask:  // adpcmMgrInit's ADPCM stream task
        ::manager::adpcmSchedulerTask();
        return;
    default:
        ::kernel::name_registry::missingFunction("iScheduler task", ps2CodeWord);
        return;
    }
}

// MANAGER thread entries for kernel::eeResolveThreadEntry. 0x402D7498 is sheetMgrInit's
// iosCreateThread entry (401279A8, HI16/LO16 truetarget). 0 = not a MANAGER entry; the caller
// reports it.
namespace manager {
inline void sheetRequestServicerThread();
inline void mcManager();
inline void mcProgressThread();
inline void movieStreamRingAdvance();
}  // namespace manager

extern "C" void (*aomcc_ee_resolveManagerThreadEntry(std::uint32_t ps2Entry))() {
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(ps2Entry)) {
    case fn::manager::sheetRequestServicerThread:
        return &::manager::sheetRequestServicerThread;  // sheet servicer (prio 43)
    case fn::manager::mcManager:
        return &::manager::mcManager;  // initMcManager 401139f0 (prio 47)
    case fn::manager::mcProgressThread:
        return &::manager::mcProgressThread;  // mcGetMainDataInfo / mcFormat
    case fn::manager::movieStreamRingAdvance:
        return &::manager::movieStreamRingAdvance;  // strFileOpen's PSS stream (prio 44)
    default:
        return nullptr;
    }
}

namespace manager {
inline void collisionWorkGarbageMove(int32_t owner, int32_t newAddr);
inline void garbageNmoCallBack(int32_t obj, int32_t newAddr);
inline void garbageNsoCallBack(int32_t obj, int32_t newAddr);
inline void garbageNtoCallBack(int32_t obj, int32_t newAddr);
inline void garbageColResCallBack(int32_t obj, int32_t dst);
}  // namespace manager

// frame_interpolation: an NMO or NSO module's XFF image moved from oldXff (its module object's +0x1C before the move)
// to newXff; the interpolation keys inside it follow once each coop half's tick has paired (gcFollowInterp).
inline void aom_followModuleMove(std::uint32_t oldXff, std::uint32_t newXff) {
    const std::uint8_t* const img = ::kernel::ps2mem::ps2ptr<const std::uint8_t>(newXff);
    if (oldXff == 0 || oldXff == newXff || !::manager::GsMeshBackend::hasXffMagic(img) ||
        !::manager::GsMeshBackend::xffTableOk(img))
        return;
    // The image's extent from its sections from 1 (blobSize also counts entry 0's junk offset and then reads 4 MB).
    std::uint32_t size = 0;
    const std::uint32_t secCount = ::manager::GsMeshBackend::xffWord(img, 0x40);
    const std::uint32_t secBase = ::manager::GsMeshBackend::xffWord(img, 0x5C);
    for (std::uint32_t i = 1; i < secCount; ++i)
        size = std::max(size, ::manager::GsMeshBackend::xffWord(img, secBase + i * 32 + 28) +
                                  ::manager::GsMeshBackend::xffWord(img, secBase + i * 32 + 8));
    if (size == 0 || size > ::manager::GsMeshBackend::kMaxXffBytes)
        return;
    const std::uint32_t end = oldXff + size;
    ::manager::GsMeshBackend& mesh = ::manager::getGsMeshBackend();
    static const bool s_diag = std::getenv("AOM_DIAG_GCFOLLOW") != nullptr;
    if (s_diag)
        std::fprintf(stderr, "[gc-follow] module frame=%u 0x%08x-0x%08x -> 0x%08x held=%d\n",
                     static_cast<unsigned>(mesh.frameNo), static_cast<unsigned>(oldXff), static_cast<unsigned>(end),
                     static_cast<unsigned>(newXff), mesh.holdTicks ? 1 : 0);
    if (mesh.holdTicks) {
        mesh.interpMoves.push_back({oldXff, end, newXff});
        if (::kernel::getGsPath1Backend().twoHalves)
            mesh.parked.interpMoves.push_back({oldXff, end, newXff});
    }
}

extern "C" void aomcc_iosGarbageCallback(std::uint32_t cbAddr, std::int32_t param, std::int32_t newAddr) {
    const std::uint32_t word = 0x40000000u | cbAddr;
    namespace fn = ::kernel::name_registry::fn;
    switch (::kernel::name_registry::functionOf(word)) {
    case fn::manager::collisionWorkGarbageMove:  // InitCollisionWork's collision-work relocator
        ::manager::collisionWorkGarbageMove(param, newAddr);
        return;
    case fn::manager::garbageNmoCallBack: {
        // The moved model is final again (modelReInitialize), at a new address: *(obj+0x20).
        const auto* res = reinterpret_cast<const std::int32_t*>(
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(param) + 0x20u));
        const std::int32_t oldRes = *res;
        const std::uint32_t oldXff =
            ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<std::uint32_t>(param))->elfInfo;
        ::manager::garbageNmoCallBack(param, newAddr);
        ::manager::GsMeshBackend& mesh = ::manager::getGsMeshBackend();
        if (!mesh.moveModel(oldRes, *res) && !mesh.movePrefetch(oldRes, *res))
            mesh.prefetchModel(static_cast<std::uint32_t>(*res));
        aom_followModuleMove(oldXff, static_cast<std::uint32_t>(newAddr));
        return;
    }
    case fn::manager::garbageNsoCallBack: {
        const std::uint32_t oldXff =
            ::kernel::ps2mem::ps2ptr<::kernel::IsysModuleObj>(static_cast<std::uint32_t>(param))->elfInfo;
        ::manager::garbageNsoCallBack(param, newAddr);
        aom_followModuleMove(oldXff, static_cast<std::uint32_t>(newAddr));
        return;
    }
    case fn::manager::garbageNtoCallBack: {
        const std::uint32_t oldNto = ::manager::ntolive::texObject(static_cast<std::uint32_t>(param)).nto;
        ::manager::garbageNtoCallBack(param, newAddr);
        const ::manager::ntolive::Tex moved = ::manager::ntolive::texObject(static_cast<std::uint32_t>(param));
        ::manager::getGsMeshBackend().moveTexture(oldNto, moved);
        ::manager::getClothMeshBackend().moveTexture(oldNto, moved.nto);
        ::manager::getParticleVu1Backend().moveTexture(oldNto, moved.nto);
        ::manager::eyeglow::moveTexture(oldNto, moved.nto);
        return;
    }
    case fn::manager::garbageColResCallBack:
        ::manager::garbageColResCallBack(param, newAddr);
        return;
    default:
        break;
    }
    ::kernel::name_registry::missingFunction("heap garbage callback", word,
                                             "(block moved to 0x%08x, owner 0x%08x not told)",
                                             static_cast<unsigned>(newAddr), static_cast<unsigned>(param));
}

namespace kernel {
inline std::uint8_t* shockPoolAlloc(const std::int32_t* pool);
inline void shockPoolFree(std::uint8_t* node);
}  // namespace kernel

// A shock list's +4 word (Init_Player stores 0x400078E8), run by shockCreateNode at 0x400072CC.
extern "C" std::uint32_t aomcc_shockListAlloc(std::uint32_t ps2CodeWord, std::uint32_t pool) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::kernel::shockPoolAlloc) {
        return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(
            ::kernel::shockPoolAlloc(::kernel::ps2mem::ps2ptr<const std::int32_t>(pool))));
    }
    ::kernel::name_registry::missingFunction("shock list alloc", ps2CodeWord, "(pool=0x%08x)",
                                             static_cast<unsigned>(pool));
    return 0;
}

// A shock list's +8 word (Init_Player stores 0x40007930), run by Shock_Decode at 0x40007740.
extern "C" void aomcc_shockListFree(std::uint32_t ps2CodeWord, std::uint8_t* node, std::uint32_t pool) {
    namespace fn = ::kernel::name_registry::fn;
    if (::kernel::name_registry::functionOf(ps2CodeWord) == fn::kernel::shockPoolFree) {
        ::kernel::shockPoolFree(node);
        return;
    }
    ::kernel::name_registry::missingFunction("shock list free", ps2CodeWord, "(pool=0x%08x)",
                                             static_cast<unsigned>(pool));
}

// The shock registry's +8 word, run by shockDecodeFlags (0x40006DE0) and shockDecodeLevel
// (0x4000706C) on stream opcode 0xBF. Init_Shock stores 0, no other KERNEL code forms 0x40032F58 and
// the cell is not exported, so no word is mapped.
extern "C" void aomcc_shockDecodeHook(std::uint32_t ps2CodeWord, std::uint8_t* node, std::uint32_t data) {
    ::kernel::name_registry::missingFunction("shock decode hook", ps2CodeWord, "(node=%p data=0x%08x)",
                                             static_cast<void*>(node), static_cast<unsigned>(data));
}

// rule 4(b): heapFreeLinkBlock (KERNEL 0x40001228) reports each range it links free, so the
// host caches keyed by an address inside it (mesh builds, cloth and particle texture decodes, eye-glow
// texture names) drop those entries.
extern "C" void aomcc_heapBlockFreed(std::uint32_t lo, std::uint32_t hi) {
    ::manager::getGsMeshBackend().invalidateRange(lo, hi);
    ::manager::getClothMeshBackend().dropRange(lo, hi);
    ::manager::getParticleVu1Backend().dropRange(lo, hi);
    ::manager::eyeglow::dropRange(lo, hi);
}

// rule 4(b): modelInitialize (MANAGER 0x4021D0A8) has finished with the model at nmoHdr, so the
// host mesh build can start ahead of the model's first draw.
extern "C" void aomcc_modelInitialized(std::uint32_t nmoHdr) {
    ::manager::getGsMeshBackend().prefetchModel(nmoHdr);
}
