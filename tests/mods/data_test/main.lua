-- Step 3 checks for tests/test_kernel.cpp: cells, struct views,
-- mem and objects, every refusal a Lua error. Scratch objects live in main RAM at 0x01000000, which the test leaves
-- unused. It writes game memory, so it is not for play.
local function fails(needle, f, ...)
    local ok, e = pcall(f, ...)
    assert(not ok, "no error, wanted: " .. needle)
    assert(tostring(e):find(needle, 1, true), "wanted '" .. needle .. "', got: " .. tostring(e))
end

-- --8<-- [start:cells]
local f0 = cell.fadeDuration
cell.fadeDuration = 1.5
assert(cell.fadeDuration == 1.5 and mem.read_f32(mem.cell_info("fadeDuration").address) == 1.5, "f32 cell")
cell.fadeDuration = f0
local r0 = cell.frameRateMode
cell.frameRateMode = -7
assert(cell.frameRateMode == -7, "i32 cell")
cell.frameRateMode = 3.0
assert(cell.frameRateMode == 3 and math.type(cell.frameRateMode) == "integer", "integral float")
cell.frameRateMode = r0
local s0 = cell.statusMode
cell.statusMode = -1
assert(cell.statusMode == 0xFFFFFFFF, "u32 takes -1")
cell.statusMode = s0
local a0 = cell.scfT10kAspect
cell.scfT10kAspect = 255
assert(cell.scfT10kAspect == 255, "u8 cell")
cell.scfT10kAspect = a0
-- --8<-- [end:cells]
-- --8<-- [start:refusals]
fails("out of range", function() cell.scfT10kAspect = 256 end)
fails("out of range", function() cell.statusMode = 0x100000000 end)
fails("not an integer", function() cell.frameRateMode = 1.5 end)
fails("got a string", function() cell.frameRateMode = "3" end)
fails("got a boolean", function() cell.fadeDuration = true end)
fails("no cell named noSuchCell", function() return cell.noSuchCell end)
fails("no cell named noSuchCell", function() cell.noSuchCell = 1 end)
fails("has no known type", function() return cell.ZeroVector end)
fails("has no known type", function() cell.ZeroVector = 1 end)
fails("no known element count", function() return cell.optionFlags end)
assert(mem.cell_info("ZeroVector").size == 16 and mem.cell_info("ZeroVector").type == "unknown", "info")
assert(mem.cell_info("noSuchCell") == nil, "info of an unknown name")
-- --8<-- [end:refusals]

-- --8<-- [start:array]
local arr = cell.g_strReplayPauseLayerDef
assert(#arr == 2 and struct.name(arr) == "u32", "array cell")
local e1 = arr[1]
arr[1] = 1234
assert(cell.g_strReplayPauseLayerDef[1] == 1234 and mem.read_u32(struct.address(arr, 1)) == 1234, "array write")
arr[1] = e1
fails("index 2 is outside 0..1", function() return arr[2] end)
fails("index -1 is outside 0..1", function() arr[-1] = 0 end)
fails("array index must be an integer", function() return arr.x end)
fails("is an array", function() cell.g_strReplayPauseLayerDef = 1 end)
-- --8<-- [end:array]

-- --8<-- [start:struct]
local g = cell.gcGlobalVar
assert(struct.name(g) == "GcGlobalVar" and struct.address(g) == mem.cell_info("gcGlobalVar").address, "struct cell")
assert(struct.size(g) == 0x380 and struct.address(g, "playerGroup") == struct.address(g) + 0x2B0, "struct layout")
local cam = g.cameraPos
local c2 = cam[2]
cam[2] = 12.25
assert(g.cameraPos[2] == 12.25 and mem.read_f32(struct.address(g, "cameraPos") + 8) == 12.25, "field write")
cam[2] = c2
-- --8<-- [end:struct]
assert(struct.GcGlobalVar(struct.address(g)) == g, "view equality")
fails("GcGlobalVar has no field noField", function() return g.noField end)
fails("is an array: write its elements", function() g.cameraPos = 1 end)
fails("null address", function() return struct.GcGlobalVar(0) end)
fails("outside the mapped PS2 memory", function() return struct.ScriptCharObj(0x07FFFF00) end)

local base = 0x01000000
for i = 0, 0x1230 - 4, 4 do mem.write_u32(base + i, 0) end
local o = struct.ScriptCharObj(base)
local cc = o.scriptCharacter20.character70
assert(struct.name(cc) == "CharacterClass" and struct.address(cc) == base + 0x90, "GetCharacterClass offset")
assert(struct.address(cc, "layout") == base + 0x90 and struct.address(cc.layout, "posPtr") == base + 0x90 + 0x134,
       "nested offsets")
o.header.type = 9
assert(mem.read_u8(base + 8) == 9 and o.header.typeAndState == 9, "union field")
assert(struct.deref(cc.layout, "geoDynamics") == nil, "null pointer deref")
cc.layout.geoDynamics = base + 0x2000
assert(cc.layout.geoDynamics == base + 0x2000, "pointer field reads its address")
local geo = struct.deref(cc.layout, "geoDynamics")
assert(struct.name(geo) == "GeoDynamics" and struct.address(geo) == base + 0x2000, "deref")
fails("is not a pointer", function() return struct.deref(cc, "characterType") end)
cc.characterType = -2
assert(cc.characterType == -2 and mem.read_u16(struct.address(cc, "characterType")) == 0xFFFE, "i16 field")
assert(#struct.fields("BossWork") > 5 and struct.fields("Nope") == nil, "fields")

mem.write_u32(base, 0xDEADBEEF)
assert(mem.read_u32(base) == 0xDEADBEEF and mem.read_u16(base) == 0xBEEF and mem.read_u8(base + 3) == 0xDE, "mem")
mem.write_f32(base, 0.5)
assert(mem.read_f32(base) == 0.5, "mem f32")
mem.write_u16(base, -1)
assert(mem.read_u16(base) == 0xFFFF, "mem u16")
assert(type(mem.read_u32(0x10)) == "number", "page 0 through the shadow")
fails("outside the mapped PS2 memory", mem.read_u32, 0xFFFE)
fails("outside the mapped PS2 memory", mem.read_u8, 0x08000000)
fails("outside the mapped PS2 memory", mem.write_u32, 0x09000000, 1)
fails("outside the mapped PS2 memory", mem.read_u32, 0xFFFFFFFE)
fails("outside the mapped PS2 memory", mem.read_u32, 0x07FFFFFE)
fails("not a PS2 address", mem.read_u32, -4)
fails("not a PS2 address", mem.read_u32, 0x100000000)
fails("address must be an integer", mem.read_u8, "16")
fails("address must be an integer", mem.read_f32, 1.5)
fails("out of range", mem.write_u8, base, 300)
fails("the value is missing", mem.write_u32, base)
fails("got a nil", mem.write_u32, base, nil)

local gs = objects.groups()
assert(#gs == 1 and gs[1].key == 0x01003000 and gs[1].count == 2, "objects.groups")
local m = objects.group(0x01003000)
assert(#m == 2 and m[1] == 0x01100000, "objects.group")
assert(#objects.group(1) == 0, "an unknown group is empty")
log.info("data ok")
