#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/Macros.h"
#include "xtd/memory/Lifetime.h"
#include "xtd/containers/Tuple.h"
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
        template<size_t I>
        using ElementType = TypeFromIndexT<I, L, R>;

        using LeftType = L;
        using RightType = R;

        using Self = Pair<LeftType, RightType>;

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
        : first(std::forward<Left>(l)), second(std::forward<Right>(r)) {}

        static constexpr size_t size() noexcept { return 2; }

        template<size_t I> requires (I < Self::size()) constexpr ElementType<I>& get() noexcept;
        template<size_t I> requires (I < Self::size()) constexpr const ElementType<I>& get() const noexcept;

        template<> constexpr ElementType<0>& get<0>() noexcept { return first; }
        template<> constexpr const ElementType<0>& get<0>() const noexcept { return first; }
        template<> constexpr ElementType<1>& get<1>() noexcept { return second; }
        template<> constexpr const ElementType<1>& get<1>() const noexcept { return second; }
    };

    template<typename Left, typename Right>
    Pair(Left&& l, Right&& r) -> Pair<std::remove_cvref_t<Left>, std::remove_cvref_t<Right>>;
}

namespace std {
    // These must be defined for structural access like auto [a, b] = pair;
    template <typename L, typename R>
    struct tuple_size<xtd::containers::Pair<L, R>> : std::integral_constant<std::size_t, xtd::containers::Pair<L, R>::size()> {};

    template <size_t I, typename L, typename R>
    struct tuple_element<I, xtd::containers::Pair<L, R>> {
        using type = typename xtd::containers::Pair<L, R>::template ElementType<I>;
    };
}