#include "../../gamecore/boot/gc_global_var_struct.h"
#include "../../manager/camera/camera_context_struct.h"
#include "../../manager/model/model_clip_skin.h"  // manager::modelClipSkin (0x4021c130) +
#include "../../manager/geometry/layout_class_struct.h"
#include "../../kernel/isys/sheet_header_struct.h"
// model_clip_project_and_distance (0x4021d5e0)
#include "../../gamecore/player/sword_blur_display.h"  // ::DispWithSwordBlur (0x401ADD20)
#include "../../gamecore/player/torch_blur_display.h"  // ::DispWithTorchBlur (0x401AE738)
#include "../../gamecore/effects/projectile_trail.h"   // gamecore::renderProjectileTrail (RETAIL 0x40133A08)
namespace gamecore {
inline bool bridgeArchesHides(std::uint32_t obj);  // gamecore/stage/bridge_arches_backend.h
inline bool aom_sheathedSwordHides(std::uint32_t obj);  // sheathed_sword.h
}
namespace manager {
// Verified-body leaves used by the two bridges (declared with their canonical signatures).
extern "C" void layoutObjModelDrawType36(int64_t ctx, int64_t layout, int64_t charClass);
extern "C" void layoutObjModelDrawType10(int64_t ctx, int64_t layout, int64_t charClass);
extern "C" void dispSkinReflection(int64_t ctx, int64_t charClass, int64_t layout);
float modelClipSolid(uint8_t* matBlock, uint8_t* lc);  // model/model.h

// Absolute-address render globals (1:1 ps2mem; same slots the renderer uses).
static inline int32_t draw_rd32(int32_t a) {
    return *::kernel::ps2mem::ps2ptr<int32_t>(static_cast<std::uint32_t>(a));
}
}  // namespace manager

// Host glue, not a port: resolveDrawSlot's +0xd0 slot target. Host diagnostics, then the one
// body, manager::DispLayoutObjModel.
extern "C" void aom_dispLayoutObjModel(int64_t ctx, int64_t obj) {
    if (AOM_DBG_ON(DiagFringe) || AOM_DBG_ON(DiagPonchodisp)) {
        using ::manager::draw_rd32;
        ::manager::LayoutClass* const lcObj =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        uint8_t* const lc = reinterpret_cast<uint8_t*>(lcObj);
        const int32_t matBlock = static_cast<int32_t>(lcObj->dispBlock.addr);
        const std::uint32_t flag = static_cast<std::uint32_t>(draw_rd32(
            draw_rd32(
                static_cast<int32_t>(
                    ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(matBlock))->model.addr) +
                0x20) +
            0x18));
        // [AOM_DIAG_FRINGE] log fringe-segment children's lc+0x15c world row3 at draw entry.
        if (AOM_DBG_ON(DiagFringe)) {
            const int16_t bc = lcObj->nbNodes;
            const uint8_t fl = lcObj->matrixFlags;
            if (bc == 1 && fl == 0x06) {
                static int s_dz = 0;
                if (s_dz++ < 400) {
                    const uint32_t m15c = static_cast<int32_t>(lcObj->nodeMatrices4.addr);
                    auto Rf = [](uint32_t a) {
                        return *reinterpret_cast<volatile float*>(static_cast<std::uintptr_t>(a));
                    };
                    SDL_Log("[fringe-disp0] obj=0x%08x lc=0x%08x m15c=0x%08x r3=(%.3f,%.3f,%.3f) flag&1=%u",
                            static_cast<uint32_t>(static_cast<int32_t>(obj)),
                            static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lc)), m15c,
                            m15c >= 0x10000u ? (double)Rf(m15c + 48) : 0.0,
                            m15c >= 0x10000u ? (double)Rf(m15c + 52) : 0.0,
                            m15c >= 0x10000u ? (double)Rf(m15c + 56) : 0.0, static_cast<unsigned>(flag & 1));
                }
            }
        }

        if (AOM_DBG_ON(DiagPonchodisp)) {
            const int32_t ch = static_cast<int32_t>(lcObj->collisionData.addr);
            const std::uint64_t f260 =
                matBlock
                    ? ::kernel::ps2mem::ps2ptr<::manager::DispModelClass>(static_cast<uint32_t>(matBlock))->dispFlags
                    : 0;
            static int s_n = 0;
            if (s_n < 60) {
                ++s_n;
                SDL_Log("[poncho-disp] aom_dispLayoutObjModel obj=0x%08x lc=0x%08x matBlk=0x%08x "
                        "DAT684=%d lc+0x184(cloth)=0x%08x f260&0x80=%llu lc+0x178(work)=0x%08x",
                        static_cast<uint32_t>(static_cast<int32_t>(obj)),
                        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lc)), static_cast<uint32_t>(matBlock),
                        draw_rd32(static_cast<std::int32_t>(cell::manager::subObjDispSw)), static_cast<uint32_t>(ch),
                        static_cast<unsigned long long>(f260 & 0x80),
                        static_cast<uint32_t>(static_cast<int32_t>(lcObj->clothWork.addr)));
            }
        }
    }
    ::manager::DispLayoutObjModel(ctx, obj);
}

// Host glue, not a port: resolveDrawSlot's target for a slot holding DispWithSwordBlur.
extern "C" void aom_dispWithSwordBlur(int64_t ctx, int64_t obj) {
    ::DispWithSwordBlur(ctx, obj);
}

// Host glue, not a port: resolveDrawSlot's target for a slot holding DispWithTorchBlur.
extern "C" void aom_dispWithTorchBlur(int64_t ctx, int64_t obj) {
    ::DispWithTorchBlur(ctx, obj);
}

// Host glue, not a port: resolveDrawSlot's target for the arrow's +0xd4 pre-draw hook (v0 unread). The trail takes the
// request the arrow's update made for this frame; full split: the other half's pass leaves it for the frame's own.
extern "C" void aom_renderProjectileTrail(int32_t ctx, int32_t obj, uint32_t node) {
    std::int16_t& request = ::kernel::ps2mem::ps2ptr<::gamecore::ArrowNode>(node)->trailDisp;
    const std::int16_t asked = request;
    ::gamecore::renderProjectileTrail(ctx, obj, node);
    if (::kernel::platform::coop::view().otherView)
        request = asked;
}

// Host glue, not a port: resolveDrawSlot's +0xd8 slot target. The one body,
// manager::ClipLayoutObjModel, then host diagnostics read back from what it stored.
extern "C" void aom_clipLayoutObjModel(int32_t obj) {
    if (::gamecore::aom_sheathedSwordHides(static_cast<uint32_t>(obj))) {
        const ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(static_cast<uint32_t>(lc->sortObj))->clipResult = -1.0f;
        return;
    }
    ::manager::ClipLayoutObjModel(obj);
    // terrain_far: what the bridge arches' stage laid out ahead of the game stays undrawn.
    if (::gamecore::bridgeArchesHides(static_cast<uint32_t>(obj))) {
        const ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        ::kernel::ps2mem::ps2ptr<::manager::GeoDispClass>(static_cast<uint32_t>(lc->sortObj))->clipResult = -1.0f;
        return;
    }
    // scenery_fade: a model new to the display walk, 40+ units from the eye, fades in while a stage streams in.
    if (::kernel::platform::sceneryFadeOn()) {
        const ::manager::LayoutClass* const lc =
            ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
        const uint32_t node = lc ? static_cast<uint32_t>(lc->nodeMatrices4.addr) + 0x30u : 0u;  // root node's place
        const ::manager::CameraContext* const ctx = ::manager::iosgluGetCameraContext();
        if (lc && reinterpret_cast<uintptr_t>(ctx) >= 0x10000u) {
            bool distant = true;
            if (node >= 0x10030u && ::kernel::ps2mem::isMapped(node, 12)) {
                const float* const p = ::kernel::ps2mem::ps2ptr<const float>(node);
                const float dx = p[0] - ctx->position[0], dy = p[1] - ctx->position[1], dz = p[2] - ctx->position[2];
                distant = dx * dx + dy * dy + dz * dz > 40.0f * 40.0f;
            }
            ::kernel::platform::sceneryFadeClip(lc->dispBlock.addr, distant);
        }
    }
    bool diag = AOM_DBG_ON(DiagSchar);
#if AOM_DEBUG_TOOLS
    diag = diag || AOM_DBG_ON(DiagTerrclip);
#endif
    if (!diag)
        return;
    using ::manager::draw_rd32;
    auto rd_f = [](int32_t a) -> float { return *::kernel::ps2mem::ps2ptr<float>(static_cast<std::uint32_t>(a)); };
    ::manager::LayoutClass* const lc =
        ::manager::GetLayoutClass(::kernel::ps2mem::ps2ptr<uint8_t>(static_cast<uint32_t>(obj)));
    const int32_t modelWork = static_cast<int32_t>(lc->sortObj);
    const int32_t modelClass = static_cast<int32_t>(lc->dispBlock.addr);
    if (modelClass == 0)
        return;
    const ::manager::DispModelClass* const modelClassObj = lc->dispBlock.get();
    const std::uint64_t flags260 = modelClassObj->dispFlags;
    const float lodDistance = modelClassObj->transparency;
    if (draw_rd32(modelWork + 0x3c) == 0 || !(lodDistance < 1.0f)) {
#if AOM_DEBUG_TOOLS
        if (AOM_DBG_ON(DiagTerrclip) && ::aom::dbg::clipProbeSampled()) {
            const float* w = reinterpret_cast<const float*>(
                static_cast<std::uintptr_t>(static_cast<std::uint32_t>(static_cast<int32_t>(lc->nodeMatrices4.addr))) +
                0x30);
            SDL_Log("[terrclip-off] f=%u lo=0x%08x mc=0x%08x pos=(%.1f,%.1f,%.1f) f260=0x%llx a244=%.2f",
                    ::aom::dbg::clipProbeFrame(), static_cast<std::uint32_t>(obj),
                    static_cast<std::uint32_t>(modelClass), w[0], w[1], w[2], static_cast<unsigned long long>(flags260),
                    lodDistance);
        }
#endif
        return;
    }
    const int32_t modelResource = draw_rd32(static_cast<int32_t>(modelClassObj->model.addr) + 0x20);
    const bool skinned = (static_cast<std::uint32_t>(draw_rd32(modelResource + 0x18)) & 1) != 0;
    const int32_t clipLevel = static_cast<int32_t>(rd_f(modelWork + 0x30));
    if (AOM_DBG_ON(DiagSchar) && (obj == 0x38015470 || obj == 0x38073300 || obj == 0x3807bf50)) {
        const int32_t posMtx = static_cast<int32_t>(lc->nodeMatrices8.addr);
        SDL_Log("[schar-clip] obj=0x%08x skinned=%d clipLevel=%d prio(mc+0x230)=%f "
                "lodDist(mc+0x244)=%f posMtx(lc+0x160)=0x%08x lc+0x9c=%f",
                static_cast<std::uint32_t>(obj), skinned ? 1 : 0, clipLevel, modelClassObj->lodDistances[0],
                lodDistance, static_cast<std::uint32_t>(posMtx), lc->scale[3]);
        if (posMtx) {
            float* m = reinterpret_cast<float*>(static_cast<std::uintptr_t>(static_cast<std::uint32_t>(posMtx)));
            SDL_Log("[schar-clip]   posMtx row0=(%.3f,%.3f,%.3f,%.3f) row3=(%.3f,%.3f,%.3f,%.3f)", m[0], m[1], m[2],
                    m[3], m[12], m[13], m[14], m[15]);
        }
    }
#if AOM_DEBUG_TOOLS
    if (AOM_DBG_ON(DiagTerrclip) && ::aom::dbg::clipProbeSampled()) {
        const std::uint32_t fr = ::aom::dbg::clipProbeFrame();
        static std::uint32_t s_camFrame = 0xffffffffu;
        if (s_camFrame != fr) {
            s_camFrame = fr;
            const float* eye = ::manager::iosgluGetCameraContext()->position;
            const float* tg = &gcGlobal()->cameraPos[0];
            SDL_Log("[terrclip-cam] f=%u eye=(%.1f,%.1f,%.1f) target=(%.1f,%.1f,%.1f)", fr, eye[0], eye[1], eye[2],
                    tg[0], tg[1], tg[2]);
            const float* c = eye;  // ctx+0x140
            SDL_Log("[terrclip-mat] f=%u dir=(%.3f,%.3f,%.3f) up=(%.3f,%.3f,%.3f)", fr, c[4], c[5], c[6], c[8], c[9],
                    c[10]);
            for (int m = 0; m < 3; ++m) {
                const float* M = eye + (m == 0   ? (0x1a0 - 0x140) / 4
                                        : m == 1 ? (0x1e0 - 0x140) / 4
                                                 : (0x5A0 - 0x140) / 4);
                SDL_Log(
                    "[terrclip-mat] f=%u m%x %.5f %.5f %.5f %.5f | %.5f %.5f %.5f %.5f | %.5f %.5f %.5f %.5f | %.5f %.5f %.5f %.5f",
                    fr,
                    m == 0   ? 0x1a0
                    : m == 1 ? 0x1e0
                             : 0x5A0,
                    M[0], M[1], M[2], M[3], M[4], M[5], M[6], M[7], M[8], M[9], M[10], M[11], M[12], M[13], M[14],
                    M[15]);
            }
        }
        const float* w = reinterpret_cast<const float*>(
            static_cast<std::uintptr_t>(static_cast<std::uint32_t>(static_cast<int32_t>(lc->nodeMatrices4.addr))) +
            0x30);
        const bool skin = (*reinterpret_cast<std::uint32_t*>(
                               static_cast<std::uintptr_t>(static_cast<std::uint32_t>(modelResource)) + 0x18) &
                           1) != 0;
        const auto& t0 = ::aom::dbg::clipSolidTrace();
        ::aom::dbg::ClipSolidTrace t = t0;
        {
            const std::uint32_t lod0 = static_cast<std::uint32_t>(draw_rd32(modelResource + 0x30));
            if (lod0 >= 0x100000u) {
                const float* b = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(lod0));
                for (int k = 0; k < 3; ++k) {
                    t.bmin[k] = b[k];
                    t.bmax[k] = b[4 + k];
                }
            }
        }
        SDL_Log("[terrclip] f=%u lo=0x%08x mc=0x%08x res=0x%08x pos=(%.1f,%.1f,%.1f) skin=%d "
                "lvl=%d exit=%d type=%d n=%d thr=(%.0f,%.0f,%.0f) h=%.1f d=%.1f tier=%.0f "
                "prev=%.0f sd=%.2f cr=%u bb=(%.1f,%.1f,%.1f)-(%.1f,%.1f,%.1f) surf=%d geo=%d",
                fr, static_cast<std::uint32_t>(obj), static_cast<std::uint32_t>(modelClass),
                static_cast<std::uint32_t>(modelResource), w[0], w[1], w[2], skin ? 1 : 0, clipLevel,
                skin ? -1 : t.exit, t.objType, t.lodCount, t.thr[0], t.thr[1], t.thr[2], t.hyst, t.dist, t.tier, t.prev,
                t.sortDepth, t.clipRes, t.bmin[0], t.bmin[1], t.bmin[2], t.bmax[0], t.bmax[1], t.bmax[2],
                draw_rd32(modelResource + 0x54), draw_rd32(modelResource + 0x64));
        for (int k = 1; k < draw_rd32(modelResource + 0x1c) && k < 4; ++k) {
            const std::uint32_t lk = static_cast<std::uint32_t>(draw_rd32(modelResource + 0x30 + 4 * k));
            if (lk < 0x100000u)
                continue;
            const float* b = reinterpret_cast<const float*>(static_cast<std::uintptr_t>(lk));
            SDL_Log("[terrclip-lod] f=%u lo=0x%08x lod%d bb=(%.1f,%.1f,%.1f)-(%.1f,%.1f,%.1f)", fr,
                    static_cast<std::uint32_t>(obj), k, b[0], b[1], b[2], b[4], b[5], b[6]);
        }
    }
#endif
}

// --- aom_calcLightLayoutObj: 0x402721F8 CalcLightLayoutObj, the +0xe0 light hook; the 2nd DrawCb arg is ignored ---
#include "../../manager/lighting/calc_light_layout_obj.h"
extern "C" void aom_calcLightLayoutObj(uint32_t objId, int64_t /*entry*/) {  // 0x402721F8
    ::manager::lightlayout::CalcLightLayoutObj(static_cast<int32_t>(objId));
}

// Every emitter of the particle geodisp is of a rain sheet. The disc's are WIND_RAIN_ADD and WIND_RAIN_SUB (the last
// colossus's area), OP1_C10_RAIN* (the opening's cut 10) and GARDEN_RAIN_*; RAINBOW_FLARE* is not rain.
static bool aom_isRainGeodisp(int32_t obj) {
    const uint32_t head = obj != 0 ? static_cast<uint32_t>(::manager::GetGeoDispClass(obj)->emitterList) : 0u;
    for (uint32_t at = head; at != 0;) {
        const ::manager::ParticleEmitterList* const e = ::kernel::ps2mem::ps2ptr<::manager::ParticleEmitterList>(at);
        const char* const name =
            e->effectSheet.addr != 0 && e->effectSheet->name.addr != 0 ? e->effectSheet->name.get() : "";
        const char* const rain = std::strstr(name, "_RAIN");
        if (rain == nullptr || (rain[5] != '_' && rain[5] != 0))
            return false;
        at = e->next.addr;
    }
    return head != 0;
}

// The particle geodisp hooks (descriptor 0x40318728: disp +0xD0, clip +0xD8, calc_light +0xE0).
// Tags the draws it queues with the geodisp (GsMeshBackend's fog order crossfade).
extern "C" void aom_dispParticleGeodisp(int32_t ctx, int32_t obj) {  // 0x402B8FA8
    ::manager::gsMeshSetGeodisp(obj, aom_isRainGeodisp(obj));
    ::manager::disp_particle_geodisp(ctx, obj);
    ::manager::gsMeshSetGeodisp(0, false);
}
extern "C" void aom_clipParticleGeodisp(int32_t obj) {  // 0x402B8E30
    ::manager::clip_particle_geodisp(obj);
}
extern "C" void aom_calcLightParticleGeodisp(uint32_t objId, int64_t /*entry*/) {  // 0x402B8F00
    ::manager::calc_light_particle_geodisp(static_cast<int32_t>(objId));
}

// iosDlChainTailCurrent and texTransRequest (rule 4(a)) feed the particle and shadow-volume
// VU1/GS equivalents.
#include "../../manager/particle/particle_vu1_backend.h"
#include "../../manager/geometry/shadow_volume_backend.h"
extern "C" void aom_dlChainTailHost(int32_t chainTarget) {
    ::manager::getShadowVolumeBackend().chain(chainTarget, ::kernel::iosDlGetLayer());
    ::manager::getParticleVu1Backend().chain(chainTarget, ::kernel::iosDlGetLayer());
}
extern "C" void aom_dlChainTailIndexedHost(int32_t chainIndex, int32_t chainTarget) {
    ::manager::getShadowVolumeBackend().chainIndexed(chainTarget, chainIndex);
    ::manager::getGsMeshBackend().noteCameraPacket(static_cast<uint32_t>(chainTarget), chainIndex);
    ::manager::getParticleVu1Backend().chain(chainTarget, chainIndex);
}
extern "C" void aom_texTransRequestHost(int32_t texObj) {
    ::manager::getParticleVu1Backend().noteTexture(texObj);
    ::kernel::getGsPath1Backend().noteTexTrans(texObj);
    ::manager::getGsMeshBackend().noteTexRequest(::kernel::iosDlGetLayer(), texObj);
}

#include "../../manager/sprite/caption_text_backend.h"
#include "../../manager/sprite/tex_list_def_struct.h"
#include "../../gamecore/ui/sprite_caption_table_struct.h"
extern "C" uint16_t aom_captionTextHost(int32_t texObj, int32_t row, float hostW, float hostH, float maxW, float maxH,
                                        int32_t plateW, int32_t plateH, float* ink, float* drawW, float* drawH) {
    return ::manager::getCaptionTextBackend()
        .texture(static_cast<uint32_t>(texObj), row, hostW, hostH, maxW, maxH, plateW, plateH, ink, drawW, drawH)
        .idx;
}

extern "C" void aom_captionsAheadHost(bool (*size)(void*, int32_t, CaptionStripSize*), void* self) {
    using ::kernel::ps2mem::isMapped;
    using ::kernel::ps2mem::ps2ptr;
    constexpr int kLinesAhead = 2;  // of each table
    ::manager::getCaptionTextBackend().warmUp();
    ::manager::textPreparedTextures();
    // A packed reference's container, 0 while it is not loaded, as st_dispcaptiontable reads it.
    const auto deref = [](uint32_t ref) {
        if (!isMapped(ref, 4))
            return 0u;
        const auto tag = *ps2ptr<::kernel::ps2mem::BackRef<void>>(ref);
        const uint32_t c = tag.back() != 0 ? ::manager::CaptionTextBackend::rd(ref - tag.back()) : 0u;
        return c == static_cast<uint32_t>(::manager::DldSysUndefSymbol) || !isMapped(c, sizeof(::kernel::SheetHeader))
                   ? 0u
                   : c;
    };
    const auto rd = &::manager::CaptionTextBackend::rd;
    for (uint32_t node = captionListHead(); node != 0 && isMapped(node, 28); node = rd(node + 24)) {
        const uint32_t ref = rd(node), table = deref(ref);
        if (table == 0)
            continue;
        const auto* const head = ps2ptr<::kernel::SheetHeader>(table);
        const uint32_t first = (rd(ref) >> ::kernel::ps2mem::kBackRefIndexShift) & ::kernel::ps2mem::kBackRefIndexMask;
        uint32_t entry = head->dataAdrs + first * head->type->recordSize;
        int left = kLinesAhead;
        for (int32_t k = static_cast<int32_t>(head->count); k > 0 && left > 0;
             --k, entry += sizeof(::gamecore::SSpriteCaptionTable)) {
            if (!isMapped(entry, sizeof(::gamecore::SSpriteCaptionTable)))
                break;
            const auto* const e = ps2ptr<::gamecore::SSpriteCaptionTable>(entry);
            const uint32_t caption = deref(entry);
            const uint32_t langs = caption != 0 ? ps2ptr<::kernel::SheetHeader>(caption)->dataAdrs : 0u;
            const uint32_t langC =
                langs != 0 ? deref(langs + static_cast<uint32_t>(::sheetFsLanguageCode) * 4u - 4u) : 0u;
            const uint32_t def = langC != 0 ? ps2ptr<::kernel::SheetHeader>(langC)->dataAdrs : 0u;
            const uint32_t texture =
                isMapped(def, sizeof(::manager::TexListDef)) ? ps2ptr<::manager::TexListDef>(def)->texture : 0u;
            CaptionStripSize s;
            if (texture == 0 || !size(self, e->yOffset, &s))
                continue;
            bool made = false;
            float ink = 1.0f, drawW = 0.0f, drawH = 0.0f;
            ::manager::getCaptionTextBackend().texture(texture, e->priority, s.hostW, s.hostH, s.maxW, s.maxH, 0, 0,
                                                       &ink, &drawW, &drawH, &made);
            if (!made)
                --left;
        }
    }
}

#include "../../manager/sprite/staff_roll_text_backend.h"
extern "C" uint16_t aom_staffRollTextHost(int32_t texObj, const char* drawn, float gx0, float gx1, float gy, float cell,
                                          float scale, float* box) {
    ::manager::StaffRollTextBackend::Box b;
    const bgfx::TextureHandle h = ::manager::getStaffRollTextBackend().texture(static_cast<uint32_t>(texObj), drawn,
                                                                               gx0, gx1, gy, cell, scale, b);
    box[0] = b.x0;
    box[1] = b.y0;
    box[2] = static_cast<float>(b.w);
    box[3] = static_cast<float>(b.h);
    return h.idx;
}
extern "C" bool aom_staffRollAtlasHost(int32_t texObj) {
    return ::manager::getStaffRollTextBackend().isAtlas(static_cast<uint32_t>(texObj));
}

// The port credits: the pack's R records put into the disc's StaffRollDef in guest memory for the length of the roll,
// before its last RT entries (the closing copyright line). The def is resident, so a roll whose script object was
// deleted leaves the patch for the next Begin to undo.
namespace {
struct StaffRollCreditsPatch {
    uint32_t def = 0, count = 0, entries = 0, block = 0;
};
StaffRollCreditsPatch s_staffRollCredits;

void staffRollCreditsRestore() {
    using ::kernel::ps2mem::ps2ptr;
    StaffRollCreditsPatch& s = s_staffRollCredits;
    if (s.block == 0)
        return;
    ps2ptr<::kernel::SheetHeader>(s.def)->count = s.count;
    ps2ptr<::kernel::SheetHeader>(s.def)->dataAdrs = s.entries;
    ::kernel::iosFree(ps2ptr<char>(s.block));
    s = StaffRollCreditsPatch{};
}
}  // namespace

extern "C" void aom_staffRollCreditsBegin() {
    using ::kernel::ps2mem::ps2ptr;
    staffRollCreditsRestore();
    const ::manager::TextPack* const pack =
        ::manager::textPack(::manager::textLanguage(::manager::CaptionTextBackend::gameLanguage()));
    if (pack == nullptr || pack->rollEntries.empty())
        return;
    const uint32_t def = ::kernel::xff_import::resolveImport("SH_StaffRollDefDEFAULT");
    if (def == 0 || def == static_cast<uint32_t>(::gamecore::DldSysUndefSymbol))
        return;
    const uint32_t oldCount = ps2ptr<const ::kernel::SheetHeader>(def)->count;
    const uint32_t oldEntries = ps2ptr<const ::kernel::SheetHeader>(def)->dataAdrs;
    const uint32_t newCount = oldCount + static_cast<uint32_t>(pack->rollEntries.size());
    size_t size = static_cast<size_t>(newCount) * 8u;
    for (const ::manager::TextPackRollEntry& e : pack->rollEntries)
        size += e.raw.size() + 1u;
    void* const mem = ::kernel::iosMallocAlign(::kernel::rootPtn, size, 16);
    if (mem == nullptr || reinterpret_cast<uintptr_t>(mem) > 0xFFFFFFFFu)
        return;
    const uint32_t block = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(mem));
    const uint32_t tail = std::min(pack->rollTail, oldCount);
    const uint32_t head = oldCount - tail;
    const uint32_t added = static_cast<uint32_t>(pack->rollEntries.size());
    std::memcpy(mem, ps2ptr<uint8_t>(oldEntries), static_cast<size_t>(head) * 8u);
    std::memcpy(ps2ptr<uint8_t>(block + (head + added) * 8u), ps2ptr<uint8_t>(oldEntries + head * 8u),
                static_cast<size_t>(tail) * 8u);
    uint32_t* entry = ps2ptr<uint32_t>(block + head * 8u);
    uint32_t text = block + newCount * 8u;
    for (const ::manager::TextPackRollEntry& e : pack->rollEntries) {
        *entry++ = e.type;
        *entry++ = text;
        std::memcpy(ps2ptr<char>(text), e.raw.c_str(), e.raw.size() + 1u);
        text += static_cast<uint32_t>(e.raw.size() + 1u);
    }
    s_staffRollCredits = {def, oldCount, oldEntries, block};
    ps2ptr<::kernel::SheetHeader>(def)->count = newCount;
    ps2ptr<::kernel::SheetHeader>(def)->dataAdrs = block;
}

extern "C" void aom_staffRollCreditsEnd() {
    staffRollCreditsRestore();
}

// Force-emit the inline draw-subtree leaves through a volatile sink (MSVC elides their COMDAT otherwise).
namespace manager {
volatile const void* _draw_force_emit_sink = nullptr;
void _drawDispatchForceEmit() {
    static const void* const tbl[] = {
        reinterpret_cast<const void*>(&::layoutObjModelDrawType36),  // (extern "C")
        reinterpret_cast<const void*>(&::layoutObjModelDrawType10),  // (extern "C")
    };
    for (const void* p : tbl)
        _draw_force_emit_sink = p;
}
}  // namespace manager
