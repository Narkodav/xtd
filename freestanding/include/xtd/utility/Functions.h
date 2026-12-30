#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/containers/Traits.h"
#include "xtd/memory/Lifetime.h"
#include <cstring>
#include <cwchar>

namespace xtd::utility {
    template<containers::ContiguousIteratorType IteratorSrc, containers::ContiguousIteratorType IteratorDst>
    constexpr void copy(IteratorSrc begin, IteratorSrc end, IteratorDst dst) noexcept {
        if (std::is_constant_evaluated()) {
            for(auto it = begin; it < end; ++it, ++dst) *dst = *it;
        }
        else {
            const auto* b = static_cast<const std::byte*>(static_cast<const void*>(begin));
            const auto* e = static_cast<const std::byte*>(static_cast<const void*>(end));
            std::memcpy(static_cast<void*>(dst), b, static_cast<std::size_t>(e - b));
        }
    }

    template<typename T>
    constexpr void memset(T* begin, T* end, T val) noexcept {
        if (!std::is_constant_evaluated()) {
            if constexpr (sizeof(T) == 1) {
                std::memset(begin, val, end - begin);
                return;
            }
        }
        for(; begin < end; ++begin) *begin = val;
    }

    template<typename T>
    constexpr void memcpy(const T* begin, const T* end, T* dst) noexcept {
        if (std::is_constant_evaluated()) {
            for(; begin < end; ++begin, ++dst) *dst = *begin;
        }
        else {
            std::memcpy(dst, begin, static_cast<std::size_t>(end - begin) * sizeof(T));
        }
    }

    template<typename T>
    constexpr void memmove(const T* begin, const T* end, T* dst) noexcept {
        if (std::is_constant_evaluated()) {
            if (dst == begin) return;
            if(dst > begin) {
                auto size = end - begin;
                auto dstEnd = dst + size - 1;
                --end;
                for(; begin <= end; --end, --dstEnd) *dstEnd = *end;
            }
            else for(; begin < end; ++begin, ++dst) *dst = *begin;
        }
        else {
            std::memmove(dst, begin, static_cast<std::size_t>(end - begin) * sizeof(T));
        }
    }

    template<typename T>
    constexpr size_t strlen(const T* str) noexcept {
        if (!std::is_constant_evaluated()) {
            // Use intrinsics for regular chars
            if constexpr(std::same_as<T, char> || std::same_as<T, uint8_t> || std::same_as<T, int8_t>) {
                return std::strlen(str);
            }
            else if constexpr(std::same_as<T, wchar_t>) {
                return std::wcslen(str);
            }
        }
        size_t count = 0;
        while (*str != T()) {
            ++count;
            ++str;
        }
        return count;
    }

    template<typename T>
    constexpr int strcmp(const T* l, const T* r) noexcept {
        if (!std::is_constant_evaluated()) {
            if constexpr (std::same_as<T, char> || std::same_as<T, signed char> || std::same_as<T, unsigned char>) {
                return std::strcmp(reinterpret_cast<const char*>(l), reinterpret_cast<const char*>(r));
            } else if constexpr (std::same_as<T, wchar_t>) {
                return std::wcscmp(l, r);
            }
        }
        // Generic / constant-evaluated path
        using U = std::conditional_t<sizeof(T) == 1, unsigned char, T>; // byte types: compare as unsigned like strcmp
        while (*l != T() && *l == *r) { ++l; ++r; }
        const U a = static_cast<U>(*l);
        const U b = static_cast<U>(*r);
        return (a > b) - (a < b);
    }

    // Copies a null terminated string, returns the pointer to the null terminator
    template<typename T>
    constexpr T* strcpy(const T* src, T* dst, T terminator = T(0)) noexcept {
        if (!std::is_constant_evaluated()) {
            if constexpr (std::same_as<T, char> || std::same_as<T, signed char> || std::same_as<T, unsigned char>) {
                std::strcpy(reinterpret_cast<char*>(dst), reinterpret_cast<const char*>(src));
            } else if constexpr (std::same_as<T, wchar_t>) {
                return std::wcscpy(dst, src);
            }
        }
        // Generic / constant-evaluated path
        for(;*src != terminator;++src,++dst) *dst = *src;
        *dst = terminator;
        return dst;
    }

    // doesn't copy the null terminator
    template<typename CharDst, typename CharSrc>
    constexpr CharDst* copyStr(CharDst* begin, CharDst* end, const CharSrc* src, CharSrc terminator = CharSrc(0)) {
        for(;*begin != terminator && begin < end; ++begin, ++src) *begin = *src;
        return begin;
    }

    // returns the pointer to the start of the first match or strEnd
    // implement two way matching in the future
    template<typename IteratorStr, typename IteratorPat>
    constexpr IteratorStr find(IteratorStr strBegin, IteratorStr strEnd, IteratorPat patternBegin, IteratorPat patternEnd) noexcept {
        for (;; ++strBegin) {
            IteratorStr  s = strBegin;
            IteratorPat  p = patternBegin;

            for (;; ++s, ++p) {
                if (p == patternEnd)    return strBegin;
                if (s == strEnd)        return strEnd;
                if (*s != *p)           break;
            }
        }
    }

    template<typename IteratorStr, typename T>
    constexpr IteratorStr find(IteratorStr strBegin, IteratorStr strEnd, const T& val) noexcept {
        for(auto it = strBegin; it < strEnd; ++it) if(*it == val) return it;
        return strEnd;
    }

    // implement two way matching in the future
    template<typename IteratorStr, typename IteratorPat>
    constexpr IteratorStr rfind(IteratorStr strBegin, IteratorStr strEnd, IteratorPat patternBegin, IteratorPat patternEnd) noexcept {
        auto it = strEnd - 1;
        for (;; --it) {
            IteratorStr  s = it;
            IteratorPat  p = patternEnd - 1;

            for (;; --s, --p) {
                if (p == patternBegin - 1)    return s + 1;
                if (s == strBegin - 1)        return strEnd;
                if (*s != *p)                 break;
            }
        }
    }

    template<typename IteratorStr, typename T>
    constexpr IteratorStr rfind(IteratorStr strBegin, IteratorStr strEnd, const T& val) noexcept {
        for(auto it = strEnd - 1; it >= strBegin; --it) if(*it == val) return it;
        return strEnd;
    }

    template<typename IteratorStr, typename IteratorPat>
    constexpr IteratorStr findAny(IteratorStr strBegin, IteratorStr strEnd, IteratorPat patternbegin, IteratorPat patternEnd) noexcept {
        for(auto strIt = strBegin; strIt < strEnd; ++strIt) {
            for(auto patternIt = patternbegin; patternIt < patternEnd; ++patternIt) {
                if(*strIt == *patternIt) return strIt;
            }
        }
        return strEnd;
    }

    template<typename IteratorStr, typename IteratorPat>
    constexpr IteratorStr rfindAny(IteratorStr strBegin, IteratorStr strEnd, IteratorPat patternbegin, IteratorPat patternEnd) noexcept {
        for(auto strIt = strEnd - 1; strIt >= strBegin; --strIt) {
            for(auto patternIt = patternbegin; patternIt < patternEnd; ++patternIt) {
                if(*strIt == *patternIt) return strIt;
            }
        }
        return strEnd;
    }

    template<typename IteratorStr, typename IteratorPat>
    constexpr bool startsWith(IteratorStr strBegin, IteratorPat patternBegin, IteratorPat patternEnd) noexcept {
        for(; patternBegin < patternEnd; ++strBegin, ++patternBegin) {
            if(*strBegin != *patternBegin) return false;
        }
        return true;
    }

    template<typename IteratorStr, typename IteratorPat>
    constexpr bool endsWith(IteratorStr strEnd, IteratorPat patternBegin, IteratorPat patternEnd) noexcept {
        --strEnd; --patternEnd;
        for(; patternEnd >= patternBegin; --strEnd, --patternEnd) {
            if(*strEnd != *patternEnd) return false;
        }
        return true;
    }

    template<typename IteratorStr, typename IteratorPat>
    constexpr bool contains(IteratorStr strBegin, IteratorStr strEnd, IteratorPat patternBegin, IteratorPat patternEnd) noexcept {
        return find(strBegin, strEnd, patternBegin, patternEnd) != strEnd;
    }

    template<typename IteratorStr, typename T>
    constexpr bool contains(IteratorStr strBegin, IteratorStr strEnd, const T& val) noexcept {
        return find(strBegin, strEnd, val) != strEnd;
    }

    template<typename T> constexpr decltype(auto) max(const T& v) noexcept { return v; }
    template<typename T> constexpr decltype(auto) min(const T& v) noexcept { return v; }

    template<typename T, typename... Rest> constexpr decltype(auto) max(const T& l, const Rest&... rest) noexcept requires(sizeof...(Rest) > 0) { 
        const auto& r = max(rest...);
        return l > r ? l : r; 
    }
    template<typename T, typename... Rest> constexpr decltype(auto) min(const T& l, const Rest&... rest) noexcept requires(sizeof...(Rest) > 0) { 
        const auto& r = min(rest...);
        return l < r ? l : r; 
    }

    template<std::integral T>
    constexpr T alignPowerOf2(T numberToAlign, T alignment) noexcept {
        return ( numberToAlign + alignment - 1 ) & ~( alignment - 1 );
    }

    //Undefined for 0
    template<std::integral T>
    constexpr T alignNextPowerOf2(T n) noexcept {
            n--;
            n |= n >> 1;
            n |= n >> 2;
            if constexpr(sizeof(T) >= 1) {
                n |= n >> 4;
            }
            if constexpr(sizeof(T) >= 2) {
                n |= n >> 8;
            }
            if constexpr(sizeof(T) >= 4) {
                n |= n >> 16;
            }
            if constexpr(sizeof(T) >= 8) {
                n |= n >> 32;
            }
            if constexpr(sizeof(T) >= 16) {
                n |= n >> 64;
            }
            n++;
            return n;
    }

    // UB when num = 0
    constexpr size_t log2(size_t num) noexcept { return std::bit_width(num) - 1; }

    // Default constructs
    template<typename IteratorType, typename... Args>
    constexpr IteratorType constructRange(IteratorType begin, IteratorType end, Args&&... args) {
        for(;begin < end; ++begin) xtd::memory::constructAt(begin, std::forward<Args>(args)...);
        return begin;
    }

    template<typename IteratorType, typename SizeType, typename... Args>
    constexpr IteratorType constructRange(IteratorType begin, SizeType size, Args&&... args) {
        return constructRange(begin, begin + size, std::forward<Args>(args)...);
    }

    template<typename IteratorType, typename OtherIterator, typename... Args>
    constexpr IteratorType copyConstructRange(OtherIterator begin, OtherIterator end, IteratorType dst) {
        for(;begin < end; ++begin, ++dst) xtd::memory::copyTo(dst, *begin);
        return dst;
    }

    template<typename IteratorType, typename OtherIterator, typename... Args>
    constexpr IteratorType moveConstructRange(OtherIterator begin, OtherIterator end, IteratorType dst) {
        for(;begin < end; ++begin, ++dst) xtd::memory::moveTo(dst, *begin);
        return dst;
    }

    template<typename IteratorType, typename OtherIterator, typename... Args>
    constexpr IteratorType moveOrCopyConstructRange(OtherIterator begin, OtherIterator end, IteratorType dst) {
        for(;begin < end; ++begin, ++dst) xtd::memory::moveOrCopyTo(dst, *begin);
        return dst;
    }

    template<typename IteratorType>
    constexpr IteratorType destroyRange(IteratorType begin, IteratorType end) {
        validateIterators(begin, end);
        for(;begin < end; ++begin) xtd::memory::destroyAt(begin);
        return begin;
    }

    template<typename IteratorType, typename SizeType>
    constexpr IteratorType destroyRange(IteratorType begin, SizeType size) {
        return destroyRange(begin, begin + size);
    }

    namespace detail {
        // "move if possible, else copy" for construction
        template<typename T>
        inline constexpr bool canMoveConstruct = std::is_constructible_v<T, T&&>;
        template<typename T>
        inline constexpr bool canCopyConstruct = std::is_constructible_v<T, T&>;
        template<typename T>
        inline constexpr bool canConstruct = canMoveConstruct<T> || canCopyConstruct<T>;
        template<typename T>
        inline constexpr bool nothrowConstruct = canMoveConstruct<T>
            ? std::is_nothrow_constructible_v<T, T&&>
            : std::is_nothrow_constructible_v<T, T&>;

        // ...and for assignment To = From
        template<typename To, typename From>
        inline constexpr bool canMoveAssign = std::is_assignable_v<To&, From&&>;
        template<typename To, typename From>
        inline constexpr bool canCopyAssign = std::is_assignable_v<To&, From&>;
        template<typename To, typename From>
        inline constexpr bool canAssign = canMoveAssign<To, From> || canCopyAssign<To, From>;
        template<typename To, typename From>
        inline constexpr bool nothrowAssign = canMoveAssign<To, From>
            ? std::is_nothrow_assignable_v<To&, From&&>
            : std::is_nothrow_assignable_v<To&, From&>;

        template<typename To, typename From>
        constexpr void assign(To& to, From& from) noexcept(nothrowAssign<To, From>) {
            if constexpr (canMoveAssign<To, From>) to = std::move(from);
            else                                      to = from;
        }

        template<typename T>
        constexpr T makeTmp(T& src) noexcept(nothrowConstruct<T>) {
            if constexpr (canMoveConstruct<T>) return T(std::move(src));
            else                                 return T(src);
        }

        // Pick R for the temporary if it's constructible and at least as good as L:
        //   - L isn't constructible, or
        //   - R's construction is nothrow, or L's isn't
        template<typename R, typename L>
        inline constexpr bool tmpFromR = canConstruct<R> && (!canConstruct<L> || nothrowConstruct<R> || !nothrowConstruct<L>);

        // nothrow if both types are nothrow assignable in some fashion and if either R or L is nothrow constructible
        template<typename R, typename L>
        inline constexpr bool nothrowSwap = nothrowAssign<R, L> && nothrowAssign<L, R> && (tmpFromR<R, L> ? nothrowConstruct<R> : nothrowConstruct<L>);
    }

    template<typename R, typename L>
    constexpr void swap(R& r, L& l) noexcept(detail::nothrowSwap<R, L>) {
        static_assert(detail::canConstruct<R> || detail::canConstruct<L>, "swap: at least one of R or L must be move- or copy-constructible (needed for the temporary)");
        static_assert(detail::canAssign<R, L>, "swap: R must be move- or copy-assignable from L");
        static_assert(detail::canAssign<L, R>, "swap: L must be move- or copy-assignable from R");

        if constexpr (detail::tmpFromR<R, L>) {
            R tmp = detail::makeTmp(r);
            detail::assign(r, l);
            detail::assign(l, tmp);
        } else {
            L tmp = detail::makeTmp(l);
            detail::assign(l, r);
            detail::assign(r, tmp);
        }
    }

    template<typename Dst, typename Src>
    requires std::is_assignable_v<Dst, const Src&> || std::is_assignable_v<Dst, Src&&>
    inline void moveOrCopyExisting(Dst& dst, Src& src) {
        if constexpr (std::is_assignable_v<Dst, Src&&>) { return dst = std::move(src); }
        else if constexpr (std::is_assignable_v<Dst, const Src&>) { return dst = src; }
    }

    namespace detail {

    inline constexpr long double ln2Inv   = 1.442695040888963407359924681001892137L; // 1/ln(2)
    inline constexpr long double log10_2   = 0.301029995663981195213738894724493027L; // log10(2)
    inline constexpr long double log10_e   = 0.434294481903251827651128918916605082L; // log10(e)
    inline constexpr long double sqrt2     = 1.414213562373095048801688724209698079L;
    inline constexpr long double sqrtHalf = 0.707106781186547524400844362104849039L;

    // Table of 2^(2^i), built only while it stays finite (constant evaluation
    // rejects overflow to infinity, so we must never compute it).
    struct pow2Table {
        static constexpr int maxLevels = 15;
        long double p[maxLevels]{};
        int n = 0;

        constexpr pow2Table() {
            long double v = 2.0L;
            p[n++] = v;
            while (n < maxLevels && v <= std::numeric_limits<long double>::max() / v) {
                v *= v;
                p[n++] = v;
            }
        }
    };

    // For finite x > 0, returns m in [sqrt(1/2), sqrt(2)) and sets e so that x == m * 2^e.
    // Only multiplies/divides by powers of two, so it's exact.
    constexpr long double reduce(long double x, int& e) {
        constexpr pow2Table t{};
        e = 0;
        if (x >= 1.0L) {
            for (int i = t.n - 1; i >= 0; --i)
                while (x >= t.p[i]) { x /= t.p[i]; e += 1 << i; }      // x -> [1, 2)
        } else {
            for (int i = t.n - 1; i >= 0; --i)
                while (x * t.p[i] < 1.0L) { x *= t.p[i]; e -= 1 << i; } // x -> [1/2, 1)
        }
        if (x > sqrt2)           { x *= 0.5L; ++e; }
        else if (x < sqrtHalf)  { x *= 2.0L; --e; }
        return x;
    }

    // ln(m) = 2 * atanh(s), s = (m-1)/(m+1), |s| <= 0.1716
    constexpr long double lnNearOne(long double m) {
        const long double s  = (m - 1) / (m + 1);
        const long double s2 = s * s;
        long double term = s;
        long double sum  = s;
        for (int k = 3; k < 200; k += 2) {
            term *= s2;
            const long double add = term / k;
            sum += add;
            const long double a = add < 0 ? -add : add;
            const long double b = sum < 0 ? -sum : sum;
            if (a <= std::numeric_limits<long double>::epsilon() * b) break;
        }
        return 2 * sum;
    }

    // Handles NaN, negative, zero, +inf. Returns true if `out` was set.
    template <typename R>
    constexpr bool specialCases(R x, R& out) {
        if (x != x)                                  { out = x; return true; }
        if (x < 0)                                   { out = std::numeric_limits<R>::quiet_NaN(); return true; }
        if (x == 0)                                  { out = -std::numeric_limits<R>::infinity(); return true; }
        if (x == std::numeric_limits<R>::infinity()) { out = x; return true; }
        return false;
    }

    template <typename T>
    using floatResultT = std::conditional_t<std::is_floating_point_v<T>, T, double>;

    } // namespace detail

    template <typename T>
    constexpr detail::floatResultT<T> log2(T x) {
        if (std::is_constant_evaluated()) {
            static_assert(std::is_arithmetic_v<T>, "T must be an arithmetic type");
            using R = detail::floatResultT<T>;
            R v = static_cast<R>(x), out{};
            if (detail::specialCases(v, out)) return out;

            int e = 0;
            const long double m = detail::reduce(static_cast<long double>(v), e);
            return static_cast<R>(e + detail::lnNearOne(m) * detail::ln2Inv);
        }else {
            return std::log2(x);
        }
    }

    template <typename T>
    constexpr detail::floatResultT<T> log10(T x) {
        if (std::is_constant_evaluated()) {
            static_assert(std::is_arithmetic_v<T>, "T must be an arithmetic type");
            using R = detail::floatResultT<T>;
            R v = static_cast<R>(x), out{};
            if (detail::specialCases(v, out)) return out;

            int e = 0;
            const long double m = detail::reduce(static_cast<long double>(v), e);
            return static_cast<R>(e * detail::log10_2 + detail::lnNearOne(m) * detail::log10_e);
        } else {
            return std::log10(x);
        }
    }

    namespace detail {

    // 2^(digits-1): at or above this magnitude every finite value is already an integer.
    template <typename R>
    constexpr R integerThreshold() {
        R v = 1;
        for (int i = 0; i < std::numeric_limits<R>::digits - 1; ++i) v *= 2;
        return v;
    }

    } // namespace detail

    template <typename T>
    constexpr detail::floatResultT<T> floor(T x) {
        if (std::is_constant_evaluated()) {
            static_assert(std::is_arithmetic_v<T>, "T must be an arithmetic type");
            using R = detail::floatResultT<T>;

            const R v = static_cast<R>(x);
            if (v != v) return v;                                   // NaN

            constexpr R limit = detail::integerThreshold<R>();
            const R a = v < 0 ? -v : v;
            if (a == 0 || a >= limit) return v;                     // ±0, already integral, ±inf

            // Truncate |v| using only exact power-of-two arithmetic (a < 2^(digits-1)).
            R p = 1;
            while (p * 2 <= a) p *= 2;                              // largest power of two <= a (or 1)
            R t = 0;
            for (; p >= 1; p /= 2)
                if (t + p <= a) t += p;                             // t = trunc(a)

            if (v > 0) return t;
            return (t == a) ? -t : -t - 1;                          // negative: round toward -inf
        } else {
            return std::floor(x);
        }
    }

    // Parses an integer until a non digit character is encountered
    // template <std::integral T, typename CharT>
    // constexpr T stringToInt(const CharT* str, T base, size_t& consumed) {
    //     consumed = 0;
    //     T val = T();
    //     if constexpr(std::is_signed_v<T>) {
    //         if(*str == CharT('-')) {
    //             ++str;
    //             ++consumed;
    //             while(*str >= CharT('0') && *str <= CharT('9')) {
    //                 val *= 10;
    //                 val -= *str - CharT('0');
    //                 ++str;
    //                 ++consumed;
    //             }
    //             return val;
    //         } else if (*str == CharT('+')) {
    //             ++str;
    //             ++consumed;
    //         }
    //     }
    //     while(*str >= CharT('0') && *str <= CharT('9')) {
    //         val *= 10;
    //         val += *str - CharT('0');
    //         ++str;
    //         ++consumed;
    //     }
    //     return val;
    // }

    // template <std::integral T>
    // constexpr T stringToInt(const char* str) {
    //     size_t consumed;
    //     return stringToInt<T>(str, consumed);
    // }

    // Indexed form: f.template operator()<I>(args...)
    template<size_t I, typename F, typename... Args> requires requires(F& f, Args&&... a) { f.template operator()<I>(std::forward<Args>(a)...); }
    constexpr decltype(auto) invokeStep(F& f, Args&&... args) noexcept(noexcept(f.template operator()<I>(std::forward<Args>(args)...))) {
        return f.template operator()<I>(std::forward<Args>(args)...);
    }
    // Plain form: f(args...)
    template<size_t I, typename F, typename... Args> requires (!requires(F& f, Args&&... a) { f.template operator()<I>(std::forward<Args>(a)...); })
    constexpr decltype(auto) invokeStep(F& f, Args&&... args) noexcept(noexcept(f(std::forward<Args>(args)...))) { return f(std::forward<Args>(args)...); }

    template<size_t I, typename F, typename... Tuples>
    constexpr decltype(auto) invokeAt(F& f, Tuples&&... tuples) noexcept(noexcept(invokeStep<I>(f, std::forward<Tuples>(tuples).template get<I>()...))) {
        return invokeStep<I>(f, std::forward<Tuples>(tuples).template get<I>()...);
    }

    template<size_t I, typename F, typename... Tuples>
    static constexpr bool nothrowCall = [] {
        using Result = decltype(invokeAt<I>(std::declval<F&>(), std::declval<Tuples>()...));
        constexpr bool callIsNothrow = noexcept(invokeAt<I>(std::declval<F&>(), std::declval<Tuples>()...));

        if constexpr (std::is_void_v<Result>) return callIsNothrow;
        else return callIsNothrow && noexcept(static_cast<bool>(std::declval<Result>()));
    }();

    template<size_t begin, size_t end, typename F, typename... Tuples>
    static constexpr bool nothrowApply =
        []<size_t... Is>(std::index_sequence<Is...>) {
            return (nothrowCall<begin + Is, F, Tuples...> && ...);
        }(std::make_index_sequence<end - begin>{});

    template<size_t begin, size_t end, typename F, typename... Tuples> requires ((end >= begin) && (xtd::utility::min(std::remove_cvref_t<Tuples>::size()...) >= end))
    constexpr bool apply(F&& f, Tuples&&... tuples) noexcept(nothrowApply<begin, end, F, Tuples...>) {
        auto call = [&]<size_t I>() -> bool {
            using R = decltype(invokeAt<I>(f, std::forward<Tuples>(tuples)...));
            if constexpr (std::is_void_v<R>) {
                invokeAt<I>(f, std::forward<Tuples>(tuples)...);
                return true;
            } else {
                return static_cast<bool>(invokeAt<I>(f, std::forward<Tuples>(tuples)...));
            }
        };
        return [&]<size_t... Is>(std::index_sequence<Is...>) {
            return (call.template operator()<begin + Is>() && ...);
        }(std::make_index_sequence<end - begin>{});
    }

    template<size_t begin, typename F, typename... Tuples> requires ((xtd::utility::min(std::remove_cvref_t<Tuples>::size()...) >= begin) && 
        xtd::utility::min(std::remove_cvref_t<Tuples>::size()...))
    constexpr bool apply(F&& f, Tuples&&... tuples) noexcept(nothrowApply<begin, xtd::utility::min(std::remove_cvref_t<Tuples>::size()...), F, Tuples...>) {
        return apply<begin, xtd::utility::min(std::remove_cvref_t<Tuples>::size()...)>(std::forward<F>(f), std::forward<Tuples>(tuples)...);
    }
    template<typename F, typename... Tuples>
    constexpr bool apply(F&& f, Tuples&&... tuples) noexcept(nothrowApply<0, xtd::utility::min(std::remove_cvref_t<Tuples>::size()...), F, Tuples...>) {
        return apply<0, xtd::utility::min(std::remove_cvref_t<Tuples>::size()...)>(std::forward<F>(f), std::forward<Tuples>(tuples)...);
    }

    // No need to reimplement, standard is constexpr
    template<typename T>
    constexpr size_t bitWidth(T v) { return std::bit_width(v); }
}