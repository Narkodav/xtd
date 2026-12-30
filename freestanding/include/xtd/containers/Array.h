#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/containers/Traits.h"
#include "xtd/containers/PointerIterators.h"
#include "xtd/containers/Span.h"
#include "xtd/debug/Checks.h"
#include "xtd/utility/Functions.h"

namespace xtd::containers {
    template<typename T, size_t _size, size_t _alignment = alignof(T)> requires(_size > 0)
    class Array : public SpanFunctionsFull<Array<T, _size, _alignment>, T, size_t, T*, const T*, StaticContiguousContainerTag> {
    public:
        static_assert(_alignment != 0 && (_alignment & (_alignment - 1)) == 0, "Alignment must be a power of two");
        using ValueType = T;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using ConstPointerType = const ValueType *;
        using IteratorType = PointerType;
        using ConstIteratorType = ConstPointerType;

        using Self = Array<ValueType, _size, _alignment>;
        using Base = SpanFunctionsFull<Self, ValueType, SizeType, IteratorType, ConstIteratorType>;

    private:
        alignas(_alignment) T _data[_size]{};

    public:
        constexpr Array() noexcept = default;
        constexpr ~Array() noexcept = default;
        constexpr Array(const Array&) noexcept = default;
        constexpr Array(Array&&) noexcept = default;
        constexpr Array& operator=(const Array&) noexcept = default;
        constexpr Array& operator=(Array&&) noexcept = default;

        constexpr Array(std::initializer_list<ValueType> list) noexcept {
            XTD_DEBUG_VERIFY(list.size() <= size(), "list size must be smaller than or equal array size");
            xtd::utility::copy(list.begin(), list.end(), _data);
        }

        constexpr Array& operator=(std::initializer_list<ValueType> list) noexcept {
            XTD_DEBUG_VERIFY(list.size() <= size(), "list size must be smaller than or equal array size");
            list = {};
            xtd::utility::copy(list.begin(), list.end(), _data);
            return *this;
        }

        template<typename... Args>
        constexpr Array(Args&&... args) noexcept {
            XTD_DEBUG_VERIFY(sizeof...(args) <= size(), "Args count must be smaller than or equal array size");
            _data = { args... }; 
        }

        template<typename... Args>
        constexpr Array& operator=(Args&&... args) noexcept {
            XTD_DEBUG_VERIFY(sizeof...(args) <= size(), "Args count must be smaller than or equal array size");
            _data = { args... }; 
            return *this;
        }

        constexpr inline ValueType& operator[](SizeType i) noexcept { return const_cast<ValueType&>(std::as_const(*this)[i]); }
        constexpr inline const ValueType& operator[](SizeType i) const noexcept {
            XTD_DEBUG_VERIFY(i < _size, "out of bounds access to Array data");
            return _data[i];
        }

        constexpr inline IteratorType begin() noexcept { return IteratorType(_data); }
        constexpr inline IteratorType end() noexcept { return IteratorType(_data + _size); }
        constexpr inline ConstIteratorType begin() const noexcept { return ConstIteratorType(_data); }
        constexpr inline ConstIteratorType end() const noexcept { return ConstIteratorType(_data + _size); }
        constexpr inline ConstIteratorType cbegin() const noexcept { return begin(); }
        constexpr inline ConstIteratorType cend() const noexcept { return end(); }
        
        static constexpr inline SizeType size() noexcept { return _size; }
        constexpr inline PointerType data() { return _data; }
        constexpr inline ConstPointerType data() const { return _data; }

        constexpr ValueType& back() { return _data[_size - 1]; }
        constexpr const ValueType& back() const { return _data[_size - 1]; }

        constexpr ValueType& front() { return _data[0]; }
        constexpr const ValueType& front() const { return _data[0]; }

        // To make it work with xtd::utility::apply
        template<size_t I> requires(I < size()) constexpr decltype(auto) get() noexcept { return _data[I]; }
        template<size_t I> requires(I < size()) constexpr decltype(auto) get() const noexcept { return _data[I]; }
    };

    static_assert(ArrayContainerType<Array<int, 1>>, "Array must satisfy ArrayContainerType");
}