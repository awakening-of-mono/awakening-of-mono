#pragma once
// AOM_MOD_HOOK, force-included into every C++ file of the game.
// The line tests one byte, and only when a hook, rule, observer or trace is on for that function does it call the
// out-of-line Invoke<>, which runs the hooks and re-enters the body once. A measurement build (CMake
// -DAOM_MOD_HOOKS=OFF) and the tools without mods define AOM_MOD_HOOKS 0 or leave it out: the line is then empty.
#ifndef AOM_MOD_HOOKS
#define AOM_MOD_HOOKS 0
#endif

#if !AOM_MOD_HOOKS

#define AOM_MOD_HOOK(name, ...)
#define AOM_MOD_HOOK_AS(id, name, ...)

#else

#include <cstddef>
#include <cstdint>
#include <tuple>
#include <type_traits>
#include <utility>

#ifndef AOM_MOD_HOOK_NO_IDS
#include "mod_hook_ids_backend.h"
#endif

#if defined(_MSC_VER)
#define AOM_MOD_NOINLINE __declspec(noinline)
#define AOM_MOD_UNLIKELY(x) (x)
#define AOM_MOD_HIDDEN
#else
#define AOM_MOD_NOINLINE __attribute__((noinline))
// Clang takes a test against zero for likely true and would lay the hooked path out as the hot one.
#define AOM_MOD_UNLIKELY(x) __builtin_expect(!!(x), 0)
// Reached without the GOT in a shared library (Android).
#define AOM_MOD_HIDDEN __attribute__((visibility("hidden")))
#endif

namespace kernel {
namespace platform {
namespace modhook {

// How an argument or result crosses to Lua. Ptr: a PS2 address (a struct view when the pointee has one); Ref: the
// address of a reference argument, read-only; Fn: a function pointer, a host address Lua can neither call nor change.
enum class Kind : std::uint8_t { None, Bool, Int, Float, Ptr, Ref, Fn };

struct Value {
    long long i = 0;
    double f = 0.0;
};

inline constexpr int kMaxArgs = 16;
inline constexpr int kCapacity = 16384;

// One hooked call on its way through Invoke<>; lives on the calling fiber's stack.
struct Frame {
    int id = 0;
    int nargs = 0;
    Value args[kMaxArgs];
    Value ret;
    bool hasRet = false;
    bool skip = false;         // a pre hook skipped the body; ret holds what it returns
    bool argsChanged = false;  // write args back before the body
};

// Set while any hook, rule, observer or trace is on for the id.
inline AOM_MOD_HIDDEN std::uint8_t g_on[kCapacity];
// One-shot: set by Invoke<> right before it calls the body, cleared by the body's own hook line.
inline AOM_MOD_HIDDEN std::uint8_t g_consume[kCapacity];

// Out of line, in mod_hook_lua_backend.cpp.
void before(Frame& f);
void after(Frame& f);
std::uint64_t hostToAddr(const void* p);
void* addrToHost(std::uint64_t a);

template <class Sig> struct FnTraits;
template <class R, class... P> struct FnTraits<R (*)(P...)> {
    using Ret = R;
    using Args = std::tuple<P...>;
    using Plain = R (*)(P...);
    static constexpr std::size_t arity = sizeof...(P);
};
template <class R, class... P> struct FnTraits<R (*)(P...) noexcept> : FnTraits<R (*)(P...)> {};

template <class T> constexpr Kind kindOf() {
    using U = std::remove_cv_t<T>;
    if constexpr (std::is_void_v<U>)
        return Kind::None;
    else if constexpr (std::is_lvalue_reference_v<T>)
        return Kind::Ref;
    else if constexpr (std::is_same_v<U, bool>)
        return Kind::Bool;
    else if constexpr (std::is_integral_v<U> || std::is_enum_v<U>)
        return Kind::Int;
    else if constexpr (std::is_floating_point_v<U>)
        return Kind::Float;
    else if constexpr (std::is_pointer_v<U> && !std::is_function_v<std::remove_pointer_t<U>>)
        return Kind::Ptr;
    else if constexpr (std::is_pointer_v<U>)
        return Kind::Fn;
    else
        return Kind::None;
}

template <class T> constexpr bool marshalable() {
    return std::is_void_v<T> || kindOf<T>() != Kind::None;
}

// C++ value -> Value.
template <class P, class V> void store(const V& v, Value& out) {
    static_assert(marshalable<P>(), "a hooked or called function has an argument or result type mods cannot carry");
    constexpr Kind k = kindOf<P>();
    if constexpr (k == Kind::Ref)
        out.i = static_cast<long long>(hostToAddr(&v));
    else if constexpr (k == Kind::Bool)
        out.i = v ? 1 : 0;
    else if constexpr (k == Kind::Int)
        out.i = static_cast<long long>(v);
    else if constexpr (k == Kind::Float)
        out.f = static_cast<double>(v);
    else if constexpr (k == Kind::Ptr)
        out.i = static_cast<long long>(hostToAddr(v));
    else if constexpr (k == Kind::Fn)
        out.i = static_cast<long long>(reinterpret_cast<std::uintptr_t>(v));
}

// Value -> C++ value; never for a Ref.
template <class P> std::remove_cv_t<P> load(const Value& in) {
    using U = std::remove_cv_t<P>;
    constexpr Kind k = kindOf<P>();
    if constexpr (k == Kind::Bool)
        return in.i != 0;
    else if constexpr (k == Kind::Int)
        return static_cast<U>(in.i);
    else if constexpr (k == Kind::Float)
        return static_cast<U>(in.f);
    else if constexpr (k == Kind::Ptr)
        return static_cast<U>(addrToHost(static_cast<std::uint64_t>(in.i)));
    else if constexpr (k == Kind::Fn)
        return reinterpret_cast<U>(static_cast<std::uintptr_t>(in.i));
    else
        return U{};
}

template <class P, class V> void writeBack(const Value& in, V& var) {
    if constexpr (kindOf<P>() != Kind::Ref && !std::is_const_v<V>)
        var = load<P>(in);
}

template <class Sig, std::size_t... I, class... A>
void storeArgs(Frame& f, std::tuple<A&...>& vars, std::index_sequence<I...>) {
    using Args = typename FnTraits<Sig>::Args;
    (store<std::tuple_element_t<I, Args>>(std::get<I>(vars), f.args[I]), ...);
}

template <class Sig, std::size_t... I, class... A>
void writeArgs(const Frame& f, std::tuple<A&...>& vars, std::index_sequence<I...>) {
    using Args = typename FnTraits<Sig>::Args;
    (writeBack<std::tuple_element_t<I, Args>>(f.args[I], std::get<I>(vars)), ...);
}

// What game.call and the Lua side know of a hookable function's types. Its hook line registers them (Reg<> below),
// so the generated name table never has to name the function: a definition reached through an include inside a
// namespace has a qualified name no text scan can give.
struct ArgInfo {
    Kind kind = Kind::None;
    std::uint8_t size = 0;  // Int: bytes; Ptr, Ref: bytes of the pointee (1 when void or incomplete), capped at 255
    bool isSigned = false;
    std::int16_t view = -1;  // Ptr, Ref: the pointee's struct view, set from viewSlot by registerBindings
    const std::int16_t* viewSlot = nullptr;
};

// One hook line's registration; its RegistrationOf<Fn> holds the function.
struct Registration;

// game.call: calls reg's function.
using Thunk = void (*)(const Registration& reg, const Value* args, Value* ret);

struct Typed {
    int nargs = -1;  // -1: no hook line registered this id
    const ArgInfo* args = nullptr;
    ArgInfo ret;
    Thunk call = nullptr;
};

struct Registration {
    int id;
    Typed typed;
};
template <class Fn> struct RegistrationOf : Registration {
    Fn fn;
    constexpr RegistrationOf(int i, const Typed& t, Fn f) : Registration{i, t}, fn(f) {}
};

// Filled by registerBindings from the registrations the linker kept; null: no hook line registered the id.
inline const Registration* g_reg[kCapacity];

// The struct view of a pointee type, shared by every file; main.cpp sets the ones mod_data_tables_backend.h has.
template <class E> struct ViewSlot {
    static inline std::int16_t id = -1;
};

template <class T, class = void> struct Complete : std::false_type {};
template <class T> struct Complete<T, std::void_t<decltype(sizeof(T))>> : std::true_type {};

template <class T> constexpr ArgInfo infoOf() {
    ArgInfo a;
    a.kind = kindOf<T>();
    using U = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (std::is_lvalue_reference_v<T> || (std::is_pointer_v<U> && kindOf<T>() == Kind::Ptr)) {
        using E = std::remove_cv_t<std::conditional_t<std::is_lvalue_reference_v<T>, U, std::remove_pointer_t<U>>>;
        if constexpr (!std::is_void_v<E> && Complete<E>::value) {
            a.size = static_cast<std::uint8_t>(sizeof(E) > 255 ? 255 : sizeof(E));
            a.viewSlot = &ViewSlot<E>::id;
        } else {
            a.size = 1;
        }
    } else if constexpr (std::is_integral_v<U> || std::is_enum_v<U>) {
        a.size = static_cast<std::uint8_t>(sizeof(U));
        if constexpr (std::is_enum_v<U>)
            a.isSigned = std::is_signed_v<std::underlying_type_t<U>>;
        else
            a.isSigned = std::is_signed_v<U>;
    } else if constexpr (std::is_floating_point_v<U>) {
        a.size = static_cast<std::uint8_t>(sizeof(U));
    }
    return a;
}

template <class Sig> struct ArgTable;
template <class R, class... P> struct ArgTable<R (*)(P...)> {
    static constexpr ArgInfo value[sizeof...(P) > 0 ? sizeof...(P) : 1] = {infoOf<P>()...};
};

template <class P> decltype(auto) callArg(const Value& v) {
    if constexpr (std::is_lvalue_reference_v<P>)
        return *static_cast<std::remove_reference_t<P>*>(addrToHost(static_cast<std::uint64_t>(v.i)));
    else
        return load<P>(v);
}

// Every template with code below is made once per signature, not per function: thousands of hook lines share a few
// hundred, which keeps main.cpp's compile and the exe small.
template <class Fn> struct Caller;
template <class R, class... P> struct Caller<R (*)(P...)> {
    using Fn = R (*)(P...);
    template <std::size_t... I> static void with(Fn fn, const Value* a, Value* ret, std::index_sequence<I...>) {
        if constexpr (std::is_void_v<R>)
            fn(callArg<P>(a[I])...);
        else
            store<R>(fn(callArg<P>(a[I])...), *ret);
    }
    static void thunk(const Registration& reg, const Value* a, Value* ret) {
        with(static_cast<const RegistrationOf<Fn>&>(reg).fn, a, ret, std::index_sequence_for<P...>{});
    }
};

template <auto F> constexpr Typed typedOf() {
    using Plain = typename FnTraits<decltype(F)>::Plain;
    static_assert(FnTraits<Plain>::arity <= static_cast<std::size_t>(kMaxArgs), "too many arguments for a hook");
    Typed t;
    t.nargs = static_cast<int>(FnTraits<Plain>::arity);
    t.args = ArgTable<Plain>::value;
    t.ret = infoOf<typename FnTraits<Plain>::Ret>();
    t.call = &Caller<Plain>::thunk;
    return t;
}

// One constant pointer per hook line in the section .aomhk$m, which registerBindings walks between the $a and $z
// markers (mod_hook_lua_backend.cpp). It is referenced only from the hook line's own cold path, so a function the
// game never emits leaves no registration and pulls in nothing: registering from a dynamic initializer instead made
// the linker emit every dead ported function and its never-defined callees.
#if defined(_MSC_VER)
#pragma section(".aomhk$a", read)
#pragma section(".aomhk$m", read)
#pragma section(".aomhk$z", read)
#define AOM_MOD_REG_SECTION __declspec(allocate(".aomhk$m"))
#elif defined(__APPLE__)
#define AOM_MOD_REG_SECTION __attribute__((section("__DATA,aomhk")))
#else
#define AOM_MOD_REG_SECTION __attribute__((section("aomhk")))
#endif

template <int Id, auto F> struct Reg {
    using Plain = typename FnTraits<decltype(F)>::Plain;
    static constexpr RegistrationOf<Plain> info{Id, typedOf<F>(), F};
    AOM_MOD_REG_SECTION static inline const Registration* const entry = &info;
};

// The cold half of a hook line. It takes the arguments as the function does, so the hooked body never has its
// parameters' addresses taken; runs the hooks, then calls the body once more with g_consume set.
// The hook line's use of its entry keeps the registration linked.
// Static: a call operator's temporary object has its address taken, and -fstack-protector-strong then gives every
// hooked body a stack frame and a canary.
template <class Sig> struct Invoke;
template <class R, class... P> struct Invoke<R (*)(P...)> {
    using Sig = R (*)(P...);
    AOM_MOD_NOINLINE static R call(const Registration* const* entry, P... a) {
        const auto& reg = static_cast<const RegistrationOf<Sig>&>(**entry);
        Frame f;
        f.id = reg.id;
        f.nargs = static_cast<int>(sizeof...(P));
        f.hasRet = !std::is_void_v<R>;
        std::tuple<P&...> vars(a...);
        storeArgs<Sig>(f, vars, std::index_sequence_for<P...>{});
        before(f);
        if (f.argsChanged)
            writeArgs<Sig>(f, vars, std::index_sequence_for<P...>{});
        if constexpr (std::is_void_v<R>) {
            if (!f.skip) {
                g_consume[reg.id] = 1;
                reg.fn(a...);
            }
            after(f);
        } else if constexpr (std::is_lvalue_reference_v<R>) {
            g_consume[reg.id] = 1;
            R r = reg.fn(a...);
            store<R>(r, f.ret);
            after(f);
            return r;
        } else {
            if (!f.skip) {
                g_consume[reg.id] = 1;
                store<R>(reg.fn(a...), f.ret);
            }
            after(f);
            return load<R>(f.ret);
        }
    }
};

}  // namespace modhook
}  // namespace platform
}  // namespace kernel

// The first statement of a hookable body. `id` names its aom_mod_id entry, `name` the function, and the rest are
// its parameters in order.
#define AOM_MOD_HOOK_AS(id, name, ...)                                                                                 \
    if (AOM_MOD_UNLIKELY(::kernel::platform::modhook::g_on[::aom_mod_id::id])) {                                       \
        if (::kernel::platform::modhook::g_consume[::aom_mod_id::id])                                                  \
            ::kernel::platform::modhook::g_consume[::aom_mod_id::id] = 0;                                              \
        else                                                                                                           \
            return ::kernel::platform::modhook::                                                                       \
                Invoke<::kernel::platform::modhook::FnTraits<decltype(&name)>::Plain>::call(                           \
                    &::kernel::platform::modhook::Reg<::aom_mod_id::id, &name>::entry, ##__VA_ARGS__);                 \
    }
#define AOM_MOD_HOOK(name, ...) AOM_MOD_HOOK_AS(name, name, ##__VA_ARGS__)

#endif
