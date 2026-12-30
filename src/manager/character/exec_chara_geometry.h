#include "../../debug/debug_hooks_backend.h"
#include <cstdint>
#include "../../kernel/isys/xff_import_backend.h"  // resolveImport / rd32
#include "character_class_struct.h"
#include "../geometry/layout_class_struct.h"
// Concept fragment of character_collision.h (root_dynamics reorg). Pure function
// bodies included via the character_collision.h umbrella inside collision_and_character_includes.h's
// namespace+prelude; not standalone. Verbatim bodies, no logic changes.

inline int32_t GetGeometryPointerObject(::manager::GeometryPointer* geo);
extern std::uint32_t MotRootDyn_XZFIT;                                                         // sym 2165
extern std::uint32_t MotRootDyn_AFTERADD;                                                      // sym 2215
extern std::uint32_t MotRootDyn_AFTERPOSADD;                                                   // sym  193
extern std::uint32_t MotRootDyn_AFTERPOSADD_NOSKEL;                                            // sym 2247
extern std::uint32_t MotRootDyn_AFTERPOSADD_NOSKEL_STEMONLY;                                   // sym  822
extern "C" int aomcc_cloth_surfDetect(uint32_t fnAddr, int32_t a0, int32_t a1, int32_t* out);  // link_bridges.h
extern "C" void aomcc_motionShift_exec(uint32_t ps2CodeWord, int32_t obj);                     // link_bridges.h
extern "C" void aomcc_rawcw_skipUnmapped(const char* cell, std::uint32_t ps2CodeWord);         // link_bridges.h

inline uint64_t GetMotionColSphereInfo(void* output, uint32_t* chainPtr, float radius);
extern "C" void aomcc_skirt_bones_step(uint8_t* cc);          // link_bridges.h
extern "C" void aomcc_cutscene_reach_step(uint8_t* cc);       // link_bridges.h
extern "C" void aomcc_big_head_apply(uint8_t* cc, int step);  // link_bridges.h

// Exact port of ExecCharaGeometry (RETAIL MANAGER 0x40244BE0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40240868 -- motion flag bit 26 (not 24) gates the sphere blend; a grip attack on the named layout object keeps the rest vector
// UPGRADED: player_character -- the skirt bones appended after the motion's 29 are posed by spring chains before the palettes are built
// UPGRADED: player_character -- in cutscene motions the arms are bent so the hands meet the sheath as Wander's do
// UPGRADED: big_head -- scales the head's palette entry while the cheat is on
// UPGRADED: mods -- ExecCharaGeometry is hookable
inline void ExecCharaGeometry(int64_t charObj, void* viewPos) {
    AOM_MOD_HOOK(ExecCharaGeometry, charObj, viewPos);
    using namespace vu0;
    int32_t objAddr = static_cast<int32_t>(charObj);
    ::manager::CharacterClass* charClass =
        &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(objAddr))
             ->scriptCharacter20.character70;
    char objType =
        static_cast<char>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(objAddr))->type);
    if (objType != ::kernel::kScriptCharObj && objType != ::kernel::kScriptLwsOrientObj) {
        charClass = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(0u);
    }
    uint32_t dtBits = reinterpret_cast<uint32_t&>(charClass->preprocessDeltaTime);        // preproc dt
    uint32_t blendBits = reinterpret_cast<uint32_t&>(charClass->preprocessInvDeltaTime);  // preproc param3

    int32_t clsAddr = objAddr + 0x90;
    if (objType != ::kernel::kScriptCharObj) {
        clsAddr = 0;
        if (objType == ::kernel::kScriptLwsOrientObj)
            clsAddr = objAddr + 0x90;
    }
    uint8_t* const cc = ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(clsAddr));  // CharacterClass base
    ::manager::CharacterClass* const ccObj = reinterpret_cast<::manager::CharacterClass*>(cc);

    int32_t* curAnimSlot = reinterpret_cast<int32_t*>(&ccObj->animation.curAnimation);  // motion-node ptr slot
    uint32_t skeletonAddr = static_cast<uint32_t>(ccObj->skeleton);                     // motData

    // Frame-parity double buffer: swap cc+0x2f0/0x2f4 into cc+0x348/0x34c.
    uint8_t frameParity = static_cast<uint8_t>((ccObj->interpNodePositionsParity + 1) & 1);
    ccObj->interpNodePositionsParity = frameParity;
    uint32_t curPositions, lastPositions;
    if (frameParity == 0) {
        curPositions = static_cast<uint32_t>(ccObj->interpNodePositionsBuf0);
        lastPositions = static_cast<uint32_t>(ccObj->interpNodePositionsBuf1);
    } else {
        curPositions = static_cast<uint32_t>(ccObj->interpNodePositionsBuf1);
        lastPositions = static_cast<uint32_t>(ccObj->interpNodePositionsBuf0);
    }
    ccObj->motionInterpNodePositions = curPositions;
    ccObj->motionInterpNodeLastPositions = lastPositions;

    if (*curAnimSlot != 0) {
        [&]() {
            ccObj->latestMotion = *curAnimSlot;
            int32_t motionAddr = *curAnimSlot;  // motion node
            ::manager::MotionKind* const motion =
                ::kernel::ps2mem::ps2ptr<::manager::MotionKind>(static_cast<uint32_t>(motionAddr));
            int32_t motionChain = static_cast<int32_t>(reinterpret_cast<std::uintptr_t>(motion->resource50));
            if (motionChain == 0)
                return;

            bool additionOn = false;
            if (ccObj->additionMotionCount != 0) {
                additionOn = ccObj->additionMotionEnable != '\0';
            }
            bool doRootDyn = false;
            if (((motion->motionFlags >> 26) & 1) == 0) {
                doRootDyn = ccObj->isFar == '\0';
            }
            const ::manager::CharacterClassDef* const defRec118 =
                ::kernel::ps2mem::ps2ptr<const ::manager::CharacterClassDef>(ccObj->classDef);
            uint8_t* vec4E0Ptr = reinterpret_cast<uint8_t*>(&ccObj->rootOffset);
            int32_t rootDyn = static_cast<int32_t>(ccObj->curMotionRootDyn);
            uint32_t gazeOn = (defRec118->charFlags >> 4) & 1;

            // Low-4GB arena: 0x40239298 narrows its a1 (this quad) to a 4-byte word.
            static thread_local const std::uintptr_t s_sphereInfo = ::kernel::ps2mem::createPartition(16, 0x10);
            uint8_t* const sphereInfo = reinterpret_cast<uint8_t*>(s_sphereInfo);

            if (doRootDyn) {
                bool sphereFromSheet = false;
                if (rootDyn == static_cast<int32_t>(MotRootDyn_XZFIT)) {  // lw v0,0(v1) @0x402409c8
                    uint32_t refWord = static_cast<uint32_t>(motion->layoutRef);
                    uint32_t backOfs = refWord & ::kernel::ps2mem::kBackRefOffsetMask;
                    int32_t sheetAddr = (backOfs == 0)
                                            ? 0
                                            : *reinterpret_cast<int32_t*>(
                                                  reinterpret_cast<std::uintptr_t>(&motion->layoutRef) - backOfs);
                    uint32_t* sheetEntry;
                    if (sheetAddr == 0 || sheetAddr == DldSysUndefSymbol) {
                        sheetEntry = nullptr;
                    } else {
                        const ::kernel::SheetHeader* const sheet =
                            ::kernel::ps2mem::ps2ptr<const ::kernel::SheetHeader>(static_cast<uint32_t>(sheetAddr));
                        sheetEntry = reinterpret_cast<uint32_t*>(static_cast<std::uintptr_t>(
                            sheet->dataAdrs +
                            ((refWord >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask) *
                                sheet->type->recordSize));
                    }
                    if (sheetEntry != nullptr) {
                        sphereFromSheet = true;
                        if (((*sheetEntry >> 4) & 1) != 0) {
                            std::memcpy(sphereInfo, sheetEntry + 1, 16);
                        } else {
                            sphereFromSheet = false;
                        }
                    }
                }

                // The rows of R(q) (q at p_480) combined by the lanes of the vector at p_3A0 (R^T v).
                auto rotateRestVector = [&]() {
                    const vec4f vf8 = load(ccObj->collisionSphereLocal);
                    vec4f vf11 = load(ccObj->rootQuatOffset);
                    vec4f vf10{}, vf12{}, vf13{}, vf14{}, vf15{}, vf16{}, vf17{};
                    vf12.x = VF00.x + VF00.w;
                    vf12.y = VF00.y + VF00.w;
                    vf12.z = VF00.z + VF00.w;
                    vec4f acc = vopmula(vf11, vf12);
                    {
                        const vec4f t = vmadd(acc, VF00, VF00);
                        vf11.x = t.x;
                        vf11.y = t.y;
                        vf11.z = t.z;
                    }
                    {
                        const vec4f t = vmadd(acc, vf11, vf12);
                        vf10.x = t.x;
                        vf10.y = t.y;
                        vf10.z = t.z;
                    }
                    {
                        const vec4f t = vmul(vf11, vf10);
                        vf13.x = t.x;
                        vf13.y = t.y;
                        vf13.z = t.z;
                    }
                    acc = vopmula(vf11, vf10);
                    {
                        const vec4f t = vmaddbc_w(acc, vf10, vf11);
                        vf15.x = t.x;
                        vf15.y = t.y;
                        vf15.z = t.z;
                    }
                    {
                        const vec4f t = vmsubbc_w(acc, vf10, vf11);
                        vf16.x = t.x;
                        vf16.y = t.y;
                        vf16.z = t.z;
                    }
                    acc = vopmula(vf13, vf12);
                    {
                        const vec4f t = vmadd(acc, vf13, vf12);
                        vf17.x = t.x;
                        vf17.y = t.y;
                        vf17.z = t.z;
                    }
                    acc = vopmula(vf15, vf12);
                    {
                        const vec4f t = vmadd(acc, VF00, VF00);
                        vf15.x = t.x;
                        vf15.y = t.y;
                        vf15.z = t.z;
                    }
                    {
                        const vec4f t = vsub(vf12, vf17);
                        vf14.x = t.x;
                        vf14.y = t.y;
                        vf14.z = t.z;
                    }
                    vf17 = vmove_yz(vf17, vf14);
                    vf14 = vmove_y(vf14, vf16);
                    vf16 = vmove_y(vf16, vf15);
                    vf15 = vmove_y(vf15, vf17);
                    vf14 = vmove_z(vf14, vf15);
                    vf15 = vmove_z(vf15, vf16);
                    vf16 = vmove_z(vf16, vf17);
                    acc = vmulabc_x(vf14, vf8);
                    acc = vmaddabc_y(acc, vf15, vf8);
                    acc = vmaddabc_z(acc, vf16, vf8);
                    store(sphereInfo, vmaddbc_w(acc, VF00, vf8));
                };
                if (!sphereFromSheet) {
                    // motionChain holds a PS2 chain pointer as a 32-bit value -- PS2 pointers are 4
                    // bytes while the host reads 8, so the widening cast is explicit rather than
                    // implicit.
                    std::int32_t hasSphereInfo = GetMotionColSphereInfo(
                        sphereInfo,
                        reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(motionChain))),
                        ccObj->animation.animationFrame);
                    if (hasSphereInfo == 0) {
                        rotateRestVector();
                    } else {
                        resourceRot(0, sphereInfo, 0, motion->rootRotMode, 0);  // resourceRot
                        // res = (colInfo * scale@cc+0x94) - vec@cc+0x4d0.
                        vec4f s = load(sphereInfo);
                        vec4f sc = qmtc2(ccObj->layout.scale[1]);
                        s = vmulbc_x(s, sc);
                        vec4f base24 = load(vec4E0Ptr);
                        s = {s.x - base24.x, s.y - base24.y, s.z - base24.z, s.w};
                        store(sphereInfo, s);
                        if (ccObj->characterType == ::manager::kCharacterTypePlayer && motionAddr != 0) {
                            using ::kernel::xff_import::rd32;
                            using ::kernel::xff_import::resolveImport;
                            const uint32_t mode = ccObj->controlMode;
                            if ((mode == rd32(resolveImport("ControlMode_PLAYER_GRIP1_ATTACK")) ||
                                 mode == rd32(resolveImport("ControlMode_PLAYER_GRIP2_ATTACK"))) &&
                                ccObj->layout.hasGeometryPointer != 0) {
                                const int32_t grabbed = GetGeometryPointerObject(&ccObj->layout.geometryPointer);
                                if (grabbed != 0) {
                                    ::manager::LayoutClass* const glc = GetLayoutClass(
                                        ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(grabbed)));
                                    // RETAIL .data 0x40327010: the EUC-JP layout name the grip test matches.
                                    if (glc != nullptr &&
                                        std::strcmp(::kernel::ps2mem::ps2ptr<const char>(glc->name.addr),
                                                    ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(
                                                        cell::manager::charaNameYamoriBossKai))) == 0)
                                        rotateRestVector();
                                }
                            }
                        }
                    }
                }

                uint8_t* sphereDst = reinterpret_cast<uint8_t*>(&ccObj->blendedCollisionSphere);
                // Blend: dest@cc+0xd50 = sphereInfo * w + dest * (1 - w), w broadcast from cc+0x72c.
                {
                    vec4f wq = qmtc2(ccObj->motionChangeFade);
                    vec4f src = load(sphereInfo);
                    vec4f dst = load(sphereDst);
                    vec4f oneMinus = vsubbc_x(VF00, wq);
                    vec4f ACC = vmulabc_x(src, wq);
                    vec4f outv = vmaddbc_w(ACC, dst, oneMinus);  // ACC + dst*(1-w).x
                    store(sphereDst, outv);
                }

                // No code delivers a non-zero cc+0x570 word (the census doc names its writers); one is
                // reported and takes the word==0 arm, a choice.
                const uint32_t overrideFn = static_cast<uint32_t>(ccObj->colSphereOverrideFunc);
                if (overrideFn != 0)
                    aomcc_rawcw_skipUnmapped("cc+0x570", overrideFn);
                reinterpret_cast<uint32_t&>(ccObj->collisionSphere[0]) = *reinterpret_cast<uint32_t*>(sphereDst);
                reinterpret_cast<uint32_t&>(ccObj->collisionSphere[1]) =
                    reinterpret_cast<uint32_t&>(ccObj->blendedCollisionSphere[1]);
                reinterpret_cast<uint32_t&>(ccObj->collisionSphere[2]) =
                    reinterpret_cast<uint32_t&>(ccObj->blendedCollisionSphere[2]);
                reinterpret_cast<uint32_t&>(ccObj->collisionSphere[3]) =
                    reinterpret_cast<uint32_t&>(ccObj->blendedCollisionSphere[3]);
            }

            sampleCharaOptionNodeMotion(cc);

            extern std::uint32_t MotRootDyn_XZ;
            if (AOM_DBG_ON(DiagWalk)) {
                static int s_rd = 0;
                if (s_rd < 40) {
                    ++s_rd;
                    int32_t lcw = static_cast<int32_t>(ccObj->layout.posPtr.addr);
                    const float* pos =
                        lcw ? reinterpret_cast<const float*>(static_cast<uintptr_t>(static_cast<uint32_t>(lcw)))
                            : nullptr;
                    int32_t mn = static_cast<int32_t>(ccObj->animation.curAnimation.addr);
                    auto RR = [](uint32_t a) -> uint32_t {
                        return *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<std::uint32_t>(a));
                    };
                    // resolve the active motion's +0x50 packed ref (the keyframe/root track) and the
                    // animobj-def entry[3] (keyframe res) it points at — 0 => keyframes unloaded.
                    uint32_t kfres = 0, kfw3 = 0;
                    uint32_t k50 = mn ? RR((uint32_t)mn + 0x50) : 0;
                    if (mn) {
                        uint32_t pa = (uint32_t)mn + 0x50, off = k50 & ::kernel::ps2mem::kBackRefOffsetMask,
                                 idx = (k50 >> ::kernel::ps2mem::kBackRefIndexShift) &
                                       ::kernel::ps2mem::kBackRefIndexMask;
                        uint32_t nd = off ? RR(pa - off) : 0;
                        if (::kernel::ps2mem::isEeResident(nd)) {
                            uint32_t b = RR(nd + 0x10), md = RR(nd + 8);
                            uint32_t st = (::kernel::ps2mem::isEeResident(md)) ? RR(md + 0xc) : 0;
                            if (b >= 0x10000u && st) {
                                kfres = b + idx * st;
                                if (::kernel::ps2mem::isEeResident(kfres))
                                    kfw3 = RR(kfres + 0xc);
                            }
                        }
                    }
                    AOM_DBG_ERR(
                        "[walk-rootdyn] cc+0x1c0=0x%08x +50=0x%08x kfres=0x%08x kf_w3=0x%08x | "
                        "tag500=0x%08x gate428=0x%08x uS70=%u playPos=%.3f delta=(%.4f,%.4f,%.4f) pos=(%.3f,%.3f,%.3f)\n",
                        (unsigned)mn, k50, kfres, kfw3, (unsigned)*reinterpret_cast<int32_t*>(&ccObj->curMotionRootDyn),
                        (unsigned)*&ccObj->motRootDyn, (unsigned)doRootDyn, (double)*&ccObj->animation.animationFrame,
                        (double)*&ccObj->layout.velocity[0], (double)*&ccObj->layout.velocity[1],
                        (double)*&ccObj->layout.velocity[2], pos ? (double)pos[0] : 0.0, pos ? (double)pos[1] : 0.0,
                        pos ? (double)pos[2] : 0.0);
                }
            }
            if (ccObj->motRootDyn == 0) {
                reinterpret_cast<uint32_t&>(ccObj->motInterpRatio) = 0x3f800000;  // 1.0f
            } else if (doRootDyn) {
                bool useCollisionFinder = false;
                if (((motion->motionFlags >> 19) & 1) != 0) {
                    useCollisionFinder = ccObj->collisionFinderCapacity != 0;
                }
                GetCharaRootDynamics(reinterpret_cast<uint32_t&>(motion->unused_70),
                                     reinterpret_cast<uint32_t&>(ccObj->motInterpRatio), dtBits, blendBits, charObj,
                                     rootDyn, useCollisionFinder ? 1 : 0,
                                     static_cast<int32_t>((motion->motionFlags >> 20) & 1), vec4E0Ptr,
                                     reinterpret_cast<uint8_t*>(&ccObj->rootDynamicsMove));  // GetCharaRootDynamics
            }

            // 0x40090C4C..0x40090CF4: v = cc+0x4d0 with xyz negated; cc+0x450 = the rows of
            // R(*(cc+0x13c)) combined by v's lanes, plus *(cc+0x134) (w forced to 1) times v.w.
            {
                vec4f vf8 = load(vec4E0Ptr);
                vf8.x = -vf8.x;
                vf8.y = -vf8.y;
                vf8.z = -vf8.z;  // vmulbc.xyz.x by -1
                vec4f vf18 = load(::kernel::ps2mem::ps2ptr<void>(
                    static_cast<uint32_t>(static_cast<int32_t>(ccObj->layout.posPtr.addr))));
                vf18.w = VF00.w;  // vmove.w vf18,vf0
                vec4f vf11 = load(::kernel::ps2mem::ps2ptr<void>(
                    static_cast<uint32_t>(static_cast<int32_t>(ccObj->layout.quatPtr.addr))));
                vec4f vf10{}, vf12{}, vf13{}, vf14{}, vf15{}, vf16{}, vf17{};
                vf12.x = VF00.x + VF00.w;
                vf12.y = VF00.y + VF00.w;
                vf12.z = VF00.z + VF00.w;
                vec4f acc = vopmula(vf11, vf12);
                {
                    const vec4f t = vmadd(acc, VF00, VF00);
                    vf11.x = t.x;
                    vf11.y = t.y;
                    vf11.z = t.z;
                }
                {
                    const vec4f t = vmadd(acc, vf11, vf12);
                    vf10.x = t.x;
                    vf10.y = t.y;
                    vf10.z = t.z;
                }
                {
                    const vec4f t = vmul(vf11, vf10);
                    vf13.x = t.x;
                    vf13.y = t.y;
                    vf13.z = t.z;
                }
                acc = vopmula(vf11, vf10);
                {
                    const vec4f t = vmaddbc_w(acc, vf10, vf11);
                    vf15.x = t.x;
                    vf15.y = t.y;
                    vf15.z = t.z;
                }
                {
                    const vec4f t = vmsubbc_w(acc, vf10, vf11);
                    vf16.x = t.x;
                    vf16.y = t.y;
                    vf16.z = t.z;
                }
                acc = vopmula(vf13, vf12);
                {
                    const vec4f t = vmadd(acc, vf13, vf12);
                    vf17.x = t.x;
                    vf17.y = t.y;
                    vf17.z = t.z;
                }
                acc = vopmula(vf15, vf12);
                {
                    const vec4f t = vmadd(acc, VF00, VF00);
                    vf15.x = t.x;
                    vf15.y = t.y;
                    vf15.z = t.z;
                }
                {
                    const vec4f t = vsub(vf12, vf17);
                    vf14.x = t.x;
                    vf14.y = t.y;
                    vf14.z = t.z;
                }
                vf17 = vmove_yz(vf17, vf14);
                vf14 = vmove_y(vf14, vf16);
                vf16 = vmove_y(vf16, vf15);
                vf15 = vmove_y(vf15, vf17);
                vf14 = vmove_z(vf14, vf15);
                vf15 = vmove_z(vf15, vf16);
                vf16 = vmove_z(vf16, vf17);
                acc = vmulabc_x(vf14, vf8);
                acc = vmaddabc_y(acc, vf15, vf8);
                acc = vmaddabc_z(acc, vf16, vf8);
                store(ccObj->rootBasePos, vmaddbc_w(acc, vf18, vf8));
            }

            float cni_f12;
            std::memcpy(&cni_f12, &dtBits, sizeof(float));
            int32_t nodeInterp =
                CalcNodeInterp(static_cast<uint32_t>(charObj), static_cast<int64_t>(static_cast<uint32_t>(motionAddr)),
                               reinterpret_cast<uint8_t*>(&ccObj->rootOffset), cni_f12);  // CalcNodeInterp
            float crf_f12;
            std::memcpy(&crf_f12, &dtBits, sizeof(float));
            float crf_f13;
            std::memcpy(&crf_f13, &blendBits, sizeof(float));
            CalcRootFitting(static_cast<uint32_t>(charObj), static_cast<uint32_t>(motionAddr),
                            reinterpret_cast<uint8_t*>(&ccObj->rootOffset), crf_f12,
                            crf_f13);  // CalcRootFitting

            short nodeCount;
            if (!additionOn) {
                nodeCount = ccObj->layout.nbNodes;
            } else {
                uint32_t fkQuats = static_cast<uint32_t>(ccObj->fkNodeQuaternions);
                if (ccObj->syncMode == ::manager::kSyncModeAdd &&
                    (ccObj->syncAddAnimation.curAnimation.addr != 0 || ccObj->syncCrossfadeRatio < 1.0f)) {
                    float asg_f12;
                    std::memcpy(&asg_f12, &blendBits, sizeof(float));
                    AddSubGeometry(
                        0, asg_f12, 1.0f, ccObj->syncCrossfadeRatio, 0, fkQuats,
                        reinterpret_cast<uint8_t*>(&ccObj->syncAddAnimation.curAnimation),
                        static_cast<uint32_t>(ccObj->skeleton), reinterpret_cast<uint8_t*>(&ccObj->layout.scale[0]),
                        static_cast<std::int32_t>(cell::kernel::IdentityQuaternion),
                        reinterpret_cast<uint8_t*>(&ccObj->syncAddRootPosDelta),
                        reinterpret_cast<uint8_t*>(&ccObj->syncAddRootFrameDelta), ccObj->syncAddNodeQuaternions,
                        0);  // AddSubGeometry
                }
                {
                    float acsg_f12;
                    std::memcpy(&acsg_f12, &blendBits, sizeof(float));
                    AddCharacterClassSubGeometries(nullptr, 0, fkQuats, ccObj,
                                                   static_cast<std::int32_t>(cell::kernel::IdentityQuaternion),
                                                   static_cast<int32_t>(::kernel::xff_import::rd32(
                                                       ::kernel::xff_import::resolveImport("MotRootDyn_ADDITIONAL"))),
                                                   acsg_f12);
                }
                nodeCount = ccObj->layout.nbNodes;
            }

            // Normalize each of nodeCount quats in the array at *(cc+0x2e4).
            {
                int32_t quatAddr = ccObj->fkNodeQuaternions;
                for (int32_t k = static_cast<int32_t>(nodeCount) - 1; k != -1; k--) {
                    vec4f qn = load(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(quatAddr)));
                    {
                        const vu0::vec4f sq = vu0::vmul(qn, qn);
                        qn = vu0::vmulq(
                            qn, vu0::vrsqrt(vu0::VF00.w,
                                            vu0::ps2_fadd(vu0::ps2_fadd(vu0::ps2_fadd(sq.x, sq.y), sq.z), sq.w)));
                    }
                    store(::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(quatAddr)), qn);
                    quatAddr += 0x10;
                }
            }

            {
                float ik_f12;
                std::memcpy(&ik_f12, &dtBits, sizeof(float));
                // a3 = sp+120 (0x40090E44), CalcNodeInterp's result.
                CalcNodeQuaternionWithIK(static_cast<int32_t>(charObj), static_cast<uint32_t>(motionAddr),
                                         reinterpret_cast<uint8_t*>(&ccObj->rootOffset), nodeInterp, ik_f12);
            }
            optionNodeQuatCombine(ccObj);  // option-node post-pass

            int32_t* rootQuatSrc;
            if (!additionOn) {
                rootQuatSrc = ::kernel::ps2mem::ps2ptr<int32_t>(
                    static_cast<uint32_t>(static_cast<int32_t>(ccObj->layout.quatPtr.addr)));
            } else {
                // TWO DIFFERENT markers -- t1 @0x40240e78 then t1 @0x40240e9c.
                // a1 = sp+64 (0x40090E84): a frame slot nothing reads before 0x40090F58 overwrites it.
                static thread_local const std::uintptr_t s_sp64 = ::kernel::ps2mem::createPartition(16, 0x10);
                const uint32_t sp64 = static_cast<uint32_t>(s_sp64);
                float acsg_f12;
                std::memcpy(&acsg_f12, &blendBits, sizeof(float));
                AddCharacterClassSubGeometries(reinterpret_cast<uint8_t*>(&ccObj->layout.rootPos[0]), sp64,
                                               static_cast<uint32_t>(ccObj->fkNodeQuaternions), ccObj,
                                               ccObj->layout.quatPtr.addr, MotRootDyn_AFTERADD, acsg_f12);
                AddCharacterClassSubGeometries(reinterpret_cast<uint8_t*>(&ccObj->layout.rootPos[0]), sp64,
                                               static_cast<uint32_t>(ccObj->fkNodeQuaternions), ccObj,
                                               ccObj->layout.quatPtr.addr, MotRootDyn_AFTERPOSADD, acsg_f12);
                rootQuatSrc = ::kernel::ps2mem::ps2ptr<int32_t>(
                    static_cast<uint32_t>(static_cast<int32_t>(ccObj->layout.quatPtr.addr)));
            }

            uint8_t* rootQuat = reinterpret_cast<uint8_t*>(&ccObj->rootQuaternion);
            // Copy base quat (*(cc+0x13c)) into cc+0x460.
            reinterpret_cast<int32_t&>(ccObj->rootQuaternion[0]) = rootQuatSrc[0];
            reinterpret_cast<int32_t&>(ccObj->rootQuaternion[1]) = rootQuatSrc[1];
            reinterpret_cast<int32_t&>(ccObj->rootQuaternion[2]) = rootQuatSrc[2];
            reinterpret_cast<int32_t&>(ccObj->rootQuaternion[3]) = rootQuatSrc[3];
            uint8_t* vec480Ptr = reinterpret_cast<uint8_t*>(&ccObj->interpRootQuat);

            if (((defRec118->charFlags >> 3) & 1) != 0) {
                vec4f a = load(rootQuat);
                vec4f b = load(ccObj->rootQuatOffset);
                vec4f comb = quat_mul(b, a);  // 0x40090f18: vf12 = cc+0x480 (s7)
                store(rootQuat, comb);

                if (1.0f <= ccObj->motInterpRatio) {
                    reinterpret_cast<uint32_t&>(ccObj->interpRootQuat[0]) =
                        reinterpret_cast<uint32_t&>(ccObj->rootQuaternion[0]);
                    reinterpret_cast<uint32_t&>(ccObj->interpRootQuat[1]) =
                        reinterpret_cast<uint32_t&>(ccObj->rootQuaternion[1]);
                    reinterpret_cast<uint32_t&>(ccObj->interpRootQuat[2]) =
                        reinterpret_cast<uint32_t&>(ccObj->rootQuaternion[2]);
                    reinterpret_cast<uint32_t&>(ccObj->interpRootQuat[3]) =
                        reinterpret_cast<uint32_t&>(ccObj->rootQuaternion[3]);
                } else {
                    uint8_t lastQuat[16];
                    std::memcpy(lastQuat, vec480Ptr, 16);
                    vec4f comb2 = load(rootQuat);
                    float dot = dot4(comb2, load(lastQuat));
                    if (__builtin_bit_cast(int32_t, dot) < 0) {  // bgez on the bits: -0.0 flips
                        vec4f cur = vmulbc_x(load(lastQuat), qmtc2(-1.0f));
                        store(lastQuat, cur);
                    }
                    float w = ccObj->motInterpRatio;
                    vec4f q = lerp(load(lastQuat), comb2, w);  // comb*w + cur*(1-w)
                    {
                        const vu0::vec4f sq = vu0::vmul(q, q);
                        q = vu0::vmulq(
                            q, vu0::vrsqrt(vu0::VF00.w,
                                           vu0::ps2_fadd(vu0::ps2_fadd(vu0::ps2_fadd(sq.x, sq.y), sq.z), sq.w)));
                    }
                    store(vec480Ptr, q);
                }
            }

            uint32_t r36, r13, r10, r11;
            if (gazeOn == 0) {
                int32_t* quatWords = ::kernel::ps2mem::ps2ptr<int32_t>(  // ptr-width: 4-byte cc+0x13c
                    static_cast<uint32_t>(static_cast<int32_t>(ccObj->layout.quatPtr.addr)));
                r36 = quatWords[0];
                r13 = quatWords[1];
                r10 = quatWords[2];
                r11 = quatWords[3];
            } else {
                uint8_t gazeQuat[16];
                // LEG-FLOAT-ABI: real ABI a0=out, a1=chain, f12=FLOAT (disasm
                //   0x40091000: a0=sp+64=gazeQuat, a1=*(sp+132)=motionChain,
                //   f12 = *(*(sp+124) + 8) with *(sp+124) = cc+0x1C0, i.e. cc+0x1C8).
                std::int32_t hasGaze = GetMotionGazeDirInfo(gazeQuat, motionChain,
                                                            ccObj->animation.animationFrame);  // GetMotionGazeDirInfo
                if (hasGaze == 0) {
                    store(gazeQuat, VF00);  // 4009106c sqc2 vf0: the identity quaternion (0,0,0,1)
                } else {
                    uint8_t gazeAxis[16];
                    float gazeAngle = ::kernel::GetQuaternionAxisRotInfo(
                        reinterpret_cast<float*>(gazeAxis),
                        reinterpret_cast<const float*>(gazeQuat));  // GetQuaternionAxisRotInfo
                    ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(
                        reinterpret_cast<float*>(gazeQuat),
                        static_cast<std::int16_t>(
                            static_cast<int>((gazeAngle * ccObj->rootTurnScaleRatio * 32768.0f) / 3.1415925f)),
                        reinterpret_cast<const float*>(gazeAxis));  // SetQuaternionByAxisRotateVWithNoRegularize
                }
                // cc+0x13c is a 4-byte PS2 pointer (rootQ).
                vec4f a = load(::kernel::ps2mem::ps2ptr<void>(
                    static_cast<uint32_t>(static_cast<int32_t>(ccObj->layout.quatPtr.addr))));
                vec4f b = load(gazeQuat);
                vec4f comb = quat_mul(b, a);  // 0x40091094: vf12 = sp+0x40
                store(gazeQuat, comb);

                uint8_t* vec710Ptr = reinterpret_cast<uint8_t*>(&ccObj->blendedGazeQuat);
                if (ccObj->motionBlendOutRatio < 1.0f) {
                    uint8_t lastGazeQuat[16];
                    std::memcpy(lastGazeQuat, vec710Ptr, 16);
                    float dot = dot4(load(gazeQuat), load(lastGazeQuat));
                    if (__builtin_bit_cast(int32_t, dot) < 0) {  // bgez on the bits: -0.0 flips
                        vec4f flip = vmulbc_x(load(lastGazeQuat), qmtc2(-1.0f));
                        store(lastGazeQuat, flip);
                    }
                    float w = ccObj->motionBlendOutRatio;
                    vec4f q = lerp(load(lastGazeQuat), load(gazeQuat), w);
                    {
                        const vu0::vec4f sq = vu0::vmul(q, q);
                        q = vu0::vmulq(
                            q, vu0::vrsqrt(vu0::VF00.w,
                                           vu0::ps2_fadd(vu0::ps2_fadd(vu0::ps2_fadd(sq.x, sq.y), sq.z), sq.w)));
                    }
                    {  // binary normalizes twice here
                        const vu0::vec4f sq = vu0::vmul(q, q);
                        q = vu0::vmulq(
                            q, vu0::vrsqrt(vu0::VF00.w,
                                           vu0::ps2_fadd(vu0::ps2_fadd(vu0::ps2_fadd(sq.x, sq.y), sq.z), sq.w)));
                    }
                    store(vec710Ptr, q);
                    r36 = *reinterpret_cast<uint32_t*>(vec710Ptr);
                    r13 = reinterpret_cast<uint32_t&>(ccObj->blendedGazeQuat[1]);
                    r10 = reinterpret_cast<uint32_t&>(ccObj->blendedGazeQuat[2]);
                    r11 = reinterpret_cast<uint32_t&>(ccObj->blendedGazeQuat[3]);
                } else {
                    vec4f d = load(gazeQuat);
                    store(vec710Ptr, d);
                    r36 = *reinterpret_cast<uint32_t*>(vec710Ptr);
                    r13 = reinterpret_cast<uint32_t&>(ccObj->blendedGazeQuat[1]);
                    r10 = reinterpret_cast<uint32_t&>(ccObj->blendedGazeQuat[2]);
                    r11 = reinterpret_cast<uint32_t&>(ccObj->blendedGazeQuat[3]);
                }
            }
            reinterpret_cast<uint32_t&>(ccObj->gazeRootQuat[0]) = r36;
            reinterpret_cast<uint32_t&>(ccObj->gazeRootQuat[1]) = r13;
            reinterpret_cast<uint32_t&>(ccObj->gazeRootQuat[2]) = r10;
            reinterpret_cast<uint32_t&>(ccObj->gazeRootQuat[3]) = r11;

            if (doRootDyn) {
                GetCharaRootDynamicsAfter(cc, rootDyn, reinterpret_cast<const float&>(dtBits),
                                          reinterpret_cast<const float&>(blendBits));
                ccObj->motRootDyn = rootDyn;
            }

            uint32_t mIdx;
            if (gazeOn == 0) {
                mIdx = ccObj->layout.nodeMatrices2.addr;
            } else {
                GetCharacterClassGazeAddMotions(
                    reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(ccObj->fkNodeQuaternions))),
                    ccObj);
                mIdx = ccObj->layout.nodeMatrices2.addr;
            }
            GetMotionMatrix(static_cast<int32_t>(mIdx), static_cast<int32_t>(ccObj->layout.nodeQuats.addr),
                            static_cast<int32_t>(skeletonAddr), ccObj->fkNodeQuaternions,
                            reinterpret_cast<uint8_t*>(&ccObj->layout.rootPos[0]),
                            reinterpret_cast<uint8_t*>(&ccObj->layout.scale[0]));

            if (additionOn) {
                AddCharacterClassSubGeometriesOfMatrix(
                    ccObj->subGeometryScale, ccObj->layout.nodeMatrices2.get(), ccObj->layout.nodeQuats.addr, ccObj,
                    skeletonAddr, reinterpret_cast<uint8_t*>(&ccObj->layout.rootPos[0]),
                    static_cast<uint32_t>(ccObj->fkNodeQuaternions), MotRootDyn_AFTERPOSADD_NOSKEL);
                AddCharacterClassSubGeometriesOfMatrix(
                    ccObj->subGeometryScale, ccObj->layout.nodeMatrices2.get(), ccObj->layout.nodeQuats.addr, ccObj,
                    skeletonAddr, reinterpret_cast<uint8_t*>(&ccObj->layout.rootPos[0]),
                    static_cast<uint32_t>(ccObj->fkNodeQuaternions), MotRootDyn_AFTERPOSADD_NOSKEL_STEMONLY);
            }

            if (nodeInterp == 0) {
                ccObj->motionNodeMatrices = ccObj->layout.nodeMatrices2.addr;
                ccObj->motionNodeQuaternions = ccObj->layout.nodeQuats.addr;
                ccObj->motionMatrixValid = 1;
            } else {
                ccObj->motionNodeMatrices = static_cast<uint32_t>(ccObj->defaultMotionNodeMatrices);
                ccObj->motionNodeQuaternions = static_cast<uint32_t>(ccObj->defaultMotionNodeQuaternions);
                ccObj->motionMatrixValid = 0;
            }

            aomcc_cutscene_reach_step(cc);
            aomcc_skirt_bones_step(cc);
            UpdateLayoutClassGeometry((&ccObj->layout));
            {
                uint8_t nodeFlags = ccObj->layout.matrixFlags;
                if ((nodeFlags & ::manager::kLayoutNodeSkin) != 0 && ccObj->layout.nbNodes > 0) {
                    int32_t outArr = static_cast<int32_t>(ccObj->layout.nodeMatrices8.addr);
                    std::int32_t idx = 0;
                    while (true) {
                        ::kernel::Mat4* const outM =
                            &::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(outArr))[idx];
                        const ::kernel::Mat4* const srcM = &ccObj->layout.nodeMatrices4.get()[idx];
                        const ::kernel::Mat4* const xfM = &ccObj->initialInverseMatrices.get()[idx];
                        vec4f a0 = load(srcM->m[0]);
                        vec4f a1 = load(srcM->m[1]);
                        vec4f a2 = load(srcM->m[2]);
                        vec4f a3 = load(srcM->m[3]);
                        vec4f x0 = load(xfM->m[0]);
                        vec4f x1 = load(xfM->m[1]);
                        vec4f x2 = load(xfM->m[2]);
                        vec4f x3 = load(xfM->m[3]);
                        store(outM->m[0], vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(a0, x0), a1, x0), a2, x0), a3, x0));
                        store(outM->m[1], vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(a0, x1), a1, x1), a2, x1), a3, x1));
                        store(outM->m[2], vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(a0, x2), a1, x2), a2, x2), a3, x2));
                        store(outM->m[3], vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(a0, x3), a1, x3), a2, x3), a3, x3));
                        idx++;
                        if (ccObj->layout.nbNodes <= idx)
                            break;
                        outArr = static_cast<int32_t>(ccObj->layout.nodeMatrices8.addr);
                    }
                    nodeFlags = ccObj->layout.matrixFlags;
                }
                if ((nodeFlags & ::manager::kLayoutNodeQuats) != 0) {
                    int32_t* rootM = reinterpret_cast<int32_t*>(static_cast<uintptr_t>(  // ptr-width: 4-byte cc+0x154
                        static_cast<uint32_t>(static_cast<int32_t>(ccObj->layout.nodeQuats.addr))));
                    reinterpret_cast<int32_t&>(ccObj->node0Quat[0]) = rootM[0];
                    reinterpret_cast<int32_t&>(ccObj->node0Quat[1]) = rootM[1];
                    reinterpret_cast<int32_t&>(ccObj->node0Quat[2]) = rootM[2];
                    reinterpret_cast<int32_t&>(ccObj->node0Quat[3]) = rootM[3];
                }
                if (AOM_DBG_ON(DiagPalette) && ccObj->layout.nbNodes == 29) {
                    static int s_rm = 0;
                    if (s_rm++ < 1) {
                        auto dump = [&](const char* tag, int32_t base) {
                            if (base == 0) {
                                SDL_Log("[rootmat] %s NULL", tag);
                                return;
                            }
                            const float* m = ::kernel::ps2mem::ps2ptr<const float>(static_cast<uint32_t>(base));
                            SDL_Log("[rootmat] %-13s r0=(%.3f,%.3f,%.3f) r1=(%.3f,%.3f,%.3f) r2=(%.3f,%.3f,%.3f) "
                                    "t=(%.3f,%.3f,%.3f)",
                                    tag, (double)m[0], (double)m[1], (double)m[2], (double)m[4], (double)m[5],
                                    (double)m[6], (double)m[8], (double)m[9], (double)m[10], (double)m[12],
                                    (double)m[13], (double)m[14]);
                        };
                        dump("FK(0x15c)", static_cast<int32_t>(ccObj->layout.nodeMatrices4.addr));
                        dump("invBind(0x2d4)", static_cast<int32_t>(ccObj->initialInverseMatrices.addr));
                        dump("out(0x160)", static_cast<int32_t>(ccObj->layout.nodeMatrices8.addr));
                    }
                }
            }
            aomcc_big_head_apply(cc, 1);

            optionNodeParentChainAccum(ccObj);  // option-node parent-chain pass

            if (ccObj->demoCutFinishFlag != '\0') {
                int32_t* prevPosWords = ::kernel::ps2mem::ps2ptr<int32_t>(  // ptr-width: 4-byte cc+0x138
                    static_cast<uint32_t>(static_cast<int32_t>(ccObj->layout.prevPosPtr.addr)));
                reinterpret_cast<int32_t&>(ccObj->prevPrevPos[0]) = prevPosWords[0];
                reinterpret_cast<int32_t&>(ccObj->prevPrevPos[1]) = prevPosWords[1];
                reinterpret_cast<int32_t&>(ccObj->prevPrevPos[2]) = prevPosWords[2];
                reinterpret_cast<int32_t&>(ccObj->prevPrevPos[3]) = prevPosWords[3];
                UpdateLayoutClassPastGeometry((&ccObj->layout));
                reinterpret_cast<uint32_t&>(ccObj->prevCollisionFinderPos[0]) =
                    reinterpret_cast<uint32_t&>(ccObj->collisionFinderPos[0]);
                reinterpret_cast<uint32_t&>(ccObj->prevCollisionFinderPos[1]) =
                    reinterpret_cast<uint32_t&>(ccObj->collisionFinderPos[1]);
                reinterpret_cast<uint32_t&>(ccObj->prevCollisionFinderPos[2]) =
                    reinterpret_cast<uint32_t&>(ccObj->collisionFinderPos[2]);
                reinterpret_cast<uint32_t&>(ccObj->prevCollisionFinderPos[3]) =
                    reinterpret_cast<uint32_t&>(ccObj->collisionFinderPos[3]);
                UpdateLayoutClassGeometry((&ccObj->layout));
                {
                    uint8_t nodeFlags = ccObj->layout.matrixFlags;
                    if ((nodeFlags & ::manager::kLayoutNodeSkin) != 0 && ccObj->layout.nbNodes > 0) {
                        int32_t outArr = static_cast<int32_t>(ccObj->layout.nodeMatrices8.addr);
                        std::int32_t idx = 0;
                        while (true) {
                            ::kernel::Mat4* const outM =
                                &::kernel::ps2mem::ps2ptr<::kernel::Mat4>(static_cast<std::uint32_t>(outArr))[idx];
                            const ::kernel::Mat4* const srcM = &ccObj->layout.nodeMatrices4.get()[idx];
                            const ::kernel::Mat4* const xfM = &ccObj->initialInverseMatrices.get()[idx];
                            vec4f a0 = load(srcM->m[0]);
                            vec4f a1 = load(srcM->m[1]);
                            vec4f a2 = load(srcM->m[2]);
                            vec4f a3 = load(srcM->m[3]);
                            vec4f x0 = load(xfM->m[0]);
                            vec4f x1 = load(xfM->m[1]);
                            vec4f x2 = load(xfM->m[2]);
                            vec4f x3 = load(xfM->m[3]);
                            store(outM->m[0],
                                  vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(a0, x0), a1, x0), a2, x0), a3, x0));
                            store(outM->m[1],
                                  vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(a0, x1), a1, x1), a2, x1), a3, x1));
                            store(outM->m[2],
                                  vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(a0, x2), a1, x2), a2, x2), a3, x2));
                            store(outM->m[3],
                                  vmaddbc_w(vmaddabc_z(vmaddabc_y(vmulabc_x(a0, x3), a1, x3), a2, x3), a3, x3));
                            idx++;
                            if (ccObj->layout.nbNodes <= idx)
                                break;
                            outArr = static_cast<int32_t>(ccObj->layout.nodeMatrices8.addr);
                        }
                        nodeFlags = ccObj->layout.matrixFlags;
                    }
                    if ((nodeFlags & ::manager::kLayoutNodeQuats) != 0) {
                        int32_t* rootM =
                            reinterpret_cast<int32_t*>(static_cast<uintptr_t>(  // ptr-width: 4-byte cc+0x154
                                static_cast<uint32_t>(static_cast<int32_t>(ccObj->layout.nodeQuats.addr))));
                        reinterpret_cast<int32_t&>(ccObj->node0Quat[0]) = rootM[0];
                        reinterpret_cast<int32_t&>(ccObj->node0Quat[1]) = rootM[1];
                        reinterpret_cast<int32_t&>(ccObj->node0Quat[2]) = rootM[2];
                        reinterpret_cast<int32_t&>(ccObj->node0Quat[3]) = rootM[3];
                    }
                }
                aomcc_big_head_apply(cc, 0);
                optionNodeParentChainAccum(ccObj);
            }

            // Run any queued per-frame callbacks at cc+0x540 (count at cc+0x528).
            {
                uint8_t* shiftCls = reinterpret_cast<uint8_t*>(
                    &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(objAddr))
                         ->scriptCharacter20.character70);
                ::manager::CharacterClass* shiftClsObj = reinterpret_cast<::manager::CharacterClass*>(shiftCls);
                if (static_cast<char>(
                        ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(objAddr))->type) !=
                    ::kernel::kScriptCharObj) {
                    shiftCls = ::kernel::ps2mem::ps2ptr<uint8_t>(0u);
                    shiftClsObj = reinterpret_cast<::manager::CharacterClass*>(shiftCls);
                    if (static_cast<char>(
                            ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(objAddr))->type) ==
                        ::kernel::kScriptLwsOrientObj) {
                        shiftCls = reinterpret_cast<uint8_t*>(
                            &::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientObj>(static_cast<uint32_t>(objAddr))
                                 ->scriptLwsOri20.character70);
                        shiftClsObj = reinterpret_cast<::manager::CharacterClass*>(shiftCls);
                    }
                }
                std::int32_t funcsLeft = static_cast<std::int32_t>(shiftClsObj->motionShiftFuncCount);
                if (funcsLeft < 1) {
                    shiftClsObj->motionShiftFuncCount = 0;
                } else {
                    uint8_t* funcSlot = reinterpret_cast<uint8_t*>(shiftClsObj->motionShiftFuncs);
                    do {
                        uint32_t fn = *reinterpret_cast<uint32_t*>(funcSlot);
                        if (fn != 0) {
                            aomcc_motionShift_exec(fn, objAddr);  // 0x400914D4 jalr, a0 = s3
                            *reinterpret_cast<int32_t*>(funcSlot) = 0;
                        }
                        funcsLeft--;
                        funcSlot += 4;
                    } while (funcsLeft != 0);
                    shiftClsObj->motionShiftFuncCount = 0;
                }
            }
        }();
    }
    {
        ::manager::LayoutClass* layoutClass = ::manager::GetLayoutClass(
            ::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(charObj)));  // GetLayoutClass
        ::manager::LayoutClass* lc = layoutClass;
        if (static_cast<int32_t>(lc->clothDefs.addr) != 0) {
            ::manager::CharacterClass* clothCls =
                &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(objAddr))
                     ->scriptCharacter20.character70;
            if (static_cast<char>(
                    ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(objAddr))->type) !=
                ::kernel::kScriptCharObj) {
                clothCls = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(0u);
                if (static_cast<char>(
                        ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(objAddr))->type) ==
                    ::kernel::kScriptLwsOrientObj)
                    clothCls = &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(objAddr))
                                    ->scriptCharacter20.character70;
            }
            if (clothCls->clothUpdateDisable == '\0') {
                if (lc->hasGeometryPointer != 0) {
                    std::int32_t grabbed =
                        static_cast<std::int32_t>(::manager::GetGeometryPointerObject(&lc->geometryPointer));
                    if (grabbed != 0) {
                        char grabbedType =
                            static_cast<char>(::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(
                                                  static_cast<std::uint32_t>(static_cast<uint32_t>(grabbed)))
                                                  ->type);
                        int32_t grabbedCls = static_cast<int32_t>(grabbed) + 0x90;
                        ::manager::CharacterClass* grabbedClsObj =
                            ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(static_cast<std::uint32_t>(grabbedCls));
                        if (grabbedType != '\t' && grabbedType != '\x16') {
                            grabbedCls = 0;
                            grabbedClsObj = ::kernel::ps2mem::ps2ptr<::manager::CharacterClass>(
                                static_cast<std::uint32_t>(grabbedCls));
                        }
                        if (grabbedCls != 0 &&
                            (grabbedClsObj->clothResetSteps & ::manager::kClothResetStepsMask) != 0) {
                            clothCls->clothResetSteps =
                                grabbedClsObj->clothResetSteps & ::manager::kClothResetStepsMask;
                        }
                    }
                }
                uint8_t* clothStepByte = &clothCls->clothResetSteps;
                if (*clothStepByte != 0) {
                    // Zero the cloth-dynamics work header at lc+0x30, then run cloth+reset.
                    reinterpret_cast<uint32_t&>(lc->velocity[0]) = 0;
                    reinterpret_cast<uint32_t&>(lc->velocity[1]) = 0;
                    reinterpret_cast<uint32_t&>(lc->velocity[2]) = 0;
                    reinterpret_cast<uint32_t&>(lc->velocity[3]) = 0;
                    GetLayoutClassWindGeometry(layoutClass, ::kernel::ps2mem::ps2ptr<const float>(
                                                                static_cast<std::uint32_t>(cell::kernel::ZeroVector)));
                    GetClothDynamics(static_cast<int32_t>(charObj), reinterpret_cast<const float&>(dtBits),
                                     reinterpret_cast<const float&>(blendBits), 1, 0);
                    ResetClothDynamics(static_cast<int32_t>(charObj));
                    uint8_t bv = *clothStepByte;
                    if ((bv & ::manager::kClothResetStepsMask) != 0) {
                        int32_t stepsLeft = (bv & ::manager::kClothResetStepsMask) - 2;
                        do {
                            GetClothDynamics(static_cast<int32_t>(charObj), reinterpret_cast<const float&>(dtBits),
                                             reinterpret_cast<const float&>(blendBits), 1, 0);
                            bool more = stepsLeft != -1;
                            stepsLeft--;
                            if (!more)
                                break;
                        } while (true);
                        bv = *clothStepByte;
                    }
                    *clothStepByte = bv | ::manager::kClothResetDone;
                }
                int32_t collisionMode = 2;
                int32_t typeGroup = clothCls->characterTypeGroups + clothCls->characterType * 4;
                ::manager::ClothWork* const lcClothWork = lc->clothWork.get();
                if (lcClothWork->chainDetectFunc == 0) {
                    // The surface-detect slot holds a PS2 GAMECORE address
                    // (nico_playerClothOverSurfDetectFunc): routed, never called raw.
                    const uint32_t cbAddr = lcClothWork->overSurfDetectFunc;
                    int32_t surfHit = 0;
                    if (cbAddr == 0) {
                        collisionMode = (clothCls->waterIn == '\0') ? 1 : 0;
                    } else if (aomcc_cloth_surfDetect(cbAddr, static_cast<int32_t>(charObj), typeGroup, &surfHit)) {
                        collisionMode = (surfHit != 0) ? 1 : 0;
                    } else {
                        // HOST CHOICE: an unmapped address (reported by the bridge) takes the
                        // no-callback arm, as the getClothGeometry twin does.
                        collisionMode = (clothCls->waterIn == '\0') ? 1 : 0;
                    }
                }
                GetClothDynamics(static_cast<int32_t>(charObj), reinterpret_cast<const float&>(dtBits),
                                 reinterpret_cast<const float&>(blendBits), collisionMode, typeGroup);
            }
        }

        // Debug AABB epilogue: draw bounding boxes if cc+0x1068+0x3c >= 0 and the
        // object moved less than that distance from its previous matrix at cc+0x134.
        float animTableDist =
            ::kernel::ps2mem::ps2ptr<const ::manager::CharacterClassDef>(charClass->classDef)->animeTableDistance;
        if (0.0f <= animTableDist) {
            vec4f cur = load(reinterpret_cast<void*>(static_cast<uintptr_t>(reinterpret_cast<intptr_t>(viewPos))));
            vec4f prev = load(::kernel::ps2mem::ps2ptr<const void>(
                static_cast<uint32_t>(static_cast<const int32_t>(charClass->layout.posPtr.addr))));
            vec4f d = vsub(cur, prev);
            // 0x400916A0..0x400916A8: vmul.xyz; vaddbc.x.y; vaddbc.x.z
            float distSq = dot3(d, d);
            if (distSq < ::vu0::ps2_fmul(animTableDist, animTableDist)) {
                uint8_t* cc2 = reinterpret_cast<uint8_t*>(
                    &::kernel::ps2mem::ps2ptr<::manager::ScriptCharObj>(static_cast<uint32_t>(objAddr))
                         ->scriptCharacter20.character70);
                ::manager::CharacterClass* cc2Obj = reinterpret_cast<::manager::CharacterClass*>(cc2);
                if (static_cast<char>(
                        ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(objAddr))->type) !=
                    ::kernel::kScriptCharObj) {
                    cc2 = ::kernel::ps2mem::ps2ptr<uint8_t>(0u);
                    cc2Obj = reinterpret_cast<::manager::CharacterClass*>(cc2);
                    if (static_cast<char>(
                            ::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<std::uint32_t>(objAddr))->type) ==
                        ::kernel::kScriptLwsOrientObj) {
                        cc2 = reinterpret_cast<uint8_t*>(
                            &::kernel::ps2mem::ps2ptr<::manager::ScriptLwsOrientObj>(static_cast<uint32_t>(objAddr))
                                 ->scriptLwsOri20.character70);
                        cc2Obj = reinterpret_cast<::manager::CharacterClass*>(cc2);
                    }
                }
                ExecAnimeTableInfo(cc2Obj->animation.animationFrame * cc2Obj->animation.invMotionStretchRatio,
                                   reinterpret_cast<int32_t*>(&cc2Obj->animation.animeFrameTableInfo.eventTableA),
                                   static_cast<int32_t>(charObj));
                int32_t loopCount;
                ::manager::AdditionMotion* boxPtr;
                if (cc2Obj->syncMode == ::manager::kSyncModeAdd) {
                    if (::kernel::ps2mem::ps2ptr<::manager::ControlModeDef>(cc2Obj->controlMode)->syncSlotKind < 0) {
                        loopCount = cc2Obj->additionMotionCount;
                    } else {
                        if (cc2Obj->syncAddAnimation.curAnimation.addr != 0 &&
                            reinterpret_cast<uint8_t*>(&cc2Obj->syncAddAnimation.curAnimation) != nullptr) {
                            ExecAnimeTableInfo(
                                cc2Obj->syncAddAnimation.animationFrame *
                                    cc2Obj->syncAddAnimation.invMotionStretchRatio,
                                reinterpret_cast<int32_t*>(&cc2Obj->syncAddAnimation.animeFrameTableInfo.eventTableA),
                                static_cast<int32_t>(charObj));
                        }
                        loopCount = cc2Obj->additionMotionCount;
                    }
                } else {
                    loopCount = cc2Obj->additionMotionCount;
                }
                boxPtr =
                    ::kernel::ps2mem::ps2ptr<::manager::AdditionMotion>(static_cast<uint32_t>(cc2Obj->additionMotions));
                if (0 < loopCount) {
                    do {
                        if (-1 < boxPtr->state) {
                            ExecAnimeTableInfo(boxPtr->animationFrame * boxPtr->invMotionStretchRatio,
                                               boxPtr->animeFrameTableInfo, static_cast<int32_t>(charObj));
                        }
                        loopCount--;
                        ++boxPtr;
                    } while (loopCount != 0);
                }
            }
        }
        charClass->preprocessDone = 0;
    }
}
