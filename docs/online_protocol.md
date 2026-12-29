# Online co-op protocol

The wire format between Awakening of Mono instances in online co-op. Code: `src/kernel/platform/net_*_backend.*`.
Edit this file in place when the protocol changes, and raise `kProtocolVersion` with it.

**Protocol version: 15.**

## Transport

- WebRTC data channels (libdatachannel), DTLS over ICE/UDP. One peer connection per guest; guests
  connect only to the host (star). Slot 0 is the host, guests get slots 1..3.
- Two data channels per connection, both opened by the host side of the connection:
  - `aom-rel`: reliable, ordered. Session messages and events.
  - `aom-unrel`: unordered, no retransmits. Snapshots, snapshot acks, ping and pong.
- One data-channel message is one game message, or a `Bundle` of them. The largest message is 16 KiB (the default
  SCTP limit of the two ends we ship); a sender never builds a larger one.
- What a machine has to say over `aom-unrel` in one tick goes out together at the tick's end, as `Bundle`s of at most
  1100 bytes: type 0x13, then for each message a u16 size and its bytes, header included. A bundle holds no bundle.
- Signaling (offer and answer) is outside this protocol. Descriptions are exchanged whole, with
  every candidate already gathered (no trickle). The players carry them as invite codes, below, and
  each guest has its own: a host that plays can make the next one at any time; the
  dev entry (`AOM_NET_HOST`, `AOM_NET_JOIN`) passes the same codes through two files.
- A STUN server (setting `online_server`) tells each end its address on the internet while it gathers.
  One that does not answer within 5 s leaves a code with this network's addresses alone.

## Invite codes

The host makes an **invite**, the guest answers with a **reply**, and the players send both to each other
themselves. A code is `AOM2` followed by the fields below, packed most significant bit first, in Crockford's base32:
one word of digits and capitals without I, L, O and U. The reader finds it inside a longer text, takes small letters
too (I and L as 1, O as 0), and skips everything that is no letter or digit: line breaks, spaces, quote marks. Of
several codes the last that fits counts.

| field | bits | meaning |
|---|---|---|
| kind | 2 | 1 invite, 2 reply |
| setup | 2 | DTLS role: 0 actpass, 1 active, 2 passive |
| count | 5 | candidates, 1..24 |
| tag | 32 | reply only: the tag of the invite it answers, the low half of FNV-1a 64 of the host's `ufrag:pwd` |
| ufrag, pwd | 8 + 6 a letter | the ICE credentials: letters, digits, `+` and `/` only |
| fingerprint | 256 | SHA-256 of the DTLS certificate |
| candidates | count x | type (2: host, srflx, prflx, relay), IPv6 (1), 32 or 128 address bits in network order, port (16); best first, which gives the priorities |
| checksum | 32 | after padding to a whole byte: the low half of FNV-1a 64 of every byte before it |

Format 1, `AOM-` and base64url, is still read, and its invites are answered in it.

The rest of the description is the same for every connection, so the receiver writes it itself. An invite lasts
as long as the host keeps it on screen, a reply 10 minutes: that is how long a guest keeps sending its
connection checks, at most 2 s apart (`CMakeLists.txt` changes libjuice's own timing). A host that has the
reply waits 45 s for the guest.

## Encoding

- Integers are little-endian. `u8/u16/u32/u64` unsigned, `i*` signed two's complement, `f32` IEEE
  binary32. Byte-aligned fields are written as such.
- Bit-packed bodies (snapshots) are written least significant bit first into a byte stream: bit `n`
  of the stream is bit `n % 8` of byte `n / 8`. A field of `k` bits stores its low `k` bits; a signed
  field stores two's complement and is sign-extended on read. The body is padded with zero bits to
  a whole byte.
- `str8`: `u8` length then that many UTF-8 bytes, no terminator. Nicknames are at most 24 bytes.
- A message whose length does not match its type's layout, or that reads past its end, is dropped
  whole. Unknown types are dropped.

### Header (every message)

| field | type | meaning |
|---|---|---|
| version | u8 | protocol version (20) |
| type | u8 | message type, tables below |

A message whose version differs from the receiver's is dropped, except `Hello`, which the host
answers with `Welcome` result `VersionMismatch` so the guest can tell the player.

### Quantised fields (snapshots)

| name | bits | encoding |
|---|---|---|
| `pos` | 3 x 24 | signed, 1/256 unit per step: +-32768 units, 0.004 unit precision. The world is 10 x 10 areas of 600 units (x and z +-3000, measured from the stage layout); heights seen in play are -62..169 |
| `quat` | 2 + 3 x 15 | smallest three: index of the largest-magnitude component (made positive), then the other three in order, each signed, scaled by 16383 / (1/sqrt 2) |
| `frame` | 20 | unsigned, 1/64 frame per step: up to 16383 frames |
| `rate` | 16 | signed, 1/1024 per step: +-32 (a motion speed) |
| `f32` | 32 | raw binary32 bits. Used for every value that feeds a game rule (HP, grip, ratios, timers), so both machines decide from the same number |

### Names for the game's data

PS2 addresses never cross the network. Both machines run the same build on the same disc, so the game's own data is
named by where it stands there:

- **MotionId** (u16): the motion's index in its character's motion table; `0xFFFF` none.
- **RecordKey**: u32 name hash of a sheet, u16 row in it. A hash of 0 names none. A colossus's motions, control modes
  and brain modes are records of such sheets.
- **SurfacePoint**: a place on a colossus's body: u8 state, then 11 x u32, the words of the game's own
  `GeometryPointer` after its object. They hold a triangle of the body's collision data and the point on it. State 0
  is none.
- **Colossus** (u8): the row of the game's colossus table, 0 to 15; `0xFF` none.

A name the receiver does not have is ignored.

## Session messages (`aom-rel`)

| type | name | direction | body |
|---|---|---|---|
| 0x01 | Hello | guest -> host | u64 build hash, u64 settings hash, u8 character, str8 nickname |
| 0x02 | Welcome | host -> guest | u8 result, u8 slot, u8 player count N, then N x (u8 slot, u8 character, str8 nickname) |
| 0x03 | PlayerJoined | host -> guests | u8 slot, u8 character, str8 nickname |
| 0x04 | PlayerLeft | host -> guests | u8 slot, u8 reason |
| 0x05 | Leave | either | u8 reason |

- **Build hash:** FNV-1a 64 of the version string (tag, commit count and commit). **Settings hash:**
  FNV-1a 64 over the game-affecting settings, each `name=value\n` in a fixed order. Both must equal
  the host's or the guest is refused.
- **Welcome result:** 0 Ok, 1 VersionMismatch, 2 BuildMismatch, 3 SettingsMismatch, 4 Full,
  5 BadNickname (empty or longer than 24 bytes). On a result other than Ok, `slot` is 0xFF, N is 0,
  and the host closes the connection after sending it.
- **Slots:** the host is slot 0; a guest gets the lowest free slot of 1..3. The roster in `Welcome`
  lists every player, the new guest included.
- **Leave / PlayerLeft reason:** 0 quit, 1 timed out, 2 refused, 3 host closed.

## Timing messages (`aom-unrel`)

| type | name | body |
|---|---|---|
| 0x06 | Ping | u16 sequence, u32 sender time (ms) |
| 0x07 | Pong | u16 sequence, u32 the Ping's sender time (echoed) |

Each end pings once a second. Round trip = now - echoed time; the session keeps the newest and a
smoothed value (1/8 of each new sample). A peer silent for 30 s is timed out.

## Snapshots (`aom-unrel`)

| type | name | direction | body |
|---|---|---|---|
| 0x10 | PlayerSnapshot | a player's machine -> host; host -> other guests (relayed) | u8 slot, u16 sequence, u16 baseline, u16 time, bit-packed `PlayerState` |
| 0x11 | ColossusSnapshot | the owner's machine -> host; host -> other guests (relayed) | u8 owner slot, u16 sequence, u16 baseline, u16 time, bit-packed `ColossusState` |
| 0x12 | SnapshotAck | receiver -> sender | u8 kind (0x10 or 0x11), u8 slot of the stream, u16 newest sequence decoded |

Sequences count up by one per snapshot, per sender, per stream, and wrap, skipping 0xFFFF. `baseline` is the
sequence the body is delta-coded against, or 0xFFFF for a full snapshot. The sender codes against
the newest snapshot the receiver has acknowledged that it still holds (it keeps the last 64); with
none it sends a full one. A receiver keeps the last 64 snapshots it decoded per stream; a body whose
baseline it no longer holds is dropped, and the next ack tells the sender which one to use. A
snapshot older than the newest decoded one is decoded (it may be a later baseline) but not applied.

A machine sends a snapshot each tick, 60 a second, and the host relays one in the tick it arrives. A receiver
acknowledges the newest of each stream once a tick.

`time` is the low 16 bits of the milliseconds at which the snapshot was taken, by the clock of the machine it comes
from; the host relays it as it is. A receiver needs no common clock: the shortest travel it has seen (its own time less
the sender's) ties the two together. It draws the other players a little behind, by what the arrivals of late have
needed for the next snapshot to be there in time, lost ones included: 20 to 200 ms, about 35 ms on a quiet network.

### Delta coding

A block is a fixed list of fields. Coded against a baseline, the block starts with one bit per
field, set where the field's quantised value differs from the baseline's; only those fields follow,
in list order. A full block is coded against the all-zero block. Equality is tested on the quantised
value, so a change smaller than one step is not sent and does not accumulate: the next compare is
against the baseline's quantised value.

### `PlayerState`

| # | field | encoding |
|---|---|---|
| 0 | position | `pos` |
| 1 | orientation | `quat` |
| 2 | motion | u16 MotionId |
| 3 | motion frame | `frame` |
| 4 | motion speed | `rate` |
| 5 | control mode | 6 bits (the game's player control mode) |
| 6 | HP | `f32` |
| 7 | grip | `f32` |
| 8 | max HP | `f32` |
| 9 | max grip | `f32` |
| 10 | weapon type | 4 bits |
| 11 | body node | 8 bits: the node of the colossus that fields 29 and 30 are measured from |
| 12 | grip flags | 2 bits (bit 0 edge, bit 1 hand) |
| 13 | colossus in play | 8 bits, Colossus |
| 14 | attached point, state | 8 bits, SurfacePoint |
| 15 | attached point, words 0 to 2 | 3 x 32 bits |
| 16 | attached point, words 3 to 5 | 3 x 32 bits |
| 17 | ridden horse | 3 bits: owning slot of the horse, 7 none |
| 18 | down state | 3 bits (bit 0 down and can be revived, others 0) |
| 19 | bleed-out time | `f32` |
| 20 | revive hold time | `f32` |
| 21 | state flags | 16 bits (bit 0 visible, bit 1 demo motion, bit 2 sword beam on, bit 3 aiming, bit 4 fields 22 to 26 hold a horse, bit 5 this machine controls the colossus in field 13, bit 6 on that colossus: fields 11, 29 and 30 hold, bit 7 holds the grab button, bit 8 away: not in the host's game, and nothing else in the block holds, bit 9 the glider is open, bit 10 the torch in hand burns, bit 11 in water, others 0) |
| 22 | own horse position | `pos` |
| 23 | own horse orientation | `quat` |
| 24 | own horse motion | u16 MotionId, in that horse's own motion table |
| 25 | own horse motion frame | `frame` |
| 26 | own horse motion speed | `rate` |
| 27 | attached point, words 6 to 8 | 3 x 32 bits |
| 28 | attached point, words 9 and 10 | 2 x 32 bits |
| 29 | place on the body | `pos`, along the axes of the body node |
| 30 | turn on the body | `quat`, relative to the body node |
| 31 | masks and cloaks worn, horse colour, character | 7 bits: bit i is the game's item i + 1, masks 1 to 4 and cloaks 5 to 7; then 4 bits: the row of `horse_colour_backend.h`; then 1 bit: 0 Wander, 1 Mono |
| 32 | attribute of the ground | 2 x u32, the low one first: the collision attribute of what the player stands on or swims over, or its horse when it rides |
| 33 | object of the ground | 2 x u32: the name hash and the row of that game object's record, 0 none |

A player's machine owns that player's horse and sends it whether it is ridden or not.

### `ColossusState`

| # | field | encoding |
|---|---|---|
| 0 | colossus | 8 bits, Colossus |
| 1 | position | `pos` |
| 2 | orientation | `quat` |
| 3, 4 | motion | RecordKey: u32, u16 |
| 5 | motion frame | `frame` |
| 6 | motion speed | `rate` |
| 7 | blend-in | `f32`, the frames this motion blended in over |
| 8, 9 | control mode | RecordKey: u32, u16 |
| 10, 11 | brain mode | RecordKey: u32, u16 |
| 12 | mode entries | 16 bits: low byte counts the entries into a mode, bit 8 the mode's own motion has started, bit 9 broken for good (Who controls a colossus) |
| 13 | target | 3 bits: slot of the player it is after, 7 none |
| 14 | arena | 32 bits: for Barba bit i - 1 wall i is down; for Basaran one more than the frame the geysers are at, 0 not known; else 0 |
| 15 | part damage | u6 count P (0..63), then P x `f32`; written whole |
| 16 | added motions | u4 count, then for each place RecordKey (u32, u16; 0 none) and u8 how often one has started there; written whole |

Life is not sent: it is the colossus's full life less the damage of its parts.

## The host's game

Every player plays in the host's game. A guest gets the host's progress as a save holds it, with `World`, and from then
on every machine runs its own copy, which the messages below keep alike.

1. A guest wants the host's game when it connects, when the host has started another one (`Changed`), and when it has
   started one of its own. It sends `Ask` once it can enter: at the title's main list, or in play outside a scene, a
   menu or a fade.
2. The host answers with `Enter` once it is in play in the same sense, and its player stands, rides or swims. In a fight
   it sends the checkpoint of the fight's start, which Retry goes back to; else a checkpoint of that moment, so the
   guest starts where the host is. The host's own checkpoint stays as it was.
3. The guest enters at once: from the title as Load Game does, in play as a checkpoint is loaded. If it no longer can,
   it drops the message and asks again later, as the host will have gone on by then.

**The hub.** On each new connection the first `Ask` has flag bit 1: the guest wants a place to get ready in. The host
answers with the same flag and a checkpoint of its game with the player at the shrine and the colossus asleep. There the
guest is *apart*: it sends no snapshots and no events, drops those that come, and its game code sees nobody else. When
its player is ready it asks again without the flag. The `Enter` that answers ends the apartness as it arrives, so
nothing that follows it is lost.

**Masks and cloaks** only change how a player looks, unless the host lets them have their powers: flag bit 0 of `Enter`,
and of `Rules` when the host changes it. Each machine applies it to its own player.

A guest in the host's game cannot save it: praying still sets the checkpoint for Retry, but opens no menu, and after a
colossus there is no question. A guest who goes back to the title has left the host's game until its player asks for it
again in the window, or the host starts another.

When the host saves it sends `Saved` to every guest. One with `online_keep_save` puts it on its own card: over the save
whose hash is `replaces`, else in the first free slot. A copy its player has gone on from has another hash, so it is
left alone.

`image` is the block the game writes to a save (0x3C90 bytes). `pickups` is what co-op adds: the extra lizards and the
trees that grow fruit back (`coop_pickups::writeBlock`, 512 bytes).

## Who controls a colossus

One machine controls a colossus, its **owner**. It runs the brain and sends `ColossusState` each tick. On every
other machine the body is a **mirror**: it takes the owner's place, motion, mode, target and damage.

- `PlayerState` says which colossus a machine has in play (field 13) and whether it controls it (flag bit 5). A machine
  has the story's active colossus in play while its player is at the fight, the colossus lives, and no cutscene, menu or game over runs there.
- A machine takes a colossus that nobody controls. While a lower slot has it in play too, it waits 500 ms for that slot
  to take it.
- An owner keeps it until it is no longer in play there. Of two owners the lower slot stays. A scene in the middle of the
  fight, as when Dirge hits a wall, changes nothing, nor does the pause menu.
- The owner's colossus is after one player at a time: one on its body, then for 8 s whoever hit it, else the nearest,
  which changes only for one clearly nearer for a while. It asks of that player what it would ask of its own: fields 5,
  32 and 33 and the water flag answer for one who plays elsewhere.
- When the owner goes, the next one goes on from the state of its mirror. An owner that nothing was heard of for 1.5 s
  has gone too. If it comes back, the lower slot goes on, with the greater damage of the two on each part.
- A strike on a mirror goes to the owner as `Hit`. The owner replays it on its own body, and the damage comes back to
  all with the next snapshot. The damage is the striking player's.
- The extra sigils of Co-op Hard are triangles near a point of the body as it stands when the fight starts, so a player who
  walked in and one who was taken there would choose others. The owner sends its own with `Sigils` to each player who
  comes to the fight, and again when one finds its place later, and that machine moves them there.
- What broke for good before a player came (the armour of Gaius, Celosia and Cenobia, the weapon of Argus) breaks there
  once the owner's has been broken for 90 ticks and its own not.
- Barba breaks no wall on a mirror: the walls that are down at the owner's fall there, also for a player who comes later.
  Basaran's geysers are one animation in a loop, and a mirror more than 2 of its frames off takes the owner's.
- The owner tells of the death with `KillReward`. From then on every machine plays the death for its own player. A
  player away from the fight gets the reward and the return to the shrine at once, without the scene.

These rules do not depend on the number of players.

## Reviving

A player's own machine decides over its down, as over its life. It says so in fields 18 to 20: that the player lies there
and can be revived, the seconds left, and how long the revive has been held. Every other machine shows the player down
and lets its own player pray beside it. A machine whose player holds the grab button says so with flag bit 7. The downed
player's machine counts the hold of a standing player within reach, and gets its player up after 2 seconds.

The last player to fall has nobody to wait for: its game is over at once. The others lie until their time runs out, and
that player can come back with Retry and revive them.

## Fruit and lizard tails

Every machine keeps its own eaten flags, as its save holds them. No machine decides for another:

- The eater's machine sets its flag, gives its player what the food gives, and sends `Pickup`.
- A machine where that flag is not set yet sets it, takes the thing out of its world and gives its player the same max
  HP and grip. What the food refills is the eater's alone.
- A machine where the flag is set already does nothing: its player had it before. So two players who bite the same fruit
  at once each gain once, and a player with another save neither loses nor doubles anything.

A tail's index is the lizard's flag id. From 64 on it is one of the extra lizards of co-op, by its row in
`coop_pickups_data.h`, as a machine gives these a flag id only once their area was near.

### The garden's fruit

The fruit of the garden is the one food that lowers a player's maximums, so its `Pickup` has a negative max HP. It is
each player's own: no other machine takes it. Once the tenth colossus has fallen the host counts who has eaten one since,
among the players in its game, and tells all with `Pickup` kind 2. When every one of at least two has, it sends kind 3,
and each machine gives its player the glider (the parachute cloth, omake flag 24), switched on.

## Scenes

Every machine plays a colossus's scenes itself, with its own player in them, and says with `Scene` when one starts, is
skipped or ends.

- **Entrance.** Its start calls every player whose story is at that colossus and who has not seen the entrance. One who
  does not start the fight within 1 s is brought there by the game's own jump to a colossus, as Retry does. A machine in
  a menu, in another scene or with a downed player answers when that is over, for up to 60 s.
- **Death.** It follows from `KillReward`, so it needs no call.
- **Return to the shrine.** A player away from the fight goes there when the first of the others does, or after 120 s.
  Behind the save question a machine says that it is ready, and waits up to 30 s for the others who return.
- **Skip and end.** The entrance and the scene at the shrine end for all: at once when a player skips one, and at most
  5 s after the first player's has ended. The receiver presses Start for its player, the game's own skip.

The ending is each machine's own.

## Events (`aom-rel`)

Fixed records. The reliable ordered channel delivers
each once and in order, so events carry no sequence.

| type | name | direction | body |
|---|---|---|---|
| 0x20 | Hit | attacker's machine -> host -> owner of the colossus | u8 attacker slot, u8 colossus, u8 part (0xFF none), u8 weapon type, u8 kills outright, f32 attack parameter, f32 damage, SurfacePoint |
| 0x21 | Pickup | eater -> host -> all others | u8 slot, u8 kind (0 fruit, 1 lizard tail; from the host 2 the garden's fruit: `group` of `index` players have eaten, 3 all have), u16 group (tree or area), u8 index, f32 max HP, f32 max grip |
| 0x23 | ReviveProgress | reviver -> host -> revived | u8 reviver slot, u8 revived slot, f32 hold seconds, u8 done |
| 0x24 | KillReward | owner of the colossus -> host -> all others | u8 owner slot, u8 colossus, u8 flags (0) |
| 0x25 | Scene | a player's machine -> host -> all others | u8 slot, u8 kind (1 entrance, 2 death, 3 return to the shrine, 4 scene at the shrine), u8 colossus, u8 phase (0 starts, 1 skipped, 2 ends, 3 ready) |
| 0x28 | World | guest -> host (Ask); host -> a guest (Enter) or all (Changed, Saved) | u8 kind (0 Ask, 1 Changed, 2 Enter, 3 Saved, 4 Rules), u8 flags (bit 0 powers, bit 1 hub), u32 `replaces`, u16 size and bytes of `image`, u16 size and bytes of `pickups` |
| 0x29 | Voice | a player's machine -> host -> all others | u8 slot, u32 the sound's sheet (its name's hash), u16 row |
| 0x2A | Sigils | owner of the colossus -> (host ->) a player at the fight | u8 owner slot, u8 colossus, u8 sigils (up to 4), then for each u16 count (up to 256) and that many u32 collision triangles, the nearest first |
| 0x2B | Rush | a player's machine -> host -> all others, once a second and at each change | u8 slot, u8 flags (bit 0 a run goes on, bit 1 its player stands, bit 2 at the game-over screen, bit 3 past its colossus's entrance), u8 the run's number (the host's count), u8 mode (0 Normal, 1 Hard), u8 colossus, u8 colossi down, u8 the host's `World` flags, 16 x f32 seconds of each fight (0 none) |
| 0x2C | Pause | a player's machine -> host -> all others; the host again once a second while it holds | u8 slot, u8 on (1 paused, 0 goes on), u8 serial: the higher counts, of two alike the lower slot's |

Hit, Pickup, KillReward, Scene, World, Voice, Sigils, Rush and Pause are in use. ReviveProgress is fixed here so both ends agree on their bytes.

## Version history

- 1: first version (step 2: transport, session, codec; nothing wired to the game).
- 20: up to four players in the host's game (2 to 19 were steps on the way, in no release).
