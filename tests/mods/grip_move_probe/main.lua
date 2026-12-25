-- Headless test of the grip-move example (mods_examples/grip_move)
-- on Dormin's body, from a New Game. groups/grip_move is written by tools/make_grip_move_mod.py.
--   off      gripping (GRIP2), the action button pressed: the game's own rows (none reads it), the motions seen;
--   climb    the stick held up for CLIMB ticks at climb_speed 1 and 2: the distance moved, the play ratio;
--   sword    square held while gripping: getNowPowerRatio each tick, sword_charge_time as the game's and 0.5;
--   jump     triangle held while gripping (the jump-up list): the same, jump_charge_time as the game's and 0.5;
--   on       player.motions with the group: the action button plays the mod's motion and the grip goes on;
--   again    player.motions(nil): the action button plays nothing again.
-- The game's GRIP2 control-mode row and its two lists are hashed in every phase. Test aids, all listed: colossus.spawn
-- (Dormin, stage 221, scale 3), colossus.place_player beside its body before each grab, setPlayerGrip refills before
-- each measure, colossus.press / colossus.sticks. Each stage logs "STAGE <name>"; the run ends with "STAGE done".
local tick = 0
local CLIMB = 90
local function say(fmt, ...) log.info(string.format("[gm-probe] " .. fmt, ...)) end
local function stage(name) say("STAGE %s tick=%d", name, tick) end
local function wait(n) for _ = 1, n do coroutine.yield() end end
local function me()
    local ok, x, y, z, yaw, hp, grip, mode = pcall(colossus.player)
    if not ok then return nil end
    return { x = x, y = y, z = z, yaw = yaw, hp = hp, grip = grip, mode = mode }
end
local function u32(name) return mem.read_u32(mem.cell_info(name).address) end

local ccAddr
local function cc()
    local obj = game.call.SCRGetFirstObj(struct.address(cell.gcGlobalVar, "playerGroup"))
    if obj == nil or obj == 0 then return nil end
    ccAddr = struct.address(struct.ScriptCharObj(obj).scriptCharacter20.character70)
    return ccAddr
end
local function curMotion() return cc() and mem.read_u32(ccAddr + 0x1C0) or 0 end
local function playRatio() return cc() and mem.read_f32(ccAddr + 0x524) or 0 end

-- A row's packed back-reference: the sheet header is back bytes before the word.
local function sheetOf(ref)
    local w = mem.read_u32(ref)
    local back = w & 0x3FFFF
    if back == 0 then return nil end
    local base = mem.read_u32(ref - back)
    if base == 0 then return nil end
    return base, (w >> 18) & 0xFFF
end
local function hashWords(a, n, h)
    for i = 0, n - 1 do h = (h * 31 + mem.read_u32(a + 4 * i)) % 4294967296 end
    return h
end
-- The game's GRIP2 row (16 bytes) and the rows of the two lists it names (16 bytes each).
local gameRow
local function rowsHash()
    if not gameRow then return "no GRIP2 row seen" end
    local h = hashWords(gameRow, 4, 7)
    local parts = {}
    for _, off in ipairs({ 0, 4 }) do
        local base = sheetOf(gameRow + off)
        if base then
            local count, data = mem.read_u32(base + 0xC), mem.read_u32(base + 0x10)
            h = hashWords(data, count * 4, h)
            parts[#parts + 1] = string.format("+%d: %d rows at 0x%08x", off, count, data)
        end
    end
    return string.format("row 0x%08x hash %08x (%s)", gameRow, h, table.concat(parts, ", "))
end

-- Every judgement of an action-press condition row (kind 0x65) for the player, while `watchAction` is on.
local watchAction, actionJudged = false, {}
hook.observe("CheckControlDef", function(calls)
    if not watchAction or not ccAddr then return end
    for i = 1, #calls do
        local c = calls[i]
        if c.cc == ccAddr then
            local w = mem.read_u32(c.childRef)
            local back = w & 0x3FFFF
            local base = back ~= 0 and mem.read_u32(c.childRef - back) or 0
            if base ~= 0 then
                local row = mem.read_u32(base + 0x10) + ((w >> 18) & 0xFFF) * 0x30
                if mem.read_u32(row) == 0x65 then
                    local k = string.format("0x%08x=%s", row, tostring(c.ret))
                    actionJudged[k] = (actionJudged[k] or 0) + 1
                end
            end
        end
    end
end, 4096)

local function refill() game.call.setPlayerGrip(game.call.getPlayerMaxGrip()) end

local function held(h)
    local ok, on, g = pcall(colossus.player_on, h)
    return ok and on and g or nil
end

-- Beside the body at a level ray's hit, in the air with grab held, until the player holds the body in GRIP2; `spot`
-- starts at that ray (the two climbs start at the same one).
local spots = {}
local tries = 0
local function attach(h, spot)
    if spot then tries = spot - 1 end
    if #spots == 0 then
        local _, ny = colossus.node(h, 0)
        for _, up in ipairs({ 0, 3, -3, 6, -6, 9 }) do
            for turn = 0, 31 do
                local x, y, z, dx, dz, g = colossus.surface(h, ny + up, turn)
                if x then spots[#spots + 1] = { x, y, z, dx, dz, g } end
            end
        end
        say("attach: %d level rays reach the body", #spots)
    end
    for _ = 1, 24 do
        tries = tries + 1
        local sp = spots[(tries * 7) % #spots + 1]
        local x, y, z, dx, dz = sp[1], sp[2], sp[3], sp[4], sp[5]
        local yaw = math.deg(math.atan(dx, dz))
        colossus.press("", 0)
        for _ = 1, 4 do
            colossus.place_player(x - dx * 1.2, y - 1.6, z - dz * 1.2, yaw)
            coroutine.yield()
        end
        colossus.press("r1", 200000)
        for t = 1, 150 do
            coroutine.yield()
            local p = me()
            if held(h) and p.mode == "GRIP2" and t > 20 then
                wait(30)
                p = me()
                if held(h) and p.mode == "GRIP2" then
                    if not gameRow then
                        gameRow = mem.read_u32(cc() + 0x750)
                        say("the game's GRIP2 row: %s", rowsHash())
                    end
                    say("attached (spot %d, group %s, height %.1f), mode %s", tries, tostring(held(h)), p.y, p.mode)
                    return true
                end
            end
            if not held(h) and t > 40 then break end
        end
        colossus.press("", 0)
        local ty = colossus.terrain(h, x - dx * 8, z - dz * 8)
        if ty then colossus.place_player(x - dx * 8, ty + 1.5, z - dz * 8, yaw) end
        wait(40)
        game.call.setPlayerHp(player.get().hp_max)
    end
    return false
end

-- The action button once, gripping: the motions the player went through in the next `n` ticks.
local actionName
local function action(label, n)
    local seen, last, modSeen = {}, curMotion(), 0
    actionJudged, watchAction = {}, true
    seen[#seen + 1] = string.format("0x%08x", last)
    colossus.press("r1+" .. actionName, 4)
    wait(4)
    colossus.press("r1", 200000)
    for _ = 1, n or 120 do
        coroutine.yield()
        local m = curMotion()
        local s = player.motion_state()
        if s.motion then modSeen = modSeen + 1 end
        if m ~= last then
            last = m
            seen[#seen + 1] = s.motion and ("mod " .. s.motion) or string.format("0x%08x", m)
        end
    end
    watchAction = false
    local js = {}
    for k, n in pairs(actionJudged) do js[#js + 1] = k .. " x" .. n end
    say("%s: action-press rows judged: %s", label, #js > 0 and table.concat(js, ", ") or "none")
    local p = me()
    say("%s: motions %s; %d ticks in a mod motion; mode %s, holding %s", label, table.concat(seen, " > "), modSeen,
        p.mode, tostring(p.mode:sub(1, 4) == "GRIP"))
    return modSeen
end

local function climb(label, h)
    refill()
    local a = me()
    local r0 = playRatio()
    local moved, last = 0, a
    colossus.sticks { ly = -1, ticks = CLIMB }
    local n, motions, lastM = 0, {}, nil
    for _ = 1, CLIMB do
        coroutine.yield()
        local p = me()
        if p.mode ~= "GRIP2" then break end
        n = n + 1
        moved = moved + math.sqrt((p.x - last.x) ^ 2 + (p.y - last.y) ^ 2 + (p.z - last.z) ^ 2)
        last = p
        local m = curMotion()
        if m ~= lastM then lastM = m motions[#motions + 1] = string.format("%08x", m) end
    end
    colossus.sticks { ly = 0, ticks = 1 }
    local b = me()
    say("%s: %d ticks in GRIP2 with the stick up, play ratio %.3f -> %.3f, rose %.3f, path %.3f (%.4f a tick), then %s;"
        .. " motions %s", label, n, r0, playRatio(), last.y - a.y, moved, moved / math.max(n, 1), b.mode,
        table.concat(motions, ">"))
    return moved / math.max(n, 1), b.mode
end

-- A held button's charge while gripping: getNowPowerRatio each tick, the ticks from its first rise to full.
local function charge(label, button, ticks)
    refill()
    colossus.press("r1+" .. button, ticks)
    local first, full, peak, modes = nil, nil, 0, {}
    local prev, rises, series = game.call.getNowPowerRatio(), {}, {}
    for t = 1, ticks do
        coroutine.yield()
        local r = game.call.getNowPowerRatio()
        if r > prev and r < 0.999 then rises[#rises + 1] = r - prev end
        prev = r
        if t % 5 == 0 then series[#series + 1] = string.format("%.3f", r) end
        local m = me().mode
        if modes[#modes] ~= m then modes[#modes + 1] = m end
        if r > 0 and not first then first = t end
        if r >= 0.999 and not full then full = t end
        if r > peak then peak = r end
    end
    table.sort(rises)
    local med = #rises > 0 and rises[(#rises + 1) // 2] or 0
    say("%s: rise from tick %s, full at tick %s, peak %.4f, median rise %.5f a tick over %d ticks (%.1f ticks to full),"
        .. " modes %s", label, tostring(first), tostring(full), peak, med, #rises, med > 0 and 1 / med or -1,
        table.concat(modes, ","))
    say("%s: ratio every 5 ticks %s", label, table.concat(series, " "))
    colossus.press("r1", 200000)
    return first, full
end

local function main()
    stage("start")
    while true do
        local p = me()
        local world = creatures.state()
        if p and p.mode == "DEFAULT" and p.hp > 0 and world.active and not world.locked and
            u32("vschedGameTimeExec") == 1 then break end
        coroutine.yield()
    end
    wait(60)
    local names = { "l2", "r2", "l1", "r1", "triangle", "circle", "cross", "square", "select", "l3", "r3", "start",
                    "up", "right", "down", "left" }
    local ctx = struct.address(cell.gcGlobalVar, "playerControlButtonContext")
    local bit = mem.read_u32(ctx + 0x10)
    actionName = names[bit + 1]
    say("button indices: jump %d attack %d action %d (%s) grab %d", mem.read_u32(ctx + 8), mem.read_u32(ctx + 0xC), bit,
        tostring(actionName), mem.read_u32(ctx + 0x18))
    if not actionName then stage("failed") return end

    local p = me()
    local h = colossus.spawn { stage = 221, object = "DORMIN_P", x = p.x + 35, z = p.z + 35, scale = 3 }
    local st, why
    for _ = 1, 1500 do
        coroutine.yield()
        st, why = colossus.state(h)
        if st == "ready" or st == "failed" then break end
    end
    say("colossus %s: %s %s", tostring(h), tostring(st), tostring(why))
    if st ~= "ready" then stage("failed") return end
    wait(60)

    if not attach(h) then say("FAIL: no grip") stage("failed") return end
    stage("off")
    local off1 = rowsHash()
    say("rows (mod off): %s", off1)
    local offMod = action("action, mod off", 120)

    stage("climb")
    attach(h, 1)
    local c1 = climb("climb_speed 1", h)
    attach(h, 1)
    player.set("climb_speed", 2)
    wait(2)
    local c2 = climb("climb_speed 2", h)
    player.reset("climb_speed")
    say("climb ratio %.3f", c1 > 0 and c2 / c1 or -1)

    stage("sword")
    if not (me().mode == "GRIP2" and held(h)) then attach(h) end
    charge("sword charge, game's time", "square", 200)
    wait(120)
    if not (me().mode == "GRIP2" and held(h)) then attach(h) end
    player.set("sword_charge_time", 0.5)
    charge("sword charge, sword_charge_time 0.5", "square", 200)
    player.reset("sword_charge_time")
    wait(120)

    stage("jump")
    if not (me().mode == "GRIP2" and held(h)) then attach(h) end
    charge("jump charge, game's time", "triangle", 150)
    wait(150)
    if not (me().mode == "GRIP2" and held(h)) then attach(h) end
    player.set("jump_charge_time", 0.5)
    charge("jump charge, jump_charge_time 0.5", "triangle", 150)
    player.reset("jump_charge_time")
    wait(150)

    stage("on")
    if not (me().mode == "GRIP2" and held(h)) then attach(h) end
    player.motions {
        group = "grip_move",
        orient = "GM_PLAYER_GRIP_MOVE",
        motions = "GM_PLAYER_GRIP_MOVE",
        modes = "GM_PLAYER_CONTROL_MODE",
        replace = { ControlMode_PLAYER_GRIP2 = 1 },
    }
    local s
    for _ = 1, 600 do
        coroutine.yield()
        s = player.motion_state()
        if s.state == "ready" or s.state == "failed" then break end
    end
    say("player.motions: %s %s", s.state, tostring(s.reason))
    if s.state ~= "ready" then stage("failed") return end
    if not (me().mode == "GRIP2" and held(h)) then attach(h) end
    local on1 = rowsHash()
    say("rows (mod on): %s, the same as off: %s", on1, tostring(on1 == off1))
    local onMod = action("action, mod on", 150)
    wait(30)
    if not (me().mode == "GRIP2" and held(h)) then attach(h) end
    local onMod2 = action("action, mod on, again", 150)

    stage("again")
    player.motions(nil)
    wait(10)
    if not (me().mode == "GRIP2" and held(h)) then attach(h) end
    local off2 = rowsHash()
    say("rows (mod off again): %s, the same as off: %s", off2, tostring(off2 == off1))
    local offMod2 = action("action, mod off again", 120)
    say("RESULT off %d on %d,%d off-again %d mod-motion ticks; rows unchanged %s; climb %.4f / %.4f a tick", offMod,
        onMod, onMod2, offMod2, tostring(on1 == off1 and off2 == off1), c1, c2)
    colossus.press("", 0)
    stage("done")
end

local co = coroutine.create(main)
mod.on_tick(function()
    tick = tick + 1
    if coroutine.status(co) ~= "suspended" then return end
    local ok, err = coroutine.resume(co)
    if not ok then say("STAGE failed: %s", tostring(err)) end
end)
