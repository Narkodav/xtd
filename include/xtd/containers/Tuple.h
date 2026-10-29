#pragma once
#include "xtd/Macros.h"
#include "xtd/containers/Array.h"
#include <limits>
#include <tuple>
#include <type_traits>

namespace xtd::containers {

    template<size_t I, typename... Types>
    class TupleNode;

    template<size_t I, typename T, typename... Rest> requires std::is_empty_v<T>
    class TupleNode<I, T, Rest...> : public TupleNode<I + 1, Rest...> {
    public:
        constexpr T data() const { return T{}; }
    };

    template<size_t I, typename T, typename... Rest> requires (!std::is_empty_v<T>)
    class TupleNode<I, T, Rest...> : public TupleNode<I + 1, Rest...> {
    public:
        T d;
        constexpr T& data() { return d; }
        constexpr const T& data() const { return d; }
    };

    // Tail
    template<size_t I, typename T> requires std::is_empty_v<T>
    class TupleNode<I, T> {
    public:
        constexpr T data() const { return T{}; }
    };

    template<size_t I, typename T> requires (!std::is_empty_v<T>)
    class TupleNode<I, T> {
    public:
        T d;
        constexpr T& data() { return d; }
        constexpr const T& data() const { return d; }
    };

    template<size_t I, typename... Types>
    struct TypeFromIndex;

    template<size_t I, typename First, typename... Rest>
    struct TypeFromIndex<I, First, Rest...> {
        using Type = std::conditional_t<I == 0, First, typename TypeFromIndex<I - 1, Rest...>::Type>;
    };

    template<size_t I, typename Last>
    struct TypeFromIndex<I, Last> {
        using Type = std::conditional_t<I == 0, Last, void>;
    };

    template<typename T, size_t I, typename... Types>
    struct IndexFromType;

    template<typename T, size_t I, typename First, typename... Rest>
    struct IndexFromType<T, I, First, Rest...> {
        static constexpr size_t index = std::same_as<T, First> ? I : IndexFromType<T, I + 1, Rest...>::index;
    };

    template<typename T, size_t I, typename Last>
    struct IndexFromType<T, I, Last> {
        static constexpr size_t index = std::same_as<T, Last> ? I : std::numeric_limits<size_t>::max();
    };

    template<size_t I, typename... Types>
    using TypeFromIndexT = typename TypeFromIndex<I, Types...>::Type;

    template<typename T, typename... Types>
    static constexpr size_t IndexFromTypeV = IndexFromType<T, 0, Types...>::index;

    template<typename... Types>
    struct Tuple : protected TupleNode<0, Types...> {
    private:
        static constexpr size_t _tupleSize = sizeof...(Types);

    public:
        template<size_t I>
        using ElementType = TypeFromIndexT<I, Types...>;

        template<typename T>
        static constexpr size_t typeIndex = IndexFromTypeV<T, Types...>;

        Tuple() = default;
        ~Tuple() = default;

        Tuple(const Tuple&) = default;
        Tuple(Tuple&&) = default;

        Tuple& operator=(const Tuple&) = default;
        Tuple& operator=(Tuple&&) = default;

        template<typename T> constexpr decltype(auto) get() noexcept { return getNode<typeIndex<T>, T>().data(); }
        template<typename T> constexpr decltype(auto) get() const noexcept { return getNode<typeIndex<T>, T>().data(); }
        template<size_t I> constexpr decltype(auto) get() noexcept { return getNode<I, ElementType<I>>().data(); }
        template<size_t I> constexpr decltype(auto) get() const noexcept { return getNode<I, ElementType<I>>().data(); }

        template<size_t begin, size_t end, typename Func> void apply(Func&& f) noexcept(checkNoThrow<begin, end, Func>) { applyImpl<begin, end, Func>(std::forward<Func>(f)); }
        template<size_t begin, size_t end, typename Func> void apply(Func&& f) const noexcept(checkNoThrow<begin, end, Func>) { applyImpl<begin, end, Func>(std::forward<Func>(f)); }

        template<typename Func> void apply(Func&& f) noexcept(checkNoThrow<0, size(), Func>) { applyImpl<0, size(), Func>(std::forward<Func>(f)); }
        template<typename Func> void apply(Func&& f) const noexcept(checkNoThrow<0, size(), Func>) { applyImpl<0, size(), Func>(std::forward<Func>(f)); }

        static size_t size() noexcept { return _tupleSize; }

    private:
        template<size_t i, typename T> requires (!std::same_as<T, void> && i < size())
        constexpr auto* getNode() noexcept { return static_cast<TupleNode<i, T>*>(this); }
        template<size_t i, typename T> requires (!std::same_as<T, void> && i < size())
        constexpr const auto* getNode() const noexcept { return static_cast<const TupleNode<i, T>*>(this); }

        template<size_t begin, size_t end, typename Func>
        static consteval bool checkNoThrow() {
            if constexpr(begin < end) {
                return std::is_nothrow_invocable_v<Func, ElementType<begin>, size_t> && checkNoThrow<begin, end, Func>();
            } else {
                return true;
            }
        }

        template<size_t begin, size_t end, typename Func>
        constexpr void applyImpl(Func&& f) noexcept(std::is_nothrow_invocable_v<Func, ElementType<begin>>) {
            if constexpr(begin < end) {
                f<begin>(get<begin>());
                applyImpl<begin + 1, end, Func>(std::forward<Func>(f));
            }
        }
    };
}

namespace std {
    // These must be defined for structural access like auto [a, b, ...] = tuple;
    template <typename... Ts>
    struct tuple_size<xtd::containers::Tuple<Ts...>> : std::integral_constant<std::size_t, xtd::containers::Tuple<Ts...>::size()> {};

    template <size_t I, typename... Ts>
    struct tuple_element<I, xtd::containers::Tuple<Ts...>> {
        using type = typename xtd::containers::Tuple<Ts...>::template ElementType<I>;
    };
}


