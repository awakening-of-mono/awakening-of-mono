struct TwoWayLink {
    intptr_t prev;  // [0]: points to previous node (or head)
    intptr_t next;  // [1]: points to next node (or null)
    intptr_t data;  // [2]: optional data/owner pointer (used by some lists)
};

// --- Script System (from initScriptSystem/execScript/Get* decompilation) ---
namespace ScriptSystem {
constexpr int MAX_PRIORITY_GROUPS = 16;    // 0-15 (from initScriptSystem loop)
constexpr int PRIORITY_BASE = cell::manager::execScriptGroup;  // GetScriptPriorityGroup: priority*4 + base
constexpr int MEMORY_INFO_MODE = 0x6ce0;   // getMemoryInfoMode
constexpr int SCRIPT_ARG_OFFSET = 0x24;    // setScriptObjArgument: work+0x24
// GetScriptClass: valid for object types 6-33 (0x06-0x21)
// GetScriptObjWorkSize = taskWorkSize + editWorkSize
}

// Collision resource: count at +0x30, data pointer at +0x34
// Attributes stored as uint64 values

// --- Memory Card Device Array ---
// Base at 0x6790, save data index at +0xd8

// Envelope type flags (from Is*Type functions)
namespace EnvelopeFlags {
constexpr uint32_t FOG_TYPE = 0x800;             // bit 11 at +0x40 (IsEnvelopeFogType)
constexpr uint32_t GAME_LIGHT_TYPE = 0x20000;    // bit 17 at +0x2c (IsEnvelopeGameLightType)
constexpr uint32_t GLOBAL_LIGHT_TYPE = 0x20000;  // bit 17 at +0x110 (IsEnvelopeGlobalLightType)
}

// Particle system constants
namespace ParticleConstants {
constexpr int ELEMENT_SIZE = 0x10;   // 16 bytes per particle element (ptclmanGet)
constexpr int DISPLAY_ENTRY = 0x30;  // 48 bytes per display list entry
}

// Shadow work size (from shadowGetWorkSize): fixed 0x53 bytes
constexpr int SHADOW_WORK_SIZE = 0x53;

// Character class control offsets (from ChangeCharacterObj* decompilation)
namespace CharacterControl {
constexpr int CONTROL_TARGET = 0x940;     // ChangeCharacterObjControlTarget
constexpr int CONTROLLED_TARGET = 0x950;  // ChangeCharacterObjControlledTarget
}

// Object manager work size accumulators
namespace ObjectManagerWork {
constexpr int BOSS_COLLISION = 0x2538;   // AddObjectManagerCollisionWorkSizeBoss
constexpr int STAGE_COLLISION = 0x2540;  // AddObjectManagerCollisionWorkSizeStage
constexpr int SEAMLESS_WORK = 0x2550;    // AddObjectManagerSeamlessWorkSize
constexpr int SHEET_WORK = 0x2554;       // AddObjectManagerSheetWorkSize
constexpr int GAME_OBJECT = 0x255c;      // AddObjectManagerGameObjectSize
}

// Asset loading binary size tracking (from loadCd*File / unloadCd*File):
//   These track total loaded bytes per asset type for memory budget monitoring.
namespace AssetSizeTracking {
constexpr int MOTION_LOADED = 0x2530;  // loadCdMotionFile: iRam00002530 += size
constexpr int NMO_LOADED = 0x2544;     // loadCdNmoFile: iRam00002544 += size
constexpr int NTO_LOADED = 0x254c;     // loadCdNtoFile: iRam0000254c += size
}

constexpr int ANIM_BONE_WORK_SIZE = 0x108;  // per-bone animation work

// Pad control flag at 0x6b1c (GetPadControlFlag)
constexpr int PAD_CONTROL_FLAG = 0x6b1c;

// --- Object creation sizes (from Create* decompilations) ---
namespace ObjectCreation {
// CreateLayoutObj: _isysCreateObj(group, type=10, baseSize=0x1e0, workSize, ...)
constexpr int LAYOUT_OBJ_TYPE = 10;     // object type byte
constexpr int LAYOUT_OBJ_BASE = 0x1e0;  // 480 bytes base (before work data)

// CreateMeshObj: _isysCreateObj(group, type=0x23, size=0x90, ...)
constexpr int MESH_OBJ_TYPE = 0x23;  // '#' type byte
constexpr int MESH_OBJ_SIZE = 0x90;  // 144 bytes

constexpr float STRETCH_RATIO_SCALE = 0.00024414063f;  // 1/4096

// Motion entry stride = variable, resolved via parent block
// Motion root shift info at section[sectionIdx].data (offset +0x08 in section entry, 0x0c stride)
}

// --- Judge Volume System (from CheckPositionInsideOfJudgeVolumeInfo) ---
// Used for trigger zones, damage regions, and environmental effects.
namespace JudgeVolume {
constexpr int TYPE_ELLIPTICAL_CYL = 0;  // elliptical cylinder (+ sphere pre-check)
constexpr int TYPE_ELLIPTICAL_SPH = 1;  // elliptical sphere (+ sphere pre-check)
constexpr int TYPE_CUBE = 2;            // axis-aligned box

}

// --- Collision Class (from CheckCollisionColClass) ---
// Used for collision volume overlap tests.
namespace CollisionClass {
constexpr int DATA_OFFSET = 0x10;   // collision matrix data
constexpr int SIZE_OFFSET = 0x20;   // volume size parameters
constexpr int EXTRA_OFFSET = 0x30;  // extra parameters
constexpr int FLAGS_OFFSET = 0x40;  // type flags: bit 0 = sphere, bit 1 = cube
constexpr int RESULT = 0x70;        // float: overlap ratio result (>= 0 = hit)
}

extern float GetRateInOutEllipticalSphereVolumeWithInverseMatrix(const float* invMatrix, const float* point,
                                                                 const float* innerRadii, const float* outerRadii);
extern float GetRateInOutCubeVolumeWithInverseMatrix(const float* invMatrix, const float* point,
                                                     const float* innerRadii, const float* outerRadii);

namespace CameraOffsets {
constexpr int VIEW_MATRIX_BASE = 0x1e0;  // 4 vec4 = view matrix (camera context)
constexpr int PROJ_MATRIX_BASE = 0x520;  // 4 vec4 = projection matrix
}

constexpr int DEFAULT_GEOMETRY_POINTER = 0x7080;  // global address of null geometry

// --- Core class resolution functions ---
// These are the most fundamental MANAGER functions — they resolve object type
// bytes to class data pointers for the polymorphic object system.

// --- Ported functions ---

// ==========================================
// Collision Database & Volume Check Functions
// ==========================================

// Forward declaration for internal helper

#include "../util/two_way_link_ops.h"                         // two-way linked-list ops
#include "../effects/wind_emitter_dynamic_cast.h"                 // object type/class resolution + dynamic casts
#include "../math/plane_line_ops.h"                    // plane equation / LW-vector math
#include "clip_collision_db_double_side.h"                   // collision-volume & clip/edge finders
#include "../audio/change_volume_direct.h"                         // ADPCM / SE / volume
#include "envelope_type_checks.h"  // small accessors, RNG, create/setters
