#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/Macros.h"
#include "xtd/utility/Functions.h"
#include <type_traits>

namespace xtd::containers {

    template<size_t I, typename... Types>
    class TupleNode;

    template<size_t I, typename T, typename... Rest>
    class TupleNode<I, T, Rest...> : public TupleNode<I + 1, Rest...> {
    private:
        using Self = TupleNode<I, T, Rest...>;
        using Base = TupleNode<I + 1, Rest...>;
    public:
        XTD_NO_UNIQUE_ADDRESS T d;
        constexpr TupleNode() = default;
        constexpr ~TupleNode() = default;

        constexpr TupleNode(const TupleNode&) = default;
        constexpr TupleNode(TupleNode&&) = default;

        constexpr TupleNode& operator=(const TupleNode&) = default;
        constexpr TupleNode& operator=(TupleNode&&) = default;
        template<typename A, typename... R> requires (!std::is_same_v<std::remove_cvref_t<A>, TupleNode>)
        constexpr TupleNode(A&& a, R&&... rest) : Base(std::forward<R>(rest)...), d(std::forward<A>(a)) {}
        constexpr T& data() & { return d; }
        constexpr const T& data() const & { return d; }
        constexpr T&& data() && { return std::forward<T&&>(d); }
        constexpr const T&& data() const && { return std::forward<const T&&>(d); }

        template<size_t Idx>
        constexpr decltype(auto) node() & noexcept { 
            if constexpr (Idx == I) return static_cast<Self&>(*this);
            else return Base::template node<Idx>();
        }
        template<size_t Idx>
        constexpr decltype(auto) node() const & noexcept { 
            if constexpr (Idx == I) return static_cast<const Self&>(*this);
            else return Base::template node<Idx>();
        }
        template<size_t Idx>
        constexpr decltype(auto) node() && noexcept { 
            if constexpr (Idx == I) return static_cast<Self&&>(*this);
            else return Base::template node<Idx>();
        }
        template<size_t Idx>
        constexpr decltype(auto) node() const && noexcept { 
            if constexpr (Idx == I) return static_cast<const Self&&>(*this);
            else return Base::template node<Idx>();
        }
    };

    // Tail
    template<size_t I, typename T>
    class TupleNode<I, T> {
    private:
        using Self = TupleNode<I, T>;
    public:
        XTD_NO_UNIQUE_ADDRESS T d;
        constexpr TupleNode() = default;
        constexpr ~TupleNode() = default;

        constexpr TupleNode(const TupleNode&) = default;
        constexpr TupleNode(TupleNode&&) = default;

        constexpr TupleNode& operator=(const TupleNode&) = default;
        constexpr TupleNode& operator=(TupleNode&&) = default;
        template<typename A> requires (!std::is_same_v<std::remove_cvref_t<A>, TupleNode>)
        constexpr TupleNode(A&& a) : d(std::forward<A>(a)) {}
        constexpr T& data() & { return d; }
        constexpr const T& data() const & { return d; }
        constexpr T&& data() && { return std::forward<T&&>(d); }
        constexpr const T&& data() const && { return std::forward<const T&&>(d); }

        template<size_t Idx>
        constexpr decltype(auto) node() & noexcept { 
            if constexpr (Idx == I) return static_cast<Self&>(*this);
            else static_assert(false, "Invalid index for tuple access");
        }
        template<size_t Idx>
        constexpr decltype(auto) node() const & noexcept { 
            if constexpr (Idx == I) return static_cast<const Self&>(*this);
            else static_assert(false, "Invalid index for tuple access");
        }
        template<size_t Idx>
        constexpr decltype(auto) node() && noexcept { 
            if constexpr (Idx == I) return static_cast<Self&&>(*this);
            else static_assert(false, "Invalid index for tuple access");
        }
        template<size_t Idx>
        constexpr decltype(auto) node() const && noexcept { 
            if constexpr (Idx == I) return static_cast<const Self&&>(*this);
            else static_assert(false, "Invalid index for tuple access");
        }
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

    template<typename... Types> requires (sizeof...(Types) > 0)
    struct Tuple : protected TupleNode<0, Types...> {
        using Self = Tuple<Types...>;
    private:
        using Base = TupleNode<0, Types...>;

        static constexpr size_t _tupleSize = sizeof...(Types);

    public:
        template<size_t I>
        using ElementType = TypeFromIndexT<I, Types...>;

        template<typename T>
        static constexpr size_t typeIndex = IndexFromTypeV<T, Types...>;

        constexpr Tuple() = default;
        constexpr ~Tuple() = default;

        constexpr Tuple(const Tuple&) = default;
        constexpr Tuple(Tuple&&) = default;

        constexpr Tuple& operator=(const Tuple&) = default;
        constexpr Tuple& operator=(Tuple&&) = default;

        template<typename Other>
        constexpr Tuple& operator=(Other&& other) {
            xtd::utility::apply([&](auto& arg, auto& otherArg){ arg = std::forward<decltype(otherArg)>(otherArg); }, *this, other);
            return *this;
        }
        // template<typename Other>
        // constexpr Tuple& operator=(const Other& other) {
        //     apply([&](auto& arg, auto& otherArg){ arg = otherArg; }, *this, other);
        // }


        static inline constexpr size_t size() noexcept { return _tupleSize; }

        template<typename... Args> requires (sizeof...(Args) == _tupleSize && !(std::same_as<const Self&, Args> || ...) && !(std::same_as<Self&&, Args> || ...))
        constexpr Tuple(Args&&... args) : Base(std::forward<Args>(args)...) {}

        template<typename T> requires (!std::same_as<T, void>) constexpr decltype(auto) get() noexcept { return Base::template node<typeIndex<T>>().data(); }
        template<typename T> requires (!std::same_as<T, void>) constexpr decltype(auto) get() const noexcept { return Base::template node<typeIndex<T>>().data(); }
        template<size_t I> requires (I < Self::size()) constexpr decltype(auto) get() noexcept { return Base::template node<I>().data(); }
        template<size_t I> requires (I < Self::size()) constexpr decltype(auto) get() const noexcept { return Base::template node<I>().data(); }

        template<size_t begin, size_t end, typename F> constexpr void apply(F&& f) noexcept(xtd::utility::nothrowApply<begin, end, F, Self>) 
        { xtd::utility::apply<begin, end, F>(std::forward<F>(f), *this); }
        template<size_t begin, size_t end, typename F> constexpr void apply(F&& f) const noexcept(xtd::utility::nothrowApply<begin, end, F, Self>) 
        { xtd::utility::apply<begin, end, F>(std::forward<F>(f), *this); }
        template<size_t begin, typename F> constexpr void apply(F&& f) noexcept(xtd::utility::nothrowApply<begin, _tupleSize, F, Self>) 
        { xtd::utility::apply<begin, _tupleSize, F>(std::forward<F>(f), *this); }
        template<size_t begin, typename F> constexpr void apply(F&& f) const noexcept(xtd::utility::nothrowApply<begin, _tupleSize, F, Self>) 
        { xtd::utility::apply<begin, _tupleSize, F>(std::forward<F>(f), *this); }
        template<typename F> constexpr void apply(F&& f) noexcept(xtd::utility::nothrowApply<0, _tupleSize, F, Self>) 
        { xtd::utility::apply<0, _tupleSize, F>(std::forward<F>(f), *this); }
        template<typename F> constexpr void apply(F&& f) const noexcept(xtd::utility::nothrowApply<0, _tupleSize, F, Self>) 
        { xtd::utility::apply<0, _tupleSize, F>(std::forward<F>(f), *this); }

    // private:
    //     template<size_t i> constexpr TupleNode<i, T>& getNode() & noexcept { return static_cast<TupleNode<i, T>&>(*Base::template node<I>()); }
    //     template<size_t i> constexpr const TupleNode<i, T>& getNode() const & noexcept { return static_cast<const TupleNode<i, T>&>(*Base::template node<I>()); }
    //     template<size_t i> constexpr TupleNode<i, T>&& getNode() && noexcept { return static_cast<TupleNode<i, T>&&>(*this); }
    //     template<size_t i> constexpr const TupleNode<i, T>&& getNode() const && noexcept { return static_cast<const TupleNode<i, T>&&>(this); }
    };

    template <typename... Types>
    [[nodiscard]] constexpr Tuple<Types&...> tie(Types&... args) noexcept { // make tuple from elements
        return Tuple<Types&...>(args...);
    }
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


