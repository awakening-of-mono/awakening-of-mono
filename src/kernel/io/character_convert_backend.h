#pragma once
// Host character converter (PC upgrade, player_character): builds a playable character's overlay
// folder (overlay.txt + group blobs, nico_overlay_backend.h's format) from the disc's own assets.
// The output is byte-identical to that of the Python converter this is a port of.
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace kernel {
namespace character {

struct BoneMapDirect {
    const char* name;
    int girlIndex;
    int playerIndex;
};
struct BoneMapTarget {
    const char* name;
    double weight;
};
struct BoneMapCollapse {
    const char* name;
    int girlIndex;
    int first, count;  // into the target table
};
struct BoneMapData {
    const char* md5;
    const BoneMapDirect* direct;
    size_t directCount;
    const BoneMapCollapse* collapse;
    size_t collapseCount;
    const BoneMapTarget* targets;
    const int* head;
    size_t headCount;
    const char* const* hairBones;
    size_t hairCount;
    BoneMapDirect hairTarget;
};

struct SkirtParams {
    int rows = 25, cols = 10;
    double k = 0.2, grav = 1.0, damp = 0.15, stiff = 1.2, wind = 0.3, flare = 1.3, thigh = 0.9;
    double rise = 0.025, inset = 0.9;  // the pinned top ring, moved up and in under the top's hem
    // the collider capsules in her unscaled units (times the stature scale in the grid's name), the carry
    double legThigh = 0.12, legShin = 0.095, legHip = 0.10, legKnee = 0.06, carryXZ = 0.8, carryY = 0.95;
    double cone = 35.0;  // degrees a node may swing off its strand's rest direction; 0: no limit
};

// What the converter reads and rewrites: the source character's group, sub-file paths and names,
// and the player, altar and accessory groups. Defaults: the ending's Mono (GIRL_GLOW without its glow
// shell, on GIRL_A's skeleton) onto Wander, retail PAL: the tool's `--source ending`.
struct Recipe {
    std::string name = "mono";
    std::string build = "RETAIL PAL SCES_533.26";
    int sourceGroup = 2;  // skeletons, the skirt .cls container, the GIRL_A hair colour reference
    int meshGroup = 5;    // meshes, head cloth and texsegs
    std::string srcSkb = "skel/girl_A.skb", srcHeadSkb = "skel/girl_A_head.skb", srcHairSkb = "skel/girl_A_hair.skb";
    std::string srcNmo = "nmo/girl_A_glow.nmo", srcHeadNmo = "nmo/girl_A_head_glow.nmo",
                srcHairNmo = "nmo/girl_A_hair_glow.nmo";
    std::string srcHeadCls = "cloth/girl_A_head_glow.cls";
    std::string skirtClsDonor = "cloth/girl_A_head.cls";
    std::string srcTexseg = "texseg_girl_A_glow", srcHeadTexseg = "texseg_girl_A_head_glow";
    std::string refNmo = "nmo/girl_A.nmo", refHeadNmo = "nmo/girl_A_head.nmo", refHairNmo = "nmo/girl_A_hair.nmo";
    bool matchHairColours = false;  // --hair-colour altar: match_hair_colours against the ref NMOs
    int hairPoseGroup = 94;
    std::string hairPoseAnb = "anim/girl_A_hair_demo_end08_cut017.anb";
    int hairPoseFrame = 33;
    std::string hairPoseBodyAnb = "anim/girl_A_demo_end08_cut017.anb";  // level_head; empty: none
    std::string hairLevelAnb = "anim/player_A_stand.anb";               // skelGroup, frame 0: HAIR_LEVEL_POSE
    double sceneScale = 0.8;   // --height scene (SCENE_SCALE); 0: Wander's stature
    bool shoulderCap = false;  // --shoulder wander
    bool clavicle = false;     // --clavicle wander
    int skelGroup = 99;
    int bodyGroups[5] = {100, 104, 105, 106, 107};
    int headGroups[5] = {101, 108, 109, 110, 111};
    std::string skirtTexture = "mono_wear_skirt";
    bool skirtBones = true;  // --skirt bones: the ending's SKIRT bones appended; false: --skirt cloth
    bool hairBones = true;   // --hair bones: the locks on their own appended bones in the body; false: --hair hang
    SkirtParams skirt;
    int altarTex = 114;
    int altarGroups[2] = {2, 15};
    int girlBGroups[2] = {1, 2};
    // character_voice_backend.h: tex group 0's com_v.bd patched, every language; empty: Wander's voice
    std::filesystem::path voicePatch;
    BoneMapData boneMap{};
};

Recipe monoRecipe();

// Bytes [off, off+n) of the disc's NICO.DAT span; returns the count read.
using ReadFn = std::function<size_t(uint64_t, void*, size_t)>;
using LogFn = std::function<void(const std::string&)>;

// Writes the folder's files into `out` (created), overlay.txt last. Empty on success, else why not.
std::string convert(const Recipe& recipe, const ReadFn& read, const std::filesystem::path& out, const LogFn& log);

// The cache stamp: converter version, bone-map md5 and the voice patch's target CRC. A folder whose
// .converter differs is rebuilt.
std::string stamp(const Recipe& recipe);

// skins, rider_look = corrupted | clean: Wander's LV16 (corrupted, from the ending's group 5) or LV0 (clean) body, head
// and mantle in every level's player groups, into `out` (overlay.txt last). Empty on success, else why not.
std::string convertRiderLook(const std::string& look, const ReadFn& read, const std::filesystem::path& out,
                             const LogFn& log);
std::string riderLookStamp(const std::string& look);

// The same look for the converted character `name`, from its folder (no disc read): its body and head level groups
// with its LV0 or LV16 payloads, and for corrupted a cloak_dress.bin of the LV16 dresses.
std::string convertCharacterLook(const std::string& look, const std::string& name,
                                 const std::filesystem::path& characterDir, const std::filesystem::path& out,
                                 const LogFn& log);
// The look's stamp: a look built from another build of the character (its .converter) is stale.
std::string characterLookStamp(const std::string& look, const std::string& name, const std::string& characterStamp);

// The parents and local offsets of the disc's player skeleton: its bones, then its option nodes.
struct PlayerJoints {
    struct Joint {
        int32_t parent;
        float offset[3];
    };
    std::vector<Joint> bones, options;
};
// Empty on success, else why not.
std::string readPlayerJoints(const ReadFn& read, PlayerJoints& out);

// Co-op pair of two characters: P2's one-stage pack (stage 5) beside P1's character. p1Dir / p2Dir: a converted
// character's folder, or empty for the disc's Wander. Empty on success, else why not.
std::string convertCoopPack(const ReadFn& read, const std::filesystem::path& p1Dir, const std::filesystem::path& p2Dir,
                            const std::filesystem::path& out);

// skins, co-op pair of two characters: P2's pack in two stages beside P1's character. The player pack (stage 5)
// creates P2 and the sword case; the parts pack (stage 28) creates the mantle, head and body of the groups `parts`
// (mantle, head, body), each from `p2LookDir` when it holds the group. p1Dir / p2Dir: a converted character's
// folder, or empty for the disc's Wander. An empty out path is not written. Empty on success, else why not.
std::string convertCoopSplitPacks(const ReadFn& read, const std::filesystem::path& p1Dir,
                                  const std::filesystem::path& p2Dir, const std::filesystem::path& p2LookDir,
                                  const int parts[3], const std::filesystem::path& playerOut,
                                  const std::filesystem::path& partsOut);

}  // namespace character
}  // namespace kernel
