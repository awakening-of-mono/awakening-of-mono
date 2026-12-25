# The interviews

Between 2004 and 2009 the people who made the game explained how it works in magazine and web interviews. This page
takes the technical claims from those interviews and sets each one against the game's own code, as the port has
rebuilt it from the PAL release.

The interviews are read in the translations gathered on the [Team Ico Wiki][wiki]. Each claim below is a one-line
summary in our own words, with who said it, where and when, and a link to the archived original when the wiki gives
one. Story, art direction and plans are left out: the code cannot speak to them.

| Verdict | Meaning |
|---|---|
| <span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span> | The code, or the game's data, does what was said. |
| <span class="aom-tag aom-tag--flag aom-tag--optional">Refined</span> | True, with a detail or a limit the code adds. |
| <span class="aom-tag aom-tag--flag aom-tag--deprecated">Contradicted</span> | The code does something else. None of the claims checked here is. |
| <span class="aom-tag aom-tag--flag aom-tag--experimental">Not settled</span> | The code read for this page cannot decide it. No whole claim here is; two leave a part open and say so. |

## The world

**Fumito Ueda** said the field is made of just under fifty squares of 600 by 600 metres, not all of them open to
the player ([PlayStation Club, November 2005][psc]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
The world is a grid of 10 by 10 squares, `A0` to `J9`. `YattsukeGetSeamlessAreaCenter`
<a class="aom-src" href="aom-src:src/gamecore/stage/area_preload_and_connect_points.h#YattsukeGetSeamlessAreaCenter" title="The source on GitHub" aria-label="Source"></a>
puts their centres 600 units apart, and `GetStageContext` names the square a position is in. In the PAL `NICO.DAT`,
46 squares hold terrain, each as 16 stage chunks (`STAGE_<square>_<n>`); 20 more carry only small placeholder
chunks, and 34 have none. The code does not say how long a unit is. See [Stages](stages.md).

**Ueda** said the stages join without a loading screen, and that this and the deformation collision were the two
things the team worked on from the first day to the last ([PlayStation Club, November 2005][psc]; in EDGE,
December 2004, he had promised a ride between colossi with no stop for the disc).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
`stageSegmentStreamTask`
<a class="aom-src" href="aom-src:src/gamecore/stage/segment_stream_task.h#stageSegmentStreamTask" title="The source on GitHub" aria-label="Source"></a>
rebuilds the list of areas around the camera each tick and loads or drops the stages that joined or left it. The
sheet servicer that reads the disc runs beside the game instead of stopping it. See
[Streaming around the camera](stages.md#streaming-around-the-camera).

The CG World feature (December 2005) said the field's collision models carry flags, for events and for the camera
among them, and that low-detail models stand in for the distant view.

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
Every collision triangle has a 64-bit attribute ([What can be held](climbing.md#what-can-be-held)), and the camera
reads it: `doit_camera_place_status`
<a class="aom-src" href="aom-src:src/gamecore/camera/camera_place_status.h#doit_camera_place_status" title="The source on GitHub" aria-label="Source"></a>
keeps the surface under the camera's target and the camera region it is in, and camera modes switch on their
attributes (`get_cam_region_col_attr_camera_place_status`, `get_on_boss_camera_col_attr_camera_place_status`). The
same word marks a colossus's damage parts, weak points and triggers. On the disc, distant-model sets
(`SLOWMODEL_<square>`) are kept apart from the squares' own chunks.

**Ueda** explained the lack of dusk and night by the Forbidden Land being a place where time does not move
([PlayStation Club, November 2005][psc]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
The light is one record per area, handed to `setLightParam` when the camera crosses into another area, and in the
PAL game all 100 records hold the same light ([Fog and light](fog-and-light.md)). Fog volumes and their
screen-effect records change the look by place. Nothing on that path reads a clock.

## Fog, light and glow

**Ueda** said the airy look comes mostly from fog used with care, with distant things painted into a set density
([PlayStation Club, November 2005][psc]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
Each area has a fog record, and fog volumes blend over it by how deep the camera is inside them. `foginterp` eases
the drawn fog toward that target, and the picture is cleared to the fog colour before the sky
dome and the land are drawn. See [Fog volumes](fog-and-light.md#fog-volumes).

**Takuya Seki** described the bright, overflowing light as a fake: boxes set over the map choose an effect, and the
picture is shrunk to 64 by 64, mixed with the previous frame at each box's ratio and spread back over the screen as a
glow ([Game Watch, 7 December 2005][gw]).

<span class="aom-tag aom-tag--flag aom-tag--optional">Refined</span>
The places are the fog volumes, spheres as well as boxes. Each carries a screen-effect record that `fsEffectApply`
<a class="aom-src" href="aom-src:src/manager/effects/fs_effect_apply.cpp#fsEffectApply" title="The source on GitHub" aria-label="Source"></a>
copies into the glow's settings: on or off, how much of the last frame to keep, a glow level and a colour.
`solarFlareBloomLadder`
<a class="aom-src" href="aom-src:src/manager/render/graph_frame.h#solarFlareBloomLadder" title="The source on GitHub" aria-label="Source"></a>
then shrinks not the picture itself but a mask of it: white where nothing nearer than a set depth (`solarFlarePanelZ`)
was drawn, the code's side of the depth mask the article describes. The mask goes down three times with bilinear
filtering (256, 128, 64), is mixed with the 64 by 64 image kept from the last frame, blurred with twelve offset copies,
and scaled back up over the picture in the glow's colour. The settings never jump: each moves a twelfth of the remaining way per frame, which with the
kept frame gives the slow settling the article noticed.

In Digital Media World (April 2006) **Ueda** named motion blur among the engine's new techniques.

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
`cameraBlur`, `feedbackBlur` and `screenBlur` are in the game's frame code (`graph_frame.h`), and the same
screen-effect records turn them on and set their strength and shutter speed by place (`getMBlur`,
`getCameraBlurSw`, `getBlurShutterSpeed`).

## The colossi

**Ueda** called "deformation collision", which lets Wander ride a colossus while it moves, the key technology of the
action ([Famitsu, 10 September 2004][fam]; [PlayStation Club, November 2005][psc]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
A colossus's collision triangles have no fixed corners: each corner is placed from the skeleton's node matrices and
the vertex groups it depends on, and `ClipCollisionDB`
<a class="aom-src" href="aom-src:src/manager/collision/clip_collision_db.h#ClipCollisionDB" title="The source on GitHub" aria-label="Source"></a>
rebuilds a triangle's plane from them when a test reaches it. The point a character stands on is kept as a
geometry pointer (`GeometryPointer`: in one of its forms an object, a node and two coordinates across the surface),
so it is found again wherever the body has moved.

**Ueda** said fur is the surest thing to hold on a colossus, and that its other surfaces may be slick or give nothing
to hold (EDGE, December 2004).

<span class="aom-tag aom-tag--flag aom-tag--optional">Refined</span>
What can be held is set by the collision attribute, not by a fur flag: each climbable patch of a colossus is an
attribute with its grip bits set and a part number of its own. How fast grip drains comes from the motion being
played, not from the surface ([The grip gauge](climbing.md#the-grip-gauge)). Stone is slippery in one precise way:
on a top steeper than 22.5 degrees it throws Wander off
([The limits a climber meets](climbing.md#the-limits-a-climber-meets)).

**Ueda** said the stamina gauge was settled from the start, because it makes holding on while a colossus tries to
throw Wander off tense ([Dengeki PlayStation, 28 October 2005][den]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
Grip is one gauge with a maximum. Scripts can take grip away directly (`SCRFuncSetGripDamage`,
`player_SetGripDamage`), on top of the drain of the hold's own motion, and at 0 the player's script is told to let
go (`SCRPlayerJump`). See [The grip gauge](climbing.md#the-grip-gauge).

**Kenji Kaido** said R1 is the button that clings to a colossus ([Famitsu, 10 September 2004][fam]).

<span class="aom-tag aom-tag--flag aom-tag--optional">Refined</span>
The C++ code only keeps a grip-hold flag (`nico_playeGripholdOn`, `nico_playeGripholdOff`); which button sets it is
in the game's script data. In the port's test runs, holding R1 grips a colossus's fur.

**Ueda** said a weak point lights up when Wander comes close to it with the sword, even without raising its light
([Dengeki PlayStation, 28 October 2005][den]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
The sword's own loop, `nico_swordstart`
<a class="aom-src" href="aom-src:src/gamecore/player/sword_start.h#nico_swordstart" title="The source on GitHub" aria-label="Source"></a>,
calls `updateWeakpointEffectDisplay` every tick while a colossus is present, whether or not the light is raised. It
tests the weak-point triangles by distance (`checkBossWeakPointHit`), between 3 and 5 units from the sword
(`swordGlowDistMin`, `swordGlowDistMax`). See [Weak points and damage](colossus.md#weak-points-and-damage).

The CG World feature (December 2005) and **Ueda** in Digital Media World (April 2006) said the fur is layers of
polygons stacked over the body by a LightWave plug-in, more transparent layer by layer.

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
No code builds the layers while the game runs: they are surfaces of the colossus's model, drawn and bent with its
other skinned surfaces. The grass round the shrine is made the same way, four stacked layers each with a texture of
its own.

**Ueda** said about twenty colossi of many shapes existed at that point (EDGE, December 2004).

<span class="aom-tag aom-tag--flag aom-tag--optional">Refined</span>
The PAL game's boss table (`SH_BossStatusDEFAULT`) has 16 rows, one per colossus fought. The code alone does not
show what became of the others.

## Wander

**Ueda** said a fall hurts Wander according to its height, and that the harm shows in how he lands (EDGE,
December 2004).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
The drop is measured from the top of the fall (`GetCharaRootDynamics` keeps it as `fallDownDamage`),
`nico_SendPlayerFallDownDamageMail`
<a class="aom-src" href="aom-src:src/gamecore/script/nico_mail_and_sprite_anim.h#nico_SendPlayerFallDownDamageMail" title="The source on GitHub" aria-label="Source"></a>
sends it as damage, and `processCharacterActionDamage` turns it into life lost: nothing up to 5 units, death from
50, and up to 100 in between ([the player's numbers](../tutorials/player-abilities.md#reading-the-numbers)). The
landing motion is chosen on the same height (the `FallDownDamage` condition of `CheckControlDef`). His other point,
that Wander moves with difficulty after several falls, is not settled here.

**Ueda** said Wander collects no equipment but grows in his parameters, and may change a little in appearance as he
does (EDGE, December 2004).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
Each colossus felled raises the maximum life and grip by that colossus's row (`playerMaxHpBonus`,
`playerMaxGripBonus`, in `st_boss_dead`), except in Time Attack, and a fruit or a lizard's tail adds what its own
record says (`handleFruitTailReward`). His look changes in steps: `gStatLoadPlayerAccessories`
<a class="aom-src" href="aom-src:src/gamecore/gamestat/gstat_player_chara.h#gStatLoadPlayerAccessories" title="The source on GitHub" aria-label="Source"></a>
loads his head, body and cloak from the active colossus's row, out of five sets used after 0, 1, 4, 8 and 12
colossi, each with darker textures. A sixth set dresses him for the ending.

**Kaido** said Wander can stand on Agro's back and hang from her side while she runs
([Dengeki PlayStation, 28 October 2005][den]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
The player has control modes for both: standing (`PLAYER_RIDING_STAND`, with a weapon `PLAYER_RIDINGSTAND_WEAPON`,
with the bow `PLAYER_RIDING_STD_BOW`) and hanging (`PLAYER_RIDING_HANG`, `PLAYER_RIDING_HANG_DOWN_L` and `_R`).
`GAMEUTIL_is_player_obj_standing_on_horse`
<a class="aom-src" href="aom-src:src/gamecore/player/player_sight_on_getters.h#GAMEUTIL_is_player_obj_standing_on_horse" title="The source on GitHub" aria-label="Source"></a>
tests the first group.

**Ueda** said the sword held up in sunlight points the way to the next colossus, and that the patches of sun and
shade where it works were placed on purpose ([PlayStation Club, November 2005][psc]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
`computeDirectionDotProducts`
<a class="aom-src" href="aom-src:src/gamecore/player/direction_dot_products.h#computeDirectionDotProducts" title="The source on GitHub" aria-label="Source"></a>
aims the beam from the sword at the active colossus's position (`bossStatGetBossCloudPos`), grows a line of light
as the aim comes onto it, and asks for a rumble when it is on target in enough light (`shockRequest`). Its strength
comes from how brightly the sword itself is lit where it stands (`GetAmbientBrightnessOfLayoutObject`), between two
thresholds, so in shade it fades. With no active colossus it does nothing. The Sword of the Sun skips the brightness
test and always shines fully.

## Agro

**Kaido** said the horse has an AI of her own and acts as Wander's partner ([Kikizo, 21 March 2005][kik]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
Agro runs her own controller every tick, ridden or not (`charaAIActionDecision`
<a class="aom-src" href="aom-src:src/gamecore/character/chara_aiaction_decision.h#charaAIActionDecision" title="The source on GitHub" aria-label="Source"></a>).
It drops the rider's steering while he is in certain moves, slows her down once the controller has been left alone
for a while, stops or turns her before walls and cliff edges at distances of her own (`forceStopLength`,
`cliffForceStopLength`), and holds her at top speed for a time after three quick presses (`SCRHorseRepeateAccele`).

**Kaido** said the horse starts only a moment after the rider's signal, as a real one does
([Dengeki PlayStation, 28 October 2005][den]), and **Ueda** later said he delayed the response on purpose because
the player steers the rider, not the horse ([1UP, 29 January 2009][1up]).

<span class="aom-tag aom-tag--flag aom-tag--optional">Refined</span>
The delay is built from the rider's animation. Wander's kick calls the script function `SCRHorseKick`, which hands
`setHorseForceKeyIfRiding`
<a class="aom-src" href="aom-src:src/gamecore/horse/player_horse_riding_control.h#setHorseForceKeyIfRiding" title="The source on GitHub" aria-label="Source"></a>
to the motion system for his next motion change. Only then does Agro get the kick, as a control key
(`SCRHorseKicked`) that her own controller takes in. The wait is the length of Wander's kick.

The CG World feature (December 2005) said the horse's whole body changes its posture to fit the ground through an
expression system that runs on the console, and **Ueda** listed motion control by the artists' own formulas among the
engine's techniques (Digital Media World, April 2006).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
`nico_horseBodyExpression`
<a class="aom-src" href="aom-src:src/gamecore/horse/horse_body_expression.h#nico_horseBodyExpression" title="The source on GitHub" aria-label="Source"></a>
reads the height adjustment found for each of the four feet (`MotRootHeightAdjustNodeDef_HORSE_FRONT_RIGHT` and the
other three), then sets the root and twelve bones (waist, hips, chest, shoulders, upper forelegs, neck) from fixed,
hand-written formulas of those four numbers. The root's pitch, for one, is the front pair less the rear pair, times
11.

## Camera, cutscenes, motion and music

**Ueda** said moving the camera's axis so that the horse sits off-centre was the first thing they set out to do, even
at some cost to ease of use ([PlayStation Club, November 2005][psc]).

<span class="aom-tag aom-tag--flag aom-tag--optional">Refined</span>
The follow camera aims at a point pushed sideways from its target by a share of the view's width, taken from the
camera mode's parameters and reached through a spring (`updateTargetOffsetSpringPosition`). Near obstacles the push
is clamped, and while riding through places marked for it the push is halved
(`act_horse_look_at_ofst_decrease_camera_place_status`). How far, and to which side, is camera-mode data, not code.

**Ueda** said every cutscene is drawn in real time by the PlayStation 2, and that the right stick and R2 move the
camera in all of them (Digital Media World, April 2006).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
The cutscenes are LightWave scene data (`*_LWS` entries such as `DEMO1_LWS`, played through the LWS orient objects
and `boot_camera_lws_animation`). The engine has an MPEG movie player, but the code reaches it only from the title
menu's bonus movie (`titleBonusPlayMovie`
<a class="aom-src" href="aom-src:src/gamecore/ui/titlemenu.h#titleBonusPlayMovie" title="The source on GitHub" aria-label="Source"></a>).
The second half is not settled: the cutscene camera code read for this page does not show where the stick comes in.

The CG World feature (December 2005) and **Ueda** (Digital Media World, April 2006) both named additive motion, one
motion laid over another when the player breaks into a move, as a technique the game relies on.

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
A character has addition-motion slots beside its main motion (`additionMotionCount`).
`RequestCharacterClassAdditionMotionChange`
<a class="aom-src" href="aom-src:src/manager/character/character_class_motion_request.h#RequestCharacterClassAdditionMotionChange" title="The source on GitHub" aria-label="Source"></a>
queues one, the control tables request them on their conditions (`requestChildConditionAdditionMotions`), and
`FinishCharacterObjAllAdditionMotion` ends them all.

**Ueda** said the battle music changes at turning points, such as meeting a colossus or getting a hold on it, and
that music following where Wander is on the body was dropped for lack of space
([Dengeki PlayStation, 28 October 2005][den]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
A colossus's music is a package of whole streamed tracks, each with a condition to start, a condition to keep
playing, and a wait before a failed condition stops it. `bgmPackageTickProc`
<a class="aom-src" href="aom-src:src/gamecore/audio/bgm_package_tick.h#bgmPackageTickProc" title="The source on GitHub" aria-label="Source"></a>
tests them every tick (`execConditionSlotLoop`, `execConditionSlotLoopCurrent`). Nothing on that path changes a
track's tempo or follows Wander's position.

**Ueda** said the project's working name was NICO, short for Next ICO ([Dengeki PlayStation, 28 October 2005][den]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
The name runs through the code: the data archive is `NICO.DAT` ([Game data](data.md)), the script system lives in
`src/manager/nico/`, and more than 250 of the game's own functions start with `nico_`.

## Development and the late game

**Kaido** said the engine was rebuilt from scratch instead of reusing ICO's ([Kikizo, 21 March 2005][kik]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
The two discs hold their data in unrelated forms. ICO's PAL disc packs loose files into deflate packages in
`DATA.DF`: `.p2c` models, `.skb` skeletons, TIM2 textures, `.mob` motions. None of its character files is an XFF
module, an NMO model or an NTO texture, the forms this game's `NICO.DAT` is built from ([Game data](data.md)).

**Ueda** said a colossus meant to be fought standing on Agro was cut, while the move stayed
([Dengeki PlayStation, 28 October 2005][den]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
The preview build's data still has the sword swing from the saddle: two animations (`player_A_uma_atk1` and its
cancel), the swing, hit and miss motion rows, a row that plays the swing while Wander stands on Agro's back, and a
control mode of its own, `PLAYER_RIDING_ATTACK`. The PAL release removed it at every layer: the files, the motion
rows, the transitions into them, the button rows and that control mode, the one player control mode the preview has
and the release lacks. The moves stayed: standing on her back and hanging from her side are still there (see
[Wander](#wander)), and so is the bow from the saddle.

**Ueda** said the pillars of light mark the colossi already beaten ([PlayStation Club, November 2005][psc]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
Each colossus's row in the boss table points, through a layout entry, at a game object, and
`bossStatInitCloudLayout`
<a class="aom-src" href="aom-src:src/gamecore/gameflow/boss_flow.h#bossStatInitCloudLayout" title="The source on GitHub" aria-label="Source"></a>,
run by the game flow, shows that object once the colossus's flag has been cleared and hides it otherwise.
`bossStatSetDeadBoss`
<a class="aom-src" href="aom-src:src/gamecore/boss/boss_status_records.h#bossStatSetDeadBoss" title="The source on GitHub" aria-label="Source"></a>
clears the flag when the colossus falls ([Save data](save-data.md)). The PAL data's always-loaded group holds the
beam: a boss-light texture (`tex_yk_boss_light`), a `MEMORY_BOSS_CLOUD` model and fifteen game objects named after
the colossi (`MINOTOUR_A_MEMORY_CLOUD` and the rest), one for each colossus but the last. The preview build has none
of them.

**Ueda** said the fruit of the hidden garden takes stamina away, to bring Wander back toward being human
([1UP, 29 January 2009][1up]).

<span class="aom-tag aom-tag--flag aom-tag--core">Confirmed</span>
Eating applies the four numbers of the food's record (`handleFruitTailReward`
<a class="aom-src" href="aom-src:src/gamecore/player/player_control.h#handleFruitTailReward" title="The source on GitHub" aria-label="Source"></a>):
maximum life, maximum grip, life and grip. The garden's fruit, `FORBIDDEN_FRUIT_A` in the PAL data, holds
-10, -10, +20, +20: it lowers both maximums by 10 and gives back a little of the current values. A fruit from the
field's trees (`FRUIT_A`) holds +5, 0, 10000, 0: more maximum life and a full refill. Neither maximum goes below 100.

## Sources

| Interview | Original |
|---|---|
| Famitsu, 10 September 2004: Kaido and Ueda at the SCE presentation | [archived][fam] |
| EDGE, December 2004: Ueda and Kaido | not linked in the wiki's copy |
| Kikizo, 21 March 2005: Kaido | [archived][kik] |
| Dengeki PlayStation, 28 October 2005: Ueda and Kaido | [original][den] |
| PlayStation Club, November 2005: Ueda and Kaido | [archived][psc] |
| CG World, December 2005: the art and animation team | not linked in the wiki's copy |
| Game Watch, 7 December 2005: the graphics programmers | [archived][gw] |
| Digital Media World, April 2006: Ueda | not linked in the wiki's copy |
| 1UP, 29 January 2009: Ueda | [archived][1up] |

The translations are the work of the [Team Ico Wiki][wiki]'s contributors.

[wiki]: https://teamico.fandom.com/
[fam]: https://web.archive.org/web/20050113122258/https://www.famitsu.com/game/news/2004/09/10/103%2C1094805629%2C30613%2C0%2C0.html
[kik]: http://archive.videogamesdaily.com/features/shadowofthecolossus_interview_march05.asp
[den]: https://dengekionline.com/soft/recommend/wander/
[psc]: https://web.archive.org/web/20060509144926/http://www.playstation-club.com/index/index0511/wander/wander1.html
[gw]: https://web.archive.org/web/20160427093955/http://game.watch.impress.co.jp/docs/20051207/3dwa.htm
[1up]: https://web.archive.org/web/20160525005456/http://www.1up.com/features/shadow-colossus-postmortem-interview
