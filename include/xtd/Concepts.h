#pragma once
#include "xtd/StdHeaders.h"

// A wrapper around std concepts and traits
namespace xtd::concepts {
    template<typename T>
    concept StandardLayoutT = std::is_standard_layout_v<T>;

    template<typename T>
    concept Pointer = std::is_pointer_v<T>;

    template<typename T>
    concept Integral = std::integral<T>;

    template<typename T>
    concept UIntegral = std::unsigned_integral<T>;

    template<typename T>
    concept FloatingPoint = std::floating_point<T>;

    template<typename T>
    concept Enum = std::is_enum_v<T>;

    template<typename From, typename To>
    concept Convertible = std::is_convertible_v<From, To>;
}