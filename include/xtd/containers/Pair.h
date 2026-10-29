#pragma once
#include "xtd/Macros.h"
#include "xtd/memory/Lifetime.h"
#include <initializer_list>
#include <type_traits>

namespace xtd::containers {

    template<typename P>
    concept PairType = requires(P p) {
        { p.first };
        { p.second };
    };

    template<typename L, typename R>
    struct Pair {
    public:
        using LeftType = L;
        using RightType = R;

        XTD_NO_UNIQUE_ADDRESS LeftType first;
        XTD_NO_UNIQUE_ADDRESS RightType second;

        constexpr Pair() noexcept(std::is_nothrow_default_constructible_v<L> && std::is_nothrow_default_constructible_v<R>) = default;
        constexpr ~Pair() noexcept(std::is_nothrow_destructible_v<L> && std::is_nothrow_destructible_v<R>) = default;

        constexpr Pair(const Pair&) noexcept(std::is_nothrow_copy_constructible_v<L> && std::is_nothrow_copy_constructible_v<R>) = default;
        constexpr Pair& operator=(const Pair&) noexcept(std::is_nothrow_copy_assignable_v<L> && std::is_nothrow_copy_assignable_v<R>) = default;
        
        constexpr Pair(Pair&&) noexcept(std::is_nothrow_move_constructible_v<L> && std::is_nothrow_move_constructible_v<R>) = default;
        constexpr Pair& operator=(Pair&&) noexcept(std::is_nothrow_move_assignable_v<L> && std::is_nothrow_move_assignable_v<R>) = default;

        template<PairType OtherPair>
        constexpr Pair(const OtherPair& other) noexcept(std::is_nothrow_copy_constructible_v<L> && std::is_nothrow_copy_constructible_v<R>)
        : first(other.first), second(other.second) {}
        template<PairType OtherPair>
        constexpr Pair(OtherPair&& other) noexcept(std::is_nothrow_move_constructible_v<L> && std::is_nothrow_move_constructible_v<R>)
        : first(std::move(other.first)), second(std::move(other.second)) {}

        template<PairType OtherPair>
        constexpr Pair& operator=(const OtherPair& other) noexcept(std::is_nothrow_copy_assignable_v<L> && std::is_nothrow_copy_assignable_v<R>) {
            if(this == &other) return *this;
            first = other.first;
            second = other.second;
            return *this;
        }
        template<PairType OtherPair>
        constexpr Pair& operator=(OtherPair&& other) noexcept(std::is_nothrow_move_assignable_v<L> && std::is_nothrow_move_assignable_v<R>) {
            if(this == &other) return *this;
            first = std::move(other.first);
            second = std::move(other.second);
            return *this;
        }

        template<typename Left, typename Right>
        constexpr Pair(Left&& l, Right&& r) noexcept(std::is_nothrow_constructible_v<L, Left> && std::is_nothrow_constructible_v<R, Right>)
        : first(l), second(r) {}
    };
}