#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/utility/Traits.h"
#include "xtd/utility/Functions.h"

namespace xtd::math {
    using LimbType = uint64_t;

    class UintTag {};
    class IntTag {};

    template<typename T> concept BigIntegral = std::is_base_of_v<UintTag, T> || std::is_base_of_v<IntTag, T>;
    template<typename T> concept BigSignedIntegral = std::is_base_of_v<IntTag, T>;
    template<typename T> concept BigUnsignedIntegral = std::is_base_of_v<UintTag, T>;

    template<typename T> concept Integral = std::integral<T> || BigIntegral<T>;
    template<typename T> concept SignedIntegral = std::signed_integral<T> || BigSignedIntegral<T>;
    template<typename T> concept UnsignedIntegral = std::unsigned_integral<T> || BigUnsignedIntegral<T>;
}

namespace xtd::utility {
    template<xtd::math::BigUnsignedIntegral T>
    struct Numeric<T> {
        static inline consteval bool sign() noexcept { return false; }
        static inline consteval size_t digits() noexcept { return T::bitSize(); }
        static inline consteval size_t digits10() noexcept { 
            // Exact for every N from 1 to 146,964,308
            return static_cast<size_t>((digits() * xtd::utility::log10(2.0)) + 1);
        }
        static inline consteval size_t bits() noexcept { return T::bitSize(); }
        static inline consteval T max() noexcept { return T::max(); }
        static inline consteval T min() noexcept { return T::min(); }
    };

    template<xtd::math::BigSignedIntegral T>
    struct Numeric<T> {
        static inline consteval bool sign() noexcept { return true; }
        static inline consteval size_t digits() noexcept { return T::bitSize() - 1; }
        static inline consteval size_t digits10() noexcept { 
            // Exact for every N from 1 to 146,964,308
            return static_cast<size_t>((digits() * xtd::utility::log10(2.0)) + 1);
        }
        static inline consteval size_t bits() noexcept { return T::bitSize(); }
        static inline consteval T max() noexcept { return T::max(); }
        static inline consteval T min() noexcept { return T::min(); }
    };
}