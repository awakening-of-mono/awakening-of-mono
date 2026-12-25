// Mods step 3: the Lua `cell`, `struct`, `mem` and `objects`
// tables, and the explorer tabs of the Mods window. Built with /EHs like mod_lua_backend.cpp: Lua raises errors
// by longjmp through the C functions below, which hold no C++ object with a destructor across a call that raises.
#include "mod_data_lua_backend.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "mod_lua_include_backend.h"
#include <imgui.h>
#include <imgui_internal.h>

#include "mod_data_tables_backend.h"
#include "mod_lua_backend.h"

namespace kernel {
namespace platform {

using moddata::ModCell;
using moddata::ModField;
using moddata::ModType;
using moddata::ModView;

namespace {

constexpr const char* kRefMeta = "aom.ref";
constexpr std::size_t kViewCount = sizeof(moddata::kViews) / sizeof(moddata::kViews[0]);
constexpr std::size_t kCellCount = sizeof(moddata::kCells) / sizeof(moddata::kCells[0]);

ModObjectSource g_objectSource = nullptr;

// ------------------------------------------------ memory ranges

#ifdef _WIN32
// Pages seen committed read-write. ps2mem never releases a region once reserved, so an entry stays true.
bool committedPage(std::uintptr_t page) {
    static std::unordered_set<std::uintptr_t> seen;
    if (seen.count(page))
        return true;
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery(reinterpret_cast<const void*>(page), &mbi, sizeof mbi) != sizeof mbi)
        return false;
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) == 0 ||
        (mbi.Protect & PAGE_GUARD) != 0)
        return false;
    seen.insert(page);
    return true;
}
#endif

}  // namespace

void* modHostRange(std::uint64_t ps2addr, std::uint32_t n) {
    if (n == 0)
        n = 1;
    if (ps2addr > 0xFFFFFFFFull || ps2addr + n > 0x100000000ull)
        return nullptr;
    std::uintptr_t h;
    if (ps2addr < ::kernel::ps2mem::LOWRAM_SHADOW_SIZE) {
        if (ps2addr + n > ::kernel::ps2mem::LOWRAM_SHADOW_SIZE)
            return nullptr;
        h = ::kernel::ps2mem::LOWRAM_SHADOW_BASE + static_cast<std::uintptr_t>(ps2addr);
    } else if (ps2addr - ::kernel::ps2mem::SPR_BASE < ::kernel::ps2mem::SPR_SIZE) {
        if (ps2addr + n > ::kernel::ps2mem::SPR_BASE + ::kernel::ps2mem::SPR_SIZE)
            return nullptr;
        h = ::kernel::ps2mem::SPR_HOST_BASE + static_cast<std::uintptr_t>(ps2addr - ::kernel::ps2mem::SPR_BASE);
    } else {
        h = static_cast<std::uintptr_t>(ps2addr);
    }
    if (!::kernel::ps2mem::isMapped(h, n))
        return nullptr;
#ifdef _WIN32
    for (std::uintptr_t p = h & ~std::uintptr_t(0xFFF); p < h + n; p += 0x1000)
        if (!committedPage(p))
            return nullptr;
#endif
    return reinterpret_cast<void*>(h);
}

namespace {

std::uint32_t typeWidth(ModType t) {
    switch (t) {
    case ModType::U8:
    case ModType::I8:
        return 1;
    case ModType::U16:
    case ModType::I16:
        return 2;
    case ModType::U32:
    case ModType::I32:
    case ModType::F32:
    case ModType::Ptr:
        return 4;
    case ModType::U64:
    case ModType::I64:
    case ModType::F64:
        return 8;
    default:
        return 0;
    }
}

const char* typeName(ModType t) {
    switch (t) {
    case ModType::U8:
        return "u8";
    case ModType::I8:
        return "i8";
    case ModType::U16:
        return "u16";
    case ModType::I16:
        return "i16";
    case ModType::U32:
        return "u32";
    case ModType::I32:
        return "i32";
    case ModType::U64:
        return "u64";
    case ModType::I64:
        return "i64";
    case ModType::F32:
        return "f32";
    case ModType::F64:
        return "f64";
    case ModType::Ptr:
        return "ptr";
    case ModType::Struct:
        return "struct";
    case ModType::Bytes:
        return "bytes";
    default:
        return "unknown";
    }
}

const char* moduleName(moddata::ModModule m) {
    return m == moddata::ModModule::Kernel ? "KERNEL" : m == moddata::ModModule::Gamecore ? "GAMECORE" : "MANAGER";
}

// One element of a scalar type at p, widened: integers to 64 bits (u64 keeps its bit pattern), floats to double.
bool readScalar(const void* p, ModType t, long long& iv, double& fv) {
    switch (t) {
    case ModType::U8: {
        std::uint8_t v;
        std::memcpy(&v, p, 1);
        iv = v;
        return false;
    }
    case ModType::I8: {
        std::int8_t v;
        std::memcpy(&v, p, 1);
        iv = v;
        return false;
    }
    case ModType::U16: {
        std::uint16_t v;
        std::memcpy(&v, p, 2);
        iv = v;
        return false;
    }
    case ModType::I16: {
        std::int16_t v;
        std::memcpy(&v, p, 2);
        iv = v;
        return false;
    }
    case ModType::U32:
    case ModType::Ptr: {
        std::uint32_t v;
        std::memcpy(&v, p, 4);
        iv = v;
        return false;
    }
    case ModType::I32: {
        std::int32_t v;
        std::memcpy(&v, p, 4);
        iv = v;
        return false;
    }
    case ModType::U64:
    case ModType::I64: {
        std::int64_t v;
        std::memcpy(&v, p, 8);
        iv = v;
        return false;
    }
    case ModType::F32: {
        float v;
        std::memcpy(&v, p, 4);
        fv = v;
        return true;
    }
    case ModType::F64: {
        std::memcpy(&fv, p, 8);
        return true;
    }
    default:
        iv = 0;
        return false;
    }
}

void writeInt(void* p, ModType t, long long v) {
    switch (typeWidth(t)) {
    case 1: {
        const std::uint8_t x = static_cast<std::uint8_t>(v);
        std::memcpy(p, &x, 1);
        break;
    }
    case 2: {
        const std::uint16_t x = static_cast<std::uint16_t>(v);
        std::memcpy(p, &x, 2);
        break;
    }
    case 4: {
        const std::uint32_t x = static_cast<std::uint32_t>(v);
        std::memcpy(p, &x, 4);
        break;
    }
    case 8:
        std::memcpy(p, &v, 8);
        break;
    default:
        break;
    }
}

// The integer range a write of type t accepts: its signed and unsigned ranges together, so -1 stores 0xFFFFFFFF.
bool intInRange(ModType t, long long v) {
    switch (typeWidth(t)) {
    case 1:
        return v >= -0x80 && v <= 0xFF;
    case 2:
        return v >= -0x8000 && v <= 0xFFFF;
    case 4:
        return v >= -0x80000000ll && v <= 0xFFFFFFFFll;
    default:
        return true;
    }
}

// ------------------------------------------------ Lua: references

// A struct view (array == 0) or an array of `count` elements of `type` (and `view` when they are structs).
struct Ref {
    std::uint32_t addr;
    std::uint32_t count;
    std::int16_t view;
    ModType type;
    std::uint8_t array;
};

Ref* pushRef(lua_State* L, std::uint32_t addr, ModType type, int view, std::uint32_t count, bool array) {
    Ref* r = static_cast<Ref*>(lua_newuserdatauv(L, sizeof(Ref), 0));
    r->addr = addr;
    r->count = count;
    r->view = static_cast<std::int16_t>(view);
    r->type = type;
    r->array = array ? 1 : 0;
    luaL_setmetatable(L, kRefMeta);
    return r;
}

Ref* toRef(lua_State* L, int idx) {
    return static_cast<Ref*>(luaL_testudata(L, idx, kRefMeta));
}

std::uint32_t elemSize(ModType t, int view) {
    return t == ModType::Struct ? (view >= 0 ? moddata::kViews[view].size : 0) : t == ModType::Bytes ? 1 : typeWidth(t);
}

[[noreturn]] void raise(lua_State* L, const char* msg) {
    lua_pushstring(L, msg);
    lua_error(L);
    std::abort();
}

void* checkRange(lua_State* L, std::uint64_t addr, std::uint32_t n, const char* what) {
    void* p = modHostRange(addr, n);
    if (!p) {
        char buf[200];
        std::snprintf(buf, sizeof buf, "%s: 0x%llX..0x%llX is outside the mapped PS2 memory", what,
                      static_cast<unsigned long long>(addr), static_cast<unsigned long long>(addr + (n ? n : 1)));
        raise(L, buf);
    }
    return p;
}

// Pushes one element of a scalar, struct or byte type at addr: a number, or a view.
void pushElement(lua_State* L, std::uint32_t addr, ModType t, int view, std::uint32_t size, const char* what) {
    if (t == ModType::Struct) {
        pushRef(L, addr, t, view, 1, false);
        return;
    }
    if (t == ModType::Bytes) {
        pushRef(L, addr, ModType::U8, -1, size, true);
        return;
    }
    const void* p = checkRange(L, addr, typeWidth(t), what);
    long long iv = 0;
    double fv = 0;
    if (readScalar(p, t, iv, fv))
        lua_pushnumber(L, fv);
    else
        lua_pushinteger(L, static_cast<lua_Integer>(iv));
}

// Stores the Lua value at idx as one element of scalar type t at addr; a wrong type or range raises.
void storeElement(lua_State* L, int idx, std::uint32_t addr, ModType t, const char* what) {
    char buf[200];
    if (typeWidth(t) == 0) {
        std::snprintf(buf, sizeof buf, "%s is %s, not a number: write its fields or elements", what, typeName(t));
        raise(L, buf);
    }
    long long iv = 0;
    double fv = 0;
    const bool isFloat = t == ModType::F32 || t == ModType::F64;
    if (t == ModType::Ptr && toRef(L, idx)) {
        iv = toRef(L, idx)->addr;
    } else if (lua_isnone(L, idx)) {
        std::snprintf(buf, sizeof buf, "%s is %s: the value is missing", what, typeName(t));
        raise(L, buf);
    } else if (lua_type(L, idx) != LUA_TNUMBER) {
        std::snprintf(buf, sizeof buf, "%s is %s: got a %s", what, typeName(t), luaL_typename(L, idx));
        raise(L, buf);
    } else if (isFloat) {
        fv = lua_tonumber(L, idx);
    } else {
        int ok = 0;
        iv = static_cast<long long>(lua_tointegerx(L, idx, &ok));
        if (!ok) {
            std::snprintf(buf, sizeof buf, "%s is %s: %.17g is not an integer", what, typeName(t),
                          static_cast<double>(lua_tonumber(L, idx)));
            raise(L, buf);
        }
        if (!intInRange(t, iv)) {
            std::snprintf(buf, sizeof buf, "%s is %s: %lld is out of range", what, typeName(t), iv);
            raise(L, buf);
        }
    }
    void* p = checkRange(L, addr, typeWidth(t), what);
    if (t == ModType::F32) {
        const float f = static_cast<float>(fv);
        std::memcpy(p, &f, 4);
    } else if (t == ModType::F64) {
        std::memcpy(p, &fv, 8);
    } else {
        writeInt(p, t, iv);
    }
}

// The fields of every view sorted by name, for binary search; built once.
const ModField* findField(int view, const char* name) {
    static std::vector<std::vector<std::uint16_t>> sorted;
    if (sorted.empty()) {
        sorted.resize(kViewCount);
        for (std::size_t v = 0; v < kViewCount; ++v) {
            auto& s = sorted[v];
            for (std::size_t i = 0; i < moddata::kViews[v].fieldCount; ++i)
                s.push_back(static_cast<std::uint16_t>(i));
            const ModField* f = moddata::kViews[v].fields;
            std::sort(s.begin(), s.end(),
                      [f](std::uint16_t a, std::uint16_t b) { return std::strcmp(f[a].name, f[b].name) < 0; });
        }
    }
    const ModView& v = moddata::kViews[view];
    const auto& s = sorted[static_cast<std::size_t>(view)];
    auto it = std::lower_bound(s.begin(), s.end(), name,
                               [&v](std::uint16_t a, const char* n) { return std::strcmp(v.fields[a].name, n) < 0; });
    return (it != s.end() && std::strcmp(v.fields[*it].name, name) == 0) ? &v.fields[*it] : nullptr;
}

const ModCell* findCell(const char* name) {
    static std::vector<std::uint16_t> sorted;
    if (sorted.empty()) {
        for (std::size_t i = 0; i < kCellCount; ++i)
            sorted.push_back(static_cast<std::uint16_t>(i));
        std::sort(sorted.begin(), sorted.end(), [](std::uint16_t a, std::uint16_t b) {
            return std::strcmp(moddata::kCells[a].name, moddata::kCells[b].name) < 0;
        });
    }
    auto it = std::lower_bound(sorted.begin(), sorted.end(), name, [](std::uint16_t a, const char* n) {
        return std::strcmp(moddata::kCells[a].name, n) < 0;
    });
    return (it != sorted.end() && std::strcmp(moddata::kCells[*it].name, name) == 0) ? &moddata::kCells[*it] : nullptr;
}

const ModField* checkField(lua_State* L, const Ref* r, int keyIdx) {
    const char* name = lua_tostring(L, keyIdx);
    const ModField* f = name ? findField(r->view, name) : nullptr;
    if (!f) {
        char buf[200];
        std::snprintf(buf, sizeof buf, "%s has no field %s", moddata::kViews[r->view].name,
                      name ? name : luaL_typename(L, keyIdx));
        raise(L, buf);
    }
    return f;
}

std::uint32_t checkIndex(lua_State* L, const Ref* r, int keyIdx) {
    int ok = 0;
    const lua_Integer i = lua_tointegerx(L, keyIdx, &ok);
    if (!ok || lua_type(L, keyIdx) != LUA_TNUMBER || i < 0 || static_cast<lua_Unsigned>(i) >= r->count) {
        char buf[160];
        if (ok && lua_type(L, keyIdx) == LUA_TNUMBER)
            std::snprintf(buf, sizeof buf, "index %lld is outside 0..%u", static_cast<long long>(i),
                          r->count ? r->count - 1 : 0);
        else
            std::snprintf(buf, sizeof buf, "array index must be an integer, got a %s", luaL_typename(L, keyIdx));
        raise(L, buf);
    }
    return static_cast<std::uint32_t>(i);
}

int refIndex(lua_State* L) {
    const Ref* r = static_cast<const Ref*>(luaL_checkudata(L, 1, kRefMeta));
    char what[160];
    if (r->array) {
        const std::uint32_t i = checkIndex(L, r, 2);
        const std::uint32_t es = elemSize(r->type, r->view);
        std::snprintf(what, sizeof what, "element %u", i);
        pushElement(L, r->addr + i * es, r->type, r->view, es, what);
        return 1;
    }
    const ModField* f = checkField(L, r, 2);
    const std::uint32_t a = r->addr + f->offset;
    std::snprintf(what, sizeof what, "%s.%s", moddata::kViews[r->view].name, f->name);
    if (f->count > 1)
        pushRef(L, a, f->type, f->view, f->count, true);
    else
        pushElement(L, a, f->type, f->view, f->size, what);
    return 1;
}

int refNewIndex(lua_State* L) {
    const Ref* r = static_cast<const Ref*>(luaL_checkudata(L, 1, kRefMeta));
    char what[160];
    if (r->array) {
        const std::uint32_t i = checkIndex(L, r, 2);
        std::snprintf(what, sizeof what, "element %u", i);
        storeElement(L, 3, r->addr + i * elemSize(r->type, r->view), r->type, what);
        return 0;
    }
    const ModField* f = checkField(L, r, 2);
    std::snprintf(what, sizeof what, "%s.%s", moddata::kViews[r->view].name, f->name);
    if (f->count > 1) {
        std::snprintf(what, sizeof what, "%s.%s is an array: write its elements", moddata::kViews[r->view].name,
                      f->name);
        raise(L, what);
    }
    storeElement(L, 3, r->addr + f->offset, f->type, what);
    return 0;
}

int refLen(lua_State* L) {
    const Ref* r = static_cast<const Ref*>(luaL_checkudata(L, 1, kRefMeta));
    lua_pushinteger(L, r->array ? r->count : 1);
    return 1;
}

int refToString(lua_State* L) {
    const Ref* r = static_cast<const Ref*>(luaL_checkudata(L, 1, kRefMeta));
    const char* el = r->type == ModType::Struct ? moddata::kViews[r->view].name : typeName(r->type);
    if (r->array)
        lua_pushfstring(L, "%s[%d]@%p", el, static_cast<int>(r->count),
                        reinterpret_cast<void*>(std::uintptr_t(r->addr)));
    else
        lua_pushfstring(L, "%s@%p", el, reinterpret_cast<void*>(std::uintptr_t(r->addr)));
    return 1;
}

int refEq(lua_State* L) {
    const Ref* a = toRef(L, 1);
    const Ref* b = toRef(L, 2);
    lua_pushboolean(L, a && b && a->addr == b->addr && a->type == b->type && a->view == b->view &&
                           a->array == b->array && a->count == b->count);
    return 1;
}

std::uint32_t checkAddress(lua_State* L, int idx) {
    if (const Ref* r = toRef(L, idx))
        return r->addr;
    int ok = 0;
    const lua_Integer a = lua_tointegerx(L, idx, &ok);
    if (!ok || lua_type(L, idx) != LUA_TNUMBER || a < 0 || a > 0xFFFFFFFFll) {
        char buf[160];
        if (ok && lua_type(L, idx) == LUA_TNUMBER)
            std::snprintf(buf, sizeof buf, "address %lld is not a PS2 address (0..0xFFFFFFFF)",
                          static_cast<long long>(a));
        else
            std::snprintf(buf, sizeof buf, "address must be an integer, got a %s", luaL_typename(L, idx));
        raise(L, buf);
    }
    return static_cast<std::uint32_t>(a);
}

// ------------------------------------------------ Lua: cell

int cellIndex(lua_State* L) {
    const char* name = luaL_checkstring(L, 2);
    const ModCell* c = findCell(name);
    char buf[240];
    if (!c) {
        std::snprintf(buf, sizeof buf, "no cell named %s", name);
        raise(L, buf);
    }
    if (c->type == ModType::None || c->count == 0) {
        std::snprintf(buf, sizeof buf, "cell %s has no known %s; mem.cell_info gives its address", name,
                      c->type == ModType::None ? "type" : "element count");
        raise(L, buf);
    }
    std::snprintf(buf, sizeof buf, "cell %s", name);
    if (c->array || c->count > 1)
        pushRef(L, c->address, c->type, c->view, c->count, true);
    else
        pushElement(L, c->address, c->type, c->view, c->size, buf);
    return 1;
}

int cellNewIndex(lua_State* L) {
    const char* name = luaL_checkstring(L, 2);
    const ModCell* c = findCell(name);
    char buf[240];
    if (!c) {
        std::snprintf(buf, sizeof buf, "no cell named %s", name);
        raise(L, buf);
    }
    if (c->type == ModType::None) {
        std::snprintf(buf, sizeof buf, "cell %s has no known type; mem.cell_info gives its address", name);
        raise(L, buf);
    }
    if (c->array || c->count != 1) {
        std::snprintf(buf, sizeof buf, "cell %s is an array: write its elements", name);
        raise(L, buf);
    }
    std::snprintf(buf, sizeof buf, "cell %s", name);
    storeElement(L, 3, c->address, c->type, buf);
    return 0;
}

// ------------------------------------------------ Lua: mem

template <ModType T> int memRead(lua_State* L) {
    const std::uint32_t a = checkAddress(L, 1);
    pushElement(L, a, T, -1, typeWidth(T), "mem.read");
    return 1;
}

template <ModType T> int memWrite(lua_State* L) {
    const std::uint32_t a = checkAddress(L, 1);
    storeElement(L, 2, a, T, "mem.write");
    return 0;
}

int memCellInfo(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    const ModCell* c = findCell(name);
    if (!c) {
        lua_pushnil(L);
        return 1;
    }
    lua_createtable(L, 0, 7);
    lua_pushstring(L, c->name);
    lua_setfield(L, -2, "name");
    lua_pushstring(L, moduleName(c->module));
    lua_setfield(L, -2, "module");
    lua_pushinteger(L, c->address);
    lua_setfield(L, -2, "address");
    if (c->size) {
        lua_pushinteger(L, c->size);
        lua_setfield(L, -2, "size");
    }
    lua_pushstring(L, c->type == ModType::Struct ? moddata::kViews[c->view].name : typeName(c->type));
    lua_setfield(L, -2, "type");
    if (c->count) {
        lua_pushinteger(L, c->count);
        lua_setfield(L, -2, "count");
    }
    lua_pushboolean(L, c->array || c->count > 1);
    lua_setfield(L, -2, "array");
    return 1;
}

// ------------------------------------------------ Lua: struct

int structNew(lua_State* L) {
    const int view = static_cast<int>(lua_tointeger(L, lua_upvalueindex(1)));
    const std::uint32_t a = checkAddress(L, 1);
    const ModView& v = moddata::kViews[view];
    if (a == 0) {
        char buf[120];
        std::snprintf(buf, sizeof buf, "struct.%s: null address", v.name);
        raise(L, buf);
    }
    char what[120];
    std::snprintf(what, sizeof what, "struct.%s", v.name);
    checkRange(L, a, v.size, what);
    pushRef(L, a, ModType::Struct, view, 1, false);
    return 1;
}

const Ref* checkView(lua_State* L, int idx, const char* fn) {
    const Ref* r = toRef(L, idx);
    if (!r || r->array) {
        char buf[120];
        std::snprintf(buf, sizeof buf, "struct.%s: argument %d must be a struct view", fn, idx);
        raise(L, buf);
    }
    return r;
}

int structAddress(lua_State* L) {
    const Ref* r = toRef(L, 1);
    if (!r)
        raise(L, "struct.address: argument 1 must be a view or an array");
    if (lua_isnoneornil(L, 2)) {
        lua_pushinteger(L, r->addr);
        return 1;
    }
    if (r->array) {
        const std::uint32_t i = checkIndex(L, r, 2);
        lua_pushinteger(L,
                        static_cast<lua_Integer>(r->addr) + static_cast<lua_Integer>(i) * elemSize(r->type, r->view));
        return 1;
    }
    lua_pushinteger(L, static_cast<lua_Integer>(r->addr) + checkField(L, r, 2)->offset);
    return 1;
}

int structSize(lua_State* L) {
    const Ref* r = toRef(L, 1);
    if (!r)
        raise(L, "struct.size: argument 1 must be a view or an array");
    lua_pushinteger(L, static_cast<lua_Integer>(r->array ? r->count : 1) * elemSize(r->type, r->view));
    return 1;
}

int structName(lua_State* L) {
    const Ref* r = toRef(L, 1);
    if (!r)
        raise(L, "struct.name: argument 1 must be a view or an array");
    lua_pushstring(L, r->type == ModType::Struct ? moddata::kViews[r->view].name : typeName(r->type));
    return 1;
}

int structDeref(lua_State* L) {
    const Ref* r = checkView(L, 1, "deref");
    const ModField* f = checkField(L, r, 2);
    char buf[200];
    if (f->type != ModType::Ptr || f->count != 1) {
        std::snprintf(buf, sizeof buf, "struct.deref: %s.%s is not a pointer", moddata::kViews[r->view].name, f->name);
        raise(L, buf);
    }
    if (f->view < 0) {
        std::snprintf(buf, sizeof buf, "struct.deref: %s.%s points to a type with no view; read it as an address",
                      moddata::kViews[r->view].name, f->name);
        raise(L, buf);
    }
    std::snprintf(buf, sizeof buf, "%s.%s", moddata::kViews[r->view].name, f->name);
    std::uint32_t target;
    std::memcpy(&target, checkRange(L, r->addr + f->offset, 4, buf), 4);
    if (target == 0) {
        lua_pushnil(L);
        return 1;
    }
    checkRange(L, target, moddata::kViews[f->view].size, buf);
    pushRef(L, target, ModType::Struct, f->view, 1, false);
    return 1;
}

int structFields(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    for (std::size_t v = 0; v < kViewCount; ++v) {
        if (std::strcmp(moddata::kViews[v].name, name) != 0)
            continue;
        const ModView& mv = moddata::kViews[v];
        lua_createtable(L, static_cast<int>(mv.fieldCount), 0);
        for (std::size_t i = 0; i < mv.fieldCount; ++i) {
            const ModField& f = mv.fields[i];
            lua_createtable(L, 0, 5);
            lua_pushstring(L, f.name);
            lua_setfield(L, -2, "name");
            lua_pushinteger(L, f.offset);
            lua_setfield(L, -2, "offset");
            lua_pushinteger(L, f.size);
            lua_setfield(L, -2, "size");
            lua_pushinteger(L, f.count);
            lua_setfield(L, -2, "count");
            lua_pushstring(L, f.type == ModType::Struct ? moddata::kViews[f.view].name : typeName(f.type));
            lua_setfield(L, -2, "type");
            lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
        }
        return 1;
    }
    lua_pushnil(L);
    return 1;
}

// ------------------------------------------------ Lua: objects

std::vector<ModObjectGroup>& objectGroups() {
    static std::vector<ModObjectGroup> g;
    return g;
}

void refreshObjects() {
    objectGroups().clear();
    if (g_objectSource)
        g_objectSource(objectGroups());
}

int objectsGroups(lua_State* L) {
    if (!g_objectSource)
        raise(L, "objects: the game's object list is not available here");
    refreshObjects();
    const auto& groups = objectGroups();
    lua_createtable(L, static_cast<int>(groups.size()), 0);
    for (std::size_t i = 0; i < groups.size(); ++i) {
        lua_createtable(L, 0, 2);
        lua_pushinteger(L, groups[i].key);
        lua_setfield(L, -2, "key");
        lua_pushinteger(L, static_cast<lua_Integer>(groups[i].objects.size()));
        lua_setfield(L, -2, "count");
        lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
    }
    return 1;
}

int objectsGroup(lua_State* L) {
    const std::uint32_t key = checkAddress(L, 1);
    if (!g_objectSource)
        raise(L, "objects: the game's object list is not available here");
    refreshObjects();
    for (const ModObjectGroup& g : objectGroups()) {
        if (g.key != key)
            continue;
        lua_createtable(L, static_cast<int>(g.objects.size()), 0);
        for (std::size_t i = 0; i < g.objects.size(); ++i) {
            lua_pushinteger(L, g.objects[i]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
        }
        return 1;
    }
    lua_newtable(L);
    return 1;
}

}  // namespace

void modsSetObjectSource(ModObjectSource source) {
    g_objectSource = source;
}

bool modDataPushView(lua_State* L, std::uint64_t addr, int view) {
    if (view < 0 || static_cast<std::size_t>(view) >= kViewCount || addr == 0 ||
        !modHostRange(addr, moddata::kViews[view].size))
        return false;
    pushRef(L, static_cast<std::uint32_t>(addr), ModType::Struct, view, 1, false);
    return true;
}

bool modDataRefAddress(lua_State* L, int idx, std::uint32_t& addr) {
    const Ref* r = toRef(L, idx);
    if (!r)
        return false;
    addr = r->addr;
    return true;
}

void modDataOpen(lua_State* L) {
    luaL_newmetatable(L, kRefMeta);
    static const luaL_Reg kRef[] = {{"__index", refIndex}, {"__newindex", refNewIndex},
                                    {"__len", refLen},     {"__tostring", refToString},
                                    {"__eq", refEq},       {nullptr, nullptr}};
    luaL_setfuncs(L, kRef, 0);
    lua_pushliteral(L, "aom.ref");
    lua_setfield(L, -2, "__metatable");
    lua_pop(L, 1);

    lua_newtable(L);
    lua_createtable(L, 0, 3);
    lua_pushcfunction(L, cellIndex);
    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, cellNewIndex);
    lua_setfield(L, -2, "__newindex");
    lua_pushliteral(L, "cell");
    lua_setfield(L, -2, "__metatable");
    lua_setmetatable(L, -2);
    lua_setglobal(L, "cell");

    static const luaL_Reg kMem[] = {{"read_u8", memRead<ModType::U8>},
                                    {"read_u16", memRead<ModType::U16>},
                                    {"read_u32", memRead<ModType::U32>},
                                    {"read_f32", memRead<ModType::F32>},
                                    {"write_u8", memWrite<ModType::U8>},
                                    {"write_u16", memWrite<ModType::U16>},
                                    {"write_u32", memWrite<ModType::U32>},
                                    {"write_f32", memWrite<ModType::F32>},
                                    {"cell_info", memCellInfo},
                                    {nullptr, nullptr}};
    luaL_newlib(L, kMem);
    lua_setglobal(L, "mem");

    lua_createtable(L, 0, static_cast<int>(kViewCount) + 5);
    for (std::size_t v = 0; v < kViewCount; ++v) {
        lua_pushinteger(L, static_cast<lua_Integer>(v));
        lua_pushcclosure(L, structNew, 1);
        lua_setfield(L, -2, moddata::kViews[v].name);
    }
    static const luaL_Reg kStruct[] = {{"address", structAddress}, {"size", structSize},     {"name", structName},
                                       {"deref", structDeref},     {"fields", structFields}, {nullptr, nullptr}};
    luaL_setfuncs(L, kStruct, 0);
    lua_setglobal(L, "struct");

    static const luaL_Reg kObjects[] = {{"groups", objectsGroups}, {"group", objectsGroup}, {nullptr, nullptr}};
    luaL_newlib(L, kObjects);
    lua_setglobal(L, "objects");
}

// ------------------------------------------------ explorer

namespace {

struct OpenRef {
    std::uint32_t addr;
    ModType type;
    int view;
    std::uint32_t count;
    bool array;
    std::string title;
};

struct Explorer {
    char filter[128] = {};
    std::string filterSeen = "\x01";
    bool typedOnly = true;
    std::vector<std::uint16_t> rows;
    std::vector<OpenRef> open;
    char addrText[32] = {};
    int structPick = 0;
    bool liveObjects = false;
    unsigned frame = 0;
    bool objectsRead = false;
};

Explorer& ex() {
    static Explorer e;
    return e;
}

ImGuiDataType imguiType(ModType t) {
    switch (t) {
    case ModType::U8:
        return ImGuiDataType_U8;
    case ModType::I8:
        return ImGuiDataType_S8;
    case ModType::U16:
        return ImGuiDataType_U16;
    case ModType::I16:
        return ImGuiDataType_S16;
    case ModType::U32:
    case ModType::Ptr:
        return ImGuiDataType_U32;
    case ModType::I32:
        return ImGuiDataType_S32;
    case ModType::U64:
        return ImGuiDataType_U64;
    case ModType::I64:
        return ImGuiDataType_S64;
    case ModType::F32:
        return ImGuiDataType_Float;
    case ModType::F64:
        return ImGuiDataType_Double;
    default:
        return ImGuiDataType_COUNT;
    }
}

// An editable scalar at a PS2 address, written when the edit ends (Enter or leaving the field). The value being
// typed is held here: InputScalar does not take EnterReturnsTrue.
void editScalar(const char* id, std::uint32_t addr, ModType t) {
    static ImGuiID pendingId = 0;
    alignas(8) static unsigned char pending[8] = {};
    void* p = modHostRange(addr, typeWidth(t));
    if (!p) {
        ImGui::TextDisabled("unmapped");
        return;
    }
    const ImGuiID itemId = ImGui::GetID(id);
    alignas(8) unsigned char buf[8] = {};
    if (pendingId == itemId && ImGui::GetActiveID() == itemId)
        std::memcpy(buf, pending, sizeof buf);
    else
        std::memcpy(buf, p, typeWidth(t));
    const char* fmt = t == ModType::Ptr ? "0x%08X" : nullptr;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputScalar(id, imguiType(t), buf, nullptr, nullptr, fmt)) {
        pendingId = itemId;
        std::memcpy(pending, buf, sizeof pending);
    }
    if (ImGui::IsItemDeactivatedAfterEdit() && pendingId == itemId) {
        if (!ImGui::IsKeyPressed(ImGuiKey_Escape))
            std::memcpy(p, pending, typeWidth(t));
        pendingId = 0;
    }
}

void openRef(std::uint32_t addr, ModType type, int view, std::uint32_t count, bool array, std::string title) {
    for (const OpenRef& o : ex().open)
        if (o.addr == addr && o.type == type && o.view == view && o.array == array)
            return;
    ex().open.push_back(OpenRef{addr, type, view, count, array, std::move(title)});
}

void drawRef(std::uint32_t addr, ModType type, int view, std::uint32_t count, bool array, int depth);

void drawElementRow(const char* label, std::uint32_t addr, ModType type, int view, std::uint32_t size,
                    std::uint32_t count, bool array, int depth) {
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    const bool nested = array || type == ModType::Struct || type == ModType::Bytes;
    bool openNode = false;
    if (nested)
        openNode = ImGui::TreeNodeEx(label, ImGuiTreeNodeFlags_SpanFullWidth);
    else
        ImGui::TextUnformatted(label);
    ImGui::TableSetColumnIndex(1);
    const char* tn = type == ModType::Struct ? moddata::kViews[view].name : typeName(type);
    if (array)
        ImGui::Text("%s[%u]", tn, count);
    else if (type == ModType::Ptr && view >= 0)
        ImGui::Text("%s*", moddata::kViews[view].name);
    else
        ImGui::TextUnformatted(tn);
    ImGui::TableSetColumnIndex(2);
    ImGui::Text("0x%08X", addr);
    ImGui::TableSetColumnIndex(3);
    ImGui::PushID(label);
    if (!nested && typeWidth(type)) {
        if (type == ModType::Ptr && view >= 0) {
            if (void* p = modHostRange(addr, 4)) {
                std::uint32_t target;
                std::memcpy(&target, p, 4);
                if (target != 0 && ImGui::SmallButton("open"))
                    openRef(target, ModType::Struct, view, 1, false, std::string(moddata::kViews[view].name));
                ImGui::SameLine();
            }
        }
        editScalar("##v", addr, type);
    }
    ImGui::PopID();
    if (openNode) {
        if (depth < 8)
            drawRef(addr, type == ModType::Bytes ? ModType::U8 : type, view, type == ModType::Bytes ? size : count,
                    array || type == ModType::Bytes, depth + 1);
        ImGui::TreePop();
    }
}

void drawRef(std::uint32_t addr, ModType type, int view, std::uint32_t count, bool array, int depth) {
    char label[160];
    if (array) {
        const std::uint32_t es = elemSize(type, view);
        const std::uint32_t shown = std::min<std::uint32_t>(count, 256);
        for (std::uint32_t i = 0; i < shown; ++i) {
            std::snprintf(label, sizeof label, "[%u]", i);
            drawElementRow(label, addr + i * es, type, view, es, 1, false, depth);
        }
        if (shown < count) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextDisabled("... %u more", count - shown);
        }
        return;
    }
    if (type != ModType::Struct || view < 0)
        return;
    const ModView& v = moddata::kViews[view];
    if (!modHostRange(addr, v.size)) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextDisabled("unmapped");
        return;
    }
    for (std::size_t i = 0; i < v.fieldCount; ++i) {
        const ModField& f = v.fields[i];
        drawElementRow(f.name, addr + f.offset, f.type, f.view, f.size, f.count, f.count > 1, depth);
    }
}

bool beginRefTable(const char* id) {
    return ImGui::BeginTable(id, 4,
                             ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable |
                                 ImGuiTableFlags_SizingStretchProp);
}

void setupRefColumns() {
    ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("Address", ImGuiTableColumnFlags_WidthFixed, 80.0f);
    ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableHeadersRow();
}

void drawCellsTab() {
    Explorer& e = ex();
    ImGui::SetNextItemWidth(260);
    ImGui::InputTextWithHint("##filter", "filter by name", e.filter, sizeof e.filter);
    ImGui::SameLine();
    const bool typedChanged = ImGui::Checkbox("Typed only", &e.typedOnly);
    if (typedChanged || e.filterSeen != e.filter) {
        e.filterSeen = e.filter;
        e.rows.clear();
        std::string f = e.filter;
        std::transform(f.begin(), f.end(), f.begin(), [](unsigned char c) { return std::tolower(c); });
        for (std::size_t i = 0; i < kCellCount; ++i) {
            const ModCell& c = moddata::kCells[i];
            if (e.typedOnly && (c.type == ModType::None || c.count == 0))
                continue;
            std::string n = c.name;
            std::transform(n.begin(), n.end(), n.begin(), [](unsigned char ch) { return std::tolower(ch); });
            if (f.empty() || n.find(f) != std::string::npos)
                e.rows.push_back(static_cast<std::uint16_t>(i));
        }
    }
    ImGui::TextDisabled("%zu of %zu cells. Enter writes a value; Escape drops the edit.", e.rows.size(), kCellCount);
    if (!ImGui::BeginTable("cells", 5,
                           ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY |
                               ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchProp))
        return;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn("Module", ImGuiTableColumnFlags_WidthFixed, 72.0f);
    ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableSetupColumn("Address", ImGuiTableColumnFlags_WidthFixed, 80.0f);
    ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableHeadersRow();
    ImGuiListClipper clip;
    clip.Begin(static_cast<int>(e.rows.size()));
    while (clip.Step()) {
        for (int r = clip.DisplayStart; r < clip.DisplayEnd; ++r) {
            const ModCell& c = moddata::kCells[e.rows[static_cast<std::size_t>(r)]];
            ImGui::PushID(r);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(c.name);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(moduleName(c.module));
            ImGui::TableSetColumnIndex(2);
            const char* tn = c.type == ModType::Struct ? moddata::kViews[c.view].name : typeName(c.type);
            const bool array = c.array || c.count > 1;
            if (array)
                ImGui::Text("%s[%u]", tn, c.count);
            else if (c.type == ModType::None && c.size)
                ImGui::Text("%u bytes", c.size);
            else
                ImGui::TextUnformatted(c.count == 0 && c.type != ModType::None ? "array, count unknown" : tn);
            ImGui::TableSetColumnIndex(3);
            ImGui::Text("0x%08X", c.address);
            ImGui::TableSetColumnIndex(4);
            if (c.type == ModType::None || c.count == 0) {
                if (c.size && ImGui::SmallButton("bytes"))
                    openRef(c.address, ModType::U8, -1, c.size, true, std::string(c.name));
            } else if (array || c.type == ModType::Struct) {
                if (ImGui::SmallButton("open"))
                    openRef(c.address, c.type, c.view, c.count, array, std::string(c.name));
            } else {
                editScalar("##v", c.address, c.type);
            }
            ImGui::PopID();
        }
    }
    ImGui::EndTable();
}

void drawStructsTab() {
    Explorer& e = ex();
    ImGui::SetNextItemWidth(120);
    ImGui::InputTextWithHint("##addr", "address (hex)", e.addrText, sizeof e.addrText,
                             ImGuiInputTextFlags_CharsHexadecimal);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(220);
    if (ImGui::BeginCombo("##struct", moddata::kViews[e.structPick].name)) {
        for (std::size_t v = 0; v < kViewCount; ++v)
            if (ImGui::Selectable(moddata::kViews[v].name, static_cast<int>(v) == e.structPick))
                e.structPick = static_cast<int>(v);
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    const std::uint32_t addr = static_cast<std::uint32_t>(std::strtoul(e.addrText, nullptr, 16));
    if (ImGui::Button("Open") && addr != 0) {
        if (modHostRange(addr, moddata::kViews[e.structPick].size))
            openRef(addr, ModType::Struct, e.structPick, 1, false, std::string(moddata::kViews[e.structPick].name));
    }
    if (addr != 0 && !modHostRange(addr, moddata::kViews[e.structPick].size)) {
        ImGui::SameLine();
        ImGui::TextDisabled("not mapped");
    }
    int close = -1;
    for (std::size_t i = 0; i < e.open.size(); ++i) {
        const OpenRef& o = e.open[i];
        ImGui::PushID(static_cast<int>(i));
        char head[200];
        std::snprintf(head, sizeof head, "%s @ 0x%08X###ref", o.title.c_str(), o.addr);
        bool keep = true;
        if (ImGui::CollapsingHeader(head, &keep, ImGuiTreeNodeFlags_DefaultOpen) && beginRefTable("fields")) {
            setupRefColumns();
            drawRef(o.addr, o.type, o.view, o.count, o.array, 0);
            ImGui::EndTable();
        }
        if (!keep)
            close = static_cast<int>(i);
        ImGui::PopID();
    }
    if (close >= 0)
        e.open.erase(e.open.begin() + close);
    if (e.open.empty())
        ImGui::TextDisabled("Open a struct by address here, or from the Cells and Objects tabs.");
}

// The cell holding a PS2 address, and the field of its view: "gcGlobalVar.playerGroup", "cell+0x10", or "".
std::string labelOf(std::uint32_t a) {
    for (std::size_t i = 0; i < kCellCount; ++i) {
        const ModCell& c = moddata::kCells[i];
        const std::uint32_t size = c.size ? c.size : 4u;
        if (a < c.address || a >= c.address + size)
            continue;
        const std::uint32_t off = a - c.address;
        std::string s = c.name;
        if (c.type == ModType::Struct && c.view >= 0) {
            const ModView& v = moddata::kViews[c.view];
            const std::uint32_t inner = off % v.size;
            for (std::size_t k = 0; k < v.fieldCount; ++k)
                if (inner >= v.fields[k].offset && inner < v.fields[k].offset + v.fields[k].size)
                    return s + (off >= v.size ? "[" + std::to_string(off / v.size) + "]." : ".") + v.fields[k].name;
        }
        if (off) {
            char b[24];
            std::snprintf(b, sizeof b, "+0x%X", off);
            s += b;
        }
        return s;
    }
    return std::string();
}

int viewNamed(const char* name) {
    for (std::size_t v = 0; v < kViewCount; ++v)
        if (std::strcmp(moddata::kViews[v].name, name) == 0)
            return static_cast<int>(v);
    return -1;
}

void drawObjectsTab() {
    Explorer& e = ex();
    if (!g_objectSource) {
        ImGui::TextDisabled("The game's object list is not available in this build.");
        return;
    }
    const bool refresh = ImGui::Button("Refresh");
    ImGui::SameLine();
    ImGui::Checkbox("Live", &e.liveObjects);
    if (refresh || !e.objectsRead || (e.liveObjects && ++e.frame % 30 == 0)) {
        refreshObjects();
        e.objectsRead = true;
    }
    const int vObj = viewNamed("ScriptCharObj");
    const int vIsys = viewNamed("IsysObj");
    std::size_t total = 0;
    for (const ModObjectGroup& g : objectGroups())
        total += g.objects.size();
    ImGui::TextDisabled("%zu groups, %zu memberships (isys groups, read without taking a walk slot)",
                        objectGroups().size(), total);
    if (!ImGui::BeginChild("groups", ImVec2(0, 0), ImGuiChildFlags_Borders))
        return ImGui::EndChild();
    for (const ModObjectGroup& g : objectGroups()) {
        const std::string label = labelOf(g.key);
        char head[200];
        std::snprintf(head, sizeof head, "0x%08X %s (%zu)###g%08X", g.key, label.c_str(), g.objects.size(), g.key);
        if (!ImGui::TreeNode(head))
            continue;
        for (std::uint32_t o : g.objects) {
            ImGui::PushID(static_cast<int>(o));
            int type = -1;
            if (void* p = modHostRange(o, 0x1C))
                type = static_cast<const ::kernel::IsysObj*>(p)->type;
            ImGui::Text("0x%08X  type %d", o, type);
            ImGui::SameLine();
            if (vIsys >= 0 && ImGui::SmallButton("IsysObj"))
                openRef(o, ModType::Struct, vIsys, 1, false, "IsysObj");
            if ((type == 0x09 || type == 0x16) && vObj >= 0 && modHostRange(o, moddata::kViews[vObj].size)) {
                ImGui::SameLine();
                if (ImGui::SmallButton("ScriptCharObj"))
                    openRef(o, ModType::Struct, vObj, 1, false, "ScriptCharObj");
            }
            ImGui::PopID();
        }
        ImGui::TreePop();
    }
    ImGui::EndChild();
}

}  // namespace

void modDataDrawExplorerTabs(int select) {
    const auto flags = [select](int i) { return select == i ? ImGuiTabItemFlags_SetSelected : 0; };
    if (ImGui::BeginTabItem("Cells", nullptr, flags(0))) {
        drawCellsTab();
        ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem("Structs", nullptr, flags(1))) {
        drawStructsTab();
        ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem("Objects", nullptr, flags(2))) {
        drawObjectsTab();
        ImGui::EndTabItem();
    }
}

void modDataExplorerOpen(std::uint32_t addr, const char* viewName) {
    const int v = viewNamed(viewName);
    if (v >= 0 && modHostRange(addr, moddata::kViews[v].size))
        openRef(addr, ModType::Struct, v, 1, false, std::string(viewName));
}

}  // namespace platform
}  // namespace kernel
