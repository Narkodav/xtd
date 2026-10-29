#pragma once
#include "xtd/containers/Traits.h"

namespace xtd::containers {

    template<typename T>
    class ContiguousIteratorBase {
    public:
        using ContiguousIteratorTag = void;
        using ValueType = T;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using ConstPointerType = const ValueType*;
        using Self = ContiguousIteratorBase<ValueType>;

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
        constexpr operator PointerType() { return _data; }
        constexpr operator ConstPointerType() const { return _data; }

        constexpr PointerType data() { return _data; }
        constexpr ConstPointerType data() const { return _data; }

        constexpr ValueType& operator*() { return *_data; }
        constexpr const ValueType& operator*() const { return *_data; }

        constexpr PointerType operator->() { return _data; }
        constexpr ConstPointerType operator->() const { return _data; }

        constexpr ValueType& operator[](SizeType i) { return _data[i]; }
        constexpr const ValueType& operator[](SizeType i) const { return _data[i]; }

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

        constexpr ContiguousIteratorBase operator+(SizeType val) const { return _data + val; }
        constexpr ContiguousIteratorBase operator-(SizeType val) const { return _data - val; }

        constexpr ContiguousIteratorBase operator+(const ContiguousIteratorBase& other) const { return _data + other.data(); }
        constexpr ContiguousIteratorBase operator-(const ContiguousIteratorBase& other) const { return _data - other.data(); }

        constexpr ContiguousIteratorBase& operator+=(SizeType val) const { _data += val; return *this; }
        constexpr ContiguousIteratorBase& operator-=(SizeType val) const { _data -= val; return *this; }

        constexpr bool operator==(const ContiguousIteratorBase& other) { return _data == other.data(); }
        constexpr bool operator!=(const ContiguousIteratorBase& other) { return _data != other.data(); }

        constexpr bool operator<(const ContiguousIteratorBase& other) { return _data < other.data(); }
        constexpr bool operator>(const ContiguousIteratorBase& other) { return _data > other.data(); }

        constexpr bool operator<=(const ContiguousIteratorBase& other) { return _data <= other.data(); }
        constexpr bool operator>=(const ContiguousIteratorBase& other) { return _data >= other.data(); }
    };

    static_assert(ContiguousIteratorType<ContiguousIteratorBase<int>>, "ContiguousIteratorBase must satisfy ContiguousContainerType");
}