#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/containers/Traits.h"

namespace xtd::containers {

    // template<typename T>
    // class ContiguousIteratorBase {
    // public:
    //     using ContiguousIteratorTag = void;
    //     using ValueType = T;
    //     using SizeType = size_t;
    //     using DifferenceType = std::ptrdiff_t;
    //     using PointerType = ValueType*;
    //     using ConstPointerType = const ValueType*;
    //     using Self = ContiguousIteratorBase<ValueType>;

    //     using contiguous_iterator_tag = void;
    //     using value_type = ValueType;
    //     using size_type = SizeType;

    //     using difference_type   = std::ptrdiff_t;
    //     using pointer           = T*;
    //     using reference         = T&;
    //     using iterator_category = std::random_access_iterator_tag;
    //     using iterator_concept  = std::contiguous_iterator_tag; // C++20
    //     using element_type      = T; // needed for std::contiguous_iterator

    // protected:
    //     PointerType _data;
    // public:
    //     constexpr ContiguousIteratorBase() noexcept = default;
    //     constexpr ~ContiguousIteratorBase() noexcept = default;
    //     constexpr ContiguousIteratorBase(const ContiguousIteratorBase&) noexcept = default;
    //     constexpr ContiguousIteratorBase(ContiguousIteratorBase&&) noexcept = default;
    //     constexpr ContiguousIteratorBase& operator=(const ContiguousIteratorBase&) noexcept = default;
    //     constexpr ContiguousIteratorBase& operator=(ContiguousIteratorBase&&) noexcept = default;

    //     constexpr ContiguousIteratorBase(PointerType data) noexcept : _data(data) {};

    //     template<typename U> requires (std::same_as<const U, T>)
    //     constexpr ContiguousIteratorBase(ContiguousIteratorBase<U> other) noexcept : _data(other.data()) {};

    //     constexpr operator PointerType() noexcept { return _data; }
    //     constexpr operator PointerType() const noexcept { return _data; }

    //     template<typename U> requires (std::is_pointer_v<U> && std::is_convertible_v<PointerType, U>)
    //     explicit constexpr operator U() noexcept { return _data; }
    //     template<typename U> requires (std::is_pointer_v<U> && std::is_convertible_v<PointerType, U>)
    //     explicit constexpr operator U() const noexcept { return _data; }

    //     constexpr PointerType data() noexcept { return _data; }
    //     constexpr PointerType data() const noexcept { return _data; }

    //     constexpr ValueType& operator*() noexcept { return *_data; }
    //     constexpr ValueType& operator*() const noexcept { return *_data; }

    //     constexpr PointerType operator->() noexcept { return _data; }
    //     constexpr PointerType operator->() const noexcept { return _data; }

    //     constexpr ValueType& operator[](DifferenceType i) noexcept { return _data[i]; }
    //     constexpr ValueType& operator[](DifferenceType i) const noexcept { return _data[i]; }

    //     constexpr ContiguousIteratorBase& operator++() noexcept { ++_data; return *this; }
    //     constexpr ContiguousIteratorBase operator++(int) noexcept {
    //         ContiguousIteratorBase copy = _data;
    //         ++_data; 
    //         return copy; 
    //     }

    //     constexpr ContiguousIteratorBase& operator--() noexcept { --_data; return *this; }
    //     constexpr ContiguousIteratorBase operator--(int) noexcept {
    //         ContiguousIteratorBase copy = _data;
    //         --_data; 
    //         return copy; 
    //     }

    //     constexpr ContiguousIteratorBase operator+(DifferenceType val) const noexcept { return _data + val; }
    //     constexpr ContiguousIteratorBase operator-(DifferenceType val) const noexcept { return _data - val; }

    //     constexpr DifferenceType operator-(const ContiguousIteratorBase& other) const noexcept { return _data - other.data(); }

    //     constexpr ContiguousIteratorBase& operator+=(DifferenceType val) noexcept { _data += val; return *this; }
    //     constexpr ContiguousIteratorBase& operator-=(DifferenceType val) noexcept { _data -= val; return *this; }

    //     constexpr bool operator==(const ContiguousIteratorBase& other) const noexcept { return _data == other.data(); }
    //     constexpr bool operator!=(const ContiguousIteratorBase& other) const noexcept { return _data != other.data(); }

    //     constexpr bool operator<(const ContiguousIteratorBase& other) const noexcept { return _data < other.data(); }
    //     constexpr bool operator>(const ContiguousIteratorBase& other) const noexcept { return _data > other.data(); }

    //     constexpr bool operator<=(const ContiguousIteratorBase& other) const noexcept { return _data <= other.data(); }
    //     constexpr bool operator>=(const ContiguousIteratorBase& other) const noexcept { return _data >= other.data(); }

    //     // constexpr bool operator==(ConstPointerType other) const noexcept { return _data == other; }
    //     // constexpr bool operator!=(ConstPointerType other) const noexcept { return _data != other; }

    //     // constexpr bool operator<(ConstPointerType other) const noexcept { return _data < other; }
    //     // constexpr bool operator>(ConstPointerType other) const noexcept { return _data > other; }

    //     // constexpr bool operator<=(ConstPointerType other) const noexcept { return _data <= other; }
    //     // constexpr bool operator>=(ConstPointerType other) const noexcept { return _data >= other; }
    // };

    // // template<typename T> constexpr bool operator==(const T* l, const ContiguousIteratorBase<T>& r) noexcept { return l == r.data(); }
    // // template<typename T> constexpr bool operator!=(const T* l, const ContiguousIteratorBase<T>& r) noexcept { return l != r.data(); }

    // // template<typename T> constexpr bool operator<(const T* l, const ContiguousIteratorBase<T>& r) noexcept { return l < r.data(); }
    // // template<typename T> constexpr bool operator>(const T* l, const ContiguousIteratorBase<T>& r) noexcept { return l > r.data(); }

    // // template<typename T> constexpr bool operator<=(const T* l, const ContiguousIteratorBase<T>& r) noexcept { return l <= r.data(); }
    // // template<typename T> constexpr bool operator>=(const T* l, const ContiguousIteratorBase<T>& r) noexcept { return l >= r.data(); }

    // template<typename T>
    // constexpr ContiguousIteratorBase<T> operator+(
    //     typename ContiguousIteratorBase<T>::DifferenceType l, const ContiguousIteratorBase<T>& r) noexcept { 
    //     return ContiguousIteratorBase<T>(l + r.data()); 
    // }

    // static_assert(ContiguousIteratorType<ContiguousIteratorBase<int>>, "ContiguousIteratorBase must satisfy ContiguousContainerType");
}