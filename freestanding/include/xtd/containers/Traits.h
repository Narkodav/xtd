#pragma once
#include "xtd/StdHeaders.h"

namespace xtd::containers {
    struct ContiguousContainerTag {};
    struct StaticContiguousContainerTag : public ContiguousContainerTag {};

    template<typename C>
    concept StdContiguousContainerType = requires(C c) {
        typename C::value_type;
        typename C::size_type;

        { c.data() } -> std::convertible_to<typename C::value_type*>;
        { c.size() } -> std::convertible_to<typename C::size_type>;
    };

    template<typename C>
    concept ContiguousContainerType = requires(C c) {
        typename C::ValueType;
        typename C::SizeType;

        { c.data() } -> std::convertible_to<typename C::ValueType*>;
        { c.size() } -> std::convertible_to<typename C::SizeType>;
    };

    template<typename C>
    concept StdContiguousViewContainerType = requires(const C c) {
        typename C::value_type;
        typename C::size_type;

        { c.data() } -> std::convertible_to<const typename C::value_type*>;
        { c.size() } -> std::convertible_to<typename C::size_type>;
    };

    template<typename C>
    concept ContiguousViewContainerType = requires(const C c) {
        typename C::ValueType;
        typename C::SizeType;

        { c.data() } -> std::convertible_to<const typename C::ValueType*>;
        { c.size() } -> std::convertible_to<typename C::SizeType>;
    };

    template<typename C>
    concept StdOrXtdContiguousViewContainerType = ContiguousViewContainerType<C> || StdContiguousViewContainerType<C>;

    template<typename C>
    concept ArrayContainerType = ContiguousContainerType<C> && requires() {
        { C::size() } -> std::convertible_to<typename C::SizeType>;
    };

    template<typename C>
    concept VectorContainerType = ContiguousContainerType<C> && requires(C c) {
        { c.capacity() } -> std::convertible_to<typename C::SizeType>;
    };

    template<typename I>
    concept InputIteratorType = requires(const I cit) {
        typename I::ValueType;
        { *cit } -> std::convertible_to<const typename I::ValueType>;
        { cit.operator->() } -> std::convertible_to<const typename I::ValueType*>;
    };

    template<typename I>
    concept OutputIteratorType = InputIteratorType<I> && requires(I it) {
        typename I::ValueType;
        { *it } -> std::convertible_to<typename I::ValueType>;
        { it.operator->() } -> std::convertible_to<typename I::ValueType*>;
    };

    template<typename I>
    concept ComparableIteratorType = requires(I it) {
        typename I::ValueType;
        { it == it } -> std::convertible_to<bool>;
        { it != it } -> std::convertible_to<bool>;
    };

    template<typename I>
    concept ForwardIteratorType = InputIteratorType<I> && ComparableIteratorType<I> && requires(I it) {
        { ++it } -> std::same_as<I&>;
        { it++ } -> std::convertible_to<I>;
    };

    template<typename I>
    concept BackwardIteratorType = InputIteratorType<I> && ComparableIteratorType<I> && requires(I it) {
        { --it } -> std::same_as<I&>;
        { it-- } -> std::convertible_to<I>;
    };

    template<typename I>
    concept BidirectionalIteratorType = ForwardIteratorType<I> && BackwardIteratorType<I>;

    template<typename I>
    concept RandomAccessIteratorType = BidirectionalIteratorType<I> && requires(I it, typename I::DifferenceType val) {
        typename I::ValueType;
        typename I::DifferenceType;

        { it + val } -> std::convertible_to<I>;
        { it - val } -> std::convertible_to<I>;

        { it += val } -> std::same_as<I&>;
        { it -= val } -> std::same_as<I&>;

        { it[val] } -> std::convertible_to<typename I::ValueType>;

        { it < it } -> std::convertible_to<bool>;
        { it > it } -> std::convertible_to<bool>;
        { it <= it } -> std::convertible_to<bool>;
        { it >= it } -> std::convertible_to<bool>;
    };

    template<typename I>
    concept ContiguousIteratorType = (RandomAccessIteratorType<I> && requires(I it) {
        typename I::ContiguousIteratorTag;
        typename I::DifferenceType;
        { it - it } -> std::convertible_to<typename I::DifferenceType>;
    }) || std::is_pointer_v<I>;

    template <typename Node, typename T>
    concept ListDataNodeType = requires(Node& node) {
        {node.data()} -> std::convertible_to<T*>;
        {node.value()} -> std::convertible_to<T&>;
        {std::as_const(node).data()} -> std::convertible_to<const T*>;
        {std::as_const(node).value()} -> std::convertible_to<const T&>;
    };

    template <typename Node>
    concept ForwardListSentinelNodeType = requires(Node& node) {
        {node.next()} -> std::convertible_to<Node*>;
        {std::as_const(node).next()} -> std::convertible_to<const Node*>;
    };

    template <typename Node>
    concept BidirectionalListSentinelNodeType = ForwardListSentinelNodeType<Node> && requires(Node& node) {
        {node.prev()} -> std::convertible_to<Node*>;
        {std::as_const(node).prev()} -> std::convertible_to<const Node*>;
    };

    template <typename Node, typename T>
    concept ForwardListNodeType = ForwardListSentinelNodeType<Node> && ListDataNodeType<Node, T>;

    template <typename Node, typename T>
    concept BidirectionalListNodeType = BidirectionalListSentinelNodeType<Node> && ListDataNodeType<Node, T>;

    template<typename G>
    concept GrowthStrategyT = requires(G g, size_t cap) {
        { g.grow(cap) } -> std::convertible_to<size_t>;
    };

    template<typename T>
    struct DefaultLessComparator { bool operator()(const T& l, const T& r) const { return l < r; } };
    template<typename T>
    struct DefaultMoreComparator { bool operator()(const T& l, const T& r) const { return l > r; } };
    template<typename T>
    struct DefaultEqualComparator { bool operator()(const T& l, const T& r) const { return l == r; } };

    struct GrowthPowerOfTwo {
        inline size_t grow(size_t cap) const noexcept {
            // Prevent stalling at cap 0
            return (cap + 1) * 2;
        }
    };

    struct GrowthGoldenRatio {
        inline size_t grow(size_t cap) const noexcept {
            // Prevent stalling at cap 0
            return (cap + 1) + (cap + 1) / 2;
        }
    };

    template<typename P>
    static P policyTypeCopyConstruction(const P& other) {
        if constexpr (requires (const P& other) {
            { P::onCopyConstruction(other) } -> std::convertible_to<P>;
        }) {
            return P::onCopyConstruction(other);
        }
        else if constexpr (std::is_copy_constructible_v<P>) {
            return other;
        }
        else if constexpr (std::is_default_constructible_v<P>) {
            return P();
        }
        else {
            static_assert(false, "Type is not copy constructible and doesn't implement onCopyConstruction method and is not default constructible");
        }
    }
}