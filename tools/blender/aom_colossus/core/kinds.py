"""What the add-on offers, as the importer (tools/import_gltf.py) reads it. No bpy here: tested without Blender.

KINDS, MAX_WEAK, SLOT_NAMES and MOTION_OPTIONS mirror import_gltf.KINDS / MAX_WEAK / SLOT_INFO / MOTION_OPTIONS;
tools/check_blender_addon.py fails when they drift.
"""
import json

# Surface kind -> (what the game is told, climbable unless aom_climb says otherwise)
KINDS = {
    "skin": ("Material SKIN", True),
    "fur": ("Material FUR", True),
    "armor": ("Material STONE, the colossi's armour plates", False),
    "stone": ("Material STONE", False),
    "rock": ("Material ROCK", False),
    "metal": ("Material METAL", False),
    "wood": ("Material WOOD", False),
    "bone": ("Material BONE", False),
    "eye": ("Material SKIN, drawn with the character's eye surface", False),
    "sigil": ("Material SKIN, drawn as the colossi's weak-point sigils (glowing; an overlay is its second glow)", False),
    "push_wall": ("A push wall: a wall only for a falling player (ACTION 25 ACT_FALL_WALL, as the colossi's *_wall_col)", False),
    "fly_wall": ("A push wall for a falling, tripping or blown-off player (ACTION 26 ACT_FLY_WALL)", False),
}
MAX_WEAK = 12

# The material custom properties the importer reads (glTF material extras).
P_SURFACE, P_CLIMB, P_WEAK = "aom_surface", "aom_climb", "aom_weak_point"
P_OVERLAY, P_GAME_TEX, P_GAME_OVERLAY, P_DEATH = "aom_overlay", "aom_game_texture", "aom_game_overlay", "aom_death_mask"
P_WEAK_TEX = "aom_weak_texture"
P_ACTION, P_ETC, P_CAM_OPT, P_DP, P_ATTRIBUTE = "aom_action", "aom_etc", "aom_cam_opt", "aom_dp", "aom_attribute"
MATERIAL_PROPS = (P_SURFACE, P_CLIMB, P_WEAK, P_OVERLAY, P_GAME_TEX, P_GAME_OVERLAY, P_DEATH, P_WEAK_TEX, P_ACTION,
                  P_ETC, P_CAM_OPT, P_DP, P_ATTRIBUTE)

# The advanced attribute fields a colossus's collision uses (tools/census_collision_attributes.py's
# census of every retail collision file): value -> (the game's name, what it does). Only the values found on the
# colossi; any other value is set by number (the importer takes 0..31) or with a whole attribute word.
ACTIONS = {
    0: ("ACT_NOTHING", "nothing special"),
    6: ("ACT_EDGE_NO_HANG", "an edge the player does not hang from"),
    9: ("ACT_THRU_BY_ROLLING", "passed through by a roll"),
    13: ("ACT_JUMP_WALL", "a wall jumped from"),
    15: ("ACT_BIRD_MOVE", "on Dirge's body (what it does there was not traced)"),
    17: ("ACT_EDGE_JUMP", "an edge the player jumps from"),
    21: ("ACT_ABSOLUTE_SLIP", "always slides the player off"),
    22: ("ACT_ABSOLUTE_SLIP2", "always slides the player off (the commonest slope slip)"),
    25: ("ACT_FALL_WALL", "push wall"),
    26: ("ACT_FLY_WALL", "push wall (flying)"),
    28: ("ACT_HORSE_ABSOLUTE_SLIP", "slides the horse off (Basaran's, Dirge's, Phalanx's bodies)"),
    29: ("ACT_DOUBLEHAND_EDGE", "an edge held with both hands"),
}
ETCS = {
    0: ("ETC_NOTHING", "nothing special"),
    5: ("ETC_CAMERA_ONLY_STOP", "stops the camera only"),
    7: ("ETC_ARROW_THROUGH", "arrows pass through"),
    9: ("ETC_EDGEPOINT_ONLY_COL", "collides only for edge points"),
    14: ("ETC_PLAYER_ATTACK_FAIL2", "the sword bounces off (armour, stone)"),
    20: ("ETC_DANGER_FLOOR", "danger floor"),
    27: ("ETC_TRIG_1", "trigger 1"), 28: ("ETC_TRIG_2", "trigger 2"), 29: ("ETC_TRIG_3", "trigger 3"),
    30: ("ETC_TRIG_4", "trigger 4"), 31: ("ETC_TRIG_5", "trigger 5"),
}
CAM_OPTS = {0: ("NOTHING", "nothing special"), 1: ("RAY_THROUGH", "the camera's ray passes through"),
            4: ("NO_EDGE_CAM_UP", "no edge camera rise")}

# The template every imported colossus replaces: Dormin's giant form (NICO.DAT group 136, game object DORMIN_P).
TEMPLATE_GROUP, TEMPLATE_OBJECT = 136, "DORMIN_P"
TEMPLATE_FILES = {"skb": "skel/dormin_A.skb", "nmo": "nmo/dormin_A.nmo", "clb": "col/dormin_A_coli.clb",
                  "anim": "anim/dormin_A_{name}.anb"}
TEMPLATE_TOKEN = "DORMIN"

# Dormin's 15 motion slots, in record order. What each is for, who plays it and how it runs (loop, additive, played
# by the host itself) is the importer's slot table, SLOT_INFO in tools/import_gltf.py, read at run time from
# `import_gltf.py --slots` (load_slot_table); tools/check_blender_addon.py fails when these names drift from it.
SLOT_NAMES = ("stand", "turn_r", "turn_l", "back", "walk", "atk", "jump", "whistle", "squat_whistle", "squat_start",
              "squat_loop", "squat_end", "add_common_reaction", "add_magic_reaction", "add_tentacle")
SLOT_KEYS = ("loop", "additive", "host", "plays")

# A motion's options, as the importer reads them (import_gltf.MOTION_OPTIONS): the action's custom properties
# aom_<option>, exported as the glTF animation's extras; the map's "motion_options" wins over them.
MOTION_OPTIONS = ("loop", "ik", "blend_in", "blend_out", "rate", "like", "look")
ACTION_PROPS = tuple("aom_" + o for o in MOTION_OPTIONS)

SLOT_TABLE = {}  # slot -> dict(loop, additive, host, plays), once load_slot_table has read it


def parse_slot_table(text):
    """The slot table from `import_gltf.py --slots` output. Raises ValueError when it is not the 15 slots."""
    t = json.loads(text[text.index("{"):])
    if sorted(t) != sorted(SLOT_NAMES) or any(not all(k in v for k in SLOT_KEYS) for v in t.values()):
        raise ValueError("the importer's slot table is not the add-on's 15 slots: %s" % ", ".join(sorted(t)))
    return {k: {f: t[k][f] for f in SLOT_KEYS} for k in SLOT_NAMES}


def load_slot_table(run_cmd):
    """Reads the slot table by running the importer (run_cmd() -> (exit code, output)) once a session. -> the table,
    or {} with the reason in SLOT_TABLE_ERROR."""
    global SLOT_TABLE_ERROR
    if not SLOT_TABLE:
        try:
            rc, out = run_cmd()
            if rc != 0:
                raise ValueError(out.strip()[-200:] or "exit %d" % rc)
            SLOT_TABLE.update(parse_slot_table(out))
            SLOT_TABLE_ERROR = ""
        except (ValueError, OSError) as e:
            SLOT_TABLE_ERROR = str(e)
    return SLOT_TABLE


SLOT_TABLE_ERROR = ""


def slot_flags(info):
    """A slot's flags as a short line: loops or once, additive, played by the host."""
    return ", ".join(["loops" if info["loop"] else "once"] + (["additive (an absolute pose near rest)"] if
                                                               info["additive"] else []) +
                     (["the host plays it by name: fill it"] if info["host"] else []))

# What a node of Dormin's skeleton is used for, by name (the rig's notes). Node numbers come from the player's own
# skeleton when the rig is built; nothing else of it is written here.
NODE_NOTES = {
    "Bone_KOSI": "node 0, the root: the hips; map a joint to it",
    "Bone_HARA": "the belly (trunk)",
    "Bone_MUNE": "the chest (trunk); weak-point group in fox_import",
    "Bone_KUBI": "the neck (trunk)",
    "Bone_KAO": "the head",
    "Bone_JOWA_L": "front left upper leg (an IK upper joint)",
    "Bone_UDE_L": "front left lower leg (an IK knee)",
    "Bone_HAND_A_L": "front left foot (an IK foot)",
    "Bone_HAND_B_L": "front left tip: a foot the body stands on (feet)",
    "Bone_JOWA_R": "front right upper leg (an IK upper joint)",
    "Bone_UDE_R": "front right lower leg (an IK knee)",
    "Bone_HAND_A_R": "front right foot (an IK foot)",
    "Bone_HAND_B_R": "front right tip: a foot the body stands on (feet)",
    "Bone_MOMO_L": "hind left thigh (an IK upper joint)",
    "Bone_SUNE_L": "hind left shin (an IK knee)",
    "Bone_TOE_L": "hind left foot (an IK foot)",
    "Bone_TUMASAKI_L": "hind left tip: a foot the body stands on (feet)",
    "Bone_MOMO_R": "hind right thigh (an IK upper joint)",
    "Bone_SUNE_R": "hind right shin (an IK knee)",
    "Bone_TOE_R": "hind right foot (an IK foot)",
    "Bone_TUMASAKI_R": "hind right tip: a foot the body stands on (feet)",
}
NODE_PREFIX_NOTES = (("Bone_OP_", "a tentacle (Dormin's); free for a tail (dip_fox's tail)"),
                     ("Bone_YUBI_", "a finger (Dormin's); free"))


def node_note(name):
    if name in NODE_NOTES:
        return NODE_NOTES[name]
    for pre, note in NODE_PREFIX_NOTES:
        if name.startswith(pre):
            return note
    return "free: no known use"
