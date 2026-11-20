#pragma once
#include "xtd/containers/Traits.h"

#include <iterator>

namespace xtd::containers {

    template<typename T>
    class ContiguousIteratorBase {
    public:
        using ContiguousIteratorTag = void;
        using ValueType = T;
        using SizeType = size_t;
        using DifferenceType = std::ptrdiff_t;
        using PointerType = ValueType*;
        using ConstPointerType = const ValueType*;
        using Self = ContiguousIteratorBase<ValueType>;

        using contiguous_iterator_tag = void;
        using value_type = ValueType;
        using size_type = SizeType;

        using difference_type   = std::ptrdiff_t;
        using pointer           = T*;
        using reference         = T&;
        using iterator_category = std::random_access_iterator_tag;
        using iterator_concept  = std::contiguous_iterator_tag; // C++20
        using element_type      = T; // needed for std::contiguous_iterator

    protected:
        PointerType _data;
    public:
        constexpr ContiguousIteratorBase() = default;
        constexpr ~ContiguousIteratorBase() noexcept = default;
        constexpr ContiguousIteratorBase(const ContiguousIteratorBase&) noexcept = default;
        constexpr ContiguousIteratorBase(ContiguousIteratorBase&&) noexcept = default;
        constexpr ContiguousIteratorBase& operator=(const ContiguousIteratorBase&) noexcept = default;
        constexpr ContiguousIteratorBase& operator=(ContiguousIteratorBase&&) noexcept = default;

        constexpr ContiguousIteratorBase(PointerType data) : _data(data) {};

        template<typename U> requires (std::same_as<const U, T>)
        constexpr ContiguousIteratorBase(ContiguousIteratorBase<U> other) : _data(other.data()) {};

        constexpr operator PointerType() { return _data; }
        constexpr operator PointerType() const { return _data; }

        template<typename U> requires (std::is_pointer_v<U> && std::is_convertible_v<PointerType, U>)
        explicit constexpr operator U() { return _data; }
        template<typename U> requires (std::is_pointer_v<U> && std::is_convertible_v<PointerType, U>)
        explicit constexpr operator U() const { return _data; }

        constexpr PointerType data() { return _data; }
        constexpr PointerType data() const { return _data; }

        constexpr ValueType& operator*() { return *_data; }
        constexpr ValueType& operator*() const { return *_data; }

        constexpr PointerType operator->() { return _data; }
        constexpr PointerType operator->() const { return _data; }

        constexpr ValueType& operator[](DifferenceType i) { return _data[i]; }
        constexpr ValueType& operator[](DifferenceType i) const { return _data[i]; }

        constexpr ContiguousIteratorBase& operator++() { ++_data; return *this; }
        constexpr ContiguousIteratorBase operator++(int) {
            ContiguousIteratorBase copy = _data;
            ++_data; 
            return copy; 
        }

        constexpr ContiguousIteratorBase& operator--() { --_data; return *this; }
        constexpr ContiguousIteratorBase operator--(int) {
            ContiguousIteratorBase copy = _data;
            --_data; 
            return copy; 
        }

        constexpr ContiguousIteratorBase operator+(DifferenceType val) const { return _data + val; }
        constexpr ContiguousIteratorBase operator-(DifferenceType val) const { return _data - val; }

        constexpr DifferenceType operator-(const ContiguousIteratorBase& other) const { return _data - other.data(); }

        constexpr ContiguousIteratorBase& operator+=(DifferenceType val) { _data += val; return *this; }
        constexpr ContiguousIteratorBase& operator-=(DifferenceType val) { _data -= val; return *this; }

        constexpr bool operator==(const ContiguousIteratorBase& other) const { return _data == other.data(); }
        constexpr bool operator!=(const ContiguousIteratorBase& other) const { return _data != other.data(); }

        constexpr bool operator<(const ContiguousIteratorBase& other) const { return _data < other.data(); }
        constexpr bool operator>(const ContiguousIteratorBase& other) const { return _data > other.data(); }

        constexpr bool operator<=(const ContiguousIteratorBase& other) const { return _data <= other.data(); }
        constexpr bool operator>=(const ContiguousIteratorBase& other) const { return _data >= other.data(); }
    };

    template<typename T>
    constexpr ContiguousIteratorBase<T> operator+(typename ContiguousIteratorBase<T>::DifferenceType l, const ContiguousIteratorBase<T>& r) { 
        return ContiguousIteratorBase<T>(l + r.data()); 
    }

    static_assert(ContiguousIteratorType<ContiguousIteratorBase<int>>, "ContiguousIteratorBase must satisfy ContiguousContainerType");
}