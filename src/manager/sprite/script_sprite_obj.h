#include "sprite_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
#include "../tex/nto_header_struct.h"
#include "sprite_part_tex_backend.h"
#include "../geometry/layout_class_struct.h"
#include "../particle/particle_effect_struct.h"
#include "../particle/particle_geo_state_struct.h"
#include "sprite_menu_class_struct.h"
#include "script_sprite_rec_struct.h"
#include "tex_list_def_struct.h"

namespace manager {

// from game_util.h (circular)
inline void* get_particle_effect(void* particle_ptr);
inline int32_t get_particle_state(int32_t particleObj);
inline void splitFloatFractionalPart(float value, float* outFrac, float* outWhole);
inline int32_t getArrayElementWithClampToLast(int64_t, int32_t arrayObj, int64_t, int32_t index);
inline void* malloc_from_root_partition(size_t size);

// from render_state.h (circular)
inline void* spriteCreateObject(void* allocator, void* texData);
inline void spriteSetPosition(void* spriteObj, float x, float y);
inline void spriteSetScale(void* spriteObj, float scaleX, float scaleY);
inline void spriteSetRotation(void* spriteObj, float rotation);
inline void spriteSetColor(void* spriteObj, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
inline void spriteSetBlendMode(void* spriteObj, int32_t mode, int32_t srcFactor, int32_t dstFactor);
inline void spriteSetPriority(void* spriteObj, int32_t priority);
inline void spriteSetTextureCoordinateUV(void* spriteObj, float u0, float v0, float width, float height);

// defined later in this file (ordering)
inline uint32_t KickParticleGetResourceId(int particleHandle);
inline bool set_npe_blend_ratio_particle_emitter(float blendRatio, uint64_t param2, uint64_t emitterId);
inline bool set_generate_particle_flag(uint64_t unused, uint64_t emitterId, int32_t flag);
inline void particleBatchTransform(ParticleEmitter* emitter, ParticleEffect* effect, ParticleEffectLod* lod);
inline void particleRenderWithClamp(ParticleEmitter* emitter, int32_t renderMode, ParticleEffectLod* lod,
                                    int32_t renderType, const void* textureParam);
inline void particleProcessLoop(ParticleEmitter* emitter, ParticleEffect* effect, ParticleEffectLod* lod,
                                uint8_t* matrixStack);
inline void renderParticleList(uint8_t* particleSystem, uint64_t emitterData, uint8_t* effectData,
                               uint64_t matrixStack);
inline void particleRenderMotionBlur(ParticleEmitter* emitter, ParticleEffect* effect, ParticleEffectLod* lod);
inline void particleRenderSetup(ParticleEmitter* emitter, ParticleEffect* effect, ParticleEffectLod* lod);
inline void get_particle_parameter_blend_disp(float blendWeight, float* out, int32_t emitterClass, int64_t lodPtr,
                                              int32_t emitterIndex);
inline void particleRenderBillboard(ParticleEmitter* emitter, uint8_t* emitterData, float* blendedParam,
                                    uint8_t* matrixStack);
inline int32_t get_main_particle_effect_lod_from_sheet(const SParticleSheetData* effectSheet);
inline void* get_top_particle_effect_from_lod(uint8_t* lod);
inline int32_t get_particle_emitter_from_emitter_id(int32_t emitterId);

// ---- forward decls for circular headers that define these as inline ----

// ptclDisplayListGet: returns packet ptr (void*), not int32_t — fix the return type
inline void* ptclDisplayListGet(int32_t index);
// ptclDisplayListPut (particle/ptclman_build_mat_packet.h)
inline void ptclDisplayListPut(int32_t layerIndex);
// ptclmanBegin/End (particle/ptclman_build_mat_packet.h, particle/particle.h)
inline void ptclmanBegin();
inline void ptclmanEnd();
// transMicroCode (render/micro_code_manager.h)
inline void transMicroCode(int32_t microcodeId);
// gluGetBrightness (render/gl_state.h)
inline float gluGetBrightness(const float* rgb);
// computeFadeScaleFactor (effects/effect_fade_render_state.h)
inline float computeFadeScaleFactor(const ParticleRecord* particle);
// setupEffectRenderState (effects/effect_fade_render_state.h)
inline void setupEffectRenderState(uint64_t emitter, int effect, uint64_t lod);
// simpleRenderSetup (effects/effect_fade_render_state.h)
inline void simpleRenderSetup();
// matrixTransformAndRender4x4 (particle/particle_batch.h)
inline void matrixTransformAndRender4x4(void* a0, const float* a1, const void* a2);

// ptclmanBuildMatPacket — multiple call signatures; declare both overloads
// Overload A: (int32_t texId, float* pos1, float* pos2) — particleRenderWithClamp call sites
// Overload B: (uint8_t* texPtr, float a, float b, uint64_t c, uint64_t d) — particleProcessLoop
inline void ptclmanBuildMatPacket(float alpha1, float alpha2, int32_t blendMode);

inline void ptclmanBuildEnvPacket(float fogScale, const void* lightColor, int texState, const void* matrixPtr,
                                  const void* lightPtr, const void* extraPtr);

void ptclmanBuildVtxPacket(void* vertexData, int32_t count);

// GetScriptObjWorkSize is declared extern "C" in the block above

// ============================================================================

// Exact port of initScriptSpriteObj (RETAIL MANAGER 0x40286B20)
// UPGRADED: mods -- initScriptSpriteObj is hookable
inline void* initScriptSpriteObj(void* param1, uint8_t* param2Raw, uint32_t param3, uint32_t param4, uint32_t param5,
                                 uint32_t param6) {
    AOM_MOD_HOOK(initScriptSpriteObj, param1, param2Raw, param3, param4, param5, param6);
    ::manager::ScriptSpriteObjDef* const param2 = reinterpret_cast<::manager::ScriptSpriteObjDef*>(param2Raw);
    // The frame, in the low-4GB arena: CreateScriptSpriteObj narrows its a2 to a 4-byte word.
    static thread_local const std::uintptr_t s_stackBuf = ::kernel::ps2mem::createPartition(208, 0x10);
    uint8_t* const stackBuf = reinterpret_cast<uint8_t*>(s_stackBuf);

    // Prologue: t3 = param2+4 is the packed-reference FIELD ADDRESS; v1 = *(param2+4) the word.
    uint8_t* partDefsField = reinterpret_cast<uint8_t*>(&param2->partDefsRef);  // addiu t3,t2,4
    uint32_t partDefsWord = *reinterpret_cast<uint32_t*>(partDefsField);        // lw v1,0(t3)
    uint32_t label = param2->unused_label;                                      // lw a1,0(t2)

    // Resolve the packed object reference: low 18 bits = back-offset from the field address.
    uint32_t refOffset = partDefsWord & ::kernel::ps2mem::kBackRefOffsetMask;  // and v0,v1,0x0003ffff
    uint32_t partDefs;                                                         // resolved part-defs address
    if (refOffset != 0) {                                                      // beq v0,zero,0x400ceaf0
        uint8_t* refBase = partDefsField - refOffset;                          // subu v0,t3,v0
        partDefs = *reinterpret_cast<uint32_t*>(refBase);                      // lw a0,0(v0)
    } else {
        partDefs = 0;  // daddu a0,zero,zero
    }

    int32_t partCount;    // t5
    if (partDefs == 0) {  // beq a0,zero,0x400ceb10
        partCount = 0;    // daddu t5,zero,zero
    } else {
        // lui v0,0x4003 ; lw v1,0x2f94(v0) -> load the DldSysUndefSymbol sentinel VALUE,
        // then compare the resolved VALUE against it.
        extern int32_t DldSysUndefSymbol;
        uint32_t sentinel = static_cast<uint32_t>(DldSysUndefSymbol);
        if (partDefs == sentinel) {  // beql a0,v1,0x400ceb14 (branch-likely)
            partCount = 0;           //   delay: daddu t5,zero,zero — runs ONLY when taken
        } else {
            partCount =
                static_cast<int32_t>(::kernel::ps2mem::ps2ptr<::kernel::SheetHeader>(partDefs)->count);  // lw t5,12(a0)
        }
    }

    // Assemble the 96-byte def block at sp+0x60. All fields are read from param2 directly.
    ::manager::ScriptSpriteObjCreateParam* const tempDef =
        reinterpret_cast<::manager::ScriptSpriteObjCreateParam*>(stackBuf + 0x60);

    tempDef->unused_label = label;                              // sp+96  = *(param2+0x00)
    tempDef->partDefsRef = (uint32_t)(uintptr_t)partDefsField;  // sp+100 = param2+4 (packed-ref field addr)
    tempDef->partCount = partCount;                             // sp+104 = t5 (word 12 of the resolved part defs)
    tempDef->posX = param2->posX;                               // sp+108 = *(param2+0x18) (f8)
    tempDef->posY = param2->posY;                               // sp+112 = *(param2+0x1c) (f7)
    tempDef->scaleX = param2->scaleX;                           // sp+116 = *(param2+0x20) (f6)
    tempDef->scaleY = param2->scaleY;                           // sp+120 = *(param2+0x24) (f0)
    tempDef->angle = param2->angle;                             // sp+124 = *(param2+0x28) (f1)
    tempDef->unused_20 = param2->unused_2C;                     // sp+128 = *(param2+0x2c)
    tempDef->fade = param2->fade;                               // sp+132 = *(param2+0x30) (f2)
    tempDef->fadeInTime = param2->fadeInTime;                   // sp+136 = *(param2+0x34) (f3)
    tempDef->holdTime = param2->holdTime;                       // sp+140 = *(param2+0x38) (f4)
    tempDef->fadeOutTime = param2->fadeOutTime;                 // sp+144 = *(param2+0x3c) (f5)
    tempDef->layerIndex = param2->layerIndex;                   // sp+148 = *(param2+0x40)
    tempDef->deleteFunc = param2->deleteFunc;                   // sp+152 = *(param2+0x14)
    tempDef->scriptThreadEntry = param2->scriptThreadEntry;     // sp+156 = *(param2+0x08)
    tempDef->scriptArgument = param3;                           // sp+160 = t6 (param3)
    tempDef->scriptStackSize = param2->scriptStackSize;         // sp+164 = *(param2+0x0c)
    tempDef->scriptPriority = param5;                           // sp+168 = t0 (param5)
    tempDef->scriptParentObj = param4;                          // sp+172 = a3 (param4)
    tempDef->scriptKeepAfterThreadEnd = param6;                 // sp+176 = t1 (param6)
    tempDef->scriptEditWorkDef = 0;                             // sp+180 = 0
    tempDef->scriptMoveCtrlParamRef = 0;                        // sp+184 = 0
    tempDef->scriptDataRef = 0;                                 // sp+188 = 0

    // Copy 96-byte def block from sp+0x60 down to sp+0x00
    // (Assembly uses an ld/sd loop copying 32 bytes per iteration, 3 iterations.)
    std::memcpy(stackBuf, tempDef, 96);

    // jal 0x4028f9a8: CreateScriptSpriteObj(pool, *(param2+0x10), &block@sp).
    return reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(
        CreateScriptSpriteObj(reinterpret_cast<uint64_t>(param1), static_cast<int32_t>(param2->extraWorkSize),
                              reinterpret_cast<uint64_t>(stackBuf)))));
}

inline int32_t CreateScriptSpriteMenuObj(uint32_t pool, uint32_t defSize, const uint32_t* block);

// Exact port of initScriptSpriteMenuObj (RETAIL MANAGER 0x40286C78)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4027EC00 -- the def carries five language refs, fields from +0x18
// UPGRADED: mods -- initScriptSpriteMenuObj is hookable
inline int32_t initScriptSpriteMenuObj(uint32_t pool, uint32_t scriptDef, uint32_t work, uint32_t a3, uint32_t t0,
                                       uint32_t t1) {
    AOM_MOD_HOOK(initScriptSpriteMenuObj, pool, scriptDef, work, a3, t0, t1);
    namespace pm = ::kernel::ps2mem;
    extern int32_t DldSysUndefSymbol;
    const uint32_t langRef = scriptDef + static_cast<uint32_t>(::sheetFsLanguageCode) * 4u;
    const uint32_t back = *pm::ps2ptr<uint32_t>(langRef) & ::kernel::ps2mem::kBackRefOffsetMask;
    const int32_t langSheet = back ? static_cast<int32_t>(*pm::ps2ptr<uint32_t>(langRef - back)) : 0;
    const int32_t langEntryCount =
        (langSheet != 0 && langSheet != DldSysUndefSymbol)
            ? static_cast<int32_t>(pm::ps2ptr<::kernel::SheetHeader>(static_cast<uint32_t>(langSheet))->count)
            : 0;
    uint32_t blk[19] = {0};
    blk[0] = static_cast<uint32_t>(langEntryCount);                          // sp+80
    blk[1] = scriptDef + static_cast<uint32_t>(::sheetFsLanguageCode) * 4u;  // sp+84, re-read at 0x40286ce4
    blk[2] = pm::ps2ptr<::manager::ScriptSpriteMenuObjDef>(scriptDef)->posX;
    blk[3] = pm::ps2ptr<::manager::ScriptSpriteMenuObjDef>(scriptDef)->posY;
    blk[4] = pm::ps2ptr<::manager::ScriptSpriteMenuObjDef>(scriptDef)->scaleX;
    blk[5] = pm::ps2ptr<::manager::ScriptSpriteMenuObjDef>(scriptDef)->scaleY;
    blk[6] = pm::ps2ptr<::manager::ScriptSpriteMenuObjDef>(scriptDef)->angle;
    blk[7] = pm::ps2ptr<::manager::ScriptSpriteMenuObjDef>(scriptDef)->fade;
    blk[8] = pm::ps2ptr<::manager::ScriptSpriteMenuObjDef>(scriptDef)->layerIndex;
    blk[9] = pm::ps2ptr<::manager::ScriptSpriteMenuObjDef>(scriptDef)->deleteFunc;
    blk[10] = pm::ps2ptr<::manager::ScriptSpriteMenuObjDef>(scriptDef)->scriptThreadEntry;
    blk[11] = work;
    blk[12] = pm::ps2ptr<::manager::ScriptSpriteMenuObjDef>(scriptDef)->scriptStackSize;
    blk[13] = t0;
    blk[14] = a3;
    blk[15] = t1;
    return CreateScriptSpriteMenuObj(pool, pm::ps2ptr<::manager::ScriptSpriteMenuObjDef>(scriptDef)->extraWorkSize,
                                     blk);
}

#include "../particle/init_particle_object.h"

extern "C" void aomcc_particle_execGeoCallback(uint32_t ps2CodeWord, uint8_t* a0, int32_t a1, uint8_t* a2, int32_t a3,
                                               void* t0);
extern "C" void aomcc_particle_execEmitCallback(uint32_t ps2CodeWord, int32_t a0, uint8_t* a1, int32_t a2);
// Exact port of updateParticleGeo (RETAIL MANAGER 0x40289C40)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x40281940 -- emit gated on objClass+0x90 x vs 0.5 and state+0x21; scale copy always
// UPGRADED: mods -- updateParticleGeo is hookable
// Slots 11 and 12 are 4-byte PS2 code words (the callers store 0x40288B30 / 0x40288B18 and
// 0x40288B48 / 0), run through aomcc_particle_execGeoCallback / execEmitCallback.
inline void updateParticleGeo(int32_t arg1, int32_t arg2, int32_t arg3, uint8_t* layoutObjP, int32_t nodeIndex,
                              int32_t stateW, uint8_t* parentP, int32_t arg8, uint8_t* effectP, int32_t dispatchGate,
                              uint32_t geoCallback, uint32_t emitCallback) {
    AOM_MOD_HOOK(updateParticleGeo, arg1, arg2, arg3, layoutObjP, nodeIndex, stateW, parentP, arg8, effectP,
                 dispatchGate, geoCallback, emitCallback);
    using namespace vu0;
    namespace pm = ::kernel::ps2mem;

    // Frame -224.  sp goes to the geo callback as t0 and kickParticle keeps it as a 4-byte word.
    static thread_local const std::uintptr_t s_frame = pm::createPartition(224, 0x10);
    uint8_t* const sp = reinterpret_cast<uint8_t*>(s_frame);
    float* const sp10 = reinterpret_cast<float*>(sp + 0x10);
    float* const sp40 = reinterpret_cast<float*>(sp + 0x40);
    float* const sp50 = reinterpret_cast<float*>(sp + 0x50);
    float* const sp60 = reinterpret_cast<float*>(sp + 0x60);
    float* const sp16 = sp10;
    float* const sp64 = sp40;
    float* const sp80 = sp50;
    float* const nodePos = sp60;

    const uint32_t layoutObj = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(layoutObjP));  // s7
    const uint32_t state = static_cast<uint32_t>(stateW);                                            // s4
    const ::manager::ParticleGeoStateRec* const st = ::kernel::ps2mem::ps2ptr<::manager::ParticleGeoStateRec>(state);
    ::manager::LayoutClass* const layoutClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutObj)))));  // s2
    ::manager::LayoutClass* const objClass =
        ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(arg2)))));  // s3
    bool mainPath = true;
    const uint32_t parent = static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(parentP));
    if (st->parentFollowMode != 0 && parent != 0) {
        ::manager::LayoutClass* const parentClass =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(parent)))));
        const int32_t follow = get_particle_camera_follow_attr_from_effect_id(
            static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<std::uintptr_t>(effectP))));
        if (static_cast<uint32_t>(follow - 2) < 2u) {
            store(pm::ps2ptr<float>(static_cast<uint32_t>(objClass->quatPtr.addr)),
                  quat_mul(load(st->localQuat),
                           load(pm::ps2ptr<float>(static_cast<uint32_t>(parentClass->quatPtr.addr)))));
        }
        if (follow == 1 || follow == 3) {
            const vec4f negOne = {-1.0f, 0.0f, 0.0f, 0.0f};  // qmtc2; lane x read
            store(reinterpret_cast<float*>(sp), vmulbc_xyz_x(load(st->localPos), negOne));
            const float* m = pm::ps2ptr<float>(static_cast<uint32_t>(parentClass->nodeMatrices2.addr));
            store(pm::ps2ptr<float>(static_cast<uint32_t>(objClass->posPtr.addr)),
                  mat4_mul_vec4(load(m), load(m + 4), load(m + 8), load(m + 12), load(reinterpret_cast<float*>(sp))));
        }
        const uint32_t point = layoutClass->posPtr.addr;
        const int32_t mode = static_cast<int32_t>(st->parentFollowMode);
        const CameraContext* const cameraCtx = iosgluGetCameraContext();
        const uint32_t clip = ClipPoint(pm::ps2ptr<float>(static_cast<uint32_t>(point)), cameraCtx->matrix5A0);
        if (mode == 2 && clip != 0)
            return;        // 0x400D1AE4
        mainPath = false;  // -> 0x400D1C64
    }

    if (mainPath) {
        const uint32_t outQuat = objClass->quatPtr.addr;  // s2
        ::manager::LayoutClass* const lc =
            ::kernel::ps2mem::ps2ptr<::manager::LayoutClass>(reinterpret_cast<std::uintptr_t>(
                ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(layoutObj)))));
        const uint32_t outPos = objClass->posPtr.addr;  // s6
        const float* quat;                              // s0
        const float* mtx;                               // s1
        if (nodeIndex < 0 || (nodeIndex > 0 && (nodeIndex & ::manager::kMotionOptionNode) != 0)) {
            GetMotionNodeQuaternionPosToolCoord(sp80, nodePos, static_cast<int>(layoutObj), nodeIndex, 1);
            {
                ::vu0::vec4f r0, r1, r2;
                ::vu0::quat_matrix_rows(::vu0::load(sp80), r0, r1, r2);
                ::vu0::store(sp16, r0);
                ::vu0::store(sp16 + 4, r1);
                ::vu0::store(sp16 + 8, r2);
            }
            store(sp16 + 12, vmove_w(load(nodePos), VF00));
            quat = sp80;
            mtx = sp16;
        } else {
            mtx = &lc->nodeMatrices4.get()[nodeIndex].m[0][0];
            quat =
                pm::ps2ptr<float>(static_cast<uint32_t>(lc->nodeQuats.addr + (static_cast<uint32_t>(nodeIndex) << 4)));
        }
        float* const q = pm::ps2ptr<float>(static_cast<uint32_t>(outQuat));
        store(q, quat_mul(load(st->localQuat), load(quat)));
        const vec4f vf14 = load(q);
        store(q, vmulq(vf14, vrsqrt(VF00.w, dot4(vf14, vf14))));
        store(pm::ps2ptr<float>(static_cast<uint32_t>(outPos)),
              mat4_mul_vec4(load(mtx), load(mtx + 4), load(mtx + 8), load(mtx + 12), load(st->localPos)));
    }

    {
        float* const m = pm::ps2ptr<float>(static_cast<uint32_t>(objClass->nodeMatrices2.addr));
        const float* const quat = pm::ps2ptr<float>(static_cast<uint32_t>(objClass->quatPtr.addr));
        const float* const pos = pm::ps2ptr<float>(static_cast<uint32_t>(objClass->posPtr.addr));
        {
            ::vu0::vec4f r0, r1, r2;
            ::vu0::quat_matrix_rows(::vu0::load(quat), r0, r1, r2);
            ::vu0::store(m, r0);
            ::vu0::store(m + 4, r1);
            ::vu0::store(m + 8, r2);
        }
        store(m + 12, vmove_w(load(pos), VF00));
    }

    float* const scale = &objClass->scale[0];  // s5
    if (dispatchGate != 0) {
        if (emitCallback != 0) {
            // Emit once on the crossing: shown (scale x > 0.5) and state+0x21 clear, or hidden and +0x21 set.
            if (0.5f < scale[0]) {
                if (st->visible == 0)
                    aomcc_particle_execEmitCallback(emitCallback, arg8, effectP, 0);
            } else if (st->visible != 0) {
                aomcc_particle_execEmitCallback(emitCallback, arg8, effectP, 1);
            }
        }
    } else if (st->runGeoCallback != 0) {
        ::kernel::SetQuaternionByAxisRotateVWithNoRegularize(sp80, static_cast<std::int16_t>(-32768), ::XUnitVector);
        store(sp64, quat_mul(load(sp80), load(::IdentityQuaternion)));
        SetGeometryPointerNodePosState(reinterpret_cast<::manager::GeometryPointer*>(sp), arg2, 0, sp64,
                                       const_cast<float*>(::ZeroPoint));
        aomcc_particle_execGeoCallback(geoCallback, effectP, arg3, layoutObjP, arg1, sp);
    }

    // objClass+0x90 is the layout-class scale (SetLayoutClassScaleElem): state+0x21 shows or hides the geo.
    std::memcpy(scale, st->visible != 0 ? ::All1Vector : ::ZeroPoint, 16);
}

// Exact port of updateParticleDissolveGeo (PREVIEW MANAGER 0x40288828)
// UPGRADED: mods -- updateParticleDissolveGeo is hookable
inline void updateParticleDissolveGeo(int32_t stackParam1, int32_t obj1, int32_t obj2, uint8_t* particleBase,
                                      int32_t layoutType, int32_t param6, uint8_t* layoutBase, int32_t param8,
                                      uint8_t* callbackParam, int32_t dispatchMode, uint32_t geoCallback,
                                      uint32_t emitCallback) {
    AOM_MOD_HOOK(updateParticleDissolveGeo, stackParam1, obj1, obj2, particleBase, layoutType, param6, layoutBase,
                 param8, callbackParam, dispatchMode, geoCallback, emitCallback);
    updateParticleGeo(stackParam1, obj1, obj2, particleBase, layoutType, param6, layoutBase, param8, callbackParam,
                      dispatchMode, geoCallback, emitCallback);

    if (param8 == 0)
        return;  // 0x400D8868 beq s0,zero

    const uint32_t resourceId = KickParticleGetResourceId(param8);  // 0x400D8870
    const float blendRatio = ::kernel::ps2mem::ps2ptr<::manager::ParticleGeoStateRec>(static_cast<uint32_t>(param6))
                                 ->blendRatio;  // 0x400D887C
    set_npe_blend_ratio_particle_emitter(       // 0x400D8894 tail `j`
        blendRatio, reinterpret_cast<uint64_t>(callbackParam), static_cast<uint64_t>(resourceId));
}

#include "sprite_menu_class_accessors.h"

// Exact port of stateMachineDispatcher (RETAIL MANAGER 0x402995B0)
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F2C8 -- the layer state is the low nibble of layer+8
// UPGRADED: mods -- stateMachineDispatcher is hookable
inline void stateMachineDispatcher(int32_t* layerPtr) {
    AOM_MOD_HOOK(stateMachineDispatcher, layerPtr);
    namespace pm = ::kernel::ps2mem;
    const uint32_t layer = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(layerPtr));
    ::manager::SpriteMenuLayer* const lay = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer);
    const uint32_t st = lay->state & ::manager::kSpriteLayerStateMask;
    if (st != ::manager::kSpriteLayerFadeInRequest && st != ::manager::kSpriteLayerFadeOutRequest)
        return;
    retailSpriteMenuInit(layerPtr, pm::ps2ptr<::manager::SpriteMenuLayerDef>(lay->layerDef)->animType);
    lay->state = (lay->state & ~::manager::kSpriteLayerStateMask) |
                 (st == ::manager::kSpriteLayerFadeInRequest ? ::manager::kSpriteLayerFadingIn
                                                             : ::manager::kSpriteLayerFadingOut);
}

// Exact port of SpriteMenuSetDispFlagAll (RETAIL MANAGER 0x402975D0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028E368 -- 0x44-byte layers, state in layer+8 bits 0..3
// UPGRADED: mods -- SpriteMenuSetDispFlagAll is hookable
inline void SpriteMenuSetDispFlagAll(int32_t menu, int32_t param) {
    AOM_MOD_HOOK(SpriteMenuSetDispFlagAll, menu, param);
    namespace pm = ::kernel::ps2mem;
    const uint32_t obj = static_cast<uint32_t>(menu);
    ::manager::SpriteMenuClass* const cls =
        (pm::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    uint32_t layer = cls->layers.addr;
    for (int32_t i = 0; i < cls->layerCount; ++i, layer += 68) {
        const uint32_t v = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->state;
        const int32_t st = static_cast<int32_t>(v & ::manager::kSpriteLayerStateMask);
        if (param != 0) {
            if (!(st == ::manager::kSpriteLayerHidden || st == ::manager::kSpriteLayerFadeOutRequest ||
                  st == ::manager::kSpriteLayerFadingOut))
                continue;
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->state =
                (v & ~::manager::kSpriteLayerStateMask) | ::manager::kSpriteLayerFadeInRequest;
        } else {
            if (!(st < ::manager::kSpriteLayerFadeOutRequest) || st == ::manager::kSpriteLayerHidden)
                continue;
            ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(layer)->state =
                (v & ~::manager::kSpriteLayerStateMask) | ::manager::kSpriteLayerFadeOutRequest;
        }
        stateMachineDispatcher(pm::ps2ptr<int32_t>(layer));
    }
}

// Exact port of SpriteMenuSetCheckBoxByPartsId (RETAIL MANAGER 0x40298E20)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028EDC0 -- the value lands in the part record's +0xC
// UPGRADED: mods -- SpriteMenuSetCheckBoxByPartsId is hookable
inline void SpriteMenuSetCheckBoxByPartsId(int32_t menu, int layerIdx, int partIdx, int32_t value) {
    AOM_MOD_HOOK(SpriteMenuSetCheckBoxByPartsId, menu, layerIdx, partIdx, value);
    namespace pm = ::kernel::ps2mem;
    const uint32_t obj = static_cast<uint32_t>(menu);
    ::manager::SpriteMenuClass* const cls =
        (pm::ps2ptr<::kernel::IsysObj>(obj)->type == ::kernel::kScriptSpriteMenuObj)
            ? &::kernel::ps2mem::ps2ptr<::manager::ScriptSpriteMenuObj>(obj)->spriteMenu90
            : ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(0u);
    ::manager::SpriteMenuLayer* const lay =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuLayer>(cls->layers.addr + static_cast<uint32_t>(layerIdx) * 68u);
    if (partIdx <= 0 || !(partIdx < static_cast<int32_t>((lay->state >> ::manager::kSpriteLayerPartCountShift) &
                                                         ::manager::kSpriteLayerPartCountMask)))
        return;
    const uint32_t rec = ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuPartsParam>(lay->parts.addr +
                                                                                   static_cast<uint32_t>(partIdx) * 28u)
                             ->partsDef;
    if (static_cast<uint32_t>(value) < 2u)
        pm::ps2ptr<::manager::SpriteMenuPartsDef>(rec)->value = static_cast<uint32_t>(value);
}

inline int32_t menuUiSetupMain(const uint32_t* block);
inline int GetScriptObjWorkSize(void* obj);  // nico/exec_script.h
inline void spriteMenuSetupLayers(std::uint32_t obj, const std::uint32_t* block);

// Exact port of CreateScriptSpriteMenuObj (RETAIL MANAGER 0x402993E8)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F1F8 -- 0xC0-byte object, script record at block+0x28
// UPGRADED: mods -- CreateScriptSpriteMenuObj is hookable
//   a0 = pool, a1 = defSize (def+0x20), a2 = the create block initScriptSpriteMenuObj builds.
inline int32_t CreateScriptSpriteMenuObj(uint32_t pool, uint32_t defSize, const uint32_t* block) {
    AOM_MOD_HOOK(CreateScriptSpriteMenuObj, pool, defSize, block);
    const uint32_t* menuSrt = block + (40 / 4);
    const int32_t menuExtra = ::manager::menuUiSetupMain(block);
    const int32_t workSize = static_cast<int32_t>(defSize) + menuExtra +
                             ::manager::GetScriptObjWorkSize(static_cast<void*>(const_cast<uint32_t*>(menuSrt)));
    const int32_t obj =
        ::kernel::_isysCreateObj(static_cast<int32_t>(pool), ::kernel::kScriptSpriteMenuObj, 192, workSize,
                                 static_cast<int32_t>(::kernel::name_registry::handleOf(
                                     ::kernel::name_registry::fn::manager::DeleteScriptSpriteMenuObj)),
                                 16);
    if (obj == 0)
        return 0;
    ::kernel::isysSetObjImmediateDeleteFunc(
        obj, ::kernel::ps2mem::ps2ptr<void>(static_cast<std::uint32_t>(::kernel::name_registry::handleOf(
                 ::kernel::name_registry::fn::manager::scriptSpriteMenuObjImmediateDeleteRetail))));
    ::manager::initScriptObj(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(obj))),
                             reinterpret_cast<int*>(const_cast<uint32_t*>(menuSrt)),
                             *::kernel::ps2mem::ps2ptr<uint32_t>(static_cast<uint32_t>(obj)));
    ::manager::spriteMenuSetupLayers(static_cast<uint32_t>(obj), block);
    const uint32_t sc = (::kernel::ps2mem::ps2ptr<::kernel::IsysObj>(static_cast<uint32_t>(obj))->type ==
                         ::kernel::kScriptSpriteMenuObj)
                            ? static_cast<uint32_t>(obj) + 32u
                            : 0u;
    ::kernel::ps2mem::ps2ptr<::manager::SpriteMenuClass>(
        sc + (offsetof(::manager::ScriptSpriteMenuObj, spriteMenu90) -
              offsetof(::manager::ScriptSpriteMenuObj, scriptClassHeader20)))
        ->deleteFunc = block[9];
    return obj;
}

// Exact port of renderExtrasSprite (RETAIL MANAGER 0x402996F0), unnamed FUN_402996f0
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F400 -- no spriteSetValue / spriteSetIdentifier on the parts
// UPGRADED: mods -- renderExtrasSprite is hookable
// a1 is never read: its first use follows its write.
inline void renderExtrasSprite(uint32_t pool, uint32_t renderBlock, uint32_t partDef) {
    AOM_MOD_HOOK(renderExtrasSprite, pool, renderBlock, partDef);
    ::manager::SpriteClass* const renderBlockObj = ::kernel::ps2mem::ps2ptr<::manager::SpriteClass>(renderBlock);
    using ::kernel::ps2mem::ps2ptr;
    if (renderBlockObj->partCount <= 0)
        return;
    const uint32_t sentinel = static_cast<uint32_t>(DldSysUndefSymbol);
    uint32_t def = partDef;
    int32_t i = 0;
    do {
        ::manager::SpriteTexDef* const defRec = ps2ptr<::manager::SpriteTexDef>(def);
        uint32_t langTbl = 0;  // the self-relative packed ref at def, then its container's dataAdrs
        {
            const uint32_t back = defRec->langTableRef & ::kernel::ps2mem::kBackRefOffsetMask;
            const uint32_t o = back ? *ps2ptr<uint32_t>(def - back) : 0u;
            if (o != 0 && o != sentinel)
                langTbl = ps2ptr<::kernel::SheetHeader>(o)->dataAdrs;
        }
        const uint32_t texAt = langTbl + static_cast<uint32_t>(::sheetFsLanguageCode) * 4u - 4u;
        uint32_t texDef = 0;  // the self-relative packed ref at texAt, then its container's dataAdrs
        {
            const uint32_t back = *ps2ptr<uint32_t>(texAt) & ::kernel::ps2mem::kBackRefOffsetMask;
            const uint32_t o = back ? *ps2ptr<uint32_t>(texAt - back) : 0u;
            if (o != 0 && o != sentinel)
                texDef = ps2ptr<::kernel::SheetHeader>(o)->dataAdrs;
        }
        const int32_t value = static_cast<int32_t>(defRec->unused_08);
        if (renderBlockObj->unused_08 < value + 1)
            renderBlockObj->unused_08 = value + 1;
        const uint32_t texObj = ps2ptr<::manager::TexListDef>(texDef)->texture;
        void* const part = spriteCreateObject(reinterpret_cast<void*>(static_cast<uintptr_t>(pool)),
                                              reinterpret_cast<void*>(static_cast<uintptr_t>(texObj)));
        const uint32_t partAddr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(part));
        *ps2ptr<uint32_t>(renderBlockObj->parts.addr + static_cast<uint32_t>(i) * 4u) = partAddr;
        defRec->sprite = partAddr;
        spritePartsBackendBindPart(renderBlock, i, renderBlockObj->partCount, def, texObj, partAddr);
        spriteSetPosition(part, defRec->posX, defRec->posY);
        spriteSetTextureCoordinateUV(part, defRec->u0, defRec->v0, defRec->uvWidth, defRec->uvHeight);
        // 0x4f000000 = 2^31: at or above it cvt.w.s runs on f - 2^31 and bit 31 is set.
        const float crf = defRec->colorR;
        const uint8_t cr = static_cast<uint8_t>(
            (2147483648.0f <= crf ? (static_cast<uint32_t>(::vu0::ps2_cvt_w_s(crf - 2147483648.0f)) | 0x80000000u)
                                  : static_cast<uint32_t>(::vu0::ps2_cvt_w_s(crf))) &
            0xffu);
        const float cgf = defRec->colorG;
        const uint8_t cg = static_cast<uint8_t>(
            (2147483648.0f <= cgf ? (static_cast<uint32_t>(::vu0::ps2_cvt_w_s(cgf - 2147483648.0f)) | 0x80000000u)
                                  : static_cast<uint32_t>(::vu0::ps2_cvt_w_s(cgf))) &
            0xffu);
        const float cbf = defRec->colorB;
        const uint8_t cb = static_cast<uint8_t>(
            (2147483648.0f <= cbf ? (static_cast<uint32_t>(::vu0::ps2_cvt_w_s(cbf - 2147483648.0f)) | 0x80000000u)
                                  : static_cast<uint32_t>(::vu0::ps2_cvt_w_s(cbf))) &
            0xffu);
        const float caf = defRec->colorA;
        const uint8_t ca = static_cast<uint8_t>(
            (2147483648.0f <= caf ? (static_cast<uint32_t>(::vu0::ps2_cvt_w_s(caf - 2147483648.0f)) | 0x80000000u)
                                  : static_cast<uint32_t>(::vu0::ps2_cvt_w_s(caf))) &
            0xffu);
        spriteSetColor(part, cr, cg, cb, ca);
        spriteSetScale(part, defRec->scaleX, defRec->scaleY);
        spriteSetRotation(part, defRec->rotation);
        spriteSetPriority(part, 1);
        // The jump table at 0x403190D0 maps selector k (< 7) to k.
        const uint32_t blendSel = defRec->blendMode;
        spriteSetBlendMode(part, blendSel < 7u ? static_cast<int32_t>(blendSel) : 0,
                           static_cast<int32_t>(defRec->blendSrc), static_cast<int32_t>(defRec->blendDst));
        ++i;
        def += 0x54;
    } while (i < renderBlockObj->partCount);
}

// Exact port of InitSpriteObj (RETAIL MANAGER 0x402999F0)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F720 -- render block: two offset words at +0x14/+0x18, the rest +8
// UPGRADED: mods -- InitSpriteObj is hookable
inline int32_t InitSpriteObj(int32_t obj, int32_t setupData) {
    AOM_MOD_HOOK(InitSpriteObj, obj, setupData);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t o = static_cast<uint32_t>(obj);
    const ::manager::SpriteSetupRec* const setup =
        ::kernel::ps2mem::ps2ptr<::manager::SpriteSetupRec>(static_cast<uint32_t>(setupData));
    const uint32_t spriteClassAddr =
        (ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptSpriteObj) ? o + 0x90u : 0u;
    const uint32_t allocator = *ps2ptr<uint32_t>(o);
    ::manager::SpriteClass* const spriteClass = ::kernel::ps2mem::ps2ptr<::manager::SpriteClass>(spriteClassAddr);
    spriteClass->dispFunc = ::kernel::name_registry::handleOf(::kernel::name_registry::fn::manager::dispSpriteObj);
    spriteClass->parts.addr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(::kernel::iosMallocAlign(
        static_cast<::kernel::Partition>(allocator), static_cast<size_t>(setup->partCount << 2), 0x10)));
    spriteClass->unused_08 = 0;
    spriteClass->partCount = static_cast<int32_t>(setup->partCount);
    spriteClass->posX = setup->posX;
    spriteClass->depth = 0x00ffffffu;
    spriteClass->posY = setup->posY;
    spriteClass->offsetX = 0.0f;
    spriteClass->offsetY = 0.0f;
    spriteClass->scaleX = setup->scaleX;
    spriteClass->scaleY = setup->scaleY;
    spriteClass->unused_2C = setup->unused_20;
    spriteClass->fadeStartTime = 0.0f;
    spriteClass->fade = setup->fade;
    const float off1 = setup->fadeInTime;
    spriteClass->fadeInEnd = off1;
    const float cum2 = off1 + setup->holdTime;
    spriteClass->fadeOutStart = cum2;
    spriteClass->fadeOutEnd = cum2 + setup->fadeOutTime;
    spriteClass->angle = setup->angle;
    spriteClass->visible = 1;
    spriteClass->layerIndex = setup->layerIndex;
    spriteClass->flushed = 0;
    const uint32_t texRef = setup->partDefsRef;
    const uint32_t back = *ps2ptr<uint32_t>(texRef) & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t container = back ? *ps2ptr<uint32_t>(texRef - back) : 0u;
    uint32_t texPtr = 0;
    if (container != 0 && container != static_cast<uint32_t>(DldSysUndefSymbol))
        texPtr = ps2ptr<::kernel::SheetHeader>(container)->dataAdrs;  // bnel slot
    renderExtrasSprite(allocator, spriteClassAddr, texPtr);
    return 1;
}

// spriteDrawSprite -- MANAGER 0x40225538; the definition is later in the same TU.
void spriteDrawSprite(void* spriteObj, float x, float y, float fade, uint32_t z, float scaleX, float scaleY,
                      float angle, uint32_t layerIndex, uint32_t cornerSelector);

// Exact port of dispSpriteObj (RETAIL MANAGER 0x40299D80), unnamed FUN_40299d80
// Name invented: not in the binary
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028FA90 -- no layer filter; position = +0x0C/+0x10 plus the +0x14/+0x18 offset
// UPGRADED: mods -- dispSpriteObj is hookable
// The per-sprite DISP callback InitSpriteObj stores at render block +0x54. s0 = obj+0x90 only for
// type 14, else 0, and the +0x4C enable read then happens through PS2 low RAM.
inline void dispSpriteObj(int32_t obj) {
    AOM_MOD_HOOK(dispSpriteObj, obj);
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t o = static_cast<uint32_t>(obj);
    ::manager::SpriteClass* const s0Obj = (ps2ptr<::kernel::IsysObj>(o)->type == ::kernel::kScriptSpriteObj)
                                              ? &ps2ptr<::manager::ScriptSpriteObj>(o)->sprite90
                                              : ps2ptr<::manager::SpriteClass>(0u);
    if (s0Obj->visible == 0)
        return;
    for (int32_t layer = 1; layer < 4; ++layer) {
        for (int32_t i = 0; i < s0Obj->partCount;) {
            const uint32_t part = *ps2ptr<uint32_t>(s0Obj->parts.addr + static_cast<uint32_t>(i) * 4u);
            ::manager::Sprite* const partObj = ::kernel::ps2mem::ps2ptr<::manager::Sprite>(part);
            ++i;  // the bne delay slot
            if (partObj->priority != layer)
                continue;
            spriteDrawSprite(reinterpret_cast<void*>(static_cast<uintptr_t>(part)), s0Obj->posX + s0Obj->offsetX,
                             s0Obj->posY + s0Obj->offsetY,  // f12, f13
                             s0Obj->fade,                   // f17
                             s0Obj->depth,                  // a1
                             s0Obj->scaleX,
                             s0Obj->scaleY,      // f14, f15
                             s0Obj->angle,       // f16
                             s0Obj->layerIndex,  // a2
                             0xFFFFFFFFu);       // a3 = -1
        }
    }
}

// Exact port of GetSpriteObjWorkSize (RETAIL MANAGER 0x40299C30)
// RETAIL-UPGRADE: replaces PREVIEW MANAGER 0x4028F958 -- 135 bytes per part (0x50 sprite objects)
// UPGRADED: mods -- GetSpriteObjWorkSize is hookable
inline int32_t GetSpriteObjWorkSize(int32_t p) {
    AOM_MOD_HOOK(GetSpriteObjWorkSize, p);
    return static_cast<int32_t>(
               ::kernel::ps2mem::ps2ptr<::manager::SpriteSetupRec>(static_cast<uint32_t>(p))->partCount) *
               135 +
           0x33;
}

// Exact port of ExecScriptSpriteObj (PREVIEW MANAGER 0x4028FA88):
// UPGRADED: mods -- ExecScriptSpriteObj is hookable
inline void ExecScriptSpriteObj() {
    AOM_MOD_HOOK(ExecScriptSpriteObj);
    // Empty: jr ra; nop
}

// Exact port of create_particle_texture_and_get_id (PREVIEW MANAGER 0x402B3828)
// UPGRADED: mods -- create_particle_texture_and_get_id is hookable
inline int32_t create_particle_texture_and_get_id(uint32_t texParams) {
    AOM_MOD_HOOK(create_particle_texture_and_get_id, texParams);
    extern int32_t DldSysUndefSymbol;  // KERNEL DldSysUndefSymbol
    using ::kernel::ps2mem::ps2ptr;
    const uint32_t ref = texParams + 4;  // 40103828
    const uint32_t off = *ps2ptr<uint32_t>(ref) & ::kernel::ps2mem::kBackRefOffsetMask;
    const uint32_t container = off ? *ps2ptr<uint32_t>(ref - off) : 0;  // 40103848 / 50
    uint32_t base = 0;
    if (container != 0 && container != static_cast<uint32_t>(DldSysUndefSymbol))  // 40103854 / 60
        base = ps2ptr<::kernel::SheetHeader>(container)->dataAdrs;                // 4010386C
    const uint32_t texId = ps2ptr<::manager::NtoSheetData>(base)->texObj;         // 401038AC
    if (texId == 0)
        return -1;  // 401038B0

    for (uint32_t i = 0; i < 40; ++i) {  // 401038CC..FC
        ::manager::AinParticleTexture* const slot = &::g_ainParticleTextureStore()[i];
        if (slot->texId == texId) {
            slot->refCount = slot->refCount + 1;  // 40103880..8C
            return static_cast<int32_t>(i);
        }
    }
    for (uint32_t i = 0; i < 40; ++i) {  // 40103920..3C
        ::manager::AinParticleTexture* const slot = &::g_ainParticleTextureStore()[i];
        if (slot->texId == 0) {
            slot->texId = texId;                               // 40103898
            slot->unused_name = *ps2ptr<uint32_t>(texParams);  // 40103890 / 9C
            slot->refCount = 1;                                // 401038A4
            return static_cast<int32_t>(i);
        }
    }
    // 40103944 `break 0`: execution resumes and returns -1.
    std::fprintf(stderr, "create_particle_texture_and_get_id: texture store full "
                         "(PS2 `break` @0x40103944)\n");
    return -1;  // 40103948/4C
}
