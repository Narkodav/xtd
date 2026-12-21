#pragma once
#include "xtd/StdHeaders.h"
#include "xtd/debug/Checks.h"
#include "xtd/containers/Traits.h"
#include "xtd/containers/PointerIterators.h"
#include "xtd/containers/Pair.h"
#include "xtd/utility/Functions.h"

namespace xtd::containers {
    static constexpr size_t spanDynamicSize = std::numeric_limits<size_t>::max();

    template<typename T, size_t _size = spanDynamicSize>
    class Span;

    // Bolt this on to have span integration, Bases can be empty
    template<typename Derived, typename T, typename S, typename I, typename... Bases>
    class SpanFunctionsConst : public Bases... {
    private:
        constexpr const Derived& derived() const { return *static_cast<const Derived*>(this); }
    public:
        using ValueType = T;
        using SizeType = S;
        using IteratorType = I;

        template<typename Iterator> requires std::same_as<Iterator, IteratorType> // This is necessary because 0 is convertible to nullptr implicitly
        constexpr auto subspan(Iterator begin, Iterator end) const {
            XTD_DEBUG_VERIFY(begin >= derived().begin() && begin <= derived().end(), "using iterators that dont belong to this span to make a subspan");
            XTD_DEBUG_VERIFY(end >= derived().begin() && end <= derived().end(), "using iterators that dont belong to this span to make a subspan");
            XTD_DEBUG_VERIFY(begin <= end, "end iterator must be greater than or equal to the begin iterator");
            return Span<ValueType>(begin, end); 
        }

        constexpr auto subspan(SizeType pos, SizeType size) const { return subspan(derived().begin() + pos, derived().begin() + pos + size); }
        template<typename Iterator> requires std::same_as<Iterator, IteratorType>
        constexpr auto subspan(Iterator begin, SizeType size) const { return subspan(begin, begin + size); }

        template<SizeType size, typename Iterator> requires std::same_as<Iterator, IteratorType>
        constexpr auto subspan(Iterator begin) const {
            XTD_DEBUG_VERIFY(begin >= derived().begin() && begin <= derived().end(), "using iterators that dont blong to this span to make a subspan");
            XTD_DEBUG_VERIFY(derived().begin() + size <= derived().end(), "out of bounds size while trying to make a subspan");
            return Span<ValueType, size>(begin); 
        }

        template<SizeType size>
        constexpr auto subspan(SizeType pos) const { return subspan<size>(derived().begin() + pos); }
        template<SizeType size>
        constexpr auto subspan() const { return subspan<size>(derived().begin()); }
        constexpr auto subspan() const { return Span<ValueType>(derived().begin(), derived().end()); }

        //splits and returns the left size
        constexpr auto left(SizeType pos) const { return Span<ValueType>(derived().begin(), derived().begin() + pos); }
        template<typename Iterator> requires std::same_as<Iterator, IteratorType>
        constexpr auto left(Iterator end) const { return Span<ValueType>(derived().begin(), end); }

        //splits and returns the right size
        constexpr auto right(SizeType pos) const { return Span<ValueType>(derived().begin() + pos, derived().end()); }
        template<typename Iterator> requires std::same_as<Iterator, IteratorType>
        constexpr auto right(Iterator begin) const { return Span<ValueType>(begin, derived().end()); }

        //returns a pair of subspans
        constexpr auto split(SizeType pos) const { return Pair<Span<ValueType>, Span<ValueType>>(left(pos), right(pos)); }
        template<typename Iterator> requires std::same_as<Iterator, IteratorType>
        constexpr auto split(Iterator middle) const { return Pair<Span<ValueType>, Span<ValueType>>(left(middle), right(middle)); }
    };

    // This is bolted on the owner of the subspan data, just adds non const overloads
    template<typename Derived, typename T, typename S, typename I, typename IC, typename... Bases>
    class SpanFunctionsFull : public SpanFunctionsConst<Derived, const T, S, IC, Bases...> {
    private:
        constexpr Derived& derived() { return *static_cast<Derived*>(this); }
    public:
        using ValueType = T;
        using SizeType = S;
        using IteratorType = I;
        using ConstIteratorType = IC;
        using ConstBase = SpanFunctionsConst<Derived, const T, S, IC, Bases...>;

        using ConstBase::subspan;
        using ConstBase::left;
        using ConstBase::right;
        using ConstBase::split;

        template<typename Iterator> requires std::same_as<Iterator, ConstIteratorType> || std::same_as<Iterator, IteratorType>
        constexpr auto subspan(Iterator begin, Iterator end) {
            XTD_DEBUG_VERIFY(begin >= derived().begin() && begin <= derived().end(), "using iterators that dont belong to this span to make a subspan is UB");
            XTD_DEBUG_VERIFY(end >= derived().begin() && end <= derived().end(), "using iterators that dont belong to this span to make a subspan is UB");
            XTD_DEBUG_VERIFY(begin <= end, "end iterator must be greater than or equal to the begin iterator");
            return Span<ValueType>(derived().begin() + (begin - derived().begin()), derived().begin() + (end - derived().begin())); 
        }

        constexpr auto subspan(SizeType pos, SizeType size) { return subspan(derived().begin() + pos, derived().begin() + pos + size); }
        template<typename Iterator> requires std::same_as<Iterator, ConstIteratorType> || std::same_as<Iterator, IteratorType>
        constexpr auto subspan(Iterator begin, SizeType size) { return subspan(begin, begin + size); }

        template<SizeType size, typename Iterator> requires std::same_as<Iterator, ConstIteratorType> || std::same_as<Iterator, IteratorType>
        constexpr auto subspan(Iterator begin) {
            XTD_DEBUG_VERIFY(begin >= derived().begin() && begin <= derived().end(), "using iterators that dont blong to this span to make a subspan");
            XTD_DEBUG_VERIFY(derived().begin() + size <= derived().end(), "out of bounds size while trying to make a subspan");
            return Span<ValueType, size>(derived().begin() + (begin - derived().begin())); 
        }

        template<SizeType size>
        constexpr auto subspan(SizeType pos) { return subspan<size>(derived().begin() + pos); }
        template<SizeType size>
        constexpr auto subspan() { return subspan<size>(derived().begin()); }
        constexpr auto subspan() { return Span<ValueType>(derived().begin(), derived().end()); }

        //splits and returns the left size
        constexpr auto left(SizeType pos) { return Span<ValueType>(derived().begin(), derived().begin() + pos); }
        template<typename Iterator> requires std::same_as<Iterator, ConstIteratorType> || std::same_as<Iterator, IteratorType>
        constexpr auto left(Iterator end) { return Span<ValueType>(derived().begin(), derived().begin() + (end - derived().begin())); }

        //splits and returns the right size
        constexpr auto right(SizeType pos) { return Span<ValueType>(derived().begin() + pos, derived().end()); }
        template<typename Iterator> requires std::same_as<Iterator, ConstIteratorType> || std::same_as<Iterator, IteratorType>
        constexpr auto right(Iterator begin) { return Span<ValueType>(derived().begin() + (begin - derived().begin()), derived().end()); }

        //returns a pair of subspans
        constexpr auto split(SizeType pos) { return Pair(left(pos), right(pos)); }
        template<typename Iterator> requires std::same_as<Iterator, ConstIteratorType> || std::same_as<Iterator, IteratorType>
        constexpr auto split(Iterator middle) { return Pair(left(middle), right(middle)); }
    };

    template<typename T, size_t _size>
    class Span : public SpanFunctionsConst<Span<T, _size>, T, size_t, T*, StaticContiguousContainerTag> {
    public:
        using ValueType = T;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using ConstPointerType = const ValueType*;
        using IteratorType = PointerType;
        using ConstIteratorType = IteratorType;
        using Self = Span<T, _size>;
        using Base = SpanFunctionsConst<Self, ValueType, SizeType, IteratorType>;

    private:
        ValueType* _begin = nullptr;

    public:
        constexpr Span() noexcept = default;
        constexpr ~Span() noexcept = default;
        constexpr Span(const Span&) noexcept = default;
        constexpr Span(Span&&) noexcept = default;
        constexpr Span& operator=(const Span&) noexcept = default;
        constexpr Span& operator=(Span&&) noexcept = default;

        template<ArrayContainerType C> requires (std::is_const_v<ValueType>)
        constexpr Span(const C& other) noexcept requires(C::size() == _size) : _begin(other.data()) {}
        template<ArrayContainerType C> requires (!std::is_const_v<ValueType>)
        constexpr Span(C& other) noexcept requires(C::size() == _size) : _begin(other.data()) {}

        template<std::size_t size> requires(size >= _size)
        constexpr Span(ValueType (&data)[size]) noexcept : _begin(data) {}

        template<ContiguousIteratorType IteratorT>
        constexpr Span(IteratorT begin) noexcept : _begin(static_cast<ValueType*>(begin)) {}

        constexpr inline ValueType& operator[](SizeType i) noexcept { return const_cast<ValueType&>(std::as_const(*this)[i]); }
        constexpr inline const ValueType& operator[](SizeType i) const noexcept {
            XTD_DEBUG_VERIFY(i < _size, "out of bounds access to Span data");
            return _begin[i];
        }

        constexpr inline IteratorType begin() noexcept { return IteratorType(_begin); }
        constexpr inline IteratorType end() noexcept { return IteratorType(_begin + _size); }
        constexpr inline ConstIteratorType begin() const noexcept { return ConstIteratorType(_begin); }
        constexpr inline ConstIteratorType end() const noexcept { return ConstIteratorType(_begin + _size); }
        constexpr inline ConstIteratorType cbegin() const noexcept { return begin(); }
        constexpr inline ConstIteratorType cend() const noexcept { return end(); }
        
        static constexpr inline SizeType size() noexcept { return _size; }
        constexpr inline PointerType data() { return _begin; }
        constexpr inline const PointerType data() const { return _begin; }

        constexpr ValueType& back() { return _begin[_size - 1]; }
        constexpr const ValueType& back() const { return _begin[_size - 1]; }

        constexpr ValueType& front() { return _begin[0]; }
        constexpr const ValueType& front() const { return _begin[0]; }

        constexpr inline bool empty() const { return _size == 0; }
    };

    static_assert(ArrayContainerType<Span<int, 1>>, "Sized Span must satisfy ArrayContainerType");

    template<typename T>
    class Span<T, spanDynamicSize> : public SpanFunctionsConst<Span<T, spanDynamicSize>, T, size_t, T*, ContiguousContainerTag> {
    public:
        using ValueType = T;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using ConstPointerType = const ValueType*;
        using IteratorType = PointerType;
        using ConstIteratorType = IteratorType;
        using Self = Span<T, spanDynamicSize>;
        using Base = SpanFunctionsConst<Self, ValueType, SizeType, IteratorType>;

    private:
        ValueType* _begin = nullptr;
        ValueType* _end = nullptr;

    public:
        constexpr Span() noexcept = default;
        constexpr ~Span() noexcept = default;
        constexpr Span(const Span&) noexcept = default;
        constexpr Span(Span&&) noexcept = default;
        constexpr Span& operator=(const Span&) noexcept = default;
        constexpr Span& operator=(Span&&) noexcept = default;

        template<ContiguousContainerType C>
        constexpr Span(C& other) noexcept : _begin(other.data()), _end(_begin + other.size()) {}
        template<ContiguousContainerType C>
        constexpr Span(const C& other) noexcept : _begin(other.data()), _end(_begin + other.size()) {}

        template<typename Iterator> requires (std::same_as<Iterator, IteratorType>)
        constexpr Span(Iterator begin, Iterator end) noexcept : _begin(begin), _end(end) {}
        template<typename Iterator> requires (std::same_as<Iterator, ConstIteratorType> && std::is_const_v<ValueType>)
        constexpr Span(Iterator begin, Iterator end) noexcept : _begin(begin), _end(end) {}
    
        constexpr Span(PointerType begin, SizeType size) noexcept : _begin(begin), _end(begin + size) {}

        template<std::size_t size>
        constexpr Span(ValueType (&data)[size]) noexcept : _begin(data), _end(data + size) {}

        constexpr inline ValueType& operator[](SizeType i) noexcept { return const_cast<ValueType&>(std::as_const(*this)[i]); }
        constexpr inline const ValueType& operator[](SizeType i) const noexcept {
            XTD_DEBUG_VERIFY(_begin + i < _end, "out of bounds access to Span data");
            return _begin[i];
        }

        constexpr inline IteratorType begin() noexcept { return IteratorType(_begin); }
        constexpr inline IteratorType end() noexcept { return IteratorType(_end); }
        constexpr inline ConstIteratorType begin() const noexcept { return ConstIteratorType(_begin); }
        constexpr inline ConstIteratorType end() const noexcept { return ConstIteratorType(_end); }
        constexpr inline ConstIteratorType cbegin() const noexcept { return begin(); }
        constexpr inline ConstIteratorType cend() const noexcept { return end(); }
        
        constexpr inline SizeType size() const noexcept { return _end - _begin; }
        constexpr inline PointerType data() { return _begin; }
        constexpr inline const PointerType data() const { return _begin; }

        constexpr ValueType& back() { return _end[-1]; }
        constexpr const ValueType& back() const { return _end[-1]; }

        constexpr ValueType& front() { return _begin[0]; }
        constexpr const ValueType& front() const { return _begin[0]; }

        constexpr inline bool empty() const { return _begin == _end; }

        constexpr PointerType copy(PointerType dst) const {
            xtd::utility::memcpy(_begin, _end, dst);
            return dst + size();
        }
    };

    static_assert(ContiguousContainerType<Span<int>>, "Span must satisfy ContiguousContainerType");
}


