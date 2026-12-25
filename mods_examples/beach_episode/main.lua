-- Beach Episode: a swimming pond by the big tree on the low mound north of the shrine. A rope hangs from the tree's
-- east limb over the mound's east bank; below it a pond is dug into the map's own ground. Run along the mound top,
-- jump and hold the grab button to catch the rope (it swings from the jump and your weight; you do not steer it), let
-- go at the far end of the swing and drop into the water, swim, push the beach ball floating there, walk out up the
-- shore to the east and lie down on the beach lounger there with the action button, beside its umbrella.
--
-- All of it is this mod's, built from the player's own game files by make_mod.py into six asset groups:
--   rope     the rope (import/beach_rope.glb, tools/make_rope_gltf.py), spawned as a colossus with no fight, held up
--            by its root at the limb; its import map puts the game's cloth chain on its bones, and `weight` makes the
--            chain carry the player while he holds it.
--   pond     map chip 33,29's own ground with the pond dug into it (tools/dig_chip_pond.py, the recipe
--            data/pond.json): both detail models, served with terrain.replace, and the dug collision (EPISODE_POND)
--            standing in for the game's ground under the chip while it is near. A water body of the `water` table
--            fills it. Seaweed, leaves on the water and two fern bushes (data/plants.json) are part of the detail
--            models: drawn only, nothing collides with them.
--   water    the water's surface (EPISODE_WATER): the pond's outline, which the body scales over it, with Avion's lake
--            material (the game's water colour, its scrolling ripples and the fourth ripple layer, at the game's
--            scale; `lake = "avion"` keeps their textures loaded here) and the reflection of the lakes.
--   ball     the beach ball's model (import/beach_ball.glb), floating in the pond: the `ball` table's.
--   lounger  the beach lounger (import/lounger.glb, tools/make_lounger_gltf.py --yaw 270, its foot end to the west),
--            placed on the east shore with placed.add, and a rest spot on its seat: the action button beside it lays
--            the player down in the game's own sleep.
--   umbrella a beach umbrella (import/umbrella.glb, tools/make_umbrella_gltf.py --toward 0) planted beside the
--            lounger's head end on its north side, placed as made, its canopy leaning north; its pole collides.
-- And music by the pond, when you have the track (the README): make_mod.py --music copies your own download into
-- music/, and it fades in as you come near the pond and out as you leave, over the area's own ambience (the wind).
-- Every place below was measured on the map, not looked at: move them here, and
-- dig the pond again (data/pond.json, make_mod.py) for another outline.
local ROPE = {
    group = "rope", object = "BEACHROPE_P",
    -- The limb's tip, 0.15 inside the dug pond's lip on the mound's east bank (x -326.95 along the run's line). The
    -- rope (11 long, its tip at -2.45) reaches down to about the height a running jump down the bank takes off from.
    at = { x = -326.8, y = 8.7, z = 33.3 },
    weight = 40, -- the player's weight on the rope, in the rope's nodes (0: the rope ignores the player)
}
local CHIP = { x = 33, z = 29 } -- the map chip the pond is dug into (X -400..-300, Z 0..100)
-- The pond as data/pond.json digs it: its outline, the water's polygon, and the water's surface, 2.8 over its deepest
-- bed. x, z is the middle of the outline's box.
local POND
do
    local recipe = assert(json.load("pond.json"))
    local x0, x1, z0, z1 = math.huge, -math.huge, math.huge, -math.huge
    for _, p in ipairs(recipe.outline) do
        x0, x1, z0, z1 = math.min(x0, p[1]), math.max(x1, p[1]), math.min(z0, p[2]), math.max(z1, p[2])
    end
    POND = { x = (x0 + x1) / 2, z = (z0 + z1) / 2, y = recipe.surface, outline = recipe.outline }
end
-- The ball: floating in the deep west half, where a drop from the rope lands.
local BALL = { x = -321.5, z = 36.5, radius = 0.6, group = "ball", object = "EPISODE_BALL" }
-- The lounger on the east shore, its foot end toward the pond and the tree, right of the umbrella's pole as seen from
-- the pond; its height is the ground's under it. The rest spot is on its seat, where make_lounger_gltf.py prints it:
-- 0.384 east of its middle, 0.34 over the ground.
local LOUNGER = { x = -311.0, z = 32.5, group = "lounger", object = "EPISODE_LOUNGER" }
-- The umbrella: its pole 0.67 north of the lounger's side by its head end, out of the way of the rest spot's approach
-- from the south; placed as made (yaw 0), the model's canopy leaning to +z, north, away from the seat: the user's
-- choice in the game over the half turn that lowered it over the seat.
local UMBRELLA = { x = -310.3, z = 33.5, yaw = 0, group = "umbrella", object = "EPISODE_UMBRELLA" }
local NEAR, FAR = 150, 220 -- each piece is up while the player is this near it, and goes beyond FAR
-- The music: music/orchestral_beach (.mp3, .ogg or .wav). A circle round the rope's tree (trunk about -333.8, 31.5),
-- the pond, the lounger and the umbrella: it fades in once the player is `enter` from its middle and out once he is
-- past `leave` (a little wider, so the edge does not start and stop it). It is music.play's, so it plays over every
-- look (a zone's would give way to the pond's underwater look whenever the camera dips under its surface) and holds
-- while he rides in, swims, swings or rests. The track loops whole while he stays. The area's own ambience (the wind)
-- plays on under it, its streams the game's, at AMBIENT_UNDER_MUSIC of its level (music.ambient) while the music
-- plays: it dips over the music's fade in and comes back over its fade out.
local MUSIC = { track = "orchestral_beach", x = -322.0, z = 33.5, enter = 20, leave = 24, fade_in = 3, fade_out = 4,
    volume = 0.7 }
local AMBIENT_UNDER_MUSIC = 0.6 -- the wind's share of its level while the music plays (about -4 dB)

local rope            -- the rope's colossus handle, while up
local ropeRetry = 0
local chipAsked = false
local chipRefused = false -- the chip could not be replaced (another mod has it): no pond, the rest stays
local chipRetry = 0
local loungerSet, umbrellaSet, restSet = false, false, false
local loungerY           -- the ground's height under the lounger
local loungerRetry, loungerWarned = 0, false
local up = false      -- the water and the ball
local last            -- the ball's last place, kept while it is down
local tick, retryAt = 0, 0
local musicName       -- "beach_episode:orchestral_beach", converted now; nil without the file
local musicOn = false
local musicRetry, musicWarned = 0, false

do
    local ok, name = pcall(music.define, MUSIC.track)
    if ok then
        musicName = name
    else
        log.info("Beach Episode: no music by the pond (" .. tostring(name) .. "); the README tells how to add it")
    end
end

local function playerPlace()
    local ok, x, y, z, _, hp = pcall(colossus.player)
    if not ok then return nil end
    return x, y, z, hp
end

local function dist(x, z, p) return math.sqrt((x - p.x) ^ 2 + (z - p.z) ^ 2) end

-- The dug ground's collision stands (the chip's near layer is in): the ball has a bed to float over.
local function dugStanding()
    for _, c in ipairs(terrain.chips()) do
        if c.x == CHIP.x and c.z == CHIP.z and c.collision then return true end
    end
    return false
end

local function ropeTick(x, z)
    if rope then
        local st, why = colossus.state(rope)
        if st == "failed" or st == "gone" then
            if st == "failed" then log.warn("Beach Episode: the rope could not be made: " .. tostring(why)) end
            rope, ropeRetry = nil, tick + 600
        elseif st == "ready" then
            local chains = cloth.chains(rope)
            if chains[1] and cloth.chain_state(chains[1]).weight ~= ROPE.weight then
                cloth.chain_set(chains[1], { weight = ROPE.weight })
            end
            if dist(x, z, ROPE.at) > FAR then
                colossus.despawn(rope)
                rope = nil
            end
        end
        return
    end
    if tick < ropeRetry or dist(x, z, ROPE.at) > NEAR then return end
    local why
    rope, why = colossus.spawn { group = ROPE.group, object = ROPE.object, x = ROPE.at.x, y = ROPE.at.y,
        z = ROPE.at.z, follow = false, scale = 1, points = 1, feet = { 15 } }
    if not rope then
        log.warn("Beach Episode: the rope, not now: " .. tostring(why))
        ropeRetry = tick + 600
    end
end

local function pondTick(x, z)
    if not chipAsked and tick >= chipRetry then
        -- served from the next time the game streams the chip in, at each detail layer
        local ok, err = pcall(function()
            terrain.replace { x = CHIP.x, z = CHIP.z, group = "pond", model = "nmo/episode_pond_l0.nmo",
                collision = "EPISODE_POND", layers = { 0 } }
            terrain.replace { x = CHIP.x, z = CHIP.z, group = "pond", model = "nmo/episode_pond_l1.nmo",
                layers = { 1 } }
        end)
        if not ok then terrain.restore(CHIP.x, CHIP.z) end -- not half of it
        if not ok and not chipRefused then log.warn("Beach Episode: no pond for now: " .. tostring(err)) end
        chipAsked, chipRefused, chipRetry = ok, not ok, tick + 600
    end
    local d = dist(x, z, POND)
    if up then
        local s = ball.state("ball")
        if s then last = { x = s.x, y = s.y, z = s.z } end
        if d > FAR or not dugStanding() then
            ball.remove("ball")
            water.remove("pond")
            up = false
        end
        return
    end
    if tick < retryAt or d > NEAR or not dugStanding() then return end
    local ok, err = pcall(function()
        water.add("pond", { points = POND.outline, y = POND.y, bed = "lake",
            surface = { object = "EPISODE_WATER", group = "water", lake = "avion" } })
        ball.add("ball", { group = BALL.group, object = BALL.object, radius = BALL.radius,
            x = last and last.x or BALL.x, y = last and last.y or POND.y + BALL.radius, z = last and last.z or BALL.z })
    end)
    if ok then
        up = true
    else
        log.warn("Beach Episode: the pond, not now: " .. tostring(err))
        retryAt = tick + 600
    end
end

local function loungerTick()
    if loungerSet and umbrellaSet and restSet or tick < loungerRetry then return end
    -- on the dug ground, or the game's own when the chip is another mod's; not at once: just after a reload the old
    -- lounger and umbrella still stand, and would be measured as ground
    if tick < 30 or not (chipRefused or dugStanding()) then return end
    local world = creatures.state() -- unlocked once play runs in the world (not during the opening)
    if not world.active or world.locked then return end
    local why
    -- placed with the area round it each time the game streams it in; the spot is the host's from now on
    local function try(done, what, f)
        if done then return true end
        local ok, err = pcall(f)
        if not ok then why = what .. ": " .. tostring(err) end
        return ok
    end
    if not loungerY then
        local y = placed.ground(LOUNGER.x, LOUNGER.z, 40)
        if not y or y < -20 then return end -- its ground is not in yet
        loungerY = y
    end
    loungerSet = try(loungerSet, "the lounger", function()
        placed.add { object = LOUNGER.object, group = LOUNGER.group, x = LOUNGER.x, y = loungerY, z = LOUNGER.z }
    end)
    umbrellaSet = try(umbrellaSet, "the umbrella", function()
        placed.add { object = UMBRELLA.object, group = UMBRELLA.group, x = UMBRELLA.x,
            y = placed.ground(UMBRELLA.x, UMBRELLA.z, 40) or loungerY, z = UMBRELLA.z, rot = { 0, UMBRELLA.yaw, 0 } }
    end)
    restSet = loungerSet and try(restSet, "the lounger's rest spot", function()
        player.rest_spot("lounger", { x = LOUNGER.x + 0.384, y = loungerY + 0.34, z = LOUNGER.z, yaw = 270 })
    end)
    if why then
        if not loungerWarned then log.warn("Beach Episode: " .. why .. "; it is tried again") end
        loungerWarned, loungerRetry = true, tick + 600
    end
end

-- The music by distance from the circle's middle; x nil (no play now): off.
local function musicTick(x, z)
    if not musicName then return end
    local d = x and dist(x, z, MUSIC) or math.huge
    if musicOn and d > MUSIC.leave then
        pcall(music.stop, MUSIC.fade_out)
        pcall(music.ambient, 1, MUSIC.fade_out)
        musicOn = false
    elseif not musicOn and d <= MUSIC.enter and tick >= musicRetry then
        local ok, err = pcall(music.play, musicName, { volume = MUSIC.volume, fade = MUSIC.fade_in })
        if ok then
            pcall(music.ambient, AMBIENT_UNDER_MUSIC, MUSIC.fade_in)
            musicOn = true
        else
            if not musicWarned then log.warn("Beach Episode: the music, not now: " .. tostring(err)) end
            musicWarned, musicRetry = true, tick + 60
        end
    end
end

mod.on_tick(function()
    tick = tick + 1
    local x, _, z, hp = playerPlace()
    if not x or hp <= 0 then -- once play has begun (the title's attract demo is not play)
        musicTick(nil)
        return
    end
    ropeTick(x, z)
    pondTick(x, z)
    if dist(x, z, LOUNGER) < NEAR then loungerTick() end
    musicTick(x, z)
end)
