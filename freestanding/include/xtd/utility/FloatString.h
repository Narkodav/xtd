#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/containers/Array.h"
#include "xtd/containers/Span.h"
#include "xtd/containers/StringView.h"
#include "xtd/utility/Traits.h"
#include "xtd/utility/Functions.h"
#include "xtd/utility/IntString.h"
#include "xtd/math/Int.h"
#include "xtd/debug/Checks.h"

// C string utilities, this is a separate file from int because it depends on big integers which depends on IntString utilities
namespace xtd::utility {
    template <typename F>
    constexpr size_t expBits = xtd::utility::bitWidth(unsigned(2 * std::numeric_limits<F>::max_exponent - 1));

    // The amount of bits in a floating point type matches the mantissa exponent and sign bits exactly
    template <typename F>
    inline constexpr bool packed = std::numeric_limits<F>::is_iec559 && std::numeric_limits<F>::radix == 2 &&
        1 + expBits<F> + (std::numeric_limits<F>::digits - 1) == int(sizeof(F) * CHAR_BIT);

    // Flat integer implementations
    template<typename F> concept Float32IEEE754T = (sizeof(F) == 4 && packed<F> && std::numeric_limits<F>::digits == 24 && std::numeric_limits<F>::max_exponent == 128);
    template<typename F> concept Float64IEEE754T = (sizeof(F) == 8 && packed<F> && std::numeric_limits<F>::digits == 53 && std::numeric_limits<F>::max_exponent == 1024);
    template<typename F> concept FloatStandardIEEE754T = Float32IEEE754T<F> || Float64IEEE754T<F>;
    template<typename F> concept Float128IEEE754T = (sizeof(F) == 16 && packed<F> && std::numeric_limits<F>::digits == 113 && std::numeric_limits<F>::max_exponent == 16384);

    //X87 long double is explicitly padded, any integer casting is invalid in principle
    template<typename F> concept FloatX87IEEE754T = (sizeof(F) >= 10 && !packed<F> && std::numeric_limits<F>::digits == 64 && std::numeric_limits<F>::max_exponent == 16384);
    template<typename F> concept FloatNonStandard = !FloatStandardIEEE754T<F> && !Float128IEEE754T<F> && !FloatX87IEEE754T<F>;

    enum class FloatFormat { General, Fixed, Scientific };

    // Raw IEEE float integer parts, exponents must be unbiased and the leading bit is implicit except for x87, where it is explicit
    struct FloatParts {
        uint64_t hi = 0;
        uint64_t lo = 0;
        int  exp = 0;
        bool sign = false;
    };

    template<FloatStandardIEEE754T Src>
    constexpr FloatParts getFloatParts(Src src) {
        constexpr int p = std::numeric_limits<Src>::digits - 1; // 52/23 one bit is implicit
        constexpr int w = expBits<Src>;                         // 11/8
        //constexpr int b = std::numeric_limits<Src>::max_exponent - 1;  // 1023/127
        using U = std::conditional_t<sizeof(Src) == 4, uint32_t, uint64_t>;

        FloatParts parts{};

        // endian-neutral
        const U v = std::bit_cast<U>(src);
        parts.exp = (v >> p) & ((U(1) << w) - 1);
        parts.lo = static_cast<uint64_t>(v & ((U(1) << p) - 1));
        parts.hi = 0;
        parts.sign = (v >> (p + w)) != 0;

        return parts;
    }

    // // ---- x87 80-bit in a 12/16-byte object ----
    // template<FloatX87IEEE754T Src>
    // constexpr FloatParts getFloatParts(Src src) {
    //     static_assert(std::endian::native == std::endian::little);
    //     //constexpr int p = std::numeric_limits<Src>::digits; // 64
    //     constexpr int w = expBits<long double>; // 15
    //     //constexpr int b = std::numeric_limits<long double>::max_exponent - 1;  // 16383

    //     // Should work and be portable because xtd::containers::Array matches std::array and std::array is not generally an intrinsic
    //     xtd::containers::Array<uint8_t, sizeof(long double)> by = std::bit_cast(src); // by[10..] are indeterminate
    //     uint64_t sig = 0; uint16_t se = 0;
    //     for(size_t i = 0; i < 8; ++i) sig |= static_cast<uint64_t>(by[i]) << i * 8;
    //     for(size_t i = 0; i < 2; ++i) se |= static_cast<uint16_t>(by[i + 8]) << i * 8;

    //     FloatParts parts{};
    //     parts.exp = se & ((1u << w) - 1);
    //     parts.lo = sig;
    //     parts.hi = 0;
    //     parts.sign = (se >> w) != 0;

    //     return parts;
    // }

    // // ---- binary128 in a 16-byte object ----
    // template<Float128IEEE754T Src>
    // constexpr FloatParts getFloatParts(Src src) {
    // #if defined(__SIZEOF_INT128__)
    //     static_assert(sizeof(long double) == 16);
    //     using u128 = unsigned __int128;
    //     constexpr int p = 113;
    //     constexpr int w = expBits<long double>; // 15

    //     const u128 v     = std::bit_cast<u128>(src);        // endian-neutral, works on s390x BE too
        
    //     FloatParts parts{};
    //     const u128 frac  = v & ((u128(1) << (p - 1)) - 1);

    //     parts.exp = ((v >> (p - 1)) & ((u128(1) << w) - 1));
    //     parts.lo = std::uint64_t(frac);
    //     parts.hi = std::uint64_t(frac >> 64);
    //     parts.sign = (v >> (p - 1 + w)) != 0;
    //     return parts;
    // #else
    //     return getFloatPartsSlow(src);   // slow path, unreachable in practice
    // #endif
    // }

    // Converts a float mantissa and exponent in base to a string, doesn't display sign
    // the value is assumed to be 0.d1 d2 ... dn * base^k
    template<typename CharT>
    constexpr CharT* floatDigitsToChars(CharT* begin, CharT* end, const CharT* digits, size_t count, int64_t exponent, size_t base, FloatFormat format, size_t sciThreshold) {
        XTD_DEBUG_VERIFY(count >= 1, "count must be greater to or equal 1");
        const int64_t x = exponent - 1; // exponent in d1.d2... form
        const bool scientific = format == FloatFormat::Scientific || (format == FloatFormat::General && (x < -4 || x >= int64_t(sciThreshold)));
        const auto start = begin;
        if(scientific) {
            if(size_t(end - begin) < 3) return start; // Must fit one digits, 'e' and at least one exponent digit
            *begin++ = digits[0];
            if(count > 1) {
                if(size_t(end - begin) < count + 2) return start; // Must fit all digits, '.', 'e' and at least one exponent digit
                *begin++ = CharT('.');
                xtd::utility::memcpy(digits + 1, digits + count, begin);
                begin += count - 1;
            }
            *begin++ = base <= 10 ? CharT('e') : CharT('@'); // 'e' is a digit above base 14
            auto b = toChars<true, CharT>(begin, end, x);
            if (b == begin) return start;
            begin = b;
        } else if(exponent <= 0) {
            const int64_t leadingZeroes = -exponent;
            if(size_t(end - begin) < 2 + leadingZeroes + count) return start; // Must fit all digits, '.', and all zeroes from the exponent
            *begin++ = CharT('0');
            *begin++ = CharT('.');
            xtd::utility::memset(begin, begin + leadingZeroes, CharT('0')); begin += leadingZeroes;
            xtd::utility::memcpy(digits, digits + count, begin); begin += count;
        } else {
            const size_t intLen = size_t(exponent);                     // digits before the point
            if(count > intLen) {                                        // e.g. 123.45
                const size_t fracLen = count - intLen;
                if(size_t(end - begin) < intLen + 1 + fracLen) return start;
                xtd::utility::memcpy(digits, digits + intLen, begin);     begin += intLen;
                *begin++ = CharT('.');
                xtd::utility::memcpy(digits + intLen, digits + count, begin); begin += fracLen;
            } else {                                                // e.g. 1000: digits then padding zeros
                const size_t zeroLen = intLen - count;
                if(size_t(end - begin) < intLen) return start;
                xtd::utility::memcpy(digits, digits + count, begin);   begin += count;
                xtd::utility::memset(begin, begin + zeroLen, CharT('0')); begin += zeroLen;
            }
        }
        return begin;
    }

    // Fast path for IEC 559 (IEEE 754) floats with 8 or less bytes, that's float and double on any reasonable desktop target
    // Returns one past the last written character, or `begin` unchanged if the buffer was too small.
    // The algorithm is dragon4 derived
    // The maximum possible size is 1024 for the worst case scenario denormal, plus sign
    // Scientific format at most consumes 63 characters
    // General format clamps to scientific notation, so 63
    template<bool displayPlusSign, typename CharT, FloatStandardIEEE754T Src>
    constexpr CharT* toChars(CharT* begin, CharT* end, Src src, size_t base = 10, FloatFormat format = FloatFormat::General, size_t significantDigits = std::numeric_limits<Src>::digits + 2) {
        XTD_DEBUG_VERIFY(base >= 2 && base <= 16, "Base must be bigger or equal to 2 and smaller or equal to 16");
        if(begin == end) return begin; // early return
        if(significantDigits == 0) return begin; // This is not necessarily an error case, it just prints nothing

        constexpr int    P       = std::numeric_limits<Src>::digits; // 24 / 53, includes the implicit bit
        constexpr int    bias    = (1 << (expBits<Src> - 1)) - 1;    // 127 / 1023
        constexpr int    maxExp  = (1 << expBits<Src>) - 1;          // all ones: inf / NaN
        constexpr size_t maxDigits = P + 2;                          // shortest output never exceeds P digits in any base >= 2
        // r, s, m+ and m- never exceed ~ (bias + P + a few) bits
        constexpr size_t bigNumLimbs = (size_t(bias) + P + 16) / (sizeof(uint64_t) * 8) + 1;     // 18 limbs for double, 3 for float
        using Big = xtd::math::Uint<bigNumLimbs>;

        CharT* const start = begin;
        const auto parts = getFloatParts(src);

        // ---- sign and special values ---------------------------------------------------------
        if(parts.exp != maxExp) {
            if(parts.sign) *begin++ = CharT('-');
            else if constexpr(displayPlusSign) *begin++ = CharT('+');
        }
        else if(parts.lo != 0) {
            for(const char* p = "NaN"; *p; ++p) {
                if(begin == end) return start;
                *begin++ = CharT(*p);
            }
            return begin;
        }
        else {
            for(const char* p = "inf"; *p; ++p) {
                if(begin == end) return start;
                *begin++ = CharT(*p);
            }
            return begin;
        }
        if(parts.exp == 0 && parts.lo == 0) {
            if(begin == end) return begin;
            *begin++ = CharT('0');
            return begin;
        }

        // ---- v = f * 2^e ---------------------------------------------------------------------
        uint64_t f = parts.lo;
        int e;
        if(parts.exp == 0) {            // subnormal: no implicit bit, exponent pinned to the minimum
            e = 1 - bias - (P - 1);     // -1074 / -149
        } else {
            f |= uint64_t(1) << (P - 1);
            e = parts.exp - bias - (P - 1);
        }
        const bool even = (f & 1) == 0;                       // round-half-even: interval endpoints are inclusive
        const bool boundary = parts.lo == 0 && parts.exp > 1; // f is a power of two, the gap below is half the gap above

        // ---- v = r/s, margins m+/s and m-/s (everything scaled by 2, or 4 at a boundary) --------
        Big r, s, mp, mm;
        if(e >= 0) {
            const Big pe = xtd::math::pow2<Big>(unsigned(e));
            if(boundary) { r = Big(f) * pe * Big(4); s = 4; mp = pe * Big(2); mm = pe; }
            else         { r = Big(f) * pe * Big(2); s = 2; mp = pe;          mm = pe; }
        } else {
            const Big pe = xtd::math::pow2<Big>(unsigned(-e));
            if(boundary) { r = Big(f) * Big(4); s = pe * Big(4); mp = 2; mm = 1; }
            else         { r = Big(f) * Big(2); s = pe * Big(2); mp = 1; mm = 1; }
        }

        // ---- estimate k = ceil(log_base(v)); can only come out too low, the fixup corrects that --
        constexpr double log2Of[17] = { 0, 0, 1.0, 1.584962500721156, 2.0, 2.321928094887362, 2.584962500721156,
            2.807354922057604, 3.0, 3.169925001442312, 3.321928094887362, 3.459431618637297, 3.584962500721156,
            3.700439718141092, 3.807354922057604, 3.906890595608519, 4.0 };
        const double est = double(int(std::bit_width(f)) - 1 + e) / log2Of[base] - 1e-10;
        int k = int(est);
        if(double(k) < est) ++k; // ceil, int() truncates toward zero

        if(k >= 0) {
            s = s * xtd::math::pow(Big(base), unsigned(k));
        } else {
            const Big t = xtd::math::pow(Big(base), unsigned(-k));
            r = r * t; mp = mp * t; mm = mm * t;
        }

        if(significantDigits > maxDigits) significantDigits = maxDigits;
        const size_t want = significantDigits;

        const bool shortest = significantDigits == maxDigits;
        // fixup the estimate
        if(shortest) {
            const Big t = r + mp;
            // the upper end of the interval must stay below 1
            if(even) while(t >= s) {s = s * Big(base); ++k;}
            else while(t > s) {s = s * Big(base); ++k;}
        } 
        else { 
            // the value itself must stay below 1
            while(r >= s) { s = s * Big(base); ++k; } 
        } 

        // ---- digit generation -----------------------------------------------------------------
        CharT digits[maxDigits];
        size_t n = 0;
        bool roundUp = false;
        const Big zero = 0;

        auto nextDigit = [&] {
            r = r * Big(base);
            uint8_t d = 0;
            while(r >= s) { r = r - s; ++d; }   // quotient is < base, subtraction beats a full bignum division
            return d;
        };
        // remainder > half, or exactly half and the last digit is odd (round half to even)
        auto pastHalf = [&](unsigned last) {
            const Big r2 = r * Big(2);
            return r2 > s || (r2 == s && (last & 1));
        };

        if(shortest) {
            while(true) {
                const uint8_t d = nextDigit();
                mp = mp * Big(base);
                mm = mm * Big(base);
                const Big t = r + mp;
                const bool low  = even ? r <= mm : r < mm;  // stopping here (truncating) stays above the lower bound
                const bool high = even ? t >= s : t > s;    // stopping here with d+1 stays below the upper bound

                digits[n++] = CharT(d);
                if(low || high) {
                    roundUp = (low && high) ? pastHalf(d) : high;
                    break;
                }
                if(n == maxDigits) { roundUp = pastHalf(d); break; } // unreachable for valid input, just a guard
            }
        } else {
            while(n < want) {
                digits[n++] = CharT(nextDigit());
                if(r == zero) break;        // exact, every further digit is 0
            }
            if(r != zero) roundUp = pastHalf(digits[n - 1]);
        }

        // in shortest mode this never carries; at a fixed precision 0.999.. can become 1.000..
        if(roundUp) {
            while(n > 0 && digits[n - 1] == CharT(base - 1)) --n;
            if(n == 0) { digits[0] = CharT(1); n = 1; ++k; }
            else ++digits[n - 1];
        }

        if(shortest || format == FloatFormat::General) { while(n > 1 && digits[n - 1] == 0) --n; }
        else { while(n < want) digits[n++] = CharT(); } // scientific / fixed keep the requested digits

        // ---- layout: value = 0.d1 d2 ... dn * base^k ---------------------------------------------
        const size_t sciThreshold = shortest ? std::numeric_limits<Src>::max_digits10 : want;

        auto b = floatDigitsToChars(begin, end, digits, n, k, base, format, sciThreshold);
        if(b == begin) return start;
        return begin;
    }

    // // Fast path for IEC 559 (IEEE 754) with more 16 bytes, that's long double on GCC, clang
    // template<bool displayPlusSign, typename CharT, Float128IEEE754T Src, typename Func>
    // constexpr decltype(auto) toChars(char* begin, char* end, Src src, FloatFormat format = FloatFormat::General) {
    //     // This uses 128 bit integers internally because the 128 long double implies their existence, otherwise fallback to slow path

        
    // }

    // // Fast path for IEC 559 (IEEE 754) with more than 8 bytes, that's long double on non MSVC, macOS (x86-64 & arm64), ARM32 platforms
    // template<bool displayPlusSign, typename CharT, FloatX87IEEE754T Src, typename Func>
    // constexpr decltype(auto) toChars(char* begin, char* end, Src src, FloatFormat format = FloatFormat::General) {
        
    // }

    // // The portable fallback for non standard floats
    // template<bool displayPlusSign, typename CharT, FloatNonStandard Src, typename Func>
    // constexpr decltype(auto) toChars(char* begin, char* end, Src src, FloatFormat format = FloatFormat::General) {
        
        
    // }
}