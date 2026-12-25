# Online co-op protocol

The wire format between Awakening of Mono instances in online co-op. Code: `src/kernel/platform/net_*_backend.*`.
Edit this file in place when the protocol changes, and raise `kProtocolVersion` with it.

**Protocol version: 1.**

## Transport

- WebRTC data channels (libdatachannel), DTLS over ICE/UDP. One peer connection per guest; guests
  connect only to the host (star). Slot 0 is the host, guests get slots 1..3.
- Two data channels per connection, both opened by the host side of the connection:
  - `aom-rel`: reliable, ordered. Session messages and events.
  - `aom-unrel`: unordered, no retransmits. Snapshots, snapshot acks, ping and pong.
- One data-channel message is one game message. The largest message is 16 KiB (the default
  SCTP limit of the two ends we ship); a sender never builds a larger one.
- Signaling (offer and answer) is outside this protocol. Descriptions are exchanged whole, with
  every candidate already gathered (no trickle). On one machine the two descriptions pass
  in-process or through two files; across the internet the signaling server carries them.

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
| version | u8 | protocol version (1) |
| type | u8 | message type, tables below |

A message whose version differs from the receiver's is dropped, except `Hello`, which the host
answers with `Welcome` result `VersionMismatch` so the guest can tell the player.

### Quantised fields (snapshots)

| name | bits | encoding |
|---|---|---|
| `pos` | 3 x 24 | signed, 1/256 unit per step: +-32768 units, 0.004 unit precision. The world is 10 x 10 areas of 600 units (x and z +-3000, measured from the stage layout); heights seen in play are -62..169 |
| `quat` | 2 + 3 x 15 | smallest three: index of the largest-magnitude component (made positive), then the other three in order, each signed, scaled by 16383 / (1/sqrt 2) |
| `bone` | 2 + 3 x 10 | smallest three as `quat`, 10 bits per component: 32 bits per bone |
| `offset` | 3 x 20 | signed, 1/1024 unit per step: +-512 units (a position relative to a bone) |
| `frame` | 20 | unsigned, 1/64 frame per step: up to 16383 frames |
| `rate` | 16 | signed, 1/1024 per step: +-32 (a motion speed) |
| `f32` | 32 | raw binary32 bits. Used for every value that feeds a game rule (HP, grip, ratios, timers), so both machines decide from the same number |
| `id` | 32 | a stable id, below |

### Stable ids

PS2 addresses never cross the network. An object is named by `StableId`:

| field | bits | meaning |
|---|---|---|
| stage | 16 | stage number the object was created from |
| index | 16 | index of the object within that stage's layout |

`0xFFFF:0xFFFF` is "none". A motion is a `MotionId` (u16, the motion's index in its character's
motion table; `0xFFFF` none). Each machine keeps its own table from stable id to its own object;
an id with no local object is ignored by the receiver.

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
smoothed value (1/8 of each new sample). A peer silent for 10 s is timed out.

## Snapshots (`aom-unrel`)

| type | name | direction | body |
|---|---|---|---|
| 0x10 | PlayerSnapshot | a player's machine -> host; host -> other guests (relayed) | u8 slot, u16 sequence, u16 baseline, bit-packed `PlayerState` |
| 0x11 | WorldSnapshot | host -> guests | u16 sequence, u16 baseline, bit-packed `WorldState` |
| 0x12 | SnapshotAck | receiver -> sender | u8 kind (0x10 or 0x11), u8 slot (0xFF for the world), u16 newest sequence decoded |

Sequences count up by one per snapshot, per sender, per stream, and wrap, skipping 0xFFFF. `baseline` is the
sequence the body is delta-coded against, or 0xFFFF for a full snapshot. The sender codes against
the newest snapshot the receiver has acknowledged that it still holds (it keeps the last 32); with
none it sends a full one. A receiver keeps the last 32 snapshots it decoded per stream; a body whose
baseline it no longer holds is dropped, and the next ack tells the sender which one to use. A
snapshot older than the newest decoded one is decoded (it may be a later baseline) but not applied.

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
| 11 | held item | 8 bits |
| 12 | grip flags | 2 bits (bit 0 edge, bit 1 hand) |
| 13 | attached object | `id` (none when not attached) |
| 14 | attached node | 8 bits |
| 15 | attached offset | `offset` |
| 16 | attachment state | 3 bits |
| 17 | ridden horse | 3 bits: owning slot of the horse, 7 none |
| 18 | down state | 3 bits (bit 0 down, bit 1 being held, bit 2 bleed-out expired) |
| 19 | bleed-out time | `f32` |
| 20 | revive hold time | `f32` |
| 21 | state flags | 16 bits (bit 0 visible, bit 1 demo motion, bit 2 sword beam on, bit 3 aiming, others 0) |

### `WorldState`

| # | field | encoding |
|---|---|---|
| 0 | game flow state | 4 bits |
| 1 | game mode | 8 bits |
| 2 | flags | 8 bits (bit 0 host paused, bit 1 fight active, bit 2 time attack) |
| 3 | segment variation | 8 bits |
| 4 | active colossus | 8 bits, 0xFF none |
| 5 | colossus id | `id` |
| 6 | colossus position | `pos` |
| 7 | colossus orientation | `quat` |
| 8 | colossus motion | u16 MotionId |
| 9 | colossus motion frame | `frame` |
| 10 | colossus life | `f32` |
| 11 | colossus max life | `f32` |
| 12 | part count P | 4 bits (0..15) |
| 13 | part damage | P x `f32` |
| 14 | bone count B | 8 bits (0..127); 0 when this guest is not near the colossus |
| 15 | bones | B bones, each with its own changed bit: one bit per bone, then the changed bones as `bone` |
| 16 | horse count H | 3 bits (0..4) |
| 17 | horses | H x { `id`, `pos`, `quat`, u16 MotionId, `frame`, 3 bits rider slot (7 none) }, each horse coded as one field |

Field 12, 14 and 16 are changed when the count differs from the baseline's. Fields 13 and 17 are
written whole, changed when the count differs or any element differs from the baseline's element of
the same index. Field 15 is the only nested delta: its changed bit says some bone changed (or the
count did), and the per-bone bits follow, one per bone of the new count; a bone beyond the
baseline's count is always changed. A count field left out keeps the baseline's count.

## Events (`aom-rel`)

Fixed records; the owner applies them (census section 6). The reliable ordered channel delivers
each once and in order, so events carry no sequence.

| type | name | direction | body |
|---|---|---|---|
| 0x20 | Hit | attacker's machine -> owner of the target | u8 attacker slot, id target, u8 part, u8 damage kind, f32 power ratio, f32 grip ratio, f32 accessory ratio, 3 x f32 hit point |
| 0x21 | PickupRequest | eater -> host | u8 slot, u8 kind (0 fruit, 1 lizard tail), u16 group (tree or area), u8 index |
| 0x22 | PickupGrant | host -> eater | u8 slot, u8 kind, u16 group, u8 index, u8 granted (0 refused, 1 granted) |
| 0x23 | ReviveProgress | reviver -> host -> revived | u8 reviver slot, u8 revived slot, f32 hold seconds, u8 done |
| 0x24 | KillReward | host -> owner | u8 slot, u8 colossus, u8 flags |
| 0x25 | FightStart | starter -> host -> all | u8 starter slot, u8 colossus |
| 0x26 | CutsceneStart | starter -> host -> all | u8 starter slot, u16 demo |
| 0x27 | CutsceneEnd | host -> all | u16 demo, `f32` x 3 place position, f32 place yaw |
| 0x28 | Save | host -> all | u8 slot that saved, u16 save point |

The events' game meaning (which hits count, what a kill reward holds) is wired in step 4; the
records are fixed here so both ends agree on their bytes.

## Version history

- 1: first version (step 2: transport, session, codec; nothing wired to the game).
