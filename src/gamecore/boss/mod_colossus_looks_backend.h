#pragma once
// colossus.eye and colossus.weak_texture: an imported
// colossus's eye colour and weak-point glow through the game's own code. The colossi carry both as data: eye modes
// (updateEyeWork scales each mode's textures' CLUT toward its colour and moves between modes on its conditions) and
// texture references on the boss part rows (SCRExecBossPreProcess scales their CLUT alpha by the weak point's effect
// intensity). A mod colossus has neither, so the host lays them out in PS2 memory: eye modes off, calm and angry with
// a texture the mod names, and the part rows' references to the textures the mod names for each point; and a
// perception parameter record (_SCRPerceptionParam), which the colossi name from their modes' SCRFixStatus, so the
// game's updatePerceptionWork runs the sight check that SCRConditionPlayerInSight reads. The game runs the rest. Included at the end of mod_colossus_backend.h; nothing here changes a ported body.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "../../manager/tex/tex_scale_clut.h"

namespace gamecore {
namespace mod_colossus {

constexpr std::uint32_t kLooksArena = 0x1800;
constexpr int kLooksSlots = 24;
constexpr int kEyeTextures = 5;  // updateEyeWork walks at most five entries a mode
constexpr int kSigilTextures = 4;
// Valus's eye modes (retail _SCREyeModeMINOTOUR_A): standby (off), start-up (waking), normal (calm), damage (angry),
// death (dead), lost, and parent (the player on the colossus: calm, and not lost while there).
enum EyeMode { kEyeOff = 0, kEyeCalm = 1, kEyeAngry = 2, kEyeDead = 3, kEyeWaking = 4, kEyeLost = 5, kEyeParent = 6 };
constexpr int kEyeModes = 7;
// _SCRPerceptionParam, 40 bytes (perceptionExec, updatePerceptionWork): near radius, near half-height, sight distance,
// half-angle across, highest and lowest pitch (degrees), seconds kept after losing the player, seconds in view and
// seconds near before it counts, seconds a heard bow holds. Default: Valus's mode record 1 (retail MINOTOUR group).
constexpr int kPerceptionWords = 10;
constexpr float kValusPerception[kPerceptionWords] = {40.0f,  100.0f, 80.0f, 80.0f, 60.0f,
                                                      -75.0f, 15.0f,  0.5f,  2.0f,  10.0f};
inline const char* eyeModeName(int m) {
    return m == kEyeOff      ? "off"
           : m == kEyeCalm   ? "calm"
           : m == kEyeAngry  ? "angry"
           : m == kEyeDead   ? "dead"
           : m == kEyeWaking ? "waking"
           : m == kEyeLost   ? "lost"
           : m == kEyeParent ? "parent"
                             : "(none)";
}
// The mode colossus.eye_state reports: lost reads as off and parent as calm, the colours they share.
inline const char* eyeStateName(int m) {
    return eyeModeName(m == kEyeLost ? kEyeOff : m == kEyeParent ? kEyeCalm : m);
}

struct Looks {
    // eye
    std::vector<std::string> eyeTex;
    std::vector<std::uint32_t> eyeObj;
    // Valus's eye statuses (retail _SCREyeStatusALWAYS): black unseen, cyan calm, orange hit, black over 3 s dead.
    // Cyan and orange are his rows 4 and 8 bit for bit (0x3F2DADAD 0x3F7DFDFD 0x3F69E9E9, 0x3F2EAEAE 0x3F018181):
    // one ULP under 173, 253, 233, 174, 129 of 255. colossus.eye's Lua defaults are the same floats.
    // hold: Valus's damage mode goes back to normal after 5 s.
    // wake: start-up's cyan over 3 s, once, from standby (_SCREyeStatusALWAYS row 0).
    float col[4][4] = {{0.0f, 0.0f, 0.0f, 0.0f},
                       {0.678431332f, 0.992156804f, 0.913725436f, 1.0f},
                       {1.0f, 0.682352901f, 0.505882323f, 1.0f},
                       {0.0f, 0.0f, 0.0f, 0.0f}};
    float fade = 0.5f, hold = 5.0f, deadFade = 3.0f, wake = 3.0f;
    bool onHit = true, onAttack = true, onDeath = true;
    bool sight = true;  // off until the game's sight check sees the player, calm once it does, off once lost
    int follow = 0;     // a colossus whose eye work scales this one's textures, as a colossus's parts share its eye
    int followMode = -2;
    bool perceive = false;  // colossus.sees_player asked for the sight check without an eye
    float perc[kPerceptionWords] = {};
    std::uint32_t percRec = 0;
    int lastSeen = -1, sightLogs = 0;
    int want = -2;  // the mode the next tick sets, -1 none, -2 the first mode
    std::uint32_t root = 0, modeRec[kEyeModes] = {};
    bool created = false;
    int lastMode = -2, eyeLogs = 0;
    // weak-point textures, per point
    std::vector<std::string> sigilTex[kMaxPoints];
    bool sigilByMod[kMaxPoints] = {};  // colossus.weak_texture named them: the group's are not applied
    std::uint32_t sigilObj[kMaxPoints][kSigilTextures] = {};
    std::uint32_t sigilHeader[kTexSlots] = {};
    std::vector<std::uint32_t> sigilList;  // the distinct texture objects, slot k's at k
    float lastAlpha[kMaxPoints];
    int sigilLogs = 0;
    bool dirty = true, missLogged = false;
    int retry = 0, ticks = 0;
    Looks() {
        for (float& a : lastAlpha)
            a = -1.0f;
        for (int i = 0; i < kPerceptionWords; ++i)
            perc[i] = kValusPerception[i];
    }
};

// A texture the game holds by name: the symbol its NTO exports (the name a model's texture record imports), else the
// name after the NTO's CLUT, as texScaleClutAlphaByName finds it.
inline std::uint32_t texObjectNamed(const std::string& name) {
    std::uint32_t sym = 0;
    if (!::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(name.c_str()), sym))
        sym = 0;
    for (std::uint32_t node = static_cast<std::uint32_t>(::texObjListHead), n = 0; node != 0 && n < 8192; ++n) {
        const ::manager::TexListNode* const link = ps2ptr<const ::manager::TexListNode>(node);
        const ::manager::TexClutRecord* const rec = ps2ptr<const ::manager::TexClutRecord>(link->clutRecord);
        const ::manager::TexObject* const obj = ps2ptr<const ::manager::TexObject>(rec->texObject);
        const ::manager::NtoHeader* const hdr = ps2ptr<const ::manager::NtoHeader>(obj->ntoHeader);
        const std::uint32_t psm = hdr->format & ::manager::kNtoFormatPsmMask;
        const std::int32_t clutBytes =
            psm == ::manager::kGsPsmT8 || psm == ::manager::kGsPsmT8H                                    ? 1024
            : psm == ::manager::kGsPsmT4 || psm == ::manager::kGsPsmT4HL || psm == ::manager::kGsPsmT4HH ? 64
                                                                                                         : -1;
        if (clutBytes > 0 && sym != 0 &&
            (rec->texObject == sym || rec->texObject == rd(sym) || obj->ntoHeader == sym || obj->ntoHeader == rd(sym)))
            return rec->texObject;
        if (clutBytes > 0 &&
            name == reinterpret_cast<const char*>(hdr) + hdr->clutOffset + static_cast<std::uint32_t>(clutBytes))
            return rec->texObject;
        node = link->next;
    }
    return 0;
}
// The live CLUT's last entry beside the texture's own: the colour texScaleClut and texScaleClutAlpha write.
inline void clutSample(std::uint32_t texObj, std::uint8_t src[4], std::uint8_t live[4]) {
    std::memset(src, 0, 4);
    std::memset(live, 0, 4);
    if (texObj == 0)
        return;
    const ::manager::NtoHeader* const hdr =
        ps2ptr<const ::manager::NtoHeader>(ps2ptr<const ::manager::TexObject>(texObj)->ntoHeader);
    const std::uint32_t psm = hdr->format & ::manager::kNtoFormatPsmMask;
    const std::uint32_t n = psm == ::manager::kGsPsmT8 || psm == ::manager::kGsPsmT8H ? 256u : 16u;
    std::memcpy(src, reinterpret_cast<const std::uint8_t*>(hdr) + hdr->clutOffset + (n - 1u) * 4u, 4);
    std::memcpy(live,
                ps2ptr<const std::uint8_t>(ps2ptr<const ::manager::TexClutRecord>(hdr->clutRecord)->clutBuffers[0]) +
                    (n - 1u) * 4u,
                4);
}

inline Looks& looksOf(Slot& s) {
    if (!s.looks)
        s.looks = std::make_shared<Looks>();
    return *s.looks;
}

// The records, rebuilt whenever a texture resolves or the mod changes them: the eye modes with their entries and
// transitions, and one sheet per weak-point texture, whose slots sit in the boss-work block below
// the part rows (kMemTexSlots).
inline bool looksBuild(Slot& s, std::string& err) {
    Looks& L = *s.looks;
    if (s.looksArena == 0)
        s.looksArena = takeBlock(host().freeLooks, kLooksArena);
    if (s.looksArena == 0)
        return err = "no memory for the looks records", false;
    std::memset(ps2ptr<std::uint8_t>(s.looksArena), 0, kLooksArena);
    BrainBuilder b;
    b.beginAt(s.looksArena, kLooksArena, kLooksSlots);
    L.root = 0;
    L.percRec = 0;
    std::vector<std::uint32_t> eye;
    for (std::uint32_t o : L.eyeObj)
        if (o != 0 && L.follow == 0)
            eye.push_back(o);
    if (!eye.empty()) {
        const std::uint32_t finishCell = ::kernel::xff_import::resolveImport("SCRConditionDef_ORIENT_FINISH");
        const std::uint32_t finish = finishCell != 0 ? rd(finishCell) : 0u;
        if (finish == 0)
            return err = "the game's SCRConditionDef_ORIENT_FINISH row is not loaded", false;
        const std::uint32_t nt = static_cast<std::uint32_t>(eye.size());
        std::vector<BrainSheet> tex;
        for (std::uint32_t o : eye) {
            tex.push_back(b.sheet("_TexObjRef", 16, 1));
            wr(tex.back().data + 12u, o);
        }
        const std::uint32_t nm = static_cast<std::uint32_t>(kEyeModes);
        const BrainSheet ent = b.sheet("_SCREyeEntry", 24, nm * (nt + 1u));
        const BrainSheet mode = b.sheet("_SCREyeMode", 8, nm);
        const BrainSheet ori = b.sheet("_SCREyeOrient", 12, 28);
        const BrainSheet cond = b.sheet("_SCRConditionDef", 80, 12);  // each condition and its zero end row
        const BrainSheet fin = b.sheet("_SCRConditionDef", 80, 1, finish);
        L.root = b.take(4, 4);
        for (std::uint32_t m = 0; m < nm; ++m) {
            for (std::uint32_t k = 0; k < nt; ++k) {
                const std::uint32_t e = ent.data + (m * (nt + 1u) + k) * 24u;
                BrainBuilder::ref(tex[k], 0, e);
                const std::uint32_t cm = m == kEyeWaking || m == kEyeParent ? kEyeCalm : m == kEyeLost ? kEyeOff : m;
                for (std::uint32_t c = 0; c < 4; ++c)
                    wrf(e + 4u + c * 4u, L.col[cm][c]);
                wrf(e + 20u, m == kEyeDead ? L.deadFade : m == kEyeWaking ? L.wake : L.fade);
            }
            BrainBuilder::ref(ent, m * (nt + 1u), mode.data + m * 8u);
            L.modeRec[m] = mode.data + m * 8u;
        }
        const std::uint32_t attacked = codeWordOf("SCRConditionAttacked");
        const std::uint32_t inSight = codeWordOf("SCRConditionPlayerInSight");
        const std::uint32_t inLost = codeWordOf("SCRConditionPlayerInLost");
        const std::uint32_t lessLife = codeWordOf("SCRConditionLessMyselfLife");
        const std::uint32_t onCol = codeWordOf("SCRConditionPlayerParentColAttr");
        const std::uint32_t words[6] = {attacked, inSight, inLost, lessLife, onCol, onCol};
        for (std::uint32_t r = 0; r < 6; ++r) {
            wr(cond.data + r * 160u + 0x00u, 1u);
            wr(cond.data + r * 160u + 0x04u, r == 5 ? 0u : 1u);
            wr(cond.data + r * 160u + 0x08u, words[r]);
        }
        wrf(cond.data + 3u * 160u + 0x18u, 1e-5f);  // Valus's death row (ALWAYS row 135): life below 1e-5 %
        // ALWAYS rows 32 / 34: the player's ColCont2 status (mask 1, value 1: a BOSS surface) held / not held
        for (std::uint32_t r = 4; r < 6; ++r) {
            wr(cond.data + r * 160u + 0x28u, 1u);
            wr(cond.data + r * 160u + 0x30u, 1u);
        }
        const bool sight = L.sight && inSight != 0 && inLost != 0;
        const bool death = L.onDeath && lessLife != 0;
        const bool parent = sight && onCol != 0;
        const bool waking = sight && L.wake > 0.0f;
        // Valus's lists in his order (_SCREyeOrientMINOTOUR_A). off wakes once the player is in sight or on the
        // colossus (Valus's own wake is an arena-floor test a mod arena does not have); waking turns calm once its
        // fade is done; calm: parent, lost, angry once hit; lost: calm once in sight, angry, parent; parent: calm once
        // off the colossus, angry; angry: calm after its hold; each: dead once the life is gone, the last row.
        std::uint32_t row = 0;
        auto orient = [&](std::uint32_t m) { BrainBuilder::ref(ori, row, mode.data + m * 8u + 4u); };
        auto finRow = [&]() { BrainBuilder::ref(fin, 0, ori.data + row++ * 12u); };
        auto onCond = [&](std::uint32_t c, std::uint32_t to) {
            BrainBuilder::ref(cond, c * 2u, ori.data + row * 12u);
            BrainBuilder::ref(mode, to, ori.data + row * 12u + 4u);
            ++row;
        };
        auto afterRow = [&](std::uint32_t to, float minTime) {  // no condition: execCondition passes it
            BrainBuilder::ref(mode, to, ori.data + row * 12u + 4u);
            wrf(ori.data + row * 12u + 8u, minTime);
            ++row;
        };
        const bool hit = L.onHit && attacked != 0;
        const std::uint32_t woken = waking ? kEyeWaking : kEyeCalm;
        orient(kEyeOff);
        if (sight)
            onCond(1, woken);
        if (parent)
            onCond(4, woken);
        if (death)
            onCond(3, kEyeDead);
        finRow();
        orient(kEyeWaking);
        afterRow(kEyeCalm, L.wake);
        if (death)
            onCond(3, kEyeDead);
        finRow();
        orient(kEyeCalm);
        if (parent)
            onCond(4, kEyeParent);
        if (sight)
            onCond(2, kEyeLost);
        if (hit)
            onCond(0, kEyeAngry);
        if (death)
            onCond(3, kEyeDead);
        finRow();
        orient(kEyeLost);
        if (sight)
            onCond(1, kEyeCalm);
        if (hit && sight)
            onCond(0, kEyeAngry);
        if (death)
            onCond(3, kEyeDead);
        if (parent)
            onCond(4, kEyeParent);
        finRow();
        orient(kEyeParent);
        if (parent)
            onCond(5, kEyeCalm);
        if (hit)
            onCond(0, kEyeAngry);
        if (death)
            onCond(3, kEyeDead);
        finRow();
        orient(kEyeAngry);
        afterRow(kEyeCalm, L.hold);
        if (death)
            onCond(3, kEyeDead);
        finRow();
        orient(kEyeDead);
        finRow();
        BrainBuilder::ref(mode, sight ? kEyeOff : kEyeCalm, L.root);
    }
    if ((L.sight && !eye.empty()) || L.perceive) {
        const BrainSheet pp = b.sheet("_SCRPerceptionParam", 40, 1);
        for (int i = 0; i < kPerceptionWords; ++i)
            wrf(pp.data + static_cast<std::uint32_t>(i) * 4u, L.perc[i]);
        L.percRec = pp.data;
    }
    L.sigilList.clear();
    for (int i = 0; i < kMaxPoints; ++i)
        for (int k = 0; k < kSigilTextures; ++k) {
            const std::uint32_t o = L.sigilObj[i][k];
            if (o != 0 && std::find(L.sigilList.begin(), L.sigilList.end(), o) == L.sigilList.end())
                L.sigilList.push_back(o);
        }
    if (L.sigilList.size() > static_cast<std::size_t>(kTexSlots))
        return err = "at most " + std::to_string(kTexSlots) + " weak-point textures on one colossus", false;
    for (std::size_t k = 0; k < L.sigilList.size(); ++k) {
        const std::uint32_t h = b.take(0x28, 0x10), d = b.take(16, 0x10);
        wr(h + 0x08u, b.desc("_TexObjRef", 16));
        wr(h + 0x0Cu, 1u);
        wr(h + 0x10u, d);
        wr(d + 12u, L.sigilList[k]);
        L.sigilHeader[k] = h;
    }
    if (!b.err.empty())
        return err = b.err, false;
    L.created = false;
    L.dirty = false;
    return true;
}

// The part rows' four references (+0x44..+0x50) to the point's textures, each a packed reference back to its sheet's
// slot below the rows. Rewritten every tick: initBossWork clears the block at the brain's start.
inline void writeSigilRefs(Slot& s) {
    Looks& L = *s.looks;
    if (s.mem == 0)
        return;
    for (std::size_t k = 0; k < L.sigilList.size(); ++k)
        wr(s.mem + kMemTexSlots + static_cast<std::uint32_t>(k) * 4u, L.sigilHeader[k]);
    for (int i = 0; i < s.points; ++i)
        for (int j = 0; j < kSigilTextures; ++j) {
            const std::uint32_t cell = partAt(s, i) + 0x44u + static_cast<std::uint32_t>(j) * 4u;
            const std::uint32_t o = L.sigilObj[i][j];
            const auto it = std::find(L.sigilList.begin(), L.sigilList.end(), o);
            if (o == 0 || it == L.sigilList.end()) {
                wr(cell, 0u);
                continue;
            }
            const std::uint32_t slot = s.mem + kMemTexSlots + static_cast<std::uint32_t>(it - L.sigilList.begin()) * 4u;
            wr(cell, (cell - slot) & ::kernel::ps2mem::kBackRefOffsetMask);
        }
}

// A cleared point whose sigil has textures and is still in SCRExecBossPreProcess's flare and fade (its hold time,
// part row +0x40, runs 0..3 s; one more tick writes the 0).
inline bool looksSigilFading(const Slot& s) {
    if (!s.looks || s.looks->sigilList.empty())
        return false;
    for (int i = 0; i < s.points; ++i) {
        if (s.looks->sigilObj[i][0] == 0)
            continue;
        const std::uint32_t part = partAt(s, i);
        if (rdf(part + 0x1Cu) - rdf(saveAt(s, i) + 4u) <= 0.0f && rdf(part + 0x40u) < 3.5f)
            return true;
    }
    return false;
}

inline int eyeModeOf(const Looks& L, std::uint32_t rec) {
    for (int m = 0; m < kEyeModes; ++m)
        if (L.modeRec[m] != 0 && L.modeRec[m] == rec)
            return m;
    return -1;
}

// The sight check. The colossi set their perception record with setPerceptionParam when a mode's SCRFixStatus names
// one; a mod colossus's modes name none, so the host sets the built record the same way, and a table brain's
// updateScriptDataSystem runs updatePerceptionWork on it. Without a table brain the host does what that function does
// first (the player and its layout, the co-op target) and calls updatePerceptionWork.
inline void perceptionTick(Slot& s, void* obj, bool brainSteps) {
    Looks& L = *s.looks;
    if (L.percRec == 0)
        return;
    ::gamecore::SCRDataCtrlWork* const w = ::gamecore::getSCRDataCtrlWork(obj);
    std::uint8_t* const pw = w->perceptionWork;
    if (rd(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(pw)) + 0x40u) != L.percRec)
        ::gamecore::setPerceptionParam(reinterpret_cast<std::uint32_t*>(pw), L.percRec);
    if (!brainSteps) {
        const std::uint32_t player = ::gamecore::coopColossusTarget(
            s.obj, static_cast<std::uint32_t>(::gamecore::SCRGetFirstObj(
                       static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&gcGlobal()->playerGroup)))));
        if (player == 0)
            return;
        w->playerObj.addr = player;
        w->playerLayout.addr = static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(::manager::GetLayoutClass(ps2ptr<std::uint8_t>(player))));
        ::gamecore::updatePerceptionWork(reinterpret_cast<std::uintptr_t>(obj));
    }
    const int seen = w->playerInSight != 0 ? 1 : 0;
    if (seen != L.lastSeen && L.sightLogs < 64) {
        ++L.sightLogs;
        float pp[4] = {0, 0, 0, 0}, cp[4] = {0, 0, 0, 0};
        posOf(w->playerObj.addr, pp);
        posOf(s.obj, cp);
        const float dx = pp[0] - cp[0], dz = pp[2] - cp[2];
        std::fprintf(stderr,
                     "[looks] %d: tick %d sight %s the player (%s), distance %.1f, in view now %d, near now %d\n",
                     s.handle, L.ticks, seen ? "sees" : "does not see", brainSteps ? "table brain" : "host step",
                     std::sqrt(dx * dx + dz * dz), w->perceptResult[0] != 0 ? 1 : 0, w->perceptResult[4] != 0 ? 1 : 0);
        L.lastSeen = seen;
    }
}

// follow: the game's colossus parts that glow with the eye (kame_A's eye2_effect_nopaint, poseidon_A's horns) draw
// the eye's own texture, so the one eye work's texScaleClut colours them. A follower has no eye work: each tick its
// textures take the scale the leader's eye work gave the leader's texture k (its last one past the leader's count).
inline void followTick(Slot& s) {
    Looks& L = *s.looks;
    const Slot* const lead = slotOf(L.follow);
    if (lead == nullptr || !lead->looks || lead->looks->root == 0 || !lead->looks->created || lead->obj == 0 ||
        ::gamecore::CheckSCRCharaAIWorkPtr(ps2ptr<void>(lead->obj)) == 0)
        return;
    std::uint32_t n = 0;
    for (std::uint32_t o : lead->looks->eyeObj)
        n += o != 0 ? 1u : 0u;
    if (n == 0)
        return;
    const std::uint32_t ew = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(::gamecore::getSCRDataCtrlWork(ps2ptr<void>(lead->obj))->eyeWork));
    std::uint32_t k = 0;
    for (std::uint32_t o : L.eyeObj) {
        if (o == 0)
            continue;
        const std::uint32_t q = ew + 16u + (k < n ? k : n - 1u) * 16u;
        ++k;
        float rgba[4];
        for (std::uint32_t c = 0; c < 4; ++c)
            rgba[c] = rdf(q + c * 4u);
        ::texScaleClut(ps2ptr<std::uint8_t>(o), rgba);
    }
    const int now = eyeModeOf(*lead->looks, rd(ew + 4u));
    if (now != L.followMode && L.eyeLogs < 64) {
        ++L.eyeLogs;
        std::uint8_t src[4], live[4];
        clutSample(L.eyeObj.empty() ? 0u : L.eyeObj[0], src, live);
        std::fprintf(stderr,
                     "[looks] %d: tick %d eye follows %d: %s -> %s, scale (%.2f %.2f %.2f %.2f), CLUT %02x %02x %02x "
                     "%02x of %02x %02x %02x %02x\n",
                     s.handle, L.ticks, L.follow, eyeModeName(L.followMode), eyeModeName(now), rdf(ew + 16u),
                     rdf(ew + 20u), rdf(ew + 24u), rdf(ew + 28u), live[0], live[1], live[2], live[3], src[0], src[1],
                     src[2], src[3]);
        L.followMode = now;
    }
}

// Before SCRExecBossPreProcess on the colossus's fiber: names resolved, records built, the part references written,
// the eye work made and stepped (a table brain's updateScriptDataSystem steps it otherwise).
inline void looksTick(Slot& s) {
    if (!s.looks || s.obj == 0)
        return;
    Looks& L = *s.looks;
    ++L.ticks;
    if (L.retry-- <= 0) {
        L.retry = 30;
        auto resolve = [&](const std::string& n, std::uint32_t& o) {
            if (o == 0 && !n.empty() && (o = texObjectNamed(n)) != 0) {
                L.dirty = true;
                std::fprintf(stderr, "[looks] %d: texture %s at 0x%08x\n", s.handle, n.c_str(), o);
            } else if (o == 0 && !n.empty() && L.ticks > 600 && !L.missLogged) {
                L.missLogged = true;
                std::uint32_t sym = 0;
                ::kernel::xff2sym::resolveExternal(::kernel::MakeStrHashValue(n.c_str()), sym);
                std::fprintf(stderr, "[looks] %d: no loaded texture named %s (symbol 0x%08x)\n", s.handle, n.c_str(),
                             sym);
            }
        };
        L.eyeObj.resize(L.eyeTex.size());
        for (std::size_t k = 0; k < L.eyeTex.size(); ++k)
            resolve(L.eyeTex[k], L.eyeObj[k]);
        for (int i = 0; i < kMaxPoints; ++i)
            for (std::size_t k = 0; k < L.sigilTex[i].size() && k < static_cast<std::size_t>(kSigilTextures); ++k)
                resolve(L.sigilTex[i][k], L.sigilObj[i][k]);
    }
    if (L.dirty) {
        if (L.created && L.want < 0 && L.lastMode >= 0)
            L.want = L.lastMode;  // the rebuilt modes take up where the eye was
        std::string err;
        if (!looksBuild(s, err)) {
            std::fprintf(stderr, "[looks] %d: %s\n", s.handle, err.c_str());
            L.dirty = false;
        }
    }
    writeSigilRefs(s);
    for (int i = 0; i < s.points && s.work != 0; ++i) {
        if (L.sigilObj[i][0] == 0)
            continue;
        const float a = rdf(partAt(s, i) + 0x3Cu);
        if (L.sigilLogs < 64 && (L.lastAlpha[i] < 0.0f || std::fabs(a - L.lastAlpha[i]) >= 0.25f ||
                                 ((a == 0.0f) != (L.lastAlpha[i] == 0.0f)))) {
            ++L.sigilLogs;
            std::uint8_t src[4], live[4];
            clutSample(L.sigilObj[i][0], src, live);
            std::fprintf(stderr,
                         "[looks] %d: tick %d point %d sigil intensity %.2f, part ref 0x%08x (%s at 0x%08x), CLUT "
                         "alpha 0x%02x of 0x%02x\n",
                         s.handle, L.ticks, i + 1, a, rd(partAt(s, i) + 0x44u), L.sigilTex[i][0].c_str(),
                         L.sigilObj[i][0], live[3], src[3]);
            L.lastAlpha[i] = a;
        }
    }
    if (L.follow != 0)
        followTick(s);
    if (L.root == 0 && L.percRec == 0)
        return;
    void* const obj = ps2ptr<void>(s.obj);
    if (::gamecore::CheckSCRCharaAIWorkPtr(obj) == 0)
        return;
    if (s.brain && !tableBrainInited(s))
        return;  // initScriptDataSystem makes the eye work over again
    // The table brain stops at the defeat; the game's boss loop goes on stepping the eye (runBossScriptLoop).
    const bool brainSteps = s.brain && !s.defeated;
    perceptionTick(s, obj, brainSteps);
    if (L.root == 0)
        return;
    const std::uint32_t ew =
        static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(::gamecore::getSCRDataCtrlWork(obj)->eyeWork));
    if (!L.created) {
        ::gamecore::createEyeWork(static_cast<std::uint64_t>(s.obj), ps2ptr<std::uint32_t>(L.root));
        L.created = true;
        L.lastMode = -2;
        if (L.want == -2)
            L.want = L.percRec != 0 ? kEyeOff : kEyeCalm;
    }
    if (L.want >= 0) {
        wr(ew, L.modeRec[L.want]);
    }
    L.want = -1;
    if (!brainSteps)
        ::gamecore::updateEyeWork(obj);
    const int now = eyeModeOf(L, rd(ew + 4u));
    if (now != L.lastMode && L.eyeLogs < 64) {
        ++L.eyeLogs;
        std::uint8_t src[4], live[4];
        clutSample(L.eyeObj.empty() ? 0u : L.eyeObj[0], src, live);
        std::fprintf(stderr,
                     "[looks] %d: tick %d eye %s -> %s (%s), scale (%.2f %.2f %.2f %.2f), CLUT %02x %02x %02x %02x of "
                     "%02x %02x %02x %02x\n",
                     s.handle, L.ticks, eyeModeName(L.lastMode), eyeModeName(now),
                     brainSteps ? "table brain" : "host step", rdf(ew + 16u), rdf(ew + 20u), rdf(ew + 24u),
                     rdf(ew + 28u), live[0], live[1], live[2], live[3], src[0], src[1], src[2], src[3]);
        L.lastMode = now;
    }
}

inline void eyeAfterBrainInit(Slot& s) {
    if (s.looks)
        s.looks->created = false;
}
inline void eyeOnAttack(Slot& s) {
    if (s.looks && s.looks->onAttack && s.looks->root != 0 && s.looks->lastMode != kEyeDead)
        s.looks->want = kEyeAngry;
}
// The textures back to their own colours: they outlive the colossus.
inline void looksDrop(Slot& s) {
    if (!s.looks)
        return;
    static const float one[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    for (std::uint32_t o : s.looks->eyeObj)
        if (o != 0)
            ::texScaleClut(ps2ptr<std::uint8_t>(o), one);
    for (std::uint32_t o : s.looks->sigilList)
        ::manager::texScaleClutAlpha(ps2ptr<std::uint8_t>(o), 1.0f);
    s.looks.reset();
}

// At spawn: the group's weak-point textures (group.json "weak_textures", from the model's materials) for each point
// the mod has not named its own.
inline void weakTexturesFromGroup(Slot& s) {
    std::vector<std::vector<std::string>> pts;
    if (!::kernel::platform::modGroupWeakTextures(s.object, pts))
        return;
    for (std::size_t i = 0; i < pts.size(); ++i) {
        if (pts[i].empty())
            continue;
        if (static_cast<int>(i) >= s.points) {
            std::fprintf(stderr, "[looks] %d: %s's group names textures for point %d of %d; not used\n", s.handle,
                         s.object.c_str(), static_cast<int>(i) + 1, s.points);
            continue;
        }
        Looks& L = looksOf(s);
        if (L.sigilByMod[i])
            continue;
        L.sigilTex[i] = pts[i];
        for (std::uint32_t& o : L.sigilObj[i])
            o = 0;
        L.lastAlpha[i] = -1.0f;
        L.retry = 0;
        L.dirty = true;
        std::string joined;
        for (const std::string& n : pts[i])
            joined += (joined.empty() ? "" : ", ") + n;
        std::fprintf(stderr, "[looks] %d: point %d textures from the group: %s\n", s.handle, static_cast<int>(i) + 1,
                     joined.c_str());
    }
}

inline std::vector<std::string> splitNames(const std::string& t) {
    std::vector<std::string> v;
    std::size_t a = 0;
    while (a < t.size()) {
        const std::size_t e = t.find('\n', a);
        const std::string n = t.substr(a, e == std::string::npos ? std::string::npos : e - a);
        if (!n.empty())
            v.push_back(n);
        if (e == std::string::npos)
            break;
        a = e + 1;
    }
    return v;
}

// eye: num [mode (-1 keep, 0 off, 1 calm, 2 angry, 3 dead), opts given, calm rgba, angry rgba, off rgba, fade, hold,
// on_hit, on_attack, sight, sight distance, half-angle, near radius, seconds kept (each -1 for Valus's), dead rgba,
// dead fade, on_death, wake, follow handle (0 none)], str the eye's
// textures one a line. weak_texture: num [point], str its textures one a line. sees_player: out [seen, in view now,
// near now], the sight check turned on by the first call.
inline bool looksOp(Slot& s, ColossusCall& c) {
    if (c.op == "sees_player") {
        Looks& L = looksOf(s);
        if (!L.perceive) {
            L.perceive = true;
            if (L.percRec == 0) {
                L.retry = 0;
                L.dirty = true;
            }
        }
        double seen = 0, now = 0, nearNow = 0;
        if (L.percRec != 0 && s.obj != 0 && ::gamecore::CheckSCRCharaAIWorkPtr(ps2ptr<void>(s.obj)) != 0) {
            const ::gamecore::SCRDataCtrlWork* const w = ::gamecore::getSCRDataCtrlWork(ps2ptr<void>(s.obj));
            if (rd(static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(w->perceptionWork)) + 0x40u) ==
                L.percRec) {
                seen = w->playerInSight != 0 ? 1 : 0;
                now = w->perceptResult[0] != 0 ? 1 : 0;
                nearNow = w->perceptResult[4] != 0 ? 1 : 0;
            }
        }
        c.out.push_back(static_cast<float>(seen));
        c.out.push_back(static_cast<float>(now));
        c.out.push_back(static_cast<float>(nearNow));
        return true;
    }
    if (c.op == "eye_state") {
        if (s.looks && s.looks->follow != 0) {
            Slot* const lead = slotOf(s.looks->follow);
            if (lead == nullptr || lead == &s)
                return c.outStr = "", true;
            return looksOp(*lead, c);
        }
        if (!s.looks || s.looks->root == 0 || !s.looks->created || s.obj == 0) {
            c.outStr = "";
            return true;
        }
        const std::uint32_t ew = static_cast<std::uint32_t>(
            reinterpret_cast<std::uintptr_t>(::gamecore::getSCRDataCtrlWork(ps2ptr<void>(s.obj))->eyeWork));
        c.outStr = eyeStateName(eyeModeOf(*s.looks, rd(ew + 4u)));
        c.out.push_back(rdf(ew + 8u));
        for (std::uint32_t k = 0; k < 4; ++k)
            c.out.push_back(rdf(ew + 16u + k * 4u));
        return true;
    }
    Looks& L = looksOf(s);
    if (c.op == "weak_texture") {
        const int i = static_cast<int>(num(c, 0)) - 1;
        if (i < 0 || i >= s.points) {
            c.err = "point " + std::to_string(i + 1) + " is outside 1.." + std::to_string(s.points);
            return false;
        }
        const std::vector<std::string> names = splitNames(c.str);
        if (names.size() > static_cast<std::size_t>(kSigilTextures)) {
            c.err = "a point takes at most 4 textures";
            return false;
        }
        L.sigilTex[i] = names;
        L.sigilByMod[i] = true;
        for (std::uint32_t& o : L.sigilObj[i])
            o = 0;
        L.lastAlpha[i] = -1.0f;
        L.retry = 0;
        L.dirty = true;
        return true;
    }
    const int mode = static_cast<int>(num(c, 0, -1.0f));
    if (num(c, 1) != 0.0f) {
        const std::vector<std::string> names = splitNames(c.str);
        if (names.size() > static_cast<std::size_t>(kEyeTextures)) {
            c.err = "an eye takes at most 5 textures";
            return false;
        }
        if (!names.empty()) {
            L.eyeTex = names;
            L.eyeObj.assign(names.size(), 0u);
        }
        const int order[3] = {kEyeCalm, kEyeAngry, kEyeOff};
        for (int k = 0; k < 3; ++k)
            for (int j = 0; j < 4; ++j)
                L.col[order[k]][j] = num(c, static_cast<std::size_t>(2 + k * 4 + j));
        L.fade = num(c, 14, 0.5f);
        L.hold = num(c, 15, 5.0f);
        L.onHit = num(c, 16, 1.0f) != 0.0f;
        L.onAttack = num(c, 17, 1.0f) != 0.0f;
        L.sight = num(c, 18, 1.0f) != 0.0f;
        const int given[4] = {2, 3, 0, 6};  // distance, half-angle, near radius, seconds kept
        for (int k = 0; k < 4; ++k) {
            const float v = num(c, static_cast<std::size_t>(19 + k), -1.0f);
            L.perc[given[k]] = v >= 0.0f ? v : kValusPerception[given[k]];
        }
        for (int j = 0; j < 4; ++j)
            L.col[kEyeDead][j] = num(c, static_cast<std::size_t>(23 + j));
        L.deadFade = num(c, 27, 3.0f);
        L.onDeath = num(c, 28, 1.0f) != 0.0f;
        L.wake = num(c, 29, 3.0f);
        const int follow = static_cast<int>(num(c, 30));
        if (follow == s.handle || (follow != 0 && slotOf(follow) == nullptr)) {
            c.err = "opts.follow is another colossus's handle";
            return false;
        }
        if (follow != 0 && slotOf(follow)->looks && slotOf(follow)->looks->follow != 0) {
            c.err = "opts.follow names a colossus whose eye follows another";
            return false;
        }
        if (follow != L.follow) {
            L.follow = follow;
            L.followMode = -2;
            L.created = false;
        }
        L.retry = 0;
        L.dirty = true;
    }
    if (L.eyeTex.empty()) {
        c.err = "name the eye's texture first (opts.texture)";
        return false;
    }
    if (mode >= kEyeOff && mode <= kEyeDead)
        L.want = mode == kEyeOff && L.sight ? kEyeLost : mode;  // a forced off comes back on sight, as lost does
    return true;
}

}  // namespace mod_colossus
}  // namespace gamecore
