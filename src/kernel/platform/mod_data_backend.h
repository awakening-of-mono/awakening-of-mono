#pragma once
// The row types of mod_data_tables_backend.h, which tools/gen_mod_data_tables.py generates: the Lua `cell` table
// and `struct` views. A field's offset, size and type come from
// the compiler here, so the generator only names the fields.
#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "../memory/ps2_field_backend.h"

namespace kernel {
namespace platform {
namespace moddata {

// Ptr: a Ptr32 field, read as its PS2 address. Struct: a struct with a view. Bytes: anything else (a struct with
// no view, a host pointer), reachable by address only. None: a cell whose type no source gives.
enum class ModType : std::uint8_t { None, U8, I8, U16, I16, U32, I32, U64, I64, F32, F64, Ptr, Struct, Bytes };
enum class ModModule : std::uint8_t { Kernel, Gamecore, Manager };

struct ModField {
    const char* name;
    std::uint32_t offset;
    std::uint32_t size;   // the whole field
    std::uint32_t count;  // elements; 1 unless an array (a multi-dimensional array counts every element)
    ModType type;         // of one element
    std::int16_t view;    // Struct: its view; Ptr: the pointee's view, or -1
};

struct ModView {
    const char* name;
    std::uint32_t size;
    const ModField* fields;
    std::size_t fieldCount;
};

struct ModCell {
    const char* name;
    std::uint32_t address;
    std::uint32_t size;   // bytes, 0 when no source gives it
    std::uint32_t count;  // elements of `type`; 0 when unknown
    ModType type;
    std::int16_t view;  // Struct only
    bool array;         // an array accessor's cell: indexed even when count is 1
    ModModule module;
};

template <class T> struct ModViewId {
    static constexpr int value = -1;
};

template <class T> struct ModPtr32 {
    static constexpr bool value = false;
    using target = void;
};
template <class U> struct ModPtr32<::kernel::ps2mem::Ptr32<U>> {
    static constexpr bool value = true;
    using target = U;
};
template <class T> struct ModBackRef {
    static constexpr bool value = false;
};
template <class U> struct ModBackRef<::kernel::ps2mem::BackRef<U>> {
    static constexpr bool value = true;
};

template <class E> constexpr ModType modTypeOf() {
    if constexpr (std::is_enum_v<E>) {
        return modTypeOf<std::underlying_type_t<E>>();
    } else if constexpr (std::is_same_v<E, bool>) {
        return ModType::U8;
    } else if constexpr (std::is_floating_point_v<E>) {
        return sizeof(E) == 4 ? ModType::F32 : sizeof(E) == 8 ? ModType::F64 : ModType::Bytes;
    } else if constexpr (std::is_integral_v<E>) {
        constexpr bool s = std::is_signed_v<E>;
        return sizeof(E) == 1   ? (s ? ModType::I8 : ModType::U8)
               : sizeof(E) == 2 ? (s ? ModType::I16 : ModType::U16)
               : sizeof(E) == 4 ? (s ? ModType::I32 : ModType::U32)
               : sizeof(E) == 8 ? (s ? ModType::I64 : ModType::U64)
                                : ModType::Bytes;
    } else if constexpr (ModPtr32<E>::value) {
        return ModType::Ptr;
    } else if constexpr (ModBackRef<E>::value) {
        return ModType::U32;
    } else if constexpr (std::is_class_v<E> || std::is_union_v<E>) {
        return ModViewId<E>::value >= 0 ? ModType::Struct : ModType::Bytes;
    } else {
        return ModType::Bytes;
    }
}

template <class E> constexpr int modViewOf() {
    if constexpr (ModPtr32<E>::value) {
        using U = std::remove_cv_t<typename ModPtr32<E>::target>;
        if constexpr (std::is_void_v<U>)
            return -1;
        else
            return ModViewId<U>::value;
    } else if constexpr (std::is_class_v<E> || std::is_union_v<E>) {
        return ModViewId<E>::value;
    } else {
        return -1;
    }
}

template <class F> using ModElem = std::remove_cv_t<std::remove_all_extents_t<F>>;

}  // namespace moddata
}  // namespace platform
}  // namespace kernel

#define AOM_MOD_FIELD(S, f)                                                                                            \
    ::kernel::platform::moddata::ModField {                                                                            \
        #f, static_cast<std::uint32_t>(offsetof(S, f)), static_cast<std::uint32_t>(sizeof(decltype(S::f))),            \
            static_cast<std::uint32_t>(sizeof(decltype(S::f)) /                                                        \
                                       sizeof(::kernel::platform::moddata::ModElem<decltype(S::f)>)),                  \
            ::kernel::platform::moddata::modTypeOf<::kernel::platform::moddata::ModElem<decltype(S::f)>>(),            \
            static_cast<std::int16_t>(                                                                                 \
                ::kernel::platform::moddata::modViewOf<::kernel::platform::moddata::ModElem<decltype(S::f)>>())        \
    }
