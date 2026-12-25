#pragma once
// Mods: particle effects of a mod's own, the game side of the Lua `effect`
// table. Included at the end of mod_colossus_backend.h, whose helpers it uses; the Lua side is
// in kernel/platform/mod_colossus_lua_backend.cpp. No ported body changes.
//
// A game effect is a row of an _SParticleSheetData sheet (0x54 bytes): its mainLod / subLod ParticleEffectLod records
// (0x140) each hold an array of ParticleEffect emitter records (0x1BC). SequenceKickParticle(row, geometry pointer)
// boots an emitter list node whose effectSheet is the row; every frame the game reads the row's LODs to spawn, step
// and draw the particles (get_particle_parameter_blend_doit blends main and sub by the emitter's npeBlendRatio). A
// mod's effect is a copy of a loaded row with its LODs and emitter records, the mod's fields written over the copy's,
// kicked through the same SequenceKickParticle. The copy's LODs keep `sheet` on the game's row (the damage-definition
// reference it carries is self-relative), so the game's row must stay loaded while the copy's emitters live: a host
// hook on cleanupParticleSegment takes them away with the game's own removeFromListById when that row's segment goes,
// as the game does with its own.
#include <algorithm>
#include "../../manager/particle/particle_effect_struct.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace gamecore {
namespace mod_colossus {

namespace fx {

// A mod key and the ParticleEffect field it writes. kind: 0 float, 1 integer.
struct Field {
    const char* key;
    std::uint32_t off;
    int kind;
};
#define AOM_FX_F(k, f) {k, static_cast<std::uint32_t>(offsetof(::manager::ParticleEffect, f)), 0}
#define AOM_FX_I(k, f) {k, static_cast<std::uint32_t>(offsetof(::manager::ParticleEffect, f)), 1}
// The order is the effect.info layout (mod_colossus_lua_backend.cpp kFxFields lists the same keys).
inline const Field kFields[] = {
    AOM_FX_I("count", spawnLimit),
    AOM_FX_I("endless", unlimited),
    AOM_FX_F("rate", spawnRate),
    AOM_FX_F("rate_random", spawnRateRandom),
    AOM_FX_F("life", life),
    AOM_FX_F("life_random", lifeRandom),
    AOM_FX_F("fade_in", fadeInTime),
    AOM_FX_F("fade_in_random", fadeInTimeRandom),
    AOM_FX_F("fade_out", fadeOutTime),
    AOM_FX_F("fade_out_random", fadeOutTimeRandom),
    AOM_FX_F("speed", speed),
    AOM_FX_F("speed_random", speedRandom),
    AOM_FX_F("accel", accel),
    AOM_FX_F("drag", velocityDamp),
    AOM_FX_F("spread", dirSpread),
    AOM_FX_F("gravity", gravity),
    AOM_FX_F("gravity_random", gravityRandom),
    AOM_FX_F("size", size),
    AOM_FX_F("size_random", sizeRandom),
    AOM_FX_F("grow", sizeVelocity),
    AOM_FX_F("grow_random", sizeVelocityRandom),
    AOM_FX_F("grow_accel", sizeAccel),
    AOM_FX_F("color_r", colorR),
    AOM_FX_F("color_g", colorG),
    AOM_FX_F("color_b", colorB),
    AOM_FX_F("color_r_random", colorRRandom),
    AOM_FX_F("color_g_random", colorGRandom),
    AOM_FX_F("color_b_random", colorBRandom),
    AOM_FX_F("color_r_change", colorRVelocity),
    AOM_FX_F("color_g_change", colorGVelocity),
    AOM_FX_F("color_b_change", colorBVelocity),
    AOM_FX_F("alpha", alpha),
    AOM_FX_F("alpha_random", alphaRandom),
    AOM_FX_F("spin", rotationVelocity),
    AOM_FX_F("spin_random", rotationVelocityRandom),
    AOM_FX_I("blend", blendFunc),
    AOM_FX_I("attach", attachMode),
    AOM_FX_I("orient", orientType),
    AOM_FX_I("texture_slot", textureId),
};
#undef AOM_FX_F
#undef AOM_FX_I
constexpr int kFieldCount = static_cast<int>(sizeof kFields / sizeof kFields[0]);
constexpr int kMaxLiveCap = 800;  // init_particle_manager's record pool
constexpr int kMaxParticlesOut = 48;

inline const Field* fieldOf(const std::string& k) {
    for (const Field& f : kFields)
        if (k == f.key)
            return &f;
    return nullptr;
}

struct Set {
    int emitter;  // -1: every emitter of both LODs
    const Field* f;
    double v;
};
struct Def {
    std::string owner, base, texture;
    std::vector<Set> sets;
    int maxLive = -1;
};
struct Copy {
    std::string owner, name;
    std::uint32_t base = 0, baseMain = 0, baseSub = 0;
    std::uint32_t block = 0, bytes = 0, row = 0;
    int texSlot = -1;
    bool retired = false;
};
struct Play {
    std::string owner;
    std::uint32_t row = 0;
    bool ended = false;
    std::set<std::uint32_t> held;  // every particle record seen in its emitter's list
};
struct State {
    std::map<std::string, Def> defs;  // by effect name
    std::vector<Copy> copies;
    std::map<std::uint32_t, std::vector<std::uint32_t>> freeBlocks;  // by size
    std::map<std::int32_t, Play> plays;                              // by the subLink SequenceKickParticle returns
    std::uint32_t texBlock = 0;
    bool hooked = false;
    std::uint32_t built = 0, freed = 0;
};
inline State& st() {
    static State s;
    return s;
}

inline std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> out;
    std::size_t at = 0;
    for (;;) {
        const std::size_t e = s.find('\x1f', at);
        out.push_back(s.substr(at, e == std::string::npos ? std::string::npos : e - at));
        if (e == std::string::npos)
            break;
        at = e + 1;
    }
    return out;
}

// Every emitter list node of every particle geodisp, as findOrCreateParticleEmitterList walks them.
template <class F> inline void forEachNode(F f) {
    std::int32_t obj = ::kernel::isysGroupForFirst(static_cast<std::int32_t>(cell::manager::particleGeodispGroup));
    std::int32_t last = 0;
    while (obj != 0) {
        last = obj;
        const std::uint32_t lst = static_cast<std::uint32_t>(::manager::get_top_emitter_list_from_particle_geodisp(
            static_cast<std::int64_t>(static_cast<std::uint32_t>(obj))));
        for (std::uint32_t node = lst != 0 ? rd(lst) : 0u, n = 0; node != 0 && n < 4096; ++n) {
            const std::uint32_t next = ps2ptr<::manager::ParticleEmitterList>(node)->next.addr;
            f(node);
            node = next;
        }
        obj = ::kernel::isysGroupForNext(obj);
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
}
inline int nodesOf(std::uint32_t row) {
    int n = 0;
    forEachNode(
        [&](std::uint32_t node) { n += ps2ptr<::manager::ParticleEmitterList>(node)->effectSheet.addr == row; });
    return n;
}
// The game's own removal (cleanupParticleSegment's): each node of the row leaves every geodisp's list, its delete
// callback runs and its particles go back to the free pool.
inline void removeNodesOf(std::uint32_t row) {
    std::int32_t obj = ::kernel::isysGroupForFirst(static_cast<std::int32_t>(cell::manager::particleGeodispGroup));
    std::int32_t last = 0;
    while (obj != 0) {
        last = obj;
        ::manager::removeFromListById(static_cast<std::uint32_t>(::manager::get_top_emitter_list_from_particle_geodisp(
                                          static_cast<std::int64_t>(static_cast<std::uint32_t>(last)))),
                                      static_cast<std::int32_t>(row));
        obj = ::kernel::isysGroupForNext(obj);
    }
    if (last != 0)
        ::kernel::isysGroupForExit(last);
}

// Every row of the loaded sheets of a type ("_SParticleTextureData"), each with its record address.
template <class F> inline void forEachRow(const char* typeName, F f) {
    using ::kernel::ps2mem::isMapped;
    const std::uint32_t type = ::kernel::xff_import::resolveImport(typeName);
    if (type == 0 || !isMapped(type, sizeof(::kernel::SheetType)))
        return;
    const std::uint32_t desc = ps2ptr<::kernel::SheetType>(type)->typeDescriptor;
    if (desc == 0 || !isMapped(desc + 0x40u, 4))
        return;
    std::uint32_t node = rd(desc + 0x40u);
    for (int n = 0; node != 0 && n < 4096 && isMapped(node, 0x58); ++n, node = rd(node + 0x54u)) {
        const std::uint32_t hdr = rd(node + 0x38u);
        if (hdr == 0 || !isMapped(hdr, sizeof(::kernel::SheetHeader)))
            continue;
        const ::kernel::SheetHeader* const h = ps2ptr<::kernel::SheetHeader>(hdr);
        if (h->type.addr != type || h->dataAdrs == 0 || h->count > 4096)
            continue;
        const std::uint32_t stride = ps2ptr<::kernel::SheetType>(type)->recordSize;
        for (std::uint32_t k = 0; k < h->count; ++k)
            f(h->dataAdrs + k * stride);
    }
}
inline std::string cstr(std::uint32_t a) {
    if (a == 0 || !::kernel::ps2mem::isMapped(a, 1))
        return "";
    const char* s = reinterpret_cast<const char*>(static_cast<std::uintptr_t>(a));
    std::size_t n = 0;
    while (n < 64 && s[n] >= 0x20 && s[n] < 0x7F)
        ++n;
    return n < 64 && s[n] == '\0' ? std::string(s, n) : std::string();
}
// The name of a particle texture row (_SParticleTextureData, 8 bytes): its first word, the name string.
inline std::string texRowName(std::uint32_t row) {
    return cstr(rd(row));
}
// The name of the texture in a store slot: the loaded _SParticleTextureData row whose texture object it holds.
inline std::string slotName(int slot) {
    if (slot < 0 || slot >= 40)
        return "";
    const std::uint32_t obj = ::g_ainParticleTextureStore()[slot].texId;
    if (obj == 0)
        return "";
    std::string out;
    forEachRow("_SParticleTextureData", [&](std::uint32_t row) {
        if (out.empty() && static_cast<std::uint32_t>(::manager::create_particle_texture(
                               static_cast<std::int32_t>(row), static_cast<std::int32_t>(DldSysUndefSymbol))) == obj)
            out = texRowName(row);
    });
    return out;
}
// A texture by name, as a store slot the game counts one more user of (create_particle_texture_and_get_id): a loaded
// particle texture row of that name, else any loaded texture exported by that name (a game texture in a loaded group,
// or a mod's own in a mod group the game has loaded), reached through a packed reference the host builds. -1: none.
// The texture sheet a name is exported as (the container a packed reference to it reaches), or 0; `obj` its texture
// object.
inline std::uint32_t exportedTexture(const std::string& name, std::uint32_t& obj) {
    using ::kernel::ps2mem::isMapped;
    const std::uint32_t e = ::kernel::xff_import::resolveImport(name.c_str());
    for (const std::uint32_t c : {e, e != 0 && isMapped(e, 4) ? rd(e) : 0u}) {
        if (c == 0 || !isMapped(c, sizeof(::kernel::SheetHeader)))
            continue;
        const std::uint32_t base = ps2ptr<::kernel::SheetHeader>(c)->dataAdrs;
        if (base == 0 || !isMapped(base, sizeof(::manager::NtoSheetData)) ||
            ps2ptr<::manager::NtoSheetData>(base)->texObj == 0)
            continue;
        obj = ps2ptr<::manager::NtoSheetData>(base)->texObj;
        return c;
    }
    return 0;
}
// A loaded texture object by the symbol its name exports (the name a model's texture record imports): the texture whose
// object or NTO that symbol holds, in any pixel format. A mod group's texture is exported this way only. 0: none.
inline std::uint32_t texObjectByExport(const std::string& name) {
    std::uint32_t sym = 0;
    if (!::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(name.c_str()), sym) || sym == 0 ||
        sym == static_cast<std::uint32_t>(DldSysUndefSymbol))
        return 0;
    const std::uint32_t word = ::kernel::ps2mem::isMapped(sym, 4) ? rd(sym) : 0u;
    for (std::uint32_t node = static_cast<std::uint32_t>(::texObjListHead), n = 0; node != 0 && n < 8192; ++n) {
        const ::manager::TexListNode* const link = ps2ptr<const ::manager::TexListNode>(node);
        const ::manager::TexClutRecord* const rec = ps2ptr<const ::manager::TexClutRecord>(link->clutRecord);
        const ::manager::TexObject* const obj = ps2ptr<const ::manager::TexObject>(rec->texObject);
        if (rec->texObject == sym || obj->ntoHeader == sym ||
            (word != 0 && (rec->texObject == word || obj->ntoHeader == word)))
            return rec->texObject;
        node = link->next;
    }
    return 0;
}

// The block textureSlot builds for a texture no particle row names: the texParams create_particle_texture_and_get_id
// reads (a name word, then a packed reference 8 bytes back to the container cell), and for a texture reached by its
// export alone a container of the host's: a sheet header whose data is the NtoSheetData holding the texture object.
struct ModTexBlock {
    std::uint32_t container;
    std::uint32_t texName;
    std::uint32_t texRef;
    std::uint8_t pad0C[0x4];
    ::kernel::SheetHeader sheet;
    std::uint8_t pad38[0x8];
    ::manager::NtoSheetData data;
    std::uint8_t pad54[0xC];
};
static_assert(offsetof(ModTexBlock, texName) == 0x4);
static_assert(offsetof(ModTexBlock, texRef) == 0x8);
static_assert(offsetof(ModTexBlock, sheet) == 0x10);
static_assert(offsetof(ModTexBlock, data) == 0x40);
static_assert(sizeof(ModTexBlock) == 0x60);

inline int textureSlot(const std::string& name, std::string& how) {
    int slot = -1;
    forEachRow("_SParticleTextureData", [&](std::uint32_t row) {
        if (slot < 0 && texRowName(row) == name) {
            slot = ::manager::create_particle_texture_and_get_id(row);
            how = "particle texture row";
        }
    });
    std::uint32_t obj = 0;
    const std::uint32_t c = exportedTexture(name, obj);
    if (slot >= 0) {
        SDL_Log("[mod-effect] texture %s: the row's object 0x%08x, the name's export 0x%08x object 0x%08x",
                name.c_str(), ::g_ainParticleTextureStore()[slot].texId, c, obj);
        return slot;
    }
    const std::uint32_t exported = c == 0 ? texObjectByExport(name) : 0u;
    if (c != 0 || exported != 0) {
        State& s = st();
        if (s.texBlock == 0)
            s.texBlock = static_cast<std::uint32_t>(::kernel::ps2mem::createPartition(sizeof(ModTexBlock), 0x10));
        ModTexBlock* const blk = ps2ptr<ModTexBlock>(s.texBlock);
        constexpr std::uint32_t kSheet = offsetof(ModTexBlock, sheet), kData = offsetof(ModTexBlock, data);
        if (c == 0) {
            std::memset(ps2ptr<std::uint8_t>(s.texBlock + kSheet), 0, sizeof(ModTexBlock) - kSheet);
            blk->sheet.dataAdrs = s.texBlock + kData;
            blk->data.texObj = exported;
            obj = exported;
        }
        blk->container = c != 0 ? c : s.texBlock + kSheet;
        blk->texName = 0;
        blk->texRef = offsetof(ModTexBlock, texRef) - offsetof(ModTexBlock, container);
        slot = ::manager::create_particle_texture_and_get_id(s.texBlock + offsetof(ModTexBlock, texName));
        how = c != 0 ? "a loaded texture sheet exported by that name" : "a loaded texture the name's export holds";
        SDL_Log("[mod-effect] texture %s: sheet 0x%08x object 0x%08x; store slot %d holds object 0x%08x", name.c_str(),
                c, obj, slot, slot >= 0 && slot < 40 ? ::g_ainParticleTextureStore()[slot].texId : 0u);
    }
    return slot;
}

inline std::uint32_t lodBytes(std::uint32_t lod) {
    return lod != 0
               ? 0x140u + static_cast<std::uint32_t>(ps2ptr<::manager::ParticleEffectLod>(lod)->effectCount) * 0x1BCu
               : 0u;
}
inline void freeCopy(Copy& c) {
    if (c.texSlot >= 0)
        ::manager::quit_particle_texture_user_by_id(static_cast<std::uint32_t>(c.texSlot));
    c.texSlot = -1;
    if (c.block != 0)
        st().freeBlocks[c.bytes].push_back(c.block);
    c.block = c.row = 0;
    ++st().freed;
}
inline void applySet(std::uint32_t lod, const Set& s) {
    if (lod == 0)
        return;
    ::manager::ParticleEffectLod* const l = ps2ptr<::manager::ParticleEffectLod>(lod);
    for (int i = 0; i < l->effectCount; ++i) {
        if (s.emitter >= 0 && s.emitter != i)
            continue;
        const std::uint32_t e = l->effects.addr + static_cast<std::uint32_t>(i) * 0x1BCu;
        if (s.f->kind == 1)
            wr(e + s.f->off, static_cast<std::uint32_t>(static_cast<std::int32_t>(s.v)));
        else
            wrf(e + s.f->off, static_cast<float>(s.v));
        if (std::strcmp(s.f->key, "spread") == 0)
            ps2ptr<::manager::ParticleEffect>(e)->radiateRangeCoefficient =
                ::manager::get_radiate_range_coefficient(static_cast<float>(s.v));
        if (std::strcmp(s.f->key, "count") == 0)
            ps2ptr<::manager::ParticleEffect>(e)->unlimited = 0;
    }
}

inline bool segmentGoing(Frame& f);

// The copy of a definition, built from its base row now loaded; 0 with `why` when there is none.
inline std::uint32_t rowOf(const std::string& name, std::string& why) {
    State& s = st();
    const auto d = s.defs.find(name);
    if (d == s.defs.end())
        return 0;
    const std::uint32_t base = particleRow(d->second.base);
    if (base == 0) {
        why = "the effect " + name + "'s base " + d->second.base + " is in no loaded particle sheet";
        return 0;
    }
    const ::manager::SParticleSheetData* const b = ps2ptr<::manager::SParticleSheetData>(base);
    for (Copy& c : s.copies)
        if (!c.retired && c.name == name) {
            if (c.base == base && c.baseMain == b->mainLod.addr && c.baseSub == b->subLod.addr)
                return c.row;
            c.retired = true;  // its base moved: the next sweep frees it once no emitter holds it
        }
    if (b->mainLod.addr == 0) {
        why = "the base " + d->second.base + " has no effect records";
        return 0;
    }
    Copy c;
    c.owner = d->second.owner;
    c.name = name;
    c.base = base;
    c.baseMain = b->mainLod.addr;
    c.baseSub = b->subLod.addr;
    c.bytes = 0x60u + lodBytes(c.baseMain) + lodBytes(c.baseSub);
    std::vector<std::uint32_t>& fl = s.freeBlocks[c.bytes];
    c.block = takeBlock(fl, c.bytes);
    if (c.block == 0) {
        why = "no memory for the effect " + name;
        return 0;
    }
    c.row = c.block;
    std::memcpy(ps2ptr<void>(c.row), ps2ptr<void>(base), sizeof(::manager::SParticleSheetData));
    ::manager::SParticleSheetData* const r = ps2ptr<::manager::SParticleSheetData>(c.row);
    // Packed references are relative to the word holding them: at the copy's address they would point elsewhere.
    wr(c.row + 0x20u, 0u);
    r->damageDefRef = 0;
    std::uint32_t at = c.block + 0x60u;
    for (const std::uint32_t src : {c.baseMain, c.baseSub}) {
        std::uint32_t* const slot = src == c.baseMain ? &r->mainLod.addr : &r->subLod.addr;
        if (src == 0) {
            *slot = 0;
            continue;
        }
        const std::uint32_t n = lodBytes(src);
        std::memcpy(ps2ptr<void>(at), ps2ptr<void>(src), 0x140);
        ::manager::ParticleEffectLod* const l = ps2ptr<::manager::ParticleEffectLod>(at);
        constexpr std::uint32_t kLod = sizeof(::manager::ParticleEffectLod);
        std::memcpy(ps2ptr<void>(at + kLod), ps2ptr<void>(l->effects.addr), n - kLod);
        l->effects.addr = at + kLod;
        *slot = at;
        at += n;
    }
    const Def& def = d->second;
    if (!def.texture.empty()) {
        std::string how;
        c.texSlot = textureSlot(def.texture, how);
        if (c.texSlot < 0) {
            st().freeBlocks[c.bytes].push_back(c.block);
            why = "no loaded texture is named " + def.texture;
            return 0;
        }
        SDL_Log("[mod-effect] %s: texture %s is store slot %d (%s)", name.c_str(), def.texture.c_str(), c.texSlot,
                how.c_str());
        const Set t{-1, fieldOf("texture_slot"), static_cast<double>(c.texSlot)};
        applySet(r->mainLod.addr, t);
        applySet(r->subLod.addr, t);
    }
    for (const Set& set : def.sets) {
        applySet(r->mainLod.addr, set);
        applySet(r->subLod.addr, set);
    }
    if (def.maxLive > 0)
        for (const std::uint32_t l : {r->mainLod.addr, r->subLod.addr})
            if (l != 0)
                ps2ptr<::manager::ParticleEffectLod>(l)->maxParticles = std::min(def.maxLive, kMaxLiveCap);
    if (!s.hooked) {
        ::kernel::platform::modHooksSetHost("cleanupParticleSegment", &segmentGoing);
        s.hooked = true;
    }
    ++s.built;
    SDL_Log("[mod-effect] %s built from %s: row 0x%08x (game row 0x%08x), %u bytes", name.c_str(), def.base.c_str(),
            c.row, base, c.bytes);
    s.copies.push_back(c);
    return s.copies.back().row;
}

// Frees each retired copy no emitter holds any more; plays whose emitter has gone are marked ended.
inline void sweep() {
    State& s = st();
    if (s.copies.empty() && s.plays.empty())
        return;
    std::map<std::uint32_t, int> held;
    std::map<std::int32_t, bool> liveLinks;
    forEachNode([&](std::uint32_t node) {
        const ::manager::ParticleEmitterList* const n = ps2ptr<::manager::ParticleEmitterList>(node);
        ++held[n->effectSheet.addr];
        liveLinks[n->emitter.subLink] = true;
    });
    for (auto& [link, play] : s.plays)
        play.ended = play.ended || liveLinks.count(link) == 0;
    while (s.plays.size() > 256) {
        auto old = std::find_if(s.plays.begin(), s.plays.end(), [](const auto& kv) { return kv.second.ended; });
        if (old == s.plays.end())
            break;
        s.plays.erase(old);
    }
    for (auto it = s.copies.begin(); it != s.copies.end();) {
        if (it->retired && held[it->row] == 0) {
            SDL_Log("[mod-effect] %s: copy 0x%08x freed", it->name.c_str(), it->row);
            freeCopy(*it);
            it = s.copies.erase(it);
        } else {
            ++it;
        }
    }
}

// Before the game frees a particle segment's rows: the copies made from them lose their emitters the way the game's
// own rows do, and are freed.
inline bool segmentGoing(Frame& f) {
    using ::kernel::platform::modhook::load;
    const std::int32_t id = load<std::int32_t>(f.args[0]);
    if (id == 0)
        return false;
    State& s = st();
    for (int i = 0; i < 0x32; ++i) {
        const ::manager::AinParticleSegment* const seg = ::g_ainParticleSegment() + i;
        if (static_cast<std::int32_t>(seg->descriptor) != id)
            continue;
        const std::uint32_t lo = seg->emitters, hi = seg->emitters + seg->emitterCount * 0x54u;
        for (auto it = s.copies.begin(); it != s.copies.end();) {
            if (it->base >= lo && it->base < hi) {
                removeNodesOf(it->row);
                SDL_Log("[mod-effect] %s: its base's segment unloads; copy 0x%08x freed", it->name.c_str(), it->row);
                freeCopy(*it);
                it = s.copies.erase(it);
            } else {
                ++it;
            }
        }
    }
    return false;
}

// The record a play kicks: a mod effect's copy, else a game row ("ROW" or "SHEET/ROW").
inline std::uint32_t recordFor(const std::string& name, std::string& why) {
    if (st().defs.count(name) != 0)
        return rowOf(name, why);
    const std::uint32_t r = particleRow(name);
    if (r == 0)
        why = "no mod effect or loaded particle row is named " + name;
    return r;
}

inline void pushLod(ColossusCall& c, std::uint32_t lod) {
    const ::manager::ParticleEffectLod* const l = ps2ptr<::manager::ParticleEffectLod>(lod);
    c.out.push_back(l->maxParticles);
    c.out.push_back(l->effectCount);
    for (int i = 0; i < l->effectCount; ++i) {
        const std::uint32_t e = l->effects.addr + static_cast<std::uint32_t>(i) * 0x1BCu;
        for (const Field& f : kFields)
            c.out.push_back(f.kind == 1 ? static_cast<double>(static_cast<std::int32_t>(rd(e + f.off)))
                                        : rdf(e + f.off));
        c.outStr += slotName(static_cast<int>(static_cast<std::int32_t>(rd(e + 8u)))) + '\x1f';
    }
}

}  // namespace fx

// fx_* ops: c.str starts with the calling mod's key, then \x1f-separated strings.
inline bool effectOp(ColossusCall& c) {
    fx::State& s = fx::st();
    const std::vector<std::string> parts = fx::split(c.str);
    const std::string& owner = parts[0];
    if (c.op != "fx_forget")
        fx::sweep();
    if (c.op == "fx_define") {
        // owner, name, base, texture, then "key" or "emitter:key" per number; nums: max_live, then the values
        if (parts.size() < 4) {
            c.err = "bad define";
            return false;
        }
        const std::string& name = parts[1];
        const auto had = s.defs.find(name);
        if (had != s.defs.end() && had->second.owner != owner) {
            c.err = "the effect " + name + " is defined by " + had->second.owner;
            return false;
        }
        fx::Def d;
        d.owner = owner;
        d.base = parts[2];
        d.texture = parts[3];
        d.maxLive = static_cast<int>(num(c, 0, -1.0f));
        for (std::size_t i = 4; i < parts.size(); ++i) {
            std::string key = parts[i];
            int emitter = -1;
            if (const std::size_t colon = key.find(':'); colon != std::string::npos) {
                emitter = std::atoi(key.c_str()) - 1;
                key = key.substr(colon + 1);
            }
            const fx::Field* const f = fx::fieldOf(key);
            if (f == nullptr || key == "texture_slot") {
                c.err = "no effect field " + key;
                return false;
            }
            d.sets.push_back({emitter, f, static_cast<double>(i - 4 + 1 < c.num.size() ? c.num[i - 4 + 1] : 0.0)});
        }
        for (fx::Copy& cp : s.copies)
            if (cp.name == name)
                cp.retired = true;
        s.defs[name] = d;
        fx::sweep();
        std::string why;
        c.out.push_back(fx::rowOf(name, why) != 0 ? 1 : 0);
        c.outStr = why;
        return true;
    }
    if (c.op == "fx_forget_one" || c.op == "fx_forget") {
        // fx_forget_one: owner, name. fx_forget: the mod unloads: every effect of it, its emitters taken away now.
        const bool all = c.op == "fx_forget";
        int n = 0;
        for (auto it = s.defs.begin(); it != s.defs.end();) {
            if (it->second.owner == owner && (all || it->first == parts[1])) {
                ++n;
                it = s.defs.erase(it);
            } else {
                ++it;
            }
        }
        for (fx::Copy& cp : s.copies)
            if (cp.owner == owner && (all || cp.name == parts[1])) {
                cp.retired = true;
                if (all)
                    fx::removeNodesOf(cp.row);
            }
        for (auto it = s.plays.begin(); it != s.plays.end();)
            it = it->second.owner == owner && all ? s.plays.erase(it) : std::next(it);
        if (all)
            return true;
        fx::sweep();
        c.out.push_back(n);
        return true;
    }
    if (c.op == "fx_play") {
        // owner, name; nums: where (0 world, 1 the player, 2 a colossus), handle, node, x, y, z, yaw
        std::string why;
        const std::uint32_t rec = fx::recordFor(parts.size() > 1 ? parts[1] : "", why);
        if (rec == 0) {
            c.out.push_back(0);
            c.outStr = why;
            return true;
        }
        const int where = static_cast<int>(num(c, 0));
        std::uint32_t obj = 0;
        if (where == 1) {
            obj = playerObj();
            if (obj == 0) {
                c.err = "no player object";
                return false;
            }
        } else if (where == 2) {
            Slot* const sl = slotOf(static_cast<int>(num(c, 1)));
            if (sl == nullptr || sl->obj == 0) {
                c.err = "no colossus " + std::to_string(static_cast<int>(num(c, 1)));
                return false;
            }
            obj = sl->obj;
        }
        static thread_local const std::uintptr_t s_gp = ::kernel::ps2mem::createPartition(0x40, 0x10);
        ::manager::GeometryPointer* const gp = reinterpret_cast<::manager::GeometryPointer*>(s_gp);
        std::memset(gp, 0, 0x40);
        const float half = deg2rad(num(c, 6)) * 0.5f;
        alignas(16) float quat[4] = {0.0f, std::sin(half), 0.0f, std::cos(half)};
        alignas(16) float pos[4] = {num(c, 3), num(c, 4), num(c, 5), 1.0f};
        if (obj == 0)
            ::manager::SetGeometryPointerGlobalState(gp, reinterpret_cast<const std::uint32_t*>(quat),
                                                     reinterpret_cast<const std::uint32_t*>(pos));
        else
            ::manager::SetGeometryPointerNodePosState(gp, static_cast<std::int32_t>(obj),
                                                      static_cast<std::int32_t>(num(c, 2, -2.0f)), quat, pos);
        alignas(16) float back[4];
        ::manager::GetGeometryPointerPosition(back, gp);
        const std::int32_t link = ::manager::SequenceKickParticle(
            static_cast<std::int32_t>(rec), static_cast<std::int32_t>(static_cast<std::uint32_t>(s_gp)));
        if (link == 0) {
            c.out.push_back(0);
            c.outStr = "the game kicked no emitter for " + parts[1];
            return true;
        }
        fx::Play& play = s.plays[link];
        play = fx::Play{};
        play.owner = owner;
        play.row = rec;
        c.out.push_back(link);
        for (int a = 0; a < 3; ++a)
            c.out.push_back(back[a]);
        c.out.push_back(rec);
        return true;
    }
    if (c.op == "fx_stop" || c.op == "fx_state") {
        // nums: the play's id, now (fx_stop). fx_state: alive, emitters, live, spawned, finished, record, pool,
        // records seen, of them now in the free pool, of them now in another emitter's list, then up to
        // kMaxParticlesOut x {life, age, size, r, g, b, alpha, x, y, z}
        const std::int32_t id = static_cast<std::int32_t>(num(c, 0));
        const auto p = s.plays.find(id);
        std::uint32_t found = 0;
        if (p != s.plays.end() && !p->second.ended)
            fx::forEachNode([&](std::uint32_t node) {
                const ::manager::ParticleEmitterList* const n = ps2ptr<::manager::ParticleEmitterList>(node);
                if (found == 0 && n->emitter.subLink == id && n->effectSheet.addr == p->second.row)
                    found = node;
            });
        if (c.op == "fx_stop") {
            if (found != 0)
                ::manager::end_particle_emitter(0, static_cast<std::int32_t>(found), num(c, 1) != 0.0f ? 1 : 0);
            c.out.push_back(found != 0 ? 1 : 0);
            return true;
        }
        const ::manager::ParticleEmitter* const e =
            found != 0 ? &ps2ptr<::manager::ParticleEmitterList>(found)->emitter : nullptr;
        c.out.push_back(e != nullptr ? 1 : 0);
        c.out.push_back(p != s.plays.end() ? fx::nodesOf(p->second.row) : 0);
        c.out.push_back(e != nullptr ? e->particles.count : 0);
        c.out.push_back(e != nullptr ? e->spawnedCount : 0);
        c.out.push_back(e != nullptr ? e->spawnFinished : 0);
        c.out.push_back(p != s.plays.end() ? p->second.row : 0);
        c.out.push_back(particleFreePool()->count);
        if (e != nullptr)
            for (std::uint32_t r = e->particles.head.addr, k = 0; r != 0 && k < 800; ++k) {
                p->second.held.insert(r);
                r = ps2ptr<::manager::ParticleRecord>(r)->next.addr;
            }
        // Where the records it held are now: a record no list holds is lost to the game.
        std::uint32_t inFree = 0, inOther = 0;
        if (p != s.plays.end() && !p->second.held.empty()) {
            const std::set<std::uint32_t>& held = p->second.held;
            for (std::uint32_t r = particleFreePool()->head.addr, k = 0; r != 0 && k < 800; ++k) {
                inFree += held.count(r) != 0 ? 1u : 0u;
                r = ps2ptr<::manager::ParticleRecord>(r)->next.addr;
            }
            fx::forEachNode([&](std::uint32_t node) {
                if (node == found)
                    return;
                const ::manager::ParticleEmitter& em = ps2ptr<::manager::ParticleEmitterList>(node)->emitter;
                for (std::uint32_t r = em.particles.head.addr, k = 0; r != 0 && k < 800; ++k) {
                    inOther += held.count(r) != 0 ? 1u : 0u;
                    r = ps2ptr<::manager::ParticleRecord>(r)->next.addr;
                }
            });
        }
        c.out.push_back(p != s.plays.end() ? static_cast<double>(p->second.held.size()) : 0.0);
        c.out.push_back(inFree);
        c.out.push_back(inOther);
        if (e != nullptr) {
            std::uint32_t r = e->particles.head.addr;
            for (int k = 0; r != 0 && k < e->particles.count && k < fx::kMaxParticlesOut; ++k) {
                const ::manager::ParticleRecord* const pr = ps2ptr<::manager::ParticleRecord>(r);
                for (float v : {pr->life, pr->age, pr->size, pr->colorR, pr->colorG, pr->colorB, pr->alpha, pr->pos[0],
                                pr->pos[1], pr->pos[2]})
                    c.out.push_back(v);
                r = pr->next.addr;
            }
        }
        return true;
    }
    if (c.op == "fx_info") {
        // owner, name: the record a play of it would kick, as the game holds it. nums: row, game row, then per LOD
        // (main, sub): max_live, emitter count, then per emitter the kFields values; outStr each emitter's texture
        std::string why;
        const std::uint32_t rec = fx::recordFor(parts.size() > 1 ? parts[1] : "", why);
        if (rec == 0) {
            c.outStr = why;
            return true;
        }
        const ::manager::SParticleSheetData* const r = ps2ptr<::manager::SParticleSheetData>(rec);
        std::uint32_t game = rec;
        for (const fx::Copy& cp : s.copies)
            if (cp.row == rec)
                game = cp.base;
        c.out.push_back(rec);
        c.out.push_back(game);
        for (const std::uint32_t l : {r->mainLod.addr, r->subLod.addr}) {
            if (l == 0) {
                c.out.push_back(-1);
                c.out.push_back(0);
            } else {
                fx::pushLod(c, l);
            }
        }
        return true;
    }
    if (c.op == "fx_pool") {
        // the free particle records, mod effect copies built / freed / held, plays tracked
        c.out.push_back(particleFreePool()->count);
        c.out.push_back(s.built);
        c.out.push_back(s.freed);
        c.out.push_back(static_cast<double>(s.copies.size()));
        c.out.push_back(static_cast<double>(
            std::count_if(s.plays.begin(), s.plays.end(), [](const auto& kv) { return !kv.second.ended; })));
        if (num(c, 0) == 0.0f)
            return true;
        // nums[0] != 0: the pool's users, every emitter of every particle geodisp grouped by its row and what its
        // geometry pointer follows (the object of an object or node attach, 0 for a place), most records first:
        // the count, then per user row, owner, attach state, emitters, records, and the first emitter's x, y, z;
        // outStr the rows' names, 0x1f after each
        struct User {
            std::uint32_t row, owner;
            std::int32_t state;
            int emitters = 0, records = 0;
            float pos[3];
        };
        std::vector<User> users;
        fx::forEachNode([&](std::uint32_t node) {
            const ::manager::ParticleEmitterList* const n = ps2ptr<::manager::ParticleEmitterList>(node);
            const ::manager::GeometryPointer& g = n->emitter.geometryPointer;
            const bool attached =
                g.state == ::manager::kGeoPtrObjectNode || g.state == ::manager::kGeoPtrNodePosGlobalRot;
            const std::uint32_t owner = attached ? static_cast<std::uint32_t>(g.object) : 0u;
            auto it = std::find_if(users.begin(), users.end(), [&](const User& u) {
                return u.row == n->effectSheet.addr && u.owner == owner && u.state == g.state;
            });
            if (it == users.end()) {
                users.push_back({n->effectSheet.addr,
                                 owner,
                                 g.state,
                                 0,
                                 0,
                                 {n->emitter.position[0], n->emitter.position[1], n->emitter.position[2]}});
                it = users.end() - 1;
            }
            ++it->emitters;
            it->records += n->emitter.particles.count;
        });
        std::stable_sort(users.begin(), users.end(),
                         [](const User& a, const User& b) { return a.records > b.records; });
        const std::size_t shown = std::min<std::size_t>(users.size(), 64);
        c.out.push_back(static_cast<double>(shown));
        for (std::size_t i = 0; i < shown; ++i) {
            const User& u = users[i];
            for (const double v :
                 {static_cast<double>(u.row), static_cast<double>(u.owner), static_cast<double>(u.state),
                  static_cast<double>(u.emitters), static_cast<double>(u.records), static_cast<double>(u.pos[0]),
                  static_cast<double>(u.pos[1]), static_cast<double>(u.pos[2])})
                c.out.push_back(v);
            char name[40] = {};
            if (u.row != 0)
                if (const std::uint32_t na = ps2ptr<::manager::SParticleSheetData>(u.row)->name.addr; na != 0)
                    std::snprintf(name, sizeof name, "%.39s", ps2ptr<const char>(na));
            c.outStr += name;
            c.outStr += '\x1f';
        }
        return true;
    }
    c.err = "no effect call " + c.op;
    return false;
}

}  // namespace mod_colossus
}  // namespace gamecore
