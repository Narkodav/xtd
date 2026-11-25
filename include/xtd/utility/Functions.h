#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/containers/Traits.h"
#include "xtd/memory/Lifetime.h"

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
    constexpr IteratorStr findFirstOf(IteratorStr strBegin, IteratorStr strEnd, IteratorPat patternbegin, IteratorPat patternEnd) noexcept {
        for(auto strIt = strBegin; strIt < strEnd; ++strIt) {
            for(auto patternIt = patternbegin; patternIt < patternEnd; ++patternIt) {
                if(*strIt == *patternIt) return strIt;
            }
        }
        return strEnd;
    }

    template<typename IteratorStr, typename IteratorPat>
    constexpr IteratorStr findLastOf(IteratorStr strBegin, IteratorStr strEnd, IteratorPat patternbegin, IteratorPat patternEnd) noexcept {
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

    template<typename T> constexpr decltype(auto) max(const T& l, const T& r) noexcept { return l > r ? l : r; }
    template<typename T> constexpr decltype(auto) min(const T& l, const T& r) noexcept { return l < r ? l : r; }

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
}