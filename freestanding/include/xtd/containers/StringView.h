#pragma once
#include "xtd/StdHeaders.h"

#include "xtd/debug/Checks.h"
#include "xtd/containers/Traits.h"
#include "xtd/containers/PointerIterators.h"
#include "xtd/containers/Span.h"
#include "xtd/containers/Array.h"
#include "xtd/utility/Functions.h"
#include "xtd/utility/Traits.h"

#include <array>
#include <span>

#if __STDC_HOSTED__
#include <vector>
#include <string>
#endif

namespace xtd::containers {
    // StringViewBase has a separate implementation from Span because it requires that the null terminator is at end()

    struct StringTag : public ContiguousContainerTag {};
    struct StringExprTag {}; // Not necessarily contiguous or a container or a view, exposes a narrower api surface than a full StringTag

    namespace detail {
        // Copies [src, src + n) to dst, returns the end of the written range.
        template<typename T>
        constexpr T* copyRange(const T* src, size_t n, T* dst) {
            xtd::utility::memcpy(src, src + n, dst);
            return dst + n;
        }
        template<typename Src, typename Dst>
        constexpr Dst* copyRange(const Src* src, size_t n, Dst* dst) {
            for(size_t i = 0; i < n; ++i) *dst = *src;
            return dst + n;
        }
    }

    // ---------------------------------------------------------------- expression templates
    template<typename L, typename R>
    struct StringConcat : StringExprTag {
        using ValueType = typename L::ValueType;
        using Self = StringConcat<L, R>;
        using Base = StringExprTag;
        L l; R r;

        StringConcat(const L& l_, const R& r_) : l(l_), r(r_) {}

        constexpr size_t size() const { return l.size() + r.size(); }
        template<typename Dst> constexpr Dst* copy(Dst* dst) const { return r.copy(l.copy(dst)); }
    };

    template<typename CharT>
    struct StringWrapBase;

    template<xtd::utility::Character CharT>
    struct StringWrapBase<CharT> : StringExprTag {
        using ValueType = std::remove_const_t<CharT>;
        ValueType d;
        constexpr StringWrapBase(const ValueType& data) noexcept : d(data) {}
        constexpr size_t size() const noexcept { return 1; }
        constexpr const ValueType* data() const noexcept { return &d; }
        template<typename Dst> constexpr Dst* copy(Dst* dst) const { *dst = d; return ++dst; }
    };

    template<typename CharT, size_t N>
    struct StringWrapBase<CharT[N]> : StringExprTag {
        using ValueType = std::remove_const_t<CharT>;
        const ValueType* d;
        constexpr StringWrapBase(const ValueType* data) noexcept : d(data) {}
        constexpr size_t size() const noexcept { return N - 1; }
        constexpr const ValueType* data() const noexcept { return d; }
        template<typename Dst> constexpr Dst* copy(Dst* dst) const { return detail::copyRange(d, size(), dst); }
    };

    template<typename CharT>
    struct StringWrapBase<const CharT*> : StringExprTag {
        using ValueType = std::remove_const_t<CharT>;
        const ValueType* d;
        size_t s;
        constexpr StringWrapBase(const ValueType* data) noexcept : d(data), s(xtd::utility::strlen(data)) {}
        constexpr size_t size() const noexcept { return s; }
        constexpr const ValueType* data() const noexcept { return d; }
        template<typename Dst> constexpr Dst* copy(Dst* dst) const { return detail::copyRange(d, size(), dst); }
    };

    template<ContiguousViewContainerType Str>
    struct StringWrapBase<Str> : StringExprTag {
        using ValueType = Str::ValueType;
        const Str& str;
        constexpr StringWrapBase(const Str& s) noexcept : str(s) {}
        constexpr size_t size() const noexcept { return str.size(); }
        constexpr const ValueType* data() const noexcept { return str.data(); }
        template<typename Dst> constexpr Dst* copy(Dst* dst) const { return detail::copyRange(data(), size(), dst); }
    };

    template<StdContiguousViewContainerType Str>
    struct StringWrapBase<Str> : StringExprTag {
        using ValueType = Str::value_type;
        const Str& str;
        constexpr StringWrapBase(const Str& s) noexcept : str(s) {}
        constexpr size_t size() const noexcept { return str.size(); }
        constexpr const ValueType* data() const noexcept { return str.data(); }
        template<typename Dst>  constexpr Dst* copy(Dst* dst) const { return detail::copyRange(data(), size(), dst); }
    };

    template<typename L, typename R>
    struct StringWrapBase<StringConcat<L, R>> : StringExprTag {
        using ValueType = typename StringConcat<L, R>::ValueType;
        StringConcat<L, R> c;
        constexpr StringWrapBase(const StringConcat<L, R>& exp) noexcept : c(exp) {}
        constexpr size_t size() const noexcept { return c.size(); }
        template<typename Dst> constexpr Dst* copy(Dst* dst) const { return c.copy(dst); }
    };

    template<typename U>
    using StringWrap = StringWrapBase<std::remove_reference_t<U>>;

    namespace detail {
        // Special case std containers because there is no reliable common trait that can identify them

        template<typename T> constexpr bool isStdContainerV = false;

#if __STDC_HOSTED__
        template<typename CharT, typename Traits, typename Alloc> constexpr bool isStdContainerV<std::basic_string<CharT, Traits, Alloc>> = true;
        template<typename CharT> constexpr bool isStdContainerV<std::basic_string_view<CharT>> = true;
        template<typename CharT, typename Alloc> constexpr bool isStdContainerV<std::vector<CharT, Alloc>> = true;
#endif
        template<typename CharT, size_t ext> constexpr bool isStdContainerV<std::span<CharT, ext>> = true;
        template<typename CharT, size_t ext> constexpr bool isStdContainerV<std::array<CharT, ext>> = true;

        template <typename T>
        concept StdContainer =  isStdContainerV<T>;

        template<typename T>
        concept StringLikeImpl = std::is_array_v<T> || std::is_pointer_v<T> || std::derived_from<T, StringExprTag> || 
            std::derived_from<T, ContiguousContainerTag> || xtd::utility::Character<T> || StdContainer<T>;
    }

    template<typename T>
    concept StringLike = detail::StringLikeImpl<std::remove_reference_t<T>>;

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

        template<typename Iterator> requires std::same_as<Iterator, ConstIteratorType>
        constexpr ConstIteratorType find(Iterator begin, ValueType letter) const noexcept { 
            return xtd::utility::find(begin, derived().end(), letter);
        }

        template<typename Iterator> requires std::same_as<Iterator, ConstIteratorType>
        constexpr ConstIteratorType find(Iterator begin, StringViewBase<ValueType> substr) const noexcept {
            return xtd::utility::find(begin, derived().end(), substr.begin(), substr.end());
        }

        constexpr ConstIteratorType rfind(ValueType letter, SizeType offset = 0) const noexcept { 
            return xtd::utility::rfind(derived().begin(), derived().end() - offset, letter);
        }

        constexpr ConstIteratorType rfind(StringViewBase<ValueType> substr, SizeType offset = 0) const noexcept {
            return xtd::utility::rfind(derived().begin(), derived().end() - offset, substr.begin(), substr.end());
        }

        constexpr ConstIteratorType findAny(StringViewBase<ValueType> substr, SizeType offset = 0) const noexcept {
            return xtd::utility::findAny(derived().begin() + offset, derived().end(), substr.begin(), substr.end());
        }

        constexpr ConstIteratorType rfindAny(StringViewBase<ValueType> substr, SizeType offset = 0) const noexcept {
            return xtd::utility::rfindAny(derived().begin(), derived().end() - offset, substr.begin(), substr.end());
        }

        constexpr ConstIteratorType findAny(ConstIteratorType begin, StringViewBase<ValueType> substr) const noexcept {
            return xtd::utility::findAny(begin, derived().end(), substr.begin(), substr.end());
        }

        constexpr ConstIteratorType rfindAny(ConstIteratorType end, StringViewBase<ValueType> substr) const noexcept {
            return xtd::utility::rfindAny(derived().begin(), end, substr.begin(), substr.end());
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

        constexpr int compare(StringViewBase<ValueType> str) const noexcept {
            const SizeType sizeL = derived().size();
            const SizeType sizeR = str.size();
            auto end = derived().data() + xtd::utility::min(sizeL, sizeR);
            auto itL = derived().data();
            auto itR = str.data();

            for(; itL != end; ++itL, ++itR) {
                if(*itL != *itR) {
                    const uint64_t a = static_cast<uint64_t>(*itL);
                    const uint64_t b = static_cast<uint64_t>(*itR);
                    return (a > b) - (a < b);
                }
            }
            return (sizeL > sizeR) - (sizeL < sizeR);
        }
    };

    template<typename T>
    class StringViewBase : public SpanFunctionsConst<StringViewBase<T>, const T, size_t, const T*, 
        StringFunctions<StringViewBase<T>, T, size_t, const T*, StringTag>> {
    public:
        using ValueType = T;
        using SizeType = size_t;
        using PointerType = ValueType*;
        using ConstPointerType = const ValueType*;
        using IteratorType = PointerType;
        using ConstIteratorType = ConstPointerType;
        using Self = StringViewBase<T>;
        using Base = SpanFunctionsConst<Self, const ValueType, SizeType, ConstIteratorType, 
            StringFunctions<Self, ValueType, SizeType, ConstIteratorType, StringTag>>;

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

        template<ContiguousIteratorType IteratorT>
        constexpr StringViewBase(IteratorT begin, IteratorT end) noexcept : _begin(begin), _end(end) {}
    
        constexpr StringViewBase(ConstPointerType begin, SizeType size) noexcept : _begin(begin), _end(begin + size) {}

        template<StringLike U> requires (!std::same_as<U, StringViewBase>)
        constexpr StringViewBase(const U& arr) {
            auto wrap = StringWrap<U>(arr);
            _begin = wrap.data();
            _end = _begin + wrap.size();
        }

        template<typename P, size_t size>  requires (!std::is_pointer_v<P> && std::is_array_v<std::remove_reference_t<P>>)
        constexpr StringViewBase(const P (&data)[size]) noexcept : _begin(data), _end(data + size - 1) {}

        template<typename P>
        requires (std::is_pointer_v<P> && !std::is_array_v<std::remove_reference_t<P>> && std::convertible_to<const P*, const ValueType*>)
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
    using StringViewW = StringViewBase<wchar_t>;
    using StringView8 = StringViewBase<char8_t>;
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

    #define XTD_STRING_CMP_OP(op) \
        template<StringLike L, StringLike R> constexpr bool operator op(const L& l, const R& r) noexcept { return l.compare(r) op 0; }
        XTD_STRING_CMP_OP(==) XTD_STRING_CMP_OP(!=)
        XTD_STRING_CMP_OP(<)  XTD_STRING_CMP_OP(>)
        XTD_STRING_CMP_OP(<=) XTD_STRING_CMP_OP(>=)
    #undef XTD_STRING_CMP_OP
}