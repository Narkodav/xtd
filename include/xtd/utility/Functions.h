#pragma once
#include <bit>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <concepts>

#include "xtd/memory/Lifetime.h"

namespace xtd::utility {
    template<typename IteratorSrc, typename IteratorDst>
    requires std::is_pointer_v<IteratorSrc> && std::is_pointer_v<IteratorDst>
    constexpr void copy(IteratorSrc begin, IteratorSrc end, IteratorDst dst) noexcept {
        if (std::is_constant_evaluated()) {
            for(auto it = begin; it < end; ++it, ++dst) *dst = *it;
        }
        else {
            memcpy(dst, begin, end - begin);
        }
    }

    template<typename T>
    constexpr void memset(T* begin, T* end, T val) noexcept {
        if (std::is_constant_evaluated()) {
            for(; begin < end; ++begin) *begin = val;
        }
        else {
            std::memset(begin, val, end - begin);
        }
    }

    template<std::integral T>
    constexpr T alignPowerOf2(T numberToAlign, T alignment) {
        return ( numberToAlign + alignment - 1 ) & ~( alignment - 1 );
    }

    //Undefined for 0
    template<std::integral T>
    constexpr T alignNextPowerOf2(T n) {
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
    constexpr size_t log2(size_t num) { return std::bit_width(num) - 1; }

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