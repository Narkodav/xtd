#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/utility/Functions.h"

namespace xtd::utility {
    template <typename T>
    concept Character =
        std::same_as<T, char>     || std::same_as<T, int8_t>   || std::same_as<T, uint8_t> ||
        std::same_as<T, wchar_t>  || std::same_as<T, char8_t>  ||
        std::same_as<T, char16_t> || std::same_as<T, char32_t>;

    template<typename T> concept UTF8Char   = std::same_as<T, char>  ||std::same_as<T, char8_t>  || std::same_as<T, int8_t>   || std::same_as<T, uint8_t>;
    template<typename T> concept UTF16Char  = std::same_as<T, char16_t> || std::same_as<T, uint16_t> || std::same_as<T, int16_t> || (sizeof(wchar_t) == 2 && std::same_as<T, wchar_t>);
    template<typename T> concept UTF32Char  = std::same_as<T, char32_t> || std::same_as<T, uint32_t> || std::same_as<T, int32_t> || (sizeof(wchar_t) == 4 && std::same_as<T, wchar_t>);
    template<typename T> concept UTFChar    = UTF8Char<T> || UTF16Char<T> || UTF32Char<T>;
} // namespace xtd::utility

namespace xtd::utility {
    template<std::signed_integral T, size_t base> requires (base > 1)
    static consteval size_t baseDigits() {
        T val = std::numeric_limits<T>::min(); // use min because it has a bigger absolute value
        size_t digits = 0;

        while (val < 0) {
            val /= static_cast<T>(base);
            ++digits;
        }

        return digits;
    }

    template<std::unsigned_integral T, size_t base> requires (base > 1)
    static consteval size_t baseDigits() {
        T val = std::numeric_limits<T>::max();
        size_t digits = 0;

        while (val > 0) {
            val /= static_cast<T>(base);
            ++digits;
        }

        return digits;
    }

    template<typename...>
    inline constexpr bool AlwaysFalseV = false;

    // This is a wrapper over numeric_limits, not reimplemented because implementation is heavily platform dependent
    // This is also compatible with big integers
    template<typename T>
    struct Numeric;

    template<std::integral T>
    struct Numeric<T> {
        static inline consteval bool sign() noexcept { return std::numeric_limits<T>::is_signed; }
        static inline consteval size_t digits() noexcept { return std::numeric_limits<T>::digits; }
        static inline consteval size_t digits10() noexcept { return std::numeric_limits<T>::digits10; }
        static inline consteval size_t bits() noexcept { return sizeof(T) * CHAR_BIT; }
        static inline consteval T max() noexcept { return std::numeric_limits<T>::max(); }
        static inline consteval T min() noexcept { return std::numeric_limits<T>::min(); }

        // Returns the maximum number of digits a value of T can take up in a given base
        template<size_t b> static consteval size_t base() { return baseDigits<T, b>(); }
        static consteval size_t base2() noexcept { return base<2>(); }
        static consteval size_t base8() noexcept { return base<8>(); }
        static consteval size_t base10() noexcept { return base<10>(); }
        static consteval size_t base16() noexcept { return base<16>(); }
    };

    template<std::floating_point T>
    struct Numeric<T> {
        static inline consteval bool sign() noexcept { return std::numeric_limits<T>::is_signed; }
        static inline consteval T max() { return std::numeric_limits<T>::max(); }
        static inline consteval T min() { return std::numeric_limits<T>::min(); }

        static inline consteval T lowest() { return std::numeric_limits<T>::lowest(); }
        static inline consteval T epsilon() { return std::numeric_limits<T>::epsilon(); }
        static inline consteval T error() { return std::numeric_limits<T>::round_error(); }
        static inline consteval T denormMin() { return std::numeric_limits<T>::denorm_min(); }
        static inline consteval T infinity() { return std::numeric_limits<T>::infinity(); }
        static inline consteval T quietNaN() { return std::numeric_limits<T>::quiet_NaN(); }
        static inline consteval T signalingNaN() { return std::numeric_limits<T>::signaling_NaN(); }
        static inline consteval bool hasQuietNaN() { return std::numeric_limits<T>::has_quiet_NaN; }
        static inline consteval bool hasSignalingNaN() { return std::numeric_limits<T>::has_signaling_NaN; }
    };

    //Useful utility
    template <typename T, template <typename...> typename Template>
    inline constexpr bool isSpecializationOfImpl = false;

    template <template <typename...> typename T, typename... Args>
    inline constexpr bool isSpecializationOfImpl<T<Args...>, T> = true;

    template <typename T, template <typename...> class Template>
    concept SpecializationOf = isSpecializationOfImpl<std::remove_cvref_t<T>, Template>;
}

