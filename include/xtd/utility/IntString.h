#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/containers/Array.h"
#include "xtd/debug/Checks.h"
#include "xtd/utility/Traits.h"
#include "xtd/utility/Functions.h"
#include "xtd/math/Traits.h"
#include <cstddef>

// C string utilities
namespace xtd::utility {
    constexpr size_t maxBase = 36;
    constexpr size_t minBase = 2;

    // Accepts values from -15 to 15, returns abs digit
    template<typename CharT, std::integral Src>
    constexpr CharT getDigitChar(Src d) {
        constexpr const char* digits = "zuxwvutsrqponmlkjihgfedcba9876543210123456789abcdefghijklmnopqrstuvwxyz";
        return digits[d + maxBase - 1];
    }

    template<typename CharT, typename Src>
    constexpr CharT getSignChar(Src v) {
        constexpr CharT signs[2] = { CharT('+'), CharT('-') };
        return signs[v < Src()];
    }

    namespace detail {
        // 127 fits in every integral Dst (including int8_t) and is >= any base,
        // so `d >= base` rejects both invalid characters and out-of-base digits.
        inline constexpr uint8_t invalidDigit = std::numeric_limits<uint8_t>::max();

        inline constexpr auto charDigitTable = [] {
            xtd::containers::Array<uint8_t, 256> t{};
            for(auto& e : t) e = invalidDigit;
            for(uint8_t i = 0; i < 10; ++i) t['0' + i] = i;
            for(uint8_t i = 0; i < 26;  ++i) t['a' + i] = uint8_t(10 + i);
            for(uint8_t i = 0; i < 26; ++i)  t['A' + i] = uint8_t(10 + i);
            return t;
        }();
    }

    // Just cache the whole ASCII range; anything else maps to detail::invalidDigit
    template<std::integral Dst, typename CharT>
    constexpr Dst getCharDigit(CharT c) {
        static_assert(!std::is_same_v<Dst, bool>, "Dst must be able to hold a digit");
        const auto u = static_cast<std::make_unsigned_t<CharT>>(c);
        return Dst(detail::charDigitTable[u]);
    }
    template<xtd::math::BigIntegral Dst, typename CharT>
    constexpr typename Dst::ValueType getCharDigit(CharT c) {
        using ValueType = typename Dst::ValueType;
        static_assert(!std::is_same_v<ValueType, bool>, "Dst must be able to hold a digit");
        const auto u = static_cast<std::make_unsigned_t<CharT>>(c);
        return ValueType(detail::charDigitTable[u]);
    }

    // Converts an integral value to a string of a given base and returns the progressed pointer
    // If conversion failed returns begin
    // Compatible with big integers
    template<bool displayPlusSign, typename CharT, xtd::math::Integral Src>
    constexpr CharT* toChars(CharT* begin, CharT* end, Src src, size_t base = 10) {
        XTD_DEBUG_VERIFY(base >= minBase && base <= maxBase, "Base must be between 2 and 36");
        if(begin == end) return begin;
        if(src == Src()) {
            if constexpr(displayPlusSign) *begin++ = CharT('+');
            *begin++ = CharT('0');
            return begin;
        }
        const auto start = begin;
        auto b = static_cast<Src>(base);
        // Just reserve biggest possible size, its 65 chars at most, 64 digits + sign for regular integers
        // Big integers can take up more, but even for a 128 limb big int its only a kilobyte
        xtd::containers::Array<CharT, xtd::utility::Numeric<Src>::digits() + 1> buff;

        auto cursorArr = buff.end();
        if constexpr(!xtd::utility::Numeric<Src>::sign() && displayPlusSign) *begin++ = CharT('+');
        else if constexpr (displayPlusSign) *begin++ = getSignChar<CharT>(src);
        else if(src < Src()) *begin++ = CharT('-');

        while(src != Src()) {
            *--cursorArr = getDigitChar<CharT>(static_cast<ptrdiff_t>(src % b));
            src /= b;
        }
        auto s = buff.end() - cursorArr;
        if(int64_t(s) > end - begin) return start;
        xtd::utility::memcpy(cursorArr, buff.end(), begin);
        return begin + s;
    }

    // Parses an integer value from a string, returns begin if no values were consumed,
    // stops comsuming after encountering end or non digit chars
    // Compatible with big integers
    template<typename CharT, xtd::math::Integral Dst>
    constexpr const CharT* fromChars(const CharT* begin, const CharT* end, Dst& dst, size_t base = 10) {
        XTD_DEBUG_VERIFY(base >= minBase && base <= maxBase, "Base must be between 2 and 36");
        dst = Dst();
        auto b = static_cast<Dst>(base);

        auto parse = [&]<size_t isNegative>(CharT c){
            auto d = getCharDigit<Dst>(c);
            if(d >= b) return false;
            dst *= b;
            if constexpr (isNegative) {
                dst -= d;
            } else {
                dst += d;
            }
            return true;
        };

        if constexpr(xtd::utility::Numeric<Dst>::sign()) {
            if(*begin == CharT('-')) {
                ++begin;
                if(begin == end || !parse.template operator()<true>(*begin)) return begin - 1;
                ++begin;
                while(begin != end && parse.template operator()<true>(*begin)) ++begin;
                return begin;
            }
        }
        if(*begin == CharT('+')) {
            ++begin;
            if(begin == end || !(parse.template operator()<false>(*begin))) return begin - 1;
            ++begin;
        }
        while(begin != end && (parse.template operator()<false>(*begin))) ++begin;
        return begin;
    }
}