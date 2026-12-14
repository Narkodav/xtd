#pragma once
#include "xtd/debug/Checks.h"
#include "xtd/containers/Traits.h"
#include "xtd/containers/PointerIterators.h"
#include "xtd/containers/Span.h"
#include "xtd/containers/Array.h"
#include "xtd/utility/Functions.h"

#include <limits>
#include <utility>

namespace xtd::containers {
    // StringViewBase has a separate implementation from Span because it requires that the null terminator is at end()

    struct StringExprTag {};

    template<typename T>
    class StringViewBase;

    // Bolt this on to have String integration, the inheritance chain must have const Span functions
    template<typename Derived, typename T, typename S, typename IC, typename... Bases>
    class StringFunctions : public Bases... {
    private:
        constexpr const Derived& derived() const { return *static_cast<const Derived*>(this); }
    public:
        using ValueType = T;
        using SizeType = S;
        using ConstIteratorType = IC;

        template<typename Iterator> requires std::same_as<Iterator, ConstIteratorType> // This is necessary because 0 is convertible to nullptr implicitly
        constexpr auto substr(Iterator begin, Iterator end) const { return StringViewBase<ValueType>(derived().subspan(begin, end)); }
        constexpr auto substr(SizeType pos, SizeType size) const { return StringViewBase<ValueType>(derived().subspan(pos, size)); }
        template<typename Iterator> requires std::same_as<Iterator, ConstIteratorType> // This is necessary because 0 is convertible to nullptr implicitly
        constexpr auto substr(Iterator begin, SizeType size) const { return StringViewBase<ValueType>(derived().subspan(begin, size)); }
        constexpr auto substr(SizeType pos) const { return StringViewBase<ValueType>(derived().subspan(pos, derived().size() - pos)); }
        template<typename Iterator> requires std::same_as<Iterator, ConstIteratorType> // This is necessary because 0 is convertible to nullptr implicitly
        constexpr auto substr(Iterator begin) const { return StringViewBase<ValueType>(derived().subspan(begin, derived().end())); }
        constexpr auto substr() const { return StringViewBase<ValueType>(derived().subspan()); }

        //splits and returns the left size
        constexpr auto leftstr(SizeType pos) const { return StringViewBase<ValueType>(derived().left(pos)); }
        template<typename Iterator> requires std::same_as<Iterator, ConstIteratorType> // This is necessary because 0 is convertible to nullptr implicitly
        constexpr auto leftstr(Iterator end) const { return StringViewBase<ValueType>(derived().left(end)); }

        //splits and returns the right size
        constexpr auto rightstr(SizeType pos) const { return StringViewBase<ValueType>(derived().right(pos)); }
        template<typename Iterator> requires std::same_as<Iterator, ConstIteratorType> // This is necessary because 0 is convertible to nullptr implicitly
        constexpr auto rightstr(Iterator begin) const { return StringViewBase<ValueType>(derived().right(begin)); }

        //returns a pair of substrings
        constexpr auto splitstr(SizeType pos) const { return Pair(leftstr(pos), rightstr(pos)); }
        template<typename Iterator> requires std::same_as<Iterator, ConstIteratorType> // This is necessary because 0 is convertible to nullptr implicitly
        constexpr auto splitstr(Iterator middle) const { return Pair(leftstr(middle), rightstr(middle)); }

        constexpr ConstIteratorType find(ValueType letter, SizeType offset = 0) const noexcept { 
            return xtd::utility::find(derived().begin() + offset, derived().end(), letter);
        }

        constexpr ConstIteratorType find(StringViewBase<ValueType> substr, SizeType offset = 0) const noexcept {
            return xtd::utility::find(derived().begin() + offset, derived().end(), substr.begin(), substr.end());
        }

        constexpr ConstIteratorType rfind(ValueType letter, SizeType offset = 0) const noexcept { 
            return xtd::utility::rfind(derived().begin(), derived().end() - offset, letter);
        }

        constexpr ConstIteratorType rfind(StringViewBase<ValueType> substr, SizeType offset = 0) const noexcept {
            return xtd::utility::rfind(derived().begin(), derived().end() - offset, substr.begin(), substr.end());
        }

        constexpr ConstIteratorType findFirstOf(StringViewBase<ValueType> substr, SizeType offset = 0) const noexcept {
            return xtd::utility::findFirstOf(derived().begin() + offset, derived().end(), substr.begin(), substr.end());
        }

        constexpr ConstIteratorType findLastOf(StringViewBase<ValueType> substr, SizeType offset = 0) const noexcept {
            return xtd::utility::findLastOf(derived().begin(), derived().end() - offset, substr.begin(), substr.end());
        }

        constexpr bool startsWith(StringViewBase<ValueType> substr) const noexcept {
            return xtd::utility::startsWith(derived().begin(), substr.begin(), substr.end());
        }

        constexpr bool endsWith(StringViewBase<ValueType> substr) const noexcept {
            return xtd::utility::endsWith(derived().end(), substr.begin(), substr.end());
        }

        constexpr bool contains(StringViewBase<ValueType> substr, SizeType offset = 0) const noexcept {
            return xtd::utility::contains(derived().begin() + offset, derived().end(), substr.begin(), substr.end());
        }

        constexpr bool contains(ValueType letter, SizeType offset = 0) const noexcept {
            return xtd::utility::contains(derived().begin() + offset, derived().end(), letter);
        }
    };

    template<typename T>
    class StringViewBase : public SpanFunctionsConst<StringViewBase<T>, const T, size_t, const T*, 
        StringFunctions<StringViewBase<T>, T, size_t, const T*, StringExprTag>> {
    public:
        using ValueType = T;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using ConstPointerType = const ValueType*;
        using IteratorType = PointerType;
        using ConstIteratorType = ConstPointerType;
        using Self = StringViewBase<T>;
        using Base = SpanFunctionsConst<Self, const ValueType, SizeType, ConstIteratorType, 
            StringFunctions<Self, ValueType, SizeType, ConstIteratorType, StringExprTag>>;

    private:
        const ValueType* _begin = nullptr;
        const ValueType* _end = nullptr;

    public:
        constexpr StringViewBase() noexcept = default;
        constexpr ~StringViewBase() noexcept = default;
        constexpr StringViewBase(const StringViewBase&) noexcept = default;
        constexpr StringViewBase(StringViewBase&&) noexcept = default;
        constexpr StringViewBase& operator=(const StringViewBase&) noexcept = default;
        constexpr StringViewBase& operator=(StringViewBase&&) noexcept = default;

        template<StdOrXtdContiguousViewContainerType C>
        constexpr StringViewBase(const C& other) noexcept : _begin(other.data()), _end(_begin + other.size()) {}

        template<ContiguousIteratorType IteratorT>
        constexpr StringViewBase(IteratorT begin, IteratorT end) noexcept : _begin(begin), _end(end) {}
    
        constexpr StringViewBase(ConstPointerType begin, SizeType size) noexcept : _begin(begin), _end(begin + size) {}

        template<typename P, size_t size>
        constexpr StringViewBase(const P (&data)[size]) noexcept : _begin(data), _end(data + size - 1) {}

        template<typename P>
        requires (std::is_pointer_v<P> && !std::is_array_v<std::remove_reference_t<P>> && std::convertible_to<P, ValueType>)
        constexpr StringViewBase(const P* data) noexcept : _begin(data), _end(data + xtd::utility::strlen(data)) {}

        constexpr inline const ValueType& operator[](SizeType i) const noexcept {
            XTD_DEBUG_VERIFY(_begin + i <= _end, "out of bounds access to Span data");
            return _begin[i];
        }

        constexpr inline ConstIteratorType begin() const noexcept { return ConstIteratorType(_begin); }
        constexpr inline ConstIteratorType end() const noexcept { return ConstIteratorType(_end); }
        constexpr inline ConstIteratorType cbegin() const noexcept { return begin(); }
        constexpr inline ConstIteratorType cend() const noexcept { return end(); }
        
        constexpr inline SizeType size() const noexcept { return _end - _begin; }
        constexpr inline ConstPointerType data() const { return _begin; }

        constexpr const ValueType& back() const { return _end[-1]; }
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

    template<typename CharT, size_t N>
    struct FixedString {
        CharT str[N]{};
        consteval FixedString(const char (&s)[N]) {
            for (size_t i = 0; i < N; ++i) {
                str[i] = static_cast<CharT>(s[i]);
            }
        }
        consteval const CharT* data() const { return str; }
        consteval size_t size() const { return N - 1; }
    };

    template<typename CharT, size_t N> requires(N > 1)
    consteval xtd::containers::Array<CharT, N - 1> widen(const char (&s)[N]) { 
        xtd::containers::Array<CharT, N - 1> result{};
        for (size_t i = 0; i < result.size(); ++i) result[i] = static_cast<CharT>(s[i]);
        return result;
    }
}