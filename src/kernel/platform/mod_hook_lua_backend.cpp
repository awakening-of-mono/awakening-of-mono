// Mods step 4: the Lua `hook` and `game` tables, the dispatch behind
// AOM_MOD_HOOK, native rules, batched observers and the hook trace. Built with /EHs like mod_lua_backend.cpp: Lua
// raises errors by longjmp through the C functions below, which hold no C++ object with a destructor across a call
// that raises.
// The dispatch works by index into the registered table and needs no game ids; test_kernel registers its own.
#define AOM_MOD_HOOK_NO_IDS
#include "mod_hook_lua_backend.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include "mod_lua_include_backend.h"
#include <imgui.h>

#include "mod_data_lua_backend.h"

#if AOM_MOD_HOOKS
#include "../memory/ps2_memory.h"
#include "mod_binding_backend.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <sys/uio.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach/mach.h>
#include <mach/mach_vm.h>
#endif
#endif
#endif

namespace kernel {
namespace platform {

#if !AOM_MOD_HOOKS

// A measurement build (AOM_MOD_HOOKS=OFF): no body carries a hook line. Hooks register so a mod still loads, and say
// once that they do not fire; game.call cannot return anything, so it raises.
namespace {

int luaHookRegister(lua_State* L) {
    lua_getfield(L, LUA_REGISTRYINDEX, "aom.hook.warned");
    const bool warned = lua_toboolean(L, -1);
    lua_pop(L, 1);
    if (!warned) {
        lua_pushboolean(L, 1);
        lua_setfield(L, LUA_REGISTRYINDEX, "aom.hook.warned");
        modWriteLog(L, "warn", "hooks do not fire in this exe: it is built without them (AOM_MOD_HOOKS=OFF)");
    }
    lua_pushinteger(L, 0);
    return 1;
}

int luaHookRemove(lua_State* L) {
    lua_pushboolean(L, 0);
    return 1;
}

int luaHookList(lua_State* L) {
    lua_newtable(L);
    return 1;
}

int luaGameCallIndex(lua_State* L) {
    return luaL_error(L, "game.call.%s: this exe is built without game.call (AOM_MOD_HOOKS=OFF)",
                      luaL_checkstring(L, 2));
}

}  // namespace

bool modHooksBuilt() {
    return false;
}

void modHooksOpen(lua_State* L) {
    lua_createtable(L, 0, 6);
    for (const char* fn : {"add", "rule", "observe"}) {
        lua_pushcfunction(L, luaHookRegister);
        lua_setfield(L, -2, fn);
    }
    lua_pushcfunction(L, luaHookRemove);
    lua_setfield(L, -2, "remove");
    lua_pushcfunction(L, luaHookList);
    lua_setfield(L, -2, "list");
    static const char skip = 0;
    lua_pushlightuserdata(L, const_cast<char*>(&skip));
    lua_setfield(L, -2, "skip");
    lua_setglobal(L, "hook");
    lua_createtable(L, 0, 1);
    lua_newtable(L);
    lua_createtable(L, 0, 1);
    lua_pushcfunction(L, luaGameCallIndex);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    lua_setfield(L, -2, "call");
    lua_setglobal(L, "game");
}

void modHooksForget(lua_State*) {}
void modHooksTick() {}
void modHooksFrame() {}

void modHooksDrawTab() {
    if (ImGui::BeginTabItem("Hooks")) {
        ImGui::TextWrapped("This exe is built without hooks and game.call (AOM_MOD_HOOKS=OFF).");
        ImGui::EndTabItem();
    }
}

bool modHooksSetTraced(const char*, bool) {
    return false;
}
std::vector<ModHookTraceLine> modHooksTrace() {
    return {};
}
ModHookCounts modHooksCounts(const char*) {
    return {};
}

#else

using modhook::ArgInfo;
using modhook::Binding;
using modhook::Frame;
using modhook::Kind;
using modhook::Value;

namespace {

constexpr int kTraceSize = 512;
constexpr int kObserveDefault = 256;
constexpr int kObserveMax = 4096;

enum RuleOp { kScale, kSet, kAdd, kMin, kMax, kOpCount };
const char* const kOpNames[kOpCount] = {"scale", "set", "add", "min", "max"};

struct LuaHook {
    int handle = 0;
    lua_State* L = nullptr;
    int pre = LUA_NOREF;
    int post = LUA_NOREF;
    int running = 0;  // a hook does not fire for calls made from inside itself
    bool enabled = true;
};

struct Rule {
    int handle = 0;
    lua_State* L = nullptr;
    int arg = -1;  // -1: the result
    RuleOp op = kSet;
    double v = 0.0;
    bool enabled = true;
};

struct Observer {
    int handle = 0;
    lua_State* L = nullptr;
    int fn = LUA_NOREF;
    int max = kObserveDefault;
    std::vector<Value> buf;  // nargs + 1 values per call, the last the result
    int count = 0;
    long long dropped = 0;
    bool enabled = true;
};

struct Slot {
    std::vector<LuaHook> hooks;
    std::vector<Rule> rules;
    std::vector<Observer> observers;
    ModHostHook host = nullptr;
    ModHostHook hostAfter = nullptr;
    bool traced = false;
    unsigned long long calls = 0, skips = 0, busy = 0;
};

enum TraceBits : std::uint8_t { kTrSkipped = 1, kTrRuled = 2, kTrPre = 4, kTrPost = 8, kTrBusy = 16 };

struct TraceEntry {
    unsigned tick = 0;
    int id = 0;
    Value args[modhook::kMaxArgs];
    Value ret;
    std::uint8_t bits = 0;
};

struct Hooks {
    std::vector<Binding> table;  // by id; nargs -1 where no hook line registered the id
    std::vector<std::vector<ArgInfo>> argInfo;
    std::size_t count = 0;
    std::size_t present = 0;
    std::unordered_map<std::string, int> byName;
    std::vector<std::vector<std::string>> argNames;
    std::vector<Slot> slots;
    int nextHandle = 1;
    unsigned tick = 0;
    TraceEntry trace[kTraceSize];
    int traceNext = 0;
    int traceCount = 0;
    char filter[64] = {};
};

Hooks& hooks() {
    static Hooks h;
    return h;
}

// AOM_MOD_CALL_COUNTS=<file>: every hookable function runs through its hook line, and at exit the file gets each
// one's calls and its most calls in one frame (tools/gen_mod_hot_list.py reads it).
struct CallCounts {
    bool on = false;
    std::string path;
    unsigned long long frames = 0;
    std::vector<unsigned long long> last;
    std::vector<unsigned long long> peak;
    std::vector<unsigned long long> hostArgs;  // calls with an argument or result in host memory
};

CallCounts& callCounts() {
    static CallCounts c;
    return c;
}

void writeCallCounts() {
    CallCounts& c = callCounts();
    Hooks& h = hooks();
    std::FILE* f = std::fopen(c.path.c_str(), "w");
    if (!f)
        return;
    std::fprintf(f, "# frames=%llu registered=%zu of %zu\nname,calls,peak_per_frame\n", c.frames, h.present, h.count);
    for (std::size_t id = 0; id < h.count; ++id)
        if (h.table[id].nargs >= 0)
            std::fprintf(f, "%s,%llu,%llu\n", h.table[id].name, h.slots[id].calls, c.peak[id]);
    // Comment lines (gen_mod_hot_list.py skips them): the functions whose calls passed host memory, which Lua sees
    // as a copy.
    for (std::size_t id = 0; id < h.count; ++id)
        if (c.hostArgs[id] != 0)
            std::fprintf(f, "# host memory: %s,%llu\n", h.table[id].name, c.hostArgs[id]);
    std::fclose(f);
}

void refresh(int id) {
    const Slot& s = hooks().slots[id];
    bool on = s.traced || callCounts().on || s.host != nullptr || s.hostAfter != nullptr;
    for (const LuaHook& x : s.hooks)
        on = on || x.enabled;
    for (const Rule& x : s.rules)
        on = on || x.enabled;
    for (const Observer& x : s.observers)
        on = on || x.enabled;
    modhook::g_on[id] = on ? 1 : 0;
}

const Binding* bindingNamed(const char* name) {
    Hooks& h = hooks();
    auto it = h.byName.find(name);
    return it == h.byName.end() ? nullptr : &h.table[it->second];
}

// ------------------------------------------------ values between C++ and Lua

bool intFits(const ArgInfo& a, long long v) {
    if (a.size >= 8)
        return true;
    const int bits = a.size * 8;
    const long long smin = -(1ll << (bits - 1));
    const long long umax = static_cast<long long>((1ull << bits) - 1);
    return v >= smin && v <= umax;
}

long long fitInt(const ArgInfo& a, long long v) {
    if (a.size >= 8)
        return v;
    const int bits = a.size * 8;
    const long long lo = a.isSigned ? -(1ll << (bits - 1)) : 0;
    const long long hi = a.isSigned ? (1ll << (bits - 1)) - 1 : static_cast<long long>((1ull << bits) - 1);
    return std::min(std::max(v, lo), hi);
}

bool mappedFor(const ArgInfo& a, std::uint64_t addr) {
    return addr == 0 || modHostRange(addr, a.size ? a.size : 1) != nullptr;
}

// ------------------------------------------------ host memory behind an argument
// The port passes some pointer and reference arguments from the host's own memory: a fiber's stack local, a host
// table. Such an address lies above 4 GB, where mem and the struct views (PS2 addresses) cannot reach. Lua gets the
// address of a copy in the host arena instead: kHostWindow bytes from the pointer, or the pointee's size when larger,
// read only from pages the host can read. A hook's copy is taken before its Lua call and written back where Lua
// changed it; an observer's is taken when the call returns and lasts until its observer has run.
constexpr std::uint32_t kHostWindow = 64;
constexpr std::uint32_t kHostWindowMax = 256;
constexpr std::size_t kFramePoolBytes = 64 * 1024;
constexpr std::size_t kTickPoolBytes = 1024 * 1024;

bool hostMemory(const ArgInfo& a, const Value& v) {
    return (a.kind == Kind::Ptr || a.kind == Kind::Ref) && static_cast<std::uint64_t>(v.i) > 0xFFFFFFFFull;
}

std::uint32_t hostWindow(const ArgInfo& a) {
    const std::uint32_t n = a.size >= 255 ? kHostWindowMax : std::max<std::uint32_t>(a.size, kHostWindow);
    return (n + 15u) & ~15u;
}

// How many of n bytes from p the host can read (write) without a fault, stopping at the first page it cannot.
std::size_t hostAccessible(std::uintptr_t p, std::size_t n, bool write) {
#ifdef _WIN32
    std::size_t ok = 0;
    while (ok < n) {
        MEMORY_BASIC_INFORMATION mbi;
        if (VirtualQuery(reinterpret_cast<const void*>(p + ok), &mbi, sizeof mbi) != sizeof mbi)
            break;
        const DWORD prot = mbi.Protect & 0xFFu;
        const bool readable = prot == PAGE_READONLY || prot == PAGE_READWRITE || prot == PAGE_WRITECOPY ||
                              prot == PAGE_EXECUTE_READ || prot == PAGE_EXECUTE_READWRITE ||
                              prot == PAGE_EXECUTE_WRITECOPY;
        const bool writable = prot == PAGE_READWRITE || prot == PAGE_EXECUTE_READWRITE;
        if (mbi.State != MEM_COMMIT || (mbi.Protect & PAGE_GUARD) != 0 || !(write ? writable : readable))
            break;
        const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
        ok = std::min<std::size_t>(n, end - p);
    }
    return ok;
#else
    // The page the pointer is in is the callee's own; a later page only when the kernel can copy a byte of it.
    const long pageSize = sysconf(_SC_PAGESIZE);
    const std::uintptr_t page = pageSize > 0 ? static_cast<std::uintptr_t>(pageSize) : 4096u;
    std::size_t ok = std::min<std::size_t>(n, page - (p & (page - 1)));
#if defined(__linux__)
    while (ok < n) {
        std::uint8_t byte = 0;
        struct iovec local = {&byte, 1};
        struct iovec remote = {reinterpret_cast<void*>(p + ok), 1};
        if (process_vm_readv(getpid(), &local, 1, &remote, 1, 0) != 1 ||
            (write && process_vm_writev(getpid(), &local, 1, &remote, 1, 0) != 1))
            break;
        ok = std::min<std::size_t>(n, ok + page);
    }
#elif defined(__APPLE__)
    while (ok < n) {
        const mach_vm_address_t want = hostaddr::real(reinterpret_cast<const void*>(p)) + ok;
        mach_vm_address_t at = want;
        mach_vm_size_t size = 0;
        vm_region_basic_info_data_64_t info{};
        mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t object = MACH_PORT_NULL;
        if (mach_vm_region(mach_task_self(), &at, &size, VM_REGION_BASIC_INFO_64,
                           reinterpret_cast<vm_region_info_t>(&info), &count, &object) != KERN_SUCCESS ||
            at > want || (info.protection & (write ? VM_PROT_WRITE : VM_PROT_READ)) == 0)
            break;
        ok = std::min<std::size_t>(n, ok + static_cast<std::size_t>(at + size - want));
    }
#endif
    return ok;
#endif
}

struct HostPool {
    std::size_t cap = 0;
    std::uintptr_t base = 0;
    std::size_t used = 0;
};

HostPool& framePool() {
    static HostPool p{kFramePoolBytes};
    return p;
}

HostPool& tickPool() {
    static HostPool p{kTickPoolBytes};
    return p;
}

std::uint8_t* poolTake(HostPool& p, std::size_t n) {
    if (p.base == 0) {
        p.base = ::kernel::ps2mem::createPartition(p.cap, 16);
        if (p.base == 0)
            p.cap = 0;
    }
    n = (n + 15u) & ~std::size_t{15u};
    if (p.used + n > p.cap)
        return nullptr;
    std::uint8_t* const r = reinterpret_cast<std::uint8_t*>(p.base + p.used);
    p.used += n;
    return r;
}

// A copy of the window behind v in the pool, whose address replaces v; with `kept`, a second copy after it to tell
// what Lua changed.
bool copyHost(HostPool& pool, const ArgInfo& a, Value& v, bool kept) {
    const std::uint32_t w = hostWindow(a);
    std::uint8_t* const c = poolTake(pool, kept ? 2u * w : w);
    if (c == nullptr)
        return false;
    const std::uintptr_t from = static_cast<std::uintptr_t>(v.i);
    const std::size_t n = hostAccessible(from, w, false);
    std::memcpy(c, reinterpret_cast<const void*>(from), n);
    std::memset(c + n, 0, w - n);
    if (kept)
        std::memcpy(c + w, c, w);
    v.i = static_cast<long long>(reinterpret_cast<std::uintptr_t>(c));
    return true;
}

// The bytes Lua changed in a hook's copy, written back to the host memory it was taken from.
void writeBackHost(const ArgInfo& a, const Value& host, const Value& shown) {
    const std::uint32_t w = hostWindow(a);
    const std::uint8_t* const c = reinterpret_cast<const std::uint8_t*>(static_cast<std::uintptr_t>(shown.i));
    std::uint8_t* const to = reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(host.i));
    std::size_t room = 0;
    bool asked = false;
    for (std::uint32_t k = 0; k < w; ++k) {
        if (c[k] == c[w + k])
            continue;
        if (!asked) {
            room = hostAccessible(reinterpret_cast<std::uintptr_t>(to), w, true);
            asked = true;
        }
        if (k < room)
            to[k] = c[k];
    }
}

// What a hook's Lua call is shown for f's arguments and result: host memory behind one replaced by a copy.
struct Shown {
    Value v[modhook::kMaxArgs + 1];
    bool copied[modhook::kMaxArgs + 1] = {};
};

void showFrame(const Binding& b, const Frame& f, bool withRet, Shown& s) {
    for (int i = 0; i <= b.nargs; ++i) {
        const bool ret = i == b.nargs;
        if (ret && !withRet)
            break;
        const ArgInfo& a = ret ? b.ret : b.args[i];
        s.v[i] = ret ? f.ret : f.args[i];
        if (hostMemory(a, s.v[i]))
            s.copied[i] = copyHost(framePool(), a, s.v[i], true);
    }
}

void writeBackFrame(const Binding& b, const Frame& f, const Shown& s) {
    for (int i = 0; i <= b.nargs; ++i)
        if (s.copied[i])
            writeBackHost(i == b.nargs ? b.ret : b.args[i], i == b.nargs ? f.ret : f.args[i], s.v[i]);
}

void pushValue(lua_State* L, const ArgInfo& a, const Value& v) {
    switch (a.kind) {
    case Kind::Bool:
        lua_pushboolean(L, v.i != 0);
        return;
    case Kind::Int:
        lua_pushinteger(L, static_cast<lua_Integer>(v.i));
        return;
    case Kind::Float:
        lua_pushnumber(L, v.f);
        return;
    case Kind::Ptr:
    case Kind::Ref:
        if (a.view >= 0 && v.i != 0 && modDataPushView(L, static_cast<std::uint64_t>(v.i), a.view))
            return;
        lua_pushinteger(L, static_cast<lua_Integer>(v.i));
        return;
    case Kind::Fn:
        lua_pushinteger(L, static_cast<lua_Integer>(v.i));
        return;
    case Kind::None:
        lua_pushnil(L);
        return;
    }
}

// Lua value at idx -> v, or false with the reason. `same` is the value the call already had: a pointer equal to it
// passes unchecked (it can be a host pointer the PS2 map does not hold), and a reference may only keep it.
bool toValueText(lua_State* L, int idx, const ArgInfo& a, Value& v, const Value* same, std::string& why) {
    const int t = lua_type(L, idx);
    switch (a.kind) {
    case Kind::Bool:
        if (t == LUA_TBOOLEAN) {
            v.i = lua_toboolean(L, idx) ? 1 : 0;
            return true;
        }
        if (t == LUA_TNUMBER && lua_isinteger(L, idx)) {
            v.i = lua_tointeger(L, idx) != 0 ? 1 : 0;
            return true;
        }
        why = std::string("a boolean expected, got a ") + lua_typename(L, t);
        return false;
    case Kind::Int: {
        int ok = 0;
        const lua_Integer n = lua_tointegerx(L, idx, &ok);
        if (t != LUA_TNUMBER || !ok) {
            why = t == LUA_TNUMBER ? "an integer expected, got a fraction"
                                   : std::string("an integer expected, got a ") + lua_typename(L, t);
            return false;
        }
        if (!intFits(a, n)) {
            why = "integer " + std::to_string(static_cast<long long>(n)) + " does not fit " +
                  std::to_string(a.size * 8) + " bits";
            return false;
        }
        v.i = n;
        return true;
    }
    case Kind::Float:
        if (t != LUA_TNUMBER) {
            why = std::string("a number expected, got a ") + lua_typename(L, t);
            return false;
        }
        v.f = lua_tonumber(L, idx);
        return true;
    case Kind::Ptr:
    case Kind::Ref: {
        std::uint64_t addr = 0;
        if (t == LUA_TNIL && a.kind == Kind::Ptr) {
            addr = 0;
        } else if (t == LUA_TNUMBER && lua_isinteger(L, idx)) {
            addr = static_cast<std::uint64_t>(lua_tointeger(L, idx));
        } else if (std::uint32_t r = 0; t == LUA_TUSERDATA && modDataRefAddress(L, idx, r)) {
            addr = r;
        } else {
            why = std::string("an address or a struct view expected, got a ") + lua_typename(L, t);
            return false;
        }
        if (same && static_cast<std::uint64_t>(same->i) == addr) {
            v.i = same->i;
            return true;
        }
        if (a.kind == Kind::Ref) {
            if (same) {
                why = "a reference argument cannot be replaced";
                return false;
            }
            if (addr == 0) {
                why = "a reference argument cannot be 0";
                return false;
            }
        }
        if (!mappedFor(a, addr)) {
            char buf[120];
            std::snprintf(buf, sizeof buf, "0x%llX is outside the mapped PS2 memory",
                          static_cast<unsigned long long>(addr));
            why = buf;
            return false;
        }
        v.i = static_cast<long long>(addr);
        return true;
    }
    case Kind::Fn:
        if (same && t == LUA_TNUMBER && lua_isinteger(L, idx) && lua_tointeger(L, idx) == same->i) {
            v.i = same->i;
            return true;
        }
        why = "a function pointer cannot be replaced from Lua";
        return false;
    case Kind::None:
        why = "no value expected";
        return false;
    }
    return false;
}

// The same, with the reason in a fixed buffer: a caller that raises next holds no std::string across lua_error.
struct Why {
    char text[200] = {};
};

bool toValue(lua_State* L, int idx, const ArgInfo& a, Value& v, const Value* same, Why& why) {
    std::string w;
    const bool ok = toValueText(L, idx, a, v, same, w);
    if (!ok)
        std::snprintf(why.text, sizeof why.text, "%s", w.c_str());
    return ok;
}

bool sameValue(const ArgInfo& a, const Value& x, const Value& y) {
    return a.kind == Kind::Float ? (x.f == y.f || (std::isnan(x.f) && std::isnan(y.f))) : x.i == y.i;
}

void applyRule(const Rule& r, const ArgInfo& a, Value& v) {
    if (a.kind == Kind::Float) {
        switch (r.op) {
        case kScale:
            v.f *= r.v;
            break;
        case kSet:
            v.f = r.v;
            break;
        case kAdd:
            v.f += r.v;
            break;
        case kMin:
            v.f = std::max(v.f, r.v);
            break;
        case kMax:
            v.f = std::min(v.f, r.v);
            break;
        default:
            break;
        }
        return;
    }
    if (a.kind == Kind::Bool) {
        v.i = r.v != 0.0 ? 1 : 0;
        return;
    }
    double x = static_cast<double>(v.i);
    switch (r.op) {
    case kScale:
        x = std::trunc(x * r.v);
        break;
    case kSet:
        x = r.v;
        break;
    case kAdd:
        x += r.v;
        break;
    case kMin:
        x = std::max(x, r.v);
        break;
    case kMax:
        x = std::min(x, r.v);
        break;
    default:
        break;
    }
    x = std::max(-9.2e18, std::min(9.2e18, x));
    v.i = fitInt(a, static_cast<long long>(x));
}

// ------------------------------------------------ Lua calls of hooks

void pushArgsTable(lua_State* L, int id, const Value* args) {
    Hooks& h = hooks();
    const Binding& b = h.table[id];
    lua_createtable(L, 0, b.nargs);
    for (int i = 0; i < b.nargs; ++i) {
        pushValue(L, b.args[i], args[i]);
        lua_setfield(L, -2, h.argNames[id][i].c_str());
    }
}

const char* const kSkipKey = "aom.hook.skip";

void pushSkip(lua_State* L) {
    lua_pushlightuserdata(L, const_cast<char*>(kSkipKey));
}

[[noreturn]] void raise(lua_State* L, const char* what, const char* name, const Why& why) {
    luaL_error(L, "%s%s: %s", what, name, why.text);
    std::abort();
}

// upvalues: Frame*, the hook's function ref, 1 = pre / 0 = post
int luaRunHook(lua_State* L) {
    Frame& f = *static_cast<Frame*>(lua_touserdata(L, lua_upvalueindex(1)));
    const int ref = static_cast<int>(lua_tointeger(L, lua_upvalueindex(2)));
    const bool pre = lua_toboolean(L, lua_upvalueindex(3)) != 0;
    Hooks& h = hooks();
    const Binding& b = h.table[f.id];
    lua_settop(L, 0);
    lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
    Shown shown;
    showFrame(b, f, !pre && f.hasRet, shown);
    pushArgsTable(L, f.id, shown.v);
    const int argsIdx = 2;
    int nargs = 1;
    if (!pre && f.hasRet) {
        pushValue(L, b.ret, shown.v[b.nargs]);
        nargs = 2;
    }
    lua_pushvalue(L, argsIdx);
    lua_insert(L, 1);  // keep the table below the function
    lua_call(L, nargs, 2);
    writeBackFrame(b, f, shown);
    // stack: args table, result 1, result 2
    Why why;
    if (pre) {
        Value next[modhook::kMaxArgs];
        bool changed = false;
        for (int i = 0; i < b.nargs; ++i) {
            lua_getfield(L, 1, h.argNames[f.id][i].c_str());
            if (!toValue(L, -1, b.args[i], next[i], &shown.v[i], why))
                raise(L, "args.", h.argNames[f.id][i].c_str(), why);
            if (shown.copied[i] && next[i].i == shown.v[i].i)
                next[i] = f.args[i];
            changed = changed || !sameValue(b.args[i], next[i], f.args[i]);
            lua_pop(L, 1);
        }
        bool skip = false;
        Value ret;
        pushSkip(L);
        if (lua_rawequal(L, 2, -1)) {
            skip = true;
            if (f.hasRet && !lua_isnil(L, 3) && !toValue(L, 3, b.ret, ret, nullptr, why))
                raise(L, "the result after hook.skip", "", why);
            if (b.ret.kind == Kind::Ref)
                luaL_error(L, "%s returns a reference, so hook.skip cannot replace its body", b.name);
        }
        lua_pop(L, 1);
        if (changed) {
            for (int i = 0; i < b.nargs; ++i)
                f.args[i] = next[i];
            f.argsChanged = true;
        }
        if (skip) {
            f.skip = true;
            f.ret = ret;
        }
    } else if (f.hasRet && !lua_isnil(L, 2)) {
        Value ret;
        if (!toValue(L, 2, b.ret, ret, &shown.v[b.nargs], why))
            raise(L, "the result", "", why);
        f.ret = shown.copied[b.nargs] && ret.i == shown.v[b.nargs].i ? f.ret : ret;
    }
    return 0;
}

// Runs one hook's pre or post under a protected call. A hook that errors is turned off and reported.
void runLuaHook(int id, std::size_t k, Frame& f, bool pre) {
    Hooks& h = hooks();
    LuaHook& x = h.slots[id].hooks[k];
    lua_State* L = x.L;
    const int ref = pre ? x.pre : x.post;
    const int handle = x.handle;
    ++x.running;
    ++g_modGameContext;
    lua_pushlightuserdata(L, &f);
    lua_pushinteger(L, ref);
    lua_pushboolean(L, pre ? 1 : 0);
    lua_pushcclosure(L, luaRunHook, 3);
    std::string err;
    const std::size_t copies = framePool().used;  // the call's copies of host memory, nested calls' above them
    const bool ok = modCallProtected(L, 0, 0, err);
    framePool().used = copies;
    --g_modGameContext;
    // the vector may have grown during the call
    for (LuaHook& y : h.slots[id].hooks) {
        if (y.handle != handle)
            continue;
        --y.running;
        if (!ok) {
            y.enabled = false;
            modReportError(L, std::string("hook ") + h.table[id].name + (pre ? " pre" : " post") + " (now off)", err);
            refresh(id);
        }
        break;
    }
}

void traceCall(int id, const Frame& f, std::uint8_t bits) {
    Hooks& h = hooks();
    TraceEntry& e = h.trace[h.traceNext];
    e.tick = h.tick;
    e.id = id;
    for (int i = 0; i < f.nargs; ++i)
        e.args[i] = f.args[i];
    e.ret = f.ret;
    e.bits = bits;
    h.traceNext = (h.traceNext + 1) % kTraceSize;
    h.traceCount = std::min(h.traceCount + 1, kTraceSize);
}

std::string formatValue(const ArgInfo& a, const Value& v) {
    char buf[64];
    switch (a.kind) {
    case Kind::Bool:
        return v.i ? "true" : "false";
    case Kind::Int:
        std::snprintf(buf, sizeof buf, "%lld", v.i);
        return buf;
    case Kind::Float:
        std::snprintf(buf, sizeof buf, "%.6g", v.f);
        return buf;
    case Kind::Ptr:
    case Kind::Ref:
    case Kind::Fn:
        std::snprintf(buf, sizeof buf, "0x%llX", static_cast<unsigned long long>(v.i));
        return buf;
    default:
        return "?";
    }
}

std::string formatEntry(const TraceEntry& e) {
    Hooks& h = hooks();
    const Binding& b = h.table[e.id];
    std::string s = b.name;
    s += "(";
    for (int i = 0; i < b.nargs; ++i) {
        if (i)
            s += ", ";
        s += h.argNames[e.id][i] + "=" + formatValue(b.args[i], e.args[i]);
    }
    s += ")";
    if (b.ret.kind != Kind::None)
        s += " -> " + formatValue(b.ret, e.ret);
    static const char* const kBits[] = {"skipped", "rule", "pre", "post", "busy"};
    for (int k = 0; k < 5; ++k)
        if (e.bits & (1u << k))
            s += std::string(" [") + kBits[k] + "]";
    return s;
}

// ------------------------------------------------ Lua API: hook

// Hooks belong to the mod's main state: one registered inside a coroutine must outlive that coroutine.
lua_State* mainOf(lua_State* L) {
    lua_rawgeti(L, LUA_REGISTRYINDEX, LUA_RIDX_MAINTHREAD);
    lua_State* main = lua_tothread(L, -1);
    lua_pop(L, 1);
    return main;
}

const Binding* checkName(lua_State* L, int idx, const char* fn) {
    const char* name = luaL_checkstring(L, idx);
    const Binding* b = bindingNamed(name);
    if (!b)
        luaL_error(L, "hook.%s: no hookable function named %s", fn, name);
    return b;
}

int luaHookAdd(lua_State* L) {
    const Binding* b = checkName(L, 1, "add");
    const bool hasPre = !lua_isnoneornil(L, 2), hasPost = !lua_isnoneornil(L, 3);
    if (hasPre)
        luaL_checktype(L, 2, LUA_TFUNCTION);
    if (hasPost)
        luaL_checktype(L, 3, LUA_TFUNCTION);
    if (!hasPre && !hasPost)
        return luaL_error(L, "hook.add(%s): give a pre function, a post function, or both", b->name);
    if (b->flags & modhook::kFlagHot)
        return luaL_error(L,
                          "hook.add(%s): %s is hot (more than %d calls a frame, measured or in a fight), so it "
                          "takes no Lua hook; use hook.rule to change its arguments or result, or hook.observe to "
                          "see its calls once a tick",
                          b->name, b->name, modhook::kHotCallsPerFrame);
    LuaHook x;
    x.L = mainOf(L);
    if (hasPost) {
        lua_pushvalue(L, 3);
        x.post = luaL_ref(L, LUA_REGISTRYINDEX);
    }
    if (hasPre) {
        lua_pushvalue(L, 2);
        x.pre = luaL_ref(L, LUA_REGISTRYINDEX);
    }
    Hooks& h = hooks();
    x.handle = h.nextHandle++;
    h.slots[b->id].hooks.push_back(x);
    refresh(b->id);
    lua_pushinteger(L, x.handle);
    return 1;
}

int luaHookRule(lua_State* L) {
    const Binding* b = checkName(L, 1, "rule");
    luaL_checktype(L, 2, LUA_TTABLE);
    Rule r;
    r.L = mainOf(L);
    const ArgInfo* target = nullptr;
    lua_getfield(L, 2, "result");
    const bool result = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    lua_getfield(L, 2, "arg");
    const int argType = lua_type(L, -1);
    if (result == (argType != LUA_TNIL)) {
        return luaL_error(L, "hook.rule(%s): give exactly one of arg = <name or index> and result = true", b->name);
    }
    if (result) {
        if (b->ret.kind == Kind::None)
            return luaL_error(L, "hook.rule(%s): it returns nothing", b->name);
        r.arg = -1;
        target = &b->ret;
    } else if (argType == LUA_TNUMBER) {
        const lua_Integer i = lua_tointeger(L, -1);
        if (i < 1 || i > b->nargs)
            return luaL_error(L, "hook.rule(%s): arg %d is not 1..%d", b->name, static_cast<int>(i), b->nargs);
        r.arg = static_cast<int>(i - 1);
    } else {
        const char* name = luaL_checkstring(L, -1);
        const auto& names = hooks().argNames[b->id];
        auto it = std::find(names.begin(), names.end(), std::string(name));
        if (it == names.end())
            return luaL_error(L, "hook.rule(%s): no argument named %s", b->name, name);
        r.arg = static_cast<int>(it - names.begin());
    }
    lua_pop(L, 1);
    if (!target)
        target = &b->args[r.arg];
    if (target->kind != Kind::Int && target->kind != Kind::Float && target->kind != Kind::Bool)
        return luaL_error(L, "hook.rule(%s): a rule changes numbers and booleans only", b->name);
    int ops = 0;
    for (int k = 0; k < kOpCount; ++k) {
        lua_getfield(L, 2, kOpNames[k]);
        if (!lua_isnil(L, -1)) {
            ++ops;
            r.op = static_cast<RuleOp>(k);
            if (lua_isboolean(L, -1))
                r.v = lua_toboolean(L, -1) ? 1.0 : 0.0;
            else
                r.v = luaL_checknumber(L, -1);
        }
        lua_pop(L, 1);
    }
    if (ops != 1)
        return luaL_error(L, "hook.rule(%s): give exactly one of scale, set, add, min, max", b->name);
    if (target->kind == Kind::Bool && r.op != kSet)
        return luaL_error(L, "hook.rule(%s): a boolean takes set only", b->name);
    Hooks& h = hooks();
    r.handle = h.nextHandle++;
    h.slots[b->id].rules.push_back(r);
    refresh(b->id);
    lua_pushinteger(L, r.handle);
    return 1;
}

int luaHookObserve(lua_State* L) {
    const Binding* b = checkName(L, 1, "observe");
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const lua_Integer max = luaL_optinteger(L, 3, kObserveDefault);
    if (max < 1 || max > kObserveMax)
        return luaL_error(L, "hook.observe(%s): at most 1..%d calls a tick", b->name, kObserveMax);
    Observer o;
    o.L = mainOf(L);
    o.max = static_cast<int>(max);
    o.buf.resize(static_cast<std::size_t>(o.max) * (b->nargs + 1));
    lua_pushvalue(L, 2);
    o.fn = luaL_ref(L, LUA_REGISTRYINDEX);
    Hooks& h = hooks();
    o.handle = h.nextHandle++;
    h.slots[b->id].observers.push_back(std::move(o));
    refresh(b->id);
    lua_pushinteger(L, h.nextHandle - 1);
    return 1;
}

int luaHookRemove(lua_State* L) {
    const lua_Integer handle = luaL_checkinteger(L, 1);
    lua_State* const owner = mainOf(L);
    Hooks& h = hooks();
    for (std::size_t id = 0; id < h.slots.size(); ++id) {
        Slot& s = h.slots[id];
        for (LuaHook& x : s.hooks)
            if (x.handle == handle && x.L == owner && x.enabled) {
                x.enabled = false;
                refresh(static_cast<int>(id));
                lua_pushboolean(L, 1);
                return 1;
            }
        for (Rule& x : s.rules)
            if (x.handle == handle && x.L == owner && x.enabled) {
                x.enabled = false;
                refresh(static_cast<int>(id));
                lua_pushboolean(L, 1);
                return 1;
            }
        for (Observer& x : s.observers)
            if (x.handle == handle && x.L == owner && x.enabled) {
                x.enabled = false;
                refresh(static_cast<int>(id));
                lua_pushboolean(L, 1);
                return 1;
            }
    }
    lua_pushboolean(L, 0);
    return 1;
}

const char* kindName(const ArgInfo& a) {
    switch (a.kind) {
    case Kind::Bool:
        return "boolean";
    case Kind::Int:
        return "integer";
    case Kind::Float:
        return "number";
    case Kind::Ptr:
        return "address";
    case Kind::Ref:
        return "reference";
    case Kind::Fn:
        return "function pointer";
    default:
        return "nothing";
    }
}

int luaHookList(lua_State* L) {
    Hooks& h = hooks();
    lua_createtable(L, static_cast<int>(h.present), 0);
    lua_Integer n = 0;
    for (std::size_t id = 0; id < h.count; ++id) {
        const Binding& b = h.table[id];
        if (b.nargs < 0)
            continue;
        lua_createtable(L, 0, 5);
        lua_pushstring(L, b.name);
        lua_setfield(L, -2, "name");
        lua_createtable(L, b.nargs, 0);
        for (int i = 0; i < b.nargs; ++i) {
            lua_createtable(L, 0, 2);
            lua_pushstring(L, h.argNames[id][i].c_str());
            lua_setfield(L, -2, "name");
            lua_pushstring(L, kindName(b.args[i]));
            lua_setfield(L, -2, "type");
            lua_rawseti(L, -2, i + 1);
        }
        lua_setfield(L, -2, "args");
        lua_pushstring(L, kindName(b.ret));
        lua_setfield(L, -2, "result");
        lua_pushboolean(L, (b.flags & modhook::kFlagHot) != 0);
        lua_setfield(L, -2, "hot");
        lua_pushboolean(L, (b.flags & modhook::kFlagYields) != 0);
        lua_setfield(L, -2, "yields");
        lua_rawseti(L, -2, ++n);
    }
    return 1;
}

// ------------------------------------------------ Lua API: game.call

int luaGameCall(lua_State* L) {
    const int id = static_cast<int>(lua_tointeger(L, lua_upvalueindex(1)));
    const Binding& b = hooks().table[id];
    if (b.flags & modhook::kFlagYields)
        return luaL_error(L,
                          "game.call.%s: %s can yield to another fiber, and game.call cannot wait (from on_tick or "
                          "a hook)",
                          b.name, b.name);
    for (int i = 0; i < b.nargs; ++i)
        if (b.args[i].kind == Kind::Fn)
            return luaL_error(L, "game.call.%s: argument %d (%s) is a function pointer, which Lua cannot make", b.name,
                              i + 1, hooks().argNames[id][i].c_str());
    if (g_modGameContext <= 0)
        return luaL_error(L, "game.call.%s: game functions can be called only from on_tick, an observer or a hook",
                          b.name);
    const int n = lua_gettop(L);
    if (n != b.nargs)
        return luaL_error(L, "game.call.%s takes %d argument(s), got %d", b.name, b.nargs, n);
    Value args[modhook::kMaxArgs];
    Why why;
    for (int i = 0; i < b.nargs; ++i)
        if (!toValue(L, i + 1, b.args[i], args[i], nullptr, why))
            return luaL_error(L, "game.call.%s: argument %d (%s): %s", b.name, i + 1, hooks().argNames[id][i].c_str(),
                              why.text);
    Value ret;
    b.call(*b.reg, args, &ret);
    if (b.ret.kind == Kind::None)
        return 0;
    pushValue(L, b.ret, ret);
    return 1;
}

int luaGameCallIndex(lua_State* L) {
    const char* name = luaL_checkstring(L, 2);
    const Binding* b = bindingNamed(name);
    if (!b)
        return luaL_error(L, "game.call: no function named %s", name);
    lua_pushinteger(L, b->id);
    lua_pushcclosure(L, luaGameCall, 1);
    lua_pushvalue(L, 2);
    lua_pushvalue(L, -2);
    lua_rawset(L, 1);
    return 1;
}

// ------------------------------------------------ observers

// upvalues: id, Observer index
int luaRunObserver(lua_State* L) {
    const int id = static_cast<int>(lua_tointeger(L, lua_upvalueindex(1)));
    const std::size_t k = static_cast<std::size_t>(lua_tointeger(L, lua_upvalueindex(2)));
    Hooks& h = hooks();
    const Binding& b = h.table[id];
    Observer& o = h.slots[id].observers[k];
    const int count = o.count;
    const long long dropped = o.dropped;
    lua_rawgeti(L, LUA_REGISTRYINDEX, o.fn);
    lua_createtable(L, count, 1);
    for (int c = 0; c < count; ++c) {
        const Value* v = &o.buf[static_cast<std::size_t>(c) * (b.nargs + 1)];
        pushArgsTable(L, id, v);
        if (b.ret.kind != Kind::None) {
            pushValue(L, b.ret, v[b.nargs]);
            lua_setfield(L, -2, "ret");
        }
        lua_rawseti(L, -2, c + 1);
    }
    lua_pushinteger(L, dropped);
    lua_setfield(L, -2, "dropped");
    o.count = 0;
    o.dropped = 0;
    lua_call(L, 1, 0);
    return 0;
}

}  // namespace

// ------------------------------------------------ the dispatch behind AOM_MOD_HOOK

namespace modhook {

std::uint64_t hostToAddr(const void* p) {
    const std::uintptr_t h = reinterpret_cast<std::uintptr_t>(p);
    if (h >= ::kernel::ps2mem::LOWRAM_SHADOW_BASE &&
        h < ::kernel::ps2mem::LOWRAM_SHADOW_BASE + ::kernel::ps2mem::LOWRAM_SHADOW_SIZE)
        return h - ::kernel::ps2mem::LOWRAM_SHADOW_BASE;
    if (h - ::kernel::ps2mem::SPR_HOST_BASE < ::kernel::ps2mem::SPR_SIZE)
        return ::kernel::ps2mem::SPR_BASE + (h - ::kernel::ps2mem::SPR_HOST_BASE);
    return h;
}

void* addrToHost(std::uint64_t a) {
    if (a == 0)
        return nullptr;
    if (a < ::kernel::ps2mem::LOWRAM_SHADOW_SIZE)
        return reinterpret_cast<void*>(::kernel::ps2mem::LOWRAM_SHADOW_BASE + static_cast<std::uintptr_t>(a));
    if (a - ::kernel::ps2mem::SPR_BASE < ::kernel::ps2mem::SPR_SIZE)
        return reinterpret_cast<void*>(::kernel::ps2mem::SPR_HOST_BASE +
                                       static_cast<std::uintptr_t>(a - ::kernel::ps2mem::SPR_BASE));
    return reinterpret_cast<void*>(static_cast<std::uintptr_t>(a));
}

// The hook lines' registrations (Reg<> in mod_hook_backend.h) lie between these two in .aomhk; the linker pads
// between contributions with zeros.
#if defined(_MSC_VER)
extern const Registration* const kRegStart;
extern const Registration* const kRegEnd;
__declspec(allocate(".aomhk$a")) const Registration* const kRegStart = nullptr;
__declspec(allocate(".aomhk$z")) const Registration* const kRegEnd = nullptr;
const Registration* const* regBegin() {
    return &kRegStart + 1;
}
const Registration* const* regEnd() {
    return &kRegEnd;
}
#else
#ifdef __APPLE__
extern "C" const Registration* const __start_aomhk[] __asm("section$start$__DATA$aomhk");
extern "C" const Registration* const __stop_aomhk[] __asm("section$end$__DATA$aomhk");
#else
extern "C" const Registration* const __start_aomhk[];
extern "C" const Registration* const __stop_aomhk[];
#endif
const Registration* const* regBegin() {
    return __start_aomhk;
}
const Registration* const* regEnd() {
    return __stop_aomhk;
}
#endif

void collectRegistrations() {
    const auto end = reinterpret_cast<std::uintptr_t>(regEnd());
    for (auto p = reinterpret_cast<std::uintptr_t>(regBegin()); p < end; p += sizeof(void*)) {
        const Registration* r = *reinterpret_cast<const Registration* const volatile*>(p);
        if (r && r->id >= 0 && r->id < kCapacity)
            g_reg[r->id] = r;
    }
}

void registerBindings(const BindingRow* rows, std::size_t count) {
    collectRegistrations();
    Hooks& h = hooks();
    h.count = std::min<std::size_t>(count, static_cast<std::size_t>(kCapacity));
    h.table.assign(h.count, Binding{});
    h.argInfo.assign(h.count, {});
    h.byName.clear();
    h.argNames.assign(h.count, {});
    h.slots.assign(h.count, Slot{});
    h.present = 0;
    auto resolved = [](ArgInfo a) {
        if (a.viewSlot)
            a.view = *a.viewSlot;
        return a;
    };
    for (std::size_t id = 0; id < h.count; ++id) {
        g_on[id] = 0;
        g_consume[id] = 0;
        Binding& b = h.table[id];
        b.name = rows[id].name;
        b.id = static_cast<int>(id);
        b.argNames = rows[id].argNames;
        b.flags = rows[id].flags;
        b.reg = modhook::g_reg[rows[id].id];
        b.nargs = rows[id].id == static_cast<int>(id) && b.reg ? b.reg->typed.nargs : -1;
        if (b.nargs < 0)
            continue;  // its hook line was not compiled into this exe
        const modhook::Typed& t = b.reg->typed;
        for (int i = 0; i < t.nargs; ++i)
            h.argInfo[id].push_back(resolved(t.args[i]));
        b.args = h.argInfo[id].data();
        b.ret = resolved(t.ret);
        b.call = t.call;
        ++h.present;
        h.byName[b.name] = static_cast<int>(id);
        std::string all = b.argNames;
        std::size_t start = 0;
        for (int i = 0; i < b.nargs; ++i) {
            const std::size_t comma = all.find(',', start);
            h.argNames[id].push_back(all.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
            start = comma == std::string::npos ? all.size() : comma + 1;
        }
    }
    CallCounts& c = callCounts();
    const char* path = std::getenv("AOM_MOD_CALL_COUNTS");
    if (path && *path && h.count > 0 && !c.on) {
        c.on = true;
        c.path = path;
        c.last.assign(h.count, 0);
        c.peak.assign(h.count, 0);
        c.hostArgs.assign(h.count, 0);
        for (std::size_t id = 0; id < h.count; ++id)
            g_on[id] = 1;
        std::atexit(&writeCallCounts);
    }
}

void before(Frame& f) {
    Hooks& h = hooks();
    if (static_cast<std::size_t>(f.id) >= h.count)
        return;
    Slot& s = h.slots[f.id];
    const Binding& b = h.table[f.id];
    ++s.calls;
    if (s.host != nullptr && s.host(f)) {
        f.skip = true;
        ++s.skips;
        return;
    }
    for (const Rule& r : s.rules) {
        if (!r.enabled || r.arg < 0)
            continue;
        applyRule(r, b.args[r.arg], f.args[r.arg]);
        f.argsChanged = true;
    }
    for (std::size_t k = 0; k < s.hooks.size(); ++k) {
        LuaHook& x = s.hooks[k];
        if (!x.enabled || x.pre == LUA_NOREF || x.running)
            continue;
        if (modStateBusyElsewhere(x.L)) {
            ++s.busy;
            continue;
        }
        runLuaHook(f.id, k, f, true);
    }
    if (f.skip)
        ++s.skips;
}

void after(Frame& f) {
    Hooks& h = hooks();
    if (static_cast<std::size_t>(f.id) >= h.count)
        return;
    Slot& s = h.slots[f.id];
    const Binding& b = h.table[f.id];
    if (s.hostAfter != nullptr)
        s.hostAfter(f);
    if (CallCounts& c = callCounts(); c.on)
        for (int i = 0; i <= b.nargs; ++i)
            if (hostMemory(i == b.nargs ? b.ret : b.args[i], i == b.nargs ? f.ret : f.args[i])) {
                ++c.hostArgs[static_cast<std::size_t>(f.id)];
                break;
            }
    std::uint8_t bits = f.skip ? kTrSkipped : 0;
    for (const Rule& r : s.rules) {
        if (!r.enabled)
            continue;
        bits |= kTrRuled;
        if (r.arg < 0 && f.hasRet)
            applyRule(r, b.ret, f.ret);
    }
    for (std::size_t k = 0; k < s.hooks.size(); ++k) {
        LuaHook& x = s.hooks[k];
        if (!x.enabled)
            continue;
        if (x.pre != LUA_NOREF)
            bits |= kTrPre;
        if (x.post == LUA_NOREF || x.running)
            continue;
        if (modStateBusyElsewhere(x.L)) {
            ++s.busy;
            bits |= kTrBusy;
            continue;
        }
        bits |= kTrPost;
        runLuaHook(f.id, k, f, false);
    }
    for (Observer& o : h.slots[f.id].observers) {
        if (!o.enabled)
            continue;
        if (o.count >= o.max) {
            ++o.dropped;
            continue;
        }
        Value* v = &o.buf[static_cast<std::size_t>(o.count) * (b.nargs + 1)];
        for (int i = 0; i < b.nargs; ++i)
            v[i] = f.args[i];
        v[b.nargs] = f.ret;
        const std::size_t mark = tickPool().used;
        bool kept = true;
        for (int i = 0; i <= b.nargs && kept; ++i) {
            const ArgInfo& a = i == b.nargs ? b.ret : b.args[i];
            if (hostMemory(a, v[i]))
                kept = copyHost(tickPool(), a, v[i], false);
        }
        if (!kept) {
            tickPool().used = mark;
            ++o.dropped;
            continue;
        }
        ++o.count;
    }
    if (h.slots[f.id].traced)
        traceCall(f.id, f, bits);
}

}  // namespace modhook

bool modHooksBuilt() {
    return true;
}

void modHooksOpen(lua_State* L) {
    lua_createtable(L, 0, 7);
    static const luaL_Reg kHook[] = {{"add", luaHookAdd},       {"rule", luaHookRule}, {"observe", luaHookObserve},
                                     {"remove", luaHookRemove}, {"list", luaHookList}, {nullptr, nullptr}};
    luaL_setfuncs(L, kHook, 0);
    pushSkip(L);
    lua_setfield(L, -2, "skip");
    lua_setglobal(L, "hook");
    lua_createtable(L, 0, 1);
    lua_newtable(L);
    lua_createtable(L, 0, 1);
    lua_pushcfunction(L, luaGameCallIndex);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);
    lua_setfield(L, -2, "call");
    lua_setglobal(L, "game");
}

void modHooksForget(lua_State* L) {
    Hooks& h = hooks();
    for (std::size_t id = 0; id < h.slots.size(); ++id) {
        Slot& s = h.slots[id];
        s.hooks.erase(std::remove_if(s.hooks.begin(), s.hooks.end(), [L](const LuaHook& x) { return x.L == L; }),
                      s.hooks.end());
        s.rules.erase(std::remove_if(s.rules.begin(), s.rules.end(), [L](const Rule& x) { return x.L == L; }),
                      s.rules.end());
        s.observers.erase(
            std::remove_if(s.observers.begin(), s.observers.end(), [L](const Observer& x) { return x.L == L; }),
            s.observers.end());
        refresh(static_cast<int>(id));
    }
}

void modHooksTick() {
    Hooks& h = hooks();
    ++h.tick;
    for (std::size_t id = 0; id < h.slots.size(); ++id) {
        Slot& s = h.slots[id];
        for (std::size_t k = 0; k < s.observers.size(); ++k) {
            Observer& o = s.observers[k];
            if (!o.enabled || (o.count == 0 && o.dropped == 0))
                continue;
            lua_State* L = o.L;
            const int handle = o.handle;
            lua_pushinteger(L, static_cast<lua_Integer>(id));
            lua_pushinteger(L, static_cast<lua_Integer>(k));
            lua_pushcclosure(L, luaRunObserver, 2);
            std::string err;
            ++g_modGameContext;
            const bool ok = modCallProtected(L, 0, 0, err);
            --g_modGameContext;
            if (!ok) {
                for (Observer& y : s.observers)
                    if (y.handle == handle)
                        y.enabled = false;
                modReportError(L, std::string("hook.observe ") + h.table[id].name + " (now off)", err);
                refresh(static_cast<int>(id));
            }
        }
        // drop what hook.remove or an error turned off; nothing runs inside a hook here
        bool running = false;
        for (const LuaHook& x : s.hooks)
            running = running || x.running;
        if (!running) {
            for (LuaHook& x : s.hooks) {
                if (x.enabled)
                    continue;
                for (int* ref : {&x.pre, &x.post})
                    if (*ref != LUA_NOREF)
                        luaL_unref(x.L, LUA_REGISTRYINDEX, *ref);
            }
            s.hooks.erase(std::remove_if(s.hooks.begin(), s.hooks.end(), [](const LuaHook& x) { return !x.enabled; }),
                          s.hooks.end());
        }
        s.rules.erase(std::remove_if(s.rules.begin(), s.rules.end(), [](const Rule& x) { return !x.enabled; }),
                      s.rules.end());
        for (Observer& o : s.observers)
            if (!o.enabled && o.fn != LUA_NOREF) {
                luaL_unref(o.L, LUA_REGISTRYINDEX, o.fn);
                o.fn = LUA_NOREF;
            }
        s.observers.erase(
            std::remove_if(s.observers.begin(), s.observers.end(), [](const Observer& x) { return !x.enabled; }),
            s.observers.end());
    }
    // The observers' copies of host memory go once no observer holds a call (one made from inside an observer waits
    // for the next tick).
    bool held = false;
    for (std::size_t id = 0; id < h.slots.size() && !held; ++id)
        for (const Observer& o : h.slots[id].observers)
            held = held || o.count > 0;
    if (!held)
        tickPool().used = 0;
}

void modHooksFrame() {
    CallCounts& c = callCounts();
    if (!c.on)
        return;
    ++c.frames;
    Hooks& h = hooks();
    for (std::size_t id = 0; id < h.count; ++id) {
        const unsigned long long n = h.slots[id].calls;
        c.peak[id] = std::max(c.peak[id], n - c.last[id]);
        c.last[id] = n;
    }
}

bool modHooksSetTraced(const char* name, bool on) {
    const Binding* b = bindingNamed(name);
    if (!b)
        return false;
    hooks().slots[b->id].traced = on;
    refresh(b->id);
    return true;
}

bool modHooksSetHost(const char* name, ModHostHook fn) {
    const Binding* b = bindingNamed(name);
    if (!b)
        return false;
    hooks().slots[b->id].host = fn;
    refresh(b->id);
    return true;
}

bool modHooksSetHostAfter(const char* name, ModHostHook fn) {
    const Binding* b = bindingNamed(name);
    if (!b)
        return false;
    hooks().slots[b->id].hostAfter = fn;
    refresh(b->id);
    return true;
}

std::vector<ModHookTraceLine> modHooksTrace() {
    Hooks& h = hooks();
    std::vector<ModHookTraceLine> out;
    for (int k = 0; k < h.traceCount; ++k) {
        const TraceEntry& e = h.trace[(h.traceNext - h.traceCount + k + kTraceSize) % kTraceSize];
        out.push_back({e.tick, formatEntry(e)});
    }
    return out;
}

ModHookCounts modHooksCounts(const char* name) {
    ModHookCounts c;
    const Binding* b = bindingNamed(name);
    if (!b)
        return c;
    const Slot& s = hooks().slots[b->id];
    c.calls = s.calls;
    c.skips = s.skips;
    c.busy = s.busy;
    for (const LuaHook& x : s.hooks)
        c.hooks += x.enabled ? 1 : 0;
    for (const Rule& x : s.rules)
        c.rules += x.enabled ? 1 : 0;
    for (const Observer& x : s.observers)
        c.observers += x.enabled ? 1 : 0;
    return c;
}

void modHooksDrawTab() {
    if (!ImGui::BeginTabItem("Hooks"))
        return;
    Hooks& h = hooks();
    ImGui::TextDisabled("%zu hookable functions. Hot ones take only hook.rule and hook.observe.", h.present);
    ImGui::SetNextItemWidth(220);
    ImGui::InputTextWithHint("##hookfilter", "filter by name", h.filter, sizeof h.filter);
    ImGui::SameLine();
    if (ImGui::SmallButton("Clear trace"))
        h.traceCount = h.traceNext = 0;
    const float half = ImGui::GetContentRegionAvail().y * 0.5f;
    if (ImGui::BeginTable("hooks", 6,
                          ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV |
                              ImGuiTableFlags_Resizable,
                          ImVec2(0, half))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Trace", ImGuiTableColumnFlags_WidthFixed, 44);
        ImGui::TableSetupColumn("Function");
        ImGui::TableSetupColumn("Kind", ImGuiTableColumnFlags_WidthFixed, 90);
        ImGui::TableSetupColumn("Hooks", ImGuiTableColumnFlags_WidthFixed, 110);
        ImGui::TableSetupColumn("Calls", ImGuiTableColumnFlags_WidthFixed, 80);
        ImGui::TableSetupColumn("Skipped", ImGuiTableColumnFlags_WidthFixed, 60);
        ImGui::TableHeadersRow();
        std::vector<int> shown;
        for (std::size_t id = 0; id < h.count; ++id)
            if (h.table[id].nargs >= 0 && (!h.filter[0] || std::strstr(h.table[id].name, h.filter)))
                shown.push_back(static_cast<int>(id));
        ImGuiListClipper clip;
        clip.Begin(static_cast<int>(shown.size()));
        while (clip.Step())
            for (int row = clip.DisplayStart; row < clip.DisplayEnd; ++row) {
                const std::size_t id = static_cast<std::size_t>(shown[row]);
                const Binding& b = h.table[id];
                Slot& s = h.slots[id];
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::PushID(static_cast<int>(id));
                bool traced = s.traced;
                if (ImGui::Checkbox("##trace", &traced)) {
                    s.traced = traced;
                    refresh(static_cast<int>(id));
                }
                ImGui::PopID();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(b.name);
                ImGui::TableNextColumn();
                ImGui::TextDisabled("%s%s", (b.flags & modhook::kFlagHot) ? "hot " : "",
                                    (b.flags & modhook::kFlagYields) ? "yields" : "");
                const ModHookCounts c = modHooksCounts(b.name);
                ImGui::TableNextColumn();
                ImGui::Text("%d / %d / %d", c.hooks, c.rules, c.observers);
                ImGui::TableNextColumn();
                ImGui::Text("%llu", c.calls);
                ImGui::TableNextColumn();
                ImGui::Text("%llu", c.skips);
            }
        ImGui::EndTable();
    }
    ImGui::TextDisabled("Hooks column: Lua hooks / rules / observers. Recent calls of traced functions, newest first:");
    if (ImGui::BeginChild("trace", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar)) {
        for (int k = h.traceCount - 1; k >= 0; --k) {
            const TraceEntry& e = h.trace[(h.traceNext - h.traceCount + k + kTraceSize) % kTraceSize];
            ImGui::Text("%6u  %s", e.tick, formatEntry(e).c_str());
        }
    }
    ImGui::EndChild();
    ImGui::EndTabItem();
}

#endif

}  // namespace platform
}  // namespace kernel
