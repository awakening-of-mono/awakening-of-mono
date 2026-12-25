# Climbing

Climbing is three things working together: the **grip gauge**, the
**collision attributes** that say which surfaces can be held, and the **hang tests** that look for one near the
hands each tick.

## The grip gauge

Grip is one number with a maximum. `setPlayerGrip` and `addPlayerGrip` <a class="aom-src" href="aom-src:src/gamecore/player/player_vitals.h#addPlayerGrip" title="The source on GitHub" aria-label="Source"></a>
keep it between 0 and the maximum and update the gauge on screen (`setgrip`). The maximum stays between 100 and 700
(`setPlayerMaxGrip`, `addPlayerMaxGrip`); a fruit or a lizard's tail raises it.

What changes the gauge each tick is in `processCharacterActionDamage` <a class="aom-src" href="aom-src:src/gamecore/character/character_action_damage.h#processCharacterActionDamage" title="The source on GitHub" aria-label="Source"></a>,
in this order:

```mermaid
flowchart TD
    A["Grip damage from scripts?"] -- yes --> A1[take it off the grip]
    A --> W{In water?}
    A1 --> W
    W -- "head under the surface" --> W1["drain at the water rate"]
    W -- no --> M{"The current motion's<br/>grip rate"}
    W1 --> Z
    M -- negative --> M1[drain]
    M -- "positive, not hit" --> M2[recover]
    M1 --> Z{"Grip at 0?"}
    M2 --> Z
    Z -- yes --> J["ScriptCtrlDef_SCRPlayerJump"]
```

- **Motions decide the drain.** Each motion's data carries a grip rate. A negative rate drains grip while that motion
  plays; a positive one lets it recover. The cost of each pose comes from its motion's data.
- **Scripts add grip damage.** `SCRFuncSetGripDamage` and `SCREventFuncSetGripDamage` set a one-tick grip damage
  (`player_SetGripDamage`); the gauge loses it on the next tick, and the motion's recovery does not apply that tick.
- **Water.** With the head under the surface, grip drains at its own rate. Once out, it refills at a separate rate
  until full.
- **Empty.** When grip reaches 0, the player's control status is set to `SCRPlayerJump`. What
  follows is up to the player's script.

<figure id="grip-climb" class="aom-shot aom-diagram" markdown style="--room: 0.8rem; --ratio: 1288 / 776; --phone: 1288 / 631; --pin1: 89.51% 79.6% auto 2.2%; --key1: #3e8ec7; --pin2: 89.51% 60.3% auto 21.6%; --key2: #c9772b; --pin3: 89.51% 40.9% auto 40.9%; --key3: #d9534f; --pin4: 89.51% 21.6% auto 60.3%; --key4: #9a72c9; --pin5: 89.51% 2.2% auto 79.6%; --key5: #3a9a50">

<svg viewBox="0 -36 1288 776" preserveAspectRatio="xMidYMin slice" role="img" aria-label="One climb of 69 seconds up a colossus. A line shows the grip, from 100 down to 20: it falls slowly while the player climbs, much faster in short stretches where a script takes grip, and rises back to 100 each time the player stands on a rest spot. A band below shows the player&#x27;s mode.">
<path d="M84 424H1262" style="stroke: rgba(var(--aom-ink), 0.3); stroke-width: 2px"/><text x="44" y="435">0</text><path d="M84 234H1262" style="stroke: rgba(var(--aom-ink), 0.3); stroke-width: 2px"/><text x="44" y="245">50</text><path d="M84 44H1262" style="stroke: rgba(var(--aom-ink), 0.3); stroke-width: 2px"/><text x="44" y="55">100</text><text x="84" y="562">0</text><text x="253" y="562">10 s</text><text x="421" y="562">20 s</text><text x="590" y="562">30 s</text><text x="759" y="562">40 s</text><text x="927" y="562">50 s</text><text x="1096" y="562">60 s</text>
<g><path d="M84 44L86 44L87 44L89 44L91 44L92 44L94 44L96 44L97 44L99 44L101 46L103 47L104 48L106 50L108 51L109 52L111 54L113 55L114 56L116 58L118 59L119 60L121 62L123 63L124 64L126 66L128 67L130 68L131 70L133 71L135 72L136 74L138 75L140 76L141 78L143 79L145 80L146 82L148 83L150 84L151 86L153 87L155 88L157 90L158 91L160 92L162 94L163 95L165 96L167 98L168 99L170 103L172 109L173 115L175 121L177 127L178 133L180 139L182 145L184 150L185 156L187 159L189 161L190 162L192 163L194 165L195 166L197 167L199 169L200 170L202 171L204 173L205 174L207 175L209 176L210 178L212 179L214 180L216 182L217 183L219 184L221 186L222 187L224 188L226 190L227 191L229 192L231 194L232 195L234 196L236 198L237 199L239 200L241 202L243 203L244 204L246 206L248 207L249 208L251 210L253 211L254 212L256 214L258 215L259 216L261 218L263 219L264 220L266 222L268 223L270 224L271 226L273 227L275 228L276 230L278 231L280 232L281 234L283 235L285 236L286 238L288 239L290 240L291 242L293 243L295 244L296 246L298 247L300 248L302 250L303 251L305 255L307 261L308 267L310 273L312 279L313 285L315 291L317 297L318 302L320 306L322 307L323 305L325 304L327 302L329 301L330 299L332 298L334 296L335 294L337 293L339 291L340 290L342 288L344 287L345 285L347 284L349 280L350 275L352 271L354 266L356 262L357 257L359 252L361 248L362 243L364 239L366 234L367 230L369 225L371 221L372 216L374 211L376 207L377 202L379 198L381 193L383 189L384 184L386 179L388 175L389 170L391 166L393 161L394 157L396 152L398 148L399 143L401 138L403 134L404 129L406 125L408 120L409 116L411 111L413 107L415 102L416 97L418 93L420 88L421 84L423 79L425 75L426 70L428 65L430 61L431 58L433 55L435 52L436 49L438 46L440 44L442 44L443 44L445 44L447 44L448 44L450 44L452 44L453 44L455 44L457 44L458 44L460 44L462 44L463 44L465 44L467 44L469 44L470 44L472 44L474 45L475 46L477 48L479 49L480 50L482 52L484 53L485 54L487 56L489 57L490 58L492 60L494 61L495 62L497 64L499 65L501 66L502 68L504 69L506 70L507 72L509 73L511 74L512 76L514 77L516 78L517 80L519 81L521 82L522 84L524 85L526 86L528 88L529 89L531 90L533 95L534 101L536 107L538 113L539 119L541 125L543 131L544 137L546 143L548 148L549 151L551 152L553 153L555 155L556 156L558 157L560 159L561 160L563 161L565 163L566 164L568 165L570 167L571 168L573 169L575 171L576 172L578 173L580 174L582 176L583 177L585 178L587 180L588 181L590 182L592 184L593 185L595 186L597 188L598 189L600 190L602 192L603 193L605 194L607 196L608 197L610 198L612 200L614 201L615 202L617 204L619 205L620 206L622 208L624 209L625 210L627 212L629 213L630 214L632 216L634 217L635 218L637 220L639 221L641 222L642 224L644 225L646 226L647 228L649 229L651 230L652 232L654 233L656 234L657 236L659 237L661 238L662 240L664 241L666 242L668 247L669 253L671 259L673 265L674 271L676 277L678 283L679 289L681 295L683 300L684 303L686 304L688 305L689 307L691 308L693 309L695 311L696 312L698 311L700 310L701 308L703 307L705 305L706 304L708 302L710 301L711 299L713 297L715 292L716 287L718 283L720 278L721 274L723 269L725 265L727 260L728 256L730 251L732 246L733 242L735 237L737 233L738 228L740 224L742 219L743 215L745 210L747 205L748 201L750 196L752 192L754 187L755 183L757 178L759 173L760 169L762 164L764 160L765 155L767 151L769 146L770 142L772 137L774 132L775 128L777 123L779 119L781 114L782 110L784 105L786 101L787 96L789 91L791 87L792 82L794 78L796 73L797 69L799 64L801 60L802 57L804 54L806 51L807 48L809 45L811 44L813 44L814 44L816 44L818 44L819 44L821 44L823 44L824 44L826 44L828 44L829 45L831 46L833 48L834 49L836 50L838 52L840 53L841 54L843 56L845 57L846 58L848 60L850 61L851 62L853 64L855 65L856 66L858 67L860 69L861 70L863 71L865 73L867 74L868 75L870 77L872 78L873 79L875 81L877 82L878 83L880 85L882 86L883 87L885 89L887 90L888 91L890 93L892 94L894 95L895 97L897 100L899 106L900 112L902 118L904 124L905 130L907 136L909 142L910 147L912 153L914 157L915 158L917 160L919 161L920 162L922 164L924 165L926 166L927 168L929 169L931 170L932 172L934 173L936 174L937 176L939 177L941 178L942 180L944 181L946 182L947 184L949 185L951 186L953 188L954 189L956 190L958 192L959 193L961 194L963 196L964 197L966 198L968 200L969 201L971 202L973 204L974 205L976 206L978 208L980 209L981 210L983 212L985 213L986 214L988 216L990 217L991 218L993 219L995 221L996 222L998 223L1000 225L1001 226L1003 227L1005 229L1006 230L1008 231L1010 233L1012 234L1013 235L1015 237L1017 238L1018 239L1020 241L1022 242L1023 243L1025 245L1027 246L1028 247L1030 249L1032 252L1033 258L1035 264L1037 270L1039 276L1040 282L1042 288L1044 294L1045 299L1047 305L1049 309L1050 310L1052 312L1054 313L1055 314L1057 316L1059 317L1060 318L1062 320L1064 321L1066 322L1067 324L1069 325L1071 326L1072 328L1074 329L1076 330L1077 332L1079 333L1081 334L1082 336L1084 337L1086 338L1087 340L1089 341L1091 342L1093 344L1094 345L1096 346L1098 348L1099 347L1101 345L1103 344L1104 342L1106 341L1108 339L1109 338L1111 336L1113 335L1114 332L1116 328L1118 323L1119 319L1121 314L1123 309L1125 305L1126 300L1128 296L1130 291L1131 287L1133 282L1135 278L1136 273L1138 268L1140 264L1141 259L1143 255L1145 250L1146 246L1148 241L1150 237L1152 232L1153 227L1155 223L1157 218L1158 214L1160 209L1162 205L1163 200L1165 195L1167 191L1168 186L1170 182L1172 177L1173 173L1175 168L1177 164L1179 159L1180 154L1182 150L1184 145L1185 141L1187 136L1189 132L1190 127L1192 123L1194 118L1195 113L1197 109L1199 104L1200 100L1202 95L1204 91L1206 86L1207 81L1209 77L1211 72L1212 68L1214 63L1216 59L1217 54L1219 50L1221 46L1222 44L1224 44L1226 44L1227 44L1229 44L1231 44L1232 44L1234 44L1236 44L1238 44L1239 44L1241 44L1243 44L1244 44L1246 44L1248 44L1249 44L1251 44L1253 44L1254 44" style="fill: none; stroke-width: 6px"/></g>
<g><path d="M84 462H317V520H84ZM472 462H697V520H472ZM828 462H1098V520H828Z" style="fill: var(--key); fill-opacity: 0.55; stroke: none"/></g>
<g><path d="M169 44H185V424H169ZM304 44H320V424H304ZM531 44H548V424H531ZM666 44H683V424H666ZM896 44H913V424H896ZM1031 44H1048V424H1031Z" style="fill: var(--key); fill-opacity: 0.2; stroke: none"/><path d="M169 99L171 105L172 111L174 117L176 123L177 129L179 135L181 141L182 147L184 152L185 157" style="fill: none; stroke-width: 7px"/><path d="M304 251L305 257L307 263L309 269L311 275L312 281L314 287L316 293L317 299L319 303L320 307" style="fill: none; stroke-width: 7px"/><path d="M531 91L533 96L535 102L536 108L538 114L540 120L541 126L543 132L545 138L546 144L548 148" style="fill: none; stroke-width: 7px"/><path d="M666 243L668 248L669 254L671 260L673 266L675 272L676 278L678 284L680 290L681 296L683 300" style="fill: none; stroke-width: 7px"/><path d="M896 97L898 103L899 109L901 115L903 121L904 127L906 133L908 139L910 145L911 150L913 155" style="fill: none; stroke-width: 7px"/><path d="M1031 249L1033 255L1034 261L1036 267L1038 273L1039 279L1041 285L1043 291L1044 297L1046 302L1048 307" style="fill: none; stroke-width: 7px"/></g>
<g><path d="M317 462H332V520H317ZM446 462H472V520H446ZM811 462H828V520H811ZM1240 462H1254V520H1240Z" style="fill: var(--key); fill-opacity: 0.7; stroke: none"/></g>
<g><path d="M332 462H446V520H332ZM697 462H811V520H697ZM1098 462H1240V520H1098Z" style="fill: var(--key); fill-opacity: 0.55; stroke: none"/></g>
</svg>
<svg viewBox="0 -36 1288 776" aria-hidden="true">
<g><path d="M146 659L135 72"/><circle cx="135" cy="72"/></g>
<g><path d="M395 659L584 491"/><circle cx="584" cy="491"/></g>
<g><path d="M644 659L539 119"/><circle cx="539" cy="119"/></g>
<g><path d="M893 659L820 491"/><circle cx="820" cy="491"/></g>
<g><path d="M1142 659L1169 491"/><circle cx="1169" cy="491"/></g>
</svg>

- Grip left
- Climbing
- A script takes grip
- Holding still
- Standing

<figcaption markdown>

One climb up a mod colossus, measured each tick: three stretches up its leg and flank, a rest after each. Climbing costs about 3.5 grip a second. While its brain takes grip as well, it is about 15.5. Standing brings back about 11.

</figcaption>
</figure>

A colossus that shakes takes no grip by shaking: `processCharacterActionDamage` reads the player's own motion, the grip
damage a script set and the water, and nothing of how the body under the player moves. The faster loss in the picture is
the brain's script calling `player_SetGripDamage` on each tick of a shake. With that amount set to 0 the same body shakes
in the same way, and the loss stays at the climbing rate.

A shake can still cost grip in a roundabout way. How sharply the ground under the player changes speed is one of the
conditions that move them from one motion to another (`evalCharaCtrlConditionRow`
<a class="aom-src" href="aom-src:src/manager/character/check_control_def.h#evalCharaCtrlConditionRow" title="The source on GitHub" aria-label="Source"></a>), so it can throw them into a hang, and each motion has its
own rate.

Scripts can also test the gauge: `SCRConditionOverPlayerGrip` and `SCRConditionLessPlayerGrip`.

## What can be held

Every collision triangle has an **attribute**: a 64-bit word of flags. The hang tests read it through
`nico_GetGeometryPointerAttr`, and `checkGeoCollisionStatus` <a class="aom-src" href="aom-src:src/gamecore/collision/geo_collision_status.h#checkGeoCollisionStatus" title="The source on GitHub" aria-label="Source"></a>
sorts what a hand touches:

- a **climbable wall**: a wall found within 0.55 of the probe by `charrootdyn_detectCharClimbableWall`, unless its
  attribute marks it as a kind that cannot be climbed;
- a **grip surface**: an attribute with certain grip bits set;
- otherwise nothing to hold.

<figure class="aom-shot" data-button="bottom left" markdown style="--ratio: 1288 / 1060; --pin1: 14.2% 76.3% auto auto; --key1: #3cdc5a; --pin2: 93.7% auto auto 74.4%; --key2: #7882a0; --pin3: 8.9% auto auto 77.3%; --key3: #ff3232; --pin4: 95.5% 58.1% auto auto; --key4: #ffe128; --pin5: 40.9% 80.1% auto auto; --key5: #28c8ff">

![Valus seen from behind with his collision triangles outlined by kind. His back and head, fur patches on both arms and his left calf can be climbed; his shoulders, arms, hands, belt and right leg are slippery. The weak points are the top of his head and his right upper arm. A trigger sits on the calf, and push walls ring his chest and hips.](../assets/media/docs/learn/climbing.webp)
<svg viewBox="0 0 1288 1060" aria-hidden="true">
<g><path d="M305 151L434 272"/><circle cx="434" cy="272"/></g>
<g><path d="M958 993L913 889"/><circle cx="913" cy="889"/></g>
<g><path d="M996 94L561 58 M996 94L936 523"/><circle cx="561" cy="58"/><circle cx="936" cy="523"/></g>
<g><path d="M540 1012L576 834"/><circle cx="576" cy="834"/></g>
<g><path d="M256 434L298 434"/><circle cx="298" cy="434"/></g>
</svg>

- Climbable
- Slippery
- Weak point
- Trigger
- Push wall

<figcaption markdown>

Valus from behind on Hard, with the game's [surface overlay](../getting-started/developer-mode.md#checking-a-colossuss-surfaces) on.
Hands hold the green surfaces and slide off the grey blue ones; the weak point on the arm exists only on Hard.
A trigger is a spot the sword's light can find, and a push wall is a wall only for a falling player.

</figcaption>
</figure>

The same attribute word marks a colossus's weak points (see [A colossus](colossus.md)). It also has a MATERIAL field,
and FUR is one of its values, but the grip test reads only the SLIP, GRIP and BOSS flags, not the material.

## The limits a climber meets

The player's motions change on conditions the game checks each tick: the slope of the surface the player stands on
or holds (`ParentPlaneSlope`, degrees from level), its attribute, the stick. These rows are the player's own data;
the values below were read from them in a running game (`tests/mods/climb_limits_probe`), and `tools/check_climb.py`
checks a colossus against them.

| What | Limit |
|---|---|
| Standing, walking and running on a colossus | a surface with BOSS set, up to 45 degrees |
| Standing from a hold or a landing | a top up to 22.5 degrees; steeper is a slope, and slippery stone there throws the player off |
| Hanging by the hands | a hold on a surface facing down past 135 degrees: the player hangs and climbs on only once it is under 135 again |
| Letting go | on a surface of 60 degrees or more the player falls; a landing at 70 or more does not hold |
| Ground at all | a plane under 60 degrees in the player's frame (`charrootdyn_checkSlopeLimit`) |
| A wall in reach of the hands | nearer than 0.55 (`checkGeoCollisionStatus`) |
| A ledge | only on the surface the hands hold or on one next to it across an edge that is not a ledge |

<figure class="aom-shot aom-diagram" data-button="top left" markdown style="--ratio: 1288 / 520; --phone: 1288 / 350; --pin1: 82.7% 80.1% auto 1.5%; --key1: #3e8ec7; --pin2: 82.7% 60.7% auto 20.9%; --key2: #3a9a50; --pin3: 82.7% 41.3% auto 40.3%; --key3: #d9534f; --pin4: 82.7% 21.9% auto 59.7%; --key4: #c9772b; --pin5: 82.7% 2.5% auto 79.1%; --key5: #9a72c9">

<svg viewBox="0 0 1288 520" preserveAspectRatio="xMidYMin slice" role="img" aria-label="Five surfaces seen from the side on one floor, each steeper than the last: 22.5, 45, 60 and 70 degrees, and one at 135 degrees that leans out over the player.">
<path d="M24 262H1264"/>
<g><path d="M39 262L235 180H235V262Z" style="fill: var(--key); fill-opacity: 0.25; stroke: none"/><path d="M39 262L235 180" style="stroke-width: 12px; vector-effect: none"/><path d="M101 262A62 62 0 0 0 97 238" style="stroke-width: 2px"/><text x="137" y="318">22.5°</text></g>
<g><path d="M312 262L462 112H462V262Z" style="fill: var(--key); fill-opacity: 0.25; stroke: none"/><path d="M312 262L462 112" style="stroke-width: 12px; vector-effect: none"/><path d="M374 262A62 62 0 0 0 356 218" style="stroke-width: 2px"/><text x="387" y="318">45°</text></g>
<g><path d="M584 262L690 78H690V262Z" style="fill: var(--key); fill-opacity: 0.25; stroke: none"/><path d="M584 262L690 78" style="stroke-width: 12px; vector-effect: none"/><path d="M646 262A62 62 0 0 0 615 208" style="stroke-width: 2px"/><text x="637" y="318">60°</text></g>
<g><path d="M851 262L923 62H923V262Z" style="fill: var(--key); fill-opacity: 0.25; stroke: none"/><path d="M851 262L923 62" style="stroke-width: 12px; vector-effect: none"/><path d="M913 262A62 62 0 0 0 872 203" style="stroke-width: 2px"/><text x="887" y="318">70°</text></g>
<g><path d="M1176 262L1026 112H1248V262Z" style="fill: var(--key); fill-opacity: 0.25; stroke: none"/><path d="M1176 262L1026 112" style="stroke-width: 12px; vector-effect: none"/><path d="M1238 262A62 62 0 0 0 1132 218" style="stroke-width: 2px"/><text x="1137" y="318">135°</text></g>
</svg>

- Stand up
- Stand, walk, run
- Letting go: a fall
- Landing fails
- Hang only

<figcaption markdown>

Slopes from the side, in degrees from level. The solid is shaded; the player is on the open side, to the left.
**Up to** 22.5 the player can stand up from a hold or a landing, and up to 45 stand, walk and run.
**From** 60 letting go is a fall, and from 70 a landing does not hold. **Past** 135 the player only hangs, and climbs on
once the surface is under 135 again. The ground limit is not drawn: it is measured in the player's own frame.

</figcaption>
</figure>

## Push and fly walls

Two attribute ACTIONs make a surface solid only for some motions. `collisionSlideExceptionCheck`
<a class="aom-src" href="aom-src:src/manager/root_dynamics/charrootdyn_get_collision_db.h#collisionSlideExceptionCheck" title="The source on GitHub" aria-label="Source"></a>
filters what a moving character collides with. `charrootdyn_getCollisionDB` builds the filter from the current
motion's collision bits (the motion-def's word at +0x68, `MotionKind::motionFlags`) and the character's velocity:

| ACTION | Name | The surface counts only when |
|---|---|---|
| 25 | `ACT_FALL_WALL` (the add-on's `push_wall`) | the motion sets collision bit 8, the character moves steeply down (its direction within `collFilterDownMoveCos` of straight down), and the surface is a wall (its normal's height at most `collFilterNormalYCos`) |
| 26 | `ACT_FLY_WALL` (`fly_wall`) | the motion sets bit 9, the character is moving, and it does not move head-on into the surface (the cosine between the movement and the surface's inward normal at most `collFilterFacingCos`) |

Otherwise the character passes through them. The colossi keep them in separate wall collision files
(`*_wall_col`), not on the body they are climbed by: push walls on Phaedra, Quadratus, Barba, Basaran, Pelagia,
Valus, Kuromori, Argus and Gaius, fly walls on Avion and Hydrus.

Which motions set the bits (retail `ph_motion_def PLAYER`, 829 rows, read from the disc with each row's animation):

| Bits | Player motions |
|---|---|
| 8 and 9 (29 rows) | `fall`, `fall_sakasa`, `fall_sakasa_down`, `run_fall`, `run_fall_low`, `rot_fall`, `slope_koke_f/b/r/l_fall`, `hang_float_fly` (blown off a hold) |
| 9 only (45 rows) | the slope trips `slope_koke_*_before1/start/down`, `slope_run_koke_*_before`, `slope_koke_before_dummy/cancel`, `danger_down*`, `grip_float_fly`, `grip_float_fly_b` |

No standing, running, jumping, climbing or riding motion sets either, so the walls are walls only for a player who
falls, trips down a slope or is blown off his hold. A colossus's own motions can set them too (`minotour_b` rows
39-43 set bit 8).

On a mod colossus the existing kinds work as the game's do. The starter colossus with its whole fur marked
`push_wall` (then `fly_wall`), not climbable, plain fur the control (headless runs, `tools/route_test.py`; the pilot's
`touch` and `fall` probes, `trace_walls` counting `collisionSlideExceptionCheck`'s results on ACTION 25 and 26):

| Contact | `push_wall` / `fly_wall` | Plain fur |
|---|---|---|
| Running under the body and into the legs (RUN, 1500 ticks) | every check passes through (several thousand); the player runs into the leg | |
| Placed beside the flank in the air, the stick toward it (`RUN_FALL`, `JUMP`, `FALL`) | the checks collide: the player slides down the flank held at body-local x 2.04 for 50 ticks, drifts under the belly once below it and lands | the same path, tick for tick |

So a push or fly wall is not a barrier on foot and its tops are ground, but it stops a falling player as the body
does.

In Valus's fight the game uses them to keep a fall on the body. His `minotaur_A_wall_col` is a skirt round his hips
and a band over his belly, held by an object of its own whose layout names Valus as its alias. Headless runs
(`--boss 1`, `tests/mods/push_wall_fight_probe`) set the player in the air 8.5 above the pelvis node, at 48 places
3.5 to 5.5 out round it, and let him fall, with HP topped up:

| Valus's walls | Falls that met them | Ended on his body round the hips (0 to 4.6 above the pelvis) | Ended on the ground |
|---|---|---|---|
| as the game has them (ACTION 25) | 40 | 18 | 8 |
| passed through (rewritten to ACTION 27, which the filter always passes) | | 3 | 29 |
| plain walls (ACTION 0) | | 10 | 15 |

Every check on the walls collided while he fell (63,784 calls; the 121 that passed came after he had landed, in `DEFAULT` and `LAND_DAMAGE`). Each contact
held him sliding down the wall's face for 10 to 40 ticks, as on the starter colossus, and he usually landed on the
ledge below it. The runs are deterministic until the first contact, so only that fall (22 degrees, 3.5 out) is an
exact pair. With the walls as they are, he slid along the walls twice (13 ticks from 7.4 above the pelvis, then 38 ticks from 2.0 above it) and landed on the body 3.6 below the pelvis. With
them passed through, he fell to the ground. As plain walls, he landed on the body at pelvis height. Later falls start
at other moments of Valus's walk, so for those only the totals compare.

## Looking for a hold

`player_updateAttrStatusAndFindHangPosWithFallDown` <a class="aom-src" href="aom-src:src/gamecore/player/player_attr_status.h#player_updateAttrStatusAndFindHangPosWithFallDown" title="The source on GitHub" aria-label="Source"></a>
runs each tick for the player:

```mermaid
flowchart TD
    C[Clear last tick's hang and slip statuses] --> E["On an edge?<br/>set the hand-slip statuses"]
    E --> R["Hang rays<br/>(the motion's rays, or gPlayerHangPointTable)"]
    R --> H{What did they hit?}
    H -- "result 1" --> EG[SCRPlayerEdgeGripSub]
    H -- "result 2" --> HG[SCRPlayerHandGripSub]
    H -- "nothing, and falling or jumping" --> S["findHangableWallByRaySweep<br/>a wall in reach"]
```

The function only sets **control statuses**; what the player does with them is decided by the player's script.

!!! note "The grip button"
    `nico_playeGripholdOn` and `nico_playeGripholdOff` set the player's grip-hold flag. Which button calls them is
    in the game's script data, not in the C++ code.

What the developers said about holding on, set against this code: [The interviews](interviews.md#the-colossi).
