// The Lua `cutscene` table. Built with /EHs like mod_lua_backend.cpp. The C
// functions copy their arguments into plain buffers and raise only after the C++ objects of a call are gone. The
// timeline itself is the Lua chunk kRunner, one per mod state, which calls the game side's "cs_*" operations through
// the colossus module's dispatch and the mod's own colossus, screen and sound tables.
#include "mod_cutscene_lua_backend.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "mod_lua_include_backend.h"

#include "mod_colossus_lua_backend.h"
#include "mod_hook_lua_backend.h"
#include "mod_interface_lua_backend.h"

namespace kernel {
namespace platform {

namespace {

constexpr int kMaxNum = 1024;
constexpr int kMaxOut = 16;
const char* const kRegKey = "aom.cutscene";

// The state whose cutscene plays (one at a time, across mods), and its name.
lua_State* g_owner = nullptr;
char g_name[64] = {};

struct Pod {
    char fn[32] = {};
};
void begin(lua_State* L, Pod& p, const char* fn, bool needsGame) {
    std::snprintf(p.fn, sizeof p.fn, "%s", fn);
    if (needsGame && g_modGameContext <= 0)
        luaL_error(L, "cutscene.%s: only from on_tick, an observer or a hook", fn);
}

// The only place a ColossusCall lives; never raises.
bool runOp(const char* op, int handle, const char* str, const double* nums, int n, double* out, int& nout, char* outStr,
           std::size_t outStrSize, char* err, std::size_t errSize) {
    ColossusCall c;
    c.op = op;
    c.handle = handle;
    c.str = str;
    c.num.assign(nums, nums + n);
    const bool ok = modColossusCall(c);
    nout = static_cast<int>(c.out.size() < static_cast<std::size_t>(kMaxOut) ? c.out.size() : kMaxOut);
    for (int i = 0; i < nout; ++i)
        out[i] = c.out[static_cast<std::size_t>(i)];
    std::snprintf(outStr, outStrSize, "%s", c.outStr.c_str());
    if (!ok)
        std::snprintf(err, errSize, "%s", c.err.empty() ? "failed" : c.err.c_str());
    return ok;
}

// op(name, handle, str, numbers...) -> numbers..., outStr. The runner's door to the game side.
int luaOp(lua_State* L) {
    const char* op = luaL_checkstring(L, 1);
    const int handle = static_cast<int>(luaL_optinteger(L, 2, 0));
    const char* str = luaL_optstring(L, 3, "");
    const int top = lua_gettop(L);
    static double nums[kMaxNum];
    int n = 0;
    for (int i = 4; i <= top && n < kMaxNum; ++i)
        nums[n++] = luaL_checknumber(L, i);
    double out[kMaxOut];
    int nout = 0;
    char outStr[160] = {};
    char err[256] = {};
    if (!runOp(op, handle, str, nums, n, out, nout, outStr, sizeof outStr, err, sizeof err))
        return luaL_error(L, "%s", err);
    for (int i = 0; i < nout; ++i)
        lua_pushnumber(L, out[i]);
    lua_pushstring(L, outStr);
    return nout + 1;
}

// soundFile(rel) -> the full path of the mod's sounds/<rel> (a shrine line's voice); raises when it is not a file there.
int luaSoundFile(lua_State* L) {
    const char* rel = luaL_checkstring(L, 1);
    char path[1024] = {};
    bool ok = false;
    {
        const std::string r = rel;
        bool valid = !r.empty() && r.size() < 256;
        std::size_t start = 0;
        while (valid) {
            const std::size_t slash = r.find('/', start);
            const std::string part = r.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
            valid = !part.empty() && part != "." && part != "..";
            for (const char ch : part)
                valid = valid && ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
                                  ch == '_' || ch == '-' || ch == '.');
            if (slash == std::string::npos)
                break;
            start = slash + 1;
        }
        if (valid) {
            const std::filesystem::path p = modFolderOf(L) / "sounds" / std::filesystem::u8path(r);
            std::error_code ec;
            const std::u8string u8 = p.u8string();
            const std::string u(u8.begin(), u8.end());
            ok = std::filesystem::is_regular_file(p, ec) && u.size() < sizeof path;
            if (ok)
                std::snprintf(path, sizeof path, "%s", u.c_str());
        }
    }
    if (!ok)
        return luaL_error(
            L, "voice '%s' is not a file in the mod's sounds/ (parts of letters, digits, '_', '-' and '.')", rel);
    lua_pushstring(L, path);
    return 1;
}

// One runner per mod state: play validates and starts, tick advances, skip requests, abort ends at once.
const char* const kRunner = R"LUA(
local op, colossus, screen, sound, log, json, ambient, weather, soundFile = ...
local M = {}
local cur

local function frames(s) return math.floor((s or 0) * 60 + 0.5) end
local EASE = { linear = 0, ["in"] = 1, out = 2, inout = 3, smooth = 3 }

local function bad(i, msg) error(string.format("cutscene.play: step %d: %s", i, msg), 0) end

-- Dormin's words in the six languages, as the game side takes them: split by \31 in the order en fr de it es ja. A
-- string is every language's; a table names some, and the rest take its en (or its first).
local LANGS = { "en", "fr", "de", "it", "es", "ja" }
local function words(w, where)
    if type(w) == "string" then
        if #w == 0 or #w > 1024 then error(where .. ": text must be 1 to 1024 bytes", 0) end
        return table.concat({ w, w, w, w, w, w }, "\31")
    end
    if type(w) ~= "table" then error(where .. ": text must be a string or a table of languages", 0) end
    local first = w.en
    for _, l in ipairs(LANGS) do first = first or w[l] end
    if type(first) ~= "string" then error(where .. ": text names no language (en fr de it es ja)", 0) end
    for k in pairs(w) do
        local known = false
        for _, l in ipairs(LANGS) do known = known or k == l end
        if not known then error(where .. ": text has no language '" .. tostring(k) .. "'", 0) end
    end
    local out = {}
    for i, l in ipairs(LANGS) do
        local t = w[l] or first
        if type(t) ~= "string" or #t == 0 or #t > 1024 then error(where .. ": text." .. l .. " must be 1 to 1024 bytes", 0) end
        out[i] = t
    end
    return table.concat(out, "\31")
end

-- Checks a list of shrine lines; returns them with every time filled in. A line's start defaults to half a second
-- after the one before it ends (the first: 0), its time to 5 s, its fades to the shrine's own 1 s.
local function shrineLines(list, where)
    if type(list) ~= "table" or #list == 0 then error(where .. ": lines must be a list of lines", 0) end
    if #list > 48 then error(where .. ": at most 48 lines", 0) end
    local out, nextAt = {}, 0
    for k, l in ipairs(list) do
        local w = where .. ": line " .. k
        if type(l) == "string" then l = { text = l } end
        if type(l) ~= "table" then error(w .. " must be a string or a table", 0) end
        local start, time = l.start or nextAt, l.time or 5
        local fi, fo = l.fade_in or l.fade or 1, l.fade_out or l.fade or 1
        for name, v in pairs({ start = start, time = time, fade_in = fi, fade_out = fo }) do
            if type(v) ~= "number" or v < 0 then error(w .. ": " .. name .. " must be seconds", 0) end
        end
        if time <= fi + fo then error(w .. ": time must be longer than its fades", 0) end
        local wd = words(l.text, w)
        if l.voice ~= nil then
            if type(l.voice) ~= "string" then error(w .. ": voice must be a file in sounds/", 0) end
            wd = wd .. "\31" .. soundFile(l.voice)
        end
        out[k] = { words = wd, start = start, time = time, fade_in = fi, fade_out = fo, voice = l.voice ~= nil }
        nextAt = start + time + 0.5
    end
    return out
end

local function voiceOf(v, where)
    if v == nil or v == true then return 0, "" end
    if v == false then return 2, "" end
    if type(v) ~= "string" or not v:match("^[%w_]+$") then
        error(where .. ": voice must be a sequence name (AdpcmSeq_<name>), false or nil", 0)
    end
    return 1, v
end

-- A place: {x, y, z}; {colossus = h, node = n, offset = {x, y, z}}; {colossus = h, at = {x, y, z}} (body-local);
-- "player" or {player = true, offset = {...}}; "camera" (the game camera when the step starts).
local function point(i, p, what)
    if p == "player" then return 3, 0, -1, 0, 0, 0 end
    if p == "camera" then return 4, 0, -1, 0, 0, 0 end
    if type(p) ~= "table" then bad(i, what .. " must be {x, y, z}, a colossus or player table, \"player\" or \"camera\"") end
    local function v3(t)
        t = t or {}
        return t[1] or t.x or 0, t[2] or t.y or 0, t[3] or t.z or 0
    end
    if p.player then return 3, 0, -1, v3(p.offset) end
    if p.colossus then
        if math.type(p.colossus) ~= "integer" then bad(i, what .. ".colossus must be a handle") end
        if p.node ~= nil then return 1, p.colossus, p.node, v3(p.offset) end
        return 2, p.colossus, -1, v3(p.at)
    end
    if type(p[1]) == "number" then return 0, 0, -1, v3(p) end
    bad(i, what .. " names nothing")
end

local function camKeys(i, c)
    local keys = c.keys
    if keys == nil then
        if c.at == nil or c.look == nil then bad(i, "camera needs at and look, or keys") end
        keys = { { t = 0, at = c.at, look = c.look, fov = c.fov } }
    end
    if type(keys) ~= "table" or #keys == 0 then bad(i, "camera.keys must be a list of keys") end
    -- A path whose keys ease their own moves is not eased again as a whole unless it says so.
    local keyEase = false
    for _, key in ipairs(keys) do keyEase = keyEase or key.ease ~= nil end
    local ease = EASE[c.ease or (keyEase and "linear" or "inout")]
    if ease == nil then bad(i, "camera.ease must be linear, in, out or inout") end
    local nums, last = { ease }, 0
    for k, key in ipairs(keys) do
        local t = key.t or 0
        if type(t) ~= "number" or t < last then bad(i, "camera key " .. k .. ": t must be a number, in order") end
        last = t
        nums[#nums + 1] = t
        -- point() returns six values: each call on its own line keeps all six.
        local at = { point(i, key.at, "at") }
        local look = { point(i, key.look, "look") }
        for _, v in ipairs(at) do nums[#nums + 1] = v end
        for _, v in ipairs(look) do nums[#nums + 1] = v end
        local fov = key.fov
        if fov ~= nil and (type(fov) ~= "number" or fov <= 0 or fov >= 170) then
            bad(i, "camera key " .. k .. ": fov must be degrees, more than 0 and less than 170")
        end
        nums[#nums + 1] = fov or -1
        local ke = -1
        if key.ease ~= nil then
            ke = EASE[key.ease]
            if ke == nil then bad(i, "camera key " .. k .. ": ease must be linear, in, out or inout") end
        end
        nums[#nums + 1] = ke
    end
    return nums, last
end

)LUA"
                            R"LUA(
-- Each step: start() once, update() each tick until it returns true; skip() applies its end state on a skip.
local function makeStep(i, s)
    if type(s) ~= "table" then bad(i, "must be a table") end
    local st = { parallel = s.parallel == true, index = i }
    local time = s.time
    if time ~= nil and (type(time) ~= "number" or time < 0) then bad(i, "time must be a number of seconds") end
    local function timed(default)
        local n = frames(time or default or 0)
        return function(e) return e >= n end
    end
    if s.death ~= nil then
        if math.type(s.death) ~= "integer" then bad(i, "death must be a colossus handle") end
        st.kind = "death"
        local rw = s.reward
        if rw ~= nil and rw ~= false and rw ~= true and type(rw) ~= "table" then
            bad(i, "reward must be true or a table { hp = n, grip = n }")
        end
        local rhp, rgrip = -1, -1
        if type(rw) == "table" then
            rhp, rgrip = rw.hp or 0, rw.grip or 0
            if type(rhp) ~= "number" or type(rgrip) ~= "number" or rhp < 0 or rgrip < 0 then
                bad(i, "reward's hp and grip must be numbers of 0 or more")
            end
        end
        local sh = s.shrine
        if sh ~= nil and type(sh) ~= "boolean" and math.type(sh) ~= "integer" then
            bad(i, "shrine must be true or a row of the colossus sheet (0-based)")
        end
        local lines, vmode, vname
        if s.lines ~= nil then
            if not sh then bad(i, "lines need shrine") end
            lines = shrineLines(s.lines, string.format("cutscene.play: step %d", i))
            vmode, vname = voiceOf(s.voice, string.format("cutscene.play: step %d", i))
            local voiced = false
            for _, l in ipairs(lines) do voiced = voiced or l.voice end
            -- A line's own voice is heard over the scene's stream muted, or over the stream the step names.
            if voiced and s.voice == true then bad(i, "lines with a voice of their own need voice false or a name") end
            if voiced and s.voice == nil then vmode, vname = 2, "" end
        elseif s.voice ~= nil then
            bad(i, "voice needs lines")
        end
        if s.scene ~= nil and (not sh or math.type(s.scene) ~= "integer" or s.scene < 0) then
            bad(i, "scene needs shrine and is a row of the colossus sheet (0-based)")
        end
        local camNums
        if s.scene_camera ~= nil then
            if not sh then bad(i, "scene_camera needs shrine") end
            local c = s.scene_camera
            if type(c) == "table" and c.keys == nil and c.at == nil and type(c[1]) == "table" then c = c[1].camera end
            if type(c) ~= "table" then bad(i, "scene_camera must be a camera table or a cutscene.load table") end
            camNums = camKeys(i, c)
            for k = 2, #camNums, 15 do
                for _, at in ipairs({ k + 1, k + 7 }) do
                    local kind = camNums[at]
                    if kind == 1 or kind == 2 or kind == 4 then
                        bad(i, "scene_camera stands and looks at world points or the player (the colossi are gone by then)")
                    end
                end
            end
        end
        st.start = function()
            if lines then
                op("sh_lines", 0, vname, vmode)
                for _, l in ipairs(lines) do op("sh_line", 0, l.words, l.start, l.time, l.fade_in, l.fade_out) end
            end
            if camNums then op("sh_camera", 0, "", table.unpack(camNums)) end
            op("cs_death", s.death, "", s.tendrils == false and 0 or 1, s.collapse == false and 0 or 1,
                s.music == false and 0 or 1, s.tendril_timeout or 30, s.collapse_timeout or 40,
                s.blood and 1 or 0, (rw and true) and 1 or 0, rhp, rgrip, (sh and true) and 1 or 0,
                math.type(sh) == "integer" and sh or -1, s.shrine_timeout or 300, s.scene or -1)
        end
        st.update = function(e)
            local r = { op("cs_state") }
            return e > 0 and r[5] == 1
        end
    elseif s.wait ~= nil then
        if type(s.wait) ~= "number" or s.wait < 0 then bad(i, "wait must be seconds") end
        st.kind, st.start, st.update = "wait", function() end, (function()
            local n = frames(s.wait)
            return function(e) return e >= n end
        end)()
    elseif s.camera ~= nil then
        local c = s.camera
        st.kind = "camera"
        if c == "game" then
            local blend = s.blend or 0
            st.start = function() op("cs_cam_game", 0, "", blend) end
            st.update = timed(blend)
        elseif type(c) == "table" and c.lws ~= nil then
            if type(c.lws) ~= "string" then bad(i, "camera.lws must be a name") end
            st.start = function() op("cs_lws", c.colossus or 0, c.lws) end
            st.update = function(e)
                if time ~= nil then return e >= frames(time) end
                return e > 1 and select(1, op("cs_lws_playing")) == 0
            end
        elseif type(c) == "table" then
            local nums, last = camKeys(i, c)
            st.start = function() op("cs_cam", 0, "", table.unpack(nums)) end
            st.update = timed(time or last)
        else
            bad(i, "camera must be a table or \"game\"")
        end
    elseif s.colossus ~= nil then
        local h = s.colossus
        if math.type(h) ~= "integer" then bad(i, "colossus must be a handle") end
        st.kind = "colossus"
        local function apply()
            if s.place then colossus.place(h, s.place) end
            if s.move then colossus.move(h, s.move.x or s.move[1], s.move.z or s.move[2], s.move.yaw) end
            if s.collapse then colossus.collapse(h) end
            if s.motion then colossus.motion(h, s.motion, { loop = s.loop, blend = s.blend, rate = s.rate }) end
            if s.look_at ~= nil then colossus.look_at(h, s.look_at) end
        end
        st.start, st.update, st.skip = apply, timed(0), apply
    elseif s.player ~= nil or s.player_ctrl ~= nil then
        st.kind = "player"
        local function apply()
            if type(s.player) == "table" then
                local p = s.player
                colossus.place_player(p.x or p[1], p.y or p[2], p.z or p[3], p.yaw or p[4])
            end
            if s.player_ctrl then op("cs_player_ctrl", 0, s.player_ctrl) end
        end
        st.start, st.update, st.skip = apply, timed(0), function()
            if type(s.player) == "table" then
                local p = s.player
                colossus.place_player(p.x or p[1], p.y or p[2], p.z or p[3], p.yaw or p[4])
            end
        end
    elseif s.text ~= nil then
        if type(s.text) ~= "string" then bad(i, "text must be a string") end
        st.kind = "text"
        local n = frames(time or 3)
        st.start = function() end
        st.update = function(e)
            local w = screen.size()
            screen.text(w / 2, s.y or 620, s.text, { align = "center", size = s.size or 28, color = s.color })
            return e >= n
        end
    elseif s.sound ~= nil or s.sound_se ~= nil then
        st.kind = "sound"
        st.start = function()
            if s.sound then sound.play(s.sound) end
            if s.sound_se then sound.play_se(s.sound_se) end
        end
        st.update = timed(0)
    elseif s.music ~= nil then
        st.kind = "music"
        local function apply()
            if s.music == false then colossus.music(nil, time)
            elseif not pcall(colossus.music, s.music, time) then log.warn("cutscene: music " .. tostring(s.music) .. " is not loaded here") end
        end
        st.start, st.update, st.skip = apply, timed(0), apply
    elseif s.fade ~= nil then
        if s.fade ~= "out" and s.fade ~= "in" then bad(i, "fade must be \"out\" or \"in\"") end
        st.kind = "fade"
        st.start = function() colossus.fade(s.fade == "out", time or 1) end
        st.update = timed(time or 1)
    elseif s.ambient ~= nil then
        local a = s.ambient
        if a ~= false and type(a) ~= "table" and type(a) ~= "string" then
            bad(i, "ambient must be a look { fog =, light =, use =, blend = }, a game area's set name or false")
        end
        st.kind = "ambient"
        local function apply()
            if a == false then ambient.reset(s.blend or 1)
            elseif type(a) == "string" then ambient.use(a, s.blend or 1)
            else ambient.set(a) end
        end
        st.start, st.update, st.skip = apply, timed(0), apply
    elseif s.lightning ~= nil then
        local l = s.lightning
        if l ~= true and type(l) ~= "table" then
            bad(i, "lightning must be true or a table { x =, z =, seconds = }")
        end
        st.kind = "lightning"
        st.start, st.update = function() weather.lightning(l ~= true and l or nil) end, timed(0)
    elseif s.call ~= nil then
        if type(s.call) ~= "function" then bad(i, "call must be a function") end
        st.kind = "call"
        st.start, st.update = function() s.call() end, timed(0)
    else
        bad(i, "names no step (wait, camera, colossus, player, text, sound, music, fade, ambient, lightning, death or call)")
    end
    return st
end

function M.play(spec)
    if cur then error("cutscene.play: a cutscene is already playing", 0) end
    local steps = {}
    for i, s in ipairs(spec) do steps[i] = makeStep(i, s) end
    if #steps == 0 then error("cutscene.play: no steps", 0) end
    for _, k in ipairs({ "on_end", "on_skip" }) do
        if spec[k] ~= nil and type(spec[k]) ~= "function" then error("cutscene.play: " .. k .. " must be a function", 0) end
    end
    cur = { name = spec.name or "cutscene", steps = steps, nextStep = 1, running = {}, t = 0,
        skippable = spec.skippable ~= false, on_end = spec.on_end, on_skip = spec.on_skip,
        barTime = spec.bar_time or 2, endBlend = spec.end_blend or 0 }
    op("cs_enter", 0, "", spec.letterbox == false and 0 or 1, spec.hold_player == false and 0 or 1,
        spec.hud == true and 0 or 1, cur.barTime)
    log.info(string.format("cutscene %s: %d step(s)", cur.name, #steps))
    return cur.name
end

local function finish(skipped)
    local c = cur
    cur = nil
    if not skipped then op("cs_cam_game", 0, "", c.endBlend) end
    op("cs_leave", 0, "", c.barTime)
    log.info(string.format("cutscene %s: %s after %d tick(s)", c.name, skipped and "skipped" or "ended", c.t))
    if c.on_end then c.on_end(skipped) end
end

local function startReady()
    while cur and cur.nextStep <= #cur.steps do
        for _, r in ipairs(cur.running) do
            if not r.parallel then return end
        end
        local s = cur.steps[cur.nextStep]
        cur.nextStep = cur.nextStep + 1
        s.t0 = cur.t
        if s.kind == "death" then cur.dying = true end
        s.start()
        if s.update(0) then s.done = true else cur.running[#cur.running + 1] = s end
    end
end

)LUA"
                            // MSVC takes at most 16 KB in one string literal: the chunk continues in a second.
                            R"LUA(
function M.tick()
    if not cur then return false end
    cur.t = cur.t + 1
    local sk = cur.skipping
    if sk then
        if sk.phase == "fade" then
            if select(1, op("cs_fade_busy")) == 0 then sk.phase, sk.n = "hold", 0 end
        else
            sk.n = sk.n + 1
            if sk.n >= 20 then
                -- The end state of every step not finished: placements, motions and music.
                for i = 1, #cur.steps do
                    local s = cur.steps[i]
                    if not s.done and s.skip then s.skip() end
                end
                local c = cur
                if c.on_skip then c.on_skip() end
                op("cs_skip_end")
                finish(true)
            end
        end
        return cur ~= nil
    end
    if cur.skippable and not cur.dying and (cur.skipRequest or select(1, op("cs_skip_pressed")) == 1) then
        log.info(string.format("cutscene %s: skip at tick %d", cur.name, cur.t))
        cur.skipping = { phase = "fade" }
        op("cs_skip_begin")
        return true
    end
    local still = {}
    for _, s in ipairs(cur.running) do
        if s.update(cur.t - s.t0) then s.done = true else still[#still + 1] = s end
    end
    cur.running = still
    startReady()
    if cur.nextStep > #cur.steps and #cur.running == 0 then
        finish(false)
        return false
    end
    return true
end

function M.skip()
    if not cur or not cur.skippable or cur.dying or cur.skipping then return false end
    cur.skipRequest = true
    return true
end

function M.active()
    return cur ~= nil, cur and cur.name
end

function M.abort()
    if not cur then return end
    cur = nil
    op("cs_abort")
end

-- A saved timeline (data/cutscenes/<name>.json, written by the workbench's cutscene director) as cutscene.play's
-- table: one camera path over the cut's length. A point on the colossus is saved without a handle; h gives it one.
local function savedPoint(name, k, what, p, h)
    local function bad(msg)
        error(string.format("cutscene.load: %s: key %d's %s %s", name, k, what, msg), 0)
    end
    if p == "player" then return "player" end
    if type(p) ~= "table" then bad("must be [x, y, z], {node, offset}, {local} or {player}") end
    if type(p[1]) == "number" then return { p[1], p[2], p[3] } end
    if p.player then return { player = true, offset = p.offset } end
    if p.node ~= nil or p["local"] ~= nil then
        if h == nil then bad("is on the colossus: pass { colossus = h }") end
        if p.node ~= nil then return { colossus = h, node = p.node, offset = p.offset } end
        return { colossus = h, at = p["local"] }
    end
    bad("names nothing")
end

function M.load(name, opts)
    if type(name) ~= "string" or not name:match("^[%w_%-]+$") then
        error("cutscene.load: a name is letters, digits, _ and -", 0)
    end
    if opts ~= nil and type(opts) ~= "table" then error("cutscene.load: opts must be a table", 0) end
    local h = opts and opts.colossus
    if h ~= nil and math.type(h) ~= "integer" then error("cutscene.load: colossus must be a handle", 0) end
    local t, err = json.load("cutscenes/" .. name .. ".json")
    if t == nil then error("cutscene.load: " .. tostring(err), 0) end
    if type(t) ~= "table" or type(t.keys) ~= "table" or #t.keys == 0 then
        error("cutscene.load: cutscenes/" .. name .. ".json has no keys", 0)
    end
    local keys = {}
    for k, key in ipairs(t.keys) do
        if type(key) ~= "table" or type(key.t) ~= "number" then
            error(string.format("cutscene.load: %s: key %d has no time t", name, k), 0)
        end
        keys[k] = { t = key.t, at = savedPoint(name, k, "at", key.at, h), look = savedPoint(name, k, "look", key.look, h),
            fov = key.fov, ease = key.ease }
    end
    local last = keys[#keys].t
    local length = type(t.length) == "number" and t.length or last
    return { name = t.name or name, letterbox = t.letterbox, end_blend = t.end_blend, hold_player = t.hold_player,
        hud = t.hud, skippable = t.skippable,
        { camera = { keys = keys, ease = t.ease }, time = math.max(length, last) } }
end

-- ------------------------------------------------ shrine: hints and saved lines

-- A table in the wire form the game side's bparse reads: n<number>;  s<len>:<bytes>  b0/b1  {<key><value>...}
local function wire(v, depth)
    depth = depth or 0
    if depth > 8 then error("nested too deep", 0) end
    local t = type(v)
    if t == "number" then return "n" .. string.format("%.17g", v) .. ";" end
    if t == "string" then return "s" .. #v .. ":" .. v end
    if t == "boolean" then return v and "b1" or "b0" end
    if t ~= "table" then error("a " .. t .. " has no wire form", 0) end
    local out = { "{" }
    for k, x in pairs(v) do
        out[#out + 1] = wire(k, depth + 1)
        out[#out + 1] = wire(x, depth + 1)
    end
    out[#out + 1] = "}"
    return table.concat(out)
end

local function setName(name)
    local id = (mod and mod.id) or "mod"
    return id .. ":" .. name
end

function M.hints(h, list, opts)
    if math.type(h) ~= "integer" then error("shrine.hints: h must be a colossus handle", 0) end
    if opts ~= nil and type(opts) ~= "table" then error("shrine.hints: opts must be a table", 0) end
    local name = opts and opts.name or "hints"
    if type(name) ~= "string" or not name:match("^[%w_%-]+$") then
        error("shrine.hints: name is letters, digits, _ and -", 0)
    end
    if list == nil then
        op("sh_hints", h, setName(name), 0)
        return
    end
    if type(list) ~= "table" then error("shrine.hints: hints must be a list", 0) end
    if #list > 32 then error("shrine.hints: at most 32 hints", 0) end
    local checked = {}
    for k, x in ipairs(list) do
        local w = "shrine.hints: hint " .. k
        if type(x) ~= "table" then error(w .. " must be a table", 0) end
        local after, every, tries, time, times = x.after or 60, x.every or 0, x.tries or 1, x.time or 6, x.times
        if times == nil then times = every > 0 and 0 or 1 end
        for n, v in pairs({ after = after, every = every, time = time }) do
            if type(v) ~= "number" or v < 0 then error(w .. ": " .. n .. " must be seconds", 0) end
        end
        if math.type(tries) ~= "integer" or tries < 1 then error(w .. ": tries must be a whole number from 1", 0) end
        if math.type(times) ~= "integer" or times < 0 then error(w .. ": times must be a whole number (0: no limit)", 0) end
        if time < 1 then error(w .. ": time must be at least 1 second", 0) end
        local conds
        for _, cn in ipairs({ "enable", "show", "clear" }) do
            local l = x[cn]
            if l ~= nil then
                if type(l) ~= "table" then error(w .. ": " .. cn .. " must be a list of game conditions or { any = {...} }", 0) end
                conds = conds or {}
                conds[cn] = l
            end
        end
        checked[k] = { words(x.text, w), after, every, tries, time, times, conds = conds and wire(conds) }
    end
    if opts and opts.sequence ~= nil and type(opts.sequence) ~= "boolean" then
        error("shrine.hints: sequence must be true or false", 0)
    end
    op("sh_hints", h, setName(name), #checked, opts and opts.sequence and 1 or 0)
    for k, c in ipairs(checked) do
        op("sh_hint", h, c[1], c[2], c[3], c[4], c[5], c[6])
        if c.conds then
            local ok, err = pcall(op, "sh_hint_cond", h, c.conds, k - 1)
            if not ok then
                op("sh_hints", h, setName(name), 0)
                error("shrine.hints: hint " .. k .. ": " .. tostring(err), 0)
            end
        end
    end
end

function M.tries(name, n)
    if type(name) ~= "string" or not name:match("^[%w_%-]+$") then
        error("shrine.tries: name is letters, digits, _ and -", 0)
    end
    if n ~= nil and (math.type(n) ~= "integer" or n < 0) then error("shrine.tries: n must be a whole number", 0) end
    return (op("sh_tries", 0, setName(name), n or -1))
end

function M.shrine_load(name)
    if type(name) ~= "string" or not name:match("^[%w_%-]+$") then
        error("shrine.load: a name is letters, digits, _ and -", 0)
    end
    local t, err = json.load("shrine/" .. name .. ".json")
    if t == nil then error("shrine.load: " .. tostring(err), 0) end
    if type(t) ~= "table" then error("shrine.load: shrine/" .. name .. ".json is not an object", 0) end
    local where = "shrine.load: " .. name
    if t.lines ~= nil then shrineLines(t.lines, where) end
    voiceOf(t.voice, where)
    if t.hints ~= nil and type(t.hints) ~= "table" then error(where .. ": hints must be a list", 0) end
    return { lines = t.lines, voice = t.voice, hints = t.hints }
end

function M.state()
    local armed, playing, shown, hint, cam = op("sh_state")
    return { armed = armed == 1, playing = playing == 1, lines_shown = shown, hint_showing = hint == 1,
        camera = cam == 1 }
end

return M
)LUA";

// The state's main thread: a call from a coroutine names the coroutine, which is suspended when the tick runs.
lua_State* mainOf(lua_State* L) {
    lua_rawgeti(L, LUA_REGISTRYINDEX, LUA_RIDX_MAINTHREAD);
    lua_State* const m = lua_tothread(L, -1);
    lua_pop(L, 1);
    return m != nullptr ? m : L;
}

// The runner table of L, pushed.
bool pushRunner(lua_State* L) {
    if (lua_getfield(L, LUA_REGISTRYINDEX, kRegKey) == LUA_TTABLE)
        return true;
    lua_pop(L, 1);
    return false;
}

// Calls runner.<name> with the value at the top as its argument (or none), as a protected call on L.
bool callRunner(lua_State* L, const char* name, int nargs, int nresults, std::string& err) {
    if (!pushRunner(L)) {
        lua_pop(L, nargs);
        err = "no cutscene runner";
        return false;
    }
    lua_getfield(L, -1, name);
    lua_remove(L, -2);
    lua_insert(L, -(nargs + 1));
    return modCallProtected(L, nargs, nresults, err);
}

int luaPlay(lua_State* L) {
    Pod p;
    begin(L, p, "play", true);
    luaL_checktype(L, 1, LUA_TTABLE);
    if (g_owner != nullptr && g_owner != mainOf(L))
        return luaL_error(L, "cutscene.play: another mod's cutscene (%s) is playing", g_name);
    if (!pushRunner(L))
        return luaL_error(L, "cutscene.play: no cutscene runner");
    lua_getfield(L, -1, "play");
    lua_pushvalue(L, 1);
    lua_call(L, 1, 1);
    std::snprintf(g_name, sizeof g_name, "%s", lua_tostring(L, -1) != nullptr ? lua_tostring(L, -1) : "cutscene");
    g_owner = mainOf(L);
    return 0;
}

int luaActive(lua_State* L) {
    lua_pushboolean(L, g_owner != nullptr);
    if (g_owner == nullptr)
        return 1;
    lua_pushstring(L, g_name);
    return 2;
}

int luaSkip(lua_State* L) {
    if (g_owner == nullptr) {
        lua_pushboolean(L, 0);
        return 1;
    }
    if (g_owner != mainOf(L))
        return luaL_error(L, "cutscene.skip: the cutscene playing is another mod's");
    if (!pushRunner(L))
        return luaL_error(L, "cutscene.skip: no cutscene runner");
    lua_getfield(L, -1, "skip");
    lua_call(L, 0, 1);
    return 1;
}

// Calls runner.<name> with the arguments on the stack, raising as it raises; its results stay.
int callRunnerRaising(lua_State* L, const char* name, int nresults) {
    const int nargs = lua_gettop(L);
    if (!pushRunner(L))
        return luaL_error(L, "shrine.%s: no cutscene runner", name);
    lua_getfield(L, -1, name);
    lua_remove(L, -2);
    lua_insert(L, 1);
    lua_call(L, nargs, nresults);
    return nresults;
}

// shrine.hints(h, hints [, {name = s}]): the hints of colossus h's fights; nil hints removes them.
int luaShrineHints(lua_State* L) {
    luaL_checkinteger(L, 1);
    if (!lua_isnoneornil(L, 2))
        luaL_checktype(L, 2, LUA_TTABLE);
    if (!lua_isnoneornil(L, 3))
        luaL_checktype(L, 3, LUA_TTABLE);
    lua_settop(L, 3);
    return callRunnerRaising(L, "hints", 0);
}

// shrine.tries(name [, n]) -> the fights begun under that name since its colossus was last defeated.
int luaShrineTries(lua_State* L) {
    luaL_checkstring(L, 1);
    if (!lua_isnoneornil(L, 2))
        luaL_checkinteger(L, 2);
    lua_settop(L, 2);
    return callRunnerRaising(L, "tries", 1);
}

// shrine.load(name) -> {lines, voice, hints} from data/shrine/<name>.json, checked.
int luaShrineLoad(lua_State* L) {
    luaL_checkstring(L, 1);
    lua_settop(L, 1);
    return callRunnerRaising(L, "shrine_load", 1);
}

// shrine.state() -> {armed, playing, lines_shown, hint_showing}.
int luaShrineState(lua_State* L) {
    lua_settop(L, 0);
    return callRunnerRaising(L, "state", 1);
}

// cutscene.load(name [, {colossus = h}]) -> the table cutscene.play takes, from data/cutscenes/<name>.json.
int luaLoad(lua_State* L) {
    luaL_checkstring(L, 1);
    if (!lua_isnoneornil(L, 2))
        luaL_checktype(L, 2, LUA_TTABLE);
    lua_settop(L, 2);
    if (!pushRunner(L))
        return luaL_error(L, "cutscene.load: no cutscene runner");
    lua_getfield(L, -1, "load");
    lua_pushvalue(L, 1);
    lua_pushvalue(L, 2);
    lua_call(L, 2, 1);
    return 1;
}

// The workbench director's preview: a saved cut played through cutscene.play in its mod's state.
struct Preview {
    std::string mod, name, state;
    int handle = 0;
    bool queued = false;
    lua_State* L = nullptr;
};
Preview& preview() {
    static Preview p;
    return p;
}

const char* const kPreviewChunk =
    "local n, h = ...\ncutscene.play(cutscene.load(n, h ~= 0 and { colossus = h } or nil))\n";

void servePreview() {
    Preview& pv = preview();
    if (!pv.queued)
        return;
    pv.queued = false;
    lua_State* const L = modStateOf(pv.mod);
    if (L == nullptr) {
        pv.state = "failed: the mod " + pv.mod + " is not running";
        return;
    }
    if (g_owner != nullptr) {
        pv.state = std::string("failed: a cutscene (") + g_name + ") is playing";
        return;
    }
    if (luaL_loadbufferx(L, kPreviewChunk, std::strlen(kPreviewChunk), "=workbench preview", "t") != LUA_OK) {
        pv.state = "failed: the preview chunk did not load";
        lua_pop(L, 1);
        return;
    }
    lua_pushstring(L, pv.name.c_str());
    lua_pushinteger(L, pv.handle);
    std::string err;
    ++g_modGameContext;
    const bool ok = modCallProtected(L, 2, 0, err);
    --g_modGameContext;
    if (!ok) {
        pv.state = "failed: " + err;
        return;
    }
    pv.L = L;
    pv.state = "playing";
    std::fprintf(stderr, "[cutscene] workbench preview of %s/%s through cutscene.play\n", pv.mod.c_str(),
                 pv.name.c_str());
}

}  // namespace

void modCutscenePreview(const std::string& mod, const std::string& name, int handle) {
    Preview& pv = preview();
    pv.mod = mod;
    pv.name = name;
    pv.handle = handle;
    pv.queued = true;
    pv.L = nullptr;
    pv.state = "queued";
}

std::string modCutscenePreviewState() {
    return preview().state;
}

void modCutsceneOpen(lua_State* L) {
    static const luaL_Reg kFns[] = {
        {"play", luaPlay}, {"active", luaActive}, {"skip", luaSkip}, {"load", luaLoad}, {nullptr, nullptr}};
    luaL_newlib(L, kFns);
    lua_setglobal(L, "cutscene");

    if (luaL_loadbufferx(L, kRunner, std::strlen(kRunner), "=cutscene", "t") != LUA_OK) {
        lua_pop(L, 1);
        return;
    }
    lua_pushcfunction(L, luaOp);
    for (const char* g : {"colossus", "screen", "sound", "log", "json", "ambient", "weather"})
        lua_getglobal(L, g);
    lua_pushcfunction(L, luaSoundFile);
    if (lua_pcall(L, 9, 1, 0) != LUA_OK || !lua_istable(L, -1)) {
        lua_pop(L, 1);
        return;
    }
    lua_setfield(L, LUA_REGISTRYINDEX, kRegKey);

    static const luaL_Reg kShrineFns[] = {{"hints", luaShrineHints},
                                          {"tries", luaShrineTries},
                                          {"load", luaShrineLoad},
                                          {"state", luaShrineState},
                                          {nullptr, nullptr}};
    luaL_newlib(L, kShrineFns);
    lua_setglobal(L, "shrine");
}

void modCutsceneForget(lua_State* L) {
    if (preview().L == L)
        preview().L = nullptr;
    if (g_owner != L)
        return;
    std::string err;
    callRunner(L, "abort", 0, 0, err);
    g_owner = nullptr;
}

void modCutsceneTick() {
    servePreview();
    Preview& pv = preview();
    if (pv.L != nullptr && g_owner != pv.L) {
        pv.state = "done";
        pv.L = nullptr;
    }
    lua_State* const L = g_owner;
    if (L == nullptr || modStateBusyElsewhere(L))
        return;
    std::string err;
    ++g_modGameContext;
    const bool ok = callRunner(L, "tick", 0, 1, err);
    --g_modGameContext;
    if (ok) {
        const bool more = lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
        if (!more && g_owner == L) {
            // The runner may have started another cutscene from on_end.
            if (pushRunner(L)) {
                lua_getfield(L, -1, "active");
                lua_call(L, 0, 1);
                const bool again = lua_toboolean(L, -1) != 0;
                lua_pop(L, 2);
                if (!again)
                    g_owner = nullptr;
            } else {
                g_owner = nullptr;
            }
        }
        return;
    }
    modReportError(L, "cutscene", err);
    ++g_modGameContext;
    callRunner(L, "abort", 0, 0, err);
    --g_modGameContext;
    g_owner = nullptr;
}

}  // namespace platform
}  // namespace kernel
