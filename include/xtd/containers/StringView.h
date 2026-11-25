#pragma once
#include "xtd/debug/Checks.h"
#include "xtd/containers/Traits.h"
#include "xtd/containers/PointerIterators.h"
#include "xtd/containers/Span.h"
#include "xtd/utility/Functions.h"

#include <limits>
#include <utility>

namespace xtd::containers {
    // StringViewBase has a separate implementation from Span because it requires that the null terminator is at end()

    struct StringExprTag {};

    template<typename T>
    class StringViewBase : public SpanFunctions<StringViewBase<T>, const T, size_t, ContiguousIteratorBase<const T>, StringExprTag> {
    public:
        using ValueType = const T;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using IteratorType = ContiguousIteratorBase<ValueType>;
        using ConstIteratorType = ContiguousIteratorBase<const ValueType>;
        using Self = StringViewBase<T>;
        using Base = SpanFunctions<Self, ValueType, SizeType, ConstIteratorType, StringExprTag>;

    private:
        const T* _begin = nullptr;
        const T* _end = nullptr;

    public:
        constexpr StringViewBase() noexcept = default;
        constexpr ~StringViewBase() noexcept = default;
        constexpr StringViewBase(const StringViewBase&) noexcept = default;
        constexpr StringViewBase(StringViewBase&&) noexcept = default;
        constexpr StringViewBase& operator=(const StringViewBase&) noexcept = default;
        constexpr StringViewBase& operator=(StringViewBase&&) noexcept = default;

        template<StdOrXtdContiguousContainerType C>
        constexpr StringViewBase(const C& other) noexcept : _begin(other.data()), _end(_begin + other.size()) {}

        template<ContiguousIteratorType IteratorT>
        constexpr StringViewBase(IteratorT begin, IteratorT end) noexcept : _begin(begin), _end(end) {}
    
        constexpr StringViewBase(PointerType begin, SizeType size) noexcept : _begin(begin), _end(begin + size) {}

        template<typename P, size_t size>
        constexpr StringViewBase(const P (&data)[size]) noexcept : _begin(data), _end(data + size - 1) {}

        template<typename P>
        requires (std::is_pointer_v<P> && !std::is_array_v<std::remove_reference_t<P>> && std::convertible_to<P, ValueType>)
        constexpr StringViewBase(const P* data) noexcept : _begin(data), _end(data + xtd::utility::strlen(data)) {}

        constexpr inline ValueType& operator[](SizeType i) noexcept { return const_cast<ValueType&>(std::as_const(*this)[i]); }
        constexpr inline const ValueType& operator[](SizeType i) const noexcept {
            XTD_DEBUG_VERIFY(_begin + i <= _end, "out of bounds access to Span data");
            return _begin[i];
        }

        constexpr auto substr(ConstIteratorType begin, ConstIteratorType end) const { return StringViewBase<T>(this->subspan(begin, end)); }
        constexpr auto substr(SizeType pos, SizeType size) const { return StringViewBase<T>(this->subspan(pos, size)); }
        constexpr auto substr(ConstIteratorType begin, SizeType size) const { return StringViewBase<T>(this->subspan(begin, size)); }
        constexpr auto substr(SizeType pos) const { return StringViewBase<T>(this->subspan(pos, size() - pos)); }
        constexpr auto substr(ConstIteratorType begin) const { return StringViewBase<T>(this->subspan(begin, end())); }
        constexpr auto substr() const { return StringViewBase<T>(this->subspan()); }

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
        constexpr inline bool empty() const { return _end == _begin; }

        constexpr PointerType copy(PointerType dst) const {
            xtd::utility::memcpy(_begin, _end + 1, dst);
            return dst + size();
        }
    };

    using StringView = StringViewBase<char>;
    using WStringView = StringViewBase<wchar_t>;
    using StringView16 = StringViewBase<char16_t>;
    using StringView32 = StringViewBase<char32_t>;
}