-- Cenobia's armour: her face plate and five more pieces are models of their own, which the start of her fight makes
-- and hangs on her bones. The mount has no fight, so the mod adds them. Names and numbers only: the pieces are read
-- from the player's own game.
local SHEET, STAGE = "CERBERUS_FACE_TEST", 281 -- the sheet of the six pieces, in the stage that holds her
-- The skeleton node each piece hangs on, in the sheet's order: head, neck (upper, lower), chest, shoulders (left, right).
local NODES = { 25, 21, 20, 1, 6, 8 }
local ROW_SIZE, MODEL_REF = 0x74, 0xA0 -- a row of the sheet; its model reference, less the row's own part
-- The block CreateScriptAnimationObj takes (ScriptAnimationObjCreateParam), by the fields set here.
local GEOMETRY, BASE_POS, OFFSET_POS, QUAT, MATRIX_FLAGS, PARENT_OBJ, DEF = 0x24, 0x28, 0x2C, 0x30, 0x3C, 0x8C, 0xAC
local REACH = 300 -- half an area: pieces stand while the area they were added in is streamed in

local armour = {}
local mount               -- the mount's object the pieces hang on
local worn, coming        -- sets of pieces: { ids, objs, x, z }; the coming one replaces the worn one
local mine = {}           -- the pieces' objects: true, or the ticks left for a dropped one, which the game takes away later
local making              -- the hook that hangs the pieces, while a set is being made
local damage              -- the hook that leaves the pieces' damage out
local hanging = false     -- one of the pieces is being made now

-- The row of the sheet a def is, or nil for another sheet's: a row's model reference counts from the row itself.
local function rowOf(def)
    local ref = mem.read_u32(def + 4)
    local row = ref >> 18
    return row < #NODES and ref & 0x3FFFF == MODEL_REF + row * ROW_SIZE and row + 1 or nil
end

-- What her fight's start asks for (_SCRSetupLWSWithTargetNodeParent): the piece on her node, with no offset or turn.
local function hang(args)
    local p = args.createParam
    local row = rowOf(mem.read_u32(p + DEF))
    if not row or not coming then return end
    local node = mem.cell_info("lwsTargetNodeGeoBlock").address
    local zero, straight = mem.cell_info("ZeroPoint").address, mem.cell_info("IdentityQuaternion").address
    game.call.SetGeometryPointerNodePosState(node, mount, NODES[row], straight, zero)
    mem.write_u32(p + GEOMETRY, node)
    mem.write_u32(p + BASE_POS, 0)
    mem.write_u32(p + OFFSET_POS, zero)
    mem.write_u32(p + QUAT, straight)
    mem.write_u32(p + MATRIX_FLAGS, 7)
    mem.write_u32(p + PARENT_OBJ, mount)
    hanging = true
end

-- The chest piece carries a damage box, her body blow in the fight; on the mount it knocks her down under the rider.
-- The first one goes out while the piece is made (`hanging`), before its object is known.
local function noDamage(args)
    if hanging or mine[args.targetObj] then return hook.skip, 0 end
end

local function startMaking()
    making = making or hook.add("CreateScriptAnimationObj", hang, function(_, obj)
        if hanging then
            table.insert(coming.objs, obj)
            mine[obj] = true
        end
        hanging = false
    end)
end

local function stopMaking()
    if making then hook.remove(making) end
    making, hanging = nil, false
end

local function drop(set)
    if not set then return end
    for _, id in ipairs(set.ids) do pcall(placed.restore, id) end
    for _, obj in ipairs(set.objs) do mine[obj] = 60 end
end

local function standing(set)
    local n = 0
    for _, a in ipairs(placed.added()) do
        for _, id in ipairs(set.ids) do
            if a.id == id then
                if a.state == "failed" then return nil, a.error end
                n = n + (a.placed and 1 or 0)
            end
        end
    end
    return n == #set.ids
end

local function add(at)
    local scale = struct.LayoutClass(game.call.GetLayoutClass(mount)).scale[1]
    startMaking()
    coming = { ids = {}, objs = {}, x = at.x, z = at.z }
    for i = 1, #NODES do
        coming.ids[i] = placed.add { object = SHEET, index = i, stage = STAGE, x = at.x, y = at.y, z = at.z, scale = scale }
    end
end

local function left(set, at)
    return math.abs(at.x - set.x) > REACH or math.abs(at.z - set.z) > REACH
end

-- Each tick while she is the mount: `obj` is agro.mount_state's.
function armour.tick(obj)
    local at = agro.state()
    if not at or armour.failed then return end
    if obj ~= mount then
        armour.off()
        mount = obj
        damage = hook.add("updateDamageGeo", noDamage)
    end
    for o, ticks in pairs(mine) do
        if ticks ~= true then mine[o] = ticks > 1 and ticks - 1 or nil end
    end
    if coming and left(coming, at) then
        drop(coming)
        coming = nil
    end
    if coming then
        local ok, why = standing(coming)
        if ok == nil then
            log.warn("Cenobia's armour is left out: " .. tostring(why))
            armour.off()
            armour.failed = true
        elseif ok then
            drop(worn)
            worn, coming = coming, nil
            stopMaking()
        end
    elseif not worn or left(worn, at) or not standing(worn) then
        add(at)
    end
end

function armour.off()
    drop(worn)
    drop(coming)
    stopMaking()
    if damage then hook.remove(damage) end
    worn, coming, mount, damage = nil, nil, nil, nil
end

return armour
