#pragma once
// Split-screen co-op content (PC upgrade, setting coop): the extra colossus weak points, as data.
// One row per extra sigil; coopSigilsExtend (coop_sigils_backend.h) reads this table and nothing else, so a
// colossus gains sigils by adding rows here.
//
//   boss    the BossStatus_<boss> export of the colossus (warp_boss_backend.h's bossNames() codes)
//   group   the node (bone) the sigil rides: node i's matrix is layout class +0x15C + 0x40 i, the frame collision
//           group i is stored in
//   offset  the sigil centre in that node's frame (AOM_COOP_SIGIL_DUMP + AOM_COOP_SIGIL_TRIS=1 print every triangle
//           in the frame of its nearest node)
//   radius  every collision triangle of the colossus whose centre lies this close becomes the sigil
//   life    the sigil's share of the colossus's life bar, as a fraction of the life of its first weak point
//   stabs   the stabs it takes, as a fraction of its template's (a strike takes a fixed share of a point's life,
//           its record's strike weights, so without this every sigil costs the same stabs whatever its life)
//   vital   true: the life is added to the colossus's pool, so the kill needs this sigil too;
//           false: an optional sigil whose stabs drain the existing pool
//   glow    strength of the always-on weak-point glow (0: only the sword's light and proximity glow show it)

namespace gamecore {

struct CoopSigilDef {
    const char* boss;
    int group;
    float offset[3];
    float radius;
    float life;
    float stabs;
    bool vital;
    float glow;
};

inline constexpr CoopSigilDef kCoopSigils[] = {
    // I Valus: the waist fur under the belt at the back, the first fur above the calf; the shoulder fur of node 13
    // where a player climbing from the back to the head holds on.
    {"MINOTOUR", 0, {0.10f, -1.25f, -0.75f}, 1.2f, 0.5f, 0.5f, true, 0.8f},
    {"MINOTOUR", 13, {0.40f, -1.85f, -0.47f}, 1.0f, 0.5f, 0.5f, true, 0.8f},
    // II Quadratus: the fur on top of the back (node 11), where a player who lands on it holds.
    {"MAMMOTH", 11, {1.41f, 3.74f, 4.47f}, 1.2f, 2.0f, 2.0f, true, 0.8f},
    // III Gaius: the fur of node 15 where a player who lands on it holds (moved from the patch the proposal named).
    {"KNIGHT", 15, {-0.71f, -0.29f, 0.13f}, 1.0f, 2.0f, 2.0f, true, 0.8f},
    // IV Phaedra: the neck fur of node 0 and the fur of node 3.
    {"KIRIN", 0, {-0.19f, 1.08f, -0.27f}, 1.2f, 0.5f, 0.5f, true, 0.8f},
    {"KIRIN", 3, {0.00f, -0.03f, 0.68f}, 1.2f, 0.5f, 0.5f, true, 0.8f},
    // VI Barba: the fur of node 13 (the mirror of the proposal's node 19, where placing a player crashed the run).
    {"MINOTOUR_B", 13, {-2.30f, 0.22f, -0.83f}, 1.2f, 2.0f, 2.0f, true, 0.8f},
    // VII Hydrus: the back fur of node 11 a player holds; one sigil (no player reached the second patch).
    {"EEL", 11, {1.10f, 1.05f, -1.18f}, 2.0f, 1.0f, 1.0f, true, 0.8f},
    // IX Basaran: the fur low on the body at nodes 10 and 0, where players hold.
    {"TORTOISE", 10, {3.60f, -5.60f, 1.40f}, 1.2f, 0.5f, 0.5f, true, 0.8f},
    {"TORTOISE", 0, {-2.00f, -4.35f, 0.40f}, 1.2f, 0.5f, 0.5f, true, 0.8f},
    // X Dirge: the back fur of node 7 a player holds, 14 along the body from the node.
    {"NARGA", 7, {2.26f, 0.65f, -14.20f}, 1.5f, 2.0f, 2.0f, true, 0.8f},
    // XII Pelagia: the fur of node 8; one sigil (no player reached the second patch).
    {"POSEIDON", 8, {-2.07f, -4.04f, 0.47f}, 1.2f, 1.0f, 1.0f, true, 0.8f},
    // XV Argus: the fur of node 19. Its two sigils differ (220 at 0.16, 40 at 0.52 a stab): life and stabs are the
    // sum of both, as fractions of the first.
    {"MINOTOUR_C", 19, {2.15f, -0.23f, -0.62f}, 1.2f, 1.18f, 1.31f, true, 0.8f},
    // XVI Malus: the fur of nodes 13 and 19.
    {"EVIS", 13, {-0.58f, -0.02f, 1.27f}, 1.2f, 0.5f, 0.5f, true, 0.8f},
    {"EVIS", 19, {0.19f, 0.29f, 0.10f}, 0.9f, 0.5f, 0.5f, true, 0.8f},
};

}  // namespace gamecore
