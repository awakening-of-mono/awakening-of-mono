-- The player probe: logs the player's ability numbers as the game holds
-- them and proves the player table against the game's own state, headless, from a New Game on the field east of the
-- shrine. Each part measures the game's behaviour with its own value, then with the mod's, then after player.reset:
--   runs        two windows of the pad script's stick (run with AOM_PAD_SCRIPT=...,4200:ly=0:300,4800:ly=0:300),
--               the second with run_speed 2;
--   grip        drain and recovery under player_SetGripDamage(-1) (the game's own grip-damage path), grip_max;
--   falls       a drop of 20 above the ground, fall_damage_min under and over it;
--   jumps       triangle held 30 ticks, jump_height 4;
--   arrows      the bow at full draw after each camera turn of plan.turns (pad rx at those ticks): speed, range, fall;
--   arrow_fall  bow_range 0.1, so the arrow falls from its first frame: the game's fall, arrow_gravity 100, reset;
--   charges     the bow drawn 70 ticks: bow_charge_time and sword_charge_time;
--   damage      calcDamageClassWeightOutput's harpoon weight, harpoon_damage 2;
--   items       give, equip, take, a worn mask's damage weight, a checkpoint save's image against the live bits, reset.
-- Test aids, all listed in the write-up: colossus.place_player, setPlayerGrip and setPlayerHp refills, colossus.press.
local tick = 0
-- data/plan.json: {"parts": [...], "turns": [...]} runs only those parts; no parts list runs every part.
local plan = json.load("plan.json") or {}
local function part(name)
    if not plan.parts then return true end
    for _, p in ipairs(plan.parts) do if p == name then return true end end
    return false
end

local function say(fmt, ...)
    log.info(string.format("[player-probe] " .. fmt, ...))
end
local function wait(n)
    for _ = 1, n do coroutine.yield() end
end
local function pl()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, mode = mode, hp = hp, grip = grip }
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end
local function steadyPlay(n)
    local steady = 0
    while steady < n do
        local p = pl()
        local playing = u32("vschedGameTimeExec") == 1 and u32("__gameMode") & 1 == 0
        steady = (playing and p and p.mode == "DEFAULT" and p.hp > 0) and steady + 1 or 0
        coroutine.yield()
    end
end
local groundY
local function goTo(x, z, maxTicks)
    for i = 1, maxTicks or 900 do
        colossus.place_player(x, 400, z, 0)
        coroutine.yield()
        if i >= 30 and colossus.terrain(0, x, z) then
            for _ = 1, 60 do
                colossus.place_player(x, 400, z, 0)
                coroutine.yield()
            end
            local y = colossus.terrain(0, x, z)
            if y then
                colossus.place_player(x, y + 1.5, z, 0)
                return y
            end
        end
    end
    return nil
end

local fails = 0
local function check(label, ok, detail)
    if not ok then fails = fails + 1 end
    say("%s: %s%s", label, ok and "PASS" or "FAIL", detail and (" (" .. detail .. ")") or "")
end
local function near(a, b, tol) return a ~= nil and b ~= nil and math.abs(a - b) <= tol end

local function playerObj()
    return game.call.SCRGetFirstObj(struct.address(cell.gcGlobalVar, "playerGroup"))
end

local NAMES = { "grip_max", "hp_max", "grip_drain", "grip_recover", "grip_empty_wait", "breathless_hp",
    "sword_charge_time", "bow_charge_time", "jump_charge_time", "fall_damage_min", "fall_damage_max", "hp_regen", "hp_regen_delay", "bow_speed",
    "bow_range", "harpoon_speed", "harpoon_range", "explosive_speed", "explosive_range", "arrow_gravity", "jump_height",
    "motion_speed", "run_speed", "climb_speed", "sword_damage", "bow_damage", "harpoon_damage", "explosive_damage" }
local defaults
local function dump(label)
    local v = player.get()
    local parts = {}
    for _, n in ipairs(NAMES) do parts[#parts + 1] = string.format("%s=%.4g", n, v[n]) end
    say("%s: %s | hp %.2f grip %.2f mode %s", label, table.concat(parts, " "), v.hp or -1, v.grip or -1, v.mode or "?")
    return v
end
local function sameAsDefaults(label)
    local v = player.get()
    local bad = {}
    for _, n in ipairs(NAMES) do
        if not near(v[n], defaults[n], 1e-4) then bad[#bad + 1] = string.format("%s %.4g vs %.4g", n, v[n], defaults[n]) end
    end
    check(label, #bad == 0, #bad == 0 and "every value is the game's again" or table.concat(bad, ", "))
end
local function itemsLine(label)
    local parts = {}
    for _, it in ipairs(player.items()) do
        parts[#parts + 1] = string.format("%s(%d)%s%s%s%s", it.name, it.number, it.owned and " own" or "",
            it.equipped and " eq" or "", it.held and " held" or "", it.by and (" by " .. it.by) or "")
    end
    say("%s: %s", label, table.concat(parts, ", "))
end
local function item(name)
    for _, it in ipairs(player.items()) do if it.name == name then return it end end
end

-- ---------------------------------------------------------------- runs (pad-script windows)
local function runWindow(at, label)
    while tick < at - 20 do coroutine.yield() end
    local samples = {}
    for _ = 1, 340 do
        local p = pl()
        samples[#samples + 1] = { t = tick, x = p.x, z = p.z, mode = p.mode }
        coroutine.yield()
    end
    -- the speed over the window's ticks in RUN, between its first and last RUN sample
    local first, last, n
    for i, s in ipairs(samples) do
        if s.mode == "RUN" then
            first = first or i
            last = i
        end
    end
    if not first or last - first < 60 then
        say("%s: no steady run (modes %s .. %s)", label, samples[1].mode, samples[#samples].mode)
        return nil
    end
    local a, b = samples[first + 20], samples[last - 5]
    local d = math.sqrt((b.x - a.x) ^ 2 + (b.z - a.z) ^ 2)
    local speed = d / (b.t - a.t)
    say("%s: RUN ticks %d..%d, %.3f units over %d ticks = %.4f a tick", label, samples[first].t, samples[last].t, d,
        b.t - a.t, speed)
    return speed
end

-- ---------------------------------------------------------------- grip
local function gripPhase(label, drainTicks, recoverTicks)
    local obj = playerObj()
    game.call.setPlayerGrip(game.call.getPlayerMaxGrip())
    wait(20)
    local g0 = player.get().grip
    for _ = 1, drainTicks do
        game.call.player_SetGripDamage(-1.0, obj)
        coroutine.yield()
    end
    wait(1)
    local g1 = player.get().grip
    wait(recoverTicks)
    local g2 = player.get().grip
    say("%s: grip %.3f -> %.3f after %d ticks of grip damage -1 (%.4f a tick), -> %.3f after %d ticks (+%.4f a tick), max %.1f",
        label, g0, g1, drainTicks, (g0 - g1) / drainTicks, g2, recoverTicks, (g2 - g1) / recoverTicks,
        game.call.getPlayerMaxGrip())
    return (g0 - g1) / drainTicks, (g2 - g1) / recoverTicks
end

-- ---------------------------------------------------------------- falls
local function fallFrom(h, label)
    game.call.setPlayerHp(player.get().hp_max)
    wait(30)
    local hp0 = player.get().hp
    local x, z = 150, -294
    colossus.place_player(x, groundY + h, z, 0)
    local landed = false
    local modes = {}
    for _ = 1, 400 do
        coroutine.yield()
        local p = pl()
        if #modes == 0 or modes[#modes] ~= p.mode then modes[#modes + 1] = p.mode end
        if p.y < groundY + 0.6 and (p.mode == "DEFAULT" or p.mode == "RUN") then
            landed = true
            break
        end
    end
    wait(20)
    local hp1 = player.get().hp
    say("%s: dropped %.1f, landed %s, modes %s, hp %.2f -> %.2f (lost %.2f)", label, h, tostring(landed),
        table.concat(modes, ">"), hp0, hp1, hp0 - hp1)
    steadyPlay(30)
    return hp0 - hp1
end

-- ---------------------------------------------------------------- jumps
local function jump(label)
    steadyPlay(30)
    local y0 = pl().y
    colossus.press("triangle", 30)
    local top, modes = y0, {}
    for _ = 1, 120 do
        coroutine.yield()
        local p = pl()
        if p.y > top then top = p.y end
        if #modes == 0 or modes[#modes] ~= p.mode then modes[#modes + 1] = p.mode end
    end
    say("%s: rise %.4f (y %.3f -> top %.3f), modes %s", label, top - y0, y0, top, table.concat(modes, ">"))
    return top - y0
end

-- ---------------------------------------------------------------- arrows
local function shoot(label, drawTicks, follow)
    steadyPlay(20)
    local before = #player.arrows()
    colossus.press("square", drawTicks)
    local power
    for _ = 1, drawTicks - 2 do
        coroutine.yield()
        power = game.call.getNowPowerRatio()
    end
    local arrow
    for _ = 1, 60 do
        coroutine.yield()
        local list = player.arrows()
        for _, a in ipairs(list) do
            if a.state == 0 and a.age < 0.5 then arrow = a end
        end
        if arrow then break end
    end
    if not arrow then
        say("%s: no arrow (arrows before %d, now %d, weapon %d)", label, before, #player.arrows(),
            game.call.getSelectWeapon())
        return nil
    end
    local start = arrow
    say("%s: shot after %d ticks of draw, power ratio while drawn %.4f, arrow power %.4f straight %.3f s speed %.3f",
        label, drawTicks, power or -1, arrow.power, arrow.straight,
        math.sqrt(arrow.vx ^ 2 + arrow.vy ^ 2 + arrow.vz ^ 2))
    if not follow then
        wait(60)
        return { power = arrow.power }
    end
    local dropAt, last, vys = nil, arrow, {}
    for _ = 1, 600 do
        coroutine.yield()
        local found
        for _, a in ipairs(player.arrows()) do
            if math.abs(a.x - last.x) < 6 and math.abs(a.z - last.z) < 6 and math.abs(a.y - last.y) < 6 then found = a end
        end
        if not found then break end
        if found.dropping and not dropAt then dropAt = found end
        if found.dropping and found.state == 0 then vys[#vys + 1] = { age = found.age, vy = found.vy } end
        last = found
        if found.state ~= 0 then break end
    end
    local function hd(a) return math.sqrt((a.x - start.x) ^ 2 + (a.z - start.z) ^ 2) end
    -- An arrow's age counts the animation step and its velocity falls by the game step; the animation clock runs at
    -- (int)(currentGameAnimeTimeScaleRatio * 256) / 256 of the game's (0.9: 230/256), so the age is put back in game
    -- seconds before the fall is read.
    local animeRate = math.floor(cell.gcGlobalVar.currentGameAnimeTimeScaleRatio * 256) / 256
    local g = nil
    if #vys >= 4 then
        local a, b = vys[2], vys[#vys - 1]
        g = (a.vy - b.vy) / ((b.age - a.age) / animeRate)
    end
    say("%s: straight to %.3f units (age %.3f), stopped at %.3f units (age %.3f, state %d), y %.3f -> %.3f, fall %s units/s^2",
        label, dropAt and hd(dropAt) or -1, dropAt and dropAt.age or -1, hd(last), last.age, last.state, start.y, last.y,
        g and string.format("%.3f", g) or "?")
    wait(30)
    return { power = start.power, straight = dropAt and hd(dropAt), total = hd(last), gravity = g,
        speed = math.sqrt(start.vx ^ 2 + start.vy ^ 2 + start.vz ^ 2) }
end

local function selectWeapon(w)
    for _ = 1, 8 do
        if game.call.getSelectWeapon() == w then break end
        colossus.press("right", 2)
        wait(60)
    end
    say("weapon in hand %d", game.call.getSelectWeapon())
end
-- ---------------------------------------------------------------- damage weight
local function harpoonWeight(label)
    local obj = playerObj()
    local work = game.call.GetSCRCharaAIWorkPtr(obj)
    local rec = mem.read_u32(work + 0x184)
    local keep = mem.read_u32(rec + 0x10)
    local w = game.call.calcDamageClassWeightOutput(obj, rec, 2, rec + 0x10)
    local out = mem.read_f32(rec + 0x10)
    mem.write_u32(rec + 0x10, keep)
    say("%s: calcDamageClassWeightOutput(kind 2, field +0xC %.3f) = %.4f, cap %.3f, to-boss ratio %.4f", label,
        mem.read_f32(rec + 0xC), w, out, game.call.gStatGetPlayerAccessoriesDamgeRaitoToBoss())
    return w
end

-- ---------------------------------------------------------------- the checkpoint image
local function imageBits(flag)
    local block = mem.cell_info("omakeStat").address
    local getOff = mem.cell_info("omakeGetFlags").address - block
    local selOff = mem.cell_info("omakeSelectFlags").address - block
    local image = mem.cell_info("checkpointSaveImage").address + 0x3C20
    local function bit(a) return (mem.read_u8(a + (flag >> 3)) >> (flag & 7)) & 1 end
    return bit(image + getOff), bit(image + selOff), bit(block + getOff), bit(block + selOff)
end
local function imageGripMax()
    local table_ = u32("gameFWorkTable")
    local work = mem.cell_info("gameWork").address
    local off = table_ + 12 * 4 - work
    if off < 0 or off >= 0x68 then return nil end
    return mem.read_f32(mem.cell_info("checkpointSaveImage").address + 0x64 + off)
end

local function main()
    local p0
    repeat
        steadyPlay(120)
        p0 = pl()
    until ((p0.x + 300) ^ 2 + (p0.z + 278) ^ 2) < 400 ^ 2
    say("STAGE in-play tick=%d", tick)
    defaults = dump("game values")
    itemsLine("game items")

    groundY = goTo(150, -294, 3600)
    assert(groundY, "no ground at the field spot")
    steadyPlay(60)
    say("STAGE field tick=%d ground %.3f", tick, groundY)

    if part("runs") then
        local r1 = runWindow(4200, "run (game)")
        player.set("run_speed", 2)
        local r2 = runWindow(4800, "run (run_speed 2)")
        player.reset("run_speed")
        check("run_speed 2 doubles the run", r1 and r2 and near(r2 / r1, 2, 0.25),
            string.format("%.4f -> %.4f a tick", r1 or -1, r2 or -1))
        groundY = goTo(150, -294, 900)
        steadyPlay(60)
    end

    if part("grip") then
        local d1, rc1 = gripPhase("grip (game)", 40, 60)
        player.set({ grip_drain = 2, grip_recover = 3 })
        local d2, rc2 = gripPhase("grip (drain 2, recover 3)", 40, 60)
        check("grip_drain 2 doubles the loss", near(d2, 2 * d1, 0.05 * math.abs(d1) + 1e-3),
            string.format("%.4f -> %.4f a tick", d1, d2))
        check("grip_recover 3 triples the recovery", rc1 > 0 and near(rc2, 3 * rc1, 0.1 * rc1 + 1e-3),
            string.format("%.4f -> %.4f a tick", rc1, rc2))
        player.reset("grip_drain")
        player.reset("grip_recover")
        player.set("grip_max", 300)
        wait(2)
        check("grip_max sets the game's max grip", near(game.call.getPlayerMaxGrip(), 300, 1e-3),
            string.format("getPlayerMaxGrip %.2f", game.call.getPlayerMaxGrip()))
        local d3 = gripPhase("grip (max 300)", 40, 1)
        check("the same loss a tick out of a bigger gauge", near(d3, d1, 0.05 * math.abs(d1) + 1e-3),
            string.format("%.4f a tick, %.2f of 300", d3, player.get().grip))
        player.reset("grip_max")
        wait(2)
        check("grip_max back", near(game.call.getPlayerMaxGrip(), defaults.grip_max, 1e-3),
            string.format("%.2f", game.call.getPlayerMaxGrip()))
    end

    if part("falls") then
        groundY = goTo(150, -294, 900)
        local f1 = fallFrom(20, "fall (game)")
        player.set("fall_damage_min", 25)
        local f2 = fallFrom(20, "fall (fall_damage_min 25)")
        player.reset("fall_damage_min")
        player.set("fall_damage_max", 30)
        local f3 = fallFrom(20, "fall (fall_damage_max 30)")
        player.reset("fall_damage_max")
        -- the fall the game measured, from the game's formula: lost = 100 (h - min) / (max - min)
        local h1 = defaults.fall_damage_min + f1 / 100 * (defaults.fall_damage_max - defaults.fall_damage_min)
        local h3 = defaults.fall_damage_min + f3 / 100 * (30 - defaults.fall_damage_min)
        say("falls: the game's formula gives a fall of %.2f (game values) and %.2f (max 30)", h1, h3)
        check("a 20 drop hurts", f1 > 10 and f1 < 40, string.format("%.2f", f1))
        check("fall_damage_min 25 spares a 20 drop", near(f2, 0, 0.05), string.format("%.2f", f2))
        check("fall_damage_max 30 hurts more", f3 > 1.6 * f1, string.format("%.2f -> %.2f", f1, f3))
    end

    if part("jumps") then
        groundY = goTo(150, -294, 900)
        local j1 = jump("jump (game)")
        player.set("jump_height", 4)
        local j2 = jump("jump (jump_height 4)")
        player.reset("jump_height")
        local j3 = jump("jump (reset)")
        check("jump_height 4 raises the jump", j2 > 2.5 * j1, string.format("%.4f -> %.4f, reset %.4f", j1, j2, j3))
        check("jump back after reset", near(j3, j1, 0.1 * j1 + 0.02), string.format("%.4f vs %.4f", j3, j1))
    end

    if part("arrows") then
        groundY = goTo(150, -294, 900)
        steadyPlay(30)
        selectWeapon(4)
        -- The camera aims the bow. The pad script turns it (rx) at each of plan.turns; the slot after a turn shoots
        -- at the game's values, and when that arrow flies clear (over 30 units) a second shot with the mod's.
        local s1, s2
        for i, at in ipairs(plan.turns or {}) do
            while tick < at + 100 do coroutine.yield() end
            local s = shoot(string.format("shot (game, after turn %d)", i), 120, true)
            if s and s.total > 30 then
                s1 = s
                player.set({ bow_speed = 400, bow_range = 100, arrow_gravity = 4 })
                s2 = shoot("shot (speed 400, range 100, gravity 4)", 120, true)
                player.reset("bow_speed")
                player.reset("bow_range")
                player.reset("arrow_gravity")
                break
            end
        end
        if s1 and s2 then
            check("bow_speed 400 doubles the arrow's speed", near(s2.speed, 2 * s1.speed, 0.05 * s1.speed),
                string.format("%.3f -> %.3f", s1.speed, s2.speed))
            check("the game's own fall measured", s1.gravity and near(s1.gravity, 14.7, 0.5), tostring(s1.gravity))
            check("arrow_gravity 4 is the fall measured", s2.gravity and near(s2.gravity, 4, 0.3), tostring(s2.gravity))
            check("bow_range 100 at bow_speed 400 keeps the straight flight's time", s2.straight and s1.straight and
                near(s2.straight, 2 * s1.straight, 0.1 * s1.straight),
                string.format("%s -> %s units", tostring(s1.straight), tostring(s2.straight)))
        else
            check("arrows shot", false, "no arrow to measure")
        end
    end

    -- At this spot the ground rises along the camera's heading, so a level shot at the game's range meets it about
    -- 8 units out, before it falls. With bow_range 0.1 the arrow falls from its first frame, so its fall is measured in
    -- that flight.
    if part("arrow_fall") then
        groundY = goTo(150, -294, 900)
        steadyPlay(30)
        selectWeapon(4)
        player.set("bow_range", 0.1)
        local f1 = shoot("short shot (bow_range 0.1, the game's fall)", 120, true)
        player.set("arrow_gravity", 100)
        local f2 = shoot("short shot (bow_range 0.1, arrow_gravity 100)", 120, true)
        player.reset("arrow_gravity")
        local f3 = shoot("short shot (bow_range 0.1, arrow_gravity reset)", 120, true)
        player.reset("bow_range")
        check("the game's own fall measured", f1 and f1.gravity and near(f1.gravity, 14.7, 1.0),
            tostring(f1 and f1.gravity))
        check("arrow_gravity 100 is the fall measured", f2 and f2.gravity and near(f2.gravity, 100, 5),
            tostring(f2 and f2.gravity))
        check("the game's fall after reset", f3 and f3.gravity and near(f3.gravity, 14.7, 1.0),
            tostring(f3 and f3.gravity))
    end

    if part("charges") then
        selectWeapon(4)
        local c1 = shoot("draw 70 (game)", 70, false)
        player.set("bow_charge_time", 0.3)
        local c2 = shoot("draw 70 (bow_charge_time 0.3)", 70, false)
        player.reset("bow_charge_time")
        player.set("sword_charge_time", 0.3)
        local c3 = shoot("draw 70 (sword_charge_time 0.3)", 70, false)
        player.reset("sword_charge_time")
        if c1 and c2 and c3 then
            check("bow_charge_time 0.3 quickens the draw", c2.power > 1.5 * c1.power,
                string.format("%.4f -> %.4f", c1.power, c2.power))
            check("sword_charge_time leaves the bow", near(c3.power, c1.power, 0.05 * c1.power + 1e-3),
                string.format("%.4f vs %.4f", c3.power, c1.power))
        end
    end
    sameAsDefaults("values after the resets")

    if part("damage") then
        local w1 = harpoonWeight("weight (game)")
        player.set("harpoon_damage", 2)
        local w2 = harpoonWeight("weight (harpoon_damage 2)")
        player.reset("harpoon_damage")
        check("harpoon_damage 2 doubles the weight", near(w2, 2 * w1, 1e-3), string.format("%.4f -> %.4f", w1, w2))
    end
    if not part("items") then
        say("STAGE done tick=%d fails=%d", tick, fails)
        return
    end
    local w1 = harpoonWeight("weight (game, before the items)")

    -- items
    itemsLine("items before")
    player.give("strength_mask")
    player.equip("strength_mask")
    player.give("sun_sword")
    player.equip("sun_sword")
    player.take("sword")
    player.set("grip_max", 300)
    wait(240)
    itemsLine("items given")
    local m, s, w = item("strength_mask"), item("sun_sword"), item("sword")
    check("strength_mask owned and worn", m.owned and m.equipped)
    check("sun_sword owned and in the cycle", s.owned and s.equipped)
    check("sword taken", not w.owned and not w.equipped)
    local w3 = harpoonWeight("weight (strength_mask worn)")
    check("the worn mask raises the game's damage weight", w3 > w1 * 1.1, string.format("%.4f -> %.4f", w1, w3))
    -- gStatCheckPointSave's own save of the story (its SaveLayoutObjGroupAllGeo can yield, so game.call refuses the
    -- whole): gStatCheckPointSaveCore with the arguments it passes, the segment variation and whether a horse exists.
    local horse = game.call.SCRGetFirstObj(struct.address(cell.gcGlobalVar, "horseGroup"))
    game.call.gStatCheckPointSaveCore(game.call.stagemanager_getSegmentVariation(), horse ~= 0 and 1 or 0)
    for _, f in ipairs({ { "strength_mask", 2 }, { "sun_sword", 22 }, { "sword", 21 } }) do
        local ig, is, lg, ls = imageBits(f[2])
        say("checkpoint image %s (%d): image get %d select %d, live get %d select %d", f[1], f[2], ig, is, lg, ls)
    end
    local ig2, is2 = imageBits(2)
    local ig22 = imageBits(22)
    local ig21, is21 = imageBits(21)
    check("the save keeps the story's items", ig2 == 0 and is2 == 0 and ig22 == 0 and ig21 == 1 and is21 == 1)
    local imax = imageGripMax()
    check("the save keeps the story's grip_max", imax and near(imax, defaults.grip_max, 1e-3),
        string.format("image %s, live %.2f", tostring(imax), game.call.getPlayerMaxGrip()))
    m = item("strength_mask")
    check("the live items still the mod's after the save", m.owned and m.equipped and not item("sword").owned)
    local n = player.reset()
    wait(240)
    itemsLine("items after reset")
    m, s, w = item("strength_mask"), item("sun_sword"), item("sword")
    check("reset gives the story's items back", not m.owned and not m.equipped and not s.owned and w.owned and w.equipped,
        string.format("%d reset", n))
    local w4 = harpoonWeight("weight (after reset)")
    check("the damage weight back", near(w4, w1, 1e-3), string.format("%.4f vs %.4f", w4, w1))
    sameAsDefaults("values after reset")
    say("STAGE done tick=%d fails=%d", tick, fails)
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
